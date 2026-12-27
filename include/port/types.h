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
typedef PointerBits IdBits;            // a pointer that holds an id or another number, not an address
typedef PointerBits ArgValue;          // an argument that is handed on to a callback, often a pointer
typedef PointerBits MemberBits;        // the offset of a member, computed with a null pointer or a pointer to member
typedef __SIZE_TYPE__ USize;              // what sizeof gives: unsigned int on the console
// Bit fields over a word that is also used as a number: the console starts at the high bit, the host at the low one.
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
// The place where the console runs into an illegal instruction: the host says where and stops.
#if __GNUC__ >= 3
extern "C" void Port__Stop(const char* file, int line) __attribute__((noreturn));
#endif
// "named return value" of g++ 2.95: T f() NAMED_RESULT(T, r) ... } with r.member set in the body and no return at its end
#if __GNUC__ >= 3
#define ILLEGAL_INSTRUCTION() Port__Stop(__FILE__, __LINE__)
#define NAMED_RESULT(T, r) { T r;
#define NAMED_RESULT_END(r) return r;
#else
#define ILLEGAL_INSTRUCTION() asm volatile (".long 1")
#define NAMED_RESULT(T, r) return r; {
#define NAMED_RESULT_END(r)
#endif
// A float or double as an integer, by the console's rule: too large gives the largest number, too small and NaN the smallest one. Without them
// x86 and arm64 differ. For 8 or 16 bits convert in two steps: (U16)ToS32(f), also when the result is unsigned.
#if __GNUC__ >= 3
static inline S32 ToS32(double f) { return f >= 2147483647.0 ? 0x7FFFFFFF : f > -2147483649.0 ? (S32)f : (S32)0x80000000; }
static inline U32 ToU32(double f) { return f >= 2147483648.0 ? (U32)ToS32(f - 2147483648.0) ^ 0x80000000 : (U32)ToS32(f); }
#else
#define ToS32(f) ((S32)(f))
#define ToU32(f) ((U32)(f))
#endif
// Vertex data for the graphics library: size is the length of the array in bytes, which the console does not ask for.
#if __GNUC__ >= 3
#define SET_ARRAY(attr, data, size, stride) Gx__SetArray(attr, data, size, stride)
#define END_PRIMITIVE() GXEnd()          // behind the last vertex of a GXBegin
#else
#define SET_ARRAY(attr, data, size, stride) GXSetArray(attr, data, stride)
#define END_PRIMITIVE() ((void)0)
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
// 1 for a pointer that is set, 0 for null. The console kept the pointer itself, where any number but 0 means yes.
#if __GNUC__ >= 3
#define PORT_IS_SET(p) ((p) != 0)
#else
#define PORT_IS_SET(p) ((int)(p))
#endif
#if __GNUC__ < 3
#define PORT_PTR(T, v) ((T*)(v))               // the pointer that a value of a script stands for
#define PORT_CELL(T, c) (*(T**)&(c))           // the pointer in a 32-bit cell of a script
#define PORT_SET_CELL(T, c, p) (*(T**)&(c) = (p))
#define PORT_BITS(p) (*(float*)&(p))           // a pointer as the value of such a cell
#define PORT_FN(F, v) ((F)(v))                 // a function from its value in the table of the natives
#define PORT_FN_ADDR(f) (f)
#define PORT_NATIVE(function) ((void*)function)     // what the table of the natives holds for a function
#define PORT_CELL_OF(p) (*(int*)&(p))          // the value that stands for a pointer
#define LIST_OF(T) Array<T*>                   // a list of a script whose items are pointers
#define ARRAY_FROM_LIST(T, list) ((Array<T*>*)(list))     // a list of a script as an array of pointers
#else
#include "port/script_cell.h"
#include "port/script_native.h"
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
