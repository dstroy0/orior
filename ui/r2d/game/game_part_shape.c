// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// game_part_shape.c: the shapes, the light batches, the bodies and the profiler
#include "game_part.h"

// the message of the name of each row
static const char *const s_profile_names[] = {
    "r2d.profile-frame",
    "r2d.profile-physics",
    "r2d.profile-gather",
    "r2d.profile-planes",
    "r2d.profile-field",
    "r2d.profile-color",
    "r2d.profile-volume",
    "r2d.profile-lamps",
    "r2d.profile-edges",
    "r2d.profile-commands",
    "r2d.profile-sprites",
    "r2d.profile-atlases",
    "r2d.profile-sprites-rendered",
    "r2d.profile-atlases-rendered",
    "r2d.profile-tilemaps-rendered",
    "r2d.profile-normal-textures",
    "r2d.profile-light-textures",
    "r2d.profile-shadow-textures",
};

_Static_assert((EMBED_SIZEOF(s_profile_names) / EMBED_SIZEOF(s_profile_names[0])) == GAME_PROFILE_ROWS,
               "each row has its name");

// what the lamp `lamp` reaches on the batch `batch` into `reached`. 1, or 0 where it does not light the batch
static int batch_lamp_reached(const GamePart *part, unsigned int batch, unsigned int lamp, CompositorReached *reached);
// the bits of the layers of each batch of the surface `surface`, with their count
static void batch_layers_read(const GamePart *part, const CompositorSurface *surface);
// the row `row` kept, where the table has room
static void batch_row_kept(const GamePart *part, const GameBatchRow *row);
// the body `body` kept, where the table has room
static void body_kept(const GamePart *part, const GameBody *body);
// The bones and the limits of the ragdoll of the row `row` of `world`, at the share `share` of its step, kept. A
// ragdoll that has no pose gives none
static void body_ragdoll_kept(const GamePart *part, Reddo2dWorld *world, unsigned int row, embed_i32 share);

static int batch_lamp_reached(const GamePart *part, unsigned int batch, unsigned int lamp, CompositorReached *reached)
{
    return EMBED_CALL(compositor_lamp.reached, CompositorReachedCfg,
                      .compositor = &part->owns->batches->runner->compositor, .surface = GAME_BATCH_SURFACE,
                      .lamp = lamp, .layer = game_batch_first_layer(part->owns->batches->layers[batch]),
                      .reached_out = reached);
}

static void batch_layers_read(const GamePart *part, const CompositorSurface *surface)
{
    embed_u32 layers[REDDO2D_ROOM_LAYERS] = {0u};
    part->owns->batches->batches = game_batch_layers(surface, layers);
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = part->owns->batches->layers, .src = layers, .bytes = EMBED_SIZEOF(layers));
}

static void batch_row_kept(const GamePart *part, const GameBatchRow *row)
{
    if (part->owns->batches->count < GAME_BATCH_ROWS)
    {
        part->owns->batches->row[part->owns->batches->count] = *row;
        part->owns->batches->count += 1u;
    }
}

void game_batch_turned(const GamePart *part, const GameBatchCfg *args)
{
    part->owns->batches->open = (part->owns->batches->open == 0u) ? 1u : 0u;
    game_batch_cleared(part, args);
}

int game_batch_open(const GamePart *part, const GameBatchCfg *args)
{
    (void)args;
    return part->state->batches->open != 0u;
}

void game_batch_cleared(const GamePart *part, const GameBatchCfg *args)
{
    (void)args;
    part->owns->batches->count = 0u;
    part->owns->batches->batches = 0u;
    part->owns->batches->selected = R2D_GAME_EDITOR_NONE;
    part->owns->batches->edges = 0u;
    part->owns->batches->runner = EMBED_NULL;
}

void game_batch_read(const GamePart *part, const GameBatchCfg *args)
{
    if (part->owns->batches->open == 0u)
    {
        return;
    }
    const Reddo2dScene *const scene = &args->runner->play.scene;
    const CompositorSurface *const surface = &args->runner->compositor.surface[GAME_BATCH_SURFACE];
    part->owns->batches->runner = args->runner;
    part->owns->batches->count = 0u;
    batch_layers_read(part, surface);
    for (unsigned int batch = 0u; batch < part->owns->batches->batches; batch += 1u)
    {
        batch_row_kept(part, &(GameBatchRow){.kind = R2D_GAME_EDITOR_ROW_BATCH, .batch = batch});
        for (embed_u32 lamp = 0u; lamp < surface->lamps; lamp += 1u)
        {
            CompositorReached reached;
            if (!batch_lamp_reached(part, batch, lamp, &reached))
            {
                continue;
            }
            // the low word of the key of a lamp is its place in the gather
            const embed_u32 gathered = (embed_u32)(scene->lamp_order[lamp] & 0xffffffffu);
            batch_row_kept(
                part,
                &(GameBatchRow){.kind = game_batch_lamp_parts(part->owns->batches->layers, part->owns->batches->batches,
                                                              batch, surface->lamp[lamp].layers)
                                            ? R2D_GAME_EDITOR_ROW_PARTS
                                            : R2D_GAME_EDITOR_ROW_LAMP,
                                .batch = batch,
                                .lamp = lamp,
                                .light = scene->lamp_light[gathered],
                                // the sides of a rectangle of tiles are 0 or more
                                .tiles = (unsigned int)reached.tiles.width * (unsigned int)reached.tiles.height,
                                .edges = reached.edges});
        }
    }
    const int kept = (part->owns->batches->selected < part->owns->batches->count) &&
                     (part->owns->batches->row[part->owns->batches->selected].kind != R2D_GAME_EDITOR_ROW_BATCH);
    part->owns->batches->selected = kept ? part->owns->batches->selected : R2D_GAME_EDITOR_NONE;
}

int game_batch_row(const GamePart *part, const GameBatchCfg *args)
{
    if (args->index >= part->owns->batches->count)
    {
        return 0;
    }
    const GameBatchRow *const row = &part->owns->batches->row[args->index];
    const int headed = row->kind == R2D_GAME_EDITOR_ROW_BATCH;
    R2dGameEditorRow *const out = args->row_out;
    *out = (R2dGameEditorRow){.key = headed ? command_line_message("r2d.batch")
                                            : part->owns->batches->runner->play.game.lights[row->light].name,
                              .kind = row->kind};
    out->length =
        headed ? game_batch_value(part->owns->batches->layers[row->batch], row->batch, out->value)
               : game_batch_lamp_value(&part->owns->batches->runner->play.game.lights[row->light], row, out->value);
    return 1;
}

int game_batch_pressed(const GamePart *part, const GameBatchCfg *args)
{
    const unsigned int before = part->owns->batches->selected;
    const int lamp = (args->index < part->owns->batches->count) &&
                     (part->owns->batches->row[args->index].kind != R2D_GAME_EDITOR_ROW_BATCH);
    part->owns->batches->selected = (lamp && (args->index != before)) ? args->index : R2D_GAME_EDITOR_NONE;
    return part->owns->batches->selected != before;
}

void game_batch_shown(const GamePart *part, const GameBatchCfg *args)
{
    R2dGameEditorShown *const shown = args->shown_out;
    shown->batching = part->owns->batches->open;
    shown->batch_row = part->owns->batches->selected;
    shown->batch_edges = 0u;
    shown->batch_tiles = (CompositorRect){0, 0, 0, 0};
    shown->batch_frame = (CompositorRect){0, 0, 0, 0};
    part->owns->batches->edges = 0u;
    part->owns->batches->lens = *args->lens;
    if (part->owns->batches->open == 0u)
    {
        return;
    }
    shown->rows = part->owns->batches->count;
    shown->editing = R2D_GAME_EDITOR_NONE;
    shown->field_length = 0u;
    shown->field_refusal = EMBED_NULL;
    CompositorReached reached;
    if ((part->owns->batches->selected != R2D_GAME_EDITOR_NONE) &&
        batch_lamp_reached(part, part->owns->batches->row[part->owns->batches->selected].batch,
                           part->owns->batches->row[part->owns->batches->selected].lamp, &reached))
    {
        shown->batch_tiles = reached.tiles;
        shown->batch_frame =
            game_batch_tiles_framed(&part->owns->batches->lens, part->owns->batches->runner->fit.drawn, &reached.tiles);
        shown->batch_edges = reached.edges;
        part->owns->batches->edges = reached.edges;
    }
}

static void body_kept(const GamePart *part, const GameBody *body)
{
    if (part->owns->bodies->count < GAME_BODY_MOST)
    {
        part->owns->bodies->body[part->owns->bodies->count] = *body;
        part->owns->bodies->count += 1u;
    }
}

static void body_ragdoll_kept(const GamePart *part, Reddo2dWorld *world, unsigned int row, embed_i32 share)
{
    const unsigned int at = world->ragdoll[row];
    if ((at == REDDO2D_NONE) || (world->ragdoll_live[at] == EMBED_NULL))
    {
        return;
    }
    embed_i32 spans[PHYSICS_POINTS * 4u];
    const int mirrored = (world->image_xscale[row] < 0) != (world->image_yscale[row] < 0);
    EMBED_CALL(physics_ragdoll.spanned, PhysicsCfg, .ragdoll = &world->ragdolls[at], .mirrored = mirrored,
               .spans_out = spans);
    GameBody bones[GAME_BODY_RAGDOLL_MOST];
    const unsigned int count = game_body_ragdoll(world, row, share, spans, bones);
    for (unsigned int bone = 0u; bone < count; bone += 1u)
    {
        body_kept(part, &bones[bone]);
    }
}

void game_body_cleared(const GamePart *part, const GameBodyCfg *args)
{
    (void)args;
    part->owns->bodies->count = 0u;
}

void game_body_read(const GamePart *part, const GameBodyCfg *args)
{
    Reddo2dWorld *const world = args->world;
    part->owns->bodies->count = 0u;
    const embed_i32 share = args->live ? args->share : REDDO2D_FIXED(1);
    if (!args->live)
    {
        EMBED_CALL(reddo2d_world.posed, Reddo2dWorldCfg, .world = world);
    }
    for (unsigned int row = 0u; row < world->count; row += 1u)
    {
        if (!REDDO2D_ACTIVE(world->flags[row]))
        {
            continue;
        }
        PhysicsBox box;
        EMBED_CALL(reddo2d_world.boxed, Reddo2dWorldCfg, .world_read = world, .row = row,
                   .x = game_body_between(world->xprevious[row], world->x[row], share),
                   .y = game_body_between(world->yprevious[row], world->y[row], share), .box_out = &box);
        if ((box.right > box.left) && (box.bottom > box.top))
        {
            body_kept(part, &(GameBody){box.left, box.top, box.right, box.bottom, R2D_GAME_EDITOR_BOX,
                                        world->placement[row]});
        }
        body_ragdoll_kept(part, world, row, share);
    }
}

int game_body_body(const GamePart *part, const GameBodyCfg *args)
{
    if (args->index >= part->owns->bodies->count)
    {
        return 0;
    }
    const GameBody *const body = &part->owns->bodies->body[args->index];
    *args->body_out = (R2dGameEditorBody){
        .x0 = game_lens_across(&args->lens, body->x0),
        .y0 = game_lens_down(&args->lens, body->y0),
        .x1 = game_lens_across(&args->lens, body->x1),
        .y1 = game_lens_down(&args->lens, body->y1),
        .kind = body->kind,
        .hidden = game_part_tree_unseen(part, &(R2dGameTreeCfg){.index = body->placement}) ? 1u : 0u};
    return 1;
}

void game_body_shown(const GamePart *part, const GameBodyCfg *args)
{
    args->shown_out->bodies = part->state->bodies->count;
}

void game_profile_turned(const GamePart *part, const GameProfileCfg *args)
{
    part->owns->profiler->open = (part->owns->profiler->open == 0u) ? 1u : 0u;
    game_profile_cleared(part, args);
}

int game_profile_open(const GamePart *part, const GameProfileCfg *args)
{
    (void)args;
    return part->state->profiler->open != 0u;
}

void game_profile_cleared(const GamePart *part, const GameProfileCfg *args)
{
    (void)args;
    part->owns->profiler->next = 0u;
    part->owns->profiler->count = 0u;
    part->owns->profiler->selected = R2D_GAME_EDITOR_NONE;
}

void game_profile_begun(const GamePart *part, const GameProfileCfg *args)
{
    if ((part->owns->profiler->open != 0u) || (part->owns->profiler->counting != 0u))
    {
        part->owns->profiler->filled = (Reddo2dProfile){.ns = {0ULL}, .count = {0u}};
        args->runner->profile = &part->owns->profiler->filled;
    }
}

void game_profile_counting(const GamePart *part, const GameProfileCfg *args)
{
    part->owns->profiler->counting = args->on ? 1u : 0u;
}

void game_profile_kept(const GamePart *part, const GameProfileCfg *args)
{
    if (args->runner->profile == EMBED_NULL)
    {
        return;
    }
    args->runner->profile = EMBED_NULL;
    part->owns->profiler->frame[part->owns->profiler->next] = part->owns->profiler->filled;
    part->owns->profiler->next = (part->owns->profiler->next + 1u) % R2D_GAME_EDITOR_SAMPLES;
    part->owns->profiler->count += (part->owns->profiler->count < R2D_GAME_EDITOR_SAMPLES) ? 1u : 0u;
}

GameProfileRing game_profile_ring(const GamePart *part)
{
    return (GameProfileRing){.frame = part->state->profiler->frame,
                             .next = part->state->profiler->next,
                             .count = part->state->profiler->count};
}

unsigned int game_profile_charted(const GamePart *part)
{
    return (part->state->profiler->selected != R2D_GAME_EDITOR_NONE) ? part->state->profiler->selected
                                                                     : REDDO2D_PROFILE_FRAME;
}

int game_profile_row(const GamePart *part, const GameProfileCfg *args)
{
    if (args->index >= GAME_PROFILE_ROWS)
    {
        return 0;
    }
    const GameProfileRing ring = game_profile_ring(part);
    char last[GAME_PROFILE_NUMBER_BYTES];
    char most[GAME_PROFILE_NUMBER_BYTES];
    game_profile_number(args->index,
                        (ring.count != 0u) ? game_profile_value(&ring, args->index, ring.count - 1u) : 0ULL, last);
    game_profile_number(args->index, game_profile_most(&ring, args->index), most);
    R2dGameEditorRow *const out = args->row_out;
    *out = (R2dGameEditorRow){.key = command_line_message(s_profile_names[args->index]),
                              .kind = R2D_GAME_EDITOR_ROW_PROFILE};
    VerbaLinea line = mmgr_line_over(out->value, R2D_GAME_EDITOR_VALUE_BYTES);
    command_line_message_put(
        &(MessageCfg){.id = (args->index < REDDO2D_PROFILE_TIMES) ? "r2d.profile-time" : "r2d.profile-count",
                      .out = &line,
                      .names = (const char *const[]){"last", "most"},
                      .values = (const char *const[]){last, most},
                      .count = 2u});
    // a value is shorter than R2D_GAME_EDITOR_VALUE_BYTES, which an unsigned int holds
    out->length = (unsigned int)mmgr_line_finish(&line);
    return 1;
}

int game_profile_pressed(const GamePart *part, const GameProfileCfg *args)
{
    const unsigned int before = part->owns->profiler->selected;
    const int other = (args->index < GAME_PROFILE_ROWS) && (args->index != before);
    part->owns->profiler->selected = other ? args->index : R2D_GAME_EDITOR_NONE;
    return part->owns->profiler->selected != before;
}

void game_profile_shown(const GamePart *part, const GameProfileCfg *args)
{
    R2dGameEditorShown *const shown = args->shown_out;
    shown->profiling = part->state->profiler->open;
    shown->profile_row = part->state->profiler->selected;
    shown->samples = part->state->profiler->count;
    const GameProfileRing ring = game_profile_ring(part);
    shown->sample_most = game_profile_most(&ring, game_profile_charted(part));
    if (part->state->profiler->open == 0u)
    {
        return;
    }
    shown->rows = GAME_PROFILE_ROWS;
    shown->editing = R2D_GAME_EDITOR_NONE;
    shown->field_length = 0u;
    shown->field_refusal = EMBED_NULL;
}

void game_shape_cleared(const GamePart *part, const GameShapeCfg *args)
{
    (void)args;
    (*part->owns->shape) = (GameShape){.selected = R2D_GAME_EDITOR_NONE};
}

void game_shape_released(const GamePart *part, const GameShapeCfg *args)
{
    (void)args;
    part->owns->shape->held = 0u;
    part->owns->shape->written = 0u;
}

// The shapes of the selection into `shapes`. The answer is the count of their points, 0 where the selection has none
static unsigned int shapes_of(const GamePart *part, const GameShapeCfg *args, GameShapes *shapes);
// the selected point of the shapes of the selection into `point`. 1, or 0 where the selection has no selected point
static int shape_selected(const GamePart *part, const GameShapeCfg *args, GameShapes *shapes, GameShapePoint *point);

static unsigned int shapes_of(const GamePart *part, const GameShapeCfg *args, GameShapes *shapes)
{
    *shapes = (GameShapes){.way = {{1.0, 0.0, 0.0, 1.0}}};
    const Reddo2dGame *const game = args->game;
    if ((game == EMBED_NULL) || (args->selected >= game->count.placements))
    {
        return 0u;
    }
    // an instance that is not active draws no light and casts no shadow, and thus it shows no shape
    Reddo2dTransform frame = {0};
    const GameNestedCfg nested = {.index = args->selected, .frame_out = &frame};
    if (!game_part_nested_frame(part, &nested) || !game_part_nested_active(part, &nested))
    {
        return 0u;
    }
    return game_shapes_of(game, args->selected, &frame, shapes);
}

static int shape_selected(const GamePart *part, const GameShapeCfg *args, GameShapes *shapes, GameShapePoint *point)
{
    return (part->state->shape->selected != R2D_GAME_EDITOR_NONE) && (shapes_of(part, args, shapes) != 0u) &&
           game_shape_point_at(args->game, shapes, part->state->shape->selected, point);
}

void game_shape_read(const GamePart *part, const GameShapeCfg *args)
{
    GameShapes shapes;
    if ((part->state->shape->selected != R2D_GAME_EDITOR_NONE) &&
        (part->state->shape->selected >= shapes_of(part, args, &shapes)))
    {
        game_shape_cleared(part, args);
    }
}

int game_shape_point(const GamePart *part, const GameShapeCfg *args)
{
    GameShapes shapes;
    return (shapes_of(part, args, &shapes) != 0u) && game_shape_framed(args, &shapes, args->index, args->point_out);
}

int game_shape_near(const GamePart *part, const GameShapeCfg *args)
{
    GameShapes shapes;
    const unsigned int count = shapes_of(part, args, &shapes);
    return game_shape_nearest(args, &shapes, count) != R2D_GAME_EDITOR_NONE;
}

int game_shape_pressed(const GamePart *part, const GameShapeCfg *args)
{
    GameShapes shapes;
    const unsigned int count = shapes_of(part, args, &shapes);
    const unsigned int nearest = game_shape_nearest(args, &shapes, count);
    GameShapePoint point;
    if ((nearest != R2D_GAME_EDITOR_NONE) && game_shape_point_at(args->game, &shapes, nearest, &point))
    {
        (*part->owns->shape) = (GameShape){nearest, 1u, 0u, args->x, args->y, point.own_x, point.own_y};
        return 1;
    }
    game_shape_cleared(part, args);
    const unsigned int edge = game_shape_edge(args, &shapes, count);
    if (edge == R2D_GAME_EDITOR_NONE)
    {
        return 0;
    }
    part->owns->shape->selected = game_shape_point_added(args, &shapes, edge) ? (edge + 1u) : R2D_GAME_EDITOR_NONE;
    return 1;
}

int game_shape_moved(const GamePart *part, const GameShapeCfg *args)
{
    GameShapes shapes;
    GameShapePoint point;
    if ((part->owns->shape->held == 0u) || !shape_selected(part, args, &shapes, &point))
    {
        return 0;
    }
    // the way of the pointer goes back through the scale and the turn of the instance
    int back[2];
    game_place_back(&(GamePlaceCfg){.place = &shapes.way,
                                    .x = args->x - part->owns->shape->pressed_x,
                                    .y = args->y - part->owns->shape->pressed_y,
                                    .pixels_out = back});
    GameShapeCfg placed = *args;
    placed.at = point.at;
    placed.line = point.line;
    placed.place_x = (long long)part->owns->shape->start_x >> REDDO2D_FIXED_SHIFT;
    placed.place_y = (long long)part->owns->shape->start_y >> REDDO2D_FIXED_SHIFT;
    placed.x = back[0];
    placed.y = back[1];
    placed.drag = (part->owns->shape->written != 0u) ? R2D_TEXT_JOINED : R2D_TEXT_BEGUN;
    const int taken = game_shape_placed(&placed);
    part->owns->shape->written = (taken || (part->owns->shape->written != 0u)) ? 1u : 0u;
    return taken;
}

int game_shape_keyed(const GamePart *part, const GameShapeCfg *args)
{
    const int cut = (args->name != EMBED_NULL) &&
                    EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = args->name, .other = "Delete", .cap = 16u);
    if (!cut || (part->state->shape->selected == R2D_GAME_EDITOR_NONE))
    {
        return R2D_GAME_EDITOR_PASSED;
    }
    GameShapes shapes;
    GameShapePoint point;
    if (!shape_selected(part, args, &shapes, &point) || (point.mesh != 0u) || (point.count <= 3u))
    {
        return R2D_GAME_EDITOR_TAKEN;
    }
    GameShapeCfg taken_out = *args;
    taken_out.at = point.at;
    taken_out.line = point.line;
    const int taken = game_shape_cut(&taken_out);
    game_shape_cleared(part, args);
    return taken ? R2D_GAME_EDITOR_WRITTEN : R2D_GAME_EDITOR_TAKEN;
}

int game_shape_line(const GamePart *part, const GameShapeCfg *args)
{
    GameShapes shapes;
    GameShapePoint point;
    if (!shape_selected(part, args, &shapes, &point))
    {
        return 0;
    }
    *args->at_out = point.at;
    *args->line_out = point.line;
    return 1;
}

void game_shape_shown(const GamePart *part, const GameShapeCfg *args)
{
    GameShapes shapes;
    args->shown_out->points = shapes_of(part, args, &shapes);
    args->shown_out->point = part->state->shape->selected;
}
