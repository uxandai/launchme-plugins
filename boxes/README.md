# Box scans: the list

`boxes.zip` says which scans of a game's box (front, back, spine, cartridge or disc) the [LaunchBox Games Database](https://gamesdb.launchbox-app.com) has.
It holds titles and file names only, no pictures. launchme downloads it when a player switches "Box scans" on, then fetches a
picture from the database's own server when the player looks at that game's box.

Made by `tools/box_index.py` from the database's daily `Metadata.zip`.

Its last column names the scan of what the game came on (the front of a cartridge or card, or the disc). launchme cuts the sticker
out of it and takes the shell's colour from it.
