#!/usr/bin/env python3
"""Generate our native app definition using the established local JUCE modules."""
import pathlib, xml.etree.ElementTree as ET
root = pathlib.Path(__file__).resolve().parents[1]
base = ET.parse(root / 'plugin/Optisynth.jucer').getroot()
app = ET.Element('JUCERPROJECT', id='OptiApp2', name='Optisynth', projectType='guiapp',
    version='0.0.93', companyName='Yan White', bundleIdentifier='com.yanwhite.optisynth.app',
    useAppConfig='0', addUsingNamespaceToJuceHeader='0', cppLanguageStandard='17',
    jucerFormatVersion='1', defines='TEST=1', headerPath='\n'.join(str(root/p) for p in ('third_party/mutable','third_party/4ms/enosc','third_party/4ms/enosc/src','third_party/4ms/enosc/lib/easiglib')))
group = ET.SubElement(app, 'MAINGROUP', id='optiappsrc', name='Optisynth')
files = ['app/Main.cpp', 'src/modular/graph.cpp', 'src/modular/runtime.cpp',
         'src/modular/timing.cpp', 'src/modular/sequencer.cpp', 'src/modular/pattern.cpp', 'src/modular/performance.cpp', 'src/modular/reference_sequencers.cpp', 'src/modular/analog.cpp', 'src/modular/granular_tape.cpp', 'src/modular/physical_resonator.cpp', 'src/modular/texture_clouds.cpp', 'src/modular/grain_sampler.cpp', 'src/modular/macro_oscillator.cpp', 'src/modular/modal_synth.cpp',
         'src/modular/drum_machine_module.cpp', 'src/modular/carillon_tables.cpp', 'src/modular/murmur_engine.cpp', 'third_party/4ms/enosc/data.cc', 'third_party/4ms/enosc/lib/easiglib/numtypes.cc', 'third_party/4ms/enosc/lib/easiglib/math.cc', 'third_party/4ms/enosc/lib/easiglib/dsp.cc', 'third_party/4ms/enosc/src/dynamic_data.cc', 'src/drum/drum_voice.cpp', 'src/drum/drum_pattern.cpp', 'src/drum/drum_fx.cpp',
         'src/drum/drum_machine.cpp', 'src/drum/drum_files.cpp', 'src/drum/drum_kits.cpp', 'src/drum/drum_arrangement.cpp',
         'src/core/spectrum.cpp', 'src/core/table_bank.cpp', 'src/core/patch.cpp', 'src/core/engine.cpp', 'src/core/arp.cpp', 'src/modular/spectral.cpp', 'src/modular/modules.cpp', 'src/modular/sample.cpp', 'src/core/envelope.cpp', 'src/core/effects.cpp',
         'third_party/mutable/plaits/dsp/physical_modelling/modal_voice.cc',
         'third_party/mutable/plaits/dsp/physical_modelling/resonator.cc',
         'third_party/mutable/plaits/resources.cc',
         'third_party/mutable/plaits/dsp/chords/chord_bank.cc', 'third_party/mutable/plaits/dsp/engine/additive_engine.cc', 'third_party/mutable/plaits/dsp/engine/bass_drum_engine.cc', 'third_party/mutable/plaits/dsp/engine/chord_engine.cc', 'third_party/mutable/plaits/dsp/engine/fm_engine.cc', 'third_party/mutable/plaits/dsp/engine/grain_engine.cc', 'third_party/mutable/plaits/dsp/engine/hi_hat_engine.cc', 'third_party/mutable/plaits/dsp/engine/modal_engine.cc', 'third_party/mutable/plaits/dsp/engine/noise_engine.cc', 'third_party/mutable/plaits/dsp/engine/particle_engine.cc', 'third_party/mutable/plaits/dsp/engine/snare_drum_engine.cc', 'third_party/mutable/plaits/dsp/engine/speech_engine.cc', 'third_party/mutable/plaits/dsp/engine/string_engine.cc', 'third_party/mutable/plaits/dsp/engine/swarm_engine.cc', 'third_party/mutable/plaits/dsp/engine/virtual_analog_engine.cc', 'third_party/mutable/plaits/dsp/engine/waveshaping_engine.cc', 'third_party/mutable/plaits/dsp/engine/wavetable_engine.cc', 'third_party/mutable/plaits/dsp/engine2/chiptune_engine.cc', 'third_party/mutable/plaits/dsp/engine2/phase_distortion_engine.cc', 'third_party/mutable/plaits/dsp/engine2/six_op_engine.cc', 'third_party/mutable/plaits/dsp/engine2/string_machine_engine.cc', 'third_party/mutable/plaits/dsp/engine2/virtual_analog_vcf_engine.cc', 'third_party/mutable/plaits/dsp/engine2/wave_terrain_engine.cc', 'third_party/mutable/plaits/dsp/fm/algorithms.cc', 'third_party/mutable/plaits/dsp/fm/dx_units.cc', 'third_party/mutable/plaits/dsp/physical_modelling/string.cc', 'third_party/mutable/plaits/dsp/physical_modelling/string_voice.cc', 'third_party/mutable/plaits/dsp/speech/lpc_speech_synth.cc', 'third_party/mutable/plaits/dsp/speech/lpc_speech_synth_controller.cc', 'third_party/mutable/plaits/dsp/speech/lpc_speech_synth_phonemes.cc', 'third_party/mutable/plaits/dsp/speech/lpc_speech_synth_words.cc', 'third_party/mutable/plaits/dsp/speech/naive_speech_synth.cc', 'third_party/mutable/plaits/dsp/speech/sam_speech_synth.cc', 'third_party/mutable/plaits/dsp/voice.cc',
         'third_party/mutable/stmlib/dsp/units.cc', 'third_party/mutable/stmlib/utils/random.cc',
         'third_party/mutable/clouds/dsp/granular_processor.cc', 'third_party/mutable/clouds/dsp/correlator.cc', 'third_party/mutable/clouds/dsp/mu_law.cc', 'third_party/mutable/clouds/dsp/pvoc/frame_transformation.cc', 'third_party/mutable/clouds/dsp/pvoc/phase_vocoder.cc', 'third_party/mutable/clouds/dsp/pvoc/stft.cc', 'third_party/mutable/clouds/resources.cc', 'third_party/mutable/stmlib/dsp/atan.cc', 'third_party/mutable/rings/dsp/part.cc', 'third_party/mutable/rings/dsp/string_synth_part.cc', 'third_party/mutable/rings/dsp/resonator.cc', 'third_party/mutable/rings/dsp/string.cc', 'third_party/mutable/rings/dsp/fm_voice.cc', 'third_party/mutable/rings/resources.cc', 'third_party/mutable/beads/dsp/processor.cc', 'third_party/mutable/beads/dsp/delay_controller.cc', 'third_party/mutable/beads/dsp/delay_clock.cc', 'third_party/mutable/beads/dsp/mu_law.cc', 'third_party/mutable/beads/dsp/synth.cc', 'third_party/mutable/beads/dsp/trigger_generator.cc', 'third_party/mutable/beads/resources.cc', 'third_party/mutable/elements/dsp/part.cc', 'third_party/mutable/elements/dsp/voice.cc', 'third_party/mutable/elements/dsp/exciter.cc', 'third_party/mutable/elements/dsp/resonator.cc', 'third_party/mutable/elements/dsp/string.cc', 'third_party/mutable/elements/dsp/tube.cc', 'third_party/mutable/elements/dsp/multistage_envelope.cc', 'third_party/mutable/elements/dsp/ominous_voice.cc', 'third_party/mutable/elements/resources.cc', 'third_party/mutable/warps/dsp/modulator.cc', 'third_party/mutable/warps/dsp/oscillator.cc', 'third_party/mutable/warps/dsp/vocoder.cc', 'third_party/mutable/warps/dsp/filter_bank.cc', 'third_party/mutable/warps/resources.cc', 'third_party/mutable/marbles/random/t_generator.cc', 'third_party/mutable/marbles/random/x_y_generator.cc', 'third_party/mutable/marbles/random/output_channel.cc', 'third_party/mutable/marbles/random/lag_processor.cc', 'third_party/mutable/marbles/random/quantizer.cc', 'third_party/mutable/marbles/random/discrete_distribution_quantizer.cc', 'third_party/mutable/marbles/ramp/ramp_extractor.cc', 'third_party/mutable/marbles/resources.cc']
files.extend(['src/modular/spans_engine.cpp', 'src/modular/spans_module.cpp', 'third_party/mutable/stages/segment_generator.cc', 'third_party/mutable/stages/resources.cc'])
files.extend(['src/modular/tides_module.cpp', 'third_party/mutable/tides2/poly_slope_generator.cc', 'third_party/mutable/tides2/ramp/ramp_extractor.cc', 'third_party/mutable/tides2/resources.cc'])
for i, file in enumerate(files):
    ET.SubElement(group, 'FILE', id=f'optifile{i}', name=pathlib.Path(file).name,
                  compile='1', resource='0', file='../'+file)
modules = base.find('MODULES')
for m in list(modules):
    if m.attrib['id']=='juce_audio_plugin_client': modules.remove(m)
app.append(modules)
exporters=ET.SubElement(app,'EXPORTFORMATS')
# Request 231: Optidrummer's CC0 factory samples, staged by tools/drum_samples/stage_bundle.sh.
exporter=ET.SubElement(exporters,'XCODE_MAC', targetFolder='Builds/MacOSX', extraFrameworks='ApplicationServices',
                       customXcodeResourceFolders='../build/optidrummer-bundle/Optidrummer')
configs=ET.SubElement(exporter,'CONFIGURATIONS')
ET.SubElement(configs,'CONFIGURATION',name='Release',isDebug='0',optimisation='3',targetName='Optisynth')
paths=ET.SubElement(exporter,'MODULEPATHS')
for m in modules:ET.SubElement(paths,'MODULEPATH',id=m.attrib['id'],path='/Users/yanwhite/JUCE/modules')
ET.SubElement(app,'JUCEOPTIONS',JUCE_STRICT_REFCOUNTEDPOINTER='1',JUCE_WEB_BROWSER='0',JUCE_USE_CURL='0')
ET.indent(app)
ET.ElementTree(app).write(root/'app/OptisynthApp.jucer',encoding='UTF-8',xml_declaration=True)
