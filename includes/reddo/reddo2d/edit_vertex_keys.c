// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// edit_vertex_keys.c: the block of an attachment written anew with its deform keys, for a mesh, a path, a `boundingbox`
// and a clip.
//
// The change is one run of the text, from the first of these lines to the last, as that of Set Parent is
// (edit_parent.c). The text between them stays. A linked mesh stands on the vertices of its parent. Thus the deform
// keys of its own go with those of the parent.
//
// A key of an attachment whose vertices are all new goes. Each other key takes the offsets of the new vertices, and an
// edit that keeps each vertex leaves the keys as they are.
//
// A vertex without weights takes the shares of the offsets of its sources. The offsets of a vertex with weights lie on
// the axes of its bones. Thus they go into the world of the setup pose for the shares, and back onto each bone
#include "edit_mesh_internal.h"

#include "memoria_operor/memoria_operor.h"

// the offsets on one line of a key
#define CARRY_LINE_OFFSETS 8u
// the offsets of the vertices of an attachment: x and y for each vertex, or for each weight
#define CARRY_OFFSETS (2u * REDDO2D_EDIT_WEIGHTS)
_Static_assert(REDDO2D_EDIT_WEIGHTS >= REDDO2D_EDIT_VERTICES, "the offsets have room for a vertex with no weights");

// a line of the change, and the place of its deform key, REDDO2D_NONE for the attachment
typedef struct
{
    unsigned int line;
    unsigned int key;
} CarryChange;

// The offset of a vertex of `set` in the world, from its offsets at `own` on the bones of its weights. Its numbers
// start at `number`, and its weights at `weight`
static void carry_offset_world(const Reddo2dEditCfg *args, const Reddo2dEditVertices *set, unsigned int number,
                               unsigned int weight, const float *own, double *world)
{
    const unsigned int bones = (edit_vertex_size(set, number) - 1u) / 3u;
    world[0] = 0.0;
    world[1] = 0.0;
    for (unsigned int each = 0u; each < bones; each += 1u)
    {
        const Reddo2dPoseBone *const bone = &args->pose_read->bones[set->bone[weight + each]];
        const double share = (double)set->number[number + 3u + (3u * each)];
        const double x = (double)own[2u * each];
        const double y = (double)own[(2u * each) + 1u];
        world[0] += (((double)bone->a * x) + ((double)bone->b * y)) * share;
        world[1] += (((double)bone->c * x) + ((double)bone->d * y)) * share;
    }
}

// The offsets `old` of the old vertices as the offsets `made` of the new vertices. The answer is their count
static unsigned int carry_offsets(const Reddo2dEditCfg *args, const EditKeysRun *run, const float *old, float *made)
{
    const Reddo2dEditVertices *const from = run->from;
    const Reddo2dEditVertices *const to = run->to;
    const int weighted = from->weighted != 0u;
    unsigned int numbers[REDDO2D_EDIT_VERTICES];
    unsigned int weights[REDDO2D_EDIT_VERTICES];
    edit_vertices_walked(from, numbers, weights);
    unsigned int number = 0u;
    unsigned int weight = 0u;
    unsigned int count = 0u;
    for (unsigned int vertex = 0u; vertex < to->vertices; vertex += 1u)
    {
        const Reddo2dEditShare *const share = &run->shares[vertex];
        const unsigned int size = edit_vertex_size(to, number);
        const unsigned int pairs = weighted ? ((size - 1u) / 3u) : 1u;
        const int whole = share->share[0] == 1.0f;
        double sum[2] = {0.0, 0.0};
        for (unsigned int each = 0u; each < REDDO2D_EDIT_SOURCES; each += 1u)
        {
            const unsigned int source = share->source[each];
            const float *const own = &old[2u * (weighted ? weights[source] : source)];
            double world[2] = {(double)own[0], (double)own[1]};
            if (weighted)
            {
                carry_offset_world(args, from, numbers[source], weights[source], own, world);
            }
            sum[0] += world[0] * (double)share->share[each];
            sum[1] += world[1] * (double)share->share[each];
        }
        for (unsigned int pair = 0u; pair < pairs; pair += 1u)
        {
            float place[2] = {0.0f, 0.0f};
            if (weighted && !whole)
            {
                edit_mesh_turned_back(&args->pose_read->bones[to->bone[weight + pair]], sum, place);
            }
            // a kept vertex keeps its offsets as the text gives them, and an offset is far inside a float
            const float *const own = &old[2u * (weighted ? (weights[share->source[0]] + pair) : 0u)];
            made[count] = weighted ? (whole ? own[0] : place[0]) : (float)sum[0];
            made[count + 1u] = weighted ? (whole ? own[1] : place[1]) : (float)sum[1];
            count += 2u;
        }
        number += size;
        weight += weighted ? pairs : 0u;
    }
    return count;
}

// 1 where `offset` rounds to 0 in the text
static int carry_offset_still(float offset)
{
    return (offset < (float)(0.5 / EDIT_PLACE)) && (offset > (float)(-0.5 / EDIT_PLACE));
}

// The deform key `key` at the byte `at` onto `out`, with the offsets of the new vertices. The offsets that are 0 at its
// start and at its end stay out. The answer is the count of its lines
static unsigned int carry_key_put(const Reddo2dEditCfg *args, const EditKeysRun *run, unsigned int at,
                                  const Reddo2dKey *key)
{
    float old[CARRY_OFFSETS];
    float made[CARRY_OFFSETS];
    VerbaLinea *const out = args->out;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = old, .val = 0, .bytes = sizeof(old));
    // the read keeps the places and the count whole and inside the offsets of the attachment
    const unsigned int offset = (unsigned int)key->value[REDDO2D_DEFORM_OFFSET];
    const unsigned int first = (unsigned int)key->value[REDDO2D_DEFORM_FIRST];
    const unsigned int given = (unsigned int)key->value[REDDO2D_DEFORM_COUNT];
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = &old[offset], .src = &args->skeleton_read->numbers[first],
               .bytes = given * sizeof(float));
    unsigned int end = carry_offsets(args, run, old, made);
    while ((end != 0u) && carry_offset_still(made[end - 1u]))
    {
        end -= 1u;
    }
    unsigned int start = 0u;
    while ((start < end) && carry_offset_still(made[start]))
    {
        start += 1u;
    }
    const StatementLine line = statement_line(args->text, args->length, at);
    const char *const front = args->text + at;
    const char *const open = EMBED_CALL(cellul.chr, CatenaFinitaCfg, .src = line.text, .cap = line.length, .byte = '(');
    const char *const close =
        EMBED_CALL(cellul.chr_last, CatenaFinitaCfg, .src = line.text, .cap = line.length, .byte = ')');
    if ((open == NULL) || (close == NULL))
    {
        return 0u;
    }
    (void)mmgr_line_put_n(out, front, (size_t)(open - front) + 1u);
    statement_name_put(out, key->name);
    const char *const skin = args->skeleton_read->skins[key->skin].name;
    // a key with no skin is a key of the skin `default`
    if (!EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = skin, .other = "default", .cap = REDDO2D_CHAIN_BYTES))
    {
        mmgr_line_put(out, " skin ");
        statement_name_put(out, skin);
    }
    if ((start < end) && (start != 0u))
    {
        mmgr_line_put(out, " offset ");
        mmgr_line_decimal(out, start, 1u);
    }
    (void)mmgr_line_put_n(out, close, (size_t)((line.text + line.length) - close));
    for (unsigned int number = start; number < end; number += 1u)
    {
        if (((number - start) % CARRY_LINE_OFFSETS) == 0u)
        {
            mmgr_line_put(out, "\nvertices");
        }
        edit_number_put(out, made[number], EDIT_PLACE);
    }
    mmgr_line_ch(out, '\n');
    return 1u + (((end - start) + (CARRY_LINE_OFFSETS - 1u)) / CARRY_LINE_OFFSETS);
}

static int carry_change_order(const void *left, const void *right)
{
    const unsigned int one = ((const CarryChange *)left)->line;
    const unsigned int other = ((const CarryChange *)right)->line;
    return (one < other) ? -1 : ((one > other) ? 1 : 0);
}

// The changes into `changes` where it is not NULL. They are the attachment, then each deform key on its vertices where
// `keyed` is 1. The `count` places at `holders` are those of the attachment and of its linked meshes. The answer is
// the count of the changes
static unsigned int carry_changes_put(const Reddo2dEditCfg *args, int keyed, const unsigned int *holders,
                                      unsigned int count, CarryChange *changes)
{
    const Reddo2dSkeleton *const skeleton = args->skeleton_read;
    unsigned int put = 1u;
    if (changes != NULL)
    {
        changes[0] = (CarryChange){skeleton->attachments[args->attachment].line, REDDO2D_NONE};
    }
    for (unsigned int at = 0u; keyed && (at < skeleton->count.keys); at += 1u)
    {
        int held = 0;
        for (unsigned int each = 0u; !held && (each < count); each += 1u)
        {
            held = edit_key_deforms(&skeleton->keys[at], &skeleton->attachments[holders[each]]);
        }
        if (held && (changes != NULL))
        {
            changes[put] = (CarryChange){skeleton->keys[at].line, at};
        }
        put += held ? 1u : 0u;
    }
    return put;
}

// The run of the text from the first of the `count` sorted changes to the last onto `out`
static void carry_walked(const Reddo2dEditCfg *args, const EditKeysRun *run, const CarryChange *changes,
                         unsigned int count)
{
    unsigned int at = edit_mesh_line_at(args, changes[0].line);
    unsigned int number = changes[0].line;
    unsigned int put = at;
    unsigned int gone = 0u;
    args->places_out[0] = number;
    for (unsigned int each = 0u; each < count; each += 1u)
    {
        const CarryChange change = changes[each];
        while ((number < change.line) && (at < args->length))
        {
            const StatementLine passed = statement_line(args->text, args->length, at);
            at = edit_text_next(args, &passed);
            number += 1u;
        }
        edit_text_put(args, put, at);
        unsigned int lines = 1u;
        const unsigned int start = at;
        if (change.key == REDDO2D_NONE)
        {
            // the keys before the attachment move its line by the lines that they lose
            *args->lines_out = number - gone;
            at = edit_attachment_end(args, start, &lines);
            run->block(args, run->context, start);
        }
        else
        {
            at = edit_key_end(args, start, &lines);
            const unsigned int kept =
                (run->shares == NULL) ? 0u : carry_key_put(args, run, start, &args->skeleton_read->keys[change.key]);
            // a key that gains lines wraps the count below 0, and the line of the attachment wraps it back
            gone += lines - kept;
        }
        put = at;
        number += lines;
    }
    args->places_out[1] = (at < args->length) ? number : 0u;
}

// 1 where the edit keeps each old vertex at its place in the tables
static int carry_kept(const EditKeysRun *run)
{
    int kept = (run->shares != NULL) && (run->to->vertices == run->from->vertices);
    for (unsigned int vertex = 0u; kept && (vertex < run->to->vertices); vertex += 1u)
    {
        kept = (run->shares[vertex].source[0] == vertex) && (run->shares[vertex].share[0] == 1.0f);
    }
    return kept;
}

int edit_keys_run_put(const Reddo2dEditCfg *args, const EditKeysRun *run)
{
    const Reddo2dSkeleton *const skeleton = args->skeleton_read;
    // the attachment, and then each linked mesh that stands on its vertices
    unsigned int holders[REDDO2D_ATTACHMENTS + 1u];
    unsigned int held = 1u;
    holders[0] = args->attachment;
    for (unsigned int at = 0u; at < skeleton->count.attachments; at += 1u)
    {
        const Reddo2dAttachment *const one = &skeleton->attachments[at];
        holders[held] = at;
        held += ((one->type == REDDO2D_ATTACHMENT_LINKEDMESH) && (one->parent == args->attachment)) ? 1u : 0u;
    }
    const int keyed = !carry_kept(run);
    const unsigned int count = carry_changes_put(args, keyed, holders, held, NULL);
    CarryChange *const changes = (CarryChange *)g_platform_guard->temporary_buf_alloc(
        (unsigned long long)count * sizeof(CarryChange), args->owner);
    if (changes == NULL)
    {
        return 0;
    }
    (void)carry_changes_put(args, keyed, holders, held, changes);
    const int sorted =
        statement_sorted(changes, count, sizeof(CarryChange), carry_change_order, args->owner) != REDDO2D_NONE;
    if (sorted)
    {
        carry_walked(args, run, changes, count);
    }
    g_platform_guard->buf_release(changes, args->owner);
    return sorted && (mmgr_line_ok(args->out) != EMBED_FALSE);
}

// the block of the path or of the polygon at the byte `at` onto `out`, with the vertices of the change
static void carry_vertices_block(const Reddo2dEditCfg *args, const void *context, unsigned int at)
{
    (void)context;
    (void)at;
    Reddo2dEditCfg block = *args;
    unsigned int lines = 0u;
    block.line = args->skeleton_read->attachments[args->attachment].line;
    block.lines_out = &lines;
    // the read took the attachment, and so its body has its `end`. A full `out` stays full, and the run refuses it
    (void)reddo2d_edit_vertices_written(&block);
    mmgr_line_ch(args->out, '\n');
}

int reddo2d_edit_vertices_carried(const Reddo2dEditCfg *args)
{
    const int weighs = args->vertices_read->weighted == args->vertices_from_read->weighted;
    if ((args->attachment >= args->skeleton_read->count.attachments) || ((args->shares_read != NULL) && !weighs))
    {
        return 0;
    }
    const EditKeysRun run = {.from = args->vertices_from_read,
                             .to = args->vertices_read,
                             .shares = args->shares_read,
                             .block = carry_vertices_block};
    return edit_keys_run_put(args, &run);
}
