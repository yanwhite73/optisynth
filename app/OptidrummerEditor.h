#pragma once
// Optidrummer editor (requests 231–232): kit, parts, a 12-lane grid with playheads,
// the selected lane's generators and macros, and the song. Edits publish whole
// pattern snapshots; the sound keeps playing. Design: docs/architecture/DRUM_MACHINE.md §8.
#include <JuceHeader.h>
#include "../src/modular/drum_machine_module.h"
#include "../src/drum/drum_kits.h"

namespace optiui {
using namespace optisynth;

namespace drumui {
inline juce::Colour bg() { return juce::Colour(0xff1c2125); }
inline juce::Colour raised() { return juce::Colour(0xff252b30); }
inline juce::Colour line() { return juce::Colour(0xff3a4247); }
inline juce::Colour text() { return juce::Colour(0xffe8e5d8); }
inline juce::Colour dim() { return juce::Colour(0xff9aa3a8); }
inline juce::Colour accent() { return juce::Colour(0xff86b9c7); }
inline juce::Colour amber() { return juce::Colour(0xffe0a458); }
inline juce::Colour peach() { return juce::Colour(0xffdd947c); }
inline juce::Colour roleColour(drum::Role r) {
    using drum::Role;
    switch (r) {
    case Role::Kick: case Role::Gallop: case Role::GhostKick: case Role::Doum: case Role::Bayan: return peach();
    case Role::Hats: case Role::Ride: case Role::Shaker: return accent();
    case Role::Clap: case Role::Rim: case Role::Tak: case Role::Slap: case Role::Dayan: return amber();
    case Role::Ghost: case Role::Other: return juce::Colour(0xffa79bd0);
    default: return juce::Colour(0xffb7c98a);
    }
}
struct KitInfo {
    std::vector<std::string> names;
    std::vector<drum::Role> roles;
    std::vector<int> articulations;
    drum::Cycle cycle;
};
inline KitInfo kitInfo(int kit) {
    const auto names = drum::factoryKitNames();
    const auto k = drum::factoryKit(names[size_t(std::clamp(kit, 0, int(names.size()) - 1))], [](const std::string&) { return drum::SamplePtr{}; });
    KitInfo info; info.cycle = k.cycle;
    for (const auto& l : k.lanes) {
        info.names.push_back(l.name); info.roles.push_back(l.role);
        int count = 0;
        for (const auto& v : l.voices) count += v.layers[0].source != drum::Source::Off || v.layers[1].source != drum::Source::Off
                                                || v.layers[2].source != drum::Source::Off;
        info.articulations.push_back(std::max(1, count));
    }
    return info;
}
inline void text(juce::Graphics& g, const juce::String& s, int x, int y, int w, int h, float size, juce::Colour c,
                 juce::Justification j = juce::Justification::centredLeft) {
    g.setColour(c); g.setFont(juce::Font(juce::FontOptions(size))); g.drawText(s, x, y, w, h, j);
}
} // namespace drumui

class DrumEditor final : public juce::Component, private juce::Timer {
public:
    std::function<void(const drum::Arrangement&)> dataChanged;
    std::function<void(const std::string&, float)> parameterChanged;
    std::function<void(int)> kitChanged;
    std::function<void()> onPlay;
    std::function<double()> getTempo;
    std::function<void(double)> changeTempo;

    DrumEditor(drum::Arrangement data, std::shared_ptr<Controls> controls, std::map<std::string, float> values)
        : data_(std::move(data)), controls_(std::move(controls)), values_(std::move(values)) {
        setWantsKeyboardFocus(true);
        for (const auto& p : drumMachinePanel().parameters) if (!values_.count(p.id)) values_[p.id] = p.initial;
        info_ = drumui::kitInfo(kit());
        for (const auto& n : drum::factoryKitNames()) kit_.addItem(n, kit_.getNumItems() + 1);
        kit_.onChange = [this] { const int k = kit_.getSelectedId() - 1; if (k >= 0 && k != kit() && kitChanged) kitChanged(k); };
        kit_.setTooltip("Choosing a kit loads its sounds and its patterns");
        addAndMakeVisible(kit_);
        plays_.onChange = [this] { parameter("part", float(plays_.getSelectedId() - 1)); };
        plays_.setTooltip("What plays with the transport: the song, or one part on a loop");
        addAndMakeVisible(plays_);
        button(play_, "PLAY", [this] { if (onPlay) onPlay(); grabKeyboardFocus(); });
        button(fill_, "HOLD FILL", [] {});
        fill_.onStateChange = [this] { const float v = fill_.isDown() ? 1.f : 0.f; if (v != get("fill")) parameter("fill", v); };
        button(undo_, "Undo", [this] { undo(); });
        button(redo_, "Redo", [this] { redo(); });
        button(newPart_, "Copy to new part", [this] { copyPart(); });
        button(deletePart_, "Delete part", [this] { deletePart(); });
        for (int p = 0; p < drum::kMaxParts; ++p) button(parts_[size_t(p)], drum::partLetter(p), [this, p] { selectPart(p); });
        slider(tempo_, "TEMPO", 20, 300, .1, [this](double v) { if (changeTempo) changeTempo(v); });
        slider(level_, "LEVEL", 0, 2, .01, [this](double v) { parameter("level", float(v)); });
        // Inspector: pattern shape.
        slider(length_, "LENGTH", 1, 64, 1, [this](double v) { edit([&] { lane().length = int(v); }); });
        for (const auto& r : rates()) rate_.addItem(r.first, rate_.getNumItems() + 1);
        rate_.onChange = [this] { const int i = rate_.getSelectedId() - 1; if (i >= 0) edit([&] { lane().stepBeats = rates()[size_t(i)].second; }); };
        addAndMakeVisible(rate_);
        slider(hits_, "EUCLID HITS", 0, 64, 1, [](double) {});
        slider(rotate_, "ROTATE", 0, 63, 1, [](double) {});
        button(euclid_, "Write Euclid", [this] { edit([&] { auto& l = lane(); const int len = std::max(1, l.length); l.clear(); l.length = len;
            drum::writeEuclid(l, std::min(int(hits_.slider.getValue()), len), int(rotate_.slider.getValue()), .75f, .2f); }); });
        button(idiom_, "Role pattern", [this] { writeIdiom(); });
        button(clear_, "Clear lane", [this] { edit([&] { const int len = lane().length; lane().clear(); lane().length = len; lane().evolve = {}; }); });
        // Inspector: evolution.
        slider(liveMin_, "LIVE EUCLID FROM", 0, 64, 1, [this](double v) { edit([&] { lane().evolve.euclidMin = int(v); }); });
        slider(liveMax_, "TO (0 = OFF)", 0, 64, 1, [this](double v) { edit([&] { lane().evolve.euclidMax = int(v); lane().evolve.euclidMin = std::min(lane().evolve.euclidMin, int(v)); }); });
        slider(livePeriod_, "OVER CYCLES", 1, 64, 1, [this](double v) { edit([&] { lane().evolve.euclidPeriod = float(v); }); });
        slider(rotateEvery_, "ROTATE EVERY (LOOPS)", 0, 16, 1, [this](double v) { edit([&] { lane().evolve.rotateEvery = int(v); }); });
        slider(density_, "DENSITY SWELL", 0, 1, .01, [this](double v) { edit([&] { lane().evolve.density = float(v); }); });
        slider(densityPeriod_, "SWELL CYCLES", 1, 64, 1, [this](double v) { edit([&] { lane().evolve.densityPeriod = float(v); }); });
        // Inspector: the lane's sound.
        static const char* macroNames[6] = {"tune", "decay", "tone", "snap", "blend", "drive"};
        for (int m = 0; m < 6; ++m)
            slider(macros_[size_t(m)], juce::String(macroNames[m]).toUpperCase(), m == 0 ? -24 : m == 5 ? 0 : -1, m == 0 ? 24 : 1, m == 0 ? .1 : .01,
                   [this, m](double v) { parameter(drumLaneKey(lane_, macroNames[m]), float(v)); });
        slider(laneLevel_, "LANE LEVEL", 0, 2, .01, [this](double v) { parameter(drumLaneKey(lane_, "level"), float(v)); });
        // Song.
        button(addEntry_, "Add entry", [this] { edit([&] { if (data_.song.size() < size_t(drum::kMaxSongEntries)) {
            data_.song.insert(data_.song.begin() + std::min<long>(long(entry_) + 1, long(data_.song.size())), drum::SongEntry{part_, 4, false});
            entry_ = std::min(entry_ + 1, int(data_.song.size()) - 1); } }); });
        button(removeEntry_, "Remove entry", [this] { edit([&] { if (data_.song.size() > 1) { data_.song.erase(data_.song.begin() + entry_);
            entry_ = std::clamp(entry_, 0, int(data_.song.size()) - 1); } }); });
        button(entryPart_, "Part", [this] { edit([&] { auto& e = entry(); e.part = (e.part + 1) % int(data_.parts.size()); }); });
        button(shorter_, "-", [this] { edit([&] { entry().cycles = std::max(1, entry().cycles - 1); }); });
        button(longer_, "+", [this] { edit([&] { entry().cycles = std::min(999, entry().cycles + 1); }); });
        button(entryFill_, "Fill", [this] { edit([&] { entry().fill = !entry().fill; }); });
        refresh();
        setSize(1280, 860);
        startTimerHz(30);
    }
    void setData(const drum::Arrangement& data) { data_ = data; part_ = std::clamp(part_, 0, int(data_.parts.size()) - 1);
        entry_ = std::clamp(entry_, 0, int(data_.song.size()) - 1); refresh(); }
    void setValue(const std::string& key, float value) {
        values_[key] = value;
        if (key == "kit") info_ = drumui::kitInfo(kit());
        refresh();
    }
    void setActive(bool active) { active_ = active; play_.setButtonText(active ? "STOP" : "PLAY"); repaint(); }
    void setTempoDisplay(double tempo) { tempo_.slider.setValue(tempo, juce::dontSendNotification); }
    const drum::Arrangement& data() const { return data_; }
    int editingPart() const { return part_; }
    int selectedLane() const { return lane_; }
    void selectPart(int p) { part_ = std::clamp(p, 0, int(data_.parts.size()) - 1); refresh(); }
    void selectLane(int l) { lane_ = std::clamp(l, 0, lanes() - 1); refresh(); }
    void toggleStep(int l, int step, const juce::ModifierKeys& mods = {}) {
        if (l < 0 || l >= lanes()) return;
        selectLane(l);
        edit([&] {
            auto& s = lane().steps[size_t(std::clamp(step, 0, drum::kMaxSteps - 1))];
            if (mods.isPopupMenu()) { // next articulation (turns the step on)
                const int count = info_.articulations[size_t(l)];
                s.artic = uint8_t(s.on() ? (s.artic + 1) % count : 0); if (!s.on()) s.velocity = .8f;
            } else if (mods.isShiftDown() && s.on()) {
                s.velocity = s.velocity < .5f ? .7f : s.velocity < .9f ? 1.f : .45f;
            } else if (mods.isAltDown() && s.on()) {
                s.probability = s.probability > .9f ? .75f : s.probability > .6f ? .5f : s.probability > .4f ? .25f : 1.f;
            } else {
                if (s.on()) s = drum::Step{}; else { s.velocity = .8f; s.artic = 0; }
            }
        });
    }
    void undo() { if (history_.empty()) return; future_.push_back(data_); data_ = history_.back(); history_.pop_back(); publish(); }
    void redo() { if (future_.empty()) return; history_.push_back(data_); data_ = future_.back(); future_.pop_back(); publish(); }

    bool keyPressed(const juce::KeyPress& k) override {
        if (k.getModifiers().isCommandDown() && k.getKeyCode() == 'Z') { k.getModifiers().isShiftDown() ? redo() : undo(); return true; }
        return false;
    }
    void mouseDown(const juce::MouseEvent& e) override {
        const auto p = e.getPosition();
        // Lane headers: the name auditions and selects, M mutes.
        for (int l = 0; l < lanes(); ++l) {
            const auto row = laneHeader(l);
            if (!row.contains(p)) continue;
            if (muteBox(l).contains(p)) { parameter(drumLaneKey(l, "mute"), get(drumLaneKey(l, "mute")) > .5f ? 0.f : 1.f); repaint(); return; }
            selectLane(l);
            if (controls_ && controls_->drum) controls_->drum->pad(l, .85f);
            return;
        }
        for (int l = 0; l < lanes(); ++l) {
            const auto row = laneGrid(l);
            if (!row.contains(p)) continue;
            const auto& lp = data_.parts[size_t(part_)].lanes[size_t(l)];
            const int cells = std::max(16, lp.length), step = (p.x - row.getX()) * cells / std::max(1, row.getWidth());
            if (step < lp.length) toggleStep(l, step, e.mods); else selectLane(l);
            return;
        }
        for (size_t i = 0; i < data_.song.size(); ++i)
            if (songChip(int(i)).contains(p)) { entry_ = int(i); refresh(); return; }
    }
    void paint(juce::Graphics& g) override {
        using namespace drumui;
        g.fillAll(bg());
        text(g, "OPTIDRUMMER", 18, 10, 220, 28, 22, text());
        text(g, "12 LANES  /  SAMPLES  /  SYNTHESIS  /  MODELLING", 19, 38, 340, 16, 10, dim());
        const auto ex = exchange();
        const bool playing = ex && ex->playing.load();
        const int playingPart = ex ? ex->part.load() : -1;
        // Part tabs: what is being edited, and what is playing.
        text(g, "EDIT PART", 18, 74, 80, 26, 10, dim());
        for (int p = 0; p < int(data_.parts.size()); ++p) {
            const auto r = parts_[size_t(p)].getBounds();
            if (playing && p == playingPart) { g.setColour(amber()); g.fillRect(r.getX() + 3, r.getBottom() + 2, r.getWidth() - 6, 3); }
        }
        // Lanes.
        const auto& part = data_.parts[size_t(part_)];
        for (int l = 0; l < lanes(); ++l) {
            const auto head = laneHeader(l), grid = laneGrid(l);
            const auto colour = roleColour(info_.roles[size_t(l)]);
            const bool muted = get(drumLaneKey(l, "mute")) > .5f;
            g.setColour(l == lane_ ? raised().brighter(.12f) : raised()); g.fillRect(head);
            g.setColour(colour.withAlpha(muted ? .3f : 1.f)); g.fillRect(head.getX(), head.getY(), 4, head.getHeight());
            const uint32_t hit = ex ? ex->hits[size_t(l)].load() : 0;
            const bool flash = hit != lastHits_[size_t(l)];
            g.setColour(flash ? colour : line()); g.fillEllipse(float(head.getX() + 12), float(head.getCentreY() - 4), 8, 8);
            text(g, juce::String(l + 1), head.getX() + 26, head.getY(), 22, head.getHeight(), 11, dim());
            text(g, info_.names[size_t(l)], head.getX() + 46, head.getY() + 3, 140, 18, 13, muted ? dim() : text());
            const auto& lp = part.lanes[size_t(l)];
            juce::String detail = lp.length > 0 ? juce::String(lp.length) + " steps  " + rateName(lp.stepBeats) : "off";
            if (lp.evolve.euclidMax > 0) detail += "  live " + juce::String(lp.evolve.euclidMin) + "-" + juce::String(lp.evolve.euclidMax);
            else if (lp.evolve.rotateEvery > 0) detail += "  rotates";
            text(g, detail, head.getX() + 46, head.getY() + 21, 150, 16, 9, dim());
            const auto mute = muteBox(l);
            g.setColour(muted ? peach() : line()); g.fillRoundedRectangle(mute.toFloat(), 3);
            text(g, "M", mute.getX(), mute.getY(), mute.getWidth(), mute.getHeight(), 11, muted ? bg() : dim(), juce::Justification::centred);
            // Steps.
            g.setColour(bg().brighter(.04f)); g.fillRect(grid);
            const int cells = std::max(16, lp.length);
            const float w = float(grid.getWidth()) / float(cells);
            const int head_ = playing && playingPart == part_ && ex ? ex->steps[size_t(l)].load() : -1;
            for (int i = 0; i < lp.length; ++i) {
                const auto cell = juce::Rectangle<float>(float(grid.getX()) + float(i) * w + 1, float(grid.getY()) + 3, std::max(1.f, w - 2), float(grid.getHeight()) - 6);
                const bool beat = std::fmod(double(i) * double(lp.stepBeats), 1.0) < 1e-6;
                g.setColour(beat ? line().brighter(.15f) : line()); g.fillRect(cell);
                const auto& s = lp.steps[size_t(i)];
                if (s.on()) {
                    const float h = cell.getHeight() * (.35f + .65f * s.velocity);
                    g.setColour(colour.withAlpha((muted ? .35f : 1.f) * (.45f + .55f * s.probability)));
                    g.fillRect(cell.withTop(cell.getBottom() - h));
                    if (s.artic > 0) text(g, juce::String(int(s.artic) + 1), int(cell.getX()), int(cell.getY()), int(cell.getWidth()), 12, 9, bg(), juce::Justification::centred);
                    if (s.ratchet > 1) { g.setColour(bg()); for (int k = 1; k < s.ratchet; ++k) g.fillRect(cell.getX() + cell.getWidth() * float(k) / float(s.ratchet), cell.getY() + 2, 1.f, 5.f); }
                    if (s.fill) { g.setColour(amber()); g.drawRect(cell, 1.f); }
                }
                if (i == head_) { g.setColour(text()); g.drawRect(cell.expanded(1), 1.5f); }
            }
            if (lp.length == 0) text(g, "Lane off in this part: set a length to use it", grid.getX() + 8, grid.getY(), 400, grid.getHeight(), 11, dim());
        }
        // Inspector heading.
        const auto ins = inspector();
        g.setColour(raised()); g.fillRect(ins);
        text(g, "LANE " + juce::String(lane_ + 1) + "  " + juce::String(info_.names[size_t(lane_)]).toUpperCase(), ins.getX() + 10, ins.getY() + 4, ins.getWidth() - 20, 22, 13, roleColour(info_.roles[size_t(lane_)]));
        text(g, "PATTERN", ins.getX() + 10, ins.getY() + 30, 120, 14, 9, dim());
        text(g, "EVOLVE", ins.getX() + 10, liveMin_.getY() - 16, 120, 14, 9, dim());
        text(g, "SOUND (OFFSETS ON THE KIT)", ins.getX() + 10, macros_[0].getY() - 16, 240, 14, 9, dim());
        // Song.
        text(g, "SONG", 18, songTop(), 60, 22, 10, dim());
        for (size_t i = 0; i < data_.song.size(); ++i) {
            const auto r = songChip(int(i)); const auto& e = data_.song[i];
            g.setColour(int(i) == entry_ ? accent().withAlpha(.3f) : raised()); g.fillRoundedRectangle(r.toFloat(), 3);
            text(g, juce::String(drum::partLetter(e.part)) + " x" + juce::String(e.cycles) + (e.fill ? " F" : ""), r.getX(), r.getY(), r.getWidth(), r.getHeight(), 10,
                 int(i) == entry_ ? text() : dim(), juce::Justification::centred);
        }
        text(g, "Click a step: on/off.  Shift-click: velocity.  Right-click: articulation.  Alt-click: probability.  Click a lane name to hear it.  "
                "Keys play lanes from C (one octave covers all 12).",
             18, getHeight() - 24, getWidth() - 36, 18, 10, dim());
        for (size_t l = 0; l < lastHits_.size(); ++l) lastHits_[l] = ex ? ex->hits[l].load() : 0;
    }
    void resized() override {
        // Left group after the title; tempo, level, undo and redo hold the right edge at every width.
        kit_.setBounds(300, 14, 180, 28); plays_.setBounds(488, 14, 124, 28);
        play_.setBounds(620, 14, 76, 28); fill_.setBounds(704, 14, 92, 28);
        tempo_.setBounds(getWidth() - 386, 6, 140, 44); level_.setBounds(getWidth() - 238, 6, 98, 44);
        undo_.setBounds(getWidth() - 132, 14, 58, 28); redo_.setBounds(getWidth() - 70, 14, 58, 28);
        for (int p = 0; p < drum::kMaxParts; ++p) parts_[size_t(p)].setBounds(100 + p * 36, 74, 32, 26);
        newPart_.setBounds(100 + drum::kMaxParts * 36 + 12, 74, 130, 26);
        deletePart_.setBounds(newPart_.getRight() + 8, 74, 100, 26);
        const auto ins = inspector();
        int y = ins.getY() + 46; const int x = ins.getX() + 10, w = ins.getWidth() - 20;
        auto place = [&](juce::Component& c, int h, int gap = 4) { c.setBounds(x, y, w, h); y += h + gap; };
        auto pair = [&](juce::Component& a, juce::Component& b, int h) { a.setBounds(x, y, w / 2 - 4, h); b.setBounds(x + w / 2 + 4, y, w / 2 - 4, h); y += h + 4; };
        pair(length_, rate_, 44);
        pair(hits_, rotate_, 44);
        pair(euclid_, idiom_, 26);
        place(clear_, 26, 22);
        pair(liveMin_, liveMax_, 44);
        pair(livePeriod_, rotateEvery_, 44);
        pair(density_, densityPeriod_, 44);
        y += 18;
        pair(macros_[0], macros_[1], 44); pair(macros_[2], macros_[3], 44); pair(macros_[4], macros_[5], 44);
        place(laneLevel_, 44);
        const int sy = songTop();
        addEntry_.setBounds(getWidth() - 470, sy, 90, 24); removeEntry_.setBounds(getWidth() - 374, sy, 100, 24);
        entryPart_.setBounds(getWidth() - 268, sy, 60, 24); shorter_.setBounds(getWidth() - 202, sy, 30, 24);
        longer_.setBounds(getWidth() - 166, sy, 30, 24); entryFill_.setBounds(getWidth() - 130, sy, 50, 24);
    }
private:
    struct Field : juce::Component {
        juce::Label label; juce::Slider slider;
        Field() {
            addAndMakeVisible(label); addAndMakeVisible(slider);
            label.setFont(juce::Font(juce::FontOptions(10))); label.setColour(juce::Label::textColourId, drumui::dim());
            slider.setScrollWheelEnabled(false); slider.setSliderStyle(juce::Slider::LinearHorizontal);
            slider.setTextBoxStyle(juce::Slider::TextBoxRight, false, 44, 20);
            slider.setColour(juce::Slider::trackColourId, drumui::accent());
        }
        void resized() override { label.setBounds(0, 0, getWidth(), 16); slider.setBounds(0, 17, getWidth(), getHeight() - 17); }
    };
    drum::Arrangement data_;
    std::shared_ptr<Controls> controls_;
    std::map<std::string, float> values_;
    drumui::KitInfo info_;
    std::vector<drum::Arrangement> history_, future_;
    int part_ = 0, lane_ = 0, entry_ = 0;
    bool active_ = false, refreshing_ = false;
    std::array<uint32_t, drum::kMaxLanes> lastHits_{};
    juce::ComboBox kit_, plays_, rate_;
    juce::TextButton play_, fill_, undo_, redo_, newPart_, deletePart_, euclid_, idiom_, clear_;
    juce::TextButton addEntry_, removeEntry_, entryPart_, shorter_, longer_, entryFill_;
    std::array<juce::TextButton, drum::kMaxParts> parts_;
    Field tempo_, level_, length_, hits_, rotate_, liveMin_, liveMax_, livePeriod_, rotateEvery_, density_, densityPeriod_, laneLevel_;
    std::array<Field, 6> macros_;

    static const std::vector<std::pair<juce::String, float>>& rates() {
        static const std::vector<std::pair<juce::String, float>> r{{"1/32", .125f}, {"1/16", .25f}, {"1/16 triplet", 1.f / 6.f},
            {"1/8", .5f}, {"1/8 triplet", 1.f / 3.f}, {"1/4", 1.f}, {"1/4 triplet", 2.f / 3.f}, {"1/2", 2.f}};
        return r;
    }
    static juce::String rateName(float beats) {
        for (const auto& r : rates()) if (std::abs(r.second - beats) < 1e-4f) return r.first;
        return juce::String(beats, 3) + " beat";
    }
    int kit() const { const auto it = values_.find("kit"); return it == values_.end() ? 0 : int(std::lround(it->second)); }
    int lanes() const { return std::min<int>(drumLanes, int(info_.names.size())); }
    float get(const std::string& key) const { const auto it = values_.find(key); return it == values_.end() ? 0.f : it->second; }
    drum::Exchange* exchange() const { return controls_ && controls_->drum ? controls_->drum.get() : nullptr; }
    drum::LanePattern& lane() { return data_.parts[size_t(part_)].lanes[size_t(lane_)]; }
    drum::SongEntry& entry() { return data_.song[size_t(std::clamp(entry_, 0, int(data_.song.size()) - 1))]; }
    juce::Rectangle<int> inspector() const { return {getWidth() - 288, 112, 272, songTop() - 122}; }
    int rowHeight() const { return std::clamp((songTop() - 122) / std::max(1, lanes()), 30, 64); }
    juce::Rectangle<int> laneHeader(int l) const { return {18, 112 + l * rowHeight(), 220, rowHeight() - 4}; }
    juce::Rectangle<int> laneGrid(int l) const { return {244, 112 + l * rowHeight(), getWidth() - 288 - 254, rowHeight() - 4}; }
    juce::Rectangle<int> muteBox(int l) const { const auto h = laneHeader(l); return {h.getRight() - 28, h.getCentreY() - 11, 22, 22}; }
    int songTop() const { return getHeight() - 64; }
    juce::Rectangle<int> songChip(int i) const { return {70 + i * 62, songTop(), 58, 24}; }

    void button(juce::TextButton& b, const juce::String& t, std::function<void()> f) { b.setButtonText(t); b.onClick = std::move(f); addAndMakeVisible(b); }
    void slider(Field& f, const juce::String& label, double lo, double hi, double step, std::function<void(double)> changed) {
        f.label.setText(label, juce::dontSendNotification); f.slider.setRange(lo, hi, step);
        f.slider.onValueChange = [this, &f, changed] { if (!refreshing_) changed(f.slider.getValue()); };
        addAndMakeVisible(f);
    }
    void parameter(const std::string& key, float value) { values_[key] = value; if (parameterChanged) parameterChanged(key, value); repaint(); }
    template <class F> void edit(F&& change) {
        if (refreshing_) return;
        history_.push_back(data_); if (history_.size() > 64) history_.erase(history_.begin());
        future_.clear();
        change();
        try { drum::validate(data_); } catch (const std::exception&) { data_ = history_.back(); history_.pop_back(); return; }
        publish();
    }
    void publish() { refresh(); if (dataChanged) dataChanged(data_); }
    void copyPart() {
        edit([&] { if (data_.parts.size() < size_t(drum::kMaxParts)) { auto copy = data_.parts[size_t(part_)];
            copy.name = drum::partLetter(int(data_.parts.size())); data_.parts.push_back(copy); part_ = int(data_.parts.size()) - 1; } });
    }
    void deletePart() {
        edit([&] { if (data_.parts.size() <= 1) return;
            data_.parts.erase(data_.parts.begin() + part_);
            for (auto& e : data_.song) e.part = e.part == part_ ? 0 : e.part > part_ ? e.part - 1 : e.part;
            part_ = std::min(part_, int(data_.parts.size()) - 1); });
    }
    void writeIdiom() {
        const auto role = info_.roles[size_t(lane_)];
        if (role == drum::Role::Dayan || role == drum::Role::Bayan || role == drum::Role::Other) return;
        drum::IdiomOptions o; o.seed = uint32_t(history_.size() * 31 + size_t(lane_) * 7 + 1); o.density = .5f;
        edit([&] { const int len = lane().length; auto next = drum::idiom(role, info_.cycle, o);
            if (len > 0 && len != next.length) next.length = std::min(len, drum::kMaxSteps);
            next.stepBeats = lane().stepBeats; lane() = next; });
    }
    void refresh() {
        refreshing_ = true;
        part_ = std::clamp(part_, 0, int(data_.parts.size()) - 1);
        lane_ = std::clamp(lane_, 0, std::max(0, lanes() - 1));
        kit_.setSelectedId(kit() + 1, juce::dontSendNotification);
        plays_.clear(juce::dontSendNotification);
        plays_.addItem("Song", 1);
        for (int p = 0; p < int(data_.parts.size()); ++p) plays_.addItem(juce::String("Part ") + drum::partLetter(p) + " loop", p + 2);
        plays_.setSelectedId(std::clamp(int(std::lround(get("part"))), 0, int(data_.parts.size())) + 1, juce::dontSendNotification);
        for (int p = 0; p < drum::kMaxParts; ++p) {
            auto& b = parts_[size_t(p)];
            b.setVisible(p < int(data_.parts.size()));
            b.setColour(juce::TextButton::buttonColourId, p == part_ ? drumui::accent() : drumui::raised());
            b.setColour(juce::TextButton::textColourOffId, p == part_ ? drumui::bg() : drumui::text());
        }
        newPart_.setEnabled(data_.parts.size() < size_t(drum::kMaxParts)); deletePart_.setEnabled(data_.parts.size() > 1);
        undo_.setEnabled(!history_.empty()); redo_.setEnabled(!future_.empty());
        level_.slider.setValue(get("level"), juce::dontSendNotification);
        if (lanes() > 0) {
            const auto& l = data_.parts[size_t(part_)].lanes[size_t(lane_)];
            length_.slider.setValue(std::max(1, l.length), juce::dontSendNotification);
            rate_.setSelectedId(0, juce::dontSendNotification);
            for (size_t i = 0; i < rates().size(); ++i) if (std::abs(rates()[i].second - l.stepBeats) < 1e-4f) rate_.setSelectedId(int(i) + 1, juce::dontSendNotification);
            hits_.slider.setRange(0, std::max(1, l.length), 1); rotate_.slider.setRange(0, std::max(1, l.length - 1), 1);
            liveMin_.slider.setValue(l.evolve.euclidMin, juce::dontSendNotification); liveMax_.slider.setValue(l.evolve.euclidMax, juce::dontSendNotification);
            livePeriod_.slider.setValue(l.evolve.euclidPeriod, juce::dontSendNotification);
            rotateEvery_.slider.setValue(l.evolve.rotateEvery, juce::dontSendNotification);
            density_.slider.setValue(l.evolve.density, juce::dontSendNotification);
            densityPeriod_.slider.setValue(l.evolve.densityPeriod, juce::dontSendNotification);
            static const char* macroNames[6] = {"tune", "decay", "tone", "snap", "blend", "drive"};
            for (int m = 0; m < 6; ++m) macros_[size_t(m)].slider.setValue(get(drumLaneKey(lane_, macroNames[m])), juce::dontSendNotification);
            laneLevel_.slider.setValue(get(drumLaneKey(lane_, "level")), juce::dontSendNotification);
            const auto role = info_.roles[size_t(lane_)];
            idiom_.setEnabled(role != drum::Role::Dayan && role != drum::Role::Bayan && role != drum::Role::Other);
        }
        entryPart_.setButtonText(juce::String("Part ") + drum::partLetter(entry().part));
        entryFill_.setToggleState(entry().fill, juce::dontSendNotification);
        refreshing_ = false;
        repaint();
    }
    void timerCallback() override {
        if (auto* e = exchange()) e->collect();
        repaint(0, 100, getWidth() - 290, songTop() - 90);
    }
};

class DrumWindow final : public juce::DocumentWindow {
public:
    explicit DrumWindow(DrumEditor* editor)
        : DocumentWindow("Optisynth " + juce::JUCEApplication::getInstance()->getApplicationVersion() + " / Optidrummer",
                         drumui::bg(), DocumentWindow::closeButton) {
        setUsingNativeTitleBar(true); setContentOwned(editor, true); setResizable(true, false);
        setResizeLimits(1180, 760, 1900, 1300); centreWithSize(1280, 860);
    }
    void closeButtonPressed() override { setVisible(false); }
};

// The rack card: kit, what plays, lane lights, and the button that opens the editor.
class DrumLauncher final : public juce::Component, private juce::Timer {
public:
    std::function<void(const drum::Arrangement&)> dataChanged;
    std::function<void(const std::string&, float)> parameterChanged;
    std::function<void(int)> kitChanged;
    std::function<void()> onPlay;
    std::function<double()> getTempo;
    std::function<void(double)> changeTempo;
    DrumLauncher(std::shared_ptr<Controls> controls, std::map<std::string, float> values)
        : controls_(std::move(controls)), values_(std::move(values)) {
        for (const auto& p : drumMachinePanel().parameters) if (!values_.count(p.id)) values_[p.id] = p.initial;
        data_ = *drumFactoryArrangement(kit());
        info_ = drumui::kitInfo(kit());
        addAndMakeVisible(open_); open_.setButtonText("OPEN OPTIDRUMMER"); open_.onClick = [this] { openEditor(); };
        startTimerHz(20);
    }
    void setData(const drum::Arrangement& data) { data_ = data; if (editor_) editor_->setData(data); repaint(); }
    void setValue(const std::string& key, float value) {
        values_[key] = value; if (key == "kit") info_ = drumui::kitInfo(kit());
        if (editor_) editor_->setValue(key, value); repaint();
    }
    void setActive(bool active) { active_ = active; if (editor_) editor_->setActive(active); repaint(); }
    bool isEditorOpen() const { return window_ && window_->isVisible(); }
    bool hasEditorFocus() const { return editor_ && editor_->hasKeyboardFocus(true); }
    DrumEditor* openEditor(bool visible = true) {
        if (!window_) {
            editor_ = new DrumEditor(data_, controls_, values_);
            editor_->dataChanged = [this](const drum::Arrangement& d) { data_ = d; if (dataChanged) dataChanged(d); repaint(); };
            editor_->parameterChanged = [this](const std::string& k, float v) { values_[k] = v; if (parameterChanged) parameterChanged(k, v); repaint(); };
            editor_->kitChanged = [this](int k) { if (kitChanged) kitChanged(k); };
            editor_->onPlay = [this] { if (onPlay) onPlay(); };
            editor_->getTempo = [this] { return getTempo ? getTempo() : 120.0; };
            editor_->changeTempo = [this](double v) { if (changeTempo) changeTempo(v); };
            window_ = std::make_unique<DrumWindow>(editor_);
        }
        editor_->setTempoDisplay(getTempo ? getTempo() : 120.0); editor_->setActive(active_);
        window_->setVisible(visible); if (visible) window_->toFront(true);
        return editor_;
    }
    void resized() override { open_.setBounds(8, getHeight() - 43, getWidth() - 16, 35); }
    void paint(juce::Graphics& g) override {
        using namespace drumui;
        g.fillAll(juce::Colour(0xff2b2522));
        const auto names = drum::factoryKitNames();
        const int part = int(std::lround(values_["part"]));
        text(g, juce::String(names[size_t(std::clamp(kit(), 0, int(names.size()) - 1))]).toUpperCase(), 12, 8, getWidth() - 24, 22, 15, text());
        text(g, part == 0 ? juce::String("PLAYS THE SONG") : juce::String("LOOPS PART ") + drum::partLetter(part - 1), 12, 30, getWidth() - 24, 16, 10, dim());
        auto* e = controls_ && controls_->drum ? controls_->drum.get() : nullptr;
        const int count = std::min<int>(drumLanes, int(info_.names.size()));
        const int colW = (getWidth() - 24) / 2;
        for (int l = 0; l < count; ++l) {
            const int x = 12 + (l / 6) * colW, y = 54 + (l % 6) * 30;
            const uint32_t hit = e ? e->hits[size_t(l)].load() : 0;
            const bool flash = hit != seen_[size_t(l)];
            const bool muted = values_[drumLaneKey(l, "mute")] > .5f;
            g.setColour(flash ? roleColour(info_.roles[size_t(l)]) : line()); g.fillEllipse(float(x), float(y + 7), 9, 9);
            text(g, juce::String(l + 1) + "  " + juce::String(info_.names[size_t(l)]), x + 16, y, colW - 20, 24, 12, muted ? dim() : text());
        }
        for (int l = 0; l < count; ++l) seen_[size_t(l)] = e ? e->hits[size_t(l)].load() : 0;
    }
private:
    std::shared_ptr<Controls> controls_;
    std::map<std::string, float> values_;
    drum::Arrangement data_;
    drumui::KitInfo info_;
    bool active_ = false;
    juce::TextButton open_;
    DrumEditor* editor_ = nullptr;
    std::unique_ptr<DrumWindow> window_;
    std::array<uint32_t, drum::kMaxLanes> seen_{};
    int kit() const { const auto it = values_.find("kit"); return it == values_.end() ? 0 : int(std::lround(it->second)); }
    void timerCallback() override { if (controls_ && controls_->drum) controls_->drum->collect(); repaint(); }
};
} // namespace optiui
