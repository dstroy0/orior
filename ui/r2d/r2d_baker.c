// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// r2d_baker.c: the bake of the sheet of the skeleton and the pacer of the window, as jobs on the workers of the job
// ring
#include "r2d_parts.h"
#include "r2d_text.h"
#include "skeleton/skeleton_editor_keys.h"
#include "skeleton/skeleton_editor_tree.h"
#include "skeleton/skeleton_text.h"

// the bit of the setting `Backface culling` in the word `looks`, over the way of an image that no art has
#define R2D_LOOK_CULLED 4u

// whether the baker must stop the bake `run`: the window asked for a later one, or r2d ends
static int r2d_bake_stopped(unsigned long long run)
{
    return EMBED_CALL(embed_atomic_word_table.load, EmbedAtomicWordLoadCfg, .word = &r2d_state()->baked) != run;
}

// the window woken to show the setup pose, which the bake puts before the whole sheet
static void r2d_bake_put(void)
{
    EMBED_CALL(system_table.wake, SystemCfg, .system = r2d_state()->system);
}

// A bake: its count, and the settings `Missing images` and `Backface culling` for it. Then comes the copy of the
// skeleton that r2d keeps, with no cell where the bake reads the text. The window writes them while no bake runs
typedef struct
{
    embed_atomic_word_value run;
    embed_atomic_word_value looks;
    SkeletonTextCopy copy;
} R2dBake;

// The bytes of `args` baked into the sheet of the view. They are the whole text, or the cell of the copy of the
// skeleton. The bake reads the whole path, and the editor reads the sheet at that path
static void r2d_text_baked(const EachTextLengthCfg *args)
{
    // Explicit cast reads the context as the bake that the job gave
    const R2dBake *const bake = (const R2dBake *)args->context;
    const R2d *const r2d = r2d_state();
    EMBED_CALL(r2d_sheets.baked, CliServersSheetsCfg, .root = r2d->root, .path = r2d->path, .text = args->text,
               .size = args->length,
               .skeleton_read = (bake->copy.cell != EMBED_NULL) ? &bake->copy.skeleton : EMBED_NULL, .run = bake->run,
               .stopped = r2d_bake_stopped, .put = r2d_bake_put,
               // the word holds a REDDO2D_MISSING_* under R2D_LOOK_CULLED, and each fits an unsigned int
               .missing = (unsigned int)(bake->looks & (R2D_LOOK_CULLED - 1u)),
               .culled = ((bake->looks & R2D_LOOK_CULLED) != 0u) ? 1u : 0u);
}

static void r2d_bake_ran(void *context)
{
    // Explicit cast reads the context as the bake that the job gave
    const R2dBake *const bake = (const R2dBake *)context;
    if (bake->copy.cell != EMBED_NULL)
    {
        EMBED_CALL(r2d_text_baked, EachTextLengthCfg, .context = context, .text = (const char *)bake->copy.cell,
                   .length = bake->copy.bytes);
        return;
    }
    (void)EMBED_CALL(r2d_text.whole, R2dTextCfg, .key = r2d_state()->view_key, .each = r2d_text_baked,
                     .context = context);
}

static void r2d_bake_woken(void *context)
{
    (void)context;
    EMBED_CALL(system_table.wake, SystemCfg, .system = r2d_state()->system);
}

int r2d_job_ran(void *job)
{
    // Explicit cast reads the job of the ring as the job that the window pushed
    const RingJob *const own = (const RingJob *)job;
    own->run(own->context);
    return 1;
}

// One worker, which runs the jobs in the order of their tickets. Thus a bake ended before the wake of the window
static EmbedTicketRingSlot s_bake_jobs[1u << R2D_JOBS_SHIFT];
static JobWorkers s_bake_workers = JOB_WORKERS_INIT(r2d_job_ran, s_bake_jobs, R2D_JOBS_SHIFT);
static R2dBake s_bake;
static RingJob s_bake_work = {r2d_bake_ran, &s_bake};
static RingJob s_bake_wakes = {r2d_bake_woken, EMBED_NULL};
// the tickets of the last bake and of its wake, and whether the window pushed one
static embed_u32 s_bake_tickets[2];
static int s_bake_pushed;

int r2d_baker_begun(void)
{
    return job_workers_started(&s_bake_workers, 1u) != 0u;
}

void r2d_baker_ended(void)
{
    if (s_bake_pushed)
    {
        job_workers_waited(&s_bake_workers, s_bake_tickets[0]);
        job_workers_waited(&s_bake_workers, s_bake_tickets[1]);
        skeleton_text_copy_ended(&s_bake.copy);
    }
}

// The bake of the last count that the window asked for, pushed where no bake runs and none had that count. The wake at
// the end of a bake brings the frame that pushes the next one
static void r2d_bake_due(const R2d *r2d)
{
    // Explicit cast takes the count of the bakes as a word, which no run of r2d fills
    const embed_atomic_word_value asked = (embed_atomic_word_value)r2d->bakes;
    if ((s_bake_pushed && !ticket_order_done(&s_bake_workers.jobs, s_bake_tickets[0])) || (asked == s_bake.run))
    {
        return;
    }
    // no bake runs, and thus the copy of the last one goes back
    skeleton_text_copy_ended(&s_bake.copy);
    s_bake = (R2dBake){.run = asked, .looks = r2d->looks};
    (void)skeleton_text_copied(r2d->view_key, &s_bake.copy);
    s_bake_tickets[0] = job_workers_push(&s_bake_workers, &s_bake_work);
    s_bake_tickets[1] = job_workers_push(&s_bake_workers, &s_bake_wakes);
    s_bake_pushed = 1;
}

void r2d_art_changed(void)
{
    // the watch has one thread, and so the count has one writer. A count that wraps still changes
    const embed_atomic_word_value count =
        EMBED_CALL(embed_atomic_word_table.load, EmbedAtomicWordLoadCfg, .word = &r2d_state()->art_changed);
    EMBED_CALL(embed_atomic_word_table.store, EmbedAtomicWordStoreCfg, .word = &r2d_state()->art_changed,
               .value = count + 1u);
    EMBED_CALL(system_table.wake, SystemCfg, .system = r2d_state()->system);
}

// The baker asked for the sheet where the serial of the text moved, or a file in the folder of the skeleton changed. A
// change of the settings `Missing images` and `Backface culling` asks for it too. A text and art as the last bake read
// them bake no more (servers_sheets_bake.c)
void r2d_sheet_baked(R2d *r2d)
{
    R2dTextMarks marks;
    const embed_atomic_word_value art =
        EMBED_CALL(embed_atomic_word_table.load, EmbedAtomicWordLoadCfg, .word = &r2d->art_changed);
    const int shows = EMBED_CALL(r2d_skeleton_sheet.setting, R2dSkeletonEditorCfg, .at = R2D_SKELETON_SETTING_MISSING);
    const int culls = EMBED_CALL(r2d_skeleton_sheet.setting, R2dSkeletonEditorCfg, .at = R2D_SKELETON_SETTING_BACKFACE);
    const embed_atomic_word_value looks =
        (shows ? REDDO2D_MISSING_SHOWN : REDDO2D_MISSING_BLACK) | (culls ? R2D_LOOK_CULLED : 0u);
    const int same = looks == r2d->looks;
    if (!r2d_text_marks(r2d->view_key, &marks) ||
        (same && (marks.serial == r2d->baked_serial) && (art == r2d->art_baked)))
    {
        // the bake of a change that came while another bake ran
        r2d_bake_due(r2d);
        return;
    }
    r2d->looks = looks;
    r2d->baked_serial = marks.serial;
    if (art != r2d->art_baked)
    {
        EMBED_CALL(r2d_skeleton_files.refreshed, R2dSkeletonEditorCfg, .key = r2d->view_key);
    }
    r2d->art_baked = art;
    r2d->bakes += 1ULL;
    // Explicit cast takes the count of the bakes as a word, which no run of r2d fills
    EMBED_CALL(embed_atomic_word_table.store, EmbedAtomicWordStoreCfg, .word = &r2d->baked,
               .value = (embed_atomic_word_value)r2d->bakes);
    r2d_bake_due(r2d);
}

// The pacer of r2d: a job on its worker for each wake of the window. While a part moves, an animation plays or a game
// plays, the job waits for the refresh. Else it waits for the next deadline of the chrome. The window pushes the next
// wait at the end of each frame

// the pause of the pacer where the system has no refresh to wait for
#define R2D_PAUSE_MS 16ULL

// A wait of the pacer: its word, R2D_PACER_*, and the generation of the wake that the window read before the push. Then
// come its ticket and whether the window pushed it
typedef struct
{
    embed_atomic_word_value word;
    unsigned int seen;
    embed_u32 ticket;
    int pushed;
} R2dPace;

// the wake that ends a wait for a deadline, where the window gives another one
static Wake s_pace_wake = WAKE_INIT;

static int r2d_pace_ran(void *job)
{
    // Explicit cast reads the job of the ring as the wait that the window pushed
    const R2dPace *const pace = (const R2dPace *)job;
    if (pace->word == R2D_PACER_REFRESH)
    {
        if (system_refresh_wait() == 0)
        {
            platform_paused(R2D_PAUSE_MS);
        }
    }
    else if (EMBED_CALL(wake_internal.wake_wait_seen_for, WakeCtx, .wake = &s_pace_wake, .seen = pace->seen,
                        .milliseconds_u64 = pace->word - R2D_PACER_DELAYED))
    {
        // the window gave another deadline, or r2d ends
        return 1;
    }
    EMBED_CALL(system_table.wake, SystemCfg, .system = r2d_state()->system);
    return 1;
}

// the waits of the pacer, one for each place of its ring, and the place of the last one
static R2dPace s_paces[1u << R2D_JOBS_SHIFT];
static unsigned int s_pace_last;
static EmbedTicketRingSlot s_pace_jobs[1u << R2D_JOBS_SHIFT];
static JobWorkers s_pace_workers = JOB_WORKERS_INIT(r2d_pace_ran, s_pace_jobs, R2D_JOBS_SHIFT);
static int s_pacer_runs;

int r2d_pacer_begun(void)
{
    s_pacer_runs = job_workers_started(&s_pace_workers, 1u) != 0u;
    return s_pacer_runs;
}

void r2d_pacer_ended(void)
{
    EMBED_CALL(wake_internal.wake_all, WakeCtx, .wake = &s_pace_wake);
    if (s_paces[s_pace_last].pushed)
    {
        job_workers_waited(&s_pace_workers, s_paces[s_pace_last].ticket);
    }
}

void r2d_pace_told(const R2dCfg *args)
{
    R2d *const r2d = args->r2d;
    const embed_atomic_word_value next = EMBED_CALL(r2d_chrome_paced, R2dReadCfg, .r2d = args->r2d);
    const R2dPace *const last = &s_paces[s_pace_last];
    const int waits = last->pushed && !ticket_order_done(&s_pace_workers.jobs, last->ticket);
    // with no worker, no job can run. A wait for the same word goes on
    if (!s_pacer_runs || (waits && (next == r2d->paced)))
    {
        return;
    }
    EMBED_CALL(wake_internal.wake_all, WakeCtx, .wake = &s_pace_wake);
    r2d->paced = next;
    if (next == R2D_PACER_STILL)
    {
        return;
    }
    s_pace_last = (s_pace_last + 1u) % (1u << R2D_JOBS_SHIFT);
    R2dPace *const pace = &s_paces[s_pace_last];
    if (pace->pushed)
    {
        // the wait that had this place a lap ago reads it until its end
        job_workers_waited(&s_pace_workers, pace->ticket);
    }
    pace->word = next;
    pace->seen = EMBED_CALL(wake_internal.wake_read, WakeCtx, .wake = &s_pace_wake);
    pace->ticket = job_workers_push(&s_pace_workers, pace);
    pace->pushed = 1;
}
