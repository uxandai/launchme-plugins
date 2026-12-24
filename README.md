# launchme plugins

Extras for [launchme](https://github.com/uxandai/launchme): translations, a backlog, shaders compiled ahead, a phone as a second screen.
Everything around plugins lives in this one repository: the plugins, the mods for games, the catalogue launchme installs from, and the
SDK's helpers for writing your own.

| | What it does | Systems | launchme |
| --- | --- | --- | --- |
| [**Backlog**](plugins/backlog) | What you want to play, are playing and have finished: lists in your library, a badge on the game's page | Windows, Linux, macOS | 1.2.4 |
| [**SCSKiller**](plugins/scskiller) | Compiles a game's shaders before you play, for fewer stutters | Windows | 1.2.4 |
| [**NXTranslate**](plugins/nxtranslate) | Polish translations of Switch games, installed as a mod in your emulator | Windows, Linux, macOS | 1.1.2 |
| [**Balatro on two screens**](mods/balatro-second-screen) | A mod, not a plugin: your hand and the shop on the phone, the table on the big screen. A proof of concept | Windows, Linux, macOS | 1.2.4 |

What is new in each: [CHANGELOG.md](CHANGELOG.md).

## Install

**Stores → Plugins** in launchme, pick one, **Install**. It is on at once. Its settings, and the way to switch it off or remove it, are in
**Settings → Plugins**. A newer version shows there as an update; nothing is installed or updated without your click.

A mod is not in that shop: download it from [Releases](https://github.com/uxandai/launchme-plugins/releases) and follow its README.

## Is it safe?

A plugin is a native library which runs inside launchme with your rights. It is **not** a sandbox, so this is what we do about it:

- the source of every plugin in the catalogue is here, and [GitHub Actions](.github/workflows/build.yml) builds the packages from it,
- [`catalogue.json`](catalogue.json) holds the SHA-256 of each package, and launchme opens a package only when it agrees,
- a plugin's page in launchme says which sites it connects to and whose work it uses.

A ZIP from anywhere else is as trustworthy as whoever gave it to you.

## Write your own

A plugin is one function: a request in, an answer out, both JSON. launchme draws the interface, so yours looks at home in both modes, with
a pad and with a mouse. It may add a line to a game's menu, a page, a widget, badges, whole lists of games, achievements and more.

1. Read the [guide](https://github.com/uxandai/launchme/blob/main/docs/plugins/README.md) and the
   [messages](https://github.com/uxandai/launchme/blob/main/docs/plugins/API.md). They stay beside the code that answers to them.
2. Copy [`plugins/backlog`](plugins/backlog), the smallest complete one, as `plugins/<name>`:

   | File | |
   | --- | --- |
   | `plugin.json` | the manifest: id, version, SDK, what it adds and where. Descriptions up to 160 characters |
   | `about.json` | for the shop: author, licence, languages, whom to credit |
   | `thumbnail.jpg` | its picture, 16:9, 960x540, yours to give away |
   | `README.md` | what it does, what it needs, where it keeps things |
   | your sources | [`sdk/plugin.hpp`](sdk/plugin.hpp) has the C interface, the JSON and the pages ready |

3. Add `launchme_plugin(<name> …)` to `CMakeLists.txt`, with tests, and build:

   ```sh
   cmake -B build -DCMAKE_BUILD_TYPE=Release
   cmake --build build --config Release
   ctest --test-dir build -C Release
   ```

4. Try `build/packages/<name>-<system>.zip` with **Settings → Plugins → Install plugin from ZIP**.
5. Add it to *Next* in [CHANGELOG.md](CHANGELOG.md) and open a pull request.

What gets in: a source under a free licence, no bundled files that belong to someone else, credit for the projects it uses, and no links to
games, keys or firmware.

### Which SDK

Ask in `plugin.json` for the lowest one that has what you need; an older launchme does not offer a plugin it cannot run.

| `"sdk"` | launchme | New in it |
| --- | --- | --- |
| 4 | 1.2.4 | lists of games in the library, icons, when a game was last played, answers that close the window |
| 3 | 1.1.2 | badges on games, pages of covers, a picture for the shop |
| 2 | 1.1.1 | downloads through launchme, mods for emulated games |

## What is where

```text
plugins/     a folder for each plugin
mods/        mods for games, which work together with launchme
sdk/         the C header (the same as in launchme) and the C++ helpers around it
tests/       tests of the plugins, run on all three systems
tools/       catalogue.py, which writes catalogue.json
```

To publish: rename *Next* in the changelog to `packages-<n>` with the date, push it to `main`, then push a tag of the same name. The
workflow builds everything, makes the release with that part of the changelog and updates the catalogue.

## Licence

GPL-3.0 ([LICENSE](LICENSE)), except `third_party/` and what the notice beside a part says. What a plugin downloads belongs to its authors.
