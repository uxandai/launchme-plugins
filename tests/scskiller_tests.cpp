// What the plugin reads out of SCSKiller's lines (their forms are from its source, 1.4.11), and its pages without SCSKiller.
#include "../plugins/scskiller/output.hpp"
#include "../sdk/launchme_plugin.h"

#include <cstdio>
#include <string>

extern "C" const LaunchmePluginV1* LAUNCHME_CALL launchme_plugin_v1(uint32_t abi);

namespace {
int failures = 0;
void check(bool good, const char* what) { if (!good) { std::printf("FAILED: %s\n", what); ++failures; } }
std::string ask(const std::string& request) {
    std::string answer;
    launchme_plugin_v1(LAUNCHME_PLUGIN_ABI)->invoke(request.data(), static_cast<uint32_t>(request.size()),
        [](void* context, const char* bytes, uint32_t length) { static_cast<std::string*>(context)->assign(bytes, length); }, &answer);
    return answer;
}
}

int main() {
    using namespace scskiller;
    const auto scan = readScan("GPU: NVIDIA GeForce RTX 5070, driver 621.01 (Rtx50)\r\n"
        "a note about the driver: read it\r\n"
        "Ready               steam:2909400            FINAL FANTASY VII REBIRTH  [known stutter: severe]  [cache 1.2 GB]  - 52,311 pipelines from the game's files\r\n"
        "               middleware: DLSS\r\n"
        "Warmed              epic:Sugar               Hogwarts Legacy\xE2\x84\xA2  - warmed for this driver\r\n"
        "NeedsRecording      gog:1207658924           Game - The Sequel  [Easy Anti-Cheat]  - nothing recorded yet\r\n"
        "SomethingNew        ubisoft:46               Odd One\r\n");
    check(scan.gpu == "NVIDIA GeForce RTX 5070, driver 621.01 (Rtx50)" && scan.games.size() == 4, "the card and four games");
    check(scan.games[0] == Game{"Ready", "steam:2909400", "FINAL FANTASY VII REBIRTH", "[known stutter: severe]  [cache 1.2 GB]", "52,311 pipelines from the game's files"}, "a whole line");
    check(scan.games[2].name == "Game - The Sequel" && scan.games[2].labels == "[Easy Anti-Cheat]", "a hyphen in the name");
    check(scan.games[3].status == "SomethingNew" && scan.games[3].reason.empty(), "a status nobody has heard of");
    check(match(scan.games, "steam:2909400", "") == &scan.games[0] && match(scan.games, "epic:other", "hogwarts legacy") == &scan.games[1] && !match(scan.games, "steam:1", "Hogwarts"), "finding a game");
    auto twins = scan.games; twins[1].name = twins[2].name;
    check(!match(twins, "x:1", "Game: The Sequel"), "two of one name");

    check(cacheSize(scan.games[0]) == "1.2 GB" && cacheSize(scan.games[1]).empty(), "the size of the cache");
    // As Program.cs writes it at 1.4.11, a compiled and played game.
    const std::string status = "FINAL FANTASY VII REBIRTH (steam:2909400, Steam)\r\n"
        "  install    D:\\Games\\FF7R\r\n  runs as    not seen yet, warms stage ff7.exe\r\n  shaders    52311\r\n"
        "  estimate   1.2 GB of cache, 0:12:33\r\n  careful    - (AMD only)\r\n"
        "  warmed     2026-12-24 12:00 for driver 621.01 in 0:10:05, 3 failed\r\n"
        "  covered    87% for DirectX 12, 1,204 of those not compiled\r\n"
        "  cache      1.4 GB on disk, 0.9 GB in use (driver-cache files its warms or the game had open)\r\n"
        "  last play  1:02:03, 5000 pipelines: 20 from the game's library, 4900 cache hits, 80 compiles (worst 41.5 ms), 7 compiles while the game started or loaded\r\n";
    const auto d = readDetails(status, "steam:2909400");
    check(d && d->covered == 87 && d->api == "DirectX 12" && d->shaders == "52311" && d->estimate == "1.2 GB" && d->time == "0:12:33", "a game's details");
    check(d && d->warmed == "2026-12-24 12:00" && d->driver == "621.01" && d->took == "0:10:05" && d->cache == "1.4 GB", "its last compile");
    check(d && d->played == "1:02:03" && d->pipelines == "5000" && d->hits == "4900" && d->compiles == "80" && d->worst == "41.5", "its last play");
    const auto fresh = readDetails("One (steam:1, Steam)\n  shaders    -\n  estimate   - of cache, -\n  warmed     never\n  covered    - for -\n  cache      -\n  last play  -\n", "steam:1");
    check(fresh && fresh->covered == -1 && fresh->api.empty() && fresh->shaders.empty() && fresh->estimate.empty() && fresh->warmed.empty() && fresh->cache.empty() && fresh->played.empty(), "a game it knows little of");
    check(!readDetails(status, "steam:1") && !readDetails("error: no game matches 'a'\n", "steam:1"), "another game's details");

    const auto now = readProgress("GPU\n14:05:59 steam:1 Indexing 3/20 packages\n14:06:02 steam:1 Warming 1200/5000 (0 failed) 80/s\nstopping (in-flight compiles finish)...\n");
    check(now && now->id == "steam:1" && now->stage == "Warming" && now->percent == 24 && now->detail == "1200/5000 (0 failed) 80/s", "progress");
    const auto plan = readProgress("14:06:02 steam:1 Planning 50.0% 5/10 reading");
    check(plan && plan->percent == 50, "progress with a percentage of its own");
    const auto wait = readProgress("14:06:02 steam:1 Waiting - another compile runs");
    check(wait && wait->stage == "Waiting" && wait->detail == "another compile runs" && wait->percent == -1, "waiting and why");
    const auto save = readProgress("14:06:02 steam:1 Saving: the driver writes its cache, 0:12");
    check(save && save->stage == "Saving" && save->percent == -1, "saving");
    check(!readProgress("") && !readProgress("nothing to compile\n") && lastError("x\nerror: no game matches 'a'\r\n") == "no game matches 'a'", "no progress, an error");
    check(safeId("steam:2909400") && safeId("xbox:A.B_8wekyb3d8bbwe") && !safeId("a\" --x") && !safeId("--all-ready") && !safeId(""), "what may go on a command line");

    check(versionOf("v1.4.11") == "1.4.11" && versionOf("1.4.11+39e5a38\r\n") == "1.4.11" && versionOf("error: x").empty() && versionOf("").empty() && versionOf("1..2").empty(), "a version");
    check(newer("1.4.11", "1.4.9") && newer("1.5", "1.4.11") && !newer("1.4.11", "1.4.11") && !newer("1.4", "1.4.0") && !newer("1.4.9", "1.4.11"), "a newer version");

    check(ask(R"({"method":"activate","params":{"dataDirectory":"."}})") == "{}", "activate");
#ifndef _WIN32
    const auto page = ask(R"({"method":"command","language":"en","params":{"command":"game","game":{"key":"steam:620","name":"Portal 2"}}})");
    check(page.find("SCSKiller is needed") != std::string::npos && page.find("releases/latest") != std::string::npos, "without SCSKiller");
#endif
    const auto get = [](const std::string& more) { return ask(R"({"method":"command","language":"en","params":{"command":"get")" + more + "}}"); };
    check(get("").find("api.github.com/repos/BlueHeisenberg/SCSKiller/releases/latest") != std::string::npos, "asks for the newest release");
    const auto release = [&](const std::string& url, const std::string& digest) {
        return get(R"(,"responses":[{"id":"release","ok":true,"body":"{\"tag_name\":\"v1.4.11\",\"assets\":[{\"name\":\"SCSKiller-Setup.exe\",\"size\":126209702,\"digest\":\")" + digest + R"(\",\"browser_download_url\":\")" + url + R"(\"}]}"}])");
    };
    const std::string sum(64, 'a'), own = "https://github.com/BlueHeisenberg/SCSKiller/releases/download/v1.4.11/SCSKiller-Setup.exe";
    const auto fetch = release(own, "sha256:" + sum);
    check(fetch.find("\"requests\"") != std::string::npos && fetch.find(sum) != std::string::npos && fetch.find("126209702") != std::string::npos, "the installer with its sum and size");
    check(release("https://github.com/someone/else/releases/download/x/SCSKiller-Setup.exe", "sha256:" + sum).find("\"requests\"") == std::string::npos, "not from anywhere else");
    check(release(own, "").find("\"requests\"") == std::string::npos, "not without a sum");
    check(get(R"(,"responses":[{"id":"setup","ok":false}])").find("could not be fetched") != std::string::npos, "a broken file is not opened");
    check(ask(R"({"method":"deactivate","params":{}})") == "{}", "deactivate");
    if (!failures) std::printf("SCSKiller: all good\n");
    return failures;
}
