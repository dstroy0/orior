// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// edit_weights.c: the table of the weights of an attachment, and the tools of the Weights view of Spine that change it.
//
// Each tool asks for new weights of some bones on a vertex. The locked bones keep theirs. The bones that the tool names
// take what it asks, up to the room that the locked bones leave. The other bones share the rest as they shared it
// before. Where no other bone has a weight, the named bones fill the room.
//
// A vertex keeps its place on the axes of each bone through each tool. Thus a change of the weights moves the vertex
// where the bones moved after the bind, as in Spine. Update takes the places again from the pose, and no vertex then
// moves.
//
// The text keeps no place for a weight of 0. The matrix of each bone at the bind gives that place back. The vertex goes
// from its bones into the world at the bind, and from there onto the bone
#include "edit_weights_internal.h"

#include "memoria_operor/memoria_operor.h"

// a weight that counts as none, far below the last place that the text keeps
#define WEIGHTS_NONE 0.000001f

unsigned long long edit_weights_all(const Reddo2dEditWeights *weights)
{
    return (weights->bones == 0u) ? 0ULL : (~0ULL >> (REDDO2D_BOUND_BONES - weights->bones));
}

int edit_weights_vertex_picked(const Reddo2dWeightsCfg *args, unsigned int vertex)
{
    const unsigned long long *const picks = args->vertex_picks;
    unsigned long long any = 0ULL;
    for (unsigned int word = 0u; (picks != EMBED_NULL) && (word < REDDO2D_EDIT_VERTEX_WORDS); word += 1u)
    {
        any |= picks[word];
    }
    return (any == 0ULL) || (((picks[vertex / 64u] >> (vertex % 64u)) & 1ULL) != 0ULL);
}

// the part of a change that the vertex `vertex` takes: 1 for a picked vertex, else its share of the soft selection
static float weights_vertex_share(const Reddo2dWeightsCfg *args, unsigned int vertex)
{
    const float soft = (args->shares_read != EMBED_NULL) ? args->shares_read[vertex] : 0.0f;
    return edit_weights_vertex_picked(args, vertex) ? 1.0f : soft;
}

// 1 where the bit of the bone `bone` of the list is in `bits`
static int weights_has(unsigned long long bits, unsigned int bone)
{
    return ((bits >> bone) & 1ULL) != 0ULL;
}

// the sum of the weights of the vertex `row` on the bones of `bits`
static float weights_sum(const Reddo2dEditWeights *weights, const float *row, unsigned long long bits)
{
    float sum = 0.0f;
    for (unsigned int bone = 0u; bone < weights->bones; bone += 1u)
    {
        sum += weights_has(bits, bone) ? row[bone] : 0.0f;
    }
    return sum;
}

// the weights of the vertex `row` on the bones of `bits` times `factor`
static void weights_scaled(const Reddo2dEditWeights *weights, float *row, unsigned long long bits, float factor)
{
    for (unsigned int bone = 0u; bone < weights->bones; bone += 1u)
    {
        row[bone] *= weights_has(bits, bone) ? factor : 1.0f;
    }
}

float edit_weights_bone_far(const float *place, float length)
{
    const float along = arith_clamp_f32(place[0], 0.0f, length);
    return ((place[0] - along) * (place[0] - along)) + (place[1] * place[1]);
}

void edit_weights_filled(Reddo2dEditWeights *weights, const Reddo2dPose *pose, unsigned int vertex)
{
    float *const row = weights->weight[vertex];
    const unsigned long long open = edit_weights_all(weights) & ~weights->locked;
    const float held = weights_sum(weights, row, weights->locked);
    const float room = arith_max_f32(1.0f - held, 0.0f);
    const float sum = weights_sum(weights, row, open);
    if (sum > WEIGHTS_NONE)
    {
        weights_scaled(weights, row, open, room / sum);
        return;
    }
    if (open == 0ULL)
    {
        weights_scaled(weights, row, weights->locked, (held > WEIGHTS_NONE) ? (1.0f / held) : 1.0f);
        return;
    }
    // no open bone has a weight, and the nearest of them takes the room
    unsigned int nearest = 0u;
    float least = -1.0f;
    for (unsigned int bone = 0u; bone < weights->bones; bone += 1u)
    {
        // Prune can come with no pose, and each bone is then its origin alone
        const float length = (pose != EMBED_NULL) ? pose->bones[weights->bone[bone]].local.length : 0.0f;
        const float far = edit_weights_bone_far(weights->place[vertex][bone], length);
        const int near = weights_has(open, bone) && ((least < 0.0f) || (far < least));
        nearest = near ? bone : nearest;
        least = near ? far : least;
    }
    row[nearest] = room;
}

// The weights `wanted` for the bones of `picks` on the vertex `vertex`. The rule of the head of this file gives the
// weights of the other bones
static void weights_asked(Reddo2dEditWeights *weights, unsigned int vertex, unsigned long long picks,
                          const float *wanted)
{
    float *const row = weights->weight[vertex];
    const unsigned long long open = edit_weights_all(weights) & ~weights->locked;
    const unsigned long long named = picks & open;
    const unsigned long long others = open & ~named;
    const float room = arith_max_f32(1.0f - weights_sum(weights, row, weights->locked), 0.0f);
    const float shared = weights_sum(weights, row, others);
    float asked[REDDO2D_BOUND_BONES];
    float sum = 0.0f;
    for (unsigned int bone = 0u; bone < weights->bones; bone += 1u)
    {
        asked[bone] = weights_has(named, bone) ? arith_clamp_f32(wanted[bone], 0.0f, 1.0f) : 0.0f;
        sum += asked[bone];
    }
    const int alone = shared <= WEIGHTS_NONE;
    if ((named == 0ULL) || (alone && (sum <= WEIGHTS_NONE)))
    {
        return;
    }
    const float factor = (alone || (sum > room)) ? (room / sum) : 1.0f;
    const float rest = arith_max_f32(room - (sum * factor), 0.0f);
    for (unsigned int bone = 0u; bone < weights->bones; bone += 1u)
    {
        row[bone] = weights_has(named, bone) ? (asked[bone] * factor) : row[bone];
    }
    if (!alone)
    {
        weights_scaled(weights, row, others, rest / shared);
    }
}

// the place of the world place `world` on the axes of the bone `bone`, into `place`
static void weights_placed(const Reddo2dPoseBone *bone, const float *world, float *place)
{
    const double way[2] = {(double)world[0] - (double)bone->world_x, (double)world[1] - (double)bone->world_y};
    edit_mesh_turned_back(bone, way, place);
}

// 1 where the matrix of `bone` has an inverse
static int weights_turns(const Reddo2dPoseBone *bone)
{
    const double scale = ((double)bone->a * (double)bone->d) - ((double)bone->b * (double)bone->c);
    return (scale > EDIT_MESH_SMALL) || (scale < -EDIT_MESH_SMALL);
}

// The matrix of the bone `bone` in `pose` into the six numbers at `bind`. The place is in the skeleton, and thus the
// place of the pose is not in it
static void weights_bind_put(const Reddo2dPose *pose, unsigned int bone, float *bind)
{
    const Reddo2dPoseBone *const own = &pose->bones[bone];
    const float matrix[REDDO2D_BIND_NUMBERS] = {
        own->a, own->b, own->c, own->d, own->world_x - pose->x, own->world_y - pose->y};
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = bind, .src = matrix, .bytes = EMBED_SIZEOF(matrix));
}

// The place in the list of the bone `bone` of the skeleton. A bone that is not there goes at the end, with the matrix
// of its pose. The answer is REDDO2D_NONE where the list is full
static unsigned int weights_bone_put(const Reddo2dWeightsCfg *args, unsigned int bone)
{
    Reddo2dEditWeights *const weights = args->weights;
    unsigned int at = 0u;
    while ((at < weights->bones) && (weights->bone[at] != bone))
    {
        at += 1u;
    }
    if (at < weights->bones)
    {
        return at;
    }
    if (at == REDDO2D_BOUND_BONES)
    {
        return REDDO2D_NONE;
    }
    weights->bone[at] = bone;
    weights->bones += 1u;
    weights_bind_put(args->pose_read, bone, weights->bind[at]);
    return at;
}

// The vertex `vertex` with its places on the bones of `given`, put on each other bone of the list with a weight of 0
static void weights_rest_placed(Reddo2dEditWeights *weights, unsigned int vertex, unsigned long long given)
{
    double world[2] = {0.0, 0.0};
    for (unsigned int bone = 0u; bone < weights->bones; bone += 1u)
    {
        const float *const bind = weights->bind[bone];
        const double share = weights_has(given, bone) ? (double)weights->weight[vertex][bone] : 0.0;
        const double x = weights_has(given, bone) ? (double)weights->place[vertex][bone][0] : 0.0;
        const double y = weights_has(given, bone) ? (double)weights->place[vertex][bone][1] : 0.0;
        world[0] += (((double)bind[0] * x) + ((double)bind[1] * y) + (double)bind[4]) * share;
        world[1] += (((double)bind[2] * x) + ((double)bind[3] * y) + (double)bind[5]) * share;
    }
    // the places of a skeleton are far inside the range of a float
    const float place[2] = {(float)world[0], (float)world[1]};
    for (unsigned int bone = 0u; bone < weights->bones; bone += 1u)
    {
        const float *const bind = weights->bind[bone];
        const Reddo2dPoseBone matrix = {
            .a = bind[0], .b = bind[1], .c = bind[2], .d = bind[3], .world_x = bind[4], .world_y = bind[5]};
        if (!weights_has(given, bone))
        {
            weights->weight[vertex][bone] = 0.0f;
            weights_placed(&matrix, place, weights->place[vertex][bone]);
        }
    }
}

int reddo2d_weights_taken(const Reddo2dWeightsCfg *args)
{
    const Reddo2dEditVertices *const set = args->vertices_read;
    Reddo2dEditWeights *const weights = args->weights;
    weights->bones = (set->weighted != 0u) ? set->binds : 0u;
    weights->locked = 0ULL;
    weights->vertices = set->vertices;
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = weights->bone, .src = set->bind_bone,
               .bytes = weights->bones * EMBED_SIZEOF(unsigned int));
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = weights->bind, .src = set->bind,
               .bytes = (embed_word)weights->bones * REDDO2D_BIND_NUMBERS * EMBED_SIZEOF(float));
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = weights->world, .src = set->world,
               .bytes = 2u * (embed_word)set->vertices * EMBED_SIZEOF(float));
    for (unsigned int each = 0u; (set->weighted != 0u) && (each < set->weights); each += 1u)
    {
        if (weights_bone_put(args, set->bone[each]) == REDDO2D_NONE)
        {
            return 0;
        }
    }
    unsigned int number = 0u;
    unsigned int weight = 0u;
    for (unsigned int vertex = 0u; (set->weighted != 0u) && (vertex < set->vertices); vertex += 1u)
    {
        const unsigned int size = edit_vertex_size(set, number);
        const unsigned int bones = (size - 1u) / 3u;
        unsigned long long given = 0ULL;
        for (unsigned int each = 0u; each < bones; each += 1u)
        {
            const float *const own = &set->number[number + 1u + (3u * each)];
            // the list has each bone of the weights
            const unsigned int at = weights_bone_put(args, set->bone[weight + each]);
            weights->place[vertex][at][0] = own[0];
            weights->place[vertex][at][1] = own[1];
            weights->weight[vertex][at] = (weights_has(given, at) ? weights->weight[vertex][at] : 0.0f) + own[2];
            given |= 1ULL << at;
        }
        weights_rest_placed(weights, vertex, given);
        number += size;
        weight += bones;
    }
    return 1;
}

// The `count` bones at `bones` put after those of the list, with a weight of 0 and the places of the vertices in the
// pose. A bone that the list has stays. 1, or 0 where a bone has no inverse or the list is full
static int weights_bones_put(const Reddo2dWeightsCfg *args, const unsigned int *bones, unsigned int count)
{
    Reddo2dEditWeights *const weights = args->weights;
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        const Reddo2dPoseBone *const bone = &args->pose_read->bones[bones[at]];
        const unsigned int before = weights->bones;
        if (!weights_turns(bone) || (weights_bone_put(args, bones[at]) == REDDO2D_NONE))
        {
            return 0;
        }
        for (unsigned int vertex = 0u; (weights->bones != before) && (vertex < weights->vertices); vertex += 1u)
        {
            weights->weight[vertex][before] = 0.0f;
            weights_placed(bone, &weights->world[2u * vertex], weights->place[vertex][before]);
        }
    }
    return 1;
}

// the vertices of the bits `picks` below `vertices` into `found`, and their count
static unsigned int weights_picks_listed(const unsigned long long *picks, unsigned int vertices, unsigned int *found)
{
    unsigned int count = 0u;
    for (unsigned int vertex = 0u; vertex < vertices; vertex += 1u)
    {
        found[count] = vertex;
        count += (((picks[vertex / 64u] >> (vertex % 64u)) & 1ULL) != 0ULL) ? 1u : 0u;
    }
    return count;
}

int reddo2d_weights_pasted(const Reddo2dWeightsCfg *args)
{
    Reddo2dEditWeights *const weights = args->weights;
    const Reddo2dEditWeights *const from = args->weights_read;
    unsigned int sources[REDDO2D_EDIT_VERTICES];
    unsigned int targets[REDDO2D_EDIT_VERTICES];
    const unsigned int count = weights_picks_listed(args->picks_read, from->vertices, sources);
    const unsigned int before = weights->bones;
    if ((count == 0u) || (weights_picks_listed(args->vertex_picks, weights->vertices, targets) != count) ||
        !weights_bones_put(args, from->bone, from->bones))
    {
        // the bones that the paste put go again
        weights->bones = before;
        return 0;
    }
    unsigned int match[REDDO2D_BOUND_BONES];
    for (unsigned int bone = 0u; bone < from->bones; bone += 1u)
    {
        // the list has each bone of the copy
        match[bone] = weights_bone_put(args, from->bone[bone]);
    }
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        float *const row = weights->weight[targets[at]];
        weights_scaled(weights, row, edit_weights_all(weights) & ~weights->locked, 0.0f);
        for (unsigned int bone = 0u; bone < from->bones; bone += 1u)
        {
            const int locked = weights_has(weights->locked, match[bone]);
            row[match[bone]] = locked ? row[match[bone]] : from->weight[sources[at]][bone];
        }
    }
    // the first bones of an attachment give a weight to each vertex, and one with no copy goes to its nearest bone
    for (unsigned int vertex = 0u; vertex < weights->vertices; vertex += 1u)
    {
        edit_weights_filled(weights, args->pose_read, vertex);
    }
    return 1;
}

int reddo2d_weights_bound(const Reddo2dWeightsCfg *args)
{
    Reddo2dEditWeights *const weights = args->weights;
    const int first = weights->bones == 0u;
    if (!weights_bones_put(args, args->bones, args->count))
    {
        return 0;
    }
    Reddo2dWeightsCfg whole = *args;
    whole.bone_picks = 0ULL;
    whole.vertex_picks = EMBED_NULL;
    return !first || (weights->bones == 0u) || reddo2d_weights_automatic(&whole);
}

// The bones of the list in the order of the `count` places at `order`, for each vertex and each lock. A bone that
// `order` leaves out goes
static void weights_arranged(Reddo2dEditWeights *weights, const unsigned int *order, unsigned int count)
{
    unsigned int bones[REDDO2D_BOUND_BONES];
    float bind[REDDO2D_BOUND_BONES][REDDO2D_BIND_NUMBERS];
    unsigned long long locked = 0ULL;
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        bones[at] = weights->bone[order[at]];
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = bind[at], .src = weights->bind[order[at]],
                   .bytes = EMBED_SIZEOF(bind[at]));
        locked |= (weights_has(weights->locked, order[at]) ? 1ULL : 0ULL) << at;
    }
    for (unsigned int vertex = 0u; vertex < weights->vertices; vertex += 1u)
    {
        float row[REDDO2D_BOUND_BONES];
        float place[REDDO2D_BOUND_BONES][2];
        for (unsigned int at = 0u; at < count; at += 1u)
        {
            row[at] = weights->weight[vertex][order[at]];
            place[at][0] = weights->place[vertex][order[at]][0];
            place[at][1] = weights->place[vertex][order[at]][1];
        }
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = weights->weight[vertex], .src = row,
                   .bytes = count * EMBED_SIZEOF(float));
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = weights->place[vertex], .src = place,
                   .bytes = 2u * (embed_word)count * EMBED_SIZEOF(float));
    }
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = weights->bone, .src = bones, .bytes = count * EMBED_SIZEOF(unsigned int));
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = weights->bind, .src = bind, .bytes = count * EMBED_SIZEOF(bind[0]));
    weights->locked = locked;
    weights->bones = count;
}

void reddo2d_weights_removed(const Reddo2dWeightsCfg *args)
{
    Reddo2dEditWeights *const weights = args->weights;
    unsigned int order[REDDO2D_BOUND_BONES];
    unsigned int count = 0u;
    for (unsigned int bone = 0u; bone < weights->bones; bone += 1u)
    {
        order[count] = bone;
        count += weights_has(args->bone_picks, bone) ? 0u : 1u;
    }
    if (count == weights->bones)
    {
        return;
    }
    weights_arranged(weights, order, count);
    for (unsigned int vertex = 0u; (count != 0u) && (vertex < weights->vertices); vertex += 1u)
    {
        edit_weights_filled(weights, args->pose_read, vertex);
    }
}

// The bones of the bits `moves` after the first `count` places of `order`. The new count
static unsigned int weights_moves_put(unsigned long long moves, unsigned int bones, unsigned int *order,
                                      unsigned int count)
{
    unsigned int put = count;
    for (unsigned int at = 0u; at < bones; at += 1u)
    {
        if (weights_has(moves, at))
        {
            order[put] = at;
            put += 1u;
        }
    }
    return put;
}

void reddo2d_weights_ordered(const Reddo2dWeightsCfg *args)
{
    Reddo2dEditWeights *const weights = args->weights;
    if ((args->from >= weights->bones) || (args->to >= weights->bones) || (args->from == args->to))
    {
        return;
    }
    const unsigned long long own = 1ULL << args->from;
    const unsigned long long moves = ((args->bone_picks & own) != 0ULL) ? args->bone_picks : own;
    const int down = args->from < args->to;
    unsigned int order[REDDO2D_BOUND_BONES];
    unsigned int count = 0u;
    for (unsigned int at = 0u; at < weights->bones; at += 1u)
    {
        // on the way down the bones go after the bone at the place, and on the way up before it
        const int here = at == args->to;
        count = (here && !down) ? weights_moves_put(moves, weights->bones, order, count) : count;
        if (!weights_has(moves, at))
        {
            order[count] = at;
            count += 1u;
        }
        count = (here && down) ? weights_moves_put(moves, weights->bones, order, count) : count;
    }
    weights_arranged(weights, order, weights->bones);
}

void reddo2d_weights_set(const Reddo2dWeightsCfg *args)
{
    for (unsigned int vertex = 0u; vertex < args->weights->vertices; vertex += 1u)
    {
        const float share = weights_vertex_share(args, vertex);
        float wanted[REDDO2D_BOUND_BONES] = {0.0f};
        for (unsigned int bone = 0u; bone < args->weights->bones; bone += 1u)
        {
            const float own = args->weights->weight[vertex][bone];
            wanted[bone] = (share < 1.0f) ? (own + ((args->value - own) * share)) : args->value;
        }
        if (share > 0.0f)
        {
            weights_asked(args->weights, vertex, args->bone_picks, wanted);
        }
    }
}

void reddo2d_weights_moved(const Reddo2dWeightsCfg *args)
{
    Reddo2dEditWeights *const weights = args->weights;
    for (unsigned int vertex = 0u; vertex < weights->vertices; vertex += 1u)
    {
        const float share = weights_vertex_share(args, vertex);
        float wanted[REDDO2D_BOUND_BONES] = {0.0f};
        for (unsigned int bone = 0u; bone < weights->bones; bone += 1u)
        {
            wanted[bone] = weights->weight[vertex][bone] + (args->value * share);
        }
        if (share > 0.0f)
        {
            weights_asked(weights, vertex, args->bone_picks, wanted);
        }
    }
}

// The weight that `brush` asks with the share `share`, for a bone whose weight was `press` at the press and is `own`
// now. A stroke that goes over a vertex again changes its weight no further than the strength from the press
static float weights_brush_asked(const Reddo2dWeightBrush *brush, float share, float press, float own)
{
    const float amount = brush->strength * share;
    if (brush->kind == REDDO2D_BRUSH_ADD)
    {
        return arith_max_f32(own, press + amount);
    }
    if (brush->kind == REDDO2D_BRUSH_REMOVE)
    {
        return arith_min_f32(own, press - amount);
    }
    const float replaced = press + ((brush->strength - press) * share);
    return (arith_abs_f32(replaced - press) > arith_abs_f32(own - press)) ? replaced : own;
}

void reddo2d_weights_brushed(const Reddo2dWeightsCfg *args)
{
    Reddo2dEditWeights *const weights = args->weights;
    const Reddo2dEditWeights *const press = args->weights_read;
    for (unsigned int vertex = 0u; vertex < weights->vertices; vertex += 1u)
    {
        const float across = weights->world[2u * vertex] - args->x;
        const float down = weights->world[(2u * vertex) + 1u] - args->y;
        const float share =
            edit_feathered(args->brush_read->size, args->brush_read->feather, (across * across) + (down * down)) *
            weights_vertex_share(args, vertex);
        if (share <= 0.0f)
        {
            continue;
        }
        float wanted[REDDO2D_BOUND_BONES] = {0.0f};
        for (unsigned int bone = 0u; bone < weights->bones; bone += 1u)
        {
            wanted[bone] = weights_brush_asked(args->brush_read, share, press->weight[vertex][bone],
                                               weights->weight[vertex][bone]);
        }
        weights_asked(weights, vertex, args->bone_picks, wanted);
    }
}

unsigned int edit_weights_neighbors(const Reddo2dWeightsCfg *args, unsigned int at, unsigned int *side)
{
    const Reddo2dEditMesh *const mesh = args->mesh_read;
    const Reddo2dEditVertices *const set = args->vertices_read;
    const unsigned int ring = (mesh != EMBED_NULL) ? mesh->hull : set->vertices;
    const unsigned int edges = (mesh != EMBED_NULL) ? mesh->edges : 0u;
    // an open path has no side from its last vertex to its first
    const int open = (mesh == EMBED_NULL) && (set->type == REDDO2D_ATTACHMENT_PATH) && (set->closed == 0u);
    const unsigned int sides = (open && (ring != 0u)) ? (ring - 1u) : ring;
    if (at < sides)
    {
        side[0] = at;
        side[1] = ((at + 1u) < ring) ? (at + 1u) : 0u;
        return 1u;
    }
    if ((at - sides) < edges)
    {
        side[0] = mesh->edge[2u * (at - sides)];
        side[1] = mesh->edge[(2u * (at - sides)) + 1u];
        return 1u;
    }
    return 0u;
}

void reddo2d_weights_smoothed(const Reddo2dWeightsCfg *args)
{
    Reddo2dEditWeights *const weights = args->weights;
    float sum[REDDO2D_EDIT_VERTICES];
    float count[REDDO2D_EDIT_VERTICES];
    const unsigned long long open = edit_weights_all(weights) & ~weights->locked;
    for (unsigned int bone = 0u; bone < weights->bones; bone += 1u)
    {
        for (unsigned int vertex = 0u; vertex < weights->vertices; vertex += 1u)
        {
            sum[vertex] = weights->weight[vertex][bone];
            count[vertex] = 1.0f;
        }
        unsigned int side[2];
        for (unsigned int at = 0u; edit_weights_neighbors(args, at, side) != 0u; at += 1u)
        {
            sum[side[0]] += weights->weight[side[1]][bone];
            sum[side[1]] += weights->weight[side[0]][bone];
            count[side[0]] += 1.0f;
            count[side[1]] += 1.0f;
        }
        for (unsigned int vertex = 0u; weights_has(open, bone) && (vertex < weights->vertices); vertex += 1u)
        {
            const int takes = edit_weights_vertex_picked(args, vertex);
            weights->weight[vertex][bone] = takes ? (sum[vertex] / count[vertex]) : weights->weight[vertex][bone];
        }
    }
    for (unsigned int vertex = 0u; vertex < weights->vertices; vertex += 1u)
    {
        edit_weights_filled(weights, args->pose_read, vertex);
    }
}

// The open bones of the vertex `row` that Prune takes out, as bits. The least goes first, and one open bone stays
static unsigned long long weights_pruned_bits(const Reddo2dWeightsCfg *args, const float *row)
{
    const Reddo2dEditWeights *const weights = args->weights;
    unsigned long long gone = 0ULL;
    unsigned int kept = 0u;
    unsigned int open = 0u;
    for (unsigned int bone = 0u; bone < weights->bones; bone += 1u)
    {
        const unsigned int weighs = (row[bone] > 0.0f) ? 1u : 0u;
        kept += weighs;
        open += weights_has(weights->locked, bone) ? 0u : weighs;
    }
    while (open > 1u)
    {
        unsigned int least = REDDO2D_NONE;
        for (unsigned int bone = 0u; bone < weights->bones; bone += 1u)
        {
            const int stands = (row[bone] > 0.0f) && !weights_has(weights->locked | gone, bone);
            least = (stands && ((least == REDDO2D_NONE) || (row[bone] < row[least]))) ? bone : least;
        }
        if ((kept <= args->count) && (row[least] >= args->value))
        {
            break;
        }
        gone |= 1ULL << least;
        kept -= 1u;
        open -= 1u;
    }
    return gone;
}

unsigned int reddo2d_weights_pruned(const Reddo2dWeightsCfg *args)
{
    Reddo2dEditWeights *const weights = args->weights;
    unsigned int count = 0u;
    for (unsigned int vertex = 0u; vertex < weights->vertices; vertex += 1u)
    {
        float *const row = weights->weight[vertex];
        const unsigned long long gone =
            edit_weights_vertex_picked(args, vertex) ? weights_pruned_bits(args, row) : 0ULL;
        for (unsigned int bone = 0u; bone < weights->bones; bone += 1u)
        {
            count += weights_has(gone, bone) ? 1u : 0u;
            row[bone] = (weights_has(gone, bone) && (args->counts_alone == 0u)) ? 0.0f : row[bone];
        }
        if ((gone != 0ULL) && (args->counts_alone == 0u))
        {
            edit_weights_filled(weights, args->pose_read, vertex);
        }
    }
    return count;
}

int reddo2d_weights_swapped(const Reddo2dWeightsCfg *args)
{
    Reddo2dEditWeights *const weights = args->weights;
    unsigned int pair[2] = {0u, 0u};
    unsigned int count = 0u;
    for (unsigned int bone = 0u; bone < weights->bones; bone += 1u)
    {
        const int picked = weights_has(args->bone_picks, bone);
        pair[(count == 0u) ? 0u : 1u] = picked ? bone : pair[(count == 0u) ? 0u : 1u];
        count += picked ? 1u : 0u;
    }
    if ((count != 2u) || ((weights->locked & args->bone_picks) != 0ULL))
    {
        return 0;
    }
    for (unsigned int vertex = 0u; vertex < weights->vertices; vertex += 1u)
    {
        float *const row = weights->weight[vertex];
        const float held = row[pair[0]];
        row[pair[0]] = row[pair[1]];
        row[pair[1]] = held;
    }
    return 1;
}

void reddo2d_weights_updated(const Reddo2dWeightsCfg *args)
{
    Reddo2dEditWeights *const weights = args->weights;
    for (unsigned int bone = 0u; bone < weights->bones; bone += 1u)
    {
        const Reddo2dPoseBone *const own = &args->pose_read->bones[weights->bone[bone]];
        if (!weights_turns(own))
        {
            continue;
        }
        weights_bind_put(args->pose_read, weights->bone[bone], weights->bind[bone]);
        for (unsigned int vertex = 0u; vertex < weights->vertices; vertex += 1u)
        {
            weights_placed(own, &weights->world[2u * vertex], weights->place[vertex][bone]);
        }
    }
}

int reddo2d_weights_put(const Reddo2dWeightsCfg *args)
{
    const Reddo2dEditVertices *const from = args->vertices_read;
    const Reddo2dEditWeights *const weights = args->weights_read;
    Reddo2dEditMesh *const mesh = args->mesh_out;
    Reddo2dEditVertices *const to = (mesh != EMBED_NULL) ? &mesh->set : args->vertices_out;
    const Reddo2dPoseBone *const slot = &args->pose_read->bones[args->pose_read->skeleton->slots[from->slot].bone];
    if ((weights->bones == 0u) && !weights_turns(slot))
    {
        return 0;
    }
    if (mesh != EMBED_NULL)
    {
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = mesh, .src = args->mesh_read, .bytes = EMBED_SIZEOF(Reddo2dEditMesh));
    }
    edit_vertices_emptied(to, from);
    to->weighted = (weights->bones != 0u) ? 1u : 0u;
    to->vertices = weights->vertices;
    to->binds = weights->bones;
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = to->bind_bone, .src = weights->bone,
               .bytes = weights->bones * EMBED_SIZEOF(unsigned int));
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = to->bind, .src = weights->bind,
               .bytes = (embed_word)weights->bones * REDDO2D_BIND_NUMBERS * EMBED_SIZEOF(float));
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = to->world, .src = weights->world,
               .bytes = 2u * (embed_word)weights->vertices * EMBED_SIZEOF(float));
    for (unsigned int vertex = 0u; vertex < weights->vertices; vertex += 1u)
    {
        if (weights->bones == 0u)
        {
            weights_placed(slot, &weights->world[2u * vertex], &to->number[to->numbers]);
            to->numbers += 2u;
            continue;
        }
        const float *const row = weights->weight[vertex];
        unsigned long long kept = 0ULL;
        float sum = 0.0f;
        for (unsigned int most = 0u; most < REDDO2D_VERTEX_BONES; most += 1u)
        {
            unsigned int greatest = REDDO2D_NONE;
            for (unsigned int bone = 0u; bone < weights->bones; bone += 1u)
            {
                const int stands = (row[bone] > WEIGHTS_NONE) && !weights_has(kept, bone);
                greatest = (stands && ((greatest == REDDO2D_NONE) || (row[bone] > row[greatest]))) ? bone : greatest;
            }
            kept |= (greatest != REDDO2D_NONE) ? (1ULL << greatest) : 0ULL;
            sum += (greatest != REDDO2D_NONE) ? row[greatest] : 0.0f;
        }
        // each vertex has a weight, and a table with none gives the vertex to the first bone
        const int bare = kept == 0ULL;
        kept = bare ? 1ULL : kept;
        const unsigned int head = to->numbers;
        to->numbers += 1u;
        for (unsigned int bone = 0u; bone < weights->bones; bone += 1u)
        {
            if (!weights_has(kept, bone))
            {
                continue;
            }
            float *const number = &to->number[to->numbers];
            number[0] = weights->place[vertex][bone][0];
            number[1] = weights->place[vertex][bone][1];
            number[2] = bare ? 1.0f : (row[bone] / sum);
            to->bone[to->weights] = weights->bone[bone];
            to->weights += 1u;
            to->numbers += 3u;
        }
        // a count of bones is a small whole number, and a float holds it whole
        to->number[head] = (float)((to->numbers - head - 1u) / 3u);
    }
    edit_weights_world_put(to, args->pose_read);
    if (mesh != EMBED_NULL)
    {
        edit_mesh_ordered(mesh);
    }
    return 1;
}

void edit_weights_world_put(Reddo2dEditVertices *set, const Reddo2dPose *pose)
{
    unsigned int number = 0u;
    unsigned int weight = 0u;
    for (unsigned int vertex = 0u; (set->weighted != 0u) && (vertex < set->vertices); vertex += 1u)
    {
        const unsigned int bones = (edit_vertex_size(set, number) - 1u) / 3u;
        double world[2] = {0.0, 0.0};
        for (unsigned int each = 0u; each < bones; each += 1u)
        {
            const Reddo2dPoseBone *const bone = &pose->bones[set->bone[weight + each]];
            const float *const own = &set->number[number + 1u + (3u * each)];
            const double x = (double)own[0];
            const double y = (double)own[1];
            const double share = (double)own[2];
            world[0] += (((double)bone->a * x) + ((double)bone->b * y) + (double)bone->world_x) * share;
            world[1] += (((double)bone->c * x) + ((double)bone->d * y) + (double)bone->world_y) * share;
        }
        // the places of a skeleton are far inside the range of a float
        set->world[2u * vertex] = (float)world[0];
        set->world[(2u * vertex) + 1u] = (float)world[1];
        number += 1u + (3u * bones);
        weight += bones;
    }
}

// The vertices of the other attachment at the place `place`, and their shares. They are a vertex at the place, else the
// triangle that holds it, else the nearest vertex. The answer is 1 where a vertex is at the place
static int weights_weld_found(const Reddo2dWeightsCfg *args, const float *place, unsigned int *source, float *share)
{
    const float *const world = args->weights_read->world;
    unsigned int nearest = 0u;
    float least = -1.0f;
    for (unsigned int vertex = 0u; vertex < args->weights_read->vertices; vertex += 1u)
    {
        const float across = world[2u * vertex] - place[0];
        const float down = world[(2u * vertex) + 1u] - place[1];
        const float far = (across * across) + (down * down);
        const int near = (least < 0.0f) || (far < least);
        nearest = near ? vertex : nearest;
        least = near ? far : least;
    }
    source[0] = nearest;
    share[0] = 1.0f;
    source[1] = nearest;
    share[1] = 0.0f;
    source[2] = nearest;
    share[2] = 0.0f;
    const int over = (least >= 0.0f) && (least <= (EDIT_WELD_NEAR * EDIT_WELD_NEAR));
    const Reddo2dEditMesh *const mesh = args->mesh_read;
    for (unsigned int at = 0u; !over && (mesh != EMBED_NULL) && (at < mesh->triangles); at += 1u)
    {
        const unsigned int *const corner = &mesh->triangle[3u * at];
        const float *const one = &world[2u * corner[0]];
        const float *const two = &world[2u * corner[1]];
        const float *const three = &world[2u * corner[2]];
        const float whole = ((two[0] - one[0]) * (three[1] - one[1])) - ((two[1] - one[1]) * (three[0] - one[0]));
        const float second = ((place[0] - one[0]) * (three[1] - one[1])) - ((place[1] - one[1]) * (three[0] - one[0]));
        const float third = ((two[0] - one[0]) * (place[1] - one[1])) - ((two[1] - one[1]) * (place[0] - one[0]));
        const float inverse = (arith_abs_f32(whole) > 0.0f) ? (1.0f / whole) : 0.0f;
        const float shares[3] = {1.0f - ((second + third) * inverse), second * inverse, third * inverse};
        const int holds = (inverse != 0.0f) && (shares[0] >= 0.0f) && (shares[1] >= 0.0f) && (shares[2] >= 0.0f);
        for (unsigned int each = 0u; holds && (each < 3u); each += 1u)
        {
            source[each] = corner[each];
            share[each] = shares[each];
        }
    }
    return over;
}

unsigned int reddo2d_weights_welded(const Reddo2dWeightsCfg *args)
{
    Reddo2dEditWeights *const weights = args->weights;
    const Reddo2dEditWeights *const other = args->weights_read;
    unsigned int match[REDDO2D_BOUND_BONES];
    unsigned long long common = 0ULL;
    unsigned int count = 0u;
    for (unsigned int bone = 0u; bone < weights->bones; bone += 1u)
    {
        unsigned int at = 0u;
        while ((at < other->bones) && (other->bone[at] != weights->bone[bone]))
        {
            at += 1u;
        }
        match[bone] = at;
        common |= ((at < other->bones) ? 1ULL : 0ULL) << bone;
        count += (at < other->bones) ? 1u : 0u;
    }
    if (count < 2u)
    {
        return 0u;
    }
    unsigned int changed = 0u;
    for (unsigned int vertex = 0u; vertex < weights->vertices; vertex += 1u)
    {
        unsigned int source[3];
        float share[3];
        const int over = weights_weld_found(args, &weights->world[2u * vertex], source, share);
        if (!edit_weights_vertex_picked(args, vertex) || (!over && (args->options == REDDO2D_WELD_OVERLAPPING)))
        {
            continue;
        }
        float *const row = weights->weight[vertex];
        for (unsigned int bone = 0u; bone < weights->bones; bone += 1u)
        {
            float sum = 0.0f;
            for (unsigned int each = 0u; weights_has(common, bone) && (each < 3u); each += 1u)
            {
                sum += other->weight[source[each]][match[bone]] * share[each];
            }
            // a bone that the other attachment is not bound to has no weight where the two are as one
            row[bone] = weights_has(weights->locked, bone) ? row[bone] : sum;
        }
        edit_weights_filled(weights, args->pose_read, vertex);
        changed += 1u;
    }
    return changed;
}
