// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// overseer.c: the overseer's records in one movable cell, and the states that the events give. Also the tick that reads
// each process and holds each record to its limits (overseer.h)
#include "../command_line/serial.h"
#include "overseer.h"
#include "../command_line/command_line.h"
#include "../text/json_tree.h"

// the records that the cell grows by at once
#define OVERSEER_GROWTH 8u

// One record: its name, its `role` and its state, and the process that it watches, 0 for none. Its limits follow, with
// the call that ends its process. Then the start of the ask under way, 0 for none. Then the reading of the last tick:
// the processor time and its time, and the working set. Last, the share of a processor and the ticks past its limit
typedef struct
{
    char name[CLI_NAME_MAX_LEN];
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

// The cell of the records, their count and the count the cell holds, and whether a state changed since the last tick.
// They are the state of one owner (serial.h), whose thread runs each read and write of them. The time of the next tick is the
// main thread's own
static const CarcerMovableEntry *s_records;
static unsigned int s_count;
static unsigned int s_capacity;
static int s_changed;
static CliSerial s_records_owner = CLI_SERIAL_INIT(s_records_owner);
static unsigned long long s_next_tick_ms;

// the record at `at` read into `record`, on the owner
EMBED_INLINE void overseer_read(const OverseerCtx *args)
{
    (void)g_platform_guard->movable_buf_read(
        &(CarcerMovableCfg){.cell = s_records,
                            .offset = (unsigned long long)args->at * sizeof(OverseerRecord),
                            .dst = args->record,
                            .bytes = sizeof(OverseerRecord)});
}

// the record `record` written at `at`, on the owner
EMBED_INLINE void overseer_write(const OverseerCtx *args)
{
    (void)g_platform_guard->movable_buf_write(
        &(CarcerMovableCfg){.cell = s_records,
                            .offset = (unsigned long long)args->at * sizeof(OverseerRecord),
                            .src = args->record,
                            .bytes = sizeof(OverseerRecord)});
}

// the place of the record `name`, on the owner, or the count where no record has that name
EMBED_INLINE unsigned int overseer_find(const OverseerCtx *args)
{
    const unsigned long long bytes = cellul.len(&(CatenaFinitaCfg){.src = args->name, .cap = CLI_NAME_MAX_LEN}) + 1ULL;
    for (unsigned int at = 0u; at < s_count; at += 1u)
    {
        if (g_platform_guard->movable_buf_compare(
                &(CarcerMovableCfg){.cell = s_records,
                                    .offset = (unsigned long long)at * sizeof(OverseerRecord),
                                    .src = args->name,
                                    .bytes = bytes}) == 0)
        {
            return at;
        }
    }
    return s_count;
}

// room for one more record, on the owner: 1, or 0 where the pool refuses the larger cell
EMBED_INLINE int overseer_room(void)
{
    if (s_count < s_capacity)
    {
        return 1;
    }
    const unsigned int capacity = s_capacity + OVERSEER_GROWTH;
    const CarcerMovableEntry *const grown = g_platform_guard->movable_buf_alloc(
        (unsigned long long)capacity * sizeof(OverseerRecord), g_cli_overseer_owner);
    if (grown == NULL)
    {
        return 0;
    }
    for (unsigned int at = 0u; at < s_count; at += 1u)
    {
        OverseerRecord record;
        EMBED_CALL(overseer_read, OverseerCtx, .at = at, .record = &record);
        (void)g_platform_guard->movable_buf_write(&(CarcerMovableCfg){
            .cell = grown, .offset = (unsigned long long)at * sizeof(record), .src = &record, .bytes = sizeof(record)});
    }
    if (s_records != NULL)
    {
        (void)g_platform_guard->movable_buf_release(s_records, g_cli_overseer_owner);
    }
    s_records = grown;
    s_capacity = capacity;
    return 1;
}

// One read or write of the records, given to the owner: the call, the place that it names, a record, and what the
// read found
typedef struct
{
    const CliOverseerCfg *args;
    unsigned int at;
    int found;
    unsigned int value;
    OverseerRecord record;
} OverseerOwn;

// the state that the event `event` gives a record in the state `state`; ASKED and ANSWERED leave it as it is
EMBED_INLINE unsigned int overseer_state_after(unsigned int state, unsigned int event)
{
    static const unsigned int s_states[CLI_OVERSEER_ANSWERED + 1u] = {
        CLI_OVERSEER_STARTING, CLI_OVERSEER_STARTING, CLI_OVERSEER_UP,       CLI_OVERSEER_STOPPING,
        CLI_OVERSEER_STOPPING, CLI_OVERSEER_ERROR,    CLI_OVERSEER_CRITICAL, CLI_OVERSEER_CRITICAL,
        CLI_OVERSEER_NONE,     CLI_OVERSEER_NONE,     CLI_OVERSEER_NONE,
    };
    const int keeps = (event == CLI_OVERSEER_ASKED) || (event == CLI_OVERSEER_ANSWERED);
    return keeps ? state : s_states[event];
}

// the event of the call written into its record, on the thread of the owner
static void overseer_report_owned(void *context)
{
    // Explicit cast reads the context as the report that the caller gave
    const CliOverseerCfg *const args = (const CliOverseerCfg *)context;
    unsigned int at = EMBED_CALL(overseer_find, OverseerCtx, .name = args->name);
    if (args->event == CLI_OVERSEER_STOPPED)
    {
        if (at < s_count)
        {
            // the last record takes the place of the removed one
            OverseerRecord last;
            EMBED_CALL(overseer_read, OverseerCtx, .at = s_count - 1u, .record = &last);
            EMBED_CALL(overseer_write, OverseerCtx, .at = at, .record = &last);
            s_count -= 1u;
            s_changed = 1;
        }
        return;
    }
    OverseerRecord record;
    if (at == s_count)
    {
        if (!overseer_room())
        {
            return;
        }
        memor.set(&(MemoriaCfg){.dst = &record, .val = 0, .bytes = sizeof(record)});
        (void)cellul.copy(&(CatenaFinitaCfg){.dst = record.name, .src = args->name, .cap = sizeof(record.name)});
        record.role = args->role;
        s_count += 1u;
    }
    else
    {
        EMBED_CALL(overseer_read, OverseerCtx, .at = at, .record = &record);
    }
    const unsigned int state = overseer_state_after(record.state, args->event);
    s_changed = s_changed || (state != record.state);
    record.state = state;
    if (args->event == CLI_OVERSEER_SPAWNED)
    {
        record.pid = args->pid;
        record.read_ms = 0ULL;
        record.cpu_over = 0u;
    }
    record.pid = ((args->event == CLI_OVERSEER_ENDED) || (args->event == CLI_OVERSEER_FAILED) ||
                  (args->event == CLI_OVERSEER_LINK_LOST))
                     ? 0ULL
                     : record.pid;
    record.asked_ms = (args->event == CLI_OVERSEER_ASKED) ? cli_clock_milliseconds() : record.asked_ms;
    record.asked_ms = (args->event == CLI_OVERSEER_ANSWERED) ? 0ULL : record.asked_ms;
    EMBED_CALL(overseer_write, OverseerCtx, .at = at, .record = &record);
}

void cli_overseer_report(const CliOverseerCfg *args)
{
    if ((args->name == NULL) || (args->event > CLI_OVERSEER_ANSWERED))
    {
        return;
    }
    // Explicit cast drops the qualifier of the report for the context of the call, which only reads it
    cli_serial_run(&s_records_owner, overseer_report_owned, (void *)(uintptr_t)args);
}

// the limits of the call written into its record, on the thread of the owner
static void overseer_limits_owned(void *context)
{
    // Explicit cast reads the context as the call that the caller gave
    OverseerOwn *const own = (OverseerOwn *)context;
    const CliOverseerCfg *const args = own->args;
    const unsigned int at = EMBED_CALL(overseer_find, OverseerCtx, .name = args->name);
    if (at < s_count)
    {
        OverseerRecord record;
        EMBED_CALL(overseer_read, OverseerCtx, .at = at, .record = &record);
        record.memory_bytes = args->memory_bytes;
        record.cpu_percent = args->cpu_percent;
        record.ask_ms = args->ask_ms;
        record.end = args->end;
        record.context = args->context;
        EMBED_CALL(overseer_write, OverseerCtx, .at = at, .record = &record);
    }
}

void cli_overseer_limits(const CliOverseerCfg *args)
{
    OverseerOwn own = {.args = args};
    cli_serial_run(&s_records_owner, overseer_limits_owned, &own);
}

// the reading of the process of `record` at `now_ms`: its working set, and its share of a processor since the last
// reading. A process that the system no longer lists reads as 0. 1 where the system gave a reading, else 0
EMBED_INLINE int overseer_measure(const OverseerCtx *args)
{
    OverseerRecord *const record = args->record;
    CliProcessMemory measured;
    memor.set(&(MemoriaCfg){.dst = &measured, .val = 0, .bytes = sizeof(measured)});
    // a pid the system gives is below what an unsigned int counts
    const int read = (record->pid != 0ULL) && EMBED_CALL(cli_pid_internal.process_memory, CliPidCtx,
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
        mmgr_line_put(line, "memory ");
        mmgr_line_decimal(line, record->working >> 20u, 1u);
        mmgr_line_put(line, " MiB, past its limit of ");
        mmgr_line_decimal(line, record->memory_bytes >> 20u, 1u);
        mmgr_line_put(line, " MiB");
        return 1;
    }
    if (record->cpu_over >= CLI_OVERSEER_CPU_TICKS)
    {
        mmgr_line_put(line, "processor ");
        mmgr_line_decimal(line, record->cpu_now, 1u);
        mmgr_line_put(line, "%, past its limit of ");
        mmgr_line_decimal(line, record->cpu_percent, 1u);
        mmgr_line_put(line, "%");
        return 1;
    }
    if ((record->ask_ms != 0ULL) && (record->asked_ms != 0ULL) && (args->now_ms > record->asked_ms + record->ask_ms))
    {
        mmgr_line_put(line, "an ask of ");
        mmgr_line_decimal(line, args->now_ms - record->asked_ms, 1u);
        mmgr_line_put(line, " ms, past its limit of ");
        mmgr_line_decimal(line, record->ask_ms, 1u);
        mmgr_line_put(line, " ms");
        return 1;
    }
    return 0;
}

// the telemetry line of `record`: `overseer <name> <state> <working bytes> <processor percent>`
EMBED_INLINE void overseer_telemetry(const OverseerCtx *args)
{
    static const char *const s_names[CLI_OVERSEER_CRITICAL + 1u] = {"none",     "starting", "up",
                                                                    "stopping", "error",    "critical"};
    char text[CLI_NAME_MAX_LEN + 96u];
    VerbaLinea line = {text, sizeof(text), 0ULL};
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

// the count of the records, on the thread of the owner
static void overseer_counted_owned(void *context)
{
    // Explicit cast reads the context as the read that the caller gave
    OverseerOwn *const own = (OverseerOwn *)context;
    own->value = s_count;
}

// the record at the place of the call copied out where the place holds one, on the thread of the owner
static void overseer_copied_owned(void *context)
{
    // Explicit cast reads the context as the read that the caller gave
    OverseerOwn *const own = (OverseerOwn *)context;
    own->found = own->at < s_count;
    if (own->found)
    {
        EMBED_CALL(overseer_read, OverseerCtx, .at = own->at, .record = &own->record);
    }
}

// The reading of the tick written into the record of its name, on the thread of the owner. A report between the read
// and this write moves the record, and the write goes to its place by name
static void overseer_measured_owned(void *context)
{
    // Explicit cast reads the context as the reading that the caller gave
    const OverseerOwn *const own = (const OverseerOwn *)context;
    const unsigned int place = EMBED_CALL(overseer_find, OverseerCtx, .name = own->record.name);
    if (place < s_count)
    {
        OverseerRecord now;
        EMBED_CALL(overseer_read, OverseerCtx, .at = place, .record = &now);
        now.working = own->record.working;
        now.cpu_now = own->record.cpu_now;
        now.cpu_over = own->record.cpu_over;
        now.processor_us = own->record.processor_us;
        now.read_ms = own->record.read_ms;
        EMBED_CALL(overseer_write, OverseerCtx, .at = place, .record = &now);
    }
}

// whether a state changed since the last tick, and the mark cleared, on the thread of the owner
static void overseer_changed_owned(void *context)
{
    // Explicit cast reads the context as the read that the caller gave
    OverseerOwn *const own = (OverseerOwn *)context;
    own->found = s_changed;
    s_changed = 0;
}

int cli_overseer_tick(const CliOverseerCfg *args)
{
    if (args->now_ms < s_next_tick_ms)
    {
        return 0;
    }
    s_next_tick_ms = args->now_ms + CLI_OVERSEER_TICK_MS;
    OverseerOwn counted = {.args = NULL};
    cli_serial_run(&s_records_owner, overseer_counted_owned, &counted);
    const unsigned int count = counted.value;
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        OverseerOwn copied = {.at = at};
        cli_serial_run(&s_records_owner, overseer_copied_owned, &copied);
        if (!copied.found)
        {
            break;
        }
        OverseerRecord record = copied.record;
        // the process reads on the thread of the tick, because a system call can take a while
        const int read = EMBED_CALL(overseer_measure, OverseerCtx, .record = &record, .now_ms = args->now_ms);
        // the far end of a remote link that the system no longer lists lost the link
        if ((record.role == CLI_OVERSEER_REMOTE) && (record.pid != 0ULL) && !read)
        {
            cli_overseer_report(&(CliOverseerCfg){.name = record.name, .event = CLI_OVERSEER_LINK_LOST});
        }
        char why[CLI_NAME_MAX_LEN + 96u];
        VerbaLinea line = {why, sizeof(why), 0ULL};
        const int past =
            (record.end != NULL) && (record.pid != 0ULL) &&
            EMBED_CALL(overseer_past, OverseerCtx, .record = &record, .now_ms = args->now_ms, .line = &line);
        if (args->telemetry)
        {
            EMBED_CALL(overseer_telemetry, OverseerCtx, .record = &record);
        }
        OverseerOwn measured = {.record = record};
        cli_serial_run(&s_records_owner, overseer_measured_owned, &measured);
        if (past)
        {
            // the end runs on the thread of the tick, because it can report the process's end back here
            record.end(record.context);
            cli_overseer_report(&(CliOverseerCfg){.name = record.name, .event = CLI_OVERSEER_ENDED});
            char text[CLI_NAME_MAX_LEN * 2u + 128u];
            VerbaLinea notice = {text, sizeof(text), 0ULL};
            mmgr_line_put(&notice, record.name);
            mmgr_line_put(&notice, " ended: ");
            mmgr_line_put_n(&notice, why, mmgr_line_ok(&line) ? line.at : 0ULL);
            (void)mmgr_line_finish(&notice);
            cli_notice_post(&(CliNoticesCfg){.text = text, .failed = 1, .name = record.name});
        }
    }
    OverseerOwn marked = {.args = NULL};
    cli_serial_run(&s_records_owner, overseer_changed_owned, &marked);
    return marked.found;
}

// whether the name `name` comes after the name `other`. The compare covers the shorter name and its end byte, which
// orders a name before every longer name that starts with it
EMBED_INLINE int overseer_after(const char *name, const char *other)
{
    const unsigned long long name_bytes = cellul.len(&(CatenaFinitaCfg){.src = name, .cap = CLI_NAME_MAX_LEN});
    const unsigned long long other_bytes = cellul.len(&(CatenaFinitaCfg){.src = other, .cap = CLI_NAME_MAX_LEN});
    const unsigned long long bytes = ((name_bytes < other_bytes) ? name_bytes : other_bytes) + 1ULL;
    return memor.cmp(&(MemoriaCfg){.src = name, .other = other, .bytes = bytes}) > 0;
}

// the records of the call's role put in their order into the call's place, on the thread of the owner
static void overseer_seen_owned(void *context)
{
    // Explicit cast reads the context as the call that the caller gave
    OverseerOwn *const own = (OverseerOwn *)context;
    const CliOverseerCfg *const args = own->args;
    unsigned int count = 0u;
    for (unsigned int at = 0u; (at < s_count) && (count < args->max); at += 1u)
    {
        OverseerRecord record;
        EMBED_CALL(overseer_read, OverseerCtx, .at = at, .record = &record);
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
        (void)cellul.copy(&(CatenaFinitaCfg){.dst = seen->name, .src = record.name, .cap = sizeof(seen->name)});
        seen->role = record.role;
        seen->state = record.state;
        seen->working = record.working;
        seen->cpu_percent = record.cpu_now;
        count += 1u;
    }
    own->value = count;
}

unsigned int cli_overseer_seen(const CliOverseerCfg *args)
{
    OverseerOwn own = {.args = args};
    cli_serial_run(&s_records_owner, overseer_seen_owned, &own);
    return own.value;
}

// the worst state of the records of the call's role, on the thread of the owner
static void overseer_worst_owned(void *context)
{
    // Explicit cast reads the context as the call that the caller gave
    OverseerOwn *const own = (OverseerOwn *)context;
    const CliOverseerCfg *const args = own->args;
    unsigned int worst = CLI_OVERSEER_NONE;
    for (unsigned int at = 0u; at < s_count; at += 1u)
    {
        OverseerRecord record;
        EMBED_CALL(overseer_read, OverseerCtx, .at = at, .record = &record);
        worst = ((record.role == args->role) && (record.state > worst)) ? record.state : worst;
    }
    own->value = worst;
}

unsigned int cli_overseer_worst(const CliOverseerCfg *args)
{
    OverseerOwn own = {.args = args};
    cli_serial_run(&s_records_owner, overseer_worst_owned, &own);
    return own.value;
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

// whether a record blinks, on the thread of the owner
static void overseer_blinking_owned(void *context)
{
    // Explicit cast reads the context as the read that the caller gave
    OverseerOwn *const own = (OverseerOwn *)context;
    int blinking = 0;
    for (unsigned int at = 0u; (at < s_count) && !blinking; at += 1u)
    {
        OverseerRecord record;
        EMBED_CALL(overseer_read, OverseerCtx, .at = at, .record = &record);
        blinking = overseer_blinks(record.state);
    }
    own->found = blinking;
}

int cli_overseer_blinking(void)
{
    OverseerOwn own = {.args = NULL};
    cli_serial_run(&s_records_owner, overseer_blinking_owned, &own);
    return own.found;
}

unsigned long long cli_overseer_due_ms(const CliOverseerCfg *args)
{
    OverseerOwn counted = {.args = NULL};
    cli_serial_run(&s_records_owner, overseer_counted_owned, &counted);
    const unsigned int count = counted.value;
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

// The log's own owner, apart from the records', since a thread of any process's reader appends to it. One append of
// one line runs at a time on its thread
static CliSerial s_log_owner = CLI_SERIAL_INIT(s_log_owner);

// one append to the log given to its owner: its folder, its path and its kept copy, and the line
typedef struct
{
    const char *folder;
    const char *path;
    const char *kept;
    const char *text;
    unsigned long long size;
} OverseerLogLine;

// The line appended to the log, on the thread of its owner. The append opens only a file that is there. A log that is
// not there, or that became its kept copy, starts fresh
static void overseer_logged_owned(void *context)
{
    // Explicit cast reads the context as the line that the caller gave
    const OverseerLogLine *const log = (const OverseerLogLine *)context;
    EMBED_CALL(query_folder_context_internal.folder_init, QueryFolderContextCtx, .folder = log->folder);
    unsigned long long size = 0ULL;
    int fresh = !EMBED_CALL(cli_path_size_internal.file_size, CliPathSizeCtx, .path = log->path, .size_pointer = &size);
    if (!fresh && ((size + log->size) > CLI_OVERSEER_LOG_MAX))
    {
        char why[CLI_ERR_MSG_MAX_LEN];
        VerbaLinea unmoved = {why, sizeof(why), 0ULL};
        fresh = EMBED_CALL(cli_err_msg_from_internal.move, CliErrMsgFromCtx, .err_msg = &unmoved, .from_text = log->path,
                           .to = log->kept);
    }
    (void)EMBED_CALL(cli_path_bytes_internal.file_append, CliPathBytesCtx, .path = log->path, .bytes = log->text,
                     .size = log->size, .fresh = fresh);
}

void cli_overseer_logged(const CliOverseerCfg *args)
{
    char folder[CLI_PATH_MAX_LEN];
    char path[CLI_PATH_MAX_LEN];
    char kept[CLI_PATH_MAX_LEN];
    if (!EMBED_CALL(cli_folder_internal.home_folder, CliFolderCtx, .folder_out = folder))
    {
        return;
    }
    VerbaLinea named = {path, sizeof(path), 0ULL};
    mmgr_line_put(&named, folder);
    mmgr_line_put(&named, "/confinement.jsonl");
    VerbaLinea copy = {kept, sizeof(kept), 0ULL};
    mmgr_line_put(&copy, folder);
    mmgr_line_put(&copy, "/confinement.jsonl.1");
    if ((mmgr_line_finish(&named) == 0ULL) || (mmgr_line_finish(&copy) == 0ULL))
    {
        return;
    }
    const char *const name = (args->name != NULL) ? args->name : "";
    const char *const kind = (args->kind != NULL) ? args->kind : "";
    const char *const detail = (args->detail != NULL) ? args->detail : "";
    char text[CLI_OVERSEER_LOG_LINE];
    VerbaLinea line = {text, sizeof(text), 0ULL};
    mmgr_line_put(&line, "{\"at\":");
    mmgr_line_decimal(&line, cli_wall_milliseconds(), 1u);
    mmgr_line_put(&line, ",\"process\":");
    EMBED_CALL(cli_json_tree_text_length.json_quote, CliJsonTreeTextLengthCfg, .out = &line, .text = name,
               .length = cellul.len(&(CatenaFinitaCfg){.src = name, .cap = CLI_NAME_MAX_LEN}));
    mmgr_line_put(&line, ",\"event\":");
    EMBED_CALL(cli_json_tree_text_length.json_quote, CliJsonTreeTextLengthCfg, .out = &line, .text = kind,
               .length = cellul.len(&(CatenaFinitaCfg){.src = kind, .cap = CLI_NAME_MAX_LEN}));
    mmgr_line_put(&line, ",\"detail\":");
    EMBED_CALL(cli_json_tree_text_length.json_quote, CliJsonTreeTextLengthCfg, .out = &line, .text = detail,
               .length = cellul.len(&(CatenaFinitaCfg){.src = detail, .cap = CLI_OVERSEER_LOG_LINE}));
    mmgr_line_put(&line, "}\n");
    if (!mmgr_line_ok(&line))
    {
        return;
    }
    const OverseerLogLine log = {folder, path, kept, text, line.at};
    // Explicit cast drops the qualifier of the line for the context of the call, which only reads it
    cli_serial_run(&s_log_owner, overseer_logged_owned, (void *)(uintptr_t)&log);
}

// the records given back and their count cleared, on the thread of the owner
static void overseer_end_owned(void *context)
{
    (void)context;
    if (s_records != NULL)
    {
        (void)g_platform_guard->movable_buf_release(s_records, g_cli_overseer_owner);
    }
    s_records = NULL;
    s_count = 0u;
    s_capacity = 0u;
    s_changed = 0;
    s_next_tick_ms = 0ULL;
}

void cli_overseer_end(void)
{
    cli_serial_run(&s_records_owner, overseer_end_owned, NULL);
}
