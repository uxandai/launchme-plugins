# SCSKiller

Compiles a game's shaders before you play, so it stutters less when you do. The work is done by
[SCSKiller](https://github.com/BlueHeisenberg/SCSKiller) by BlueHeisenberg; this plugin puts it in launchme.

![SCSKiller](thumbnail.jpg)

- **On a game's page:** a button with the state of its shaders: how much of them is covered (*Shaders: 87%*), out of date, or still to compile. Press it for the rest.
- **The game's window** (also in its menu): the coverage, how many shaders the game has, the last compile and the driver it was for, the size of the cache,
  and, if you use SCSKiller's recorder, what the last play found ready and what it still had to compile. One button compiles.
- **Shader precompilation:** how many of your installed games SCSKiller can work with, and only those: worth compiling, compiled, something else needed first.
  *Compile all that are ready* goes through them one after another.
- **In the widgets, also over a running game:** that game's coverage and cache; while something compiles, how far it is.

Compiling takes from a few minutes to well over half an hour and uses the processor hard; there is a gentler way in Settings → Plugins → ⚙. You may leave
the page, or launchme, and it goes on. Do not start that game meanwhile. **Stop** lets it finish and keep what it has started.

## Needs

- Windows, and launchme 1.2.4 or newer. On other systems the shop shows it greyed out.
- SCSKiller itself. The plugin fetches it (and later its updates) from [the official releases](https://github.com/BlueHeisenberg/SCSKiller/releases), checks the
  file against the release's SHA-256 and opens its installer; the rest is in the installer's own window. SCSKiller is not signed yet, so Windows may warn you.
  It is not in our package, and you may as well install it yourself.

The coverage is SCSKiller's own number: how much of the shaders it knows of waits ready in the driver's cache. It is read when you open a game's window.
There are no live numbers in a running game: SCSKiller's command line gives none.

A game that needs a recording first has to be recorded in SCSKiller's own window: that adds a file to the game's folder, and launchme does not do that.

Written from the code of SCSKiller 1.4.11 and tried with a stand-in for it, not yet with the real one on a real card. Tell us how it goes.

[What changed](../../CHANGELOG.md) · GPL-3.0 · trouble with the plugin: here; with the compiling itself: at SCSKiller
