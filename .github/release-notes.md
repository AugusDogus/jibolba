*Tak 2: The Staff of Dreams* as a program of your own computer: 60 pictures a second, wide screen, high resolutions and better light, or the look of 2004.

**You need your own disc image of the USA version for the GameCube (`G2FE78`)**, as an `.iso` or `.rvz`. The game is not included, and none of its models, textures, sounds or movies.

| System | File | Start |
|---|---|---|
| Windows 10 or newer | [Jibolba-windows-x86_64.zip](@DOWNLOAD@/Jibolba-windows-x86_64.zip) | Unpack the whole folder and start `jibolba.exe`. Windows warns, because the program is not signed: *More info*, *Run anyway* |
| macOS 13 or newer | [Jibolba-macos-universal.zip](@DOWNLOAD@/Jibolba-macos-universal.zip) | Unpack it, move `Jibolba.app` to *Applications* and open it. It is not notarized by Apple, so macOS refuses at first: *System Settings*, *Privacy & Security*, *Open Anyway* ([older versions](@SOURCE@/docs/playing.md#macos-asks-before-the-first-start)) |
| Linux on x86-64 | [Jibolba-linux-x86_64.AppImage](@DOWNLOAD@/Jibolba-linux-x86_64.AppImage) | `chmod +x Jibolba-linux-x86_64.AppImage`, then start it. With `--add-to-menu` it puts itself into your launcher. It needs glibc 2.28 (2018) and a driver for Vulkan |

## New in 0.1.2

- **Keyboard and mouse as in other games**: the mouse looks around, its buttons attack and throw, `Space` jumps. Nearly every key can be changed.
- **The mouse works in every menu**: point at an entry and click.
- **Hints show your own keys and buttons**, also the sign for Jibolba's hint and *Controls* in the pause menu. The first level says how to walk and look around.
- **Smoother**: the sound keeps its pitch and the pictures come more evenly while other programs are busy, and the disc image is read ahead.
- **A pause menu in a better order**: *Continue* and *Save Game* first, *Main Menu* last. *Control Information* is called *Controls* now.
- **A main menu with room for six entries**: *Quit Game* has a place of its own at the ring. It is made from the game's own stones. `Escape` on the title screen asks to quit as well.
- **Another main menu to choose**: *Options*, *Picture*, *Main Menu*, *List* puts the entries one below the other, with the game's logo beside them.
- **A log that says how a session went**: pictures, sound, and the cause of each stop. Send it along with a report.

**If you have played 0.1.0 or 0.1.1**: keys that you had changed yourself are replaced by the new ones, once, at the first start. Change them again under *Options*, *Controls*. Your saved games and all other settings stay as they are.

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

By hand, only the first three levels and a part of the fourth have been played, with keyboard and mouse on Linux. Automatic tests have played the rest, but nobody has gone from beginning to end, and 14 of the later levels and the Dinky games have only been played with random input. It has not been played on a real Windows computer, with a disc image on Apple silicon, or with real controllers. Save often, and [report](@ISSUES@) what breaks.

[SHA256SUMS](@DOWNLOAD@/SHA256SUMS) has the checksums of the three files. The source is in this tag, with its [licence](@SOURCE@/LICENSE) and [those of the parts of others](@SOURCE@/THIRD_PARTY.md); each package has them too.
