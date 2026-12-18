// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// notices.c: the notices, as the status bar shows them. A notice that answers what the reader did, a press or a key
// that gives a command within CLI_NOTICES_ANSWERS_MS, shows at once. Any other needs nothing done, and waits for a
// break in the work. A break is a save, or the keys at rest for CLI_NOTICES_REST_MS. Then every notice that waits but
// the last goes to the list, and the last shows. Do Not Disturb stops every notice until it ends.
//
// A notice's type is its first line, with each run of digits read as any count. A type put away shows no more, and the
// list still takes it. Every notice that showed or went aside is in the list that the bell opens, the newest last,
// CLI_NOTICES_LISTED at max.
//
// A notice's text and the types put away are movable cells, each read by a copy into a temporary cell. The two rings
// are MMgr's, each in one fixed cell.
#include "../../../../includes/command_line/command_line.h"
#include "../../../../includes/job_ring/job_ring.h"

#include "../../../../includes/machine/state.h"
#include "../../../../includes/text/text.h"
#include "../../../../includes/command_line/commands.h"
#include "memoria_anularis/memoria_anularis.h"
#include "../../../../includes/command_line/notices_internal.h"
#include "../../../../includes/pool/pool.h"
#include "../../../../includes/command_line/rings.h"

// the key of orior's folder the types put away are under, a line each
#define CLI_NOTICES_AWAY_KEY "notices-away"

// A ring of notices, MMgr's: the ring over its segments, a notice each, the notices the rings block's
typedef struct
{
    mmgr_ring ring;
    CliNotice *notice;
} CliNoticesRing;

// The notices: the list, a ring, NULL until the first notice, and how many came since the bell last opened. Also those
// that wait for a break, a ring, NULL until the first.
//
// Then the notice on show: its cell in the list, NULL for none, and its first line and its type copied out. Also
// whether it is a failure's. Also when it goes, whether Do Not Disturb is on, and how many wait on it. Then when the
// reader last gave a command, and last gave any input.
//
// Last, the types put away, a line each. They are in a movable cell of the notices' own with its bytes where
// `away_owned` is 1. Else the call reads them in place, where it read orior's folder. NULL for none
typedef struct
{
    CliNoticesRing *list;
    unsigned int unseen;
    CliNoticesRing *waiting;
    const CarcerMovableEntry *displayed;
    char displayed_text[CLI_PATH_MAX_LEN];
    char displayed_type[CLI_PATH_MAX_LEN];
    int displayed_failed;
    unsigned long long displayed_until_ms;
    int focus;
    unsigned int focus_waiting;
    unsigned long long commanded_ms;
    unsigned long long input_ms;
    const CarcerMovableEntry *away;
    unsigned long long away_size;
    const char *away_read;
    int away_owned;
} CliNotices;

static CliNotices s_notices;

// The jobs of the notices, on a claim and job ring of their own. Only a job reads and writes them
static CliJobRing s_notices_jobs = CLI_JOB_RING_INIT(s_notices_jobs);

typedef struct
{
    const char *text;
    const char *owned;
    const char *type;
    int failed;
    int seen;
    CliNotice *notice;
    const CliNotice *notice_read;
    CliNoticesRing *ring;
    unsigned int at;
} CliNoticesCtx;

// the ring `at` set in place where none is: the list's ring at 0, and the ring of notices that wait at 1. Each ring's
// notices are its own CLI_NOTICES_RING_BYTES of the rings block's part. Thus neither punches a hole in the persistent
// tier
EMBED_INLINE CliNoticesRing *notices_ring_taken(const CliNoticesCtx *args)
{
    static CliNoticesRing s_rings[CLI_NOTICES_RINGS];
    if (args->ring != NULL)
    {
        return args->ring;
    }
    CliNoticesRing *const ring = &s_rings[args->at];
    ring->notice = (CliNotice *)(void *)(EMBED_CALL(cli_rings.part, CliRingsPartCfg, .part = CLI_RINGS_NOTICES) +
                                         ((unsigned long long)args->at * CLI_NOTICES_RING_BYTES));
    (void)anularis.init(&(AnularisCfg){.ring = &ring->ring,
                                       .buf = (embed_u8 *)(void *)ring->notice,
                                       .capacity = CLI_NOTICES_RING_BYTES,
                                       .segment_count = CLI_NOTICES_RING,
                                       .segment_bytes = sizeof(CliNotice)});
    return ring;
}

// the notices a ring holds, 0 for a ring not yet taken
EMBED_INLINE unsigned int notices_count(const CliNoticesCtx *args)
{
    // the segments in flight are at max CLI_NOTICES_LISTED, inside an unsigned int
    return (args->ring != NULL) ? (unsigned int)anularis.seg_inflight(&(AnularisCfg){.ring = &args->ring->ring}) : 0u;
}

// the notice `at` past a ring's oldest
EMBED_INLINE CliNotice *notices_at(const CliNoticesCtx *args)
{
    size_t front = 0u;
    (void)anularis.seg_front(&(AnularisCfg){.ring = &args->ring->ring, .out_index = &front});
    return &args->ring->notice[MMGR_RING_WRAP(front + args->at, CLI_NOTICES_RING)];
}

// the notice put after a ring's newest
EMBED_INLINE void notices_put(const CliNoticesCtx *args)
{
    size_t segment = 0u;
    (void)anularis.seg_next(&(AnularisCfg){.ring = &args->ring->ring, .out_index = &segment});
    args->ring->notice[segment] = *args->notice_read;
    anularis.seg_publish(&(AnularisCfg){.ring = &args->ring->ring});
}

// a notice's text copied into a temporary cell. Its first line is at the start, the lines after it at `rest_at`, and
// its type at `type_at`. NULL where the call could not take the cell. The caller gives the copy back
EMBED_INLINE char *notices_text_copy(const CliNoticesCtx *args)
{
    char *const copy = g_platform_guard->temporary_buf_alloc(args->notice_read->size, g_cli_command_line_owner);
    if (copy != NULL)
    {
        (void)g_platform_guard->movable_buf_read(
            &(CarcerMovableCfg){.cell = args->notice_read->cell, .dst = copy, .bytes = args->notice_read->size});
    }
    return copy;
}

// the types put away, copied into a temporary cell with their NUL. NULL where there are none, or where the call could
// not take the cell. The caller gives the copy back
EMBED_INLINE char *notices_away_copy(const CliNoticesCtx *args)
{
    (void)args;
    if (s_notices.away_owned)
    {
        char *const copy = g_platform_guard->temporary_buf_alloc(s_notices.away_size + 1ULL, g_cli_command_line_owner);
        if (copy != NULL)
        {
            (void)g_platform_guard->movable_buf_read(
                &(CarcerMovableCfg){.cell = s_notices.away, .dst = copy, .bytes = s_notices.away_size});
            copy[s_notices.away_size] = '\0';
        }
        return copy;
    }
    if (s_notices.away_read == NULL)
    {
        return NULL;
    }
    const unsigned long long size = cellul.len(&(CatenaFinitaCfg){.src = s_notices.away_read, .cap = CLI_POOL_BYTES});
    char *const copy = g_platform_guard->temporary_buf_alloc(size + 1ULL, g_cli_command_line_owner);
    if (copy != NULL)
    {
        memor.cpy(&(MemoriaCfg){.dst = copy, .src = s_notices.away_read, .bytes = size + 1ULL});
    }
    return copy;
}

// the bytes of `text`'s first line
EMBED_INLINE unsigned long long notices_first_line(const CliNoticesCtx *args)
{
    const unsigned long long size = cellul.len(&(CatenaFinitaCfg){.src = args->text, .cap = CLI_POOL_BYTES});
    return EMBED_CALL(cli_text_at_size_classes.to_any, CliTextAtSizeClassesCfg, .text = args->text, .at = 0ULL,
                      .size = size, .set = "\n");
}

// `text`, the caller's and gone once it returns, written once as a notice in a movable cell of its own. The cell holds
// its first line and a NUL, and the lines after it and a NUL. Then comes its type: its first line with each run of
// digits written as '#'. 1, or 0 where the cells cannot meet it
EMBED_INLINE int notices_built(const CliNoticesCtx *args)
{
    const unsigned long long size = cellul.len(&(CatenaFinitaCfg){.src = args->text, .cap = CLI_POOL_BYTES});
    const unsigned long long first = EMBED_CALL(notices_first_line, CliNoticesCtx, .text = args->text);
    const unsigned long long bytes = size + first + 2ULL;
    char *const positioned = g_platform_guard->temporary_buf_alloc(bytes, g_cli_command_line_owner);
    const CarcerMovableEntry *const cell =
        (positioned != NULL) ? g_platform_guard->movable_buf_alloc(bytes, g_cli_command_line_owner) : NULL;
    if (cell == NULL)
    {
        g_platform_guard->buf_release(positioned, g_cli_command_line_owner);
        return 0;
    }
    // the newline that ends the first line becomes its NUL, the lines after it located where they was
    memor.cpy(&(MemoriaCfg){.dst = positioned, .src = args->text, .bytes = size + 1ULL});
    positioned[first] = '\0';
    const unsigned long long rest_at = (first < size) ? first + 1ULL : first;
    VerbaLinea type = {positioned + size + 1ULL, first + 1ULL, 0ULL};
    for (unsigned long long at = 0ULL; at < first;)
    {
        const unsigned long long digit =
            EMBED_CALL(cli_text_at_size_classes.to_class, CliTextAtSizeClassesCfg, .text = args->text, .at = at,
                       .size = first, .classes = CLI_TEXT_DIGITS, .set = "");
        mmgr_line_put_n(&type, args->text + at, digit - at);
        at = EMBED_CALL(cli_text_at_size_classes.end_class, CliTextAtSizeClassesCfg, .text = args->text, .at = digit,
                        .size = first, .classes = CLI_TEXT_DIGITS, .set = "");
        mmgr_line_put(&type, (digit < first) ? "#" : "");
    }
    (void)mmgr_line_finish(&type);
    (void)g_platform_guard->movable_buf_write(&(CarcerMovableCfg){.cell = cell, .src = positioned, .bytes = bytes});
    g_platform_guard->buf_release(positioned, g_cli_command_line_owner);
    *args->notice = (CliNotice){cell, bytes, rest_at, size + 1ULL, args->failed, cli_clock_milliseconds()};
    return 1;
}

// the notice displayed taken off the status bar, its cell located in the list
EMBED_INLINE void notices_hidden(const CliNoticesCtx *args)
{
    (void)args;
    s_notices.displayed = NULL;
    s_notices.displayed_text[0] = '\0';
    s_notices.displayed_type[0] = '\0';
    s_notices.displayed_failed = 0;
}

// a notice's cell let go, the notice displayed taken off the status bar first where it is that one
EMBED_INLINE void notices_released(const CliNoticesCtx *args)
{
    if (args->notice_read->cell == s_notices.displayed)
    {
        EMBED_CALL(notices_hidden, CliNoticesCtx, .seen = 0);
    }
    (void)g_platform_guard->movable_buf_release(args->notice_read->cell, g_cli_command_line_owner);
}

// the notice put last in the list, with the oldest let go where the list is full. The call counts it as unseen where it
// is not `seen`. 1, or 0 where the call could take no list and lets the notice go
EMBED_INLINE int notices_listed(const CliNoticesCtx *args)
{
    s_notices.list = EMBED_CALL(notices_ring_taken, CliNoticesCtx, .ring = s_notices.list, .at = 0u);
    if (s_notices.list == NULL)
    {
        EMBED_CALL(notices_released, CliNoticesCtx, .notice_read = args->notice_read);
        return 0;
    }
    if (EMBED_CALL(notices_count, CliNoticesCtx, .ring = s_notices.list) == CLI_NOTICES_LISTED)
    {
        const CliNotice oldest = *EMBED_CALL(notices_at, CliNoticesCtx, .ring = s_notices.list, .at = 0u);
        EMBED_CALL(notices_released, CliNoticesCtx, .notice_read = &oldest);
        anularis.seg_release(&(AnularisCfg){.ring = &s_notices.list->ring});
    }
    EMBED_CALL(notices_put, CliNoticesCtx, .ring = s_notices.list, .notice_read = args->notice_read);
    s_notices.unseen += args->seen ? 0u : 1u;
    return 1;
}

// the notice put in the list and shown on the status bar. Its first line and its type, copied out of its cell, stay
// until its time is out
EMBED_INLINE void notices_displayed(const CliNoticesCtx *args)
{
    const CliNotice notice = *args->notice_read;
    if (!EMBED_CALL(notices_listed, CliNoticesCtx, .notice_read = &notice, .seen = 0))
    {
        return;
    }
    char *const text = EMBED_CALL(notices_text_copy, CliNoticesCtx, .notice_read = &notice);
    if (text == NULL)
    {
        return;
    }
    VerbaLinea line = {s_notices.displayed_text, sizeof(s_notices.displayed_text), 0ULL};
    mmgr_line_put(&line, text);
    (void)mmgr_line_finish(&line);
    VerbaLinea type = {s_notices.displayed_type, sizeof(s_notices.displayed_type), 0ULL};
    mmgr_line_put(&type, text + notice.type_at);
    (void)mmgr_line_finish(&type);
    g_platform_guard->buf_release(text, g_cli_command_line_owner);
    s_notices.displayed = notice.cell;
    s_notices.displayed_failed = notice.failed;
    s_notices.displayed_until_ms =
        cli_clock_milliseconds() + (notice.failed ? CLI_NOTICES_FAILED_MS : CLI_NOTICES_DISPLAYED_MS);
}

// whether the reader put away the type `type`
EMBED_INLINE int notices_away(const CliNoticesCtx *args)
{
    char *const away = notices_away_copy(args);
    const char *line = away;
    const unsigned long long length = cellul.len(&(CatenaFinitaCfg){.src = args->type, .cap = CLI_POOL_BYTES});
    int found = 0;
    while (!found && (line != NULL) && (*line != '\0'))
    {
        const unsigned long long size = cellul.len(&(CatenaFinitaCfg){.src = line, .cap = CLI_POOL_BYTES});
        const unsigned long long end = EMBED_CALL(cli_text_at_size_classes.to_any, CliTextAtSizeClassesCfg,
                                                  .text = line, .at = 0ULL, .size = size, .set = "\n");
        found = (end == length) && (memor.cmp(&(MemoriaCfg){.src = line, .other = args->type, .bytes = length}) == 0);
        line += (end < size) ? (end + 1ULL) : end;
    }
    g_platform_guard->buf_release(away, g_cli_command_line_owner);
    return found;
}

// the types put away, the text `owned` written into a movable cell of the notices' own, and saved in orior's folder
EMBED_INLINE void notices_away_set(const CliNoticesCtx *args)
{
    const unsigned long long size = cellul.len(&(CatenaFinitaCfg){.src = args->owned, .cap = CLI_POOL_BYTES});
    const CarcerMovableEntry *const away = g_platform_guard->movable_buf_alloc(size + 1ULL, g_cli_command_line_owner);
    if (away == NULL)
    {
        return;
    }
    (void)g_platform_guard->movable_buf_write(
        &(CarcerMovableCfg){.cell = away, .src = args->owned, .bytes = size + 1ULL});
    if (s_notices.away_owned)
    {
        (void)g_platform_guard->movable_buf_release(s_notices.away, g_cli_command_line_owner);
    }
    s_notices.away = away;
    s_notices.away_size = size;
    s_notices.away_read = NULL;
    s_notices.away_owned = 1;
    char folder[CLI_PATH_MAX_LEN];
    char why[CLI_ERR_MSG_MAX_LEN];
    VerbaLinea err_msg = {why, sizeof(why), 0ULL};
    if (EMBED_CALL(cli_folder_internal.home_folder, CliFolderCtx, .folder_out = folder))
    {
        (void)cli_state_value_save(&(CliStateValueCfg){
            .folder = folder, .key = CLI_NOTICES_AWAY_KEY, .value = args->owned, .err_msg = &err_msg});
    }
}

// the notices that wait for a break, taken: every one but the last goes into the list, and the last shows. None while
// Do Not Disturb is on
EMBED_INLINE void notices_break(const CliNoticesCtx *args)
{
    (void)args;
    const unsigned int count = EMBED_CALL(notices_count, CliNoticesCtx, .ring = s_notices.waiting);
    if (s_notices.focus || (count == 0u))
    {
        return;
    }
    for (unsigned int at = 0u; (at + 1u) < count; at += 1u)
    {
        const CliNotice waiting = *EMBED_CALL(notices_at, CliNoticesCtx, .ring = s_notices.waiting, .at = at);
        (void)EMBED_CALL(notices_listed, CliNoticesCtx, .notice_read = &waiting, .seen = 0);
    }
    const CliNotice last = *EMBED_CALL(notices_at, CliNoticesCtx, .ring = s_notices.waiting, .at = count - 1u);
    // the ring of notices that wait, emptied, with each segment released
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        anularis.seg_release(&(AnularisCfg){.ring = &s_notices.waiting->ring});
    }
    s_notices.focus_waiting = 0u;
    EMBED_CALL(notices_displayed, CliNoticesCtx, .notice_read = &last);
}

static void cli_notice_post_run(const CliNoticesCfg *args)
{
    CliNotice notice;
    if (!EMBED_CALL(notices_built, CliNoticesCtx, .text = args->text, .failed = args->failed, .notice = &notice))
    {
        return;
    }
    char *const copy = EMBED_CALL(notices_text_copy, CliNoticesCtx, .notice_read = &notice);
    const int away = (copy != NULL) && EMBED_CALL(notices_away, CliNoticesCtx, .type = copy + notice.type_at);
    g_platform_guard->buf_release(copy, g_cli_command_line_owner);
    if (away)
    {
        (void)EMBED_CALL(notices_listed, CliNoticesCtx, .notice_read = &notice, .seen = 1);
        return;
    }
    const unsigned long long now = cli_clock_milliseconds();
    if (!s_notices.focus && ((now - s_notices.commanded_ms) <= CLI_NOTICES_ANSWERS_MS))
    {
        EMBED_CALL(notices_displayed, CliNoticesCtx, .notice_read = &notice);
        return;
    }
    s_notices.waiting = EMBED_CALL(notices_ring_taken, CliNoticesCtx, .ring = s_notices.waiting, .at = 1u);
    if (s_notices.waiting == NULL)
    {
        (void)EMBED_CALL(notices_listed, CliNoticesCtx, .notice_read = &notice, .seen = 0);
        return;
    }
    // with the ring of notices that wait full, the oldest of them goes to the list
    if (EMBED_CALL(notices_count, CliNoticesCtx, .ring = s_notices.waiting) == CLI_NOTICES_LISTED)
    {
        const CliNotice oldest = *EMBED_CALL(notices_at, CliNoticesCtx, .ring = s_notices.waiting, .at = 0u);
        (void)EMBED_CALL(notices_listed, CliNoticesCtx, .notice_read = &oldest, .seen = 0);
        anularis.seg_release(&(AnularisCfg){.ring = &s_notices.waiting->ring});
    }
    EMBED_CALL(notices_put, CliNoticesCtx, .ring = s_notices.waiting, .notice_read = &notice);
    if (s_notices.focus)
    {
        s_notices.focus_waiting = EMBED_CALL(notices_count, CliNoticesCtx, .ring = s_notices.waiting);
    }
}

// One cli_notice_post as a job: what the caller asks
typedef struct
{
    const CliNoticesCfg *args;
} CliNoticePostJob;

static void cli_notice_post_job(void *context)
{
    const CliNoticePostJob *const job = context;
    cli_notice_post_run(job->args);
}

void cli_notice_post(const CliNoticesCfg *args)
{
    CliNoticePostJob job = {args};
    cli_job_ring_run(&s_notices_jobs, cli_notice_post_job, &job);
}

static void cli_notices_input_run(void)
{
    s_notices.input_ms = cli_clock_milliseconds();
}

// cli_notices_input as a job, with no context
static void cli_notices_input_job(void *context)
{
    (void)context;
    cli_notices_input_run();
}

void cli_notices_input(void)
{
    cli_job_ring_run(&s_notices_jobs, cli_notices_input_job, NULL);
}

static void cli_notices_pointer_run(void)
{
    const unsigned long long now = cli_clock_milliseconds();
    s_notices.input_ms = now;
    s_notices.commanded_ms = now;
}

// cli_notices_pointer as a job, with no context
static void cli_notices_pointer_job(void *context)
{
    (void)context;
    cli_notices_pointer_run();
}

void cli_notices_pointer(void)
{
    cli_job_ring_run(&s_notices_jobs, cli_notices_pointer_job, NULL);
}

static void cli_notices_key_run(const CliNoticesCfg *args)
{
    const unsigned long long now = cli_clock_milliseconds();
    s_notices.input_ms = now;
    // a key with a modifier, a function key, or any key the editor does not take, gives a command; the rest type
    const char *const key = (args->name != NULL) ? args->name : "";
    const unsigned long long length = cellul.len(&(CatenaFinitaCfg){.src = key, .cap = CLI_LABEL_MAX_LEN});
    const int modified = cellul.starts(&(CatenaFinitaCfg){.src = key, .other = "Ctrl+", .cap = CLI_LABEL_MAX_LEN}) ||
                         cellul.starts(&(CatenaFinitaCfg){.src = key, .other = "Alt+", .cap = CLI_LABEL_MAX_LEN}) ||
                         cellul.starts(&(CatenaFinitaCfg){.src = key, .other = "Meta+", .cap = CLI_LABEL_MAX_LEN}) ||
                         cellul.starts(&(CatenaFinitaCfg){.src = key, .other = "Mod+", .cap = CLI_LABEL_MAX_LEN});
    const int function = (length >= 2ULL) && (key[0] == 'F') &&
                         (EMBED_CALL(cli_text_at_size_classes.end_class, CliTextAtSizeClassesCfg, .text = key,
                                     .at = 1ULL, .size = length, .classes = CLI_TEXT_DIGITS, .set = "") == length);
    if (modified || function || !args->editing)
    {
        s_notices.commanded_ms = now;
    }
}

// One cli_notices_key as a job: what the caller asks
typedef struct
{
    const CliNoticesCfg *args;
} CliNoticesKeyJob;

static void cli_notices_key_job(void *context)
{
    const CliNoticesKeyJob *const job = context;
    cli_notices_key_run(job->args);
}

void cli_notices_key(const CliNoticesCfg *args)
{
    CliNoticesKeyJob job = {args};
    cli_job_ring_run(&s_notices_jobs, cli_notices_key_job, &job);
}

static void cli_notices_break_run(void)
{
    EMBED_CALL(notices_break, CliNoticesCtx, .seen = 0);
}

// cli_notices_break as a job, with no context
static void cli_notices_break_job(void *context)
{
    (void)context;
    cli_notices_break_run();
}

void cli_notices_break(void)
{
    cli_job_ring_run(&s_notices_jobs, cli_notices_break_job, NULL);
}

static void cli_notices_press_run(const CliNoticesCfg *args)
{
    if (args->part == CLI_NOTICES_PRESS_FOCUS)
    {
        cli_notices_focus(&(CliNoticesCfg){.on = 0});
        return;
    }
    const char *const type = (s_notices.displayed != NULL) ? s_notices.displayed_type : NULL;
    if ((args->part == CLI_NOTICES_PRESS_SILENCE) && (type != NULL) &&
        !EMBED_CALL(notices_away, CliNoticesCtx, .type = type))
    {
        char *const away = EMBED_CALL(notices_away_copy, CliNoticesCtx, .seen = 0);
        const unsigned long long had =
            (away != NULL) ? cellul.len(&(CatenaFinitaCfg){.src = away, .cap = CLI_POOL_BYTES}) : 0ULL;
        const unsigned long long length = cellul.len(&(CatenaFinitaCfg){.src = type, .cap = CLI_POOL_BYTES});
        char *const joined = g_platform_guard->temporary_buf_alloc(had + length + 2ULL, g_cli_command_line_owner);
        if (joined != NULL)
        {
            VerbaLinea line = {joined, had + length + 2ULL, 0ULL};
            mmgr_line_put(&line, (away != NULL) ? away : "");
            mmgr_line_put(&line, (had != 0ULL) ? "\n" : "");
            mmgr_line_put(&line, type);
            (void)mmgr_line_finish(&line);
            EMBED_CALL(notices_away_set, CliNoticesCtx, .owned = joined);
        }
        g_platform_guard->buf_release(joined, g_cli_command_line_owner);
        g_platform_guard->buf_release(away, g_cli_command_line_owner);
    }
    if ((args->part == CLI_NOTICES_PRESS_NOTICE) || (args->part == CLI_NOTICES_PRESS_SILENCE))
    {
        EMBED_CALL(notices_hidden, CliNoticesCtx, .seen = 0);
    }
}

// One cli_notices_press as a job: what the caller asks
typedef struct
{
    const CliNoticesCfg *args;
} CliNoticesPressJob;

static void cli_notices_press_job(void *context)
{
    const CliNoticesPressJob *const job = context;
    cli_notices_press_run(job->args);
}

void cli_notices_press(const CliNoticesCfg *args)
{
    CliNoticesPressJob job = {args};
    cli_job_ring_run(&s_notices_jobs, cli_notices_press_job, &job);
}

static void cli_notices_focus_run(const CliNoticesCfg *args)
{
    s_notices.focus = args->on;
    s_notices.focus_waiting = args->on ? EMBED_CALL(notices_count, CliNoticesCtx, .ring = s_notices.waiting) : 0u;
    if (!args->on)
    {
        EMBED_CALL(notices_break, CliNoticesCtx, .seen = 0);
    }
}

// One cli_notices_focus as a job: what the caller asks
typedef struct
{
    const CliNoticesCfg *args;
} CliNoticesFocusJob;

static void cli_notices_focus_job(void *context)
{
    const CliNoticesFocusJob *const job = context;
    cli_notices_focus_run(job->args);
}

void cli_notices_focus(const CliNoticesCfg *args)
{
    CliNoticesFocusJob job = {args};
    cli_job_ring_run(&s_notices_jobs, cli_notices_focus_job, &job);
}

static char *cli_notices_away_alloc_run(void)
{
    return EMBED_CALL(notices_away_copy, CliNoticesCtx, .seen = 0);
}

// One cli_notices_away_alloc as a job: what the job gives back
typedef struct
{
    char *out;
} CliNoticesAwayAllocJob;

static void cli_notices_away_alloc_job(void *context)
{
    CliNoticesAwayAllocJob *const job = context;
    job->out = cli_notices_away_alloc_run();
}

char *cli_notices_away_alloc(void)
{
    CliNoticesAwayAllocJob job = {NULL};
    cli_job_ring_run(&s_notices_jobs, cli_notices_away_alloc_job, &job);
    return job.out;
}

void cli_notices_away_end(const CliNoticesCfg *args)
{
    g_platform_guard->buf_release(args->away, g_cli_command_line_owner);
}

static void cli_notices_show_again_run(const CliNoticesCfg *args)
{
    char *const away = EMBED_CALL(notices_away_copy, CliNoticesCtx, .seen = 0);
    if ((away == NULL) || !EMBED_CALL(notices_away, CliNoticesCtx, .type = args->type))
    {
        g_platform_guard->buf_release(away, g_cli_command_line_owner);
        return;
    }
    const unsigned long long size = cellul.len(&(CatenaFinitaCfg){.src = away, .cap = CLI_POOL_BYTES});
    const unsigned long long length = cellul.len(&(CatenaFinitaCfg){.src = args->type, .cap = CLI_POOL_BYTES});
    char *const left = g_platform_guard->temporary_buf_alloc(size + 1ULL, g_cli_command_line_owner);
    if (left == NULL)
    {
        g_platform_guard->buf_release(away, g_cli_command_line_owner);
        return;
    }
    VerbaLinea line = {left, size + 1ULL, 0ULL};
    for (unsigned long long at = 0ULL; at < size;)
    {
        const unsigned long long end = EMBED_CALL(cli_text_at_size_classes.to_any, CliTextAtSizeClassesCfg,
                                                  .text = away, .at = at, .size = size, .set = "\n");
        const int same = ((end - at) == length) &&
                         (memor.cmp(&(MemoriaCfg){.src = away + at, .other = args->type, .bytes = length}) == 0);
        if (!same)
        {
            mmgr_line_put(&line, (line.at != 0ULL) ? "\n" : "");
            mmgr_line_put_n(&line, away + at, end - at);
        }
        at = end + 1ULL;
    }
    (void)mmgr_line_finish(&line);
    EMBED_CALL(notices_away_set, CliNoticesCtx, .owned = left);
    g_platform_guard->buf_release(left, g_cli_command_line_owner);
    g_platform_guard->buf_release(away, g_cli_command_line_owner);
}

// One cli_notices_show_again as a job: what the caller asks
typedef struct
{
    const CliNoticesCfg *args;
} CliNoticesShowAgainJob;

static void cli_notices_show_again_job(void *context)
{
    const CliNoticesShowAgainJob *const job = context;
    cli_notices_show_again_run(job->args);
}

void cli_notices_show_again(const CliNoticesCfg *args)
{
    CliNoticesShowAgainJob job = {args};
    cli_job_ring_run(&s_notices_jobs, cli_notices_show_again_job, &job);
}

static int cli_notices_step_run(void)
{
    const unsigned long long now = cli_clock_milliseconds();
    int did = 0;
    if ((s_notices.displayed != NULL) && (now >= s_notices.displayed_until_ms))
    {
        EMBED_CALL(notices_hidden, CliNoticesCtx, .seen = 0);
        did = 1;
    }
    if (!s_notices.focus && (EMBED_CALL(notices_count, CliNoticesCtx, .ring = s_notices.waiting) != 0u) &&
        ((now - s_notices.input_ms) >= CLI_NOTICES_REST_MS))
    {
        EMBED_CALL(notices_break, CliNoticesCtx, .seen = 0);
        did = 1;
    }
    return did;
}

// One cli_notices_step as a job: what the job gives back
typedef struct
{
    int out;
} CliNoticesStepJob;

static void cli_notices_step_job(void *context)
{
    CliNoticesStepJob *const job = context;
    job->out = cli_notices_step_run();
}

int cli_notices_step(void)
{
    CliNoticesStepJob job = {0};
    cli_job_ring_run(&s_notices_jobs, cli_notices_step_job, &job);
    return job.out;
}

static unsigned long long cli_notices_due_ms_run(void)
{
    const unsigned long long displayed = (s_notices.displayed != NULL) ? s_notices.displayed_until_ms : 0ULL;
    const unsigned long long rest =
        (!s_notices.focus && (EMBED_CALL(notices_count, CliNoticesCtx, .ring = s_notices.waiting) != 0u))
            ? (s_notices.input_ms + CLI_NOTICES_REST_MS)
            : 0ULL;
    if ((displayed == 0ULL) || ((rest != 0ULL) && (rest < displayed)))
    {
        return rest;
    }
    return displayed;
}

// One cli_notices_due_ms as a job: what the job gives back
typedef struct
{
    unsigned long long out;
} CliNoticesDueMsJob;

static void cli_notices_due_ms_job(void *context)
{
    CliNoticesDueMsJob *const job = context;
    job->out = cli_notices_due_ms_run();
}

unsigned long long cli_notices_due_ms(void)
{
    CliNoticesDueMsJob job = {0};
    cli_job_ring_run(&s_notices_jobs, cli_notices_due_ms_job, &job);
    return job.out;
}

static void cli_notices_restore_run(const CliNoticesCfg *args)
{
    // the types put away read out of the args->entries' cell into a cell of this call, then into a cell of the notices'
    // own
    const unsigned long long size =
        cli_state_entry_size(&(CliStateEntryCfg){.entries = args->entries, .key = CLI_NOTICES_AWAY_KEY});
    if (size == CLI_STATE_NONE)
    {
        return;
    }
    char *const away_text = g_platform_guard->temporary_buf_alloc(size + 1ULL, g_cli_command_line_owner);
    const CarcerMovableEntry *const away = g_platform_guard->movable_buf_alloc(size + 1ULL, g_cli_command_line_owner);
    if ((away_text == NULL) || (away == NULL) ||
        (cli_state_entry_value(&(CliStateEntryCfg){
             .entries = args->entries, .key = CLI_NOTICES_AWAY_KEY, .out = away_text, .capacity = size + 1ULL}) ==
         NULL))
    {
        g_platform_guard->buf_release(away_text, g_cli_command_line_owner);
        if (away != NULL)
        {
            (void)g_platform_guard->movable_buf_release(away, g_cli_command_line_owner);
        }
        return;
    }
    (void)g_platform_guard->movable_buf_write(
        &(CarcerMovableCfg){.cell = away, .src = away_text, .bytes = size + 1ULL});
    g_platform_guard->buf_release(away_text, g_cli_command_line_owner);
    if (s_notices.away_owned)
    {
        (void)g_platform_guard->movable_buf_release(s_notices.away, g_cli_command_line_owner);
    }
    s_notices.away = away;
    s_notices.away_size = size;
    s_notices.away_read = NULL;
    s_notices.away_owned = 1;
}

// One cli_notices_restore as a job: what the caller asks
typedef struct
{
    const CliNoticesCfg *args;
} CliNoticesRestoreJob;

static void cli_notices_restore_job(void *context)
{
    const CliNoticesRestoreJob *const job = context;
    cli_notices_restore_run(job->args);
}

void cli_notices_restore(const CliNoticesCfg *args)
{
    CliNoticesRestoreJob job = {args};
    cli_job_ring_run(&s_notices_jobs, cli_notices_restore_job, &job);
}

static void cli_notices_end_run(void)
{
    CliNoticesRing *const rings[2] = {s_notices.list, s_notices.waiting};
    for (unsigned int ring = 0u; ring < 2u; ring += 1u)
    {
        const unsigned int count = EMBED_CALL(notices_count, CliNoticesCtx, .ring = rings[ring]);
        for (unsigned int at = 0u; at < count; at += 1u)
        {
            (void)g_platform_guard->movable_buf_release(
                EMBED_CALL(notices_at, CliNoticesCtx, .ring = rings[ring], .at = at)->cell, g_cli_command_line_owner);
        }
    }
    if (s_notices.away_owned)
    {
        (void)g_platform_guard->movable_buf_release(s_notices.away, g_cli_command_line_owner);
    }
    s_notices = (CliNotices){0};
}

// cli_notices_end as a job, with no context
static void cli_notices_end_job(void *context)
{
    (void)context;
    cli_notices_end_run();
}

void cli_notices_end(void)
{
    cli_job_ring_run(&s_notices_jobs, cli_notices_end_job, NULL);
}

static int cli_notice_displayed_run(const CliNoticesCfg *args)
{
    if ((s_notices.displayed != NULL) && (args->text_out != NULL))
    {
        memor.cpy(&(MemoriaCfg){.dst = args->text_out, .src = s_notices.displayed_text, .bytes = CLI_PATH_MAX_LEN});
    }
    return s_notices.displayed != NULL;
}

// One cli_notice_displayed as a job: what the caller asks, and what the job gives back
typedef struct
{
    const CliNoticesCfg *args;
    int out;
} CliNoticeDisplayedJob;

static void cli_notice_displayed_job(void *context)
{
    CliNoticeDisplayedJob *const job = context;
    job->out = cli_notice_displayed_run(job->args);
}

int cli_notice_displayed(const CliNoticesCfg *args)
{
    CliNoticeDisplayedJob job = {args, 0};
    cli_job_ring_run(&s_notices_jobs, cli_notice_displayed_job, &job);
    return job.out;
}

static int cli_notice_failed_run(void)
{
    return s_notices.displayed_failed;
}

// One cli_notice_failed as a job: what the job gives back
typedef struct
{
    int out;
} CliNoticeFailedJob;

static void cli_notice_failed_job(void *context)
{
    CliNoticeFailedJob *const job = context;
    job->out = cli_notice_failed_run();
}

int cli_notice_failed(void)
{
    CliNoticeFailedJob job = {0};
    cli_job_ring_run(&s_notices_jobs, cli_notice_failed_job, &job);
    return job.out;
}

static int cli_notices_focused_run(void)
{
    return s_notices.focus;
}

// One cli_notices_focused as a job: what the job gives back
typedef struct
{
    int out;
} CliNoticesFocusedJob;

static void cli_notices_focused_job(void *context)
{
    CliNoticesFocusedJob *const job = context;
    job->out = cli_notices_focused_run();
}

int cli_notices_focused(void)
{
    CliNoticesFocusedJob job = {0};
    cli_job_ring_run(&s_notices_jobs, cli_notices_focused_job, &job);
    return job.out;
}

static unsigned int cli_notices_waiting_run(void)
{
    return s_notices.focus_waiting;
}

// One cli_notices_waiting as a job: what the job gives back
typedef struct
{
    unsigned int out;
} CliNoticesWaitingJob;

static void cli_notices_waiting_job(void *context)
{
    CliNoticesWaitingJob *const job = context;
    job->out = cli_notices_waiting_run();
}

unsigned int cli_notices_waiting(void)
{
    CliNoticesWaitingJob job = {0};
    cli_job_ring_run(&s_notices_jobs, cli_notices_waiting_job, &job);
    return job.out;
}
