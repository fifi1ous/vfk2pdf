// layout2pdf.js – draws layout.json (written by LayoutExporter) into a PDF.
//
// Used by editor/layout2pdf.html (browser) and editor/layout2pdf-cli.js (node).
// The plan has one or more pages (layout.pages: A1–A4, portrait / landscape),
// every object says on which one it is (obj.page, index from 0).
// Every layout object is drawn once on its own scratch page, embedded as a
// Form XObject and placed on its sheet – the same object can later be moved
// (editor) or reused without redrawing it.
//
// Units: layout.json is in mm (origin top left, y down); PDF is in pt (y up).
//
//   const { bytes, report } = await Layout2Pdf.render(layout, {
//       PDFLib, fontkit,
//       fonts: { regular: Uint8Array, bold: Uint8Array },
//       showEmptyFields: false,   // draw "{key}" in grey where a field has no value
//       drawBoxes: false,         // red frame around every object (debug)
//       embedLayout: true,        // attach layout.json to the PDF (re-editable)
//   });

(function (root, factory) {
  if (typeof module === "object" && module.exports) module.exports = factory();
  else root.Layout2Pdf = factory();
})(typeof self !== "undefined" ? self : this, function () {
  "use strict";

  const MM = 72 / 25.4;      // 1 mm in pt
  const LINE_HEIGHT = 1.15;  // × font size
  const BLEED = 1.0;         // mm around each XObject, so lines on its edge are not clipped

  // ------------------------------------------------------------------ text

  // words of a text broken into lines that fit into maxWidth (pt)
  function wrap(text, font, size, maxWidth, noWrap) {
    const lines = [];
    for (const paragraph of String(text).split("\n")) {
      const words = paragraph.split(/\s+/).filter((w) => w.length > 0);
      if (noWrap || words.length === 0) {
        lines.push({ words: words.length ? [words.join(" ")] : [], last: true });
        continue;
      }
      let cur = [];
      for (const w of words) {
        const candidate = cur.concat(w).join(" ");
        if (cur.length > 0 && font.widthOfTextAtSize(candidate, size) > maxWidth) {
          lines.push({ words: cur, last: false });
          cur = [w];
        } else {
          cur.push(w);
        }
      }
      lines.push({ words: cur, last: true });
    }
    return lines;
  }

  function textHeightMm(text, font, size, widthMm, pad) {
    const n = wrap(text, font, size, (widthMm - 2 * pad) * MM).length;
    return (n * size * LINE_HEIGHT) / MM + 2 * pad;
  }

  // text into a box {x, y, w, h} (mm, local coordinates of the object, y down)
  // H = height of the object page in mm (incl. bleed), ox/oy = bleed offset
  function drawTextBox(ctx, box, text, style) {
    const { page, H } = ctx;
    const font = style.bold ? ctx.fonts.bold : ctx.fonts.regular;
    const size = style.size || 10;
    const pad = style.pad != null ? style.pad : 0;
    const color = style.color || ctx.black;

    const maxW = (box.w - 2 * pad) * MM;
    // a box that holds only one line does not wrap – the text overflows to the
    // right like in the Excel template ("Kat. území:" in a narrow cell)
    const oneLine = (box.h - 2 * pad) * MM < 1.5 * size * LINE_HEIGHT;
    const lines = wrap(text, font, size, maxW, style.noWrap || (oneLine && !String(text).includes("\n")));
    if (lines.length === 0) return;

    const lh = size * LINE_HEIGHT;
    const asc = font.heightAtSize(size, { descender: false });
    const desc = font.heightAtSize(size) - asc;

    const left = (BLEED + box.x + pad) * MM;
    const top = (H - BLEED - box.y - pad) * MM;
    const bottom = (H - BLEED - box.y - box.h + pad) * MM;

    let baseline;
    switch (style.vAlign) {
      case "bottom":
        baseline = bottom + desc + (lines.length - 1) * lh;
        break;
      case "center": {
        const total = asc + desc + (lines.length - 1) * lh;
        baseline = (top + bottom) / 2 + total / 2 - asc;
        break;
      }
      default:
        baseline = top - asc;
    }

    for (const line of lines) {
      const str = line.words.join(" ");
      const width = font.widthOfTextAtSize(str, size);

      if (style.hAlign === "justify" && !line.last && line.words.length > 1) {
        const wordsWidth = line.words.reduce((s, w) => s + font.widthOfTextAtSize(w, size), 0);
        const gap = (maxW - wordsWidth) / (line.words.length - 1);
        let x = left;
        for (const w of line.words) {
          page.drawText(w, { x, y: baseline, size, font, color });
          x += font.widthOfTextAtSize(w, size) + gap;
        }
      } else {
        let x = left;
        if (style.hAlign === "right") x = left + maxW - width;
        else if (style.hAlign === "center") x = left + (maxW - width) / 2;
        if (str.length > 0) page.drawText(str, { x, y: baseline, size, font, color });
      }
      baseline -= lh;
    }
  }

  function drawLine(ctx, l) {
    ctx.page.drawLine({
      start: { x: (BLEED + l.x1) * MM, y: (ctx.H - BLEED - l.y1) * MM },
      end: { x: (BLEED + l.x2) * MM, y: (ctx.H - BLEED - l.y2) * MM },
      thickness: (l.width || 0.25) * MM,
      lineCap: ctx.PDFLib.LineCapStyle.Projecting,   // closed corners
      color: ctx.black,
    });
  }


  // ------------------------------------------------------------------ mapové značky (bod 10)
  // styles.mapSigns z layout.json: widths, lineTypes, boundaries, signs

  // kód čáry "0.186" → { width mm, dash [mm] }
  function lineStyleOf(mapSigns, code, fallbackWidth) {
    const c = String(code || "0.012");
    const druh = c.slice(0, 4), spec = c.slice(4, 5);
    const lib = mapSigns || {};
    const width = (lib.widths && lib.widths[spec]) || fallbackWidth || 0.18;
    const t = lib.lineTypes && lib.lineTypes[druh];
    return { width, dash: t && t.dash ? t.dash : [], ticks: t && t.ticks ? t.ticks : [] };
  }

  // orientovaná plocha lomené čáry v pt (osa y nahoru): > 0 = proti směru hodinových ručiček
  function signedArea(pts) {
    let a = 0;
    for (let i = 0; i < pts.length; i++) {
      const p = pts[i], q = pts[(i + 1) % pts.length];
      a += p.x * q.y - q.x * p.y;
    }
    return a / 2;
  }

  // lomená čára v pt (osa y nahoru) daným stylem; čárkování průběžně přes lomy.
  // style.ticks = kolmé čárky ve skupině čárkování ({at, length} v mm), side: +1 vlevo
  // od směru čáry, −1 vpravo (u uzavřené čáry 2.28 dovnitř obvodu)
  function strokePolyline(page, PDFLib, pts, color, style, side) {
    if (pts.length < 2) return;
    const H = page.getHeight();
    const d = pts.map((p, i) => (i ? "L" : "M") + p.x.toFixed(3) + " " + (H - p.y).toFixed(3)).join(" ");
    page.drawSvgPath(d, {
      x: 0, y: H,
      borderColor: color,
      borderWidth: style.width * MM,
      borderDashArray: style.dash && style.dash.length ? style.dash.map((v) => v * MM) : undefined,
      borderLineCap: style.dash && style.dash.length ? PDFLib.LineCapStyle.Butt : PDFLib.LineCapStyle.Round,
    });
    const period = (style.dash || []).reduce((a, b) => a + b, 0) * MM;
    if (!style.ticks || !style.ticks.length || period <= 0) return;
    const sgn = side < 0 ? -1 : 1;
    const segs = [];
    let total = 0;
    for (let i = 1; i < pts.length; i++) {
      const a = pts[i - 1], b = pts[i], l = Math.hypot(b.x - a.x, b.y - a.y);
      if (l > 0) { segs.push({ a, b, l, s0: total }); total += l; }
    }
    for (const t of style.ticks) {
      const tl = (t.length || 0) * MM;
      if (tl <= 0) continue;
      let si = 0;
      for (let s = (t.at || 0) * MM; s <= total; s += period) {
        while (si < segs.length - 1 && s > segs[si].s0 + segs[si].l) si++;
        const g = segs[si], f = (s - g.s0) / g.l;
        const ux = (g.b.x - g.a.x) / g.l, uy = (g.b.y - g.a.y) / g.l;
        const at = { x: g.a.x + (g.b.x - g.a.x) * f, y: g.a.y + (g.b.y - g.a.y) * f };
        page.drawLine({
          start: at, end: { x: at.x - uy * tl * sgn, y: at.y + ux * tl * sgn },
          thickness: style.width * MM, color, lineCap: PDFLib.LineCapStyle.Butt,
        });
      }
    }
  }

  // šrafa uvnitř uzavřené lomené čáry (pt, osa y nahoru): rovnoběžky po `spacing` pt pod úhlem
  // `angle` (stupně), oříznuté na obvod
  function hatchPolygon(page, PDFLib, pts, color, spacing, angle, width) {
    if (pts.length < 3 || !(spacing > 0)) return;
    const a = (angle * Math.PI) / 180, u = { x: Math.cos(a), y: Math.sin(a) }, n = { x: -u.y, y: u.x };
    const proj = (p, v) => p.x * v.x + p.y * v.y;
    const us = pts.map((p) => proj(p, u)), ns = pts.map((p) => proj(p, n));
    const u0 = Math.min(...us), u1 = Math.max(...us), n0 = Math.min(...ns), n1 = Math.max(...ns);
    const ops = PDFLib;
    page.pushOperators(ops.pushGraphicsState(), ops.moveTo(pts[0].x, pts[0].y),
      ...pts.slice(1).map((p) => ops.lineTo(p.x, p.y)), ops.closePath(), ops.clip(), ops.endPath());
    for (let t = Math.ceil(n0 / spacing) * spacing; t <= n1; t += spacing) {
      const base = { x: n.x * t, y: n.y * t };
      page.drawLine({
        start: { x: base.x + u.x * u0, y: base.y + u.y * u0 },
        end: { x: base.x + u.x * u1, y: base.y + u.y * u1 },
        thickness: width, color, lineCap: PDFLib.LineCapStyle.Butt,
      });
    }
    page.pushOperators(ops.popGraphicsState());
  }

  // bodová značka: prvky v mm (osa y nahoru), vztažný bod `at` v pt, natočení v rad
  function drawSign(page, PDFLib, sign, at, angle, color, scale) {
    if (!sign || !sign.prims) return;
    const k = (scale || 1) * MM, ca = Math.cos(angle || 0), sa = Math.sin(angle || 0);
    const T = (x, y) => ({ x: at.x + k * (x * ca - y * sa), y: at.y + k * (x * sa + y * ca) });
    const H = page.getHeight();
    const svg = (pts, close) =>
      pts.map((p, i) => (i ? "L" : "M") + p.x.toFixed(3) + " " + (H - p.y).toFixed(3)).join(" ") + (close ? " Z" : "");
    const arcPts = (cx, cy, r, a0, a1) => {
      const n = Math.max(6, Math.ceil(Math.abs(a1 - a0) / 10));
      const out = [];
      for (let i = 0; i <= n; i++) {
        const a = ((a0 + ((a1 - a0) * i) / n) * Math.PI) / 180;
        out.push(T(cx + r * Math.cos(a), cy + r * Math.sin(a)));
      }
      return out;
    };
    for (const p of sign.prims) {
      const v = p.pts || [], w = (p.width || 0.1) * k;
      let pts, close = false, fill = !!p.fill;
      switch (p.kind) {
        case "polyline": pts = []; for (let i = 0; i + 1 < v.length; i += 2) pts.push(T(v[i], v[i + 1])); break;
        case "polygon":  pts = []; for (let i = 0; i + 1 < v.length; i += 2) pts.push(T(v[i], v[i + 1])); close = true; break;
        case "circle":   pts = arcPts(v[0], v[1], v[2], 0, 360); close = true; break;
        case "arc":      pts = arcPts(v[0], v[1], v[2], v[3], v[4]); break;
        case "dot":      pts = arcPts(v[0], v[1], v[2], 0, 360); close = true; fill = true; break;
        default: continue;
      }
      if (pts.length < 2) continue;
      page.drawSvgPath(svg(pts, close), {
        x: 0, y: H,
        color: fill ? color : undefined,
        borderColor: color, borderWidth: w,
        borderLineCap: PDFLib.LineCapStyle.Round,
      });
    }
  }

  // ------------------------------------------------------------------ objects

  const blocks = {
    // popisové pole and other fixed blocks: lines + fixed texts + fields
    FixedBlock: {
      height(obj) {
        return obj.height;
      },
      draw(ctx, obj) {
        const pad = obj.padding || 0;
        for (const l of obj.lines || []) drawLine(ctx, l);
        for (const t of obj.texts || []) drawTextBox(ctx, t, t.text, { ...t, pad });
        for (const f of obj.fields || []) {
          if (f.value) drawTextBox(ctx, f, f.value, { ...f, pad });
          else if (ctx.showEmptyFields)
            drawTextBox(ctx, f, "{" + f.key + "}", { ...f, pad, bold: false, color: ctx.grey });
        }
      },
    },

    // seznam souřadnic, výkaz…: header texts + columns × generated rows (+ note)
    TableBlock: {
      noteHeight(ctx, obj) {
        if (!obj.note) return 0;
        const font = obj.note.bold ? ctx.fonts.bold : ctx.fonts.regular;
        return textHeightMm(obj.note.text, font, obj.note.size || 10, obj.note.w || obj.width, obj.padding || 0);
      },
      height(obj, ctx) {
        const rows = (obj.rows || []).length;
        let h = obj.rowsTop + rows * obj.rowHeight;
        if (obj.note) h += (obj.note.gap || 0) + this.noteHeight(ctx, obj);
        return h;
      },
      draw(ctx, obj) {
        const pad = obj.padding || 0;
        for (const t of obj.header || []) drawTextBox(ctx, t, t.text, { ...t, pad });

        (obj.rows || []).forEach((row, i) => {
          const y = obj.rowsTop + i * obj.rowHeight;
          for (const c of obj.columns || []) {
            const v = row[c.key];
            if (!v) continue;
            drawTextBox(ctx, { x: c.x, y, w: c.w, h: obj.rowHeight }, v,
              { ...c, vAlign: "center", pad: 0, noWrap: true });
          }
        });

        if (obj.note) {
          const n = obj.note;
          const y = obj.rowsTop + (obj.rows || []).length * obj.rowHeight + (n.gap || 0);
          const h = this.noteHeight(ctx, obj);
          drawTextBox(ctx, { x: n.x || 0, y, w: n.w || obj.width, h }, n.text, { ...n, pad });
        }
      },
    },

    // výkaz výměr (LayoutExporter::vymeryBlock, vzhled DesignConfig/vymery.h):
    // pevná hlavička (headerLines + header) + záznamy pod sebou od rowsTop po rowHeight.
    // Svislice columnLines vedou od spodku hlavičky po poslední záznam, vodorovné čáry
    // mezi záznamy podle příznaků řádku: soucet → sumLines, newGroup → groupLines,
    // newParcel → rowLines. Buňka s keyBottom má dvě poloviny (druh pozemku / způsob
    // využití), fraction = zlomková čára mezi nimi. Pod tabulkou poznámky.
    VymeryBlock: {
      tableBottom(obj) {
        return obj.rowsTop + (obj.rows || []).length * obj.rowHeight;
      },
      noteStyle(obj) {
        const n = obj.note || {};
        return { size: n.size || 10, bold: !!n.bold, hAlign: n.hAlign || "left", vAlign: "top", w: n.w || obj.width, x: n.x || 0 };
      },
      // texty pod tabulkou: nadpis + poznámky, každý jako samostatný odstavec
      noteItems(obj) {
        const notes = obj.notes || [];
        if (!notes.length) return [];
        return (obj.notesTitle ? [obj.notesTitle] : []).concat(notes);
      },
      notesHeight(ctx, obj) {
        const items = this.noteItems(obj);
        if (!items.length) return 0;
        const st = this.noteStyle(obj);
        const font = st.bold ? ctx.fonts.bold : ctx.fonts.regular;
        return (obj.notesGap || 0)
          + items.reduce((s, t) => s + textHeightMm(t, font, st.size, st.w, 0), 0);
      },
      height(obj, ctx) {
        return this.tableBottom(obj) + this.notesHeight(ctx, obj);
      },
      draw(ctx, obj) {
        const lw = obj.lines || {};
        const widthOf = (style) => (style === "medium" ? lw.medium || 0.5 : lw.thin || 0.25);
        const dash = [(lw.dashLength || 0.8) * MM, (lw.dashGap || 0.6) * MM];
        const line = (x1, y1, x2, y2, width, dashed) => {
          ctx.page.drawLine({
            start: { x: (BLEED + x1) * MM, y: (ctx.H - BLEED - y1) * MM },
            end: { x: (BLEED + x2) * MM, y: (ctx.H - BLEED - y2) * MM },
            thickness: width * MM,
            lineCap: dashed ? ctx.PDFLib.LineCapStyle.Butt : ctx.PDFLib.LineCapStyle.Projecting,
            dashArray: dashed ? dash : undefined,
            color: ctx.black,
          });
        };

        const pad = obj.padding || 0;
        const rows = obj.rows || [];
        const top = obj.rowsTop, rh = obj.rowHeight;
        const bottom = this.tableBottom(obj);

        // --- hlavička
        for (const l of obj.headerLines || [])
          line(l.x1, l.y1, l.x2, l.y2, l.width || widthOf(l.style), !!l.dashed);
        for (const t of obj.header || []) drawTextBox(ctx, t, t.text, { ...t, pad });

        if (!rows.length) return;

        // --- svislice datové části
        for (const c of obj.columnLines || [])
          line(c.x, top, c.x, bottom, c.width || widthOf(c.style), !!c.dashed);

        // --- čáry mezi záznamy (nad záznamem; nad prvním je spodek hlavičky)
        const rowW = widthOf(obj.rowLineStyle);
        rows.forEach((r, i) => {
          if (i === 0) return;
          const spans = r.soucet ? obj.sumLines : r.newGroup ? obj.groupLines : r.newParcel ? obj.rowLines : null;
          const y = top + i * rh;
          for (const [x1, x2] of spans || []) line(x1, y, x2, y, rowW, false);
        });
        if (obj.bottomLine) line(0, bottom, obj.width, bottom, widthOf("medium"), false);

        // --- hodnoty
        const size = obj.fontSize || 8;
        const sizeTop = obj.fontSizeTop || size;
        const sizeBottom = obj.fontSizeBottom || size;
        const inset = obj.fractionInset || 0;
        const shift = obj.textShift || 0;        // posun hodnot dolů (nízké řádky výkazu BPEJ)
        const cellText = (box, text, sz, hAlign) =>
          drawTextBox(ctx, { x: box.x + pad, y: box.y + shift, w: box.w - 2 * pad, h: box.h }, text,
            { size: sz, hAlign, vAlign: "center", pad: 0, noWrap: true });

        rows.forEach((r, i) => {
          const y = top + i * rh;
          const v = r.values || {};
          for (const c of obj.cells || []) {
            const upper = v[c.key] || "";
            const lower = c.keyBottom ? v[c.keyBottom] || "" : "";
            const hAlign = c.hAlign || "center";
            if (!c.keyBottom) {
              if (upper) cellText({ x: c.x, y, w: c.w, h: rh }, upper, size, hAlign);
              continue;
            }
            if (upper && lower) {
              cellText({ x: c.x, y, w: c.w, h: rh / 2 }, upper, sizeTop, hAlign);
              cellText({ x: c.x, y: y + rh / 2, w: c.w, h: rh / 2 }, lower, sizeBottom, hAlign);
              if (c.fraction)
                line(c.x + inset, y + rh / 2, c.x + c.w - inset, y + rh / 2, widthOf("thin"), false);
            } else if (upper) {
              cellText({ x: c.x, y, w: c.w, h: rh }, upper, sizeTop, hAlign);         // "zahrada"
            } else if (lower) {
              cellText({ x: c.x, y: y + rh / 2, w: c.w, h: rh / 2 }, lower, sizeBottom, hAlign);
            }
          }
        });

        // --- poznámky pod tabulkou
        const items = this.noteItems(obj);
        if (items.length) {
          const st = this.noteStyle(obj);
          const font = st.bold ? ctx.fonts.bold : ctx.fonts.regular;
          let ny = bottom + (obj.notesGap || 0);
          for (const t of items) {
            const h = textHeightMm(t, font, st.size, st.w, 0);
            drawTextBox(ctx, { x: st.x, y: ny, w: st.w, h }, t, { ...st, pad: 0 });
            ny += h;
          }
        }
      },
    },

    // grafické znázornění: geometrie v S-JTSK, převod podle obj.view
    //   x_mm = offset + (y0 − Y)·1000/scale,  y_mm = offset + (X − x0)·1000/scale
    // stav prvku: existing → černě, new → červeně, cancelled → černě + 2 červené
    // čárky kolmo k čáře (bod 17.9), rušené parcelní číslo přeškrtnuté červeně
    Drawing: {
      height(obj) {
        return obj.height;
      },
      draw(ctx, obj) {
        const { rgb, degrees, LineCapStyle } = ctx.PDFLib;
        const page = ctx.page;
        const st = obj.style || {};
        const v = obj.view;
        const k = 1000 / v.scale;
        const font = ctx.fonts.regular;
        const toRgb = (c, d) => (c ? rgb(c[0], c[1], c[2]) : d);
        const BLACK = toRgb(st.black, ctx.black);
        const RED = toRgb(st.red, rgb(1, 0, 0));
        const colorOf = (state) => (state === "new" ? RED : BLACK);
        const lw = (st.lineWidth || 0.18) * MM;

        // S-JTSK (Y, X) → pt na stránce objektu
        // offsetX / offsetY = posun kresby v okně (okno jde v editoru zvětšit / oříznout)
        const ox = v.offsetX != null ? v.offsetX : v.offset, oy = v.offsetY != null ? v.offsetY : v.offset;
        const P = (Y, X) => ({
          x: (BLEED + ox + (v.y0 - Y) * k) * MM,
          y: (ctx.H - BLEED - (oy + (X - v.x0) * k)) * MM,
        });

        // kresba jen uvnitř okna objektu (obj.width × obj.height)
        const ops = ctx.PDFLib;
        page.pushOperators(ops.pushGraphicsState(),
          ops.rectangle(BLEED * MM, BLEED * MM, obj.width * MM, obj.height * MM), ops.clip(), ops.endPath());
        const sub = (a, b) => ({ x: a.x - b.x, y: a.y - b.y });
        const add = (a, b) => ({ x: a.x + b.x, y: a.y + b.y });
        const mul = (a, f) => ({ x: a.x * f, y: a.y * f });
        const len = (a) => Math.hypot(a.x, a.y);
        const unit = (a) => { const l = len(a); return l > 0 ? mul(a, 1 / l) : { x: 0, y: 0 }; };
        const line = (a, b, color, width) =>
          page.drawLine({ start: a, end: b, thickness: width, color, lineCap: LineCapStyle.Round });

        // ---- geometrie čáry → lomená čára v pt (oblouky a kružnice navzorkované)
        function circleFrom3(a, b, c) {
          const d = 2 * (a.x * (b.y - c.y) + b.x * (c.y - a.y) + c.x * (a.y - b.y));
          if (Math.abs(d) < 1e-9) return null;
          const a2 = a.x * a.x + a.y * a.y, b2 = b.x * b.x + b.y * b.y, c2 = c.x * c.x + c.y * c.y;
          const ctr = {
            x: (a2 * (b.y - c.y) + b2 * (c.y - a.y) + c2 * (a.y - b.y)) / d,
            y: (a2 * (c.x - b.x) + b2 * (a.x - c.x) + c2 * (b.x - a.x)) / d,
          };
          return { c: ctr, r: len(sub(a, ctr)) };
        }
        function sampleCircle(c, r, a0, sweep) {
          const n = Math.max(8, Math.ceil(Math.abs(sweep) * r / (0.5 * MM)));
          const out = [];
          for (let i = 0; i <= n; i++) {
            const t = a0 + (sweep * i) / n;
            out.push({ x: c.x + r * Math.cos(t), y: c.y + r * Math.sin(t) });
          }
          return out;
        }
        function pathOf(l) {
          const pts = (l.pts || []).map((p) => P(p[0], p[1]));
          const geom = String(l.geom || "4").trim();
          if (geom.startsWith("15") && pts.length === 1) {          // "15 r" – střed a poloměr
            const r = parseFloat(geom.slice(2)) * k * MM;
            return r > 0 ? sampleCircle(pts[0], r, 0, 2 * Math.PI) : pts;
          }
          if ((geom === "15" || geom === "16") && pts.length === 3) {
            const cc = circleFrom3(pts[0], pts[1], pts[2]);
            if (!cc) return pts;
            if (geom === "15") return sampleCircle(cc.c, cc.r, 0, 2 * Math.PI);
            const ang = (p) => Math.atan2(p.y - cc.c.y, p.x - cc.c.x);
            const norm = (a) => ((a % (2 * Math.PI)) + 2 * Math.PI) % (2 * Math.PI);
            const a0 = ang(pts[0]);
            const s1 = norm(ang(pts[1]) - a0), s2 = norm(ang(pts[2]) - a0);
            const sweep = s1 < s2 ? s2 : s2 - 2 * Math.PI;           // přes prostřední bod
            return sampleCircle(cc.c, cc.r, a0, sweep);
          }
          return pts;                                                // 3, 4, 11 (křivka zatím lomeně)
        }

        const lines = (obj.lines || []).map((l) => ({ ...l, path: pathOf(l) }));
        const segKey = (a, b) => {
          const r = (p) => Math.round(p.x * 10) + ":" + Math.round(p.y * 10);
          return [r(a), r(b)].sort().join("|");
        };
        const newSegs = new Set();
        for (const l of lines)
          if (l.state === "new")
            for (let i = 1; i < l.path.length; i++) newSegs.add(segKey(l.path[i - 1], l.path[i]));

        // ---- věcné břemeno (ZVB): uzavřený obvod červeně vyšrafovaný, pod ostatní kresbou
        const zvb = st.zvb || {};
        const isZvb = (l) => l.src === "ZVB" && l.state !== "cancelled";
        const lineColor = (l) => (l.state === "new" || (isZvb(l) && zvb.red !== false) ? RED : BLACK);
        if (zvb.hatch !== false)
          for (const l of lines) {
            if (!isZvb(l) || !l.closed || l.path.length < 4) continue;
            hatchPolygon(page, ctx.PDFLib, l.path.slice(0, -1), lineColor(l),
              (zvb.hatchSpacing || 1) * MM, zvb.hatchAngle != null ? zvb.hatchAngle : 45,
              (zvb.hatchWidth || 0.13) * MM);
          }

        // ---- čáry: rušené a dosavadní černě, nové (a věcná břemena) červeně navrch
        const order = { cancelled: 0, existing: 1, new: 2 };
        const rank = (l) => (order[l.state] || 0) + (isZvb(l) ? 3 : 0);
        const mapSigns = ctx.styles && ctx.styles.mapSigns;
        for (const l of [...lines].sort((a, b) => rank(a) - rank(b))) {
          const c = lineColor(l);
          // kód čáry: u prvku (např. hranice k. ú., VB 2.28), jinak tenká plná 0.012 (bod 17.8)
          const b = l.sign && mapSigns && mapSigns.boundaries && mapSigns.boundaries[l.sign];
          const code = l.lineCode || (b && b.lineCode) || st.lineCode || "0.012";
          // kolmé čárky (čára 0.05) dovnitř uzavřeného obvodu, u otevřené čáry vlevo
          const side = l.closed && signedArea(l.path) < 0 ? -1 : 1;
          strokePolyline(page, ctx.PDFLib, l.path, c, lineStyleOf(mapSigns, code, st.lineWidth), side);
        }

        // ---- škrtnutí rušených čar: dvě krátké červené čárky kolmo uprostřed úseku
        const tick = (st.cancelTickLength || 2) * MM, gap = (st.cancelTickGap || 0.8) * MM;
        for (const l of lines) {
          if (l.state !== "cancelled" || l.path.length < 2) continue;
          const straight = l.path.length === (l.pts || []).length;
          const segs = [];
          if (straight) {
            for (let i = 1; i < l.path.length; i++) segs.push([l.path[i - 1], l.path[i]]);
          } else {                                                    // oblouk: jednou uprostřed
            const m = Math.floor(l.path.length / 2);
            segs.push([l.path[m - 1], l.path[m]]);
          }
          for (const [a, b] of segs) {
            if (straight && newSegs.has(segKey(a, b))) continue;     // úsek zůstává v novém stavu
            const u = unit(sub(b, a)), n = { x: -u.y, y: u.x };
            const m = mul(add(a, b), 0.5);
            for (const s of [-0.5, 0.5]) {
              const c = add(m, mul(u, s * gap));
              line(add(c, mul(n, -tick / 2)), add(c, mul(n, tick / 2)), RED, lw);
            }
          }
        }

        // ---- popisky, které jde v editoru posunout (čísla bodů, délky, parcelní čísla, značky)
        // obj.labelOffsets = { klíč: [dx, dy] } v mm na listu (x doprava, y dolů), klíč je stálý:
        //   pt:<číslo bodu>, len:<id čáry>:<úsek>, txt:<stav>:<text>, sym:<zdroj>:<druh>:<Y>:<X>
        // (stejný klíč podruhé dostane "#2", "#3", …)
        const offsets = obj.labelOffsets || {};
        const seen = {};
        const uniqueKey = (k) => { seen[k] = (seen[k] || 0) + 1; return seen[k] > 1 ? k + "#" + seen[k] : k; };
        const shift = (key) => {
          const o = offsets[key];
          return o ? { x: o[0] * MM, y: -o[1] * MM } : { x: 0, y: 0 };
        };
        // obálka popisku pro editor, v mm objektu (počátek vlevo nahoře, osa y dolů)
        const report = (key, kind, text, corners) => {
          if (!ctx.labels) return;
          const xs = corners.map((c) => c.x), ys = corners.map((c) => c.y);
          const pad = 0.3;
          ctx.labels.push({
            key, kind, text, moved: !!offsets[key],
            x: Math.min(...xs) / MM - BLEED - pad, y: ctx.H - Math.max(...ys) / MM - BLEED - pad,
            w: (Math.max(...xs) - Math.min(...xs)) / MM + 2 * pad,
            h: (Math.max(...ys) - Math.min(...ys)) / MM + 2 * pad,
          });
        };

        // ---- text otočený o úhel (rad, proti směru hod. ručiček), zarovnaný na střed
        const capH = (size) => size * 0.66;
        function centeredText(text, at, angle, size, color) {
          const w = font.widthOfTextAtSize(text, size);
          const u = { x: Math.cos(angle), y: Math.sin(angle) }, n = { x: -u.y, y: u.x };
          const start = sub(sub(at, mul(u, w / 2)), mul(n, capH(size) / 2));
          page.drawText(text, { x: start.x, y: start.y, size, font, color, rotate: degrees((angle * 180) / Math.PI) });
          const h = capH(size);
          return { u, w, corners: [start, add(start, mul(u, w)), add(start, mul(n, h)), add(add(start, mul(u, w)), mul(n, h))] };
        }

        // ---- délky úseků nových hranic (bod 17.11), čitelně zdola nebo zprava
        const lSize = st.lengthSize || 7, lOff = (st.lengthOffset || 0.5) * MM;
        for (const l of lines) {
          if (l.state !== "new" || !l.lengths) continue;
          l.lengths.forEach((txt, i) => {
            const a = l.path[i], b = l.path[i + 1];
            if (!a || !b || len(sub(b, a)) < (st.minLengthSegment || 0) * MM) return;
            let angle = Math.atan2(b.y - a.y, b.x - a.x);
            if (angle > Math.PI / 2 + 1e-6) angle -= Math.PI;
            else if (angle <= -Math.PI / 2 + 1e-6) angle += Math.PI;
            const n = { x: -Math.sin(angle), y: Math.cos(angle) };
            const key = uniqueKey("len:" + l.id + ":" + i);
            const at = add(add(mul(add(a, b), 0.5), mul(n, lOff + capH(lSize) / 2)), shift(key));
            const label = st.lengthsInParentheses ? "(" + txt + ")" : txt;
            const t = centeredText(label, at, angle, lSize, st.redLengths ? RED : BLACK);
            report(key, "length", label, t.corners);
          });
        }

        // ---- parcelní čísla (úhel v gradech), rušená přeškrtnutá červeně
        const pSize = st.parcelLabelSize || 10;
        const textTops = [];   // horní okraj číslic každého parcelního čísla (pro značky nad ním)
        for (const t of obj.texts || []) {
          const key = uniqueKey("txt:" + (t.state || "") + ":" + t.text);
          const at = add(P(t.y, t.x), shift(key));          // značka nad číslem se posune s ním
          textTops.push({ x: at.x, y: at.y + capH(pSize) / 2 });
          const angle = st.parcelLabelsHorizontal === false ? ((t.angle || 0) * Math.PI) / 200 : 0;
          const { u, w, corners } = centeredText(t.text, at, angle, pSize, colorOf(t.state));
          report(key, "parcel", t.text, corners);
          if (t.state === "cancelled") {
            const half = w / 2 + 0.5 * MM;
            line(sub(at, mul(u, half)), add(at, mul(u, half)), RED, lw);
          }
        }

        // ---- body: značka 1.05 (kroužek s bílou výplní, čára pod ním se přeruší)
        const r = ((st.pointDiameter || 1) / 2) * MM;
        const neighbours = new Map();   // "x:y" → součet jednotkových směrů k sousedům
        const keyOf = (p) => Math.round(p.x * 10) + ":" + Math.round(p.y * 10);
        for (const l of lines)
          for (let i = 1; i < l.path.length; i++) {
            const a = l.path[i - 1], b = l.path[i];
            for (const [p, q] of [[a, b], [b, a]]) {
              const s = neighbours.get(keyOf(p)) || { x: 0, y: 0 };
              neighbours.set(keyOf(p), add(s, unit(sub(q, p))));
            }
          }

        const plSize = st.pointLabelSize || 7, plGap = (st.pointLabelGap || 0.6) * MM;
        for (const p of obj.points || []) {
          const at = P(p.y, p.x);
          if (st.pointSymbols)
            page.drawCircle({
              x: at.x, y: at.y, size: r,
              color: rgb(1, 1, 1),
              borderColor: colorOf(p.state), borderWidth: (st.pointLineWidth || 0.35) * MM,
            });
          const color = st.redPointLabels ? colorOf(p.state) : BLACK;
          if (!p.label || !p.cislo) continue;

          // číslo bodu na stranu, kde nejsou čáry
          const s = neighbours.get(keyOf(at)) || { x: 0, y: 0 };
          let d = len(s) > 0.2 ? unit(mul(s, -1)) : unit({ x: 1, y: 1 });
          const c = add(at, mul(d, (st.pointSymbols ? r : 0) + plGap));
          const w = font.widthOfTextAtSize(p.cislo, plSize), h = capH(plSize);
          const key = uniqueKey("pt:" + p.cislo), off = shift(key);
          const x = (d.x > 0.35 ? c.x : d.x < -0.35 ? c.x - w : c.x - w / 2) + off.x;
          const y = (d.y > 0.35 ? c.y : d.y < -0.35 ? c.y - h : c.y - h / 2) + off.y;
          page.drawText(p.cislo, { x, y, size: plSize, font, color });
          report(key, "point", p.cislo, [{ x, y }, { x: x + w, y: y + h }]);
        }
        // ---- bodové značky (druhy pozemků, stavební objekty): dosavadní černě, nové červeně
        for (const sy of obj.symbols || []) {
          const sign = sy.sign && mapSigns && mapSigns.signs && mapSigns.signs[sy.sign];
          if (!sign || sign.sketchOnly) continue;
          const angle = sign.rotate ? ((sy.angle || 0) * Math.PI) / 200 : 0;
          // nad parcelním číslem (bod 10.4), jinak na souřadnicích prvku
          const top = sy.aboveText >= 0 ? textTops[sy.aboveText] : null;
          // značka nad parcelním číslem jde s číslem, samostatná se posouvá sama
          const key = top ? null : uniqueKey("sym:" + sy.src + ":" + sy.kind + ":" + Math.round(sy.y) + ":" + Math.round(sy.x));
          const at = top ? { x: top.x, y: top.y + (st.signGap != null ? st.signGap : 0.5) * MM }
                         : add(P(sy.y, sy.x), shift(key));
          drawSign(page, ctx.PDFLib, sign, at, top ? 0 : angle, colorOf(sy.state));
          if (key) {
            const half = 1.8 * MM;
            report(key, "symbol", sign.name || sy.sign, [{ x: at.x - half, y: at.y - half }, { x: at.x + half, y: at.y + half }]);
          }
          if (sy.state === "cancelled") {                 // rušená značka se škrtne (bod 17.9)
            const h = 1.5 * MM;
            line({ x: at.x - h, y: at.y - h }, { x: at.x + h, y: at.y + h }, RED, lw);
          }
        }
        page.pushOperators(ops.popGraphicsState());
      },
    },
  };

  // ------------------------------------------------------------------ render

  function toBytes(data) {
    if (data instanceof Uint8Array) return data;
    if (data instanceof ArrayBuffer) return new Uint8Array(data);
    if (typeof data === "string") {   // base64
      if (typeof Buffer !== "undefined") return new Uint8Array(Buffer.from(data, "base64"));
      const bin = atob(data);
      const out = new Uint8Array(bin.length);
      for (let i = 0; i < bin.length; i++) out[i] = bin.charCodeAt(i);
      return out;
    }
    throw new Error("Unsupported font data");
  }

  // ------------------------------------------------------------------ okno a měřítko kresby (Drawing)

  // rozsah kresby v S-JTSK: view.extent (export), jinak z geometrie
  function drawingExtent(obj) {
    const e = obj.view && obj.view.extent;
    if (e && e.maxY >= e.minY) return e;
    let r = null;
    const ext = (Y, X) => {
      if (!r) r = { minY: Y, maxY: Y, minX: X, maxX: X };
      r.minY = Math.min(r.minY, Y); r.maxY = Math.max(r.maxY, Y);
      r.minX = Math.min(r.minX, X); r.maxX = Math.max(r.maxX, X);
    };
    for (const l of obj.lines || []) for (const p of l.pts || []) ext(p[0], p[1]);
    for (const p of obj.points || []) ext(p.y, p.x);
    for (const t of obj.texts || []) ext(t.y, t.x);
    return r || { minY: 0, maxY: 0, minX: 0, maxX: 0 };
  }

  // S-JTSK (Y, X) → mm v objektu (osa y dolů)
  function drawingToMm(obj, Y, X) {
    const v = obj.view, k = 1000 / v.scale;
    const ox = v.offsetX != null ? v.offsetX : v.offset, oy = v.offsetY != null ? v.offsetY : v.offset;
    return { x: ox + (v.y0 - Y) * k, y: oy + (X - v.x0) * k };
  }

  // nové měřítko: okno = rozsah kresby + padding, střed kresby zůstane na listu na místě
  // (mění obj.view, width, height, x, y)
  function setDrawingScale(obj, scale) {
    const v = obj.view, e = drawingExtent(obj);
    const c = drawingToMm(obj, (e.minY + e.maxY) / 2, (e.minX + e.maxX) / 2);
    const cx = obj.x + c.x, cy = obj.y + c.y;              // střed kresby na listu
    const pad = v.padding != null ? v.padding : v.offset, k = 1000 / scale;
    v.scale = scale;
    v.y0 = e.maxY; v.x0 = e.minX;
    v.offset = v.offsetX = v.offsetY = pad;
    obj.width = +((e.maxY - e.minY) * k + 2 * pad).toFixed(2);
    obj.height = +((e.maxX - e.minX) * k + 2 * pad).toFixed(2);
    obj.x = +(cx - obj.width / 2).toFixed(1);
    obj.y = +(cy - obj.height / 2).toFixed(1);
    obj.viewEdited = true;
    return obj;
  }

  // okno = celá kresba v aktuálním měřítku (+ padding)
  function fitDrawingWindow(obj) {
    return setDrawingScale(obj, obj.view.scale);
  }

  // nové měřítko zvětšením / zmenšením okna: kresba i okno se změní v poměru
  // staré / nové měřítko, bod okna (fx, fy) ∈ ⟨0, 1⟩ zůstane na listu na místě
  // (fx = 0, fy = 0 – levý horní roh, tj. při tažení za pravý dolní úchyt)
  function scaleDrawingWindow(obj, scale, fx, fy) {
    const v = obj.view, f = v.scale / scale;
    const ox = v.offsetX != null ? v.offsetX : v.offset, oy = v.offsetY != null ? v.offsetY : v.offset;
    const w = obj.width * f, h = obj.height * f;
    obj.x = +(obj.x + fx * (obj.width - w)).toFixed(1);
    obj.y = +(obj.y + fy * (obj.height - h)).toFixed(1);
    obj.width = +w.toFixed(2); obj.height = +h.toFixed(2);
    v.offsetX = +(ox * f).toFixed(2); v.offsetY = +(oy * f).toFixed(2);
    v.scale = scale;
    obj.viewEdited = true;
    return obj;
  }

  // nové okno {x, y, w, h} (mm na listu), kresba na listu zůstane na místě
  function setDrawingWindow(obj, r) {
    const v = obj.view;
    const ox = v.offsetX != null ? v.offsetX : v.offset, oy = v.offsetY != null ? v.offsetY : v.offset;
    v.offsetX = +(ox + obj.x - r.x).toFixed(2);
    v.offsetY = +(oy + obj.y - r.y).toFixed(2);
    obj.x = +r.x.toFixed(1); obj.y = +r.y.toFixed(1);
    obj.width = +r.w.toFixed(1); obj.height = +r.h.toFixed(1);
    obj.viewEdited = true;
    return obj;
  }

  // ------------------------------------------------------------------ stránky

  // ISO 216 na výšku: šířka × výška v mm
  const PAPER = { A1: [594, 841], A2: [420, 594], A3: [297, 420], A4: [210, 297] };

  // { format, orientation, width, height } pro formát A1–A4 a orientaci
  function paper(format, orientation) {
    const f = PAPER[format] ? format : "A4";
    const [w, h] = PAPER[f];
    const landscape = orientation === "landscape";
    return { format: f, orientation: landscape ? "landscape" : "portrait",
             width: landscape ? h : w, height: landscape ? w : h };
  }

  // stránky layoutu; starší soubor s jedním "sheet" = jedna stránka
  function pagesOf(layout) {
    if (Array.isArray(layout.pages) && layout.pages.length)
      return layout.pages.map((p) => (p.width > 0 && p.height > 0 ? p : paper(p.format, p.orientation)));
    const s = layout.sheet || { format: "A4", width: 210, height: 297 };
    return [{ format: s.format || "A4", orientation: s.width > s.height ? "landscape" : "portrait",
              width: s.width, height: s.height }];
  }

  // index stránky objektu, oříznutý na počet stránek
  function pageOf(obj, pages) {
    const i = Math.floor(Number(obj.page) || 0);
    return Math.min(Math.max(i, 0), pages.length - 1);
  }

  async function createDoc(opts) {
    const { PDFLib, fontkit } = opts;
    const { PDFDocument, rgb } = PDFLib;
    const doc = await PDFDocument.create();
    doc.registerFontkit(fontkit);
    const ctx = {
      PDFLib,
      fonts: {
        regular: await doc.embedFont(toBytes(opts.fonts.regular), { subset: true }),
        bold: await doc.embedFont(toBytes(opts.fonts.bold), { subset: true }),
      },
      black: rgb(0, 0, 0),
      grey: rgb(0.6, 0.6, 0.6),
      showEmptyFields: !!opts.showEmptyFields,
      styles: opts.styles || null,
    };
    return { doc, ctx };
  }

  // výkaz BPEJ má stejný tvar jako výkaz výměr (dvě poloviny, bez čar mezi řádky a poznámek)
  blocks.BpejBlock = blocks.VymeryBlock;

  // draws the object on a new page of `doc` (object size + BLEED on every side)
  function drawObjectPage(doc, ctx, obj) {
    const block = blocks[obj.type];
    if (!block) return null;
    const w = obj.width;
    const h = block.height(obj, ctx);
    const H = h + 2 * BLEED;
    const page = doc.addPage([(w + 2 * BLEED) * MM, H * MM]);
    const labels = [];                     // posouvatelné popisky (Drawing), pro editor
    block.draw({ ...ctx, page, H, labels }, obj);
    return { page, w, h, labels };
  }

  // one object alone as a one-page PDF (for the editor preview, rasterised by pdf.js)
  // -> { bytes, width, height, labels } in mm of the object itself; the page has BLEED around it;
  //    labels = movable labels of a Drawing: { key, kind, text, moved, x, y, w, h } (mm, y down)
  async function renderObject(obj, opts) {
    const { doc, ctx } = await createDoc(opts);
    const r = drawObjectPage(doc, ctx, obj);
    if (!r) return null;
    return { bytes: await doc.save(), width: r.w, height: r.h, bleed: BLEED, labels: r.labels };
  }

  async function render(layout, opts) {
    const { rgb } = opts.PDFLib;
    const { doc, ctx } = await createDoc({ ...opts, styles: opts.styles || layout.styles });
    doc.setTitle(layout.source && layout.source.vfk
      ? "Geometrický plán – " + String(layout.source.vfk).split(/[\\/]/).pop()
      : "Geometrický plán");
    doc.setCreator("vfk2pdf");
    doc.setProducer("vfk2pdf layout2pdf.js (pdf-lib)");

    // stránky plánu (A1–A4, na výšku / na šířku); objekty mají index své stránky
    const pages = pagesOf(layout);
    const sheetPages = pages.map((p) => doc.addPage([p.width * MM, p.height * MM]));
    const report = [];

    for (const obj of layout.objects || []) {
      const pageIndex = pageOf(obj, pages);
      const sheet = pages[pageIndex], sheetPage = sheetPages[pageIndex];
      // 1. draw the object on its own scratch page (the future XObject)
      const r = drawObjectPage(doc, ctx, obj);
      if (!r) {
        report.push({ id: obj.id, type: obj.type, skipped: "unknown type" });
        continue;
      }
      const { page: scratch, w, h } = r;

      // 2. scratch page -> Form XObject, scratch page removed from the document
      const xobject = await doc.embedPage(scratch);
      doc.removePage(doc.getPageCount() - 1);

      // 3. place it on the sheet
      sheetPage.drawPage(xobject, {
        x: (obj.x - BLEED) * MM,
        y: (sheet.height - obj.y - h - BLEED) * MM,
      });

      if (opts.drawBoxes)
        sheetPage.drawRectangle({
          x: obj.x * MM, y: (sheet.height - obj.y - h) * MM, width: w * MM, height: h * MM,
          borderColor: rgb(0.9, 0.1, 0.1), borderWidth: 0.5, borderDashArray: [3, 2],
        });

      report.push({ id: obj.id, type: obj.type, page: pageIndex + 1, x: obj.x, y: obj.y, width: w, height: +h.toFixed(2),
        rows: obj.rows ? obj.rows.length : undefined, locked: !!obj.locked });
    }

    if (opts.embedLayout !== false) {
      const json = JSON.stringify(layout, null, 2);
      const bytes = typeof TextEncoder !== "undefined" ? new TextEncoder().encode(json) : Buffer.from(json, "utf8");
      await doc.attach(bytes, "layout.json", {
        mimeType: "application/json",
        description: "vfk2pdf layout – load it into the editor to edit this plan again",
        creationDate: new Date(),
        modificationDate: new Date(),
      });
    }

    return { bytes: await doc.save(), report };
  }

  // přehled mapových značek (kontrola knihovny): každá značka černě i červeně
  async function renderLegend(mapSigns, opts) {
    const { rgb } = opts.PDFLib;
    const { doc, ctx } = await createDoc(opts);
    doc.setTitle("vfk2pdf – mapové značky (vyhl. 357/2013 Sb., bod 10)");
    const black = rgb(0, 0, 0), red = rgb(1, 0, 0), grey = rgb(0.55, 0.55, 0.55);
    const font = ctx.fonts.regular, bold = ctx.fonts.bold;
    const W = 210, Hs = 297, M = 15, row = 11;
    let page, y;
    const newPage = () => { page = doc.addPage([W * MM, Hs * MM]); y = M; };
    const text = (t, x, yy, size, f, c) => page.drawText(String(t), { x: x * MM, y: (Hs - yy) * MM, size, font: f || font, color: c || black });
    const heading = (t) => { if (y > Hs - M - 3 * row) newPage(); y += 10; text(t, M, y, 11, bold); };
    const next = () => { y += row; if (y > Hs - M) newPage(); };
    newPage();
    text("Mapové značky katastrální mapy – vyhl. 357/2013 Sb., příloha bod 10", M, y, 13, bold); y += 4;
    text("vlevo dosavadní stav (černě), vpravo nový stav (červeně); rozměry 1 : 1", M, y + 4, 8, font, grey); y += 6;

    const lib = mapSigns || {};
    heading("10.3 Hranice");
    for (const [num, b] of Object.entries(lib.boundaries || {})) {
      next();
      text(num, M, y, 9, bold); text(b.name, M + 12, y, 9);
      text(b.lineCode ? "čára " + b.lineCode : "kód čáry chybí", M + 12, y + 3.5, 7, font, b.lineCode ? grey : red);
      if (!b.lineCode) continue;
      const st = lineStyleOf(lib, b.lineCode);
      for (const [x0, c] of [[95, black], [150, red]])
        strokePolyline(page, ctx.PDFLib, [{ x: x0 * MM, y: (Hs - y + 1) * MM }, { x: (x0 + 45) * MM, y: (Hs - y + 1) * MM }], c, st);
    }

    const groups = { druh_pozemku: "10.4 Druhy pozemků a způsob jejich využití",
                     ochrana: "10.5 Ochrana nemovitosti", stavebni_objekt: "10.6 Stavební objekty" };
    for (const [g, title] of Object.entries(groups)) {
      const items = Object.entries(lib.signs || {}).filter(([, z]) => z.group === g);
      if (!items.length) continue;
      heading(title);
      for (const [num, z] of items) {
        next();
        text(num, M, y, 9, bold); text(z.name, M + 12, y, 9);
        const note = [z.sketchOnly ? "jen v náčrtu" : "", z.rotate ? "natáčí se" : ""].filter(Boolean).join(", ");
        if (note) text(note, M + 12, y + 3.5, 7, font, grey);
        if (!z.prims || !z.prims.length) { text("kresba chybí", 95, y, 8, font, red); continue; }
        for (const [x0, c] of [[110, black], [165, red]])
          drawSign(page, ctx.PDFLib, z, { x: x0 * MM, y: (Hs - y + 1.5) * MM }, 0, c, 1);
      }
    }
    return await doc.save();
  }

  return { render, renderObject, renderLegend, setDrawingScale, fitDrawingWindow, setDrawingWindow, scaleDrawingWindow, drawingExtent, lineStyleOf, drawSign, paper, pagesOf, pageOf, PAPER, MM, BLEED, wrap };
});
