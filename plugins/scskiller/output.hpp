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

// `status <game>`: what it knows of one game. Empty and -1: it gives none ("-").
struct Details {
    std::string shaders, api;            // "52311", "DirectX 12"
    int covered = -1;                    // Of the game's plan, in percent: in the driver's cache once compiled, before that what a compile would give.
    std::string estimate, time;          // "1.2 GB" and "0:12:33" a compile would take.
    std::string warmed, driver, took;    // "2026-12-24 12:00", "621.01", "0:12:33"
    std::string cache;                   // "1.2 GB"
    std::string played, pipelines, hits, compiles, worst; // The last play its recorder saw: "1:02:03", "5000", "4900", "80", "41.5"
};
std::optional<Details> readDetails(std::string_view text, std::string_view id); // Nothing when it is not about that game.

struct Progress {
    std::string id, stage, detail; // Warming, "1200/5000 (0 failed) 80/s"
    int percent = -1;              // -1: the line gives none.
};
std::optional<Progress> readProgress(std::string_view text); // The last line that says how the compile goes.
std::string lastError(std::string_view text);                // The last "error: …" without the word, or nothing.

// "1.4.11", also out of "v1.4.11" and "1.4.11+abc"; empty: no version.
std::string versionOf(std::string_view text);
bool newer(std::string_view one, std::string_view than);

// The library's game among those SCSKiller found: by the store's identifier, then by the same name.
const Game* match(const std::vector<Game>& games, std::string_view key, std::string_view name);
std::string cacheSize(const Game& game); // "1.2 GB" of its labels, or nothing.
bool safeId(std::string_view id); // May go on a command line.
} // namespace scskiller
