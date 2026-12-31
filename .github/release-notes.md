**Jibolba 0.2.1 fixes mouse selection in the menus.** The fixes apply to both the original look and Remaster.

- The highlight now spans the label and its controls. Moving between neighboring rows selects the row under the cursor.
- On the main menu, the clickable area follows the broken edges of the stone buttons.
- The sound panel stays on screen as it rocks. Dragging from a heading leaves sliders alone.
- The save screen highlights the first slot as soon as it opens.

Turn on Remaster under **Options → Look → Remaster**. Press `F9` to compare it with the original look.

Watch the same gameplay in Jibolba’s original look at 480p and in Remaster at 1080p (2:25).

https://github.com/user-attachments/assets/fcbe25d7-b0bc-4f00-8af2-88f364d84167

[Download the full-quality video (1080p, 441 MB)](https://github.com/AugusDogus/jibolba/releases/download/v0.2.0/Jibolba-Original-vs-Remaster.mp4)

**You need your own disc image of the USA GameCube version (`G2FE78`)** in `.iso` or `.rvz` format. The desktop packages contain no game data or music.

| System | File | Start |
|---|---|---|
| Windows 10 or newer | [Jibolba-windows-x86_64.zip](@DOWNLOAD@/Jibolba-windows-x86_64.zip) | Unpack the whole folder and start `jibolba.exe`. Windows warns, because the program is not signed: *More info*, *Run anyway* |
| macOS 13 or newer | [Jibolba-macos-universal.zip](@DOWNLOAD@/Jibolba-macos-universal.zip) | Unpack it, move `Jibolba.app` to *Applications* and open it. It is not notarized by Apple, so macOS refuses at first: *System Settings*, *Privacy & Security*, *Open Anyway* ([older versions](@SOURCE@/docs/playing.md#macos-asks-before-the-first-start)) |
| Linux on x86-64 | [Jibolba-linux-x86_64.AppImage](@DOWNLOAD@/Jibolba-linux-x86_64.AppImage) | `chmod +x Jibolba-linux-x86_64.AppImage`, then start it. With `--add-to-menu` it puts itself into your launcher. It needs glibc 2.28 (2018) and a driver for Vulkan |

## What changes in Remaster

- Break open a geode to see the crystals set into its stone shell. Smash a carved door and the wood grain follows the flying pieces.
- Look for rounder mountain ridges, wind in the trees and reflections in the rapids. Sunlight filters through branches and casts shadows across the ground.
- Characters have smoother outlines. Jibolba adds detail to the painted textures from your disc as you play.

Remaster is off by default. It works with your existing saves and needs no extra downloads or special ray-tracing hardware. If it runs slowly, try *Options → Picture → Resolution → 2x*. [How Remaster works](@SOURCE@/docs/remaster.md)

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

[SHA256SUMS](@DOWNLOAD@/SHA256SUMS) lists the checksums for the three desktop packages. Each includes the [licence](@SOURCE@/LICENSE) and [third-party notices](@SOURCE@/THIRD_PARTY.md).
