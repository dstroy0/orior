// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// chaitin_omega_engine_ledger.cu: the engine's threads, ledger and buffers
#include "../../../../../../includes/file_defs/qry/writer/qry_member.h"
#include "../../../../../../includes/platform/platform.h"
#include "../../../../../../includes/platform/platform_device.h"
#include "cellularum_laboro/cellularum_laboro.h"
#include "chaitin_omega_internal.h"

// The engine's ledger: one line a finished job, "engine" first and "end" last. A line cut anywhere is not a job. The
// text is the run's or lives as long as the process (omega_text_read). The jobs go in one cell of the temporary tier
// at the count of the ledger's lines, which `jobs` names. The caller gives it back before the cells that it takes
// after it. The answer is their count [RETURNS OWNERSHIP]
embed_word omega_engine_ledger_read(const char *path, OmegaEngineJob **jobs)
{
    *jobs = EMBED_NULL;
    embed_word length = 0u;
    const char *const text = omega_text_read(path, &length);
    if (text == EMBED_NULL)
    {
        return 0u;
    }
    OmegaEngineJob *const read_jobs =
        (OmegaEngineJob *)omega_taken(omega_text_lines(text, length) + 1u, EMBED_SIZEOF(OmegaEngineJob), 1);
    embed_word count = 0u;
    char line[1024];
    embed_word line_at = 0u;
    while (omega_text_line(text, length, &line_at, line, EMBED_SIZEOF(line)) != 0)
    {
        OmegaEngineJob job;
        omega_results_open(&job.results);
        unsigned long long fate[6];
        unsigned long long contradictions = 0ULL;
        unsigned long long max[4];
        int read = 0;
        const embed_word written =
            EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = line, .cap = PLATFORM_TEXT_TO_TERMINATOR);
        if (written == 0u)
        {
            continue;
        }
        // the line's head, then its fourteen numbers, each after its white space, then white space and its tail. The
        // count of bytes read is the place past the tail, and 0 where the tail is not there
        unsigned long long field[14];
        int fields = 0;
        const char *at = line;
        if (EMBED_CALL(cellul.starts, CatenaFinitaCfg, .src = line, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                       .other = "engine", .ci = EMBED_FALSE))
        {
            at = line + 6;
            while (fields < 14)
            {
                const char *end = at;
                const embed_word value =
                    EMBED_CALL(cellul.to_ulong_in, TransfiguroCfg, .src = at, .end = &end, .base = 10u);
                if (end == at)
                {
                    break;
                }
                field[fields] = value;
                at = end;
                fields += 1;
            }
        }
        if (fields == 14)
        {
            at += EMBED_CALL(cellul.span, CatenaFinitaCfg, .src = at, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                             .other = " \t\n\v\f\r");
            // Explicit cast narrows the bytes read of a line of at max 1024 bytes to the int that counts them
            read = EMBED_CALL(cellul.starts, CatenaFinitaCfg, .src = at, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                              .other = "end", .ci = EMBED_FALSE)
                       ? (int)((at + 3) - line)
                       : 0;
            // Explicit cast narrows the job's length, which the ledger writes as an unsigned int, to that width
            job.length = (unsigned int)field[0];
            job.from = field[1];
            job.count = field[2];
            for (unsigned int one = 0u; one < 6u; one += 1u)
            {
                fate[one] = field[3u + one];
            }
            contradictions = field[9];
            for (unsigned int one = 0u; one < 4u; one += 1u)
            {
                max[one] = field[10u + one];
            }
        }
        if ((fields != 14) || ((embed_word)read != (written - 1u)) || (job.length > OMEGA_LENGTH_MAX) ||
            ((fate[0] + fate[1] + fate[2] + fate[3] + fate[4] + fate[5]) != job.count))
        {
            continue;
        }
        for (unsigned int one = 0u; one < 6u; one += 1u)
        {
            job.results.fate[one][job.length] = fate[one];
        }
        job.results.contradictions = contradictions;
        job.results.max_steps[job.length] = max[0];
        job.results.steps_champion[job.length] = max[1];
        job.results.max_bits[job.length] = max[2];
        job.results.bits_champion[job.length] = max[3];
        job.settled = job.count;
        read_jobs[count] = job;
        count += 1u;
    }
    *jobs = read_jobs;
    return count;
}

int omega_engine_ledger_write(const char *path, const OmegaEngineJob *job)
{
    // the job's line in an array at a fixed bound, then added to the ledger as one record. The ledger's read ends a
    // line that a stop cut short (omega_text_read), thus this line starts a line of its own
    char text[OMEGA_LEDGER_LINE_BYTES];
    VerbaLinea ledger_line = mmgr_line_over(text, EMBED_SIZEOF(text));
    const unsigned int length = job->length;
    const OmegaResults *const results = &job->results;
    {
        mmgr_line_put(&ledger_line, "engine ");
        mmgr_line_decimal(&ledger_line, length, 1u);
        mmgr_line_put(&ledger_line, " ");
        mmgr_line_decimal(&ledger_line, job->from, 1u);
        mmgr_line_put(&ledger_line, " ");
        mmgr_line_decimal(&ledger_line, job->count, 1u);
        mmgr_line_put(&ledger_line, " ");
        mmgr_line_decimal(&ledger_line, results->fate[0][length], 1u);
        mmgr_line_put(&ledger_line, " ");
        mmgr_line_decimal(&ledger_line, results->fate[1][length], 1u);
        mmgr_line_put(&ledger_line, " ");
        mmgr_line_decimal(&ledger_line, results->fate[2][length], 1u);
        mmgr_line_put(&ledger_line, " ");
        mmgr_line_decimal(&ledger_line, results->fate[3][length], 1u);
        mmgr_line_put(&ledger_line, " ");
        mmgr_line_decimal(&ledger_line, results->fate[4][length], 1u);
        mmgr_line_put(&ledger_line, " ");
        mmgr_line_decimal(&ledger_line, results->fate[5][length], 1u);
        mmgr_line_put(&ledger_line, " ");
        mmgr_line_decimal(&ledger_line, results->contradictions, 1u);
        mmgr_line_put(&ledger_line, " ");
        mmgr_line_decimal(&ledger_line, results->max_steps[length], 1u);
        mmgr_line_put(&ledger_line, " ");
        mmgr_line_decimal(&ledger_line, results->steps_champion[length], 1u);
        mmgr_line_put(&ledger_line, " ");
        mmgr_line_decimal(&ledger_line, results->max_bits[length], 1u);
        mmgr_line_put(&ledger_line, " ");
        mmgr_line_decimal(&ledger_line, results->bits_champion[length], 1u);
        mmgr_line_put(&ledger_line, " end\n");
    }
    return (mmgr_line_ok(&ledger_line) != 0) && (qry_member_added(path, text, ledger_line.at, QRY_ORDINARY) != 0ULL);
}

void omega_engine_settle(const OmegaCounts *counts, OmegaEngineJob *job, const OmegaSettled *settled,
                         OmegaRewrite *rewrite, OmegaCrossed *crossed)
{
    OmegaResults *const results = &job->results;
    if (settled->fate == OMEGA_HALTS)
    {
        results->fate[OMEGA_HALTS][settled->length] += 1ULL;
        omega_champion(&results->max_steps[settled->length], &results->steps_champion[settled->length], settled->steps,
                       settled->index);
        omega_champion(&results->max_bits[settled->length], &results->bits_champion[settled->length], settled->bits,
                       settled->index);
    }
    else
    {
        // the type certificate and the contradiction check, read off the program
        omega_settle(counts, settled->length, settled->index, (OmegaFate)settled->fate, 0u, rewrite, results);
    }
    job->settled += 1ULL;
    if (settled->length <= OMEGA_ENGINE_CROSS_MAX)
    {
        if (crossed->count == crossed->room)
        {
            omega_refused("the terms settled for the check pass their table");
        }
        crossed->settled[crossed->count] = *settled;
        crossed->count += 1u;
    }
}

// A cell of `bytes` on the temporary tier of the device for the buffer `name`, kept in the list `cells`, which gives
// it back. 1, or 0 where the list is full or the pool cannot meet the cell. The call then clears the error of the
// failed take
int omega_buffer_room(OmegaBuffer *buffers, TesseraJobCells *cells, OmegaBufferName name, embed_word bytes)
{
    buffers[name].data = EMBED_NULL;
    buffers[name].bytes = 0u;
    if (!tessera_job_cells_room(cells, bytes, &buffers[name].data))
    {
        (void)platform_device_waited();
        return 0;
    }
    buffers[name].bytes = bytes;
    return 1;
}

// the buffers of the four parts of the live terms in a round, and of the retained terms that the round makes
static const OmegaBufferName s_live_buffers[OMEGA_LIVE_PARTS] = {OMEGA_BUFFER_TERMS, OMEGA_BUFFER_TOKENS,
                                                                 OMEGA_BUFFER_STORED, OMEGA_BUFFER_ENDS};
static const OmegaBufferName s_retained_buffers[OMEGA_LIVE_PARTS] = {
    OMEGA_BUFFER_RETAINED_TERMS, OMEGA_BUFFER_RETAINED_TOKENS, OMEGA_BUFFER_RETAINED_STORED,
    OMEGA_BUFFER_RETAINED_ENDS};

// the bytes of each of the four parts of the live terms at `extent`
void omega_extent_bytes(const OmegaPoolExtent *extent, embed_word bytes[OMEGA_LIVE_PARTS])
{
    bytes[0] = (embed_word)extent->live * EMBED_SIZEOF(OmegaTerm);
    bytes[1] = (embed_word)extent->tokens * EMBED_SIZEOF(OmegaToken);
    bytes[2] = (embed_word)extent->stored * EMBED_SIZEOF(OmegaToken);
    bytes[3] = (embed_word)extent->ends * EMBED_SIZEOF(unsigned long long);
}

// Each movable cell of the live terms grown to hold `bytes` of its part. A round calls it after it copied the cells
// out, and so the bytes of a cell that grows are not kept. The old cell goes back first. 1, or 0 where the pool
// cannot meet a cell. That cell then holds no bytes, and a later call takes it again
int omega_live_room(OmegaLive *live, const embed_word bytes[OMEGA_LIVE_PARTS])
{
    for (unsigned int part = 0u; part < OMEGA_LIVE_PARTS; part += 1u)
    {
        if ((unsigned long long)bytes[part] <= live->capacity[part])
        {
            continue;
        }
        platform_device_movable_given(live->cell[part], platform_place_g_program_owner);
        live->cell[part] = EMBED_NULL;
        live->capacity[part] = 0ULL;
        const void *cell = EMBED_NULL;
        if (!platform_device_movable_room_taken(bytes[part], platform_place_g_program_owner, &cell))
        {
            platform_device_movable_given(cell, platform_place_g_program_owner);
            (void)platform_device_waited();
            return 0;
        }
        live->cell[part] = cell;
        live->capacity[part] = bytes[part];
    }
    return 1;
}

// the live terms at `extent` copied on the device out of their movable cells into the cells of the round
int omega_live_copied_out(SimResults *results, const OmegaLive *live, OmegaBuffer *buffers,
                          const OmegaPoolExtent *extent)
{
    embed_word bytes[OMEGA_LIVE_PARTS];
    omega_extent_bytes(extent, bytes);
    int ok = 1;
    for (unsigned int part = 0u; (ok != 0) && (part < OMEGA_LIVE_PARTS); part += 1u)
    {
        ok = (bytes[part] == 0u) ||
             sim_status_check(results,
                              !platform_device_movable_copied_out(buffers[s_live_buffers[part]].data, live->cell[part],
                                                                  0ULL, bytes[part]),
                              "engine: the live terms copy out of their movable cells");
    }
    return ok;
}

// the retained terms at `retained` copied on the device out of the cells of the round into the movable cells
int omega_live_copied_in(SimResults *results, const OmegaLive *live, OmegaBuffer *buffers,
                         const OmegaPoolExtent *retained)
{
    embed_word bytes[OMEGA_LIVE_PARTS];
    omega_extent_bytes(retained, bytes);
    int ok = 1;
    for (unsigned int part = 0u; (ok != 0) && (part < OMEGA_LIVE_PARTS); part += 1u)
    {
        ok = (bytes[part] == 0u) ||
             sim_status_check(results,
                              !platform_device_movable_copied_in(live->cell[part], 0ULL,
                                                                 buffers[s_retained_buffers[part]].data, bytes[part]),
                              "engine: the retained terms copy into the movable cells");
    }
    return ok;
}

// the movable cells of the live terms given back
void omega_live_given(OmegaLive *live)
{
    for (unsigned int part = OMEGA_LIVE_PARTS; part > 0u; part -= 1u)
    {
        platform_device_movable_given(live->cell[part - 1u], platform_place_g_program_owner);
        live->cell[part - 1u] = EMBED_NULL;
        live->capacity[part - 1u] = 0ULL;
    }
}

// the exclusive prefix sum of `count` values, and their total; 0 where the device errored
int omega_buffer_scan(SimResults *results, const unsigned long long *values, unsigned long long *sums,
                      unsigned long long count, unsigned long long *total)
{
    int ok = sim_status_check(results, !platform_device_scanned(values, sums, count, 0), "engine: scan");
    unsigned long long last[2] = {0ULL, 0ULL};
    ok = ok &&
         sim_status_check(results, !platform_device_crossed_out(&last[0], &sums[count - 1ULL], EMBED_SIZEOF(last[0])),
                          "engine: scan read") &&
         sim_status_check(results, !platform_device_crossed_out(&last[1], &values[count - 1ULL], EMBED_SIZEOF(last[1])),
                          "engine: scan read");
    *total = last[0] + last[1];
    return ok;
}

// a grid for a launch over `count` items, where each thread takes every stride-th
unsigned int omega_pool_grid(unsigned long long count)
{
    const unsigned long long blocks = (count + OMEGA_POOL_BLOCK - 1ULL) / OMEGA_POOL_BLOCK;
    const unsigned long long grid = (blocks == 0ULL) ? 1ULL : blocks;
    // at max OMEGA_POOL_GRID_MAX, which an unsigned int stores
    return (unsigned int)((grid < OMEGA_POOL_GRID_MAX) ? grid : OMEGA_POOL_GRID_MAX);
}

// The sizes of a job's terms unranked on the device, and their prefix sums, in two cells of the list `cells`, which
// the caller gives back. 1 with the tokens of the job in `total`, 2 where the pool cannot meet the cells, and 0 where
// the device errored
static int omega_pool_job_sized(SimResults *results, OmegaBuffer *buffers, TesseraJobCells *cells,
                                const OmegaEngineJob *job, unsigned long long *total)
{
    const unsigned long long count = job->count;
    const embed_word word = EMBED_SIZEOF(unsigned long long);
    *total = 0ULL;
    if (!omega_buffer_room(buffers, cells, OMEGA_BUFFER_OUT_SIZES, (embed_word)count * word) ||
        !omega_buffer_room(buffers, cells, OMEGA_BUFFER_OUT_BASES, (embed_word)count * word))
    {
        return 2;
    }
    unsigned long long *const sizes = OMEGA_BUFFER(buffers, OMEGA_BUFFER_OUT_SIZES, unsigned long long);
    unsigned long long *const bases = OMEGA_BUFFER(buffers, OMEGA_BUFFER_OUT_BASES, unsigned long long);
    PLATFORM_DEVICE_LAUNCH(omega_pool_insert_sizes, omega_pool_grid(count), OMEGA_POOL_BLOCK, 0u,
                           OMEGA_BUFFER(buffers, OMEGA_BUFFER_COUNTS, unsigned long long), job->length, job->from,
                           count, sizes);
    return (sim_status_check(results, !platform_device_waited(), "engine: admission sizes") != 0) &&
           (omega_buffer_scan(results, sizes, bases, count, total) != 0);
}

// The tokens of a job's terms, which a round counts before it takes the cells that its admitted jobs fill. 1, 2
// where the pool cannot meet the cells of the count, and 0 where the device errored
int omega_pool_job_tokens(SimResults *results, OmegaBuffer *buffers, const OmegaEngineJob *job,
                          unsigned long long *total)
{
    TesseraJobCells cells;
    tessera_job_cells_begun(&cells, (unsigned int)platform_place_g_program_owner);
    const int sized = omega_pool_job_sized(results, buffers, &cells, job, total);
    tessera_job_cells_given(&cells);
    return sized;
}

// A job's terms unranked on the device after the pool's live terms. They go into the cells of the round, which the
// round took at the extent with the job. 1 where admitted, 2 where the pool cannot meet the cells of the sizes, and 0
// where the device errored
int omega_pool_insert_job(SimResults *results, OmegaBuffer *buffers, const OmegaEngineJob *job, unsigned int job_at,
                          OmegaPoolExtent *extent)
{
    TesseraJobCells cells;
    tessera_job_cells_begun(&cells, (unsigned int)platform_place_g_program_owner);
    const unsigned long long count = job->count;
    unsigned long long total = 0ULL;
    int admitted = omega_pool_job_sized(results, buffers, &cells, job, &total);
    if (admitted == 1)
    {
        PLATFORM_DEVICE_LAUNCH(omega_pool_insert, omega_pool_grid(count), OMEGA_POOL_BLOCK, 0u,
                               OMEGA_BUFFER(buffers, OMEGA_BUFFER_COUNTS, unsigned long long), job->length, job_at,
                               job->from, count, OMEGA_BUFFER(buffers, OMEGA_BUFFER_OUT_BASES, unsigned long long),
                               extent->live, extent->tokens, extent->stored, extent->ends,
                               OMEGA_BUFFER(buffers, OMEGA_BUFFER_TERMS, OmegaTerm),
                               OMEGA_BUFFER(buffers, OMEGA_BUFFER_TOKENS, OmegaToken),
                               OMEGA_BUFFER(buffers, OMEGA_BUFFER_STORED, OmegaToken),
                               OMEGA_BUFFER(buffers, OMEGA_BUFFER_ENDS, unsigned long long));
        admitted = sim_status_check(results, !platform_device_waited(), "engine: admission");
    }
    tessera_job_cells_given(&cells);
    if (admitted == 1)
    {
        extent->live += count;
        extent->tokens += total;
        extent->stored += total;
        extent->ends += total + count;
    }
    return admitted;
}

// A term's bytes across a round's buffers: itself three times, in its movable cell, in the copy of the round and as
// retained. Also its settled record and its twelve sizes and bases
#define OMEGA_ENGINE_TERM_BYTES                                                                                        \
    ((3u * EMBED_SIZEOF(OmegaTerm)) + EMBED_SIZEOF(OmegaSettled) + (12u * EMBED_SIZEOF(unsigned long long)))

// A token's bytes across a round's buffers. Its token, its watcher's copy and a spine end take 24 each. They are in
// their movable cells, in the copy of the round and as retained. Also its two frames (2), its record and its plan (8
// each at max), and its index pair (8). Also its reduct and the reduct's spine end (8 each): 114, rounded up to 128
#define OMEGA_ENGINE_TOKEN_BYTES 128ULL

// The cells that the engine holds at once at max. They are each buffer on the temporary tier, the four movable cells of
// the live terms, and the cell of a scan
#define OMEGA_ENGINE_CELLS ((unsigned long long)OMEGA_BUFFERS + OMEGA_LIVE_PARTS + 1ULL)

// The bytes a run on the engine declares to tessera. They are its first round's admitted terms, each at the max tokens
// that its length allows. A token takes 2 bits at least. Also the counts it copies to the device.
unsigned long long omega_engine_declared(const OmegaCounts *counts)
{
    unsigned long long terms = 0ULL;
    unsigned long long tokens = 0ULL;
    for (unsigned int length = 2u; (length <= counts->length) && (terms < OMEGA_ENGINE_REFILL); length += 1u)
    {
        const unsigned long long total = omega_count(counts, length, 0u);
        for (unsigned long long from = 0ULL; (from < total) && (terms < OMEGA_ENGINE_REFILL); from += OMEGA_ENGINE_JOB)
        {
            const unsigned long long count = ((total - from) < OMEGA_ENGINE_JOB) ? (total - from) : OMEGA_ENGINE_JOB;
            terms += count;
            tokens += count * (length / 2u);
        }
    }
    // each cell adds its header and owner word, and its rounding to the grain of a cell at max
    return (terms * OMEGA_ENGINE_TERM_BYTES) + (tokens * OMEGA_ENGINE_TOKEN_BYTES) + EMBED_SIZEOF(counts->count) +
           EMBED_SIZEOF(OmegaRoundTotals) + (OMEGA_ENGINE_CELLS * platform_cell_bytes(0ULL));
}
