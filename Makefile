# Engine core, CLI renderer and tests. Plain clang++, no dependencies.
CXX ?= clang++
CXXFLAGS ?= -std=c++17 -O2 -Wall -Wextra -Wpedantic
CORE := src/core/spectrum.cpp src/core/table_bank.cpp src/core/envelope.cpp src/core/patch.cpp src/core/engine.cpp src/core/effects.cpp src/core/arp.cpp
MUTABLE := third_party/mutable/plaits/dsp/physical_modelling/modal_voice.cc third_party/mutable/plaits/dsp/physical_modelling/resonator.cc third_party/mutable/plaits/resources.cc third_party/mutable/plaits/dsp/chords/chord_bank.cc third_party/mutable/plaits/dsp/engine/additive_engine.cc third_party/mutable/plaits/dsp/engine/bass_drum_engine.cc third_party/mutable/plaits/dsp/engine/chord_engine.cc third_party/mutable/plaits/dsp/engine/fm_engine.cc third_party/mutable/plaits/dsp/engine/grain_engine.cc third_party/mutable/plaits/dsp/engine/hi_hat_engine.cc third_party/mutable/plaits/dsp/engine/modal_engine.cc third_party/mutable/plaits/dsp/engine/noise_engine.cc third_party/mutable/plaits/dsp/engine/particle_engine.cc third_party/mutable/plaits/dsp/engine/snare_drum_engine.cc third_party/mutable/plaits/dsp/engine/speech_engine.cc third_party/mutable/plaits/dsp/engine/string_engine.cc third_party/mutable/plaits/dsp/engine/swarm_engine.cc third_party/mutable/plaits/dsp/engine/virtual_analog_engine.cc third_party/mutable/plaits/dsp/engine/waveshaping_engine.cc third_party/mutable/plaits/dsp/engine/wavetable_engine.cc third_party/mutable/plaits/dsp/engine2/chiptune_engine.cc third_party/mutable/plaits/dsp/engine2/phase_distortion_engine.cc third_party/mutable/plaits/dsp/engine2/six_op_engine.cc third_party/mutable/plaits/dsp/engine2/string_machine_engine.cc third_party/mutable/plaits/dsp/engine2/virtual_analog_vcf_engine.cc third_party/mutable/plaits/dsp/engine2/wave_terrain_engine.cc third_party/mutable/plaits/dsp/fm/algorithms.cc third_party/mutable/plaits/dsp/fm/dx_units.cc third_party/mutable/plaits/dsp/physical_modelling/string.cc third_party/mutable/plaits/dsp/physical_modelling/string_voice.cc third_party/mutable/plaits/dsp/speech/lpc_speech_synth.cc third_party/mutable/plaits/dsp/speech/lpc_speech_synth_controller.cc third_party/mutable/plaits/dsp/speech/lpc_speech_synth_phonemes.cc third_party/mutable/plaits/dsp/speech/lpc_speech_synth_words.cc third_party/mutable/plaits/dsp/speech/naive_speech_synth.cc third_party/mutable/plaits/dsp/speech/sam_speech_synth.cc third_party/mutable/plaits/dsp/voice.cc third_party/mutable/stmlib/dsp/units.cc third_party/mutable/stmlib/utils/random.cc third_party/mutable/beads/dsp/processor.cc third_party/mutable/beads/dsp/delay_controller.cc third_party/mutable/beads/dsp/delay_clock.cc third_party/mutable/beads/dsp/mu_law.cc third_party/mutable/beads/dsp/synth.cc third_party/mutable/beads/dsp/trigger_generator.cc third_party/mutable/beads/resources.cc third_party/mutable/rings/dsp/part.cc third_party/mutable/rings/dsp/string_synth_part.cc third_party/mutable/rings/dsp/resonator.cc third_party/mutable/rings/dsp/string.cc third_party/mutable/rings/dsp/fm_voice.cc third_party/mutable/rings/resources.cc third_party/mutable/clouds/dsp/granular_processor.cc third_party/mutable/clouds/dsp/correlator.cc third_party/mutable/clouds/dsp/mu_law.cc third_party/mutable/clouds/dsp/pvoc/frame_transformation.cc third_party/mutable/clouds/dsp/pvoc/phase_vocoder.cc third_party/mutable/clouds/dsp/pvoc/stft.cc third_party/mutable/clouds/resources.cc third_party/mutable/stmlib/dsp/atan.cc third_party/mutable/elements/dsp/part.cc third_party/mutable/elements/dsp/voice.cc third_party/mutable/elements/dsp/exciter.cc third_party/mutable/elements/dsp/resonator.cc third_party/mutable/elements/dsp/string.cc third_party/mutable/elements/dsp/tube.cc third_party/mutable/elements/dsp/multistage_envelope.cc third_party/mutable/elements/dsp/ominous_voice.cc third_party/mutable/elements/resources.cc third_party/mutable/warps/dsp/modulator.cc third_party/mutable/warps/dsp/oscillator.cc third_party/mutable/warps/dsp/vocoder.cc third_party/mutable/warps/dsp/filter_bank.cc third_party/mutable/warps/resources.cc third_party/mutable/marbles/random/t_generator.cc third_party/mutable/marbles/random/x_y_generator.cc third_party/mutable/marbles/random/output_channel.cc third_party/mutable/marbles/random/lag_processor.cc third_party/mutable/marbles/random/quantizer.cc third_party/mutable/marbles/random/discrete_distribution_quantizer.cc third_party/mutable/marbles/ramp/ramp_extractor.cc third_party/mutable/marbles/resources.cc third_party/mutable/braids/macro_oscillator.cc third_party/mutable/braids/analog_oscillator.cc third_party/mutable/braids/digital_oscillator.cc third_party/mutable/braids/quantizer.cc third_party/mutable/braids/resources.cc
# Optidrummer engine (requests 229–231), also part of the modular build.
DRUM := src/drum/drum_voice.cpp src/drum/drum_pattern.cpp src/drum/drum_fx.cpp src/drum/drum_machine.cpp src/drum/drum_files.cpp src/drum/drum_kits.cpp src/drum/drum_arrangement.cpp
ENOSC := third_party/4ms/enosc/data.cc third_party/4ms/enosc/lib/easiglib/numtypes.cc third_party/4ms/enosc/lib/easiglib/math.cc third_party/4ms/enosc/lib/easiglib/dsp.cc third_party/4ms/enosc/src/dynamic_data.cc
MODULAR := src/modular/graph.cpp src/modular/runtime.cpp src/modular/modules.cpp src/modular/sample.cpp src/modular/spectral.cpp src/modular/timing.cpp src/modular/sequencer.cpp src/modular/pattern.cpp src/modular/performance.cpp src/modular/reference_sequencers.cpp src/modular/analog.cpp src/modular/granular_tape.cpp src/modular/physical_resonator.cpp src/modular/texture_clouds.cpp src/modular/grain_sampler.cpp src/modular/macro_oscillator.cpp src/modular/modal_synth.cpp src/modular/drum_machine_module.cpp src/modular/carillon_tables.cpp src/modular/murmur_engine.cpp $(ENOSC) $(DRUM) $(CORE) $(MUTABLE)
MODULAR += src/modular/tides_module.cpp third_party/mutable/tides2/poly_slope_generator.cc third_party/mutable/tides2/ramp/ramp_extractor.cc third_party/mutable/tides2/resources.cc
MODULAR += src/modular/spans_engine.cpp src/modular/spans_module.cpp third_party/mutable/stages/segment_generator.cc third_party/mutable/stages/resources.cc
MODFLAGS := -DTEST -Ithird_party/mutable -Ithird_party/4ms/enosc -Ithird_party/4ms/enosc/src -Ithird_party/4ms/enosc/lib/easiglib
MODHEADERS := $(wildcard src/drum/*.h) $(wildcard third_party/4ms/dld/*) $(wildcard third_party/4ms/smr/*.inc) $(wildcard third_party/4ms/smr/*.h) $(wildcard third_party/4ms/enosc/*/*.hh) $(wildcard third_party/4ms/enosc/lib/easiglib/*.hh) $(wildcard third_party/mutable/stmlib/fft/*.h) $(wildcard third_party/mutable/clouds/dsp/*.h) $(wildcard third_party/mutable/clouds/dsp/fx/*.h) $(wildcard src/modular/*.h) $(wildcard src/core/*.h) $(wildcard tests/*.h) $(wildcard third_party/mutable/plaits/dsp/*.h) $(wildcard third_party/mutable/plaits/dsp/*/*.h) $(wildcard third_party/mutable/plaits/*.h) $(wildcard third_party/mutable/stmlib/dsp/*.h) $(wildcard third_party/mutable/beads/dsp/*.h) $(wildcard third_party/mutable/beads/dsp/fx/*.h) $(wildcard third_party/mutable/rings/dsp/*.h) $(wildcard third_party/mutable/rings/dsp/fx/*.h) $(wildcard third_party/mutable/clouds/dsp/pvoc/*.h) $(wildcard third_party/mutable/elements/dsp/*.h) $(wildcard third_party/mutable/elements/dsp/fx/*.h) $(wildcard third_party/mutable/warps/dsp/*.h) $(wildcard third_party/mutable/warps/*.h) $(wildcard third_party/mutable/braids/*.h) $(wildcard third_party/mutable/marbles/*.h) $(wildcard third_party/mutable/marbles/*.inc) $(wildcard third_party/mutable/marbles/random/*.h) $(wildcard third_party/mutable/marbles/ramp/*.h) $(wildcard src/modular/*.h)
MODHEADERS += $(wildcard third_party/mutable/stages/*.h)
MODHEADERS += $(wildcard third_party/mutable/tides2/*.h third_party/mutable/tides2/ramp/*.h)
HEADERS := $(wildcard src/core/*.h) plugin/Source/TypingKeyboard.h $(wildcard tests/*.h)

all: build/partials-render build/test_core build/test_graph build/test_modular build/test_timing build/test_drum build/drum-render

build:
	mkdir -p build

build/partials-render: $(CORE) src/cli/render.cpp $(HEADERS) | build
	$(CXX) $(CXXFLAGS) -o $@ $(CORE) src/cli/render.cpp

build/test_core: $(CORE) tests/test_core.cpp $(HEADERS) | build
	$(CXX) $(CXXFLAGS) -o $@ $(CORE) tests/test_core.cpp

test: test-spans build/test_core build/partials-render build/test_graph build/test_modular build/test_timing build/test_drum
	./build/test_core
	./build/test_graph
	./build/test_modular
	./build/test_timing
	./build/test_drum
	python3 -I tests/test_importer.py
	python3 -I tests/test_renderer.py

test-renderer: build/partials-render
	python3 -I tests/test_renderer.py

build/test_graph: src/modular/graph.cpp src/modular/graph.h tests/test_graph.cpp | build
	$(CXX) $(CXXFLAGS) -o $@ src/modular/graph.cpp tests/test_graph.cpp

test-graph: build/test_graph
	./build/test_graph

build/test_graph_asan: src/modular/graph.cpp src/modular/graph.h tests/test_graph.cpp | build
	$(CXX) -std=c++17 -O1 -g -fsanitize=address,undefined -fno-omit-frame-pointer -o $@ src/modular/graph.cpp tests/test_graph.cpp

asan-graph: build/test_graph_asan
	./build/test_graph_asan

build/reference/patch_render: $(MODULAR) $(MODHEADERS) tools/reference_render/patch_render.cpp | build
	mkdir -p build/reference
	$(CXX) $(CXXFLAGS) $(MODFLAGS) -o $@ $(MODULAR) tools/reference_render/patch_render.cpp

build/test_modular: $(MODULAR) $(MODHEADERS) tests/test_modular.cpp tests/sample_checks.h | build
	$(CXX) $(CXXFLAGS) $(MODFLAGS) -o $@ $(MODULAR) tests/test_modular.cpp

test-modular: build/test_modular
	./build/test_modular

build/test_modular_asan: $(MODULAR) $(MODHEADERS) tests/test_modular.cpp tests/sample_checks.h | build
	$(CXX) -std=c++17 -O1 -g -fsanitize=address,undefined -fno-omit-frame-pointer $(MODFLAGS) -o $@ $(MODULAR) tests/test_modular.cpp

asan-modular: build/test_modular_asan
	./build/test_modular_asan

build/test_timing: src/modular/timing.cpp src/modular/timing.h tests/test_timing.cpp | build
	$(CXX) $(CXXFLAGS) -o $@ src/modular/timing.cpp tests/test_timing.cpp

test-timing: build/test_timing
	./build/test_timing

build/test_timing_asan: src/modular/timing.cpp src/modular/timing.h tests/test_timing.cpp | build
	$(CXX) -std=c++17 -O1 -g -fsanitize=address,undefined -fno-omit-frame-pointer -o $@ src/modular/timing.cpp tests/test_timing.cpp

asan-timing: build/test_timing_asan
	./build/test_timing_asan

# Same tests under AddressSanitizer and UndefinedBehaviorSanitizer.
build/test_core_asan: $(CORE) tests/test_core.cpp $(HEADERS) | build
	$(CXX) -std=c++17 -O1 -g -fsanitize=address,undefined -fno-omit-frame-pointer -o $@ $(CORE) tests/test_core.cpp

asan: build/test_core_asan
	./build/test_core_asan

# Optidrummer, the drum machine engine (requests 229–230): engine, offline renderer and checks.
DRUMHEADERS := $(wildcard src/drum/*.h) src/modular/hand_drum_profiles.h
DRUM_SAMPLES ?= build/studies/drum-machine/samples/vcsl/files

build/drum-render: $(DRUM) $(DRUMHEADERS) src/cli/drum_render.cpp | build
	$(CXX) $(CXXFLAGS) -o $@ $(DRUM) src/cli/drum_render.cpp

build/test_drum: $(DRUM) $(DRUMHEADERS) tests/test_drum.cpp | build
	$(CXX) $(CXXFLAGS) -o $@ $(DRUM) tests/test_drum.cpp

test-drum: build/test_drum
	./build/test_drum

build/test_drum_asan: $(DRUM) $(DRUMHEADERS) tests/test_drum.cpp | build
	$(CXX) -std=c++17 -O1 -g -fsanitize=address,undefined -fno-omit-frame-pointer -o $@ $(DRUM) tests/test_drum.cpp

asan-drum: build/test_drum_asan
	./build/test_drum_asan

# Optidrummer listening renders: every factory kit, its voice tour and the macro audit.
drum-auditions: build/drum-render
	mkdir -p build/reviews/optidrummer
	./build/drum-render --samples $(DRUM_SAMPLES) --out build/auditions/optidrummer --tour --audit build/reviews/optidrummer/macro-audit.csv

# Native-rate Stages engine, independently testable before rack integration.
SPANS_DSP := src/modular/spans_engine.cpp third_party/mutable/stages/segment_generator.cc third_party/mutable/stages/resources.cc third_party/mutable/tides2/ramp/ramp_extractor.cc third_party/mutable/stmlib/dsp/units.cc third_party/mutable/stmlib/utils/random.cc
SPANS_HEADERS := $(wildcard third_party/mutable/stages/*.h third_party/mutable/tides2/ramp/*.h third_party/mutable/stmlib/dsp/*.h third_party/mutable/stmlib/utils/*.h) src/modular/spans_engine.h src/modular/firmware_host.h

build/test_spans: $(SPANS_DSP) $(SPANS_HEADERS) tests/test_spans.cpp | build
	$(CXX) $(CXXFLAGS) $(MODFLAGS) -o $@ $(SPANS_DSP) tests/test_spans.cpp

build/test_spans_asan: $(SPANS_DSP) $(SPANS_HEADERS) tests/test_spans.cpp | build
	$(CXX) -std=c++17 -O1 -g -fsanitize=address,undefined -fno-sanitize-recover=all -fno-omit-frame-pointer $(MODFLAGS) -o $@ $(SPANS_DSP) tests/test_spans.cpp

test-spans: build/test_spans
	./build/test_spans

asan-spans: build/test_spans_asan
	./build/test_spans_asan

CORE_TESTS := $(addprefix build/test_,core graph modular timing drum spans)
SANITIZED_TESTS := $(addsuffix _asan,$(CORE_TESTS))

clean:
	$(RM) build/partials-render build/drum-render $(CORE_TESTS) $(SANITIZED_TESTS)
	$(RM) -r $(addsuffix .dSYM,$(SANITIZED_TESTS))

.PHONY: all test test-spans asan-spans test-renderer test-graph test-modular test-timing test-drum asan-timing asan-modular asan-graph asan-drum asan drum-auditions clean

lint:
	tools/lint.sh
