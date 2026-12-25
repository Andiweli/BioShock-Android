# Changelog

## 1.0

First public release of the unofficial Android launcher for the iOS version of BioShock.

- Runs the original iOS game (version 1.3.5) on Android 4.1 and newer, including the OUYA. The device must support 32-bit apps, because the iOS version contains 32-bit code only.
- First start: choose your own IPA file. The game files are read from it and converted for the device. No game files are included in the app.
- Optional voice pack: if an official voice pack of the game (`SpeechPackage.deu`, `.fra`, `.esp`, `.ita`) lies next to the IPA file, its voices and films are built in once at the start.
- When the device is short of space, the game files go to a USB drive (OUYA) or memory card.
- Texts in the languages of the original, chosen by the language of the device.
- Controller support in the menus and in the game, touch controls as on the iPhone. The touch buttons are hidden while a controller is used and come back when the screen is touched.
- All menus work with the controller: sliders and switches of the option pages, the art book, the lists of saved games. The first entry is always selected, "Yes" in yes/no questions.
- B (A on the OUYA) goes back one page, and closes the game in the main menu. In yes/no questions it selects "No".
- D-pad up plays the newest audio diary you have not heard yet. The original has only a touch button for it.
- Files are read ahead while a level is loaded: about 5 seconds on the Retroid Pocket Flip 2, about a minute on the OUYA with a USB drive.
- OUYA: the resolution of the 3D scene follows the load, menus, texts and displays stay sharp.
- Fixed two crashes of the original game that could happen on Android when pages of the pause menu were opened or closed.
- The buttons for achievements, leaderboards and statistics are hidden, their pages belong to Game Center.
