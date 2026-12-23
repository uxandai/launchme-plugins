#pragma once
// NXTranslate's public feed (github.com/TieruYT/NXTranslate-feed), as its own application reads it:
//   catalog-v5.nxt   64 bytes of Ed25519 signature over the rest: "NXT-FEED-1\n", then for each game
//                    "<title ID> <length> <name>\n" and <length> bytes of its manifest;
//   manifest         "NXT-ROMFS-1", title ID, author, release, the game's versions, language, where the translation
//                    comes from, SHA-256 of that archive, number of files, their size in all, then a line for each file:
//                    "<SHA-256>\t<size>\t<path in RomFS>";
//   <SHA-256 of the manifest>.nxt   the files one after another, in the manifest's order.
// Nothing of it is kept in this repository: the catalogue and the packages come from the author's releases.
#include <cstdint>
#include <filesystem>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace nxt {
struct File { std::string sha256, path; uint64_t size = 0; };
struct Game {
    std::string id, name, author, release, versions, language, source;
    uint64_t size = 0;
    std::string package; // SHA-256 of its manifest: the name of its package, and what tells an update.
    std::vector<File> files;
};

extern const char* const catalogue_url;
std::string packageUrl(const Game& game);

std::string sha256(std::string_view bytes);
bool signedByAuthor(std::string_view feed);
// Nothing for a feed which is not signed by the author or does not read to its end.
std::optional<std::vector<Game>> parse(std::string_view feed, bool check_signature = true);
std::optional<Game> manifest(std::string_view text);
bool safePath(std::string_view path); // Inside RomFS: relative, no "..", nothing a file system reads differently.

// Unpacks a package into <folder>/romfs, every file checked against the manifest. False leaves no folder.
bool unpack(const Game& game, const std::filesystem::path& package, const std::filesystem::path& folder);
} // namespace nxt
