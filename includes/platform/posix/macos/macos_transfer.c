// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// macos_transfer.c: a region of the transfer layer on macOS. The region is an unlinked file in the reader's own
// temporary folder. A region from another process goes whole into a region of this process's own (../posix_systems.h)
#if defined(__APPLE__)
// sendmsg's control headers and pread are POSIX, outside strict C11
#define _DARWIN_C_SOURCE
#endif
#include "../../../base/system_calls/system_calls.h"
#include "../../../network/transfer/transfer.h"
#include "../../../text/messages/messages.h"
#include "../posix_systems.h"

#if defined(__APPLE__)
#include <fcntl.h>
#include <sys/mman.h>
#include <unistd.h>

int transfer_memory_opened(VerbaLinea *err_msg)
{
    unsigned char secret[8];
    char folder[PATH_MAX_LEN];
    char name[96];
    char path[PATH_MAX_LEN];
    if (!EMBED_CALL(size_bytes_internal.random_bytes, SizeBytesCtx, .bytes_out = secret, .size = EMBED_SIZEOF(secret)))
    {
        mmgr_line_put(err_msg, command_line_message("interface.no-secret"));
        return -1;
    }
    VerbaLinea named = {name, EMBED_SIZEOF(name), 0ULL};
    mmgr_line_put(&named, "orior-transfer-");
    mmgr_line_decimal(&named, process_own(), 1u);
    mmgr_line_ch(&named, '-');
    for (unsigned int at = 0u; at < EMBED_SIZEOF(secret); at += 1u)
    {
        mmgr_line_ch(&named, "0123456789abcdef"[secret[at] >> 4u]);
        mmgr_line_ch(&named, "0123456789abcdef"[secret[at] & 15u]);
    }
    mmgr_line_finish(&named);
    EMBED_CALL(folder_internal.temp_folder, FolderCtx, .folder_out = folder);
    EMBED_CALL(root_internal.full, JupyterRootCtx, .root = folder, .relative = name, .joined = path);
    const int fd = open(path, O_RDWR | O_CREAT | O_EXCL | O_CLOEXEC, 0600);
    if (fd < 0)
    {
        transfer_failed(err_msg, path);
        return -1;
    }
    (void)unlink(path);
    return fd;
}

void *transfer_region_sealed(int fd, void *view, unsigned long long capacity, VerbaLinea *err_msg)
{
    // macOS has no seal, and the reader copies the region whole as it comes
    (void)fd;
    (void)capacity;
    (void)err_msg;
    return view;
}

const void *transfer_region_taken(int fd, unsigned long long length, unsigned long long capacity, VerbaLinea *err_msg,
                                  int *section)
{
    // the process that made the region could change it still. So the call copies it whole into a region of this
    // process's
    // own, which no one else has
    const int own = transfer_region_made(capacity, err_msg);
    if (own < 0)
    {
        return EMBED_NULL;
    }
    void *const view = mmap(EMBED_NULL, (embed_word)capacity, PROT_READ | PROT_WRITE, MAP_SHARED, own, 0);
    if (view == MAP_FAILED)
    {
        transfer_failed(err_msg, command_line_message("transfer.not-mapped"));
        close(own);
        return EMBED_NULL;
    }
    for (unsigned long long at = 0ULL; at < length;)
    {
        const ssize_t got = pread(fd, (unsigned char *)view + at, (embed_word)(length - at), (off_t)at);
        if (got <= 0)
        {
            const unsigned long long numbers[2] = {at, length};
            command_line_message_put(&(MessageCfg){.id = "transfer.region-ended",
                                                   .out = err_msg,
                                                   .number_names = (const char *const[]){"at", "bytes"},
                                                   .numbers = numbers,
                                                   .number_count = 2u});
            munmap(view, (embed_word)capacity);
            close(own);
            return EMBED_NULL;
        }
        // a count read is positive here
        at += (unsigned long long)got;
    }
    close(fd);
    *section = own;
    return view;
}
#endif
