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

    check(ask(R"({"method":"activate","params":{"dataDirectory":"."}})") == "{}", "activate");
#ifndef _WIN32
    const auto page = ask(R"({"method":"command","language":"en","params":{"command":"game","game":{"key":"steam:620","name":"Portal 2"}}})");
    check(page.find("SCSKiller is needed") != std::string::npos && page.find("releases/latest") != std::string::npos, "without SCSKiller");
#endif
    check(ask(R"({"method":"deactivate","params":{}})") == "{}", "deactivate");
    if (!failures) std::printf("SCSKiller: all good\n");
    return failures;
}
