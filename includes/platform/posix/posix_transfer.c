// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// posix_transfer.c: a region of the transfer layer on the POSIX systems. A descriptor goes over a socket with a
// frame's first byte, and goes into a queue when it arrives with the bytes. Each system makes a region's memory, keeps
// it fixed after the write, and takes it from another process (linux/linux_transfer.c, macos/macos_transfer.c)
#include "../../network/transfer/transfer.h"
#include "../../text/messages/messages.h"
#include "memoria_operor/memoria_operor.h"
#include "posix_systems.h"

#if !defined(_WIN32)
#include "posix_kernel.h"

void transfer_failed(VerbaLinea *err_msg, const char *what)
{
    const int error = kernel_error_last();
    // the system's error numbers are above 0
    const unsigned long long code = (unsigned long long)error;
    command_line_message_put(&(MessageCfg){.id = "system.error",
                                           .out = err_msg,
                                           .names = (const char *const[]){"what"},
                                           .values = &what,
                                           .count = 1u,
                                           .number_names = (const char *const[]){"code"},
                                           .numbers = &code,
                                           .number_count = 1u});
}

int transfer_region_made(unsigned long long size, VerbaLinea *err_msg)
{
    const int fd = transfer_memory_opened(err_msg);
    if (fd < 0)
    {
        return -1;
    }
    // a region's size is at max TRANSFER_MAX, which an kernel_offset holds
    if (kernel_ftruncate(fd, (kernel_offset)size) != 0)
    {
        transfer_failed(err_msg, command_line_message("transfer.not-sized"));
        kernel_close(fd);
        return -1;
    }
    return fd;
}

int platform_region_with(const TransferRegionBytesCfg *args)
{
    const void *bytes = args->bytes;
    memor.set(&(MemoriaCfg){.dst = args->region, .val = 0, .bytes = EMBED_SIZEOF(*args->region)});
    if (args->size > TRANSFER_MAX)
    {
        const unsigned long long asked = args->size;
        command_line_message_put(&(MessageCfg){.id = "transfer.region-too-large",
                                               .out = args->err_msg,
                                               .number_names = (const char *const[]){"bytes"},
                                               .numbers = &asked,
                                               .number_count = 1u});
        return 0;
    }
    const unsigned long long capacity = (args->size > 0ULL) ? args->size : 1ULL;
    const int fd = transfer_region_made(capacity, args->err_msg);
    if (fd < 0)
    {
        return 0;
    }
    void *view =
        kernel_mmap(EMBED_NULL, (embed_word)capacity, KERNEL_PROT_READ | KERNEL_PROT_WRITE, KERNEL_MAP_SHARED, fd, 0);
    if (view == KERNEL_MAP_FAILED)
    {
        transfer_failed(args->err_msg, command_line_message("transfer.not-mapped"));
        kernel_close(fd);
        return 0;
    }
    memor.cpy(&(MemoriaCfg){.dst = view, .src = bytes, .bytes = (embed_word)args->size});
    view = transfer_region_sealed(fd, view, capacity, args->err_msg);
    if (view == EMBED_NULL)
    {
        kernel_close(fd);
        return 0;
    }
    args->region->section = (unsigned long long)fd;
    args->region->view = (const unsigned char *)view;
    args->region->length = args->size;
    args->region->mapped = 1;
    return 1;
}

int platform_region_receive(const TransferRegionCfg *args)
{
    unsigned long long length = args->length;
    memor.set(&(MemoriaCfg){.dst = args->region, .val = 0, .bytes = EMBED_SIZEOF(*args->region)});
    // the descriptor is the region's from now on, and closed on each path that fails
    const int fd = (int)args->handle;
    const kernel_offset size = kernel_lseek(fd, 0, KERNEL_SEEK_END);
    const unsigned long long capacity = (length > 0ULL) ? length : 1ULL;
    if (length > TRANSFER_MAX)
    {
        const unsigned long long bytes = length;
        command_line_message_put(&(MessageCfg){.id = "transfer.region-too-large",
                                               .out = args->err_msg,
                                               .number_names = (const char *const[]){"bytes"},
                                               .numbers = &bytes,
                                               .number_count = 1u});
        kernel_close(fd);
        return 0;
    }
    if ((size < 0) || ((unsigned long long)size < length))
    {
        // a size below 0 is a failed read, and the message shows 0 bytes for it
        const unsigned long long numbers[2] = {(size < 0) ? 0ULL : (unsigned long long)size, length};
        command_line_message_put(&(MessageCfg){.id = "transfer.size-mismatch",
                                               .out = args->err_msg,
                                               .number_names = (const char *const[]){"held", "declared"},
                                               .numbers = numbers,
                                               .number_count = 2u});
        kernel_close(fd);
        return 0;
    }
    int section = -1;
    const void *const view = transfer_region_taken(fd, length, capacity, args->err_msg, &section);
    if (view == EMBED_NULL)
    {
        kernel_close(fd);
        return 0;
    }
    // a descriptor that the system gives is not negative, which an unsigned long long holds
    args->region->section = (unsigned long long)section;
    args->region->view = (const unsigned char *)view;
    args->region->length = length;
    args->region->mapped = 1;
    return 1;
}

void platform_region_close(const TransferRegionBytesCfg *args)
{
    if (args->region->mapped)
    {
        // the view's bytes given back as the system took them, writable or not
        kernel_munmap((void *)(embed_word)args->region->view,
                      (embed_word)((args->region->length > 0ULL) ? args->region->length : 1ULL));
        kernel_close((int)args->region->section);
    }
    memor.set(&(MemoriaCfg){.dst = args->region, .val = 0, .bytes = EMBED_SIZEOF(*args->region)});
}

int socket_sent_with(const TransferSizeCfg *args)
{
    int fd = args->fd;
    if (args->size == 0ULL)
    {
        return 1;
    }
#if defined(KERNEL_MSG_NOSIGNAL)
    const int flags = KERNEL_MSG_NOSIGNAL;
#else
    const int flags = 0;
#endif
    // the first byte of the frame carries the descriptor
    if (kernel_send_descriptors(args->socket, args->frame, 1u, &fd, 1u, flags) != 1)
    {
        return 0;
    }
    const unsigned char *const rest = (const unsigned char *)args->frame + 1;
    for (unsigned long long sent = 0ULL; sent < args->size - 1ULL;)
    {
        const kernel_ssize wrote =
            kernel_send(args->socket, rest + sent, (embed_word)(args->size - 1ULL - sent), flags);
        if ((wrote < 0) && (kernel_error_last() == KERNEL_EINTR))
        {
            continue;
        }
        if (wrote < 0)
        {
            return 0;
        }
        sent += (unsigned long long)wrote;
    }
    return 1;
}
#endif
