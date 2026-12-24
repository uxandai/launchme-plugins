#pragma once
// What scskiller.exe prints (its source: src/SCSKiller.Cli/Program.cs, read at 1.4.11). It has no JSON and promises no form,
// so everything here takes what it knows and leaves the rest as the program wrote it.
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace scskiller {
struct Game {
    std::string status; // Ready, Stale, Warmed, NeedsRecording, NeedsOfflineSession, NeedsSteamStart, Unsupported or a newer one.
    std::string id;     // steam:2909400
    std::string name;
    std::string labels; // "[Easy Anti-Cheat]  [cache 1.2 GB]"
    std::string reason;
    bool operator==(const Game&) const = default;
};
struct Scan { std::string gpu; std::vector<Game> games; };
Scan readScan(std::string_view text);

struct Progress {
    std::string id, stage, detail; // Warming, "1200/5000 (0 failed) 80/s"
    int percent = -1;              // -1: the line gives none.
};
std::optional<Progress> readProgress(std::string_view text); // The last line that says how the compile goes.
std::string lastError(std::string_view text);                // The last "error: …" without the word, or nothing.

// The library's game among those SCSKiller found: by the store's identifier, then by the same name.
const Game* match(const std::vector<Game>& games, std::string_view key, std::string_view name);
bool safeId(std::string_view id); // May go on a command line.
} // namespace scskiller
