// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// game_copy_block.c: the calls of game_copy_block.h, with the steps that only they take
#include "game_copy_block.h"
#include "../../../includes/base/arith/arith.h"
#include "../../../includes/base/system_calls/query_internal.h"
#include "../../../includes/develop/editor/document.h"
#include "../../../includes/develop/editor/view.h"
#include "../../../includes/graphics/compositor/compositor.h"
#include "../../../includes/graphics/compositor/compositor_internal.h"
#include "../../../includes/program/command_line/command_line_base.h"
#include "../../../includes/program/command_line/command_line_base_calls.h"
#include "../../../includes/program/command_line/commands.h"
#include "../../../includes/reddo/reddo2d/answer.h"
#include "../../../includes/reddo/reddo2d/game.h"
#include "../../../includes/reddo/reddo2d/play.h"
#include "../../../includes/reddo/reddo2d/runner.h"
#include "../../../includes/reddo/reddo2d/statement.h"
#include "../../../includes/reddo/reddo2d/transform.h"
#include "../../../includes/reddo/reddo2d/world.h"
#include "../../../includes/text/messages/messages.h"
#include "../../../includes/text/text.h"
#include "../../../includes/window/image.h"
#include "../../../includes/window/input_event.h"
#include "../console.h"
#include "cellularum_laboro/cellularum_laboro.h"
#include "embed_dispatch_layout.h"
#include "embed_types.h"
#include "memoria_operor/memoria_operor.h"
#include "verba_scribo/verba_linea.h"
#include "verba_scribo/verba_scribo.h"

// the digits of the number of a name at most. A name with more has no number
#define BLOCK_DIGITS 9u

// A name in the sort: its bytes, the bytes of its stem, and its number, 0 for none. `line` is its line in the block, or
// REDDO2D_NONE for a name of the game
typedef struct
{
    const char *name;
    unsigned int stem;
    unsigned int number;
    unsigned int line;
} BlockName;

static BlockName block_name(const char *name, unsigned int line);
static int block_stem_order(const BlockName *left, const BlockName *right);
static int block_name_order(const void *left, const void *right);
static int block_stem_named(const GameCopyBlockCfg *args, const BlockName *names, unsigned int count);

// The record of the name `name`. A number has no 0 before its first digit, and a stem before its `_`
static BlockName block_name(const char *name, unsigned int line)
{
    // a name is REDDO2D_CHAIN_BYTES at most
    const unsigned int length =
        (unsigned int)EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = name, .cap = REDDO2D_CHAIN_BYTES);
    BlockName out = {.name = name, .stem = length, .number = 0u, .line = line};
    const char *const mark = EMBED_CALL(cellul.chr_last, CatenaFinitaCfg, .src = name, .cap = length, .byte = '_');
    if ((mark == NULL) || (mark == name))
    {
        return out;
    }
    // the mark is inside the name
    const unsigned int stem = (unsigned int)(mark - name);
    const unsigned int first = stem + 1u;
    if ((first == length) || ((length - first) > BLOCK_DIGITS) || (name[first] == '0'))
    {
        return out;
    }
    unsigned long long end = 0ULL;
    const unsigned long long number =
        EMBED_CALL(text_at_size.number, TextAtSizeCfg, .text = name, .at = first, .size = length, .end = &end);
    if (end == length)
    {
        out.stem = stem;
        // a number of BLOCK_DIGITS digits is inside an unsigned int
        out.number = (unsigned int)number;
    }
    return out;
}

// the order of two stems
static int block_stem_order(const BlockName *left, const BlockName *right)
{
    const unsigned int bytes = (left->stem < right->stem) ? left->stem : right->stem;
    const int order = EMBED_CALL(memor.cmp, MemoriaCfg, .src = left->name, .other = right->name, .bytes = bytes);
    return (order != 0) ? order : ((left->stem > right->stem) ? 1 : ((left->stem < right->stem) ? -1 : 0));
}

// the order of the names: by stem, then by number, and a name of the game before the same name of the block
static int block_name_order(const void *left, const void *right)
{
    // Explicit casts read the elements of the sort as the records that they are
    const BlockName *const one = (const BlockName *)left;
    const BlockName *const other = (const BlockName *)right;
    const int stem = block_stem_order(one, other);
    if (stem != 0)
    {
        return stem;
    }
    if (one->number != other->number)
    {
        return (one->number > other->number) ? 1 : -1;
    }
    const int mine = one->line != REDDO2D_NONE;
    const int theirs = other->line != REDDO2D_NONE;
    return mine - theirs;
}

// The new names of the lines among the `count` sorted records of one stem. 1, or 0 where a name passes its bound
static int block_stem_named(const GameCopyBlockCfg *args, const BlockName *names, unsigned int count)
{
    unsigned int greatest = names[count - 1u].number;
    int fits = 1;
    for (unsigned int at = 0u; fits && (at < count); at += 1u)
    {
        const BlockName *const name = &names[at];
        if (name->line == REDDO2D_NONE)
        {
            continue;
        }
        const int meets =
            (at != 0u) && (names[at - 1u].line == REDDO2D_NONE) && (names[at - 1u].number == name->number);
        VerbaLinea out = mmgr_line_over(args->names_out[name->line], REDDO2D_CHAIN_BYTES);
        if (meets)
        {
            greatest += 1u;
            mmgr_line_put_n(&out, name->name, name->stem);
            mmgr_line_ch(&out, '_');
            mmgr_line_decimal(&out, greatest, 1u);
        }
        else
        {
            mmgr_line_put(&out, name->name);
        }
        fits = mmgr_line_finish(&out) != 0ULL;
    }
    return fits;
}

int game_copy_block_named(const GameCopyBlockCfg *args)
{
    const Reddo2dGame *const game = args->game;
    const GameCopyBlock *const block = args->block;
    // one more for the name that the write takes
    const size_t room = (size_t)game->count.placements + block->count + 1u;
    BlockName *const names = g_platform_guard->temporary_buf_alloc(room * sizeof(*names), g_game_editor_owner);
    if (names == NULL)
    {
        return 0;
    }
    unsigned int count = 0u;
    for (unsigned int at = 0u; at < game->count.placements; at += 1u)
    {
        if (game->placements[at].name[0] != '\0')
        {
            names[count] = block_name(game->placements[at].name, REDDO2D_NONE);
            count += 1u;
        }
    }
    if (args->taken != NULL)
    {
        names[count] = block_name(args->taken, REDDO2D_NONE);
        count += 1u;
    }
    for (unsigned int line = 0u; line < block->count; line += 1u)
    {
        args->names_out[line][0] = '\0';
        if (block->lines[line].name[0] != '\0')
        {
            names[count] = block_name(block->lines[line].name, line);
            count += 1u;
        }
    }
    int fits = (count == 0u) ||
               (statement_sorted(names, count, sizeof(*names), block_name_order, g_game_editor_owner) != REDDO2D_NONE);
    for (unsigned int first = 0u; fits && (first < count);)
    {
        unsigned int end = first + 1u;
        while ((end < count) && (block_stem_order(&names[first], &names[end]) == 0))
        {
            end += 1u;
        }
        fits = block_stem_named(args, names + first, end - first);
        first = end;
    }
    g_platform_guard->buf_release(names, g_game_editor_owner);
    return fits;
}
