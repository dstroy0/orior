// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// windows_interface.c: the interface on Windows. It is a named pipe of the container's own, and it takes no one from
// another machine. The pipe opens for overlapped work. Then a read and a write go on at the same time on one end, and
// the call waits for each alone. An instance waits from the start. When a process joins an instance, the next
// instance starts, and the next process finds one ready
#include "../../base/system_calls/system_calls.h"
#include "../../network/interface/interface_calls.h"
#include "../../text/messages/messages.h"
#include "memoria_operor/memoria_operor.h"

#if defined(_WIN32)
#define NOMINMAX
#include <windows.h>

// the bytes that each instance of the pipe buffers one way. Then how long a process that joins waits while other
// processes hold every instance, in milliseconds
#define IPC_PIPE_CAPACITY 65536u
#define IPC_BUSY_WAIT 5000ULL

typedef struct
{
#if (defined(_WIN32))
    const IpcListener *listener;
    int first;
    HANDLE handle;
    HANDLE shut;
    int type;
    void *bytes;
    DWORD size;
    DWORD *moved;
    IpcEnd *end;
#endif
} WindowsInterfaceCtx;
// an instance of the listener's pipe made, the first where `first`: INVALID_HANDLE_VALUE where none was
EMBED_INLINE HANDLE ipc_instance(const WindowsInterfaceCtx *args)
{
    const DWORD mode = PIPE_ACCESS_DUPLEX | FILE_FLAG_OVERLAPPED | (args->first ? FILE_FLAG_FIRST_PIPE_INSTANCE : 0u);
    return CreateNamedPipeW(args->listener->name, mode,
                            PIPE_TYPE_BYTE | PIPE_READMODE_BYTE | PIPE_WAIT | PIPE_REJECT_REMOTE_CLIENTS,
                            PIPE_UNLIMITED_INSTANCES, IPC_PIPE_CAPACITY, IPC_PIPE_CAPACITY, 0u, EMBED_NULL);
}

// one overlapped operation on `handle` of the kind `type`: 0 a read, 1 a write, 2 a wait for a join. The call starts
// it, waits for it, and puts the bytes that it moved into `moved`. The return is 1, or 0 where it failed
static int ipc_overlap(const WindowsInterfaceCtx *args)
{
    void *bytes = args->bytes;
    DWORD *moved = args->moved;
    // a closed end takes no read or write. A read or a write that starts after the shut must not wait for data
    // that never comes
    if ((args->shut != EMBED_NULL) && (WaitForSingleObject(args->shut, 0u) == WAIT_OBJECT_0))
    {
        return 0;
    }
    OVERLAPPED work;
    memor.set(&(MemoriaCfg){.dst = &work, .val = 0, .bytes = EMBED_SIZEOF(work)});
    work.hEvent = CreateEventW(EMBED_NULL, TRUE, FALSE, EMBED_NULL);
    if (work.hEvent == EMBED_NULL)
    {
        return 0;
    }
    BOOL started;
    if (args->type == 0)
    {
        started = ReadFile(args->handle, bytes, args->size, EMBED_NULL, &work);
    }
    else if (args->type == 1)
    {
        started = WriteFile(args->handle, bytes, args->size, EMBED_NULL, &work);
    }
    else
    {
        started = ConnectNamedPipe(args->handle, &work);
    }
    if (!started)
    {
        const DWORD error = GetLastError();
        // a process that joined before the wait began needs no wait
        if ((args->type == 2) && (error == ERROR_PIPE_CONNECTED))
        {
            CloseHandle(work.hEvent);
            *moved = 0u;
            return 1;
        }
        if (error != ERROR_IO_PENDING)
        {
            CloseHandle(work.hEvent);
            return 0;
        }
    }
    if (args->shut != EMBED_NULL)
    {
        const HANDLE either[2] = {work.hEvent, args->shut};
        if (WaitForMultipleObjects(2u, either, FALSE, INFINITE) != WAIT_OBJECT_0)
        {
            // the end shut while the work waited: the call cancels the work and waits for the cancel before its
            // capacity goes
            (void)CancelIoEx(args->handle, &work);
            (void)GetOverlappedResult(args->handle, &work, moved, TRUE);
            CloseHandle(work.hEvent);
            return 0;
        }
    }
    const BOOL waited = GetOverlappedResult(args->handle, &work, moved, TRUE);
    CloseHandle(work.hEvent);
    return waited != FALSE;
}

// an end opened on `handle`, with the event that shuts it. The return is 1, or 0 where Windows gave no event, and
// then the call closes the handle
EMBED_INLINE int ipc_end_open(const WindowsInterfaceCtx *args)
{
    HANDLE handle = args->handle;
    const HANDLE shut = CreateEventW(EMBED_NULL, TRUE, FALSE, EMBED_NULL);
    if (shut == EMBED_NULL)
    {
        CloseHandle(handle);
        return 0;
    }
    args->end->handle = (unsigned long long)(embed_word)handle;
    args->end->shut = (unsigned long long)(embed_word)shut;
    args->end->open = 1;
    return 1;
}

int ipc_listening(const IpcListenerAddressCtx *args)
{
    unsigned char secret[8];
    if (!EMBED_CALL(size_bytes_internal.random_bytes, SizeBytesCtx, .bytes_out = secret, .size = EMBED_SIZEOF(secret)))
    {
        mmgr_line_put(args->err_msg, command_line_message("interface.no-secret"));
        return 0;
    }
    VerbaLinea named = {args->address, PATH_MAX_LEN, 0ULL};
    mmgr_line_put(&named, "\\\\.\\pipe\\orior-comms-");
    mmgr_line_decimal(&named, process_own(), 1u);
    mmgr_line_ch(&named, '-');
    for (unsigned int at = 0u; at < EMBED_SIZEOF(secret); at += 1u)
    {
        mmgr_line_ch(&named, "0123456789abcdef"[secret[at] >> 4u]);
        mmgr_line_ch(&named, "0123456789abcdef"[secret[at] & 15u]);
    }
    mmgr_line_finish(&named);
    (void)MultiByteToWideChar(CP_UTF8, 0u, args->address, -1, args->listener->name, PATH_MAX_LEN);
    const HANDLE waiting = EMBED_CALL(ipc_instance, WindowsInterfaceCtx, .listener = args->listener, .first = 1);
    const DWORD error = GetLastError();
    args->listener->waiting = (unsigned long long)(embed_word)waiting;
    if (waiting == INVALID_HANDLE_VALUE)
    {
        const unsigned long long code = error;
        command_line_message_put(&(MessageCfg){.id = "interface.pipe-not-created",
                                               .out = args->err_msg,
                                               .number_names = (const char *const[]){"code"},
                                               .numbers = &code,
                                               .number_count = 1u});
        return 0;
    }
    return 1;
}

int ipc_accept(const IpcListenerCtx *args)
{
    int *has_peer = args->has_peer;
    unsigned int *peer = args->peer;
    // the handle of the instance that waits had the width of a pointer when the call stored it
    const HANDLE joined = (HANDLE)(embed_word)args->listener->waiting;
    DWORD moved = 0u;
    const int joining = EMBED_CALL(ipc_overlap, WindowsInterfaceCtx, .handle = joined, .shut = EMBED_NULL, .type = 2,
                                   .bytes = EMBED_NULL, .size = 0u, .moved = &moved);
    const DWORD error = GetLastError();
    // the next instance waits for the process after, whether a process joined this one or not
    args->listener->waiting = (unsigned long long)(embed_word)EMBED_CALL(ipc_instance, WindowsInterfaceCtx,
                                                                         .listener = args->listener, .first = 0);
    if (!joining)
    {
        CloseHandle(joined);
        const unsigned long long code = error;
        command_line_message_put(&(MessageCfg){.id = "interface.no-process-joined",
                                               .out = args->err_msg,
                                               .number_names = (const char *const[]){"code"},
                                               .numbers = &code,
                                               .number_count = 1u});
        return 0;
    }
    ULONG id = 0u;
    *has_peer = (GetNamedPipeClientProcessId(joined, &id) != FALSE);
    *peer = (unsigned int)id;
    if (!EMBED_CALL(ipc_end_open, WindowsInterfaceCtx, .end = args->end, .handle = joined))
    {
        mmgr_line_put(args->err_msg, command_line_message("interface.no-event"));
        return 0;
    }
    return 1;
}

int ipc_connect(const IpcCtx *args)
{
    wchar_t name[PATH_MAX_LEN];
    (void)MultiByteToWideChar(CP_UTF8, 0u, args->address_read, -1, name, PATH_MAX_LEN);
    const unsigned long long until = clock_milliseconds() + IPC_BUSY_WAIT;
    for (;;)
    {
        const HANDLE handle = CreateFileW(name, GENERIC_READ | GENERIC_WRITE, 0u, EMBED_NULL, OPEN_EXISTING,
                                          FILE_FLAG_OVERLAPPED, EMBED_NULL);
        if (handle != INVALID_HANDLE_VALUE)
        {
            if (!EMBED_CALL(ipc_end_open, WindowsInterfaceCtx, .end = args->end, .handle = handle))
            {
                mmgr_line_put(args->err_msg, command_line_message("interface.no-event"));
                return 0;
            }
            return 1;
        }
        const DWORD error = GetLastError();
        if ((error != ERROR_PIPE_BUSY) || (clock_milliseconds() >= until))
        {
            const unsigned long long code = error;
            command_line_message_put(&(MessageCfg){.id = "files.windows-error",
                                                   .out = args->err_msg,
                                                   .names = (const char *const[]){"path"},
                                                   .values = &args->address_read,
                                                   .count = 1u,
                                                   .number_names = (const char *const[]){"code"},
                                                   .numbers = &code,
                                                   .number_count = 1u});
            return 0;
        }
        (void)WaitNamedPipeW(name, 1000u);
    }
}

int ipc_read(const IpcEndBytesCtx *args)
{
    unsigned char *const into = (unsigned char *)args->bytes;
    for (unsigned long long at = 0ULL; at < args->size;)
    {
        DWORD moved = 0u;
        const unsigned long long left = args->size - at;
        // a piece is at max what a DWORD counts
        const DWORD piece = (left > 0x7fffffffULL) ? 0x7fffffffu : (DWORD)left;
        if (!EMBED_CALL(ipc_overlap, WindowsInterfaceCtx, .handle = (HANDLE)(embed_word)args->end->handle,
                        .shut = (HANDLE)(embed_word)args->end->shut, .type = 0, .bytes = into + at, .size = piece,
                        .moved = &moved) ||
            (moved == 0u))
        {
            return 0;
        }
        at += moved;
    }
    return 1;
}

int ipc_write(const IpcEndSizeCtx *args)
{
    // the region's handle is in the frame already: the pipe carries the frame alone
    const unsigned char *const from = (const unsigned char *)args->bytes_read;
    for (unsigned long long at = 0ULL; at < args->size;)
    {
        DWORD moved = 0u;
        const unsigned long long left = args->size - at;
        const DWORD piece = (left > 0x7fffffffULL) ? 0x7fffffffu : (DWORD)left;
        // the bytes are only read, as WriteFile takes them
        if (!EMBED_CALL(ipc_overlap, WindowsInterfaceCtx, .handle = (HANDLE)(embed_word)args->end->handle,
                        .shut = (HANDLE)(embed_word)args->end->shut, .type = 1,
                        .bytes = (void *)(embed_word)(from + at), .size = piece, .moved = &moved) ||
            (moved == 0u))
        {
            return 0;
        }
        at += moved;
    }
    return 1;
}

int ipc_descriptor(const IpcErrMsgCtx *args)
{
    (void)args;
    return -1;
}

void ipc_shut(const IpcCtx *args)
{
    if (args->end->open)
    {
        (void)SetEvent((HANDLE)(embed_word)args->end->shut);
        (void)CancelIoEx((HANDLE)(embed_word)args->end->handle, EMBED_NULL);
    }
}

void ipc_close(const IpcCtx *args)
{
    if (args->end->open)
    {
        CloseHandle((HANDLE)(embed_word)args->end->handle);
        CloseHandle((HANDLE)(embed_word)args->end->shut);
    }
    args->end->open = 0;
    args->end->handle = 0ULL;
    args->end->shut = 0ULL;
}

int ipc_dispatch(const IpcErrMsgRegionCtx *args)
{
    // the region's section, as a handle made in the process `to` where the call names one
    IpcTransfer transfer = {args->region->length, args->region->section};
    if (args->has_to && !EMBED_CALL(region_free, TransferCfg, .region_read = args->region, .process = args->to,
                                    .theirs = &transfer.handle, .err_msg = args->err_msg))
    {
        return 0;
    }
    mmgr_line_put_n(args->out, (const char *)&transfer, EMBED_SIZEOF(transfer));
    return 1;
}

int ipc_transferred_over(const IpcErrMsgCtx *args)
{
    return args->has_from
               ? EMBED_CALL(region_alloc, TransferRegionCfg, .region = args->region_out, .process = args->from,
                            .handle = args->handle, .length = args->length, .err_msg = args->err_msg)
               : EMBED_CALL(transfer_region.region_receive, TransferRegionCfg, .region = args->region_out,
                            .handle = args->handle, .length = args->length, .err_msg = args->err_msg);
}
#endif
