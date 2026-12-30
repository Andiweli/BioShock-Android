# BioShock (iOS) for Android and OUYA

Unofficial Android launcher for the iOS version of **BioShock**. It loads the original game code from **your own IPA file**
and replaces the Apple system functions with Android ones. The game is not emulated and not rebuilt.

![OS](https://img.shields.io/badge/Android-4.1%2B-green)
![Architecture](https://img.shields.io/badge/architecture-32bit-orange)
![Controls](https://img.shields.io/badge/Controls-Gamepad%20%2F%20Touch-blueviolet)
![AI](https://img.shields.io/badge/AI-assisted%20coding-6e7781)

[![Join The Lair on Discord](https://img.shields.io/badge/Discord-The%20Lair-5865F2?logo=discord&logoColor=white)](https://discord.gg/AB3WVBqD5G)

> [!IMPORTANT]
> **You need your own copy of the game.** Nothing here contains the game, and this project does not offer, link to or
> help to find it. Please don't share the files the app makes from your copy.

<p align="center">
  <img src="screenshots/menu.jpg" width="32%" alt="Main menu, the first entry is selected">
  <img src="screenshots/plasmid.jpg" width="32%" alt="Electro Bolt in the Medical Pavilion">
  <img src="screenshots/medical-pavilion.jpg" width="32%" alt="Medical Pavilion with the pistol">
</p>

## Features

- Runs the original iOS game code (32-bit)
- Made for Android 4.1 and newer, including the **OUYA**
- One-time import of the game files from your IPA, with the textures converted for the device
- Optional: an official voice pack of the game next to the IPA is built in at the start
- Controller support in the menus and in the game
- The game's own touch controls. The touch buttons are hidden while you play with a controller and come back when you touch
  the screen
- Texts in the language of the device, as far as the game has it

## Where it stands

As of version 1.0.1:

| Part | State |
|---|---|
| Import of the IPA | Works on the Retroid Pocket Flip 2 (about 2 minutes) and the OUYA (about 7 minutes) |
| Voice pack | German pack tested on both devices (30 and 90 seconds) |
| Menus, sound, films | Work on both devices |
| Levels | Plane crash, Welcome to Rapture and Medical Pavilion start and run. **The game has not been played through to the end yet** |
| Controller | Menus, moving, shooting, reloading, changing weapons and plasmids, map, saving and loading work |
| Touch | Menus and the touch buttons work, longer play by touch only is not tested |
| Hacking | Works with the controller |
| Achievements, leaderboards, statistics | Not available, hidden in the main menu |

### Speed

| Device | Frames per second |
|---|---|
| OUYA (Android 4.1.2, Tegra 3) | 14 to 35, depending on the place, about 40 in the pause menu. Loading a level takes about a minute |
| Retroid Pocket Flip 2 (Android 13) | 45 to 55 in the first levels. Loading a level takes about 5 seconds |

Other devices have not been tested yet.

## Requirements

- An ARM device that can run **32-bit apps**, with Android 4.1 or newer and OpenGL ES 2.0. Many phones since 2023 run
  64-bit apps only, the game can't start there
- About 3 GB of free space for the game files, plus room for the IPA itself during the import if it is not on a USB drive
- A game controller or a touchscreen
- Your own IPA file of BioShock, **iOS version 1.3.5**

An IPA that is encrypted by the App Store can't be used. The app checks the file and tells you.

## First start

1. **Copy your IPA file to the device**, for example to the `Download` folder. On the OUYA, a USB drive is best.
2. Optional: put the voice pack (`SpeechPackage.deu`, `.fra`, `.esp` or `.ita`) next to it.
3. **Install the APK and start the app.** It looks for the file by itself. If it is not listed, pick it yourself
   (Android 4.4 and newer).
4. **Wait for the import.** After that the game starts.

The import happens only once. The IPA is not needed afterwards and can be removed from the device.

The game is stored in `Android/data/com.ast.bioshockios/files`, on the first storage with enough room: the internal storage, a memory
card, or the USB drive of the OUYA. The saved games are in `Documents/SaveGames` there. **Android deletes this folder when the app is
uninstalled**, so copy `Documents` to another place before. On the OUYA, a game imported with version 1.0.3 or older stays in the
folder `BioShock` on the USB drive and is still used.

## Controls

| Button | OUYA | In the game |
|---|---|---|
| Left stick, right stick | the same | Move, look |
| R2 | R2 | Shoot |
| L2 | L2 | Use the plasmid |
| R1 | R1 | Weapon in hand, next weapon |
| L1 | L1 | Plasmid in hand, next plasmid |
| B | A | First aid kit |
| Y | Y | Crouch |
| X | U | Hack, when a machine offers it |
| D-pad left | D-pad left | Reload |
| D-pad right | D-pad right | Map |
| D-pad up | D-pad up | Play the newest unheard audio diary |
| D-pad down | D-pad down | Overview of all weapons, ammunition and plasmids |
| Start | Menu | Pause |

In the menus: D-pad, A (O on the OUYA) selects, B (A on the OUYA) goes back and closes the game in the main menu. On the
option pages, left and right change the sliders and switches. In yes/no questions, B only selects "No".

In the overview: left and right go through the weapons, down goes on to the other kinds of ammunition and to the plasmids, A or B
closes it and takes what is selected. When you find a new plasmid: left and right choose the slot, A places the plasmid there, down
leads to the description. In the gene bank: choose the row with A, go to a slot, then right to a stored plasmid or tonic, and A swaps
the two.

## Building

You need the Android SDK (platform 36), NDK 23.2.8568313, CMake 3.22.1 and JDK 17 or newer. This NDK is the last one that
supports Android 4.1.

```
./gradlew assembleDebug
```

## Legal

This is a non-commercial fan project. It is not affiliated with, endorsed by or sponsored by 2K, Take-Two Interactive or
Irrational Games.

BioShock is a trademark of Take-Two Interactive Software. The game, its code, art, music, sound and films belong to their
owners. They are named here only to say which game and which devices this project is about.

## License

The project's own source code: [MIT](LICENSE).

The license does not cover the game, its files, its trademarks or pictures that show BioShock artwork, such as the app icons
and screenshots.
