#include "card_image.h"
#include <string.h>

namespace {
typedef unsigned char U8;
enum { kEntrySize = 64, kEntryLength = 0x38, kEntryStart = 0x36, kFree = 0, kLast = 0xFFFF };
// Places in a directory and in a block table
enum { kDirectoryCode = 0x1FFA, kDirectorySum = 0x1FFC, kTableSum = 0, kTableCode = 4, kTableFree = 6, kTableRecent = 8 };
enum { kHeadSum = 0x1FC };

unsigned Half(const U8* p) { return p[0] << 8 | p[1]; }
unsigned Word(const U8* p) { return (unsigned)p[0] << 24 | p[1] << 16 | p[2] << 8 | p[3]; }
void SetHalf(U8* p, unsigned v) { p[0] = v >> 8; p[1] = v; }
void SetWord(U8* p, unsigned v) { SetHalf(p, v >> 16); SetHalf(p + 2, v); }

// Two checksums as one word: of the halves, and of the halves with all bits turned.
unsigned Sum(const U8* p, unsigned size)
{
    unsigned sum = 0, inverse = 0;
    for (unsigned i = 0; i < size; i += 2) {
        sum += Half(p + i);
        inverse += Half(p + i) ^ 0xFFFF;
    }
    sum &= 0xFFFF;
    inverse &= 0xFFFF;
    return (sum == 0xFFFF ? 0 : sum) << 16 | (inverse == 0xFFFF ? 0 : inverse);
}
unsigned DirectorySum(const U8* block) { return Sum(block, kDirectorySum); }
unsigned TableSum(const U8* block) { return Sum(block + kTableCode, CardImage::kBlockSize - kTableCode); }
bool DirectoryGood(const U8* block) { return Word(block + kDirectorySum) == DirectorySum(block); }
bool TableGood(const U8* block) { return Word(block + kTableSum) == TableSum(block); }

// The copy that counts of two in the blocks `first` and `first` + 1; 0 if both are damaged. One damaged copy is made again.
unsigned Newer(U8* first, unsigned number, bool (*good)(const U8*), unsigned code)
{
    U8* second = first + CardImage::kBlockSize;
    bool a = good(first), b = good(second);
    if (!a && !b) return 0;
    if (!a) memcpy(first, second, CardImage::kBlockSize);
    if (!b) memcpy(second, first, CardImage::kBlockSize);
    return (short)(Half(first + code) - Half(second + code)) >= 0 ? number : number + 1;
}
void PutText(U8* to, const std::string& text, unsigned size)
{
    memset(to, 0, size);
    memcpy(to, text.data(), text.size() < size ? text.size() : size);
}
std::string Text(const U8* p, unsigned size) { return std::string((const char*)p, strnlen((const char*)p, size)); }
bool Used(const U8* entry) { return entry[0] != 0xFF; }
// Permission, copies, first block and length stay as they are.
void PutEntry(U8* to, const CardEntry& e)
{
    PutText(to, e.game, 6);
    to[6] = 0xFF;
    to[7] = e.bannerFormat;
    PutText(to + 8, e.name, 32);
    SetWord(to + 0x28, e.time);
    SetWord(to + 0x2C, e.iconAddress);
    SetHalf(to + 0x30, e.iconFormat);
    SetHalf(to + 0x32, e.iconSpeed);
    to[0x34] = e.permission;
    SetWord(to + 0x3C, e.commentAddress);
}
}

CardImage CardImage::Formatted(int megabits, unsigned long long time)
{
    CardImage card(std::vector<U8>((size_t)megabits << 17, 0xFF));
    U8* head = card.Block(0);
    // The serial number: the console mixes the number of the card's chip with the time. This card has no chip, so its number is 0; Dolphin finds that out by itself.
    unsigned long long mix = time;
    for (int i = 0; i < 12; i++) {
        mix = (unsigned long long)((long long)(mix * 1103515245 + 12345) >> 16);
        head[i] = (U8)mix;
        mix = (mix * 1103515245 + 12345) >> 16 & 0x7FFF;
    }
    SetWord(head + 0x0C, time >> 32);
    SetWord(head + 0x10, (unsigned)time);
    memset(head + 0x14, 0, 14);                     // settings of the console, its video state, the device
    SetHalf(head + 0x22, megabits);
    SetHalf(head + 0x24, 0);                        // western letters
    SetWord(head + kHeadSum, Sum(head, kHeadSum));
    for (int i = 0; i < 2; i++) {
        U8* directory = card.Block(1 + i);
        SetHalf(directory + kDirectoryCode, i);
        SetWord(directory + kDirectorySum, DirectorySum(directory));
        U8* table = card.Block(3 + i);
        memset(table, 0, kBlockSize);
        SetHalf(table + kTableCode, i);
        SetHalf(table + kTableFree, card.Blocks() - kSystemBlocks);
        SetHalf(table + kTableRecent, kSystemBlocks - 1);
        SetWord(table + kTableSum, TableSum(table));
    }
    card.Check();
    return card;
}

CardImage::State CardImage::Check()
{
    size_t size = raw.size();
    if (size < 4u << 17 || size > 128u << 17 || size & (size - 1)) return kBroken;
    const U8* head = Block(0);
    if (Word(head + kHeadSum) != Sum(head, kHeadSum) || (int)Half(head + 0x22) != Megabits()) return kBroken;
    if (Half(head + 0x24)) return kOtherEncoding;
    directory = Newer(Block(1), 1, DirectoryGood, kDirectoryCode);
    table = Newer(Block(3), 3, TableGood, kTableCode);
    if (!directory || !table) { directory = 1; table = 3; return kBroken; }
    // Every used block belongs to exactly one file, and every file has as many as its entry says.
    std::vector<bool> taken(Blocks());
    unsigned used = 0, free = 0;
    for (int i = 0; i < kFiles; i++) {
        if (!Used(Entry(i))) continue;
        unsigned length = Half(Entry(i) + kEntryLength), n = Half(Entry(i) + kEntryStart);
        if (!length) return kBroken;
        for (; length; length--, used++) {
            if (n < kSystemBlocks || n >= Blocks() || taken[n]) return kBroken;
            taken[n] = true;
            n = Next(n);
        }
        if (n != kLast) return kBroken;
    }
    // Blocks without a file are lost room, no more: a write that was cut off on a console leaves them. They are free again.
    bool lost = false;
    for (unsigned n = kSystemBlocks; n < Blocks(); n++) {
        if (taken[n]) continue;
        free++;
        if (Next(n) != kFree) lost = true;
    }
    if (lost || Half(Block(table) + kTableFree) != free) {
        U8* t = ChangeTable();
        for (unsigned n = kSystemBlocks; n < Blocks(); n++) if (!taken[n]) SetHalf(t + n * 2, kFree);
        SetHalf(t + kTableFree, free);
        SealTable();
    }
    return kGood;
}

unsigned CardImage::Next(unsigned block) const { return Half(Block(table) + block * 2); }
unsigned CardImage::FreeBlocks() const { return Half(Block(table) + kTableFree); }
unsigned CardImage::FreeFiles() const
{
    unsigned n = 0;
    for (int i = 0; i < kFiles; i++) n += !Has(i);
    return n;
}

U8* CardImage::ChangeDirectory()
{
    unsigned next = 3 - directory;
    memcpy(Block(next), Block(directory), kBlockSize);
    directory = next;
    return Block(next);
}
void CardImage::SealDirectory()
{
    U8* d = Block(directory);
    U8* other = Block(3 - directory);
    memcpy(other, d, kBlockSize);
    SetWord(other + kDirectorySum, DirectorySum(other));
    SetHalf(d + kDirectoryCode, Half(d + kDirectoryCode) + 1);
    SetWord(d + kDirectorySum, DirectorySum(d));
}
U8* CardImage::ChangeTable()
{
    unsigned next = 7 - table;
    memcpy(Block(next), Block(table), kBlockSize);
    table = next;
    return Block(next);
}
void CardImage::SealTable()
{
    U8* t = Block(table);
    U8* other = Block(7 - table);
    memcpy(other, t, kBlockSize);
    SetWord(other + kTableSum, TableSum(other));
    SetHalf(t + kTableCode, Half(t + kTableCode) + 1);
    SetWord(t + kTableSum, TableSum(t));
}

bool CardImage::Has(int file) const { return file >= 0 && file < kFiles && Used(Entry(file)); }
int CardImage::Find(const std::string& name, const std::string& game) const
{
    for (int i = 0; i < kFiles; i++) if (Has(i) && !memcmp(Entry(i), game.data(), 6) && Text(Entry(i) + 8, 32) == name) return i;
    return -1;
}
CardEntry CardImage::Get(int file) const
{
    const U8* e = Entry(file);
    CardEntry entry = { Text(e + 8, 32), std::string((const char*)e, 6), e[7], e[0x34], Word(e + 0x28), Word(e + 0x2C), Word(e + 0x3C),
        (unsigned short)Half(e + 0x30), (unsigned short)Half(e + 0x32), Half(e + kEntryLength) };
    return entry;
}
void CardImage::Set(int file, const CardEntry& entry)
{
    PutEntry(ChangeDirectory() + file * kEntrySize, entry);
    SealDirectory();
}

// The entry with its length; the blocks are found here.
int CardImage::Add(const U8* entry)
{
    unsigned blocks = Half(entry + kEntryLength);
    int file = 0;
    while (file < kFiles && Has(file)) file++;
    if (!blocks || blocks > FreeBlocks() || file == kFiles) return -1;
    U8* t = ChangeTable();
    unsigned first = 0, before = 0, n = Half(t + kTableRecent);
    for (unsigned left = blocks; left; left--) {            // from the block behind the one that was given away last, as the console does
        do if (++n >= Blocks() || n < kSystemBlocks) n = kSystemBlocks; while (Half(t + n * 2) != kFree);
        SetHalf(t + (before ? before : n) * 2, before ? n : (unsigned)kLast);
        SetHalf(t + n * 2, kLast);
        if (!first) first = n;
        before = n;
    }
    SetHalf(t + kTableRecent, n);
    SetHalf(t + kTableFree, FreeBlocks() - blocks);
    SealTable();
    U8* e = ChangeDirectory() + file * kEntrySize;
    memcpy(e, entry, kEntrySize);
    SetHalf(e + kEntryStart, first);
    SealDirectory();
    return file;
}
int CardImage::Create(const CardEntry& entry)
{
    U8 e[kEntrySize];
    memset(e, 0xFF, sizeof(e));
    PutEntry(e, entry);
    e[0x35] = 0;                    // how often it was copied
    SetHalf(e + kEntryLength, entry.blocks);
    return Add(e);
}
void CardImage::Delete(int file)
{
    unsigned n = Half(Entry(file) + kEntryStart), blocks = Half(Entry(file) + kEntryLength);
    U8* t = ChangeTable();
    for (unsigned i = 0; i < blocks; i++) {
        unsigned next = Half(t + n * 2);
        SetHalf(t + n * 2, kFree);
        n = next;
    }
    SetHalf(t + kTableFree, FreeBlocks() + blocks);
    SealTable();
    memset(ChangeDirectory() + file * kEntrySize, 0xFF, kEntrySize);
    SealDirectory();
}

unsigned CardImage::BlockOf(int file, unsigned offset) const
{
    unsigned n = Half(Entry(file) + kEntryStart);
    for (unsigned i = offset / kBlockSize; i; i--) n = Next(n);
    return n;
}
void CardImage::Read(int file, void* to, unsigned length, unsigned offset) const
{
    for (U8* out = (U8*)to; length;) {
        unsigned at = offset % kBlockSize, part = kBlockSize - at < length ? kBlockSize - at : length;
        memcpy(out, Block(BlockOf(file, offset)) + at, part);
        out += part;
        offset += part;
        length -= part;
    }
}
void CardImage::Write(int file, const void* from, unsigned length, unsigned offset)
{
    for (const U8* in = (const U8*)from; length;) {
        unsigned at = offset % kBlockSize, part = kBlockSize - at < length ? kBlockSize - at : length;
        memcpy(Block(BlockOf(file, offset)) + at, in, part);
        in += part;
        offset += part;
        length -= part;
    }
}

std::string CardImage::AddGci(const std::vector<U8>& gci)
{
    if (gci.size() < kEntrySize || !Used(&gci[0]) || !Half(&gci[kEntryLength]) || gci.size() != kEntrySize + (size_t)Half(&gci[kEntryLength]) * kBlockSize)
        return "It is not a .gci file, or a part of it is missing.";
    const U8* e = &gci[0];
    std::string name = Text(e + 8, 32), game((const char*)e, 6);
    unsigned blocks = Half(e + kEntryLength);
    if (Find(name, game) >= 0) return "The memory card already has a file " + name + ". Delete that game first, or use another card.";
    if (blocks > FreeBlocks() || !FreeFiles())
        return "The memory card is full: the file needs " + std::to_string(blocks) + " blocks, " + std::to_string(FreeBlocks()) + " are free.";
    Write(Add(e), e + kEntrySize, blocks * kBlockSize, 0);
    return "";
}
