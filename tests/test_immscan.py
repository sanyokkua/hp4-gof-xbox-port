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

    def test_short_prefix_at_a_section_start(self):
        secs = [("TEXT", 0x1000, 8, b"\xc3\x55\x8b\xec\x5d\xc3\xcc\x55")]
        self.assertEqual(immscan.before(secs, 0x1001), b"\xc3")      # only one byte of the section precedes it
        self.assertEqual(immscan.before(secs, 0x1000), b"")
        self.assertEqual(immscan.before(secs, 0x1007), b"\x5d\xc3\xcc")
        self.assertTrue(immscan.follows_end(immscan.before(secs, 0x1001)))
        self.assertTrue(immscan.follows_end(b"\x90\xcc"))
        self.assertFalse(immscan.follows_end(b"\x04\x00"))         # a cut-off ret N cannot be told


@unittest.skipIf(immscan is None, "needs capstone")
class RetNDecode(unittest.TestCase):
    # 0x1000 f: push ebp; mov eax, 0x0004C200 (b8 00 c2 04 00: c2 04 00 is its tail); ret 4 at 0x1006; then 0x1009
    CODE = bytes.fromhex("55" "b800c20400" "c20400" "55" "c3")
    SECS = [("TEXT", 0x1000, len(CODE), CODE)]
    FUNCS = [(0x1000, 0x100B)]

    def test_ret_n_tail_of_a_longer_instruction_is_skipped(self):
        self.assertFalse(immscan.ret_n_ends_at(self.SECS, self.FUNCS, 0x1006))

    def test_decoded_ret_n_counts(self):
        self.assertTrue(immscan.ret_n_ends_at(self.SECS, self.FUNCS, 0x1009))

    def test_outside_lifted_functions_it_is_a_byte_heuristic(self):
        self.assertTrue(immscan.ret_n_ends_at(self.SECS, [], 0x1006))


if __name__ == "__main__":
    unittest.main()
