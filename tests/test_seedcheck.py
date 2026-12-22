# SPDX-License-Identifier: MIT
"""Tests of tools/seedcheck.py: a candidate seed is a problem when it is outside executable code, has no decode,
starts with padding or zero fill, sits inside an instruction of the lifted function it falls in (decoded from that
function's start, as the lifter does), or splits that function in mid-flow (not after a ret, jmp or padding).
Run: python3 -IB -m unittest discover -s tests -p 'test_seedcheck.py'   (needs capstone)
"""
import os
import sys
import unittest

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "tools"))
import seedcheck  # noqa: E402

CODE = bytes.fromhex(
    "55" "8bec" "5d" "c3" "cccccc"            # 0x1000 f1: push ebp; mov ebp, esp; pop ebp; ret; padding
    "55" "8bec" "b878563412" "5d" "c3"        # 0x1008 f2: push ebp; mov ebp, esp; mov eax, imm; pop ebp; ret
    "cccc"                                     # 0x1012
    "8bc1" "c3"                                # 0x1014 free code: mov eax, ecx; ret
    "0000" "ffffffff")                         # 0x1017 zero fill, 0x1019 no decode
SECS = [("TEXT", 0x1000, len(CODE), CODE, True), ("DATA", 0x2000, 16, bytes(16), False)]
FUNCS = [(0x1000, 0x1008), (0x1008, 0x1012)]


def problems(va):
    return seedcheck.check(SECS, FUNCS, va)[1]


class SeedCheck(unittest.TestCase):
    def test_function_start_and_free_code_are_fine(self):
        self.assertEqual(problems(0x1000), [])
        self.assertEqual(problems(0x1008), [])
        self.assertEqual(problems(0x1014), [])

    def test_inside_an_instruction(self):
        self.assertEqual(problems(0x100C), ["inside the instruction at 0x0000100B (mov eax, 0x12345678)"])

    def test_splitting_a_function_in_mid_flow(self):
        self.assertEqual(problems(0x1009), ["splits 0x00001008-0x00001012 after push ebp (not after ret/jmp/padding)"])

    def test_padding_zero_fill_and_no_decode(self):
        self.assertEqual(problems(0x1005), ["starts with padding or zero fill"])
        self.assertEqual(problems(0x1017), ["starts with padding or zero fill"])
        self.assertEqual(problems(0x1019), ["no instruction decodes here"])

    def test_outside_code(self):
        self.assertEqual(problems(0x2004), ["outside executable code (DATA)"])
        self.assertEqual(problems(0x5000), ["outside executable code"])

    def test_main_prints_problems_and_exits_1(self):
        out = []
        self.assertEqual(seedcheck.run(SECS, FUNCS, [0x1000, 0x100C], out.append), 1)
        self.assertEqual(out[2], "PROBLEM 0x0000100C: inside the instruction at 0x0000100B (mov eax, 0x12345678)")
        out.clear()
        self.assertEqual(seedcheck.run(SECS, FUNCS, [0x1000], out.append), 0)
        self.assertEqual(len(out), 1)
        self.assertTrue(out[0].startswith("0x1000: prev="), out[0])


if __name__ == "__main__":
    unittest.main()
