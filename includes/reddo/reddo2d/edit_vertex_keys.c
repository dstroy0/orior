// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// edit_vertex_keys.c: the block of an attachment written anew with its deform keys, for a mesh, a path, a `boundingbox`
// and a clip.
//
// The change is one run of the text, from the first of these lines to the last, as that of Set Parent is
// (edit_parent.c). The text between them stays. A linked mesh stands on the vertices of its parent. Thus the deform
// keys of its own go with those of the parent.
//
// A key of an attachment whose vertices are all new goes. In each other key a vertex keeps its offsets, and a new
// vertex has none, as in Spine. An edit that keeps each vertex leaves the keys as they are.
// The offsets of a vertex with weights lie on the axes of its bones, and those of another vertex on the bone of the
// `slot`. Where an edit gives a vertex other bones, its offsets go into the world of the setup pose, and back onto each
// new bone
#include "edit_mesh_internal.h"
#include "skeleton_internal.h"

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

// the bone of the `slot` of `set` in the setup pose
static const Reddo2dPoseBone *carry_slot_bone(const Reddo2dEditCfg *args, const Reddo2dEditVertices *set)
{
    return &args->pose_read->bones[args->skeleton_read->slots[set->slot].bone];
}

// The offset of a vertex of `set` in the world, from its offsets at `own` on the bones of its weights, or on the bone
// of the `slot`. Its numbers start at `number`, and its weights at `weight`
static void carry_offset_world(const Reddo2dEditCfg *args, const Reddo2dEditVertices *set, unsigned int number,
                               unsigned int weight, const float *own, double *world)
{
    const unsigned int bones = (set->weighted != 0u) ? ((edit_vertex_size(set, number) - 1u) / 3u) : 0u;
    const Reddo2dPoseBone *const alone = carry_slot_bone(args, set);
    const double still = (set->weighted != 0u) ? 0.0 : 1.0;
    world[0] = (((double)alone->a * (double)own[0]) + ((double)alone->b * (double)own[1])) * still;
    world[1] = (((double)alone->c * (double)own[0]) + ((double)alone->d * (double)own[1])) * still;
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

// 1 where the vertex whose weights start at `now` in `to` has the bones of the one whose weights start at `was` in
// `from`, `pairs` of them
static int carry_bones_same(const EditKeysRun *run, unsigned int was, unsigned int now, unsigned int pairs)
{
    return EMBED_CALL(memor.cmp, MemoriaCfg, .src = &run->from->bone[was], .other = &run->to->bone[now],
                      .bytes = (embed_word)pairs * EMBED_SIZEOF(unsigned int)) == 0;
}

// The offsets `old` of the old vertices as the offsets `made` of the new vertices, which start at 0. The answer is
// their count
static unsigned int carry_offsets(const Reddo2dEditCfg *args, const EditKeysRun *run, const float *old, float *made)
{
    const Reddo2dEditVertices *const from = run->from;
    const Reddo2dEditVertices *const to = run->to;
    const int weighted = to->weighted != 0u;
    const int weighed = from->weighted != 0u;
    const Reddo2dPoseBone *const alone = carry_slot_bone(args, to);
    unsigned int numbers[REDDO2D_EDIT_VERTICES];
    unsigned int weights[REDDO2D_EDIT_VERTICES];
    edit_vertices_walked(from, numbers, weights);
    unsigned int number = 0u;
    // the place of the vertex in the offsets, by two: the count of the vertices or of the weights before it
    unsigned int place = 0u;
    for (unsigned int vertex = 0u; vertex < to->vertices; vertex += 1u)
    {
        const unsigned int size = edit_vertex_size(to, number);
        const unsigned int pairs = weighted ? ((size - 1u) / 3u) : 1u;
        const unsigned int source = run->sources[vertex];
        const int kept = source != REDDO2D_NONE;
        const unsigned int was = kept ? (weighed ? weights[source] : source) : 0u;
        const int same = (!weighted && !weighed) ||
                         (weighted && weighed && kept && (edit_vertex_size(from, numbers[source]) == size) &&
                          carry_bones_same(run, was, place, pairs));
        if (kept && same)
        {
            EMBED_CALL(memor.cpy, MemoriaCfg, .dst = &made[2u * place], .src = &old[2u * was],
                       .bytes = 2u * (embed_word)pairs * EMBED_SIZEOF(float));
        }
        double world[2] = {0.0, 0.0};
        if (kept && !same)
        {
            carry_offset_world(args, from, numbers[source], was, &old[2u * was], world);
        }
        for (unsigned int pair = 0u; kept && !same && (pair < pairs); pair += 1u)
        {
            const Reddo2dPoseBone *const bone = weighted ? &args->pose_read->bones[to->bone[place + pair]] : alone;
            edit_mesh_turned_back(bone, world, &made[2u * (place + pair)]);
        }
        number += size;
        place += pairs;
    }
    return 2u * place;
}

// 1 where `offset` rounds to 0 in the text
static int carry_offset_still(float offset)
{
    return (offset < (float)(0.5 / EDIT_PLACE)) && (offset > (float)(-0.5 / EDIT_PLACE));
}

// The deform key `key` at the byte `at` onto `out`, with the offsets of the new vertices. The offsets that are 0 at its
// start and at its end stay out. The answer is the count of its lines
unsigned int edit_key_carried(const Reddo2dEditCfg *args, const EditKeysRun *run, unsigned int at,
                              const Reddo2dKey *key)
{
    float old[CARRY_OFFSETS];
    float made[CARRY_OFFSETS];
    VerbaLinea *const out = args->out;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = old, .val = 0, .bytes = EMBED_SIZEOF(old));
    EMBED_CALL(memor.set, MemoriaCfg, .dst = made, .val = 0, .bytes = EMBED_SIZEOF(made));
    // the read keeps the places and the count whole and inside the offsets of the attachment
    const unsigned int offset = (unsigned int)key->value[REDDO2D_DEFORM_OFFSET];
    const unsigned int first = (unsigned int)key->value[REDDO2D_DEFORM_FIRST];
    const unsigned int given = (unsigned int)key->value[REDDO2D_DEFORM_COUNT];
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = &old[offset], .src = &args->skeleton_read->numbers[first],
               .bytes = given * EMBED_SIZEOF(float));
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
    const char *const open = skeleton_key_bracket(line);
    const char *const close =
        EMBED_CALL(cellul.chr_last, CatenaFinitaCfg, .src = line.text, .cap = line.length, .byte = ')');
    if ((open == EMBED_NULL) || (close == EMBED_NULL))
    {
        return 0u;
    }
    (void)mmgr_line_put_n(out, front, (embed_word)(open - front) + 1u);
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
    (void)mmgr_line_put_n(out, close, (embed_word)((line.text + line.length) - close));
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

// The changes into `changes` where it is not EMBED_NULL. They are the attachment, then each deform key on its vertices
// where `keyed` is 1. The `count` places at `holders` are those of the attachment and of its linked meshes. The answer
// is the count of the changes
static unsigned int carry_changes_put(const Reddo2dEditCfg *args, int keyed, const unsigned int *holders,
                                      unsigned int count, CarryChange *changes)
{
    const Reddo2dSkeleton *const skeleton = args->skeleton_read;
    unsigned int put = 1u;
    if (changes != EMBED_NULL)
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
        if (held && (changes != EMBED_NULL))
        {
            changes[put] = (CarryChange){skeleton->keys[at].line, at};
        }
        put += held ? 1u : 0u;
    }
    return put;
}

// The change `change` at the byte `at` of the text of `args` onto `out`. The byte after its lines is the answer, and
// `lines` takes their count. `gone` counts the lines that the keys lose
static unsigned int carry_change_put(const Reddo2dEditCfg *args, const EditKeysRun *run, CarryChange change,
                                     unsigned int at, unsigned int *lines, unsigned int *gone)
{
    if (change.key == REDDO2D_NONE)
    {
        const unsigned int end = edit_attachment_end(args, at, lines);
        // the keys before the attachment move its line by the lines that they lose
        *args->lines_out = change.line - *gone;
        run->block(args, run->context, at);
        return end;
    }
    const unsigned int end = edit_key_end(args, at, lines);
    const unsigned int kept =
        (run->sources == EMBED_NULL) ? 0u : edit_key_carried(args, run, at, &args->skeleton_read->keys[change.key]);
    // a key that gains lines wraps the count below 0, and the line of the attachment wraps it back
    *gone += *lines - kept;
    return end;
}

// The `count` sorted changes onto `out`, each one a piece. With no spans, the run goes from the first of them to the
// last, with the text between them. Else each change has its lines in its span. 1, or 0 with no room for a piece
static int carry_walked(const Reddo2dEditCfg *args, const EditKeysRun *run, const CarryChange *changes,
                        unsigned int count, const TreeSpans *spans)
{
    Reddo2dEditCfg own = *args;
    unsigned int at = (spans == EMBED_NULL) ? edit_mesh_line_at(args, changes[0].line) : 0u;
    unsigned int number = changes[0].line;
    unsigned int put = at;
    unsigned int gone = 0u;
    int fits = 1;
    args->places_out[0] = number;
    for (unsigned int each = 0u; each < count; each += 1u)
    {
        const CarryChange change = changes[each];
        if (spans != EMBED_NULL)
        {
            own.text = spans->text;
            own.length = spans->span[each].end;
            at = spans->span[each].at;
            number = change.line;
        }
        while ((number < change.line) && (at < own.length))
        {
            const StatementLine passed = statement_line(own.text, own.length, at);
            at = edit_text_next(&own, &passed);
            number += 1u;
        }
        edit_text_put(args, (spans == EMBED_NULL) ? put : at, at);
        Reddo2dSkeletonPiece piece = {.line = change.line, .from = statement_put_bytes(args->out)};
        at = carry_change_put(&own, run, change, at, &piece.out, &gone);
        piece.bytes = statement_put_bytes(args->out) - piece.from;
        fits = fits && ((args->pieces_out == EMBED_NULL) || platform_array_appended(args->pieces_out, &piece));
        put = at;
        number += piece.out;
    }
    args->places_out[1] = ((spans != EMBED_NULL) || (at < args->length)) ? number : 0u;
    return fits;
}

// The lines of the `count` sorted changes from the caller, and then the walk of them. A key has its lines up to the
// next key. 1, or 0 where a line does not read or the pool has no cell
static int carry_spans_walked(const Reddo2dEditCfg *args, const EditKeysRun *run, const CarryChange *changes,
                              unsigned int count)
{
    const Reddo2dSkeleton *const skeleton = args->skeleton_read;
    TreeSpans spans = {
        .span = g_platform_guard->temporary_buf_alloc((embed_word)count * EMBED_SIZEOF(TreeSpan), args->owner),
        .count = count};
    if (spans.span == EMBED_NULL)
    {
        return 0;
    }
    unsigned int animation = 0u;
    for (unsigned int each = 0u; each < count; each += 1u)
    {
        const CarryChange change = changes[each];
        while ((animation < skeleton->count.animations) && (skeleton->animations[animation].end_line < change.line))
        {
            animation += 1u;
        }
        // a key lies inside of an animation
        const unsigned int last = (change.key == REDDO2D_NONE) ? skeleton->attachments[args->attachment].end_line
                                                               : (skeleton->animations[animation].end_line - 1u);
        spans.span[each] = (TreeSpan){.line = change.line, .last = last};
    }
    tree_spans_cut(skeleton, &spans, EMBED_NULL);
    const int read = tree_spans_read(args, &spans);
    const int walked = read && carry_walked(args, run, changes, count, &spans);
    if (read)
    {
        g_platform_guard->buf_release(spans.text, args->owner);
    }
    g_platform_guard->buf_release(spans.span, args->owner);
    return walked;
}

// 1 where the edit keeps each old vertex at its place in the tables, on its bones
static int carry_kept(const EditKeysRun *run)
{
    int kept = (run->sources != EMBED_NULL) && (run->to->vertices == run->from->vertices) &&
               (run->to->weights == run->from->weights) && (run->to->numbers == run->from->numbers) &&
               carry_bones_same(run, 0u, 0u, run->to->weights);
    for (unsigned int vertex = 0u; kept && (vertex < run->to->vertices); vertex += 1u)
    {
        kept = run->sources[vertex] == vertex;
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
    const unsigned int count = carry_changes_put(args, keyed, holders, held, EMBED_NULL);
    CarryChange *const changes = (CarryChange *)g_platform_guard->temporary_buf_alloc(
        (unsigned long long)count * EMBED_SIZEOF(CarryChange), args->owner);
    if (changes == EMBED_NULL)
    {
        return 0;
    }
    (void)carry_changes_put(args, keyed, holders, held, changes);
    const int sorted =
        statement_sorted(changes, count, EMBED_SIZEOF(CarryChange), carry_change_order, args->owner) != REDDO2D_NONE;
    int written = 0;
    if (sorted)
    {
        written = (args->lines != EMBED_NULL) ? carry_spans_walked(args, run, changes, count)
                                              : carry_walked(args, run, changes, count, EMBED_NULL);
    }
    g_platform_guard->buf_release(changes, args->owner);
    return written && (mmgr_line_ok(args->out) != EMBED_FALSE);
}

// the block of the path or of the polygon at the byte `at` onto `out`, with the vertices of the change
static void carry_vertices_block(const Reddo2dEditCfg *args, const void *context, unsigned int at)
{
    (void)context;
    Reddo2dEditCfg block = *args;
    unsigned int lines = 0u;
    block.text = args->text + at;
    block.length = args->length - at;
    block.line = 1u;
    block.lines_out = &lines;
    // the read took the attachment, and so its body has its `end`. A full `out` stays full, and the run refuses it
    (void)reddo2d_edit_vertices_written(&block);
    mmgr_line_ch(args->out, '\n');
}

int reddo2d_edit_vertices_carried(const Reddo2dEditCfg *args)
{
    if (args->attachment >= args->skeleton_read->count.attachments)
    {
        return 0;
    }
    const EditKeysRun run = {.from = args->vertices_from_read,
                             .to = args->vertices_read,
                             .sources = args->sources_read,
                             .block = carry_vertices_block};
    return edit_keys_run_put(args, &run);
}
