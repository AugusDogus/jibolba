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
typedef PointerBits ScriptBits;        // a value of the script machine, whose cells have 32 bits
typedef PointerBits FileBits;          // a pointer member that holds an offset or an index as it was read from the disc
typedef PointerBits IdBits;            // a pointer member that holds an id: its type is wrong
typedef PointerBits ArgBits;           // a pointer handed over as int: the parameter or the member needs a pointer type
typedef PointerBits MemberBits;        // the offset of a member, computed with a null pointer or a pointer to member
typedef __SIZE_TYPE__ USize;              // what sizeof gives: unsigned int on the console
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
#define GP(T) T*                         // a pointer in memory
#define PORT_F(T, p, off) (*(T*)((char*)(void*)(p) + (off)))   // typed view of the field at byte offset `off` of the object at p (T: a scalar or a pointer type)
// a function pointer stored at byte offset `off` of the object at p, callable: PORT_FNAT(void, (void*, int), vt, 0xc)(obj, 2)
#define PORT_FNAT(R, args, p, off) ((R (*) args)(*(void**)((char*)(void*)(p) + (off))))
// allocation with the game's allocator; scalar element types only
#define PORT_NEW(T) ((T*)operator new(sizeof(T)))
#define PORT_NEW_ARR(T, n) ((T*)operator new[]((n) * sizeof(T)))
#define PORT_DELETE(p) operator delete(p)
#define PORT_ADDR(p) (p)                         // the address in pointer p, as an integer: (int)PORT_ADDR(p)
#define PORT_PTR(T, v) ((T*)(v))               // an integer holding an address, as a pointer: (Zone*)PORT_PTR(char, fn_802AB650(a, b))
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
