# SPDX-License-Identifier: MIT
"""Tests of tools/seedcheck.py: a candidate seed is a problem when it is outside executable code, has no decode,
starts with padding or zero fill, sits inside an instruction of the lifted function it falls in (decoded from that
function's start, as the lifter does), splits that function in mid-flow (not after a ret, jmp or padding), is an alias
entry into another body's shared tail, lies in a known string run (strings.json: XBE sections flagged executable can
hold data), or is a free address with no plausible prologue that no run observed. The disasm output must belong to
the XBE (summary.json binary_sha1).
Run: python3 -IB -m unittest discover -s tests -p 'test_seedcheck.py'   (needs capstone)
"""
import hashlib
import json
import os
import sys
import tempfile
import unittest

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "tools"))
import seedcheck  # noqa: E402

CODE = bytes.fromhex(
    "55" "8bec" "5d" "c3" "cccccc"            # 0x1000 f1: push ebp; mov ebp, esp; pop ebp; ret; padding
    "55" "8bec" "b878563412" "5d" "c3"        # 0x1008 f2: push ebp; mov ebp, esp; mov eax, imm; pop ebp; ret
    "cccc"                                     # 0x1012
    "8bc1" "c3"                                # 0x1014 free code: mov eax, ecx; ret (no prologue)
    "0000" "ffffffff"                          # 0x1017 zero fill, 0x1019 no decode
    "56" "8bf1" "5e" "c3")                     # 0x101D free code: push esi; mov esi, ecx; pop esi; ret
TEXT = b"Hello, world\0"
SECS = [("TEXT", 0x1000, len(CODE), CODE, True), ("DATA", 0x2000, 16, bytes(16), False),
        ("RDATA", 0x3000, len(TEXT), TEXT, True)]          # an XBE data section flagged executable
FUNCS = [(0x1000, 0x1008), (0x1008, 0x1012), (0x1010, 0x1012, "tail_jump_alias")]
STRINGS = [(0x3000, len(TEXT))]


def problems(va, observed=False, data_runs=STRINGS):
    return seedcheck.check(SECS, FUNCS, va, data_runs=data_runs, observed=observed)[1]


class SeedCheck(unittest.TestCase):
    def test_function_start_and_free_code_with_a_prologue_are_fine(self):
        self.assertEqual(problems(0x1000), [])
        self.assertEqual(problems(0x1008), [])
        self.assertEqual(problems(0x101D), [])

    def test_free_code_without_a_prologue_needs_a_runtime_observation(self):
        self.assertEqual(problems(0x1014), ["free code with no plausible prologue (mov eax, ecx), not observed"])
        self.assertEqual(problems(0x1014, observed=True), [])

    def test_inside_an_instruction(self):
        self.assertEqual(problems(0x100C), ["inside the instruction at 0x0000100B (mov eax, 0x12345678)"])

    def test_splitting_a_function_in_mid_flow(self):
        self.assertEqual(problems(0x1009), ["splits 0x00001008-0x00001012 after push ebp (not after ret/jmp/padding)"])

    def test_an_existing_tail_alias_is_a_shared_epilogue_not_a_start(self):
        self.assertEqual(problems(0x1010, observed=True),
                         ["an alias entry into the shared tail of 0x00001008-0x00001012"])

    def test_padding_zero_fill_and_no_decode(self):
        self.assertEqual(problems(0x1005), ["starts with padding or zero fill"])
        self.assertEqual(problems(0x1017), ["starts with padding or zero fill"])
        self.assertEqual(problems(0x1019), ["no instruction decodes here"])

    def test_outside_code(self):
        self.assertEqual(problems(0x2004), ["outside executable code (DATA)"])
        self.assertEqual(problems(0x5000), ["outside executable code"])

    def test_string_run_in_an_executable_section(self):
        self.assertEqual(problems(0x3002, observed=True), ["inside the string at 0x00003000 (13 bytes)"])
        # Without a data map an observed target is kept; an unobserved one still needs a prologue.
        self.assertEqual(problems(0x3002, observed=True, data_runs=()), [])
        self.assertEqual(len(problems(0x3002, data_runs=())), 1)

    def test_run_prints_problems_and_exits_1(self):
        out = []
        self.assertEqual(seedcheck.run(SECS, FUNCS, [0x1000, 0x100C], out.append, data_runs=STRINGS), 1)
        self.assertEqual(out[2], "PROBLEM 0x0000100C: inside the instruction at 0x0000100B (mov eax, 0x12345678)")
        out.clear()
        self.assertEqual(seedcheck.run(SECS, FUNCS, [0x1000], out.append), 0)
        self.assertEqual(len(out), 1)
        self.assertTrue(out[0].startswith("0x1000: prev="), out[0])


class Pairing(unittest.TestCase):
    def _files(self, d, xbe_bytes, summary):
        xbe = os.path.join(d, "default.xbe")
        with open(xbe, "wb") as f:
            f.write(xbe_bytes)
        fjson = os.path.join(d, "functions.json")
        with open(fjson, "w") as f:
            json.dump([], f)
        if summary is not None:
            with open(os.path.join(d, "summary.json"), "w") as f:
                json.dump(summary, f)
        return xbe, fjson

    def test_matching_digest(self):
        with tempfile.TemporaryDirectory() as d:
            xbe, fjson = self._files(d, b"XBEH a", {"binary_sha1": hashlib.sha1(b"XBEH a").hexdigest()})
            self.assertIsNone(seedcheck.pairing_problem(xbe, fjson))

    def test_other_xbe_is_refused(self):
        with tempfile.TemporaryDirectory() as d:
            xbe, fjson = self._files(d, b"XBEH a", {"binary_sha1": hashlib.sha1(b"XBEH b").hexdigest()})
            self.assertIn("another XBE", seedcheck.pairing_problem(xbe, fjson))

    def test_no_recorded_digest_is_refused(self):
        with tempfile.TemporaryDirectory() as d:
            xbe, fjson = self._files(d, b"XBEH a", {"binary": "default.xbe"})
            self.assertIn("re-run tools.disasm", seedcheck.pairing_problem(xbe, fjson))
            os.remove(os.path.join(d, "summary.json"))
            self.assertIn("re-run tools.disasm", seedcheck.pairing_problem(xbe, fjson))


if __name__ == "__main__":
    unittest.main()
