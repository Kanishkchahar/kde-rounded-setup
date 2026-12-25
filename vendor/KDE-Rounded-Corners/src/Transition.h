#pragma once

#include <algorithm>
#include <chrono>

namespace ShapeCorners
{
    // Keep interpolation independent of the compositor so timing and interrupted
    // transitions can be tested deterministically, without sleeping.
    template<typename Value>
    class Transition
    {
    public:
        using Clock = std::chrono::steady_clock;

        void start(const Value &current, Clock::time_point now = Clock::now())
        {
            from = current;
            started = now;
            running = true;
        }

        Value update(const Value &target, int duration, Clock::time_point now = Clock::now())
        {
            const auto elapsed = std::chrono::duration<float, std::milli>(now - started).count();
            if (!running || duration <= 0 || elapsed >= duration) {
                running = false;
                return target;
            }
            const float progress = std::clamp(elapsed / duration, 0.0F, 1.0F);
            return from + (target - from) * progress;
        }

        [[nodiscard]] bool isRunning() const { return running; }

    private:
        Value from{};
        Clock::time_point started{};
        bool running = false;
    };
}
