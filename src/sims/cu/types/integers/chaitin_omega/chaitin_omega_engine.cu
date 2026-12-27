// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// chaitin_omega_engine.cu: the engine
//
// The live terms stay between two rounds in movable cells of the device, which grow as the pool grows. Each round
// takes its cells on the temporary tier and copies the live terms into them on the device. It admits its jobs there,
// runs its kernels and the record machine on them, and copies its retained terms back into the movable cells. It then
// gives its cells back, the last taken first
#include "../../../../../../includes/platform/platform_device.h"
#include "chaitin_omega_internal.h"
#include "memoria_operor/memoria_operor.h"

// the reduct programs at max, one for each set of widths that a round needs
#define OMEGA_PROGRAMS_MAX 256u

// The reduct programs that the run loaded, each with its key of widths, in a table at a fixed bound with their count.
// The widths of the rounds take few values, and a search of the table finds a program again
static OmegaProgram s_programs[OMEGA_PROGRAMS_MAX];
static unsigned long long s_program_keys[OMEGA_PROGRAMS_MAX];
static embed_word s_program_count = 0u;

// The cells of the live terms of a round at `extent`, the first cells of the round's list. 1, or 0 where the pool
// cannot meet a cell. The list then gives back the cells that it took, and is empty
static int omega_round_live_room(OmegaBuffer *buffers, TesseraJobCells *round, const OmegaPoolExtent *extent)
{
    static const OmegaBufferName s_parts[OMEGA_LIVE_PARTS] = {OMEGA_BUFFER_TERMS, OMEGA_BUFFER_TOKENS,
                                                              OMEGA_BUFFER_STORED, OMEGA_BUFFER_ENDS};
    embed_word bytes[OMEGA_LIVE_PARTS];
    omega_extent_bytes(extent, bytes);
    for (unsigned int part = 0u; part < OMEGA_LIVE_PARTS; part += 1u)
    {
        if (!omega_buffer_room(buffers, round, s_parts[part], bytes[part]))
        {
            tessera_job_cells_given(round);
            return 0;
        }
    }
    return 1;
}

int omega_engine(SimResults *results, const OmegaCounts *counts, const char *ledger, OmegaEngineReport *report,
                 OmegaCrossed *crossed, OmegaResults *fates)
{
    omega_results_open(fates);
    EMBED_CALL(memor.set, MemoriaCfg, .dst = report, .bytes = EMBED_SIZEOF(*report), .val = 0);
    // The plan: each length in rank order, cut every OMEGA_ENGINE_JOB terms. The call counts the jobs first, then takes
    // one cell of the temporary tier at that count, and gives it back before it returns
    embed_word job_room = 0u;
    for (unsigned int length = 2u; length <= counts->length; length += 1u)
    {
        const unsigned long long total = omega_count(counts, length, 0u);
        job_room += (embed_word)((total + OMEGA_ENGINE_JOB - 1ULL) / OMEGA_ENGINE_JOB);
    }
    OmegaEngineJob *const jobs = (OmegaEngineJob *)omega_taken(job_room, EMBED_SIZEOF(OmegaEngineJob), 1);
    // the jobs of the ledger, on the temporary tier after the plan, given back before the cells after them
    OmegaEngineJob *retained = EMBED_NULL;
    const embed_word retained_count = (ledger != EMBED_NULL) ? omega_engine_ledger_read(ledger, &retained) : 0u;
    embed_word job_count = 0u;
    for (unsigned int length = 2u; length <= counts->length; length += 1u)
    {
        const unsigned long long total = omega_count(counts, length, 0u);
        for (unsigned long long from = 0ULL; from < total; from += OMEGA_ENGINE_JOB)
        {
            OmegaEngineJob job;
            job.length = length;
            job.from = from;
            job.count = ((total - from) < OMEGA_ENGINE_JOB) ? (total - from) : OMEGA_ENGINE_JOB;
            job.settled = 0ULL;
            omega_results_open(&job.results);
            const OmegaEngineJob *found = EMBED_NULL;
            for (embed_word at = 0u; at < retained_count; at += 1u)
            {
                if ((retained[at].length == length) && (retained[at].from == from) && (retained[at].count == job.count))
                {
                    found = &retained[at];
                    break;
                }
            }
            if (found != EMBED_NULL)
            {
                omega_merge(fates, &found->results);
                report->jobs_retained += 1ULL;
                continue;
            }
            jobs[job_count] = job;
            job_count += 1u;
            crossed->owed += (length <= OMEGA_ENGINE_CROSS_MAX) ? job.count : 0ULL;
        }
    }
    omega_given(retained);
    // the tokens of each job, which a round counts before it takes the cells that its admitted jobs fill
    unsigned long long *const job_tokens =
        (unsigned long long *)omega_taken(job_room, EMBED_SIZEOF(unsigned long long), 1);
    EngineError error;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &error, .bytes = EMBED_SIZEOF(error), .val = 0);
    OmegaBuffer buffers[OMEGA_BUFFERS];
    EMBED_CALL(memor.set, MemoriaCfg, .dst = buffers, .bytes = EMBED_SIZEOF(buffers), .val = 0);
    // The cells of the temporary tier of the device in three lists, each given back newest first. The engine's list
    // lasts as long as the engine runs, the round's list a round, and the attempt's list one fit of the round's buffers
    TesseraJobCells engine_cells;
    TesseraJobCells round_cells;
    TesseraJobCells attempt_cells;
    tessera_job_cells_begun(&engine_cells, (unsigned int)platform_place_g_program_owner);
    tessera_job_cells_begun(&round_cells, (unsigned int)platform_place_g_program_owner);
    tessera_job_cells_begun(&attempt_cells, (unsigned int)platform_place_g_program_owner);
    OmegaLive live;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &live, .bytes = EMBED_SIZEOF(live), .val = 0);
    OmegaPoolExtent extent = {0ULL, 0ULL, 0ULL, 0ULL};
    // the tables of the settle's type check, for a program of OMEGA_LENGTH_MAX bits at max
    OmegaRewrite rewrite;
    omega_rewrite_taken(&rewrite, OMEGA_LENGTH_MAX, 1);
    const embed_word word = EMBED_SIZEOF(unsigned long long);
    // the counts and the round's totals, which last as long as the engine runs
    int ok = omega_buffer_room(buffers, &engine_cells, OMEGA_BUFFER_COUNTS, EMBED_SIZEOF(counts->count)) &&
             omega_buffer_room(buffers, &engine_cells, OMEGA_BUFFER_TOTALS, EMBED_SIZEOF(OmegaRoundTotals));
    if (ok == 0)
    {
        sim_check(results, 0, "engine: the device stores the counts and the round's totals");
    }
    ok = ok && sim_status_check(results,
                                !platform_device_crossed_into(buffers[OMEGA_BUFFER_COUNTS].data, counts->count,
                                                              EMBED_SIZEOF(counts->count)),
                                "engine: counts");
    OmegaRoundTotals *const totals = OMEGA_BUFFER(buffers, OMEGA_BUFFER_TOTALS, OmegaRoundTotals);
    embed_word next_job = 0u;
    const unsigned long long start = platform_clock_ns();
    unsigned long long report_at = 1ULL;
    while ((ok != 0) && ((next_job < job_count) || (extent.live > 0ULL)))
    {
        // Jobs join while fewer than OMEGA_ENGINE_REFILL terms are live. The round counts their tokens first, then
        // takes the cells of the live terms with them. A job that the pool cannot meet waits for the pool to drain
        OmegaPoolExtent planned = extent;
        embed_word admit_end = next_job;
        while ((ok != 0) && (admit_end < job_count) && (planned.live < OMEGA_ENGINE_REFILL))
        {
            const int counted = omega_pool_job_tokens(results, buffers, &jobs[admit_end], &job_tokens[admit_end]);
            ok = (counted != 0);
            if (counted != 1)
            {
                break;
            }
            planned.live += jobs[admit_end].count;
            planned.tokens += job_tokens[admit_end];
            planned.stored += job_tokens[admit_end];
            planned.ends += job_tokens[admit_end] + jobs[admit_end].count;
            admit_end += 1u;
        }
        while ((ok != 0) && !omega_round_live_room(buffers, &round_cells, &planned))
        {
            if (admit_end == next_job)
            {
                sim_check(results, 0, "engine: the device stores the round's live terms");
                ok = 0;
                break;
            }
            admit_end -= 1u;
            planned.live -= jobs[admit_end].count;
            planned.tokens -= job_tokens[admit_end];
            planned.stored -= job_tokens[admit_end];
            planned.ends -= job_tokens[admit_end] + jobs[admit_end].count;
        }
        ok = ok && ((extent.live == 0ULL) || omega_live_copied_out(results, &live, buffers, &extent));
        while ((ok != 0) && (next_job < admit_end))
        {
            const int admitted =
                omega_pool_insert_job(results, buffers, &jobs[next_job], (unsigned int)next_job, &extent);
            if (admitted != 1)
            {
                sim_check(results, 0, "engine: a counted job joins the round's live terms");
                ok = 0;
                break;
            }
            next_job += 1u;
        }
        if ((ok != 0) && (extent.live == 0ULL))
        {
            sim_check(results, 0, "engine: the device stores a job's terms");
            ok = 0;
        }
        const embed_word live_bytes = (embed_word)extent.live * word;
        if (ok != 0)
        {
            ok = omega_buffer_room(buffers, &round_cells, OMEGA_BUFFER_FRAMES, (embed_word)extent.tokens) &&
                 omega_buffer_room(buffers, &round_cells, OMEGA_BUFFER_INNER_FRAMES, (embed_word)extent.tokens) &&
                 omega_buffer_room(buffers, &round_cells, OMEGA_BUFFER_OUT_SIZES, live_bytes) &&
                 omega_buffer_room(buffers, &round_cells, OMEGA_BUFFER_OUT_BASES, live_bytes);
            if (ok == 0)
            {
                sim_check(results, 0, "engine: the device stores the round's survey");
            }
        }
        if (ok == 0)
        {
            break;
        }
        OmegaTerm *const terms = OMEGA_BUFFER(buffers, OMEGA_BUFFER_TERMS, OmegaTerm);
        const OmegaToken *const tokens = OMEGA_BUFFER(buffers, OMEGA_BUFFER_TOKENS, OmegaToken);
        unsigned long long *const device_out_sizes = OMEGA_BUFFER(buffers, OMEGA_BUFFER_OUT_SIZES, unsigned long long);
        unsigned long long *const out_bases = OMEGA_BUFFER(buffers, OMEGA_BUFFER_OUT_BASES, unsigned long long);
        // the terms that step this round and the widths of their records
        ok = sim_status_check(results,
                              !platform_device_filled(totals, (unsigned char)(0), EMBED_SIZEOF(OmegaRoundTotals)),
                              "engine: totals");
        PLATFORM_DEVICE_LAUNCH(omega_pool_survey, omega_pool_grid(extent.live), OMEGA_POOL_BLOCK, 0u, terms,
                               extent.live, tokens, OMEGA_BUFFER(buffers, OMEGA_BUFFER_FRAMES, unsigned char),
                               device_out_sizes, totals);
        OmegaRoundTotals found;
        ok = ok && sim_status_check(results, !platform_device_waited(), "engine: survey") &&
             sim_status_check(results, !platform_device_crossed_out(&found, totals, EMBED_SIZEOF(found)),
                              "engine: survey read");
        unsigned long long out_total = 0ULL;
        ok = ok && omega_buffer_scan(results, device_out_sizes, out_bases, extent.live, &out_total);
        if (ok == 0)
        {
            break;
        }
        report->max_tokens = (found.max_tokens > report->max_tokens) ? found.max_tokens : report->max_tokens;
        OmegaRoundWidths widths;
        widths.token_bits = omega_engine_bits_of(found.max_token) + 1u;
        widths.depth_bits = omega_engine_bits_of(found.max_depth);
        widths.bound_bits = omega_engine_bits_of(found.max_bound);
        widths.token_limbs = (widths.token_bits + 31u) / 32u;
        widths.plan_limbs = (widths.depth_bits + widths.bound_bits + 2u + 31u) / 32u;
        // the record program for this round's widths
        const unsigned long long key = ((unsigned long long)widths.token_bits << 40u) |
                                       ((unsigned long long)widths.depth_bits << 20u) | widths.bound_bits;
        embed_word found_program = s_program_count;
        for (embed_word at = 0u; at < s_program_count; at += 1u)
        {
            found_program = (s_program_keys[at] == key) ? at : found_program;
        }
        if (found_program == s_program_count)
        {
            if (s_program_count == OMEGA_PROGRAMS_MAX)
            {
                omega_refused("the reduct programs pass their table");
            }
            OmegaProgram *const made = &s_programs[s_program_count];
            made->token_bits = widths.token_bits;
            made->depth_bits = widths.depth_bits;
            made->bound_bits = widths.bound_bits;
            if (omega_program_load(made, &error) == 0)
            {
                sim_check(results, 0, "engine: the reduct program encodes and loads for the round's widths");
                ok = 0;
                break;
            }
            s_program_keys[s_program_count] = key;
            s_program_count += 1u;
        }
        const OmegaProgram *const program = &s_programs[found_program];
        const unsigned int out_limbs = program->layout.out_limbs;
        // The round's buffers, and the movable cells of the live terms grown to hold the retained terms at max. While
        // the device cannot fit them, the run gives back the cells of the attempt. It then parks the stepping term with
        // the largest reduct as outgrown, and arranges the reducts again without it
        const OmegaBufferName round_buffers[19] = {OMEGA_BUFFER_PACKED,          OMEGA_BUFFER_PLANS,
                                                   OMEGA_BUFFER_INDEX,           OMEGA_BUFFER_OUT,
                                                   OMEGA_BUFFER_REDUCTS,         OMEGA_BUFFER_REDUCT_ENDS,
                                                   OMEGA_BUFFER_RETAINED_TERMS,  OMEGA_BUFFER_RETAINED_TOKENS,
                                                   OMEGA_BUFFER_RETAINED_STORED, OMEGA_BUFFER_RETAINED_ENDS,
                                                   OMEGA_BUFFER_SETTLED,         OMEGA_BUFFER_PLACES,
                                                   OMEGA_BUFFER_PLACE_BASES,     OMEGA_BUFFER_TOKEN_SIZES,
                                                   OMEGA_BUFFER_TOKEN_BASES,     OMEGA_BUFFER_STORED_SIZES,
                                                   OMEGA_BUFFER_STORED_BASES,    OMEGA_BUFFER_END_SIZES,
                                                   OMEGA_BUFFER_END_BASES};
        int reserved = 0;
        while ((ok != 0) && (reserved == 0))
        {
            const unsigned long long lanes = (out_total < OMEGA_ENGINE_SWEEP) ? out_total : OMEGA_ENGINE_SWEEP;
            const embed_word limb = EMBED_SIZEOF(unsigned int);
            const embed_word bytes[19] = {(embed_word)extent.tokens * widths.token_limbs * limb,
                                          (embed_word)out_total * widths.plan_limbs * limb,
                                          (embed_word)out_total * 2u * limb,
                                          (embed_word)lanes * out_limbs * limb,
                                          (embed_word)out_total * EMBED_SIZEOF(OmegaToken),
                                          (embed_word)(out_total + extent.live) * word,
                                          (embed_word)extent.live * EMBED_SIZEOF(OmegaTerm),
                                          (embed_word)out_total * EMBED_SIZEOF(OmegaToken),
                                          (embed_word)(extent.stored + out_total) * EMBED_SIZEOF(OmegaToken),
                                          (embed_word)(extent.ends + out_total + extent.live) * word,
                                          (embed_word)extent.live * EMBED_SIZEOF(OmegaSettled),
                                          live_bytes,
                                          live_bytes,
                                          live_bytes,
                                          live_bytes,
                                          live_bytes,
                                          live_bytes,
                                          live_bytes,
                                          live_bytes};
            reserved = 1;
            for (unsigned int buffer = 0u; (reserved != 0) && (buffer < 19u); buffer += 1u)
            {
                reserved = omega_buffer_room(buffers, &attempt_cells, round_buffers[buffer], bytes[buffer]);
            }
            const embed_word retained_bytes[OMEGA_LIVE_PARTS] = {bytes[6], bytes[7], bytes[8], bytes[9]};
            reserved = reserved && omega_live_room(&live, retained_bytes);
            if (reserved != 0)
            {
                continue;
            }
            tessera_job_cells_given(&attempt_cells);
            // the reduct sizes of the live terms, in a cell of the temporary tier at their count
            unsigned long long *const out_sizes =
                (unsigned long long *)omega_taken(extent.live, EMBED_SIZEOF(unsigned long long), 1);
            ok = sim_status_check(results, !platform_device_crossed_out(out_sizes, device_out_sizes, live_bytes),
                                  "engine: reduct sizes");
            embed_word largest = 0u;
            for (embed_word at = 1u; at < (embed_word)extent.live; at += 1u)
            {
                largest = (out_sizes[at] > out_sizes[largest]) ? at : largest;
            }
            const unsigned long long largest_size = out_sizes[largest];
            omega_given(out_sizes);
            if ((ok != 0) && (largest_size == 0ULL))
            {
                sim_check(results, 0, "engine: the device fits a round once every reduct is parked");
                ok = 0;
            }
            const int grew = OMEGA_GREW;
            const unsigned long long none = 0ULL;
            ok = ok &&
                 sim_status_check(results,
                                  !platform_device_crossed_into(&terms[largest].fate, &grew, EMBED_SIZEOF(grew)),
                                  "engine: park") &&
                 sim_status_check(results,
                                  !platform_device_crossed_into(&device_out_sizes[largest], &none, EMBED_SIZEOF(none)),
                                  "engine: park") &&
                 omega_buffer_scan(results, device_out_sizes, out_bases, extent.live, &out_total);
            report->parked += (ok != 0) ? 1ULL : 0ULL;
        }
        if ((ok != 0) && (extent.tokens > OMEGA_ENGINE_INDEX_MAX))
        {
            sim_check(results, 0, "engine: every token a round reads sits within the engine's 32-bit index");
            ok = 0;
        }
        if (ok == 0)
        {
            break;
        }
        unsigned int *const packed = OMEGA_BUFFER(buffers, OMEGA_BUFFER_PACKED, unsigned int);
        unsigned int *const plans = OMEGA_BUFFER(buffers, OMEGA_BUFFER_PLANS, unsigned int);
        unsigned int *const index = OMEGA_BUFFER(buffers, OMEGA_BUFFER_INDEX, unsigned int);
        unsigned int *const out = OMEGA_BUFFER(buffers, OMEGA_BUFFER_OUT, unsigned int);
        OmegaToken *const reducts = OMEGA_BUFFER(buffers, OMEGA_BUFFER_REDUCTS, OmegaToken);
        if (out_total > 0ULL)
        {
            PLATFORM_DEVICE_LAUNCH(omega_pool_pack, omega_pool_grid(extent.tokens), OMEGA_POOL_BLOCK, 0u, tokens,
                                   extent.tokens, widths, packed);
            PLATFORM_DEVICE_LAUNCH(
                omega_pool_place, omega_pool_grid(extent.live), OMEGA_POOL_BLOCK, 0u, terms, extent.live, tokens,
                out_bases, OMEGA_BUFFER(buffers, OMEGA_BUFFER_FRAMES, unsigned char),
                OMEGA_BUFFER(buffers, OMEGA_BUFFER_INNER_FRAMES, unsigned char), widths, plans, index);
            ok = sim_status_check(results, !platform_device_waited(), "engine: pack and arrange");
            // the sweeps: every token of the pool is member 0, and each sweep's plans member 1 from its first lane
            for (unsigned long long first = 0ULL; (ok != 0) && (first < out_total); first += OMEGA_ENGINE_SWEEP)
            {
                const unsigned long long lanes =
                    ((out_total - first) < OMEGA_ENGINE_SWEEP) ? (out_total - first) : OMEGA_ENGINE_SWEEP;
                const CycleRecordRunRequest run = {program->record,
                                                   {packed, &plans[first * widths.plan_limbs], EMBED_NULL},
                                                   {extent.tokens, lanes, 0ULL},
                                                   &index[2ULL * first],
                                                   lanes,
                                                   out,
                                                   &error};
                if (cycle_record_run(&run) == CYCLE_ERROR)
                {
                    sim_check(results, 0, "engine: the record machine runs the round's sweep");
                    ok = 0;
                    break;
                }
                PLATFORM_DEVICE_LAUNCH(omega_pool_unpack, omega_pool_grid(lanes), OMEGA_POOL_BLOCK, 0u, out, lanes,
                                       out_limbs, program->out_offset, program->out_bits, &reducts[first], totals);
                ok = sim_status_check(results, !platform_device_waited(), "engine: reducts");
                report->sweeps += 1ULL;
                report->records += lanes;
            }
            unsigned int unread = 0u;
            ok = ok &&
                 sim_status_check(results, !platform_device_crossed_out(&unread, &totals->unread, EMBED_SIZEOF(unread)),
                                  "engine: reducts read");
            if ((ok != 0) && (unread != 0u))
            {
                sim_check(results, 0, "engine: every reduct token is read back whole");
                ok = 0;
            }
            PLATFORM_DEVICE_LAUNCH(omega_pool_watch, omega_pool_grid(extent.live), OMEGA_POOL_BLOCK, 0u, terms,
                                   extent.live, reducts, out_bases,
                                   OMEGA_BUFFER(buffers, OMEGA_BUFFER_STORED, OmegaToken),
                                   OMEGA_BUFFER(buffers, OMEGA_BUFFER_ENDS, unsigned long long),
                                   OMEGA_BUFFER(buffers, OMEGA_BUFFER_REDUCT_ENDS, unsigned long long));
            ok = ok && sim_status_check(results, !platform_device_waited(), "engine: watch");
        }
        if (ok == 0)
        {
            break;
        }
        report->rounds += 1ULL;
        // the settled leave the pool into their jobs; the ledger takes a job whose every term settled
        PLATFORM_DEVICE_LAUNCH(omega_pool_settled, omega_pool_grid(extent.live), OMEGA_POOL_BLOCK, 0u, terms,
                               extent.live, OMEGA_BUFFER(buffers, OMEGA_BUFFER_SETTLED, OmegaSettled), totals);
        unsigned long long settled_count = 0ULL;
        ok = sim_status_check(results, !platform_device_waited(), "engine: settled") &&
             sim_status_check(
                 results, !platform_device_crossed_out(&settled_count, &totals->settled, EMBED_SIZEOF(settled_count)),
                 "engine: settled count");
        // the round's settled terms, in a cell of the temporary tier at their count
        OmegaSettled *const settled =
            (OmegaSettled *)omega_taken(ok ? settled_count : 0ULL, EMBED_SIZEOF(OmegaSettled), 1);
        ok = ok &&
             ((settled_count == 0ULL) ||
              sim_status_check(results,
                               !platform_device_crossed_out(settled, buffers[OMEGA_BUFFER_SETTLED].data,
                                                            (embed_word)settled_count * EMBED_SIZEOF(OmegaSettled)),
                               "engine: settled read"));
        for (embed_word at = 0u; (ok != 0) && (at < (embed_word)settled_count); at += 1u)
        {
            const OmegaSettled *const one = &settled[at];
            report->max_steps = (one->steps > report->max_steps) ? one->steps : report->max_steps;
            OmegaEngineJob *const job = &jobs[one->job];
            omega_engine_settle(counts, job, one, &rewrite, crossed);
            if (job->settled == job->count)
            {
                if ((ledger != EMBED_NULL) && (omega_engine_ledger_write(ledger, job) == 0))
                {
                    sim_check(results, 0, "engine: the ledger takes each finished job");
                    ok = 0;
                }
                omega_merge(fates, &job->results);
                report->jobs_run += 1ULL;
            }
        }
        omega_given(settled);
        // the retained terms move into the retained buffers, in pool order
        unsigned long long *const places = OMEGA_BUFFER(buffers, OMEGA_BUFFER_PLACES, unsigned long long);
        unsigned long long *const token_sizes = OMEGA_BUFFER(buffers, OMEGA_BUFFER_TOKEN_SIZES, unsigned long long);
        unsigned long long *const stored_sizes = OMEGA_BUFFER(buffers, OMEGA_BUFFER_STORED_SIZES, unsigned long long);
        unsigned long long *const end_sizes = OMEGA_BUFFER(buffers, OMEGA_BUFFER_END_SIZES, unsigned long long);
        unsigned long long *const place_bases = OMEGA_BUFFER(buffers, OMEGA_BUFFER_PLACE_BASES, unsigned long long);
        unsigned long long *const token_bases = OMEGA_BUFFER(buffers, OMEGA_BUFFER_TOKEN_BASES, unsigned long long);
        unsigned long long *const stored_bases = OMEGA_BUFFER(buffers, OMEGA_BUFFER_STORED_BASES, unsigned long long);
        unsigned long long *const end_bases = OMEGA_BUFFER(buffers, OMEGA_BUFFER_END_BASES, unsigned long long);
        PLATFORM_DEVICE_LAUNCH(omega_pool_retained_sizes, omega_pool_grid(extent.live), OMEGA_POOL_BLOCK, 0u, terms,
                               extent.live, places, token_sizes, stored_sizes, end_sizes);
        OmegaPoolExtent retained_extent = {0ULL, 0ULL, 0ULL, 0ULL};
        ok = ok && sim_status_check(results, !platform_device_waited(), "engine: retained sizes") &&
             omega_buffer_scan(results, places, place_bases, extent.live, &retained_extent.live) &&
             omega_buffer_scan(results, token_sizes, token_bases, extent.live, &retained_extent.tokens) &&
             omega_buffer_scan(results, stored_sizes, stored_bases, extent.live, &retained_extent.stored) &&
             omega_buffer_scan(results, end_sizes, end_bases, extent.live, &retained_extent.ends);
        if (ok == 0)
        {
            break;
        }
        const unsigned long long retain_blocks =
            (extent.live < OMEGA_POOL_GRID_MAX) ? extent.live : OMEGA_POOL_GRID_MAX;
        // at max OMEGA_POOL_GRID_MAX blocks, which an unsigned int stores
        PLATFORM_DEVICE_LAUNCH(omega_pool_retain, (unsigned int)retain_blocks, 128u, 0u, terms, extent.live, reducts,
                               OMEGA_BUFFER(buffers, OMEGA_BUFFER_STORED, OmegaToken),
                               OMEGA_BUFFER(buffers, OMEGA_BUFFER_ENDS, unsigned long long), place_bases, token_bases,
                               stored_bases, end_bases, OMEGA_BUFFER(buffers, OMEGA_BUFFER_RETAINED_TERMS, OmegaTerm),
                               OMEGA_BUFFER(buffers, OMEGA_BUFFER_RETAINED_TOKENS, OmegaToken),
                               OMEGA_BUFFER(buffers, OMEGA_BUFFER_RETAINED_STORED, OmegaToken),
                               OMEGA_BUFFER(buffers, OMEGA_BUFFER_RETAINED_ENDS, unsigned long long));
        ok = sim_status_check(results, !platform_device_waited(), "engine: retain") &&
             omega_live_copied_in(results, &live, buffers, &retained_extent);
        // the cells of the round go back, the last taken first, and the live terms wait in their movable cells
        tessera_job_cells_given(&attempt_cells);
        tessera_job_cells_given(&round_cells);
        extent = retained_extent;
        if (report->rounds == report_at)
        {
            // the nanoseconds since the start, as seconds in a double
            const double seconds = (double)(platform_clock_ns() - start) / 1000000000.0;
            mmgr_line_put(&results->line, "  round ");
            mmgr_line_decimal(&results->line, report->rounds, 1u);
            mmgr_line_put(&results->line, ": ");
            mmgr_line_decimal(&results->line, extent.live, 1u);
            mmgr_line_put(&results->line, " live, ");
            mmgr_line_decimal(&results->line, report->jobs_run, 1u);
            mmgr_line_put(&results->line, " of ");
            mmgr_line_decimal(&results->line, job_count, 1u);
            mmgr_line_put(&results->line, " jobs done, ");
            mmgr_line_decimal(&results->line, report->records, 1u);
            mmgr_line_put(&results->line, " records swept, the largest term ");
            mmgr_line_decimal(&results->line, report->max_tokens, 1u);
            mmgr_line_put(&results->line, " tokens, ");
            mmgr_line_decimal(&results->line, (unsigned long long)(seconds * 1000.0), 1u);
            mmgr_line_put(&results->line, " ms\n");
            sim_flush(results);
            report_at *= 2ULL;
        }
    }
    for (embed_word at = s_program_count; at > 0u; at -= 1u)
    {
        omega_program_free(&s_programs[at - 1u]);
    }
    s_program_count = 0u;
    tessera_job_cells_given(&attempt_cells);
    tessera_job_cells_given(&round_cells);
    tessera_job_cells_given(&engine_cells);
    omega_live_given(&live);
    omega_rewrite_given(&rewrite);
    omega_given(job_tokens);
    omega_given(jobs);
    return ok;
}
