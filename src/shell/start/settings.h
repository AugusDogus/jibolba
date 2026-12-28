#pragma once
// The player's settings: a text file with lines `key = value`, `#` begins a comment. The keys are those of the older, translated app. The table in settings.cpp
// has all of them, with the values that are allowed and the one they begin with; a new setting is a new row there.
// The game's own options change single values; everything else in the file, comments too, stays as the player wrote it.
#include <functional>
#include <string>
#include <vector>

class Settings {
public:
    // Reads the file, or makes it if there is none, with the values of the file `older` if that is there. "": only in memory. What cannot be read or is not
    // understood is said on stderr and counts as not written.
    void Open(const std::string& path, const std::string& older = "");

    std::string Get(const std::string& key) const;      // always an allowed value: that of the file, or the one it begins with
    bool IsOn(const std::string& key) const { return Get(key) == "on"; }
    double Number(const std::string& key) const;        // 0 for off
    bool Size(const std::string& key, int* width, int* height) const;     // of 960x720 or 16:9; false for a value that is none

    // Changes the value, writes the file and tells everybody who has asked. false: the key or the value is not allowed, nothing was changed.
    bool Set(const std::string& key, const std::string& value);
    bool SetForThisRun(const std::string& key, const std::string& value);     // the same without the file
    std::string Standard(const std::string& key) const; // the value it begins with, for "Default" in the menu
    void OnChange(std::function<void(const std::string& key, const std::string& value)> function);

    static bool IsAllowed(const std::string& key, const std::string& value);
    static std::vector<std::string> Keys();
    const std::string& Path() const { return path; }

private:
    bool Write() const;
    void Replace(const std::string& key, const std::string& value);
    std::string Line(const std::string& key) const;     // as a new file has it, with the comment
    bool ReplaceRetired();
    std::string path;
    std::vector<std::string> lines;
    std::vector<std::pair<std::string, std::string>> forThisRun;
    std::vector<std::function<void(const std::string&, const std::string&)>> listeners;
};
