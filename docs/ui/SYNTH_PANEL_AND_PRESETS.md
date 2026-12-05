# Rack density, synth-panel view and preset browser

> **Superseded in part by request 72 (0.0.17).** The transform zoom described
> below shrank text with everything else. It was replaced by a density control
> built on JUCE Grid/FlexBox: knob size and spacing change, text sizes never do.
> Rows can now be set by hand and are saved in the patch (`rack.rows`). User
> presets live in `~/Music/Optisynth/Presets/User`. See the request 72 section
> at the end.

Request 71, 20 November 2026. This note was written before implementation. It
records the mechanism, the file format and the success criteria. The results
section at the end is filled in after the native checks.

## What changes

### 1. Header

The three loose button rows become three bands:
- **Preset bar:** previous / next, favourite star, the current preset name with
  its category and tags (click to browse), and Save.
- **View switch:** Panel | Modular, plus a menu for the view preference.
- **Transport:** play, restart, tempo, position and DSP load. The status message
  sits on the same band.
- **Rack tools** (modular view only): add / remove module, instrument output,
  matrix, focus and zoom.

### 2. Rack zoom

- The rack sits inside a zoom host in the viewport, and the host scales it with
  a component transform. Text and knobs are drawn as vectors, so they stay sharp
  at any zoom. Mouse hits and popup positions follow the transform.
- Range is 50–200%, using −, + and Fit buttons, ⌘− / ⌘= / ⌘0 and trackpad
  pinch. The scroll wheel still only scrolls (request 55).
- Modules wrap into rows at the zoomed width. Zooming out therefore shows more
  modules at once, instead of shrinking one long row.
- **Fit** picks the largest zoom at which the whole rack is visible without
  scrolling.
- Zoom is a per-user preference. It is not stored in the patch.

### 3. Synth-panel view

- A fixed front panel of the patch's playing controls, with no sockets or
  module selectors. It is built from the same parameters as the rack, so
  editing either view moves the same values, the same audio-thread handles and
  the other view's knob.
- **Layout source:**
  1. **Curated:** the patch carries a `panel` with titled sections. Each section
     lists `{node, parameter, label}`. The factory pads have curated panels:
     oscillators, mixer, poly-mod, filter, both envelopes, voices, modulation
     and effects.
  2. **Automatic,** when the patch has no layout: one section per module, in
     rack order.
     - Modules without parameters are skipped.
     - Large modules show a reduced set: the Spectral engine shows its main page.
     - Sequencers get a button that opens their editor.
     - Mixer inputs are labelled with the module that feeds them.
- A layout control whose module or parameter no longer exists is dropped when
  the patch changes, for example after replacing a module.
- **Styles** are original colour schemes: graphite, slate, walnut and ivory.
  None copies a manufacturer's panel.
- Sections wrap into rows. The knob size is the largest that fits the window,
  between 60 and 96 px. Below that minimum, the panel scrolls vertically.

**Which view opens.** The patch stores `view` (`panel` or `modular`).
- The preference "Open patches in" offers: patch's saved view (default), always
  modular, or always panel.
- Switching view by hand updates the patch's `view`, so the next save keeps it.

### 4. Preset browser

An overlay over the rack/panel area. It opens from the preset name or Browse and
closes with Esc.
- **Left:** collections — All, Favourites, Factory, User — then categories, each
  with counts.
- **Top:** a search box covering name, category, tags and description, and tag
  chips. Selected tags must all match.
- **Middle:** a sortable table with columns ★, Name, Category, Tags and Source.
  - Click selects a preset. Double-click or Return loads it.
  - Clicking the ★ cell toggles favourite.
  - Up/down arrows move the selection.
- **Right:** details of the selected preset.
  - **Save details** edits the selected preset’s name, category, tags and description. It works for factory and user presets, even while another sound is loaded.
  - To overwrite the sound you opened, use **Save** (⌘S), keep its name, then choose **Save to library → Replace**. Enter an unused name to save a separate preset.
- **Footer:**
  - library folder;
  - Add folder… (for example the repository's `patches/`);
  - Reveal;
  - Import file…;
  - Keep current sequence.

**Categories:** Pad, Keys, Lead, Bass, Percussion, Sequence, Texture, Drone,
Template. **Tags** are free text, lower-case, up to 16 per preset.

Previous / next step through the browser's current filtered and sorted list.

## Storage

| What | Where | Why |
| --- | --- | --- |
| Category, tags, description, name | Inside the `.optisynth` file (`info`) | Travels with the patch |
| Preferred view and curated panel | Inside the file (`view`, `panel`) | "Dependent on patch" |
| Favourites, zoom, view preference, extra library folders, Keep sequence | `~/Library/Application Support/Optisynth/Optisynth.settings` | Per user, not per patch |
| Edits to factory presets | `~/Music/Optisynth/Presets/Factory/<starter ID>.optisynth` | The browser keeps the preset’s factory identity and favourite when its name or sound changes. |
| User library | `~/Music/Optisynth/Presets/` (created on first save) | Ordinary files the user can back up |

**Patch format** version 6 adds three optional fields: `info`, `view` and
`panel`. Versions 1–5 still load, with empty metadata.

Editing a user preset's metadata changes only those fields:
1. Parse the JSON.
2. Replace `info`.
3. Run the full patch validation.
4. Write to a temporary sibling, then replace the file.

The rest of the file is preserved as written.

**Native checks** never touch the real settings or library. Snapshot mode puts
both inside the snapshot directory.

## Success criteria (native snapshot checks)

1. **Factory catalogue.** It lists all 21 starters. Each has a valid category and
   at least one tag, and loading by catalogue gives the same audio as before.
2. **Filtering.**
   - Category, tag, search and favourites filters return the expected presets.
   - Favourites persist in the settings file across a reload.
3. **Saving and editing.**
   - Saving to the library writes a version 6 file, and scanning finds it with
     its metadata.
   - Editing its tags keeps it loadable and its audio identical.
4. **Previous / next** follow the filtered list and wrap at its ends.
5. **Synth-panel controls.**
   - Panel → DSP handle and rack card.
   - Rack card → panel.
   - Panel edits are saved in the patch.
6. **Views.**
   - Pads open in the panel view under "patch's view".
   - "Always modular" overrides that.
   - Manual switching is saved with the patch.
7. **Panel layout.**
   - Automatic layout covers non-curated patches.
   - Panel controls stay in bounds without overlap at the default and minimum
     window sizes.
8. **Zoom.**
   - At Fit, the 12-module pad rack is visible without scrolling.
   - At 150%, the host is larger than the viewport.
   - Selecting a module scrolls it into view at any zoom.
9. **Format.**
   - Version 6 round-trips info, view and panel.
   - A version 5 file still loads.
   - A panel referencing a missing parameter is rejected on read.
   - Replacing a module prunes stale panel controls.
10. **Captures.** The four pad panels, an automatic panel, the browser, the save
    form, minimum-size panel and browser, and the rack at 60% and 150%. Each is
    inspected before delivery.

## Results (20 November 2026, 0.0.16)

All ten criteria pass in the native checks (`panel-browser-check.txt`), on the
delivered binary. The existing UI, sequencer and pad checks also still pass.

**Measured behaviour:**
- The 12-module OB swell rack fits at 65% at the default window size, and at
  50% at the minimum size. Both show two rows.
- At 150% the rack scrolls both ways, and selecting a module scrolls it into
  view.
- The curated pad panels have 47 to 53 controls in 9–10 sections. They fit
  without scrolling at the default size, and scroll vertically at the minimum
  size.

**Captures** in `build/sequencer-ui-review/`, all inspected:
- `panel-ob-swell.png`, `panel-prophet.png`, `panel-xpander.png` and
  `panel-drone.png`;
- `panel-automatic.png` and `panel-minimum.png`;
- `browser.png`, `browser-save.png` and `browser-minimum.png`;
- `rack-zoom-fit.png`, `rack-zoom-60.png`, `rack-zoom-150.png` and
  `rack-zoom-fit-minimum.png`.

**Fixed after the first inspection:**
- The Panel / Modular switch did not show which view was active.
- Slow LFO rates read "0.0 Hz". Hz values below 1 now show three decimals,
  for example 0.030 Hz.
- The preset table showed a needless horizontal scrollbar.
- Spare panel height collected at the bottom. Sections now grow up to 35% taller
  to use it.

**Not done yet:**
- **Editing a panel layout by hand,** for example right-click → "show on panel".
  Today a patch either carries a curated layout or gets the automatic one.
- **Modulation-route depths as panel controls,** such as wheel → cutoff.
- **Pinch** is exercised through the same handler the trackpad uses. A real
  gesture has not been checked by hand.
- **The minimum window size** needs a vertical scroll for a full pad panel.
- **Untested by a person:** keyboard browsing in the table, the overwrite
  dialog, Add folder and Reveal. None of these was clicked through by a person.

## Request 72 rework (0.0.17)

**What was wrong in 0.0.16** (Yan's hands-on review):
- Uniform transform scaling made the text tiny when zoomed out.
- Modules could not be put in rows.
- The browser did not list a preset saved in the repository's `patches/` folder.
- "The arrows don't work".
- The keyboard was silent.

**What changed:**
- **Layout.** Cards use JUCE `Grid`, each column as wide as its widest
  text: label, range ends, every choice and the current value. Sockets use a
  wrapping `FlexBox`. The rack is a wrapping `FlexBox`, and cards in a row
  share the row's height.
- **Text.** Fixed sizes everywhere: labels 11, values 12.5, sockets 10,
  headers 10.5.
- **Density.** Five steps, Compact to Large (knobs 32–60 px), set by −, +,
  Fit, Cmd − / = / 0 or pinch. Fit picks the largest step that shows the
  whole rack; when none does, it uses Compact and scrolls.
- **Rows.** Right-click a card, or use its ⋯ button:
  - start a new row;
  - join the row above;
  - move left or right;
  - return to automatic rows.

  Hand-set rows are saved in the patch. Removed modules leave the rows and new
  modules join the last row.
- **Synth panel.** The same `Grid`/`FlexBox` approach, with no stretched
  spacing. A sequencer the curated layout omits gets its own section first.
- **Presets.** The browser scans `~/Music/Optisynth/Presets` and saves into
  `Presets/User`. Yan's patch was moved there (request 73).
- **Arrows:**
  - Header arrows step through all presets when the current one is outside
    the browser's filter.
  - Left/Right keys step presets.
  - The browser list takes focus on opening, so up/down and Return work.
- **Keyboard.** Diagnosed by reproduction. Keep current sequence (on by
  default, request 60) wired the startup sequencer into the pad's voice mixer,
  which cut the keyboard off. The voice mixer now merges live keys with
  sequencer notes, via a new parameter *Keyboard: Plays too* (default) or
  *Seq only*. Keyboard notes carry their own source tag, so sequencer note-offs
  and resets leave held keys alone. There are 5 new DSP checks.

**Checks.** `panel-browser-check.txt` adds the following:
- every module card at three densities: in bounds, no overlap, text fits;
- fixed text sizes and equal row heights;
- Compact shorter than Normal;
- Fit behaviour;
- hand-set rows saved and pruned;
- pinch steps;
- header arrows and arrow keys, including outside the filter;
- browser down/Return;
- `Presets/User` listed;
- the keyboard plays a sequencer-driven pad.

Captures in `build/ui-review-72/` were inspected. That inspection caught
"Normal 2x" clipped by the value box's inner padding and a stale status line;
both are fixed.

**Not verified by a person yet:**
- real trackpad pinch;
- right-click on a card;
- the overwrite dialog.

## Signal flow in 0.0.20

Click **Signal flow** below the Optisynth name. Read the arrows from source to
destination. Select a module to highlight its connections and inspect the exact
ports below the diagram. The legend identifies audio, control, note and matrix
connections. Matrix rows include their modulation depth. Scroll the diagram for
larger patches. Click **Signal flow** again to return to the controls.

For example, open **Glass loops** and select **vca**. The glass oscillator
feeds its audio input, **amp_env** controls gain, and its output goes to the
voice mixer before the stereo delay. The diagram shows the patch cables.
Keyboard note distribution within the voice mixer and DSP inside a module
are internal to those modules.

For the OB filter, inspect **filter.fm** in Signal flow or hover **FM depth**.
OB swell uses Oscillator B, Reed squelch uses its sub, and Prophet poly-mod
uses the poly-mod output. On an older saved patch with **FM / NO INPUT**, open
Modular, click the filter's **FM** input jack and choose an oscillator output.

### Patch cables on the Modular rack

Open **Modular** to see the current patch drawn between the module jacks.
Hover a jack to trace its cables. Teal carries audio, amber carries control
signals and blue carries notes. Cables run above the socket labels and along
the rack margin between rows. An output can feed several inputs.

- Drag an output to an input to add a cable.
- Grab the **patched input** for a particular cable. Drop on another input to
  move its destination, or on an output to change its source.
- Drop that plug on empty rack space to disconnect it. Dropping over a knob
  or an incompatible jack cancels. Clicking a jack still opens its routing menu.

**Cables**, beside **Signal flow**, hides or shows the wiring while you adjust
the controls. Optisynth remembers that display preference. **Signal flow** also
shows parameter-matrix assignments and the final instrument output.

### Modulating modal percussion

Click **LFO** beside **Decay** in the rack or on the synth panel. This adds a
sine LFO, patches its output to the modal module's **DECAY** jack, and selects
the LFO for editing. **Rate** sets the speed and **Depth** sets the excursion
about the Decay knob. The initial settings are 1 Hz and 0.35 on the 0–1 decay
range. Click **CV** beside an assigned control to select its source again.

Modal Percussion and Modal Resonator expose **MAT**, **BRIGHT** and **DECAY**
jacks for Material, Brightness and Decay. An existing LFO, envelope or sequencer
CV output can be patched directly to any of them. Per-route signed amounts for
parameter modulation are also available in **Matrix**.

### String afterglow — VCO1

VCO1 OUT feeds oscillator mixer input A. Pitch, Fine, Drift, the three waveform
levels and Level affect that oscillator. Saw, Pulse and Triangle set proportions
when their sum exceeds one. Pulse Width affects the pulse component. The factory
sound starts with Pulse at zero, so bring it up before auditioning Pulse Width.

PWM Depth scales the signal at VCO1 PWM. FM Depth scales the signal at VCO1 FM.
Both sockets start empty in String afterglow. The ten rack knobs are also
destinations in Modular → Matrix. For width modulation, choose breath / out as
source and vco1 / Pulse width as destination with a small depth. Alternatively,
patch breath OUT to VCO1 PWM and use PWM Depth. For oscillator FM, connect
VCO2 OUT to VCO1 FM and bring up FM Depth from zero. The curated Strings
panel's FM Depth controls the filter, which has its own FM input.

Analog VCO knobs carry a small lamp. A filled green lamp means the control is
ready in this patch. A hollow lamp and dimmed knob mean that a routing or level
condition is missing. Hover over the knob for the reason. You can set its value
before connecting the cable. The cue follows oscillator routing, FM and PWM
inputs, waveform levels, and output level. A nonzero matrix route to a level
counts as a way for that level to rise. The lamps describe the patch setup and
stay steady between notes.

## Compact rack cards, request 300

Automatic rows size small cards to a third or half of a standard rack height. One third fits a single control row, its label and value, the header and a bank of sockets at the chosen knob density. Two half cards line up with three third cards, including their gaps. The packer fills available space under a card when a neighbour is taller or the next card would wrap. A wide device keeps its measured width. Cards with more controls or sockets expand to their measured height. If the entire rack fits on screen at its intrinsic panel heights, the layout can use those heights to avoid a scrollbar.

Cables leave the socket bank at the left edge of the module and travel along the shelf gutter. Manual rows keep the stored order and row breaks. Choose **Automatic rows** from a module's menu to enable stacking in a patch with hand-arranged rows.
