#include "adapters/juce/Wav.h"
#include "engine/core/Engine.h"
#include <atomic>
#include <future>
#include <juce_audio_utils/juce_audio_utils.h>

class Main : public juce::Component, private juce::AudioIODeviceCallback, private juce::Timer {
    juce::AudioDeviceManager devices;
    juce::AudioDeviceSelectorComponent selector{devices, 0, 2, 0, 2, false, false, true, false};
    juce::Slider inputGain, outputGain;
    juce::TextButton modelButton{"Load NAM"}, irButton{"Load cabinet IR"}, clearIr{"Remove IR"},
        enable{"Enable audio input"};
    juce::ToggleButton monitor{"Monitor (start low)"}, bypass{"True bypass"}, cabinetBypass{"Cabinet bypass"};
    juce::ComboBox capture, inputChannel;
    juce::Label title, status, meters, footer, inputLabel, outputLabel;
    std::unique_ptr<juce::FileChooser> chooser;
    struct Prepared {
        lumen::Config config;
        std::filesystem::path ir;
        std::unique_ptr<lumen::Engine> engine;
    };
    std::future<Prepared> pending;
    std::unique_ptr<lumen::Engine> engine;
    lumen::Config config;
    std::filesystem::path irPath;
    std::atomic<float> inputDb{0}, outputDb{-24}, inPeak{0}, outPeak{0};
    std::atomic<bool> monitoring{false}, globalBypass{false}, cabBypass{false}, deviceError{false},
        processingFault{false};
    std::atomic<int> channel{0}, block{0};
    std::atomic<double> rate{0};
    double engineRate = 0, attemptedRate = 0;
    bool attached = false;
    std::array<float, 8192> left{}, right{};
    lumen::Ramp monitorRamp;

  public:
    Main() {
        static_assert(std::atomic<float>::is_always_lock_free && std::atomic<double>::is_always_lock_free);
        setSize(900, 700);
        title.setText("L U M E N  /  REFERENCE AMPLIFIER", juce::dontSendNotification);
        footer.setText("Concept and Design by @rolandolopez_gtr", juce::dontSendNotification);
        inputLabel.setText("Input drive (dB)", juce::dontSendNotification);
        outputLabel.setText("Listening output (dB)", juce::dontSendNotification);
        for (auto *s : {&inputGain, &outputGain}) {
            s->setRange(-60, 24, 0.1);
            s->setSliderStyle(juce::Slider::RotaryHorizontalVerticalDrag);
            s->setTextBoxStyle(juce::Slider::TextBoxBelow, false, 90, 24);
            s->setColour(juce::Slider::rotarySliderFillColourId, juce::Colour(0xffa5e7c4));
            s->setColour(juce::Slider::thumbColourId, juce::Colours::silver);
            s->setColour(juce::Slider::textBoxTextColourId, juce::Colour(0xffe9b468));
        }
        outputGain.setValue(-24);
        inputGain.onValueChange = [this] { inputDb.store(static_cast<float>(inputGain.getValue())); };
        outputGain.onValueChange = [this] { outputDb.store(static_cast<float>(outputGain.getValue())); };
        monitor.onClick = [this] { monitoring.store(monitor.getToggleState()); };
        bypass.onClick = [this] { globalBypass.store(bypass.getToggleState()); };
        cabinetBypass.onClick = [this] { cabBypass.store(cabinetBypass.getToggleState()); };
        capture.addItem("Capture: unknown", 1);
        capture.addItem("Capture: amplifier only", 2);
        capture.addItem("Capture: full rig", 3);
        capture.setSelectedId(1);
        capture.onChange = [this] {
            if (!irPath.empty() && capture.getSelectedId() != 2) {
                capture.setSelectedId(2, juce::dontSendNotification);
                status.setText("Remove the cabinet IR before changing capture classification",
                               juce::dontSendNotification);
            }
        };
        inputChannel.addItem("Guitar: first enabled input", 1);
        inputChannel.addItem("Guitar: second enabled input", 2);
        inputChannel.setSelectedId(1);
        inputChannel.onChange = [this] { channel.store(inputChannel.getSelectedId() - 1); };
        modelButton.onClick = [this] { choose(false); };
        irButton.onClick = [this] { choose(true); };
        clearIr.onClick = [this] { rebuild(config.model, {}); };
        enable.onClick = [this] {
            auto safe = juce::Component::SafePointer<Main>(this);
            juce::RuntimePermissions::request(juce::RuntimePermissions::recordAudio, [safe](bool granted) {
                if (!safe)
                    return;
                juce::MessageManager::callAsync([safe, granted] {
                    if (!safe)
                        return;
                    if (!granted) {
                        safe->status.setText("Microphone permission denied; enable LUMEN in System Settings",
                                             juce::dontSendNotification);
                        return;
                    }
                    auto error = safe->devices.initialise(1, 2, nullptr, true);
                    safe->status.setText(
                        error.isEmpty()
                            ? "Input enabled. Select your interface and load a model; monitoring remains off."
                            : error,
                        juce::dontSendNotification);
                });
            });
        };
        for (juce::Component *c : std::initializer_list<juce::Component *>{
                 &title, &footer, &inputLabel, &outputLabel, &selector, &inputGain, &outputGain, &modelButton,
                 &irButton, &clearIr, &enable, &monitor, &bypass, &cabinetBypass, &capture, &inputChannel,
                 &status, &meters})
            addAndMakeVisible(c);
        auto error = devices.initialise(0, 2, nullptr, true);
        devices.addAudioCallback(this);
        attached = true;
        status.setText(error.isEmpty() ? "Muted — enable input, select interface, load NAM, then enable "
                                         "Monitor. True bypass ignores trims."
                                       : error,
                       juce::dontSendNotification);
        startTimerHz(15);
    }
    ~Main() override {
        stopTimer();
        if (attached)
            devices.removeAudioCallback(this);
        engine.reset();
        devices.closeAudioDevice();
    }
    void paint(juce::Graphics &g) override {
        g.fillAll(juce::Colour(0xff242729));
        g.setColour(juce::Colour(0xff44494c));
        g.drawRoundedRectangle(getLocalBounds().toFloat().reduced(8), 12, 2);
        g.setColour(juce::Colour(0xffa5e7c4));
        g.fillRect(24, 63, getWidth() - 48, 2);
    }
    void resized() override {
        title.setBounds(24, 18, 820, 36);
        selector.setBounds(24, 80, 500, 310);
        inputLabel.setBounds(552, 85, 160, 24);
        outputLabel.setBounds(715, 85, 165, 24);
        inputGain.setBounds(550, 110, 160, 160);
        outputGain.setBounds(715, 110, 160, 160);
        inputChannel.setBounds(550, 290, 325, 28);
        enable.setBounds(550, 335, 325, 32);
        modelButton.setBounds(24, 410, 150, 34);
        irButton.setBounds(184, 410, 155, 34);
        clearIr.setBounds(349, 410, 120, 34);
        capture.setBounds(485, 410, 390, 34);
        monitor.setBounds(24, 464, 260, 32);
        bypass.setBounds(300, 464, 220, 32);
        cabinetBypass.setBounds(550, 464, 260, 32);
        meters.setBounds(24, 515, 850, 28);
        status.setBounds(24, 552, 850, 72);
        footer.setBounds(24, getHeight() - 50, 850, 30);
    }

  private:
    lumen::Parameters parameters() const {
        return {inputDb.load(), outputDb.load(), globalBypass.load(), cabBypass.load()};
    }
    void choose(bool ir) {
        chooser = std::make_unique<juce::FileChooser>(ir ? "Select mono cabinet WAV" : "Select NAM model",
                                                      juce::File{}, ir ? "*.wav" : "*.nam");
        auto safe = juce::Component::SafePointer<Main>(this);
        chooser->launchAsync(
            juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
            [safe, ir](const juce::FileChooser &f) {
                if (!safe || f.getResult() == juce::File{})
                    return;
                auto path = std::filesystem::path(f.getResult().getFullPathName().toStdString());
                safe->rebuild(ir ? safe->config.model : path, ir ? path : safe->irPath);
            });
    }
    void rebuild(const std::filesystem::path &model, const std::filesystem::path &ir) {
        // Message thread snapshots user state; worker owns all parsing and warm-up.
        if (pending.valid())
            return;
        auto sampleRate = rate.load();
        if (sampleRate == 0) {
            status.setText("Select a working audio device first", juce::dontSendNotification);
            return;
        }
        lumen::Config candidate;
        candidate.sampleRate = sampleRate;
        candidate.maxBlock = 512;
        candidate.model = model;
        candidate.initial = parameters();
        candidate.capture = capture.getSelectedId() == 2   ? lumen::Capture::amplifierOnly
                            : capture.getSelectedId() == 3 ? lumen::Capture::fullRig
                                                           : lumen::Capture::unknown;
        pending = std::async(std::launch::async, [candidate = std::move(candidate), ir]() mutable {
            if (!ir.empty())
                candidate.impulse = lumen::resampleIR(lumen::readMonoWav(ir, 2), candidate.sampleRate);
            auto prepared = std::make_unique<lumen::Engine>(candidate);
            return Prepared{std::move(candidate), ir, std::move(prepared)};
        });
        modelButton.setEnabled(false);
        irButton.setEnabled(false);
        clearIr.setEnabled(false);
        capture.setEnabled(false);
        status.setText("Preparing model and cabinet in background…", juce::dontSendNotification);
    }
    void finishPreparation() {
        if (!pending.valid() || pending.wait_for(std::chrono::seconds(0)) != std::future_status::ready)
            return;
        modelButton.setEnabled(true);
        irButton.setEnabled(true);
        clearIr.setEnabled(true);
        capture.setEnabled(true);
        try {
            auto prepared = pending.get();
            if (prepared.config.sampleRate != rate.load()) {
                attemptedRate = 0;
                throw std::runtime_error("Device changed while loading; select the model again");
            }
            bool wasMonitoring = monitoring.load();
            devices.removeAudioCallback(this);
            attached = false;
            engine = std::move(prepared.engine); // retired engine destroyed here, on message thread
            engineRate = prepared.config.sampleRate;
            config = std::move(prepared.config);
            irPath = std::move(prepared.ir);
            processingFault.store(false);
            devices.addAudioCallback(this);
            attached = true;
            monitoring.store(wasMonitoring);
            status.setText(config.model.empty() ? "No model — wet path is silent. Load a NAM model."
                                                : juce::String(config.model.filename().string()) + " | " +
                                                      juce::String(engineRate, 0) + " Hz | ready",
                           juce::dontSendNotification);
        } catch (const std::exception &e) {
            status.setText(juce::String("Load failed; previous configuration retained: ") + e.what(),
                           juce::dontSendNotification);
        }
    }
    void audioDeviceAboutToStart(juce::AudioIODevice *d) override {
        monitorRamp.reset(0);
        rate.store(d->getCurrentSampleRate());
        block.store(d->getCurrentBufferSizeSamples());
    }
    void audioDeviceStopped() override {
        rate.store(0);
        monitoring.store(false);
    }
    void audioDeviceError(const juce::String &) override {
        deviceError.store(true);
        monitoring.store(false);
    }
    void audioDeviceIOCallbackWithContext(const float *const *ins, int ni, float *const *outs, int no, int n,
                                          const juce::AudioIODeviceCallbackContext &) override {
        float ip = 0, op = 0;
        int selected = channel.load();
        auto *input = selected < ni ? ins[selected] : nullptr;
        // Capture input first; output buffers may alias input on some devices.
        if (input)
            for (int i = 0; i < n; ++i)
                if (std::isfinite(input[i]))
                    ip = std::max(ip, std::abs(input[i]));
        bool active = monitoring.load() && engine && engineRate == rate.load() && input && no >= 2 &&
                      n <= static_cast<int>(left.size());
        if (active) {
            engine->process(input, left.data(), right.data(), n, parameters());
            monitorRamp.target(1, static_cast<int>(rate.load() * .01));
            for (int i = 0; i < n; ++i) {
                float fade = monitorRamp.next();
                left[i] *= fade;
                right[i] *= fade;
                op = std::max(op, std::abs(left[i]));
            }
            if (engine->meter().fault) {
                processingFault.store(true);
                monitoring.store(false);
            }
        }
        if (!active)
            monitorRamp.reset(0);
        for (int ch = 0; ch < no; ++ch)
            if (outs[ch]) {
                if (active && ch < 2)
                    std::copy_n(ch == 0 ? left.data() : right.data(), n, outs[ch]);
                else
                    std::fill_n(outs[ch], n, 0);
            }
        inPeak.store(ip);
        outPeak.store(op);
    }
    void timerCallback() override {
        finishPreparation();
        if (processingFault.exchange(false))
            status.setText("Non-finite DSP output — muted. Reload the model before monitoring again.",
                           juce::dontSendNotification);
        auto currentRate = rate.load();
        if (currentRate > 0 && currentRate != engineRate && currentRate != attemptedRate &&
            !pending.valid()) {
            attemptedRate = currentRate;
            rebuild(config.model, irPath);
        }
        if (deviceError.exchange(false))
            status.setText(
                "Audio device error/disconnection — monitoring disabled. Re-select your interface.",
                juce::dontSendNotification);
        monitor.setToggleState(monitoring.load(), juce::dontSendNotification);
        auto db = [](float x) { return juce::String(juce::Decibels::gainToDecibels(x, -100.0f), 1); };
        meters.setText("Input " + db(inPeak.load()) + " dBFS     Output " + db(outPeak.load()) +
                           " dBFS     " + juce::String(rate.load(), 0) + " Hz / " +
                           juce::String(block.load()) + " frames",
                       juce::dontSendNotification);
    }
};
class App : public juce::JUCEApplication {
    class Window : public juce::DocumentWindow {
      public:
        Window() : DocumentWindow("LUMEN", juce::Colour(0xff242729), allButtons) {
            setUsingNativeTitleBar(true);
            setContentOwned(new Main, true);
            setResizable(false, false);
            centreWithSize(getWidth(), getHeight());
            setVisible(true);
        }
        void closeButtonPressed() override { juce::JUCEApplication::getInstance()->systemRequestedQuit(); }
    };
    std::unique_ptr<Window> window;

  public:
    const juce::String getApplicationName() override { return "LUMEN"; }
    const juce::String getApplicationVersion() override { return "0.1.0"; }
    void initialise(const juce::String &args) override {
        window = std::make_unique<Window>();
        if (args.contains("--smoke-test"))
            juce::Timer::callAfterDelay(2000, [] { juce::JUCEApplication::getInstance()->quit(); });
    }
    void shutdown() override { window.reset(); }
};
START_JUCE_APPLICATION(App)
