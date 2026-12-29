// The input tape and the controller library by themselves.
//   tape_test FOLDER [TAPE...]      FOLDER is for the files it makes; each TAPE (T2REC2) must come out as it went in
#include "game/functions.h"
#include "sdk/pad.h"
#include "sdk/vi.h"
#include <stdio.h>
#include <string.h>
#include <unistd.h>

static int sBad;
static std::string sFolder;
#define EXPECT(condition) do { if (!(condition)) { printf("%s:%d: not so: %s\n", __FILE__, __LINE__, #condition); sBad++; } } while (0)

static std::string Path(const char* name) { return sFolder + "/" + name; }
static std::string Bytes(const std::string& path)
{
    std::string s;
    FILE* f = fopen(path.c_str(), "rb");
    if (!f) return s;
    char part[4096];
    while (size_t n = fread(part, 1, sizeof part, f)) s.append(part, n);
    fclose(f);
    return s;
}
static std::string Write(const char* name, const std::string& bytes)
{
    FILE* f = fopen(Path(name).c_str(), "wb");
    fwrite(bytes.data(), 1, bytes.size(), f);
    fclose(f);
    return Path(name);
}
static bool Fails(const std::string& path, const char* why)
{
    InputTape tape;
    tape.records.resize(3);
    std::string error = tape.Load(path.c_str());
    return error.find(why) != std::string::npos && tape.records.size() == 3;
}
static PadState Pressed(int k)
{
    PadState pad;
    memset(&pad, 0, sizeof pad);
    pad.button = 0x1234 + k;
    pad.stickX = -128 + k;
    pad.stickY = 127 - k;
    pad.cStickX = -1 - k;
    pad.cStickY = 1 + k;
    pad.triggerL = 200 + k;
    pad.triggerR = 3 + k;
    pad.analogA = 4 + k;
    pad.analogB = 255 - k;
    return pad;
}
static bool Same(const PadState* a, const PadState* b) { return !memcmp(a, b, InputTape::kPorts * sizeof(PadState)); }

static void TestFiles()
{
    PadState pads[InputTape::kPorts], idle[InputTape::kPorts], got[InputTape::kPorts];
    Pads__SetIdle(idle);
    EXPECT(idle[0].error == 0 && idle[1].error == -1 && idle[3].error == -1 && idle[0].button == 0);

    InputTape one;
    Pads__SetIdle(pads);
    pads[0] = Pressed(0);
    one.Add(5, idle);
    one.Add(5, pads);           // the last one counts
    one.Add(7, pads);
    EXPECT(one.records.size() == 2);
    EXPECT(one.Save(Path("one.t2rec").c_str()).empty());
    // the bytes as the reference writes them
    const char record[] = "\x12\x34\x80\x7F\xFF\x01\xC8\x03\x04\xFF\x00\x00";
    std::string expected = std::string("T2REC2\n\2\0\0\0", 11) + std::string("\5\0\0\0", 4) + std::string(record, 12) + std::string(2, 0)
        + std::string("\7\0\0\0", 4) + std::string(record, 12) + std::string(2, 0);
    EXPECT(Bytes(Path("one.t2rec")) == expected);
    InputTape back;
    EXPECT(back.Load(Path("one.t2rec").c_str()).empty());
    back.Read(5, got); EXPECT(Same(got, pads));
    back.Read(6, got); EXPECT(Same(got, idle));
    back.Read(7, got); EXPECT(Same(got, pads));
    back.Read(8, got); EXPECT(Same(got, idle));
    back.Read(0, got); EXPECT(Same(got, idle));

    InputTape four;
    for (int k = 0; k < 4; k++) pads[k] = Pressed(k);
    four.Add(1, idle);
    four.Add(0x12345, pads);
    EXPECT(four.Save(Path("four.t2rec").c_str()).empty());
    EXPECT(Bytes(Path("four.t2rec")).substr(0, 7) == "T2REC3\n" && Bytes(Path("four.t2rec")).size() == 11 + 2 * 52);
    EXPECT(back.Load(Path("four.t2rec").c_str()).empty());
    back.Read(1, got); EXPECT(Same(got, idle));
    back.Read(0x12345, got); EXPECT(Same(got, pads));

    EXPECT(back.Load(Write("old.t2rec", std::string("T2REC1\n\2\0\0\0", 11) + std::string(12, 0) + std::string(record, 12)).c_str()).empty());
    Pads__SetIdle(pads);
    pads[0] = Pressed(0);
    back.Read(0, got); EXPECT(Same(got, idle));
    back.Read(1, got); EXPECT(Same(got, pads));

    // with a mouse
    InputTape mouse;
    const PadLook looks[InputTape::kPorts] = { { 0x1234, -2 }, { 0, 0 }, { 0, 0 }, { -32768, 32767 } };
    PadLook looked[InputTape::kPorts];
    mouse.Add(3, pads, looks);
    mouse.Add(4, pads);
    EXPECT(mouse.Save(Path("mouse.t2rec").c_str()).empty());
    const std::string bytes = Bytes(Path("mouse.t2rec"));
    EXPECT(bytes.substr(0, 7) == "T2REC4\n" && bytes.size() == 11 + 2 * 68 && bytes.substr(11 + 52, 16) == std::string("\x34\x12\xFE\xFF\0\0\0\0\0\0\0\0\0\x80\xFF\x7F", 16));
    EXPECT(back.Load(Path("mouse.t2rec").c_str()).empty());
    back.Read(3, got, looked); EXPECT(Same(got, pads) && !memcmp(looked, looks, sizeof looks));
    back.Read(4, got, looked); EXPECT(Same(got, pads) && looked[0].right == 0 && looked[3].up == 0);
    // and with its pointer in a menu
    InputTape menu;
    const PadPoint point = { -300, 0x1234, PadPoint::kMoved | PadPoint::kClicked, 1, 1 };
    PadPoint pointed;
    menu.Add(3, pads, looks, &point);
    menu.Add(4, pads);
    EXPECT(menu.Save(Path("menu.t2rec").c_str()).empty());
    const std::string more = Bytes(Path("menu.t2rec"));
    EXPECT(more.substr(0, 7) == "T2REC5\n" && more.size() == 11 + 2 * 76 && more.substr(11, 68) == bytes.substr(11, 68) && more.substr(11 + 68, 8) == std::string("\xD4\xFE\x34\x12\3\1\1\0", 8));
    InputTape read;
    EXPECT(read.Load(Path("menu.t2rec").c_str()).empty());
    read.Read(3, got, looked, &pointed); EXPECT(Same(got, pads) && !memcmp(looked, looks, sizeof looks) && pointed.x == point.x && pointed.y == point.y && pointed.did == point.did && pointed.port == 1 && pointed.isBeside == 1);
    read.Read(4, got, looked, &pointed); EXPECT(!pointed.did);
    back.Read(3, got, looked, &pointed); EXPECT(!pointed.did);
    // and from a run that had the pause menu of the player's program open
    EXPECT(!read.hasHostPauseOrder);
    one.hasHostPauseOrder = true;
    EXPECT(one.Save(Path("pause.t2rec").c_str()).empty());
    EXPECT(Bytes(Path("pause.t2rec")).substr(0, 7) == "T2REC6\n" && Bytes(Path("pause.t2rec")).size() == 11 + 2 * 76);
    EXPECT(read.Load(Path("pause.t2rec").c_str()).empty() && read.hasHostPauseOrder && read.records.size() == 2);
    EXPECT(!read.hasHostMainMenu && read.Load(Path("menu.t2rec").c_str()).empty() && !read.hasHostPauseOrder);
    // and the main menu
    one.hasHostMainMenu = true;
    EXPECT(one.Save(Path("main.t2rec").c_str()).empty() && Bytes(Path("main.t2rec")).substr(0, 7) == "T2REC7\n");
    EXPECT(read.Load(Path("main.t2rec").c_str()).empty() && read.hasHostPauseOrder && read.hasHostMainMenu && read.records.size() == 2);
    EXPECT(read.Load(Path("menu.t2rec").c_str()).empty() && !read.hasHostPauseOrder && !read.hasHostMainMenu);
    // which was a list
    one.hasListMenu = true;
    EXPECT(one.Save(Path("list.t2rec").c_str()).empty() && Bytes(Path("list.t2rec")).substr(0, 7) == "T2REC8\n");
    EXPECT(read.Load(Path("list.t2rec").c_str()).empty() && read.hasHostPauseOrder && read.hasHostMainMenu && read.hasListMenu && read.records.size() == 2);
    EXPECT(read.Load(Path("main.t2rec").c_str()).empty() && read.hasHostMainMenu && !read.hasListMenu);
    looked[0].up = 5;
    back.Read(9, got, looked); EXPECT(looked[0].up == 0);

    EXPECT(InputTape().Save(Path("empty.t2rec").c_str()).empty() && back.Load(Path("empty.t2rec").c_str()).empty() && back.records.empty());
    EXPECT(Fails(Path("nothing"), "cannot be read"));
    EXPECT(Fails(Write("bad", "T2REC2"), "too short"));
    EXPECT(Fails(Write("bad", "T2REC9\n" + expected.substr(7)), "does not begin"));
    EXPECT(Fails(Write("bad", expected.substr(0, expected.size() - 1)), "should have 2 records"));
    EXPECT(Fails(Write("bad", expected + "x"), "should have 2 records"));
    EXPECT(Fails(Write("bad", std::string("T2REC2\n\xFF\xFF\xFF\xFF", 11) + expected.substr(11)), "should have 4294967295 records"));
    std::string b = expected; b[11 + 18] = 5;
    EXPECT(Fails(Write("bad", b), "goes back from retrace 5 to 5"));
    b = expected; b[11 + 16] = 2;
    EXPECT(Fails(Write("bad", b), "loads or saves a state"));
    EXPECT(!InputTape().Save(Path("no/such/folder").c_str()).empty());
}

static unsigned sMotors;
static std::string sOrder;
static void TestLibraries()
{
    PadState pads[InputTape::kPorts], got[InputTape::kPorts], idle[InputTape::kPorts];
    Pads__SetIdle(idle);
    // the order within a retrace, and the picture
    static const VideoOutput* shown = &Vi__Shown();
    static int buffer;
    Retrace__On(kRetraceShown, [] { sOrder += shown->frameBuffer == &buffer ? "S" : "s"; });
    Retrace__On(kRetraceWake, [] { sOrder += "W"; });
    Retrace__On(kRetraceDisc, [] { sOrder += "D"; });
    Retrace__On(kRetraceSound, [] { sOrder += "A"; });
    Retrace__On(kRetraceTest, [] { sOrder += gRetraces == 1 ? "1" : "T"; });
    EXPECT(shown->black);
    VISetPreRetraceCallback(+[] { sOrder += "G"; if (gRetraces == 2) { VISetNextFrameBuffer(&buffer); VIFlush(); } });
    VISetBlack(0);
    VIWaitForRetrace();
    EXPECT(sOrder == "1ADWGs" && shown->black);         // not flushed yet
    sOrder.clear();
    VIWaitForRetrace();
    EXPECT(sOrder == "TADWGS" && !shown->black);        // what the game's callback flushes counts at once
    VISetPreRetraceCallback(0);

    PADRead(got); EXPECT(Same(got, idle));
    gPadSource = [](PadState* to) { Pads__SetIdle(to); to[1] = Pressed((int)gRetraces); };
    InputTape recorded;
    Pad__Record(&recorded);
    PADRead(got); EXPECT(got[1].button == 0x1236 && got[2].error == -1);
    VIWaitForRetrace();
    PADRead(pads);
    Pad__Record(0);
    VIWaitForRetrace();
    PADRead(got);
    EXPECT(recorded.records.size() == 2 && recorded.records[0].retrace == 2 && recorded.records[1].retrace == 3 && Same(recorded.records[1].pads, pads));
    gRetraces = 3;
    gPadSource = [](PadState* to) { memset(to, 0x55, InputTape::kPorts * sizeof(PadState)); };
    Pad__Play(&recorded);
    PADRead(got); EXPECT(Same(got, pads));              // the tape goes before the source
    gRetraces = 4;
    PADRead(got); EXPECT(Same(got, idle));              // behind its end
    Pad__Play(0);

    // What a mouse did in several readings comes together, once.
    gPadSource = [](PadState* to) { Pads__SetIdle(to); };
    gLookSource = [](PadLook* to) { memset(to, 0, InputTape::kPorts * sizeof(PadLook)); to[0] = { 20000, -3 }; };
    PADRead(got); Pad__TakeLooks();
    PADRead(got); PADRead(got); PADRead(got); Pad__TakeLooks(); EXPECT(gPadLooks[0][0] == 60000 && gPadLooks[0][1] == -9 && gPadLooks[1][0] == 0);
    Pad__TakeLooks(); EXPECT(gPadLooks[0][0] == 0 && gPadLooks[0][1] == 0);
    for (int i = 0; i < 20; i++) PADRead(got);          // nobody has taken them for a long time, as while a level loads
    Pad__TakeLooks(); EXPECT(gPadLooks[0][0] == 0 && gPadLooks[0][1] == 0);
    gLookSource = 0;

    // Of a click and what the pointer did behind it the place of the click counts, once.
    static PadPoint now;
    gPointSource = [](PadPoint* to) { *to = now; now = PadPoint(); };
    const auto point = [&](S16 x, U8 did) { now = { x, 7, did, 0 }; PADRead(got); };
    point(1, PadPoint::kMoved); point(2, PadPoint::kMoved); Pad__TakeLooks(); EXPECT(gPadPoint.x == 2 && gPadPoint.y == 7 && gPadPoint.did == PadPoint::kMoved);
    point(3, PadPoint::kMoved | PadPoint::kClicked | PadPoint::kHeld); point(4, PadPoint::kMoved | PadPoint::kHeld); PADRead(got); Pad__TakeLooks();
    EXPECT(gPadPoint.x == 3 && gPadPoint.did == (PadPoint::kMoved | PadPoint::kClicked));
    Pad__TakeLooks(); EXPECT(!gPadPoint.did);
    point(5, PadPoint::kClicked); for (int i = 0; i < 20; i++) PADRead(got);
    Pad__TakeLooks(); EXPECT(!gPadPoint.did);
    gPointSource = 0;

    gPadMotors = [](unsigned ports) { sMotors = ports; };
    U32 commands[4] = { 1, 0, 2, 1 };
    PADControlAllMotors(commands);
    EXPECT(sMotors == 9);
}

int main(int argc, char** argv)
{
    if (argc < 2) { fprintf(stderr, "usage: tape_test FOLDER [TAPE...]\n"); return 2; }
    sFolder = argv[1];
    TestFiles();
    TestLibraries();
    for (int i = 2; i < argc; i++) {
        InputTape tape;
        std::string error = tape.Load(argv[i]);
        if (error.empty()) error = tape.Save(Path("copy.t2rec").c_str());
        if (error.empty() && Bytes(argv[i]) != Bytes(Path("copy.t2rec"))) error = std::string(argv[i]) + " comes out changed.";
        if (!error.empty()) { printf("%s\n", error.c_str()); sBad++; }
    }
    printf("%d tapes, %d faults\n", argc - 2, sBad);
    fflush(stdout);
    _exit(sBad ? 1 : 0);
}
