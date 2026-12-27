#pragma once
// How the types of the game lie in the console's memory: for each member its place there and here. The tables of the classes are generated
// (console_types.inc, made by make_types.sh from the debug information of the console compiler), those of numbers and pointers come from the compiler.
#include "game/functions.h"
#include <cstddef>
#include <new>
#include <type_traits>
#include <utility>
#include <vector>

enum class ValueKind : U8 { kInteger, kFloat, kPointer, kVtable, kObjects, kPart };   // the last two only in the tables, see Flatten

struct ConsoleType;
struct ConsoleMember {
    const char* name;
    U32 from, to;                       // place on the console and here
    ValueKind kind;
    U8 fromSize, toSize;                // bytes of one element
    U32 count;
    const ConsoleType* (*target)();     // what a pointer points to, or 0
    bool text;                          // a pointer to char
};
struct ConsoleType {
    const char* name;
    U32 fromSize, toSize;
    const ConsoleMember* members;       // of all levels, one behind the other; the last one has no name
    int count;
    std::vector<std::pair<U32, U32>> parts;     // where the base classes and members that are classes begin: on the console and here
};

template <class T> struct ConsoleLayout { static const ConsoleType* Type() { return nullptr; } };

template <class T> constexpr ValueKind KindOf()
{
    return std::is_pointer_v<T> ? ValueKind::kPointer : std::is_floating_point_v<T> ? ValueKind::kFloat : ValueKind::kInteger;
}
template <class T> const ConsoleType* ConsoleTypeOf();
template <class T> constexpr auto TargetOf() -> const ConsoleType* (*)()
{
    if constexpr (std::is_pointer_v<T>) {
        using P = std::remove_cv_t<std::remove_pointer_t<T>>;
        if constexpr (std::is_arithmetic_v<P> || std::is_pointer_v<P> || std::is_enum_v<P> || std::is_class_v<P> || std::is_union_v<P>) return &ConsoleTypeOf<P>;
    }
    return nullptr;
}
template <class T> constexpr bool IsText() { return std::is_pointer_v<T> && std::is_same_v<std::remove_cv_t<std::remove_pointer_t<T>>, char>; }

// 0 if the layout is not known.
template <class T> const ConsoleType* ConsoleTypeOf()
{
    if constexpr (std::is_arithmetic_v<T> || std::is_pointer_v<T> || std::is_enum_v<T>) {
        constexpr U8 from = std::is_pointer_v<T> || std::is_same_v<T, long> || std::is_same_v<T, unsigned long> ? 4 : sizeof(T);
        static const ConsoleMember members[] = { { "", 0, 0, KindOf<T>(), from, sizeof(T), 1, TargetOf<T>(), IsText<T>() }, { 0 } };
        static const ConsoleType type = { std::is_pointer_v<T> ? "pointer" : "number", from, sizeof(T), members, 1 };
        return &type;
    } else {
        return ConsoleLayout<T>::Type();
    }
}

// Puts the members of the classes inside of a class into its own list.
const ConsoleType* Flatten(const char* name, U32 fromSize, U32 toSize, const ConsoleMember* members);

// The lines of console_types.inc.
#define CONSOLE_CLASS(T) template <> struct ConsoleLayout<T>;
#define CONSOLE_TYPE(T, size, ...) \
    template <> struct ConsoleLayout<T> { \
        typedef T Record; \
        static const ConsoleType* Type() \
        { \
            static const ConsoleMember members[] = { __VA_ARGS__ { 0 } }; \
            static const ConsoleType* type = Flatten(#T, size, sizeof(T), members); \
            return type; \
        } \
    };
#define MEMBER_TYPE(member) std::remove_cv_t<std::remove_reference_t<decltype((((Record*)0)->member))>>
#define MEMBER(at, member, size, count) \
    { #member, at, (U32)offsetof(Record, member), KindOf<MEMBER_TYPE(member)>(), size, sizeof(MEMBER_TYPE(member)), count, TargetOf<MEMBER_TYPE(member)>(), IsText<MEMBER_TYPE(member)>() },
#define OBJECTS(at, member, count) { #member, at, (U32)offsetof(Record, member), ValueKind::kObjects, 0, 0, count, &ConsoleTypeOf<MEMBER_TYPE(member)>, false },
#define BASE(at, Class) { "", at, (U32)((char*)static_cast<Class*>((Record*)0x1000) - (char*)0x1000), ValueKind::kObjects, 0, 0, 1, &ConsoleTypeOf<Class>, false },
#define PART(at, member) { #member, at, (U32)offsetof(Record, member), ValueKind::kPart, 0, 0, 1, 0, false },
#define VTABLE(at) { "", at, 0, ValueKind::kVtable, 4, 8, 1, 0, false },
#include "types_headers.h"
#include "console_types.inc"
