// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// window_thread_calls.h: the part of thread.h that the platform and the shared headers under includes/ use. The
// module of the command line includes it too
#ifndef WINDOW_THREAD_CALLS_H
#define WINDOW_THREAD_CALLS_H
#include "../../base/callback_cfg/callback_cfg.h"
#include "../../base/pool/pool.h"
#include "../../base/system_calls/system_calls.h"
#include "../../graphics/raster/raster.h"
#include "../input_event.h"
#include "embed_atomic.h"
#include "embed_ticket_ring.h"
#include "memoria_anularis/memoria_anularis.h"

// A place on the screen in the system's own pixels, and whether the window filled its monitor there
typedef struct
{
    int x;
    int y;
    unsigned int width;
    unsigned int height;
    int maximized;
} WindowPosition;

// A monitor's area, in the system's own pixels
typedef struct
{
    int x;
    int y;
    unsigned int width;
    unsigned int height;
} WindowArea;

// the least size that a drag gives the window, and that a saved place reads back at, in pixels at a scale of one
#define POSITION_MIN_WIDTH 960u
#define POSITION_MIN_HEIGHT 600u

// where the pointer is: the client, and the caption that the system drags the window by. Also the borders and corners
// that the system resizes it by, and the three controls
#define HIT_CLIENT 0u
#define HIT_CAPTION 1u
#define HIT_LEFT 2u
#define HIT_RIGHT 3u
#define HIT_TOP 4u
#define HIT_BOTTOM 5u
#define HIT_TOP_LEFT 6u
#define HIT_TOP_RIGHT 7u
#define HIT_BOTTOM_LEFT 8u
#define HIT_BOTTOM_RIGHT 9u
#define HIT_MINIMIZE 10u
#define HIT_MAXIMIZE 11u
#define HIT_CLOSE 12u

// What the window does to itself through the system: minimized, maximized or restored, and closed. Then the mouse's raw
// input read and not read: each motion of the mouse comes as a relative input as well as a move. Then the pointer
// locked and freed: a locked pointer stays in the window's middle, and the system's moves of it come to nothing. Then
// the window moved to the next monitor in the system's order. It keeps its size and its place in the monitor's area, as
// far as the area holds it. A window that fills its monitor fills the next one.
//
// Last, the system's decorations on the window and off it. The system then draws the title bar, its controls and the
// border
#define ACT_MINIMIZE 0u
#define ACT_MAXIMIZE 1u
#define ACT_CLOSE 2u
#define ACT_RAW_ON 3u
#define ACT_RAW_OFF 4u
#define ACT_LOCK_ON 5u
#define ACT_LOCK_OFF 6u
#define ACT_DISPLAY_NEXT 7u
#define ACT_DECORATED 8u
#define ACT_UNDECORATED 9u

// the icon's sides in pixels, the small one the title's and the large one the taskbar's and the switcher's
#define THREAD_ICON_SMALL 32u
#define ICON_LARGE 128u

// the window's surfaces: the main window, Preferences' window, the dialog's window and the floated tool's window
#define VIEW_MAIN 0u
#define VIEW_PREFERENCES 1u
#define VIEW_DIALOG 2u
#define VIEW_FLOATED 3u
#define VIEW_SURFACES 4u

// What a pixel of a surface is on, as the view last set it out: the client's size and the resize border's width. Also
// the three controls, empty on a surface with none, the rectangles that the caption gives way to, and the caption. A
// surface of no width is the client everywhere
typedef struct
{
    unsigned int width;
    unsigned int height;
    int border;
    Rect minimize;
    Rect maximize;
    Rect close;
    Rect *client;
    unsigned int clients;
    Rect caption;
} ViewHits;

// the events that the ring holds, a power of two, and the bytes of an event's segment. Also the bytes of the events'
// names and text on their way, and the bytes that one event's name or text may take. Last, the orders that the ring
// holds, a power of two, and the bytes of an order's segment
#define VIEW_EVENTS 256u
#define VIEW_EVENT_SEGMENT 128u
#define VIEW_EVENT_BYTES 4096u
#define VIEW_EVENT_TEXT 512u
#define VIEW_ORDERS 16u
#define VIEW_ORDER_SEGMENT 256u
// the maps of a surface on their way over at once, a power of two
#define VIEW_HITS_SHIFT 2u
#define VIEW_HITS_SLOTS (1u << VIEW_HITS_SHIFT)
// the bytes that the view's rings and maps take with `clients` rectangles a map. They are the events ring, the event
// bytes ring and the orders ring. Also each surface's maps: one for each entry of its ring, and one that the system's
// thread keeps. Last, each surface's map ring's entries. This is the view's part of the rings block
#define VIEW_RING_BYTES(clients_)                                                                                      \
    (((unsigned long long)VIEW_EVENTS * VIEW_EVENT_SEGMENT) + VIEW_EVENT_BYTES +                                       \
     ((unsigned long long)VIEW_ORDERS * VIEW_ORDER_SEGMENT) +                                                          \
     ((unsigned long long)VIEW_SURFACES * ((unsigned long long)VIEW_HITS_SLOTS + 1ULL) *                               \
      (EMBED_SIZEOF(ViewHits) + ((unsigned long long)(clients_) * EMBED_SIZEOF(Rect)))) +                              \
     ((unsigned long long)VIEW_SURFACES * VIEW_HITS_SLOTS * EMBED_SIZEOF(EmbedTicketRingSlot)))

// What wakes the system's thread, from any thread
typedef void (*ViewWoken)(void *context);

#endif
