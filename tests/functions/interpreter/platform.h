// platform.h - the only place the runtime touches OS APIs besides the window shell (shell_aurora.cpp / Aurora / SDL).
// Targets: macOS, Linux, Android (POSIX paths), Windows (Win32 paths), iOS (POSIX paths; see notes). Nothing here generates code at run time.
//  * reserve_guest/release_guest : one contiguous lazily-committed block for the guest address space (mmap / VirtualAlloc).
//  * set_env                     : setenv / _putenv_s.
//  * pipe_open/pipe_close        : popen / _popen for the optional ffmpeg movie path; on iOS and Android there is no process spawning, movies need
//                                  an in-process decoder (libavcodec linked as a library) instead - see docs/port/portability.md.
#pragma once
#include <cerrno>
#include <cstddef>
#include <cstdio>
#include <cstdlib>
#include <string>
#ifdef _WIN32
#define NOMINMAX
#include <windows.h>
namespace platform {
inline void* reserve_guest(size_t n) { return VirtualAlloc(nullptr, n, MEM_RESERVE | MEM_COMMIT, PAGE_READWRITE); }   // committed lazily by the OS (zero pages)
inline void release_guest(void* p, size_t) { VirtualFree(p, 0, MEM_RELEASE); }
inline void set_env(const char* k, const char* v) { _putenv_s(k, v); }
inline FILE* pipe_open(const char* cmd, const char* mode) { return _popen(cmd, mode); }
inline void pipe_close(FILE* f) { _pclose(f); }
inline void make_dirs(const std::string& path) { std::string cur; for (size_t i = 0; i <= path.size(); i++) { if (i == path.size() || path[i] == '/' || path[i] == '\\') { if (!cur.empty()) CreateDirectoryA(cur.c_str(), nullptr); } if (i < path.size()) cur += path[i]; } }
}
#else
#include <fcntl.h>
#include <sys/file.h>
#include <sys/mman.h>
#include <sys/stat.h>
#include <unistd.h>
#ifdef __linux__
#include <malloc.h>
#elif defined(__APPLE__)
#include <cstdint>
extern "C" int _NSGetExecutablePath(char* buf, uint32_t* size);   // mach-o/dyld.h, whose names clash with the console's
#endif
namespace platform {
inline void* reserve_guest(size_t n) {
    void* p = mmap(nullptr, n, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANON
#ifdef MAP_NORESERVE
        | MAP_NORESERVE
#endif
        , -1, 0);
    return p == MAP_FAILED ? nullptr : p;
}
inline void release_guest(void* p, size_t n) { munmap(p, n); }
inline void set_env(const char* k, const char* v) { setenv(k, v, 1); }
inline FILE* pipe_open(const char* cmd, const char* mode) { return popen(cmd, mode); }
inline void pipe_close(FILE* f) { pclose(f); }
#ifdef __linux__
// keep freed memory: a frame allocates and frees megabytes (command stream, vertex array copies), and glibc would map and clear fresh pages for each block
inline void tune_malloc() {
#ifdef __GLIBC__
    mallopt(M_MMAP_THRESHOLD, 32 << 20); mallopt(M_TRIM_THRESHOLD, 512 << 20); mallopt(M_TOP_PAD, 64 << 20);
#endif
}
// the player's folder for the app's files of one kind (XDG base directories): var "XDG_DATA_HOME" with fallback ".local/share", and so on; "" without a home
inline std::string xdg_dir(const char* var, const char* fallback) {
    if (const char* x = getenv(var)) if (*x == '/') return std::string(x) + "/tak2";
    const char* home = getenv("HOME"); return home && *home ? std::string(home) + "/" + fallback + "/tak2" : "";
}
#endif
// the program's own file; "" where the system does not tell
inline std::string exe_path() {
    char b[4096]; b[0] = 0;
#if defined(__APPLE__)
    uint32_t n = sizeof b; if (_NSGetExecutablePath(b, &n) != 0) b[0] = 0;
#elif defined(__linux__)
    const ssize_t n = readlink("/proc/self/exe", b, sizeof b - 1); b[n > 0 ? n : 0] = 0;
#endif
    char* real = realpath(b, nullptr); const std::string p = real ? real : ""; free(real); return p;
}
// for app_start.h: the folder with the app's files ("": the program is not in an app, or a script starts it with options), and that of the player's saves and settings
#ifdef __APPLE__
inline std::string app_files() { const std::string p = exe_path(), in = ".app/Contents/"; const size_t i = p.rfind(in + "MacOS/"); return i == std::string::npos ? "" : p.substr(0, i) + in + "Resources"; }
inline std::string player_dir() { const char* home = getenv("HOME"); return home && *home ? std::string(home) + "/Library/Application Support/Tak2 Port" : ""; }
#else
inline std::string app_files() { return ""; }
inline std::string player_dir() { return ""; }
#endif
// false: another process has the file locked. The lock holds until this process ends
inline bool lock_file(const std::string& path) { const int fd = open(path.c_str(), O_RDWR | O_CREAT | O_CLOEXEC, 0644); return fd < 0 || flock(fd, LOCK_EX | LOCK_NB) == 0 || errno != EWOULDBLOCK; }
inline void make_dirs(const std::string& path) { std::string cur; for (size_t i = 0; i <= path.size(); i++) { if (i == path.size() || path[i] == '/') { if (!cur.empty()) mkdir(cur.c_str(), 0755); } if (i < path.size()) cur += path[i]; } }
}
#endif
