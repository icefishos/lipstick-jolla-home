#!/bin/bash
# Compares the objects of build-settingsplugin.sh with the shipped com.jolla.settings plugin.
cd "$(dirname "$0")/.."
ref=orig/usr/lib/qt5/qml/com/jolla/settings/libjollasettings.so
for object in build/settingsplugin/*.o; do
    echo "== $(basename "$object" .o)"
    .venv/bin/python3 tools/fncmp.py "$object" $ref @map/settingsplugin
done
exit 0
