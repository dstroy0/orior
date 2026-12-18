// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// arto_sieve.c: `arto -N`, the sieve of the set N* over one source. The user asked for a report before any file
// format. The run thus writes no file, and the crystal stays as it is until the sieve shows a gain on real sets.
//
// The source comes in as the compress reads it. The coder kcr prices the crystal of its samples, the first count of the
// sieve. Each reader then reads its term from the field as it stands, after the terms kept before it. The coder prices
// the term and the rest apart, each as a crystal of its own, head and all. The offer adds the two bytes of the shift. A
// kept term stays out of the field, and a term the sieve passes over goes back at once.
//
// No other coder takes part. The crystal codes with kcr alone, and a term thus earns its place only against kcr. Last,
// the run restores the kept terms, last first, and compares each sample with the source. The strip is a bijection in
// the lane (Strip.lean), and the compare checks it on the set itself
#include "arto_sieve.h"
#include "../../includes/entry/entry_crystal.h"
#include "../../includes/instrument/noise_catalog/noise_catalog.h"
#include "../../includes/platform/platform.h"
#include "memoria_operor/memoria_operor.h"

#define ARTO_SIEVE_PLACE platform_place_g_program_owner
#define ARTO_SIEVE_LINE_BYTES 2048u
#define ARTO_SIEVE_READERS 4u
#define ARTO_SIEVE_NAMED_MOST 4u
// the bytes of a term's shift, one word of the lane
#define ARTO_SIEVE_LEVEL_BYTES 2ULL

// A reader and the places in the catalog of the categories that its term stands for. Each of those categories has a
// term of the reader's shape. Several categories share one term where no reading of the frames can tell them apart
typedef struct
{
    const char *name;
    unsigned int shape;
    unsigned int axis;
    unsigned int named[ARTO_SIEVE_NAMED_MOST];
    unsigned int named_count;
} ArtoSieveReader;

// The places in the catalog. The page stands for 1 dark current level, 17 DSNU, 23 a constant region and 24 dim z
// correlation. The depths stand for 7 row bands and 8 column bands. The scalar stands for 26 the bump of the whole
// sample, 33 a drift and 36 periodic interference
static const ArtoSieveReader arto_sieve_readers[ARTO_SIEVE_READERS] = {
    {"the mean image", NOISE_SHAPE_PAGE, 0u, {1u, 17u, 23u, 24u}, 4u},
    {"the row bands", NOISE_SHAPE_DEPTH, NOISE_AXIS_ROW, {7u, 0u, 0u, 0u}, 1u},
    {"the column bands", NOISE_SHAPE_DEPTH, NOISE_AXIS_COLUMN, {8u, 0u, 0u, 0u}, 1u},
    {"the level of each frame", NOISE_SHAPE_SCALAR, NOISE_AXIS_FRAME, {26u, 33u, 36u, 0u}, 3u},
};

// The state of one run. `values` holds each reader's term until the rebuild, since a kept term must come back last
// first. `coded` holds the rounded means of a term, the form that kcr prices. `paid` holds the bytes of the kept terms
typedef struct
{
    NoiseField field;
    unsigned long long paid;
    unsigned short *source;
    unsigned short *coded;
    unsigned short *values[ARTO_SIEVE_READERS];
    unsigned long long counts[ARTO_SIEVE_READERS];
    NoiseTerm terms[ARTO_SIEVE_READERS];
    unsigned int kept[ARTO_SIEVE_READERS];
    NoiseSieve sieve;
    EngineError error;
} ArtoSieveRun;

static void arto_sieve_said(int errors, VerbaLinea *line)
{
    if (mmgr_line_ok(line))
    {
        const size_t length = mmgr_line_finish(line);
        platform_terminal_write(errors, line->out, length);
    }
}

static void arto_sieve_failed(const char *source, const char *what)
{
    char text[ARTO_SIEVE_LINE_BYTES];
    VerbaLinea line = mmgr_line_over(text, sizeof(text));
    mmgr_line_put(&line, "arto: ");
    mmgr_line_put(&line, source);
    mmgr_line_put(&line, ": ");
    mmgr_line_put(&line, what);
    mmgr_line_ch(&line, '\n');
    arto_sieve_said(1, &line);
}

// the bytes of the crystal of `lanes` over `extent`, head and all, as krep writes it
static int arto_sieve_priced(const unsigned short *lanes, const unsigned long long extent[4], unsigned long long *bytes,
                             EngineError *error)
{
    CompressionCells cells;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &cells, .bytes = sizeof(cells), .val = 0);
    EngineStream stream;
    unsigned int floors = 0u;
    const int ok = entry_iapx_encode(lanes, extent, 1u, &cells, &stream, &floors, error);
    if (ok != 0)
    {
        *bytes = krep_crystal_bytes(&stream, NULL);
    }
    compression_cells_release(&cells);
    return ok;
}

// The extent of a reader's term as kcr codes it. A page codes as one image, and a depth as its lines in each frame. A
// scalar codes as one row of the frames' values
static void arto_sieve_term_extent(const ArtoSieveReader *reader, const NoiseField *field, unsigned long long extent[4])
{
    extent[0] = 1ULL;
    extent[1] = 1ULL;
    extent[2] = 1ULL;
    extent[3] = field->frames;
    if (reader->shape == NOISE_SHAPE_PAGE)
    {
        extent[2] = field->rows;
        extent[3] = field->columns;
    }
    else if (reader->shape == NOISE_SHAPE_DEPTH)
    {
        extent[0] = field->frames;
        extent[2] = (reader->axis == NOISE_AXIS_ROW) ? field->rows : 1ULL;
        extent[3] = (reader->axis == NOISE_AXIS_ROW) ? 1ULL : field->columns;
    }
}

static void arto_sieve_names(VerbaLinea *line, const ArtoSieveReader *reader)
{
    mmgr_line_put(line, " (");
    for (unsigned int at = 0u; at < reader->named_count; at += 1u)
    {
        mmgr_line_put(line, (at == 0u) ? "" : "; ");
        mmgr_line_put(line, noise_catalog[reader->named[at]].name);
    }
    mmgr_line_put(line, ")");
}

// One reader's offer: its term read, priced, stripped, and the rest priced. A term the sieve passes over goes back.
//
// The reader reads the rounded means with a level of 0, the form that the coder prices. The term then adds the
// least sample less those means. The rest's least sample is thus 0, and no sample of the rest wraps below 0. A
// constant on every sample costs the coder no byte, and so the shift changes no count but a wrap's
static int arto_sieve_offer(ArtoSieveRun *run, unsigned int at)
{
    const ArtoSieveReader *const reader = &arto_sieve_readers[at];
    const int read = (reader->shape == NOISE_SHAPE_PAGE)
                         ? noise_page_read(&run->field, 0u, run->values[at], ARTO_SIEVE_PLACE)
                         : noise_depth_read(&run->field, reader->axis, 0u, run->values[at], ARTO_SIEVE_PLACE);
    run->terms[at] = (NoiseTerm){.shape = reader->shape, .axis = reader->axis, .values = run->values[at]};
    long long lowest = 0LL;
    if ((read == 0) || (noise_term_lowest(&run->field, &run->terms[at], &lowest) == 0))
    {
        return 0;
    }
    for (unsigned long long value = 0ULL; value < run->counts[at]; value += 1ULL)
    {
        run->coded[value] = run->values[at][value];
        run->values[at][value] = (unsigned short)(run->values[at][value] + (unsigned short)lowest);
    }
    unsigned long long term_extent[4];
    arto_sieve_term_extent(reader, &run->field, term_extent);
    unsigned long long term_bytes = 0ULL;
    unsigned long long rest_bytes = 0ULL;
    const unsigned long long field_extent[4] = {run->field.frames, 1ULL, run->field.rows, run->field.columns};
    if ((arto_sieve_priced(run->coded, term_extent, &term_bytes, &run->error) == 0) ||
        (noise_term_stripped(&run->field, &run->terms[at]) == 0) ||
        (arto_sieve_priced(run->field.samples, field_extent, &rest_bytes, &run->error) == 0))
    {
        return 0;
    }
    // The set's count holds every kept term's crystal as well as the rest. An offer without them would hold less than
    // the set costs. The sieve would then keep a strip that adds bytes
    const unsigned long long held = run->sieve.held;
    const unsigned long long own = term_bytes + ARTO_SIEVE_LEVEL_BYTES;
    const unsigned long long offer = run->paid + own + rest_bytes;
    const int kept = noise_sieve_offered(&run->sieve, offer);
    if (kept == 0)
    {
        (void)noise_term_restored(&run->field, &run->terms[at]);
    }
    run->paid += (kept != 0) ? own : 0ULL;
    char text[ARTO_SIEVE_LINE_BYTES];
    VerbaLinea line = mmgr_line_over(text, sizeof(text));
    mmgr_line_put(&line, "  ");
    mmgr_line_put(&line, reader->name);
    arto_sieve_names(&line, reader);
    mmgr_line_put(&line, ": the term ");
    mmgr_line_decimal(&line, term_bytes, 1u);
    mmgr_line_put(&line, " bytes and the rest ");
    mmgr_line_decimal(&line, rest_bytes, 1u);
    mmgr_line_put(&line, ", the terms kept before ");
    mmgr_line_decimal(&line, offer - own - rest_bytes, 1u);
    mmgr_line_put(&line, ", in all ");
    mmgr_line_decimal(&line, offer, 1u);
    mmgr_line_put(&line, " against ");
    mmgr_line_decimal(&line, held, 1u);
    mmgr_line_put(&line, kept ? ": kept\n" : ": passed over\n");
    arto_sieve_said(0, &line);
    return 1;
}

// the categories with a term of their own that no reader reads yet: the scale strips and the coordinates
static void arto_sieve_unread(void)
{
    char text[ARTO_SIEVE_LINE_BYTES];
    VerbaLinea line = mmgr_line_over(text, sizeof(text));
    mmgr_line_put(&line, "  no reader yet:");
    unsigned int listed = 0u;
    for (unsigned int place = 0u; place < NOISE_CATALOG_COUNT; place += 1u)
    {
        int read = noise_catalog[place].shape == NOISE_SHAPE_NONE;
        for (unsigned int at = 0u; at < ARTO_SIEVE_READERS; at += 1u)
        {
            for (unsigned int named = 0u; named < arto_sieve_readers[at].named_count; named += 1u)
            {
                read = read || (arto_sieve_readers[at].named[named] == place);
            }
        }
        if (read == 0)
        {
            mmgr_line_put(&line, (listed == 0u) ? " " : "; ");
            mmgr_line_put(&line, noise_catalog[place].name);
            listed += 1u;
        }
    }
    mmgr_line_ch(&line, '\n');
    arto_sieve_said(0, &line);
}

// the kept terms back into the field, last first, and the count of the samples that differ from the source
static unsigned long long arto_sieve_rebuilt(ArtoSieveRun *run, unsigned long long lanes)
{
    for (unsigned int at = run->sieve.kept_count; at > 0u; at -= 1u)
    {
        (void)noise_term_restored(&run->field, &run->terms[run->kept[at - 1u]]);
    }
    unsigned long long differ = 0ULL;
    for (unsigned long long lane = 0ULL; lane < lanes; lane += 1ULL)
    {
        differ += (run->field.samples[lane] != run->source[lane]) ? 1ULL : 0ULL;
    }
    return differ;
}

static void arto_sieve_ended(const char *source, const ArtoSieveRun *run, unsigned long long start,
                             unsigned long long lanes, unsigned long long differ)
{
    char text[ARTO_SIEVE_LINE_BYTES];
    VerbaLinea line = mmgr_line_over(text, sizeof(text));
    mmgr_line_put(&line, source);
    mmgr_line_put(&line, ": the sieve ends at ");
    mmgr_line_decimal(&line, run->sieve.held, 1u);
    mmgr_line_put(&line, " bytes against ");
    mmgr_line_decimal(&line, start, 1u);
    mmgr_line_put(&line, ", with ");
    mmgr_line_decimal(&line, run->sieve.kept_count, 1u);
    mmgr_line_put(&line, " terms kept. The restore gives ");
    mmgr_line_decimal(&line, lanes - differ, 1u);
    mmgr_line_put(&line, " of ");
    mmgr_line_decimal(&line, lanes, 1u);
    mmgr_line_put(&line, " samples back\n");
    arto_sieve_said(0, &line);
}

// The cells of the run, on the temporary tier above the source's lanes. They go back last first, the order that the
// temporary tier keeps
static int arto_sieve_cells(ArtoSieveRun *run, unsigned long long lanes)
{
    const NoiseField *const field = &run->field;
    run->counts[0] = (unsigned long long)field->rows * field->columns;
    run->counts[1] = (unsigned long long)field->frames * field->rows;
    run->counts[2] = (unsigned long long)field->frames * field->columns;
    run->counts[3] = field->frames;
    unsigned long long most = 0ULL;
    for (unsigned int at = 0u; at < ARTO_SIEVE_READERS; at += 1u)
    {
        most = (run->counts[at] > most) ? run->counts[at] : most;
    }
    run->source = (unsigned short *)platform_cell_taken(lanes * sizeof(unsigned short), ARTO_SIEVE_PLACE,
                                                        PLATFORM_TIER_TEMPORARY);
    run->coded = (run->source != NULL) ? (unsigned short *)platform_cell_taken(
                                             most * sizeof(unsigned short), ARTO_SIEVE_PLACE, PLATFORM_TIER_TEMPORARY)
                                       : NULL;
    int ok = run->coded != NULL;
    for (unsigned int at = 0u; at < ARTO_SIEVE_READERS; at += 1u)
    {
        run->values[at] = ok ? (unsigned short *)platform_cell_taken(run->counts[at] * sizeof(unsigned short),
                                                                     ARTO_SIEVE_PLACE, PLATFORM_TIER_TEMPORARY)
                             : NULL;
        ok = ok && (run->values[at] != NULL);
    }
    if (ok)
    {
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = run->source, .src = field->samples,
                   .bytes = (size_t)lanes * sizeof(unsigned short));
    }
    return ok;
}

static void arto_sieve_cells_released(ArtoSieveRun *run)
{
    for (unsigned int at = ARTO_SIEVE_READERS; at > 0u; at -= 1u)
    {
        platform_cell_released(run->values[at - 1u], ARTO_SIEVE_PLACE);
    }
    platform_cell_released(run->coded, ARTO_SIEVE_PLACE);
    platform_cell_released(run->source, ARTO_SIEVE_PLACE);
}

int arto_sieve(const char *source, const char *member, const char *axes, unsigned int channel)
{
    ArtoSieveRun run;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &run, .bytes = sizeof(run), .val = 0);
    EngineSideBytes side;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &side, .bytes = sizeof(side), .val = 0);
    EngineParent parent;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &parent, .bytes = sizeof(parent), .val = 0);
    unsigned long long lane_offset = 0ULL;
    const EngineSourceRequest request = {.path = source,
                                         .member = member,
                                         .axes = axes,
                                         .channel = channel,
                                         .side = &side,
                                         .lane_offset = &lane_offset,
                                         .parent = &parent,
                                         .error = &run.error};
    unsigned long long extent[4] = {0ULL, 0ULL, 0ULL, 0ULL};
    unsigned short *lanes = NULL;
    if (engine_source_read(&request, extent, &lanes) != 0L)
    {
        krep_side_release(&side);
        arto_sieve_failed(source, "not read");
        return 0;
    }
    const unsigned long long count = entry_lanes(extent);
    // A wide element lays its planes of 16 bits along t, each a tower of its own. A term across those planes would mix
    // the words of one sample, and so the sieve takes an element of one plane alone
    const int narrow = entry_parent_planes(parent.element) == 1u;
    run.field = (NoiseField){.samples = lanes,
                             .frames = (unsigned int)(extent[0] * extent[1]),
                             .rows = (unsigned int)extent[2],
                             .columns = (unsigned int)extent[3]};
    const unsigned long long field_extent[4] = {run.field.frames, 1ULL, run.field.rows, run.field.columns};
    unsigned long long start = 0ULL;
    int ok = narrow && (count != 0ULL) && arto_sieve_cells(&run, count) &&
             arto_sieve_priced(lanes, field_extent, &start, &run.error);
    run.sieve = (NoiseSieve){.held = start, .kept = run.kept, .kept_count = 0u, .offered = 0u};
    if (ok)
    {
        char text[ARTO_SIEVE_LINE_BYTES];
        VerbaLinea line = mmgr_line_over(text, sizeof(text));
        mmgr_line_put(&line, source);
        mmgr_line_put(&line, ": ");
        mmgr_line_decimal(&line, run.field.frames, 1u);
        mmgr_line_put(&line, " frames of ");
        mmgr_line_decimal(&line, run.field.rows, 1u);
        mmgr_line_put(&line, " rows and ");
        mmgr_line_decimal(&line, run.field.columns, 1u);
        mmgr_line_put(&line, " columns, and the crystal of kcr takes ");
        mmgr_line_decimal(&line, start, 1u);
        mmgr_line_put(&line, " bytes\n");
        arto_sieve_said(0, &line);
    }
    for (unsigned int at = 0u; ok && (at < ARTO_SIEVE_READERS); at += 1u)
    {
        ok = arto_sieve_offer(&run, at);
    }
    if (ok)
    {
        arto_sieve_unread();
        const unsigned long long differ = arto_sieve_rebuilt(&run, count);
        arto_sieve_ended(source, &run, start, count, differ);
        ok = differ == 0ULL;
    }
    else
    {
        arto_sieve_failed(source, narrow ? "the sieve failed" : "-N takes an element of 16 bits or fewer");
    }
    arto_sieve_cells_released(&run);
    platform_cell_released(lanes, ARTO_SIEVE_PLACE);
    krep_side_release(&side);
    return ok;
}
