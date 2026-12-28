#pragma once
// The system's own window for picking a file, above that of the game, and its file manager. For the first thread, on the stack of the host. The game goes on
// meanwhile. Without a window (--headless) nothing is ever opened.
#include <string>

namespace file_dialog {
typedef void (*Answer)(const std::string& path, const std::string& problem);

void Start();                               // once, behind window::Open
// `answer` is called from window::Update, or at once. An empty path: the player has picked nothing, or, with a `problem`, this system has no such window.
// false: the one from before is still open, and its answer is still to come.
bool Pick(const char* kind, const char* endings, Answer answer);
void AnswerWith(const std::string& path);   // for tests: this is what the player picks from now on, and no window opens

bool ShowFolder(const std::string& path);   // false: the system cannot, or there is no window
}
