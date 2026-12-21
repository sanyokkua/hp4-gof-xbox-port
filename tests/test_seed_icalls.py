# SPDX-License-Identifier: MIT
"""Tests of tools/seed_icalls.sh: every "[ICALL] Failed to resolve VA" target of the given run logs goes into the
seeds file once, marked "observed" (tools.disasm then keeps it even inside an instruction the sweep decoded).
The seedcheck step needs the game's XBE and is skipped here (SEED_ICALLS_NO_CHECK=1).
Run: python3 -IB -m unittest discover -s tests -p 'test_seed_icalls.py'
"""
import json
import os
import subprocess
import sys
import tempfile
import unittest

SCRIPT = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "tools", "seed_icalls.sh")


class SeedIcalls(unittest.TestCase):
    def _run(self, seeds, *logs):
        with tempfile.TemporaryDirectory() as d:
            seeds_path, paths = os.path.join(d, "seed_functions.json"), []
            with open(seeds_path, "w") as f:
                json.dump(seeds, f)
            for i, text in enumerate(logs):
                paths.append(os.path.join(d, f"run{i}.log"))
                with open(paths[-1], "w") as f:
                    f.write(text)
            env = dict(os.environ, SEEDS=seeds_path, SEED_ICALLS_NO_CHECK="1", PYTHON=sys.executable)
            r = subprocess.run(["bash", SCRIPT, "hp1", *paths], capture_output=True, text=True, env=env)
            with open(seeds_path) as f:
                return r, json.load(f)

    def test_unresolved_targets_become_observed_seeds_once(self):
        log1 = ("x\n[ICALL] Failed to resolve VA 0x001EE939 (total calls: 5, hit 1 of this site)\n"
                "[ICALL] Failed to resolve VA 0x00023BD0 (total calls: 6, hit 1 of this site)\n")
        log2 = "[ICALL] Failed to resolve VA 0x001EE939 (total calls: 9)\n"
        r, seeds = self._run([{"start": "0x00023BD0", "note": "by hand"}], log1, log2)
        self.assertEqual(r.returncode, 0, r.stderr)
        self.assertEqual(seeds, [{"start": "0x00023BD0", "note": "by hand"},
                                 {"start": "0x001EE939", "observed": True,
                                  "note": "observed at runtime: unresolved ICALL"}])

    def test_no_misses_leaves_the_file(self):
        r, seeds = self._run([{"start": "0x00010000"}], "nothing here\n")
        self.assertEqual(r.returncode, 0, r.stderr)
        self.assertIn("no unresolved ICALL targets", r.stdout)
        self.assertEqual(seeds, [{"start": "0x00010000"}])


if __name__ == "__main__":
    unittest.main()
