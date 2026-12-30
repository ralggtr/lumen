#include "engine/core/Engine.h"
#include <cmath>
#include <iostream>
#include <random>
int main(int argc, char **argv) {
    try {
        if (argc != 2) {
            std::cerr << "Usage: lumen-reference model.nam\n";
            return 1;
        }
        auto reference = nam::get_dsp(std::filesystem::path(argv[1]));
        auto rate = reference->GetExpectedSampleRate();
        lumen::Config c;
        c.model = argv[1];
        c.sampleRate = rate;
        c.maxBlock = 512;
        lumen::Engine engine(c);
        reference->Reset(rate, 512);
        std::vector<float> input(512), left(512), right(512);
        std::vector<double> refInput(512), refOutput(512);
        std::mt19937 generator(42);
        std::uniform_real_distribution<float> noise(-.1f, .1f);
        double squares = 0, energy = 0, maximum = 0;
        size_t samples = 0;
        for (int iteration = 0; iteration < 500; ++iteration) {
            int n = std::array<int, 8>{32, 64, 128, 256, 512, 1, 17, 193}[iteration % 8];
            for (int i = 0; i < n; ++i)
                refInput[i] = input[i] = noise(generator);
            auto *in = refInput.data();
            auto *out = refOutput.data();
            reference->process(&in, &out, n);
            engine.process(input.data(), left.data(), right.data(), n, {});
            for (int i = 0; i < n; ++i) {
                double error = left[i] - refOutput[i];
                squares += error * error;
                energy += refOutput[i] * refOutput[i];
                maximum = std::max(maximum, std::abs(error));
            }
            samples += n;
        }
        std::cout << nlohmann::json{{"model", argv[1]},
                                    {"sample_rate", rate},
                                    {"samples", samples},
                                    {"alignment_samples", 0},
                                    {"maximum_absolute_error", maximum},
                                    {"rms_error", std::sqrt(squares / samples)},
                                    {"relative_rms_error", energy > 0 ? std::sqrt(squares / energy) : 0},
                                    {"tolerance_maximum", 1e-6},
                                    {"reference", "pinned official NAM C++ API, identical Reset/warmup"}}
                         .dump(2)
                  << '\n';
        return maximum <= 1e-6 && engine.meter().nonFinite == 0 ? 0 : 1;
    } catch (const std::exception &e) {
        std::cerr << e.what() << '\n';
        return 1;
    }
}
