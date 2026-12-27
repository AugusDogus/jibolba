#ifndef PORT_FILE_LAYOUT_H
#define PORT_FILE_LAYOUT_H
// Where the members of the structures of the disc files lie on the console and here. The table is generated (src/data/file_layouts.inc of the port).
#include <stddef.h>
#include "port/types.h"

struct FileMember {
    const char* name;           // 0 at the end
    U16 from, to;               // place in the file and in the structure of this computer
    U8 fromSize, toSize;        // of one element: a pointer has 4 bytes in the file
    U16 count;
};

template <class T> struct FileLayout;       // Record, kSize: bytes in the file, kMembers
#define LAYOUT(T, size, members) \
    template <> struct FileLayout<T> { typedef T Record; enum { kSize = size }; static const FileMember kMembers[]; };
#define MEMBER(at, member, size, count)
#define POINTER(at, member, count)
#endif
