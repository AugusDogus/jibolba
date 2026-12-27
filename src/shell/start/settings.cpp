#include "settings.h"
#include "platform.h"
#include <SDL3/SDL_filesystem.h>
#include <SDL3/SDL_iostream.h>
#include <SDL3/SDL_keyboard.h>
#include <SDL3/SDL_error.h>
#include <SDL3/SDL_stdinc.h>
#include <stdio.h>
#include <string.h>

namespace {
// ---- What a value may be ----
bool OneOf(const std::string& value, const char* words)     // "on|off"
{
    for (const char* p = words; ; p++) {
        const char* end = strchr(p, '|');
        size_t length = end ? (size_t)(end - p) : strlen(p);
        if (value.size() == length && !value.compare(0, length, p, length)) return true;
        if (!end) return false;
        p = end;
    }
}
// Only digits and a point: no system's own way to write numbers has a part in it.
bool ReadNumber(const std::string& text, double* number)
{
    double value = 0, place = 0;
    for (char c : text) {
        if (c == '.' && !place) { place = 1; continue; }
        if (c < '0' || c > '9') return false;
        if (place) value += (c - '0') * (place /= 10);
        else value = value * 10 + (c - '0');
    }
    *number = value;
    return !text.empty() && text != "." && text.size() < 16;
}
bool Between(const std::string& value, double least, double most)
{
    double number;
    return ReadNumber(value, &number) && number >= least - 1e-9 && number <= most + 1e-9;
}
bool ReadPair(const std::string& value, char between, int* first, int* second)
{
    size_t at = value.find(between);
    double a, b;
    if (at == std::string::npos || !ReadNumber(value.substr(0, at), &a) || !ReadNumber(value.substr(at + 1), &b)) return false;
    if (a < 1 || b < 1 || a > 32767 || b > 32767 || a != (int)a || b != (int)b) return false;
    *first = (int)a;
    *second = (int)b;
    return true;
}
bool OnOff(const std::string& v) { return OneOf(v, "on|off"); }
bool Strength(const std::string& v) { return v == "off" || Between(v, 0.01, 1); }
bool WindowSize(const std::string& v) { int w, h; return ReadPair(v, 'x', &w, &h) && w >= 640 && h >= 480; }
bool Shape(const std::string& v) { int w, h; return ReadPair(v, ':', &w, &h); }
bool Resolution(const std::string& v) { return v == "window" || Between(v, 1, 8); }
bool Colour(const std::string& v)
{
    size_t at = v.find(':');
    return v == "off" || (at != std::string::npos && OneOf(v.substr(0, at), "natural|vivid|warm") && Between(v.substr(at + 1), 0.01, 1));
}

// A key of the keyboard. The arrows, Escape, F9 and F11 keep their use, so that nobody can lock himself out of the menus.
bool KeyName(const std::string& v) { return !OneOf(v, "Up|Down|Left|Right|Escape|F9|F11") && SDL_GetScancodeFromName(v.c_str()) != SDL_SCANCODE_UNKNOWN; }

struct Row { const char* key; const char* standard; bool (*allowed)(const std::string&); const char* note; };
const Row kRows[] = {
    { "disc", "", [](const std::string&) { return true; }, "the disc image that you have picked; empty: the app looks beside itself, then asks" },
    { "fullscreen", "off", OnOff, "on, off" },
    { "window", "1280x960", WindowSize, "size of the window" },
    { "aspect", "4:3", Shape, "4:3 (original), 16:9, 16:10, 21:9: a wider view; the game's menus and texts stay in the middle" },
    { "resolution", "window", Resolution, "window: as many pixels as the window has; 1 to 8: that many times 640x480" },
    { "msaa", "4", [](const std::string& v) { return OneOf(v, "1|4"); }, "1, 4: smooth edges" },
    { "anisotropy", "16", [](const std::string& v) { return OneOf(v, "0|2|4|8|16"); }, "0 (original), 2, 4, 8, 16: sharp textures at flat angles" },
    { "graphics", "auto", [](const std::string& v) { return OneOf(v, "auto|d3d12|d3d11|vulkan|metal|opengles"); }, "auto; if there is trouble: d3d12, vulkan or d3d11 on Windows, vulkan or opengles on Linux" },
    { "framerate", "60", [](const std::string& v) { return OneOf(v, "30|60"); }, "30 (original), 60: a picture in between is computed for every picture of the game" },
    { "lighting", "pixel", [](const std::string& v) { return OneOf(v, "original|pixel"); }, "original, pixel" },
    { "specular", "off", OnOff, "on, off: highlights (only with lighting = pixel)" },
    { "occlusion", "0.6", Strength, "off, 0.1 to 1.0: darker corners" },
    { "bloom", "0.4", Strength, "off, 0.1 to 1.0: glow around bright places" },
    { "colour", "natural:0.6", Colour, "off, or natural, vivid, warm with a strength from 0.1 to 1.0" },
    { "sharpening", "0.3", Strength, "off, 0.1 to 1.0" },
    { "movies", "on", OnOff, "on, off" },
    { "sound", "stereo", [](const std::string& v) { return OneOf(v, "stereo|mono"); }, "stereo, mono" },
    { "keyboard", "1", [](const std::string& v) { return OneOf(v, "1|2|3|4"); }, "the player on the keyboard, together with that player's gamepad" },
    { "rumble", "0.5", Strength, "off, 0.1 to 1.0: how hard the controllers shake; the game's options have a switch for each player" },
    { "key_a", "Return", KeyName, "jump. These are the keys on a US keyboard, by their names in SDL" },
    { "key_b", "Backspace", KeyName, "use the weapon" },
    { "key_y", "C", KeyName, "throw" },
    { "key_x", "X", KeyName, "use" },
    { "key_l", "Q", KeyName, "juju" },
    { "key_r", "E", KeyName, "select a weapon" },
    { "key_z", "V", KeyName, "ready Jibolba" },
    { "key_start", "Space", KeyName, "pause" },
    { "key_walk_up", "W", KeyName, "the control stick" },
    { "key_walk_down", "S", KeyName, "" },
    { "key_walk_left", "A", KeyName, "" },
    { "key_walk_right", "D", KeyName, "" },
    { "key_look_up", "I", KeyName, "the C stick" },
    { "key_look_down", "K", KeyName, "" },
    { "key_look_left", "J", KeyName, "" },
    { "key_look_right", "L", KeyName, "" },
    { "show_fps", "off", OnOff, "on, off" },
};
const Row* Find(const std::string& key)
{
    for (const Row& row : kRows) if (key == row.key) return &row;
    return 0;
}

// ---- Lines ----
std::string Trim(const std::string& s)
{
    size_t first = s.find_first_not_of(" \t\r"), last = s.find_last_not_of(" \t\r");
    return first == std::string::npos ? "" : s.substr(first, last - first + 1);
}
// Where the comment behind a value begins. A path may contain #, but not after a space.
size_t CommentAt(const std::string& line)
{
    size_t from = line.find('=');
    if (from == std::string::npos) return from;
    for (size_t i = from + 1; i < line.size(); i++) if (line[i] == '#' && (line[i - 1] == ' ' || line[i - 1] == '\t')) return i;
    return std::string::npos;
}
bool Split(const std::string& line, std::string* key, std::string* value)
{
    std::string text = Trim(line);
    size_t equals = line.find('=');
    if (text.empty() || text[0] == '#' || equals == std::string::npos) return false;
    *key = Trim(line.substr(0, equals));
    size_t comment = CommentAt(line);
    *value = Trim(line.substr(equals + 1, comment == std::string::npos ? comment : comment - equals - 1));
    return !key->empty();
}
bool ReadLines(const std::string& path, std::vector<std::string>* lines)
{
    size_t size;
    char* data = (char*)SDL_LoadFile(path.c_str(), &size);
    if (!data) return false;
    std::string text(data, size), line;
    SDL_free(data);
    if (!text.compare(0, 3, "\xEF\xBB\xBF")) text.erase(0, 3);      // some editors put this in front
    for (char c : text) {
        if (c != '\n') { line += c; continue; }
        if (!line.empty() && line.back() == '\r') line.pop_back();
        lines->push_back(line);
        line.clear();
    }
    if (!line.empty()) lines->push_back(line);
    return true;
}
std::string Column(const std::string& text, const std::string& comment)
{
    if (comment.empty()) return text;
    std::string line = text;
    line.resize(line.size() + 1 > 24 ? line.size() + 1 : 24, ' ');
    return line + "# " + comment;
}
}

std::vector<std::string> Settings::Keys()
{
    std::vector<std::string> keys;
    for (const Row& row : kRows) keys.push_back(row.key);
    return keys;
}

bool Settings::IsAllowed(const std::string& key, const std::string& value)
{
    const Row* row = Find(key);
    if (!row || Trim(value) != value) return false;
    for (size_t i = 0; i < value.size(); i++) if ((unsigned char)value[i] < ' ' || (value[i] == '#' && (!i || value[i - 1] == ' '))) return false;    // could not be read again
    return row->allowed(value);
}

std::string Settings::Standard(const std::string& key) const
{
    for (const auto& own : platform::StandardSettings()) if (own.first == key) return own.second;
    const Row* row = Find(key);
    return row ? row->standard : "";
}

void Settings::Open(const std::string& file, const std::string& older)
{
    path = file;
    lines.clear();
    if (path.empty()) return;
    if (!SDL_GetPathInfo(path.c_str(), 0)) {
        lines = { "# Jibolba: settings. The game's own options change this file too. Delete it to get the standard values back.", "" };
        for (const Row& row : kRows) lines.push_back(Column(std::string(row.key) + " = " + Standard(row.key), row.note));
        std::vector<std::string> before;
        if (!older.empty() && ReadLines(older, &before)) {
            for (const std::string& line : before) {
                std::string key, value;
                if (Split(line, &key, &value) && IsAllowed(key, value)) Replace(key, value);
            }
            fprintf(stderr, "Settings: the values of %s were taken over.\n", older.c_str());
        }
        Write();
        return;
    }
    if (!ReadLines(path, &lines)) {
        fprintf(stderr, "Settings: %s cannot be read (%s). The game uses the standard values and leaves the file alone.\n", path.c_str(), SDL_GetError());
        path.clear();
        return;
    }
    for (const std::string& line : lines) {
        std::string key, value;
        if (!Split(line, &key, &value)) {
            if (!Trim(line).empty() && Trim(line)[0] != '#') fprintf(stderr, "Settings: the line \"%s\" is not understood and has no effect.\n", line.c_str());
        } else if (!IsAllowed(key, value)) {
            fprintf(stderr, Find(key) ? "Settings: \"%s = %s\" is not allowed, the standard value is used.\n" : "Settings: \"%s = %s\" is not known and has no effect.\n", key.c_str(), value.c_str());
        }
    }
}

std::string Settings::Get(const std::string& key) const
{
    for (const auto& own : forThisRun) if (own.first == key) return own.second;
    for (const std::string& line : lines) {
        std::string k, value;
        if (Split(line, &k, &value) && k == key && IsAllowed(key, value)) return value;
    }
    return Standard(key);
}

double Settings::Number(const std::string& key) const
{
    double number = 0;
    std::string value = Get(key);
    size_t at = value.find(':');
    return ReadNumber(at == std::string::npos ? value : value.substr(at + 1), &number) ? number : 0;
}

bool Settings::Size(const std::string& key, int* width, int* height) const
{
    std::string value = Get(key);
    return ReadPair(value, 'x', width, height) || ReadPair(value, ':', width, height);
}

// In place, with the comment in its column: the line that Get reads, else one with a value that is not allowed, else a new one.
void Settings::Replace(const std::string& key, const std::string& value)
{
    std::string* found = 0;
    for (std::string& line : lines) {
        std::string k, old;
        if (!Split(line, &k, &old) || k != key) continue;
        const bool counts = IsAllowed(key, old);
        if (counts || !found) found = &line;
        if (counts) break;
    }
    std::string changed = key + " = " + value;
    if (!found) { lines.push_back(changed); return; }
    size_t comment = CommentAt(*found);
    if (comment != std::string::npos) {
        changed.resize(changed.size() + 1 > comment ? changed.size() + 1 : comment, ' ');
        changed += found->substr(comment);
    }
    *found = changed;
}

bool Settings::Write() const
{
    // First beside the file, then in its place: a full disk or a crash never leaves half a file.
    const std::string next = path + ".new";
    std::string text;
    for (const std::string& line : lines) text += line + "\n";
    if (SDL_SaveFile(next.c_str(), text.data(), text.size()) && SDL_RenamePath(next.c_str(), path.c_str())) return true;
    fprintf(stderr, "Settings: %s cannot be written (%s). The file is as it was; the changed settings hold until the game ends.\n", path.c_str(), SDL_GetError());
    SDL_RemovePath(next.c_str());
    return false;
}

bool Settings::Set(const std::string& key, const std::string& value)
{
    if (!IsAllowed(key, value)) return false;
    std::erase_if(forThisRun, [&](const auto& own) { return own.first == key; });
    if (Get(key) != value) {
        Replace(key, value);
        if (!path.empty()) Write();
    }
    for (const auto& listener : listeners) listener(key, value);
    return true;
}

bool Settings::SetForThisRun(const std::string& key, const std::string& value)
{
    if (!IsAllowed(key, value)) return false;
    std::erase_if(forThisRun, [&](const auto& own) { return own.first == key; });
    forThisRun.push_back({ key, value });
    for (const auto& listener : listeners) listener(key, value);
    return true;
}

void Settings::OnChange(std::function<void(const std::string&, const std::string&)> function) { listeners.push_back(std::move(function)); }
