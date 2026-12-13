// SPDX-License-Identifier: GPL-3.0-or-later
// The right stick as the stylus (app/stylus_stick.h): at rest, the first push, how fast it drags and the
// screen's shape, a long frame, the screen's edges, and starting from the middle again.
#include "app/stylus_stick.h"

#include <chrono>
#include <cmath>
#include <iostream>
#include <stdexcept>

static void Check(bool ok, const char* what) {
    if (!ok) throw std::runtime_error(what);
    std::cout << "PASS  " << what << '\n';
}

static bool Near(float a, float b) {
    return std::fabs(a - b) <= 0.001f;
}

int main() {
    using Clock = std::chrono::steady_clock;
    Clock::time_point now = Clock::now();
    ps5emu::StylusStick stick;
    float x = 0.0f;
    float y = 0.0f;

    // At rest: no touch is held and the cursor is left alone.
    x = 0.3f;
    y = 0.7f;
    Check(!stick.Update(0.0f, 0.0f, 1.0f, now, x, y), "rest: no touch held");
    Check(Near(x, 0.3f) && Near(y, 0.7f), "rest: cursor unchanged");
    Check(!stick.Update(0.1f, 0.1f, 1.0f, now, x, y), "rest: hypot 0.141 is still let go");
    Check(Near(x, 0.3f) && Near(y, 0.7f), "rest: cursor still unchanged");

    // First push: the cursor goes to the middle and does not move yet.
    now += std::chrono::milliseconds(1000);
    Check(stick.Update(1.0f, 0.0f, 1.0f, now, x, y), "first push: touch held");
    Check(Near(x, 0.5f) && Near(y, 0.5f), "first push: cursor at 0.5, 0.5");

    // Drag right for 100 ms at full push: 0.5 + 1 * 1.5 * 0.1 = 0.65.
    now += std::chrono::milliseconds(100);
    Check(stick.Update(1.0f, 0.0f, 1.0f, now, x, y), "drag: touch held");
    Check(Near(x, 0.65f), "drag right 100 ms: x = 0.65");
    Check(Near(y, 0.5f), "drag right 100 ms: y unchanged");

    // Up for 100 ms with shape 4/3: 0.5 - 1 * 1.5 * 0.1 * 4/3 = 0.3.
    now += std::chrono::milliseconds(100);
    Check(stick.Update(0.0f, 1.0f, 4.0f / 3.0f, now, x, y), "up: touch held");
    Check(Near(x, 0.65f) && Near(y, 0.3f), "up 100 ms: y = 0.3, x unchanged");

    // Half a push, down and left, for 20 ms: 0.5 * 1.5 * 0.02 = 0.015, and 0.02 with the shape.
    now += std::chrono::milliseconds(20);
    Check(stick.Update(-0.5f, -0.5f, 4.0f / 3.0f, now, x, y) && Near(x, 0.635f) && Near(y, 0.32f), "half a push drags half as fast");

    // A game that stood still for 5 seconds: no further than 0.1 s drags.
    now += std::chrono::seconds(5);
    Check(stick.Update(-1.0f, 0.0f, 1.0f, now, x, y) && Near(x, 0.485f), "a 5 second gap drags 0.15 at most");

    // Held right and up for a second: the screen's corner, and no further.
    for (int i = 0; i < 10; i++) {
        now += std::chrono::milliseconds(100);
        Check(stick.Update(1.0f, 1.0f, 1.0f, now, x, y) && x <= 1.0f && y >= 0.0f, "held: on the screen");
    }
    Check(Near(x, 1.0f) && Near(y, 0.0f), "held: at the corner");

    // Let go: the touch lifts where it is, and the next push starts from the middle, however long after.
    now += std::chrono::milliseconds(16);
    Check(!stick.Update(0.0f, 0.0f, 1.0f, now, x, y) && Near(x, 1.0f) && Near(y, 0.0f), "let go: lifted, the cursor left there");
    now += std::chrono::milliseconds(16);
    Check(stick.Update(0.0f, -1.0f, 1.0f, now, x, y) && Near(x, 0.5f) && Near(y, 0.5f), "pushed again: from the middle");

    // Release, as a game's settings are read: the same, with the stick still pushed.
    now += std::chrono::milliseconds(100);
    Check(stick.Update(0.0f, -1.0f, 1.0f, now, x, y) && Near(y, 0.65f), "dragged down");
    stick.Release();
    now += std::chrono::milliseconds(100);
    Check(stick.Update(0.0f, -1.0f, 1.0f, now, x, y) && Near(x, 0.5f) && Near(y, 0.5f), "released: from the middle");
    return 0;
}
