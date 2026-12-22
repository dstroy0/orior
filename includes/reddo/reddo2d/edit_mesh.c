// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// edit_mesh.c: the Mesh of Spine for a region, on and off. A region becomes a mesh with a vertex in each corner of its
// image, and its transform goes into their places.
//
// A mesh becomes a region again. The transform of the region takes the UVs of the mesh nearest to the places of its
// vertices, by the least squares. A mesh that no edit moved gives the region that it came from. Its deform keys go, as
// a region has none.
//
// The change is one run of the text, as that of Set Parent is (edit_parent.c)
#include "edit_internal.h"

// the least size of a matrix and of a side of an image that the transform of a region divides by
#define MESH_SMALL 0.000000001
// the corners of a region, and the values of its transform: x, y, rotation, scaleX and scaleY
#define MESH_CORNERS 4u
#define MESH_VALUES 5u
static const char *const s_transform[MESH_VALUES] = {"x", "y", "rotation", "scaleX", "scaleY"};

// The width and the height of the image of the attachment into `size`. The keys that it gives come first, then the size
// of the image in the arguments. 1, or 0 where a side has no size
static int mesh_image_size(const Reddo2dEditCfg *args, const Reddo2dAttachment *attachment, double *size)
{
    const int wide = (attachment->given & (1u << REDDO2D_ATTACHMENT_WIDTH)) != 0u;
    const int tall = (attachment->given & (1u << REDDO2D_ATTACHMENT_HEIGHT)) != 0u;
    // a float widens to a double with no loss
    size[0] = wide ? attachment->value[REDDO2D_ATTACHMENT_WIDTH] : (double)args->image_width;
    size[1] = tall ? attachment->value[REDDO2D_ATTACHMENT_HEIGHT] : (double)args->image_height;
    return (size[0] > MESH_SMALL) && (size[1] > MESH_SMALL);
}

// The start of the statement at the byte `at` onto `out`, with the type `type`. Its keys follow, but for `hull` and
// the keys of a transform
static void mesh_statement_put(const Reddo2dEditCfg *args, unsigned int at, const char *type)
{
    VerbaLinea *const out = args->out;
    const StatementLine line = statement_line(args->text, args->length, at);
    const char *const end = line.text + line.length;
    const char *const front = args->text + at;
    StatementWord words[REDDO2D_WORDS];
    unsigned int count = 0u;
    // the read took each statement of the text, and so its words split
    (void)statement_words_split(line.text, line.length, words, &count);
    (void)mmgr_line_put_n(out, front, (size_t)(statement_word_end(end, words[1]) - front));
    mmgr_line_ch(out, ' ');
    mmgr_line_put(out, type);
    for (unsigned int word = 3u; (word + 1u) < count; word += 2u)
    {
        int cut = statement_word_is(words[word], "hull");
        for (unsigned int key = 0u; key < MESH_VALUES; key += 1u)
        {
            cut = cut || statement_word_is(words[word], s_transform[key]);
        }
        if (!cut)
        {
            mmgr_line_ch(out, ' ');
            (void)mmgr_line_put_n(out, words[word].text,
                                  (size_t)(statement_word_end(end, words[word + 1u]) - words[word].text));
        }
    }
}

// the byte of the line `number` of the text, from 1
static unsigned int mesh_line_at(const Reddo2dEditCfg *args, unsigned int number)
{
    unsigned int at = 0u;
    for (unsigned int line = 1u; (line < number) && (at < args->length); line += 1u)
    {
        at = statement_line(args->text, args->length, at).next;
    }
    return at;
}

int reddo2d_edit_mesh_made(const Reddo2dEditCfg *args)
{
    const Reddo2dSkeleton *const skeleton = args->skeleton_read;
    if (args->attachment >= skeleton->count.attachments)
    {
        return 0;
    }
    const Reddo2dAttachment *const region = &skeleton->attachments[args->attachment];
    double size[2];
    const unsigned int at = mesh_line_at(args, region->line);
    if ((region->type != REDDO2D_ATTACHMENT_REGION) || (region->shapes != 0u) || !mesh_image_size(args, region, size) ||
        (at >= args->length))
    {
        return 0;
    }
    VerbaLinea *const out = args->out;
    mesh_statement_put(args, at, "mesh");
    mmgr_line_put(out, " hull 4\nuvs 0 0 1 0 1 1 0 1\ntriangles 0 1 2 0 2 3\nvertices");
    const double *const value = region->value;
    const double turn = value[REDDO2D_ATTACHMENT_ROTATION] * (ARITH_PI / 180.0);
    const double cosine = arith_cos(turn);
    const double sine = arith_sin(turn);
    static const double s_corners[MESH_CORNERS][2] = {{-0.5, -0.5}, {0.5, -0.5}, {0.5, 0.5}, {-0.5, 0.5}};
    for (unsigned int corner = 0u; corner < MESH_CORNERS; corner += 1u)
    {
        const double across = s_corners[corner][0] * size[0] * value[REDDO2D_ATTACHMENT_SCALE_X];
        const double down = s_corners[corner][1] * size[1] * value[REDDO2D_ATTACHMENT_SCALE_Y];
        // the places of a region are far inside the range of a float
        edit_number_put(out, (float)(value[REDDO2D_ATTACHMENT_X] + (cosine * across) - (sine * down)), EDIT_PLACE);
        edit_number_put(out, (float)(value[REDDO2D_ATTACHMENT_Y] + (sine * across) + (cosine * down)), EDIT_PLACE);
    }
    mmgr_line_put(out, "\nend\n");
    unsigned int lines = 1u;
    const unsigned int end = edit_attachment_end(args, at, &lines);
    args->places_out[0] = region->line;
    args->places_out[1] = (end < args->length) ? (region->line + lines) : 0u;
    *args->lines_out = region->line;
    return mmgr_line_ok(out) ? 1 : 0;
}

// The place of each vertex of the mesh on the bone of its `slot`, x and y, one vertex at a time. `number` and `link`
// walk its numbers and the bones of its weights. A vertex with weights goes through the bones of the pose
static void mesh_vertex_placed(const Reddo2dEditCfg *args, const Reddo2dAttachment *mesh, unsigned int *number,
                               unsigned int *link, double *place)
{
    const Reddo2dSkeleton *const skeleton = args->skeleton_read;
    const float *own = &skeleton->numbers[*number];
    if (mesh->weighted == 0u)
    {
        place[0] = (double)own[0];
        place[1] = (double)own[1];
        *number += 2u;
        return;
    }
    // the count of the bones of a vertex is a whole number from 1 to REDDO2D_VERTEX_BONES that the read keeps
    const unsigned int bones = (unsigned int)own[0];
    double world_x = 0.0;
    double world_y = 0.0;
    own += 1u;
    for (unsigned int each = 0u; each < bones; each += 1u)
    {
        const Reddo2dPoseBone *const bone =
            &args->pose_read->bones[REDDO2D_SKELETON_INDEX(skeleton->links[*link + each])];
        const double x = (double)own[0];
        const double y = (double)own[1];
        const double weight = (double)own[2];
        world_x += (((double)bone->a * x) + ((double)bone->b * y) + (double)bone->world_x) * weight;
        world_y += (((double)bone->c * x) + ((double)bone->d * y) + (double)bone->world_y) * weight;
        own += 3u;
    }
    *number += 1u + (3u * bones);
    *link += bones;
    const Reddo2dPoseBone *const bone = &args->pose_read->bones[skeleton->slots[mesh->slot].bone];
    const double scale = ((double)bone->a * (double)bone->d) - ((double)bone->b * (double)bone->c);
    // a bone with no inverse gives no place, and the transform then refuses the mesh
    const double inverse = ((scale > MESH_SMALL) || (scale < -MESH_SMALL)) ? (1.0 / scale) : 0.0;
    const double across = world_x - (double)bone->world_x;
    const double down = world_y - (double)bone->world_y;
    place[0] = (((double)bone->d * across) - ((double)bone->b * down)) * inverse;
    place[1] = (((double)bone->a * down) - ((double)bone->c * across)) * inverse;
}

// The transform of the region of the mesh into `value`. The place of a vertex is near the middle, plus its u along the
// width and its v along the height. The sums of the products of the UVs and the places give the two sides. 1, or 0
// where the UVs lie on one line or a side has no length
static int mesh_transform_found(const Reddo2dEditCfg *args, const Reddo2dAttachment *mesh, double *value)
{
    const float *const uvs = &args->skeleton_read->numbers[mesh->first_uv];
    double size[2];
    double mean[4] = {0.0, 0.0, 0.0, 0.0};
    double product[4][4] = {{0.0}};
    // two walks of the vertices: the means of u, v, x and y, then the products of the ways from the means
    for (unsigned int walk = 0u; walk < 2u; walk += 1u)
    {
        unsigned int number = mesh->first_number;
        unsigned int link = mesh->first_link;
        for (unsigned int vertex = 0u; vertex < mesh->vertices; vertex += 1u)
        {
            double row[4] = {(double)uvs[2u * vertex], (double)uvs[(2u * vertex) + 1u], 0.0, 0.0};
            mesh_vertex_placed(args, mesh, &number, &link, &row[2]);
            for (unsigned int one = 0u; one < 4u; one += 1u)
            {
                mean[one] += (walk == 0u) ? (row[one] / (double)mesh->vertices) : 0.0;
                for (unsigned int other = 0u; (walk == 1u) && (other < 4u); other += 1u)
                {
                    product[one][other] += (row[one] - mean[one]) * (row[other] - mean[other]);
                }
            }
        }
    }
    const double scale = (product[0][0] * product[1][1]) - (product[0][1] * product[0][1]);
    if (!mesh_image_size(args, mesh, size) || (scale < MESH_SMALL))
    {
        return 0;
    }
    double side[2][2];
    for (unsigned int axis = 0u; axis < 2u; axis += 1u)
    {
        const double along_u = product[0][2u + axis];
        const double along_v = product[1][2u + axis];
        side[0][axis] = ((along_u * product[1][1]) - (along_v * product[0][1])) / scale;
        side[1][axis] = ((along_v * product[0][0]) - (along_u * product[0][1])) / scale;
        value[axis] = mean[2u + axis] + ((0.5 - mean[0]) * side[0][axis]) + ((0.5 - mean[1]) * side[1][axis]);
    }
    const double square = (side[0][0] * side[0][0]) + (side[0][1] * side[0][1]);
    if (square < MESH_SMALL)
    {
        return 0;
    }
    const double width = arith_root(square);
    value[2] = arith_atan2(side[0][1], side[0][0]) * (180.0 / ARITH_PI);
    value[3] = width / size[0];
    // the height across the width. A mirror of the image gives a scale below 0
    value[4] = ((side[0][0] * side[1][1]) - (side[0][1] * side[1][0])) / (width * size[1]);
    return 1;
}

// The statement of the region of the mesh at the byte `at` onto `out`. A value of its transform that is the default of
// its key stays out
static void mesh_region_put(const Reddo2dEditCfg *args, unsigned int at, const double *value)
{
    static const double s_defaults[MESH_VALUES] = {0.0, 0.0, 0.0, 1.0, 1.0};
    static const double s_rounds[MESH_VALUES] = {EDIT_PLACE, EDIT_PLACE, EDIT_PLACE, EDIT_WEIGHT, EDIT_WEIGHT};
    mesh_statement_put(args, at, "region");
    for (unsigned int key = 0u; key < MESH_VALUES; key += 1u)
    {
        const double off = (value[key] - s_defaults[key]) * s_rounds[key];
        // a value that rounds to its default stays out
        if ((off >= 0.5) || (off <= -0.5))
        {
            mmgr_line_ch(args->out, ' ');
            mmgr_line_put(args->out, s_transform[key]);
            // the transform of a region is far inside the range of a float
            edit_number_put(args->out, (float)value[key], s_rounds[key]);
        }
    }
    mmgr_line_ch(args->out, '\n');
}

static int mesh_line_order(const void *left, const void *right)
{
    const unsigned int one = *(const unsigned int *)left;
    const unsigned int other = *(const unsigned int *)right;
    return (one < other) ? -1 : ((one > other) ? 1 : 0);
}

// The lines of the change into `lines_put` where it is not NULL: the line of the mesh, then the line of each of its
// deform keys. The answer is their count
static unsigned int mesh_lines_put(const Reddo2dSkeleton *skeleton, const Reddo2dAttachment *mesh,
                                   unsigned int *lines_put)
{
    unsigned int count = 1u;
    if (lines_put != NULL)
    {
        lines_put[0] = mesh->line;
    }
    for (unsigned int at = 0u; at < skeleton->count.keys; at += 1u)
    {
        const int held = edit_key_deforms(&skeleton->keys[at], mesh);
        if (held && (lines_put != NULL))
        {
            lines_put[count] = skeleton->keys[at].line;
        }
        count += held ? 1u : 0u;
    }
    return count;
}

// The run of the text from the first of the `count` sorted lines at `changes` to the last onto `out`. The mesh gives
// way to its region, and each other line is a deform key that goes
static void mesh_walked(const Reddo2dEditCfg *args, const unsigned int *changes, unsigned int count,
                        const double *value)
{
    const unsigned int line = args->skeleton_read->attachments[args->attachment].line;
    unsigned int at = mesh_line_at(args, changes[0]);
    unsigned int number = changes[0];
    unsigned int put = at;
    unsigned int gone = 0u;
    args->places_out[0] = number;
    for (unsigned int change = 0u; change < count; change += 1u)
    {
        while ((number < changes[change]) && (at < args->length))
        {
            const StatementLine passed = statement_line(args->text, args->length, at);
            at = edit_text_next(args, &passed);
            number += 1u;
        }
        edit_text_put(args, put, at);
        unsigned int lines = 1u;
        if (number == line)
        {
            *args->lines_out = number - gone;
            mesh_region_put(args, at, value);
            at = edit_attachment_end(args, at, &lines);
        }
        else
        {
            at = edit_key_end(args, at, &lines);
            gone += lines;
        }
        put = at;
        number += lines;
    }
    args->places_out[1] = (at < args->length) ? number : 0u;
}

int reddo2d_edit_mesh_unmade(const Reddo2dEditCfg *args)
{
    const Reddo2dSkeleton *const skeleton = args->skeleton_read;
    if ((args->attachment >= skeleton->count.attachments) ||
        (skeleton->attachments[args->attachment].type != REDDO2D_ATTACHMENT_MESH))
    {
        return 0;
    }
    const Reddo2dAttachment *const mesh = &skeleton->attachments[args->attachment];
    int linked = 0;
    for (unsigned int at = 0u; at < skeleton->count.attachments; at += 1u)
    {
        const Reddo2dAttachment *const one = &skeleton->attachments[at];
        linked = linked || ((one->type == REDDO2D_ATTACHMENT_LINKEDMESH) && (one->parent == args->attachment));
    }
    double value[MESH_VALUES];
    if (linked || !mesh_transform_found(args, mesh, value))
    {
        return 0;
    }
    const unsigned int count = mesh_lines_put(skeleton, mesh, NULL);
    unsigned int *const changes = (unsigned int *)g_platform_guard->temporary_buf_alloc(
        (unsigned long long)count * sizeof(unsigned int), args->owner);
    if (changes == NULL)
    {
        return 0;
    }
    (void)mesh_lines_put(skeleton, mesh, changes);
    const int sorted =
        statement_sorted(changes, count, sizeof(unsigned int), mesh_line_order, args->owner) != REDDO2D_NONE;
    if (sorted)
    {
        mesh_walked(args, changes, count, value);
    }
    g_platform_guard->buf_release(changes, args->owner);
    return sorted && (mmgr_line_ok(args->out) != EMBED_FALSE);
}
