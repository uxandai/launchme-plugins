# Balatro on two screens, with your phone as the second

Your hand, the shop and the buttons on the phone; the table, jokers and score on the big screen. Tap a card to pick it, drag to
move it, hold to read it. For Balatro on Windows, Linux (Proton) and macOS, with [launchme](https://github.com/uxandai/launchme) 1.2.4 or newer.

**This is a proof of concept.** The link to the phone is tried end to end, with the overlay's own bridge under LÖVE 11.5 and
a browser as the phone, but not yet in Balatro itself. Tell us how it goes.

**The idea and the whole second screen are the work of the authors of
[balatro-dualscreen](https://github.com/rosbean/balatro-dualscreen)** (rosbean), who made it for two-screen Android handhelds.
`dualscreen/` is their overlay, unchanged; the button that supports them is in the game's settings. New here is only
`dsbridge.lua`, which talks to launchme instead of an Android screen. Please report trouble with the phone here, not to them.

## Install

You need your own Balatro (the overlay was made for 1.0.1o) and [Lovely](https://github.com/ethangreen-dev/lovely-injector), which loads mods.

1. Install Lovely as its page says. On Windows that is one DLL beside `Balatro.exe`; on Linux with Proton also the launch
   option from that page.
2. Unpack `balatro-second-screen.zip` from [Releases](https://github.com/uxandai/launchme-plugins/releases) into the `Mods` folder:
   - Windows: `%AppData%\Balatro\Mods`
   - Linux (Steam, Proton): `~/.steam/steam/steamapps/compatdata/2379780/pfx/drive_c/users/steamuser/AppData/Roaming/Balatro/Mods`
   - macOS: `~/Library/Application Support/Balatro/Mods`
3. In launchme: Settings → System → Phone, switch it on and join your phone.
4. Start Balatro. On the phone open launchme, then **Second screen** under *Now*, and turn the phone sideways.

Close the page on the phone and the hand comes back to the big screen. In the game: Options → Settings → Dual Screen.

## How it works

`dsbridge.lua` connects to launchme on this computer only (127.0.0.1:47613) and sends it the pictures the overlay draws, at most
30 a second; launchme passes them to the phone in your home network. The messages:
[SECOND_SCREEN.md](https://github.com/uxandai/launchme/blob/main/docs/SECOND_SCREEN.md). Nothing goes to the internet, and there is no part of Balatro here.

Without the game: `love test <this folder> 8` draws two cards and prints what your touches became.

## Licence

GPL-3.0, as the original ([COPYING](COPYING), [NOTICE.md](NOTICE.md)). Balatro belongs to LocalThunk and Playstack, who have nothing to do with this.
