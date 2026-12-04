#include "drum_arrangement.h"
#include <sstream>

namespace optisynth::drum {
namespace {
void need(bool ok, const char* why) { if (!ok) throw std::invalid_argument(std::string("Optidrummer: ") + why); }
bool inRange(float v, float lo, float hi) { return std::isfinite(v) && v >= lo && v <= hi; }
} // namespace

const char* partLetter(int part) {
    static constexpr const char* letters[kMaxParts] = {"A", "B", "C", "D", "E", "F", "G", "H", "I", "J", "K", "L"};
    return letters[std::clamp(part, 0, kMaxParts - 1)];
}

bool varyPart(Part& part, Variation mode, const std::vector<Role>& roles,
              const Cycle& cycle, float delayBeats, uint32_t seed, const std::vector<bool>& audible) {
    Rng rng(seed);
    auto first = [&](std::initializer_list<Role> choices) -> int {
        for (Role role : choices) {
            for (size_t lane=0;lane<roles.size();++lane)
                if (roles[lane]==role && (audible.empty() || (lane<audible.size() && audible[lane]))) return int(lane);
        }
        return -1;
    };
    if (mode == Variation::Tihai) {
        int right = first({Role::Dayan}), left = first({Role::Bayan});
        if (right < 0 || left < 0) return false;
        auto& a = part.lanes[size_t(right)];
        auto& b = part.lanes[size_t(left)];
        if (a.length != b.length || a.stepBeats != b.stepBeats ||
            a.length != cycle.stepsAt(a.stepBeats) || a.length < 16) return false;
        auto phrase = buildTihai({Bol::Ti, rng.uni()<.5f?Bol::Na:Bol::Tin, Bol::Dha},
                                       1 + int(rng.next()%3), a.length);
        for (int s=phrase.start; s<a.length; ++s) a.steps[size_t(s)] = b.steps[size_t(s)] = {};
        a.steps[0] = b.steps[0] = {};
        phrase.positions.back() = 0; // the last Dha lands on the next sam when the part loops
        writeBols(phrase.positions,phrase.bols,a,b,.88f);
        part.name = "Tihai to sam";
        return true;
    }
    const int target = mode==Variation::GhostAnswers ? first({Role::Ghost,Role::Rim,Role::Tak,Role::Clap}) :
                       mode==Variation::DubThrows ? first({Role::Tom,Role::Blip,Role::Bell,Role::Perc}) :
                       first({Role::Shaker,Role::Hats,Role::Ride});
    if (target<0) return false;
    auto& lane=part.lanes[size_t(target)];
    if (!lane.length) lane.length=std::clamp(cycle.stepsAt(lane.stepBeats),1,kMaxSteps);
    const int anchor= mode==Variation::InterlockingTops && first({Role::Hats})!=target && first({Role::Hats})>=0 ?
                      first({Role::Hats}) : first({Role::Doum,Role::Kick,Role::Bayan});
    auto occupied = [&](int s) {
        if(anchor<0) return false;
        const auto& other=part.lanes[size_t(anchor)];
        const float index=s*lane.stepBeats/other.stepBeats;
        return other.length && std::abs(index-std::round(index))<.01f &&
               other.steps[size_t(int(std::lround(index))%other.length)].on();
    };
    std::vector<int> candidates;
    for(int s=0;s<lane.length;++s)
        if(!occupied(s) && (mode!=Variation::GhostAnswers ||
           cycle.strength(s*lane.stepBeats/cycle.pulseBeats)<.7f)) candidates.push_back(s);
    for(size_t n=candidates.size();n>1;--n) std::swap(candidates[n-1],candidates[rng.next()%n]);
    if(mode==Variation::GhostAnswers) {
        int added=0;
        for(int s:candidates){
            auto& hit=lane.steps[size_t(s)];
            if(hit.velocity>0 || hit.muted)continue;
            hit.velocity=.23f+.18f*rng.uni(); hit.micro=.045f+.08f*rng.uni();
            hit.probability=.65f+.25f*rng.uni();
            if(++added>=std::max(2,lane.length/8))break;
        }
        if(!added)return false;
        part.name="Ghost answers";
    } else {
        if(candidates.empty())return false;
        auto written=lane;
        written.clear(); written.evolve={};
        if(mode==Variation::DubThrows){
            EchoSpec echo; echo.delaySteps=delayBeats/lane.stepBeats;
            std::array<bool,kMaxSteps> reserved{};
            for(int s:candidates){
                if(reserved[size_t(s)])continue;
                placeWithDelay(written,{s},1,.72f,echo,DelayMode::EchoCompletes,rng.next());
                if(!written.steps[size_t(s)].on())continue;
                for(int repeat=1;repeat<=2;++repeat)
                    reserved[size_t(int(std::lround(s+repeat*echo.delaySteps))%written.length)]=true;
                if(written.hits()>=std::max(1,lane.length/12))break;
            }
            if(!written.hits())return false;
            for(auto& hit:written.steps)if(hit.on()){hit.ratchet=2;hit.send=.82f;hit.lastRepeatSend=true;}
            part.name="Dub throws";
        } else {
            const auto count=std::min<int>(int(candidates.size()),std::max(2,lane.length/3));
            for(int i=0;i<count;++i){
                auto& hit=written.steps[size_t(candidates[size_t(i)])];
                hit.velocity=(i%3==0?.68f:.36f)+.14f*rng.uni();
                hit.micro=.09f*rng.bi();
            }
            part.name="Interlocking tops";
        }
        lane=std::move(written);
    }
    return true;
}

Arrangement factoryArrangement(const Kit& kit) {
    Arrangement a;
    a.parts = kit.parts;
    if (a.parts.empty()) a.parts.emplace_back();
    if (a.parts.size() > size_t(kMaxParts)) a.parts.resize(size_t(kMaxParts));
    for (const auto& e : kit.song)
        if (e.part >= 0 && e.part < int(a.parts.size()) && a.song.size() < size_t(kMaxSongEntries))
            a.song.push_back({e.part, std::clamp(e.cycles, 1, 999), e.fill});
    if (a.song.empty()) a.song.push_back({0, 4, false});
    for (size_t i = 0; i < a.parts.size(); ++i)
        if (a.parts[i].name.empty()) a.parts[i].name = partLetter(int(i));
    return a;
}

void validate(const Arrangement& a) {
    need(!a.parts.empty() && a.parts.size() <= size_t(kMaxParts), "1 to 12 parts");
    need(!a.song.empty() && a.song.size() <= size_t(kMaxSongEntries), "1 to 64 song entries");
    for (const auto& e : a.song)
        need(e.part >= 0 && e.part < int(a.parts.size()) && e.cycles >= 1 && e.cycles <= 999, "song entry");
    for (const auto& part : a.parts) {
        need(part.name.size() <= 40 && part.name.find('\n') == std::string::npos, "part name");
        for (const auto& lane : part.lanes) {
            need(lane.length >= 0 && lane.length <= kMaxSteps, "lane length");
            need(inRange(lane.stepBeats, 1.f / 64.f, 4.f), "step size");
            need(lane.swing == -1.f || inRange(lane.swing, .5f, .75f), "swing");
            const auto& e = lane.evolve;
            need(e.rotateEvery >= 0 && e.rotateEvery <= 64 && std::abs(e.rotateBy) <= 64, "rotation");
            need(inRange(e.density, 0, 1) && inRange(e.densityPeriod, .25f, 512) && inRange(e.densityPhase, 0, 1), "density swell");
            need(e.euclidMin >= 0 && e.euclidMax <= kMaxSteps && e.euclidMin <= std::max(e.euclidMax, e.euclidMin)
                 && (e.euclidMax == 0 || e.euclidMin <= e.euclidMax), "live Euclid limits");
            need(inRange(e.euclidPeriod, .25f, 512) && inRange(e.euclidPhase, 0, 1), "live Euclid period");
            need(inRange(e.velocity, 0, 1) && inRange(e.accent, 0, 1), "live Euclid velocity");
            for (const auto& s : lane.steps) {
                need(inRange(s.velocity, 0, 1) && inRange(s.probability, 0, 1) && inRange(s.micro, -.5f, .5f), "step value");
                need(s.ratchet >= 1 && s.ratchet <= 8 && s.artic <= 3, "ratchet or articulation");
                need(s.every <= 16 && s.of <= 16 && s.every <= std::max(s.of, s.every) && (s.of == 0 || s.every <= s.of), "condition");
                need(inRange(s.tune, -48, 48) && inRange(s.send, 0, 1), "step tune or send");
                need(inRange(s.macro[0], -24, 24), "step tune lock");
                for (int k = 1; k < 6; ++k) need(inRange(s.macro[size_t(k)], -1, 1), "step macro lock");
            }
        }
    }
}

bool operator==(const Step& a, const Step& b) {
    return a.velocity == b.velocity && a.probability == b.probability && a.micro == b.micro && a.ratchet == b.ratchet
        && a.artic == b.artic && a.every == b.every && a.of == b.of && a.fill == b.fill && a.tune == b.tune
        && a.send == b.send && a.macro == b.macro && a.muted == b.muted && a.lastRepeatSend == b.lastRepeatSend && a.lockArtic == b.lockArtic;
}
bool operator==(const LanePattern& a, const LanePattern& b) {
    const auto& x = a.evolve; const auto& y = b.evolve;
    return a.length == b.length && a.stepBeats == b.stepBeats && a.swing == b.swing && a.steps == b.steps
        && x.rotateEvery == y.rotateEvery && x.rotateBy == y.rotateBy && x.density == y.density
        && x.densityPeriod == y.densityPeriod && x.densityPhase == y.densityPhase && x.euclidMin == y.euclidMin
        && x.euclidMax == y.euclidMax && x.euclidPeriod == y.euclidPeriod && x.euclidPhase == y.euclidPhase
        && x.velocity == y.velocity && x.accent == y.accent;
}
bool operator==(const Arrangement& a, const Arrangement& b) {
    if (a.parts.size() != b.parts.size() || a.song.size() != b.song.size()) return false;
    for (size_t i = 0; i < a.song.size(); ++i)
        if (a.song[i].part != b.song[i].part || a.song[i].cycles != b.song[i].cycles || a.song[i].fill != b.song[i].fill) return false;
    for (size_t i = 0; i < a.parts.size(); ++i)
        if (a.parts[i].name != b.parts[i].name || !(a.parts[i].lanes == b.parts[i].lanes)) return false;
    return true;
}

std::string arrangementText(const Arrangement& a) {
    std::ostringstream o;
    o.precision(9);
    o << "optidrummer 2\n";
    for (size_t p = 0; p < a.parts.size(); ++p) {
        o << "part " << p << ' ' << a.parts[p].name << '\n';
        for (int l = 0; l < kMaxLanes; ++l) {
            const auto& lane = a.parts[p].lanes[size_t(l)];
            const auto& e = lane.evolve;
            o << "lane " << p << ' ' << l << ' ' << lane.length << ' ' << lane.stepBeats << ' ' << lane.swing << ' '
              << e.rotateEvery << ' ' << e.rotateBy << ' ' << e.density << ' ' << e.densityPeriod << ' ' << e.densityPhase << ' '
              << e.euclidMin << ' ' << e.euclidMax << ' ' << e.euclidPeriod << ' ' << e.euclidPhase << ' '
              << e.velocity << ' ' << e.accent << '\n';
            for (int i = 0; i < kMaxSteps; ++i) {
                const auto& s = lane.steps[size_t(i)];
                if (s == Step{}) continue;
                o << "step " << p << ' ' << l << ' ' << i << ' ' << s.velocity << ' ' << s.probability << ' ' << s.micro << ' '
                  << int(s.ratchet) << ' ' << int(s.artic) << ' ' << int(s.every) << ' ' << int(s.of) << ' ' << int(s.fill) << ' '
                  << s.tune << ' ' << s.send;
                for (float m : s.macro) o << ' ' << m;
                o << ' ' << int(s.muted) << ' ' << int(s.lastRepeatSend) << ' ' << int(s.lockArtic);
                o << '\n';
            }
        }
    }
    for (const auto& e : a.song) o << "song " << e.part << ' ' << e.cycles << ' ' << int(e.fill) << '\n';
    return o.str();
}

Arrangement parseArrangement(const std::string& text) {
    need(text.size() < 4u * 1024u * 1024u, "pattern text too long");
    std::istringstream in(text);
    std::string line;
    need(bool(std::getline(in, line)) && (line == "optidrummer 1" || line == "optidrummer 2"), "unknown pattern format");
    const bool hitFlags = line == "optidrummer 2";
    Arrangement a;
    auto partAt = [&](long p) -> Part& {
        need(p >= 0 && p < long(a.parts.size()), "part index");
        return a.parts[size_t(p)];
    };
    while (std::getline(in, line)) {
        if (line.empty()) continue;
        std::istringstream r(line);
        std::string kind;
        r >> kind;
        if (kind == "part") {
            long p = -1; r >> p;
            need(bool(r) && p == long(a.parts.size()) && p < kMaxParts, "parts in order");
            std::string name; std::getline(r, name);
            if (!name.empty() && name[0] == ' ') name.erase(0, 1);
            a.parts.emplace_back(); a.parts.back().name = name;
        } else if (kind == "lane") {
            long p = -1, l = -1; r >> p >> l;
            need(bool(r) && l >= 0 && l < kMaxLanes, "lane index");
            auto& lane = partAt(p).lanes[size_t(l)];
            auto& e = lane.evolve;
            r >> lane.length >> lane.stepBeats >> lane.swing >> e.rotateEvery >> e.rotateBy >> e.density >> e.densityPeriod
              >> e.densityPhase >> e.euclidMin >> e.euclidMax >> e.euclidPeriod >> e.euclidPhase >> e.velocity >> e.accent;
            need(bool(r), "lane record");
        } else if (kind == "step") {
            long p = -1, l = -1, i = -1; int ratchet = 0, artic = 0, every = 0, of = 0, fill = 0;
            r >> p >> l >> i;
            need(bool(r) && l >= 0 && l < kMaxLanes && i >= 0 && i < kMaxSteps, "step index");
            auto& s = partAt(p).lanes[size_t(l)].steps[size_t(i)];
            r >> s.velocity >> s.probability >> s.micro >> ratchet >> artic >> every >> of >> fill >> s.tune >> s.send;
            for (auto& m : s.macro) r >> m;
            need(bool(r) && ratchet >= 1 && ratchet <= 8 && artic >= 0 && artic <= 3 && every >= 0 && every <= 16
                 && of >= 0 && of <= 16 && (fill == 0 || fill == 1), "step record");
            if (hitFlags) {
                int mute = 0, last = 0, locked = 0;
                need(bool(r >> mute >> last >> locked) && (locked == 0 || locked == 1) && (mute == 0 || mute == 1) && (last == 0 || last == 1), "step flags");
                s.muted = mute != 0; s.lastRepeatSend = last != 0; s.lockArtic = locked != 0;
            }
            s.ratchet = uint8_t(ratchet); s.artic = uint8_t(artic); s.every = uint8_t(every); s.of = uint8_t(of); s.fill = fill == 1;
        } else if (kind == "song") {
            SongEntry e; int fill = 0;
            r >> e.part >> e.cycles >> fill;
            need(bool(r) && (fill == 0 || fill == 1) && a.song.size() < size_t(kMaxSongEntries), "song record");
            e.fill = fill == 1;
            a.song.push_back(e);
        } else {
            need(false, "unknown pattern record");
        }
        std::string extra;
        need(!(r >> extra), "extra values in a pattern record");
    }
    validate(a);
    return a;
}

Exchange::Exchange(const Arrangement& a) : current_(nullptr) {
    validate(a);
    current_ = new Arrangement(a);
    for (auto& s : steps) s = -1;
}
Exchange::~Exchange() { delete current_; delete pending_.load(); delete retired_.load(); }
void Exchange::publish(const Arrangement& a) {
    validate(a);
    auto next = std::make_unique<Arrangement>(a);
    delete retired_.exchange(nullptr);
    delete pending_.exchange(next.release());
}
void Exchange::collect() noexcept { delete retired_.exchange(nullptr); }
const Arrangement& Exchange::consume() noexcept {
    if (!retired_.load())
        if (auto* next = pending_.exchange(nullptr)) { auto* old = current_; current_ = next; retired_.store(old); }
    return *current_;
}
void Exchange::pad(int lane, float velocity) noexcept {
    if (lane < 0 || lane >= kMaxLanes) return;
    const uint32_t index = padIndex_.fetch_add(1) + 1;
    const uint32_t v = uint32_t(std::lround(std::clamp(velocity, 0.f, 1.f) * 255.f));
    pads[index % pads.size()].store(((index & 0xffffu) << 16) | (v << 8) | uint32_t(lane + 1));
}
} // namespace optisynth::drum
