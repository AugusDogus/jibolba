// Which addresses belong to the program itself, asked of the system's loader.
#include "cell.h"
#if defined(_WIN32)
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
bool Program__Owns(const void* address)
{
    HMODULE module;
    return GetModuleHandleExA(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT, (LPCSTR)address, &module) != 0;
}
#elif __has_include(<dlfcn.h>)
#include <dlfcn.h>
bool Program__Owns(const void* address)
{
    Dl_info info;
    return dladdr(address, &info) != 0;
}
#else
bool Program__Owns(const void*) { return true; }
#endif
