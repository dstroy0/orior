// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// skeleton_resolve.c: the names of the first walk of a skeleton found in its sorted names. A bone, a `slot` and an
// attachment each find their parent through the longest front of their chain that names a thing of the right kind. A
// link and a target find the thing of their whole name. Then each value that a record leaves out takes the default of
// Spine. A bone takes from its parent through its matrix alone, as its `inherit` gives it
#include "cellularum_laboro/cellularum_laboro.h"
#include "memoria_operor/memoria_operor.h"
#include "skeleton_internal.h"

// the blanks that end a word of a link
static const char s_blanks[] = " \t\r\n";

// The values that `given` leaves out, from the rules of their record. Each takes the value that its row names, or its
// default. A row names a value before its own, which is whole by then
static void skeleton_values_filled(double *value, unsigned int given, const SkeletonRules *ruled, unsigned int count)
{
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        const unsigned int from = ruled->taken[at];
        const double left_out = (from == at) ? ruled->defaults[at] : value[from];
        value[at] = ((given & (1u << at)) != 0u) ? value[at] : left_out;
    }
}

// the place of the thing of the terminated `name` in the scopes of the bits `scopes`, REDDO2D_NONE where none has it
static unsigned int skeleton_place(const Reddo2dSkeleton *skeleton, const char *name, unsigned int scopes)
{
    return EMBED_CALL(reddo2d_skeleton.found, Reddo2dSkeletonCfg, .skeleton_read = skeleton, .name = name,
                      .scopes = scopes);
}

unsigned int skeleton_front(const Reddo2dSkeleton *skeleton, const char *name, unsigned int kind, unsigned int *cut_out)
{
    char front[REDDO2D_CHAIN_BYTES];
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = front, .src = name, .bytes = REDDO2D_CHAIN_BYTES);
    // a name is below REDDO2D_CHAIN_BYTES bytes
    unsigned int length =
        (unsigned int)EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = front, .cap = REDDO2D_CHAIN_BYTES);
    const char *dot = EMBED_CALL(cellul.chr_last, CatenaFinitaCfg, .src = front, .cap = length, .byte = '.');
    while (dot != EMBED_NULL)
    {
        // the dot lies inside the name, and the bytes from it to the end become 0
        length = (unsigned int)(dot - front);
        EMBED_CALL(memor.set, MemoriaCfg, .dst = front + length, .val = 0, .bytes = REDDO2D_CHAIN_BYTES - length);
        const unsigned int place = skeleton_place(skeleton, front, REDDO2D_SCOPE_BIT(REDDO2D_SCOPE_CHAIN));
        if ((place != REDDO2D_NONE) && (REDDO2D_SKELETON_KIND(place) == kind))
        {
            *cut_out = length;
            return place;
        }
        dot = EMBED_CALL(cellul.chr_last, CatenaFinitaCfg, .src = front, .cap = length, .byte = '.');
    }
    return REDDO2D_NONE;
}

// The links from `first`, `count` of them, each a place of a word in the text, found as the places of the things that
// they name. A thing must be of a kind of the bits of `kinds`. A link of a skin has the row of its key in its top bits.
// A key other than `bones` is the kind of a constraint. The answer is REDDO2D_READ, REDDO2D_TEXT_LONG, or
// REDDO2D_NAME_UNKNOWN
static unsigned int skeleton_links_found(Reddo2dSkeleton *skeleton, const char *text, unsigned int first,
                                         unsigned int count, unsigned int kinds)
{
    for (unsigned int at = first; at < (first + count); at += 1u)
    {
        const unsigned int row = skeleton->links[at] >> STATEMENT_LINK_BITS;
        const char *const word = text + (skeleton->links[at] & STATEMENT_LINK_PLACE);
        const char *const key = (row != 0u) ? skeleton_rules(SKELETON_RULES_SKIN)->keys[row].word : "";
        // the word of a key is below REDDO2D_CHAIN_BYTES bytes
        const unsigned int key_bytes =
            (unsigned int)EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = key, .cap = REDDO2D_CHAIN_BYTES);
        const unsigned int kind = skeleton_constraint_kind((StatementWord){.text = key, .length = key_bytes});
        const unsigned int scope = (kind != REDDO2D_NONE) ? REDDO2D_SCOPE_CONSTRAINT(kind) : REDDO2D_SCOPE_CHAIN;
        // A word of a list is never the first of the text. One in quotes starts after its quote and ends at the next
        const char *const ends = (word[-1] == '"') ? "\"" : s_blanks;
        // a word lies in its line, which is below REDDO2D_STATEMENT bytes
        const unsigned int length = (unsigned int)EMBED_CALL(cellul.span_not, CatenaFinitaCfg, .src = word,
                                                             .cap = REDDO2D_STATEMENT, .other = ends);
        char name[REDDO2D_CHAIN_BYTES];
        if (statement_name_set(name, (StatementWord){.text = word, .length = length}) != REDDO2D_READ)
        {
            return REDDO2D_TEXT_LONG;
        }
        const unsigned int place = skeleton_place(skeleton, name, REDDO2D_SCOPE_BIT(scope));
        if ((place == REDDO2D_NONE) || ((kinds & (1u << REDDO2D_SKELETON_KIND(place))) == 0u))
        {
            return REDDO2D_NAME_UNKNOWN;
        }
        skeleton->links[at] = place;
    }
    return REDDO2D_READ;
}

// Each bone with its parent and the values that it leaves out. The answer is REDDO2D_READ, or REDDO2D_NAME_UNKNOWN at
// the line in `line_out` for a bone that comes before its parent
static unsigned int skeleton_bones_resolved(Reddo2dSkeleton *skeleton, unsigned int *line_out)
{
    for (unsigned int at = 0u; at < skeleton->count.bones; at += 1u)
    {
        Reddo2dBone *const bone = &skeleton->bones[at];
        unsigned int cut = 0u;
        const unsigned int place = skeleton_front(skeleton, bone->name, REDDO2D_SKELETON_BONE, &cut);
        bone->parent = (place == REDDO2D_NONE) ? REDDO2D_NONE : REDDO2D_SKELETON_INDEX(place);
        if ((bone->parent != REDDO2D_NONE) && (bone->parent >= at))
        {
            *line_out = bone->line;
            return REDDO2D_NAME_UNKNOWN;
        }
        skeleton_values_filled(bone->value, bone->given, skeleton_rules(SKELETON_RULES_BONE), REDDO2D_BONE_VALUES);
    }
    return REDDO2D_READ;
}

// Each constraint with its bones, its target and the values that it leaves out. The answer is REDDO2D_READ, or a
// refusal at the line in `line_out`
static unsigned int skeleton_constraints_resolved(Reddo2dSkeleton *skeleton, const char *text, unsigned int *line_out)
{
    for (unsigned int at = 0u; at < skeleton->count.constraints; at += 1u)
    {
        Reddo2dConstraint *const constraint = &skeleton->constraints[at];
        *line_out = constraint->line;
        const unsigned int kind = constraint->kind;
        const int slider = kind == REDDO2D_CONSTRAINT_SLIDER;
        // a slider has one bone at most, and each other kind has a bone at least
        const int bones_fit = (slider || (constraint->links != 0u)) && (!slider || (constraint->links <= 1u)) &&
                              ((kind != REDDO2D_CONSTRAINT_IK) || (constraint->links <= 2u)) &&
                              ((kind != REDDO2D_CONSTRAINT_PHYSICS) || (constraint->links == 1u));
        const int target_fits = (kind == REDDO2D_CONSTRAINT_PHYSICS) == (constraint->target_name[0] == '\0');
        if (!bones_fit || !target_fits)
        {
            return REDDO2D_WORD_COUNT;
        }
        unsigned int answer = skeleton_links_found(skeleton, text, constraint->first_link, constraint->links,
                                                   1u << REDDO2D_SKELETON_BONE);
        const unsigned int aimed = slider ? REDDO2D_SKELETON_ANIMATION : REDDO2D_SKELETON_BONE;
        const unsigned int target_kind = (kind == REDDO2D_CONSTRAINT_PATH) ? REDDO2D_SKELETON_SLOT : aimed;
        constraint->target =
            (kind == REDDO2D_CONSTRAINT_PHYSICS)
                ? REDDO2D_NONE
                : skeleton_place(skeleton, constraint->target_name,
                                 REDDO2D_SCOPE_BIT(slider ? REDDO2D_SCOPE_ANIMATION : REDDO2D_SCOPE_CHAIN));
        if ((answer == REDDO2D_READ) && (kind != REDDO2D_CONSTRAINT_PHYSICS) &&
            ((constraint->target == REDDO2D_NONE) || (REDDO2D_SKELETON_KIND(constraint->target) != target_kind)))
        {
            answer = REDDO2D_NAME_UNKNOWN;
        }
        if (answer != REDDO2D_READ)
        {
            return answer;
        }
        skeleton_values_filled(constraint->value, constraint->given, skeleton_rules(SKELETON_RULES_IK + kind),
                               REDDO2D_CONSTRAINT_VALUES);
        // `uniform` of an ik is the scale of y of a text with no `scaleY`
        const int scaled = (constraint->given & (1u << REDDO2D_IK_SCALE_Y)) != 0u;
        if ((kind == REDDO2D_CONSTRAINT_IK) && !scaled)
        {
            constraint->value[REDDO2D_IK_SCALE_Y] =
                (constraint->value[REDDO2D_IK_UNIFORM] != 0.0) ? (double)REDDO2D_SCALE_UNIFORM : 0.0;
        }
    }
    return REDDO2D_READ;
}

// whether `value` is a whole number from 0 to below `bound`
static int skeleton_whole_below(double value, unsigned int bound)
{
    return (value >= 0.0) && (value < (double)bound) && (value == (double)(unsigned int)value);
}

// The bones of the weights of `attachment` found, and those of its lines of `bind`. The answer is REDDO2D_READ, or a
// refusal:
// - REDDO2D_NAME_UNKNOWN or REDDO2D_TEXT_LONG for the name of a bone
// - REDDO2D_WORD_COUNT for a `bind` with vertices that have no weights
// - REDDO2D_TWICE for two lines of `bind` with one bone
static unsigned int skeleton_bones_found(Reddo2dSkeleton *skeleton, const char *text,
                                         const Reddo2dAttachment *attachment)
{
    const unsigned int kinds = 1u << REDDO2D_SKELETON_BONE;
    if ((attachment->binds != 0u) && (attachment->weighted == 0u))
    {
        return REDDO2D_WORD_COUNT;
    }
    unsigned int answer = skeleton_links_found(skeleton, text, attachment->first_link, attachment->links, kinds);
    answer = (answer == REDDO2D_READ)
                 ? skeleton_links_found(skeleton, text, attachment->first_bind_link, attachment->binds, kinds)
                 : answer;
    const unsigned int *const bone = &skeleton->links[attachment->first_bind_link];
    for (unsigned int at = 1u; (answer == REDDO2D_READ) && (at < attachment->binds); at += 1u)
    {
        for (unsigned int other = 0u; other < at; other += 1u)
        {
            answer = (bone[other] == bone[at]) ? REDDO2D_TWICE : answer;
        }
    }
    return answer;
}

// The lists of a mesh checked against its vertices, and the bones of its weights found. A mesh has 3 vertices at least,
// two UVs for each, and triangles of three places below the count of its vertices. Each edge is two such places. Its
// hull holds no more than its vertices. The answer is REDDO2D_READ, or a refusal
static unsigned int skeleton_mesh_resolved(Reddo2dSkeleton *skeleton, const char *text, Reddo2dAttachment *attachment)
{
    if (attachment->weighted == 0u)
    {
        attachment->vertices = ((attachment->numbers % 2u) == 0u) ? (attachment->numbers / 2u) : 0u;
    }
    if ((attachment->vertices < 3u) || (attachment->uvs != (2u * attachment->vertices)) ||
        (attachment->triangles < 3u) || ((attachment->triangles % 3u) != 0u) || ((attachment->edges % 2u) != 0u))
    {
        return REDDO2D_WORD_COUNT;
    }
    for (unsigned int at = 0u; at < attachment->triangles; at += 1u)
    {
        // a float widens to a double with no loss
        if (!skeleton_whole_below((double)skeleton->numbers[attachment->first_triangle + at], attachment->vertices))
        {
            return REDDO2D_RANGE;
        }
    }
    for (unsigned int at = 0u; at < attachment->edges; at += 1u)
    {
        // a float widens to a double with no loss
        if (!skeleton_whole_below((double)skeleton->numbers[attachment->first_edge + at], attachment->vertices))
        {
            return REDDO2D_RANGE;
        }
    }
    if (!skeleton_whole_below(attachment->value[REDDO2D_ATTACHMENT_HULL], attachment->vertices + 1u))
    {
        return REDDO2D_RANGE;
    }
    return skeleton_bones_found(skeleton, text, attachment);
}

// The vertices of a path checked, and the bones of its weights found. A path is three vertices for each knot: the
// handle before the knot, the knot, and the handle after it. It has two knots at least, and REDDO2D_PATH_VERTICES at
// most. It gives a length for each knot, or none where its speed is constant. The answer is REDDO2D_READ, or a refusal
static unsigned int skeleton_path_resolved(Reddo2dSkeleton *skeleton, const char *text, Reddo2dAttachment *attachment)
{
    if (attachment->weighted == 0u)
    {
        attachment->vertices = ((attachment->numbers % 2u) == 0u) ? (attachment->numbers / 2u) : 0u;
    }
    const unsigned int knots = attachment->vertices / 3u;
    const int constant = attachment->value[REDDO2D_ATTACHMENT_CONSTANT_SPEED] != 0.0;
    if ((attachment->vertices < 6u) || ((attachment->vertices % 3u) != 0u) ||
        ((attachment->lengths != knots) && ((attachment->lengths != 0u) || !constant)))
    {
        return REDDO2D_WORD_COUNT;
    }
    if (attachment->vertices > REDDO2D_PATH_VERTICES)
    {
        return REDDO2D_RANGE;
    }
    return skeleton_bones_found(skeleton, text, attachment);
}

// The vertices of a `boundingbox` or of a clip checked, three at least, and the bones of its weights found. The answer
// is REDDO2D_READ, or a refusal
static unsigned int skeleton_polygon_resolved(Reddo2dSkeleton *skeleton, const char *text,
                                              Reddo2dAttachment *attachment)
{
    if (attachment->weighted == 0u)
    {
        attachment->vertices = ((attachment->numbers % 2u) == 0u) ? (attachment->numbers / 2u) : 0u;
    }
    if (attachment->vertices < 3u)
    {
        return REDDO2D_WORD_COUNT;
    }
    return skeleton_bones_found(skeleton, text, attachment);
}

// 1 where `number` is a whole number from `low` to `high`
static int skeleton_whole(double number, double low, double high)
{
    // the bounds come first, and a number inside them lies inside a long long
    return (number >= low) && (number <= high) && (number == (double)(long long)number);
}

// The sequence of `attachment` checked. The answer is REDDO2D_READ, or one of these refusals:
// - REDDO2D_WORD_COUNT for a key of a sequence with no `count`, or for a sequence of a region that draws shapes
// - REDDO2D_RANGE for a number past its bound, or for a setup frame past the images
static unsigned int skeleton_sequence_checked(const Reddo2dAttachment *attachment)
{
    const unsigned int count = 1u << REDDO2D_ATTACHMENT_SEQUENCE_COUNT;
    const unsigned int others = (1u << REDDO2D_ATTACHMENT_SEQUENCE_START) | (1u << REDDO2D_ATTACHMENT_SEQUENCE_DIGITS) |
                                (1u << REDDO2D_ATTACHMENT_SEQUENCE_SETUP);
    const double *const value = attachment->value;
    if ((attachment->given & (count | others)) == 0u)
    {
        return REDDO2D_READ;
    }
    if (((attachment->given & count) == 0u) || (attachment->shapes != 0u))
    {
        return REDDO2D_WORD_COUNT;
    }
    const double images = value[REDDO2D_ATTACHMENT_SEQUENCE_COUNT];
    const int whole = skeleton_whole(images, 1.0, (double)REDDO2D_SEQUENCE_IMAGES) &&
                      skeleton_whole(value[REDDO2D_ATTACHMENT_SEQUENCE_START], 0.0, (double)REDDO2D_SEQUENCE_START) &&
                      skeleton_whole(value[REDDO2D_ATTACHMENT_SEQUENCE_DIGITS], 0.0, (double)REDDO2D_SEQUENCE_DIGITS) &&
                      skeleton_whole(value[REDDO2D_ATTACHMENT_SEQUENCE_SETUP], 0.0, images - 1.0);
    return whole ? REDDO2D_READ : REDDO2D_RANGE;
}

unsigned int skeleton_attachment_headed(const Reddo2dSkeleton *skeleton, Reddo2dAttachment *attachment)
{
    unsigned int cut = 0u;
    const unsigned int place = skeleton_front(skeleton, attachment->name, REDDO2D_SKELETON_SLOT, &cut);
    if (place == REDDO2D_NONE)
    {
        return REDDO2D_NAME_UNKNOWN;
    }
    attachment->slot = REDDO2D_SKELETON_INDEX(place);
    // the name in the `slot` is the rest of the chain after the dot, which the bytes after it fill with 0
    EMBED_CALL(memor.move_down, MemoriaCfg, .dst = attachment->name, .src = attachment->name + cut + 1u,
               .bytes = REDDO2D_CHAIN_BYTES - cut - 1u);
    EMBED_CALL(memor.set, MemoriaCfg, .dst = attachment->name + REDDO2D_CHAIN_BYTES - cut - 1u, .val = 0,
               .bytes = cut + 1u);
    attachment->end_slot = REDDO2D_NONE;
    if ((attachment->type == REDDO2D_ATTACHMENT_CLIPPING) && (attachment->path[0] != '\0'))
    {
        const unsigned int end = skeleton_place(skeleton, attachment->path, REDDO2D_SCOPE_BIT(REDDO2D_SCOPE_CHAIN));
        if ((end == REDDO2D_NONE) || (REDDO2D_SKELETON_KIND(end) != REDDO2D_SKELETON_SLOT))
        {
            return REDDO2D_NAME_UNKNOWN;
        }
        attachment->end_slot = REDDO2D_SKELETON_INDEX(end);
    }
    const int imaged = (attachment->type == REDDO2D_ATTACHMENT_REGION) ||
                       (attachment->type == REDDO2D_ATTACHMENT_MESH) ||
                       (attachment->type == REDDO2D_ATTACHMENT_LINKEDMESH);
    if (imaged && (attachment->path[0] == '\0'))
    {
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = attachment->path, .src = attachment->name,
                   .bytes = REDDO2D_CHAIN_BYTES);
    }
    skeleton_values_filled(attachment->value, attachment->given, skeleton_rules(SKELETON_RULES_ATTACHMENT),
                           REDDO2D_ATTACHMENT_VALUES);
    // An attachment that gives no color takes the color of its type in Spine, and the editor draws it in that
    // color. A placeholder has no rules of its own
    const int colored = (attachment->given & (1u << REDDO2D_ATTACHMENT_COLOR)) != 0u;
    if (!colored && (attachment->type != REDDO2D_ATTACHMENT_PLACEHOLDER))
    {
        attachment->value[REDDO2D_ATTACHMENT_COLOR] =
            skeleton_rules(SKELETON_RULES_REGION + attachment->type)->defaults[REDDO2D_ATTACHMENT_COLOR];
    }
    return skeleton_sequence_checked(attachment);
}

// The lists of the body of an attachment checked by its type. The answer is REDDO2D_READ, or a refusal
static unsigned int skeleton_attachment_bodied(Reddo2dSkeleton *skeleton, const char *text,
                                               Reddo2dAttachment *attachment)
{
    // a `boundingbox`, a clip or a path with no body has no vertices, as New of Spine makes one
    const int empty = (attachment->numbers == 0u) && (attachment->lengths == 0u) && (attachment->links == 0u) &&
                      (attachment->binds == 0u);
    if (attachment->type == REDDO2D_ATTACHMENT_MESH)
    {
        return skeleton_mesh_resolved(skeleton, text, attachment);
    }
    if (empty)
    {
        return REDDO2D_READ;
    }
    if (attachment->type == REDDO2D_ATTACHMENT_PATH)
    {
        return skeleton_path_resolved(skeleton, text, attachment);
    }
    const int polygon =
        (attachment->type == REDDO2D_ATTACHMENT_BOUNDINGBOX) || (attachment->type == REDDO2D_ATTACHMENT_CLIPPING);
    return polygon ? skeleton_polygon_resolved(skeleton, text, attachment) : REDDO2D_READ;
}

unsigned int skeleton_attachments_resolved(Reddo2dSkeleton *skeleton, const char *text, unsigned int *line_out)
{
    unsigned int answer = REDDO2D_READ;
    for (unsigned int at = 0u; (answer == REDDO2D_READ) && (at < skeleton->count.attachments); at += 1u)
    {
        Reddo2dAttachment *const attachment = &skeleton->attachments[at];
        *line_out = attachment->line;
        answer = skeleton_attachment_headed(skeleton, attachment);
        answer = (answer == REDDO2D_READ) ? skeleton_attachment_bodied(skeleton, text, attachment) : answer;
    }
    return answer;
}

// The name at the place `at` of the text `text` into `name`, or `fallback` where the attachment gives none. The answer
// is REDDO2D_READ, or REDDO2D_TEXT_LONG
static unsigned int skeleton_text_named(const char *text, const unsigned int *at, const char *fallback, char *name)
{
    if (at[1] != 0u)
    {
        return statement_name_set(name, (StatementWord){.text = text + at[0], .length = at[1]});
    }
    // the fallback is a short word of this file
    return statement_name_set(
        name, (StatementWord){.text = fallback,
                              .length = (unsigned int)EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = fallback,
                                                                 .cap = REDDO2D_CHAIN_BYTES)});
}

unsigned int skeleton_deforms_resolved(const Reddo2dSkeleton *skeleton, unsigned int *line_out)
{
    for (unsigned int at = 0u; at < skeleton->count.keys; at += 1u)
    {
        const Reddo2dKey *const key = &skeleton->keys[at];
        if (!REDDO2D_TIMELINE_ATTACHED(key->timeline))
        {
            continue;
        }
        *line_out = key->line;
        const unsigned int found =
            EMBED_CALL(reddo2d_skeleton.attachment, Reddo2dSkeletonCfg, .skeleton_read = skeleton, .name = key->name,
                       .skin = key->skin, .slot = REDDO2D_SKELETON_INDEX(key->target));
        if (key->timeline == REDDO2D_TIMELINE_SEQUENCE)
        {
            const unsigned int given = (found == REDDO2D_NONE) ? 0u : skeleton->attachments[found].given;
            if ((given & (1u << REDDO2D_ATTACHMENT_SEQUENCE_COUNT)) == 0u)
            {
                return REDDO2D_NAME_UNKNOWN;
            }
            continue;
        }
        const unsigned int type = (found == REDDO2D_NONE) ? REDDO2D_NONE : skeleton->attachments[found].type;
        if ((type != REDDO2D_ATTACHMENT_MESH) && (type != REDDO2D_ATTACHMENT_LINKEDMESH) &&
            (type != REDDO2D_ATTACHMENT_PATH) && (type != REDDO2D_ATTACHMENT_BOUNDINGBOX) &&
            (type != REDDO2D_ATTACHMENT_CLIPPING))
        {
            return REDDO2D_NAME_UNKNOWN;
        }
        const Reddo2dAttachment *const mesh = (type == REDDO2D_ATTACHMENT_LINKEDMESH)
                                                  ? &skeleton->attachments[skeleton->attachments[found].parent]
                                                  : &skeleton->attachments[found];
        // a mesh with weights moves x and y of each weight, and one without moves x and y of each vertex
        const unsigned int values = (mesh->weighted != 0u) ? (2u * mesh->links) : mesh->numbers;
        if ((key->value[REDDO2D_DEFORM_OFFSET] + key->value[REDDO2D_DEFORM_COUNT]) > (double)values)
        {
            return REDDO2D_RANGE;
        }
    }
    return REDDO2D_READ;
}

unsigned int skeleton_linked_resolved(Reddo2dSkeleton *skeleton, const char *text, unsigned int *line_out)
{
    for (unsigned int at = 0u; at < skeleton->count.attachments; at += 1u)
    {
        Reddo2dAttachment *const attachment = &skeleton->attachments[at];
        if (attachment->type != REDDO2D_ATTACHMENT_LINKEDMESH)
        {
            continue;
        }
        *line_out = attachment->line;
        if (attachment->text[1] == 0u)
        {
            return REDDO2D_WORD_COUNT;
        }
        char parent[REDDO2D_CHAIN_BYTES];
        char skin[REDDO2D_CHAIN_BYTES];
        char slot[REDDO2D_CHAIN_BYTES];
        unsigned int answer = skeleton_text_named(text, &attachment->text[2u * REDDO2D_LINKED_PARENT], "", parent);
        answer = (answer == REDDO2D_READ)
                     ? skeleton_text_named(text, &attachment->text[2u * REDDO2D_LINKED_SLOT], "", slot)
                     : answer;
        answer = (answer == REDDO2D_READ)
                     ? skeleton_text_named(text, &attachment->text[2u * REDDO2D_LINKED_SKIN], "default", skin)
                     : answer;
        if (answer != REDDO2D_READ)
        {
            return answer;
        }
        const unsigned int place = skeleton_place(skeleton, skin, REDDO2D_SCOPE_BIT(REDDO2D_SCOPE_SKIN));
        // a linked mesh that names no `slot` has its parent in its own one
        const int apart = slot[0] != '\0';
        const unsigned int home = apart ? skeleton_place(skeleton, slot, REDDO2D_SCOPE_BIT(REDDO2D_SCOPE_CHAIN))
                                        : REDDO2D_SKELETON_PLACE(REDDO2D_SKELETON_SLOT, attachment->slot);
        if ((home == REDDO2D_NONE) || (REDDO2D_SKELETON_KIND(home) != REDDO2D_SKELETON_SLOT))
        {
            return REDDO2D_NAME_UNKNOWN;
        }
        skeleton->across |= apart ? 1u : 0u;
        const unsigned int found =
            ((place == REDDO2D_NONE) || (REDDO2D_SKELETON_KIND(place) != REDDO2D_SKELETON_SKIN))
                ? REDDO2D_NONE
                : EMBED_CALL(reddo2d_skeleton.attachment, Reddo2dSkeletonCfg, .skeleton_read = skeleton, .name = parent,
                             .skin = REDDO2D_SKELETON_INDEX(place), .slot = REDDO2D_SKELETON_INDEX(home));
        if ((found == REDDO2D_NONE) || (skeleton->attachments[found].type != REDDO2D_ATTACHMENT_MESH))
        {
            return REDDO2D_NAME_UNKNOWN;
        }
        attachment->parent = found;
    }
    return REDDO2D_READ;
}

// Each `slot` with its bone and the values that it leaves out. The answer is REDDO2D_READ, or REDDO2D_NAME_UNKNOWN at
// the line in `line_out`
static unsigned int skeleton_slots_resolved(Reddo2dSkeleton *skeleton, unsigned int *line_out)
{
    unsigned int answer = REDDO2D_READ;
    for (unsigned int at = 0u; (answer == REDDO2D_READ) && (at < skeleton->count.slots); at += 1u)
    {
        Reddo2dSlot *const slot = &skeleton->slots[at];
        unsigned int cut = 0u;
        const unsigned int place = skeleton_front(skeleton, slot->name, REDDO2D_SKELETON_BONE, &cut);
        *line_out = slot->line;
        answer = (place == REDDO2D_NONE) ? REDDO2D_NAME_UNKNOWN : REDDO2D_READ;
        slot->bone = REDDO2D_SKELETON_INDEX(place);
        skeleton_values_filled(slot->value, slot->given, skeleton_rules(SKELETON_RULES_SLOT), REDDO2D_SLOT_VALUES);
    }
    return answer;
}

unsigned int skeleton_parents_resolved(Reddo2dSkeleton *skeleton, unsigned int *line_out)
{
    const unsigned int answer = skeleton_bones_resolved(skeleton, line_out);
    return (answer == REDDO2D_READ) ? skeleton_slots_resolved(skeleton, line_out) : answer;
}

unsigned int skeleton_run_resolved(Reddo2dSkeleton *skeleton, const char *text)
{
    unsigned int line = 0u;
    for (unsigned int at = 0u; at < skeleton->count.bones; at += 1u)
    {
        Reddo2dBone *const bone = &skeleton->bones[at];
        unsigned int cut = 0u;
        const unsigned int place = skeleton_front(skeleton, bone->name, REDDO2D_SKELETON_BONE, &cut);
        bone->parent = (place == REDDO2D_NONE) ? REDDO2D_NONE : REDDO2D_SKELETON_INDEX(place);
        skeleton_values_filled(bone->value, bone->given, skeleton_rules(SKELETON_RULES_BONE), REDDO2D_BONE_VALUES);
    }
    const unsigned int answer = skeleton_slots_resolved(skeleton, &line);
    return (answer == REDDO2D_READ) ? skeleton_constraints_resolved(skeleton, text, &line) : answer;
}

unsigned int skeleton_skins_resolved(Reddo2dSkeleton *skeleton, const char *text, unsigned int *line_out)
{
    unsigned int answer = REDDO2D_READ;
    for (unsigned int at = 0u; (answer == REDDO2D_READ) && (at < skeleton->count.skins); at += 1u)
    {
        const Reddo2dSkin *const skin = &skeleton->skins[at];
        *line_out = skin->line;
        answer = skeleton_links_found(skeleton, text, skin->first_link, skin->links,
                                      (1u << REDDO2D_SKELETON_BONE) | (1u << REDDO2D_SKELETON_CONSTRAINT));
    }
    return answer;
}

unsigned int skeleton_resolved(Reddo2dSkeleton *skeleton, const char *text, unsigned int *line_out)
{
    unsigned int answer = skeleton_bones_resolved(skeleton, line_out);
    answer = (answer == REDDO2D_READ) ? skeleton_slots_resolved(skeleton, line_out) : answer;
    answer = (answer == REDDO2D_READ) ? skeleton_constraints_resolved(skeleton, text, line_out) : answer;
    answer = (answer == REDDO2D_READ) ? skeleton_skins_resolved(skeleton, text, line_out) : answer;
    return (answer == REDDO2D_READ) ? skeleton_attachments_resolved(skeleton, text, line_out) : answer;
}
