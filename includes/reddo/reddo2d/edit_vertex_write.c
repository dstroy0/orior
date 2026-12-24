// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// edit_vertex_write.c: the block of an attachment written with its new vertices.
//
// The block keeps each of its lines but its lines of `vertices` and `lengths`. The new lines of `vertices` go at the
// place of the first old line of `vertices`, with its blanks before it. A line holds a knot and its two handles of a
// path, or four vertices of a polygon, or one vertex with weights. A place keeps two places after the point, and a
// weight keeps four.
//
// A path whose speed is not constant measures its curves at their world places in the take, as Spine measures them. Its
// `lengths` then give the length from its start to the end of each curve, one for each knot. The last length of an
// open path is the length of the whole path
#include "edit_mesh_internal.h"
#include "memoria_operor/memoria_operor.h"
#include "statement.h"

// the vertices on one line of `vertices`: a knot and its two handles of a path, or four vertices of a polygon
#define EDIT_WRITE_PATH 3u
#define EDIT_WRITE_POLYGON 4u

void edit_number_put(VerbaLinea *out, float value, double round)
{
    mmgr_line_ch(out, ' ');
    const double rounded = ((double)arith_round_f32((float)((double)value * round)) / round) + 0.0;
    mmgr_line_general(out, rounded, 15u, 0u, EMBED_FALSE);
}

// the lines of `bind` of the vertices `vertices_read` onto `out`, each after a line end and the `indent` bytes at
// `blank`
static void edit_binds_put(const Reddo2dEditCfg *args, const char *blank, unsigned int indent)
{
    const Reddo2dEditVertices *const set = args->vertices_read;
    VerbaLinea *const out = args->out;
    for (unsigned int at = 0u; at < set->binds; at += 1u)
    {
        mmgr_line_ch(out, '\n');
        (void)mmgr_line_put_n(out, blank, indent);
        mmgr_line_put(out, "bind ");
        statement_name_put(out, args->skeleton_read->bones[set->bind_bone[at]].name);
        for (unsigned int number = 0u; number < REDDO2D_BIND_NUMBERS; number += 1u)
        {
            edit_number_put(out, set->bind[at][number], (number < 4u) ? EDIT_BIND : EDIT_PLACE);
        }
    }
}

void edit_vertices_put(const Reddo2dEditCfg *args, const char *blank, unsigned int indent)
{
    const Reddo2dEditVertices *const set = args->vertices_read;
    VerbaLinea *const out = args->out;
    if (set->weighted != 0u)
    {
        edit_binds_put(args, blank, indent);
    }
    const unsigned int each =
        (set->weighted != 0u) ? 1u : ((set->type == REDDO2D_ATTACHMENT_PATH) ? EDIT_WRITE_PATH : EDIT_WRITE_POLYGON);
    unsigned int number = 0u;
    unsigned int weight = 0u;
    for (unsigned int vertex = 0u; vertex < set->vertices; vertex += 1u)
    {
        if ((vertex % each) == 0u)
        {
            mmgr_line_ch(out, '\n');
            (void)mmgr_line_put_n(out, blank, indent);
            mmgr_line_put(out, "vertices");
        }
        if (set->weighted == 0u)
        {
            edit_number_put(out, set->number[number], EDIT_PLACE);
            edit_number_put(out, set->number[number + 1u], EDIT_PLACE);
            number += 2u;
            continue;
        }
        // the count of the bones of a vertex is a whole number from 1 to REDDO2D_VERTEX_BONES that the read keeps
        const unsigned int bones = (unsigned int)set->number[number];
        edit_number_put(out, set->number[number], 1.0);
        for (unsigned int bone = 0u; bone < bones; bone += 1u)
        {
            const float *const own = &set->number[number + 1u + (3u * bone)];
            mmgr_line_ch(out, ' ');
            mmgr_line_put(out, args->skeleton_read->bones[set->bone[weight + bone]].name);
            edit_number_put(out, own[0], EDIT_PLACE);
            edit_number_put(out, own[1], EDIT_PLACE);
            edit_number_put(out, own[2], EDIT_WEIGHT);
        }
        number += 1u + (3u * bones);
        weight += bones;
    }
}

// The line of `lengths` of the path `vertices_read` onto `out`, after a line end and the `indent` bytes at `blank`.
// A polygon and a path of constant speed with no `lengths` give no line
static void edit_write_lengths(const Reddo2dEditCfg *args, const char *blank, unsigned int indent)
{
    const Reddo2dEditVertices *const set = args->vertices_read;
    if ((set->type != REDDO2D_ATTACHMENT_PATH) || ((set->lengths == 0u) && (set->constant != 0u)))
    {
        return;
    }
    const unsigned int knots = set->vertices / 3u;
    const unsigned int numbers = 2u * set->vertices;
    const int closed = set->closed != 0u;
    const unsigned int curves = closed ? knots : (knots - 1u);
    const unsigned int count = closed ? (numbers + 2u) : (numbers - 4u);
    float world[(2u * REDDO2D_EDIT_VERTICES) + 2u];
    float lengths[REDDO2D_EDIT_VERTICES / 3u];
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        world[at] = set->world[(at + 2u) % numbers];
    }
    const float whole = pose_path_measured(world, curves, lengths);
    lengths[knots - 1u] = closed ? lengths[knots - 1u] : whole;
    VerbaLinea *const out = args->out;
    mmgr_line_ch(out, '\n');
    (void)mmgr_line_put_n(out, blank, indent);
    mmgr_line_put(out, "lengths");
    for (unsigned int knot = 0u; knot < knots; knot += 1u)
    {
        edit_number_put(out, lengths[knot], EDIT_PLACE);
    }
}

// the place of the line end of the line at `at` of the text, or the end of the text
static unsigned int edit_write_stop(const Reddo2dEditCfg *args, unsigned int at)
{
    const char *const stop =
        EMBED_CALL(memor.chr, MemoriaCfg, .src = args->text + at, .val = '\n', .bytes = args->length - at);
    // the line end lies inside the text, which is below REDDO2D_FILE_BYTES
    return (stop != NULL) ? (unsigned int)(stop - args->text) : args->length;
}

// the first word of the line `line` matches `word`
static int edit_write_begins(StatementLine line, const char *word)
{
    StatementWord words[REDDO2D_WORDS];
    unsigned int count = 0u;
    return (line.length != 0u) && (statement_words_split(line.text, line.length, words, &count) == REDDO2D_READ) &&
           (count != 0u) && statement_word_is(words[0], word);
}

// 1 where the attachment whose statement ends before the byte `at` has a body: `vertices`, `bind`, `lengths`, or a list
// of a mesh
static int edit_write_bodied(const Reddo2dEditCfg *args, unsigned int at)
{
    StatementLine line = {.length = 0u};
    for (unsigned int next = at; (next < args->length) && ((line.length == 0u) || (line.text[0] == ';'));
         next = line.next)
    {
        line = statement_line(args->text, args->length, next);
    }
    return edit_write_begins(line, "vertices") || edit_write_begins(line, "bind") ||
           edit_write_begins(line, "lengths") || edit_write_begins(line, "uvs") ||
           edit_write_begins(line, "triangles") || edit_write_begins(line, "edges");
}

int reddo2d_edit_vertices_written(const Reddo2dEditCfg *args)
{
    const char *const text = args->text;
    const unsigned int length = args->length;
    unsigned int at = 0u;
    for (unsigned int line = 1u; (line < args->line) && (at < length); line += 1u)
    {
        at = statement_line(text, length, at).next;
    }
    if (at >= length)
    {
        return 0;
    }
    VerbaLinea *const out = args->out;
    const unsigned int first = edit_write_stop(args, at) - at;
    if (args->key_word == NULL)
    {
        (void)mmgr_line_put_n(out, text + at, first);
    }
    else if (!EMBED_CALL(reddo2d_edit_attachment_keyed, Reddo2dEditCfg, .text = text + at, .length = first,
                         .key_word = args->key_word, .value_word = args->value_word, .out = out))
    {
        return 0;
    }
    const StatementLine statement = statement_line(text, length, at);
    if (!edit_write_bodied(args, statement.next))
    {
        // the statement stands alone, and takes a body with its own `end`. The blanks before it go before each line.
        // They lie inside the line, below REDDO2D_STATEMENT
        const unsigned int indent = (unsigned int)(statement.text - (text + at));
        edit_vertices_put(args, text + at, indent);
        edit_write_lengths(args, text + at, indent);
        mmgr_line_ch(out, '\n');
        (void)mmgr_line_put_n(out, text + at, indent);
        mmgr_line_put(out, "end");
        *args->lines_out = 1u;
        return mmgr_line_ok(out) ? 1 : 0;
    }
    at = statement.next;
    unsigned int lines = 1u;
    int written = 0;
    int triangled = args->mesh_read == NULL;
    while (at < length)
    {
        const StatementLine line = statement_line(text, length, at);
        const int vertices = edit_write_begins(line, "vertices");
        const int ended = edit_write_begins(line, "end");
        // the blanks before the words of a line lie inside the line, below REDDO2D_STATEMENT
        const unsigned int indent = (line.length != 0u) ? (unsigned int)(line.text - (text + at)) : 0u;
        if ((vertices || ended) && !written)
        {
            edit_vertices_put(args, text + at, indent);
            edit_write_lengths(args, text + at, indent);
            written = 1;
        }
        const int triangles = (args->mesh_read != NULL) && edit_write_begins(line, "triangles");
        if (triangles && !triangled)
        {
            edit_mesh_triangles_put(out, args->mesh_read);
            triangled = 1;
        }
        if (!vertices && !triangles && !edit_write_begins(line, "lengths") && !edit_write_begins(line, "bind"))
        {
            mmgr_line_ch(out, '\n');
            (void)mmgr_line_put_n(out, text + at, edit_write_stop(args, at) - at);
        }
        lines += 1u;
        at = line.next;
        if (ended)
        {
            *args->lines_out = lines;
            return mmgr_line_ok(out) ? 1 : 0;
        }
    }
    return 0;
}
