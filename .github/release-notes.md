*Tak 2: The Staff of Dreams* as a program of your own computer: 60 pictures a second, wide screen, high resolutions and better light, or the look of 2004.

**New in 0.1.2**: keyboard and mouse as in other games, with the mouse for looking around and in the menus, and hints that name your own keys. The sound keeps its pitch and the pictures come evenly while other programs are busy as well.

**You need your own disc image of the USA version for the GameCube (`G2FE78`)**, as an `.iso` or `.rvz`. The game is not included, and none of its models, textures, sounds or movies.

| System | File | Start |
|---|---|---|
| Windows 10 or newer | [Jibolba-windows-x86_64.zip](@DOWNLOAD@/Jibolba-windows-x86_64.zip) | Unpack the whole folder and start `jibolba.exe`. Windows warns, because the program is not signed: *More info*, *Run anyway* |
| macOS 13 or newer | [Jibolba-macos-universal.zip](@DOWNLOAD@/Jibolba-macos-universal.zip) | Unpack it, move `Jibolba.app` to *Applications* and open it. It is not notarized by Apple, so macOS refuses at first: *System Settings*, *Privacy & Security*, *Open Anyway* ([older versions](@SOURCE@/docs/playing.md#macos-asks-before-the-first-start)) |
| Linux on x86-64 | [Jibolba-linux-x86_64.AppImage](@DOWNLOAD@/Jibolba-linux-x86_64.AppImage) | `chmod +x Jibolba-linux-x86_64.AppImage`, then start it. With `--add-to-menu` it puts itself into your launcher. It needs glibc 2.28 (2018) and a driver for Vulkan |

## First steps

Put the disc image beside the program, or pick it in the window that opens. Then play with keyboard and mouse, or plug in a controller:

| | |
|---|---|
| Walk, look around | `W` `A` `S` `D`, mouse |
| Jump | `Space` |
| Attack, throw | Left click, right click |
| Use | `E` |
| Run faster, once Tak has learned it | `Shift` |
| Pause | `Escape` |

The game's hints show your own keys and buttons. Picture, look, keys and the speed of the mouse are in the game's own *Options* menu. `F9` shows the original look, `F11` fills the screen.

*Options*, *Game*, *Show Saved Games* opens the folder with your memory card. [Playing](@SOURCE@/docs/playing.md) has all controls and folders.

**If you have played version 0.1**: the controls are new, and keys that you had changed yourself are back at the standard. Change them again under *Options*, *Controls*. Everything else, and your saved games, stay as they are.

## Less tested

Nobody has played the port from beginning to end, and 14 of the later levels and the Dinky games have only been played with random input. It has not been played on a real Windows computer, with a disc image on Apple silicon, or with real controllers. Save often, and [report](@ISSUES@) what breaks.

[SHA256SUMS](@DOWNLOAD@/SHA256SUMS) has the checksums of the three files. The source is in this tag, with its [licence](@SOURCE@/LICENSE) and [those of the parts of others](@SOURCE@/THIRD_PARTY.md); each package has them too.
