# lipstick-jolla-home matching reconstruction

Target: lipstick-jolla-home-qt5 1.27.18.4, Sailfish OS 5.2.0.23, armv7hl. GCC 13.4.0, Qt 5.6.3.

    tools/setup.sh          # fetch the originals, prepare tools
    tools/check.sh          # compile src/* and compare with the originals
    tools/calibrate.sh F    # rebuild F of open lipstick-qt5 and compare

Flags come from the debug info of Jolla's lipstick-qt5 build.

| Program | .text | Functions | Status |
|---|---|---|---|
| lipstick-security-ui-launcher | 368 | 1 | equal |
| lipstick-appsupport-ui | 1092 | 1 | equal |
| lipstick-security-ui-helper | 820 | 1 | 4 bytes short, register allocation |
| lipstick-drmhelper | 604 | 1 | same size, one block placed differently |
| lipstick-bluetooth-ui | 6648 | ~38 | - |
| lipstick-obex-ui | 25220 | ~73 | - |
| lipstick-windowprompt | 47440 | ~152 | - |
| lipstick-security-ui | 79608 | ~211 | - |
| libsailfishlipstickplugin | 122292 | ~399 | - (keeps symbol names) |
| lipstick | 266624 | ~854 | - |

Counts are unwind entries of the 5.1 build, so approximate.
