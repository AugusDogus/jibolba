#include "button_pictures.h"
#include "port/sdk.h"
#include <ctype.h>
#include <math.h>
#include <map>
#include <vector>

using namespace hints;

namespace {
struct Colour { float r, g, b; };
struct Point { float x, y; };
struct Box { float left, top, right, bottom; };

const Colour kOutline = { 0.10f, 0.08f, 0.07f }, kWhite = { 1, 1, 1 }, kDark = { 0.20f, 0.21f, 0.25f };

// ---- Canvas ----

// The picture is a square from 0 to 1, y down. A shape is a function that gives the distance to its edge, negative inside.
struct Canvas {
    static constexpr int kSize = 128;
    struct Texel { float r, g, b, a; };
    std::vector<Texel> texels;

    // Clear texels have the colour of the outline, so that a filter finds nothing else at the edge.
    Canvas() : texels(kSize * kSize, Texel { kOutline.r, kOutline.g, kOutline.b, 0 }) {}

    template <class Shape> void Fill(const Colour& top, const Colour& bottom, const Shape& shape)
    {
        for (int y = 0; y < kSize; y++) for (int x = 0; x < kSize; x++) {
            const float px = (x + 0.5f) / kSize, py = (y + 0.5f) / kSize;
            const float cover = fminf(fmaxf(0.5f - shape(px, py) * kSize, 0), 1);
            if (cover == 0) continue;
            Texel& t = texels[y * kSize + x];
            t.r += (top.r + (bottom.r - top.r) * py - t.r) * cover;
            t.g += (top.g + (bottom.g - top.g) * py - t.g) * cover;
            t.b += (top.b + (bottom.b - top.b) * py - t.b) * cover;
            t.a += (1 - t.a) * cover;
        }
    }
    template <class Shape> void Fill(const Colour& colour, const Shape& shape) { Fill(colour, colour, shape); }
};

auto Rounded(const Box& b, float radius)
{
    return [=](float x, float y) {
        const float dx = fmaxf(b.left + radius - x, x - (b.right - radius)), dy = fmaxf(b.top + radius - y, y - (b.bottom - radius));
        return hypotf(fmaxf(dx, 0), fmaxf(dy, 0)) + fminf(fmaxf(dx, dy), 0) - radius;
    };
}
auto Circle(float x0, float y0, float radius) { return [=](float x, float y) { return hypotf(x - x0, y - y0) - radius; }; }

// ---- Letters ----

// Lines through points of a field of 4 by 6: "06 00 46" goes from the lower left corner to the upper left one and on to the lower right one; / begins another line.
const char* Lines(char c)
{
    static const char* const kLetters[26] = { "06 01 10 30 41 46/03 43", "06 00 30 41 42 33 03/33 44 45 36 06", "41 30 10 01 05 16 36 45", "00 30 41 45 36 06 00", "40 00 06 46/03 33",
        "40 00 06/03 33", "41 30 10 01 05 16 36 45 43 23", "00 06/40 46/03 43", "10 30/20 26/16 36", "40 45 36 16 05", "00 06/40 03 46", "00 06 46", "06 00 23 40 46", "06 00 46 40",
        "10 30 41 45 36 16 05 01 10", "06 00 30 41 42 33 03", "10 30 41 45 36 16 05 01 10/24 46", "06 00 30 41 42 33 03/23 46", "41 30 10 01 02 13 33 44 45 36 16 05", "00 40/20 26",
        "00 05 16 36 45 40", "00 26 40", "00 16 23 36 40", "00 46/40 06", "00 23 40/23 26", "00 40 06 46" };
    static const char* const kDigits[10] = { "10 30 41 45 36 16 05 01 10/32 14", "11 20 26/16 36", "01 10 30 41 42 06 46", "01 10 30 41 42 33 44 45 36 16 05/13 33", "36 30 04 44",
        "40 00 03 33 44 45 36 06", "41 30 10 01 05 16 36 45 44 33 03", "00 40 16", "13 02 01 10 30 41 42 33 13 04 05 16 36 45 44 33", "43 13 02 01 10 30 41 45 36 16 05" };
    static const struct { char sign; const char* lines; } kSigns[] = { { '-', "13 33" }, { '=', "02 42/04 44" }, { '+', "21 25/03 43" }, { '*', "21 25/02 44/42 04" }, { '/', "40 06" },
        { '\\', "00 46" }, { '[', "30 10 16 36" }, { ']', "10 30 36 16" }, { '(', "30 11 15 36" }, { ')', "10 31 35 16" }, { ';', "22 22/25 17" }, { ':', "22 22/25 25" }, { '\'', "20 22" },
        { '`', "10 21" }, { ',', "25 17" }, { '.', "26 26" }, { '#', "10 16/30 36/02 42/04 44" }, { '<', "41 03 45" }, { '>', "01 43 05" }, { '!', "20 24/26 26" },
        { '"', "10 12/30 32" }, { '$', "41 30 10 01 02 13 33 44 45 36 16 05/20 26" }, { '&', "46 11 20 31 04 15 26 44" }, { '^', "02 20 42" }, { '_', "06 46" }, { '~', "03 12 33 42" } };
    c = (char)toupper((unsigned char)c);
    if (c >= 'A' && c <= 'Z') return kLetters[c - 'A'];
    if (c >= '0' && c <= '9') return kDigits[c - '0'];
    for (const auto& s : kSigns) if (s.sign == c) return s.lines;
    return 0;
}
const char kArrowUp[] = "26 20/02 20 42", kArrowDown[] = "20 26/04 26 44", kArrowLeft[] = "43 03/21 03 25", kArrowRight[] = "03 43/21 43 25", kReturn[] = "41 44 04/22 04 26";

// The lines in a box, `thick` wide.
void Draw(Canvas& canvas, const char* lines, const Box& box, float thick, const Colour& colour)
{
    struct Line { Point a, b; };
    std::vector<Line> all;
    const float w = (box.right - box.left - thick) / 4, h = (box.bottom - box.top - thick) / 6;
    Point last = {};
    bool begins = true;
    for (const char* p = lines; *p;) {
        if (*p == ' ') { p++; continue; }
        if (*p == '/') { p++; begins = true; continue; }
        const Point at = { box.left + thick / 2 + (p[0] - '0') * w, box.top + thick / 2 + (p[1] - '0') * h };
        if (!begins) all.push_back({ last, at });
        last = at;
        begins = false;
        p += 2;
    }
    canvas.Fill(colour, [&](float x, float y) {
        float nearest = 1;
        for (const Line& l : all) {
            const float dx = l.b.x - l.a.x, dy = l.b.y - l.a.y, length = dx * dx + dy * dy;
            const float t = length > 0 ? fminf(fmaxf(((x - l.a.x) * dx + (y - l.a.y) * dy) / length, 0), 1) : 0;
            nearest = fminf(nearest, hypotf(x - l.a.x - t * dx, y - l.a.y - t * dy));
        }
        return nearest - thick / 2;
    });
}

// Words below each other, as large as the box allows. The letters are not wider than they should be, but narrow if there are many.
void Write(Canvas& canvas, const std::vector<std::string>& words, const Box& box, const Colour& colour)
{
    size_t longest = 1;
    for (const std::string& w : words) longest = w.size() > longest ? w.size() : longest;
    const float gap = 0.28f;                                            // between letters, of their width; between lines, of their height
    const float width = box.right - box.left, height = box.bottom - box.top;
    float high = height / (words.size() + gap * (words.size() - 1)), wide = width / (longest + gap * (longest - 1));
    if (wide > high * 0.72f) wide = high * 0.72f;
    if (high > wide * 2.1f) high = wide * 2.1f;
    const float thick = fminf(wide * 0.24f, high * 0.17f), step = high * (1 + gap);
    float y = (box.top + box.bottom - high - step * (words.size() - 1)) / 2;
    for (const std::string& w : words) {
        float x = (box.left + box.right - wide * (w.size() + gap * (w.size() - 1))) / 2;
        for (char c : w) {
            if (const char* lines = Lines(c)) Draw(canvas, lines, { x, y, x + wide, y + high }, thick, colour);
            x += wide * (1 + gap);
        }
        y += step;
    }
}

bool CanWrite(const std::string& text)
{
    for (char c : text) if (c != ' ' && !Lines(c)) return false;
    return !text.empty();
}

// ---- Keys and buttons ----

// "Right Shift" and "PageUp" have two words. Two names of SDL do not show theirs. Of the keys that are there twice, everybody means the left one.
std::vector<std::string> Words(const std::string& name)
{
    for (const char* twice : { "Shift", "Ctrl", "Alt" }) if (name == std::string("Left ") + twice) return { twice };
    if (name == "Backspace") return { "Back", "Space" };
    if (name == "Escape") return { "Esc" };
    if (name == "Numlock") return { "Num", "Lock" };
    std::vector<std::string> words(1);
    for (size_t i = 0; i < name.size(); i++) {
        if (name[i] == ' ' || (i && isupper((unsigned char)name[i]) && islower((unsigned char)name[i - 1]))) words.emplace_back();
        if (name[i] != ' ') words.back() += name[i];
    }
    return words;
}

void DrawKey(Canvas& canvas, const std::string& name, const Box& b)
{
    const Colour kSide = { 0.55f, 0.52f, 0.47f }, kFace = { 0.98f, 0.96f, 0.90f }, kFaceBelow = { 0.86f, 0.83f, 0.76f }, kInk = { 0.13f, 0.11f, 0.10f };
    const float size = b.right - b.left, edge = size * 0.035f + 0.01f, side = size * 0.09f;
    canvas.Fill(kOutline, Rounded(b, size * 0.18f));
    canvas.Fill(kSide, Rounded({ b.left + edge, b.top + edge, b.right - edge, b.bottom - edge }, size * 0.15f));
    const Box face = { b.left + edge, b.top + edge, b.right - edge, b.bottom - edge - side };
    canvas.Fill(kFace, kFaceBelow, Rounded(face, size * 0.15f));
    const float in = size * 0.09f;
    const Box inner = { face.left + in, face.top + in, face.right - in, face.bottom - in };
    const float width = inner.right - inner.left, height = inner.bottom - inner.top;
    static const struct { const char* name; const char* lines; } kArrows[] = { { "Up", kArrowUp }, { "Down", kArrowDown }, { "Left", kArrowLeft }, { "Right", kArrowRight } };
    for (const auto& a : kArrows) if (name == a.name) {
        Draw(canvas, a.lines, { inner.left + width * 0.12f, inner.top + height * 0.06f, inner.right - width * 0.12f, inner.bottom - height * 0.06f }, size * 0.10f, kInk);
        return;
    }
    if (name == "Return") {
        Draw(canvas, kReturn, { inner.left + width * 0.16f, inner.top, inner.right - width * 0.16f, inner.top + height * 0.52f }, size * 0.075f, kInk);
        Write(canvas, { "Enter" }, { inner.left, inner.top + height * 0.62f, inner.right, inner.bottom }, kInk);
        return;
    }
    const std::vector<std::string> words = Words(name);
    const float less = name.size() == 1 ? height * 0.10f : 0;
    Write(canvas, words, { inner.left, inner.top + less, inner.right, inner.bottom - less }, kInk);
}

// ---- Mouse ----

const Colour kMarked = { 0.96f, 0.45f, 0.08f }, kMarkedBelow = { 0.80f, 0.27f, 0.04f };

// A mouse from above, with what is to be pressed in another colour: a button, or the wheel with an arrow. "Mouse" itself has arrows around it: move it.
bool DrawMouse(Canvas& canvas, const std::string& name)
{
    if (name.compare(0, 5, "Mouse") && name.compare(0, 5, "Wheel")) return false;
    const Colour kFace = { 0.98f, 0.96f, 0.90f }, kFaceBelow = { 0.80f, 0.77f, 0.70f };
    const bool moves = name == "Mouse", turns = name == "Wheel Up" || name == "Wheel Down", isSide = name == "Mouse 4" || name == "Mouse 5";
    const float middle = turns ? 0.34f : isSide ? 0.60f : 0.5f, half = moves ? 0.19f : 0.31f, top = moves ? 0.22f : 0.03f, bottom = moves ? 0.78f : 0.97f;
    const float edge = moves ? 0.035f : 0.045f, line = moves ? 0.030f : 0.040f, split = top + (bottom - top) * 0.42f;
    const Box body = { middle - half, top, middle + half, bottom };
    const auto outer = Rounded(body, half), inner = Rounded({ body.left + edge, body.top + edge, body.right - edge, body.bottom - edge }, half - edge);
    if (isSide) {                       // the two under the thumb, 5 in front of 4
        for (const bool front : { true, false }) {
            const bool marked = front == (name == "Mouse 5");
            const float y = front ? 0.36f : 0.60f;
            canvas.Fill(kOutline, Rounded({ body.left - 0.14f, y, body.left + 0.10f, y + 0.23f }, 0.06f));
            canvas.Fill(marked ? kMarked : kFace, marked ? kMarkedBelow : kFaceBelow, Rounded({ body.left - 0.14f + edge, y + edge, body.left + 0.10f, y + 0.23f - edge }, 0.04f));
        }
    }
    canvas.Fill(kOutline, outer);
    canvas.Fill(kFace, kFaceBelow, inner);
    const auto part = [&](float left, float right) { return [=](float x, float y) { return fmaxf(inner(x, y), fmaxf(fmaxf(left - x, x - right), y - split)); }; };
    if (name == "Mouse Left") canvas.Fill(kMarked, kMarkedBelow, part(0, middle));
    if (name == "Mouse Right") canvas.Fill(kMarked, kMarkedBelow, part(middle, 1));
    canvas.Fill(kOutline, [=](float x, float y) { return fmaxf(inner(x, y), fabsf(y - split) - line / 2); });
    canvas.Fill(kOutline, [=](float x, float y) { return fmaxf(inner(x, y), fmaxf(fabsf(x - middle) - line / 2, y - split)); });
    const bool markedWheel = turns || name == "Mouse Middle";
    const float wide = moves ? 0.045f : markedWheel ? 0.105f : 0.075f, from = top + (bottom - top) * 0.10f, to = split - (bottom - top) * 0.05f;
    canvas.Fill(kOutline, Rounded({ middle - wide, from, middle + wide, to }, wide));
    canvas.Fill(markedWheel ? kMarked : kFaceBelow, markedWheel ? kMarkedBelow : kFaceBelow,
        Rounded({ middle - wide + line, from + line, middle + wide - line, to - line }, wide - line));
    const auto arrow = [&](const char* lines, const Box& box) {
        const float thick = turns ? 0.11f : 0.075f, around = turns ? 0.05f : 0.035f;
        Draw(canvas, lines, { box.left - around, box.top - around, box.right + around, box.bottom + around }, thick + 2 * around, kOutline);
        Draw(canvas, lines, box, thick, turns ? kMarked : kWhite);
    };
    if (turns) arrow(name == "Wheel Up" ? kArrowUp : kArrowDown, { 0.72f, 0.12f, 0.95f, 0.60f });
    if (moves) {                        // only the heads of arrows, or they would be too thin
        arrow("03 20 43", { 0.37f, 0.045f, 0.63f, 0.235f });
        arrow("03 26 43", { 0.37f, 0.765f, 0.63f, 0.955f });
        arrow("30 03 36", { 0.045f, 0.37f, 0.235f, 0.63f });
        arrow("10 43 16", { 0.765f, 0.37f, 0.955f, 0.63f });
    }
    return true;
}

Colour Mix(const Colour& a, const Colour& b, float t) { return { a.r + (b.r - a.r) * t, a.g + (b.g - a.g) * t, a.b + (b.b - a.b) * t }; }

void DrawRound(Canvas& canvas, const Colour& colour)
{
    canvas.Fill(kOutline, Circle(0.5f, 0.5f, 0.47f));
    canvas.Fill(Mix(colour, kWhite, 0.35f), Mix(colour, kOutline, 0.35f), Circle(0.5f, 0.5f, 0.42f));
}

// The four signs of a PlayStation's controller, in their colours.
bool DrawSign(Canvas& canvas, const std::string& name)
{
    const Colour kBlue = { 0.55f, 0.70f, 0.98f }, kRed = { 1.0f, 0.42f, 0.42f }, kPink = { 0.98f, 0.58f, 0.80f }, kGreen = { 0.36f, 0.88f, 0.70f };
    const float thick = 0.085f;
    if (name != "Cross" && name != "Circle" && name != "Square" && name != "Triangle") return false;
    DrawRound(canvas, kDark);
    if (name == "Cross") Draw(canvas, "00 46/40 06", { 0.28f, 0.28f, 0.72f, 0.72f }, thick, kBlue);
    else if (name == "Square") Draw(canvas, "00 40 46 06 00", { 0.29f, 0.29f, 0.71f, 0.71f }, thick, kPink);
    else if (name == "Triangle") Draw(canvas, "20 46 06 20", { 0.24f, 0.22f, 0.76f, 0.68f }, thick, kGreen);
    else canvas.Fill(kRed, [=](float x, float y) { return fabsf(hypotf(x - 0.5f, y - 0.5f) - 0.2f) - thick / 2; });
    return true;
}

// A trigger is high, a bumper flat.
void DrawShoulder(Canvas& canvas, const std::string& text, bool isTrigger)
{
    const Box b = isTrigger ? Box { 0.05f, 0.08f, 0.95f, 0.92f } : Box { 0.02f, 0.21f, 0.98f, 0.79f };
    const float edge = 0.045f, radius = isTrigger ? 0.26f : 0.2f, in = 0.15f;
    canvas.Fill(kOutline, Rounded(b, radius));
    canvas.Fill(Mix(kDark, kWhite, 0.3f), kDark, Rounded({ b.left + edge, b.top + edge, b.right - edge, b.bottom - edge }, radius - edge));
    Write(canvas, { text }, { b.left + in, b.top + in, b.right - in, b.bottom - in }, kWhite);
}

bool DrawButton(Canvas& canvas, Family family, const std::string& name)
{
    static const struct { const char* name; const char* text; bool isTrigger; } kShoulders[] = { { "Left Trigger", "LT", true }, { "Right Trigger", "RT", true }, { "Left Bumper", "LB" },
        { "Right Bumper", "RB" }, { "L1", "L1" }, { "R1", "R1" }, { "L2", "L2", true }, { "R2", "R2", true }, { "L", "L" }, { "R", "R" }, { "ZL", "ZL", true }, { "ZR", "ZR", true } };
    for (const auto& s : kShoulders) if (name == s.name) { DrawShoulder(canvas, s.text, s.isTrigger); return true; }
    if (DrawSign(canvas, name)) return true;
    if (name.size() != 1) return false;
    static const struct { char letter; Colour colour; } kXboxColours[] = { { 'A', { 0.25f, 0.62f, 0.18f } }, { 'B', { 0.80f, 0.16f, 0.14f } }, { 'X', { 0.14f, 0.38f, 0.80f } }, { 'Y', { 0.88f, 0.62f, 0.06f } } };
    Colour colour = kDark;
    if (family == kXbox) for (const auto& c : kXboxColours) if (c.letter == name[0]) colour = c.colour;
    DrawRound(canvas, colour);
    Write(canvas, { name }, { 0.25f, 0.23f, 0.75f, 0.77f }, kWhite);
    return true;
}

// ---- Pictures for the game ----

struct Made {
    HostPicture picture;
    std::vector<unsigned char> pixels, mask;
};

// Each level has the mean of four texels of the one before; clear texels do not count for the colour.
void Finish(std::vector<Canvas::Texel> level, int width, int height, Made* made)
{
    made->picture = { width, height, 0, 0, 0 };
    made->pixels.reserve(level.size() * 6);
    made->mask.reserve(level.size() * 6);
    const auto byte = [](float part) { return (unsigned char)(part * 255 + 0.5f); };
    for (;; width /= 2, height /= 2) {
        for (const Canvas::Texel& t : level) {
            const unsigned char dot[] = { byte(t.r), byte(t.g), byte(t.b), byte(t.a) };
            made->pixels.insert(made->pixels.end(), dot, dot + 4);
            made->mask.insert(made->mask.end(), 4, dot[3]);
        }
        made->picture.levels++;
        if (width == 1 || height == 1) break;
        std::vector<Canvas::Texel> next;
        next.reserve(level.size() / 4);
        for (int y = 0; y < height; y += 2) for (int x = 0; x < width; x += 2) {
            const Canvas::Texel* four[] = { &level[y * width + x], &level[y * width + x + 1], &level[(y + 1) * width + x], &level[(y + 1) * width + x + 1] };
            Canvas::Texel sum = {};
            for (const Canvas::Texel* t : four) { sum.r += t->r * t->a; sum.g += t->g * t->a; sum.b += t->b * t->a; sum.a += t->a; }
            if (sum.a > 0) next.push_back({ sum.r / sum.a, sum.g / sum.a, sum.b / sum.a, sum.a / 4 });
            else next.push_back({ kOutline.r, kOutline.g, kOutline.b, 0 });
        }
        level = std::move(next);
    }
    made->picture.pixels = made->pixels.data();
    made->picture.mask = made->mask.data();
}
void Finish(Canvas& canvas, Made* made) { Finish(std::move(canvas.texels), Canvas::kSize, Canvas::kSize, made); }

std::map<std::string, Made> sMade;          // by family and names; an entry without pixels: there is no picture

// ---- The sign that Jibolba has a hint ----

// The colour between the dots of a picture, as the graphics card finds it
template <class Dot> Canvas::Texel Between(float x, float y, int width, int height, const Dot& dot)
{
    x = fminf(fmaxf(x - 0.5f, 0), (float)(width - 1));
    y = fminf(fmaxf(y - 0.5f, 0), (float)(height - 1));
    const int x0 = (int)x, y0 = (int)y, x1 = x0 + (x0 < width - 1), y1 = y0 + (y0 < height - 1);
    const Canvas::Texel a = dot(x0, y0), b = dot(x1, y0), c = dot(x0, y1), d = dot(x1, y1);
    const float right = x - x0, down = y - y0;
    const auto mix = [=](float a, float b, float c, float d) { return (a + (b - a) * right) * (1 - down) + (c + (d - c) * right) * down; };
    return { mix(a.r, b.r, c.r, d.r), mix(a.g, b.g, c.g, d.g), mix(a.b, b.b, c.b, d.b), mix(a.a, b.a, c.a, d.a) };
}

// The console's picture has his face, an arrow and a stone, with the X button painted on the stone. Places are in its dots.
namespace sign {
constexpr int kWidth = 128, kHeight = 64;
constexpr int kFiner = 4;                               // so many texels of ours for a dot

// The painted button with its dark edge: a thick line with a bend
bool IsButton(int x, int y)
{
    static const Point kLine[] = { { 93.5f, 20 }, { 98, 34 }, { 98.5f, 46 } };
    const float kHalf = 12.5f;
    for (int i = 0; i < 2; i++) {
        const Point a = kLine[i], b = kLine[i + 1];
        const float dx = b.x - a.x, dy = b.y - a.y, t = fminf(fmaxf(((x - a.x) * dx + (y - a.y) * dy) / (dx * dx + dy * dy), 0), 1);
        if (hypotf(x - a.x - t * dx, y - a.y - t * dy) < kHalf) return true;
    }
    return false;
}

// The console's picture without the button, in our texels
std::vector<Canvas::Texel> Empty(const unsigned char* tiles)
{
    std::vector<Canvas::Texel> dots(kWidth * kHeight), all;
    std::vector<int> button;
    for (int y = 0; y < kHeight; y++) for (int x = 0; x < kWidth; x++) {
        // The graphics chip has tiles of 4 by 4 dots: first alpha and red of all, then green and blue.
        const unsigned char* dot = tiles + (y / 4 * (kWidth / 4) + x / 4) * 64 + (y % 4 * 4 + x % 4) * 2;
        dots[y * kWidth + x] = { dot[1] / 255.0f, dot[32] / 255.0f, dot[33] / 255.0f, dot[0] / 255.0f };
        if (IsButton(x, y)) button.push_back(y * kWidth + x);
    }
    // The stone goes on where the button was: each dot becomes the mean of its four neighbours, until nothing changes any more.
    for (int round = 0; round < 400; round++) for (int at : button) {
        const Canvas::Texel &l = dots[at - 1], &r = dots[at + 1], &u = dots[at - kWidth], &d = dots[at + kWidth];
        dots[at] = { (l.r + r.r + u.r + d.r) / 4, (l.g + r.g + u.g + d.g) / 4, (l.b + r.b + u.b + d.b) / 4, 1 };
    }
    for (int j = 0; j < kHeight * kFiner; j++) for (int i = 0; i < kWidth * kFiner; i++)
        all.push_back(Between((i + 0.5f) / kFiner, (j + 0.5f) / kFiner, kWidth, kHeight, [&](int x, int y) { return dots[y * kWidth + x]; }));
    return all;
}

void Paint(std::vector<Canvas::Texel>& texels, const HostPicture& button)
{
    const float kLeft = 74.5f, kTop = 9, kSide = 46, kEdge = 1.8f;
    const Colour kEdgeColour = { 0.19f, 0.07f, 0.10f };         // that of the lines around the face
    static const Point kAround[] = { { 1, 0 }, { 0.7f, 0.7f }, { 0, 1 }, { -0.7f, 0.7f }, { -1, 0 }, { -0.7f, -0.7f }, { 0, -1 }, { 0.7f, -0.7f } };
    const unsigned char* pixels = (const unsigned char*)button.pixels;
    const auto buttonAt = [&](float x, float y) {
        x = (x - kLeft) / kSide;
        y = (y - kTop) / kSide;
        if (x < 0 || y < 0 || x > 1 || y > 1) return Canvas::Texel {};
        return Between(x * button.width, y * button.height, button.width, button.height, [&](int i, int j) {
            const unsigned char* p = pixels + (j * button.width + i) * 4;
            return Canvas::Texel { p[0] / 255.0f, p[1] / 255.0f, p[2] / 255.0f, p[3] / 255.0f };
        });
    };
    for (int j = (int)((kTop - kEdge) * kFiner); j < (kTop + kSide + kEdge) * kFiner; j++) for (int i = (int)((kLeft - kEdge) * kFiner); i < (kLeft + kSide + kEdge) * kFiner; i++) {
        const float x = (i + 0.5f) / kFiner, y = (j + 0.5f) / kFiner;
        Canvas::Texel& t = texels[j * kWidth * kFiner + i];
        const auto cover = [&](const Colour& c, float part) { t = { t.r + (c.r - t.r) * part, t.g + (c.g - t.g) * part, t.b + (c.b - t.b) * part, t.a + (1 - t.a) * part }; };
        float edge = 0;
        for (const Point& p : kAround) edge = fmaxf(edge, buttonAt(x + p.x * kEdge, y + p.y * kEdge).a);
        cover(kEdgeColour, edge);
        const Canvas::Texel b = buttonAt(x, y);
        cover({ b.r, b.g, b.b }, b.a);
    }
}
}

std::map<const HostPicture*, Made> sSigns;          // by the picture of the button on it
}

namespace hints {
const HostPicture* PictureOf(Family family, const std::string& name)
{
    const auto [at, isNew] = sMade.try_emplace(std::to_string(family) + name);
    Made& made = at->second;
    if (isNew) {
        Canvas canvas;
        bool drawn = false;
        if (family == kKeyboard) {
            drawn = DrawMouse(canvas, name);
            if (!drawn && (drawn = CanWrite(name))) DrawKey(canvas, name, { 0.03f, 0.03f, 0.97f, 0.97f });
        } else if (family != kConsole) drawn = DrawButton(canvas, family, name);
        if (drawn) Finish(canvas, &made);
    }
    return made.pixels.empty() ? 0 : &made.picture;
}

const HostPicture* PictureOfKeys(const std::string (&names)[4])
{
    std::string all = "keys";
    for (const std::string& n : names) all += "\n" + n;
    const auto [at, isNew] = sMade.try_emplace(all);
    Made& made = at->second;
    if (isNew) {
        const float kKey = 0.34f, kGap = 0.325f, kTop = 0.16f;
        const Point places[4] = { { 0.33f, kTop }, { 0.005f, kTop + kGap }, { 0.33f, kTop + kGap }, { 0.655f, kTop + kGap } };
        Canvas canvas;
        bool drawn = true;
        for (const std::string& n : names) drawn = drawn && CanWrite(n);
        for (int i = 0; drawn && i < 4; i++) DrawKey(canvas, names[i], { places[i].x, places[i].y, places[i].x + kKey, places[i].y + kKey });
        if (drawn) Finish(canvas, &made);
    }
    return made.pixels.empty() ? 0 : &made.picture;
}

const HostPicture* PictureOfSign(const HostPicture* button, const unsigned char* tiles)
{
    const auto [at, isNew] = sSigns.try_emplace(button);
    Made& made = at->second;
    if (isNew) {
        static const std::vector<Canvas::Texel> empty = sign::Empty(tiles);
        std::vector<Canvas::Texel> texels = empty;
        sign::Paint(texels, *button);
        Finish(std::move(texels), sign::kWidth * sign::kFiner, sign::kHeight * sign::kFiner, &made);
    }
    return &made.picture;
}
}
