#pragma once
#include <algorithm>
#include <cmath>
namespace lumen {
// Stable IDs for future persistence / host adapters. No host API in the engine.
inline constexpr auto inputTrimId = "input.trim_db";
inline constexpr auto outputTrimId = "output.trim_db";
inline constexpr auto bypassId = "engine.bypass";
inline constexpr auto cabinetBypassId = "cabinet.bypass";
inline float gain(float db) noexcept { return std::pow(10.0f, db / 20.0f); }
struct Parameters {
    float inputDb = 0, outputDb = 0;
    bool bypass = false, cabinetBypass = false;
};
class Ramp {
    float value_ = 0, target_ = 0, step_ = 0;
    int remaining_ = 0;

  public:
    void reset(float v) noexcept {
        value_ = target_ = v;
        remaining_ = 0;
    }
    void target(float v, int samples) noexcept {
        if (v == target_)
            return;
        target_ = v;
        remaining_ = std::max(1, samples);
        step_ = (v - value_) / remaining_;
    }
    float next() noexcept {
        if (remaining_ > 0) {
            value_ += step_;
            if (--remaining_ == 0)
                value_ = target_;
        }
        return value_;
    }
};
} // namespace lumen
