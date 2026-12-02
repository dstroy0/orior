// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// gnascor_trace.c: a trace of real queries for gnascor_read.py, put to the host a cycle at a time
//
//     gnascor_trace <scenario> <trace>
//
// A scenario contains one line a cycle, a spec for each side: satisfied, not, late or unasked. Each side is a run of
// queries put through query_put (src/cu/transpiler/lstar/protocol/query/query_put.h) between two reads of the clock,
// and the trace line written for it is the type its queries came back as and the clock's advance across the run:
//
//     satisfied  QUERY_EQUALS at a word the program owns, carrying the word it contains
//     not        QUERY_EQUALS at that word, carrying a word it does not contain
//     late       QUERY_ADVANCES at the clock itself: it is satisfied, and each query waits out a step of the clock
//     unasked    nothing is put, and the side is written as -
//
// The clock is the first word of the page every Windows process shares that the protocol finds advancing. The bound
// is derived and never written in, and the count of runs it is read from is steered by the part, as a walk. Runs of
// satisfied queries are put unbound, and the bound is the largest of every run put, plus their spread, plus one step of
// the clock, the least the clock can distinguish. Each step of the walk puts as many runs again, each read against the
// bound the record so far gives, and reads the bound again over the doubled record. The walk ends on the first step
// whose runs all land under the bound, and only where that step is as long as the reach the trace leans on it for:
// every side still to be queried. A short step that lands under the bound shows nothing about a longer reach, and a run
// the part stalls lands in the record before the bound is taken. There is no count the walk stops at.
//
// The trace is put in sections, one a cycle. Before each cycle a satisfied run is put for every side the cycle queries,
// each read against the bound. Where every one lands under it, the bound still applies to the part and the cycle is
// put. Where one lands past it, the part moved since the bound was read, and the walk takes up the same record
// again for the reach still ahead before the cycle is put.
//
// How far the bound swings is recorded, section by section and in sum. The bound only grows, since a run can raise the
// largest or lower the least and never the reverse. Its whole swing is the steer cost, how hard the part pulled on
// the clock while the trace was put, and a section that swings where the sections before it did not marks work the
// part did and did not name: an interrupt, a stall, another process on the core. The least satisfied run is the base
// cost, and the base cost plus the steer cost is the cost indicator. Every figure is in the clock word's own counts,
// and every section's swing is written into the trace as a line gnascor_read.py passes over.
//
// A run that is satisfied and costs past the bound is written PAST_BOUND. The four baseline cycles gnascor_read.py
// reads its edge from are written at the head of the trace, from the first eight runs.
#include "../../../includes/platform/platform.h"
#include "../../../src/cu/transpiler/lstar/protocol/query/query_put.h"

#include "cellularum_laboro/cellularum_laboro.h"

// queries in one side's run: enough for a satisfied run to span several steps of the clock
#define TRACE_RUN 1000000ULL
// satisfied runs put unbound before the bound is first read: the eight the four baseline cycles are written from
#define TRACE_BASELINE 8u

#if defined(_WIN32)
static volatile unsigned int s_owned = 0x5a5au;
// The bound a late run has to pass, 0 until the bound is derived. The clock's step is not one length on every part,
// and a run of so many steps can land short of a bound read off runs of so many queries: a late run is put until its
// cost passes the bound, and late means that
static unsigned long long s_late_past = 0ULL;

// the record the bound is read from: the largest and least satisfied run, how many runs, the clock's step and the bound
typedef struct
{
    unsigned long long max;
    unsigned long long least;
    unsigned long long runs;
    unsigned long long step;
    unsigned long long bound;
} TraceRecord;

// one side's run: the type its queries came back as, and the clock's advance across it
static unsigned int trace_run(const char *spec, unsigned long long clock, unsigned long long *cost)
{
    Query query = {0};
    unsigned long long count = TRACE_RUN;
    const int late = (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = spec, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                                 .other = "late", .ci = EMBED_FALSE));
    if (late)
    {
        query.address = clock;
        query.qualifier = QUERY_ADVANCES;
        query.turns = 1ULL << 30;
        count = 0ULL;
    }
    else
    {
        // a pointer widened to the 64-bit integer an query carries, which host_entry.h narrows back to the same pointer
        query.address = (unsigned long long)&s_owned;
        query.qualifier = QUERY_EQUALS;
        query.word = (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = spec, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                                 .other = "satisfied", .ci = EMBED_FALSE))
                         ? 0x5a5au
                         : 0xa5a5u;
    }
    const unsigned int start = host_read(clock);
    for (unsigned long long turn = 0ULL; turn < count; turn += 1ULL)
    {
        query_put(&query);
    }
    // a late run waits out steps of the clock until its cost is past the bound
    while (late && ((unsigned long long)(host_read(clock) - start) <= s_late_past))
    {
        query_put(&query);
    }
    const unsigned int end = host_read(clock);
    *cost = (unsigned long long)(end - start);
    return query.type;
}

// a satisfied run put and added to the record; 1 where it lands under the bound the record had before it
static unsigned int trace_satisfied(TraceRecord *record, unsigned long long clock, unsigned long long *cost)
{
    trace_run("satisfied", clock, cost);
    record->max = (*cost > record->max) ? *cost : record->max;
    record->least = (*cost < record->least) ? *cost : record->least;
    record->runs += 1ULL;
    return (*cost <= record->bound) ? 1u : 0u;
}

// The walk over `record` for `reach` sides still to be queried: steps of as many runs again, until a step at least as
// long as the reach lands under the bound. The bound's swing across the walk is returned
static unsigned long long trace_walk(TraceRecord *record, unsigned long long clock, unsigned long long reach)
{
    const unsigned long long from = record->bound;
    unsigned long long length = 0ULL;
    unsigned int all_satisfied = 0u;
    while ((all_satisfied == 0u) || (length < reach))
    {
        length = record->runs;
        all_satisfied = 1u;
        for (unsigned long long run = 0ULL; run < length; run += 1ULL)
        {
            unsigned long long cost = 0ULL;
            all_satisfied = (trace_satisfied(record, clock, &cost) != 0u) ? all_satisfied : 0u;
        }
        const unsigned long long before = record->bound;
        record->bound = record->max + (record->max - record->least) + record->step;
        {
            VerbaLinea *const output_line = platform_line_out();
            mmgr_line_put(output_line, "  a step of ");
            mmgr_line_decimal(output_line, length, 1u);
            mmgr_line_put(output_line, " satisfied runs: the bound swings ");
            mmgr_line_decimal(output_line, record->bound - before, 1u);
            mmgr_line_put(output_line, ", to ");
            mmgr_line_decimal(output_line, record->bound, 1u);
            mmgr_line_put(output_line, " counts");
            mmgr_line_ch(output_line, '\n');
            platform_line_out_ended();
        }
    }
    s_late_past = record->bound;
    return record->bound - from;
}

static const char *trace_type(unsigned int type, unsigned long long cost, unsigned long long bound)
{
    if (type != QUERY_SATISFIED)
    {
        return "UNSATISFIED";
    }
    return (cost > bound) ? "PAST_BOUND" : "SATISFIED";
}

static void trace_side(PlatformFile *out, const char *spec, unsigned long long clock, unsigned long long bound)
{
    if (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = spec, .cap = PLATFORM_TEXT_TO_TERMINATOR, .other = "unasked",
                   .ci = EMBED_FALSE))
    {
        {
            mmgr_line_put(platform_file_line(out), "- - ");
        }
        return;
    }
    unsigned long long cost = 0ULL;
    const unsigned int type = trace_run(spec, clock, &cost);
    {
        mmgr_line_put(platform_file_line(out), trace_type(type, cost, bound));
        mmgr_line_put(platform_file_line(out), " ");
        mmgr_line_decimal(platform_file_line(out), cost, 1u);
        mmgr_line_put(platform_file_line(out), " ");
    }
}
#endif

int program_main(int count_of_words, char **words)
{
    if (count_of_words != 3)
    {
        {
            VerbaLinea *const output_line = platform_line_out();
            mmgr_line_put(output_line, "  gnascor_trace <scenario> <trace>");
            mmgr_line_ch(output_line, '\n');
            platform_line_out_ended();
        }
        return 2;
    }
#if defined(_WIN32)
    const unsigned long long page = 0x7ffe0000ULL;
    unsigned long long clock = 0ULL;
    for (unsigned long long word = 0ULL; (word < 16ULL) && (clock == 0ULL); word += 1ULL)
    {
        Query counts = {0};
        counts.address = page + (word * 4ULL);
        counts.qualifier = QUERY_ADVANCES;
        counts.turns = 1ULL << 26;
        if (query_put(&counts) == 1u)
        {
            clock = counts.address;
        }
    }
    if (clock == 0ULL)
    {
        {
            VerbaLinea *const output_line = platform_line_out();
            mmgr_line_put(output_line, "  no word of the shared page advanced: there is no clock to trace on");
            mmgr_line_ch(output_line, '\n');
            platform_line_out_ended();
        }
        return 1;
    }
    TraceRecord record = {0};
    record.least = ~0ULL;
    // one step of the clock: the advance a single late query waits out
    {
        Query once = {0};
        once.address = clock;
        once.qualifier = QUERY_ADVANCES;
        once.turns = 1ULL << 30;
        const unsigned int before = host_read(clock);
        query_put(&once);
        const unsigned int after = host_read(clock);
        record.step = (unsigned long long)(after - before);
    }

    // the reach the bound is leaned on for: every side the scenario queries
    PlatformFile *scenario = platform_file_open(words[1], "r");
    PlatformFile *out = platform_file_open(words[2], "w");
    if ((scenario == NULL) || (out == NULL))
    {
        {
            VerbaLinea *const output_line = platform_line_out();
            mmgr_line_put(output_line, "  could not open the scenario or the trace");
            mmgr_line_ch(output_line, '\n');
            platform_line_out_ended();
        }
        return 1;
    }
    unsigned long long ahead = 0ULL;
    char spec[32];
    PlatformFields scanned;
    while ((platform_fields_file(&scanned, scenario) && platform_field_word(&scanned, spec, 32u)))
    {
        ahead += (!EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = spec, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                              .other = "unasked", .ci = EMBED_FALSE))
                     ? 1ULL
                     : 0ULL;
    }
    (void)platform_file_seek(scenario, 0LL, PLATFORM_FILE_FROM_START);

    unsigned long long baseline[TRACE_BASELINE];
    for (unsigned int run = 0u; run < TRACE_BASELINE; run += 1u)
    {
        trace_satisfied(&record, clock, &baseline[run]);
    }
    record.bound = record.max + (record.max - record.least) + record.step;
    const unsigned long long first_bound = record.bound;
    trace_walk(&record, clock, ahead);

    {
        mmgr_line_put(platform_file_line(out), "# clock 0x");
        mmgr_line_hex(platform_file_line(out), clock, 1u);
        mmgr_line_put(platform_file_line(out), ", step ");
        mmgr_line_decimal(platform_file_line(out), record.step, 1u);
        mmgr_line_put(platform_file_line(out), ", bound ");
        mmgr_line_decimal(platform_file_line(out), record.bound, 1u);
        mmgr_line_put(platform_file_line(out), " from ");
        mmgr_line_decimal(platform_file_line(out), record.runs, 1u);
        mmgr_line_put(platform_file_line(out), " unbound satisfied runs (");
        mmgr_line_decimal(platform_file_line(out), record.least, 1u);
        mmgr_line_put(platform_file_line(out), " to ");
        mmgr_line_decimal(platform_file_line(out), record.max, 1u);
        mmgr_line_put(platform_file_line(out), ")\n");
    }
    for (unsigned int run = 0u; run < 4u; run += 1u)
    {
        mmgr_line_put(platform_file_line(out), "SATISFIED ");
        mmgr_line_decimal(platform_file_line(out), baseline[2u * run], 1u);
        mmgr_line_put(platform_file_line(out), " SATISFIED ");
        mmgr_line_decimal(platform_file_line(out), baseline[(2u * run) + 1u], 1u);
        mmgr_line_put(platform_file_line(out), " ");
        mmgr_line_decimal(platform_file_line(out), record.bound, 1u);
        mmgr_line_put(platform_file_line(out), "\n");
    }
    char left[32];
    char right[32];
    unsigned int cycles = 0u;
    while ((platform_fields_file(&scanned, scenario) && platform_field_word(&scanned, left, 32u) &&
            platform_field_word(&scanned, right, 32u)))
    {
        // the section's check: a satisfied run for every side the cycle queries, each read against the bound
        const unsigned long long reach =
            ((!EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = left, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                          .other = "unasked", .ci = EMBED_FALSE))
                 ? 1ULL
                 : 0ULL) +
            ((!EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = right, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                          .other = "unasked", .ci = EMBED_FALSE))
                 ? 1ULL
                 : 0ULL);
        unsigned int all_satisfied = 1u;
        for (unsigned long long run = 0ULL; run < reach; run += 1ULL)
        {
            unsigned long long cost = 0ULL;
            all_satisfied = (trace_satisfied(&record, clock, &cost) != 0u) ? all_satisfied : 0u;
        }
        unsigned long long swing = 0ULL;
        if (all_satisfied == 0u)
        {
            swing = trace_walk(&record, clock, ahead);
        }
        {
            VerbaLinea *const output_line = platform_line_out();
            mmgr_line_put(output_line, "  cycle ");
            mmgr_line_decimal(output_line, cycles + 1u, 1u);
            mmgr_line_put(output_line, ": the bound swings ");
            mmgr_line_decimal(output_line, swing, 1u);
            mmgr_line_put(output_line, ", to ");
            mmgr_line_decimal(output_line, record.bound, 1u);
            mmgr_line_put(output_line, " counts");
            mmgr_line_ch(output_line, '\n');
            platform_line_out_ended();
        }
        {
            mmgr_line_put(platform_file_line(out), "# cycle ");
            mmgr_line_decimal(platform_file_line(out), cycles + 1u, 1u);
            mmgr_line_put(platform_file_line(out), " swing ");
            mmgr_line_decimal(platform_file_line(out), swing, 1u);
            mmgr_line_put(platform_file_line(out), " bound ");
            mmgr_line_decimal(platform_file_line(out), record.bound, 1u);
            mmgr_line_put(platform_file_line(out), "\n");
        }
        trace_side(out, left, clock, record.bound);
        trace_side(out, right, clock, record.bound);
        {
            mmgr_line_decimal(platform_file_line(out), record.bound, 1u);
            mmgr_line_put(platform_file_line(out), "\n");
        }
        ahead -= reach;
        cycles += 1u;
    }
    const unsigned long long steer = record.bound - first_bound;
    {
        mmgr_line_put(platform_file_line(out), "# base cost ");
        mmgr_line_decimal(platform_file_line(out), record.least, 1u);
        mmgr_line_put(platform_file_line(out), ", steer cost ");
        mmgr_line_decimal(platform_file_line(out), steer, 1u);
        mmgr_line_put(platform_file_line(out), ", cost indicator ");
        mmgr_line_decimal(platform_file_line(out), record.least + steer, 1u);
        mmgr_line_put(platform_file_line(out), "\n");
    }
    platform_file_close(scenario);
    platform_file_close(out);
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "  ");
        mmgr_line_decimal(output_line, cycles, 1u);
        mmgr_line_put(output_line, " cycles traced on the clock at 0x");
        mmgr_line_hex(output_line, clock, 1u);
        mmgr_line_put(output_line, ", bound ");
        mmgr_line_decimal(output_line, record.bound, 1u);
        mmgr_line_put(output_line, " counts from ");
        mmgr_line_decimal(output_line, record.runs, 1u);
        mmgr_line_put(output_line, " satisfied runs");
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "  base cost ");
        mmgr_line_decimal(output_line, record.least, 1u);
        mmgr_line_put(output_line, ", steer cost ");
        mmgr_line_decimal(output_line, steer, 1u);
        mmgr_line_put(output_line, ", cost indicator ");
        mmgr_line_decimal(output_line, record.least + steer, 1u);
        mmgr_line_put(output_line, " counts");
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }
    return 0;
#else
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "  no shared page named to this program on this platform: nothing is traced");
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }
    return 0;
#endif
}
