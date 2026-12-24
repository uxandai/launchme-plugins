// Stands in for scskiller.exe in scskiller_tool_tests: the same kind of lines, and it ends by itself after Ctrl+C.
#include <windows.h>

#include <cstdio>
#include <cstring>

static volatile LONG asked = 0;
static BOOL WINAPI control(DWORD kind) { if (kind != CTRL_C_EVENT) return FALSE; InterlockedExchange(&asked, 1); return TRUE; }

int main(int count, char** words) {
    setvbuf(stdout, nullptr, _IONBF, 0);
    if (count > 1 && !std::strcmp(words[1], "--version")) { std::printf("1.4.11\r\n"); return 0; }
    if (count > 1 && !std::strcmp(words[1], "scan")) {
        std::printf("GPU: Test card, driver 1.0 (Test)\r\nReady               steam:1                  One  - ready\r\n");
        return 0;
    }
    if (count > 2 && !std::strcmp(words[1], "status")) {
        std::printf("One (%s, Steam)\r\n  shaders    12\r\n  covered    87%% for DirectX 12\r\n", words[2]);
        return 0;
    }
    if (count < 3 || std::strcmp(words[1], "compile")) { std::fprintf(stderr, "error: unknown command\r\n"); return 1; }
    SetConsoleCtrlHandler(control, TRUE);
    for (int i = 0; i < 600; ++i) {
        std::printf("12:00:00 %s Warming %d/600 (0 failed) 10/s%s\r\n", words[2], i, count > 3 ? words[3] : "");
        if (asked) { std::printf("stopping\r\n"); Sleep(300); std::printf("12:00:01 %s Stopped\r\n", words[2]); return 1; }
        Sleep(100);
    }
    return 0;
}
