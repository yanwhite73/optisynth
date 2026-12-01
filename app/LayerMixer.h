#pragma once
// Request 234: the layer mixer. One strip per layer (A–D): what it plays, a fader,
// pan, mute, solo, Keys (plays from the keyboard while another layer is selected),
// a post-fader meter, Edit and Clear. Values live in the Player's atomics.
#include <JuceHeader.h>
#include "../src/modular/player.h"

namespace optiui {
class LayerMixer final : public juce::Component, private juce::Timer {
public:
    std::function<juce::String(int)> layerName;   // empty when the layer is free
    std::function<int()> selectedLayer;
    std::function<void(int)> editLayer, clearLayer;
    std::function<void()> changed;                // a mixer value moved (the set is unsaved)

    explicit LayerMixer(optisynth::Player& player) : player_(player) {
        for (int i = 0; i < kLayers; ++i) {
            auto& s = strips_[size_t(i)];
            s.edit.setButtonText(juce::String::charToString(juce::juce_wchar('A' + i)));
            s.edit.onClick = [this, i] { if (editLayer) editLayer(i); refresh(); };
            s.edit.setTooltip("Edit layer " + juce::String::charToString(juce::juce_wchar('A' + i)));
            s.level.setSliderStyle(juce::Slider::LinearVertical);
            s.level.setRange(0, 1.5, .01); s.level.setDoubleClickReturnValue(true, 1);
            s.level.setTextBoxStyle(juce::Slider::TextBoxBelow, false, 52, 18);
            s.level.setScrollWheelEnabled(false);
            s.level.onValueChange = [this, i] { player_.mix(i).level = float(strips_[size_t(i)].level.getValue()); if (changed) changed(); };
            s.pan.setSliderStyle(juce::Slider::LinearHorizontal);
            s.pan.setRange(-1, 1, .01); s.pan.setDoubleClickReturnValue(true, 0);
            s.pan.setTextBoxStyle(juce::Slider::NoTextBox, false, 0, 0);
            s.pan.setScrollWheelEnabled(false);
            s.pan.setTooltip("Pan (double-click to centre)");
            s.pan.onValueChange = [this, i] { player_.mix(i).pan = float(strips_[size_t(i)].pan.getValue()); if (changed) changed(); };
            toggle(s.mute, "M", "Mute this layer", [this, i](bool v) { player_.mix(i).mute = v; });
            toggle(s.solo, "S", "Solo: only soloed layers sound", [this, i](bool v) { player_.mix(i).solo = v; });
            toggle(s.keys, "Keys", "Play this layer from the keyboard as well as the layer you are editing", [this, i](bool v) { player_.mix(i).keys = v; });
            s.clear.setButtonText("Clear"); s.clear.setTooltip("Stop this layer and free it");
            s.clear.onClick = [this, i] { if (clearLayer) clearLayer(i); refresh(); };
            for (juce::Component* c : {static_cast<juce::Component*>(&s.edit), static_cast<juce::Component*>(&s.level), static_cast<juce::Component*>(&s.pan),
                                       static_cast<juce::Component*>(&s.mute), static_cast<juce::Component*>(&s.solo),
                                       static_cast<juce::Component*>(&s.keys), static_cast<juce::Component*>(&s.clear)})
                addAndMakeVisible(c);
        }
        setSize(kLayers * kStrip + 24, 392);
        refresh();
        startTimerHz(24);
    }
    void refresh() {
        const int selected = selectedLayer ? selectedLayer() : 0;
        for (int i = 0; i < kLayers; ++i) {
            auto& s = strips_[size_t(i)];
            const auto& m = player_.mix(i);
            const bool loaded = m.loaded.load();
            s.level.setValue(m.level.load(), juce::dontSendNotification);
            s.pan.setValue(m.pan.load(), juce::dontSendNotification);
            s.mute.setToggleState(m.mute.load(), juce::dontSendNotification);
            s.solo.setToggleState(m.solo.load(), juce::dontSendNotification);
            s.keys.setToggleState(m.keys.load() || i == selected, juce::dontSendNotification);
            s.keys.setEnabled(loaded && i != selected);
            for (juce::Component* c : {static_cast<juce::Component*>(&s.level), static_cast<juce::Component*>(&s.pan),
                                       static_cast<juce::Component*>(&s.mute), static_cast<juce::Component*>(&s.solo)})
                c->setEnabled(loaded);
            s.clear.setEnabled(loaded);   // request 239: any layer, including the one being edited, can be emptied
            s.edit.setToggleState(i == selected, juce::dontSendNotification);
        }
        repaint();
    }
    juce::Button& muteButton(int layer) { return strips_[size_t(layer)].mute; }
    juce::Slider& levelSlider(int layer) { return strips_[size_t(layer)].level; }
    void resized() override {
        for (int i = 0; i < kLayers; ++i) {
            auto& s = strips_[size_t(i)];
            const int x = 12 + i * kStrip, w = kStrip - 12;
            s.edit.setBounds(x, 10, w, 28);
            s.level.setBounds(x + 4, 74, w - 34, 190);
            s.pan.setBounds(x, 272, w, 20);
            s.mute.setBounds(x, 300, w / 2 - 2, 24); s.solo.setBounds(x + w / 2 + 2, 300, w / 2 - 2, 24);
            s.keys.setBounds(x, 328, w, 24);
            s.clear.setBounds(x, 358, w, 24);
        }
    }
    void paint(juce::Graphics& g) override {
        g.fillAll(juce::Colour(0xff1f2427));
        const int selected = selectedLayer ? selectedLayer() : 0;
        for (int i = 0; i < kLayers; ++i) {
            const int x = 12 + i * kStrip, w = kStrip - 12;
            const auto name = layerName ? layerName(i) : juce::String();
            if (i == selected) { g.setColour(juce::Colour(0xff86b9c7).withAlpha(.16f)); g.fillRoundedRectangle(float(x - 4), 4.f, float(w + 8), 384.f, 6.f); }
            g.setColour(name.isEmpty() ? juce::Colour(0xff7d878c) : juce::Colour(0xffe8e5d8));
            g.setFont(juce::Font(juce::FontOptions(11)));
            g.drawFittedText(name.isEmpty() ? juce::String("Empty") : name, x, 42, w, 28, juce::Justification::centredTop, 2);
            // Post-fader meter beside the fader, -48 to 0 dB.
            const float peak = shown_[size_t(i)];
            const float db = peak > 0 ? 20.f * std::log10(peak) : -100.f;
            const float fill = std::clamp((db + 48.f) / 48.f, 0.f, 1.f);
            const juce::Rectangle<float> bar(float(x + w - 22), 80.f, 10.f, 160.f);
            g.setColour(juce::Colour(0xff2c3337)); g.fillRect(bar);
            g.setColour(db > -3 ? juce::Colour(0xffdd947c) : juce::Colour(0xff86b9c7));
            g.fillRect(bar.withTop(bar.getBottom() - bar.getHeight() * fill));
        }
        g.setColour(juce::Colour(0xff9aa3a8)); g.setFont(juce::Font(juce::FontOptions(10)));
        g.drawText("L  PAN  R", 12, 286, kLayers * kStrip, 12, juce::Justification::centredLeft);
    }
private:
    static constexpr int kLayers = optisynth::Player::layerCount, kStrip = 128;
    struct Strip { juce::TextButton edit, mute, solo, keys, clear; juce::Slider level, pan; };
    optisynth::Player& player_;
    std::array<Strip, kLayers> strips_;
    std::array<float, kLayers> shown_{};
    void toggle(juce::TextButton& b, const juce::String& text, const juce::String& tip, std::function<void(bool)> f) {
        b.setButtonText(text); b.setTooltip(tip); b.setClickingTogglesState(true);
        b.setColour(juce::TextButton::buttonOnColourId, juce::Colour(0xffe0a458));
        b.setColour(juce::TextButton::textColourOnId, juce::Colour(0xff1c2125));
        b.onClick = [this, &b, f] { f(b.getToggleState()); if (changed) changed(); };
    }
    void timerCallback() override {
        for (int i = 0; i < kLayers; ++i) {
            const float p = player_.mix(i).peak.load();
            shown_[size_t(i)] = std::max(p, shown_[size_t(i)] * .85f); // falls about 25 dB a second
        }
        repaint(0, 70, getWidth(), 180);
    }
};
} // namespace optiui
