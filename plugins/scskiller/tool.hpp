#pragma once
// scskiller.exe on this computer. It writes into a file in the plugin's folder and not into a pipe, and is never killed: the
// graphics driver saves its shaders only when a compile ends by itself. So a compile goes on when launchme closes, and the
// next launchme sees it: the file is still held open.
#include <filesystem>
#include <optional>
#include <string>

namespace scskiller::tool {
enum class Job { scan, compile, status };
void open(const std::filesystem::path& folder); // The plugin's own.
void close();
bool installed();
bool running(Job job);
bool start(Job job, const std::string& id = {}, bool gentle = false); // The game's id, checked with safeId; a compile without one: every game that is ready.
bool stop();                                                          // As Ctrl+C: what is being compiled is finished first.
std::string output(Job job);                                          // Both streams, the last 256 KiB; empty: never run.
std::optional<int> exitCode(Job job);                                 // Only when this launchme started it.
void forget(Job job);
} // namespace scskiller::tool
