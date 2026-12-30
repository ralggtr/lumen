#include "Skin.h"
#include "adapters/juce/Wav.h"
#include "engine/core/Engine.h"
#include <atomic>
#include <future>
#include <juce_audio_utils/juce_audio_utils.h>

class AudioSettingsWindow final : public juce::DocumentWindow {
  public:
    AudioSettingsWindow(juce::AudioDeviceSelectorComponent &selector, lumen::ui::Skin &skin)
        : DocumentWindow("LUMEN / Audio settings", juce::Colour(0xff171b19), closeButton) {
        setLookAndFeel(&skin);
        setUsingNativeTitleBar(true);
        selector.setSize(580, 560);
        setContentNonOwned(&selector, true);
        setResizable(false, false);
        centreWithSize(getWidth(), getHeight());
    }
    ~AudioSettingsWindow() override {
        clearContentComponent();
        setLookAndFeel(nullptr);
    }
    void closeButtonPressed() override { setVisible(false); }
};

class Main : public juce::Component, private juce::AudioIODeviceCallback, private juce::Timer {
    lumen::ui::Skin skin; // Outlives every component using this look-and-feel.
    juce::TooltipWindow tooltips{this, 650};
    juce::AudioDeviceManager devices;
    juce::AudioDeviceSelectorComponent selector{devices, 0, 2, 0, 2, false, false, true, false};
    juce::Slider inputGain, outputGain;
    juce::TextButton modelButton{"LOAD NAM"}, irButton{"LOAD IR"}, clearIr{"REMOVE IR"},
        enable{"ENABLE INPUT"}, settingsButton{"AUDIO SETTINGS"};
    juce::ToggleButton monitor{"MONITOR"}, bypass{"TRUE BYPASS"}, cabinetBypass{"CABINET BYPASS"};
    juce::ComboBox capture, inputChannel;
    juce::Label status, modelName, modelDetails, cabinetName, deviceSummary;
    lumen::ui::Meter inputMeter{"IN"}, outputMeter{"OUT"};
    std::unique_ptr<AudioSettingsWindow> settingsWindow;
    float uiScale = 1;
    juce::Point<float> uiOrigin;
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
        setLookAndFeel(&skin);
        for (auto *label : {&status, &modelName, &modelDetails, &cabinetName, &deviceSummary}) {
            label->setFont(lumen::ui::font(14));
            label->setColour(juce::Label::textColourId, lumen::ui::muted);
        }
        modelName.setFont(lumen::ui::font(24, true));
        modelName.setColour(juce::Label::textColourId, lumen::ui::silver);
        modelName.setText("Select your amplifier", juce::dontSendNotification);
        modelDetails.setText("Load a local NAM capture to begin.", juce::dontSendNotification);
        cabinetName.setFont(lumen::ui::font(17, true));
        cabinetName.setColour(juce::Label::textColourId, lumen::ui::silver);
        cabinetName.setText("No cabinet IR loaded", juce::dontSendNotification);
        for (auto *slider : {&inputGain, &outputGain}) {
            slider->setRange(-60, 24, 0.1);
            slider->setSliderStyle(juce::Slider::RotaryHorizontalVerticalDrag);
            slider->setRotaryParameters(juce::MathConstants<float>::pi * 1.25f,
                                        juce::MathConstants<float>::pi * 2.75f, true);
            slider->setTextBoxStyle(juce::Slider::TextBoxBelow, false, 136, 34);
            slider->setColour(juce::Slider::textBoxTextColourId, lumen::ui::amber);
            slider->setColour(juce::Slider::textBoxBackgroundColourId, juce::Colour(0xff090c0b));
            slider->setColour(juce::Slider::textBoxOutlineColourId, juce::Colour(0xff69716c));
            slider->setTextValueSuffix(" dB");
            slider->setNumDecimalPlacesToDisplay(1);
            slider->setDoubleClickReturnValue(true, slider == &inputGain ? 0.0 : -24.0);
        }
        inputGain.setTitle("Input drive");
        outputGain.setTitle("Master output");
        inputGain.setTooltip("Input drive before NAM. Double-click to reset to 0 dB.");
        outputGain.setTooltip("Listening volume after cabinet. Double-click to reset to -24 dB.");
        bypass.setTooltip("Unity dry signal: true bypass ignores both gain trims.");
        monitor.setTooltip(
            "Enable monitoring after selecting your guitar input. Start with listening volume low.");
        cabinetBypass.setTooltip("Bypass the cabinet while retaining its processing state.");
        settingsButton.onClick = [this] {
            if (!settingsWindow)
                settingsWindow = std::make_unique<AudioSettingsWindow>(selector, skin);
            settingsWindow->setVisible(true);
            settingsWindow->toFront(true);
        };
        outputGain.setValue(-24);
        inputGain.onValueChange = [this] { inputDb.store(static_cast<float>(inputGain.getValue())); };
        outputGain.onValueChange = [this] { outputDb.store(static_cast<float>(outputGain.getValue())); };
        monitor.onClick = [this] { monitoring.store(monitor.getToggleState()); };
        bypass.onClick = [this] { globalBypass.store(bypass.getToggleState()); };
        cabinetBypass.onClick = [this] { cabBypass.store(cabinetBypass.getToggleState()); };
        capture.addItem("Unknown capture", 1);
        capture.addItem("Amplifier only", 2);
        capture.addItem("Full rig / cabinet included", 3);
        capture.setSelectedId(1);
        capture.onChange = [this] {
            if (!irPath.empty() && capture.getSelectedId() != 2) {
                capture.setSelectedId(2, juce::dontSendNotification);
                status.setText("Remove the cabinet IR before changing capture classification",
                               juce::dontSendNotification);
            }
        };
        inputChannel.addItem("First enabled input", 1);
        inputChannel.addItem("Second enabled input", 2);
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
                 &inputGain, &outputGain, &modelButton, &irButton, &clearIr, &enable, &settingsButton,
                 &monitor, &bypass, &cabinetBypass, &capture, &inputChannel, &status, &modelName,
                 &modelDetails, &cabinetName, &deviceSummary, &inputMeter, &outputMeter})
            addAndMakeVisible(c);
        inputGain.sendLookAndFeelChange();
        outputGain.sendLookAndFeelChange();
        setSize(1200, 750);
        auto error = devices.initialise(0, 2, nullptr, true);
        devices.addAudioCallback(this);
        attached = true;
        status.setText(error.isEmpty() ? "Muted - enable input, select interface, load NAM, then enable "
                                         "Monitor. True bypass ignores trims."
                                       : error,
                       juce::dontSendNotification);
        startTimerHz(15);
    }
    ~Main() override {
        stopTimer();
        settingsWindow.reset();
        setLookAndFeel(nullptr);
        if (attached)
            devices.removeAudioCallback(this);
        engine.reset();
        devices.closeAudioDevice();
    }
    void paint(juce::Graphics &g) override {
        using namespace lumen::ui;
        g.fillAll(juce::Colour(0xff0b0e0c));
        g.addTransform(juce::AffineTransform::scale(uiScale).translated(uiOrigin.x, uiOrigin.y));
        skin.surface(g, {0, 0, 1280, 800});
        g.setColour(juce::Colours::black.withAlpha(.45f));
        g.fillRect(0, 0, 1280, 66);
        g.setColour(juce::Colour(0xff8b928d));
        g.drawHorizontalLine(66, 0, 1280);
        auto text = [&](juce::String value, juce::Rectangle<float> r, float size,
                        juce::Colour colour = silver, bool bold = false,
                        juce::Justification justification = juce::Justification::centredLeft) {
            g.setColour(colour);
            g.setFont(font(size, bold));
            g.drawText(value, r, justification);
        };
        g.setFont(font(30, true).withExtraKerningFactor(.2f));
        g.setColour(silver);
        g.drawText("LUMEN", 24, 11, 180, 44, juce::Justification::centredLeft);
        g.setColour(muted);
        g.drawVerticalLine(208, 17, 49);
        text("NEURAL GUITAR ENGINE", {230, 20, 270, 27}, 14, silver, true);
        Skin::well(g, {514, 16, 262, 34});
        text("STANDALONE  /  AMPLIFIER", {525, 20, 240, 26}, 12, muted, true, juce::Justification::centred);
        skin.rack(g, {10, 80, 1260, 280}, "NEURAL AMPLIFIER", "NAM MODELS  /  MONO TO STEREO");
        skin.rack(g, {10, 374, 1260, 180}, "CABINET STUDIO", "IMPULSE RESPONSE");
        skin.rack(g, {10, 568, 1260, 170}, "AUDIO & OUTPUT");
        text("INPUT MONITOR", {48, 149, 166, 25}, 14, silver, true, juce::Justification::centred);
        text("Start with listening", {46, 262, 170, 22}, 13, muted, false, juce::Justification::centred);
        text("volume low.", {46, 282, 170, 22}, 13, muted, false, juce::Justification::centred);
        g.setColour(juce::Colour(0xff65706a));
        g.drawVerticalLine(230, 146, 330);
        g.drawVerticalLine(986, 146, 330);
        text("AMPLIFIER MODEL", {260, 150, 600, 25}, 14, muted, true);
        Skin::well(g, {258, 184, 690, 56});
        text("INPUT DRIVE", {1020, 144, 214, 25}, 14, silver, true, juce::Justification::centred);
        text("CABINET IR", {44, 431, 460, 23}, 13, muted, true);
        Skin::well(g, {44, 458, 464, 38});
        text("CAPTURE TYPE", {548, 431, 330, 23}, 13, muted, true);
        text("IR requires an amplifier-only capture.", {548, 506, 390, 22}, 12, muted);
        text("MONO GUITAR INPUT", {246, 624, 330, 23}, 13, muted, true);
        text("MASTER OUT", {1068, 581, 154, 23}, 13, silver, true, juce::Justification::centred);
        g.setColour(juce::Colour(0xff65706a));
        g.drawVerticalLine(1030, 628, 720);
        text("True bypass passes dry input at unity and ignores both trims.", {44, 703, 760, 21}, 12, muted);
        g.setColour(juce::Colour(0xff68716b));
        g.drawHorizontalLine(781, 240, 390);
        g.drawHorizontalLine(781, 890, 1040);
        text("Concept and Design by @rolandolopez_gtr", {398, 768, 484, 26}, 14, silver, false,
             juce::Justification::centred);
    }
    void resized() override {
        uiScale = juce::jmin(getWidth() / 1280.0f, getHeight() / 800.0f);
        uiOrigin = {(getWidth() - 1280 * uiScale) * .5f, (getHeight() - 800 * uiScale) * .5f};
        auto place = [&](juce::Component &component, int x, int y, int w, int h) {
            component.setTransform({});
            component.setBounds(x, y, w, h);
            component.setTransform(juce::AffineTransform::scale(uiScale).translated(uiOrigin.x, uiOrigin.y));
        };
        place(settingsButton, 800, 16, 146, 35);
        place(inputMeter, 970, 13, 136, 28);
        place(outputMeter, 1126, 13, 136, 28);
        place(monitor, 52, 193, 162, 52);
        place(modelName, 270, 190, 666, 43);
        place(modelDetails, 260, 246, 690, 24);
        place(modelButton, 258, 284, 170, 39);
        place(bypass, 446, 284, 196, 39);
        place(inputGain, 1040, 175, 174, 158);
        place(cabinetName, 52, 460, 448, 34);
        place(irButton, 44, 506, 136, 31);
        place(clearIr, 192, 506, 136, 31);
        place(capture, 548, 459, 340, 38);
        place(cabinetBypass, 940, 459, 280, 38);
        place(enable, 44, 650, 180, 39);
        place(inputChannel, 246, 650, 312, 39);
        place(deviceSummary, 590, 638, 424, 60);
        place(outputGain, 1068, 614, 154, 110);
        place(status, 28, 740, 1224, 29);
    }
    // Render the actual component tree for visual review; no screen-capture permission or fake controls.
    bool savePreview(const juce::File &file, float scale, bool audioSettings) {
        if (audioSettings)
            settingsButton.onClick();
        auto image = audioSettings ? selector.createComponentSnapshot(selector.getLocalBounds(), true, scale)
                                   : createComponentSnapshot(getLocalBounds(), true, scale);
        auto stream = file.createOutputStream();
        if (!stream || !stream->setPosition(0) || stream->truncate().failed())
            return false;
        return juce::PNGImageFormat().writeImageToStream(image, *stream);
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
        status.setText("Preparing model and cabinet in background...", juce::dontSendNotification);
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
            modelName.setText(config.model.empty() ? "Select your amplifier"
                                                   : juce::String(config.model.stem().string()),
                              juce::dontSendNotification);
            modelName.setTooltip(juce::String(config.model.string()));
            modelDetails.setText(config.model.empty()
                                     ? "Load a local NAM capture to begin."
                                     : juce::String(engine->metadata().architecture) + "  /  " +
                                           juce::String(engineRate, 0) + " Hz  /  mono capture",
                                 juce::dontSendNotification);
            cabinetName.setText(irPath.empty() ? "No cabinet IR loaded"
                                               : juce::String(irPath.filename().string()),
                                juce::dontSendNotification);
            cabinetName.setTooltip(juce::String(irPath.string()));
            processingFault.store(false);
            devices.addAudioCallback(this);
            attached = true;
            monitoring.store(wasMonitoring);
            status.setText(config.model.empty() ? "No amplifier loaded. Load a NAM model to start playing."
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
            status.setText("Non-finite DSP output - muted. Reload the model before monitoring again.",
                           juce::dontSendNotification);
        auto currentRate = rate.load();
        if (currentRate > 0 && currentRate != engineRate && currentRate != attemptedRate &&
            !pending.valid()) {
            attemptedRate = currentRate;
            rebuild(config.model, irPath);
        }
        if (deviceError.exchange(false))
            status.setText(
                "Audio device error/disconnection - monitoring disabled. Re-select your interface.",
                juce::dontSendNotification);
        monitor.setToggleState(monitoring.load(), juce::dontSendNotification);
        inputMeter.setLevel(inPeak.load());
        outputMeter.setLevel(outPeak.load());
        auto *device = devices.getCurrentAudioDevice();
        deviceSummary.setText(device ? device->getName() + "\n" + juce::String(rate.load(), 0) + " Hz  /  " +
                                           juce::String(block.load()) + " frames"
                                     : "No audio device selected",
                              juce::dontSendNotification);
    }
};
class App : public juce::JUCEApplication {
    class Window : public juce::DocumentWindow {
      public:
        Window() : DocumentWindow("LUMEN", juce::Colour(0xff242729), allButtons) {
            setUsingNativeTitleBar(true);
            setContentOwned(new Main, true);
            setResizable(true, false);
            setResizeLimits(960, 600, 1920, 1200);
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
        if (args.contains("--ui-preview")) {
            auto tokens = juce::StringArray::fromTokens(args, true);
            int index = tokens.indexOf("--ui-preview");
            if (index + 1 < tokens.size()) {
                auto path =
                    juce::File::getCurrentWorkingDirectory().getChildFile(tokens[index + 1].unquoted());
                juce::Timer::callAfterDelay(750, [this, path, args] {
                    auto *main = static_cast<Main *>(window->getContentComponent());
                    if (args.contains("--ui-small"))
                        main->setSize(960, 600);
                    bool ok = main->savePreview(path, 2.0f, args.contains("--ui-settings"));
                    setApplicationReturnValue(ok ? 0 : 1);
                    quit();
                });
            } else {
                setApplicationReturnValue(1);
                quit();
            }
        }
        if (args.contains("--smoke-test"))
            juce::Timer::callAfterDelay(2000, [] { juce::JUCEApplication::getInstance()->quit(); });
    }
    void shutdown() override { window.reset(); }
};
START_JUCE_APPLICATION(App)
