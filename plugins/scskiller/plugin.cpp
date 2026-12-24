// SCSKiller from launchme: whether a game's shaders are compiled, and compiling them before play. The work is done by the
// player's own SCSKiller (https://github.com/BlueHeisenberg/SCSKiller, GPL-3.0-or-later); this plugin only starts its command
// line and shows what it says. It never puts SCSKiller's recorder into a game's folder.
#include "../../sdk/plugin.hpp"
#include "output.hpp"
#include "tool.hpp"

#include <algorithm>
#include <array>
#include <fstream>
#include <map>
#include <sstream>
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
    bool news = false;     // A new scan was read: the badges are asked for again with the next answer.
    bool compiled = false; // A compile was started here: ask about the games again when it ends.
    std::string key, name; // The game on the page.
    bool board = false;    // It was opened from the list, where Back returns.
    std::string asked;     // Whose details are being read, or were.
    std::optional<Details> details;
    std::map<std::string, int> covered; // How much of a compiled game is in the cache, as last read; kept in a file.
    std::filesystem::path folder;
    std::string version;   // The installed SCSKiller's.
    bool version_asked = false;
} state;

bool one(std::string_view what, std::initializer_list<std::string_view> list) { return std::find(list.begin(), list.end(), what) != list.end(); }
std::string say(const Request& r, const char* polish, const char* english) { return r.polish ? polish : english; }

void readBack() {
    if (tool::running(Job::scan)) { state.scanning = true; return; }
    if (state.scanning || !state.scanned) {
        auto found = readScan(tool::output(Job::scan));
        if (!found.games.empty() || !found.gpu.empty()) { state.news = state.news || state.scan.games != found.games; state.asked.clear(); state.scan = std::move(found); state.scanned = true; }
        state.scanning = false;
    }
}
void keepCovered() {
    std::ofstream out(state.folder / "covered.txt", std::ios::trunc);
    for (const auto& [id, percent] : state.covered) out << id << ' ' << percent << '\n';
}
void loadCovered() {
    std::ifstream in(state.folder / "covered.txt");
    for (std::string id; in >> id;) { int percent = 0; if (!(in >> percent)) break; if (safeId(id) && percent >= 0 && percent <= 100) state.covered[id] = percent; }
}
// The details of the game on the page: asked for once, and again after a new scan.
bool reading(const Game& game) {
    if (tool::running(Job::status)) return true;
    if (state.asked != game.id) {
        if (!safeId(game.id) || !tool::start(Job::status, game.id)) return false;
        state.asked = game.id; state.details.reset();
        return true;
    }
    if (state.details) return false;
    state.details = readDetails(tool::output(Job::status), game.id);
    if (!state.details) { state.details = Details{}; return false; } // It would say the same again.
    const auto before = state.covered;
    if (state.details->covered >= 0 && one(game.status, {"Warmed", "Stale"})) state.covered[game.id] = state.details->covered;
    else state.covered.erase(game.id);
    if (state.covered != before) { keepCovered(); state.news = true; }
    return false;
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

std::string nameOf(std::string_view id) {
    for (const auto& game : state.scan.games) if (game.id == id) return game.name;
    return std::string(id);
}

void missing(const Request& r, Page& page) {
    page.section(say(r, "Potrzebny jest SCSKiller", "SCSKiller is needed"));
    page.row(say(r, "To osobny, darmowy program", "It is a separate, free program"),
             say(r, "Pochodzi od BlueHeisenberg, nie od nas. Pobierzemy go z oficjalnego wydania i sprawdzimy, czy plik jest cały.",
                    "It is made by BlueHeisenberg, not by us. It is fetched from the official release and checked to be whole."));
    page.command(say(r, "Pobierz i zainstaluj", "Download and install"),
                 say(r, "Około 130 MB. Otworzy się jego instalator. Nie jest podpisany, więc Windows może ostrzec.",
                        "About 130 MB. Its installer opens. It is not signed, so Windows may warn you."), "get", true, "download");
    page.command(say(r, "Mam już SCSKillera, sprawdź", "I have SCSKiller, check"), {}, "scan");
    page.link(say(r, "Strona SCSKillera", "SCSKiller's page"), "github.com/BlueHeisenberg/SCSKiller", download);
}

std::string ownVersion() { // The installed one's, asked for once.
    if (state.version.empty() && !tool::running(Job::version)) {
        state.version = versionOf(tool::output(Job::version));
        if (state.version.empty() && !std::exchange(state.version_asked, true)) tool::start(Job::version);
    }
    return state.version;
}
json::Value wanted(std::string id, std::string url, std::string status) { // One request to launchme (SDK 2, "Requests").
    auto one = json::object();
    one.properties["id"] = json::string(std::move(id));
    one.properties["url"] = json::string(std::move(url));
    auto out = json::object();
    out.properties["requests"] = json::array();
    out.properties["requests"].elements.push_back(std::move(one));
    out.properties["status"] = json::string(std::move(status));
    return out;
}
const json::Value* answered(const Request& r, std::string_view id) {
    for (const auto& one : field(r.params, "responses").elements) if (text(one, "id") == id) return &one;
    return nullptr;
}
// Installing and updating are the same: the newest release's own installer, which this PC's owner then clicks through.
json::Value get(const Request& r) {
    constexpr std::string_view from = "https://github.com/BlueHeisenberg/SCSKiller/releases/download/", name = "SCSKiller-Setup.exe";
    const auto failed = [&] { return message(say(r, "Nie udało się pobrać SCSKillera. Spróbuj później albo pobierz go z jego strony.", "SCSKiller could not be fetched. Try later, or get it from its page.")); };
    if (const auto* file = answered(r, "setup")) {
        if (!flag(*file, "ok")) return failed();
        if (tool::running(Job::compile) || tool::running(Job::scan) || tool::running(Job::status)) return message(say(r, "SCSKiller jest teraz zajęty", "SCSKiller is busy now"));
        if (!tool::install(state.folder / name)) return message(say(r, "Instalator SCSKillera się nie otworzył", "SCSKiller's installer did not open"));
        state.version.clear(); state.version_asked = false; state.scanned = false; tool::forget(Job::version);
        return message(say(r, "Otwarto instalator SCSKillera. Dokończ w jego oknie i wróć tutaj.", "SCSKiller's installer is open. Finish in its window and come back here."));
    }
    if (const auto* answer = answered(r, "release")) {
        const auto release = flag(*answer, "ok") ? json::parse(text(*answer, "body")) : std::nullopt;
        if (!release) return failed();
        const auto latest = versionOf(text(*release, "tag_name")), here = tool::installed() ? versionOf(tool::output(Job::version)) : std::string{};
        if (!here.empty() && !latest.empty() && !newer(latest, here)) return message(say(r, "Masz najnowszego SCSKillera: ", "You have the newest SCSKiller: ") + here);
        for (const auto& asset : field(*release, "assets").elements) {
            const auto url = text(asset, "browser_download_url"), digest = text(asset, "digest");
            const auto size = field(asset, "size").numeric;
            if (text(asset, "name") != name) continue;
            if (!url.starts_with(from) || !digest.starts_with("sha256:") || digest.size() != 71 || size <= 0 || size > 1024.0 * 1024 * 1024) break; // Nothing to check it with: not taken.
            auto out = wanted("setup", url, say(r, "Pobieram SCSKillera ", "Fetching SCSKiller ") + latest);
            auto& one = out.properties["requests"].elements.front();
            one.properties["file"] = json::string(std::string(name));
            one.properties["size"] = json::number(size);
            one.properties["sha256"] = json::string(digest.substr(7));
            return out;
        }
        return failed();
    }
    if (tool::running(Job::compile) || tool::running(Job::scan) || tool::running(Job::status)) return message(say(r, "SCSKiller jest teraz zajęty", "SCSKiller is busy now"));
    return wanted("release", "https://api.github.com/repos/BlueHeisenberg/SCSKiller/releases/latest", say(r, "Sprawdzam najnowsze wydanie…", "Looking for the newest release…"));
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
    Page page(say(r, "Prekompilacja shaderów", "Shader precompilation"));
    if (!tool::installed()) { missing(r, page); return page.response(); }
    follow();
    if (tool::running(Job::compile)) { working(r, page); page.value.properties["refresh"] = json::number(2); return page.response(); }
    if (state.scanning) page.value.properties["refresh"] = json::number(2);
    if (!state.scan.gpu.empty()) page.value.properties["status"] = json::string(state.scan.gpu);

    std::vector<std::pair<const json::Value*, const Game*>> known; // The library's games SCSKiller can do something for.
    size_t installed = 0;
    for (const auto& game : field(r.params, "library").elements)
        if (flag(game, "installed")) {
            ++installed;
            if (const auto* found = match(state.scan.games, text(game, "key"), text(game, "name")); found && found->status != "Unsupported") known.emplace_back(&game, found);
        }
    if (!known.empty()) {
        const auto waiting = std::count_if(state.scan.games.begin(), state.scan.games.end(), [](const Game& game) { return one(game.status, {"Ready", "Stale"}); });
        page.section({});
        page.row(say(r, "Obsługiwane: ", "Supported: ") + std::to_string(known.size()) + say(r, " z ", " of ") + std::to_string(installed),
                 say(r, "Tyle zainstalowanych gier z tej biblioteki zna SCSKiller", "That many of this library's installed games SCSKiller can work with"));
        if (waiting) page.command(say(r, "Skompiluj wszystkie gotowe", "Compile all that are ready") + " (" + std::to_string(waiting) + ")",
                                  say(r, "Jedna po drugiej, także te spoza tej biblioteki. Może potrwać kilka godzin; możesz to zatrzymać.",
                                         "One after another, also those outside this library. It may take hours; you can stop it."), "all", !state.scanning);
    }
    const auto list = [&](std::string title, auto wanted) {
        bool any = false;
        for (const auto& [game, found] : known) {
            if (!wanted(found->status)) continue;
            if (!std::exchange(any, true)) page.section(title);
            const auto percent = state.covered.find(found->id);
            const auto size = cacheSize(*found);
            auto& item = page.row(text(*game, "name"), status(r, *found) + (percent == state.covered.end() ? "" : "  ·  " + std::to_string(percent->second) + "%") + (size.empty() ? "" : "  ·  " + size));
            item.properties["gameKey"] = json::string(text(*game, "key"));
            item.properties["command"] = json::string("open");
        }
    };
    const auto ready = [](const std::string& s) { return one(s, {"Ready", "Stale"}); };
    const auto done = [](const std::string& s) { return s == "Warmed"; };
    list(say(r, "Warto skompilować", "Worth compiling"), ready);
    list(say(r, "Skompilowane", "Compiled"), done);
    list(say(r, "Wymagają czegoś jeszcze", "Something else is needed first"), [&](const std::string& s) { return !ready(s) && !done(s); });

    page.section(known.empty() ? say(r, "Gry", "Games") : std::string{});
    if (state.scanning) page.row(say(r, "Sprawdzam gry…", "Checking the games…"), say(r, "Za pierwszym razem może to potrwać kilka minut", "The first time it may take a few minutes"));
    else {
        if (known.empty()) page.row(say(r, "SCSKiller nie zna żadnej gry z tej biblioteki", "SCSKiller knows none of this library's games"), lastError(tool::output(Job::scan)));
        page.command(say(r, "Sprawdź ponownie", "Check again"), {}, "scan");
        const auto version = ownVersion();
        page.command(say(r, "Zaktualizuj SCSKillera", "Update SCSKiller"),
                     (version.empty() ? std::string{} : say(r, "Masz ", "You have ") + version + ". ") + say(r, "Nowszą wersję pobierzemy z oficjalnego wydania", "A newer one is fetched from the official release"), "get", true, "download");
    }
    return page.response();
}

// What `status` said, in rows; what it did not say is left out.
void facts(const Request& r, Page& page, const Details& d, bool done) {
    const auto join = [](std::initializer_list<std::string> parts) { std::string out; for (const auto& part : parts) if (!part.empty()) out += (out.empty() ? "" : "  ·  ") + part; return out; };
    if (d.covered >= 0) {
        const auto percent = std::to_string(d.covered) + "%";
        page.row(done ? say(r, "Pokrycie: ", "Covered: ") + percent : say(r, "Kompilacja obejmie ", "A compile will cover ") + percent,
                 join({done ? say(r, "Tyle znanych shaderów tej gry czeka gotowych w pamięci sterownika", "That much of the game's known shaders waits ready in the driver's cache") : std::string{}, d.api}));
    }
    if (!d.shaders.empty()) page.row(say(r, "Shadery w grze: ", "Shaders in the game: ") + d.shaders);
    if (done && !d.warmed.empty()) page.row(say(r, "Ostatnia kompilacja: ", "Last compiled: ") + d.warmed,
        join({d.took.empty() ? std::string{} : say(r, "Trwała ", "Took ") + d.took, d.driver.empty() ? std::string{} : say(r, "sterownik ", "driver ") + d.driver, d.cache.empty() ? std::string{} : say(r, "zajmuje ", "takes up ") + d.cache}));
    else if (!d.estimate.empty()) page.row(say(r, "Zajmie około ", "Will take about ") + d.estimate, d.time.empty() ? std::string{} : say(r, "Szacowany czas: ", "Estimated time: ") + d.time);
    if (!d.played.empty() && !d.hits.empty()) page.row(say(r, "Ostatnia gra: ", "Last play: ") + d.played,
        join({say(r, "gotowe z pamięci: ", "ready from the cache: ") + d.hits + (d.pipelines.empty() ? "" : say(r, " z ", " of ") + d.pipelines),
              d.compiles.empty() ? std::string{} : say(r, "kompilowane w trakcie: ", "compiled while playing: ") + d.compiles,
              d.worst.empty() ? std::string{} : say(r, "najdłużej ", "the longest ") + d.worst + " ms"}));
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
    if (found->status != "Unsupported" && !state.scanning) {
        const bool done = one(found->status, {"Warmed", "Stale"});
        if (reading(*found)) { page.row(say(r, "Czytam szczegóły…", "Reading the details…")); page.value.properties["refresh"] = json::number(2); }
        else if (state.details) facts(r, page, *state.details, done);
    }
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
json::Value all(const Request& r) {
    if (tool::running(Job::compile) || tool::running(Job::scan)) return message(say(r, "SCSKiller jest teraz zajęty", "SCSKiller is busy now"));
    if (!tool::start(Job::compile, {}, flag(r.settings, "gentle"))) return message(say(r, "Nie udało się uruchomić SCSKillera", "SCSKiller could not be started"));
    state.compiled = true;
    return games(r);
}
json::Value stop(const Request& r) {
    const bool asked = tool::stop();
    auto out = shown(r);
    out.properties["message"] = json::string(asked ? say(r, "SCSKiller kończy to, co zaczął", "SCSKiller finishes what it has started")
                                                   : say(r, "Nie udało się. Zatrzymaj kompilację w oknie SCSKillera.", "That did not work. Stop the compiling in SCSKiller's window."));
    return out;
}

// Asked quietly: how each game stands, from the last scan. It never starts one: that is the player's to do.
json::Value badges(const Request& r) {
    readBack();
    state.news = false;
    auto out = json::object();
    auto& all = out.properties["badges"] = json::array();
    if (!tool::installed()) return out;
    for (const auto& game : field(r.params, "library").elements) {
        const auto* found = flag(game, "installed") ? match(state.scan.games, text(game, "key"), text(game, "name")) : nullptr;
        if (!found || !one(found->status, {"Warmed", "Stale", "Ready"})) continue;
        const bool done = found->status == "Warmed", old = found->status == "Stale";
        const auto percent = state.covered.find(found->id);
        auto badge = json::object();
        badge.properties["gameKey"] = json::string(text(game, "key"));
        badge.properties["label"] = json::string(done && percent != state.covered.end() ? say(r, "Shadery: ", "Shaders: ") + std::to_string(percent->second) + "%" : done ? say(r, "Shadery gotowe", "Shaders ready") : old ? say(r, "Shadery do odświeżenia", "Shaders out of date")
                                                                                                    : say(r, "Shadery do kompilacji", "Shaders to compile"));
        badge.properties["icon"] = json::string(done ? "check" : "clock");
        badge.properties["installed"] = json::boolean(true); // Nothing to tell about: no line, no notification.
        all.elements.push_back(std::move(badge));
    }
    return out;
}

// The tile beside the game: the compile that goes on, else how this game's shaders stand and how much of them is kept.
json::Value widget(const Request& r) {
    auto out = json::object();
    auto& words = out.properties["text"];
    if (!tool::installed()) { words = json::string(say(r, "Potrzebny jest SCSKiller", "SCSKiller is needed")); return out; }
    readBack();
    if (tool::running(Job::compile)) {
        const auto now = readProgress(tool::output(Job::compile));
        words = json::string(!now ? say(r, "Kompilacja shaderów", "Compiling shaders")
                                  : nameOf(now->id) + "  ·  " + stage(r, *now) + (now->percent >= 0 ? "  ·  " + std::to_string(now->percent) + "%" : ""));
        return out;
    }
    const auto& game = field(r.params, "game");
    if (const auto key = text(game, "key"); !key.empty()) {
        const auto* found = match(state.scan.games, key, text(game, "name"));
        const auto size = found ? cacheSize(*found) : std::string{};
        const auto percent = found && found->status == "Warmed" ? state.covered.find(found->id) : state.covered.end();
        words = json::string(!found ? say(r, "SCSKiller nie zna tej gry", "SCSKiller does not know this game") : status(r, *found) + (percent == state.covered.end() ? "" : "  ·  " + std::to_string(percent->second) + "%") + (size.empty() ? "" : "  ·  " + size));
        return out;
    }
    const auto count = [&](std::string_view what) { return std::to_string(std::count_if(state.scan.games.begin(), state.scan.games.end(), [&](const Game& g) { return g.status == what; })); };
    words = json::string(state.scan.games.empty() ? say(r, "Otwórz, żeby sprawdzić gry", "Open to check the games")
        : say(r, "Gotowe: ", "Ready: ") + count("Warmed") + say(r, "  ·  do kompilacji: ", "  ·  to compile: ") + count("Ready"));
    return out;
}

json::Value command(const Request& r);
json::Value handle(const Request& r) {
    if (r.method == "activate") {
        state = {}; state.folder = path(text(r.params, "dataDirectory"));
        tool::open(state.folder); loadCovered();
        tool::forget(Job::version); // It may have been updated meanwhile.
        std::error_code ec; std::filesystem::remove(state.folder / "SCSKiller-Setup.exe", ec); // Used already.
        return json::object();
    }
    if (r.method == "deactivate") { tool::close(); state = {}; return json::object(); }
    if (r.method == "widget") return widget(r);
    if (r.method != "command") return json::object();
    if (r.command == "states") return badges(r);
    auto out = command(r);
    if (std::exchange(state.news, false)) out.properties["changed"] = json::boolean(true);
    return out;
}
json::Value command(const Request& r) {
    if (r.command == "game") { pick(r, false); return shown(r); } // The tile without a game: the list.
    if (r.command == "open") { pick(r, true); return shown(r); }
    if (r.command == "compile") return compile(r);
    if (r.command == "all") return all(r);
    if (r.command == "get") return get(r);
    if (r.command == "stop") return stop(r);
    if (r.command == "scan") { readBack(); scan(); return shown(r); }
    // "board" opens the list; its refresh keeps the game opened from it. "list" is Back.
    if (r.command == "list" || !flag(r.params, "refresh")) { state.key.clear(); state.name.clear(); state.board = false; }
    return shown(r);
}
} // namespace

LAUNCHME_PLUGIN(handle)
