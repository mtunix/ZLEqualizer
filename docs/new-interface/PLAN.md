# Plan: the new interface on the ZL Equalizer 2 engine

What it should look like and do is in [SPEC.md](SPEC.md). This file says how to build it.
Code facts were read from upstream commit `aa92a630` (after 1.4.2, on the way to 1.5.0).

## Status

| Phase | What the user gets | Status |
|---|---|---|
| 0 | Own name and IDs, a test program, pictures of the editor from the command line | done with **placeholder** name, IDs and icon; built and tried on Linux only |
| 1 | The picture, drawn from the real parameters, with a stand-in for the sound | done on Linux; Figtree is missing, Inter stands in |
| 2 | The live sound | built and tested on noise, the mock's loop and quiet-then-loud sound; **open: the owner's judgement on real music in a host** |
| 3 | Dragging, the panel at the pointer, undo | built and tested on Linux, in a window and in REAPER; the new interface is on by default. The findings of two reviews are fixed. **Open: Windows and macOS** |
| 4 | Listening, and "only when too loud" | built and tested on Linux; bands, spots and Original fade without a click. **Open: the owner's judgement by ear** |
| 5 | Everything the mock leaves out | needs a mock first |
| 6 | Speed, hosts, release | speed: less processor use than the old interface on one Linux computer; the rest is not started |

Open decisions for the owner are [at the end](#open-decisions).

## In short

Replace what `PluginEditor` shows. Keep the audio engine, the parameters and the saved state as they are.
The new view is its own component with its own files. It reads the same engine outputs the old panels read, and
writes the same parameters. The engine needs small additions for listening: a spot where there is no band, and fades (phase 4).

**Not planned:** changing how anything sounds, changing parameter IDs, reading other plugins' sessions.

## What is there already

| Need | Use | Where |
|---|---|---|
| Sound before and after the EQ | `getAnalyzerSender()`: stream 0 is the input, 1 the output, 2 the side-chain | `source/zlp/controller.hpp`, `source/dsp/analyzer/` |
| Spectrum in dB: FFT at three sizes, smoothing, tilt | the steps in `FFTPanel::run` | `source/panel/curve_panel/fft_panel/fft_panel.cpp` |
| Exact response of a band | `Ideal` filters as in `ResponsePanel::updateCurveMags`, including scaled low/high pass | `source/panel/curve_panel/response_panel/response_panel.cpp` |
| Gain of a dynamic band right now | `getCurrentGain(band)` | `controller.hpp` |
| Side-chain level, for a threshold | `getSideLoudness(band)`; updated only for a dynamic band with a manual absolute threshold while the editor is open | `controller.hpp`, `controller.cpp` |
| Hearing one band | `base_.setSoloWholeIdx(band)`, off = `2 * kBandNum`; `SoloPanel` passes it to the controller | `source/panel/curve_panel/response_panel/solo_panel.cpp` |
| Free band, delete band, save and restore a band | `findOffBand`, `turnOffBand`, `writeBandToValueTree`, `applyBandFromValueTree` | `source/panel/helper/band_helper.hpp` |
| Safe order when making a band | set everything first, switch it on last | `MouseEventPanel::mouseDoubleClick` in `dragger_panel/mouse_event_panel.cpp` |
| Passing paths from a worker to the message thread | `TriBuffer`, `Notifier` | `source/panel/helper/tri_buffer.hpp`, `source/chore/thread/notifier.hpp` |
| Sliders, attachments, tooltips | ZLGUI | `source/gui` (submodule, our fork) |

### Traps

- **The analyser FIFO and the `Notifier` flags have one reader.** `check()` clears the flag. The old
  `CurvePanel` and the new view must never both exist; build one or the other.
- **The EQ curve and the spectrum have separate dB scales today** (`PEQMaxDB` against `PFFTTopDB`/`PFFTMinDB`).
  The new picture needs one. This is why it cannot be made by restyling the old panels.
- **There is no undo.** `parameters_` is created with a `nullptr` undo manager.
- **There is no long-term average** for ordinary use. `SpectrumAccumulator` (EQ match) averages everything since
  reset with equal weight, so it never forgets.
- **Solo works only on a band that exists**, and it filters the sound *before* the EQ. The mock listens after it.
  Keep the engine's way.
- The defaults of `window_w` and `window_h` are far too small. They stay as they are; `getFirstSize` is used while the settings file has
  no size.
- `total_gain_scale` scales all gains. The picture must show the scaled gain; the panel shows the band's own.
- While `side_link` is on, the engine rewrites `side_filter_type`, `side_freq` and `side_q` whenever the band's own type,
  frequency or Q changes (`FilterAttach`). Restoring a band must set those three last, or with the link off (undo, phase 3).
- The editor's timers and threads only run while it is showing on a display. A test of the editor needs one too; a test of
  the processor does not.
- `SelectedBand` = `kBandNum` means nothing is selected.
- Accessibility (`source/accessibility/`, macOS and Windows) takes a pointer to the old `MatchControlPanel`
  in the `PluginEditor` constructor. The new interface passes null, which leaves EQ Match out for screen readers. It needs
  a new home before the old panels can go.

## Structure

New files in `source/panel/sound_view/`, namespace `zlpanel::sound`. CMake finds them by itself.
The first five hold no JUCE components, so the test program can check them directly.

| File | Job |
|---|---|
| `sound_scale.hpp` | Frequency ↔ x and dB ↔ y. The only place that knows pixels per dB |
| `usual_level.hpp` | The running average: add a frame, read the level, freeze, reset |
| `band_share.hpp` | Who owns the change in a column: colours for drawing, and the band under a point. **Drawing and clicking use the same function** |
| `band_words.hpp` | Zone words, sentences, number text, and reading typed numbers |
| `band_edit.hpp` | Panel values ↔ parameters, for one band, including the dynamic mapping |
| `edit_history.*` | Undo and redo |
| `sound_frame.hpp`, `sound_memory.hpp` | What the worker hands to the view; what the processor remembers while the editor is closed |
| `sound_spectrum.hpp` | The FFT steps of `FFTPanel::runFFT`: samples → dB per column |
| `sound_font.*` | The only place that knows the font |
| `sound_model.*` | Worker thread: spectrum, usual level, band responses → one `SoundFrame` in a `TriBuffer` |
| `sound_view.*` | Paints a `SoundFrame` and says what is where; takes no mouse events itself |
| `label_places.hpp` | Finds a place for every label |
| `band_panel.*` | The panel at the pointer |
| `panel_controls.hpp` | Buttons, sliders, numbers and the menu, for the panel and the top bar |
| `top_bar.*`, `sound_look.*` | Top bar; colours, sizes, font |
| `sound_gestures.*` | What the mouse means: every row of the gesture table. Holds no JUCE events and no clock, so tests run it in simulated time |
| `sound_keys.hpp`, `dot_focus.hpp` | Which key does what; the dots for the keyboard and screen readers |
| `listening.*` | The only place that turns hearing a band or a spot on and off |
| `input_state.*` | The buttons, keys and time right now, whatever events arrived; tests and the snapshot tool replace it |
| `new_main_panel.*` | Puts them together, with the same calls `PluginEditor` makes on `MainPanel` (`startThreads`, `stopThreads`, `repaintCallBack`) |

`SoundFrame` holds, for 520 columns: before, after and now, the gain shown, and each band's share; plus state, frequency,
gains and the height of the handle per band. Heights are **levels** (0 at the baseline, 1 at the top of the range), not y
values, so a new window size needs no new frame.

**One reader, and no listeners.** The worker of `sound_model` asks for all parameter values in every round and compares them
with the last ones. It does not use the engine's `Notifier` flags, so it cannot take one away from another reader. It is
still the only reader of the analyser FIFO.

Painting uses one component the size of the window. The mouse belongs to its owner, `new_main_panel`: it asks `SoundView` for
dots and for the band under a point, and sets a `ViewState` (selected and lit band, tag, listening, the place of the panel).

**The switch.** A CMake option `ZL_NEW_INTERFACE` picks which main panel `PluginEditor` builds. It is on by default from
phase 3. With it off, the old interface still works, to compare against. Phase 6 removes the option and the old panels.

**Upstream files we edit:** `PluginEditor.*`, `CMakeLists.txt`, the names, folders and logo in phase 0,
`accessible_layer.*` (EQ Match is optional), two members in `PluginProcessor.hpp` (the memory of the usual level, and the undo
history, so that both outlive the editor), `controller.*` in phase 4, and `property.*` (its folder, and whether a size was saved).
Nothing else before phase 6.

## From the mock to the parameters

Every ID below ends in the band number. Write with `updateValue`, or begin/end a gesture around a drag so hosts record it as one move.

| In the interface | Parameters |
|---|---|
| Frequency | `freq` |
| Gain | `gain`; for a dynamic band `target_gain` |
| Width in octaves, *w* | `q` = √(2^w) / (2^w − 1), and back: w = 2·asinh(1 / 2q) / ln 2 |
| Bell, Low shelf, High shelf, Low cut, High cut | `filter_type` 0, 1, 3, 4 (High Pass), 2 (Low Pass) |
| On / Off | `filter_status` On / Bypass |
| Delete | `turnOffBand`, which sets `filter_status` to Off |
| Only when too loud | see below |
| Threshold | `threshold_mode` Manual, `threshold_reference` Abs, `absolute_threshold` |
| Attack, Release | `attack`, `release` |
| Original | `total_bypass` |
| Colour | band number modulo 8. `findOffBand` gives the lowest free one, so the first eight differ. Nothing to save |

**Only when too loud.** The engine moves a band from `gain` to `target_gain` as the sound passes the threshold.

- On: `target_gain` ← `gain`, `side_lr_mode` ← `lr_mode`, `side_link` on, `dynamic_bypass` off, `dynamic_on` on, `gain` ← 0.
  `turnOnOffDynamic` is the model for the order, but it picks its own target, so write our own in `band_edit.hpp`.
- Off: `gain` ← `target_gain`, then `turnOnOffDynamic(…, false, …)` to reset the rest. `EditHistory` remembers what the rest was, so that On
  brings it back; undo and redo know it too. It is not saved, because the format has no place for it.
- The threshold starts on **Auto**, the engine's default. The row reads "Auto"; moving it or typing switches to Manual,
  a double-click back to Auto.
- A session may hold a dynamic band whose `gain` is not 0. Then the picture shows `getCurrentGain`, the label
  reads "−2 … −8 dB", and Gain edits `target_gain`. Never change `gain` just because the panel was opened.

**Undo.** `edit_history` keeps snapshots of whole bands. One step begins when a drag, wheel run, typed value or button starts and ends
with it. Only bands touched in that step are stored and restored. Changes from the host's automation are
not steps. Store normalised values, not text as `writeBandToValueTree` does, so undo is exact.

**Stereo.** The view shows the average of both channels. A Stereo band counts in full. For Left, Right, Mid or Side
bands, average the power of the two channels: `10·log10((1 + 10^(g/10)) / 2)`. That is exact when both halves are equally
loud and close enough otherwise. Clicking still finds them.

## The usual level

The mock knows its loop; the plugin has to learn. This is the part most likely to feel wrong, so it gets its own rules:

- Per column, a decaying mean of the 4th power of the 0..1 level, time constant about 10 s. While less than that has
  been heard, divide by the weight so far, so the line is useful within a second.
- **Silence does not count.** Skip samples whose peak is below −80 dB, so a pause does not pull the line down. The peak, not the
  loudest column: noise is spread over so many columns that each of them looks like silence.
- **The line holds still while the mouse is down or the panel is open.** Keep learning, but apply it afterwards, eased over half a second. Nobody can aim at a moving handle.
- Before any sound has arrived: a flat line at mid-height. Every edit works on it.
- Keep the last line in the processor, not in the session, so reopening the editor shows it at once. Forget it when
  the sample rate changes.
- Vertical range: 64 dB. The top is chosen from the first 3 seconds of sound, so that the loudest part of the line sits where it
  does in the mock, with about 13 dB above it, or lower if a boost needs the room: **the after line and all handles**, with every band
  doing all it can, stay about 8 dB below the top. Then it stays.
- It moves again when one of the two is nearly at the top for 0.6 s, or both are 18 dB too low for 10 s. A second mean with a time
  constant of 1 s sees early that the sound has become louder, before the slow one has come up. Levels above the top are learned too, up to
  twice the height, so one move is enough even after a large step. The way back is slow, so it does not hunt.
- Never while the line is held. A band pulled over the top keeps its dot at the edge and its tag; the room is made after it was let go and
  its panel is closed. `PFFTTopDB` is not used.

## Phases

Each ends with a build that runs, its tests passing, and pictures next to the mock's for the owner.

### 0. Own identity, tests, pictures

The owner has not chosen a name, so everything says "Untitled EQ" by "Untitled". The names, codes, bundle ID and LV2 URI are
together at the top of `CMakeLists.txt` and **must be settled before any release and never changed after**. The icon
(`assets/logo.svg`, `packaging/icon.svg` and the files made from it) is a placeholder too. Settings and presets live in one folder made
from the company and product name (`source/state/user_folder.hpp`), so they move when the name does.

Left for later: `cmake_nightly_release.yml` still signs and still hands over to a ZL-Audio workflow; it only runs when
started by hand. The version still comes from upstream's Git tags. The credit panel must name where this fork's source is.

- `CMakeLists.txt`: `PROJECT_NAME`, `PLUGIN_CODE`, `PRODUCT_NAME`, `COMPANY_NAME`, `PLUGIN_MANUFACTURER_CODE`, `BUNDLE_ID`,
  `LV2URI`. All must differ from ZL's, or a host mixes the two up. They cannot change after a release.
- Folders named "ZL Audio": `source/state/property.hpp`, `preset_browser.cpp`, `match_control_panel.hpp`, `ui_setting_panel.cpp`. Otherwise we overwrite the settings of an installed ZL Equalizer.
- ZL's logos are **not** under the AGPL (see the README, *License*). Replace `assets/logo.svg`, `assets/zlaudio.svg`, `docs/*.svg`,
  `packaging/` icons, banner and dialog, and their use in `logo_panel.cpp`. Also the title in `accessible_layer.cpp`.
- Keep: licence files, headers, copyright of ZL Audio, and a credit "based on ZL Equalizer 2" in the README and the credit panel. The source must stay public.
- Workflows: remove `sync.yml` (mirrors to Gitee) and the signing parts of `cmake_release.yml`, with `packaging/signpath.xml`.
- `tests/`: a console program on `juce::UnitTest`, run by CTest, behind `ZL_BUILD_TESTS`. The repository has no tests today.
- `tools/snapshot`: a program that builds the processor and editor, sets the mock's four bands, feeds it a sound file or noise,
  and writes a PNG through `createComponentSnapshot`. This is how an agent sees its work.

**Done when** the plugin loads beside an installed ZL Equalizer 2, each keeping its own settings, and `snapshot` writes a picture of the old interface.

### 1. The picture

- `sound_scale`, `band_share`, `band_words`, `sound_look`, the response half of `sound_model`, and painting in `sound_view`.
- Sound: a fixed curve compiled into the snapshot tool and tests, not into the plugin; the plugin shows the flat line.
- Stripes: clip to the taken-away area and stroke one path of diagonals with the same horizontal gradient as the tint.
- Embed Figtree (OFL, add its licence to `licenses/`). **Open**: until the font files are here, `sound_font.*` uses the plugin's Inter
  Medium at the same sizes. It has one weight, so semi-bold is made by thickening it, and the minus sign is drawn, as the
  embedded subset has only ASCII.

**Tests**: x and y there and back; responses equal `ResponsePanel`'s for each filter type; shares add to 1 or are none; the band under
six points of the mock's start state; every sentence in the spec.
**Done when** snapshots of start, seven bands and Original match screenshots 02, 05 and 06, apart from the shape of the sound.

### 2. The live sound

- `sound_model` takes over reading the FIFO as `FFTPanel::run` does. Tilt 3.2 dB per octave.
- `usual_level`, the "now" shape, easing, and "playing" = sound within the last 300 ms.
- **The after line is computed**, before + gain, not measured, so it answers a drag at once even in a pause.

**Tests**: steady noise settles to its true level; silence changes nothing; held during a drag; after a sudden 20 dB
drop less than 6 dB is left at 20 s and 0.5 dB at 60 s, from a loud start; a 6 dB boost moves the after line by 6 dB on the same scale as the sound.
**Done when** real music looks right to the owner in a host, and the measured output agrees with the after line within 1.5 dB on steady noise.

Measured with the mock's four bands on white noise: 0.6 dB at most, when the computed change is blurred as the analyser blurs what
it measures. Without that it is 1.6 dB at the tip of the narrow −9 dB cut, where the computed line shows the true depth and
the measurement does not; elsewhere it is below 1 dB.

### 3. Hands on

- Hit testing, tag, drag, push and pull, double-click, wheel, arrow keys; `band_panel`; `edit_history`; top bar.
- The panel is a child of the view, not a window: hosts handle extra windows badly.
- Shortcuts only work when the host passes keys on. Everything must have a button or a gesture too.
- **In Linux hosts the shortcuts do not reach the plugin**, and Esc closes the plugin's window in REAPER there.
- `EDITOR_WANTS_KEYBOARD_FOCUS` is on for the new interface on macOS and Windows (not tried there), and off on Linux. There, JUCE gives
  the editor either all keys, also Space, or none, except while a number is typed. Passing on only the keys we do not use
  needs a change in JUCE's `juce_EmbeddedKeyboardRouting_linux.h`. The Standalone has all keys everywhere.
- While a button is down, JUCE neither sends a click for a second one nor names it in the drag event. Ask `InputState`.
- `InputState` asks JUCE for the buttons and keys right now. On Windows JUCE names the physical buttons there but the logical ones in
  events, so left and right are exchanged when the user has swapped them; not tried there. On macOS JUCE only repeats what the last event
  said, so a mouse-up that got lost is not noticed there before the next event.
- JUCE cannot say whether the system asks for reduced motion, so nothing calls `BandPanel::setReducedMotion` yet.
- Keep the host's right-click parameter menu (`PluginEditor` finds parameters by component ID), including on the panel's sliders.

**Tests**: panel placement at the four corners and edges, always inside, Delete within 40 px; typed numbers; one undo step per gesture;
undo restores exact values; automation makes no step; dragging sends one begin and one end to the host.
**Done when** every row of the gesture table in the spec works in a host. Turn `ZL_NEW_INTERFACE` on by default.

### 4. Listening, and only when too loud

- Holding on a band: `setSoloWholeIdx`. Holding on empty sound needs the engine addition: `Controller::setListenSpot(freq, q)` and
  `clearListenSpot()`, atomics plus a `Notifier` like the solo's, read in `prepareStatus`; `solo_filter_` runs as a band pass with Q 2.2
  on the stereo input, without needing a band. It fades in and out over about 20 ms.
- **Listening must always end**: mouse up, lost mouse capture, lost focus, hidden or closed editor, deleted band, undo, Original, a
  second mouse button, a modal menu. It is never saved. While something is held, a timer asks every 16 ms whether it still is.
- Hearing a band fades in and out over the same 20 ms, and down and up again from one band to another. For that the engine filters the
  delayed input after the EQ and no longer bypasses the linear phase stage meanwhile. `total_bypass` crosses over to the delayed input in
  10 ms. Without either of them the output is the same to the last bit, and the latency never changes.
- When the host renders offline (`isNonRealtime`), listening has no effect.
- The dynamic mapping above, "waiting" and "now −7.5 dB" from `getCurrentGain`, extra rows.

**Tests**: switching dynamic on and off returns the same `gain`; opening the panel on an old session changes no parameter; output is
bit-identical to upstream when nobody is listening; no step in any fade, in all six filter structures; listening ends in each case above.
**Done when** the owner has judged holding, sweeping and letting go by ear, with no clicks.

### 5. What the mock leaves out

Everything the old interface can do must stay reachable. Mock these first, in the same style, and get them approved:

| Feature | Suggestion |
|---|---|
| Notch, Band pass, Tilt, Flat tilt, All pass, Flat gain | More entries in Shape. All pass changes no level, so it needs its own drawing |
| Slope, 6 to 96 dB/oct | For cuts, in the place of the disabled Gain row |
| Left, Right, Mid, Side | A small choice in the panel, a letter on the handle |
| Side-chain filter, knee, RMS, lookahead | "More" in the dynamic rows |
| Several bands at once | Drag with Shift held to select; the panel then edits all |
| EQ match, presets, output, auto gain, phase, filter structure, analyser settings | One menu in the top bar; reuse the old panels inside it at first |
| Tooltips in seven languages | The new words need translating too |
| Screen readers | Give the new controls names and values, and move the `MatchControlPanel` reference |

### 6. Ready for people

- Speed: painting under 6 ms on average at 1280×800 with 8 bands, and no more processor use than the old interface. After phase 2
  painting takes 2.6 ms and the worker 0.15 ms a frame (`--measure`, software renderer, one Linux computer); at 2560×1600 painting takes
  6 ms. In REAPER on the same computer, playing with 8 bands and the window open: 12 % of a core, the old interface 17 %. Two things
  matter there: while only the sound moves there are 30 pictures a second, otherwise as many as the display has; and only the part from
  the highest line down is painted again.
- Sizes from the old minimum of 600×345 upwards, at 100 to 200 % scaling. At small sizes the panel may cover the picture; it must still fit.
- `pluginval` at strictness 10 as in `cmake_full_test.yml`; hosts on Linux, macOS and Windows; old ZL-format presets still load.
- Remove `ZL_NEW_INTERFACE` and unused old panels. Do this last: it makes merging from upstream harder.

## Building

Needs CMake 3.25+, Ninja, Clang 17+, and on Linux the development packages listed in the [README](../../README.md).

```bash
git submodule update --init --recursive
cmake -S . -B Builds -G Ninja -DCMAKE_BUILD_TYPE=Release -DZL_HWY_STATIC_TARGET=AVX2 -DZL_JUCE_FORMATS="VST3;Standalone" -DZL_JUCE_COPY_PLUGIN=FALSE -DCMAKE_C_COMPILER=clang -DCMAKE_CXX_COMPILER=clang++
cmake --build Builds
```

Our own options:

| Option | Default | Builds |
|---|---|---|
| `ZL_NEW_INTERFACE` | on | The new interface in place of the old one |
| `ZL_BUILD_TESTS` | off | `tests/UntitledEQ_Tests`, also run by `ctest --test-dir Builds` |
| `ZL_BUILD_TOOLS` | off | `tools/snapshot/UntitledEQ_Snapshot` |

Turning one on or off in the same folder is fine, but `ZL_NEW_INTERFACE` compiles nearly everything again.
Each program is linked with link-time optimisation, which needs memory. With little of it, link one at a time:
`-DCMAKE_JOB_POOLS=link=1 -DCMAKE_JOB_POOL_LINK=link`.

**Tests.** Add a `tests/test_*.cpp` with a `juce::UnitTest` and one static instance; CMake finds it. Both programs link the
plugin's own library, so a test can build a `PluginProcessor`. Neither touches the user's settings folder.
`tests/editor_rig.hpp` opens the real editor and uses it with mouse and keys in simulated time; it needs a display. What cannot be
checked without a display or without the keyboard focus is named and counted at the end; with `--require-display` it is a failure.
A virtual display gives windows the focus only with a window manager. `sound_gestures` tests need none.

```bash
Builds/tests/UntitledEQ_Tests                # all, or name categories; --list shows them
```

**Pictures.** The editor only runs while visible, so without a display use a virtual one. All options are at the top of
`tools/snapshot/main.cpp`; the scenarios are `none`, `start`, `seven`, `eight` and
`original`. `--pause 1` takes the picture after the sound has stopped, `--do` uses the mouse and the keys first, and `--measure`
prints the time for painting and for the worker instead.

```bash
xvfb-run -a Builds/tools/snapshot/UntitledEQ_Snapshot --scenario start --seconds 4 --size 1280x800 start.png
xvfb-run -a Builds/tools/snapshot/UntitledEQ_Snapshot --pause 1 --do "click @1; wait 0.5" panel.png
```

`ZL_HWY_STATIC_TARGET` is required; use `NEON` on ARM. `ZL_JUCE_COPY_PLUGIN=FALSE` keeps test builds out of the plugin folders.

Checked on 2026-12-28 with these options on Linux (Clang 21, CMake 4.2, with ccache as compiler launcher): the unmodified code builds VST3 and
Standalone in about six minutes with three jobs.

## Keeping up with upstream

`main` follows ZL-Audio's `main`; `new-interface` merges it at each upstream release, and after phase 0 at least once per phase:

```bash
git fetch upstream
```
```bash
git merge upstream/main
```

After a merge, check `zlp_definitions.hpp`, `FFTPanel::run`, `updateCurveMags` and `turnOnOffDynamic` for changes: the new code repeats
their logic. `source/gui` points to our ZLGUI fork, currently identical to upstream. JUCE, highway and zldsp_fft
stay on ZL-Audio's copies, since we change nothing there.

1.5.0 is not released yet and still changes how thresholds are saved. Do not release before it is final.

## Risks

| Risk | What we do |
|---|---|
| The usual level feels jumpy or slow on real music | Its own phase, rules above, judged by the owner on real songs |
| Very quiet or very loud tracks leave the picture | Automatic top in phase 2, with room for boosts |
| 24 bands in eight colours | Labels and handles still tell them apart; look at it again with real use |
| Gestures mean different things in different places (click, hold, drag) | Same time and distance limits as the mock, in one place, tuned in phase 3 |
| Upstream changes a lot | New files, few edits, regular merges |

## Open decisions

1. **The name**, and with it the company name, codes, bundle ID, LV2 URI, icon and web address. Placeholders are in use; blocks any release.
2. **Phase 5 needs a mock.** It can be made at any time before.
3. Whether to sign and package for macOS and Windows, or start with Linux and unsigned builds. Phase 6.
4. **More with the mouse**, to be decided together: a right click on a dot or a colour, which does nothing now; the wheel over the Gain
   slider or its number, which changes the width now; and a double-click on a slider to reset it, which only Threshold has.
