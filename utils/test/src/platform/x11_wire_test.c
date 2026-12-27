// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// x11_wire_test.c: the X11 client of includes/platform/posix/linux/x11_wire.c run against a server. x11_wire_test.py
// starts a headless Xvfb for it and reads what each mode prints. The modes are these.
//
// `connect` prints the screen of DISPLAY, one field a line.
// `keys` prints every keycode in every state of the list, as x11_key_lookup translates it.
// `window W H` puts a pattern in a window of W by H, prints its id, and keeps the window open until stdin ends.
// `calls` checks each request with a reply against what the server answers.
// `events W H` opens a window and prints each event until stdin ends.
// `case` prints the case of every keysym, with no server.
//
// The program links no C library, as every program of the tree. Its lines match those of x11_xlib_keys.c and
// x11_xlib_case.c, which print through printf, byte for byte. Thus each number goes out as printf's own form writes it
#include "../../../../includes/platform/platform.h"
#include "../../../../includes/platform/posix/linux/x11_wire.h"
#include "../../../../includes/platform/posix/posix_kernel.h"
#include "cellularum_laboro/cellularum_laboro.h"
#include "memoria_operor/memoria_operor.h"

// the states that the keys mode translates each keycode in: none, Shift, Lock, Control, Mod1, Mod2, Mod5, and pairs
static const unsigned int s_states[] = {0x00u, 0x01u, 0x02u, 0x04u, 0x08u, 0x10u, 0x80u,
                                        0x03u, 0x05u, 0x11u, 0x12u, 0x13u, 0x81u, 0x90u};

// the pixel of the pattern at `x`, `y`, which x11_wire_test.py computes again from what xwd reads
static unsigned int pattern(unsigned int x, unsigned int y)
{
    return ((x & 0xffu) << 16u) | ((y & 0xffu) << 8u) | ((x + y) & 0xffu);
}

static void put(const char *text)
{
    mmgr_line_put(platform_line_out(), text);
}

static void decimal(unsigned long long value)
{
    mmgr_line_decimal(platform_line_out(), value, 1u);
}

static void decimal_signed(long long value)
{
    mmgr_line_decimal_signed(platform_line_out(), value);
}

// `value` as printf's %#x writes it: 0 alone, else 0x and the digits
static void hex_marked(unsigned long long value)
{
    if (value != 0ULL)
    {
        put("0x");
    }
    mmgr_line_hex(platform_line_out(), value, 1u);
}

// `value` as printf's %x writes it, with `digits_least` digits at least, as %02x for 2
static void hex(unsigned long long value, unsigned int digits_least)
{
    mmgr_line_hex(platform_line_out(), value, digits_least);
}

// the end of a line of output
static void ended(void)
{
    mmgr_line_ch(platform_line_out(), '\n');
    platform_line_out_ended();
}

static int fail(const char *what)
{
    put("FAIL ");
    put(what);
    ended();
    return 1;
}

static int same(const char *text, const char *other)
{
    return cellul.eq(&(CatenaFinitaCfg){.src = text, .other = other, .cap = PLATFORM_TEXT_TO_TERMINATOR});
}

// The digits of `text` read as a count, and 0 for a text with no digit first. The test asks for sides of a few
// thousand, and so no count here goes past 32 bits
static unsigned int count_read(const char *text)
{
    unsigned int value = 0u;
    for (const char *at = text; (*at >= '0') && (*at <= '9'); at += 1)
    {
        value = (value * 10u) + (unsigned int)(*at - '0');
    }
    return value;
}

// a window of `width` by `height` on the root, mapped, with the events of the window's own mask
static X11Id window_made(X11Wire *wire, unsigned int width, unsigned int height)
{
    const X11Screen *const screen = x11_wire_screen(wire);
    const X11Id window = x11_wire_id(wire);
    X11WindowCfg cfg = {.window = window,
                        .parent = screen->root,
                        .x = 0,
                        .y = 0,
                        .width = width,
                        .height = height,
                        .border = 0u,
                        .depth = X11_COPY_FROM_PARENT,
                        .window_class = X11_INPUT_OUTPUT,
                        .visual = X11_COPY_FROM_PARENT};
    cfg.attributes.value_mask = X11_CW_BACK_PIXEL | X11_CW_EVENT_MASK;
    cfg.attributes.background_pixel = 0x131331u;
    cfg.attributes.event_mask = X11_EXPOSURE_MASK | X11_STRUCTURE_NOTIFY_MASK | X11_BUTTON_PRESS_MASK |
                                X11_BUTTON_RELEASE_MASK | X11_POINTER_MOTION_MASK | X11_LEAVE_WINDOW_MASK |
                                X11_KEY_PRESS_MASK | X11_KEY_RELEASE_MASK | X11_FOCUS_CHANGE_MASK |
                                X11_PROPERTY_CHANGE_MASK;
    x11_create_window(wire, &cfg);
    x11_map_window(wire, window);
    return window;
}

// events read until the server maps and exposes the window
static int window_shown(X11Wire *wire, X11Id window)
{
    int mapped = 0;
    int exposed = 0;
    X11Event event;
    while (!(mapped && exposed))
    {
        if (!x11_wire_next(wire, &event))
        {
            return 0;
        }
        mapped = mapped || ((event.code == X11_MAP_NOTIFY) && (event.window == window));
        exposed = exposed || ((event.code == X11_EXPOSE) && (event.window == window));
    }
    return 1;
}

// stdin read to its end, which x11_wire_test.py closes when it no longer needs the window
static void stdin_ended(void)
{
    char drained[64];
    while (kernel_read(0, drained, EMBED_SIZEOF(drained)) > 0)
    {
    }
}

static int mode_connect(X11Wire *wire)
{
    const X11Screen *const screen = x11_wire_screen(wire);
    put("root ");
    decimal(screen->root);
    put("\nwidth ");
    decimal(screen->width);
    put("\nheight ");
    decimal(screen->height);
    put("\nwidth_mm ");
    decimal(screen->width_mm);
    put("\nheight_mm ");
    decimal(screen->height_mm);
    put("\nroot_depth ");
    decimal(screen->root_depth);
    put("\nvisual_32 ");
    put((screen->visual_32 != X11_NONE) ? "yes" : "no");
    ended();
    return x11_wire_sync(wire) ? 0 : fail("sync");
}

// the bytes of a key's text, each as " %02x"
static void text_put(const char *text, unsigned int length)
{
    for (unsigned int each = 0u; each < length; each += 1u)
    {
        put(" ");
        hex((unsigned char)text[each], 2u);
    }
}

static int mode_keys(X11Wire *wire)
{
    for (unsigned int keycode = 8u; keycode <= 255u; keycode += 1u)
    {
        for (unsigned int at = 0u; at < EMBED_SIZEOF(s_states) / EMBED_SIZEOF(s_states[0]); at += 1u)
        {
            embed_u32 keysym = 0u;
            char text[8];
            const unsigned int length = x11_key_lookup(wire, keycode, s_states[at], &keysym, text, EMBED_SIZEOF(text));
            decimal(keycode);
            put(" ");
            hex_marked(s_states[at]);
            put(" ");
            hex_marked(keysym);
            put(" ");
            decimal(length);
            text_put(text, length);
            ended();
        }
    }
    return 0;
}

static int mode_window(X11Wire *wire, unsigned int width, unsigned int height)
{
    const X11Screen *const screen = x11_wire_screen(wire);
    const X11Id window = window_made(wire, width, height);
    if (!window_shown(wire, window))
    {
        return fail("the window was not shown");
    }
    static embed_u32 s_pixels[4096u * 4096u];
    if ((width > 4096u) || (height > 4096u))
    {
        return fail("the window is larger than the test's raster");
    }
    for (unsigned int y = 0u; y < height; y += 1u)
    {
        for (unsigned int x = 0u; x < width; x += 1u)
        {
            s_pixels[(y * width) + x] = pattern(x, y);
        }
    }
    const X11Id gc = x11_wire_id(wire);
    x11_create_gc(wire, gc, window);
    const X11ImageCfg image = {.drawable = window,
                               .gc = gc,
                               .depth = screen->root_depth,
                               .pixels = s_pixels,
                               .row_pixels = width,
                               .left = 0u,
                               .top = 0u,
                               .width = width,
                               .height = height,
                               .x = 0,
                               .y = 0};
    if (!x11_put_image(wire, &image) || !x11_wire_sync(wire) || (x11_wire_errors(wire) != 0ULL))
    {
        return fail("put image");
    }
    put("window ");
    hex_marked(window);
    ended();
    stdin_ended();
    return 0;
}

// The pattern put into a pixmap and copied to the window whole, through a context with graphics exposures. Then the
// quarter of the pixmap from width / 4, height / 4 copied to the window's top left with no graphics exposures. Last,
// blue ORed into a part of the window. The program prints the window and the NoExposure events of the window that
// came before a sync
static int mode_copy(X11Wire *wire, unsigned int width, unsigned int height)
{
    const X11Screen *const screen = x11_wire_screen(wire);
    const X11Id window = window_made(wire, width, height);
    if (!window_shown(wire, window))
    {
        return fail("the window was not shown");
    }
    static embed_u32 s_pixels[1024u * 1024u];
    if ((width > 1024u) || (height > 1024u))
    {
        return fail("the window is larger than the test's raster");
    }
    for (unsigned int y = 0u; y < height; y += 1u)
    {
        for (unsigned int x = 0u; x < width; x += 1u)
        {
            s_pixels[(y * width) + x] = pattern(x, y);
        }
    }
    const X11Id pixmap = x11_wire_id(wire);
    x11_create_pixmap(wire, pixmap, window, screen->root_depth, width, height);
    const X11Id gc = x11_wire_id(wire);
    x11_create_gc(wire, gc, window);
    const X11ImageCfg image = {.drawable = pixmap,
                               .gc = gc,
                               .depth = screen->root_depth,
                               .pixels = s_pixels,
                               .row_pixels = width,
                               .left = 0u,
                               .top = 0u,
                               .width = width,
                               .height = height,
                               .x = 0,
                               .y = 0};
    if (!x11_put_image(wire, &image))
    {
        return fail("put image");
    }
    x11_copy_area(wire, &(X11AreaCfg){.src = pixmap, .dst = window, .gc = gc, .width = width, .height = height});
    x11_change_gc_graphics_exposures(wire, gc, 0u);
    // Explicit casts place the quarter inside the window, whose sides fit an INT16
    x11_copy_area(wire, &(X11AreaCfg){.src = pixmap,
                                      .dst = window,
                                      .gc = gc,
                                      .src_x = (int)(width / 4u),
                                      .src_y = (int)(height / 4u),
                                      .width = width / 2u,
                                      .height = height / 2u});
    // the quarter from width / 2, height / 2 filled through a context that ORs blue 0xff into each pixel
    const X11Id or_gc = x11_wire_id(wire);
    x11_create_gc(wire, or_gc, window);
    x11_change_gc_function(wire, or_gc, X11_GX_OR);
    x11_change_gc_foreground(wire, or_gc, 0x0000ffu);
    // Explicit casts place the quarter inside the window, whose sides fit an INT16
    const X11Rectangle quarter = {(int)(width / 2u), (int)(height / 2u), width / 4u, height / 4u};
    x11_poly_fill_rectangle(wire, window, or_gc, &quarter, 1u);
    x11_free_gc(wire, or_gc);
    if (!x11_wire_sync(wire) || (x11_wire_errors(wire) != 0ULL))
    {
        return fail("copy area");
    }
    unsigned int no_exposures = 0u;
    while (x11_wire_pending(wire) > 0u)
    {
        X11Event event;
        if (!x11_wire_next(wire, &event))
        {
            return fail("next");
        }
        no_exposures += ((event.code == X11_NO_EXPOSURE) && (event.window == window)) ? 1u : 0u;
    }
    put("window ");
    hex_marked(window);
    put(" noexposure ");
    decimal(no_exposures);
    ended();
    stdin_ended();
    x11_free_gc(wire, gc);
    x11_free_pixmap(wire, pixmap);
    return 0;
}

static int mode_calls(X11Wire *wire)
{
    const X11Screen *const screen = x11_wire_screen(wire);
    int failed = 0;
    // an atom interned twice is one atom, and an atom of no name that only-if-exists asks for is none
    const X11Id first = x11_intern_atom(wire, "ORIOR_TEST_ATOM", 0);
    const X11Id again = x11_intern_atom(wire, "ORIOR_TEST_ATOM", 0);
    const X11Id none = x11_intern_atom(wire, "ORIOR_TEST_ATOM_NOT_THERE_31337", 1);
    put("atom ");
    decimal(first);
    put(" ");
    decimal(again);
    put(" ");
    decimal(none);
    ended();
    failed |= (first == X11_NONE) || (first != again) || (none != X11_NONE);
    const X11Id window = window_made(wire, 320u, 200u);
    failed |= !window_shown(wire, window);
    // a property of each format written, then read back whole and in a part too small for it
    static const char s_text[] = "a property of format 8";
    x11_change_property(wire, window, first, X11_ATOM_STRING, 8u, s_text, EMBED_SIZEOF(s_text) - 1u);
    char read_text[64];
    X11Property property = {.out = read_text, .capacity = EMBED_SIZEOF(read_text)};
    failed |= !x11_get_property(wire, window, first, X11_NONE, &property) || (property.format != 8u) ||
              (property.type != X11_ATOM_STRING) || (property.bytes != EMBED_SIZEOF(s_text) - 1u) ||
              (memor.cmp(&(MemoriaCfg){.src = read_text, .other = s_text, .bytes = EMBED_SIZEOF(s_text) - 1u}) != 0) ||
              (property.after != 0u);
    put("property8 ");
    decimal(property.format);
    put(" ");
    decimal(property.bytes);
    put(" ");
    decimal(property.after);
    ended();
    const embed_u32 words[3] = {1u, 0x12345678u, 0xffffffffu};
    x11_change_property(wire, window, first, X11_ATOM_CARDINAL, 32u, words, 3u);
    embed_u32 read_words[3] = {0u, 0u, 0u};
    property = (X11Property){.out = read_words, .capacity = EMBED_SIZEOF(read_words)};
    failed |= !x11_get_property(wire, window, first, X11_ATOM_CARDINAL, &property) || (property.format != 32u) ||
              (property.bytes != 12u) ||
              (memor.cmp(&(MemoriaCfg){.src = read_words, .other = words, .bytes = 12u}) != 0);
    put("property32 ");
    decimal(property.format);
    put(" ");
    decimal(property.bytes);
    for (unsigned int at = 0u; at < 3u; at += 1u)
    {
        put(" ");
        hex_marked(read_words[at]);
    }
    ended();
    property = (X11Property){.out = read_words, .capacity = 8u};
    failed |= !x11_get_property(wire, window, first, X11_ATOM_CARDINAL, &property) || (property.bytes != 8u) ||
              (property.after != 4u);
    put("property32 part ");
    decimal(property.bytes);
    put(" ");
    decimal(property.after);
    ended();
    // the geometry and the place on the root of the window
    unsigned int width = 0u;
    unsigned int height = 0u;
    int x = -1;
    int y = -1;
    failed |= !x11_get_geometry(wire, window, &width, &height) || (width != 320u) || (height != 200u);
    failed |= !x11_translate(wire, window, screen->root, 5, 7, &x, &y);
    put("geometry ");
    decimal(width);
    put(" ");
    decimal(height);
    put(" translate ");
    decimal_signed(x);
    put(" ");
    decimal_signed(y);
    ended();
    // an error on a request with a reply fails that call alone, and the connection goes on
    failed |= x11_get_geometry(wire, 0x1u, &width, &height);
    failed |= !x11_wire_sync(wire);
    put("error isolated ");
    put(x11_wire_sync(wire) ? "yes" : "no");
    ended();
    // the extensions that the window uses
    unsigned int opcode = 0u;
    unsigned int event_base = 0u;
    unsigned int error_base = 0u;
    const int input = x11_query_extension(wire, "XInputExtension", &opcode, &event_base, &error_base);
    unsigned int major = 0u;
    unsigned int minor = 0u;
    const int version = input && x11_xi_query_version(wire, opcode, 2u, 0u, &major, &minor);
    put("xinput ");
    decimal_signed(input);
    put(" version ");
    decimal_signed(version);
    put(" ");
    decimal(major);
    put(".");
    decimal(minor);
    ended();
    failed |= !version;
    if (version)
    {
        x11_xi_select_events(wire, opcode, screen->root, X11_XI_ALL_MASTER_DEVICES, 1u << X11_XI_RAW_MOTION);
        x11_xi_select_events(wire, opcode, screen->root, X11_XI_ALL_MASTER_DEVICES, 0u);
    }
    unsigned int shape = 0u;
    const int shaped = x11_query_extension(wire, "SHAPE", &shape, &event_base, &error_base);
    put("shape ");
    decimal_signed(shaped);
    ended();
    failed |= !shaped;
    // the pointer's surface: a window of depth 32 with its colormap, its pixmap and an empty input region
    if (screen->visual_32 != X11_NONE)
    {
        const X11Id colormap = x11_wire_id(wire);
        x11_create_colormap(wire, colormap, screen->root, screen->visual_32);
        const X11Id surface = x11_wire_id(wire);
        X11WindowCfg cfg = {.window = surface,
                            .parent = screen->root,
                            .x = 10,
                            .y = 10,
                            .width = 48u,
                            .height = 48u,
                            .border = 0u,
                            .depth = 32u,
                            .window_class = X11_INPUT_OUTPUT,
                            .visual = screen->visual_32};
        cfg.attributes.value_mask =
            X11_CW_BACK_PIXEL | X11_CW_BORDER_PIXEL | X11_CW_OVERRIDE_REDIRECT | X11_CW_COLORMAP;
        cfg.attributes.override_redirect = 1u;
        cfg.attributes.colormap = colormap;
        x11_create_window(wire, &cfg);
        const X11Id pixmap = x11_wire_id(wire);
        x11_create_pixmap(wire, pixmap, surface, 32u, 48u, 48u);
        const X11Id gc = x11_wire_id(wire);
        x11_create_gc(wire, gc, pixmap);
        if (shaped)
        {
            x11_shape_cleared(wire, shape, surface, X11_SHAPE_INPUT);
        }
        x11_map_window(wire, surface);
        x11_free_gc(wire, gc);
        x11_free_pixmap(wire, pixmap);
        x11_destroy_window(wire, surface);
        x11_free_colormap(wire, colormap);
    }
    // the cursor of no pixels, from a bitmap of depth 1 cleared to 0
    const X11Id clear = x11_wire_id(wire);
    x11_create_pixmap(wire, clear, window, 1u, 1u, 1u);
    const X11Id clear_gc = x11_wire_id(wire);
    x11_create_gc(wire, clear_gc, clear);
    x11_put_bitmap_cleared(wire, clear, clear_gc, 1u, 1u);
    x11_free_gc(wire, clear_gc);
    const X11Id cursor = x11_wire_id(wire);
    x11_create_cursor(wire, cursor, clear, clear);
    X11Attributes cursor_set = {.value_mask = X11_CW_CURSOR, .cursor = cursor};
    x11_change_attributes(wire, window, &cursor_set);
    x11_free_cursor(wire, cursor);
    x11_free_pixmap(wire, clear);
    // the requests of the window manager's, which no window manager answers here, and the pointer's
    const embed_u32 data[5] = {3u, 0u, 0u, 0u, 0u};
    x11_client_message(wire, screen->root, X11_SUBSTRUCTURE_REDIRECT_MASK | X11_SUBSTRUCTURE_NOTIFY_MASK, window,
                       x11_intern_atom(wire, "WM_CHANGE_STATE", 0), data);
    const int grabbed = x11_grab_pointer(wire, window, 1, X11_BUTTON_PRESS_MASK | X11_POINTER_MOTION_MASK, window);
    x11_warp_pointer(wire, window, 160, 100);
    x11_ungrab_pointer(wire);
    put("grab ");
    decimal_signed(grabbed);
    ended();
    failed |= grabbed != (int)X11_GRAB_SUCCESS;
    x11_configure_window(wire, window, X11_CONFIG_X | X11_CONFIG_Y | X11_CONFIG_WIDTH | X11_CONFIG_HEIGHT, 3, 4, 300u,
                         180u);
    failed |= !x11_get_geometry(wire, window, &width, &height) || (width != 300u) || (height != 180u);
    put("configured ");
    decimal(width);
    put(" ");
    decimal(height);
    ended();
    x11_clear_area(wire, window, 0, 0, 0u, 0u);
    x11_unmap_window(wire, window);
    x11_destroy_window(wire, window);
    failed |= !x11_wire_sync(wire);
    // every request with no reply took: the server sent no error that no call waited for
    put("errors ");
    decimal(x11_wire_errors(wire));
    put(" dropped ");
    decimal(x11_wire_dropped(wire));
    ended();
    failed |= (x11_wire_errors(wire) != 0ULL) || (x11_wire_dropped(wire) != 0ULL);
    put("calls ");
    put(failed ? "FAIL" : "ok");
    ended();
    return failed;
}

static int mode_events(X11Wire *wire, unsigned int width, unsigned int height)
{
    const X11Id window = window_made(wire, width, height);
    put("window ");
    hex_marked(window);
    ended();
    KernelWait waits[2] = {{0, KERNEL_POLLIN, 0}, {x11_wire_descriptor(wire), KERNEL_POLLIN, 0}};
    for (;;)
    {
        while (x11_wire_pending(wire) > 0u)
        {
            X11Event event;
            if (!x11_wire_next(wire, &event))
            {
                return fail("next");
            }
            put("event ");
            decimal(event.code);
            put(" detail ");
            decimal(event.detail);
            put(" window ");
            hex_marked(event.window);
            put(" x ");
            decimal_signed(event.x);
            put(" y ");
            decimal_signed(event.y);
            put(" state ");
            hex_marked(event.state);
            if ((event.code == X11_KEY_PRESS) || (event.code == X11_KEY_RELEASE))
            {
                embed_u32 keysym = 0u;
                char text[8];
                const unsigned int length =
                    x11_key_lookup(wire, event.detail, event.state, &keysym, text, EMBED_SIZEOF(text));
                put(" keysym ");
                hex_marked(keysym);
                put(" text");
                text_put(text, length);
            }
            ended();
        }
        waits[0].revents = 0;
        waits[1].revents = 0;
        if (kernel_poll(waits, 2u, -1) < 0)
        {
            continue;
        }
        if (waits[0].revents != 0)
        {
            char drained[64];
            if (kernel_read(0, drained, EMBED_SIZEOF(drained)) <= 0)
            {
                return 0;
            }
        }
    }
}

// the case of every keysym from 0 to 0xffff and of every Unicode keysym, one line each, with no server
static int mode_case(void)
{
    for (embed_u32 keysym = 0u; keysym <= 0x0110ffffu; keysym += 1u)
    {
        if (keysym == 0x10000u)
        {
            keysym = 0x01000100u;
        }
        embed_u32 lower = 0u;
        embed_u32 upper = 0u;
        x11_keysym_case(keysym, &lower, &upper);
        hex(keysym, 1u);
        put(" ");
        hex(lower, 1u);
        put(" ");
        hex(upper, 1u);
        ended();
    }
    return 0;
}

int program_main(int count, char **words)
{
    if (count < 2)
    {
        return fail("no mode");
    }
    if (same(words[1], "case"))
    {
        return mode_case();
    }
    // x11_wire_test.py reads the window's id and each event as they come, while the program runs
    platform_line_out_every_write();
    X11Wire *const wire = x11_wire_open();
    if (wire == EMBED_NULL)
    {
        put("open refused");
        ended();
        return 2;
    }
    int code = 1;
    if (same(words[1], "connect"))
    {
        code = mode_connect(wire);
    }
    else if (same(words[1], "keys"))
    {
        code = mode_keys(wire);
    }
    else if (same(words[1], "window") && (count == 4))
    {
        code = mode_window(wire, count_read(words[2]), count_read(words[3]));
    }
    else if (same(words[1], "copy") && (count == 4))
    {
        code = mode_copy(wire, count_read(words[2]), count_read(words[3]));
    }
    else if (same(words[1], "calls"))
    {
        code = mode_calls(wire);
    }
    else if (same(words[1], "events") && (count == 4))
    {
        code = mode_events(wire, count_read(words[2]), count_read(words[3]));
    }
    x11_wire_close(wire);
    return code;
}
