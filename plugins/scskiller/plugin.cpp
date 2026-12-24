// SCSKiller from launchme: whether a game's shaders are compiled, and compiling them before play. The work is done by the
// player's own SCSKiller (https://github.com/BlueHeisenberg/SCSKiller, GPL-3.0-or-later); this plugin only starts its command
// line and shows what it says. It never puts SCSKiller's recorder into a game's folder.
#include "../../sdk/plugin.hpp"
#include "output.hpp"
#include "tool.hpp"

#include <algorithm>
#include <array>
#include <utility>

using namespace plugin;
using namespace scskiller;
using tool::Job;

namespace {
constexpr const char* download = "https://github.com/BlueHeisenberg/SCSKiller/releases/latest";

struct {
    Scan scan;
    bool scanning = false; // The scan's file is being written: `scan` is the one before.
    bool scanned = false;  // Asked at least once since launchme started, or there was a file.
    bool compiled = false; // A compile was started here: ask about the games again when it ends.
    std::string key, name; // The game on the page.
    bool board = false;    // It was opened from the list, where Back returns.
} state;

std::string say(const Request& r, const char* polish, const char* english) { return r.polish ? polish : english; }

void readBack() {
    if (tool::running(Job::scan)) { state.scanning = true; return; }
    if (state.scanning || !state.scanned) {
        auto found = readScan(tool::output(Job::scan));
        if (!found.games.empty() || !found.gpu.empty()) { state.scan = std::move(found); state.scanned = true; }
        state.scanning = false;
    }
}
void scan() { if (!tool::running(Job::compile) && tool::start(Job::scan)) { state.scanning = true; state.scanned = true; } }
// What has ended since the last look, and the first question.
void follow() {
    readBack();
    if (tool::running(Job::compile)) return;
    if (std::exchange(state.compiled, false) || !state.scanned) scan();
}

struct Words { const char* id; const char* polish; const char* english; };
std::string words(const Request& r, std::string_view id, const auto& table) {
    for (const auto& one : table) if (id == one.id) return say(r, one.polish, one.english);
    return std::string(id); // A newer SCSKiller's word, as it is.
}
std::string status(const Request& r, const Game& game) {
    static constexpr std::array table{
        Words{"Ready", "Gotowa do kompilacji", "Ready to compile"},
        Words{"Stale", "Do ponownej kompilacji", "Needs compiling again"},
        Words{"Warmed", "Shadery skompilowane", "Shaders compiled"},
        Words{"NeedsRecording", "Najpierw trzeba nagrać ją w SCSKillerze", "Needs a recording in SCSKiller first"},
        Words{"NeedsOfflineSession", "Najpierw trzeba uruchomić ją w trybie offline", "Needs to be started offline first"},
        Words{"NeedsSteamStart", "Najpierw trzeba ją raz uruchomić", "Needs to be started once first"},
        Words{"Unsupported", "SCSKiller nie obsługuje tej gry", "SCSKiller does not support this game"}};
    return words(r, game.status, table);
}
std::string stage(const Request& r, const Progress& now) {
    static constexpr std::array table{
        Words{"Waiting", "Czeka", "Waiting"}, Words{"Indexing", "Czyta pliki gry", "Reading the game's files"},
        Words{"Planning", "Układa plan", "Planning"}, Words{"Materializing", "Przygotowuje shadery", "Preparing the shaders"},
        Words{"Warming", "Kompiluje shadery", "Compiling the shaders"}, Words{"Merging", "Łączy wyniki", "Putting the results together"},
        Words{"Saving", "Zapisuje", "Saving"}, Words{"Finishing", "Kończy", "Finishing"}, Words{"Paused", "Wstrzymane", "Paused"},
        Words{"Done", "Gotowe", "Done"}, Words{"Failed", "Nie udało się", "Failed"}, Words{"Stopped", "Zatrzymane", "Stopped"}};
    return words(r, now.stage, table);
}
bool one(std::string_view what, std::initializer_list<std::string_view> list) { return std::find(list.begin(), list.end(), what) != list.end(); }

std::string nameOf(std::string_view id) {
    for (const auto& game : state.scan.games) if (game.id == id) return game.name;
    return std::string(id);
}

void missing(const Request& r, Page& page) {
    page.section(say(r, "Potrzebny jest SCSKiller", "SCSKiller is needed"));
    page.row(say(r, "Nie ma go na tym komputerze", "It is not on this computer"),
             say(r, "To osobny, darmowy program. Zainstaluj go i wróć tutaj.", "It is a separate, free program. Install it and come back here."));
    page.link(say(r, "Otwórz stronę pobierania", "Open the download page"), "github.com/BlueHeisenberg/SCSKiller", download);
}

// The compile that goes on, whichever game it is for.
void working(const Request& r, Page& page) {
    const auto text = tool::output(Job::compile);
    const auto now = readProgress(text);
    page.section(now ? nameOf(now->id) : say(r, "Kompilacja shaderów", "Compiling shaders"));
    if (!now) page.row(say(r, "Zaczyna…", "Starting…"));
    else page.row(stage(r, *now) + (now->percent >= 0 ? "  ·  " + std::to_string(now->percent) + "%" : ""), now->detail);
    page.command(say(r, "Zatrzymaj", "Stop"), say(r, "To, co już zaczęte, skończy się i zostanie zapisane", "What has been started is finished and kept"), "stop");
    page.row(say(r, "Możesz stąd wyjść", "You may leave this page"),
             say(r, "Kompilacja idzie dalej. Nie uruchamiaj w tym czasie tej gry.", "The compiling goes on. Do not start this game meanwhile."));
}

json::Value games(const Request& r) {
    Page page(say(r, "Shadery gier", "Game shaders"));
    if (!tool::installed()) { missing(r, page); return page.response(); }
    follow();
    if (tool::running(Job::compile)) { working(r, page); page.value.properties["refresh"] = json::number(2); return page.response(); }
    if (state.scanning) page.value.properties["refresh"] = json::number(2);
    if (!state.scan.gpu.empty()) page.value.properties["status"] = json::string(state.scan.gpu);

    std::vector<std::pair<const json::Value*, const Game*>> known; // The library's games SCSKiller knows too.
    for (const auto& game : field(r.params, "library").elements)
        if (flag(game, "installed")) if (const auto* found = match(state.scan.games, text(game, "key"), text(game, "name"))) known.emplace_back(&game, found);
    const auto list = [&](std::string title, auto wanted) {
        bool any = false;
        for (const auto& [game, found] : known) {
            if (!wanted(found->status)) continue;
            if (!std::exchange(any, true)) page.section(title);
            auto& item = page.row(text(*game, "name"), status(r, *found));
            item.properties["gameKey"] = json::string(text(*game, "key"));
            item.properties["command"] = json::string("open");
        }
    };
    const auto ready = [](const std::string& s) { return one(s, {"Ready", "Stale"}); };
    const auto done = [](const std::string& s) { return s == "Warmed"; };
    const auto no = [](const std::string& s) { return s == "Unsupported"; };
    list(say(r, "Warto skompilować", "Worth compiling"), ready);
    list(say(r, "Skompilowane", "Compiled"), done);
    list(say(r, "Wymagają czegoś jeszcze", "Something else is needed first"), [&](const std::string& s) { return !ready(s) && !done(s) && !no(s); });
    list(say(r, "Nieobsługiwane", "Not supported"), no);

    page.section(known.empty() ? say(r, "Gry", "Games") : std::string{});
    if (state.scanning) page.row(say(r, "Sprawdzam gry…", "Checking the games…"), say(r, "Za pierwszym razem może to potrwać kilka minut", "The first time it may take a few minutes"));
    else {
        if (known.empty()) page.row(say(r, "SCSKiller nie zna żadnej gry z tej biblioteki", "SCSKiller knows none of this library's games"), lastError(tool::output(Job::scan)));
        page.command(say(r, "Sprawdź ponownie", "Check again"), {}, "scan");
    }
    return page.response();
}

json::Value game(const Request& r) {
    Page page(say(r, "Shadery", "Shaders"));
    page.value.properties["dialog"] = json::boolean(true);
    if (state.board) page.value.properties["back"] = json::string("list");
    if (!tool::installed()) { missing(r, page); return page.response(); }
    follow();
    if (tool::running(Job::compile)) { working(r, page); page.value.properties["refresh"] = json::number(2); return page.response(); }
    page.section(state.name);
    const auto* found = match(state.scan.games, state.key, state.name);
    if (state.scanning) page.value.properties["refresh"] = json::number(2);
    if (!found) {
        if (state.scanning) page.row(say(r, "Sprawdzam grę…", "Checking the game…"), say(r, "Za pierwszym razem może to potrwać kilka minut", "The first time it may take a few minutes"));
        else {
            const auto error = lastError(tool::output(Job::scan));
            page.row(say(r, "SCSKiller nie zna tej gry", "SCSKiller does not know this game"),
                     !error.empty() ? error : say(r, "Możesz ją dodać w jego oknie", "You can add it in its window"));
            page.command(say(r, "Sprawdź ponownie", "Check again"), {}, "scan");
        }
        return page.response();
    }
    // The last compile, if it was this game's and did not end well.
    const auto last = tool::output(Job::compile);
    const auto ended = readProgress(last);
    if (const auto error = lastError(last); ended && ended->id == found->id && one(ended->stage, {"Failed", "Stopped"}))
        page.row(stage(r, *ended), !error.empty() ? error : ended->detail);
    else if (!ended && !error.empty() && tool::exitCode(Job::compile).value_or(0) != 0) page.row(say(r, "Kompilacja się nie udała", "The compiling failed"), error);

    page.row(status(r, *found), state.scanning ? say(r, "Sprawdzam ponownie…", "Checking again…") : found->reason);
    if (one(found->status, {"NeedsRecording", "NeedsOfflineSession", "NeedsSteamStart"}))
        page.row(say(r, "Zrób to w oknie SCSKillera", "Do it in SCSKiller's window"),
                 say(r, "Nagrywanie dokłada plik do folderu gry, dlatego launchme tego nie robi", "A recording adds a file to the game's folder, so launchme does not do it"));
    else if (found->status != "Unsupported" && safeId(found->id))
        page.command(found->status == "Warmed" ? say(r, "Skompiluj jeszcze raz", "Compile again") : say(r, "Skompiluj teraz", "Compile now"),
                     say(r, "Zamknij najpierw grę. Potrwa od kilku do kilkudziesięciu minut i mocno obciąży procesor.",
                            "Close the game first. It takes from a few minutes to well over half an hour and keeps the processor busy."), "compile", !state.scanning);
    if (!found->labels.empty()) page.row(say(r, "Uwagi SCSKillera", "SCSKiller's notes"), found->labels);
    if (!state.scanning) page.command(say(r, "Sprawdź ponownie", "Check again"), {}, "scan");
    return page.response();
}

json::Value shown(const Request& r) { return state.key.empty() ? games(r) : game(r); }
void pick(const Request& r, bool board) {
    const auto& game = field(r.params, "game");
    state.key = text(game, "key"); state.name = text(game, "name"); state.board = board;
}

json::Value compile(const Request& r) {
    readBack();
    const auto* found = match(state.scan.games, state.key, state.name);
    if (!found || !safeId(found->id)) return message(say(r, "SCSKiller nie zna tej gry", "SCSKiller does not know this game"));
    if (tool::running(Job::compile) || tool::running(Job::scan)) return message(say(r, "SCSKiller jest teraz zajęty", "SCSKiller is busy now"));
    if (!tool::start(Job::compile, found->id, flag(r.settings, "gentle"))) return message(say(r, "Nie udało się uruchomić SCSKillera", "SCSKiller could not be started"));
    state.compiled = true;
    return game(r);
}
json::Value stop(const Request& r) {
    const bool asked = tool::stop();
    auto out = shown(r);
    out.properties["message"] = json::string(asked ? say(r, "SCSKiller kończy to, co zaczął", "SCSKiller finishes what it has started")
                                                   : say(r, "Nie udało się. Zatrzymaj kompilację w oknie SCSKillera.", "That did not work. Stop the compiling in SCSKiller's window."));
    return out;
}

json::Value handle(const Request& r) {
    if (r.method == "activate") { state = {}; tool::open(path(text(r.params, "dataDirectory"))); return json::object(); }
    if (r.method == "deactivate") { tool::close(); state = {}; return json::object(); }
    if (r.method != "command") return json::object();
    if (r.command == "game") { pick(r, false); return game(r); }
    if (r.command == "open") { pick(r, true); return shown(r); }
    if (r.command == "compile") return compile(r);
    if (r.command == "stop") return stop(r);
    if (r.command == "scan") { readBack(); scan(); return shown(r); }
    // "board" opens the list; its refresh keeps the game opened from it. "list" is Back.
    if (r.command == "list" || !flag(r.params, "refresh")) { state.key.clear(); state.name.clear(); state.board = false; }
    return shown(r);
}
} // namespace

LAUNCHME_PLUGIN(handle)
