#include "Transition.h"
#include <cmath>
#include <cstdlib>
#include <iostream>

using ShapeCorners::Transition;
using namespace std::chrono_literals;

void check(bool condition)
{
    if (!condition) {
        std::cerr << "Transition regression failed\n";
        std::exit(1);
    }
}

int main()
{
    Transition<float> transition;
    const auto t = Transition<float>::Clock::time_point{};
    check(Transition<float>::Clock::is_steady);
    check(transition.update(24.0F, 200, t) == 24.0F);
    check(!transition.isRunning());
    transition.start(12.0F, t);
    check(transition.update(24.0F, 200, t) == 12.0F);
    const float halfway = transition.update(24.0F, 200, t + 100ms);
    check(halfway == 18.0F);
    // Reversing focus preserves the painted value instead of jumping to 24.
    transition.start(halfway, t + 100ms);
    check(transition.update(12.0F, 200, t + 100ms) == halfway);
    check(transition.update(12.0F, 200, t + 200ms) == 15.0F);
    check(transition.update(12.0F, 200, t + 300ms) == 12.0F);
    check(!transition.isRunning());
    // Disabling animations midway snaps immediately and ends repaint requests.
    transition.start(15.0F, t);
    check(transition.update(24.0F, 0, t) == 24.0F);
    check(!transition.isRunning());
    transition.start(15.0F, t);
    check(transition.update(24.0F, -1, t) == 24.0F);
    check(!transition.isRunning());
    transition.start(12.0F, t);
    check(transition.update(24.0F, 200, t - 1ms) == 12.0F);
    check(transition.update(24.0F, 200, t + 1h) == 24.0F);
    check(!transition.isRunning());
    // Rapid repeated reversals remain bounded and continuous.
    float value = 12.0F;
    for (int i = 0; i < 100; ++i) {
        const float target = i % 2 ? 12.0F : 24.0F;
        transition.start(value, t);
        check(transition.update(target, 200, t) == value);
        value = transition.update(target, 200, t + 16ms);
        check(std::isfinite(value) && value >= 12.0F && value <= 24.0F);
    }
    std::cout << "Transition timing, reversal, completion and disabled-motion tests passed\n";
}
