// The ratings plugin's answers to launchme and its file.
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
    launchme_plugin_v1(LAUNCHME_PLUGIN_ABI)->invoke(request.data(), static_cast<uint32_t>(request.size()),
        [](void* context, const char* bytes, uint32_t length) { static_cast<std::string*>(context)->assign(bytes, length); }, &answer);
    return answer;
}
std::string command(const std::string& name, const std::string& more = {}, const char* language = "en") {
    return ask(std::string(R"({"method":"command","language":")") + language + R"(","settings":{"collection":true,"invite":true},"params":{"command":")" + name + "\"" + more + "}}");
}
bool has(const std::string& text, const char* part) { return text.find(part) != std::string::npos; }
}

int main() {
    const auto folder = std::filesystem::temp_directory_path() / "launchme-ratings-tests";
    std::error_code ec;
    std::filesystem::create_directories(folder, ec);
    std::filesystem::remove(folder / "ratings.json", ec);
    const auto start = R"({"method":"activate","params":{"dataDirectory":)" + json::quote(folder.generic_string()) + "}}";
    const auto again = [&] { ask(R"({"method":"deactivate","params":{}})"); ask(start); };
    ask(start);
    const std::string game = R"(,"game":{"key":"steam:620","name":"Portal 2"})", library = R"(,"library":[{"key":"steam:620","name":"Portal 2"},{"key":"gog:1","name":"Other"}])";
    check(has(command("board"), "No ratings yet"), "an empty list says what to do");
    check(has(command("rate", game), "\"rating\":0") && !has(command("rate", game), "trash"), "the stars of a game without a rating");
    const auto set = command("set", game + R"(,"query":"9")");
    check(has(set, "4.5 / 5") && has(set, "\"changed\":true") && has(set, "\"close\":true"), "a rating is kept and closes");
    check(has(command("set", game + R"(,"query":"11")"), "\"rating\":9") && has(command("set", game), "\"rating\":9"), "a strange number changes nothing");
    again();
    auto answer = command("marks", library, "pl");
    check(has(answer, "\"label\":\"4,5 / 5\"") && has(answer, "star-full") && has(answer, "Oceń") && has(answer, "\"games\":[\"steam:620\"]"), "the badges and the collection, after a restart");
    check(!has(command("marks", R"(,"library":[])"), "\"Rate\""), "no invitation without a library");
    command("set", game + R"(,"query":"7")");
    check(!has(command("marks", library), "\"best\"") && has(command("board"), "3 \xE2\x80\x93 3.5"), "under four stars: not among the best");
    check(has(command("open", game), "\"board.set\"") && has(command("board.set", game + R"(,"query":"0")"), "No ratings yet"), "taken away from the list");
    check(has(command("set", R"(,"query":"5")"), "no longer"), "a game that is gone");
    { std::ofstream(folder / "ratings.json") << "not ours"; }
    again();
    command("set", game + R"(,"query":"2")");
    std::ifstream aside(folder / "ratings.json.damaged");
    check(std::string{std::istreambuf_iterator<char>(aside), {}} == "not ours", "a damaged file is set aside, not lost");
    aside.close();
    ask(R"({"method":"deactivate","params":{}})");
    std::filesystem::remove(folder / "ratings.json", ec); std::filesystem::remove(folder / "ratings.json.damaged", ec);
    std::printf(failures ? "%d failed\n" : "ratings: all good\n", failures);
    return failures != 0;
}
