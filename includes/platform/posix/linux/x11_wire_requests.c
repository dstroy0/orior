// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// x11_wire_requests.c: the requests of the X client after its setup. That is the windows, the images, the
// pointer, the shapes and the cursors. It also holds the keys and their translation to text.
#if defined(__linux__)
#include "memoria_operor/memoria_operor.h"
#include "x11_wire_internal.h"

void x11_wire_close(X11Wire *wire)
{
    if ((wire == EMBED_NULL) || !wire->taken)
    {
        return;
    }
    (void)x11_wire_flush(wire);
    (void)kernel_close(wire->descriptor);
    wire->taken = 0;
}

const X11Screen *x11_wire_screen(const X11Wire *wire)
{
    return &wire->screen;
}

int x11_wire_descriptor(const X11Wire *wire)
{
    return wire->descriptor;
}

X11Id x11_wire_id(X11Wire *wire)
{
    // the first id is the base, and each next one steps by the lowest bit of the mask, as xcb_generate_id steps.
    // With no XC-MISC the range ends at the mask
    if (wire->id_last == 0u)
    {
        wire->id_last = wire->id_inc;
        return wire->id_base;
    }
    if ((wire->id_inc == 0u) || (wire->id_last > wire->id_max))
    {
        return X11_NONE;
    }
    const embed_u32 id = wire->id_last | wire->id_base;
    wire->id_last += wire->id_inc;
    return id;
}

unsigned long long x11_wire_errors(const X11Wire *wire)
{
    return wire->errors;
}

unsigned long long x11_wire_dropped(const X11Wire *wire)
{
    return wire->events_dropped;
}

int x11_wire_sync(X11Wire *wire)
{
    unsigned char head[32];
    if (!x11_request(wire, 43u, 0u, 1ULL))
    {
        return 0;
    }
    return x11_reply(wire, wire->sent, head);
}

// ---- the requests of the core protocol ----

X11Id x11_intern_atom(X11Wire *wire, const char *name, int only_if_exists)
{
    const unsigned int length = x11_length(name, 0xffffu);
    unsigned char head[32];
    // Explicit cast writes the BOOL of only-if-exists
    if (!x11_request(wire, 16u, (unsigned int)(only_if_exists != 0), 2ULL + ((length + 3ULL) / 4ULL)))
    {
        return X11_NONE;
    }
    x11_put16(wire, length);
    x11_put16(wire, 0u);
    x11_put_bytes(wire, name, length);
    x11_put_bytes(wire, EMBED_NULL, x11_pad(length));
    return x11_reply(wire, wire->sent, head)
               ? (embed_u32)EMBED_CALL(parva_extremitas.rd, EndianCfg, .src = head + 8, .width = MMGR_ENDIAN_32)
               : X11_NONE;
}

// the values of `attributes` in the order of their bits, and their count
static unsigned int x11_values_count(const X11Attributes *attributes)
{
    static const embed_u32 s_bits[7] = {
        X11_CW_BACK_PIXMAP, X11_CW_BACK_PIXEL, X11_CW_BORDER_PIXEL, X11_CW_OVERRIDE_REDIRECT,
        X11_CW_EVENT_MASK,  X11_CW_COLORMAP,   X11_CW_CURSOR};
    unsigned int count = 0u;
    for (unsigned int at = 0u; at < 7u; at += 1u)
    {
        count += ((attributes->value_mask & s_bits[at]) != 0u) ? 1u : 0u;
    }
    return count;
}

static void x11_values_put(X11Wire *wire, const X11Attributes *attributes)
{
    if (attributes->value_mask & X11_CW_BACK_PIXMAP)
    {
        x11_put32(wire, attributes->background_pixmap);
    }
    if (attributes->value_mask & X11_CW_BACK_PIXEL)
    {
        x11_put32(wire, attributes->background_pixel);
    }
    if (attributes->value_mask & X11_CW_BORDER_PIXEL)
    {
        x11_put32(wire, attributes->border_pixel);
    }
    if (attributes->value_mask & X11_CW_OVERRIDE_REDIRECT)
    {
        // a BOOL in the low byte of its value of 4 bytes
        x11_put32(wire, attributes->override_redirect ? 1u : 0u);
    }
    if (attributes->value_mask & X11_CW_EVENT_MASK)
    {
        x11_put32(wire, attributes->event_mask);
    }
    if (attributes->value_mask & X11_CW_COLORMAP)
    {
        x11_put32(wire, attributes->colormap);
    }
    if (attributes->value_mask & X11_CW_CURSOR)
    {
        x11_put32(wire, attributes->cursor);
    }
}

// the bits of `attributes` that x11_values_put writes
#define X11_CW_KNOWN                                                                                                   \
    (X11_CW_BACK_PIXMAP | X11_CW_BACK_PIXEL | X11_CW_BORDER_PIXEL | X11_CW_OVERRIDE_REDIRECT | X11_CW_EVENT_MASK |     \
     X11_CW_COLORMAP | X11_CW_CURSOR)

void x11_create_window(X11Wire *wire, const X11WindowCfg *cfg)
{
    const unsigned int values = x11_values_count(&cfg->attributes);
    if (!x11_request(wire, 1u, cfg->depth, 8ULL + values))
    {
        return;
    }
    x11_put32(wire, cfg->window);
    x11_put32(wire, cfg->parent);
    x11_put_i16(wire, cfg->x);
    x11_put_i16(wire, cfg->y);
    x11_put16(wire, cfg->width);
    x11_put16(wire, cfg->height);
    x11_put16(wire, cfg->border);
    x11_put16(wire, cfg->window_class);
    x11_put32(wire, cfg->visual);
    x11_put32(wire, cfg->attributes.value_mask & X11_CW_KNOWN);
    x11_values_put(wire, &cfg->attributes);
}

void x11_change_attributes(X11Wire *wire, X11Id window, const X11Attributes *attributes)
{
    if (!x11_request(wire, 2u, 0u, 3ULL + x11_values_count(attributes)))
    {
        return;
    }
    x11_put32(wire, window);
    x11_put32(wire, attributes->value_mask & X11_CW_KNOWN);
    x11_values_put(wire, attributes);
}

// a request of one window and no reply: DestroyWindow, MapWindow or UnmapWindow
static void x11_window_request(X11Wire *wire, unsigned int opcode, X11Id window)
{
    if (x11_request(wire, opcode, 0u, 2ULL))
    {
        x11_put32(wire, window);
    }
}

void x11_destroy_window(X11Wire *wire, X11Id window)
{
    x11_window_request(wire, 4u, window);
}

void x11_map_window(X11Wire *wire, X11Id window)
{
    x11_window_request(wire, 8u, window);
}

void x11_unmap_window(X11Wire *wire, X11Id window)
{
    x11_window_request(wire, 10u, window);
}

void x11_configure_window(X11Wire *wire, X11Id window, unsigned int value_mask, int x, int y, unsigned int width,
                          unsigned int height)
{
    const unsigned int known =
        value_mask & (X11_CONFIG_X | X11_CONFIG_Y | X11_CONFIG_WIDTH | X11_CONFIG_HEIGHT | X11_CONFIG_STACK_MODE);
    unsigned int values = 0u;
    for (unsigned int bit = 1u; bit <= X11_CONFIG_STACK_MODE; bit <<= 1u)
    {
        values += ((known & bit) != 0u) ? 1u : 0u;
    }
    if (!x11_request(wire, 12u, 0u, 3ULL + values))
    {
        return;
    }
    x11_put32(wire, window);
    x11_put16(wire, known);
    x11_put16(wire, 0u);
    // each value takes 4 bytes, an INT16 as a 32-bit two's complement
    if (known & X11_CONFIG_X)
    {
        x11_put_i32(wire, x);
    }
    if (known & X11_CONFIG_Y)
    {
        x11_put_i32(wire, y);
    }
    if (known & X11_CONFIG_WIDTH)
    {
        x11_put32(wire, width);
    }
    if (known & X11_CONFIG_HEIGHT)
    {
        x11_put32(wire, height);
    }
    if (known & X11_CONFIG_STACK_MODE)
    {
        x11_put32(wire, X11_STACK_ABOVE);
    }
}

int x11_get_geometry(X11Wire *wire, X11Id drawable, unsigned int *width, unsigned int *height)
{
    unsigned char head[32];
    if (!x11_request(wire, 14u, 0u, 2ULL))
    {
        return 0;
    }
    x11_put32(wire, drawable);
    if (!x11_reply(wire, wire->sent, head))
    {
        return 0;
    }
    *width = (unsigned int)EMBED_CALL(parva_extremitas.rd, EndianCfg, .src = head + 16, .width = MMGR_ENDIAN_16);
    *height = (unsigned int)EMBED_CALL(parva_extremitas.rd, EndianCfg, .src = head + 18, .width = MMGR_ENDIAN_16);
    return 1;
}

void x11_change_property(X11Wire *wire, X11Id window, X11Id property, X11Id type, unsigned int format, const void *data,
                         unsigned long long count)
{
    const unsigned long long bytes = count * (format / 8u);
    if (((format != 8u) && (format != 16u) && (format != 32u)) ||
        !x11_request(wire, 18u, X11_PROP_MODE_REPLACE, 6ULL + ((bytes + 3ULL) / 4ULL)))
    {
        return;
    }
    x11_put32(wire, window);
    x11_put32(wire, property);
    x11_put32(wire, type);
    x11_put8(wire, format);
    x11_put8(wire, 0u);
    x11_put16(wire, 0u);
    // Explicit cast writes a count that the largest request bounds
    x11_put32(wire, (embed_u32)count);
    if (format == 8u)
    {
        x11_put_bytes(wire, data, bytes);
    }
    else if (format == 16u)
    {
        const embed_u16 *const words = data;
        for (unsigned long long at = 0ULL; at < count; at += 1ULL)
        {
            x11_put16(wire, words[at]);
        }
    }
    else
    {
        const embed_u32 *const words = data;
        for (unsigned long long at = 0ULL; at < count; at += 1ULL)
        {
            x11_put32(wire, words[at]);
        }
    }
    x11_put_bytes(wire, EMBED_NULL, x11_pad(bytes));
}

int x11_get_property(X11Wire *wire, X11Id window, X11Id property, X11Id type, X11Property *property_out)
{
    property_out->type = X11_NONE;
    property_out->format = 0u;
    property_out->bytes = 0ULL;
    property_out->after = 0ULL;
    unsigned char head[32];
    if ((property_out->capacity < 4ULL) || !x11_request(wire, 20u, 0u, 6ULL))
    {
        return 0;
    }
    x11_put32(wire, window);
    x11_put32(wire, property);
    x11_put32(wire, type);
    x11_put32(wire, 0u);
    // Explicit cast writes the units of 4 bytes that the buffer holds, at max what a CARD32 counts
    x11_put32(wire, (embed_u32)(((property_out->capacity / 4ULL) < 0xffffffffULL) ? (property_out->capacity / 4ULL)
                                                                                  : 0xffffffffULL));
    if (!x11_reply(wire, wire->sent, head))
    {
        return 0;
    }
    property_out->format = head[1];
    property_out->type =
        (embed_u32)EMBED_CALL(parva_extremitas.rd, EndianCfg, .src = head + 8, .width = MMGR_ENDIAN_32);
    property_out->after =
        (embed_u32)EMBED_CALL(parva_extremitas.rd, EndianCfg, .src = head + 12, .width = MMGR_ENDIAN_32);
    const unsigned long long value =
        (unsigned long long)EMBED_CALL(parva_extremitas.rd, EndianCfg, .src = head + 16, .width = MMGR_ENDIAN_32) *
        (property_out->format / 8u);
    const unsigned long long retained = (value < property_out->capacity) ? value : property_out->capacity;
    property_out->bytes = x11_reply_take(wire, property_out->out, retained);
    if (property_out->format == 16u)
    {
        // each unit of 16 bits from the order of the wire into the order of the host
        unsigned char *const bytes = property_out->out;
        for (unsigned long long at = 0ULL; (at + 1ULL) < property_out->bytes; at += 2ULL)
        {
            const embed_u16 word =
                (embed_u16)EMBED_CALL(parva_extremitas.rd, EndianCfg, .src = bytes + at, .width = MMGR_ENDIAN_16);
            EMBED_CALL(memor.cpy, MemoriaCfg, .dst = bytes + at, .src = &word, .bytes = 2u);
        }
    }
    else if (property_out->format == 32u)
    {
        unsigned char *const bytes = property_out->out;
        for (unsigned long long at = 0ULL; (at + 3ULL) < property_out->bytes; at += 4ULL)
        {
            const embed_u32 word =
                (embed_u32)EMBED_CALL(parva_extremitas.rd, EndianCfg, .src = bytes + at, .width = MMGR_ENDIAN_32);
            EMBED_CALL(memor.cpy, MemoriaCfg, .dst = bytes + at, .src = &word, .bytes = 4u);
        }
    }
    x11_reply_done(wire);
    return 1;
}

X11Id x11_get_selection_owner(X11Wire *wire, X11Id selection)
{
    unsigned char head[32];
    if (!x11_request(wire, 23u, 0u, 2ULL))
    {
        return X11_NONE;
    }
    x11_put32(wire, selection);
    return x11_reply(wire, wire->sent, head)
               ? (embed_u32)EMBED_CALL(parva_extremitas.rd, EndianCfg, .src = head + 8, .width = MMGR_ENDIAN_32)
               : X11_NONE;
}

void x11_client_message(X11Wire *wire, X11Id destination, embed_u32 event_mask, X11Id window, X11Id type,
                        const embed_u32 data[5])
{
    if (!x11_request(wire, 25u, 0u, 11ULL))
    {
        return;
    }
    x11_put32(wire, destination);
    x11_put32(wire, event_mask);
    // the event: its code, its format, a sequence of 0, its window, its type and its 20 bytes of data
    x11_put8(wire, X11_CLIENT_MESSAGE);
    x11_put8(wire, 32u);
    x11_put16(wire, 0u);
    x11_put32(wire, window);
    x11_put32(wire, type);
    for (unsigned int at = 0u; at < 5u; at += 1u)
    {
        x11_put32(wire, data[at]);
    }
}

void x11_send_event(X11Wire *wire, X11Id destination, embed_u32 event_mask, const unsigned char event[32])
{
    if (!x11_request(wire, 25u, 0u, 11ULL))
    {
        return;
    }
    x11_put32(wire, destination);
    x11_put32(wire, event_mask);
    x11_put_bytes(wire, event, 32ULL);
}

int x11_grab_pointer(X11Wire *wire, X11Id window, int owner_events, unsigned int event_mask, X11Id confine)
{
    unsigned char head[32];
    // Explicit cast writes the BOOL of owner-events
    if (!x11_request(wire, 26u, (unsigned int)(owner_events != 0), 6ULL))
    {
        return -1;
    }
    x11_put32(wire, window);
    x11_put16(wire, event_mask & 0xffffu);
    // the pointer and the keyboard go on Asynchronous, and the grab has no cursor of its own and the time CurrentTime
    x11_put8(wire, 1u);
    x11_put8(wire, 1u);
    x11_put32(wire, confine);
    x11_put32(wire, X11_NONE);
    x11_put32(wire, 0u);
    return x11_reply(wire, wire->sent, head) ? (int)head[1] : -1;
}

void x11_ungrab_pointer(X11Wire *wire)
{
    if (x11_request(wire, 27u, 0u, 2ULL))
    {
        x11_put32(wire, 0u);
    }
}

int x11_translate(X11Wire *wire, X11Id from, X11Id to, int x, int y, int *to_x, int *to_y)
{
    unsigned char head[32];
    if (!x11_request(wire, 40u, 0u, 4ULL))
    {
        return 0;
    }
    x11_put32(wire, from);
    x11_put32(wire, to);
    x11_put_i16(wire, x);
    x11_put_i16(wire, y);
    if (!x11_reply(wire, wire->sent, head))
    {
        return 0;
    }
    *to_x = x11_i16(head + 12);
    *to_y = x11_i16(head + 14);
    return 1;
}

void x11_warp_pointer(X11Wire *wire, X11Id to, int x, int y)
{
    if (!x11_request(wire, 41u, 0u, 6ULL))
    {
        return;
    }
    // no source window, and a source rectangle of 0, 0, 0, 0
    x11_put32(wire, X11_NONE);
    x11_put32(wire, to);
    x11_put_i16(wire, 0);
    x11_put_i16(wire, 0);
    x11_put16(wire, 0u);
    x11_put16(wire, 0u);
    x11_put_i16(wire, x);
    x11_put_i16(wire, y);
}

void x11_create_pixmap(X11Wire *wire, X11Id pixmap, X11Id drawable, unsigned int depth, unsigned int width,
                       unsigned int height)
{
    if (!x11_request(wire, 53u, depth, 4ULL))
    {
        return;
    }
    x11_put32(wire, pixmap);
    x11_put32(wire, drawable);
    x11_put16(wire, width);
    x11_put16(wire, height);
}

// a request of one resource and no reply: FreePixmap, FreeGC, FreeColormap or FreeCursor
static void x11_free_request(X11Wire *wire, unsigned int opcode, X11Id resource)
{
    if (x11_request(wire, opcode, 0u, 2ULL))
    {
        x11_put32(wire, resource);
    }
}

void x11_free_pixmap(X11Wire *wire, X11Id pixmap)
{
    x11_free_request(wire, 54u, pixmap);
}

void x11_create_gc(X11Wire *wire, X11Id gc, X11Id drawable)
{
    if (!x11_request(wire, 55u, 0u, 4ULL))
    {
        return;
    }
    x11_put32(wire, gc);
    x11_put32(wire, drawable);
    x11_put32(wire, 0u);
}

void x11_free_gc(X11Wire *wire, X11Id gc)
{
    x11_free_request(wire, 60u, gc);
}

void x11_clear_area(X11Wire *wire, X11Id window, int x, int y, unsigned int width, unsigned int height)
{
    if (!x11_request(wire, 61u, 0u, 4ULL))
    {
        return;
    }
    x11_put32(wire, window);
    x11_put_i16(wire, x);
    x11_put_i16(wire, y);
    x11_put16(wire, width);
    x11_put16(wire, height);
}

// One request of PutImage of ZPixmap: `rows` rows of `columns` pixels from `row`, `column` of the image. Each row has
// its pad to `row_bytes`, and its bytes go in the order of an image of the server
static void x11_put_image_part(X11Wire *wire, const X11ImageCfg *cfg, unsigned int row, unsigned int column,
                               unsigned int rows, unsigned int columns, unsigned int row_bytes)
{
    const unsigned long long bytes = (unsigned long long)row_bytes * rows;
    if (!x11_request(wire, 72u, 2u, (X11_PUT_IMAGE_HEADER + bytes + 3ULL) / 4ULL))
    {
        return;
    }
    x11_put32(wire, cfg->drawable);
    x11_put32(wire, cfg->gc);
    x11_put16(wire, columns);
    x11_put16(wire, rows);
    // Explicit cast places a part inside a drawable, whose sides fit an INT16
    x11_put_i16(wire, cfg->x + (int)column);
    x11_put_i16(wire, cfg->y + (int)row);
    x11_put8(wire, 0u);
    x11_put8(wire, cfg->depth);
    x11_put16(wire, 0u);
    const int same_order = (wire->image_msb_first != 0u) == (EMBED_BIG_ENDIAN != 0);
    for (unsigned int each = 0u; each < rows; each += 1u)
    {
        const embed_u32 *const from =
            cfg->pixels + ((unsigned long long)(cfg->top + row + each) * cfg->row_pixels) + cfg->left + column;
        if (same_order)
        {
            x11_put_bytes(wire, from, (unsigned long long)columns * 4ULL);
        }
        else
        {
            for (unsigned int pixel = 0u; pixel < columns; pixel += 1u)
            {
                // each pixel with its bytes in the order that the server takes
                x11_put32(wire, wire->image_msb_first
                                    ? (embed_u32)EMBED_CALL(magna_extremitas.rev, EndianCfg, .val = from[pixel],
                                                            .width = MMGR_ENDIAN_32)
                                    : from[pixel]);
            }
        }
        x11_put_bytes(wire, EMBED_NULL, row_bytes - (columns * 4u));
    }
    x11_put_bytes(wire, EMBED_NULL, x11_pad(bytes));
}

int x11_put_image(X11Wire *wire, const X11ImageCfg *cfg)
{
    unsigned int pad = 0u;
    for (unsigned int at = 0u; at < wire->format_count; at += 1u)
    {
        pad =
            ((wire->formats[at].depth == cfg->depth) && (wire->formats[at].bits == 32u)) ? wire->formats[at].pad : pad;
    }
    if ((pad == 0u) || (cfg->width == 0u) || (cfg->height == 0u))
    {
        return pad != 0u;
    }
    // the bytes that one request carries past its header, as PutSubImage of PutImage.c counts them
    const unsigned long long units =
        (wire->max_request < X11_PUT_IMAGE_UNITS_MAX) ? wire->max_request : X11_PUT_IMAGE_UNITS_MAX;
    const unsigned long long available = (units * 4ULL) - X11_PUT_IMAGE_HEADER;
    // the bytes of a row of `columns` pixels, padded to the pad of the format
    const unsigned long long pad_bytes = pad / 8u;
    const unsigned long long whole_row =
        ((((unsigned long long)cfg->width * 4ULL) + pad_bytes - 1ULL) / pad_bytes) * pad_bytes;
    if (whole_row <= available)
    {
        // Explicit cast takes the rows that fit one request, at least one
        const unsigned int rows_each = (unsigned int)(available / whole_row);
        for (unsigned int row = 0u; row < cfg->height; row += rows_each)
        {
            const unsigned int rows = ((cfg->height - row) < rows_each) ? (cfg->height - row) : rows_each;
            // Explicit cast takes a row that fits one request
            x11_put_image_part(wire, cfg, row, 0u, rows, cfg->width, (unsigned int)whole_row);
        }
        return 1;
    }
    // a row wider than one request goes in parts of the pixels that fit, as PutSubImage splits it.
    // Explicit cast takes the pixels of one request, far below 2^32
    const unsigned int columns_each = (unsigned int)((((available * 8ULL) / pad) * pad) / 32ULL);
    for (unsigned int row = 0u; row < cfg->height; row += 1u)
    {
        for (unsigned int column = 0u; column < cfg->width; column += columns_each)
        {
            const unsigned int columns = ((cfg->width - column) < columns_each) ? (cfg->width - column) : columns_each;
            const unsigned long long row_bytes =
                ((((unsigned long long)columns * 4ULL) + pad_bytes - 1ULL) / pad_bytes) * pad_bytes;
            // Explicit cast takes a part that fits one request
            x11_put_image_part(wire, cfg, row, column, 1u, columns, (unsigned int)row_bytes);
        }
    }
    return 1;
}

void x11_put_bitmap_cleared(X11Wire *wire, X11Id pixmap, X11Id gc, unsigned int width, unsigned int height)
{
    // XYPixmap of depth 1 with no left pad: each row of `width` bits padded to the server's bitmap-format-scanline-pad
    const unsigned int pad = (wire->bitmap_pad != 0u) ? wire->bitmap_pad : 32u;
    const unsigned long long row_bytes = (((unsigned long long)width + pad - 1ULL) / pad) * (pad / 8u);
    const unsigned long long bytes = row_bytes * height;
    if (!x11_request(wire, 72u, 1u, (X11_PUT_IMAGE_HEADER + bytes + 3ULL) / 4ULL))
    {
        return;
    }
    x11_put32(wire, pixmap);
    x11_put32(wire, gc);
    x11_put16(wire, width);
    x11_put16(wire, height);
    x11_put_i16(wire, 0);
    x11_put_i16(wire, 0);
    x11_put8(wire, 0u);
    x11_put8(wire, 1u);
    x11_put16(wire, 0u);
    x11_put_bytes(wire, EMBED_NULL, bytes + x11_pad(bytes));
}

void x11_create_colormap(X11Wire *wire, X11Id colormap, X11Id window, X11Id visual)
{
    // alloc None: the colormap has no entry of its own
    if (!x11_request(wire, 78u, 0u, 4ULL))
    {
        return;
    }
    x11_put32(wire, colormap);
    x11_put32(wire, window);
    x11_put32(wire, visual);
}

void x11_free_colormap(X11Wire *wire, X11Id colormap)
{
    x11_free_request(wire, 79u, colormap);
}

void x11_create_cursor(X11Wire *wire, X11Id cursor, X11Id source, X11Id mask_pixmap)
{
    if (!x11_request(wire, 93u, 0u, 8ULL))
    {
        return;
    }
    x11_put32(wire, cursor);
    x11_put32(wire, source);
    x11_put32(wire, mask_pixmap);
    // the fore and the back black, and the hot spot at 0, 0
    for (unsigned int at = 0u; at < 8u; at += 1u)
    {
        x11_put16(wire, 0u);
    }
}

void x11_free_cursor(X11Wire *wire, X11Id cursor)
{
    x11_free_request(wire, 95u, cursor);
}

int x11_query_extension(X11Wire *wire, const char *name, unsigned int *opcode, unsigned int *first_event,
                        unsigned int *first_error)
{
    const unsigned int length = x11_length(name, 0xffffu);
    unsigned char head[32];
    if (!x11_request(wire, 98u, 0u, 2ULL + ((length + 3ULL) / 4ULL)))
    {
        return 0;
    }
    x11_put16(wire, length);
    x11_put16(wire, 0u);
    x11_put_bytes(wire, name, length);
    x11_put_bytes(wire, EMBED_NULL, x11_pad(length));
    if (!x11_reply(wire, wire->sent, head))
    {
        return 0;
    }
    *opcode = head[9];
    *first_event = head[10];
    *first_error = head[11];
    return head[8] != 0u;
}

// ---- the extensions ----

int x11_xi_query_version(X11Wire *wire, unsigned int opcode, unsigned int major, unsigned int minor,
                         unsigned int *major_out, unsigned int *minor_out)
{
    unsigned char head[32];
    if (!x11_request(wire, opcode, 47u, 2ULL))
    {
        return 0;
    }
    x11_put16(wire, major);
    x11_put16(wire, minor);
    if (!x11_reply(wire, wire->sent, head))
    {
        return 0;
    }
    *major_out = (unsigned int)EMBED_CALL(parva_extremitas.rd, EndianCfg, .src = head + 8, .width = MMGR_ENDIAN_16);
    *minor_out = (unsigned int)EMBED_CALL(parva_extremitas.rd, EndianCfg, .src = head + 10, .width = MMGR_ENDIAN_16);
    return *major_out >= 2u;
}

unsigned int x11_randr_monitors(X11Wire *wire, unsigned int opcode, X11Id root, X11Rectangle *monitors,
                                unsigned int max)
{
    // RRGetMonitors of randr.xml, minor 42: the header, the window, and get_active with three bytes of pad
    unsigned char head[32];
    if (!x11_request(wire, opcode, 42u, 3ULL))
    {
        return 0u;
    }
    x11_put32(wire, root);
    x11_put8(wire, 1u);
    x11_put8(wire, 0u);
    x11_put16(wire, 0u);
    if (!x11_reply(wire, wire->sent, head))
    {
        return 0u;
    }
    // The reply's head holds the count of monitors at 12. Each MONITORINFO is 24 bytes, then a word for each of its
    // outputs. The count of outputs is at 6, and the rectangle is at 8 as INT16 x, y and CARD16 width, height
    const unsigned int listed =
        (unsigned int)EMBED_CALL(parva_extremitas.rd, EndianCfg, .src = head + 12, .width = MMGR_ENDIAN_32);
    unsigned int count = 0u;
    for (unsigned int at = 0u; at < listed; at += 1u)
    {
        unsigned char info[24];
        if (x11_reply_take(wire, info, EMBED_SIZEOF(info)) != EMBED_SIZEOF(info))
        {
            break;
        }
        (void)x11_reply_take(
            wire, EMBED_NULL,
            4ULL * (unsigned int)EMBED_CALL(parva_extremitas.rd, EndianCfg, .src = info + 6, .width = MMGR_ENDIAN_16));
        if (count == max)
        {
            continue;
        }
        // an INT16 on the wire comes in as its CARD16, and the cast gives back its sign
        const X11Rectangle monitor = {
            (int)(short)EMBED_CALL(parva_extremitas.rd, EndianCfg, .src = info + 8, .width = MMGR_ENDIAN_16),
            (int)(short)EMBED_CALL(parva_extremitas.rd, EndianCfg, .src = info + 10, .width = MMGR_ENDIAN_16),
            (unsigned int)EMBED_CALL(parva_extremitas.rd, EndianCfg, .src = info + 12, .width = MMGR_ENDIAN_16),
            (unsigned int)EMBED_CALL(parva_extremitas.rd, EndianCfg, .src = info + 14, .width = MMGR_ENDIAN_16)};
        if ((info[4] != 0u) && (count > 0u))
        {
            monitors[count] = monitors[0];
            monitors[0] = monitor;
        }
        else
        {
            monitors[count] = monitor;
        }
        count += 1u;
    }
    x11_reply_done(wire);
    return count;
}

void x11_xi_select_events(X11Wire *wire, unsigned int opcode, X11Id window, unsigned int device, embed_u32 event_mask)
{
    // the header, the window, one mask, and the mask's device, its length and its one word
    if (!x11_request(wire, opcode, 46u, 5ULL))
    {
        return;
    }
    x11_put32(wire, window);
    x11_put16(wire, 1u);
    x11_put16(wire, 0u);
    x11_put16(wire, device);
    x11_put16(wire, 1u);
    x11_put32(wire, event_mask);
}

int x11_xi_raw_axis(const X11Event *event, unsigned int axis, double *value)
{
    // xXIRawEvent of XI2proto.h: 32 bytes, its valuators_len at 22, then the mask, the values and the raw values
    if ((event->code != X11_GENERIC_EVENT) || (event->record_length < 32u))
    {
        return 0;
    }
    const unsigned long long mask_bytes =
        (unsigned long long)EMBED_CALL(parva_extremitas.rd, EndianCfg, .src = event->record + 22,
                                       .width = MMGR_ENDIAN_16) *
        4ULL;
    const unsigned char *const valuator_mask = event->record + 32;
    if (((32ULL + mask_bytes) > event->record_length) || (axis >= (mask_bytes * 8ULL)) ||
        !(valuator_mask[axis / 8u] & (1u << (axis % 8u))))
    {
        return 0;
    }
    unsigned long long bits = 0ULL;
    unsigned long long before = 0ULL;
    for (unsigned long long bit = 0ULL; bit < (mask_bytes * 8ULL); bit += 1ULL)
    {
        const int set = (valuator_mask[bit / 8u] & (1u << (bit % 8u))) != 0;
        bits += set ? 1ULL : 0ULL;
        before += (set && (bit < axis)) ? 1ULL : 0ULL;
    }
    // each FP3232 is an INT32 and a CARD32, 8 bytes, and the raw values follow the `bits` transformed ones
    const unsigned long long at = 32ULL + mask_bytes + (8ULL * (bits + before));
    if ((at + 8ULL) > event->record_length)
    {
        return 0;
    }
    // Explicit cast reads the INT32 of the integral part as its two's complement
    const embed_i32 integral =
        (embed_i32)EMBED_CALL(parva_extremitas.rd, EndianCfg, .src = event->record + at, .width = MMGR_ENDIAN_32);
    const embed_u32 fraction =
        (embed_u32)EMBED_CALL(parva_extremitas.rd, EndianCfg, .src = event->record + at + 4u, .width = MMGR_ENDIAN_32);
    *value = (double)integral + ((double)fraction / (1 << 16) / (1 << 16));
    return 1;
}

void x11_shape_cleared(X11Wire *wire, unsigned int opcode, X11Id window, unsigned int kind)
{
    if (!x11_request(wire, opcode, 1u, 4ULL))
    {
        return;
    }
    x11_put8(wire, X11_SHAPE_SET);
    x11_put8(wire, kind);
    x11_put8(wire, X11_SHAPE_UNSORTED);
    x11_put8(wire, 0u);
    x11_put32(wire, window);
    x11_put_i16(wire, 0);
    x11_put_i16(wire, 0);
}

// The rectangles of a request, a RECTANGLE each: x and y an INT16, the width and the height a CARD16
static void x11_put_rectangles(X11Wire *wire, const X11Rectangle *rectangles, unsigned int count)
{
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        x11_put_i16(wire, rectangles[at].x);
        x11_put_i16(wire, rectangles[at].y);
        x11_put16(wire, rectangles[at].width);
        x11_put16(wire, rectangles[at].height);
    }
}

void x11_shape_rectangles(X11Wire *wire, unsigned int opcode, X11Id window, unsigned int kind, unsigned int ordering,
                          const X11Rectangle *rectangles, unsigned int count)
{
    // the request is 16 bytes and 8 for each rectangle: its length 4+2n words (shape.xml)
    if (!x11_request(wire, opcode, 1u, 4ULL + (2ULL * count)))
    {
        return;
    }
    x11_put8(wire, X11_SHAPE_SET);
    x11_put8(wire, kind);
    x11_put8(wire, ordering);
    x11_put8(wire, 0u);
    x11_put32(wire, window);
    x11_put_i16(wire, 0);
    x11_put_i16(wire, 0);
    x11_put_rectangles(wire, rectangles, count);
}

void x11_shape_removed(X11Wire *wire, unsigned int opcode, X11Id window, unsigned int kind)
{
    // ShapeMask: 20 bytes, its length 5 words, and a source of None, which is 0 (shape.xml)
    if (!x11_request(wire, opcode, 2u, 5ULL))
    {
        return;
    }
    x11_put8(wire, X11_SHAPE_SET);
    x11_put8(wire, kind);
    x11_put16(wire, 0u);
    x11_put32(wire, window);
    x11_put_i16(wire, 0);
    x11_put_i16(wire, 0);
    x11_put32(wire, X11_NONE);
}

// ChangeGC of the one value of `gc` that the bit `value_mask` names
static void x11_change_gc_one(X11Wire *wire, X11Id gc, embed_u32 value_mask, embed_u32 value)
{
    // ChangeGC: opcode 56, its length 3+n words with one value (x11protocol.xml)
    if (!x11_request(wire, 56u, 0u, 4ULL))
    {
        return;
    }
    x11_put32(wire, gc);
    x11_put32(wire, value_mask);
    x11_put32(wire, value);
}

void x11_change_gc_foreground(X11Wire *wire, X11Id gc, embed_u32 pixel)
{
    x11_change_gc_one(wire, gc, X11_GC_FOREGROUND, pixel);
}

void x11_change_gc_function(X11Wire *wire, X11Id gc, unsigned int function)
{
    x11_change_gc_one(wire, gc, X11_GC_FUNCTION, function);
}

void x11_change_gc_graphics_exposures(X11Wire *wire, X11Id gc, unsigned int exposures)
{
    // a BOOL of the list of values goes as a word of its own (xproto.xml, ChangeGC's value_list)
    x11_change_gc_one(wire, gc, X11_GC_GRAPHICS_EXPOSURES, (exposures != 0u) ? 1u : 0u);
}

void x11_copy_area(X11Wire *wire, const X11AreaCfg *cfg)
{
    // CopyArea: opcode 62, its length 7 words (xproto.xml)
    if (!x11_request(wire, 62u, 0u, 7ULL))
    {
        return;
    }
    x11_put32(wire, cfg->src);
    x11_put32(wire, cfg->dst);
    x11_put32(wire, cfg->gc);
    x11_put_i16(wire, cfg->src_x);
    x11_put_i16(wire, cfg->src_y);
    x11_put_i16(wire, cfg->dst_x);
    x11_put_i16(wire, cfg->dst_y);
    x11_put16(wire, cfg->width);
    x11_put16(wire, cfg->height);
}

void x11_poly_fill_rectangle(X11Wire *wire, X11Id drawable, X11Id gc, const X11Rectangle *rectangles,
                             unsigned int count)
{
    // PolyFillRectangle: opcode 70, its length 3+2n words (x11protocol.xml)
    if ((count == 0u) || !x11_request(wire, 70u, 0u, 3ULL + (2ULL * count)))
    {
        return;
    }
    x11_put32(wire, drawable);
    x11_put32(wire, gc);
    x11_put_rectangles(wire, rectangles, count);
}

// ---- the keyboard, as KeyBind.c translates it ----

// the keysyms that KeyBind.c names
#define X11_XK_SPACE 0x0020u
#define X11_XK_SSHARP 0x00dfu
#define X11_XK_BACKSPACE 0xff08u
#define X11_XK_CLEAR 0xff0bu
#define X11_XK_RETURN 0xff0du
#define X11_XK_ESCAPE 0xff1bu
#define X11_XK_MODE_SWITCH 0xff7eu
#define X11_XK_NUM_LOCK 0xff7fu
#define X11_XK_KP_SPACE 0xff80u
#define X11_XK_KP_TAB 0xff89u
#define X11_XK_KP_ENTER 0xff8du
#define X11_XK_KP_MULTIPLY 0xffaau
#define X11_XK_KP_9 0xffb9u
#define X11_XK_KP_EQUAL 0xffbdu
#define X11_XK_CAPS_LOCK 0xffe5u
#define X11_XK_SHIFT_LOCK 0xffe6u
#define X11_XK_ISO_LOCK 0xfe01u
#define X11_XK_DELETE 0xffffu
#define X11_XK_VOID_SYMBOL 0xffffffu

// the delta of `code` in `ranges` of `count`, 0 where no range holds it
static embed_i32 x11_case_delta(const X11CaseRange *ranges, unsigned int count, embed_u32 code)
{
    unsigned int low = 0u;
    unsigned int high = count;
    while (low < high)
    {
        const unsigned int middle = low + ((high - low) / 2u);
        if (ranges[middle].last < code)
        {
            low = middle + 1u;
        }
        else
        {
            high = middle;
        }
    }
    if ((low < count) && (ranges[low].first <= code) && (((code - ranges[low].first) % ranges[low].step) == 0u))
    {
        return ranges[low].delta;
    }
    return 0;
}

// The lower and the upper case of the code point `code`, as UCSConvertCase gives them, from the simple mappings of
// Unicode that x11_case_tables.h holds
static void x11_ucs_case(embed_u32 code, embed_u32 *lower, embed_u32 *upper)
{
    // Explicit cast adds a delta that keeps a code point inside the range of Unicode
    *lower = (embed_u32)((embed_i32)code + x11_case_delta(X11_CASE_LOWER, X11_CASE_LOWER_COUNT, code));
    *upper = (embed_u32)((embed_i32)code + x11_case_delta(X11_CASE_UPPER, X11_CASE_UPPER_COUNT, code));
}

// the code point of the legacy keysym `keysym`, from the exact mappings of keysymdef.h: 1, or 0 where it has none
static int x11_legacy_point(embed_u32 keysym, embed_u32 *point)
{
    unsigned int low = 0u;
    unsigned int high = X11_KEYSYM_POINT_COUNT;
    while (low < high)
    {
        const unsigned int middle = low + ((high - low) / 2u);
        if (X11_KEYSYM_POINT[middle].keysym < keysym)
        {
            low = middle + 1u;
        }
        else
        {
            high = middle;
        }
    }
    if ((low < X11_KEYSYM_POINT_COUNT) && (X11_KEYSYM_POINT[low].keysym == keysym))
    {
        *point = X11_KEYSYM_POINT[low].point;
        return 1;
    }
    return 0;
}

// The keysym of the code point `point`: the code point itself in Latin-1, else the legacy keysym that maps to it, else
// the Unicode keysym. XConvertCase gives a legacy keysym for a legacy one, and the way back keeps that
static embed_u32 x11_point_keysym(embed_u32 point)
{
    if (point < 0x100u)
    {
        return point;
    }
    unsigned int low = 0u;
    unsigned int high = X11_POINT_KEYSYM_COUNT;
    while (low < high)
    {
        const unsigned int middle = low + ((high - low) / 2u);
        if (X11_POINT_KEYSYM[middle].point < point)
        {
            low = middle + 1u;
        }
        else
        {
            high = middle;
        }
    }
    if ((low < X11_POINT_KEYSYM_COUNT) && (X11_POINT_KEYSYM[low].point == point))
    {
        return X11_POINT_KEYSYM[low].keysym;
    }
    return 0x01000000u | point;
}

void x11_keysym_case(embed_u32 keysym, embed_u32 *lower, embed_u32 *upper)
{
    *lower = keysym;
    *upper = keysym;
    if (keysym == X11_XK_SSHARP)
    {
        // Unicode gives sharp s no simple uppercase, and XConvertCase gives it U+1E9E
        *upper = 0x1001e9eu;
        return;
    }
    if ((keysym & 0xff000000u) == 0x01000000u)
    {
        x11_ucs_case(keysym & 0x00ffffffu, lower, upper);
        // the mask of a Unicode keysym only past Latin-1, as XConvertCase sets it
        *upper |= (*upper >= 0x100u) ? 0x01000000u : 0u;
        *lower |= (*lower >= 0x100u) ? 0x01000000u : 0u;
        return;
    }
    // a keysym of Latin-1 is its own code point, and a legacy keysym maps to one through keysymdef.h
    embed_u32 point = keysym;
    if ((keysym >= 0x100u) && !x11_legacy_point(keysym, &point))
    {
        return;
    }
    embed_u32 lower_point = point;
    embed_u32 upper_point = point;
    x11_ucs_case(point, &lower_point, &upper_point);
    // a case that changes nothing keeps the keysym, and a changed one goes back to the keysym of its code point
    *lower = (lower_point == point) ? keysym : x11_point_keysym(lower_point);
    *upper = (upper_point == point) ? keysym : x11_point_keysym(upper_point);
}

// The keysym of the column `column` of the keysyms `syms` of a keycode, `per` of them, as KeyCodetoKeySym gives it
static embed_u32 x11_column(const embed_u32 *syms, unsigned int per, int column)
{
    if ((column < 0) || (((unsigned int)column >= per) && (column > 3)))
    {
        return X11_NO_SYMBOL;
    }
    if (column < 4)
    {
        if (column > 1)
        {
            while ((per > 2u) && (syms[per - 1u] == X11_NO_SYMBOL))
            {
                per -= 1u;
            }
            if (per < 3u)
            {
                column -= 2;
            }
        }
        // Explicit cast reads a column of 0 to 3
        const unsigned int odd = (unsigned int)column | 1u;
        if ((per <= odd) || (syms[odd] == X11_NO_SYMBOL))
        {
            embed_u32 lower = 0u;
            embed_u32 upper = 0u;
            x11_keysym_case(syms[(unsigned int)column & ~1u], &lower, &upper);
            if (!(column & 1))
            {
                return lower;
            }
            return (upper == lower) ? X11_NO_SYMBOL : upper;
        }
    }
    // Explicit cast reads a column that the keycode has
    return syms[(unsigned int)column];
}

// the keysyms of `keycode`, or EMBED_NULL where the server has no such keycode
static const embed_u32 *x11_keycode_syms(const X11Wire *wire, unsigned int keycode)
{
    if ((keycode < wire->min_keycode) || (keycode > wire->max_keycode))
    {
        return EMBED_NULL;
    }
    return wire->keysyms + ((unsigned long long)(keycode - wire->min_keycode) * wire->keysyms_per);
}

// The map of the keys and of the modifiers read from the server, as _XKeyInitialize and InitModMap read them. Also the
// meanings of Lock and of the modifiers of Mode_switch and Num_Lock, as ResetModMap finds them. Returns 1, or 0
static int x11_keys_loaded(X11Wire *wire)
{
    if (wire->keys_loaded)
    {
        return 1;
    }
    const unsigned int count = wire->max_keycode - wire->min_keycode + 1u;
    unsigned char head[32];
    if ((wire->max_keycode < wire->min_keycode) || (count > X11_KEYCODES) || !x11_request(wire, 101u, 0u, 2ULL))
    {
        return 0;
    }
    x11_put8(wire, wire->min_keycode);
    x11_put8(wire, count);
    x11_put16(wire, 0u);
    if (!x11_reply(wire, wire->sent, head))
    {
        return 0;
    }
    wire->keysyms_per = head[1];
    const unsigned long long words = (unsigned long long)wire->keysyms_per * count;
    unsigned char word[4];
    for (unsigned long long at = 0ULL; at < words; at += 1ULL)
    {
        if (x11_reply_take(wire, word, 4ULL) != 4ULL)
        {
            return 0;
        }
        wire->keysyms[at] = (embed_u32)EMBED_CALL(parva_extremitas.rd, EndianCfg, .src = word, .width = MMGR_ENDIAN_32);
    }
    x11_reply_done(wire);
    // the modifier map: 8 rows of `per_modifier` keycodes, Shift, Lock, Control, then Mod1 to Mod5
    if (!x11_request(wire, 119u, 0u, 1ULL) || !x11_reply(wire, wire->sent, head))
    {
        return 0;
    }
    const unsigned int per_modifier = head[1];
    unsigned char map[8u * 255u];
    if (x11_reply_take(wire, map, 8ULL * per_modifier) != (8ULL * per_modifier))
    {
        return 0;
    }
    x11_reply_done(wire);
    // Lock is Caps_Lock where a key of its row has Caps_Lock or ISO_Lock, else Shift_Lock where one has that
    wire->lock_meaning = X11_NO_SYMBOL;
    for (unsigned int at = per_modifier; at < (2u * per_modifier); at += 1u)
    {
        const embed_u32 *const syms = x11_keycode_syms(wire, map[at]);
        for (unsigned int column = 0u; (syms != EMBED_NULL) && (column < wire->keysyms_per); column += 1u)
        {
            // Explicit cast reads a column below the keysyms of a keycode
            const embed_u32 sym = x11_column(syms, wire->keysyms_per, (int)column);
            if ((sym == X11_XK_CAPS_LOCK) || (sym == X11_XK_ISO_LOCK))
            {
                wire->lock_meaning = X11_XK_CAPS_LOCK;
                break;
            }
            if (sym == X11_XK_SHIFT_LOCK)
            {
                wire->lock_meaning = X11_XK_SHIFT_LOCK;
            }
        }
    }
    // the bits of the rows of Mod1 to Mod5 that hold Mode_switch and Num_Lock
    wire->mode_switch = 0u;
    wire->num_lock = 0u;
    for (unsigned int at = 3u * per_modifier; at < (8u * per_modifier); at += 1u)
    {
        const embed_u32 *const syms = x11_keycode_syms(wire, map[at]);
        for (unsigned int column = 0u; (syms != EMBED_NULL) && (column < wire->keysyms_per); column += 1u)
        {
            // Explicit cast reads a column below the keysyms of a keycode
            const embed_u32 sym = x11_column(syms, wire->keysyms_per, (int)column);
            wire->mode_switch |= (sym == X11_XK_MODE_SWITCH) ? (1u << (at / per_modifier)) : 0u;
            wire->num_lock |= (sym == X11_XK_NUM_LOCK) ? (1u << (at / per_modifier)) : 0u;
        }
    }
    wire->keys_loaded = 1;
    return 1;
}

// whether a keysym is one of the keypad's, as IsKeypadKey and IsPrivateKeypadKey of Xutil.h find it
EMBED_INLINE int x11_keypad(embed_u32 sym)
{
    return ((sym >= X11_XK_KP_SPACE) && (sym <= X11_XK_KP_EQUAL)) || ((sym >= 0x11000000u) && (sym <= 0x1100ffffu));
}

// The keysym of `keycode` with the modifiers `state`, as _XTranslateKey picks it
static embed_u32 x11_key_translated(const X11Wire *wire, unsigned int keycode, unsigned int state)
{
    const embed_u32 *syms = x11_keycode_syms(wire, keycode);
    if ((syms == EMBED_NULL) || (wire->keysyms_per == 0u))
    {
        return X11_NO_SYMBOL;
    }
    unsigned int per = wire->keysyms_per;
    while ((per > 2u) && (syms[per - 1u] == X11_NO_SYMBOL))
    {
        per -= 1u;
    }
    if ((per > 2u) && (state & wire->mode_switch))
    {
        syms += 2;
        per -= 2u;
    }
    embed_u32 lower = 0u;
    embed_u32 upper = 0u;
    embed_u32 sym = X11_NO_SYMBOL;
    if ((state & wire->num_lock) && (per > 1u) && x11_keypad(syms[1]))
    {
        sym = ((state & X11_SHIFT_MASK) || ((state & X11_LOCK_MASK) && (wire->lock_meaning == X11_XK_SHIFT_LOCK)))
                  ? syms[0]
                  : syms[1];
    }
    else if (!(state & X11_SHIFT_MASK) && (!(state & X11_LOCK_MASK) || (wire->lock_meaning == X11_NO_SYMBOL)))
    {
        if ((per == 1u) || (syms[1] == X11_NO_SYMBOL))
        {
            x11_keysym_case(syms[0], &sym, &upper);
        }
        else
        {
            sym = syms[0];
        }
    }
    else if (!(state & X11_LOCK_MASK) || (wire->lock_meaning != X11_XK_CAPS_LOCK))
    {
        if ((per == 1u) || (syms[1] == X11_NO_SYMBOL))
        {
            x11_keysym_case(syms[0], &lower, &upper);
        }
        else
        {
            upper = syms[1];
        }
        sym = upper;
    }
    else
    {
        embed_u32 chosen = ((per == 1u) || (syms[1] == X11_NO_SYMBOL)) ? syms[0] : syms[1];
        x11_keysym_case(chosen, &lower, &upper);
        if (!(state & X11_SHIFT_MASK) && (chosen != syms[0]) && ((chosen != upper) || (lower == upper)))
        {
            x11_keysym_case(syms[0], &lower, &upper);
        }
        sym = upper;
    }
    return (sym == X11_XK_VOID_SYMBOL) ? X11_NO_SYMBOL : sym;
}

unsigned int x11_key_lookup(X11Wire *wire, unsigned int keycode, unsigned int state, embed_u32 *keysym, char *text,
                            unsigned int capacity)
{
    *keysym = x11_keys_loaded(wire) ? x11_key_translated(wire, keycode, state) : X11_NO_SYMBOL;
    const embed_u32 sym = *keysym;
    // the text of the keysym in Latin-1, as _XTranslateKeySym writes it with no keysym rebound
    const embed_u32 high = sym >> 8u;
    if ((sym == X11_NO_SYMBOL) || (capacity == 0u) ||
        !((high == 0u) ||
          ((high == 0xffu) && (((sym >= X11_XK_BACKSPACE) && (sym <= X11_XK_CLEAR)) || (sym == X11_XK_RETURN) ||
                               (sym == X11_XK_ESCAPE) || (sym == X11_XK_KP_SPACE) || (sym == X11_XK_KP_TAB) ||
                               (sym == X11_XK_KP_ENTER) || ((sym >= X11_XK_KP_MULTIPLY) && (sym <= X11_XK_KP_9)) ||
                               (sym == X11_XK_KP_EQUAL) || (sym == X11_XK_DELETE)))))
    {
        return 0u;
    }
    // Explicit cast keeps the low 7 bits of a keysym of the 0xff page, or the byte of one of Latin-1
    unsigned char one = (sym == X11_XK_KP_SPACE) ? (X11_XK_SPACE & 0x7fu)
                        : (high == 0xffu)        ? (unsigned char)(sym & 0x7fu)
                                                 : (unsigned char)(sym & 0xffu);
    if (state & X11_CONTROL_MASK)
    {
        // the control key only where it means something, as _XTranslateKeySym applies it
        if (((one >= '@') && (one < 0x7fu)) || (one == ' '))
        {
            one &= 0x1fu;
        }
        else if (one == '2')
        {
            one = 0u;
        }
        else if ((one >= '3') && (one <= '7'))
        {
            // Explicit cast moves '3' to '7' onto ESC to US
            one = (unsigned char)(one - ('3' - 0x1bu));
        }
        else if (one == '8')
        {
            one = 0x7fu;
        }
        else if (one == '/')
        {
            one = '_' & 0x1fu;
        }
    }
    // Explicit cast writes the byte of the text
    text[0] = (char)one;
    return 1u;
}

#endif
