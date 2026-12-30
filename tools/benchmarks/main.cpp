#include "engine/core/Engine.h"
#include <algorithm>
#include <chrono>
#include <iostream>
#include <numeric>
#include <sys/resource.h>
int main(int argc, char **argv) {
    try {
        if (argc < 2) {
            std::cerr << "Usage: lumen-bench model.nam [rate] [block]\n";
            return 1;
        }
        lumen::Config c;
        c.model = argv[1];
        c.sampleRate = argc > 2 ? std::stod(argv[2]) : 48000;
        c.maxBlock = argc > 3 ? std::stoi(argv[3]) : 64;
        auto start = std::chrono::steady_clock::now();
        lumen::Engine engine(c);
        double load =
            std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - start).count();
        std::vector<float> input(c.maxBlock), left(c.maxBlock), right(c.maxBlock);
        // Nonmusical deterministic excitation, no recording or copyrighted material.
        for (int i = 0; i < c.maxBlock; ++i)
            input[i] = 0.05f * std::sin(i * 0.31f);
        std::vector<double> times(20000);
        for (int i = 0; i < 1000; ++i)
            engine.process(input.data(), left.data(), right.data(), c.maxBlock, {});
        for (auto &t : times) {
            start = std::chrono::steady_clock::now();
            engine.process(input.data(), left.data(), right.data(), c.maxBlock, {});
            t = std::chrono::duration<double, std::micro>(std::chrono::steady_clock::now() - start).count();
        }
        double mean = std::accumulate(times.begin(), times.end(), 0.0) / times.size();
        std::sort(times.begin(), times.end());
        struct rusage usage{};
        getrusage(RUSAGE_SELF, &usage);
        std::cout << nlohmann::json{{"model", c.model.string()},
                                    {"rate", c.sampleRate},
                                    {"block", c.maxBlock},
                                    {"iterations", times.size()},
                                    {"mean_us", mean},
                                    {"p99_us", times[times.size() * 99 / 100]},
                                    {"p999_us", times[times.size() * 999 / 1000]},
                                    {"max_us", times.back()},
                                    {"mean_period_percent", mean / (1e6 * c.maxBlock / c.sampleRate) * 100},
                                    {"load_ms", load},
                                    {"max_rss_native_units", usage.ru_maxrss},
                                    {"latency_samples", engine.latencySamples()},
                                    {"non_finite", engine.meter().nonFinite}}
                         .dump(2)
                  << '\n';
        return engine.meter().fault ? 1 : 0;
    } catch (const std::exception &e) {
        std::cerr << e.what() << '\n';
        return 1;
    }
}
