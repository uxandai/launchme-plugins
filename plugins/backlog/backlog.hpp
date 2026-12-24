#pragma once
// The lists themselves: what is written down for each game, and the file it is kept in.
#include "json.hpp"

#include <array>
#include <cstdint>
#include <map>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace backlog {
enum class State { want, playing, paused, done, dropped };
inline constexpr int state_count = 5;
inline constexpr std::array<const char*, state_count> state_ids{"want", "playing", "paused", "done", "dropped"}; // Kept in the file: never rename.
inline constexpr std::array<const char*, state_count> state_icons{"bookmark", "play", "pause", "check", "cross"}; // SDK 4's names.
const char* name(State state, bool polish);
std::optional<State> stateOf(std::string_view id);

struct Entry {
    State state = State::want;
    std::string name;     // For a game that has left the library.
    int64_t since = 0;    // When it came to this list (Unix seconds).
    bool operator==(const Entry&) const = default;
};
using Games = std::map<std::string, Entry>; // By launchme's key of the game.

std::string write(const Games& games);
std::optional<Games> read(std::string_view document); // Nothing when it is not our file; unknown states are left out.

// The games of one list, the last ones added first.
std::vector<const Games::value_type*> listed(const Games& games, State state);
// A game waiting on a list and started since then is being played now. True when anything moved.
struct Played { std::string key; int64_t at = 0; };
bool follow(Games& games, const std::vector<Played>& played, int64_t now);
// One of those waiting, by `random` (any number); the installed ones first. Null when none waits.
const Games::value_type* pick(const Games& games, const std::vector<std::string>& installed, uint64_t random);
} // namespace backlog
