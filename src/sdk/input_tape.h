#pragma once
// A recording of the controllers, one record for each retrace in which the game read them. Two runs with the same tape are the same run.
//
// File: 7 bytes of text, the number of records in 4 bytes, the records. Numbers are little-endian. A controller is the 12 bytes of the console's
// PADStatus: buttons (high byte first), stick x and y, C stick x and y, triggers L and R, analog A and B, error, 0.
//   "T2REC2\n"   18 bytes: retrace (4), controller 1 (12), event (1) and slot (1), which belong to save states of the translated app and must be 0
//   "T2REC3\n"   52 bytes: retrace (4), controllers 1 to 4 (48)
//   "T2REC4\n"   68 bytes: as T2REC3, and behind that how far each of the four has turned the view by mouse (16): right (2) and up (2), 65536 for a full turn
//   "T2REC5\n"   76 bytes: as T2REC4, and behind that what the pointer did in a menu (8), a PadPoint: x (2) and y (2), what it did, the player, whether it was beside
//                the picture (tapes from before that have 0), 0
//   "T2REC6\n"   as T2REC5, from a run in which the pause menu was open with the order of the player's program (port/host_words.h). All others mean the console's
//   "T2REC7\n"   as T2REC6, and the main menu was open with six entries (port/main_menu_ring.h). All others mean the one with the entries of the console
//   "T2REC8\n"   as T2REC7, and at the beginning the player wanted it as a list (port/main_menu_wheel.h)
//   "T2REC1\n"   12 bytes: controller 1; the first record is retrace 0. Only read
// A tape is written as T2REC2, which the reference plays as well, unless more than the first controller was there, somebody used a mouse, or it has to be one from T2REC6 on.
#include "game/engine.h"
#include "port/menu_pointer.h"
#include "port/mouse_look.h"
#include <string>
#include <vector>

struct InputTape {
    enum { kPorts = CInputMgr::kNumDevices };
    struct Record { U32 retrace; PadState pads[kPorts]; PadLook looks[kPorts]; PadPoint point; };
    std::vector<Record> records;        // the retraces only go up
    bool hasHostPauseOrder = false;     // from T2REC6 on
    bool hasHostMainMenu = false;       // from T2REC7 on
    bool hasListMenu = false;           // T2REC8, with hasHostMainMenu

    // Both give an empty text if all is well, otherwise what is wrong. After a failure Load leaves the tape as it was.
    std::string Load(const char* path);
    std::string Save(const char* path) const;

    // The state of the controllers in this retrace, and what the mice did, unless `looks` or `point` is 0. Without a record: one controller, nothing pressed.
    void Read(U32 retrace, PadState* pads, PadLook* looks = 0, PadPoint* point = 0) const;
    // Of two calls for one retrace the last one counts. The retrace must not be an earlier one than the last.
    void Add(U32 retrace, const PadState* pads, const PadLook* looks = 0, const PadPoint* point = 0);
};

// One controller in the first port with nothing pressed, none in the others.
void Pads__SetIdle(PadState* pads);
