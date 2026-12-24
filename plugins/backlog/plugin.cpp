// Backlog: what the player wants to play, plays, has put off, finished or given up. launchme shows each game's list as a badge
// on its page and the lists as collections (SDK 4); the choice is in the game's menu. One file in the plugin's folder.
#include "../../sdk/plugin.hpp"
#include "backlog.hpp"

#include <chrono>
#include <ctime>
#include <fstream>
#include <iterator>
#include <system_error>
#include <utility>

namespace fs = std::filesystem;
using namespace plugin;
using namespace backlog;

namespace {
struct Kept {
    fs::path file;
    Games games;
    bool damaged = false; // The file is there and cannot be read: it is set aside before the first write.
} kept;

std::string say(const Request& r, const char* polish, const char* english) { return r.polish ? polish : english; }
int64_t now() { return static_cast<int64_t>(std::time(nullptr)); }

void load(const fs::path& folder) {
    kept = {folder / "backlog.json", {}, false};
    std::ifstream in(kept.file, std::ios::binary);
    if (!in) return;
    const std::string text{std::istreambuf_iterator<char>(in), {}};
    if (auto games = read(text)) kept.games = std::move(*games); else kept.damaged = true;
}
bool save() {
    std::error_code ec;
    if (std::exchange(kept.damaged, false)) fs::rename(kept.file, fs::path(kept.file) += ".damaged", ec);
    const auto part = fs::path(kept.file) += ".part";
    {
        std::ofstream out(part, std::ios::binary | std::ios::trunc);
        out << write(kept.games);
        if (!out.flush()) return false;
    }
    fs::rename(part, kept.file, ec);
    return !ec;
}

const json::Value& library(const Request& r) { return field(r.params, "library"); }

// Polish has three forms of "gra".
std::string games(const Request& r, size_t count) {
    const auto n = std::to_string(count);
    if (!r.polish) return n + (count == 1 ? " game" : " games");
    const auto last = count % 10, tens = count % 100;
    return n + (count == 1 ? " gra" : last >= 2 && last <= 4 && (tens < 12 || tens > 14) ? " gry" : " gier");
}
std::string since(const Request& r, int64_t at) {
    const auto days = std::max<int64_t>(0, (now() - at) / 86400);
    if (days == 0) return say(r, "od dziś", "since today");
    if (days == 1) return say(r, "od wczoraj", "since yesterday");
    return r.polish ? "od " + std::to_string(days) + " dni" : "for " + std::to_string(days) + " days";
}

// The choice for one game. `board`: opened from the lists, where Back returns.
json::Value choice(const Request& r, bool board) {
    const auto& game = field(r.params, "game");
    const auto key = text(game, "key");
    Page page("Backlog");
    page.value.properties["dialog"] = json::boolean(true);
    if (board) page.value.properties["back"] = json::string("board");
    const auto found = kept.games.find(key);
    page.section(text(game, "name").empty() && found != kept.games.end() ? found->second.name : text(game, "name"));
    if (key.empty()) { page.row(say(r, "Tej gry nie ma już w bibliotece", "This game is no longer in the library")); return page.response(); }
    for (int i = 0; i < state_count; ++i) {
        const auto state = static_cast<State>(i);
        const bool here = found != kept.games.end() && found->second.state == state;
        page.command(name(state, r.polish), here ? say(r, "Teraz tutaj, ", "Here now, ") + since(r, found->second.since) : std::string{},
                     std::string(board ? "put." : "set.") + state_ids[static_cast<size_t>(i)], true, state_icons[static_cast<size_t>(i)]);
    }
    if (found != kept.games.end()) page.command(say(r, "Usuń z backlogu", "Take it off the lists"), {}, board ? "put.none" : "set.none", true, "trash");
    return page.response();
}

json::Value board(const Request& r) {
    Page page(say(r, "Mój backlog", "My backlog"));
    page.value.properties["tiled"] = json::boolean(true);
    page.value.properties["posters"] = json::boolean(true);
    if (kept.games.empty()) {
        page.section(say(r, "Jeszcze pusto", "Nothing here yet"));
        page.row(say(r, "Otwórz menu gry i wybierz „Backlog”", "Open a game's menu and choose \"Backlog\""),
                 say(r, "Gra trafi na listę, a jej stan zobaczysz na jej stronie.", "It goes on a list, and its page shows which one."));
        return page.response();
    }
    if (!listed(kept.games, State::want).empty()) {
        page.section(say(r, "W co dziś zagrać?", "What to play today?"));
        page.command(say(r, "Wylosuj coś z listy", "Pick one for me"), games(r, listed(kept.games, State::want).size()) + say(r, " czeka na swoją kolej", " waiting their turn"), "pick");
    }
    for (const auto state : {State::playing, State::want, State::paused, State::done, State::dropped}) {
        const auto list = listed(kept.games, state);
        if (list.empty()) continue;
        page.section(std::string(name(state, r.polish)) + "  ·  " + std::to_string(list.size()));
        for (const auto* one : list) page.tile(one->second.name, since(r, one->second.since), "open", one->first, {});
    }
    return page.response();
}

json::Value drawn(const Request& r) {
    std::vector<std::string> installed;
    for (const auto& game : library(r).elements) if (flag(game, "installed")) installed.push_back(text(game, "key"));
    const auto* one = pick(kept.games, installed, static_cast<uint64_t>(std::chrono::steady_clock::now().time_since_epoch().count()) / 1000);
    if (!one) return board(r);
    Page page(say(r, "Dziś zagraj w…", "Today, play…"));
    page.value.properties["tiled"] = json::boolean(true);
    page.value.properties["posters"] = json::boolean(true);
    page.value.properties["back"] = json::string("board");
    page.section(one->second.name);
    page.tile(one->second.name, say(r, "Czeka ", "Waiting ") + since(r, one->second.since), "open", one->first, {});
    page.command(say(r, "Losuj jeszcze raz", "Pick again"), {}, "pick");
    return page.response();
}

json::Value put(const Request& r, std::string_view where, bool from_board) {
    const auto& game = field(r.params, "game");
    const auto key = text(game, "key");
    if (key.empty()) return message(say(r, "Tej gry nie ma już w bibliotece", "This game is no longer in the library"));
    const auto before = kept.games;
    const auto state = stateOf(where);
    if (state) {
        auto& entry = kept.games[key];
        if (entry.state != *state || !entry.since) entry.since = now();
        entry.state = *state;
        if (const auto title = text(game, "name"); !title.empty()) entry.name = title;
    } else kept.games.erase(key);
    if (kept.games != before && !save()) {
        kept.games = before;
        return message(say(r, "Nie udało się zapisać backlogu. Sprawdź miejsce na dysku.", "The backlog could not be saved. Check the free space on the disk."));
    }
    auto out = from_board ? board(r) : json::object();
    out.properties["changed"] = json::boolean(true); // The badge and the collections are asked for again.
    if (!from_board) out.properties["close"] = json::boolean(true);
    out.properties["message"] = json::string(state ? std::string("Backlog: ") + name(*state, r.polish) : say(r, "Zdjęto z backlogu", "Taken off the lists"));
    return out;
}

// Asked quietly: every game's list as a badge, and the lists as collections.
json::Value lists(const Request& r) {
    if (flag(r.settings, "automatic")) {
        std::vector<Played> played;
        for (const auto& game : library(r).elements)
            if (const auto at = static_cast<int64_t>(field(game, "lastPlayed").numeric); at > 0) played.push_back({text(game, "key"), at});
        if (follow(kept.games, played, now())) save();
    }
    auto out = json::object();
    auto& badges = out.properties["badges"] = json::array();
    for (const auto& [key, entry] : kept.games) {
        auto one = json::object();
        one.properties["gameKey"] = json::string(key);
        one.properties["label"] = json::string(std::string("Backlog: ") + name(entry.state, r.polish));
        one.properties["icon"] = json::string(state_icons[static_cast<size_t>(entry.state)]);
        one.properties["installed"] = json::boolean(true); // Nothing to tell about: no line, no notification.
        badges.elements.push_back(std::move(one));
    }
    auto& collections = out.properties["collections"] = json::array();
    if (flag(r.settings, "collections"))
        for (const auto state : {State::playing, State::want, State::paused, State::done}) {
            auto one = json::object();
            one.properties["id"] = json::string(state_ids[static_cast<size_t>(state)]);
            one.properties["title"] = json::string(name(state, r.polish));
            one.properties["icon"] = json::string(state_icons[static_cast<size_t>(state)]);
            auto& keys = one.properties["games"] = json::array();
            for (const auto* game : listed(kept.games, state)) keys.elements.push_back(json::string(game->first));
            if (!keys.elements.empty()) collections.elements.push_back(std::move(one));
        }
    return out;
}

json::Value widget(const Request& r) {
    const auto playing = listed(kept.games, State::playing).size(), waiting = listed(kept.games, State::want).size();
    auto out = json::object();
    out.properties["text"] = json::string(!playing && !waiting ? say(r, "Nic nie czeka", "Nothing is waiting")
        : say(r, "W toku: ", "Playing: ") + std::to_string(playing) + say(r, "  ·  czeka: ", "  ·  waiting: ") + std::to_string(waiting));
    return out;
}

json::Value handle(const Request& r) {
    if (r.method == "activate") { load(path(text(r.params, "dataDirectory"))); return json::object(); }
    if (r.method == "deactivate") { kept = {}; return json::object(); }
    if (r.method == "widget") return widget(r);
    if (r.method != "command") return json::object();
    if (r.command == "lists") return lists(r);
    if (r.command == "board") return board(r);
    if (r.command == "pick") return drawn(r);
    if (r.command == "open") return choice(r, true);
    if (r.command.starts_with("set.")) return put(r, std::string_view(r.command).substr(4), false);
    if (r.command.starts_with("put.")) return put(r, std::string_view(r.command).substr(4), true);
    return choice(r, false);
}
} // namespace

LAUNCHME_PLUGIN(handle)
