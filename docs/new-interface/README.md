# The new interface

| File | What it is |
|---|---|
| [mock/index.html](mock/index.html) | The approved mock, working and with sound. One file, no build, no server: open it in a browser |
| [SPEC.md](SPEC.md) | Looks and behaviour in words and numbers |
| [PLAN.md](PLAN.md) | How to build it on the engine, in phases, with status |
| [screenshots/](screenshots) | The mock in its main states, 1280×800 |

The idea: the EQ is drawn **on the sound itself**. A dashed line is the sound before, a white line the
sound after, and every change between them is filled in the colour of the band that causes it.
Controls open where the mouse already is.

## Screenshots

| | |
|---|---|
| ![](screenshots/01-start-panel-open.jpg) 1. Panel open beside the pointer | ![](screenshots/02-no-panel.jpg) 2. Nothing open |
| ![](screenshots/03-hover-band.jpg) 3. Pointer over a band's colour | ![](screenshots/04-panel-when-too-loud.jpg) 4. "Only when too loud", panel flipped up and left |
| ![](screenshots/05-seven-bands.jpg) 5. Seven bands, some overlapping | ![](screenshots/06-original.jpg) 6. Original |
| ![](screenshots/07-dragging-boost.jpg) 7. Pulling up on empty sound makes a band | ![](screenshots/08-playing.jpg) 8. Playing, dynamic band waiting |
| ![](screenshots/09-playing-band-active.jpg) 9. Playing, dynamic band working | ![](screenshots/10-listening-to-a-spot.jpg) 10. Holding still to hear one spot |

## Inspecting the mock from a script

Open `mock/index.html` in any browser automation tool. `window.C` is the running mock:

```js
C.state.items                       // the bands: f (Hz), g (dB), w (octaves), shape, on, dyn, thr, att, rel, c (colour)
C.setState({ open: null })          // close the panel
C.setState({ orig: true })          // show the original
C.openAt([600, 300], 1)             // open band 1's panel as if clicked at 600, 300
C.near([924, 386])                  // which band is under a point, -1 for none
C.play(); C.stop()                  // needs a click first, or a browser that allows autoplay
```
