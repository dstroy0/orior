// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// windows_mount.c: the mount of a tree on Windows (../platform_mount.h). Windows has no FUSE, and the mount refuses
#include "../platform_mount.h"

#if defined(_WIN32)
int platform_mount_served(PlatformMount *mount, const char *folder, VerbaLinea *err_msg)
{
    (void)mount;
    if (err_msg != EMBED_NULL)
    {
        mmgr_line_put(err_msg, "a mount of a folder runs on Linux alone, and Windows refuses it at ");
        mmgr_line_put(err_msg, folder);
    }
    return 0;
}

void platform_mount_woken(const PlatformMount *mount)
{
    (void)mount;
}
#endif
