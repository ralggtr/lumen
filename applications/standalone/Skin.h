#pragma once
#include <juce_audio_utils/juce_audio_utils.h>

namespace lumen::ui {
inline const juce::Colour mint{0xff65f6c3}, amber{0xfff0cb67}, silver{0xffe9edeb}, muted{0xff9fa9a5};
inline juce::Font font(float size, bool bold = false) {
    return juce::Font(juce::FontOptions(size, bold ? juce::Font::bold : juce::Font::plain));
}

// Presentation-only skin. Textures are generated once; no assets or GUI calls enter DSP.
class Skin final : public juce::LookAndFeel_V4 {
    juce::Image tolex{juce::Image::RGB, 192, 192, true};

  public:
    Skin() {
        juce::Random random(0x4c554d454e);
        juce::Image::BitmapData pixels(tolex, juce::Image::BitmapData::writeOnly);
        for (int y = 0; y < 192; ++y)
            for (int x = 0; x < 192; ++x) {
                const int ridge = ((x + y * 2) % 7 < 2) ? 10 : 0;
                auto shade = static_cast<juce::uint8>(27 + random.nextInt(16) + ridge);
                pixels.setPixelColour(x, y, juce::Colour(shade, shade, shade));
            }
        setColour(juce::ResizableWindow::backgroundColourId, juce::Colour(0xff171a1b));
        setColour(juce::Label::textColourId, silver);
        setColour(juce::TextButton::textColourOffId, silver);
        setColour(juce::TextButton::textColourOnId, juce::Colour(0xff09281e));
        setColour(juce::ComboBox::backgroundColourId, juce::Colour(0xff161a19));
        setColour(juce::ComboBox::textColourId, silver);
        setColour(juce::ComboBox::outlineColourId, juce::Colour(0xff737b78));
        setColour(juce::PopupMenu::backgroundColourId, juce::Colour(0xff202524));
        setColour(juce::PopupMenu::textColourId, silver);
        setColour(juce::PopupMenu::highlightedBackgroundColourId, mint);
        setColour(juce::PopupMenu::highlightedTextColourId, juce::Colour(0xff09281e));
        setColour(juce::TextEditor::backgroundColourId, juce::Colour(0xff080c0b));
        setColour(juce::TextEditor::textColourId, amber);
        setColour(juce::TextEditor::highlightColourId, mint.withAlpha(0.3f));
        setColour(juce::TextEditor::focusedOutlineColourId, mint);
        setColour(juce::Slider::textBoxTextColourId, amber);
        setColour(juce::Slider::textBoxBackgroundColourId, juce::Colour(0xff090c0b));
        setColour(juce::Slider::textBoxOutlineColourId, juce::Colour(0xff69716c));
        setColour(juce::ListBox::backgroundColourId, juce::Colour(0xff131716));
        setColour(juce::ListBox::textColourId, silver);
        setColour(juce::ScrollBar::thumbColourId, muted);
    }
    void surface(juce::Graphics &g, juce::Rectangle<float> r) {
        g.setTiledImageFill(tolex, 0, 0, 1.0f);
        g.fillRect(r);
    }
    void rack(juce::Graphics &g, juce::Rectangle<float> r, const juce::String &title,
              const juce::String &detail = {}) {
        g.setColour(juce::Colours::black.withAlpha(.7f));
        g.fillRoundedRectangle(r.translated(0, 4), 16);
        g.setTiledImageFill(tolex, 0, 0, 1.0f);
        g.fillRoundedRectangle(r, 16);
        g.setColour(juce::Colour(0xff929793));
        g.drawRoundedRectangle(r.reduced(1), 15, 1.2f);
        g.setColour(juce::Colour(0xff060908));
        g.drawRoundedRectangle(r.reduced(5), 12, 2);
        g.setColour(juce::Colours::white.withAlpha(.16f));
        g.drawRoundedRectangle(r.reduced(7), 10, 1);
        auto inner = r.reduced(12).withTrimmedTop(34);
        g.setGradientFill(juce::ColourGradient(juce::Colour(0xff1b1e1d), inner.getTopLeft(),
                                               juce::Colour(0xff0c100f), inner.getBottomLeft(), false));
        g.fillRoundedRectangle(inner, 10);
        g.setColour(juce::Colour(0xff919794));
        g.drawRoundedRectangle(inner, 10, 1.0f);
        g.setColour(mint);
        juce::Path slash;
        slash.startNewSubPath(r.getX() + 30, r.getY() + 15);
        slash.lineTo(r.getX() + 39, r.getY() + 15);
        slash.lineTo(r.getX() + 29, r.getY() + 32);
        slash.lineTo(r.getX() + 20, r.getY() + 32);
        slash.closeSubPath();
        g.fillPath(slash);
        g.setFont(font(21, true).withExtraKerningFactor(.13f));
        g.setColour(silver);
        g.drawText(title, juce::Rectangle<float>(r.getX() + 54, r.getY() + 10, 450, 28),
                   juce::Justification::centredLeft);
        g.setFont(font(12).withExtraKerningFactor(.1f));
        g.setColour(muted);
        g.drawText(detail, juce::Rectangle<float>(r.getX() + 540, r.getY() + 12, r.getWidth() - 570, 24),
                   juce::Justification::centredRight);
    }
    static void well(juce::Graphics &g, juce::Rectangle<float> r, bool selected = false) {
        g.setGradientFill(juce::ColourGradient(juce::Colour(0xff050807), r.getTopLeft(),
                                               juce::Colour(0xff171c19), r.getBottomLeft(), false));
        g.fillRoundedRectangle(r, 7);
        g.setColour(selected ? mint : juce::Colour(0xff65706a));
        g.drawRoundedRectangle(r, 7, selected ? 1.5f : 1.0f);
    }
    static void face(juce::Graphics &g, juce::Rectangle<float> r, bool on, bool hover, bool down,
                     bool enabled, bool focus) {
        auto top = on ? mint.brighter(.18f) : juce::Colour(0xff363c39);
        auto bottom = on ? mint.darker(.12f) : juce::Colour(0xff0d110f);
        if (down) {
            top = top.darker(.15f);
            bottom = bottom.darker(.15f);
        }
        float alpha = enabled ? 1.0f : .4f;
        g.setColour(juce::Colours::black.withAlpha(.6f));
        g.fillRoundedRectangle(r.translated(0, 2), 8);
        g.setGradientFill(juce::ColourGradient(top.withAlpha(alpha), r.getTopLeft(), bottom.withAlpha(alpha),
                                               r.getBottomLeft(), false));
        g.fillRoundedRectangle(r, 8);
        g.setColour((on || hover || focus ? mint : juce::Colour(0xffa2aaa5)).withAlpha(alpha));
        g.drawRoundedRectangle(r, 8, focus ? 2.0f : 1.0f);
        g.setColour(juce::Colours::white.withAlpha(on ? .3f : .12f));
        g.drawHorizontalLine(static_cast<int>(r.getY() + 2), r.getX() + 8, r.getRight() - 8);
    }
    juce::Font getTextButtonFont(juce::TextButton &, int height) override {
        return font(juce::jmin(16.0f, height * .43f), true);
    }
    void drawButtonBackground(juce::Graphics &g, juce::Button &b, const juce::Colour &, bool hover,
                              bool down) override {
        face(g, b.getLocalBounds().toFloat().reduced(2), b.getToggleState(), hover, down, b.isEnabled(),
             b.hasKeyboardFocus(true));
    }
    void drawToggleButton(juce::Graphics &g, juce::ToggleButton &b, bool hover, bool down) override {
        face(g, b.getLocalBounds().toFloat().reduced(2), b.getToggleState(), hover, down, b.isEnabled(),
             b.hasKeyboardFocus(true));
        g.setColour(
            (b.getToggleState() ? juce::Colour(0xff08261b) : silver).withAlpha(b.isEnabled() ? 1.0f : .4f));
        g.setFont(font(15, true));
        auto r = b.getLocalBounds().reduced(14, 0);
        g.fillEllipse(float(r.getX()), float(r.getCentreY() - 3), 6, 6);
        g.drawFittedText(b.getButtonText(), r.withTrimmedLeft(17), juce::Justification::centred, 1);
    }
    void drawComboBox(juce::Graphics &g, int width, int height, bool down, int, int, int, int,
                      juce::ComboBox &c) override {
        face(g, juce::Rectangle<float>(1, 1, float(width - 2), float(height - 2)), false, c.isMouseOver(),
             down, c.isEnabled(), c.hasKeyboardFocus(true));
        juce::Path p;
        float x = float(width - 22), y = float(height) * .5f;
        p.startNewSubPath(x - 5, y - 3);
        p.lineTo(x, y + 2);
        p.lineTo(x + 5, y - 3);
        g.setColour(silver.withAlpha(c.isEnabled() ? 1.0f : .4f));
        g.strokePath(p, juce::PathStrokeType(1.8f));
    }
    juce::Font getComboBoxFont(juce::ComboBox &) override { return font(15); }
    juce::Label *createSliderTextBox(juce::Slider &s) override {
        auto *label = juce::LookAndFeel_V4::createSliderTextBox(s);
        label->setFont(juce::Font(juce::FontOptions(juce::Font::getDefaultMonospacedFontName(), 23, 0)));
        return label;
    }
    void drawRotarySlider(juce::Graphics &g, int x, int y, int width, int height, float position, float start,
                          float end, juce::Slider &slider) override {
        auto r = juce::Rectangle<float>(float(x), float(y), float(width), float(height)).reduced(11);
        float radius = juce::jmin(r.getWidth(), r.getHeight()) * .5f;
        auto centre = r.getCentre();
        auto angle = start + position * (end - start);
        auto circle = juce::Rectangle<float>(radius * 2, radius * 2).withCentre(centre);
        g.setColour(juce::Colours::black.withAlpha(.8f));
        g.fillEllipse(circle.translated(2, 4));
        juce::Path track, arc;
        track.addCentredArc(centre.x, centre.y, radius, radius, 0, start, end, true);
        arc.addCentredArc(centre.x, centre.y, radius, radius, 0, start, angle, true);
        g.setColour(juce::Colour(0xff47514b));
        g.strokePath(track, juce::PathStrokeType(4));
        g.setColour(mint.withAlpha(slider.isEnabled() ? 1.0f : .3f));
        g.strokePath(arc, juce::PathStrokeType(4));
        circle = circle.reduced(7);
        g.setColour(juce::Colour(0xff080b09));
        g.fillEllipse(circle.expanded(3));
        g.setColour(silver.withAlpha(.65f));
        g.drawEllipse(circle.expanded(1), 1);
        g.setGradientFill(juce::ColourGradient(juce::Colour(0xfff1f2ef), circle.getTopLeft(),
                                               juce::Colour(0xff626a65), circle.getBottomRight(), false));
        g.fillEllipse(circle);
        const float faceRadius = circle.getWidth() * .5f;
        for (int i = 0; i < 120; ++i) {
            float a = juce::MathConstants<float>::twoPi * i / 120;
            float shine = .08f + .15f * std::abs(std::cos(a * 2));
            g.setColour((i % 2 ? juce::Colours::white : juce::Colours::black).withAlpha(shine));
            g.drawLine(centre.x, centre.y, centre.x + std::sin(a) * faceRadius,
                       centre.y + std::cos(a) * faceRadius, .5f);
        }
        g.setColour(juce::Colour(0xffe2e6e1));
        g.drawEllipse(circle.reduced(2), 1);
        auto tip = centre.getPointOnCircumference(faceRadius - 3, angle);
        auto base = centre.getPointOnCircumference(faceRadius * .35f, angle);
        g.setColour(juce::Colour(0xff12261b));
        g.drawLine({base, tip}, 3);
        g.setColour(mint);
        g.fillEllipse(tip.x - 2, tip.y - 2, 4, 4);
        if (slider.hasKeyboardFocus(true)) {
            g.setColour(mint);
            g.drawEllipse(circle.expanded(5), 1);
        }
    }
};

class Meter final : public juce::Component {
    float level = 0;
    juce::String caption;

  public:
    explicit Meter(juce::String text) : caption(std::move(text)) {
        setAccessible(true);
        setTitle(caption + " peak meter");
    }
    void setLevel(float v) {
        // UI-only decay; never changes the signal or the audio-thread meter.
        level = juce::jmax(v, level * .78f);
        setDescription(caption + " " + juce::String(juce::Decibels::gainToDecibels(level, -60.0f), 1) +
                       " dBFS");
        repaint();
    }
    void paint(juce::Graphics &g) override {
        g.setFont(font(11, true));
        g.setColour(muted);
        g.drawText(caption, 0, 0, 28, 20, juce::Justification::centredLeft);
        float db = juce::Decibels::gainToDecibels(level, -60.0f);
        int lit = level > 0 ? juce::jlimit(0, 18, int(std::ceil((db + 60) / 60 * 18))) : 0;
        float step = (getWidth() - 31.0f) / 18;
        for (int i = 0; i < 18; ++i) {
            auto colour = i == 17 ? juce::Colour(0xffff8878) : (i > 14 ? amber : mint);
            g.setColour(i < lit ? colour : juce::Colour(0xff303b35));
            g.fillRect(31.0f + i * step, 3.0f, step - 2, 14.0f);
        }
    }
};
} // namespace lumen::ui
