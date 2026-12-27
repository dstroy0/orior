// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// overseer.c: the overseer's records in one movable cell, and the states that the events give. Also the tick that reads
// each process and holds each record to its limits (overseer.h)
#include "overseer.h"
#include "../../../../includes/base/job_ring/job_ring.h"
#include "../../../../includes/program/command_line/command_line.h"
#include "../../../../includes/program/command_line/command_line_base_calls.h"
#include "../../../../includes/text/json_tree/json_tree.h"
#include "../../../../includes/text/messages/messages.h"

// the records that the cell grows by at once
#define OVERSEER_GROWTH 8u

// One record: its name, its `role` and its state, and the process that it watches, 0 for none. Its limits follow, with
// the call that ends its process. Then the start of the ask under way, 0 for none. Then the reading of the last tick:
// the processor time and its time, and the working set. Last, the share of a processor and the ticks past its limit
typedef struct
{
    char name[NAME_MAX_LEN];
    unsigned int role;
    unsigned int state;
    unsigned long long pid;
    unsigned long long memory_bytes;
    unsigned int cpu_percent;
    unsigned long long ask_ms;
    void (*end)(void *context);
    void *context;
    unsigned long long asked_ms;
    unsigned long long processor_us;
    unsigned long long read_ms;
    unsigned long long working;
    unsigned int cpu_now;
    unsigned int cpu_over;
} OverseerRecord;

typedef struct
{
    const char *name;
    unsigned int at;
    OverseerRecord *record;
    unsigned long long now_ms;
    VerbaLinea *line;
} OverseerCtx;

// The token of the records' cell, a movable cell of their count and then the records, and 0 where there is none. The
// atomic word holds the integer of the token's address. A reader reads the cell inside a pass of these turnstiles, and
// no call writes a cell after its swap. Then whether a state changed since the last tick. The time of the next tick is
// the main thread's own
static embed_atomic_word s_records;
static EmbedTurnstiles s_records_turnstiles;
static embed_atomic_u32 s_changed;
static unsigned long long s_next_tick_ms;

// the records' cell as the word holds it now, EMBED_NULL where there is none. The caller is in a pass
static const CarcerMovableEntry *overseer_cell(void)
{
    // the atomic word holds the integer of the token's address
    return (const CarcerMovableEntry *)(embed_word)EMBED_CALL(embed_atomic_word_table.load, EmbedAtomicWordLoadCfg,
                                                              .word = &s_records);
}

// the bytes of the count at the head of the records' cell, before the records
#define OVERSEER_HEAD EMBED_SIZEOF(unsigned long long)

// the count of the records of the cell `cell`, read off its head, 0 for none
static unsigned int overseer_count(const CarcerMovableEntry *cell)
{
    unsigned long long count = 0ULL;
    if (cell != EMBED_NULL)
    {
        (void)g_platform_guard->movable_buf_read(
            &(CarcerMovableCfg){.cell = cell, .offset = 0ULL, .dst = &count, .bytes = EMBED_SIZEOF(count)});
    }
    // the count is far below what an unsigned int counts, as each record is a process that runs
    return (unsigned int)count;
}

// The records copied out of the cell inside a pass, into a temporary cell of their count and `room` more, with their
// count into `count_out`. The cell, or EMBED_NULL where it holds no record and `room` is 0, or where the cells cannot
// meet it. The caller gives the copy back
static OverseerRecord *overseer_copied(const CarcerMovableEntry *cell, unsigned int room, unsigned int *count_out)
{
    const unsigned int count = overseer_count(cell);
    *count_out = 0u;
    if ((count + room) == 0u)
    {
        return EMBED_NULL;
    }
    // Explicit cast reads the temporary cell as the records that the copy holds
    OverseerRecord *const records = (OverseerRecord *)g_platform_guard->temporary_buf_alloc(
        (unsigned long long)(count + room) * EMBED_SIZEOF(OverseerRecord), g_overseer_owner);
    if ((records != EMBED_NULL) && (count != 0u))
    {
        (void)g_platform_guard->movable_buf_read(
            &(CarcerMovableCfg){.cell = cell,
                                .offset = OVERSEER_HEAD,
                                .dst = records,
                                .bytes = (unsigned long long)count * EMBED_SIZEOF(OverseerRecord)});
    }
    *count_out = (records != EMBED_NULL) ? count : 0u;
    return records;
}

// the place of the record `name` among `count` records, or `count` where no record has that name
static unsigned int overseer_find(const OverseerRecord *records, unsigned int count, const char *name)
{
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        if (cellul.eq(&(CatenaFinitaCfg){.src = records[at].name, .other = name, .cap = NAME_MAX_LEN}))
        {
            return at;
        }
    }
    return count;
}

// One change of the records: the call that makes it on a copy of `count` records with room for one more, and what it
// reads. The call answers 1 where the records changed, and sets `state_changed` where a state moved
typedef struct OverseerChange OverseerChange;
struct OverseerChange
{
    int (*change)(OverseerChange *change, OverseerRecord *records, unsigned int *count);
    const CliOverseerCfg *args;
    const OverseerRecord *record;
    int state_changed;
};

// The change made and put in place of the records. One pass holds the read of the cell, the copy and the
// compare-and-swap of the word. Thus no write's drain gives the cell back while the swap compares against it. A swap
// that lands drains the passes before it, then gives back the old cell. A swap that fails reads the new cell again. A
// change that the cells cannot meet changes nothing
static void overseer_changed(OverseerChange *change)
{
    for (;;)
    {
        // Explicit cast carries the address of a local of this thread as the place that the pass enters at
        const unsigned int place = EMBED_CALL(embed_turnstile_enter, EmbedTurnstileEnterCfg, &s_records_turnstiles,
                                              (embed_atomic_uptr_value)(embed_word)&change);
        const CarcerMovableEntry *const old = overseer_cell();
        unsigned int count = 0u;
        OverseerRecord *const records = overseer_copied(old, 1u, &count);
        change->state_changed = 0;
        const int changed = (records != EMBED_NULL) && change->change(change, records, &count);
        const unsigned long long counted = count;
        const CarcerMovableEntry *const cell =
            (changed && (count != 0u)) ? g_platform_guard->movable_buf_alloc(
                                             OVERSEER_HEAD + (counted * EMBED_SIZEOF(OverseerRecord)), g_overseer_owner)
                                       : EMBED_NULL;
        const int made =
            changed &&
            ((count == 0u) || ((cell != EMBED_NULL) &&
                               g_platform_guard->movable_buf_write(&(CarcerMovableCfg){
                                   .cell = cell, .offset = 0ULL, .src = &counted, .bytes = EMBED_SIZEOF(counted)}) &&
                               g_platform_guard->movable_buf_write(
                                   &(CarcerMovableCfg){.cell = cell,
                                                       .offset = OVERSEER_HEAD,
                                                       .src = records,
                                                       .bytes = counted * EMBED_SIZEOF(OverseerRecord)})));
        // the atomic word holds the integer of the token's address
        embed_atomic_word_value expected = (embed_atomic_word_value)(embed_word)old;
        const int swapped =
            made && EMBED_CALL(embed_atomic_word_table.swap_if, EmbedAtomicWordSwapIfCfg, .word = &s_records,
                               .expected = &expected, .value = (embed_atomic_word_value)(embed_word)cell);
        EMBED_CALL(embed_turnstile_leave, EmbedTurnstileLeaveCfg, &s_records_turnstiles, place);
        g_platform_guard->buf_release(records, g_overseer_owner);
        if (!swapped)
        {
            (void)g_platform_guard->movable_buf_release(cell, g_overseer_owner);
        }
        if (!made)
        {
            return;
        }
        if (swapped)
        {
            // the passes that began before the swap end before the old cell goes back
            EMBED_CALL(embed_turnstiles_drain, EmbedTurnstilesDrainCfg, &s_records_turnstiles);
            (void)g_platform_guard->movable_buf_release(old, g_overseer_owner);
            if (change->state_changed)
            {
                EMBED_ATOMIC_STORE(&s_changed, 1u);
            }
            return;
        }
    }
}

// the state that the event `event` gives a record in the state `state`; ASKED and ANSWERED leave it as it is
EMBED_INLINE unsigned int overseer_state_after(unsigned int state, unsigned int event)
{
    static const unsigned int s_states[CLI_OVERSEER_ANSWERED + 1u] = {
        CLI_OVERSEER_STARTING, CLI_OVERSEER_STARTING, CLI_OVERSEER_UP,       CLI_OVERSEER_STOPPING,
        CLI_OVERSEER_STOPPING, CLI_OVERSEER_ERROR,    CLI_OVERSEER_CRITICAL, CLI_OVERSEER_CRITICAL,
        CLI_OVERSEER_NONE,     CLI_OVERSEER_NONE,     CLI_OVERSEER_NONE,
    };
    const int stays = (event == CLI_OVERSEER_ASKED) || (event == CLI_OVERSEER_ANSWERED);
    return stays ? state : s_states[event];
}

// the event of the call written into its record, on a copy of the records
static int overseer_reported(OverseerChange *change, OverseerRecord *records, unsigned int *count)
{
    const CliOverseerCfg *const args = change->args;
    const unsigned int at = overseer_find(records, *count, args->name);
    if (args->event == CLI_OVERSEER_STOPPED)
    {
        if (at == *count)
        {
            return 0;
        }
        // the last record takes the place of the removed one
        records[at] = records[*count - 1u];
        *count -= 1u;
        change->state_changed = 1;
        return 1;
    }
    OverseerRecord *const record = &records[at];
    if (at == *count)
    {
        memor.set(&(MemoriaCfg){.dst = record, .val = 0, .bytes = EMBED_SIZEOF(*record)});
        (void)cellul.copy(
            &(CatenaFinitaCfg){.dst = record->name, .src = args->name, .cap = EMBED_SIZEOF(record->name)});
        record->role = args->role;
        *count += 1u;
    }
    const unsigned int state = overseer_state_after(record->state, args->event);
    change->state_changed = state != record->state;
    record->state = state;
    if (args->event == CLI_OVERSEER_SPAWNED)
    {
        record->pid = args->pid;
        record->read_ms = 0ULL;
        record->cpu_over = 0u;
    }
    record->pid = ((args->event == CLI_OVERSEER_ENDED) || (args->event == CLI_OVERSEER_FAILED) ||
                   (args->event == CLI_OVERSEER_LINK_LOST))
                      ? 0ULL
                      : record->pid;
    record->asked_ms = (args->event == CLI_OVERSEER_ASKED) ? clock_milliseconds() : record->asked_ms;
    record->asked_ms = (args->event == CLI_OVERSEER_ANSWERED) ? 0ULL : record->asked_ms;
    return 1;
}

void cli_overseer_report(const CliOverseerCfg *args)
{
    if ((args->name == EMBED_NULL) || (args->event > CLI_OVERSEER_ANSWERED))
    {
        return;
    }
    OverseerChange change = {overseer_reported, args, EMBED_NULL, 0};
    overseer_changed(&change);
}

// the limits of the call written into its record, on a copy of the records: 1 where the record is there.
// The change's type is overseer_reported's too, which writes the change and the count
static int overseer_limited(OverseerChange *change, OverseerRecord *records, unsigned int *count) // NOSONAR
{
    const CliOverseerCfg *const args = change->args;
    const unsigned int at = overseer_find(records, *count, args->name);
    if (at == *count)
    {
        return 0;
    }
    records[at].memory_bytes = args->memory_bytes;
    records[at].cpu_percent = args->cpu_percent;
    records[at].ask_ms = args->ask_ms;
    records[at].end = args->end;
    records[at].context = args->context;
    return 1;
}

void cli_overseer_limits(const CliOverseerCfg *args)
{
    OverseerChange change = {overseer_limited, args, EMBED_NULL, 0};
    overseer_changed(&change);
}

// the reading of the process of `record` at `now_ms`: its working set, and its share of a processor since the last
// reading. A process that the system no longer lists reads as 0. 1 where the system gave a reading, else 0
EMBED_INLINE int overseer_measure(const OverseerCtx *args)
{
    OverseerRecord *const record = args->record;
    ProcessMemory measured;
    memor.set(&(MemoriaCfg){.dst = &measured, .val = 0, .bytes = EMBED_SIZEOF(measured)});
    // a pid the system gives is below what an unsigned int counts
    const int read = (record->pid != 0ULL) && EMBED_CALL(pid_internal.process_memory, PidCtx,
                                                         .pid = (unsigned int)record->pid, .memory = &measured);
    record->working = read ? measured.working : 0ULL;
    const unsigned long long elapsed_us = (args->now_ms - record->read_ms) * 1000ULL;
    const int timed =
        read && (record->read_ms != 0ULL) && (elapsed_us != 0ULL) && (measured.processor_us >= record->processor_us);
    // the share of one processor is below what an unsigned int counts
    record->cpu_now =
        timed ? (unsigned int)(((measured.processor_us - record->processor_us) * 100ULL) / elapsed_us) : 0u;
    record->processor_us = read ? measured.processor_us : 0ULL;
    record->read_ms = read ? args->now_ms : 0ULL;
    return read;
}

// The limit that `record` goes past at `now_ms`, written into `line`: 1, or 0 where it keeps to its limits. The
// processor share must stay past its limit for CLI_OVERSEER_CPU_TICKS ticks
EMBED_INLINE int overseer_past(const OverseerCtx *args)
{
    OverseerRecord *const record = args->record;
    VerbaLinea *const line = args->line;
    record->cpu_over =
        ((record->cpu_percent != 0u) && (record->cpu_now > record->cpu_percent)) ? record->cpu_over + 1u : 0u;
    if ((record->memory_bytes != 0ULL) && (record->working > record->memory_bytes))
    {
        command_line_message_put(
            &(MessageCfg){.id = "overseer.memory-mib-past-limit",
                          .out = line,
                          .number_names = (const char *const[]){"u", "u2"},
                          .numbers = (const unsigned long long[]){(unsigned long long)(record->working >> 20u),
                                                                  (unsigned long long)(record->memory_bytes >> 20u)},
                          .number_count = 2u});
        return 1;
    }
    if (record->cpu_over >= CLI_OVERSEER_CPU_TICKS)
    {
        command_line_message_put(
            &(MessageCfg){.id = "overseer.processor-past-limit",
                          .out = line,
                          .number_names = (const char *const[]){"cpu_now", "cpu_percent"},
                          .numbers = (const unsigned long long[]){(unsigned long long)(record->cpu_now),
                                                                  (unsigned long long)(record->cpu_percent)},
                          .number_count = 2u});
        return 1;
    }
    if ((record->ask_ms != 0ULL) && (record->asked_ms != 0ULL) && (args->now_ms > record->asked_ms + record->ask_ms))
    {
        command_line_message_put(
            &(MessageCfg){.id = "overseer.ask-ms-past-limit",
                          .out = line,
                          .number_names = (const char *const[]){"asked_ms", "ask_ms"},
                          .numbers = (const unsigned long long[]){(unsigned long long)(args->now_ms - record->asked_ms),
                                                                  (unsigned long long)(record->ask_ms)},
                          .number_count = 2u});
        return 1;
    }
    return 0;
}

// the telemetry line of `record`: `overseer <name> <state> <working bytes> <processor percent>`
EMBED_INLINE void overseer_telemetry(const OverseerCtx *args)
{
    static const char *const s_names[CLI_OVERSEER_CRITICAL + 1u] = {"none",     "starting", "up",
                                                                    "stopping", "error",    "critical"};
    char text[NAME_MAX_LEN + 96u];
    VerbaLinea line = {text, EMBED_SIZEOF(text), 0ULL};
    mmgr_line_put(&line, "overseer ");
    mmgr_line_put(&line, args->record->name);
    mmgr_line_ch(&line, ' ');
    mmgr_line_put(&line, s_names[(args->record->state <= CLI_OVERSEER_CRITICAL) ? args->record->state : 0u]);
    mmgr_line_ch(&line, ' ');
    mmgr_line_decimal(&line, args->record->working, 1u);
    mmgr_line_ch(&line, ' ');
    mmgr_line_decimal(&line, args->record->cpu_now, 1u);
    mmgr_line_ch(&line, '\n');
    EMBED_CALL(query_errors_internal.terminal_write, QueryErrorsCtx, .errors = 1, .text = text,
               .length = mmgr_line_finish(&line));
}

// The reading of the tick written into the record of its name, on a copy of the records. A report between the read
// and this write moves the record, and the write goes to its place by name: 1 where the record is there.
// The change's type is overseer_reported's too, which writes the change and the count
static int overseer_measured(OverseerChange *change, OverseerRecord *records, unsigned int *count) // NOSONAR
{
    const OverseerRecord *const reading = change->record;
    const unsigned int at = overseer_find(records, *count, reading->name);
    if (at == *count)
    {
        return 0;
    }
    records[at].working = reading->working;
    records[at].cpu_now = reading->cpu_now;
    records[at].cpu_over = reading->cpu_over;
    records[at].processor_us = reading->processor_us;
    records[at].read_ms = reading->read_ms;
    return 1;
}

// The records copied out inside one pass, with their count into `count_out`. The caller gives the copy back
static OverseerRecord *overseer_read_whole(unsigned int *count_out)
{
    // Explicit cast carries the address of a local of this thread as the place that the pass enters at
    const unsigned int place = EMBED_CALL(embed_turnstile_enter, EmbedTurnstileEnterCfg, &s_records_turnstiles,
                                          (embed_atomic_uptr_value)(embed_word)&count_out);
    OverseerRecord *const records = overseer_copied(overseer_cell(), 0u, count_out);
    EMBED_CALL(embed_turnstile_leave, EmbedTurnstileLeaveCfg, &s_records_turnstiles, place);
    return records;
}

int cli_overseer_tick(const CliOverseerCfg *args)
{
    if (args->now_ms < s_next_tick_ms)
    {
        return 0;
    }
    s_next_tick_ms = args->now_ms + CLI_OVERSEER_TICK_MS;
    unsigned int count = 0u;
    OverseerRecord *const records = overseer_read_whole(&count);
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        OverseerRecord record = records[at];
        // the process reads on the thread of the tick, because a system call can take a while
        const int read = EMBED_CALL(overseer_measure, OverseerCtx, .record = &record, .now_ms = args->now_ms);
        // the far end of a remote link that the system no longer lists lost the link
        if ((record.role == CLI_OVERSEER_REMOTE) && (record.pid != 0ULL) && !read)
        {
            cli_overseer_report(&(CliOverseerCfg){.name = record.name, .event = CLI_OVERSEER_LINK_LOST});
        }
        char why[NAME_MAX_LEN + 96u];
        VerbaLinea line = {why, EMBED_SIZEOF(why), 0ULL};
        const int past =
            (record.end != EMBED_NULL) && (record.pid != 0ULL) &&
            EMBED_CALL(overseer_past, OverseerCtx, .record = &record, .now_ms = args->now_ms, .line = &line);
        if (args->telemetry)
        {
            EMBED_CALL(overseer_telemetry, OverseerCtx, .record = &record);
        }
        OverseerChange measured = {overseer_measured, EMBED_NULL, &record, 0};
        overseer_changed(&measured);
        if (past)
        {
            // the end runs on the thread of the tick, because it can report the process's end back here
            record.end(record.context);
            cli_overseer_report(&(CliOverseerCfg){.name = record.name, .event = CLI_OVERSEER_ENDED});
            char text[NAME_MAX_LEN * 2u + 128u];
            VerbaLinea notice = {text, EMBED_SIZEOF(text), 0ULL};
            mmgr_line_put(&notice, record.name);
            mmgr_line_put(&notice, " ended: ");
            mmgr_line_put_n(&notice, why, mmgr_line_ok(&line) ? line.at : 0ULL);
            (void)mmgr_line_finish(&notice);
            notice_post(&(NoticesCfg){.text = text, .failed = 1, .name = record.name});
        }
    }
    g_platform_guard->buf_release(records, g_overseer_owner);
    // whether a state changed since the last tick, and the mark cleared, in one exchange
    return EMBED_CALL(embed_atomic_u32_table.exchange, EmbedAtomicU32ExchangeCfg, .word = &s_changed, .value = 0u) !=
           0u;
}

// whether the name `name` comes after the name `other`. The compare covers the shorter name and its end byte, which
// orders a name before every longer name that starts with it
EMBED_INLINE int overseer_after(const char *name, const char *other)
{
    const unsigned long long name_bytes = cellul.len(&(CatenaFinitaCfg){.src = name, .cap = NAME_MAX_LEN});
    const unsigned long long other_bytes = cellul.len(&(CatenaFinitaCfg){.src = other, .cap = NAME_MAX_LEN});
    const unsigned long long bytes = ((name_bytes < other_bytes) ? name_bytes : other_bytes) + 1ULL;
    return memor.cmp(&(MemoriaCfg){.src = name, .other = other, .bytes = bytes}) > 0;
}

unsigned int cli_overseer_seen(const CliOverseerCfg *args)
{
    // the records of the call's role put in their order into the call's place, from a copy of the records
    unsigned int records_count = 0u;
    OverseerRecord *const records = overseer_read_whole(&records_count);
    unsigned int count = 0u;
    for (unsigned int at = 0u; (at < records_count) && (count < args->max); at += 1u)
    {
        const OverseerRecord record = records[at];
        if (record.role != args->role)
        {
            continue;
        }
        // the names go in their order: each moves up past the names after it
        unsigned int place = count;
        while ((place > 0u) && overseer_after(args->seen_out[place - 1u].name, record.name))
        {
            args->seen_out[place] = args->seen_out[place - 1u];
            place -= 1u;
        }
        CliOverseerSeen *const seen = &args->seen_out[place];
        (void)cellul.copy(&(CatenaFinitaCfg){.dst = seen->name, .src = record.name, .cap = EMBED_SIZEOF(seen->name)});
        seen->role = record.role;
        seen->state = record.state;
        seen->working = record.working;
        seen->cpu_percent = record.cpu_now;
        count += 1u;
    }
    g_platform_guard->buf_release(records, g_overseer_owner);
    return count;
}

unsigned int cli_overseer_worst(const CliOverseerCfg *args)
{
    // the worst state of the records of the call's role, from a copy of the records
    unsigned int count = 0u;
    OverseerRecord *const records = overseer_read_whole(&count);
    unsigned int worst = CLI_OVERSEER_NONE;
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        worst = ((records[at].role == args->role) && (records[at].state > worst)) ? records[at].state : worst;
    }
    g_platform_guard->buf_release(records, g_overseer_owner);
    return worst;
}

// whether the state `state` blinks: `CLI_OVERSEER_STARTING`, `CLI_OVERSEER_STOPPING` and `CLI_OVERSEER_ERROR` do
EMBED_INLINE int overseer_blinks(unsigned int state)
{
    return (state == CLI_OVERSEER_STARTING) || (state == CLI_OVERSEER_STOPPING) || (state == CLI_OVERSEER_ERROR);
}

int cli_overseer_lit(const CliOverseerCfg *args)
{
    if (args->state == CLI_OVERSEER_NONE)
    {
        return 0;
    }
    return !overseer_blinks(args->state) || (((args->now_ms / CLI_OVERSEER_BLINK_MS) % 2ULL) == 0ULL);
}

int cli_overseer_blinking(void)
{
    // whether a record blinks, from a copy of the records
    unsigned int count = 0u;
    OverseerRecord *const records = overseer_read_whole(&count);
    int blinking = 0;
    for (unsigned int at = 0u; (at < count) && !blinking; at += 1u)
    {
        blinking = overseer_blinks(records[at].state);
    }
    g_platform_guard->buf_release(records, g_overseer_owner);
    return blinking;
}

unsigned long long cli_overseer_due_ms(const CliOverseerCfg *args)
{
    // Explicit cast carries the address of a local of this thread as the place that the pass enters at
    const unsigned int place = EMBED_CALL(embed_turnstile_enter, EmbedTurnstileEnterCfg, &s_records_turnstiles,
                                          (embed_atomic_uptr_value)(embed_word)&args);
    const unsigned int count = overseer_count(overseer_cell());
    EMBED_CALL(embed_turnstile_leave, EmbedTurnstileLeaveCfg, &s_records_turnstiles, place);
    if (count == 0u)
    {
        return 0ULL;
    }
    const int blinking = cli_overseer_blinking();
    const unsigned long long tick = (s_next_tick_ms > args->now_ms) ? s_next_tick_ms : args->now_ms + 1ULL;
    const unsigned long long blink = ((args->now_ms / CLI_OVERSEER_BLINK_MS) + 1ULL) * CLI_OVERSEER_BLINK_MS;
    return (blinking && (blink < tick)) ? blink : tick;
}

// the max bytes of the log of the confinement, past which the file becomes its kept copy, and the max bytes of one line
#define CLI_OVERSEER_LOG_MAX (4ULL << 20u)
#define CLI_OVERSEER_LOG_LINE 2048u

// The ring of the log's jobs. Each append to the log, with the move of a full log to its kept copy, is one job of it.
// A thread of any process's reader appends to the log
static JobRing s_log_jobs = JOB_RING_INIT(s_log_jobs);

// one append to the log given to its owner: its folder, its path and its kept copy, and the line
typedef struct
{
    const char *folder;
    const char *path;
    const char *retained;
    const char *text;
    unsigned long long size;
} OverseerLogLine;

// The line appended to the log, as one job of the log's ring. A log that is not there starts at the append. A full log
// moves to its kept copy first
static void overseer_log_appended_job(void *context)
{
    const OverseerLogLine *const log = context;
    EMBED_CALL(query_folder_context_internal.folder_init, QueryFolderContextCtx, .folder = log->folder);
    unsigned long long size = 0ULL;
    if (EMBED_CALL(path_size_internal.file_size, PathSizeCtx, .path = log->path, .size_pointer = &size) &&
        ((size + log->size) > CLI_OVERSEER_LOG_MAX))
    {
        char why[ERR_MSG_MAX_LEN];
        VerbaLinea unmoved = {why, EMBED_SIZEOF(why), 0ULL};
        (void)EMBED_CALL(err_msg_from_internal.move, ErrMsgFromCtx, .err_msg = &unmoved, .from_text = log->path,
                         .to = log->retained);
    }
    // the open in `ab` makes a log that is not there, and writes after the end of one that is, in one call
    PlatformFile *const file = platform_file_open(log->path, "ab");
    if (file != EMBED_NULL)
    {
        (void)platform_file_write_items(log->text, 1u, log->size, file);
        (void)platform_file_close(file);
    }
}

void cli_overseer_logged(const CliOverseerCfg *args)
{
    char folder[PATH_MAX_LEN];
    char path[PATH_MAX_LEN];
    char retained[PATH_MAX_LEN];
    if (!EMBED_CALL(folder_internal.home_folder, FolderCtx, .folder_out = folder))
    {
        return;
    }
    VerbaLinea named = {path, EMBED_SIZEOF(path), 0ULL};
    mmgr_line_put(&named, folder);
    mmgr_line_put(&named, "/confinement.jsonl");
    VerbaLinea copy = {retained, EMBED_SIZEOF(retained), 0ULL};
    mmgr_line_put(&copy, folder);
    mmgr_line_put(&copy, "/confinement.jsonl.1");
    if ((mmgr_line_finish(&named) == 0ULL) || (mmgr_line_finish(&copy) == 0ULL))
    {
        return;
    }
    const char *const name = (args->name != EMBED_NULL) ? args->name : "";
    const char *const kind = (args->kind != EMBED_NULL) ? args->kind : "";
    const char *const detail = (args->detail != EMBED_NULL) ? args->detail : "";
    char text[CLI_OVERSEER_LOG_LINE];
    VerbaLinea line = {text, EMBED_SIZEOF(text), 0ULL};
    mmgr_line_put(&line, "{\"at\":");
    mmgr_line_decimal(&line, wall_milliseconds(), 1u);
    mmgr_line_put(&line, ",\"process\":");
    EMBED_CALL(json_tree_text_length.json_quote, JsonTreeTextLengthCfg, .out = &line, .text = name,
               .length = cellul.len(&(CatenaFinitaCfg){.src = name, .cap = NAME_MAX_LEN}));
    mmgr_line_put(&line, ",\"event\":");
    EMBED_CALL(json_tree_text_length.json_quote, JsonTreeTextLengthCfg, .out = &line, .text = kind,
               .length = cellul.len(&(CatenaFinitaCfg){.src = kind, .cap = NAME_MAX_LEN}));
    mmgr_line_put(&line, ",\"detail\":");
    EMBED_CALL(json_tree_text_length.json_quote, JsonTreeTextLengthCfg, .out = &line, .text = detail,
               .length = cellul.len(&(CatenaFinitaCfg){.src = detail, .cap = CLI_OVERSEER_LOG_LINE}));
    mmgr_line_put(&line, "}\n");
    if (!mmgr_line_ok(&line))
    {
        return;
    }
    OverseerLogLine log = {folder, path, retained, text, line.at};
    job_ring_run(&s_log_jobs, overseer_log_appended_job, &log);
}

void cli_overseer_end(void)
{
    // the records' cell exchanged for none, the passes drained, and the cell given back
    const CarcerMovableEntry *const old = (const CarcerMovableEntry *)(embed_word)EMBED_CALL(
        embed_atomic_word_table.exchange, EmbedAtomicWordExchangeCfg, .word = &s_records, .value = 0u);
    EMBED_CALL(embed_turnstiles_drain, EmbedTurnstilesDrainCfg, &s_records_turnstiles);
    (void)g_platform_guard->movable_buf_release(old, g_overseer_owner);
    EMBED_ATOMIC_STORE(&s_changed, 0u);
    s_next_tick_ms = 0ULL;
}
