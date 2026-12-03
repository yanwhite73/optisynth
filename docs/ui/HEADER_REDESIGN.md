# Header redesign (request 210, with request 211)

Yan, 30 November 2026, with a screenshot of the 0.0.58 header: "this really needs a full redesign for ui/ux".

## What was wrong in 0.0.58

The header had 23 controls in two rows of equal-weight grey buttons, placed by hand with pixel constants.

- **No grouping.** Preset actions, Randomise, the view switch and the audio buttons sat in one row with similar spacing. The sequencer transport shared a row with the tempo slider, a cryptic readout ("1083 : 3.8 / DSP 6%") and a long status sentence.
- **Duplicates.** **Silence** called the same `stopAudio()` as **Stop audio**. **Browse** repeated the preset field, which already opens the browser.
- **Odd placement.** **Signal flow** is a third way to view the patch, but it sat under the title instead of next to Panel and Modular. **Cables** sat beside it, although it only applies to the rack. The zoom group moved between rows depending on the view.
- **Misleading audio state (request 211).** "audio off" and the DSP figure followed the `running` flag set by Start audio, not whether the device callback was actually running. Nothing showed a stalled device.
- **Status in the header.** Messages such as "Sequence playing: Weft, Probability grid, … (−25.5 dBFS RMS)" took the widest slot of the header and changed constantly.
- **Unlabelled tempo.** The tempo was a 176-pixel slider with no name; its value box carried "BPM".

## Existing options (frameworks first)

| Need | Option | Fit |
|---|---|---|
| Row layout that adapts from 1120 to 2560 pt | `juce::FlexBox` with fixed, minimum and maximum item widths | Used. It replaces the pixel constants. Text sizes stay fixed; only flexible items grow. |
| Segmented view switch | `TextButton::setConnectedEdges` with a radio group | Used for Panel, Modular, Flow and for the preset arrows. |
| Icon and text buttons | The existing `optiui::HeaderLook` and `iconPath` (request 184) | Reused, so the new rows share one icon set. |
| Tempo as a drag field | `Slider::LinearBar` shows its value as text, drags horizontally and accepts typed values on double-click | Used. The scroll wheel stays disabled (request 55). |
| DSP load and audio state | No built-in meter. `AudioDeviceManager::getCpuUsage` measures the whole callback, but `Player::load` already measures the DSP. | A small painted meter reads `Player::load`. A heartbeat counter in `getNextAudioBlock` shows whether callbacks are actually arriving. |
| Status bar | `juce::Label` with ellipsis and a tooltip for the full text | Used. |

No open-source JUCE header component fits better than FlexBox and the existing look-and-feel; the layout is specific to this instrument.

## Design

```text
┌ Row 1 — the patch ────────────────────────────────────────────────────────────────────────┐
│ OPTISYNTH   ‹ › [★ Weft variation · edited ▾  Template · generated] [≡ Browse] [⤓ Save]     │
│ 0.0.59                                                [🎲 Randomise]   [Panel|Modular|Flow] ⚙ │
├ Row 2 — playing ──────────────────────────────────────────────────────────────────────────┤
│ [▶ Play] [⟲] [ 74.0 BPM ] [🎲 Roll seq]  1083.3.4         [⏻ Audio on] [DSP ▮▮▯ 6%] [🔇 Silence] │
├ Row 3 — this view ───────────────────────────────────────────────────────────────────────┤
│ Modular: [+ Add module] [Remove]  [Cables] Output [cumulus/out ▾] [Matrix] [Focus]  − Auto + Fit │
│ Panel:   14 controls in 3 sections · layout saved with the patch                  − Auto + Fit │
│ Flow:    Select a module to trace its connections                                             │
└───────────────────────────────────────────────────────────────────────────────────────────┘
  … body …
  Status bar: the latest message (errors in orange), full text in its tooltip
```

1. **Row 1, the patch.** This row holds the brand and version, the preset arrows, the preset field (favourite star, name, an "edited" mark, category and tags, opens the browser), Browse, Save and **Randomise**. Randomise is the one accented action. The Panel | Modular | Flow switch is one segmented control, and settings sits at the right end.
2. **Row 2, playing.** The sequencer transport comes first: Play/Stop, Restart, a tempo drag field, Roll seq, and the position as bar.beat.sixteenth. The audio engine is at the right:
   - The **Audio** toggle shows on, off or stalled. It is on only while device callbacks arrive.
   - A **DSP meter** reads `Player::load`.
   - **Silence** stops the sequencers and releases every note. The audio stays on, so the next key plays at once.
3. **Row 3, the current view.** It has the same height and position in every view, with zoom always at its right end. In the Modular view the rack tools move here; in the Panel and Flow views, the summary and hint text moves up from the footer.
4. **Status bar.** The footer line under the body shows the latest message, which the header used to carry.

Visual grouping: the header band has its own background and a divider. Each group sits on a slightly raised rounded well. Buttons are 32 pt high, separated by 6 pt within a group and 16 pt between groups.

## Success criteria and checks

- At 1120 × 800 (the minimum) and 1440 × 940, no header control overlaps another or is clipped; the preset field is at least 240 pt wide. A native check asserts non-overlap and records `header-1120.png` and `header-1440.png`.
- Panel, Modular and Flow are one radio group. Choosing one deselects the others and shows the matching body. Flow can be left by choosing Panel or Modular.
- Row 3 is visible in all three views, and zoom sits at its right end in Panel and Modular.
- Silence leaves the device running and stops the sequencer; Audio off closes the device. The Audio state follows the callback heartbeat: on while callbacks arrive, stalled if they stop for 0.5 s while the device is open.
- The tempo drag field changes the patch tempo and ignores the scroll wheel.
- Status messages appear in the status bar; errors are orange.

Request 211's freeze cannot be reproduced offline. The heartbeat display makes a stalled device visible instead of showing "audio off".

### Mute and Solo

Output mix, the layer mixer and sequencer track controls use the same Mute and Solo buttons. Idle uses an outlined charcoal surface and light text. Active uses a filled amber surface, dark text and a checkmark. The checkmark conveys state in grayscale. Labels stay in place across successive clicks. Review the two states side by side on actual mixer channels, with an empty layer for the disabled state.
