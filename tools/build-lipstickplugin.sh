#!/bin/bash
# SPDX-License-Identifier: LGPL-2.1-only
# Builds the reconstructed Sailfish.Lipstick QML plugin into build/lipstickplugin/.
set -euo pipefail

cd "$(dirname "$0")/.."
. tools/env.sh

sdk=/srv/sailfishos/toolings/SailfishOS-5.2.0.23
out=$PWD/build/lipstickplugin
src=src/lipstickplugin
reference=orig/usr/lib/qt5/qml/Sailfish/Lipstick/libsailfishlipstickplugin.so
jobs=${JOBS:-4}
mkdir -p "$out/obj"

# The shipped plugin exports everything, inline functions included.
flags="$F ${SYS/-isystem $T\/usr\/include\/dbusconnectioneventloop.h/} -isystem $T/usr/include/KF5/BluezQt -isystem $Q/QtGui/5.6.3 -isystem $Q/QtGui/5.6.3/QtGui"
flags="$flags -fvisibility=default -fno-visibility-inlines-hidden -I$src -I$out/obj"

sources="systemdialogwindow peekfilter plugin stackitem bluetoothstatus bluetoothsystemagent
    bluetoothobexsystemagent bluetoothrequest launchmanager launcherutil mousetracker"
headers="systemdialogwindow peekfilter stackitem bluetoothstatus bluetoothsystemagent
    bluetoothobexsystemagent bluetoothrequest shutdownmode launcherutil mousetracker"

moc() {
    bwrap --ro-bind "$sdk" / --dev /dev --proc /proc --ro-bind /srv /srv \
        --bind /home /home --chdir "$PWD" /usr/lib/qt5/bin/moc \
        -I"$Q" -I"$Q/QtQml" -I"$Q/QtQuick" -I"$Q/QtCore" -I"$Q/QtGui" -I"$Q/QtDBus" \
        -I"$T/usr/include/lipstick-qt5" -I"$T/usr/include/KF5" -I"$T/usr/include/KF5/BluezQt" \
        "$PWD/$1" -o "$2"
}

for name in $headers; do
    moc "$src/$name.h" "$out/obj/moc_$name.cpp"
done
# These are included at the end of their own sources.
moc "$src/launchmanager.h" "$out/obj/moc_launchmanager.cpp"
moc "$src/plugin.cpp" "$out/obj/plugin.moc"
moc "$src/bluetoothsystemagent.cpp" "$out/obj/bluetoothsystemagent.moc"

units=()
objects=()
for name in $sources; do
    units+=("$src/$name.cpp" "$out/obj/$name.o")
    objects+=("$out/obj/$name.o")
done
for name in $headers; do
    units+=("$out/obj/moc_$name.cpp" "$out/obj/moc_$name.o")
    objects+=("$out/obj/moc_$name.o")
done
rm -f "${objects[@]}"
# The compare tool needs the order to pick the inline functions that the linker keeps.
printf '%s\n' "${objects[@]##*/}" > "$out/obj/link-order"
export T flags
printf '%s\n' "${units[@]}" | xargs -P "$jobs" -n 2 bash -c \
    'tools/cross g++ --sysroot="$T" $flags -c "$0" -o "$1"'

mapfile -t libs < <(readelf -d "$reference" |
    sed -n 's/.*(NEEDED).*\[\(.*\)\].*/-l:\1/p' | sed '/ld-linux-armhf/d')
tools/cross g++ --sysroot="$T" -B"$PWD/tools/bin" -shared -Wl,--no-undefined \
    -Wl,-rpath-link,"$T/usr/lib" -Wl,-rpath-link,"$T/lib" -L"$T/usr/lib" -L"$T/lib" \
    -o "$out/libsailfishlipstickplugin.so" "${objects[@]}" "${libs[@]}"
