// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// posix_container.c: the command line's calls on the POSIX systems. The container is this process and every process
// under it in the system's list, less what it started outside. Each member is its own process group. The calls end
// every member, first by request and then by force. They also give this process's folder, words and sockets. Each
// system lists its processes, reads this program's path and words, and copies with raised rights in its own file
// (linux/linux_container.c, macos/macos_container.c)
#include "../../base/callback_cfg/callback_cfg.h"
#include "../../base/container/container.h"
#include "../../base/system_calls/query_calls.h"
#include "../../base/system_calls/system_calls.h"
#include "../../platform/posix/posix_systems.h"
#include "../../program/command_line/command_line_calls.h"
#include "../../text/messages/messages.h"
#include "../../text/parsers/line_read.h"
#include "memoria_operor/memoria_operor.h"

#if !defined(_WIN32)
#include "../../platform/posix/posix_kernel.h"
#include "../../text/text.h"

int container_init(void)
{
    return 1;
}

unsigned int platform_container_members(const IdsCtx *args)
{
    unsigned int capacity = args->capacity_u32;
    static Process s_all[PROCESSES_MAX];
    static unsigned int s_found[PROCESSES_MAX];
    const unsigned int all = EMBED_CALL(capacity_processes_internal.processes_list, CapacityProcessesCtx,
                                        .processes = s_all, .capacity_u32 = PROCESSES_MAX);
    const unsigned int found = EMBED_CALL(container_root.descendants, ContainerRootCfg, .root = process_own(),
                                          .parents = s_all, .count = all, .found = s_found, .capacity = PROCESSES_MAX);
    unsigned int count = 0u;
    unsigned int at = 0u;
    while ((at < found) && (count < capacity))
    {
        const int outside =
            started_outside_under(&(ContainerRootIdCfg){.id = s_found[at], .parents = s_all, .count = all});
        if (!outside)
        {
            args->ids[count] = s_found[at];
            count += 1u;
        }
        at += 1u;
    }
    return count;
}

void container_members_end(void)
{
    static unsigned int s_ids[PROCESSES_MAX];
    const unsigned int count =
        EMBED_CALL(ids_internal.container_members, IdsCtx, .ids = s_ids, .capacity_u32 = PROCESSES_MAX);
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        // kill takes any process id and signal number, and reports by its answer whether the process was there
        kernel_kill((kernel_pid)s_ids[at], KERNEL_SIGTERM);
    }
    EMBED_CALL(query_milliseconds_internal.pause, QueryMillisecondsCtx, .milliseconds = 300u);
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        kernel_kill((kernel_pid)s_ids[at], KERNEL_SIGKILL);
    }
}

int errors_terminal(void)
{
    return kernel_isatty(2);
}

int output_terminal(void)
{
    return kernel_isatty(1);
}

// a pipe handle is the descriptor and one, as the spawn entries read it
unsigned long long standard_input(void)
{
    return 1ULL;
}

int platform_machine_name(VerbaLinea *out)
{
    char own[256];
    own[0] = '\0';
    if (kernel_gethostname(own, EMBED_SIZEOF(own) - 1u) != 0)
    {
        return 0;
    }
    own[EMBED_SIZEOF(own) - 1u] = '\0';
    mmgr_line_put(out, own);
    return (own[0] != '\0') && mmgr_line_ok(out);
}

unsigned long long standard_output(void)
{
    return 2ULL;
}

unsigned int command_line_arguments(const CapacityCountCtx *args)
{
    if (args->supplied == EMBED_NULL)
    {
        return arguments_own_read(args->words_read, args->capacity_u32);
    }
    unsigned int reserved = 0u;
    for (int at = 1; (at < args->count_i32) && (reserved < args->capacity_u32); at += 1)
    {
        args->words_read[reserved] = args->supplied[at];
        reserved += 1u;
    }
    return reserved;
}

void console_let_go(void)
{
    // this system gives a program no console of its own to let go of
}

int platform_folder_current(const PathCapacityCtx *args)
{
    return kernel_getcwd(args->path_out, args->capacity_bytes) != EMBED_NULL;
}

int platform_file_runnable(const PathFileCtx *args)
{
    // whoever may read the file may run it, and no one gains a read
    KernelFacts st;
    return (kernel_stat(args->path, &st) == 0) &&
           (kernel_chmod(args->path, (st.st_mode & 07777u) |
                                         ((st.st_mode & (KERNEL_S_IRUSR | KERNEL_S_IRGRP | KERNEL_S_IROTH)) >> 2u)) ==
            0);
}

int platform_file_runs(const PathFileCtx *args)
{
    KernelFacts st;
    return (kernel_stat(args->path, &st) == 0) && ((st.st_mode & KERNEL_S_IXUSR) != 0u);
}

int platform_is_link(const PathFileCtx *args)
{
    KernelFacts st;
    return (kernel_lstat(args->path, &st) == 0) && KERNEL_S_ISLNK(st.st_mode);
}

int platform_socket_connect(const ErrMsgCtx *args)
{
    args->sock_out->handle = 0ULL;
    char service[16];
    VerbaLinea service_line = {service, EMBED_SIZEOF(service), 0ULL};
    mmgr_line_decimal(&service_line, args->port, 0u);
    mmgr_line_finish(&service_line);
    KernelAddressIp address;
    if (kernel_host_address(args->host, args->port, &address) != 0)
    {
        const char *const where[2] = {args->host, service};
        command_line_message_put(&(MessageCfg){.id = "connect.name-not-found",
                                               .out = args->err_msg,
                                               .names = (const char *const[]){"host", "port"},
                                               .values = where,
                                               .count = 2u});
        return 0;
    }
    int made = kernel_socket(KERNEL_AF_INET, KERNEL_SOCK_STREAM, 0);
    if ((made >= 0) && (kernel_connect(made, &address, EMBED_SIZEOF(address)) != 0))
    {
        kernel_close(made);
        made = -1;
    }
    if (made < 0)
    {
        const char *const where[2] = {args->host, service};
        command_line_message_put(&(MessageCfg){.id = "connect.refused",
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

int platform_socket_write(const BytesSizeCtx *args)
{
    const int fd = (int)(args->sock->handle - 1ULL);
    unsigned long long put = 0ULL;
    while (put < args->size)
    {
        const kernel_ssize sent = kernel_send(fd, (const char *)args->bytes + put, (embed_word)(args->size - put), 0);
        if (sent <= 0)
        {
            return 0;
        }
        put += (unsigned long long)sent;
    }
    return 1;
}

int platform_socket_read(const SizeBytesCtx *args)
{
    const int fd = (int)(args->sock->handle - 1ULL);
    unsigned long long got = 0ULL;
    while (got < args->size)
    {
        const kernel_ssize read = kernel_recv(fd, (char *)args->bytes_out + got, (embed_word)(args->size - got), 0);
        if (read <= 0)
        {
            return 0;
        }
        got += (unsigned long long)read;
    }
    return 1;
}

long long platform_socket_some(const CapacityCtx *args)
{
    const kernel_ssize read =
        kernel_recv((int)(args->sock->handle - 1ULL), (char *)args->bytes_out, (embed_word)args->capacity, 0);
    if (read > 0)
    {
        return (long long)read;
    }
    if (read == 0)
    {
        return SOCKET_CLOSED;
    }
    return ((kernel_error_last() == KERNEL_EAGAIN) || (kernel_error_last() == KERNEL_EWOULDBLOCK)) ? SOCKET_WAITED
                                                                                                   : SOCKET_FAILED;
}

void command_line_socket_wait(const SockCtx *args)
{
    KernelSpan wait = {(kernel_time)(args->milliseconds / 1000u), (long)((args->milliseconds % 1000u) * 1000u)};
    kernel_setsockopt((int)(args->sock->handle - 1ULL), KERNEL_SOL_SOCKET, KERNEL_SO_RCVTIMEO, &wait,
                      EMBED_SIZEOF(wait));
}

void command_line_socket_write_wait(const SockCtx *args)
{
    KernelSpan wait = {(kernel_time)(args->milliseconds / 1000u), (long)((args->milliseconds % 1000u) * 1000u)};
    kernel_setsockopt((int)(args->sock->handle - 1ULL), KERNEL_SOL_SOCKET, KERNEL_SO_SNDTIMEO, &wait,
                      EMBED_SIZEOF(wait));
}

void command_line_socket_end(const SockCtx *args)
{
    if (args->sock->handle != 0ULL)
    {
        kernel_shutdown((int)(args->sock->handle - 1ULL), KERNEL_SHUT_RDWR);
    }
}

void platform_socket_close(const ErrMsgCtx *args)
{
    if (args->sock_out->handle != 0ULL)
    {
        kernel_close((int)(args->sock_out->handle - 1ULL));
    }
    args->sock_out->handle = 0ULL;
}

int command_line_port_free(const ErrMsgPortCtx *args)
{
    unsigned int *port = args->port_pointer;
    const int made = kernel_socket(KERNEL_AF_INET, KERNEL_SOCK_STREAM, 0);
    KernelAddressIp address;
    memor.set(&(MemoriaCfg){.dst = &address, .val = 0, .bytes = EMBED_SIZEOF(address)});
    address.sin_family = KERNEL_AF_INET;
    address.sin_addr.s_addr = kernel_htonl(KERNEL_INADDR_LOOPBACK);
    kernel_socklen size = (kernel_socklen)EMBED_SIZEOF(address);
    const int bound = (made >= 0) && (kernel_bind(made, (const struct sockaddr *)&address, size) == 0) &&
                      (kernel_getsockname(made, (struct sockaddr *)&address, &size) == 0);
    if (made >= 0)
    {
        kernel_close(made);
    }
    if (!bound)
    {
        mmgr_line_put(args->err_msg, command_line_message("connect.no-port-bound"));
        return 0;
    }
    *port = kernel_ntohs(address.sin_port);
    return 1;
}

#endif
