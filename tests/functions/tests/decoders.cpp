// Decoders: packed blocks (zlib), animation curves (src/game/files, src/game/models).
#include "case.h"
#include "zlib/zlib.h"

namespace {
// Text with repetitions, noise, or both.
void FillBytes(Case& t, char* p, int size)
{
    int kind = t.Int(0, 3);
    for (int i = 0; i < size; i++)
        p[i] = kind == 0 ? (char)t.Bits() : kind == 1 ? "staff of dreams "[i % 16] : kind == 2 && i > 40 && !t.Chance(9) ? p[i - 1 - t.Bits() % 40] : (char)('a' + t.Bits() % 6);
}
}

TEST(PackedBlocks)
{
    int size = t.Int(1, t.Chance(4) ? 6000 : 400), room = size + size / 100 + 40;
    char* source = t.New<char>(size);
    FillBytes(t, source, size);
    CompressedBlock* block = (CompressedBlock*)t.New<char>(sizeof(CompressedBlock) + room);     // as bytes: its head has the console's order on the host too
    CALL(Compress__PackBlock, (void*)source, size, (char*)block, room);
    CALL(Compress__GetUnpackedSize, block);
    // Now and then a byte is wrong.
    if (t.Chance(6)) ((char*)block)[0x14 + t.Bits() % CARD_WORD(block->packedSize)] ^= 1 << t.Int(0, 7);
    CALL(Compress__UnpackBlock, block, (void*)t.New<char>(size));
}
TEST(PackedBytes)
{
    int size = t.Int(1, 300);
    char *source = t.New<char>(size), *packed = t.New<char>(400);
    FillBytes(t, source, size);
    unsigned packedSize = CALL(Compress__DeflateBuffer, source, packed, size, t.Chance(8) ? size / 2 : 400);
    if (!packedSize) return;
    if (t.Chance(4)) packed[t.Bits() % packedSize] ^= 1 << t.Int(0, 7);
    if (t.Chance(8)) packedSize = t.Int(0, packedSize);
    CALL(Compress__InflateBuffer, packed, t.New<char>(size), packedSize, t.Chance(8) ? size / 2 : size);
    CALL(adler32, (uLong)t.Int(0, 70000), (const Bytef*)source, (uInt)size);
}
TEST(AnimationCurves)
{
    Animation* animation = t.New<Animation>();
    animation->trackCount = 3;
    animation->tracks = t.New<AnimationTrack>(3);
    static const char* const kNames[] = { "Root", "Head", "l_hand_with_a_long_name", "HEAD", "none" };
    for (int i = 0; i < 3; i++) {
        AnimationTrack& track = animation->tracks[i];
        track.mask = t.Bits() & 0x3FF;
        track.bone = i;
        track.joint = t.New<AnimJoint>();
        strncpy(track.joint->name, kNames[i], sizeof track.joint->name - 1);
        track.curves = t.New<AnimCurve>(10);
        for (int k = 0; k < 10; k++) {
            AnimCurve& curve = track.curves[k];
            curve.scale = t.Range(-0.01f, 0.01f);
            if (t.Chance(5)) continue;
            curve.count = t.Int(1, 8);
            curve.current = t.Int(0, curve.count - 1);
            curve.keys = t.New<AnimKey>(curve.count);
            int time = t.Int(0, 30);
            for (int n = 0; n < curve.count; n++, time += t.Int(1, 40)) { curve.keys[n].time = time; curve.keys[n].value = t.Bits(); }
        }
    }
    AnimationTrack* track = CALL(AnimationData__FindTrack, animation, (const char*)t.Text(kNames[t.Int(0, 4)]));
    if (!track) track = animation->tracks;
    AnimSample* sample = t.New<AnimSample>();
    t.Global("gDefaultAnimSample", &gDefaultAnimSample);
    for (int i = 0; i < 4; i++) CALL(AnimationTrack__Sample, sample, track, t.Int(0, 250), t.Int(0, 1));
    for (int i = 0; i < 4; i++) {
        AnimCurve* curve = &track->curves[t.Int(0, 9)];
        CALL(AnimCurve__Evaluate, curve, (unsigned)t.Int(0, 250));
        if (curve->count > 1) CALL(AnimCurve__Interpolate, curve, (unsigned)t.Int(0, 250), t.Int(0, curve->count - 2));
    }
}
