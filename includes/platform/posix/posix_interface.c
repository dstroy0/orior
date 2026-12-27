// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// posix_interface.c: the interface on Linux and macOS. The socket is in a folder that only the reader can open. The
// system reports the process at the other end of each connection. Each descriptor that comes with the bytes goes into
// a queue for the frame that names it
#include "../../base/pool/pool.h"
#include "../../base/system_calls/system_calls.h"
#include "../../network/interface/interface_calls.h"
#include "../../text/messages/messages.h"
#include "cellularum_laboro/cellularum_laboro.h"
#include "memoria_operor/memoria_operor.h"
#include "platform_posix.h"

#if !defined(_WIN32)
#include "posix_kernel.h"

typedef struct
{
#if (!defined(_WIN32))
    VerbaLinea *err_msg;
    const char *what;
    const char *path;
    KernelAddressLocal *address;
    IpcEnd *end;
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
    command_line_message_put(&(MessageCfg){.id = "system.error",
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
    memor.set(&(MemoriaCfg){.dst = args->address, .val = 0, .bytes = EMBED_SIZEOF(*args->address)});
    args->address->sun_family = KERNEL_AF_UNIX;
    if (cellul.len(&(CatenaFinitaCfg){.src = args->path, .cap = POOL_BYTES}) >= EMBED_SIZEOF(args->address->sun_path))
    {
        return 0;
    }
    memor.cpy(&(MemoriaCfg){.dst = args->address->sun_path,
                            .src = args->path,
                            .bytes = cellul.len(&(CatenaFinitaCfg){.src = args->path, .cap = POOL_BYTES}) + 1u});
    return 1;
}

// an end made of the socket `fd`, marked to close as a program starts
EMBED_INLINE void ipc_end_init(const PosixInterfaceCtx *args)
{
    (void)kernel_fcntl(args->fd, KERNEL_F_SETFD, KERNEL_FD_CLOEXEC);
#if defined(KERNEL_SO_NOSIGPIPE)
    // a write to an end the peer closed fails, and sends no signal, as MSG_NOSIGNAL has it for a system with no option
    const int on = 1;
    (void)kernel_setsockopt(args->fd, KERNEL_SOL_SOCKET, KERNEL_SO_NOSIGPIPE, &on, EMBED_SIZEOF(on));
#endif
    memor.set(&(MemoriaCfg){.dst = args->end, .val = 0, .bytes = EMBED_SIZEOF(*args->end)});
    args->end->handle = (unsigned long long)args->fd;
    args->end->open = 1;
}

int ipc_listening(const IpcListenerAddressCtx *args)
{
    unsigned char secret[8];
    char temporary[PATH_MAX_LEN];
    char name[96];
    char folder[PATH_MAX_LEN];
    if (!EMBED_CALL(size_bytes_internal.random_bytes, SizeBytesCtx, .bytes_out = secret, .size = EMBED_SIZEOF(secret)))
    {
        mmgr_line_put(args->err_msg, command_line_message("interface.no-secret"));
        return 0;
    }
    VerbaLinea named = {name, EMBED_SIZEOF(name), 0ULL};
    mmgr_line_put(&named, "orior-comms-");
    mmgr_line_decimal(&named, process_own(), 1u);
    mmgr_line_ch(&named, '-');
    for (unsigned int at = 0u; at < EMBED_SIZEOF(secret); at += 1u)
    {
        mmgr_line_ch(&named, "0123456789abcdef"[secret[at] >> 4u]);
        mmgr_line_ch(&named, "0123456789abcdef"[secret[at] & 15u]);
    }
    mmgr_line_finish(&named);
    EMBED_CALL(folder_internal.temp_folder, FolderCtx, .folder_out = temporary);
    EMBED_CALL(root_internal.full, JupyterRootCtx, .root = temporary, .relative = name, .joined = folder);
    if (kernel_mkdir(folder, 0700) != 0)
    {
        EMBED_CALL(ipc_fail, PosixInterfaceCtx, .err_msg = args->err_msg, .what = folder);
        return 0;
    }
    EMBED_CALL(root_internal.full, JupyterRootCtx, .root = folder, .relative = "interface", .joined = args->address);
    KernelAddressLocal bound;
    if (!EMBED_CALL(ipc_address, PosixInterfaceCtx, .path = args->address, .address = &bound))
    {
        const char *const named_path = args->address;
        command_line_message_put(&(MessageCfg){.id = "interface.path-too-long",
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
    if ((kernel_bind(fd, (const struct sockaddr *)&bound, EMBED_SIZEOF(bound)) != 0) || (kernel_listen(fd, 128) != 0))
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

int ipc_accept(const IpcListenerCtx *args)
{
    int *has_peer = args->has_peer;
    // the socket was a descriptor when the call stored it
    const int socket_fd = (int)args->listener->waiting;
    int fd = -1;
    do
    {
        fd = kernel_accept(socket_fd, EMBED_NULL, EMBED_NULL);
    } while ((fd < 0) && (kernel_error_last() == KERNEL_EINTR));
    if (fd < 0)
    {
        EMBED_CALL(ipc_fail, PosixInterfaceCtx, .err_msg = args->err_msg,
                   .what = command_line_message("interface.no-process-joined-what"));
        return 0;
    }
    EMBED_CALL(ipc_end_init, PosixInterfaceCtx, .end = args->end, .fd = fd);
    *has_peer = EMBED_CALL(ipc_peer, PosixInterfaceCtx, .fd = fd, .peer = args->peer);
    return 1;
}

int ipc_connect(const IpcCtx *args)
{
    KernelAddressLocal joined;
    if (!EMBED_CALL(ipc_address, PosixInterfaceCtx, .path = args->address_read, .address = &joined))
    {
        const char *const named_path = args->address_read;
        command_line_message_put(&(MessageCfg){.id = "interface.path-too-long",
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
    if (kernel_connect(fd, (const struct sockaddr *)&joined, EMBED_SIZEOF(joined)) != 0)
    {
        EMBED_CALL(ipc_fail, PosixInterfaceCtx, .err_msg = args->err_msg, .what = args->address_read);
        kernel_close(fd);
        return 0;
    }
    EMBED_CALL(ipc_end_init, PosixInterfaceCtx, .end = args->end, .fd = fd);
    return 1;
}

int ipc_read(const IpcEndBytesCtx *args)
{
    unsigned char *const into = (unsigned char *)args->bytes;
    for (unsigned long long at = 0ULL; at < args->size;)
    {
        const long long got =
            EMBED_CALL(socket_receive, TransferSocketCfg, .socket = (int)args->end->handle, .buffer = into + at,
                       .capacity = args->size - at, .pending = &args->end->pending);
        if (got <= 0LL)
        {
            return 0;
        }
        at += (unsigned long long)got;
    }
    return 1;
}

int ipc_write(const IpcEndSizeCtx *args)
{
    if (args->region != EMBED_NULL)
    {
        return EMBED_CALL(socket_sent_with, TransferSizeCfg, .socket = (int)args->end->handle,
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

int ipc_descriptor(const IpcErrMsgCtx *args)
{
    return EMBED_CALL(descriptor_alloc, TransferSocketCfg, .pending = &args->end->pending);
}

void ipc_shut(const IpcCtx *args)
{
    if (args->end->open)
    {
        (void)kernel_shutdown((int)args->end->handle, KERNEL_SHUT_RDWR);
    }
}

void ipc_close(const IpcCtx *args)
{
    if (args->end->open)
    {
        kernel_close((int)args->end->handle);
        EMBED_CALL(descriptors_close, TransferSocketCfg, .pending = &args->end->pending);
    }
    args->end->open = 0;
    args->end->handle = 0ULL;
}

int ipc_dispatch(const IpcErrMsgRegionCtx *args)
{
    // the region's descriptor goes with the frame, and the transfer names its length alone
    const IpcTransfer transfer = {args->region->length, 0ULL};
    mmgr_line_put_n(args->out, (const char *)&transfer, EMBED_SIZEOF(transfer));
    return 1;
}

int ipc_transferred_over(const IpcErrMsgCtx *args)
{
    const int fd = ipc_err_msg_internal.descriptor(args);
    if (fd < 0)
    {
        mmgr_line_put(args->err_msg, command_line_message("interface.no-region"));
        return 0;
    }
    return EMBED_CALL(transfer_region.region_receive, TransferRegionCfg, .region = args->region_out,
                      .handle = (unsigned long long)fd, .length = args->length, .err_msg = args->err_msg);
}
#endif
