// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// edit_vertex_write.c: the block of an attachment written with its new vertices, and the statement of an attachment
// written with a new value for one key.
//
// The block keeps each of its lines but its lines of `vertices` and `lengths`. The new lines of `vertices` go at the
// place of the first old line of `vertices`, with its blanks before it. A line holds a knot and its two handles of a
// path, or four vertices of a polygon, or one vertex with weights. A place keeps two places after the point, and a
// weight keeps four.
//
// A path whose speed is not constant measures its curves at their world places in the take, as Spine measures them. Its
// `lengths` then give the length from its start to the end of each curve, one for each knot. The last length of an
// open path is the length of the whole path
#include "edit_internal.h"
#include "memoria_operor/memoria_operor.h"
#include "statement.h"

// the vertices on one line of `vertices`: a knot and its two handles of a path, or four vertices of a polygon
#define EDIT_WRITE_PATH 3u
#define EDIT_WRITE_POLYGON 4u
// the rounds of a place and of a weight: two places after the point, and four
#define EDIT_WRITE_PLACE 100.0
#define EDIT_WRITE_WEIGHT 10000.0

// a blank and the number `value` onto `out`, rounded by `round`. A rounded 0 below 0 adds 0 and loses its sign
static void edit_write_number(VerbaLinea *out, float value, double round)
{
    mmgr_line_ch(out, ' ');
    const double rounded = ((double)arith_round_f32((float)((double)value * round)) / round) + 0.0;
    mmgr_line_general(out, rounded, 15u, 0u, EMBED_FALSE);
}

// the lines of `vertices` of `vertices_read` onto `out`, each after a line end and the `indent` bytes at `blank`
static void edit_write_vertices(const Reddo2dEditCfg *args, const char *blank, unsigned int indent)
{
    const Reddo2dEditVertices *const set = args->vertices_read;
    VerbaLinea *const out = args->out;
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
            edit_write_number(out, set->number[number], EDIT_WRITE_PLACE);
            edit_write_number(out, set->number[number + 1u], EDIT_WRITE_PLACE);
            number += 2u;
            continue;
        }
        // the count of the bones of a vertex is a whole number from 1 to REDDO2D_VERTEX_BONES that the read keeps
        const unsigned int bones = (unsigned int)set->number[number];
        edit_write_number(out, set->number[number], 1.0);
        for (unsigned int bone = 0u; bone < bones; bone += 1u)
        {
            const float *const own = &set->number[number + 1u + (3u * bone)];
            mmgr_line_ch(out, ' ');
            mmgr_line_put(out, args->skeleton_read->bones[set->bone[weight + bone]].name);
            edit_write_number(out, own[0], EDIT_WRITE_PLACE);
            edit_write_number(out, own[1], EDIT_WRITE_PLACE);
            edit_write_number(out, own[2], EDIT_WRITE_WEIGHT);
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
        edit_write_number(out, lengths[knot], EDIT_WRITE_PLACE);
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
    (void)mmgr_line_put_n(out, text + at, edit_write_stop(args, at) - at);
    at = statement_line(text, length, at).next;
    unsigned int lines = 1u;
    int written = 0;
    while (at < length)
    {
        const StatementLine line = statement_line(text, length, at);
        const int vertices = edit_write_begins(line, "vertices");
        const int ended = edit_write_begins(line, "end");
        // the blanks before the words of a line lie inside the line, below REDDO2D_STATEMENT
        const unsigned int indent = (line.length != 0u) ? (unsigned int)(line.text - (text + at)) : 0u;
        if ((vertices || ended) && !written)
        {
            edit_write_vertices(args, text + at, indent);
            edit_write_lengths(args, text + at, indent);
            written = 1;
        }
        if (!vertices && !edit_write_begins(line, "lengths"))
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

int reddo2d_edit_attachment_keyed(const Reddo2dEditCfg *args)
{
    StatementWord words[REDDO2D_WORDS];
    unsigned int count = 0u;
    if ((statement_words_split(args->text, args->length, words, &count) != REDDO2D_READ) || (count < 3u) ||
        !statement_word_is(words[0], "attachment"))
    {
        return 0;
    }
    VerbaLinea *const out = args->out;
    const char *put = args->text;
    const char *const end = args->text + args->length;
    int found = 0;
    for (unsigned int at = 3u; !found && ((at + 1u) < count); at += 1u)
    {
        if (!statement_word_is(words[at], args->key_word))
        {
            continue;
        }
        // a quoted value takes its quotes with it
        const StatementWord value = words[at + 1u];
        const int quoted = (value.text > args->text) && (value.text[-1] == '"');
        const char *const from = quoted ? value.text - 1 : value.text;
        (void)mmgr_line_put_n(out, put, (size_t)(from - put));
        mmgr_line_put(out, args->value_word);
        put = value.text + value.length + (quoted ? 1u : 0u);
        found = 1;
    }
    (void)mmgr_line_put_n(out, put, (size_t)(end - put));
    if (!found)
    {
        mmgr_line_ch(out, ' ');
        mmgr_line_put(out, args->key_word);
        mmgr_line_ch(out, ' ');
        mmgr_line_put(out, args->value_word);
    }
    return mmgr_line_ok(out) ? 1 : 0;
}
