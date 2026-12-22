#!/usr/bin/env bash
# SPDX-License-Identifier: MIT
# Prints the digest of what one game's full lift is made from: its seed_functions.json and lift.env (games/<id>/), the
# lifter's Python tools (not their tests) and its runtime templates (the register model). engine/tools/regen.sh writes it
# to <gen>/.lift_stamp after a full lift; tools/build_release.sh lifts again when it differs. hooks.c is left out: its
# body edits need no lift (a hook added or removed shows as a link error; LIFT_ONLY=1 regen.sh redoes the lift step).
#
#   engine/tools/lift_stamp.sh <game id>
set -euo pipefail
[ $# -eq 1 ] || { echo "usage: $0 <game id>" >&2; exit 2; }
ENGINE="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
cd "$ENGINE/.."
for f in "games/$1/seed_functions.json" "games/$1/lift.env"; do [ -f "$f" ] || { echo "lift_stamp: no $f" >&2; exit 1; }; done
{
  printf '%s\0' "games/$1/seed_functions.json" "games/$1/lift.env"
  find engine/xboxrecomp/tools \( -name output -o -name __pycache__ -o -name tests -o -name conformance \) -prune -o \
       -type f -name '*.py' ! -name 'test_*' -print0 | LC_ALL=C sort -z
  find engine/xboxrecomp/templates/runtime -type f -print0 | LC_ALL=C sort -z
} | xargs -0 shasum -a 256 | shasum -a 256 | cut -d' ' -f1
