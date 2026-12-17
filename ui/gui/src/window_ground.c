// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// window_ground.c: the paint of the window's grounds on a thread of their own. A paint draws a ground's lattice into
// its next raster, while the window draws its frames from the raster that shows. The window's thread then shows the
// next raster in place of the other.
//
// A paint waits in a table of a record for each ground, at WINDOW_GROUNDS. Only a job of the grounds' ring reads and
// writes the table. One worker thread takes the paints in the order of the table, as scripts_panels.c takes its
// presses. It wakes the window at the end of each paint
#include "../../cli/src/command_line/job_ring.h"
#include "window_internal.h"

// the grounds that paint: the window's own, Preferences' and the dialog's
#define WINDOW_GROUNDS 3u

// what a paint's record holds: no paint, a paint that waits, a paint that runs, and a paint that ended
#define WINDOW_GROUND_NONE 0u
#define WINDOW_GROUND_ASKED 1u
#define WINDOW_GROUND_PAINTING 2u
#define WINDOW_GROUND_PAINTED 3u

// One paint: its ground, and the moment on the ground's clock and the deep color that it draws at. Then the moment that
// it gives for the next draw, and the stage of the paint
typedef struct
{
    GuiBackground *ground;
    unsigned long long elapsed_ms;
    GuiColor deep;
    unsigned long long next_draw_ms;
    unsigned int stage;
} WindowGroundPaint;

// The paints, and 1 once a paint started the worker. Only a job of the ring reads and writes them. The worker waits on
// the first wake while no paint waits. The window waits on the second while it settles a paint that runs
static WindowGroundPaint s_ground_paints[WINDOW_GROUNDS];
static int s_ground_started;
static CliJobRing s_ground_jobs = CLI_JOB_RING_INIT(s_ground_jobs);
static CliWake s_ground_asked = CLI_WAKE_INIT;
static CliWake s_ground_painted = CLI_WAKE_INIT;
static CliThread s_ground_worker;

// One call of the paints as a job: the paint that goes in or comes out, the result, and 1 where the call starts the
// worker
typedef struct
{
    WindowGroundPaint paint;
    unsigned int result;
    int start;
} WindowGroundJob;

// the record of the ground `ground`, or NULL where the table has none
static WindowGroundPaint *window_ground_record(const GuiBackground *ground)
{
    for (unsigned int at = 0u; at < WINDOW_GROUNDS; at += 1u)
    {
        if (s_ground_paints[at].ground == ground)
        {
            return &s_ground_paints[at];
        }
    }
    return NULL;
}

// The job of an ask: the paint put in the record of its ground, or in a free record. The result is 1, or 0 where the
// table has no free record
static void window_ground_asked_job(void *context)
{
    WindowGroundJob *const job = context;
    WindowGroundPaint *record = window_ground_record(job->paint.ground);
    record = (record != NULL) ? record : window_ground_record(NULL);
    job->result = (record != NULL) && (record->stage == WINDOW_GROUND_NONE);
    if (job->result != 0u)
    {
        *record = job->paint;
        record->stage = WINDOW_GROUND_ASKED;
        job->start = !s_ground_started;
        s_ground_started = 1;
    }
}

// the job of a take: the first paint that waits copied out, and its record marked as one that runs. The result is 1,
// or 0 where none waits
static void window_ground_taken_job(void *context)
{
    WindowGroundJob *const job = context;
    job->result = 0u;
    for (unsigned int at = 0u; at < WINDOW_GROUNDS; at += 1u)
    {
        if (s_ground_paints[at].stage == WINDOW_GROUND_ASKED)
        {
            s_ground_paints[at].stage = WINDOW_GROUND_PAINTING;
            job->paint = s_ground_paints[at];
            job->result = 1u;
            return;
        }
    }
}

// the job of a paint's end: its record marked as one that ended, with the moment of the next draw
static void window_ground_ended_job(void *context)
{
    const WindowGroundJob *const job = context;
    WindowGroundPaint *const record = window_ground_record(job->paint.ground);
    if (record != NULL)
    {
        record->next_draw_ms = job->paint.next_draw_ms;
        record->stage = WINDOW_GROUND_PAINTED;
    }
}

// The job of a show: the paint of the ground that ended copied out, and its record free. The result is 1, or 0 where
// its paint did not end
static void window_ground_shown_job(void *context)
{
    WindowGroundJob *const job = context;
    WindowGroundPaint *const record = window_ground_record(job->paint.ground);
    job->result = (record != NULL) && (record->stage == WINDOW_GROUND_PAINTED);
    if (job->result != 0u)
    {
        job->paint = *record;
        *record = (WindowGroundPaint){NULL, 0ULL, 0u, 0ULL, WINDOW_GROUND_NONE};
    }
}

// The job of a settle: the record of the ground free where its paint waits or ended. The result is 1, or 0 where its
// paint runs
static void window_ground_settled_job(void *context)
{
    WindowGroundJob *const job = context;
    WindowGroundPaint *const record = window_ground_record(job->paint.ground);
    job->result = (record == NULL) || (record->stage != WINDOW_GROUND_PAINTING);
    if ((record != NULL) && (job->result != 0u))
    {
        *record = (WindowGroundPaint){NULL, 0ULL, 0u, 0ULL, WINDOW_GROUND_NONE};
    }
}

// the job of a start that the system refused: the claim given back for the next paint
static void window_ground_unstarted_job(void *context)
{
    (void)context;
    s_ground_started = 0;
}

// The worker: each paint taken in the order of the table, and a wait while no paint waits. Each paint wakes the window
// and a settle that waits for it as it ends. A paint takes nothing from the pool
static void window_ground_work(void *context)
{
    (void)context;
    for (;;)
    {
        const unsigned int seen = EMBED_CALL(cli_wake_internal.wake_read, CliWakeCtx, .wake = &s_ground_asked);
        WindowGroundJob job = {{NULL, 0ULL, 0u, 0ULL, WINDOW_GROUND_NONE}, 0u, 0};
        cli_job_ring_run(&s_ground_jobs, window_ground_taken_job, &job);
        if (job.result == 0u)
        {
            EMBED_CALL(cli_wake_internal.wake_wait_seen, CliWakeCtx, .wake = &s_ground_asked, .seen = seen);
            continue;
        }
        job.paint.next_draw_ms =
            EMBED_CALL(gui_background_paint_table.paint, GuiBackgroundPaintCfg, .background_fill = job.paint.ground,
                       .elapsed_ms = job.paint.elapsed_ms, .deep = job.paint.deep);
        cli_job_ring_run(&s_ground_jobs, window_ground_ended_job, &job);
        EMBED_CALL(cli_wake_internal.wake_all, CliWakeCtx, .wake = &s_ground_painted);
        if (g_window_woken != NULL)
        {
            g_window_woken();
        }
    }
}

int window_ground_tick(const GuiWindowCtx *args)
{
    GuiBackground *const ground = args->ground;
    const unsigned long long now_ms = cli_clock_milliseconds();
    if (ground->next.pixels == NULL)
    {
        return EMBED_CALL(gui_background_raster.tick, GuiBackgroundRasterCfg, .now_ms = now_ms,
                          .background_fill = ground, .palette = args->window_read->palette);
    }
    if (!EMBED_CALL(gui_background_clock.due, GuiBackgroundClockCfg, .background_fill = ground, .now_ms = now_ms))
    {
        return 0;
    }
    WindowGroundJob job = {{ground, 0ULL, 0u, 0ULL, WINDOW_GROUND_NONE}, 0u, 0};
    job.paint.elapsed_ms =
        EMBED_CALL(gui_background_clock.elapsed_ms, GuiBackgroundClockCfg, .background_fill = ground, .now_ms = now_ms);
    job.paint.deep = args->window_read->palette->deep;
    cli_job_ring_run(&s_ground_jobs, window_ground_asked_job, &job);
    if (job.result == 0u)
    {
        return 0;
    }
    ground->painting = 1;
    if (job.start)
    {
        s_ground_worker = (CliThread){window_ground_work, NULL, 0u};
        if (!EMBED_CALL(cli_thread_internal.thread_start, CliThreadCtx, .thread = &s_ground_worker))
        {
            // with no worker the paint runs here, on the window's thread, as the ground drew before
            cli_job_ring_run(&s_ground_jobs, window_ground_unstarted_job, NULL);
            cli_job_ring_run(&s_ground_jobs, window_ground_settled_job, &job);
            EMBED_CALL(gui_background_paint_table.shown, GuiBackgroundPaintCfg, .background_fill = ground,
                       .next_draw_ms = EMBED_CALL(gui_background_paint_table.paint, GuiBackgroundPaintCfg,
                                                  .background_fill = ground, .elapsed_ms = job.paint.elapsed_ms,
                                                  .deep = job.paint.deep));
            return 1;
        }
    }
    EMBED_CALL(cli_wake_internal.wake_all, CliWakeCtx, .wake = &s_ground_asked);
    return 0;
}

// The paint of `ground` shown where it ended. The result is 1 where it showed
static int window_ground_shown(GuiBackground *ground)
{
    if (!ground->painting)
    {
        return 0;
    }
    WindowGroundJob job = {{ground, 0ULL, 0u, 0ULL, WINDOW_GROUND_NONE}, 0u, 0};
    cli_job_ring_run(&s_ground_jobs, window_ground_shown_job, &job);
    if (job.result == 0u)
    {
        return 0;
    }
    EMBED_CALL(gui_background_paint_table.shown, GuiBackgroundPaintCfg, .background_fill = ground,
               .next_draw_ms = job.paint.next_draw_ms);
    return 1;
}

void window_ground_step(const GuiWindowCtx *args)
{
    GuiWindow *const window = args->window;
    window->pending = window_ground_shown(&window->background_fill) || window->pending;
    window->preferences_pending = window_ground_shown(&window->preferences_ground) || window->preferences_pending;
    window->dialog_pending = window_ground_shown(&window->dialog_ground) || window->dialog_pending;
}

void window_ground_settled(const GuiWindowCtx *args)
{
    GuiBackground *const ground = args->ground;
    if (!ground->painting)
    {
        return;
    }
    for (;;)
    {
        const unsigned int seen = EMBED_CALL(cli_wake_internal.wake_read, CliWakeCtx, .wake = &s_ground_painted);
        WindowGroundJob job = {{ground, 0ULL, 0u, 0ULL, WINDOW_GROUND_NONE}, 0u, 0};
        cli_job_ring_run(&s_ground_jobs, window_ground_settled_job, &job);
        if (job.result != 0u)
        {
            break;
        }
        EMBED_CALL(cli_wake_internal.wake_wait_seen, CliWakeCtx, .wake = &s_ground_painted, .seen = seen);
    }
    // the paint's drawing is not shown: the caller lays the ground out again or lets it go
    ground->painting = 0;
}
