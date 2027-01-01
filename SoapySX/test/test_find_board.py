#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""End-to-end board detection without hardware.

Runs `SoapySDRUtil --find=driver=sx` against fake device trees
(SOAPY_SX_DT_ROOT) and checks the board SoapySX reports. findDevice only
reads the device tree, so no SPI, GPIO or ALSA device is touched.

  test_find_board.py <path to libSXSupport.so> [SoapySDRUtil]
"""
import os
import subprocess
import sys
import tempfile
import unittest
from pathlib import Path

MODULE = None
UTIL = "SoapySDRUtil"


def write(path, value):
    path.parent.mkdir(parents=True, exist_ok=True)
    path.write_bytes(value.encode() + b"\0")


def make_tree(root, hat=None, marker=False):
    """hat: dict of vendor/product/product_id/product_ver, or None."""
    root.mkdir(parents=True, exist_ok=True)
    if hat:
        for key, value in hat.items():
            write(root / "hat" / key, value)
    if marker:
        write(root / "m17-sx1255-hat" / "compatible", "m17-project,sx1255-hat")
    return root


def find(dt_root, args="driver=sx", wiring=None):
    env = dict(os.environ)
    env["SOAPY_SDR_PLUGIN_PATH"] = str(Path(MODULE).parent)
    env["SOAPY_SX_DT_ROOT"] = str(dt_root)
    env.pop("SOAPY_SX_WIRING_DIR", None)
    if wiring:
        env["SOAPY_SX_WIRING_DIR"] = str(wiring)
    out = subprocess.run([UTIL, f"--find={args}"], env=env, capture_output=True,
                         text=True, timeout=30).stdout
    found = {}
    for line in out.splitlines():
        key, sep, value = line.strip().partition(" = ")
        if sep:
            found[key] = value
    if found.get("driver") != "sx":
        raise AssertionError(f"no sx device in output:\n{out}")
    return found


M17_REV_A = {"vendor": "M17 Foundation", "product": "SX1255 HAT rev A",
             "product_id": "0x1255", "product_ver": "0x0001"}
M17_NEW_ID = {"vendor": "", "product": "", "product_id": "0x4d17", "product_ver": "0x0003"}
SXCEIVER = {"vendor": "OH2EAT", "product": "SXceiver",
            "product_id": "0x1255", "product_ver": "0x0101"}


class FindBoard(unittest.TestCase):
    def setUp(self):
        self.tmp = tempfile.TemporaryDirectory()
        self.dir = Path(self.tmp.name)

    def tearDown(self):
        self.tmp.cleanup()

    def tree(self, name, **kw):
        return make_tree(self.dir / name, **kw)

    def assert_m17(self, found):
        self.assertEqual(found.get("board"), "m17")
        self.assertEqual(found.get("label"), "SX1255 (M17 HAT)")

    def assert_sxceiver(self, found):
        # Auto-detected SXceiver stays implicit (no board key), as before.
        self.assertNotIn("board", found)
        self.assertEqual(found.get("label"), "sx")

    def test_m17_eeprom(self):
        self.assert_m17(find(self.tree("a", hat=M17_REV_A)))

    def test_m17_proposed_product_id(self):
        self.assert_m17(find(self.tree("a", hat=M17_NEW_ID)))

    def test_no_eeprom_with_m17_overlay(self):
        self.assert_m17(find(self.tree("a", marker=True)))

    def test_sxceiver_eeprom(self):
        self.assert_sxceiver(find(self.tree("a", hat=SXCEIVER)))

    def test_nothing(self):
        self.assert_sxceiver(find(self.tree("a")))

    def test_explicit_board_wins(self):
        found = find(self.tree("a", hat=M17_REV_A), args="driver=sx,board=sxceiver")
        self.assertEqual(found.get("board"), "sxceiver")
        self.assertEqual(found.get("label"), "sx")

    def test_wiring_dir(self):
        wiring = self.dir / "wiring"
        wiring.mkdir()
        (wiring / "name").write_text("sx1255-hat-wiring")
        (wiring / "board").write_text("m17")
        self.assert_m17(find(self.tree("a", hat=SXCEIVER), wiring=wiring))


if __name__ == "__main__":
    MODULE = sys.argv[1]
    if len(sys.argv) > 2:
        UTIL = sys.argv[2]
    unittest.main(argv=[sys.argv[0], "-v"])
