// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// thread.c: the view's thread, and what joins it to the window's. The system's thread writes the events' two rings and
// reads the orders' ring. The view's thread reads the first and writes the second.
//
// A raster ordered to show stays untouched until its event comes back, one at a time on each surface. That paces the
// frames by the system's own pace of display. A thread that finds nothing to do tests its rings again after it reads
// the wake's generation, and sleeps on that generation. Thus a write after the test ends the sleep.
#include "thread.h"

#include "../../cli/src/command_line/cli_internal.h"
#include "../../cli/src/command_line/command_line.h"
#include "../../../includes/job_ring/job_ring.h"
#include "../../cli/src/command_line/rings.h"
#include "../../../includes/messages/messages.h"
#include "../../../includes/window/system.h"
#include "window.h"

EMBED_STATIC_ASSERT(sizeof(CliViewEvent) <= CLI_VIEW_EVENT_SEGMENT,
                    "a CliViewEvent fits one segment of the event ring");
EMBED_STATIC_ASSERT(sizeof(CliViewOrder) <= CLI_VIEW_ORDER_SEGMENT,
                    "a CliViewOrder fits one segment of the order ring");

// A surface's maps on their way over. The view's thread pushes a map on the ticket ring each frame, and the system's
// thread pops them off in order. Its entries are a run of the view's part of the rings block. Then the stamp of the
// granted map that the view did not push yet. Also the next ticket that the view's thread takes, and the next that the
// system's thread pops. Last, the buffers that a ticket's map goes in, one an entry, and the map that the system's
// thread keeps, the last it popped
typedef struct
{
    EmbedTicketRing ring;
    embed_word granted;
    embed_u32 ticket;
    embed_u32 taken;
    CliViewHits *buffer;
    CliViewHits *retained;
} CliViewHitsTransfer;

// A surface's resize as the system's thread last wrote it: its newest size, the scale and the milliseconds of one
// refresh. Then whether a size waits that the view's thread did not take, and whether that size begins a resize. Also
// whether the resize goes on after the last size. Only a job of the ring of the resizes reads and writes the record
typedef struct
{
    unsigned int width;
    unsigned int height;
    int scale;
    unsigned int frame_ms;
    int waiting;
    int fresh;
    int sizing;
} CliViewResize;

// the ring of the jobs that read and write the resize of each surface
static CliJobRing s_view_resizes_jobs = CLI_JOB_RING_INIT(s_view_resizes_jobs);

// the resize of each surface, written by the system's thread and taken by the view's thread
static CliViewResize s_view_resizes[CLI_VIEW_SURFACES];

// A hand as last ordered onto its surface: whether its picture had a bake at any time. Also the shape, the scale and
// the fill of the bake, the place and the picture's size, and whether it shows. Last, whether a picture is on its way
// to the system's thread
typedef struct
{
    int baked;
    unsigned int shape;
    int scale;
    GuiColor fill;
    GuiRect part;
    int shown;
    int taking;
} ViewHandSent;

// The view: its window, and the rings and the maps, in one cell. Also what wakes each thread, whether the thread must
// end, and whether it runs. Then the awaited show of a raster on each surface, and the framebuffer that holds a whole
// ordered frame. Also when the last showed, and the monitor's refresh. Then when the tick that the window wants is due,
// and whether the order to open Preferences' window went out. Last, whether the main window's frame has its place, and
// the icons
typedef struct
{
    GuiWindow window;
    mmgr_ring event_ring;
    mmgr_ring event_bytes_ring;
    mmgr_ring order_ring;
    EmbedTurnstiles hits_turnstiles;
    CliViewHitsTransfer hits[CLI_VIEW_SURFACES];
    CliViewResize resizes_taken[CLI_VIEW_SURFACES];
    embed_u8 *cell;
    CliWake wake;
    CliThread thread;
    CliViewWoken woken;
    void *context;
    EMBED_ALIGN(64) embed_atomic_u32 ending;
    EMBED_ALIGN(64) embed_atomic_u32 running;
    // 1 while a move of the pointer waits in the event ring for a pass to take it. The system's thread sets it, and
    // the view's thread clears it as a pass begins
    EMBED_ALIGN(64) embed_atomic_u32 move_waiting;
    // The count of the wakes that want a pass at once. These are the events other than a move of the pointer and the
    // wakes from a module's thread. Other threads add to it, and the view's thread reads it
    EMBED_ALIGN(64) embed_atomic_u32 prompt_wakes;
    // prompt_wakes as the last pass began, and when that pass began
    embed_u32 prompt_taken;
    unsigned long long pass_ms;
    CliWake ended;
    int presenting_main;
    int presenting_preferences;
    int presenting_dialog;
    int dialog_opened;
    int presenting_floated;
    int floated_opened;
    int frame_ordered;
    // a frame of the changes alone, ordered to show on the raster on the screen, which flips nothing as it shows
    int damage_ordered;
    unsigned long long presented_ms;
    unsigned int frame_ms;
    unsigned long long tick_at_ms;
    int preferences_opened;
    int close_ordered;
    int icons_ordered;
    GuiRaster icon_small;
    GuiRaster icon_large;
    // The hand's pointer as last ordered onto its surface: the record its picture came from, and the surface its place
    // is in. Also the place and the picture's size, its shape, and the bake of the picture. Then whether it shows, and
    // whether a picture is on its way to the system's thread. The call does not bake a picture on its way again until
    // the system copied it
    const GuiPointer *pointer_record;
    unsigned int pointer_surface;
    GuiRect pointer_part;
    unsigned int pointer_shape;
    unsigned int pointer_bakes;
    int pointer_shown;
    int pointer_taking;
    // Each hand as last ordered onto its surface, with the window's hands counted from 1. It holds its shape, and the
    // scale and the fill of its picture's bake. Also the place, whether it shows, and whether a picture is on its way
    ViewHandSent hand_sent[1u + GUI_WINDOW_HANDS];
    // the mouse's raw input and the pointer's lock as last ordered of the system. Then the system's decorations as
    // last ordered, none as the system opens the window
    int raw_ordered;
    int lock_ordered;
    int title_ordered;
    // the moves to the next monitor ordered of the system, and each minimize that a command asked for, as ordered
    unsigned int displays_ordered;
    unsigned int minimized_ordered;
} CliView;

static CliView s_view;

// The frames' telemetry since its last line, on the view's thread alone. It holds the whole frames drawn, the
// microseconds that each draw took and the max of them. Also the microseconds from a frame's order to its show, and the
// max of them. Last, the passes of the view's loop that a moving part paced.
//
// Then the microseconds that the events took, and the max of one pass's events. Also the max microseconds between two
// frames on the screen, with a gap of VIEW_GAP_IDLE_US or more left out as a rest. Then the passes of the view's loop,
// and the passes that waited for the refresh because a move of the pointer woke them. Then the microseconds of all
// passes from the tick to the frame, and of the deadlines' scan. Last, the timed waits that each of the window's
// deadlines set
typedef struct
{
    unsigned long long woken_by[GUI_WINDOW_WAKES];
    unsigned long long frames;
    unsigned long long moving_passes;
    unsigned long long passes;
    unsigned long long paced_passes;
    unsigned long long frame_part_us;
    unsigned long long after_us;
    unsigned long long draw_us;
    unsigned long long draw_max_us;
    unsigned long long displayed_us;
    unsigned long long displayed_max_us;
    unsigned long long ordered_at_us;
    unsigned long long line_at_us;
    unsigned long long events_us;
    unsigned long long events_max_us;
    unsigned long long gap_max_us;
    unsigned long long presented_at_us;
} ViewFrameTelemetry;

// the gap between two frames displayed that counts as a rest, not a late frame
#define VIEW_GAP_IDLE_US 250000ULL

typedef struct
{
    unsigned long long now_us;
    unsigned int surface;
    const CliViewOrder *order;
    const GuiInput *input;
    const CliViewEvent *event;
    GuiRect part;
} ViewThreadCtx;

static ViewFrameTelemetry s_frame_telemetry;

// the telemetry's line every GUI_MEMORY_MS to the error stream, as the cells' log is, its counts then cleared
static void view_frame_telemetry_log(const ViewThreadCtx *args)
{
    ViewFrameTelemetry *const frame_telemetry = &s_frame_telemetry;
    if (!s_view.window.telemetry || (args->now_us - frame_telemetry->line_at_us < GUI_MEMORY_MS * 1000ULL))
    {
        return;
    }
    char wakes[512];
    VerbaLinea line = {wakes, sizeof(wakes), 0u, NULL, NULL, 0u};
    // a line with passes and no frame divides the means by 1
    if ((frame_telemetry->frames != 0ULL) || (frame_telemetry->passes != 0ULL))
    {
        const unsigned long long divisor = (frame_telemetry->frames != 0ULL) ? frame_telemetry->frames : 1ULL;
        const unsigned long long counts[13] = {frame_telemetry->frames,
                                               frame_telemetry->draw_us / divisor,
                                               frame_telemetry->draw_max_us,
                                               frame_telemetry->displayed_us / divisor,
                                               frame_telemetry->displayed_max_us,
                                               frame_telemetry->moving_passes,
                                               frame_telemetry->events_us / divisor,
                                               frame_telemetry->events_max_us,
                                               frame_telemetry->gap_max_us,
                                               frame_telemetry->passes,
                                               frame_telemetry->paced_passes,
                                               frame_telemetry->frame_part_us,
                                               frame_telemetry->after_us};
        static const char *const s_names[13] = {"frames ",  " draw ",       " ",      " displayed ", " ",
                                                " moving ", " events ",     " ",      " gap ",       " passes ",
                                                " paced ",  " frame_part ", " after "};
        for (unsigned int at = 0u; at < 13u; at += 1u)
        {
            mmgr_line_put(&line, s_names[at]);
            mmgr_line_decimal(&line, counts[at], 1u);
        }
        mmgr_line_ch(&line, '\n');
        EMBED_CALL(query_errors_internal.terminal_write, QueryErrorsCtx, .errors = 1, .text = wakes,
                   .length = mmgr_line_finish(&line));
        line.at = 0ULL;
    }
    // the deadlines that set waits since the last line, each with its count
    for (unsigned int at = 0u; at < GUI_WINDOW_WAKES; at += 1u)
    {
        if (frame_telemetry->woken_by[at] != 0ULL)
        {
            mmgr_line_ch(&line, ' ');
            mmgr_line_put(&line, g_gui_window_wake_names[at]);
            mmgr_line_ch(&line, ' ');
            mmgr_line_decimal(&line, frame_telemetry->woken_by[at], 1u);
        }
        frame_telemetry->woken_by[at] = 0ULL;
    }
    if ((line.at != 0u) && mmgr_line_ok(&line))
    {
        char woken[CLI_ERR_MSG_MAX_LEN];
        VerbaLinea named = {woken, sizeof(woken), 0u, NULL, NULL, 0u};
        mmgr_line_put(&named, "wakes");
        mmgr_line_put_n(&named, wakes, line.at);
        mmgr_line_ch(&named, '\n');
        EMBED_CALL(query_errors_internal.terminal_write, QueryErrorsCtx, .errors = 1, .text = woken,
                   .length = mmgr_line_finish(&named));
    }
    frame_telemetry->events_us = 0ULL;
    frame_telemetry->events_max_us = 0ULL;
    frame_telemetry->gap_max_us = 0ULL;
    frame_telemetry->frames = 0ULL;
    frame_telemetry->moving_passes = 0ULL;
    frame_telemetry->passes = 0ULL;
    frame_telemetry->paced_passes = 0ULL;
    frame_telemetry->frame_part_us = 0ULL;
    frame_telemetry->after_us = 0ULL;
    frame_telemetry->draw_us = 0ULL;
    frame_telemetry->draw_max_us = 0ULL;
    frame_telemetry->displayed_us = 0ULL;
    frame_telemetry->displayed_max_us = 0ULL;
    frame_telemetry->line_at_us = args->now_us;
}

unsigned int cli_view_hit_of(const CliViewThreadCfg *args)
{
    if (args->hits->width == 0u)
    {
        return GUI_HIT_CLIENT;
    }
    // a client's sides are far inside what an int represents
    const int left = args->x < args->hits->border;
    const int right = args->x >= (int)args->hits->width - args->hits->border;
    const int top = args->y < args->hits->border;
    const int bottom = args->y >= (int)args->hits->height - args->hits->border;
    if (top)
    {
        if (left)
        {
            return GUI_HIT_TOP_LEFT;
        }
        if (right)
        {
            return GUI_HIT_TOP_RIGHT;
        }
        return GUI_HIT_TOP;
    }
    if (bottom)
    {
        if (left)
        {
            return GUI_HIT_BOTTOM_LEFT;
        }
        if (right)
        {
            return GUI_HIT_BOTTOM_RIGHT;
        }
        return GUI_HIT_BOTTOM;
    }
    if (left || right)
    {
        return left ? GUI_HIT_LEFT : GUI_HIT_RIGHT;
    }
    if (EMBED_CALL(gui_raster_rect.rect_holds, GuiRasterRectCfg, .rect = args->hits->minimize, .x = args->x,
                   .y = args->y))
    {
        return GUI_HIT_MINIMIZE;
    }
    if (EMBED_CALL(gui_raster_rect.rect_holds, GuiRasterRectCfg, .rect = args->hits->maximize, .x = args->x,
                   .y = args->y))
    {
        return GUI_HIT_MAXIMIZE;
    }
    if (EMBED_CALL(gui_raster_rect.rect_holds, GuiRasterRectCfg, .rect = args->hits->close, .x = args->x, .y = args->y))
    {
        return GUI_HIT_CLOSE;
    }
    for (unsigned int at = 0u; at < args->hits->clients; at += 1u)
    {
        if (EMBED_CALL(gui_raster_rect.rect_holds, GuiRasterRectCfg, .rect = args->hits->client[at], .x = args->x,
                       .y = args->y))
        {
            return GUI_HIT_CLIENT;
        }
    }
    return EMBED_CALL(gui_raster_rect.rect_holds, GuiRasterRectCfg, .rect = args->hits->caption, .x = args->x,
                      .y = args->y)
               ? GUI_HIT_CAPTION
               : GUI_HIT_CLIENT;
}

// On the system's thread: every pushed map popped in the order of its ticket. The call copies each whole into the kept
// map, with its rectangles after it, before its entry goes back to the view's thread. Then it reads the point against
// the kept map
unsigned int cli_view_hit(const CliViewThreadCfg *args)
{
    CliViewHitsTransfer *const transfer = &s_view.hits[args->surface];
    // Explicit cast carries the transfer's address as the pass's entry
    const embed_atomic_uptr_value address = (embed_atomic_uptr_value)(embed_word)transfer;
    embed_word stamp = 0u;
    while (ticket_order_pushed(&transfer->ring, transfer->taken, &stamp))
    {
        void *job = NULL;
        embed_u64 seen = 0u;
        if (!EMBED_CALL(embed_ticket_ring_pass_pop, EmbedTicketRingPassPopCfg, &s_view.hits_turnstiles, address,
                        &transfer->ring, stamp, &job, &seen))
        {
            break;
        }
        const CliViewHits *const map = job;
        GuiRect *const rects = transfer->retained->client;
        memor.cpy(&(MemoriaCfg){.dst = rects, .src = map->client, .bytes = GUI_WINDOW_HIT_CLIENTS * sizeof(GuiRect)});
        *transfer->retained = *map;
        transfer->retained->client = rects;
        (void)EMBED_CALL(embed_ticket_ring_drain_release, EmbedTicketRingDrainReleaseCfg, &s_view.hits_turnstiles,
                         &transfer->ring, stamp, &seen);
        transfer->taken += 1u;
    }
    return cli_view_hit_of(&(CliViewThreadCfg){.hits = transfer->retained, .x = args->x, .y = args->y});
}

// On the view's thread: the buffer of the next map of `surface`, with its ticket's entry granted. NULL where every
// entry is in flight, and the frame goes with no new map
static CliViewHits *view_hits_next(const ViewThreadCtx *args)
{
    CliViewHitsTransfer *const transfer = &s_view.hits[args->surface];
    const embed_u64 stamp = EMBED_CALL(embed_ticket_stamp, EmbedTicketStampCfg, ticket_order_epoch(), transfer->ticket);
    embed_u64 seen = 0u;
    // Explicit cast carries the transfer's address as the pass's entry
    if (!EMBED_CALL(embed_ticket_ring_pass_grant, EmbedTicketRingPassGrantCfg, &s_view.hits_turnstiles,
                    (embed_atomic_uptr_value)(embed_word)transfer, &transfer->ring, stamp, &seen))
    {
        return NULL;
    }
    transfer->granted = stamp;
    return &transfer->buffer[transfer->ticket & (CLI_VIEW_HITS_SLOTS - 1u)];
}

// the map positioned in the granted buffer pushed over to the system's thread
static void view_hits_publish(const ViewThreadCtx *args)
{
    CliViewHitsTransfer *const transfer = &s_view.hits[args->surface];
    embed_word seen = 0u;
    // Explicit cast carries the transfer's address as the pass's entry
    (void)EMBED_CALL(embed_ticket_ring_pass_push, EmbedTicketRingPassPushCfg, &s_view.hits_turnstiles,
                     (embed_atomic_uptr_value)(embed_word)transfer, &transfer->ring, transfer->granted,
                     &transfer->buffer[transfer->ticket & (CLI_VIEW_HITS_SLOTS - 1u)], &seen);
    transfer->ticket += 1u;
}

void cli_view_event(const CliViewThreadCfg *args)
{
    // a key by its whole name, and a key pressed or let go by its bare name, each carry the bytes of the name
    const unsigned int input_type = args->event->input.type;
    const int keyed = (args->event->type == CLI_VIEW_EVENT_INPUT) &&
                      ((input_type == GUI_INPUT_KEY) || (input_type == GUI_INPUT_KEY_PRESSED) ||
                       (input_type == GUI_INPUT_KEY_RELEASED));
    const int typed = (args->event->type == CLI_VIEW_EVENT_INPUT) && (args->event->input.type == GUI_INPUT_TEXT);
    const char *bytes;
    if (keyed)
    {
        bytes = args->event->input.name;
    }
    else if (typed)
    {
        bytes = args->event->input.text;
    }
    else
    {
        bytes = NULL;
    }
    unsigned long long length;
    if (keyed)
    {
        length = cellul.len(&(CatenaFinitaCfg){.src = bytes, .cap = CLI_VIEW_EVENT_TEXT - 1ULL}) + 1ULL;
    }
    else if (typed)
    {
        length = args->event->input.size;
    }
    else
    {
        length = 0ULL;
    }
    embed_word at = 0u;
    // the bytes that a name or a typed text takes are far inside what an embed_word counts
    if ((length < CLI_VIEW_EVENT_TEXT) &&
        (anularis.vacant(&(AnularisCfg){.ring = &s_view.event_bytes_ring}) >= (embed_word)length) &&
        anularis.seg_next(&(AnularisCfg){.ring = &s_view.event_ring, .out_index = &at}))
    {
        (void)anularis.put(&(AnularisCfg){.ring = &s_view.event_bytes_ring,
                                          .src = (const embed_u8 *)(const void *)bytes,
                                          .bytes = (embed_word)length});
        CliViewEvent *const written =
            (CliViewEvent *)(void *)anularis.seg_at(&(AnularisCfg){.ring = &s_view.event_ring, .index = at});
        *written = *args->event;
        written->input.size = length;
        anularis.seg_publish(&(AnularisCfg){.ring = &s_view.event_ring});
        // A mouse can send a move for each report, more than a thousand in a second. A move wakes the view's thread
        // only where no move waits already, and the pass that takes it waits for the refresh. Then one pass takes all
        // the moves of a refresh. Each other event wakes the view's thread for a pass at once
        const int moved =
            (args->event->type == CLI_VIEW_EVENT_INPUT) &&
            ((args->event->input.type == GUI_INPUT_MOVED) || (args->event->input.type == GUI_INPUT_RELATIVE));
        if (!moved)
        {
            (void)EMBED_ATOMIC_ADD_32(&s_view.prompt_wakes, 1u);
            EMBED_CALL(cli_wake_internal.wake_all, CliWakeCtx, .wake = &s_view.wake);
        }
        else if (EMBED_ATOMIC_EXCHANGE_32(&s_view.move_waiting, 1u) == 0u)
        {
            EMBED_CALL(cli_wake_internal.wake_all, CliWakeCtx, .wake = &s_view.wake);
        }
    }
}

// One call of view_resize_written_job: the size that the system's thread gave, which the job reads
typedef struct
{
    const CliViewResizeCfg *args;
} ViewResizeWritten;

// the job that writes a size into the resize of its surface. A size after the last size of a resize begins a new one
static void view_resize_written_job(void *context)
{
    // Explicit cast reads the context as the record of the call
    const ViewResizeWritten *const call = (const ViewResizeWritten *)context;
    const CliViewResizeCfg *const args = call->args;
    CliViewResize *const record = &s_view_resizes[args->surface];
    record->fresh = record->fresh || !record->sizing;
    record->sizing = args->sizing;
    record->width = args->width;
    record->height = args->height;
    record->scale = args->scale;
    record->frame_ms = args->frame_ms;
    record->waiting = 1;
}

void cli_view_resize(const CliViewResizeCfg *args)
{
    // the job reads the size through a record of the call, and so the size stays read only
    ViewResizeWritten call = {args};
    cli_job_ring_run(&s_view_resizes_jobs, view_resize_written_job, &call);
    (void)EMBED_ATOMIC_ADD_32(&s_view.prompt_wakes, 1u);
    EMBED_CALL(cli_wake_internal.wake_all, CliWakeCtx, .wake = &s_view.wake);
}

int cli_view_order(const CliViewThreadCfg *args)
{
    embed_word at = 0u;
    if (!anularis.seg_front(&(AnularisCfg){.ring = &s_view.order_ring, .out_index = &at}))
    {
        return 0;
    }
    *args->order =
        *(const CliViewOrder *)(const void *)anularis.seg_at(&(AnularisCfg){.ring = &s_view.order_ring, .index = at});
    anularis.seg_release(&(AnularisCfg){.ring = &s_view.order_ring});
    return 1;
}

// an order written and the system's thread woken: 1, or 0 where the ring is full
static int view_order_write(const ViewThreadCtx *args)
{
    embed_word at = 0u;
    if (!anularis.seg_next(&(AnularisCfg){.ring = &s_view.order_ring, .out_index = &at}))
    {
        return 0;
    }
    *(CliViewOrder *)(void *)anularis.seg_at(&(AnularisCfg){.ring = &s_view.order_ring, .index = at}) = *args->order;
    anularis.seg_publish(&(AnularisCfg){.ring = &s_view.order_ring});
    s_view.woken(s_view.context);
    return 1;
}

// the eye made at the two sizes and given to the system, the rasters located until the view ends
static void view_icons_order(void)
{
    if (s_view.icons_ordered)
    {
        return;
    }
    s_view.icons_ordered = 1;
    if (EMBED_CALL(cli_window_icon.icon, GuiWindowIconCfg, .window = &s_view.window, .icon = &s_view.icon_small,
                   .size = GUI_ICON_SMALL, .segment = 0u) &&
        EMBED_CALL(cli_window_icon.icon, GuiWindowIconCfg, .window = &s_view.window, .icon = &s_view.icon_large,
                   .size = GUI_ICON_LARGE, .segment = 1u))
    {
        const CliViewOrder order = {
            .type = CLI_VIEW_ORDER_ICON, .raster = s_view.icon_small, .raster_large = s_view.icon_large};
        (void)EMBED_CALL(view_order_write, ViewThreadCtx, .order = &order);
    }
}

// an input of the main window: a pressed window control acts as the button lets go over it
static void view_input(const ViewThreadCtx *args)
{
    GuiWindow *const window = &s_view.window;
    const unsigned int pressed = window->pressed;
    // the release of the right button holds no window control
    const int released = (args->input->type == GUI_INPUT_UP) && (args->input->button != GUI_BUTTON_RIGHT);
    if (released)
    {
        window->pressed = GUI_HIT_CLIENT;
    }
    EMBED_CALL(gui_window_input_type.input, GuiWindowInputTypeCfg, .window = window, .input = args->input);
    if (released && (pressed != GUI_HIT_CLIENT) &&
        (EMBED_CALL(cli_window_input.hit, GuiWindowInputCfg, .window_read = window, .input = args->input) == pressed))
    {
        const unsigned int other_act = (pressed == GUI_HIT_MAXIMIZE) ? GUI_ACT_MAXIMIZE : GUI_ACT_CLOSE;
        const CliViewOrder order = {.type = CLI_VIEW_ORDER_ACT,
                                    .act = (pressed == GUI_HIT_MINIMIZE) ? GUI_ACT_MINIMIZE : other_act};
        (void)EMBED_CALL(view_order_write, ViewThreadCtx, .order = &order);
    }
}

// a raster's show came back: the framebuffer with a whole frame showed, and the two flip
static void view_presented(const ViewThreadCtx *args)
{
    if (args->surface == CLI_VIEW_PREFERENCES)
    {
        s_view.presenting_preferences = 0;
        return;
    }
    if (args->surface == CLI_VIEW_DIALOG)
    {
        s_view.presenting_dialog = 0;
        return;
    }
    if (args->surface == CLI_VIEW_FLOATED)
    {
        s_view.presenting_floated = 0;
        return;
    }
    s_view.presenting_main = 0;
    s_view.presented_ms = cli_clock_milliseconds();
    // the call drew a frame of changes alone on the raster on the screen. Thus it counts as a frame on show, and flips
    // nothing
    if (s_view.damage_ordered)
    {
        const unsigned long long presented_us = cli_clock_microseconds();
        const unsigned long long gap_us = presented_us - s_frame_telemetry.presented_at_us;
        if ((gap_us < VIEW_GAP_IDLE_US) && (gap_us > s_frame_telemetry.gap_max_us))
        {
            s_frame_telemetry.gap_max_us = gap_us;
        }
        s_frame_telemetry.presented_at_us = presented_us;
        s_view.damage_ordered = 0;
    }
    if (s_view.frame_ordered)
    {
        const unsigned long long presented_us = cli_clock_microseconds();
        const unsigned long long gap_us = presented_us - s_frame_telemetry.presented_at_us;
        if ((gap_us < VIEW_GAP_IDLE_US) && (gap_us > s_frame_telemetry.gap_max_us))
        {
            s_frame_telemetry.gap_max_us = gap_us;
        }
        s_frame_telemetry.presented_at_us = presented_us;
        const unsigned long long displayed_us = presented_us - s_frame_telemetry.ordered_at_us;
        s_frame_telemetry.displayed_us += displayed_us;
        s_frame_telemetry.displayed_max_us =
            (displayed_us > s_frame_telemetry.displayed_max_us) ? displayed_us : s_frame_telemetry.displayed_max_us;
        s_view.frame_ordered = 0;
        EMBED_CALL(gui_window_table.flip, GuiWindowCfg, .window = &s_view.window);
    }
}

// one event answered
static void view_event(const ViewThreadCtx *args)
{
    GuiWindow *const window = &s_view.window;
    switch (args->event->type)
    {
    case CLI_VIEW_EVENT_INPUT:
        // While the dialog shows, it is modal. The window that owns it takes no input but the focus that comes and goes
        if (window->dialog.displayed && (args->event->surface == window->dialog_owner) &&
            (args->event->input.type != GUI_INPUT_FOCUS) && (args->event->input.type != GUI_INPUT_BLUR))
        {
            break;
        }
        if (args->event->surface == CLI_VIEW_DIALOG)
        {
            EMBED_CALL(gui_window_dialog_input_type.input, GuiWindowInputTypeCfg, .window = window,
                       .input = &args->event->input);
        }
        else if (args->event->surface == CLI_VIEW_PREFERENCES)
        {
            EMBED_CALL(gui_window_input_type.preferences_input, GuiWindowInputTypeCfg, .window = window,
                       .input = &args->event->input);
        }
        else if (args->event->surface == CLI_VIEW_FLOATED)
        {
            EMBED_CALL(gui_window_floated.input, GuiWindowInputTypeCfg, .window = window, .input = &args->event->input);
        }
        else
        {
            EMBED_CALL(view_input, ViewThreadCtx, .input = &args->event->input);
        }
        break;
    case CLI_VIEW_EVENT_CLOSING:
        if (args->event->surface == CLI_VIEW_DIALOG)
        {
            EMBED_CALL(gui_window_dialog_table.close, GuiWindowCfg, .window = window);
        }
        else if (args->event->surface == CLI_VIEW_FLOATED)
        {
            EMBED_CALL(gui_window_floated.close, GuiWindowCfg, .window = window);
        }
        else if (window->preferences.displayed)
        {
            EMBED_CALL(gui_window_table.preferences_close, GuiWindowCfg, .window = window);
        }
        break;
    case CLI_VIEW_EVENT_DISPLAYED:
        EMBED_CALL(cli_window_displayed.show, GuiWindowDisplayedCfg, .window = window, .displayed = args->event->flag);
        break;
    case CLI_VIEW_EVENT_MOTION:
        EMBED_CALL(gui_window_reduced.motion_wish, GuiWindowReducedCfg, .window = window, .reduced = args->event->flag);
        break;
    case CLI_VIEW_EVENT_SCHEME:
        EMBED_CALL(gui_window_reduced.scheme_wish, GuiWindowReducedCfg, .window = window, .light = args->event->flag);
        break;
    case CLI_VIEW_EVENT_PRESENTED:
        EMBED_CALL(view_presented, ViewThreadCtx, .surface = args->event->surface);
        break;
    case CLI_VIEW_EVENT_REFUSED:
        if (args->event->surface == CLI_VIEW_DIALOG)
        {
            EMBED_CALL(gui_window_dialog_table.close, GuiWindowCfg, .window = window);
            s_view.dialog_opened = 0;
            break;
        }
        if (args->event->surface == CLI_VIEW_FLOATED)
        {
            EMBED_CALL(gui_window_floated.close, GuiWindowCfg, .window = window);
            s_view.floated_opened = 0;
            break;
        }
        window->preferences.displayed = 0;
        s_view.preferences_opened = 0;
        break;
    case CLI_VIEW_EVENT_CLOSED:
        // A window that opened again before this event keeps its pages. Its next close gives them back. Else the
        // orders run in their sequence. No present of the closed window waits, and no draw reads its rasters
        if ((args->event->surface == CLI_VIEW_PREFERENCES) && !s_view.preferences_opened)
        {
            EMBED_CALL(gui_window_table.preferences_given, GuiWindowCfg, .window = window);
        }
        break;
    case CLI_VIEW_EVENT_POINTER_TAKEN:
        if (args->event->pointer == 0u)
        {
            s_view.pointer_taking = 0;
        }
        else if (args->event->pointer <= GUI_WINDOW_HANDS)
        {
            s_view.hand_sent[args->event->pointer].taking = 0;
        }
        break;
    default:
        break;
    }
}

// A surface's client sized, with the scale that the system draws it at. The main window's takes the milliseconds of one
// refresh of its monitor too
static void view_sized(const CliViewResizeCfg *args)
{
    GuiWindow *const window = &s_view.window;
    if (args->surface == CLI_VIEW_PREFERENCES)
    {
        EMBED_CALL(gui_window_width.preferences_resize, GuiWindowWidthCfg, .window = window, .width = args->width,
                   .height = args->height, .system_scale = args->scale);
    }
    else if (args->surface == CLI_VIEW_DIALOG)
    {
        EMBED_CALL(gui_window_dialog_width.resize, GuiWindowWidthCfg, .window = window, .width = args->width,
                   .height = args->height, .system_scale = args->scale);
    }
    else if (args->surface == CLI_VIEW_FLOATED)
    {
        EMBED_CALL(gui_window_floated.resize, GuiWindowWidthCfg, .window = window, .width = args->width,
                   .height = args->height, .system_scale = args->scale);
    }
    else
    {
        s_view.frame_ms = args->frame_ms;
        (void)EMBED_CALL(gui_window_width.resize, GuiWindowWidthCfg, .window = window, .width = args->width,
                         .height = args->height, .system_scale = args->scale);
        view_icons_order();
    }
}

// One take of the resize of a surface as a job of the ring: the surface, and the resize as the job ends
typedef struct
{
    unsigned int surface;
    CliViewResize taken;
} ViewJobResizeTaken;

// the job that takes the newest size of the resize of the surface, and marks that no size waits
static void view_resize_taken_job(void *context)
{
    // Explicit cast reads the context as the take that the job does
    ViewJobResizeTaken *const call = (ViewJobResizeTaken *)context;
    CliViewResize *const record = &s_view_resizes[call->surface];
    call->taken = *record;
    record->waiting = 0;
    record->fresh = 0;
}

// The newest size of each surface's resize taken. The size goes to the surface where it begins a resize, or where it
// changed since the last size that the surface took
static void view_resizes_take(void)
{
    for (unsigned int surface = 0u; surface < CLI_VIEW_SURFACES; surface += 1u)
    {
        ViewJobResizeTaken call = {surface, {0u, 0u, 0, 0u, 0, 0, 0}};
        cli_job_ring_run(&s_view_resizes_jobs, view_resize_taken_job, &call);
        CliViewResize *const last = &s_view.resizes_taken[surface];
        if (call.taken.waiting &&
            (call.taken.fresh || (call.taken.width != last->width) || (call.taken.height != last->height) ||
             (call.taken.scale != last->scale) || (call.taken.frame_ms != last->frame_ms)))
        {
            *last = call.taken;
            EMBED_CALL(view_sized, CliViewResizeCfg, .surface = surface, .width = call.taken.width,
                       .height = call.taken.height, .scale = call.taken.scale, .frame_ms = call.taken.frame_ms);
        }
    }
}

// every event that waits answered, with a name or a text read out of its ring as its event is
static void view_events_take(void)
{
    char bytes[CLI_VIEW_EVENT_TEXT];
    embed_word at = 0u;
    // A pass takes only the events in the ring as it starts. The events that come during the pass wait for the next
    // pass. Thus the view draws a frame between the two passes. A mouse that sends moves faster than the view takes
    // them cannot stop the frames
    embed_word left = (embed_word)anularis.seg_inflight(&(AnularisCfg){.ring = &s_view.event_ring});
    // the relative motion of a run of relative inputs, added up and passed on with the run's last input
    int carried_x = 0;
    int carried_y = 0;
    while ((left != 0u) && anularis.seg_front(&(AnularisCfg){.ring = &s_view.event_ring, .out_index = &at}))
    {
        left -= 1u;
        CliViewEvent event = *(const CliViewEvent *)(const void *)anularis.seg_at(
            &(AnularisCfg){.ring = &s_view.event_ring, .index = at});
        anularis.seg_release(&(AnularisCfg){.ring = &s_view.event_ring});
        // the event's writer holds what it wrote under the text's bound
        const embed_word length = anularis.read(&(AnularisCfg){
            .ring = &s_view.event_bytes_ring, .dst = (embed_u8 *)(void *)bytes, .bytes = (embed_word)event.input.size});
        bytes[(length < (CLI_VIEW_EVENT_TEXT - 1u)) ? length : (CLI_VIEW_EVENT_TEXT - 1u)] = '\0';
        event.input.name = bytes;
        event.input.text = bytes;
        // A move with a move on the same surface after it in the pass goes to the later move. The view takes the last
        // place of a run of moves only. A press or a release ends the run. A relative input with a relative input on
        // the same surface after it gives its motion to the later one. The view takes one relative input for the run,
        // its motion the run's whole motion
        const unsigned int type = (event.type == CLI_VIEW_EVENT_INPUT) ? event.input.type : GUI_INPUT_TYPES;
        if (((type == GUI_INPUT_MOVED) || (type == GUI_INPUT_RELATIVE)) && (left != 0u) &&
            anularis.seg_front(&(AnularisCfg){.ring = &s_view.event_ring, .out_index = &at}))
        {
            const CliViewEvent *const next = (const CliViewEvent *)(const void *)anularis.seg_at(
                &(AnularisCfg){.ring = &s_view.event_ring, .index = at});
            if ((next->type == CLI_VIEW_EVENT_INPUT) && (next->input.type == type) && (next->surface == event.surface))
            {
                carried_x += (type == GUI_INPUT_RELATIVE) ? event.input.x : 0;
                carried_y += (type == GUI_INPUT_RELATIVE) ? event.input.y : 0;
                continue;
            }
        }
        if (type == GUI_INPUT_RELATIVE)
        {
            event.input.x += carried_x;
            event.input.y += carried_y;
            carried_x = 0;
            carried_y = 0;
        }
        EMBED_CALL(view_event, ViewThreadCtx, .event = &event);
    }
}

// Preferences' window opened or closed as the command last left it. The call draws its frame, and orders it to show,
// where one is due and none is on its way
static void view_preferences_follow(void)
{
    GuiWindow *const window = &s_view.window;
    if (window->preferences.displayed && !s_view.preferences_opened)
    {
        CliViewOrder order = {.type = CLI_VIEW_ORDER_PREFERENCES_OPEN, .surface = CLI_VIEW_PREFERENCES};
        const int zoomed =
            (window->system_scale * (int)EMBED_CALL(gui_preferences_step.preference_zoom_percent, GuiPreferencesStepCfg,
                                                    .step = window->preference_values.zoom_step)) /
            GUI_SCALE_ONE;
        EMBED_CALL(gui_preferences_scale.want, GuiPreferencesScaleCfg, .glyphs = &window->glyphs,
                   .palette = window->palette, .scale = zoomed, .width_pointer = &order.width,
                   .height_pointer = &order.height);
        if (EMBED_CALL(view_order_write, ViewThreadCtx, .order = &order))
        {
            s_view.preferences_opened = 1;
        }
    }
    else if (!window->preferences.displayed && s_view.preferences_opened)
    {
        const CliViewOrder order = {.type = CLI_VIEW_ORDER_PREFERENCES_CLOSE, .surface = CLI_VIEW_PREFERENCES};
        if (EMBED_CALL(view_order_write, ViewThreadCtx, .order = &order))
        {
            s_view.preferences_opened = 0;
            s_view.presenting_preferences = 0;
        }
    }
    if (s_view.preferences_opened && window->preferences_pending && !s_view.presenting_preferences)
    {
        EMBED_CALL(gui_window_table.preferences_draw, GuiWindowCfg, .window = window);
        if (window->preferences_raster.pixels != NULL)
        {
            CliViewHits *const map = EMBED_CALL(view_hits_next, ViewThreadCtx, .surface = CLI_VIEW_PREFERENCES);
            if (map != NULL)
            {
                EMBED_CALL(gui_window_table.preferences_hits, GuiWindowHitsCfg, .window = window, .hits = map);
                EMBED_CALL(view_hits_publish, ViewThreadCtx, .surface = CLI_VIEW_PREFERENCES);
            }
            const CliViewOrder order = {.type = CLI_VIEW_ORDER_PRESENT,
                                        .surface = CLI_VIEW_PREFERENCES,
                                        .raster = window->preferences_raster,
                                        .border_active = window->palette->signal,
                                        .border_inactive = window->palette->line};
            if (EMBED_CALL(view_order_write, ViewThreadCtx, .order = &order))
            {
                s_view.presenting_preferences = 1;
            }
            else
            {
                window->preferences_pending = 1;
            }
        }
    }
}

// The dialog's window opened or closed as the dialog last was, modal over the window that owns it. The call draws its
// frame, and orders it to show, where one is due and none is on its way
static void view_dialog_follow(void)
{
    GuiWindow *const window = &s_view.window;
    if (window->dialog.displayed && !s_view.dialog_opened)
    {
        CliViewOrder order = {
            .type = CLI_VIEW_ORDER_DIALOG_OPEN, .surface = CLI_VIEW_DIALOG, .owner = window->dialog_owner};
        EMBED_CALL(gui_window_dialog_wanting.want, GuiWindowDialogWantCfg, .window = window,
                   .width_pointer = &order.width, .height_pointer = &order.height);
        if (EMBED_CALL(view_order_write, ViewThreadCtx, .order = &order))
        {
            s_view.dialog_opened = 1;
        }
    }
    else if (!window->dialog.displayed && s_view.dialog_opened)
    {
        const CliViewOrder order = {
            .type = CLI_VIEW_ORDER_DIALOG_CLOSE, .surface = CLI_VIEW_DIALOG, .owner = window->dialog_owner};
        if (EMBED_CALL(view_order_write, ViewThreadCtx, .order = &order))
        {
            s_view.dialog_opened = 0;
            s_view.presenting_dialog = 0;
        }
    }
    if (s_view.dialog_opened && window->dialog_pending && !s_view.presenting_dialog)
    {
        EMBED_CALL(gui_window_dialog_table.draw, GuiWindowCfg, .window = window);
        if (window->dialog_raster.pixels != NULL)
        {
            CliViewHits *const map = EMBED_CALL(view_hits_next, ViewThreadCtx, .surface = CLI_VIEW_DIALOG);
            if (map != NULL)
            {
                EMBED_CALL(gui_window_dialog_hits_table.hits, GuiWindowHitsCfg, .window = window, .hits = map);
                EMBED_CALL(view_hits_publish, ViewThreadCtx, .surface = CLI_VIEW_DIALOG);
            }
            const CliViewOrder order = {.type = CLI_VIEW_ORDER_PRESENT,
                                        .surface = CLI_VIEW_DIALOG,
                                        .raster = window->dialog_raster,
                                        .border_active = window->palette->signal,
                                        .border_inactive = window->palette->line};
            if (EMBED_CALL(view_order_write, ViewThreadCtx, .order = &order))
            {
                s_view.presenting_dialog = 1;
            }
            else
            {
                window->dialog_pending = 1;
            }
        }
    }
}

// The floated window opened or closed as a tool, the view over the editor or the preview last floated or went back. A
// frame of the main window is a frame of the floated window too, since what it shows changes with it. The call draws
// its frame, and orders it to show, where one is due and none is on its way
static void view_floated_follow(void)
{
    GuiWindow *const window = &s_view.window;
    const int floated = EMBED_CALL(gui_window_floated.open, GuiWindowCfg, .window = window);
    if (floated && !s_view.floated_opened)
    {
        CliViewOrder order = {.type = CLI_VIEW_ORDER_FLOATED_OPEN, .surface = CLI_VIEW_FLOATED};
        EMBED_CALL(gui_window_floated.want, GuiWindowDialogWantCfg, .window = window, .width_pointer = &order.width,
                   .height_pointer = &order.height);
        if (EMBED_CALL(view_order_write, ViewThreadCtx, .order = &order))
        {
            s_view.floated_opened = 1;
        }
    }
    else if (!floated && s_view.floated_opened)
    {
        const CliViewOrder order = {.type = CLI_VIEW_ORDER_FLOATED_CLOSE, .surface = CLI_VIEW_FLOATED};
        if (EMBED_CALL(view_order_write, ViewThreadCtx, .order = &order))
        {
            s_view.floated_opened = 0;
            s_view.presenting_floated = 0;
        }
    }
    window->floated_pending = window->floated_pending || window->pending;
    if (s_view.floated_opened && window->floated_pending && !s_view.presenting_floated)
    {
        EMBED_CALL(gui_window_floated.draw, GuiWindowCfg, .window = window);
        if ((window->floated_raster.pixels != NULL) && (window->floated_raster.width != 0u))
        {
            CliViewHits *const map = EMBED_CALL(view_hits_next, ViewThreadCtx, .surface = CLI_VIEW_FLOATED);
            if (map != NULL)
            {
                EMBED_CALL(gui_window_floated.hits, GuiWindowHitsCfg, .window = window, .hits = map);
                EMBED_CALL(view_hits_publish, ViewThreadCtx, .surface = CLI_VIEW_FLOATED);
            }
            const CliViewOrder order = {.type = CLI_VIEW_ORDER_PRESENT,
                                        .surface = CLI_VIEW_FLOATED,
                                        .raster = window->floated_raster,
                                        .border_active = window->palette->signal,
                                        .border_inactive = window->palette->line};
            if (EMBED_CALL(view_order_write, ViewThreadCtx, .order = &order))
            {
                s_view.presenting_floated = 1;
            }
            else
            {
                window->floated_pending = 1;
            }
        }
    }
}

// a part of the raster displayed, drawn over it, ordered displayed again
static void view_part_order(const ViewThreadCtx *args)
{
    const GuiWindow *const window = &s_view.window;
    if (EMBED_CALL(gui_raster_rect.rect_empty, GuiRasterRectCfg, .rect = args->part))
    {
        return;
    }
    const CliViewOrder order = {.type = CLI_VIEW_ORDER_PRESENT_PART,
                                .surface = CLI_VIEW_MAIN,
                                .part = args->part,
                                .raster = *((window->displayed != NULL) ? window->displayed : window->raster),
                                .border_active = window->palette->signal,
                                .border_inactive = window->palette->line};
    s_view.presenting_main = EMBED_CALL(view_order_write, ViewThreadCtx, .order = &order);
}

// what is due of the main window, drawn and ordered to show, one at a time. That is a whole frame where one is due,
// else the caret's ink or the circle's stage alone over the frame on the screen
static void view_frame(void)
{
    GuiWindow *const window = &s_view.window;
    if (s_view.presenting_main)
    {
        return;
    }
    if (window->pending)
    {
        const unsigned long long draw_from_us = cli_clock_microseconds();
        EMBED_CALL(gui_window_table.draw, GuiWindowCfg, .window = window);
        const unsigned long long drawn_us = cli_clock_microseconds();
        s_frame_telemetry.frames += 1ULL;
        s_frame_telemetry.draw_us += drawn_us - draw_from_us;
        s_frame_telemetry.draw_max_us = ((drawn_us - draw_from_us) > s_frame_telemetry.draw_max_us)
                                            ? (drawn_us - draw_from_us)
                                            : s_frame_telemetry.draw_max_us;
        s_frame_telemetry.ordered_at_us = drawn_us;
        EMBED_CALL(view_frame_telemetry_log, ViewThreadCtx, .now_us = drawn_us);
        if (window->raster->pixels == NULL)
        {
            return;
        }
        CliViewHits *const map = EMBED_CALL(view_hits_next, ViewThreadCtx, .surface = CLI_VIEW_MAIN);
        if (map != NULL)
        {
            EMBED_CALL(gui_window_table.hits, GuiWindowHitsCfg, .window = window, .hits = map);
            EMBED_CALL(view_hits_publish, ViewThreadCtx, .surface = CLI_VIEW_MAIN);
        }
        const CliViewOrder order = {.type = CLI_VIEW_ORDER_PRESENT,
                                    .surface = CLI_VIEW_MAIN,
                                    .raster = *window->raster,
                                    .border_active = window->palette->signal,
                                    .border_inactive = window->palette->line};
        if (EMBED_CALL(view_order_write, ViewThreadCtx, .order = &order))
        {
            s_view.presenting_main = 1;
            s_view.frame_ordered = 1;
        }
        else
        {
            window->pending = 1;
        }
        return;
    }
    // the parts of the frame that changed drawn again alone, the caret and the circle with them where they are there
    if ((window->damage.width > 0) && (window->damage.height > 0))
    {
        const unsigned long long draw_from_us = cli_clock_microseconds();
        const GuiRect part = EMBED_CALL(gui_window_table.damage_draw, GuiWindowCfg, .window = window);
        const unsigned long long drawn_us = cli_clock_microseconds();
        s_frame_telemetry.frames += 1ULL;
        s_frame_telemetry.draw_us += drawn_us - draw_from_us;
        s_frame_telemetry.draw_max_us = ((drawn_us - draw_from_us) > s_frame_telemetry.draw_max_us)
                                            ? (drawn_us - draw_from_us)
                                            : s_frame_telemetry.draw_max_us;
        s_frame_telemetry.ordered_at_us = drawn_us;
        EMBED_CALL(view_frame_telemetry_log, ViewThreadCtx, .now_us = drawn_us);
        EMBED_CALL(view_part_order, ViewThreadCtx, .part = part);
        s_view.damage_ordered = s_view.presenting_main;
        return;
    }
    if (window->caret_alone)
    {
        EMBED_CALL(view_part_order, ViewThreadCtx,
                   .part = EMBED_CALL(gui_window_table.caret_draw, GuiWindowCfg, .window = window));
    }
    if (window->busy_alone && !s_view.presenting_main)
    {
        EMBED_CALL(view_part_order, ViewThreadCtx,
                   .part = EMBED_CALL(gui_window_table.busy_draw, GuiWindowCfg, .window = window));
    }
}

// The hand's pointer ordered onto its own surface where it changed. The pointer is the dialog's while the dialog shows
// it, else Preferences' while Preferences' window shows it. Else it is the floated tool's while that window shows it,
// else the main window's. A window that closes under the
// pointer sends no leave. A pointer then counts only while its window shows.
//
// Each is at its own surface's scale. A new shape or a new bake sends the picture, and a move sends the place alone. A
// picture still on its way to the system's thread lets only the place go. A full ring leaves the order to the next pass
static void view_pointer_follow(void)
{
    GuiWindow *const window = &s_view.window;
    GuiPointer *record = &window->pointer;
    unsigned int surface = CLI_VIEW_MAIN;
    int scale = window->frame.scale;
    if (window->dialog_pointer.shown && window->dialog.displayed)
    {
        record = &window->dialog_pointer;
        surface = CLI_VIEW_DIALOG;
        scale = window->dialog.scale;
    }
    else if (window->preferences_pointer.shown && window->preferences.displayed)
    {
        record = &window->preferences_pointer;
        surface = CLI_VIEW_PREFERENCES;
        scale = window->preferences.scale;
    }
    else if (window->floated_pointer.shown && EMBED_CALL(gui_window_floated.open, GuiWindowCfg, .window = window))
    {
        record = &window->floated_pointer;
        surface = CLI_VIEW_FLOATED;
        scale = window->floated_scale;
    }
    const GuiRect part = EMBED_CALL(gui_pointer_read.rect, GuiPointerReadCfg, .pointer_read = record, .scale = scale);
    // a locked pointer stays in the window's middle and shows nothing
    const int shown = record->shown && !window->lock_wanted && (part.width > 0) && (part.height > 0);
    const int pictured =
        !shown || ((s_view.pointer_record == record) && (s_view.pointer_shape == record->shape) &&
                   (s_view.pointer_bakes == record->sheet.bakes) && record->sheet.made &&
                   (record->sheet.scale == EMBED_CALL(gui_pointer_read.scale, GuiPointerReadCfg, .scale = scale)));
    const int placed = (s_view.pointer_shown == shown) && (s_view.pointer_surface == surface) &&
                       (!shown || ((s_view.pointer_part.x == part.x) && (s_view.pointer_part.y == part.y)));
    if (pictured && placed)
    {
        return;
    }
    CliViewOrder order = {
        .type = CLI_VIEW_ORDER_POINTER, .surface = surface, .pointer = 0u, .part = part, .shown = shown};
    const int picture_sent = !pictured && !s_view.pointer_taking;
    if (picture_sent)
    {
        order.raster.pixels = (GuiColor *)EMBED_CALL(gui_pointer_raster.picture, GuiPointerRasterCfg, .pointer = record,
                                                     .palette = window->palette, .scale = scale);
    }
    else if (placed)
    {
        // the picture waits on the one on its way, and the place is where the last order put it
        return;
    }
    if (!EMBED_CALL(view_order_write, ViewThreadCtx, .order = &order))
    {
        return;
    }
    s_view.pointer_surface = surface;
    s_view.pointer_part = part;
    s_view.pointer_shown = shown;
    if (picture_sent)
    {
        s_view.pointer_record = record;
        s_view.pointer_shape = record->shape;
        s_view.pointer_bakes = record->sheet.bakes;
        s_view.pointer_taking = 1;
    }
}

// Each hand ordered onto its own surface where it changed, the main window's at the main window's scale. A hand's
// picture is its shape's sprite baked in the hand's mark, the palette's mark color at the hand's place. A new shape,
// scale or mark sends the picture, and a move the place alone. A picture still on its way lets only the place go. A
// hand that is not in use is off its surface. A full ring leaves the order to the next pass
static void view_hands_follow(void)
{
    GuiWindow *const window = &s_view.window;
    const int scale = window->frame.scale;
    for (unsigned int at = 1u; at <= GUI_WINDOW_HANDS; at += 1u)
    {
        GuiHand *const hand = &window->hands[at - 1u];
        ViewHandSent *const sent = &s_view.hand_sent[at];
        const GuiColor fill = window->palette->mark[at - 1u];
        const int shown = hand->used && hand->shown && !window->lock_wanted;
        const GuiRect part = shown ? EMBED_CALL(gui_pointer_hand.rect, GuiPointerHandCfg, .shape = hand->shape,
                                                .scale = scale, .x = hand->x, .y = hand->y)
                                   : (GuiRect){0, 0, 0, 0};
        const int pictured =
            !shown || (sent->baked && (sent->shape == hand->shape) && (sent->scale == scale) && (sent->fill == fill));
        const int placed = (sent->shown == shown) && (!shown || ((sent->part.x == part.x) && (sent->part.y == part.y)));
        if (pictured && placed)
        {
            continue;
        }
        CliViewOrder order = {
            .type = CLI_VIEW_ORDER_POINTER, .surface = CLI_VIEW_MAIN, .pointer = at, .part = part, .shown = shown};
        const int picture_sent = !pictured && !sent->taking;
        if (picture_sent)
        {
            EMBED_CALL(gui_pointer_hand.bake, GuiPointerHandCfg, .shape = hand->shape, .scale = scale,
                       .palette = window->palette, .fill = fill, .picture = hand->picture);
            order.raster.pixels = hand->picture;
        }
        else if (placed)
        {
            continue;
        }
        if (!EMBED_CALL(view_order_write, ViewThreadCtx, .order = &order))
        {
            continue;
        }
        sent->part = part;
        sent->shown = shown;
        if (picture_sent)
        {
            sent->baked = 1;
            sent->shape = hand->shape;
            sent->scale = scale;
            sent->fill = fill;
            sent->taking = 1;
        }
    }
}

// The mouse's raw input and the pointer's lock ordered of the main window's system where the window's wish for them
// changed. A full ring leaves the order to the next pass
static void view_raw_follow(void)
{
    const GuiWindow *const window = &s_view.window;
    if (window->raw_wanted != s_view.raw_ordered)
    {
        const CliViewOrder order = {.type = CLI_VIEW_ORDER_ACT,
                                    .act = window->raw_wanted ? GUI_ACT_RAW_ON : GUI_ACT_RAW_OFF};
        if (EMBED_CALL(view_order_write, ViewThreadCtx, .order = &order))
        {
            s_view.raw_ordered = window->raw_wanted;
        }
    }
    if (window->lock_wanted != s_view.lock_ordered)
    {
        const CliViewOrder order = {.type = CLI_VIEW_ORDER_ACT,
                                    .act = window->lock_wanted ? GUI_ACT_LOCK_ON : GUI_ACT_LOCK_OFF};
        if (EMBED_CALL(view_order_write, ViewThreadCtx, .order = &order))
        {
            s_view.lock_ordered = window->lock_wanted;
        }
    }
}

// The system's decorations ordered of the main window's system where View's System Title Bar changed. A full ring
// leaves the order to the next pass
static void view_title_follow(void)
{
    const GuiWindow *const window = &s_view.window;
    if (window->system_title != s_view.title_ordered)
    {
        const CliViewOrder order = {.type = CLI_VIEW_ORDER_ACT,
                                    .act = window->system_title ? GUI_ACT_DECORATED : GUI_ACT_UNDECORATED};
        if (EMBED_CALL(view_order_write, ViewThreadCtx, .order = &order))
        {
            s_view.title_ordered = window->system_title;
        }
    }
}

// each move to the next monitor that a command asked for, ordered of the system. A full ring keeps the rest for the
// next frame
static void view_display_follow(void)
{
    const GuiWindow *const window = &s_view.window;
    const CliViewOrder order = {.type = CLI_VIEW_ORDER_ACT, .act = GUI_ACT_DISPLAY_NEXT};
    while ((s_view.displays_ordered != window->displays_moved) &&
           EMBED_CALL(view_order_write, ViewThreadCtx, .order = &order))
    {
        s_view.displays_ordered += 1u;
    }
    // each minimize that a command asked for, in the same way
    const CliViewOrder minimized = {.type = CLI_VIEW_ORDER_ACT, .act = GUI_ACT_MINIMIZE};
    while ((s_view.minimized_ordered != window->minimized_asked) &&
           EMBED_CALL(view_order_write, ViewThreadCtx, .order = &minimized))
    {
        s_view.minimized_ordered += 1u;
    }
}

// what the view's thread runs until the view ends: every event in turn, the window's modules stepped, and the tick
// where its time came. Also what is due, drawn. The window's own moving things come to it by the clock. Each comes no
// sooner than the monitor's next refresh after the last frame on show
static void view_run(void *context)
{
    (void)context;
    GuiWindow *const window = &s_view.window;
    for (;;)
    {
        const unsigned int seen = EMBED_CALL(cli_wake_internal.wake_read, CliWakeCtx, .wake = &s_view.wake);
        // A move of the pointer less than a refresh after the last pass waits for the display's next refresh. Then the
        // pass takes it with each move that came during the wait. A wake that wants a pass at once ends this rule
        const unsigned long long since_pass_ms = cli_clock_milliseconds() - s_view.pass_ms;
        if ((EMBED_ATOMIC_LOAD(&s_view.move_waiting) != 0u) &&
            (EMBED_ATOMIC_LOAD(&s_view.prompt_wakes) == s_view.prompt_taken) && (since_pass_ms < s_view.frame_ms))
        {
            s_frame_telemetry.paced_passes += 1ULL;
            if (!gui_system_refresh_wait())
            {
                // the rest of a refresh is less than frame_ms, an unsigned int
                EMBED_CALL(query_milliseconds_internal.pause, QueryMillisecondsCtx,
                           .milliseconds = (unsigned int)(s_view.frame_ms - since_pass_ms));
            }
        }
        // The pass takes the moves in the ring as it clears the mark. A move after the clear wakes the next pass
        (void)EMBED_ATOMIC_EXCHANGE_32(&s_view.move_waiting, 0u);
        s_view.prompt_taken = EMBED_ATOMIC_LOAD(&s_view.prompt_wakes);
        s_view.pass_ms = cli_clock_milliseconds();
        s_frame_telemetry.passes += 1ULL;
        const unsigned long long events_from_us = cli_clock_microseconds();
        view_resizes_take();
        view_events_take();
        EMBED_CALL(gui_window_table.step, GuiWindowCfg, .window = window);
        // the inputs the window's own pointer drove in the step, each taken as the system's own is
        for (unsigned int at = 0u; at < window->driven_count; at += 1u)
        {
            view_input(&(ViewThreadCtx){.input = &window->driven[at]});
        }
        window->driven_count = 0u;
        const unsigned long long events_took_us = cli_clock_microseconds() - events_from_us;
        s_frame_telemetry.events_us += events_took_us;
        s_frame_telemetry.events_max_us =
            (events_took_us > s_frame_telemetry.events_max_us) ? events_took_us : s_frame_telemetry.events_max_us;
        const unsigned long long frame_from_us = cli_clock_microseconds();
        const unsigned long long now_ms = cli_clock_milliseconds();
        if ((s_view.tick_at_ms != 0ULL) && (now_ms >= s_view.tick_at_ms))
        {
            s_view.tick_at_ms = 0ULL;
            EMBED_CALL(gui_window_table.tick, GuiWindowCfg, .window = window);
        }
        // the call moves the pointer's surface before it draws the frame. Thus a move waits on no frame
        view_pointer_follow();
        view_hands_follow();
        view_raw_follow();
        view_title_follow();
        view_display_follow();
        view_preferences_follow();
        view_dialog_follow();
        view_floated_follow();
        // a command asked the window to close
        if (window->closing && !s_view.close_ordered)
        {
            const CliViewOrder order = {.type = CLI_VIEW_ORDER_ACT, .act = GUI_ACT_CLOSE};
            s_view.close_ordered = EMBED_CALL(view_order_write, ViewThreadCtx, .order = &order);
        }
        view_frame();
        if (EMBED_ATOMIC_LOAD(&s_view.ending) != 0u)
        {
            break;
        }
        const unsigned long long after_from_us = cli_clock_microseconds();
        s_frame_telemetry.frame_part_us += after_from_us - frame_from_us;
        const unsigned long long after =
            EMBED_CALL(cli_window_input.timeout_ms, GuiWindowInputCfg, .window_read = window);
        const unsigned long long scanned_us = cli_clock_microseconds();
        s_frame_telemetry.after_us += scanned_us - after_from_us;
        // a pass that draws no frame logs the telemetry too
        EMBED_CALL(view_frame_telemetry_log, ViewThreadCtx, .now_us = scanned_us);
        if (after == 0ULL)
        {
            s_view.tick_at_ms = 0ULL;
            EMBED_CALL(cli_wake_internal.wake_wait_seen, CliWakeCtx, .wake = &s_view.wake, .seen = seen);
            continue;
        }
        // While a part of the window moves, or the editor's scroll moves, each pass waits for the last frame on the
        // screen. Then the pass waits for the display's next refresh, and the next pass draws the next frame. A present
        // can return at once. The refresh paces the frames, and the present does not. A system with no refresh to
        // wait for sleeps one refresh. Windows waits on the refresh, because a timed wait there sleeps to the step of
        // the system timer
        if (window->autohide_moving || window->scroll_moving || window->buttons_moving)
        {
            s_view.tick_at_ms = cli_clock_milliseconds();
            s_frame_telemetry.moving_passes += 1ULL;
            if (s_view.presenting_main)
            {
                EMBED_CALL(cli_wake_internal.wake_wait_seen, CliWakeCtx, .wake = &s_view.wake, .seen = seen);
            }
            // A pass with no frame to show waits on the refresh too. No moving pass runs more often than the refresh
            if (!gui_system_refresh_wait())
            {
                EMBED_CALL(query_milliseconds_internal.pause, QueryMillisecondsCtx, .milliseconds = s_view.frame_ms);
            }
            continue;
        }
        const unsigned long long since_ms = cli_clock_milliseconds() - s_view.presented_ms;
        const unsigned long long refresh_ms = (since_ms < s_view.frame_ms) ? s_view.frame_ms - since_ms : 0ULL;
        const unsigned long long wait_ms = (after > refresh_ms) ? after : refresh_ms;
        const unsigned int source = gui_window_timeout_source();
        if (source < GUI_WINDOW_WAKES)
        {
            s_frame_telemetry.woken_by[source] += 1ULL;
        }
        s_view.tick_at_ms = cli_clock_milliseconds() + wait_ms;
        (void)EMBED_CALL(cli_wake_internal.wake_wait_seen_for, CliWakeCtx, .wake = &s_view.wake, .seen = seen,
                         .milliseconds_u64 = wait_ms);
    }
    s_view.icon_small.pixels = NULL;
    s_view.icon_small.width = 0u;
    s_view.icon_small.height = 0u;
    s_view.icon_large.pixels = NULL;
    s_view.icon_large.width = 0u;
    s_view.icon_large.height = 0u;
    EMBED_CALL(gui_window_table.end, GuiWindowCfg, .window = window);
    (void)EMBED_ATOMIC_ADD_32(&s_view.running, (embed_u32)-1);
    EMBED_CALL(cli_wake_internal.wake_all, CliWakeCtx, .wake = &s_view.ended);
}

// what a module's thread brings, a command through the interface, a server's report or a line the walk colored, wakes
// the view's thread
static void view_woken(void)
{
    (void)EMBED_ATOMIC_ADD_32(&s_view.prompt_wakes, 1u);
    EMBED_CALL(cli_wake_internal.wake_all, CliWakeCtx, .wake = &s_view.wake);
}

// the rings and the maps set out in one cell, whichever bytes each takes. 1, or 0 where the call cannot take the cell
static int view_cell_init(void)
{
    const embed_word event_bytes = (embed_word)CLI_VIEW_EVENTS * CLI_VIEW_EVENT_SEGMENT;
    const embed_word order_bytes = (embed_word)CLI_VIEW_ORDERS * CLI_VIEW_ORDER_SEGMENT;
    const embed_word map_bytes = sizeof(CliViewHits) + (GUI_WINDOW_HIT_CLIENTS * sizeof(GuiRect));
    // a surface's maps: one an entry of its ring, and the one the system's thread retains
    const embed_word maps_each = (embed_word)CLI_VIEW_HITS_SLOTS + 1u;
    const embed_word maps_bytes = (embed_word)CLI_VIEW_SURFACES * maps_each * map_bytes;
    // the rings and the maps are the view's part of the rings block
    s_view.cell = EMBED_CALL(cli_rings.part, CliRingsPartCfg, .part = CLI_RINGS_VIEW);
    memor.set(&(MemoriaCfg){
        .dst = s_view.cell + event_bytes + CLI_VIEW_EVENT_BYTES + order_bytes, .val = 0, .bytes = maps_bytes});
    (void)anularis.init(&(AnularisCfg){
        .ring = &s_view.event_ring, .buf = s_view.cell, .capacity = event_bytes, .segment_count = CLI_VIEW_EVENTS});
    (void)anularis.init(&(AnularisCfg){.ring = &s_view.event_bytes_ring,
                                       .buf = s_view.cell + event_bytes,
                                       .capacity = CLI_VIEW_EVENT_BYTES,
                                       .segment_count = 1u});
    (void)anularis.init(&(AnularisCfg){.ring = &s_view.order_ring,
                                       .buf = s_view.cell + event_bytes + CLI_VIEW_EVENT_BYTES,
                                       .capacity = order_bytes,
                                       .segment_count = CLI_VIEW_ORDERS});
    embed_u8 *map = s_view.cell + event_bytes + CLI_VIEW_EVENT_BYTES + order_bytes;
    // the maps lie on a boundary of the rings' segments and their rectangles after them
    CliViewHits *const headers = (CliViewHits *)(void *)map;
    GuiRect *const rects = (GuiRect *)(void *)(headers + ((embed_word)CLI_VIEW_SURFACES * maps_each));
    // the map rings' entries after the rectangles, each surface's run of them zeros as the view begins
    EmbedTicketRingSlot *const slots =
        (EmbedTicketRingSlot *)(void *)(rects + ((embed_word)CLI_VIEW_SURFACES * maps_each * GUI_WINDOW_HIT_CLIENTS));
    memor.set(&(MemoriaCfg){.dst = slots,
                            .val = 0,
                            .bytes = (unsigned long long)CLI_VIEW_SURFACES * CLI_VIEW_HITS_SLOTS *
                                     sizeof(EmbedTicketRingSlot)});
    for (unsigned int surface = 0u; surface < CLI_VIEW_SURFACES; surface += 1u)
    {
        CliViewHitsTransfer *const transfer = &s_view.hits[surface];
        transfer->buffer = headers + (surface * maps_each);
        transfer->retained = transfer->buffer + CLI_VIEW_HITS_SLOTS;
        transfer->ticket = 0u;
        transfer->taken = 0u;
        EMBED_CALL(embed_ticket_ring_begin, EmbedTicketRingBeginCfg, &transfer->ring,
                   slots + (surface * CLI_VIEW_HITS_SLOTS), CLI_VIEW_HITS_SHIFT);
        for (unsigned int at = 0u; at < maps_each; at += 1u)
        {
            transfer->buffer[at].client = rects + ((((embed_word)surface * maps_each) + at) * GUI_WINDOW_HIT_CLIENTS);
        }
    }
    return 1;
}

int cli_view_begin(const CliViewBeginCfg *args)
{
    memor.set(&(MemoriaCfg){.dst = &s_view, .val = 0, .bytes = sizeof(s_view)});
    s_view.woken = args->woken;
    s_view.context = args->context;
    s_view.frame_ms = GUI_VIEW_FRAME_MS;
    if (!view_cell_init())
    {
        mmgr_line_put(args->err_msg, cli_message("thread.not-enough-memory-view"));
        return 0;
    }
    if (!EMBED_CALL(gui_window_woken.begin, GuiWindowWokenCfg, .window = &s_view.window, .err_msg = args->err_msg,
                    .display_width = args->display_width, .display_height = args->display_height))
    {
        return 0;
    }
    cli_command_line_tree_begin(view_woken);
    EMBED_CALL(gui_window_table.start, GuiWindowCfg, .window = &s_view.window, .woken = view_woken);
    s_view.thread.run = view_run;
    s_view.thread.context = NULL;
    s_view.thread.priority = PLATFORM_PRIORITY_WORK;
    (void)EMBED_ATOMIC_ADD_32(&s_view.running, 1u);
    if (!EMBED_CALL(cli_thread_internal.thread_start, CliThreadCtx, .thread = &s_view.thread))
    {
        (void)EMBED_ATOMIC_ADD_32(&s_view.running, (embed_u32)-1);
        mmgr_line_put(args->err_msg, cli_message("thread.cannot-start-view-s"));
        EMBED_CALL(gui_window_table.end, GuiWindowCfg, .window = &s_view.window);
        cli_command_line_tree_end();
        return 0;
    }
    return 1;
}

void cli_view_end(void)
{
    EMBED_ATOMIC_STORE(&s_view.ending, 1u);
    EMBED_ATOMIC_ORDERED();
    EMBED_CALL(cli_wake_internal.wake_all, CliWakeCtx, .wake = &s_view.wake);
    // the call reads the wake before the test. Thus a view that ends between the two ends the wait at once
    for (;;)
    {
        const unsigned int seen = EMBED_CALL(cli_wake_internal.wake_read, CliWakeCtx, .wake = &s_view.ended);
        if (EMBED_ATOMIC_LOAD(&s_view.running) == 0u)
        {
            break;
        }
        EMBED_CALL(cli_wake_internal.wake_wait_seen, CliWakeCtx, .wake = &s_view.ended, .seen = seen);
    }
    cli_command_line_tree_end();
    s_view.cell = NULL;
}
