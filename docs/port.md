# The port

How the game's source becomes a program for the systems of today. How to build it is in [Building](building.md), how it is tested in [Checks](checks.md).

The game itself is in `src/game` and `include/game`, the same files for the console and for every other system, called the *host* here. What only the host needs stands under `#if __GNUC__ >= 3` or behind a macro of `include/port`, which vanishes for the console. The console's build proves that such an edit has not changed the game.

| Folder | What it has |
|---|---|
| `include/port` | what the game's source uses of the port: types, casts, script cells, declarations of the console's libraries |
| `src/data` | conversion of the disc's data, script cells, the game's heap and stacks |
| `src/sdk` | the console's libraries, written anew, one file for each; only `gx_*.cpp` have the headers of Aurora, which draws. `null_*.cpp` stand in for functions that a program does not have (`null_functions.h`) |
| `src/shell` | the player's program: window, pace, sound device, controllers |
| `src/shell/start` | its start (`app.h`): folders, log, settings file, disc image, messages. `platform_*.cpp` is all that differs from system to system |
| `src/options` | the settings, and the pages that the port adds to the game's Options menu |
| `src/movies` | the decoder of the movies, which leads to FFmpeg |
| `src/clib` | names that C and C++ parts of the game share; the console's maths, printing, reading and sorting, with its results to the last bit |
| `src/probe` | a check of the order in which the game's units start |
| `extern`, `patches`, `cmake` | libraries of others, and the compilers for other systems |

`src/dolphin`, `src/libc`, `src/libm`, `src/libsn`, `src/libgcc`, `src/Runtime`, `src/bink` and `src/zlib` are the console's own libraries. Only the console's build uses them, but for a few files that `CMakeLists.txt` names.

## Rules for the source

- **Same input, same run, on every system.** Nothing that is drawn, heard or measured may change the course of the game.
- Pointers have 8 bytes and numbers the order of the host. A pointer never goes through an `int`. Sizes and offsets are `sizeof(T)` and `OFFSET_IN(T, member)`, never numbers.
- A decimal number becomes a whole one by `ToS32` or `ToU32`, because processors differ in what they make of numbers that do not fit.
- The compiler's flags are the same everywhere, without `-ffast-math` and without joining a product and a sum into one step.
- No code of the game assumes an operating system, a keyboard or a desktop. What differs belongs into `src/shell` or `src/sdk`.

## Data of the disc

The data of the disc is converted while a file loads, chunk by chunk (`src/data/chunk_converter.cpp`): the console's byte order and 4-byte links go in, structures of the host come out. Where the members lie on the console is in `file_layouts.inc`, which `tools/make_layouts.sh` generates. Nothing in a file is trusted: a damaged chunk, or one of another game, ends the program with a message that names the file and the place, or calls `gChunkFault`.

When the image cannot be read any more, the drive is one without a disc (`src/sdk/dvd.cpp`). The game has all that belongs to it: it shows its message, stops the music and waits for what it has asked for. The image is looked for twice a second, and when it is back the game goes on; music and movies begin again.

## Scripts

A cell of the script machine has 32 bits, as on the console, and a pointer does not fit into it. So a cell holds the offset in the game's memory, or the number of a function or a global variable (`include/port/script_cell.h`). The stacks of all threads of the game lie in that memory too, because scripts point to variables on them.

Scripts keep addresses of deleted actors, in lists of dead enemies for instance, and compare them with those of new ones. So freed memory waits until 134 MB of it have come together before it is used again (`src/data/heap_blocks.cpp`). Without that, a new enemy could be taken for a dead one, and the size of any structure of the port would decide about the course of the game.

## Threads and time

Threads and tasks of the game have stacks of their own in the arena and take turns on one thread of the host (`src/sdk/os_thread.h`). A program starts the game with `Threads__Run`. Time is counted, not measured, until `Time__UseHostClock` (`src/sdk/os_time.h`): every run is then the same.

A retrace of the picture comes when all threads wait. The player's program only puts that moment off until it is due: [Window and pace](window.md).

## Pictures

Aurora draws what the game sends to the console's graphics chip. [Aurora](aurora.md) says how it is used and what the *Look* adds: light by the pixel, occlusion, bloom, colours.

Pictures wider than 4:3 (`Gfx__SetPictureShape`) show more of the level at the sides, from a wider projection and a second volume for culling (`View::wideFrustum`); menus and texts stay in the middle, what the game shows in the corners during play (juju flask, scores, times, items) stays as far from the edge as on the console, plain areas that touch an edge of the 4:3 screen go on to the edge of the picture, and the stones of the main menu go on (`port/picture_place.h`): those of the player's program are made for each shape, the console's as their mirror image. The game asks what was drawn: particles live and actors move their bones only while they are seen, and Tak's boat feels the drops that fall into the water. All that still goes by the 4:3 picture. What only the sides show has particles (`effects/side_particles.cpp`) and poses (`models/side_poses.cpp`) of its own, so the run is the same at every width.

## Sound

The sound comes in ticks of 5 ms with the retraces (`src/sdk/ai.h`): music, voices and movies add their samples up, and a sound device or a file gets the sum. The game never waits for the device: about 90 ms of sound lie in between, and [their pitch stays the same](window.md) whatever the game does.

The 64 voices of the console's sound library are `src/sdk/ax.cpp`, with `ax_mixer.cpp` for what the sound processor did, `mix.cpp` for the volumes and `axfx.cpp` for the reverb. They have what the game uses: ADPCM samples, linear interpolation, two channels, one auxiliary bus. A voice that is cut off fades within a few milliseconds instead of clicking, as on the console.

## Movies

The movies are Bink files. `src/sdk/bink.cpp` takes the place of the console's library: it reads them, and it counts in retraces when a frame is due and in ticks of the sound where the sound is, so neither the decoder nor the speed of the computer changes the course of the game. FFmpeg's libavcodec decodes behind `src/movies/decoder.h`; the first configuration builds it with nothing but Bink (`extern/movies.cmake`), as two shared libraries that belong beside the program and may be replaced. A program shows movies after `Movies__Use(MovieDecoder__Find())`. Built with `-DJIBOLBA_MOVIES=OFF` there is no decoder, and the game goes on as if each movie were over at once.

## Controllers

`src/shell/input.h` has the controllers, the keyboard with the mouse, the touch screen and the motors. The first port is player 1; a controller takes the lowest free port when a button on it is pressed for the first time, and gets it back after it was pulled out. [Playing](playing.md#controls) has the keys. A key has an action (jump, attack, use), and which button of the console that is depends on where the player is: on foot, on the river, on a board, in a menu. `Name` and the press itself go through the same function, so no hint can name another key than the one that works.

The mouse is no stick: a hand that stops has to stop the view. From its first movement on `src/game/camera/mouse_look.cpp` has the camera, turns it before the actors move, so that Tak goes by the new view at once, and gives it back in cutscenes and after the C stick was used. As long as the player can act he can look around, also on a ledge and in the three rifts, whose camera a script leads: there the mouse turns the view from where the script has it, until the script wants another direction. The guardian turns himself. Rivers, races, the last fights and fields that are seen as a whole keep their view (`tests/levels/views.cpp`). A tape keeps the angle by which the view was turned (T2REC4 in `src/sdk/input_tape.h`) and not the way of the mouse, so no setting matters for it. Without a mouse nothing of this happens.

In the menus the mouse is a pointer (`src/game/menus/menu_pointer.cpp`, `include/port/menu_pointer.h`). `input.cpp` turns its place in the window into one on the 4:3 screen of the menus, whatever the shapes of window and picture are, and a tape keeps that place with the movements and clicks (T2REC5), and whether it is in a black bar beside the picture, where there is nothing to point at, so a run played by pointer is the same run again in any window. Each menu asks in its own input function what is under the pointer, by the matrix with which a thing was drawn last, and calls what its buttons call. A left click is never the A button there. The windows rock, so the light follows when another row comes under a pointer that rests, and `MenuPointer__Weigh` sees to it that a click never takes an entry that is not lit. A new menu that does not ask cannot be clicked at; `Place::goesOn` in `game_input.cpp` is for pages with nothing to point at. While the pointer rests, keys and controllers move the selection as on the console, and without a mouse nothing of this happens.

The hints show what the player used last (`src/options/hints.h`): pictures of his keys and mouse buttons, or of the buttons of an Xbox, PlayStation or Nintendo controller, take the place of the console's in every menu and hint, and "Press START" names his button. One button of the console can be two keys, as B is `Escape` in a menu and the left mouse button in the level, so each picture says what it stands for (`ButtonUse` in `include/port/hints.h`). The sign that Jibolba has a hint has the console's X painted on its stone: `PictureOfSign` takes the picture out of the game's memory, lets the stone go on over the X and draws the player's button there, and the hint box says once what it means. *Controls* in the pause menu (the console's *Control Information*) names the mouse where it turns the view, which the camera itself says (`MouseLook__TurnsView`), and gets new entries when the player takes another device while it is open (`Hints__AreControlsOld`). The page with a picture of the console's controller becomes a list. At the start of the first level a hint says how to walk and look, once the level's name has faded out and until the player has walked. Where a voice asks there for the C stick and the game waits for it, another one says what to move. While a camera flight, a cutscene, a voice line or a script takes the controls away, a hint that names a button is hidden, and the player reads it afterwards for as long as he has missed it (`IsHeld` in `src/options/hints.cpp`); what the game waits for meanwhile stays, as the lesson about looking around and the texts of the Dinky Temple. All of this is only shown and never remembered by the game, so its course is the same with every device. `src/options/button_pictures.cpp` draws them, nothing of them is from a file. No other picture of the disc has a button in it but those of the controller, whose page becomes the list, and one that the game never shows. A GameCube controller and the touch screen have the console's. When a controller is pulled out in a level, START is pressed for the player, so a tape has the pause like any other, and a message stays until the controller is back, another one takes its place or somebody plays on by keyboard. Without `hints::Use` the game shows what the console shows. `tests/options/hints.txt` goes through all of this.

## Saved games

The memory card is a file with the bytes of a card of the console (`src/sdk/card.h`, `card_image.h`), as Dolphin has them in `MemoryCardA.USA.raw`: cards of Dolphin can be put in its place, and ours in theirs. `Card__Import` copies a single save out of a `.gci` file; in the player's program the page Game of the Options menu does it (`src/shell/save_options.cpp`), only while no level runs, because a running game may already have chosen the place of its next save. The file is replaced as a whole when a save is complete, so whatever stops the program leaves the old card or the new one. For a player another thread writes it (`Card__WriteBehind`), and the game waits for that for two retraces at most: an error until then is the game's own card error, a later one is tried again and told to the player when he leaves. A program gives the game a card with `Card__Insert`; without it the slot is empty. The player's program speaks of a save file and a disc image where the console's texts have the memory card, the POWER button and the booklet (`include/port/host_words.h`); all other programs keep the console's words, for comparisons with the reference. Its pause menu has an order of its own too, and no potions in a Dinky game (`gHostPauseOrder` in the same file). The player's card is `card/MemoryCardA.USA.raw` in his folder. A save is in the console's layout and byte order (`include/port/save_order.h`): each `SaveRestore` turns its record with `SAVE_ORDER`, from sizes that `tools/make_layouts.sh` generates. A new member in a record needs that script and nothing else. Script variables with addresses are the one thing that cannot go from one program to another; `src/game/script/thread_state.cpp` says what becomes of them.

## Settings

The settings file is `settings.conf`; `src/shell/start/settings.cpp` has the table of its keys, `src/options/options.cpp` the pages of the menu. A part of the port says with `options::Provide` how it carries a setting out, and what nobody provides is not in the menu. An action answers with `options::Say`, on a page of its own. "Quit Game" in the main menu is there if somebody provides `quit`. Only a program that calls `options::ShowPages` has these pages; the others open the game's original screen. The game itself does not notice any of these settings.

## Main menu

The console's main menu has stones for five entries around its ring. The player's program has a sixth, *Quit Game*, and so a wall with six equal places (`gHostMainMenu` in `include/port/main_menu_ring.h`). No picture of it is in the repository: `src/options/ring_pictures.cpp` cuts the wall, the frame of the ring and longer stones out of the console's own textures while the title is loading, on a thread of its own, and `TexBind__SetPicture` shows them in place of those. The menu waits for them when it opens, so a run is the same on a slow computer; for another shape of the picture they are made anew, and until then, about a third of a second, the sides show a mirror image as in the console's menu. `main_menu_ring.cpp` knows where each part lies, which stone is at the pointer and where the arrows lead; `MainMenu` does the rest as before.

Where the program cannot be ended, or the textures of the disc are not those that the places are measured on (a checksum says so), the console's menu comes, with *Quit Game* below it if there is one. All programs that are compared with the reference have the console's menu as well. The arrows go another way in the two, so a tape on which the new one was open says so (T2REC7 in `src/sdk/input_tape.h`) and is played with it; older tapes get the console's.

Who sets `main_menu = list` gets a third one (`include/port/main_menu_wheel.h`): the wheel of stones at the left edge, the entries as a list, and the logo. `src/options/wheel_menu.cpp` is a `MainMenu` that goes its own way on the first screen while this is set, and is the one above otherwise; it also lets the wheel leave when *Extras* comes, and come back. `wheel_pictures.cpp` makes its pictures, with the same tools (`painting.h`) and on a thread in the same way (`picture_maker.h`) as those of the ring, and in place of the same textures, so only one of the two can be seen at a time. They are made only if the setting asks for them. This menu does not wait for them: until they are ready one sees the logo and the hints alone, and what buttons and clicks do does not depend on it. With other textures on the disc the ring comes. A tape says whether it began with the list (T2REC8).

The logo of the title screen and of this list has four times the dots in the player's program (`src/options/logo_picture.cpp`), made like the rest of the menus from the console's picture and never written to a file. `src/options/enlarger` has the small network of Real-ESRGAN that does it, in plain C++: it works on one or two threads for some seconds of processor time while the title is shown. The network takes the grain and the steps out of the colours; the alpha is enlarged by a spline, so that the glow stays soft, and by the network only where it ends at once. Nobody waits for it: until it is ready the console's logo is there, and then the new one becomes sharp within half a second, by its mipmaps (`HostPicture::firstLevel`), but not while the logo is on its way into the list. The original look and all programs that do not set `gHostLogo` have the console's.

## Maths and NaN

The game never calls the host's `sinf`, `sprintf` or `atof`: `src/clib/game_libc.h` gives it the console's under names of their own, and `tools/check libc` fails if a unit uses the host's.

A comparison with something that is no number (0 / 0, or a variable of a script that nobody has set) is false by the rules of C++. The console's compiler had `-ffast-math` and did not care: it turned `if (a < b) x();` into "jump over it if a >= b", so there `x()` runs for a NaN. Limits like `if (v < lo) v = lo;` therefore turn a NaN into a number on the console, and leave it here. Where a NaN can come, the source says `if (!(a >= b))`: that is the same code on the console, and the same decision everywhere. `tools/compares FILE:LINE` says for each comparison of the source which way the console goes, `tools/compares --nan` plays the levels and lists the places where a NaN is made or compared, and `function_run --zeros` calls the single functions with input that leads to 0 / 0. Where the decision of the console spoils something for good, the port decides otherwise and the source says so, as for hair in `physics/bone_chain_simulation.cpp`.
