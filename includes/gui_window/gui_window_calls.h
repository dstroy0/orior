// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// gui_window_calls.h: the part of window.h that the platform and the shared headers under includes/ use. The
// module of the command line includes it too
#ifndef GUI_WINDOW_CALLS_H
#define GUI_WINDOW_CALLS_H
#include "../../../includes/gui_window/gui_window_calls.h"
#include "../gui_menubar/gui_menubar_calls.h"
#include "../system_calls/system_calls.h"
#include "../window/base.h"
#include "../window/block.h"
#include "../window/busy.h"
#include "../window/claim.h"
#include "../window/dialog.h"
#include "../window/docks.h"
#include "../window/ground.h"
#include "../window/pointer.h"
#include "../window/side_menu.h"
#include "../window/sides.h"
#include "../window/tip.h"
#include "../window/wordmark.h"
#include "embed_dispatch_layout.h"

// The resize border's width in the page's pixels. Then the rectangles a map of what a pixel is on holds: each title,
// each open menu and the eye. Then the milliseconds of one refresh of a monitor before the system sends its own. Last,
// the
#define GUI_BORDER 5
#define GUI_WINDOW_HIT_CLIENTS (GUI_MENUBAR_TITLES + GUI_MENU_LEVELS + 1u + GUI_TOP_MENU_TOOLS + 1u)
#define GUI_VIEW_FRAME_MS 17u
// The least milliseconds between two releases of the cellblock's free pages to the system, on ticks that run for other
// reasons. Then the bytes of the RAM readout's last digit, a tenth of a megabyte
#define GUI_MEMORY_MS 2000ULL
#define GUI_MEMORY_TENTH (1024ULL * 1024ULL / 10ULL)
// the growth of the working set after the last release that starts the next release: the pool's least released span
#define GUI_MEMORY_GROWN (64ULL << 10u)
// the inputs the window's own pointer drives that wait for the view's thread at once: a drag's press, its places and
// its release
#define GUI_WINDOW_DRIVEN 64u
// The hands: the pointers beside the window's own, each driven through the door under a name. Each has a surface of
// the system's own and a mark. A hand's mark is the palette's mark color at the hand's place in the ring. Its picture
// is the pointer's sprite baked in that color. The hands and the window's own pointer take the system's surfaces, one
// each
#define GUI_WINDOW_HANDS 8u
// the bytes of a hand's name: a sender's name, which a host name of 255 bytes fills
#define GUI_WINDOW_HAND_NAME 256u
// A glide's speed in the client's pixels a second, if the pointer command gives none, and the longest time a frame
// counts toward it. A stall moves the pointer no further than that.
#define GUI_GLIDE_SPEED 1600u
#define GUI_GLIDE_STALL_MS 100ULL
_Static_assert(GUI_WINDOW_HANDS <= GUI_MARKS, "each hand has a mark color of the palette's ring");

#endif
