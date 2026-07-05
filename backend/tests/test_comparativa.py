"""
================================================================================
test_comparativa.py  --  Verifica la estructura de la Tabla 2
================================================================================
"""

import os
import sys

import pytest

REPO = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
COMP_PATH = os.path.join(REPO, "data_mining", "modelos", "comparativa_modelos.py")


def test_comparativa_importable():
    sys.path.insert(0, os.path.dirname(COMP_PATH))
    import comparativa_modelos
    assert hasattr(comparativa_modelos, "main")
    assert hasattr(comparativa_modelos, "FLASH_ESTIMATES")
    assert hasattr(comparativa_modelos, "fmt_kb")


def test_flash_estimates_table():
    """Las 6 configuraciones del MD tienen estimacion de flash."""
    sys.path.insert(0, os.path.dirname(COMP_PATH))
    import comparativa_modelos
    expected = {"DT depth=4", "DT depth=8", "RF 100 d=8", "RF 200 d=10",
                "GB 100 d=4", "GB 200 d=5"}
    assert set(comparativa_modelos.FLASH_ESTIMATES.keys()) == expected


def test_flash_estimates_ordering():
    """DT depth=8 (modelo de produccion) debe pesar ~16 KB, no cientos."""
    sys.path.insert(0, os.path.dirname(COMP_PATH))
    import comparativa_modelos
    dt8 = comparativa_modelos.FLASH_ESTIMATES["DT depth=8"]
    gb  = comparativa_modelos.FLASH_ESTIMATES["GB 200 d=5"]
    assert dt8 < 32 * 1024, f"DT(8) pesa {dt8} bytes, deberia ser < 32 KB"
    assert gb  > 100 * 1024, f"GB(200) deberia ser > 100 KB"


def test_fmt_kb():
    sys.path.insert(0, os.path.dirname(COMP_PATH))
    import comparativa_modelos
    assert "KB" in comparativa_modelos.fmt_kb(2048)
    assert "MB" in comparativa_modelos.fmt_kb(2 * 1024 * 1024)
    assert "B"  in comparativa_modelos.fmt_kb(512)
