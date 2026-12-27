// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// symbols_find.c: the calls of symbols_find.h, with the steps that only they take
#include "symbols_find.h"
#include "../../../../includes/base/callback_cfg/callback_cfg.h"
#include "../../../../includes/base/job_ring/job_ring.h"
#include "../../../../includes/base/pool/pool.h"
#include "../../../../includes/base/sort/sort.h"
#include "../../../../includes/develop/code/symbols.h"
#include "../../../../includes/program/command_line/command_line_base.h"
#include "../../../../includes/text/edits.h"
#include "../../../../includes/text/json_tree/json_tree.h"
#include "../../../../includes/text/messages/messages.h"
#include "../../../../includes/text/sift.h"
#include "../../../../includes/text/text.h"
#include "../builds/compile_db.h"
#include "../editor/files.h"
#include "embed_dispatch_layout.h"
#include "symbols_internal.h"
#include "symbols_tree.h"

#define CLI_SYMBOL_LINE_FILE_MAX (1ULL << 20u)

// the declaration's own line, `line` counted from 0 in the file at `path`, without the whitespace at either end and
// cut to CLI_SYMBOL_LINE_MAX bytes. A file without that line, or a file the call cannot read, gives nothing
void symbols_find_line_write(const SymbolsFindCtx *args)
{
    const char *path = args->path;
    VerbaLinea *out = args->out;
    unsigned long long size = 0ULL;
    const unsigned char *const bytes = EMBED_CALL(path_internal.file_alloc, CommandLinePathCtx, .path = path,
                                                  .size_pointer = &size, .owner = g_code_owner);
    if (bytes == EMBED_NULL)
    {
        return;
    }
    unsigned long long start = 0ULL;
    unsigned int counted = 0u;
    while ((size <= CLI_SYMBOL_LINE_FILE_MAX) && (counted < args->line) && (start < size))
    {
        start = EMBED_CALL(platform_text_at.line_at, TextAtCfg, .text = (const char *)bytes, .at = start, .size = size)
                    .next;
        counted += 1u;
    }
    unsigned long long end = start;
    if (counted == args->line)
    {
        end = EMBED_CALL(text_at_size_classes.to_any, TextAtSizeClassesCfg, .text = (const char *)bytes, .at = end,
                         .size = size, .set = "\n");
    }
    end = (start + EMBED_CALL(text_at_size_classes.back_end, TextAtSizeClassesCfg,
                              .text = (const char *)(bytes + start), .at = end - start, .set = "\r \t"));
    start = EMBED_CALL(text_at_size_classes.end_any, TextAtSizeClassesCfg, .text = (const char *)bytes, .at = start,
                       .size = end, .set = " \t");
    const unsigned long long length = ((end - start) < CLI_SYMBOL_LINE_MAX) ? (end - start) : CLI_SYMBOL_LINE_MAX;
    EMBED_CALL(json_tree_length_out.lossy, JsonTreeLengthOutCfg, .out = out, .text_bytes = bytes + start,
               .length = length);
    g_platform_guard->buf_release((void *)(embed_word)bytes, g_code_owner);
}

// two runs of bytes in two stored files' cells ordered by their first difference over the shorter
int symbols_find_bytes_order(const SymbolsFindCtx *args)
{
    unsigned int bytes = args->bytes;
    const embed_iword order = g_platform_guard->movable_buf_compare(&(CarcerMovableCfg){.cell = args->one->cell,
                                                                                        .other_cell = args->other->cell,
                                                                                        .offset = args->one_at,
                                                                                        .other_offset = args->other_at,
                                                                                        .bytes = bytes});
    return (order > 0) - (order < 0);
}

// two texts in two stored files' cells ordered: a text with its terminator differs from another there at the latest
int symbols_find_text_order(const SymbolsFindCtx *args)
{
    const embed_word measured =
        g_platform_guard->movable_buf_measure(&(CarcerMovableCfg){.cell = args->one->cell, .offset = args->one_at});
    const embed_word theirs =
        g_platform_guard->movable_buf_measure(&(CarcerMovableCfg){.cell = args->other->cell, .offset = args->other_at});
    const embed_word shorter = (measured < theirs) ? measured : theirs;
    // a stored text is below what an unsigned int counts
    const int order = EMBED_CALL(symbols_find_bytes_order, SymbolsFindCtx, .one = args->one, .one_at = args->one_at,
                                 .other = args->other, .other_at = args->other_at, .bytes = (unsigned int)shorter);
    if (order != 0)
    {
        return order;
    }
    if (measured < theirs)
    {
        return -1;
    }
    if (measured > theirs)
    {
        return 1;
    }
    return 0;
}
