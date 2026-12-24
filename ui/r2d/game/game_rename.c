// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// game_rename.c: a new name of an instance, or of each selected one (game_rename.h). A name goes into the line of its
// instance and into the `parent` of each of its children, as one write (game_family.h)
#include "game_rename.h"
#include "game_family.h"
#include "game_picks.h"
#include "game_tree.h"

#include "../../../includes/text/text.h"
#include "cellularum_laboro/cellularum_laboro.h"
#include "memoria_operor/memoria_operor.h"

// The write of the names. The place of each instance among the instances of the new text is its own. Then come a mark
// for each instance that gets a name, the number after that name, and a mark for each line that changes. A number of 0
// is the name alone. Last, the text of the two names of one line
typedef struct
{
    unsigned int places[REDDO2D_INSTANCES];
    unsigned char takes[REDDO2D_INSTANCES];
    unsigned int number[REDDO2D_INSTANCES];
    unsigned char lines[REDDO2D_INSTANCES];
    char own[REDDO2D_CHAIN_BYTES];
    char parent[REDDO2D_CHAIN_BYTES];
} GameRename;

static GameRename s_rename;

// The new name of the instance `at` into `out` of REDDO2D_CHAIN_BYTES. 1, or 0 where it goes past that bound
static int rename_named(const GameRenameCfg *args, unsigned int at, char *out)
{
    VerbaLinea line = mmgr_line_over(out, REDDO2D_CHAIN_BYTES);
    mmgr_line_put(&line, args->name);
    if (s_rename.number[at] != 0u)
    {
        mmgr_line_ch(&line, '_');
        mmgr_line_decimal(&line, s_rename.number[at], 1u);
    }
    return mmgr_line_finish(&line) != 0ULL;
}

// the new name in the line of its instance, and in the `parent` of a child
static int rename_edited(const void *context, unsigned int at, GameNestEdit *edit_out)
{
    // Explicit cast reads the context as the call of the names
    const GameRenameCfg *const args = (const GameRenameCfg *)context;
    const unsigned int up = args->game->placements[at].parent;
    const int parented = (up != REDDO2D_NONE) && (s_rename.takes[up] != 0u);
    const int named = s_rename.takes[at] != 0u;
    *edit_out = (GameNestEdit){.name = named ? s_rename.own : NULL,
                               .parented = parented ? 1u : 0u,
                               .parent = parented ? s_rename.parent : NULL};
    return (!named || rename_named(args, at, s_rename.own)) && (!parented || rename_named(args, up, s_rename.parent));
}

// The number after the new name and a `_` in the name `own`, 0 where it has none. `letters` is the length of the new
// name. A number past `most` does not count
static unsigned long long rename_number(const char *own, const char *name, size_t letters, unsigned int most)
{
    if ((EMBED_CALL(memor.cmp, MemoriaCfg, .src = own, .other = name, .bytes = (embed_word)letters) != 0) ||
        (own[letters] != '_'))
    {
        return 0ULL;
    }
    unsigned long long end = 0ULL;
    const unsigned long long size = EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = own, .cap = REDDO2D_CHAIN_BYTES);
    const unsigned long long number =
        EMBED_CALL(text_at_size.number, TextAtSizeCfg, .text = own, .at = letters + 1u, .size = size, .end = &end);
    return ((end == size) && (number <= most)) ? number : 0ULL;
}

// The instances that get a name, and the number after each of their names. The numbers begin past those that the other
// names have. The answer is REDDO2D_READ, or REDDO2D_TWICE where another instance has the name
static unsigned int rename_numbered(const GameRenameCfg *args)
{
    const Reddo2dGame *const game = args->game;
    const unsigned int count = game->count.placements;
    const size_t letters = EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = args->name, .cap = REDDO2D_CHAIN_BYTES);
    unsigned long long greatest = 0ULL;
    int twice = 0;
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        const int takes = (at == args->index) || (args->every && r2d_game_picks.has(&(R2dGamePicksCfg){.index = at}));
        s_rename.places[at] = at;
        s_rename.takes[at] = takes ? 1u : 0u;
        const char *const own = game->placements[at].name;
        twice = twice || (!takes && EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = own, .other = args->name,
                                               .cap = REDDO2D_CHAIN_BYTES));
        const unsigned long long number = takes ? 0ULL : rename_number(own, args->name, letters, count);
        greatest = (number > greatest) ? number : greatest;
    }
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        const int numbered = (s_rename.takes[at] != 0u) && (at != args->index);
        greatest += numbered ? 1ULL : 0ULL;
        // a number is two times the count of the instances at most
        s_rename.number[at] = numbered ? (unsigned int)greatest : 0u;
        const unsigned int up = game->placements[at].parent;
        s_rename.lines[at] =
            ((s_rename.takes[at] != 0u) || ((up != REDDO2D_NONE) && (s_rename.takes[up] != 0u))) ? 1u : 0u;
    }
    return twice ? REDDO2D_TWICE : REDDO2D_READ;
}

unsigned int game_rename_written(const GameRenameCfg *args)
{
    const unsigned int count = args->game->count.placements;
    if (args->name[0] == '\0')
    {
        return REDDO2D_WORD_COUNT;
    }
    if (!args->every && EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = args->game->placements[args->index].name,
                                   .other = args->name, .cap = REDDO2D_CHAIN_BYTES))
    {
        return REDDO2D_READ;
    }
    if (rename_numbered(args) != REDDO2D_READ)
    {
        return REDDO2D_TWICE;
    }
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        if ((s_rename.takes[at] != 0u) && !rename_named(args, at, s_rename.own))
        {
            return REDDO2D_TEXT_LONG;
        }
    }
    const unsigned int answer = EMBED_CALL(game_family_written, GameFamilyCfg, .game = args->game, .key = args->key,
                                           .marks = s_rename.lines, .edited = rename_edited, .context = args);
    if (answer == REDDO2D_READ)
    {
        EMBED_CALL(r2d_game_tree.moved, R2dGameTreeCfg, .places = s_rename.places, .count = count);
    }
    return answer;
}
