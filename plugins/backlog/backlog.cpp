#include "backlog.hpp"

#include <algorithm>
#include <iterator>

namespace backlog {
const char* name(State state, bool polish) {
    switch (state) {
    case State::want: return polish ? "Chcę zagrać" : "Want to play";
    case State::playing: return polish ? "Gram" : "Playing";
    case State::paused: return polish ? "Odłożone" : "On hold";
    case State::done: return polish ? "Ukończone" : "Finished";
    default: return polish ? "Porzucone" : "Dropped";
    }
}

std::optional<State> stateOf(std::string_view id) {
    for (int i = 0; i < state_count; ++i) if (state_ids[static_cast<size_t>(i)] == id) return static_cast<State>(i);
    return std::nullopt;
}

std::string write(const Games& games) {
    auto root = json::object();
    root.properties["format"] = json::number(1);
    auto& list = root.properties["games"] = json::object();
    for (const auto& [key, entry] : games) {
        auto one = json::object();
        one.properties["state"] = json::string(state_ids[static_cast<size_t>(entry.state)]);
        one.properties["name"] = json::string(entry.name);
        one.properties["since"] = json::number(static_cast<double>(entry.since));
        list.properties[key] = std::move(one);
    }
    return json::serialize(root);
}

std::optional<Games> read(std::string_view document) {
    const auto root = json::parse(document);
    const auto* list = root && root->type == json::Value::Type::object ? root->get("games") : nullptr;
    if (!list || list->type != json::Value::Type::object) return std::nullopt;
    Games games;
    for (const auto& [key, value] : list->properties) {
        const auto* state = value.get("state");
        const auto known = state ? stateOf(state->stringOr()) : std::nullopt;
        if (key.empty() || !known) continue;
        const auto *title = value.get("name"), *since = value.get("since");
        games[key] = {*known, title ? title->stringOr() : std::string{}, since ? static_cast<int64_t>(since->numeric) : 0};
    }
    return games;
}

std::vector<const Games::value_type*> listed(const Games& games, State state) {
    std::vector<const Games::value_type*> out;
    for (const auto& one : games) if (one.second.state == state) out.push_back(&one);
    std::stable_sort(out.begin(), out.end(), [](const auto* a, const auto* b) { return a->second.since > b->second.since; });
    return out;
}

bool follow(Games& games, const std::vector<Played>& played, int64_t now) {
    bool moved = false;
    for (const auto& one : played) {
        const auto found = games.find(one.key);
        if (found == games.end() || one.at <= found->second.since) continue;
        auto& entry = found->second;
        if (entry.state != State::want && entry.state != State::paused) continue; // Finished and dropped stay as they are.
        entry.state = State::playing;
        entry.since = std::max(now, one.at);
        moved = true;
    }
    return moved;
}

const Games::value_type* pick(const Games& games, const std::vector<std::string>& installed, uint64_t random) {
    auto waiting = listed(games, State::want);
    std::vector<const Games::value_type*> here;
    std::copy_if(waiting.begin(), waiting.end(), std::back_inserter(here),
                 [&](const auto* one) { return std::find(installed.begin(), installed.end(), one->first) != installed.end(); });
    const auto& from = here.empty() ? waiting : here;
    return from.empty() ? nullptr : from[static_cast<size_t>(random % from.size())];
}
} // namespace backlog
