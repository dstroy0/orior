// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// game_caster.c: the shapes of the shape casters of a game, as the shape editor of Unity's Shadow Caster 2D gives them
// (game_format.md). The walk reads each point of a shape caster, and the point keeps the place of its line. After the
// sort of the names, that line reads again for the object that it names. Then the points sort by their object, and
// each object takes the first of its points and their count.
//
// An object takes the caster layers and the points of its parent where it gives none. Then the read checks each point
// and each shape
#include "game_internal.h"

unsigned int game_caster_point_read(GameRead *read, const StatementWord *words, unsigned int count, unsigned int at)
{
    Reddo2dGame *const game = read->game;
    if (count != 4u)
    {
        return REDDO2D_WORD_COUNT;
    }
    if (game->count.caster_points == game->room.caster_points)
    {
        return REDDO2D_TABLE_FULL;
    }
    double numbers[2] = {0.0, 0.0};
    unsigned int answer = statement_number(words[2], &numbers[0]);
    answer = (answer == REDDO2D_READ) ? statement_number(words[3], &numbers[1]) : answer;
    Reddo2dCasterPoint *const point = &game->caster_points[game->count.caster_points];
    answer = (answer == REDDO2D_READ) ? statement_fixed(numbers[0], &point->x) : answer;
    answer = (answer == REDDO2D_READ) ? statement_fixed(numbers[1], &point->y) : answer;
    point->object = REDDO2D_NONE;
    point->line = read->line;
    point->at = at;
    game->count.caster_points += (answer == REDDO2D_READ) ? 1u : 0u;
    return answer;
}

// the order of two caster points by the place of their object, then by the place of their line in the text
static int caster_point_order(const void *left, const void *right)
{
    const Reddo2dCasterPoint *const one = (const Reddo2dCasterPoint *)left;
    const Reddo2dCasterPoint *const other = (const Reddo2dCasterPoint *)right;
    const int same = one->object == other->object;
    const int before = (one->object < other->object) || (same && (one->at < other->at));
    const int after = (one->object > other->object) || (same && (one->at > other->at));
    return before ? -1 : (after ? 1 : 0);
}

unsigned int game_caster_points_resolved(Reddo2dGame *game, const char *text, unsigned int length,
                                         const CellOwner *owner, unsigned int *line_out)
{
    unsigned int answer = REDDO2D_READ;
    for (unsigned int at = 0u; (answer == REDDO2D_READ) && (at < game->count.caster_points); at += 1u)
    {
        Reddo2dCasterPoint *const point = &game->caster_points[at];
        *line_out = point->line;
        answer = game_line_named(game, text, length, point->at, REDDO2D_GAME_OBJECT, &point->object);
    }
    if (answer != REDDO2D_READ)
    {
        return answer;
    }
    if (statement_sorted(game->caster_points, game->count.caster_points, EMBED_SIZEOF(Reddo2dCasterPoint),
                         caster_point_order, owner) == REDDO2D_NONE)
    {
        *line_out = 0u;
        return REDDO2D_NO_CELL;
    }
    // The walk goes from the last point to the first. Thus the first point of each object is the last that it puts
    for (unsigned int at = game->count.caster_points; at > 0u; at -= 1u)
    {
        Reddo2dObject *const object = &game->objects[game->caster_points[at - 1u].object];
        object->caster_first = at - 1u;
        object->caster_points += 1u;
    }
    return REDDO2D_READ;
}

void game_caster_parented(Reddo2dObject *object, const Reddo2dObject *parent)
{
    const int shaped = (parent != EMBED_NULL) && (object->caster_points == 0u);
    object->caster_first = shaped ? parent->caster_first : object->caster_first;
    object->caster_points = shaped ? parent->caster_points : object->caster_points;
    const unsigned int layers =
        ((parent != EMBED_NULL) && (object->caster_layers == 0u)) ? parent->caster_layers : object->caster_layers;
    object->caster_layers = (layers == 0u) ? REDDO2D_LAYERS_ALL : layers;
}

unsigned int game_casters_checked(const Reddo2dGame *game, unsigned int *line_out)
{
    const embed_i32 shape = REDDO2D_FIXED(REDDO2D_CASTER_SHAPE_EDITOR);
    for (unsigned int at = 0u; at < game->count.caster_points; at += 1u)
    {
        const Reddo2dCasterPoint *const point = &game->caster_points[at];
        if (game->objects[point->object].value[REDDO2D_OBJECT_SHADOW_CASTER] != shape)
        {
            *line_out = point->line;
            return REDDO2D_UNKNOWN;
        }
    }
    for (unsigned int at = 0u; at < game->count.objects; at += 1u)
    {
        const Reddo2dObject *const object = &game->objects[at];
        if ((object->value[REDDO2D_OBJECT_SHADOW_CASTER] == shape) && (object->caster_points != 0u) &&
            (object->caster_points < 3u))
        {
            *line_out = object->line;
            return REDDO2D_RANGE;
        }
    }
    return REDDO2D_READ;
}
