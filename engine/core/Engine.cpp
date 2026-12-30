#include "Engine.h"
#include <algorithm>
#include <cmath>
#include <stdexcept>
#if defined(__SSE__)
#include <xmmintrin.h>
#endif
namespace lumen {
namespace {
// Scoped CPU mode, restored so callers retain their floating-point environment.
struct Denormals {
#if defined(__aarch64__)
    uint64_t old;
    Denormals() {
        asm volatile("mrs %0, fpcr" : "=r"(old));
        auto v = old | (1ull << 24);
        asm volatile("msr fpcr, %0" ::"r"(v));
    }
    ~Denormals() { asm volatile("msr fpcr, %0" ::"r"(old)); }
#elif defined(__SSE__)
    unsigned old = _mm_getcsr();
    Denormals() { _mm_setcsr(old | 0x8040); }
    ~Denormals() { _mm_setcsr(old); }
#endif
};
float validDb(float v) noexcept { return std::isfinite(v) ? std::clamp(v, -60.0f, 24.0f) : 0.0f; }
} // namespace
Engine::Engine(const Config &c) : config_(c) {
    if (!std::isfinite(c.sampleRate) || c.sampleRate < 8000 || c.sampleRate > 192000 || c.maxBlock < 1 ||
        c.maxBlock > 8192)
        throw std::runtime_error("Invalid sample rate or maximum block size");
    if (!c.impulse.empty() && c.capture != Capture::amplifierOnly)
        throw std::runtime_error("Cabinet IR requires explicit amplifier-only capture classification");
    if (c.impulse.size() > static_cast<size_t>(c.sampleRate * 2))
        throw std::runtime_error("IR exceeds two seconds");
    for (float v : c.impulse)
        if (!std::isfinite(v))
            throw std::runtime_error("Non-finite IR");
    reset();
}
Engine::~Engine() = default;
void Engine::reset() {
    std::vector<double> input(config_.maxBlock), amp(config_.maxBlock), cab(config_.maxBlock);
    Model fresh;
    if (!config_.model.empty())
        fresh = loadModel(config_.model, config_.sampleRate, config_.maxBlock);
    std::unique_ptr<nam::Linear> cabinet;
    if (!config_.impulse.empty()) {
        cabinet = std::make_unique<nam::Linear>(1, 1, static_cast<int>(config_.impulse.size()), false,
                                                config_.impulse, config_.sampleRate);
        cabinet->Reset(config_.sampleRate, config_.maxBlock);
    }
    input_ = std::move(input);
    amp_ = std::move(amp);
    cab_ = std::move(cab);
    model_ = std::move(fresh);
    cabinet_ = std::move(cabinet);
    inGain_.reset(gain(validDb(config_.initial.inputDb)));
    outGain_.reset(gain(validDb(config_.initial.outputDb)));
    wet_.reset(config_.initial.bypass ? 0.0f : 1.0f);
    cabWet_.reset(config_.initial.cabinetBypass ? 0.0f : 1.0f);
    meter_ = {};
    ready_ = true;
}
void Engine::release() noexcept {
    ready_ = false;
    model_ = {};
    cabinet_.reset();
    std::vector<double>().swap(input_);
    std::vector<double>().swap(amp_);
    std::vector<double>().swap(cab_);
}
void Engine::process(const float *input, float *left, float *right, int frames, Parameters p) noexcept {
    if (frames <= 0)
        return;
    Denormals guard;
    meter_.input = meter_.output = 0;
    if (!ready_ || meter_.fault) {
        std::fill_n(left, frames, 0);
        std::fill_n(right, frames, 0);
        return;
    }
    int ramp = static_cast<int>(config_.sampleRate * 0.01);
    inGain_.target(gain(validDb(p.inputDb)), ramp);
    outGain_.target(gain(validDb(p.outputDb)), ramp);
    wet_.target(p.bypass ? 0.0f : 1.0f, ramp);
    cabWet_.target(p.cabinetBypass ? 0.0f : 1.0f, ramp);
    // Chunk oversized host buffers; model never sees more than its prepared maximum.
    for (int offset = 0; offset < frames;) {
        int n = std::min(config_.maxBlock, frames - offset);
        for (int i = 0; i < n; ++i) {
            float x = input ? input[offset + i] : 0;
            if (!std::isfinite(x)) {
                x = 0;
                ++meter_.nonFinite;
            }
            meter_.input = std::max(meter_.input, std::abs(x));
            input_[i] = x * inGain_.next();
        }
        auto *in = input_.data();
        auto *amp = amp_.data();
        auto *cab = cab_.data();
        // Supported, validated upstream models have non-throwing process paths.
        if (model_.dsp)
            model_.dsp->process(&in, &amp, n);
        else
            std::fill_n(amp, n, 0.0);
        if (cabinet_)
            cabinet_->process(&amp, &cab, n);
        else
            std::copy_n(amp, n, cab);
        for (int i = 0; i < n; ++i) {
            float dry = input ? input[offset + i] : 0;
            if (!std::isfinite(dry))
                dry = 0;
            float c = cabWet_.next(), w = wet_.next(), g = outGain_.next();
            double processed = (amp[i] + c * (cab[i] - amp[i])) * g;
            if (!std::isfinite(processed) || std::abs(processed) > std::numeric_limits<float>::max()) {
                processed = 0;
                ++meter_.nonFinite;
                meter_.fault = true;
            }
            float y =
                meter_.fault ? 0.0f : (w == 0 ? dry : static_cast<float>(dry * (1 - w) + processed * w));
            left[offset + i] = right[offset + i] = y;
            meter_.output = std::max(meter_.output, std::abs(y));
        }
        offset += n;
    }
}
} // namespace lumen
