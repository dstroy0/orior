// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// posix_interface.c: the interface on Linux and macOS. The socket is in a folder that only the reader can open. The
// system reports the process at the other end of each connection. Each descriptor that comes with the bytes goes into
// a queue for the frame that names it
#include "../../../ui/cli/src/comms/interface_internal.h"
#include "../../messages/messages.h"
#include "platform_posix.h"
#include "memoria_operor/memoria_operor.h"
#include "cellularum_laboro/cellularum_laboro.h"
#include "../../pool/pool.h"
#include "../../system_calls/system_calls.h"

#if !defined(_WIN32)
#include "posix_kernel.h"

typedef struct
{
#if (!defined(_WIN32))
    VerbaLinea *err_msg;
    const char *what;
    const char *path;
    KernelAddressLocal *address;
    CliIpcEnd *end;
    int fd;
    unsigned int *peer;
#endif
} PosixInterfaceCtx;

// what the system reported of the last call that failed, after `what`
EMBED_INLINE void ipc_fail(const PosixInterfaceCtx *args)
{
    const int error = kernel_error_last();
    // the system's error numbers are above 0
    const unsigned long long code = (unsigned long long)error;
    cli_message_put(&(CliMessageCfg){.id = "system.error",
                                     .out = args->err_msg,
                                     .names = (const char *const[]){"what"},
                                     .values = &args->what,
                                     .count = 1u,
                                     .number_names = (const char *const[]){"code"},
                                     .numbers = &code,
                                     .number_count = 1u});
}

// the socket address of the path `path` into `address`: 1, or 0 where the path is longer than a socket's name fits
EMBED_INLINE int ipc_address(const PosixInterfaceCtx *args)
{
    memor.set(&(MemoriaCfg){.dst = args->address, .val = 0, .bytes = sizeof(*args->address)});
    args->address->sun_family = KERNEL_AF_UNIX;
    if (cellul.len(&(CatenaFinitaCfg){.src = args->path, .cap = CLI_POOL_BYTES}) >= sizeof(args->address->sun_path))
    {
        return 0;
    }
    memor.cpy(&(MemoriaCfg){.dst = args->address->sun_path,
                            .src = args->path,
                            .bytes = cellul.len(&(CatenaFinitaCfg){.src = args->path, .cap = CLI_POOL_BYTES}) + 1u});
    return 1;
}

// an end made of the socket `fd`, marked to close as a program starts
EMBED_INLINE void ipc_end_init(const PosixInterfaceCtx *args)
{
    (void)kernel_fcntl(args->fd, KERNEL_F_SETFD, KERNEL_FD_CLOEXEC);
#if defined(KERNEL_SO_NOSIGPIPE)
    // a write to an end the peer closed fails, and sends no signal, as MSG_NOSIGNAL has it for a system with no option
    const int on = 1;
    (void)kernel_setsockopt(args->fd, KERNEL_SOL_SOCKET, KERNEL_SO_NOSIGPIPE, &on, sizeof(on));
#endif
    memor.set(&(MemoriaCfg){.dst = args->end, .val = 0, .bytes = sizeof(*args->end)});
    args->end->handle = (unsigned long long)args->fd;
    args->end->open = 1;
}

int cli_ipc_listening(const CliIpcListenerAddressCtx *args)
{
    unsigned char secret[8];
    char temporary[CLI_PATH_MAX_LEN];
    char name[96];
    char folder[CLI_PATH_MAX_LEN];
    if (!EMBED_CALL(cli_size_bytes_internal.random_bytes, CliSizeBytesCtx, .bytes_out = secret, .size = sizeof(secret)))
    {
        mmgr_line_put(args->err_msg, cli_message("interface.no-secret"));
        return 0;
    }
    VerbaLinea named = {name, sizeof(name), 0ULL};
    mmgr_line_put(&named, "orior-comms-");
    mmgr_line_decimal(&named, cli_process_own(), 1u);
    mmgr_line_ch(&named, '-');
    for (unsigned int at = 0u; at < sizeof(secret); at += 1u)
    {
        mmgr_line_ch(&named, "0123456789abcdef"[secret[at] >> 4u]);
        mmgr_line_ch(&named, "0123456789abcdef"[secret[at] & 15u]);
    }
    mmgr_line_finish(&named);
    EMBED_CALL(cli_folder_internal.temp_folder, CliFolderCtx, .folder_out = temporary);
    EMBED_CALL(cli_root_internal.full, CliRootCtx, .root = temporary, .relative = name, .joined = folder);
    if (kernel_mkdir(folder, 0700) != 0)
    {
        EMBED_CALL(ipc_fail, PosixInterfaceCtx, .err_msg = args->err_msg, .what = folder);
        return 0;
    }
    EMBED_CALL(cli_root_internal.full, CliRootCtx, .root = folder, .relative = "interface", .joined = args->address);
    KernelAddressLocal bound;
    if (!EMBED_CALL(ipc_address, PosixInterfaceCtx, .path = args->address, .address = &bound))
    {
        const char *const named_path = args->address;
        cli_message_put(&(CliMessageCfg){.id = "interface.path-too-long",
                                         .out = args->err_msg,
                                         .names = (const char *const[]){"path"},
                                         .values = &named_path,
                                         .count = 1u});
        return 0;
    }
    const int fd = kernel_socket(KERNEL_AF_UNIX, KERNEL_SOCK_STREAM, 0);
    if (fd < 0)
    {
        EMBED_CALL(ipc_fail, PosixInterfaceCtx, .err_msg = args->err_msg, .what = args->address);
        return 0;
    }
    (void)kernel_fcntl(fd, KERNEL_F_SETFD, KERNEL_FD_CLOEXEC);
    if ((kernel_bind(fd, (const struct sockaddr *)&bound, sizeof(bound)) != 0) || (kernel_listen(fd, 128) != 0))
    {
        EMBED_CALL(ipc_fail, PosixInterfaceCtx, .err_msg = args->err_msg, .what = args->address);
        kernel_close(fd);
        return 0;
    }
    // a descriptor that opened is not negative
    args->listener->waiting = (unsigned long long)fd;
    return 1;
}

// the process at the other end of the socket `fd`, as the system reports: 1 with it into `peer`, or 0 where it does not
EMBED_INLINE int ipc_peer(const PosixInterfaceCtx *args)
{
    return platform_socket_peer(args->fd, args->peer);
}

int cli_ipc_accept(const CliIpcListenerCtx *args)
{
    int *has_peer = args->has_peer;
    // the socket was a descriptor when the call stored it
    const int socket_fd = (int)args->listener->waiting;
    int fd = -1;
    do
    {
        fd = kernel_accept(socket_fd, NULL, NULL);
    } while ((fd < 0) && (kernel_error_last() == KERNEL_EINTR));
    if (fd < 0)
    {
        EMBED_CALL(ipc_fail, PosixInterfaceCtx, .err_msg = args->err_msg,
                   .what = cli_message("interface.no-process-joined-what"));
        return 0;
    }
    EMBED_CALL(ipc_end_init, PosixInterfaceCtx, .end = args->end, .fd = fd);
    *has_peer = EMBED_CALL(ipc_peer, PosixInterfaceCtx, .fd = fd, .peer = args->peer);
    return 1;
}

int cli_ipc_connect(const CliIpcCtx *args)
{
    KernelAddressLocal joined;
    if (!EMBED_CALL(ipc_address, PosixInterfaceCtx, .path = args->address_read, .address = &joined))
    {
        const char *const named_path = args->address_read;
        cli_message_put(&(CliMessageCfg){.id = "interface.path-too-long",
                                         .out = args->err_msg,
                                         .names = (const char *const[]){"path"},
                                         .values = &named_path,
                                         .count = 1u});
        return 0;
    }
    const int fd = kernel_socket(KERNEL_AF_UNIX, KERNEL_SOCK_STREAM, 0);
    if (fd < 0)
    {
        EMBED_CALL(ipc_fail, PosixInterfaceCtx, .err_msg = args->err_msg, .what = args->address_read);
        return 0;
    }
    if (kernel_connect(fd, (const struct sockaddr *)&joined, sizeof(joined)) != 0)
    {
        EMBED_CALL(ipc_fail, PosixInterfaceCtx, .err_msg = args->err_msg, .what = args->address_read);
        kernel_close(fd);
        return 0;
    }
    EMBED_CALL(ipc_end_init, PosixInterfaceCtx, .end = args->end, .fd = fd);
    return 1;
}

int cli_ipc_read(const CliIpcEndBytesCtx *args)
{
    unsigned char *const into = (unsigned char *)args->bytes;
    for (unsigned long long at = 0ULL; at < args->size;)
    {
        const long long got =
            EMBED_CALL(cli_socket_receive, CliTransferSocketCfg, .socket = (int)args->end->handle, .buffer = into + at,
                       .capacity = args->size - at, .pending = &args->end->pending);
        if (got <= 0LL)
        {
            return 0;
        }
        at += (unsigned long long)got;
    }
    return 1;
}

int cli_ipc_write(const CliIpcEndSizeCtx *args)
{
    if (args->region != NULL)
    {
        return EMBED_CALL(cli_socket_sent_with, CliTransferSizeCfg, .socket = (int)args->end->handle,
                          .frame = args->bytes_read, .size = args->size, .fd = (int)args->region->section);
    }
    const unsigned char *const from = (const unsigned char *)args->bytes_read;
#if defined(KERNEL_MSG_NOSIGNAL)
    const int flags = KERNEL_MSG_NOSIGNAL;
#else
    const int flags = 0;
#endif
    for (unsigned long long at = 0ULL; at < args->size;)
    {
        const kernel_ssize wrote = kernel_send((int)args->end->handle, from + at, (embed_word)(args->size - at), flags);
        if ((wrote < 0) && (kernel_error_last() == KERNEL_EINTR))
        {
            continue;
        }
        if (wrote <= 0)
        {
            return 0;
        }
        at += (unsigned long long)wrote;
    }
    return 1;
}

int cli_ipc_descriptor(const CliIpcErrMsgCtx *args)
{
    return EMBED_CALL(cli_descriptor_alloc, CliTransferSocketCfg, .pending = &args->end->pending);
}

void cli_ipc_shut(const CliIpcCtx *args)
{
    if (args->end->open)
    {
        (void)kernel_shutdown((int)args->end->handle, KERNEL_SHUT_RDWR);
    }
}

void cli_ipc_close(const CliIpcCtx *args)
{
    if (args->end->open)
    {
        kernel_close((int)args->end->handle);
        EMBED_CALL(cli_descriptors_close, CliTransferSocketCfg, .pending = &args->end->pending);
    }
    args->end->open = 0;
    args->end->handle = 0ULL;
}

int cli_ipc_dispatch(const CliIpcErrMsgRegionCtx *args)
{
    // the region's descriptor goes with the frame, and the transfer names its length alone
    const CliIpcTransfer transfer = {args->region->length, 0ULL};
    mmgr_line_put_n(args->out, (const char *)&transfer, sizeof(transfer));
    return 1;
}

int cli_ipc_transferred_over(const CliIpcErrMsgCtx *args)
{
    const int fd = cli_ipc_err_msg_internal.descriptor(args);
    if (fd < 0)
    {
        mmgr_line_put(args->err_msg, cli_message("interface.no-region"));
        return 0;
    }
    return EMBED_CALL(cli_transfer_region.region_receive, CliTransferRegionCfg, .region = args->region_out,
                      .handle = (unsigned long long)fd, .length = args->length, .err_msg = args->err_msg);
}
#endif
