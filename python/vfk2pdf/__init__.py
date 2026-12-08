"""vfk2pdf – VFK (cadastral exchange format) → JSON.

    >>> import vfk2pdf
    >>> vfk2pdf.convert("data/698032_ZPMZ_03286_vfk.vfk", "out")
    PosixPath('/…/out/698032_ZPMZ_03286_vfk.json')

The JSON gets the name of the VFK with the extension changed to .json.
By default it is the layout JSON (input of editor/layout2pdf.html);
``content="data"`` writes all VFK data instead.
"""

from __future__ import annotations

import os
from pathlib import Path
from typing import Literal, Union

from . import _core

__all__ = ["convert", "mistakes", "__version__"]

__version__: str = _core.version()

PathLike = Union[str, "os.PathLike[str]"]

_CONTENT = {"layout": _core.Content.LAYOUT, "data": _core.Content.DATA}


def convert(
    vfk_path: PathLike,
    output_dir: PathLike | None = None,
    content: Literal["layout", "data"] = "layout",
) -> Path:
    """Convert a .vfk file to ``<output_dir>/<name>.json`` and return that path.

    ``output_dir`` is created when missing; ``None`` = the folder of the VFK.
    An existing layout JSON keeps the edits made in the editor.
    """
    vfk = Path(vfk_path)
    if not vfk.is_file():
        raise FileNotFoundError(f"VFK file not found: {vfk}")
    try:
        kind = _CONTENT[content]
    except KeyError:
        raise ValueError(f"content must be 'layout' or 'data', not {content!r}") from None
    # "" (not Path(), which is ".") = the folder of the VFK
    out = os.fspath(output_dir) if output_dir is not None else ""
    return Path(_core.convert(vfk, out, kind))


def mistakes(vfk_path: PathLike) -> list[str]:
    """Discrepancies between the drawing and the výkaz výměr (empty = none)."""
    vfk = Path(vfk_path)
    if not vfk.is_file():
        raise FileNotFoundError(f"VFK file not found: {vfk}")
    return _core.mistakes(vfk)


def main(argv: list[str] | None = None) -> int:
    """Command line: ``vfk2json input.vfk [output_dir] [--data]``."""
    import argparse

    p = argparse.ArgumentParser(prog="vfk2json", description="VFK -> <name>.json")
    p.add_argument("vfk", help="input .vfk file")
    p.add_argument("output_dir", nargs="?", default=None, help="folder for the JSON (default: next to the VFK)")
    p.add_argument("--data", action="store_true", help="write all VFK data instead of the layout JSON")
    a = p.parse_args(argv)
    print(convert(a.vfk, a.output_dir, "data" if a.data else "layout"))
    return 0
