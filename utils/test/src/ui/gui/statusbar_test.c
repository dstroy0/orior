// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// statusbar_test.c: the status bar's check. The memory reading goes in megabytes, and the cursor goes as line and
// column from one. The selection goes as lines or characters, and the indentation as tabs or spaces. The bar shows the
// file's crumbs at its left, the editor's line at its right and the lock at the end. Where no file is open, its left
// is bare, and a plugin's badge shows before the memory reading.
//
// The notice comes after the crumbs with Silence beside it, a failure's in the fail color. A notice that is too long
// stops within half the window. Do Not Disturb shows in the signal on the right. A press on each item finds the item
// that the bar draws there. An item of the host's kind shows the text that the program writes for it. A bar with no
// items shows none at its right
#include "../../../../../includes/window/base.h"
#include "../../../../../includes/window/block.h"
#include "../../../../../ui/gui/src/crumbs.h"
#include "../../../../../ui/gui/src/statusbar.h"
#include "../../../../../ui/gui/src/thread.h"
#include "../../../../../ui/gui/src/window.h"
#include "../cli/cli_check.h"

// the number of the item that the host's text was last asked for
static unsigned int s_host_item_asked = GUI_STATUS_ITEMS;

// the host's text for an item of the host's kind, as a program writes it
static void host_text(const GuiStatusbarCfg *args)
{
    s_host_item_asked = args->item;
    (void)cellul.copy(&(CatenaFinitaCfg){.dst = args->text, .src = "Frame 12", .cap = args->size});
}

// whether any pixel of `rect` is not `background_fill`
static int painted(const Raster *raster, Rect rect, Color background_fill)
{
    for (int y = rect.y; y < rect.y + rect.height; y += 1)
    {
        for (int x = rect.x; x < rect.x + rect.width; x += 1)
        {
            if (raster->pixels[((unsigned int)y * raster->width) + (unsigned int)x] != background_fill)
            {
                return 1;
            }
        }
    }
    return 0;
}

// whether every pixel of `rect` is the pane alone, as `base`, the frame's base drawn by itself, positioned it
static int bare(const Raster *raster, Rect rect, const Raster *base)
{
    for (int y = rect.y; y < rect.y + rect.height; y += 1)
    {
        for (int x = rect.x; x < rect.x + rect.width; x += 1)
        {
            if (raster->pixels[((unsigned int)y * raster->width) + (unsigned int)x] !=
                base->pixels[((unsigned int)y * base->width) + (unsigned int)x])
            {
                return 0;
            }
        }
    }
    return 1;
}

// whether any pixel of `rect` is `color`
static int colored(const Raster *raster, Rect rect, Color color)
{
    for (int y = rect.y; y < rect.y + rect.height; y += 1)
    {
        for (int x = rect.x; x < rect.x + rect.width; x += 1)
        {
            if (raster->pixels[((unsigned int)y * raster->width) + (unsigned int)x] == color)
            {
                return 1;
            }
        }
    }
    return 0;
}

static int same(const char *text, const char *required)
{
    return cellul.eq(&(CatenaFinitaCfg){.src = text, .other = required, .cap = 64ULL});
}

int program_main(int word_count, char **words)
{
    (void)word_count;
    (void)words;
    (void)pool_made(POOL_BYTES);
    cli_check(EMBED_CALL(window_block_size.init, BlockSizeCfg, .pages = gui_block_pages(),
                         .width = CLI_CHECK_MONITOR_WIDTH, .height = CLI_CHECK_MONITOR_HEIGHT),
              "the block is reserved for the monitor");
    char error_text[1024];
    VerbaLinea why = {error_text, sizeof(error_text), 0ULL};
    Glyphs glyphs;
    if (!EMBED_CALL(window_glyphs.init, GlyphsCfg, .glyphs = &glyphs, .faces = gui_glyph_faces(), .err_msg = &why))
    {
        mmgr_line_finish(&why);
        cli_check(0, error_text);
        return cli_on_check();
    }
    Icons icons;
    EMBED_CALL(window_icons.init, IconsCfg, .icons = &icons);
    const Palette *const palette = EMBED_CALL(palette_scheme.palette, PaletteCfg, .scheme = SCHEME_DARK);
    char text[64];
    EMBED_CALL(gui_statusbar_bytes.status_memory_text, GuiStatusbarBytesCfg, .bytes = 12897484ULL, .text = text,
               .size = sizeof(text));
    cli_check(same(text, "12.3 MB"), "a reading under a hundred megabytes is written to a tenth");
    EMBED_CALL(gui_statusbar_bytes.status_memory_text, GuiStatusbarBytesCfg, .bytes = 157286400ULL, .text = text,
               .size = sizeof(text));
    cli_check(same(text, "150 MB"), "a reading past a hundred is written whole");
    GuiStatus status;
    memor.set(&(MemoriaCfg){.dst = &status, .val = 0, .bytes = sizeof(status)});
    // the check's bar holds tab's items
    status.items = gui_status_items;
    status.items_count = gui_status_items_count;
    status.path = "ui/gui/src/interface.c";
    EMBED_CALL(cli_crumbs.read, CliCrumbsCfg, .key = NULL, .path = status.path, .line = 0ULL);
    status.has_cursor = 1;
    status.line = 11ULL;
    status.col = 2ULL;
    status.anchor_line = 11ULL;
    status.anchor_col = 2ULL;
    status.indent_tabs = -1;
    EMBED_CALL(gui_statusbar.status_cursor_text, GuiStatusbarCfg, .status = &status, .text = text,
               .size = sizeof(text));
    cli_check(same(text, "12:3"), "the cursor is written as its line and column from one");
    EMBED_CALL(gui_statusbar.status_selection_text, GuiStatusbarCfg, .status = &status, .text = text,
               .size = sizeof(text));
    cli_check(same(text, ""), "no selection is written as nothing");
    status.anchor_col = 7ULL;
    EMBED_CALL(gui_statusbar.status_selection_text, GuiStatusbarCfg, .status = &status, .text = text,
               .size = sizeof(text));
    cli_check(same(text, "5 selected"), "a selection within a line is written as its characters");
    status.anchor_line = 9ULL;
    EMBED_CALL(gui_statusbar.status_selection_text, GuiStatusbarCfg, .status = &status, .text = text,
               .size = sizeof(text));
    cli_check(same(text, "3 lines selected"), "a selection across lines is written as its lines");
    EMBED_CALL(gui_statusbar.status_indent_text, GuiStatusbarCfg, .status = &status, .text = text,
               .size = sizeof(text));
    cli_check(same(text, "4 spaces"), "an indentation nothing set is four spaces");
    status.indent_tabs = 1;
    status.indent_size = 4u;
    EMBED_CALL(gui_statusbar.status_indent_text, GuiStatusbarCfg, .status = &status, .text = text,
               .size = sizeof(text));
    cli_check(same(text, "Tab 4"), "an indentation of tabs is written as a tab and its step");
    status.indent_tabs = 0;
    status.indent_size = 2u;
    EMBED_CALL(gui_statusbar.status_indent_text, GuiStatusbarCfg, .status = &status, .text = text,
               .size = sizeof(text));
    cli_check(same(text, "2 spaces"), "an indentation of spaces is written as its step");

    WindowFrame frame = {0};
    EMBED_CALL(frame_scale.layout, FrameScaleCfg, .frame = &frame, .width = 900u, .height = 300u, .scale = 100);
    Raster raster;
    Raster bare_base;
    Base base;
    cli_check(EMBED_CALL(block_raster.init, BlockRasterCfg, .raster = &raster, .width = 900u, .height = 300u) &&
                  EMBED_CALL(block_raster.init, BlockRasterCfg, .raster = &bare_base, .part = BLOCK_FRAMES,
                             .segment = 1u, .width = 900u, .height = 300u) &&
                  EMBED_CALL(base_width.init, BaseWidthCfg, .base = &base, .width = 900u, .height = 300u),
              "a raster for the bar, one for the base alone and the base are made");
    (void)EMBED_CALL(base_frame.layout, BaseFrameCfg, .base = &base, .frame = &frame, .palette = palette,
                     .controls_steady = 0);
    EMBED_CALL(base_raster.draw, BaseRasterCfg, .base_read = &base, .raster = &bare_base, .background_fill = NULL,
               .color = palette->background_fill);
    EMBED_CALL(base_raster.draw, BaseRasterCfg, .base_read = &base, .raster = &raster, .background_fill = NULL,
               .color = palette->background_fill);
    status.memory = 157286400ULL;
    status.anchor_line = 11ULL;
    status.anchor_col = 2ULL;
    EMBED_CALL(gui_statusbar_status.draw, GuiStatusbarStatusCfg, .raster = &raster, .glyphs = &glyphs, .icons = &icons,
               .palette = palette, .frame = &frame, .status = &status);
    const Color tint = raster.pixels[((unsigned int)(frame.status.y + 2) * 900u) + 30u];
    cli_check(tint != palette->background_fill, "the bar is tinted over the ground");
    cli_check(painted(&raster, (Rect){frame.side_menu.width + 16, frame.status.y + 6, 120, 16}, tint),
              "the file's crumbs are drawn at the bar's left");
    cli_check(painted(&raster, (Rect){900 - 16 - 16 - 14, frame.status.y + 6, 14, 16}, tint),
              "the lock is drawn at the bar's right end");
    cli_check(painted(&raster, (Rect){900 - 16 - 16 - 14 - 18 - 60, frame.status.y + 6, 60, 16}, tint),
              "the indentation is drawn before the lock");
    cli_check(bare(&raster, (Rect){400, frame.status.y + 3, 100, STATUS_HEIGHT - 6}, &bare_base),
              "the bar's middle is bare");

    // while the claim holds and the bar comes back, the crumbs are at the bar's left with no side_menu's capacity
    // before them
    AutohideNumbers numbers = frame.claim;
    numbers.claim = FIXED_ONE;
    numbers.reveal_bottom = FIXED_ONE;
    numbers.lag_bottom = FIXED_ONE;
    numbers.inset_bottom = FIXED_ONE;
    WindowFrame autohidden = frame;
    EMBED_CALL(window_frame.claim, FrameCfg, .frame = &autohidden, .numbers = &numbers);
    (void)EMBED_CALL(base_frame.layout, BaseFrameCfg, .base = &base, .frame = &autohidden, .palette = palette,
                     .controls_steady = 0);
    EMBED_CALL(base_raster.draw, BaseRasterCfg, .base_read = &base, .raster = &bare_base, .background_fill = NULL,
               .color = palette->background_fill);
    EMBED_CALL(base_raster.draw, BaseRasterCfg, .base_read = &base, .raster = &raster, .background_fill = NULL,
               .color = palette->background_fill);
    EMBED_CALL(gui_statusbar_status.draw, GuiStatusbarStatusCfg, .raster = &raster, .glyphs = &glyphs, .icons = &icons,
               .palette = palette, .frame = &autohidden, .status = &status);
    cli_check(!bare(&raster, (Rect){autohidden.status.x + 8, autohidden.status.y + 6, 160, 16}, &bare_base),
              "the crumbs are at the bar's left while the claim holds");
    (void)EMBED_CALL(base_frame.layout, BaseFrameCfg, .base = &base, .frame = &frame, .palette = palette,
                     .controls_steady = 0);
    EMBED_CALL(base_raster.draw, BaseRasterCfg, .base_read = &base, .raster = &bare_base, .background_fill = NULL,
               .color = palette->background_fill);

    EMBED_CALL(base_raster.draw, BaseRasterCfg, .base_read = &base, .raster = &raster, .background_fill = NULL,
               .color = palette->background_fill);
    status.path = "";
    EMBED_CALL(cli_crumbs.read, CliCrumbsCfg, .key = NULL, .path = status.path, .line = 0ULL);
    status.has_cursor = 0;
    EMBED_CALL(gui_statusbar_status.draw, GuiStatusbarStatusCfg, .raster = &raster, .glyphs = &glyphs, .icons = &icons,
               .palette = palette, .frame = &frame, .status = &status);
    cli_check(bare(&raster, (Rect){frame.side_menu.width + 16, frame.status.y + 6, 120, 16}, &bare_base),
              "with no file open the left is bare");
    cli_check(painted(&raster, (Rect){900 - 16 - 30, frame.status.y + 6, 30, 16}, tint),
              "the memory reading ends at the bar's right padding");
    cli_check(bare(&raster, (Rect){900 - 16 - 16 - 14 - 18 - 200, frame.status.y + 6, 180, 16}, &bare_base),
              "and the editor's line is away");
    status.badge = "SonarQube: Analyzing 3 files";
    EMBED_CALL(base_raster.draw, BaseRasterCfg, .base_read = &base, .raster = &raster, .background_fill = NULL,
               .color = palette->background_fill);
    EMBED_CALL(gui_statusbar_status.draw, GuiStatusbarStatusCfg, .raster = &raster, .glyphs = &glyphs, .icons = &icons,
               .palette = palette, .frame = &frame, .status = &status);
    cli_check(!bare(&raster, (Rect){900 - 16 - 16 - 14 - 18 - 200, frame.status.y + 6, 180, 16}, &bare_base),
              "a plugin's badge is drawn before the memory reading");
    status.badge = NULL;

    // a notice a gap after the crumbs and Silence beside it, a press on each found where the bar draws it
    status.path = "ui/gui/src/interface.c";
    EMBED_CALL(cli_crumbs.read, CliCrumbsCfg, .key = NULL, .path = status.path, .line = 0ULL);
    status.notice = "Formatted 3 places.";
    GuiStatusPlaces places;
    EMBED_CALL(base_raster.draw, BaseRasterCfg, .base_read = &base, .raster = &raster, .background_fill = NULL,
               .color = palette->background_fill);
    EMBED_CALL(gui_statusbar_status.draw, GuiStatusbarStatusCfg, .raster = &raster, .glyphs = &glyphs, .icons = &icons,
               .palette = palette, .frame = &frame, .status = &status, .places = &places);
    cli_check((places.notice.width > 0) && (places.notice.x > frame.side_menu.width + 16 + 120),
              "the notice is after the crumbs");
    cli_check(painted(&raster, places.notice, tint), "the notice is drawn");
    cli_check((places.silence.width > 0) && (places.silence.x > places.notice.x + places.notice.width),
              "Silence is after the notice");
    cli_check(painted(&raster, places.silence, tint), "Silence is drawn");
    cli_check(!colored(&raster, places.notice, palette->fail),
              "a notice that is no failure's is not in the fail color");
    const int middle_y = frame.status.y + (frame.status.height / 2);
    cli_check(EMBED_CALL(gui_statusbar_x.hit, GuiStatusbarXCfg, .status = &status, .glyphs = &glyphs, .icons = &icons,
                         .frame = &frame, .x = places.notice.x + 4, .y = middle_y) == CLI_HIT_STATUS_NOTICE,
              "a press on the notice is the notice's");
    cli_check(EMBED_CALL(gui_statusbar_x.hit, GuiStatusbarXCfg, .status = &status, .glyphs = &glyphs, .icons = &icons,
                         .frame = &frame, .x = places.silence.x + 4, .y = middle_y) == CLI_HIT_STATUS_SILENCE,
              "a press on Silence is Silence's");
    cli_check(EMBED_CALL(gui_statusbar_x.hit, GuiStatusbarXCfg, .status = &status, .glyphs = &glyphs, .icons = &icons,
                         .frame = &frame, .x = frame.side_menu.width + 20, .y = middle_y) == CLI_HIT_NONE,
              "a press on the crumbs is none of these");
    // a failure's notice in the fail color
    status.notice_failed = 1;
    EMBED_CALL(base_raster.draw, BaseRasterCfg, .base_read = &base, .raster = &raster, .background_fill = NULL,
               .color = palette->background_fill);
    EMBED_CALL(gui_statusbar_status.draw, GuiStatusbarStatusCfg, .raster = &raster, .glyphs = &glyphs, .icons = &icons,
               .palette = palette, .frame = &frame, .status = &status, .places = &places);
    cli_check(colored(&raster, places.notice, palette->fail), "a failure's notice is in the fail color");
    status.notice_failed = 0;
    // a notice longer than half the window cut short within it
    char longest[400];
    memor.set(&(MemoriaCfg){.dst = longest, .val = 'w', .bytes = sizeof(longest) - 1u});
    longest[sizeof(longest) - 1u] = '\0';
    status.notice = longest;
    EMBED_CALL(gui_statusbar_status.draw, GuiStatusbarStatusCfg, .raster = NULL, .glyphs = &glyphs, .icons = &icons,
               .palette = palette, .frame = &frame, .status = &status, .places = &places);
    cli_check((places.notice.width > 100) && (places.notice.width <= 450),
              "a notice past half the window is cut short within it");
    cli_check(places.silence.x + places.silence.width <= 900, "Silence still is inside the bar");
    status.notice = "";
    // Do Not Disturb with how many wait, in the signal, on the right
    status.focus = 1;
    status.focus_waiting = 2u;
    EMBED_CALL(base_raster.draw, BaseRasterCfg, .base_read = &base, .raster = &raster, .background_fill = NULL,
               .color = palette->background_fill);
    EMBED_CALL(gui_statusbar_status.draw, GuiStatusbarStatusCfg, .raster = &raster, .glyphs = &glyphs, .icons = &icons,
               .palette = palette, .frame = &frame, .status = &status, .places = &places);
    cli_check((places.focus.width > 0) && (places.focus.x > 450), "Do Not Disturb is on the right");
    cli_check(colored(&raster, places.focus, palette->signal), "Do Not Disturb is in the signal");
    cli_check(EMBED_CALL(gui_statusbar_x.hit, GuiStatusbarXCfg, .status = &status, .glyphs = &glyphs, .icons = &icons,
                         .frame = &frame, .x = places.focus.x + 4, .y = middle_y) == CLI_HIT_STATUS_FOCUS,
              "a press on Do Not Disturb is Do Not Disturb's");
    cli_check(places.notice.width == 0, "with no notice none is");
    // an item of the host's kind at the right end, its text the program's
    static const GuiStatusItem s_host_items[] = {{"frame", GUI_STATUS_ITEM_HOST}};
    status.focus = 0;
    status.items = s_host_items;
    status.items_count = 1u;
    status.item_text = host_text;
    EMBED_CALL(base_raster.draw, BaseRasterCfg, .base_read = &base, .raster = &raster, .background_fill = NULL,
               .color = palette->background_fill);
    EMBED_CALL(gui_statusbar_status.draw, GuiStatusbarStatusCfg, .raster = &raster, .glyphs = &glyphs, .icons = &icons,
               .palette = palette, .frame = &frame, .status = &status);
    cli_check(s_host_item_asked == 0u, "the program is asked for the text of its item by the item's number");
    cli_check(painted(&raster, (Rect){900 - 16 - 30, frame.status.y + 6, 30, 16}, tint),
              "the host's text is drawn at the bar's right padding");
    cli_check(bare(&raster, (Rect){900 - 16 - 16 - 14 - 18 - 200, frame.status.y + 6, 180, 16}, &bare_base),
              "and the items of tab are away");
    // a bar with no items draws none at its right
    status.items = NULL;
    status.items_count = 0u;
    EMBED_CALL(base_raster.draw, BaseRasterCfg, .base_read = &base, .raster = &raster, .background_fill = NULL,
               .color = palette->background_fill);
    EMBED_CALL(gui_statusbar_status.draw, GuiStatusbarStatusCfg, .raster = &raster, .glyphs = &glyphs, .icons = &icons,
               .palette = palette, .frame = &frame, .status = &status);
    cli_check(bare(&raster, (Rect){900 - 16 - 200, frame.status.y + 6, 200, 16}, &bare_base),
              "a bar with no items is bare at its right");
    raster.pixels = NULL;
    raster.width = 0u;
    raster.height = 0u;
    bare_base.pixels = NULL;
    bare_base.width = 0u;
    bare_base.height = 0u;
    base.tile_red_blue = NULL;
    base.tile_green = NULL;
    base.tile_remainder = NULL;
    base.width = 0u;
    base.height = 0u;
    base.positioned = 0;
    for (unsigned int at = 0u; at < ICON_CACHE_ENTRIES; at += 1u)
    {
        if (icons.entry[at].used)
        {
            icons.entry[at].mask_bits.cover = NULL;
            icons.entry[at].used = 0;
        }
    }
    icons.count = 0u;
    EMBED_CALL(window_glyphs.free, GlyphsCfg, .glyphs = &glyphs);
    EMBED_CALL(window_block_size.free, BlockSizeCfg);
    return cli_on_check();
}
