// Windows. The program has no console of its own; started from one it prints there with --verbose.
#define _WIN32_WINNT 0x0A00
#include "platform.h"
#include <SDL3/SDL_filesystem.h>
#include <SDL3/SDL_stdinc.h>
#include <signal.h>
#include <stdio.h>
#include <windows.h>
#include <shellapi.h>
#include <shlobj.h>

namespace {
std::wstring Wide(const std::string& text)
{
    std::wstring wide(MultiByteToWideChar(CP_UTF8, 0, text.data(), (int)text.size(), 0, 0), 0);
    MultiByteToWideChar(CP_UTF8, 0, text.data(), (int)text.size(), wide.data(), (int)wide.size());
    return wide;
}
std::string Narrow(const wchar_t* text)
{
    int length = (int)wcslen(text);
    std::string narrow(WideCharToMultiByte(CP_UTF8, 0, text, length, 0, 0, 0, 0), 0);
    WideCharToMultiByte(CP_UTF8, 0, text, length, narrow.data(), (int)narrow.size(), 0, 0);
    return narrow;
}
std::string Known(REFKNOWNFOLDERID id)
{
    wchar_t* path = 0;
    std::string folder;
    if (SUCCEEDED(SHGetKnownFolderPath(id, 0, 0, &path))) folder = Narrow(path);
    CoTaskMemFree(path);
    return folder.empty() ? "" : folder + "\\Jibolba";
}

wchar_t sSelf[4096];
std::wstring sCommand, sCrashCommand;

// Backslashes count only before a quotation mark (CommandLineToArgvW).
std::wstring CommandLine(const std::vector<std::string>& arguments)
{
    std::wstring line = L"\"" + std::wstring(sSelf) + L"\"";
    for (const std::string& argument : arguments) {
        line += L" \"";
        size_t slashes = 0;
        for (wchar_t c : Wide(argument)) {
            if (c == '"') line.append(slashes + 1, '\\');
            slashes = c == '\\' ? slashes + 1 : 0;
            line += c;
        }
        line.append(slashes, '\\');
        line += L"\"";
    }
    return line;
}

bool Start(std::wstring& command)
{
    STARTUPINFOW start = {};
    start.cb = sizeof(start);
    PROCESS_INFORMATION process = {};
    if (!CreateProcessW(sSelf, command.data(), 0, 0, FALSE, 0, 0, 0, &start, &process)) return false;
    AllowSetForegroundWindow(process.dwProcessId);
    CloseHandle(process.hThread);
    CloseHandle(process.hProcess);
    return true;
}

void Report(unsigned long code, void* address)
{
    static volatile LONG dying;
    if (InterlockedExchange(&dying, 1)) Sleep(INFINITE);        // another thread died first and is already here
    HMODULE module = 0;
    GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT, (LPCWSTR)address, &module);
    fprintf(stderr, "\nThe program has died: %08lX at %p, 0x%llx in its module\n", code, address, (unsigned long long)((char*)address - (char*)module));
    void* calls[48];
    const char* own = (const char*)GetModuleHandleW(0);
    for (int i = 0, count = CaptureStackBackTrace(0, 48, calls, 0); i < count; i++) fprintf(stderr, "  %p, jibolba + 0x%llx\n", calls[i], (unsigned long long)((char*)calls[i] - own));
    fflush(stderr);
    if (!sCrashCommand.empty()) Start(sCrashCommand);
    TerminateProcess(GetCurrentProcess(), 3);
}
LONG WINAPI OnException(EXCEPTION_POINTERS* e)
{
    Report(e->ExceptionRecord->ExceptionCode, e->ExceptionRecord->ExceptionAddress);
    return EXCEPTION_EXECUTE_HANDLER;
}
// The threads of the game are coroutines on the first thread, with stacks of their own. From there Windows does not find the way to OnException: it would end the
// program without a word. This one is asked first, for every exception, also for those that somebody handles; so it only takes the faults on such a stack.
DWORD sFirstThread;
ULONG_PTR sStackLow, sStackHigh;
LONG WINAPI OnGameException(EXCEPTION_POINTERS* e)
{
    ULONG_PTR here = (ULONG_PTR)__builtin_frame_address(0);
    if (GetCurrentThreadId() == sFirstThread && (here < sStackLow || here >= sStackHigh) && e->ExceptionRecord->ExceptionCode >> 28 == 0xC)
        Report(e->ExceptionRecord->ExceptionCode, e->ExceptionRecord->ExceptionAddress);
    return EXCEPTION_CONTINUE_SEARCH;
}
void OnAbort(int) { Report(0, __builtin_return_address(0)); }
}

namespace platform {
std::vector<std::string> Arguments(int, char**)         // what main gets has lost the letters that are not in the system's old character set
{
    int count = 0;
    std::vector<std::string> arguments;
    wchar_t** wide = CommandLineToArgvW(GetCommandLineW(), &count);
    for (int i = 1; i < count; i++) arguments.push_back(Narrow(wide[i]));
    LocalFree(wide);
    return arguments;
}

Folders PlayerFolders()
{
    const std::string roaming = Known(FOLDERID_RoamingAppData), local = Known(FOLDERID_LocalAppData);
    return { roaming, roaming, local.empty() ? "" : local + "\\cache", local };
}

std::vector<std::string> ImageFolders()
{
    std::vector<std::string> folders;
    if (const char* base = SDL_GetBasePath()) folders.push_back(base);
    return folders;
}

std::string OlderSettings() { return ""; }
std::string OlderCard() { return ""; }
std::string GoBeforeOthers() { return ""; }
std::vector<std::pair<std::string, std::string>> StandardSettings() { return {}; }

bool HasTerminal()
{
    DWORD mode;
    if (GetConsoleMode(GetStdHandle(STD_ERROR_HANDLE), &mode)) return true;
    if (GetFileType(GetStdHandle(STD_ERROR_HANDLE)) != FILE_TYPE_UNKNOWN || !AttachConsole(ATTACH_PARENT_PROCESS)) return false;
    return freopen("CONOUT$", "w", stdout) && freopen("CONOUT$", "w", stderr);
}

bool PrintInto(const std::string& file)
{
    if (!_wfreopen(Wide(file).c_str(), L"a", stdout) || !_wfreopen(Wide(file).c_str(), L"a", stderr)) return false;
    setvbuf(stdout, 0, _IONBF, 0);          // or a crash takes the last lines with it
    setvbuf(stderr, 0, _IONBF, 0);
    return true;
}

bool LockFile(const std::string& file)
{
    HANDLE handle = CreateFileW(Wide(file).c_str(), GENERIC_WRITE, 0, 0, OPEN_ALWAYS, FILE_ATTRIBUTE_NORMAL, 0);      // shared with nobody
    return handle != INVALID_HANDLE_VALUE || GetLastError() != ERROR_SHARING_VIOLATION;
}

double Load() { return -1; }
int ThisThread() { return -1; }
ThreadTimes TimesOf(int) { return {}; }

std::string TimeAndSystem()
{
    SYSTEMTIME t;
    GetLocalTime(&t);
    char text[128];
    OSVERSIONINFOW version = {};
    version.dwOSVersionInfoSize = sizeof(version);
    typedef LONG (WINAPI* GetVersion)(OSVERSIONINFOW*);         // the usual function tells old programs a wrong version
    if (GetVersion get = (GetVersion)(void*)GetProcAddress(GetModuleHandleW(L"ntdll.dll"), "RtlGetVersion")) get(&version);
    snprintf(text, sizeof(text), "%04d-%02d-%02d %02d:%02d:%02d, Windows %lu.%lu.%lu", t.wYear, t.wMonth, t.wDay, t.wHour, t.wMinute, t.wSecond,
        version.dwMajorVersion, version.dwMinorVersion, version.dwBuildNumber);
    return text;
}

void OnCrash(const std::vector<std::string>& arguments)
{
    GetModuleFileNameW(0, sSelf, sizeof(sSelf) / sizeof(*sSelf));
    if (!arguments.empty()) sCrashCommand = CommandLine(arguments);
    sFirstThread = GetCurrentThreadId();
    GetCurrentThreadStackLimits(&sStackLow, &sStackHigh);
    AddVectoredExceptionHandler(1, OnGameException);
    SetUnhandledExceptionFilter(OnException);
    signal(SIGABRT, OnAbort);
}

void StartAgain(const std::vector<std::string>& arguments)
{
    GetModuleFileNameW(0, sSelf, sizeof(sSelf) / sizeof(*sSelf));
    sCommand = CommandLine(arguments);
    if (Start(sCommand)) TerminateProcess(GetCurrentProcess(), 0);      // the lock ends with the program; the new one waits for it
}
}
