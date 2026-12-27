// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// windows_transfer.c: a region of the transfer layer on Windows. The region is a section of the paging file, with a
// view in this process. DuplicateHandle makes its handle in another process, which can read it and cannot write it
#include "../../network/transfer/transfer.h"
#include "../../text/messages/messages.h"
#include "memoria_operor/memoria_operor.h"

#if defined(_WIN32)
#define NOMINMAX
#include <windows.h>

typedef struct
{
#if (defined(_WIN32))
    VerbaLinea *err_msg;
    const char *what;
    Region *region;
    HANDLE section;
    unsigned long long length;
#endif
} WindowsTransferCtx;

// the message `what` of the catalog, with the code that Windows reported of the last call that failed
EMBED_INLINE void transfer_fail(const WindowsTransferCtx *args)
{
    const unsigned long long error = GetLastError();
    command_line_message_put(&(MessageCfg){.id = args->what,
                                           .out = args->err_msg,
                                           .number_names = (const char *const[]){"code"},
                                           .numbers = &error,
                                           .number_count = 1u});
}

int platform_region_with(const TransferRegionBytesCfg *args)
{
    const void *bytes = args->bytes;
    memor.set(&(MemoriaCfg){.dst = args->region, .val = 0, .bytes = EMBED_SIZEOF(*args->region)});
    if (args->size > TRANSFER_MAX)
    {
        command_line_message_put(&(MessageCfg){.id = "transfer.region-too-large",
                                               .out = args->err_msg,
                                               .number_names = (const char *const[]){"bytes"},
                                               .numbers = &args->size,
                                               .number_count = 1u});
        return 0;
    }
    const unsigned long long capacity = (args->size > 0ULL) ? args->size : 1ULL;
    // the section's size given as its two halves, as Windows takes it
    const HANDLE section = CreateFileMappingW(INVALID_HANDLE_VALUE, EMBED_NULL, PAGE_READWRITE,
                                              (DWORD)(capacity >> 32u), (DWORD)(capacity & 0xffffffffULL), EMBED_NULL);
    if (section == EMBED_NULL)
    {
        EMBED_CALL(transfer_fail, WindowsTransferCtx, .err_msg = args->err_msg, .what = "transfer.region-not-made");
        return 0;
    }
    unsigned char *const view =
        (unsigned char *)MapViewOfFile(section, FILE_MAP_READ | FILE_MAP_WRITE, 0u, 0u, (SIZE_T)capacity);
    if (view == EMBED_NULL)
    {
        EMBED_CALL(transfer_fail, WindowsTransferCtx, .err_msg = args->err_msg, .what = "transfer.region-not-mapped");
        CloseHandle(section);
        return 0;
    }
    memor.cpy(&(MemoriaCfg){.dst = view, .src = bytes, .bytes = (embed_word)args->size});
    // the handle's value stored as a number, as the frame carries it
    args->region->section = (unsigned long long)(embed_word)section;
    args->region->view = view;
    args->region->length = args->size;
    args->region->mapped = 1;
    return 1;
}

int region_free(const TransferCfg *args)
{
    unsigned long long *theirs = args->theirs;
    VerbaLinea *err_msg = args->err_msg;
    const HANDLE target = OpenProcess(PROCESS_DUP_HANDLE, FALSE, args->process);
    if (target == EMBED_NULL)
    {
        const unsigned long long numbers[2] = {args->process, GetLastError()};
        command_line_message_put(&(MessageCfg){.id = "transfer.process-not-opened",
                                               .out = err_msg,
                                               .number_names = (const char *const[]){"process", "code"},
                                               .numbers = numbers,
                                               .number_count = 2u});
        return 0;
    }
    HANDLE made = EMBED_NULL;
    const BOOL supplied = DuplicateHandle(GetCurrentProcess(), (HANDLE)(embed_word)args->region_read->section, target,
                                          &made, FILE_MAP_READ, FALSE, 0u);
    const DWORD error = GetLastError();
    CloseHandle(target);
    if (!supplied)
    {
        const unsigned long long numbers[2] = {args->process, error};
        command_line_message_put(&(MessageCfg){.id = "transfer.region-not-given",
                                               .out = err_msg,
                                               .number_names = (const char *const[]){"process", "code"},
                                               .numbers = numbers,
                                               .number_count = 2u});
        return 0;
    }
    *theirs = (unsigned long long)(embed_word)made;
    return 1;
}

// the section `section` of this process, viewed for reads as a region of `length` bytes. The call closes the handle
// where the view is none
EMBED_INLINE int transfer_map(const WindowsTransferCtx *args)
{
    HANDLE section = args->section;
    unsigned long long length = args->length;
    memor.set(&(MemoriaCfg){.dst = args->region, .val = 0, .bytes = EMBED_SIZEOF(*args->region)});
    if (length > TRANSFER_MAX)
    {
        CloseHandle(section);
        command_line_message_put(&(MessageCfg){.id = "transfer.region-too-large",
                                               .out = args->err_msg,
                                               .number_names = (const char *const[]){"bytes"},
                                               .numbers = &length,
                                               .number_count = 1u});
        return 0;
    }
    // the system refuses a view longer than the section
    const unsigned char *const view =
        (const unsigned char *)MapViewOfFile(section, FILE_MAP_READ, 0u, 0u, (SIZE_T)((length > 0ULL) ? length : 1ULL));
    if (view == EMBED_NULL)
    {
        const DWORD error = GetLastError();
        CloseHandle(section);
        const unsigned long long numbers[2] = {length, error};
        command_line_message_put(&(MessageCfg){.id = "transfer.region-not-viewed",
                                               .out = args->err_msg,
                                               .number_names = (const char *const[]){"bytes", "code"},
                                               .numbers = numbers,
                                               .number_count = 2u});
        return 0;
    }
    args->region->section = (unsigned long long)(embed_word)section;
    args->region->view = view;
    args->region->length = length;
    args->region->mapped = 1;
    return 1;
}

int region_alloc(const TransferRegionCfg *args)
{
    Region *region = args->region;
    unsigned long long length = args->length;
    VerbaLinea *err_msg = args->err_msg;
    memor.set(&(MemoriaCfg){.dst = region, .val = 0, .bytes = EMBED_SIZEOF(*region)});
    const HANDLE source = OpenProcess(PROCESS_DUP_HANDLE, FALSE, args->process);
    if (source == EMBED_NULL)
    {
        const unsigned long long numbers[2] = {args->process, GetLastError()};
        command_line_message_put(&(MessageCfg){.id = "transfer.process-not-opened",
                                               .out = err_msg,
                                               .number_names = (const char *const[]){"process", "code"},
                                               .numbers = numbers,
                                               .number_count = 2u});
        return 0;
    }
    HANDLE own = EMBED_NULL;
    const BOOL reserved =
        DuplicateHandle(source, (HANDLE)(embed_word)args->handle, GetCurrentProcess(), &own, FILE_MAP_READ, FALSE, 0u);
    const DWORD error = GetLastError();
    CloseHandle(source);
    if (!reserved)
    {
        const unsigned long long numbers[2] = {args->process, error};
        command_line_message_put(&(MessageCfg){.id = "transfer.region-not-taken",
                                               .out = err_msg,
                                               .number_names = (const char *const[]){"process", "code"},
                                               .numbers = numbers,
                                               .number_count = 2u});
        return 0;
    }
    return EMBED_CALL(transfer_map, WindowsTransferCtx, .region = region, .section = own, .length = length,
                      .err_msg = err_msg);
}

int platform_region_receive(const TransferRegionCfg *args)
{
    return EMBED_CALL(transfer_map, WindowsTransferCtx, .region = args->region,
                      .section = (HANDLE)(embed_word)args->handle, .length = args->length, .err_msg = args->err_msg);
}

void platform_region_close(const TransferRegionBytesCfg *args)
{
    if (args->region->mapped)
    {
        UnmapViewOfFile(args->region->view);
        CloseHandle((HANDLE)(embed_word)args->region->section);
    }
    memor.set(&(MemoriaCfg){.dst = args->region, .val = 0, .bytes = EMBED_SIZEOF(*args->region)});
}
#endif
