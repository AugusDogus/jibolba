// Fixed inputs for functions of the game, whose results are compared with those of the translated functions, and the log of the scripts.
#include "game/functions.h"
#include "game/animation.h"
#include "game/avatar.h"
#include "game/files.h"
#include "game/level.h"
#include "game/model.h"
#include "game/script.h"
#include "game/world.h"
#include "probes.h"
#include "sdk/vi.h"
#include <stdio.h>
extern ts_Actor gLoadingTak;
extern "C" float Leaf__FindGround(float x, float z, float y, float above, Vec3f* normal, U16* color);
void Probes__Functions(const char* path)
{
    FILE* o = fopen(path, "w");
    U32 seed = 1;
    auto rnd = [&] { seed = seed * 1103515245u + 12345u; return (float)((seed >> 16) & 0x7FFF) / 32767.0f; };
    for (int i = 0; i < 2000; i++) {
        float x = -51.0f + (rnd() - 0.5f) * 160.0f, z = 38.0f + (rnd() - 0.5f) * 160.0f;
        Vec3f n;
        U16 color = 0;
        float y = Leaf__FindGround(x, z, 30.0f, 40.0f, &n, &color);
        fprintf(o, "G %d %.4f %.4f | %.6g %.6g %.6g %.6g %u\n", i, x, z, y, n.x, n.y, n.z, color);
    }
    DatabaseFile* file = dblFind("players\\dave\\dave.dbl");
    LoadingScreen__CreateTak(0, file);
    ts_Actor* tak = &gLoadingTak;
    Skeleton* skeleton = tak->skeleton;
    fprintf(o, "S %u bones %u animations\n", skeleton->boneCount, tak->animations->count);
    for (int a = 0; a < tak->animations->count; a += 7) {
        Bone__ResetHierarchyAndUpdate(skeleton->bones);
        AnimScript__StartAnimation(tak, a, 0, 0x40, 0xFFFFFFFF);
        for (int s = 0; s < 20; s++) {
            AnimMixer__Update(tak->mixer, 7, 1);
            Skeleton__UpdateTransforms(skeleton);
            if (s % 5 != 4) continue;
            for (int b = 0; b < skeleton->boneCount; b++) {
                fprintf(o, "B %d %d %u |", a, s, b);
                for (int k = 0; k < 16; k++) fprintf(o, " %.6g", (&skeleton->bones[b].world.m[0][0])[k]);
                fprintf(o, "\n");
            }
        }
    }
    fclose(o);
}

// The native functions that the scripts call, one line for each call: name, thread, and the top of the stack.
#include <map>
#include <string>
#include <string.h>
extern void (*gScriptTrace)(ts_Actor* ts, int thread, int import);
static FILE* sTrace;
static std::map<U32, std::string> sNames;
static void Trace(ts_Actor* ts, int thread, int import)
{
    ts_Thread* t = ts->threads[thread];
    fprintf(sTrace, "%lld %s %s %d", gRetraces, sNames[t->script->imports[import].nameHash].c_str(), ts->actorInfo.name, thread);
    for (int k = 0; k < 4 && t->sp - k >= 0; k++) {
        U32 cell = *(U32*)&t->stack[t->sp - k];
        int type = t->stackTypes[t->sp - k];
        if (type == TS_STRING || type == TS_TEMP_STRING || type == TS_HEAP_STRING) fprintf(sTrace, " \"%.40s\"", cell ? (char*)ScriptCell__Pointer(cell) : "");
        else if (type == TS_FLOAT) fprintf(sTrace, " f%.4g", t->stack[t->sp - k]);
        else if (cell >= 0x7E000000u && cell < 0xFF000000u) fprintf(sTrace, " pointer");
        else fprintf(sTrace, " %d", (int)cell);
    }
    fprintf(sTrace, "\n");
}
void Probes__LogScripts(const char* names, const char* out)
{
    FILE* f = fopen(names, "r");
    char line[256], name[200];
    unsigned address;
    while (fgets(line, sizeof line, f)) if (sscanf(line, "%x\t%199s", &address, name) == 2) sNames[Hash__Buffer32(name, strlen(name), 0)] = name;
    fclose(f);
    sTrace = fopen(out, "w");
    gScriptTrace = Trace;
}
