#pragma once
// What every plugin in this repository starts from: the C ABI wrapped around one function that takes a request and
// returns a response, both JSON (docs/plugins/API.md in launchme's repository). Header only, beside json.cpp.
#include "json.hpp"
#ifndef LAUNCHME_PLUGIN_EXPORTS
#define LAUNCHME_PLUGIN_EXPORTS // Visual C++ wants the declaration exported too, not only the definition.
#endif
#include "launchme_plugin.h"

#include <cstdint>
#include <exception>
#include <filesystem>
#include <string>
#include <string_view>
#include <vector>

namespace plugin {
inline const json::Value& field(const json::Value& value, std::string_view key) {
    static const json::Value none;
    const auto* found = value.type == json::Value::Type::object ? value.get(key) : nullptr;
    return found ? *found : none;
}
inline std::string text(const json::Value& value, std::string_view key) { return field(value, key).stringOr(); }
inline bool flag(const json::Value& value, std::string_view key) { const auto& found = field(value, key); return found.type == json::Value::Type::boolean && found.flag; }

// {"message":"…"}: a notice, not an error (an "error" would switch the plugin off).
inline json::Value message(std::string text) { auto out = json::object(); out.properties["message"] = json::string(std::move(text)); return out; }

inline std::filesystem::path path(std::string_view utf8) { return std::filesystem::path(std::u8string(utf8.begin(), utf8.end())); }

struct Request {
    std::string method, command;
    std::string language;           // "pl", "en", "de", … (locale from an older launchme).
    bool polish = false;
    const json::Value& settings, & params;
};

using Handler = json::Value (*)(const Request&);

inline int32_t serve(Handler handler, const char* bytes, uint32_t length, LaunchmeEmitV1 emit, void* context) {
    if (!handler || !bytes || !emit || length > LAUNCHME_PLUGIN_MAX_JSON) return 1;
    std::string out;
    try {
        const auto request = json::parse(std::string_view(bytes, length));
        if (!request) return 1;
        const auto& params = field(*request, "params");
        auto language = text(*request, "language");
        if (language.empty()) language = text(*request, "locale");
        const Request read{text(*request, "method"), text(params, "command"), language, language == "pl", field(*request, "settings"), params};
        out = json::serialize(handler(read));
    } catch (const std::exception& error) {
        out = json::serialize(message(error.what()));
    } catch (...) {
        out = R"({"message":"Error"})";
    }
    emit(context, out.data(), static_cast<uint32_t>(out.size()));
    return 0;
}

// A page (docs: "Native list: screen or drawer"), built row by row.
struct Page {
    json::Value value = json::object();
    explicit Page(std::string title) {
        value.properties["title"] = json::string(std::move(title));
        value.properties["sections"] = json::array();
    }
    Page& section(std::string title, std::string empty = {}) {
        auto section = json::object();
        section.properties["title"] = json::string(std::move(title));
        if (!empty.empty()) section.properties["empty"] = json::string(std::move(empty));
        section.properties["items"] = json::array();
        value.properties["sections"].elements.push_back(std::move(section));
        return *this;
    }
    json::Value& row(std::string title, std::string subtitle = {}) {
        if (value.properties["sections"].elements.empty()) section({});
        auto item = json::object();
        item.properties["title"] = json::string(std::move(title));
        if (!subtitle.empty()) item.properties["subtitle"] = json::string(std::move(subtitle));
        auto& items = value.properties["sections"].elements.back().properties["items"].elements;
        items.push_back(std::move(item));
        return items.back();
    }
    // `icon` (SDK 4): "play", "check"… (docs/plugins/API.md of launchme, "Icons"); an older launchme leaves it out.
    void command(std::string title, std::string subtitle, std::string command, bool enabled = true, std::string icon = {}) {
        auto& item = row(std::move(title), std::move(subtitle));
        if (!icon.empty()) item.properties["icon"] = json::string(std::move(icon));
        item.properties["command"] = json::string(std::move(command));
        if (!enabled) item.properties["enabled"] = json::boolean(false);
    }
    // A picture with a caption (SDK 3), on a page with value["tiled"] and ["posters"]: the cover of the library's game
    // `game_key`, or the one launchme finds for `artwork` (a game's name) on `platform`. A click sends `command`.
    json::Value& tile(std::string title, std::string subtitle, std::string command, const std::string& game_key, const std::string& platform) {
        const auto artwork = title;
        auto& item = row(std::move(title), std::move(subtitle));
        item.properties["tile"] = json::boolean(true);
        item.properties["command"] = json::string(std::move(command));
        if (!game_key.empty()) item.properties["gameKey"] = json::string(game_key);
        else { item.properties["artworkName"] = json::string(artwork); item.properties["platform"] = json::string(platform); }
        return item;
    }
    void link(std::string title, std::string subtitle, std::string uri) { row(std::move(title), std::move(subtitle)).properties["uri"] = json::string(std::move(uri)); }
    json::Value response() const { auto out = json::object(); out.properties["page"] = value; return out; }
};
} // namespace plugin

#define LAUNCHME_PLUGIN(handler)                                                                                             \
    namespace {                                                                                                              \
    int32_t LAUNCHME_CALL launchmeInvoke(const char* bytes, uint32_t length, LaunchmeEmitV1 emit, void* context) {           \
        return plugin::serve(handler, bytes, length, emit, context);                                                         \
    }                                                                                                                        \
    const LaunchmePluginV1 launchme_table{sizeof(LaunchmePluginV1), LAUNCHME_PLUGIN_ABI, launchmeInvoke};                    \
    }                                                                                                                        \
    extern "C" LAUNCHME_PLUGIN_EXPORT const LaunchmePluginV1* LAUNCHME_CALL launchme_plugin_v1(uint32_t abi) {               \
        return abi == LAUNCHME_PLUGIN_ABI ? &launchme_table : nullptr;                                                       \
    }
