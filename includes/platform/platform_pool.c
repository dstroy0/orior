// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// platform_pool.c: the memory of a program as the prison site of MMgr. One cellblock lies over a pool of pages that the
// system gives at the process stage. The owner table of the program comes from owners.h as data, and the movable option
// has a mover thread of its own. The block of fixed parts lies beside the pool, and the line of the output stream is
// one of its parts. No part of the block comes from the cells, and so no part makes a hole in the persistent tier
#include "platform_internal.h"

#include "memoria_operor/memoria_operor.h"

// The pool. Its bytes come from the system at the process stage, outside the image of the program, and the record of
// the cellblock lies over them. Minimum security: a release leaves the bytes of a cell as they are
ParsMemoriaeHospes(platform_pool);
LocusCarcerum(platform_site, MMGR_MINIMUM_SECURITY_HOSPES(platform_pool));

// the owners of the program, the table and the pointer of each owner into it
MMGR_OWNERS(PLATFORM_OWNERS)

const MinimumSecurityGuard *const g_platform_guard = &platform_site.platform_pool;

// the guard that exact_types takes its cells through, which that library leaves to the program
const MinimumSecurityGuard *const g_exact_guard = &platform_site.platform_pool;

// the lanes that the storage of the movable option holds turnstiles for, and the rows of touches that it saves
#define PLATFORM_WIDTH_MAX 256u
#define PLATFORM_TOUCH_ROWS 64u

// the storage of the movable option, at an address that the linker settles
ParsMemoriaeInternae(platform_movable,
                     MMGR_MOVABLE_STORAGE_BYTES(PLATFORM_POOL_MOVABLE, PLATFORM_WIDTH_MAX, PLATFORM_TOUCH_ROWS));

// the bytes of the pool, 0 before the process stage
static unsigned long long s_pool_bytes;

// The passes of the threads that a caller lets go. The word opens the pool to a new pass. platform_close
// stores 0 in the word, and then drains the passes before it gives the pages back. A pass that enters after the store
// reads 0 and takes no cell. The turnstiles are zeros at rest
static EmbedTurnstiles s_pool_turnstiles;
static embed_atomic_u32 s_pool_passes_open = EMBED_ATOMIC_INIT(0u);

// The fixed parts of the block, one after the next, each part on a boundary of PLATFORM_PARTS_ALIGN bytes. The line of
// the output stream is the single part
#define PLATFORM_PARTS_ALIGN 64ULL
#define PLATFORM_PARTS_ALIGNED(bytes_)                                                                                 \
    ((((unsigned long long)(bytes_)) + PLATFORM_PARTS_ALIGN - 1ULL) & ~(PLATFORM_PARTS_ALIGN - 1ULL))
#define PLATFORM_LINE_BYTES (64ULL << 10u)
#define PLATFORM_BLOCK_BYTES (PLATFORM_PARTS_ALIGNED(PLATFORM_LINE_BYTES))
EMBED_ALIGN(PLATFORM_PARTS_ALIGN) static char s_block[PLATFORM_BLOCK_BYTES];

// the line of the output stream, over its part of the block
static VerbaLinea s_line_out;

// 1 where the output stream is a terminal, which platform_open asks the system once
static int s_line_out_terminal;

// the clock that badges a take of a cell, the clock of the host
embed_u64 mmgr_carcer_hw_clock_ns(void)
{
    return (embed_u64)embed_clock_ns();
}

// The places that threads hold. A thread takes one on its first call and gives it back as it ends. Thus the places
// in use stay within the live threads. MMgr selects the region of the temporary tier that a take goes to by the place
#define PLATFORM_PLACES_MAX 256u
// the places given so far: a thread with no free place to take gets the count as its place
static embed_atomic_u32 s_places_given = EMBED_ATOMIC_INIT(0u);
// The free places as a stack of indices, each entry the next free place plus one, and 0 at the bottom. The head holds
// the top place plus one in its low half and a count of pushes in its high half. A place taken and put back between a
// read and a swap then does not pass as unchanged
static embed_atomic_u32 s_place_next[PLATFORM_PLACES_MAX];
static embed_atomic_u64 s_place_free = EMBED_ATOMIC_INIT(0u);
// the place of this thread plus one, and 0 before its first call or after its release
static _Thread_local embed_u32 t_place_plus_one;

// a free place taken off the stack: its place plus one, or 0 where the stack is empty
static embed_u32 platform_place_popped(void)
{
    embed_u64 head = EMBED_CALL(embed_atomic_u64_table.load, EmbedAtomicU64LoadCfg, .word = &s_place_free);
    while ((head & 0xffffffffULL) != 0ULL)
    {
        // Explicit cast takes the low half of the head, the top place plus one
        const embed_u32 top = (embed_u32)(head & 0xffffffffULL);
        const embed_u32 next =
            EMBED_CALL(embed_atomic_u32_table.load, EmbedAtomicU32LoadCfg, .word = &s_place_next[top - 1u]);
        const embed_u64 after = (((head >> 32u) + 1ULL) << 32u) | (embed_u64)next;
        if (EMBED_CALL(embed_atomic_u64_table.swap_if, EmbedAtomicU64SwapIfCfg, .word = &s_place_free,
                       .expected = &head, .value = after))
        {
            return top;
        }
    }
    return 0u;
}

embed_u32 embed_thread_place(void)
{
    // the place of the thread that calls: a free place where one waits, else a new count
    if (t_place_plus_one == 0u)
    {
        const embed_u32 popped = platform_place_popped();
        t_place_plus_one = (popped != 0u) ? popped
                                          : (EMBED_CALL(embed_atomic_u32_table.fetch_add, EmbedAtomicU32FetchAddCfg,
                                                        .word = &s_places_given, .value = 1u) +
                                             1u);
    }
    return t_place_plus_one - 1u;
}

void platform_thread_place_released(void)
{
    const embed_u32 plus_one = t_place_plus_one;
    // a thread with no place, or one past the stack's room, leaves nothing
    if ((plus_one == 0u) || (plus_one > PLATFORM_PLACES_MAX))
    {
        return;
    }
    t_place_plus_one = 0u;
    embed_u64 head = EMBED_CALL(embed_atomic_u64_table.load, EmbedAtomicU64LoadCfg, .word = &s_place_free);
    for (;;)
    {
        // Explicit cast takes the low half of the head, the top place plus one
        EMBED_CALL(embed_atomic_u32_table.store, EmbedAtomicU32StoreCfg, .word = &s_place_next[plus_one - 1u],
                   .value = (embed_u32)(head & 0xffffffffULL));
        const embed_u64 after = (((head >> 32u) + 1ULL) << 32u) | (embed_u64)plus_one;
        if (EMBED_CALL(embed_atomic_u64_table.swap_if, EmbedAtomicU64SwapIfCfg, .word = &s_place_free,
                       .expected = &head, .value = after))
        {
            return;
        }
    }
}

// The mover as MMgr gives it to its thread: what it runs and on what. The word `s_mover_wake` moves on each wake, and
// the mover sleeps on it between its readings. `s_mover_ending` asks the mover to end, and `s_mover_ended` says that it
// ended
static void (*s_mover_run)(void *context);
static void *s_mover_context;
static embed_atomic_u32 s_mover_ending = EMBED_ATOMIC_INIT(0u);
static embed_atomic_u32 s_mover_ended = EMBED_ATOMIC_INIT(0u);
static embed_atomic_word s_mover_wake = EMBED_ATOMIC_INIT(0u);

static void platform_mover_woken(void)
{
    (void)EMBED_CALL(embed_atomic_word_table.fetch_add, EmbedAtomicWordFetchAddCfg, .word = &s_mover_wake, .value = 1u);
    EMBED_CALL(embed_word_wake, EmbedWordWakeCfg, .word = &s_mover_wake);
}

// the record of the mover's thread, one for each start of the mover, which ends before the next start
static PlatformThread s_mover_thread;

static void platform_mover_entered(void *context)
{
    (void)context;
    // The mover runs at the level of work, as each thread that passes through the pool does (platform.h)
    s_mover_run(s_mover_context);
    EMBED_ATOMIC_STORE(&s_mover_ended, 1u);
    platform_mover_woken();
    platform_thread_place_released();
}

// the sorts that the mover started, which the readers of the telemetry take
static embed_atomic_u32 s_mover_sorts = EMBED_ATOMIC_INIT(0u);

// the start and the end of a sort of the mover, each start counted
static void platform_mover_moving(embed_bool moving)
{
    if (moving)
    {
        (void)EMBED_ATOMIC_ADD_32(&s_mover_sorts, 1u);
    }
}

unsigned long long platform_pool_sorts(void)
{
    return (unsigned long long)EMBED_ATOMIC_LOAD(&s_mover_sorts);
}

static embed_bool platform_mover_started(void (*run)(void *context), void *context)
{
    s_mover_run = run;
    s_mover_context = context;
    EMBED_ATOMIC_STORE(&s_mover_ending, 0u);
    EMBED_ATOMIC_STORE(&s_mover_ended, 0u);
    s_mover_thread = (PlatformThread){platform_mover_entered, EMBED_NULL};
    const int started = platform_thread_let_go(&s_mover_thread);
    // A thread that did not start leaves no mover to end. A thread that started reads the run, and so the run stays
    if (!started)
    {
        s_mover_run = EMBED_NULL;
    }
    return (embed_bool)started;
}

static embed_bool platform_mover_waited(embed_u32 milliseconds)
{
    if (EMBED_ATOMIC_LOAD(&s_mover_ending) != 0u)
    {
        return EMBED_FALSE;
    }
    const embed_atomic_word_value seen =
        EMBED_CALL(embed_atomic_word_table.load, EmbedAtomicWordLoadCfg, .word = &s_mover_wake);
    (void)EMBED_CALL(embed_word_wait, EmbedWordWaitCfg, .word = &s_mover_wake, .old_value = seen,
                     .nanoseconds = (embed_word)milliseconds * (embed_word)1000000u);
    return (embed_bool)(EMBED_ATOMIC_LOAD(&s_mover_ending) == 0u);
}

// the id of the thread that calls, in the width that MMgr badges a pass with
static embed_word platform_mover_thread_id(void)
{
    return (embed_word)platform_thread_id();
}

// the mover asked to end, woken, and waited for
static void platform_mover_ended(void)
{
    if (s_mover_run == EMBED_NULL)
    {
        return;
    }
    EMBED_ATOMIC_STORE(&s_mover_ending, 1u);
    platform_mover_woken();
    // The mover moves the wake word as it ends. The word's wait compares the word with seen before it sleeps, and so it
    // loses no end that lands first
    for (;;)
    {
        const embed_atomic_word_value seen =
            EMBED_CALL(embed_atomic_word_table.load, EmbedAtomicWordLoadCfg, .word = &s_mover_wake);
        if (EMBED_ATOMIC_LOAD(&s_mover_ended) != 0u)
        {
            break;
        }
        (void)EMBED_CALL(embed_word_wait, EmbedWordWaitCfg, .word = &s_mover_wake, .old_value = seen,
                         .nanoseconds = EMBED_WAIT_INFINITE);
    }
    s_mover_run = EMBED_NULL;
}

static int platform_line_written(void *context, const char *bytes, embed_word size)
{
    (void)context;
    platform_terminal_write(0, bytes, (unsigned long long)size);
    return 1;
}

// The movable option of MMgr given its storage and the mover's thread. A refusal is a mover thread that did not start,
// and the pool then works with no mover. The pool calls this when it opens and after each time that it empties
static void platform_pool_movable_ready(void)
{
    const unsigned int processors = platform_processors();
    (void)g_platform_guard->movable_init(
        &(CarcerMovableInitCfg){.storage = mmgr_pars_storage_platform_movable,
                                .storage_bytes = platform_movable_bytes,
                                .cells = PLATFORM_POOL_MOVABLE,
                                .width = (processors < PLATFORM_WIDTH_MAX) ? processors : PLATFORM_WIDTH_MAX,
                                .rows = PLATFORM_TOUCH_ROWS,
                                .thread_started = platform_mover_started,
                                .thread_id = platform_mover_thread_id,
                                .thread_wait = platform_mover_waited,
                                .thread_yield = platform_thread_yield,
                                .thread_moving = platform_mover_moving});
}

// the run of the mover on the option that the pool gave it already. The pool starts it again after it refuses to
// empty, and after it compacts
static void platform_mover_resumed(void *context)
{
    mmgr_movable_run(context);
}

int platform_pool_emptied(unsigned long long bytes)
{
    // The pool ends the mover first, and so the mover reads no cellblock as the pool empties. The gap reader runs the
    // trims owed, and the test for an idle pool comes after it. Nothing takes a cell between the test and the moment
    // that the pool empties. A request past the pool, or a cell still out, is a refusal, and the mover then starts
    // again
    SeriesCellularum *const record = &platform_site_platform_pool_ctx;
    const int ran = s_mover_run != EMBED_NULL;
    platform_mover_ended();
    (void)g_platform_guard->buf_available();
    const int emptied = (s_pool_bytes != 0ULL) && (bytes <= s_pool_bytes) && mmgr_series_cellularum_idle(record);
    if (emptied)
    {
        mmgr_series_cellularum_emptied(record);
        platform_pool_movable_ready();
    }
    else if (ran)
    {
        (void)platform_mover_started(platform_mover_resumed, record);
    }
    return emptied;
}

const SeriesCellularum *platform_pool_series(void)
{
    return &platform_site_platform_pool_ctx;
}

// the least that an idle span holds in whole pages before its pages go back
#define PLATFORM_IDLE_RELEASED (64ULL << 10u)

// the most idle spans that one release trims. A span past them goes with a later release
#define PLATFORM_IDLE_SPANS 64u

// The record of the idle walk: whether the walk passed the gap between the tiers yet. The gap comes first. Then the
// spans of whole pages that the walk found, for the trim that comes after it
typedef struct
{
    int gap_passed;
    unsigned int spans;
    struct
    {
        void *at;
        unsigned long long bytes;
    } span[PLATFORM_IDLE_SPANS];
} PlatformIdle;

// The span from `from` to `to` cut to the whole pages inside it. Those pages go back where they hold
// PLATFORM_IDLE_RELEASED bytes or more.
//
// The walk runs this with the pool closed, and each thread that asks for a cell waits until the pool opens. Where the
// system trims pages and keeps their bytes, this only notes the span, and the trim comes with the pool open. A discard
// clears the bytes. It must end before the pool opens, since a take can then write in the span
static void platform_idle_pages_released(PlatformIdle *idle, unsigned long long from, unsigned long long to)
{
    // The cut uses the system's page. madvise moves the length up to whole pages of the system. A cut to a smaller
    // page lets madvise clear the bytes after the span, and the live cells of the next tier are there.
    const unsigned long long page = platform_page_bytes();
    const unsigned long long first = (from + page - 1ULL) & ~(page - 1ULL);
    const unsigned long long end = to & ~(page - 1ULL);
    if ((end > first) && ((end - first) >= PLATFORM_IDLE_RELEASED))
    {
#if PLATFORM_PAGES_TRIM
        if (idle->spans < PLATFORM_IDLE_SPANS)
        {
            // Explicit cast takes the first page back as its address
            idle->span[idle->spans].at = (void *)(embed_address)first;
            idle->span[idle->spans].bytes = end - first;
            idle->spans += 1u;
        }
#else
        (void)idle;
        // Explicit cast takes the first page back as its address
        platform_pages_discarded((void *)(embed_address)first, end - first);
#endif
    }
}

// One idle span of the cellblock, its touched pages given back. A take touches the gap between the tiers only up to
// the furthest persistent end and down to the furthest temporary top. The rest of the gap holds pages that no take
// touched, and no working set holds them. Thus the walk gives back only the two touched ends of the gap. Each span
// after the gap goes back whole
static void platform_idle_each(void *context, void *at, embed_word bytes)
{
    PlatformIdle *const idle = (PlatformIdle *)context;
    const SeriesCellularum *const record = &platform_site_platform_pool_ctx;
    // Explicit casts read the bounds of the span and the start of the cellblock as integers for the page arithmetic
    const unsigned long long from = (unsigned long long)(embed_address)at;
    const unsigned long long to = from + (unsigned long long)bytes;
    if (idle->gap_passed)
    {
        platform_idle_pages_released(idle, from, to);
        return;
    }
    idle->gap_passed = 1;
    const unsigned long long base = (unsigned long long)(embed_address)record->base;
    const unsigned long long persistent_reach =
        base + (unsigned long long)mmgr_series_cellularum_persistent_high_water(record);
    const unsigned long long temporary_reach =
        base + s_pool_bytes - (unsigned long long)mmgr_series_cellularum_temporary_high_water(record);
    const unsigned long long low_end = (persistent_reach < to) ? persistent_reach : to;
    const unsigned long long high_from = (temporary_reach > from) ? temporary_reach : from;
    // a build that tracks no marks reads them as 0, and its gap goes back whole
    if (!MMGR_ENABLE_HW_MEM_CAPACITY_CB || (high_from <= low_end))
    {
        platform_idle_pages_released(idle, from, to);
        return;
    }
    platform_idle_pages_released(idle, from, low_end);
    platform_idle_pages_released(idle, high_from, to);
}

void platform_pool_compacted(void)
{
    if (s_pool_bytes == 0ULL)
    {
        return;
    }
    // The mover ends first. A sort beside these moves can finish after the caller gives cells back. The mover then
    // records those holes as holes that no sort can fill, and sorts no more. It starts again with no such record
    SeriesCellularum *const record = &platform_site_platform_pool_ctx;
    const int ran = s_mover_run != EMBED_NULL;
    platform_mover_ended();
    while (mmgr_movable_buf_move(record))
    {
        platform_thread_yield();
    }
    if (ran)
    {
        (void)platform_mover_started(platform_mover_resumed, record);
    }
}

void platform_pool_idle_released(void)
{
    if (s_pool_bytes == 0ULL)
    {
        return;
    }
    PlatformIdle idle;
    idle.gap_passed = 0;
    idle.spans = 0u;
    mmgr_series_cellularum_idle_each(&platform_site_platform_pool_ctx, platform_idle_each, &idle);
#if PLATFORM_PAGES_TRIM
    // The pool is open here, and a take can have a span already. The trim keeps the bytes, and so the take loses none
    for (unsigned int at = 0u; at < idle.spans; at += 1u)
    {
        platform_pages_trimmed(idle.span[at].at, idle.span[at].bytes);
    }
#endif
}

int platform_open(unsigned long long bytes)
{
    if (s_pool_bytes != 0ULL)
    {
        return 1;
    }
    // the persistent tier gets the bytes asked for, and the regions of the temporary tier come off the top beside them
    const unsigned long long asked = ((bytes < PLATFORM_POOL_BYTES_LEAST) ? PLATFORM_POOL_BYTES_LEAST : bytes) +
                                     (unsigned long long)MMGR_CARCER_REGION_AREA;
    // Explicit cast takes the pages that the system gave as the bytes that the cellblock lies on
    embed_u8 *const storage = (embed_u8 *)platform_pages_mapped(asked);
    if ((storage == EMBED_NULL) ||
        !mmgr_series_cellularum_placed(&platform_site_platform_pool_ctx, storage, (embed_word)asked))
    {
        if (storage != EMBED_NULL)
        {
            platform_pages_released(storage, asked);
        }
        return 0;
    }
    s_pool_bytes = asked;
    platform_pool_movable_ready();
    s_line_out = (VerbaLinea){s_block, (embed_word)PLATFORM_LINE_BYTES, 0u, platform_line_written, EMBED_NULL, 0u};
    s_line_out_terminal = platform_terminal_is(0);
    EMBED_CALL(embed_atomic_u32_table.store, EmbedAtomicU32StoreCfg, .word = &s_pool_passes_open, .value = 1u);
    return 1;
}

int platform_pool_pass_entered(PlatformPoolPass *pass)
{
    // Explicit cast carries the address of the record on the thread's stack as the place that the pass enters at
    pass->place = EMBED_CALL(embed_turnstile_enter, EmbedTurnstileEnterCfg, &s_pool_turnstiles,
                             (embed_atomic_uptr_value)(embed_word)pass);
    // The pass reads the word after it enters. A close that stored 0 before this read drains after it, and so it waits
    // for this pass, or this read sees the 0
    if (EMBED_CALL(embed_atomic_u32_table.load, EmbedAtomicU32LoadCfg, .word = &s_pool_passes_open) == 0u)
    {
        EMBED_CALL(embed_turnstile_leave, EmbedTurnstileLeaveCfg, &s_pool_turnstiles, pass->place);
        return 0;
    }
    return 1;
}

void platform_pool_pass_left(const PlatformPoolPass *pass)
{
    EMBED_CALL(embed_turnstile_leave, EmbedTurnstileLeaveCfg, &s_pool_turnstiles, pass->place);
}

// the hooks that platform_close runs, in the order of their calls, and their count
static void (*s_close_hooks[PLATFORM_CLOSE_HOOKS])(void);
static unsigned int s_close_hook_count;

int platform_at_close(void (*hook)(void))
{
    if ((hook == EMBED_NULL) || (s_close_hook_count >= PLATFORM_CLOSE_HOOKS))
    {
        return 0;
    }
    s_close_hooks[s_close_hook_count] = hook;
    s_close_hook_count += 1u;
    return 1;
}

// 1 where a device can still write pages of the pool (platform_pool_pages_kept)
static int s_pages_kept;

void platform_pool_pages_kept(void)
{
    s_pages_kept = 1;
}

void platform_close(void)
{
    if (s_pool_bytes == 0ULL)
    {
        return;
    }
    // the hooks run while the pool and the line are still there, the last one first. A hook that ends the process in
    // its turn finds no hook left to run twice
    while (s_close_hook_count > 0u)
    {
        s_close_hook_count -= 1u;
        s_close_hooks[s_close_hook_count]();
    }
    // no new pass takes a cell after the store, and each pass that holds one ends before the pages go back
    EMBED_CALL(embed_atomic_u32_table.store, EmbedAtomicU32StoreCfg, .word = &s_pool_passes_open, .value = 0u);
    EMBED_CALL(embed_turnstiles_drain, EmbedTurnstilesDrainCfg, &s_pool_turnstiles);
    platform_line_flushed();
    platform_mover_ended();
    // pages that a device can still write stay with the process
    if (s_pages_kept == 0)
    {
        platform_pages_released(platform_site_platform_pool_ctx.base, s_pool_bytes);
    }
    s_pool_bytes = 0ULL;
}

void platform_process_ended(int code)
{
    platform_close();
    platform_process_exited(code);
}

int platform_pool_placed(void)
{
    return s_pool_bytes != 0ULL;
}

VerbaLinea *platform_line_out(void)
{
    return &s_line_out;
}

void platform_line_flushed(void)
{
    if (s_line_out.at != 0u)
    {
        (void)mmgr_line_flush(&s_line_out);
    }
}

void platform_line_out_ended(void)
{
    if (s_line_out_terminal != 0)
    {
        platform_line_flushed();
    }
}

void platform_line_out_every_write(void)
{
    s_line_out_terminal = 1;
}

unsigned long long platform_line_out_put(const char *bytes, unsigned long long length)
{
    // Explicit cast takes a length of bytes in memory, which an embed_word counts
    const embed_word taken = mmgr_line_put_n(&s_line_out, bytes, (embed_word)length);
    platform_line_out_ended();
    return (unsigned long long)taken;
}

// a note on the error stream that the pool did not meet a cell. It names the bytes of the cell, its tier, and the bytes
// of the pool. A program that needs more defines program_pool_bytes
// MMgr tells the port of each give or growth that names an owner other than the cell's. The cell stays taken. The note
// names both owners, and a reader then finds the give in the wrong place
void mmgr_carcer_owner_misnamed(const CellOwner *named, const CellOwner *cell_owner, embed_word bytes)
{
    EMBED_ALIGN(MMGR_ALIGN_BYTES) char text[192];
    VerbaLinea line = mmgr_line_over(text, EMBED_SIZEOF(text));
    mmgr_line_put(&line, "  platform: a cell of ");
    mmgr_line_decimal(&line, bytes, 1u);
    mmgr_line_put(&line, " bytes went back as a cell of ");
    mmgr_line_put(&line, (named != EMBED_NULL) ? named->name : "no owner");
    mmgr_line_put(&line, ", and it counts to ");
    mmgr_line_put(&line, (cell_owner != EMBED_NULL) ? cell_owner->name : "no owner");
    mmgr_line_ch(&line, '\n');
    const embed_word length = mmgr_line_finish(&line);
    platform_terminal_write(1, text, (unsigned long long)length);
}

// A note that the pool refused a cell of `bytes` on `tier` to `owner`. It gives the bytes between the two tiers, which
// tell a full pool from a sunk stack. It also gives the return addresses of the calls that asked
static void platform_cell_refused(unsigned long long bytes, int tier, const CellOwner *owner)
{
    static const char *const s_tier_names[3] = {" bytes on the persistent tier", " bytes on the temporary tier",
                                                " bytes as a movable cell"};
    EMBED_ALIGN(MMGR_ALIGN_BYTES) char text[512];
    VerbaLinea line = mmgr_line_over(text, EMBED_SIZEOF(text));
    mmgr_line_put(&line, "  platform: the pool of ");
    mmgr_line_decimal(&line, s_pool_bytes, 1u);
    mmgr_line_put(&line, " bytes cannot meet a cell of ");
    mmgr_line_decimal(&line, bytes, 1u);
    mmgr_line_put(&line, s_tier_names[((tier >= 0) && (tier <= PLATFORM_TIER_MOVABLE)) ? tier : 0]);
    mmgr_line_put(&line, " for ");
    mmgr_line_put(&line, owner->name);
    mmgr_line_put(&line, ", with ");
    mmgr_line_decimal(&line, g_platform_guard->buf_available(), 1u);
    mmgr_line_put(&line, " bytes between the tiers; a program that needs more defines program_pool_bytes\n");
    mmgr_line_put(&line, "    asked from");
    platform_stack_put(&line);
    mmgr_line_ch(&line, '\n');
    const embed_word length = mmgr_line_finish(&line);
    platform_terminal_write(1, text, (unsigned long long)length);
    // each owner that holds cells now, with the payload bytes of them
    EMBED_ALIGN(MMGR_ALIGN_BYTES) char held[1024];
    VerbaLinea held_line = mmgr_line_over(held, EMBED_SIZEOF(held));
    mmgr_line_put(&held_line, "    held by");
    for (unsigned int place = 0u; place < (unsigned int)platform_place_count; place += 1u)
    {
        const embed_word in_use =
            EMBED_CALL(embed_atomic_usize_table.load, EmbedAtomicUsizeLoadCfg, .word = &mmgr_owner_table[place].in_use);
        if (in_use != 0u)
        {
            mmgr_line_ch(&held_line, ' ');
            mmgr_line_put(&held_line, mmgr_owner_table[place].name);
            mmgr_line_ch(&held_line, '=');
            mmgr_line_decimal(&held_line, in_use, 1u);
        }
    }
    mmgr_line_ch(&held_line, '\n');
    const embed_word held_length = mmgr_line_finish(&held_line);
    platform_terminal_write(1, held, (unsigned long long)held_length);
}

void *platform_cell_taken(unsigned long long bytes, unsigned int place, int ephemeral)
{
    if (place >= (unsigned int)platform_place_count)
    {
        return EMBED_NULL;
    }
    const CellOwner *const owner = &mmgr_owner_table[place];
    void *const cell = ephemeral ? g_platform_guard->temporary_buf_alloc((embed_word)bytes, owner)
                                 : g_platform_guard->persistent_buf_alloc((embed_word)bytes, owner);
    if ((cell == EMBED_NULL) && (bytes != 0ULL))
    {
        platform_cell_refused(bytes, (ephemeral != 0) ? PLATFORM_TIER_TEMPORARY : PLATFORM_TIER_PERSISTENT, owner);
    }
    return cell;
}

void *platform_cell_cleared(unsigned long long count, unsigned long long size, unsigned int place, int ephemeral)
{
    if ((size != 0ULL) && (count > (~0ULL / size)))
    {
        return EMBED_NULL;
    }
    void *const cell = platform_cell_taken(count * size, place, ephemeral);
    if (cell != EMBED_NULL)
    {
        memor.set(&(MemoriaCfg){.dst = cell, .bytes = (embed_word)(count * size), .val = 0u});
    }
    return cell;
}

unsigned long long platform_cell_bytes(unsigned long long bytes)
{
    // the header and the owner word are each one atomic size word, rounded up to the grain of a cell
    const unsigned long long word = (unsigned long long)mmgr_buf_align_up(EMBED_SIZEOF(embed_atomic_word));
    const unsigned long long payload =
        (unsigned long long)mmgr_buf_align_up((embed_word)((bytes != 0ULL) ? bytes : 1ULL));
    return (2ULL * word) + payload;
}

void platform_cell_released(void *cell, unsigned int place)
{
    // platform_close gave the pages back, and every cell went with them. A destructor of a static that runs after
    // main returns gives back nothing
    if ((cell != EMBED_NULL) && (place < (unsigned int)platform_place_count) && (s_pool_bytes != 0ULL))
    {
        g_platform_guard->buf_release(cell, &mmgr_owner_table[place]);
    }
}

// A cell grown in place where it is the newest of its tier, which leaves no hole behind it. A persistent cell keeps its
// address. A temporary cell grows down, and MMgr moves its bytes down with it (mmgr_buf_grow). Thus the bytes are in
// place after the growth either way. Else a new cell takes the bytes, and the old cell goes back
void *platform_cell_grown(void *cell, unsigned long long held, unsigned long long bytes, unsigned int place,
                          int ephemeral)
{
    if ((cell != EMBED_NULL) && (place < (unsigned int)platform_place_count))
    {
        void *const in_place = g_platform_guard->buf_grow(cell, (embed_word)bytes, &mmgr_owner_table[place]);
        if (in_place != EMBED_NULL)
        {
            return in_place;
        }
    }
    void *const grown = platform_cell_taken(bytes, place, ephemeral);
    if (grown == EMBED_NULL)
    {
        return EMBED_NULL;
    }
    if ((cell != EMBED_NULL) && (held != 0ULL))
    {
        memor.cpy(&(MemoriaCfg){.dst = grown, .src = cell, .bytes = (embed_word)((held < bytes) ? held : bytes)});
    }
    platform_cell_released(cell, place);
    return grown;
}

const void *platform_movable_taken(unsigned long long bytes, unsigned int place)
{
    if (place >= (unsigned int)platform_place_count)
    {
        return EMBED_NULL;
    }
    const CellOwner *const owner = &mmgr_owner_table[place];
    const CarcerMovableEntry *const cell = g_platform_guard->movable_buf_alloc((embed_word)bytes, owner);
    if ((cell == EMBED_NULL) && (bytes != 0ULL))
    {
        platform_cell_refused(bytes, PLATFORM_TIER_MOVABLE, owner);
    }
    return cell;
}

int platform_movable_written(const void *cell, unsigned long long offset, const void *from, unsigned long long count)
{
    // Explicit cast reads the handle as the entry of the pool that it is
    return (cell != EMBED_NULL) &&
           g_platform_guard->movable_buf_write(&(CarcerMovableCfg){.cell = (const CarcerMovableEntry *)cell,
                                                                   .offset = (embed_word)offset,
                                                                   .src = from,
                                                                   .bytes = (embed_word)count});
}

int platform_movable_read(const void *cell, unsigned long long offset, void *into, unsigned long long count)
{
    // Explicit cast reads the handle as the entry of the pool that it is
    return (cell != EMBED_NULL) &&
           g_platform_guard->movable_buf_read(&(CarcerMovableCfg){.cell = (const CarcerMovableEntry *)cell,
                                                                  .offset = (embed_word)offset,
                                                                  .dst = into,
                                                                  .bytes = (embed_word)count});
}

int platform_movable_same(const void *cell, unsigned long long offset, const void *bytes, unsigned long long count)
{
    // Explicit cast reads the handle as the entry of the pool that it is
    return (cell != EMBED_NULL) &&
           (g_platform_guard->movable_buf_compare(&(CarcerMovableCfg){.cell = (const CarcerMovableEntry *)cell,
                                                                      .offset = (embed_word)offset,
                                                                      .src = bytes,
                                                                      .bytes = (embed_word)count}) == 0);
}

void platform_movable_released(const void *cell, unsigned int place)
{
    if ((cell != EMBED_NULL) && (place < (unsigned int)platform_place_count) && (s_pool_bytes != 0ULL))
    {
        // Explicit cast reads the handle as the entry of the pool that it is
        (void)g_platform_guard->movable_buf_release((const CarcerMovableEntry *)cell, &mmgr_owner_table[place]);
    }
}

// the bytes that a text begins with. The flush doubles the cell toward its max as the writes come
#define PLATFORM_TEXT_FIRST (4ULL << 10u)

// the movable cell of a movable text, as the guard names it
static const CarcerMovableEntry *platform_text_movable(const PlatformText *text)
{
    // Explicit cast reads the text's handle as the entry of the pool that it is
    return (const CarcerMovableEntry *)text->movable;
}

// The movable cell of a text grown to hold `needed` bytes, doubled toward its max. A new movable cell takes the bytes
// so far, copied over a stage at a time, and the old cell goes back. 1, or 0 where the pool cannot meet the cell or it
// passes the max
static int platform_text_moved(PlatformText *text, unsigned long long needed)
{
    if (needed <= text->capacity)
    {
        return 1;
    }
    unsigned long long capacity = (text->capacity != 0ULL) ? text->capacity : PLATFORM_TEXT_FIRST;
    while (capacity < needed)
    {
        capacity *= 2ULL;
    }
    capacity = (capacity < text->max) ? capacity : text->max;
    if (capacity < needed)
    {
        return 0;
    }
    // The take checks the text's place and reports a refusal, as for any movable cell.
    // Explicit cast reads the new handle as the entry of the pool that it is
    const CarcerMovableEntry *const cell = (const CarcerMovableEntry *)platform_movable_taken(capacity, text->place);
    if (cell == EMBED_NULL)
    {
        return 0;
    }
    const unsigned long long held = (unsigned long long)text->line.flushed;
    int moved = 1;
    for (unsigned long long at = 0ULL; (moved != 0) && (at < held); at += PLATFORM_TEXT_STAGE_BYTES)
    {
        char page[PLATFORM_TEXT_STAGE_BYTES];
        const unsigned long long piece =
            ((held - at) < PLATFORM_TEXT_STAGE_BYTES) ? (held - at) : PLATFORM_TEXT_STAGE_BYTES;
        moved = g_platform_guard->movable_buf_read(&(CarcerMovableCfg){.cell = platform_text_movable(text),
                                                                       .offset = (embed_word)at,
                                                                       .dst = page,
                                                                       .bytes = (embed_word)piece}) &&
                g_platform_guard->movable_buf_write(&(CarcerMovableCfg){
                    .cell = cell, .offset = (embed_word)at, .src = page, .bytes = (embed_word)piece});
    }
    if (moved == 0)
    {
        platform_movable_released(cell, text->place);
        return 0;
    }
    platform_movable_released(text->movable, text->place);
    text->movable = cell;
    text->capacity = capacity;
    return 1;
}

// The flush of a movable text: the stage put into the movable cell after the bytes before it. The cell grows first
// where it is full. 1, or 0 where the pool cannot meet the cell or it passes the max, which fills the line
static int platform_text_staged(void *context, const char *bytes, embed_word size)
{
    PlatformText *const text = (PlatformText *)context;
    const unsigned long long at = (unsigned long long)text->line.flushed;
    return platform_text_moved(text, at + (unsigned long long)size) &&
           g_platform_guard->movable_buf_write(&(CarcerMovableCfg){
               .cell = platform_text_movable(text), .offset = (embed_word)at, .src = bytes, .bytes = size});
}

// The flush of a text as its cell fills. A cell of twice the capacity takes the text so far, and the old cell goes
// back. The line then goes on past the copied text. 1, or 0 where the pool cannot meet the next cell or the
// next cell passes the max, which fills the line
static int platform_text_flushed(void *context, const char *bytes, embed_word size)
{
    PlatformText *const text = (PlatformText *)context;
    (void)bytes;
    const unsigned long long held = (unsigned long long)text->line.flushed + (unsigned long long)size;
    const unsigned long long doubled = text->capacity * 2ULL;
    const unsigned long long capacity = (doubled < text->max) ? doubled : text->max;
    if (capacity <= text->capacity)
    {
        return 0;
    }
    char *const cell = (char *)platform_cell_grown(text->cell, held, capacity, text->place, text->tier);
    if (cell == EMBED_NULL)
    {
        return 0;
    }
    text->cell = cell;
    text->capacity = capacity;
    text->line.out = cell + held;
    text->line.capacity = (embed_word)(capacity - held);
    return 1;
}

// the line of a text over its cell, or over its stage on the movable tier, empty
static void platform_text_lined(PlatformText *text)
{
    if (text->tier == PLATFORM_TIER_MOVABLE)
    {
        text->line = mmgr_line_over(text->stage, EMBED_SIZEOF(text->stage));
        text->line.flush = platform_text_staged;
    }
    else
    {
        text->line = mmgr_line_over(text->cell, (embed_word)text->capacity);
        text->line.flush = platform_text_flushed;
    }
    text->line.context = text;
}

// the copy that the last read of a movable text gave, given back
static void platform_text_unviewed(PlatformText *text)
{
    platform_cell_released(text->view, text->place);
    text->view = EMBED_NULL;
}

void platform_text_begun(PlatformText *text, unsigned long long max, unsigned int place, int tier)
{
    const unsigned long long first = (max < PLATFORM_TEXT_FIRST) ? max : PLATFORM_TEXT_FIRST;
    text->place = place;
    text->tier = tier;
    text->max = max;
    text->movable = EMBED_NULL;
    text->view = EMBED_NULL;
    text->cell = (tier != PLATFORM_TIER_MOVABLE) ? (char *)platform_cell_taken(first, place, tier) : EMBED_NULL;
    text->capacity = (text->cell != EMBED_NULL) ? first : 0ULL;
    platform_text_lined(text);
}

unsigned long long platform_text_size(const PlatformText *text)
{
    // a full line holds its capacity less its terminator
    if (text->line.capacity == 0u)
    {
        return 0ULL;
    }
    const unsigned long long at = (text->line.at < text->line.capacity) ? text->line.at : (text->line.capacity - 1u);
    return (unsigned long long)text->line.flushed + at;
}

const char *platform_text_bytes(PlatformText *text)
{
    (void)mmgr_line_finish(&text->line);
    if (text->tier != PLATFORM_TIER_MOVABLE)
    {
        return (text->cell != EMBED_NULL) ? text->cell : "";
    }
    platform_text_unviewed(text);
    const unsigned long long size = platform_text_size(text);
    const unsigned long long flushed = (unsigned long long)text->line.flushed;
    char *const view = (char *)platform_cell_taken(size + 1ULL, text->place, PLATFORM_TIER_TEMPORARY);
    const int read =
        (view != EMBED_NULL) &&
        ((flushed == 0ULL) ||
         g_platform_guard->movable_buf_read(&(CarcerMovableCfg){
             .cell = platform_text_movable(text), .offset = 0u, .dst = view, .bytes = (embed_word)flushed}));
    if (read == 0)
    {
        platform_cell_released(view, text->place);
        return EMBED_NULL;
    }
    memor.cpy(&(MemoriaCfg){.dst = view + flushed, .src = text->stage, .bytes = (embed_word)(size - flushed)});
    view[size] = '\0';
    text->view = view;
    return view;
}

int platform_text_read(const PlatformText *text, unsigned long long offset, void *into, unsigned long long count)
{
    const unsigned long long size = platform_text_size(text);
    if ((offset > size) || (count > (size - offset)))
    {
        return 0;
    }
    char *const bytes = (char *)into;
    if (text->tier != PLATFORM_TIER_MOVABLE)
    {
        memor.cpy(&(MemoriaCfg){.dst = bytes, .src = text->cell + offset, .bytes = (embed_word)count});
        return 1;
    }
    // the part of the span in the cell, then the part in the stage
    const unsigned long long flushed = (unsigned long long)text->line.flushed;
    const unsigned long long in_cell =
        (offset >= flushed) ? 0ULL : (((flushed - offset) < count) ? (flushed - offset) : count);
    const int read =
        (in_cell == 0ULL) || g_platform_guard->movable_buf_read(&(CarcerMovableCfg){.cell = platform_text_movable(text),
                                                                                    .offset = (embed_word)offset,
                                                                                    .dst = bytes,
                                                                                    .bytes = (embed_word)in_cell});
    if (read == 0)
    {
        return 0;
    }
    const unsigned long long staged = count - in_cell;
    if (staged != 0ULL)
    {
        const unsigned long long from = offset + in_cell - flushed;
        memor.cpy(&(MemoriaCfg){.dst = bytes + in_cell, .src = text->stage + from, .bytes = (embed_word)staged});
    }
    return 1;
}

int platform_text_rewritten(PlatformText *text, unsigned long long offset, const void *from, unsigned long long count)
{
    const unsigned long long size = platform_text_size(text);
    if ((offset > size) || (count > (size - offset)))
    {
        return 0;
    }
    const char *const bytes = (const char *)from;
    platform_text_unviewed(text);
    if (text->tier != PLATFORM_TIER_MOVABLE)
    {
        memor.cpy(&(MemoriaCfg){.dst = text->cell + offset, .src = bytes, .bytes = (embed_word)count});
        return 1;
    }
    // the part of the span in the cell, then the part in the stage
    const unsigned long long flushed = (unsigned long long)text->line.flushed;
    const unsigned long long in_cell =
        (offset >= flushed) ? 0ULL : (((flushed - offset) < count) ? (flushed - offset) : count);
    const int written = (in_cell == 0ULL) ||
                        g_platform_guard->movable_buf_write(&(CarcerMovableCfg){.cell = platform_text_movable(text),
                                                                                .offset = (embed_word)offset,
                                                                                .src = bytes,
                                                                                .bytes = (embed_word)in_cell});
    if (written == 0)
    {
        return 0;
    }
    const unsigned long long staged = count - in_cell;
    if (staged != 0ULL)
    {
        const unsigned long long to = offset + in_cell - flushed;
        memor.cpy(&(MemoriaCfg){.dst = text->stage + to, .src = bytes + in_cell, .bytes = (embed_word)staged});
    }
    return 1;
}

void platform_text_reset(PlatformText *text)
{
    platform_text_unviewed(text);
    platform_text_lined(text);
}

void platform_text_cut(PlatformText *text, unsigned long long size)
{
    const unsigned long long held = platform_text_size(text);
    const unsigned long long retained = (size < held) ? size : held;
    const unsigned long long flushed = (unsigned long long)text->line.flushed;
    if ((text->tier == PLATFORM_TIER_MOVABLE) && (retained >= flushed))
    {
        // the cut is inside the stage, and the bytes before it stay where they are
        platform_text_unviewed(text);
        text->line.at = (embed_word)(retained - flushed);
        return;
    }
    platform_text_reset(text);
    if (text->tier != PLATFORM_TIER_MOVABLE)
    {
        // the cell holds every byte of the text, and the cut is at or below its size
        text->line.at = (embed_word)retained;
        return;
    }
    // the last part of a stage before the cut goes back into the stage, and the cell keeps the bytes before it
    const unsigned long long base = retained - (retained % PLATFORM_TEXT_STAGE_BYTES);
    const int read = (retained == base) ||
                     g_platform_guard->movable_buf_read(&(CarcerMovableCfg){.cell = platform_text_movable(text),
                                                                            .offset = (embed_word)base,
                                                                            .dst = text->stage,
                                                                            .bytes = (embed_word)(retained - base)});
    text->line.flushed = (embed_word)((read != 0) ? base : 0ULL);
    text->line.at = (embed_word)((read != 0) ? (retained - base) : 0ULL);
}

void platform_text_ended(PlatformText *text)
{
    platform_text_unviewed(text);
    platform_movable_released(text->movable, text->place);
    platform_cell_released(text->cell, text->place);
    text->cell = EMBED_NULL;
    text->movable = EMBED_NULL;
    text->capacity = 0ULL;
    text->line = mmgr_line_over(EMBED_NULL, 0u);
}

// the movable cell of a movable array, as the guard names it
static const CarcerMovableEntry *platform_array_movable(const PlatformArray *array)
{
    // Explicit cast reads the array's handle as the entry of the pool that it is
    return (const CarcerMovableEntry *)array->movable;
}

// The movable cell of an array grown to `room` elements. A new movable cell takes the elements so far, copied over a
// page at a time, and the old cell goes back. 1, or 0 where the pool cannot meet the cell
static int platform_array_moved(PlatformArray *array, unsigned long long room)
{
    // The take checks the array's place and reports a refusal, as for any movable cell.
    // Explicit cast reads the new handle as the entry of the pool that it is
    const CarcerMovableEntry *const cell =
        (const CarcerMovableEntry *)platform_movable_taken(room * array->element, array->place);
    if (cell == EMBED_NULL)
    {
        return 0;
    }
    const unsigned long long held = array->count * array->element;
    int moved = 1;
    for (unsigned long long at = 0ULL; (moved != 0) && (at < held); at += PLATFORM_TEXT_STAGE_BYTES)
    {
        char page[PLATFORM_TEXT_STAGE_BYTES];
        const unsigned long long piece =
            ((held - at) < PLATFORM_TEXT_STAGE_BYTES) ? (held - at) : PLATFORM_TEXT_STAGE_BYTES;
        moved = g_platform_guard->movable_buf_read(&(CarcerMovableCfg){.cell = platform_array_movable(array),
                                                                       .offset = (embed_word)at,
                                                                       .dst = page,
                                                                       .bytes = (embed_word)piece}) &&
                g_platform_guard->movable_buf_write(&(CarcerMovableCfg){
                    .cell = cell, .offset = (embed_word)at, .src = page, .bytes = (embed_word)piece});
    }
    if (moved == 0)
    {
        platform_movable_released(cell, array->place);
        return 0;
    }
    platform_movable_released(array->movable, array->place);
    array->movable = cell;
    return 1;
}

// The bytes of a movable array from `at` up to `end` made zero, a page at a time. 1, or 0 where the pool cannot write
// the cell
static int platform_array_movable_cleared(const PlatformArray *array, unsigned long long at, unsigned long long end)
{
    char page[PLATFORM_TEXT_STAGE_BYTES];
    memor.set(&(MemoriaCfg){.dst = page, .bytes = EMBED_SIZEOF(page), .val = 0u});
    int cleared = 1;
    for (unsigned long long from = at; (cleared != 0) && (from < end); from += PLATFORM_TEXT_STAGE_BYTES)
    {
        const unsigned long long piece =
            ((end - from) < PLATFORM_TEXT_STAGE_BYTES) ? (end - from) : PLATFORM_TEXT_STAGE_BYTES;
        cleared = g_platform_guard->movable_buf_write(&(CarcerMovableCfg){.cell = platform_array_movable(array),
                                                                          .offset = (embed_word)from,
                                                                          .src = page,
                                                                          .bytes = (embed_word)piece});
    }
    return cleared;
}

void platform_array_begun(PlatformArray *array, unsigned long long element, unsigned int place, int tier)
{
    array->cell = EMBED_NULL;
    array->movable = EMBED_NULL;
    array->count = 0ULL;
    array->room = 0ULL;
    array->element = element;
    array->place = place;
    array->tier = tier;
}

int platform_array_counted(PlatformArray *array, unsigned long long count)
{
    const int movable = (array->tier == PLATFORM_TIER_MOVABLE);
    if (count > array->room)
    {
        unsigned long long room = (array->room == 0ULL) ? 8ULL : array->room;
        while (room < count)
        {
            room *= 2ULL;
        }
        if (movable)
        {
            if (!platform_array_moved(array, room))
            {
                return 0;
            }
        }
        else
        {
            void *const grown = platform_cell_grown(array->cell, array->count * array->element, room * array->element,
                                                    array->place, array->tier);
            if (grown == EMBED_NULL)
            {
                return 0;
            }
            array->cell = grown;
        }
        array->room = room;
    }
    if (count > array->count)
    {
        const unsigned long long from = array->count * array->element;
        const unsigned long long to = count * array->element;
        if (movable)
        {
            if (!platform_array_movable_cleared(array, from, to))
            {
                return 0;
            }
        }
        else
        {
            // Explicit cast reads the cell as its bytes, from the first new element on
            memor.set(&(MemoriaCfg){.dst = (char *)array->cell + from, .bytes = (embed_word)(to - from), .val = 0u});
        }
    }
    array->count = count;
    return 1;
}

int platform_array_appended(PlatformArray *array, const void *value)
{
    const unsigned long long at = array->count;
    return platform_array_counted(array, at + 1ULL) && platform_array_written(array, at, value);
}

void *platform_array_at(const PlatformArray *array, unsigned long long at)
{
    // Explicit cast reads the cell as its bytes, at the element
    return ((at < array->count) && (array->cell != EMBED_NULL)) ? (void *)((char *)array->cell + (at * array->element))
                                                                : EMBED_NULL;
}

int platform_array_read(const PlatformArray *array, unsigned long long at, void *into)
{
    if (at >= array->count)
    {
        return 0;
    }
    if (array->tier == PLATFORM_TIER_MOVABLE)
    {
        return g_platform_guard->movable_buf_read(&(CarcerMovableCfg){.cell = platform_array_movable(array),
                                                                      .offset = (embed_word)(at * array->element),
                                                                      .dst = into,
                                                                      .bytes = (embed_word)array->element});
    }
    // Explicit cast reads the cell as its bytes, at the element
    memor.cpy(&(MemoriaCfg){
        .dst = into, .src = (const char *)array->cell + (at * array->element), .bytes = (embed_word)array->element});
    return 1;
}

int platform_array_written(PlatformArray *array, unsigned long long at, const void *from)
{
    if (at >= array->count)
    {
        return 0;
    }
    if (array->tier == PLATFORM_TIER_MOVABLE)
    {
        return g_platform_guard->movable_buf_write(&(CarcerMovableCfg){.cell = platform_array_movable(array),
                                                                       .offset = (embed_word)(at * array->element),
                                                                       .src = from,
                                                                       .bytes = (embed_word)array->element});
    }
    // Explicit cast reads the cell as its bytes, at the element
    memor.cpy(&(MemoriaCfg){
        .dst = (char *)array->cell + (at * array->element), .src = from, .bytes = (embed_word)array->element});
    return 1;
}

void platform_array_ended(PlatformArray *array)
{
    platform_cell_released(array->cell, array->place);
    platform_movable_released(array->movable, array->place);
    array->cell = EMBED_NULL;
    array->movable = EMBED_NULL;
    array->count = 0ULL;
    array->room = 0ULL;
}

unsigned long long platform_clock_ns(void)
{
    return (unsigned long long)embed_clock_ns();
}

const void *platform_sorted_found(const void *key, const void *base, embed_word count, embed_word size,
                                  int (*order)(const void *key, const void *element))
{
    // the elements from `low` to below `high` hold the key where any element does
    embed_word low = 0u;
    embed_word high = count;
    while (low < high)
    {
        const embed_word middle = low + ((high - low) / 2u);
        // Explicit cast reads the base as its bytes, to step to the element at the middle
        const void *const element = (const unsigned char *)base + (middle * size);
        const int answer = order(key, element);
        if (answer == 0)
        {
            return element;
        }
        if (answer < 0)
        {
            high = middle;
        }
        else
        {
            low = middle + 1u;
        }
    }
    return EMBED_NULL;
}
