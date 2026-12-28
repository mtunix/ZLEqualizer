# Spec

Describes [mock/index.html](mock/index.html). Where the words and the mock disagree, the mock wins,
except for the points under [Differences](#where-the-plugin-differs-from-the-mock).
All sizes are at the design size, 1280×800, and scale with the window.

## What was decided, and why

These came from trying about 28 mocks. Do not undo them without asking.

- **Show the change to the sound, not a curve on a 0 dB line.** The user must see what gets louder and quieter.
- **One colour per band.** It says which band does what where bands overlap.
- **The coloured areas are clickable**, not only the dots.
- **Boosts are filled solid, cuts are striped.** Direction never depends on colour alone.
- **Controls open at the pointer**, with Delete nearest to it. No fixed panel at the bottom.
- **Listening is subtle.** It happens on holding still; it is not a mode with its own screen.
- **No row of zone words** (Rumble, Boom, Mud…) across the screen. The words appear only in labels and tags.
- **Small round handles**, not wide bars.
- **It must not look like a copy of FabFilter Pro-Q.**

## Layout

- Top bar 56 px, `#1b2229`: name on the left, Add band in the middle, Original, Undo, Redo on the right.
- Below it the sound, full width, down to y = 762. Frequency numbers under it: 50 100 200 500 1k 2k 5k 10k.
- Legend at the top left of the sound: Before, After, Taken away, Added. One line of help beside it until the first edit.
  While Original is on, that place says "Original is on. Changes are not heard."
- The first window is 1000×625, or smaller if the display is. After that it has the size the user gave it.
- Font Figtree 400/500/600, 14 px. Numbers in equal-width digits.

| Use | Colour |
|---|---|
| Background | `#12171c` |
| Bar and panel | `#1b2229`, panel outline `#36424d` |
| Button, hover, pressed | `#2a343d`, `#36424d`, `#f3f6f8` with `#12171c` text |
| Text, secondary, frequency numbers | `#f3f6f8`, `#d3dbe2` / `#b4c0ca`, `#93a1ad` |
| Sound, stopped | `#2f3a44` |
| Sound, playing | `#1f272e` up to the after line, `#3d4a56` for the level right now |
| Before line | `#a9b6c1`, 1.75 px, dashed 6/5 |
| After line | `#ffffff`, 3 px |
| Bands | `#f2c14e` `#ff8a5c` `#5fb6ff` `#c792ff` `#5fd6a2` `#ff86b8` `#4fd3dc` `#b5d95a` |

Buttons are 32 px high with 8 px corners.

## The picture

- Frequency is logarithmic, 28 Hz to 19 kHz.
- **One vertical scale for everything**: 11 px per dB, 64 dB in all. A 6 dB boost lifts the line by exactly
  the height that sound 6 dB louder would have.
- Levels are tilted by +3.2 dB per octave around 1 kHz, so music looks roughly level.
- **Before** is the usual level of the untreated sound: a mean over time that favours loud moments
  (fourth power of the 0..1 level), smoothed over ±7 of 520 columns.
- **After** = before + the EQ's gain at that frequency right now. Changes ease in with `1 − exp(−22·dt)`.
- **Playing**: the level of this moment moves under the after line, never above it.
- **There is room for the after line, too**: neither it nor a handle stays above the picture. See PLAN.md, *The usual level*.

### Colouring the change

For each column, take the net change. Only bands pushing in that direction count. A band's share is its
gain squared, divided by the sum of those squares. The column's colour is the band colours mixed by share.

- Taken away: tint at alpha 0.20, plus diagonal stripes 8 px apart, 1.7 px wide, alpha 0.68.
- Added: solid at alpha 0.60.
- The band under the pointer, being dragged, or with its panel open: alpha × (1 + 0.45 · its share).

### Handles and labels

- A dot of radius 8 on the after line at the band's frequency; 12 with a white ring when selected.
- A white arrow from before to after, when the change is at least 1.5 dB.
- A label above boosts and below cuts: "−9 dB" in the band's colour, then a word for the place ("Boxy").
  Cut filters say "Below 38 Hz / removed". Labels move apart rather than overlap.
- **A label never leaves the picture** or goes into the frequency numbers, and it keeps off the legend, the help, the open panel and
  other labels wherever there is a place for that. Where there is no room on its side of the dot, it goes to the other side or beside
  the dot. Only when the panel covers the dot itself may it cover the label, too.
- A dynamic band while playing says "waiting", or "now −7.5 dB". Its handle is at alpha 0.6 while waiting.
- Switched-off bands: handle at 0.5. While Original is on: handles at 0.35, no labels, no change drawn.

Words by frequency: Rumble below 48 Hz, Boom below 130, Mud below 380, Boxy below 800, Nasal below 1.9 k,
Harsh below 5 k, Sharp S below 9 k, Air above.

## Doing things

What the pointer is on: a dot within 22 px wins; where dots cover each other, the one on top.
Otherwise the coloured area (±4 px, and only where the
change is at least 8 px tall) belongs to the band with the largest share there. Otherwise empty sound.

| Action | On a dot or colour | On empty sound |
|---|---|---|
| Hover | Brightens the band; tag "Harsh: 4.0 dB louder at 2.6 kHz" | Tag "Mud, 240 Hz", crosshair |
| Click | Opens the panel at the pointer | Closes the panel |
| Drag (4 px) | Moves the band: sideways frequency, up and down gain | Up or down by 8 px makes a band there, 0.9 octaves wide, and drags it |
| Double-click | In a colour: a new 0 dB band there. On a dot: nothing | A new 0 dB band |
| Hold still | After 380 ms: hear only that band's range | After 280 ms: hear only that spot; moving sideways sweeps it |
| Wheel, panel open | Width | Width |

When all bands are in use, pulling and double-clicking say so in the tag: "All 24 bands are in use".
The tag goes below the pointer where it would cover the legend or the help.

Hearing a band or a spot fades in and out in 20 ms, and so does the way from one to the other. Original fades in 10 ms. What the host
renders offline never contains what is being listened to.

Add band makes a band at 1 kHz, or if a dot is there, at the nearest place where its dot does not cover another one.

Letting go after a drag opens the panel there. Letting go after listening returns to the full sound; after hearing
a band, its panel opens too, as after a click.

- The band moves relative to where it was taken, so it does not jump to the pointer. Low and high shelves move twice as far in
  gain, because at the dot the line rises only half of it.
- While hearing a band, 4 px drag it. While hearing a spot, one can wander up to 16 px up or down; further than that ends
  listening and makes a band, whose gain counts from where the mouse went down.
- The band that was used last stays chosen for the keys after its panel has closed.

Keys: Space play (mock only), O original, N new band, B band on/off, D only when too loud, 1–5 shape,
S hold to hear, Delete, Esc, Ctrl+Z / Ctrl+Y. Dots take focus: arrows change gain by 0.5 dB and frequency by 1/24 octave.

## The panel

316 px wide, 226 high, 326 with the dynamic rows. Opens 24 px beside the pointer. If it does not fit it flips
left or up, **and its rows flip too**, so Delete is always the control nearest the pointer (about 35 px).
It closes when the pointer is more than 150 px away, on Esc, and on a click elsewhere. A slider that is held, a number being typed
or the open Shape menu keeps it open. It fades in over 140 ms,
or at once when the system asks for reduced motion.

From the pointer outwards:

1. Delete, Hold to hear, On/Off
2. The change in words, in the band's colour: "Boxy: 9.0 dB quieter", with ", when too loud" for a dynamic band
3. Gain, Frequency, Width: slider and a number that can be typed. "2.5k", "−6", "0,7" and "1,000 Hz" all work; nonsense is ignored.
   A frequency can be typed from 10 Hz to 20 kHz; outside of the picture the dot stays at the edge
4. Shape (Bell, Low shelf, High shelf, Low cut, High cut), and Only when too loud
5. With Only when too loud: Threshold, Attack, Release. A double-click on the threshold makes it automatic again; its tooltip says so

When rows are added, everything else stays where it is, so Only when too loud stays under the pointer: the new rows go to the
far side, or to the near side if only there is room. Switching Only when too loud off and on again brings back its settings, for as
long as the plugin is loaded.

Each drag, typed value or click is one undo step.

## Where the plugin differs from the mock

- **No Play button.** The host plays. "Playing" means sound is arriving.
- **Space belongs to the host**, and so does every key that is not in the list above. While a number is typed, letters are
  letters. Linux hosts keep all keys, except while a number is typed; see PLAN.md.
- A panel opened by Add band waits until the pointer has been near it once. In the mock it closes at the first move, because the
  button is more than 150 px away.
- After a band is deleted none is chosen, so pressing Delete again does not delete another.
- Nothing can be heard alone while Original is on; Hold to hear is disabled then.
- **24 bands**, not 8. Colours repeat after eight.
- The mock knows its whole loop in advance. The plugin has to learn the usual level as sound arrives; see PLAN.md.
- The mock's filters are 12 dB per octave. The engine offers 6 to 96.
- The mock has no place yet for: the other filter types, slope, stereo mode, side-chain, EQ match, presets, output
  and analyser settings, language. PLAN.md, phase 5, lists them; **they need a mock before they are built**.
- `[YOUR EQ NAME]` stands for the product name, which is not chosen yet.
