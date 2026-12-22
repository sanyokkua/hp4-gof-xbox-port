# SPDX-License-Identifier: MIT
# Sourced by engine/tools/regen.sh, tools/build_release.sh and tools/relift.sh: one lift or build of a gen folder at a
# time, so a build never compiles a lift being written and a stamp never names another lift's inputs.
#   lift_lock <gen dir>
# takes <gen dir>/.lift.lock (mkdir; it holds the pid) for the rest of the script (released on exit). It waits while a
# live process holds it and takes over a lock whose process is gone. LIFT_LOCK_HELD=<gen dir> (exported here) tells a
# script the caller already holds it.
lift_lock() {
  local gen="$1" lock pid said=0
  [ "${LIFT_LOCK_HELD:-}" = "$gen" ] && return 0
  mkdir -p "$gen"
  lock="$gen/.lift.lock"
  until mkdir "$lock" 2>/dev/null; do
    pid="$(cat "$lock/pid" 2>/dev/null || true)"
    if [ -n "$pid" ] && ! kill -0 "$pid" 2>/dev/null; then
      echo "lift_lock: taking over $lock (process $pid is gone)" >&2
      rm -rf "$lock"
      continue
    fi
    [ "$said" = 1 ] || { echo "lift_lock: waiting for another lift or build of $gen (process ${pid:-?})" >&2; said=1; }
    sleep 1
  done
  echo $$ > "$lock/pid"
  # shellcheck disable=SC2064  # the path is fixed now
  trap "rm -rf '$lock'" EXIT
  export LIFT_LOCK_HELD="$gen"
}
