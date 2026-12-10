// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// window_themes.c: the themes. It reads and saves the list of themes, draws the chosen theme over the scheme's
// colors, and runs the theme commands.
#include "../../cli/src/messages/messages.h"
#include "../../cli/src/text/reply.h"
#include "png.h"
#include "window_internal.h"

// The themes: the entry's list in the window's cell, and the theme chosen drawn over the scheme's colors and the color
// settings. Then the theme commands, a Colors edit written into the chosen theme, and the chosen theme's icons for the
// explorer. Then the entry's key and the max bytes the list writes to. Last, the max bytes of one theme, shared or read
// from the clipboard. The setting that names the chosen theme is the scheme's own (window_theme_key)
#define GUI_WINDOW_THEMES_KEY "themes"
#define GUI_WINDOW_THEMES_TEXT (1ULL << 19u)
// the most bytes of the palette's colors as a plugin reads them, with the end
#define GUI_WINDOW_COLORS_TEXT (1ULL << 16u)
#define GUI_WINDOW_THEME_TEXT (1ULL << 16u)

// the chosen theme's record read out of the themes' cell into the window's, where the reader chose one
EMBED_INLINE void window_theme_displayed_read(const GuiWindowCtx *args)
{
    GuiWindow *const window = args->window;
    if (window->theme_chosen < window->themes.count)
    {
        (void)EMBED_CALL(gui_themes_at.get, GuiThemesAtCfg, .themes = &window->themes, .at = window->theme_chosen,
                         .theme_out = &window->theme_displayed);
    }
}

// the chosen theme, NULL for the scheme's own colors
EMBED_INLINE const GuiTheme *window_theme_displayed(const GuiWindowCtx *args)
{
    const GuiWindow *const window = args->window_read;
    return ((window->themes.cell != NULL) && (window->theme_chosen < window->themes.count)) ? &window->theme_displayed
                                                                                            : NULL;
}

// The PNG file at `name` read into the raster of the theme's image. The raster sits in its part of the window's block,
// at most the largest monitor's size. 1, or 0 with a notice of why and the raster's pixels as they were
EMBED_INLINE int window_theme_image_read(const GuiWindowCtx *args)
{
    GuiWindow *const window = args->window;
    // the largest monitor, or the window where the system tells no monitor
    const unsigned int width_max = (window->display_width != 0u) ? window->display_width : window->raster->width;
    const unsigned int height_max = (window->display_height != 0u) ? window->display_height : window->raster->height;
    char why[CLI_ERR_MSG_MAX_LEN];
    VerbaLinea err_msg = {why, sizeof(why), 0ULL};
    int read = 1;
    if (window->theme_image.pixels == NULL)
    {
        read = EMBED_CALL(gui_block_raster.init, GuiBlockRasterCfg, .raster = &window->theme_image, .width = width_max,
                          .height = height_max, .part = GUI_BLOCK_THEME_IMAGE) &&
               (window->theme_image.pixels != NULL);
        window->theme_image.width = 0u;
        window->theme_image.height = 0u;
        if (!read)
        {
            window->theme_image.pixels = NULL;
            cli_message_put(&(CliMessageCfg){.id = "archive-path.not-enough-memory",
                                             .out = &err_msg,
                                             .names = (const char *const[]){"what"},
                                             .values = (const char *const[]){args->name},
                                             .count = 1u});
        }
    }
    CliReply mapped = {NULL, 0ULL};
    if (read && !EMBED_CALL(cli_reply_path.read, CliReplyPathCfg, .path = args->name, .reply_out = &mapped))
    {
        read = 0;
        cli_message_put(&(CliMessageCfg){.id = "command-line-files.cannot-read",
                                         .out = &err_msg,
                                         .names = (const char *const[]){"file"},
                                         .values = (const char *const[]){args->name},
                                         .count = 1u});
    }
    else if (read)
    {
        // a file's bytes are the bytes that the PNG holds
        read = EMBED_CALL(gui_png.read, GuiPngCfg, .bytes = (const unsigned char *)(const void *)mapped.text,
                          .size = mapped.size, .name = args->name, .raster = &window->theme_image,
                          .capacity = (unsigned long long)width_max * height_max, .width_max = width_max,
                          .height_max = height_max, .owner = g_cli_view_owner, .err_msg = &err_msg);
        EMBED_CALL(cli_reply_path.let_go, CliReplyPathCfg, .path = args->name, .reply_out = &mapped);
    }
    if (!read)
    {
        cli_notice_post(&(CliNoticesCfg){.text = (mmgr_line_finish(&err_msg) != 0ULL) ? why : args->name, .failed = 1});
        return 0;
    }
    VerbaLinea path = {window->theme_image_path, sizeof(window->theme_image_path), 0ULL};
    mmgr_line_put(&path, args->name);
    (void)mmgr_line_finish(&path);
    return 1;
}

// The raster of the theme's image made to follow the chosen theme. The call reads the theme's image where its path is
// not the path of the raster's pixels. Where the theme has no image, the raster's pages go back to the system. A read
// that fails keeps the path, and the raster then shows nothing until the theme's image changes
EMBED_INLINE void window_theme_image_follow(const GuiWindowCtx *args)
{
    GuiWindow *const window = args->window;
    const GuiTheme *const theme = EMBED_CALL(window_theme_displayed, GuiWindowCtx, .window_read = window);
    const char *const image = (theme != NULL) ? theme->image : "";
    if (cellul.eq(&(CatenaFinitaCfg){.src = image, .other = window->theme_image_path, .cap = GUI_THEME_IMAGE}))
    {
        return;
    }
    if ((image[0] == '\0') || !EMBED_CALL(window_theme_image_read, GuiWindowCtx, .window = window, .name = image))
    {
        if (image[0] == '\0')
        {
            EMBED_CALL(gui_block_part.given, GuiBlockPartCfg, .part = GUI_BLOCK_THEME_IMAGE, .segment = 0u);
            window->theme_image.pixels = NULL;
        }
        window->theme_image.width = 0u;
        window->theme_image.height = 0u;
        VerbaLinea path = {window->theme_image_path, sizeof(window->theme_image_path), 0ULL};
        mmgr_line_put(&path, image);
        (void)mmgr_line_finish(&path);
    }
}

// two colors to mix, and the 256ths of the second in the mix
typedef struct
{
    GuiColor from;
    GuiColor to;
    unsigned int share;
} WindowImageMixCtx;

// the colors `from` and `to` mixed by `share` 256ths of `to`, each of the four bytes apart
EMBED_INLINE GuiColor window_image_mix(const WindowImageMixCtx *args)
{
    // each byte times at most 256 stays inside its two bytes
    const GuiColor kept = 256u - args->share;
    const GuiColor red_blue =
        ((((args->from & 0x00ff00ffu) * kept) + ((args->to & 0x00ff00ffu) * args->share)) >> 8u) & 0x00ff00ffu;
    const GuiColor alpha_green =
        ((((args->from >> 8u) & 0x00ff00ffu) * kept) + (((args->to >> 8u) & 0x00ff00ffu) * args->share)) & 0xff00ff00u;
    return red_blue | alpha_green;
}

// The theme's image over the part `caret` of the window's raster, inside the editor's ground `other`. The image
// covers the whole of `other` with its own shape, about the middle of each. Each pixel mixes the four pixels of the
// image about its place. It then goes over the ground by `percent` of the share, times its alpha. The ground keeps its
// alpha
EMBED_INLINE void window_theme_image_put(const GuiWindowCtx *args)
{
    const GuiRaster *const image = &args->window->theme_image;
    GuiRaster *const raster = args->window->raster;
    const GuiRect place = args->other;
    const GuiRect part = args->caret;
    // the part of the image that shows: one whole side, and the middle of the other side at the shape of the place
    const unsigned long long image_width = image->width;
    const unsigned long long image_height = image->height;
    // the place's sides are not negative
    const unsigned long long place_width = (unsigned long long)place.width;
    const unsigned long long place_height = (unsigned long long)place.height;
    const int wide = (image_width * place_height) > (image_height * place_width);
    unsigned long long shown_width = wide ? ((image_height * place_width) / place_height) : image_width;
    unsigned long long shown_height = wide ? image_height : ((image_width * place_height) / place_width);
    shown_width = (shown_width == 0ULL) ? 1ULL : shown_width;
    shown_height = (shown_height == 0ULL) ? 1ULL : shown_height;
    // The image's steps for each pixel of the place, and the place of the first pixel's middle in the image. Each is in
    // 65536ths of a pixel of the image. The sides of the image are far inside what a long long holds at that scale
    const long long across = (long long)((shown_width << 16u) / place_width);
    const long long down = (long long)((shown_height << 16u) / place_height);
    const long long left = (long long)(((image_width - shown_width) << 16u) / 2ULL) + (across / 2) - 32768;
    const long long top = (long long)(((image_height - shown_height) << 16u) / 2ULL) + (down / 2) - 32768;
    const long long right_edge = (long long)((image_width - 1ULL) << 16u);
    const long long bottom_edge = (long long)((image_height - 1ULL) << 16u);
    const unsigned int share = ((args->percent * 256u) + 50u) / 100u;
    for (int y = part.y; y < part.y + part.height; y += 1)
    {
        long long at_y = top + ((long long)(y - place.y) * down);
        at_y = (at_y < 0) ? 0 : ((at_y > bottom_edge) ? bottom_edge : at_y);
        // the rows are inside the image, and the fraction is a byte
        const unsigned long long row = (unsigned long long)at_y >> 16u;
        const unsigned long long below = (row + 1ULL < image_height) ? (row + 1ULL) : row;
        const unsigned int down_part = (unsigned int)((at_y >> 8) & 0xff);
        const GuiColor *const upper = &image->pixels[row * image_width];
        const GuiColor *const lower = &image->pixels[below * image_width];
        // the part is inside the raster
        GuiColor *const out = &raster->pixels[((unsigned long long)y * raster->width) + (unsigned long long)part.x];
        for (int x = 0; x < part.width; x += 1)
        {
            long long at_x = left + ((long long)((part.x + x) - place.x) * across);
            at_x = (at_x < 0) ? 0 : ((at_x > right_edge) ? right_edge : at_x);
            // the columns are inside the image, and the fraction is a byte
            const unsigned long long column = (unsigned long long)at_x >> 16u;
            const unsigned long long beside = (column + 1ULL < image_width) ? (column + 1ULL) : column;
            const unsigned int across_part = (unsigned int)((at_x >> 8) & 0xff);
            const GuiColor color =
                EMBED_CALL(window_image_mix, WindowImageMixCtx,
                           .from = EMBED_CALL(window_image_mix, WindowImageMixCtx, .from = upper[column],
                                              .to = upper[beside], .share = across_part),
                           .to = EMBED_CALL(window_image_mix, WindowImageMixCtx, .from = lower[column],
                                            .to = lower[beside], .share = across_part),
                           .share = down_part);
            const GuiColor ground = out[x];
            const GuiColor mixed = EMBED_CALL(window_image_mix, WindowImageMixCtx, .from = ground, .to = color,
                                              .share = (share * GUI_ALPHA_OF(color)) / 255u);
            out[x] = (mixed & 0x00ffffffu) | (ground & 0xff000000u);
        }
    }
}

void window_theme_image_draw(const GuiWindowCtx *args)
{
    GuiWindow *const window = args->window;
    const GuiTheme *const theme = EMBED_CALL(window_theme_displayed, GuiWindowCtx, .window_read = window);
    const GuiRaster *const raster = window->raster;
    if ((theme == NULL) || (theme->image_share == 0u) || (window->theme_image.pixels == NULL) ||
        (window->theme_image.width == 0u) || (window->theme_image.height == 0u) ||
        !cellul.eq(&(CatenaFinitaCfg){.src = theme->image, .other = window->theme_image_path, .cap = GUI_THEME_IMAGE}))
    {
        return;
    }
    // the raster's sides are far inside what an int represents
    GuiRect whole = {0, 0, (int)raster->width, (int)raster->height};
    if ((raster->clip.width > 0) && (raster->clip.height > 0))
    {
        whole = EMBED_CALL(gui_raster_one.rect_intersect, GuiRasterOneCfg, .one = whole, .other = raster->clip);
    }
    const GuiRect places[2] = {window->frame.editor, window->frame.split};
    for (unsigned int at = 0u; at < 2u; at += 1u)
    {
        const GuiRect part =
            EMBED_CALL(gui_raster_one.rect_intersect, GuiRasterOneCfg, .one = places[at], .other = whole);
        if ((places[at].width > 0) && (places[at].height > 0) &&
            !EMBED_CALL(gui_raster_rect.rect_empty, GuiRasterRectCfg, .rect = part))
        {
            EMBED_CALL(window_theme_image_put, GuiWindowCtx, .window = window, .caret = part, .other = places[at],
                       .percent = theme->image_share);
        }
    }
}

// the place of the palette's color named `name`, the count where none is
EMBED_INLINE unsigned int window_palette_place(const GuiWindowCtx *args)
{
    const unsigned int colors =
        EMBED_CALL(gui_palette_length.name_count, GuiPaletteLengthCfg, .palette = args->window->palette);
    for (unsigned int at = 0u; at < colors; at += 1u)
    {
        char named[GUI_PREFERENCES_TEXT];
        EMBED_CALL(gui_palette_at.name_name, GuiPaletteAtCfg, .palette = args->window->palette, .at = at, .name = named,
                   .size = sizeof(named));
        if (cellul.eq(&(CatenaFinitaCfg){.src = named, .other = args->name, .cap = sizeof(named)}))
        {
            return at;
        }
    }
    return colors;
}

// the row of Preferences whose key is `key` given the value `value`, where one is
void window_preference_row_value(const GuiWindowCtx *args)
{
    GuiPreferenceValues *const values = &args->window->preference_values;
    for (unsigned int at = 0u; at < values->rows; at += 1u)
    {
        GuiPreferenceRow *const row = &values->row[at];
        if (cellul.eq(&(CatenaFinitaCfg){.src = row->key, .other = args->key, .cap = sizeof(row->key)}))
        {
            VerbaLinea value = {row->value, sizeof(row->value), 0ULL};
            mmgr_line_put(&value, args->value);
            (void)mmgr_line_finish(&value);
        }
    }
    args->window->preferences_pending = 1;
}

// The palette made anew: the scheme's colors and the displayed file's tokens. The color settings go over them, and the
// chosen theme's colors over those. Then the frame lays out again, and Preferences' chosen palette comes again from it.
// Last, the chosen theme's icons go to the explorer, and its image to the raster behind the editor
void window_palette_rebuild(const GuiWindowCtx *args)
{
    GuiWindow *const window = args->window;
    EMBED_CALL(window_theme_displayed_read, GuiWindowCtx, .window = window);
    char tokens_key[CLI_PATH_MAX_LEN];
    memor.cpy(&(MemoriaCfg){.dst = tokens_key, .src = window->tokens_key, .bytes = sizeof(tokens_key)});
    EMBED_CALL(gui_palette_scheme.own_init, GuiPaletteCfg, .own = &window->palette_own,
               .scheme = window_scheme(window));
    window->tokens_key[0] = '\0';
    EMBED_CALL(window_tokens_load, GuiWindowCtx, .window = window, .key = tokens_key);
    // the color settings read out of orior's folder for this call, and given back before it returns
    CliStateEntries entries = {NULL, g_cli_view_owner, 0u};
    char folder[CLI_PATH_MAX_LEN];
    if (EMBED_CALL(cli_folder_internal.home_folder, CliFolderCtx, .folder_out = folder))
    {
        entries = cli_state_entries_alloc(&(CliStateEntriesCfg){.folder = folder, .owner = g_cli_view_owner});
    }
    for (unsigned int each = 0u; each < entries.count; each += 1u)
    {
        char key[CLI_NAME_MAX_LEN];
        char value[GUI_PREFERENCES_TEXT];
        if ((cli_state_entry_key(
                 &(CliStateEntryCfg){.entries = &entries, .at = each, .out = key, .capacity = sizeof(key)}) != NULL) &&
            cellul.starts(&(CatenaFinitaCfg){.src = key, .other = GUI_WINDOW_COLOR_KEY, .cap = 64ULL}) &&
            (cli_state_entry_text(&(CliStateEntryCfg){
                 .entries = &entries, .at = each, .out = value, .capacity = sizeof(value)}) != NULL))
        {
            EMBED_CALL(window_color_apply, GuiWindowCtx, .window = window, .key = key, .value = value);
        }
    }
    cli_state_entries_release(&(CliStateEntriesCfg){.entries = &entries});
    const GuiTheme *const theme = EMBED_CALL(window_theme_displayed, GuiWindowCtx, .window_read = window);
    for (unsigned int at = 0u; (theme != NULL) && (at < theme->colors); at += 1u)
    {
        const unsigned int place =
            EMBED_CALL(window_palette_place, GuiWindowCtx, .window = window, .name = theme->color[at].name);
        if (place < EMBED_CALL(gui_palette_length.name_count, GuiPaletteLengthCfg, .palette = window->palette))
        {
            EMBED_CALL(gui_palette_own.name_set, GuiPaletteOwnCfg, .own = &window->palette_own, .at = place,
                       .color = theme->color[at].color);
        }
    }
    if (window->preferences.palette_chosen != 0u)
    {
        const GuiPreferenceChange chosen = {.at = window->preferences.palette_chosen};
        EMBED_CALL(window_palette_choose, GuiWindowCtx, .window = window, .change = &chosen);
    }
    // the accent of the last script plugin that set one, over the scheme, the settings and the theme
    GuiColor accent = window->palette->signal;
    const unsigned int accent_at = EMBED_CALL(window_palette_place, GuiWindowCtx, .window = window, .name = "accent");
    if ((window->plugin_accent[0] != '\0') &&
        (accent_at < EMBED_CALL(gui_palette_length.name_count, GuiPaletteLengthCfg, .palette = window->palette)) &&
        EMBED_CALL(gui_palette_text.value_read, GuiPaletteTextCfg, .text_read = window->plugin_accent,
                   .length = cellul.len(&(CatenaFinitaCfg){.src = window->plugin_accent, .cap = CLI_SCRIPTS_ACCENT}),
                   .current = accent, .color_pointer = &accent))
    {
        EMBED_CALL(gui_palette_own.name_set, GuiPaletteOwnCfg, .own = &window->palette_own, .at = accent_at,
                   .color = accent);
    }
    EMBED_CALL(gui_explorer_theme.set, GuiExplorerThemeCfg, .theme_read = theme);
    EMBED_CALL(window_theme_image_follow, GuiWindowCtx, .window = window);
    // The palette is the same object with new colors. Thus each half of the split reads the colors of its names again
    window->editor.colored_palette = NULL;
    window->beside.colored_palette = NULL;
    EMBED_CALL(window_settings_layout, GuiWindowCtx, .window = window, .on = 1);
}

// The plugins' chromes taken where one changed: their badges go to the status bar, and the window draws again. Where
// the accent changed, the palette comes anew with it
void window_plugin_chrome(const GuiWindowCtx *args)
{
    GuiWindow *const window = args->window;
    char accent[CLI_SCRIPTS_ACCENT];
    if (!EMBED_CALL(cli_scripts_window.chrome, CliScriptsWindowCfg, .badge_out = window->plugin_badge,
                    .accent_out = accent))
    {
        return;
    }
    window->pending = 1;
    if (!cellul.eq(&(CatenaFinitaCfg){.src = accent, .other = window->plugin_accent, .cap = CLI_SCRIPTS_ACCENT}))
    {
        memor.cpy(&(MemoriaCfg){.dst = window->plugin_accent, .src = accent, .bytes = sizeof(accent)});
        EMBED_CALL(window_palette_rebuild, GuiWindowCtx, .window = window);
    }
}

// The plugins' panels taken where one changed, and the window draws again. Where a panel came that did not show
// before, the Plugins tool opens in the panel at the work's foot
void window_plugin_panels(const GuiWindowCtx *args)
{
    GuiWindow *const window = args->window;
    const unsigned int changes = cli_scripts_panels_step();
    if (changes == 0u)
    {
        return;
    }
    window->pending = 1;
    for (unsigned int at = 0u; ((changes & CLI_SCRIPTS_PANELS_CAME) != 0u) && (at < g_gui_tools_count); at += 1u)
    {
        // the tools are fewer than an int counts
        if (cellul.eq(&(CatenaFinitaCfg){.src = g_gui_tools[at].name, .other = "plugins", .cap = 16ULL}) &&
            (window->side_menu.foot != (int)at))
        {
            EMBED_CALL(window_tool_toggle, GuiWindowCtx, .window = window, .at = at);
        }
    }
}

// The calls of theme.colors that wait, answered with the palette's named colors. The answer is a JSON object of each
// name and its color as `#rrggbb`, or `#rrggbbaa` where the color is not opaque. The tokens of the displayed language
// stay out. Where the text has no cell or does not fit, the answer is null
void window_plugin_colors_answered(const GuiWindowCtx *args)
{
    if (cli_scripts_window_colors_asked() == 0u)
    {
        return;
    }
    const GuiPalette *const palette = args->window->palette;
    PlatformText out;
    platform_text_begun(&out, GUI_WINDOW_COLORS_TEXT, platform_place_g_cli_view_owner, PLATFORM_TIER_TEMPORARY);
    unsigned long long length = 0ULL;
    if (out.cell != NULL)
    {
        mmgr_line_ch(&out.line, '{');
        const unsigned int count = EMBED_CALL(gui_palette_length.name_count, GuiPaletteLengthCfg, .palette = palette);
        int written = 0;
        for (unsigned int at = 0u; at < count; at += 1u)
        {
            char name[GUI_LABEL_MAX];
            EMBED_CALL(gui_palette_at.name_name, GuiPaletteAtCfg, .palette = palette, .at = at, .name = name,
                       .size = sizeof(name));
            if (cellul.starts(&(CatenaFinitaCfg){.src = name, .other = "token.", .cap = GUI_LABEL_MAX}))
            {
                continue;
            }
            char value[16];
            EMBED_CALL(gui_palette_size_color.value_text, GuiPaletteSizeColorCfg, .size = sizeof(value),
                       .color = EMBED_CALL(gui_palette_at.name_color, GuiPaletteAtCfg, .palette = palette, .at = at),
                       .text = value, .alpha_always = 0);
            if (written)
            {
                mmgr_line_ch(&out.line, ',');
            }
            written = 1;
            EMBED_CALL(cli_json_tree_length_out.json_quoted_lossy, CliJsonTreeLengthOutCfg, .out = &out.line,
                       .text_bytes = (const unsigned char *)name,
                       .length = cellul.len(&(CatenaFinitaCfg){.src = name, .cap = GUI_LABEL_MAX}));
            mmgr_line_ch(&out.line, ':');
            EMBED_CALL(cli_json_tree_length_out.json_quoted_lossy, CliJsonTreeLengthOutCfg, .out = &out.line,
                       .text_bytes = (const unsigned char *)value,
                       .length = cellul.len(&(CatenaFinitaCfg){.src = value, .cap = sizeof(value)}));
        }
        mmgr_line_ch(&out.line, '}');
        length = mmgr_line_finish(&out.line);
    }
    EMBED_CALL(cli_scripts_window.colors_answered, CliScriptsWindowCfg, .colors = (length != 0ULL) ? out.cell : "null",
               .colors_length = (length != 0ULL) ? length : 4ULL);
    if (out.cell != NULL)
    {
        platform_text_ended(&out);
    }
}

// the themes written to the entry in orior's folder
EMBED_INLINE void window_themes_save(const GuiWindowCtx *args)
{
    PlatformText out;
    platform_text_begun(&out, GUI_WINDOW_THEMES_TEXT, platform_place_g_cli_view_owner, PLATFORM_TIER_TEMPORARY);
    if (out.cell == NULL)
    {
        return;
    }
    EMBED_CALL(gui_themes_out.text, GuiThemesOutCfg, .themes_read = &args->window->themes, .out = &out.line);
    if (mmgr_line_finish(&out.line) != 0ULL)
    {
        EMBED_CALL(window_setting_save, GuiWindowCtx, .key = GUI_WINDOW_THEMES_KEY, .value = out.cell);
    }
    platform_text_ended(&out);
}

// The theme `at` chosen, the count for the scheme's own colors. Its name goes into the setting, the setting's row gets
// it, and the palette comes anew
EMBED_INLINE void window_theme_choose(const GuiWindowCtx *args)
{
    GuiWindow *const window = args->window;
    window->theme_chosen = (args->at < window->themes.count) ? args->at : window->themes.count;
    // the record of the chosen theme read again, so that the setting gets the name of this theme
    EMBED_CALL(window_theme_displayed_read, GuiWindowCtx, .window = window);
    const GuiTheme *const theme = EMBED_CALL(window_theme_displayed, GuiWindowCtx, .window_read = window);
    const char *const name = (theme != NULL) ? theme->name : GUI_THEME_BASE_NAME;
    EMBED_CALL(window_setting_save, GuiWindowCtx, .key = window_theme_key(window), .value = name);
    EMBED_CALL(window_preference_row_value, GuiWindowCtx, .window = window, .key = window_theme_key(window),
               .value = name);
    EMBED_CALL(window_palette_rebuild, GuiWindowCtx, .window = window);
}

// The theme that the setting of the scheme that shows names, chosen from the `entries`, the scheme's own colors where
// it names none. The setting's row gets its name
EMBED_INLINE void window_theme_of_scheme(const GuiWindowCtx *args)
{
    GuiWindow *const window = args->window;
    char chosen_text[CLI_NAME_MAX_LEN];
    const char *const chosen = cli_state_entry_value(&(CliStateEntryCfg){.entries = args->entries,
                                                                         .key = window_theme_key(window),
                                                                         .out = chosen_text,
                                                                         .capacity = sizeof(chosen_text)});
    window->theme_chosen = (chosen != NULL) ? EMBED_CALL(gui_themes_name.find, GuiThemesNameCfg,
                                                         .themes_read = &window->themes, .name = chosen)
                                            : window->themes.count;
    EMBED_CALL(window_theme_displayed_read, GuiWindowCtx, .window = window);
    const GuiTheme *const theme = EMBED_CALL(window_theme_displayed, GuiWindowCtx, .window_read = window);
    EMBED_CALL(window_preference_row_value, GuiWindowCtx, .window = window, .key = window_theme_key(window),
               .value = (theme != NULL) ? theme->name : GUI_THEME_BASE_NAME);
}

// the themes read from the entries, and the one the setting names chosen, as the window starts
void window_themes_read(const GuiWindowCtx *args)
{
    GuiWindow *const window = args->window;
    // the themes' text read out of the entries' cell into a cell of this call
    const unsigned long long size =
        cli_state_entry_size(&(CliStateEntryCfg){.entries = args->entries, .key = GUI_WINDOW_THEMES_KEY});
    char *const text_cell = ((size != CLI_STATE_NONE) && (size < GUI_WINDOW_THEMES_TEXT))
                                ? g_platform_guard->temporary_buf_alloc(size + 1ULL, g_cli_view_owner)
                                : NULL;
    const char *const text =
        (text_cell != NULL)
            ? cli_state_entry_value(&(CliStateEntryCfg){
                  .entries = args->entries, .key = GUI_WINDOW_THEMES_KEY, .out = text_cell, .capacity = size + 1ULL})
            : NULL;
    EMBED_CALL(gui_themes_text_table.read, GuiThemesTextCfg, .themes = &window->themes, .text = text,
               .size = (text != NULL) ? size : 0ULL, .owner = g_cli_view_owner);
    g_platform_guard->buf_release(text_cell, g_cli_view_owner);
    EMBED_CALL(window_theme_of_scheme, GuiWindowCtx, .window = window, .entries = args->entries);
    // the window made the dark scheme's palette with no theme as it began
    if ((EMBED_CALL(window_theme_displayed, GuiWindowCtx, .window_read = window) != NULL) ||
        (window_scheme(window) != GUI_SCHEME_DARK))
    {
        EMBED_CALL(window_palette_rebuild, GuiWindowCtx, .window = window);
    }
}

unsigned int window_scheme(const GuiWindow *window)
{
    const int light =
        window->scheme_follows ? window->scheme_system_light : (window->scheme_chosen == GUI_SCHEME_LIGHT);
    return light ? GUI_SCHEME_LIGHT : GUI_SCHEME_DARK;
}

const char *window_theme_key(const GuiWindow *window)
{
    return (window_scheme(window) == GUI_SCHEME_LIGHT) ? GUI_WINDOW_THEME_LIGHT_KEY : GUI_WINDOW_THEME_DARK_KEY;
}

void window_scheme_apply(const GuiWindowCtx *args)
{
    GuiWindow *const window = args->window;
    // the settings read out of orior's folder for this call, and given back before it returns
    CliStateEntries entries = {NULL, g_cli_view_owner, 0u};
    char folder[CLI_PATH_MAX_LEN];
    if (EMBED_CALL(cli_folder_internal.home_folder, CliFolderCtx, .folder_out = folder))
    {
        entries = cli_state_entries_alloc(&(CliStateEntriesCfg){.folder = folder, .owner = g_cli_view_owner});
    }
    EMBED_CALL(window_theme_of_scheme, GuiWindowCtx, .window = window, .entries = &entries);
    cli_state_entries_release(&(CliStateEntriesCfg){.entries = &entries});
    EMBED_CALL(window_palette_rebuild, GuiWindowCtx, .window = window);
    window->stages_stale = 1;
    window->pending = 1;
}

// a theme of the reader's to change: the chosen one, else a new one from the scheme's colors, chosen: its place
EMBED_INLINE unsigned int window_theme_own(const GuiWindowCtx *args)
{
    GuiWindow *const window = args->window;
    if (window->theme_chosen < window->themes.count)
    {
        return window->theme_chosen;
    }
    char name[GUI_THEME_NAME];
    EMBED_CALL(gui_themes_name.free_name, GuiThemesNameCfg, .themes_read = &window->themes,
               .name = GUI_THEME_BASE_NAME " 2", .name_out = name);
    const unsigned int at = EMBED_CALL(gui_themes_at_name.add, GuiThemesAtNameCfg, .themes = &window->themes,
                                       .from = window->themes.count, .name = name);
    if (at < window->themes.count)
    {
        EMBED_CALL(window_theme_choose, GuiWindowCtx, .window = window, .at = at);
    }
    return at;
}

// A color of Colors edited while a theme is the chosen one. The color goes into the theme, the themes go to disk,
// and the palette gets the color
void window_theme_colored(const GuiWindowCtx *args)
{
    GuiWindow *const window = args->window;
    char name[GUI_PREFERENCES_TEXT];
    EMBED_CALL(gui_palette_at.name_name, GuiPaletteAtCfg, .palette = window->palette, .at = args->change->at,
               .name = name, .size = sizeof(name));
    EMBED_CALL(gui_themes_at_color.color_set, GuiThemesAtColorCfg, .themes = &window->themes,
               .at = window->theme_chosen, .name = name, .color = args->change->color, .on = 1);
    EMBED_CALL(gui_palette_own.name_set, GuiPaletteOwnCfg, .own = &window->palette_own, .at = args->change->at,
               .color = args->change->color);
    EMBED_CALL(window_themes_save, GuiWindowCtx, .window = window);
    EMBED_CALL(window_settings_layout, GuiWindowCtx, .window = window, .on = 1);
}

// the command's `words`, `count` of them, joined by spaces into `value_out`, sized GUI_THEME_NAME
EMBED_INLINE void window_words_join(const GuiWindowCtx *args)
{
    VerbaLinea line = {args->value_out, GUI_THEME_NAME, 0ULL};
    for (unsigned int at = 0u; at < args->count; at += 1u)
    {
        mmgr_line_put(&line, (at != 0u) ? " " : "");
        mmgr_line_put(&line, args->words[at]);
    }
    (void)mmgr_line_finish(&line);
}

// a notice that no theme, or no color, has the name `name`
EMBED_INLINE void window_theme_unnamed(const GuiWindowCtx *args)
{
    char said[GUI_PREFERENCES_TEXT * 2u];
    VerbaLinea line = {said, sizeof(said), 0ULL};
    cli_message_put(&(CliMessageCfg){.id = args->key,
                                     .out = &line,
                                     .names = (const char *const[]){"name"},
                                     .values = (const char *const[]){args->name},
                                     .count = 1u});
    (void)mmgr_line_finish(&line);
    cli_notice_post(&(CliNoticesCfg){.text = said, .failed = 1});
}

// theme-choose: the scheme's own colors by its name, or a theme by its name: 1, or 0 where none has the name
EMBED_INLINE int window_theme_chosen_run(const GuiWindowCtx *args)
{
    GuiWindow *const window = args->window;
    char name[GUI_THEME_NAME];
    EMBED_CALL(window_words_join, GuiWindowCtx, .words = args->words, .count = args->count, .value_out = name);
    const int base = EMBED_CALL(window_is, GuiWindowCtx, .name = name, .key = GUI_THEME_BASE_NAME) ||
                     EMBED_CALL(window_is, GuiWindowCtx, .name = name, .key = "dark");
    const unsigned int at =
        base ? window->themes.count
             : EMBED_CALL(gui_themes_name.find, GuiThemesNameCfg, .themes_read = &window->themes, .name = name);
    if (name[0] == '\0')
    {
        return EMBED_CALL(window_words_ask, GuiWindowCtx, .window = window, .name = "theme-choose");
    }
    if (!base && (at == window->themes.count))
    {
        EMBED_CALL(window_theme_unnamed, GuiWindowCtx, .key = "window-themes.no-theme-named", .name = name);
        return 0;
    }
    EMBED_CALL(window_theme_choose, GuiWindowCtx, .window = window, .at = at);
    return 1;
}

// theme-new: a theme from the one displayed, or from the scheme's colors, under a free name, chosen: 1, or 0 where the
// themes are full
EMBED_INLINE int window_theme_new_run(const GuiWindowCtx *args)
{
    GuiWindow *const window = args->window;
    const GuiTheme *const displayed = EMBED_CALL(window_theme_displayed, GuiWindowCtx, .window_read = window);
    char wanted[GUI_THEME_NAME];
    VerbaLinea line = {wanted, sizeof(wanted), 0ULL};
    mmgr_line_put(&line, (displayed != NULL) ? displayed->name : GUI_THEME_BASE_NAME);
    mmgr_line_put(&line, " 2");
    (void)mmgr_line_finish(&line);
    char name[GUI_THEME_NAME];
    EMBED_CALL(gui_themes_name.free_name, GuiThemesNameCfg, .themes_read = &window->themes, .name = wanted,
               .name_out = name);
    const unsigned int at = EMBED_CALL(gui_themes_at_name.add, GuiThemesAtNameCfg, .themes = &window->themes,
                                       .from = window->theme_chosen, .name = name);
    if (at == window->themes.count)
    {
        cli_notice_post(&(CliNoticesCfg){.text = cli_message("themes.full"), .failed = 1});
        return 0;
    }
    EMBED_CALL(window_themes_save, GuiWindowCtx, .window = window);
    EMBED_CALL(window_theme_choose, GuiWindowCtx, .window = window, .at = at);
    return 1;
}

// theme-import: a theme read from the clipboard's text, its colors those the palette names, chosen: 1, or 0 where the
// clipboard holds no theme
EMBED_INLINE int window_theme_import_run(const GuiWindowCtx *args)
{
    GuiWindow *const window = args->window;
    char *const cell =
        g_platform_guard->temporary_buf_alloc(GUI_WINDOW_THEME_TEXT + sizeof(GuiTheme), g_cli_view_owner);
    if (cell == NULL)
    {
        return 0;
    }
    GuiTheme *const read = (GuiTheme *)(void *)(cell + GUI_WINDOW_THEME_TEXT);
    VerbaLinea text = mmgr_line_over(cell, GUI_WINDOW_THEME_TEXT);
    (void)cli_clipboard_text_read(&(CliCtx){.text_verba_linea_pointer = &text});
    const unsigned long long length = mmgr_line_finish(&text);
    int taken = EMBED_CALL(gui_theme_text_table.read, GuiThemeTextCfg, .text = cell, .size = length, .theme_out = read,
                           .owner = g_cli_view_owner);
    if (taken)
    {
        char name[GUI_THEME_NAME];
        EMBED_CALL(gui_themes_name.free_name, GuiThemesNameCfg, .themes_read = &window->themes, .name = read->name,
                   .name_out = name);
        const unsigned int at = EMBED_CALL(gui_themes_at_name.add, GuiThemesAtNameCfg, .themes = &window->themes,
                                           .from = window->themes.count, .name = name);
        taken = at < window->themes.count;
        for (unsigned int color = 0u; taken && (color < read->colors); color += 1u)
        {
            // the theme leaves out a color the palette does not name
            const unsigned int place =
                EMBED_CALL(window_palette_place, GuiWindowCtx, .window = window, .name = read->color[color].name);
            if (place < EMBED_CALL(gui_palette_length.name_count, GuiPaletteLengthCfg, .palette = window->palette))
            {
                EMBED_CALL(gui_themes_at_color.color_set, GuiThemesAtColorCfg, .themes = &window->themes, .at = at,
                           .name = read->color[color].name, .color = read->color[color].color, .on = 1);
            }
        }
        for (unsigned int icon = 0u; taken && (icon < read->icons); icon += 1u)
        {
            EMBED_CALL(gui_themes_at_icon.icon_set, GuiThemesAtIconCfg, .themes = &window->themes, .at = at,
                       .pattern = read->icon[icon].pattern, .mark = read->icon[icon].mark,
                       .color = read->icon[icon].color);
        }
        if (taken && (read->image[0] != '\0'))
        {
            EMBED_CALL(gui_themes_at_image.image_set, GuiThemesAtImageCfg, .themes = &window->themes, .at = at,
                       .image = read->image, .share = read->image_share);
        }
        if (taken)
        {
            EMBED_CALL(window_themes_save, GuiWindowCtx, .window = window);
            EMBED_CALL(window_theme_choose, GuiWindowCtx, .window = window, .at = at);
        }
    }
    else
    {
        cli_notice_post(&(CliNoticesCfg){.text = cli_message("themes.clipboard-no-theme"), .failed = 1});
    }
    g_platform_guard->buf_release(cell, g_cli_view_owner);
    return taken;
}

// theme-export: the theme displayed, or the scheme's own, as text on the clipboard
EMBED_INLINE void window_theme_export_run(const GuiWindowCtx *args)
{
    const GuiWindow *const window = args->window;
    char *const cell =
        g_platform_guard->temporary_buf_alloc(GUI_WINDOW_THEME_TEXT + sizeof(GuiTheme), g_cli_view_owner);
    if (cell == NULL)
    {
        return;
    }
    GuiTheme *const base = (GuiTheme *)(void *)(cell + GUI_WINDOW_THEME_TEXT);
    const GuiTheme *theme = EMBED_CALL(window_theme_displayed, GuiWindowCtx, .window_read = window);
    if (theme == NULL)
    {
        memor.set(&(MemoriaCfg){.dst = base, .val = 0, .bytes = sizeof(*base)});
        VerbaLinea name = {base->name, sizeof(base->name), 0ULL};
        mmgr_line_put(&name, GUI_THEME_BASE_NAME);
        (void)mmgr_line_finish(&name);
        theme = base;
    }
    VerbaLinea text = mmgr_line_over(cell, GUI_WINDOW_THEME_TEXT);
    EMBED_CALL(gui_theme_out.text, GuiThemeOutCfg, .theme_read = theme, .out = &text);
    if (mmgr_line_finish(&text) != 0ULL)
    {
        EMBED_CALL(window_clipboard_put, GuiWindowCtx, .name = cell);
    }
    g_platform_guard->buf_release(cell, g_cli_view_owner);
}

// theme-color <name> [color]: the palette's color `name` set to the color, or put back to the scheme's where the words
// give no color. It goes into the chosen theme where one is, else into the color's setting. Returns 1, or 0 where no
// color has the name or the value is no color
EMBED_INLINE int window_theme_color_run(const GuiWindowCtx *args)
{
    GuiWindow *const window = args->window;
    const char *const name = (args->count != 0u) ? args->words[0] : "";
    const unsigned int place = EMBED_CALL(window_palette_place, GuiWindowCtx, .window = window, .name = name);
    if (place == EMBED_CALL(gui_palette_length.name_count, GuiPaletteLengthCfg, .palette = window->palette))
    {
        EMBED_CALL(window_theme_unnamed, GuiWindowCtx, .key = "window-themes.no-color-named", .name = name);
        return 0;
    }
    const char *const value = (args->count > 1u) ? args->words[1] : "";
    GuiColor color = EMBED_CALL(gui_palette_at.name_color, GuiPaletteAtCfg, .palette = window->palette, .at = place);
    if ((value[0] != '\0') &&
        !EMBED_CALL(gui_palette_text.value_read, GuiPaletteTextCfg, .text_read = value,
                    .length = cellul.len(&(CatenaFinitaCfg){.src = value, .cap = GUI_PREFERENCES_TEXT}),
                    .current = color, .color_pointer = &color))
    {
        EMBED_CALL(window_theme_unnamed, GuiWindowCtx, .key = "window-themes.no-color-reads", .name = value);
        return 0;
    }
    if (window->theme_chosen < window->themes.count)
    {
        EMBED_CALL(gui_themes_at_color.color_set, GuiThemesAtColorCfg, .themes = &window->themes,
                   .at = window->theme_chosen, .name = name, .color = color, .on = value[0] != '\0');
        EMBED_CALL(window_themes_save, GuiWindowCtx, .window = window);
    }
    else
    {
        char key[GUI_PREFERENCES_TEXT + 16u];
        VerbaLinea line = {key, sizeof(key), 0ULL};
        mmgr_line_put(&line, GUI_WINDOW_COLOR_KEY);
        mmgr_line_put(&line, name);
        (void)mmgr_line_finish(&line);
        char text[GUI_PREFERENCES_TEXT];
        EMBED_CALL(gui_palette_size_color.value_text, GuiPaletteSizeColorCfg, .color = color, .text = text,
                   .size = sizeof(text));
        EMBED_CALL(window_setting_save, GuiWindowCtx, .key = key, .value = (value[0] != '\0') ? text : "");
        // the entries are as the window started: the setting applied from here on where it is a color
        EMBED_CALL(window_setting_apply, GuiWindowCtx, .window = window, .key = key,
                   .value = (value[0] != '\0') ? text : "");
    }
    EMBED_CALL(window_palette_rebuild, GuiWindowCtx, .window = window);
    if (value[0] == '\0')
    {
        // A color put back to the scheme's: the setting's entry lasts until the next start, and the scheme's own goes
        // over it here
        const GuiPalette *const scheme =
            EMBED_CALL(gui_palette_scheme.palette, GuiPaletteCfg, .scheme = window_scheme(window));
        if (place < EMBED_CALL(gui_palette_length.name_count, GuiPaletteLengthCfg, .palette = scheme))
        {
            EMBED_CALL(gui_palette_own.name_set, GuiPaletteOwnCfg, .own = &window->palette_own, .at = place,
                       .color = EMBED_CALL(gui_palette_scheme.color, GuiPaletteCfg, .scheme = window_scheme(window),
                                           .at = place));
            EMBED_CALL(window_settings_layout, GuiWindowCtx, .window = window, .on = 1);
        }
    }
    return 1;
}

// theme-image [file]: the PNG image `file` behind the editor in the chosen theme, or in a new theme from the scheme's
// colors. The words of a path with spaces join again, and a path that is not whole starts at the tree's folder. The
// image reads before the theme changes. The image keeps the share of the theme's image before it, else the default
// share. 1, or 0 where the image does not read or the themes are full
EMBED_INLINE int window_theme_image_run(const GuiWindowCtx *args)
{
    GuiWindow *const window = args->window;
    if ((args->count == 0u) || (args->words[0][0] == '\0'))
    {
        return EMBED_CALL(window_words_ask, GuiWindowCtx, .window = window, .name = "theme-image");
    }
    char given[GUI_THEME_IMAGE];
    VerbaLinea words = {given, sizeof(given), 0ULL};
    for (unsigned int at = 0u; at < args->count; at += 1u)
    {
        mmgr_line_put(&words, (at != 0u) ? " " : "");
        mmgr_line_put(&words, args->words[at]);
    }
    char path[GUI_THEME_IMAGE];
    VerbaLinea full = {path, sizeof(path), 0ULL};
    if (mmgr_line_finish(&words) != 0ULL)
    {
        EMBED_CALL(cli_path_join_internal.onto, CliPathJoinCtx, .root = cli_command_line_root(), .path = given,
                   .out = &full);
    }
    if (mmgr_line_finish(&full) == 0ULL)
    {
        char said[CLI_ERR_MSG_MAX_LEN];
        VerbaLinea line = {said, sizeof(said), 0ULL};
        cli_message_put(&(CliMessageCfg){.id = "archive.larger-than-impero-supports",
                                         .out = &line,
                                         .names = (const char *const[]){"name"},
                                         .values = (const char *const[]){args->words[0]},
                                         .count = 1u});
        cli_notice_post(
            &(CliNoticesCfg){.text = (mmgr_line_finish(&line) != 0ULL) ? said : args->words[0], .failed = 1});
        return 0;
    }
    if (!EMBED_CALL(window_theme_image_read, GuiWindowCtx, .window = window, .name = path))
    {
        return 0;
    }
    const GuiTheme *const displayed = EMBED_CALL(window_theme_displayed, GuiWindowCtx, .window_read = window);
    const unsigned int share =
        ((displayed != NULL) && (displayed->image[0] != '\0')) ? displayed->image_share : GUI_THEME_IMAGE_SHARE;
    const unsigned int at = EMBED_CALL(window_theme_own, GuiWindowCtx, .window = window);
    if (at >= window->themes.count)
    {
        cli_notice_post(&(CliNoticesCfg){.text = cli_message("themes.full"), .failed = 1});
        return 0;
    }
    EMBED_CALL(gui_themes_at_image.image_set, GuiThemesAtImageCfg, .themes = &window->themes, .at = at, .image = path,
               .share = share);
    EMBED_CALL(window_themes_save, GuiWindowCtx, .window = window);
    EMBED_CALL(window_palette_rebuild, GuiWindowCtx, .window = window);
    return 1;
}

// theme-image-share <percent>: the share of the chosen theme's image, a whole percent up to 100, with a `%` after it
// or not. A value that does not read asks for the words again. 1, or 0 where it asks
EMBED_INLINE int window_theme_image_share_run(const GuiWindowCtx *args)
{
    GuiWindow *const window = args->window;
    const char *const value = (args->count != 0u) ? args->words[0] : "";
    const unsigned long long size = cellul.len(&(CatenaFinitaCfg){.src = value, .cap = GUI_PREFERENCES_TEXT});
    unsigned long long end = 0ULL;
    const unsigned long long percent =
        EMBED_CALL(cli_text_at_size.number, CliTextAtSizeCfg, .text = value, .at = 0ULL, .size = size, .end = &end);
    if ((end == 0ULL) || ((end != size) && ((end + 1ULL != size) || (value[end] != '%'))) ||
        (percent > GUI_THEME_IMAGE_SHARE_MAX))
    {
        return EMBED_CALL(window_words_ask, GuiWindowCtx, .window = window, .name = "theme-image-share");
    }
    // the percent is at most its max
    EMBED_CALL(gui_themes_at_image.image_set, GuiThemesAtImageCfg, .themes = &window->themes,
               .at = window->theme_chosen, .image = window->theme_displayed.image, .share = (unsigned int)percent);
    EMBED_CALL(window_themes_save, GuiWindowCtx, .window = window);
    EMBED_CALL(window_palette_rebuild, GuiWindowCtx, .window = window);
    return 1;
}

// whether `name` is one of the theme commands the window runs
int window_theme_is(const GuiWindowCtx *args)
{
    static const char *const s_theme_commands[] = {
        "theme-choose", "theme-new",  "theme-delete",      "theme-rename", "theme-export",      "theme-import",
        "theme-color",  "theme-icon", "theme-icon-remove", "theme-image",  "theme-image-share", "theme-image-remove"};
    return EMBED_CALL(window_name_among, GuiWindowCtx, .name = args->name, .words = s_theme_commands,
                      .count = sizeof(s_theme_commands) / sizeof(s_theme_commands[0]));
}

// the theme commands with their `words`, `count` of them: 1 where the command ran, 0 where the window refused it with
// a notice of why
int window_theme_run(const GuiWindowCtx *args)
{
    GuiWindow *const window = args->window;
    const char *const name = args->name;
    if (window->themes.cell == NULL)
    {
        return 0;
    }
    if (EMBED_CALL(window_is, GuiWindowCtx, .name = name, .key = "theme-choose"))
    {
        return EMBED_CALL(window_theme_chosen_run, GuiWindowCtx, .window = window, .words = args->words,
                          .count = args->count);
    }
    if (EMBED_CALL(window_is, GuiWindowCtx, .name = name, .key = "theme-new"))
    {
        return EMBED_CALL(window_theme_new_run, GuiWindowCtx, .window = window);
    }
    if (EMBED_CALL(window_is, GuiWindowCtx, .name = name, .key = "theme-import"))
    {
        return EMBED_CALL(window_theme_import_run, GuiWindowCtx, .window = window);
    }
    if (EMBED_CALL(window_is, GuiWindowCtx, .name = name, .key = "theme-export"))
    {
        EMBED_CALL(window_theme_export_run, GuiWindowCtx, .window = window);
        return 1;
    }
    if (EMBED_CALL(window_is, GuiWindowCtx, .name = name, .key = "theme-color"))
    {
        return EMBED_CALL(window_theme_color_run, GuiWindowCtx, .window = window, .words = args->words,
                          .count = args->count);
    }
    if (EMBED_CALL(window_is, GuiWindowCtx, .name = name, .key = "theme-icon"))
    {
        if ((args->count == 0u) || (args->words[0][0] == '\0'))
        {
            cli_notice_post(&(CliNoticesCfg){.text = cli_message("themes.icon-pattern-needed"), .failed = 1});
            return 0;
        }
        const unsigned int at = EMBED_CALL(window_theme_own, GuiWindowCtx, .window = window);
        EMBED_CALL(gui_themes_at_icon.icon_set, GuiThemesAtIconCfg, .themes = &window->themes, .at = at,
                   .pattern = args->words[0], .mark = (args->count > 1u) ? args->words[1] : "",
                   .color = (args->count > 2u) ? args->words[2] : "");
        EMBED_CALL(window_themes_save, GuiWindowCtx, .window = window);
        EMBED_CALL(window_palette_rebuild, GuiWindowCtx, .window = window);
        return 1;
    }
    if (EMBED_CALL(window_is, GuiWindowCtx, .name = name, .key = "theme-image"))
    {
        return EMBED_CALL(window_theme_image_run, GuiWindowCtx, .window = window, .words = args->words,
                          .count = args->count);
    }
    // the rest change the theme displayed, and the scheme's own colors are no theme of the reader's
    if (window->theme_chosen >= window->themes.count)
    {
        char said[CLI_ERR_MSG_MAX_LEN];
        VerbaLinea line = {said, sizeof(said), 0ULL};
        cli_message_put(&(CliMessageCfg){.id = "window-themes.base-theme",
                                         .out = &line,
                                         .names = (const char *const[]){"name"},
                                         .values = (const char *const[]){GUI_THEME_BASE_NAME},
                                         .count = 1u});
        (void)mmgr_line_finish(&line);
        cli_notice_post(&(CliNoticesCfg){.text = said, .failed = 1});
        return 0;
    }
    if (EMBED_CALL(window_is, GuiWindowCtx, .name = name, .key = "theme-delete"))
    {
        EMBED_CALL(gui_themes_at.remove, GuiThemesAtCfg, .themes = &window->themes, .at = window->theme_chosen);
        EMBED_CALL(window_themes_save, GuiWindowCtx, .window = window);
        EMBED_CALL(window_theme_choose, GuiWindowCtx, .window = window, .at = window->themes.count);
        return 1;
    }
    if (EMBED_CALL(window_is, GuiWindowCtx, .name = name, .key = "theme-rename"))
    {
        char wanted[GUI_THEME_NAME];
        EMBED_CALL(window_words_join, GuiWindowCtx, .words = args->words, .count = args->count, .value_out = wanted);
        const GuiTheme *const displayed = EMBED_CALL(window_theme_displayed, GuiWindowCtx, .window_read = window);
        if ((wanted[0] == '\0') ||
            cellul.eq(&(CatenaFinitaCfg){.src = wanted, .other = displayed->name, .cap = GUI_THEME_NAME}))
        {
            return 1;
        }
        char free_name[GUI_THEME_NAME];
        EMBED_CALL(gui_themes_name.free_name, GuiThemesNameCfg, .themes_read = &window->themes, .name = wanted,
                   .name_out = free_name);
        EMBED_CALL(gui_themes_at_name.rename, GuiThemesAtNameCfg, .themes = &window->themes, .at = window->theme_chosen,
                   .name = free_name);
        EMBED_CALL(window_themes_save, GuiWindowCtx, .window = window);
        EMBED_CALL(window_theme_choose, GuiWindowCtx, .window = window, .at = window->theme_chosen);
        return 1;
    }
    if (EMBED_CALL(window_is, GuiWindowCtx, .name = name, .key = "theme-image-share"))
    {
        return EMBED_CALL(window_theme_image_share_run, GuiWindowCtx, .window = window, .words = args->words,
                          .count = args->count);
    }
    if (EMBED_CALL(window_is, GuiWindowCtx, .name = name, .key = "theme-image-remove"))
    {
        EMBED_CALL(gui_themes_at_image.image_set, GuiThemesAtImageCfg, .themes = &window->themes,
                   .at = window->theme_chosen, .image = "", .share = window->theme_displayed.image_share);
        EMBED_CALL(window_themes_save, GuiWindowCtx, .window = window);
        EMBED_CALL(window_palette_rebuild, GuiWindowCtx, .window = window);
        return 1;
    }
    // theme-icon-remove
    EMBED_CALL(gui_themes_at_icon.icon_remove, GuiThemesAtIconCfg, .themes = &window->themes,
               .at = window->theme_chosen, .pattern = (args->count != 0u) ? args->words[0] : "");
    EMBED_CALL(window_themes_save, GuiWindowCtx, .window = window);
    EMBED_CALL(window_theme_displayed_read, GuiWindowCtx, .window = window);
    window->pending = 1;
    return 1;
}

// whether a setting's text, `true` or `on`, switches on
int window_setting_on(const GuiWindowCtx *args)
{
    return (args->value != NULL) && (EMBED_CALL(window_is, GuiWindowCtx, .name = args->value, .key = "true") ||
                                     EMBED_CALL(window_is, GuiWindowCtx, .name = args->value, .key = "on"));
}
