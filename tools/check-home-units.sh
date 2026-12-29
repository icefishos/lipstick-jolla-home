#!/bin/bash
# SPDX-License-Identifier: LGPL-2.1-only
set -euo pipefail

cd "$(dirname "$0")/.."
. tools/env.sh

sdk=/srv/sailfishos/toolings/SailfishOS-5.2.0.23
reference=orig/usr/bin/lipstick
out=$PWD/build/home
mkdir -p "$out"

compile() {
    tools/cross g++ --sysroot="$T" $F $SYS -fvisibility=default -c "$1" -o "$2"
}

compare() {
    printf '%s\n' "$(basename "$1")"
    .venv/bin/python tools/fncmp.py "$1" "$reference" "@map/home-$2" || status=1
}

status=0
if [ "$#" -eq 0 ]; then
    set -- appblacklist appcontrol appsupportdbusclient coveractionmodel covercontrol diskspacewatcher eventswindow fileutils hwkbdlayoutswitcher jollanotificationgroupmodel jollanotificationlistmodel jollasysteminfo latch launchermatching launcherview locationstatus lockscreen mrusortedmodel multipointtouchdrag networktrafficmonitor nfcagent notificationgroup ofonoerrornotification openfileagent persistentswitchermodel pinqueryagent screenshotdbusservice settingsblocker settingsupdater shortcuts shutterkeyhandler storagedevicelistener switchermodel timedstatus topmenuwindow usbmodeagent voicecallagent windowcache windowtype
fi
for name; do
    source_path=$PWD/src/home/$name
    map_path=map/home-$name
    if [ ! -f "$source_path.h" ] || [ ! -f "$map_path" ]; then
        printf 'Unknown home unit %s\n' "$name" >&2
        exit 2
    fi
    if [ -f "$source_path.cpp" ]; then
        compile "$source_path.cpp" "$out/$name.o"
        compare "$out/$name.o" "$name"
    fi

    if [ "$name" = voicecallagent ]; then
        compile "$PWD/src/home/voicecallinterface.cpp" "$out/voicecallinterface.o"
        compare "$out/voicecallinterface.o" "$name"
    fi

    if [ "$name" = storagedevicelistener ]; then
        compile "$PWD/src/home/storagecardlogging.cpp" "$out/storagecardlogging.o"
        compare "$out/storagecardlogging.o" storagecardlogging
    fi

    if [ "$name" = launchermatching ]; then
        continue
    fi

    moc_names=("$name")
    case "$name" in
        pinqueryagent) moc_names+=(pinqueryadaptor) ;;
        voicecallagent) moc_names+=(voicecalladaptor) ;;
    esac
    for moc_name in "${moc_names[@]}"; do
        bwrap --ro-bind "$sdk" / --dev /dev --proc /proc --ro-bind /srv /srv \
            --bind /home /home --chdir "$PWD" /usr/lib/qt5/bin/moc \
            -I"$Q" -I"$Q/QtQml" -I"$Q/QtQuick" -I"$Q/QtCore" -I"$Q/QtDBus" -I"$Q/QtCompositor" -I"$T/usr/include/lipstick-qt5" "$PWD/src/home/$moc_name.h" -o "$out/moc_$moc_name.cpp"
        compile "$out/moc_$moc_name.cpp" "$out/moc_$moc_name.o"
        compare "$out/moc_$moc_name.o" "$name"
    done
done

.venv/bin/python tools/inventory-home.py "$reference" > "$out/functions.tsv"
exit "$status"
