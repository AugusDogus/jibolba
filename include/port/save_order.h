#ifndef PORT_SAVE_ORDER_H
#define PORT_SAVE_ORDER_H
// A saved game has the layout and the byte order of the console on every host, so that the console, Dolphin and Jibolba read each other's cards. The records of a save
// have the same offsets here (HOST_SIZE_CHECK). What is left is the order of the bytes in each number:
//     SAVE_ORDER(SimpleRecord, record);
// at the start of a function turns the record at this address into the order of the host, and back at the end of the function, whether it saves or restores.
// The sizes of the numbers are in save_layouts.inc, which tools/make_layouts.sh generates. All of this vanishes for the console.
#include "port/types.h"

#if __GNUC__ >= 3
struct SaveRun { U8 size; U16 count; };     // `count` numbers of `size` bytes; the last run of a record has the size 0
template <class T> struct SaveLayout;       // kSize, kRuns
#define RUN(size, count)
#define SAVE_LAYOUT(T, size, runs) struct T; template <> struct SaveLayout<T> { enum { kSize = size }; static const SaveRun kRuns[]; };
#include "port/save_layouts.inc"
#undef RUN
#undef SAVE_LAYOUT

void SaveOrder__Turn(void* data, const SaveRun* runs);      // from one order into the other, on hosts that have another one than the console
void SaveOrder__TurnWords(void* data, int count);

class SaveOrder {
public:
    SaveOrder(void* data, const SaveRun* runs) : data(data), runs(runs) { SaveOrder__Turn(data, runs); }
    ~SaveOrder() { SaveOrder__Turn(data, runs); }
private:
    SaveOrder(const SaveOrder&);
    void* data;
    const SaveRun* runs;
};
template <int size, int wanted> struct SameSaveSize;
template <int size> struct SameSaveSize<size, size> {};
#define SAVE_ORDER(T, data) SameSaveSize<sizeof(T), SaveLayout<T>::kSize> saveSize; (void)saveSize; SaveOrder saveOrder(data, SaveLayout<T>::kRuns)
extern const SaveRun kSaveWord[];
#define SAVE_ORDER_WORD(data) SaveOrder saveOrder(data, kSaveWord)
int SaveCell__IsAddress(U32 cell);           // whether a script cell can stand for an address (thread_state.cpp)
// A number as it has to lie in a block of the card, or as it was read from there.
#if __BYTE_ORDER__ == __ORDER_LITTLE_ENDIAN__
#define CARD_WORD(v) __builtin_bswap32(v)
#define CARD_TIME(v) (long long)__builtin_bswap64(v)
#else
#define CARD_WORD(v) (v)
#define CARD_TIME(v) (v)
#endif
#else
#define SAVE_ORDER(T, data)
#define SAVE_ORDER_WORD(data)
#define CARD_WORD(v) (v)
#define CARD_TIME(v) (v)
#endif
#endif
