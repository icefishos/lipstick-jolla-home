#!/bin/bash
# SPDX-License-Identifier: LGPL-2.1-only
# check.sh UNIT...: compile src/UNIT/main.cpp and compare it with the shipped program.
cd "$(dirname "$0")/.."; . tools/env.sh; X="-isystem $T/usr/include/libdrm -isystem $T/usr/include/mdeclarativecache5"
declare -A P=([drmhelper]=usr/bin/lipstick-drmhelper [appsupport-ui]=usr/bin/lipstick-appsupport-ui
  [security-ui-launcher]=usr/libexec/lipstick-security-ui-launcher [security-ui-helper]=usr/libexec/lipstick-security-ui-helper)
[ $# = 0 ] && set -- "${!P[@]}"
one(){ I=$SYS; [ $1 = drmhelper ] && I=; echo "$1: $(tools/cross g++ --sysroot=$T $F $I $X -c $PWD/src/$1/main.cpp -o build/$1.o 2>&1 | grep error: | head -3; .venv/bin/python3 tools/fncmp.py build/$1.o orig/${P[$1]} @map/$1 | tr '\n' ' ')"; }
for u in "$@"; do one $u & done; wait
