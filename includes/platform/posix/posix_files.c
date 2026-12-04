// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// posix_files.c: the command line's file sizes, moves and writes, and the wall clock on Linux and macOS
#include "../../../ui/cli/src/command_line/cli_internal.h"
#include "../../../ui/cli/src/messages/messages.h"
#include "platform_posix.h"

#if !defined(_WIN32)
#include "posix_kernel.h"

unsigned int cli_system_error(void)
{
    // the number of the error is not negative after a call that failed
    return (unsigned int)kernel_error_last();
}

unsigned long long cli_path_top(const CliPathCtx *args)
{
    return (args->path[0] == '/') ? 1ULL : 0ULL;
}

int cli_path_absolute(const CliPathCtx *args)
{
    return args->path[0] == '/';
}

void cli_path_onto(const CliPathJoinCtx *args)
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

void cli_system_reason(const CliErrorCtx *args)
{
    mmgr_line_put(args->err_msg, ": ");
    for (unsigned int at = 0u; at < (sizeof(s_error_names) / sizeof(s_error_names[0])); at += 1u)
    {
        // an error number from the number of the error is a small int
        if (s_error_names[at].number == (int)args->error)
        {
            mmgr_line_put(args->err_msg, s_error_names[at].name);
            mmgr_line_ch(args->err_msg, ' ');
        }
    }
    const unsigned long long code = args->error;
    cli_message_put(&(CliMessageCfg){.id = "system.error-code",
                                     .out = args->err_msg,
                                     .number_names = (const char *const[]){"code"},
                                     .numbers = &code,
                                     .number_count = 1u});
}

typedef struct
{
#if (!defined(_WIN32))
    int file;
    unsigned long long from;
    unsigned char *bytes;
    unsigned long long count;
    unsigned long long *got;
#endif
} PosixFilesCtx;
// `count` bytes of the open `file` from `from` read into `bytes`, their count into `got`, fewer where the file ends
EMBED_INLINE void file_read_from(const PosixFilesCtx *args)
{
    unsigned long long *got = args->got;
    *got = 0ULL;
    int read_state = 1;
    while (read_state && (*got < args->count))
    {
        // a read's count and its place are what the system's types represent
        const kernel_ssize read_now = kernel_pread(args->file, args->bytes + *got, (embed_word)(args->count - *got),
                                                   (kernel_offset)(args->from + *got));
        read_state = read_now > 0;
        // a count read is not negative where reading goes on
        *got += read_state ? (unsigned long long)read_now : 0ULL;
    }
}

int cli_file_read_at(const CliPathFromCtx *args)
{
    unsigned long long *got = args->got;
    const int file = kernel_open(args->path, KERNEL_O_RDONLY, 0u);
    *got = 0ULL;
    if (file < 0)
    {
        return 0;
    }
    EMBED_CALL(file_read_from, PosixFilesCtx, .file = file, .from = args->from, .bytes = args->bytes_bytes,
               .count = args->count_u64, .got = got);
    kernel_close(file);
    return 1;
}

int cli_file_stamp(const CliPathSizeCtx *args)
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

int cli_resource_add(const CliPathErrMsgCtx *args)
{
    const char *const named_path = args->path;
    cli_message_put(&(CliMessageCfg){.id = "files.resource-windows-only",
                                     .out = args->err_msg,
                                     .names = (const char *const[]){"path"},
                                     .values = &named_path,
                                     .count = 1u});
    return 0;
}

// the bytes of randomness a temporary file's name carries
#define CLI_TEMPORARY_NAME_BYTES 8u

// the file loses its name at the moment that the call makes it. Thus the system deletes it after the close of the last
// descriptor, however the process ends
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
    mmgr_line_put(&named, "/orior-");
    mmgr_line_decimal(&named, cli_process_own(), 1u);
    mmgr_line_ch(&named, '-');
    for (unsigned int at = 0u; at < CLI_TEMPORARY_NAME_BYTES; at += 1u)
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

int cli_temporary_file_write(const CliBytesCtx *args)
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

int cli_temporary_file_read(const CliSizeCtx *args)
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

void cli_temporary_file_let_go(const CliFileTemporaryFileCtx *args)
{
    if (args->file_temporary_file_pointer->handle != 0ULL)
    {
        // a descriptor stored is one open gave
        (void)kernel_close((int)args->file_temporary_file_pointer->handle);
    }
    args->file_temporary_file_pointer->handle = 0ULL;
}
#endif
