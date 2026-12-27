// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// physics_rigid_pairs.c: the contacts of a step. Each piece has a box, and the sweep finds the boxes that overlap. The
// filter goes over each pair by its types, its triggers, its groups and its layers. The pairs then stand in the order
// of their keys, and thus the order of the rows changes no value. Each pair whose hulls are near gives a contact, with
// the impulses that the step before kept for it. A platform then marks the contacts that pass it.
//
// The tables are static at the bounds of the bodies, as a world steps on one thread and each table lives for one step
#include "../../base/arith/arith.h"
#include "memoria_operor/memoria_operor.h"
#include "physics_effector.h"
#include "physics_rigid_internal.h"

// the bits of `ghosts`: the point before the start of a segment, and the point after its end
#define RIGID_GHOST_START 1u
#define RIGID_GHOST_END 2u

// a pair of pieces before its manifold: its key, then its rows and its pieces in the tables
typedef struct
{
    embed_u32 serial_one;
    embed_u32 serial_other;
    embed_u32 pieces;
    unsigned int one;
    unsigned int other;
    unsigned int piece_one;
    unsigned int piece_other;
} RigidPair;

// the pairs of a step and the scratch of their sort, at the bound of the contacts
typedef struct
{
    RigidPair pair[PHYSICS_RIGID_CONTACTS];
    RigidPair spare[PHYSICS_RIGID_CONTACTS];
    unsigned int count;
} RigidPairs;

static RigidPairs s_pairs;
static RigidBoxes s_boxes;

const PhysicsPiece *rigid_piece(const PhysicsRigid *rigid, unsigned int row, unsigned int piece)
{
    return (row == PHYSICS_RIGID_GROUND) ? &rigid->fixed[piece] : &rigid->pieces[rigid->piece_first[row] + piece];
}

void rigid_hull_placed(const PhysicsRigid *rigid, unsigned int row, const PhysicsHull *hull, embed_i32 x, embed_i32 y,
                       PhysicsHull *hull_out)
{
    PhysicsHull centered = *hull;
    for (unsigned int point = 0u; point < hull->count; point += 1u)
    {
        centered.x[point] -= rigid->center_x[row];
        centered.y[point] -= rigid->center_y[row];
    }
    const PhysicsPose pose = {.x = x, .y = y, .sine = rigid->sine[row], .cosine = rigid->cosine[row]};
    EMBED_CALL(physics_hull.placed, PhysicsHullCfg, .hull = &centered, .pose = &pose, .hull_out = hull_out);
}

// The box of the piece `piece` of the row `row` in the room into the place `at` of `boxes` and of `boxed`. The box has
// half of the margin of a contact round it. The answer is 1, or 0 past the tables
static unsigned int rigid_box_made(const PhysicsRigid *rigid, unsigned int row, unsigned int piece, PhysicsBox *boxes,
                                   RigidBoxed *boxed, unsigned int at)
{
    if (at >= PHYSICS_RIGID_PIECES)
    {
        return 0u;
    }
    PhysicsHull hull;
    PhysicsBox box;
    rigid_hull_placed(rigid, row, &rigid_piece(rigid, row, piece)->hull, 0, 0, &hull);
    EMBED_CALL(physics_hull.boxed, PhysicsHullCfg, .hull = &hull, .box_out = &box);
    const embed_i64 margin = PHYSICS_CONTACT_MARGIN / 2;
    boxes[at] = (PhysicsBox){.left = rigid_edge(rigid->x[row], box.left - margin),
                             .top = rigid_edge(rigid->y[row], box.top - margin),
                             .right = rigid_edge(rigid->x[row], box.right + margin),
                             .bottom = rigid_edge(rigid->y[row], box.bottom + margin),
                             .body = at};
    boxed[at] = (RigidBoxed){.row = row, .piece = piece};
    return 1u;
}

// The boxes of the pieces that take part in the step into `boxes` and `boxed`, with their count into `count_out`. They
// are those of the static bodies where `still` is 1, else those of the others. The answer is the count of the pieces
// past the tables
static unsigned int rigid_rows_boxed(const PhysicsRigid *rigid, int still, PhysicsBox *boxes, RigidBoxed *boxed,
                                     unsigned int *count_out)
{
    const embed_u32 kinds = PHYSICS_RIGID_USED | PHYSICS_RIGID_SIMULATED;
    unsigned int count = 0u;
    unsigned int past = 0u;
    for (unsigned int row = 0u; row < rigid->count; row += 1u)
    {
        const int taken =
            ((rigid->flags[row] & kinds) == kinds) && ((rigid->type[row] == PHYSICS_RIGID_STATIC) == still);
        const unsigned int pieces = taken ? rigid->piece_count[row] : 0u;
        for (unsigned int piece = 0u; piece < pieces; piece += 1u)
        {
            const unsigned int made = rigid_box_made(rigid, row, piece, boxes, boxed, count);
            count += made;
            past += 1u - made;
        }
    }
    *count_out = count;
    return past;
}

const RigidBoxes *rigid_boxes_moved(PhysicsRigid *rigid)
{
    // the step counted the pieces past the tables with its first boxes
    (void)rigid_rows_boxed(rigid, 0, rigid->boxes, s_boxes.moving, &s_boxes.moving_count);
    EMBED_CALL(physics_sweep.sorted, PhysicsCfg, .boxes = rigid->boxes, .scratch = rigid->boxes_spare,
               .count = s_boxes.moving_count);
    return &s_boxes;
}

// the boxes of each piece that takes part in the step, those of the static bodies and of the ground apart
static void rigid_boxed(PhysicsRigid *rigid)
{
    rigid->refused += rigid_rows_boxed(rigid, 0, rigid->boxes, s_boxes.moving, &s_boxes.moving_count);
    rigid->refused += rigid_rows_boxed(rigid, 1, s_boxes.box, s_boxes.fixed, &s_boxes.fixed_count);
    for (unsigned int piece = 0u; piece < rigid->fixed_count; piece += 1u)
    {
        const unsigned int made =
            rigid_box_made(rigid, PHYSICS_RIGID_GROUND, piece, s_boxes.box, s_boxes.fixed, s_boxes.fixed_count);
        s_boxes.fixed_count += made;
        rigid->refused += 1u - made;
    }
}

// the layers that the mask of the effector of `surface` picks, into `mask_out`. The answer is 0 for no such mask
static unsigned int rigid_masked(const PhysicsRigid *rigid, const PhysicsSurface *surface, embed_u32 *mask_out)
{
    if ((rigid->effectors == EMBED_NULL) || (surface->effector == PHYSICS_NO_EFFECTOR))
    {
        return 0u;
    }
    *mask_out = rigid->effectors[surface->effector].mask;
    return rigid->effectors[surface->effector].masked;
}

// Whether the collider of `surface` hits the layer of `other`, by the matrix and by its own layers. The mask of an
// effector of one of the two stands in place of the matrix
static unsigned int rigid_view(const PhysicsRigid *rigid, const PhysicsSurface *surface, const PhysicsSurface *other)
{
    embed_u32 mask = 0u;
    unsigned int hits = (rigid->rules.matrix[surface->layer] >> other->layer) & 1u;
    if (rigid_masked(rigid, surface, &mask) != 0u)
    {
        hits = (mask >> other->layer) & 1u;
    }
    else if (rigid_masked(rigid, other, &mask) != 0u)
    {
        hits = (mask >> surface->layer) & 1u;
    }
    const unsigned int includes = (surface->include_layers >> other->layer) & 1u;
    const unsigned int excludes = (surface->exclude_layers >> other->layer) & 1u;
    return (hits | includes) & (1u - excludes);
}

// whether two colliders hit by their views of each other's layer
static unsigned int rigid_layers_hit(const PhysicsRigid *rigid, const PhysicsSurface *one, const PhysicsSurface *other)
{
    const unsigned int view = rigid_view(rigid, one, other);
    const unsigned int other_view = rigid_view(rigid, other, one);
    const int overrides = (one->include_layers | one->exclude_layers) != 0u;
    const int other_overrides = (other->include_layers | other->exclude_layers) != 0u;
    if (view == other_view)
    {
        return view;
    }
    if (overrides != other_overrides)
    {
        return overrides ? view : other_view;
    }
    if (one->priority == other->priority)
    {
        return 0u;
    }
    return (one->priority > other->priority) ? view : other_view;
}

unsigned int rigid_filtered(const PhysicsRigid *rigid, unsigned int row, unsigned int other_row,
                            const PhysicsSurface *one, const PhysicsSurface *other)
{
    const unsigned int type = rigid->type[row];
    const unsigned int other_type = rigid->type[other_row];
    const unsigned int trigger = one->trigger | other->trigger;
    const int full =
        (((rigid->flags[row] & PHYSICS_RIGID_FULL_CONTACTS) != 0u) && (type == PHYSICS_RIGID_KINEMATIC)) ||
        (((rigid->flags[other_row] & PHYSICS_RIGID_FULL_CONTACTS) != 0u) && (other_type == PHYSICS_RIGID_KINEMATIC));
    const int dynamic = (type == PHYSICS_RIGID_DYNAMIC) || (other_type == PHYSICS_RIGID_DYNAMIC);
    const int still = (type == PHYSICS_RIGID_STATIC) && (other_type == PHYSICS_RIGID_STATIC);
    if ((row == other_row) || still || (!dynamic && !full && (trigger == 0u)))
    {
        return 0u;
    }
    if ((one->edge != 0u) && (other->edge != 0u))
    {
        return 0u;
    }
    if ((one->group == other->group) && (one->group != 0))
    {
        return (unsigned int)(one->group > 0);
    }
    return rigid_layers_hit(rigid, one, other);
}

// the pair of the two boxed pieces, the body with the lower serial first
static RigidPair rigid_pair_of(const PhysicsRigid *rigid, RigidBoxed box, RigidBoxed other_box)
{
    const int turned = rigid->serial[box.row] > rigid->serial[other_box.row];
    const RigidBoxed one = turned ? other_box : box;
    const RigidBoxed other = turned ? box : other_box;
    // a place of a piece is below PHYSICS_RIGID_PIECES, and thus two of them fit 32 bits
    return (RigidPair){.serial_one = rigid->serial[one.row],
                       .serial_other = rigid->serial[other.row],
                       .pieces = (one.piece << 16u) | other.piece,
                       .one = one.row,
                       .other = other.row,
                       .piece_one = one.piece,
                       .piece_other = other.piece};
}

// The pair of the two boxed pieces into the table where the filter lets it stay. A pair past the table counts in
// `refused`
static void rigid_pair_taken(PhysicsRigid *rigid, RigidBoxed box, RigidBoxed other_box)
{
    const RigidPair pair = rigid_pair_of(rigid, box, other_box);
    const PhysicsSurface *const surface = &rigid->surfaces[rigid_piece(rigid, pair.one, pair.piece_one)->surface];
    const PhysicsSurface *const other = &rigid->surfaces[rigid_piece(rigid, pair.other, pair.piece_other)->surface];
    if (rigid_filtered(rigid, pair.one, pair.other, surface, other) == 0u)
    {
        return;
    }
    if (s_pairs.count >= PHYSICS_RIGID_CONTACTS)
    {
        rigid->refused += 1u;
        return;
    }
    s_pairs.pair[s_pairs.count] = pair;
    s_pairs.count += 1u;
}

// the order of two keys: the first serial, then the second, then the pieces
static int rigid_key_order(embed_u32 serial_one, embed_u32 serial_other, embed_u32 pieces, const RigidPair *pair)
{
    if (serial_one != pair->serial_one)
    {
        return (serial_one < pair->serial_one) ? -1 : 1;
    }
    if (serial_other != pair->serial_other)
    {
        return (serial_other < pair->serial_other) ? -1 : 1;
    }
    return (pieces < pair->pieces) ? -1 : ((pieces > pair->pieces) ? 1 : 0);
}

static int rigid_pair_order(const void *left, const void *right)
{
    const RigidPair *const one = left;
    return rigid_key_order(one->serial_one, one->serial_other, one->pieces, right);
}

// The pairs of the step into the table, in the order of their keys. The pairs with a fixed box come first out of the
// sweep, and thus a full table keeps the ground. The sweep stops at each full room of pairs, and the filter goes over
// that room before the sweep goes on. Thus pairs with no contact take no place of one
static void rigid_swept(PhysicsRigid *rigid)
{
    EMBED_CALL(physics_sweep.sorted, PhysicsCfg, .boxes = rigid->boxes, .scratch = rigid->boxes_spare,
               .count = s_boxes.moving_count);
    EMBED_CALL(physics_sweep.sorted, PhysicsCfg, .boxes = s_boxes.box, .scratch = s_boxes.spare,
               .count = s_boxes.fixed_count);
    s_pairs.count = 0u;
    for (unsigned int list = 0u; list < 2u; list += 1u)
    {
        const RigidBoxed *const others = (list == 0u) ? s_boxes.fixed : s_boxes.moving;
        unsigned int (*const swept)(const PhysicsCfg *args) =
            (list == 0u) ? physics_sweep.crossed : physics_sweep.pairs;
        PhysicsSweepPlace place = {0};
        unsigned int answer = PHYSICS_FULL;
        while (answer == PHYSICS_FULL)
        {
            unsigned int found = 0u;
            answer = EMBED_CALL(swept, PhysicsCfg, .boxes = rigid->boxes, .scratch = rigid->boxes_spare,
                                .count = s_boxes.moving_count, .fixed = s_boxes.box, .fixed_count = s_boxes.fixed_count,
                                .pairs_out = rigid->pairs, .room = PHYSICS_RIGID_CONTACTS, .pairs_count_out = &found,
                                .place = &place);
            for (unsigned int at = 0u; at < found; at += 1u)
            {
                rigid_pair_taken(rigid, s_boxes.moving[rigid->pairs[at].one], others[rigid->pairs[at].other]);
            }
        }
    }
    (void)EMBED_CALL(memor.sort, MemoriaCfg, .dst = s_pairs.pair, .scratch = s_pairs.spare, .count = s_pairs.count,
                     .bytes = EMBED_SIZEOF(RigidPair), .order = rigid_pair_order);
}

// the contact that the step before kept with the key of `pair`, EMBED_NULL for none
static const PhysicsRigidKept *rigid_kept_found(const PhysicsRigid *rigid, const RigidPair *pair)
{
    unsigned int low = 0u;
    unsigned int high = rigid->kept;
    while (low < high)
    {
        const unsigned int middle = low + ((high - low) / 2u);
        const PhysicsRigidKept *const kept = &rigid->kept_contact[middle];
        const int order = rigid_key_order(kept->serial_one, kept->serial_other, kept->pieces, pair);
        if (order == 0)
        {
            return kept;
        }
        low = (order < 0) ? (middle + 1u) : low;
        high = (order < 0) ? high : middle;
    }
    return EMBED_NULL;
}

// `value` kept at the most of 32 bits
static embed_i32 rigid_word(embed_i64 value)
{
    // the value is 0 or more, and it is kept inside the most of 32 bits with a sign
    return (embed_i32)((value < PHYSICS_WORD_MOST) ? value : PHYSICS_WORD_MOST);
}

// The mix of two values of the materials in 16.16, each 0 or more. The mode of the greater priority holds. With one
// priority, the greater code of the two modes does
static embed_i32 rigid_mixed(embed_i32 one, embed_i32 other, const unsigned int *modes, const embed_i32 *priorities)
{
    const unsigned int greater = (modes[0] > modes[1]) ? modes[0] : modes[1];
    const unsigned int first = (priorities[0] > priorities[1]) ? modes[0] : modes[1];
    const embed_i32 least = (one < other) ? one : other;
    const embed_i32 most = (one > other) ? one : other;
    // each answer but the product lies between two values of 32 bits
    switch ((priorities[0] == priorities[1]) ? greater : first)
    {
    case PHYSICS_MIX_AVERAGE:
        return (embed_i32)(((embed_i64)one + (embed_i64)other) / 2);
    case PHYSICS_MIX_MEAN:
        return (embed_i32)arith_root_whole((embed_u64)one * (embed_u64)other);
    case PHYSICS_MIX_MULTIPLY:
        return rigid_word(((embed_i64)one * (embed_i64)other) / PHYSICS_ONE);
    case PHYSICS_MIX_MINIMUM:
        return least;
    default:
        return most;
    }
}

// The numbers of the two materials into `contact`. The roll takes the greater resistance times the greater radius of
// the two hulls. The tangent speed is the sum of the two. Box2D has the same two rules
static void rigid_materials_mixed(PhysicsRigidContact *contact, const PhysicsSurface *one, const PhysicsSurface *other,
                                  embed_i32 radius)
{
    const unsigned int friction_modes[2] = {one->friction_mix, other->friction_mix};
    const unsigned int bounciness_modes[2] = {one->bounciness_mix, other->bounciness_mix};
    const embed_i32 friction_priorities[2] = {one->friction_priority, other->friction_priority};
    const embed_i32 bounciness_priorities[2] = {one->bounciness_priority, other->bounciness_priority};
    const embed_i64 resistance =
        (one->rolling_resistance > other->rolling_resistance) ? one->rolling_resistance : other->rolling_resistance;
    contact->friction = rigid_mixed(one->friction, other->friction, friction_modes, friction_priorities);
    contact->bounciness = rigid_mixed(one->bounciness, other->bounciness, bounciness_modes, bounciness_priorities);
    contact->rolling = rigid_word((resistance * radius) / PHYSICS_ONE);
    // a tangent speed is inside 16383 pixels for each step, and thus the sum of two fits 32 bits
    contact->tangent_speed = one->tangent_speed + other->tangent_speed;
}

// The unit `normal` from the segment `edge` to `body` at the ends of the segment. `ghost` holds the points before its
// start and after its end, and `ghosts` the bits of those that are there.
//
// The line of the segments is a surface. Where it bends away from the body at an end, the ways out of the two
// segments bound a turn. A unit inside that turn stays, and a unit past it belongs to the next segment. Where it is
// level or bends toward the body, a unit that leans past the end turns to the way out of the segment. The answer is 0
// where the contact belongs to the next segment, else 1
static unsigned int rigid_seam_passed(const PhysicsHull *edge, const PhysicsHull *ghost, unsigned int ghosts,
                                      const PhysicsHull *body, embed_i64 *normal)
{
    const embed_i64 across = (embed_i64)edge->x[1] - (embed_i64)edge->x[0];
    const embed_i64 down = (embed_i64)edge->y[1] - (embed_i64)edge->y[0];
    embed_i64 unit[2];
    (void)physics_unit(across, down, unit);
    const embed_i64 lean =
        physics_scaled(normal[0], unit[0], PHYSICS_FINE_SHIFT) + physics_scaled(normal[1], unit[1], PHYSICS_FINE_SHIFT);
    const unsigned int end = (lean > 0) ? 1u : 0u;
    if ((lean == 0) || ((ghosts & ((end != 0u) ? RIGID_GHOST_END : RIGID_GHOST_START)) == 0u))
    {
        return 1u;
    }
    embed_i64 middle_x = 0;
    embed_i64 middle_y = 0;
    for (unsigned int point = 0u; point < body->count; point += 1u)
    {
        middle_x += (embed_i64)body->x[point] - (embed_i64)edge->x[0];
        middle_y += (embed_i64)body->y[point] - (embed_i64)edge->y[0];
    }
    // the way out of the segment is its way turned a quarter on, to the side of the middle of the body
    const embed_i64 side =
        physics_scaled(middle_y, unit[0], PHYSICS_FINE_SHIFT) - physics_scaled(middle_x, unit[1], PHYSICS_FINE_SHIFT);
    const embed_i64 sign = (side < 0) ? -1 : 1;
    // the next segment goes the way of this one, from the ghost point before it or to the one after it
    const embed_i64 way = (end != 0u) ? 1 : -1;
    embed_i64 next[2];
    (void)physics_unit(way * ((embed_i64)ghost->x[end] - (embed_i64)edge->x[end]),
                       way * ((embed_i64)ghost->y[end] - (embed_i64)edge->y[end]), next);
    // the sine of the turn from this segment to the next one, above 0 where the surface bends away from the body
    const embed_i64 bend =
        -sign * way *
        (physics_scaled(unit[0], next[1], PHYSICS_FINE_SHIFT) - physics_scaled(unit[1], next[0], PHYSICS_FINE_SHIFT));
    if (bend > 0)
    {
        // the unit leans past the way out of the next segment where it goes along that segment, away from this one
        const embed_i64 past = way * (physics_scaled(normal[0], next[0], PHYSICS_FINE_SHIFT) +
                                      physics_scaled(normal[1], next[1], PHYSICS_FINE_SHIFT));
        return (unsigned int)(past <= 0);
    }
    normal[0] = -sign * unit[1];
    normal[1] = sign * unit[0];
    return 1u;
}

unsigned int rigid_piece_seams(const PhysicsRigid *rigid, unsigned int row, const PhysicsPiece *piece,
                               const PhysicsHull *hull, const PhysicsHull *body, embed_i32 x, embed_i32 y,
                               embed_i64 *normal)
{
    if ((piece->ghosts == 0u) || (hull->count != 2u))
    {
        return 1u;
    }
    const PhysicsHull points = {
        .x = {piece->ghost[0][0], piece->ghost[1][0]}, .y = {piece->ghost[0][1], piece->ghost[1][1]}, .count = 2u};
    PhysicsHull ghost;
    rigid_hull_placed(rigid, row, &points, x, y, &ghost);
    return rigid_seam_passed(hull, &ghost, piece->ghosts, body, normal);
}

// the point `at` of `manifold` into `contact`, with the impulses that `kept` has for its feature. `x`, `y` is the way
// from the center of the first body to that of the second
static void rigid_point_made(const PhysicsRigid *rigid, PhysicsRigidContact *contact, const PhysicsManifold *manifold,
                             unsigned int at, embed_i32 x, embed_i32 y, const PhysicsRigidKept *kept)
{
    const PhysicsContactPoint *const from = &manifold->point[at];
    PhysicsRigidPoint point = {.separation = from->separation, .feature = from->feature};
    embed_i64 place[2];
    embed_i64 other_place[2];
    rigid_turned_back(rigid, contact->one, from->x, from->y, place);
    rigid_turned_back(rigid, contact->other, (embed_i64)from->x - x, (embed_i64)from->y - y, other_place);
    // a place of a contact lies on both bodies, and thus it fits 32 bits from each center
    point.one_x = (embed_i32)place[0];
    point.one_y = (embed_i32)place[1];
    point.other_x = (embed_i32)other_place[0];
    point.other_y = (embed_i32)other_place[1];
    for (unsigned int before = 0u; (kept != EMBED_NULL) && (before < kept->count); before += 1u)
    {
        const int same = kept->feature[before] == point.feature;
        point.normal = same ? kept->normal[before] : point.normal;
        point.tangent = same ? kept->tangent[before] : point.tangent;
    }
    contact->point[at] = point;
}

// the bits of the sides that take no force, by the layers that each side sends to and receives from
static unsigned int rigid_sides_free(const PhysicsSurface *one, const PhysicsSurface *other)
{
    const unsigned int takes = (other->send_layers >> one->layer) & (one->receive_layers >> other->layer) & 1u;
    const unsigned int other_takes = (one->send_layers >> other->layer) & (other->receive_layers >> one->layer) & 1u;
    return ((takes != 0u) ? 0u : PHYSICS_CONTACT_ONE_FREE) | ((other_takes != 0u) ? 0u : PHYSICS_CONTACT_OTHER_FREE);
}

unsigned int rigid_stops(const PhysicsRigid *rigid, RigidBoxed box, RigidBoxed other_box)
{
    const PhysicsSurface *const surface = &rigid->surfaces[rigid_piece(rigid, box.row, box.piece)->surface];
    const PhysicsSurface *const other = &rigid->surfaces[rigid_piece(rigid, other_box.row, other_box.piece)->surface];
    const unsigned int free = rigid_sides_free(surface, other) & PHYSICS_CONTACT_ONE_FREE;
    return (unsigned int)((rigid_filtered(rigid, box.row, other_box.row, surface, other) != 0u) &&
                          ((surface->trigger | other->trigger) == 0u) && (free == 0u));
}

// the contact of this step with the key of `pair`, EMBED_NULL for none
static const PhysicsRigidContact *rigid_contact_found(const PhysicsRigid *rigid, const RigidPair *pair)
{
    unsigned int low = 0u;
    unsigned int high = rigid->contacts;
    while (low < high)
    {
        const unsigned int middle = low + ((high - low) / 2u);
        const PhysicsRigidContact *const contact = &rigid->contact[middle];
        const int order = rigid_key_order(contact->serial_one, contact->serial_other, contact->pieces, pair);
        if (order == 0)
        {
            return contact;
        }
        low = (order < 0) ? (middle + 1u) : low;
        high = (order < 0) ? high : middle;
    }
    return EMBED_NULL;
}

unsigned int rigid_lets_pass(PhysicsRigid *rigid, RigidBoxed box, RigidBoxed other_box, const embed_i64 *normal)
{
    const RigidPair pair = rigid_pair_of(rigid, box, other_box);
    const PhysicsRigidContact *const found = rigid_contact_found(rigid, &pair);
    if ((found != EMBED_NULL) && ((found->state & PHYSICS_CONTACT_PASSES) != 0u))
    {
        return 1u;
    }
    const PhysicsSurface *const surface = &rigid->surfaces[rigid_piece(rigid, box.row, box.piece)->surface];
    const PhysicsSurface *const other = &rigid->surfaces[rigid_piece(rigid, other_box.row, other_box.piece)->surface];
    // the unit of a contact goes from its first body to its second one
    const PhysicsRigidContact contact = {
        .one = box.row, .other = other_box.row, .normal_x = -normal[0], .normal_y = -normal[1]};
    return rigid_contact_passes(rigid, &contact, surface, other);
}

// The contact of `pair` into the table of the step, where its hulls are inside the margin. Where no body of the pair is
// awake, the contact that the step before kept stays, and a pair with none gets none
static void rigid_contact_made(PhysicsRigid *rigid, const RigidPair *pair)
{
    const PhysicsPiece *const piece = rigid_piece(rigid, pair->one, pair->piece_one);
    const PhysicsPiece *const other_piece = rigid_piece(rigid, pair->other, pair->piece_other);
    const PhysicsSurface *const surface = &rigid->surfaces[piece->surface];
    const PhysicsSurface *const other_surface = &rigid->surfaces[other_piece->surface];
    const embed_i32 x = rigid_way(rigid->x[pair->other], rigid->x[pair->one]);
    const embed_i32 y = rigid_way(rigid->y[pair->other], rigid->y[pair->one]);
    const PhysicsRigidKept *const kept = rigid_kept_found(rigid, pair);
    const int still = (rigid_active(rigid, pair->one) | rigid_active(rigid, pair->other)) == 0u;
    PhysicsHull hull;
    PhysicsHull other_hull;
    PhysicsManifold manifold;
    if (still && (kept == EMBED_NULL))
    {
        return;
    }
    rigid_hull_placed(rigid, pair->one, &piece->hull, 0, 0, &hull);
    rigid_hull_placed(rigid, pair->other, &other_piece->hull, x, y, &other_hull);
    if ((EMBED_CALL(physics_contact.touched, PhysicsContactCfg, .one = &hull, .other = &other_hull,
                    .margin = PHYSICS_CONTACT_MARGIN, .manifold_out = &manifold) == 0u) &&
        !still)
    {
        return;
    }
    embed_i64 normal[2] = {manifold.normal_x, manifold.normal_y};
    embed_i64 back[2] = {-normal[0], -normal[1]};
    const unsigned int stays = rigid_piece_seams(rigid, pair->one, piece, &hull, &other_hull, 0, 0, normal) &
                               rigid_piece_seams(rigid, pair->other, other_piece, &other_hull, &hull, x, y, back);
    if ((stays == 0u) && !still)
    {
        return;
    }
    // two edges give no contact, and thus one of the two units at most has a turn of its own
    const int turned = other_piece->ghosts != 0u;
    const unsigned int touched = (kept != EMBED_NULL) ? (kept->state & PHYSICS_CONTACT_TOUCHES) : 0u;
    PhysicsRigidContact *const contact = &rigid->contact[rigid->contacts];
    // each pair is in the table once, and thus the contacts stay inside their bound
    rigid->contacts += 1u;
    *contact = (PhysicsRigidContact){.serial_one = pair->serial_one,
                                     .serial_other = pair->serial_other,
                                     .pieces = pair->pieces,
                                     .state = ((surface->trigger | other_surface->trigger) != 0u)
                                                  ? PHYSICS_CONTACT_TRIGGER
                                                  : ((touched != 0u) ? 0u : PHYSICS_CONTACT_HIT),
                                     .one = pair->one,
                                     .other = pair->other,
                                     .piece_one = pair->piece_one + rigid->piece_first[pair->one],
                                     .piece_other = pair->piece_other + rigid->piece_first[pair->other],
                                     .normal_x = turned ? -back[0] : normal[0],
                                     .normal_y = turned ? -back[1] : normal[1]};
    contact->state |= rigid_sides_free(surface, other_surface);
    rigid_materials_mixed(contact, surface, other_surface,
                          (hull.radius > other_hull.radius) ? hull.radius : other_hull.radius);
    rigid_contact_sides(rigid, contact, surface, pair->one);
    rigid_contact_sides(rigid, contact, other_surface, pair->other);
    unsigned int overlaps = 0u;
    for (unsigned int at = 0u; at < manifold.count; at += 1u)
    {
        contact->state |= (manifold.point[at].separation <= 0) ? PHYSICS_CONTACT_TOUCHES : 0u;
        overlaps |= (unsigned int)(manifold.point[at].separation < 0);
        rigid_point_made(rigid, contact, &manifold, at, x, y, kept);
    }
    // a contact that sleeps keeps its state, but for the hit, which lasts for one step
    contact->state = still ? (kept->state & ~PHYSICS_CONTACT_HIT) : contact->state;
    // a trigger has its state alone
    contact->count = ((contact->state & PHYSICS_CONTACT_TRIGGER) != 0u) ? 0u : manifold.count;
    // a contact that passes goes on until the two part, and thus a body that slows inside a platform falls out again
    const unsigned int passed = (kept != EMBED_NULL) ? (kept->state & PHYSICS_CONTACT_PASSES) : 0u;
    if ((contact->count != 0u) && !still &&
        (((passed != 0u) && (overlaps != 0u)) || (rigid_contact_passes(rigid, contact, surface, other_surface) != 0u)))
    {
        rigid_contact_passed(contact);
    }
}

void rigid_contacts_made(PhysicsRigid *rigid)
{
    rigid_boxed(rigid);
    rigid_swept(rigid);
    rigid->contacts = 0u;
    for (unsigned int at = 0u; at < s_pairs.count; at += 1u)
    {
        rigid_contact_made(rigid, &s_pairs.pair[at]);
    }
    if (rigid->effectors != EMBED_NULL)
    {
        rigid_contacts_grouped(rigid);
    }
}
