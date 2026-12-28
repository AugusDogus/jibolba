#pragma once
// The names of the buttons and the wheel of the mouse, as the settings file has them beside SDL's names of the keys.
namespace input {
constexpr const char* kMouseNames[] = { "Mouse Left", "Mouse Middle", "Mouse Right", "Mouse 4", "Mouse 5", "Wheel Up", "Wheel Down" };     // the first five in SDL's order
enum { kMouseButtons = 5, kWheelUp = 5, kWheelDown, kMouseKeys };
}
