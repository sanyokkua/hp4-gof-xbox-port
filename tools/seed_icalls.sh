#!/bin/bash
# tools/seed_icalls.sh <run.log>...: add every "[ICALL] Failed to resolve VA" target of the given runs to
# engine/config/seed_functions.json as an observed seed (a run called it), after tools/seedcheck.py shows it.
# Review the seedcheck lines: a target inside an instruction is a wild pointer, not a function.
set -euo pipefail
ROOT="$(cd "$(dirname "$0")/.." && pwd)"
vas=$(grep -ho 'Failed to resolve VA 0x[0-9A-F]*' "$@" | awk '{print $5}' | sort -u)
[ -n "$vas" ] || { echo "no unresolved ICALL targets"; exit 0; }
"$ROOT/.venv/bin/python" -I "$ROOT/tools/seedcheck.py" $vas
"$ROOT/.venv/bin/python" -I - "$ROOT/engine/config/seed_functions.json" $vas <<'PY'
import json, sys
p = sys.argv[1]; s = json.load(open(p)); have = {int(e["start"], 16) for e in s}
for v in sys.argv[2:]:
    va = int(v, 16)
    if va not in have:
        s.append({"start": "0x%08X" % va, "observed": True, "note": "observed at runtime: unresolved ICALL"}); print("seeded", v)
json.dump(s, open(p, "w"), indent=1)
PY
