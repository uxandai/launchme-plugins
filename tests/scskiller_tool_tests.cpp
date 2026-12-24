// Starting, finding again and stopping the program, with fake_scskiller.exe where SCSKiller's own would be. Windows only.
#include "../plugins/scskiller/output.hpp"
#include "../plugins/scskiller/tool.hpp"

#include <windows.h>

#include <cstdio>
#include <filesystem>
#include <functional>

namespace fs = std::filesystem;
using namespace scskiller;
using tool::Job;

static int failures = 0;
static void check(bool good, const char* what) { if (!good) { std::printf("FAILED: %s\n", what); ++failures; } }
static bool within(int seconds, const std::function<bool()>& what) {
    for (int i = 0; i < seconds * 20; ++i) { if (what()) return true; Sleep(50); }
    return false;
}

int main(int count, char** words) {
    if (count < 2) return 2;
    FreeConsole(); // launchme has none either.
    const auto root = fs::temp_directory_path() / "launchme-scskiller-tests", own = root / "plugin", there = root / "SCSKiller.App" / "current" / "cli";
    std::error_code ec;
    fs::remove_all(root, ec);
    fs::create_directories(own);
    SetEnvironmentVariableW(L"LOCALAPPDATA", root.c_str());
    tool::open(own);
    check(!tool::installed() && !tool::start(Job::scan), "without the program");
    fs::create_directories(there);
    fs::copy_file(words[1], there / "scskiller.exe");
    check(tool::installed(), "with the program");

    check(tool::start(Job::scan) && within(20, [] { return !tool::running(Job::scan); }), "a scan ends");
    const auto scan = readScan(tool::output(Job::scan));
    check(scan.gpu.starts_with("Test card") && scan.games.size() == 1 && tool::exitCode(Job::scan) == 0, "what the scan said");

    check(tool::start(Job::version) && within(20, [] { return !tool::running(Job::version); }) && versionOf(tool::output(Job::version)) == "1.4.11", "its version");
    check(tool::start(Job::status, "steam:1") && within(20, [] { return !tool::running(Job::status); }), "one game's details end");
    const auto details = readDetails(tool::output(Job::status), "steam:1");
    check(details && details->covered == 87 && details->shaders == "12" && readScan(tool::output(Job::scan)).games.size() == 1, "what it said, and the scan is still there");

    check(tool::start(Job::compile, "steam:1") && !tool::start(Job::compile, "steam:1"), "one compile at a time");
    check(within(20, [] { const auto now = readProgress(tool::output(Job::compile)); return now && now->id == "steam:1" && now->stage == "Warming"; }), "progress while it runs");
    tool::close(); // launchme closes and starts again.
    tool::open(own);
    check(tool::running(Job::compile) && !tool::exitCode(Job::compile), "still running for the next launchme");
    check(tool::stop(), "asked to stop");
    check(within(20, [] { return !tool::running(Job::compile); }), "stopped by itself");
    const auto last = readProgress(tool::output(Job::compile));
    check(last && last->stage == "Stopped", "and finished its work first");

    check(tool::start(Job::compile, "steam:1", true) && within(20, [] { return tool::output(Job::compile).find("--idle") != std::string::npos; }), "at low priority");
    check(tool::stop() && within(20, [] { return !tool::running(Job::compile); }) && tool::exitCode(Job::compile) == 1, "stopped by the one that started it");
    check(tool::start(Job::compile) && within(20, [] { return tool::output(Job::compile).find("--all-ready") != std::string::npos; }), "every game that is ready");
    check(tool::stop() && within(20, [] { return !tool::running(Job::compile); }), "and stopped");
    tool::close();
    if (!failures) std::printf("SCSKiller's program: all good\n");
    return failures;
}
