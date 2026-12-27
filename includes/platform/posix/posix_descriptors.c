// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// posix_descriptors.c: what comes on a socket read. Each descriptor that comes with the bytes waits in a queue in the
// order it came, until a caller takes it. Each carries the mark to close as a program starts. Those that no caller
// takes close with the rest
#include "../../network/transfer/transfer.h"

#if !defined(_WIN32)
#include "posix_kernel.h"

// the max descriptors one read brings
#define DESCRIPTORS_READ 16u

typedef struct
{
#if (!defined(_WIN32))
    Descriptors *pending;
    int fd;
#endif
} PosixDescriptorsCtx;
// a descriptor that came queued, or closed where the queued are full
EMBED_INLINE void descriptors_append(const PosixDescriptorsCtx *args)
{
    (void)kernel_fcntl(args->fd, KERNEL_F_SETFD, KERNEL_FD_CLOEXEC);
    if (args->pending->count < DESCRIPTORS_PENDING_MAX)
    {
        args->pending->fd[(args->pending->start + args->pending->count) % DESCRIPTORS_PENDING_MAX] = args->fd;
        args->pending->count += 1u;
        return;
    }
    kernel_close(args->fd);
}

long long socket_receive(const TransferSocketCfg *args)
{
    unsigned long long capacity = args->capacity;
    Descriptors *pending = args->pending;
    int received[DESCRIPTORS_READ];
    unsigned int received_count = 0u;
    const kernel_ssize got = kernel_receive_descriptors(args->socket, args->buffer, (embed_word)capacity, received,
                                                        DESCRIPTORS_READ, &received_count);
    if (got < 0)
    {
        return -1LL;
    }
    for (unsigned int one = 0u; one < received_count; one += 1u)
    {
        EMBED_CALL(descriptors_append, PosixDescriptorsCtx, .pending = pending, .fd = received[one]);
    }
    return (long long)got;
}

int descriptor_alloc(const TransferSocketCfg *args)
{
    int fd = -1;
    if (args->pending->count > 0u)
    {
        fd = args->pending->fd[args->pending->start];
        args->pending->start = (args->pending->start + 1u) % DESCRIPTORS_PENDING_MAX;
        args->pending->count -= 1u;
    }
    return fd;
}

void descriptors_close(const TransferSocketCfg *args)
{
    for (int fd = descriptor_alloc(args); fd >= 0; fd = descriptor_alloc(args))
    {
        kernel_close(fd);
    }
}
#endif
