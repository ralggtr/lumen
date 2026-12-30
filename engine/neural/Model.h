#pragma once
#include <NAM/get_dsp.h>
namespace lumen {
struct Model {
    std::unique_ptr<nam::DSP> dsp;
    nam::dspData data;
};
Model loadModel(const std::filesystem::path &path, double rate, int maxBlock);
} // namespace lumen
