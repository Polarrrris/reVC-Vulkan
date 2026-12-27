GTA: Vice City (reVC-Vulkan) for Linux and the Steam Deck
https://github.com/Polarrrris/reVC-Vulkan

You need your own copy of the game: the American PlayStation 2 disc, or the PC version (not the Definitive Edition).

1. PlayStation 2: copy the image (.iso or .chd) of your disc (SLUS-20552) into this folder. Any name will do.
   PC: copy all files of the installed game into the folder "game" here (make that folder first).
2. Start play.sh: double-click it and choose "Execute" or "Run", or run ./play.sh in a terminal.
   With a disc, the first start makes the game's files and needs 2.4 GB. Then the game starts, and you can delete the image.

Steam Deck: unpack this in Desktop Mode, add play.sh in Steam with "Add a Non-Steam Game", then start it in Game Mode.

You need a Vulkan driver and glibc 2.38 or newer (Ubuntu 24.04, Debian 13, SteamOS 3.7, or newer ones).
Settings are in game/reVC.ini, saves in game/userfiles, the log of the last start is log.txt.
Saves of the PC version and of the disc version can't be exchanged. To update, unpack the new version over this one.
