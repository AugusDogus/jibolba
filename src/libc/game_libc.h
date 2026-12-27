#pragma once
// Forced into every unit of the game (-include, behind port/game_new.h): the functions of the C library whose results decide how the game runs, or
// what it writes, are the console's here. The host's would give another last digit, read "0,5" in some languages, or take a long for 64 bits.
// They have names of their own, so that SDL, the graphics library and the C++ library keep the host's, and so that the compiler cannot compute them
// itself or make another function of them (powf(2, x) became exp2f, sinf(0.5f) a number from the maths library of the computer that compiles).
// sqrtf and fabsf stay the compiler's: every system rounds them alike.
#include "port/types.h"
#ifdef __cplusplus
extern "C" {
#endif
// console_math.cpp
float Game__Sinf(float x);
float Game__Cosf(float x);
float Game__Tanf(float x);
float Game__Asinf(float x);
float Game__Acosf(float x);
float Game__Atanf(float x);
float Game__Atan2f(float y, float x);
float Game__Expf(float x);
float Game__Logf(float x);
float Game__Log10f(float x);
float Game__Powf(float x, float y);
float Game__Fmodf(float x, float y);
float Game__Floorf(float x);
float Game__Ceilf(float x);
// console_text.cpp
int Game__Sprintf(char* to, const char* format, ...);
int Game__Vsprintf(char* to, const char* format, va_list args);
int Game__Snprintf(char* to, size_t size, const char* format, ...);
int Game__Vsnprintf(char* to, size_t size, const char* format, va_list args);
int Game__Sscanf(const char* text, const char* format, ...);
double Game__Atof(const char* text);
int Game__Atoi(const char* text);
int Game__Strcasecmp(const char* a, const char* b);
int Game__Strncasecmp(const char* a, const char* b, size_t count);
void Game__Strlwr(char* text);
// qsort.c of newlib, compiled under this name: it leaves equal elements in the console's order
void Game__Qsort(void* items, size_t count, size_t size, int (*compare)(const void*, const void*));
#ifdef __cplusplus
}
#endif
#ifdef PORT_GAME_NEW_H               // only in the units of the game
#define sinf Game__Sinf
#define cosf Game__Cosf
#define tanf Game__Tanf
#define asinf Game__Asinf
#define acosf Game__Acosf
#define atanf Game__Atanf
#define atan2f Game__Atan2f
#define expf Game__Expf
#define logf Game__Logf
#define log10f Game__Log10f
#define powf Game__Powf
#define fmodf Game__Fmodf
#define floorf Game__Floorf
#define ceilf Game__Ceilf
#define sprintf Game__Sprintf
#define vsprintf Game__Vsprintf
#define snprintf Game__Snprintf
#define vsnprintf Game__Vsnprintf
#define sscanf Game__Sscanf
#define atof Game__Atof
#define atoi Game__Atoi
#define strcasecmp Game__Strcasecmp
#define strncasecmp Game__Strncasecmp
#define strlwr Game__Strlwr
#define qsort Game__Qsort
#endif
