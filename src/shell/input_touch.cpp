#include "input.h"
#include <algorithm>
#include <cmath>

namespace touch {
namespace {
// Places in tenths of an inch from the corner that is nearest: negative numbers count from the right or the bottom.
struct Place { int control; const char* label; float x, y, radius; };
const Place kPlaces[] = {
    { input::kA, "A", -5.5f, -5.5f, 2.6f }, { input::kB, "B", -10.0f, -3.4f, 1.9f }, { input::kX, "X", -2.6f, -10.0f, 1.8f }, { input::kY, "Y", -8.4f, -10.4f, 1.8f },
    { input::kR, "R", -3.0f, 2.6f, 1.8f }, { input::kZ, "Z", -7.6f, 2.6f, 1.8f }, { input::kL, "L", 3.0f, 2.6f, 1.8f }, { input::kStart, "START", 0, 1.8f, 1.5f },
    { input::kUp, "^", 10.0f, 1.7f, 1.2f }, { input::kDown, "v", 10.0f, 6.3f, 1.2f }, { input::kLeft, "<", 7.7f, 4.0f, 1.2f }, { input::kRight, ">", 12.3f, 4.0f, 1.2f },
};
const float kReach = 3.2f, kKnob = 1.6f;
const float kNeeds = 21;                            // height that the buttons need, in the same measure: a smaller screen gets smaller buttons
}

void Controller::SetScreen(const Screen& s)
{
    screen = s;
    LiftAll();
    buttons.clear();
    const float height = s.height - s.top - s.bottom, tenth = std::min((s.inch > 0 ? s.inch : s.height / 3) / 10, height / kNeeds);
    reach = std::max(kReach * tenth, 1e-6f);
    for (const Place& p : kPlaces) {
        const float x = p.x == 0 ? s.width / 2 : p.x < 0 ? s.width - s.right + p.x * tenth : s.left + p.x * tenth;
        buttons.push_back({ p.control, p.label, x, p.y < 0 ? s.height - s.bottom + p.y * tenth : s.top + p.y * tenth, p.radius * tenth });
    }
}

int Controller::ButtonAt(float x, float y) const
{
    int best = -1;
    float nearest = 1.25f;                          // a finger beside a button still means it
    for (size_t i = 0; i < buttons.size(); i++) {
        const float d = std::hypot(x - buttons[i].x, y - buttons[i].y) / buttons[i].radius;
        if (d < nearest) { nearest = d; best = (int)i; }
    }
    return best;
}

const Controller::Finger* Controller::Find(Use use) const
{
    for (const Finger& f : fingers) if (f.use == use) return &f;
    return nullptr;
}

void Controller::Move(long long id, float x, float y)
{
    for (Finger& f : fingers) if (f.id == id) { f.x = x; f.y = y; return; }
    const Use stick = x < screen.width / 2 ? kSteers : kLooks;
    fingers.push_back({ id, ButtonAt(x, y) >= 0 || Find(stick) ? kPresses : stick, x, y, x, y });
}

void Controller::Lift(long long id) { std::erase_if(fingers, [id](const Finger& f) { return f.id == id; }); }
void Controller::LiftAll() { fingers.clear(); }

unsigned Controller::Buttons() const
{
    unsigned pressed = 0;
    for (const Finger& f : fingers) {
        const int i = f.use == kPresses ? ButtonAt(f.x, f.y) : -1;
        if (i >= 0) pressed |= 1u << buttons[i].control;
    }
    return pressed;
}

void Controller::Stick(bool c, float* x, float* y) const
{
    const Finger* f = Find(c ? kLooks : kSteers);
    *x = *y = 0;
    if (!f) return;
    const float dx = f->x - f->x0, dy = f->y - f->y0, scale = std::max(reach, std::hypot(dx, dy));
    *x = dx / scale;
    *y = -dy / scale;
}

std::vector<Shape> Controller::Shapes() const
{
    std::vector<Shape> all;
    const unsigned pressed = Buttons();
    for (const Button& b : buttons) all.push_back({ Shape::kButton, b.x, b.y, b.radius, b.label, (pressed >> b.control & 1) != 0 });
    for (bool c : { false, true }) {
        const Finger* f = Find(c ? kLooks : kSteers);
        if (!f) continue;
        float x, y;
        Stick(c, &x, &y);
        all.push_back({ Shape::kStick, f->x0, f->y0, reach, "", true });
        all.push_back({ Shape::kKnob, f->x0 + x * reach, f->y0 - y * reach, reach * kKnob / kReach, "", true });
    }
    return all;
}
}
