# SPDX-License-Identifier: MIT
# Copyright (c) 2026 sanyokkua and contributors
"""Tests of when tools/build_release.sh lifts a game again: after a lift that is not complete, and after an edit of
the game's seeds or lift.env or of the lifter (engine/tools/lift_stamp.sh, written by engine/tools/regen.sh). A hooks.c
edit needs no full lift. The lifter, stubcheck and cmake are faked; the scripts are the repo's own.
Run: /usr/bin/python3 -IB -m unittest discover -s tests -p 'test_*.py'
"""
import os
import shutil
import stat
import subprocess
import tempfile
import unittest

REPO = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..")
SCRIPTS = ("tools/build_release.sh", "engine/tools/regen.sh", "engine/tools/lift_stamp.sh")
# The fake python: logs each tool it is asked to run; tools.recomp writes the lift (headers, dispatch file last).
FAKE_PY = r'''#!/bin/bash
echo "${2:-$1}" >> "$CALLS"
if [ "$2" = tools.recomp ]; then
  while [ $# -gt 0 ]; do [ "$1" = --gen-dir ] && gen="$2"; shift; done
  cp "$FAKE_TPL"/recomp_types.h "$FAKE_TPL"/recomp_cpu.h "$gen"/ && echo x > "$gen/recomp_dispatch.c"
fi
'''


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
                          ("engine/xboxrecomp/tools/recomp/test_translator.py", "a test"),
                          ("games/g1/game.cmake", ""), ("games/g1/seed_functions.json", "[]"),
                          ("games/g1/hooks.c", "hooks"), ("games/g1/lift.env", 'GAME_NAME="G"\nMMIO_SECTIONS=""\n'),
                          ("default.xbe", "xbe"), (".venv/bin/python3", FAKE_PY), (".venv/bin/cmake", "#!/bin/bash\n")):
            self.write(rel, text)
        for rel in (".venv/bin/python3", ".venv/bin/cmake"):
            os.chmod(os.path.join(self.root, rel), stat.S_IRWXU)
        self.calls = os.path.join(self.root, "calls")

    def write(self, rel, text):
        path = os.path.join(self.root, rel)
        os.makedirs(os.path.dirname(path), exist_ok=True)
        with open(path, "w") as f:
            f.write(text)

    def build(self, xbe=True):
        env = dict(os.environ, CALLS=self.calls, FAKE_TPL=os.path.join(self.root, "engine/xboxrecomp/templates/runtime"))
        env.pop("GAME_XBE", None)
        if xbe:
            env["GAME_XBE"] = os.path.join(self.root, "default.xbe")
        r = subprocess.run(["/bin/bash", os.path.join(self.root, "tools/build_release.sh"), "g1"], env=env,
                           capture_output=True, text=True)
        lifted = False
        if os.path.exists(self.calls):
            with open(self.calls) as f:
                lifted = "tools.recomp" in f.read().split()
            os.remove(self.calls)
        return r.returncode, lifted, r.stderr

    def test_a_lift_is_made_once_and_again_after_a_seed_lift_env_or_lifter_edit(self):
        self.assertEqual(self.build()[:2], (0, True))
        self.assertEqual(self.build()[:2], (0, False))
        for rel in ("games/g1/seed_functions.json", "games/g1/lift.env", "engine/xboxrecomp/tools/recomp/translator.py"):
            with open(os.path.join(self.root, rel), "a") as f:
                f.write("\n# edited\n")
            self.assertEqual(self.build()[:2], (0, True), rel)
            self.assertEqual(self.build()[:2], (0, False), rel)

    def test_a_hooks_or_lifter_test_edit_needs_no_full_lift(self):
        self.build()
        for rel in ("games/g1/hooks.c", "engine/xboxrecomp/tools/recomp/test_translator.py"):
            self.write(rel, "edited")
            self.assertEqual(self.build()[:2], (0, False), rel)

    def test_a_stale_lift_without_the_game_xbe_is_an_error_that_says_so(self):
        self.build()
        self.write("games/g1/seed_functions.json", "[1]")
        code, lifted, err = self.build(xbe=False)
        self.assertEqual((code, lifted), (1, False))
        self.assertIn("set GAME_XBE", err)

    def test_a_lift_stopped_half_way_is_made_again(self):
        self.build()
        os.remove(os.path.join(self.root, "build/gen/g1/recomp_dispatch.c"))
        self.assertEqual(self.build()[:2], (0, True))


if __name__ == "__main__":
    unittest.main()
