# SPDX-License-Identifier: MIT
# Copyright (c) 2026 sanyokkua and contributors
"""Tests of when tools/build_release.sh lifts a game again (engine/tools/lift_stamp.py, written by
engine/tools/regen.sh): after a lift that is not complete; after an edit of the game's seeds, lift.env or hook
declarations, of the lifter or its data files, of the toolkit chosen with XBOXRECOMP_DIR, or of the XBE. A hooks.c
body edit needs no lift. A lift whose inputs changed while it ran gets no stamp. Lifts and builds of one gen folder
take turns (engine/tools/lift_lock.sh). make_dmg.sh refuses a stale lift. The lifter, stubcheck and cmake are faked;
the scripts are the repo's own.
Run: /usr/bin/python3 -IB -m unittest discover -s tests -p 'test_*.py'
"""
import os
import shutil
import stat
import subprocess
import tempfile
import time
import unittest

REPO = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..")
SCRIPTS = ("tools/build_release.sh", "tools/make_dmg.sh", "engine/tools/regen.sh", "engine/tools/lift_stamp.py",
           "engine/tools/lift_lock.sh", "engine/xboxrecomp/tools/recomp/manual_scan.py")
# The fake python: logs each tool it is asked to run; tools.recomp writes the lift (headers, dispatch file last), and
# with EDIT_DURING_LIFT set it edits that file first (an editor saving while the lift runs).
FAKE_PY = r'''#!/bin/bash
echo "${2:-$1}" >> "$CALLS"
if [ "$2" = tools.recomp ]; then
  [ -z "${EDIT_DURING_LIFT:-}" ] || echo "edited" >> "$EDIT_DURING_LIFT"
  sleep "${LIFT_SECONDS:-0}"
  while [ $# -gt 0 ]; do [ "$1" = --gen-dir ] && gen="$2"; [ "$1" = --game-name ] && echo "$2" > "$CALLS.name"; shift; done
  cp "$FAKE_TPL"/recomp_types.h "$FAKE_TPL"/recomp_cpu.h "$gen"/ && echo x > "$gen/recomp_dispatch.c"
fi
'''
HOOKS = "void sub_00011000(void)\n{\n    sub_00012000();\n}\n"


class Relift(unittest.TestCase):
    def setUp(self):
        tmp = tempfile.TemporaryDirectory()
        self.addCleanup(tmp.cleanup)
        self.root = tmp.name
        for rel in SCRIPTS:
            os.makedirs(os.path.join(self.root, os.path.dirname(rel)), exist_ok=True)
            shutil.copy2(os.path.join(REPO, rel), os.path.join(self.root, rel))
        for rel, text in (("engine/xboxrecomp/templates/runtime/recomp_types.h", "types"),
                          ("engine/xboxrecomp/templates/runtime/recomp_cpu.h", "cpu"),
                          ("engine/xboxrecomp/tools/recomp/translator.py", "lifter"),
                          ("engine/xboxrecomp/tools/recomp/data/win32_api_names.txt", "CreateFileA"),
                          ("engine/xboxrecomp/tools/recomp/test_translator.py", "a test"),
                          ("engine/xboxrecomp/tools/README.md", "docs"),
                          ("games/g1/game.cmake", ""), ("games/g1/seed_functions.json", "[]"),
                          ("games/g1/hooks.c", HOOKS), ("games/g1/lift.env", 'GAME_NAME="G"\nMMIO_SECTIONS=""\n'),
                          ("default.xbe", "xbe"), (".venv/bin/python3", FAKE_PY), (".venv/bin/cmake", "#!/bin/bash\n")):
            self.write(rel, text)
        for rel in (".venv/bin/python3", ".venv/bin/cmake"):
            os.chmod(os.path.join(self.root, rel), stat.S_IRWXU)
        self.calls = os.path.join(self.root, "calls")
        self.gen = os.path.join(self.root, "build/gen/g1")

    def write(self, rel, text):
        path = os.path.join(self.root, rel)
        os.makedirs(os.path.dirname(path), exist_ok=True)
        with open(path, "w") as f:
            f.write(text)

    def append(self, rel, text="\n# edited\n"):
        with open(os.path.join(self.root, rel), "a") as f:
            f.write(text)

    def env(self, xbe=True, **extra):
        env = dict(os.environ, CALLS=self.calls, FAKE_TPL=os.path.join(self.root, "engine/xboxrecomp/templates/runtime"))
        for k in ("GAME_XBE", "XBOXRECOMP_DIR", "LIFT_LOCK_HELD"):
            env.pop(k, None)
        if xbe:
            env["GAME_XBE"] = os.path.join(self.root, "default.xbe")
        env.update(extra)
        return env

    def build(self, xbe=True, **extra):
        r = subprocess.run(["/bin/bash", os.path.join(self.root, "tools/build_release.sh"), "g1"],
                           env=self.env(xbe, **extra), capture_output=True, text=True)
        lifted = False
        if os.path.exists(self.calls):
            with open(self.calls) as f:
                lifted = "tools.recomp" in f.read().split()
            os.remove(self.calls)
        return r.returncode, lifted, r.stderr

    def test_a_lift_is_made_once_and_again_after_any_lift_input_changes(self):
        self.assertEqual(self.build()[:2], (0, True))
        self.assertEqual(self.build()[:2], (0, False))
        for rel, text in (("games/g1/seed_functions.json", None), ("games/g1/lift.env", None),
                          ("engine/xboxrecomp/tools/recomp/translator.py", None),
                          ("engine/xboxrecomp/tools/recomp/data/win32_api_names.txt", "\nCreateFileW\n"),
                          ("engine/xboxrecomp/templates/runtime/recomp_cpu.h", None),
                          ("games/g1/hooks.c", "void sub_00013000(void) { }\n"),          # a new hook
                          ("games/g1/hooks.c", "extern void sub_00014000_gen(void);\n"),   # a new wrapper
                          ("games/g1/icall_caller_pop.json", '{"xbe_sha1": "00", "sites": []}\n'),  # S2's list
                          ("default.xbe", None)):
            self.append(rel, text or "\n# edited\n")
            self.assertEqual(self.build()[:2], (0, True), rel)
            self.assertEqual(self.build()[:2], (0, False), rel)

    def test_the_lifters_switches_and_its_default_feedback_file_are_lift_inputs(self):
        self.assertEqual(self.build()[:2], (0, True))
        for name in ("RECOMP_LEAF_LOCALS", "RECOMP_X87_LOCALS", "RECOMP_REG_LOCALS"):
            self.assertEqual(self.build(**{name: "1"})[:2], (0, False), name)     # its default
            self.assertEqual(self.build(**{name: "0"})[:2], (0, True), name)
            self.assertEqual(self.build(**{name: "0"})[:2], (0, False), name)
            self.assertEqual(self.build()[:2], (0, True), name)
        self.write("engine/xboxrecomp/tools/recomp/output/summary.json", "{}")    # the lift's own output: not an input
        self.assertEqual(self.build()[:2], (0, False))
        self.write("engine/xboxrecomp/tools/recomp/output/icall_sites.json", "{}")   # recomp reads it by default
        self.assertEqual(self.build()[:2], (0, True))
        self.append("engine/xboxrecomp/tools/recomp/output/icall_sites.json")
        self.assertEqual(self.build()[:2], (0, True))

    def test_a_hook_body_docs_or_lifter_test_edit_needs_no_lift(self):
        self.build()
        self.write("games/g1/hooks.c", HOOKS.replace("    sub_00012000();\n", "    sub_00012000();  /* x */\n    eax = 1;\n"))
        self.append("engine/xboxrecomp/tools/recomp/test_translator.py")
        self.append("engine/xboxrecomp/tools/README.md")
        self.assertEqual(self.build()[:2], (0, False))

    def test_another_toolkit_is_another_lift(self):
        self.build()
        other = os.path.join(self.root, "other-tk")
        shutil.copytree(os.path.join(self.root, "engine/xboxrecomp"), other)
        self.assertEqual(self.build(XBOXRECOMP_DIR=other)[:2], (0, False))    # the same files: the same lift
        with open(os.path.join(other, "tools/recomp/translator.py"), "a") as f:
            f.write("# other\n")
        self.assertEqual(self.build(XBOXRECOMP_DIR=other)[:2], (0, True))
        self.assertEqual(self.build()[:2], (0, True))                         # back to the tree's own toolkit

    def test_a_stale_lift_without_the_game_xbe_is_an_error_that_says_so(self):
        self.build()
        self.assertEqual(self.build(xbe=False)[:2], (0, False))               # the XBE is not checked without it
        self.write("games/g1/seed_functions.json", "[1]")
        code, lifted, err = self.build(xbe=False)
        self.assertEqual((code, lifted), (1, False))
        self.assertIn("set GAME_XBE", err)

    def test_a_lift_stopped_half_way_is_made_again(self):
        self.build()
        os.remove(os.path.join(self.gen, "recomp_dispatch.c"))
        self.assertEqual(self.build()[:2], (0, True))

    def test_inputs_edited_during_the_lift_leave_no_stamp(self):
        self.build()
        self.append("games/g1/seed_functions.json")
        code, lifted, err = self.build(EDIT_DURING_LIFT=os.path.join(self.root, "games/g1/seed_functions.json"))
        self.assertEqual((code, lifted), (1, True))
        self.assertIn("changed while", err)
        self.assertFalse(os.path.exists(os.path.join(self.gen, ".lift_stamp")))
        self.assertEqual(self.build()[:2], (0, True))                         # the next build lifts them

    def test_a_held_lock_is_waited_for_and_a_dead_ones_is_taken(self):
        self.build()
        lock = os.path.join(self.gen, ".lift.lock")
        holder = subprocess.Popen(["/bin/sleep", "3"])
        self.addCleanup(holder.kill)
        os.mkdir(lock)
        self.write(os.path.relpath(os.path.join(lock, "pid"), self.root), str(holder.pid))
        t0 = time.monotonic()
        threading_free = subprocess.Popen(["/bin/bash", "-c", "sleep 1.5; rm -rf '%s'" % lock])
        code, _, err = self.build()
        threading_free.wait()
        self.assertEqual(code, 0, err)
        self.assertGreaterEqual(time.monotonic() - t0, 1.4)
        self.assertIn("waiting", err)
        holder.kill(); holder.wait()
        os.mkdir(lock)                                                         # a lock left by a process that died
        self.write(os.path.relpath(os.path.join(lock, "pid"), self.root), str(holder.pid))
        t0 = time.monotonic()
        self.assertEqual(self.build()[0], 0)
        self.assertLess(time.monotonic() - t0, 5)
        self.assertFalse(os.path.exists(lock))

    def test_regen_reads_lift_env_once_it_holds_the_lock(self):
        self.build()
        lock = os.path.join(self.gen, ".lift.lock")
        os.mkdir(lock)
        self.write(os.path.relpath(os.path.join(lock, "pid"), self.root), str(os.getpid()))   # a live holder
        regen = subprocess.Popen(["/bin/bash", os.path.join(self.root, "engine/tools/regen.sh"), "g1"],
                                 env=self.env(RECOMP_GEN_DIR=self.gen, PYTHON=os.path.join(self.root, ".venv/bin/python3")),
                                 stdout=subprocess.PIPE, stderr=subprocess.PIPE, text=True)
        time.sleep(1.5)                                                        # regen waits for the lock
        self.write("games/g1/lift.env", 'GAME_NAME="G2"\nMMIO_SECTIONS=""\n')   # the holder's last edit
        shutil.rmtree(lock)
        out, err = regen.communicate(timeout=60)
        self.assertEqual(regen.returncode, 0, err)
        with open(self.calls + ".name") as f:
            self.assertEqual(f.read().strip(), "G2")
        os.remove(self.calls)
        self.assertEqual(self.build()[:2], (0, False))                         # its stamp is that lift.env's

    def test_make_dmg_refuses_a_stale_lift(self):
        self.build()
        for rel, text in (("VERSION", "1.0\n"), ("installer/installer.json", '{"title": "T", "version": "1.0"}'),
                          ("games/g1/game.json", '{"id": "g1", "ready": true}'), ("build/deps/lib/libSDL3.0.dylib", "")):
            self.write(rel, text)
        subprocess.run(["git", "init", "-q", self.root], check=True)
        subprocess.run(["git", "-C", self.root, "add", "-A"], check=True)
        subprocess.run(["git", "-C", self.root, "-c", "user.name=t", "-c", "user.email=t@t", "commit", "-qm", "t"],
                       check=True)

        def dmg():
            return subprocess.run(["/bin/bash", os.path.join(self.root, "tools/make_dmg.sh"), "disc"],
                                  env=self.env(xbe=False, PATH="/usr/bin:/bin"), capture_output=True, text=True)
        self.append("games/g1/seed_functions.json")
        subprocess.run(["git", "-C", self.root, "-c", "user.name=t", "-c", "user.email=t@t", "commit", "-qam", "t"],
                       check=True)
        r = dmg()
        self.assertEqual(r.returncode, 1, r.stdout + r.stderr)
        self.assertIn("lift of g1 is older than its inputs", r.stdout + r.stderr)
        r = subprocess.run(["/bin/bash", os.path.join(self.root, "tools/make_dmg.sh"), "disc"],
                           env=self.env(xbe=False, PATH="/usr/bin:/bin", XBOXRECOMP_DIR=self.root),
                           capture_output=True, text=True)
        self.assertEqual(r.returncode, 1)
        self.assertIn("XBOXRECOMP_DIR", r.stdout + r.stderr)      # a kit is packed from the vendored toolkit only


if __name__ == "__main__":
    unittest.main()
