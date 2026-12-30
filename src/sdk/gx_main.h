#pragma once
// Aurora draws what the game sends to GX. This file starts and stops it and says where a picture begins and ends. Everything here belongs to the first
// thread of the program; the GX functions themselves may be called by one thread at a time, between BeginPicture and EndPicture.
// No header of Aurora is included here: its GX types have the names of the game's.
#include <stddef.h>
#include <stdint.h>
#include <string>
#include <vector>

namespace gx_main {
// What the console's picture does not have. Nothing here changes the course of the game. Each may change at any time and counts from the next picture on.
struct Look {
    enum Colour { kNatural, kVivid, kWarm };
    bool light_by_pixel = true;         // smooth light on large triangles; false: at their corners, as on the console
    bool highlights = false;            // shining spots, only with light_by_pixel
    bool remaster = false;              // original 3D scenery, detailed surfaces and light traced through the scene
    unsigned anisotropy = 16;           // sharp textures at flat angles: 2, 4, 8 or 16; 0: as the game asks. Aurora takes the value of the start for its
                                        // largest one, so another one later becomes that or the half of it, whichever is nearer
    float occlusion = 0.6f;             // darker corners. This and the next three: 0 (off) to 1, for the scene alone, not for what the game draws over it
    float bloom = 0.4f;                 // glow around bright places
    float sharpening = 0.3f;
    float colour_strength = 0.6f;
    Colour colour = kNatural;
    float resolution = 0;               // times 640x480; 0: as many pixels as the window or the headless picture has
};
Look OriginalLook();                    // nothing of it, at 640x480. With Settings::msaa 1 it is the console's picture
void SetLook(const Look& look);
const Look& CurrentLook();

struct Settings {
    const char* title = "Jibolba";
    const char* folder = nullptr;       // for compiled pipelines and the settings of controllers; must exist. nullptr: Aurora's own folder of the user
    bool full_screen = false;
    bool headless = false;              // no window, no picture on a screen, no controllers; pictures are read with EndPictureAndRead
    unsigned width = 640, height = 480; // of the window, or of the headless picture
    const char* graphics = "auto";      // the first interface of the system's graphics driver to try: "d3d12", "d3d11", "vulkan", "metal", "opengles". If it fails, or with
                                        // "auto", all of them in Aurora's order
    enum Pipelines {                    // when something is drawn whose pipeline is not compiled yet
        kWait,                          // the picture waits for it
        kWaitForList,                   // the same as long as Aurora compiles its list of known ones at the start (docs/aurora.md); later the thing is left out until it is ready
    } pipelines = kWait;
    bool screen_copies = false;         // GXCopyDisp copies to a picture that is kept, and clears, as on the console. false: Aurora leaves it out, the clearing too, and
                                        // shows what is drawn. The game clears with Gx__Clear, so only commands recorded from the console's program need the copies
    unsigned msaa = 4;                  // samples for each pixel, for smooth edges: 1 or 4
    Look look;
    bool prompt = false;                // this thread and Aurora's get a processor before other programs, as far as the system gives that to a player's program
    bool verbose = false;               // Aurora's information about the graphics card and more
};
struct Picture {
    unsigned width = 0, height = 0;
    std::vector<uint8_t> rgba;          // rows from top to bottom
};
struct Shown {                          // times of the steady clock in nanoseconds
    long long due;                      // when the picture was to be shown
    long long ready;                    // when the graphics card had all its commands
    long long woke;                     // when the drawing thread had waited for `due`, if it had to
    long long shown;                    // when it had been handed to the screen, some time after `due`
};
struct Counters {                       // of the last picture that was finished
    uint32_t draws, merged_draws, pipelines_waiting, pipelines_made;
    uint32_t vertex_bytes, index_bytes, uniform_bytes, storage_bytes, texture_bytes;
    uint32_t unlisted;                  // pipelines since the start that the list did not have
    int pixel_shaders, unknown_shaders; // since the start: made for light by the pixel, and lit ones that could not be
};

bool Start(const Settings& settings);   // false: no usable graphics card; the reason is on stderr. The window is hidden until Show
void Show();                            // the window, with a black picture at once. The first one of the game takes a second or, on a busy computer, half a minute, and until
                                        // there is any the system decides what one sees: Windows may show white
void Stop();
const char* Backend();                  // "Vulkan", "Metal", "D3D12", ...
std::string Card();                     // the name of the graphics card and the version of its driver

bool BeginPicture();                    // false: Aurora takes no picture now (the window is hidden); send nothing and try again at the next retrace
bool PictureOpen();                     // false while advancing an input tape without drawing
void EndPicture();                      // hands the picture to the thread that draws
bool EndPictureAt(long long due);        // the same; it is shown at this time of the steady clock in nanoseconds, or as soon as it is ready. false: at once
void Blacken();                         // the present picture is shown black, whatever was drawn: the game has switched the video output off (VISetBlack)
std::vector<Shown> TakeShown();         // the pictures of EndPictureAt that were shown since the last call
bool EndPictureAndRead(Picture* out);   // the same, and waits until the graphics card has drawn it. false: it could not be read
void OnEndPicture(void (*function)());     // called where the game has drawn a picture to its end: the place for EndPicture and the next BeginPicture
void OnPictureDrawn(void (*function)());   // called earlier, where nothing more is drawn for a picture and only its retraces are left to wait for. Not for every picture
void BeforeShown(void (*function)());   // called on the drawing thread right before a picture of EndPictureAt is handed to the screen
void WaitUntilDrawn();                  // everything handed over so far has gone to the graphics card

void Commands(const void* bytes, size_t length);    // commands in the console's format, as GXCallDisplayList takes them, of any length
Counters LastPicture();
}
