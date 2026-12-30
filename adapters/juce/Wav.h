#pragma once
#include <filesystem>
#include <vector>
namespace lumen {
struct Wav {
    double rate = 0;
    std::vector<float> samples;
};
Wav readMonoWav(const std::filesystem::path &path, double maxSeconds = 600);
void writeStereoWav(const std::filesystem::path &path, double rate, const std::vector<float> &left,
                    const std::vector<float> &right);
std::vector<float> resampleIR(const Wav &wav, double rate);
} // namespace lumen
