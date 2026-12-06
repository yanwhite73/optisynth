#!/usr/bin/env python3
"""Build the arm64 modular VST3 or its offline host under build/, without installation."""
import argparse
import os
from pathlib import Path
import subprocess
import xml.etree.ElementTree as ET

root = Path(__file__).resolve().parents[1]
parser = argparse.ArgumentParser(description=__doc__)
parser.add_argument('--host', action='store_true', help='build the offline VST3 check instead')
args = parser.parse_args()
juce = Path(os.environ.get('JUCE_ROOT', str(Path.home() / 'JUCE')))
src = root / 'plugin/modular'
out = root / 'build/modular-vst3'
name = 'OptisynthHostCheck' if args.host else 'Optisynth'
project_dir = out / ('host-project' if args.host else 'project')
project_dir.mkdir(parents=True, exist_ok=True)
app = ET.parse(root / 'app/OptisynthApp.jucer').getroot()
project = ET.Element('JUCERPROJECT', id='OsmH01' if args.host else 'OsmV01', name=name,
                     projectType='consoleapp' if args.host else 'audioplug', version='0.1.7',
                     companyName='Yan White', bundleIdentifier='com.yanwhite.optisynth.' + ('hostcheck' if args.host else 'modular'),
                     useAppConfig='0', addUsingNamespaceToJuceHeader='0', cppLanguageStandard='17',
                     jucerFormatVersion='1')
modules = [m.get('id') for m in app.find('MODULES')]
sources = [src / ('HostCheck.cpp' if args.host else 'Processor.cpp')]
if args.host:
    sources.append(src / "HostWindowCheck.mm")
exporter_attrs = {}
if not args.host:
    project.attrib.update(pluginFormats='buildVST3', pluginCharacteristicsValue='pluginIsSynth,pluginWantsMidiIn',
                          pluginName=name, pluginDesc='Optisynth modular instrument', pluginManufacturer='Yan White',
                          pluginManufacturerCode='Ywht', pluginCode='OsM1', defines=app.get('defines'))
    # Share the standalone's compiled engine manifest. Resolve its include paths in this checkout.
    include_dirs = ['third_party/mutable', 'third_party/4ms/enosc', 'third_party/4ms/enosc/src', 'third_party/4ms/enosc/lib/easiglib']
    project.set('headerPath', '\n'.join(str(root / d) for d in include_dirs))
    sources.extend((root / 'app' / f.get('file')).resolve() for f in app.iter('FILE')
                   if f.get('compile') == '1' and f.get('file') != '../app/Main.cpp')
    modules.append('juce_audio_plugin_client')
    samples = Path(os.environ.get('OPTISYNTH_DRUM_RESOURCES', str(root / 'build/optidrummer-bundle/Optidrummer'))).resolve()
    manifest = (root / 'tools/drum_samples/vcsl_manifest.txt').read_text().splitlines()
    missing = [p for p in ['LICENSE-VCSL.txt', *(Path(p).name for p in manifest)] if not (samples / p).is_file()]
    if samples.name != 'Optidrummer' or missing:
        raise SystemExit('Stage factory resources with sh tools/drum_samples/stage_bundle.sh before building')
    exporter_attrs['customXcodeResourceFolders'] = str(samples)
group = ET.SubElement(project, 'MAINGROUP', id='OsmSrc', name=name)
for i, file in enumerate(sources):
    ET.SubElement(group, 'FILE', id=f'osm{i}', name=file.name, compile='1', resource='0',
                  file=os.path.relpath(file, project_dir))
mods = ET.SubElement(project, 'MODULES')
ex = ET.SubElement(ET.SubElement(project, 'EXPORTFORMATS'), 'XCODE_MAC', targetFolder='Xcode', **exporter_attrs)
ET.SubElement(ET.SubElement(ex, 'CONFIGURATIONS'), 'CONFIGURATION', name='Release', isDebug='0',
              optimisation='3', targetName=name, enablePluginBinaryCopyStep='0')
paths = ET.SubElement(ex, 'MODULEPATHS')
for module in modules:
    ET.SubElement(mods, 'MODULE', id=module, showAllCode='1', useLocalCopy='0', useGlobalPath='0')
    ET.SubElement(paths, 'MODULEPATH', id=module, path=str(juce / 'modules'))
ET.SubElement(project, 'JUCEOPTIONS', JUCE_WEB_BROWSER='0', JUCE_USE_CURL='0',
              JUCE_VST3_CAN_REPLACE_VST2='0', JUCE_PLUGINHOST_VST3='1' if args.host else '0')
file = project_dir / f'{name}.jucer'
ET.ElementTree(project).write(file, encoding='utf-8', xml_declaration=True)
logs = root / 'build/logs'
logs.mkdir(parents=True, exist_ok=True)
log = logs / ('modular-vst3-host-build.log' if args.host else 'modular-vst3-build.log')
with log.open('w') as f:
    for cmd in ([str(juce / 'Projucer.app/Contents/MacOS/Projucer'), '--resave', str(file)],
                ['xcodebuild', '-project', str(project_dir / 'Xcode' / f'{name}.xcodeproj'),
                 '-target', f'{name} - ' + ('ConsoleApp' if args.host else 'VST3'), '-configuration', 'Release',
                 '-jobs', '2', 'ARCHS=arm64', 'MACOSX_DEPLOYMENT_TARGET=11.0', 'CODE_SIGN_IDENTITY=-',
                 'CONFIGURATION_BUILD_DIR=' + str(out / 'Release'), 'build']):
        if subprocess.run(cmd, cwd=root, stdout=f, stderr=subprocess.STDOUT).returncode:
            f.flush()
            print('\n'.join(line for line in log.read_text().splitlines() if 'error:' in line or 'BUILD FAILED' in line))
            raise SystemExit(f'Build failed. See {log}')
print(out / 'Release' / (name if args.host else name + '.vst3'))
