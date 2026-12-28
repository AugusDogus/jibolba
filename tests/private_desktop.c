/* Linked into every program of a developer's build with JIBOLBA_PRIVATE_DESKTOP (see CMakeLists.txt): in the session of the person at the computer a program finds
   no display, no sound device and no other program that would open a window for it (a file dialog, a file manager), however it was started. A hidden compositor with a runtime folder of its own (tests/shell/window.sh) works as always. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

__attribute__((constructor(101))) static void HideDesktop(void)
{
    const char* folder = getenv("XDG_RUNTIME_DIR");
    char own[40];
    snprintf(own, sizeof own, "/run/user/%u", (unsigned)getuid());
    if (folder && *folder && strncmp(folder, own, strlen(own)) != 0) return;
    unsetenv("DISPLAY");
    unsetenv("WAYLAND_DISPLAY");
    setenv("DBUS_SESSION_BUS_ADDRESS", "unix:path=/nonexistent", 1);
    setenv("SDL_AUDIO_DRIVER", "dummy", 0);
}
