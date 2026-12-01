# editor – layout.json → PDF

`layout2pdf.html` draws the `layout.json` written by `LayoutExporter` into the PDF of the
geometric plan. Open it straight from disk (double click, `file://` works – everything is local).

Every object of the layout (`popis_pole`, `seznam_souradnic`, …) is drawn once on a scratch
page, embedded as a **Form XObject** and placed on the sheet. Optionally the `layout.json`
is attached to the PDF, so the plan can be edited again later.

## Pages and moving objects

The plan can have several pages, each A4, A3, A2 or A1, portrait or landscape (`pages` in
layout.json, every object has `page` = index from 0). In the *Layout* tab:

- **+ Add page** below the last page (same format as the last one), **Delete page** in the page
  header (its objects move to the previous page), format / orientation in the page header.
- Drag an object – also onto another page – or choose its page and type x / y in the table
  (mm from the top left corner of the page); arrow keys move the selected object (Shift = 1 mm).
- Objects with `locked: true` (popisové pole) can't be moved; with `anchor` they stay in their
  corner of the page when its format changes (popisové pole: bottom right, 15 mm margin).
- A red frame = the object overlaps another one on the same page or leaves its page.

## Size of the drawing

Select the grafické znázornění: the side panel shows its **scale** – a smaller number (1 : 1000 instead of
1 : 2000) makes the drawing bigger; the window grows with it and the drawing stays centred where it was.
The square **handles** on its frame do one of two things (switch *Handles* in the panel, or hold Shift
for the other one during a drag):
- *Resize window* – the window gets bigger or is cropped, the scale stays (the drawing keeps its place
  on the sheet; whatever is outside the window is not drawn);
- *Scale drawing* – the frame keeps its proportions and the drawing grows or shrinks with it; the scale
  follows the size, snapped to the standard scales (`view.scales`) unless *Standard scales only* is off.
  The opposite side / corner of the dragged handle stays in place. *Fit window* sets the
window back to the whole drawing. Stored as `view.scale`, `view.offsetX/offsetY`, `width`, `height` and
`viewEdited: true`, which the C++ export keeps.

## Labels of the drawing

Select the grafické znázornění (click it), then drag a point number, a distance, a parcel number or
a separate map sign; a map sign above a parcel number moves with the number. Double-click a label to
put it back, *Reset all labels* in the side panel resets them all. Stored in the Drawing object as
`labelOffsets: { key: [dx, dy] }` (mm on the sheet, y down) with stable keys:
`pt:<číslo bodu>`, `len:<id čáry>:<úsek>`, `txt:<stav>:<text>`, `sym:<zdroj>:<druh>:<Y>:<X>`.

## Fields

All fields of the popisové pole are in the collapsible *Fields* panel (closed by default, the browser
remembers it); clicking a field on the sheet jumps to its
input. A typed value is stored with `"edited": true` and wins over the value from the VFK.

*Save layout.json* writes it back – in Chrome/Edge straight into the opened file, otherwise as a
download that replaces the original. The C++ export keeps the pages, the positions / pages of the
unlocked objects, the moved labels and the edited fields when it writes the same layout.json again. Older files with one
`sheet` instead of `pages` still load (as one page).

## Test run

```
# 1. VFK -> layout.json (+ checks)
test_layout data/698032_ZPMZ_03297_vfk.vfk build/test-run/layout_03297.json
#    or the app: load_vfk <input.vfk> <data.json> <layout.json>

# 2. layout.json -> PDF
#    browser: open editor/layout2pdf.html and drop the json on it
#    node:    node editor/layout2pdf-cli.js build/test-run/layout_03297.json build/test-run/gp_03297.pdf
```

CMake does both at once: `cmake --build . --target test_run` (the PDF step only when `node`
is on the PATH), `ctest` runs the checks of step 1.

CLI options: `--empty-fields` (show `{key}` where a field has no value), `--boxes`
(frame every object), `--no-embed` (don't attach layout.json).

## Files

| file | |
|---|---|
| `layout2pdf.html` | editor – load json, drag the unlocked objects, save layout.json, download PDF |
| `layout2pdf.js` | renderer, shared by the page and the CLI |
| `layout2pdf-cli.js` | the same from the command line (node) |
| `vendor/pdf-lib.min.js` | pdf-lib 1.17.1, MIT |
| `vendor/pdf.min.js`, `vendor/pdf.worker.min.js` | pdf.js 3.11.174, Apache-2.0 – draws the objects in the editor |
| `vendor/fontkit.umd.min.js` | @pdf-lib/fontkit 1.1.1, MIT (needed for TTF fonts / diacritics) |
| `fonts/liberation-serif.js` | Liberation Serif 2 Regular + Bold as base64, SIL OFL 1.1 (`fonts/OFL.txt`); same metrics as Times New Roman. The real Times New Roman can be picked in the page (`C:\Windows\Fonts\times.ttf`, `timesbd.ttf`). |
