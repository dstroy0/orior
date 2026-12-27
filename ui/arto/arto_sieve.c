// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// arto_sieve.c: `arto -N`, the sieve of the set N* over one source. The user asked for a report before any file
// format. The run thus writes no file, and the crystal stays as it is until the sieve shows a gain on real sets.
//
// The source comes in as the compress reads it. The coder kcr prices the crystal of its samples, the first count of the
// sieve. A reader takes its term out of the field. The coder then prices the term and the rest apart, each as a
// crystal of its own, head and all. A term of a few words, such as a step, pays its words as they are.
//
// The run goes in two passes. The first offers each reader alone against the source, and so it prices each category
// on its own. The second, the sieve, offers the readers that paid alone, the one that paid most first. Each reads
// the field as it stands, after the terms kept before it. A kept term stays out, and a term the sieve passes over goes
// back at once. On ccd_light the order of the catalog let a small gain bar a larger one (the ledger, 18 December).
//
// No other coder takes part. The crystal codes with kcr alone, and a term thus earns its place only against kcr. Last,
// the run restores the kept terms, last first, and compares each sample with the source. Each strip is a bijection
// (Strip.lean), and the compare checks it on the set itself
#include "arto_sieve.h"
#include "../../includes/codecs/kcr/compression.h"
#include "../../includes/compute/entry/entry_crystal.h"
#include "../../includes/compute/instrument/noise_catalog/noise_catalog.h"
#include "../../includes/platform/platform.h"
#include "memoria_operor/memoria_operor.h"

#define ARTO_SIEVE_PLACE platform_place_g_program_owner
#define ARTO_SIEVE_LINE_BYTES 2048u
#define ARTO_SIEVE_READERS 13u
#define ARTO_SIEVE_NAMED_MOST 4u
// the bytes of a term's shift, one word of the lane
#define ARTO_SIEVE_LEVEL_BYTES 2ULL
// the bytes of a step, its least value and its step, and of a count of ranks or points
#define ARTO_SIEVE_STEP_BYTES 4ULL
#define ARTO_SIEVE_COUNT_BYTES 8ULL
#define ARTO_SIEVE_LANE_VALUES 65536u
// A coordinate term holds at most one point for each 16 samples. Past that, the points cost more than the rest that
// they leave, since a point takes four words where a sample takes one
#define ARTO_SIEVE_POINTS_SHARE 16ULL
// the words of a point as kcr prices it: its address after the last point's in three words, and its value
#define ARTO_SIEVE_POINT_PLANES 4u
// The side of the color mosaic that the readers of sites take. Each of the 40 camera raws that LibRaw read holds a
// Bayer mosaic (the ledger, "The sieve over 40 camera raws")
#define ARTO_SIEVE_MOSAIC_SIDE 2u
#define ARTO_SIEVE_MOSAIC_SITES (ARTO_SIEVE_MOSAIC_SIDE * ARTO_SIEVE_MOSAIC_SIDE)
// The bands of rows that rank their samples apart. On HST ACS and Keck LRIS 16 bands took the least of 4 to 32 (the
// ledger, "Seven noise categories and the readout of a detector")
#define ARTO_SIEVE_RANK_BANDS 16u
// The columns of the rows that hold the tables of the ranks for the coder. The tables of Keck LRIS took kcr 1,024,576
// KB in one row, and 6,160 KB in rows of 32. Widths from 16 to 64 came within 104 bytes of each other on five sets
#define ARTO_SIEVE_TABLE_COLUMNS 32u
// The counts of outputs that the reader tries, 1 to 16 by doubles, and the counts of integrations, 2 to 4. A source
// whose t and z axes both pass 1 names its integrations itself, one for each t
#define ARTO_SIEVE_OUTPUTS_MOST 16u
#define ARTO_SIEVE_OUTPUT_COLUMNS_LEAST 16u
#define ARTO_SIEVE_INTEGRATIONS_LEAST 2u
#define ARTO_SIEVE_INTEGRATIONS_MOST 4u
// The count of the parts goes by the price of a crop. The crop takes this share of the rows from the middle of each
// frame, and at least so many rows. A full price of each count would cost as much time as every other reader together
#define ARTO_SIEVE_CROP_SHARE 8u
#define ARTO_SIEVE_CROP_ROWS_LEAST 64u

// the kinds of reader
#define ARTO_READ_TERM 0u
#define ARTO_READ_STEP 1u
#define ARTO_READ_RANKS 2u
#define ARTO_READ_CLIPS 3u
#define ARTO_READ_IMPULSES 4u
#define ARTO_READ_SITE_RANKS 5u
#define ARTO_READ_REMAINDERS 6u
#define ARTO_READ_OUTPUTS 7u
#define ARTO_READ_INTEGRATIONS 8u
#define ARTO_READ_BAND_RANKS 9u

// the answers of a read: a failure, a term that changes nothing, and a term taken out of the field
#define ARTO_READ_FAILED 0
#define ARTO_READ_EMPTY 1
#define ARTO_READ_TAKEN 2

// A reader and the places in the catalog of the categories that its term stands for. Several categories share one
// term where no reading of the frames can tell them apart
typedef struct
{
    const char *name;
    unsigned int kind;
    unsigned int shape;
    unsigned int axis;
    unsigned int named[ARTO_SIEVE_NAMED_MOST];
    unsigned int named_count;
} ArtoSieveReader;

// The places in the catalog. The page stands for 1 dark current level, 17 DSNU, 23 a constant region and 24 dim z
// correlation. The depths stand for 7 row bands and 8 column bands. The scalar stands for 26 the bump of the whole
// sample, 33 a drift and 36 periodic interference. The step stands for 14 gain, and the ranks for 25 a transfer curve
// that bends. The clips stand for 22 clipped samples, and the impulses for 31 impulses and 10 clock-induced charge.
//
// The ranks at each site stand for 25 too, a curve for each color of the mosaic. The step with its remainders stands
// for 14 too, a gain that most sites keep. The bands of the outputs stand for 37, the 1/f bands of each output. The
// image of each integration stands for 39, the reset that its reads share. The ranks in bands of rows stand for 25
static const ArtoSieveReader arto_sieve_readers[ARTO_SIEVE_READERS] = {
    {"the mean image", ARTO_READ_TERM, NOISE_SHAPE_PAGE, 0u, {1u, 17u, 23u, 24u}, 4u},
    {"the row bands", ARTO_READ_TERM, NOISE_SHAPE_DEPTH, NOISE_AXIS_ROW, {7u, 0u, 0u, 0u}, 1u},
    {"the column bands", ARTO_READ_TERM, NOISE_SHAPE_DEPTH, NOISE_AXIS_COLUMN, {8u, 0u, 0u, 0u}, 1u},
    {"the level of each frame", ARTO_READ_TERM, NOISE_SHAPE_SCALAR, NOISE_AXIS_FRAME, {26u, 33u, 36u, 0u}, 3u},
    {"the common step", ARTO_READ_STEP, NOISE_SHAPE_SCALAR, 0u, {14u, 0u, 0u, 0u}, 1u},
    {"the ranks of the values", ARTO_READ_RANKS, NOISE_SHAPE_PAGE, 0u, {25u, 0u, 0u, 0u}, 1u},
    {"the clipped samples", ARTO_READ_CLIPS, NOISE_SHAPE_COORDINATE, 0u, {22u, 0u, 0u, 0u}, 1u},
    {"the impulses", ARTO_READ_IMPULSES, NOISE_SHAPE_COORDINATE, 0u, {31u, 10u, 0u, 0u}, 2u},
    {"the ranks at each site of the mosaic", ARTO_READ_SITE_RANKS, NOISE_SHAPE_PAGE, 0u, {25u, 0u, 0u, 0u}, 1u},
    {"the step with its remainders", ARTO_READ_REMAINDERS, NOISE_SHAPE_PAGE, 0u, {14u, 0u, 0u, 0u}, 1u},
    {"the row bands of each output", ARTO_READ_OUTPUTS, NOISE_SHAPE_DEPTH, NOISE_AXIS_ROW, {37u, 0u, 0u, 0u}, 1u},
    {"the image of each integration", ARTO_READ_INTEGRATIONS, NOISE_SHAPE_PAGE, 0u, {39u, 0u, 0u, 0u}, 1u},
    {"the ranks in bands of rows", ARTO_READ_BAND_RANKS, NOISE_SHAPE_PAGE, 0u, {25u, 0u, 0u, 0u}, 1u},
};

// The state of one run. Each reader keeps its term until the rebuild, since a kept term must come back last first.
// `coded` holds a term in the form that kcr prices. `paid` holds the bytes of the kept terms
typedef struct
{
    NoiseField field;
    unsigned long long paid;
    unsigned short top;
    unsigned short *source;
    unsigned short *coded;
    unsigned short *values[ARTO_SIEVE_READERS];
    unsigned long long counts[ARTO_SIEVE_READERS];
    NoiseTerm terms[ARTO_SIEVE_READERS];
    unsigned short least;
    unsigned short step;
    unsigned short *ranks;
    unsigned int rank_count;
    // the tables of the sites, each from its site times NOISE_SITE_VALUES, and their counts
    unsigned short *site_ranks;
    unsigned int site_counts[ARTO_SIEVE_MOSAIC_SITES];
    // the tables of the bands of rows, as those of the sites
    unsigned short *band_ranks;
    unsigned int band_counts[ARTO_SIEVE_RANK_BANDS];
    unsigned int bands;
    // The parts of the term that a reader of parts took last. `integrations` is the count that the axes name, or 0
    unsigned int parts[ARTO_SIEVE_READERS];
    unsigned int integrations;
    // the crop that picks the count of the parts, with room for `crop_rows` rows of each frame
    unsigned short *crop;
    unsigned int crop_rows;
    // a remainder for each sample, over the least and the step that the remainders' reader took
    unsigned short *remainders;
    unsigned short remainder_least;
    unsigned short remainder_step;
    NoisePoint *points[ARTO_SIEVE_READERS];
    unsigned long long room;
    unsigned long long alone[ARTO_SIEVE_READERS];
    unsigned int order[ARTO_SIEVE_READERS];
    unsigned int ordered;
    unsigned int kept[ARTO_SIEVE_READERS];
    NoiseSieve sieve;
    EngineError error;
} ArtoSieveRun;

static void arto_sieve_said(int errors, VerbaLinea *line)
{
    if (mmgr_line_ok(line))
    {
        const embed_word length = mmgr_line_finish(line);
        platform_terminal_write(errors, line->out, length);
    }
}

static void arto_sieve_failed(const char *source, const char *what)
{
    char text[ARTO_SIEVE_LINE_BYTES];
    VerbaLinea line = mmgr_line_over(text, EMBED_SIZEOF(text));
    mmgr_line_put(&line, "arto: ");
    mmgr_line_put(&line, source);
    mmgr_line_put(&line, ": ");
    mmgr_line_put(&line, what);
    mmgr_line_ch(&line, '\n');
    arto_sieve_said(1, &line);
}

// The bytes of the crystal of `lanes` over `extent`, head and all, as krep writes it. Each of `planes` along t is a
// tower of its own. Each form counts the bytes of its code alone, and so no cell holds a code
static int arto_sieve_priced(const unsigned short *lanes, const unsigned long long extent[4], unsigned int planes,
                             unsigned long long *bytes, EngineError *error)
{
    EngineStream stream;
    unsigned int floors = 0u;
    unsigned int kept = 0u;
    int ok = entry_iapx_encode(lanes, extent, planes, EMBED_NULL, &stream, &floors, error);
    // The flat form is one job of the coder, on one core. The workers of the byte form thus code beside it
    const unsigned long long raw = 2ULL * extent[0] * extent[1] * extent[2] * extent[3];
    // Explicit cast reads the lanes as their bytes, low byte first, as this host orders them
    CompressionBytesInput input = {(const unsigned char *)lanes, raw, EMBED_NULL, ~0ULL};
    CompressionBytesPending pending = {EMBED_NULL};
    ok = ok && compression_bytes_begun(&input, 1u, &pending, error);
    ok = ok && entry_iapx_formed(lanes, planes, ENTRY_FORM_WORDS | ENTRY_FORM_FLAT, EMBED_NULL, EMBED_NULL, &stream,
                                 &kept, error);
    // the end runs after a failure too, as its workers read the lanes
    ok = compression_bytes_ended(&pending, error) && ok;
    const EntryBytesAhead ahead = {EMBED_NULL, input.length};
    ok = ok && entry_iapx_formed(lanes, planes, ENTRY_FORM_WORDS | ENTRY_FORM_BYTES | ENTRY_FORM_RAW, &ahead,
                                 EMBED_NULL, &stream, &kept, error);
    if (ok != 0)
    {
        *bytes = krep_crystal_bytes(&stream, EMBED_NULL);
    }
    return ok;
}

static int arto_sieve_field_priced(const NoiseField *field, unsigned long long *bytes, EngineError *error)
{
    const unsigned long long extent[4] = {field->frames, 1ULL, field->rows, field->columns};
    return arto_sieve_priced(field->samples, extent, 1u, bytes, error);
}

static int arto_sieve_rest_priced(ArtoSieveRun *run, unsigned long long *bytes)
{
    return arto_sieve_field_priced(&run->field, bytes, &run->error);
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

// A page, a depth or a scalar. The reader reads the rounded means with a level of 0, the form that the coder prices.
// The term then adds the least sample less those means. The rest's least sample is thus 0, and no sample of the rest
// wraps below 0. A constant on every sample costs the coder no byte, and so the shift changes no count but a wrap's
static int arto_sieve_term_read(ArtoSieveRun *run, unsigned int at, unsigned long long *own)
{
    const ArtoSieveReader *const reader = &arto_sieve_readers[at];
    const int read = (reader->shape == NOISE_SHAPE_PAGE)
                         ? noise_page_read(&run->field, 0u, run->values[at], ARTO_SIEVE_PLACE)
                         : noise_depth_read(&run->field, reader->axis, 0u, run->values[at], ARTO_SIEVE_PLACE);
    run->terms[at] = (NoiseTerm){.shape = reader->shape, .axis = reader->axis, .values = run->values[at]};
    long long lowest = 0LL;
    if ((read == 0) || (noise_term_lowest(&run->field, &run->terms[at], &lowest) == 0))
    {
        return ARTO_READ_FAILED;
    }
    for (unsigned long long value = 0ULL; value < run->counts[at]; value += 1ULL)
    {
        run->coded[value] = run->values[at][value];
        run->values[at][value] = (unsigned short)(run->values[at][value] + (unsigned short)lowest);
    }
    unsigned long long extent[4];
    arto_sieve_term_extent(reader, &run->field, extent);
    unsigned long long bytes = 0ULL;
    if ((arto_sieve_priced(run->coded, extent, 1u, &bytes, &run->error) == 0) ||
        (noise_term_stripped(&run->field, &run->terms[at]) == 0))
    {
        return ARTO_READ_FAILED;
    }
    *own = bytes + ARTO_SIEVE_LEVEL_BYTES;
    return ARTO_READ_TAKEN;
}

// The step: a least value of 0 and a step of 1 map each sample to itself, and the reader then offers nothing
static int arto_sieve_step_read(ArtoSieveRun *run, unsigned long long *own)
{
    if (noise_step_read(&run->field, 1u, &run->least, &run->step) == 0)
    {
        return ARTO_READ_FAILED;
    }
    if ((run->least == 0u) && (run->step == 1u))
    {
        return ARTO_READ_EMPTY;
    }
    if (noise_step_stripped(&run->field, run->least, run->step) == 0)
    {
        return ARTO_READ_FAILED;
    }
    *own = ARTO_SIEVE_STEP_BYTES;
    return ARTO_READ_TAKEN;
}

// A table of ranks into `coded` from `total` on: each value less the one before it, and the first as it is. The values
// rise, and so no step wraps (Ranks.lean, table_gaps_restore). The answer is the total after it
static unsigned long long arto_sieve_table_stepped(unsigned short *coded, unsigned long long total,
                                                   const unsigned short *table, unsigned int count)
{
    unsigned int before = 0u;
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        coded[total + at] = (unsigned short)(table[at] - before);
        before = table[at];
    }
    return total + count;
}

// The price of the `total` steps in run->coded, in rows of ARTO_SIEVE_TABLE_COLUMNS. A step of 1 fills the last row, as
// most steps are 1. The words of the counts tell the fill from the tables
static int arto_sieve_tables_priced(ArtoSieveRun *run, unsigned long long total, unsigned long long *bytes)
{
    const unsigned long long rows = (total + ARTO_SIEVE_TABLE_COLUMNS - 1ULL) / ARTO_SIEVE_TABLE_COLUMNS;
    for (unsigned long long at = total; at < (rows * ARTO_SIEVE_TABLE_COLUMNS); at += 1ULL)
    {
        run->coded[at] = 1u;
    }
    const unsigned long long extent[4] = {1ULL, 1ULL, rows, ARTO_SIEVE_TABLE_COLUMNS};
    return arto_sieve_priced(run->coded, extent, 1u, bytes, &run->error);
}

// The ranks: a field whose values run from 0 with no gap maps each sample to itself, and the reader offers nothing.
// The values come in order and differ, and so the last of them names that case alone
static int arto_sieve_ranks_read(ArtoSieveRun *run, unsigned long long *own)
{
    if (noise_ranks_read(&run->field, 1u, run->ranks, &run->rank_count, ARTO_SIEVE_PLACE) == 0)
    {
        return ARTO_READ_FAILED;
    }
    if (run->ranks[run->rank_count - 1u] == (run->rank_count - 1u))
    {
        return ARTO_READ_EMPTY;
    }
    const unsigned long long total = arto_sieve_table_stepped(run->coded, 0ULL, run->ranks, run->rank_count);
    unsigned long long bytes = 0ULL;
    if ((arto_sieve_tables_priced(run, total, &bytes) == 0) ||
        (noise_ranks_stripped(&run->field, 1u, run->ranks, &run->rank_count, ARTO_SIEVE_PLACE) == 0))
    {
        return ARTO_READ_FAILED;
    }
    *own = bytes + ARTO_SIEVE_COUNT_BYTES;
    return ARTO_READ_TAKEN;
}

// The pages as kcr codes them, into `coded`: the first as it is, and each later one less the page before it. Two
// images of one scene differ by their resets alone, and the difference codes in fewer bytes than the image. Each
// difference shifts by its least, and so it wraps at 0 nowhere
static void arto_sieve_pages_coded(unsigned short *coded, const unsigned short *pages, unsigned long long plane,
                                   unsigned int parts)
{
    for (unsigned long long at = 0ULL; at < plane; at += 1ULL)
    {
        coded[at] = pages[at];
    }
    for (unsigned int part = 1u; part < parts; part += 1u)
    {
        const unsigned short *const page = &pages[part * plane];
        const unsigned short *const before = page - plane;
        int least = 65535;
        for (unsigned long long at = 0ULL; at < plane; at += 1ULL)
        {
            const int step = (int)page[at] - (int)before[at];
            least = (step < least) ? step : least;
        }
        for (unsigned long long at = 0ULL; at < plane; at += 1ULL)
        {
            coded[(part * plane) + at] = (unsigned short)((int)page[at] - (int)before[at] - least);
        }
    }
}

// A term of `parts` parts out of `field`, the run's field or its crop. The values shift by the least of the
// rest, as arto_sieve_term_read shifts them. The pages code as towers of their own along t, each with a shift of one
// word. The bands of the outputs code as the lines of each frame
static int arto_sieve_parts_taken(ArtoSieveRun *run, NoiseField *field, unsigned int at, unsigned int parts,
                                  unsigned long long *own)
{
    const int pages = arto_sieve_readers[at].kind == ARTO_READ_INTEGRATIONS;
    const unsigned long long plane = (unsigned long long)field->rows * field->columns;
    const unsigned long long count =
        pages ? (parts * plane) : ((unsigned long long)field->frames * field->rows * parts);
    unsigned short *const values = run->values[at];
    const int read =
        pages ? noise_pages_read(field, parts, values, ARTO_SIEVE_PLACE) : noise_row_medians_read(field, parts, values);
    run->terms[at] = (NoiseTerm){
        .shape = arto_sieve_readers[at].shape, .axis = arto_sieve_readers[at].axis, .parts = parts, .values = values};
    long long lowest = 0LL;
    if ((read == 0) || (noise_term_lowest(field, &run->terms[at], &lowest) == 0))
    {
        return 0;
    }
    if (pages)
    {
        arto_sieve_pages_coded(run->coded, values, plane, parts);
    }
    for (unsigned long long value = 0ULL; value < count; value += 1ULL)
    {
        run->coded[value] = pages ? run->coded[value] : values[value];
        values[value] = (unsigned short)(values[value] + (unsigned short)lowest);
    }
    const unsigned long long page_extent[4] = {parts, 1ULL, field->rows, field->columns};
    const unsigned long long line_extent[4] = {field->frames, 1ULL, field->rows, parts};
    unsigned long long bytes = 0ULL;
    if ((arto_sieve_priced(run->coded, pages ? page_extent : line_extent, pages ? parts : 1u, &bytes, &run->error) ==
         0) ||
        (noise_term_stripped(field, &run->terms[at]) == 0))
    {
        return 0;
    }
    *own = bytes + (ARTO_SIEVE_LEVEL_BYTES * (pages ? parts : 1u));
    return 1;
}

// The rows from the middle of each frame of the field, as it stands, into the crop
static NoiseField arto_sieve_cropped(ArtoSieveRun *run)
{
    const NoiseField *const field = &run->field;
    const unsigned long long plane = (unsigned long long)field->rows * field->columns;
    const unsigned long long crop_plane = (unsigned long long)run->crop_rows * field->columns;
    const unsigned long long above = (unsigned long long)((field->rows - run->crop_rows) / 2u) * field->columns;
    for (unsigned long long frame = 0ULL; frame < field->frames; frame += 1ULL)
    {
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = &run->crop[frame * crop_plane],
                   .src = &field->samples[(frame * plane) + above],
                   .bytes = (embed_word)(crop_plane * EMBED_SIZEOF(unsigned short)));
    }
    return (NoiseField){
        .samples = run->crop, .frames = field->frames, .rows = run->crop_rows, .columns = field->columns};
}

// Whether a reader of parts can take `parts`. An integration of one read would be the read itself, and its page would
// hold every sample of it. An output of a column or two would hold most of its samples the same way
static int arto_sieve_parts_fit(const ArtoSieveRun *run, unsigned int kind, unsigned int parts)
{
    if (kind == ARTO_READ_INTEGRATIONS)
    {
        return ((run->field.frames % parts) == 0u) && ((run->field.frames / parts) > 1u);
    }
    return ((run->field.columns % parts) == 0u) && ((run->field.columns / parts) >= ARTO_SIEVE_OUTPUT_COLUMNS_LEAST);
}

// The count of the parts whose term and rest take the least bytes on the crop, into `picked`, or 0 where no count
// fits. A count that alone fits needs no price. 1, or 0 where a price fails
static int arto_sieve_parts_picked(ArtoSieveRun *run, unsigned int at, unsigned int *picked)
{
    const unsigned int kind = arto_sieve_readers[at].kind;
    const int pages = kind == ARTO_READ_INTEGRATIONS;
    *picked = 0u;
    if (pages && (run->integrations != 0u))
    {
        *picked = run->integrations;
        return 1;
    }
    unsigned int counts[ARTO_SIEVE_OUTPUTS_MOST];
    unsigned int fit = 0u;
    const unsigned int most = pages ? ARTO_SIEVE_INTEGRATIONS_MOST : ARTO_SIEVE_OUTPUTS_MOST;
    for (unsigned int parts = pages ? ARTO_SIEVE_INTEGRATIONS_LEAST : 1u; parts <= most; parts += pages ? 1u : parts)
    {
        if (arto_sieve_parts_fit(run, kind, parts))
        {
            counts[fit] = parts;
            fit += 1u;
        }
    }
    if (fit < 2u)
    {
        *picked = (fit != 0u) ? counts[0] : 0u;
        return 1;
    }
    NoiseField crop = arto_sieve_cropped(run);
    unsigned long long least = 0ULL;
    for (unsigned int one = 0u; one < fit; one += 1u)
    {
        unsigned long long own = 0ULL;
        unsigned long long rest = 0ULL;
        if ((arto_sieve_parts_taken(run, &crop, at, counts[one], &own) == 0) ||
            (arto_sieve_field_priced(&crop, &rest, &run->error) == 0) ||
            (noise_term_restored(&crop, &run->terms[at]) == 0))
        {
            return 0;
        }
        if ((*picked == 0u) || ((own + rest) < least))
        {
            least = own + rest;
            *picked = counts[one];
        }
    }
    return 1;
}

static int arto_sieve_parts_read(ArtoSieveRun *run, unsigned int at, unsigned long long *own)
{
    unsigned int parts = 0u;
    if (arto_sieve_parts_picked(run, at, &parts) == 0)
    {
        return ARTO_READ_FAILED;
    }
    run->parts[at] = parts;
    if (parts == 0u)
    {
        return ARTO_READ_EMPTY;
    }
    return arto_sieve_parts_taken(run, &run->field, at, parts, own) ? ARTO_READ_TAKEN : ARTO_READ_FAILED;
}

// The ranks at each site of the mosaic or in each band of rows, each with a table of its own. Where the values of each
// table run from 0 with no gap, every sample maps to itself, and the reader offers nothing. One band is the whole
// field, which the ranks of the values take. The coder prices the tables one after another, and each table pays the
// word of its count
static int arto_sieve_split_ranks_read(ArtoSieveRun *run, unsigned int kind, unsigned long long *own)
{
    const int in_bands = kind == ARTO_READ_BAND_RANKS;
    unsigned int *const counts = in_bands ? run->band_counts : run->site_counts;
    unsigned short *const tables = in_bands ? run->band_ranks : run->site_ranks;
    const unsigned int table_count = in_bands ? run->bands : ARTO_SIEVE_MOSAIC_SITES;
    if (table_count < 2u)
    {
        return ARTO_READ_EMPTY;
    }
    const int read = in_bands ? noise_band_ranks_read(&run->field, run->bands, tables, counts, ARTO_SIEVE_PLACE)
                              : noise_ranks_read(&run->field, ARTO_SIEVE_MOSAIC_SIDE, tables, counts, ARTO_SIEVE_PLACE);
    if (read == 0)
    {
        return ARTO_READ_FAILED;
    }
    unsigned long long total = 0ULL;
    int moved = 0;
    for (unsigned int one = 0u; one < table_count; one += 1u)
    {
        const unsigned short *const table = &tables[(unsigned long long)one * NOISE_SITE_VALUES];
        total = arto_sieve_table_stepped(run->coded, total, table, counts[one]);
        moved = moved || ((counts[one] != 0u) && (table[counts[one] - 1u] != (counts[one] - 1u)));
    }
    if (moved == 0)
    {
        return ARTO_READ_EMPTY;
    }
    unsigned long long bytes = 0ULL;
    if (arto_sieve_tables_priced(run, total, &bytes) == 0)
    {
        return ARTO_READ_FAILED;
    }
    const int stripped =
        in_bands ? noise_band_ranks_stripped(&run->field, run->bands, tables, counts, ARTO_SIEVE_PLACE)
                 : noise_ranks_stripped(&run->field, ARTO_SIEVE_MOSAIC_SIDE, tables, counts, ARTO_SIEVE_PLACE);
    if (stripped == 0)
    {
        return ARTO_READ_FAILED;
    }
    *own = bytes + (table_count * ARTO_SIEVE_COUNT_BYTES);
    return ARTO_READ_TAKEN;
}

// The step with its remainders. Where three sites of the mosaic keep a step and the fourth leaves it, the step of the
// whole field comes out at 1. The reader takes the greatest step among the sites. Where that is no more than the step
// of the whole field, the step's own reader takes it, and this reader offers nothing. The remainders code as a crystal
// of the field's extent, and the least and the step pay their words
static int arto_sieve_remainders_read(ArtoSieveRun *run, unsigned long long *own)
{
    unsigned short least = 0u;
    unsigned short whole = 0u;
    unsigned short steps[ARTO_SIEVE_MOSAIC_SITES];
    if ((noise_step_read(&run->field, 1u, &least, &whole) == 0) ||
        (noise_step_read(&run->field, ARTO_SIEVE_MOSAIC_SIDE, &least, steps) == 0))
    {
        return ARTO_READ_FAILED;
    }
    unsigned short most = steps[0];
    for (unsigned int site = 1u; site < ARTO_SIEVE_MOSAIC_SITES; site += 1u)
    {
        most = (steps[site] > most) ? steps[site] : most;
    }
    if (most <= whole)
    {
        return ARTO_READ_EMPTY;
    }
    if (noise_remainders_stripped(&run->field, least, most, run->remainders) == 0)
    {
        return ARTO_READ_FAILED;
    }
    run->remainder_least = least;
    run->remainder_step = most;
    const unsigned long long extent[4] = {run->field.frames, 1ULL, run->field.rows, run->field.columns};
    unsigned long long bytes = 0ULL;
    if (arto_sieve_priced(run->remainders, extent, 1u, &bytes, &run->error) == 0)
    {
        return ARTO_READ_FAILED;
    }
    *own = bytes + ARTO_SIEVE_STEP_BYTES;
    return ARTO_READ_TAKEN;
}

// the least side whose square holds `count` values, by halves over the exact squares
static unsigned long long arto_sieve_side(unsigned long long count)
{
    unsigned long long low = 1ULL;
    unsigned long long high = (count < (1ULL << 32u)) ? (count + 1ULL) : (1ULL << 32u);
    while (low < high)
    {
        const unsigned long long middle = low + ((high - low) / 2ULL);
        if ((middle * middle) >= count)
        {
            high = middle;
        }
        else
        {
            low = middle + 1ULL;
        }
    }
    return low;
}

// The points of a clip or impulse reader, in a cell at their count. No point, or more than the room, offers nothing.
// The coder prices the points as four squares, each a tower of its own. Three hold the address after the last point's,
// a word each, and the fourth holds the value.
//
// The reader counts the points first and then reads them into the cell. The squares take a cell of their own until
// the price ends. The points' cell lives while the field lacks the term, and arto_sieve_restored gives it back
static int arto_sieve_points_read(ArtoSieveRun *run, unsigned int at, unsigned long long *own)
{
    const int clips = arto_sieve_readers[at].kind == ARTO_READ_CLIPS;
    unsigned long long count = 0ULL;
    const int counted = clips ? noise_clips_read(&run->field, run->top, EMBED_NULL, 0ULL, &count)
                              : noise_impulses_read(&run->field, EMBED_NULL, 0ULL, &count, ARTO_SIEVE_PLACE);
    if (counted == 0)
    {
        return ARTO_READ_FAILED;
    }
    run->counts[at] = count;
    if ((count == 0ULL) || (count > run->room))
    {
        return ARTO_READ_EMPTY;
    }
    NoisePoint *const points =
        (NoisePoint *)platform_cell_taken(count * EMBED_SIZEOF(NoisePoint), ARTO_SIEVE_PLACE, PLATFORM_TIER_TEMPORARY);
    unsigned long long read_count = 0ULL;
    const int read = (points != EMBED_NULL) &&
                     (clips ? noise_clips_read(&run->field, run->top, points, count, &read_count)
                            : noise_impulses_read(&run->field, points, count, &read_count, ARTO_SIEVE_PLACE)) &&
                     (read_count == count);
    // kcr cuts each row into strips of KCR_STRIP_COLUMNS, each with a model and a segment of its own. One row of a
    // million points thus takes tens of thousands of strips. The square holds the fewest, as an image of its width
    // does. The rows past the last point hold 0
    const unsigned long long side = arto_sieve_side(count);
    const unsigned long long rows = (count + side - 1ULL) / side;
    const unsigned long long square = rows * side;
    unsigned short *const squares = (unsigned short *)platform_cell_cleared(
        ARTO_SIEVE_POINT_PLANES * square, EMBED_SIZEOF(unsigned short), ARTO_SIEVE_PLACE, PLATFORM_TIER_TEMPORARY);
    const unsigned long long plane = (unsigned long long)run->field.rows * run->field.columns;
    unsigned long long last = 0ULL;
    for (unsigned long long point = 0ULL; (read != 0) && (squares != EMBED_NULL) && (point < count); point += 1ULL)
    {
        const NoisePoint *const one = &points[point];
        const unsigned long long address =
            (one->frame * plane) + ((unsigned long long)one->row * run->field.columns) + one->column;
        const unsigned long long after = address - last;
        last = address;
        squares[point] = (unsigned short)(after >> 32u);
        squares[square + point] = (unsigned short)(after >> 16u);
        squares[(2ULL * square) + point] = (unsigned short)after;
        squares[(3ULL * square) + point] = one->value;
    }
    const unsigned long long extent[4] = {ARTO_SIEVE_POINT_PLANES, 1ULL, rows, side};
    unsigned long long bytes = 0ULL;
    const int priced = (read != 0) && (squares != EMBED_NULL) &&
                       arto_sieve_priced(squares, extent, ARTO_SIEVE_POINT_PLANES, &bytes, &run->error);
    platform_cell_released(squares, ARTO_SIEVE_PLACE);
    run->points[at] = points;
    run->terms[at] = (NoiseTerm){.shape = NOISE_SHAPE_COORDINATE, .points = points, .point_count = count};
    if ((priced == 0) || (noise_term_stripped(&run->field, &run->terms[at]) == 0))
    {
        platform_cell_released(points, ARTO_SIEVE_PLACE);
        run->points[at] = EMBED_NULL;
        return ARTO_READ_FAILED;
    }
    *own = bytes + ARTO_SIEVE_COUNT_BYTES;
    return ARTO_READ_TAKEN;
}

static int arto_sieve_read(ArtoSieveRun *run, unsigned int at, unsigned long long *own)
{
    const unsigned int kind = arto_sieve_readers[at].kind;
    if (kind == ARTO_READ_TERM)
    {
        return arto_sieve_term_read(run, at, own);
    }
    if (kind == ARTO_READ_STEP)
    {
        return arto_sieve_step_read(run, own);
    }
    if ((kind == ARTO_READ_SITE_RANKS) || (kind == ARTO_READ_BAND_RANKS))
    {
        return arto_sieve_split_ranks_read(run, kind, own);
    }
    if ((kind == ARTO_READ_OUTPUTS) || (kind == ARTO_READ_INTEGRATIONS))
    {
        return arto_sieve_parts_read(run, at, own);
    }
    if (kind == ARTO_READ_REMAINDERS)
    {
        return arto_sieve_remainders_read(run, own);
    }
    return (kind == ARTO_READ_RANKS) ? arto_sieve_ranks_read(run, own) : arto_sieve_points_read(run, at, own);
}

// the term of a reader put back into the field
static void arto_sieve_restored(ArtoSieveRun *run, unsigned int at)
{
    const unsigned int kind = arto_sieve_readers[at].kind;
    if (kind == ARTO_READ_STEP)
    {
        (void)noise_step_restored(&run->field, run->least, run->step);
    }
    else if (kind == ARTO_READ_RANKS)
    {
        (void)noise_ranks_restored(&run->field, 1u, run->ranks, &run->rank_count);
    }
    else if (kind == ARTO_READ_SITE_RANKS)
    {
        (void)noise_ranks_restored(&run->field, ARTO_SIEVE_MOSAIC_SIDE, run->site_ranks, run->site_counts);
    }
    else if (kind == ARTO_READ_BAND_RANKS)
    {
        (void)noise_band_ranks_restored(&run->field, run->bands, run->band_ranks, run->band_counts);
    }
    else if (kind == ARTO_READ_REMAINDERS)
    {
        (void)noise_remainders_restored(&run->field, run->remainder_least, run->remainder_step, run->remainders);
    }
    else
    {
        (void)noise_term_restored(&run->field, &run->terms[at]);
        // a reader of points took their cell at its read, and the field now holds them again
        platform_cell_released(run->points[at], ARTO_SIEVE_PLACE);
        run->points[at] = EMBED_NULL;
    }
}

static void arto_sieve_names(VerbaLinea *line, const ArtoSieveReader *reader)
{
    mmgr_line_put(line, " (");
    for (unsigned int at = 0u; at < reader->named_count; at += 1u)
    {
        mmgr_line_put(line, (at == 0u) ? "" : "; ");
        mmgr_line_put(line, noise_catalog_rows()[reader->named[at]].name);
    }
    mmgr_line_put(line, ")");
}

// One line of an offer: the reader, its term and rest, the kept terms before it, the sum and what it weighed against
static void arto_sieve_offer_said(const ArtoSieveRun *run, unsigned int at, const char *pass, unsigned long long own,
                                  unsigned long long rest, unsigned long long before, unsigned long long held,
                                  const char *end)
{
    const ArtoSieveReader *const reader = &arto_sieve_readers[at];
    char text[ARTO_SIEVE_LINE_BYTES];
    VerbaLinea line = mmgr_line_over(text, EMBED_SIZEOF(text));
    mmgr_line_put(&line, pass);
    mmgr_line_put(&line, reader->name);
    arto_sieve_names(&line, reader);
    if (run->parts[at] != 0u)
    {
        mmgr_line_put(&line, " in ");
        mmgr_line_decimal(&line, run->parts[at], 1u);
        mmgr_line_put(&line, (run->parts[at] == 1u) ? " part" : " parts");
    }
    mmgr_line_put(&line, ": the term ");
    mmgr_line_decimal(&line, own, 1u);
    mmgr_line_put(&line, " bytes and the rest ");
    mmgr_line_decimal(&line, rest, 1u);
    mmgr_line_put(&line, ", the terms kept before ");
    mmgr_line_decimal(&line, before, 1u);
    mmgr_line_put(&line, ", in all ");
    mmgr_line_decimal(&line, before + own + rest, 1u);
    mmgr_line_put(&line, " against ");
    mmgr_line_decimal(&line, held, 1u);
    mmgr_line_put(&line, end);
    arto_sieve_said(0, &line);
}

// A reader with no term. For the points, the count found and the room that the run gives them
static void arto_sieve_empty_said(const ArtoSieveRun *run, unsigned int at, const char *pass)
{
    char text[ARTO_SIEVE_LINE_BYTES];
    VerbaLinea line = mmgr_line_over(text, EMBED_SIZEOF(text));
    mmgr_line_put(&line, pass);
    mmgr_line_put(&line, arto_sieve_readers[at].name);
    mmgr_line_put(&line, ": no term");
    const unsigned int kind = arto_sieve_readers[at].kind;
    if ((kind == ARTO_READ_CLIPS) || (kind == ARTO_READ_IMPULSES))
    {
        mmgr_line_put(&line, ", ");
        mmgr_line_decimal(&line, run->counts[at], 1u);
        mmgr_line_put(&line, " points in a room of ");
        mmgr_line_decimal(&line, run->room, 1u);
    }
    mmgr_line_ch(&line, '\n');
    arto_sieve_said(0, &line);
}

// The first pass: each reader alone against the source. The field comes back whole after each. A reader that reads
// a term goes into `order`, the least sum first, by an insertion that keeps an equal sum in the catalog's order. A
// reader that pays alone sums below the start and one that costs at or above it, and so the payers come first
//
// Under the goal of size each reader that reads a term goes in. A reader that costs alone can still pay after the
// terms before it. On 6 of 71 sets such a reader paid, 28,708 bytes in all, for a third more time. Under the encode
// and the decode the gate on the alone sum stays, and only the readers that pay alone go in (the ledger, 19 December)
static int arto_sieve_alone(ArtoSieveRun *run, unsigned long long start, unsigned int goal)
{
    for (unsigned int at = 0u; at < ARTO_SIEVE_READERS; at += 1u)
    {
        unsigned long long own = 0ULL;
        const int read = arto_sieve_read(run, at, &own);
        if (read == ARTO_READ_FAILED)
        {
            return 0;
        }
        run->alone[at] = start;
        if (read == ARTO_READ_EMPTY)
        {
            arto_sieve_empty_said(run, at, "  alone, ");
            continue;
        }
        unsigned long long rest = 0ULL;
        const int priced = arto_sieve_rest_priced(run, &rest);
        arto_sieve_restored(run, at);
        if (priced == 0)
        {
            return 0;
        }
        run->alone[at] = own + rest;
        arto_sieve_offer_said(run, at, "  alone, ", own, rest, 0ULL, start,
                              (run->alone[at] < start) ? ": pays\n" : ": costs\n");
        if ((goal != ENTRY_GOAL_SIZE) && (run->alone[at] >= start))
        {
            continue;
        }
        unsigned int place = run->ordered;
        while ((place > 0u) && (run->alone[run->order[place - 1u]] > run->alone[at]))
        {
            run->order[place] = run->order[place - 1u];
            place -= 1u;
        }
        run->order[place] = at;
        run->ordered += 1u;
    }
    return 1;
}

// A reader that cost alone, passed over with no read while the sieve keeps no term
static void arto_sieve_skip_said(unsigned int at, unsigned long long alone, unsigned long long held)
{
    char text[ARTO_SIEVE_LINE_BYTES];
    VerbaLinea line = mmgr_line_over(text, EMBED_SIZEOF(text));
    mmgr_line_put(&line, "  sieve, ");
    mmgr_line_put(&line, arto_sieve_readers[at].name);
    mmgr_line_put(&line, ": no term kept yet, and its sum alone of ");
    mmgr_line_decimal(&line, alone, 1u);
    mmgr_line_put(&line, " against ");
    mmgr_line_decimal(&line, held, 1u);
    mmgr_line_put(&line, ": passed over\n");
    arto_sieve_said(0, &line);
}

// The second pass, the sieve over the readers of the order, in their order
static int arto_sieve_sieved(ArtoSieveRun *run)
{
    for (unsigned int place = 0u; place < run->ordered; place += 1u)
    {
        const unsigned int at = run->order[place];
        // With no term kept, each strip before this one went back, and the field is the source. The read and the
        // price of the first pass would come again. A sum alone at or above the start thus cannot pay. On the
        // device's depth and SAR runs these offers doubled the time and kept nothing (the ledger, 18 December)
        if ((run->sieve.kept_count == 0u) && (run->alone[at] >= run->sieve.held))
        {
            (void)noise_sieve_offered(&run->sieve, run->sieve.held);
            arto_sieve_skip_said(at, run->alone[at], run->sieve.held);
            continue;
        }
        unsigned long long own = 0ULL;
        const int read = arto_sieve_read(run, at, &own);
        if (read == ARTO_READ_FAILED)
        {
            return 0;
        }
        if (read == ARTO_READ_EMPTY)
        {
            (void)noise_sieve_offered(&run->sieve, run->sieve.held);
            arto_sieve_empty_said(run, at, "  sieve, ");
            continue;
        }
        unsigned long long rest = 0ULL;
        if (arto_sieve_rest_priced(run, &rest) == 0)
        {
            return 0;
        }
        // The set's count holds every kept term's crystal as well as the rest. An offer without them would hold less
        // than the set costs. The sieve would then keep a strip that adds bytes
        const unsigned long long held = run->sieve.held;
        const int kept = noise_sieve_offered(&run->sieve, run->paid + own + rest);
        if (kept == 0)
        {
            arto_sieve_restored(run, at);
        }
        arto_sieve_offer_said(run, at, "  sieve, ", own, rest, run->paid, held, kept ? ": kept\n" : ": passed over\n");
        run->paid += (kept != 0) ? own : 0ULL;
    }
    return 1;
}

// the categories with a term of their own that no reader reads yet
static void arto_sieve_unread(void)
{
    char text[ARTO_SIEVE_LINE_BYTES];
    VerbaLinea line = mmgr_line_over(text, EMBED_SIZEOF(text));
    mmgr_line_put(&line, "  no reader yet:");
    unsigned int listed = 0u;
    for (unsigned int place = 0u; place < NOISE_CATALOG_COUNT; place += 1u)
    {
        int read = noise_catalog_rows()[place].shape == NOISE_SHAPE_NONE;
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
            mmgr_line_put(&line, noise_catalog_rows()[place].name);
            listed += 1u;
        }
    }
    mmgr_line_ch(&line, '\n');
    arto_sieve_said(0, &line);
}

// the kept terms back into the field, last first, and the count of the samples that differ from the source. A kept
// term's place among the offers names its reader through the order of the sieve
static unsigned long long arto_sieve_rebuilt(ArtoSieveRun *run, unsigned long long lanes)
{
    for (unsigned int at = run->sieve.kept_count; at > 0u; at -= 1u)
    {
        arto_sieve_restored(run, run->order[run->kept[at - 1u]]);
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
    VerbaLinea line = mmgr_line_over(text, EMBED_SIZEOF(text));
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

static void *arto_sieve_cell(int ok, unsigned long long bytes)
{
    return ok ? platform_cell_taken(bytes, ARTO_SIEVE_PLACE, PLATFORM_TIER_TEMPORARY) : EMBED_NULL;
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
    // Each count holds the most parts that arto_sieve_parts_fit lets a reader try, and 0 where none fits. The pages of
    // the integrations thus take half the lanes at most
    const unsigned int integrations = (run->integrations != 0u)                                ? run->integrations
                                      : ((field->frames / 2u) < ARTO_SIEVE_INTEGRATIONS_LEAST) ? 0u
                                      : ((field->frames / 2u) < ARTO_SIEVE_INTEGRATIONS_MOST)
                                          ? (field->frames / 2u)
                                          : ARTO_SIEVE_INTEGRATIONS_MOST;
    const unsigned int spans = field->columns / ARTO_SIEVE_OUTPUT_COLUMNS_LEAST;
    const unsigned int outputs = (spans < ARTO_SIEVE_OUTPUTS_MOST) ? spans : ARTO_SIEVE_OUTPUTS_MOST;
    for (unsigned int at = 4u; at < ARTO_SIEVE_READERS; at += 1u)
    {
        const unsigned int kind = arto_sieve_readers[at].kind;
        run->counts[at] = (kind == ARTO_READ_OUTPUTS)        ? (outputs * run->counts[1])
                          : (kind == ARTO_READ_INTEGRATIONS) ? (integrations * run->counts[0])
                                                             : 0ULL;
    }
    // a crop of every row would hold the field itself, and a source of few rows takes no more than that
    run->crop_rows = field->rows / ARTO_SIEVE_CROP_SHARE;
    run->crop_rows = (run->crop_rows < ARTO_SIEVE_CROP_ROWS_LEAST) ? ARTO_SIEVE_CROP_ROWS_LEAST : run->crop_rows;
    run->crop_rows = (run->crop_rows > field->rows) ? field->rows : run->crop_rows;
    run->bands = (field->rows < ARTO_SIEVE_RANK_BANDS) ? field->rows : ARTO_SIEVE_RANK_BANDS;
    run->room = (lanes / ARTO_SIEVE_POINTS_SHARE) + 1ULL;
    // The points and their squares take cells at their count at their read (arto_sieve_points_read). Thus `coded`
    // holds a page or a depth at most
    unsigned long long most = 0ULL;
    for (unsigned int at = 0u; at < ARTO_SIEVE_READERS; at += 1u)
    {
        most = (run->counts[at] > most) ? run->counts[at] : most;
    }
    // The tables of the sites lie one after another, and so do those of the bands, the most of the two. Each value
    // present in a table takes a sample. The tables thus hold no more values than the lanes
    const unsigned long long site_tables = ARTO_SIEVE_MOSAIC_SITES * (unsigned long long)NOISE_SITE_VALUES;
    const unsigned long long band_tables = ARTO_SIEVE_RANK_BANDS * (unsigned long long)NOISE_SITE_VALUES;
    const unsigned long long site_most = (lanes < band_tables) ? lanes : band_tables;
    most = (site_most > most) ? site_most : most;
    run->source = (unsigned short *)arto_sieve_cell(1, lanes * EMBED_SIZEOF(unsigned short));
    // the tables fill their last row past their values
    run->coded = (unsigned short *)arto_sieve_cell(run->source != EMBED_NULL,
                                                   (most + ARTO_SIEVE_TABLE_COLUMNS) * EMBED_SIZEOF(unsigned short));
    run->ranks = (unsigned short *)arto_sieve_cell(run->coded != EMBED_NULL,
                                                   ARTO_SIEVE_LANE_VALUES * EMBED_SIZEOF(unsigned short));
    run->site_ranks =
        (unsigned short *)arto_sieve_cell(run->ranks != EMBED_NULL, site_tables * EMBED_SIZEOF(unsigned short));
    run->band_ranks =
        (unsigned short *)arto_sieve_cell(run->site_ranks != EMBED_NULL, band_tables * EMBED_SIZEOF(unsigned short));
    run->crop = (unsigned short *)arto_sieve_cell(run->band_ranks != EMBED_NULL, (unsigned long long)field->frames *
                                                                                     run->crop_rows * field->columns *
                                                                                     EMBED_SIZEOF(unsigned short));
    run->remainders = (unsigned short *)arto_sieve_cell(run->crop != EMBED_NULL, lanes * EMBED_SIZEOF(unsigned short));
    int ok = run->remainders != EMBED_NULL;
    for (unsigned int at = 0u; at < ARTO_SIEVE_READERS; at += 1u)
    {
        // a reader of a term holds its values, and the count names it: the others hold none
        if (run->counts[at] != 0ULL)
        {
            run->values[at] = (unsigned short *)arto_sieve_cell(ok, run->counts[at] * EMBED_SIZEOF(unsigned short));
            ok = ok && (run->values[at] != EMBED_NULL);
        }
    }
    if (ok)
    {
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = run->source, .src = field->samples,
                   .bytes = (embed_word)lanes * EMBED_SIZEOF(unsigned short));
    }
    return ok;
}

static void arto_sieve_cells_released(ArtoSieveRun *run)
{
    for (unsigned int at = ARTO_SIEVE_READERS; at > 0u; at -= 1u)
    {
        platform_cell_released(run->points[at - 1u], ARTO_SIEVE_PLACE);
        platform_cell_released(run->values[at - 1u], ARTO_SIEVE_PLACE);
    }
    platform_cell_released(run->remainders, ARTO_SIEVE_PLACE);
    platform_cell_released(run->crop, ARTO_SIEVE_PLACE);
    platform_cell_released(run->band_ranks, ARTO_SIEVE_PLACE);
    platform_cell_released(run->site_ranks, ARTO_SIEVE_PLACE);
    platform_cell_released(run->ranks, ARTO_SIEVE_PLACE);
    platform_cell_released(run->coded, ARTO_SIEVE_PLACE);
    platform_cell_released(run->source, ARTO_SIEVE_PLACE);
}

static void arto_sieve_begun(const char *source, const ArtoSieveRun *run, unsigned long long start)
{
    char text[ARTO_SIEVE_LINE_BYTES];
    VerbaLinea line = mmgr_line_over(text, EMBED_SIZEOF(text));
    mmgr_line_put(&line, source);
    mmgr_line_put(&line, ": ");
    mmgr_line_decimal(&line, run->field.frames, 1u);
    mmgr_line_put(&line, " frames of ");
    mmgr_line_decimal(&line, run->field.rows, 1u);
    mmgr_line_put(&line, " rows and ");
    mmgr_line_decimal(&line, run->field.columns, 1u);
    mmgr_line_put(&line, " columns, and the crystal of kcr takes ");
    mmgr_line_decimal(&line, start, 1u);
    mmgr_line_put(&line, " bytes\n");
    arto_sieve_said(0, &line);
}

// The sums of the sieve over the tiles of a grid. They are the first prices, the ends and the kept terms. The samples
// and the samples that differ after the restore follow.
typedef struct
{
    unsigned long long start;
    unsigned long long end;
    unsigned long long kept;
    unsigned long long samples;
    unsigned long long differ;
} ArtoSieveTotal;

// The sieve over one field, `lanes` of `extent` with the element `element`, under the name `name`. The sums go into
// `total`. 1, or 0 where a code or the rebuild fails
static int arto_sieve_field(const char *name, unsigned short *lanes, const unsigned long long extent[4],
                            unsigned long long element, unsigned int goal, ArtoSieveTotal *total)
{
    ArtoSieveRun run;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &run, .bytes = EMBED_SIZEOF(run), .val = 0);
    const unsigned long long count = entry_lanes(extent);
    // A wide element lays its planes of 16 bits along t, each a tower of its own. A term across those planes would mix
    // the words of one sample. The sieve thus takes an element of one plane alone
    const int narrow = entry_parent_planes(element) == 1u;
    // an element of one byte clips at 255, and any wider one at the top of the lane
    run.top = (KREP_PARENT_ELEMENT_BYTES(element) == 1u) ? 255u : 65535u;
    run.field = (NoiseField){.samples = lanes,
                             .frames = (unsigned int)(extent[0] * extent[1]),
                             .rows = (unsigned int)extent[2],
                             .columns = (unsigned int)extent[3]};
    // t over z: a detector's file lays its integrations along t and the reads of each along z
    run.integrations = ((extent[0] > 1ULL) && (extent[1] > 1ULL)) ? (unsigned int)extent[0] : 0u;
    unsigned long long start = 0ULL;
    int ok = narrow && (count != 0ULL) && arto_sieve_cells(&run, count) && arto_sieve_rest_priced(&run, &start);
    run.sieve = (NoiseSieve){.held = start, .kept = run.kept, .kept_count = 0u, .offered = 0u};
    if (ok)
    {
        arto_sieve_begun(name, &run, start);
    }
    ok = ok && arto_sieve_alone(&run, start, goal) && arto_sieve_sieved(&run);
    if (ok)
    {
        arto_sieve_unread();
        const unsigned long long differ = arto_sieve_rebuilt(&run, count);
        arto_sieve_ended(name, &run, start, count, differ);
        total->start += start;
        total->end += run.sieve.held;
        total->kept += run.sieve.kept_count;
        total->samples += count;
        total->differ += differ;
        ok = differ == 0ULL;
    }
    else
    {
        arto_sieve_failed(name, narrow ? "the sieve failed" : "-N takes an element of 16 bits or fewer");
    }
    arto_sieve_cells_released(&run);
    return ok;
}

// A grid's run: the source's name, -P's goal, the count of tiles and the sums over them
typedef struct
{
    const char *source;
    unsigned int goal;
    unsigned long long tiles;
    ArtoSieveTotal total;
} ArtoSieveTiles;

// A tile of one value throughout has no crystal, and nothing to sieve. Each other tile goes through the sieve under
// the source's name with its place among the tiles. It is a field of its own.
static int arto_sieve_tile(void *context, unsigned long long tile, unsigned long long tiles, const EngineStream *head,
                           unsigned short *lanes)
{
    // Explicit cast takes the context that arto_sieve gave as its run over the grid
    ArtoSieveTiles *const run = (ArtoSieveTiles *)context;
    run->tiles = tiles;
    char name[ARTO_SIEVE_LINE_BYTES];
    VerbaLinea named = mmgr_line_over(name, EMBED_SIZEOF(name));
    mmgr_line_put(&named, run->source);
    mmgr_line_put(&named, ", tile ");
    mmgr_line_decimal(&named, tile + 1ULL, 1u);
    mmgr_line_put(&named, " of ");
    mmgr_line_decimal(&named, tiles, 1u);
    if (!mmgr_line_ok(&named))
    {
        return 0;
    }
    (void)mmgr_line_finish(&named);
    if (lanes == EMBED_NULL)
    {
        char text[ARTO_SIEVE_LINE_BYTES];
        VerbaLinea line = mmgr_line_over(text, EMBED_SIZEOF(text));
        mmgr_line_put(&line, name);
        mmgr_line_put(&line, ": one value throughout, and no crystal\n");
        arto_sieve_said(0, &line);
        return 1;
    }
    return arto_sieve_field(name, lanes, head->extent, head->parent.element, run->goal, &run->total);
}

// the sums of the sieve over every tile of the grid
static void arto_sieve_tiles_ended(const char *source, unsigned long long tiles, const ArtoSieveTotal *total)
{
    char text[ARTO_SIEVE_LINE_BYTES];
    VerbaLinea line = mmgr_line_over(text, EMBED_SIZEOF(text));
    mmgr_line_put(&line, source);
    mmgr_line_put(&line, ": the sieve over ");
    mmgr_line_decimal(&line, tiles, 1u);
    mmgr_line_put(&line, " tiles ends at ");
    mmgr_line_decimal(&line, total->end, 1u);
    mmgr_line_put(&line, " bytes against ");
    mmgr_line_decimal(&line, total->start, 1u);
    mmgr_line_put(&line, ", with ");
    mmgr_line_decimal(&line, total->kept, 1u);
    mmgr_line_put(&line, " terms kept. The restore gives ");
    mmgr_line_decimal(&line, total->samples - total->differ, 1u);
    mmgr_line_put(&line, " of ");
    mmgr_line_decimal(&line, total->samples, 1u);
    mmgr_line_put(&line, " samples back\n");
    arto_sieve_said(0, &line);
}

// The sieve over each tile of the grid that the compress cuts at `source`. Only one tile is in memory at a time.
static int arto_sieve_gridded(const char *source, const char *axes, unsigned int goal, unsigned long long lanes_most)
{
    EngineSampleRecord record;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &record, .bytes = EMBED_SIZEOF(record), .val = 0);
    EngineError error;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &error, .bytes = EMBED_SIZEOF(error), .val = 0);
    EntryPrefer prefer;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &prefer, .bytes = EMBED_SIZEOF(prefer), .val = 0);
    const EntryCrystalIngest ingest = {source, EMBED_NULL, axes, 0u, EMBED_NULL, &record, &error, lanes_most, prefer};
    ArtoSieveTiles run = {source, goal, 0ULL, {0ULL, 0ULL, 0ULL, 0ULL, 0ULL}};
    if (entry_tiles_each(&ingest, arto_sieve_tile, &run) == 0)
    {
        arto_sieve_failed(source, "its tiles were not sieved");
        return 0;
    }
    arto_sieve_tiles_ended(source, run.tiles, &run.total);
    return run.total.differ == 0ULL;
}

int arto_sieve(const char *source, const char *member, const char *axes, unsigned int channel, unsigned int goal,
               unsigned long long lanes_most)
{
    // A source whose image passes the budget goes as a grid, as the compress cuts it. Each tile is a field of its own
    unsigned long long images = 0ULL;
    int tiled = 0;
    EngineError counted;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &counted, .bytes = EMBED_SIZEOF(counted), .val = 0);
    if ((member == EMBED_NULL) && (entry_shard_images(source, axes, lanes_most, &images, &tiled, &counted) != 0) &&
        (tiled != 0) && (images == 1ULL))
    {
        return arto_sieve_gridded(source, axes, goal, lanes_most);
    }
    ArtoSieveTotal total;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &total, .bytes = EMBED_SIZEOF(total), .val = 0);
    EngineError error;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &error, .bytes = EMBED_SIZEOF(error), .val = 0);
    EngineSideBytes side;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &side, .bytes = EMBED_SIZEOF(side), .val = 0);
    EngineParent parent;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &parent, .bytes = EMBED_SIZEOF(parent), .val = 0);
    unsigned long long lane_offset = 0ULL;
    const EngineSourceRequest request = {.path = source,
                                         .member = member,
                                         .axes = axes,
                                         .channel = channel,
                                         .side = &side,
                                         .lane_offset = &lane_offset,
                                         .parent = &parent,
                                         .error = &error};
    unsigned long long extent[4] = {0ULL, 0ULL, 0ULL, 0ULL};
    unsigned short *lanes = EMBED_NULL;
    if (engine_source_read(&request, extent, &lanes) != 0L)
    {
        krep_side_release(&side);
        arto_sieve_failed(source, "not read");
        return 0;
    }
    const int ok = arto_sieve_field(source, lanes, extent, parent.element, goal, &total);
    platform_cell_released(lanes, ARTO_SIEVE_PLACE);
    krep_side_release(&side);
    return ok;
}
