// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// posix_files.c: the command line's file sizes, moves and writes, and the wall clock on Linux and macOS
#include "../../base/pool/pool.h"
#include "../../base/system_calls/system_calls.h"
#include "../../text/messages/messages.h"
#include "cellularum_laboro/cellularum_laboro.h"
#include "platform_posix.h"

#if !defined(_WIN32)
#include "posix_kernel.h"

unsigned int system_error(void)
{
    // the number of the error is not negative after a call that failed
    return (unsigned int)kernel_error_last();
}

unsigned long long path_top(const CommandLinePathCtx *args)
{
    return (args->path[0] == '/') ? 1ULL : 0ULL;
}

int path_absolute(const CommandLinePathCtx *args)
{
    return args->path[0] == '/';
}

void path_onto(const PathJoinCtx *args)
{
    if (args->path[0] != '/')
    {
        mmgr_line_put(args->out, args->root);
        mmgr_line_ch(args->out, '/');
    }
    mmgr_line_put(args->out, args->path);
}

// An number of an error and its standard name, as the kernel defines it
typedef struct
{
    int number;
    const char *name;
} PosixErrorName;

// The number of an errors a file, a folder, a pipe or a process call reports, each by its standard name
static const PosixErrorName s_error_names[] = {
    {KERNEL_EPERM, "EPERM"},
    {KERNEL_ENOENT, "ENOENT"},
    {KERNEL_ESRCH, "ESRCH"},
    {KERNEL_EINTR, "EINTR"},
    {KERNEL_EIO, "EIO"},
    {KERNEL_ENXIO, "ENXIO"},
    {KERNEL_E2BIG, "E2BIG"},
    {KERNEL_ENOEXEC, "ENOEXEC"},
    {KERNEL_EBADF, "EBADF"},
    {KERNEL_ECHILD, "ECHILD"},
    {KERNEL_EAGAIN, "EAGAIN"},
    {KERNEL_ENOMEM, "ENOMEM"},
    {KERNEL_EACCES, "EACCES"},
    {KERNEL_EFAULT, "EFAULT"},
    {KERNEL_EBUSY, "EBUSY"},
    {KERNEL_EEXIST, "EEXIST"},
    {KERNEL_EXDEV, "EXDEV"},
    {KERNEL_ENODEV, "ENODEV"},
    {KERNEL_ENOTDIR, "ENOTDIR"},
    {KERNEL_EISDIR, "EISDIR"},
    {KERNEL_EINVAL, "EINVAL"},
    {KERNEL_ENFILE, "ENFILE"},
    {KERNEL_EMFILE, "EMFILE"},
    {KERNEL_ETXTBSY, "ETXTBSY"},
    {KERNEL_EFBIG, "EFBIG"},
    {KERNEL_ENOSPC, "ENOSPC"},
    {KERNEL_ESPIPE, "ESPIPE"},
    {KERNEL_EROFS, "EROFS"},
    {KERNEL_EMLINK, "EMLINK"},
    {KERNEL_EPIPE, "EPIPE"},
    {KERNEL_ERANGE, "ERANGE"},
    {KERNEL_ENAMETOOLONG, "ENAMETOOLONG"},
    {KERNEL_ENOTEMPTY, "ENOTEMPTY"},
    {KERNEL_ELOOP, "ELOOP"},
    {KERNEL_ETIMEDOUT, "ETIMEDOUT"},
    {KERNEL_ECONNREFUSED, "ECONNREFUSED"},
};

void command_line_system_reason(const ErrorCtx *args)
{
    mmgr_line_put(args->err_msg, ": ");
    for (unsigned int at = 0u; at < (EMBED_SIZEOF(s_error_names) / EMBED_SIZEOF(s_error_names[0])); at += 1u)
    {
        // an error number from the number of the error is a small int
        if (s_error_names[at].number == (int)args->error)
        {
            mmgr_line_put(args->err_msg, s_error_names[at].name);
            mmgr_line_ch(args->err_msg, ' ');
        }
    }
    const unsigned long long code = args->error;
    command_line_message_put(&(MessageCfg){.id = "system.error-code",
                                           .out = args->err_msg,
                                           .number_names = (const char *const[]){"code"},
                                           .numbers = &code,
                                           .number_count = 1u});
}

int files_read_at(const PathFromCtx *args)
{
    return platform_file_read_at(args->path, args->from, args->bytes_bytes, args->count_u64, args->got);
}

int platform_file_stamp(const PathSizeCtx *args)
{
    unsigned long long *size = args->size_pointer;
    unsigned long long *changed = args->changed;
    KernelFacts found;
    if (kernel_stat(args->path, &found) != 0)
    {
        return 0;
    }
    // a file's size and its change since 1970 are not negative here
    *size = (unsigned long long)found.st_size;
    *changed = platform_stat_changed_milliseconds(&found);
    return 1;
}

int platform_resource_add(const PathErrMsgCtx *args)
{
    const char *const named_path = args->path;
    command_line_message_put(&(MessageCfg){.id = "files.resource-windows-only",
                                           .out = args->err_msg,
                                           .names = (const char *const[]){"path"},
                                           .values = &named_path,
                                           .count = 1u});
    return 0;
}

// the bytes of randomness a temporary file's name carries
#define TEMPORARY_NAME_BYTES 8u

// the file loses its name at the moment that the call makes it. Thus the system deletes it after the close of the last
// descriptor, however the process ends
int command_line_temporary_file_init(const FileTemporaryFileCtx *args)
{
    char path[PATH_MAX_LEN];
    EMBED_CALL(folder_internal.temp_folder, FolderCtx, .folder_out = path);
    unsigned char random[TEMPORARY_NAME_BYTES];
    if (!EMBED_CALL(size_bytes_internal.random_bytes, SizeBytesCtx, .bytes_out = random, .size = EMBED_SIZEOF(random)))
    {
        return 0;
    }
    VerbaLinea named = {path, EMBED_SIZEOF(path), cellul.len(&(CatenaFinitaCfg){.src = path, .cap = POOL_BYTES})};
    mmgr_line_put(&named, "/orior-");
    mmgr_line_decimal(&named, process_own(), 1u);
    mmgr_line_ch(&named, '-');
    for (unsigned int at = 0u; at < TEMPORARY_NAME_BYTES; at += 1u)
    {
        mmgr_line_hex(&named, random[at], 2u);
    }
    if (mmgr_line_finish(&named) == 0ULL)
    {
        return 0;
    }
    const int made = kernel_open(path, KERNEL_O_RDWR | KERNEL_O_CREAT | KERNEL_O_EXCL | KERNEL_O_CLOEXEC, 0600);
    if (made < 0)
    {
        return 0;
    }
    (void)kernel_unlink(path);
    // a descriptor from open is not negative here
    args->file_temporary_file_pointer->handle = (unsigned long long)made;
    return 1;
}

int command_line_temporary_file_write(const BytesCtx *args)
{
    const unsigned char *const from = (const unsigned char *)args->bytes;
    unsigned long long done = 0ULL;
    while (done < args->size)
    {
        // a descriptor stored is one open gave, and an offset in a file is below what an kernel_offset counts
        const kernel_ssize wrote = kernel_pwrite((int)args->file_temporary_file_pointer_other->handle, from + done,
                                                 (embed_word)(args->size - done), (kernel_offset)(args->at + done));
        if (wrote <= 0)
        {
            return 0;
        }
        done += (unsigned long long)wrote;
    }
    return 1;
}

int command_line_temporary_file_read(const SizeCtx *args)
{
    unsigned char *const into = (unsigned char *)args->bytes_out;
    unsigned long long done = 0ULL;
    while (done < args->size)
    {
        // a descriptor stored is one open gave, and an offset in a file is below what an kernel_offset counts
        const kernel_ssize got = kernel_pread((int)args->file_temporary_file_pointer_other->handle, into + done,
                                              (embed_word)(args->size - done), (kernel_offset)(args->at + done));
        if (got <= 0)
        {
            return 0;
        }
        done += (unsigned long long)got;
    }
    return 1;
}

void command_line_temporary_file_let_go(const FileTemporaryFileCtx *args)
{
    if (args->file_temporary_file_pointer->handle != 0ULL)
    {
        // a descriptor stored is one open gave
        (void)kernel_close((int)args->file_temporary_file_pointer->handle);
    }
    args->file_temporary_file_pointer->handle = 0ULL;
}
#endif
