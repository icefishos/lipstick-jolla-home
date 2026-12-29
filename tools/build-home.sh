#!/bin/bash
# SPDX-License-Identifier: LGPL-2.1-only
set -euo pipefail

cd "$(dirname "$0")/.."
. tools/env.sh

sdk=/srv/sailfishos/toolings/SailfishOS-5.2.0.23
out=$PWD/build/home/full
mkdir -p "$out"

compile() {
    local flags=()
    if [[ "$1" == src/home/pinqueryagent.cpp ]]; then
        # The shipped constructor aligns its doubleword literal pool to eight bytes.
        flags=(-falign-functions=8)
    elif [[ "$1" == src/home/notificationmetatypes.cpp ]]; then
        # The shipped registrations load the type name directly.
        flags=(-fno-section-anchors)
    fi
    tools/cross g++ --sysroot="$T" $F $SYS "${flags[@]}" -fvisibility=default -c "$1" -o "$2"
}

objects=()
for source in src/home/*.cpp; do
    name=${source##*/}
    name=${name%.cpp}
    compile "$source" "$out/$name.o"
    objects+=("$out/$name.o")
done

for header in src/home/*.h; do
    if ! grep -Eq 'Q_OBJECT|Q_GADGET|Q_NAMESPACE' "$header"; then
        continue
    fi
    name=${header##*/}
    name=${name%.h}
    bwrap --ro-bind "$sdk" / --dev /dev --proc /proc --ro-bind /srv /srv \
        --bind /home /home --chdir "$PWD" /usr/lib/qt5/bin/moc \
        -I"$Q" -I"$Q/QtQml" -I"$Q/QtQuick" -I"$Q/QtCore" -I"$Q/QtDBus" \
        -I"$Q/QtCompositor" -I"$T/usr/include/lipstick-qt5" \
        "$PWD/$header" -o "$out/moc_$name.cpp"
    compile "$out/moc_$name.cpp" "$out/moc_$name.o"
    objects+=("$out/moc_$name.o")
done

mapfile -t libs < <(readelf -d orig/usr/bin/lipstick |
    sed -n 's/.*(NEEDED).*\[\(.*\)\].*/-l:\1/p' | sed '/ld-linux-armhf/d')
tools/cross g++ --sysroot="$T" -B"$PWD/tools/bin" -pie \
    -Wl,-rpath-link,"$T/usr/lib" -Wl,-rpath-link,"$T/lib" \
    -L"$T/usr/lib" -L"$T/lib" -o "$out/lipstick" "${objects[@]}" "${libs[@]}"
