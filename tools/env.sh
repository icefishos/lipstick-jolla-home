# SPDX-License-Identifier: LGPL-2.1-only
T=/srv/sailfishos/targets/SailfishOS-latest-armv7hl; Q=$T/usr/include/qt5
F="-mfloat-abi=hard -mfpu=neon -mthumb -march=armv7-a -g -O2 -fvisibility=hidden -fvisibility-inlines-hidden -fexceptions -fstack-protector -fmessage-length=0 -fPIC --param=ssp-buffer-size=4 -Wp,-D_FORTIFY_SOURCE=2 -std=gnu++17 -DQT_NO_DEBUG -DQT_QUICK_LIB -DQT_GUI_LIB -DQT_QML_LIB -DQT_DBUS_LIB -DQT_CORE_LIB"
SYS="-isystem $Q $(for m in Core Gui Qml Quick DBus Network Sensors Compositor Concurrent; do echo -isystem $Q/Qt$m; done) -isystem $T/usr/include/lipstick-qt5 -isystem $T/usr/include/mlite5 -isystem $T/usr/include/dbus-1.0 -isystem $T/usr/lib/dbus-1.0/include"
SYS="$SYS -isystem $T/usr/include/glib-2.0 -isystem $T/usr/lib/glib-2.0/include -isystem $T/usr/include/gio-unix-2.0 $(for m in Sql Xml Test Multimedia; do echo -isystem $Q/Qt$m; done) $(for m in $(ls $T/usr/include | grep -E 'qofono|connman|KF5|nemo|resource|usb-moded|ngf|timed|content|sailfish|policy|systemsettings|dbus'); do echo -isystem $T/usr/include/$m; done) -isystem $T/usr/include/resource/qt5"
F="$F -B$PWD/tools/bin"
