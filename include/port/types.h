// Names for the types of members, globals and arrays. They are plain typedefs and macros: the generated code is what it would be without them.
// They say what lies in the console's memory; locals, parameters and return values use plain C++ types.
#ifndef PORT_TYPES_H
#define PORT_TYPES_H

// g++ 2.95 has no alias templates and no <stdint.h>: macros and plain typedefs only.
typedef signed char S8;
typedef unsigned char U8;
typedef short S16;
typedef unsigned short U16;
typedef int S32;
typedef unsigned int U32;
typedef float F32;
typedef double F64;
#if __GNUC__ >= 3
#include <stdarg.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
extern "C" int Game__Rand();         // rand() of the console, for the same random numbers everywhere
#ifdef PORT_GAME_NEW_H               // only in the units of the game
#define rand Game__Rand
#endif
typedef va_list VaList;
typedef FILE StdFile;
#else
typedef struct __va_list_tag* VaList;
typedef void StdFile;
#endif
// Casts of a pointer to 32 bits, sorted by what has to happen to them on a computer with 64-bit pointers. All are plain int on the console.
#if __GNUC__ >= 3
typedef __INTPTR_TYPE__ PointerBits;
typedef __UINTPTR_TYPE__ AddrBits;     // arithmetic with an address: keeps its width
#else
typedef int PointerBits;
typedef unsigned AddrBits;
#endif
#if __GNUC__ < 3
typedef PointerBits ScriptBits;        // a value of the script machine, whose cells have 32 bits
typedef int ScriptValue;               // such a value as it comes from the stack
#endif
typedef PointerBits FileBits;          // a pointer member that holds an offset or an index as it was read from the disc
typedef PointerBits IdBits;            // a pointer member that holds an id: its type is wrong
typedef PointerBits ArgValue;          // an argument that is handed on to a callback, often a pointer
#if __GNUC__ < 3
typedef PointerBits ArgBits;           // a pointer that is kept as an int: the handle of a sound, of a particle library, of a texture set
#else
#define ArgBits ScriptBits              // the PC keeps it as a cell; PORT_PTR gives the pointer back
#endif
typedef PointerBits MemberBits;        // the offset of a member, computed with a null pointer or a pointer to member
typedef __SIZE_TYPE__ USize;              // what sizeof gives: unsigned int on the console
// Bit fields over a word that is also used as a number: the console starts at the high bit, the PC at the low one.
#if __GNUC__ >= 3
#define BITS2(a, b) b; a;
#define BITS3(a, b, c) c; b; a;
#define BITS4(a, b, c, d) d; c; b; a;
#define BITS5(a, b, c, d, e) e; d; c; b; a;
#else
#define BITS2(a, b) a; b;
#define BITS3(a, b, c) a; b; c;
#define BITS4(a, b, c, d) a; b; c; d;
#define BITS5(a, b, c, d, e) a; b; c; d; e;
#endif
// The low halves of a word, and a word seen by its bytes from the high one down.
#if __GNUC__ >= 3
#define LOW_HALF(v) ((U16)(v))
#define LOW_BYTE(v) ((U8)(v))
#define FOUR_BYTES(A, a, B, b, C, c, D, d) D d; C c; B b; A a;
#else
#define LOW_HALF(v) (((U16*)&(v))[1])
#define LOW_BYTE(v) (((U8*)&(v))[3])
#define FOUR_BYTES(A, a, B, b, C, c, D, d) A a; B b; C c; D d;
#endif
// Stops the voice of a sound handle that is kept as an int.
#if __GNUC__ < 3
#define STOP_HANDLE(player, handle) SfxPlayer__StopVoice(player, (VoiceHandle**)&(handle))
#else
#define STOP_HANDLE(player, handle) do { VoiceHandle* voice_ = PORT_PTR(VoiceHandle, handle); SfxPlayer__StopVoice(player, &voice_); } while (0)
#endif
// "named return value" of g++ 2.95: T f() NAMED_RESULT(T, r) ... } with r.member set in the body and no return at its end
#if __GNUC__ >= 3
#define ILLEGAL_INSTRUCTION() __builtin_trap()
#define NAMED_RESULT(T, r) { T r;
#define NAMED_RESULT_END(r) return r;
#else
#define ILLEGAL_INSTRUCTION() asm volatile (".long 1")
#define NAMED_RESULT(T, r) return r; {
#define NAMED_RESULT_END(r)
#endif
// The offset of a member, for lists whose links are given by number. The console compiler folds it to the same constant.
#if __GNUC__ >= 3
#define OFFSET_IN(T, member) ((int)__builtin_offsetof(T, member))
#else
#define OFFSET_IN(T, member) ((int)&((T*)0)->member)
#endif
// The halves of a handle, a word with the index in its high half.
#if __GNUC__ >= 3
#define HANDLE_HALVES(T, index, serial) U16 serial; T index;
#else
#define HANDLE_HALVES(T, index, serial) T index; U16 serial;
#endif
// The place of an array of pointers behind one of smaller elements.
#if __GNUC__ >= 3
#define ALIGN_FOR_POINTERS(p) (((AddrBits)(p) + 7) & ~(AddrBits)7)
#else
#define ALIGN_FOR_POINTERS(p) (p)
#endif
#define GP(T) T*                         // a pointer in memory
#define PORT_F(T, p, off) (*(T*)((char*)(void*)(p) + (off)))   // typed view of the field at byte offset `off` of the object at p (T: a scalar or a pointer type)
// a function pointer stored at byte offset `off` of the object at p, callable: PORT_FNAT(void, (void*, int), vt, 0xc)(obj, 2)
#define PORT_FNAT(R, args, p, off) ((R (*) args)(*(void**)((char*)(void*)(p) + (off))))
// allocation with the game's allocator; scalar element types only
#define PORT_NEW(T) ((T*)operator new(sizeof(T)))
#define PORT_NEW_ARR(T, n) ((T*)operator new[]((n) * sizeof(T)))
#define PORT_DELETE(p) operator delete(p)
#define PORT_ADDR(p) (p)                         // the address in pointer p, as an integer: (int)PORT_ADDR(p)
#if __GNUC__ < 3
#define PORT_PTR(T, v) ((T*)(v))               // the pointer that a value of a script stands for
#define PORT_CELL(T, c) (*(T**)&(c))           // the pointer in a 32-bit cell of a script
#define PORT_SET_CELL(T, c, p) (*(T**)&(c) = (p))
#define PORT_BITS(p) (*(float*)&(p))           // a pointer as the value of such a cell
#define PORT_FN(F, v) ((F)(v))                 // a function from its value in the table of the natives
#define PORT_FN_ADDR(f) (f)
#define PORT_CELL_OF(p) (*(int*)&(p))          // the value that stands for a pointer
#define LIST_OF(T) Array<T*>                   // a list of a script whose items are pointers
#define ARRAY_FROM_LIST(T, list) ((Array<T*>*)(list))     // a list of a script as an array of pointers
#else
#include "port/script_cell.h"
#endif
// an optimisation barrier on a float (keeps g++ from fusing or reordering around it)
#if __GNUC__ >= 3
static inline float port_opaque(float x) { return x; }
#else
static inline float port_opaque(float x) { __asm__("" : "+f"(x)); return x; }
#endif
#define PORT_OPAQUE(x) port_opaque(x)
// a temporary that is passed by address to a callee: PORT_TEMP(Vec3f, d)(-x, -y, -z);  PORT_TEMP0(Vec3f, d);
#define PORT_TEMP(T, name) T name
#define PORT_TEMP0(T, name) T name
#define GFN(R, name, args) R (*name) args   // a function pointer in memory: GFN(void, cb, (int, char*)) cb;

#endif
