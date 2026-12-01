#!/bin/sh
set -eu
cd "$(dirname "$0")/.."
mkdir -p build/logs
python3 tools/make_app_project.py
sh tools/drum_samples/stage_bundle.sh
/Users/yanwhite/JUCE/Projucer.app/Contents/MacOS/Projucer --resave app/OptisynthApp.jucer > build/logs/app-project.log 2>&1
if ! xcodebuild -project app/Builds/MacOSX/Optisynth.xcodeproj -configuration Release -jobs 2 ARCHS=arm64 CODE_SIGN_IDENTITY=- CONFIGURATION_BUILD_DIR="$PWD/build/app-candidate" build > build/logs/app-build.log 2>&1; then
    grep -n -A 5 -E 'error:|BUILD FAILED|failed:' build/logs/app-build.log
    exit 1
fi
tail -5 build/logs/app-build.log
python3 tools/package_app_icon.py build/app-candidate/Optisynth.app --sign
python3 tools/deliver_app.py build/app-candidate/Optisynth.app \
    --qualification 'Compiled and signature checked. Native UI checks and visual review pending.'
