// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// x11_wire_test.c: the X11 client of includes/platform/posix/linux/x11_wire.c run against a server. x11_wire_test.py
// starts a headless Xvfb for it and reads what each mode prints. The modes are these.
//
// `connect` prints the screen of DISPLAY, one field a line.
// `keys` prints every keycode in every state of the list, as x11_key_lookup translates it.
// `window W H` puts a pattern in a window of W by H and prints its id. The window stays open until stdin ends.
// `calls` checks each request with a reply against what the server answers.
// `events W H` opens a window and prints each event until stdin ends.
#include "../../../../includes/platform/posix/linux/x11_wire.h"
#include "../../../../includes/platform/posix/posix_kernel.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

extern char **environ;

// the states that the keys mode translates each keycode in: none, Shift, Lock, Control, Mod1, Mod2, Mod5, and pairs
static const unsigned int s_states[] = {0x00u, 0x01u, 0x02u, 0x04u, 0x08u, 0x10u, 0x80u,
                                        0x03u, 0x05u, 0x11u, 0x12u, 0x13u, 0x81u, 0x90u};

// the pixel of the pattern at `x`, `y`, which x11_wire_test.sh computes again from what xwd reads
static unsigned int pattern(unsigned int x, unsigned int y)
{
    return ((x & 0xffu) << 16u) | ((y & 0xffu) << 8u) | ((x + y) & 0xffu);
}

static int fail(const char *what)
{
    printf("FAIL %s\n", what);
    return 1;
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
    while (read(0, drained, sizeof(drained)) > 0)
    {
    }
}

static int mode_connect(X11Wire *wire)
{
    const X11Screen *const screen = x11_wire_screen(wire);
    printf("root %u\nwidth %u\nheight %u\nwidth_mm %u\nheight_mm %u\nroot_depth %u\nvisual_32 %s\n", screen->root,
           screen->width, screen->height, screen->width_mm, screen->height_mm, screen->root_depth,
           (screen->visual_32 != X11_NONE) ? "yes" : "no");
    return x11_wire_sync(wire) ? 0 : fail("sync");
}

static int mode_keys(X11Wire *wire)
{
    for (unsigned int keycode = 8u; keycode <= 255u; keycode += 1u)
    {
        for (unsigned int at = 0u; at < sizeof(s_states) / sizeof(s_states[0]); at += 1u)
        {
            embed_u32 keysym = 0u;
            char text[8];
            const unsigned int length = x11_key_lookup(wire, keycode, s_states[at], &keysym, text, sizeof(text));
            printf("%u %#x %#x %u", keycode, s_states[at], keysym, length);
            for (unsigned int each = 0u; each < length; each += 1u)
            {
                printf(" %02x", (unsigned char)text[each]);
            }
            printf("\n");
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
    printf("window %#x\n", window);
    fflush(stdout);
    stdin_ended();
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
    printf("atom %u %u %u\n", first, again, none);
    failed |= (first == X11_NONE) || (first != again) || (none != X11_NONE);
    const X11Id window = window_made(wire, 320u, 200u);
    failed |= !window_shown(wire, window);
    // a property of each format written, then read back whole and in a part too small for it
    static const char s_text[] = "a property of format 8";
    x11_change_property(wire, window, first, X11_ATOM_STRING, 8u, s_text, sizeof(s_text) - 1u);
    char read_text[64];
    X11Property property = {.out = read_text, .capacity = sizeof(read_text)};
    failed |= !x11_get_property(wire, window, first, X11_NONE, &property) || (property.format != 8u) ||
              (property.type != X11_ATOM_STRING) || (property.bytes != sizeof(s_text) - 1u) ||
              (memcmp(read_text, s_text, sizeof(s_text) - 1u) != 0) || (property.after != 0u);
    printf("property8 %u %llu %llu\n", property.format, property.bytes, property.after);
    const embed_u32 words[3] = {1u, 0x12345678u, 0xffffffffu};
    x11_change_property(wire, window, first, X11_ATOM_CARDINAL, 32u, words, 3u);
    embed_u32 read_words[3] = {0u, 0u, 0u};
    property = (X11Property){.out = read_words, .capacity = sizeof(read_words)};
    failed |= !x11_get_property(wire, window, first, X11_ATOM_CARDINAL, &property) || (property.format != 32u) ||
              (property.bytes != 12u) || (memcmp(read_words, words, 12u) != 0);
    printf("property32 %u %llu %#x %#x %#x\n", property.format, property.bytes, read_words[0], read_words[1],
           read_words[2]);
    property = (X11Property){.out = read_words, .capacity = 8u};
    failed |= !x11_get_property(wire, window, first, X11_ATOM_CARDINAL, &property) || (property.bytes != 8u) ||
              (property.after != 4u);
    printf("property32 part %llu %llu\n", property.bytes, property.after);
    // the geometry and the place on the root of the window
    unsigned int width = 0u;
    unsigned int height = 0u;
    int x = -1;
    int y = -1;
    failed |= !x11_get_geometry(wire, window, &width, &height) || (width != 320u) || (height != 200u);
    failed |= !x11_translate(wire, window, screen->root, 5, 7, &x, &y);
    printf("geometry %u %u translate %d %d\n", width, height, x, y);
    // an error on a request with a reply fails that call alone, and the connection goes on
    failed |= x11_get_geometry(wire, 0x1u, &width, &height);
    failed |= !x11_wire_sync(wire);
    printf("error isolated %s\n", x11_wire_sync(wire) ? "yes" : "no");
    // the extensions that the window uses
    unsigned int opcode = 0u;
    unsigned int event_base = 0u;
    unsigned int error_base = 0u;
    const int input = x11_query_extension(wire, "XInputExtension", &opcode, &event_base, &error_base);
    unsigned int major = 0u;
    unsigned int minor = 0u;
    const int version = input && x11_xi_query_version(wire, opcode, 2u, 0u, &major, &minor);
    printf("xinput %d version %d %u.%u\n", input, version, major, minor);
    failed |= !version;
    if (version)
    {
        x11_xi_select_events(wire, opcode, screen->root, X11_XI_ALL_MASTER_DEVICES, 1u << X11_XI_RAW_MOTION);
        x11_xi_select_events(wire, opcode, screen->root, X11_XI_ALL_MASTER_DEVICES, 0u);
    }
    unsigned int shape = 0u;
    const int shaped = x11_query_extension(wire, "SHAPE", &shape, &event_base, &error_base);
    printf("shape %d\n", shaped);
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
    printf("grab %d\n", grabbed);
    failed |= grabbed != (int)X11_GRAB_SUCCESS;
    x11_configure_window(wire, window, X11_CONFIG_X | X11_CONFIG_Y | X11_CONFIG_WIDTH | X11_CONFIG_HEIGHT, 3, 4, 300u,
                         180u);
    failed |= !x11_get_geometry(wire, window, &width, &height) || (width != 300u) || (height != 180u);
    printf("configured %u %u\n", width, height);
    x11_clear_area(wire, window, 0, 0, 0u, 0u);
    x11_unmap_window(wire, window);
    x11_destroy_window(wire, window);
    failed |= !x11_wire_sync(wire);
    // every request with no reply took: the server sent no error that no call waited for
    printf("errors %llu dropped %llu\n", x11_wire_errors(wire), x11_wire_dropped(wire));
    failed |= (x11_wire_errors(wire) != 0ULL) || (x11_wire_dropped(wire) != 0ULL);
    printf("calls %s\n", failed ? "FAIL" : "ok");
    return failed;
}

static int mode_events(X11Wire *wire, unsigned int width, unsigned int height)
{
    const X11Id window = window_made(wire, width, height);
    printf("window %#x\n", window);
    fflush(stdout);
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
            printf("event %u detail %u window %#x x %d y %d state %#x", event.code, event.detail, event.window, event.x,
                   event.y, event.state);
            if ((event.code == X11_KEY_PRESS) || (event.code == X11_KEY_RELEASE))
            {
                embed_u32 keysym = 0u;
                char text[8];
                const unsigned int length =
                    x11_key_lookup(wire, event.detail, event.state, &keysym, text, sizeof(text));
                printf(" keysym %#x text", keysym);
                for (unsigned int at = 0u; at < length; at += 1u)
                {
                    printf(" %02x", (unsigned char)text[at]);
                }
            }
            printf("\n");
            fflush(stdout);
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
            if (read(0, drained, sizeof(drained)) <= 0)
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
        printf("%x %x %x\n", keysym, lower, upper);
    }
    return 0;
}

int main(int count, char **words)
{
    kernel_environment_started(environ);
    if (count < 2)
    {
        return fail("no mode");
    }
    if (strcmp(words[1], "case") == 0)
    {
        return mode_case();
    }
    X11Wire *const wire = x11_wire_open();
    if (wire == NULL)
    {
        printf("open refused\n");
        return 2;
    }
    int code = 1;
    if (strcmp(words[1], "connect") == 0)
    {
        code = mode_connect(wire);
    }
    else if (strcmp(words[1], "keys") == 0)
    {
        code = mode_keys(wire);
    }
    else if ((strcmp(words[1], "window") == 0) && (count == 4))
    {
        code = mode_window(wire, (unsigned int)atoi(words[2]), (unsigned int)atoi(words[3]));
    }
    else if (strcmp(words[1], "calls") == 0)
    {
        code = mode_calls(wire);
    }
    else if ((strcmp(words[1], "events") == 0) && (count == 4))
    {
        code = mode_events(wire, (unsigned int)atoi(words[2]), (unsigned int)atoi(words[3]));
    }
    x11_wire_close(wire);
    return code;
}
