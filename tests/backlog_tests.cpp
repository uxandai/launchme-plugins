// The backlog's lists, its file and its answers to launchme.
#include "../plugins/backlog/backlog.hpp"
#include "../sdk/json.hpp"
#include "../sdk/launchme_plugin.h"

#include <cstdio>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <string>

extern "C" const LaunchmePluginV1* LAUNCHME_CALL launchme_plugin_v1(uint32_t abi);

namespace {
int failures = 0;
void check(bool good, const char* what) { if (!good) { std::printf("FAILED: %s\n", what); ++failures; } }
std::string ask(const std::string& request) {
    std::string answer;
    const auto* table = launchme_plugin_v1(LAUNCHME_PLUGIN_ABI);
    table->invoke(request.data(), static_cast<uint32_t>(request.size()),
                  [](void* context, const char* bytes, uint32_t length) { static_cast<std::string*>(context)->assign(bytes, length); }, &answer);
    return answer;
}
std::string command(const std::string& name, const std::string& more = {}) {
    return ask(R"({"method":"command","language":"en","settings":{"collections":true,"automatic":true},"params":{"command":")" + name + "\"" + more + "}}");
}
bool has(const std::string& text, const char* part) { return text.find(part) != std::string::npos; }
}

int main() {
    using namespace backlog;
    Games games{{"steam:1", {State::want, "One", 100}}, {"steam:2", {State::want, "Two", 200}}, {"gog:3", {State::done, "Three", 50}}};
    check(read(write(games)) == games, "what is written is read back");
    check(!read("[]") && !read("{") && read(R"({"games":{"a":{"state":"new"},"b":{"state":"done"}}})")->size() == 1, "a strange file, an unknown state");
    check(listed(games, State::want).front()->first == "steam:2", "the last added first");
    check(!follow(games, {{"steam:1", 90}, {"gog:3", 900}}, 1000) && games["gog:3"].state == State::done, "played before, or finished: stays");
    check(follow(games, {{"steam:1", 300}}, 1000) && games["steam:1"].state == State::playing && games["steam:1"].since == 1000, "started: playing");
    check(pick(games, {}, 7)->first == "steam:2" && !pick({}, {}, 1), "picking one");

    const auto folder = std::filesystem::temp_directory_path() / "launchme-backlog-tests";
    std::error_code ec;
    std::filesystem::create_directories(folder, ec);
    std::filesystem::remove(folder / "backlog.json", ec);
    const auto start = R"({"method":"activate","params":{"dataDirectory":)" + json::quote(folder.generic_string()) + "}}";
    check(ask(start) == "{}", "activate");
    check(has(command("board"), "Nothing here yet"), "an empty board says what to do");
    const std::string game = R"(,"game":{"key":"steam:620","name":"Portal 2"})";
    check(has(command("state", game), "\"set.want\"") && has(command("state", game), "\"icon\":\"trash\"") == false && has(command("state", game), "\"icon\":\"play\""), "the choice for a game");
    const auto set = command("set.want", game);
    check(has(set, "\"changed\":true") && has(set, "\"close\":true") && has(set, "Want to play"), "a choice is kept and closes");
    ask(R"({"method":"deactivate","params":{}})"); ask(start);
    auto answer = command("lists", R"(,"library":[{"key":"steam:620","name":"Portal 2","installed":true}])");
    check(has(answer, "\"label\":\"Backlog: Want to play\"") && has(answer, "\"icon\":\"bookmark\"") && has(answer, "\"games\":[\"steam:620\"]") && has(answer, "\"id\":\"want\""), "the badge and the collection, after a restart");
    answer = command("lists", R"(,"library":[{"key":"steam:620","name":"Portal 2","lastPlayed":4102444800}])");
    check(has(answer, "\"id\":\"playing\"") && !has(answer, "\"id\":\"want\""), "a started game moves");
    check(has(command("board"), "Portal 2") && has(command("put.none", game), "Nothing here yet"), "off the lists, from the board");
    { std::ofstream(folder / "backlog.json") << "not ours"; }
    ask(R"({"method":"deactivate","params":{}})"); ask(start);
    command("set.done", game);
    std::ifstream aside(folder / "backlog.json.damaged");
    check(std::string{std::istreambuf_iterator<char>(aside), {}} == "not ours", "a damaged file is set aside, not lost");
    ask(R"({"method":"deactivate","params":{}})");
    std::filesystem::remove(folder / "backlog.json", ec); std::filesystem::remove(folder / "backlog.json.damaged", ec);
    std::printf(failures ? "%d failed\n" : "backlog: all good\n", failures);
    return failures != 0;
}
