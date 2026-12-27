#pragma once
// A console's controller on a touch screen: where its buttons are, and what the fingers on it mean. It neither draws nor knows SDL.
//
// The stick is wherever a finger comes down on the left half, the C stick on the free part of the right half; each follows its finger until that is lifted.
// A finger that begins on a button can slide to the next one.
#include <vector>

namespace touch {
struct Screen {
    float width = 0, height = 0;                    // in any measure, the same for all numbers here and for the fingers; y goes down
    float left = 0, top = 0, right = 0, bottom = 0; // how much of each side is behind a camera or a round corner
    float inch = 0;                                 // 0: not known, then a third of the height
};
struct Shape {
    enum Kind { kButton, kStick, kKnob } kind;
    float x, y, radius;
    const char* label;      // "" for sticks
    bool pressed;
};

class Controller {
public:
    void SetScreen(const Screen& screen);
    void Move(long long finger, float x, float y);  // a new finger, or the new place of one that is there
    void Lift(long long finger);
    void LiftAll();
    unsigned Buttons() const;                       // 1 << input::Control
    void Stick(bool c, float* x, float* y) const;   // -1 to 1, up and right are positive
    bool IsTouched() const { return !fingers.empty(); }
    std::vector<Shape> Shapes() const;

private:
    enum Use { kPresses, kSteers, kLooks };
    struct Finger { long long id; Use use; float x0, y0, x, y; };
    struct Button { int control; const char* label; float x, y, radius; };
    const Finger* Find(Use use) const;
    int ButtonAt(float x, float y) const;           // -1: none

    std::vector<Finger> fingers;
    std::vector<Button> buttons;
    Screen screen;
    float reach = 1;                                // way of a finger from the middle of a stick to its edge
};
}
