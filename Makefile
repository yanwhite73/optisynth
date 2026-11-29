# Engine core, CLI renderer and tests. Plain clang++, no dependencies.
CXX ?= clang++
CXXFLAGS ?= -std=c++17 -O2 -Wall -Wextra -Wpedantic
CORE := src/core/spectrum.cpp src/core/table_bank.cpp src/core/envelope.cpp src/core/patch.cpp src/core/engine.cpp src/core/effects.cpp src/core/arp.cpp
MUTABLE := third_party/mutable/plaits/dsp/physical_modelling/modal_voice.cc third_party/mutable/plaits/dsp/physical_modelling/resonator.cc third_party/mutable/plaits/resources_selected.cc third_party/mutable/stmlib/dsp/units.cc third_party/mutable/stmlib/utils/random.cc third_party/mutable/beads/dsp/processor.cc third_party/mutable/beads/dsp/delay_controller.cc third_party/mutable/beads/dsp/delay_clock.cc third_party/mutable/beads/dsp/mu_law.cc third_party/mutable/beads/dsp/synth.cc third_party/mutable/beads/dsp/trigger_generator.cc third_party/mutable/beads/resources.cc third_party/mutable/rings/dsp/part.cc third_party/mutable/rings/dsp/string_synth_part.cc third_party/mutable/rings/dsp/resonator.cc third_party/mutable/rings/dsp/string.cc third_party/mutable/rings/dsp/fm_voice.cc third_party/mutable/rings/resources.cc third_party/mutable/clouds/dsp/granular_processor.cc third_party/mutable/clouds/dsp/correlator.cc third_party/mutable/clouds/dsp/mu_law.cc third_party/mutable/clouds/dsp/pvoc/frame_transformation.cc third_party/mutable/clouds/dsp/pvoc/phase_vocoder.cc third_party/mutable/clouds/dsp/pvoc/stft.cc third_party/mutable/clouds/resources.cc third_party/mutable/stmlib/dsp/atan.cc third_party/mutable/elements/dsp/part.cc third_party/mutable/elements/dsp/voice.cc third_party/mutable/elements/dsp/exciter.cc third_party/mutable/elements/dsp/resonator.cc third_party/mutable/elements/dsp/string.cc third_party/mutable/elements/dsp/tube.cc third_party/mutable/elements/dsp/multistage_envelope.cc third_party/mutable/elements/dsp/ominous_voice.cc third_party/mutable/elements/resources.cc
MODULAR := src/modular/graph.cpp src/modular/runtime.cpp src/modular/modules.cpp src/modular/sample.cpp src/modular/spectral.cpp src/modular/timing.cpp src/modular/sequencer.cpp src/modular/pattern.cpp src/modular/performance.cpp src/modular/reference_sequencers.cpp src/modular/analog.cpp src/modular/granular_tape.cpp src/modular/physical_resonator.cpp src/modular/texture_clouds.cpp src/modular/modal_synth.cpp $(CORE) $(MUTABLE)
MODFLAGS := -DTEST -Ithird_party/mutable
MODHEADERS := $(wildcard third_party/mutable/stmlib/fft/*.h) $(wildcard third_party/mutable/clouds/dsp/*.h) $(wildcard third_party/mutable/clouds/dsp/fx/*.h) $(wildcard src/modular/*.h) $(wildcard src/core/*.h) $(wildcard tests/*.h) $(wildcard third_party/mutable/plaits/dsp/oscillator/*.h) $(wildcard third_party/mutable/stmlib/dsp/*.h) $(wildcard third_party/mutable/beads/dsp/*.h) $(wildcard third_party/mutable/beads/dsp/fx/*.h) $(wildcard third_party/mutable/rings/dsp/*.h) $(wildcard third_party/mutable/rings/dsp/fx/*.h) $(wildcard third_party/mutable/clouds/dsp/pvoc/*.h) $(wildcard third_party/mutable/elements/dsp/*.h) $(wildcard third_party/mutable/elements/dsp/fx/*.h) $(wildcard src/modular/*.h)
HEADERS := $(wildcard src/core/*.h) plugin/Source/TypingKeyboard.h $(wildcard tests/*.h)

all: build/partials-render build/test_core build/test_graph build/test_modular build/test_timing

build:
	mkdir -p build

build/partials-render: $(CORE) src/cli/render.cpp $(HEADERS) | build
	$(CXX) $(CXXFLAGS) -o $@ $(CORE) src/cli/render.cpp

build/test_core: $(CORE) tests/test_core.cpp $(HEADERS) | build
	$(CXX) $(CXXFLAGS) -o $@ $(CORE) tests/test_core.cpp

test: build/test_core build/partials-render build/test_graph build/test_modular build/test_timing
	./build/test_core
	./build/test_graph
	./build/test_modular
	./build/test_timing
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

CORE_TESTS := $(addprefix build/test_,core graph modular timing)
SANITIZED_TESTS := $(addsuffix _asan,$(CORE_TESTS))

clean:
	$(RM) build/partials-render $(CORE_TESTS) $(SANITIZED_TESTS)
	$(RM) -r $(addsuffix .dSYM,$(SANITIZED_TESTS))

.PHONY: all test test-renderer test-graph test-modular test-timing asan-timing asan-modular asan-graph asan clean
