# SPDX-License-Identifier: MIT
"""Guards of the called-start claim (FunctionDetector._claim_called_starts, DisasmEngine.claim_code).

- _final_decode terminates when its sorted address list holds an address no longer decoded (a claim deletes
  instructions while ownership checks still run).
- A claimed dispatch's table stops at a real function's start: an in-section dword there is that function's code.
- A claim that changes nothing is no round; rejected targets are not tried again; running out of rounds leaves the
  functions built from the final stream, with their count.
- A target inside another real function's body is not claimed (it would split that function).
- A body decoded out of data does not vouch for itself: its call to its own start is no real caller.
"""
import os
import signal
import sys

import pytest

sys.path.insert(0, os.path.join(os.path.dirname(__file__), "..", ".."))
sys.path.insert(0, os.path.dirname(__file__))

import test_call_target_over_data_decode as fx  # noqa: E402
from tools.disasm.engine import DisasmEngine  # noqa: E402
from tools.disasm.functions import Function, FunctionDetector  # noqa: E402
from tools.disasm.labels import LabelManager  # noqa: E402
from tools.disasm.xrefs import XRefTracker  # noqa: E402


class _Timeout(Exception):
    pass


@pytest.fixture
def two_seconds():
    def boom(*_):
        raise _Timeout()
    old = signal.signal(signal.SIGALRM, boom)
    signal.alarm(2)
    yield
    signal.alarm(0)
    signal.signal(signal.SIGALRM, old)


def swept(code, data=None):
    img = fx.image(code + b"\xcc" * (fx.SIZE - len(code)), data or bytes(fx.SIZE))
    engine = DisasmEngine(img)
    engine.linear_sweep(img.sections[0])
    engine.resync_jump_tables()
    return img, engine


def detector(img, engine, functions):
    det = FunctionDetector(engine, img, XRefTracker(), LabelManager())
    for f in functions:
        det.functions[f.start] = f
    return det


def test_final_decode_skips_a_stale_address(two_seconds):
    img, engine = swept(b"\x90\x90\x90\xc3")              # nop; nop; nop; ret
    det = detector(img, engine, [])
    decoded = sorted(engine.instructions)
    del engine.instructions[fx.TEXT + 1]                  # deleted after the list was made
    got = det._final_decode(fx.TEXT, fx.TEXT + 4, decoded)
    assert got == {fx.TEXT, fx.TEXT + 2, fx.TEXT + 3}


def test_a_table_stops_at_a_real_functions_start():
    det, engine, at = fx.detect(f_after_table=True)
    f = at["f"]
    assert at["t"] in det.functions
    assert engine.jump_tables.get(at["jt_t"]) == at["jt_t"] + 24      # six entries, not F's first dword
    assert f in det.functions and f in engine.instructions
    assert engine.instructions[f].mnemonic == "push"


def test_a_claim_that_changes_nothing_is_no_round(monkeypatch):
    calls = []

    def nothing(self, entry, may_discard, **_kw):
        calls.append(entry)
        return set()                                      # the entry does not decode (a ret imm16 cut by the
                                                          # section end): nothing claimed, nothing changed

    monkeypatch.setattr(DisasmEngine, "claim_code", nothing)
    det, _engine, at = fx.detect()
    assert calls == [at["t"]]                             # tried once, then remembered as rejected
    assert at["t"] not in det.functions


def test_running_out_of_rounds_keeps_a_consistent_state(monkeypatch):
    monkeypatch.setattr(FunctionDetector, "_claim_called_starts", lambda self, sections: [0x12345])
    code, data, _at = fx.build()
    img = fx.image(code, data)
    engine = DisasmEngine(img)
    engine.linear_sweep(img.sections[0])
    engine.resync_jump_tables()
    det = FunctionDetector(engine, img, XRefTracker(), LabelManager())
    count = det.detect_all([img.sections[0]])
    assert det.functions and count == len(det.functions)


def test_a_target_inside_another_real_functions_body_is_not_claimed():
    # R calls a label inside F (F's own `ja` target); an obsolete decode starting inside F's mov covers that label.
    r_at, f_at = fx.TEXT, fx.TEXT + 0x20
    # F: cmp eax, 1 ; ja +6 ; mov eax, 0x05000001 ; ret ; xor eax, eax ; ret
    fn = b"\x83\xf8\x01" + b"\x77\x06" + b"\xb8\x01\x00\x00\x05\xc3" + b"\x33\xc0\xc3"
    target = f_at + 11
    r = b"\x55\x8b\xec" + b"\xe8" + fx.rel32(r_at + 3, target) + b"\x5d\xc3"
    img, engine = swept(r + b"\xcc" * (0x20 - len(r)) + fn)
    cs = next(engine._cs.disasm(img.read_bytes_at_va(f_at + 9, 5), f_at + 9))   # add eax, imm32: over the label
    engine.instructions[f_at + 9] = engine._classify_instruction(cs)
    engine._sorted_addrs = None
    assert engine.instruction_covering(target) is not None
    det = detector(img, engine, [Function(r_at, r_at + len(r), "r", detection_method="prologue"),
                                 Function(f_at, f_at + len(fn), "f", detection_method="prologue")])
    assert det._claim_called_starts([img.sections[0]]) == []
    assert f_at + 9 in engine.instructions                # nothing discarded


def test_a_body_decoded_out_of_data_does_not_vouch_for_itself():
    # G calls its own start and T; nothing else calls G. T sits behind a byte that, decoded, covers it.
    g_at = fx.TEXT
    t_at = fx.TEXT + 0x20
    g = b"\xe8" + fx.rel32(g_at, g_at) + b"\xe8" + fx.rel32(g_at + 5, t_at) + b"\xc3"
    pad = b"\x90" * (0x20 - len(g) - 1) + b"\x05"          # 05: add eax, imm32 over T's first bytes
    t = b"\x33\xc0\xc3" + b"\x90\x90"
    img, engine = swept(g + pad + t)
    assert engine.instruction_covering(t_at) is not None
    det = detector(img, engine, [Function(g_at, g_at + len(g), "g", detection_method="call_target")])
    assert det._claim_called_starts([img.sections[0]]) == []
