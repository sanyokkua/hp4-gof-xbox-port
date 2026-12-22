# SPDX-License-Identifier: MIT
"""A jcc into the interior of another function becomes an alias entry.

The tail-jump pass makes an alias for a jmp that lands inside another body; a jcc there was skipped as "handled
above", so the translator lifted it as a call to a stub that pops the stdcall bytes and returns without running the
shared tail. HP4 GoF (f2c756b): a seed on sub_0008FFD0's loop head split it at 0x8FFF0, and its `je 0x90013` skipped
the epilogue's four pops (esi came back as 1). The alias keeps the body's end (it cannot clamp a body). A jcc is a
branch, so _build_alias_entries keeps such an alias even where the target reads flags first.
"""
import os
import sys
import unittest

sys.path.insert(0, os.path.join(os.path.dirname(__file__), "..", ".."))

from tools.disasm.functions import FunctionDetector  # noqa: E402

SEC_LO, SEC_HI = 0x1000, 0x1100


class _Insn:
    def __init__(self, addr, ret=False, jcc=None):
        self.address = addr
        self.end_address = addr + 4
        self.is_ret = ret
        self.is_jump = False
        self.is_cond_jump = jcc is not None
        self.is_branch = jcc is not None
        self.jump_target = jcc


class _Section:
    name = "TEXT"
    virtual_addr = SEC_LO
    virtual_size = SEC_HI - SEC_LO
    executable = True


class _Image:
    def get_section_at_va(self, addr):
        return _Section() if SEC_LO <= addr < SEC_HI else None


class _Engine:
    def __init__(self, insns, covered=()):
        self.instructions = {i.address: i for i in insns}
        self._covered = set(covered)

    def instruction_covering(self, addr):
        return object() if addr in self._covered else None

    def probes_as_returning_body(self, addr, max_insns=256):
        return False

    def probes_as_vcall_thunk(self, addr):
        return False

    def block_tail_jump(self, addr):
        return None


def _code(lo, hi, jccs):
    return [_Insn(a, jcc=jccs.get(a)) for a in range(lo, hi, 4)]


def _aliases(insns, bodies, covered=()):
    det = FunctionDetector.__new__(FunctionDetector)
    det.engine = _Engine(insns, covered)
    det.image = _Image()
    bodies = sorted(bodies)
    det.functions = {b[0]: b for b in bodies}     # stands in for Function objects: only membership is read
    det._candidates = {}
    det._alias_entries = {}
    det._pass_cond_branch_orphans(bodies, [b[0] for b in bodies])
    return det._alias_entries


class CondBranchAliasTest(unittest.TestCase):
    def test_jcc_into_another_body_is_an_alias_to_its_end(self):
        # A = 0x1000..0x1020 branches into B = 0x1020..0x1060 past B's start.
        insns = _code(0x1000, 0x1060, jccs={0x1008: 0x1040})
        self.assertEqual(_aliases(insns, [(0x1000, 0x1020), (0x1020, 0x1060)]), {0x1040: 0x1060})

    def test_jcc_inside_its_own_body_is_not_an_alias(self):
        insns = _code(0x1000, 0x1060, jccs={0x1008: 0x1018})
        self.assertEqual(_aliases(insns, [(0x1000, 0x1020), (0x1020, 0x1060)]), {})

    def test_jcc_to_an_undecoded_address_is_not_an_alias(self):
        insns = _code(0x1000, 0x1060, jccs={0x1008: 0x1042})
        self.assertEqual(_aliases(insns, [(0x1000, 0x1020), (0x1020, 0x1060)]), {})

    def test_jcc_to_another_function_start_is_not_an_alias(self):
        insns = _code(0x1000, 0x1060, jccs={0x1008: 0x1020})
        self.assertEqual(_aliases(insns, [(0x1000, 0x1020), (0x1020, 0x1060)]), {})

    def test_jcc_decoded_inside_another_instruction_is_not_an_alias(self):
        # HP1 0x2EC01: `loop 0x2EC6E`, an out-of-phase decode one byte into `mov al, [0x356BE2]` at 0x2EC00,
        # made a dead alias sub_0002EC6E.
        insns = _code(0x1000, 0x1060, jccs={0x1008: 0x1040})
        self.assertEqual(_aliases(insns, [(0x1000, 0x1020), (0x1020, 0x1060)], covered={0x1008}), {})


if __name__ == "__main__":
    unittest.main()
