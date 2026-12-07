// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// windows_files.c: the command line's file sizes, moves and writes, and the wall clock on Windows
#include "../../../ui/cli/src/command_line/cli_internal.h"
#include "../../../ui/cli/src/messages/messages.h"
#include "../../../ui/cli/src/text/text.h"
#include "ascii_persona_bitorum/ascii_persona_bitorum.h"

#if defined(_WIN32)
#define NOMINMAX
#include <windows.h>

#include "platform_windows.h"

unsigned int cli_system_error(void)
{
    // the system's error codes are below what an unsigned int stores
    return (unsigned int)GetLastError();
}

unsigned long long cli_path_top(const CliPathCtx *args)
{
    const char *const path = args->path;
    if ((path[0] == '/') || (path[0] == '\\'))
    {
        return 1ULL;
    }
    if ((path[0] == '\0') || (path[1] != ':'))
    {
        return 0ULL;
    }
    return ((path[2] == '/') || (path[2] == '\\')) ? 3ULL : 2ULL;
}

int cli_path_absolute(const CliPathCtx *args)
{
    const char *const path = args->path;
    const char letter = (char)(path[0] | 0x20);
    // Explicit cast reads the byte as its code point
    const int drive = ascii.in(&(AsciiCfg){.type = MMGR_ASCII_LOWER, .byte = (uint8_t)letter}) && (path[1] == ':') &&
                      ((path[2] == '\\') || (path[2] == '/'));
    const int shared = ((path[0] == '\\') || (path[0] == '/')) && ((path[1] == '\\') || (path[1] == '/'));
    return drive || shared;
}

void cli_path_onto(const CliPathJoinCtx *args)
{
    const char *const path = args->path;
    const int drive = (path[0] != '\0') && (path[1] == ':');
    const int separated = (path[0] == '/') || (path[0] == '\\');
    const int shared = separated && ((path[1] == '/') || (path[1] == '\\'));
    if (separated && !shared && (args->root[0] != '\0') && (args->root[1] == ':'))
    {
        mmgr_line_put_n(args->out, args->root, 2u);
    }
    else if (!drive && !separated)
    {
        mmgr_line_put(args->out, args->root);
        mmgr_line_ch(args->out, '\\');
    }
    mmgr_line_put(args->out, path);
}

void cli_system_reason(const CliErrorCtx *args)
{
    char reason[512];
    DWORD size = FormatMessageA(FORMAT_MESSAGE_FROM_SYSTEM | FORMAT_MESSAGE_IGNORE_INSERTS, NULL, args->error, 0u,
                                reason, sizeof(reason), NULL);
    size = EMBED_CALL(cli_text_at_size_classes.back_end, CliTextAtSizeClassesCfg, .text = reason, .at = size,
                      .set = "\r\n ");
    const unsigned long long sizes[1] = {size};
    const char *const said = reason;
    const unsigned long long code = args->error;
    cli_message_put(&(CliMessageCfg){.id = (size > 0u) ? "system.reason" : "system.reason-none",
                                     .out = args->err_msg,
                                     .names = (const char *const[]){"reason"},
                                     .values = &said,
                                     .sizes = sizes,
                                     .count = 1u,
                                     .number_names = (const char *const[]){"code"},
                                     .numbers = &code,
                                     .number_count = 1u});
}

typedef struct
{
#if (defined(_WIN32))
    HANDLE file;
    unsigned long long from;
    unsigned char *bytes;
    unsigned long long count;
    unsigned long long *got;
    const char *path;
#endif
} WindowsFilesCtx;
// `count` bytes of the open `file` from `from` read into `bytes`, their count into `got`, fewer where the file ends
EMBED_INLINE void file_read_from(const WindowsFilesCtx *args)
{
    unsigned char *bytes = args->bytes;
    unsigned long long *got = args->got;
    *got = 0ULL;
    int read_state = 1;
    while (read_state && (*got < args->count))
    {
        OVERLAPPED at;
        memor.set(&(MemoriaCfg){.dst = &at, .val = 0, .bytes = sizeof(at)});
        // the offset's low and high words, each what a DWORD stores
        at.Offset = (DWORD)((args->from + *got) & 0xffffffffULL);
        at.OffsetHigh = (DWORD)((args->from + *got) >> 32u);
        // one read takes at max what a DWORD counts
        const DWORD chunk = (DWORD)(((args->count - *got) < 0x40000000ULL) ? (args->count - *got) : 0x40000000ULL);
        DWORD read = 0u;
        const BOOL done = ReadFile(args->file, bytes + *got, chunk, &read, &at);
        // a read past the file's end is the file's end
        read_state = (done || (GetLastError() == ERROR_HANDLE_EOF)) && (read != 0u);
        *got += read;
    }
}

// the file at `path` opened to read, shared with every other opener, read once through. The path goes as UTF-16
// (platform_windows.h)
EMBED_INLINE HANDLE file_open(const WindowsFilesCtx *args)
{
    wchar_t wide[PLATFORM_WIDE_PATH];
    return platform_wide(args->path, wide, PLATFORM_WIDE_PATH)
               ? CreateFileW(wide, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, NULL,
                             OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL | FILE_FLAG_SEQUENTIAL_SCAN, NULL)
               : INVALID_HANDLE_VALUE;
}

int cli_file_read_at(const CliPathFromCtx *args)
{
    unsigned long long *got = args->got;
    const HANDLE file = EMBED_CALL(file_open, WindowsFilesCtx, .path = args->path);
    *got = 0ULL;
    if (file == INVALID_HANDLE_VALUE)
    {
        return 0;
    }
    EMBED_CALL(file_read_from, WindowsFilesCtx, .file = file, .from = args->from, .bytes = args->bytes_bytes,
               .count = args->count_u64, .got = got);
    CloseHandle(file);
    return 1;
}

int cli_file_stamp(const CliPathSizeCtx *args)
{
    unsigned long long *size = args->size_pointer;
    unsigned long long *changed = args->changed;
    WIN32_FILE_ATTRIBUTE_DATA found;
    wchar_t wide[PLATFORM_WIDE_PATH];
    if (!platform_wide(args->path, wide, PLATFORM_WIDE_PATH) ||
        !GetFileAttributesExW(wide, GetFileExInfoStandard, &found))
    {
        return 0;
    }
    *size = ((unsigned long long)found.nFileSizeHigh << 32u) | found.nFileSizeLow;
    const unsigned long long ticks =
        ((unsigned long long)found.ftLastWriteTime.dwHighDateTime << 32u) | found.ftLastWriteTime.dwLowDateTime;
    // the file time counts tenths of a microsecond from 1601; 1970 is 11644473600 seconds after
    *changed = (ticks >= 116444736000000000ULL) ? ((ticks / 10000ULL) - 11644473600000ULL) : 0ULL;
    return 1;
}

int cli_resource_add(const CliPathErrMsgCtx *args)
{
    wchar_t pixel_width[CLI_PATH_MAX_LEN];
    wchar_t named[CLI_NAME_MAX_LEN];
    if ((MultiByteToWideChar(CP_UTF8, 0, args->path, -1, pixel_width, CLI_PATH_MAX_LEN) == 0) ||
        (MultiByteToWideChar(CP_UTF8, 0, args->name, -1, named, CLI_NAME_MAX_LEN) == 0))
    {
        cli_message_put(&(CliMessageCfg){.id = "files.path-too-long",
                                         .out = args->err_msg,
                                         .names = (const char *const[]){"path"},
                                         .values = &args->path,
                                         .count = 1u});
        return 0;
    }
    if (args->size > 0xffffffffULL)
    {
        mmgr_line_put(args->err_msg, cli_message("files.blob-too-large"));
        return 0;
    }
    const HANDLE update = BeginUpdateResourceW(pixel_width, FALSE);
    if (update == NULL)
    {
        const unsigned long long code = GetLastError();
        cli_message_put(&(CliMessageCfg){.id = "files.windows-error",
                                         .out = args->err_msg,
                                         .names = (const char *const[]){"path"},
                                         .values = &args->path,
                                         .count = 1u,
                                         .number_names = (const char *const[]){"code"},
                                         .numbers = &code,
                                         .number_count = 1u});
        return 0;
    }
    // the blob's size is below 4 GB, as checked above, which a DWORD counts; the RCDATA type's number is for a
    // name, as Windows takes it
    if (!UpdateResourceW(update, MAKEINTRESOURCEW(10u), named, 0u, (LPVOID)(embed_word)args->data, (DWORD)args->size))
    {
        const DWORD error = GetLastError();
        EndUpdateResourceW(update, TRUE);
        const unsigned long long code = error;
        cli_message_put(&(CliMessageCfg){.id = "files.windows-error",
                                         .out = args->err_msg,
                                         .names = (const char *const[]){"path"},
                                         .values = &args->path,
                                         .count = 1u,
                                         .number_names = (const char *const[]){"code"},
                                         .numbers = &code,
                                         .number_count = 1u});
        return 0;
    }
    if (!EndUpdateResourceW(update, FALSE))
    {
        const unsigned long long code = GetLastError();
        cli_message_put(&(CliMessageCfg){.id = "files.windows-error",
                                         .out = args->err_msg,
                                         .names = (const char *const[]){"path"},
                                         .values = &args->path,
                                         .count = 1u,
                                         .number_names = (const char *const[]){"code"},
                                         .numbers = &code,
                                         .number_count = 1u});
        return 0;
    }
    return 1;
}

// the bytes of randomness a temporary file's name carries
#define CLI_TEMPORARY_NAME_BYTES 8u

int cli_temporary_file_init(const CliFileTemporaryFileCtx *args)
{
    char path[CLI_PATH_MAX_LEN];
    EMBED_CALL(cli_folder_internal.temp_folder, CliFolderCtx, .folder_out = path);
    unsigned char random[CLI_TEMPORARY_NAME_BYTES];
    if (!EMBED_CALL(cli_size_bytes_internal.random_bytes, CliSizeBytesCtx, .bytes_out = random, .size = sizeof(random)))
    {
        return 0;
    }
    VerbaLinea named = {path, sizeof(path), cellul.len(&(CatenaFinitaCfg){.src = path, .cap = CLI_POOL_BYTES})};
    mmgr_line_put(&named, "\\orior-");
    mmgr_line_decimal(&named, platform_process_id(), 1u);
    mmgr_line_ch(&named, '-');
    for (unsigned int at = 0u; at < CLI_TEMPORARY_NAME_BYTES; at += 1u)
    {
        mmgr_line_hex(&named, random[at], 2u);
    }
    mmgr_line_put(&named, ".tmp");
    if (mmgr_line_finish(&named) == 0ULL)
    {
        return 0;
    }
    // shared, and thus the system deletes it when the last handle goes, or when the process ends however it ends
    wchar_t wide[PLATFORM_WIDE_PATH];
    const HANDLE made =
        platform_wide(path, wide, PLATFORM_WIDE_PATH)
            ? CreateFileW(wide, GENERIC_READ | GENERIC_WRITE, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
                          NULL, CREATE_NEW, FILE_ATTRIBUTE_TEMPORARY | FILE_FLAG_DELETE_ON_CLOSE, NULL)
            : INVALID_HANDLE_VALUE;
    // a handle is a pointer's width, which an unsigned long long stores
    args->file_temporary_file_pointer->handle =
        (made != INVALID_HANDLE_VALUE) ? (unsigned long long)(embed_word)made : 0ULL;
    return made != INVALID_HANDLE_VALUE;
}

int cli_temporary_file_write(const CliBytesCtx *args)
{
    const void *bytes = args->bytes;
    const HANDLE handle = (HANDLE)(embed_word)args->file_temporary_file_pointer_other->handle;
    const unsigned char *const from = (const unsigned char *)bytes;
    unsigned long long done = 0ULL;
    int written = 1;
    while (written && (done < args->size))
    {
        OVERLAPPED place;
        memor.set(&(MemoriaCfg){.dst = &place, .val = 0, .bytes = sizeof(place)});
        // the offset's low and high words, each what a DWORD stores
        place.Offset = (DWORD)((args->at + done) & 0xffffffffULL);
        place.OffsetHigh = (DWORD)((args->at + done) >> 32u);
        // a piece is at max a gibibyte, which a DWORD counts
        const DWORD chunk = (DWORD)(((args->size - done) < (1ULL << 30u)) ? (args->size - done) : (1ULL << 30u));
        DWORD wrote = 0u;
        written = WriteFile(handle, from + done, chunk, &wrote, &place) && (wrote == chunk);
        done += wrote;
    }
    return written;
}

int cli_temporary_file_read(const CliSizeCtx *args)
{
    unsigned long long got = 0ULL;
    EMBED_CALL(file_read_from, WindowsFilesCtx,
               .file = (HANDLE)(embed_word)args->file_temporary_file_pointer_other->handle, .from = args->at,
               .bytes = (unsigned char *)args->bytes_out, .count = args->size, .got = &got);
    return got == args->size;
}

void cli_temporary_file_let_go(const CliFileTemporaryFileCtx *args)
{
    if (args->file_temporary_file_pointer->handle != 0ULL)
    {
        CloseHandle((HANDLE)(embed_word)args->file_temporary_file_pointer->handle);
    }
    args->file_temporary_file_pointer->handle = 0ULL;
}
#endif
