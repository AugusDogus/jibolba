// Files of the input tape.
#include "input_tape.h"
#include <algorithm>
#include <stdio.h>
#include <string.h>

namespace {
enum { kNoController = -1 };
enum { kNameSize = 7, kHeadSize = kNameSize + 4, kPadSize = 12, kSize1 = kPadSize, kSize2 = 4 + kPadSize + 2, kSize3 = 4 + InputTape::kPorts * kPadSize, kLookSize = 4, kSize4 = kSize3 + InputTape::kPorts * kLookSize, kPointSize = 8, kSize5 = kSize4 + kPointSize };
const char kName1[] = "T2REC1\n", kName2[] = "T2REC2\n", kName3[] = "T2REC3\n", kName4[] = "T2REC4\n", kName5[] = "T2REC5\n", kName6[] = "T2REC6\n", kName7[] = "T2REC7\n", kName8[] = "T2REC8\n";

U32 Little(const U8* p) { return p[0] | p[1] << 8 | p[2] << 16 | (U32)p[3] << 24; }
void PutLittle(std::vector<U8>& to, U32 v) { for (int i = 0; i < 4; i++) to.push_back((U8)(v >> 8 * i)); }

PadState GetPad(const U8* p)
{
    PadState pad;
    pad.button = p[0] << 8 | p[1];
    pad.stickX = (S8)p[2];
    pad.stickY = (S8)p[3];
    pad.cStickX = (S8)p[4];
    pad.cStickY = (S8)p[5];
    pad.triggerL = p[6];
    pad.triggerR = p[7];
    pad.analogA = p[8];
    pad.analogB = p[9];
    pad.error = (S8)p[10];
    pad.unk_B = 0;
    return pad;
}

void PutPad(std::vector<U8>& to, const PadState& pad)
{
    const U8 bytes[kPadSize] = { (U8)(pad.button >> 8), (U8)pad.button, (U8)pad.stickX, (U8)pad.stickY, (U8)pad.cStickX, (U8)pad.cStickY,
        pad.triggerL, pad.triggerR, pad.analogA, pad.analogB, (U8)pad.error, 0 };
    to.insert(to.end(), bytes, bytes + kPadSize);
}

PadLook GetLook(const U8* p) { return { (S16)(p[0] | p[1] << 8), (S16)(p[2] | p[3] << 8) }; }
void PutLook(std::vector<U8>& to, const PadLook& look)
{
    for (S16 v : { look.right, look.up }) { to.push_back((U8)v); to.push_back((U8)(v >> 8)); }
}

PadPoint GetPoint(const U8* p)
{
    const PadLook at = GetLook(p);
    return { at.right, at.up, p[4], (U8)(p[5] % InputTape::kPorts), p[6] };
}
void PutPoint(std::vector<U8>& to, const PadPoint& point)
{
    PutLook(to, { point.x, point.y });
    to.insert(to.end(), { point.did, point.port, point.isBeside, 0 });
}

bool ReadFile(const char* path, std::vector<U8>& to)
{
    FILE* f = fopen(path, "rb");
    if (!f) return false;
    U8 part[4096];
    while (size_t n = fread(part, 1, sizeof part, f)) to.insert(to.end(), part, part + n);
    bool good = !ferror(f);
    fclose(f);
    return good;
}
}

void Pads__SetIdle(PadState* pads)
{
    memset(pads, 0, InputTape::kPorts * sizeof(PadState));
    for (int i = 1; i < InputTape::kPorts; i++) pads[i].error = kNoController;
}

std::string InputTape::Load(const char* path)
{
    const std::string name = "The input tape " + std::string(path);
    std::vector<U8> file;
    if (!ReadFile(path, file)) return name + " cannot be read.";
    if (file.size() < kHeadSize) return name + " is too short to be one.";
    const bool is1 = !memcmp(file.data(), kName1, kNameSize), is2 = !memcmp(file.data(), kName2, kNameSize), is8 = !memcmp(file.data(), kName8, kNameSize), is7 = is8 || !memcmp(file.data(), kName7, kNameSize), is6 = is7 || !memcmp(file.data(), kName6, kNameSize), is5 = is6 || !memcmp(file.data(), kName5, kNameSize), is4 = is5 || !memcmp(file.data(), kName4, kNameSize), is3 = is4 || !memcmp(file.data(), kName3, kNameSize);
    if (!is1 && !is2 && !is3) return name + " does not begin with T2REC1, T2REC2, T2REC3, T2REC4, T2REC5, T2REC6, T2REC7 or T2REC8, so it is something else or from a newer version.";
    const size_t count = Little(&file[kNameSize]), size = is1 ? kSize1 : is2 ? kSize2 : is5 ? kSize5 : is4 ? kSize4 : kSize3;
    if ((unsigned long long)count * size != file.size() - kHeadSize)
        return name + " should have " + std::to_string(count) + " records, but its length is that of " + std::to_string((file.size() - kHeadSize) / size) + ". It is damaged or was not written to its end.";

    std::vector<Record> all(count);
    for (size_t i = 0; i < count; i++) {
        const U8* p = file.data() + kHeadSize + i * size;
        Record& r = all[i];
        Pads__SetIdle(r.pads);
        memset(r.looks, 0, sizeof r.looks);
        r.point = PadPoint();
        if (is1) {
            r.retrace = (U32)i;
            r.pads[0] = GetPad(p);
            continue;
        }
        r.retrace = Little(p);
        if (is2 && (p[16] || p[17])) return name + " loads or saves a state at retrace " + std::to_string(r.retrace) + ". Only the translated app has such states.";
        if (i && r.retrace <= all[i - 1].retrace) return name + " goes back from retrace " + std::to_string(all[i - 1].retrace) + " to " + std::to_string(r.retrace) + ". It is damaged.";
        for (int port = 0; port < (is3 ? kPorts : 1); port++) r.pads[port] = GetPad(p + 4 + port * kPadSize);
        if (is4) for (int port = 0; port < kPorts; port++) r.looks[port] = GetLook(p + kSize3 + port * kLookSize);
        if (is5) r.point = GetPoint(p + kSize4);
    }
    records.swap(all);
    hasHostPauseOrder = is6;
    hasHostMainMenu = is7;
    hasListMenu = is8;
    return "";
}

std::string InputTape::Save(const char* path) const
{
    bool others = false, looks = false, points = hasHostPauseOrder || hasHostMainMenu;
    for (const Record& r : records) {
        points |= r.point.did != 0;
        for (int port = 0; port < kPorts; port++) {
            others |= port && r.pads[port].error != kNoController;
            looks |= r.looks[port].right || r.looks[port].up;
        }
    }
    looks |= points;
    others |= looks;
    std::vector<U8> file;
    const char* name = hasHostMainMenu ? (hasListMenu ? kName8 : kName7) : hasHostPauseOrder ? kName6 : points ? kName5 : looks ? kName4 : others ? kName3 : kName2;
    file.insert(file.end(), name, name + kNameSize);
    PutLittle(file, (U32)records.size());
    for (const Record& r : records) {
        PutLittle(file, r.retrace);
        for (int port = 0; port < (others ? kPorts : 1); port++) PutPad(file, r.pads[port]);
        if (!others) file.insert(file.end(), 2, 0);
        if (looks) for (const PadLook& look : r.looks) PutLook(file, look);
        if (points) PutPoint(file, r.point);
    }
    FILE* f = fopen(path, "wb");
    bool good = f && fwrite(file.data(), 1, file.size(), f) == file.size();
    if (f && fclose(f)) good = false;
    return good ? "" : "The input tape " + std::string(path) + " cannot be written. Look at the folder and the free space.";
}

void InputTape::Read(U32 retrace, PadState* pads, PadLook* looks, PadPoint* point) const
{
    auto at = std::lower_bound(records.begin(), records.end(), retrace, [](const Record& r, U32 n) { return r.retrace < n; });
    const bool isThere = at != records.end() && at->retrace == retrace;
    if (isThere) memcpy(pads, at->pads, sizeof at->pads);
    else Pads__SetIdle(pads);
    if (looks) for (int port = 0; port < kPorts; port++) looks[port] = isThere ? at->looks[port] : PadLook();
    if (point) *point = isThere ? at->point : PadPoint();
}

void InputTape::Add(U32 retrace, const PadState* pads, const PadLook* looks, const PadPoint* point)
{
    if (records.empty() || records.back().retrace != retrace) {
        records.emplace_back();
        records.back().retrace = retrace;
    }
    memcpy(records.back().pads, pads, sizeof records.back().pads);
    for (int port = 0; port < kPorts; port++) records.back().looks[port] = looks ? looks[port] : PadLook();
    records.back().point = point ? *point : PadPoint();
}
