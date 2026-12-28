// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// Catalog: PRO-x-002
//
// A page with a deposited backbone and the one from its lengths and the cells of its residues, on the same axes.
//
//   Usage:  examples/proteins/build_proteins.sh build_protein_view 1UBQ [--out build/1ubq_view.html]
//
// The page has each run of each chain with no run out of it. One line is the deposited backbone. The other is the walk
// back (protein_corpus.h) on top of it. The color of an atom is its distance from its place in the deposit. The
// distances by atom of the backbone are beside it.
//
// The numbers go into protein_view_template.html as one JSON literal. The page reads nothing else, and it opens with no
// server.
#include "ascii_persona_bitorum/ascii_persona_bitorum.h"
#include "base/arith/arith.h"
#include "cellularum_laboro/cellularum_laboro.h"
#include "memoria_operor/memoria_operor.h"

#include "../protein_corpus.h"

#define VIEW_TEMPLATE "examples/proteins/protein_view_template.html"
#define VIEW_PAGE "build/proteins/protein_view.html"
// the place of the numbers in the template
#define VIEW_MARK "/*PROTEIN_DATA*/null"
#define VIEW_PLACES 3u

static const char *const s_atoms[PROTEIN_BACKBONE] = {"N", "CA", "C"};

// The cells of one model: the terms and the points of a run, and the distance of every atom
typedef struct
{
    ProteinTerms *terms;
    ProteinPoint *built;
    double *gaps;
    unsigned int count;
    unsigned int runs;
    double sums[PROTEIN_BACKBONE];
    unsigned int counts[PROTEIN_BACKBONE];
} ViewRoom;

typedef struct
{
    double apart;
    double median;
    double worst;
    double means[PROTEIN_BACKBONE];
} ViewSummary;

unsigned long long program_pool_bytes(int count, char **words)
{
    (void)count;
    (void)words;
    return 1ULL << 27u;
}

// A number to three places with no zero at its end past the first place, as JSON of Python has it
static void view_number_put(VerbaLinea *line, double number)
{
    char cell[PROTEIN_CELL];
    VerbaLinea words = mmgr_line_over(cell, PROTEIN_CELL);
    mmgr_line_fixed(&words, number, VIEW_PLACES, 0u, EMBED_FALSE);
    (void)mmgr_line_finish(&words);
    const embed_word length = EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = cell, .cap = PROTEIN_CELL);
    const embed_word zeros =
        EMBED_CALL(cellul.span_last, CatenaFinitaCfg, .src = cell, .cap = length, .other = "0", .other_cap = 2u);
    const embed_word most = VIEW_PLACES - 1u;
    mmgr_line_put_n(line, cell, length - ((zeros < most) ? zeros : most));
}

static void view_points_put(VerbaLinea *line, const char *name, const ProteinPoint *points, unsigned int count)
{
    mmgr_line_put(line, name);
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        mmgr_line_put(line, (at != 0u) ? ",[" : "[");
        for (unsigned int axis = 0u; axis < PROTEIN_AXES; axis += 1u)
        {
            mmgr_line_put(line, (axis != 0u) ? "," : "");
            view_number_put(line, points[at].along[axis]);
        }
        mmgr_line_ch(line, ']');
    }
    mmgr_line_ch(line, ']');
}

// one run as JSON, with its distances into the room
static void view_run_put(VerbaLinea *line, const ProteinPoint *run, unsigned int count, ViewRoom *room)
{
    double *const gaps = &room->gaps[room->count];
    protein_folded(run, count, room->terms, room->built);
    mmgr_line_put(line, (room->runs != 0u) ? ",{\"atoms\":" : "{\"atoms\":");
    mmgr_line_decimal(line, count, 1u);
    view_points_put(line, ",\"deposit\":[", run, count);
    view_points_put(line, ",\"rebuilt\":[", room->built, count);
    mmgr_line_put(line, ",\"gap\":[");
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        gaps[at] = protein_apart(&room->built[at], &run[at]);
        room->sums[at % PROTEIN_BACKBONE] += gaps[at];
        room->counts[at % PROTEIN_BACKBONE] += 1u;
        mmgr_line_put(line, (at != 0u) ? "," : "");
        view_number_put(line, gaps[at]);
    }
    mmgr_line_put(line, "]}");
    room->count += count;
    room->runs += 1u;
}

static int view_gap_order(const void *left, const void *right)
{
    const double one = *(const double *)left;
    const double other = *(const double *)right;
    return (one < other) ? -1 : ((one > other) ? 1 : 0);
}

// The summary of every distance, which puts them in their order. Their room has as much again after it
static ViewSummary view_summary(ViewRoom *room, unsigned int stride)
{
    ViewSummary summary = {0};
    double squares = 0.0;
    for (unsigned int at = 0u; at < room->count; at += 1u)
    {
        squares += room->gaps[at] * room->gaps[at];
    }
    (void)EMBED_CALL(memor.sort, MemoriaCfg, .dst = room->gaps, .bytes = EMBED_SIZEOF(double),
                     .scratch = &room->gaps[stride], .count = room->count, .order = view_gap_order);
    const unsigned int middle = room->count / 2u;
    summary.apart = arith_root(squares / (double)room->count);
    summary.median =
        ((room->count % 2u) != 0u) ? room->gaps[middle] : ((room->gaps[middle - 1u] + room->gaps[middle]) / 2.0);
    summary.worst = room->gaps[room->count - 1u];
    for (unsigned int atom = 0u; atom < PROTEIN_BACKBONE; atom += 1u)
    {
        summary.means[atom] = room->sums[atom] / (double)room->counts[atom];
    }
    return summary;
}

static void view_summary_put(VerbaLinea *line, const ViewRoom *room, const ViewSummary *summary)
{
    mmgr_line_put(line, "],\"summary\":{\"runs\":");
    mmgr_line_decimal(line, room->runs, 1u);
    mmgr_line_put(line, ",\"atoms\":");
    mmgr_line_decimal(line, room->count, 1u);
    mmgr_line_put(line, ",\"rmsd\":");
    view_number_put(line, summary->apart);
    mmgr_line_put(line, ",\"median\":");
    view_number_put(line, summary->median);
    mmgr_line_put(line, ",\"worst\":");
    view_number_put(line, summary->worst);
    mmgr_line_put(line, ",\"constituent\":{");
    for (unsigned int atom = 0u; atom < PROTEIN_BACKBONE; atom += 1u)
    {
        mmgr_line_put(line, (atom != 0u) ? ",\"" : "\"");
        mmgr_line_put(line, s_atoms[atom]);
        mmgr_line_put(line, "\":");
        view_number_put(line, summary->means[atom]);
    }
    mmgr_line_put(line, "}}}");
}

// The page through the template: what is before the mark, the numbers, and what is after it
static void view_page_put(VerbaLinea *page, const ProteinText *form, unsigned long long mark, const char *code,
                          const ProteinRuns *walk, ViewRoom *room, unsigned int stride, ViewSummary *summary)
{
    const unsigned long long after = mark + EMBED_SIZEOF(VIEW_MARK) - 1ULL;
    mmgr_line_put_n(page, form->text, (embed_word)mark);
    mmgr_line_put(page, "{\"code\":\"");
    mmgr_line_put(page, code);
    mmgr_line_put(page, "\",\"title\":\"");
    mmgr_line_put(page, code);
    mmgr_line_put(page, " - deposit against the vector walk\",\"runs\":[");
    for (unsigned int run = 0u; run < walk->run_count; run += 1u)
    {
        view_run_put(page, &walk->points[walk->runs[run].first], walk->runs[run].count, room);
    }
    *summary = view_summary(room, stride);
    view_summary_put(page, room, summary);
    mmgr_line_put_n(page, &form->text[after], (embed_word)(form->size - after));
}

static void view_report_put(VerbaLinea *line, const char *path, const char *code, const ViewRoom *room,
                            const ViewSummary *summary)
{
    unsigned long long size = 0ULL;
    (void)platform_file_size(path, &size);
    mmgr_line_put(line, "wrote ");
    mmgr_line_put(line, path);
    mmgr_line_put(line, " (");
    mmgr_line_fixed(line, (double)size / 1024.0, 1u, 0u, EMBED_FALSE);
    mmgr_line_put(line, " KB)\n  ");
    mmgr_line_put(line, code);
    mmgr_line_put(line, ": ");
    mmgr_line_decimal(line, room->runs, 1u);
    mmgr_line_put(line, " run(s), ");
    mmgr_line_decimal(line, room->count, 1u);
    mmgr_line_put(line, " atoms, RMSD ");
    mmgr_line_fixed(line, summary->apart, VIEW_PLACES, 0u, EMBED_FALSE);
    mmgr_line_put(line, " A, median gap ");
    mmgr_line_fixed(line, summary->median, VIEW_PLACES, 0u, EMBED_FALSE);
    mmgr_line_put(line, " A, worst ");
    mmgr_line_fixed(line, summary->worst, VIEW_PLACES, 0u, EMBED_FALSE);
    mmgr_line_put(line, " A\n  by constituent (mean gap A):");
    for (unsigned int atom = 0u; atom < PROTEIN_BACKBONE; atom += 1u)
    {
        mmgr_line_put(line, (atom != 0u) ? "  " : " ");
        mmgr_line_put(line, s_atoms[atom]);
        mmgr_line_ch(line, ' ');
        mmgr_line_fixed(line, summary->means[atom], VIEW_PLACES, 0u, EMBED_FALSE);
    }
    mmgr_line_ch(line, '\n');
}

// The page of one model at `path`. 1, or 0 with a line for the reader
static int view_made(VerbaLinea *line, const char *code, const char *path)
{
    ProteinText model;
    ProteinText form = {0};
    ProteinRuns walk = {0};
    ViewRoom room = {0};
    ViewSummary summary = {0};
    if (!protein_model_read(line, code, &model))
    {
        return 0;
    }
    const unsigned int stride = model.atoms + 1u;
    // the cells of a run and the distances go back at the end of this call: the temporary tier
    room.terms = (ProteinTerms *)platform_cell_taken((unsigned long long)stride * EMBED_SIZEOF(ProteinTerms),
                                                     PROTEIN_PLACE, PLATFORM_TIER_TEMPORARY);
    room.built = (ProteinPoint *)platform_cell_taken((unsigned long long)stride * EMBED_SIZEOF(ProteinPoint),
                                                     PROTEIN_PLACE, PLATFORM_TIER_TEMPORARY);
    room.gaps =
        (double *)platform_cell_taken(2ULL * stride * EMBED_SIZEOF(double), PROTEIN_PLACE, PLATFORM_TIER_TEMPORARY);
    const char *why = "the pool has no room for the model";
    int ok = (room.terms != EMBED_NULL) && (room.built != EMBED_NULL) && (room.gaps != EMBED_NULL) &&
             protein_runs_taken(&model, &walk);
    if (ok)
    {
        why = "no template with a place for the numbers at " VIEW_TEMPLATE;
        const char *const mark =
            protein_text_read(VIEW_TEMPLATE, &form)
                ? EMBED_CALL(cellul.find, CatenaFinitaCfg, .src = form.text, .cap = (embed_word)form.size,
                             .other = VIEW_MARK, .other_cap = EMBED_SIZEOF(VIEW_MARK))
                : EMBED_NULL;
        protein_walk(model.text, model.size, PROTEIN_SHAPE_LEAST, &walk);
        ok = mark != EMBED_NULL;
        if (ok && (walk.run_count == 0u))
        {
            why = "no run of the backbone in the model";
            ok = 0;
        }
        PlatformFile *const file = ok ? platform_file_open(path, "wb") : EMBED_NULL;
        if (ok)
        {
            why = "the page does not write";
            ok = file != EMBED_NULL;
        }
        if (ok)
        {
            // Explicit cast of a distance inside the template
            view_page_put(platform_file_line(file), &form, (unsigned long long)(mark - form.text), code, &walk, &room,
                          stride, &summary);
            ok = platform_file_close(file) == 0;
        }
    }
    if (ok)
    {
        view_report_put(line, path, code, &room, &summary);
    }
    else
    {
        mmgr_line_put(line, why);
        mmgr_line_ch(line, '\n');
    }
    protein_text_released(&form);
    protein_runs_released(&walk);
    platform_cell_released(room.gaps, PROTEIN_PLACE);
    platform_cell_released(room.built, PROTEIN_PLACE);
    platform_cell_released(room.terms, PROTEIN_PLACE);
    protein_text_released(&model);
    return ok;
}

int program_main(int argc, char **argv)
{
    VerbaLinea *const line = platform_line_out();
    char code[PROTEIN_CODE] = {0};
    const char *path = VIEW_PAGE;
    const embed_word length =
        (argc > 1) ? EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = argv[1], .cap = PLATFORM_TEXT_TO_TERMINATOR) : 0u;
    if ((length == 0u) || (length >= PROTEIN_CODE) || (argv[1][0] == '-'))
    {
        mmgr_line_put(line, "give a PDB code, such as build_protein_view 1UBQ\n");
        return 2;
    }
    for (embed_word at = 0u; at < length; at += 1u)
    {
        // Explicit casts of one byte of the code
        code[at] = (char)EMBED_CALL(ascii.upper, AsciiCfg, .byte = (embed_u8)argv[1][at]);
    }
    for (int at = 2; (at + 1) < argc; at += 1)
    {
        if (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = argv[at], .cap = PLATFORM_TEXT_TO_TERMINATOR,
                       .other = "--out", .other_cap = PLATFORM_TEXT_TO_TERMINATOR))
        {
            path = argv[at + 1];
        }
    }
    return view_made(line, code, path) ? 0 : 1;
}
