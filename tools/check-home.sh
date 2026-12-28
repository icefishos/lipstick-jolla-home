#!/bin/bash
# SPDX-License-Identifier: LGPL-2.1-only
set -euo pipefail

cd "$(dirname "$0")/.."
. tools/env.sh
mkdir -p build/home

reference=orig/usr/bin/lipstick
symbol=_ZNK12AppBlacklist4listEv
source_file=$PWD/src/home/appblacklist.cpp
object=$PWD/build/home/appblacklist.o
tools/cross g++ --sysroot="$T" $F $SYS -ffunction-sections -c "$source_file" -o "$object"

# Objdiff supports Thumb-1 here, while the full object uses Thumb-2.
# Extract both getter bodies and restore their sole call relocation.
.venv/bin/python tools/home-getter.py "$reference" "$object" build/home
for side in target candidate; do
    tools/cross as -march=armv5te "$PWD/build/home/getter-$side.s" \
        -o "$PWD/build/home/getter-$side.o"
done
objdiff-cli diff -1 build/home/getter-target.o -2 build/home/getter-candidate.o \
    -o build/home/appblacklist-diff.json "$symbol"
python3 - <<'PY'
import json
from pathlib import Path

diff = json.loads(Path("build/home/appblacklist-diff.json").read_text())
for symbol in diff["left"]["symbols"]:
    if symbol["name"] == "_ZNK12AppBlacklist4listEv":
        percent = symbol.get("match_percent", 0)
        print(f"AppBlacklist::list() const: {percent}% objdiff match")
        raise SystemExit(0 if percent == 100 else 1)
raise SystemExit("AppBlacklist::list() const missing from objdiff output")
PY
.venv/bin/python tools/fncmp.py "$object" "$reference" @map/home-appblacklist
