"""Tests of the Python module:  pytest tests/test_python.py  (after pip install .)"""

import json
from pathlib import Path

import pytest

import vfk2pdf

DATA = Path(__file__).resolve().parent.parent / "data"
VFKS = sorted(DATA.glob("*.vfk"))


def test_version():
    assert vfk2pdf.__version__.count(".") == 2


@pytest.mark.parametrize("vfk", VFKS, ids=lambda p: p.stem)
def test_layout_json(vfk, tmp_path):
    out = tmp_path / "out"                      # does not exist yet
    result = vfk2pdf.convert(vfk, out)
    assert result == out.resolve() / (vfk.stem + ".json")
    layout = json.loads(result.read_text(encoding="utf-8"))
    assert layout["pages"] and layout["objects"]


def test_data_json(tmp_path):
    result = vfk2pdf.convert(str(VFKS[0]), str(tmp_path), content="data")
    assert result.name == VFKS[0].stem + ".json"
    assert isinstance(json.loads(result.read_text(encoding="utf-8")), dict)


def test_default_output_dir_is_next_to_vfk(tmp_path):
    vfk = tmp_path / VFKS[0].name
    vfk.write_bytes(VFKS[0].read_bytes())
    assert vfk2pdf.convert(vfk) == vfk.with_suffix(".json")


def test_errors(tmp_path):
    with pytest.raises(FileNotFoundError):
        vfk2pdf.convert(tmp_path / "missing.vfk", tmp_path)
    with pytest.raises(ValueError):
        vfk2pdf.convert(VFKS[0], tmp_path, content="pdf")


def test_mistakes():
    assert isinstance(vfk2pdf.mistakes(VFKS[0]), list)
