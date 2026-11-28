// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// posix_streams.c: the streams of the remote mode on Linux and macOS, and its connections of TCP. A local socket listens
// in a folder that only the reader can open, and every stream reads and writes with no wait (platform.h)
#if !defined(_WIN32)
// the sockets, poll and fcntl are POSIX and the systems' own, outside strict C11. Each system reads the macro of its own
// name
#define _GNU_SOURCE
#define _DARWIN_C_SOURCE
#endif
#include "../platform_internal.h"
#include "platform_posix.h"
#include "cellularum_laboro/cellularum_laboro.h"
#include "memoria_operor/memoria_operor.h"

#if !defined(_WIN32)
#include <errno.h>
#include <fcntl.h>
#include <netdb.h>
#include <netinet/in.h>
#include <netinet/tcp.h>
#include <poll.h>
#include <sys/socket.h>
#include <sys/stat.h>
#include <sys/un.h>
#include <unistd.h>

// the most streams that one wait reads
#define PLATFORM_WAITS_MAX 64u

// the descriptor `fd` set to read and write with no wait, and to close as a program starts
static void platform_stream_unwaited_fd(int fd)
{
    const int flags = fcntl(fd, F_GETFL);
    (void)fcntl(fd, F_SETFL, ((flags < 0) ? 0 : flags) | O_NONBLOCK);
    (void)fcntl(fd, F_SETFD, FD_CLOEXEC);
#if defined(SO_NOSIGPIPE)
    // a write to an end that the peer closed fails, and sends no signal
    const int on = 1;
    (void)setsockopt(fd, SOL_SOCKET, SO_NOSIGPIPE, &on, sizeof(on));
#endif
}

// the address of the local socket at `path` into `address`: 1, or 0 where the path does not fit a socket's name
static int platform_local_address(const char *path, struct sockaddr_un *address)
{
    EMBED_CALL(memor.set, MemoriaCfg, .dst = address, .val = 0, .bytes = sizeof(*address));
    address->sun_family = AF_UNIX;
    const size_t length = EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = path, .cap = sizeof(address->sun_path));
    if (length >= sizeof(address->sun_path))
    {
        return 0;
    }
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = address->sun_path, .src = path, .bytes = length + 1u);
    return 1;
}

int platform_local_listened(const char *path, unsigned long long *listener)
{
    struct sockaddr_un address;
    if (!platform_local_address(path, &address))
    {
        return 0;
    }
    const int fd = socket(AF_UNIX, SOCK_STREAM, 0);
    if (fd < 0)
    {
        return 0;
    }
    (void)unlink(path);
    if ((bind(fd, (const struct sockaddr *)&address, sizeof(address)) != 0) || (listen(fd, 16) != 0) ||
        (chmod(path, 0600) != 0))
    {
        (void)close(fd);
        return 0;
    }
    platform_stream_unwaited_fd(fd);
    // a descriptor that opened is not negative
    *listener = (unsigned long long)fd;
    return 1;
}

int platform_local_accepted(unsigned long long listener, unsigned long long *stream)
{
    int fd = -1;
    do
    {
        // the listener was a descriptor when the call stored it
        fd = accept((int)listener, NULL, NULL);
    } while ((fd < 0) && (errno == EINTR));
    if (fd < 0)
    {
        return 0;
    }
    platform_stream_unwaited_fd(fd);
    // a descriptor that opened is not negative
    *stream = (unsigned long long)fd;
    return 1;
}

int platform_local_joined(const char *path, unsigned long long *stream)
{
    struct sockaddr_un address;
    if (!platform_local_address(path, &address))
    {
        return 0;
    }
    const int fd = socket(AF_UNIX, SOCK_STREAM, 0);
    if (fd < 0)
    {
        return 0;
    }
    if (connect(fd, (const struct sockaddr *)&address, sizeof(address)) != 0)
    {
        (void)close(fd);
        return 0;
    }
    platform_stream_unwaited_fd(fd);
    // a descriptor that opened is not negative
    *stream = (unsigned long long)fd;
    return 1;
}

unsigned long long platform_standard_stream(int output)
{
    const int fd = output ? STDOUT_FILENO : STDIN_FILENO;
    const int flags = fcntl(fd, F_GETFL);
    (void)fcntl(fd, F_SETFL, ((flags < 0) ? 0 : flags) | O_NONBLOCK);
    // a standard descriptor is 0 or 1
    return (unsigned long long)fd;
}

long long platform_stream_read(unsigned long long stream, void *bytes, unsigned long long capacity)
{
    ssize_t got = -1;
    do
    {
        // the stream was a descriptor when the call stored it
        got = read((int)stream, bytes, (size_t)capacity);
    } while ((got < 0) && (errno == EINTR));
    if (got > 0)
    {
        // a count of bytes at most `capacity`
        return (long long)got;
    }
    if ((got < 0) && ((errno == EAGAIN) || (errno == EWOULDBLOCK)))
    {
        return 0LL;
    }
    return -1LL;
}

long long platform_stream_written(unsigned long long stream, const void *bytes, unsigned long long size)
{
    struct stat about;
    // the stream was a descriptor when the call stored it
    const int fd = (int)stream;
    const int socketed = (fstat(fd, &about) == 0) && S_ISSOCK(about.st_mode);
#if defined(MSG_NOSIGNAL)
    const int flags = MSG_NOSIGNAL;
#else
    const int flags = 0;
#endif
    ssize_t wrote = -1;
    do
    {
        wrote = socketed ? send(fd, bytes, (size_t)size, flags) : write(fd, bytes, (size_t)size);
    } while ((wrote < 0) && (errno == EINTR));
    if (wrote >= 0)
    {
        // a count of bytes at most `size`
        return (long long)wrote;
    }
    return ((errno == EAGAIN) || (errno == EWOULDBLOCK)) ? 0LL : -1LL;
}

int platform_streams_waited(PlatformWait *waits, unsigned int count, unsigned long long milliseconds)
{
    struct pollfd polled[PLATFORM_WAITS_MAX];
    const unsigned int kept = (count < PLATFORM_WAITS_MAX) ? count : PLATFORM_WAITS_MAX;
    for (unsigned int at = 0u; at < kept; at += 1u)
    {
        // the stream was a descriptor when the call stored it
        polled[at].fd = (int)waits[at].stream;
        polled[at].events = waits[at].write ? POLLOUT : POLLIN;
        polled[at].revents = 0;
        waits[at].ready = 0;
    }
    // a wait of at most a day, far below what an int counts
    const int wait = (int)((milliseconds < 86400000ULL) ? milliseconds : 86400000ULL);
    const int ready = poll(polled, (nfds_t)kept, wait);
    for (unsigned int at = 0u; (ready > 0) && (at < kept); at += 1u)
    {
        waits[at].ready = (polled[at].revents != 0) ? 1 : 0;
    }
    return ready > 0;
}

void platform_stream_closed(unsigned long long stream)
{
    // the stream was a descriptor when the call stored it
    (void)close((int)stream);
}

int platform_tcp_begun(const char *host, unsigned int port, unsigned long long *stream)
{
    char service[16];
    VerbaLinea named = {service, sizeof(service), 0ULL};
    mmgr_line_decimal(&named, port, 1u);
    (void)mmgr_line_finish(&named);
    struct addrinfo hints;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &hints, .val = 0, .bytes = sizeof(hints));
    hints.ai_family = AF_UNSPEC;
    hints.ai_socktype = SOCK_STREAM;
    struct addrinfo *found = NULL;
    if ((getaddrinfo(host, service, &hints, &found) != 0) || (found == NULL))
    {
        return 0;
    }
    const int fd = socket(found->ai_family, found->ai_socktype, found->ai_protocol);
    int begun = (fd >= 0);
    if (begun)
    {
        platform_stream_unwaited_fd(fd);
        const int no_delay = 1;
        (void)setsockopt(fd, IPPROTO_TCP, TCP_NODELAY, &no_delay, sizeof(no_delay));
        // an address of the list that getaddrinfo gave, whose length it gave
        const int connected = connect(fd, found->ai_addr, found->ai_addrlen);
        begun = (connected == 0) || (errno == EINPROGRESS);
    }
    freeaddrinfo(found);
    if (!begun)
    {
        if (fd >= 0)
        {
            (void)close(fd);
        }
        return 0;
    }
    // a descriptor that opened is not negative
    *stream = (unsigned long long)fd;
    return 1;
}

// The descriptor of an end of a program's record, which holds its descriptor plus 1, as platform_posix_programs.c keeps
// it, and so 0 is no end
static int platform_end_descriptor(unsigned long long end)
{
    // Explicit cast reads the integer of the record back as the descriptor that the system gave
    return (int)(end - 1ULL);
}

void platform_pipe_unwaited(unsigned long long end)
{
    const int fd = platform_end_descriptor(end);
    const int flags = fcntl(fd, F_GETFL);
    (void)fcntl(fd, F_SETFL, ((flags < 0) ? 0 : flags) | O_NONBLOCK);
}

int platform_pipe_pair(unsigned long long *read_end, unsigned long long *write_end, int write_unwaited)
{
    int ends[2] = {-1, -1};
    if (!platform_pipe_made(ends))
    {
        return 0;
    }
    // each end in the form of an end of a program's record, its descriptor plus 1
    *read_end = (unsigned long long)ends[0] + 1ULL;
    *write_end = (unsigned long long)ends[1] + 1ULL;
    if (write_unwaited)
    {
        platform_pipe_unwaited(*write_end);
    }
    return 1;
}

long long platform_pipe_offered(unsigned long long write_end, const void *bytes, unsigned long long size)
{
    ssize_t wrote = -1;
    do
    {
        wrote = write(platform_end_descriptor(write_end), bytes, (size_t)size);
    } while ((wrote < 0) && (errno == EINTR));
    if (wrote >= 0)
    {
        return (long long)wrote;
    }
    return ((errno == EAGAIN) || (errno == EWOULDBLOCK)) ? 0LL : -1LL;
}

void platform_pipe_closed(unsigned long long end)
{
    (void)close(platform_end_descriptor(end));
}

int platform_tcp_joined(unsigned long long stream)
{
    // the stream was a descriptor when the call stored it
    struct pollfd polled = {(int)stream, POLLOUT, 0};
    if (poll(&polled, 1u, 0) <= 0)
    {
        return 0;
    }
    int failure = 0;
    socklen_t size = sizeof(failure);
    const int read = getsockopt((int)stream, SOL_SOCKET, SO_ERROR, &failure, &size);
    return ((read == 0) && (failure == 0)) ? 1 : -1;
}
#endif
