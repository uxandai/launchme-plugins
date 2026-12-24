# SCSKiller

Compiles a game's shaders before you play, so it stutters less when you do. The work is done by
[SCSKiller](https://github.com/BlueHeisenberg/SCSKiller) by BlueHeisenberg; this plugin puts it in launchme.

![SCSKiller](thumbnail.jpg)

- **In a game's menu:** *Shaders (SCSKiller)*: whether it is worth compiling, and a button that does it.
- **Game shaders:** every game SCSKiller knows, sorted into worth compiling, compiled, something else needed first, and not supported.

Compiling takes from a few minutes to well over half an hour and uses the processor hard; there is a gentler way in Settings → Plugins → ⚙. You may leave
the page, or launchme, and it goes on. Do not start that game meanwhile. **Stop** lets it finish and keep what it has started.

## Needs

- Windows, and launchme 1.2.4 or newer. On other systems the shop shows it greyed out.
- SCSKiller itself, installed by you from [its page](https://github.com/BlueHeisenberg/SCSKiller). It is not in the package.

A game that needs a recording first has to be recorded in SCSKiller's own window: that adds a file to the game's folder, and launchme does not do that.

So far tried with a stand-in for SCSKiller, not yet with the real one on a real card. Tell us how it goes.

[What changed](../../CHANGELOG.md) · GPL-3.0 · trouble with the plugin: here; with the compiling itself: at SCSKiller
