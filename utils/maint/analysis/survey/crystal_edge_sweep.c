// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
//
// The period of a cell against its published edge, over every deposit of a folder.
//
//   Usage:  utils/maint/analysis/build_analysis.sh crystal_edge_sweep sweep --out FILE [--shard K/N] [--cache FOLDER]
//           utils/maint/analysis/build_analysis.sh crystal_edge_sweep summarize FILE [FILE ...]
//
// examples/crystallography/6_oracle/proof_positive_control.c asks the same of the deposits of a list of names. Both
// take the points of crystal_deposit.h and the period of exact_period.h, and a deposit thus reads the same in both.
//
// A deposit with no axis can have no right angles, no cell, or no period. The census in crystal_gate_census.c counts
// the tests that stop one. Its count of admitted deposits, less the structures here, is how many had no axis.
//
// A shard is the deposits whose number in the order of the names has the remainder K by N. Each deposit is alone in its
// measurement, and N shards thus give the rows of one run. The head of a shard is its last line. A shard that stopped
// has none, and the summary then refuses it. It also refuses a set of shards that lacks one or has one twice.
//
// A number past the width of the units is a row of its own, and the sweep goes on. The summary names it, and it ends
// with 2 where there is one or where an axis differs from its edge.
#include "cellularum_laboro/cellularum_laboro.h"
#include "compute/instrument/crystal_deposit/crystal_deposit.h"
#include "compute/instrument/exact_decimal/exact_decimal.h"
#include "memoria_operor/memoria_operor.h"

#include "../../../../examples/crystallography/cod_cache.h"
#include "../survey_files.h"

#define EDGE_FOLDER "build/cod"
#define EDGE_FIELD 64u
#define EDGE_FIELDS 8u
#define EDGE_SHARDS 4096u
#define EDGE_MISSES 40u
#define EDGE_WIDE 20u
// the most bytes of a row, and the deposits between two lines of progress
#define EDGE_ROW 256u
#define EDGE_PROGRESS 500u

typedef struct
{
    unsigned int part;
    unsigned int whole;
} EdgeShard;

typedef struct
{
    char text[EDGE_FIELDS][EDGE_FIELD];
    unsigned int count;
} EdgeFields;

// What the shards of a summary have together
typedef struct
{
    const char *parts[EDGE_SHARDS];
    unsigned int whole_low;
    unsigned int whole_high;
    unsigned int total_low;
    unsigned int total_high;
    unsigned int walked;
    unsigned int structures;
    unsigned int axes;
    unsigned int same;
    unsigned int misses;
    unsigned int wide;
    EdgeFields missed[EDGE_MISSES];
    char named[EDGE_WIDE][EDGE_FIELD];
} EdgeSummary;

unsigned long long program_pool_bytes(int count, char **words)
{
    (void)count;
    (void)words;
    return COD_POOL;
}

// a whole number from 0 to 2^31, or -1 where the text is none
static long long edge_number(const char *text, embed_word length)
{
    ExactDecimal value;
    const int read = (length != 0u) && (exact_decimal_read(text, length, &value) == EXACT_DECIMAL_READ);
    return (read && (value.places == 0u) && (value.units >= 0LL) && (value.units <= 0x7FFFFFFFLL)) ? value.units : -1LL;
}

static int edge_shard(const char *text, EdgeShard *shard)
{
    const embed_word length = EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = text, .cap = PLATFORM_TEXT_TO_TERMINATOR);
    const embed_word slash =
        EMBED_CALL(cellul.span_not, CatenaFinitaCfg, .src = text, .cap = length, .other = "/", .other_cap = 2u);
    const long long part = edge_number(text, slash);
    const long long whole = (slash < length) ? edge_number(&text[slash + 1u], length - slash - 1u) : -1LL;
    // Explicit casts of numbers that are at or above 0 where the answer is 1
    *shard = (EdgeShard){.part = (unsigned int)part, .whole = (unsigned int)whole};
    return (part >= 0LL) && (whole >= 1LL) && (part < whole);
}

static void edge_shard_put(VerbaLinea *line, const EdgeShard *shard)
{
    mmgr_line_decimal(line, shard->part, 1u);
    mmgr_line_ch(line, '/');
    mmgr_line_decimal(line, shard->whole, 1u);
}

// The axes of one deposit as rows of the file. 1 where it had one, 0 where it had none, or -1 where the pool cannot
// meet a cell
static int edge_measured(const char *folder, const char *name, VerbaLinea *rows)
{
    char path[SURVEY_PATH];
    char id[SURVEY_NAME] = {0};
    CrystalDeposit deposit;
    const embed_word length = EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = name, .cap = SURVEY_NAME);
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = id, .src = name, .bytes = length - 4u);
    if (!survey_path(folder, name, path) || (crystal_deposit_read(path, SURVEY_PLACE, &deposit) != CRYSTAL_READ))
    {
        return -1;
    }
    const unsigned long long room = ((unsigned long long)deposit.row_count * COD_TILES * COD_TILES * COD_TILES) + 1ULL;
    CrystalPoints tiled = {.tiles = COD_TILES};
    tiled.points =
        (ExactPoint *)platform_cell_taken(room * EMBED_SIZEOF(ExactPoint), SURVEY_PLACE, PLATFORM_TIER_TEMPORARY);
    int found = (tiled.points != EMBED_NULL) ? 0 : -1;
    const CrystalAnswer answer = (found == 0) ? crystal_points(&deposit, &tiled) : CRYSTAL_ABSENT;
    if (answer == CRYSTAL_WIDE)
    {
        mmgr_line_put(rows, "too_wide\t");
        mmgr_line_put(rows, id);
        mmgr_line_ch(rows, '\n');
    }
    for (unsigned int axis = 0u; (answer == CRYSTAL_READ) && (found >= 0) && (axis < COD_AXES); axis += 1u)
    {
        ExactPeriod period;
        if (!exact_period(tiled.points, tiled.count, axis, SURVEY_PLACE, &period))
        {
            found = -1;
        }
        else if (period.found)
        {
            mmgr_line_put(rows, "axis\t");
            mmgr_line_put(rows, id);
            mmgr_line_ch(rows, '\t');
            mmgr_line_put(rows, cod_axis_names[axis]);
            mmgr_line_ch(rows, '\t');
            cod_angstroms_put(rows, tiled.edges[axis], tiled.scale, tiled.scale, 0u);
            mmgr_line_ch(rows, '\t');
            cod_angstroms_put(rows, period.period, tiled.scale, tiled.scale, 0u);
            mmgr_line_put(rows, (period.period == tiled.edges[axis]) ? "\t1\t" : "\t0\t");
            mmgr_line_decimal(rows, period.agrees, 1u);
            mmgr_line_ch(rows, '\n');
            found = 1;
        }
    }
    platform_cell_released(tiled.points, SURVEY_PLACE);
    crystal_deposit_released(&deposit);
    return found;
}

static void edge_walked_put(VerbaLinea *line, unsigned int walked, unsigned int all, unsigned int read)
{
    mmgr_line_decimal(line, walked, 1u);
    mmgr_line_put(line, " of ");
    mmgr_line_decimal(line, all, 1u);
    mmgr_line_put(line, " walked, ");
    mmgr_line_decimal(line, read, 1u);
    mmgr_line_put(line, " read\n");
}

// The deposits of one shard into the file. The rows go into one text, and the head goes last
static int edge_swept(VerbaLinea *line, const char *folder, const char *out, const EdgeShard *shard,
                      const SurveyFiles *files)
{
    const unsigned int mine = (files->count + shard->whole - 1u - shard->part) / shard->whole;
    const unsigned long long room = (((unsigned long long)mine * COD_AXES) + 2ULL) * EDGE_ROW;
    // the rows go into the file and back to the pool before this call returns: the temporary tier
    char *const bytes = (char *)platform_cell_taken(room, SURVEY_PLACE, PLATFORM_TIER_TEMPORARY);
    unsigned int walked = 0u;
    unsigned int read = 0u;
    int ok = bytes != EMBED_NULL;
    VerbaLinea rows = mmgr_line_over(bytes, ok ? (embed_word)room : 0u);
    for (unsigned int at = shard->part; ok && (at < files->count); at += shard->whole)
    {
        const int found = edge_measured(folder, files->names[at].name, &rows);
        ok = found >= 0;
        walked += 1u;
        read += (found > 0) ? 1u : 0u;
        if ((walked % EDGE_PROGRESS) == 0u)
        {
            mmgr_line_put(line, "  ");
            edge_walked_put(line, walked, mine, read);
        }
    }
    if (ok)
    {
        mmgr_line_put(&rows, "#shard\t");
        mmgr_line_decimal(&rows, shard->part, 1u);
        mmgr_line_ch(&rows, '\t');
        mmgr_line_decimal(&rows, shard->whole, 1u);
        mmgr_line_ch(&rows, '\t');
        mmgr_line_decimal(&rows, walked, 1u);
        mmgr_line_ch(&rows, '\t');
        mmgr_line_decimal(&rows, files->count, 1u);
        mmgr_line_ch(&rows, '\n');
        const int formed = mmgr_line_ok(&rows);
        const embed_word length = mmgr_line_finish(&rows);
        ok = formed && platform_file_written(out, bytes, length);
    }
    platform_cell_released(bytes, SURVEY_PLACE);
    if (!ok)
    {
        mmgr_line_put(line, "  ERROR: a deposit did not read, or the file did not write.\n\n");
        return 1;
    }
    mmgr_line_put(line, "\n  shard ");
    edge_shard_put(line, shard);
    mmgr_line_put(line, " walked ");
    mmgr_line_decimal(line, walked, 1u);
    mmgr_line_put(line, " of ");
    mmgr_line_decimal(line, files->count, 1u);
    mmgr_line_put(line, " entries, ");
    mmgr_line_decimal(line, read, 1u);
    mmgr_line_put(line, " read\n\n");
    return 0;
}

static int edge_sweep(VerbaLinea *line, int argc, char **argv)
{
    const char *const out = survey_option(argc, argv, "--out", EMBED_NULL);
    const char *const text = survey_option(argc, argv, "--shard", "0/1");
    const char *const folder = survey_option(argc, argv, "--cache", EDGE_FOLDER);
    EdgeShard shard;
    SurveyFiles files;
    int status = 1;
    if (out == EMBED_NULL)
    {
        mmgr_line_put(line, "  ERROR: sweep needs --out FILE.\n\n");
        return 2;
    }
    if (!edge_shard(text, &shard))
    {
        mmgr_line_put(line, "  ERROR: --shard must be K/N with 0 <= K < N, not '");
        mmgr_line_put(line, text);
        mmgr_line_put(line, "'.\n\n");
        return 1;
    }
    mmgr_line_put(line, "\n  cache    ");
    mmgr_line_put(line, folder);
    mmgr_line_put(line, "\n  shard    ");
    edge_shard_put(line, &shard);
    mmgr_line_put(line, "\n  out      ");
    mmgr_line_put(line, out);
    mmgr_line_put(line, "\n\n");
    const SurveyAnswer answer = survey_listed(folder, ".cif", &files);
    if (answer != SURVEY_LISTED)
    {
        mmgr_line_put(line, "  ERROR: no directory at that cache path. This is not a sweep of zero.\n\n");
    }
    else if (files.count == 0u)
    {
        mmgr_line_put(line, "  ERROR: no .cif under that cache. This is not a sweep of zero.\n\n");
    }
    else
    {
        status = edge_swept(line, folder, out, &shard, &files);
    }
    survey_released(&files);
    return status;
}

// the fields of a line between its tabs. 0 where one passes its room
static int edge_fields(const char *text, embed_word length, EdgeFields *fields)
{
    embed_word at = 0u;
    int ok = 1;
    *fields = (EdgeFields){0};
    while (ok && (at <= length) && (fields->count < EDGE_FIELDS))
    {
        const embed_word run = (at < length) ? EMBED_CALL(cellul.span_not, CatenaFinitaCfg, .src = &text[at],
                                                          .cap = length - at, .other = "\t", .other_cap = 2u)
                                             : 0u;
        ok = run < EDGE_FIELD;
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = fields->text[fields->count], .src = &text[at], .bytes = ok ? run : 0u);
        fields->count += 1u;
        at += run + 1u;
    }
    return ok;
}

static unsigned int edge_field_number(const EdgeFields *fields, unsigned int at)
{
    const embed_word length = EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = fields->text[at], .cap = EDGE_FIELD);
    const long long number = edge_number(fields->text[at], length);
    // Explicit cast of a number from 0 to 2^31
    return (number >= 0LL) ? (unsigned int)number : 0u;
}

// The rows of one shard into the summary, with its head into `head`. 1, or 0 where a row does not read
static int edge_file_read(const char *text, unsigned long long size, EdgeSummary *summary, EdgeFields *head)
{
    char last[EDGE_FIELD] = {0};
    unsigned long long at = 0ULL;
    int ok = 1;
    while (ok && (at < size))
    {
        EdgeFields fields;
        const embed_word length = EMBED_CALL(cellul.span_not, CatenaFinitaCfg, .src = &text[at],
                                             .cap = (embed_word)(size - at), .other = "\n", .other_cap = 2u);
        ok = edge_fields(&text[at], length, &fields);
        at += (unsigned long long)length + 1ULL;
        if (ok && survey_same(fields.text[0], "#shard"))
        {
            *head = fields;
        }
        else if (ok && survey_same(fields.text[0], "axis"))
        {
            const int same = survey_same(fields.text[5], "1");
            // the axes of a deposit are one after another, and a new name is thus a new structure
            summary->structures += survey_same(fields.text[1], last) ? 0u : 1u;
            EMBED_CALL(memor.cpy, MemoriaCfg, .dst = last, .src = fields.text[1], .bytes = EDGE_FIELD);
            summary->axes += 1u;
            summary->same += same ? 1u : 0u;
            if (!same && (summary->misses < EDGE_MISSES))
            {
                summary->missed[summary->misses] = fields;
            }
            summary->misses += same ? 0u : 1u;
        }
        else if (ok && survey_same(fields.text[0], "too_wide"))
        {
            if (summary->wide < EDGE_WIDE)
            {
                EMBED_CALL(memor.cpy, MemoriaCfg, .dst = summary->named[summary->wide], .src = fields.text[1],
                           .bytes = EDGE_FIELD);
            }
            summary->wide += 1u;
        }
    }
    return ok;
}

static int edge_file(VerbaLinea *line, const char *path, int first, EdgeSummary *summary)
{
    EdgeFields head = {0};
    unsigned long long size = 0ULL;
    const unsigned char *const bytes = platform_file_mapped(path, &size);
    mmgr_line_put(line, "    ");
    mmgr_line_put(line, path);
    mmgr_line_ch(line, '\n');
    if (bytes == EMBED_NULL)
    {
        mmgr_line_put(line, "  ERROR: no file at that path.\n\n");
        return 0;
    }
    // Explicit cast of the bytes of the file to its text
    const int ok = edge_file_read((const char *)bytes, size, summary, &head);
    platform_file_unmapped(bytes, size);
    if (!ok || (head.count < 5u))
    {
        mmgr_line_put(line, "  ERROR: ");
        mmgr_line_put(line, path);
        mmgr_line_put(line, " has no shard header. The shard did not finish, and counting\n"
                            "  its rows would report a smaller sweep with nothing marked missing.\n\n");
        return 0;
    }
    const EdgeShard shard = {.part = edge_field_number(&head, 1u), .whole = edge_field_number(&head, 2u)};
    const unsigned int total = edge_field_number(&head, 4u);
    if (shard.part >= EDGE_SHARDS)
    {
        mmgr_line_put(line, "  ERROR: a shard past the bound of the summary.\n\n");
        return 0;
    }
    if (summary->parts[shard.part] != EMBED_NULL)
    {
        mmgr_line_put(line, "  ERROR: shard ");
        edge_shard_put(line, &shard);
        mmgr_line_put(line, " appears twice, in ");
        mmgr_line_put(line, summary->parts[shard.part]);
        mmgr_line_put(line, " and ");
        mmgr_line_put(line, path);
        mmgr_line_put(line, ".\n\n");
        return 0;
    }
    summary->parts[shard.part] = path;
    summary->whole_low = (first || (shard.whole < summary->whole_low)) ? shard.whole : summary->whole_low;
    summary->whole_high = (first || (shard.whole > summary->whole_high)) ? shard.whole : summary->whole_high;
    summary->total_low = (first || (total < summary->total_low)) ? total : summary->total_low;
    summary->total_high = (first || (total > summary->total_high)) ? total : summary->total_high;
    summary->walked += edge_field_number(&head, 3u);
    return 1;
}

static void edge_two_put(VerbaLinea *line, unsigned int low, unsigned int high)
{
    mmgr_line_ch(line, '[');
    mmgr_line_decimal(line, low, 1u);
    if (high != low)
    {
        mmgr_line_put(line, ", ");
        mmgr_line_decimal(line, high, 1u);
    }
    mmgr_line_ch(line, ']');
}

// 1 where the shards are all of one run, and all of them are there
static int edge_whole(VerbaLinea *line, const EdgeSummary *summary)
{
    unsigned int absent = 0u;
    if ((summary->whole_low != summary->whole_high) || (summary->total_low != summary->total_high))
    {
        mmgr_line_put(line, "  ERROR: the shard files disagree on N (");
        edge_two_put(line, summary->whole_low, summary->whole_high);
        mmgr_line_put(line, ") or on the cache size (");
        edge_two_put(line, summary->total_low, summary->total_high);
        mmgr_line_put(line, "). They\n  were not cut from one run.\n\n");
        return 0;
    }
    for (unsigned int part = 0u; (part < summary->whole_low) && (part < EDGE_SHARDS); part += 1u)
    {
        if (summary->parts[part] == EMBED_NULL)
        {
            mmgr_line_put(line, (absent == 0u) ? "  ERROR: shards [" : ", ");
            mmgr_line_decimal(line, part, 1u);
            absent += 1u;
        }
    }
    if (absent != 0u)
    {
        mmgr_line_put(line, "] of ");
        mmgr_line_decimal(line, summary->whole_low, 1u);
        mmgr_line_put(line, " are missing.\n\n");
        return 0;
    }
    if (summary->walked != summary->total_low)
    {
        mmgr_line_put(line, "  ERROR: the shards walked ");
        mmgr_line_decimal(line, summary->walked, 1u);
        mmgr_line_put(line, " entries and the cache contained ");
        mmgr_line_decimal(line, summary->total_low, 1u);
        mmgr_line_put(line, ".\n\n");
        return 0;
    }
    return 1;
}

static void edge_line_put(VerbaLinea *line, unsigned int count, const char *after)
{
    mmgr_line_put(line, "  ");
    mmgr_line_decimal(line, count, 1u);
    mmgr_line_put(line, after);
}

static void edge_summary_put(VerbaLinea *line, const EdgeSummary *summary)
{
    mmgr_line_ch(line, '\n');
    edge_line_put(line, summary->total_low, " entries in the cache, every one walked\n");
    edge_line_put(line, summary->structures, " structures read, meaning at least one axis returned a period\n");
    edge_line_put(line, summary->axes, " axes measured\n");
    if (summary->axes != 0u)
    {
        edge_line_put(line, summary->same, " of ");
        mmgr_line_decimal(line, summary->axes, 1u);
        mmgr_line_put(line, " equal the published edge, ");
        mmgr_line_fixed(line, (100.0 * (double)summary->same) / (double)summary->axes, 1u, 0u, EMBED_FALSE);
        mmgr_line_put(line, " percent\n");
    }
    edge_line_put(line, summary->wide, " cells too wide for the exact scale, recorded and not measured\n");
    for (unsigned int at = 0u; (at < summary->wide) && (at < EDGE_WIDE); at += 1u)
    {
        mmgr_line_put(line, "    too wide  ");
        mmgr_line_put(line, summary->named[at]);
        mmgr_line_ch(line, '\n');
    }
    edge_line_put(line, summary->misses, " axes differ from the published edge\n");
    for (unsigned int at = 0u; (at < summary->misses) && (at < EDGE_MISSES); at += 1u)
    {
        const EdgeFields *const miss = &summary->missed[at];
        mmgr_line_put(line, "    MISS  ");
        mmgr_line_put(line, miss->text[1]);
        mmgr_line_put(line, "  ");
        mmgr_line_put(line, miss->text[2]);
        mmgr_line_put(line, "  published ");
        mmgr_line_put(line, miss->text[3]);
        mmgr_line_put(line, "  recovered ");
        mmgr_line_put(line, miss->text[4]);
        mmgr_line_ch(line, '\n');
    }
    if (summary->misses > EDGE_MISSES)
    {
        mmgr_line_put(line, "    and ");
        mmgr_line_decimal(line, summary->misses - EDGE_MISSES, 1u);
        mmgr_line_put(line, " more\n");
    }
    mmgr_line_put(line, "\n  Quote this beside crystal_gate_census.c on the same cache: its admitted count\n"
                        "  minus the structures read above is the admitted cells that returned no axis.\n\n");
}

static int edge_summarize(VerbaLinea *line, int argc, char **argv)
{
    static EdgeSummary s_summary;
    mmgr_line_put(line, "\n  shard files\n");
    for (int at = 2; at < argc; at += 1)
    {
        if (!edge_file(line, argv[at], at == 2, &s_summary))
        {
            return 1;
        }
    }
    if (!edge_whole(line, &s_summary))
    {
        return 1;
    }
    edge_summary_put(line, &s_summary);
    return ((s_summary.misses != 0u) || (s_summary.wide != 0u)) ? 2 : 0;
}

int program_main(int argc, char **argv)
{
    VerbaLinea *const line = platform_line_out();
    if ((argc > 1) && survey_same(argv[1], "sweep"))
    {
        return edge_sweep(line, argc, argv);
    }
    if ((argc > 2) && survey_same(argv[1], "summarize"))
    {
        return edge_summarize(line, argc, argv);
    }
    mmgr_line_put(line, "usage: crystal_edge_sweep sweep --out FILE [--shard K/N] [--cache FOLDER]\n"
                        "       crystal_edge_sweep summarize FILE [FILE ...]\n");
    return 1;
}
