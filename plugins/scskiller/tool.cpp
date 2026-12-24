#include "tool.hpp"

#include <array>
#include <fstream>
#include <iterator>
#include <system_error>
#include <utility>

#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <shellapi.h>
#endif

namespace fs = std::filesystem;
namespace scskiller::tool {
namespace {
fs::path folder;
fs::path log(Job job) { return folder / (job == Job::scan ? "scan.txt" : job == Job::status ? "status.txt" : job == Job::version ? "version.txt" : "compile.txt"); }
size_t slot(Job job) { return static_cast<size_t>(job); }
#ifdef _WIN32
struct Handle {
    HANDLE value = nullptr;
    Handle() = default;
    explicit Handle(HANDLE h) : value(h == INVALID_HANDLE_VALUE ? nullptr : h) {}
    Handle(Handle&& other) noexcept : value(std::exchange(other.value, nullptr)) {}
    Handle& operator=(Handle&& other) noexcept { std::swap(value, other.value); return *this; }
    ~Handle() { if (value) CloseHandle(value); }
    explicit operator bool() const { return value != nullptr; }
};
std::array<Handle, 4> processes;
fs::path pidFile() { return folder / "compile.pid"; }

fs::path program() {
    std::wstring local(32768, L'\0');
    const auto length = GetEnvironmentVariableW(L"LOCALAPPDATA", local.data(), static_cast<DWORD>(local.size()));
    if (!length || length >= local.size()) return {};
    local.resize(length);
    return fs::path(local) / L"SCSKiller.App" / L"current" / L"cli" / L"scskiller.exe"; // Where its installer puts it.
}
// The program holds its file open for writing and lets others only read it.
bool held(const fs::path& file) {
    const Handle probe(CreateFileW(file.c_str(), GENERIC_WRITE, FILE_SHARE_READ, nullptr, OPEN_EXISTING, 0, nullptr));
    return !probe && GetLastError() == ERROR_SHARING_VIOLATION;
}
#endif
} // namespace

void open(const fs::path& own) { folder = own; }

#ifdef _WIN32
void close() { for (auto& process : processes) process = {}; folder.clear(); }
bool installed() { std::error_code ec; const auto file = program(); return !file.empty() && fs::is_regular_file(file, ec); }

bool running(Job job) {
    if (folder.empty()) return false;
    if (const auto& process = processes[slot(job)]) return WaitForSingleObject(process.value, 0) == WAIT_TIMEOUT;
    return held(log(job));
}

bool start(Job job, const std::string& id, bool gentle) {
    if (folder.empty() || !installed() || running(job)) return false;
    const auto exe = program();
    std::wstring line = L"\"" + exe.wstring() + L"\" ";
    if (job == Job::scan) line += L"scan";
    else if (job == Job::version) line += L"--version";
    else if (job == Job::status) line += L"status \"" + std::wstring(id.begin(), id.end()) + L"\"";
    else line += L"compile " + (id.empty() ? std::wstring(L"--all-ready") : L"\"" + std::wstring(id.begin(), id.end()) + L"\"") + (gentle ? L" --idle" : L"");

    SECURITY_ATTRIBUTES inherit{sizeof(inherit), nullptr, TRUE};
    const Handle out(CreateFileW(log(job).c_str(), GENERIC_WRITE, FILE_SHARE_READ, &inherit, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr));
    const Handle in(CreateFileW(L"NUL", GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE, &inherit, OPEN_EXISTING, 0, nullptr));
    if (!out || !in) return false;

    // Only these two handles go to the program, none of launchme's.
    SIZE_T size = 0;
    InitializeProcThreadAttributeList(nullptr, 1, 0, &size);
    std::string room(size, '\0');
    STARTUPINFOEXW startup{};
    startup.lpAttributeList = reinterpret_cast<LPPROC_THREAD_ATTRIBUTE_LIST>(room.data());
    HANDLE passed[]{out.value, in.value};
    if (!InitializeProcThreadAttributeList(startup.lpAttributeList, 1, 0, &size)) return false;
    startup.StartupInfo.cb = sizeof(startup);
    startup.StartupInfo.dwFlags = STARTF_USESTDHANDLES;
    startup.StartupInfo.hStdInput = in.value;
    startup.StartupInfo.hStdOutput = startup.StartupInfo.hStdError = out.value;
    PROCESS_INFORMATION made{};
    // CREATE_NO_WINDOW: a console of its own that nobody sees, which stop() reaches.
    const bool good = UpdateProcThreadAttribute(startup.lpAttributeList, 0, PROC_THREAD_ATTRIBUTE_HANDLE_LIST, passed, sizeof(passed), nullptr, nullptr)
        && CreateProcessW(exe.c_str(), line.data(), nullptr, nullptr, TRUE, CREATE_NO_WINDOW | EXTENDED_STARTUPINFO_PRESENT, nullptr,
                          exe.parent_path().c_str(), &startup.StartupInfo, &made);
    DeleteProcThreadAttributeList(startup.lpAttributeList);
    if (!good) return false;
    CloseHandle(made.hThread);
    processes[slot(job)] = Handle(made.hProcess);
    if (job == Job::compile) std::ofstream(pidFile(), std::ios::trunc) << made.dwProcessId;
    return true;
}

bool stop() {
    if (!running(Job::compile)) return false;
    DWORD id = processes[slot(Job::compile)] ? GetProcessId(processes[slot(Job::compile)].value) : 0;
    if (!id) std::ifstream(pidFile()) >> id; // Started by an earlier launchme; its file is still held, so the number is its own.
    if (!id || GetConsoleWindow() || !AttachConsole(id)) return false;
    // Everyone on that console gets the Ctrl+C, launchme too while it is there.
    SetConsoleCtrlHandler(nullptr, TRUE);
    const bool sent = GenerateConsoleCtrlEvent(CTRL_C_EVENT, 0);
    Sleep(100); // It comes on a thread of its own.
    FreeConsole();
    SetConsoleCtrlHandler(nullptr, FALSE);
    return sent;
}

bool install(const fs::path& setup) {
    std::ofstream(fs::path(setup.wstring() + L":Zone.Identifier")) << "[ZoneTransfer]\r\nZoneId=3\r\nHostUrl=https://github.com/BlueHeisenberg/SCSKiller/releases\r\n";
    SHELLEXECUTEINFOW what{sizeof(what)};
    what.fMask = SEE_MASK_NOASYNC;
    what.lpVerb = L"open";
    what.lpFile = setup.c_str();
    what.nShow = SW_SHOWNORMAL;
    return ShellExecuteExW(&what) != FALSE;
}

std::optional<int> exitCode(Job job) {
    DWORD code = 0;
    const auto& process = processes[slot(job)];
    if (!process || WaitForSingleObject(process.value, 0) == WAIT_TIMEOUT || !GetExitCodeProcess(process.value, &code)) return std::nullopt;
    return static_cast<int>(code);
}
#else // The package is made for Windows only; elsewhere this is built for the tests.
void close() { folder.clear(); }
bool installed() { return false; }
bool running(Job) { return false; }
bool start(Job, const std::string&, bool) { return false; }
bool stop() { return false; }
bool install(const fs::path&) { return false; }
std::optional<int> exitCode(Job) { return std::nullopt; }
#endif

std::string output(Job job) {
    if (folder.empty()) return {};
    std::ifstream in(log(job), std::ios::binary | std::ios::ate);
    if (!in) return {};
    constexpr std::streamoff most = 256 * 1024;
    const auto size = static_cast<std::streamoff>(in.tellg());
    in.seekg(job == Job::compile && size > most ? size - most : 0); // A scan is needed whole.
    return {std::istreambuf_iterator<char>(in), {}};
}
void forget(Job job) { std::error_code ec; if (!running(job)) fs::remove(log(job), ec); }
} // namespace scskiller::tool
