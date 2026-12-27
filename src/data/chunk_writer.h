#pragma once
// Reads a chunk of the disc and builds the new block (chunk_converter.cpp). A place in the block is an offset from its start: the block grows while
// it is written. Nothing here can leave the chunk or the block: a wrong place gives 0, or memory that nobody reads, and the first fault is kept.
// So a converter needs to ask Good() only where it would go on for a long time.
#include "data/chunk_converter.h"
#include "port/file_layout.h"
#include "sdk/os_thread.h"
#include <stdarg.h>
#include <stdio.h>
#include <string>
#include <string.h>
#include <vector>

class Writer {
public:
    typedef unsigned long long U64;

    Writer(const char* data, U32 size, bool bigEndian) : in((const U8*)data), size(size), swap(bigEndian == (__BYTE_ORDER__ == __ORDER_LITTLE_ENDIAN__)) {}

    // ---- Faults ----

    bool Good() const { return fault.empty(); }
    // Keeps the first fault. `at`: the place in the chunk. Always false.
    bool Fault(U32 at, const char* format, ...) __attribute__((format(printf, 3, 4)))
    {
        if (!Good()) return false;
        char text[256], place[64];
        va_list args;
        va_start(args, format);
        vsnprintf(text, sizeof(text), format, args);
        va_end(args);
        if (item >= 0) snprintf(place, sizeof(place), "at %#x, in item %d: ", at, item);
        else snprintf(place, sizeof(place), "at %#x: ", at);
        fault = std::string(place) + text;
        return false;
    }

    // ---- The chunk ----

    bool Has(U64 at, U64 bytes) { return (at <= size && bytes <= size - at) || Fault(at, "%llu bytes are needed, but the chunk ends at %#x", bytes, size); }
    U8 Byte(U32 at) { return Has(at, 1) ? in[at] : 0; }
    U16 Half(U32 at)
    {
        U16 v;
        if (!Has(at, 2)) return 0;
        memcpy(&v, in + at, 2);
        return swap ? __builtin_bswap16(v) : v;
    }
    U32 Word(U32 at)
    {
        U32 v;
        if (!Has(at, 4)) return 0;
        memcpy(&v, in + at, 4);
        return swap ? __builtin_bswap32(v) : v;
    }
    // With the 0 at the end.
    U32 TextSize(U32 at)
    {
        if (!Has(at, 1)) return 0;
        const void* end = memchr(in + at, 0, size - at);
        if (end) return (const U8*)end - (in + at) + 1;
        Fault(at, "a text has no end");
        return 0;
    }

    // ---- The new block ----

    U32 End() const { return out.size(); }
    // Empty room at the end. The structures of this computer are less than twice as large as those of the file, so a block that grows much more than
    // that comes from a chunk that uses the same bytes again and again.
    U32 Room(U64 bytes, U32 align)
    {
        U64 to = (out.size() + align - 1) & ~(U64)(align - 1);
        if (to + bytes > size * 4ull + 0x1000) {
            Fault(size, "the converted chunk would have more than %llu bytes: parts of it are used many times", to + bytes);
            return 0;
        }
        out.resize(to + bytes);
        return to;
    }
    template <class T> T& At(U32 to)
    {
        static_assert(sizeof(T) <= sizeof(nowhere));
        if (to <= out.size() && sizeof(T) <= out.size() - to) return *(T*)&out[to];
        Fault(size, "the converter wanted to write behind its block");
        memset(nowhere, 0, sizeof(nowhere));
        return *(T*)nowhere;
    }

    // `count` elements of 1, 2 or 4 bytes, in the byte order of this computer.
    void Copy(U32 from, U32 to, U32 elementSize, U32 count)
    {
        U64 bytes = (U64)elementSize * count;
        if (!count || !Has(from, bytes) || !Fits(to, bytes)) return;
        if (elementSize == 1) memcpy(&out[to], in + from, bytes);
        else for (U32 i = 0; i < count; i++) Element(from + i * elementSize, to + i * elementSize, elementSize, elementSize);
        ChunkRun run = { from, to, 0, elementSize, count };
        runs.push_back(run);
        LetOthersRun(bytes);
    }
    U32 Array(U32 from, U32 elementSize, U64 count, U32 align)
    {
        if (!Has(from, elementSize * count)) return 0;
        U32 to = Room(elementSize * count, align);
        Copy(from, to, elementSize, count);
        return to;
    }
    U32 Bytes(U32 from, U32 bytes, U32 align) { return Array(from, 1, bytes, align); }
    // A text with its 0.
    U32 Text(U32 from) { return Bytes(from, TextSize(from), 1); }

    // Words of the file that become pointers of 8 bytes, or sizes: the converter writes them itself. Only for the record of what became of each byte.
    bool Links(U32 from, U32 to, U32 count)
    {
        if (!Has(from, 4ull * count)) return false;
        ChunkRun run = { from, to, 0, 0, count };
        if (count) runs.push_back(run);
        return true;
    }
    // A structure, member by member.
    template <class T> void Record(U32 from, U32 to)
    {
        if (!Has(from, FileLayout<T>::kSize) || !Fits(to, Used<T>())) return;
        for (const FileMember* m = FileLayout<T>::kMembers; m->name; m++) {
            for (int i = 0; i < m->count; i++) Element(from + m->from + i * m->fromSize, to + m->to + i * m->toSize, m->fromSize, m->toSize);
            // Those of 16 letters in animations have no 0 behind them.
            if (m->fromSize == 1 && m->count > 16 && !strncmp(m->name, "name[", 5) && !memchr(in + from + m->from, 0, m->count))
                Fault(from + m->from, "a name has more than %d letters", m->count - 1);
        }
        ChunkRun run = { from, to, FileLayout<T>::kMembers, FileLayout<T>::kSize, 1 };
        runs.push_back(run);
        LetOthersRun(FileLayout<T>::kSize);
    }
    template <class T> U32 Records(U32 from, U32 count, U32 align = alignof(T))
    {
        if (!Has(from, (U64)count * FileLayout<T>::kSize)) return 0;
        U32 to = Room((U64)count * sizeof(T), align);
        for (U32 i = 0; i < count && Good(); i++) Record<T>(from + i * FileLayout<T>::kSize, to + i * sizeof(T));
        return to;
    }

    // The word or half at `at` names item `number` of another chunk.
    void Use(int type, U32 number, U32 at)
    {
        for (ChunkUse& use : uses) {
            if (use.type != type) continue;
            if (number > use.number) use = ChunkUse{ type, number, at, item };
            return;
        }
        uses.push_back(ChunkUse{ type, number, at, item });
    }

    const U8* in;
    U32 size;
    bool swap;
    int item = -1;                      // of the table, for the messages
    std::vector<U8> out;
    std::vector<ChunkRun> runs;
    std::vector<ChunkUse> uses;
    std::string fault;

private:
    // Bytes of T that its members fill. Behind them T may have an array of variable length, which the room need not hold.
    template <class T> static U32 Used()
    {
        static const U32 used = [] {
            U32 end = 0;
            for (const FileMember* m = FileLayout<T>::kMembers; m->name; m++) if (m->to + m->count * m->toSize > (int)end) end = m->to + m->count * m->toSize;
            return end;
        }();
        return used;
    }
    // A large chunk takes longer than the sound can wait.
    void LetOthersRun(U64 bytes)
    {
        if ((worked += bytes) < 0x8000) return;
        worked = 0;
        Threads__Poll();
    }
    U64 worked = 0;
    bool Fits(U32 to, U64 bytes) { return (to <= out.size() && bytes <= out.size() - to) || Fault(size, "the converter wanted to write behind its block"); }
    void Element(U32 from, U32 to, U32 fromSize, U32 toSize)
    {
        U8* p = &out[to];
        if (fromSize == 1) { *p = in[from]; return; }
        if (fromSize == 2) {
            U16 v;
            memcpy(&v, in + from, 2);
            if (swap) v = __builtin_bswap16(v);
            memcpy(p, &v, 2);
            return;
        }
        U32 v;
        memcpy(&v, in + from, 4);
        if (swap) v = __builtin_bswap32(v);
        long long wide = (int)v;                        // -1 stays -1
        if (toSize == 8) memcpy(p, &wide, 8);
        else memcpy(p, &v, 4);
    }

    alignas(16) static inline U8 nowhere[1024];
};
