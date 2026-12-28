// SPDX-License-Identifier: LGPL-2.1-only

// Waits until some DRM device has a connected connector with modes.
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <iostream>

#include <xf86drm.h>
#include <xf86drmMode.h>

static bool findConnectedConnector()
{
    for (int i = 0; i < DRM_MAX_MINOR; ++i) {
        char *path;
        if (!asprintf(&path, "%s/card%d", DRM_DIR_NAME, i))
            continue;

        int fd = open(path, O_RDWR);
        if (fd == -1) {
            free(path);
            continue;
        }
        free(path);

        drmModeRes *resources = drmModeGetResources(fd);
        if (!resources) {
            close(fd);
            continue;
        }
        if (resources->count_crtcs <= 0 || resources->count_connectors == 0) {
            drmModeFreeResources(resources);
            close(fd);
            continue;
        }

        for (int c = 0; c < resources->count_connectors; ++c) {
            drmModeConnector *connector = drmModeGetConnector(fd, resources->connectors[c]);
            if (connector && connector->connection == DRM_MODE_CONNECTED && connector->count_modes > 0) {
                std::cerr << "Found connected drm connector" << std::endl;
                drmModeFreeResources(resources);
                close(fd);
                return true;
            }
        }
        drmModeFreeResources(resources);
        close(fd);
    }
    return false;
}

// NONMATCHING: same size and logic, the block that skips unusable cards is placed differently.
int main()
{
    std::cerr << "Attempting to open DRM device" << std::endl;

    while (!findConnectedConnector())
        sleep(1);
    return 0;
}
