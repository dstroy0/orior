// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// thread.h: the view's thread, the command line's own. The window is a pump and a blit. Its thread passes every event
// that the system gives it to the view's ring. It does each order that the view writes back, and shows the rasters that
// the orders hand it. It draws nothing, computes nothing and asks for no memory.
//
// All drawing happens on this thread, in memory that the command line owns. Each ring has one writer and one reader.
// The map of what a pixel is on goes over in three buffers: the writer's, the reader's, and one on its way. Thus
// neither side waits for the other (thread.c).
#ifndef CLI_VIEW_H
#define CLI_VIEW_H
#include "../../../includes/raster/raster.h"
#include "../../../includes/callback_cfg/callback_cfg.h"
#include "../../../includes/pool/pool.h"
#include "embed_atomic.h"
#include "embed_ticket_ring.h"
#include "../../../includes/window/input_event.h"
#include "memoria_anularis/memoria_anularis.h"

// what a pixel of the main window is on, as the window sets it out. A key sent on the name's pane names the wordmark,
// and no view takes it. In the terminal: its pane, a tab, a tab's ×, New Terminal, Split, and the panel on none of
// these. On the status bar: the notice it shows, the Silence beside it, and Do Not Disturb. In the side's pane: a row,
// and an action of the pane's head
#define CLI_HIT_NONE 0u
#define CLI_HIT_MENU_TITLE 1u
#define CLI_HIT_MENU_ROW 2u
#define CLI_HIT_TAB 3u
#define CLI_HIT_TAB_CLOSE 4u
#define CLI_HIT_TOOL 5u
#define CLI_HIT_PANE_ROW 6u
#define CLI_HIT_PANE_ACTION 7u
#define CLI_HIT_SUGGEST_ROW 9u
#define CLI_HIT_MAP 10u
#define CLI_HIT_EDITOR 11u
#define CLI_HIT_GUTTER 12u
#define CLI_HIT_WORDMARK 13u
#define CLI_HIT_HOVER_BOX 14u
#define CLI_HIT_SIGNATURE_BOX 15u
#define CLI_HIT_SUGGEST_LIST 16u
#define CLI_HIT_TERMINAL 17u
#define CLI_HIT_TERMINAL_TAB 18u
#define CLI_HIT_TERMINAL_TAB_CLOSE 19u
#define CLI_HIT_TERMINAL_NEW 20u
#define CLI_HIT_TERMINAL_SPLIT 21u
#define CLI_HIT_TERMINAL_PANEL 22u
#define CLI_HIT_STATUS_NOTICE 23u
#define CLI_HIT_STATUS_SILENCE 24u
#define CLI_HIT_STATUS_FOCUS 25u
#define CLI_HIT_FOOT_ROW 26u
#define CLI_HIT_FOOT_ACTION 27u
// on the view that is over the editor in its place: a control or a row of it, or none of them
#define CLI_HIT_WORK 28u
// the preview's rectangle beside the text or over it
#define CLI_HIT_PREVIEW 29u
// while the quick open is: a row of it, the rest of its box, and anywhere outside the box
#define CLI_HIT_QUICK_ROW 30u
#define CLI_HIT_QUICK_BOX 31u
#define CLI_HIT_QUICK_OUTSIDE 32u
// a crumb of the status bar, its place among the crumbs; and the change peek over the editor, its control
#define CLI_HIT_STATUS_CRUMB 33u
#define CLI_HIT_CHANGE_PEEK 34u
// a sticky row pinned over the editor's top, `row` its line
#define CLI_HIT_STICKY 35u
// a tool of the bar's, before the controls, `index` its place among them
#define CLI_HIT_BAR_TOOL 36u
// a row of the Definitions pane in its column at the right, `index` its row; and an action of its head, `index` which
#define CLI_HIT_DEFINITIONS_ROW 37u
#define CLI_HIT_DEFINITIONS_ACTION 38u
// a row of the pane in the side at the right, `index` its row; and an action of its head, `index` which
#define CLI_HIT_RIGHT_ROW 39u
#define CLI_HIT_RIGHT_ACTION 40u
// the label of a group of the tabs, `index` the group's first tab
#define CLI_HIT_TAB_GROUP 41u
// a button of the reader's toolbar, `index` its item
#define CLI_HIT_READER_TOOL 42u
// the reference peek over the editor, `level` the part of it and `index` the row of its list
#define CLI_HIT_REFERENCE_PEEK 43u

// A place on the screen in the system's own pixels, and whether the window filled its monitor there
typedef struct
{
    int x;
    int y;
    unsigned int width;
    unsigned int height;
    int maximized;
} CliWindowPosition;

// A monitor's area, in the system's own pixels
typedef struct
{
    int x;
    int y;
    unsigned int width;
    unsigned int height;
} CliWindowArea;

// the least size that a drag gives the window, and that a saved place reads back at, in pixels at a scale of one
#define CLI_POSITION_MIN_WIDTH 960u
#define CLI_POSITION_MIN_HEIGHT 600u

// the window's surfaces: the main window, Preferences' window, the dialog's window and the floated tool's window
#define CLI_VIEW_MAIN 0u
#define CLI_VIEW_PREFERENCES 1u
#define CLI_VIEW_DIALOG 2u
#define CLI_VIEW_FLOATED 3u
#define CLI_VIEW_SURFACES 4u

// where the pointer is: the client, and the caption that the system drags the window by. Also the borders and corners
// that the system resizes it by, and the three controls
#define GUI_HIT_CLIENT 0u
#define GUI_HIT_CAPTION 1u
#define GUI_HIT_LEFT 2u
#define GUI_HIT_RIGHT 3u
#define GUI_HIT_TOP 4u
#define GUI_HIT_BOTTOM 5u
#define GUI_HIT_TOP_LEFT 6u
#define GUI_HIT_TOP_RIGHT 7u
#define GUI_HIT_BOTTOM_LEFT 8u
#define GUI_HIT_BOTTOM_RIGHT 9u
#define GUI_HIT_MINIMIZE 10u
#define GUI_HIT_MAXIMIZE 11u
#define GUI_HIT_CLOSE 12u

// What the window does to itself through the system: minimized, maximized or restored, and closed. Then the mouse's raw
// input read and not read: each motion of the mouse comes as a relative input as well as a move. Then the pointer
// locked and freed: a locked pointer stays in the window's middle, and the system's moves of it come to nothing. Then
// the window moved to the next monitor in the system's order. It keeps its size and its place in the monitor's area, as
// far as the area holds it. A window that fills its monitor fills the next one.
//
// Last, the system's decorations on the window and off it. The system then draws the title bar, its controls and the
// border
#define GUI_ACT_MINIMIZE 0u
#define GUI_ACT_MAXIMIZE 1u
#define GUI_ACT_CLOSE 2u
#define GUI_ACT_RAW_ON 3u
#define GUI_ACT_RAW_OFF 4u
#define GUI_ACT_LOCK_ON 5u
#define GUI_ACT_LOCK_OFF 6u
#define GUI_ACT_DISPLAY_NEXT 7u
#define GUI_ACT_DECORATED 8u
#define GUI_ACT_UNDECORATED 9u

// the icon's sides in pixels, the small one the title's and the large one the taskbar's and the switcher's
#define GUI_ICON_SMALL 32u
#define GUI_ICON_LARGE 128u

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
    GuiInput input;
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
// A raster's pixels that are not NULL are a new picture. The system copies it, and tells the view that it took it. A
// `shown` of 0 takes the surface off the screen. A raster shown carries the theme's colors of the window's border, its
// accent with the focus and its divider without it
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
    GuiRect part;
    GuiRaster raster;
    GuiRaster raster_large;
    unsigned int pointer;
    int shown;
    GuiColor border_active;
    GuiColor border_inactive;
} CliViewOrder;

// What a pixel of a surface is on, as the view last set it out: the client's size and the resize border's width. Also
// the three controls, empty on a surface with none, the rectangles that the caption gives way to, and the caption. A
// surface of no width is the client everywhere
typedef struct
{
    unsigned int width;
    unsigned int height;
    int border;
    GuiRect minimize;
    GuiRect maximize;
    GuiRect close;
    GuiRect *client;
    unsigned int clients;
    GuiRect caption;
} CliViewHits;

// the events that the ring holds, a power of two, and the bytes of an event's segment. Also the bytes of the events'
// names and text on their way, and the bytes that one event's name or text may take. Last, the orders that the ring
// holds, a power of two, and the bytes of an order's segment
#define CLI_VIEW_EVENTS 256u
#define CLI_VIEW_EVENT_SEGMENT 128u
#define CLI_VIEW_EVENT_BYTES 4096u
#define CLI_VIEW_EVENT_TEXT 512u
#define CLI_VIEW_ORDERS 16u
#define CLI_VIEW_ORDER_SEGMENT 256u
// the maps of a surface on their way over at once, a power of two
#define CLI_VIEW_HITS_SHIFT 2u
#define CLI_VIEW_HITS_SLOTS (1u << CLI_VIEW_HITS_SHIFT)
// the bytes that the view's rings and maps take with `clients` rectangles a map. They are the events ring, the event
// bytes ring and the orders ring. Also each surface's maps: one for each entry of its ring, and one that the system's
// thread keeps. Last, each surface's map ring's entries. This is the view's part of the rings block
#define CLI_VIEW_RING_BYTES(clients_)                                                                                  \
    (((unsigned long long)CLI_VIEW_EVENTS * CLI_VIEW_EVENT_SEGMENT) + CLI_VIEW_EVENT_BYTES +                           \
     ((unsigned long long)CLI_VIEW_ORDERS * CLI_VIEW_ORDER_SEGMENT) +                                                  \
     ((unsigned long long)CLI_VIEW_SURFACES * ((unsigned long long)CLI_VIEW_HITS_SLOTS + 1ULL) *                       \
      (sizeof(CliViewHits) + ((unsigned long long)(clients_) * sizeof(GuiRect)))) +                                    \
     ((unsigned long long)CLI_VIEW_SURFACES * CLI_VIEW_HITS_SLOTS * sizeof(EmbedTicketRingSlot)))

// What wakes the system's thread, from any thread
typedef void (*CliViewWoken)(void *context);

// The view begun: the system's largest monitor's size for its framebuffers, and what wakes the system's thread
typedef struct
{
    CliViewWoken woken;
    void *context;
    unsigned int display_width;
    unsigned int display_height;
    VerbaLinea *err_msg;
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
    const CliViewHits *hits;
    const char *root;
    const CliWindowArea *areas;
    unsigned int count;
    CliWindowPosition *place;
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
// where a pixel is on `hits`, on any thread
unsigned int cli_view_hit_of(const CliViewThreadCfg *args);
// the window's place for each tree. The window saves it in the file `places` in orior's home as it closes, one record
// for each tree (place.c).
//
// the place saved for the tree `root`, fitted to the monitors `areas`, `count` of them, with the system's main one
// first, into `place`. 1, or 0 where the file holds none, where it is below the least size, or where there is no
// monitor
int cli_view_place_saved(const CliViewThreadCfg *args);
// `place` saved for `root`, beside the places of the other trees. The call saves nothing where `root` is NULL
void cli_view_place_store(const CliViewThreadCfg *args);

#endif
