#include "output.hpp"

#include <algorithm>
#include <cstdlib>

namespace scskiller {
namespace {
std::string_view trim(std::string_view text) {
    while (!text.empty() && (text.front() == ' ' || text.front() == '\t')) text.remove_prefix(1);
    while (!text.empty() && (text.back() == ' ' || text.back() == '\t' || text.back() == '\r')) text.remove_suffix(1);
    return text;
}
std::string_view word(std::string_view& text) { // The first one, taken off.
    text = trim(text);
    const auto end = std::min(text.find(' '), text.size());
    const auto out = text.substr(0, end);
    text = trim(text.substr(end));
    return out;
}
template <class F> void lines(std::string_view text, F each) {
    if (text.starts_with("\xEF\xBB\xBF")) text.remove_prefix(3);
    while (!text.empty()) {
        const auto end = std::min(text.find('\n'), text.size());
        each(text.substr(0, end));
        text.remove_prefix(std::min(end + 1, text.size()));
    }
}
bool letters(std::string_view text) {
    return !text.empty() && std::all_of(text.begin(), text.end(), [](char c) { return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z'); });
}
bool digit(char c) { return c >= '0' && c <= '9'; }
bool clock(std::string_view text) { // 14:05:59
    return text.size() == 8 && text[2] == ':' && text[5] == ':' && digit(text[0]) && digit(text[1]) && digit(text[3]) && digit(text[4]) && digit(text[6]) && digit(text[7]);
}
std::string plain(std::string_view name) { // For comparing names: small letters and digits; ™ and ® go.
    std::string out;
    for (size_t i = 0; i < name.size(); ++i) {
        if (name.substr(i).starts_with("\xE2\x84\xA2")) { i += 2; continue; }
        if (name.substr(i).starts_with("\xC2\xAE")) { ++i; continue; }
        const char c = name[i];
        if (c >= 'A' && c <= 'Z') out += static_cast<char>(c - 'A' + 'a');
        else if ((c >= 'a' && c <= 'z') || digit(c) || static_cast<unsigned char>(c) >= 0x80) out += c;
    }
    return out;
}
} // namespace

Scan readScan(std::string_view text) {
    Scan out;
    lines(text, [&](std::string_view line) {
        if (line.starts_with("GPU: ")) { out.gpu = trim(line.substr(5)); return; }
        if (line.empty() || line.front() == ' ') return; // A detail of the game above.
        auto rest = line;
        const auto status = word(rest), id = word(rest);
        const auto colon = id.find(':');
        if (!letters(status) || rest.empty() || colon == std::string_view::npos || colon == 0 || colon + 1 == id.size() || !letters(id.substr(0, colon))) return;
        Game game{std::string(status), std::string(id), {}, {}, {}};
        // Name, two spaces before each [label], then "  - reason".
        if (const auto at = rest.find("  - "); at != std::string_view::npos) { game.reason = trim(rest.substr(at + 4)); rest = rest.substr(0, at); }
        if (const auto at = rest.find("  ["); at != std::string_view::npos) { game.labels = trim(rest.substr(at)); rest = rest.substr(0, at); }
        game.name = trim(rest);
        out.games.push_back(std::move(game));
    });
    return out;
}

std::optional<Details> readDetails(std::string_view text, std::string_view id) {
    if (id.empty() || text.find("(" + std::string(id) + ", ") == std::string_view::npos) return std::nullopt;
    Details out;
    bool any = false;
    const auto until = [](std::string_view value, std::string_view end) { return std::string(trim(value.substr(0, value.find(end)))); };
    const auto between = [&](std::string_view value, std::string_view from, std::string_view end) {
        const auto at = value.find(from);
        return at == std::string_view::npos ? std::string{} : until(value.substr(at + from.size()), end);
    };
    const auto count = [](std::string_view value, std::string_view after) { // The number right before these words.
        const auto end = value.find(after);
        if (end == std::string_view::npos) return std::string{};
        auto from = end;
        while (from > 0 && digit(value[from - 1])) --from;
        return std::string(value.substr(from, end - from));
    };
    lines(text, [&](std::string_view line) { // Two spaces, a label ten wide, a space, the value.
        if (!line.starts_with("  ") || line.size() < 14 || line[12] != ' ') return;
        const auto label = trim(line.substr(2, 10)), value = trim(line.substr(13));
        if (label == "covered") {
            any = true;
            if (const auto percent = count(value, "%"); !percent.empty() && value.starts_with(percent)) out.covered = std::min(100, std::atoi(percent.c_str()));
            if (out.api = between(value, " for ", ","); out.api == "-") out.api.clear();
        }
        if (value.empty() || value.front() == '-') return;
        if (label == "shaders") out.shaders = value;
        else if (label == "estimate") { out.estimate = until(value, " of cache"); if (out.time = between(value, " of cache, ", ","); out.time == "-") out.time.clear(); }
        else if (label == "warmed" && value != "never") {
            out.warmed = until(value, " for driver ");
            out.driver = between(value, " for driver ", " in ");
            if (out.took = between(value, " in ", ","); out.took == "-") out.took.clear();
        } else if (label == "cache") { if (value.find(" on disk") != std::string_view::npos) out.cache = until(value, " on disk"); }
        else if (label == "last play") {
            out.played = until(value, ", ");
            out.pipelines = count(value, " pipelines:"); out.hits = count(value, " cache hits"); out.compiles = count(value, " compiles (worst ");
            out.worst = between(value, "(worst ", " ms");
        }
    });
    return any ? std::optional(std::move(out)) : std::nullopt;
}

std::optional<Progress> readProgress(std::string_view text) {
    std::optional<Progress> out;
    lines(text, [&](std::string_view line) {
        auto rest = line;
        if (!clock(word(rest))) return;
        const auto id = word(rest);
        if (id.find(':') == std::string_view::npos) return;
        const auto end = std::min(rest.find_first_of(" :"), rest.size());
        const auto stage = rest.substr(0, end);
        if (!letters(stage)) return;
        auto detail = trim(rest.substr(end));
        while (!detail.empty() && (detail.front() == ':' || detail.front() == '-')) detail = trim(detail.substr(1));
        Progress now{std::string(id), std::string(stage), std::string(detail), -1};
        // "1200/5000 …" or "24.0% 1200/5000 …"
        if (const auto slash = detail.find('/'); slash != std::string_view::npos) {
            auto from = slash;
            while (from > 0 && digit(detail[from - 1])) --from;
            const double done = std::atof(std::string(detail.substr(from, slash - from)).c_str()), all = std::atof(std::string(detail.substr(slash + 1)).c_str());
            if (from < slash && all > 0) now.percent = static_cast<int>(std::clamp(done / all, 0.0, 1.0) * 100);
        }
        out = std::move(now);
    });
    return out;
}

std::string lastError(std::string_view text) {
    std::string out;
    lines(text, [&](std::string_view line) { if (line.starts_with("error: ")) out = trim(line.substr(7)); });
    return out;
}

std::string versionOf(std::string_view text) {
    text = trim(text.substr(0, text.find('\n')));
    if (text.starts_with('v')) text.remove_prefix(1);
    size_t end = 0;
    while (end < text.size() && (digit(text[end]) || text[end] == '.')) ++end;
    text = text.substr(0, end);
    return text.empty() || text.size() > 40 || !digit(text.front()) || !digit(text.back()) || text.find("..") != std::string_view::npos ? std::string{} : std::string(text);
}
bool newer(std::string_view one, std::string_view than) {
    while (!one.empty() || !than.empty()) {
        const auto next = [](std::string_view& from) {
            const auto end = std::min(from.find('.'), from.size());
            const auto value = std::atoi(std::string(from.substr(0, end)).c_str());
            from.remove_prefix(std::min(end + 1, from.size()));
            return value;
        };
        if (const int a = next(one), b = next(than); a != b) return a > b;
    }
    return false;
}

const Game* match(const std::vector<Game>& games, std::string_view key, std::string_view name) {
    for (const auto& game : games) if (game.id == key) return &game;
    const auto wanted = plain(name);
    const Game* found = nullptr;
    if (!wanted.empty())
        for (const auto& game : games)
            if (plain(game.name) == wanted) { if (found) return nullptr; found = &game; } // Two of that name: neither.
    return found;
}

std::string cacheSize(const Game& game) {
    constexpr std::string_view mark = "[cache ";
    const auto from = game.labels.find(mark);
    if (from == std::string::npos) return {};
    const auto end = game.labels.find(']', from);
    return end == std::string::npos ? std::string{} : std::string(trim(std::string_view(game.labels).substr(from + mark.size(), end - from - mark.size())));
}

bool safeId(std::string_view id) {
    return !id.empty() && id.size() <= 200 && id.front() != '-' && std::all_of(id.begin(), id.end(), [](char c) {
        return digit(c) || (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || c == ':' || c == '_' || c == '-' || c == '.';
    });
}
} // namespace scskiller
