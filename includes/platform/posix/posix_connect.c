// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// posix_connect.c: a connection on Linux and macOS to the first address of a name that takes it. Each try has a time
// limit, and the delay of small writes is off. The file also has a clock to the microsecond, and a socket that listens
// on the loopback and takes connections
#include "../../base/system_calls/system_calls.h"
#include "../../text/messages/messages.h"
#include "memoria_operor/memoria_operor.h"

#if !defined(_WIN32)
#include "posix_kernel.h"

typedef struct
{
#if (!defined(_WIN32))
    const KernelAddressIp *address;
    unsigned int milliseconds;
#endif
} PosixConnectCtx;
// a connection made to one address within `milliseconds`, with the descriptor in no-wait mode for the wait alone. The
// return is the descriptor, or -1 where the address refused it or it took too long
EMBED_INLINE int connect_one(const PosixConnectCtx *args)
{
    const int made = kernel_socket(KERNEL_AF_INET, KERNEL_SOCK_STREAM, 0);
    if (made < 0)
    {
        return -1;
    }
    const int flags = kernel_fcntl(made, KERNEL_F_GETFL, 0);
    (void)kernel_fcntl(made, KERNEL_F_SETFL, flags | KERNEL_O_NONBLOCK);
    int connected = (kernel_connect(made, args->address, EMBED_SIZEOF(*args->address)) == 0);
    if (!connected && (kernel_error_last() == KERNEL_EINPROGRESS))
    {
        KernelWait waited = {made, KERNEL_POLLOUT, 0};
        int error = 0;
        kernel_socklen size = (kernel_socklen)EMBED_SIZEOF(error);
        connected = (kernel_poll(&waited, 1, (int)args->milliseconds) == 1) &&
                    (kernel_getsockopt(made, KERNEL_SOL_SOCKET, KERNEL_SO_ERROR, &error, &size) == 0) && (error == 0);
    }
    (void)kernel_fcntl(made, KERNEL_F_SETFL, flags);
    if (!connected)
    {
        kernel_close(made);
        return -1;
    }
    return made;
}

int platform_socket_connected_time(const ErrMsgCtx *args)
{
    unsigned long long *resolved = args->resolved;
    args->sock_out->handle = 0ULL;
    char service[16];
    VerbaLinea service_line = {service, EMBED_SIZEOF(service), 0ULL};
    mmgr_line_decimal(&service_line, args->port, 0u);
    mmgr_line_finish(&service_line);
    KernelAddressIp address;
    const unsigned long long began = clock_microseconds();
    const int named = kernel_host_address(args->host, args->port, &address) == 0;
    if (resolved != EMBED_NULL)
    {
        *resolved = clock_microseconds() - began;
    }
    if (!named)
    {
        const char *const where[2] = {args->host, service};
        command_line_message_put(&(MessageCfg){.id = "connect.no-address",
                                               .out = args->err_msg,
                                               .names = (const char *const[]){"host", "port"},
                                               .values = where,
                                               .count = 2u});
        return 0;
    }
    const int made = EMBED_CALL(connect_one, PosixConnectCtx, .address = &address, .milliseconds = args->milliseconds);
    if (made < 0)
    {
        const char *const where[2] = {args->host, service};
        command_line_message_put(&(MessageCfg){.id = "connect.refused-or-timed-out",
                                               .out = args->err_msg,
                                               .names = (const char *const[]){"host", "port"},
                                               .values = where,
                                               .count = 2u});
        return 0;
    }
    const int no_delay = 1;
    kernel_setsockopt(made, KERNEL_IPPROTO_TCP, KERNEL_TCP_NODELAY, &no_delay, EMBED_SIZEOF(no_delay));
    // a descriptor is not negative; one past it so that 0 is for none
    args->sock_out->handle = (unsigned long long)made + 1ULL;
    return 1;
}

int platform_socket_connected_within(const ErrMsgCtx *args)
{
    return EMBED_CALL(err_msg_internal.socket_connected_time, ErrMsgCtx, .sock_out = args->sock_out, .host = args->host,
                      .port = args->port, .milliseconds = args->milliseconds, .resolved = EMBED_NULL,
                      .err_msg = args->err_msg);
}

int command_line_socket_listening(const ErrMsgPortCtx *args)
{
    unsigned int *port = args->port_pointer;
    args->listener->handle = 0ULL;
    const int made = kernel_socket(KERNEL_AF_INET, KERNEL_SOCK_STREAM, 0);
    KernelAddressIp address;
    memor.set(&(MemoriaCfg){.dst = &address, .val = 0, .bytes = EMBED_SIZEOF(address)});
    address.sin_family = KERNEL_AF_INET;
    address.sin_addr.s_addr = kernel_htonl(KERNEL_INADDR_LOOPBACK);
    kernel_socklen size = (kernel_socklen)EMBED_SIZEOF(address);
    const int bound = (made >= 0) && (kernel_bind(made, (const struct sockaddr *)&address, size) == 0) &&
                      (kernel_getsockname(made, (struct sockaddr *)&address, &size) == 0) &&
                      (kernel_listen(made, 16) == 0);
    if (!bound)
    {
        if (made >= 0)
        {
            kernel_close(made);
        }
        mmgr_line_put(args->err_msg, command_line_message("connect.no-port-listened"));
        return 0;
    }
    *port = kernel_ntohs(address.sin_port);
    // a descriptor is not negative; one past it so that 0 is for none
    args->listener->handle = (unsigned long long)made + 1ULL;
    return 1;
}

int command_line_socket_accept(const ListenerCtx *args)
{
    args->peer->handle = 0ULL;
    // the handle is one past a descriptor, which an int stores
    const int made = (args->listener_read->handle != 0ULL)
                         ? kernel_accept((int)(args->listener_read->handle - 1ULL), EMBED_NULL, EMBED_NULL)
                         : -1;
    if (made < 0)
    {
        return 0;
    }
    // a descriptor is not negative; one past it so that 0 is for none
    args->peer->handle = (unsigned long long)made + 1ULL;
    return 1;
}

#endif
