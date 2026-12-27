/* Linked into every program of a developer's build with JIBOLBA_PRIVATE_DESKTOP (see CMakeLists.txt): in the session of the person at the computer a program finds
   no display and no sound device, however it was started. A hidden compositor with a runtime folder of its own (tests/shell/window.sh) works as always. */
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
    setenv("SDL_AUDIO_DRIVER", "dummy", 0);
}
