#pragma once
// The input of a route as text: one piece for each change of the controller, "COUNT[:BUTTONS[:X:Y]]". COUNT is how many retraces it stays, BUTTONS are the letters
// below, X and Y the stick, -127 to 127. "12:A:0:100" holds A and pushes the stick up for 12 retraces; "30" touches nothing for 30.
#include "sdk/input_tape.h"
#include <string>
#include <vector>

struct Keys { int count; U16 buttons; S8 x, y; };
bool Keys__Same(const Keys& a, const Keys& b);                              // but for the count
void Keys__Add(std::vector<Keys>& to, const Keys& more);
std::string Keys__Text(const std::vector<Keys>& keys);                      // in lines of about 150 letters
bool Keys__Parse(const std::string& text, std::vector<Keys>& to);           // false at the first piece that is none
bool Keys__Buttons(const std::string& letters, U16& buttons);
void Keys__ToPad(const Keys& keys, PadState* pads);
