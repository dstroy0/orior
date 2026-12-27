// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// gnascor_trace.c: a trace of real queries for gnascor_read.py. The program puts it to the host one cycle at a time
//
//     gnascor_trace <scenario> <trace>
//
// A scenario holds one line for each cycle, with a spec for each side: satisfied, not, late or unasked. Each side is a
// run of queries through query_put (src/cu/transpiler/lstar/protocol/query/query_put.h) between two reads of the clock.
// Its trace line holds the type that its queries gave back, and the advance of the clock across the run. The specs give
// these runs.
//
//     `satisfied`  QUERY_EQUALS at a word that the program owns, with the word that it holds.
//     `not`        QUERY_EQUALS at that word, with a word that it does not hold.
//     `late`       QUERY_ADVANCES at the clock: the query holds, and each query waits for a step of the clock.
//     `unasked`    the program puts nothing, and writes the side as -.
//
// The clock is the first word of the page that every Windows process shares and that the protocol finds in motion. The
// program finds the bound from the part and never writes it in. The part sets how many runs the bound comes from, as
// a walk.
//
// First the program puts runs of satisfied queries with no bound. The bound is the largest run, plus the spread of the
// runs, plus one step of the clock. One step of the clock is the least that the clock can show.
//
// Each step of the walk puts as many runs again, and reads each against the bound of the record so far. Then it reads
// the bound again over the record of double length. The walk ends on the first step whose runs all land under the
// bound. That step must also be as long as the reach of the trace, which is every side that the trace has yet to put.
// A short step under the bound shows nothing about a longer reach. A run that the part stalls goes into the record
// before the program reads the bound, and no count stops the walk.
//
// The program puts the trace in sections, one for each cycle. Before each cycle, it puts a satisfied run for each side
// that the cycle asks, and reads each against the bound. Where each one lands under the bound, the bound still applies
// to the part, and the program puts the cycle. Where one lands past the bound, the part moved after the program read
// the bound. Then the walk takes up the same record again for the reach ahead, and the program puts the cycle after it.
//
// A satisfied side of the cycle that lands past the bound shows that the part moved while the cycle ran. The program
// keeps that cycle in the trace as a line that starts with #. Then the walk takes up the record again, and the program
// puts the cycle again.
//
// The program records how far the bound moves, in each section and in total. The bound only grows, because a run can
// raise the largest or lower the least, and never the reverse. Its total movement is the steer cost, the pull of the
// part on the clock during the trace. A section can move the bound where the sections before it did not. That shows
// work that the part did not name: an interrupt, a stall, or another process on the core.
//
// The least satisfied run is the base cost. The base cost plus the steer cost is the cost indicator. Each figure is in
// the counts of the clock word. The program writes the movement of each section into the trace as a line that
// gnascor_read.py passes over. A satisfied run that costs past the bound is PAST_BOUND in the trace. The head of the
// trace holds the four baseline cycles that gnascor_read.py reads its edge from, from the first eight runs.
#include "../../../includes/platform/platform.h"
#include "../../../src/cu/transpiler/lstar/protocol/query/query_put.h"

#include "cellularum_laboro/cellularum_laboro.h"

// the queries in the run of one side: enough that a satisfied run lasts for several steps of the clock
#define TRACE_RUN 1000000ULL
// the satisfied runs that the program puts with no bound before it first reads the bound. The four baseline cycles
// come from these eight runs
#define TRACE_BASELINE 8u

#if defined(_WIN32)
static volatile unsigned int s_owned = 0x5a5au;
// The bound that a late run must pass, 0 until the program finds the bound. The step of the clock does not have one
// length on every part. Thus a run of a fixed count of steps can land short of a bound from runs of a fixed count of
// queries. The program puts a late run until its cost passes the bound
static unsigned long long s_late_past = 0ULL;

// the record of the bound: the largest and least satisfied run, the count of runs, the step of the clock, and the
// bound
typedef struct
{
    unsigned long long max;
    unsigned long long least;
    unsigned long long runs;
    unsigned long long step;
    unsigned long long bound;
} TraceRecord;

// the run of one side: the type that its queries gave back, and the advance of the clock across it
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

// The walk over `record` for the `reach` sides that the trace has yet to put. Each step puts as many runs again, until
// a step at least as long as the reach lands under the bound. The return is how far the walk moves the bound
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

// One side of a cycle put, and its type and cost written onto `line`. The return is 1 where the side holds the bound.
// It is 0 where the spec of the side reads satisfied and its run costs past the bound. Then the part moved while the
// cycle ran, and the call adds the cost of the run to `record`
static unsigned int trace_side(VerbaLinea *line, const char *spec, unsigned long long clock, TraceRecord *record)
{
    if (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = spec, .cap = PLATFORM_TEXT_TO_TERMINATOR, .other = "unasked",
                   .ci = EMBED_FALSE))
    {
        mmgr_line_put(line, "- - ");
        return 1u;
    }
    unsigned long long cost = 0ULL;
    const unsigned int type = trace_run(spec, clock, &cost);
    mmgr_line_put(line, trace_type(type, cost, record->bound));
    mmgr_line_put(line, " ");
    mmgr_line_decimal(line, cost, 1u);
    mmgr_line_put(line, " ");
    const int satisfied = (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = spec, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                                      .other = "satisfied", .ci = EMBED_FALSE));
    if (!satisfied || (cost <= record->bound))
    {
        return 1u;
    }
    record->max = (cost > record->max) ? cost : record->max;
    record->runs += 1ULL;
    return 0u;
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

    // the reach of the bound: every side that the scenario asks
    PlatformFile *scenario = platform_file_open(words[1], "r");
    PlatformFile *out = platform_file_open(words[2], "w");
    if ((scenario == EMBED_NULL) || (out == EMBED_NULL))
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
        // The program puts the cycle until both sides hold the bound. A satisfied side past the bound shows that the
        // part moved while the cycle ran. The trace keeps that cycle as a line that starts with #, which
        // gnascor_read.py passes over. Then the walk takes up the record again, and the program puts the cycle again
        char cycle_text[160];
        unsigned int disturbed = 0u;
        for (;;)
        {
            const unsigned long long bound = record.bound;
            VerbaLinea cycle_line = mmgr_line_over(cycle_text, EMBED_SIZEOF(cycle_text));
            const unsigned int left_held = trace_side(&cycle_line, left, clock, &record);
            const unsigned int right_held = trace_side(&cycle_line, right, clock, &record);
            mmgr_line_decimal(&cycle_line, bound, 1u);
            (void)mmgr_line_finish(&cycle_line);
            if ((left_held != 0u) && (right_held != 0u))
            {
                break;
            }
            mmgr_line_put(platform_file_line(out), "# disturbed ");
            mmgr_line_put(platform_file_line(out), cycle_text);
            mmgr_line_put(platform_file_line(out), "\n");
            disturbed += 1u;
            swing += trace_walk(&record, clock, ahead);
        }
        {
            VerbaLinea *const output_line = platform_line_out();
            mmgr_line_put(output_line, "  cycle ");
            mmgr_line_decimal(output_line, cycles + 1u, 1u);
            mmgr_line_put(output_line, ": the bound swings ");
            mmgr_line_decimal(output_line, swing, 1u);
            mmgr_line_put(output_line, ", to ");
            mmgr_line_decimal(output_line, record.bound, 1u);
            mmgr_line_put(output_line, " counts, ");
            mmgr_line_decimal(output_line, disturbed, 1u);
            mmgr_line_put(output_line, " put again");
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
            mmgr_line_put(platform_file_line(out), cycle_text);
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
