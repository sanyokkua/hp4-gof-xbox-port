#!/bin/bash
# Before a push or a release: what git would publish holds no game files, no generated code, nothing large, no secrets and no path
# of this Mac; LICENSE is there.   tools/publish_check.sh
set -euo pipefail
cd "$(dirname "$0")/.."
fail=0
bad() { echo "FAIL: $1"; fail=1; }
[ -f LICENSE ] || bad "no LICENSE"
n=0
# NUL-separated, so names with non-ASCII characters are not quoted (a quoted name would miss every pattern);
# extensions match whatever their case.
shopt -s nocasematch
list=$(mktemp); trap 'rm -f "$list"' EXIT
# Each game's own disc layout (tools/game_patterns.py, from games/<id>/game.json; it fails closed): its "copy" entries
# (the disc's top files and folders, refused at the top of the repo, where a copied disc would land) and its
# "data_files" patterns (refused anywhere).
pats=$(mktemp); trap 'rm -f "$list" "$pats"' EXIT
if ! /usr/bin/python3 -IB tools/game_patterns.py . > "$pats"; then
  echo "publish_check: FAILED (games/<id>/game.json: see above)"; exit 1
fi
GAME_PATTERNS=()
while IFS=' ' read -r kind p; do
  case "$kind" in
    top) GAME_PATTERNS+=("$p" "$p/*") ;;
    data) GAME_PATTERNS+=("$p") ;;
    *) echo "publish_check: FAILED (tools/game_patterns.py printed: $kind $p)"; exit 1 ;;
  esac
done < "$pats"
git ls-files -z --cached --others --exclude-standard > "$list" || { echo "publish_check: FAILED (git ls-files)"; exit 1; }
while IFS= read -r -d '' f; do
  [ -n "$f" ] || continue
  n=$((n + 1))
  case "$f" in
    engine/xboxrecomp/tools/conformance/test.xbe) ;;   # xboxrecomp's 4 KB synthetic test image (its mkxbe.py), no game code
    upstream/*|engine/gen/*|gen/*|*/gen/*|mirror/*|game/*|build/*|logs/*|private/*|.venv/*) bad "not ours to publish: $f" ;;
    *.iso|*.xiso|*.xbe|*.bin|*.xmv|*.bundle|*.dmg) bad "a game or binary file: $f" ;;
    *.bfs|*.fsb|*.xwb|*.bed|*.thp) bad "a game data file: $f" ;;
    *recomp_[0-9][0-9][0-9][0-9].c|*recomp_dispatch.c|*recomp_stubs*.c) bad "generated code: $f" ;;
  esac
  for p in ${GAME_PATTERNS[@]+"${GAME_PATTERNS[@]}"}; do
    # shellcheck disable=SC2053  # a glob from the game's config
    [[ "$f" == $p ]] && { bad "a file of a game's disc (games/*/game.json): $f"; break; }
  done
  [ -f "$f" ] || continue
  size=$(stat -f %z "$f")
  [ "$size" -le 2000000 ] || bad "larger than 2 MB: $f ($size bytes)"
  grep -qIF "$HOME" "$f" 2>/dev/null && bad "this Mac's home path in $f"
  grep -qIE "(ghp_|github_pat_|sk-ant-|AKIA)[A-Za-z0-9_]{16,}|BEGIN (RSA|OPENSSH) PRIVATE KEY" "$f" 2>/dev/null && bad "a secret in $f"
done < "$list"
[ "$n" -gt 0 ] || bad "no files listed"
[ $fail -eq 0 ] && echo "publish_check: PASS ($n files)" || { echo "publish_check: FAILED"; exit 1; }
