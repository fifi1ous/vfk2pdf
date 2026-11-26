# editor – layout.json → PDF

`layout2pdf.html` draws the `layout.json` written by `LayoutExporter` into the PDF of the
geometric plan. Open it straight from disk (double click, `file://` works – everything is local).

Every object of the layout (`popis_pole`, `seznam_souradnic`, …) is drawn once on a scratch
page, embedded as a **Form XObject** and placed on the sheet. Optionally the `layout.json`
is attached to the PDF, so the plan can be edited again later.

## Moving objects

In the *Layout* tab drag an object (or type x / y, or use the arrow keys; Shift = 1 mm).
Objects with `locked: true` (popisové pole) can't be moved. A red frame = the object overlaps
another one or leaves the sheet. *Save layout.json* writes the positions back – in Chrome/Edge
straight into the opened file, otherwise as a download that replaces the original. The C++
export keeps these positions when it writes the same layout.json again.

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
