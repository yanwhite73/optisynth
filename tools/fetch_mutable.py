#!/usr/bin/env python3
"""Download pinned DSP sources for review; never execute upstream code."""
import hashlib, json, pathlib, re, urllib.request

ROOT = pathlib.Path(__file__).resolve().parents[1] / 'docs/references/mutable_review'
REVS = {'eurorack': 'f4cfa7697095a28d292bff758beb51deb49b5a86',
        'stmlib': 'e3bd7c9cc00e4364166f9905c0509b6ffd0535ec'}
queue = [('eurorack', p) for p in ['README.md',
    'plaits/dsp/oscillator/variable_shape_oscillator.h',
    'plaits/dsp/drums/analog_bass_drum.h',
    'plaits/dsp/physical_modelling/modal_voice.h',
    'plaits/dsp/physical_modelling/modal_voice.cc',
    'plaits/dsp/physical_modelling/resonator.cc',
    'plaits/resources.cc', 'plaits/dsp/engine/bass_drum_engine.cc']]
# Request 136: Beads, read in full before any port (DSP, control mapping, main loop, desktop test).
queue += [('eurorack', 'beads/' + p) for p in [
    'dsp/processor.cc', 'dsp/processor.h', 'dsp/delay_controller.cc', 'dsp/delay_clock.cc',
    'dsp/mu_law.cc', 'dsp/synth.cc', 'dsp/trigger_generator.cc', 'resources.cc', 'resources.h',
    'beads.cc', 'cv_reader.cc', 'pot_controller.h', 'gain_control.cc', 'normalization_detector.cc',
    'settings.cc', 'ui.cc', 'calibrator.h', 'test/beads_test.cc', 'test/makefile', 'makefile']]
# Request 151: Rings and Clouds, read in full before the ports (DSP, main loop, CV scaling, UI, desktop tests).
queue += [('eurorack', 'rings/' + p) for p in [
    'dsp/part.cc', 'dsp/string_synth_part.cc', 'dsp/resonator.cc', 'dsp/string.cc', 'dsp/fm_voice.cc',
    'dsp/patch.h', 'dsp/performance_state.h', 'dsp/strummer.h', 'dsp/note_filter.h', 'dsp/follower.h',
    'resources.cc', 'resources.h', 'rings.cc', 'cv_scaler.cc', 'cv_scaler.h', 'ui.cc', 'ui.h',
    'settings.cc', 'settings.h', 'test/rings_test.cc', 'test/makefile', 'makefile']]
queue += [('eurorack', 'clouds/' + p) for p in [
    'dsp/granular_processor.cc', 'dsp/granular_processor.h', 'dsp/correlator.cc', 'dsp/mu_law.cc',
    'dsp/pvoc/frame_transformation.cc', 'dsp/pvoc/phase_vocoder.cc', 'dsp/pvoc/stft.cc',
    'resources.cc', 'resources.h', 'clouds.cc', 'cv_scaler.cc', 'cv_scaler.h', 'ui.cc', 'ui.h',
    'settings.cc', 'settings.h', 'meter.h', 'test/clouds_test.cc', 'test/makefile', 'makefile']]
# Request 165: Elements, read in full before the port (DSP, main loop, CV scaling, UI, desktop test).
queue += [('eurorack', 'elements/' + p) for p in [
    'dsp/part.cc', 'dsp/voice.cc', 'dsp/exciter.cc', 'dsp/resonator.cc', 'dsp/string.cc',
    'dsp/tube.cc', 'dsp/multistage_envelope.cc', 'dsp/ominous_voice.cc', 'dsp/patch.h',
    'resources.cc', 'resources.h', 'elements.cc', 'cv_scaler.cc', 'cv_scaler.h', 'ui.cc', 'ui.h',
    'meter.h', 'test/elements_test.cc', 'test/makefile', 'makefile']]
# Request 167: Plaits, every model, read in full before the port (DSP, main loop, CV scaling, UI,
# settings, user data, desktop test). plaits.cc includes user_data_receiver.h, whose decoder lives in the
# separate stm_audio_bootloader repository; the rack has no audio upload, so that repository is skipped.
queue += [('eurorack', 'plaits/' + p) for p in [
    'plaits.cc', 'pot_controller.h', 'settings.cc', 'settings.h', 'ui.cc', 'ui.h', 'user_data.h',
    'resources.cc', 'resources.h',
    'dsp/voice.cc', 'dsp/voice.h', 'dsp/chords/chord_bank.cc',
    'dsp/engine/additive_engine.cc', 'dsp/engine/bass_drum_engine.cc', 'dsp/engine/chord_engine.cc',
    'dsp/engine/fm_engine.cc', 'dsp/engine/grain_engine.cc', 'dsp/engine/hi_hat_engine.cc',
    'dsp/engine/modal_engine.cc', 'dsp/engine/noise_engine.cc', 'dsp/engine/particle_engine.cc',
    'dsp/engine/snare_drum_engine.cc', 'dsp/engine/speech_engine.cc', 'dsp/engine/string_engine.cc',
    'dsp/engine/swarm_engine.cc', 'dsp/engine/virtual_analog_engine.cc',
    'dsp/engine/waveshaping_engine.cc', 'dsp/engine/wavetable_engine.cc',
    'dsp/engine2/chiptune_engine.cc', 'dsp/engine2/phase_distortion_engine.cc',
    'dsp/engine2/six_op_engine.cc', 'dsp/engine2/string_machine_engine.cc',
    'dsp/engine2/virtual_analog_vcf_engine.cc', 'dsp/engine2/wave_terrain_engine.cc',
    'dsp/fm/algorithms.cc', 'dsp/fm/dx_units.cc', 'dsp/physical_modelling/string.cc',
    'dsp/physical_modelling/string_voice.cc', 'dsp/speech/lpc_speech_synth.cc',
    'dsp/speech/lpc_speech_synth_controller.cc', 'dsp/speech/lpc_speech_synth_phonemes.cc',
    'dsp/speech/lpc_speech_synth_words.cc', 'dsp/speech/naive_speech_synth.cc',
    'dsp/speech/sam_speech_synth.cc', 'drivers/cv_adc.cc', 'drivers/cv_adc.h',
    'drivers/normalization_probe.h', 'drivers/pots_adc.cc', 'drivers/leds.cc', 'drivers/switches.cc',
    'drivers/audio_dac.cc', 'test/plaits_test.cc', 'test/makefile', 'makefile']]
# Request 268: Warps, Marbles and Tides 2, read in full before the ports (DSP, main loop, CV reading,
# UI, settings, resources, desktop tests, and the drivers that define normalling, clock and gate inputs).
queue += [('eurorack', 'warps/' + p) for p in [
    'warps.cc', 'cv_scaler.cc', 'cv_scaler.h', 'ui.cc', 'ui.h', 'settings.cc', 'settings.h', 'meter.h',
    'resources.cc', 'resources.h', 'dsp/modulator.cc', 'dsp/modulator.h', 'dsp/oscillator.cc', 'dsp/oscillator.h',
    'dsp/vocoder.cc', 'dsp/vocoder.h', 'dsp/filter_bank.cc', 'dsp/filter_bank.h', 'dsp/limiter.h', 'dsp/parameters.h',
    'dsp/quadrature_oscillator.h', 'dsp/quadrature_transform.h', 'dsp/sample_rate_converter.h',
    'dsp/sample_rate_conversion_filters.h', 'drivers/normalization_probe.h', 'drivers/adc.h', 'drivers/codec.h',
    'test/warps_test.cc', 'test/makefile', 'makefile']]
queue += [('eurorack', 'marbles/' + p) for p in [
    'marbles.cc', 'cv_reader.cc', 'cv_reader.h', 'cv_reader_channel.h', 'clock_self_patching_detector.h',
    'io_buffer.h', 'note_filter.h', 'scale_recorder.h', 'ui.cc', 'ui.h', 'settings.cc', 'settings.h',
    'resources.cc', 'resources.h', 'ramp/ramp.h', 'ramp/ramp_divider.h', 'ramp/ramp_extractor.cc',
    'ramp/ramp_extractor.h', 'ramp/ramp_generator.h', 'ramp/slave_ramp.h',
    'random/discrete_distribution_quantizer.cc', 'random/discrete_distribution_quantizer.h',
    'random/distributions.h', 'random/lag_processor.cc', 'random/lag_processor.h', 'random/output_channel.cc',
    'random/output_channel.h', 'random/quantizer.cc', 'random/quantizer.h', 'random/random_generator.h',
    'random/random_sequence.h', 'random/random_stream.h', 'random/t_generator.cc', 'random/t_generator.h',
    'random/x_y_generator.cc', 'random/x_y_generator.h', 'drivers/clock_inputs.h', 'drivers/gate_outputs.h',
    'drivers/dac.h', 'drivers/adc.h', 'test/marbles_test.cc', 'test/fixtures.h', 'test/ramp_checker.h',
    'test/makefile', 'makefile']]
queue += [('eurorack', 'tides2/' + p) for p in [
    'tides.cc', 'cv_reader.cc', 'cv_reader.h', 'cv_reader_channel.h', 'io_buffer.h', 'ui.cc', 'ui.h',
    'settings.cc', 'settings.h', 'resources.cc', 'resources.h', 'poly_slope_generator.cc', 'poly_slope_generator.h',
    'ramp_generator.h', 'ramp_shaper.h', 'ramp/ramp_extractor.cc', 'ramp/ramp_extractor.h', 'ramp/ratio.h',
    'drivers/gate_inputs.h', 'drivers/dac.h', 'drivers/cv_adc.h', 'drivers/pots_adc.h',
    'test/tides_test.cc', 'test/fixtures.h', 'test/makefile', 'makefile']]
queue += [('eurorack', 'stages/' + p) for p in [
    'stages.cc', 'chain_state.cc', 'cv_reader.cc', 'io_buffer.h', 'ui.cc',
    'segment_generator.cc', 'resources.cc', 'test/stages_test.cc', 'test/fixtures.h',
    'test/makefile', 'makefile']]
# Request 299: Braids, read in full before the port (DSP, main loop, settings and menu, envelope,
# quantizer, signature, desktop test, and the ADC/DAC drivers that define its rates and ranges).
queue += [('eurorack', 'braids/' + p) for p in [
    'braids.cc', 'macro_oscillator.cc', 'macro_oscillator.h', 'analog_oscillator.cc', 'analog_oscillator.h',
    'digital_oscillator.cc', 'digital_oscillator.h', 'settings.cc', 'settings.h', 'envelope.h', 'quantizer.cc',
    'quantizer.h', 'quantizer_scales.h', 'signature_waveshaper.h', 'vco_jitter_source.h', 'parameter_interpolation.h',
    'excitation.h', 'svf.h', 'resources.cc', 'resources.h', 'ui.cc', 'ui.h', 'drivers/adc.h', 'drivers/dac.h',
    'drivers/internal_adc.h', 'drivers/gate_input.h', 'test/braids_test.cc', 'test/makefile', 'makefile']]
queue += [('stmlib', 'dsp/atan.cc')]   # Clouds' phase vocoder (clouds/test/makefile)
queue += [('stmlib', 'README.md'), ('stmlib', 'LICENSE'), ('stmlib', 'utils/random.cc'),
          ('stmlib', 'dsp/units.cc')]
seen, receipts = set(), []
while queue:
    repo, path = queue.pop(0)
    if (repo, path) in seen:
        continue
    seen.add((repo, path))
    if '..' in pathlib.PurePosixPath(path).parts:
        raise ValueError(path)
    url = f'https://raw.githubusercontent.com/pichenettes/{repo}/{REVS[repo]}/{path}'
    dest = ROOT / repo / path
    if not dest.exists():
        with urllib.request.urlopen(url, timeout=30) as r:
            data = r.read(8_000_001)
        if len(data) > 8_000_000:
            raise ValueError('source too large')
        dest.parent.mkdir(parents=True, exist_ok=True)
        dest.write_bytes(data)
    data = dest.read_bytes()
    receipts.append({'repo': repo, 'path': path, 'url': url,
                     'bytes': len(data), 'sha256': hashlib.sha256(data).hexdigest()})
    for inc in re.findall(r'^#include "([^"]+)"', data.decode(), re.M):
        if inc.startswith('stm_audio_bootloader/'):
            continue   # separate repository: Plaits' audio upload decoder, unused by the rack
        queue.append(('stmlib', inc[7:]) if inc.startswith('stmlib/') else (repo, inc))
# Request 151: at the pinned revision clouds/dsp/window.h has lost both `done_ = false;` lines in
# Window::Start (commits fbb53ba and 0e3756f each removed one of a duplicated pair, March 2023),
# which silences Clouds' time-stretch mode. The shipped firmware's version is taken from 2a46873.
OVERRIDES = {('eurorack', 'clouds/dsp/window.h'): '2a468734bdd53bea0f25165bf34d92a4c571db13'}
for (repo, path), revision in OVERRIDES.items():
    url = f'https://raw.githubusercontent.com/pichenettes/{repo}/{revision}/{path}'
    dest = ROOT / 'overrides' / repo / path
    if not dest.exists():
        with urllib.request.urlopen(url, timeout=30) as r:
            data = r.read(8_000_001)
        dest.parent.mkdir(parents=True, exist_ok=True)
        dest.write_bytes(data)
    data = dest.read_bytes()
    receipts.append({'repo': repo, 'path': path, 'url': url, 'revision': revision,
                     'bytes': len(data), 'sha256': hashlib.sha256(data).hexdigest()})
ROOT.joinpath('receipt.json').write_text(json.dumps({'revisions': REVS, 'files': receipts}, indent=2)+'\n')
print(f'{len(receipts)} pinned files downloaded for review to {ROOT}')
for repo, revision in REVS.items():
    with urllib.request.urlopen(f'https://api.github.com/repos/pichenettes/{repo}/git/trees/{revision}?recursive=1', timeout=30) as r:
        tree = json.load(r)
    paths = [i['path'] for i in tree['tree'] if i['type'] == 'blob' and
             re.search(r'(readme|changelog|history|license|release|\.md$)', i['path'], re.I)]
    ROOT.joinpath(repo + '-documentation-index.json').write_text(json.dumps(paths, indent=2)+'\n')
    print(repo, paths)
with urllib.request.urlopen('https://pichenettes.github.io/mutable-instruments-documentation/modules/plaits/images/manual.png', timeout=30) as r:
    ROOT.joinpath('plaits-panel.png').write_bytes(r.read())
