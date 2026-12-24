# launchme plugins

Plugins for [launchme](https://github.com/uxandai/launchme), installed from **Stores → Plugins** (in launchme 1.1.1: Settings → Plugins → Plugin catalogue).

| Plugin | What it does | Uses |
| --- | --- | --- |
| [NXTranslate](plugins/nxtranslate) | Polish translations of Switch games, installed as a mod in your emulator | the public feed of [NXTranslate](https://github.com/TieruYT/NXTranslate) by Tieru |
| [Backlog](plugins/backlog) | What you want to play, play and have finished, as collections of the library. Needs launchme 1.2.4 | a file on your computer |
| [SCSKiller](plugins/scskiller) | Compiles a game's shaders before you play. Windows only. Needs launchme 1.2.4 | [SCSKiller](https://github.com/BlueHeisenberg/SCSKiller) by BlueHeisenberg, which you install yourself |

And a mod for a game: [Balatro on two screens, with your phone as the second](mods/balatro-second-screen).

launchme reads [`catalogue.json`](catalogue.json) from this repository. Each plugin has a package for each system with its
SHA-256, and launchme opens a package only when the checksum agrees. Nothing is installed or updated without your click.

A plugin is a native library which runs inside launchme with your rights: it is **not** a sandbox. That is why every plugin
in the catalogue has its source here and is built here, by [GitHub Actions](.github/workflows/build.yml).

## Your own plugin

1. Read the [SDK guide](https://github.com/uxandai/launchme/blob/main/docs/plugins/README.md) and the
   [messages](https://github.com/uxandai/launchme/blob/main/docs/plugins/API.md).
2. Copy [`plugins/nxtranslate`](plugins/nxtranslate) as `plugins/<name>`: `plugin.json` (the manifest), `about.json` (author, licence,
   whom to credit) and your sources. [`sdk/plugin.hpp`](sdk/plugin.hpp) turns the C interface into one function: a request in,
   a response out.
3. Add `launchme_plugin(<name> …)` to `CMakeLists.txt`, build, and try the ZIP with **Settings → Plugins → Install plugin from ZIP**.
4. Add its picture for the shop, `thumbnail.jpg`: 16:9, 960x540, yours to give away. The descriptions in `plugin.json` have at most 160 characters.
5. Open a pull request.

```sh
cmake -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release
ctest --test-dir build -C Release
```

What gets in: a source under a free licence, no bundled files that belong to someone else, credit for the projects it uses, and
no links to games, keys or firmware.

## Licence

GPL-3.0, except `third_party/` (see the notices beside each part). What a plugin downloads belongs to its authors.
