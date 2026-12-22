# SPDX-License-Identifier: MIT
"""A skipped indirect call whose caller pops the arguments a few instructions later.

recomp_icall_skip_esp decides "the caller cleans up" only from `add esp, N` at the return address; otherwise it puts
esp back before the pushes (as a stdcall callee would have). HP4 GoF's movie player (`sub_001D4D95`, site 0x1D4DDB,
an unresolved timer callback):

    push edx; push [esi-8]; mov [esi+4], 1; call ecx; mov eax, [..]; add eax, [esi-4]; and [esi+4], 0; pop ecx; pop ecx

The cleanup is `pop ecx; pop ecx` three instructions after the return address, so the skip rewound over the two args
and the pops then took two more words: esp 8 bytes high, `pop esi` read a stack word, and a vtable became the clock
object. The runtime sees only guest bytes and cannot find that cleanup; the lifter sees the instructions. When the
first instruction after the call that touches esp pops (pop ecx run, or `add esp, N`) exactly the bytes pushed since
the last esp-touching instruction before it, the site passes `esp + 4` (pop only the return address) as the skip's
saved esp.
"""
import os
import re
import shutil
import subprocess
import tempfile

from tools.recomp.test_flag_sse_compare import translate
from tools.recomp.test_icall_guarded_runtime import _inline_function, _macro

GOF = ("52" "ff76f8" "c7460401000000" "ffd1" "8b06" "83660400" "59" "59" "8906" "c3")


def _site_saved_esp(code):
    m = re.search(r"RECOMP_ICALL_SAFE_AT\(_icall_target, (.*?), 0x[0-9A-F]+u\)", code)
    assert m, code
    return m.group(1)


def test_pop_cleanup_three_instructions_later_pops_only_the_return_address():
    assert _site_saved_esp(translate(bytes.fromhex(GOF))) == "(esp + 4u) /* the caller pops the arguments */"


def test_deferred_add_esp_cleanup():
    # push edx; push edx; call ecx; mov eax, [esi]; add esp, 8; ret
    code = translate(bytes.fromhex("52" "52" "ffd1" "8b06" "83c408" "c3"))
    assert _site_saved_esp(code).startswith("(esp + 4u)")


def test_stdcall_site_keeps_the_rewind():
    # push edx; call ecx; pop esi; ret  (pop esi restores a register, not an argument)
    assert _site_saved_esp(translate(bytes.fromhex("52" "ffd1" "5e" "c3"))) == "_icall_esp"


def test_pops_that_do_not_match_the_pushes_keep_the_rewind():
    # push edx; call ecx; pop ecx; pop ecx; ret
    assert _site_saved_esp(translate(bytes.fromhex("52" "ffd1" "59" "59" "c3"))) == "_icall_esp"
    # push edx; push edx; call ecx; add esp, 4; ret
    assert _site_saved_esp(translate(bytes.fromhex("52" "52" "ffd1" "83c404" "c3"))) == "_icall_esp"


def test_an_esp_read_before_the_cleanup_keeps_the_rewind():
    # push edx; call ecx; mov eax, [esp]; pop ecx; ret
    assert _site_saved_esp(translate(bytes.fromhex("52" "ffd1" "8b0424" "59" "c3"))) == "_icall_esp"


HARNESS = r"""
#include <stdint.h>
#include <stdio.h>
typedef void (*recomp_func_t)(void);
#define ICALL_TRACE_SIZE 16
volatile uint32_t g_icall_trace[ICALL_TRACE_SIZE], g_icall_trace_idx;
volatile uint64_t g_icall_count;
uint32_t g_xbox_code_lo = 0x00010000u, g_xbox_code_hi = 0x00020000u;
uint32_t g_esp, eax;
#define esp g_esp
#define RECOMP_ICALL_OBSERVE(va, flags) ((void)0)
#define RECOMP_ICALL_OBSERVE_SITE(site, va) ((void)0)
#define RECOMP_ABI_CALL(va, fn) (fn)()
recomp_func_t recomp_lookup_manual(uint32_t va) { (void)va; return 0; }
recomp_func_t recomp_lookup(uint32_t va) { (void)va; return 0; }
recomp_func_t recomp_lookup_kernel(uint32_t va) { (void)va; return 0; }
void recomp_icall_fail_log(uint32_t va) { (void)va; }
void recomp_icall_not_code_log(uint32_t va) { (void)va; }
static uint8_t g_mem[0x2000];
#define MEM8(a)  (*(uint8_t *)(g_mem + (a)))
#define MEM32(a) (*(uint32_t *)(g_mem + (a)))
#define RECOMP_ICALL_FAIL_SYNC() ((void)0)
@SKIP_ESP@
@IS_CODE@
@SAFE_AT@
int main(void) {
    uint32_t _icall_target = 0x00011300u;     /* unresolved */
    g_esp = 0x1000u;
    { uint32_t _icall_esp = g_esp;
      g_esp -= 8;                             /* two args */
      g_esp -= 4; MEM32(g_esp) = 0x0001000Du; /* return address: the mov after the call, not an add esp */
      RECOMP_ICALL_SAFE_AT(_icall_target, @SAVED@, 0x0001000Bu); }
    g_esp += 8;                               /* pop ecx; pop ecx */
    printf("%X\n", g_esp);
    return 0;
}
"""


def test_skipped_call_then_caller_pops_leaves_esp_where_it_started():
    cc = shutil.which("clang") or shutil.which("cc")
    if not cc:
        return
    saved = _site_saved_esp(translate(bytes.fromhex(GOF)))
    src = (HARNESS.replace("@IS_CODE@", _macro("RECOMP_ICALL_IS_CODE"))
           .replace("@SAFE_AT@", _macro("RECOMP_ICALL_SAFE_AT"))
           .replace("@SKIP_ESP@", _inline_function("recomp_icall_skip_esp"))
           .replace("@SAVED@", saved))
    with tempfile.TemporaryDirectory() as tmp:
        c_path, exe = os.path.join(tmp, "t.c"), os.path.join(tmp, "t")
        with open(c_path, "w") as fh:
            fh.write(src)
        r = subprocess.run([cc, "-w", c_path, "-o", exe], capture_output=True, text=True)
        assert r.returncode == 0, r.stderr[-2000:]
        out = subprocess.run([exe], check=True, capture_output=True, text=True).stdout.strip()
    assert out == "1000", out
