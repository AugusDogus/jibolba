#include "keys.h"
#include "sdk/pad.h"
#include <sstream>
#include <stdio.h>
#include <stdlib.h>

namespace {
struct Button { char letter; U16 mask; };
const Button kButtons[] = { { 'A', 0x100 }, { 'B', 0x200 }, { 'X', 0x400 }, { 'Y', 0x800 }, { 'Z', 0x10 }, { 'R', 0x20 }, { 'L', 0x40 }, { 'S', 0x1000 },
    { '<', 1 }, { '>', 2 }, { 'v', 4 }, { '^', 8 } };           // S is START, the last four the cross
}

bool Keys__Same(const Keys& a, const Keys& b) { return a.buttons == b.buttons && a.x == b.x && a.y == b.y; }

void Keys__Add(std::vector<Keys>& to, const Keys& more)
{
    if (!to.empty() && Keys__Same(to.back(), more)) to.back().count += more.count;
    else to.push_back(more);
}

std::string Keys__Text(const std::vector<Keys>& keys)
{
    std::string text;
    size_t line = 0;
    for (const Keys& k : keys) {
        std::string piece = std::to_string(k.count);
        if (k.buttons || k.x || k.y) piece += ":";
        for (const Button& b : kButtons) if (k.buttons & b.mask) piece += b.letter;
        if (k.x || k.y) piece += ":" + std::to_string(k.x) + ":" + std::to_string(k.y);
        if (text.size() > line) {
            if (text.size() + piece.size() - line > 150) { text += '\n'; line = text.size(); }
            else text += ' ';
        }
        text += piece;
    }
    return text;
}

bool Keys__Buttons(const std::string& letters, U16& buttons)
{
    buttons = 0;
    for (char c : letters) {
        U16 mask = 0;
        for (const Button& b : kButtons) if (b.letter == c) mask = b.mask;
        if (!mask) return false;
        buttons |= mask;
    }
    return true;
}

bool Keys__Parse(const std::string& text, std::vector<Keys>& to)
{
    std::istringstream in(text);
    std::string piece;
    while (in >> piece) {
        std::string part[4];
        int n = 0;
        for (char c : piece) { if (c == ':') { if (++n == 4) return false; } else part[n] += c; }
        char* end;
        long count = strtol(part[0].c_str(), &end, 10), x = 0, y = 0;
        if (part[0].empty() || *end || count <= 0 || n == 2) return false;
        Keys k = { (int)count, 0, 0, 0 };
        if (!Keys__Buttons(part[1], k.buttons)) return false;
        if (n == 3) {
            x = strtol(part[2].c_str(), &end, 10);
            if (part[2].empty() || *end || x < -128 || x > 127) return false;
            y = strtol(part[3].c_str(), &end, 10);
            if (part[3].empty() || *end || y < -128 || y > 127) return false;
        }
        k.x = x;
        k.y = y;
        Keys__Add(to, k);
    }
    return true;
}

void Keys__ToPad(const Keys& keys, PadState* pads)
{
    Pads__SetIdle(pads);
    pads[0].button = keys.buttons;
    pads[0].stickX = keys.x;
    pads[0].stickY = keys.y;
    if (keys.buttons & 0x40) pads[0].triggerL = 255;
    if (keys.buttons & 0x20) pads[0].triggerR = 255;
}
