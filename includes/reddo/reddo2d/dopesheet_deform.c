// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// dopesheet_deform.c: a deform key of a mesh, a path, a `boundingbox` or a clip put among the keys of a take. Spine
// keys a change of its vertices in animate mode thus. A linked mesh with keys of its own has the numbers of its
// parent.
//
// Each offset is the new number less the number of the setup pose. A vertex with weights
// gives an offset for x and y of each weight.
//
// The key gives the run of offsets from the first offset that is not 0 to the last. `offset` names the place of the
// first of them, as the JSON of Spine names it. A key with no offset but 0 gives no `vertices`. Each line of
// `vertices` ends at a place that DOPESHEET_DEFORM_LINE divides. A path thus gives a knot on each line
#include "cellularum_laboro/cellularum_laboro.h"
#include "dopesheet_internal.h"

// the round of an offset: two places after the point, as the block of a path keeps a place
#define DOPESHEET_DEFORM_ROUND 100.0
// the places on a line of `vertices`: x and y of the three vertices of a knot of a path
#define DOPESHEET_DEFORM_LINE 6u

// the offset `value` at its round, with no sign of a rounded 0
static double dopesheet_deform_rounded(double value)
{
    const double away = (value < 0.0) ? -0.5 : 0.5;
    // an offset of a vertex is far inside a long long at its round
    return ((double)(long long)((value * DOPESHEET_DEFORM_ROUND) + away) / DOPESHEET_DEFORM_ROUND) + 0.0;
}

// the attachment whose numbers the put changes: the parent of a linked mesh, else the attachment of the put
static const Reddo2dAttachment *dopesheet_deform_source(const Reddo2dDopesheetCfg *args)
{
    const Reddo2dAttachment *const attachment = &args->skeleton_read->attachments[args->attachment];
    return (attachment->type == REDDO2D_ATTACHMENT_LINKEDMESH) ? &args->skeleton_read->attachments[attachment->parent]
                                                               : attachment;
}

// The walk of the offsets of the put. It holds the first place and the last place whose offset is not 0, and the
// line of `vertices` that the write fills. The write is EMBED_NULL for the walk that finds the run
typedef struct
{
    unsigned int first;
    unsigned int last;
    VerbaLinea *out;
    unsigned int lines;
} DopesheetDeformWalk;

// The offset at the place `place`, from the number at `number` of the put and of its setup pose. The walk that finds
// the run keeps its ends. The walk that writes puts each offset of the run, with a new line of `vertices` where one
// begins
static void dopesheet_deform_visited(const Reddo2dDopesheetCfg *args, const float *setup, unsigned int place,
                                     unsigned int number, DopesheetDeformWalk *walk)
{
    const double offset = dopesheet_deform_rounded((double)args->numbers_read[number] - (double)setup[number]);
    if (walk->out == EMBED_NULL)
    {
        walk->first = ((offset != 0.0) && (walk->first == REDDO2D_NONE)) ? place : walk->first;
        walk->last = (offset != 0.0) ? place : walk->last;
        return;
    }
    if ((place < walk->first) || (place > walk->last))
    {
        return;
    }
    const int begins = (place == walk->first) || ((place % DOPESHEET_DEFORM_LINE) == 0u);
    if (begins)
    {
        mmgr_line_put(walk->out, (place == walk->first) ? "vertices " : "\nvertices ");
        walk->lines += 1u;
    }
    else
    {
        mmgr_line_ch(walk->out, ' ');
    }
    mmgr_line_general(walk->out, offset, 15u, 0u, EMBED_FALSE);
}

// Each offset of the attachment of the put visited in the order of its places. A vertex with no weights gives x and y.
// A vertex with weights gives x and y of each of its weights
static void dopesheet_deform_walked(const Reddo2dDopesheetCfg *args, DopesheetDeformWalk *walk)
{
    const Reddo2dAttachment *const attachment = dopesheet_deform_source(args);
    const float *const setup = &args->skeleton_read->numbers[attachment->first_number];
    if (attachment->weighted == 0u)
    {
        for (unsigned int place = 0u; place < (2u * attachment->vertices); place += 1u)
        {
            dopesheet_deform_visited(args, setup, place, place, walk);
        }
        return;
    }
    unsigned int read = 0u;
    unsigned int weight = 0u;
    for (unsigned int vertex = 0u; vertex < attachment->vertices; vertex += 1u)
    {
        // the count of the bones of a vertex is a whole number that the read keeps from 1 to 7
        const unsigned int bones = (unsigned int)setup[read];
        read += 1u;
        for (unsigned int each = 0u; each < bones; each += 1u)
        {
            dopesheet_deform_visited(args, setup, 2u * weight, read, walk);
            dopesheet_deform_visited(args, setup, (2u * weight) + 1u, read + 1u, walk);
            read += 3u;
            weight += 1u;
        }
    }
}

// whether the key `key` is a deform key of the attachment of the put on its `slot`
static int dopesheet_deform_hit(const Reddo2dDopesheetCfg *args, const Reddo2dKey *key)
{
    const unsigned int target = (REDDO2D_SKELETON_SLOT << 24u) | args->slot;
    const Reddo2dAttachment *const attachment = &args->skeleton_read->attachments[args->attachment];
    return (key->target == target) && (key->timeline == REDDO2D_TIMELINE_DEFORM) && (key->skin == attachment->skin) &&
           EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = key->name, .other = attachment->name,
                      .cap = REDDO2D_CHAIN_BYTES);
}

// the statement of the deform key of the put, with its lines of `vertices`. It names its skin where that is not
// `default`
static int dopesheet_deform_put(const Reddo2dDopesheetCfg *args, VerbaLinea *out, unsigned int *lines)
{
    const Reddo2dSkeleton *const skeleton = args->skeleton_read;
    DopesheetDeformWalk walk = {REDDO2D_NONE, REDDO2D_NONE, EMBED_NULL, 0u};
    dopesheet_deform_walked(args, &walk);
    statement_name_put(out, skeleton->slots[args->slot].name);
    mmgr_line_put(out, ".deform(");
    statement_name_put(out, skeleton->attachments[args->attachment].name);
    const char *const skin = skeleton->skins[skeleton->attachments[args->attachment].skin].name;
    if (!EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = skin, .other = "default", .cap = REDDO2D_CHAIN_BYTES))
    {
        mmgr_line_put(out, " skin ");
        statement_name_put(out, skin);
    }
    if ((walk.first != REDDO2D_NONE) && (walk.first != 0u))
    {
        mmgr_line_put(out, " offset ");
        mmgr_line_decimal(out, walk.first, 1u);
    }
    mmgr_line_put(out, ")\n");
    walk.out = out;
    if (walk.first != REDDO2D_NONE)
    {
        dopesheet_deform_walked(args, &walk);
        mmgr_line_ch(out, '\n');
    }
    *lines = 1u + walk.lines;
    return mmgr_line_ok(out) ? 1 : 0;
}

// The group of the deform timeline of the put. It is the place of the first key of that timeline in the animation. A
// timeline with no key yet gets a group past each place of a key and each group of a bone
static unsigned int dopesheet_deform_group(const Reddo2dDopesheetCfg *args)
{
    const Reddo2dSkeleton *const skeleton = args->skeleton_read;
    const Reddo2dAnimation *const animation = &skeleton->animations[args->animation];
    unsigned int group = REDDO2D_KEY_GROUPS + (REDDO2D_BONES * REDDO2D_TOOLS) + args->slot;
    for (unsigned int key = animation->keys; key > 0u; key -= 1u)
    {
        const unsigned int place = animation->first_key + key - 1u;
        group = dopesheet_deform_hit(args, &skeleton->keys[place]) ? place : group;
    }
    return group;
}

int reddo2d_dopesheet_deformed(const Reddo2dDopesheetCfg *args)
{
    const Reddo2dSkeleton *const skeleton = args->skeleton_read;
    const int fits = (args->slot < skeleton->count.slots) && (args->attachment < skeleton->count.attachments) &&
                     (args->numbers_read != EMBED_NULL) && (skeleton->fps > 0.0);
    const unsigned int type = fits ? dopesheet_deform_source(args)->type : REDDO2D_NONE;
    if ((type != REDDO2D_ATTACHMENT_PATH) && (type != REDDO2D_ATTACHMENT_MESH) &&
        (type != REDDO2D_ATTACHMENT_BOUNDINGBOX) && (type != REDDO2D_ATTACHMENT_CLIPPING))
    {
        return 0;
    }
    Reddo2dDopesheetEntry *const entry =
        dopesheet_key_placed(args, dopesheet_deform_hit, dopesheet_deform_put, REDDO2D_TIMELINE_DEFORM);
    if (entry == EMBED_NULL)
    {
        return 0;
    }
    entry->group = dopesheet_deform_group(args);
    // a deform key has one curve, from 0 at its time to 1 at the next key
    entry->curves = 1u;
    entry->values[0] = 0.0f;
    return 1;
}
