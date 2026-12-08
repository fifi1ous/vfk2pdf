"""End-to-end test of the web editor: VFK → layout (vfk2json.js) → PDF in a real browser.

    python tests/test_web.py <site dir> [vfk ...]

<site dir> = editor/ + vfk2json.js (what the pages workflow deploys).
Needs:  pip install playwright && python -m playwright install chromium
(or CHROME=/path/to/chrome to use an installed browser).
"""

import asyncio
import functools
import http.server
import os
import sys
import threading
from pathlib import Path

from playwright.async_api import async_playwright

ROOT = Path(__file__).resolve().parent.parent


def serve(site: Path) -> http.server.ThreadingHTTPServer:
    handler = functools.partial(http.server.SimpleHTTPRequestHandler, directory=str(site))
    handler.log_message = lambda *a: None
    srv = http.server.ThreadingHTTPServer(("127.0.0.1", 0), handler)
    threading.Thread(target=srv.serve_forever, daemon=True).start()
    return srv


async def check(url: str, vfks: list[Path]) -> int:
    failures = 0
    async with async_playwright() as p:
        browser = await p.chromium.launch(executable_path=os.environ.get("CHROME") or None)
        page = await browser.new_page(viewport={"width": 1400, "height": 900}, accept_downloads=True)
        errors: list[str] = []
        page.on("pageerror", lambda e: errors.append(str(e)))
        await page.goto(url)

        for i, vfk in enumerate(vfks):
            await page.set_input_files("#layoutFile", str(vfk))
            await page.wait_for_function(
                "(n) => { const s = document.getElementById('status');"
                " return s.classList.contains('error') || s.textContent.startsWith(n + ' →'); }",
                arg=vfk.name, timeout=60000)
            text = await page.text_content("#status")
            error = await page.eval_on_selector("#status", "s => s.classList.contains('error')")
            async with page.expect_download() as d:
                await page.click("#btnPdf")
            dl = await d.value
            pdf = Path(await dl.path()).read_bytes()
            ok = (not error and dl.suggested_filename == vfk.stem + ".pdf" and pdf.startswith(b"%PDF-"))
            failures += not ok
            print(("  ok    " if ok else "  FAIL  ") + f"{vfk.name}: {text} | {dl.suggested_filename} {len(pdf) // 1024} kB")
            notes = (await page.inner_text("#vfkNotes")).strip()
            if notes:
                print("        " + notes.replace("\n", "\n        "))

        if errors:
            failures += 1
            print("  FAIL  page errors:", errors)
        await browser.close()
    return failures


def main() -> int:
    site = Path(sys.argv[1] if len(sys.argv) > 1 else ROOT / "site").resolve()
    vfks = [Path(a) for a in sys.argv[2:]] or sorted((ROOT / "data").glob("*.vfk"))
    page = "index.html" if (site / "index.html").exists() else "layout2pdf.html"
    srv = serve(site)
    try:
        failures = asyncio.run(check(f"http://127.0.0.1:{srv.server_port}/{page}", vfks))
    finally:
        srv.shutdown()
    print("FAILED" if failures else "all ok")
    return 1 if failures else 0


if __name__ == "__main__":
    sys.exit(main())
