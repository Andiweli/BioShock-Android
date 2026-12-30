# Changelog

## 1.0.4

- OUYA: the game files and saved games are stored in `Android/data/com.ast.bioshockios/files` now, as on every other device, on the internal storage or on the USB drive. Before, the folder `BioShock` on the USB drive was used. A game that is already stored there stays in use with its saved games, nothing has to be imported again. Its contents can also be moved to the new place by hand.
- An IPA or a voice pack is also found in the app's own folder on a memory card or USB drive.

## 1.0.3

- The page for a new plasmid works with the controller: left and right choose the slot, A (O on the OUYA) places the plasmid. Before, the button "Place in slot" could not be reached, the page could not be closed, and after saving and loading the plasmid was in no slot. A plasmid that went missing this way is not lost: it is in every gene bank and can be put into a slot there.
- Gene bank: the selected plasmid blinks now, a slot counts as soon as the D-pad is on it, and B goes back. Before, nothing showed where the D-pad was.
- B also closes the notes about new plasmids and slots, and their "Close" button is selected from the start.
- D-pad down opens the overview of all weapons, kinds of ammunition and plasmids. The D-pad chooses in it, A or B closes it. Before, no button opened it, and only the closing button could be reached.

## 1.0.2

- A second variant of the iOS version 1.3.5 is accepted now, the one changed for iOS 8.4. Before, the import said it was another version.

## 1.0.1

- Fixed a crash right at the beginning of the Medical Pavilion: the game closed when you left the pressure chamber and the first hint appeared.
- Fixed a crash when loading or overwriting a game that was saved between midnight and one o'clock.
- Fixed a rare crash while another level was loaded.
- OUYA and other devices with little memory: the game now gives unused memory back at every change of the level. Before, Android could end the app after several level changes in one session.
- Fixed the start with a busy USB drive or memory card: Android closed the app when the drive needed more than 5 seconds to answer.
- "Overwrite" is now selected when you choose an existing game on the save page, and B (A on the OUYA) closes that question.
- Faster on the OUYA and other Tegra 3 devices: the graphics driver now works on a processor core of its own. In the same fight 29.7 instead of 26.7 frames per second, in the slowest part 24.9 instead of 20.7.
- The figures are calculated about twice as fast (measured on the OUYA), which helps most in fights.
- Some work the game repeated for every picture without need is skipped.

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
