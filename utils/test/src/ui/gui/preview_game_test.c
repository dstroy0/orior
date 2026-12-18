// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// preview_game_test.c: the preview of a game of reddo2d on a tree of its own, open as a view beside its text. The game
// runs from the text of the view. Its view is one image on a ground, at a whole scale of the view of the game, and its
// bar draws in the image. The next step is due within one step of the game.
//
// The keys go to the editor until a press on the preview gives the focus to the game. Then the game takes each key, and
// a move of the pointer still goes to the editor. A press outside the preview takes the focus back. A text that the
// read refuses shows one run: the path, the line and the reason
#include "../../../../../includes/reddo/reddo2d/answer.h"
#include "../../../../../includes/window/block.h"
#include "../../../../../ui/cli/src/editor/view.h"
#include "../../../../../ui/cli/src/preview/preview_game.h"
#include "../../../../../ui/gui/src/preview.h"
#include "../cli/cli_check.h"

// the color of the view where nothing draws, as the runner clears it
#define CHECK_CLEAR 0xff000000u

static char s_root[CLI_PATH_MAX_LEN];

// a game of a view of 32 by 24 with one full bar from 2, 2 to 30, 10
static const char s_bar[] = "game bar\n"
                            "view 32 24\n"
                            "speed 60\n"
                            "draw_gui draw_healthbar(100 px 2 2 30 10)\n";

// a game with a statement that the grammar does not hold, at the line 3
static const char s_bad[] = "game bad\n"
                            "view 32 24\n"
                            "wobble 3\n";

// the file `relative` of the tree written with `text`
static void file_written(const char *relative, const char *text)
{
    char path[CLI_PATH_MAX_LEN];
    EMBED_CALL(cli_root_internal.full, CliRootCtx, .root = s_root, .relative = relative, .joined = path);
    cli_check(EMBED_CALL(query_path_bytes_size_internal.file_write, QueryPathBytesSizeCtx, .path = path, .bytes = text,
                         .size = cellul.len(&(CatenaFinitaCfg){.src = text, .cap = 1ULL << 20u})),
              relative);
}

// the key of the view of the file `relative`, opened, into `key`, CLI_NAME_MAX_LEN bytes
static const char *view_opened(const char *relative, char *key)
{
    char why_text[CLI_ERR_MSG_MAX_LEN];
    VerbaLinea why = {why_text, sizeof(why_text), 0ULL};
    const int place = cli_view_file_open(s_root, relative, 40u, 120u, NULL, &why);
    cli_check(place >= 0, relative);
    // the place of the view is not negative, as checked
    return ((place >= 0) && cli_view_key(&(CliViewAtCfg){.at = (unsigned int)place, .key_out = key})) ? key : NULL;
}

// the preview stepped for the view `key` in `frame` at `now_ms`
static int stepped(const char *key, const GuiFrame *frame, unsigned long long now_ms)
{
    return EMBED_CALL(cli_preview.step, CliPreviewCfg, .key = key, .now_ms = now_ms, .width_px = frame->preview.width,
                      .height_px = frame->preview.height, .scale = frame->scale);
}

// the first item of the type `type`, copied, with its text copied into `text` of `room` bytes. The type is
// CLI_PREVIEW_ITEM_BLOCK where none has it
static CliPreviewItem item_found(unsigned int type, char *text, unsigned int room)
{
    const unsigned int count = EMBED_CALL(cli_preview_item.count, CliPreviewItemCfg, .at = 0u);
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        const char *read = NULL;
        const CliPreviewItem *const item =
            EMBED_CALL(cli_preview_item.item, CliPreviewItemCfg, .at = at, .text_out = &read);
        if (item->type == type)
        {
            const unsigned int length = (item->length < room) ? item->length : room - 1u;
            memor.cpy(&(MemoriaCfg){.dst = text, .src = read, .bytes = length});
            text[length] = '\0';
            return *item;
        }
    }
    return (CliPreviewItem){.type = CLI_PREVIEW_ITEM_BLOCK};
}

// whether the terminated `text` is `other`
static int text_is(const char *text, const char *other)
{
    return cellul.eq(&(CatenaFinitaCfg){.src = text, .other = other, .cap = CLI_PATH_MAX_LEN + 256u});
}

// whether the game took the input `input`, and the editor none
static int taken(const GuiInput *input)
{
    return EMBED_CALL(cli_preview_game.input, CliPreviewGameCfg, .input = input);
}

static void drawn(GuiRaster *raster, GuiGlyphs *glyphs, const GuiPalette *palette, const GuiFrame *frame)
{
    memor.set(&(MemoriaCfg){.dst = raster->pixels,
                            .val = 0,
                            .bytes = (unsigned long long)raster->width * raster->height * sizeof(GuiColor)});
    EMBED_CALL(gui_preview.draw, GuiPreviewCfg, .raster = raster, .glyphs = glyphs, .palette = palette, .frame = frame);
}

// the pixel of the raster at the place `x`, `y` of the item `item` in the pixels of the view of the game, which is
// `across` pixels wide
static GuiColor view_pixel(const GuiRaster *raster, const GuiFrame *frame, const CliPreviewItem *item,
                           unsigned int across, unsigned int x, unsigned int y)
{
    // the item is inside the preview, the preview is inside the raster, and the scale of the view is above 0
    const unsigned int scale = (unsigned int)item->width / across;
    const unsigned int left = (unsigned int)(frame->preview.x + item->x);
    const unsigned int top = (unsigned int)(frame->preview.y + item->y);
    return raster->pixels[((top + (y * scale) + (scale / 2u)) * raster->width) + left + (x * scale) + (scale / 2u)];
}

int program_main(int word_count, char **words)
{
    (void)word_count;
    (void)words;
    (void)cli_pool_made(CLI_POOL_BYTES);
    cli_check(EMBED_CALL(gui_block_size.init, GuiBlockSizeCfg, .pages = &g_gui_pages, .width = CLI_CHECK_MONITOR_WIDTH,
                         .height = CLI_CHECK_MONITOR_HEIGHT),
              "the block is reserved for the monitor");
    char error_text[1024];
    VerbaLinea why = {error_text, sizeof(error_text), 0ULL};
    GuiGlyphs glyphs;
    if (!EMBED_CALL(gui_glyphs.init, GuiGlyphsCfg, .glyphs = &glyphs, .faces = &g_gui_faces, .err_msg = &why))
    {
        (void)mmgr_line_finish(&why);
        cli_check(0, error_text);
        return cli_on_check();
    }
    const GuiPalette *const palette = EMBED_CALL(gui_palette_scheme.palette, GuiPaletteCfg, .scheme = GUI_SCHEME_DARK);
    GuiFrame frame = {0};
    EMBED_CALL(gui_frame_scale.layout, GuiFrameScaleCfg, .frame = &frame, .width = 1440u, .height = 920u, .scale = 100);
    GuiRaster raster;
    cli_check(EMBED_CALL(gui_block_raster.init, GuiBlockRasterCfg, .raster = &raster, .width = 1440u, .height = 920u),
              "the raster is taken");
    cli_check_folder("preview_game_tree", s_root);
    char games[CLI_PATH_MAX_LEN];
    EMBED_CALL(cli_root_internal.full, CliRootCtx, .root = s_root, .relative = "games", .joined = games);
    (void)EMBED_CALL(query_folder_context_internal.folder_init, QueryFolderContextCtx, .folder = games);
    file_written("games/bar.game", s_bar);
    file_written("games/bad.game", s_bad);
    char key_text[CLI_NAME_MAX_LEN];
    const char *const key = view_opened("games/bar.game", key_text);
    unsigned long long now_ms = 1000ULL;
    EMBED_CALL(cli_preview.mode_set, CliPreviewCfg, .mode_word = "beside");
    EMBED_CALL(gui_frame_displayed.preview, GuiFrameDisplayedCfg, .frame = &frame,
               .displayed = (int)EMBED_CALL(cli_preview.mode_get, CliPreviewCfg, .now_ms = now_ms));
    cli_check(EMBED_CALL(cli_preview.type, CliPreviewCfg, .path = "games/bar.game") == CLI_PREVIEW_GAME,
              "a .game has the preview of a game");
    cli_check(stepped(key, &frame, now_ms), "the first step begins the game and draws");

    char text[CLI_PATH_MAX_LEN + 256u];
    const CliPreviewItem ground = item_found(CLI_PREVIEW_ITEM_BOX, text, sizeof(text));
    const CliPreviewItem view = item_found(CLI_PREVIEW_ITEM_IMAGE, text, sizeof(text));
    const int whole = (view.width / 32) * 32 == view.width;
    cli_check((view.type == CLI_PREVIEW_ITEM_IMAGE) && (view.width >= 32) && whole &&
                  ((view.height * 32) == (view.width * 24)) && (ground.width == view.width),
              "the view of the game is one image on its ground, at a whole scale");

    drawn(&raster, &glyphs, palette, &frame);
    cli_check(view_pixel(&raster, &frame, &view, 32u, 16u, 6u) != CHECK_CLEAR, "the bar of the game draws in the view");
    cli_check(view_pixel(&raster, &frame, &view, 32u, 16u, 20u) == CHECK_CLEAR, "the view under the bar is clear");

    const unsigned long long due = EMBED_CALL(cli_preview_game.deadline_ms, CliPreviewGameCfg, .now_ms = now_ms);
    cli_check((due > now_ms) && (due <= now_ms + 18ULL), "the next step is due within one step of the game");
    cli_check(EMBED_CALL(cli_preview.deadline_ms, CliPreviewCfg, .now_ms = now_ms) == due,
              "the preview is due at the next step, before the next look");

    const GuiInput *const pressed = GUI_KEY_PRESSED_INPUT("A", 0u, 0u);
    cli_check(!taken(pressed) && !taken(&(GuiInput){.type = GUI_INPUT_KEY, .name = "A"}),
              "without the focus the keys go to the editor");
    EMBED_CALL(cli_preview_game.focus, CliPreviewGameCfg, .focused = 1);
    cli_check(EMBED_CALL(cli_preview_game.focused, CliPreviewGameCfg, .focused = 0), "a press on the preview gives it the focus");
    cli_check(taken(pressed) && taken(GUI_KEY_RELEASED_INPUT("A", 0u)) &&
                  taken(&(GuiInput){.type = GUI_INPUT_KEY, .name = "A"}) &&
                  taken(&(GuiInput){.type = GUI_INPUT_TEXT, .text = "a", .size = 1u}),
              "with the focus the game takes each key and each run of text");
    cli_check(!taken(&(GuiInput){.type = GUI_INPUT_MOVED, .x = 4, .y = 4}),
              "with the focus a move of the pointer still goes to the editor");
    EMBED_CALL(cli_preview_game.focus, CliPreviewGameCfg, .focused = 0);
    cli_check(!EMBED_CALL(cli_preview_game.focused, CliPreviewGameCfg, .focused = 0) && !taken(pressed),
              "a press outside the preview takes the focus back");

    char bad_text[CLI_NAME_MAX_LEN];
    const char *const bad = view_opened("games/bad.game", bad_text);
    now_ms += CLI_PREVIEW_LOOK_MS;
    (void)stepped(bad, &frame, now_ms);
    (void)item_found(CLI_PREVIEW_ITEM_TEXT, text, sizeof(text));
    char refusal[CLI_PATH_MAX_LEN + 256u];
    VerbaLinea line = {refusal, sizeof(refusal), 0ULL};
    mmgr_line_put(&line, "games/bad.game:3: ");
    mmgr_line_put(&line, EMBED_CALL(reddo2d_answer.reason, Reddo2dAnswerCfg, .answer = REDDO2D_UNKNOWN, .game = 1u));
    (void)mmgr_line_finish(&line);
    cli_check(text_is(text, refusal) && (EMBED_CALL(cli_preview_item.count, CliPreviewItemCfg, .at = 0u) == 1u),
              "a refusal is one run of the path, the line and the reason");
    cli_check(EMBED_CALL(cli_preview_game.deadline_ms, CliPreviewGameCfg, .now_ms = now_ms) == 0ULL,
              "a game that does not read runs no step");

    (void)EMBED_CALL(cli_preview.show, CliPreviewCfg, .key = NULL);
    raster.pixels = NULL;
    EMBED_CALL(gui_glyphs.free, GuiGlyphsCfg, .glyphs = &glyphs);
    EMBED_CALL(gui_block_size.free, GuiBlockSizeCfg);
    return cli_on_check();
}
