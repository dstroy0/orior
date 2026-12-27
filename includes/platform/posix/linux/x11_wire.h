// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// x11_wire.h: a client of the X Window System protocol, version 11, with no C library and no Xlib. It speaks the
// encoding of the core protocol of xorgproto's specs/xproto/encoding.xml. It also speaks the parts of XInputExtension
// (XI2proto.txt) and of SHAPE (specs/xextproto/shape.xml) that the window of the platform uses. The connection, the
// authorization and the keyboard follow the reference implementation of X.Org: libxcb, libXau and libX11.
//
// A connection is one record of a fixed pool, and no call takes memory from a heap. One thread uses a connection at a
// time, as Xlib requires of a display that XInitThreads did not prepare
#ifndef X11_WIRE_H
#define X11_WIRE_H

#if defined(__linux__)

#include "embed_types.h"

// the id of a resource or an atom of the server, and the id of none
typedef embed_u32 X11Id;
#define X11_NONE 0u

// the connections open at once: the main window's, and the surfaces' of the pointers. Also one that a call opens and
// closes to read the size of the screen
#define X11_WIRES 4u
// the bytes of one connection's buffer of requests, and of its buffer of what the server sends
#define X11_OUT_BYTES 65536u
#define X11_IN_BYTES 65536u
// the events that one connection keeps until the program reads them, and the bytes that it keeps of each. A generic
// event longer than X11_EVENT_BYTES keeps its first X11_EVENT_BYTES
#define X11_EVENTS 256u
#define X11_EVENT_BYTES 256u
// the pixmap formats that one connection keeps from the setup of the server
#define X11_FORMATS 32u

// the atoms that the core protocol defines, as the encoding numbers them
#define X11_ATOM_ATOM 4u
#define X11_ATOM_CARDINAL 6u
#define X11_ATOM_STRING 31u
#define X11_ATOM_WINDOW 33u
#define X11_ATOM_WM_NAME 39u
#define X11_ATOM_WM_NORMAL_HINTS 40u
#define X11_ATOM_WM_SIZE_HINTS 41u
#define X11_ATOM_WM_TRANSIENT_FOR 68u

// the codes of the events, the top bit of a code taken off. The top bit marks an event that SendEvent made
#define X11_KEY_PRESS 2u
#define X11_KEY_RELEASE 3u
#define X11_BUTTON_PRESS 4u
#define X11_BUTTON_RELEASE 5u
#define X11_MOTION_NOTIFY 6u
#define X11_ENTER_NOTIFY 7u
#define X11_LEAVE_NOTIFY 8u
#define X11_FOCUS_IN 9u
#define X11_FOCUS_OUT 10u
#define X11_KEYMAP_NOTIFY 11u
#define X11_EXPOSE 12u
#define X11_NO_EXPOSURE 14u
#define X11_DESTROY_NOTIFY 17u
#define X11_UNMAP_NOTIFY 18u
#define X11_MAP_NOTIFY 19u
#define X11_CONFIGURE_NOTIFY 22u
#define X11_PROPERTY_NOTIFY 28u
#define X11_CLIENT_MESSAGE 33u
#define X11_MAPPING_NOTIFY 34u
#define X11_GENERIC_EVENT 35u

// the bits of SETofEVENT
#define X11_KEY_PRESS_MASK 0x00000001u
#define X11_KEY_RELEASE_MASK 0x00000002u
#define X11_BUTTON_PRESS_MASK 0x00000004u
#define X11_BUTTON_RELEASE_MASK 0x00000008u
#define X11_LEAVE_WINDOW_MASK 0x00000020u
#define X11_POINTER_MOTION_MASK 0x00000040u
#define X11_EXPOSURE_MASK 0x00008000u
#define X11_STRUCTURE_NOTIFY_MASK 0x00020000u
#define X11_SUBSTRUCTURE_NOTIFY_MASK 0x00080000u
#define X11_SUBSTRUCTURE_REDIRECT_MASK 0x00100000u
#define X11_FOCUS_CHANGE_MASK 0x00200000u
#define X11_PROPERTY_CHANGE_MASK 0x00400000u

// the bits of SETofKEYBUTMASK
#define X11_SHIFT_MASK 0x0001u
#define X11_LOCK_MASK 0x0002u
#define X11_CONTROL_MASK 0x0004u
#define X11_MOD1_MASK 0x0008u

// the bits of the values of a window that X11Attributes holds, as CreateWindow numbers them
#define X11_CW_BACK_PIXMAP 0x00000001u
#define X11_CW_BACK_PIXEL 0x00000002u
#define X11_CW_BORDER_PIXEL 0x00000008u
#define X11_CW_OVERRIDE_REDIRECT 0x00000200u
#define X11_CW_EVENT_MASK 0x00000800u
#define X11_CW_COLORMAP 0x00002000u
#define X11_CW_CURSOR 0x00004000u

// the classes of a window, and the class of a visual of true color
#define X11_COPY_FROM_PARENT 0u
#define X11_INPUT_OUTPUT 1u
#define X11_TRUE_COLOR 4u

// the bits of the values of ConfigureWindow, and the stack mode that raises a window
#define X11_CONFIG_X 0x0001u
#define X11_CONFIG_Y 0x0002u
#define X11_CONFIG_WIDTH 0x0004u
#define X11_CONFIG_HEIGHT 0x0008u
#define X11_CONFIG_STACK_MODE 0x0040u
#define X11_STACK_ABOVE 0u

// the modes of ChangeProperty, the status of a grab that took, and the mode of a crossing that is no grab's
#define X11_PROP_MODE_REPLACE 0u
#define X11_GRAB_SUCCESS 0u
#define X11_NOTIFY_NORMAL 0u

// The operation, the kinds and the orderings of SHAPE's requests (shapeconst.h, and the ordering of SetClipRectangles
// in the core protocol). The kind `X11_SHAPE_BOUNDING` is the window's outline, and `X11_SHAPE_INPUT` is where it
// takes input
#define X11_SHAPE_SET 0u
#define X11_SHAPE_BOUNDING 0u
#define X11_SHAPE_INPUT 2u
#define X11_SHAPE_UNSORTED 0u
#define X11_SHAPE_YX_BANDED 3u

// the value-mask bits of a GC's function, its foreground and its graphics exposures, in CreateGC and ChangeGC. Then
// the function that ORs the source into the destination
#define X11_GC_FUNCTION 0x00000001u
#define X11_GC_FOREGROUND 0x00000004u
#define X11_GC_GRAPHICS_EXPOSURES 0x00010000u
#define X11_GX_OR 7u

// the device that XISelectEvents names for every master device, and the type of a raw motion of XI 2
#define X11_XI_ALL_MASTER_DEVICES 1u
#define X11_XI_RAW_MOTION 17u

// the keysym of no symbol
#define X11_NO_SYMBOL 0u

// One connection to a server
typedef struct X11Wire X11Wire;

// A RECTANGLE of the core protocol: its top left, an INT16 each, and its sides, a CARD16 each
typedef struct
{
    int x;
    int y;
    unsigned int width;
    unsigned int height;
} X11Rectangle;

// What the setup of the server gave of the screen that DISPLAY names: its number, its root window and its default
// colormap. Also its root visual and depth, and its sides in pixels and in millimeters. Last, the first visual of depth
// 32 of class TrueColor, X11_NONE where the screen has none
typedef struct
{
    unsigned int number;
    X11Id root;
    X11Id colormap;
    X11Id root_visual;
    unsigned int root_depth;
    unsigned int width;
    unsigned int height;
    unsigned int width_mm;
    unsigned int height_mm;
    X11Id visual_32;
} X11Screen;

// One event, decoded. `code` has the top bit taken off, and `time` is the server's time of an input event, in
// milliseconds. The fields that the code of the event does not carry are 0. `record` points at the whole record of the
// event, `record_length` bytes. For a generic event, `body` points at the bytes after the first 32 of the record,
// `body_length` of them [BORROWS: valid until the next call on the connection]
typedef struct
{
    unsigned int code;
    unsigned int detail;
    embed_u32 time;
    X11Id window;
    X11Id atom;
    int root_x;
    int root_y;
    int x;
    int y;
    unsigned int width;
    unsigned int height;
    unsigned int state;
    unsigned int mode;
    unsigned int count;
    unsigned int format;
    embed_u32 data[5];
    unsigned int extension;
    unsigned int evtype;
    const unsigned char *body;
    unsigned int body_length;
    const unsigned char *record;
    unsigned int record_length;
} X11Event;

// The values of a window that CreateWindow and ChangeWindowAttributes send, each where `value_mask` has its bit
typedef struct
{
    embed_u32 value_mask;
    X11Id background_pixmap;
    embed_u32 background_pixel;
    embed_u32 border_pixel;
    unsigned int override_redirect;
    embed_u32 event_mask;
    X11Id colormap;
    X11Id cursor;
} X11Attributes;

// A window that CreateWindow makes: its id, its parent, its place and sides, and its border. Also its depth, its class
// and its visual, X11_COPY_FROM_PARENT for each of the three where it takes its parent's. Last, its values
typedef struct
{
    X11Id window;
    X11Id parent;
    int x;
    int y;
    unsigned int width;
    unsigned int height;
    unsigned int border;
    unsigned int depth;
    unsigned int window_class;
    X11Id visual;
    X11Attributes attributes;
} X11WindowCfg;

// The pixels that PutImage puts in `drawable` of depth `depth` through `gc`, at its `x`, `y`. They are `width` by
// `height` pixels of 32 bits from the column `left` and the row `top` of `pixels`, a row every `row_pixels` pixels
typedef struct
{
    X11Id drawable;
    X11Id gc;
    unsigned int depth;
    const embed_u32 *pixels;
    unsigned int row_pixels;
    unsigned int left;
    unsigned int top;
    unsigned int width;
    unsigned int height;
    int x;
    int y;
} X11ImageCfg;

// The area that CopyArea copies through `gc`: `width` by `height` pixels from `src_x`, `src_y` of `src` to `dst_x`,
// `dst_y` of `dst`. The two drawables have the same root and the same depth
typedef struct
{
    X11Id src;
    X11Id dst;
    X11Id gc;
    int src_x;
    int src_y;
    int dst_x;
    int dst_y;
    unsigned int width;
    unsigned int height;
} X11AreaCfg;

// A property that GetProperty reads into `out` of `capacity` bytes: its type and its format. Also the bytes of its
// value that went into `out`, and the bytes after them that did not fit
typedef struct
{
    void *out;
    unsigned long long capacity;
    X11Id type;
    unsigned int format;
    unsigned long long bytes;
    unsigned long long after;
} X11Property;

// A connection opened to the display that DISPLAY names, with the authorization of the file of XAUTHORITY, else of
// $HOME/.Xauthority. Returns the connection, or EMBED_NULL where there is no DISPLAY, no server answered, or the server
// refused
X11Wire *x11_wire_open(void);

// the connection closed, and its record given back to the pool
void x11_wire_close(X11Wire *wire);

// the screen that DISPLAY names
const X11Screen *x11_wire_screen(const X11Wire *wire);

// the descriptor of the connection, for a wait beside other descriptors
int x11_wire_descriptor(const X11Wire *wire);

// the requests in the buffer sent: 1, or 0 where the connection broke
int x11_wire_flush(X11Wire *wire);

// an id for a new resource: the id, or X11_NONE where no id of the range that the server gave remains
X11Id x11_wire_id(X11Wire *wire);

// the events that wait, after the call sends the requests and reads what the server sent with no wait
unsigned int x11_wire_pending(X11Wire *wire);

// The next event into `event`, with a wait where none waits: 1, or 0 where the connection broke
int x11_wire_next(X11Wire *wire, X11Event *event);

// GetInputFocus, a round trip that returns after the server did every request before it: 1, or 0
int x11_wire_sync(X11Wire *wire);

// the errors of requests that no call waited for, and the events that the ring had no room for, since the open
unsigned long long x11_wire_errors(const X11Wire *wire);
unsigned long long x11_wire_dropped(const X11Wire *wire);

// the requests of the core protocol. A call with a reply waits for it, and returns 0 where the server sent an error
X11Id x11_intern_atom(X11Wire *wire, const char *name, int only_if_exists);
void x11_create_window(X11Wire *wire, const X11WindowCfg *cfg);
void x11_change_attributes(X11Wire *wire, X11Id window, const X11Attributes *attributes);
void x11_destroy_window(X11Wire *wire, X11Id window);
void x11_map_window(X11Wire *wire, X11Id window);
void x11_unmap_window(X11Wire *wire, X11Id window);
// the window's place and sides and stack mode, each where `value_mask` has its bit
void x11_configure_window(X11Wire *wire, X11Id window, unsigned int value_mask, int x, int y, unsigned int width,
                          unsigned int height);
// `width` and `height` of the drawable: 1, or 0
int x11_get_geometry(X11Wire *wire, X11Id drawable, unsigned int *width, unsigned int *height);
// `count` units of `format` bits at `data` written as the property
void x11_change_property(X11Wire *wire, X11Id window, X11Id property, X11Id type, unsigned int format, const void *data,
                         unsigned long long count);
// the property read from its start, of any type where `type` is X11_NONE: 1, or 0
int x11_get_property(X11Wire *wire, X11Id window, X11Id property, X11Id type, X11Property *property_out);
X11Id x11_get_selection_owner(X11Wire *wire, X11Id selection);
// a ClientMessage of format 32 about `window` of `type` with `data`, sent to `destination` for `event_mask`
void x11_client_message(X11Wire *wire, X11Id destination, embed_u32 event_mask, X11Id window, X11Id type,
                        const embed_u32 data[5]);
// The 32 bytes of `event` sent to `destination` for `event_mask`, with no propagation. Where `event_mask` is 0, the
// server gives the event to the client that made `destination`
void x11_send_event(X11Wire *wire, X11Id destination, embed_u32 event_mask, const unsigned char event[32]);
// the pointer grabbed to `window` with its events of `event_mask`, confined to `confine`: the status of the grab, or -1
int x11_grab_pointer(X11Wire *wire, X11Id window, int owner_events, unsigned int event_mask, X11Id confine);
void x11_ungrab_pointer(X11Wire *wire);
// `x`, `y` of `from` as a place of `to`, into `to_x`, `to_y`: 1, or 0
int x11_translate(X11Wire *wire, X11Id from, X11Id to, int x, int y, int *to_x, int *to_y);
// the pointer moved to `x`, `y` of `to`
void x11_warp_pointer(X11Wire *wire, X11Id to, int x, int y);
void x11_create_pixmap(X11Wire *wire, X11Id pixmap, X11Id drawable, unsigned int depth, unsigned int width,
                       unsigned int height);
void x11_free_pixmap(X11Wire *wire, X11Id pixmap);
// a context of graphics with every default value
void x11_create_gc(X11Wire *wire, X11Id gc, X11Id drawable);
void x11_free_gc(X11Wire *wire, X11Id gc);
void x11_clear_area(X11Wire *wire, X11Id window, int x, int y, unsigned int width, unsigned int height);
// The pixels of `cfg`, split into requests that the largest request of the server holds, as XPutImage splits them.
// Returns 1, or 0 where no pixmap format of the depth has 32 bits a pixel
int x11_put_image(X11Wire *wire, const X11ImageCfg *cfg);
// a pixmap of depth 1 cleared to 0, as XCreateBitmapFromData writes it from bytes of 0
void x11_put_bitmap_cleared(X11Wire *wire, X11Id pixmap, X11Id gc, unsigned int width, unsigned int height);
void x11_create_colormap(X11Wire *wire, X11Id colormap, X11Id window, X11Id visual);
void x11_free_colormap(X11Wire *wire, X11Id colormap);
// a cursor of `source` through `mask_pixmap`, with the colors of its fore and its back black, its hot spot at 0, 0
void x11_create_cursor(X11Wire *wire, X11Id cursor, X11Id source, X11Id mask_pixmap);
void x11_free_cursor(X11Wire *wire, X11Id cursor);
// whether the server has the extension `name`, and its opcode, its first event and its first error
int x11_query_extension(X11Wire *wire, const char *name, unsigned int *opcode, unsigned int *first_event,
                        unsigned int *first_error);

// XIQueryVersion of the extension at `opcode` for `major`.`minor`: 1 where the server gave a version of major 2 or
// more, with the version it gave in `major_out` and `minor_out`, else 0
int x11_xi_query_version(X11Wire *wire, unsigned int opcode, unsigned int major, unsigned int minor,
                         unsigned int *major_out, unsigned int *minor_out);
// RandR's GetMonitors for the screen of `root`, with the extension at `opcode`: the active monitors' rectangles into
// `monitors`, as many as `max`, the server's primary first. Returns their count, or 0 where the server refused it
unsigned int x11_randr_monitors(X11Wire *wire, unsigned int opcode, X11Id root, X11Rectangle *monitors,
                                unsigned int max);
// XISelectEvents on `window` of the events of `event_mask`, one word of the types of XI 2, for `device`
void x11_xi_select_events(X11Wire *wire, unsigned int opcode, X11Id window, unsigned int device, embed_u32 event_mask);
// The raw value of the axis `axis` of a RawEvent of XI 2. The call reads it from the event's valuator mask and its
// list of raw values, as wireToRawEvent of libXi reads them. Returns 1 with the value in `value`, or 0 where the event
// has no such axis
int x11_xi_raw_axis(const X11Event *event, unsigned int axis, double *value);
// SHAPE's Rectangles of no rectangle on `window` for `kind`, an empty region
void x11_shape_cleared(X11Wire *wire, unsigned int opcode, X11Id window, unsigned int kind);
// SHAPE's Rectangles of the `count` rectangles of `rectangles` on `window` for `kind`, set as the region of that kind.
// `ordering` says how the rectangles lie, X11_SHAPE_UNSORTED where the caller does not know
void x11_shape_rectangles(X11Wire *wire, unsigned int opcode, X11Id window, unsigned int kind, unsigned int ordering,
                          const X11Rectangle *rectangles, unsigned int count);
// SHAPE's Mask of None on `window` for `kind`: the region of that kind taken away, and the kind's default again
void x11_shape_removed(X11Wire *wire, unsigned int opcode, X11Id window, unsigned int kind);
// ChangeGC of the foreground of `gc` to `pixel`, a pixel of the drawable's visual
void x11_change_gc_foreground(X11Wire *wire, X11Id gc, embed_u32 pixel);
// ChangeGC of the function of `gc`, X11_GX_OR or another of the core protocol's
void x11_change_gc_function(X11Wire *wire, X11Id gc, unsigned int function);
// ChangeGC of the graphics exposures of `gc`: 1 where a copy through `gc` sends GraphicsExposure or NoExposure
// events, 0 where it sends none
void x11_change_gc_graphics_exposures(X11Wire *wire, X11Id gc, unsigned int exposures);
// CopyArea of the area of `cfg`
void x11_copy_area(X11Wire *wire, const X11AreaCfg *cfg);
// PolyFillRectangle of the `count` rectangles of `rectangles` on `drawable` in the foreground of `gc`
void x11_poly_fill_rectangle(X11Wire *wire, X11Id drawable, X11Id gc, const X11Rectangle *rectangles,
                             unsigned int count);

// The keysym and the text of the key `keycode` with the modifiers `state`, as XLookupString of Xlib's core protocol
// gives them. The text is Latin-1 at max `capacity` bytes: its bytes, or 0 where the key gives none
unsigned int x11_key_lookup(X11Wire *wire, unsigned int keycode, unsigned int state, embed_u32 *keysym, char *text,
                            unsigned int capacity);

// The lower and the upper case of `keysym`, as Xlib's XConvertCase gives them. A legacy keysym goes to its code point
// through the exact mappings of keysymdef.h. The code point then goes through the simple case mappings of Unicode.
// The result goes back to a legacy keysym where one maps to it. x11_case_tables.h holds the three tables
void x11_keysym_case(embed_u32 keysym, embed_u32 *lower, embed_u32 *upper);

#endif

#endif
