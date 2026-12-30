# Playing

## The disc image

You need your own image of the USA version of *Tak 2: The Staff of Dreams* for the GameCube (`G2FE78`), as `.iso`, `.rvz`, `.ciso` or `.gcz`. Other versions are refused, and so are images that are cut short.

The game looks for it in this order:

1. the image that it used the last time,
2. any image that lies in the folder of the program (or of the `.AppImage`),
3. the one that you pick in the window that opens then.

`jibolba /path/to/Tak2.iso` takes another one from then on. The image is only read, never changed.

## The AppImage on Linux

Make the file executable and start it. It needs no installation; where the system cannot mount it (FUSE), it unpacks itself for the time of the game. `./Jibolba-linux-x86_64.AppImage --add-to-menu` puts the game with its icon into the menu of your desktop, `--remove-from-menu` takes it out again. After you have moved the file, add it once more. If your desktop goes on showing an older icon or none, log out and in once.

## macOS asks before the first start

Unpack the archive and move `Jibolba.app` out of the downloads, for instance into *Applications*. Apple has not checked this app, so the first double click only says that it cannot be opened. Then:

- **macOS 15 or newer**: *System Settings*, *Privacy & Security*, further down *Open Anyway*
- **macOS 13 and 14**: click the app with the right button and choose *Open*

That is needed once for each version. A disc image that lies beside the app is found only after the app was moved.

## Controls

The first level says how to walk and look around until you have walked. The game's own hints show the keys, the mouse buttons, or the buttons of an Xbox, PlayStation or Nintendo controller, whichever you used last. *Controls* in the pause menu lists those of the level you are in. While you cannot act, in a scene for instance, a hint that asks for a button waits until you can.

### Keyboard and mouse

| | |
|---|---|
| Walk | `W` `A` `S` `D`; slowly with `Ctrl` |
| Look around | Move the mouse, or `I` `J` `K` `L` |
| Jump | `Space`; twice for a double jump, and hold it to glide |
| Attack | Left click; hold it for a stronger blow |
| Throw, special attacks | Right click; hold it to throw further |
| Use, lift, ride; hear Jibolba's hint while his face is at the top right | `E` |
| Juju power: run faster, jump higher, hit harder | Hold `Shift` |
| Change the weapon | `Q` or the wheel |
| Ready Jibolba | `F` |
| Pause | `Escape` or `P` |

On rivers, in races, and in some fights and Dinky games that show the whole field, the view is fixed and the mouse does not turn it. *Controls* in the pause menu has *Look Around* where it does.

`Shift` does nothing until Tak has learned his first juju power, in the second level, and it uses up mana.

| In other places | |
|---|---|
| Menus | Point and click: a left click chooses what the pointer is at, or presses the button there, and does nothing beside that. Or move with the arrows, `W` `A` `S` `D` or the wheel and choose with `Enter`. `Escape` or right click goes back, `Delete` deletes a saved game |
| River | `Ctrl` ducks, `Shift` hovers |
| Catapult | `W` and `S` drive, left click fires, `Shift` is the boost |
| Snowboard | Left click grabs, right click grinds, `Shift` is the turbo, `Q` and `E` drift in the air |
| Jibolba | The mouse or `W` `A` `S` `D` steer him (`W` is up), left click throws him and lets him bite, right click puts him away, `E` puts an enemy to sleep |
| Telescope | The wheel zooms, any click leaves |

| Always | |
|---|---|
| The original look and yours | `F9` |
| Full screen | `F11`, or `Alt` and `Enter` |

All but the arrows, `Escape`, `F9`, `F11` and what the menus use can be changed under *Options*, *Controls*: select an action, then press a key, a mouse button or the wheel. *Mouse Speed* and *Invert Mouse* are there too, and *Default* brings the standard of a page back.

In a menu a bar can be pulled, a click at one of two values or at an arrow takes that one, and a click at the name goes on to the next value. The entry that is lit is the one that a click takes. After keys or a controller have moved the light, a click without a move of the mouse only lights what the pointer is at. In the Dinky Temple a figure is chosen by a click at it. Your character comes to the front then, and a click at him there goes on; the arrows at the sides go through the characters and the games. On a page that only has something to read there is no pointer, and any click goes on.

The pointer belongs to the game while you play, also with a controller. It is free in the menus, and after you have switched to another window until you play on. After a controller, move the mouse, however slowly, and you play with it again, wherever the pointer was; a table that shakes is not enough. With *Mouse Speed* off the pointer is free beside a controller. On some computers the trackpad rests while keys are held: that is a setting of the system, and `I` `J` `K` `L` still work.

The voices in the game still speak of the buttons of a GameCube controller. What you have to press stands at the foot of the screen.

The keyboard plays for player 1 unless you give it to another player under *Controls*, and even then until somebody plays with a controller.

### Controllers

Every controller that SDL knows works, also several at once. A button on it, pressed for the first time, makes it the next player's. The buttons go by their place: A is the lower one, B the left, X the right, Y the upper one, Z the right bumper, L and R the triggers.

If a controller is pulled out in a level, the game pauses and says so. Connect it again, press a button on another one, or go on with the keyboard.

X, B and Start held together start the game anew, as on the console (`E`, left click and `P` on the keyboard): what you have not saved is lost.

### Leaving the game

*Quit Game* in the main menu ends the program, after a question. `Escape` on the title screen asks the same, and so does the back button of a controller. In a level *Main Menu* in the pause menu leads back to the title, *Dinky Temple* in a Dinky game to the temple; to end the program from there at once, choose *Options*, *Quit Game*. What you have not saved is lost in each case. The close button of the window and the taskbar end the program without a question.

## Options

The game's *Options* menu, in the main menu and in the pause menu, has pages of its own for this port:

- **Picture**: full screen, shape (4:3 to 21:9), resolution, 30 or 60 pictures a second, smooth edges, and *Main Menu*: *Ring* has the entries around the ring of stones, *List* has them one below the other, beside the wheel at the left edge and the game's logo. You see it when you are back in the main menu
- **Look** includes light, shadows, glow, colours, sharpness and *Remaster*. *Original* looks like the console. *Enhanced* is the default
- **Controls**: rumble, whose the keyboard is, speed and direction of the mouse, keys and mouse buttons
- **Game**: movies on or off, import a saved game, show where your saved games are

They change only what you see and hear. The game takes the same course with every setting.

### Remaster

In *Options*, open *Look* and turn **Remaster** on. It adds new scenery, rounds nearby characters and mountain snowbanks, paints larger textures from your disc and changes the lighting, sky and water. Some textures sharpen over the first few seconds in a new place. You can keep playing while they do.

This is a *My Own* look. Press `F9` to see *Original* and again to return. To keep the resolution and your other settings while comparing, use the *Remaster* switch itself. *Enhanced* and *Original* both turn it off.

If the game runs slowly, try *Picture*, *Resolution*, *2x* or turn off *Smooth Edges*. Remaster needs no extra downloads or separate disc. See [how it works](remaster.md).

The same settings and a few more, such as the graphics interface (`graphics`), are in the text file `settings.conf`, where each has a comment. The first start after 0.1.0 or 0.1.1 takes the old keys out of it, because they meant the buttons of a controller, and writes the new standard ones into it. That happens once, and all other settings stay. `jibolba --help` lists the options of the command line.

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

- **Short stops in the first minute**, or something that appears a moment late the first time you see it: the graphics card's programs are compiled then and kept. That is gone the next time.
- **Short stops now and then**: when another program begins to use the graphics card, such as a browser or a chat, the driver may let the game wait for some tenths of a second. The sound goes on. `jibolba.log` has a line for each stop with its cause.
- **"The disc image cannot be read any more"**: the file lies on a drive that is gone, or it was changed or is damaged. Plug the drive in again, or put the file back, and the game goes on by itself.
- **No picture, or a wrong one**: update the graphics driver, or try another interface: `jibolba --set graphics=opengles` on Linux (it needs `libEGL.so`, which is in `libegl-dev` on Debian and Ubuntu and in `libglvnd-devel` on Fedora), `d3d11` or `vulkan` on Windows. OpenGL ES draws through X11 only, on a Wayland desktop through Xwayland.
- **"No graphics card was found" on Linux**: the driver for Vulkan is missing; the packages are `mesa-vulkan-drivers` on Debian, Ubuntu and Fedora, or NVIDIA's own driver. For a card without Vulkan try `--set graphics=opengles`.
- **The game has stopped**: `jibolba.log` says where, `jibolba.before.log` is the log of the run before. Send it along when you report the error. It also says for each minute, and for the whole session, how many pictures and how much sound came too late, which helps when the game does not run smoothly.
