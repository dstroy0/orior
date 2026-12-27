// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// posix_tessera_serve.c: the system's side of the tessera daemon on Linux and macOS. It holds the daemon's lock, its
// local socket and the socket that the service manager hands over. It holds the reads and the writes of each peer,
// and the uid of a peer
#include "../../compute/engine/engine_tessera_serve/engine_tessera_serve_calls.h"
#include "../platform.h"
#include "cellularum_laboro/cellularum_laboro.h"
#include "endian/endian.h"
#include "memoria_operor/memoria_operor.h"

#if (!defined(_WIN32))
#include "posix_kernel.h"

// the descriptor that a word holds
static int tessera_serve_descriptor(unsigned long long word)
{
    // Explicit cast takes the word back as the descriptor that it widened from
    return (int)word;
}

// the word that holds a descriptor
static unsigned long long tessera_serve_word(int descriptor)
{
    // Explicit cast keeps the descriptor, which is not negative, as the word that the caller holds
    return (unsigned long long)descriptor;
}

void tessera_serve_handed(TesseraServe *serve)
{
    int listening = -1;
    serve->handed = platform_socket_handed(&listening);
    serve->listening = serve->handed ? tessera_serve_word(listening) : 0ULL;
}

TesseraServeOpen tessera_serve_opened(TesseraServe *serve, const char *endpoint, const char *lock_path)
{
    serve->endpoint = endpoint;
    // the lock lasts as long as the process, and a second daemon finds it taken
    const int lock = (lock_path != EMBED_NULL) ? kernel_open(lock_path, KERNEL_O_RDWR | KERNEL_O_CREAT, 0600) : -1;
    if ((lock < 0) || (kernel_flock(lock, KERNEL_LOCK_EX | KERNEL_LOCK_NB) != 0))
    {
        return TESSERA_SERVE_LOCKED;
    }
    if (serve->handed)
    {
        return TESSERA_SERVE_OPENED;
    }
    KernelAddressLocal address;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &address, .bytes = EMBED_SIZEOF(address), .val = 0);
    address.sun_family = KERNEL_AF_UNIX;
    const embed_word length =
        EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = endpoint, .cap = PLATFORM_TEXT_TO_TERMINATOR);
    if (length >= EMBED_SIZEOF(address.sun_path))
    {
        return TESSERA_SERVE_LONG;
    }
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = address.sun_path, .src = endpoint, .bytes = length + 1u);
    // a daemon that answers at the system's socket, or systemd's socket, may occupy the path
    const int probe = kernel_socket(KERNEL_AF_UNIX, KERNEL_SOCK_STREAM, 0);
    const int answered = (probe >= 0) && (kernel_connect(probe, (const void *)&address, EMBED_SIZEOF(address)) == 0);
    if (probe >= 0)
    {
        kernel_close(probe);
    }
    if (answered)
    {
        return TESSERA_SERVE_ANSWERED;
    }
    kernel_unlink(endpoint);
    const int listening = kernel_socket(KERNEL_AF_UNIX, KERNEL_SOCK_STREAM, 0);
    KernelFacts facts;
    if ((listening < 0) || (kernel_bind(listening, (const void *)&address, EMBED_SIZEOF(address)) != 0) ||
        (kernel_listen(listening, KERNEL_SOMAXCONN) != 0) || (kernel_stat(endpoint, &facts) != 0))
    {
        return TESSERA_SERVE_UNBOUND;
    }
    serve->endpoint_device = (unsigned long long)facts.st_dev;
    serve->endpoint_inode = (unsigned long long)facts.st_ino;
    serve->listening = tessera_serve_word(listening);
    return TESSERA_SERVE_OPENED;
}

TesseraAccept tessera_serve_accepted(TesseraServe *serve, TesseraPeerLink *link, unsigned long long *pid)
{
    EMBED_CALL(memor.set, MemoriaCfg, .dst = link, .bytes = EMBED_SIZEOF(*link), .val = 0);
    *pid = 0ULL;
    const int accepted = kernel_accept(tessera_serve_descriptor(serve->listening), EMBED_NULL, EMBED_NULL);
    if (accepted < 0)
    {
        return TESSERA_ACCEPT_DROPPED;
    }
    // the peer's process, as the kernel reports it for the socket, and the wake of the peer's thread
    unsigned int named_pid = 0u;
    int wake[2] = {-1, -1};
    if (!platform_socket_peer(accepted, &named_pid) || (kernel_pipe2(wake, 0) != 0))
    {
        kernel_close(accepted);
        return TESSERA_ACCEPT_DROPPED;
    }
    kernel_fcntl(wake[0], KERNEL_F_SETFL, KERNEL_O_NONBLOCK);
    kernel_fcntl(wake[1], KERNEL_F_SETFL, KERNEL_O_NONBLOCK);
    link->stream = tessera_serve_word(accepted);
    link->wake_read = tessera_serve_word(wake[0]);
    link->wake_write = tessera_serve_word(wake[1]);
    *pid = (unsigned long long)named_pid;
    return TESSERA_ACCEPT_PEER;
}

void tessera_serve_refused(TesseraServe *serve)
{
    if (!serve->handed)
    {
        return;
    }
    const int listening = tessera_serve_descriptor(serve->listening);
    const int flags = kernel_fcntl(listening, KERNEL_F_GETFL, 0L);
    kernel_fcntl(listening, KERNEL_F_SETFL, flags | KERNEL_O_NONBLOCK);
    for (int waiting = kernel_accept(listening, EMBED_NULL, EMBED_NULL); waiting >= 0;
         waiting = kernel_accept(listening, EMBED_NULL, EMBED_NULL))
    {
        kernel_close(waiting);
    }
}

void tessera_serve_closed(const TesseraServe *serve)
{
    KernelFacts facts;
    const int ours = !serve->handed && (serve->endpoint != EMBED_NULL) && (kernel_stat(serve->endpoint, &facts) == 0) &&
                     ((unsigned long long)facts.st_dev == serve->endpoint_device) &&
                     ((unsigned long long)facts.st_ino == serve->endpoint_inode);
    if (ours)
    {
        kernel_unlink(serve->endpoint);
    }
}

int tessera_peer_user(const TesseraPeerLink *link, char tag[TESSERA_PEER_USER_TAG],
                      unsigned char name[TESSERA_PEER_USER_BYTES], unsigned int *bytes)
{
    *bytes = 0u;
    unsigned int user = 0u;
    if (!platform_socket_peer_user(tessera_serve_descriptor(link->stream), &user))
    {
        return 0;
    }
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = tag, .src = "uid", .bytes = TESSERA_PEER_USER_TAG);
    // the uid in the order of its bytes from the bottom, the same on every host
    (void)EMBED_CALL(parva_extremitas.wr, EndianCfg, .dst = name, .val = user, .width = MMGR_ENDIAN_32);
    *bytes = 4u;
    return 1;
}

int tessera_peer_reading_begun(TesseraPeerLink *link)
{
    (void)link;
    return 1;
}

TesseraPeerWait tessera_peer_waited(TesseraPeerLink *link, unsigned char *bytes, unsigned int capacity,
                                    unsigned int *moved)
{
    *moved = 0u;
    for (;;)
    {
        KernelWait watch[2];
        watch[0].fd = tessera_serve_descriptor(link->stream);
        watch[0].events = KERNEL_POLLIN;
        watch[0].revents = 0;
        watch[1].fd = tessera_serve_descriptor(link->wake_read);
        watch[1].events = KERNEL_POLLIN;
        watch[1].revents = 0;
        if (kernel_poll(watch, 2u, -1) < 0)
        {
            if (kernel_error_last() == KERNEL_EINTR)
            {
                continue;
            }
            return TESSERA_PEER_ENDED;
        }
        if (watch[1].revents != 0)
        {
            char drained[64];
            while (kernel_read(watch[1].fd, drained, EMBED_SIZEOF(drained)) > 0)
            {
                // each read drops the wakes that wait, and the loop ends at the first read that finds none
            }
            return TESSERA_PEER_WOKEN;
        }
        if (watch[0].revents == 0)
        {
            continue;
        }
        const kernel_ssize read = kernel_read(watch[0].fd, bytes, capacity);
        if ((read < 0) && (kernel_error_last() == KERNEL_EINTR))
        {
            continue;
        }
        if (read <= 0)
        {
            return TESSERA_PEER_ENDED;
        }
        // a count of bytes moved is positive and at max what the read asked for
        *moved = (unsigned int)read;
        return TESSERA_PEER_READ;
    }
}

void tessera_peer_reading_ended(TesseraPeerLink *link)
{
    (void)link;
}

int tessera_peer_written(const TesseraPeerLink *link, const unsigned char *bytes, unsigned int size)
{
    const int descriptor = tessera_serve_descriptor(link->stream);
    unsigned int sent = 0u;
    while (sent < size)
    {
        const kernel_ssize moved = kernel_send(descriptor, bytes + sent, size - sent, KERNEL_MSG_NOSIGNAL);
        if ((moved < 0) && (kernel_error_last() == KERNEL_EINTR))
        {
            continue;
        }
        if (moved <= 0)
        {
            return 0;
        }
        // a count of bytes moved is positive and at max the bytes that remain
        sent += (unsigned int)moved;
    }
    return 1;
}

void tessera_peer_woken(const TesseraPeerLink *link)
{
    const char byte = 1;
    const kernel_ssize woken = kernel_write(tessera_serve_descriptor(link->wake_write), &byte, 1u);
    (void)woken;
}

void tessera_peer_closed(const TesseraPeerLink *link)
{
    kernel_close(tessera_serve_descriptor(link->stream));
    kernel_close(tessera_serve_descriptor(link->wake_read));
    kernel_close(tessera_serve_descriptor(link->wake_write));
}

int tessera_service_dispatched(char *name, int count, char **arguments, int (*run)(int count, char **arguments),
                               void (*stop)(void))
{
    (void)name;
    (void)count;
    (void)arguments;
    (void)run;
    (void)stop;
    return -1;
}

void tessera_service_told(TesseraServiceState state, unsigned long long beat_microseconds)
{
    (void)state;
    (void)beat_microseconds;
}
#endif
