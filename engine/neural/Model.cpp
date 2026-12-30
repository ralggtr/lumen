#include "Model.h"
#include <cmath>
#include <set>
#include <stdexcept>
namespace lumen {
namespace {
using Json = nlohmann::json;
int dimension(const Json &j, const char *key, int limit = 256) {
    if (!j.at(key).is_number_integer())
        throw std::runtime_error("Non-integer model dimension");
    int n = j.at(key).get<int>();
    if (n < 1 || n > limit)
        throw std::runtime_error(std::string("Unsupported dimension: ") + key);
    return n;
}
void allowed(const Json &j, std::initializer_list<const char *> names) {
    std::set<std::string> keys(names.begin(), names.end());
    for (auto it = j.begin(); it != j.end(); ++it)
        if (!keys.contains(it.key()))
            throw std::runtime_error("Unsupported model config field: " + it.key());
}
// Upstream constructors consume weight iterators. Validate count BEFORE entry.
void validate(const Json &j) {
    const auto &c = j.at("config");
    if (!c.is_object() || !j.at("weights").is_array())
        throw std::runtime_error("Invalid model structure");
    if (c.value("in_channels", 1) != 1 || c.value("out_channels", 1) != 1)
        throw std::runtime_error("Only mono models supported");
    size_t count = 0;
    const auto architecture = j.at("architecture").get<std::string>();
    if (architecture == "LSTM") {
        allowed(c, {"num_layers", "input_size", "hidden_size", "in_channels", "out_channels"});
        int layers = dimension(c, "num_layers", 8), input = dimension(c, "input_size", 1);
        int hidden = dimension(c, "hidden_size", 128);
        for (int i = 0; i < layers; ++i)
            count += 4 * hidden * ((i == 0 ? input : hidden) + hidden) + 6 * hidden;
        count += hidden + 1;
    } else if (architecture == "WaveNet") {
        allowed(c, {"layers", "head", "head_scale", "in_channels", "out_channels"});
        if (!c.value("head", Json()).is_null())
            throw std::runtime_error("Post-stack WaveNet heads not yet supported");
        if (!c.at("head_scale").is_number() || !std::isfinite(c.at("head_scale").get<float>()))
            throw std::runtime_error("Invalid head scale");
        const auto &layers = c.at("layers");
        if (!layers.is_array() || layers.empty() || layers.size() > 8)
            throw std::runtime_error("Invalid WaveNet layers");
        int previousChannels = 1, previousHead = 0;
        for (const auto &l : layers) {
            allowed(l, {"input_size", "condition_size", "head_size", "channels", "kernel_size", "dilations",
                        "activation", "gated", "head_bias"});
            int input = dimension(l, "input_size"), cond = dimension(l, "condition_size", 1);
            int head = dimension(l, "head_size"), channels = dimension(l, "channels", 64);
            int kernel = dimension(l, "kernel_size", 16);
            if (input != previousChannels || (previousHead != 0 && previousHead != channels))
                throw std::runtime_error("Incompatible WaveNet layer connections");
            auto activation = l.at("activation").get<std::string>();
            if (activation != "Tanh" && activation != "ReLU")
                throw std::runtime_error("Unsupported activation");
            const auto &dilations = l.at("dilations");
            if (!dilations.is_array() || dilations.empty() || dilations.size() > 32)
                throw std::runtime_error("Invalid dilations");
            int field = 0;
            for (const auto &d : dilations) {
                if (!d.is_number_integer() || d.get<int>() < 1 || d.get<int>() > 65536)
                    throw std::runtime_error("Invalid dilation");
                field += (kernel - 1) * d.get<int>();
            }
            if (field > 131072)
                throw std::runtime_error("WaveNet receptive field too large");
            int z = channels * (l.at("gated").get<bool>() ? 2 : 1);
            count += input * channels + dilations.size() * (z * channels * kernel + z + z * cond +
                                                            channels * channels + channels);
            count += head * channels + (l.at("head_bias").get<bool>() ? head : 0);
            previousChannels = channels;
            previousHead = head;
        }
        if (previousHead != 1)
            throw std::runtime_error("Only mono WaveNet output supported");
        ++count; // serialized head scale
    } else {
        throw std::runtime_error("Unsupported architecture: " + architecture +
                                 "; supported: LSTM, classic WaveNet");
    }
    if (j.at("weights").size() != count)
        throw std::runtime_error("Invalid model weight count");
    for (const auto &w : j.at("weights"))
        if (!w.is_number() || !std::isfinite(w.get<float>()))
            throw std::runtime_error("Non-finite model weight");
}
} // namespace
Model loadModel(const std::filesystem::path &path, double rate, int maxBlock) {
    if (path.extension() != ".nam")
        throw std::runtime_error("Model must be a .nam file");
    if (!std::filesystem::is_regular_file(path) || std::filesystem::file_size(path) > 64 * 1024 * 1024)
        throw std::runtime_error("Missing model or model exceeds 64 MiB");
    auto j = nam::validate_nam_file(path);
    nam::verify_config_version(j.at("version").get<std::string>());
    validate(j);
    double expected = nam::get_sample_rate_from_nam_file(j);
    if (!std::isfinite(expected) || expected <= 0)
        throw std::runtime_error("Model sample rate missing; obtain a model with training-rate metadata");
    if (expected != rate)
        throw std::runtime_error("Model requires " + std::to_string(expected) +
                                 " Hz; select that rate (streaming SRC pending)");
    Model m;
    m.dsp = nam::get_dsp(j, m.data, nam::DspLoadOptions{false});
    if (!m.dsp || m.dsp->NumInputChannels() != 1 || m.dsp->NumOutputChannels() != 1)
        throw std::runtime_error("Only mono NAM models supported");
    m.dsp->SetPrewarmOnReset(true);
    m.dsp->Reset(rate, maxBlock);
    return m;
}
} // namespace lumen
