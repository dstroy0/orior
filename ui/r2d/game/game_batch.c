// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// game_batch.c: the light batches of the frame in the game editor (game_batch.h). The read takes the lamps and the
// caster edges that the last draw gave to the surface of the compositor. Two layers side by side are in one batch where
// each lamp and each edge acts on both or on neither.
//
// The table holds each row that the room can have, at a bound that the build knows. The counts of a row come once, at
// the read. The edges of the selected lamp come from the compositor at each show
#include "game_batch.h"

#include "../../../includes/messages/messages.h"

// the most rows: for each layer of the room, a row of its batch and one for each light and each instance of the game
#define GAME_BATCH_ROWS (REDDO2D_ROOM_LAYERS * (1u + REDDO2D_LIGHTS + REDDO2D_INSTANCES))

// the runner opens one surface, the first
#define GAME_BATCH_SURFACE 0u

// one pixel in 16.16, as the edges of the compositor are floats
#define BATCH_ONE 65536.0f

// A row: its kind, a R2D_GAME_EDITOR_ROW_* kind, and its batch. For a lamp, its place among the lamps of the surface,
// and its light in the game. Then the counts of its tiles and of its edges
typedef struct
{
    unsigned int kind;
    unsigned int batch;
    unsigned int lamp;
    unsigned int light;
    unsigned int tiles;
    unsigned int edges;
} GameBatchRow;

// The batches of the last read. First whether they are open, and the bits of the layers of each batch with their count.
// Then the rows and their count. Then the selected row, R2D_GAME_EDITOR_NONE for none, and the count of its edges at
// the last show. Then the lens of that show. Last the runner of the read, NULL for none
typedef struct
{
    unsigned int open;
    embed_u32 layers[REDDO2D_ROOM_LAYERS];
    unsigned int batches;
    GameBatchRow row[GAME_BATCH_ROWS];
    unsigned int count;
    unsigned int selected;
    unsigned int edges;
    GameLens lens;
    Reddo2dRunner *runner;
} GameBatches;

static GameBatches s_batches = {.selected = R2D_GAME_EDITOR_NONE, .lens = {.scale = 1u, .shrink = 1u}};

// the first layer of the batch `batch`, whose bits are not 0
static unsigned int batch_first_layer(unsigned int batch)
{
    unsigned int layer = 0u;
    while (((s_batches.layers[batch] >> layer) & 1u) == 0u)
    {
        layer += 1u;
    }
    return layer;
}

// what the lamp `lamp` reaches on the batch `batch` into `reached`. 1, or 0 where it does not light the batch
static int batch_lamp_reached(unsigned int batch, unsigned int lamp, CompositorReached *reached)
{
    return EMBED_CALL(compositor_lamp.reached, CompositorReachedCfg, .compositor = &s_batches.runner->compositor,
                      .surface = GAME_BATCH_SURFACE, .lamp = lamp, .layer = batch_first_layer(batch),
                      .reached_out = reached);
}

// The bits of the layers of each batch. The bit `layer` of `apart` is 1 where a lamp or an edge acts on one of `layer`
// and the next layer and not on the other
static void batch_layers_read(const CompositorSurface *surface)
{
    embed_u32 apart = 0u;
    for (embed_u32 at = 0u; at < surface->lamps; at += 1u)
    {
        apart |= surface->lamp[at].layers ^ (surface->lamp[at].layers >> 1u);
    }
    for (embed_u32 at = 0u; at < surface->edges; at += 1u)
    {
        apart |= surface->edge[at].layers ^ (surface->edge[at].layers >> 1u);
    }
    s_batches.batches = 1u;
    s_batches.layers[0] = 1u << REDDO2D_LAYER_FAR;
    for (unsigned int layer = REDDO2D_LAYER_NEAR; layer < REDDO2D_ROOM_LAYERS; layer += 1u)
    {
        if (((apart >> (layer - 1u)) & 1u) != 0u)
        {
            s_batches.layers[s_batches.batches] = 0u;
            s_batches.batches += 1u;
        }
        s_batches.layers[s_batches.batches - 1u] |= 1u << layer;
    }
}

// 1 where the batch before or after `batch` is there and `lamp` does not light it
static int batch_lamp_parts(unsigned int batch, const CompositorLamp *lamp)
{
    const int before = (batch > 0u) && ((lamp->layers & s_batches.layers[batch - 1u]) == 0u);
    const int after = ((batch + 1u) < s_batches.batches) && ((lamp->layers & s_batches.layers[batch + 1u]) == 0u);
    return before || after;
}

// the row `row` kept, where the table has room
static void batch_row_kept(const GameBatchRow *row)
{
    if (s_batches.count < GAME_BATCH_ROWS)
    {
        s_batches.row[s_batches.count] = *row;
        s_batches.count += 1u;
    }
}

void game_batch_turned(const GameBatchCfg *args)
{
    s_batches.open = (s_batches.open == 0u) ? 1u : 0u;
    game_batch_cleared(args);
}

int game_batch_open(const GameBatchCfg *args)
{
    (void)args;
    return s_batches.open != 0u;
}

void game_batch_cleared(const GameBatchCfg *args)
{
    (void)args;
    s_batches.count = 0u;
    s_batches.batches = 0u;
    s_batches.selected = R2D_GAME_EDITOR_NONE;
    s_batches.edges = 0u;
    s_batches.runner = NULL;
}

void game_batch_read(const GameBatchCfg *args)
{
    if (s_batches.open == 0u)
    {
        return;
    }
    const Reddo2dScene *const scene = &args->runner->play.scene;
    const CompositorSurface *const surface = &args->runner->compositor.surface[GAME_BATCH_SURFACE];
    s_batches.runner = args->runner;
    s_batches.count = 0u;
    batch_layers_read(surface);
    for (unsigned int batch = 0u; batch < s_batches.batches; batch += 1u)
    {
        batch_row_kept(&(GameBatchRow){.kind = R2D_GAME_EDITOR_ROW_BATCH, .batch = batch});
        for (embed_u32 lamp = 0u; lamp < surface->lamps; lamp += 1u)
        {
            CompositorReached reached;
            if (!batch_lamp_reached(batch, lamp, &reached))
            {
                continue;
            }
            // the low word of the key of a lamp is its place in the gather
            const embed_u32 gathered = (embed_u32)(scene->lamp_order[lamp] & 0xffffffffu);
            batch_row_kept(
                &(GameBatchRow){.kind = batch_lamp_parts(batch, &surface->lamp[lamp]) ? R2D_GAME_EDITOR_ROW_PARTS
                                                                                      : R2D_GAME_EDITOR_ROW_LAMP,
                                .batch = batch,
                                .lamp = lamp,
                                .light = scene->lamp_light[gathered],
                                // the sides of a rectangle of tiles are 0 or more
                                .tiles = (unsigned int)reached.tiles.width * (unsigned int)reached.tiles.height,
                                .edges = reached.edges});
        }
    }
    const int kept =
        (s_batches.selected < s_batches.count) && (s_batches.row[s_batches.selected].kind != R2D_GAME_EDITOR_ROW_BATCH);
    s_batches.selected = kept ? s_batches.selected : R2D_GAME_EDITOR_NONE;
}

// the value of the row of the batch `batch`: its number, then the word of each of its layers
static unsigned int batch_value(unsigned int batch, char *value)
{
    VerbaLinea line = mmgr_line_over(value, R2D_GAME_EDITOR_VALUE_BYTES);
    mmgr_line_decimal(&line, batch, 1u);
    for (unsigned int layer = 0u; layer < REDDO2D_ROOM_LAYERS; layer += 1u)
    {
        if (((s_batches.layers[batch] >> layer) & 1u) != 0u)
        {
            mmgr_line_ch(&line, ' ');
            mmgr_line_put(&line, g_reddo2d_room_layers[layer]);
        }
    }
    // a value is shorter than R2D_GAME_EDITOR_VALUE_BYTES, which an unsigned int holds
    return (unsigned int)mmgr_line_finish(&line);
}

// the value of the row `row` of a lamp: the kind of its light, then the counts of its tiles and of its edges
static unsigned int batch_lamp_value(const GameBatchRow *row, char *value)
{
    const Reddo2dLight *const light = &s_batches.runner->play.game.lights[row->light];
    VerbaLinea line = mmgr_line_over(value, R2D_GAME_EDITOR_VALUE_BYTES);
    command_line_message_put(&(MessageCfg){.id = "r2d.batch-lamp",
                                           .out = &line,
                                           .names = (const char *const[]){"kind"},
                                           .values = &g_reddo2d_light_kinds[light->kind],
                                           .count = 1u,
                                           .number_names = (const char *const[]){"tiles", "edges"},
                                           .numbers = (const unsigned long long[]){row->tiles, row->edges},
                                           .number_count = 2u});
    // a value is shorter than R2D_GAME_EDITOR_VALUE_BYTES, which an unsigned int holds
    return (unsigned int)mmgr_line_finish(&line);
}

int game_batch_row(const GameBatchCfg *args)
{
    if (args->index >= s_batches.count)
    {
        return 0;
    }
    const GameBatchRow *const row = &s_batches.row[args->index];
    const int headed = row->kind == R2D_GAME_EDITOR_ROW_BATCH;
    R2dGameEditorRow *const out = args->row_out;
    *out = (R2dGameEditorRow){.key = headed ? command_line_message("r2d.batch")
                                            : s_batches.runner->play.game.lights[row->light].name,
                              .kind = row->kind};
    out->length = headed ? batch_value(row->batch, out->value) : batch_lamp_value(row, out->value);
    return 1;
}

int game_batch_pressed(const GameBatchCfg *args)
{
    const unsigned int before = s_batches.selected;
    const int lamp = (args->index < s_batches.count) && (s_batches.row[args->index].kind != R2D_GAME_EDITOR_ROW_BATCH);
    s_batches.selected = (lamp && (args->index != before)) ? args->index : R2D_GAME_EDITOR_NONE;
    return s_batches.selected != before;
}

// The place `place` of the drawn view on the frame, across, or down where `axis` is 1. The place is in 16.16 of a
// pixel. A pixel of the room has as many pixels of the drawn view as the scale of the draw
static int batch_framed(long long place, unsigned int axis)
{
    // rounded up, as the lens rounds down
    const long long way = -game_lens_floored(-place, (long long)s_batches.runner->fit.drawn);
    return game_lens_pixels(&s_batches.lens, way, axis);
}

// the rectangle of the tiles `tiles` of the drawn view on the frame
static CompositorRect batch_tiles_framed(const CompositorRect *tiles)
{
    // a count of tiles times a side is a place of a raster, far inside an int
    const long long side = REDDO2D_FIXED((int)COMPOSITOR_TILE);
    const int left = batch_framed(tiles->x * side, 0u);
    const int top = batch_framed(tiles->y * side, 1u);
    return (CompositorRect){left, top, batch_framed((tiles->x + tiles->width) * side, 0u) - left,
                            batch_framed((tiles->y + tiles->height) * side, 1u) - top};
}

void game_batch_shown(const GameBatchCfg *args)
{
    R2dGameEditorShown *const shown = args->shown_out;
    shown->batching = s_batches.open;
    shown->batch_row = s_batches.selected;
    shown->batch_edges = 0u;
    shown->batch_tiles = (CompositorRect){0, 0, 0, 0};
    shown->batch_frame = (CompositorRect){0, 0, 0, 0};
    s_batches.edges = 0u;
    s_batches.lens = *args->lens;
    if (s_batches.open == 0u)
    {
        return;
    }
    shown->rows = s_batches.count;
    shown->editing = R2D_GAME_EDITOR_NONE;
    shown->field_length = 0u;
    shown->field_refusal = NULL;
    CompositorReached reached;
    if ((s_batches.selected != R2D_GAME_EDITOR_NONE) &&
        batch_lamp_reached(s_batches.row[s_batches.selected].batch, s_batches.row[s_batches.selected].lamp, &reached))
    {
        shown->batch_tiles = reached.tiles;
        shown->batch_frame = batch_tiles_framed(&reached.tiles);
        shown->batch_edges = reached.edges;
        s_batches.edges = reached.edges;
    }
}

int r2d_game_editor_batching(const R2dGameEditorCfg *args)
{
    (void)args;
    return s_batches.open != 0u;
}

int r2d_game_editor_edge(const R2dGameEditorCfg *args)
{
    if ((s_batches.selected == R2D_GAME_EDITOR_NONE) || (args->index >= s_batches.edges))
    {
        return 0;
    }
    const Compositor *const compositor = &s_batches.runner->compositor;
    const CompositorEdge *const edge =
        &compositor->surface[GAME_BATCH_SURFACE].edge[compositor->lane[0].edge_reaching[args->index]];
    // an edge of a room lies far inside an int, and thus its place in 16.16 fits 64 bits
    *args->body_out = (R2dGameEditorBody){.x0 = batch_framed((long long)(edge->x0 * BATCH_ONE), 0u),
                                          .y0 = batch_framed((long long)(edge->y0 * BATCH_ONE), 1u),
                                          .x1 = batch_framed((long long)(edge->x1 * BATCH_ONE), 0u),
                                          .y1 = batch_framed((long long)(edge->y1 * BATCH_ONE), 1u),
                                          .kind = R2D_GAME_EDITOR_EDGE};
    return 1;
}
