#!/bin/bash
# Fetch Jolla's 5.2.0.23 binaries (never committed) and prepare the tools. Needs the 5.2.0.23 SDK in /srv/sailfishos.
set -e; cd "$(dirname "$0")/.."; mkdir -p orig ref build tools/bin
U=https://releases.jolla.com/releases/5.2.0.23/jolla/armv7hl
get(){ for p in "${@:2}"; do f=$(basename $p); [ -f $1/$f ] || curl -fsS -o $1/$f $U/$p; rpm2cpio $1/$f | (cd $1; cpio -idmu --quiet); done; }
get orig non-oss/armv7hl/lipstick-jolla-home-qt5{,-components,-drmhelper,-weather-widget-settings}-1.27.18.4-1.59.1.jolla.armv7hl.rpm
get orig non-oss/armv7hl/jolla-settings-1.2.5-1.14.1.jolla.armv7hl.rpm
get ref oss/armv7hl/lipstick-qt5{,-debuginfo,-debugsource}-0.37.6.3-1.33.1.jolla.armv7hl.rpm
for t in as ld nm objcopy; do ln -sfn /srv/sailfishos/toolings/SailfishOS-5.2.0.23/opt/cross/bin/armv7hl-meego-linux-gnueabi-$t tools/bin/$t; done
[ -d .venv ] || { python3 -m venv .venv; .venv/bin/pip -q install pyelftools; }
