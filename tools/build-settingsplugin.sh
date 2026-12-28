#!/bin/bash
# Compiles the reconstructed com.jolla.settings plugin into build/settingsplugin/.
set -euo pipefail

cd "$(dirname "$0")/.."
. tools/env.sh

sdk=/srv/sailfishos/toolings/SailfishOS-5.2.0.23
export out=$PWD/build/settingsplugin
src=src/settingsplugin
mkdir -p "$out"

export T flags="$F $SYS -isystem $T/usr/include/sailfishaccesscontrol -I$src -I$out"
for header in $src/*.h; do
    grep -q Q_OBJECT "$header" || continue
    name=$(basename "$header" .h)
    bwrap --ro-bind "$sdk" / --dev /dev --proc /proc --ro-bind /srv /srv \
        --bind /home /home --chdir "$PWD" /usr/lib/qt5/bin/moc \
        -I"$Q" -I"$Q/QtQml" -I"$Q/QtCore" -I"$T/usr/include/lipstick-qt5" \
        "$PWD/$header" -o "$out/moc_$name.cpp"
done

rm -f "$out"/*.o
printf '%s\n' $src/*.cpp "$out"/moc_*.cpp | xargs -P "${JOBS:-4}" -I{} bash -c \
    'tools/cross g++ --sysroot="$T" $flags -c "{}" -o "$out/$(basename "{}" .cpp).o"'
