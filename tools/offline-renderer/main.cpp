#include "adapters/juce/Wav.h"
#include "engine/core/Engine.h"
#include <chrono>
#include <iostream>
#include <map>
#include <set>
int main(int argc, char **argv) {
    try {
        std::map<std::string, std::string> args;
        const std::set<std::string> values{"--input",      "--output",      "--model",   "--ir",
                                           "--input-gain", "--output-gain", "--capture", "--block"};
        for (int i = 1; i < argc; ++i) {
            std::string key = argv[i];
            if (key == "--help") {
                std::cout << "lumen-render --input mono.wav --model amp.nam --output result.wav [--ir "
                             "cab.wav --capture amp-only] [--cabinet-bypass] [--bypass] [--input-gain dB] "
                             "[--output-gain dB] [--block 64]\n";
                return 0;
            }
            if (args.contains(key))
                throw std::runtime_error("Duplicate option: " + key);
            if (key == "--bypass" || key == "--cabinet-bypass")
                args[key] = "true";
            else if (values.contains(key) && i + 1 < argc)
                args[key] = argv[++i];
            else
                throw std::runtime_error("Unknown option or missing value: " + key);
        }
        if (!args.contains("--input") || !args.contains("--output"))
            throw std::runtime_error("--input and --output required; see --help");
        auto number = [&](const char *key, double fallback) {
            if (!args.contains(key))
                return fallback;
            size_t pos = 0;
            double x = std::stod(args.at(key), &pos);
            if (pos != args.at(key).size() || !std::isfinite(x))
                throw std::runtime_error("Invalid numeric option");
            return x;
        };
        auto wav = lumen::readMonoWav(std::filesystem::absolute(args.at("--input")));
        lumen::Config c;
        c.sampleRate = wav.rate;
        double block = number("--block", 64);
        if (block < 1 || block > 8192 || std::floor(block) != block)
            throw std::runtime_error("Invalid block size");
        c.maxBlock = static_cast<int>(block);
        c.initial.inputDb = static_cast<float>(number("--input-gain", 0));
        c.initial.outputDb = static_cast<float>(number("--output-gain", 0));
        if (std::abs(c.initial.inputDb) > 60 || c.initial.inputDb > 24 || std::abs(c.initial.outputDb) > 60 ||
            c.initial.outputDb > 24)
            throw std::runtime_error("Gain range is -60 to +24 dB");
        c.initial.bypass = args.contains("--bypass");
        c.initial.cabinetBypass = args.contains("--cabinet-bypass");
        if (args.contains("--model"))
            c.model = std::filesystem::absolute(args.at("--model"));
        if (c.model.empty() && !c.initial.bypass)
            throw std::runtime_error("--model required unless --bypass");
        if (args.contains("--capture")) {
            auto v = args.at("--capture");
            if (v == "amp-only")
                c.capture = lumen::Capture::amplifierOnly;
            else if (v == "full-rig")
                c.capture = lumen::Capture::fullRig;
            else if (v != "unknown")
                throw std::runtime_error("Capture must be amp-only, full-rig or unknown");
        }
        if (args.contains("--ir") && !c.initial.cabinetBypass)
            c.impulse = lumen::resampleIR(lumen::readMonoWav(std::filesystem::absolute(args.at("--ir")), 2),
                                          wav.rate);
        auto begin = std::chrono::steady_clock::now();
        lumen::Engine engine(c);
        double loadMs =
            std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - begin).count();
        std::vector<float> left(wav.samples.size()), right(left.size());
        begin = std::chrono::steady_clock::now();
        float peak = 0;
        for (size_t i = 0; i < left.size(); i += c.maxBlock) {
            int n = static_cast<int>(std::min<size_t>(c.maxBlock, left.size() - i));
            engine.process(wav.samples.data() + i, left.data() + i, right.data() + i, n, c.initial);
            peak = std::max(peak, engine.meter().output);
        }
        double seconds = std::chrono::duration<double>(std::chrono::steady_clock::now() - begin).count();
        nlohmann::json report{
            {"input_sample_rate", wav.rate},
            {"model_sample_rate", c.model.empty() ? 0 : engine.metadata().expected_sample_rate},
            {"architecture", engine.metadata().architecture},
            {"metadata", engine.metadata().metadata},
            {"block_size", c.maxBlock},
            {"input_gain_db", c.initial.inputDb},
            {"output_gain_db", c.initial.outputDb},
            {"bypass", c.initial.bypass},
            {"cabinet_active", !c.impulse.empty()},
            {"latency_samples", engine.latencySamples()},
            {"model_load_ms", loadMs},
            {"processing_seconds", seconds},
            {"output_peak", peak},
            {"non_finite_samples", engine.meter().nonFinite},
            {"frames", left.size()},
            {"tail_policy", "input length; tail truncated"}};
        std::cout << report.dump(2) << '\n';
        if (engine.meter().nonFinite || engine.meter().fault)
            throw std::runtime_error("Non-finite samples detected; output not written");
        lumen::writeStereoWav(std::filesystem::absolute(args.at("--output")), wav.rate, left, right);
        return 0;
    } catch (const std::exception &e) {
        std::cerr << "lumen-render: " << e.what() << '\n';
        return 1;
    }
}
