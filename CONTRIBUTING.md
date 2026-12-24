# Add your plugin to launchme

Your plugin can stay in **your own repository**. The catalogue only points at it: which repository, which commit. Our workflow builds the
packages from that commit, so people install exactly what can be read, and launchme needs no change to show it.

1. [Write it](#1-write-it) from the template
2. [Try it](#2-try-it) in your launchme
3. [Add it](#3-add-it-to-the-catalogue): one small file in a pull request
4. [Update it](#4-update-it) by changing one line of that file

## 1. Write it

Copy the [`template`](template) folder to a new repository:

| File | |
| --- | --- |
| `plugin.json` | the manifest: `id` (yours, `yourname.something`, never changed later), version, SDK, what it adds and where. Descriptions up to 160 characters |
| `about.json` | for the shop: `author`, `homepage`, `license`; `languages` if it is of use only in some; `credits` for the projects it uses; `"systems": ["windows-x64"]` if it does not work everywhere |
| `thumbnail.jpg` | the picture in the shop: 16:9, 960x540, yours to give away |
| `README.md` | what it does, what it needs, what it keeps and where it connects |
| `*.cpp`, `*.c`, `src/` | your sources. Every file there is built, together with [`sdk/`](sdk) from here |
| `NOTICE.md` | optional: notices of others' work, packed into the ZIP |

Leave `@ARCHITECTURE@` and `@LIBRARY@` in `plugin.json` as they are; the build fills them in. What a plugin may ask and answer is in the
[messages of the SDK](https://github.com/uxandai/launchme/blob/main/docs/plugins/API.md), with a
[guide](https://github.com/uxandai/launchme/blob/main/docs/plugins/README.md) beside it. A larger example: [`plugins/backlog`](plugins/backlog).

## 2. Try it

You need git, CMake 3.24 and a C++20 compiler (Visual Studio 2022, GCC 11, Xcode 15).

```sh
git clone https://github.com/uxandai/launchme-plugins
cmake -S launchme-plugins -B build -DCMAKE_BUILD_TYPE=Release -DLAUNCHME_PLUGIN_DIR=/path/to/your/plugin
cmake --build build --config Release
```

The ZIP is in `build/packages`. In launchme: **Settings → Plugins → Install plugin from ZIP**.

For the other systems you need no other computers: the template's `.github/workflows/build.yml` builds all three on every push to your
repository and leaves the ZIPs under *Actions*.

## 3. Add it to the catalogue

Open a pull request here with one file, `plugins/<name>/source.json`. The name is short: `a-z`, `0-9` and `_`.

```json
{
  "repository": "https://github.com/yourname/launchme-quotes",
  "commit": "0123456789abcdef0123456789abcdef01234567",
  "folder": "plugin"
}
```

- `commit` is the whole 40 characters (`git rev-parse HEAD`). A branch or a tag can move, a commit cannot.
- `folder` only if `plugin.json` is not at the top of your repository.

The checks build it on all three systems. Then a person reads that commit and merges, and your plugin is in **Stores → Plugins** with the next
`packages-<n>`. Your name, your page and your licence are on it.

What gets in:

- the source under a free licence, and all of it readable: no libraries without source, no downloading of code later,
- every site it connects to listed in `network` in `plugin.json`,
- nothing that belongs to someone else without their leave, and credit for the projects it uses,
- no links to games, keys or firmware, no ads, no collecting of data,
- it says what it changes on the computer, and leaves saves and accounts alone unless that is its job.

A plugin runs with the player's rights, so this reading is slow on purpose. We may ask questions, and we take a plugin out if it breaks these rules later.

## 4. Update it

Raise `version` in your `plugin.json`, then open a pull request which changes `commit`. Players get it as an update they accept.

## Changes to what is already here

A fix to one of our plugins, to the SDK's helpers or to a mod: an ordinary pull request, with a test where it can be tested and a line under
*Next* in [CHANGELOG.md](CHANGELOG.md). A small plugin may also live here as a whole, in `plugins/<name>`, if you would rather not keep a repository.

Something the SDK cannot do yet: [an issue in launchme](https://github.com/uxandai/launchme/issues), saying what the plugin would do for the player.
