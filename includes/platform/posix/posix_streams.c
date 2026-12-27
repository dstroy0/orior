// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// posix_streams.c: the streams of the remote mode on Linux and macOS, and its connections of TCP. A local socket
// listens in a folder that only the reader can open, and every stream reads and writes with no wait (platform.h)
#include "../platform_internal.h"
#include "cellularum_laboro/cellularum_laboro.h"
#include "memoria_operor/memoria_operor.h"
#include "platform_posix.h"

#if !defined(_WIN32)
#include "posix_kernel.h"

// the most streams that one wait reads
#define PLATFORM_WAITS_MAX 64u

// the descriptor `fd` set to read and write with no wait, and to close as a program starts
static void platform_stream_unwaited_fd(int fd)
{
    const int flags = kernel_fcntl(fd, KERNEL_F_GETFL, 0L);
    (void)kernel_fcntl(fd, KERNEL_F_SETFL, ((flags < 0) ? 0 : flags) | KERNEL_O_NONBLOCK);
    (void)kernel_fcntl(fd, KERNEL_F_SETFD, KERNEL_FD_CLOEXEC);
#if defined(KERNEL_SO_NOSIGPIPE)
    // a write to an end that the peer closed fails, and sends no signal
    const int on = 1;
    (void)kernel_setsockopt(fd, KERNEL_SOL_SOCKET, KERNEL_SO_NOSIGPIPE, &on, EMBED_SIZEOF(on));
#endif
}

// the address of the local socket at `path` into `address`: 1, or 0 where the path does not fit a socket's name
static int platform_local_address(const char *path, KernelAddressLocal *address)
{
    EMBED_CALL(memor.set, MemoriaCfg, .dst = address, .val = 0, .bytes = EMBED_SIZEOF(*address));
    address->sun_family = KERNEL_AF_UNIX;
    const embed_word length =
        EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = path, .cap = EMBED_SIZEOF(address->sun_path));
    if (length >= EMBED_SIZEOF(address->sun_path))
    {
        return 0;
    }
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = address->sun_path, .src = path, .bytes = length + 1u);
    return 1;
}

int platform_local_listened(const char *path, unsigned long long *listener)
{
    KernelAddressLocal address;
    if (!platform_local_address(path, &address))
    {
        return 0;
    }
    const int fd = kernel_socket(KERNEL_AF_UNIX, KERNEL_SOCK_STREAM, 0);
    if (fd < 0)
    {
        return 0;
    }
    (void)kernel_unlink(path);
    if ((kernel_bind(fd, (const struct sockaddr *)&address, EMBED_SIZEOF(address)) != 0) ||
        (kernel_listen(fd, 16) != 0) || (kernel_chmod(path, 0600) != 0))
    {
        (void)kernel_close(fd);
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
        fd = kernel_accept((int)listener, EMBED_NULL, EMBED_NULL);
    } while ((fd < 0) && (kernel_error_last() == KERNEL_EINTR));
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
    KernelAddressLocal address;
    if (!platform_local_address(path, &address))
    {
        return 0;
    }
    const int fd = kernel_socket(KERNEL_AF_UNIX, KERNEL_SOCK_STREAM, 0);
    if (fd < 0)
    {
        return 0;
    }
    if (kernel_connect(fd, (const struct sockaddr *)&address, EMBED_SIZEOF(address)) != 0)
    {
        (void)kernel_close(fd);
        return 0;
    }
    platform_stream_unwaited_fd(fd);
    // a descriptor that opened is not negative
    *stream = (unsigned long long)fd;
    return 1;
}

unsigned long long platform_standard_stream(int output)
{
    const int fd = output ? KERNEL_STDOUT : KERNEL_STDIN;
    const int flags = kernel_fcntl(fd, KERNEL_F_GETFL, 0L);
    (void)kernel_fcntl(fd, KERNEL_F_SETFL, ((flags < 0) ? 0 : flags) | KERNEL_O_NONBLOCK);
    // a standard descriptor is 0 or 1
    return (unsigned long long)fd;
}

long long platform_stream_read(unsigned long long stream, void *bytes, unsigned long long capacity)
{
    kernel_ssize got = -1;
    do
    {
        // the stream was a descriptor when the call stored it
        got = kernel_read((int)stream, bytes, (embed_word)capacity);
    } while ((got < 0) && (kernel_error_last() == KERNEL_EINTR));
    if (got > 0)
    {
        // a count of bytes at most `capacity`
        return (long long)got;
    }
    if ((got < 0) && ((kernel_error_last() == KERNEL_EAGAIN) || (kernel_error_last() == KERNEL_EWOULDBLOCK)))
    {
        return 0LL;
    }
    return -1LL;
}

long long platform_stream_written(unsigned long long stream, const void *bytes, unsigned long long size)
{
    KernelFacts about;
    // the stream was a descriptor when the call stored it
    const int fd = (int)stream;
    const int socketed = (kernel_fstat(fd, &about) == 0) && KERNEL_S_ISSOCK(about.st_mode);
#if defined(KERNEL_MSG_NOSIGNAL)
    const int flags = KERNEL_MSG_NOSIGNAL;
#else
    const int flags = 0;
#endif
    kernel_ssize wrote = -1;
    do
    {
        wrote = socketed ? kernel_send(fd, bytes, (embed_word)size, flags) : kernel_write(fd, bytes, (embed_word)size);
    } while ((wrote < 0) && (kernel_error_last() == KERNEL_EINTR));
    if (wrote >= 0)
    {
        // a count of bytes at most `size`
        return (long long)wrote;
    }
    return ((kernel_error_last() == KERNEL_EAGAIN) || (kernel_error_last() == KERNEL_EWOULDBLOCK)) ? 0LL : -1LL;
}

int platform_streams_waited(PlatformWait *waits, unsigned int count, unsigned long long milliseconds)
{
    KernelWait polled[PLATFORM_WAITS_MAX];
    const unsigned int retained = (count < PLATFORM_WAITS_MAX) ? count : PLATFORM_WAITS_MAX;
    for (unsigned int at = 0u; at < retained; at += 1u)
    {
        // the stream was a descriptor when the call stored it
        polled[at].fd = (int)waits[at].stream;
        polled[at].events = waits[at].write ? KERNEL_POLLOUT : KERNEL_POLLIN;
        polled[at].revents = 0;
        waits[at].ready = 0;
    }
    // a wait of at most a day, far below what an int counts
    const int wait = (int)((milliseconds < 86400000ULL) ? milliseconds : 86400000ULL);
    const int ready = kernel_poll(polled, (unsigned int)retained, wait);
    for (unsigned int at = 0u; (ready > 0) && (at < retained); at += 1u)
    {
        waits[at].ready = (polled[at].revents != 0) ? 1 : 0;
    }
    return ready > 0;
}

void platform_stream_closed(unsigned long long stream)
{
    // the stream was a descriptor when the call stored it
    (void)kernel_close((int)stream);
}

int platform_tcp_begun(const char *host, unsigned int port, unsigned long long *stream)
{
    KernelAddressIp address;
    if (kernel_host_address(host, port, &address) != 0)
    {
        return 0;
    }
    const int fd = kernel_socket(KERNEL_AF_INET, KERNEL_SOCK_STREAM, 0);
    int begun = (fd >= 0);
    if (begun)
    {
        platform_stream_unwaited_fd(fd);
        const int no_delay = 1;
        (void)kernel_setsockopt(fd, KERNEL_IPPROTO_TCP, KERNEL_TCP_NODELAY, &no_delay, EMBED_SIZEOF(no_delay));
        const int connected = kernel_connect(fd, &address, EMBED_SIZEOF(address));
        begun = (connected == 0) || (kernel_error_last() == KERNEL_EINPROGRESS);
    }
    if (!begun)
    {
        if (fd >= 0)
        {
            (void)kernel_close(fd);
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
    const int flags = kernel_fcntl(fd, KERNEL_F_GETFL, 0L);
    (void)kernel_fcntl(fd, KERNEL_F_SETFL, ((flags < 0) ? 0 : flags) | KERNEL_O_NONBLOCK);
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
    kernel_ssize wrote = -1;
    do
    {
        wrote = kernel_write(platform_end_descriptor(write_end), bytes, (embed_word)size);
    } while ((wrote < 0) && (kernel_error_last() == KERNEL_EINTR));
    if (wrote >= 0)
    {
        return (long long)wrote;
    }
    return ((kernel_error_last() == KERNEL_EAGAIN) || (kernel_error_last() == KERNEL_EWOULDBLOCK)) ? 0LL : -1LL;
}

void platform_pipe_closed(unsigned long long end)
{
    (void)kernel_close(platform_end_descriptor(end));
}

int platform_tcp_joined(unsigned long long stream)
{
    // the stream was a descriptor when the call stored it
    KernelWait polled = {(int)stream, KERNEL_POLLOUT, 0};
    if (kernel_poll(&polled, 1u, 0) <= 0)
    {
        return 0;
    }
    int failure = 0;
    kernel_socklen size = EMBED_SIZEOF(failure);
    const int read = kernel_getsockopt((int)stream, KERNEL_SOL_SOCKET, KERNEL_SO_ERROR, &failure, &size);
    return ((read == 0) && (failure == 0)) ? 1 : -1;
}
#endif
