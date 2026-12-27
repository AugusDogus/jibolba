/* clang turns powf(2, x) into exp2f(x). The game's own powf has to give the result, or the same level runs differently on each system. */
float powf(float, float);
float exp2f(float x) { return powf(2.0f, x); }
