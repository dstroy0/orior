// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// edit_mesh_write.c: the block of a mesh written anew, as a mesh or as a region, with its deform keys.
//
// The change is one run of the text, from the first of these lines to the last, as that of Set Parent is
// (edit_parent.c). The text between them stays. A key of a mesh whose vertices are new goes. Each other key takes the
// offsets of the new vertices, and an edit that keeps each vertex leaves the keys as they are.
//
// A vertex without weights takes the shares of the offsets of its sources. The offsets of a vertex with weights lie on
// the axes of its bones. Thus they go into the world of the setup pose for the shares, and back onto each bone
#include "edit_mesh_internal.h"

#include "memoria_operor/memoria_operor.h"

// the numbers on one line of a list, and the round of a UV
#define MESH_LINE_NUMBERS 12u
#define MESH_LINE_OFFSETS 8u
#define MESH_UV 100000.0
// the offsets of the vertices of a mesh: x and y for each vertex, or for each weight
#define MESH_OFFSETS (2u * REDDO2D_EDIT_WEIGHTS)

// a line of the change, and the place of its deform key, REDDO2D_NONE for the mesh
typedef struct
{
    unsigned int line;
    unsigned int key;
} MeshChange;

// the keys that a write of the statement leaves out: the transform, `hull`, `wireframe`, and `width` with `height`
#define MESH_CUT_TRANSFORM 1u
#define MESH_CUT_HULL 2u
#define MESH_CUT_WIRE 4u
#define MESH_CUT_SIZE 8u

// The statement at the byte `at` onto `out` with the type `type`, without the keys of `cut`. 1, or 0 where the words
// are no statement of an attachment
static int mesh_words_put(const Reddo2dEditCfg *args, unsigned int at, const char *type, unsigned int cut)
{
    VerbaLinea *const out = args->out;
    const StatementLine line = statement_line(args->text, args->length, at);
    const char *const end = line.text + line.length;
    const char *const front = args->text + at;
    StatementWord words[REDDO2D_WORDS];
    unsigned int count = 0u;
    if ((statement_words_split(line.text, line.length, words, &count) != REDDO2D_READ) || (count < 3u))
    {
        return 0;
    }
    // a statement that changes its type leaves out what a region and a mesh do not share
    const unsigned int cuts = cut | (statement_word_is(words[2], type) ? 0u : (MESH_CUT_TRANSFORM | MESH_CUT_WIRE));
    (void)mmgr_line_put_n(out, front, (size_t)(statement_word_end(end, words[1]) - front));
    mmgr_line_ch(out, ' ');
    mmgr_line_put(out, type);
    for (unsigned int word = 3u; (word + 1u) < count; word += 2u)
    {
        unsigned int own = statement_word_is(words[word], "hull") ? MESH_CUT_HULL : 0u;
        own |= statement_word_is(words[word], "wireframe") ? MESH_CUT_WIRE : 0u;
        own |= statement_word_is(words[word], "width") ? MESH_CUT_SIZE : 0u;
        own |= statement_word_is(words[word], "height") ? MESH_CUT_SIZE : 0u;
        for (unsigned int key = 0u; key < EDIT_MESH_VALUES; key += 1u)
        {
            own |= statement_word_is(words[word], g_edit_mesh_transform[key]) ? MESH_CUT_TRANSFORM : 0u;
        }
        if ((own & cuts) == 0u)
        {
            mmgr_line_ch(out, ' ');
            (void)mmgr_line_put_n(out, words[word].text,
                                  (size_t)(statement_word_end(end, words[word + 1u]) - words[word].text));
        }
    }
    return 1;
}

// 1 where the statement of the attachment gives the width and the height `size`, as a write rounds them
static int mesh_size_given(const Reddo2dEditCfg *args, const double *size)
{
    static const unsigned int s_sides[2] = {REDDO2D_ATTACHMENT_WIDTH, REDDO2D_ATTACHMENT_HEIGHT};
    const Reddo2dAttachment *const attachment = &args->skeleton_read->attachments[args->attachment];
    int given = 1;
    for (unsigned int side = 0u; side < 2u; side += 1u)
    {
        const double off = (attachment->value[s_sides[side]] - size[side]) * EDIT_PLACE;
        given = given && ((attachment->given & (1u << s_sides[side])) != 0u) && (off < 0.5) && (off > -0.5);
    }
    return given;
}

void edit_mesh_statement_put(const Reddo2dEditCfg *args, unsigned int at, const double *size)
{
    const int given = mesh_size_given(args, size);
    // the read took each statement of the text, and so its words split
    (void)mesh_words_put(args, at, "mesh", MESH_CUT_HULL | (given ? 0u : MESH_CUT_SIZE));
    if (!given)
    {
        // the size of an image is far inside the range of a float
        mmgr_line_put(args->out, " width");
        edit_number_put(args->out, (float)size[0], EDIT_PLACE);
        mmgr_line_put(args->out, " height");
        edit_number_put(args->out, (float)size[1], EDIT_PLACE);
    }
}

unsigned int edit_mesh_line_at(const Reddo2dEditCfg *args, unsigned int number)
{
    unsigned int at = 0u;
    for (unsigned int line = 1u; (line < number) && (at < args->length); line += 1u)
    {
        at = statement_line(args->text, args->length, at).next;
    }
    return at;
}

// The transform `value` onto `out`, from its value `first` on. A value that is the default of its key stays out
static void mesh_transform_put(const Reddo2dEditCfg *args, const double *value, unsigned int first)
{
    static const double s_defaults[EDIT_MESH_VALUES] = {0.0, 0.0, 0.0, 1.0, 1.0};
    static const double s_rounds[EDIT_MESH_VALUES] = {EDIT_PLACE, EDIT_PLACE, EDIT_PLACE, EDIT_WEIGHT, EDIT_WEIGHT};
    for (unsigned int key = first; key < EDIT_MESH_VALUES; key += 1u)
    {
        const double off = (value[key] - s_defaults[key]) * s_rounds[key];
        if ((off >= 0.5) || (off <= -0.5))
        {
            mmgr_line_ch(args->out, ' ');
            mmgr_line_put(args->out, g_edit_mesh_transform[key]);
            // the transform of a region is far inside the range of a float
            edit_number_put(args->out, (float)value[key], s_rounds[key]);
        }
    }
}

int reddo2d_edit_mesh_transformed(const Reddo2dEditCfg *args)
{
    const float *const own = args->transform_read;
    // a float widens to a double with no loss
    const double value[EDIT_MESH_VALUES] = {0.0, 0.0, (double)own[0], (double)own[1], (double)own[2]};
    if (!mesh_words_put(args, 0u, "mesh", MESH_CUT_TRANSFORM))
    {
        return 0;
    }
    mesh_transform_put(args, value, 2u);
    return mmgr_line_ok(args->out) ? 1 : 0;
}

// The statement of the region of the mesh at the byte `at` onto `out`. A region with no size takes that of its image,
// and so the size of the image stays out
static void mesh_region_put(const Reddo2dEditCfg *args, unsigned int at, const double *value)
{
    // a float widens to a double with no loss
    const double image[2] = {(double)args->image_width, (double)args->image_height};
    const unsigned int cut = MESH_CUT_HULL | (mesh_size_given(args, image) ? MESH_CUT_SIZE : 0u);
    // the read took each statement of the text, and so its words split
    (void)mesh_words_put(args, at, "region", cut);
    mesh_transform_put(args, value, 0u);
    mmgr_line_ch(args->out, '\n');
}

// the word `word` onto a new line of `out` where the number `at` of a list is the first of its line
static void mesh_word_put(VerbaLinea *out, const char *word, unsigned int at)
{
    if ((at % MESH_LINE_NUMBERS) == 0u)
    {
        mmgr_line_ch(out, '\n');
        mmgr_line_put(out, word);
    }
}

// the `count` places of vertices at `places` as the list `word` onto `out`
static void mesh_places_put(VerbaLinea *out, const char *word, const unsigned int *places, unsigned int count)
{
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        mesh_word_put(out, word, at);
        mmgr_line_ch(out, ' ');
        mmgr_line_decimal(out, places[at], 1u);
    }
}

// the statement and the body of the mesh `mesh_read` onto `out`, for the statement at the byte `at`
static void mesh_block_put(const Reddo2dEditCfg *args, unsigned int at)
{
    const Reddo2dEditMesh *const mesh = args->mesh_read;
    VerbaLinea *const out = args->out;
    // a float widens to a double with no loss
    const double size[2] = {(double)mesh->width, (double)mesh->height};
    edit_mesh_statement_put(args, at, size);
    mmgr_line_put(out, " hull ");
    mmgr_line_decimal(out, mesh->hull, 1u);
    for (unsigned int number = 0u; number < (2u * mesh->set.vertices); number += 1u)
    {
        mesh_word_put(out, "uvs", number);
        edit_number_put(out, mesh->uv[number], MESH_UV);
    }
    mesh_places_put(out, "triangles", mesh->triangle, 3u * mesh->triangles);
    mesh_places_put(out, "edges", mesh->edge, 2u * mesh->edges);
    Reddo2dEditCfg vertices = *args;
    vertices.vertices_read = &mesh->set;
    edit_vertices_put(&vertices, "", 0u);
    mmgr_line_put(out, "\nend\n");
}

// 1 where the edit keeps each vertex of the old mesh at its place in the tables
static int mesh_kept(const Reddo2dEditCfg *args)
{
    const Reddo2dEditMesh *const mesh = args->mesh_read;
    int kept = (mesh->renewed == 0u) && (mesh->set.vertices == args->mesh_from_read->set.vertices);
    for (unsigned int vertex = 0u; kept && (vertex < mesh->set.vertices); vertex += 1u)
    {
        kept = (mesh->share[vertex].source[0] == vertex) && (mesh->share[vertex].share[0] == 1.0f);
    }
    return kept;
}

// The offset of the vertex `vertex` of the old mesh in the world, from its offsets at `own` on the bones of its weights
static void mesh_offset_world(const Reddo2dEditCfg *args, unsigned int number, unsigned int weight, const float *own,
                              double *world)
{
    const Reddo2dEditVertices *const set = &args->mesh_from_read->set;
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

// The offsets `old` of the old mesh as the offsets `made` of the new mesh. The answer is their count
static unsigned int mesh_offsets_carried(const Reddo2dEditCfg *args, const float *old, float *made)
{
    const Reddo2dEditMesh *const mesh = args->mesh_read;
    const Reddo2dEditVertices *const from = &args->mesh_from_read->set;
    const int weighted = from->weighted != 0u;
    unsigned int numbers[REDDO2D_EDIT_VERTICES];
    unsigned int weights[REDDO2D_EDIT_VERTICES];
    edit_vertices_walked(from, numbers, weights);
    unsigned int number = 0u;
    unsigned int weight = 0u;
    unsigned int count = 0u;
    for (unsigned int vertex = 0u; vertex < mesh->set.vertices; vertex += 1u)
    {
        const Reddo2dEditMeshShare *const share = &mesh->share[vertex];
        const unsigned int size = edit_vertex_size(&mesh->set, number);
        const unsigned int pairs = weighted ? ((size - 1u) / 3u) : 1u;
        const int whole = share->share[0] == 1.0f;
        double sum[2] = {0.0, 0.0};
        for (unsigned int each = 0u; each < 3u; each += 1u)
        {
            const unsigned int source = share->source[each];
            const float *const own = &old[2u * (weighted ? weights[source] : source)];
            double world[2] = {(double)own[0], (double)own[1]};
            if (weighted)
            {
                mesh_offset_world(args, numbers[source], weights[source], own, world);
            }
            sum[0] += world[0] * (double)share->share[each];
            sum[1] += world[1] * (double)share->share[each];
        }
        for (unsigned int pair = 0u; pair < pairs; pair += 1u)
        {
            float place[2] = {0.0f, 0.0f};
            if (weighted && !whole)
            {
                edit_mesh_turned_back(&args->pose_read->bones[mesh->set.bone[weight + pair]], sum, place);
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
static int mesh_offset_still(float offset)
{
    return (offset < (float)(0.5 / EDIT_PLACE)) && (offset > (float)(-0.5 / EDIT_PLACE));
}

// The deform key `key` at the byte `at` onto `out`, with the offsets of the new vertices. The offsets that are 0 at its
// start and at its end stay out. The answer is the count of its lines
static unsigned int mesh_key_put(const Reddo2dEditCfg *args, unsigned int at, const Reddo2dKey *key)
{
    float old[MESH_OFFSETS];
    float made[MESH_OFFSETS];
    VerbaLinea *const out = args->out;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = old, .val = 0, .bytes = sizeof(old));
    // the read keeps the places and the count whole and inside the offsets of the mesh
    const unsigned int offset = (unsigned int)key->value[REDDO2D_DEFORM_OFFSET];
    const unsigned int first = (unsigned int)key->value[REDDO2D_DEFORM_FIRST];
    const unsigned int given = (unsigned int)key->value[REDDO2D_DEFORM_COUNT];
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = &old[offset], .src = &args->skeleton_read->numbers[first],
               .bytes = given * sizeof(float));
    unsigned int end = mesh_offsets_carried(args, old, made);
    while ((end != 0u) && mesh_offset_still(made[end - 1u]))
    {
        end -= 1u;
    }
    unsigned int start = 0u;
    while ((start < end) && mesh_offset_still(made[start]))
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
        if (((number - start) % MESH_LINE_OFFSETS) == 0u)
        {
            mmgr_line_put(out, "\nvertices");
        }
        edit_number_put(out, made[number], EDIT_PLACE);
    }
    mmgr_line_ch(out, '\n');
    return 1u + (((end - start) + (MESH_LINE_OFFSETS - 1u)) / MESH_LINE_OFFSETS);
}

static int mesh_change_order(const void *left, const void *right)
{
    const unsigned int one = ((const MeshChange *)left)->line;
    const unsigned int other = ((const MeshChange *)right)->line;
    return (one < other) ? -1 : ((one > other) ? 1 : 0);
}

// The changes into `changes` where it is not NULL: the mesh, then each of its deform keys where `keyed` is 1. The
// answer is their count
static unsigned int mesh_changes_put(const Reddo2dEditCfg *args, int keyed, MeshChange *changes)
{
    const Reddo2dSkeleton *const skeleton = args->skeleton_read;
    const Reddo2dAttachment *const mesh = &skeleton->attachments[args->attachment];
    unsigned int count = 1u;
    if (changes != NULL)
    {
        changes[0] = (MeshChange){mesh->line, REDDO2D_NONE};
    }
    for (unsigned int at = 0u; keyed && (at < skeleton->count.keys); at += 1u)
    {
        const int held = edit_key_deforms(&skeleton->keys[at], mesh);
        if (held && (changes != NULL))
        {
            changes[count] = (MeshChange){skeleton->keys[at].line, at};
        }
        count += held ? 1u : 0u;
    }
    return count;
}

// The run of the text from the first of the `count` sorted changes to the last onto `out`. `value` is the transform of
// a region, or NULL for a mesh
static void mesh_walked(const Reddo2dEditCfg *args, const MeshChange *changes, unsigned int count, const double *value)
{
    const int cuts = (value != NULL) || (args->mesh_read->renewed != 0u);
    unsigned int at = edit_mesh_line_at(args, changes[0].line);
    unsigned int number = changes[0].line;
    unsigned int put = at;
    unsigned int gone = 0u;
    args->places_out[0] = number;
    for (unsigned int each = 0u; each < count; each += 1u)
    {
        const MeshChange change = changes[each];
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
            // the keys before the mesh move its line by the lines that they lose
            *args->lines_out = number - gone;
            at = edit_attachment_end(args, start, &lines);
            if (value != NULL)
            {
                mesh_region_put(args, start, value);
            }
            else
            {
                mesh_block_put(args, start);
            }
        }
        else
        {
            at = edit_key_end(args, start, &lines);
            const unsigned int kept = cuts ? 0u : mesh_key_put(args, start, &args->skeleton_read->keys[change.key]);
            // a key that gains lines wraps the count below 0, and the line of the mesh wraps it back
            gone += lines - kept;
        }
        put = at;
        number += lines;
    }
    args->places_out[1] = (at < args->length) ? number : 0u;
}

int edit_mesh_run_put(const Reddo2dEditCfg *args, const double *value)
{
    const int keyed = (value != NULL) || !mesh_kept(args);
    const unsigned int count = mesh_changes_put(args, keyed, NULL);
    MeshChange *const changes = (MeshChange *)g_platform_guard->temporary_buf_alloc(
        (unsigned long long)count * sizeof(MeshChange), args->owner);
    if (changes == NULL)
    {
        return 0;
    }
    (void)mesh_changes_put(args, keyed, changes);
    const int sorted =
        statement_sorted(changes, count, sizeof(MeshChange), mesh_change_order, args->owner) != REDDO2D_NONE;
    if (sorted)
    {
        mesh_walked(args, changes, count, value);
    }
    g_platform_guard->buf_release(changes, args->owner);
    return sorted && (mmgr_line_ok(args->out) != EMBED_FALSE);
}

int reddo2d_edit_mesh_written(const Reddo2dEditCfg *args)
{
    return edit_mesh_run_put(args, NULL);
}
