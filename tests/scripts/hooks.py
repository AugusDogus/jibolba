#!/usr/bin/env python3
"""hooks.py TAK2 PORT OUT: copies the few source files in which the script log listens, with one call added at each place, into OUT.
The build of the test puts OUT in front of the include path; the source itself and the game stay without these calls.
It prints the files that it read, for CMake. If a place is not found it ends with 1, and the test cannot be built: change the table below with the source."""
import os
import re
import sys

BEGIN, AROUND, FILE_END, INSTEAD = range(4)     # behind the opening brace of the function; around the line; at the end of the file; in place of the line
DECLARE = '#include "tests/scripts/script_hooks.h"\n'
NO_MOVIE = "*failed = 1; return 0;"      # the reference shows none either
SCRIPT, WORLD = "game/script/", "game/world/"
THREADS = "sdk/os_thread.cpp"           # of the port
# In the reference a thread that waits for the retrace while no other one is ready goes on first, before threads of higher priority
# (VIWaitForRetrace in its os_hle.cpp). The port follows rule 1 of reference/README.md, as the console does. Without this the clock differs by 1 ms
# from retrace 594 on. When the reference is put right, this entry can go.
LAST_WAITER_FIRST = """gWaitForRetrace = [] {
        Thread* self = sCurrent;
        self->state = State::kWaiting;
        self->waitsFor = Wait::kRetrace;
        self->waitsOn = 0;
        if (Pick() || InInterrupt()) return WaitFor(Wait::kRetrace, 0);
        Time__WaitForRetrace();
        RunRetrace();
        self->state = State::kRunning;
    };"""

# file, kind, the line (a regular expression), what is added
HOOKS = [
    (SCRIPT + "script_variables.cpp", BEGIN, r"void ts_PushInt\(ts_Actor\* ts, int thread, int value\)", "ScriptLog__PushInt(ts, thread, value);"),
    (SCRIPT + "script_variables.cpp", BEGIN, r"void ts_PushFloat\(ts_Actor\* ts, int thread, float value\)", "ScriptLog__PushFloat(ts, thread, value);"),
    (SCRIPT + "script_variables.cpp", BEGIN, r"ScriptValue ts_PopInt\(ts_Actor\* ts, int thread\)", "ScriptLog__Pop(ts, thread);"),
    (SCRIPT + "script_variables.cpp", BEGIN, r"float ts_PopFloat\(ts_Actor\* ts, int thread\)", "ScriptLog__Pop(ts, thread);"),
    (SCRIPT + "script_variables.cpp", BEGIN, r"char\* ts_PopString\(ts_Actor\* ts, int thread, int\* owned\)", "ScriptLog__Pop(ts, thread);"),
    (SCRIPT + "script_variables.cpp", BEGIN, r"int ts_RegisterNative\(void\* fn, const char\* name, int arg\)", "ScriptLog__Register(name);"),
    (SCRIPT + "stack_opcodes.cpp", AROUND, r"if \(native\) native\(ts, thread, .*\);", ("ScriptLog__Begin(ts, thread, index, native != 0);", "ScriptLog__End();")),
    ("game/engine/game_startup.cpp", BEGIN, r"void CGameMgr::SetMode\(int mode\)", 'ScriptLog__EventNumber("mode", mode);'),
    (WORLD + "world_update.cpp", BEGIN, r"void CWorld__ChangeLevel\(CWorld\* self, int level, int \w+\)", 'ScriptLog__EventNumber("change_level", level);'),
    (WORLD + "world_update.cpp", BEGIN, r"int CWorld::Update\(\)", "ScriptLog__Update();"),
    ("game/files/memory_card.cpp", BEGIN, r'extern "C" int MemoryCard__TranslateCardResult\(MemoryCard\* card, int error\)', 'ScriptLog__EventNumber("card", error);'),
    ("game/graphics/fmv_queue.cpp", BEGIN, r'extern "C" int FmvQueue__AddMovie\(FmvQueue\* self, const char\* name, int skippable\)', 'ScriptLog__Event("movie", name);'),
    ("game/graphics/fmv_queue.cpp", BEGIN, r'extern "C" int FmvQueue__PlayNext\(FmvQueue\* self, S32\* failed\)', NO_MOVIE),
    ("game/graphics/fmv_queue.cpp", BEGIN, r'extern "C" int FmvQueue__PlayNextIdle\(FmvQueue\* self, S32\* failed\)', NO_MOVIE),
    ("game/level/loading_screen.cpp", BEGIN, r'extern "C" void\* LoadingScreen__LoadLevelArchive\(LoadingScreen\*, const char\* name\)', "ScriptLog__Open(name);"),
    ("game/level/loading_screen.cpp", BEGIN, r'extern "C" void LoadingScreen__End\(LoadingScreen\* self\)', "ScriptLog__Loaded();"),
    ("game/engine/packed_variables.cpp", BEGIN, r'extern "C" void VariableContext__LoadWorldDbv\(const char\* world\)', "ScriptLog__Archive();"),
    ("game/creatures/enemy_hits.cpp", BEGIN, r"void CEnemy__SetState\(CEnemy\* self, int state\)", "if (self->state == state) ScriptLog__OldMemory(self, self->statePhase);"),
    ("game/effects/particle.cpp", FILE_END, "", "S32* ScriptLog__ParticleSeed() { return &particleRandom.seed; }"),
    ("game/effects/swoosh.cpp", FILE_END, "", "S32* ScriptLog__SwooshSeed() { return &swooshRandom.seed; }"),
    (THREADS, INSTEAD, r"gWaitForRetrace = \[\] \{ WaitFor\(Wait::kRetrace, 0\); \};", LAST_WAITER_FIRST),
]


def add(path, text, kind, pattern, code):
    if kind == FILE_END:
        return text + "\n" + code + "\n"
    if kind == INSTEAD:
        put = lambda m: code
    elif kind == BEGIN:
        pattern = "^(" + pattern + r"\s*\{)"
        put = lambda m: m[1] + " " + code
    else:
        pattern = "^([ \t]*)(" + pattern + ")"
        put = lambda m: "%s{ %s %s %s }" % (m[1], code[0], m[2], code[1])
    text, count = re.subn(pattern, put, text, flags=re.M)
    if count != 1:
        sys.exit("hooks.py: %s has %d places like %s, there should be one. The script log needs it: bring the table in %s up to date." % (path, count, pattern, sys.argv[0]))
    return text


def main():
    tak2, port, out = sys.argv[1:]
    for name in dict.fromkeys(h[0] for h in HOOKS):
        path = os.path.join(port if name == THREADS else tak2, "src", name)
        text = open(path, encoding="utf-8").read()
        for _, kind, pattern, code in (h for h in HOOKS if h[0] == name):
            text = add(path, text, kind, pattern, code)
        text = (DECLARE if name != THREADS else "") + '#line 1 "%s"\n' % path + text
        to = os.path.join(out, name)
        os.makedirs(os.path.dirname(to), exist_ok=True)
        if not os.path.exists(to) or open(to, encoding="utf-8").read() != text:
            open(to, "w", encoding="utf-8").write(text)
        print(path)


main()
