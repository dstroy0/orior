// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// mount_check.c: the program that mount_check.sh mounts and reads (includes/platform/posix/linux/linux_mount.c).
//
//     Serve: mount_check serve <folder>. It serves the tree below at <folder> until an unmount ends it, with exit 0.
//     Expect: mount_check expect <index> <out>. It writes the bytes that file <index> of the tree holds to <out>.
//
//     Named: mount_check named <kind> <folder>. It serves one file of 10 bytes at a path of the kind. The kind is
//     255 or 256, a name of that many bytes, or dot for "a/./b", dotdot for "a/../b" and empty for "a//b".
//
// The tree: small.txt of 1000 bytes, deep/a/b.bin of 300000, more than one read takes, and later.bin of 100000. A
// worker makes later.bin 10000 bytes at a time, one step each 50 ms, and wakes the mount after each step. A read of
// later.bin past what it made waits. Byte `at` of file `index` is (at * 31 + index * 7) mod 251
#include "../../../../../../includes/platform/platform_mount.h"
#include "embed_atomic.h"

#define CHECK_FILES 3u
#define CHECK_LATER 2u
#define CHECK_STEP 10000ULL
#define CHECK_STEP_MS 50u

static const PlatformMountFile s_files[CHECK_FILES] = {
    {"small.txt", 1000ULL}, {"deep/a/b.bin", 300000ULL}, {"later.bin", 100000ULL}};

typedef struct
{
    PlatformMount mount;
    PlatformWorker worker;
    embed_atomic_u64 made;
    int started;
} CheckCtx;

static unsigned char check_byte(unsigned long long index, unsigned long long at)
{
    // the pattern's byte is below 251
    return (unsigned char)(((at * 31ULL) + (index * 7ULL)) % 251ULL);
}

static void check_making(void *context)
{
    CheckCtx *const ctx = (CheckCtx *)context;
    unsigned long long made = 0ULL;
    while (made < s_files[CHECK_LATER].bytes)
    {
        platform_paused(CHECK_STEP_MS);
        made += CHECK_STEP;
        EMBED_CALL(embed_atomic_u64_store, EmbedAtomicU64StoreCfg, &ctx->made, made);
        platform_mount_woken(&ctx->mount);
    }
}

static int check_opened(void *context, unsigned long long index)
{
    CheckCtx *const ctx = (CheckCtx *)context;
    if ((index == CHECK_LATER) && (ctx->started == 0))
    {
        ctx->started = platform_worker_started(&ctx->worker, check_making, ctx);
        return ctx->started;
    }
    return 1;
}

static long long check_read(void *context, unsigned long long index, unsigned long long at, unsigned char *out,
                            unsigned long long count)
{
    CheckCtx *const ctx = (CheckCtx *)context;
    if ((index == CHECK_LATER) && ((at + count) > EMBED_CALL(embed_atomic_u64_load, EmbedAtomicU64LoadCfg, &ctx->made)))
    {
        return PLATFORM_MOUNT_LATER;
    }
    for (unsigned long long one = 0ULL; one < count; one += 1ULL)
    {
        out[one] = check_byte(index, at + one);
    }
    // a read is at max 131072 bytes, which a long long holds
    return (long long)count;
}

static int check_expect(const char *index_text, const char *path)
{
    const unsigned long long index = (unsigned long long)(index_text[0] - '0');
    if (index >= CHECK_FILES)
    {
        return 2;
    }
    const unsigned long long bytes = s_files[index].bytes;
    unsigned char *const out = (unsigned char *)platform_cell_taken((embed_word)bytes, platform_place_g_program_owner,
                                                                    PLATFORM_TIER_TEMPORARY);
    for (unsigned long long at = 0ULL; (out != EMBED_NULL) && (at < bytes); at += 1ULL)
    {
        out[at] = check_byte(index, at);
    }
    const int written = (out != EMBED_NULL) && platform_file_written(path, out, bytes);
    platform_cell_released(out, platform_place_g_program_owner);
    return written ? 0 : 1;
}

static int check_named_opened(void *context, unsigned long long index)
{
    (void)context;
    (void)index;
    return 1;
}

static long long check_named_read(void *context, unsigned long long index, unsigned long long at, unsigned char *out,
                                  unsigned long long count)
{
    (void)context;
    for (unsigned long long one = 0ULL; one < count; one += 1ULL)
    {
        out[one] = check_byte(index, at + one);
    }
    // a read of this file is at max its 10 bytes
    return (long long)count;
}

// One file at a path of the kind that `kind` names, served at `folder`. 0 where the mount served and an unmount ended
// it, 1 where the mount refused the tree or failed, 2 where the kind is none of them
static int check_named(const char *kind, const char *folder)
{
    static char s_path[300];
    const char *path = EMBED_NULL;
    const unsigned int length = ((kind[0] == '2') && (kind[1] == '5')) ? ((kind[2] == '5') ? 255u : 256u) : 0u;
    if (length != 0u)
    {
        for (unsigned int at = 0u; at < length; at += 1u)
        {
            s_path[at] = 'x';
        }
        s_path[length] = '\0';
        path = s_path;
    }
    else
    {
        path = (kind[0] == 'e') ? "a//b" : ((kind[3] == 'd') ? "a/../b" : "a/./b");
    }
    static PlatformMountFile s_one[1];
    s_one[0].path = path;
    s_one[0].bytes = 10ULL;
    static PlatformMount s_named;
    s_named.files = s_one;
    s_named.file_count = 1ULL;
    s_named.opened = check_named_opened;
    s_named.read = check_named_read;
    char said[512];
    VerbaLinea err_msg = mmgr_line_over(said, EMBED_SIZEOF(said));
    const int served = platform_mount_served(&s_named, folder, &err_msg);
    if (!served)
    {
        (void)mmgr_line_finish(&err_msg);
        VerbaLinea *const line = platform_line_out();
        mmgr_line_put(line, "mount_check: ");
        mmgr_line_put(line, said);
        mmgr_line_ch(line, '\n');
        platform_line_out_ended();
    }
    return served ? 0 : 1;
}

int program_main(int count, char **words)
{
    if ((count == 4) && (words[1][0] == 'e'))
    {
        return check_expect(words[2], words[3]);
    }
    if ((count == 4) && (words[1][0] == 'n'))
    {
        return check_named(words[2], words[3]);
    }
    if ((count != 3) || (words[1][0] != 's'))
    {
        return 2;
    }
    static CheckCtx s_ctx;
    s_ctx.mount.files = s_files;
    s_ctx.mount.file_count = CHECK_FILES;
    s_ctx.mount.context = &s_ctx;
    s_ctx.mount.opened = check_opened;
    s_ctx.mount.read = check_read;
    char said[512];
    VerbaLinea err_msg = mmgr_line_over(said, EMBED_SIZEOF(said));
    const int served = platform_mount_served(&s_ctx.mount, words[2], &err_msg);
    if (s_ctx.started)
    {
        platform_worker_joined(&s_ctx.worker);
    }
    if (!served)
    {
        (void)mmgr_line_finish(&err_msg);
        VerbaLinea *const line = platform_line_out();
        mmgr_line_put(line, "mount_check: ");
        mmgr_line_put(line, said);
        mmgr_line_ch(line, '\n');
        platform_line_out_ended();
    }
    return served ? 0 : 1;
}
