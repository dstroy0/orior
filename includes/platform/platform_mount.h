// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// platform_mount.h: a tree of files that a program gives the system as a folder, read only. The program names the
// files and their sizes. The system reads their bytes through the calls of the program, at the place and in the order
// that its readers ask for. A read that the program cannot answer yet waits, and the rest of the tree still answers.
//
// Linux serves the tree through FUSE (posix/linux/linux_mount.c). fusermount3 mounts it. Once the mount serves,
// fusermount3 unmounts the folder as the program ends, by any cause. The mount of the folder comes before fusermount3
// hands the program the mount. A kill between the two leaves a folder that does not answer, until
// `fusermount3 -u` unmounts it. Windows and macOS refuse the mount (windows/windows_mount.c, posix/macos/macos_mount.c)
#ifndef PLATFORM_MOUNT_H
#define PLATFORM_MOUNT_H

#include "platform.h"

#ifdef __cplusplus
extern "C"
{
#endif

// the answer of a read that the program cannot give yet. The mount asks again after the next platform_mount_woken
#define PLATFORM_MOUNT_LATER (-2LL)

// the bytes of the reads of one round that wait at max. A read past them fails with an error of input and output
#define PLATFORM_MOUNT_WAITING 1024u

    // One file of the tree: its path under the folder, its folders split by '/', and its bytes. The tree holds the
    // folders that the paths name. Two files with one path, or a file with the path of a folder, refuse the mount
    typedef struct
    {
        const char *path;         // Its path, no '/' first or last and no empty name in it [BORROWS].
        unsigned long long bytes; // Its size.
    } PlatformMountFile;

    // A tree served. The program fills the files and the calls, then gives it to platform_mount_served. The rest of
    // it is the mount's own.
    //
    // `opened` comes the first time a reader opens a file: the program begins to make its bytes. 1, or 0 where it
    // cannot, and the open fails.
    //
    // `read` asks for `count` bytes of file `index` from `at` into `out`, all within the file. Its answer is the count
    // given, which is `count`. It is PLATFORM_MOUNT_LATER where the program has not made them yet, and -1 where it
    // cannot make them. The mount makes each call from the thread of platform_mount_served
    typedef struct
    {
        const PlatformMountFile *files; // [BORROWS]
        unsigned long long file_count;
        void *context; // What the calls read [BORROWS].
        int (*opened)(void *context, unsigned long long index);
        long long (*read)(void *context, unsigned long long index, unsigned long long at, unsigned char *out,
                          unsigned long long count);
        unsigned long long device; // The descriptor of the mount's channel to the system.
        unsigned long long wake;   // The descriptor that platform_mount_woken writes.
        int served;                // 1 from the mount to its end.
    } PlatformMount;

    // The tree of `mount` served at the folder `folder`, which must be there and empty. The call returns as an unmount
    // ends the mount: 1, or 0 with the reason in `err_msg` where it could not mount or serve
    int platform_mount_served(PlatformMount *mount, const char *folder, VerbaLinea *err_msg);

    // From any thread: the program made more bytes, and the mount asks again for each read that waits
    void platform_mount_woken(const PlatformMount *mount);

#ifdef __cplusplus
}
#endif

#endif
