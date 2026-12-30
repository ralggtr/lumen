#pragma once
#include "engine/neural/Model.h"
#include "engine/parameters/Parameters.h"
#include <cstdint>
#include <vector>
namespace lumen {
enum class Capture { unknown, amplifierOnly, fullRig };
struct Config {
    double sampleRate = 48000;
    int maxBlock = 512;
    std::filesystem::path model;
    std::vector<float> impulse; // Prepared at sampleRate, unnormalized, mono.
    Capture capture = Capture::unknown;
    Parameters initial;
};
struct Meter {
    float input = 0, output = 0;
    uint64_t nonFinite = 0;
    bool fault = false;
};
// Single audio-thread owner after prepare. All lifecycle calls require quiescence.
class Engine {
  public:
    explicit Engine(const Config &config);
    ~Engine();
    Engine(const Engine &) = delete;
    Engine &operator=(const Engine &) = delete;
    void process(const float *input, float *left, float *right, int frames, Parameters parameters) noexcept;
    void reset();            // Not real-time safe: reload to restore recurrent initial state.
    void release() noexcept; // Not real-time safe.
    const Meter &meter() const noexcept { return meter_; } // audio owner only
    const nam::dspData &metadata() const noexcept { return model_.data; }
    int latencySamples() const noexcept { return 0; }

  private:
    Config config_;
    Model model_;
    std::unique_ptr<nam::Linear> cabinet_;
    std::vector<double> input_, amp_, cab_;
    Ramp inGain_, outGain_, wet_, cabWet_;
    Meter meter_;
    bool ready_ = false;
};
} // namespace lumen
