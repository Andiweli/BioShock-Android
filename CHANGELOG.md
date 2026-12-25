# Changelog

## 1.0

First version of BioShock (iOS) for Android and OUYA.

- Runs the original iOS game (version 1.3.5) on Android 4.1 and newer. The device must support 32-bit apps, because the iOS version contains 32-bit code only.
- First start: choose your own IPA file. The game files are read from it and converted for the device. No game files are included in the app.
- Optional voice pack: if an official voice pack of the game (`SpeechPackage.deu`, `.fra`, `.esp`, `.ita`) lies next to the IPA file, its voices and films are built in once at the start.
- When the device is short of space, the game files go to a USB drive (OUYA) or memory card.
- Controller support in menus and in the game, touch controls as on the iPhone. The touch buttons are hidden while a controller is used and come back when the screen is touched.
- B (A on the OUYA) goes back one page in the title menus and in the lists of saved games, and closes the game in the main menu.
- The first entry of the title menus, the pause menu and the lists of saved games is selected from the start, the easiest level in the choice of difficulty.
- The buttons for achievements, leaderboards and statistics are hidden, their pages belong to Game Center.
- Texts in the languages of the original, chosen by the language of the device.
- OUYA: the resolution of the 3D scene follows the load, texts and displays stay sharp.
- Fixed a crash of the original game that could happen when a page of the pause menu was opened or closed, for example with "Save".
- OUYA: water and marks on walls no longer show through walls and closed doors.
