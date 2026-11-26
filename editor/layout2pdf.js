// layout2pdf.js – draws layout.json (written by LayoutExporter) into a PDF.
//
// Used by editor/layout2pdf.html (browser) and editor/layout2pdf-cli.js (node).
// Every layout object is drawn once on its own scratch page, embedded as a
// Form XObject and placed on the sheet – the same object can later be moved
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
    };
    return { doc, ctx };
  }

  // draws the object on a new page of `doc` (object size + BLEED on every side)
  function drawObjectPage(doc, ctx, obj) {
    const block = blocks[obj.type];
    if (!block) return null;
    const w = obj.width;
    const h = block.height(obj, ctx);
    const H = h + 2 * BLEED;
    const page = doc.addPage([(w + 2 * BLEED) * MM, H * MM]);
    block.draw({ ...ctx, page, H }, obj);
    return { page, w, h };
  }

  // one object alone as a one-page PDF (for the editor preview, rasterised by pdf.js)
  // -> { bytes, width, height } in mm of the object itself; the page has BLEED around it
  async function renderObject(obj, opts) {
    const { doc, ctx } = await createDoc(opts);
    const r = drawObjectPage(doc, ctx, obj);
    if (!r) return null;
    return { bytes: await doc.save(), width: r.w, height: r.h, bleed: BLEED };
  }

  async function render(layout, opts) {
    const { rgb } = opts.PDFLib;
    const { doc, ctx } = await createDoc(opts);
    doc.setTitle(layout.source && layout.source.vfk
      ? "Geometrický plán – " + String(layout.source.vfk).split(/[\\/]/).pop()
      : "Geometrický plán");
    doc.setCreator("vfk2pdf");
    doc.setProducer("vfk2pdf layout2pdf.js (pdf-lib)");

    const sheet = layout.sheet || { width: 210, height: 297 };
    const sheetPage = doc.addPage([sheet.width * MM, sheet.height * MM]);
    const report = [];

    for (const obj of layout.objects || []) {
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

      report.push({ id: obj.id, type: obj.type, x: obj.x, y: obj.y, width: w, height: +h.toFixed(2),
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

  return { render, renderObject, MM, BLEED, wrap };
});
