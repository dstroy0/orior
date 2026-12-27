// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// windows_streams.c: the streams of the remote mode on Windows. A stream is a socket of TCP that reads and writes with
// no wait. The far end of the remote mode runs on Linux and macOS, and so its local socket and its standard streams
// refuse here (platform.h)
#if defined(_WIN32)
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <winsock2.h>
#include <ws2tcpip.h>
#endif
#include "../platform_internal.h"
#include "memoria_operor/memoria_operor.h"

#if defined(_WIN32)
// the most streams that one wait reads
#define PLATFORM_WAITS_MAX 64u

// the sockets of the system started once: 1, or 0 where they did not start
static int platform_sockets_started(void)
{
    static int s_started;
    if (!s_started)
    {
        WSADATA data;
        s_started = (WSAStartup(MAKEWORD(2, 2), &data) == 0);
    }
    return s_started;
}

int platform_local_listened(const char *path, unsigned long long *listener)
{
    (void)path;
    *listener = 0ULL;
    return 0;
}

int platform_local_accepted(unsigned long long listener, unsigned long long *stream)
{
    (void)listener;
    *stream = 0ULL;
    return 0;
}

int platform_local_joined(const char *path, unsigned long long *stream)
{
    (void)path;
    *stream = 0ULL;
    return 0;
}

unsigned long long platform_standard_stream(int output)
{
    (void)output;
    return 0ULL;
}

long long platform_stream_read(unsigned long long stream, void *bytes, unsigned long long capacity)
{
    // a piece is at most what an int counts
    const int asked = (capacity > 0x7FFFFFFFULL) ? 0x7FFFFFFF : (int)capacity;
    // the stream was a socket when the call stored it
    const int got = recv((SOCKET)stream, (char *)bytes, asked, 0);
    if (got > 0)
    {
        return (long long)got;
    }
    return ((got < 0) && (WSAGetLastError() == WSAEWOULDBLOCK)) ? 0LL : -1LL;
}

long long platform_stream_written(unsigned long long stream, const void *bytes, unsigned long long size)
{
    // a piece is at most what an int counts
    const int asked = (size > 0x7FFFFFFFULL) ? 0x7FFFFFFF : (int)size;
    // the stream was a socket when the call stored it
    const int wrote = send((SOCKET)stream, (const char *)bytes, asked, 0);
    if (wrote >= 0)
    {
        return (long long)wrote;
    }
    return (WSAGetLastError() == WSAEWOULDBLOCK) ? 0LL : -1LL;
}

int platform_streams_waited(PlatformWait *waits, unsigned int count, unsigned long long milliseconds)
{
    WSAPOLLFD polled[PLATFORM_WAITS_MAX];
    const unsigned int retained = (count < PLATFORM_WAITS_MAX) ? count : PLATFORM_WAITS_MAX;
    for (unsigned int at = 0u; at < retained; at += 1u)
    {
        // the stream was a socket when the call stored it
        polled[at].fd = (SOCKET)waits[at].stream;
        polled[at].events = waits[at].write ? POLLWRNORM : POLLRDNORM;
        polled[at].revents = 0;
        waits[at].ready = 0;
    }
    // a wait of at most a day, far below what an int counts
    const int wait = (int)((milliseconds < 86400000ULL) ? milliseconds : 86400000ULL);
    const int ready = (retained == 0u) ? 0 : WSAPoll(polled, retained, wait);
    for (unsigned int at = 0u; (ready > 0) && (at < retained); at += 1u)
    {
        waits[at].ready = (polled[at].revents != 0) ? 1 : 0;
    }
    return ready > 0;
}

void platform_stream_closed(unsigned long long stream)
{
    // the stream was a socket when the call stored it
    (void)closesocket((SOCKET)stream);
}

int platform_tcp_begun(const char *host, unsigned int port, unsigned long long *stream)
{
    if (!platform_sockets_started())
    {
        return 0;
    }
    char service[16];
    VerbaLinea named = {service, EMBED_SIZEOF(service), 0ULL};
    mmgr_line_decimal(&named, port, 1u);
    (void)mmgr_line_finish(&named);
    struct addrinfo hints;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &hints, .val = 0, .bytes = EMBED_SIZEOF(hints));
    hints.ai_family = AF_UNSPEC;
    hints.ai_socktype = SOCK_STREAM;
    struct addrinfo *found = EMBED_NULL;
    if ((getaddrinfo(host, service, &hints, &found) != 0) || (found == EMBED_NULL))
    {
        return 0;
    }
    const SOCKET made = socket(found->ai_family, found->ai_socktype, found->ai_protocol);
    int begun = (made != INVALID_SOCKET);
    if (begun)
    {
        u_long unwaited = 1u;
        (void)ioctlsocket(made, FIONBIO, &unwaited);
        const BOOL no_delay = TRUE;
        (void)setsockopt(made, IPPROTO_TCP, TCP_NODELAY, (const char *)&no_delay, EMBED_SIZEOF(no_delay));
        // an address of the list that getaddrinfo gave, whose length it gave
        const int connected = connect(made, found->ai_addr, (int)found->ai_addrlen);
        begun = (connected == 0) || (WSAGetLastError() == WSAEWOULDBLOCK);
    }
    freeaddrinfo(found);
    if (!begun)
    {
        if (made != INVALID_SOCKET)
        {
            (void)closesocket(made);
        }
        return 0;
    }
    *stream = (unsigned long long)made;
    return 1;
}

void platform_pipe_unwaited(unsigned long long end)
{
    // A pipe of no name is a pipe of the system's named pipes, and the mode of no wait holds for its write end
    DWORD mode = PIPE_READMODE_BYTE | PIPE_NOWAIT;
    // Explicit cast reads the integer of the end back as its handle
    (void)SetNamedPipeHandleState((HANDLE)(embed_address)end, &mode, EMBED_NULL, EMBED_NULL);
}

// the bytes that the system holds in a pipe of the remote mode, beyond which a write with no wait takes none
#define PLATFORM_PIPE_BYTES (1u << 20u)

int platform_pipe_pair(unsigned long long *read_end, unsigned long long *write_end, int write_unwaited)
{
    HANDLE reader = EMBED_NULL;
    HANDLE writer = EMBED_NULL;
    // no end of the pipe goes to a program that this process starts
    SECURITY_ATTRIBUTES retained = {EMBED_SIZEOF(SECURITY_ATTRIBUTES), EMBED_NULL, FALSE};
    if (!CreatePipe(&reader, &writer, &retained, PLATFORM_PIPE_BYTES))
    {
        return 0;
    }
    // A pipe of no name is a pipe of the system's named pipes, and the mode of no wait holds for its write end
    DWORD mode = PIPE_READMODE_BYTE | PIPE_NOWAIT;
    if (write_unwaited)
    {
        (void)SetNamedPipeHandleState(writer, &mode, EMBED_NULL, EMBED_NULL);
    }
    // Explicit cast keeps each handle as the integer that the platform's ends hold
    *read_end = (unsigned long long)(embed_address)reader;
    *write_end = (unsigned long long)(embed_address)writer;
    return 1;
}

long long platform_pipe_offered(unsigned long long write_end, const void *bytes, unsigned long long size)
{
    // a piece is at most what a DWORD counts
    const DWORD asked = (size > 0x7FFFFFFFULL) ? 0x7FFFFFFFu : (DWORD)size;
    DWORD wrote = 0u;
    // Explicit cast reads the integer of the end back as its handle
    if (!WriteFile((HANDLE)(embed_address)write_end, bytes, asked, &wrote, EMBED_NULL))
    {
        const DWORD failure = GetLastError();
        return ((failure == ERROR_NO_DATA) || (failure == ERROR_BROKEN_PIPE)) ? -1LL : 0LL;
    }
    return (long long)wrote;
}

void platform_pipe_closed(unsigned long long end)
{
    // Explicit cast reads the integer of the end back as its handle
    (void)CloseHandle((HANDLE)(embed_address)end);
}

int platform_tcp_joined(unsigned long long stream)
{
    // the stream was a socket when the call stored it
    WSAPOLLFD polled = {(SOCKET)stream, POLLWRNORM, 0};
    if (WSAPoll(&polled, 1u, 0) <= 0)
    {
        return 0;
    }
    int failure = 0;
    int size = (int)EMBED_SIZEOF(failure);
    const int read = getsockopt((SOCKET)stream, SOL_SOCKET, SO_ERROR, (char *)&failure, &size);
    return ((read == 0) && (failure == 0) && ((polled.revents & (POLLERR | POLLHUP)) == 0)) ? 1 : -1;
}
#endif
