// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// game_batch.c: the calls of game_batch.h
#include "game_batch.h"
#include "../../../includes/program/command_line/command_line_base.h"
#include "../../../includes/reddo/reddo2d/game.h"
#include "../../../includes/reddo/reddo2d/runner.h"
#include "../../../includes/text/messages/messages.h"

unsigned int game_batch_layers(const CompositorSurface *surface, embed_u32 *layers_out)
{
    // The bit `layer` of `apart` is 1 where a lamp or an edge acts on one of `layer` and the next layer and not on
    // the other
    embed_u32 apart = 0u;
    for (embed_u32 at = 0u; at < surface->lamps; at += 1u)
    {
        apart |= surface->lamp[at].layers ^ (surface->lamp[at].layers >> 1u);
    }
    for (embed_u32 at = 0u; at < surface->edges; at += 1u)
    {
        apart |= surface->edge[at].layers ^ (surface->edge[at].layers >> 1u);
    }
    unsigned int batches = 1u;
    layers_out[0] = 1u << REDDO2D_LAYER_FAR;
    for (unsigned int layer = REDDO2D_LAYER_NEAR; layer < REDDO2D_ROOM_LAYERS; layer += 1u)
    {
        if (((apart >> (layer - 1u)) & 1u) != 0u)
        {
            layers_out[batches] = 0u;
            batches += 1u;
        }
        layers_out[batches - 1u] |= 1u << layer;
    }
    return batches;
}

unsigned int game_batch_first_layer(embed_u32 layers)
{
    unsigned int layer = 0u;
    while (((layers >> layer) & 1u) == 0u)
    {
        layer += 1u;
    }
    return layer;
}

int game_batch_lamp_parts(const embed_u32 *layers, unsigned int batches, unsigned int batch, embed_u32 lamp_layers)
{
    const int before = (batch > 0u) && ((lamp_layers & layers[batch - 1u]) == 0u);
    const int after = ((batch + 1u) < batches) && ((lamp_layers & layers[batch + 1u]) == 0u);
    return before || after;
}

unsigned int game_batch_value(embed_u32 layers, unsigned int batch, char *value)
{
    VerbaLinea line = mmgr_line_over(value, R2D_GAME_EDITOR_VALUE_BYTES);
    mmgr_line_decimal(&line, batch, 1u);
    for (unsigned int layer = 0u; layer < REDDO2D_ROOM_LAYERS; layer += 1u)
    {
        if (((layers >> layer) & 1u) != 0u)
        {
            mmgr_line_ch(&line, ' ');
            mmgr_line_put(&line, reddo2d_room_layers[layer]);
        }
    }
    // a value is shorter than R2D_GAME_EDITOR_VALUE_BYTES, which an unsigned int holds
    return (unsigned int)mmgr_line_finish(&line);
}

unsigned int game_batch_lamp_value(const Reddo2dLight *light, const GameBatchRow *row, char *value)
{
    VerbaLinea line = mmgr_line_over(value, R2D_GAME_EDITOR_VALUE_BYTES);
    command_line_message_put(&(MessageCfg){.id = "r2d.batch-lamp",
                                           .out = &line,
                                           .names = (const char *const[]){"kind"},
                                           .values = &reddo2d_light_kinds[light->kind],
                                           .count = 1u,
                                           .number_names = (const char *const[]){"tiles", "edges"},
                                           .numbers = (const unsigned long long[]){row->tiles, row->edges},
                                           .number_count = 2u});
    // a value is shorter than R2D_GAME_EDITOR_VALUE_BYTES, which an unsigned int holds
    return (unsigned int)mmgr_line_finish(&line);
}

int game_batch_framed(const GameLens *lens, unsigned int drawn, long long place, unsigned int axis)
{
    // rounded up, as the lens rounds down
    const long long way = -game_lens_floored(-place, (long long)drawn);
    return game_lens_pixels(lens, way, axis);
}

CompositorRect game_batch_tiles_framed(const GameLens *lens, unsigned int drawn, const CompositorRect *tiles)
{
    // a count of tiles times a side is a place of a raster, far inside an int
    const long long side = REDDO2D_FIXED((int)COMPOSITOR_TILE);
    const int left = game_batch_framed(lens, drawn, tiles->x * side, 0u);
    const int top = game_batch_framed(lens, drawn, tiles->y * side, 1u);
    return (CompositorRect){left, top, game_batch_framed(lens, drawn, (tiles->x + tiles->width) * side, 0u) - left,
                            game_batch_framed(lens, drawn, (tiles->y + tiles->height) * side, 1u) - top};
}
