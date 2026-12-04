// Request 231: Optidrummer as a rack node. These checks cover the module, its
// transport following, keys, saved and live patterns, and the pattern text format.
#include "../src/modular/drum_machine_module.h"
#include "../src/drum/drum_kits.h"

static void drumModuleChecks() {
    // Use the fetched CC0 samples when this checkout has them; layers are silent otherwise.
    if (std::filesystem::is_directory("build/studies/drum-machine/samples/vcsl/files"))
        setDrumSampleFolder("build/studies/drum-machine/samples/vcsl/files");
    const auto registry = moduleRegistry();
    const auto type = std::find_if(registry.begin(), registry.end(), [](const ModuleType& t) { return t.id == "drum.machine"; });
    check(type != registry.end() && type->outputs.size() == 1 && type->outputs[0].channels == 2
          && type->inputs.size() == 1 && type->inputs[0].type == SignalType::Event, "Optidrummer: stereo out and a notes input");
    check(panel("drum.machine").parameters.size() == size_t(DrumGlobalCount + drumLanes * DrumLaneControlCount)
          && panel("drum.machine").parameters[size_t(drumIndex(2, DrumTone))].id == "lane3_tone", "Optidrummer parameter layout");

    auto graph = [](std::vector<std::pair<std::string, float>> settings = {}, std::shared_ptr<const drum::Arrangement> pattern = {}) {
        GraphSpec g;
        NodeSpec n{"drums", "drum.machine", std::move(settings)}; n.drum = std::move(pattern);
        g.nodes = {n}; g.outputs = {{"drums", "out"}};
        return g;
    };
    struct Take { std::vector<float> l, r; };
    auto play = [](Runtime& r, double seconds, bool playing, const NoteEventBlock* keys = nullptr) {
        Take t; const int frames = int(seconds * 48000);
        t.l.resize(size_t(frames)); t.r.resize(size_t(frames));
        r.clock.tempo(120); r.clock.play(playing);
        for (int pos = 0; pos < frames; pos += 480)
            r.render(t.l.data() + pos, t.r.data() + pos, std::min(480, frames - pos), Note{}, nullptr, pos == 0 ? keys : nullptr);
        return t;
    };
    auto rms = [](const std::vector<float>& x, size_t from = 0, size_t to = ~size_t(0)) {
        double e = 0; to = std::min(to, x.size());
        for (size_t i = from; i < to; ++i) { if (!std::isfinite(x[i])) throw std::runtime_error("nonfinite drums"); e += double(x[i]) * x[i]; }
        return std::sqrt(e / double(std::max<size_t>(1, to - from)));
    };

    // Every factory kit plays with the transport, in stereo, and lights its lanes.
    for (int kit = 0; kit < int(drum::factoryKitNames().size()); ++kit) {
        Runtime r(graph({{"kit", float(kit)}}));
        const auto t = play(r, 4, true);
        check(rms(t.l) > 1e-3 && rms(t.r) > 1e-3, "Optidrummer kit plays with the transport");
        auto ex = r.controls("drums")->drum;
        check(ex && ex->playing.load() && ex->part.load() >= 0 && ex->steps[0].load() >= 0, "Optidrummer reports its playheads");
        uint32_t hits = 0; for (int l = 0; l < drumLanes; ++l) hits += ex->hits[size_t(l)].load();
        check(hits > 4, "Optidrummer counts lane hits");
    }
    {   // Stopped: no new hits, the tails fade, and keys still play lanes.
        Runtime r(graph());
        const auto quiet = play(r, 1, false);
        check(rms(quiet.l) < 1e-6, "Stopped Optidrummer is silent");
        NoteEventBlock keys; keys.begin(480); keys.push({0, 1, 1, NoteEventKind::On, 36, .9f});
        const auto struck = play(r, 1, false, &keys);
        check(rms(struck.l, 0, 24000) > 1e-3, "A key plays lane 1 while the transport is stopped");
    }
    {   // Saved patterns replace the kit's; a published change takes over live; lane mutes work.
        auto empty = std::make_shared<drum::Arrangement>(*drumFactoryArrangement(0));
        for (auto& part : empty->parts) for (auto& lane : part.lanes) lane.clear();
        Runtime silent(graph({}, empty));
        check(rms(play(silent, 2, true).l) < 1e-6, "A saved empty pattern plays nothing");
        auto one = *empty; one.parts[0].lanes[0].set(0, 1.f); one.parts[0].lanes[0].set(8, 1.f);
        for (auto& e : one.song) e.part = 0;
        silent.controls("drums")->drum->publish(one);
        check(rms(play(silent, 2, true).l) > 1e-3, "A published pattern plays at the next block");
        std::vector<std::pair<std::string, float>> muted;
        for (int l = 0; l < drumLanes; ++l) muted.push_back({drumLaneKey(l, "mute"), 1.f});
        Runtime m(graph(muted));
        check(rms(play(m, 2, true).l) < 1e-6, "Muting every lane silences the kit");
        bool threw = false;
        try { Runtime bad(graph({{"lane1_tone", 3.f}})); } catch (const std::invalid_argument&) { threw = true; }
        check(threw, "Out-of-range Optidrummer parameters are refused");
    }
    {
        auto soft=demoSample();
        auto strong=std::make_shared<SampleData>(*soft);
        for(size_t i=0;i<strong->mono.size();++i)
            strong->mono[i]=.7f*std::sin(float(i)*.086f)*std::exp(-float(i)/3000);
        auto key=drumStrokeKey("drums",0,0,0);
        auto second=drumStrokeKey("drums",0,0,1);
        auto audition=[&](SampleBank samples,float velocity,int pitch){
            Runtime r(graph(),samples);
            NoteEventBlock keys;keys.begin(480);keys.push({0,1,1,NoteEventKind::On,pitch,velocity});
            return play(r,.3,false,&keys).l;
        };
        const SampleBank both={{key,soft},{second,strong}};
        const auto quiet=audition(both,.24f,36),loud=audition(both,.89f,36);
        check(quiet==audition({{key,soft}},.24f,36) && loud==audition({{second,strong}},.89f,36),"Soft and strong recordings select by velocity");
        check(rms(loud)>.001 && loud!=audition({{key,soft}},.89f,36),"The strong recording changes the sounding pad");
        check(audition(both,.89f,37)==audition({},.89f,37),"Stroke assignment leaves the neighbouring pad identical");
    }
    // The pattern text survives a round trip for every factory kit; damaged text is refused.
    for (int kit = 0; kit < int(drum::factoryKitNames().size()); ++kit) {
        const auto a = drumFactoryArrangement(kit);
        const auto text = drum::arrangementText(*a);
        check(drum::parseArrangement(text) == *a, "Optidrummer patterns survive their text form");
    }
    for (const char* bad : {"", "optidrummer 2\n", "optidrummer 1\nsong 0 4 0\n", "optidrummer 1\npart 0 A\nstep 0 0 0 2 1 0 1 0 0 0 0 0 0 0 0 0 0 0 0\nsong 0 1 0\n",
                            "optidrummer 1\npart 0 A\nsong 3 1 0\n", "optidrummer 1\npart 0 A\nsong 0 1 0 9\n"}) {
        bool threw = false;
        try { drum::parseArrangement(bad); } catch (const std::invalid_argument&) { threw = true; }
        check(threw, "Damaged Optidrummer pattern text is refused");
    }
    {   // Playback allocates nothing once prepared.
        Runtime r(graph({{"kit", 1}}));
        std::vector<float> l(480), rr(480);
        r.clock.tempo(126); r.clock.play(true);
        r.render(l.data(), rr.data(), 480, Note{});
        allocations = 0; watchAllocations = true;
        for (int i = 0; i < 200; ++i) r.render(l.data(), rr.data(), 480, Note{});
        watchAllocations = false;
        check(allocations == 0, "Optidrummer renders without allocation");
    }
}
