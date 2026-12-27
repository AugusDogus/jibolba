#ifndef GAME_CHECK_H
#define GAME_CHECK_H
// Compile-time checks of recovered layouts: a wrong size or offset is a compile error. SIZE_CHECK and OFFSET_CHECK hold for the console, HOST_SIZE_CHECK
// and HOST_OFFSET_CHECK for the host too: records whose bytes are the same in both.
#if defined(__GNUC__) && __GNUC__ < 3 || defined(CHECK_LAYOUT)
#define SIZE_CHECK(T, n) typedef char T##_size_check[sizeof(T) == (n) ? 1 : -1]
#define OFFSET_CHECK(T, member, n) typedef char T##_##member##_offset_check[(unsigned)&((T*)0)->member == (n) ? 1 : -1]
#else
#define SIZE_CHECK(T, n) typedef char T##_size_check[1]
#define OFFSET_CHECK(T, member, n) typedef char T##_##member##_offset_check[1]
#endif
#define HOST_SIZE_CHECK(T, n) typedef char T##_size_check[sizeof(T) == (n) ? 1 : -1]
#if __GNUC__ >= 3
#define HOST_OFFSET_CHECK(T, member, n) typedef char T##_##member##_offset_check[__builtin_offsetof(T, member) == (n) ? 1 : -1]
#else
#define HOST_OFFSET_CHECK(T, member, n) OFFSET_CHECK(T, member, n)
#endif
#endif
