// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// game_inspector_group.c: the calls of game_inspector_group.h, with the steps that only they take
#include "game_inspector_group.h"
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
#include "game_nest_line.h"
#include "memoria_operor/memoria_operor.h"
#include "verba_scribo/verba_linea.h"
#include "verba_scribo/verba_scribo.h"

// the words of an `instance` line before its keys: the object, x and y
#define GROUP_PLACES 3u

// the light of the object of the instance `at`, REDDO2D_NONE for none
unsigned int game_group_lamp(const Reddo2dGame *game, unsigned int at)
{
    return game->objects[game->placements[at].object].lamp;
}

// The keys of the line at `at` of the `length` bytes at `text` into `keys`. The answer is the count of them, 0 where
// the line does not read
unsigned int game_group_keyed(const char *text, unsigned long long length, unsigned int at, Reddo2dGameKey *keys)
{
    unsigned int count = 0u;
    // the read of the game took the text, which is at most REDDO2D_FILE_BYTES
    const int reads = (at < length) && (length <= REDDO2D_FILE_BYTES) &&
                      (EMBED_CALL(reddo2d_game.keys, Reddo2dGameCfg, .text = text, .length = (unsigned int)length,
                                  .at = at, .keys_out = keys, .keys_count_out = &count) == REDDO2D_READ);
    return reads ? count : 0u;
}

// 1 where two keys of the text `text` have one value: both lines give the same bytes, or neither of them gives one
int game_group_alike(const char *text, const Reddo2dGameKey *one, const Reddo2dGameKey *other)
{
    const int given = one->at != REDDO2D_NONE;
    return (given == (other->at != REDDO2D_NONE)) &&
           (!given || ((one->length == other->length) &&
                       (EMBED_CALL(memor.cmp, MemoriaCfg, .src = text + one->at, .other = text + other->at,
                                   .bytes = (embed_word)one->length) == 0)));
}

// 1 where the value `word` of the instances `one` and `other` differs
int game_group_differs(const Reddo2dPlacement *one, const Reddo2dPlacement *other, unsigned int word)
{
    if (word < GROUP_PLACES)
    {
        const int apart[GROUP_PLACES] = {one->object != other->object, one->x != other->x, one->y != other->y};
        return apart[word];
    }
    const unsigned int key = word - GROUP_PLACES;
    if (key < REDDO2D_PLACEMENT_VALUES)
    {
        return one->value[key] != other->value[key];
    }
    // two instances have one name only where neither has a name
    return (key == REDDO2D_PLACEMENT_NAME) ? ((one->name[0] != '\0') || (other->name[0] != '\0'))
                                           : (one->parent != other->parent);
}

// the end of the line that begins at `at`
unsigned int game_group_end(const EachTextLengthCfg *args, unsigned int at)
{
    // the length is REDDO2D_FILE_BYTES at most, as inspector_group_fits tested
    return EMBED_CALL(game_nest_line_end, GameNestLineCfg, .text = args->text, .length = (unsigned int)args->length,
                      .at = at);
}
