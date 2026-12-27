// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// windows_connect.c: a connection on Windows to the first address of a name that takes it. Each try has a time
// limit, and the delay of small writes is off. The file also has a clock to the microsecond, and a socket that listens
// on the loopback and takes connections
#include "../../base/system_calls/system_calls.h"
#include "../../text/messages/messages.h"
#include "memoria_operor/memoria_operor.h"

#if defined(_WIN32)
#define NOMINMAX
#include <winsock2.h>
#include <ws2tcpip.h>

#include <windows.h>

typedef struct
{
#if (defined(_WIN32))
    const ADDRINFOA *address;
    unsigned int milliseconds;
#endif
} WindowsConnectCtx;
// a connection made to one address within `milliseconds`, with the socket in no-wait mode for the wait alone. The
// return is the socket, or INVALID_SOCKET where the address refused it or it took too long
EMBED_INLINE SOCKET connect_one(const WindowsConnectCtx *args)
{
    SOCKET made = socket(args->address->ai_family, args->address->ai_socktype, args->address->ai_protocol);
    if (made == INVALID_SOCKET)
    {
        return made;
    }
    u_long waiting = 1UL;
    (void)ioctlsocket(made, FIONBIO, &waiting);
    int connected = (connect(made, args->address->ai_addr, (int)args->address->ai_addrlen) == 0);
    if (!connected && (WSAGetLastError() == WSAEWOULDBLOCK))
    {
        fd_set writable;
        fd_set failed;
        FD_ZERO(&writable);
        FD_ZERO(&failed);
        FD_SET(made, &writable);
        FD_SET(made, &failed);
        struct timeval wait = {(long)(args->milliseconds / 1000u), (long)((args->milliseconds % 1000u) * 1000u)};
        connected = (select(0, EMBED_NULL, &writable, &failed, &wait) == 1) && FD_ISSET(made, &writable);
    }
    waiting = 0UL;
    (void)ioctlsocket(made, FIONBIO, &waiting);
    if (!connected)
    {
        closesocket(made);
        return INVALID_SOCKET;
    }
    return made;
}

// the sockets of the system started once: 1, or 0 where they did not start. Windows counts the starts of its
// sockets. Thus this start, beside the own start of windows.c, goes only as the process ends
static int connect_start(void)
{
    static int s_started;
    if (!s_started)
    {
        WSADATA data;
        s_started = (WSAStartup(MAKEWORD(2, 2), &data) == 0);
    }
    const int started = s_started;
    return started;
}

int command_line_socket_listening(const ErrMsgPortCtx *args)
{
    unsigned int *port = args->port_pointer;
    args->listener->handle = 0ULL;
    SOCKET made = connect_start() ? socket(AF_INET, SOCK_STREAM, IPPROTO_TCP) : INVALID_SOCKET;
    struct sockaddr_in address;
    memor.set(&(MemoriaCfg){.dst = &address, .val = 0, .bytes = EMBED_SIZEOF(address)});
    address.sin_family = AF_INET;
    address.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
    int size = (int)EMBED_SIZEOF(address);
    const int bound = (made != INVALID_SOCKET) && (bind(made, (const struct sockaddr *)&address, size) == 0) &&
                      (getsockname(made, (struct sockaddr *)&address, &size) == 0) && (listen(made, 16) == 0);
    if (!bound)
    {
        if (made != INVALID_SOCKET)
        {
            closesocket(made);
        }
        mmgr_line_put(args->err_msg, command_line_message("connect.no-port-listened"));
        return 0;
    }
    *port = ntohs(address.sin_port);
    // a socket is a pointer's width, which an unsigned long long stores; one past it so that 0 is for none
    args->listener->handle = (unsigned long long)made + 1ULL;
    return 1;
}

int command_line_socket_accept(const ListenerCtx *args)
{
    args->peer->handle = 0ULL;
    const SOCKET made = (args->listener_read->handle != 0ULL)
                            ? accept((SOCKET)(args->listener_read->handle - 1ULL), EMBED_NULL, EMBED_NULL)
                            : INVALID_SOCKET;
    if (made == INVALID_SOCKET)
    {
        return 0;
    }
    // a socket is a pointer's width, which an unsigned long long stores; one past it so that 0 is for none
    args->peer->handle = (unsigned long long)made + 1ULL;
    return 1;
}

int platform_socket_connected_time(const ErrMsgCtx *args)
{
    unsigned long long *resolved = args->resolved;
    args->sock_out->handle = 0ULL;
    char service[16];
    VerbaLinea service_line = {service, EMBED_SIZEOF(service), 0ULL};
    mmgr_line_decimal(&service_line, args->port, 0u);
    mmgr_line_finish(&service_line);
    (void)connect_start();
    ADDRINFOA hints;
    memor.set(&(MemoriaCfg){.dst = &hints, .val = 0, .bytes = EMBED_SIZEOF(hints)});
    hints.ai_family = AF_UNSPEC;
    hints.ai_socktype = SOCK_STREAM;
    ADDRINFOA *found = EMBED_NULL;
    const unsigned long long began = clock_microseconds();
    const int named = (getaddrinfo(args->host, service, &hints, &found) == 0) && (found != EMBED_NULL);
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
    SOCKET made = INVALID_SOCKET;
    for (const ADDRINFOA *address = found; (made == INVALID_SOCKET) && (address != EMBED_NULL);
         address = address->ai_next)
    {
        made = EMBED_CALL(connect_one, WindowsConnectCtx, .address = address, .milliseconds = args->milliseconds);
    }
    freeaddrinfo(found);
    if (made == INVALID_SOCKET)
    {
        const char *const where[2] = {args->host, service};
        command_line_message_put(&(MessageCfg){.id = "connect.refused-or-timed-out",
                                               .out = args->err_msg,
                                               .names = (const char *const[]){"host", "port"},
                                               .values = where,
                                               .count = 2u});
        return 0;
    }
    const BOOL no_delay = TRUE;
    setsockopt(made, IPPROTO_TCP, TCP_NODELAY, (const char *)&no_delay, EMBED_SIZEOF(no_delay));
    // a socket is a pointer's width, which an unsigned long long stores; one past it so that 0 is for none
    args->sock_out->handle = (unsigned long long)made + 1ULL;
    return 1;
}

int platform_socket_connected_within(const ErrMsgCtx *args)
{
    return EMBED_CALL(err_msg_internal.socket_connected_time, ErrMsgCtx, .sock_out = args->sock_out, .host = args->host,
                      .port = args->port, .milliseconds = args->milliseconds, .resolved = EMBED_NULL,
                      .err_msg = args->err_msg);
}

#endif
