// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// macos_window.c: the window on macOS, through AppKit, which this C file reaches through the runtime of Objective-C.
// The first open makes three classes: a window of no border that can take the keys, its view, and a delegate for
// the window's notes. The view draws the raster that the window gets as an image of Core Graphics.
//
// The pixels of the system are the points of AppKit times the scale of the screen. A place on the screen counts from
// the top left of the main screen, as on Windows and on X11. The thread wakes through a source of the main run loop.
// The records of the windows, the surfaces of the pointers and the icon's pixels are this file's own
#if defined(__APPLE__)
#define _DARWIN_C_SOURCE
#include "../../../base/callback_cfg/callback_cfg.h"
#include "../../../text/messages/messages.h"
#include "../../../window/system.h"
#include "../../../window/window_thread/window_thread_calls.h"
#include "cellularum_laboro/cellularum_laboro.h"
#include "macos_pad.h"
#include "memoria_operor/memoria_operor.h"

#include "../../../base/system_calls/system_calls.h"

// The headers of the system have a type Rect of their own. They read it here as SystemRect, and Rect stays the type of
// raster.h
#define Rect SystemRect
#include <CoreFoundation/CoreFoundation.h>
#include <CoreGraphics/CoreGraphics.h>
#include <objc/message.h>
#include <objc/runtime.h>
#undef Rect

// the name of the note of a change of the wish for less motion, as AppKit exports it
extern id const NSWorkspaceAccessibilityDisplayOptionsDidChangeNotification;

// The constants of AppKit that the window names, as the headers of the macOS SDK give them. A C file cannot read the
// headers of AppKit, which are Objective-C
#define SYSTEM_STYLE_TITLED 1UL
#define SYSTEM_STYLE_CLOSABLE 2UL
#define SYSTEM_STYLE_RESIZABLE 8UL
#define SYSTEM_STYLE_MINIATURIZABLE 4UL
#define SYSTEM_BACKING_BUFFERED 2UL
#define SYSTEM_POLICY_REGULAR 0L
#define SYSTEM_EVENT_APPLICATION_DEFINED 15UL
#define SYSTEM_EVENT_MASK_ANY (~0UL)
#define SYSTEM_FLAG_SHIFT (1UL << 17u)
#define SYSTEM_FLAG_CONTROL (1UL << 18u)
#define SYSTEM_FLAG_OPTION (1UL << 19u)
#define SYSTEM_FLAG_COMMAND (1UL << 20u)
#define SYSTEM_OCCLUSION_VISIBLE (1UL << 1u)
#define SYSTEM_ORDERED_ABOVE 1L
#define SYSTEM_TRACK_ENTERED_EXITED 0x01UL
#define SYSTEM_TRACK_MOVED 0x02UL
#define SYSTEM_TRACK_ACTIVE_ALWAYS 0x80UL
#define SYSTEM_TRACK_VISIBLE_RECT 0x200UL
#define SYSTEM_JOIN_ALL_SPACES 1UL
#define SYSTEM_STATIONARY 16UL
#define SYSTEM_IGNORES_CYCLE 64UL

// the rows that one notch of the wheel scrolls, and the points that one line of a free wheel moves
#define SYSTEM_WHEEL_ROWS 3
#define SYSTEM_LINE_POINTS 10.0
// the windows that are at once: the main one, Preferences' and the dialog's
#define SYSTEM_WINDOWS 3u
// The corners' radius of a window of macOS in points, and the color under the raster before the first one comes
#define SYSTEM_CORNER_RADIUS 10.0
#define SYSTEM_GROUND 0x131331u
// the refreshes of the screen in a second where the screen does not say
#define SYSTEM_RATE 60L

// The key codes of the keyboard that the window names, as Events.h of Carbon numbers them
#define SYSTEM_KEY_RETURN 0x24u
#define SYSTEM_KEY_TAB 0x30u
#define SYSTEM_KEY_SPACE 0x31u
#define SYSTEM_KEY_BACKSPACE 0x33u
#define SYSTEM_KEY_ESCAPE 0x35u
#define SYSTEM_KEY_KEYPAD_ENTER 0x4cu
#define SYSTEM_KEY_CONTEXT_MENU 0x6eu
#define SYSTEM_KEY_HELP 0x72u
#define SYSTEM_KEY_HOME 0x73u
#define SYSTEM_KEY_PAGE_UP 0x74u
#define SYSTEM_KEY_DELETE 0x75u
#define SYSTEM_KEY_END 0x77u
#define SYSTEM_KEY_PAGE_DOWN 0x79u
#define SYSTEM_KEY_LEFT 0x7bu
#define SYSTEM_KEY_RIGHT 0x7cu
#define SYSTEM_KEY_DOWN 0x7du
#define SYSTEM_KEY_UP 0x7eu
#define SYSTEM_KEY_COMMAND_RIGHT 0x36u
#define SYSTEM_KEY_COMMAND 0x37u
#define SYSTEM_KEY_SHIFT 0x38u
#define SYSTEM_KEY_OPTION 0x3au
#define SYSTEM_KEY_CONTROL 0x3bu
#define SYSTEM_KEY_SHIFT_RIGHT 0x3cu
#define SYSTEM_KEY_OPTION_RIGHT 0x3du
#define SYSTEM_KEY_CONTROL_RIGHT 0x3eu
// the characters of the function keys that AppKit gives, outside the text that a user types
#define SYSTEM_FUNCTION_FIRST 0xf700u
#define SYSTEM_FUNCTION_LAST 0xf8ffu

// A message of the runtime that gives back a rectangle. On x86_64 the rectangle comes back through memory, and the
// call is objc_msgSend_stret. On arm64 it comes back in registers, through objc_msgSend
#if defined(__x86_64__)
#define SYSTEM_SEND_RECT objc_msgSend_stret
#else
#define SYSTEM_SEND_RECT objc_msgSend
#endif

struct System
{
    int taken;
    id window;
    id view;
    id delegate;
    // the source of the main run loop that a wake signals, on the main window alone
    CFRunLoopSourceRef source;
    const SystemEvents *events;
    void *context;
    Raster displayed;
    int closed;
    // the client's sides in pixels, and the scale in percent that the last size went with
    unsigned int width;
    unsigned int height;
    int scale;
    System *owner;
    System *owned;
    // whether a modal window that this one owns is open: then this one takes no input
    int blocked;
    int modal;
    // The modifier flags down at the last change of them. Then 1 while a shift key is down with no other modifier. A
    // key or a button after it ends the tap
    unsigned long flags_down;
    int shift_alone;
    // whether the window has the focus, whether it fills its screen, and its frame before it did
    int focused;
    int maximized;
    CGRect restored;
    // 1 where AppKit draws the window's title bar with its buttons, View's System Title Bar. The window then has no
    // border and no round corners of its own
    int decorated;
    // whether the window is on the screen, as the last note gave it
    int on_screen;
    // whether the window reads the raw motion of the mouse, and whether it locks the pointer in its middle
    int raw;
    int locked;
    // the border that a press of the left button drags, HIT_CLIENT for none. Also the pointer on the screen and
    // the frame as the press found them, in points
    unsigned int resize;
    CGPoint resize_from;
    CGRect resize_frame;
    // the parts of a notch of the wheel down that no whole notch took yet
    int wheel_down;
    // the theme's colors of the border with the focus and without it, 0 for no border, and the one on the layer now
    Color border_active;
    Color border_inactive;
    Color border_shown;
};

static System s_systems[SYSTEM_WINDOWS];
// the classes of the window, of its view and of its delegate, made at the first open
static Class s_window_class;
static Class s_view_class;
static Class s_delegate_class;
// the cursor of no pixels that the view shows, the color space of the rasters, and whether the program began
static id s_blank_cursor;
static CGColorSpaceRef s_color_space;
static int s_begun;
// the icon's pixels, which the image of the icon reads for as long as the system keeps it
static Color s_icon_pixels[ICON_LARGE * ICON_LARGE];

typedef struct
{
    System *system;
    const System *system_read;
    id object;
    id event;
    unsigned int hit;
    int down;
    int repeat;
    VerbaLinea *line;
    const Input *input;
    Rect part;
} SystemMacCtx;

// The messages of the runtime, one for each shape of arguments and answer that the window sends. Each casts
// objc_msgSend to the exact type of the method, as the runtime asks of a call from C
static SEL system_selector(const char *name)
{
    return sel_registerName(name);
}

static id system_send(id receiver, const char *name)
{
    return ((id (*)(id, SEL))objc_msgSend)(receiver, system_selector(name));
}

static id system_send_id(id receiver, const char *name, id argument)
{
    return ((id (*)(id, SEL, id))objc_msgSend)(receiver, system_selector(name), argument);
}

static void system_send_bool(id receiver, const char *name, BOOL argument)
{
    ((void (*)(id, SEL, BOOL))objc_msgSend)(receiver, system_selector(name), argument);
}

static void system_send_long(id receiver, const char *name, long argument)
{
    ((void (*)(id, SEL, long))objc_msgSend)(receiver, system_selector(name), argument);
}

static void system_send_double(id receiver, const char *name, double argument)
{
    ((void (*)(id, SEL, double))objc_msgSend)(receiver, system_selector(name), argument);
}

static void system_send_pointer(id receiver, const char *name, const void *argument)
{
    ((void (*)(id, SEL, const void *))objc_msgSend)(receiver, system_selector(name), argument);
}

static void system_send_rect(id receiver, const char *name, CGRect argument)
{
    ((void (*)(id, SEL, CGRect))objc_msgSend)(receiver, system_selector(name), argument);
}

static void system_send_size(id receiver, const char *name, CGSize argument)
{
    ((void (*)(id, SEL, CGSize))objc_msgSend)(receiver, system_selector(name), argument);
}

static void system_frame_put(id window, CGRect frame)
{
    ((void (*)(id, SEL, CGRect, BOOL))objc_msgSend)(window, system_selector("setFrame:display:"), frame, YES);
}

static BOOL system_bool(id receiver, const char *name)
{
    return ((BOOL (*)(id, SEL))objc_msgSend)(receiver, system_selector(name));
}

static long system_long(id receiver, const char *name)
{
    return ((long (*)(id, SEL))objc_msgSend)(receiver, system_selector(name));
}

static unsigned long system_unsigned(id receiver, const char *name)
{
    return ((unsigned long (*)(id, SEL))objc_msgSend)(receiver, system_selector(name));
}

static double system_double(id receiver, const char *name)
{
    return ((double (*)(id, SEL))objc_msgSend)(receiver, system_selector(name));
}

static void *system_pointer(id receiver, const char *name)
{
    return ((void *(*)(id, SEL))objc_msgSend)(receiver, system_selector(name));
}

static CGPoint system_point(id receiver, const char *name)
{
    return ((CGPoint (*)(id, SEL))objc_msgSend)(receiver, system_selector(name));
}

static CGRect system_rect(id receiver, const char *name)
{
    return ((CGRect (*)(id, SEL))SYSTEM_SEND_RECT)(receiver, system_selector(name));
}

static id system_class(const char *name)
{
    // Explicit cast takes a class as the object that receives its class methods
    return (id)objc_getClass(name);
}

// the application, which every call of AppKit goes through
static id system_application(void)
{
    return system_send(system_class("NSApplication"), "sharedApplication");
}

// a string of Foundation that holds `text`, released with the pool that is open
static id system_string(const char *text)
{
    return ((id (*)(id, SEL, const char *))objc_msgSend)(system_class("NSString"),
                                                         system_selector("stringWithUTF8String:"), text);
}

// a pool of Foundation that takes what the calls after it release later, and the pool given back
static id system_pool_open(void)
{
    return system_send(system_send(system_class("NSAutoreleasePool"), "alloc"), "init");
}

static void system_pool_close(id pool)
{
    (void)system_send(pool, "drain");
}

// the height of the main screen in points: a place counts down from the top of this screen
static double system_main_height(void)
{
    const id screens = system_send(system_class("NSScreen"), "screens");
    if (system_unsigned(screens, "count") == 0UL)
    {
        return 0.0;
    }
    const id main = ((id (*)(id, SEL, unsigned long))objc_msgSend)(screens, system_selector("objectAtIndex:"), 0UL);
    return system_rect(main, "frame").size.height;
}

// the scale of the main screen: its pixels over its points. A place on the screen is in these pixels
static double system_main_scale(void)
{
    const id screens = system_send(system_class("NSScreen"), "screens");
    if (system_unsigned(screens, "count") == 0UL)
    {
        return 1.0;
    }
    const id main = ((id (*)(id, SEL, unsigned long))objc_msgSend)(screens, system_selector("objectAtIndex:"), 0UL);
    const double scale = system_double(main, "backingScaleFactor");
    return (scale > 0.0) ? scale : 1.0;
}

// the scale of the window's own screen, its pixels over its points
static double system_window_scale(const SystemMacCtx *args)
{
    const double scale = system_double(args->system_read->window, "backingScaleFactor");
    return (scale > 0.0) ? scale : 1.0;
}

// the record of the window whose view or delegate is `object`, EMBED_NULL where none is
static System *system_of(const SystemMacCtx *args)
{
    for (unsigned int at = 0u; at < SYSTEM_WINDOWS; at += 1u)
    {
        if (s_systems[at].taken && !s_systems[at].closed &&
            ((s_systems[at].view == args->object) || (s_systems[at].delegate == args->object)))
        {
            return &s_systems[at];
        }
    }
    return EMBED_NULL;
}

// the first record no window is on, cleared and taken: EMBED_NULL where every one is
static System *system_record_take(void)
{
    for (unsigned int at = 0u; at < SYSTEM_WINDOWS; at += 1u)
    {
        if (!s_systems[at].taken)
        {
            memor.set(&(MemoriaCfg){.dst = &s_systems[at], .val = 0, .bytes = EMBED_SIZEOF(s_systems[at])});
            s_systems[at].taken = 1;
            return &s_systems[at];
        }
    }
    return EMBED_NULL;
}

// an event of the application's own put first in the queue. The loop then takes it and reads whether its window closed
static void system_loop_poke(void)
{
    const id event =
        ((id (*)(id, SEL, unsigned long, CGPoint, unsigned long, double, long, id, short, long, long))objc_msgSend)(
            system_class("NSEvent"),
            system_selector("otherEventWithType:location:modifierFlags:timestamp:windowNumber:context:subtype:data1:"
                            "data2:"),
            SYSTEM_EVENT_APPLICATION_DEFINED, CGPointZero, 0UL, 0.0, 0L, (id)EMBED_NULL, (short)0, 0L, 0L);
    ((void (*)(id, SEL, id, BOOL))objc_msgSend)(system_application(), system_selector("postEvent:atStart:"), event,
                                                YES);
}

// the modifier keys down in an event's flags, as system.h names them. The command key and the control key are both Mod
EMBED_INLINE unsigned int system_mods(const SystemMacCtx *args)
{
    const unsigned long flags = system_unsigned(args->event, "modifierFlags");
    return ((flags & SYSTEM_FLAG_SHIFT) ? MOD_SHIFT : 0u) |
           ((flags & (SYSTEM_FLAG_COMMAND | SYSTEM_FLAG_CONTROL)) ? MOD_CONTROL : 0u) |
           ((flags & SYSTEM_FLAG_OPTION) ? MOD_ALT : 0u);
}

// where an event of the mouse is in the client, in pixels from its top left. The view counts down from its top
EMBED_INLINE Input system_at(const SystemMacCtx *args)
{
    const CGPoint in_window = system_point(args->event, "locationInWindow");
    const CGPoint in_view = ((CGPoint (*)(id, SEL, CGPoint, id))objc_msgSend)(
        args->system->view, system_selector("convertPoint:fromView:"), in_window, (id)EMBED_NULL);
    const double scale = EMBED_CALL(system_window_scale, SystemMacCtx, .system_read = args->system);
    // a client's pixels are far inside what an int counts
    return (Input){.x = (int)(in_view.x * scale), .y = (int)(in_view.y * scale)};
}

// An input given to the window, where no modal window that it owns takes the input from it. A key, a press of a button
// or a turn of the wheel ends a tap of the shift key
EMBED_INLINE void system_input(const SystemMacCtx *args)
{
    if ((args->input->type == INPUT_KEY) || (args->input->type == INPUT_DOWN) || (args->input->type == INPUT_WHEEL))
    {
        args->system->shift_alone = 0;
    }
    if (!args->system->blocked)
    {
        EMBED_CALL(args->system->events->input, EachInputCfg, .context = args->system->context, .input = args->input);
    }
}

// The border on the window's layer in the theme's color for whether the window has the focus. A window that fills its
// screen has no border and no round corners, as on Windows 11, and a decorated window has AppKit's. The call sets the
// layer only where the color changed
EMBED_INLINE void system_border_set(const SystemMacCtx *args)
{
    System *const system = args->system;
    const int plain = system->maximized || system->decorated;
    const Color color = plain ? 0u : (system->focused ? system->border_active : system->border_inactive);
    const id layer = system_send(system->view, "layer");
    system_send_double(layer, "setCornerRadius:", plain ? 0.0 : SYSTEM_CORNER_RADIUS);
    if ((color == system->border_shown) || (layer == EMBED_NULL))
    {
        return;
    }
    system->border_shown = color;
    if (color == 0u)
    {
        system_send_double(layer, "setBorderWidth:", 0.0);
        return;
    }
    const CGColorRef border = CGColorCreateGenericRGB((double)RED_OF(color) / 255.0, (double)GREEN_OF(color) / 255.0,
                                                      (double)BLUE_OF(color) / 255.0, 1.0);
    system_send_pointer(layer, "setBorderColor:", border);
    CGColorRelease(border);
    // one pixel of the screen, in points
    system_send_double(layer,
                       "setBorderWidth:", 1.0 / EMBED_CALL(system_window_scale, SystemMacCtx, .system_read = system));
}

// The window's sides read again in pixels, and the view told where they or the scale changed
EMBED_INLINE void system_sized(const SystemMacCtx *args)
{
    System *const system = args->system;
    const CGRect bounds = system_rect(system->view, "bounds");
    const double scale = EMBED_CALL(system_window_scale, SystemMacCtx, .system_read = system);
    // a client's pixels are far inside what an unsigned int counts, and a scale in percent is a few hundred
    const unsigned int width = (unsigned int)((bounds.size.width * scale) + 0.5);
    const unsigned int height = (unsigned int)((bounds.size.height * scale) + 0.5);
    const int percent = (int)((scale * 100.0) + 0.5);
    if ((width == system->width) && (height == system->height) && (percent == system->scale))
    {
        return;
    }
    system->width = width;
    system->height = height;
    system->scale = percent;
    // the refreshes of the screen in a second, where the screen says; macOS 12 and later say
    long rate = SYSTEM_RATE;
    const id screen = system_send(system->window, "screen");
    if ((screen != EMBED_NULL) && ((BOOL (*)(id, SEL, SEL))objc_msgSend)(screen, system_selector("respondsToSelector:"),
                                                                         system_selector("maximumFramesPerSecond")))
    {
        const long said = system_long(screen, "maximumFramesPerSecond");
        rate = (said > 0L) ? said : SYSTEM_RATE;
    }
    EMBED_CALL(system->events->sized, EachWidthHeightScaleCfg, .context = system->context, .width = width,
               .height = height, .scale = percent, .frame_ms = (unsigned int)((1000L + (rate / 2L)) / rate));
}

// The view's drawRect: the color of the ground, then the raster displayed from the client's top left. The raster's
// pixels are 0xAARRGGBB words, a BGRA pixel each in memory. The image reads them in place, for this draw alone
static void system_view_draw(id self, SEL command, CGRect dirty)
{
    (void)command;
    System *const system = EMBED_CALL(system_of, SystemMacCtx, .object = self);
    const id graphics = system_send(system_class("NSGraphicsContext"), "currentContext");
    if ((system == EMBED_NULL) || (graphics == EMBED_NULL))
    {
        return;
    }
    // Explicit cast takes the context's pointer as the Core Graphics context that it is
    const CGContextRef context = (CGContextRef)system_pointer(graphics, "CGContext");
    CGContextSetRGBFillColor(context, (double)RED_OF(SYSTEM_GROUND) / 255.0, (double)GREEN_OF(SYSTEM_GROUND) / 255.0,
                             (double)BLUE_OF(SYSTEM_GROUND) / 255.0, 1.0);
    CGContextFillRect(context, dirty);
    const Raster *const raster = &system->displayed;
    if ((raster->pixels == EMBED_NULL) || (raster->width == 0u) || (raster->height == 0u))
    {
        return;
    }
    const embed_word row_bytes = (embed_word)raster->width * EMBED_SIZEOF(Color);
    const CGDataProviderRef provider =
        CGDataProviderCreateWithData(EMBED_NULL, raster->pixels, row_bytes * raster->height, EMBED_NULL);
    const CGImageRef image = CGImageCreate(raster->width, raster->height, 8u, 32u, row_bytes, s_color_space,
                                           kCGBitmapByteOrder32Little | (CGBitmapInfo)kCGImageAlphaNoneSkipFirst,
                                           provider, EMBED_NULL, false, kCGRenderingIntentDefault);
    if (image != EMBED_NULL)
    {
        // The view counts down from its top, and an image draws up from its rectangle's bottom. The call turns the
        // context over for the image, and the image's first row goes at the top of the client
        const double scale = EMBED_CALL(system_window_scale, SystemMacCtx, .system_read = system);
        const CGRect bounds = system_rect(self, "bounds");
        const double width = (double)raster->width / scale;
        const double height = (double)raster->height / scale;
        CGContextSaveGState(context);
        CGContextTranslateCTM(context, 0.0, bounds.size.height);
        CGContextScaleCTM(context, 1.0, -1.0);
        CGContextSetInterpolationQuality(context, kCGInterpolationNone);
        CGContextDrawImage(context, CGRectMake(0.0, bounds.size.height - height, width, height), image);
        CGContextRestoreGState(context);
        CGImageRelease(image);
    }
    CGDataProviderRelease(provider);
}

// the rows of the raster that `part` spans drawn in the view at once, in points. An empty part draws the whole client
EMBED_INLINE void system_draw_now(const SystemMacCtx *args)
{
    System *const system = args->system;
    if (EMBED_CALL(glass_raster_rect.rect_empty, RasterRectCfg, .rect = args->part))
    {
        system_send_bool(system->view, "setNeedsDisplay:", YES);
    }
    else
    {
        const double scale = EMBED_CALL(system_window_scale, SystemMacCtx, .system_read = system);
        system_send_rect(system->view, "setNeedsDisplayInRect:",
                         CGRectMake((double)args->part.x / scale, (double)args->part.y / scale,
                                    (double)args->part.width / scale, (double)args->part.height / scale));
    }
    (void)system_send(system->view, "displayIfNeeded");
}

// The view's answers that need no record: its top is its origin, it takes the keys, and a first press on it counts
static BOOL system_view_yes(id self, SEL command)
{
    (void)self;
    (void)command;
    return YES;
}

static BOOL system_view_first_press(id self, SEL command, id event)
{
    (void)self;
    (void)command;
    (void)event;
    return YES;
}

// the view's cursor: one of no pixels over the whole client, for the window draws its own pointer
static void system_view_cursor_rects(id self, SEL command)
{
    (void)command;
    ((void (*)(id, SEL, CGRect, id))objc_msgSend)(self, system_selector("addCursorRect:cursor:"),
                                                  system_rect(self, "bounds"), s_blank_cursor);
}

// The name of the key of `event` as the editor names a key, put on `line`. A key with no name of its own goes by the
// first character of `object`, the characters of the key. The answer is 1, or 0 for a key that has no name
EMBED_INLINE int system_key_named(const SystemMacCtx *args)
{
    static const struct
    {
        unsigned short code;
        const char *name;
    } s_named[] = {{SYSTEM_KEY_LEFT, "Left"},
                   {SYSTEM_KEY_RIGHT, "Right"},
                   {SYSTEM_KEY_UP, "Up"},
                   {SYSTEM_KEY_DOWN, "Down"},
                   {SYSTEM_KEY_HOME, "Home"},
                   {SYSTEM_KEY_END, "End"},
                   {SYSTEM_KEY_PAGE_UP, "PageUp"},
                   {SYSTEM_KEY_PAGE_DOWN, "PageDown"},
                   {SYSTEM_KEY_BACKSPACE, "Backspace"},
                   {SYSTEM_KEY_DELETE, "Delete"},
                   {SYSTEM_KEY_RETURN, "Enter"},
                   {SYSTEM_KEY_KEYPAD_ENTER, "Enter"},
                   {SYSTEM_KEY_TAB, "Tab"},
                   {SYSTEM_KEY_ESCAPE, "Escape"},
                   {SYSTEM_KEY_SPACE, "Space"},
                   {SYSTEM_KEY_HELP, "Insert"},
                   {SYSTEM_KEY_CONTEXT_MENU, "ContextMenu"}};
    // the key codes of F1 to F12, in order
    static const unsigned short s_functions[12] = {0x7au, 0x78u, 0x63u, 0x76u, 0x60u, 0x61u,
                                                   0x62u, 0x64u, 0x65u, 0x6du, 0x67u, 0x6fu};
    const unsigned short code = ((unsigned short (*)(id, SEL))objc_msgSend)(args->event, system_selector("keyCode"));
    for (unsigned int at = 0u; at < EMBED_SIZEOF(s_named) / EMBED_SIZEOF(s_named[0]); at += 1u)
    {
        if (s_named[at].code == code)
        {
            mmgr_line_put(args->line, s_named[at].name);
            return 1;
        }
    }
    for (unsigned int at = 0u; at < 12u; at += 1u)
    {
        if (s_functions[at] == code)
        {
            mmgr_line_ch(args->line, 'F');
            mmgr_line_decimal(args->line, (unsigned long long)at + 1ULL, 1u);
            return 1;
        }
    }
    const id plain = args->object;
    const unsigned short first = ((plain != EMBED_NULL) && (system_unsigned(plain, "length") > 0UL))
                                     ? ((unsigned short (*)(id, SEL, unsigned long))objc_msgSend)(
                                           plain, system_selector("characterAtIndex:"), 0UL)
                                     : 0u;
    if ((first > 0x20u) && (first < 0x7fu))
    {
        // a character's key goes by its capital, and a digit or a punctuation key by its own character
        mmgr_line_ch(args->line, (char)(((first >= 'a') && (first <= 'z')) ? (first - 'a' + 'A') : first));
        return 1;
    }
    return 0;
}

// The key of `event` pressed, `down` 1, or let go, `down` 0, given to the window of `system` by its bare name.
// The name comes from the character of the key with no modifier down. Thus a press and its release have one name.
// AppKit before macOS 10.15 has no call for that character, and there the character with no modifier but the shift
// key names the key. `repeat` is 1 for a press that the system sends again while the key stays down
EMBED_INLINE void system_key_moved(const SystemMacCtx *args)
{
    const id event = args->event;
    id plain = EMBED_NULL;
    if (((BOOL (*)(id, SEL, SEL))objc_msgSend)(event, system_selector("respondsToSelector:"),
                                               system_selector("charactersByApplyingModifiers:")))
    {
        plain = ((id (*)(id, SEL, unsigned long))objc_msgSend)(event, system_selector("charactersByApplyingModifiers:"),
                                                               0UL);
    }
    else
    {
        plain = system_send(event, "charactersIgnoringModifiers");
    }
    char own[32];
    VerbaLinea named = {own, EMBED_SIZEOF(own), 0ULL};
    if (!EMBED_CALL(system_key_named, SystemMacCtx, .event = event, .object = plain, .line = &named) ||
        (mmgr_line_finish(&named) == 0ULL))
    {
        return;
    }
    const unsigned int mods = EMBED_CALL(system_mods, SystemMacCtx, .event = event);
    // Explicit cast reads the flag of the repeat, 0 or 1, as the count of the input
    const Input *const input =
        args->down ? KEY_PRESSED_INPUT(own, mods, (unsigned int)args->repeat) : KEY_RELEASED_INPUT(own, mods);
    EMBED_CALL(system_input, SystemMacCtx, .input = input, .system = args->system);
}

// A key press given to the window, first by its bare name. A key that has a name in the editor then goes as that key,
// after the modifier keys down. A typed character goes as text where the key gives one and Mod is not down
static void system_view_key(id self, SEL command, id event)
{
    (void)command;
    System *const system = EMBED_CALL(system_of, SystemMacCtx, .object = self);
    if (system == EMBED_NULL)
    {
        return;
    }
    EMBED_CALL(system_key_moved, SystemMacCtx, .system = system, .event = event, .down = 1,
               .repeat = system_bool(event, "isARepeat") ? 1 : 0);
    const unsigned int mods = EMBED_CALL(system_mods, SystemMacCtx, .event = event);
    char own[32];
    VerbaLinea named = {own, EMBED_SIZEOF(own), 0ULL};
    // The key's own character, with no modifier but the shift key, as X11 reads a key's symbol
    const int has_name = EMBED_CALL(system_key_named, SystemMacCtx, .event = event,
                                    .object = system_send(event, "charactersIgnoringModifiers"), .line = &named);
    if (has_name && (mmgr_line_finish(&named) != 0ULL))
    {
        char whole[48];
        VerbaLinea line = {whole, EMBED_SIZEOF(whole), 0ULL};
        mmgr_line_put(&line, (mods & MOD_CONTROL) ? "Mod+" : "");
        mmgr_line_put(&line, (mods & MOD_ALT) ? "Alt+" : "");
        mmgr_line_put(&line, (mods & MOD_SHIFT) ? "Shift+" : "");
        mmgr_line_put(&line, own);
        (void)mmgr_line_finish(&line);
        // the system marks a key that comes again while the reader holds it down
        EMBED_CALL(system_input, SystemMacCtx,
                   .input =
                       &(Input){.type = INPUT_KEY, .name = whole, .repeat = system_bool(event, "isARepeat") ? 1u : 0u},
                   .system = system);
    }
    const id typed = system_send(event, "characters");
    if ((mods & MOD_CONTROL) || (typed == EMBED_NULL) || (system_unsigned(typed, "length") == 0UL))
    {
        return;
    }
    const unsigned short character =
        ((unsigned short (*)(id, SEL, unsigned long))objc_msgSend)(typed, system_selector("characterAtIndex:"), 0UL);
    const char *const text = system_pointer(typed, "UTF8String");
    if ((text != EMBED_NULL) && (character >= 0x20u) && (character != 0x7fu) &&
        ((character < SYSTEM_FUNCTION_FIRST) || (character > SYSTEM_FUNCTION_LAST)))
    {
        EMBED_CALL(system_input, SystemMacCtx,
                   .input = TEXT_INPUT(text, cellul.len(&(CatenaFinitaCfg){.src = text, .cap = 1024u})),
                   .system = system);
    }
}

// a key let go, given to the window by its bare name
static void system_view_key_up(id self, SEL command, id event)
{
    (void)command;
    System *const system = EMBED_CALL(system_of, SystemMacCtx, .object = self);
    if (system != EMBED_NULL)
    {
        EMBED_CALL(system_key_moved, SystemMacCtx, .system = system, .event = event, .down = 0);
    }
}

// A modifier key pressed or let go, given to the window as `Shift`, `Control` or `Alt`. The command key goes as
// `Control`, as Mod is both. AppKit tells only that the flags changed. Thus the flag of the key, as it is now, tells
// whether the key went down or up
static void system_modifier_moved(System *system, id event)
{
    const unsigned short code = ((unsigned short (*)(id, SEL))objc_msgSend)(event, system_selector("keyCode"));
    const char *name = EMBED_NULL;
    unsigned long flag = 0UL;
    if ((code == SYSTEM_KEY_SHIFT) || (code == SYSTEM_KEY_SHIFT_RIGHT))
    {
        name = "Shift";
        flag = SYSTEM_FLAG_SHIFT;
    }
    else if ((code == SYSTEM_KEY_CONTROL) || (code == SYSTEM_KEY_CONTROL_RIGHT))
    {
        name = "Control";
        flag = SYSTEM_FLAG_CONTROL;
    }
    else if ((code == SYSTEM_KEY_COMMAND) || (code == SYSTEM_KEY_COMMAND_RIGHT))
    {
        name = "Control";
        flag = SYSTEM_FLAG_COMMAND;
    }
    else if ((code == SYSTEM_KEY_OPTION) || (code == SYSTEM_KEY_OPTION_RIGHT))
    {
        name = "Alt";
        flag = SYSTEM_FLAG_OPTION;
    }
    else
    {
        return;
    }
    const unsigned int mods = EMBED_CALL(system_mods, SystemMacCtx, .event = event);
    const Input *const input = ((system_unsigned(event, "modifierFlags") & flag) != 0UL)
                                   ? KEY_PRESSED_INPUT(name, mods, 0u)
                                   : KEY_RELEASED_INPUT(name, mods);
    EMBED_CALL(system_input, SystemMacCtx, .input = input, .system = system);
}

// an event that the window reads no part of
static void system_view_nothing(id self, SEL command, id event)
{
    (void)self;
    (void)command;
    (void)event;
}

// A change of the modifier keys alone. The key goes to the window by its name, pressed or let go. A shift key down with
// no modifier down before starts a tap. A shift key up that ends a tap goes to the window as the key `Shift`, as Shift
// Shift names two taps
static void system_view_flags(id self, SEL command, id event)
{
    (void)command;
    System *const system = EMBED_CALL(system_of, SystemMacCtx, .object = self);
    if (system == EMBED_NULL)
    {
        return;
    }
    system_modifier_moved(system, event);
    const unsigned long flags = system_unsigned(event, "modifierFlags") &
                                (SYSTEM_FLAG_SHIFT | SYSTEM_FLAG_CONTROL | SYSTEM_FLAG_OPTION | SYSTEM_FLAG_COMMAND);
    const int tapped = system->shift_alone && (flags == 0UL);
    system->shift_alone = (flags == SYSTEM_FLAG_SHIFT) && (system->flags_down == 0UL);
    system->flags_down = flags;
    if (tapped)
    {
        EMBED_CALL(system_input, SystemMacCtx, .input = KEY_INPUT("Shift"), .system = system);
    }
}

// The pointer's motion given to the window. While the window reads raw input and has the focus, the motion goes as a
// relative input in the counts of the mouse. A locked pointer gives no motion of its own
EMBED_INLINE void system_moved(const SystemMacCtx *args)
{
    System *const system = args->system;
    if (system->raw && system->focused)
    {
        // a report's counts are a few hundred at most, far inside an int
        const int across = (int)system_double(args->event, "deltaX");
        const int down = (int)system_double(args->event, "deltaY");
        if ((across != 0) || (down != 0))
        {
            EMBED_CALL(system_input, SystemMacCtx, .input = &(Input){.type = INPUT_RELATIVE, .x = across, .y = down},
                       .system = system);
        }
    }
    if (system->locked)
    {
        return;
    }
    Input moved = EMBED_CALL(system_at, SystemMacCtx, .system = system, .event = args->event);
    moved.type = INPUT_MOVED;
    moved.mods = EMBED_CALL(system_mods, SystemMacCtx, .event = args->event);
    EMBED_CALL(system_input, SystemMacCtx, .input = &moved, .system = system);
}

// the frame of a window that a press on its border drags, as the pointer is now. No side goes under the least size
EMBED_INLINE void system_resized(const SystemMacCtx *args)
{
    System *const system = args->system;
    const CGPoint now = system_point(system_class("NSEvent"), "mouseLocation");
    const double across = now.x - system->resize_from.x;
    const double up = now.y - system->resize_from.y;
    const double scale = system_main_scale();
    const double least_width = (double)POSITION_MIN_WIDTH / scale;
    const double least_height = (double)POSITION_MIN_HEIGHT / scale;
    const unsigned int hit = system->resize;
    const int left = (hit == HIT_LEFT) || (hit == HIT_TOP_LEFT) || (hit == HIT_BOTTOM_LEFT);
    const int right = (hit == HIT_RIGHT) || (hit == HIT_TOP_RIGHT) || (hit == HIT_BOTTOM_RIGHT);
    const int top = (hit == HIT_TOP) || (hit == HIT_TOP_LEFT) || (hit == HIT_TOP_RIGHT);
    const int bottom = (hit == HIT_BOTTOM) || (hit == HIT_BOTTOM_LEFT) || (hit == HIT_BOTTOM_RIGHT);
    const CGRect from = system->resize_frame;
    CGRect frame = from;
    if (left)
    {
        frame.size.width = (from.size.width - across > least_width) ? (from.size.width - across) : least_width;
        frame.origin.x = from.origin.x + from.size.width - frame.size.width;
    }
    if (right)
    {
        frame.size.width = (from.size.width + across > least_width) ? (from.size.width + across) : least_width;
    }
    // AppKit counts up from the bottom of the main screen: the top is the origin and the height together
    if (top)
    {
        frame.size.height = (from.size.height + up > least_height) ? (from.size.height + up) : least_height;
    }
    if (bottom)
    {
        frame.size.height = (from.size.height - up > least_height) ? (from.size.height - up) : least_height;
        frame.origin.y = from.origin.y + from.size.height - frame.size.height;
    }
    system_frame_put(system->window, frame);
}

// A press of the left button. On the caption the system moves the window, and on a border the window resizes as the
// pointer moves. Else the press goes to the window
static void system_view_left_down(id self, SEL command, id event)
{
    (void)command;
    System *const system = EMBED_CALL(system_of, SystemMacCtx, .object = self);
    if ((system == EMBED_NULL) || system->blocked)
    {
        if ((system != EMBED_NULL) && (system->owned != EMBED_NULL))
        {
            // a window under a modal one gives the modal one the focus
            (void)system_send_id(system->owned->window, "makeKeyAndOrderFront:", (id)EMBED_NULL);
        }
        return;
    }
    Input down = EMBED_CALL(system_at, SystemMacCtx, .system = system, .event = event);
    const unsigned int hit =
        EMBED_CALL(system->events->hit, EachInputCfg, .context = system->context, .input = MOVED_INPUT(down.x, down.y));
    if (hit == HIT_CAPTION)
    {
        (void)system_send_id(system->window, "performWindowDragWithEvent:", event);
        return;
    }
    if ((hit >= HIT_LEFT) && (hit <= HIT_BOTTOM_RIGHT) && !system->maximized)
    {
        system->resize = hit;
        system->resize_from = system_point(system_class("NSEvent"), "mouseLocation");
        system->resize_frame = system_rect(system->window, "frame");
        return;
    }
    down.type = INPUT_DOWN;
    down.mods = EMBED_CALL(system_mods, SystemMacCtx, .event = event);
    EMBED_CALL(system_input, SystemMacCtx, .input = &down, .system = system);
}

// the left button moved while down: the border that it drags follows it, else it goes as a motion
static void system_view_left_dragged(id self, SEL command, id event)
{
    (void)command;
    System *const system = EMBED_CALL(system_of, SystemMacCtx, .object = self);
    if (system == EMBED_NULL)
    {
        return;
    }
    if (system->resize != HIT_CLIENT)
    {
        EMBED_CALL(system_resized, SystemMacCtx, .system = system);
        return;
    }
    EMBED_CALL(system_moved, SystemMacCtx, .system = system, .event = event);
}

// the left button let go: the end of a drag of a border, else a release that goes to the window
static void system_view_left_up(id self, SEL command, id event)
{
    (void)command;
    System *const system = EMBED_CALL(system_of, SystemMacCtx, .object = self);
    if (system == EMBED_NULL)
    {
        return;
    }
    if (system->resize != HIT_CLIENT)
    {
        system->resize = HIT_CLIENT;
        return;
    }
    Input up = EMBED_CALL(system_at, SystemMacCtx, .system = system, .event = event);
    up.type = INPUT_UP;
    up.button = BUTTON_LEFT;
    up.mods = EMBED_CALL(system_mods, SystemMacCtx, .event = event);
    EMBED_CALL(system_input, SystemMacCtx, .input = &up, .system = system);
}

// the pointer moved with no button down, or with the right or the middle one down
static void system_view_moved(id self, SEL command, id event)
{
    (void)command;
    System *const system = EMBED_CALL(system_of, SystemMacCtx, .object = self);
    if (system != EMBED_NULL)
    {
        EMBED_CALL(system_moved, SystemMacCtx, .system = system, .event = event);
    }
}

// a press of the right button, and the menu that a press of it opens, as on X11
static void system_view_right_down(id self, SEL command, id event)
{
    (void)command;
    System *const system = EMBED_CALL(system_of, SystemMacCtx, .object = self);
    if (system == EMBED_NULL)
    {
        return;
    }
    Input press = EMBED_CALL(system_at, SystemMacCtx, .system = system, .event = event);
    press.type = INPUT_DOWN;
    press.button = BUTTON_RIGHT;
    press.mods = EMBED_CALL(system_mods, SystemMacCtx, .event = event);
    EMBED_CALL(system_input, SystemMacCtx, .input = &press, .system = system);
    press.type = INPUT_MENU;
    EMBED_CALL(system_input, SystemMacCtx, .input = &press, .system = system);
}

// the release of the right button, which ends a drag that its press began
static void system_view_right_up(id self, SEL command, id event)
{
    (void)command;
    System *const system = EMBED_CALL(system_of, SystemMacCtx, .object = self);
    if (system == EMBED_NULL)
    {
        return;
    }
    Input release = EMBED_CALL(system_at, SystemMacCtx, .system = system, .event = event);
    release.type = INPUT_UP;
    release.button = BUTTON_RIGHT;
    release.mods = EMBED_CALL(system_mods, SystemMacCtx, .event = event);
    EMBED_CALL(system_input, SystemMacCtx, .input = &release, .system = system);
}

// a press or a release of the middle button. Other buttons go nowhere
EMBED_INLINE void system_middle(const SystemMacCtx *args)
{
    System *const system = EMBED_CALL(system_of, SystemMacCtx, .object = args->object);
    if ((system == EMBED_NULL) || (system_long(args->event, "buttonNumber") != 2L))
    {
        return;
    }
    Input press = EMBED_CALL(system_at, SystemMacCtx, .system = system, .event = args->event);
    press.type = args->down ? INPUT_DOWN : INPUT_UP;
    press.button = BUTTON_MIDDLE;
    press.mods = EMBED_CALL(system_mods, SystemMacCtx, .event = args->event);
    EMBED_CALL(system_input, SystemMacCtx, .input = &press, .system = system);
}

static void system_view_middle_down(id self, SEL command, id event)
{
    (void)command;
    EMBED_CALL(system_middle, SystemMacCtx, .object = self, .event = event, .down = 1);
}

static void system_view_middle_up(id self, SEL command, id event)
{
    (void)command;
    EMBED_CALL(system_middle, SystemMacCtx, .object = self, .event = event, .down = 0);
}

// One turn of the wheel or of a touchpad. The window keeps the sum of its parts of a notch, WHEEL_UNITS a notch.
// Each whole notch scrolls SYSTEM_WHEEL_ROWS rows. A touchpad gives points, and SYSTEM_LINE_POINTS of them make one
// notch. The system gives up and left as positive, and the window takes down and right
static void system_view_wheel(id self, SEL command, id event)
{
    (void)command;
    System *const system = EMBED_CALL(system_of, SystemMacCtx, .object = self);
    if (system == EMBED_NULL)
    {
        return;
    }
    const double per_notch = system_bool(event, "hasPreciseScrollingDeltas") ? SYSTEM_LINE_POINTS : 1.0;
    // a turn's units are a few thousand at most, far inside an int
    const int down = (int)(-system_double(event, "scrollingDeltaY") * (double)WHEEL_UNITS / per_notch);
    const int across = (int)(-system_double(event, "scrollingDeltaX") * (double)WHEEL_UNITS / per_notch);
    system->wheel_down += down;
    const int notches = system->wheel_down / WHEEL_UNITS;
    system->wheel_down -= notches * WHEEL_UNITS;
    if ((down == 0) && (across == 0))
    {
        return;
    }
    const Input at = EMBED_CALL(system_at, SystemMacCtx, .system = system, .event = event);
    EMBED_CALL(system_input, SystemMacCtx, .input = WHEEL_INPUT(at.x, at.y, notches * SYSTEM_WHEEL_ROWS, down, across),
               .system = system);
}

// the pointer gone from the client
static void system_view_exited(id self, SEL command, id event)
{
    (void)command;
    (void)event;
    System *const system = EMBED_CALL(system_of, SystemMacCtx, .object = self);
    if (system != EMBED_NULL)
    {
        EMBED_CALL(system_input, SystemMacCtx, .input = LEFT_INPUT(), .system = system);
    }
}

// the delegate's answer to the system's request to close: the program closes the window itself, after its note
static BOOL system_delegate_should_close(id self, SEL command, id sender)
{
    (void)command;
    (void)sender;
    System *const system = EMBED_CALL(system_of, SystemMacCtx, .object = self);
    if (system != EMBED_NULL)
    {
        system->events->closing(system->context);
    }
    return NO;
}

// the window resized, or moved to a screen of another scale
static void system_delegate_sized(id self, SEL command, id note)
{
    (void)command;
    (void)note;
    System *const system = EMBED_CALL(system_of, SystemMacCtx, .object = self);
    if (system != EMBED_NULL)
    {
        EMBED_CALL(system_sized, SystemMacCtx, .system = system);
        EMBED_CALL(system_border_set, SystemMacCtx, .system = system);
    }
}

// the window took the focus or lost it: its border takes the color for it, and the view hears of it
EMBED_INLINE void system_focus(const SystemMacCtx *args)
{
    System *const system = EMBED_CALL(system_of, SystemMacCtx, .object = args->object);
    if (system == EMBED_NULL)
    {
        return;
    }
    system->focused = args->down;
    system->shift_alone = 0;
    EMBED_CALL(system_border_set, SystemMacCtx, .system = system);
    EMBED_CALL(system->events->input, EachInputCfg, .context = system->context,
               .input = &(Input){.type = args->down ? INPUT_FOCUS : INPUT_BLUR});
}

static void system_delegate_focused(id self, SEL command, id note)
{
    (void)command;
    (void)note;
    EMBED_CALL(system_focus, SystemMacCtx, .object = self, .down = 1);
}

static void system_delegate_blurred(id self, SEL command, id note)
{
    (void)command;
    (void)note;
    EMBED_CALL(system_focus, SystemMacCtx, .object = self, .down = 0);
}

// the window went off the screen or came back on it: the view hears of each change alone
static void system_delegate_shown(id self, SEL command, id note)
{
    (void)command;
    (void)note;
    System *const system = EMBED_CALL(system_of, SystemMacCtx, .object = self);
    if (system == EMBED_NULL)
    {
        return;
    }
    const int on_screen = (system_unsigned(system->window, "occlusionState") & SYSTEM_OCCLUSION_VISIBLE) != 0UL;
    if (on_screen != system->on_screen)
    {
        system->on_screen = on_screen;
        EMBED_CALL(system->events->displayed, CallbackCfgEachDisplayedCfg, .context = system->context,
                   .displayed = on_screen);
    }
}

// the system's wish for less motion changed
static void system_delegate_motion(id self, SEL command, id note)
{
    (void)command;
    (void)note;
    System *const system = EMBED_CALL(system_of, SystemMacCtx, .object = self);
    if (system != EMBED_NULL)
    {
        system->events->motion(system->context);
    }
}

// The run loop's source of a wake, as the main window's thread gets it: the view's orders done
static void system_woken(void *info)
{
    System *const system = info;
    if (!system->closed)
    {
        system->events->woken(system->context);
    }
}

// a method `name` of the types `types` given to `class` as `function`
static void system_method(Class class, const char *name, IMP function, const char *types)
{
    (void)class_addMethod(class, system_selector(name), function, types);
}

// The program begun on AppKit once. That is the application, which shows in the Dock, and the three classes. Also
// the cursor of no pixels and the color space of the rasters
static void system_begin(void)
{
    if (s_begun)
    {
        return;
    }
    s_begun = 1;
    const id application = system_application();
    system_send_long(application, "setActivationPolicy:", SYSTEM_POLICY_REGULAR);
    (void)system_send(application, "finishLaunching");
    s_color_space = CGColorSpaceCreateWithName(kCGColorSpaceSRGB);

    // A window of no border can take the keys and be the main window only where its class says so
    s_window_class = objc_allocateClassPair((Class)objc_getClass("NSWindow"), "OriorWindow", 0u);
    system_method(s_window_class, "canBecomeKeyWindow", (IMP)system_view_yes, "c@:");
    system_method(s_window_class, "canBecomeMainWindow", (IMP)system_view_yes, "c@:");
    objc_registerClassPair(s_window_class);

    s_view_class = objc_allocateClassPair((Class)objc_getClass("NSView"), "OriorView", 0u);
    system_method(s_view_class, "isFlipped", (IMP)system_view_yes, "c@:");
    system_method(s_view_class, "acceptsFirstResponder", (IMP)system_view_yes, "c@:");
    system_method(s_view_class, "acceptsFirstMouse:", (IMP)system_view_first_press, "c@:@");
    system_method(s_view_class, "drawRect:", (IMP)system_view_draw, "v@:{CGRect={CGPoint=dd}{CGSize=dd}}");
    system_method(s_view_class, "resetCursorRects", (IMP)system_view_cursor_rects, "v@:");
    system_method(s_view_class, "keyDown:", (IMP)system_view_key, "v@:@");
    system_method(s_view_class, "keyUp:", (IMP)system_view_key_up, "v@:@");
    system_method(s_view_class, "flagsChanged:", (IMP)system_view_flags, "v@:@");
    system_method(s_view_class, "mouseDown:", (IMP)system_view_left_down, "v@:@");
    system_method(s_view_class, "mouseDragged:", (IMP)system_view_left_dragged, "v@:@");
    system_method(s_view_class, "mouseUp:", (IMP)system_view_left_up, "v@:@");
    system_method(s_view_class, "mouseMoved:", (IMP)system_view_moved, "v@:@");
    system_method(s_view_class, "rightMouseDragged:", (IMP)system_view_moved, "v@:@");
    system_method(s_view_class, "otherMouseDragged:", (IMP)system_view_moved, "v@:@");
    system_method(s_view_class, "rightMouseDown:", (IMP)system_view_right_down, "v@:@");
    system_method(s_view_class, "rightMouseUp:", (IMP)system_view_right_up, "v@:@");
    system_method(s_view_class, "otherMouseDown:", (IMP)system_view_middle_down, "v@:@");
    system_method(s_view_class, "otherMouseUp:", (IMP)system_view_middle_up, "v@:@");
    system_method(s_view_class, "scrollWheel:", (IMP)system_view_wheel, "v@:@");
    system_method(s_view_class, "mouseExited:", (IMP)system_view_exited, "v@:@");
    system_method(s_view_class, "mouseEntered:", (IMP)system_view_nothing, "v@:@");
    objc_registerClassPair(s_view_class);

    s_delegate_class = objc_allocateClassPair((Class)objc_getClass("NSObject"), "OriorWindowDelegate", 0u);
    system_method(s_delegate_class, "windowShouldClose:", (IMP)system_delegate_should_close, "c@:@");
    system_method(s_delegate_class, "windowDidResize:", (IMP)system_delegate_sized, "v@:@");
    system_method(s_delegate_class, "windowDidChangeBackingProperties:", (IMP)system_delegate_sized, "v@:@");
    system_method(s_delegate_class, "windowDidBecomeKey:", (IMP)system_delegate_focused, "v@:@");
    system_method(s_delegate_class, "windowDidResignKey:", (IMP)system_delegate_blurred, "v@:@");
    system_method(s_delegate_class, "windowDidChangeOcclusionState:", (IMP)system_delegate_shown, "v@:@");
    system_method(s_delegate_class, "windowDidMiniaturize:", (IMP)system_delegate_shown, "v@:@");
    system_method(s_delegate_class, "windowDidDeminiaturize:", (IMP)system_delegate_shown, "v@:@");
    system_method(s_delegate_class, "motionChanged:", (IMP)system_delegate_motion, "v@:@");
    objc_registerClassPair(s_delegate_class);

    // an image of no representation is a cursor of no pixels
    const id clear = ((id (*)(id, SEL, CGSize))objc_msgSend)(system_send(system_class("NSImage"), "alloc"),
                                                             system_selector("initWithSize:"), CGSizeMake(1.0, 1.0));
    s_blank_cursor = ((id (*)(id, SEL, id, CGPoint))objc_msgSend)(
        system_send(system_class("NSCursor"), "alloc"), system_selector("initWithImage:hotSpot:"), clear, CGPointZero);
    (void)system_send(clear, "release");
}

// A place in the system's pixels, from the top left of the main screen, as the frame of AppKit in points. That
// frame counts up from the bottom left of the main screen
EMBED_INLINE CGRect system_frame_of(const WindowPosition *place)
{
    const double scale = system_main_scale();
    const double width = (double)place->width / scale;
    const double height = (double)place->height / scale;
    return CGRectMake((double)place->x / scale, system_main_height() - ((double)place->y / scale) - height, width,
                      height);
}

// A window made at `place`, of no border, with its view, its delegate and the title `title`, and shown. A window
// that another owns stays in front of its owner
static void system_window_make(System *system, const WindowPosition *place, const char *title)
{
    system_begin();
    const CGRect frame = system_frame_of(place);
    system->window = ((id (*)(id, SEL, CGRect, unsigned long, unsigned long, BOOL))objc_msgSend)(
        system_send((id)s_window_class, "alloc"), system_selector("initWithContentRect:styleMask:backing:defer:"),
        frame, SYSTEM_STYLE_RESIZABLE | SYSTEM_STYLE_MINIATURIZABLE, SYSTEM_BACKING_BUFFERED, NO);
    system_send_bool(system->window, "setReleasedWhenClosed:", NO);
    (void)system_send_id(system->window, "setTitle:", system_string(title));
    // the corners round off through the layer, and what lies outside them shows the screen under the window
    system_send_bool(system->window, "setOpaque:", NO);
    (void)system_send_id(system->window, "setBackgroundColor:", system_send(system_class("NSColor"), "clearColor"));
    system_send_bool(system->window, "setHasShadow:", YES);
    system_send_bool(system->window, "setAcceptsMouseMovedEvents:", YES);
    const double scale = system_main_scale();
    system_send_size(system->window, "setContentMinSize:",
                     CGSizeMake((double)POSITION_MIN_WIDTH / scale, (double)POSITION_MIN_HEIGHT / scale));

    system->view = ((id (*)(id, SEL, CGRect))objc_msgSend)(system_send((id)s_view_class, "alloc"),
                                                           system_selector("initWithFrame:"),
                                                           CGRectMake(0.0, 0.0, frame.size.width, frame.size.height));
    system_send_bool(system->view, "setWantsLayer:", YES);
    system_send_bool(system_send(system->view, "layer"), "setMasksToBounds:", YES);
    (void)system_send_id(system->window, "setContentView:", system->view);
    // the pointer's motion and its exit from the client, wherever the window is and whatever has the focus
    const id area = ((id (*)(id, SEL, CGRect, unsigned long, id, id))objc_msgSend)(
        system_send(system_class("NSTrackingArea"), "alloc"), system_selector("initWithRect:options:owner:userInfo:"),
        CGRectZero,
        SYSTEM_TRACK_ENTERED_EXITED | SYSTEM_TRACK_MOVED | SYSTEM_TRACK_ACTIVE_ALWAYS | SYSTEM_TRACK_VISIBLE_RECT,
        system->view, (id)EMBED_NULL);
    (void)system_send_id(system->view, "addTrackingArea:", area);
    (void)system_send(area, "release");

    system->delegate = system_send(system_send((id)s_delegate_class, "alloc"), "init");
    (void)system_send_id(system->window, "setDelegate:", system->delegate);
    (void)system_send_id(system->window, "makeFirstResponder:", system->view);
    system->on_screen = 1;
    system->resize = HIT_CLIENT;
}

// the window put on the screen with the focus, its sides told to the view, and the view told it shows
static void system_window_shown(System *system)
{
    (void)system_send_id(system->window, "makeKeyAndOrderFront:", (id)EMBED_NULL);
    EMBED_CALL(system_sized, SystemMacCtx, .system = system);
    EMBED_CALL(system_border_set, SystemMacCtx, .system = system);
    EMBED_CALL(system->events->displayed, CallbackCfgEachDisplayedCfg, .context = system->context, .displayed = 1);
}

void system_display_max(const SystemWidthCfg *args)
{
    *args->width = 0u;
    *args->height = 0u;
    system_begin();
    const id pool = system_pool_open();
    const id screens = system_send(system_class("NSScreen"), "screens");
    const unsigned long count = system_unsigned(screens, "count");
    unsigned long long most = 0ULL;
    for (unsigned long at = 0UL; at < count; at += 1UL)
    {
        const id screen =
            ((id (*)(id, SEL, unsigned long))objc_msgSend)(screens, system_selector("objectAtIndex:"), at);
        const CGRect frame = system_rect(screen, "frame");
        const double scale = system_double(screen, "backingScaleFactor");
        // a screen's pixels are far inside what an unsigned int counts
        const unsigned int width = (unsigned int)((frame.size.width * scale) + 0.5);
        const unsigned int height = (unsigned int)((frame.size.height * scale) + 0.5);
        if ((unsigned long long)width * height > most)
        {
            most = (unsigned long long)width * height;
            *args->width = width;
            *args->height = height;
        }
    }
    system_pool_close(pool);
}

unsigned int platform_system_areas(const SystemAreasCfg *args)
{
    system_begin();
    const id pool = system_pool_open();
    const id screens = system_send(system_class("NSScreen"), "screens");
    const unsigned long count = system_unsigned(screens, "count");
    const double scale = system_main_scale();
    const double main_height = system_main_height();
    unsigned int put = 0u;
    // the part of each screen that the Dock and the menu bar leave, from the top left of the main screen
    for (unsigned long at = 0UL; (at < count) && (put < args->max); at += 1UL)
    {
        const id screen =
            ((id (*)(id, SEL, unsigned long))objc_msgSend)(screens, system_selector("objectAtIndex:"), at);
        const CGRect area = system_rect(screen, "visibleFrame");
        // a screen's place and sides in pixels are far inside what an int counts
        args->areas[put] =
            (WindowArea){(int)(area.origin.x * scale), (int)((main_height - area.origin.y - area.size.height) * scale),
                         (unsigned int)(area.size.width * scale), (unsigned int)(area.size.height * scale)};
        put += 1u;
    }
    system_pool_close(pool);
    return put;
}

System *system_open(const SystemPositionTitleCfg *args)
{
    System *const system = system_record_take();
    if (system == EMBED_NULL)
    {
        mmgr_line_put(args->err_msg, command_line_message("window.all-open"));
        return EMBED_NULL;
    }
    system->events = args->events;
    system->context = args->context;
    const id pool = system_pool_open();
    system_window_make(system, args->place, args->title);
    // the wake of the view's thread: a source on the main run loop in every mode, a move and a resize among them
    CFRunLoopSourceContext source = {.version = 0, .info = system, .perform = system_woken};
    system->source = CFRunLoopSourceCreate(EMBED_NULL, 0, &source);
    CFRunLoopAddSource(CFRunLoopGetMain(), system->source, kCFRunLoopCommonModes);
    // the change of the wish for less motion comes to the delegate from the workspace's own center of notes
    const id workspace = system_send(system_class("NSWorkspace"), "sharedWorkspace");
    ((void (*)(id, SEL, id, SEL, id, id))objc_msgSend)(
        system_send(workspace, "notificationCenter"), system_selector("addObserver:selector:name:object:"),
        system->delegate, system_selector("motionChanged:"),
        NSWorkspaceAccessibilityDisplayOptionsDidChangeNotification, (id)EMBED_NULL);
    // the change of the light or dark scheme comes to the same delegate from the center of notes of every program
    ((void (*)(id, SEL, id, SEL, id, id))objc_msgSend)(
        system_send(system_class("NSDistributedNotificationCenter"), "defaultCenter"),
        system_selector("addObserver:selector:name:object:"), system->delegate, system_selector("motionChanged:"),
        system_string("AppleInterfaceThemeChangedNotification"), (id)EMBED_NULL);
    system_send_bool(system_application(), "activateIgnoringOtherApps:", YES);
    system_window_shown(system);
    if (args->place->maximized)
    {
        EMBED_CALL(system_table.act, SystemCfg, .system = system, .act = ACT_MAXIMIZE);
    }
    system_pool_close(pool);
    return system;
}

System *system_owner_open(const SystemPositionTitleCfg *args)
{
    System *const owner = args->owner;
    System *const system = system_record_take();
    if (system == EMBED_NULL)
    {
        mmgr_line_put(args->err_msg, command_line_message("window.all-open"));
        return EMBED_NULL;
    }
    system->events = args->events;
    system->context = args->context;
    system->owner = owner;
    system->modal = args->modal;
    const id pool = system_pool_open();
    system_window_make(system, args->place, args->title);
    ((void (*)(id, SEL, id, long))objc_msgSend)(owner->window, system_selector("addChildWindow:ordered:"),
                                                system->window, SYSTEM_ORDERED_ABOVE);
    owner->owned = system;
    owner->blocked = args->modal;
    system_window_shown(system);
    system_pool_close(pool);
    return system;
}

void system_run(const SystemCfg *args)
{
    const id application = system_application();
    const id future = system_send(system_class("NSDate"), "distantFuture");
    while (!args->system->closed)
    {
        const id pool = system_pool_open();
        const id event = ((id (*)(id, SEL, unsigned long, id, id, BOOL))objc_msgSend)(
            application, system_selector("nextEventMatchingMask:untilDate:inMode:dequeue:"), SYSTEM_EVENT_MASK_ANY,
            future, (id)kCFRunLoopDefaultMode, YES);
        if (event != EMBED_NULL)
        {
            (void)system_send_id(application, "sendEvent:", event);
        }
        system_pool_close(pool);
    }
}

void system_pumped(const SystemCfg *args)
{
    const id application = system_application();
    const id pool = system_pool_open();
    const id past = system_send(system_class("NSDate"), "distantPast");
    id event = (id)EMBED_NULL;
    do
    {
        event = ((id (*)(id, SEL, unsigned long, id, id, BOOL))objc_msgSend)(
            application, system_selector("nextEventMatchingMask:untilDate:inMode:dequeue:"), SYSTEM_EVENT_MASK_ANY,
            past, (id)kCFRunLoopDefaultMode, YES);
        if (event != EMBED_NULL)
        {
            (void)system_send_id(application, "sendEvent:", event);
        }
    } while ((event != EMBED_NULL) && !args->system->closed);
    system_pool_close(pool);
}

void *system_native(const SystemPositionCfg *args)
{
    return (void *)args->system_read->window;
}

// an input of a pad given to the window `context` as its other inputs go
static void system_pad_input(void *context, const Input *input)
{
    const System *const system = (const System *)context;
    EMBED_CALL(system->events->input, EachInputCfg, .context = system->context, .input = input);
}

int system_pads(const SystemPadsCfg *args)
{
    if (!args->on)
    {
        EMBED_CALL(macos_pads_off, MacosPadsCfg, .context = args->system);
        return 0;
    }
    return EMBED_CALL(macos_pads_on, MacosPadsCfg, .each = system_pad_input, .context = args->system, .pads = args);
}

void system_close(const SystemCfg *args)
{
    System *const system = args->system;
    if (system->closed)
    {
        return;
    }
    EMBED_CALL(macos_pads_off, MacosPadsCfg, .context = system);
    system->closed = 1;
    const id pool = system_pool_open();
    if (system->locked)
    {
        (void)CGAssociateMouseAndMouseCursorPosition(1);
        system->locked = 0;
    }
    (void)system_send_id(system->window, "setDelegate:", (id)EMBED_NULL);
    if (system->owner != EMBED_NULL)
    {
        (void)system_send_id(system->owner->window, "removeChildWindow:", system->window);
        system->owner->owned = EMBED_NULL;
        system->owner->blocked = 0;
    }
    else
    {
        (void)system_send_id(
            system_send(system_send(system_class("NSWorkspace"), "sharedWorkspace"), "notificationCenter"),
            "removeObserver:", system->delegate);
    }
    (void)system_send_id(system->window, "orderOut:", (id)EMBED_NULL);
    (void)system_send(system->window, "close");
    system_pool_close(pool);
    // the loop waits for an event, and this one wakes it to read that the window closed
    system_loop_poke();
}

void system_free(const SystemCfg *args)
{
    System *const system = args->system;
    if (system->source != EMBED_NULL)
    {
        CFRunLoopSourceInvalidate(system->source);
        CFRelease(system->source);
        system->source = EMBED_NULL;
    }
    // the objects go with the next pool that drains, after the event that may still read them
    (void)system_send(system->view, "autorelease");
    (void)system_send(system->delegate, "autorelease");
    (void)system_send(system->window, "autorelease");
    system->taken = 0;
}

void system_present(const SystemRasterCfg *args)
{
    args->system->displayed = *args->raster;
    args->system->border_active = args->border_active;
    args->system->border_inactive = args->border_inactive;
    if (args->system->closed)
    {
        return;
    }
    EMBED_CALL(system_border_set, SystemMacCtx, .system = args->system);
    EMBED_CALL(system_draw_now, SystemMacCtx, .part = (Rect){0, 0, 0, 0}, .system = args->system);
}

void system_present_part(const SystemRasterCfg *args)
{
    args->system->displayed = *args->raster;
    args->system->border_active = args->border_active;
    args->system->border_inactive = args->border_inactive;
    if (args->system->closed || EMBED_CALL(glass_raster_rect.rect_empty, RasterRectCfg, .rect = args->part))
    {
        return;
    }
    EMBED_CALL(system_border_set, SystemMacCtx, .system = args->system);
    EMBED_CALL(system_draw_now, SystemMacCtx, .part = args->part, .system = args->system);
}

void system_wake(const SystemCfg *args)
{
    // a source's signal and the run loop's wake are safe from any thread
    CFRunLoopSourceSignal(args->system->source);
    CFRunLoopWakeUp(CFRunLoopGetMain());
}

int system_refresh_wait(void)
{
    // the window draws through AppKit, which gives it no wait for the screen's refresh
    return 0;
}

void system_icon(const SystemTitleIconCfg *args)
{
    const Raster *const icon = args->taskbar_icon;
    const unsigned long long pixels = (unsigned long long)icon->width * icon->height;
    if ((pixels == 0ULL) || (pixels > (EMBED_SIZEOF(s_icon_pixels) / EMBED_SIZEOF(s_icon_pixels[0]))))
    {
        return;
    }
    memor.cpy(&(MemoriaCfg){.dst = s_icon_pixels, .src = icon->pixels, .bytes = pixels * EMBED_SIZEOF(Color)});
    const id pool = system_pool_open();
    const embed_word row_bytes = (embed_word)icon->width * EMBED_SIZEOF(Color);
    const CGDataProviderRef provider =
        CGDataProviderCreateWithData(EMBED_NULL, s_icon_pixels, row_bytes * icon->height, EMBED_NULL);
    // the icon's alpha is straight, not multiplied into its colors
    const CGImageRef image = CGImageCreate(icon->width, icon->height, 8u, 32u, row_bytes, s_color_space,
                                           kCGBitmapByteOrder32Little | (CGBitmapInfo)kCGImageAlphaFirst, provider,
                                           EMBED_NULL, false, kCGRenderingIntentDefault);
    CGDataProviderRelease(provider);
    if (image != EMBED_NULL)
    {
        const id picture = ((id (*)(id, SEL, CGImageRef, CGSize))objc_msgSend)(
            system_send(system_class("NSImage"), "alloc"), system_selector("initWithCGImage:size:"), image,
            CGSizeMake((double)icon->width, (double)icon->height));
        (void)system_send_id(system_application(), "setApplicationIconImage:", picture);
        (void)system_send(picture, "release");
        CGImageRelease(image);
    }
    system_pool_close(pool);
}

// `frame` moved from the area `from` to the area `to`: its offset in the area and its size kept, each cut to `to`
static CGRect system_frame_moved(CGRect frame, CGRect from, CGRect to)
{
    CGRect moved = frame;
    moved.size.width = (frame.size.width < to.size.width) ? frame.size.width : to.size.width;
    moved.size.height = (frame.size.height < to.size.height) ? frame.size.height : to.size.height;
    moved.origin.x = to.origin.x + (frame.origin.x - from.origin.x);
    moved.origin.y = to.origin.y + (frame.origin.y - from.origin.y);
    moved.origin.x = (moved.origin.x < to.origin.x) ? to.origin.x : moved.origin.x;
    moved.origin.y = (moved.origin.y < to.origin.y) ? to.origin.y : moved.origin.y;
    const double right = to.origin.x + to.size.width;
    const double top = to.origin.y + to.size.height;
    moved.origin.x = ((moved.origin.x + moved.size.width) > right) ? (right - moved.size.width) : moved.origin.x;
    moved.origin.y = ((moved.origin.y + moved.size.height) > top) ? (top - moved.size.height) : moved.origin.y;
    return moved;
}

// The window moved to the screen after its own in the system's list, the first after the last. A window that fills its
// screen fills the next screen's visible frame, and the frame that it goes back to moves with it
static void system_display_next(const SystemMacCtx *args)
{
    System *const system = args->system;
    const id screens = system_send(system_class("NSScreen"), "screens");
    const unsigned long count = system_unsigned(screens, "count");
    const id own = system_send(system->window, "screen");
    unsigned long at = 0UL;
    id screen = EMBED_NULL;
    while ((at < count) && (screen != own))
    {
        screen = ((id (*)(id, SEL, unsigned long))objc_msgSend)(screens, system_selector("objectAtIndex:"), at);
        at += 1UL;
    }
    if ((count < 2UL) || (own == EMBED_NULL) || (screen != own))
    {
        return;
    }
    // `at` is one past the window's screen, the next screen's place, and the first after the last
    const id next =
        ((id (*)(id, SEL, unsigned long))objc_msgSend)(screens, system_selector("objectAtIndex:"), at % count);
    const CGRect from = system_rect(own, "visibleFrame");
    const CGRect to = system_rect(next, "visibleFrame");
    if (system->maximized)
    {
        system->restored = system_frame_moved(system->restored, from, to);
        system_frame_put(system->window, to);
    }
    else
    {
        system_frame_put(system->window, system_frame_moved(system_rect(system->window, "frame"), from, to));
    }
}

void system_act(const SystemCfg *args)
{
    System *const system = args->system;
    const id pool = system_pool_open();
    if (args->act == ACT_DISPLAY_NEXT)
    {
        EMBED_CALL(system_display_next, SystemMacCtx, .system = system);
    }
    else if (args->act == ACT_MINIMIZE)
    {
        (void)system_send_id(system->window, "miniaturize:", (id)EMBED_NULL);
    }
    else if (args->act == ACT_MAXIMIZE)
    {
        // The window fills the part of its screen that the Dock and the menu bar leave, or goes back to its frame
        // before. A window of no border has no zoom of the system's
        if (system->maximized)
        {
            system->maximized = 0;
            system_frame_put(system->window, system->restored);
        }
        else
        {
            const id screen = system_send(system->window, "screen");
            if (screen != EMBED_NULL)
            {
                system->restored = system_rect(system->window, "frame");
                system->maximized = 1;
                system_frame_put(system->window, system_rect(screen, "visibleFrame"));
            }
        }
        EMBED_CALL(system_border_set, SystemMacCtx, .system = system);
        (void)system_send(system->window, "invalidateShadow");
    }
    else if ((args->act == ACT_RAW_ON) || (args->act == ACT_RAW_OFF))
    {
        // the deltas of each motion of the mouse are its raw motion, with no speed curve of the system's
        system->raw = args->act == ACT_RAW_ON;
    }
    else if (args->act == ACT_LOCK_ON)
    {
        // The pointer stays in the window's middle and the mouse moves it no more. The window's own cursor of no
        // pixels stays on it. The warp takes a place from the top left of the main screen, in points
        const CGRect frame = system_rect(system->window, "frame");
        (void)CGAssociateMouseAndMouseCursorPosition(0);
        (void)CGWarpMouseCursorPosition(CGPointMake(frame.origin.x + (frame.size.width / 2.0),
                                                    system_main_height() - frame.origin.y - (frame.size.height / 2.0)));
        system->locked = 1;
    }
    else if (args->act == ACT_LOCK_OFF)
    {
        (void)CGAssociateMouseAndMouseCursorPosition(1);
        system->locked = 0;
    }
    else if ((args->act == ACT_DECORATED) || (args->act == ACT_UNDECORATED))
    {
        // AppKit's title bar with its close, minimize and zoom buttons, or none. The content view then takes the frame
        // less the title bar, and the window hears of its new size
        system->decorated = args->act == ACT_DECORATED;
        const unsigned long style =
            system->decorated
                ? (SYSTEM_STYLE_TITLED | SYSTEM_STYLE_CLOSABLE | SYSTEM_STYLE_MINIATURIZABLE | SYSTEM_STYLE_RESIZABLE)
                : (SYSTEM_STYLE_RESIZABLE | SYSTEM_STYLE_MINIATURIZABLE);
        ((void (*)(id, SEL, unsigned long))objc_msgSend)(system->window, system_selector("setStyleMask:"), style);
        EMBED_CALL(system_border_set, SystemMacCtx, .system = system);
        (void)system_send(system->window, "invalidateShadow");
    }
    else
    {
        system->events->closing(system->context);
    }
    system_pool_close(pool);
}

void system_on_position(const SystemPositionCfg *args)
{
    const id pool = system_pool_open();
    // a window that fills its screen keeps the frame that it goes back to
    const CGRect frame =
        args->system_read->maximized ? args->system_read->restored : system_rect(args->system_read->window, "frame");
    const double scale = system_main_scale();
    // a place and sides in pixels are far inside what an int counts
    args->position_out->x = (int)(frame.origin.x * scale);
    args->position_out->y = (int)((system_main_height() - frame.origin.y - frame.size.height) * scale);
    args->position_out->width = (unsigned int)((frame.size.width * scale) + 0.5);
    args->position_out->height = (unsigned int)((frame.size.height * scale) + 0.5);
    args->position_out->maximized = args->system_read->maximized;
    system_pool_close(pool);
}

int platform_system_scale(const SystemPositionCfg *args)
{
    // a scale in percent is a few hundred
    return (int)((EMBED_CALL(system_window_scale, SystemMacCtx, .system_read = args->system_read) * 100.0) + 0.5);
}

int system_motion_reduce(const SystemPositionCfg *args)
{
    (void)args;
    const id workspace = system_send(system_class("NSWorkspace"), "sharedWorkspace");
    return system_bool(workspace, "accessibilityDisplayShouldReduceMotion") ? 1 : 0;
}

int system_scheme_light(const SystemPositionCfg *args)
{
    (void)args;
    // The reader's defaults hold AppleInterfaceStyle only for the dark scheme, as the word Dark
    const id pool = system_pool_open();
    const id defaults = system_send(system_class("NSUserDefaults"), "standardUserDefaults");
    const id style = system_send_id(defaults, "stringForKey:", system_string("AppleInterfaceStyle"));
    system_pool_close(pool);
    return style == (id)EMBED_NULL;
}

// The own surface of a pointer on macOS: a window of no border at the cursor's level over every window. It is clear
// where its picture is, and a press goes through it to the window under it. Its layer shows the picture, from pixels
// that this file keeps for as long as the layer shows them
typedef struct
{
    id window;
    int shown;
} SystemPointer;
static SystemPointer s_pointers[SYSTEM_POINTERS];
static Color s_pointer_pixels[SYSTEM_POINTERS][POINTER_PICTURE_MAX];

// the surface `pointer` opened, off the screen, with its layer
static void system_pointer_open(SystemPointer *pointer)
{
    system_begin();
    pointer->window = ((id (*)(id, SEL, CGRect, unsigned long, unsigned long, BOOL))objc_msgSend)(
        system_send(system_class("NSWindow"), "alloc"), system_selector("initWithContentRect:styleMask:backing:defer:"),
        CGRectMake(0.0, 0.0, 1.0, 1.0), 0UL, SYSTEM_BACKING_BUFFERED, NO);
    system_send_bool(pointer->window, "setReleasedWhenClosed:", NO);
    system_send_bool(pointer->window, "setOpaque:", NO);
    (void)system_send_id(pointer->window, "setBackgroundColor:", system_send(system_class("NSColor"), "clearColor"));
    system_send_bool(pointer->window, "setHasShadow:", NO);
    system_send_bool(pointer->window, "setIgnoresMouseEvents:", YES);
    system_send_long(pointer->window, "setLevel:", (long)CGWindowLevelForKey(kCGCursorWindowLevelKey));
    system_send_long(pointer->window, "setCollectionBehavior:",
                     (long)(SYSTEM_JOIN_ALL_SPACES | SYSTEM_STATIONARY | SYSTEM_IGNORES_CYCLE));
    system_send_bool(system_send(pointer->window, "contentView"), "setWantsLayer:", YES);
}

void system_pointer_put(const SystemPointerCfg *args)
{
    if (args->at >= SYSTEM_POINTERS)
    {
        return;
    }
    SystemPointer *const pointer = &s_pointers[args->at];
    const id pool = system_pool_open();
    if (pointer->window == EMBED_NULL)
    {
        system_pointer_open(pointer);
    }
    // a surface whose window closed goes off the screen
    if (!args->shown || (args->system_read == EMBED_NULL) || args->system_read->closed)
    {
        if (pointer->shown)
        {
            (void)system_send_id(pointer->window, "orderOut:", (id)EMBED_NULL);
            pointer->shown = 0;
        }
        system_pool_close(pool);
        return;
    }
    const double scale = EMBED_CALL(system_window_scale, SystemMacCtx, .system_read = args->system_read);
    CGRect frame = system_rect(pointer->window, "frame");
    const int pictured = (args->picture != EMBED_NULL) && (args->width > 0u) && (args->height > 0u) &&
                         (args->width <= POINTER_PIXELS_MAX) && (args->height <= POINTER_PIXELS_MAX);
    if (pictured)
    {
        // the picture's pixels, each its color multiplied by its alpha, kept for the layer
        Color *const retained = s_pointer_pixels[args->at];
        const embed_word row_bytes = (embed_word)args->width * EMBED_SIZEOF(Color);
        memor.cpy(&(MemoriaCfg){.dst = retained, .src = args->picture, .bytes = row_bytes * args->height});
        const CGDataProviderRef provider =
            CGDataProviderCreateWithData(EMBED_NULL, retained, row_bytes * args->height, EMBED_NULL);
        const CGImageRef image =
            CGImageCreate(args->width, args->height, 8u, 32u, row_bytes, s_color_space,
                          kCGBitmapByteOrder32Little | (CGBitmapInfo)kCGImageAlphaPremultipliedFirst, provider,
                          EMBED_NULL, false, kCGRenderingIntentDefault);
        CGDataProviderRelease(provider);
        const id layer = system_send(system_send(pointer->window, "contentView"), "layer");
        system_send_double(layer, "setContentsScale:", scale);
        // Explicit cast takes the image as the object that the layer keeps, as Core Animation reads its contents
        (void)system_send_id(layer, "setContents:", (id)image);
        CGImageRelease(image);
        frame.size = CGSizeMake((double)args->width / scale, (double)args->height / scale);
    }
    // the picture's top left at x, y of the client. A window of no border is its client alone
    const CGRect client = system_rect(args->system_read->window, "frame");
    frame.origin.x = client.origin.x + ((double)args->x / scale);
    frame.origin.y = client.origin.y + client.size.height - ((double)args->y / scale) - frame.size.height;
    system_frame_put(pointer->window, frame);
    if (!pointer->shown)
    {
        (void)system_send(pointer->window, "orderFrontRegardless");
        pointer->shown = 1;
    }
    system_pool_close(pool);
}

void system_pointer_close(const SystemPointerCfg *args)
{
    (void)args;
    const id pool = system_pool_open();
    for (unsigned int at = 0u; at < SYSTEM_POINTERS; at += 1u)
    {
        if (s_pointers[at].window != EMBED_NULL)
        {
            (void)system_send_id(s_pointers[at].window, "orderOut:", (id)EMBED_NULL);
            (void)system_send(s_pointers[at].window, "close");
            (void)system_send(s_pointers[at].window, "autorelease");
        }
        s_pointers[at] = (SystemPointer){EMBED_NULL, 0};
    }
    system_pool_close(pool);
}
#endif
