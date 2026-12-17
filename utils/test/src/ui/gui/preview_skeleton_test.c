// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// preview_skeleton_test.c: the preview of a skeleton of reddo2d on a tree of its own, open as a view beside its text.
// The check bakes each text through the store of the servers, as the own check of the servers does. Before a bake
// the preview shows nothing. A bake of a skeleton that reads whole has no diagnostics, and a second bake of the same
// text puts nothing.
//
// With the cursor in no animation, the setup pose stands still under the name of the skeleton. Its frame is an image,
// and its page stands under the name of the page. The bone lies over the frame as a segment from its origin to its tip.
// The frame draws in its red, and the bone in the link color.
//
// The tool row stands over the frame with Rotate and Local lit. A press on a word picks it and lights it in place.
//
// A cursor on the statement of the bone lights the bone in place. A press beside the bone puts the cursor on its
// statement, and a press far from it takes nothing. A drag of the bone with Translate writes its place into its
// statement, and one undo takes back the drag. No frame of the setup pose is due.
//
// A cursor in an animation plays it, and its next frame is due at the end of the duration of the frame. The preview
// is due at the earlier of that and the next look. The step at that time moves the image and the bone.
//
// A cursor in the block of another animation plays that animation. A text that the read refuses shows one run: the
// path, the line and the reason. Its diagnostic is at its line
#include "../../../../../includes/reddo2d/answer.h"
#include "../../../../../includes/window/block.h"
#include "../../../../../ui/cli/src/editor/view.h"
#include "../../../../../ui/cli/src/preview/preview_skeleton.h"
#include "../../../../../ui/cli/src/servers/sheets.h"
#include "../../../../../ui/gui/src/preview.h"
#include "../cli/cli_check.h"

static char s_root[CLI_PATH_MAX_LEN];

// the square of the bake check, with a second animation. The head of `stay` is the line 19, from 1
static const char s_square[] = "skeleton dot\n"
                               "x -8\n"
                               "y -8\n"
                               "size 16 16\n"
                               "fps 2\n"
                               "bone root length 4\n"
                               "slot root.body attachment square\n"
                               "skin default\n"
                               "attachment root.body.square region\n"
                               "rect -4 -4 8 8 color ff0000ff\n"
                               "end\n"
                               "end\n"
                               "animation move\n"
                               "time 0\n"
                               "root.translate(px 0 0)\n"
                               "time 1\n"
                               "root.translate(px 4 0)\n"
                               "end\n"
                               "animation stay\n"
                               "time 0\n"
                               "root.translate(px 0 0)\n"
                               "end\n";

// a skeleton with a statement that the grammar does not hold, at the line 5
static const char s_bad[] = "skeleton bad\n"
                            "size 16 16\n"
                            "fps 2\n"
                            "bone root\n"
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

// The text `text` of the file `relative` baked by the check `run`, as the own check of the servers bakes it. The
// window has no tree, and so the preview names the file by `relative`. Its diagnostics go into `found`, terminated
static void baked(const char *relative, const char *text, unsigned long long run, char *found, unsigned int room)
{
    VerbaLinea out = {found, room, 0ULL};
    EMBED_CALL(cli_servers_sheets.baked, CliServersSheetsCfg, .path = relative, .text = text,
               .size = cellul.len(&(CatenaFinitaCfg){.src = text, .cap = 1ULL << 20u}), .run = run, .out = &out);
    cli_check(mmgr_line_finish(&out) != 0ULL, "the bake writes its diagnostics");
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
static CliPreviewItem item_found(unsigned int type, unsigned int skip, char *text, unsigned int room)
{
    const unsigned int count = EMBED_CALL(cli_preview_item.count, CliPreviewItemCfg, .at = 0u);
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        const char *read = NULL;
        const CliPreviewItem *const item =
            EMBED_CALL(cli_preview_item.item, CliPreviewItemCfg, .at = at, .text_out = &read);
        if ((item->type == type) && (skip == 0u))
        {
            const unsigned int length = (item->length < room) ? item->length : room - 1u;
            memor.cpy(&(MemoriaCfg){.dst = text, .src = read, .bytes = length});
            text[length] = '\0';
            return *item;
        }
        skip -= (item->type == type) ? 1u : 0u;
    }
    return (CliPreviewItem){.type = CLI_PREVIEW_ITEM_BLOCK};
}

// whether the terminated `text` is `other`
static int text_is(const char *text, const char *other)
{
    return cellul.eq(&(CatenaFinitaCfg){.src = text, .other = other, .cap = CLI_PATH_MAX_LEN + 256u});
}

// the view `key`'s input `input` taken
static void view_input(const char *key, const CliViewInput *input)
{
    char why[CLI_ERR_MSG_MAX_LEN];
    VerbaLinea err_msg = {why, sizeof(why), 0ULL};
    cli_check(EMBED_CALL(cli_view_input_table.input, CliViewInputCfg, .key = key, .input = input, .err_msg = &err_msg),
              "the view takes the input");
}

// the text of a view copied into the text of the context, cut at its room
static void text_copied(const CliEachTextLengthCfg *args)
{
    char *const out = (char *)args->context;
    const size_t bytes = (args->length < 1023ULL) ? (size_t)args->length : 1023u;
    memor.cpy(&(MemoriaCfg){.dst = out, .src = args->text, .bytes = bytes});
    out[bytes] = '\0';
}

// whether the text of the view `key` holds `line`
static int view_holds(const char *key, const char *line)
{
    char text[1024];
    text[0] = '\0';
    (void)EMBED_CALL(cli_document_key.text_each, CliDocumentKeyCfg, .key = key, .each = text_copied, .context = text);
    return cellul.has(&(CatenaFinitaCfg){.src = text, .cap = sizeof(text), .other = line});
}

// The drag of the bone `bone` that its press holds, with Translate in the axes World. The frame `first` is the square
// of eight units of the pose
static void drag_checked(const char *key, CliPreviewItem bone, CliPreviewItem first)
{
    const int x = bone.x + (bone.width / 2);
    cli_check(!EMBED_CALL(cli_preview_mark.drag, CliPreviewMarkCfg, .x = x, .y = bone.y + 2),
              "a drag that does not move writes nothing");
    cli_check(EMBED_CALL(cli_preview_mark.drag, CliPreviewMarkCfg, .x = x + (first.width / 2), .y = bone.y + 2) &&
                  view_holds(key, "bone root length 4 x 4 y 0\n"),
              "a drag with Translate writes the new place of the bone at the end of its statement");
    cli_check(EMBED_CALL(cli_preview_mark.drag, CliPreviewMarkCfg, .x = x + first.width, .y = bone.y + 2) &&
                  view_holds(key, "bone root length 4 x 8 y 0\n"),
              "a later move writes each value again in its place");
    const CliViewInput undo = {.type = CLI_VIEW_KEY, .name = "undo"};
    view_input(key, &undo);
    cli_check(view_holds(key, "bone root length 4\n"), "one undo takes back the whole drag");
}

static void drawn(GuiRaster *raster, GuiGlyphs *glyphs, const GuiPalette *palette, const GuiFrame *frame)
{
    memor.set(&(MemoriaCfg){.dst = raster->pixels,
                            .val = 0,
                            .bytes = (unsigned long long)raster->width * raster->height * sizeof(GuiColor)});
    EMBED_CALL(gui_preview.draw, GuiPreviewCfg, .raster = raster, .glyphs = glyphs, .palette = palette, .frame = frame);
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
    cli_check_folder("preview_skeleton_tree", s_root);
    char skel[CLI_PATH_MAX_LEN];
    EMBED_CALL(cli_root_internal.full, CliRootCtx, .root = s_root, .relative = "skel", .joined = skel);
    (void)EMBED_CALL(query_folder_context_internal.folder_init, QueryFolderContextCtx, .folder = skel);
    file_written("skel/dot.skeleton", s_square);
    file_written("skel/bad.skeleton", s_bad);
    char key_text[CLI_NAME_MAX_LEN];
    const char *const key = view_opened("skel/dot.skeleton", key_text);
    unsigned long long now_ms = 1000ULL;
    EMBED_CALL(cli_preview.mode_set, CliPreviewCfg, .mode_word = "beside");
    EMBED_CALL(gui_frame_displayed.preview, GuiFrameDisplayedCfg, .frame = &frame,
               .displayed = (int)EMBED_CALL(cli_preview.mode_get, CliPreviewCfg, .now_ms = now_ms));
    cli_check(EMBED_CALL(cli_preview.type, CliPreviewCfg, .path = "skel/dot.skeleton") == CLI_PREVIEW_SKELETON,
              "a .skeleton has the preview of a skeleton");
    (void)stepped(key, &frame, now_ms);
    cli_check(EMBED_CALL(cli_preview_item.count, CliPreviewItemCfg, .at = 0u) == 0u,
              "before the bake the preview shows nothing");
    char found[4096];
    baked("skel/dot.skeleton", s_square, 1ULL, found, sizeof(found));
    cli_check(text_is(found, "[]"), "a skeleton that reads whole has no diagnostics");
    const unsigned long long count = cli_servers_sheets_count();
    baked("skel/dot.skeleton", s_square, 2ULL, found, sizeof(found));
    cli_check((cli_servers_sheets_count() == count) && text_is(found, "[]"), "a second bake of the text puts nothing");
    now_ms += 1ULL;
    cli_check(stepped(key, &frame, now_ms), "the step after the bake sets the skeleton out");

    char text[CLI_PATH_MAX_LEN + 256u];
    const CliPreviewItem title = item_found(CLI_PREVIEW_ITEM_TEXT, 0u, text, sizeof(text));
    cli_check(text_is(text, "dot") && (title.y >= 0), "with the cursor in no animation the setup pose stands");
    const CliPreviewItem first = item_found(CLI_PREVIEW_ITEM_IMAGE, 0u, text, sizeof(text));
    cli_check((first.type == CLI_PREVIEW_ITEM_IMAGE) && (first.width > 0) && (first.height > 0),
              "the frame is an image item");
    const CliPreviewItem page = item_found(CLI_PREVIEW_ITEM_IMAGE, 1u, text, sizeof(text));
    char page_name[CLI_PATH_MAX_LEN + 256u];
    (void)item_found(CLI_PREVIEW_ITEM_TEXT, 8u, page_name, sizeof(page_name));
    cli_check(text_is(page_name, "dot.png") && (page.type == CLI_PREVIEW_ITEM_IMAGE), "the page stands under its name");

    const CliPreviewItem bone = item_found(CLI_PREVIEW_ITEM_SEGMENT, 0u, text, sizeof(text));
    cli_check((bone.x == first.x + (first.width / 2)) && (bone.y == first.y + (first.height / 2)) &&
                  (bone.width == first.width / 2) && (bone.height == 0) && (bone.role == CLI_PREVIEW_ROLE_LINK) &&
                  (bone.line == 6u),
              "the bone lies over the frame from its origin to its tip, in the role of a link");

    drawn(&raster, &glyphs, palette, &frame);
    // a quarter of the way into the frame is inside the raster, as the preview is, and off the bone
    const unsigned int quarter_x = (unsigned int)(frame.preview.x + first.x + (first.width / 4));
    const unsigned int quarter_y = (unsigned int)(frame.preview.y + first.y + (first.height / 4));
    cli_check(raster.pixels[(quarter_y * raster.width) + quarter_x] == 0xffff0000u, "the frame draws in its red");
    // the middle of the bone is inside the raster, as the frame is
    const unsigned int bone_x = (unsigned int)(frame.preview.x + bone.x + (bone.width / 2));
    const unsigned int bone_y = (unsigned int)(frame.preview.y + bone.y);
    cli_check(raster.pixels[(bone_y * raster.width) + bone_x] == palette->link, "the bone draws in the link color");

    const CliPreviewItem rotate = item_found(CLI_PREVIEW_ITEM_TEXT, 1u, text, sizeof(text));
    cli_check(text_is(text, "Rotate") && (rotate.role == CLI_PREVIEW_ROLE_HERE) && (rotate.y > title.y) &&
                  (rotate.y + rotate.height <= first.y),
              "the tool row stands over the frame, with Rotate lit");
    const CliPreviewItem local = item_found(CLI_PREVIEW_ITEM_TEXT, 5u, text, sizeof(text));
    cli_check(text_is(text, "Local") && (local.role == CLI_PREVIEW_ROLE_HERE) && (local.x > rotate.x),
              "the axes follow the tools, with Local lit");
    CliPreviewOpen open;
    const CliPreviewItem translate = item_found(CLI_PREVIEW_ITEM_TEXT, 2u, text, sizeof(text));
    cli_check(EMBED_CALL(cli_preview_mark.press, CliPreviewMarkCfg, .x = translate.x + 2, .y = translate.y + 2,
                         .open_out = &open) == CLI_PREVIEW_OPEN_TOOL,
              "a press on a word of the tool row picks it");
    cli_check((item_found(CLI_PREVIEW_ITEM_TEXT, 2u, text, sizeof(text)).role == CLI_PREVIEW_ROLE_HERE) &&
                  (item_found(CLI_PREVIEW_ITEM_TEXT, 1u, text, sizeof(text)).role == CLI_PREVIEW_ROLE_LINK),
              "Translate is lit in place, and Rotate goes out");
    const CliPreviewItem world = item_found(CLI_PREVIEW_ITEM_TEXT, 7u, text, sizeof(text));
    cli_check(text_is(text, "World") &&
                  (EMBED_CALL(cli_preview_mark.press, CliPreviewMarkCfg, .x = world.x + 2, .y = world.y + 2,
                              .open_out = &open) == CLI_PREVIEW_OPEN_TOOL) &&
                  (item_found(CLI_PREVIEW_ITEM_TEXT, 7u, text, sizeof(text)).role == CLI_PREVIEW_ROLE_HERE) &&
                  (item_found(CLI_PREVIEW_ITEM_TEXT, 5u, text, sizeof(text)).role == CLI_PREVIEW_ROLE_LINK) &&
                  (item_found(CLI_PREVIEW_ITEM_TEXT, 2u, text, sizeof(text)).role == CLI_PREVIEW_ROLE_HERE),
              "a press on World picks the axes and keeps the tool");

    const CliViewInput on_bone = {.type = CLI_VIEW_POSITION, .row = 5ULL, .column = 0ULL};
    view_input(key, &on_bone);
    cli_check(stepped(key, &frame, now_ms), "a cursor moved onto the statement of a bone draws anew");
    const CliPreviewItem lit = item_found(CLI_PREVIEW_ITEM_SEGMENT, 0u, text, sizeof(text));
    cli_check((lit.role == CLI_PREVIEW_ROLE_HERE) && (lit.x == bone.x),
              "the bone whose statement holds the cursor is lit in place");
    const CliViewInput off_bone = {.type = CLI_VIEW_POSITION, .row = 0ULL, .column = 0ULL};
    view_input(key, &off_bone);
    cli_check(stepped(key, &frame, now_ms), "a cursor moved off the bone draws anew");
    cli_check(EMBED_CALL(cli_preview_mark.press, CliPreviewMarkCfg, .x = bone.x + (bone.width / 2), .y = bone.y + 2,
                         .open_out = &open) == CLI_PREVIEW_OPEN_LINE,
              "a press beside a bone takes the bone");
    CliPosition cursor = {0ULL, 0ULL};
    (void)EMBED_CALL(cli_view_cursor_table.cursor, CliViewCursorCfg, .key = key, .cursor = &cursor);
    cli_check((open.line == 5ULL) && (cursor.line == 5ULL), "the press puts the cursor on the statement of the bone");
    drag_checked(key, bone, first);
    cli_check(EMBED_CALL(cli_preview_mark.press, CliPreviewMarkCfg, .x = bone.x + (bone.width / 2), .y = bone.y + 40,
                         .open_out = &open) == CLI_PREVIEW_OPEN_NONE,
              "a press far from every bone takes none");
    cli_check(stepped(key, &frame, now_ms) &&
                  (item_found(CLI_PREVIEW_ITEM_SEGMENT, 0u, text, sizeof(text)).role == CLI_PREVIEW_ROLE_HERE),
              "the step after the press lights the bone");
    cli_check(EMBED_CALL(cli_preview_skeleton.deadline_ms, CliPreviewSkeletonCfg, .now_ms = now_ms) == 0ULL,
              "no frame of the setup pose is due");

    const CliViewInput in_move = {.type = CLI_VIEW_POSITION, .row = 13ULL, .column = 0ULL};
    view_input(key, &in_move);
    cli_check(stepped(key, &frame, now_ms), "a cursor moved into an animation draws anew");
    (void)item_found(CLI_PREVIEW_ITEM_TEXT, 0u, text, sizeof(text));
    cli_check(text_is(text, "move"), "a cursor in an animation plays it");
    const unsigned long long due =
        EMBED_CALL(cli_preview_skeleton.deadline_ms, CliPreviewSkeletonCfg, .now_ms = now_ms);
    cli_check(due == now_ms + 500ULL, "the next frame is due at the end of the duration of the frame");
    cli_check(EMBED_CALL(cli_preview.deadline_ms, CliPreviewCfg, .now_ms = now_ms) == 1000ULL + CLI_PREVIEW_LOOK_MS,
              "the next look comes first where it is before the next frame");
    cli_check(!stepped(key, &frame, due - 1ULL), "before the next frame nothing moves");
    cli_check(stepped(key, &frame, due), "the step at that time draws anew");
    const CliPreviewItem second = item_found(CLI_PREVIEW_ITEM_IMAGE, 0u, text, sizeof(text));
    cli_check(second.x > first.x, "the next frame moves the image across");
    const CliPreviewItem moved = item_found(CLI_PREVIEW_ITEM_SEGMENT, 0u, text, sizeof(text));
    cli_check((moved.x > bone.x) && (moved.width == bone.width), "the next frame moves the bone across with it");

    const CliViewInput placed = {.type = CLI_VIEW_POSITION, .row = 19ULL, .column = 0ULL};
    view_input(key, &placed);
    now_ms = due + 1ULL;
    cli_check(stepped(key, &frame, now_ms), "a cursor moved into another animation draws anew");
    (void)item_found(CLI_PREVIEW_ITEM_TEXT, 0u, text, sizeof(text));
    cli_check(text_is(text, "stay"), "the animation that holds the cursor plays");

    char bad_text[CLI_NAME_MAX_LEN];
    const char *const bad = view_opened("skel/bad.skeleton", bad_text);
    baked("skel/bad.skeleton", s_bad, 1ULL, found, sizeof(found));
    cli_check(EMBED_CALL(cellul.has, CatenaFinitaCfg, .src = found, .cap = sizeof(found),
                         .other = "{\"range\":{\"start\":{\"line\":4,\"character\":0}"),
              "the diagnostic of a refusal is at its line");
    now_ms += CLI_PREVIEW_LOOK_MS;
    (void)stepped(bad, &frame, now_ms);
    (void)item_found(CLI_PREVIEW_ITEM_TEXT, 0u, text, sizeof(text));
    char refusal[CLI_PATH_MAX_LEN + 256u];
    VerbaLinea line = {refusal, sizeof(refusal), 0ULL};
    mmgr_line_put(&line, "skel/bad.skeleton:5: ");
    mmgr_line_put(&line, EMBED_CALL(reddo2d_answer.reason, Reddo2dAnswerCfg, .answer = REDDO2D_UNKNOWN));
    (void)mmgr_line_finish(&line);
    cli_check(text_is(text, refusal) && (EMBED_CALL(cli_preview_item.count, CliPreviewItemCfg, .at = 0u) == 1u),
              "a refusal is one run of the path, the line and the reason");

    raster.pixels = NULL;
    EMBED_CALL(gui_glyphs.free, GuiGlyphsCfg, .glyphs = &glyphs);
    EMBED_CALL(gui_block_size.free, GuiBlockSizeCfg);
    return cli_on_check();
}
