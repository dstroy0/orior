// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// shape_search.c: every match of a pattern in a text. The call reads the pattern as its parts, with its statement ends
// at its close left off. It tries each place of the code in turn, leaves off a match's statement ends at its close, and
// goes on after it. One walk of the text forward finds each match's span and first line. The call writes the template
// with each placeholder as the code that it took, its statement ends at its close left off.
//
// The call does not read the code's tokens past CLI_SHAPE_TOKENS, or the pattern's past CLI_SHAPE_PATTERN. One search
// runs at a time
#include "../command_line/pool.h"
#include "../text/json_tree.h"
#include "../text/text.h"
#include "shape_internal.h"

// A walk of the text forward: the byte it is at, its line and its column in UTF-16 units, and where its line starts
typedef struct
{
    unsigned long long at;
    unsigned int line;
    unsigned int col;
    unsigned long long line_start;
} CliShapeWalk;
// the bytes that the call writes a match's template in

// A search's work state, a cell that each call takes and gives back. Thus searches on more than one thread at a time
// share none of it. It holds the code's tokens and the pattern's parts, each part's hole, the holes and the matcher. The
// tokens' and the holes' lists go after it in the same cell, as long as the code and the pattern are in bytes
typedef struct
{
    unsigned int *hole_of;
    CliShapeTokens code;
    CliShapeTokens parts;
    CliShapeHoles holes;
    CliShapeMatcher matcher;
} CliShapeSearchWorkState;

typedef struct
{
    CliShapeSearchWorkState *work_state;
    const char *src;
    unsigned long long size;
    CliShapeWalk *walk;
    unsigned long long byte;
    const char *language;
    const char *pattern;
    const char *template_text;
    VerbaLinea *out;
    unsigned int code_capacity;
    unsigned int part_capacity;
} ShapeSearchCtx;
// the walk moved forward to `byte`: the place it is at
EMBED_INLINE CliTextPosition search_walk(const ShapeSearchCtx *args)
{
    unsigned long long size = args->size;
    while (args->walk->at < args->byte)
    {
        unsigned long long length = 0ULL;
        const unsigned int character = EMBED_CALL(cli_text_at.character, CliTextAtCfg, .text = args->src, .size = size,
                                                  .at = args->walk->at, .length = &length);
        args->walk->at += length;
        if (character == '\n')
        {
            args->walk->line += 1u;
            args->walk->col = 0u;
            args->walk->line_start = args->walk->at;
        }
        else
        {
            args->walk->col += (character >= 0x10000u) ? 2u : 1u;
        }
    }
    return (CliTextPosition){args->walk->line, args->walk->col};
}

// the pattern read as its parts into the matcher's storage: their count, 0 where its language is none read here
EMBED_INLINE unsigned int search_pattern(const ShapeSearchCtx *args)
{
    const char *language = args->language;
    unsigned long long size = args->size;
    args->work_state->holes.count = 0u;
    if (!EMBED_CALL(cli_shape_languages_internal.tokens, CliShapeLanguagesCtx, .language = language,
                    .src = args->pattern, .size = size, .tokens = &args->work_state->parts, .holes = &args->work_state->holes))
    {
        return 0u;
    }
    for (unsigned int at = 0u; at < args->work_state->parts.count; at += 1u)
    {
        args->work_state->hole_of[at] = CLI_SHAPE_HOLES;
    }
    for (unsigned int at = 0u; at < args->work_state->holes.count; at += 1u)
    {
        if (args->work_state->holes.hole[at].token < args->work_state->parts.count)
        {
            args->work_state->hole_of[args->work_state->holes.hole[at].token] = at;
        }
    }
    // a statement's end and a block's close the pattern's own end puts are no parts of it
    unsigned int count = args->work_state->parts.count;
    while ((count > 0u) && (args->work_state->hole_of[count - 1u] == CLI_SHAPE_HOLES) &&
           ((args->work_state->parts.type[count - 1u] == CLI_SHAPE_BREAK) ||
            (args->work_state->parts.start[count - 1u] == args->work_state->parts.end[count - 1u])))
    {
        count -= 1u;
    }
    args->work_state->matcher.parts = &args->work_state->parts;
    return count;
}

// the template written with each placeholder as the code it took into `out`
EMBED_INLINE void search_fill(const ShapeSearchCtx *args)
{
    const CliShapeTokens *const code = args->work_state->matcher.tokens;
    const char *rest = args->template_text;
    for (const char *open = cellul.chr(&(CatenaFinitaCfg){.src = rest, .cap = CLI_POOL_BYTES, .byte = '$'});
         open != NULL; open = cellul.chr(&(CatenaFinitaCfg){.src = rest, .cap = CLI_POOL_BYTES, .byte = '$'}))
    {
        mmgr_line_put_n(args->out, rest, (unsigned long long)(open - rest));
        const char *const after = open + 1;
        const char *const close = cellul.chr(&(CatenaFinitaCfg){.src = after, .cap = CLI_POOL_BYTES, .byte = '$'});
        if (close == NULL)
        {
            mmgr_line_ch(args->out, '$');
            rest = after;
            continue;
        }
        const char *const colon =
            memor.chr(&(MemoriaCfg){.src = after, .val = ':', .bytes = (embed_word)(close - after)});
        const unsigned long long name_size = (unsigned long long)(((colon != NULL) ? colon : close) - after);
        const unsigned int bound = EMBED_CALL(cli_shape_internal.bind, CliShapeCtx,
                                              .matcher_read = &args->work_state->matcher, .name = after, .size = name_size);
        if (bound == CLI_SHAPE_HOLES)
        {
            mmgr_line_ch(args->out, '$');
            rest = after;
            continue;
        }
        const unsigned int from = args->work_state->matcher.bound_from[bound];
        const unsigned int bound_to = args->work_state->matcher.bound_to[bound];
        // the parts of a code are far inside what an unsigned int counts
        const unsigned int to =
            bound_to - (unsigned int)memor.run_last(
                           &(MemoriaCfg){.src = code->type + from, .bytes = bound_to - from, .val = CLI_SHAPE_BREAK});
        if (to > from)
        {
            mmgr_line_put_n(args->out, args->work_state->matcher.src + code->start[from],
                            code->end[to - 1u] - code->start[from]);
        }
        rest = close + 1;
    }
    mmgr_line_put(args->out, rest);
}

// The search's work state taken for `code_capacity` tokens of the code and `part_capacity` of the pattern. NULL where
// the cellblock could not meet it
EMBED_INLINE CliShapeSearchWorkState *search_work_state_alloc(const ShapeSearchCtx *args)
{
    // the starts and ends of both and each part's hole, then the types of both, then their roles
    const unsigned long long words = (2ULL * args->code_capacity) + (3ULL * args->part_capacity);
    const unsigned long long bytes = 2ULL * ((unsigned long long)args->code_capacity + args->part_capacity);
    // the work state lives for the one search: a cell of the temporary tier
    CliShapeSearchWorkState *const work_state = g_platform_guard->temporary_buf_alloc(
        sizeof(*work_state) + (words * sizeof(unsigned int)) + bytes, g_cli_shape_owner);
    if (work_state == NULL)
    {
        return NULL;
    }
    // the lists start past the work state, on a boundary of the work state's pointers. The types go past the words, and
    // the roles past the types
    unsigned int *const list_entries = (unsigned int *)(void *)(work_state + 1);
    unsigned char *const types = (unsigned char *)(void *)(list_entries + words);
    unsigned char *const roles = types + args->code_capacity + args->part_capacity;
    work_state->code =
        (CliShapeTokens){types, roles, list_entries, list_entries + args->code_capacity, 0u, args->code_capacity, 0};
    work_state->parts = (CliShapeTokens){types + args->code_capacity,
                                         roles + args->code_capacity,
                                         list_entries + (2ULL * args->code_capacity),
                                         list_entries + (2ULL * args->code_capacity) + args->part_capacity,
                                         0u,
                                         args->part_capacity,
                                         0};
    work_state->hole_of = list_entries + (2ULL * args->code_capacity) + (2ULL * args->part_capacity);
    work_state->matcher.ends = NULL;
    work_state->matcher.ends_top = 0u;
    work_state->matcher.ends_capacity = 0u;
    return work_state;
}

void cli_shape_search(const CliShapeLanguagesCfg *args)
{
    const char *src = args->src;
    const char *pattern = args->pattern;
    unsigned long long from = 0ULL;
    unsigned long long to = 0ULL;
    EMBED_CALL(cli_text_size_from_u_64s.trim, CliTextSizeFromU64sCfg, .text = pattern,
               .size = cellul.len(&(CatenaFinitaCfg){.src = pattern, .cap = CLI_POOL_BYTES}), .from_u64s = &from,
               .to_u64s = &to);
    // a token takes a byte at the least. Thus the code contains no more tokens than bytes, and nor does the pattern.
    // Each stays below its max, which an unsigned int stores
    const unsigned int code_capacity =
        (args->size < CLI_SHAPE_TOKENS) ? ((unsigned int)args->size + 1u) : CLI_SHAPE_TOKENS;
    const unsigned int part_capacity =
        ((to - from) < CLI_SHAPE_PATTERN) ? ((unsigned int)(to - from) + 1u) : CLI_SHAPE_PATTERN;
    CliShapeSearchWorkState *const work_state = EMBED_CALL(search_work_state_alloc, ShapeSearchCtx,
                                                           .code_capacity = code_capacity, .part_capacity = part_capacity);
    if (work_state == NULL)
    {
        return;
    }
    work_state->matcher.pattern = pattern + from;
    work_state->matcher.part_count = EMBED_CALL(search_pattern, ShapeSearchCtx, .work_state = work_state,
                                                .language = args->language, .pattern = pattern + from,
                                                .size = to - from);
    work_state->matcher.hole_of = work_state->hole_of;
    work_state->matcher.holes = &work_state->holes;
    if ((work_state->matcher.part_count == 0u) ||
        !EMBED_CALL(cli_shape_languages_internal.tokens, CliShapeLanguagesCtx, .language = args->language, .src = src,
                    .size = args->size, .tokens = &work_state->code, .holes = NULL))
    {
        g_platform_guard->persistent_buf_release(work_state->matcher.ends, g_cli_shape_owner);
        work_state->matcher.ends = NULL;
        work_state->matcher.ends_top = 0u;
        work_state->matcher.ends_capacity = 0u;
        g_platform_guard->persistent_buf_release(work_state, g_cli_shape_owner);
        return;
    }
    work_state->matcher.src = src;
    work_state->matcher.tokens = &work_state->code;
    CliShapeWalk walk = {0ULL, 0u, 0u, 0ULL};
    for (unsigned int at = 0u; at < work_state->code.count;)
    {
        unsigned int end = 0u;
        work_state->matcher.steps = 0u;
        work_state->matcher.bound_count = 0u;
        if ((work_state->code.type[at] == CLI_SHAPE_BREAK) ||
            !EMBED_CALL(cli_shape_matcher_internal.from, CliShapeMatcherCtx, .matcher = &work_state->matcher,
                        .part = 0u, .at = at, .end = &end))
        {
            at += 1u;
            continue;
        }
        // the parts of a code are far inside what an unsigned int counts
        end -= (unsigned int)memor.run_last(
            &(MemoriaCfg){.src = work_state->code.type + at, .bytes = end - at, .val = CLI_SHAPE_BREAK});
        if (end == at)
        {
            at += 1u;
            continue;
        }
        CliShapeFound found = {{0u, 0u}, {0u, 0u}, NULL, 0ULL, NULL, 0ULL, 0};
        found.from = EMBED_CALL(search_walk, ShapeSearchCtx, .src = src, .size = args->size, .walk = &walk,
                                .byte = work_state->code.start[at]);
        found.line = src + walk.line_start;
        const unsigned long long line_size = EMBED_CALL(cli_text_at.line_at, CliTextAtCfg, .text = found.line,
                                                        .at = 0ULL, .size = args->size - walk.line_start)
                                                 .stop;
        found.line_size =
            EMBED_CALL(cli_text_size_byte.trimmed_end, CliTextSizeByteCfg, .text = found.line, .size = line_size);
        found.to = EMBED_CALL(search_walk, ShapeSearchCtx, .src = src, .size = args->size, .walk = &walk,
                              .byte = work_state->code.end[end - 1u]);
        VerbaLinea with = {NULL, 0ULL, 0ULL, NULL, NULL, 0ULL};
        if (args->template_text != NULL)
        {
            // the template's bytes, and for each placeholder, 3 bytes of it at the least, what the match spans at max
            const unsigned long long template_length =
                cellul.len(&(CatenaFinitaCfg){.src = args->template_text, .cap = CLI_POOL_BYTES});
            const unsigned long long span =
                (unsigned long long)(work_state->code.end[end - 1u] - work_state->code.start[at]);
            const unsigned long long with_capacity =
                template_length + (((template_length / 3ULL) + 1ULL) * span) + 1ULL;
            char *const with_cell = g_platform_guard->temporary_buf_alloc(with_capacity, g_cli_shape_owner);
            with = mmgr_line_over(with_cell, with_capacity);
            EMBED_CALL(search_fill, ShapeSearchCtx, .work_state = work_state, .template_text = args->template_text,
                       .out = &with);
            found.has_with = mmgr_line_ok(&with);
            found.with = with.out;
            found.with_size = with.at;
        }
        EMBED_CALL(args->each, CliShapeEachCfg, .context = args->context, .found = &found);
        g_platform_guard->persistent_buf_release(with.out, g_cli_shape_owner);
        at = end;
    }
    g_platform_guard->persistent_buf_release(work_state->matcher.ends, g_cli_shape_owner);
    work_state->matcher.ends = NULL;
    work_state->matcher.ends_top = 0u;
    work_state->matcher.ends_capacity = 0u;
    g_platform_guard->persistent_buf_release(work_state, g_cli_shape_owner);
}
