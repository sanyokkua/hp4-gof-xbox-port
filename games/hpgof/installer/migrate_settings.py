#!/usr/bin/python3 -IB
# SPDX-License-Identifier: MIT
# Copyright (c) 2026 sanyokkua and contributors
"""Moves the settings of Goblet of Fire 0.1.0 (player/settings.ini, lower-case keys) to the settings menu of 0.2.0, once.

    /usr/bin/python3 -IB games/hpgof/installer/migrate_settings.py <player folder>/player
    /usr/bin/python3 -IB games/hpgof/installer/migrate_settings.py --snapshot <player folder>/player

games/hpgof/installer/migrate.sh runs it at the end of every install and rebuild; it prints LOG lines (the installer's protocol)
and exits 1 when a file could not be read or written.
It does nothing when there is no settings.ini or when the file already has 0.2 keys (it ran before). Otherwise it
copies the old file to settings-0.1.ini (an existing one is never replaced) and writes settings.ini with the 0.2 keys.
--snapshot (games/hpgof/installer/before_swap.sh, before the app swap) copies settings.ini to settings.ini.v01 unless a
copy is there; the move reads that copy when there is one (the new app may have written settings.ini on quit since a
failed move) and deletes it once the move has succeeded. Keys it does not know, and values it cannot read, are left out: the game then uses its default.
Settings 0.2 does not have (30 frames a second, the effects row, hidden until it is proven) are dropped when the player
had changed them, and named in the LOG line.

0.1.0 keys (all 15 written at the first change in its menu): fullscreen, scale (percent), widescreen, fps, picture
(fit/fill), fxaa, aniso, effects (bloom/ssao/off), gamma, volume, vibration (percent), keyboard, skip_logos,
skip_cutscenes (0/1/2), fps_counter.
Python 3.9 standard library only.
"""
import os
import sys

TITLE = "Harry Potter Goblet of Fire"
OLD_FILE = "settings.ini"
SNAPSHOT = "settings.ini.v01"
BACKUP = "settings-0.1.ini"
NEW_PREFIXES = ("HPGOF_", "RECOMP_", "key.")


def read_ini(text):
    """key=value lines; ';' and '#' start a comment line (the overlay's own reader)."""
    kv = {}
    for line in text.splitlines():
        line = line.strip()
        if not line or line[0] in ";#" or "=" not in line:
            continue
        key, value = line.split("=", 1)
        kv[key.strip()] = value.strip()
    return kv


def number(value):
    try:
        n = float(value)
    except ValueError:
        return None
    return n if n - n == 0 else None                  # not nan or inf


def switch(value):
    """0/1 (also off/on); None for anything else."""
    v = value.lower()
    return {"0": "0", "1": "1", "off": "0", "on": "1"}.get(v)


def scale(value):
    """Percent of the game's 640x480 picture (0.1.0: 100, 150, 200, 300, 400) to the nearest 0.2 step (100..800, by
    100; the same base). Halves go up (150 -> 2x)."""
    n = number(value)
    if n is None or n <= 0:
        return None
    step = int(n / 100 + 0.5)
    return str(100 * min(8, max(1, step)))


def picture(value):
    """Fit was the 4:3 picture with bars, Fill stretched it over the window: the nearest 0.2 shapes are 4:3 and Screen
    (the display's shape up to 16:9, drawn wider instead of stretched)."""
    return {"fit": "4:3", "fill": "screen"}.get(value.lower())


def aniso(value):
    n = number(value)
    if n is None:
        return None
    if n <= 1:
        return "1"                       # Off
    return str(min((2, 4, 8, 16), key=lambda s: abs(s - n)))


def gamma(value):
    v = value.lower()
    return v if v in ("original", "modern", "warm") else None


def volume(value):
    n = number(value)
    if n is None:
        return None
    return str(int(min(100, max(0, n)) / 10 + 0.5) * 10)


def vibration(value):
    """0.1.x had 0-100 %; 0.2 has Off and On (the game's own strength)."""
    n = number(value)
    if n is None:
        return None
    return "1" if n > 0 else "0"


def keyboard(value):
    return value if value in ("0", "1", "2") else None


def three(value):
    """Skip Cutscenes: 0 Off, 1 Start or Back, 2 also no level movies (the same three choices as 0.1.0)."""
    return value if value in ("0", "1", "2") else None


# old key -> (new key, value mapping). picture and widescreen are read together (wide_picture).
MAP = {
    "fullscreen": ("RECOMP_FULLSCREEN", switch),
    "scale": ("HPGOF_SCALE", scale),
    "picture": ("RECOMP_SCREEN", picture),
    "fxaa": ("HPGOF_FXAA", switch),
    "aniso": ("HPGOF_ANISO", aniso),
    "gamma": ("RECOMP_GAMMA", gamma),
    "volume": ("RECOMP_VOLUME", volume),
    "vibration": ("RECOMP_VIBRATION", vibration),
    "keyboard": ("RECOMP_KEYBOARD", keyboard),
    "skip_logos": ("HPGOF_SKIP_LOGOS", switch),
    "skip_cutscenes": ("HPGOF_SKIP_CUTSCENES", three),
    "fps_counter": ("RECOMP_FPS_COUNTER", switch),
}

# Settings 0.2.0 does not offer: dropped (the game uses its own choice), named in the log when the player had changed
# them. fps=30 only halved the presents (the world ran at 20 steps a second either way); 0.2 has no Frame Rate row.
# effects: 0.2 has no ambient occlusion, and its Effects row (Bloom) stays hidden until its proof passes.
DROPPED = {"fps": "30 frames a second", "effects": "the glow effects"}

# 0.1.0 defaults (research R0, from its menu table). A value still at its 0.1 default is not carried over, so the player
# gets the 0.2 default (Picture 4:3, Skip Cutscenes Off, the display's best scale step): only what the player chose moves.
OLD_DEFAULTS = {"fullscreen": "1", "scale": "300", "widescreen": "0", "fps": "60", "picture": "fit", "fxaa": "1",
                "aniso": "16", "effects": "bloom", "gamma": "original", "volume": "100", "vibration": "100",
                "keyboard": "1", "skip_logos": "0", "skip_cutscenes": "1", "fps_counter": "0"}


def norm(value):
    """One spelling per value: lower case, on/off as 1/0, numbers as floats ("100.0" == "100")."""
    v = value.strip().lower()
    v = {"on": "1", "off": "0"}.get(v, v)
    n = number(v)
    return v if n is None else n


def changed(old, key):
    return key in old and norm(old[key]) != norm(OLD_DEFAULTS[key])


def wide_picture(old):
    """0.1.0's 16:9 switch only stretched the 4:3 picture; Fill stretched it over the window. Either asked for a wide
    picture: Fill -> Screen (the display's shape), else 16:9 -> 16:9. None: nothing chosen."""
    if changed(old, "picture"):
        return picture(old["picture"])
    if changed(old, "widescreen"):
        return {"1": "fit"}.get(switch(old["widescreen"]))
    return None


def dropped(old):
    """The settings 0.2 does not have that the player had changed (sorted)."""
    return sorted(key for key in DROPPED if changed(old, key))


def convert(old):
    """(new key/value pairs in MAP order, the old keys left out). Values at their 0.1 default are dropped silently;
    the settings 0.2 does not have are not in either list (dropped() names them)."""
    new, left = [], []
    known = set(MAP) | set(DROPPED) | {"widescreen"}
    for key in old:
        if key not in known:
            left.append(key)
    for key, (new_key, fn) in MAP.items():
        if not changed(old, key) and key != "picture":
            continue
        if key == "picture":
            if not (changed(old, "picture") or changed(old, "widescreen")):
                continue
            v = wide_picture(old)
            bad = "picture" if changed(old, "picture") else "widescreen"
        else:
            v = fn(old[key])
            bad = key
        if v is None:
            left.append(bad)
        else:
            new.append((new_key, v))
    return new, sorted(left)


def _write_new(path, text):
    """`text` at `path`, whole or not at all, never over a file already there (OSError then)."""
    tmp = path + ".tmp"
    with open(tmp, "w", encoding="utf-8") as f:
        f.write(text)
    try:
        os.link(tmp, path)
    finally:
        os.unlink(tmp)


def old_form(text):
    """A 0.1 file: it has 0.1 keys and none of 0.2 (the new menu never writes the old ones)."""
    keys = read_ini(text)
    return any(k in MAP for k in keys) and not any(k.startswith(NEW_PREFIXES) for k in keys)


def snapshot(player):
    """settings.ini to settings.ini.v01. An earlier run's copy stays when settings.ini is the new app's already; while it
    is still in 0.1 form (that run never swapped the app, and 0.1 was played since) the file is the newer one."""
    path, copy = os.path.join(player, OLD_FILE), os.path.join(player, SNAPSHOT)
    if not os.path.isfile(path):
        return
    with open(path, encoding="utf-8", errors="replace") as f:
        text = f.read()
    if not os.path.lexists(copy):
        _write_new(copy, text)
    elif old_form(text):
        tmp = copy + ".tmp"
        with open(tmp, "w", encoding="utf-8") as f:
            f.write(text)
        os.replace(tmp, copy)


def migrate(player):
    """Returns the LOG lines. Raises OSError when a file cannot be read or written. The copy taken before the swap
    goes only once the settings are in their 0.2 form."""
    lines = _migrate(player)
    copy = os.path.join(player, SNAPSHOT)
    if os.path.lexists(copy):
        os.remove(copy)
    return lines


def newer(path, source):
    """The lines of a 0.2 file written since the copy at `source` was taken (an earlier run failed and the game was played
    since): the player's newer choices, without the old keys. [] when there is none."""
    if source == path or not os.path.isfile(path):
        return []
    with open(path, encoding="utf-8", errors="replace") as f:
        text = f.read()
    if not any(k.startswith(NEW_PREFIXES) for k in read_ini(text)):
        return []
    old = set(MAP) | set(DROPPED) | {"widescreen"}
    return [s for s in text.splitlines() if s.strip() and s.strip()[0] not in ";#" and s.split("=", 1)[0].strip() not in old]


def _migrate(player):
    path, backup = os.path.join(player, OLD_FILE), os.path.join(player, BACKUP)
    source = os.path.join(player, SNAPSHOT)
    if not os.path.isfile(source):
        source = path
    if not os.path.isfile(source):
        return []
    with open(source, encoding="utf-8", errors="replace") as f:
        text = f.read()
    old = read_ini(text)
    if not old_form(text):
        return []
    new, left = convert(old)
    gone = dropped(old)
    if not new and not left and not gone:
        return []                                     # every value at its 0.1 default: the 0.2 defaults apply
    # The backup first, whole or not at all; one already there (a run stopped before the new file) is never replaced,
    # and the file is still in 0.1 form, so this run tries again.
    if not os.path.lexists(backup):
        _write_new(backup, text)                      # fails if a backup appeared meanwhile: never over one
    keep = newer(path, source)
    have = read_ini("\n".join(keep))
    tmp = path + ".migrate.tmp"
    with open(tmp, "w", encoding="utf-8") as f:
        f.write("; %s\n" % TITLE)
        for k, v in new:
            if k not in have:
                f.write("%s=%s\n" % (k, v))
        for line in keep:
            f.write(line + "\n")
    os.replace(tmp, path)
    lines = ["LOG Settings of the earlier version moved to the new settings menu: %d kept%s%s. The old file is %s." %
             (len(new), ", left out: " + ", ".join(left) if left else "",
              ", not in this version: " + ", ".join("%s (%s)" % (k, DROPPED[k]) for k in gone) if gone else "",
              backup)]
    return lines


def main(argv):
    if len(argv) == 3 and argv[1] == "--snapshot":
        try:
            snapshot(argv[2])
        except OSError as e:
            print("LOG The earlier settings could not be copied before the update (%s)." % e.strerror)
            return 1
        return 0
    if len(argv) != 2:
        sys.exit(__doc__)
    try:
        for line in migrate(argv[1]):
            print(line)
    except OSError as e:
        print("LOG The settings of the earlier version could not be moved (%s); the game starts with its defaults." %
              e.strerror)
        return 1                                      # the install keeps its pending mark and tries again
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv))
