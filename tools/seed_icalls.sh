#!/bin/bash
# SPDX-License-Identifier: MIT
# tools/seed_icalls.sh <game id> <run.log>...: add every "[ICALL] Failed to resolve VA" target of the given runs to
# games/<id>/seed_functions.json as an observed seed (a run called it), after tools/seedcheck.py shows each one.
# Review the seedcheck lines, and drop a seed that lands inside an instruction: that is a wild pointer, not a function.
# Env: GAME_XBE (for seedcheck), PYTHON (default .venv/bin/python3), SEEDS (another seeds file),
# SEED_ICALLS_NO_CHECK=1 (skip seedcheck). From the HP4 GoF port (06f52a5).
set -euo pipefail
ROOT="$(cd "$(dirname "$0")/.." && pwd)"
[ $# -ge 2 ] || { sed -n '3,7p' "$0" | sed 's/^# \{0,1\}//'; exit 2; }
ID="$1"; shift
PY="${PYTHON:-$ROOT/.venv/bin/python3}"
SEEDS="${SEEDS:-$ROOT/games/$ID/seed_functions.json}"
vas=$(grep -ho 'Failed to resolve VA 0x[0-9A-Fa-f]*' "$@" | awk '{print $5}' | sort -u || true)
[ -n "$vas" ] || { echo "no unresolved ICALL targets"; exit 0; }
# shellcheck disable=SC2086
[ "${SEED_ICALLS_NO_CHECK:-0}" = "1" ] || "$PY" -I "$ROOT/tools/seedcheck.py" $vas
# shellcheck disable=SC2086
"$PY" -I - "$SEEDS" $vas <<'PY'
import json, sys
p = sys.argv[1]
with open(p) as f:
    s = json.load(f)
have = {int(e["start"], 16) if isinstance(e, dict) else e for e in s}
for v in sys.argv[2:]:
    va = int(v, 16)
    if va not in have:
        s.append({"start": "0x%08X" % va, "observed": True, "note": "observed at runtime: unresolved ICALL"})
        have.add(va)
        print("seeded", v)
with open(p, "w") as f:
    json.dump(s, f, indent=1)
    f.write("\n")
PY
