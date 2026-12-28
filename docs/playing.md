# Playing

## The disc image

You need your own image of the USA version of *Tak 2: The Staff of Dreams* for the GameCube (`G2FE78`), as `.iso`, `.rvz`, `.ciso` or `.gcz`. Other versions are refused, and so are images that are cut short.

The game looks for it in this order:

1. the image that it used the last time,
2. any image that lies in the folder of the program (or of the `.AppImage`),
3. the one that you pick in the window that opens then.

`jibolba /path/to/Tak2.iso` takes another one from then on. The image is only read, never changed.

## The AppImage on Linux

Make the file executable and start it. It needs no installation; where the system cannot mount it (FUSE), it unpacks itself for the time of the game. `./Jibolba-linux-x86_64.AppImage --add-to-menu` puts the game with its icon into the menu of your desktop, `--remove-from-menu` takes it out again. After you have moved the file, add it once more.

## macOS asks before the first start

Unpack the archive and move `Jibolba.app` out of the downloads, for instance into *Applications*. Apple has not checked this app, so the first double click only says that it cannot be opened. Then:

- **macOS 15 or newer**: *System Settings*, *Privacy & Security*, further down *Open Anyway*
- **macOS 13 and 14**: click the app with the right button and choose *Open*

That is needed once for each version. A disc image that lies beside the app is found only after the app was moved.

## Controls

Every controller that SDL knows works, also several at once. A button on it, pressed for the first time, makes it the next player's. The buttons go by their place: A is the lower one, B the left, X the right, Y the upper one, Z the right bumper, L and R the triggers. The game's own hints show the keys, or the buttons of an Xbox, PlayStation or Nintendo controller, whichever you used last.

If a controller is pulled out in a level, the game pauses and says so. Connect it again, press a button on another one, or go on with the keyboard.

| | Key |
|---|---|
| Stick, C stick, D-pad | `W` `A` `S` `D`, `I` `J` `K` `L`, arrows |
| A: jump, choose | `Return` |
| B: use the weapon, back | `Backspace` |
| X: use | `X` |
| Y: throw | `C` |
| Z: ready Jibolba | `V` |
| L: juju, R: select a weapon | `Q`, `E` |
| Start: pause | `Space`, on the title screen also `Return` |
| Pause, or back in a menu | `Escape` |
| The original look and yours | `F9` |
| Full screen | `F11`, or `Alt` and `Enter` |

All but the arrows, `Escape`, `F9` and `F11` can be changed under *Options*, *Controls*. The keyboard plays for player 1 unless you give it to another player there, and even then until somebody plays with a controller. X, B and Start held together start the game anew, as on the console: what you have not saved is lost.

## Options

The game's *Options* menu, in the main menu and in the pause menu, has pages of its own for this port:

- **Picture**: full screen, shape (4:3 to 21:9), resolution, 30 or 60 pictures a second, smooth edges
- **Look**: light, shadows, glow, colours, sharpness. *Original* looks like the console, *Enhanced* is the default
- **Controls**: rumble, keys, whose the keyboard is
- **Game**: movies on or off, import a saved game, show where your saved games are

They change only what you see and hear. The game takes the same course with every setting.

The same settings and a few more, such as the graphics interface (`graphics`), are in the text file `settings.conf`, where each has a comment. `jibolba --help` lists the options of the command line.

## Your files

| | Settings | Saved games | Log |
|---|---|---|---|
| Linux | `~/.config/jibolba` | `~/.local/share/jibolba/card` | `~/.local/share/jibolba` |
| macOS | `~/Library/Application Support/Jibolba` | `card` in the same folder | `~/Library/Logs/Jibolba` |
| Windows | `%APPDATA%\Jibolba` | `card` in the same folder | `%LOCALAPPDATA%\Jibolba` |

`--folder FOLDER` puts everything into one folder instead.

The saved games lie on a memory card, the file `MemoryCardA.USA.raw`. It has the format of Dolphin's, so you can carry a card over in both directions; close the game first. *Options*, *Game*, *Show Saved Games* names the file and opens its folder.

*Import a Saved Game*, on the same page, adds a single one from a `.gci` file, as Dolphin and card readers write them. It can be chosen in the main menu only, not while you play. A `.gci` file knows whether it was Game 1, 2 or 3; if you have that one already, delete yours first under *Load Game*. `jibolba --import-save FILE.gci` does the same where the system has no window to pick a file.

## If something goes wrong

- **Short stops the first time you see something**: the graphics card's programs are compiled then and kept. They are gone the next time.
- **"The disc image cannot be read any more"**: the file lies on a drive that is gone, or it was changed or is damaged. Plug the drive in again, or put the file back, and the game goes on by itself.
- **No picture, or a wrong one**: update the graphics driver, or try another interface: `jibolba --set graphics=opengles` on Linux (it needs `libEGL.so`, which is in `libegl-dev` on Debian and Ubuntu and in `libglvnd-devel` on Fedora), `d3d11` or `vulkan` on Windows. OpenGL ES draws through X11 only, on a Wayland desktop through Xwayland.
- **"No graphics card was found" on Linux**: the driver for Vulkan is missing; the packages are `mesa-vulkan-drivers` on Debian, Ubuntu and Fedora, or NVIDIA's own driver. For a card without Vulkan try `--set graphics=opengles`.
- **The game has stopped**: `jibolba.log` says where, `jibolba.before.log` is the log of the run before. Send it along when you report the error. It also has a line for each minute with pictures and sound that came too late, which helps when the game does not run smoothly.
