// Ratings: the player's own stars for their games, in halves. The game's page shows them as a button (a badge) that opens the
// row of stars (SDK 5); games from four stars up are a collection. One file in the plugin's folder.
#include "../../sdk/plugin.hpp"

#include <algorithm>
#include <ctime>
#include <fstream>
#include <iterator>
#include <map>
#include <optional>
#include <system_error>
#include <utility>
#include <vector>

namespace fs = std::filesystem;
using namespace plugin;

namespace {
struct Rating {
    int halves = 0;    // 1..10.
    std::string name;  // For a game that has left the library.
    int64_t at = 0;    // When it was given (Unix seconds).
    bool operator==(const Rating&) const = default;
};
using Ratings = std::map<std::string, Rating>; // By launchme's key of the game.
struct Kept {
    fs::path file;
    Ratings ratings;
    bool damaged = false; // The file is there and cannot be read: it is set aside before the first write.
} kept;

std::string say(const Request& r, const char* polish, const char* english) { return r.polish ? polish : english; }
std::string stars(const Request& r, int halves) { // "4,5"
    return std::to_string(halves / 2) + (halves % 2 ? (r.language == "en" ? ".5" : ",5") : "");
}
std::optional<int> number(std::string_view text) { // "0".."10"
    if (text == "10") return 10;
    return text.size() == 1 && text[0] >= '0' && text[0] <= '9' ? std::optional(text[0] - '0') : std::nullopt;
}

std::optional<Ratings> read(std::string_view document) {
    const auto root = json::parse(document);
    const auto* list = root && root->type == json::Value::Type::object ? root->get("games") : nullptr;
    if (!list || list->type != json::Value::Type::object) return std::nullopt;
    Ratings out;
    for (const auto& [key, value] : list->properties) {
        const auto halves = field(value, "halves").numeric;
        if (key.empty() || !(halves >= 1 && halves <= 10)) continue;
        out[key] = {static_cast<int>(halves), text(value, "name"), static_cast<int64_t>(field(value, "at").numeric)};
    }
    return out;
}
std::string write(const Ratings& ratings) {
    auto root = json::object();
    root.properties["format"] = json::number(1);
    auto& list = root.properties["games"] = json::object();
    for (const auto& [key, rating] : ratings) {
        auto one = json::object();
        one.properties["halves"] = json::number(rating.halves);
        one.properties["name"] = json::string(rating.name);
        one.properties["at"] = json::number(static_cast<double>(rating.at));
        list.properties[key] = std::move(one);
    }
    return json::serialize(root);
}
void load(const fs::path& folder) {
    kept = {folder / "ratings.json", {}, false};
    std::ifstream in(kept.file, std::ios::binary);
    if (!in) return;
    const std::string document{std::istreambuf_iterator<char>(in), {}};
    if (auto ratings = read(document)) kept.ratings = std::move(*ratings); else kept.damaged = true;
}
bool save() {
    std::error_code ec;
    if (std::exchange(kept.damaged, false)) fs::rename(kept.file, fs::path(kept.file) += ".damaged", ec);
    const auto part = fs::path(kept.file) += ".part";
    {
        std::ofstream out(part, std::ios::binary | std::ios::trunc);
        out << write(kept.ratings);
        if (!out.flush()) return false;
    }
    fs::rename(part, kept.file, ec);
    return !ec;
}

// The best first, then the last given.
std::vector<const Ratings::value_type*> sorted(int from, int to) {
    std::vector<const Ratings::value_type*> out;
    for (const auto& one : kept.ratings) if (one.second.halves >= from && one.second.halves <= to) out.push_back(&one);
    std::stable_sort(out.begin(), out.end(), [](const auto* a, const auto* b) {
        return a->second.halves != b->second.halves ? a->second.halves > b->second.halves : a->second.at > b->second.at;
    });
    return out;
}

// The stars of one game. `board`: opened from the list, where Back returns.
json::Value choice(const Request& r, bool board) {
    const auto& game = field(r.params, "game");
    const auto key = text(game, "key");
    const auto found = kept.ratings.find(key);
    Page page(say(r, "Twoja ocena", "Your rating"));
    page.value.properties["dialog"] = json::boolean(true);
    if (board) page.value.properties["back"] = json::string("board");
    page.section(text(game, "name").empty() && found != kept.ratings.end() ? found->second.name : text(game, "name"));
    if (key.empty()) { page.row(say(r, "Tej gry nie ma już w bibliotece", "This game is no longer in the library")); return page.response(); }
    auto& row = page.row(say(r, "Kliknij i przeciągnij", "Click and drag"));
    row.properties["rating"] = json::number(found == kept.ratings.end() ? 0 : found->second.halves);
    row.properties["command"] = json::string(board ? "board.set" : "set");
    if (found != kept.ratings.end()) page.command(say(r, "Usuń ocenę", "Remove the rating"), {}, board ? "board.none" : "none", true, "trash");
    return page.response();
}

json::Value board(const Request& r) {
    Page page(say(r, "Moje oceny", "My ratings"));
    page.value.properties["tiled"] = json::boolean(true);
    page.value.properties["posters"] = json::boolean(true);
    if (kept.ratings.empty()) {
        page.section(say(r, "Jeszcze bez ocen", "No ratings yet"));
        page.row(say(r, "Otwórz stronę gry i wybierz „Oceń”", "Open a game's page and choose \"Rate\""),
                 say(r, "Pięć gwiazdek, co pół. Najlepsze zobaczysz tu pierwsze.", "Five stars, in halves. The best come first here."));
        return page.response();
    }
    for (int whole = 5; whole >= 0; --whole) {
        const auto list = sorted(whole * 2, whole * 2 + 1); // 5; 4 and 4,5; … ; a half.
        if (list.empty()) continue;
        const auto range = whole == 5 ? stars(r, 10) : whole == 0 ? stars(r, 1) : stars(r, whole * 2) + " – " + stars(r, whole * 2 + 1);
        page.section(range + " ★  ·  " + std::to_string(list.size()));
        for (const auto* one : list) page.tile(one->second.name, stars(r, one->second.halves) + " / 5", "open", one->first, {});
    }
    return page.response();
}

json::Value put(const Request& r, std::optional<int> halves, bool from_board) {
    const auto& game = field(r.params, "game");
    const auto key = text(game, "key");
    if (key.empty()) return message(say(r, "Tej gry nie ma już w bibliotece", "This game is no longer in the library"));
    if (!halves) return choice(r, from_board);
    const auto before = kept.ratings;
    if (*halves) {
        auto& rating = kept.ratings[key];
        if (rating.halves != *halves) rating.at = static_cast<int64_t>(std::time(nullptr));
        rating.halves = *halves;
        if (const auto title = text(game, "name"); !title.empty()) rating.name = title;
    } else kept.ratings.erase(key);
    if (kept.ratings != before && !save()) {
        kept.ratings = before;
        return message(say(r, "Nie udało się zapisać oceny. Sprawdź miejsce na dysku.", "The rating could not be saved. Check the free space on the disk."));
    }
    auto out = from_board ? board(r) : json::object();
    out.properties["changed"] = json::boolean(true); // The badge and the collection are asked for again.
    if (!from_board) out.properties["close"] = json::boolean(true);
    out.properties["message"] = json::string(*halves ? say(r, "Twoja ocena: ", "Your rating: ") + stars(r, *halves) + " / 5" : say(r, "Ocena usunięta", "Rating removed"));
    return out;
}

// Asked quietly: every game's stars as a badge, and the best as a collection.
json::Value marks(const Request& r) {
    auto out = json::object();
    auto& badges = out.properties["badges"] = json::array();
    const auto badge = [&](const std::string& key, std::string label, const char* icon) {
        auto one = json::object();
        one.properties["gameKey"] = json::string(key);
        one.properties["label"] = json::string(std::move(label));
        one.properties["icon"] = json::string(icon);
        one.properties["installed"] = json::boolean(true); // Nothing to tell about: no line, no notification.
        badges.elements.push_back(std::move(one));
    };
    for (const auto& [key, rating] : kept.ratings) badge(key, stars(r, rating.halves) + " / 5", "star-full");
    if (flag(r.settings, "invite"))
        for (const auto& game : field(r.params, "library").elements)
            if (const auto key = text(game, "key"); !key.empty() && !kept.ratings.contains(key)) badge(key, say(r, "Oceń", "Rate"), "star");
    auto& collections = out.properties["collections"] = json::array();
    if (const auto best = sorted(8, 10); flag(r.settings, "collection") && !best.empty()) {
        auto one = json::object();
        one.properties["id"] = json::string("best");
        one.properties["title"] = json::string(say(r, "Od 4 gwiazdek", "From 4 stars"));
        one.properties["icon"] = json::string("star-full");
        auto& keys = one.properties["games"] = json::array();
        for (const auto* game : best) keys.elements.push_back(json::string(game->first));
        collections.elements.push_back(std::move(one));
    }
    return out;
}

json::Value widget(const Request& r) {
    auto out = json::object();
    int sum = 0;
    for (const auto& [key, rating] : kept.ratings) sum += rating.halves;
    const auto count = static_cast<int>(kept.ratings.size());
    out.properties["text"] = json::string(!count ? say(r, "Jeszcze bez ocen", "No ratings yet")
        : say(r, "Ocenione: ", "Rated: ") + std::to_string(count) + say(r, "  ·  średnio ", "  ·  on average ") + stars(r, (sum + count / 2) / count));
    return out;
}

json::Value handle(const Request& r) {
    if (r.method == "activate") { load(path(text(r.params, "dataDirectory"))); return json::object(); }
    if (r.method == "deactivate") { kept = {}; return json::object(); }
    if (r.method == "widget") return widget(r);
    if (r.method != "command") return json::object();
    if (r.command == "marks") return marks(r);
    if (r.command == "board") return board(r);
    if (r.command == "open") return choice(r, true);
    if (r.command == "set" || r.command == "board.set") return put(r, number(text(r.params, "query")), r.command != "set");
    if (r.command == "none" || r.command == "board.none") return put(r, 0, r.command != "none");
    return choice(r, false);
}
} // namespace

LAUNCHME_PLUGIN(handle)
