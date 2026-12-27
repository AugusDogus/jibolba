#pragma once
// The contents of a memory card of the console, as Dolphin keeps them in its .raw files: blocks of 8 KB, all numbers big-endian. Block 0 is the head, 1 and 2 are two
// copies of the directory, 3 and 4 two of the block table; the newer copy counts. The console puts each change into the older one, in case it is cut off. Here both have it:
// then one of them may be damaged. Nothing here knows of a file or of the game.
#include <string>
#include <vector>

struct CardEntry {                      // of the directory, without what the game never sees
    std::string name;                   // up to 32 letters
    std::string game;                   // six letters: game and publisher
    unsigned char bannerFormat, permission;
    unsigned time;                      // of the last change, in seconds since the start of the year 2000
    unsigned iconAddress, commentAddress;
    unsigned short iconFormat, iconSpeed;
    unsigned blocks;
};

class CardImage {
public:
    enum { kBlockSize = 0x2000, kFiles = 127, kSystemBlocks = 5 };
    enum State { kGood, kBroken, kOtherEncoding };

    // An empty card. 4, 8, 16, 32, 64 or 128 megabits; 16 give 251 blocks.
    static CardImage Formatted(int megabits, unsigned long long time);
    CardImage() {}
    explicit CardImage(std::vector<unsigned char> bytes) : raw(std::move(bytes)) {}

    // Whether everything in the head, the directory and the block table fits together. If only one copy of a table is damaged, it is made again from the other.
    State Check();
    bool IsEmpty() const { return raw.empty(); }
    int Megabits() const { return (int)(raw.size() >> 17); }
    unsigned FreeBlocks() const;
    unsigned FreeFiles() const;

    // Numbers of files count from 0 to kFiles - 1. After Check has said kGood:
    int Find(const std::string& name, const std::string& game) const;      // -1: there is none
    bool Has(int file) const;
    CardEntry Get(int file) const;
    void Set(int file, const CardEntry& entry);                             // all but the number of blocks
    int Create(const CardEntry& entry);                                     // the new file; -1 if there is no room. Its blocks keep what was in them
    void Delete(int file);
    // Any part of a file, which has to lie in it.
    void Read(int file, void* to, unsigned length, unsigned offset) const;
    void Write(int file, const void* from, unsigned length, unsigned offset);

    // Adds the file of a .gci, the form in which single saves are handed around: a directory entry and its blocks. Returns a sentence for the player, or "".
    std::string AddGci(const std::vector<unsigned char>& gci);

    const std::vector<unsigned char>& Bytes() const { return raw; }

private:
    unsigned char* Block(unsigned n) { return &raw[n * kBlockSize]; }
    const unsigned char* Block(unsigned n) const { return &raw[n * kBlockSize]; }
    unsigned Blocks() const { return (unsigned)(raw.size() / kBlockSize); }
    const unsigned char* Entry(int file) const { return Block(directory) + file * 64; }
    unsigned Next(unsigned block) const;                                    // 0: free, 0xFFFF: the last of its file
    unsigned char* ChangeDirectory();                                       // the copy that becomes the newer one; call SealDirectory behind the change
    void SealDirectory();
    unsigned char* ChangeTable();
    void SealTable();
    int Add(const unsigned char* entry);
    unsigned BlockOf(int file, unsigned offset) const;

    std::vector<unsigned char> raw;
    unsigned directory = 1, table = 3;                                      // the blocks of the copies that count
};
