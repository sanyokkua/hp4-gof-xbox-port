# SPDX-License-Identifier: MIT
"""Tests of tools/immscan.py's start rule: an immediate's target counts as a missed function start after int3
padding, a `ret`, or a `ret N` (C2 xx xx, a thiscall/stdcall body's end; HP4 GoF's timer callback 0x1EE939 sits right
after a `ret 4` and was missed). Needs capstone (immscan imports sigmatch); skipped without it.
Run: .venv/bin/python3 -IB -m unittest discover -s tests -p 'test_immscan.py'
"""
import os
import sys
import unittest

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "tools"))
try:
    import immscan
except ImportError:          # no capstone
    immscan = None


@unittest.skipIf(immscan is None, "needs capstone")
class StartRule(unittest.TestCase):
    def test_after_int3_or_ret(self):
        self.assertTrue(immscan.follows_end(b"\x90\x90\xcc"))
        self.assertTrue(immscan.follows_end(b"\x8b\xc1\xc3"))

    def test_after_ret_n(self):
        self.assertTrue(immscan.follows_end(b"\xc2\x04\x00"))
        self.assertTrue(immscan.follows_end(b"\xc2\x08\x00"))

    def test_inside_code_is_not_a_start(self):
        self.assertFalse(immscan.follows_end(b"\x8b\x45\x08"))
        self.assertFalse(immscan.follows_end(b""))
        self.assertFalse(immscan.follows_end(None))


if __name__ == "__main__":
    unittest.main()
