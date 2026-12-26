# launchme plugins

Extras for [launchme](https://github.com/uxandai/launchme): translations, a backlog, your ratings, shaders compiled ahead, a phone as a second screen.
Everything around plugins lives in this one repository: the plugins, the mods for games, the catalogue launchme installs from, and the
SDK's helpers. Plugins by others can stay in their own repositories and still be in the catalogue: [how to add yours](CONTRIBUTING.md).

| | What it does | Systems | launchme |
| --- | --- | --- | --- |
| [**Backlog**](plugins/backlog) | What you want to play, are playing and have finished: lists in your library, a badge on the game's page | Windows, Linux, macOS | 1.2.4 |
| [**Ratings**](plugins/ratings) | Your own stars for games, in halves: click and drag. The best get a collection | Windows, Linux, macOS | 1.4.2 |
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

- the source of every plugin in the catalogue is here, or in its author's repository at a commit written down here, and
  [GitHub Actions](.github/workflows/build.yml) builds the packages from it,
- a person reads a plugin before it gets in, and again before each update,
- [`catalogue.json`](catalogue.json) holds the SHA-256 of each package, and launchme opens a package only when it agrees,
- a plugin's page in launchme says which sites it connects to and whose work it uses.

A ZIP from anywhere else is as trustworthy as whoever gave it to you.

## Add your own

A plugin is one function: a request in, an answer out, both JSON. launchme draws the interface, so yours looks at home in both modes, with
a pad and with a mouse. It may add a line to a game's menu, a page, a widget, badges, whole lists of games, achievements and more.

**It can stay in your own repository.** The catalogue points at it, and our workflow builds the packages:

1. copy the [`template`](template) to a new repository and write the plugin,
2. build and try it: `cmake -S launchme-plugins -B build -DLAUNCHME_PLUGIN_DIR=/path/to/your/plugin`,
3. open a pull request here with one file, `plugins/<name>/source.json`: your repository and the commit.

Step by step, with what gets in: **[CONTRIBUTING.md](CONTRIBUTING.md)**. The messages of the SDK:
[API.md](https://github.com/uxandai/launchme/blob/main/docs/plugins/API.md).

### Which SDK

Ask in `plugin.json` for the lowest one that has what you need; an older launchme does not offer a plugin it cannot run.

| `"sdk"` | launchme | New in it |
| --- | --- | --- |
| 4 | 1.2.4 | lists of games in the library, icons, when a game was last played, answers that close the window |
| 3 | 1.1.2 | badges on games, pages of covers, a picture for the shop |
| 2 | 1.1.1 | downloads through launchme, mods for emulated games |

## What is where

```text
plugins/     a folder for each plugin; one with only source.json lives in its author's repository
template/    a plugin to start from
mods/        mods for games, which work together with launchme
sdk/         the C header (the same as in launchme) and the C++ helpers around it
cmake/       fetches the plugins from other repositories
tests/       tests of the plugins, run on all three systems
tools/       catalogue.py writes catalogue.json, notes.py the text of a release
```

To publish: rename *Next* in the changelog to `packages-<n>` with the date, push it to `main`, then push a tag of the same name. The
workflow builds everything, makes the release with that part of the changelog and updates the catalogue.

## Licence

GPL-3.0 ([LICENSE](LICENSE)), except `third_party/` and what the notice beside a part says. What a plugin downloads belongs to its authors.
