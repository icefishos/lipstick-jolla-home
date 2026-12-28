#!/bin/bash
# SPDX-License-Identifier: LGPL-2.1-only
# Rebuild files of Jolla's open lipstick-qt5 and compare them with the shipped library.
cd "$(dirname "$0")/.."; . tools/env.sh
R=$PWD/$(ls -d ref/usr/src/debug/lipstick*)/src; I="-I$R -I$R/utilities -I$R/compositor -I$R/components $SYS"
L=$(ls ref/usr/lib/liblipstick-qt5.so.0.*.* | head -1); DBG=$(find ref -name 'liblipstick-qt5.so*.debug' | head -1)
one(){ o=build/cal-$(basename $1).o; rm -f $o; { echo "== $1"; tools/cross g++ --sysroot=$T $F $X $I -c $R/$1.cpp -o $o 2>&1 | grep -iE 'error' | head -2; [ -f $o ] && .venv/bin/python3 tools/fncmp.py $o $L $DBG | tail -${N:-6}; } > build/cal-$(basename $1).log; }
rm -f build/cal-*; for f in "$@"; do one $f & done; wait; cat build/cal-*.log
