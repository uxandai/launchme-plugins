# Box scans: the list

`boxes.zip` says which scans of a game's box (front, back, spine) the [LaunchBox Games Database](https://gamesdb.launchbox-app.com) has.
It holds titles and file names only, no pictures. launchme downloads it when a player switches "Box scans" on, then fetches a
picture from the database's own server when the player looks at that game's box.

Made by `tools/box_index.py` from the database's daily `Metadata.zip`.
