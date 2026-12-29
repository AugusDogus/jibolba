*Tak 2: The Staff of Dreams* as a program of your own computer: 60 pictures a second, wide screen, high resolutions and better light, or the look of 2004.

**You need your own disc image of the USA version for the GameCube (`G2FE78`)**, as an `.iso` or `.rvz`. The game is not included, and none of its models, textures, sounds or movies.

| System | File | Start |
|---|---|---|
| Windows 10 or newer | [Jibolba-windows-x86_64.zip](@DOWNLOAD@/Jibolba-windows-x86_64.zip) | Unpack the whole folder and start `jibolba.exe`. Windows warns, because the program is not signed: *More info*, *Run anyway* |
| macOS 13 or newer | [Jibolba-macos-universal.zip](@DOWNLOAD@/Jibolba-macos-universal.zip) | Unpack it, move `Jibolba.app` to *Applications* and open it. It is not notarized by Apple, so macOS refuses at first: *System Settings*, *Privacy & Security*, *Open Anyway* ([older versions](@SOURCE@/docs/playing.md#macos-asks-before-the-first-start)) |
| Linux on x86-64 | [Jibolba-linux-x86_64.AppImage](@DOWNLOAD@/Jibolba-linux-x86_64.AppImage) | `chmod +x Jibolba-linux-x86_64.AppImage`, then start it. With `--add-to-menu` it puts itself into your launcher. It needs glibc 2.28 (2018) and a driver for Vulkan |

## New in 0.1.3

- **A main menu with room for six entries**: *Quit Game* has a place of its own at the ring, no longer below the others. It is made from the game's own stones.
- **Another main menu to choose**: *Options*, *Picture*, *Main Menu*, *List* puts the entries one below the other, with the game's logo beside them.
- **A sharp logo** on the title screen and in that menu. The program makes it from the one on your disc. `F9` shows the old one.
- **Menus stay in one piece at 60 pictures a second**: a window that spins open takes its frame and all its letters along.
- **Fewer short stops** in the second, fourth and fifth level, where something is seen for the first time.

**If you have not played 0.1.2**, this is new as well:

- **Keyboard and mouse as in other games**, also in every menu. Nearly every key can be changed.
- **Hints show your own keys and buttons.** The first level says how to walk and look around.
- **Smoother** pictures and sound while other programs are busy.
- **A pause menu in a better order**, and *Quit Game*, also with `Escape` on the title screen.
- **A log that says how a session went.** Send it along with a report.

Keys that you had changed yourself in 0.1.0 or 0.1.1 are replaced by the new ones, once, at the first start. Change them again under *Options*, *Controls*. Your saved games and all other settings stay as they are.

## First steps

Put the disc image beside the program, or pick it in the window that opens. Then play with keyboard and mouse, or plug in a controller:

| | |
|---|---|
| Walk, look around | `W` `A` `S` `D`, mouse |
| Jump | `Space` |
| Attack, throw | Left click, right click |
| Use, hear Jibolba's hint | `E` |
| Run faster, once Tak has learned it | Hold `Shift` |
| Change the weapon | `Q` or the wheel |
| Ready Jibolba | `F` |
| Pause, back | `Escape` |

Picture, look, keys and the speed of the mouse are in the game's own *Options* menu. `F9` shows the original look, `F11` fills the screen.

*Options*, *Game*, *Show Saved Games* opens the folder with your memory card. [Playing](@SOURCE@/docs/playing.md) has all controls and folders.

## Less tested

By hand, only the first four levels and the beginning of the fifth have been played, with keyboard and mouse on Linux. Automatic tests have played the rest, but nobody has gone from beginning to end, and 14 of the later levels and the Dinky games have only been played with random input. It has not been played on a real Windows computer, with a disc image on Apple silicon, or with real controllers. Save often, and [report](@ISSUES@) what breaks.

[SHA256SUMS](@DOWNLOAD@/SHA256SUMS) has the checksums of the three files. The source is in this tag, with its [licence](@SOURCE@/LICENSE) and [those of the parts of others](@SOURCE@/THIRD_PARTY.md); each package has them too.
