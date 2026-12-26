# Changelog

What changed in the plugins, the mods and the SDK's helpers, newest first. A heading is the tag it came out with; each plugin has a version of its own.

## packages-4 (2026-12-26)

For launchme 1.4.2.

### Ratings 1.0.0, new

- Five stars, in halves. A button on the game's page opens them: click, or press and drag across. On the pad: left and right.
- Games from 4 stars up have their own collection, and "My ratings" shows everything you rated, the best first.
- The heart stays what it was: your favourites.

The other plugins are the same as before.

## packages-3 (2026-12-24)

For launchme 1.2.4.

### Backlog 1.0.0, new

- Five lists: want to play, playing, on hold, finished, dropped. Choose one in a game's menu.
- They have their own place in the library, apart from your collections, each with its icon. The game's page has a button with the same one: press it to change the list.
- A game you start moves to "Playing" by itself (can be switched off).
- "Pick one for me" draws a game that waits, an installed one first.

### SCSKiller 1.0.0, new

- Windows only. Works with [SCSKiller](https://github.com/BlueHeisenberg/SCSKiller), a separate program: the plugin can fetch it and its updates from the official releases, checked, and opens its installer.
- Shader precompilation: which of your installed games are supported, which are worth compiling, one game or all that are ready, with the progress.
- A game's coverage in percent, its shaders, cache, last compile and last play. The percentage is on the game's page and in a widget, also over the running game.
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
