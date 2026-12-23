#include "feed.hpp"

#include <algorithm>
#include <array>
#include <charconv>
#include <cstring>
#include <fstream>
#include <system_error>

extern "C" {
#include "../../third_party/tweetnacl/tweetnacl.h"
// TweetNaCl asks for random bytes only to make keys, which is never done here.
void randombytes(unsigned char* bytes, unsigned long long size) { std::memset(bytes, 0, static_cast<size_t>(size)); }
}

namespace fs = std::filesystem;
namespace nxt {
namespace {
constexpr std::string_view releases = "https://github.com/TieruYT/NXTranslate-feed/releases/download/feed/";
// assets/official.txt in NXTranslate's repository.
constexpr std::array<unsigned char, 32> author_key{0x75, 0xe0, 0xc3, 0xb2, 0x32, 0xe9, 0x5b, 0x03, 0xf3, 0x33, 0x68, 0x15, 0x50, 0x68, 0xd6, 0x15,
                                                   0xf1, 0x71, 0xbf, 0xb3, 0x2e, 0xf2, 0xbb, 0x5e, 0xc1, 0x73, 0x4e, 0xf7, 0x43, 0xef, 0xc7, 0x42};
constexpr size_t max_games = 5000, max_files = 200000;
constexpr uint64_t max_package = 8ull << 30;

class Sha256 {
public:
    void add(const char* data, size_t size) {
        total_ += size;
        while (size) {
            const auto take = std::min(size, block_.size() - held_);
            std::memcpy(block_.data() + held_, data, take);
            held_ += take; data += take; size -= take;
            if (held_ == block_.size()) { round(); held_ = 0; }
        }
    }
    std::string hex() {
        const uint64_t bits = total_ * 8;
        const char one = '\x80', zero = 0;
        add(&one, 1);
        while (held_ != 56) add(&zero, 1);
        std::array<char, 8> length{};
        for (int i = 0; i < 8; ++i) length[static_cast<size_t>(i)] = static_cast<char>(bits >> (56 - 8 * i));
        add(length.data(), length.size());
        std::string out;
        for (const auto word : state_)
            for (int shift = 28; shift >= 0; shift -= 4) out += "0123456789abcdef"[(word >> shift) & 15];
        return out;
    }
private:
    static uint32_t turn(uint32_t x, int n) { return (x >> n) | (x << (32 - n)); }
    void round() {
        static constexpr std::array<uint32_t, 64> k{
            0x428a2f98, 0x71374491, 0xb5c0fbcf, 0xe9b5dba5, 0x3956c25b, 0x59f111f1, 0x923f82a4, 0xab1c5ed5, 0xd807aa98, 0x12835b01, 0x243185be, 0x550c7dc3, 0x72be5d74,
            0x80deb1fe, 0x9bdc06a7, 0xc19bf174, 0xe49b69c1, 0xefbe4786, 0x0fc19dc6, 0x240ca1cc, 0x2de92c6f, 0x4a7484aa, 0x5cb0a9dc, 0x76f988da, 0x983e5152, 0xa831c66d,
            0xb00327c8, 0xbf597fc7, 0xc6e00bf3, 0xd5a79147, 0x06ca6351, 0x14292967, 0x27b70a85, 0x2e1b2138, 0x4d2c6dfc, 0x53380d13, 0x650a7354, 0x766a0abb, 0x81c2c92e,
            0x92722c85, 0xa2bfe8a1, 0xa81a664b, 0xc24b8b70, 0xc76c51a3, 0xd192e819, 0xd6990624, 0xf40e3585, 0x106aa070, 0x19a4c116, 0x1e376c08, 0x2748774c, 0x34b0bcb5,
            0x391c0cb3, 0x4ed8aa4a, 0x5b9cca4f, 0x682e6ff3, 0x748f82ee, 0x78a5636f, 0x84c87814, 0x8cc70208, 0x90befffa, 0xa4506ceb, 0xbef9a3f7, 0xc67178f2};
        std::array<uint32_t, 64> w{};
        for (size_t i = 0; i < 16; ++i)
            for (size_t b = 0; b < 4; ++b) w[i] = (w[i] << 8) | static_cast<unsigned char>(block_[i * 4 + b]);
        for (size_t i = 16; i < 64; ++i)
            w[i] = w[i - 16] + (turn(w[i - 15], 7) ^ turn(w[i - 15], 18) ^ (w[i - 15] >> 3)) + w[i - 7] + (turn(w[i - 2], 17) ^ turn(w[i - 2], 19) ^ (w[i - 2] >> 10));
        auto [a, b, c, d, e, f, g, h] = state_;
        for (size_t i = 0; i < 64; ++i) {
            const auto one = h + (turn(e, 6) ^ turn(e, 11) ^ turn(e, 25)) + ((e & f) ^ (~e & g)) + k[i] + w[i];
            const auto two = (turn(a, 2) ^ turn(a, 13) ^ turn(a, 22)) + ((a & b) ^ (a & c) ^ (b & c));
            h = g; g = f; f = e; e = d + one; d = c; c = b; b = a; a = one + two;
        }
        const std::array<uint32_t, 8> sum{a, b, c, d, e, f, g, h};
        for (size_t i = 0; i < 8; ++i) state_[i] += sum[i];
    }
    std::array<uint32_t, 8> state_{0x6a09e667, 0xbb67ae85, 0x3c6ef372, 0xa54ff53a, 0x510e527f, 0x9b05688c, 0x1f83d9ab, 0x5be0cd19};
    std::array<char, 64> block_{};
    size_t held_ = 0;
    uint64_t total_ = 0;
};

std::string_view line(std::string_view& text) {
    const auto end = text.find('\n');
    const auto out = text.substr(0, end);
    text.remove_prefix(end == std::string_view::npos ? text.size() : end + 1);
    return out;
}
std::optional<uint64_t> number(std::string_view text) {
    uint64_t value = 0;
    const auto read = std::from_chars(text.data(), text.data() + text.size(), value);
    return !text.empty() && read.ec == std::errc{} && read.ptr == text.data() + text.size() ? std::optional(value) : std::nullopt;
}
bool hex(std::string_view text, size_t length) {
    return text.size() == length && std::all_of(text.begin(), text.end(), [](char c) { return (c >= '0' && c <= '9') || (c >= 'a' && c <= 'f') || (c >= 'A' && c <= 'F'); });
}
} // namespace

const char* const catalogue_url = "https://github.com/TieruYT/NXTranslate-feed/releases/download/feed/catalog-v5.nxt";
std::string packageUrl(const Game& game) { return std::string(releases) + game.package + ".nxt"; }

std::string sha256(std::string_view bytes) { Sha256 sum; sum.add(bytes.data(), bytes.size()); return sum.hex(); }

bool signedByAuthor(std::string_view feed) {
    if (feed.size() <= 64) return false;
    std::vector<unsigned char> out(feed.size());
    unsigned long long size = 0;
    return crypto_sign_open(out.data(), &size, reinterpret_cast<const unsigned char*>(feed.data()), feed.size(), author_key.data()) == 0;
}

bool safePath(std::string_view path) {
    if (path.empty() || path.size() > 400 || path.front() == '/' || path.back() == '/') return false;
    for (size_t from = 0; from <= path.size();) {
        const auto end = std::min(path.find('/', from), path.size());
        const auto part = path.substr(from, end - from);
        if (part.empty() || part == "." || part == ".." || part.back() == '.' || part.back() == ' ') return false;
        for (const unsigned char c : part) if (c < 32 || c == '\\' || c == ':' || c == '*' || c == '?' || c == '"' || c == '<' || c == '>' || c == '|') return false;
        from = end + 1;
    }
    return true;
}

std::optional<Game> manifest(std::string_view text) {
    Game game;
    game.package = sha256(text);
    if (line(text) != "NXT-ROMFS-1") return std::nullopt;
    for (auto* value : {&game.id, &game.author, &game.release, &game.versions, &game.language, &game.source}) *value = line(text);
    const auto archive = line(text), count = line(text), size = line(text);
    const auto files = number(count), bytes = number(size);
    if (!hex(game.id, 16) || !hex(archive, 64) || !files || !*files || *files > max_files || !bytes || *bytes > max_package) return std::nullopt;
    game.size = *bytes;
    uint64_t sum = 0;
    for (uint64_t i = 0; i < *files; ++i) {
        auto entry = line(text);
        const auto first = entry.find('\t'), second = entry.find('\t', first == entry.npos ? entry.npos : first + 1);
        if (second == entry.npos) return std::nullopt;
        const auto length = number(entry.substr(first + 1, second - first - 1));
        File file{std::string(entry.substr(0, first)), std::string(entry.substr(second + 1)), length.value_or(0)};
        if (!length || !hex(file.sha256, 64) || !safePath(file.path) || file.size > max_package) return std::nullopt;
        sum += file.size;
        game.files.push_back(std::move(file));
    }
    return text.empty() && sum == game.size ? std::optional(std::move(game)) : std::nullopt;
}

std::optional<std::vector<Game>> parse(std::string_view feed, bool check_signature) {
    if (check_signature && !signedByAuthor(feed)) return std::nullopt;
    if (feed.size() <= 64) return std::nullopt;
    feed.remove_prefix(64);
    if (line(feed) != "NXT-FEED-1") return std::nullopt;
    std::vector<Game> games;
    while (!feed.empty()) {
        const auto head = line(feed);
        const auto first = head.find(' '), second = head.find(' ', first == head.npos ? head.npos : first + 1);
        if (second == head.npos || games.size() >= max_games) return std::nullopt;
        const auto length = number(head.substr(first + 1, second - first - 1));
        if (!length || *length > feed.size()) return std::nullopt;
        auto game = manifest(feed.substr(0, static_cast<size_t>(*length)));
        if (!game || game->id != head.substr(0, first)) return std::nullopt;
        game->name = head.substr(second + 1);
        feed.remove_prefix(static_cast<size_t>(*length));
        games.push_back(std::move(*game));
    }
    return games;
}

bool unpack(const Game& game, const fs::path& package, const fs::path& folder) {
    std::error_code ec;
    const auto size = fs::file_size(package, ec);
    if (ec || size != game.size) return false;
    fs::remove_all(folder, ec);
    std::ifstream in(package, std::ios::binary);
    std::vector<char> buffer(1 << 20);
    const auto romfs = folder / "romfs";
    for (const auto& file : game.files) {
        const auto to = romfs / fs::path(std::u8string(file.path.begin(), file.path.end()));
        fs::create_directories(to.parent_path(), ec);
        std::ofstream out(to, std::ios::binary | std::ios::trunc);
        Sha256 sum;
        for (uint64_t left = file.size; in && out && left;) {
            in.read(buffer.data(), static_cast<std::streamsize>(std::min<uint64_t>(left, buffer.size())));
            const auto got = in.gcount();
            if (got <= 0) break;
            sum.add(buffer.data(), static_cast<size_t>(got));
            out.write(buffer.data(), got);
            left -= static_cast<uint64_t>(got);
        }
        out.close();
        if (!in || !out || sum.hex() != file.sha256) { in.close(); fs::remove_all(folder, ec); return false; }
    }
    return true;
}
} // namespace nxt
