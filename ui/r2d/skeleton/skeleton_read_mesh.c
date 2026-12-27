// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// skeleton_read_mesh.c: what the vertices, the meshes and their weights show
#include "skeleton_read.h"

int skeleton_read_new_offered(const SkeletonReadCfg *args)
{
    const SkeletonEditor *const editor = args->state->editor;
    const int bone = (args->state->picked->link_kind == REDDO2D_TREE_BONE) && !args->state->picked->skin_adding &&
                     skeleton_read_link_held(args);
    return (editor->mode == R2D_SKELETON_EDITOR_SETUP) && ((args->state->picked->slot_picked != REDDO2D_NONE) || bone);
}

unsigned int skeleton_read_mesh_offered(const SkeletonReadCfg *args)
{
    const SkeletonEditor *const editor = args->state->editor;
    const int held = (editor->mode == R2D_SKELETON_EDITOR_SETUP) && skeleton_read_attachment_held(args);
    return held ? args->state->tree->tree[args->state->picked->attachment_row].mesh : R2D_SKELETON_MESH_NONE;
}

void skeleton_read_mesh_image_read(const SkeletonReadCfg *args)
{
    Reddo2dBakeImage image = {.width = 0u, .height = 0u};
    const int found = EMBED_CALL(r2d_sheets.image, CliServersSheetsCfg, .path = args->state->editor->path,
                                 .name = args->attachment->path, .image_out = &image);
    // The side of an image is under 2 to the 24, and a float holds it whole. The attachment can give its size,
    // and the change refuses one with no size
    args->size_out[0] = found ? (float)image.width : 0.0f;
    args->size_out[1] = found ? (float)image.height : 0.0f;
}

int skeleton_read_mesh_several(const SkeletonReadCfg *args)
{
    const R2dSkeletonBitsCfg slots = {.bits_read = args->state->picks->slot_picks, .words = R2D_SKELETON_SLOT_WORDS};
    return (skeleton_read_mesh_offered(args) != R2D_SKELETON_MESH_NONE) && skeleton_read_picks_held(args) &&
           r2d_skeleton_bits.any(&slots) && !r2d_skeleton_bits.single(&slots);
}

int skeleton_read_mesh_tracing(const SkeletonReadCfg *args)
{
    return (skeleton_read_mesh_offered(args) == R2D_SKELETON_MESH_ON) && skeleton_read_mesh_several(args) &&
           (skeleton_read_mesh_editing(args) == 0u);
}

unsigned int skeleton_read_mesh_editing(const SkeletonReadCfg *args)
{
    return (args->state->mesh_edit->on && (skeleton_read_mesh_offered(args) == R2D_SKELETON_MESH_ON)) ? 1u : 0u;
}

int skeleton_read_mesh_flat(const SkeletonReadCfg *args)
{
    return ((args->state->mesh_edit->options & R2D_SKELETON_MESH_DEFORMED) == 0u) || args->state->mesh_edit->drawing;
}

int skeleton_read_mesh_viewed(const SkeletonReadCfg *args)
{
    const unsigned int options = R2D_SKELETON_MESH_DIM | R2D_SKELETON_MESH_ISOLATE;
    return (skeleton_read_mesh_editing(args) != 0u) &&
           (skeleton_read_mesh_flat(args) || ((args->state->mesh_edit->options & options) != 0u));
}

void skeleton_read_mesh_placed(const SkeletonReadCfg *args)
{
    EMBED_CALL(reddo2d_mesh_place.cornered, Reddo2dMeshPlaceCfg, .mesh_read = &args->state->mesh_edit->corners,
               .x = args->image[0], .y = args->image[1], .place_out = args->place_out);
}

float skeleton_read_mesh_image_at(const SkeletonReadCfg *args)
{
    return EMBED_CALL(reddo2d_mesh_place.imaged, Reddo2dMeshPlaceCfg,
                      .mesh_read = skeleton_read_mesh_flat(args) ? &args->state->mesh_edit->corners : args->mesh,
                      .x = args->x, .y = args->y, .place_out = args->image_out);
}

unsigned int skeleton_read_mesh_text_taken(const SkeletonReadCfg *args)
{
    const unsigned int at =
        EMBED_CALL(reddo2d_skeleton_line.found, Reddo2dSkeletonLineCfg, .skeleton_read = args->skeleton,
                   .kind = REDDO2D_LINE_ATTACHMENT, .line = args->line);
    if (at == REDDO2D_NONE)
    {
        return REDDO2D_NONE;
    }
    float size[2];
    skeleton_read_mesh_image_read(
        &(SkeletonReadCfg){.state = args->state, .attachment = &args->skeleton->attachments[at], .size_out = size});
    return EMBED_CALL(reddo2d_edit_mesh.taken, Reddo2dEditCfg, .pose_read = args->pose, .attachment = at,
                      .image_width = size[0], .image_height = size[1], .mesh_out = args->mesh_out)
               ? at
               : REDDO2D_NONE;
}

void skeleton_read_mesh_posed(const SkeletonReadCfg *args)
{
    if (!skeleton_read_mesh_viewed(args))
    {
        return;
    }
    const unsigned int slot = args->state->mesh_edit->mesh.set.slot;
    const unsigned int options = args->state->mesh_edit->options;
    for (unsigned int at = 0u; at < args->skeleton->count.slots; at += 1u)
    {
        const int hides = (at != slot) && ((options & R2D_SKELETON_MESH_ISOLATE) != 0u);
        args->pose_out->slots[at].attachment = hides ? REDDO2D_NONE : args->pose_out->slots[at].attachment;
    }
    // the edit mode shows its mesh also where the `slot` shows another attachment
    args->pose_out->slots[slot].attachment = args->state->mesh_edit->mesh.set.attachment;
    args->pose_out->slots[slot].color[3] *= ((options & R2D_SKELETON_MESH_DIM) != 0u) ? MESH_DIM : 1.0f;
}

int skeleton_read_mesh_shaped(const SkeletonReadCfg *args)
{
    return (args->state->shape->shape != 0u) && (args->state->shape->shape_type == REDDO2D_ATTACHMENT_MESH);
}

int skeleton_read_mesh_picked(const SkeletonReadCfg *args)
{
    return ((args->state->mesh_edit->picks[args->vertex / 64u] >> (args->vertex % 64u)) & 1ULL) != 0ULL;
}

int skeleton_read_mesh_held(const SkeletonReadCfg *args)
{
    return args->state->mesh_edit->drag != SKELETON_MESH_DRAG_NONE;
}

int skeleton_read_origin_kept(const SkeletonReadCfg *args)
{
    return args->state->origin->moved && (args->state->origin->shape == args->state->shape->shape) &&
           (EMBED_CALL(memor.cmp, MemoriaCfg, .src = args->state->origin->picks,
                       .other = args->state->shape->vertex_picks,
                       .bytes = EMBED_SIZEOF(args->state->origin->picks)) == 0);
}

const float *skeleton_read_origin_vertices(const SkeletonReadCfg *args)
{
    const float *places = EMBED_NULL;
    for (unsigned int at = 0u; at < args->state->viewport->outline_count; at += 1u)
    {
        const Reddo2dBakeOutline *const outline = &args->state->viewport->outlines[at];
        if ((args->state->shape->shape == (outline->slot + 1u)) && (outline->attachment != REDDO2D_NONE))
        {
            places = &args->state->viewport->outline_places[2u * outline->first];
            *args->count_out = (outline->count < REDDO2D_EDIT_VERTICES) ? outline->count : REDDO2D_EDIT_VERTICES;
        }
    }
    return places;
}

const float *skeleton_read_origin_given(const SkeletonReadCfg *args)
{
    return skeleton_read_origin_kept(args) ? args->state->origin->place : EMBED_NULL;
}

int skeleton_read_origin_circled(const SkeletonReadCfg *args)
{
    return args->state->origin->held || args->state->origin->pointed;
}

float skeleton_read_soft_radius(const SkeletonReadCfg *args)
{
    const R2dSheetHead *const head = &args->state->editor->head;
    // the sides of a skeleton are a few thousand units, far inside a float
    const float side = (float)((head->width > head->height) ? head->width : head->height);
    return arith_max_f32(SOFT_SIZE_LEAST, args->share * side * 0.5f);
}

float skeleton_read_soft_share(const SkeletonReadCfg *args)
{
    const R2dSheetHead *const head = &args->state->editor->head;
    // the sides of a skeleton are a few thousand units, far inside a float
    const float side = (float)((head->width > head->height) ? head->width : head->height);
    return (side > 0.0f) ? arith_clamp_f32((2.0f * args->radius) / side, 0.0f, 1.0f) : 0.0f;
}

Reddo2dEditSoft skeleton_read_soft(const SkeletonReadCfg *args)
{
    const int on = ((args->state->soft->checks >> R2D_SKELETON_SOFT_ON) & 1u) != 0u;
    const int hulls = ((args->state->soft->checks >> R2D_SKELETON_SOFT_HULL) & 1u) != 0u;
    unsigned int shown = REDDO2D_NONE;
    for (unsigned int at = 0u; at < args->state->viewport->outline_count; at += 1u)
    {
        shown = (args->state->viewport->outlines[at].slot == args->slot)
                    ? args->state->viewport->outlines[at].attachment
                    : shown;
    }
    unsigned int hull = 0u;
    for (unsigned int at = 0u; !hulls && (shown != REDDO2D_NONE) && (at < args->state->wires->count); at += 1u)
    {
        hull = (args->state->wires->wires[at].attachment == shown) ? args->state->wires->wires[at].hull : hull;
    }
    return (Reddo2dEditSoft){
        .size = on ? skeleton_read_soft_radius(&(SkeletonReadCfg){
                         .state = args->state, .share = args->state->soft->sliders[R2D_SKELETON_SOFT_SIZE]})
                   : 0.0f,
        .feather = args->state->soft->sliders[R2D_SKELETON_SOFT_FEATHER],
        .hull = hull,
        .out = args->state->soft->out};
}

unsigned int skeleton_read_origin_vertex(const SkeletonReadCfg *args)
{
    unsigned int count = 0u;
    const float *const places =
        skeleton_read_origin_vertices(&(SkeletonReadCfg){.state = args->state, .count_out = &count});
    const unsigned int found = EMBED_CALL(reddo2d_mesh_place.nearest, Reddo2dMeshPlaceCfg, .places_read = places,
                                          .count = count, .x = args->x, .y = args->y, .grip = args->grip);
    if (found != REDDO2D_NONE)
    {
        args->place_out[0] = places[2u * found];
        args->place_out[1] = places[(2u * found) + 1u];
    }
    return found;
}

int skeleton_read_origin_held(const SkeletonReadCfg *args)
{
    return args->state->origin->held;
}

unsigned int skeleton_read_new_least(const SkeletonReadCfg *args)
{
    return (args->state->new->made.type == REDDO2D_ATTACHMENT_PATH) ? 6u : 3u;
}

int skeleton_read_paths_new_held(const SkeletonReadCfg *args)
{
    return args->state->new->held && args->state->new->pulling;
}

int skeleton_read_position_poses(const SkeletonReadCfg *args)
{
    return (skeleton_read_part(args) != 0u) || (args->state->play->at >= args->state->play->span.frames);
}

int skeleton_read_position_held(const SkeletonReadCfg *args)
{
    return args->state->position->held != 0u;
}

int skeleton_read_vertices_typed(const SkeletonReadCfg *args)
{
    return (args->type == REDDO2D_ATTACHMENT_PATH) || (args->type == REDDO2D_ATTACHMENT_BOUNDINGBOX) ||
           (args->type == REDDO2D_ATTACHMENT_CLIPPING) || (args->type == REDDO2D_ATTACHMENT_MESH) ||
           (args->type == REDDO2D_ATTACHMENT_LINKEDMESH) || (args->type == REDDO2D_ATTACHMENT_REGION);
}

unsigned int skeleton_read_vertices_shown(const SkeletonReadCfg *args)
{
    const unsigned int slot = args->state->shape->shape - 1u;
    return ((args->state->shape->shape != 0u) && (slot < args->skeleton->count.slots))
               ? args->pose->slots[slot].attachment
               : REDDO2D_NONE;
}

int skeleton_read_vertices_held(const SkeletonReadCfg *args)
{
    return args->state->vertex_drag->held;
}

const float *skeleton_read_vertices_shares(const SkeletonReadCfg *args)
{
    return args->state->vertex_drag->drag.share;
}

// 1 where the REDDO2D_EDIT_VERTEX_WORDS words at `picks` have a bit
static int vertices_held(const unsigned long long *picks)
{
    unsigned long long picked = 0ULL;
    for (unsigned int word = 0u; word < REDDO2D_EDIT_VERTEX_WORDS; word += 1u)
    {
        picked |= picks[word];
    }
    return picked != 0ULL;
}

const unsigned long long *skeleton_read_weights_other_vertices(const SkeletonReadCfg *args)
{
    const SkeletonWeightsOthers *const others = args->state->weights_others;
    const unsigned long long *found = EMBED_NULL;
    for (unsigned int at = 0u; at < others->vertex_count; at += 1u)
    {
        found = (others->vertex_slot[at] == others->slot[args->other]) ? others->vertex_picks[at] : found;
    }
    return ((found != EMBED_NULL) && skeleton_read_weighing(args) && vertices_held(found)) ? found : EMBED_NULL;
}

int skeleton_read_weights_vertexed(const SkeletonReadCfg *args)
{
    int picked = vertices_held(args->state->shape->vertex_picks);
    for (unsigned int other = 0u; !picked && (other < args->state->weights_others->count); other += 1u)
    {
        picked = skeleton_read_weights_other_vertices(&(SkeletonReadCfg){.state = args->state, .other = other}) !=
                 EMBED_NULL;
    }
    return picked;
}

int skeleton_read_weights_waits(const SkeletonReadCfg *args)
{
    const unsigned long long *const own = (args->other == REDDO2D_NONE) ? skeleton_read_weights_vertices(args)
                                                                        : skeleton_read_weights_other_vertices(args);
    return (own == EMBED_NULL) && skeleton_read_weights_vertexed(args);
}

const unsigned long long *skeleton_read_weights_vertices(const SkeletonReadCfg *args)
{
    const unsigned long long *const picks = args->state->shape->vertex_picks;
    return vertices_held(picks) ? picks : EMBED_NULL;
}

unsigned long long skeleton_read_weights_other_picks(const SkeletonReadCfg *args)
{
    return EMBED_CALL(reddo2d_weights_tool.placed, Reddo2dWeightsToolCfg, .bone_picks = args->state->weights->picks,
                      .places_read = args->state->weights_others->place[args->other],
                      .count = args->state->weights_others->cell[args->other].bones);
}

void skeleton_read_weights_slots_read(const SkeletonReadCfg *args)
{
    const int held = skeleton_read_picks_held(args);
    for (unsigned int word = 0u; word < R2D_SKELETON_SLOT_WORDS; word += 1u)
    {
        args->slots[word] = held ? args->state->picks->slot_picks[word] : 0ULL;
    }
}

int skeleton_read_weighing(const SkeletonReadCfg *args)
{
    return (args->state->tools->tool == R2D_SKELETON_TOOL_WEIGHTS) && args->state->weights->ready &&
           (args->state->shape->shape != 0u) && (skeleton_read_mesh_editing(args) == 0u);
}

float skeleton_read_weights_radius(const SkeletonReadCfg *args)
{
    return skeleton_read_soft_radius(
        &(SkeletonReadCfg){.state = args->state, .share = args->state->weights->sliders[R2D_SKELETON_WEIGHTS_SIZE]});
}

int skeleton_read_weights_stroking(const SkeletonReadCfg *args)
{
    return (args->state->weights_tool->stroke == WEIGHTS_STROKE_MOVED) || (args->state->weights->slider != 0u);
}

void skeleton_read_weights_places_put(const SkeletonReadCfg *args)
{
    for (unsigned int at = 0u; at < args->state->viewport->outline_count; at += 1u)
    {
        const Reddo2dBakeOutline *const outline = &args->state->viewport->outlines[at];
        const int own = (outline->attachment != REDDO2D_NONE) && (outline->slot == args->slot) &&
                        (outline->count == args->table->vertices);
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = args->table->world,
                   .src = &args->state->viewport->outline_places[own ? (2u * outline->first) : 0u],
                   .bytes = own ? (2u * (embed_word)outline->count * EMBED_SIZEOF(float)) : 0u);
    }
}

unsigned int skeleton_read_weights_brush(const SkeletonReadCfg *args)
{
    const unsigned int own = args->state->weights_tool->brush;
    const unsigned int turned =
        (own == R2D_SKELETON_WEIGHTS_ADD) ? R2D_SKELETON_WEIGHTS_TAKE : R2D_SKELETON_WEIGHTS_ADD;
    const int turns = args->flips && ((own == R2D_SKELETON_WEIGHTS_ADD) || (own == R2D_SKELETON_WEIGHTS_TAKE));
    return turns ? turned : own;
}

int skeleton_read_weights_counts(const SkeletonReadCfg *args)
{
    return (args->at == 0u) || (args->at == R2D_SKELETON_WEIGHTS_LIMIT);
}

unsigned int skeleton_read_weights_listed(const SkeletonReadCfg *args)
{
    unsigned int count = 0u;
    for (unsigned int bone = 0u; bone < args->state->weights_table->bones; bone += 1u)
    {
        // a bit is 1 or 0
        count += (unsigned int)((args->state->weights_others->common >> bone) & 1ULL);
    }
    return count;
}

const unsigned long long *skeleton_read_weights_bound(const SkeletonReadCfg *args)
{
    return (args->state->weights->mode == R2D_SKELETON_WEIGHTS_BONES) ? args->state->weights->bound : EMBED_NULL;
}
