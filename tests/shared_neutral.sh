#!/bin/sh
# SPDX-License-Identifier: MIT
# The shared engine and the shared scripts name no game: no title id (HP1 45410037, HP3 4541004C, HP4 45410077, ...),
# no game's settings prefix (HP1_...), no game title in a string. Game facts live in games/<id>/ only. Exit 1 on a hit.
cd "$(dirname "$0")/.." || exit 2
hits=$(grep -rnE '0x454[Dd]00|0x45410037|0x4541000[Ee]|0x4541004[Cc]|0x45410077|HP[0-9]_[A-Z]|"[^"]*(FlatOut|Flatout|flatout|Underground|NFSU|nfsu|Harry|Potter|Sorcerer|Chamber|Prisoner|Azkaban|Goblet)[^"]*"' \
       engine/src/apple engine/src/common engine/src/xdk engine/xboxrecomp/src overlay/core overlay/input \
       installer/install_steps.sh mac/build_game.sh mac/copy_disc.py tools/record_play.sh tools/publish_check.sh \
       tests/dmg_scan.py 2>/dev/null)
if [ -n "$hits" ]; then
    echo "$hits"
    echo "shared_neutral: game names in shared code (move them to games/<id>/)"
    exit 1
fi
echo "shared_neutral: ok"
