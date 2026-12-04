// Request 234: layers A–D play together through the Player, each with a mixer strip.
static void playerLayerChecks() {
    auto drums = [] {
        GraphSpec g; g.nodes = {{"drums", "drum.machine", {}}}; g.outputs = {{"drums", "out"}};
        return g;
    };
    auto run = [](Player& p, double seconds) {
        std::vector<float> l(size_t(seconds * 48000)), r(l.size());
        float peakA = 0, peakB = 0;
        for (size_t i = 0; i < l.size(); i += 480) {
            p.render(l.data() + i, r.data() + i, int(std::min<size_t>(480, l.size() - i)));
            if (i >= 9600) { peakA = std::max(peakA, p.mix(0).peak.load()); peakB = std::max(peakB, p.mix(1).peak.load()); } // after gain ramps settle
        }
        double el = 0, er = 0;
        for (size_t i = 0; i < l.size(); ++i) { el += double(l[i]) * l[i]; er += double(r[i]) * r[i]; }
        return std::array<double, 4>{el, er, peakA, peakB};
    };
    {
        GraphSpec g;
        g.nodes={{"one","osc.sine",{}},{"two","osc.sine",{}},{"mix","utility.mix",{}}};
        g.connections={{{"one","out"},{"mix","a"}},{{"two","out"},{"mix","b"}}};
        g.outputs={{"mix","out",.5f},{"one","out",.25f}};
        g.nodes.back().inputTrims={0,1};
        Runtime a(g);
        auto reference=g;reference.outputs={{"one","out"}};
        Runtime b(reference);
        std::array<float,quantum> l{},r{},dry{},other{};
        const Note note{57,.8f,true,true};
        auto measure=[&](float ratio){
            a.render(l.data(),r.data(),quantum,note);b.render(dry.data(),other.data(),quantum,note);
            double error=0,energy=0;
            for(int i=0;i<quantum;++i){error+=std::abs(l[i]-ratio*dry[i])+std::abs(r[i]-ratio*other[i]);energy+=std::abs(dry[i]);}
            return energy>.001 && error<.0001;
        };
        check(measure(.75f),"Independent branch and endpoint trims sum with their saved levels");
        a.controls("mix")->inputTrims[1]=0;measure(0);
        check(measure(.25f),"Muting a mixer feed leaves the parallel output audible");
        auto h=a.routeControls();int point=-1;
        for(size_t i=0;i<h->listenPoints.size();++i)if(h->listenPoints[i].node=="one")point=int(i);
        check(point>=0,"Oscillator is available as a signal-flow listening point");
        h->listenPoint=point;measure(0);
        check(measure(1),"Listening before the mixer taps the processing stage");
        h->listenPoint=-1;measure(0);
        check(measure(.25f),"Returning to finished patch restores the original mix");
        Player p;p.publish(std::make_unique<Runtime>(reference));p.note(57,true);
        run(p,.3);p.masterOutput=0;run(p,.05);
        check(run(p,.15)[0]==0 && p.peak==0,"Master fader silences final output while the patch keeps rendering");
    }
    {   // A synth in A and Optidrummer in B sound together on one transport.
        Player p; p.gain = .5f; p.setLayerGain(1, .7f);
        p.publish(0, std::make_unique<Runtime>(rackPreset(0)));
        p.publish(1, std::make_unique<Runtime>(drums()));
        check(p.mix(0).loaded && p.mix(1).loaded && !p.mix(2).loaded, "Layers report what is loaded");
        p.playing = true; p.note(57, true);
        const auto both = run(p, 2);
        check(both[2] > 1e-3 && both[3] > 1e-3, "Layers A and B sound together");
        p.mix(1).mute = true;
        const auto muted = run(p, 1);
        check(muted[3] < 1e-6 && muted[2] > 1e-3, "Muting B leaves A");
        p.mix(1).mute = false; p.mix(1).solo = true;
        const auto solo = run(p, 1);
        check(solo[2] < 1e-6 && solo[3] > 1e-3, "Soloing B silences A");
        p.mix(1).solo = false;
    }
    // Restart must align a layer loaded halfway between two sixteenths, including
    // when the player suspended that layer before the restart.
    for(const std::string type : {"seq.probability", "seq.orbit"}) {
        Player player;
        player.tempo=120;
        player.playing=true;
        const bool orbit=type=="seq.orbit";
        auto addLayer=[&](int layer){
            auto graph=instrumentPatch("osc.sine","spectral.adsr","filter.bypass",true,false);
            graph.nodes.push_back({"sequence",type,{}});
            const Endpoint notes{"sequence",orbit?"all_notes":"notes"};
            graph.connections.push_back({notes,{"source","notes"}});
            graph.connections.push_back({notes,{"envelope","notes"}});
            auto runtime=std::make_unique<Runtime>(graph);
            auto state=runtime->controls("sequence")->referenceSequence;
            player.publish(layer,std::move(runtime));
            return state;
        };
        auto advance=[&](int samples){
            std::array<float,480> left{},right{};
            while(samples>0){
                const int count=std::min(samples,480);
                player.render(left.data(),right.data(),count);
                samples-=count;
            }
        };
        auto a=addLayer(0);
        advance(33000);
        auto b=addLayer(1);
        auto headsAre=[&](int first,int second){
            for(int ring=0;ring<(orbit?4:1);++ring)
                if(a->heads[ring]!=first || b->heads[ring]!=second)return false;
            return true;
        };
        advance(1);
        check(headsAre(5,0),"Live layer starts its own first step on load");
        player.restart();
        advance(3001);
        check(headsAre(0,0),"Restart aligns late layers through the midpoint of the first step");
        advance(3000);
        check(headsAre(1,1),"Both layers cross the next sixteenth together");
        b->reset++;
        advance(1000);
        check(headsAre(1,0),"The local reset still addresses one layer");
        player.selectedOnly=true;
        advance(24000);
        check(!player.mix(1).running.load(),"Second layer is asleep for a stopped restart");
        player.playing=false;
        player.restart();
        advance(100);
        player.playing=true;
        advance(3000);
        player.selectedOnly=false;
        advance(3001);
        check(headsAre(1,1),"Waking after a stopped restart joins the shared sixteenth");
    }
    {   // Keys reach the selected layer, and others only with their Keys switch on.
        Player p; p.setLayerGain(1, .7f);
        p.publish(0, std::make_unique<Runtime>(rackPreset(0)));
        p.publish(1, std::make_unique<Runtime>(drums()));
        run(p, .1);
        p.noteEvent(36, .9f, true);
        const auto unkeyed = run(p, .5);
        check(unkeyed[3] < 1e-6, "A layer that is not selected ignores the keys");
        p.noteEvent(36, 0, false);
        p.mix(1).keys = true; p.noteEvent(36, .9f, true);
        const auto keyed = run(p, .5);
        check(keyed[3] > 1e-3, "Keys switched on: the drums play from the keyboard");
        p.noteEvent(36, 0, false); p.mix(1).keys = false;
        p.selectLayer(1); p.noteEvent(37, .9f, true);
        const auto selected = run(p, .5);
        check(selected[3] > 1e-3, "The selected layer plays from the keys");
    }
    {   // Request 241: with Multi off only the selected layer plays; the others fade, then stop rendering.
        Player p; p.gain = .5f; p.setLayerGain(1, .7f); p.playing = true;
        p.publish(0, std::make_unique<Runtime>(rackPreset(0)));
        p.publish(1, std::make_unique<Runtime>(drums()));
        p.mix(1).keys = true; p.note(57, true);
        run(p, .5);
        check(p.mix(1).running.load(), "With Multi on every loaded layer renders");
        p.selectedOnly = true;
        const auto single = run(p, 1);
        check(single[2] > 1e-3 && single[3] < 1e-6, "Multi off: the selected layer plays and the others are silent");
        check(!p.mix(1).running.load(), "Multi off: a silent layer stops rendering");
        p.selectedOnly = false;
        const auto again = run(p, 1);
        check(p.mix(1).running.load() && again[3] > 1e-3, "Multi on again: the layer plays once more");
        p.selectLayer(1); p.selectedOnly = true;
        const auto switched = run(p, 1);
        check(switched[3] > 1e-3 && switched[2] < 1e-6 && !p.mix(0).running.load(), "Multi off follows the selected layer");
        p.collect();
    }
    {   // Pan and clearing a layer.
        Player p; p.gain = .5f;
        p.publish(0, std::make_unique<Runtime>(rackPreset(0)));
        p.mix(0).pan = -1; p.note(57, true);
        const auto left = run(p, 1);
        check(left[0] > 1e-3 && left[1] < left[0] * 1e-6, "Pan hard left keeps the layer on the left");
        p.publish(1, std::make_unique<Runtime>(drums())); p.playing = true;
        run(p, .5); p.clearLayer(1);
        const auto cleared = run(p, .5);
        check(!p.mix(1).loaded && cleared[3] < 1e-6, "Clearing a layer fades it out and frees it");
        p.collect();
    }
    {   // Fixed-frequency measurements of the two quick inserts at engine rate.
        auto response=[](float hz,bool cut,bool comp) {
            LayerInserts fx; fx.prepare(cut,200,comp,-18);
            double dry=0,wet=0; bool stereo=true;
            for(int i=0;i<48000;++i){
                const float sample=.8f*std::sin(float(i)*hz*drum::kTwoPi/48000.f);
                float l=sample,r=sample*.25f;fx.process(l,r);
                if(i<24000)continue;
                dry+=double(sample)*sample;wet+=double(l)*l;
                stereo=stereo && std::abs(r-.25f*l)<1e-5f;
            }
            return std::array<double,3>{10*std::log10(wet/dry),fx.reduction(),stereo?1.:0.};
        };
        const auto low=response(50,true,false),high=response(2000,true,false);
        const auto comp=response(1000,false,true),dry=response(1000,false,false);
        check(low[0]<-23 && high[0]>-.1 && high[0]<.1,"Layer low cut removes bass and passes highs");
        check(comp[0]<-6 && comp[1]>6 && comp[2]==1,"Layer compressor reduces loud peaks and preserves stereo balance");
        check(dry[0]==0 && dry[1]==0,"Bypassed inserts pass the input unchanged");
        Player p;p.gain=1;p.playing=true;p.note(60,true);
        p.publish(0,std::make_unique<Runtime>(rackPreset(0)));
        p.publish(1,std::make_unique<Runtime>(drums()));
        p.mix(0).compress=true;p.mix(0).thresholdDb=-48;run(p,.6);
        check(p.mix(0).reductionDb>0 && p.mix(1).reductionDb==0,"Compression runs only on the chosen strip");
        p.selectedOnly=true;run(p,.1);
        check(p.mix(0).reductionDb==0,"Disabling Multi bypasses layer inserts");
    }
    {   // Four loaded layers render without allocation.
        Player p; p.playing = true;
        for (int l = 0; l < Player::layerCount; ++l)
            p.publish(l, std::make_unique<Runtime>(l % 2 ? drums() : rackPreset(0)));
        std::vector<float> l(480), r(480);
        p.render(l.data(), r.data(), 480); p.collect();
        for(int i=0;i<Player::layerCount;++i){p.mix(i).lowCut=true;p.mix(i).compress=true;}
        allocations = 0; watchAllocations = true;
        for (int i = 0; i < 100; ++i) p.render(l.data(), r.data(), 480);
        watchAllocations = false;
        check(allocations == 0, "Four layers render without allocation");
    }
}
