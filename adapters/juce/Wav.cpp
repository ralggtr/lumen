#include "Wav.h"
#include <cmath>
#include <juce_audio_formats/juce_audio_formats.h>
#include <numbers>
#include <stdexcept>
namespace lumen {
Wav readMonoWav(const std::filesystem::path &path, double maxSeconds) {
    juce::WavAudioFormat format;
    auto stream = std::make_unique<juce::FileInputStream>(juce::File(path.string()));
    if (!stream->openedOk())
        throw std::runtime_error("Cannot read WAV: " + path.string());
    std::unique_ptr<juce::AudioFormatReader> reader(format.createReaderFor(stream.release(), true));
    if (!reader || reader->numChannels != 1 || reader->sampleRate < 8000 || reader->sampleRate > 192000 ||
        reader->lengthInSamples < 1 || reader->lengthInSamples > maxSeconds * reader->sampleRate)
        throw std::runtime_error("WAV must be mono, nonempty, 8–192 kHz and within duration limit");
    Wav result{reader->sampleRate, std::vector<float>(static_cast<size_t>(reader->lengthInSamples))};
    float *channels[]{result.samples.data()};
    if (!reader->read(channels, 1, 0, static_cast<int>(result.samples.size())))
        throw std::runtime_error("WAV read failed");
    return result;
}
void writeStereoWav(const std::filesystem::path &path, double rate, const std::vector<float> &left,
                    const std::vector<float> &right) {
    if (left.size() != right.size())
        throw std::runtime_error("Mismatched output lengths");
    if (std::filesystem::exists(path))
        throw std::runtime_error("Output already exists; choose a new path");
    juce::WavAudioFormat format;
    std::unique_ptr<juce::OutputStream> stream =
        std::make_unique<juce::FileOutputStream>(juce::File(path.string()));
    if (!static_cast<juce::FileOutputStream *>(stream.get())->openedOk())
        throw std::runtime_error("Cannot create output");
    auto writer = format.createWriterFor(
        stream, juce::AudioFormatWriterOptions{}
                    .withSampleRate(rate)
                    .withNumChannels(2)
                    .withBitsPerSample(32)
                    .withSampleFormat(juce::AudioFormatWriterOptions::SampleFormat::floatingPoint));
    if (!writer)
        throw std::runtime_error("Cannot create WAV writer");
    const float *channels[]{left.data(), right.data()};
    if (!writer->writeFromFloatArrays(channels, 2, static_cast<int>(left.size())))
        throw std::runtime_error("WAV write failed");
    if (!writer->flush())
        throw std::runtime_error("WAV flush failed");
}
std::vector<float> resampleIR(const Wav &wav, double rate) {
    for (float x : wav.samples)
        if (!std::isfinite(x))
            throw std::runtime_error("Non-finite IR");
    if (!std::isfinite(rate) || rate < 8000 || rate > 192000 || !std::isfinite(wav.rate) || wav.rate < 8000 ||
        wav.rate > 192000 || wav.samples.empty() || wav.samples.size() > wav.rate * 2)
        throw std::runtime_error("Invalid IR resampling configuration");
    if (rate == wav.rate)
        return wav.samples;
    const double ratio = rate / wav.rate, cutoff = std::min(1.0, ratio) * 0.94;
    const int radius = static_cast<int>(std::ceil(48 / cutoff));
    std::vector<float> out(static_cast<size_t>(std::ceil(wav.samples.size() * ratio)));
    // Offline windowed-sinc conversion with anti-alias filtering. Preserve t=0;
    // zero extension at boundaries, no peak normalization. Density compensation
    // preserves convolution gain, unlike ordinary audio resampling.
    for (size_t i = 0; i < out.size(); ++i) {
        double pos = i / ratio, sum = 0;
        int center = static_cast<int>(std::floor(pos));
        for (int j = center - radius; j <= center + radius; ++j) {
            if (j < 0 || j >= static_cast<int>(wav.samples.size()))
                continue;
            double distance = pos - j, t = distance * cutoff;
            if (std::abs(distance) > radius)
                continue;
            double sinc = std::abs(t) < 1e-12 ? 1 : std::sin(std::numbers::pi * t) / (std::numbers::pi * t);
            double window = 0.42 + 0.5 * std::cos(std::numbers::pi * distance / radius) +
                            0.08 * std::cos(2 * std::numbers::pi * distance / radius);
            sum += wav.samples[j] * cutoff * sinc * window;
        }
        out[i] = static_cast<float>(sum / ratio);
    }
    return out;
}
} // namespace lumen
