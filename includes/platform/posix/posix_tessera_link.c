// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// posix_tessera_link.c: the link of a tessera client to the system's daemon on Linux and macOS, a local socket. The
// client checks the owners and the modes of the folders that hold the daemon's endpoint
#include "../../compute/engine/engine_tessera_link/engine_tessera_link_calls.h"
#include "../platform.h"
#include "cellularum_laboro/cellularum_laboro.h"
#include "memoria_operor/memoria_operor.h"

#if (!defined(_WIN32))
#include "posix_kernel.h"

// the descriptor of a link, which the caller holds as a word
static int tessera_link_descriptor(unsigned long long link)
{
    // Explicit cast takes the word back as the descriptor that it widened from
    return (int)link;
}

TesseraConnect tessera_link_joined(const char *endpoint, unsigned long long *link)
{
    *link = TESSERA_LINK_NONE;
    KernelAddressLocal address;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &address, .bytes = EMBED_SIZEOF(address), .val = 0);
    address.sun_family = KERNEL_AF_UNIX;
    if (EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = endpoint, .cap = PLATFORM_TEXT_TO_TERMINATOR) >=
        EMBED_SIZEOF(address.sun_path))
    {
        return TESSERA_CONNECT_FAILED;
    }
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = address.sun_path, .src = endpoint,
               .bytes =
                   EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = endpoint, .cap = PLATFORM_TEXT_TO_TERMINATOR) + 1u);
    // the connection closes on exec: a program this process starts never leaves its job open
    const int descriptor = kernel_socket(KERNEL_AF_UNIX, KERNEL_SOCK_STREAM | KERNEL_SOCK_CLOEXEC, 0);
    if (descriptor < 0)
    {
        return TESSERA_CONNECT_FAILED;
    }
    if (kernel_connect(descriptor, (const void *)&address, EMBED_SIZEOF(address)) == 0)
    {
        // Explicit cast keeps the descriptor, which is not negative here, as the word that the caller holds
        *link = (unsigned long long)descriptor;
        return TESSERA_CONNECT_MADE;
    }
    const int failure = kernel_error_last();
    kernel_close(descriptor);
    return ((failure == KERNEL_ENOENT) || (failure == KERNEL_ECONNREFUSED)) ? TESSERA_CONNECT_ABSENT
                                                                            : TESSERA_CONNECT_FAILED;
}

// the facts of the folder that holds `path`, its name cut at its last separator: 1, or 0 where it is no folder, a
// link, or not there
static int tessera_folder_of(const char *path, char *folder, KernelFacts *facts)
{
    const embed_word length = EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = path, .cap = PLATFORM_TEXT_TO_TERMINATOR);
    const char *const separator =
        EMBED_CALL(cellul.chr_last, CatenaFinitaCfg, .src = path, .cap = length, .byte = (embed_u8)'/');
    // the cut keeps the separator, as the folder's length is the cut less one
    const embed_word cut = (separator != EMBED_NULL) ? ((embed_word)(separator - path) + 1u) : 0u;
    // a path with no folder, or the root alone, holds no folder that the check reads
    if ((cut <= 1u) || (cut > PLATFORM_ENVIRONMENT_PATH_BYTES))
    {
        return 0;
    }
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = folder, .src = path, .bytes = cut - 1u);
    folder[cut - 1u] = '\0';
    return (kernel_lstat(folder, facts) == 0) && KERNEL_S_ISDIR(facts->st_mode);
}

int tessera_link_trusted(unsigned long long link, const char *endpoint)
{
    unsigned int answering = 0u;
    char folder[PLATFORM_ENVIRONMENT_PATH_BYTES];
    char parent[PLATFORM_ENVIRONMENT_PATH_BYTES];
    KernelFacts held;
    KernelFacts holder;
    if (!platform_socket_peer_user(tessera_link_descriptor(link), &answering) ||
        !tessera_folder_of(endpoint, folder, &held) || !tessera_folder_of(folder, parent, &holder))
    {
        return 0;
    }
    // The folder of the endpoint is the daemon's: its owner is the user of the process that answers, and no other user
    // writes it. Root or this user alone writes the folder above it. No other user can then put it there
    const unsigned int written_by_others = 022u;
    const unsigned int own = kernel_getuid();
    return ((unsigned int)held.st_uid == answering) && (((unsigned int)held.st_mode & written_by_others) == 0u) &&
           (((unsigned int)holder.st_uid == 0u) || ((unsigned int)holder.st_uid == own)) &&
           (((unsigned int)holder.st_mode & written_by_others) == 0u);
}

int tessera_link_written(unsigned long long link, const unsigned char *bytes, unsigned int size)
{
    unsigned int sent = 0u;
    int ok = 1;
    while (ok && (sent < size))
    {
        const kernel_ssize moved = kernel_write(tessera_link_descriptor(link), bytes + sent, size - sent);
        if ((moved < 0) && (kernel_error_last() == KERNEL_EINTR))
        {
            continue;
        }
        ok = moved > 0;
        // a count of bytes moved is positive and at max the bytes that remain
        sent += ok ? (unsigned int)moved : 0u;
    }
    return ok;
}

int tessera_link_read(unsigned long long link, unsigned char *bytes, unsigned int size)
{
    unsigned int got = 0u;
    while (got < size)
    {
        const kernel_ssize moved = kernel_read(tessera_link_descriptor(link), bytes + got, size - got);
        if ((moved < 0) && (kernel_error_last() == KERNEL_EINTR))
        {
            continue;
        }
        if (moved <= 0)
        {
            return 0;
        }
        // a count of bytes moved is positive and at max the bytes that remain
        got += (unsigned int)moved;
    }
    return 1;
}

int tessera_link_readable(unsigned long long link, unsigned long long deadline)
{
    for (;;)
    {
        const unsigned long long now = platform_clock_ns() / 1000ULL;
        if (now >= deadline)
        {
            return 0;
        }
        const unsigned long long left = ((deadline - now) + 999ULL) / 1000ULL;
        KernelWait watched = {tessera_link_descriptor(link), KERNEL_POLLIN, 0};
        // the bound keeps the milliseconds left below 2^31 here, and they narrow to int exactly
        const int ready = kernel_poll(&watched, 1u, (int)((left < 0x7FFFFFFFULL) ? left : 0x7FFFFFFFULL));
        if ((ready < 0) && (kernel_error_last() == KERNEL_EINTR))
        {
            continue;
        }
        if (ready < 0)
        {
            return -1;
        }
        if (ready > 0)
        {
            return 1;
        }
    }
}

int tessera_link_waiting(unsigned long long link, unsigned int bytes)
{
    (void)bytes;
    KernelWait watch;
    watch.fd = tessera_link_descriptor(link);
    watch.events = KERNEL_POLLIN;
    watch.revents = 0;
    return kernel_poll(&watch, 1u, 0) > 0;
}

void tessera_link_closed(unsigned long long link)
{
    if (link != TESSERA_LINK_NONE)
    {
        kernel_close(tessera_link_descriptor(link));
    }
}
#endif
