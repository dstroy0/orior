// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// pool.c: the CLI's memory on the one pool of the platform (platform_pool.c). That is the pool opened and emptied for a
// program's request while no cell is out. Also the lines that grow on the temporary tier, and the reports. The reports
// read the cellblock's peaks and the owner table off their atomic words. The call writes them at a command's end
#include "../../../../includes/pool/pool.h"
#include "../../../../includes/job_ring/job_ring.h"
#include "../../../../includes/command_line/rings.h"

#include "../../../../includes/command_line/cli_internal.h"
#include "../../../../includes/text/text.h"

// One owner as the table holds it. The call reads its counts off their atomic words and writes them after. A line that
// it writes to can take a cell of the same cellblock
typedef struct
{
    const char *name;
    unsigned long long in_use;
    unsigned long long high_water;
} PoolOwnerRead;

typedef struct
{
    const char *type;
    const VerbaLinea *line;
    PoolOwnerRead *owners;
    VerbaLinea *out;
    unsigned long long persistent;
    unsigned long long temporary;
} PoolCtx;

// A line of the pool's log. The call writes it to the run that this process is a member of, as the record
// `cells/<type>`. It also writes it to the process's error stream, where the harness saves the window's
EMBED_INLINE void pool_log(const PoolCtx *args)
{
    cli_pool_reported(args->type, args->line);
    if (mmgr_line_ok(args->line))
    {
        char text[CLI_ERR_MSG_MAX_LEN];
        VerbaLinea line = {text, sizeof(text), 0ULL};
        mmgr_line_put(&line, "cells ");
        mmgr_line_put(&line, args->type);
        mmgr_line_ch(&line, ' ');
        mmgr_line_put_n(&line, args->line->out, args->line->at);
        mmgr_line_ch(&line, '\n');
        EMBED_CALL(query_errors_internal.terminal_write, QueryErrorsCtx, .errors = 1, .text = text,
                   .length = mmgr_line_finish(&line));
    }
}

// the turnstiles' rows of touches that the pool's movable option saves (platform_pool.c)
#define POOL_TOUCH_ROWS 64u

// the pool's bytes
static unsigned long long pool_bytes(void)
{
    return (unsigned long long)platform_pool_series()->size;
}

// the owners of the table copied into `owners`, sized for MMGR_CARCER_OWNERS: their count
EMBED_INLINE unsigned int pool_owners_read(const PoolCtx *args)
{
    unsigned int count = 0u;
    for (embed_word at = 0u; at < mmgr_owner_table_count; at += 1u)
    {
        const CellOwner *const owner = &mmgr_owner_table[at];
        args->owners[count] = (PoolOwnerRead){owner->name, (unsigned long long)mmgr_owner_in_use(owner),
                                              (unsigned long long)mmgr_owner_high_water(owner)};
        count += 1u;
    }
    return count;
}

// a report, `<pool's bytes> <persistent> <temporary>`, written into `out`
EMBED_INLINE void pool_write(const PoolCtx *args)
{
    mmgr_line_decimal(args->out, pool_bytes(), 1u);
    mmgr_line_ch(args->out, ' ');
    mmgr_line_decimal(args->out, args->persistent, 1u);
    mmgr_line_ch(args->out, ' ');
    mmgr_line_decimal(args->out, args->temporary, 1u);
}

void cli_pool_reported(const char *name, const VerbaLinea *report)
{
    if ((qry_member_run() == NULL) || !mmgr_line_ok(report))
    {
        return;
    }
    char named[QRY_NAME_MAX_LEN + 1u];
    VerbaLinea name_line = {named, sizeof(named), 0u, NULL, NULL, 0u};
    mmgr_line_put(&name_line, "cells/");
    mmgr_line_put(&name_line, name);
    if (mmgr_line_finish(&name_line) != 0u)
    {
        (void)qry_member_append(named, report->out, report->at, QRY_ORDINARY);
    }
}

// The pool that the entry of the platform places before program_main: CLI_POOL_BYTES whole, the regions of the
// temporary tier among them. The open of cli_pool_made then finds it placed
const unsigned long long g_program_pool_bytes = CLI_POOL_BYTES - (unsigned long long)MMGR_CARCER_REGION_AREA;

// the max bytes of orior's settings that the budget's read takes
#define CLI_POOL_BUDGET_SETTINGS (1u << 20u)

unsigned long long cli_pool_budget_bytes(void)
{
    // The settings go into a static buffer at its bound, with a terminator past them. The buffer is for the one read
    // before the pool is there
    static char s_settings[CLI_POOL_BUDGET_SETTINGS + 1u];
    char folder[CLI_PATH_MAX_LEN];
    char path[CLI_PATH_MAX_LEN];
    VerbaLinea named = {path, sizeof(path), 0ULL};
    unsigned long long size = 0ULL;
    if (!EMBED_CALL(cli_folder_internal.home_folder, CliFolderCtx, .folder_out = folder))
    {
        return g_program_pool_bytes;
    }
    mmgr_line_put(&named, folder);
    mmgr_line_put(&named, "/settings.json");
    if ((mmgr_line_finish(&named) == 0ULL) || !platform_file_read(path, s_settings, CLI_POOL_BUDGET_SETTINGS, &size))
    {
        return g_program_pool_bytes;
    }
    s_settings[size] = '\0';
    static const char s_key[] = "\"" CLI_POOL_BUDGET_KEY "\"";
    const char *const key =
        cellul.find(&(CatenaFinitaCfg){.src = s_settings, .cap = size, .other = s_key, .other_cap = sizeof(s_key)});
    if (key == NULL)
    {
        return g_program_pool_bytes;
    }
    // The key is inside the settings, and its place is not negative. Its value is the digits past the colon and quote
    const unsigned long long after = (unsigned long long)(key - s_settings) + (sizeof(s_key) - 1u);
    const unsigned long long at =
        after + cellul.span(&(CatenaFinitaCfg){.src = s_settings + after, .cap = size - after, .other = " \t\r\n:\""});
    unsigned long long end = at;
    const unsigned long long mib =
        cli_text_number(&(CliTextAtSizeCfg){.text = s_settings, .at = at, .size = size, .end = &end});
    if ((end == at) || (mib < CLI_POOL_BUDGET_LEAST_MIB) || (mib > CLI_POOL_BUDGET_MOST_MIB))
    {
        return g_program_pool_bytes;
    }
    const unsigned long long rounded = ((mib + 31ULL) / 32ULL) * 32ULL;
    return (rounded << 20u) - (unsigned long long)MMGR_CARCER_REGION_AREA;
}

int cli_pool_made(unsigned long long bytes)
{
    // The platform opens the pool at the first request and empties it for each request while no cell is out. The pool
    // is CLI_POOL_BYTES whole, the regions of the temporary tier among them. The platform places the regions past the
    // bytes that the request asks for. A request past the declared pool is a refusal.
    //
    // The rings' records take their places over their parts of the rings block before any thread takes a ticket. That
    // is with each emptied pool, and at the first request whether the pool empties. The block is no part of the
    // pool. The entry of the platform can leave a cell out before program_main, and the first request then empties
    // nothing. The mark of the first places goes to 1, and the old mark comes back, in one exchange
    static embed_atomic_u32 s_rings_placed;
    const int emptied = (bytes <= CLI_POOL_BYTES) &&
                        platform_open(CLI_POOL_BYTES - (unsigned long long)MMGR_CARCER_REGION_AREA) &&
                        platform_pool_emptied(bytes);
    const unsigned int placed =
        EMBED_CALL(embed_atomic_u32_table.exchange, EmbedAtomicU32ExchangeCfg, .word = &s_rings_placed, .value = 1u);
    if (emptied || (placed == 0u))
    {
        cli_rings.positioned();
    }
    return emptied;
}

void cli_pool_idle_released(void)
{
    platform_pool_idle_released();
}

void cli_pool_report(unsigned long long *pool, unsigned long long *persistent, unsigned long long *temporary)
{
    const SeriesCellularum *const record = platform_pool_series();
    *pool = pool_bytes();
    *persistent = (unsigned long long)mmgr_series_cellularum_persistent_high_water(record);
    *temporary = (unsigned long long)mmgr_series_cellularum_temporary_high_water(record);
}

void cli_pool_usage_write(VerbaLinea *out)
{
    unsigned long long pool = 0ULL;
    unsigned long long persistent = 0ULL;
    unsigned long long temporary = 0ULL;
    cli_pool_report(&pool, &persistent, &temporary);
    EMBED_CALL(pool_write, PoolCtx, .out = out, .persistent = persistent, .temporary = temporary);
}

void cli_pool_owner_usage_write(const CellOwner *owner, VerbaLinea *out)
{
    EMBED_CALL(pool_write, PoolCtx, .out = out, .persistent = (unsigned long long)mmgr_owner_high_water(owner),
               .temporary = 0ULL);
}

void cli_pool_owners_write(VerbaLinea *out)
{
    PoolOwnerRead owners[MMGR_CARCER_OWNERS];
    const unsigned int count = EMBED_CALL(pool_owners_read, PoolCtx, .owners = owners);
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        mmgr_line_put(out, owners[at].name);
        mmgr_line_ch(out, '\t');
        mmgr_line_decimal(out, owners[at].in_use, 1u);
        mmgr_line_ch(out, '\t');
        mmgr_line_decimal(out, owners[at].high_water, 1u);
        mmgr_line_ch(out, '\n');
    }
}

// the in-use count of each owner at the last telemetry line
static unsigned long long s_pool_telemetry_in_use[MMGR_CARCER_OWNERS];

// The jobs of the telemetry lines, on a claim and job ring of their own. Only a job reads and writes them
static CliJobRing s_pool_telemetry_jobs = CLI_JOB_RING_INIT(s_pool_telemetry_jobs);

static void cli_pool_telemetry_log_run(void)
{
    // The reads come first and the writes after them, because a line can take a cell of the same cellblock
    PoolOwnerRead owners[MMGR_CARCER_OWNERS];
    const unsigned int count = EMBED_CALL(pool_owners_read, PoolCtx, .owners = owners);
    unsigned long long pool = 0ULL;
    unsigned long long persistent = 0ULL;
    unsigned long long temporary = 0ULL;
    cli_pool_report(&pool, &persistent, &temporary);
    unsigned long long in_use = 0ULL;
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        in_use += owners[at].in_use;
    }
    const SeriesCellularum *const record = platform_pool_series();
    unsigned long long touches = 0ULL;
    for (embed_word row = 0u; row <= POOL_TOUCH_ROWS; row += 1u)
    {
        size_t id = 0u;
        size_t passes = 0u;
        if (mmgr_movable_touches(record, row, &id, &passes))
        {
            touches += (unsigned long long)passes;
        }
    }
    char text[200];
    VerbaLinea line = {text, sizeof(text), 0u, NULL, NULL, 0u};
    mmgr_line_decimal(&line, pool, 1u);
    mmgr_line_ch(&line, ' ');
    mmgr_line_decimal(&line, in_use, 1u);
    mmgr_line_ch(&line, ' ');
    mmgr_line_decimal(&line, persistent, 1u);
    mmgr_line_ch(&line, ' ');
    mmgr_line_decimal(&line, temporary, 1u);
    mmgr_line_ch(&line, ' ');
    mmgr_line_decimal(&line, (unsigned long long)mmgr_movable_queue_depth(record), 1u);
    mmgr_line_ch(&line, ' ');
    mmgr_line_decimal(&line, touches, 1u);
    if (mmgr_line_ok(&line))
    {
        EMBED_CALL(pool_log, PoolCtx, .type = "telemetry", .line = &line);
    }
    // the sorts that the mover ran, with the persistent end and the fragmentation as they are
    line.at = 0ULL;
    mmgr_line_decimal(&line, platform_pool_sorts(), 1u);
    mmgr_line_put(&line, " end ");
    mmgr_line_decimal(&line, (unsigned long long)mmgr_series_cellularum_persistent_end(record), 1u);
    mmgr_line_put(&line, " fragmentation ");
    mmgr_line_decimal(&line, (unsigned long long)mmgr_series_cellularum_fragmentation(record), 1u);
    EMBED_CALL(pool_log, PoolCtx, .type = "sorts", .line = &line);
    // an owner gets a line only where its in-use count moved since the last telemetry line
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        if (owners[at].in_use != s_pool_telemetry_in_use[at])
        {
            s_pool_telemetry_in_use[at] = owners[at].in_use;
            line.at = 0ULL;
            mmgr_line_put(&line, owners[at].name);
            mmgr_line_ch(&line, ' ');
            mmgr_line_decimal(&line, owners[at].in_use, 1u);
            mmgr_line_ch(&line, ' ');
            mmgr_line_decimal(&line, owners[at].high_water, 1u);
            EMBED_CALL(pool_log, PoolCtx, .type = "owner", .line = &line);
        }
    }
    // A lane's passes are an owner's takes and releases, its id the owner's place from 1. A row gets a line only where
    // its passes moved since the last telemetry line; the last row counts every lane past the rest
    static unsigned long long s_pool_telemetry_passes[POOL_TOUCH_ROWS + 1u];
    for (embed_word row = 0u; row <= POOL_TOUCH_ROWS; row += 1u)
    {
        size_t id = 0u;
        size_t passes = 0u;
        if (mmgr_movable_touches(record, row, &id, &passes) &&
            ((unsigned long long)passes != s_pool_telemetry_passes[row]))
        {
            s_pool_telemetry_passes[row] = (unsigned long long)passes;
            const int named = (id >= 1u) && (id <= (size_t)count);
            line.at = 0ULL;
            mmgr_line_put(&line, named ? owners[id - 1u].name : "other");
            mmgr_line_ch(&line, ' ');
            mmgr_line_decimal(&line, (unsigned long long)passes, 1u);
            EMBED_CALL(pool_log, PoolCtx, .type = "touches", .line = &line);
        }
    }
}

// cli_pool_telemetry_log as a job, with no context
static void cli_pool_telemetry_log_job(void *context)
{
    (void)context;
    cli_pool_telemetry_log_run();
}

void cli_pool_telemetry_log(void)
{
    cli_job_ring_run(&s_pool_telemetry_jobs, cli_pool_telemetry_log_job, NULL);
}

void cli_pool_peaks_report(void)
{
    if (qry_member_run() == NULL)
    {
        return;
    }
    char report[96];
    VerbaLinea line = {report, sizeof(report), 0u, NULL, NULL, 0u};
    cli_pool_usage_write(&line);
    cli_pool_reported("cli_cells", &line);
    PoolOwnerRead owners[MMGR_CARCER_OWNERS];
    const unsigned int count = EMBED_CALL(pool_owners_read, PoolCtx, .owners = owners);
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        line.at = 0u;
        EMBED_CALL(pool_write, PoolCtx, .out = &line, .persistent = owners[at].high_water, .temporary = 0ULL);
        cli_pool_reported(owners[at].name, &line);
    }
}
