# Changelog

What changed in the plugins, the mods and the SDK's helpers, newest first. A heading is the tag it came out with; each plugin has a version of its own.

## packages-3 (2026-12-24)

For launchme 1.2.4.

### Backlog 1.0.0, new

- Five lists: want to play, playing, on hold, finished, dropped. Choose one in a game's menu.
- They have their own place in the library, apart from your collections, each with its icon. The game's page has a badge with the same one.
- A game you start moves to "Playing" by itself (can be switched off).
- "Pick one for me" draws a game that waits, an installed one first.

### SCSKiller 1.0.0, new

- Windows only. Finds the games [SCSKiller](https://github.com/BlueHeisenberg/SCSKiller) knows, says which are worth compiling, compiles and shows the progress.
- Goes on when you leave the page or launchme; Stop lets it finish what it has started.

### Balatro on two screens, new

- A mod: the second screen of [balatro-dualscreen](https://github.com/rosbean/balatro-dualscreen) on your phone, through launchme. A proof of concept, not yet tried in Balatro itself.

### SDK helpers

- `command()` takes an icon (SDK 4). NXTranslate is the same as before.

### Catalogue

- Takes plugins from their authors' own repositories: [CONTRIBUTING.md](CONTRIBUTING.md), a template to start from and a workflow which builds it for the three systems.

## packages-2 (2026-12-24)

For launchme 1.1.2.

### NXTranslate 1.1.0

- The translations as a wall of covers, your games first.
- A badge on a game that has a translation, and a word when a new one comes out.
- A picture for the shop.

### SDK helpers

- `tile()`: a picture with a caption (SDK 3).

## packages-1 (2026-12-24)

For launchme 1.1.1.

### NXTranslate 1.0.0, new

- Polish translations of Switch games from the public feed of [NXTranslate](https://github.com/TieruYT/NXTranslate), installed and removed as a mod of the emulator.
