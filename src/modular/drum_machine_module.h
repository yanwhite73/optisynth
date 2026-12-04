#pragma once
#include "runtime.h"
#include "../drum/drum_arrangement.h"

// Optidrummer as a rack node (requests 224, 227–231): one instrument with its own
// lanes, patterns and returns, following the shared transport. Notes play lanes
// (C1 = lane 1, an octave covers all 12 lanes). Design: docs/architecture/DRUM_MACHINE.md.
namespace optisynth {
constexpr int drumLanes = 12;
enum DrumGlobal { DrumKit, DrumPart, DrumFill, DrumLevel, DrumRun, DrumGlobalCount };
enum DrumLaneControl { DrumMute, DrumLaneLevel, DrumTune, DrumDecay, DrumTone, DrumSnap, DrumBlend, DrumDrive,
                       DrumLaneControlCount };
constexpr int drumIndex(int lane, int field) { return DrumGlobalCount + lane * DrumLaneControlCount + field; }
std::string drumLaneKey(int lane, const char* field); // "lane3_tone"

Panel drumMachinePanel();
std::unique_ptr<AudioModule> makeDrumMachine(const NodeSpec&, const SampleBank& = {});
std::string drumStrokeKey(const std::string& node, int lane, int stroke, int strength);
// Folder searched by file name (recursively) for the factory kits' samples. The app's
// default is Contents/Resources/Optidrummer inside its bundle.
void setDrumSampleFolder(const std::string&);
std::string drumSampleFolder();
std::string drumRecordingPath(const std::string& name);
// Loads (once) and returns a factory sample; preparation threads only.
drum::SamplePtr drumSample(const std::string& name);
// A factory kit by index, with samples, and its patterns without loading samples.
drum::Kit drumKit(int index);
std::shared_ptr<const drum::Arrangement> drumFactoryArrangement(int kit);
// Lane names and articulation counts for the editor.
std::vector<std::string> drumLaneNames(int kit);
}
