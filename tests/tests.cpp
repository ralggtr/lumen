#include "adapters/juce/Wav.h"
#include "engine/core/Engine.h"
#include <fstream>
#include <iostream>
#include <limits>
#include <random>
#include <unistd.h>
namespace {
int checks = 0;
void check(bool ok, const char *message) {
    ++checks;
    if (!ok)
        throw std::runtime_error(message);
}
template <class F> void fails(F f) {
    bool failed = false;
    try {
        f();
    } catch (const std::exception &) {
        failed = true;
    }
    check(failed, "Expected explicit error");
}
void write(const std::filesystem::path &path, const nlohmann::json &j) { std::ofstream(path) << j.dump(); }
// Synthetic neural fixture exercises NAM implementation; NOT an amplifier capture.
nlohmann::json fixture(double rate) {
    std::vector<float> weights(14, 0.1f); // 1 layer, input=1, hidden=1: 8+6+2=16
    weights.resize(16, 0.1f);
    return {{"version", "0.5.4"},
            {"architecture", "LSTM"},
            {"config", {{"num_layers", 1}, {"input_size", 1}, {"hidden_size", 1}}},
            {"weights", weights},
            {"sample_rate", rate},
            {"metadata", {{"name", "LUMEN synthetic test fixture"}}}};
}
} // namespace
int main() {
    const auto temp = std::filesystem::temp_directory_path() / ("lumen-tests-" + std::to_string(getpid()));
    std::filesystem::create_directories(temp);
    try {
        check(std::abs(lumen::gain(6.0206f) - 2) < 1e-5f, "dB conversion");
        lumen::Ramp ramp;
        ramp.reset(0);
        ramp.target(1, 4);
        check(ramp.next() == .25f && ramp.next() == .5f && ramp.next() == .75f && ramp.next() == 1 &&
                  ramp.next() == 1,
              "Ramp endpoint");
        for (double rate : {44100., 48000., 96000.})
            for (int block : {32, 64, 128, 256, 512}) {
                lumen::Config c;
                c.sampleRate = rate;
                c.maxBlock = block;
                c.initial.bypass = true;
                c.initial.inputDb = 24;
                c.initial.outputDb = -60;
                lumen::Engine dry(c);
                std::vector<float> in(1103), left(1103), right(1103);
                for (size_t i = 0; i < in.size(); ++i)
                    in[i] = std::sin(float(i) * .1f) * .1f;
                dry.process(nullptr, nullptr, nullptr, 0, {});
                dry.process(in.data(), left.data(), right.data(), static_cast<int>(in.size()), c.initial);
                check(in == left && in == right, "Exact bypass and oversized chunks");
                in[31] = std::numeric_limits<float>::quiet_NaN();
                dry.process(in.data(), left.data(), right.data(), static_cast<int>(in.size()), c.initial);
                check(left[31] == 0 && dry.meter().nonFinite == 1, "Non-finite input");
                dry.reset();
                check(dry.meter().nonFinite == 0, "Reset diagnostics");
                dry.release();
                dry.process(in.data(), left.data(), right.data(), 32, {});
                check(left[0] == 0, "Released engine silence");
                dry.reset();
                in[31] = 0;
                dry.process(in.data(), left.data(), right.data(), static_cast<int>(in.size()), c.initial);
                check(left == in && right == in, "Reset after release restores prepared buffers");
                auto path = temp / "fixture.nam";
                write(path, fixture(rate));
                c.model = path;
                c.initial = {};
                lumen::Engine a(c), b(c);
                std::fill(in.begin(), in.end(), .025f);
                a.process(in.data(), left.data(), right.data(), 1103, {});
                std::vector<float> split(1103), unused(1103);
                size_t offset = 0;
                for (int n : {1, 17, 63, 3, 511, 508}) {
                    b.process(in.data() + offset, split.data() + offset, unused.data() + offset, n, {});
                    offset += n;
                }
                for (size_t i = 0; i < left.size(); ++i)
                    check(std::abs(left[i] - split[i]) < 1e-7,
                          "Variable block continuity / independent instances");
                a.reset();
                a.process(in.data(), split.data(), unused.data(), 1103, {});
                check(left == split, "Recurrent reset reproducibility");
                // Compare directly against official NAM API, same warmup, gains and rate.
                auto reference = nam::get_dsp(path);
                reference->Reset(rate, block);
                std::vector<double> din(block, .025), dout(block);
                double *pi = din.data();
                double *po = dout.data();
                double residual = 0;
                for (size_t start = 0; start < left.size(); start += block) {
                    int n = static_cast<int>(std::min<size_t>(block, left.size() - start));
                    reference->process(&pi, &po, n);
                    for (int i = 0; i < n; ++i)
                        residual = std::max(residual, std::abs(double(left[start + i]) - dout[i]));
                }
                check(residual < 1e-7, "NAM API numerical reference");
                c.capture = lumen::Capture::amplifierOnly;
                c.impulse = {0.5f, 0.25f, -0.1f};
                lumen::Engine cabinet(c);
                cabinet.process(in.data(), split.data(), unused.data(), 1103, {});
                for (size_t i = 0; i < left.size(); ++i) {
                    double expected =
                        .5 * left[i] + (i > 0 ? .25 * left[i - 1] : 0) - (i > 1 ? .1 * left[i - 2] : 0);
                    check(std::abs(split[i] - expected) < 1e-6, "Cabinet convolution");
                }
                c.capture = lumen::Capture::unknown;
                fails([&] { lumen::Engine invalid(c); });
            }
        lumen::Config c;
        c.model = temp / "missing.nam";
        fails([&] { lumen::Engine e(c); });
        c.model = temp / "invalid.nam";
        std::ofstream(c.model) << "not json";
        fails([&] { lumen::Engine e(c); });
        auto j = fixture(44100);
        write(c.model, j);
        fails([&] { lumen::Engine e(c); });
        j = fixture(48000);
        j["weights"] = std::vector<float>{1};
        write(c.model, j);
        fails([&] { lumen::Engine e(c); });
        j = fixture(48000);
        j["config"]["hidden_size"] = -1;
        write(c.model, j);
        fails([&] { lumen::Engine e(c); });
        j = fixture(48000);
        j.erase("sample_rate");
        write(c.model, j);
        fails([&] { lumen::Engine e(c); });
        c.model.clear();
        lumen::Engine silent(c);
        float in[17]{}, l[17], r[17];
        silent.process(in, l, r, 17, {});
        check(l[0] == 0 && l[16] == 0, "No model silence");
        fails([&] { lumen::readMonoWav(temp / "absent.wav"); });
        std::ofstream(temp / "bad.wav") << "invalid";
        fails([&] { lumen::readMonoWav(temp / "bad.wav"); });
        lumen::Wav ir{48000, {0, 1, 0}};
        check(lumen::resampleIR(ir, 48000) == ir.samples, "IR same-rate identity");
        for (double rate : {44100., 96000.}) {
            auto converted = lumen::resampleIR(ir, rate);
            check(converted.size() == static_cast<size_t>(std::ceil(3 * rate / 48000)), "IR rate length");
            for (float x : converted)
                check(std::isfinite(x), "Finite IR conversion");
        }
        // Verify transition duration through actual engine, including zero-block handling.
        lumen::Config transition;
        transition.initial.bypass = true;
        lumen::Engine fading(transition);
        std::vector<float> ones(481, 1), fl(481), fr(481);
        fading.process(ones.data(), fl.data(), fr.data(), 481, {});
        check(fl[0] < 1 && fl[0] > .99f && fl[479] == 0 && fl[480] == 0, "10ms bypass ramp");
        // FFT cabinet result against direct convolution over multiple partition boundaries.
        auto path = temp / "fft.nam";
        write(path, fixture(48000));
        lumen::Config fc;
        fc.model = path;
        fc.capture = lumen::Capture::amplifierOnly;
        lumen::Engine amp(fc);
        fc.impulse.resize(4096);
        for (size_t i = 0; i < fc.impulse.size(); ++i)
            fc.impulse[i] = float(.001 * std::exp(-double(i) / 300));
        lumen::Engine fft(fc);
        std::vector<float> excitation(6000), raw(6000), convolved(6000), scratch(6000);
        for (size_t i = 0; i < excitation.size(); ++i)
            excitation[i] = float(.1 * std::sin(i * .17));
        amp.process(excitation.data(), raw.data(), scratch.data(), 6000, {});
        fft.process(excitation.data(), convolved.data(), scratch.data(), 6000, {});
        for (size_t i = 0; i < raw.size(); ++i) {
            double expected = 0;
            for (size_t k = 0; k < fc.impulse.size() && k <= i; ++k)
                expected += fc.impulse[k] * raw[i - k];
            check(std::abs(convolved[i] - expected) < 1e-6,
                  "Partitioned FFT convolution and zero added latency");
        }
        lumen::Wav bandlimited{48000, std::vector<float>(512)};
        bandlimited.samples[256] = 1;
        for (double rate : {44100., 96000.}) {
            auto converted = lumen::resampleIR(bandlimited, rate);
            double integral = 0;
            for (float x : converted)
                integral += x;
            check(std::abs(integral - 1) < .002, "IR conversion preserves interior impulse integral");
        }
        std::filesystem::remove_all(temp);
        std::cout << "PASS " << checks
                  << " checks (synthetic fixtures; real guitar/model acceptance pending)\n";
        return 0;
    } catch (const std::exception &e) {
        std::cerr << "FAIL after " << checks << ": " << e.what() << '\n';
        std::filesystem::remove_all(temp);
        return 1;
    }
}
