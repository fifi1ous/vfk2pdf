#!/usr/bin/env node
// Test run of the PDF part without a browser – the same code as layout2pdf.html.
//
//   node editor/layout2pdf-cli.js <layout.json> <out.pdf> [--boxes] [--empty-fields] [--no-embed] [--legend]

const fs = require("fs");
const path = require("path");

const PDFLib = require("./vendor/pdf-lib.min.js");
const fontkit = require("./vendor/fontkit.umd.min.js");
const FONTS = require("./fonts/liberation-serif.js");
const Layout2Pdf = require("./layout2pdf.js");

async function main() {
  const args = process.argv.slice(2);
  const files = args.filter((a) => !a.startsWith("--"));
  if (files.length < 2) {
    console.error("usage: node layout2pdf-cli.js <layout.json> <out.pdf> [--boxes] [--empty-fields] [--no-embed] [--legend]");
    process.exit(2);
  }
  const [input, output] = files;

  const layout = JSON.parse(fs.readFileSync(input, "utf8"));

  // --legend: přehled mapových značek z layout.json místo plánu
  if (args.includes("--legend")) {
    const bytes = await Layout2Pdf.renderLegend(layout.styles && layout.styles.mapSigns,
                                                { PDFLib, fontkit, fonts: FONTS });
    fs.writeFileSync(output, bytes);
    console.log(`${path.resolve(output)}  (${bytes.length} B)  – mapové značky`);
    return;
  }
  const { bytes, report } = await Layout2Pdf.render(layout, {
    PDFLib,
    fontkit,
    fonts: FONTS,
    drawBoxes: args.includes("--boxes"),
    showEmptyFields: args.includes("--empty-fields"),
    embedLayout: !args.includes("--no-embed"),
  });

  fs.writeFileSync(output, bytes);
  console.table(report);
  console.log(`${path.resolve(output)}  (${bytes.length} B)`);
}

main().catch((e) => {
  console.error(e);
  process.exit(1);
});
