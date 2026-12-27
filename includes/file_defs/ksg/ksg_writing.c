// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// ksg_writing.c: a whole file in one write, sealed as the write goes, as ksg_writing.h specifies. It goes through the
// file calls of the platform, which make each file durable and put it in its place
#include "ksg_writing.h"
#include "../../platform/platform.h"
#include "cellularum_laboro/cellularum_laboro.h"
#include "memoria_operor/memoria_operor.h"

// `path` with `suffix` after it into `out`, which has room for KSG_PATH_MAX_LEN: 1, or 0 where it does not fit
static int ksg_named(const char *path, const char *suffix, char *out)
{
    const embed_word length = EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = path, .cap = PLATFORM_TEXT_TO_TERMINATOR);
    const embed_word more = EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = suffix, .cap = PLATFORM_TEXT_TO_TERMINATOR);
    if ((length + more) >= KSG_PATH_MAX_LEN)
    {
        return 0;
    }
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = out, .src = path, .bytes = length);
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = out + length, .src = suffix, .bytes = more + 1u);
    return 1;
}

// each leaf written after those before it in the seal that the call writes
static int ksg_writing_leaf(void *context, const unsigned char *leaf, unsigned long long line)
{
    (void)line;
    const KsgWriting *const writing = context;
    return platform_file_put(writing->seal, leaf, KSG_SIGNUM_BYTES);
}

int ksg_writing_begun(KsgWriting *writing, const char *path, const char *beside)
{
    writing->file = -1;
    writing->seal = -1;
    writing->whole = 0;
    const int sealed = ksg_type_sealed(path);
    if (!ksg_named(path, "", writing->path) || !ksg_named(path, beside, writing->part) ||
        (sealed && (!ksg_named(path, KSG_SUFFIX, writing->seal_path) ||
                    !ksg_named(writing->seal_path, beside, writing->seal_part))))
    {
        return 0;
    }
    writing->file = platform_file_made(writing->part);
    if (writing->file < 0)
    {
        return 0;
    }
    writing->whole = 1;
    if (!sealed)
    {
        return 1;
    }
    unsigned char head[KREP_HEAD_BYTES];
    ksg_head(head);
    writing->seal = platform_file_made(writing->seal_part);
    writing->whole = (writing->seal >= 0) && platform_file_put(writing->seal, head, EMBED_SIZEOF(head)) &&
                     ksg_seal_begun(&writing->sealing, ksg_writing_leaf, writing);
    return writing->whole;
}

int ksg_writing_put(void *context, const char *bytes, unsigned long long size)
{
    KsgWriting *const writing = context;
    writing->whole = writing->whole && platform_file_put(writing->file, (const unsigned char *)bytes, size) &&
                     ((writing->seal < 0) || ksg_seal_bytes(&writing->sealing, bytes, size));
    return writing->whole;
}

int ksg_writing_ended(KsgWriting *writing, int whole)
{
    unsigned char trailer[KSG_TRAILER_BYTES];
    int ok = whole && writing->whole;
    if (writing->seal >= 0)
    {
        ok = ok && ksg_seal_ended(&writing->sealing, writing->root, trailer) &&
             platform_file_put(writing->seal, trailer, EMBED_SIZEOF(trailer));
        ok = platform_file_closed(writing->seal) && ok;
    }
    if (writing->file >= 0)
    {
        ok = platform_file_closed(writing->file) && ok;
    }
    if (!ok)
    {
        (void)platform_file_removed(writing->part);
        if (writing->seal >= 0)
        {
            (void)platform_file_removed(writing->seal_part);
        }
        return 0;
    }
    // the file goes first: a write cut between the two leaves the new file beside a seal of the old, which fails
    ok = platform_file_placed(writing->part, writing->path);
    if ((writing->seal >= 0) && !ok)
    {
        (void)platform_file_removed(writing->seal_part);
    }
    return ok && ((writing->seal < 0) || platform_file_placed(writing->seal_part, writing->seal_path));
}

// the most bytes of the name that a file has beside its place as ksg_writing_whole writes it: a dot, this process's id
// and `.writing`
#define KSG_WRITING_BESIDE_MAX_LEN 48u

KsgWriting *ksg_writing_opened(const char *path)
{
    char beside[KSG_WRITING_BESIDE_MAX_LEN];
    VerbaLinea named = {beside, EMBED_SIZEOF(beside), 0u, EMBED_NULL, EMBED_NULL, 0u};
    mmgr_line_ch(&named, '.');
    mmgr_line_decimal(&named, platform_process_id(), 1u);
    mmgr_line_put(&named, ".writing");
    // The writer holds four paths and a leaf's line, too large for a thread's stack, and so it takes a cell. A make
    // that failed then leaves no handle to close, because the cell starts at zeros
    KsgWriting *const writing = (KsgWriting *)platform_cell_cleared(
        1u, EMBED_SIZEOF(KsgWriting), platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    if (writing == EMBED_NULL)
    {
        return EMBED_NULL;
    }
    writing->file = -1;
    writing->seal = -1;
    if ((mmgr_line_finish(&named) != 0u) && ksg_writing_begun(writing, path, beside))
    {
        return writing;
    }
    // a begin that made the file and then failed leaves it open beside its place, and the end takes it away
    if (writing->file >= 0)
    {
        (void)ksg_writing_ended(writing, 0);
    }
    platform_cell_released(writing, platform_place_g_program_owner);
    return EMBED_NULL;
}

int ksg_writing_closed(KsgWriting *writing, int whole)
{
    if (writing == EMBED_NULL)
    {
        return 0;
    }
    const int ok = ksg_writing_ended(writing, whole);
    platform_cell_released(writing, platform_place_g_program_owner);
    return ok;
}

int ksg_writing_whole(const char *path, const void *bytes, unsigned long long size)
{
    KsgWriting *const writing = ksg_writing_opened(path);
    const int put = (writing != EMBED_NULL) && ksg_writing_put(writing, (const char *)bytes, size);
    return ksg_writing_closed(writing, put) && put;
}
