// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// linux_transfer.c: a region of the transfer layer on Linux. The region is a memory file. After the write, a seal
// stops every change to it. Another process reads it only where it carries every seal (../posix_systems.h)
#if defined(__linux__)
// memfd_create and its seals are Linux's own, outside strict C11
#endif
#include "../../../network/transfer/transfer.h"
#include "../../../text/messages/messages.h"
#include "../posix_systems.h"

#if defined(__linux__)
#include "../posix_kernel.h"

// the seals that a region from another process carries before a read of it. It carries them against a write, a
// shrink and a growth, and against any of those seals taken off. And the calls that add them and read them, where the
// headers do not name them
#define SEALED 15
#ifndef KERNEL_F_ADD_SEALS
#define KERNEL_F_ADD_SEALS 1033
#define KERNEL_F_GET_SEALS 1034
#endif
#ifndef KERNEL_MFD_CLOEXEC
#define KERNEL_MFD_CLOEXEC 1u
#define KERNEL_MFD_ALLOW_SEALING 2u
#endif

int transfer_memory_opened(VerbaLinea *err_msg)
{
    const int fd = kernel_memfd_create("orior-transfer", KERNEL_MFD_CLOEXEC | KERNEL_MFD_ALLOW_SEALING);
    if (fd < 0)
    {
        transfer_failed(err_msg, command_line_message("transfer.not-made"));
    }
    return fd;
}

void *transfer_region_sealed(int fd, void *view, unsigned long long capacity, VerbaLinea *err_msg)
{
    // the call seals a region against a write only once no view of it can write
    kernel_munmap(view, (embed_word)capacity);
    if (kernel_fcntl(fd, KERNEL_F_ADD_SEALS, SEALED) != 0)
    {
        transfer_failed(err_msg, command_line_message("transfer.not-sealed"));
        return EMBED_NULL;
    }
    void *const sealed = kernel_mmap(EMBED_NULL, (embed_word)capacity, KERNEL_PROT_READ, KERNEL_MAP_SHARED, fd, 0);
    if (sealed == KERNEL_MAP_FAILED)
    {
        transfer_failed(err_msg, command_line_message("transfer.not-mapped"));
        return EMBED_NULL;
    }
    return sealed;
}

const void *transfer_region_taken(int fd, unsigned long long length, unsigned long long capacity, VerbaLinea *err_msg,
                                  int *section)
{
    (void)length;
    if ((kernel_fcntl(fd, KERNEL_F_GET_SEALS, 0L) & SEALED) != SEALED)
    {
        mmgr_line_put(err_msg, command_line_message("transfer.not-sealed-against-change"));
        return EMBED_NULL;
    }
    // the view is no longer than the region, which no one can shrink
    const void *const view = kernel_mmap(EMBED_NULL, (embed_word)capacity, KERNEL_PROT_READ, KERNEL_MAP_SHARED, fd, 0);
    if (view == KERNEL_MAP_FAILED)
    {
        transfer_failed(err_msg, command_line_message("transfer.not-mapped"));
        return EMBED_NULL;
    }
    *section = fd;
    return view;
}
#endif
