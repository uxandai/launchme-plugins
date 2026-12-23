// Polish translations of Switch games from NXTranslate (by Tieru): found for the game you point at, downloaded from the
// author's own releases, checked against their signature and handed to launchme, which puts them in the emulator's
// folder for mods. The files belong to their authors; none is kept here.
#include "../../sdk/plugin.hpp"
#include "feed.hpp"

#include <algorithm>
#include <chrono>
#include <fstream>
#include <iterator>
#include <system_error>

namespace fs = std::filesystem;
using namespace plugin;

namespace {
constexpr const char* mod_name = "NXTranslate";
constexpr const char* home = "https://github.com/TieruYT/NXTranslate";

struct State {
    fs::path data;
    std::vector<nxt::Game> games;
    std::vector<std::string> installed; // Title IDs with our mod, as launchme last told us; kept in installed.txt.
    bool read = false;
} state;

std::string say(const Request& request, const char* polish, const char* english) { return request.polish ? polish : english; }
fs::path catalogueFile() { return state.data / "catalog-v5.nxt"; }

std::string readFile(const fs::path& file, uintmax_t most) {
    std::error_code ec;
    const auto size = fs::file_size(file, ec);
    if (ec || size > most) return {};
    std::ifstream in(file, std::ios::binary);
    return {std::istreambuf_iterator<char>(in), {}};
}
bool readCatalogue() {
    auto games = nxt::parse(readFile(catalogueFile(), 64 << 20));
    if (!games) return false;
    state.games = std::move(*games);
    return state.read = true;
}
bool fresh() {
    std::error_code ec;
    const auto written = fs::last_write_time(catalogueFile(), ec);
    return !ec && fs::file_time_type::clock::now() - written < std::chrono::hours(12);
}

std::string size(const Request& r, uint64_t bytes) {
    const auto tenths = [&](uint64_t value, uint64_t unit) { const auto n = (value * 10 + unit / 2) / unit; return std::to_string(n / 10) + (n % 10 ? (r.polish ? "," : ".") + std::to_string(n % 10) : ""); };
    if (bytes >= 1ull << 30) return tenths(bytes, 1ull << 30) + " GB";
    if (bytes >= 1ull << 20) return tenths(bytes, 1ull << 20) + " MB";
    return std::to_string(std::max<uint64_t>(1, bytes >> 10)) + " KB";
}
std::string folded(std::string_view name) { // For comparing names: letters and digits only.
    std::string out;
    for (const unsigned char c : name) if ((c >= '0' && c <= '9') || (c >= 'a' && c <= 'z') || c >= 0x80) out += static_cast<char>(c); else if (c >= 'A' && c <= 'Z') out += static_cast<char>(c + 32);
    return out;
}
bool sameId(std::string_view a, std::string_view b) {
    const auto upper = [](char c) { return c >= 'a' && c <= 'f' ? static_cast<char>(c - 32) : c; };
    return a.size() == 16 && b.size() == 16 && std::equal(a.begin(), a.end(), b.begin(), [&](char x, char y) { return upper(x) == upper(y); });
}
const nxt::Game* byId(std::string_view id) {
    for (const auto& game : state.games) if (sameId(game.id, id)) return &game;
    return nullptr;
}
const nxt::Game* byName(std::string_view name) {
    const auto wanted = folded(name);
    if (wanted.empty()) return nullptr;
    for (const auto& game : state.games) if (folded(game.name) == wanted) return &game;
    return nullptr;
}

// What launchme says about a game's mods is known only while its page is open: remembered for the badges and the list.
fs::path installedFile() { return state.data / "installed.txt"; }
bool isInstalled(const nxt::Game& game) { return std::find(state.installed.begin(), state.installed.end(), game.id) != state.installed.end(); }
void remember(const nxt::Game& game, bool here) {
    if (isInstalled(game) == here) return;
    if (here) state.installed.push_back(game.id); else std::erase(state.installed, game.id);
    std::ofstream out(installedFile(), std::ios::binary);
    for (const auto& id : state.installed) out << id << '\n';
}
void readInstalled() {
    std::ifstream in(installedFile(), std::ios::binary);
    for (std::string line; std::getline(in, line) && state.installed.size() < 5000;) if (line.size() == 16) state.installed.push_back(line);
}

json::Value request(std::string id, const std::string& url, std::string file, std::string status, uint64_t bytes = 0) {
    auto one = json::object();
    one.properties["id"] = json::string(std::move(id));
    one.properties["url"] = json::string(url);
    one.properties["file"] = json::string(std::move(file));
    if (bytes) one.properties["size"] = json::number(static_cast<double>(bytes)); // launchme shows how much is here.
    auto out = json::object();
    out.properties["requests"] = json::array();
    out.properties["requests"].elements.push_back(std::move(one));
    out.properties["status"] = json::string(std::move(status));
    return out;
}
json::Value getCatalogue(const Request& r) {
    return request("catalogue", nxt::catalogue_url, "catalog.part", say(r, "Pobieranie listy tłumaczeń…", "Downloading the list of translations…"));
}
// The answer to one of our requests; null when it was not asked for.
const json::Value* answered(const Request& r, std::string_view id) {
    const auto& responses = field(r.params, "responses");
    if (responses.type != json::Value::Type::array) return nullptr;
    for (const auto& one : responses.elements) if (text(one, "id") == id) return &one;
    return nullptr;
}

const json::Value* installed(const Request& r) {
    const auto& mods = field(field(r.params, "game"), "mods");
    if (mods.type == json::Value::Type::array)
        for (const auto& mod : mods.elements) if (text(mod, "name") == mod_name) return &mod;
    return nullptr;
}

void about(Page& page, const Request& r) {
    page.section(say(r, "Skąd to jest", "Where it comes from"));
    page.link("NXTranslate", say(r, "Tieru i autorzy tłumaczeń. Launchme tylko pobiera je z ich wydań.", "Tieru and the translations' authors. Launchme only downloads them from their releases."), home);
}

// `listed`: opened from the list (`show.<title ID>`), and Back returns there; the game may not be in the library.
json::Value gamePage(const Request& r, const nxt::Game* listed = nullptr) {
    const auto& game = field(r.params, "game");
    const auto name = text(game, "name"), id = text(game, "titleId");
    Page page(say(r, "Polskie tłumaczenie", "Polish translation"));
    page.value.properties["dialog"] = json::boolean(true);
    const auto* found = listed ? listed : id.empty() ? byName(name) : byId(id);
    if (listed) page.value.properties["back"] = json::string("list");
    page.section(found ? found->name : name);
    if (!found) {
        page.row(say(r, "Nie ma jeszcze tłumaczenia tej gry", "This game has no translation yet"), say(r, "Lista zmienia się często, zajrzyj tu później.", "The list changes often: look here later."));
        about(page, r);
        return page.response();
    }
    page.row(say(r, "Autor: ", "By ") + found->author, say(r, "Dla wersji gry: ", "For game version: ") + found->versions + " · " + size(r, found->size));
    const auto* mod = installed(r);
    if (listed && text(game, "key").empty())
        page.row(say(r, "Nie masz tej gry w bibliotece", "This game is not in your library"), say(r, "Dodaj ją w Ustawieniach → Emulacja, a tłumaczenie zainstalujesz stąd.", "Add it in Settings → Emulation, and install the translation from here."));
    else if (listed && !id.empty() && !sameId(id, listed->id))
        page.row(say(r, "Twoje wydanie gry ma inne ID", "Your release of the game has another ID"), say(r, "Tłumaczenie jest dla ID ", "The translation is for ID ") + listed->id);
    else if (!flag(game, "modsReady"))
        page.row(say(r, "Nie znaleziono folderu modów emulatora", "The emulator's folder for mods was not found"),
                 say(r, "Uruchom grę raz w emulatorze i sprawdź, czy jej plik ma ID w nazwie.", "Start the game once in the emulator, and check that its file has the ID in its name."));
    else {
        remember(*found, mod != nullptr);
        if (!mod) page.command(say(r, "Zainstaluj tłumaczenie", "Install the translation"), say(r, "Gra pozostanie bez zmian: tłumaczenie to mod, który można wyłączyć.", "The game stays as it is: the translation is a mod you can switch off."), "install");
        else if (text(*mod, "version") != found->package) page.command(say(r, "Zaktualizuj tłumaczenie", "Update the translation"), say(r, "Autor wydał nową wersję: ", "There is a new release: ") + found->release, "install");
        else page.row(say(r, "Zainstalowane i aktualne", "Installed and up to date"), found->release);
        if (mod) page.command(say(r, "Usuń tłumaczenie", "Remove the translation"), {}, "remove");
    }
    if (found->source.starts_with("https://")) page.link(say(r, "Strona tłumaczenia", "The translation's page"), found->source.substr(8, found->source.find('/', 8) - 8), found->source);
    about(page, r);
    return page.response();
}

json::Value listPage(const Request& r) {
    Page page("NXTranslate");
    page.value.properties["tiled"] = json::boolean(true);
    page.value.properties["posters"] = json::boolean(true);
    const auto query = folded(text(r.params, "query"));
    auto search = json::object();
    search.properties["command"] = json::string("list");
    search.properties["placeholder"] = json::string(say(r, "Szukaj gry", "Search for a game"));
    search.properties["query"] = json::string(text(r.params, "query"));
    page.value.properties["search"] = std::move(search);
    const auto line = [&](const nxt::Game& game) { return game.author + say(r, " · gra ", " · game ") + game.versions + " · " + size(r, game.size); };
    std::vector<const nxt::Game*> yours;
    page.section(say(r, "Twoje gry", "Your games"), say(r, "Żadna gra z listy nie jest w Twojej bibliotece.", "None of these games is in your library."));
    const auto& library = field(r.params, "library");
    if (library.type == json::Value::Type::array)
        for (const auto& game : library.elements) {
            if (text(game, "platform") != "Switch") continue;
            const auto* found = byName(text(game, "name"));
            if (!found || std::find(yours.begin(), yours.end(), found) != yours.end() || folded(found->name).find(query) == std::string::npos) continue;
            yours.push_back(found);
            auto& tile = page.tile(found->name, line(*found), "show." + found->id, text(game, "key"), "Switch");
            if (isInstalled(*found)) tile.properties["badge"] = json::string(say(r, "Zainstalowane", "Installed"));
        }
    page.section(say(r, "Wszystkie", "All of them"));
    for (const auto& game : state.games)
        if (std::find(yours.begin(), yours.end(), &game) == yours.end() && folded(game.name).find(query) != std::string::npos)
            page.tile(game.name, line(game), "show." + game.id, {}, "Switch");
    about(page, r);
    return page.response();
}

// For the badges and the line on a game's page: which games of the library have a translation, and which have it installed.
json::Value news(const Request& r) {
    auto out = json::object();
    auto& list = out.properties["badges"] = json::array();
    const auto& library = field(r.params, "library");
    if (library.type == json::Value::Type::array)
        for (const auto& game : library.elements) {
            const auto* found = byName(text(game, "name"));
            if (!found || text(game, "platform") != "Switch") continue;
            auto one = json::object();
            one.properties["gameKey"] = json::string(text(game, "key"));
            one.properties["label"] = json::string(say(r, "Polskie tłumaczenie", "Polish translation"));
            one.properties["tip"] = json::string(say(r, "Dostępne polskie tłumaczenie, autor: ", "A Polish translation is available, by ") + found->author);
            one.properties["installed"] = json::boolean(isInstalled(*found));
            list.elements.push_back(std::move(one));
        }
    return out;
}

json::Value command(const Request& r) {
    std::error_code ec;
    if (const auto* got = answered(r, "catalogue")) {
        const auto part = state.data / "catalog.part";
        if (flag(*got, "ok") && nxt::signedByAuthor(readFile(part, 64 << 20))) fs::rename(part, catalogueFile(), ec);
        else fs::remove(part, ec); // The last good list stays.
        if (!readCatalogue() && r.command == "news") return json::object(); // Asked quietly: another time.
        if (!state.read) return message(say(r, "Nie udało się pobrać listy tłumaczeń. Sprawdź połączenie.", "The list of translations could not be downloaded. Check the connection."));
    } else if (!answered(r, "package") && (flag(r.params, "refresh") || !fresh() || (!state.read && !readCatalogue()))) return getCatalogue(r);

    if (r.command == "list") return listPage(r);
    if (r.command == "news") return news(r);
    if (r.command.starts_with("show.")) if (const auto* game = byId(std::string_view(r.command).substr(5))) return gamePage(r, game);
    if (r.command == "remove") {
        auto out = json::object();
        out.properties["mod"] = json::object();
        out.properties["mod"].properties["action"] = json::string("remove");
        out.properties["mod"].properties["name"] = json::string(mod_name);
        if (const auto* found = byId(text(field(r.params, "game"), "titleId"))) remember(*found, false);
        out.properties["message"] = json::string(say(r, "Usunięto tłumaczenie", "The translation was removed"));
        return out;
    }
    if (r.command == "install") {
        const auto& game = field(r.params, "game");
        const auto id = text(game, "titleId");
        const auto* found = id.empty() ? byName(text(game, "name")) : byId(id);
        if (!found) return gamePage(r);
        const auto* got = answered(r, "package");
        if (!got) return request("package", nxt::packageUrl(*found), "package.part", say(r, "Pobieranie tłumaczenia…", "Downloading the translation…"), found->size); // A package is its files one after another.
        const auto part = state.data / "package.part", folder = state.data / "ready";
        const bool good = flag(*got, "ok") && nxt::unpack(*found, part, folder);
        fs::remove(part, ec);
        if (!good) return message(say(r, "Pobrane tłumaczenie jest niepełne. Spróbuj ponownie.", "The download is not complete. Try again."));
        auto out = json::object();
        auto& mod = out.properties["mod"] = json::object();
        mod.properties["action"] = json::string("install");
        mod.properties["name"] = json::string(mod_name);
        mod.properties["version"] = json::string(found->package);
        mod.properties["folder"] = json::string("ready");
        remember(*found, true);
        out.properties["message"] = json::string(say(r, "Zainstalowano tłumaczenie. Autor: ", "The translation is installed. By ") + found->author);
        return out;
    }
    return gamePage(r);
}

json::Value handle(const Request& r) {
    if (r.method == "activate") { state = {}; state.data = path(text(r.params, "dataDirectory")); readInstalled(); return json::object(); }
    if (r.method == "deactivate") { state = {}; return json::object(); }
    if (r.method == "command") return command(r);
    return json::object();
}
} // namespace

LAUNCHME_PLUGIN(handle)
