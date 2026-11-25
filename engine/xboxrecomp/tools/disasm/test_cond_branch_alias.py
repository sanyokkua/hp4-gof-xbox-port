"""A jcc into the interior of another function becomes an alias entry.

The tail-jump pass makes an alias for a jmp that lands inside another body; a
jcc there was skipped as "handled above", so the translator lifted it as a call
to a stub that pops the stdcall bytes and returns without running the shared
tail. GoF: a seed on sub_0008FFD0's loop head split it at 0x8FFF0, and its
`je 0x90013` skipped the epilogue's four pops (esi came back as 1).
"""
import os
import sys
import unittest

sys.path.insert(0, os.path.join(os.path.dirname(__file__), "..", ".."))

from tools.disasm.functions import FunctionDetector  # noqa: E402
from tools.disasm.test_alias_bounds import _Engine, _Image, _code  # noqa: E402


def _aliases(insns, bodies):
    det = FunctionDetector.__new__(FunctionDetector)
    det.engine = _Engine(insns)
    det.image = _Image()
    det.functions = {}
    det._candidates = {}
    det._alias_entries = {}
    det._pass_cond_branch_orphans(sorted(bodies), [b[0] for b in sorted(bodies)])
    return det._alias_entries


class CondBranchAliasTest(unittest.TestCase):
    def test_jcc_into_another_body_is_an_alias_to_its_end(self):
        # A = 0x1000..0x1020 branches into B = 0x1020..0x1060 past B's start.
        insns = _code(0x1000, 0x1060, rets={0x105C}, jccs={0x1008: 0x1040})
        self.assertEqual(_aliases(insns, [(0x1000, 0x1020), (0x1020, 0x1060)]),
                         {0x1040: 0x1060})

    def test_jcc_inside_its_own_body_is_not_an_alias(self):
        insns = _code(0x1000, 0x1060, rets={0x105C}, jccs={0x1008: 0x1018})
        self.assertEqual(_aliases(insns, [(0x1000, 0x1020), (0x1020, 0x1060)]), {})

    def test_jcc_to_an_undecoded_address_is_not_an_alias(self):
        insns = _code(0x1000, 0x1060, rets={0x105C}, jccs={0x1008: 0x1042})
        self.assertEqual(_aliases(insns, [(0x1000, 0x1020), (0x1020, 0x1060)]), {})


if __name__ == "__main__":
    unittest.main()
