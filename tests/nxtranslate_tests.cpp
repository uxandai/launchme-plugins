// The plugin through its C ABI, as launchme calls it. Without arguments: a small feed made here (not signed, so refused by
// the plugin itself; its reading and unpacking are tried directly). With <catalog-v5.nxt>: the author's real one.
#include "../plugins/nxtranslate/feed.hpp"
#include "../sdk/plugin.hpp"

#include <fstream>
#include <iostream>
#include <iterator>

namespace fs = std::filesystem;
namespace {
json::Value call(const json::Value& request) {
    const auto* api = launchme_plugin_v1(LAUNCHME_PLUGIN_ABI);
    const auto bytes = json::serialize(request);
    std::string out;
    api->invoke(bytes.data(), static_cast<uint32_t>(bytes.size()), [](void* to, const char* text, uint32_t size) { static_cast<std::string*>(to)->assign(text, size); }, &out);
    return json::parse(out).value_or(json::Value{});
}
json::Value request(const char* method, const char* command, json::Value game = {}) {
    auto out = json::object();
    out.properties["method"] = json::string(method);
    out.properties["locale"] = json::string("en");
    out.properties["settings"] = json::object();
    auto& params = out.properties["params"] = json::object();
    params.properties["command"] = json::string(command);
    if (game.type == json::Value::Type::object) params.properties["game"] = std::move(game);
    return out;
}
json::Value game(const char* name, const char* id) {
    auto out = json::object();
    out.properties["key"] = json::string("custom:1"); out.properties["name"] = json::string(name); out.properties["platform"] = json::string("Switch");
    out.properties["titleId"] = json::string(id); out.properties["modsReady"] = json::boolean(true);
    return out;
}
void answer(json::Value& to, const char* id, bool ok) {
    auto one = json::object();
    one.properties["id"] = json::string(id); one.properties["ok"] = json::boolean(ok);
    auto& all = to.properties["params"].properties["responses"] = json::array();
    all.elements.push_back(std::move(one));
}
std::string read(const fs::path& file) { std::ifstream in(file, std::ios::binary); return {std::istreambuf_iterator<char>(in), {}}; }
void write(const fs::path& file, std::string_view text) { fs::create_directories(file.parent_path()); std::ofstream(file, std::ios::binary) << text; }

int feed(const fs::path& root) {
    if (nxt::sha256("abc") != "ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad") return 1;
    for (const auto* good : {"a", "Message/Dialog_EUen.sarc.zs", "en.lproj/x"}) if (!nxt::safePath(good)) return 2;
    for (const auto* bad : {"", "/a", "a/", "../a", "a/../b", "a//b", "a\\b", "C:/a", "a/.", "a./b"}) if (nxt::safePath(bad)) return 3;
    const std::string one = "first", two = "second file";
    const auto manifest = [&](const std::string& path, size_t total) {
        return "NXT-ROMFS-1\n0100000000010000\nAuthor\nRelease 1\n1.0.0\npl\nhttps://example.org/x\n" + std::string(64, 'a') + "\n2\n" + std::to_string(total) + "\n" +
               nxt::sha256(one) + "\t" + std::to_string(one.size()) + "\tText/a.bin\n" + nxt::sha256(two) + "\t" + std::to_string(two.size()) + "\t" + path + "\n";
    };
    const auto text = manifest("Text/b.bin", one.size() + two.size());
    const auto made = std::string(64, 's') + "NXT-FEED-1\n0100000000010000 " + std::to_string(text.size()) + " Some Game\n" + text;
    const auto games = nxt::parse(made, false);
    if (!games || games->size() != 1 || games->front().name != "Some Game" || games->front().files.size() != 2 || games->front().package != nxt::sha256(text)) return 4;
    if (nxt::parse(made) || nxt::parse(made.substr(0, made.size() - 1), false) || nxt::manifest(manifest("../b.bin", one.size() + two.size())) || nxt::manifest(manifest("b", 3))) return 5;
    const auto package = root / "x.nxt";
    write(package, one + two);
    if (!nxt::unpack(games->front(), package, root / "ready") || read(root / "ready" / "romfs" / "Text" / "b.bin") != two) return 6;
    write(package, one + "Second file");
    if (nxt::unpack(games->front(), package, root / "ready") || fs::exists(root / "ready")) return 7; // Another content: nothing stays.
    write(package, one);
    return nxt::unpack(games->front(), package, root / "ready") ? 8 : 0;
}

int plugin_answers(const fs::path& root, const char* real) {
    const auto data = root / "data";
    fs::create_directories(data);
    auto activate = request("activate", "");
    activate.properties["params"].properties["dataDirectory"] = json::string(data.string());
    call(activate);
    auto open = request("command", "open", game("Animal Crossing: New Horizons", "01006F8002326000"));
    const auto asks = call(open);
    if (plugin::field(asks, "requests").elements.size() != 1 || plugin::text(plugin::field(asks, "requests").elements[0], "file") != "catalog.part") return 20;
    // Not the author's: refused, and nothing is kept.
    write(data / "catalog.part", "made up");
    answer(open, "catalogue", true);
    if (plugin::text(call(open), "message").empty() || fs::exists(data / "catalog-v5.nxt") || fs::exists(data / "catalog.part")) return 21;
    if (!real) return 0;
    write(data / "catalog.part", read(real));
    const auto page = call(open);
    const auto& sections = plugin::field(plugin::field(page, "page"), "sections").elements;
    if (sections.empty() || plugin::text(sections[0], "title") != "Animal Crossing: New Horizons") return 22;
    auto install = request("command", "install", game("Animal Crossing: New Horizons", "01006f8002326000"));
    const auto package = call(install);
    if (plugin::field(package, "requests").elements.empty() || plugin::text(plugin::field(package, "requests").elements[0], "url").find("/feed/6d3f5bebf0ae") == std::string::npos) return 23;
    write(data / "package.part", "cut");
    answer(install, "package", true);
    if (!plugin::field(call(install), "mod").properties.empty()) return 24;
    const auto none = call(request("command", "open", game("Some Unknown Game", "0100000000000001")));
    if (json::serialize(none).find("no translation yet") == std::string::npos) return 25;
    const auto list = call(request("command", "list"));
    if (plugin::field(plugin::field(list, "page"), "sections").elements.at(1).properties.at("items").elements.size() < 50) return 26;
    // The library's games first, with their own covers; a tile opens the game's page and Back returns to the list.
    const auto with_library = [&](json::Value to) {
        auto& library = to.properties["params"].properties["library"] = json::array();
        library.elements.push_back(game("Animal Crossing: New Horizons", ""));
        auto pc = game("Animal Crossing: New Horizons", ""); pc.properties["platform"] = json::string("GameCube"); pc.properties["key"] = json::string("custom:2");
        library.elements.push_back(pc); library.elements.push_back(game("Some Unknown Game", ""));
        return to;
    };
    const auto tiles = [&] { return plugin::field(plugin::field(plugin::field(call(with_library(request("command", "list"))), "page"), "sections").elements.at(0), "items").elements; };
    const auto yours = tiles();
    if (yours.size() != 1 || !plugin::flag(yours[0], "tile") || plugin::text(yours[0], "gameKey") != "custom:1" || plugin::text(yours[0], "command") != "show.01006F8002326000" || yours[0].get("badge")) return 27;
    auto show = request("command", "show.01006F8002326000", game("Animal Crossing: New Horizons", "01006F8002326000"));
    if (plugin::text(plugin::field(call(show), "page"), "back") != "list" || json::serialize(call(show)).find("Install the translation") == std::string::npos) return 28;
    if (json::serialize(call(request("command", "show.01006F8002326000"))).find("not in your library") == std::string::npos) return 29;
    if (json::serialize(call(request("command", "show.01006F8002326000", game("Animal Crossing: New Horizons", "0100000000000001")))).find("another ID") == std::string::npos) return 30;
    // The badges: a translation to get, then one that is there, as the game's page was told; remembered between the runs.
    const auto badge = [&] { return plugin::field(call(with_library(request("command", "news"))), "badges").elements; };
    if (badge().size() != 1 || plugin::flag(badge()[0], "installed") || plugin::text(badge()[0], "gameKey") != "custom:1") return 31;
    auto has = game("Animal Crossing: New Horizons", "01006F8002326000");
    auto mod = json::object(); mod.properties["name"] = json::string("NXTranslate"); mod.properties["version"] = json::string("x");
    has.properties["mods"] = json::array(); has.properties["mods"].elements.push_back(mod);
    call(request("command", "open", has));
    call(activate);
    if (!plugin::flag(badge()[0], "installed") || !tiles()[0].get("badge")) return 32;
    call(request("command", "open", game("Animal Crossing: New Horizons", "01006F8002326000")));
    if (plugin::flag(badge()[0], "installed")) return 33;
    std::cout << json::serialize(page) << '\n';
    return 0;
}
} // namespace

int main(int count, char** arguments) {
    const auto root = fs::temp_directory_path() / "launchme-nxtranslate-tests";
    std::error_code ec;
    fs::remove_all(root, ec);
    fs::create_directories(root);
    int failed = feed(root);
    if (!failed) failed = plugin_answers(root, count > 1 ? arguments[1] : nullptr);
    fs::remove_all(root, ec);
    std::cout << (failed ? "failed at " + std::to_string(failed) : std::string("passed")) << '\n';
    return failed;
}
