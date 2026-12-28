// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// thread.h: the view's thread, the command line's own. The window is a pump and a blit. Its thread passes every event
// that the system gives it to the view's ring. It does each order that the view writes back, and shows the rasters that
// the orders hand it. It draws nothing, computes nothing and asks for no memory.
//
// All drawing happens on this thread, in memory that the command line owns. Each ring has one writer and one reader.
// The map of what a pixel is on goes over in three buffers: the writer's, the reader's, and one on its way. Thus
// neither side waits for the other (thread.c).
#ifndef CLI_VIEW_H
#define CLI_VIEW_H
#include "base/callback_cfg/callback_cfg.h"
#include "base/pool/pool.h"
#include "graphics/raster/raster.h"
#include "window/input_event.h"
#include "window/window_thread/window_thread_calls.h"
#include "embed_atomic.h"
#include "embed_ticket_ring.h"
#include "gui_hits.h"
#include "memoria_anularis/memoria_anularis.h"

// what the system's thread passes the view in the event ring. A resize goes in a record of its own, apart from them:
//
// - an input.
// - a request from the system to close Preferences' window.
// - the window off the screen or back on it, `flag` 1 on.
// - the system's wish for less motion, `flag` 1 for less.
// - a raster that the view ordered shown.
// - a refusal by the system of Preferences' window.
// - a pointer's picture that the view ordered, copied.
// - Preferences' window closed as the view ordered. The system reads its raster no more.
// - the system's scheme, `flag` 1 for light.
#define CLI_VIEW_EVENT_INPUT 1u
#define CLI_VIEW_EVENT_CLOSING 2u
#define CLI_VIEW_EVENT_DISPLAYED 3u
#define CLI_VIEW_EVENT_MOTION 4u
#define CLI_VIEW_EVENT_PRESENTED 5u
#define CLI_VIEW_EVENT_REFUSED 6u
#define CLI_VIEW_EVENT_POINTER_TAKEN 7u
#define CLI_VIEW_EVENT_CLOSED 8u
#define CLI_VIEW_EVENT_SCHEME 9u

typedef struct
{
    unsigned int type;
    unsigned int surface;
    int flag;
    Input input;
    // the pointer surface a taken picture was for, as the order named it
    unsigned int pointer;
} CliViewEvent;

// what the view orders of the system's thread:
//
// - a raster shown on a surface, whole, or the rows of `part`.
// - the window minimized, maximized or closed.
// - Preferences' window opened at `width` by `height` over the main one, or closed.
// - the two icons given to the system, which copies them.
// - the dialog's window opened at `width` by `height`, modal over the surface `owner`, or closed.
// - the floated tool's window opened at `width` by `height` beside the main one, or closed.
// - the pointer surface `pointer` moved. The picture's top left goes to x, y of `part` in the client of `surface`, and
//   the picture is `part`'s width by its height.
//
// A raster's pixels that are not EMBED_NULL are a new picture. The system copies it, and tells the view that it took
// it. A `shown` of 0 takes the surface off the screen. A raster shown carries the theme's colors of the window's
// border, its accent with the focus and its divider without it
#define CLI_VIEW_ORDER_PRESENT 0u
#define CLI_VIEW_ORDER_PRESENT_PART 1u
#define CLI_VIEW_ORDER_ACT 2u
#define CLI_VIEW_ORDER_PREFERENCES_OPEN 3u
#define CLI_VIEW_ORDER_PREFERENCES_CLOSE 4u
#define CLI_VIEW_ORDER_ICON 5u
#define CLI_VIEW_ORDER_DIALOG_OPEN 6u
#define CLI_VIEW_ORDER_DIALOG_CLOSE 7u
#define CLI_VIEW_ORDER_POINTER 8u
#define CLI_VIEW_ORDER_FLOATED_OPEN 9u
#define CLI_VIEW_ORDER_FLOATED_CLOSE 10u

typedef struct
{
    unsigned int type;
    unsigned int surface;
    unsigned int owner;
    unsigned int act;
    unsigned int width;
    unsigned int height;
    Rect part;
    Raster raster;
    Raster raster_large;
    unsigned int pointer;
    int shown;
    Color border_active;
    Color border_inactive;
} CliViewOrder;

// The view begun: the system's largest monitor's size for its framebuffers, and what wakes the system's thread
typedef struct
{
    ViewWoken woken;
    void *context;
    unsigned int display_width;
    unsigned int display_height;
    VerbaLinea *err_msg;
    // where the begin puts View's System Title Bar of the settings: 1 where the window opens with the system's frame
    int *decorated_out;
} CliViewBeginCfg;

// the view's window and the tree begun, the window started on the tree, and the view's thread started. 1, or 0 with the
// reason written and nothing left in place
int cli_view_begin(const CliViewBeginCfg *args);
// the view ended, after the system's window closed. The thread ends, the tree's servers and processes end, and the call
// releases every cell of the view
void cli_view_end(void);
// the fields of a call from the system's thread: an `event` to put, and an `order` to take. Also a hit at `x`, `y` on
// `surface` or among `hits`. Last, the window's `place` on the tree `root`, read back from the `areas`, `count` of
// them, or stored
typedef struct
{
    const CliViewEvent *event;
    CliViewOrder *order;
    unsigned int surface;
    int x;
    int y;
    const ViewHits *hits;
    const char *root;
    const WindowArea *areas;
    unsigned int count;
    WindowPosition *place;
} CliViewThreadCfg;
// one event written from the system's thread alone, with its input's name or text. The call drops it where the ring
// cannot hold it
void cli_view_event(const CliViewThreadCfg *args);
// A size of the client of `surface`, from the system's thread alone. It comes with the scale that the system draws the
// client at, and the milliseconds of one refresh of its monitor. `sizing` is 1 while the resize goes on, and 0 where
// this size completes it
typedef struct
{
    unsigned int surface;
    unsigned int width;
    unsigned int height;
    int scale;
    unsigned int frame_ms;
    int sizing;
} CliViewResizeCfg;
// The size written into the record of the resize of its surface, over the size before it. A size after the last size
// of a resize begins a new one. The view's thread takes the newest size of each resize each pass
void cli_view_resize(const CliViewResizeCfg *args);
// the next order taken, from the system's thread alone. 1, or 0 where none waits
int cli_view_order(const CliViewThreadCfg *args);
// where a pixel of `surface` is, as the view last set it out, from the system's thread alone. It is one of the places
// above
unsigned int cli_view_hit(const CliViewThreadCfg *args);
// the window's place for each tree. The window saves it in the file `places` in orior's home as it closes, one record
// for each tree (place.c).
//
// the place saved for the tree `root`, fitted to the monitors `areas`, `count` of them, with the system's main one
// first, into `place`. 1, or 0 where the file holds none, where it is below the least size, or where there is no
// monitor
int cli_view_place_saved(const CliViewThreadCfg *args);
// `place` saved for `root`, beside the places of the other trees. The call saves nothing where `root` is EMBED_NULL
void cli_view_place_store(const CliViewThreadCfg *args);

#endif
