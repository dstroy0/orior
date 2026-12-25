// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// skeleton_editor_test.c: the skeleton editor of a .skeleton on a tree of its own, open as a view of the work over its
// text. The check bakes the text through the store of the servers, as the own check of the servers does. Before a
// bake the editor shows no frame.
//
// After the bake, the setup pose stands in the middle of the viewport at the zoom of 8. The frame draws in its red,
// and the bone over it in the link color. The bone whose statement holds the cursor draws in the signal color.
//
// The main toolbar stands at the foot, with Rotate and Local on the ground of the selection. A press on Translate picks
// it, and a press on World picks the axes and keeps the tool.
//
// The tree stands at the right. It holds the bone, its slot and the attachment of the slot, then the groups. The row
// whose statement holds the cursor is lit, and a press on a row puts the cursor on its statement.
//
// A press beside the bone puts the cursor on its statement. A drag of the bone with Translate writes its place into
// its statement, and one undo takes back the drag. A press far from the bone takes nothing. The keys that edit a text
// do nothing, and each other key passes on.
//
// Animate shows the animation of the square at its frames, and the controls of the playback move the frame on show or
// play it. The Dopesheet shows the keys of the animation, and a press on a key selects it. A drag of a key moves or
// copies it, and a double press or Delete deletes it. In animate mode a drag of a bone is a change that no key holds.
// K, Auto Key and the key buttons key it.
//
// The keys of Spine pick the tools. The Pose tool turns a bone, or a chain of selected bones, to the pointer. A path
// and a `boundingbox` draw over the frame.
//
// The tab Graph shows the curves of the bone of the cursor in a plot, and keeps the selection of the Dopesheet. A text
// that the read refuses shows its refusal
#include "../../../../../includes/develop/editor/view.h"
#include "../../../../../includes/program/command_line/command_line.h"
#include "../../../../../includes/reddo/reddo2d/edit_tree.h"
#include "../../../../../includes/window/block.h"
#include "../../../../../includes/window/input_event.h"
#include "../../../../../includes/window/tree_rows.h"
#include "../../../../../ui/r2d/r2d.h"
#include "../../../../../ui/r2d/r2d_icons.h"
#include "../../../../../ui/r2d/skeleton/skeleton_editor.h"
#include "../../../../../ui/r2d/skeleton/skeleton_ground.h"
#include "../../../../../ui/r2d/view/consoleview.h"
#include "../../../../../ui/r2d/view/skeletonview.h"
#include "../../../../../ui/r2d/view/skeletonview_internal.h"
#include "../../../../../ui/r2d/view/viewpanels.h"
#include "../cli/cli_check.h"

// The editor of the check gives no text of r2d, and thus a text is a failure
void r2d_said(const R2dCfg *args)
{
    cli_check(0, args->text);
}

// The editor of the check refuses nothing of r2d, and thus a refusal is a failure. The answer is 1, as main.c gives it
int r2d_refused(const R2dCfg *args)
{
    cli_check(0, args->text);
    return 1;
}

// The view as one read of the editor gives it. The searches of the check find each part in it, and an input makes it
// old
static R2dSkeletonEditorShown s_looked_shown;
static SkeletonviewLaid s_looked_laid;
static WorkCfg s_looked;

// the view read for the calls of part_looked that follow, with no input between
static void view_looked(const Work *work, const WindowFrame *frame)
{
    s_looked = (WorkCfg){.work_read = work, .frame = frame, .rect = frame->editor, .table = work->open};
    EMBED_CALL(skeletonview_read, SkeletonviewCtx, .work = &s_looked, .shown_out = &s_looked_shown,
               .laid_out = &s_looked_laid);
}

// the part of the view at the place `x`, `y`, as window_work.hit answers it
static unsigned int part_looked(int x, int y)
{
    unsigned int index = WORK_NOTHING;
    WorkCfg at = s_looked;
    at.x = x;
    at.y = y;
    at.index_out = &index;
    return EMBED_CALL(skeletonview_found, SkeletonviewCtx, .work = &at, .shown = &s_looked_shown,
                      .laid = &s_looked_laid)
               ? index
               : WORK_NOTHING;
}

static char s_root[PATH_MAX_LEN];

// a time past the delay of a drag in the tree, in milliseconds
#define DRAG_WAIT_MS 260ULL

// A square of eight units on a frame of sixteen, with a bone of four units from its middle. Its statement is the line
// 6, from 1. The animation turn turns the bone a half turn in a second. Thus its second frame turns the bone a quarter
// turn. The statement of the animation is the line 13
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
                               "animation turn\n"
                               "time 0\n"
                               "root.rotate(deg 0)\n"
                               "time 1\n"
                               "root.rotate(deg 180)\n"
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
    char path[PATH_MAX_LEN];
    EMBED_CALL(root_internal.full, JupyterRootCtx, .root = s_root, .relative = relative, .joined = path);
    cli_check(EMBED_CALL(query_path_bytes_size_internal.file_write, QueryPathBytesSizeCtx, .path = path, .bytes = text,
                         .size = cellul.len(&(CatenaFinitaCfg){.src = text, .cap = 1ULL << 20u})),
              relative);
}

// The text `text` of the file `relative` baked by the bake `run`, as r2d bakes it. The window has no tree, and so the
// store names the file by `relative`
static void baked(const char *relative, const char *text, unsigned long long run)
{
    EMBED_CALL(r2d_sheets.baked, CliServersSheetsCfg, .path = relative, .text = text,
               .size = cellul.len(&(CatenaFinitaCfg){.src = text, .cap = 1ULL << 20u}), .run = run);
}

// the key of the view of the file `relative`, opened, into `key`, NAME_MAX_LEN bytes
static const char *view_opened(const char *relative, char *key)
{
    char why_text[ERR_MSG_MAX_LEN];
    VerbaLinea why = {why_text, sizeof(why_text), 0ULL};
    const int place = view_file_open(s_root, relative, 40u, 120u, NULL, &why);
    cli_check(place >= 0, relative);
    // the place of the view is not negative, as checked
    return ((place >= 0) && editor_view_key(&(ViewAtCfg){.at = (unsigned int)place, .key_out = key})) ? key : NULL;
}

// the view `key` closed, which gives its place back
static void view_ended(const char *key)
{
    char own[NAME_MAX_LEN];
    unsigned int at = 0u;
    while (editor_view_key(&(ViewAtCfg){.at = at, .key_out = own}) &&
           !EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = own, .other = key, .cap = NAME_MAX_LEN))
    {
        at += 1u;
    }
    view_file_close(&(ViewAtCfg){.at = at});
}

// the view `key`'s input `input` taken
static void view_input(const char *key, const ViewInput *input)
{
    char why[ERR_MSG_MAX_LEN];
    VerbaLinea err_msg = {why, sizeof(why), 0ULL};
    cli_check(EMBED_CALL(view_input_table.input, ViewInputCfg, .key = key, .input = input, .err_msg = &err_msg),
              "the view takes the input");
}

// the bytes of a copy of the text of a view
#define CHECK_COPY 2048u

// the text of a view copied into the text of the context, cut at its room
static void text_copied(const EachTextLengthCfg *args)
{
    char *const out = (char *)args->context;
    const size_t bytes = (args->length < (CHECK_COPY - 1u)) ? (size_t)args->length : (CHECK_COPY - 1u);
    memor.cpy(&(MemoriaCfg){.dst = out, .src = args->text, .bytes = bytes});
    out[bytes] = '\0';
}

// whether the text of the view `key` holds `line`. The text clears first. Thus no text of an earlier read stays past
// the end of this one
static int view_holds(const char *key, const char *line)
{
    char text[CHECK_COPY];
    memor.set(&(MemoriaCfg){.dst = text, .val = 0, .bytes = sizeof(text)});
    (void)EMBED_CALL(document_key.text_each, DocumentKeyCfg, .key = key, .each = text_copied, .context = text);
    const size_t length = cellul.len(&(CatenaFinitaCfg){.src = line, .cap = sizeof(text)});
    return cellul.has(&(CatenaFinitaCfg){
        .src = text, .cap = sizeof(text), .other = line, .other_cap = length + 1u, .other_len = length});
}

// the editor shown on the view `key` of the file `relative`, and stepped
static int editor_stepped(const char *key, const char *relative)
{
    EMBED_CALL(r2d_skeleton_editor.shown, R2dSkeletonEditorCfg, .key = key, .root = command_line_root(),
               .path = relative);
    return EMBED_CALL(r2d_skeleton_editor.step, R2dSkeletonEditorCfg, .key = key);
}

// the raster cleared and the view drawn over it
static void drawn(Raster *raster, const Work *work, const WindowFrame *frame, const Palette *palette)
{
    memor.set(&(MemoriaCfg){
        .dst = raster->pixels, .val = 0, .bytes = (unsigned long long)raster->width * raster->height * sizeof(Color)});
    EMBED_CALL(window_work.draw, WorkCfg, .work_read = work, .frame = frame, .raster = raster, .palette = palette);
}

// the pixel at x, y of the raster, both inside it
static Color pixel_at(const Raster *raster, int x, int y)
{
    // the places of the check are inside the raster, and so not negative
    return raster->pixels[((unsigned int)y * raster->width) + (unsigned int)x];
}

// the body of the panel `panel` of the view, with the Animation panel in animate mode alone
static Rect panel_body(const WindowFrame *frame, unsigned int panel)
{
    R2dSkeletonEditorShown shown;
    EMBED_CALL(r2d_skeleton_editor.view, R2dSkeletonEditorCfg, .shown_out = &shown);
    const WorkCfg work = {.frame = frame, .rect = frame->editor};
    R2dViewPanels laid;
    EMBED_CALL(r2d_view_panels.laid, R2dViewPanelsCfg, .work = &work, .laid_out = &laid,
               .shows = R2D_SKELETONVIEW_PANELS(shown.mode));
    return laid.body[panel];
}

// the place of the rows of the tree, under the row of the search box
static Rect tree_body(const WindowFrame *frame)
{
    const Rect body = panel_body(frame, R2D_PANEL_HIERARCHY);
    return (Rect){body.x, body.y + R2D_SKELETONVIEW_ROW, body.width, body.height - R2D_SKELETONVIEW_ROW};
}

// A drag of the space that sizes the Hierarchy makes it 40 pixels wider, and the drag back makes it as it was. The
// Scene keeps its least side however far the drag goes. A move after the release sizes nothing
static void panels_checked(Work *work, const WindowFrame *frame)
{
    const Rect tree = panel_body(frame, R2D_PANEL_HIERARCHY);
    const int x = tree.x + tree.width + 1;
    const int y = tree.y + 100;
    const unsigned int index = EMBED_CALL(window_work.hit, WorkCfg, .work_read = work, .frame = frame, .x = x, .y = y);
    cli_check((tree.width == R2D_PANEL_HIERARCHY_WIDTH) && (index == R2D_PANEL_SPACES + R2D_PANEL_HIERARCHY),
              "the space at the right of the Hierarchy sizes it");
    (void)EMBED_CALL(window_work.press, WorkCfg, .work = work, .frame = frame, .index = index, .x = x, .y = y);
    (void)EMBED_CALL(window_work.moved, WorkCfg, .work = work, .frame = frame, .x = x + 40, .y = y);
    const int wider = panel_body(frame, R2D_PANEL_HIERARCHY).width;
    (void)EMBED_CALL(window_work.moved, WorkCfg, .work = work, .frame = frame, .x = x + 4000, .y = y);
    const int scene = panel_body(frame, R2D_PANEL_SCENE).width;
    (void)EMBED_CALL(window_work.moved, WorkCfg, .work = work, .frame = frame, .x = x, .y = y);
    EMBED_CALL(window_work.released, WorkCfg, .work = work, .frame = frame);
    (void)EMBED_CALL(window_work.moved, WorkCfg, .work = work, .frame = frame, .x = x + 40, .y = y);
    cli_check((wider == tree.width + 40) && (scene == R2D_PANEL_SCENE_LEAST) &&
                  (panel_body(frame, R2D_PANEL_HIERARCHY).width == tree.width),
              "a drag sizes the Hierarchy, the Scene keeps its least side, and the release ends the drag");
}

// The box of the frame at the zoom of 8, in the middle of the viewport over the toolbar and left of the tree. The
// frame is sixteen units a side
static Rect box_placed(const WindowFrame *frame)
{
    const Rect rect = panel_body(frame, R2D_PANEL_SCENE);
    const int width = rect.width;
    const int height = rect.height - R2D_SKELETONVIEW_TOOLBAR;
    return (Rect){rect.x + ((width - 128) / 2), rect.y + ((height - 128) / 2), 128, 128};
}

// The tree of the square: the bone, its slot one deeper, and the attachment of the slot one deeper again. Then the
// groups, with the skin under Skins and the `slot` under Draw Order. The row of the bone stands on the ground of the
// selection while the cursor is on its statement. A press on the row of the slot puts the cursor on its statement. A
// press on a group with no records ends the selection
static void tree_checked(Raster *raster, Work *work, const WindowFrame *frame, const Palette *palette, const char *key)
{
    R2dSkeletonEditorShown shown;
    EMBED_CALL(r2d_skeleton_editor.view, R2dSkeletonEditorCfg, .shown_out = &shown);
    cli_check((shown.rows == 13u) && (shown.tree[0].kind == REDDO2D_TREE_BONE) && (shown.tree[0].line == 6u) &&
                  cellul.eq(&(CatenaFinitaCfg){.src = shown.tree[0].name, .other = "root", .cap = 8ULL}) &&
                  (shown.tree[1].kind == REDDO2D_TREE_SLOT) && (shown.tree[1].depth == 1u) &&
                  cellul.eq(&(CatenaFinitaCfg){.src = shown.tree[1].name, .other = "body", .cap = 8ULL}) &&
                  (shown.tree[2].kind == REDDO2D_TREE_ATTACHMENT) && (shown.tree[2].depth == 2u) &&
                  (shown.tree[3].kind == REDDO2D_TREE_GROUP) && (shown.tree[3].line == 0u) &&
                  (shown.tree[4].kind == REDDO2D_TREE_GROUP) && (shown.tree[5].kind == REDDO2D_TREE_DRAWN) &&
                  (shown.tree[6].kind == REDDO2D_TREE_GROUP) && (shown.tree[7].kind == REDDO2D_TREE_SKIN),
              "the tree holds the bone, its slot and attachment, then the groups with the skin under Skins and the "
              "slot under Draw Order");
    const Rect rect = tree_body(frame);
    const int tree_x = rect.x;
    const int row_y = rect.y + (R2D_SKELETONVIEW_ROW / 2);
    cli_check((EMBED_CALL(window_work.hit, WorkCfg, .work_read = work, .frame = frame, .x = tree_x + 40, .y = row_y) ==
               R2D_SKELETONVIEW_ROWS) &&
                  (EMBED_CALL(window_work.hit, WorkCfg, .work_read = work, .frame = frame, .x = tree_x + 40,
                              .y = row_y + R2D_SKELETONVIEW_ROW) == R2D_SKELETONVIEW_ROWS + 1u),
              "the tree stands in the Hierarchy at the left, a row of it under each pixel");
    const ViewInput on_bone = {.type = VIEW_POSITION, .row = 5ULL, .column = 0ULL};
    view_input(key, &on_bone);
    drawn(raster, work, frame, palette);
    cli_check((pixel_at(raster, tree_x + rect.width - 2, row_y) == palette->selection_idle) &&
                  (pixel_at(raster, tree_x + rect.width - 2, row_y + R2D_SKELETONVIEW_ROW) == palette->surface),
              "the row whose statement holds the cursor stands on the ground of a current row");
    Position cursor = {0ULL, 0ULL};
    cli_check((EMBED_CALL(window_work.press, WorkCfg, .work = work, .frame = frame,
                          .index = R2D_SKELETONVIEW_ROWS + 1u) == (int)WORK_CURSOR) &&
                  EMBED_CALL(view_cursor_table.cursor, ViewCursorCfg, .key = key, .cursor = &cursor) &&
                  (cursor.line == 6ULL),
              "a press on the row of the slot puts the cursor on its statement");
    cli_check((EMBED_CALL(window_work.press, WorkCfg, .work = work, .frame = frame,
                          .index = R2D_SKELETONVIEW_ROWS + 3u) == (int)WORK_CURSOR) &&
                  (EMBED_CALL(window_work.press, WorkCfg, .work = work, .frame = frame,
                              .index = R2D_SKELETONVIEW_ROWS + 13u) == (int)WORK_TAKEN),
              "a press on a group with no records ends the selection, and one past the last row takes nothing");
    (void)EMBED_CALL(window_work.wheel, WorkCfg, .work = work, .frame = frame, .x = tree_x + 20, .y = row_y, .rows = 3);
    cli_check(work->scroll == 0u, "a tree whose rows all show does not scroll");
    const ViewInput off_bone = {.type = VIEW_POSITION, .row = 0ULL, .column = 0ULL};
    view_input(key, &off_bone);
}

// The drag of the bone from its middle at `x`, `y`, with Translate in the axes World. One unit of the pose is eight
// pixels
static void drag_checked(Work *work, const WindowFrame *frame, const char *key, int x, int y)
{
    cli_check(EMBED_CALL(window_work.moved, WorkCfg, .work = work, .frame = frame, .x = x, .y = y) == WORK_TAKEN,
              "a drag that does not move writes nothing");
    cli_check(
        (EMBED_CALL(window_work.moved, WorkCfg, .work = work, .frame = frame, .x = x + 32, .y = y) == WORK_EDITED) &&
            view_holds(key, "bone root length 4 x 4 y 0\n"),
        "a drag with Translate writes the new place of the bone at the end of its statement");
    cli_check(
        (EMBED_CALL(window_work.moved, WorkCfg, .work = work, .frame = frame, .x = x + 64, .y = y) == WORK_EDITED) &&
            view_holds(key, "bone root length 4 x 8 y 0\n"),
        "a later move writes each value again in its place");
    EMBED_CALL(window_work.released, WorkCfg, .work = work, .frame = frame, .x = x + 64, .y = y);
    const ViewInput undo = {.type = EDITOR_VIEW_KEY, .name = "undo"};
    view_input(key, &undo);
    cli_check(view_holds(key, "bone root length 4\n"), "one undo takes back the whole drag");
}

// The main toolbar: Pose first, a pad in from the left of the view, as Spine puts it. Then Rotate and Local lit, then
// a press on Translate and one on World
static void toolbar_checked(Raster *raster, Work *work, const WindowFrame *frame, const Palette *palette)
{
    const Rect rect = panel_body(frame, R2D_PANEL_SCENE);
    const int bar_y = rect.y + rect.height - R2D_SKELETONVIEW_TOOLBAR;
    const int pose_x = rect.x + R2D_SKELETONVIEW_PAD + 1;
    const int word_y = bar_y + R2D_SKELETONVIEW_GAP + 1;
    int rotate_x = pose_x;
    // the walk along the row stops at the first pixel of Rotate
    while ((rotate_x < rect.x + rect.width) && (EMBED_CALL(window_work.hit, WorkCfg, .work_read = work, .frame = frame,
                                                           .x = rotate_x, .y = word_y) != R2D_SKELETONVIEW_WORD))
    {
        rotate_x += 1;
    }
    cli_check((EMBED_CALL(window_work.hit, WorkCfg, .work_read = work, .frame = frame, .x = pose_x, .y = word_y) ==
               R2D_SKELETONVIEW_POSING) &&
                  (rotate_x < rect.x + rect.width),
              "the first word of the toolbar is Pose, and Rotate follows it");
    drawn(raster, work, frame, palette);
    cli_check(pixel_at(raster, rotate_x, word_y) == palette->selection, "Rotate stands on the ground of the selection");
    cli_check((EMBED_CALL(palette_foreground.contrast, PaletteForegroundCfg, .foreground_color = palette->text,
                          .back = palette->selection, .background_fill = palette->surface) >= 45u) &&
                  (EMBED_CALL(palette_foreground.contrast, PaletteForegroundCfg, .foreground_color = palette->text,
                              .back = palette->selection_idle, .background_fill = palette->surface) >= 45u),
              "the text on both grounds of the selection has a contrast of 4.5 at least");
    cli_check(EMBED_CALL(palette_foreground.contrast, PaletteForegroundCfg, .foreground_color = palette->well,
                         .back = palette->dot_stopping, .background_fill = palette->surface) >= 45u,
              "the text on the orange ground has a contrast of 4.5 at least");
    (void)EMBED_CALL(window_work.press, WorkCfg, .work = work, .frame = frame, .index = R2D_SKELETONVIEW_WORD + 1u);
    R2dSkeletonEditorShown shown;
    EMBED_CALL(r2d_skeleton_editor.view, R2dSkeletonEditorCfg, .shown_out = &shown);
    drawn(raster, work, frame, palette);
    cli_check((shown.tool == 1u) && (shown.axes == 0u) && (pixel_at(raster, rotate_x, word_y) == palette->surface),
              "a press on Translate picks it, and Rotate goes out");
    (void)EMBED_CALL(window_work.press, WorkCfg, .work = work, .frame = frame,
                     .index = R2D_SKELETONVIEW_WORD + R2D_SKELETONVIEW_TOOLS + 2u);
    EMBED_CALL(r2d_skeleton_editor.view, R2dSkeletonEditorCfg, .shown_out = &shown);
    cli_check((shown.tool == 1u) && (shown.axes == 2u), "a press on World picks the axes and keeps the tool");
}

// the answer of a press on the part `index` of the view
static int pressed(Work *work, const WindowFrame *frame, unsigned int index)
{
    return EMBED_CALL(window_work.press, WorkCfg, .work = work, .frame = frame, .index = index);
}

// a press on the name `index` of a bone and its release, which selects the bone, with the modifier keys `mods`
static int name_clicked(Work *work, const WindowFrame *frame, unsigned int index, unsigned int mods)
{
    const int answer = EMBED_CALL(window_work.press, WorkCfg, .work = work, .frame = frame, .index = index,
                                  .mods = mods, .clicks = 1u);
    EMBED_CALL(window_work.released, WorkCfg, .work = work, .frame = frame);
    return answer == (int)WORK_TAKEN;
}

// what the editor shows
static R2dSkeletonEditorShown shown_read(void)
{
    R2dSkeletonEditorShown shown;
    EMBED_CALL(r2d_skeleton_editor.view, R2dSkeletonEditorCfg, .shown_out = &shown);
    return shown;
}

// the step of the editor at the time `now_ms`, and whether what it shows changed
static int stepped_at(const char *key, unsigned long long now_ms)
{
    return EMBED_CALL(r2d_skeleton_editor.step, R2dSkeletonEditorCfg, .key = key, .now_ms = now_ms);
}

// the time of a toast on show over, for a check that waits for another time
static void toast_gone(const char *key)
{
    (void)stepped_at(key, 1ULL);
    (void)stepped_at(key, 1ULL + R2D_SKELETON_TOAST_MS);
}

// The play of the animation: Play shows the next frame at the end of the time of each frame. With no loop it goes on
// past the last frame, and with the loop it goes round to the first. A second press on Play ends the play
static void play_checked(Raster *raster, Work *work, const WindowFrame *frame, const Palette *palette, const char *key)
{
    const Rect rect = panel_body(frame, R2D_PANEL_FOOT);
    const int side = R2D_SKELETONVIEW_BAR - (2 * R2D_SKELETONVIEW_GAP);
    const int play_x = rect.x + R2D_SKELETONVIEW_PAD + (3 * (side + R2D_SKELETONVIEW_GAP)) + 1;
    const int play_y = rect.y + R2D_SKELETONVIEW_GAP + 1;
    cli_check(EMBED_CALL(window_work.hit, WorkCfg, .work_read = work, .frame = frame, .x = play_x, .y = play_y) ==
                  R2D_SKELETONVIEW_CONTROL + R2D_SKELETON_EDITOR_PLAY,
              "the controls of the playback stand at the top of the Dopesheet");
    // the tree follows the text of the checks before this one first
    (void)stepped_at(key, 0ULL);
    (void)pressed(work, frame, R2D_SKELETONVIEW_CONTROL + R2D_SKELETON_EDITOR_PLAY);
    const unsigned long long due = EMBED_CALL(r2d_skeleton_editor.deadline_ms, R2dSkeletonEditorCfg, .key = key);
    drawn(raster, work, frame, palette);
    cli_check((shown_read().playing == 1) && (due != 0ULL) && (pixel_at(raster, play_x, play_y) == palette->selection),
              "Play plays forward, and stands on the ground of the selection");
    cli_check(!stepped_at(key, due - 1ULL) && stepped_at(key, due) && (shown_read().at == 1u),
              "the play shows the next frame at the end of the time of the frame");
    cli_check(stepped_at(key, EMBED_CALL(r2d_skeleton_editor.deadline_ms, R2dSkeletonEditorCfg, .key = key)) &&
                  (shown_read().at == 2u) && (shown_read().playing == 1),
              "with no loop the play goes on past the last frame");
    (void)pressed(work, frame, R2D_SKELETONVIEW_CONTROL + R2D_SKELETON_EDITOR_PLAY);
    (void)pressed(work, frame, R2D_SKELETONVIEW_CONTROL + R2D_SKELETON_EDITOR_LOOP);
    (void)pressed(work, frame, R2D_SKELETONVIEW_CONTROL + R2D_SKELETON_EDITOR_PLAY);
    cli_check(stepped_at(key, EMBED_CALL(r2d_skeleton_editor.deadline_ms, R2dSkeletonEditorCfg, .key = key)) &&
                  (shown_read().at == 0u) && (shown_read().playing == 1),
              "with the loop the play goes round to the first frame");
    (void)pressed(work, frame, R2D_SKELETONVIEW_CONTROL + R2D_SKELETON_EDITOR_PLAY);
    cli_check((shown_read().playing == 0) &&
                  (EMBED_CALL(r2d_skeleton_editor.deadline_ms, R2dSkeletonEditorCfg, .key = key) == 0ULL),
              "a press on Play while it plays ends the play");
    (void)pressed(work, frame, R2D_SKELETONVIEW_CONTROL + R2D_SKELETON_EDITOR_LOOP);
}

// the place of the middle of the frame `at` of the ruler of the Dopesheet, whose frames are 2
static int sheet_frame_x(const WindowFrame *frame, unsigned int at)
{
    const Rect rect = panel_body(frame, R2D_PANEL_FOOT);
    const int x = rect.x + R2D_SKELETONVIEW_NAMES_WIDTH;
    const int width = rect.width - R2D_SKELETONVIEW_NAMES_WIDTH;
    // a place of the ruler is a few thousand pixels, far inside a float and an int
    return x + (int)(((float)at + 0.5f) * ((float)width / 3.0f));
}

static unsigned int moved_to(Work *work, const WindowFrame *frame, int x, int y, unsigned int mods);

// The Dopesheet of the animation turn: the overview, then the row of the bone root, each with the keys at the frames 0
// and 2. A press on the ruler shows its frame. A press on a key selects it, shows its frame, and puts the cursor on its
// statement. The mark of the bone expands it to its row of rotate, whose two keys a line joins. A press on the name
// rotate picks Rotate, and a press on the name of the bone puts the cursor on its statement
static void sheet_checked(Raster *raster, Work *work, const WindowFrame *frame, const Palette *palette, const char *key)
{
    R2dSkeletonEditorShown shown = shown_read();
    cli_check((shown.sheet_rows == 2u) && (shown.key_count == 4u) && (shown.frames == 2u) &&
                  (shown.sheet[0].kind == REDDO2D_DOPESHEET_OVERVIEW) && (shown.sheet[0].line == 13u) &&
                  cellul.eq(&(CatenaFinitaCfg){.src = shown.sheet[0].name, .other = "turn", .cap = 8ULL}) &&
                  (shown.sheet[1].kind == REDDO2D_DOPESHEET_RECORD) && (shown.sheet[1].line == 6u) &&
                  cellul.eq(&(CatenaFinitaCfg){.src = shown.sheet[1].name, .other = "root", .cap = 8ULL}) &&
                  (shown.keys[shown.sheet[1].first].frame == 0u) &&
                  (shown.keys[shown.sheet[1].first + 1u].frame == 2u) &&
                  (shown.keys[shown.sheet[1].first + 1u].line == 17u),
              "the Dopesheet holds the overview, then the row of the bone, each with its keys at their frames");
    const Rect rect = panel_body(frame, R2D_PANEL_FOOT);
    const int sheet_y = rect.y;
    const int ruler_y = sheet_y + R2D_SKELETONVIEW_BAR + 2;
    // the rows stand under the ruler, and the row of the bone is the second of them
    const int row_y = sheet_y + R2D_SKELETONVIEW_BAR + (2 * R2D_SKELETONVIEW_ROW) + (R2D_SKELETONVIEW_ROW / 2);
    cli_check(EMBED_CALL(window_work.hit, WorkCfg, .work_read = work, .frame = frame, .x = sheet_frame_x(frame, 1u),
                         .y = ruler_y) == R2D_SKELETONVIEW_RULER,
              "the ruler stands under the controls, at the right of the names");
    (void)EMBED_CALL(window_work.press, WorkCfg, .work = work, .frame = frame, .index = R2D_SKELETONVIEW_RULER,
                     .x = sheet_frame_x(frame, 1u), .y = ruler_y);
    cli_check(shown_read().at == 1u, "a press on the ruler shows its frame");
    (void)moved_to(work, frame, sheet_frame_x(frame, 0u), ruler_y, 0u);
    const unsigned int scrubbed = shown_read().at;
    (void)moved_to(work, frame, sheet_frame_x(frame, 1u), ruler_y, 0u);
    cli_check((scrubbed == 0u) && (shown_read().at == 1u), "a drag on the ruler scrubs");
    EMBED_CALL(window_work.released, WorkCfg, .work = work, .frame = frame);
    (void)moved_to(work, frame, sheet_frame_x(frame, 0u), ruler_y, 0u);
    cli_check(shown_read().at == 1u, "the release ends the scrub");
    (void)EMBED_CALL(window_work.press, WorkCfg, .work = work, .frame = frame, .index = R2D_SKELETONVIEW_RULER,
                     .x = sheet_frame_x(frame, 0u), .y = ruler_y);
    const unsigned int last = R2D_SKELETONVIEW_KEYS + shown.sheet[1].first + 1u;
    Position cursor = {0ULL, 0ULL};
    cli_check((EMBED_CALL(window_work.hit, WorkCfg, .work_read = work, .frame = frame,
                          .x = sheet_frame_x(frame, 2u) + 2, .y = row_y) == last) &&
                  (pressed(work, frame, last) == (int)WORK_CURSOR) && (shown_read().at == 2u) &&
                  (shown_read().keys[shown.sheet[1].first + 1u].selected == 1u) &&
                  (shown_read().keys[shown.sheet[1].first].selected == 0u) &&
                  EMBED_CALL(view_cursor_table.cursor, ViewCursorCfg, .key = key, .cursor = &cursor) &&
                  (cursor.line == 16ULL),
              "a press on a key selects it, shows its frame, and puts the cursor on its statement");
    drawn(raster, work, frame, palette);
    const int ring_x = (R2D_SKELETONVIEW_KEY / 2) + 2;
    cli_check((pixel_at(raster, sheet_frame_x(frame, 2u), row_y) == palette->mark[1]) &&
                  (pixel_at(raster, sheet_frame_x(frame, 2u) - ring_x, row_y) == palette->signal) &&
                  (pixel_at(raster, sheet_frame_x(frame, 0u), row_y) == palette->mark[1]) &&
                  (pixel_at(raster, sheet_frame_x(frame, 0u) + ring_x, row_y) == palette->well),
              "a key of rotate is green, and the selected key has a ring of the signal color");
    const int mark_x = rect.x + 2;
    cli_check(EMBED_CALL(window_work.hit, WorkCfg, .work_read = work, .frame = frame, .x = mark_x, .y = row_y) ==
                  R2D_SKELETONVIEW_MARKS + 1u,
              "the mark of the bone stands at the left of its name");
    (void)pressed(work, frame, R2D_SKELETONVIEW_MARKS + 1u);
    shown = shown_read();
    cli_check((shown.sheet_rows == 3u) && (shown.sheet[1].expanded == 1u) &&
                  (shown.sheet[2].kind == REDDO2D_DOPESHEET_TIMELINE) && (shown.sheet[2].keys == 2u) &&
                  cellul.eq(&(CatenaFinitaCfg){.src = shown.sheet[2].name, .other = "Rotate", .cap = 8ULL}),
              "the mark expands the bone to its row of rotate");
    drawn(raster, work, frame, palette);
    // the frame on show is 1, and its line stands at the middle of the column. The line blends the second text color
    // over the well
    const int line_x = sheet_frame_x(frame, 1u) + 4;
    const int line_y = row_y + R2D_SKELETONVIEW_ROW;
    cli_check((pixel_at(raster, line_x, line_y) != palette->well) &&
                  (pixel_at(raster, line_x, line_y - 1) == palette->well) &&
                  (pixel_at(raster, line_x, line_y + 1) == palette->well),
              "a straight line joins the two keys of the row of rotate");
    cli_check((pressed(work, frame, R2D_SKELETONVIEW_NAMES + 2u) == (int)WORK_CURSOR) && (shown_read().tool == 0u) &&
                  EMBED_CALL(view_cursor_table.cursor, ViewCursorCfg, .key = key, .cursor = &cursor) &&
                  (cursor.line == 5ULL),
              "a press on the name Rotate picks Rotate and selects the bone");
    cli_check(name_clicked(work, frame, R2D_SKELETONVIEW_NAMES + 1u, 0u) &&
                  EMBED_CALL(view_cursor_table.cursor, ViewCursorCfg, .key = key, .cursor = &cursor) &&
                  (cursor.line == 5ULL),
              "a press on the name of the bone puts the cursor on its statement");
    (void)pressed(work, frame, R2D_SKELETONVIEW_MARKS + 1u);
    cli_check((shown_read().sheet_rows == 2u) && (pressed(work, frame, R2D_SKELETONVIEW_SHEET) == (int)WORK_TAKEN),
              "the mark collapses the bone again, and a press on empty room takes nothing");
    EMBED_CALL(r2d_skeleton_editor.picked, R2dSkeletonEditorCfg, .tool = 1u, .axes = 2u);
    (void)EMBED_CALL(r2d_skeleton_sheet.framed, R2dSkeletonEditorCfg, .at = 0u);
}

// whether `one` and `other` are less than a hundredth apart
static int near(float one, float other)
{
    return ((one - other) < 0.01f) && ((other - one) < 0.01f);
}

// The plot of the Graph: at the right of the names, under the ruler, over the strip of the curve buttons
static Rect plot_placed(const WindowFrame *frame)
{
    const Rect rect = panel_body(frame, R2D_PANEL_FOOT);
    const int top = rect.y + R2D_SKELETONVIEW_BAR + R2D_SKELETONVIEW_ROW;
    return (Rect){rect.x + R2D_SKELETONVIEW_NAMES_WIDTH, top, rect.width - R2D_SKELETONVIEW_NAMES_WIDTH,
                  rect.height - (2 * R2D_SKELETONVIEW_BAR) - R2D_SKELETONVIEW_ROW};
}

// the place in `plot` of the frame `place[0]` and the value `place[1]`, through the box of the plot that the editor
// shows
static void plot_point(const Rect plot, const float *place, int *x, int *y)
{
    const R2dSkeletonEditorShown shown = shown_read();
    const float *const box = shown.plot;
    // a place in the plot is a few thousand pixels, far inside a float and an int
    *x = plot.x + (int)((((place[0] - box[0]) / box[2]) * (float)plot.width) + 0.5f);
    *y = plot.y + plot.height - (int)((((place[1] - box[1]) / box[3]) * (float)plot.height) + 0.5f);
}

// whether a pixel within 2 rows of `y` in the column `x` is `color`
static int column_holds(const Raster *raster, int x, int y, Color color)
{
    int holds = 0;
    for (int row = y - 2; row <= y + 2; row += 1)
    {
        holds |= pixel_at(raster, x, row) == color;
    }
    return holds;
}

// The right drag of the plot from its middle at `x`, `y`. A move of a quarter of the plot to the right pans it a
// quarter of its frames to the left. With Alt down, a move up zooms in on the values alone, round the place of the
// press. The release ends the hold. The right press on the names passes on to the menu
static void right_drag_checked(Work *work, const WindowFrame *frame, Rect plot, int x, int y)
{
    const R2dSkeletonEditorShown before = shown_read();
    const unsigned int index = EMBED_CALL(window_work.hit, WorkCfg, .work_read = work, .frame = frame, .x = x, .y = y);
    cli_check(EMBED_CALL(window_work.right_press, WorkCfg, .work = work, .frame = frame, .index = index, .x = x,
                         .y = y) == WORK_TAKEN,
              "the plot takes a press of the right button");
    const int quarter = plot.width / 4;
    (void)EMBED_CALL(window_work.moved, WorkCfg, .work = work, .frame = frame, .x = x + quarter, .y = y);
    R2dSkeletonEditorShown shown = shown_read();
    // the share of the move is the quarter in whole pixels over the width of the plot
    const float moved = (float)quarter / (float)plot.width;
    cli_check(near(shown.plot[0], before.plot[0] - (moved * before.plot[2])) && near(shown.plot[1], before.plot[1]) &&
                  near(shown.plot[2], before.plot[2]),
              "a right drag pans the plot with the pointer");
    (void)EMBED_CALL(window_work.moved, WorkCfg, .work = work, .frame = frame, .x = x, .y = y - (plot.height / 4),
                     .mods = MOD_ALT);
    shown = shown_read();
    // the value at the place of the press stays where it was
    const float pressed = before.plot[1] + (0.5f * before.plot[3]);
    cli_check(near(shown.plot[0], before.plot[0]) && near(shown.plot[2], before.plot[2]) &&
                  (shown.plot[3] < before.plot[3]) && near(shown.plot[1] + (0.5f * shown.plot[3]), pressed),
              "Alt with a right drag up zooms in on the values alone, round the place of the press");
    EMBED_CALL(window_work.released, WorkCfg, .work = work, .frame = frame, .x = x, .y = y);
    cli_check(!EMBED_CALL(r2d_skeleton_graph.panned, R2dSkeletonEditorCfg, .x = 0.0f, .y = 0.0f),
              "the release ends the hold of the plot");
    const unsigned int name = EMBED_CALL(window_work.hit, WorkCfg, .work_read = work, .frame = frame,
                                         .x = frame->editor.x + 60, .y = plot.y + 2);
    cli_check(EMBED_CALL(window_work.right_press, WorkCfg, .work = work, .frame = frame, .index = name,
                         .x = frame->editor.x + 60, .y = plot.y + 2) == WORK_TAKEN,
              "the names of the Graph take a press of the right button");
    (void)EMBED_CALL(window_work.moved, WorkCfg, .work = work, .frame = frame, .x = frame->editor.x + 60,
                     .y = plot.y + 2 - R2D_SKELETONVIEW_ROW);
    const unsigned int first = shown_read().graph_first;
    (void)EMBED_CALL(window_work.moved, WorkCfg, .work = work, .frame = frame, .x = frame->editor.x + 60,
                     .y = plot.y + 2);
    cli_check((first == 1u) && (shown_read().graph_first == 0u) && near(shown_read().plot[0], shown.plot[0]),
              "a right drag of the names pans the rows, and the plot stays");
    EMBED_CALL(window_work.released, WorkCfg, .work = work, .frame = frame);
}

// the press `index` at the place `x`, `y`, with the modifier keys `mods` and `clicks` presses in a row
static int key_pressed(Work *work, const WindowFrame *frame, unsigned int index, int x, int y, unsigned int mods,
                       unsigned int clicks)
{
    return EMBED_CALL(window_work.press, WorkCfg, .work = work, .frame = frame, .index = index, .x = x, .y = y,
                      .mods = mods, .clicks = clicks);
}

// the move of the pointer to the place `x`, `y` while a press holds, with the modifier keys `mods`
static unsigned int moved_to(Work *work, const WindowFrame *frame, int x, int y, unsigned int mods)
{
    return EMBED_CALL(window_work.moved, WorkCfg, .work = work, .frame = frame, .x = x, .y = y, .mods = mods);
}

// the release of the press, then one undo in the view `key` and a step of the editor. 1 where the text of the animation
// is as it was
static int undone(Work *work, const WindowFrame *frame, const char *key)
{
    EMBED_CALL(window_work.released, WorkCfg, .work = work, .frame = frame);
    const ViewInput undo = {.type = EDITOR_VIEW_KEY, .name = "undo"};
    view_input(key, &undo);
    (void)EMBED_CALL(r2d_skeleton_editor.step, R2dSkeletonEditorCfg, .key = key);
    return view_holds(key, "time 0\nroot.rotate(deg 0)\ntime 1\nroot.rotate(deg 180)\nend\n");
}

// whether the key `at` of the curve of rotate of the Graph stands selected
static int plot_key_selected(unsigned int at)
{
    const R2dSkeletonEditorShown shown = shown_read();
    return shown.graph_keys[shown.graph[2].first_key + at].selected != 0u;
}

// the value of the plot at the place `y` of `plot`, through the box of the plot that the editor shows
static float plot_value(const Rect plot, int y)
{
    const R2dSkeletonEditorShown shown = shown_read();
    // a place in the plot is a few thousand pixels, far inside a float
    return shown.plot[1] + (((float)(plot.y + plot.height - y) / (float)plot.height) * shown.plot[3]);
}

// The edits of the keys of rotate in the plot, at the frames 0 and 2 and the values 0 and 180. A press on a key
// selects it alone and shows its frame, and Ctrl adds it or takes it out. A press in empty room begins a box, and the
// box selects the key inside it. A drag of a key moves it a whole frame and by the rise of the pointer, under a time
// of its own. One undo takes back the drag.
//
// A drag straight up keeps the time of the key. Alt carries the keys after it
static void plot_edits_checked(Work *work, const WindowFrame *frame, const char *key, Rect plot)
{
    (void)pressed(work, frame, R2D_SKELETONVIEW_PLOTTING + 1u);
    (void)pressed(work, frame, R2D_SKELETONVIEW_PLOTTING + 1u);
    const unsigned int first = R2D_SKELETONVIEW_PLOT_KEYS + shown_read().graph[2].first_key;
    const float start[2] = {0.0f, 0.0f};
    const float last[2] = {2.0f, 180.0f};
    const float middle[2] = {1.0f, 90.0f};
    const float far[2] = {2.1f, 190.0f};
    int start_x = 0;
    int start_y = 0;
    int last_x = 0;
    int last_y = 0;
    int middle_x = 0;
    int middle_y = 0;
    int far_x = 0;
    int far_y = 0;
    plot_point(plot, start, &start_x, &start_y);
    plot_point(plot, last, &last_x, &last_y);
    plot_point(plot, middle, &middle_x, &middle_y);
    plot_point(plot, far, &far_x, &far_y);
    cli_check((EMBED_CALL(window_work.hit, WorkCfg, .work_read = work, .frame = frame, .x = start_x, .y = start_y) ==
               first) &&
                  (EMBED_CALL(window_work.hit, WorkCfg, .work_read = work, .frame = frame, .x = last_x + 1,
                              .y = last_y - 1) == first + 1u),
              "a press on the square of a key of the plot finds the key");
    cli_check((key_pressed(work, frame, first, start_x, start_y, 0u, 1u) == (int)WORK_TAKEN) && plot_key_selected(0u) &&
                  !plot_key_selected(1u) && (shown_read().at == 0u),
              "a press on a key of the plot selects it alone and shows its frame");
    EMBED_CALL(window_work.released, WorkCfg, .work = work, .frame = frame);
    (void)key_pressed(work, frame, first + 1u, last_x, last_y, MOD_CONTROL, 1u);
    EMBED_CALL(window_work.released, WorkCfg, .work = work, .frame = frame);
    cli_check(plot_key_selected(0u) && plot_key_selected(1u), "a press with Ctrl adds a key of the plot");
    (void)key_pressed(work, frame, first + 1u, last_x, last_y, MOD_CONTROL, 1u);
    EMBED_CALL(window_work.released, WorkCfg, .work = work, .frame = frame);
    cli_check(plot_key_selected(0u) && !plot_key_selected(1u), "a second press with Ctrl takes the key out");
    const unsigned int room =
        EMBED_CALL(window_work.hit, WorkCfg, .work_read = work, .frame = frame, .x = middle_x, .y = middle_y);
    cli_check((room == R2D_SKELETONVIEW_PLOT) &&
                  (key_pressed(work, frame, room, middle_x, middle_y, 0u, 1u) == (int)WORK_TAKEN) &&
                  plot_key_selected(0u),
              "a press on empty room of the plot holds the selected key for a drag");
    EMBED_CALL(window_work.released, WorkCfg, .work = work, .frame = frame);
    cli_check(!plot_key_selected(0u) && !plot_key_selected(1u), "a click there ends the selection of the keys");
    (void)key_pressed(work, frame, room, middle_x, middle_y, 0u, 1u);
    cli_check((moved_to(work, frame, far_x, far_y, 0u) == WORK_CURSOR) && !plot_key_selected(0u) &&
                  plot_key_selected(1u) && shown_read().plot_boxing,
              "the box of the plot selects the key inside it");
    EMBED_CALL(window_work.released, WorkCfg, .work = work, .frame = frame);
    cli_check(!shown_read().plot_boxing, "the release ends the box of the plot");
    const float rise = plot_value(plot, middle_y) - plot_value(plot, start_y);
    cli_check((key_pressed(work, frame, first, start_x, start_y, 0u, 1u) == (int)WORK_TAKEN) &&
                  (moved_to(work, frame, middle_x, middle_y, 0u) == WORK_EDITED) &&
                  view_holds(key, "time 0.5\nroot.rotate(deg ") && !view_holds(key, "deg 0)") &&
                  (shown_read().graph_rows == 3u) &&
                  near(shown_read().graph_keys[shown_read().graph[2].first_key].value, rise) &&
                  near(shown_read().graph_keys[shown_read().graph[2].first_key].frame, 1.0f) && plot_key_selected(0u),
              "a drag of a key moves it a whole frame and by the rise of the pointer, and it stays selected");
    cli_check(undone(work, frame, key), "one undo takes back the drag of the key");
    cli_check((key_pressed(work, frame, first, start_x, start_y, MOD_CONTROL | MOD_SHIFT, 1u) == (int)WORK_TAKEN) &&
                  (moved_to(work, frame, middle_x, middle_y, 0u) == WORK_EDITED) &&
                  view_holds(key, "time 0\nroot.rotate(deg 0)\ntime 0.5\nroot.rotate(deg ") &&
                  view_holds(key, "time 1\nroot.rotate(deg 180)"),
              "a drag with Ctrl and Shift copies the key, and the key of the press keeps its value");
    cli_check(undone(work, frame, key), "one undo takes back the copy of the key in the Graph");
    cli_check((key_pressed(work, frame, first, start_x, start_y, 0u, 2u) == (int)WORK_EDITED) &&
                  !view_holds(key, "time 0\nroot.rotate(deg 0)\n") && view_holds(key, "time 1\nroot.rotate(deg 180)"),
              "a double press on a key of the plot deletes it");
    cli_check(undone(work, frame, key), "one undo takes back the delete in the Graph");
    cli_check((key_pressed(work, frame, first + 1u, last_x, last_y, 0u, 1u) == (int)WORK_TAKEN) &&
                  (moved_to(work, frame, last_x, last_y - 10, 0u) == WORK_EDITED) &&
                  view_holds(key, "time 1\nroot.rotate(deg 1") && !view_holds(key, "deg 180)") &&
                  (shown_read().graph_keys[shown_read().graph[2].first_key + 1u].value > 180.0f),
              "a drag of a key straight up keeps its time and raises its value");
    cli_check(undone(work, frame, key), "one undo takes back the drag up");
    cli_check((key_pressed(work, frame, first, start_x, start_y, 0u, 1u) == (int)WORK_TAKEN) &&
                  (moved_to(work, frame, middle_x, start_y, MOD_ALT) == WORK_EDITED) &&
                  view_holds(key, "time 0.5\nroot.rotate(deg 0)\ntime 1.5\nroot.rotate(deg 180)\n") &&
                  plot_key_selected(0u) && !plot_key_selected(1u),
              "with Alt a drag of a key of the plot carries the keys after it in time, and keeps their values");
    cli_check(undone(work, frame, key), "one undo takes back the drag with Shift in the plot");
    (void)EMBED_CALL(r2d_skeleton_sheet.framed, R2dSkeletonEditorCfg, .at = 0u);
}

// The handles of a bezier in the plot. The first `time` takes a bezier, and its key shows its handles at a quarter and
// three quarters of the step. A press on the handle out of the key selects the key. A drag of the handle gives the key
// a bezier of its own, and the time keeps its curve. One undo takes back the drag, and a second takes back the bezier.
// The last key is the selection at the end, as the checks after it want
static void handle_drag_checked(Work *work, const WindowFrame *frame, const char *key, Rect plot)
{
    static const char s_bezier[] = "time 0 curve bezier 0.25 0 0.75 1\n";
    const ViewInput curved = {.type = VIEW_REPLACE,
                              .text = s_bezier,
                              .length = sizeof(s_bezier) - 1u,
                              .from = {13ULL, 0ULL},
                              .to = {14ULL, 0ULL}};
    view_input(key, &curved);
    (void)EMBED_CALL(r2d_skeleton_editor.step, R2dSkeletonEditorCfg, .key = key);
    R2dSkeletonEditorShown shown = shown_read();
    const unsigned int first = shown.graph[2].first_key;
    const R2dSkeletonGraphKey held = shown.graph_keys[first];
    cli_check((held.handled == 1u) && near(held.handles[0], 0.5f) && near(held.handles[1], 0.0f) &&
                  near(held.handles[2], 1.5f) && near(held.handles[3], 180.0f),
              "a key on a bezier shows its handles at a quarter and three quarters of its step");
    int out_x = 0;
    int out_y = 0;
    int in_x = 0;
    int in_y = 0;
    plot_point(plot, &held.handles[0], &out_x, &out_y);
    plot_point(plot, &held.handles[2], &in_x, &in_y);
    const unsigned int handles = R2D_SKELETONVIEW_PLOT_HANDLES + (2u * first);
    cli_check(
        (EMBED_CALL(window_work.hit, WorkCfg, .work_read = work, .frame = frame, .x = out_x, .y = out_y) == handles) &&
            (EMBED_CALL(window_work.hit, WorkCfg, .work_read = work, .frame = frame, .x = in_x, .y = in_y) ==
             handles + 1u),
        "a press on the square of a handle finds the handle");
    const float rise = plot_value(plot, out_y - 20) - plot_value(plot, out_y);
    cli_check((key_pressed(work, frame, handles, out_x, out_y, 0u, 1u) == (int)WORK_TAKEN) && plot_key_selected(0u) &&
                  !plot_key_selected(1u),
              "a press on a handle selects its key");
    cli_check((moved_to(work, frame, out_x, out_y - 20, 0u) == WORK_EDITED) &&
                  view_holds(key, "time 0 curve bezier 0.25 0 0.75 1\nroot.rotate(deg 0) curve bezier 0.25 ") &&
                  near(shown_read().graph_keys[first].handles[0], 0.5f) &&
                  near(shown_read().graph_keys[first].handles[1], rise) &&
                  near(shown_read().graph_keys[first].handles[3], 180.0f),
              "a drag of a handle gives its key a bezier of its own, and the handle follows the pointer");
    EMBED_CALL(window_work.released, WorkCfg, .work = work, .frame = frame);
    const ViewInput undo = {.type = EDITOR_VIEW_KEY, .name = "undo"};
    view_input(key, &undo);
    (void)EMBED_CALL(r2d_skeleton_editor.step, R2dSkeletonEditorCfg, .key = key);
    cli_check(view_holds(key, "time 0 curve bezier 0.25 0 0.75 1\nroot.rotate(deg 0)\ntime 1\n"),
              "one undo takes back the drag of the handle");
    cli_check((key_pressed(work, frame, handles, out_x, out_y, MOD_ALT, 1u) == (int)WORK_TAKEN) &&
                  (moved_to(work, frame, out_x, out_y - 20, 0u) == WORK_EDITED) &&
                  view_holds(key, " 0.75 180 separate\ntime 1\n"),
              "Alt at the press on a handle makes its key separate, as in Spine");
    EMBED_CALL(window_work.released, WorkCfg, .work = work, .frame = frame);
    view_input(key, &undo);
    (void)EMBED_CALL(r2d_skeleton_editor.step, R2dSkeletonEditorCfg, .key = key);
    cli_check((key_pressed(work, frame, handles, out_x, out_y, 0u, 1u) == (int)WORK_TAKEN) &&
                  (moved_to(work, frame, out_x + 20, out_y - 20, MOD_SHIFT) == WORK_EDITED) &&
                  (shown_read().graph_keys[first].handles[0] > 0.52f) &&
                  near(shown_read().graph_keys[first].handles[1], 0.0f),
              "Shift holds the handle on its line through its key, and changes its length alone");
    EMBED_CALL(window_work.released, WorkCfg, .work = work, .frame = frame);
    view_input(key, &undo);
    (void)EMBED_CALL(r2d_skeleton_editor.step, R2dSkeletonEditorCfg, .key = key);
    cli_check((key_pressed(work, frame, handles, out_x, out_y, 0u, 1u) == (int)WORK_TAKEN) &&
                  (moved_to(work, frame, out_x, out_y - 20, 0u) == WORK_EDITED) && !view_holds(key, " separate\n") &&
                  (moved_to(work, frame, out_x, out_y - 20, MOD_ALT) == WORK_EDITED) && view_holds(key, " separate\n"),
              "Alt down in the drag of a handle makes its key separate");
    cli_check((moved_to(work, frame, out_x, out_y - 22, MOD_ALT) == WORK_EDITED) && view_holds(key, " separate\n") &&
                  (moved_to(work, frame, out_x, out_y - 22, 0u) != WORK_EDITED) &&
                  (moved_to(work, frame, out_x, out_y - 22, MOD_ALT) == WORK_EDITED) && !view_holds(key, " separate\n"),
              "Alt held stays, and Alt down again in the drag ends the separate key");
    EMBED_CALL(window_work.released, WorkCfg, .work = work, .frame = frame);
    view_input(key, &undo);
    (void)EMBED_CALL(r2d_skeleton_editor.step, R2dSkeletonEditorCfg, .key = key);
    cli_check(undone(work, frame, key), "a second undo takes back the bezier of the time");
    (void)EMBED_CALL(r2d_skeleton_graph.keyed, R2dSkeletonEditorCfg, .at = first + 1u);
    (void)EMBED_CALL(r2d_skeleton_sheet.framed, R2dSkeletonEditorCfg, .at = 0u);
}

// The press on the curve button `at` of the Graph with the first key of rotate selected, then a step. 1 where the text
// changed, the Graph shows the curve on the key, and the text holds `line`
static int curve_buttoned(Work *work, const WindowFrame *frame, const char *key, unsigned int at, const char *line)
{
    const int edited = pressed(work, frame, R2D_SKELETONVIEW_CURVING + at) == (int)WORK_EDITED;
    (void)EMBED_CALL(r2d_skeleton_editor.step, R2dSkeletonEditorCfg, .key = key);
    const R2dSkeletonEditorShown shown = shown_read();
    return edited && (shown.graph_keys[shown.graph[2].first_key].curve == at) && view_holds(key, line);
}

// The curve buttons in the strip at the foot of the plot, each found under its place. Stepped and then Bezier give the
// first key that curve of its own. Linear then gives it a linear curve of its own, as the curve of a key in Spine. Two
// undos and a third give the text back. The last key is the selection at the end, as the checks after it want
static void curve_buttons_checked(Work *work, const WindowFrame *frame, const char *key, Rect plot)
{
    const int strip_y = plot.y + plot.height + (R2D_SKELETONVIEW_BAR / 2);
    unsigned int found = 0u;
    view_looked(work, frame);
    for (int x = frame->editor.x; x < plot.x + plot.width; x += 1)
    {
        const unsigned int index = part_looked(x, strip_y);
        const unsigned int button = index - R2D_SKELETONVIEW_CURVING;
        // each button found sets its bit
        found |= (button < R2D_SKELETONVIEW_CURVE_WORDS) ? (1u << button) : 0u;
    }
    cli_check(found == 7u, "the strip at the foot of the plot holds the buttons Linear, Stepped and Bezier");
    const unsigned int first = shown_read().graph[2].first_key;
    (void)EMBED_CALL(r2d_skeleton_graph.keyed, R2dSkeletonEditorCfg, .at = first);
    cli_check(
        curve_buttoned(work, frame, key, REDDO2D_CURVE_STEPPED, "time 0\nroot.rotate(deg 0) curve stepped\ntime 1\n"),
        "Stepped gives the selected key a stepped curve of its own");
    cli_check(curve_buttoned(work, frame, key, REDDO2D_CURVE_BEZIER,
                             "time 0\nroot.rotate(deg 0) curve bezier 0.3333 60 0.6667 120\ntime 1\n") &&
                  (shown_read().graph_keys[first].handled == 1u),
              "Bezier gives the selected key a bezier with the handles of a line");
    cli_check(
        curve_buttoned(work, frame, key, REDDO2D_CURVE_LINEAR, "time 0\nroot.rotate(deg 0) curve linear\ntime 1\n"),
        "Linear gives the key a linear curve, and the key keeps a curve of its own");
    const ViewInput undo = {.type = EDITOR_VIEW_KEY, .name = "undo"};
    view_input(key, &undo);
    view_input(key, &undo);
    cli_check(undone(work, frame, key), "three undos take back the three curves");
    (void)EMBED_CALL(r2d_skeleton_graph.keyed, R2dSkeletonEditorCfg, .at = first + 1u);
    (void)EMBED_CALL(r2d_skeleton_sheet.framed, R2dSkeletonEditorCfg, .at = 0u);
}

// The press on the preset button `at` of the Graph, then a step. 1 where the text changed and holds `line`
static int preset_buttoned(Work *work, const WindowFrame *frame, const char *key, unsigned int at, const char *line)
{
    const int edited = pressed(work, frame, R2D_SKELETONVIEW_SHAPING + at) == (int)WORK_EDITED;
    (void)EMBED_CALL(r2d_skeleton_editor.step, R2dSkeletonEditorCfg, .key = key);
    return edited && view_holds(key, line);
}

// The preset buttons after the curve buttons, each found under its place. Ease out sets the handle out of the first key
// level, and the key takes a bezier of its own. Separate and then Automatic add their states, and Automatic points the
// handle out along the slope to the next key. Three undos give the text back
static void preset_buttons_checked(Work *work, const WindowFrame *frame, const char *key, Rect plot)
{
    const int strip_y = plot.y + plot.height + (R2D_SKELETONVIEW_BAR / 2);
    unsigned int found = 0u;
    view_looked(work, frame);
    for (int x = frame->editor.x; x < frame->editor.x + frame->editor.width; x += 1)
    {
        const unsigned int index = part_looked(x, strip_y);
        const unsigned int button = index - R2D_SKELETONVIEW_SHAPING;
        // each button found sets its bit
        found |= (button < R2D_SKELETONVIEW_PRESET_WORDS) ? (1u << button) : 0u;
    }
    cli_check(found == 63u, "the strip holds the presets Automatic, Separate, Flat, Bounce, Ease out and Ease in");
    const unsigned int first = shown_read().graph[2].first_key;
    (void)EMBED_CALL(r2d_skeleton_graph.keyed, R2dSkeletonEditorCfg, .at = first);
    cli_check(preset_buttoned(work, frame, key, REDDO2D_DOPESHEET_EASE_OUT,
                              "time 0\nroot.rotate(deg 0) curve bezier 0.3333 0 0.6667 120\ntime 1\n"),
              "Ease out gives the selected key a bezier whose handle out is level with the key");
    cli_check(preset_buttoned(work, frame, key, REDDO2D_DOPESHEET_SEPARATE,
                              "root.rotate(deg 0) curve bezier 0.3333 0 0.6667 120 separate\n") &&
                  (shown_read().graph_keys[first].separate == 1u),
              "Separate gives the selected key the state separate");
    cli_check(preset_buttoned(work, frame, key, REDDO2D_DOPESHEET_AUTOMATIC,
                              "root.rotate(deg 0) curve bezier 0.3333 59.994 0.6667 120 automatic separate\n") &&
                  (shown_read().graph_keys[first].automatic == 1u),
              "Automatic points the handle out of the first key at the next key");
    const ViewInput undo = {.type = EDITOR_VIEW_KEY, .name = "undo"};
    view_input(key, &undo);
    view_input(key, &undo);
    cli_check(undone(work, frame, key), "three undos take back the three presets");
    (void)EMBED_CALL(r2d_skeleton_graph.keyed, R2dSkeletonEditorCfg, .at = first + 1u);
    (void)EMBED_CALL(r2d_skeleton_sheet.framed, R2dSkeletonEditorCfg, .at = 0u);
}

// The box of the two keys of rotate, from frame 0 to frame 2. A press on its left edge between the keys finds the edge.
// A drag of the edge to frame 1 scales the keys from the right edge, and the first key goes to half a second. One undo
// takes back the drag. The last key is the selection at the end, as the checks after it want
static void box_scale_checked(Work *work, const WindowFrame *frame, const char *key, Rect plot)
{
    const unsigned int first = shown_read().graph[2].first_key;
    (void)EMBED_CALL(r2d_skeleton_graph.keyed, R2dSkeletonEditorCfg, .at = first);
    (void)EMBED_CALL(r2d_skeleton_graph.keyed, R2dSkeletonEditorCfg, .at = first + 1u, .adds = 1);
    const float edge[2] = {0.0f, 90.0f};
    const float moved[2] = {1.0f, 90.0f};
    int edge_x = 0;
    int edge_y = 0;
    int moved_x = 0;
    int moved_y = 0;
    plot_point(plot, edge, &edge_x, &edge_y);
    plot_point(plot, moved, &moved_x, &moved_y);
    cli_check(EMBED_CALL(window_work.hit, WorkCfg, .work_read = work, .frame = frame, .x = edge_x, .y = edge_y) ==
                  R2D_SKELETONVIEW_PLOT_EDGES,
              "the left edge of the box of the selected keys stands at the first key");
    cli_check((key_pressed(work, frame, R2D_SKELETONVIEW_PLOT_EDGES, edge_x, edge_y, 0u, 1u) == (int)WORK_TAKEN) &&
                  (moved_to(work, frame, moved_x, edge_y, 0u) == WORK_EDITED) &&
                  view_holds(key, "time 0.5\nroot.rotate(deg 0)\n"),
              "a drag of the left edge scales the selected keys from the right edge");
    EMBED_CALL(window_work.released, WorkCfg, .work = work, .frame = frame);
    cli_check(undone(work, frame, key), "one undo takes back the scale");
    // a press with Ctrl takes the first key out, and the last key stays the selection
    (void)EMBED_CALL(r2d_skeleton_graph.keyed, R2dSkeletonEditorCfg, .at = first, .adds = 1);
    (void)EMBED_CALL(r2d_skeleton_sheet.framed, R2dSkeletonEditorCfg, .at = 0u);
}

// A drag of the first key of rotate to the frame 1 and the value `value`, with the keys `mods`. 1 where the drag wrote
// the text
static int snap_dragged(Work *work, const WindowFrame *frame, Rect plot, float value, unsigned int mods)
{
    const unsigned int first = shown_read().graph[2].first_key;
    const float start[2] = {0.0f, 0.0f};
    const float end[2] = {1.0f, value};
    int start_x = 0;
    int start_y = 0;
    int end_x = 0;
    int end_y = 0;
    plot_point(plot, start, &start_x, &start_y);
    plot_point(plot, end, &end_x, &end_y);
    return (key_pressed(work, frame, R2D_SKELETONVIEW_PLOT_KEYS + first, start_x, start_y, 0u, 1u) ==
            (int)WORK_TAKEN) &&
           (moved_to(work, frame, end_x, end_y, mods) == WORK_EDITED);
}

// The axes buttons and Snapping, each found under its place in the strip. With Up/down off, a drag of a key keeps
// its value, and Left/right stays on as the last axis. A small rise keeps the value of the key, and the white line
// stands at it. A key near the value of another key takes that value. Shift and Alt together turn key snapping off for
// the drag.
//
// With Snapping off, a small rise moves the key. The last key is the selection at the end
static void snap_checked(Work *work, const WindowFrame *frame, const char *key, Rect plot)
{
    const int strip_y = plot.y + plot.height + (R2D_SKELETONVIEW_BAR / 2);
    unsigned int found = 0u;
    view_looked(work, frame);
    for (int x = frame->editor.x; x < frame->editor.x + frame->editor.width; x += 1)
    {
        const unsigned int index = part_looked(x, strip_y);
        const unsigned int button = index - R2D_SKELETONVIEW_SNAPPING;
        // each button found sets its bit
        found |= (button < R2D_SKELETONVIEW_SNAP_WORDS) ? (1u << button) : 0u;
    }
    cli_check((found == 7u) && (shown_read().graph_axes == R2D_SKELETON_GRAPH_AXES) && shown_read().graph_snapping,
              "the strip holds Left/right, Up/down and Snapping, each on");
    const unsigned int first = shown_read().graph[2].first_key;
    (void)EMBED_CALL(r2d_skeleton_graph.keyed, R2dSkeletonEditorCfg, .at = first);
    (void)pressed(work, frame, R2D_SKELETONVIEW_SNAPPING + 1u);
    (void)pressed(work, frame, R2D_SKELETONVIEW_SNAPPING);
    cli_check(shown_read().graph_axes == R2D_SKELETON_GRAPH_LEFT_RIGHT, "Left/right stays on as the last axis");
    cli_check(snap_dragged(work, frame, plot, 90.0f, 0u) && view_holds(key, "time 0.5\nroot.rotate(deg 0)\n"),
              "with Up/down off, a drag of a key moves it in time alone");
    EMBED_CALL(window_work.released, WorkCfg, .work = work, .frame = frame);
    cli_check(undone(work, frame, key), "one undo takes back the drag left or right");
    (void)pressed(work, frame, R2D_SKELETONVIEW_SNAPPING + 1u);
    const float small = shown_read().plot[3] / (float)plot.height;
    cli_check(snap_dragged(work, frame, plot, 2.0f * small, 0u) && view_holds(key, "time 0.5\nroot.rotate(deg 0)\n") &&
                  shown_read().plot_snapped && near(shown_read().plot_snap, 0.0f),
              "a small rise keeps the value of the key, and the white line stands at it");
    EMBED_CALL(window_work.released, WorkCfg, .work = work, .frame = frame);
    cli_check(!shown_read().plot_snapped && undone(work, frame, key),
              "the release takes the white line away, and one undo takes back the drag");
    cli_check(snap_dragged(work, frame, plot, 180.0f - (2.0f * small), 0u) &&
                  view_holds(key, "time 0.5\nroot.rotate(deg 180)\n") && near(shown_read().plot_snap, 180.0f),
              "a key near the value of another key takes that value");
    EMBED_CALL(window_work.released, WorkCfg, .work = work, .frame = frame);
    cli_check(undone(work, frame, key), "one undo takes back the key snap");
    cli_check(snap_dragged(work, frame, plot, 180.0f - (2.0f * small), MOD_SHIFT | MOD_ALT) &&
                  !near(shown_read().graph_keys[first].value, 180.0f) && !shown_read().plot_snapped,
              "Shift and Alt together turn key snapping off for the drag");
    EMBED_CALL(window_work.released, WorkCfg, .work = work, .frame = frame);
    cli_check(undone(work, frame, key), "one undo takes back the drag with no snap");
    (void)pressed(work, frame, R2D_SKELETONVIEW_SNAPPING + 2u);
    cli_check(!shown_read().graph_snapping && snap_dragged(work, frame, plot, 2.0f * small, 0u) &&
                  !near(shown_read().graph_keys[first].value, 0.0f),
              "with Snapping off, a small rise moves the key");
    EMBED_CALL(window_work.released, WorkCfg, .work = work, .frame = frame);
    cli_check(undone(work, frame, key), "one undo takes back the drag with Snapping off");
    (void)pressed(work, frame, R2D_SKELETONVIEW_SNAPPING + 2u);
    (void)EMBED_CALL(r2d_skeleton_graph.keyed, R2dSkeletonEditorCfg, .at = first + 1u);
    (void)EMBED_CALL(r2d_skeleton_sheet.framed, R2dSkeletonEditorCfg, .at = 0u);
}

// The handle modes Value and Shape, each found under its place in the strip, with Value in use. With Shape, a scale of
// the two keys of a bezier to half a second keeps the seconds of each handle. Two undos take back the scale and the
// bezier. Value is in use at the end
static void handle_mode_checked(Work *work, const WindowFrame *frame, const char *key, Rect plot)
{
    const int strip_y = plot.y + plot.height + (R2D_SKELETONVIEW_BAR / 2);
    unsigned int found = 0u;
    view_looked(work, frame);
    for (int x = frame->editor.x; x < frame->editor.x + frame->editor.width; x += 1)
    {
        const unsigned int index = part_looked(x, strip_y);
        const unsigned int button = index - R2D_SKELETONVIEW_HANDLING;
        // each button found sets its bit
        found |= (button < R2D_SKELETONVIEW_HANDLE_WORDS) ? (1u << button) : 0u;
    }
    cli_check((found == 3u) && (shown_read().graph_shape == 0u),
              "the strip holds Value and Shape, and Value is in use");
    cli_check((pressed(work, frame, R2D_SKELETONVIEW_HANDLING + 1u) == (int)WORK_TAKEN) &&
                  (shown_read().graph_shape == 1u),
              "a press on Shape puts the handle mode Shape in use");
    static const char s_bezier[] = "time 0 curve bezier 0.25 0 0.75 1\n";
    const ViewInput curved = {.type = VIEW_REPLACE,
                              .text = s_bezier,
                              .length = sizeof(s_bezier) - 1u,
                              .from = {13ULL, 0ULL},
                              .to = {14ULL, 0ULL}};
    view_input(key, &curved);
    (void)EMBED_CALL(r2d_skeleton_editor.step, R2dSkeletonEditorCfg, .key = key);
    const unsigned int first = shown_read().graph[2].first_key;
    (void)EMBED_CALL(r2d_skeleton_graph.keyed, R2dSkeletonEditorCfg, .at = first);
    (void)EMBED_CALL(r2d_skeleton_graph.keyed, R2dSkeletonEditorCfg, .at = first + 1u, .adds = 1);
    const float edge[2] = {0.0f, 90.0f};
    const float moved[2] = {1.0f, 90.0f};
    int edge_x = 0;
    int edge_y = 0;
    int moved_x = 0;
    int moved_y = 0;
    plot_point(plot, edge, &edge_x, &edge_y);
    plot_point(plot, moved, &moved_x, &moved_y);
    cli_check((key_pressed(work, frame, R2D_SKELETONVIEW_PLOT_EDGES, edge_x, edge_y, 0u, 1u) == (int)WORK_TAKEN) &&
                  (moved_to(work, frame, moved_x, edge_y, 0u) == WORK_EDITED) &&
                  view_holds(key, "root.rotate(deg 0) curve bezier 0.75 0 0.75 180\n"),
              "with Shape, a scale of the keys keeps the seconds of each handle");
    EMBED_CALL(window_work.released, WorkCfg, .work = work, .frame = frame);
    const ViewInput undo = {.type = EDITOR_VIEW_KEY, .name = "undo"};
    view_input(key, &undo);
    cli_check(undone(work, frame, key), "two undos take back the scale and the bezier");
    (void)pressed(work, frame, R2D_SKELETONVIEW_HANDLING);
    (void)EMBED_CALL(r2d_skeleton_graph.keyed, R2dSkeletonEditorCfg, .at = first, .adds = 1);
    (void)EMBED_CALL(r2d_skeleton_sheet.framed, R2dSkeletonEditorCfg, .at = 0u);
}

// Store and Swap, each found under its place in the strip. Store keeps the curve of rotate. A drag of the first key
// follows. Swap puts the kept body back and keeps the body of the drag, and a second Swap gives it back.
//
// Three undos take back the two swaps and the drag. A second Store lets the store go. The last key is the selection
// at the end
static void store_checked(Work *work, const WindowFrame *frame, const char *key, Rect plot)
{
    const int strip_y = plot.y + plot.height + (R2D_SKELETONVIEW_BAR / 2);
    unsigned int found = 0u;
    view_looked(work, frame);
    for (int x = frame->editor.x; x < frame->editor.x + frame->editor.width; x += 1)
    {
        const unsigned int index = part_looked(x, strip_y);
        const unsigned int button = index - R2D_SKELETONVIEW_STORING;
        // each button found sets its bit
        found |= (button < R2D_SKELETONVIEW_STORE_WORDS) ? (1u << button) : 0u;
    }
    cli_check((found == 3u) && !shown_read().graph_storing, "the strip holds Store and Swap, and the store is empty");
    cli_check((pressed(work, frame, R2D_SKELETONVIEW_STORING) == (int)WORK_TAKEN) && shown_read().graph_storing &&
                  (shown_read().graph[2].stored_points == shown_read().graph[2].points),
              "Store keeps each point of the curve of rotate");
    const unsigned int first = shown_read().graph[2].first_key;
    (void)EMBED_CALL(r2d_skeleton_graph.keyed, R2dSkeletonEditorCfg, .at = first);
    cli_check(snap_dragged(work, frame, plot, 90.0f, 0u) && view_holds(key, "time 0.5\nroot.rotate(deg "),
              "a drag of the first key changes the body after Store");
    EMBED_CALL(window_work.released, WorkCfg, .work = work, .frame = frame);
    cli_check((pressed(work, frame, R2D_SKELETONVIEW_STORING + 1u) == (int)WORK_EDITED) &&
                  view_holds(key, "time 0\nroot.rotate(deg 0)\ntime 1\nroot.rotate(deg 180)\n") &&
                  (shown_read().graph[2].stored_points != 0u),
              "Swap puts the kept body back, and the store keeps the body of the drag");
    cli_check((pressed(work, frame, R2D_SKELETONVIEW_STORING + 1u) == (int)WORK_EDITED) &&
                  view_holds(key, "time 0.5\nroot.rotate(deg "),
              "a second Swap gives the body of the drag back");
    const ViewInput undo = {.type = EDITOR_VIEW_KEY, .name = "undo"};
    view_input(key, &undo);
    view_input(key, &undo);
    cli_check(undone(work, frame, key), "three undos take back the two swaps and the drag");
    cli_check((pressed(work, frame, R2D_SKELETONVIEW_STORING) == (int)WORK_TAKEN) && !shown_read().graph_storing &&
                  (shown_read().graph[2].stored_points == 0u),
              "a second Store lets the store go");
    (void)EMBED_CALL(r2d_skeleton_graph.keyed, R2dSkeletonEditorCfg, .at = shown_read().graph[2].first_key + 1u);
    (void)EMBED_CALL(r2d_skeleton_sheet.framed, R2dSkeletonEditorCfg, .at = 0u);
}

// The Favor group, each part under its place in the bar at the top of the Graph: the mode button, the slider and
// the heart. The last key of rotate stands selected, at 180 at frame 2. Favor moves it toward the key before it at
// the left end, and a place past the end goes further. No key comes after it, and the right end keeps it.
//
// One undo takes back a drag. The mode button steps to the next mode, and Shift steps back. Setup moves the key
// toward the setup pose at the right end. The heart puts the slider at its middle
static void favor_checked(Work *work, const WindowFrame *frame, const char *key)
{
    const Rect rect = panel_body(frame, R2D_PANEL_FOOT);
    const int strip_y = rect.y + R2D_SKELETONVIEW_GAP + 1;
    int ends[2] = {frame->editor.x + frame->editor.width, frame->editor.x};
    unsigned int found = 0u;
    view_looked(work, frame);
    for (int x = frame->editor.x; x < frame->editor.x + frame->editor.width; x += 1)
    {
        const unsigned int index = part_looked(x, strip_y);
        const unsigned int part = index - R2D_SKELETONVIEW_FAVORING;
        // each part found sets its bit, and the slider gives its first and its last column
        found |= (part < 3u) ? (1u << part) : 0u;
        ends[0] = ((part == 1u) && (x < ends[0])) ? x : ends[0];
        ends[1] = ((part == 1u) && (x > ends[1])) ? x : ends[1];
    }
    cli_check((found == 7u) && (shown_read().graph_favor_mode == R2D_SKELETON_FAVOR_FAVOR) &&
                  near(shown_read().graph_favor, 0.0f),
              "the strip holds the mode button, the slider and the heart, with Favor at the middle");
    const int half = (ends[1] + 1 - ends[0]) / 2;
    const int middle = ends[0] + half;
    const unsigned int slider = R2D_SKELETONVIEW_FAVORING + 1u;
    cli_check((key_pressed(work, frame, slider, middle - (half / 2), strip_y, 0u, 1u) == (int)WORK_EDITED) &&
                  view_holds(key, "time 1\nroot.rotate(deg 90)\n") && near(shown_read().graph_favor, -0.5f) &&
                  shown_read().graph_favoring,
              "a press half way to the left end moves the key half way to the key before it");
    cli_check((moved_to(work, frame, middle - half - (half / 2), strip_y, 0u) == WORK_EDITED) &&
                  view_holds(key, "time 1\nroot.rotate(deg -90)\n"),
              "a place past the left end goes past the key before it");
    cli_check((moved_to(work, frame, middle + half, strip_y, 0u) == WORK_EDITED) &&
                  view_holds(key, "time 1\nroot.rotate(deg 180)\n"),
              "the right end keeps the last key, as no key comes after it");
    cli_check(undone(work, frame, key) && !shown_read().graph_favoring, "one undo takes back the drag");
    const unsigned int mode = R2D_SKELETONVIEW_FAVORING;
    cli_check((key_pressed(work, frame, mode, 0, 0, 0u, 1u) == (int)WORK_TAKEN) &&
                  (shown_read().graph_favor_mode == R2D_SKELETON_FAVOR_BLEND) &&
                  (key_pressed(work, frame, mode, 0, 0, MOD_SHIFT, 1u) == (int)WORK_TAKEN) &&
                  (shown_read().graph_favor_mode == R2D_SKELETON_FAVOR_FAVOR) &&
                  (key_pressed(work, frame, mode, 0, 0, MOD_SHIFT, 1u) == (int)WORK_TAKEN) &&
                  (shown_read().graph_favor_mode == R2D_SKELETON_FAVOR_STORE),
              "the mode button steps to the next mode, and Shift steps back past the first");
    EMBED_CALL(r2d_skeleton_favor.moded, R2dSkeletonEditorCfg, .at = R2D_SKELETON_FAVOR_SETUP);
    cli_check((key_pressed(work, frame, slider, middle + (half / 2), strip_y, 0u, 1u) == (int)WORK_EDITED) &&
                  view_holds(key, "time 1\nroot.rotate(deg 90)\n"),
              "Setup moves the key half way to the setup pose");
    EMBED_CALL(window_work.released, WorkCfg, .work = work, .frame = frame);
    cli_check((pressed(work, frame, R2D_SKELETONVIEW_FAVORING + 2u) == (int)WORK_TAKEN) &&
                  near(shown_read().graph_favor, 0.0f) && view_holds(key, "time 1\nroot.rotate(deg 90)\n"),
              "the heart puts the slider at its middle and keeps the key where it is");
    cli_check(undone(work, frame, key), "one undo takes back the drag of Setup");
    EMBED_CALL(r2d_skeleton_favor.moded, R2dSkeletonEditorCfg, .at = R2D_SKELETON_FAVOR_AVERAGE_CURVE);
    cli_check((key_pressed(work, frame, slider, middle + half, strip_y, 0u, 1u) == (int)WORK_EDITED) &&
                  view_holds(key, "time 1\nroot.rotate(deg 90)\n") && undone(work, frame, key),
              "Average (curve) at the right end puts the key at the average of the keys around it");
    EMBED_CALL(r2d_skeleton_favor.moded, R2dSkeletonEditorCfg, .at = R2D_SKELETON_FAVOR_FAVOR);
    const unsigned int last = shown_read().graph[2].first_key + 1u;
    (void)EMBED_CALL(r2d_skeleton_graph.keyed, R2dSkeletonEditorCfg, .at = last, .adds = 1);
    (void)EMBED_CALL(r2d_skeleton_sheet.framed, R2dSkeletonEditorCfg, .at = 1u);
    cli_check(!plot_key_selected(0u) && !plot_key_selected(1u) &&
                  (key_pressed(work, frame, slider, middle - (half / 2), strip_y, 0u, 1u) == (int)WORK_EDITED) &&
                  view_holds(key, "time 0.5\nroot.rotate(deg 45)\ntime 1\n"),
              "a drag with no selection keys the curve on show at the frame, then moves that key");
    cli_check(undone(work, frame, key) && !plot_key_selected(0u) && !plot_key_selected(1u),
              "one undo takes back the key and its move, and the selection is empty");
    (void)EMBED_CALL(r2d_skeleton_graph.keyed, R2dSkeletonEditorCfg, .at = last);
    (void)EMBED_CALL(r2d_skeleton_sheet.framed, R2dSkeletonEditorCfg, .at = 0u);
}

// The press of the part `index` with the modifiers `mods`
static int pressed_with(Work *work, const WindowFrame *frame, unsigned int index, unsigned int mods)
{
    return EMBED_CALL(window_work.press, WorkCfg, .work = work, .frame = frame, .index = index, .mods = mods);
}

// The filters of the Graph. The filter button stands in the bar at the top of the Graph, and a press opens its menu
// over the viewport. Scale alone leaves out the rotate curve of the bone root, and Ctrl adds Rotate back. A right
// press turns the filters off and on. Reset puts each filter back, and a press outside the menu closes it
static void filter_checked(Work *work, const WindowFrame *frame, const char *key)
{
    const Rect rect = panel_body(frame, R2D_PANEL_FOOT);
    const int bar_y = rect.y + R2D_SKELETONVIEW_GAP + 1;
    int button_x = -1;
    view_looked(work, frame);
    for (int x = rect.x + rect.width - 1; x >= rect.x; x -= 1)
    {
        button_x = (part_looked(x, bar_y) == R2D_SKELETONVIEW_FILTERING) ? x : button_x;
    }
    const ViewInput on_bone = {.type = VIEW_POSITION, .row = 5ULL, .column = 0ULL};
    view_input(key, &on_bone);
    (void)EMBED_CALL(r2d_skeleton_editor.step, R2dSkeletonEditorCfg, .key = key);
    const unsigned int all = shown_read().graph_rows;
    cli_check((button_x >= 0) && (all == 3u) && !shown_read().filtering &&
                  (shown_read().filter == R2D_SKELETON_FILTER_ALL),
              "the bar holds the filter button, and the filters start off with each filter in the mask");
    cli_check((pressed(work, frame, R2D_SKELETONVIEW_FILTERING) == (int)WORK_TAKEN) && shown_read().filter_open,
              "a press on the filter button opens its menu");
    // the first column of the menu stands over the button
    unsigned int found = 0u;
    view_looked(work, frame);
    for (int y = bar_y; y >= frame->editor.y; y -= 1)
    {
        const unsigned int part = part_looked(button_x + R2D_SKELETONVIEW_PAD + 2, y) - R2D_SKELETONVIEW_FILTER;
        // each word found sets its bit
        found |= (part < R2D_SKELETONVIEW_FILTER_WORDS) ? (1u << part) : 0u;
    }
    const unsigned int column = (1u << R2D_SKELETON_FILTER_ROTATE) | (1u << R2D_SKELETON_FILTER_TRANSLATE) |
                                (1u << R2D_SKELETON_FILTER_SCALE) | (1u << R2D_SKELETON_FILTER_SHEAR) |
                                (1u << R2D_SKELETON_FILTER_RGBA) | (1u << R2D_SKELETON_FILTER_DRAWORDER) |
                                (1u << R2D_SKELETON_FILTERS);
    cli_check((found & column) == column, "the menu holds the words of the first column of the menu of Spine");
    const unsigned int scale = (1u << R2D_SKELETON_FILTER_SCALE_X) | (1u << R2D_SKELETON_FILTER_SCALE_Y);
    cli_check((pressed(work, frame, R2D_SKELETONVIEW_FILTER + R2D_SKELETON_FILTER_SCALE) == (int)WORK_TAKEN) &&
                  shown_read().filtering && (shown_read().filter == scale) && (shown_read().graph_rows == all - 1u),
              "a press on Scale picks it alone, and the Graph leaves out the rotate curve");
    cli_check((pressed_with(work, frame, R2D_SKELETONVIEW_FILTER + R2D_SKELETON_FILTER_ROTATE, MOD_CONTROL) ==
               (int)WORK_TAKEN) &&
                  (shown_read().filter == (scale | (1u << R2D_SKELETON_FILTER_ROTATE))) &&
                  (shown_read().graph_rows == all),
              "Ctrl adds Rotate to the mask, and the rotate curve shows again");
    cli_check((pressed_with(work, frame, R2D_SKELETONVIEW_FILTER + R2D_SKELETON_FILTER_ROTATE, MOD_SHIFT) ==
               (int)WORK_TAKEN) &&
                  (shown_read().filter == scale) && (shown_read().graph_rows == all - 1u),
              "Shift takes Rotate out of the mask again");
    cli_check((EMBED_CALL(window_work.right_press, WorkCfg, .work = work, .frame = frame,
                          .index = R2D_SKELETONVIEW_FILTERING) == WORK_TAKEN) &&
                  !shown_read().filtering && (shown_read().graph_rows == all),
              "a right press on the filter button turns the filters off");
    cli_check((pressed(work, frame, R2D_SKELETONVIEW_FILTER + R2D_SKELETON_FILTERS) == (int)WORK_TAKEN) &&
                  shown_read().filtering && (shown_read().graph_rows == all - 1u),
              "Filter in the menu turns the filters on again");
    const unsigned int tool = shown_read().tool;
    cli_check((pressed(work, frame, R2D_SKELETONVIEW_FILTER + R2D_SKELETON_FILTER_TOOL) == (int)WORK_TAKEN) &&
                  (shown_read().graph_rows == ((tool == REDDO2D_TOOL_ROTATE) ? all : (all - 1u))),
              "Current tool shows the curves of the bone transform of the tool alone");
    cli_check((pressed(work, frame, R2D_SKELETONVIEW_FILTER + R2D_SKELETON_FILTERS + 1u) == (int)WORK_TAKEN) &&
                  (shown_read().filter == R2D_SKELETON_FILTER_ALL) && (shown_read().graph_rows == all),
              "Reset puts each filter in the mask");
    (void)pressed(work, frame, R2D_SKELETONVIEW_FILTER + R2D_SKELETON_FILTERS);
    cli_check((pressed(work, frame, R2D_SKELETONVIEW_TAB + 1u) == (int)WORK_TAKEN) && !shown_read().filter_open &&
                  !shown_read().filtering,
              "a press outside the menu closes it, and the press goes on");
}

// Lock, Refresh and Select, each under its place in the bar at the top of the Graph. The lock keeps the bone root
// while the cursor moves to the slot. Refresh shows the slot, which has no keys, and the lock stays. Select puts the
// cursor on the first record on show. A second press on the lock follows the cursor again
static void lock_checked(Work *work, const WindowFrame *frame, const char *key)
{
    const Rect rect = panel_body(frame, R2D_PANEL_FOOT);
    const int bar_y = rect.y + R2D_SKELETONVIEW_GAP + 1;
    unsigned int found = 0u;
    view_looked(work, frame);
    for (int x = rect.x; x < rect.x + rect.width; x += 1)
    {
        const unsigned int part = part_looked(x, bar_y) - R2D_SKELETONVIEW_LOCKING;
        // each part found sets its bit
        found |= (part < 4u) ? (1u << part) : 0u;
    }
    const ViewInput on_bone = {.type = VIEW_POSITION, .row = 5ULL, .column = 0ULL};
    const ViewInput on_slot = {.type = VIEW_POSITION, .row = 6ULL, .column = 0ULL};
    const ViewInput on_head = {.type = VIEW_POSITION, .row = 0ULL, .column = 0ULL};
    view_input(key, &on_bone);
    (void)EMBED_CALL(r2d_skeleton_editor.step, R2dSkeletonEditorCfg, .key = key);
    cli_check((found == 15u) && !shown_read().locked && (shown_read().graph_rows == 3u),
              "the bar holds Lock, Refresh, Select and Key shown, and the Graph shows the bone of the cursor");
    cli_check((pressed(work, frame, R2D_SKELETONVIEW_LOCKING) == (int)WORK_TAKEN) && shown_read().locked,
              "a press on the lock locks the Graph");
    view_input(key, &on_slot);
    (void)EMBED_CALL(r2d_skeleton_editor.step, R2dSkeletonEditorCfg, .key = key);
    cli_check(shown_read().graph_rows == 3u, "the lock keeps the bone while the cursor is on the slot");
    cli_check((pressed(work, frame, R2D_SKELETONVIEW_LOCKING + 1u) == (int)WORK_TAKEN) &&
                  (shown_read().graph_rows == 3u) && shown_read().locked,
              "Refresh shows the bone of the slot of the cursor, and the lock stays");
    view_input(key, &on_bone);
    (void)EMBED_CALL(r2d_skeleton_editor.step, R2dSkeletonEditorCfg, .key = key);

    cli_check((pressed(work, frame, R2D_SKELETONVIEW_LOCKING + 1u) == (int)WORK_TAKEN) &&
                  (shown_read().graph_rows == 3u),
              "Refresh shows the bone of the cursor");
    view_input(key, &on_head);
    (void)EMBED_CALL(r2d_skeleton_editor.step, R2dSkeletonEditorCfg, .key = key);
    Position cursor = {0ULL, 0ULL};
    cli_check((pressed(work, frame, R2D_SKELETONVIEW_LOCKING + 2u) == (int)WORK_CURSOR) &&
                  EMBED_CALL(view_cursor_table.cursor, ViewCursorCfg, .key = key, .cursor = &cursor) &&
                  (cursor.line == 5ULL),
              "Select puts the cursor on the statement of the bone on show");
    cli_check((pressed(work, frame, R2D_SKELETONVIEW_LOCKING) == (int)WORK_TAKEN) && !shown_read().locked &&
                  (shown_read().graph_rows == 3u),
              "a second press on the lock unlocks the Graph, which follows the cursor on the bone");
}

// Key shown in the bar of the Graph, then Ctrl+Shift+L. At frame 1 each keys the rotate of the bone on show, half way
// along its curve, as one step of undo. One undo takes back each
static void key_shown_checked(Work *work, const WindowFrame *frame, const char *key)
{
    (void)EMBED_CALL(r2d_skeleton_sheet.framed, R2dSkeletonEditorCfg, .at = 1u);
    cli_check((pressed(work, frame, R2D_SKELETONVIEW_LOCKING + 3u) == (int)WORK_EDITED) &&
                  view_holds(key, "time 0.5\nroot.rotate(deg 90)\ntime 1\n"),
              "Key shown keys the curve on show at the frame on show");
    cli_check(undone(work, frame, key), "one undo takes back Key shown");
    cli_check(!plot_key_selected(0u) && plot_key_selected(1u),
              "the last key stays selected after the undo, at its line before Key shown");
    cli_check((EMBED_CALL(window_work.key, WorkCfg, .work = work, .frame = frame, .name = "Mod+Shift+L") ==
               (int)WORK_EDITED) &&
                  view_holds(key, "time 0.5\nroot.rotate(deg 90)\ntime 1\n"),
              "Ctrl+Shift+L keys the curve on show");
    cli_check(undone(work, frame, key), "one undo takes back Ctrl+Shift+L");
    (void)EMBED_CALL(r2d_skeleton_sheet.framed, R2dSkeletonEditorCfg, .at = 0u);
}

// the key `name` given to the view, with its answer
static int key_typed(Work *work, const WindowFrame *frame, const char *name)
{
    return EMBED_CALL(window_work.key, WorkCfg, .work = work, .frame = frame, .name = name);
}

// Ctrl+C keeps the first key of rotate, and Ctrl+V at frame 1 puts it there, selected. Ctrl+X takes the first key
// out, and Ctrl+V at frame 0 puts it back. One undo takes back each edit
static void clipboard_checked(Work *work, const WindowFrame *frame, const char *key)
{
    const unsigned int first = shown_read().graph[2].first_key;
    (void)EMBED_CALL(r2d_skeleton_graph.keyed, R2dSkeletonEditorCfg, .at = first);
    cli_check((key_typed(work, frame, "Mod+C") == (int)WORK_TAKEN) &&
                  (EMBED_CALL(r2d_skeleton_sheet.framed, R2dSkeletonEditorCfg, .at = 1u) != 0) &&
                  (key_typed(work, frame, "Mod+V") == (int)WORK_EDITED) &&
                  view_holds(key, "time 0.5\nroot.rotate(deg 0)\ntime 1\n") && !plot_key_selected(0u) &&
                  plot_key_selected(1u),
              "Ctrl+C then Ctrl+V puts a copy of the key at the frame on show, and the copy is the selection");
    cli_check(undone(work, frame, key), "one undo takes back the paste");
    (void)EMBED_CALL(r2d_skeleton_graph.keyed, R2dSkeletonEditorCfg, .at = first);
    cli_check((key_typed(work, frame, "Mod+X") == (int)WORK_EDITED) && !view_holds(key, "deg 0)") &&
                  (EMBED_CALL(r2d_skeleton_sheet.framed, R2dSkeletonEditorCfg, .at = 0u) != 0) &&
                  (key_typed(work, frame, "Mod+V") == (int)WORK_EDITED) &&
                  view_holds(key, "time 0\nroot.rotate(deg 0)\ntime 1\nroot.rotate(deg 180)\nend\n"),
              "Ctrl+X takes the key out, and Ctrl+V at its frame puts it back");
    const ViewInput undo = {.type = EDITOR_VIEW_KEY, .name = "undo"};
    view_input(key, &undo);
    (void)EMBED_CALL(r2d_skeleton_editor.step, R2dSkeletonEditorCfg, .key = key);
    cli_check(undone(work, frame, key), "two undos take back the paste and the cut");
    (void)EMBED_CALL(r2d_skeleton_graph.keyed, R2dSkeletonEditorCfg, .at = first + 1u);
    (void)EMBED_CALL(r2d_skeleton_sheet.framed, R2dSkeletonEditorCfg, .at = 0u);
}

// the most rows of the plot that a check keeps
#define PLOT_ROWS 512

// the pixels of the column `x` of `plot` kept in `kept`, PLOT_ROWS at most
static void plot_column_kept(const Raster *raster, Rect plot, int x, Color *kept)
{
    for (int row = 0; (row < plot.height) && (row < PLOT_ROWS); row += 1)
    {
        kept[row] = pixel_at(raster, x, plot.y + row);
    }
}

// the count of the rows of the column `x` of `plot` that are not `kept` and that neither form holds in `color`
static int plot_column_changed(const Raster *raster, Rect plot, int x, const Color *kept, Color color)
{
    int changed = 0;
    for (int row = 0; (row < plot.height) && (row < PLOT_ROWS); row += 1)
    {
        const Color now = pixel_at(raster, x, plot.y + row);
        changed += (now != kept[row]) && (now != color) && (kept[row] != color);
    }
    return changed;
}

// Repeat, the loop of the playback, and the arrow under frame 0. The animation has 2 frames, and its keys are 0 at
// frame 0 and 180 at frame 2. With the loop off, the setup pose 0 holds before frame 0 and 180 holds after frame 2.
// With the loop on, the curve stands dim before and after the animation, in a color that blends with the ground. The
// arrow moves the plot to the right
static void repeat_checked(Raster *raster, Work *work, const WindowFrame *frame, const Palette *palette)
{
    const Rect plot = plot_placed(frame);
    const int looped = shown_read().loop;
    if (looped)
    {
        (void)EMBED_CALL(r2d_skeleton_editor.played, R2dSkeletonEditorCfg, .control = R2D_SKELETON_EDITOR_LOOP);
    }
    const float after[2] = {2.1f, 180.0f};
    const float before[2] = {-0.1f, 0.0f};
    int place[4] = {0};
    plot_point(plot, after, &place[0], &place[1]);
    plot_point(plot, before, &place[2], &place[3]);
    drawn(raster, work, frame, palette);
    cli_check((shown_read().span->frames == 2u) && column_holds(raster, place[0], place[1], palette->mark[1]) &&
                  column_holds(raster, place[2], place[3], palette->mark[1]),
              "with the loop off, the setup pose holds before the first key and the last value after the last key");
    static Color kept[2][PLOT_ROWS];
    plot_column_kept(raster, plot, place[0], kept[0]);
    plot_column_kept(raster, plot, place[2], kept[1]);
    (void)EMBED_CALL(r2d_skeleton_editor.played, R2dSkeletonEditorCfg, .control = R2D_SKELETON_EDITOR_LOOP);
    drawn(raster, work, frame, palette);
    cli_check(shown_read().loop && (plot_column_changed(raster, plot, place[0], kept[0], palette->mark[1]) > 0) &&
                  (plot_column_changed(raster, plot, place[2], kept[1], palette->mark[1]) > 0) &&
                  !column_holds(raster, place[0], place[1], palette->mark[1]),
              "with the loop on, the curve stands dim before and after the animation");
    if (!looped)
    {
        (void)EMBED_CALL(r2d_skeleton_editor.played, R2dSkeletonEditorCfg, .control = R2D_SKELETON_EDITOR_LOOP);
    }
    const float zero[2] = {0.0f, 0.0f};
    int zero_x = 0;
    int zero_y = 0;
    plot_point(plot, zero, &zero_x, &zero_y);
    const int side = (int)R2D_SKELETONVIEW_ICON;
    const R2dSkeletonEditorShown shown = shown_read();
    cli_check((EMBED_CALL(window_work.hit, WorkCfg, .work_read = work, .frame = frame, .x = zero_x + 1 + (side / 2),
                          .y = plot.y + plot.height - (side / 2)) == R2D_SKELETONVIEW_PLOT_BEFORE) &&
                  (pressed(work, frame, R2D_SKELETONVIEW_PLOT_BEFORE) == (int)WORK_TAKEN) &&
                  near(shown_read().plot[0], shown.plot[0] - (shown.plot[2] / 4.0f)) && !shown_read().graph_auto,
              "the arrow under frame 0 moves the plot a quarter of its frames to the right, and Auto goes off");
    // Auto on fits the plot to its curves again
    (void)pressed(work, frame, R2D_SKELETONVIEW_PLOTTING + 1u);
    if (!shown.graph_auto)
    {
        (void)pressed(work, frame, R2D_SKELETONVIEW_PLOTTING + 1u);
    }
    cli_check(near(shown_read().plot[0], shown.plot[0]) && (shown_read().graph_auto == shown.graph_auto),
              "Auto fits the plot again");
}

// the cursor of the text on the line `row` from 0, and one step of the editor after it
static void cursor_stepped(const char *key, unsigned long long row)
{
    const ViewInput placed = {.type = VIEW_POSITION, .row = row, .column = 0ULL};
    view_input(key, &placed);
    (void)EMBED_CALL(r2d_skeleton_editor.step, R2dSkeletonEditorCfg, .key = key);
}

// 1 where the Dopesheet shows `count` records, the first of them of the whole name `first`
static int sheet_records_shown(unsigned int count, const char *first)
{
    const R2dSkeletonEditorShown shown = shown_read();
    unsigned int records = 0u;
    const char *name = "";
    for (unsigned int row = shown.sheet_rows; row > 0u; row -= 1u)
    {
        const int record = shown.sheet[row - 1u].kind == REDDO2D_DOPESHEET_RECORD;
        name = record ? shown.sheet[row - 1u].record : name;
        records += (unsigned int)record;
    }
    return (records == count) && cellul.eq(&(CatenaFinitaCfg){.src = name, .other = first, .cap = 64ULL});
}

// The Dopesheet with a key of the slot root.body at time 1. Its bar holds Lock, Refresh, Select, Key shown and the
// filter button. With no selection it shows each record. The cursor on the statement of the bone selects it, and the
// Dopesheet shows the bone alone.
//
// A cursor on a key keeps the bone. The lock keeps the bone while the cursor moves to the slot, and Refresh shows the
// bone of the slot. The statement of the animation selects no record.
//
// The filters of the Dopesheet stay apart from those of the Graph. One undo takes back the key of the slot
static void sheet_rows_checked(Work *work, const WindowFrame *frame, const char *key)
{
    const Rect rect = panel_body(frame, R2D_PANEL_FOOT);
    const int bar_y = rect.y + R2D_SKELETONVIEW_GAP + 1;
    unsigned int found = 0u;
    view_looked(work, frame);
    for (int x = rect.x; x < rect.x + rect.width; x += 1)
    {
        const unsigned int index = part_looked(x, bar_y);
        const unsigned int part = index - R2D_SKELETONVIEW_LOCKING;
        // each part found sets its bit, and the filter button sets the bit after them
        found |= (part < 4u) ? (1u << part) : 0u;
        found |= (index == R2D_SKELETONVIEW_FILTERING) ? 16u : 0u;
    }
    cursor_stepped(key, 12ULL);
    static const char s_attached[] = "root.body.attachment(square)\n";
    const ViewInput attached = {.type = VIEW_REPLACE,
                                .text = s_attached,
                                .length = sizeof(s_attached) - 1u,
                                .from = {16ULL, 0ULL},
                                .to = {16ULL, 0ULL}};
    view_input(key, &attached);
    (void)EMBED_CALL(r2d_skeleton_editor.step, R2dSkeletonEditorCfg, .key = key);
    cli_check((found == 31u) && view_holds(key, "time 1\nroot.body.attachment(square)\nroot.rotate(deg 180)\nend\n") &&
                  sheet_records_shown(1u, "root") && (shown_read().sheet[1].keys == 3u),
              "the bar of the Dopesheet holds Lock, Refresh, Select, Key shown and the filter, and the key of the slot "
              "is under its bone");
    cursor_stepped(key, 5ULL);
    cli_check(sheet_records_shown(1u, "root"), "the cursor on the statement of the bone shows the bone alone");
    cursor_stepped(key, 14ULL);
    cli_check(sheet_records_shown(1u, "root"), "a cursor on a key keeps the bone");
    cli_check((pressed(work, frame, R2D_SKELETONVIEW_LOCKING) == (int)WORK_TAKEN) && shown_read().locked,
              "a press on the lock locks the Dopesheet");
    cursor_stepped(key, 6ULL);
    cli_check(sheet_records_shown(1u, "root"), "the lock keeps the bone while the cursor is on the slot");
    cli_check((pressed(work, frame, R2D_SKELETONVIEW_LOCKING + 1u) == (int)WORK_TAKEN) &&
                  sheet_records_shown(1u, "root") && shown_read().locked,
              "Refresh shows the bone of the slot of the selection, and the lock stays");
    cli_check((pressed(work, frame, R2D_SKELETONVIEW_LOCKING) == (int)WORK_TAKEN) && !shown_read().locked &&
                  sheet_records_shown(1u, "root"),
              "a second press on the lock unlocks the Dopesheet");
    cursor_stepped(key, 12ULL);
    cli_check(sheet_records_shown(1u, "root"), "the statement of the animation selects no record, and each shows");
    Position cursor = {0ULL, 0ULL};
    cli_check((pressed(work, frame, R2D_SKELETONVIEW_LOCKING + 2u) == (int)WORK_CURSOR) &&
                  EMBED_CALL(view_cursor_table.cursor, ViewCursorCfg, .key = key, .cursor = &cursor) &&
                  (cursor.line == 5ULL),
              "Select puts the cursor on the statement of the first record on show");
    cursor_stepped(key, 12ULL);
    const unsigned int rotate = 1u << R2D_SKELETON_FILTER_ROTATE;
    cli_check((pressed(work, frame, R2D_SKELETONVIEW_FILTERING) == (int)WORK_TAKEN) && shown_read().filter_open,
              "a press on the filter button of the Dopesheet opens its menu");
    cli_check((pressed(work, frame, R2D_SKELETONVIEW_FILTER + R2D_SKELETON_FILTER_ROTATE) == (int)WORK_TAKEN) &&
                  shown_read().filtering && (shown_read().filter == rotate) && (shown_read().sheet[1].keys == 2u),
              "a press on Rotate picks it alone, and the Dopesheet leaves out the key of the slot");
    cli_check((pressed(work, frame, R2D_SKELETONVIEW_TAB + R2D_SKELETON_EDITOR_GRAPH) == (int)WORK_TAKEN) &&
                  !shown_read().filter_open && !shown_read().filtering &&
                  (shown_read().filter == R2D_SKELETON_FILTER_ALL),
              "the Graph keeps its own filters");
    (void)pressed(work, frame, R2D_SKELETONVIEW_TAB + R2D_SKELETON_EDITOR_DOPESHEET);
    cli_check(shown_read().filtering && (shown_read().filter == rotate) &&
                  (EMBED_CALL(window_work.right_press, WorkCfg, .work = work, .frame = frame,
                              .index = R2D_SKELETONVIEW_FILTERING) == WORK_TAKEN) &&
                  !shown_read().filtering && (shown_read().sheet[1].keys == 3u),
              "the Dopesheet keeps its filters, and a right press turns them off");
    (void)pressed(work, frame, R2D_SKELETONVIEW_FILTER + R2D_SKELETON_FILTERS + 1u);
    cli_check(undone(work, frame, key), "one undo takes back the key of the slot");
}

// The clipboard buttons of the strip at the foot of the Dopesheet, with a second bone tip. Copy of the first key of
// root, then Paste at frame 1 with the cursor on the statement of tip, puts the key onto tip. Cut takes the key out,
// and Delete deletes it. One undo takes back each edit, and one more the bone
static void clip_buttons_checked(Work *work, const WindowFrame *frame, const char *key)
{
    const Rect rect = panel_body(frame, R2D_PANEL_FOOT);
    const int foot_y = rect.y + rect.height - R2D_SKELETONVIEW_BAR + R2D_SKELETONVIEW_GAP + 1;
    unsigned int found = 0u;
    view_looked(work, frame);
    for (int x = rect.x; x < rect.x + rect.width; x += 1)
    {
        const unsigned int part = part_looked(x, foot_y) - R2D_SKELETONVIEW_CLIPPING;
        // each button found sets its bit
        found |= (part < R2D_SKELETONVIEW_CLIP_WORDS) ? (1u << part) : 0u;
    }
    static const char s_tip[] = "bone tip length 2\n";
    const ViewInput tipped = {
        .type = VIEW_REPLACE, .text = s_tip, .length = sizeof(s_tip) - 1u, .from = {6ULL, 0ULL}, .to = {6ULL, 0ULL}};
    view_input(key, &tipped);
    (void)EMBED_CALL(r2d_skeleton_editor.step, R2dSkeletonEditorCfg, .key = key);
    // the statement of the animation is on the line 14 now, and it selects no record
    cursor_stepped(key, 13ULL);
    (void)EMBED_CALL(r2d_skeleton_sheet.keyed, R2dSkeletonEditorCfg, .at = shown_read().sheet[1].first);
    cli_check((found == 15u) && (pressed(work, frame, R2D_SKELETONVIEW_CLIPPING) == (int)WORK_TAKEN),
              "the foot of the Dopesheet holds Copy, Cut, Delete and Paste, and Copy keeps the selected key");
    cursor_stepped(key, 6ULL);
    (void)EMBED_CALL(r2d_skeleton_sheet.framed, R2dSkeletonEditorCfg, .at = 1u);
    cli_check((pressed(work, frame, R2D_SKELETONVIEW_CLIPPING + 3u) == (int)WORK_EDITED) &&
                  view_holds(key, "time 0.5\ntip.rotate(deg 0)\ntime 1\n"),
              "Paste with the bone tip selected puts the key of root onto tip at the frame on show");
    cli_check(undone(work, frame, key), "one undo takes back the paste onto tip");
    cursor_stepped(key, 13ULL);
    (void)EMBED_CALL(r2d_skeleton_sheet.keyed, R2dSkeletonEditorCfg, .at = shown_read().sheet[1].first);
    cli_check((pressed(work, frame, R2D_SKELETONVIEW_CLIPPING + 1u) == (int)WORK_EDITED) &&
                  !view_holds(key, "root.rotate(deg 0)"),
              "Cut takes the selected key out");
    cli_check(undone(work, frame, key), "one undo takes back the cut");
    (void)EMBED_CALL(r2d_skeleton_sheet.keyed, R2dSkeletonEditorCfg, .at = shown_read().sheet[1].first);
    cli_check((pressed(work, frame, R2D_SKELETONVIEW_CLIPPING + 2u) == (int)WORK_EDITED) &&
                  !view_holds(key, "root.rotate(deg 0)"),
              "Delete deletes the selected key");
    cli_check(undone(work, frame, key), "one undo takes back the delete");
    const ViewInput undo = {.type = EDITOR_VIEW_KEY, .name = "undo"};
    view_input(key, &undo);
    (void)EMBED_CALL(r2d_skeleton_editor.step, R2dSkeletonEditorCfg, .key = key);
    cli_check(!view_holds(key, "bone tip") && undone(work, frame, key), "one more undo takes back the bone");
    cursor_stepped(key, 12ULL);
    (void)EMBED_CALL(r2d_skeleton_sheet.keyed, R2dSkeletonEditorCfg, .at = shown_read().sheet[1].first + 1u);
    (void)EMBED_CALL(r2d_skeleton_sheet.framed, R2dSkeletonEditorCfg, .at = 0u);
}

// the slides of the lists stepped to their end, frame by frame. 1 where they end inside a second
static int slides_ended(void)
{
    unsigned long long now = clock_milliseconds();
    for (unsigned int frame = 0u; (frame < 64u) && r2d_skeletonview_slides_move(); frame += 1u)
    {
        now += 16ULL;
        (void)r2d_skeletonview_slides_stepped(now);
    }
    return !r2d_skeletonview_slides_move();
}

// a view setting put on or off
static void setting_put(unsigned int at, int on)
{
    EMBED_CALL(r2d_skeleton_sheet.setting_set, R2dSkeletonEditorCfg, .at = at, .on = on);
}

// The columns of the Dopesheet of the animation turn, 3 of them. The wheel over the ruler zooms them round the pointer,
// and a right drag pans them and the rows. While Current is on, the columns follow the frame on show in a playback
static void sheet_view_checked(Work *work, const WindowFrame *frame, const char *key)
{
    const Rect rect = panel_body(frame, R2D_PANEL_FOOT);
    const int ruler_x = rect.x + R2D_SKELETONVIEW_NAMES_WIDTH;
    const int width = rect.width - R2D_SKELETONVIEW_NAMES_WIDTH;
    const int sheet_y = rect.y;
    const int ruler_y = sheet_y + R2D_SKELETONVIEW_BAR + 2;
    const int row_y = sheet_y + R2D_SKELETONVIEW_BAR + (2 * R2D_SKELETONVIEW_ROW) + (R2D_SKELETONVIEW_ROW / 2);
    cli_check((shown_read().sheet_from == 0.0f) && (shown_read().sheet_across == 3.0f),
              "the Dopesheet shows each frame and the end of the last at first");
    (void)EMBED_CALL(window_work.wheel, WorkCfg, .work = work, .frame = frame, .x = ruler_x + width - 1, .y = ruler_y,
                     .rows = -10);
    (void)slides_ended();
    const unsigned int row_first = shown_read().sheet_first;
    (void)EMBED_CALL(window_work.wheel, WorkCfg, .work = work, .frame = frame, .x = rect.x + 20, .y = row_y, .rows = 1);
    cli_check((shown_read().sheet_first == (row_first + 1u)) && r2d_skeletonview_slides_move() && slides_ended(),
              "with Smooth scrolling, the rows of the Dopesheet slide for a moment after the wheel");
    setting_put(R2D_SKELETON_SETTING_SMOOTH_SCROLL, 0);
    (void)EMBED_CALL(window_work.wheel, WorkCfg, .work = work, .frame = frame, .x = rect.x + 20, .y = row_y,
                     .rows = -1);
    cli_check((shown_read().sheet_first == row_first) && !r2d_skeletonview_slides_move(),
              "with Smooth scrolling off, the rows stand at their places at once");
    setting_put(R2D_SKELETON_SETTING_SMOOTH_SCROLL, 1);
    const float from = shown_read().sheet_from;
    // the middle of the column of frame 2 is a few hundred pixels from the ruler, far inside an int
    const int key_x = ruler_x + (int)((2.5f - from) * ((float)width / 2.0f));
    cli_check((shown_read().sheet_across == 2.0f) && (from > 0.9f) && (from < 1.0f) &&
                  (EMBED_CALL(window_work.hit, WorkCfg, .work_read = work, .frame = frame, .x = key_x, .y = row_y) ==
                   R2D_SKELETONVIEW_KEYS + shown_read().sheet[1].first + 1u),
              "the wheel over the ruler zooms in round the pointer to 2 columns, and the keys move with the columns");
    const int middle_x = ruler_x + (width / 2);
    cli_check((EMBED_CALL(window_work.right_press, WorkCfg, .work = work, .frame = frame,
                          .index = R2D_SKELETONVIEW_SHEET, .x = middle_x, .y = row_y) == WORK_TAKEN) &&
                  (EMBED_CALL(window_work.moved, WorkCfg, .work = work, .frame = frame, .x = middle_x + (width / 2),
                              .y = row_y - R2D_SKELETONVIEW_ROW) == WORK_TAKEN) &&
                  (shown_read().sheet_from == 0.0f) && (shown_read().sheet_first == 1u),
              "a right drag pans the columns to the first frame and the rows up by one row");
    (void)EMBED_CALL(window_work.moved, WorkCfg, .work = work, .frame = frame, .x = middle_x, .y = row_y);
    EMBED_CALL(window_work.released, WorkCfg, .work = work, .frame = frame);
    const float panned = shown_read().sheet_from;
    (void)EMBED_CALL(window_work.moved, WorkCfg, .work = work, .frame = frame, .x = ruler_x, .y = row_y);
    cli_check((panned == from) && (shown_read().sheet_first == 0u) && (shown_read().sheet_from == from),
              "a drag back puts the columns and the rows back, and a move after the release pans nothing");
    (void)EMBED_CALL(window_work.right_press, WorkCfg, .work = work, .frame = frame, .index = R2D_SKELETONVIEW_SHEET,
                     .x = middle_x, .y = row_y);
    (void)EMBED_CALL(window_work.moved, WorkCfg, .work = work, .frame = frame, .x = middle_x - (width / 16), .y = row_y,
                     .mods = MOD_ALT);
    const float wider = shown_read().sheet_across;
    (void)EMBED_CALL(window_work.moved, WorkCfg, .work = work, .frame = frame, .x = middle_x, .y = row_y,
                     .mods = MOD_ALT);
    EMBED_CALL(window_work.released, WorkCfg, .work = work, .frame = frame);
    // a sixteenth of the width is one turn of the wheel
    cli_check((wider > 2.18f) && (wider < 2.21f) && near(shown_read().sheet_across, 2.0f) &&
                  near(shown_read().sheet_from, from),
              "Alt with a right drag to the left zooms the columns out, and a drag back puts them back");
    const int bar_y = sheet_y + R2D_SKELETONVIEW_GAP + 1;
    int found = 0;
    view_looked(work, frame);
    for (int x = rect.x; x < rect.x + rect.width; x += 1)
    {
        found |= part_looked(x, bar_y) == R2D_SKELETONVIEW_CURRENT;
    }
    cli_check(found && (pressed(work, frame, R2D_SKELETONVIEW_CURRENT) == (int)WORK_TAKEN) &&
                  shown_read().sheet_current,
              "Current stands in the bar of the Dopesheet, and a press turns it on");
    toast_gone(key);
    (void)EMBED_CALL(r2d_skeleton_sheet.framed, R2dSkeletonEditorCfg, .at = 1u);
    (void)pressed(work, frame, R2D_SKELETONVIEW_CONTROL + R2D_SKELETON_EDITOR_LOOP);
    (void)pressed(work, frame, R2D_SKELETONVIEW_CONTROL + R2D_SKELETON_EDITOR_PLAY);
    cli_check(stepped_at(key, EMBED_CALL(r2d_skeleton_editor.deadline_ms, R2dSkeletonEditorCfg, .key = key)) &&
                  (shown_read().at == 0u) && (shown_read().sheet_from == 0.0f),
              "with Current on, the columns follow the frame on show in a playback");
    (void)pressed(work, frame, R2D_SKELETONVIEW_CURRENT);
    (void)EMBED_CALL(window_work.right_press, WorkCfg, .work = work, .frame = frame, .index = R2D_SKELETONVIEW_SHEET,
                     .x = middle_x, .y = row_y);
    (void)EMBED_CALL(window_work.moved, WorkCfg, .work = work, .frame = frame, .x = middle_x - (width / 2), .y = row_y);
    EMBED_CALL(window_work.released, WorkCfg, .work = work, .frame = frame);
    const float kept = shown_read().sheet_from;
    (void)stepped_at(key, EMBED_CALL(r2d_skeleton_editor.deadline_ms, R2dSkeletonEditorCfg, .key = key));
    (void)stepped_at(key, EMBED_CALL(r2d_skeleton_editor.deadline_ms, R2dSkeletonEditorCfg, .key = key));
    cli_check(!shown_read().sheet_current && (shown_read().at == 0u) && (kept > 0.9f) &&
                  (shown_read().sheet_from == kept),
              "with Current off, the columns stay in a playback");
    (void)pressed(work, frame, R2D_SKELETONVIEW_CONTROL + R2D_SKELETON_EDITOR_PLAY);
    (void)pressed(work, frame, R2D_SKELETONVIEW_CONTROL + R2D_SKELETON_EDITOR_LOOP);
    (void)EMBED_CALL(window_work.wheel, WorkCfg, .work = work, .frame = frame, .x = ruler_x, .y = ruler_y, .rows = 10);
    cli_check((shown_read().sheet_across > 3.0f) && (shown_read().sheet_across <= 100.0f),
              "the wheel down over the ruler zooms out past the end of the animation");
    (void)EMBED_CALL(window_work.wheel, WorkCfg, .work = work, .frame = frame, .x = ruler_x, .y = ruler_y, .rows = 64);
    cli_check(shown_read().sheet_across == 100.0f, "a short animation has at most 100 columns across the view");
    EMBED_CALL(r2d_skeleton_timeline.fitted, R2dSkeletonEditorCfg, .key = NULL);
    cli_check((shown_read().sheet_from == 0.0f) && (shown_read().sheet_across == 3.0f),
              "a fit of the columns shows each key");
    (void)EMBED_CALL(r2d_skeleton_sheet.framed, R2dSkeletonEditorCfg, .at = 0u);
}

// The middle of the frame `at` of the ruler, in the columns that the editor shows
static int sheet_column_x(const WindowFrame *frame, unsigned int at)
{
    const Rect rect = panel_body(frame, R2D_PANEL_FOOT);
    const R2dSkeletonEditorShown shown = shown_read();
    const int x = rect.x + R2D_SKELETONVIEW_NAMES_WIDTH;
    const int width = rect.width - R2D_SKELETONVIEW_NAMES_WIDTH;
    const float across = (shown.sheet_across > 0.0f) ? shown.sheet_across : 1.0f;
    // a place of the ruler is a few thousand pixels, far inside a float and an int
    return x + (int)((((float)at + 0.5f) - shown.sheet_from) * ((float)width / across));
}

// Offset in the loop range from the frame 0 to the frame 3, whose keys hold 0. A drag of the key at the frame 2 by
// two frames goes past the end of the range, and comes back in at the frame 1. The key at the frame 4 is outside the
// range and stays. One undo takes back the drag
static void offset_range_checked(Work *work, const WindowFrame *frame, const char *key)
{
    const Rect rect = panel_body(frame, R2D_PANEL_FOOT);
    const int sheet_y = rect.y;
    const int row_y = sheet_y + R2D_SKELETONVIEW_BAR + (2 * R2D_SKELETONVIEW_ROW) + (R2D_SKELETONVIEW_ROW / 2);
    (void)EMBED_CALL(r2d_skeleton_sheet.framed, R2dSkeletonEditorCfg, .at = 0u);
    (void)pressed(work, frame, R2D_SKELETONVIEW_LOOPING);
    (void)EMBED_CALL(r2d_skeleton_sheet.framed, R2dSkeletonEditorCfg, .at = 3u);
    (void)pressed(work, frame, R2D_SKELETONVIEW_LOOPING + 1u);
    (void)pressed(work, frame, R2D_SKELETONVIEW_SHIFTING + 1u);
    // the keys of the bone root are at the frames 0, 2, 3 and 4, and the second is at the frame 2
    const unsigned int middle = R2D_SKELETONVIEW_KEYS + shown_read().sheet[1].first + 1u;
    cli_check((shown_read().loop_ends[0] == 0u) && (shown_read().loop_ends[1] == 3u) && shown_read().sheet_offset &&
                  (key_pressed(work, frame, middle, sheet_column_x(frame, 2u), row_y, 0u, 1u) == (int)WORK_CURSOR) &&
                  (moved_to(work, frame, sheet_column_x(frame, 4u), row_y, 0u) == WORK_EDITED) &&
                  view_holds(key, "time 0\nroot.rotate(deg 0)\ntime 0.5\nroot.rotate(deg 180)\ntime 1.5\n"
                                  "root.rotate(deg 0)\ntime 2\nroot.rotate(deg 90)\nend\n"),
              "Offset in the loop range brings a key past its end back in at its start");
    EMBED_CALL(window_work.released, WorkCfg, .work = work, .frame = frame);
    const ViewInput undo = {.type = EDITOR_VIEW_KEY, .name = "undo"};
    view_input(key, &undo);
    (void)EMBED_CALL(r2d_skeleton_editor.step, R2dSkeletonEditorCfg, .key = key);
    cli_check(view_holds(key, "time 1\nroot.rotate(deg 180)\ntime 1.5\nroot.rotate(deg 0)\ntime 2\n"),
              "one undo takes back the drag with Offset in the loop range");
    (void)pressed(work, frame, R2D_SKELETONVIEW_SHIFTING + 1u);
    (void)pressed(work, frame, R2D_SKELETONVIEW_LOOPING);
    (void)pressed(work, frame, R2D_SKELETONVIEW_LOOPING + 1u);
}

// The view settings of the Dopesheet. Toolbar and Rows start on, and Sync starts off. With Toolbar off, the place of
// Play and of Copy holds no control, and the rows rise to the top. With Rows off, the ruler starts at the left edge.
// Each turns back on
static void sheet_settings_checked(Work *work, const WindowFrame *frame)
{
    const Rect rect = panel_body(frame, R2D_PANEL_FOOT);
    const int sheet_y = rect.y;
    const int bar_y = sheet_y + R2D_SKELETONVIEW_GAP + 1;
    const int foot_y = rect.y + rect.height - R2D_SKELETONVIEW_BAR + R2D_SKELETONVIEW_GAP + 1;
    const int names_x = rect.x + 4;
    const int ruler_y = sheet_y + R2D_SKELETONVIEW_BAR + (R2D_SKELETONVIEW_ROW / 2);
    const R2dSkeletonEditorShown first = shown_read();
    unsigned int play = 0u;
    unsigned int copy = 0u;
    view_looked(work, frame);
    for (int x = rect.x; x < rect.x + rect.width; x += 1)
    {
        // the controls and the clipboard buttons found at their rows
        play |= (part_looked(x, bar_y) == R2D_SKELETONVIEW_CONTROL + R2D_SKELETON_EDITOR_PLAY) ? 1u : 0u;
        copy |= (part_looked(x, foot_y) == R2D_SKELETONVIEW_CLIPPING) ? 1u : 0u;
    }
    EMBED_CALL(r2d_skeleton_sheet.setting_turned, R2dSkeletonEditorCfg, .at = R2D_SKELETON_SETTING_TOOLBAR);
    unsigned int play_after = 0u;
    unsigned int copy_after = 0u;
    view_looked(work, frame);
    for (int x = rect.x; x < rect.x + rect.width; x += 1)
    {
        // a control or a clipboard button found after Toolbar turned off
        play_after |= (part_looked(x, bar_y) == R2D_SKELETONVIEW_CONTROL + R2D_SKELETON_EDITOR_PLAY) ? 1u : 0u;
        copy_after |= (part_looked(x, foot_y) == R2D_SKELETONVIEW_CLIPPING) ? 1u : 0u;
    }
    cli_check(first.view_settings[R2D_SKELETON_SETTING_TOOLBAR] && first.view_settings[R2D_SKELETON_SETTING_ROWS] &&
                  !first.view_settings[R2D_SKELETON_SETTING_SYNC] && (play == 1u) && (copy == 1u) &&
                  !shown_read().view_settings[R2D_SKELETON_SETTING_TOOLBAR] && (play_after == 0u) && (copy_after == 0u),
              "Toolbar starts on, and off it hides the bar of the Dopesheet and the strip at its foot");
    EMBED_CALL(r2d_skeleton_sheet.setting_turned, R2dSkeletonEditorCfg, .at = R2D_SKELETON_SETTING_TOOLBAR);
    const unsigned int named =
        EMBED_CALL(window_work.hit, WorkCfg, .work_read = work, .frame = frame, .x = names_x, .y = ruler_y);
    EMBED_CALL(r2d_skeleton_sheet.setting_turned, R2dSkeletonEditorCfg, .at = R2D_SKELETON_SETTING_ROWS);
    const unsigned int unnamed =
        EMBED_CALL(window_work.hit, WorkCfg, .work_read = work, .frame = frame, .x = names_x, .y = ruler_y);
    EMBED_CALL(r2d_skeleton_sheet.setting_turned, R2dSkeletonEditorCfg, .at = R2D_SKELETON_SETTING_ROWS);
    cli_check((named != R2D_SKELETONVIEW_RULER) && (unnamed == R2D_SKELETONVIEW_RULER) &&
                  shown_read().view_settings[R2D_SKELETON_SETTING_TOOLBAR] &&
                  shown_read().view_settings[R2D_SKELETON_SETTING_ROWS],
              "Rows off hides the names, and the ruler starts at the left edge. Each setting turns back on");
}

// The room that can hold the part `index` of the view. The Hierarchy holds the parts of a row of the tree, and the
// Inspector holds the properties. The whole editor is the room of each other part
static Rect part_room(const WindowFrame *frame, unsigned int index)
{
    static const unsigned int firsts[][3] = {
        {R2D_SKELETONVIEW_ROWS, R2D_SKELETON_EDITOR_TREE_ROWS, R2D_PANEL_HIERARCHY},
        {R2D_SKELETONVIEW_ROW_BUTTONS, R2D_SKELETON_EDITOR_TREE_ROWS, R2D_PANEL_HIERARCHY},
        {R2D_SKELETONVIEW_ROW_ARROWS, R2D_SKELETON_EDITOR_TREE_ROWS, R2D_PANEL_HIERARCHY},
        {R2D_SKELETONVIEW_ROW_CLIPS, R2D_SKELETON_EDITOR_TREE_ROWS, R2D_PANEL_HIERARCHY},
        {R2D_SKELETONVIEW_PROPERTIES, R2D_SKELETONVIEW_PROPERTY_WORDS, R2D_PANEL_INSPECTOR},
        {R2D_SKELETONVIEW_BONE_KEYS, R2D_SKELETONVIEW_BONE_PARTS, R2D_PANEL_INSPECTOR},
        {R2D_SKELETONVIEW_SLOT_KEYS, R2D_SKELETONVIEW_SLOT_PARTS, R2D_PANEL_INSPECTOR},
        {R2D_SKELETONVIEW_EVENT, R2D_SKELETON_EVENT_FIELDS, R2D_PANEL_INSPECTOR},
        {R2D_SKELETONVIEW_CONSTRAINT, R2D_SKELETON_CONSTRAINT_ROWS * R2D_SKELETONVIEW_CONSTRAINT_PARTS,
         R2D_PANEL_INSPECTOR},
        {R2D_SKELETONVIEW_CHOOSE, R2D_SKELETONVIEW_CHOOSE_WORDS, R2D_PANEL_INSPECTOR},
        {R2D_SKELETONVIEW_NOTES, R2D_SKELETON_EDITOR_TREE_ROWS * R2D_SKELETON_NOTES, R2D_PANEL_HIERARCHY}};
    for (unsigned long long at = 0ULL; at < (sizeof(firsts) / sizeof(firsts[0])); at += 1ULL)
    {
        if ((index >= firsts[at][0]) && (index < (firsts[at][0] + firsts[at][1])))
        {
            return panel_body(frame, firsts[at][2]);
        }
    }
    return frame->editor;
}

// The first place of the part `index` of the view, in steps of 2 pixels from the top left of its room. 1 where a place
// holds it. Steps of 16 pixels find a wide part soon, and the walk goes back from there to its first row and its first
// column. Then steps of 2 pixels find a small one
static int part_found(Work *work, const WindowFrame *frame, unsigned int index, int *x_out, int *y_out)
{
    const Rect rect = part_room(frame, index);
    int found = 0;
    view_looked(work, frame);
    for (int step = 16; !found && (step >= 2); step -= 14)
    {
        for (int y = rect.y; !found && (y < rect.y + rect.height); y += step)
        {
            for (int x = rect.x; !found && (x < rect.x + rect.width); x += step)
            {
                found = (part_looked(x, y) == index);
                *x_out = found ? x : *x_out;
                *y_out = found ? y : *y_out;
            }
        }
    }
    while (found && (*y_out - 2 >= rect.y) && (part_looked(*x_out, *y_out - 2) == index))
    {
        *y_out -= 2;
    }
    while (found && (*x_out - 2 >= rect.x) && (part_looked(*x_out - 2, *y_out) == index))
    {
        *x_out -= 2;
    }
    return found;
}

// A view setting set, as Preferences sets it. A set to the state that the setting has changes nothing
static void settings_set_checked(void)
{
    EMBED_CALL(r2d_skeleton_sheet.setting_set, R2dSkeletonEditorCfg, .at = R2D_SKELETON_SETTING_TOOLBAR, .on = 0);
    const int off = !shown_read().view_settings[R2D_SKELETON_SETTING_TOOLBAR];
    EMBED_CALL(r2d_skeleton_sheet.setting_set, R2dSkeletonEditorCfg, .at = R2D_SKELETON_SETTING_TOOLBAR, .on = 0);
    cli_check(off && !shown_read().view_settings[R2D_SKELETON_SETTING_TOOLBAR],
              "Toolbar set off is off, and a second set leaves it off");
    EMBED_CALL(r2d_skeleton_sheet.setting_set, R2dSkeletonEditorCfg, .at = R2D_SKELETON_SETTING_TOOLBAR, .on = 1);
    cli_check(shown_read().view_settings[R2D_SKELETON_SETTING_TOOLBAR], "Toolbar set on is on");
}

// The press of the right button at the part `index` of the view, found where it stands. The answer of the view
static unsigned int right_pressed(Work *work, const WindowFrame *frame, unsigned int index)
{
    int x = 0;
    int y = 0;
    if (!part_found(work, frame, index, &x, &y))
    {
        return WORK_PASSED;
    }
    return EMBED_CALL(window_work.right_press, WorkCfg, .work = work, .frame = frame, .index = index, .x = x, .y = y);
}

// The floating Preview. It opens over the view and plays the text, with the animations in its list. A press on an
// animation sets it on track 0, and the frame of the pose draws. Another row of tracks shows, and track 1 shows Alpha,
// which track 0 does not. A switch turns on, and a drag of Speed to its right end puts it at its most.
//
// A right press on a track empties it, and a second press on the animation of track 0 empties track 0. The close mark
// closes the Preview
static int pane_shown(unsigned int pane)
{
    return shown_read().panes.pane[pane].open;
}

static void preview_checked(Work *work, const WindowFrame *frame, const char *key)
{
    const unsigned int part = R2D_SKELETONVIEW_PREVIEW;
    int x = 0;
    int y = 0;
    EMBED_CALL(r2d_skeleton_panes.turned, R2dSkeletonEditorCfg, .at = R2D_SKELETON_PANE_PREVIEW);
    (void)stepped_at(key, 1000ULL);
    const R2dSkeletonPreviewShown opened = shown_read().preview;
    cli_check(pane_shown(R2D_SKELETON_PANE_PREVIEW) && opened.ready && (opened.list_count != 0u) &&
                  part_found(work, frame, part + R2D_SKELETONVIEW_PREVIEW_LIST, &x, &y),
              "the Preview opens over the view, and lists the animations of the text");
    const int alpha_zero =
        part_found(work, frame, part + R2D_SKELETONVIEW_PREVIEW_SLIDERS + R2D_SKELETON_PREVIEW_ALPHA, &x, &y);
    const int set = pressed(work, frame, part + R2D_SKELETONVIEW_PREVIEW_LIST) == (int)WORK_TAKEN;
    EMBED_CALL(window_work.released, WorkCfg, .work = work, .frame = frame);
    (void)stepped_at(key, 1100ULL);
    const R2dSkeletonPreviewShown played = shown_read().preview;
    cli_check(set && (played.animations[0] == 0u) && (played.frame.width != 0u) && !alpha_zero,
              "a press on an animation sets it on track 0, the pose draws, and track 0 shows no Alpha");
    (void)pressed(work, frame, part + R2D_SKELETONVIEW_PREVIEW_TRACKS + 1u);
    EMBED_CALL(window_work.released, WorkCfg, .work = work, .frame = frame);
    const int alpha_one =
        part_found(work, frame, part + R2D_SKELETONVIEW_PREVIEW_SLIDERS + R2D_SKELETON_PREVIEW_ALPHA, &x, &y);
    (void)pressed(work, frame, part + R2D_SKELETONVIEW_PREVIEW_SWITCHES + R2D_SKELETON_PREVIEW_ADDITIVE);
    EMBED_CALL(window_work.released, WorkCfg, .work = work, .frame = frame);
    const R2dSkeletonPreviewShown tracked = shown_read().preview;
    cli_check((tracked.track == 1u) && alpha_one && ((tracked.switches[1] >> R2D_SKELETON_PREVIEW_ADDITIVE) & 1u),
              "a press on track 1 makes it active with Alpha on show, and a press on Additive turns it on");
    int speed_x = 0;
    int speed_y = 0;
    (void)part_found(work, frame, part + R2D_SKELETONVIEW_PREVIEW_SLIDERS, &speed_x, &speed_y);
    (void)EMBED_CALL(window_work.press, WorkCfg, .work = work, .frame = frame,
                     .index = part + R2D_SKELETONVIEW_PREVIEW_SLIDERS, .x = speed_x + 2000, .y = speed_y);
    (void)moved_to(work, frame, speed_x + 2000, speed_y, 0u);
    const R2dSkeletonPreviewShown slid = shown_read().preview;
    EMBED_CALL(window_work.released, WorkCfg, .work = work, .frame = frame);
    cli_check((slid.slider == R2D_SKELETON_PREVIEW_SPEED + 1u) &&
                  (slid.sliders[1][R2D_SKELETON_PREVIEW_SPEED] == R2D_SKELETON_PREVIEW_SPEED_MOST) &&
                  (shown_read().preview.slider == 0u),
              "a drag of Speed to its right end puts it at its most, and the release lets it go");
    (void)pressed(work, frame, part + R2D_SKELETONVIEW_PREVIEW_LIST);
    EMBED_CALL(window_work.released, WorkCfg, .work = work, .frame = frame);
    const unsigned int on_one = shown_read().preview.animations[1];
    cli_check((on_one == 0u) &&
                  (right_pressed(work, frame, part + R2D_SKELETONVIEW_PREVIEW_TRACKS + 1u) == WORK_TAKEN) &&
                  (shown_read().preview.animations[1] == REDDO2D_NONE),
              "a right press on a track empties it");
    (void)pressed(work, frame, part + R2D_SKELETONVIEW_PREVIEW_TRACKS);
    EMBED_CALL(window_work.released, WorkCfg, .work = work, .frame = frame);
    (void)pressed(work, frame, part + R2D_SKELETONVIEW_PREVIEW_LIST);
    EMBED_CALL(window_work.released, WorkCfg, .work = work, .frame = frame);
    cli_check(shown_read().preview.animations[0] == REDDO2D_NONE,
              "a second press on the animation of track 0 empties the track");
    cli_check((pressed(work, frame, part + 2u) == (int)WORK_TAKEN) && !pane_shown(R2D_SKELETON_PANE_PREVIEW),
              "the close mark closes the Preview");
    EMBED_CALL(window_work.released, WorkCfg, .work = work, .frame = frame);
}

// Sync of the Dopesheet. The foot shows the Graph in its top half and the Dopesheet under it, and the lock stands in
// the Graph alone. The columns of the Dopesheet follow the frames of the plot. A press in the Graph puts its tab on
// show. With the dot of each curve off, the Dopesheet shows no key. Sync off gives back the tabs
static void sync_checked(Work *work, const WindowFrame *frame)
{
    const Rect rect = panel_body(frame, R2D_PANEL_FOOT);
    const int middle = rect.y + (rect.height / 2);
    (void)EMBED_CALL(r2d_skeleton_graph.tabbed, R2dSkeletonEditorCfg, .at = R2D_SKELETON_EDITOR_DOPESHEET);
    const unsigned int keys = shown_read().key_count;
    EMBED_CALL(r2d_skeleton_sheet.setting_turned, R2dSkeletonEditorCfg, .at = R2D_SKELETON_SETTING_SYNC);
    const R2dSkeletonEditorShown synced = shown_read();
    int lock_x = 0;
    int lock_y = 0;
    int frame_x = 0;
    int frame_y = 0;
    const int locked = part_found(work, frame, R2D_SKELETONVIEW_LOCKING, &lock_x, &lock_y);
    const int framed = part_found(work, frame, R2D_SKELETONVIEW_PLOTTING, &frame_x, &frame_y);
    cli_check(synced.view_settings[R2D_SKELETON_SETTING_SYNC] && (synced.graph_rows > 0u) &&
                  (synced.key_count == keys) && locked && (lock_y < middle) && framed && (frame_y < middle),
              "Sync shows the Graph over the Dopesheet, with the lock in the Graph alone");
    cli_check((synced.sheet_from == synced.plot[0] + 0.5f) && (synced.sheet_across == synced.plot[2]),
              "the columns of the Dopesheet follow the frames of the plot");
    (void)EMBED_CALL(window_work.press, WorkCfg, .work = work, .frame = frame, .index = R2D_SKELETONVIEW_PLOTTING,
                     .x = frame_x, .y = frame_y);
    EMBED_CALL(window_work.released, WorkCfg, .work = work, .frame = frame);
    cli_check(shown_read().tab == R2D_SKELETON_EDITOR_GRAPH, "a press in the Graph half puts the Graph on show");
    // the rows of the Graph are the rows of the editor, and so the check reads the dot before the second press
    EMBED_CALL(r2d_skeleton_graph.dotted, R2dSkeletonEditorCfg, .at = 0u);
    const unsigned int dot = shown_read().graph[0].shown;
    const unsigned int hidden = shown_read().key_count;
    EMBED_CALL(r2d_skeleton_graph.dotted, R2dSkeletonEditorCfg, .at = 0u);
    cli_check((dot == 0u) && (hidden == 0u) && (shown_read().key_count == keys),
              "with the dot of each curve off, the Dopesheet shows no key, and the dots on show them again");
    EMBED_CALL(r2d_skeleton_sheet.setting_turned, R2dSkeletonEditorCfg, .at = R2D_SKELETON_SETTING_SYNC);
    (void)EMBED_CALL(r2d_skeleton_graph.tabbed, R2dSkeletonEditorCfg, .at = R2D_SKELETON_EDITOR_DOPESHEET);
    cli_check(!shown_read().view_settings[R2D_SKELETON_SETTING_SYNC] && (shown_read().graph_rows == 0u) &&
                  (shown_read().key_count == keys),
              "Sync off gives back the tabs and each key");
}

// The box of the Dopesheet released at `now_ms`, after a drag from the frame `from` of the row 0. The drag goes to the
// frame `to` of the row 4, and it moves last at `moved_ms`. Ctrl holds where `adds`
static void sheet_boxed(float from, float to, int adds, unsigned long long moved_ms, unsigned long long now_ms)
{
    EMBED_CALL(r2d_skeleton_sheet.boxed, R2dSkeletonEditorCfg, .place = from, .row_place = 0.0f, .adds = adds);
    (void)EMBED_CALL(r2d_skeleton_sheet.swept, R2dSkeletonEditorCfg, .place = to, .row_place = 4.0f,
                     .now_ms = moved_ms);
    EMBED_CALL(r2d_skeleton_editor.released, R2dSkeletonEditorCfg, .now_ms = now_ms);
}

// The box of Spine in the Dopesheet, round the keys at the frames 0 and 2. A quick release keeps no box, and a pause
// keeps it round its keys. Ctrl keeps a second box, and a box without Ctrl takes their place. A drag of the right edge
// by two frames scales the keys from the left edge, and the box scales with them. One undo takes back the scale
static void sheet_box_checked(Work *work, const WindowFrame *frame, const char *key)
{
    (void)EMBED_CALL(r2d_skeleton_graph.tabbed, R2dSkeletonEditorCfg, .at = R2D_SKELETON_EDITOR_DOPESHEET);
    sheet_boxed(-0.4f, 2.4f, 0, 1000ULL, 1010ULL);
    const unsigned int quick = shown_read().sheet_box_count;
    sheet_boxed(-0.4f, 2.4f, 0, 2000ULL, 2400ULL);
    const R2dSkeletonEditorShown kept = shown_read();
    cli_check((quick == 0u) && (kept.sheet_box_count == 1u) && (kept.sheet_boxes[0] == 0.0f) &&
                  (kept.sheet_boxes[2] == 2.0f),
              "a quick release keeps no box, and a pause keeps the box round its keys");
    sheet_boxed(1.6f, 2.4f, 1, 3000ULL, 3400ULL);
    const unsigned int added = shown_read().sheet_box_count;
    sheet_boxed(-0.4f, 2.4f, 0, 4000ULL, 4400ULL);
    int edge_x = 0;
    int edge_y = 0;
    cli_check((added == 2u) && (shown_read().sheet_box_count == 1u) &&
                  part_found(work, frame, R2D_SKELETONVIEW_BOX_EDGES + 1u, &edge_x, &edge_y),
              "Ctrl keeps a second box, a box without Ctrl takes their place, and its right edge stands in the view");
    const int edged = EMBED_CALL(r2d_skeleton_sheet.edged, R2dSkeletonEditorCfg, .at = 1u, .place = 2.0f);
    const int written = EMBED_CALL(r2d_skeleton_sheet.swept, R2dSkeletonEditorCfg, .place = 4.0f, .row_place = 1.0f);
    EMBED_CALL(r2d_skeleton_editor.released, R2dSkeletonEditorCfg, .now_ms = 5000ULL);
    cli_check(edged && written && view_holds(key, "time 0\nroot.rotate(deg 0)\ntime 2\nroot.rotate(deg 180)\n") &&
                  (shown_read().sheet_boxes[0] == 0.0f) && (shown_read().sheet_boxes[2] == 4.0f),
              "a drag of the right edge scales the keys from the left edge, and the box with them");
    cli_check(undone(work, frame, key), "one undo takes back the scale of the box");
}

// 1 where the key `at` of the bone row of the Dopesheet is in the selection
static int key_selected(unsigned int at);

// a press of the button at the part `index` and its release, with no move between them. The answer is the frame on show
static unsigned int foot_clicked(Work *work, const WindowFrame *frame, unsigned int index, int x, int y)
{
    (void)key_pressed(work, frame, index, x, y, 0u, 1u);
    EMBED_CALL(window_work.released, WorkCfg, .work = work, .frame = frame);
    return shown_read().at;
}

// Box select pause, Jump to frame, Jump to key and Drag to edit of Spine, each of them on and off. The keys of the
// animation are at the frames 0 and 2, and the room between them holds the frame 1
static void foot_settings_checked(Work *work, const WindowFrame *frame, const char *key)
{
    (void)EMBED_CALL(r2d_skeleton_graph.tabbed, R2dSkeletonEditorCfg, .at = R2D_SKELETON_EDITOR_DOPESHEET);
    // the columns keep the pan of the checks before
    EMBED_CALL(r2d_skeleton_timeline.fitted, R2dSkeletonEditorCfg, .key = NULL);
    int x[2] = {0, 0};
    int y[2] = {0, 0};
    const int found = part_found(work, frame, R2D_SKELETONVIEW_KEYS, &x[0], &y[0]) &&
                      part_found(work, frame, R2D_SKELETONVIEW_KEYS + 1u, &x[1], &y[1]);
    const int between = (x[0] + x[1]) / 2;
    const unsigned int first = foot_clicked(work, frame, R2D_SKELETONVIEW_KEYS, x[0], y[0]);
    const unsigned int room = foot_clicked(work, frame, R2D_SKELETONVIEW_SHEET, between, y[0]);
    const unsigned int last = foot_clicked(work, frame, R2D_SKELETONVIEW_KEYS + 1u, x[1], y[1]);
    cli_check(found && (first == 0u) && (room == 1u) && (last == 2u),
              "a click on a key of the Dopesheet or in its empty room shows the frame there");
    int row_x[2] = {0, 0};
    int row_y[2] = {0, 0};
    (void)part_found(work, frame, R2D_SKELETONVIEW_NAMES, &row_x[0], &row_y[0]);
    EMBED_CALL(r2d_skeleton_size.put, R2dSkeletonSizeCfg, .at = R2D_SKELETON_SIZE_ROW, .value = 30u);
    const int lower = part_found(work, frame, R2D_SKELETONVIEW_NAMES + 1u, &row_x[1], &row_y[1]);
    EMBED_CALL(r2d_skeleton_size.put, R2dSkeletonSizeCfg, .at = R2D_SKELETON_SIZE_ROW, .value = R2D_SKELETONVIEW_ROW);
    cli_check(lower && (row_y[1] - row_y[0] >= 29) && (row_y[1] - row_y[0] <= 31),
              "Row height moves the rows of the Dopesheet apart");
    setting_put(R2D_SKELETON_SETTING_SHEET_FRAME, 0);
    setting_put(R2D_SKELETON_SETTING_SHEET_KEY, 0);
    cli_check((foot_clicked(work, frame, R2D_SKELETONVIEW_SHEET, between, y[0]) == 2u) &&
                  (foot_clicked(work, frame, R2D_SKELETONVIEW_KEYS, x[0], y[0]) == 2u) && key_selected(0u),
              "with both jumps of the Dopesheet off, the frame on show stays, and a key is still selected");
    setting_put(R2D_SKELETON_SETTING_SHEET_FRAME, 1);
    setting_put(R2D_SKELETON_SETTING_SHEET_KEY, 1);
    setting_put(R2D_SKELETON_SETTING_SHEET_PAUSE, 0);
    sheet_boxed(-0.4f, 2.4f, 0, 1000ULL, 1010ULL);
    cli_check(shown_read().sheet_box_count == 1u, "with Box select pause off, a quick release keeps the box");
    setting_put(R2D_SKELETON_SETTING_SHEET_PAUSE, 1);
    sheet_boxed(-0.4f, 2.4f, 0, 2000ULL, 2010ULL);

    (void)EMBED_CALL(r2d_skeleton_graph.tabbed, R2dSkeletonEditorCfg, .at = R2D_SKELETON_EDITOR_GRAPH);
    // Auto on and off fits the plot to the curve, and the plot then stays
    (void)pressed(work, frame, R2D_SKELETONVIEW_PLOTTING + 1u);
    (void)shown_read();
    (void)pressed(work, frame, R2D_SKELETONVIEW_PLOTTING + 1u);
    const unsigned int keys = R2D_SKELETONVIEW_PLOT_KEYS + shown_read().graph[2].first_key;
    const int plotted = part_found(work, frame, keys, &x[0], &y[0]) && part_found(work, frame, keys + 1u, &x[1], &y[1]);
    const int across = (x[0] + x[1]) / 2;
    // the room in the corner over the curve, which rises from the first key to the last one
    const unsigned int start = foot_clicked(work, frame, keys, x[0], y[0]);
    const unsigned int kept = foot_clicked(work, frame, R2D_SKELETONVIEW_PLOT, across, y[1]);
    setting_put(R2D_SKELETON_SETTING_GRAPH_FRAME, 1);
    const unsigned int jumped = foot_clicked(work, frame, R2D_SKELETONVIEW_PLOT, across, y[1]);
    setting_put(R2D_SKELETON_SETTING_GRAPH_FRAME, 0);
    setting_put(R2D_SKELETON_SETTING_GRAPH_KEY, 0);
    const unsigned int stays = foot_clicked(work, frame, keys + 1u, x[1], y[1]);
    setting_put(R2D_SKELETON_SETTING_GRAPH_KEY, 1);
    cli_check(plotted && (start == 0u) && (kept == 0u) && (jumped == 1u) && (stays == 1u) && plot_key_selected(1u),
              "in the Graph, a click in empty room shows its frame with Jump to frame on, and a key with Jump to key");
    (void)key_pressed(work, frame, R2D_SKELETONVIEW_PLOT, across, y[1], 0u, 1u);
    const int still = moved_to(work, frame, across + 1, y[1] + 1, 0u) == WORK_TAKEN;
    cli_check(still && (moved_to(work, frame, across, y[1] + 12, 0u) == WORK_EDITED) && !view_holds(key, "deg 180)") &&
                  plot_key_selected(1u) && !shown_read().plot_boxing,
              "with Drag to edit, a drag from empty room moves the selected key");
    cli_check(undone(work, frame, key), "one undo takes back the drag from empty room");
    (void)foot_clicked(work, frame, keys + 1u, x[1], y[1]);
    setting_put(R2D_SKELETON_SETTING_GRAPH_DRAG, 0);
    (void)key_pressed(work, frame, R2D_SKELETONVIEW_PLOT, across, y[1], 0u, 1u);
    cli_check(!plot_key_selected(1u) && shown_read().plot_boxing,
              "with Drag to edit off, a press in empty room begins a box");
    EMBED_CALL(window_work.released, WorkCfg, .work = work, .frame = frame);
    setting_put(R2D_SKELETON_SETTING_GRAPH_DRAG, 1);
    (void)EMBED_CALL(r2d_skeleton_graph.tabbed, R2dSkeletonEditorCfg, .at = R2D_SKELETON_EDITOR_DOPESHEET);
}

// Space, Escape and a double press in the viewport each end the selection of the bone. The cursor goes from the
// statement of the bone to the statement of the active animation
static void deselect_checked(Work *work, const WindowFrame *frame, const char *key)
{
    const R2dSkeletonEditorShown shown = shown_read();
    const unsigned long long animation = (shown.span != NULL) ? (unsigned long long)shown.span->line : 0ULL;
    int view_x = 0;
    int view_y = 0;
    const int found = part_found(work, frame, R2D_SKELETONVIEW_VIEWPORT, &view_x, &view_y);
    unsigned int answers[3] = {0u, 0u, 0u};
    unsigned long long lines[3] = {0ULL, 0ULL, 0ULL};
    for (unsigned int at = 0u; at < 3u; at += 1u)
    {
        cursor_stepped(key, 5ULL);
        // an answer of the work host is one of the small WORK_* numbers, and so it fits an unsigned int
        answers[at] =
            (unsigned int)((at < 2u) ? key_typed(work, frame, (at == 0u) ? "Space" : "Escape")
                                     : key_pressed(work, frame, R2D_SKELETONVIEW_VIEWPORT, view_x, view_y, 0u, 2u));
        EMBED_CALL(window_work.released, WorkCfg, .work = work, .frame = frame);
        Position cursor = {0ULL, 0ULL};
        lines[at] = EMBED_CALL(view_cursor_table.cursor, ViewCursorCfg, .key = key, .cursor = &cursor)
                        ? (cursor.line + 1ULL)
                        : 0ULL;
    }
    cli_check(found && (animation != 0ULL) && (answers[0] == WORK_CURSOR) && (answers[1] == WORK_CURSOR) &&
                  (answers[2] == WORK_CURSOR) && (lines[0] == animation) && (lines[1] == animation) &&
                  (lines[2] == animation),
              "Space, Escape and a double press in the viewport put the cursor on the statement of the animation");
}

// The box and the deselect checked, then the cursor, the selected keys and the frame on show put back as they were. The
// numbers of the keys change with the rows on show, and so the keys go back by their lines
static void box_deselect_checked(Work *work, const WindowFrame *frame, const char *key)
{
    const R2dSkeletonEditorShown before = shown_read();
    const unsigned int at = before.at;
    unsigned int lines[R2D_SKELETON_EDITOR_SHEET_KEYS];
    unsigned int selections = 0u;
    for (unsigned int index = 0u; index < before.key_count; index += 1u)
    {
        lines[selections] = before.keys[index].line;
        // a selected flag is 1 or 0
        selections += (unsigned int)(before.keys[index].selected != 0u);
    }
    Position cursor = {0ULL, 0ULL};
    (void)EMBED_CALL(view_cursor_table.cursor, ViewCursorCfg, .key = key, .cursor = &cursor);
    sheet_box_checked(work, frame, key);
    foot_settings_checked(work, frame, key);
    deselect_checked(work, frame, key);
    cursor_stepped(key, cursor.line);
    // a box with no sweep empties the selection and keeps no box
    EMBED_CALL(r2d_skeleton_sheet.boxed, R2dSkeletonEditorCfg, .place = -1.0f, .row_place = 0.0f, .adds = 0);
    EMBED_CALL(r2d_skeleton_editor.released, R2dSkeletonEditorCfg, .now_ms = 0ULL);
    const R2dSkeletonEditorShown after = shown_read();
    for (unsigned int index = 0u; index < after.key_count; index += 1u)
    {
        unsigned int held = 0u;
        for (unsigned int kept = 0u; kept < selections; kept += 1u)
        {
            held |= (unsigned int)(lines[kept] == after.keys[index].line);
        }
        if ((held != 0u) && (after.keys[index].selected == 0u))
        {
            (void)EMBED_CALL(r2d_skeleton_sheet.keyed, R2dSkeletonEditorCfg, .at = index, .adds = 1);
        }
    }
    (void)EMBED_CALL(r2d_skeleton_sheet.framed, R2dSkeletonEditorCfg, .at = at);
}

// `text` typed into the view, one byte
static int field_typed(Work *work, const WindowFrame *frame, const char *text)
{
    return EMBED_CALL(window_work.text, WorkCfg, .work = work, .frame = frame, .text = text,
                      .length = EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = text, .cap = R2D_SKELETON_FIELD_BYTES));
}

// The fields of the bar of the Dopesheet, with keys at 1.5 and 2 seconds that give the animation turn 4 frames. The
// store bakes the text with the key, and the first text again after the undo. The frame field shows a typed frame. Loop
// Start and End set the ends of the loop range, and a playback with Repeat stays inside it. A box sets an end, and an
// empty box clears it
static void sheet_fields_checked(Work *work, const WindowFrame *frame, const char *key)
{
    static const char s_later[] = "time 1.5\nroot.rotate(deg 0)\ntime 2\nroot.rotate(deg 90)\n";
    const ViewInput later = {.type = VIEW_REPLACE,
                             .text = s_later,
                             .length = sizeof(s_later) - 1u,
                             .from = {17ULL, 0ULL},
                             .to = {17ULL, 0ULL}};
    view_input(key, &later);
    char text[CHECK_COPY];
    memor.set(&(MemoriaCfg){.dst = text, .val = 0, .bytes = sizeof(text)});
    (void)EMBED_CALL(document_key.text_each, DocumentKeyCfg, .key = key, .each = text_copied, .context = text);
    baked("skel/dot.skeleton", text, 2ULL);
    (void)EMBED_CALL(r2d_skeleton_editor.step, R2dSkeletonEditorCfg, .key = key);
    const Rect rect = panel_body(frame, R2D_PANEL_FOOT);
    const int bar_y = rect.y + R2D_SKELETONVIEW_GAP + 1;
    unsigned int found = 0u;
    view_looked(work, frame);
    for (int x = rect.x; x < rect.x + rect.width; x += 1)
    {
        const unsigned int part = part_looked(x, bar_y) - R2D_SKELETONVIEW_FIELD;
        // each field and each loop button found sets its bit
        found |= (part < R2D_SKELETONVIEW_LOOPING + R2D_SKELETONVIEW_LOOP_WORDS - R2D_SKELETONVIEW_FIELD) ? (1u << part)
                                                                                                          : 0u;
    }
    (void)pressed(work, frame, R2D_SKELETONVIEW_FIELD + R2D_SKELETON_FIELD_FRAME);
    cli_check((found == 0x1fu) && (shown_read().frames == 4u) && shown_read().field_open &&
                  shown_read().field_selected && (shown_read().field_length == 1u) &&
                  (shown_read().field_text[0] == '0'),
              "the bar holds the frame field, Loop Start and End with their boxes, and a press opens the frame field");
    cli_check((field_typed(work, frame, "3") == (int)WORK_TAKEN) &&
                  (key_typed(work, frame, "Enter") == (int)WORK_TAKEN) && !shown_read().field_open &&
                  (shown_read().at == 3u),
              "a digit typed over the selection and Enter show that frame");
    (void)pressed(work, frame, R2D_SKELETONVIEW_FIELD + R2D_SKELETON_FIELD_FRAME);
    (void)field_typed(work, frame, "9");
    (void)field_typed(work, frame, "x");
    (void)field_typed(work, frame, "9");
    cli_check((shown_read().field_length == 2u) && (key_typed(work, frame, "Tab") == (int)WORK_TAKEN) &&
                  (shown_read().at == 99u),
              "a byte other than a digit changes nothing, and Tab shows a frame past the end of the animation");
    (void)pressed(work, frame, R2D_SKELETONVIEW_FIELD + R2D_SKELETON_FIELD_FRAME);
    (void)field_typed(work, frame, "2.25");
    (void)key_typed(work, frame, "Enter");
    cli_check((shown_read().at == 2u) && (shown_read().part == 25u) && near(shown_read().moment, 2.25f),
              "a number with a fraction shows the place between two frames");
    (void)pressed(work, frame, R2D_SKELETONVIEW_CONTROL + R2D_SKELETON_EDITOR_PREVIOUS);
    cli_check((shown_read().at == 2u) && (shown_read().part == 0u), "a step back goes to the frame before the place");
    (void)pressed(work, frame, R2D_SKELETONVIEW_CONTROL + R2D_SKELETON_EDITOR_NEXT);
    (void)pressed(work, frame, R2D_SKELETONVIEW_FIELD + R2D_SKELETON_FIELD_FRAME);
    (void)field_typed(work, frame, "1");
    cli_check((key_typed(work, frame, "Escape") == (int)WORK_TAKEN) && !shown_read().field_open &&
                  (shown_read().at == 3u),
              "Escape closes the field with no change");
    (void)EMBED_CALL(r2d_skeleton_sheet.framed, R2dSkeletonEditorCfg, .at = 1u);
    (void)pressed(work, frame, R2D_SKELETONVIEW_LOOPING);
    (void)EMBED_CALL(r2d_skeleton_sheet.framed, R2dSkeletonEditorCfg, .at = 3u);
    (void)pressed(work, frame, R2D_SKELETONVIEW_LOOPING + 1u);
    cli_check((shown_read().loop_ends[0] == 1u) && (shown_read().loop_ends[1] == 3u),
              "Loop Start and End set the ends of the loop range to the frame on show");
    (void)pressed(work, frame, R2D_SKELETONVIEW_CONTROL + R2D_SKELETON_EDITOR_LOOP);
    (void)pressed(work, frame, R2D_SKELETONVIEW_CONTROL + R2D_SKELETON_EDITOR_PLAY);
    unsigned int shown_frames[4] = {0u, 0u, 0u, 0u};
    for (unsigned int at = 0u; at < 4u; at += 1u)
    {
        (void)stepped_at(key, EMBED_CALL(r2d_skeleton_editor.deadline_ms, R2dSkeletonEditorCfg, .key = key));
        shown_frames[at] = shown_read().at;
    }
    cli_check((shown_frames[0] == 1u) && (shown_frames[1] == 2u) && (shown_frames[2] == 3u) && (shown_frames[3] == 1u),
              "a playback with Repeat goes round inside the loop range");
    (void)pressed(work, frame, R2D_SKELETONVIEW_FIELD + R2D_SKELETON_FIELD_END);
    (void)field_typed(work, frame, "2");
    (void)key_typed(work, frame, "Enter");
    const unsigned int typed_end = shown_read().loop_ends[1];
    (void)pressed(work, frame, R2D_SKELETONVIEW_FIELD + R2D_SKELETON_FIELD_END);
    (void)key_typed(work, frame, "Backspace");
    (void)key_typed(work, frame, "Enter");
    (void)pressed(work, frame, R2D_SKELETONVIEW_LOOPING);
    cli_check((typed_end == 2u) && (shown_read().loop_ends[1] == REDDO2D_NONE) &&
                  (shown_read().loop_ends[0] == REDDO2D_NONE),
              "a typed box sets its end, an empty box clears it, and a second press of Loop Start clears its end");
    (void)pressed(work, frame, R2D_SKELETONVIEW_CONTROL + R2D_SKELETON_EDITOR_PLAY);
    (void)pressed(work, frame, R2D_SKELETONVIEW_CONTROL + R2D_SKELETON_EDITOR_LOOP);
    offset_range_checked(work, frame, key);
    cli_check(undone(work, frame, key), "one undo takes back the keys at 1.5 and 2 seconds");
    baked("skel/dot.skeleton", s_square, 3ULL);
    (void)EMBED_CALL(r2d_skeleton_editor.step, R2dSkeletonEditorCfg, .key = key);
    (void)EMBED_CALL(r2d_skeleton_sheet.framed, R2dSkeletonEditorCfg, .at = 0u);
}

// what the middle of the plot at the foot is on
static unsigned int foot_hit(const Work *work, const WindowFrame *frame)
{
    const Rect plot = plot_placed(frame);
    return EMBED_CALL(window_work.hit, WorkCfg, .work_read = work, .frame = frame, .x = plot.x + (plot.width / 2),
                      .y = plot.y + (plot.height / 2));
}

// A press on the tab Console of the foot puts the Console on show in the place of the Dopesheet. A press on the tab
// Animation puts the Dopesheet there again
static void foot_checked(Work *work, const WindowFrame *frame)
{
    const unsigned int had = foot_hit(work, frame);
    cli_check((had != R2D_CONSOLEVIEW_ROWS) &&
                  (pressed(work, frame, R2D_CONSOLEVIEW_TABS + R2D_FOOT_CONSOLE) == (int)WORK_TAKEN) &&
                  (foot_hit(work, frame) == R2D_CONSOLEVIEW_ROWS),
              "a press on the tab Console puts the Console on show at the foot");
    cli_check((pressed(work, frame, R2D_CONSOLEVIEW_TABS + R2D_FOOT_ANIMATION) == (int)WORK_TAKEN) &&
                  (foot_hit(work, frame) == had),
              "a press on the tab Animation puts the Dopesheet on show again");
}

// The foot of the names cuts the row 1 of the tab on show, 6 pixels under its top. The cursor of the text lights that
// row, and its ground stays above the strip under the names
static void names_cut_checked(Raster *raster, Work *work, const WindowFrame *frame, const Palette *palette)
{
    const int wanted = R2D_SKELETONVIEW_ROW + 6;
    EMBED_CALL(r2d_view_panels.size_set, R2dViewPanelsCfg, .at = R2D_PANEL_FOOT,
               .size = R2D_PANEL_TAB + (2 * R2D_SKELETONVIEW_BAR) + R2D_SKELETONVIEW_ROW + wanted);
    const Rect plot = plot_placed(frame);
    const int foot = plot.y + plot.height;
    const int x = plot.x - 2;
    drawn(raster, work, frame, palette);
    cli_check((plot.height == wanted) && (pixel_at(raster, x, foot - 1) == palette->selection_idle),
              "the foot of the names cuts the row of the cursor, and the part that shows is lit");
    cli_check(pixel_at(raster, x, foot + 2) != palette->selection_idle,
              "the part of the row past the foot does not show");
    EMBED_CALL(r2d_view_panels.size_set, R2dViewPanelsCfg, .at = R2D_PANEL_FOOT, .size = R2D_PANEL_FOOT_HEIGHT);
}

// The Graph of the bone root, whose statement holds the cursor: the overview, the bone, and the curve of rotate, with
// its dot set. The curve is a line in the link color from 0 at frame 0 to 180 at frame 2. The key that the Dopesheet
// selected stands selected in the Graph too. A dot hides and shows its curves, Frame fits the selected key, Auto fits
// each curve, and the wheel zooms round the pointer. A press on the ruler shows its frame
static void graph_checked(Raster *raster, Work *work, const WindowFrame *frame, const Palette *palette, const char *key)
{
    cli_check((pressed(work, frame, R2D_SKELETONVIEW_TAB + R2D_SKELETON_EDITOR_GRAPH) == (int)WORK_TAKEN) &&
                  (shown_read().tab == R2D_SKELETON_EDITOR_GRAPH),
              "a press on the tab Graph shows the Graph");
    R2dSkeletonEditorShown shown = shown_read();
    const R2dSkeletonGraphRow *const curve = &shown.graph[2];
    cli_check((shown.graph_rows == 3u) && (shown.graph[0].kind == REDDO2D_DOPESHEET_OVERVIEW) &&
                  (shown.graph[1].kind == REDDO2D_DOPESHEET_RECORD) && (curve->kind == REDDO2D_DOPESHEET_TIMELINE) &&
                  cellul.eq(&(CatenaFinitaCfg){.src = curve->name, .other = "Rotate", .cap = 8ULL}) &&
                  (curve->shown == 1u) && (shown.graph[1].shown == 1u) && (curve->keys == 2u),
              "the Graph holds the overview, the bone of the cursor and its curve of rotate, each dot set");
    const R2dSkeletonGraphKey *const first = &shown.graph_keys[curve->first_key];
    cli_check(near(first[0].frame, 0.0f) && near(first[0].value, 0.0f) && near(first[1].frame, 2.0f) &&
                  near(first[1].value, 180.0f) && (first[0].selected == 0u) && (first[1].selected == 1u),
              "the keys of rotate stand at their frames and values, and the key of the Dopesheet stays selected");
    cli_check(near(shown.plot[0], -0.2f) && near(shown.plot[1], -18.0f) && near(shown.plot[2], 2.4f) &&
                  near(shown.plot[3], 216.0f),
              "a new record fits the plot to its curves with a tenth to spare at each side");
    const Rect plot = plot_placed(frame);
    const float middle[2] = {1.0f, 90.0f};
    const float last[2] = {2.0f, 180.0f};
    const float start[2] = {0.0f, 0.0f};
    int middle_x = 0;
    int middle_y = 0;
    int last_x = 0;
    int last_y = 0;
    int start_x = 0;
    int start_y = 0;
    plot_point(plot, middle, &middle_x, &middle_y);
    plot_point(plot, last, &last_x, &last_y);
    plot_point(plot, start, &start_x, &start_y);
    drawn(raster, work, frame, palette);
    cli_check(column_holds(raster, middle_x, middle_y, palette->mark[1]) &&
                  (pixel_at(raster, last_x, last_y) == palette->signal) &&
                  (pixel_at(raster, start_x + 2, start_y + 2) == palette->text) &&
                  (pixel_at(raster, start_x, plot.y + 2) == palette->signal),
              "the curve of rotate is a green line, the selected key is in the signal color, and the frame on show "
              "is a line");
    repeat_checked(raster, work, frame, palette);
    cli_check((EMBED_CALL(window_work.hit, WorkCfg, .work_read = work, .frame = frame, .x = middle_x, .y = middle_y) ==
               R2D_SKELETONVIEW_PLOT) &&
                  (EMBED_CALL(window_work.hit, WorkCfg, .work_read = work, .frame = frame, .x = frame->editor.x + 2,
                              .y = plot.y + (2 * R2D_SKELETONVIEW_ROW) + 2) == R2D_SKELETONVIEW_DOTS + 2u) &&
                  (EMBED_CALL(window_work.hit, WorkCfg, .work_read = work, .frame = frame, .x = frame->editor.x + 60,
                              .y = plot.y + (2 * R2D_SKELETONVIEW_ROW) + 2) == R2D_SKELETONVIEW_CURVES + 2u),
              "the plot, the dot of a row and the name of a row each hit");
    (void)pressed(work, frame, R2D_SKELETONVIEW_DOTS + 2u);
    drawn(raster, work, frame, palette);
    cli_check((shown_read().graph[2].shown == 0u) && (shown_read().graph[1].shown == 0u) &&
                  !column_holds(raster, middle_x, middle_y, palette->mark[1]),
              "a press on the dot of the curve that shows alone hides it");
    (void)pressed(work, frame, R2D_SKELETONVIEW_DOTS + 1u);
    cli_check(shown_read().graph[2].shown == 1u, "a press on the dot of the bone shows its curves");
    (void)EMBED_CALL(r2d_skeleton_graph.keyed, R2dSkeletonEditorCfg, .at = shown_read().graph[2].first_key);
    cli_check(
        plot_key_selected(0u) && !plot_key_selected(1u) &&
            (EMBED_CALL(window_work.key, WorkCfg, .work = work, .frame = frame, .name = "Mod+A") == (int)WORK_TAKEN) &&
            plot_key_selected(0u) && plot_key_selected(1u),
        "Ctrl+A in the Graph selects each key of the curve of the last press");
    // a press with Ctrl takes the first key out, and the last key stays as the selection
    (void)EMBED_CALL(r2d_skeleton_graph.keyed, R2dSkeletonEditorCfg, .at = shown_read().graph[2].first_key, .adds = 1);
    cli_check(!plot_key_selected(0u) && plot_key_selected(1u), "a press with Ctrl takes a key out after Ctrl+A");
    (void)pressed(work, frame, R2D_SKELETONVIEW_PLOTTING);
    shown = shown_read();
    cli_check(near(shown.plot[0], 1.4f) && near(shown.plot[1], 179.4f) && near(shown.plot[2], 1.2f),
              "Frame fits the plot to the selected key");
    (void)pressed(work, frame, R2D_SKELETONVIEW_PLOTTING + 1u);
    shown = shown_read();
    cli_check((shown.graph_auto != 0) && near(shown.plot[0], -0.2f) && near(shown.plot[2], 2.4f),
              "Auto fits the plot to each curve on show");
    (void)pressed(work, frame, R2D_SKELETONVIEW_PLOTTING + 1u);
    cli_check(
        EMBED_CALL(window_work.wheel, WorkCfg, .work = work, .frame = frame, .x = middle_x, .y = middle_y, .rows = 1),
        "the wheel over the plot takes the turn");
    shown = shown_read();
    // the frame under the pointer stays where it was, and the frames across grow or shrink by a tenth
    const float frame_under = shown.plot[0] + ((float)(middle_x - plot.x) / (float)plot.width) * shown.plot[2];
    const float before = -0.2f + ((float)(middle_x - plot.x) / (float)plot.width) * 2.4f;
    cli_check((shown.graph_auto == 0) && near(frame_under, before) &&
                  (near(shown.plot[2], 2.4f * 1.1f) || near(shown.plot[2], 2.4f / 1.1f)),
              "the wheel zooms the plot round the pointer");
    (void)pressed(work, frame, R2D_SKELETONVIEW_PLOTTING + 1u);
    (void)pressed(work, frame, R2D_SKELETONVIEW_PLOTTING + 1u);
    (void)EMBED_CALL(window_work.press, WorkCfg, .work = work, .frame = frame, .index = R2D_SKELETONVIEW_PLOT_RULER,
                     .x = middle_x, .y = plot.y - 2);
    cli_check(shown_read().at == 1u, "a press on the ruler of the plot shows its frame");
    (void)moved_to(work, frame, plot.x, plot.y - 2, 0u);
    EMBED_CALL(window_work.released, WorkCfg, .work = work, .frame = frame);
    cli_check(shown_read().at == 0u, "a drag on the ruler of the plot scrubs");
    (void)EMBED_CALL(r2d_skeleton_sheet.framed, R2dSkeletonEditorCfg, .at = 0u);
    right_drag_checked(work, frame, plot, middle_x, middle_y);
    plot_edits_checked(work, frame, key, plot);
    handle_drag_checked(work, frame, key, plot);
    curve_buttons_checked(work, frame, key, plot);
    preset_buttons_checked(work, frame, key, plot);
    box_scale_checked(work, frame, key, plot);
    snap_checked(work, frame, key, plot);
    handle_mode_checked(work, frame, key, plot);
    store_checked(work, frame, key, plot);
    favor_checked(work, frame, key);
    lock_checked(work, frame, key);
    key_shown_checked(work, frame, key);
    clipboard_checked(work, frame, key);
    filter_checked(work, frame, key);
    Position cursor = {0ULL, 0ULL};
    cli_check(name_clicked(work, frame, R2D_SKELETONVIEW_CURVES + 1u, 0u) &&
                  EMBED_CALL(view_cursor_table.cursor, ViewCursorCfg, .key = key, .cursor = &cursor) &&
                  (cursor.line == 5ULL),
              "a press on the name of the bone puts the cursor on its statement");
    names_cut_checked(raster, work, frame, palette);
    cli_check((pressed(work, frame, R2D_SKELETONVIEW_TAB + R2D_SKELETON_EDITOR_DOPESHEET) == (int)WORK_TAKEN) &&
                  (shown_read().tab == R2D_SKELETON_EDITOR_DOPESHEET),
              "a press on the tab Dopesheet shows the Dopesheet again");
    foot_checked(work, frame);
    names_cut_checked(raster, work, frame, palette);
    sheet_rows_checked(work, frame, key);
    clip_buttons_checked(work, frame, key);
    sheet_view_checked(work, frame, key);
    sheet_fields_checked(work, frame, key);
    sheet_settings_checked(work, frame);
    settings_set_checked();
    sync_checked(work, frame);
    box_deselect_checked(work, frame, key);
    preview_checked(work, frame, key);
}

// A loop made by a key of 0 at the frame 4. Ctrl and Alt in a drag of the key at 0 move it a frame inside the loop. A
// key at 0 and the last key take 60, the value of the loop at its end. Ctrl and Alt let go put the keys back, as a
// move gives them. One undo takes back the drag, and one more the new key
static void offset_checked(Work *work, const WindowFrame *frame, const char *key, unsigned int first, int row_y)
{
    // the ruler keeps the frames of the last bake, 0 to 2
    const int start_x = sheet_frame_x(frame, 0u);
    const int middle_x = sheet_frame_x(frame, 1u);
    // the line `end` of the animation is the row 17 from 0
    const char loop[] = "time 2\nroot.rotate(deg 0)\n";
    const ViewInput added = {
        .type = VIEW_REPLACE, .text = loop, .length = sizeof(loop) - 1u, .from = {17ULL, 0ULL}, .to = {17ULL, 0ULL}};
    view_input(key, &added);
    (void)EMBED_CALL(r2d_skeleton_editor.step, R2dSkeletonEditorCfg, .key = key);
    const int looped = view_holds(key, "time 2\nroot.rotate(deg 0)\nend\n");
    // the key of 0 at the frame 4 adds a key to the overview, and thus the row of the bone starts one key later
    const unsigned int root = R2D_SKELETONVIEW_KEYS + shown_read().sheet[1].first;
    cli_check(looped && (root == first + 1u) &&
                  (key_pressed(work, frame, root, start_x, row_y, 0u, 1u) == (int)WORK_CURSOR) &&
                  (moved_to(work, frame, middle_x, row_y, MOD_CONTROL | MOD_ALT) == WORK_EDITED) &&
                  view_holds(key, "time 0\nroot.rotate(deg 60)\ntime 0.5\nroot.rotate(deg 0)\ntime 1\n"
                                  "root.rotate(deg 180)\ntime 2\nroot.rotate(deg 60)\nend\n"),
              "with Ctrl and Alt a drag moves the key at 0 inside the loop, and a new key keeps the loop whole");
    cli_check((moved_to(work, frame, middle_x, row_y, 0u) == WORK_EDITED) &&
                  view_holds(key, "time 0.5\nroot.rotate(deg 0)\ntime 1\nroot.rotate(deg 180)\ntime 2\n"
                                  "root.rotate(deg 0)\nend\n"),
              "Ctrl and Alt let go in the drag put the keys back, as a move gives them");
    EMBED_CALL(window_work.released, WorkCfg, .work = work, .frame = frame);
    const ViewInput undo = {.type = EDITOR_VIEW_KEY, .name = "undo"};
    view_input(key, &undo);
    (void)EMBED_CALL(r2d_skeleton_editor.step, R2dSkeletonEditorCfg, .key = key);
    cli_check(undone(work, frame, key), "one undo takes back the drag with Offset, and one the new key");
    (void)EMBED_CALL(r2d_skeleton_sheet.framed, R2dSkeletonEditorCfg, .at = 0u);
}

// whether the key `at` of the row of the bone root stands selected
static int key_selected(unsigned int at)
{
    const R2dSkeletonEditorShown shown = shown_read();
    return shown.keys[shown.sheet[1].first + at].selected != 0u;
}

// The edits of the keys of the animation turn, at the frames 0 and 2 of the row of the bone. A press with Ctrl adds a
// key to the selection, and a second press takes it out. Ctrl+A selects each key of the row. A box selects the keys in
// it.
//
// A drag moves a key a whole frame. With Ctrl and Shift the drag copies the key, and with Shift it moves the key part
// of a frame. A double press deletes a key, and Delete deletes the selected keys. One undo takes back each edit
static void edits_checked(Raster *raster, Work *work, const WindowFrame *frame, const Palette *palette, const char *key)
{
    const unsigned int first = R2D_SKELETONVIEW_KEYS + shown_read().sheet[1].first;
    const Rect rect = panel_body(frame, R2D_PANEL_FOOT);
    const int sheet_y = rect.y;
    const int row_y = sheet_y + R2D_SKELETONVIEW_BAR + (2 * R2D_SKELETONVIEW_ROW) + (R2D_SKELETONVIEW_ROW / 2);
    const int start_x = sheet_frame_x(frame, 0u);
    const int middle_x = sheet_frame_x(frame, 1u);
    // the columns keep the zoom of the checks before
    EMBED_CALL(r2d_skeleton_timeline.fitted, R2dSkeletonEditorCfg, .key = NULL);
    (void)key_pressed(work, frame, first, start_x, row_y, MOD_CONTROL, 1u);
    EMBED_CALL(window_work.released, WorkCfg, .work = work, .frame = frame);
    cli_check(key_selected(0u) && key_selected(1u), "a press with Ctrl adds a key to the selection");
    (void)key_pressed(work, frame, first, start_x, row_y, MOD_CONTROL, 1u);
    EMBED_CALL(window_work.released, WorkCfg, .work = work, .frame = frame);
    cli_check(!key_selected(0u) && key_selected(1u), "a second press with Ctrl takes the key out of the selection");
    cli_check(
        (EMBED_CALL(window_work.key, WorkCfg, .work = work, .frame = frame, .name = "Mod+A") == (int)WORK_TAKEN) &&
            key_selected(0u) && key_selected(1u),
        "Ctrl+A selects each key of the row of the last press");
    const unsigned int room =
        EMBED_CALL(window_work.hit, WorkCfg, .work_read = work, .frame = frame, .x = middle_x, .y = row_y);
    (void)key_pressed(work, frame, room, middle_x, row_y, 0u, 1u);
    cli_check((room == R2D_SKELETONVIEW_SHEET) && !key_selected(0u) && !key_selected(1u),
              "a press on empty room begins a box, and the selection is empty");
    cli_check((moved_to(work, frame, sheet_frame_x(frame, 2u) + 4, row_y + 2, 0u) == WORK_CURSOR) &&
                  !key_selected(0u) && key_selected(1u) && shown_read().boxing,
              "the box selects the key inside it");
    drawn(raster, work, frame, palette);
    EMBED_CALL(window_work.released, WorkCfg, .work = work, .frame = frame);
    cli_check(!shown_read().boxing, "the release ends the box");
    cli_check((key_pressed(work, frame, first, start_x, row_y, 0u, 1u) == (int)WORK_CURSOR) && key_selected(0u) &&
                  !key_selected(1u) && (moved_to(work, frame, middle_x, row_y, 0u) == WORK_EDITED) &&
                  view_holds(key, "time 0.5\nroot.rotate(deg 0)\ntime 1\n") &&
                  (shown_read().keys[shown_read().sheet[1].first].frame == 1u) && key_selected(0u),
              "a drag moves the key a whole frame under a time of its own, and it stays selected");
    cli_check(undone(work, frame, key), "one undo takes back the move");
    cli_check((key_pressed(work, frame, first, start_x, row_y, MOD_CONTROL | MOD_SHIFT, 1u) == (int)WORK_CURSOR) &&
                  (moved_to(work, frame, middle_x, row_y, 0u) == WORK_EDITED) &&
                  view_holds(key, "time 0\nroot.rotate(deg 0)\ntime 0.5\nroot.rotate(deg 0)\ntime 1\n"),
              "a drag with Ctrl and Shift copies the key");
    cli_check(undone(work, frame, key), "one undo takes back the copy");
    cli_check((key_pressed(work, frame, first, start_x, row_y, 0u, 1u) == (int)WORK_CURSOR) &&
                  (moved_to(work, frame, middle_x, row_y, MOD_ALT) == WORK_EDITED) &&
                  view_holds(key, "time 0.5\nroot.rotate(deg 0)\ntime 1.5\nroot.rotate(deg 180)\n") &&
                  key_selected(0u) && !key_selected(1u),
              "with Alt a drag carries the keys after the moved key, as Shift does");
    cli_check((moved_to(work, frame, middle_x, row_y, 0u) == WORK_EDITED) &&
                  view_holds(key, "time 0.5\nroot.rotate(deg 0)\ntime 1\nroot.rotate(deg 180)\n"),
              "Alt let go in the drag puts the keys after the moved key back");
    cli_check(undone(work, frame, key), "one undo takes back the move with Shift");
    unsigned int toggles = 0u;
    view_looked(work, frame);
    for (int x = rect.x; x < rect.x + rect.width; x += 1)
    {
        const unsigned int part =
            part_looked(x, rect.y + rect.height - R2D_SKELETONVIEW_BAR + R2D_SKELETONVIEW_GAP + 1) -
            R2D_SKELETONVIEW_SHIFTING;
        // each toggle found sets its bit
        toggles |= (part < R2D_SKELETONVIEW_SHIFT_WORDS) ? (1u << part) : 0u;
    }
    cli_check((toggles == 7u) && (pressed(work, frame, R2D_SKELETONVIEW_SHIFTING) == (int)WORK_TAKEN) &&
                  shown_read().sheet_shift &&
                  (key_pressed(work, frame, first, start_x, row_y, 0u, 1u) == (int)WORK_CURSOR) &&
                  (moved_to(work, frame, middle_x, row_y, 0u) == WORK_EDITED) &&
                  view_holds(key, "time 0.5\nroot.rotate(deg 0)\ntime 1.5\nroot.rotate(deg 180)\n"),
              "the foot holds Shift, Offset and Adjust, and with Shift on a drag carries the keys after the moved key");
    cli_check(undone(work, frame, key), "one undo takes back the move with Shift on");
    cli_check((pressed(work, frame, R2D_SKELETONVIEW_SHIFTING + 1u) == (int)WORK_TAKEN) && shown_read().sheet_offset &&
                  (key_pressed(work, frame, first, start_x, row_y, 0u, 1u) == (int)WORK_CURSOR) &&
                  (moved_to(work, frame, middle_x, row_y, 0u) == WORK_EDITED) &&
                  view_holds(key, "time 0.5\nroot.rotate(deg 0)\ntime 1\nroot.rotate(deg 180)\n"),
              "with Offset on as well, Offset goes before Shift, and keys of no loop move as a move gives them");
    cli_check(undone(work, frame, key), "one undo takes back the move with Offset on");
    (void)pressed(work, frame, R2D_SKELETONVIEW_SHIFTING);
    (void)pressed(work, frame, R2D_SKELETONVIEW_SHIFTING + 1u);
    cli_check(!shown_read().sheet_shift && !shown_read().sheet_offset, "a second press turns Shift and Offset off");
    offset_checked(work, frame, key, first, row_y);
    cli_check((key_pressed(work, frame, first, start_x, row_y, 0u, 1u) == (int)WORK_CURSOR) &&
                  (moved_to(work, frame, middle_x - 3, row_y, MOD_SHIFT) == WORK_EDITED) &&
                  view_holds(key, "time 0.") && !view_holds(key, "time 0.5\n") && !view_holds(key, "time 0\n"),
              "with Shift a drag moves the key part of a frame");
    cli_check(undone(work, frame, key), "one undo takes back the move of part of a frame");
    cli_check((key_pressed(work, frame, first, start_x, row_y, 0u, 2u) == (int)WORK_EDITED) &&
                  view_holds(key, "animation turn\ntime 1\nroot.rotate(deg 180)\nend\n"),
              "a double press deletes the key");
    cli_check(undone(work, frame, key), "one undo takes back the delete");
    (void)key_pressed(work, frame, first + 1u, sheet_frame_x(frame, 2u), row_y, 0u, 1u);
    EMBED_CALL(window_work.released, WorkCfg, .work = work, .frame = frame);
    cli_check(
        (EMBED_CALL(window_work.key, WorkCfg, .work = work, .frame = frame, .name = "Delete") == (int)WORK_EDITED) &&
            view_holds(key, "time 0\nroot.rotate(deg 0)\nend\n"),
        "Delete deletes the selected key, and its time with it");
    cli_check(undone(work, frame, key), "one undo takes back the delete of the selection");
    (void)EMBED_CALL(r2d_skeleton_sheet.framed, R2dSkeletonEditorCfg, .at = 0u);
}

// the state of the key button of the tool `tool` of edit.h
static unsigned int key_state(unsigned int tool)
{
    return shown_read().key_states[tool];
}

// The first place across the toolbar whose press finds the part `index`, at the middle of the row of the toolbar. -1
// where no place finds it
static int bar_part_x(const Work *work, const WindowFrame *frame, unsigned int index)
{
    const Rect rect = panel_body(frame, R2D_PANEL_SCENE);
    const int bar_y = rect.y + rect.height - R2D_SKELETONVIEW_TOOLBAR + (R2D_SKELETONVIEW_BAR / 2);
    int found = -1;
    view_looked(work, frame);
    for (int x = rect.x; (x < (rect.x + rect.width)) && (found < 0); x += 1)
    {
        found = (part_looked(x, bar_y) == index) ? x : -1;
    }
    return found;
}

// The bone of the box `box` pressed and dragged 32 pixels across, four units of the pose. The answer is that of the
// move
static unsigned int bone_dragged(Work *work, const WindowFrame *frame, Rect box)
{
    (void)EMBED_CALL(window_work.press, WorkCfg, .work = work, .frame = frame, .index = R2D_SKELETONVIEW_VIEWPORT,
                     .x = box.x + 80, .y = box.y + 66);
    return moved_to(work, frame, box.x + 112, box.y + 66, 0u);
}

// Adjust with Translate, with keys of translate at 0 and 1 seconds and each key selected. A drag of the bone four units
// across adds 4 to each key of translate, and the keys of rotate stay. The text keeps no change that no key holds. One
// undo takes back the drag, and two more the keys of translate
static void adjust_checked(Work *work, const WindowFrame *frame, const char *key, Rect box)
{
    static const char s_later[] = "root.translate(px 10 0)\n";
    static const char s_first[] = "root.translate(px 0 0)\n";
    const ViewInput later = {.type = VIEW_REPLACE,
                             .text = s_later,
                             .length = sizeof(s_later) - 1u,
                             .from = {17ULL, 0ULL},
                             .to = {17ULL, 0ULL}};
    view_input(key, &later);
    const ViewInput first = {.type = VIEW_REPLACE,
                             .text = s_first,
                             .length = sizeof(s_first) - 1u,
                             .from = {15ULL, 0ULL},
                             .to = {15ULL, 0ULL}};
    view_input(key, &first);
    (void)EMBED_CALL(r2d_skeleton_editor.step, R2dSkeletonEditorCfg, .key = key);
    EMBED_CALL(r2d_skeleton_sheet.all, R2dSkeletonEditorCfg, .key = key);
    EMBED_CALL(r2d_skeleton_sheet.all, R2dSkeletonEditorCfg, .key = key);
    cli_check((pressed(work, frame, R2D_SKELETONVIEW_SHIFTING + 2u) == (int)WORK_TAKEN) && shown_read().sheet_adjust,
              "a press on Adjust turns it on");
    cli_check((bone_dragged(work, frame, box) == WORK_EDITED) &&
                  view_holds(key, "time 0\nroot.rotate(deg 0)\nroot.translate(px 4 0)\ntime 1\n"
                                  "root.rotate(deg 180)\nroot.translate(px 14 0)\nend\n") &&
                  (key_state(REDDO2D_TOOL_TRANSLATE) == R2D_SKELETON_EDITOR_KEY_KEYED),
              "with Adjust a drag adds its change to each selected key of its tool on the bone");
    cli_check((moved_to(work, frame, box.x + 144, box.y + 66, 0u) == WORK_EDITED) &&
                  view_holds(key, "root.translate(px 8 0)\ntime 1\nroot.rotate(deg 180)\nroot.translate(px 18 0)\n"),
              "each move of the drag adds the change since the press to the keys as they were at the press");
    EMBED_CALL(window_work.released, WorkCfg, .work = work, .frame = frame);
    const ViewInput undo = {.type = EDITOR_VIEW_KEY, .name = "undo"};
    view_input(key, &undo);
    (void)EMBED_CALL(r2d_skeleton_editor.step, R2dSkeletonEditorCfg, .key = key);
    cli_check(view_holds(key, "root.translate(px 0 0)\ntime 1\nroot.rotate(deg 180)\nroot.translate(px 10 0)\n"),
              "one undo takes back the drag with Adjust");
    (void)pressed(work, frame, R2D_SKELETONVIEW_SHIFTING + 2u);
    view_input(key, &undo);
    cli_check(undone(work, frame, key) && !shown_read().sheet_adjust,
              "two more undos take back the keys of translate, and a second press turns Adjust off");
}

// K typed over the view
static int k_typed(Work *work, const WindowFrame *frame)
{
    return EMBED_CALL(window_work.text, WorkCfg, .work = work, .frame = frame, .text = "k", .length = 1ULL);
}

// The keys of animate mode with Translate, at the frame 0 of the animation turn. The lit bone has a key of Rotate
// there, and no other key. A drag of the bone is a change that no key holds: the bone and the frame move, and the text
// stays. K keys it. With Auto Key each move keys it, and one undo takes back the drag.
//
// A key button keys its tool. A change of the frame on show loses a change
static void keys_checked(Raster *raster, Work *work, const WindowFrame *frame, const Palette *palette, const char *key,
                         Rect box)
{
    (void)EMBED_CALL(window_work.press, WorkCfg, .work = work, .frame = frame, .index = R2D_SKELETONVIEW_VIEWPORT,
                     .x = box.x + 80, .y = box.y + 66);
    EMBED_CALL(window_work.released, WorkCfg, .work = work, .frame = frame);
    cli_check((key_state(REDDO2D_TOOL_ROTATE) == R2D_SKELETON_EDITOR_KEY_KEYED) &&
                  (key_state(REDDO2D_TOOL_TRANSLATE) == R2D_SKELETON_EDITOR_KEY_NONE) &&
                  (key_state(REDDO2D_TOOL_SHEAR) == R2D_SKELETON_EDITOR_KEY_NONE),
              "the key button of a tool with a key at the frame is red, and of one with none green");
    drawn(raster, work, frame, palette);
    const Rect rect = panel_body(frame, R2D_PANEL_SCENE);
    const int bar_y = rect.y + rect.height - R2D_SKELETONVIEW_TOOLBAR + (R2D_SKELETONVIEW_BAR / 2);
    const int rotate_x = bar_part_x(work, frame, R2D_SKELETONVIEW_KEYING + REDDO2D_TOOL_ROTATE);
    const int translate_x = bar_part_x(work, frame, R2D_SKELETONVIEW_KEYING + REDDO2D_TOOL_TRANSLATE);
    const int side = R2D_SKELETONVIEW_BAR - (2 * R2D_SKELETONVIEW_GAP);
    cli_check((rotate_x >= 0) && (translate_x >= 0) &&
                  (pixel_at(raster, rotate_x + (side / 2), bar_y) == palette->dot_failed) &&
                  (pixel_at(raster, translate_x + (side / 2), bar_y) == palette->dot_up),
              "a key button follows each tool in animate mode, in the color of its state");
    cli_check((bone_dragged(work, frame, box) == WORK_EDITED) && !view_holds(key, "translate") &&
                  (key_state(REDDO2D_TOOL_TRANSLATE) == R2D_SKELETON_EDITOR_KEY_CHANGED),
              "a drag of a bone in animate mode is a change that no key holds, and its key button is yellow");
    drawn(raster, work, frame, palette);
    cli_check(pixel_at(raster, box.x + 112, box.y + 64) == palette->signal, "the bone on show follows the change");
    // the square runs four units each side of the root, and the drag moves the root four units across
    cli_check((pixel_at(raster, box.x + 120, box.y + 40) == 0xffff0000u) &&
                  (pixel_at(raster, box.x + 40, box.y + 40) != 0xffff0000u),
              "the frame on show follows the change, as the pose_bake draws it");
    EMBED_CALL(window_work.released, WorkCfg, .work = work, .frame = frame);
    cli_check((k_typed(work, frame) == (int)WORK_EDITED) &&
                  view_holds(key, "time 0\nroot.rotate(deg 0)\nroot.translate(px 4 0)\ntime 1\n") &&
                  (key_state(REDDO2D_TOOL_TRANSLATE) == R2D_SKELETON_EDITOR_KEY_KEYED),
              "K keys the change at the frame on show");
    cli_check(undone(work, frame, key), "one undo takes back the key");
    cli_check((pressed(work, frame, R2D_SKELETONVIEW_AUTO) == (int)WORK_TAKEN) && shown_read().auto_key,
              "a press on Auto Key turns it on");
    cli_check((bone_dragged(work, frame, box) == WORK_EDITED) && view_holds(key, "root.translate(px 4 0)\n") &&
                  (moved_to(work, frame, box.x + 144, box.y + 66, 0u) == WORK_EDITED) &&
                  view_holds(key, "root.translate(px 8 0)\n") && !view_holds(key, "px 4 0"),
              "with Auto Key each move of a drag keys the change");
    cli_check(undone(work, frame, key), "one undo takes back the keys of the whole drag");
    (void)pressed(work, frame, R2D_SKELETONVIEW_AUTO);
    cli_check((pressed(work, frame, R2D_SKELETONVIEW_KEYING + REDDO2D_TOOL_SCALE) == (int)WORK_EDITED) &&
                  view_holds(key, "time 0\nroot.rotate(deg 0)\nroot.scale(1 1)\ntime 1\n"),
              "a press on a key button keys its tool with the values on show");
    cli_check(undone(work, frame, key), "one undo takes back the key of the button");
    (void)bone_dragged(work, frame, box);
    EMBED_CALL(window_work.released, WorkCfg, .work = work, .frame = frame);
    (void)pressed(work, frame, R2D_SKELETONVIEW_CONTROL + R2D_SKELETON_EDITOR_NEXT);
    (void)pressed(work, frame, R2D_SKELETONVIEW_CONTROL + R2D_SKELETON_EDITOR_FIRST);
    cli_check((key_state(REDDO2D_TOOL_TRANSLATE) == R2D_SKELETON_EDITOR_KEY_NONE) &&
                  (k_typed(work, frame) == (int)WORK_TAKEN) && !view_holds(key, "translate"),
              "a change of the frame on show loses the change, and K then keys nothing");
    drawn(raster, work, frame, palette);
    cli_check((pixel_at(raster, box.x + 40, box.y + 40) == 0xffff0000u) &&
                  (pixel_at(raster, box.x + 120, box.y + 40) != 0xffff0000u),
              "with the change lost, the frame of the store shows again");
    adjust_checked(work, frame, key, box);
}

// A square with a straight path three units under the root, from six units left to six units right. A green
// `boundingbox` runs from seven units left to seven units right, between seven and five units over the root
static const char s_rope[] = "skeleton rope\n"
                             "x -8\n"
                             "y -8\n"
                             "size 16 16\n"
                             "fps 2\n"
                             "bone root length 4\n"
                             "slot root.body attachment square\n"
                             "slot root.line attachment line\n"
                             "slot root.hit attachment hit\n"
                             "skin default\n"
                             "attachment root.body.square region\n"
                             "rect -4 -4 8 8 color ff0000ff\n"
                             "end\n"
                             "attachment root.line.line path\n"
                             "vertices -8 3 -6 3 -4 3\n"
                             "vertices 4 3 6 3 8 3\n"
                             "end\n"
                             "attachment root.hit.hit boundingbox color 00ff00ff\n"
                             "vertices -7 -7 7 -7 7 -5 -7 -5\n"
                             "end\n"
                             "end\n";

// The outlines of Spine over the frame: the path in the orange of a path, and the `boundingbox` in its own color. Each
// stays at its place at the zoom of 8
static void outlines_checked(Raster *raster, Work *work, const WindowFrame *frame, const Palette *palette)
{
    file_written("skel/rope.skeleton", s_rope);
    char key_text[NAME_MAX_LEN];
    const char *const key = view_opened("skel/rope.skeleton", key_text);
    (void)EMBED_CALL(r2d_skeleton_editor.opened, R2dSkeletonEditorCfg, .key = key);
    baked("skel/rope.skeleton", s_rope, 1ULL);
    (void)editor_stepped(key, "skel/rope.skeleton");
    (void)pressed(work, frame, R2D_SKELETONVIEW_MODE);
    drawn(raster, work, frame, palette);
    const Rect box = box_placed(frame);
    cli_check((shown_read().outline_count == 3u) && (pixel_at(raster, box.x + 64, box.y + 88) == 0xffff7f00u) &&
                  (pixel_at(raster, box.x + 16, box.y + 88) == 0xffff7f00u),
              "the path draws its curve in the orange of a path of Spine");
    cli_check((pixel_at(raster, box.x + 64, box.y + 8) == 0xff00ff00u) &&
                  (pixel_at(raster, box.x + 64, box.y + 24) == 0xff00ff00u) &&
                  (pixel_at(raster, box.x + 64, box.y + 16) != 0xff00ff00u),
              "the `boundingbox` draws its edges in its own color");
    EMBED_CALL(r2d_skeleton_editor.closed, R2dSkeletonEditorCfg, .key = key);
}

// An arm of two bones on the square. The root runs three units across from the middle. The hand stands three units
// across and two down from it, and runs three units across. Their statements are the lines 6 and 7, from 1. The
// animation wave keys the turn of the root at 0
static const char s_arm[] = "skeleton arm\n"
                            "x -8\n"
                            "y -8\n"
                            "size 16 16\n"
                            "fps 2\n"
                            "bone root length 3\n"
                            "bone root.hand x 3 y 2 length 3\n"
                            "slot root.body attachment square\n"
                            "skin default\n"
                            "attachment root.body.square region\n"
                            "rect -4 -4 8 8 color ff0000ff\n"
                            "end\n"
                            "end\n"
                            "animation wave\n"
                            "time 0\n"
                            "root.rotate(deg 0)\n"
                            "end\n";

// the pixel of the place `units` of the pose across the box `box`, at the zoom of 8
static int arm_pixel(Rect box, float units)
{
    // a place of the arm is a few units, a few dozen pixels
    return box.x + 64 + (int)(units * 8.0f);
}

// the pixel of the place `units` of the pose down the box `box`, at the zoom of 8
static int arm_row(Rect box, float units)
{
    // a place of the arm is a few units, a few dozen pixels
    return box.y + 64 + (int)(units * 8.0f);
}

// The box of the frame in the viewport. In animate mode the Dopesheet takes its height at the foot, and the box stands
// in the middle of the rest
static Rect arm_box(const WindowFrame *frame)
{
    const Rect rect = panel_body(frame, R2D_PANEL_SCENE);
    const int width = rect.width;
    const int height = rect.height - R2D_SKELETONVIEW_TOOLBAR;
    return (Rect){rect.x + ((width - 128) / 2), rect.y + ((height - 128) / 2), 128, 128};
}

// the press of the viewport at the place x, y of the pose, with the keys `mods`
static unsigned int arm_pressed(Work *work, const WindowFrame *frame, float x, float y, unsigned int mods)
{
    const Rect box = arm_box(frame);
    // the answer of a press is a small count
    return (unsigned int)EMBED_CALL(window_work.press, WorkCfg, .work = work, .frame = frame,
                                    .index = R2D_SKELETONVIEW_VIEWPORT, .x = arm_pixel(box, x), .y = arm_row(box, y),
                                    .mods = mods);
}

// the move of the pointer to the place x, y of the pose
static unsigned int arm_moved(Work *work, const WindowFrame *frame, float x, float y)
{
    const Rect box = arm_box(frame);
    return moved_to(work, frame, arm_pixel(box, x), arm_row(box, y), 0u);
}

// the bits of the selected bones in the first word, or 0 where the selection is empty
static unsigned long long arm_picks(void)
{
    const R2dSkeletonEditorShown shown = shown_read();
    return (shown.bone_picks != NULL) ? shown.bone_picks[0] : 0ULL;
}

// one undo in the view `key`, after the release of the press
static void arm_undone(Work *work, const WindowFrame *frame, const char *key)
{
    EMBED_CALL(window_work.released, WorkCfg, .work = work, .frame = frame);
    const ViewInput undo = {.type = EDITOR_VIEW_KEY, .name = "undo"};
    view_input(key, &undo);
    (void)EMBED_CALL(r2d_skeleton_editor.step, R2dSkeletonEditorCfg, .key = key);
}

// The Pose tool of Spine on the arm. A drag of the hand alone turns the hand to point at the pointer. A Ctrl press on
// the root adds it to the selection. A drag of the hand then turns both bones until the tip reaches the pointer, and
// one undo takes back both statements. A press at the origin of the hand moves it.
//
// A press in empty space ends the selection, and a drag there draws a box that selects each bone whose origin it
// holds. In animate mode with Auto Key, the drag of the chain keys both bones
static void pose_checked(Raster *raster, Work *work, const WindowFrame *frame, const Palette *palette)
{
    file_written("skel/arm.skeleton", s_arm);
    char key_text[NAME_MAX_LEN];
    const char *const key = view_opened("skel/arm.skeleton", key_text);
    (void)EMBED_CALL(r2d_skeleton_editor.opened, R2dSkeletonEditorCfg, .key = key);
    baked("skel/arm.skeleton", s_arm, 1ULL);
    (void)editor_stepped(key, "skel/arm.skeleton");
    (void)pressed(work, frame, R2D_SKELETONVIEW_MODE);
    (void)pressed(work, frame, R2D_SKELETONVIEW_WORD + R2D_SKELETONVIEW_TOOLS);
    cli_check((pressed(work, frame, R2D_SKELETONVIEW_POSING) == (int)WORK_TAKEN) &&
                  (shown_read().tool == R2D_SKELETON_TOOL_POSE),
              "a press on Pose picks the Pose tool");
    // the keys of Spine for its tools, each with the tool that it picks
    static const char *const s_keys[5] = {"V", "x", "Z", "c", "b"};
    static const unsigned int s_tools[5] = {1u, 2u, 3u, 0u, R2D_SKELETON_TOOL_POSE};
    int picks = 1;
    for (unsigned int at = 0u; at < 5u; at += 1u)
    {
        const int answer =
            EMBED_CALL(window_work.text, WorkCfg, .work = work, .frame = frame, .text = s_keys[at], .length = 1ULL);
        picks = picks && (answer == (int)WORK_TAKEN) && (shown_read().tool == s_tools[at]);
    }
    cli_check(picks, "V, X, Z, C and B pick Translate, Scale, Shear, Rotate and Pose, as in Spine");
    Position cursor = {0ULL, 0ULL};
    cli_check((arm_pressed(work, frame, 4.5f, 2.0f, 0u) == WORK_CURSOR) &&
                  EMBED_CALL(view_cursor_table.cursor, ViewCursorCfg, .key = key, .cursor = &cursor) &&
                  (cursor.line == 6ULL) && (arm_picks() == 2ULL),
              "a press on the hand selects it alone and puts the cursor on its statement");
    cli_check((arm_moved(work, frame, 3.0f, 6.0f) == WORK_EDITED) &&
                  view_holds(key, "bone root length 3\nbone root.hand x 3 y 2 length 3 rotation 90\n"),
              "a drag of the hand turns it alone to point at the pointer");
    arm_undone(work, frame, key);
    cli_check(view_holds(key, "bone root length 3\nbone root.hand x 3 y 2 length 3\n"), "one undo takes back the turn");
    cli_check((arm_pressed(work, frame, 1.5f, 0.0f, MOD_CONTROL) == WORK_CURSOR) && (arm_picks() == 3ULL),
              "a Ctrl press on the root adds it to the selection");
    EMBED_CALL(window_work.released, WorkCfg, .work = work, .frame = frame);
    cli_check((arm_pressed(work, frame, 4.5f, 2.0f, 0u) == WORK_CURSOR) && (arm_picks() == 3ULL),
              "a press on a selected bone keeps the selection");
    cli_check((arm_moved(work, frame, 0.0f, 5.0f) == WORK_EDITED) && view_holds(key, "bone root length 3 rotation ") &&
                  view_holds(key, "bone root.hand x 3 y 2 length 3 rotation "),
              "a drag of the hand turns the root and the hand");
    arm_undone(work, frame, key);
    cli_check(view_holds(key, "bone root length 3\nbone root.hand x 3 y 2 length 3\n"),
              "one undo takes back the turns of both bones");
    cli_check((arm_pressed(work, frame, 3.0f, 2.0f, 0u) == WORK_CURSOR) &&
                  (arm_moved(work, frame, 4.0f, 2.0f) == WORK_EDITED) &&
                  view_holds(key, "bone root.hand x 4 y 2 length 3\n"),
              "a drag from the origin of the hand moves it");
    arm_undone(work, frame, key);
    cli_check((arm_pressed(work, frame, -6.0f, 6.0f, 0u) == WORK_CURSOR) && (arm_picks() == 0ULL),
              "a press in empty space ends the selection");
    EMBED_CALL(window_work.released, WorkCfg, .work = work, .frame = frame);
    (void)arm_pressed(work, frame, -1.0f, -1.0f, 0u);
    (void)arm_moved(work, frame, 4.0f, 3.0f);
    drawn(raster, work, frame, palette);
    const Rect box = arm_box(frame);
    cli_check(shown_read().bone_boxing &&
                  (pixel_at(raster, arm_pixel(box, 1.5f), arm_row(box, -1.0f)) == palette->link),
              "a drag in empty space draws a box");
    EMBED_CALL(window_work.released, WorkCfg, .work = work, .frame = frame);
    cli_check(!shown_read().bone_boxing && (arm_picks() == 3ULL), "the box selects each bone whose origin it holds");
    (void)pressed(work, frame, R2D_SKELETONVIEW_MODE + 1u);
    (void)pressed(work, frame, R2D_SKELETONVIEW_AUTO);
    cli_check((arm_pressed(work, frame, 4.5f, 2.0f, 0u) == WORK_CURSOR) && (arm_picks() == 3ULL),
              "Animate keeps the selection");
    cli_check((arm_moved(work, frame, 0.0f, 5.0f) == WORK_EDITED) && view_holds(key, "root.rotate(deg ") &&
                  view_holds(key, "root.hand.rotate(deg "),
              "in animate mode, Auto Key keys the turn of each bone of the chain");
    arm_undone(work, frame, key);
    (void)pressed(work, frame, R2D_SKELETONVIEW_AUTO);
    (void)pressed(work, frame, R2D_SKELETONVIEW_MODE);
    EMBED_CALL(r2d_skeleton_editor.closed, R2dSkeletonEditorCfg, .key = key);
}

// The vertices of the rope, as Spine edits them. A press on a corner of the `boundingbox` selects it and the corner,
// and a drag moves the corner alone. A drag of a knot of the path moves its two handles with it. With Alt, a drag of
// a handle moves that handle alone. Ctrl adds a handle to the selection, and the selected vertices draw in the color
// of a selection. Closed under the tree turns the key of the path, and Escape ends the selection
static void vertices_checked(Raster *raster, Work *work, const WindowFrame *frame, const Palette *palette)
{
    file_written("skel/rope.skeleton", s_rope);
    char key_text[NAME_MAX_LEN];
    const char *const key = view_opened("skel/rope.skeleton", key_text);
    (void)EMBED_CALL(r2d_skeleton_editor.opened, R2dSkeletonEditorCfg, .key = key);
    baked("skel/rope.skeleton", s_rope, 1ULL);
    (void)editor_stepped(key, "skel/rope.skeleton");
    (void)pressed(work, frame, R2D_SKELETONVIEW_MODE);
    Position cursor = {0ULL, 0ULL};
    cli_check((arm_pressed(work, frame, 7.0f, -7.0f, 0u) == WORK_CURSOR) &&
                  EMBED_CALL(view_cursor_table.cursor, ViewCursorCfg, .key = key, .cursor = &cursor) &&
                  (cursor.line == 17ULL) && (shown_read().shape_slot == 2u) && (shown_read().vertex_picks[0] == 2ULL),
              "a press on a corner of the `boundingbox` selects it and the corner");
    cli_check((arm_moved(work, frame, 8.0f, -8.0f) == WORK_EDITED) &&
                  view_holds(key, "boundingbox color 00ff00ff\nvertices -7 -7 8 -8 7 -5 -7 -5\nend\n"),
              "a drag of the corner moves it alone");
    arm_undone(work, frame, key);
    cli_check(view_holds(key, "vertices -7 -7 7 -7 7 -5 -7 -5\n"), "one undo takes back the move of the corner");
    cli_check((arm_pressed(work, frame, 6.0f, 3.0f, 0u) == WORK_CURSOR) &&
                  EMBED_CALL(view_cursor_table.cursor, ViewCursorCfg, .key = key, .cursor = &cursor) &&
                  (cursor.line == 13ULL) && (shown_read().shape_slot == 1u) &&
                  (shown_read().shape_type == REDDO2D_ATTACHMENT_PATH) && (shown_read().vertex_picks[0] == 16ULL),
              "a press on a knot of the path selects the path and the knot");
    cli_check((arm_moved(work, frame, 6.0f, 4.0f) == WORK_EDITED) &&
                  (arm_moved(work, frame, 6.0f, 5.0f) == WORK_EDITED) &&
                  view_holds(key, "vertices -8 3 -6 3 -4 3\nvertices 4 5 6 5 8 5\nend\n"),
              "a drag of the knot moves its handles with it");
    cli_check(EMBED_CALL(view_cursor_table.cursor, ViewCursorCfg, .key = key, .cursor = &cursor) &&
                  (cursor.line == 13ULL),
              "the cursor stays on the statement of the path through the drag");
    arm_undone(work, frame, key);
    cli_check(view_holds(key, "vertices 4 3 6 3 8 3\n"), "one undo takes back each move of the drag");
    cli_check((arm_pressed(work, frame, 8.0f, 3.0f, 0u) == WORK_CURSOR) && (shown_read().vertex_picks[0] == 32ULL),
              "a press on a handle selects it alone");
    const Rect box = arm_box(frame);
    cli_check((moved_to(work, frame, arm_pixel(box, 8.0f), arm_row(box, 5.0f), MOD_ALT) == WORK_EDITED) &&
                  view_holds(key, "vertices 4 3 6 3 8 5\n"),
              "with Alt, a drag of a handle moves it alone");
    arm_undone(work, frame, key);
    cli_check((arm_pressed(work, frame, 6.0f, 3.0f, MOD_CONTROL) == WORK_CURSOR) &&
                  (shown_read().vertex_picks[0] == 48ULL),
              "a Ctrl press on the knot adds it to the selection");
    EMBED_CALL(window_work.released, WorkCfg, .work = work, .frame = frame);
    drawn(raster, work, frame, palette);
    cli_check((pixel_at(raster, arm_pixel(box, 6.0f), arm_row(box, 3.0f)) == palette->signal) &&
                  (pixel_at(raster, arm_pixel(box, -6.0f), arm_row(box, 3.0f)) == 0xffff7f00u),
              "the selected vertices draw in the color of a selection, and the others in the orange of a path");
    cli_check((pressed(work, frame, R2D_SKELETONVIEW_PROPERTIES + 1u) == (int)WORK_EDITED) &&
                  view_holds(key, "attachment root.line.line path closed true\n"),
              "Closed under the tree closes the path");
    cli_check(shown_read().shape_closed == 1u, "Closed is lit while the path closes");
    cli_check((pressed(work, frame, R2D_SKELETONVIEW_PROPERTIES + 2u) == (int)WORK_EDITED) &&
                  view_holds(key, "attachment root.line.line path closed true constantSpeed false\n") &&
                  view_holds(key, "vertices 4 3 6 3 8 3\nlengths 12 24\nend\n"),
              "Constant Speed under the tree turns the constant speed of the path off, and the path takes its lengths");
    cli_check((key_typed(work, frame, "Escape") == (int)WORK_CURSOR) && (shown_read().shape_slot == REDDO2D_NONE) &&
                  (shown_read().vertex_picks[0] == 0ULL),
              "Escape ends the selection of the path");
    // the rows of the tree: root, body, square, line, and then the path
    cli_check((pressed(work, frame, R2D_SKELETONVIEW_ROWS + 4u) == (int)WORK_CURSOR) &&
                  (shown_read().shape_slot == 1u) && (shown_read().shape_type == REDDO2D_ATTACHMENT_PATH),
              "a press on the row of the path in the tree selects the path, and its properties show");
    EMBED_CALL(r2d_skeleton_editor.closed, R2dSkeletonEditorCfg, .key = key);
}

// The tools of the toolbar on the whole `boundingbox` of the rope, from a press in empty space. A press with no drag
// deselects its vertices alone
static void vertices_tooled_checked(Work *work, const WindowFrame *frame)
{
    file_written("skel/rope_tool.skeleton", s_rope);
    char key_text[NAME_MAX_LEN];
    const char *const key = view_opened("skel/rope_tool.skeleton", key_text);
    (void)EMBED_CALL(r2d_skeleton_editor.opened, R2dSkeletonEditorCfg, .key = key);
    baked("skel/rope_tool.skeleton", s_rope, 1ULL);
    (void)editor_stepped(key, "skel/rope_tool.skeleton");
    (void)pressed(work, frame, R2D_SKELETONVIEW_MODE);
    // the rows of the tree: root, body, square, line, the path, hit, and then the `boundingbox`
    (void)pressed(work, frame, R2D_SKELETONVIEW_ROWS + 6u);
    (void)pressed(work, frame, R2D_SKELETONVIEW_WORD + REDDO2D_TOOL_TRANSLATE);
    (void)arm_pressed(work, frame, -4.0f, 7.0f, 0u);
    cli_check((arm_moved(work, frame, -4.0f, 8.0f) == WORK_EDITED) &&
                  view_holds(key, "vertices -7 -6 7 -6 7 -4 -7 -4\n"),
              "Translate moves the whole box from a drag in empty space");
    arm_undone(work, frame, key);
    cli_check(view_holds(key, s_rope), "one undo takes back the move of the box");
    (void)arm_pressed(work, frame, 7.0f, -7.0f, 0u);
    EMBED_CALL(window_work.released, WorkCfg, .work = work, .frame = frame);
    const unsigned long long picked = shown_read().vertex_picks[0];
    (void)arm_pressed(work, frame, -4.0f, 7.0f, 0u);
    EMBED_CALL(window_work.released, WorkCfg, .work = work, .frame = frame);
    cli_check((picked == 2ULL) && (shown_read().vertex_picks[0] == 0ULL) && (shown_read().shape_slot == 2u) &&
                  view_holds(key, s_rope),
              "a press in empty space deselects the vertices and keeps the box");
    (void)pressed(work, frame, R2D_SKELETONVIEW_WORD + REDDO2D_TOOL_ROTATE);
    EMBED_CALL(r2d_skeleton_editor.closed, R2dSkeletonEditorCfg, .key = key);
}

// a press in the viewport at the place x, y of the pose, the press `clicks` of a row
static unsigned int arm_clicked(Work *work, const WindowFrame *frame, float x, float y, unsigned int clicks)
{
    const Rect box = arm_box(frame);
    // the answer of a press is a small count
    return (unsigned int)EMBED_CALL(window_work.press, WorkCfg, .work = work, .frame = frame,
                                    .index = R2D_SKELETONVIEW_VIEWPORT, .x = arm_pixel(box, x), .y = arm_row(box, y),
                                    .clicks = clicks);
}

// Edit Path of Spine on the open rope. Edit Path under the tree turns it on with the Create tool. A press on the curve
// puts a knot there and drags it, and one undo takes back both. A double press deletes a knot. A right press changes
// the tool to Delete, and a path keeps two knots. A press in empty space begins a box of the vertices, and Escape
// turns Edit Path off
static void edit_path_checked(Work *work, const WindowFrame *frame)
{
    file_written("skel/rope_edit.skeleton", s_rope);
    char key_text[NAME_MAX_LEN];
    const char *const key = view_opened("skel/rope_edit.skeleton", key_text);
    (void)EMBED_CALL(r2d_skeleton_editor.opened, R2dSkeletonEditorCfg, .key = key);
    baked("skel/rope_edit.skeleton", s_rope, 1ULL);
    (void)editor_stepped(key, "skel/rope_edit.skeleton");
    (void)pressed(work, frame, R2D_SKELETONVIEW_MODE);
    // the rows of the tree: root, body, square, line, and then the path
    (void)pressed(work, frame, R2D_SKELETONVIEW_ROWS + 4u);
    cli_check((pressed(work, frame, R2D_SKELETONVIEW_PROPERTIES) == (int)WORK_TAKEN) &&
                  (shown_read().path_editing == 1u) && (shown_read().path_tool == R2D_SKELETON_PATH_CREATE),
              "Edit Path under the tree turns Edit Path on with the Create tool");
    const char *const straight = "vertices -8 3 -6 3 -4 3\nvertices 4 3 6 3 8 3\nend\n";
    cli_check((arm_clicked(work, frame, 0.0f, 3.0f, 1u) == WORK_EDITED) &&
                  view_holds(key, "vertices -8 3 -6 3 -5 3\nvertices -2.5 3 0 3 2.5 3\nvertices 5 3 6 3 8 3\n") &&
                  (shown_read().vertex_picks[0] == 16ULL),
              "with Create, a press on the curve puts a knot there and selects it");
    cli_check((arm_moved(work, frame, 0.0f, 5.0f) == WORK_EDITED) && view_holds(key, "vertices -2.5 5 0 5 2.5 5\n"),
              "the new knot follows the pointer with its handles");
    arm_undone(work, frame, key);
    cli_check(view_holds(key, straight), "one undo takes back the new knot and its move");
    (void)arm_clicked(work, frame, 0.0f, 3.0f, 1u);
    EMBED_CALL(window_work.released, WorkCfg, .work = work, .frame = frame);
    (void)arm_clicked(work, frame, 0.0f, 3.0f, 1u);
    EMBED_CALL(window_work.released, WorkCfg, .work = work, .frame = frame);
    // the knots at the ends keep the handles that the split of their curve gave them
    const char *const split = "vertices -8 3 -6 3 -5 3\nvertices 5 3 6 3 8 3\nend\n";
    cli_check((arm_clicked(work, frame, 0.0f, 3.0f, 2u) == WORK_EDITED) && view_holds(key, split),
              "a double press on a knot deletes it with its handles");
    EMBED_CALL(window_work.released, WorkCfg, .work = work, .frame = frame);
    const Rect box = arm_box(frame);
    (void)EMBED_CALL(window_work.right_press, WorkCfg, .work = work, .frame = frame, .index = R2D_SKELETONVIEW_VIEWPORT,
                     .x = arm_pixel(box, 0.0f), .y = arm_row(box, 0.0f));
    EMBED_CALL(window_work.released, WorkCfg, .work = work, .frame = frame);
    cli_check(shown_read().path_tool == R2D_SKELETON_PATH_DELETE, "a right press in the viewport picks Delete");
    cli_check((arm_clicked(work, frame, 6.0f, 3.0f, 1u) == WORK_TAKEN) && view_holds(key, split),
              "with Delete, a path keeps two knots");
    EMBED_CALL(window_work.released, WorkCfg, .work = work, .frame = frame);
    (void)arm_clicked(work, frame, 0.0f, -6.0f, 1u);
    (void)arm_moved(work, frame, 7.0f, 4.0f);
    EMBED_CALL(window_work.released, WorkCfg, .work = work, .frame = frame);
    cli_check(shown_read().vertex_picks[0] == 24ULL, "a box in empty space selects the vertices of the path in it");
    cli_check((pressed(work, frame, R2D_SKELETONVIEW_PATH_TOOLS) == (int)WORK_TAKEN) &&
                  (shown_read().path_tool == R2D_SKELETON_PATH_NEW) && (shown_read().shape_count == 0u) &&
                  view_holds(key, split),
              "New deletes the vertices on show, and the text keeps them until the second knot");
    cli_check((arm_clicked(work, frame, -6.0f, 0.0f, 1u) == WORK_TAKEN) && (shown_read().shape_count == 3u) &&
                  view_holds(key, split),
              "the first knot of New stays in the editor");
    EMBED_CALL(window_work.released, WorkCfg, .work = work, .frame = frame);
    cli_check((arm_clicked(work, frame, 6.0f, 0.0f, 1u) == WORK_EDITED) &&
                  view_holds(key, "path closed false\nvertices -6 0 -6 0 -6 0\nvertices 6 0 6 0 6 0\nend\n"),
              "the second knot of New writes the open path");
    cli_check((arm_moved(work, frame, 8.0f, 2.0f) == WORK_EDITED) && view_holds(key, "vertices 4 -2 6 0 8 2\n"),
              "a drag from the new knot pulls its handles to each side of it");
    EMBED_CALL(window_work.released, WorkCfg, .work = work, .frame = frame);
    cli_check((arm_clicked(work, frame, -6.0f, 0.0f, 1u) == WORK_EDITED) &&
                  view_holds(key, "path closed true\nvertices -6 0 -6 0 -6 0\n") &&
                  (shown_read().path_tool == R2D_SKELETON_PATH_CREATE),
              "a press of New on the first knot closes the path, and Create is the tool again");
    EMBED_CALL(window_work.released, WorkCfg, .work = work, .frame = frame);
    cli_check((pressed(work, frame, R2D_SKELETONVIEW_PATH_TOOLS + 1u) == (int)WORK_TAKEN) &&
                  (shown_read().path_tool == R2D_SKELETON_PATH_CREATE),
              "a press on Create at the top of the viewport picks it");
    cli_check((key_typed(work, frame, "Escape") == (int)WORK_TAKEN) && (shown_read().path_editing == 0u) &&
                  (shown_read().shape_slot == 1u),
              "Escape turns Edit Path off and keeps the selection");
    EMBED_CALL(r2d_skeleton_editor.closed, R2dSkeletonEditorCfg, .key = key);
}

// a path of two knots and a `boundingbox`, each with a deform key
static const char s_braid[] = "skeleton braid\n"
                              "x -8\n"
                              "y -8\n"
                              "size 16 16\n"
                              "fps 2\n"
                              "bone root length 4\n"
                              "slot root.line attachment line\n"
                              "slot root.hit attachment hit\n"
                              "skin default\n"
                              "attachment root.line.line path\n"
                              "vertices -8 3 -6 3 -4 3\n"
                              "vertices 4 3 6 3 8 3\n"
                              "end\n"
                              "attachment root.hit.hit boundingbox color 00ff00ff\n"
                              "vertices -7 -7 7 -7 7 -5 -7 -5\n"
                              "end\n"
                              "end\n"
                              "animation wave\n"
                              "time 0\n"
                              "root.line.deform(line offset 7)\n"
                              "vertices 2 0 2 0 2\n"
                              "root.hit.deform(hit offset 4)\n"
                              "vertices 1 1\n"
                              "end\n";

// The deform keys of a path and of a `boundingbox` through their edits, as Spine keeps them. A vertex keeps its offsets
// where Create and Delete change its place in the list, and a new vertex has none. New makes all the vertices new, and
// the keys go. One undo takes back the vertices and the keys
static void follow_checked(Work *work, const WindowFrame *frame)
{
    file_written("skel/braid.skeleton", s_braid);
    char key_text[NAME_MAX_LEN];
    const char *const key = view_opened("skel/braid.skeleton", key_text);
    (void)EMBED_CALL(r2d_skeleton_editor.opened, R2dSkeletonEditorCfg, .key = key);
    baked("skel/braid.skeleton", s_braid, 1ULL);
    (void)editor_stepped(key, "skel/braid.skeleton");
    (void)pressed(work, frame, R2D_SKELETONVIEW_MODE);
    // the rows of the tree: root, line, the path, hit, and then the `boundingbox`
    (void)pressed(work, frame, R2D_SKELETONVIEW_ROWS + 2u);
    (void)pressed(work, frame, R2D_SKELETONVIEW_PROPERTIES);
    cli_check((arm_clicked(work, frame, 0.0f, 3.0f, 1u) == WORK_EDITED) &&
                  view_holds(key, "vertices -2.5 3 0 3 2.5 3\n") &&
                  view_holds(key, "root.line.deform(line offset 13)\nvertices 2 0 2 0 2\n") &&
                  view_holds(key, "root.hit.deform(hit offset 4)\nvertices 1 1\n"),
              "a new knot moves the offsets of the knot after it in the deform key of the path alone");
    cli_check((arm_moved(work, frame, 0.0f, 5.0f) == WORK_EDITED) && view_holds(key, "vertices -2.5 5 0 5 2.5 5\n") &&
                  view_holds(key, "root.line.deform(line offset 13)\nvertices 2 0 2 0 2\n"),
              "the drag of the new knot keeps the offsets");
    EMBED_CALL(window_work.released, WorkCfg, .work = work, .frame = frame);
    cli_check((arm_clicked(work, frame, 0.0f, 5.0f, 2u) == WORK_EDITED) &&
                  view_holds(key, "root.line.deform(line offset 7)\nvertices 2 0 2 0 2\n"),
              "a deleted knot takes its places out of the deform key");
    EMBED_CALL(window_work.released, WorkCfg, .work = work, .frame = frame);
    arm_undone(work, frame, key);
    arm_undone(work, frame, key);
    cli_check(view_holds(key, s_braid), "one undo for each edit takes back the vertices and the offsets");
    (void)pressed(work, frame, R2D_SKELETONVIEW_PATH_TOOLS);
    (void)arm_clicked(work, frame, -6.0f, 0.0f, 1u);
    EMBED_CALL(window_work.released, WorkCfg, .work = work, .frame = frame);
    const int kept = view_holds(key, s_braid);
    (void)arm_clicked(work, frame, 6.0f, 0.0f, 1u);
    (void)arm_moved(work, frame, 8.0f, 2.0f);
    EMBED_CALL(window_work.released, WorkCfg, .work = work, .frame = frame);
    cli_check(kept && view_holds(key, "path closed false\nvertices -6 0 -6 0 -6 0\nvertices 4 -2 6 0 8 2\nend\n") &&
                  !view_holds(key, "root.line.deform") && view_holds(key, "root.hit.deform(hit offset 4)\n"),
              "the second knot of New takes the deform keys of the path away, and the drag of its handles goes on");
    arm_undone(work, frame, key);
    cli_check(view_holds(key, s_braid), "one undo takes back New with the deform keys");
    (void)key_typed(work, frame, "Escape");
    (void)pressed(work, frame, R2D_SKELETONVIEW_ROWS + 4u);
    (void)pressed(work, frame, R2D_SKELETONVIEW_PROPERTIES);
    cli_check((arm_clicked(work, frame, 0.0f, -7.0f, 1u) == WORK_EDITED) &&
                  view_holds(key, "vertices -7 -7 0 -7 7 -7 7 -5") &&
                  view_holds(key, "root.hit.deform(hit offset 6)\nvertices 1 1\n") &&
                  view_holds(key, "root.line.deform(line offset 7)\n"),
              "a new vertex of the box moves the offsets of the vertices after it");
    EMBED_CALL(window_work.released, WorkCfg, .work = work, .frame = frame);
    (void)arm_clicked(work, frame, 7.0f, -5.0f, 2u);
    EMBED_CALL(window_work.released, WorkCfg, .work = work, .frame = frame);
    cli_check(!view_holds(key, "root.hit.deform(hit offset"), "the offsets of a deleted vertex go with it");
    arm_undone(work, frame, key);
    arm_undone(work, frame, key);
    cli_check(view_holds(key, s_braid), "the undos take back the edits of the box");
    (void)pressed(work, frame, R2D_SKELETONVIEW_MODE);
    EMBED_CALL(r2d_skeleton_editor.closed, R2dSkeletonEditorCfg, .key = key);
}

// `Edit Bounding Box` of Spine on the `boundingbox` of the rope. Create puts a vertex on an edge, and a double press
// deletes it. New takes a vertex for each press, writes from the third, and a press on the first ends it
static void edit_box_checked(Work *work, const WindowFrame *frame)
{
    file_written("skel/rope_box.skeleton", s_rope);
    char key_text[NAME_MAX_LEN];
    const char *const key = view_opened("skel/rope_box.skeleton", key_text);
    (void)EMBED_CALL(r2d_skeleton_editor.opened, R2dSkeletonEditorCfg, .key = key);
    baked("skel/rope_box.skeleton", s_rope, 1ULL);
    (void)editor_stepped(key, "skel/rope_box.skeleton");
    (void)pressed(work, frame, R2D_SKELETONVIEW_MODE);
    // the rows of the tree: root, body, square, line, the path, hit, and then the `boundingbox`
    (void)pressed(work, frame, R2D_SKELETONVIEW_ROWS + 6u);
    const R2dSkeletonEditorShown picked = shown_read();
    cli_check((picked.properties == R2D_SKELETON_PROPERTIES_BOUNDINGBOX) &&
                  (pressed(work, frame, R2D_SKELETONVIEW_PROPERTIES) == (int)WORK_TAKEN) &&
                  (shown_read().path_editing == 1u) && (shown_read().path_tool == R2D_SKELETON_PATH_CREATE),
              "Edit Bounding Box under the tree turns its edit on with the Create tool");
    cli_check((arm_clicked(work, frame, 0.0f, -7.0f, 1u) == WORK_EDITED) && (shown_read().vertex_picks[0] == 2ULL) &&
                  (arm_moved(work, frame, 0.0f, -8.0f) == WORK_EDITED) &&
                  view_holds(key, "vertices -7 -7 0 -8 7 -7 7 -5"),
              "with Create, a press on an edge puts a vertex there, and it follows the pointer");
    EMBED_CALL(window_work.released, WorkCfg, .work = work, .frame = frame);
    cli_check((arm_clicked(work, frame, 0.0f, -8.0f, 2u) == WORK_EDITED) &&
                  view_holds(key, "vertices -7 -7 7 -7 7 -5 -7 -5\nend\n"),
              "a double press on a vertex deletes it alone");
    EMBED_CALL(window_work.released, WorkCfg, .work = work, .frame = frame);
    (void)pressed(work, frame, R2D_SKELETONVIEW_PATH_TOOLS);
    static const float s_places[4][2] = {{-6.0f, 0.0f}, {0.0f, 6.0f}, {6.0f, 6.0f}, {6.0f, 0.0f}};
    unsigned int answers[4];
    for (unsigned int at = 0u; at < 4u; at += 1u)
    {
        answers[at] = arm_clicked(work, frame, s_places[at][0], s_places[at][1], 1u);
        EMBED_CALL(window_work.released, WorkCfg, .work = work, .frame = frame);
        if (at == 1u)
        {
            cli_check((arm_clicked(work, frame, 0.0f, 6.0f, 2u) == WORK_TAKEN) && (shown_read().shape_count == 1u) &&
                          view_holds(key, "vertices -7 -7 7 -7 7 -5 -7 -5\n"),
                      "with New, a double press deletes a vertex, and the text waits for three");
            EMBED_CALL(window_work.released, WorkCfg, .work = work, .frame = frame);
        }
    }
    cli_check((answers[0] == WORK_TAKEN) && (answers[2] == WORK_TAKEN) && (answers[3] == WORK_EDITED) &&
                  view_holds(key, "boundingbox color 00ff00ff\nvertices -6 0 6 6 6 0\nend\n"),
              "with New, the third vertex writes the polygon");
    (void)arm_clicked(work, frame, 6.0f, 6.0f, 1u);
    cli_check((arm_moved(work, frame, 6.0f, 4.0f) == WORK_EDITED) && view_holds(key, "vertices -6 0 6 4 6 0\nend\n"),
              "with New, a drag of a vertex moves it");
    EMBED_CALL(window_work.released, WorkCfg, .work = work, .frame = frame);
    (void)arm_clicked(work, frame, -6.0f, 0.0f, 1u);
    EMBED_CALL(window_work.released, WorkCfg, .work = work, .frame = frame);
    cli_check((shown_read().path_tool == R2D_SKELETON_PATH_CREATE) && view_holds(key, "vertices -6 0 6 4 6 0\nend\n"),
              "a press of New on the first vertex ends New");
    (void)pressed(work, frame, R2D_SKELETONVIEW_PATH_TOOLS);
    (void)pressed(work, frame, R2D_SKELETONVIEW_PATH_TOOLS);
    cli_check((shown_read().path_tool == R2D_SKELETON_PATH_CREATE) && view_holds(key, "vertices -6 0 6 4 6 0\nend\n"),
              "a second press on New ends New");
    EMBED_CALL(r2d_skeleton_editor.closed, R2dSkeletonEditorCfg, .key = key);
}

// `New Bounding Box` of Spine on the bone root of the rope, and then on the `slot` of the square
static void new_box_checked(Work *work, const WindowFrame *frame)
{
    file_written("skel/rope_new.skeleton", s_rope);
    char key_text[NAME_MAX_LEN];
    const char *const key = view_opened("skel/rope_new.skeleton", key_text);
    (void)EMBED_CALL(r2d_skeleton_editor.opened, R2dSkeletonEditorCfg, .key = key);
    baked("skel/rope_new.skeleton", s_rope, 1ULL);
    (void)editor_stepped(key, "skel/rope_new.skeleton");
    (void)pressed(work, frame, R2D_SKELETONVIEW_MODE);
    (void)pressed(work, frame, R2D_SKELETONVIEW_ROWS);
    const char *const made = "slot root.hit attachment hit\n"
                             "slot root.boundingbox attachment boundingbox\n"
                             "skin default\n"
                             "attachment root.boundingbox.boundingbox boundingbox\n"
                             "attachment root.body.square region\n";
    cli_check((shown_read().properties == R2D_SKELETON_PROPERTIES_BONE) &&
                  (pressed(work, frame, R2D_SKELETONVIEW_PROPERTIES) == (int)WORK_EDITED) && view_holds(key, made),
              "New Bounding Box on a bone puts a new slot and its empty box into the text");
    cli_check((shown_read().path_editing == 1u) && (shown_read().path_tool == R2D_SKELETON_PATH_NEW) &&
                  (shown_read().shape_slot == 3u) && (shown_read().properties == R2D_SKELETON_PROPERTIES_BOUNDINGBOX),
              "the new box is the selection, and New is the tool");
    static const float s_places[3][2] = {{-6.0f, 0.0f}, {6.0f, 6.0f}, {6.0f, 0.0f}};
    for (unsigned int at = 0u; at < 3u; at += 1u)
    {
        (void)arm_clicked(work, frame, s_places[at][0], s_places[at][1], 1u);
        EMBED_CALL(window_work.released, WorkCfg, .work = work, .frame = frame);
    }
    cli_check(view_holds(key, "attachment root.boundingbox.boundingbox boundingbox\nvertices -6 0 6 6 6 0\nend\n"
                              "attachment root.body.square region\n"),
              "the third press gives the empty box its vertices and its end");
    arm_undone(work, frame, key);
    arm_undone(work, frame, key);
    cli_check(view_holds(key, s_rope), "one undo takes back New Bounding Box");
    (void)pressed(work, frame, R2D_SKELETONVIEW_ROWS + 1u);
    cli_check((shown_read().properties == R2D_SKELETON_PROPERTIES_SLOT) && (shown_read().new_offered == 1u) &&
                  (pressed(work, frame, R2D_SKELETONVIEW_PROPERTIES + 1u) == (int)WORK_EDITED) &&
                  view_holds(key, "slot root.body attachment boundingbox\n") &&
                  view_holds(key, "skin default\nattachment root.body.boundingbox boundingbox\n"),
              "New Bounding Box on a slot shows the empty box in it");
    arm_undone(work, frame, key);
    cli_check(view_holds(key, s_rope), "one undo takes back the new box of the slot");
    static const char *const s_made[3] = {"attachment root.clipping.clipping clipping\n",
                                          "attachment root.path.path path\n", "attachment root.point.point point\n"};
    for (unsigned int at = 0u; at < 3u; at += 1u)
    {
        (void)pressed(work, frame, R2D_SKELETONVIEW_ROWS);
        cli_check((shown_read().properties == R2D_SKELETON_PROPERTIES_BONE) &&
                      (pressed(work, frame, R2D_SKELETONVIEW_PROPERTIES + 1u + at) == (int)WORK_EDITED) &&
                      view_holds(key, s_made[at]) && (shown_read().path_editing == ((at < 2u) ? 1u : 0u)),
                  "New Clipping, New Path and New Point put their attachments into the text");
        arm_undone(work, frame, key);
    }
    cli_check(view_holds(key, s_rope), "one undo takes back each of them");
    EMBED_CALL(r2d_skeleton_editor.closed, R2dSkeletonEditorCfg, .key = key);
}

// The rope with an animation of two keys of the root, a second apart
static const char s_rope_bend[] = "skeleton rope\n"
                                  "x -8\n"
                                  "y -8\n"
                                  "size 16 16\n"
                                  "fps 2\n"
                                  "bone root length 4\n"
                                  "slot root.line attachment line\n"
                                  "skin default\n"
                                  "attachment root.line.line path\n"
                                  "vertices -8 3 -6 3 -4 3\n"
                                  "vertices 4 3 6 3 8 3\n"
                                  "end\n"
                                  "end\n"
                                  "animation bend\n"
                                  "time 0\n"
                                  "root.rotate(deg 0)\n"
                                  "time 1\n"
                                  "root.rotate(deg 0)\n"
                                  "end\n";

// the pointer moved to the place `x`, `y` of the pose with no press, and whether the origin then has its circle
static int origin_circled_at(Work *work, const WindowFrame *frame, float x, float y)
{
    const Rect box = arm_box(frame);
    EMBED_CALL(window_work.pointed, WorkCfg, .work = work, .frame = frame, .x = arm_pixel(box, x),
               .y = arm_row(box, y));
    return shown_read().origin_circled;
}

// The crosshair of Rotate on the rope in the viewport. The pointer on it gives it a circle, and a press and a drag
// move it
static void origin_view_checked(Work *work, const WindowFrame *frame, const char *key)
{
    EMBED_CALL(r2d_skeleton_vertices.shaped, R2dSkeletonEditorCfg, .key = key, .line = shown_read().tree[2].line);
    const float *const origin = shown_read().origin;
    cli_check(origin != NULL, "the crosshair of Rotate stands on the selected path");
    if (origin == NULL)
    {
        return;
    }
    // the places of the frame count from its corner, and those of the check from the root
    const float x = origin[0] - 8.0f;
    const float y = origin[1] - 8.0f;
    cli_check(origin_circled_at(work, frame, x, y) && !origin_circled_at(work, frame, x + 2.0f, y),
              "the pointer on the crosshair gives it a circle");
    const unsigned int taken = arm_pressed(work, frame, x, y, 0u);
    const unsigned int moved = arm_moved(work, frame, x + 1.0f, y + 5.0f);
    EMBED_CALL(window_work.released, WorkCfg, .work = work, .frame = frame);
    cli_check((taken == WORK_TAKEN) && (moved != WORK_EDITED) && near(shown_read().origin[0], x + 9.0f) &&
                  near(shown_read().origin[1], y + 13.0f),
              "a press and a drag in the viewport move the crosshair, and the text stays");
}

// the places of the vertices of the outline of the `slot` `slot` on show, NULL where it shows none
static const float *outline_placed(unsigned int slot)
{
    const R2dSkeletonEditorShown shown = shown_read();
    const float *placed = NULL;
    for (unsigned int at = 0u; at < shown.outline_count; at += 1u)
    {
        const int own = (shown.outlines[at].slot == slot) && (shown.outlines[at].attachment != REDDO2D_NONE);
        placed = own ? &shown.outline_places[2u * shown.outlines[at].first] : placed;
    }
    return placed;
}

// The deform of Spine on the rope in animate mode. The row of the path in the tree has a key button, and a press on it
// keys the path as the frame shows it. A drag of a knot shows the new path with no key, and the button turns orange.
// K keys it at the frame on show. With Auto Key, each move of the drag keys it, and one undo takes back the drag
static void deform_checked(Work *work, const WindowFrame *frame)
{
    file_written("skel/rope_bend.skeleton", s_rope_bend);
    char key_text[NAME_MAX_LEN];
    const char *const key = view_opened("skel/rope_bend.skeleton", key_text);
    (void)EMBED_CALL(r2d_skeleton_editor.opened, R2dSkeletonEditorCfg, .key = key);
    baked("skel/rope_bend.skeleton", s_rope_bend, 1ULL);
    (void)editor_stepped(key, "skel/rope_bend.skeleton");
    origin_view_checked(work, frame, key);
    (void)pressed(work, frame, R2D_SKELETONVIEW_MODE + 1u);
    // the rows of the tree: root, the slot line, and then the path
    const unsigned int button = R2D_SKELETONVIEW_ROW_BUTTONS + 2u;
    cli_check((shown_read().tree[2].key_state == R2D_SKELETON_EDITOR_KEY_NONE) &&
                  (shown_read().tree[1].key_state == R2D_SKELETON_EDITOR_KEY_NONE) &&
                  (shown_read().tree[0].key_state == R2D_SKELETON_EDITOR_KEY_OFF),
              "in animate mode, the rows of the path and of its slot in the tree have a key button with no key");
    int button_x = 0;
    int button_y = 0;
    cli_check(part_found(work, frame, button, &button_x, &button_y),
              "the key button stands at the right of the row of the path");
    cli_check((pressed(work, frame, button) == (int)WORK_EDITED) &&
                  view_holds(key, "root.rotate(deg 0)\nroot.line.deform(line)\ntime 1\n"),
              "a press on the key button keys the path as the frame shows it");
    (void)editor_stepped(key, "skel/rope_bend.skeleton");
    cli_check(shown_read().tree[2].key_state == R2D_SKELETON_EDITOR_KEY_KEYED,
              "the key button shows the key at the frame on show");
    arm_undone(work, frame, key);
    cli_check(!view_holds(key, ".deform(") && (shown_read().tree[2].key_state == R2D_SKELETON_EDITOR_KEY_NONE),
              "an undo takes back the key of the button");
    (void)arm_pressed(work, frame, 6.0f, 3.0f, 0u);
    const unsigned int moved = arm_moved(work, frame, 6.0f, 5.0f);
    const R2dSkeletonEditorShown held = shown_read();
    const float *const bent = outline_placed(held.shape_slot);
    cli_check((moved == WORK_EDITED) && (bent != NULL) && near(bent[9] - bent[1], 2.0f) &&
                  near(bent[7] - bent[1], 2.0f) && !view_holds(key, ".deform("),
              "in animate mode, a drag of a knot of the path shows the deform with no key");
    cli_check(held.tree[2].key_state == R2D_SKELETON_EDITOR_KEY_CHANGED,
              "the key button of the path shows the change with no key");
    EMBED_CALL(window_work.released, WorkCfg, .work = work, .frame = frame);
    (void)k_typed(work, frame);
    cli_check(view_holds(key, "root.rotate(deg 0)\nroot.line.deform(line offset 7)\nvertices 2 0 2 0 2\ntime 1\n"),
              "K keys the deform of the path at the frame on show");
    arm_undone(work, frame, key);
    baked("skel/rope_bend.skeleton", s_rope_bend, 2ULL);
    (void)editor_stepped(key, "skel/rope_bend.skeleton");
    const float *const straight = outline_placed(held.shape_slot);
    cli_check(!view_holds(key, ".deform(") && (straight != NULL) && near(straight[9] - straight[1], 0.0f),
              "an undo takes back the key, and the bake shows the path again");
    (void)pressed(work, frame, R2D_SKELETONVIEW_AUTO);
    (void)arm_pressed(work, frame, 6.0f, 3.0f, 0u);
    cli_check((arm_moved(work, frame, 6.0f, 4.0f) == WORK_EDITED) &&
                  view_holds(key, "root.line.deform(line offset 7)\nvertices 1 0 1 0 1\n"),
              "with Auto Key, a move of the drag keys the deform");
    cli_check((arm_moved(work, frame, 6.0f, 6.0f) == WORK_EDITED) &&
                  view_holds(key, "root.line.deform(line offset 7)\nvertices 3 0 3 0 3\n"),
              "the next move keys the deform again in place of the key before it");
    arm_undone(work, frame, key);
    cli_check(!view_holds(key, ".deform("), "one undo takes back the keys of the drag");
    (void)pressed(work, frame, R2D_SKELETONVIEW_AUTO);
    (void)pressed(work, frame, R2D_SKELETONVIEW_MODE);
    EMBED_CALL(r2d_skeleton_editor.closed, R2dSkeletonEditorCfg, .key = key);
}

// A skeleton with a skin bone. Its `slot` finds its `boundingbox` in the skin crown alone
static const char s_crown[] = "skeleton crown\n"
                              "x -8\n"
                              "y -8\n"
                              "size 16 16\n"
                              "bone root length 4\n"
                              "bone root.hat y 4 skin true\n"
                              "slot root.body attachment square\n"
                              "slot root.hat.cap attachment cap\n"
                              "skin default\n"
                              "attachment root.body.square region\n"
                              "rect -4 -4 8 8 color ff0000ff\n"
                              "end\n"
                              "end\n"
                              "skin crown bones root.hat\n"
                              "attachment root.hat.cap.cap boundingbox\n"
                              "vertices -2 -2 2 -2 2 2 -2 2\n"
                              "end\n"
                              "end\n";

// the row of the tree of the kind `kind` whose name is `name`, or the count of the rows where none is
static unsigned int tree_row_found(unsigned int kind, const char *name)
{
    const R2dSkeletonEditorShown shown = shown_read();
    unsigned int found = shown.rows;
    for (unsigned int at = shown.rows; at > 0u; at -= 1u)
    {
        const int same = (shown.tree[at - 1u].kind == kind) &&
                         EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = shown.tree[at - 1u].name, .other = name,
                                    .cap = REDDO2D_CHAIN_BYTES);
        found = same ? (at - 1u) : found;
    }
    return found;
}

// 1 where the outline of the `slot` cap shows its `boundingbox`
static int cap_shown(void)
{
    const R2dSkeletonEditorShown shown = shown_read();
    int found = 0;
    for (unsigned int at = 0u; at < shown.outline_count; at += 1u)
    {
        const int own = (shown.outlines[at].attachment != REDDO2D_NONE) &&
                        (shown.outlines[at].type == REDDO2D_ATTACHMENT_BOUNDINGBOX);
        found = found || own;
    }
    return found;
}

// The active skin of Spine. The skin default has no visibility dot, and each other skin has one. A press on the dot of
// crown makes it active: its skin bone shows its `slot`, and the outline of its `boundingbox` shows. A second press
// leaves no skin active
static void skin_checked(Work *work, const WindowFrame *frame)
{
    file_written("skel/crown.skeleton", s_crown);
    char key_text[NAME_MAX_LEN];
    const char *const key = view_opened("skel/crown.skeleton", key_text);
    (void)EMBED_CALL(r2d_skeleton_editor.opened, R2dSkeletonEditorCfg, .key = key);
    baked("skel/crown.skeleton", s_crown, 1ULL);
    (void)editor_stepped(key, "skel/crown.skeleton");
    const unsigned int plain = tree_row_found(REDDO2D_TREE_SKIN, "default");
    const unsigned int crown = tree_row_found(REDDO2D_TREE_SKIN, "crown");
    cli_check((crown < shown_read().rows) && (shown_read().tree[plain].dot == R2D_SKELETON_TREE_DOT_NONE) &&
                  (shown_read().tree[crown].dot == R2D_SKELETON_TREE_DOT_OFF) && !cap_shown(),
              "the skin default has no visibility dot, and the dot of crown is off");
    int dot_x = 0;
    int dot_y = 0;
    cli_check(part_found(work, frame, R2D_SKELETONVIEW_ROW_BUTTONS + crown, &dot_x, &dot_y),
              "the visibility dot stands at the right of the row of the skin");
    const unsigned int placeholder = tree_row_found(REDDO2D_TREE_PLACEHOLDER, "cap");
    cli_check((placeholder < shown_read().rows) &&
                  (tree_row_found(REDDO2D_TREE_ATTACHMENT, "cap") == shown_read().rows),
              "the attachment of crown shows as a skin placeholder, with no attachment under it");
    cli_check((pressed(work, frame, R2D_SKELETONVIEW_ROW_BUTTONS + crown) == (int)WORK_TAKEN) &&
                  (shown_read().tree[crown + 1u].dot == R2D_SKELETON_TREE_DOT_ON) && cap_shown(),
              "a press on the dot makes crown active, and its skin bone shows the outline of its `boundingbox`");
    cli_check((tree_row_found(REDDO2D_TREE_ATTACHMENT, "cap") == (placeholder + 1u)) &&
                  (shown_read().tree[placeholder + 1u].depth == (shown_read().tree[placeholder].depth + 1u)),
              "the attachment of the active skin stands one deeper under its placeholder");
    cli_check((pressed(work, frame, R2D_SKELETONVIEW_ROW_BUTTONS + crown + 1u) == (int)WORK_TAKEN) &&
                  (shown_read().tree[crown].dot == R2D_SKELETON_TREE_DOT_OFF) && !cap_shown() &&
                  (tree_row_found(REDDO2D_TREE_ATTACHMENT, "cap") == shown_read().rows),
              "a second press leaves no skin active, and the placeholder has no attachment under it");
    const unsigned int skins = tree_row_found(REDDO2D_TREE_GROUP, "Skins");
    cli_check((shown_read().properties == R2D_SKELETON_PROPERTIES_NONE) &&
                  (pressed(work, frame, R2D_SKELETONVIEW_ROWS + skins) == (int)WORK_CURSOR) &&
                  (shown_read().properties == R2D_SKELETON_PROPERTIES_SKINS) && (shown_read().picked_row == skins),
              "a press on the group Skins picks it, and its properties show under the tree");
    int new_x = 0;
    int new_y = 0;
    cli_check(part_found(work, frame, R2D_SKELETONVIEW_PROPERTIES, &new_x, &new_y) &&
                  !part_found(work, frame, R2D_SKELETONVIEW_PROPERTIES + 1u, &new_x, &new_y),
              "New Skin stands alone under the tree");
    cli_check((pressed(work, frame, R2D_SKELETONVIEW_PROPERTIES) == (int)WORK_EDITED) &&
                  view_holds(key, "end\nend\nskin skin\nend\n"),
              "New Skin puts the block of the skin skin after the last skin, at the end of the text");
    cli_check((pressed(work, frame, R2D_SKELETONVIEW_ROWS + crown) == (int)WORK_CURSOR) &&
                  (shown_read().properties == R2D_SKELETON_PROPERTIES_SKIN) && (shown_read().picked_row == crown),
              "a press on a skin ends the pick of the group Skins and picks the skin");
    const unsigned int cap = tree_row_found(REDDO2D_TREE_SLOT, "cap");
    cli_check((pressed(work, frame, R2D_SKELETONVIEW_ROWS + cap) == (int)WORK_CURSOR) &&
                  (shown_read().properties == R2D_SKELETON_PROPERTIES_SLOT) && (shown_read().picked_row == cap),
              "a press on a `slot` picks it, and New Skin Placeholder shows under the tree");
    cli_check(
        (pressed(work, frame, R2D_SKELETONVIEW_PROPERTIES) == (int)WORK_EDITED) &&
            view_holds(key, "slot root.hat.cap attachment cap\nplaceholder root.hat.cap.placeholder\nskin default"),
        "New Skin Placeholder puts a `placeholder` statement after the statement of the `slot`");
    EMBED_CALL(r2d_skeleton_editor.closed, R2dSkeletonEditorCfg, .key = key);
}

// Add to Skin and Remove of Spine. With crown active, its skin bone stands under it. A press on the bone root picks
// it, and Add to Skin puts it in crown with `skin true`, as one step of undo. A skin bone shows the skin icon, and a
// press on it picks the bone under the skin. The mode stays on until a second press.
// Remove takes the bone under crown out, and its key `skin` goes with it
static void link_checked(Work *work, const WindowFrame *frame)
{
    file_written("skel/link.skeleton", s_crown);
    char key_text[NAME_MAX_LEN];
    const char *const key = view_opened("skel/link.skeleton", key_text);
    (void)EMBED_CALL(r2d_skeleton_editor.opened, R2dSkeletonEditorCfg, .key = key);
    baked("skel/link.skeleton", s_crown, 1ULL);
    (void)editor_stepped(key, "skel/link.skeleton");
    const unsigned int crown = tree_row_found(REDDO2D_TREE_SKIN, "crown");
    (void)pressed(work, frame, R2D_SKELETONVIEW_ROW_BUTTONS + crown);
    // the attachment of the active skin takes a row above the skin
    const unsigned int shifted = tree_row_found(REDDO2D_TREE_SKIN, "crown");
    const R2dSkeletonEditorShown active = shown_read();
    cli_check((active.tree[shifted + 1u].kind == REDDO2D_TREE_BONE) &&
                  EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = active.tree[shifted + 1u].name, .other = "hat",
                             .cap = REDDO2D_CHAIN_BYTES) &&
                  (active.tree[shifted + 1u].depth == (active.tree[shifted].depth + 1u)),
              "the skin bone of the active skin stands under it");
    const unsigned int hat = tree_row_found(REDDO2D_TREE_BONE, "hat");
    cli_check((active.tree[hat].dot == R2D_SKELETON_TREE_DOT_SKIN) &&
                  (active.tree[shifted + 1u].dot == R2D_SKELETON_TREE_DOT_NONE) &&
                  (active.tree[tree_row_found(REDDO2D_TREE_BONE, "root")].dot == R2D_SKELETON_TREE_DOT_NONE),
              "a bone with `skin true` shows the skin icon, and a bone under its skin and a bone of no skin show none");
    cli_check((pressed(work, frame, R2D_SKELETONVIEW_ROW_BUTTONS + hat) == (int)WORK_CURSOR) &&
                  (shown_read().picked_row == (shifted + 1u)) &&
                  (shown_read().properties == R2D_SKELETON_PROPERTIES_UNLINK),
              "a press on the skin icon picks the bone under the active skin");
    const unsigned int root = tree_row_found(REDDO2D_TREE_BONE, "root");
    cli_check((pressed(work, frame, R2D_SKELETONVIEW_ROWS + root) == (int)WORK_CURSOR) &&
                  (shown_read().properties == R2D_SKELETON_PROPERTIES_LINK),
              "a press on a bone shows Add to Skin while a skin is active");
    cli_check((pressed(work, frame, R2D_SKELETONVIEW_PROPERTIES) == (int)WORK_EDITED) &&
                  view_holds(key, "bone root length 4 skin true\n") &&
                  view_holds(key, "skin crown bones root.hat root\n") && (shown_read().skin_adding == 1u),
              "Add to Skin puts the bone in the active skin with `skin true`, and its mode stays on");
    cli_check((pressed(work, frame, R2D_SKELETONVIEW_PROPERTIES) == (int)WORK_TAKEN) &&
                  (shown_read().skin_adding == 0u),
              "a second press of Add to Skin ends its mode");
    EMBED_CALL(window_work.released, WorkCfg, .work = work, .frame = frame);
    const ViewInput undo = {.type = EDITOR_VIEW_KEY, .name = "undo"};
    view_input(key, &undo);
    (void)EMBED_CALL(r2d_skeleton_editor.step, R2dSkeletonEditorCfg, .key = key);
    cli_check(view_holds(key, "bone root length 4\n") && view_holds(key, "skin crown bones root.hat\n"),
              "one undo takes back both statements of Add to Skin");
    // the bone root goes from the middle of the frame 4 units across
    (void)pressed(work, frame, R2D_SKELETONVIEW_ROWS + tree_row_found(REDDO2D_TREE_GROUP, "Skins"));
    cli_check((arm_pressed(work, frame, 3.0f, 0.0f, 0u) == WORK_CURSOR) &&
                  (shown_read().properties == R2D_SKELETON_PROPERTIES_LINK),
              "a press on a bone in the viewport shows Add to Skin while a skin is active");
    EMBED_CALL(window_work.released, WorkCfg, .work = work, .frame = frame);
    (void)pressed(work, frame, R2D_SKELETONVIEW_PROPERTIES);
    EMBED_CALL(window_work.released, WorkCfg, .work = work, .frame = frame);
    view_input(key, &undo);
    (void)EMBED_CALL(r2d_skeleton_editor.step, R2dSkeletonEditorCfg, .key = key);
    cli_check((shown_read().skin_adding == 1u) && !view_holds(key, "skin crown bones root.hat root\n") &&
                  (arm_pressed(work, frame, 3.0f, 0.0f, 0u) == WORK_EDITED) &&
                  view_holds(key, "bone root length 4 skin true\n") &&
                  view_holds(key, "skin crown bones root.hat root\n"),
              "while the mode is on, a press on a bone in the viewport puts it in the active skin");
    EMBED_CALL(window_work.released, WorkCfg, .work = work, .frame = frame);
    view_input(key, &undo);
    (void)EMBED_CALL(r2d_skeleton_editor.step, R2dSkeletonEditorCfg, .key = key);
    cli_check((arm_pressed(work, frame, -7.0f, -7.0f, 0u) == WORK_TAKEN) &&
                  view_holds(key, "skin crown bones root.hat\n") && (shown_read().skin_adding == 1u),
              "while the mode is on, a press on no bone changes nothing");
    EMBED_CALL(window_work.released, WorkCfg, .work = work, .frame = frame);
    (void)key_typed(work, frame, "Escape");
    const unsigned int under = tree_row_found(REDDO2D_TREE_SKIN, "crown") + 1u;
    cli_check((pressed(work, frame, R2D_SKELETONVIEW_ROWS + under) == (int)WORK_CURSOR) &&
                  (shown_read().properties == R2D_SKELETON_PROPERTIES_UNLINK) && (shown_read().picked_row == under),
              "a press on the bone under the skin lights its row and shows Remove");
    (void)key_pressed(work, frame, R2D_SKELETONVIEW_TREE_BAR + 1u, 0, 0, 0u, 2u);
    (void)key_pressed(work, frame, R2D_SKELETONVIEW_TREE_BAR, 0, 0, 0u, 2u);
    EMBED_CALL(window_work.released, WorkCfg, .work = work, .frame = frame);
    cli_check((shown_read().tree[under - 1u].closed != 0u) &&
                  (shown_read().tree[tree_row_found(REDDO2D_TREE_GROUP, "Skins")].closed == 0u),
              "Expand of the whole tree leaves the skins as they are");
    EMBED_CALL(r2d_skeleton_fold.turned, R2dSkeletonEditorCfg, .at = under - 1u);
    cli_check((pressed(work, frame, R2D_SKELETONVIEW_PROPERTIES) == (int)WORK_EDITED) &&
                  view_holds(key, "bone root.hat y 4\n") && view_holds(key, "skin crown\n"),
              "Remove takes the bone out of the skin, and with no other skin its key `skin` goes too");
    EMBED_CALL(r2d_skeleton_editor.closed, R2dSkeletonEditorCfg, .key = key);
}

// the count of the rows of the tree of the kind `kind` named `name`
static unsigned int tree_rows_counted(unsigned int kind, const char *name)
{
    const R2dSkeletonEditorShown shown = shown_read();
    unsigned int count = 0u;
    for (unsigned int at = 0u; at < shown.rows; at += 1u)
    {
        const int same =
            (shown.tree[at].kind == kind) && EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = shown.tree[at].name,
                                                        .other = name, .cap = REDDO2D_CHAIN_BYTES);
        count += (unsigned int)(same != 0);
    }
    return count;
}

// The tree settings of Spine on a skeleton whose bone root.hat is a skin bone, with no active skin. At first, the
// viewport hides the bone that is not active, and the tree shows its row. The two skins stay open, each with a row of
// the bone. Hide skin bones and constraints hides the row under root alone. With Hide
// viewport skin bones off, each bone is active, and so the bone and its row show
static void skins_hidden_checked(Work *work, const WindowFrame *frame)
{
    const unsigned long long *bits = shown_read().bones_shown;
    cli_check(!shown_read().view_settings[R2D_SKELETON_SETTING_TREE_SKIN] &&
                  shown_read().view_settings[R2D_SKELETON_SETTING_VIEWPORT_SKIN] && ((bits[0] & 3ULL) == 1ULL) &&
                  (tree_rows_counted(REDDO2D_TREE_BONE, "hat") == 3u),
              "at first the viewport hides a skin bone that is not active, and the tree shows its row");
    EMBED_CALL(r2d_skeleton_sheet.setting_turned, R2dSkeletonEditorCfg, .at = R2D_SKELETON_SETTING_TREE_SKIN);
    cli_check(shown_read().view_settings[R2D_SKELETON_SETTING_TREE_SKIN] &&
                  (tree_rows_counted(REDDO2D_TREE_BONE, "hat") == 2u),
              "Hide skin bones and constraints hides the row of the bone that is not active");
    EMBED_CALL(window_work.released, WorkCfg, .work = work, .frame = frame);
    EMBED_CALL(r2d_skeleton_sheet.setting_turned, R2dSkeletonEditorCfg, .at = R2D_SKELETON_SETTING_VIEWPORT_SKIN);
    bits = shown_read().bones_shown;
    cli_check(!shown_read().view_settings[R2D_SKELETON_SETTING_VIEWPORT_SKIN] && ((bits[0] & 3ULL) == 3ULL) &&
                  (tree_rows_counted(REDDO2D_TREE_BONE, "hat") == 3u),
              "with Hide viewport skin bones off each bone is active, and the bone and its row show");
    EMBED_CALL(r2d_skeleton_sheet.setting_turned, R2dSkeletonEditorCfg, .at = R2D_SKELETON_SETTING_TREE_SKIN);
    EMBED_CALL(r2d_skeleton_sheet.setting_turned, R2dSkeletonEditorCfg, .at = R2D_SKELETON_SETTING_VIEWPORT_SKIN);
}

// A skin bone that two skins name. A press on its skin icon opens both skins and picks the bone under each of them, as
// Spine does. Remove then takes it out of both skins as one step of undo, and its key `skin` goes too
static void skins_every_checked(Work *work, const WindowFrame *frame)
{
    static const char s_helmed[] = "skeleton helmed\n"
                                   "size 16 16\n"
                                   "bone root length 4\n"
                                   "bone root.hat y 4 skin true\n"
                                   "skin crown bones root.hat\n"
                                   "end\n"
                                   "skin helm bones root.hat\n"
                                   "end\n";
    file_written("skel/helmed.skeleton", s_helmed);
    char key_text[NAME_MAX_LEN];
    const char *const key = view_opened("skel/helmed.skeleton", key_text);
    (void)EMBED_CALL(r2d_skeleton_editor.opened, R2dSkeletonEditorCfg, .key = key);
    baked("skel/helmed.skeleton", s_helmed, 1ULL);
    (void)editor_stepped(key, "skel/helmed.skeleton");
    const unsigned int hat = tree_row_found(REDDO2D_TREE_BONE, "hat");
    cli_check((pressed(work, frame, R2D_SKELETONVIEW_ROW_BUTTONS + hat) == (int)WORK_CURSOR),
              "a press on the skin icon of a bone that no active skin names takes the press");
    const R2dSkeletonEditorShown opened = shown_read();
    const unsigned int crown = tree_row_found(REDDO2D_TREE_SKIN, "crown");
    const unsigned int helm = tree_row_found(REDDO2D_TREE_SKIN, "helm");
    cli_check((helm == (crown + 2u)) && (opened.tree[crown + 1u].kind == REDDO2D_TREE_BONE) &&
                  (opened.tree[helm + 1u].kind == REDDO2D_TREE_BONE) && (opened.tree[crown + 1u].picked == 1u) &&
                  (opened.tree[helm + 1u].picked == 1u) && (opened.tree[hat].picked == 0u) &&
                  (opened.properties == R2D_SKELETON_PROPERTIES_UNLINK),
              "the skin icon opens each skin that names the bone and picks it under each, and Remove shows");
    cli_check((pressed(work, frame, R2D_SKELETONVIEW_PROPERTIES) == (int)WORK_EDITED) &&
                  view_holds(key, "skin crown\nend\nskin helm\nend\n") && view_holds(key, "bone root.hat y 4\n"),
              "Remove takes the bone out of each skin, and its key `skin` goes too");
    EMBED_CALL(window_work.released, WorkCfg, .work = work, .frame = frame);
    const ViewInput undo = {.type = EDITOR_VIEW_KEY, .name = "undo"};
    view_input(key, &undo);
    cli_check(view_holds(key, s_helmed), "one undo takes back each statement of Remove");
    skins_hidden_checked(work, frame);
    EMBED_CALL(r2d_skeleton_editor.closed, R2dSkeletonEditorCfg, .key = key);
}

// The keys of the skins. Crown has the skin bone hat and the path band, and helm has the path rim as crown has it. With
// no active skin, the Dopesheet and the Graph show the keys of root alone. A press on the dot of crown shows those of
// hat and of band too, and helm shows neither. Show all skin attachments shows the deform of band with no active skin,
// and the attachment of each skin under its placeholder
static void skins_keys_checked(Work *work, const WindowFrame *frame)
{
    static const char s_dressed[] = "skeleton dressed\n"
                                    "size 16 16\n"
                                    "fps 2\n"
                                    "bone root length 4\n"
                                    "bone root.hat y 4 skin true\n"
                                    "slot root.trim\n"
                                    "skin crown bones root.hat\n"
                                    "attachment root.trim.rim path\n"
                                    "vertices -8 3 -6 3 -4 3\n"
                                    "vertices 4 3 6 3 8 3\n"
                                    "end\n"
                                    "attachment root.trim.band path\n"
                                    "vertices -8 3 -6 3 -4 3\n"
                                    "vertices 4 3 6 3 8 3\n"
                                    "end\n"
                                    "end\n"
                                    "skin helm\n"
                                    "attachment root.trim.rim path\n"
                                    "vertices -8 3 -6 3 -4 3\n"
                                    "vertices 4 3 6 3 8 3\n"
                                    "end\n"
                                    "end\n"
                                    "animation sway\n"
                                    "time 0\n"
                                    "root.rotate(deg 0)\n"
                                    "root.hat.rotate(deg 0)\n"
                                    "root.trim.deform(band skin crown)\n"
                                    "end\n";
    file_written("skel/dressed.skeleton", s_dressed);
    char key_text[NAME_MAX_LEN];
    const char *const key = view_opened("skel/dressed.skeleton", key_text);
    (void)EMBED_CALL(r2d_skeleton_editor.opened, R2dSkeletonEditorCfg, .key = key);
    baked("skel/dressed.skeleton", s_dressed, 1ULL);
    (void)editor_stepped(key, "skel/dressed.skeleton");
    (void)pressed(work, frame, R2D_SKELETONVIEW_MODE + 1u);
    cli_check(shown_read().sheet_rows == 2u, "with no active skin, the Dopesheet shows the overview and root alone");
    const unsigned int crown = tree_row_found(REDDO2D_TREE_SKIN, "crown");
    cli_check((pressed(work, frame, R2D_SKELETONVIEW_ROW_BUTTONS + crown) == (int)WORK_TAKEN) &&
                  (shown_read().sheet_rows == 3u) && (shown_read().sheet[0].keys == 3u),
              "a press on the dot of crown shows the keys of its skin bone and the deform of its path at once");
    const unsigned int helm = tree_row_found(REDDO2D_TREE_SKIN, "helm");
    cli_check((pressed(work, frame, R2D_SKELETONVIEW_ROW_BUTTONS + helm) == (int)WORK_TAKEN) &&
                  (shown_read().sheet_rows == 2u),
              "a press on the dot of helm hides the keys of crown at once");
    const unsigned int dotted = tree_row_found(REDDO2D_TREE_SKIN, "helm");
    (void)pressed(work, frame, R2D_SKELETONVIEW_ROW_BUTTONS + dotted);
    cli_check(!shown_read().view_settings[R2D_SKELETON_SETTING_SKIN_ATTACHMENTS],
              "Show all skin attachments starts off");
    EMBED_CALL(r2d_skeleton_sheet.setting_turned, R2dSkeletonEditorCfg, .at = R2D_SKELETON_SETTING_SKIN_ATTACHMENTS);
    cli_check((shown_read().sheet_rows == 2u) && (shown_read().sheet[1].keys == 2u),
              "with Show all skin attachments on, the deform shows with no active skin");
    EMBED_CALL(window_work.released, WorkCfg, .work = work, .frame = frame);
    const unsigned int rim = tree_row_found(REDDO2D_TREE_PLACEHOLDER, "rim");
    const R2dSkeletonEditorShown every = shown_read();
    cli_check(
        (rim + 2u < every.rows) && (every.tree[rim + 1u].kind == REDDO2D_TREE_ATTACHMENT) &&
            (every.tree[rim + 2u].kind == REDDO2D_TREE_ATTACHMENT) &&
            EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = every.tree[rim + 1u].skin, .other = "crown",
                       .cap = REDDO2D_CHAIN_BYTES) &&
            EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = every.tree[rim + 2u].skin, .other = "helm",
                       .cap = REDDO2D_CHAIN_BYTES) &&
            (every.tree[rim].skin[0] == '\0') && (every.tree[rim + 1u].key_state == R2D_SKELETON_EDITOR_KEY_OFF),
        "the attachment of each skin stands under the placeholder with the name of its skin, and with no key button");
    EMBED_CALL(r2d_skeleton_sheet.setting_turned, R2dSkeletonEditorCfg, .at = R2D_SKELETON_SETTING_SKIN_ATTACHMENTS);
    EMBED_CALL(r2d_skeleton_sheet.setting_turned, R2dSkeletonEditorCfg, .at = R2D_SKELETON_SETTING_VIEWPORT_SKIN);
    cli_check(shown_read().sheet_rows == 3u,
              "with Hide viewport skin bones off, the keys of the skin bone show with no active skin");
    EMBED_CALL(r2d_skeleton_sheet.setting_turned, R2dSkeletonEditorCfg, .at = R2D_SKELETON_SETTING_VIEWPORT_SKIN);
    (void)pressed(work, frame, R2D_SKELETONVIEW_TAB + R2D_SKELETON_EDITOR_GRAPH);
    const unsigned int graph = shown_read().graph_rows;
    (void)pressed(work, frame, R2D_SKELETONVIEW_ROW_BUTTONS + tree_row_found(REDDO2D_TREE_SKIN, "crown"));
    const unsigned int graph_crown = shown_read().graph_rows;
    (void)pressed(work, frame, R2D_SKELETONVIEW_ROW_BUTTONS + tree_row_found(REDDO2D_TREE_SKIN, "helm"));
    cli_check((graph != 0u) && (graph_crown > graph) && (shown_read().graph_rows == graph),
              "the Graph shows the curves of the skin bone while crown is active, and not while helm is");
    (void)pressed(work, frame, R2D_SKELETONVIEW_TAB + R2D_SKELETON_EDITOR_DOPESHEET);
    (void)pressed(work, frame, R2D_SKELETONVIEW_MODE);
    EMBED_CALL(window_work.released, WorkCfg, .work = work, .frame = frame);
    EMBED_CALL(r2d_skeleton_editor.closed, R2dSkeletonEditorCfg, .key = key);
}

// The names under the placeholders. The placeholder head shows the skin icon before its name, the icon that the skin
// bone hat has at the right of its row. The mesh of the skin girl shows its own name girl/head. Hide skin names then
// leaves out the start girl/ while girl is active, and not with no active skin. The name of the skin itself stays whole
static void skin_names_checked(Raster *raster, Work *work, const WindowFrame *frame, const Palette *palette)
{
    static const char s_girl[] = "skeleton girl\n"
                                 "size 16 16\n"
                                 "bone root length 4\n"
                                 "bone root.hat y 4 skin true\n"
                                 "slot root.trim\n"
                                 "skin girl bones root.hat\n"
                                 "attachment root.trim.head mesh path girl/head\n"
                                 "uvs 0 0 1 0 0 1\n"
                                 "triangles 0 1 2\n"
                                 "vertices 0 0 4 0 0 4\n"
                                 "end\n"
                                 "end\n";
    file_written("skel/girl.skeleton", s_girl);
    char key_text[NAME_MAX_LEN];
    const char *const key = view_opened("skel/girl.skeleton", key_text);
    (void)EMBED_CALL(r2d_skeleton_editor.opened, R2dSkeletonEditorCfg, .key = key);
    baked("skel/girl.skeleton", s_girl, 1ULL);
    (void)editor_stepped(key, "skel/girl.skeleton");
    // the draw takes the icons, and the check draws over a clear raster
    EMBED_CALL(window_icons.init, IconsCfg, .shapes = r2d_icons, .shapes_count = R2D_ICONS_COUNT);
    memor.set(&(MemoriaCfg){
        .dst = raster->pixels, .val = 0, .bytes = (unsigned long long)raster->width * raster->height * sizeof(Color)});
    EMBED_CALL(window_work.draw, WorkCfg, .work_read = work, .frame = frame, .raster = raster, .palette = palette);
    const unsigned int head = tree_row_found(REDDO2D_TREE_PLACEHOLDER, "head");
    const unsigned int hat = tree_row_found(REDDO2D_TREE_BONE, "hat");
    const R2dSkeletonEditorShown first = shown_read();
    // a row of the tree is a few rows down, and its depth is small
    const Rect tree = tree_body(frame);
    const int left = tree.x;
    const int inset = R2D_SKELETONVIEW_ROW / 6;
    const int side = R2D_SKELETONVIEW_ROW - (2 * inset);
    const int head_x = left + TREE_ROW_PAD + ((int)first.tree[head].depth * TREE_ROW_STEP) + R2D_SKELETONVIEW_TWISTY;
    const int hat_x = left + tree.width - side - (2 * inset);
    const int head_y = tree.y + ((int)head * R2D_SKELETONVIEW_ROW) + inset;
    const int hat_y = tree.y + ((int)hat * R2D_SKELETONVIEW_ROW) + inset;
    unsigned int same = 0u;
    unsigned int drawn_pixels = 0u;
    for (int at = 0; at < (side * side); at += 1)
    {
        const Color one = pixel_at(raster, head_x + (at % side), head_y + (at / side));
        same += (unsigned int)(one == pixel_at(raster, hat_x + (at % side), hat_y + (at / side)));
        drawn_pixels += (unsigned int)(one != palette->surface);
    }
    // the sides of an icon are positive
    cli_check((same == (unsigned int)(side * side)) && (drawn_pixels != 0u),
              "a placeholder shows the skin icon before its name");
    (void)pressed(work, frame, R2D_SKELETONVIEW_ROW_BUTTONS + tree_row_found(REDDO2D_TREE_SKIN, "girl"));
    EMBED_CALL(window_work.released, WorkCfg, .work = work, .frame = frame);
    const unsigned int own = tree_row_found(REDDO2D_TREE_ATTACHMENT, "girl/head");
    cli_check((own == (head + 1u)) && (shown_read().tree[own].hidden == 0u) &&
                  !shown_read().view_settings[R2D_SKELETON_SETTING_SKIN_NAMES],
              "the mesh of the active skin shows its own name under the placeholder, and Hide skin names starts off");
    EMBED_CALL(r2d_skeleton_sheet.setting_turned, R2dSkeletonEditorCfg, .at = R2D_SKELETON_SETTING_SKIN_NAMES);
    cli_check(shown_read().view_settings[R2D_SKELETON_SETTING_SKIN_NAMES] && (shown_read().tree[own].hidden == 5u) &&
                  (shown_read().tree[tree_row_found(REDDO2D_TREE_SKIN, "girl")].hidden == 0u),
              "Hide skin names leaves out the name of the active skin and its slash, and the skin keeps its name");
    EMBED_CALL(window_work.released, WorkCfg, .work = work, .frame = frame);
    EMBED_CALL(r2d_skeleton_sheet.setting_turned, R2dSkeletonEditorCfg, .at = R2D_SKELETON_SETTING_SKIN_ATTACHMENTS);
    (void)pressed(work, frame, R2D_SKELETONVIEW_ROW_BUTTONS + tree_row_found(REDDO2D_TREE_SKIN, "girl"));
    EMBED_CALL(window_work.released, WorkCfg, .work = work, .frame = frame);
    cli_check(shown_read().tree[tree_row_found(REDDO2D_TREE_ATTACHMENT, "girl/head")].hidden == 0u,
              "with no active skin, Hide skin names leaves each name whole");
    EMBED_CALL(r2d_skeleton_sheet.setting_turned, R2dSkeletonEditorCfg, .at = R2D_SKELETON_SETTING_SKIN_ATTACHMENTS);
    EMBED_CALL(r2d_skeleton_sheet.setting_turned, R2dSkeletonEditorCfg, .at = R2D_SKELETON_SETTING_SKIN_NAMES);
    EMBED_CALL(r2d_skeleton_editor.closed, R2dSkeletonEditorCfg, .key = key);
}

// 1 where the row `row` of the tree is on show, else 0
static int row_seen(unsigned int row)
{
    const R2dSkeletonEditorShown shown = shown_read();
    unsigned int at = 0u;
    while ((at < shown.seen) && (shown.tree_seen[at] != row))
    {
        at += 1u;
    }
    return at < shown.seen;
}

// The arrows of the tree. A press on the arrow of a bone hides the rows under it, and the row after them moves up. An
// edit of the text keeps the row closed. A press on a bone in the viewport opens the rows over it. With Alt, an arrow
// closes each row under its own too
static void folds_checked(Raster *raster, Work *work, const WindowFrame *frame, const Palette *palette)
{
    static const char s_fold[] = "skeleton fold\n"
                                 "x -8\n"
                                 "y -8\n"
                                 "size 16 16\n"
                                 "fps 2\n"
                                 "bone root length 3\n"
                                 "bone root.arm x 3 y 2 length 3\n"
                                 "bone root.arm.hand x 2 length 2\n"
                                 "bone tail x -5 y -5 length 2\n";
    file_written("skel/fold.skeleton", s_fold);
    char key_text[NAME_MAX_LEN];
    const char *const key = view_opened("skel/fold.skeleton", key_text);
    (void)EMBED_CALL(r2d_skeleton_editor.opened, R2dSkeletonEditorCfg, .key = key);
    baked("skel/fold.skeleton", s_fold, 1ULL);
    (void)editor_stepped(key, "skel/fold.skeleton");
    const unsigned int root = tree_row_found(REDDO2D_TREE_BONE, "root");
    const unsigned int arm = tree_row_found(REDDO2D_TREE_BONE, "arm");
    const unsigned int hand = tree_row_found(REDDO2D_TREE_BONE, "hand");
    const unsigned int tail = tree_row_found(REDDO2D_TREE_BONE, "tail");
    const R2dSkeletonEditorShown first = shown_read();
    int x = 0;
    int y = 0;
    cli_check((first.seen == first.rows) && (first.tree[root].parent == 1u) && (first.tree[hand].parent == 0u) &&
                  part_found(work, frame, R2D_SKELETONVIEW_ROW_ARROWS + root, &x, &y) &&
                  !part_found(work, frame, R2D_SKELETONVIEW_ROW_ARROWS + hand, &x, &y),
              "each row is on show at first, and a row has an arrow where it has rows under it");
    memor.set(&(MemoriaCfg){
        .dst = raster->pixels, .val = 0, .bytes = (unsigned long long)raster->width * raster->height * sizeof(Color)});
    drawn(raster, work, frame, palette);
    // the line of the arrow of the root goes down through the rows under it, and not through the row of the tail
    const Rect tree = tree_body(frame);
    const int line_x = tree.x + TREE_ROW_PAD + ((R2D_SKELETONVIEW_TWISTY - 1) / 2);
    // a row of the tree is a few rows down
    const int top = tree.y;
    // each row of the line has the color of its first row, which is not the ground of the tree
    const Color line = pixel_at(raster, line_x, top + ((int)arm * R2D_SKELETONVIEW_ROW) + 1);
    cli_check((line != palette->surface) &&
                  (pixel_at(raster, line_x, top + ((int)hand * R2D_SKELETONVIEW_ROW) + 1) == line) &&
                  (pixel_at(raster, line_x, top + ((int)tail * R2D_SKELETONVIEW_ROW) + 1) == palette->surface),
              "a line goes down from the arrow of a bone through each row under it");
    cli_check((pressed(work, frame, R2D_SKELETONVIEW_ROW_ARROWS + arm) == (int)WORK_TAKEN) &&
                  (shown_read().seen == (first.rows - 1u)) && !row_seen(hand) && row_seen(tail) &&
                  (shown_read().tree[arm].closed == 1u),
              "a press on the arrow of a bone hides the rows under it");
    // the hand's row goes, and the tail's row takes its place
    const int tree_x = tree.x + tree.width - 40;
    cli_check(EMBED_CALL(window_work.hit, WorkCfg, .work_read = work, .frame = frame, .x = tree_x,
                         .y = top + ((int)hand * R2D_SKELETONVIEW_ROW) + 1) == (R2D_SKELETONVIEW_ROWS + tail),
              "the row after the hidden rows takes their place, and a press finds it there");
    static const char s_longer[] = "skeleton fold\n"
                                   "x -8\n"
                                   "y -8\n"
                                   "size 16 16\n"
                                   "fps 2\n"
                                   "bone base\n"
                                   "bone root length 3\n"
                                   "bone root.arm x 3 y 2 length 3\n"
                                   "bone root.arm.hand x 2 length 2\n"
                                   "bone tail x -5 y -5 length 2\n";
    baked("skel/fold.skeleton", s_longer, 2ULL);
    static const char s_base[] = "bone base\n";
    const ViewInput typed = {
        .type = VIEW_REPLACE, .text = s_base, .length = sizeof(s_base) - 1u, .from = {5ULL, 0ULL}, .to = {5ULL, 0ULL}};
    view_input(key, &typed);
    (void)editor_stepped(key, "skel/fold.skeleton");
    const unsigned int moved = tree_row_found(REDDO2D_TREE_BONE, "arm");
    cli_check((moved == (arm + 1u)) && (shown_read().tree[moved].closed == 1u) &&
                  !row_seen(tree_row_found(REDDO2D_TREE_BONE, "hand")),
              "an edit of the text that moves a closed row keeps it closed");
    (void)pressed(work, frame, R2D_SKELETONVIEW_MODE);
    cli_check((arm_pressed(work, frame, 6.0f, 2.0f, 0u) == WORK_CURSOR) &&
                  row_seen(tree_row_found(REDDO2D_TREE_BONE, "hand")),
              "a press on a bone in the viewport opens the rows over it in the tree");
    EMBED_CALL(window_work.released, WorkCfg, .work = work, .frame = frame);
    const unsigned int whole = tree_row_found(REDDO2D_TREE_BONE, "root");
    (void)EMBED_CALL(window_work.press, WorkCfg, .work = work, .frame = frame,
                     .index = R2D_SKELETONVIEW_ROW_ARROWS + whole, .mods = MOD_ALT);
    cli_check((shown_read().tree[whole].closed == 1u) && (shown_read().tree[moved].closed == 1u) && !row_seen(moved),
              "with Alt, an arrow closes each row under its own too");
    (void)pressed(work, frame, R2D_SKELETONVIEW_ROW_ARROWS + whole);
    cli_check(row_seen(moved) && !row_seen(tree_row_found(REDDO2D_TREE_BONE, "hand")),
              "a press with no Alt opens the one row, and the rows under it keep their state");
    EMBED_CALL(r2d_skeleton_editor.closed, R2dSkeletonEditorCfg, .key = key);
}

// Set Parent of Spine. With girl active, a press on the mesh hat of the skin `default` shows Set Parent. Escape ends
// its mode. A press on the empty placeholder head moves the mesh into girl as one step of undo, and the `slot` shows
// the placeholder. A press on another row changes nothing. P turns Set Parent on for a path too
static void parent_checked(Work *work, const WindowFrame *frame)
{
    static const char s_dress[] = "skeleton dress\n"
                                  "size 16 16\n"
                                  "bone root length 4\n"
                                  "slot root.trim attachment hat\n"
                                  "placeholder root.trim.head\n"
                                  "skin default\n"
                                  "attachment root.trim.hat mesh\n"
                                  "uvs 0 0 1 0 0 1\n"
                                  "triangles 0 1 2\n"
                                  "vertices 0 0 4 0 0 4\n"
                                  "end\n"
                                  "attachment root.trim.rim path\n"
                                  "vertices -8 3 -6 3 -4 3\n"
                                  "vertices 4 3 6 3 8 3\n"
                                  "end\n"
                                  "end\n"
                                  "skin girl\n"
                                  "end\n";
    file_written("skel/dress.skeleton", s_dress);
    char key_text[NAME_MAX_LEN];
    const char *const key = view_opened("skel/dress.skeleton", key_text);
    (void)EMBED_CALL(r2d_skeleton_editor.opened, R2dSkeletonEditorCfg, .key = key);
    baked("skel/dress.skeleton", s_dress, 1ULL);
    (void)editor_stepped(key, "skel/dress.skeleton");
    (void)pressed(work, frame, R2D_SKELETONVIEW_ROWS + tree_row_found(REDDO2D_TREE_ATTACHMENT, "hat"));
    const unsigned int bare = shown_read().properties;
    (void)pressed(work, frame, R2D_SKELETONVIEW_ROW_BUTTONS + tree_row_found(REDDO2D_TREE_SKIN, "girl"));
    (void)pressed(work, frame, R2D_SKELETONVIEW_ROWS + tree_row_found(REDDO2D_TREE_ATTACHMENT, "hat"));
    cli_check((bare == R2D_SKELETON_PROPERTIES_MESH) &&
                  (shown_read().properties == R2D_SKELETON_PROPERTIES_ATTACHMENT) && (shown_read().parenting == 0u),
              "a press on a mesh shows Mesh alone, and Set Parent too while a skin is active");
    cli_check((pressed(work, frame, R2D_SKELETONVIEW_PROPERTIES) == (int)WORK_TAKEN) &&
                  (shown_read().parenting == 1u) && (key_typed(work, frame, "Escape") == (int)WORK_TAKEN) &&
                  (shown_read().parenting == 0u),
              "a press on Set Parent turns it on, and Escape ends it");
    (void)pressed(work, frame, R2D_SKELETONVIEW_PROPERTIES);
    cli_check(
        (pressed(work, frame, R2D_SKELETONVIEW_ROWS + tree_row_found(REDDO2D_TREE_SLOT, "trim")) == (int)WORK_TAKEN) &&
            (shown_read().parenting == 1u) && view_holds(key, "attachment root.trim.hat mesh\n"),
        "a press on a row that is no placeholder changes nothing");
    const int moved = pressed(work, frame, R2D_SKELETONVIEW_ROWS + tree_row_found(REDDO2D_TREE_PLACEHOLDER, "head"));
    Position cursor = {0ULL, 0ULL};
    (void)EMBED_CALL(view_cursor_table.cursor, ViewCursorCfg, .key = key, .cursor = &cursor);
    cli_check((moved == (int)WORK_EDITED) && (shown_read().parenting == 0u) && (cursor.line == 12ULL) &&
                  view_holds(key, "slot root.trim attachment head\n") &&
                  view_holds(key, "skin default\nattachment root.trim.rim path\n") &&
                  view_holds(key, "skin girl\nattachment root.trim.head mesh path hat\nuvs 0 0 1 0 0 1\n"),
              "a press on the placeholder moves the mesh into the active skin, with the cursor on its statement");
    EMBED_CALL(window_work.released, WorkCfg, .work = work, .frame = frame);
    const ViewInput undo = {.type = EDITOR_VIEW_KEY, .name = "undo"};
    view_input(key, &undo);
    (void)EMBED_CALL(r2d_skeleton_editor.step, R2dSkeletonEditorCfg, .key = key);
    cli_check(view_holds(key, s_dress), "one undo takes back Set Parent");
    (void)pressed(work, frame, R2D_SKELETONVIEW_ROWS + tree_row_found(REDDO2D_TREE_ATTACHMENT, "hat"));
    cli_check((pressed(work, frame, R2D_SKELETONVIEW_PROPERTIES + 1u) == (int)WORK_EDITED) &&
                  view_holds(key, "slot root.trim attachment placeholder\n") &&
                  view_holds(key, "skin girl\nattachment root.trim.placeholder mesh path hat\n"),
              "New Skin Placeholder moves the picked attachment into the active skin for a new placeholder");
    EMBED_CALL(window_work.released, WorkCfg, .work = work, .frame = frame);
    view_input(key, &undo);
    cli_check(view_holds(key, s_dress), "one undo takes back New Skin Placeholder");
    const unsigned int hidden_rows = tree_rows_counted(REDDO2D_TREE_VACANT, "");
    EMBED_CALL(r2d_skeleton_sheet.setting_turned, R2dSkeletonEditorCfg, .at = R2D_SKELETON_SETTING_SKIN_ATTACHMENTS);
    const unsigned int vacant = tree_row_found(REDDO2D_TREE_VACANT, "");
    cli_check((hidden_rows == 0u) && (tree_rows_counted(REDDO2D_TREE_VACANT, "") == 1u) &&
                  (vacant == (tree_row_found(REDDO2D_TREE_PLACEHOLDER, "head") + 1u)) &&
                  EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = shown_read().tree[vacant].skin, .other = "girl",
                             .cap = REDDO2D_CHAIN_BYTES),
              "Show all skin attachments shows the active skin under a placeholder that it does not fill");
    (void)pressed(work, frame, R2D_SKELETONVIEW_ROWS + tree_row_found(REDDO2D_TREE_ATTACHMENT, "hat"));
    (void)pressed(work, frame, R2D_SKELETONVIEW_PROPERTIES);
    cli_check((pressed(work, frame, R2D_SKELETONVIEW_ROWS + vacant) == (int)WORK_EDITED) &&
                  view_holds(key, "skin girl\nattachment root.trim.head mesh path hat\n"),
              "Set Parent takes a press on the row of the active skin");
    EMBED_CALL(window_work.released, WorkCfg, .work = work, .frame = frame);
    view_input(key, &undo);
    EMBED_CALL(r2d_skeleton_sheet.setting_turned, R2dSkeletonEditorCfg, .at = R2D_SKELETON_SETTING_SKIN_ATTACHMENTS);
    (void)pressed(work, frame, R2D_SKELETONVIEW_ROWS + tree_row_found(REDDO2D_TREE_ATTACHMENT, "rim"));
    (void)EMBED_CALL(window_work.text, WorkCfg, .work = work, .frame = frame, .text = "p", .length = 1ULL);
    cli_check(shown_read().parenting == 1u, "P turns Set Parent on for a path");
    const int path_moved =
        pressed(work, frame, R2D_SKELETONVIEW_ROWS + tree_row_found(REDDO2D_TREE_PLACEHOLDER, "head"));
    cli_check(path_moved == (int)WORK_EDITED, "a press on the placeholder moves the path");
    cli_check(view_holds(key, "skin girl\nattachment root.trim.head path\nvertices -8 3 -6 3 -4 3\n"),
              "a path moves with its vertices and with no `path` key");
    EMBED_CALL(window_work.released, WorkCfg, .work = work, .frame = frame);
    EMBED_CALL(r2d_skeleton_editor.closed, R2dSkeletonEditorCfg, .key = key);
}

// 1 where the number field `at` of the toolbar shows `text`
static int value_is(unsigned int at, const char *text)
{
    const R2dSkeletonEditorShown shown = shown_read();
    return (shown.values[at] != NULL) && (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = shown.values[at], .other = text,
                                                     .cap = R2D_SKELETON_FIELD_BYTES) != EMBED_FALSE);
}

// The number fields of the toolbar. They show the values of the bone root in the second row. Enter puts a number, `+-`
// takes one away, and `*` multiplies. Shift and the wheel go by a tenth, and a drag up adds a step for each 4 pixels as
// one step of undo. In animate mode the number is a change with no key
static void values_checked(Work *work, const WindowFrame *frame)
{
    static const char s_lever[] = "skeleton lever\n"
                                  "size 16 16\n"
                                  "fps 2\n"
                                  "bone root x 3 y 2 rotation 30\n"
                                  "animation sway\n"
                                  "time 0\n"
                                  "root.rotate(deg 0)\n"
                                  "time 1\n"
                                  "end\n";
    file_written("skel/lever.skeleton", s_lever);
    char key_text[NAME_MAX_LEN];
    const char *const key = view_opened("skel/lever.skeleton", key_text);
    (void)EMBED_CALL(r2d_skeleton_editor.opened, R2dSkeletonEditorCfg, .key = key);
    baked("skel/lever.skeleton", s_lever, 1ULL);
    (void)editor_stepped(key, "skel/lever.skeleton");
    EMBED_CALL(r2d_skeleton_editor.picked, R2dSkeletonEditorCfg, .tool = REDDO2D_TOOL_ROTATE,
               .axes = REDDO2D_AXES_PARENT);
    const unsigned int part = R2D_SKELETONVIEW_VALUES;
    int x = 0;
    int y = 0;
    cli_check((shown_read().values[0] == NULL) && !part_found(work, frame, part, &x, &y),
              "with no bone as the selection, the toolbar has no number");
    (void)pressed(work, frame, R2D_SKELETONVIEW_ROWS + tree_row_found(REDDO2D_TREE_BONE, "root"));
    (void)editor_stepped(key, "skel/lever.skeleton");
    cli_check(value_is(0u, "30") && value_is(1u, "3") && value_is(2u, "2") && value_is(3u, "1") && value_is(6u, "0") &&
                  part_found(work, frame, part + 6u, &x, &y),
              "the fields show the rotation, the place, the scale and the shear of the selected bone");
    (void)pressed(work, frame, part);
    cli_check(shown_read().field_open && shown_read().field_selected && (shown_read().field_length == 2u),
              "a press opens a field with its number selected");
    (void)field_typed(work, frame, "90");
    cli_check((key_typed(work, frame, "Enter") == (int)WORK_EDITED) &&
                  view_holds(key, "bone root x 3 y 2 rotation 90\n") && value_is(0u, "90"),
              "Enter puts the number into the statement");
    (void)pressed(work, frame, part);
    (void)field_typed(work, frame, "+");
    (void)field_typed(work, frame, "x");
    (void)field_typed(work, frame, "-100");
    cli_check((key_typed(work, frame, "Tab") == (int)WORK_EDITED) &&
                  view_holds(key, "bone root x 3 y 2 rotation 350\n"),
              "a plus and a minus take the number away, and setup mode keeps the rotation in 0 to 360");
    (void)pressed(work, frame, part + 3u);
    (void)field_typed(work, frame, "*2.5");
    cli_check((key_typed(work, frame, "Enter") == (int)WORK_EDITED) && view_holds(key, "rotation 350 scaleX 2.5\n") &&
                  value_is(3u, "2.5"),
              "a star multiplies the value");
    (void)pressed(work, frame, part + 3u);
    (void)field_typed(work, frame, "/0");
    cli_check((key_typed(work, frame, "Enter") == (int)WORK_TAKEN) && value_is(3u, "2.5") && !shown_read().field_open,
              "a divide by 0 changes nothing");
    (void)pressed(work, frame, part + 1u);
    (void)key_typed(work, frame, "Up");
    cli_check(view_holds(key, "bone root x 4 y 2 ") && shown_read().field_open &&
                  (key_typed(work, frame, "Shift+Down") == (int)WORK_EDITED) && view_holds(key, "bone root x 3.9 y 2 "),
              "the arrow keys go by 1, and with Shift by a tenth");
    (void)key_typed(work, frame, "Escape");
    (void)part_found(work, frame, part + 1u, &x, &y);
    (void)EMBED_CALL(window_work.wheel, WorkCfg, .work = work, .frame = frame, .x = x, .y = y, .rows = -3);
    cli_check(view_holds(key, "bone root x 4.9 y 2 "), "the wheel up over a field adds 1");
    (void)EMBED_CALL(window_work.wheel, WorkCfg, .work = work, .frame = frame, .x = x, .y = y, .rows = 3,
                     .mods = MOD_SHIFT);
    cli_check(view_holds(key, "bone root x 4.8 y 2 "), "the wheel down with Shift takes a tenth");
    (void)EMBED_CALL(window_work.press, WorkCfg, .work = work, .frame = frame, .index = part + 2u, .x = x, .y = y);
    (void)EMBED_CALL(window_work.moved, WorkCfg, .work = work, .frame = frame, .x = x, .y = y - 8);
    (void)EMBED_CALL(window_work.moved, WorkCfg, .work = work, .frame = frame, .x = x, .y = y - 12);
    cli_check(view_holds(key, "bone root x 4.8 y 5 ") && !shown_read().field_open && value_is(2u, "5"),
              "a drag up from a field adds a step for each 4 pixels");
    arm_undone(work, frame, key);
    cli_check(view_holds(key, "bone root x 4.8 y 2 ") && value_is(2u, "2"), "one undo takes back the drag");
    EMBED_CALL(r2d_skeleton_editor.picked, R2dSkeletonEditorCfg, .tool = REDDO2D_TOOL_ROTATE,
               .axes = REDDO2D_AXES_LOCAL);
    (void)pressed(work, frame, part + 1u);
    (void)field_typed(work, frame, "7.35");
    (void)key_typed(work, frame, "Enter");
    (void)pressed(work, frame, part + 1u);
    (void)field_typed(work, frame, "1.1");
    (void)key_typed(work, frame, "Enter");
    cli_check(value_is(1u, "1.1"), "a number in the axes of a turned bone shows as the user typed it");
    EMBED_CALL(r2d_skeleton_editor.picked, R2dSkeletonEditorCfg, .tool = REDDO2D_TOOL_TRANSLATE,
               .axes = REDDO2D_AXES_PARENT);
    (void)pressed(work, frame, part + 2u);
    (void)field_typed(work, frame, "2");
    (void)key_typed(work, frame, "Enter");
    (void)key_typed(work, frame, "Up");
    cli_check(value_is(2u, "1") && (key_typed(work, frame, "Shift+Right") == (int)WORK_EDITED) &&
                  !shown_read().field_open,
              "with no field open, the arrow keys move the bone, and Up moves it up the screen");
    EMBED_CALL(r2d_skeleton_editor.picked, R2dSkeletonEditorCfg, .tool = REDDO2D_TOOL_SCALE,
               .axes = REDDO2D_AXES_LOCAL);
    (void)pressed(work, frame, part + 3u);
    (void)field_typed(work, frame, "-2");
    (void)key_typed(work, frame, "Enter");
    EMBED_CALL(r2d_skeleton_editor.picked, R2dSkeletonEditorCfg, .tool = REDDO2D_TOOL_SCALE,
               .axes = REDDO2D_AXES_WORLD);
    const int whole = value_is(3u, "2");
    (void)pressed(work, frame, part + 3u);
    cli_check(whole && value_is(3u, "-2") && (shown_read().field_length == 2u) &&
                  (key_typed(work, frame, "Escape") == (int)WORK_TAKEN) && value_is(3u, "2"),
              "Scale in the axes World shows the scale in the world, and an open field that of the bone");
    EMBED_CALL(r2d_skeleton_editor.picked, R2dSkeletonEditorCfg, .tool = REDDO2D_TOOL_ROTATE,
               .axes = REDDO2D_AXES_PARENT);
    (void)pressed(work, frame, R2D_SKELETONVIEW_MODE + 1u);
    (void)editor_stepped(key, "skel/lever.skeleton");
    (void)pressed(work, frame, part);
    (void)field_typed(work, frame, "-400");
    cli_check((key_typed(work, frame, "Enter") == (int)WORK_EDITED) && value_is(0u, "-400") &&
                  !view_holds(key, "-400") && (key_state(REDDO2D_TOOL_ROTATE) == R2D_SKELETON_EDITOR_KEY_CHANGED),
              "in animate mode the number is a change with no key, also past a whole turn");
    (void)pressed(work, frame, R2D_SKELETONVIEW_MODE);
    EMBED_CALL(window_work.released, WorkCfg, .work = work, .frame = frame);
    EMBED_CALL(r2d_skeleton_editor.closed, R2dSkeletonEditorCfg, .key = key);
}

// The tools of Spine on a region. A press inside its image selects it, and the drag moves it in its statement as one
// step of undo. The toolbar shows its numbers with no Shear, and a number typed goes into the statement. Animate mode
// moves no region
static void region_checked(Raster *raster, Work *work, const WindowFrame *frame, const Palette *palette)
{
    static const char s_crate[] = "skeleton crate\n"
                                  "x -8\n"
                                  "y -8\n"
                                  "size 16 16\n"
                                  "fps 2\n"
                                  "bone root\n"
                                  "slot root.body attachment square\n"
                                  "skin default\n"
                                  "attachment root.body.square region width 4 height 4\n"
                                  "rect -2 -2 4 4 color ff0000ff\n"
                                  "end\n"
                                  "end\n"
                                  "animation sway\n"
                                  "time 0\n"
                                  "root.rotate(deg 0)\n"
                                  "time 1\n"
                                  "end\n";
    file_written("skel/crate.skeleton", s_crate);
    char key_text[NAME_MAX_LEN];
    const char *const key = view_opened("skel/crate.skeleton", key_text);
    (void)EMBED_CALL(r2d_skeleton_editor.opened, R2dSkeletonEditorCfg, .key = key);
    baked("skel/crate.skeleton", s_crate, 1ULL);
    (void)editor_stepped(key, "skel/crate.skeleton");
    EMBED_CALL(r2d_skeleton_editor.picked, R2dSkeletonEditorCfg, .tool = REDDO2D_TOOL_TRANSLATE,
               .axes = REDDO2D_AXES_PARENT);
    cli_check((arm_pressed(work, frame, -6.0f, -6.0f, 0u) == WORK_TAKEN) && (shown_read().shape_slot == REDDO2D_NONE),
              "a press outside each image selects nothing");
    EMBED_CALL(window_work.released, WorkCfg, .work = work, .frame = frame);
    cli_check((arm_pressed(work, frame, 1.5f, 1.5f, 0u) == WORK_CURSOR) && (shown_read().shape_slot == 0u) &&
                  (shown_read().shape_type == REDDO2D_ATTACHMENT_REGION),
              "a press inside the image of a region selects the region");
    drawn(raster, work, frame, palette);
    const Rect box = arm_box(frame);
    cli_check(pixel_at(raster, arm_pixel(box, 0.0f), arm_row(box, -2.0f)) == 0xffffffffu,
              "the selected region draws the lines round its image");
    cli_check((arm_moved(work, frame, 2.5f, -0.5f) == WORK_EDITED) &&
                  view_holds(key, "region width 4 height 4 x 1 y -2\n"),
              "the drag moves the region in its statement");
    arm_undone(work, frame, key);
    cli_check(view_holds(key, "region width 4 height 4\n") && value_is(1u, "0") && value_is(3u, "1") &&
                  (shown_read().values[5] == NULL),
              "one undo takes back the drag, and the toolbar shows the numbers of the region with no Shear");
    const unsigned int part = R2D_SKELETONVIEW_VALUES;
    (void)pressed(work, frame, part);
    (void)field_typed(work, frame, "90");
    cli_check((key_typed(work, frame, "Enter") == (int)WORK_EDITED) &&
                  view_holds(key, "region width 4 height 4 rotation 90\n") && value_is(0u, "90"),
              "a typed rotation goes into the statement of the region");
    (void)pressed(work, frame, part + 1u);
    (void)key_typed(work, frame, "Up");
    (void)key_typed(work, frame, "Escape");
    cli_check(view_holds(key, "region width 4 height 4 rotation 90 x 1\n") && value_is(1u, "1"),
              "the arrow keys step the place of the region");
    (void)pressed(work, frame, R2D_SKELETONVIEW_MODE + 1u);
    (void)editor_stepped(key, "skel/crate.skeleton");
    (void)arm_pressed(work, frame, 1.5f, 1.5f, 0u);
    cli_check((arm_moved(work, frame, 2.5f, -0.5f) != WORK_EDITED) && (shown_read().values[0] == NULL),
              "animate mode moves no region and shows no number of one");
    EMBED_CALL(window_work.released, WorkCfg, .work = work, .frame = frame);
    (void)pressed(work, frame, R2D_SKELETONVIEW_MODE);
    EMBED_CALL(r2d_skeleton_editor.closed, R2dSkeletonEditorCfg, .key = key);
}

// The number fields on a clip. Translate shows the centroid of its vertices on the bone of its `slot`, and Rotate and
// Scale work on the vertices by a new number. A selected vertex has its own place
static void vertices_values_checked(Work *work, const WindowFrame *frame)
{
    static const char s_gate[] = "skeleton gate\n"
                                 "x -8\n"
                                 "y -8\n"
                                 "size 16 16\n"
                                 "fps 2\n"
                                 "bone root\n"
                                 "slot root.cut attachment cut\n"
                                 "skin default\n"
                                 "attachment root.cut.cut clipping\n"
                                 "vertices 0 0 4 0 4 4 0 4\n"
                                 "end\n"
                                 "end\n";
    file_written("skel/gate.skeleton", s_gate);
    char key_text[NAME_MAX_LEN];
    const char *const key = view_opened("skel/gate.skeleton", key_text);
    (void)EMBED_CALL(r2d_skeleton_editor.opened, R2dSkeletonEditorCfg, .key = key);
    baked("skel/gate.skeleton", s_gate, 1ULL);
    (void)editor_stepped(key, "skel/gate.skeleton");
    EMBED_CALL(r2d_skeleton_editor.picked, R2dSkeletonEditorCfg, .tool = REDDO2D_TOOL_TRANSLATE,
               .axes = REDDO2D_AXES_PARENT);
    const unsigned int part = R2D_SKELETONVIEW_VALUES;
    (void)arm_pressed(work, frame, 0.0f, 4.0f, 0u);
    EMBED_CALL(window_work.released, WorkCfg, .work = work, .frame = frame);
    (void)editor_stepped(key, "skel/gate.skeleton");
    cli_check(value_is(1u, "0") && value_is(2u, "4") && value_is(0u, "0") && value_is(3u, "1") &&
                  (shown_read().values[6] == NULL),
              "a selected vertex shows its place on the bone, a rotation of 0 and a scale of 1");
    (void)pressed(work, frame, part + 2u);
    (void)field_typed(work, frame, "5.5");
    cli_check((key_typed(work, frame, "Enter") == (int)WORK_EDITED) &&
                  view_holds(key, "vertices 0 0 4 0 4 4 0 5.5\n") && value_is(2u, "5.5"),
              "a typed place moves the vertex");
    arm_undone(work, frame, key);
    (void)arm_pressed(work, frame, -6.0f, -6.0f, 0u);
    EMBED_CALL(window_work.released, WorkCfg, .work = work, .frame = frame);
    (void)editor_stepped(key, "skel/gate.skeleton");
    cli_check((shown_read().shape_slot == 0u) && value_is(1u, "2") && value_is(2u, "2"),
              "with no vertex selected, the place is the centroid of the vertices");
    (void)pressed(work, frame, part + 3u);
    (void)field_typed(work, frame, "2");
    cli_check((key_typed(work, frame, "Enter") == (int)WORK_EDITED) &&
                  view_holds(key, "vertices -2 0 6 0 6 4 -2 4\n") && value_is(3u, "1"),
              "a typed scale stretches the vertices round their centroid");
    arm_undone(work, frame, key);
    int x = 0;
    int y = 0;
    (void)part_found(work, frame, part, &x, &y);
    (void)EMBED_CALL(window_work.press, WorkCfg, .work = work, .frame = frame, .index = part, .x = x, .y = y);
    (void)EMBED_CALL(window_work.moved, WorkCfg, .work = work, .frame = frame, .x = x, .y = y - 120);
    (void)EMBED_CALL(window_work.moved, WorkCfg, .work = work, .frame = frame, .x = x, .y = y - 360);
    cli_check(view_holds(key, "vertices 4 0 4 4 0 4 0 0\n"),
              "a drag of the rotation turns the vertices from the press");
    arm_undone(work, frame, key);
    cli_check(view_holds(key, "vertices 0 0 4 0 4 4 0 4\n"), "one undo takes back the drag");
    EMBED_CALL(r2d_skeleton_editor.closed, R2dSkeletonEditorCfg, .key = key);
}

// Compensation. With Images and Bones on, a typed rotation of a bone turns its child bone, its region and its vertices
// back. Each stays in its place in the world. A drag of the field works from its press, and one undo takes it back.
// In animate mode the child bone takes a change
static void compensate_checked(Work *work, const WindowFrame *frame)
{
    static const char s_rack[] = "skeleton rack\n"
                                 "x -8\n"
                                 "y -8\n"
                                 "size 16 16\n"
                                 "fps 2\n"
                                 "bone root\n"
                                 "bone root.arm x 2 length 3\n"
                                 "bone root.arm.hand x 3 length 1\n"
                                 "slot root.arm.body attachment square\n"
                                 "slot root.arm.zone attachment zone\n"
                                 "skin default\n"
                                 "attachment root.arm.body.square region x 1 width 4 height 4\n"
                                 "rect -2 -2 4 4 color ff0000ff\n"
                                 "end\n"
                                 "attachment root.arm.zone.zone boundingbox\n"
                                 "vertices 0 0 2 0 2 2\n"
                                 "end\n"
                                 "end\n"
                                 "animation sway\n"
                                 "time 0\n"
                                 "root.arm.rotate(deg 0)\n"
                                 "time 1\n"
                                 "end\n";
    file_written("skel/rack.skeleton", s_rack);
    char key_text[NAME_MAX_LEN];
    const char *const key = view_opened("skel/rack.skeleton", key_text);
    (void)EMBED_CALL(r2d_skeleton_editor.opened, R2dSkeletonEditorCfg, .key = key);
    baked("skel/rack.skeleton", s_rack, 1ULL);
    (void)editor_stepped(key, "skel/rack.skeleton");
    EMBED_CALL(r2d_skeleton_editor.picked, R2dSkeletonEditorCfg, .tool = REDDO2D_TOOL_ROTATE,
               .axes = REDDO2D_AXES_PARENT);
    (void)pressed(work, frame, R2D_SKELETONVIEW_ROWS + tree_row_found(REDDO2D_TREE_BONE, "arm"));
    (void)editor_stepped(key, "skel/rack.skeleton");
    const unsigned int part = R2D_SKELETONVIEW_VALUES;
    (void)pressed(work, frame, part);
    (void)field_typed(work, frame, "90");
    (void)key_typed(work, frame, "Enter");
    cli_check(view_holds(key, "bone root.arm.hand x 3 length 1\n") && view_holds(key, "vertices 0 0 2 0 2 2\n"),
              "with no Compensation, a turn changes the bone alone");
    arm_undone(work, frame, key);
    (void)pressed(work, frame, R2D_SKELETONVIEW_COMPENSATE);
    (void)pressed(work, frame, R2D_SKELETONVIEW_COMPENSATE + 1u);
    cli_check(shown_read().compensate == (REDDO2D_COMPENSATE_IMAGES | REDDO2D_COMPENSATE_BONES),
              "a press on Images and on Bones turns each on");
    (void)pressed(work, frame, part);
    (void)field_typed(work, frame, "90");
    cli_check((key_typed(work, frame, "Enter") == (int)WORK_EDITED) &&
                  view_holds(key, "bone root.arm x 2 length 3 rotation 90\n"),
              "with Compensation on, the typed rotation goes into the bone");
    cli_check(view_holds(key, "bone root.arm.hand x 0 length 1 y -3 rotation -90\n"),
              "Bones keeps the child bone in its place");
    cli_check(view_holds(key, "region x 0 width 4 height 4 y -1 rotation -90\n"),
              "Images keeps the region in its place");
    cli_check(view_holds(key, "vertices 0 0 0 -2 2 -2\n"), "Images keeps the vertices in their place");
    arm_undone(work, frame, key);
    cli_check(view_holds(key, s_rack), "one undo takes back the turn with its Compensation");
    int x = 0;
    int y = 0;
    (void)part_found(work, frame, part, &x, &y);
    (void)EMBED_CALL(window_work.press, WorkCfg, .work = work, .frame = frame, .index = part, .x = x, .y = y);
    (void)EMBED_CALL(window_work.moved, WorkCfg, .work = work, .frame = frame, .x = x, .y = y - 120);
    (void)EMBED_CALL(window_work.moved, WorkCfg, .work = work, .frame = frame, .x = x, .y = y - 360);
    cli_check(view_holds(key, "bone root.arm.hand x 0 length 1 y -3 rotation -90\n") &&
                  view_holds(key, "vertices 0 0 0 -2 2 -2\n") &&
                  (shown_read().compensated == (REDDO2D_COMPENSATE_IMAGES | REDDO2D_COMPENSATE_BONES)),
              "each move of a drag works from the press, and Images and Bones show that they act");
    (void)EMBED_CALL(window_work.moved, WorkCfg, .work = work, .frame = frame, .x = x, .y = y);
    cli_check(view_holds(key, "bone root.arm.hand x 3 length 1\n") &&
                  view_holds(key, "region x 1 width 4 height 4\n") && view_holds(key, "vertices 0 0 2 0 2 2\n"),
              "a drag back to its press gives each its first text back");
    EMBED_CALL(window_work.released, WorkCfg, .work = work, .frame = frame);
    cli_check(shown_read().compensated == 0u, "the release ends the sign that Compensation acts");
    EMBED_CALL(r2d_skeleton_editor.moded, R2dSkeletonEditorCfg, .mode = R2D_SKELETON_EDITOR_ANIMATE);
    (void)editor_stepped(key, "skel/rack.skeleton");
    (void)pressed(work, frame, R2D_SKELETONVIEW_ROWS + tree_row_found(REDDO2D_TREE_BONE, "arm"));
    (void)editor_stepped(key, "skel/rack.skeleton");
    cli_check(shown_read().compensate == (REDDO2D_COMPENSATE_IMAGES | REDDO2D_COMPENSATE_BONES),
              "in animate mode Images and Bones act");
    (void)pressed(work, frame, part);
    (void)field_typed(work, frame, "90");
    (void)key_typed(work, frame, "Enter");
    (void)pressed(work, frame, R2D_SKELETONVIEW_ROWS + tree_row_found(REDDO2D_TREE_BONE, "hand"));
    (void)editor_stepped(key, "skel/rack.skeleton");
    cli_check(value_is(0u, "-90") && value_is(1u, "0") && value_is(2u, "-3"),
              "in animate mode the child bone takes the opposite turn as a change");
    static const char s_kept[] = "root.arm.zone.deform(zone offset 2)\nvertices -2 -2 0 -4\n";
    (void)k_typed(work, frame);
    cli_check(view_holds(key, "root.arm.rotate(deg 90)\n") && view_holds(key, s_kept) &&
                  view_holds(key, "region x 1 width 4 height 4\n"),
              "in animate mode Images gives the vertices a deform, and the region goes with its bone");
    arm_undone(work, frame, key);
    (void)editor_stepped(key, "skel/rack.skeleton");
    (void)pressed(work, frame, R2D_SKELETONVIEW_ROWS + tree_row_found(REDDO2D_TREE_BONE, "arm"));
    (void)editor_stepped(key, "skel/rack.skeleton");
    (void)part_found(work, frame, part, &x, &y);
    (void)EMBED_CALL(window_work.press, WorkCfg, .work = work, .frame = frame, .index = part, .x = x, .y = y);
    (void)EMBED_CALL(window_work.moved, WorkCfg, .work = work, .frame = frame, .x = x, .y = y - 120);
    (void)EMBED_CALL(window_work.moved, WorkCfg, .work = work, .frame = frame, .x = x, .y = y - 360);
    EMBED_CALL(window_work.released, WorkCfg, .work = work, .frame = frame);
    (void)k_typed(work, frame);
    cli_check(view_holds(key, "root.arm.rotate(deg 90)\n") && view_holds(key, s_kept),
              "each move of a drag in animate mode works from the deforms of its press");
    EMBED_CALL(r2d_skeleton_editor.moded, R2dSkeletonEditorCfg, .mode = R2D_SKELETON_EDITOR_SETUP);
    EMBED_CALL(r2d_skeleton_compensate.turned, R2dSkeletonEditorCfg,
               .at = REDDO2D_COMPENSATE_IMAGES | REDDO2D_COMPENSATE_BONES);
    cli_check(shown_read().compensate == 0u, "a second turn puts Compensation off");
    EMBED_CALL(r2d_skeleton_editor.closed, R2dSkeletonEditorCfg, .key = key);
}

// The Create tool and the bone length tool of Spine. A press with Create makes a bone under the selected bone, and its
// drag gives the turn and the length. With Shift the parent stays the selection. With Alt the selected bone takes a new
// place, and its child bone stays. A drag of the tip changes the length, and with Alt the child bone goes with it. A
// press of the right button goes back to the tool before
static void bone_checked(Raster *raster, Work *work, const WindowFrame *frame, const Palette *palette)
{
    static const char s_limb[] = "skeleton limb\n"
                                 "x -8\n"
                                 "y -8\n"
                                 "size 16 16\n"
                                 "fps 2\n"
                                 "bone root length 4\n"
                                 "bone root.hand x 4 y 4 length 3\n";
    file_written("skel/limb.skeleton", s_limb);
    char key_text[NAME_MAX_LEN];
    const char *const key = view_opened("skel/limb.skeleton", key_text);
    (void)EMBED_CALL(r2d_skeleton_editor.opened, R2dSkeletonEditorCfg, .key = key);
    baked("skel/limb.skeleton", s_limb, 1ULL);
    (void)editor_stepped(key, "skel/limb.skeleton");
    EMBED_CALL(r2d_skeleton_editor.picked, R2dSkeletonEditorCfg, .tool = REDDO2D_TOOL_ROTATE,
               .axes = REDDO2D_AXES_LOCAL);
    (void)arm_pressed(work, frame, 2.0f, 0.0f, 0u);
    EMBED_CALL(window_work.released, WorkCfg, .work = work, .frame = frame);
    cli_check((pressed(work, frame, R2D_SKELETONVIEW_CREATING) == (int)WORK_TAKEN) &&
                  (shown_read().tool == R2D_SKELETON_TOOL_CREATE),
              "the toolbar picks Create");
    int parent_x = 0;
    int parent_y = 0;
    const int found =
        part_found(work, frame, R2D_SKELETONVIEW_WORD + R2D_SKELETONVIEW_TOOLS + 1u, &parent_x, &parent_y);
    drawn(raster, work, frame, palette);
    cli_check(found && (pixel_at(raster, parent_x, parent_y) == palette->surface), "Create lights no word of the axes");
    const Rect box = arm_box(frame);
    (void)EMBED_CALL(window_work.right_press, WorkCfg, .work = work, .frame = frame, .index = R2D_SKELETONVIEW_VIEWPORT,
                     .x = arm_pixel(box, -6.0f), .y = arm_row(box, 6.0f));
    EMBED_CALL(window_work.released, WorkCfg, .work = work, .frame = frame);
    cli_check(shown_read().tool == REDDO2D_TOOL_ROTATE, "a press of the right button goes back to the tool before");
    (void)EMBED_CALL(window_work.text, WorkCfg, .work = work, .frame = frame, .text = "n", .length = 1ULL);
    cli_check((arm_pressed(work, frame, -4.0f, -4.0f, 0u) == WORK_EDITED) &&
                  view_holds(key, "bone root.hand x 4 y 4 length 3\nbone root.bone x -4 y -4\n"),
              "a press with Create makes a bone under the selected bone");
    cli_check((arm_moved(work, frame, -4.0f, 0.0f) == WORK_EDITED) &&
                  view_holds(key, "bone root.bone x -4 y -4 rotation 90 length 4\n"),
              "the drag points the new bone and gives its length");
    Position cursor = {0ULL, 0ULL};
    cli_check(EMBED_CALL(view_cursor_table.cursor, ViewCursorCfg, .key = key, .cursor = &cursor) &&
                  (cursor.line == 7ULL),
              "the new bone is the selection");
    arm_undone(work, frame, key);
    cli_check(!view_holds(key, "bone root.bone") && view_holds(key, "bone root length 4\n"),
              "one undo takes back the new bone and its drag");
    (void)arm_pressed(work, frame, -4.0f, -4.0f, MOD_SHIFT);
    cli_check(view_holds(key, "bone root.bone x -4 y -4\n") &&
                  EMBED_CALL(view_cursor_table.cursor, ViewCursorCfg, .key = key, .cursor = &cursor) &&
                  (cursor.line == 5ULL),
              "with Shift the parent stays the selection");
    arm_undone(work, frame, key);
    (void)arm_pressed(work, frame, 1.0f, 0.0f, MOD_ALT);
    cli_check((arm_moved(work, frame, 1.0f, 3.0f) == WORK_EDITED) &&
                  view_holds(key, "bone root length 3 x 1 y 0 rotation 90\nbone root.hand x 4 y -3 length 3 rotation "
                                  "-90\n"),
              "with Alt the selected bone takes a new place, and its child bone stays");
    arm_undone(work, frame, key);
    (void)EMBED_CALL(window_work.text, WorkCfg, .work = work, .frame = frame, .text = "c", .length = 1ULL);
    cli_check((arm_pressed(work, frame, 4.0f, 0.0f, 0u) == WORK_TAKEN) &&
                  (arm_moved(work, frame, 6.0f, 1.0f) == WORK_EDITED) &&
                  view_holds(key, "bone root length 6\nbone root.hand x 4 y 4 length 3\n"),
              "a drag of the tip of the selected bone changes its length");
    cli_check((moved_to(work, frame, arm_pixel(box, 7.0f), arm_row(box, 0.0f), MOD_ALT) == WORK_EDITED) &&
                  view_holds(key, "bone root length 7\nbone root.hand x 7 y 4 length 3\n"),
              "with Alt the child bone goes with the tip");
    cli_check((arm_moved(work, frame, 5.0f, 0.0f) == WORK_EDITED) &&
                  view_holds(key, "bone root length 5\nbone root.hand x 4 y 4 length 3\n"),
              "with Alt let go the child bone goes back");
    arm_undone(work, frame, key);
    cli_check(view_holds(key, "bone root length 4\nbone root.hand x 4 y 4 length 3\n"),
              "one undo takes back the drag of the tip");
    EMBED_CALL(window_work.pointed, WorkCfg, .work = work, .frame = frame, .x = arm_pixel(box, 4.0f),
               .y = arm_row(box, 0.0f));
    const float *const tip = shown_read().bone_tip;
    const int marked =
        (tip != NULL) && near(tip[0], shown_read().bones[0].x1) && near(tip[1], shown_read().bones[0].y1);
    EMBED_CALL(r2d_skeleton_editor.picked, R2dSkeletonEditorCfg, .tool = R2D_SKELETON_TOOL_CREATE,
               .axes = REDDO2D_AXES_LOCAL);
    cli_check(marked && (shown_read().bone_tip == NULL),
              "a mark shows on the tip under the pointer, and goes out with the tool");
    EMBED_CALL(r2d_skeleton_editor.closed, R2dSkeletonEditorCfg, .key = key);
}

// The tools on two selected bones. A Ctrl press on a row of the tree adds a bone, and the tree lights each selected
// bone. A drag and a field change both, and one undo takes back both. A second Ctrl press takes a bone out, and the
// other stays the selection
static void bones_checked(Work *work, const WindowFrame *frame)
{
    static const char s_arms[] = "skeleton arms\n"
                                 "x -8\n"
                                 "y -8\n"
                                 "size 16 16\n"
                                 "fps 2\n"
                                 "bone root\n"
                                 "bone root.left x -2 length 3 rotation 180\n"
                                 "bone root.left.hand x 3 length 1\n"
                                 "bone root.right x 2 length 3\n"
                                 "animation sway\n"
                                 "time 0\n"
                                 "root.left.rotate(deg 0)\n"
                                 "time 1\n"
                                 "end\n";
    file_written("skel/arms.skeleton", s_arms);
    char key_text[NAME_MAX_LEN];
    const char *const key = view_opened("skel/arms.skeleton", key_text);
    (void)EMBED_CALL(r2d_skeleton_editor.opened, R2dSkeletonEditorCfg, .key = key);
    baked("skel/arms.skeleton", s_arms, 1ULL);
    (void)editor_stepped(key, "skel/arms.skeleton");
    EMBED_CALL(r2d_skeleton_editor.picked, R2dSkeletonEditorCfg, .tool = REDDO2D_TOOL_TRANSLATE,
               .axes = REDDO2D_AXES_LOCAL);
    const unsigned int left = tree_row_found(REDDO2D_TREE_BONE, "left");
    const unsigned int right = tree_row_found(REDDO2D_TREE_BONE, "right");
    (void)pressed(work, frame, R2D_SKELETONVIEW_ROWS + left);
    (void)EMBED_CALL(window_work.press, WorkCfg, .work = work, .frame = frame, .index = R2D_SKELETONVIEW_ROWS + right,
                     .mods = MOD_CONTROL);
    (void)editor_stepped(key, "skel/arms.skeleton");
    cli_check((arm_picks() == 10ULL) && (shown_read().tree[left].selected != 0u) &&
                  (shown_read().tree[right].selected != 0u),
              "a Ctrl press on a row adds its bone to the selection, and the tree shows each selected bone");
    (void)arm_pressed(work, frame, -6.0f, 6.0f, 0u);
    cli_check((arm_moved(work, frame, -5.0f, 6.0f) == WORK_EDITED) &&
                  view_holds(key,
                             "bone root.left x -3 length 3 rotation 180 y 0\nbone root.left.hand x 3 length 1\nbone "
                             "root.right x 3 length 3 y 0\n"),
              "in the axes Local a drag moves each selected bone along its own axes");
    arm_undone(work, frame, key);
    cli_check(view_holds(key, s_arms), "one undo takes back the drag of both");
    (void)pressed(work, frame, R2D_SKELETONVIEW_VALUES);
    (void)field_typed(work, frame, "+10");
    (void)key_typed(work, frame, "Enter");
    cli_check(view_holds(key, "bone root.left x -2 length 3 rotation 190\n") &&
                  view_holds(key, "bone root.right x 2 length 3 rotation 10\n"),
              "a field with `+` adds to the number of each selected bone");
    arm_undone(work, frame, key);
    (void)pressed(work, frame, R2D_SKELETONVIEW_VALUES);
    (void)field_typed(work, frame, "30");
    (void)key_typed(work, frame, "Enter");
    cli_check(view_holds(key, "bone root.left x -2 length 3 rotation 30\n") &&
                  view_holds(key, "bone root.right x 2 length 3 rotation 30\n"),
              "a field with a plain number puts it on each selected bone");
    arm_undone(work, frame, key);
    EMBED_CALL(r2d_skeleton_compensate.turned, R2dSkeletonEditorCfg, .at = REDDO2D_COMPENSATE_BONES);
    (void)pressed(work, frame, R2D_SKELETONVIEW_VALUES);
    (void)field_typed(work, frame, "+90");
    (void)key_typed(work, frame, "Enter");
    cli_check(view_holds(key, "bone root.left x -2 length 3 rotation 270\n") &&
                  view_holds(key, "bone root.left.hand x 0 length 1 y -3 rotation -90\n") &&
                  view_holds(key, "bone root.right x 2 length 3 rotation 90\n"),
              "Bones keeps the child bone of each selected bone in its place");
    arm_undone(work, frame, key);
    cli_check(view_holds(key, s_arms), "one undo takes back both with their Compensation");
    EMBED_CALL(r2d_skeleton_compensate.turned, R2dSkeletonEditorCfg, .at = REDDO2D_COMPENSATE_BONES);
    (void)EMBED_CALL(window_work.press, WorkCfg, .work = work, .frame = frame, .index = R2D_SKELETONVIEW_ROWS + right,
                     .mods = MOD_CONTROL);
    (void)editor_stepped(key, "skel/arms.skeleton");
    cli_check((arm_picks() == 2ULL) && (shown_read().tree[right].selected == 0u) && value_is(1u, "2"),
              "a Ctrl press on a selected bone takes it out, and the other bone stays the selection");
    (void)EMBED_CALL(window_work.press, WorkCfg, .work = work, .frame = frame, .index = R2D_SKELETONVIEW_ROWS + left,
                     .mods = MOD_CONTROL);
    (void)editor_stepped(key, "skel/arms.skeleton");
    cli_check((arm_picks() == 0ULL) && (shown_read().values[0] == NULL),
              "a Ctrl press on the last selected bone ends the selection");
    EMBED_CALL(r2d_skeleton_editor.picked, R2dSkeletonEditorCfg, .tool = REDDO2D_TOOL_TRANSLATE,
               .axes = REDDO2D_AXES_WORLD);
    (void)pressed(work, frame, R2D_SKELETONVIEW_ROWS + left);
    (void)EMBED_CALL(window_work.press, WorkCfg, .work = work, .frame = frame,
                     .index = R2D_SKELETONVIEW_ROWS + tree_row_found(REDDO2D_TREE_BONE, "hand"), .mods = MOD_CONTROL);
    (void)editor_stepped(key, "skel/arms.skeleton");
    (void)arm_pressed(work, frame, -6.0f, 6.0f, 0u);
    (void)arm_moved(work, frame, -5.0f, 6.0f);
    cli_check(view_holds(key, "bone root.left x -1 length 3 rotation 180 y 0\nbone root.left.hand x 3 length 1\n"),
              "in the axes World a selected bone carries its selected child");
    arm_undone(work, frame, key);
    EMBED_CALL(r2d_skeleton_compensate.turned, R2dSkeletonEditorCfg, .at = REDDO2D_COMPENSATE_BONES);
    (void)arm_pressed(work, frame, -6.0f, 6.0f, 0u);
    (void)arm_moved(work, frame, -5.0f, 6.0f);
    cli_check(view_holds(key, "bone root.left x -1 length 3 rotation 180 y 0\nbone root.left.hand x 3 length 1"),
              "with Bones on, the selected child moves as far as its parent");
    arm_undone(work, frame, key);
    EMBED_CALL(r2d_skeleton_compensate.turned, R2dSkeletonEditorCfg, .at = REDDO2D_COMPENSATE_BONES);
    (void)pressed(work, frame, R2D_SKELETONVIEW_VALUES + 1u);
    (void)field_typed(work, frame, "5");
    (void)key_typed(work, frame, "Enter");
    (void)editor_stepped(key, "skel/arms.skeleton");
    cli_check(value_is(1u, "5") && view_holds(key, "bone root.left x 5 length 3 rotation 180") &&
                  view_holds(key, "bone root.left.hand x 0 length 1"),
              "a plain number puts a selected child at its place under the moved parent");
    arm_undone(work, frame, key);
    cli_check(view_holds(key, s_arms), "one undo takes back the number of both");
    EMBED_CALL(r2d_skeleton_editor.picked, R2dSkeletonEditorCfg, .tool = REDDO2D_TOOL_ROTATE,
               .axes = REDDO2D_AXES_LOCAL);
    EMBED_CALL(r2d_skeleton_editor.moded, R2dSkeletonEditorCfg, .mode = R2D_SKELETON_EDITOR_ANIMATE);
    (void)editor_stepped(key, "skel/arms.skeleton");
    (void)pressed(work, frame, R2D_SKELETONVIEW_ROWS + tree_row_found(REDDO2D_TREE_BONE, "hand"));
    (void)EMBED_CALL(window_work.press, WorkCfg, .work = work, .frame = frame,
                     .index = R2D_SKELETONVIEW_ROWS + tree_row_found(REDDO2D_TREE_BONE, "right"), .mods = MOD_CONTROL);
    (void)editor_stepped(key, "skel/arms.skeleton");
    (void)pressed(work, frame, R2D_SKELETONVIEW_VALUES);
    (void)field_typed(work, frame, "+10");
    (void)key_typed(work, frame, "Enter");
    (void)EMBED_CALL(r2d_skeleton_key.set, R2dSkeletonEditorCfg, .tool = REDDO2D_TOOL_ROTATE);
    cli_check(view_holds(key, "root.left.hand.rotate(deg 10)\n") && view_holds(key, "root.right.rotate(deg 10)\n"),
              "in animate mode a field changes each selected bone, and the key button keys each");
    EMBED_CALL(r2d_skeleton_editor.moded, R2dSkeletonEditorCfg, .mode = R2D_SKELETON_EDITOR_SETUP);
    EMBED_CALL(r2d_skeleton_editor.closed, R2dSkeletonEditorCfg, .key = key);
}

// the row `row` pressed with Ctrl
static void row_added(Work *work, const WindowFrame *frame, unsigned int row)
{
    (void)EMBED_CALL(window_work.press, WorkCfg, .work = work, .frame = frame, .index = R2D_SKELETONVIEW_ROWS + row,
                     .mods = MOD_CONTROL);
}

// the skeleton of the edits of the tree: two bones, a `slot` and an attachment under a bone, and a constraint of them
static const char s_loom[] = "skeleton loom\n"
                             "x -8\n"
                             "y -8\n"
                             "size 16 16\n"
                             "fps 2\n"
                             "bone root length 4\n"
                             "bone root.arm x 4 length 4\n"
                             "bone root.arm.hand x 4 length 2\n"
                             "bone root.leg y 4 length 4\n"
                             "slot root.arm.arm attachment arm\n"
                             "ik root.arm.reach bones root.arm root.arm.hand target root.leg\n"
                             "event step\n"
                             "skin default\n"
                             "attachment root.arm.arm.arm region\n"
                             "rect 0 0 4 4 color ff0000ff\n"
                             "end\n"
                             "end\n"
                             "animation wave\n"
                             "time 0\n"
                             "root.arm.rotate(deg 0)\n"
                             "time 1\n"
                             "root.arm.rotate(deg 10)\n"
                             "end\n";

// the row of the kind `kind` with the name `name` pressed, `clicks` times
static int loom_pressed(Work *work, const WindowFrame *frame, unsigned int kind, const char *name, unsigned int clicks)
{
    const int pressed_once = key_pressed(work, frame, R2D_SKELETONVIEW_ROWS + tree_row_found(kind, name), 0, 0, 0u, 1u);
    EMBED_CALL(window_work.released, WorkCfg, .work = work, .frame = frame);
    return (clicks < 2u)
               ? pressed_once
               : key_pressed(work, frame, R2D_SKELETONVIEW_ROWS + tree_row_found(kind, name), 0, 0, 0u, clicks);
}

// 1 where the pane of the edit `action` is open with the name `name` in its title
static int loom_asks(unsigned int action, const char *name)
{
    const R2dSkeletonEditorShown shown = shown_read();
    return (shown.tree_edit.action == action) &&
           (cellul.eq(&(CatenaFinitaCfg){.src = shown.tree_edit.name, .other = name, .cap = REDDO2D_CHAIN_BYTES}) !=
            EMBED_FALSE);
}

// 1 where no pane of the tree is open
static int loom_closed(void)
{
    return (shown_read().tree_edit.action == R2D_SKELETON_TREE_NONE) && !shown_read().field_open;
}

// Rename of Spine. F2 opens the pane on the selected bone, with its name selected in the field. A double press on a row
// does the same. The options rename the `slot` and the attachment with the name of the bone. A name of another bone
// keeps the pane open. Several bones each have a pane in turn
static void tree_renamed_checked(Work *work, const WindowFrame *frame, const char *key)
{
    const unsigned int part = R2D_SKELETONVIEW_TREE_EDIT;
    int x = 0;
    int y = 0;
    (void)loom_pressed(work, frame, REDDO2D_TREE_BONE, "hand", 1u);
    cli_check(part_found(work, frame, R2D_SKELETONVIEW_TREE_BUTTONS, &x, &y) &&
                  part_found(work, frame, R2D_SKELETONVIEW_TREE_BUTTONS + 1u, &x, &y) &&
                  part_found(work, frame, R2D_SKELETONVIEW_TREE_BUTTONS + 2u, &x, &y),
              "a selected bone has the buttons Duplicate, Rename and Delete at its name");
    cli_check((key_typed(work, frame, "F2") == (int)WORK_TAKEN) && loom_asks(R2D_SKELETON_TREE_RENAME, "hand") &&
                  shown_read().field_open && shown_read().field_selected && (shown_read().field_length == 4u),
              "F2 opens Rename with the name of the bone selected in the field");
    (void)field_typed(work, frame, "left paw");
    cli_check(shown_read().field_length == 4u, "the field takes no blank");
    (void)field_typed(work, frame, "paw");
    cli_check((key_typed(work, frame, "Enter") == (int)WORK_EDITED) && loom_closed() &&
                  view_holds(key, "bone root.arm.paw x 4 length 2\n") &&
                  view_holds(key, "bones root.arm root.arm.paw target root.leg\n"),
              "Enter puts the new name into the bone and into its constraint");
    cli_check((tree_row_found(REDDO2D_TREE_BONE, "paw") < shown_read().rows) &&
                  (key_typed(work, frame, "F2") == (int)WORK_TAKEN) && loom_asks(R2D_SKELETON_TREE_RENAME, "paw") &&
                  (key_typed(work, frame, "Escape") == (int)WORK_TAKEN) && loom_closed(),
              "the bone stays the selection under its new name, and Escape closes the pane");
    arm_undone(work, frame, key);
    cli_check(view_holds(key, "bone root.arm.hand x 4 length 2\n"), "one undo takes the rename back");
    cli_check((loom_pressed(work, frame, REDDO2D_TREE_BONE, "arm", 2u) == (int)WORK_TAKEN) &&
                  loom_asks(R2D_SKELETON_TREE_RENAME, "arm") &&
                  part_found(work, frame, part + R2D_SKELETONVIEW_TREE_EDIT_OPTION + 1u, &x, &y) &&
                  !part_found(work, frame, part + R2D_SKELETONVIEW_TREE_EDIT_OPTION + 2u, &x, &y),
              "a double press opens Rename, with Rename slot for the slot of the same name");
    (void)field_typed(work, frame, "wing");
    (void)pressed(work, frame, part + R2D_SKELETONVIEW_TREE_EDIT_OPTION + 1u);
    cli_check(part_found(work, frame, part + R2D_SKELETONVIEW_TREE_EDIT_OPTION + 2u, &x, &y) &&
                  shown_read().field_open && (shown_read().field_length == 4u),
              "Rename slot on shows Rename attachment, and the field keeps the typed name");
    (void)pressed(work, frame, part + R2D_SKELETONVIEW_TREE_EDIT_OPTION + 2u);
    cli_check((pressed(work, frame, part + R2D_SKELETONVIEW_TREE_EDIT_OK) == (int)WORK_EDITED) && loom_closed() &&
                  view_holds(key, "bone root.wing x 4 length 4\nbone root.wing.hand x 4 length 2\n") &&
                  view_holds(key, "slot root.wing.wing attachment wing\n") &&
                  view_holds(key, "attachment root.wing.wing.wing region\n"),
              "OK renames the bone, its slot and the attachment of that slot");
    arm_undone(work, frame, key);
    // the options stay on for the next pane, and the other checks have them off
    (void)loom_pressed(work, frame, REDDO2D_TREE_BONE, "arm", 2u);
    (void)pressed(work, frame, part + R2D_SKELETONVIEW_TREE_EDIT_OPTION + 2u);
    (void)pressed(work, frame, part + R2D_SKELETONVIEW_TREE_EDIT_OPTION + 1u);
    (void)pressed(work, frame, part + R2D_SKELETONVIEW_TREE_EDIT_OK + 1u);
    cli_check(loom_closed() && view_holds(key, "slot root.arm.arm attachment arm\n"),
              "Cancel closes the pane with no change");
    (void)loom_pressed(work, frame, REDDO2D_TREE_BONE, "leg", 1u);
    (void)pressed(work, frame, R2D_SKELETONVIEW_TREE_BUTTONS + 1u);
    (void)field_typed(work, frame, "arm");
    cli_check((key_typed(work, frame, "Enter") == (int)WORK_TAKEN) && loom_asks(R2D_SKELETON_TREE_RENAME, "leg") &&
                  shown_read().field_open && view_holds(key, "bone root.leg y 4 length 4\n"),
              "the name of another bone keeps the pane open with no change");
    (void)key_typed(work, frame, "Escape");
    (void)loom_pressed(work, frame, REDDO2D_TREE_BONE, "hand", 1u);
    row_added(work, frame, tree_row_found(REDDO2D_TREE_BONE, "leg"));
    (void)key_typed(work, frame, "F2");
    const int first = loom_asks(R2D_SKELETON_TREE_RENAME, "hand");
    (void)field_typed(work, frame, "paw");
    (void)key_typed(work, frame, "Enter");
    const int second = loom_asks(R2D_SKELETON_TREE_RENAME, "leg");
    (void)field_typed(work, frame, "foot");
    (void)key_typed(work, frame, "Enter");
    cli_check(first && second && loom_closed() &&
                  view_holds(key, "bone root.arm.paw x 4 length 2\nbone root.foot y 4 length 4\n"),
              "F2 asks for each of two selected bones in turn");
    arm_undone(work, frame, key);
    arm_undone(work, frame, key);
}

// Delete of Spine. The pane says what else goes. OK takes the bone away with what is under it, and ends the selection.
// The root takes no Delete
static void tree_deleted_checked(Work *work, const WindowFrame *frame, const char *key)
{
    (void)loom_pressed(work, frame, REDDO2D_TREE_BONE, "arm", 1u);
    cli_check((key_typed(work, frame, "Delete") == (int)WORK_TAKEN) && loom_asks(R2D_SKELETON_TREE_DELETE, "arm") &&
                  cellul.eq(&(CatenaFinitaCfg){
                      .src = shown_read().tree_edit.note, .other = "Constraints 1", .cap = REDDO2D_CHAIN_BYTES}),
              "Delete asks first, and says that a constraint goes too");
    cli_check((key_typed(work, frame, "Enter") == (int)WORK_EDITED) && loom_closed() && !view_holds(key, "root.arm") &&
                  (tree_row_found(REDDO2D_TREE_BONE, "arm") == shown_read().rows) &&
                  (shown_read().tree_edit.actions == 0u),
              "OK deletes the bone with what is under it, and nothing is the selection");
    arm_undone(work, frame, key);
    cli_check(view_holds(key, "ik root.arm.reach bones root.arm root.arm.hand target root.leg\n"),
              "one undo takes the delete back");
    (void)loom_pressed(work, frame, REDDO2D_TREE_BONE, "root", 1u);
    (void)key_typed(work, frame, "Delete");
    (void)key_typed(work, frame, "Mod+D");
    cli_check(loom_closed() && view_holds(key, "bone root length 4\nbone root.arm x 4"),
              "the root takes no Delete and no Duplicate");
    (void)loom_pressed(work, frame, REDDO2D_TREE_EVENT, "step", 1u);
    (void)pressed(work, frame, R2D_SKELETONVIEW_TREE_BUTTONS + 2u);
    cli_check(
        loom_asks(R2D_SKELETON_TREE_DELETE, "step") &&
            (pressed(work, frame, R2D_SKELETONVIEW_TREE_EDIT + R2D_SKELETONVIEW_TREE_EDIT_OK) == (int)WORK_EDITED) &&
            !view_holds(key, "event step\n"),
        "the button Delete deletes an event");
    arm_undone(work, frame, key);
}

// Duplicate of Spine. A bone asks for its constraints, and an event has no option and takes its copy at once. The
// copies are the selection, also after the bake of the new text
static void tree_duplicated_checked(Work *work, const WindowFrame *frame, const char *key)
{
    int x = 0;
    int y = 0;
    const unsigned int constraints = R2D_SKELETONVIEW_TREE_EDIT + R2D_SKELETONVIEW_TREE_EDIT_OPTION + 5u;
    (void)loom_pressed(work, frame, REDDO2D_TREE_BONE, "arm", 1u);
    cli_check((key_typed(work, frame, "Mod+D") == (int)WORK_TAKEN) && loom_asks(R2D_SKELETON_TREE_DUPLICATE, "arm") &&
                  part_found(work, frame, constraints, &x, &y),
              "Duplicate of a bone asks for the constraints of the bone");
    (void)pressed(work, frame, constraints);
    cli_check((key_typed(work, frame, "Enter") == (int)WORK_EDITED) && loom_closed() &&
                  view_holds(key, "bone root.arm2 x 4 length 4\n") &&
                  view_holds(key, "bone root.arm2.hand x 4 length 2\n") &&
                  view_holds(key, "bones root.arm2 root.arm2.hand target root.leg\n") &&
                  view_holds(key, "root.arm2.rotate(deg 10)\n"),
              "the copy of a bone has its bones, its constraint and its keys");
    cli_check((key_typed(work, frame, "F2") == (int)WORK_TAKEN) && loom_asks(R2D_SKELETON_TREE_RENAME, "arm2"),
              "the copy is the selection");
    (void)key_typed(work, frame, "Escape");
    arm_undone(work, frame, key);
    (void)loom_pressed(work, frame, REDDO2D_TREE_EVENT, "step", 1u);
    cli_check((key_typed(work, frame, "Mod+D") == (int)WORK_EDITED) && loom_closed() &&
                  view_holds(key, "event step\nevent step2\n") &&
                  (shown_read().picked_row == tree_row_found(REDDO2D_TREE_EVENT, "step2")),
              "an event takes its copy at once, and the copy is the pick");
    arm_undone(work, frame, key);
    (void)loom_pressed(work, frame, REDDO2D_TREE_BONE, "hand", 1u);
    row_added(work, frame, tree_row_found(REDDO2D_TREE_BONE, "leg"));
    cli_check((key_typed(work, frame, "Mod+D") == (int)WORK_EDITED) &&
                  view_holds(key, "bone root.arm.hand2 x 4 length 2\n") &&
                  view_holds(key, "bone root.leg2 y 4 length 4\n"),
              "two selected bones take their copies in one edit");
    char made[CHECK_COPY];
    (void)EMBED_CALL(document_key.text_each, DocumentKeyCfg, .key = key, .each = text_copied, .context = made);
    baked("skel/loom.skeleton", made, 2ULL);
    (void)EMBED_CALL(r2d_skeleton_editor.step, R2dSkeletonEditorCfg, .key = key);
    const R2dSkeletonEditorShown shown = shown_read();
    cli_check((shown.tree[tree_row_found(REDDO2D_TREE_BONE, "hand2")].selected != 0u) &&
                  (shown.tree[tree_row_found(REDDO2D_TREE_BONE, "leg2")].selected != 0u) &&
                  (shown.tree[tree_row_found(REDDO2D_TREE_BONE, "hand")].selected == 0u),
              "both copies are the selection after the bake of the new text");
    arm_undone(work, frame, key);
    baked("skel/loom.skeleton", s_loom, 3ULL);
    (void)EMBED_CALL(r2d_skeleton_editor.step, R2dSkeletonEditorCfg, .key = key);
}

// The edits of the selected nodes of the tree. An animation keeps its frames under a new name
// a skeleton with two animations, and each has keys of the leg that change no pose
static const char s_tidy[] = "skeleton tidy\n"
                             "x -8\n"
                             "y -8\n"
                             "size 16 16\n"
                             "fps 2\n"
                             "bone root length 4\n"
                             "bone root.arm x 4 length 4\n"
                             "bone root.leg y 4 length 4\n"
                             "slot root.arm.sleeve\n"
                             "event step\n"
                             "event jump\n"
                             "skin default\n"
                             "attachment root.arm.sleeve.tidy/cuff region\n"
                             "rect 0 0 4 4 color ff0000ff\n"
                             "end\n"
                             "end\n"
                             "animation wave\n"
                             "time 0\n"
                             "root.arm.rotate(deg 0)\n"
                             "root.leg.rotate(deg 0)\n"
                             "time 1\n"
                             "root.arm.rotate(deg 10)\n"
                             "root.leg.rotate(deg 0)\n"
                             "end\n"
                             "animation swing\n"
                             "time 0\n"
                             "root.arm.rotate(deg 0)\n"
                             "root.leg.rotate(deg 0)\n"
                             "time 1\n"
                             "root.arm.rotate(deg 20)\n"
                             "root.leg.rotate(deg 0)\n"
                             "end\n";

// 1 where the row of the kind `kind` with the name `name` is in the selection
static int tidy_held(unsigned int kind, const char *name)
{
    const unsigned int row = tree_row_found(kind, name);
    const R2dSkeletonEditorShown shown = shown_read();
    return (row < shown.rows) && (shown.tree[row].selected != 0u);
}

// the row of the kind `kind` with the name `name` pressed with the modifiers `mods`
static int tidy_pressed(Work *work, const WindowFrame *frame, unsigned int kind, const char *name, unsigned int mods)
{
    const int answer = key_pressed(work, frame, R2D_SKELETONVIEW_ROWS + tree_row_found(kind, name), 0, 0, mods, 1u);
    EMBED_CALL(window_work.released, WorkCfg, .work = work, .frame = frame);
    return answer;
}

// Clean Up and `Layered` on two selected animations
static void clean_up_checked(Work *work, const WindowFrame *frame, const char *key)
{
    (void)tidy_pressed(work, frame, REDDO2D_TREE_ANIMATION, "wave", 0u);
    (void)tidy_pressed(work, frame, REDDO2D_TREE_ANIMATION, "swing", MOD_CONTROL);
    cli_check(
        tidy_held(REDDO2D_TREE_ANIMATION, "wave") && tidy_held(REDDO2D_TREE_ANIMATION, "swing") &&
            (shown_read().properties == R2D_SKELETON_PROPERTIES_ANIMATION) &&
            cellul.eq(&(CatenaFinitaCfg){.src = shown_read().span->name, .other = "wave", .cap = REDDO2D_CHAIN_BYTES}),
        "Ctrl selects a second animation, and the first one stays active with its properties");
    cli_check((pressed(work, frame, R2D_SKELETONVIEW_PROPERTIES) == (int)WORK_EDITED) &&
                  !view_holds(key, "root.leg.rotate") &&
                  view_holds(key, "animation wave\ntime 0\nroot.arm.rotate(deg 0)\ntime 1\n"
                                  "root.arm.rotate(deg 10)\nend\n") &&
                  view_holds(key, "animation swing\ntime 0\nroot.arm.rotate(deg 0)\ntime 1\n"
                                  "root.arm.rotate(deg 20)\nend\n"),
              "Clean Up deletes the keys that change no pose from both animations");
    cli_check(tidy_held(REDDO2D_TREE_ANIMATION, "wave") && tidy_held(REDDO2D_TREE_ANIMATION, "swing") &&
                  (pressed(work, frame, R2D_SKELETONVIEW_PROPERTIES) == (int)WORK_TAKEN),
              "both animations stay the selection, and a second Clean Up changes nothing");
    arm_undone(work, frame, key);
    cli_check(view_holds(key, s_tidy), "one undo takes back the keys of both animations");
    (void)tidy_pressed(work, frame, REDDO2D_TREE_ANIMATION, "swing", 0u);
    (void)tidy_pressed(work, frame, REDDO2D_TREE_ANIMATION, "wave", MOD_CONTROL);
    cli_check((shown_read().animation_layered == 0u) &&
                  (pressed(work, frame, R2D_SKELETONVIEW_PROPERTIES + 1u) == (int)WORK_EDITED) &&
                  view_holds(key, "animation wave layered true\n") &&
                  view_holds(key, "animation swing layered true\n") && (shown_read().animation_layered == 1u),
              "Layered goes on for both animations");
    cli_check((pressed(work, frame, R2D_SKELETONVIEW_PROPERTIES + 1u) == (int)WORK_EDITED) && view_holds(key, s_tidy) &&
                  (shown_read().animation_layered == 0u),
              "a second press turns Layered off again");
    arm_undone(work, frame, key);
    arm_undone(work, frame, key);
    cli_check((shown_read().exports == R2D_SKELETON_EXPORT_ON) &&
                  (pressed(work, frame, R2D_SKELETONVIEW_PROPERTIES + 2u) == (int)WORK_EDITED) &&
                  view_holds(key, "animation wave export false\n") &&
                  view_holds(key, "animation swing export false\n") &&
                  (shown_read().exports == R2D_SKELETON_EXPORT_OFF),
              "Export goes off for both animations");
    arm_undone(work, frame, key);
    (void)tidy_pressed(work, frame, REDDO2D_TREE_ATTACHMENT, "tidy/cuff", 0u);
    cli_check((shown_read().properties == R2D_SKELETON_PROPERTIES_NONE) &&
                  (pressed(work, frame, R2D_SKELETONVIEW_PROPERTIES) == (int)WORK_EDITED) &&
                  view_holds(key, "tidy/cuff region export false\n") &&
                  (shown_read().exports == R2D_SKELETON_EXPORT_OFF),
              "Export goes off for an attachment that has no other word");
    arm_undone(work, frame, key);
    (void)tidy_pressed(work, frame, REDDO2D_TREE_BONE, "arm", 0u);
    cli_check(shown_read().exports == R2D_SKELETON_EXPORT_NONE, "a bone has no Export");
    (void)tidy_pressed(work, frame, REDDO2D_TREE_ANIMATION, "wave", 0u);
}

// 1 where the row of `name` is on show in the tree, under no closed row
static int tidy_seen(unsigned int kind, const char *name)
{
    const unsigned int row = tree_row_found(kind, name);
    const R2dSkeletonEditorShown shown = shown_read();
    unsigned int place = 0u;
    while ((place < shown.seen) && (shown.tree_seen[place] != row))
    {
        place += 1u;
    }
    return place < shown.seen;
}

// 1 where the row of `name` is the selection, alone or among others
static int tidy_led(unsigned int kind, const char *name)
{
    return tidy_held(kind, name) || (shown_read().picked_row == tree_row_found(kind, name));
}

// a press of the right button on the part `index`
static unsigned int tidy_right_pressed(Work *work, const WindowFrame *frame, unsigned int index)
{
    const unsigned int answer =
        EMBED_CALL(window_work.right_press, WorkCfg, .work = work, .frame = frame, .index = index);
    EMBED_CALL(window_work.released, WorkCfg, .work = work, .frame = frame);
    return answer;
}

// a press on the button `at` of the top of the tree, `clicks` presses in a row
static void bar_pressed(Work *work, const WindowFrame *frame, unsigned int at, unsigned int clicks)
{
    (void)key_pressed(work, frame, R2D_SKELETONVIEW_TREE_BAR + at, 0, 0, 0u, clicks);
    EMBED_CALL(window_work.released, WorkCfg, .work = work, .frame = frame);
}

// Expand, Collapse and Auto scroll of the tree, and its keys
static void tree_bar_checked(Work *work, const WindowFrame *frame, const char *key)
{
    (void)tidy_pressed(work, frame, REDDO2D_TREE_BONE, "arm", 0u);
    bar_pressed(work, frame, 1u, 1u);
    const int closed = !tidy_seen(REDDO2D_TREE_SLOT, "sleeve") && tidy_seen(REDDO2D_TREE_BONE, "leg") &&
                       tidy_seen(REDDO2D_TREE_EVENT, "step");
    bar_pressed(work, frame, 0u, 1u);
    cli_check(closed && tidy_seen(REDDO2D_TREE_SLOT, "sleeve"),
              "Collapse and Expand take the selected bone with the rows under it");
    bar_pressed(work, frame, 1u, 2u);
    const int all = !tidy_seen(REDDO2D_TREE_BONE, "arm") && !tidy_seen(REDDO2D_TREE_EVENT, "step") &&
                    tidy_seen(REDDO2D_TREE_BONE, "root");
    bar_pressed(work, frame, 0u, 2u);
    cli_check(all && tidy_seen(REDDO2D_TREE_SLOT, "sleeve") && tidy_seen(REDDO2D_TREE_EVENT, "step") &&
                  tidy_seen(REDDO2D_TREE_SKIN, "default"),
              "a double press takes the whole tree");
    const unsigned int root = R2D_SKELETONVIEW_ROWS + tree_row_found(REDDO2D_TREE_BONE, "root");
    const int folded = (tidy_right_pressed(work, frame, root) == WORK_TAKEN) && !tidy_seen(REDDO2D_TREE_BONE, "arm") &&
                       tidy_led(REDDO2D_TREE_BONE, "arm");
    (void)tidy_right_pressed(work, frame, root);
    cli_check(folded && tidy_seen(REDDO2D_TREE_SLOT, "sleeve"),
              "a right press on a row closes it, and another opens it with each row under it");
    (void)key_typed(work, frame, "Alt+Down");
    const int down = tidy_led(REDDO2D_TREE_SLOT, "sleeve") && !tidy_led(REDDO2D_TREE_BONE, "arm");
    (void)key_typed(work, frame, "Alt+Up");
    const int up = tidy_led(REDDO2D_TREE_BONE, "arm") && !tidy_led(REDDO2D_TREE_SLOT, "sleeve");
    (void)key_typed(work, frame, "Alt+Left");
    const int left = !tidy_seen(REDDO2D_TREE_SLOT, "sleeve");
    (void)key_typed(work, frame, "Alt+Right");
    cli_check(down && up && left && tidy_seen(REDDO2D_TREE_SLOT, "sleeve"),
              "Alt with an arrow key selects the row before or after, and closes or opens the selected row");
    (void)editor_stepped(key, "skel/tidy.skeleton");
    (void)tidy_pressed(work, frame, REDDO2D_TREE_BONE, "leg", 0u);
    (void)editor_stepped(key, "skel/tidy.skeleton");
    bar_pressed(work, frame, 2u, 1u);
    const int off = !shown_read().view_settings[R2D_SKELETON_SETTING_SCROLL];
    (void)tidy_right_pressed(work, frame, root);
    (void)key_typed(work, frame, "PageUp");
    (void)editor_stepped(key, "skel/tidy.skeleton");
    const int stays = !tidy_seen(REDDO2D_TREE_BONE, "arm") && tidy_led(REDDO2D_TREE_BONE, "arm");
    (void)tidy_right_pressed(work, frame, R2D_SKELETONVIEW_TREE_BAR + 2u);
    cli_check(off && stays && tidy_seen(REDDO2D_TREE_BONE, "arm"),
              "with Auto scroll off the tree stays, and a right press on its button shows the selection");
    bar_pressed(work, frame, 2u, 1u);
    (void)tidy_right_pressed(work, frame, root);
    (void)key_typed(work, frame, "PageDown");
    cli_check(shown_read().view_settings[R2D_SKELETON_SETTING_SCROLL] && tidy_led(REDDO2D_TREE_BONE, "leg") &&
                  tidy_seen(REDDO2D_TREE_BONE, "leg"),
              "with Auto scroll on the tree opens to the selection");
    (void)key_typed(work, frame, "Alt+Right");
    bar_pressed(work, frame, 0u, 2u);
}

// New Animation, and a double press on a group of the tree
static void tree_new_checked(Work *work, const WindowFrame *frame, const char *key)
{
    cli_check((loom_pressed(work, frame, REDDO2D_TREE_GROUP, "Events", 2u) == (int)WORK_EDITED) &&
                  view_holds(key, "event jump\nevent event\n") && tidy_led(REDDO2D_TREE_EVENT, "event"),
              "a double press on Events makes an event");
    arm_undone(work, frame, key);
    cli_check((loom_pressed(work, frame, REDDO2D_TREE_GROUP, "Constraints", 2u) != (int)WORK_EDITED) &&
                  view_holds(key, s_tidy),
              "a double press on Constraints makes nothing");
    (void)loom_pressed(work, frame, REDDO2D_TREE_GROUP, "Animations", 1u);
    const int offered = shown_read().properties == R2D_SKELETON_PROPERTIES_ANIMATIONS;
    const int made = pressed(work, frame, R2D_SKELETONVIEW_PROPERTIES) == (int)WORK_EDITED;
    cli_check(offered && made && view_holds(key, "end\nanimation animation\nend\n") &&
                  (shown_read().properties == R2D_SKELETON_PROPERTIES_ANIMATION),
              "New Animation puts an animation at the end, and it is the selection");
    char text[sizeof(s_tidy) + 64u];
    VerbaLinea out = mmgr_line_over(text, sizeof(text));
    mmgr_line_put(&out, s_tidy);
    mmgr_line_put(&out, "animation animation\nend\n");
    (void)mmgr_line_finish(&out);
    EMBED_CALL(r2d_skeleton_editor.moded, R2dSkeletonEditorCfg, .mode = R2D_SKELETON_EDITOR_SETUP);
    baked("skel/tidy.skeleton", text, 2ULL);
    (void)editor_stepped(key, "skel/tidy.skeleton");
    cli_check((shown_read().mode == R2D_SKELETON_EDITOR_ANIMATE) &&
                  EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = shown_read().span->name, .other = "animation",
                             .cap = REDDO2D_CHAIN_BYTES),
              "the new animation becomes the active one with its first sheet");
    arm_undone(work, frame, key);
    baked("skel/tidy.skeleton", s_tidy, 3ULL);
    (void)editor_stepped(key, "skel/tidy.skeleton");
    EMBED_CALL(r2d_skeleton_editor.moded, R2dSkeletonEditorCfg, .mode = R2D_SKELETON_EDITOR_SETUP);
    cli_check(view_holds(key, s_tidy), "one undo takes the animation back");
}

// the settings Delete confirmation, Double click shortcuts and Hide skeleton names
static void tree_settings_checked(Work *work, const WindowFrame *frame, const char *key)
{
    EMBED_CALL(r2d_skeleton_sheet.setting_set, R2dSkeletonEditorCfg, .at = R2D_SKELETON_SETTING_CONFIRM, .on = 0);
    (void)tidy_pressed(work, frame, REDDO2D_TREE_EVENT, "step", 0u);
    cli_check((key_typed(work, frame, "Shift+Delete") == (int)WORK_TAKEN) &&
                  loom_asks(R2D_SKELETON_TREE_DELETE, "step") && view_holds(key, "event step\n"),
              "with Delete confirmation off, Shift with Delete asks");
    (void)key_typed(work, frame, "Escape");
    cli_check((key_typed(work, frame, "Delete") == (int)WORK_EDITED) && loom_closed() &&
                  !view_holds(key, "event step\n"),
              "Delete then deletes the node with no question");
    arm_undone(work, frame, key);
    EMBED_CALL(r2d_skeleton_sheet.setting_set, R2dSkeletonEditorCfg, .at = R2D_SKELETON_SETTING_CONFIRM, .on = 1);
    (void)tidy_pressed(work, frame, REDDO2D_TREE_EVENT, "step", 0u);
    (void)key_typed(work, frame, "Delete");
    cli_check(loom_asks(R2D_SKELETON_TREE_DELETE, "step") && view_holds(key, s_tidy),
              "with Delete confirmation on, Delete asks");
    (void)key_typed(work, frame, "Escape");
    EMBED_CALL(r2d_skeleton_sheet.setting_set, R2dSkeletonEditorCfg, .at = R2D_SKELETON_SETTING_DOUBLE, .on = 0);
    (void)loom_pressed(work, frame, REDDO2D_TREE_EVENT, "jump", 2u);
    const int once = loom_closed() && (shown_read().picked_row == tree_row_found(REDDO2D_TREE_EVENT, "jump"));
    EMBED_CALL(r2d_skeleton_sheet.setting_set, R2dSkeletonEditorCfg, .at = R2D_SKELETON_SETTING_DOUBLE, .on = 1);
    (void)loom_pressed(work, frame, REDDO2D_TREE_EVENT, "jump", 2u);
    cli_check(once && loom_asks(R2D_SKELETON_TREE_RENAME, "jump"),
              "a double press renames a node with Double click shortcuts on alone");
    (void)key_typed(work, frame, "Escape");
    const unsigned int cuff = tree_row_found(REDDO2D_TREE_ATTACHMENT, "tidy/cuff");
    const int whole = (cuff < shown_read().rows) && (shown_read().tree[cuff].hidden == 0u);
    EMBED_CALL(r2d_skeleton_sheet.setting_set, R2dSkeletonEditorCfg, .at = R2D_SKELETON_SETTING_SKELETON_NAMES,
               .on = 1);
    cli_check(whole && (shown_read().tree[cuff].hidden == 5u) &&
                  (shown_read().tree[tree_row_found(REDDO2D_TREE_EVENT, "step")].hidden == 0u),
              "Hide skeleton names leaves the name of the skeleton and its slash out of the name of the attachment");
    EMBED_CALL(r2d_skeleton_sheet.setting_set, R2dSkeletonEditorCfg, .at = R2D_SKELETON_SETTING_SKELETON_NAMES,
               .on = 0);
}

static void rows_checked(Work *work, const WindowFrame *frame)
{
    file_written("skel/tidy.skeleton", s_tidy);
    char key_text[NAME_MAX_LEN];
    const char *const key = view_opened("skel/tidy.skeleton", key_text);
    (void)EMBED_CALL(r2d_skeleton_editor.opened, R2dSkeletonEditorCfg, .key = key);
    baked("skel/tidy.skeleton", s_tidy, 1ULL);
    (void)editor_stepped(key, "skel/tidy.skeleton");
    clean_up_checked(work, frame, key);
    tree_settings_checked(work, frame, key);
    tree_bar_checked(work, frame, key);
    tree_new_checked(work, frame, key);
    (void)tidy_pressed(work, frame, REDDO2D_TREE_EVENT, "step", 0u);
    (void)tidy_pressed(work, frame, REDDO2D_TREE_EVENT, "jump", MOD_CONTROL);
    (void)tidy_pressed(work, frame, REDDO2D_TREE_BONE, "leg", MOD_CONTROL);
    (void)tidy_pressed(work, frame, REDDO2D_TREE_SLOT, "sleeve", MOD_CONTROL);
    cli_check(tidy_held(REDDO2D_TREE_EVENT, "step") && tidy_held(REDDO2D_TREE_EVENT, "jump") &&
                  tidy_held(REDDO2D_TREE_BONE, "leg") && tidy_held(REDDO2D_TREE_SLOT, "sleeve") &&
                  tidy_held(REDDO2D_TREE_DRAWN, "sleeve") && !tidy_held(REDDO2D_TREE_BONE, "arm") &&
                  !tidy_held(REDDO2D_TREE_ANIMATION, "wave"),
              "Ctrl selects rows of each kind, and a slot lights under Draw Order too");
    (void)key_typed(work, frame, "Delete");
    cli_check(loom_asks(R2D_SKELETON_TREE_DELETE, "4") && (key_typed(work, frame, "Enter") == (int)WORK_EDITED) &&
                  !view_holds(key, "event ") && !view_holds(key, "root.leg") && !view_holds(key, "slot ") &&
                  view_holds(key, "bone root.arm"),
              "Delete takes the whole selection");
    cli_check((shown_read().tree_edit.actions == 0u) && !tidy_held(REDDO2D_TREE_BONE, "arm"),
              "nothing is the selection after Delete, and the active animation takes no edit");
    arm_undone(work, frame, key);
    cli_check(view_holds(key, s_tidy), "one undo takes back each deleted node");
    (void)tidy_pressed(work, frame, REDDO2D_TREE_EVENT, "step", 0u);
    (void)tidy_pressed(work, frame, REDDO2D_TREE_EVENT, "jump", MOD_CONTROL);
    (void)tidy_pressed(work, frame, REDDO2D_TREE_EVENT, "step", MOD_CONTROL);
    cli_check(!tidy_held(REDDO2D_TREE_EVENT, "step") && tidy_held(REDDO2D_TREE_EVENT, "jump") &&
                  (shown_read().picked_row == tree_row_found(REDDO2D_TREE_EVENT, "jump")),
              "Ctrl takes the first row out, and the other one shows its properties");
    (void)tidy_pressed(work, frame, REDDO2D_TREE_EVENT, "jump", MOD_CONTROL);
    cli_check(!tidy_held(REDDO2D_TREE_EVENT, "jump") && (shown_read().picked_row == REDDO2D_NONE) &&
                  (shown_read().tree_edit.actions == 0u),
              "Ctrl on the last row leaves no selection");
    (void)tidy_pressed(work, frame, REDDO2D_TREE_BONE, "arm", 0u);
    (void)tidy_pressed(work, frame, REDDO2D_TREE_BONE, "leg", MOD_SHIFT);
    cli_check(tidy_held(REDDO2D_TREE_BONE, "arm") && tidy_held(REDDO2D_TREE_SLOT, "sleeve") &&
                  tidy_held(REDDO2D_TREE_BONE, "leg") && !tidy_held(REDDO2D_TREE_BONE, "root") &&
                  !tidy_held(REDDO2D_TREE_EVENT, "step"),
              "Shift selects each row between the two");
    (void)tidy_pressed(work, frame, REDDO2D_TREE_BONE, "root", MOD_SHIFT);
    cli_check(tidy_held(REDDO2D_TREE_BONE, "arm") && tidy_held(REDDO2D_TREE_BONE, "root") &&
                  !tidy_held(REDDO2D_TREE_SLOT, "sleeve") && !tidy_held(REDDO2D_TREE_BONE, "leg"),
              "another Shift press goes from the same first row");
    (void)tidy_pressed(work, frame, REDDO2D_TREE_EVENT, "step", 0u);
    (void)tidy_pressed(work, frame, REDDO2D_TREE_EVENT, "jump", MOD_CONTROL);
    (void)key_typed(work, frame, "F2");
    const int first = loom_asks(R2D_SKELETON_TREE_RENAME, "step");
    (void)field_typed(work, frame, "hop");
    (void)key_typed(work, frame, "Enter");
    const int second = loom_asks(R2D_SKELETON_TREE_RENAME, "jump");
    (void)field_typed(work, frame, "leap");
    (void)key_typed(work, frame, "Enter");
    cli_check(first && second && loom_closed() && view_holds(key, "event hop\nevent leap\n") &&
                  tidy_held(REDDO2D_TREE_EVENT, "hop") && tidy_held(REDDO2D_TREE_EVENT, "leap"),
              "F2 asks for each of two selected events, and both stay the selection under their new names");
    (void)key_typed(work, frame, "Escape");
    cli_check(!tidy_held(REDDO2D_TREE_EVENT, "hop") && (shown_read().picked_row == REDDO2D_NONE),
              "Escape ends the selection");
    arm_undone(work, frame, key);
    arm_undone(work, frame, key);
    (void)pressed(work, frame, R2D_SKELETONVIEW_MODE);
    EMBED_CALL(r2d_skeleton_editor.closed, R2dSkeletonEditorCfg, .key = key);
}

static void tree_edit_checked(Work *work, const WindowFrame *frame)
{
    file_written("skel/loom.skeleton", s_loom);
    char key_text[NAME_MAX_LEN];
    const char *const key = view_opened("skel/loom.skeleton", key_text);
    (void)EMBED_CALL(r2d_skeleton_editor.opened, R2dSkeletonEditorCfg, .key = key);
    baked("skel/loom.skeleton", s_loom, 1ULL);
    (void)editor_stepped(key, "skel/loom.skeleton");
    (void)pressed(work, frame, R2D_SKELETONVIEW_MODE);
    tree_renamed_checked(work, frame, key);
    tree_deleted_checked(work, frame, key);
    tree_duplicated_checked(work, frame, key);
    (void)loom_pressed(work, frame, REDDO2D_TREE_ANIMATION, "wave", 2u);
    (void)field_typed(work, frame, "swing");
    cli_check(
        (key_typed(work, frame, "Enter") == (int)WORK_EDITED) && view_holds(key, "animation swing\n") &&
            (shown_read().mode == R2D_SKELETON_EDITOR_ANIMATE) && (shown_read().span != NULL) &&
            cellul.eq(&(CatenaFinitaCfg){.src = shown_read().span->name, .other = "swing", .cap = REDDO2D_CHAIN_BYTES}),
        "the active animation stays active under its new name");
    (void)key_typed(work, frame, "Delete");
    cli_check(loom_asks(R2D_SKELETON_TREE_DELETE, "swing") && (key_typed(work, frame, "Enter") == (int)WORK_EDITED) &&
                  !view_holds(key, "animation"),
              "Delete deletes the animation");
    arm_undone(work, frame, key);
    arm_undone(work, frame, key);
    (void)pressed(work, frame, R2D_SKELETONVIEW_MODE);
    EMBED_CALL(r2d_skeleton_editor.closed, R2dSkeletonEditorCfg, .key = key);
}

// the bits of the slots with a selected attachment
static unsigned long long slot_picks(void)
{
    const R2dSkeletonEditorShown shown = shown_read();
    return (shown.slot_picks != NULL) ? shown.slot_picks[0] : 0ULL;
}

// The workflow of Create in Spine. With the parent bone and attachments selected, a press takes the slots of the
// attachments to a new bone with the name of the first `slot`. Each attachment stays in its place, also from another
// bone than the parent. The drag gives the length, and one undo takes back all of it
static void slotted_checked(Work *work, const WindowFrame *frame)
{
    static const char s_cabinet[] = "skeleton cabinet\n"
                                    "x -8\n"
                                    "y -8\n"
                                    "size 16 16\n"
                                    "fps 2\n"
                                    "bone root\n"
                                    "bone root.left x -4\n"
                                    "bone root.right x 4 rotation 180\n"
                                    "slot root.left.body attachment body\n"
                                    "slot root.right.plate attachment plate\n"
                                    "slot root.right.zone attachment zone\n"
                                    "skin default\n"
                                    "attachment root.left.body.body region x 0 y 0 width 6 height 6\n"
                                    "rect -3 -3 6 6 color ff0000ff\n"
                                    "end\n"
                                    "attachment root.right.plate.plate region x 0 y 0 width 6 height 6\n"
                                    "rect -3 -3 6 6 color 00ff00ff\n"
                                    "end\n"
                                    "attachment root.right.zone.zone boundingbox\n"
                                    "vertices 0 3 3 3 0 6\n"
                                    "end\n"
                                    "end\n";
    file_written("skel/cabinet.skeleton", s_cabinet);
    char key_text[NAME_MAX_LEN];
    const char *const key = view_opened("skel/cabinet.skeleton", key_text);
    (void)EMBED_CALL(r2d_skeleton_editor.opened, R2dSkeletonEditorCfg, .key = key);
    baked("skel/cabinet.skeleton", s_cabinet, 1ULL);
    (void)editor_stepped(key, "skel/cabinet.skeleton");
    EMBED_CALL(r2d_skeleton_editor.picked, R2dSkeletonEditorCfg, .tool = R2D_SKELETON_TOOL_CREATE,
               .axes = REDDO2D_AXES_LOCAL);
    (void)pressed(work, frame, R2D_SKELETONVIEW_ROWS + tree_row_found(REDDO2D_TREE_BONE, "root"));
    row_added(work, frame, tree_row_found(REDDO2D_TREE_ATTACHMENT, "plate"));
    row_added(work, frame, tree_row_found(REDDO2D_TREE_ATTACHMENT, "body"));
    row_added(work, frame, tree_row_found(REDDO2D_TREE_ATTACHMENT, "zone"));
    (void)editor_stepped(key, "skel/cabinet.skeleton");
    cli_check((slot_picks() == 7ULL) && (arm_picks() == 1ULL), "the parent and the attachments are the selection");
    cli_check((arm_pressed(work, frame, 0.0f, -6.0f, 0u) == WORK_EDITED) &&
                  view_holds(key, "bone root.right x 4 rotation 180\nbone root.plate x 0 y -6\n") &&
                  view_holds(key, "slot root.plate.body attachment body\nslot root.plate.plate attachment plate\n"
                                  "slot root.plate.zone attachment zone\n"),
              "a press with Create takes the slots to a new bone with the name of the first `slot`");
    cli_check(view_holds(key, "root.plate.body.body region x -4 y 6 width 6 height 6\n") &&
                  view_holds(key, "root.plate.plate.plate region x 4 y 6 width 6 height 6 rotation -180\n") &&
                  view_holds(key, "root.plate.zone.zone boundingbox\nvertices 4 3 1 3 4 0\n"),
              "each attachment stays in its place, from the bone that it was on");
    cli_check((arm_moved(work, frame, 0.0f, -3.0f) == WORK_EDITED) &&
                  view_holds(key, "bone root.plate x 0 y -6 rotation 90 length 3\n") &&
                  view_holds(key, "root.plate.body.body region x 6 y 4 width 6 height 6 rotation -90\n"),
              "the drag points the new bone, and its attachments stay");
    Position cursor = {0ULL, 0ULL};
    cli_check(EMBED_CALL(view_cursor_table.cursor, ViewCursorCfg, .key = key, .cursor = &cursor) &&
                  (cursor.line == 8ULL),
              "the new bone is the selection");
    arm_undone(work, frame, key);
    cli_check(view_holds(key, s_cabinet), "one undo takes back the bone, the slots and the attachments");
    EMBED_CALL(r2d_skeleton_editor.closed, R2dSkeletonEditorCfg, .key = key);
}

// Pixels of Spine. While it is on, a drag puts a region at whole and half pixels, alone and with another region. A
// number field does the same, and a bone keeps each place
static void pixels_checked(Work *work, const WindowFrame *frame)
{
    static const char s_tiles[] = "skeleton tiles\n"
                                  "x -8\n"
                                  "y -8\n"
                                  "size 16 16\n"
                                  "fps 2\n"
                                  "bone root\n"
                                  "slot root.one attachment one\n"
                                  "slot root.two attachment two\n"
                                  "skin default\n"
                                  "attachment root.one.one region x -4 y 0 width 4 height 4\n"
                                  "rect -2 -2 4 4 color ff0000ff\n"
                                  "end\n"
                                  "attachment root.two.two region x 4 y 0 width 4 height 4\n"
                                  "rect -2 -2 4 4 color 00ff00ff\n"
                                  "end\n"
                                  "end\n";
    file_written("skel/tiles.skeleton", s_tiles);
    char key_text[NAME_MAX_LEN];
    const char *const key = view_opened("skel/tiles.skeleton", key_text);
    (void)EMBED_CALL(r2d_skeleton_editor.opened, R2dSkeletonEditorCfg, .key = key);
    baked("skel/tiles.skeleton", s_tiles, 1ULL);
    (void)editor_stepped(key, "skel/tiles.skeleton");
    EMBED_CALL(r2d_skeleton_editor.picked, R2dSkeletonEditorCfg, .tool = REDDO2D_TOOL_TRANSLATE,
               .axes = REDDO2D_AXES_LOCAL);
    cli_check((pressed(work, frame, R2D_SKELETONVIEW_PIXELS) == (int)WORK_TAKEN) && shown_read().pixels,
              "the toolbar turns Pixels on");
    (void)arm_pressed(work, frame, -4.0f, 1.0f, 0u);
    (void)arm_moved(work, frame, -2.7f, 1.1f);
    cli_check(view_holds(key, "one.one region x -2.5 y 0 width 4 height 4\n"),
              "with Pixels a drag puts a region at a whole or a half pixel");
    arm_undone(work, frame, key);
    row_added(work, frame, tree_row_found(REDDO2D_TREE_ATTACHMENT, "two"));
    (void)arm_pressed(work, frame, -4.0f, 1.0f, 0u);
    (void)arm_moved(work, frame, -2.7f, 1.1f);
    cli_check(view_holds(key, "one.one region x -2.5 y 0 ") && view_holds(key, "two.two region x 5.5 y 0 "),
              "with Pixels a drag puts each selected region at a whole or a half pixel");
    arm_undone(work, frame, key);
    (void)pressed(work, frame, R2D_SKELETONVIEW_ROWS + tree_row_found(REDDO2D_TREE_ATTACHMENT, "one"));
    (void)editor_stepped(key, "skel/tiles.skeleton");
    (void)pressed(work, frame, R2D_SKELETONVIEW_VALUES + 1u);
    (void)field_typed(work, frame, "1.8");
    (void)key_typed(work, frame, "Enter");
    cli_check(view_holds(key, "one.one region x 2 y 0 "), "with Pixels a number field rounds the place of a region");
    arm_undone(work, frame, key);
    (void)pressed(work, frame, R2D_SKELETONVIEW_ROWS + tree_row_found(REDDO2D_TREE_BONE, "root"));
    (void)editor_stepped(key, "skel/tiles.skeleton");
    (void)pressed(work, frame, R2D_SKELETONVIEW_VALUES + 1u);
    (void)field_typed(work, frame, "1.8");
    (void)key_typed(work, frame, "Enter");
    cli_check(view_holds(key, "bone root x 1.8"), "Pixels leaves the place of a bone as it is");
    arm_undone(work, frame, key);
    (void)pressed(work, frame, R2D_SKELETONVIEW_PIXELS);
    cli_check(!shown_read().pixels, "a second press turns Pixels off");
    EMBED_CALL(r2d_skeleton_editor.closed, R2dSkeletonEditorCfg, .key = key);
}

// the pointer moved to the place x, y of the pose with no press
static void arm_pointed(Work *work, const WindowFrame *frame, float x, float y)
{
    const Rect box = arm_box(frame);
    EMBED_CALL(window_work.pointed, WorkCfg, .work = work, .frame = frame, .x = arm_pixel(box, x),
               .y = arm_row(box, y));
}

// The viewport options of Spine. With selection off, a press passes over a bone, an image or a `boundingbox`, and the
// tree still selects it. With visibility off, the frame has no image, and a hidden bone shows under the pointer. A
// name tag has the number of its row, and a press on it selects the item
static void options_checked(Work *work, const WindowFrame *frame)
{
    static const char s_stand[] = "skeleton stand\n"
                                  "x -8\n"
                                  "y -8\n"
                                  "size 16 16\n"
                                  "fps 2\n"
                                  "bone root x -6 y -6 length 4\n"
                                  "slot root.top attachment top\n"
                                  "slot root.area attachment area\n"
                                  "skin default\n"
                                  "attachment root.top.top region x 8 y 8 width 4 height 4\n"
                                  "rect -2 -2 4 4 color ff0000ff\n"
                                  "end\n"
                                  "attachment root.area.area boundingbox\n"
                                  "vertices 0 9 3 9 3 12 0 12\n"
                                  "end\n"
                                  "end\n";
    file_written("skel/stand.skeleton", s_stand);
    char key_text[NAME_MAX_LEN];
    const char *const key = view_opened("skel/stand.skeleton", key_text);
    (void)EMBED_CALL(r2d_skeleton_editor.opened, R2dSkeletonEditorCfg, .key = key);
    baked("skel/stand.skeleton", s_stand, 1ULL);
    (void)editor_stepped(key, "skel/stand.skeleton");
    EMBED_CALL(r2d_skeleton_editor.picked, R2dSkeletonEditorCfg, .tool = REDDO2D_TOOL_TRANSLATE,
               .axes = REDDO2D_AXES_LOCAL);
    const unsigned int bones = R2D_SKELETONVIEW_OPTIONS;
    const unsigned int images = bones + R2D_SKELETON_OPTION_COLUMNS;
    const unsigned int others = images + R2D_SKELETON_OPTION_COLUMNS;
    int x = 0;
    int y = 0;
    cli_check(part_found(work, frame, bones, &x, &y) &&
                  part_found(work, frame, others + R2D_SKELETON_OPTION_NAME, &x, &y),
              "the viewport shows the buttons of its options");
    // the selection of each kind
    (void)pressed(work, frame, bones + R2D_SKELETON_OPTION_SELECT);
    (void)arm_pressed(work, frame, -4.0f, -6.0f, 0u);
    EMBED_CALL(window_work.released, WorkCfg, .work = work, .frame = frame);
    cli_check(arm_picks() == 0ULL, "with the selection of bones off, a press passes over a bone");
    (void)pressed(work, frame, R2D_SKELETONVIEW_ROWS + tree_row_found(REDDO2D_TREE_BONE, "root"));
    cli_check(arm_picks() == 1ULL, "with the selection of bones off, the tree still selects a bone");
    EMBED_CALL(r2d_skeleton_bones.cleared, R2dSkeletonEditorCfg, .key = NULL);
    (void)pressed(work, frame, bones + R2D_SKELETON_OPTION_SELECT);
    (void)arm_pressed(work, frame, -4.0f, -6.0f, 0u);
    EMBED_CALL(window_work.released, WorkCfg, .work = work, .frame = frame);
    cli_check(arm_picks() == 1ULL, "with the selection of bones on, a press selects a bone");
    EMBED_CALL(r2d_skeleton_bones.cleared, R2dSkeletonEditorCfg, .key = NULL);
    (void)pressed(work, frame, images + R2D_SKELETON_OPTION_SELECT);
    (void)arm_pressed(work, frame, 2.0f, 2.0f, 0u);
    EMBED_CALL(window_work.released, WorkCfg, .work = work, .frame = frame);
    cli_check(shown_read().shape_slot == REDDO2D_NONE,
              "with the selection of images off, a press passes over a region");
    (void)pressed(work, frame, images + R2D_SKELETON_OPTION_SELECT);
    EMBED_CALL(r2d_skeleton_bones.cleared, R2dSkeletonEditorCfg, .key = NULL);
    (void)pressed(work, frame, others + R2D_SKELETON_OPTION_SELECT);
    (void)arm_pressed(work, frame, -3.0f, 6.0f, 0u);
    EMBED_CALL(window_work.released, WorkCfg, .work = work, .frame = frame);
    cli_check(shown_read().shape_slot == REDDO2D_NONE,
              "with the selection of the others off, a press passes over a bounding box");
    (void)pressed(work, frame, others + R2D_SKELETON_OPTION_SELECT);
    // the visibility of images and bones
    (void)pressed(work, frame, images + R2D_SKELETON_OPTION_SHOW);
    (void)editor_stepped(key, "skel/stand.skeleton");
    unsigned int regions = 0u;
    const R2dSkeletonEditorShown bare = shown_read();
    for (unsigned int at = 0u; at < bare.outline_count; at += 1u)
    {
        const Reddo2dBakeOutline *const outline = &bare.outlines[at];
        regions += ((outline->attachment != REDDO2D_NONE) && (outline->type == REDDO2D_ATTACHMENT_REGION)) ? 1u : 0u;
    }
    cli_check(regions == 0u, "with the visibility of images off, the viewport shows no region");
    // the frame has no image now, and the viewport still shows the bone and the outline
    EMBED_CALL(r2d_skeleton_bones.cleared, R2dSkeletonEditorCfg, .key = NULL);
    cli_check(bare.framed && (bare.frame->width == 0u) && (bare.outline_count != 0u),
              "a frame with no image is on show with its outlines");
    (void)arm_pressed(work, frame, -4.0f, -6.0f, 0u);
    EMBED_CALL(window_work.released, WorkCfg, .work = work, .frame = frame);
    cli_check(arm_picks() == 1ULL, "a press selects a bone in a frame with no image");
    cli_check(part_found(work, frame, R2D_SKELETONVIEW_VIEWPORT, &x, &y),
              "the pointer finds the viewport of a frame with no image");
    EMBED_CALL(r2d_skeleton_bones.cleared, R2dSkeletonEditorCfg, .key = NULL);
    (void)pressed(work, frame, images + R2D_SKELETON_OPTION_SHOW);
    (void)editor_stepped(key, "skel/stand.skeleton");
    (void)pressed(work, frame, bones + R2D_SKELETON_OPTION_SHOW);
    arm_pointed(work, frame, 6.0f, -6.0f);
    cli_check(shown_read().bone_hovered == 0ULL, "a hidden bone stays hidden with the pointer off it");
    arm_pointed(work, frame, -4.0f, -6.0f);
    cli_check(shown_read().bone_hovered == 6ULL, "a hidden bone shows while the pointer is on it");
    (void)pressed(work, frame, bones + R2D_SKELETON_OPTION_SHOW);
    cli_check(shown_read().bone_hovered == 0ULL, "with the bones on show, no bone counts as hidden");
    // the name tags of each kind
    EMBED_CALL(r2d_skeleton_bones.cleared, R2dSkeletonEditorCfg, .key = NULL);
    cli_check(shown_read().tag_count == 0u, "the viewport shows no name tag at the start");
    (void)pressed(work, frame, bones + R2D_SKELETON_OPTION_NAME);
    cli_check(shown_read().tag_count == 1u, "the name tag of the bone shows");
    (void)pressed(work, frame, images + R2D_SKELETON_OPTION_NAME);
    (void)pressed(work, frame, others + R2D_SKELETON_OPTION_NAME);
    cli_check(shown_read().tag_count == 3u, "each kind shows its name tags");
    const unsigned int tag = R2D_SKELETONVIEW_TAGS + tree_row_found(REDDO2D_TREE_ATTACHMENT, "top");
    cli_check(part_found(work, frame, tag, &x, &y), "the pointer finds the name tag of a region");
    (void)pressed(work, frame, tag);
    cli_check(shown_read().shape_slot == 0u, "a press on a name tag selects its item");
    (void)pressed(work, frame, bones + R2D_SKELETON_OPTION_NAME);
    (void)pressed(work, frame, images + R2D_SKELETON_OPTION_NAME);
    (void)pressed(work, frame, others + R2D_SKELETON_OPTION_NAME);
    cli_check(view_holds(key, s_stand), "the options leave the text as it is");
    EMBED_CALL(r2d_skeleton_editor.closed, R2dSkeletonEditorCfg, .key = key);
}

// The press on the end of the handle `at` from 1, and the move from there by `x`, `y` in the units of the pose. An undo
// comes after it (arm_undone)
static void handle_dragged(Work *work, const WindowFrame *frame, unsigned int at, float x, float y)
{
    const R2dSkeletonEditorShown shown = shown_read();
    if (shown.handles == NULL)
    {
        cli_check(0, "the viewport shows the handles");
        return;
    }
    // a handle is 56 pixels long, at the zoom of 8
    const float end[2] = {shown.handles[0] + (7.0f * shown.handles[2u * at]) - 8.0f,
                          shown.handles[1] + (7.0f * shown.handles[(2u * at) + 1u]) - 8.0f};
    (void)arm_pressed(work, frame, end[0], end[1], 0u);
    (void)arm_moved(work, frame, end[0] + x, end[1] + y);
}

// The handles of Spine. A drag from the X or the Y handle of Translate and Scale changes that axis alone. It does so
// for a bone and for a region. A handle of Shear turns its axis, and Rotate has none
static void handles_checked(Work *work, const WindowFrame *frame)
{
    static const char s_grip[] = "skeleton grip\n"
                                 "x -8\n"
                                 "y -8\n"
                                 "size 16 16\n"
                                 "fps 2\n"
                                 "bone root x -4 y -4 length 2\n"
                                 "bone root.arm x 1 y 1 rotation 90 length 2\n"
                                 "slot root.tile attachment tile\n"
                                 "skin default\n"
                                 "attachment root.tile.tile region x 2 y 2 width 4 height 4\n"
                                 "rect -2 -2 4 4 color ff0000ff\n"
                                 "end\n"
                                 "end\n";
    file_written("skel/grip.skeleton", s_grip);
    char key_text[NAME_MAX_LEN];
    const char *const key = view_opened("skel/grip.skeleton", key_text);
    (void)EMBED_CALL(r2d_skeleton_editor.opened, R2dSkeletonEditorCfg, .key = key);
    baked("skel/grip.skeleton", s_grip, 1ULL);
    (void)editor_stepped(key, "skel/grip.skeleton");
    EMBED_CALL(r2d_skeleton_editor.picked, R2dSkeletonEditorCfg, .tool = REDDO2D_TOOL_ROTATE,
               .axes = REDDO2D_AXES_PARENT);
    (void)pressed(work, frame, R2D_SKELETONVIEW_ROWS + tree_row_found(REDDO2D_TREE_BONE, "root"));
    (void)editor_stepped(key, "skel/grip.skeleton");
    cli_check(shown_read().handles == NULL, "Rotate shows no handles");
    EMBED_CALL(r2d_skeleton_editor.picked, R2dSkeletonEditorCfg, .tool = REDDO2D_TOOL_TRANSLATE,
               .axes = REDDO2D_AXES_PARENT);
    handle_dragged(work, frame, 1u, 2.0f, 1.0f);
    cli_check(view_holds(key, "bone root x -2 y -4 length 2\n"),
              "the X handle of Translate moves a bone along X alone");
    arm_undone(work, frame, key);
    handle_dragged(work, frame, 2u, 2.0f, 1.0f);
    cli_check(view_holds(key, "bone root x -4 y -3 length 2\n"),
              "the Y handle of Translate moves a bone along Y alone");
    arm_undone(work, frame, key);
    (void)pressed(work, frame, R2D_SKELETONVIEW_ROWS + tree_row_found(REDDO2D_TREE_BONE, "arm"));
    (void)editor_stepped(key, "skel/grip.skeleton");
    EMBED_CALL(r2d_skeleton_editor.picked, R2dSkeletonEditorCfg, .tool = REDDO2D_TOOL_TRANSLATE,
               .axes = REDDO2D_AXES_LOCAL);
    handle_dragged(work, frame, 1u, 2.0f, 1.0f);
    cli_check(view_holds(key, "bone root.arm x 1 y 2 rotation 90 length 2\n"),
              "in Local the X handle moves a bone the way that it points");
    arm_undone(work, frame, key);
    EMBED_CALL(r2d_skeleton_editor.picked, R2dSkeletonEditorCfg, .tool = REDDO2D_TOOL_SCALE,
               .axes = REDDO2D_AXES_WORLD);
    handle_dragged(work, frame, 1u, 1.0f, 7.0f);
    cli_check(view_holds(key, "bone root.arm x 1 y 1 rotation 90 length 2 scaleX 2 scaleY 1\n"),
              "the X handle of Scale scales the axis X of the bone alone");
    arm_undone(work, frame, key);
    EMBED_CALL(r2d_skeleton_editor.picked, R2dSkeletonEditorCfg, .tool = REDDO2D_TOOL_SHEAR,
               .axes = REDDO2D_AXES_LOCAL);
    handle_dragged(work, frame, 2u, 0.0f, 1.0f);
    cli_check(view_holds(key, " shearY ") && !view_holds(key, " shearX "), "the Y handle of Shear turns the axis Y");
    arm_undone(work, frame, key);
    EMBED_CALL(r2d_skeleton_editor.picked, R2dSkeletonEditorCfg, .tool = REDDO2D_TOOL_TRANSLATE,
               .axes = REDDO2D_AXES_PARENT);
    (void)pressed(work, frame, R2D_SKELETONVIEW_ROWS + tree_row_found(REDDO2D_TREE_ATTACHMENT, "tile"));
    (void)editor_stepped(key, "skel/grip.skeleton");
    handle_dragged(work, frame, 1u, 2.0f, 1.0f);
    cli_check(view_holds(key, "tile.tile region x 4 y 2 width 4 height 4\n"),
              "the X handle of Translate moves a region along X alone");
    arm_undone(work, frame, key);
    row_added(work, frame, tree_row_found(REDDO2D_TREE_BONE, "arm"));
    (void)editor_stepped(key, "skel/grip.skeleton");
    handle_dragged(work, frame, 1u, 2.0f, 1.0f);
    cli_check(view_holds(key, "bone root.arm x 3 y 1 rotation 90 length 2\n") &&
                  view_holds(key, "tile.tile region x 4 y 2 width 4 height 4\n"),
              "the X handle moves each selected thing along X alone");
    arm_undone(work, frame, key);
    EMBED_CALL(r2d_skeleton_editor.closed, R2dSkeletonEditorCfg, .key = key);
}

// the checkers and the gradient of the background clear, so that the checks find the plain well
static void ground_cleared(void)
{
    for (unsigned int at = R2D_SKELETON_GROUND_CHECKERS; at < R2D_SKELETON_GROUNDS; at += 1u)
    {
        (void)EMBED_CALL(r2d_skeleton_ground.put, R2dSkeletonGroundCfg, .at = at, .text = "00000000", .length = 8ULL);
    }
}

// whether the camera of the viewport has the zoom `zoom`, with the place `x`, `y` of the frame at the middle
static int camera_at(float zoom, float x, float y)
{
    const R2dSkeletonCamera camera = shown_read().camera;
    return near(camera.zoom, zoom) && near(camera.x, x) && near(camera.y, y);
}

// 1 where a pixel of `box` has the orange of the rectangle of the Outline pane
static int outline_orange(const Raster *raster, Rect box, const Palette *palette)
{
    int found = 0;
    for (int at = 0; !found && (at < (box.width * box.height)); at += 1)
    {
        found = pixel_at(raster, box.x + (at % box.width), box.y + (at / box.width)) == palette->dot_stopping;
    }
    return found;
}

// 1 where the camera of the Outline pane is at `zoom`, with the place `x`, `y` at its middle
static int outline_at(float zoom, float x, float y)
{
    const R2dSkeletonCamera camera = shown_read().outline.camera;
    return near(camera.zoom, zoom) && near(camera.x, x) && near(camera.y, y);
}

// The Outline view of Spine over the skeleton of camera_checked, a frame of 16 by 16. Its camera is not that of the
// viewport. A click centers the viewport, and the rectangle goes after its time
static void outline_pane_checked(Raster *raster, Work *work, const WindowFrame *frame, const Palette *palette)
{
    EMBED_CALL(r2d_skeleton_panes.turned, R2dSkeletonEditorCfg, .at = R2D_SKELETON_PANE_OUTLINE);
    const unsigned int first = R2D_SKELETONVIEW_PANE(R2D_SKELETON_PANE_OUTLINE);
    int left = 0;
    int top = 0;
    const int found = part_found(work, frame, first + R2D_SKELETONVIEW_OUTLINE_FRAME, &left, &top);
    cli_check(found && (shown_read().outline.camera.zoom == 0.0f), "the Outline pane opens with the whole frame");
    (void)pressed(work, frame, (int)(first + R2D_SKELETONVIEW_OUTLINE_ACTUAL));
    cli_check(outline_at(1.0f, 8.0f, 8.0f) && (shown_read().camera.zoom == 0.0f),
              "a button of the pane puts its zoom at 100%, and the viewport stays");
    (void)EMBED_CALL(window_work.right_press, WorkCfg, .work = work, .frame = frame,
                     .index = first + R2D_SKELETONVIEW_OUTLINE_FRAME, .x = left + 40, .y = top + 40);
    (void)moved_to(work, frame, left + 44, top + 32, 0u);
    EMBED_CALL(window_work.released, WorkCfg, .work = work, .frame = frame);
    cli_check(outline_at(1.0f, 4.0f, 16.0f) && (shown_read().camera.zoom == 0.0f),
              "a drag with the right button pans the pane alone");
    (void)EMBED_CALL(window_work.wheel, WorkCfg, .work = work, .frame = frame, .x = left + 40, .y = top + 40,
                     .rows = -1);
    cli_check(near(shown_read().outline.camera.zoom, 2.0f) && (shown_read().camera.zoom == 0.0f),
              "the wheel over the pane zooms the pane alone");
    (void)pressed(work, frame, (int)(first + R2D_SKELETONVIEW_OUTLINE_FIT));
    cli_check(shown_read().outline.camera.zoom == 0.0f, "the other button fits the skeleton in the pane");
    toast_gone(NULL);
    // the viewport shows less than the pane. The zoom stays, and the left edge of the pane stands outside the frame
    EMBED_CALL(r2d_skeleton_camera.placed, R2dSkeletonEditorCfg, .zoom = 64.0f, .x = 8.0f, .y = 8.0f);
    (void)EMBED_CALL(window_work.press, WorkCfg, .work = work, .frame = frame,
                     .index = first + R2D_SKELETONVIEW_OUTLINE_FRAME, .x = left, .y = top + 120);
    EMBED_CALL(window_work.released, WorkCfg, .work = work, .frame = frame);
    const R2dSkeletonEditorShown clicked = shown_read();
    cli_check(clicked.outline.shines && near(clicked.camera.zoom, 64.0f) && (clicked.camera.x < 0.0f),
              "a click in the pane centers the viewport there, and the rectangle shows");
    const Rect box = {left, top, 340, 240};
    drawn(raster, work, frame, palette);
    const int orange = outline_orange(raster, box, palette);
    const unsigned long long end = EMBED_CALL(r2d_skeleton_editor.deadline_ms, R2dSkeletonEditorCfg, .key = NULL);
    (void)EMBED_CALL(r2d_skeleton_editor.step, R2dSkeletonEditorCfg, .now_ms = end);
    drawn(raster, work, frame, palette);
    cli_check(orange && !shown_read().outline.shines && !outline_orange(raster, box, palette),
              "the orange rectangle goes after a moment");
    (void)pressed(work, frame, (int)(first + R2D_SKELETONVIEW_OUTLINE_GHOSTING));
    const int off = !shown_read().outline.ghosts;
    (void)pressed(work, frame, (int)(first + R2D_SKELETONVIEW_OUTLINE_GHOSTING));
    cli_check(off && shown_read().outline.ghosts, "the check turns the ghosts of the pane off and on");
    EMBED_CALL(r2d_skeleton_panes.turned, R2dSkeletonEditorCfg, .at = R2D_SKELETON_PANE_OUTLINE);
    EMBED_CALL(r2d_skeleton_camera.placed, R2dSkeletonEditorCfg, .zoom = 0.0f);
}

// Bone scale at 200 with the pointer at the middle `x`, `y` of the viewport. The sides of the long bone there stand 10
// pixels from its middle line, and 5 at 100. The wheel stops at half of each zoom
static void bone_scale_checked(Raster *raster, Work *work, const WindowFrame *frame, const Palette *palette, int x,
                               int y)
{
    EMBED_CALL(r2d_skeleton_camera.placed, R2dSkeletonEditorCfg, .zoom = 64.0f, .x = shown_read().bones[0].x0,
               .y = shown_read().bones[0].y0);
    drawn(raster, work, frame, palette);
    unsigned int changed = 0u;
    static Color s_row[64];
    for (unsigned int at = 0u; at < 64u; at += 1u)
    {
        s_row[at] = pixel_at(raster, x - 32 + (int)at, y - 7);
    }
    EMBED_CALL(r2d_skeleton_size.put, R2dSkeletonSizeCfg, .at = R2D_SKELETON_SIZE_BONE, .value = 200u);
    drawn(raster, work, frame, palette);
    for (unsigned int at = 0u; at < 64u; at += 1u)
    {
        changed += (s_row[at] != pixel_at(raster, x - 32 + (int)at, y - 7)) ? 1u : 0u;
    }
    EMBED_CALL(r2d_skeleton_camera.placed, R2dSkeletonEditorCfg, .zoom = 3.0f, .x = 8.0f, .y = 8.0f);
    (void)EMBED_CALL(window_work.wheel, WorkCfg, .work = work, .frame = frame, .x = x, .y = y, .rows = 1);
    const float lower = shown_read().camera.zoom;
    EMBED_CALL(r2d_skeleton_size.put, R2dSkeletonSizeCfg, .at = R2D_SKELETON_SIZE_BONE, .value = 100u);
    cli_check(changed != 0u, "Bone scale makes the bones larger");
    cli_check(near(lower, 2.5f), "Bone scale moves the zooms of the wheel");
    EMBED_CALL(r2d_skeleton_camera.placed, R2dSkeletonEditorCfg, .zoom = 0.0f);
}

// The background with checkers of white on black, and a gradient of white. Two squares side by side differ, and the
// gradient makes the foot lighter. The text that is no color gives the theme back
static void background_checked(Raster *raster, Work *work, const WindowFrame *frame, const Palette *palette, int x,
                               int y)
{
    static const char *const s_texts[R2D_SKELETON_GROUNDS] = {"000000", "ffffff80", "ffffff00"};
    for (unsigned int at = 0u; at < R2D_SKELETON_GROUNDS; at += 1u)
    {
        const unsigned long long length = (at == 0u) ? 6ULL : 8ULL;
        cli_check(
            EMBED_CALL(r2d_skeleton_ground.put, R2dSkeletonGroundCfg, .at = at, .text = s_texts[at], .length = length),
            "the background takes a color");
    }
    drawn(raster, work, frame, palette);
    unsigned int black = 0u;
    unsigned int light = 0u;
    for (int at = 0; at < 62; at += 1)
    {
        const Color color = pixel_at(raster, x + 200 + at, y - 200) & 0xffffffu;
        black += (color == 0u) ? 1u : 0u;
        light += (color == 0x808080u) ? 1u : 0u;
    }
    cli_check((black == 31u) && (light == 31u), "the checkers are squares of 31 pixels at the size 50");
    (void)EMBED_CALL(r2d_skeleton_ground.put, R2dSkeletonGroundCfg, .at = R2D_SKELETON_GROUND_CHECKERS,
                     .text = "00000000", .length = 8ULL);
    (void)EMBED_CALL(r2d_skeleton_ground.put, R2dSkeletonGroundCfg, .at = R2D_SKELETON_GROUND_GRADIENT,
                     .text = "ffffffff", .length = 8ULL);
    drawn(raster, work, frame, palette);
    cli_check((pixel_at(raster, x + 200, y - 200) & 0xffu) < (pixel_at(raster, x + 200, y + 200) & 0xffu),
              "the gradient grows to the foot");
    cli_check(!EMBED_CALL(r2d_skeleton_ground.put, R2dSkeletonGroundCfg, .at = R2D_SKELETON_GROUND_BACKGROUND,
                          .text = "blue", .length = 4ULL) &&
                  (EMBED_CALL(r2d_skeleton_ground.color, R2dSkeletonGroundCfg, .at = R2D_SKELETON_GROUND_BACKGROUND,
                              .first = 5u) == 5u),
              "a text that is no color gives the color of the theme back");
    ground_cleared();
}

// The drags of Spine that pan and zoom, from the middle `x`, `y` of the viewport. They are those of the left button
// with J and with U, and that of the right button with Ctrl. A release of the key and a blur each end its hold
static void camera_drags_checked(Work *work, const WindowFrame *frame, int x, int y)
{
    cli_check(EMBED_CALL(r2d_skeleton_sheet.setting, R2dSkeletonEditorCfg, .at = R2D_SKELETON_SETTING_MOMENTUM),
              "Pan momentum starts on");
    setting_put(R2D_SKELETON_SETTING_MOMENTUM, 0);
    EMBED_CALL(r2d_skeleton_camera.placed, R2dSkeletonEditorCfg, .zoom = 8.0f, .x = 8.0f, .y = 8.0f);
    r2d_skeletonview_camera_given(KEY_PRESSED_INPUT("J", 0u, 0u));
    (void)key_pressed(work, frame, R2D_SKELETONVIEW_VIEWPORT, x, y, 0u, 1u);
    (void)moved_to(work, frame, x + 16, y - 8, 0u);
    EMBED_CALL(window_work.released, WorkCfg, .work = work, .frame = frame);
    r2d_skeletonview_camera_given(KEY_RELEASED_INPUT("J", 0u));
    cli_check(camera_at(8.0f, 6.0f, 9.0f), "a drag with J down pans the viewport");
    // Pan momentum: the pan of 4 units in 20 milliseconds goes on after its release
    const unsigned long long begun = clock_milliseconds() + 1000ULL;
    setting_put(R2D_SKELETON_SETTING_MOMENTUM, 1);
    for (unsigned int move = 0u; move < 3u; move += 1u)
    {
        // a move is a small whole number, which a float holds
        EMBED_CALL(r2d_skeleton_camera.placed, R2dSkeletonEditorCfg, .zoom = 8.0f, .x = 6.0f - (2.0f * (float)move),
                   .y = 9.0f, .now_ms = begun + (10ULL * move));
    }
    EMBED_CALL(r2d_skeleton_camera.released, R2dSkeletonEditorCfg, .now_ms = begun + 20ULL);
    const unsigned long long due = EMBED_CALL(r2d_skeleton_editor.deadline_ms, R2dSkeletonEditorCfg, .key = NULL);
    (void)EMBED_CALL(r2d_skeleton_editor.step, R2dSkeletonEditorCfg, .key = shown_read().key,
                     .path = "skel/lens.skeleton", .now_ms = begun + 500ULL);
    cli_check((due > begun) && (due < (begun + 100ULL)) && (shown_read().camera.x < 1.0f) &&
                  near(shown_read().camera.y, 9.0f),
              "with Pan momentum on, a fast pan goes on after its release");
    setting_put(R2D_SKELETON_SETTING_MOMENTUM, 0);
    EMBED_CALL(r2d_skeleton_camera.placed, R2dSkeletonEditorCfg, .zoom = 8.0f, .x = 8.0f, .y = 8.0f);
    r2d_skeletonview_camera_given(KEY_PRESSED_INPUT("U", 0u, 0u));
    (void)key_pressed(work, frame, R2D_SKELETONVIEW_VIEWPORT, x + 32, y, 0u, 1u);
    (void)moved_to(work, frame, x + 32, y - 100, 0u);
    EMBED_CALL(window_work.released, WorkCfg, .work = work, .frame = frame);
    // the press is 4 units right of the middle at the zoom 8, and 2 units at the zoom 16
    cli_check(camera_at(16.0f, 10.0f, 8.0f), "a drag up with U down doubles the zoom round the press");
    r2d_skeletonview_camera_given(&(Input){.type = INPUT_BLUR});
    EMBED_CALL(r2d_skeleton_camera.placed, R2dSkeletonEditorCfg, .zoom = 8.0f, .x = 8.0f, .y = 8.0f);
    (void)key_pressed(work, frame, R2D_SKELETONVIEW_VIEWPORT, x + 32, y, 0u, 1u);
    (void)moved_to(work, frame, x + 32, y - 100, 0u);
    EMBED_CALL(window_work.released, WorkCfg, .work = work, .frame = frame);
    cli_check(camera_at(8.0f, 8.0f, 8.0f), "the end of the focus ends the hold of the key");
    const unsigned int tool = shown_read().tool;
    (void)EMBED_CALL(window_work.right_press, WorkCfg, .work = work, .frame = frame, .index = R2D_SKELETONVIEW_VIEWPORT,
                     .x = x, .y = y, .mods = MOD_CONTROL);
    (void)moved_to(work, frame, x, y + 100, MOD_CONTROL);
    EMBED_CALL(window_work.released, WorkCfg, .work = work, .frame = frame);
    cli_check(camera_at(4.0f, 8.0f, 8.0f) && (shown_read().tool == tool),
              "a drag down with the right button and Ctrl halves the zoom, and picks no tool");
    EMBED_CALL(r2d_skeleton_camera.placed, R2dSkeletonEditorCfg, .zoom = 0.0f);
}

// The zoom, the pan and the rulers of Spine. The wheel zooms round the pointer, a drag with the right button pans, and
// a click of it picks the tool before. The slider zooms round the middle, and F frames the selection
static void camera_checked(Raster *raster, Work *work, const WindowFrame *frame, const Palette *palette)
{
    static const char s_lens[] = "skeleton lens\n"
                                 "x -8\n"
                                 "y -8\n"
                                 "size 16 16\n"
                                 "fps 2\n"
                                 "bone root length 4\n";
    file_written("skel/lens.skeleton", s_lens);
    char key_text[NAME_MAX_LEN];
    const char *const key = view_opened("skel/lens.skeleton", key_text);
    (void)EMBED_CALL(r2d_skeleton_editor.opened, R2dSkeletonEditorCfg, .key = key);
    baked("skel/lens.skeleton", s_lens, 1ULL);
    (void)editor_stepped(key, "skel/lens.skeleton");
    EMBED_CALL(r2d_skeleton_editor.picked, R2dSkeletonEditorCfg, .tool = REDDO2D_TOOL_ROTATE,
               .axes = REDDO2D_AXES_PARENT);
    EMBED_CALL(r2d_skeleton_editor.picked, R2dSkeletonEditorCfg, .tool = REDDO2D_TOOL_TRANSLATE,
               .axes = REDDO2D_AXES_PARENT);
    const R2dSkeletonCamera begun = shown_read().camera;
    cli_check((begun.zoom == 0.0f) && near(begun.left, -8.0f) && near(begun.top, -8.0f) && !begun.rulers,
              "a skeleton opens with its whole frame in the viewport and no rulers");
    const Rect box = arm_box(frame);
    const int middle_x = arm_pixel(box, 0.0f);
    const int middle_y = arm_row(box, 0.0f);
    // the pointer 40 pixels right of the middle is on the place 13 of the frame, at the zooms 8 and 10 alike
    (void)EMBED_CALL(window_work.wheel, WorkCfg, .work = work, .frame = frame, .x = middle_x + 40, .y = middle_y,
                     .rows = -1);
    cli_check(camera_at(10.0f, 9.0f, 8.0f), "the wheel up zooms in, and the place under the pointer stays");
    (void)EMBED_CALL(window_work.press, WorkCfg, .work = work, .frame = frame, .index = R2D_SKELETONVIEW_VIEWPORT,
                     .x = middle_x + 10, .y = middle_y);
    (void)moved_to(work, frame, middle_x + 30, middle_y, 0u);
    cli_check(view_holds(key, "bone root length 4 x 2 y 0\n"), "a drag counts in the zoom of the viewport");
    arm_undone(work, frame, key);
    (void)EMBED_CALL(window_work.wheel, WorkCfg, .work = work, .frame = frame, .x = middle_x + 40, .y = middle_y,
                     .rows = 1);
    cli_check(camera_at(8.0f, 8.0f, 8.0f), "the wheel down zooms out the same way");
    setting_put(R2D_SKELETON_SETTING_ZOOM, 0);
    (void)EMBED_CALL(window_work.wheel, WorkCfg, .work = work, .frame = frame, .x = middle_x + 40, .y = middle_y,
                     .rows = -1);
    const int centered = camera_at(10.0f, 8.0f, 8.0f);
    (void)EMBED_CALL(window_work.wheel, WorkCfg, .work = work, .frame = frame, .x = middle_x + 40, .y = middle_y,
                     .rows = 1);
    setting_put(R2D_SKELETON_SETTING_ZOOM, 1);
    cli_check(centered && camera_at(8.0f, 8.0f, 8.0f), "with Zoom to mouse off, the wheel zooms round the middle");
    setting_put(R2D_SKELETON_SETTING_MIDDLE, 1);
    (void)EMBED_CALL(window_work.middle_press, WorkCfg, .work = work, .frame = frame,
                     .index = R2D_SKELETONVIEW_VIEWPORT, .x = middle_x, .y = middle_y);
    (void)moved_to(work, frame, middle_x + 16, middle_y - 8, 0u);
    const int panned = camera_at(8.0f, 6.0f, 9.0f) && !shown_read().bone_boxing;
    (void)moved_to(work, frame, middle_x, middle_y, 0u);
    EMBED_CALL(window_work.released, WorkCfg, .work = work, .frame = frame);
    setting_put(R2D_SKELETON_SETTING_MIDDLE, 0);
    cli_check(panned && camera_at(8.0f, 8.0f, 8.0f), "with Middle mouse pans on, the middle button pans");
    (void)EMBED_CALL(window_work.right_press, WorkCfg, .work = work, .frame = frame, .index = R2D_SKELETONVIEW_VIEWPORT,
                     .x = middle_x, .y = middle_y);
    (void)moved_to(work, frame, middle_x + 16, middle_y - 8, 0u);
    cli_check(camera_at(8.0f, 6.0f, 9.0f), "a drag with the right button pans");
    EMBED_CALL(window_work.released, WorkCfg, .work = work, .frame = frame);
    cli_check(shown_read().tool == REDDO2D_TOOL_TRANSLATE, "a pan picks no tool");
    (void)EMBED_CALL(window_work.right_press, WorkCfg, .work = work, .frame = frame, .index = R2D_SKELETONVIEW_VIEWPORT,
                     .x = middle_x, .y = middle_y);
    (void)moved_to(work, frame, middle_x + 2, middle_y, 0u);
    EMBED_CALL(window_work.released, WorkCfg, .work = work, .frame = frame);
    cli_check((shown_read().tool == REDDO2D_TOOL_ROTATE) && camera_at(8.0f, 6.0f, 9.0f),
              "a click of the right button picks the tool before and pans nothing");
    int x = 0;
    int y = 0;
    const unsigned int slider = R2D_SKELETONVIEW_CAMERA + R2D_SKELETONVIEW_CAMERA_SLIDER;
    const int slides = part_found(work, frame, slider, &x, &y);
    (void)EMBED_CALL(window_work.press, WorkCfg, .work = work, .frame = frame, .index = slider, .x = x, .y = y);
    cli_check(slides && camera_at(64.0f, 6.0f, 9.0f), "the top of the slider is the largest zoom, round the middle");
    (void)moved_to(work, frame, x, y + 400, 0u);
    cli_check(camera_at(0.125f, 6.0f, 9.0f), "the foot of the slider is the smallest zoom");
    EMBED_CALL(window_work.released, WorkCfg, .work = work, .frame = frame);
    // the bone is 4 long from the middle of the frame, and the largest zoom of a frame of the selection is 16
    (void)pressed(work, frame, R2D_SKELETONVIEW_ROWS + tree_row_found(REDDO2D_TREE_BONE, "root"));
    (void)editor_stepped(key, "skel/lens.skeleton");
    cli_check((key_typed(work, frame, "F") == (int)WORK_TAKEN) && camera_at(16.0f, 10.0f, 8.0f),
              "F puts the selected bone in the middle of the viewport");
    (void)key_typed(work, frame, "Escape");
    (void)editor_stepped(key, "skel/lens.skeleton");
    (void)key_typed(work, frame, "F");
    cli_check(shown_read().camera.zoom == 0.0f, "F with no selection shows the whole frame");
    (void)pressed(work, frame, (int)(R2D_SKELETONVIEW_CAMERA + R2D_SKELETONVIEW_CAMERA_RULER));
    const Rect scene = panel_body(frame, R2D_PANEL_SCENE);
    EMBED_CALL(window_work.pointed, WorkCfg, .work = work, .frame = frame, .x = middle_x + 21, .y = middle_y);
    drawn(raster, work, frame, palette);
    const unsigned int over =
        EMBED_CALL(window_work.hit, WorkCfg, .work_read = work, .frame = frame, .x = middle_x, .y = scene.y + 2);
    cli_check(shown_read().camera.rulers && (over != R2D_SKELETONVIEW_VIEWPORT),
              "the button above the slider shows the rulers, and a ruler is no part of the viewport");
    cli_check((pixel_at(raster, middle_x + 21, scene.y + 1) == palette->dot_failed) &&
                  (pixel_at(raster, scene.x + 1, middle_y) == palette->dot_failed),
              "a red line on each ruler shows the place of the pointer");
    EMBED_CALL(window_work.pointed, WorkCfg, .work = work, .frame = frame, .x = -1, .y = -1);
    drawn(raster, work, frame, palette);
    cli_check(pixel_at(raster, middle_x + 21, scene.y + 1) != palette->dot_failed,
              "the red line goes with the pointer off the viewport");
    (void)pressed(work, frame, (int)(R2D_SKELETONVIEW_CAMERA + R2D_SKELETONVIEW_CAMERA_RULER));
    cli_check(!shown_read().camera.rulers, "a second press takes the rulers away");
    (void)key_typed(work, frame, "Mod+F");
    cli_check(camera_at(1.0f, 8.0f, 8.0f), "Ctrl+F puts the zoom at 100% round the middle");
    (void)key_typed(work, frame, "Mod+Shift+F");
    cli_check(shown_read().camera.zoom == 0.0f, "Ctrl+Shift+F fits the skeleton in the viewport");
    outline_pane_checked(raster, work, frame, palette);
    camera_drags_checked(work, frame, middle_x, middle_y);
    bone_scale_checked(raster, work, frame, palette, middle_x, middle_y);
    background_checked(raster, work, frame, palette, middle_x, middle_y);
    EMBED_CALL(r2d_skeleton_editor.closed, R2dSkeletonEditorCfg, .key = key);
}

// A skeleton with bones and no image. The viewport shows its bones, and a press selects one
static void unimaged_checked(Work *work, const WindowFrame *frame)
{
    static const char s_frail[] = "skeleton frail\n"
                                  "x -8\n"
                                  "y -8\n"
                                  "size 16 16\n"
                                  "fps 2\n"
                                  "bone root length 4\n";
    file_written("skel/frail.skeleton", s_frail);
    char key_text[NAME_MAX_LEN];
    const char *const key = view_opened("skel/frail.skeleton", key_text);
    (void)EMBED_CALL(r2d_skeleton_editor.opened, R2dSkeletonEditorCfg, .key = key);
    baked("skel/frail.skeleton", s_frail, 1ULL);
    (void)editor_stepped(key, "skel/frail.skeleton");
    cli_check(shown_read().framed, "a skeleton with no image has a frame on show");
    EMBED_CALL(r2d_skeleton_bones.cleared, R2dSkeletonEditorCfg, .key = NULL);
    (void)arm_pressed(work, frame, 2.0f, 0.0f, 0u);
    EMBED_CALL(window_work.released, WorkCfg, .work = work, .frame = frame);
    cli_check(arm_picks() == 1ULL, "a press selects a bone of a skeleton with no image");
    EMBED_CALL(r2d_skeleton_editor.closed, R2dSkeletonEditorCfg, .key = key);
}

// the thing of the row `name` of the kind `kind` alone in the selection, and then the row `other` with it where it is
// not NULL
static void rows_picked(Work *work, const WindowFrame *frame, unsigned int kind, const char *name, const char *other)
{
    (void)pressed(work, frame, R2D_SKELETONVIEW_ROWS + tree_row_found(kind, name));
    if (other != NULL)
    {
        row_added(work, frame, tree_row_found(kind, other));
    }
}

// Copy and paste of Spine. Two bones take the transforms of two others in the axes Local, and one bone goes to the
// place of another in World. A region takes the transform of another region. Two vertices take the places of two
// others, in the order of the two selections. One undo takes back each paste
static void paste_checked(Work *work, const WindowFrame *frame)
{
    static const char s_limbs[] =
        "skeleton limbs\n"
        "x -8\n"
        "y -8\n"
        "size 16 16\n"
        "fps 2\n"
        "bone root\n"
        "bone root.left x -4 rotation 90\n"
        "bone root.left.tip x 2 scaleX 2\n"
        "bone root.right x 4 rotation 180\n"
        "bone root.right.hand x 3\n"
        "slot root.left.body attachment body\n"
        "slot root.right.plate attachment plate\n"
        "slot root.left.zone attachment zone\n"
        "slot root.right.gate attachment gate\n"
        "skin default\n"
        "attachment root.left.body.body region x 1 y 2 width 2 height 2 rotation 30 scaleX 2\n"
        "rect -1 -1 2 2 color ff0000ff\n"
        "end\n"
        "attachment root.right.plate.plate region x 0 y 0 width 2 height 2\n"
        "rect -1 -1 2 2 color 00ff00ff\n"
        "end\n"
        "attachment root.left.zone.zone boundingbox\n"
        "vertices 0 0 3 0 0 3\n"
        "end\n"
        "attachment root.right.gate.gate boundingbox\n"
        "vertices 0 0 3 0 0 3\n"
        "end\n"
        "end\n";
    file_written("skel/limbs.skeleton", s_limbs);
    char key_text[NAME_MAX_LEN];
    const char *const key = view_opened("skel/limbs.skeleton", key_text);
    (void)EMBED_CALL(r2d_skeleton_editor.opened, R2dSkeletonEditorCfg, .key = key);
    baked("skel/limbs.skeleton", s_limbs, 1ULL);
    (void)editor_stepped(key, "skel/limbs.skeleton");
    EMBED_CALL(r2d_skeleton_editor.picked, R2dSkeletonEditorCfg, .tool = REDDO2D_TOOL_TRANSLATE,
               .axes = REDDO2D_AXES_LOCAL);
    rows_picked(work, frame, REDDO2D_TREE_BONE, "left", "tip");
    cli_check((key_typed(work, frame, "Mod+C") == (int)WORK_TAKEN) && !shown_read().pasting,
              "Ctrl+C copies the selected bones");
    rows_picked(work, frame, REDDO2D_TREE_BONE, "right", "hand");
    cli_check((key_typed(work, frame, "Mod+V") == (int)WORK_TAKEN) && shown_read().pasting &&
                  (key_typed(work, frame, "Escape") == (int)WORK_TAKEN) && !shown_read().pasting &&
                  view_holds(key, s_limbs),
              "Ctrl+V asks for World or Local, and Escape closes the question");
    (void)key_typed(work, frame, "Mod+V");
    cli_check((pressed(work, frame, R2D_SKELETONVIEW_PASTE + R2D_SKELETONVIEW_PASTE_WORLD + 1u) == (int)WORK_EDITED) &&
                  view_holds(key, "bone root.right x -4 rotation 90\nbone root.right.hand x 2 scaleX 2\n") &&
                  !shown_read().pasting,
              "Local gives the two bones the values of the two others, in the order of the hierarchy");
    arm_undone(work, frame, key);
    cli_check(view_holds(key, s_limbs), "one undo takes back the paste onto both");
    rows_picked(work, frame, REDDO2D_TREE_BONE, "tip", NULL);
    (void)key_typed(work, frame, "Mod+C");
    rows_picked(work, frame, REDDO2D_TREE_BONE, "hand", NULL);
    (void)key_typed(work, frame, "Mod+V");
    (void)pressed(work, frame, R2D_SKELETONVIEW_PASTE + R2D_SKELETONVIEW_PASTE_WORLD);
    cli_check(view_holds(key, "bone root.right.hand x 8 y -2 rotation -90 scaleX 2\n"),
              "World puts the bone at the copied place in the world");
    arm_undone(work, frame, key);
    rows_picked(work, frame, REDDO2D_TREE_ATTACHMENT, "body", NULL);
    (void)key_typed(work, frame, "Mod+C");
    rows_picked(work, frame, REDDO2D_TREE_ATTACHMENT, "plate", NULL);
    (void)key_typed(work, frame, "Mod+V");
    (void)pressed(work, frame, R2D_SKELETONVIEW_PASTE + R2D_SKELETONVIEW_PASTE_WORLD + 1u);
    cli_check(view_holds(key, "plate.plate region x 1 y 2 width 2 height 2 rotation 30 scaleX 2\n"),
              "a region takes the transform of another region");
    arm_undone(work, frame, key);
    rows_picked(work, frame, REDDO2D_TREE_ATTACHMENT, "zone", NULL);
    (void)arm_pressed(work, frame, -4.0f, 3.0f, MOD_CONTROL);
    (void)arm_pressed(work, frame, -4.0f, 0.0f, MOD_CONTROL);
    EMBED_CALL(window_work.released, WorkCfg, .work = work, .frame = frame);
    (void)key_typed(work, frame, "Mod+C");
    rows_picked(work, frame, REDDO2D_TREE_ATTACHMENT, "gate", NULL);
    (void)arm_pressed(work, frame, 4.0f, 0.0f, MOD_CONTROL);
    EMBED_CALL(window_work.released, WorkCfg, .work = work, .frame = frame);
    (void)key_typed(work, frame, "Mod+V");
    cli_check(!shown_read().pasting, "another count of vertices takes no paste");
    (void)arm_pressed(work, frame, 1.0f, 0.0f, MOD_CONTROL);
    EMBED_CALL(window_work.released, WorkCfg, .work = work, .frame = frame);
    (void)key_typed(work, frame, "Mod+V");
    (void)pressed(work, frame, R2D_SKELETONVIEW_PASTE + R2D_SKELETONVIEW_PASTE_WORLD + 1u);
    cli_check(view_holds(key, "gate.gate boundingbox\nvertices 3 0 0 0 0 3\n"),
              "vertices take the copied places in the order of the two selections");
    arm_undone(work, frame, key);
    (void)key_typed(work, frame, "Mod+V");
    (void)pressed(work, frame, R2D_SKELETONVIEW_PASTE + R2D_SKELETONVIEW_PASTE_WORLD);
    cli_check(view_holds(key, "gate.gate boundingbox\nvertices 8 -3 8 0 0 3\n"),
              "World puts the vertices at the copied places in the world");
    arm_undone(work, frame, key);
    cli_check(view_holds(key, s_limbs), "one undo takes back the paste of the vertices");
    EMBED_CALL(r2d_skeleton_editor.closed, R2dSkeletonEditorCfg, .key = key);
}

// 1 where the rows of the hierarchy on show are `wanted`: the indent of each, its name and a blank
static int tree_shows(const char *wanted)
{
    const R2dSkeletonEditorShown shown = shown_read();
    char text[CHECK_COPY];
    VerbaLinea line = mmgr_line_over(text, sizeof(text));
    for (unsigned int at = 0u; (at < shown.seen) && (shown.tree[shown.tree_seen[at]].kind != REDDO2D_TREE_GROUP);
         at += 1u)
    {
        mmgr_line_decimal(&line, shown.tree[shown.tree_seen[at]].indent, 1u);
        mmgr_line_put(&line, shown.tree[shown.tree_seen[at]].name);
        mmgr_line_ch(&line, ' ');
    }
    (void)mmgr_line_finish(&line);
    return EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = text, .other = wanted, .cap = CHECK_COPY);
}

// a press on the word `at` of the menu of the filters of the tree, with the modifier keys `mods`
static void filter_pressed(Work *work, const WindowFrame *frame, unsigned int at, unsigned int mods)
{
    (void)key_pressed(work, frame, R2D_SKELETONVIEW_TREE_FILTER + at, 0, 0, mods, 1u);
    EMBED_CALL(window_work.released, WorkCfg, .work = work, .frame = frame);
}

// The filters of the tree. Each type of node leaves its rows, and the slots stand in the draw order with no bones
static void tree_filter_checked(Work *work, const WindowFrame *frame, const char *key)
{
    const unsigned int types = R2D_SKELETONVIEW_TREE_BAR_TYPES;
    const unsigned int button = R2D_SKELETONVIEW_TREE_BAR + R2D_SKELETONVIEW_TREE_BAR_FILTER;
    static const char s_whole[] = "0root 1left 2body 3body 2net 3net 1right 2plate 3plate 2zone 3zone ";
    cli_check(tree_shows(s_whole) && !shown_read().tree_filtering, "with no filter the tree shows each node");
    bar_pressed(work, frame, types + 1u, 1u);
    cli_check(tree_shows("0root 1left 2body 2net 1right 2plate 2zone ") && shown_read().tree_filtering,
              "the button Slots takes the slots out, and their attachments move up");
    bar_pressed(work, frame, types + 1u, 1u);
    bar_pressed(work, frame, types + 2u, 1u);
    const unsigned int body = tree_row_found(REDDO2D_TREE_SLOT, "body");
    cli_check(tree_shows("0root 1left 2body 2net 1right 2plate 2zone ") && (shown_read().tree[body].leads == 0u) &&
                  (shown_read().tree[tree_row_found(REDDO2D_TREE_BONE, "left")].leads == 1u),
              "the button Attachments takes each type of attachment out, and a slot has no arrow then");
    (void)arm_pressed(work, frame, -6.6f, -2.6f, 0u);
    EMBED_CALL(window_work.released, WorkCfg, .work = work, .frame = frame);
    cli_check(shown_read().picked_row == body, "a press on the image then selects its slot");
    bar_pressed(work, frame, types + 2u, 1u);
    bar_pressed(work, frame, types, 1u);
    cli_check(tree_shows("0zone 1zone 0net 1net 0plate 1plate 0body 1body ") &&
                  !tidy_seen(REDDO2D_TREE_GROUP, "Draw Order") && tidy_seen(REDDO2D_TREE_GROUP, "Skins"),
              "with the bones out, the slots stand in the draw order and Draw Order goes");
    (void)tidy_pressed(work, frame, REDDO2D_TREE_SLOT, "zone", 0u);
    (void)tidy_pressed(work, frame, REDDO2D_TREE_SLOT, "plate", MOD_SHIFT);
    cli_check(tidy_led(REDDO2D_TREE_SLOT, "zone") && tidy_led(REDDO2D_TREE_SLOT, "net") &&
                  tidy_led(REDDO2D_TREE_SLOT, "plate") && !tidy_led(REDDO2D_TREE_SLOT, "body"),
              "Shift selects the rows between the two as they stand on show");
    int from_x = 0;
    int from_y = 0;
    int to_x = 0;
    int to_y = 0;
    const unsigned int from = R2D_SKELETONVIEW_ROWS + body;
    (void)part_found(work, frame, from, &from_x, &from_y);
    (void)part_found(work, frame, R2D_SKELETONVIEW_ROWS + tree_row_found(REDDO2D_TREE_SLOT, "net"), &to_x, &to_y);
    (void)key_pressed(work, frame, from, from_x, from_y, 0u, 1u);
    platform_paused(DRAG_WAIT_MS);
    (void)moved_to(work, frame, to_x, to_y, 0u);
    EMBED_CALL(window_work.released, WorkCfg, .work = work, .frame = frame);
    cli_check(view_holds(key, "slot root.left.net attachment net\nslot root.left.body attachment body\n"
                              "slot root.right.zone attachment zone\n"),
              "a drag of a slot there moves it in the draw order");
    arm_undone(work, frame, key);
    bar_pressed(work, frame, R2D_SKELETONVIEW_TREE_BAR_FILTER, 1u);
    const int opened = shown_read().tree_filter_open;
    filter_pressed(work, frame, R2D_SKELETON_TREE_FILTER_MESH, 0u);
    const int alone = tree_shows("0net ");
    filter_pressed(work, frame, R2D_SKELETON_TREE_FILTER_BOUNDINGBOX, MOD_CONTROL);
    cli_check(opened && alone && tree_shows("0zone 0net ") && shown_read().tree_filter_open,
              "a press in the menu shows one type alone, and with Ctrl it adds a type");
    filter_pressed(work, frame, R2D_SKELETON_TREE_FILTERS + 1u, 0u);
    const int off = tree_shows(s_whole);
    (void)tidy_right_pressed(work, frame, button);
    const int on = tree_shows("0zone 0net ");
    filter_pressed(work, frame, R2D_SKELETON_TREE_FILTERS + 2u, 0u);
    cli_check(off && on && tree_shows(s_whole),
              "Filter and a right press on the button turn the filters, and Reset shows each type");
    (void)tidy_right_pressed(work, frame, button);
    (void)tidy_pressed(work, frame, REDDO2D_TREE_BONE, "root", 0u);
    cli_check(!shown_read().tree_filter_open && !shown_read().tree_filtering, "a press outside the menu closes it");
}

// the text `text` typed in the search box of the tree, in place of the text there
static void search_typed(Work *work, const WindowFrame *frame, const char *text)
{
    (void)pressed(work, frame, R2D_SKELETONVIEW_TREE_SEARCH);
    (void)field_typed(work, frame, text);
}

// 1 where the rows of the hierarchy that match the search are `wanted`: the name of each and a blank
static int tree_matches(const char *wanted)
{
    const R2dSkeletonEditorShown shown = shown_read();
    char text[CHECK_COPY];
    VerbaLinea line = mmgr_line_over(text, sizeof(text));
    for (unsigned int at = 0u; at < shown.rows; at += 1u)
    {
        const int matches = shown.tree[at].matched != 0u;
        mmgr_line_put(&line, matches ? shown.tree[at].name : "");
        mmgr_line_put(&line, matches ? " " : "");
    }
    (void)mmgr_line_finish(&line);
    return EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = text, .other = wanted, .cap = CHECK_COPY);
}

// The text search of the tree: the texts that it takes, the steps through the matches, and Text search filters
static void tree_search_checked(Work *work, const WindowFrame *frame)
{
    (void)key_typed(work, frame, "Enter");
    cli_check(shown_read().field_open && (shown_read().field == R2D_SKELETON_FIELD_SEARCH),
              "Enter opens the search box of the tree");
    (void)field_typed(work, frame, "L");
    const int one = tree_matches("left plate plate default ");
    (void)field_typed(work, frame, "e");
    const int two = tree_matches("left ");
    (void)key_typed(work, frame, "Backspace");
    cli_check(one && two && tree_matches("left plate plate default ") && shown_read().searching,
              "each typed character searches the names without case, and Backspace searches again");
    (void)key_typed(work, frame, "Enter");
    const int first = tidy_led(REDDO2D_TREE_BONE, "left");
    (void)key_typed(work, frame, "Enter");
    const int second = tidy_led(REDDO2D_TREE_SLOT, "plate");
    (void)key_typed(work, frame, "F3");
    const int third = tidy_led(REDDO2D_TREE_ATTACHMENT, "plate");
    (void)key_typed(work, frame, "Enter");
    (void)key_typed(work, frame, "Enter");
    cli_check(first && second && third && tidy_led(REDDO2D_TREE_BONE, "left"),
              "Enter and F3 select the next match, and the first one follows the last one");
    (void)key_typed(work, frame, "Shift+Enter");
    const int back = tidy_led(REDDO2D_TREE_SKIN, "default");
    (void)pressed(work, frame, R2D_SKELETONVIEW_TREE_SEARCH + 1u);
    cli_check(back && tidy_led(REDDO2D_TREE_ATTACHMENT, "plate") && !shown_read().field_open && shown_read().searching,
              "Shift and Enter, and the previous button, select the match before");
    search_typed(work, frame, "?o*y");
    const int wild = tree_matches("body body ");
    search_typed(work, frame, "/^(net|zone)$/");
    // the last match is the image of the art
    const int regular = tree_matches("net net zone zone net ");
    search_typed(work, frame, "\\*");
    const int literal = tree_matches("");
    search_typed(work, frame, "/(/");
    cli_check(wild && regular && literal && shown_read().search_wrong && !shown_read().searching,
              "the search takes wildcards and a regular expression, and says where one does not read");
    search_typed(work, frame, "zone");
    EMBED_CALL(r2d_skeleton_fold.put, R2dSkeletonEditorCfg, .on = 1, .every = 1);
    filter_pressed(work, frame, R2D_SKELETON_TREE_FILTERS, 0u);
    cli_check(tree_shows("0zone 1zone ") && shown_read().search_filters,
              "Text search filters shows the matches alone, and opens the closed rows over them");
    search_typed(work, frame, "zone");
    (void)key_typed(work, frame, "Escape");
    cli_check(!shown_read().field_open && (shown_read().search_length == 0ULL) &&
                  tidy_seen(REDDO2D_TREE_BONE, "root") && tidy_seen(REDDO2D_TREE_GROUP, "Skins"),
              "Escape clears the search, and each node shows again");
    EMBED_CALL(r2d_skeleton_tree_filter.reset, R2dSkeletonEditorCfg, .key = NULL);
    EMBED_CALL(r2d_skeleton_tree_filter.turned, R2dSkeletonEditorCfg, .key = NULL);
    EMBED_CALL(r2d_skeleton_fold.put, R2dSkeletonEditorCfg, .on = 0, .every = 1);
}

// a press on the part `part` of the pane of Find and replace, with the modifier keys `mods`
static void replace_pressed(Work *work, const WindowFrame *frame, unsigned int part, unsigned int mods)
{
    (void)key_pressed(work, frame, R2D_SKELETONVIEW_REPLACE + part, 0, 0, mods, 1u);
    EMBED_CALL(window_work.released, WorkCfg, .work = work, .frame = frame);
}

// `find` typed in the field Find and `with` in the field Replace, each in place of the text there
static void replace_filled(Work *work, const WindowFrame *frame, const char *find, const char *with)
{
    replace_pressed(work, frame, R2D_SKELETONVIEW_REPLACE_FIND, 0u);
    (void)key_typed(work, frame, "Backspace");
    (void)field_typed(work, frame, find);
    (void)key_typed(work, frame, "Tab");
    (void)key_typed(work, frame, "Backspace");
    (void)field_typed(work, frame, with);
}

// 1 where the match `at` of the pane has the name `name` and the new name `made`, which goes where `fits` is 1
static int replace_shows(unsigned int at, const char *name, const char *made, int fits)
{
    const R2dSkeletonReplaceShown pane = shown_read().replace;
    return (at < pane.rows) && (pane.row[at].fits == fits) &&
           EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = pane.row[at].name, .other = name,
                      .cap = REDDO2D_CHAIN_BYTES) &&
           EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = pane.row[at].made, .other = made, .cap = REDDO2D_CHAIN_BYTES);
}

// The pane of Find and replace: the matches and their arrows, the options, the types, Path, Select and Replace
static void tree_replace_checked(Work *work, const WindowFrame *frame, const char *key, const char *path)
{
    const unsigned int option = R2D_SKELETONVIEW_REPLACE_OPTION;
    const unsigned int type = R2D_SKELETONVIEW_REPLACE_TYPE;
    (void)pressed(work, frame, R2D_SKELETONVIEW_TREE_SEARCH + 3u);
    cli_check(shown_read().replace.open && shown_read().field_open && (shown_read().field == R2D_SKELETON_FIELD_FIND) &&
                  (shown_read().replace.count == 0u),
              "the button of Find and replace opens its pane, with the field Find open and no match");
    replace_filled(work, frame, "NET", "web");
    cli_check((shown_read().replace.count == 2u) && replace_shows(0u, "net", "web", 1) &&
                  replace_shows(1u, "net", "web", 1),
              "a find takes the slot and its attachment without case, and shows their new names");
    replace_pressed(work, frame, option + R2D_SKELETON_REPLACE_CASE, 0u);
    const int cased = shown_read().replace.count == 0u;
    replace_pressed(work, frame, option + R2D_SKELETON_REPLACE_CASE, 0u);
    replace_filled(work, frame, "left", "right");
    cli_check(cased && (shown_read().replace.count == 1u) && replace_shows(0u, "left", "right", 0) &&
                  (key_typed(work, frame, "Enter") == (int)WORK_TAKEN) && view_holds(key, "bone root.left x -4"),
              "Match case leaves the other case out, and a name that another bone has does not go");
    replace_pressed(work, frame, option + R2D_SKELETON_REPLACE_REGEX, 0u);
    replace_filled(work, frame, "(.)l(a)te", "$2$1\\$");
    const int grouped = replace_shows(0u, "plate", "ap$", 1);
    replace_filled(work, frame, "(", "");
    const int wrong = shown_read().replace.wrong;
    replace_filled(work, frame, "o|n", "");
    replace_pressed(work, frame, type + REDDO2D_FIND_BOUNDINGBOX, 0u);
    const int each = replace_shows(0u, "zone", "ze", 1);
    replace_pressed(work, frame, option + R2D_SKELETON_REPLACE_FIRST, 0u);
    cli_check(grouped && wrong && each && replace_shows(0u, "zone", "zne", 1) && (shown_read().replace.count == 1u),
              "a regular expression puts its groups, First occurence takes one match, and a type leaves the others");
    replace_pressed(work, frame, option + R2D_SKELETON_REPLACE_FIRST, 0u);
    replace_pressed(work, frame, option + R2D_SKELETON_REPLACE_REGEX, 0u);
    replace_pressed(work, frame, type + REDDO2D_FIND_SLOTS, 0u);
    replace_pressed(work, frame, type + REDDO2D_FIND_MESH, MOD_CONTROL);
    replace_filled(work, frame, "net", "web");
    replace_pressed(work, frame, R2D_SKELETONVIEW_REPLACE_ROW + 1u, 0u);
    cli_check((shown_read().replace.checked == 1u) && (key_typed(work, frame, "Enter") == (int)WORK_EDITED) &&
                  view_holds(key, "slot root.left.web attachment net\n") &&
                  view_holds(key, "attachment root.left.web.net mesh path net "),
              "Enter puts the new name of the match with a check, and the one with none stays");
    arm_undone(work, frame, key);
    (void)editor_stepped(key, path);
    replace_pressed(work, frame, R2D_SKELETONVIEW_REPLACE_FIELD + 1u, 0u);
    replace_filled(work, frame, "net", "grid");
    const int pathed = (shown_read().replace.count == 1u) && replace_shows(0u, "net", "grid", 1);
    replace_pressed(work, frame, R2D_SKELETONVIEW_REPLACE_ACTION + 3u, 0u);
    const int written = view_holds(key, "attachment root.left.net.net mesh path grid hull 3\n");
    replace_filled(work, frame, "", "");
    replace_pressed(work, frame, option + R2D_SKELETON_REPLACE_MISSING, 0u);
    cli_check(pathed && written && (shown_read().replace.count == 1u) && replace_shows(0u, "grid", "grid", 1),
              "Path takes the path of an image, and Missing images then finds it, as the art has no such image");
    arm_undone(work, frame, key);
    (void)editor_stepped(key, path);
    cli_check(shown_read().replace.count == 0u, "after the undo the image is there, and no image is missing");
    replace_pressed(work, frame, option + R2D_SKELETON_REPLACE_MISSING, 0u);
    replace_pressed(work, frame, R2D_SKELETONVIEW_REPLACE_FIELD, 0u);
    replace_pressed(work, frame, option + R2D_SKELETON_REPLACE_UNUSED, 0u);
    replace_pressed(work, frame, type + REDDO2D_FIND_BONES, 0u);
    replace_pressed(work, frame, R2D_SKELETONVIEW_REPLACE_ROW, 0u);
    const int unused = (shown_read().replace.count == 3u) && (shown_read().replace.checked == 2u);
    (void)key_typed(work, frame, "Mod+Enter");
    cli_check(unused && tidy_led(REDDO2D_TREE_BONE, "left") && tidy_held(REDDO2D_TREE_BONE, "right") &&
                  !tidy_led(REDDO2D_TREE_BONE, "root"),
              "Unused finds the bones with no key, and Mod and Enter selects those with a check");
    replace_pressed(work, frame, R2D_SKELETONVIEW_REPLACE_SCOPE + R2D_SKELETON_REPLACE_SELECTION, 0u);
    const int scoped = shown_read().replace.count == 2u;
    replace_pressed(work, frame, R2D_SKELETONVIEW_REPLACE_SCOPE + R2D_SKELETON_REPLACE_SKIN, 0u);
    const int skinless = shown_read().replace.count == 0u;
    replace_pressed(work, frame, R2D_SKELETONVIEW_REPLACE_SCOPE, 0u);
    replace_pressed(work, frame, option + R2D_SKELETON_REPLACE_UNUSED, 0u);
    (void)key_typed(work, frame, "Escape");
    cli_check(scoped && skinless && !shown_read().replace.open && !shown_read().field_open &&
                  view_holds(key, "slot root.left.net attachment net\n"),
              "Tree selection and Current skin leave the other nodes, and Escape closes the pane");
}

// the pointer moved onto the row of the node `name` of the kind `kind` in the tree
static void picture_pointed(Work *work, const WindowFrame *frame, unsigned int kind, const char *name)
{
    const unsigned int row = tree_row_found(kind, name);
    const R2dSkeletonEditorShown shown = shown_read();
    unsigned int place = 0u;
    while ((place < shown.seen) && (shown.tree_seen[place] != row))
    {
        place += 1u;
    }
    work->scroll = 0u;
    const Rect tree = tree_body(frame);
    // the tree of the check is a few rows
    EMBED_CALL(window_work.pointed, WorkCfg, .work = work, .frame = frame, .x = tree.x + 60,
               .y = tree.y + ((int)place * R2D_SKELETONVIEW_ROW) + (R2D_SKELETONVIEW_ROW / 2));
}

// 1 where the image preview shows, with a pixel of its image in the middle
static int picture_shows(void)
{
    const R2dSheetFrame picture = shown_read().picture;
    Color middle = 0u;
    const WindowImageRowCfg row = {.page = picture.page,
                                   .x = picture.x + (picture.width / 2u),
                                   .y = picture.y + (picture.height / 2u),
                                   .width = 1u,
                                   .out = &middle};
    return (picture.width != 0u) && (picture.height != 0u) && r2d_skeleton_editor_row(&row) && (ALPHA_OF(middle) != 0u);
}

// the rest of the pointer at its end
static void picture_rested(const char *key)
{
    (void)EMBED_CALL(r2d_skeleton_editor.step, R2dSkeletonEditorCfg, .key = key,
                     .now_ms = clock_milliseconds() + 1000ULL);
}

// The image preview of the tree: its rest, the next row at once, the pointer off the tree, F1 and Tooltips
static void tree_picture_checked(Work *work, const WindowFrame *frame, const char *key)
{
    picture_pointed(work, frame, REDDO2D_TREE_ATTACHMENT, "net");
    (void)EMBED_CALL(r2d_skeleton_editor.step, R2dSkeletonEditorCfg, .key = key, .now_ms = clock_milliseconds());
    const int early = shown_read().picture.width != 0u;
    picture_rested(key);
    cli_check(!early && picture_shows(), "the image of a mesh shows after a rest on its row");
    picture_pointed(work, frame, REDDO2D_TREE_SLOT, "plate");
    const int next = picture_shows();
    picture_pointed(work, frame, REDDO2D_TREE_BONE, "left");
    const int bone = shown_read().picture.width != 0u;
    picture_pointed(work, frame, REDDO2D_TREE_ATTACHMENT, "plate");
    cli_check(next && !bone && picture_shows(), "the next rows show their images at once, and a bone has none");
    EMBED_CALL(window_work.pointed, WorkCfg, .work = work, .frame = frame, .x = -1, .y = -1);
    const int off = shown_read().picture.width != 0u;
    picture_pointed(work, frame, REDDO2D_TREE_ATTACHMENT, "net");
    const int again = shown_read().picture.width != 0u;
    cli_check(!off && !again && (key_typed(work, frame, "F1") == (int)WORK_TAKEN) && picture_shows(),
              "the image goes with the pointer off the tree, and F1 shows it with no rest");
    EMBED_CALL(window_work.pointed, WorkCfg, .work = work, .frame = frame, .x = -1, .y = -1);
    EMBED_CALL(r2d_skeleton_sheet.setting_turned, R2dSkeletonEditorCfg, .at = R2D_SKELETON_SETTING_TOOLTIPS);
    picture_pointed(work, frame, REDDO2D_TREE_ATTACHMENT, "net");
    picture_rested(key);
    const int rested = shown_read().picture.width != 0u;
    (void)key_typed(work, frame, "F1");
    const int asked = picture_shows();
    EMBED_CALL(r2d_skeleton_sheet.setting_turned, R2dSkeletonEditorCfg, .at = R2D_SKELETON_SETTING_TOOLTIPS);
    cli_check(!rested && asked, "with Tooltips off, F1 alone shows the image");
    EMBED_CALL(window_work.pointed, WorkCfg, .work = work, .frame = frame, .x = -1, .y = -1);
}

// A press at one place of the pose, a move to another and the release, with the modifier keys `mods`
static void items_boxed(Work *work, const WindowFrame *frame, const float *places, unsigned int mods)
{
    (void)arm_pressed(work, frame, places[0], places[1], mods);
    (void)arm_moved(work, frame, places[2], places[3]);
    EMBED_CALL(window_work.released, WorkCfg, .work = work, .frame = frame);
}

// The box of the viewport over attachments. It meets the outline of a mesh and of a `boundingbox`, and it can lie whole
// inside an image. With Ctrl it begins on an image, and what it takes joins the selection
static void items_box_checked(Work *work, const WindowFrame *frame)
{
    (void)key_typed(work, frame, "Escape");
    items_boxed(work, frame, (const float[4]){-7.6f, 7.6f, -3.0f, 4.5f}, 0u);
    cli_check((slot_picks() == 4ULL) && (arm_picks() == 0ULL), "a box from empty space takes the mesh that it meets");
    const unsigned int boxed = shown_read().properties;
    (void)pressed(work, frame, R2D_SKELETONVIEW_ROWS + tree_row_found(REDDO2D_TREE_ATTACHMENT, "net"));
    cli_check((boxed != R2D_SKELETON_PROPERTIES_NONE) && (shown_read().properties == boxed),
              "after a box, the Inspector shows the properties that a press on the row of the mesh gives");
    (void)key_typed(work, frame, "Escape");
    items_boxed(work, frame, (const float[4]){7.6f, -7.6f, 3.0f, -4.5f}, 0u);
    cli_check(slot_picks() == 8ULL, "a box from empty space takes the boundingbox that it meets");
    items_boxed(work, frame, (const float[4]){-7.6f, 7.6f, -3.0f, 4.5f}, MOD_CONTROL);
    cli_check(slot_picks() == 12ULL, "with Ctrl, the mesh that a box meets joins the selection");
    items_boxed(work, frame, (const float[4]){-6.6f, -2.6f, -5.2f, -1.2f}, MOD_CONTROL);
    cli_check(slot_picks() == 13ULL, "a drag with Ctrl that begins on an image is a box, and the image has it inside");
    items_boxed(work, frame, (const float[4]){-6.6f, -2.6f, -6.6f, -2.6f}, MOD_CONTROL);
    cli_check(slot_picks() == 12ULL, "a press with Ctrl and no drag takes the image out");
    items_boxed(work, frame, (const float[4]){-7.6f, -7.6f, -5.2f, -1.2f}, MOD_CONTROL);
    cli_check(slot_picks() == 13ULL, "a box over several attachments takes attachments, and no vertices of the mesh");
    (void)key_typed(work, frame, "Escape");
}

// a drag of the row of the attachment `name` of the tree onto that of the attachment `over`
static void item_dropped(Work *work, const WindowFrame *frame, const char *name, const char *over)
{
    int from[2] = {0, 0};
    int to[2] = {0, 0};
    const unsigned int index = R2D_SKELETONVIEW_ROWS + tree_row_found(REDDO2D_TREE_ATTACHMENT, name);
    (void)part_found(work, frame, index, &from[0], &from[1]);
    (void)part_found(work, frame, R2D_SKELETONVIEW_ROWS + tree_row_found(REDDO2D_TREE_ATTACHMENT, over), &to[0],
                     &to[1]);
    (void)EMBED_CALL(window_work.press, WorkCfg, .work = work, .frame = frame, .index = index, .x = from[0],
                     .y = from[1]);
    platform_paused(DRAG_WAIT_MS);
    (void)moved_to(work, frame, to[0], to[1], 0u);
    EMBED_CALL(window_work.released, WorkCfg, .work = work, .frame = frame);
}

// The drop of an attachment on another one in the tree, which takes its transform
static void item_drop_checked(Work *work, const WindowFrame *frame, const char *key)
{
    (void)arm_pressed(work, frame, -6.6f, -2.6f, 0u);
    (void)arm_moved(work, frame, -5.6f, -2.6f);
    EMBED_CALL(window_work.released, WorkCfg, .work = work, .frame = frame);
    item_dropped(work, frame, "body", "plate");
    cli_check(shown_read().pasting && (slot_picks() == 2ULL),
              "an attachment that drops on another one selects it, and asks for World or Local");
    cli_check((pressed(work, frame, R2D_SKELETONVIEW_PASTE + R2D_SKELETONVIEW_PASTE_WORLD + 1u) == (int)WORK_EDITED) &&
                  view_holds(key, "plate.plate region x 1 y 0 width 6 height 6\n"),
              "Local gives the other attachment the values of the first one");
    arm_undone(work, frame, key);
    arm_undone(work, frame, key);
    cli_check(view_holds(key, "body.body region x 0 y 0 width 6 height 6\n") &&
                  view_holds(key, "plate.plate region x 0 y 0 width 6 height 6\n"),
              "one undo takes the paste back, and one more the drag");
}

// A press on inline shapes whose region gives no size. Their box is the outline that takes the press
static void drawing_checked(Work *work, const WindowFrame *frame)
{
    static const char s_dot[] = "skeleton dot\n"
                                "x -8\ny -8\nsize 16 16\nfps 2\n"
                                "bone root\n"
                                "slot root.dot attachment dot\n"
                                "skin default\n"
                                "attachment root.dot.dot region\n"
                                "circle 5 -5 2 color ff0000ff\n"
                                "end\n"
                                "end\n";
    file_written("skel/dot.skeleton", s_dot);
    char key_text[NAME_MAX_LEN];
    const char *const key = view_opened("skel/dot.skeleton", key_text);
    char path[PATH_MAX_LEN];
    EMBED_CALL(root_internal.full, JupyterRootCtx, .root = s_root, .relative = "skel/dot.skeleton", .joined = path);
    (void)EMBED_CALL(r2d_skeleton_editor.opened, R2dSkeletonEditorCfg, .key = key);
    baked(path, s_dot, 1ULL);
    (void)editor_stepped(key, path);
    (void)arm_pressed(work, frame, 0.5f, 5.0f, 0u);
    EMBED_CALL(window_work.released, WorkCfg, .work = work, .frame = frame);
    cli_check(slot_picks() == 0ULL, "a press beside inline shapes selects nothing");
    (void)arm_pressed(work, frame, 5.0f, -5.0f, 0u);
    EMBED_CALL(window_work.released, WorkCfg, .work = work, .frame = frame);
    cli_check(slot_picks() == 1ULL, "a press on inline shapes with no size selects their attachment");
}

// a press on the part `part` of the Weights pane with the keys `mods`, and the release
static unsigned int weights_pressed(Work *work, const WindowFrame *frame, unsigned int part, unsigned int mods)
{
    int x = 0;
    int y = 0;
    (void)part_found(work, frame, R2D_SKELETONVIEW_WEIGHTS + part, &x, &y);
    // the answer of a press is one of WORK_*, not negative
    const unsigned int answer = (unsigned int)key_pressed(work, frame, R2D_SKELETONVIEW_WEIGHTS + part, x, y, mods, 1u);
    EMBED_CALL(window_work.released, WorkCfg, .work = work, .frame = frame);
    (void)EMBED_CALL(r2d_skeleton_editor.step, R2dSkeletonEditorCfg, .key = NULL);
    return answer;
}

// a press on the row of the tree with the name `name` and the kind `kind`, and the release
static unsigned int weights_row_pressed(Work *work, const WindowFrame *frame, unsigned int kind, const char *name,
                                        unsigned int mods)
{
    const unsigned int index = R2D_SKELETONVIEW_ROWS + tree_row_found(kind, name);
    // the answer of a press is one of WORK_*, not negative
    const unsigned int answer = (unsigned int)key_pressed(work, frame, index, 0, 0, mods, 1u);
    EMBED_CALL(window_work.released, WorkCfg, .work = work, .frame = frame);
    (void)EMBED_CALL(r2d_skeleton_editor.step, R2dSkeletonEditorCfg, .key = NULL);
    return answer;
}

// the bones list with one bone for each word of the text: the names in their order, each with a space after it
static int weights_list_is(const char *names)
{
    char text[128];
    const R2dSkeletonWeightsShown weights = shown_read().weights;
    VerbaLinea line = mmgr_line_over(text, sizeof(text));
    for (unsigned int row = 0u; row < weights.rows; row += 1u)
    {
        mmgr_line_put(&line, weights.row[row].name);
        mmgr_line_put(&line, " ");
    }
    (void)mmgr_line_finish(&line);
    return EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = text, .other = names, .cap = sizeof(text)) != EMBED_FALSE;
}

// a press on the bone at the row `row` of the list, which is then the selection alone
static void weights_bone_alone(Work *work, const WindowFrame *frame, unsigned int row)
{
    (void)weights_pressed(work, frame, R2D_SKELETONVIEW_WEIGHTS_LIST + row, 0u);
    // the first press took the bone out where it was alone in the selection
    if (shown_read().weights.picks == 0ULL)
    {
        (void)weights_pressed(work, frame, R2D_SKELETONVIEW_WEIGHTS_LIST + row, 0u);
    }
}

// The actions of the Weights pane on a mesh with two bones: the lock, the picks, Swap, the order, Remove and Prune. One
// undo takes back each
static void weights_actions_checked(Work *work, const WindowFrame *frame, const char *key)
{
    static const char s_bound[] = "bind root.upper 1 0 0 1 -6 0\nbind root.upper.lower 1 0 0 1 0 0\n";
    static const char s_turned[] = "bind root.upper.lower 1 0 0 1 0 0\nbind root.upper 1 0 0 1 -6 0\n";
    (void)weights_pressed(work, frame, R2D_SKELETONVIEW_WEIGHTS_COLOR, 0u);
    const int locked = shown_read().weights.row[0].locked != 0u;
    (void)weights_pressed(work, frame, R2D_SKELETONVIEW_WEIGHTS_COLOR, 0u);
    cli_check(locked && (shown_read().weights.row[0].locked == 0u), "a press on the color of a bone turns its lock");
    (void)weights_pressed(work, frame, R2D_SKELETONVIEW_WEIGHTS_LIST, 0u);
    cli_check(weights_pressed(work, frame, R2D_SKELETONVIEW_WEIGHTS_ACTION + R2D_SKELETON_WEIGHTS_SWAP, 0u) ==
                  WORK_TAKEN,
              "Swap with one bone changes nothing");
    (void)weights_pressed(work, frame, R2D_SKELETONVIEW_WEIGHTS_LIST + 1u, MOD_CONTROL);
    cli_check((shown_read().weights.row[0].picked != 0u) && (shown_read().weights.row[1].picked != 0u) &&
                  (weights_pressed(work, frame, R2D_SKELETONVIEW_WEIGHTS_ACTION + R2D_SKELETON_WEIGHTS_SWAP, 0u) ==
                   WORK_EDITED),
              "Ctrl picks a second bone, and Swap takes the two");
    arm_undone(work, frame, key);
    weights_bone_alone(work, frame, 0u);
    int from[2] = {0, 0};
    int to[2] = {0, 0};
    (void)part_found(work, frame, R2D_SKELETONVIEW_WEIGHTS + R2D_SKELETONVIEW_WEIGHTS_LIST, &from[0], &from[1]);
    (void)part_found(work, frame, R2D_SKELETONVIEW_WEIGHTS + R2D_SKELETONVIEW_WEIGHTS_LIST + 1u, &to[0], &to[1]);
    (void)key_pressed(work, frame, R2D_SKELETONVIEW_WEIGHTS + R2D_SKELETONVIEW_WEIGHTS_LIST, from[0], from[1], 0u, 1u);
    (void)moved_to(work, frame, to[0], to[1], 0u);
    EMBED_CALL(window_work.released, WorkCfg, .work = work, .frame = frame);
    cli_check(view_holds(key, s_turned) && weights_list_is("lower upper "),
              "a drag of a bone in the list changes the order of the bones");
    arm_undone(work, frame, key);
    cli_check(view_holds(key, s_bound) && weights_list_is("upper lower "), "one undo takes back the order");
    weights_bone_alone(work, frame, 1u);
    cli_check((weights_pressed(work, frame, R2D_SKELETONVIEW_WEIGHTS_ACTION + R2D_SKELETON_WEIGHTS_REMOVE, 0u) ==
               WORK_EDITED) &&
                  weights_list_is("upper "),
              "Remove takes the picked bone out of the list");
    arm_undone(work, frame, key);
    (void)weights_pressed(work, frame, R2D_SKELETONVIEW_WEIGHTS_ACTION + R2D_SKELETON_WEIGHTS_PRUNE, 0u);
    EMBED_CALL(r2d_skeleton_weights.slid, R2dSkeletonEditorCfg, .at = 0u, .place = 0.0f);
    cli_check((shown_read().weights.options == R2D_SKELETON_WEIGHTS_PRUNE) && (shown_read().weights.pruned != 0u) &&
                  view_holds(key, s_bound),
              "Prune shows the count of the weights that go, and the text stays");
    cli_check((weights_pressed(work, frame, R2D_SKELETONVIEW_WEIGHTS_OPTION, 0u) == WORK_EDITED) &&
                  (shown_read().weights.options == R2D_SKELETON_WEIGHTS_NONE),
              "OK prunes the weights and closes the options");
    arm_undone(work, frame, key);
}

// a letter typed in the view, as the key of a tool
static void weights_letter(Work *work, const WindowFrame *frame, const char *letter)
{
    (void)EMBED_CALL(window_work.text, WorkCfg, .work = work, .frame = frame, .text = letter, .length = 1ULL);
}

// The bones list of the mesh with its two bones. A press takes a bone out of the selection, and a drag moves two bones.
// Copy and Paste take the bones to the clip
// 1 where the toast on show is `text`
static int toast_is(const char *text)
{
    return EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = shown_read().toast, .other = text, .cap = REDDO2D_CHAIN_BYTES);
}

static void weights_bones_checked(Work *work, const WindowFrame *frame, const char *key)
{
    const unsigned int list = R2D_SKELETONVIEW_WEIGHTS_LIST;
    weights_bone_alone(work, frame, 0u);
    const unsigned long long one = shown_read().weights.picks;
    (void)weights_pressed(work, frame, list, 0u);
    cli_check((one == 1ULL) && (shown_read().weights.picks == 0ULL),
              "a press on the selected bone of the list takes it out of the selection");
    (void)weights_pressed(work, frame, R2D_SKELETONVIEW_WEIGHTS_ACTION + R2D_SKELETON_WEIGHTS_BIND, 0u);
    (void)weights_row_pressed(work, frame, REDDO2D_TREE_BONE, "root", 0u);
    (void)key_typed(work, frame, "Escape");
    (void)EMBED_CALL(r2d_skeleton_editor.step, R2dSkeletonEditorCfg, .key = NULL);
    const int three = weights_list_is("upper lower root ");
    weights_bone_alone(work, frame, 0u);
    (void)weights_pressed(work, frame, list + 1u, MOD_CONTROL);
    int from[2] = {0, 0};
    int to[2] = {0, 0};
    (void)part_found(work, frame, R2D_SKELETONVIEW_WEIGHTS + list, &from[0], &from[1]);
    (void)part_found(work, frame, R2D_SKELETONVIEW_WEIGHTS + list + 2u, &to[0], &to[1]);
    (void)key_pressed(work, frame, R2D_SKELETONVIEW_WEIGHTS + list, from[0], from[1], 0u, 1u);
    (void)moved_to(work, frame, to[0], to[1], 0u);
    EMBED_CALL(window_work.released, WorkCfg, .work = work, .frame = frame);
    cli_check(three && weights_list_is("root upper lower ") && (shown_read().weights.picks == 6ULL),
              "a drag of two selected bones moves the two, and they stay the selection");
    arm_undone(work, frame, key);
    arm_undone(work, frame, key);
    cli_check(weights_list_is("upper lower "), "one undo takes back the drag, and one the bone");
    // with no bone in the selection of the list, Copy takes each bone
    weights_bone_alone(work, frame, 0u);
    (void)weights_pressed(work, frame, list, 0u);
    (void)weights_pressed(work, frame, R2D_SKELETONVIEW_WEIGHTS_TOP + 1u, 0u);
    const int says = toast_is("Copy: Bones 2");
    // the press steps the editor at the time 0, and the rest of the pointer on a row can come sooner
    (void)stepped_at(key, R2D_SKELETON_TOAST_MS - 1ULL);
    const unsigned long long due = EMBED_CALL(r2d_skeleton_editor.deadline_ms, R2dSkeletonEditorCfg, .key = key);
    const int stays = toast_is("Copy: Bones 2") && (due != 0ULL) && (due <= R2D_SKELETON_TOAST_MS);
    const int ends = stepped_at(key, R2D_SKELETON_TOAST_MS);
    cli_check(says && stays && ends && toast_is(""),
              "Copy shows a toast with the count of the bones, and it goes after its time");
    (void)weights_row_pressed(work, frame, REDDO2D_TREE_ATTACHMENT, "cut", 0u);
    const int bare = shown_read().weights.bones == 0u;
    cli_check(bare && (weights_pressed(work, frame, R2D_SKELETONVIEW_WEIGHTS_TOP + 2u, 0u) == WORK_EDITED) &&
                  weights_list_is("upper lower ") && (shown_read().weights.row[0].has != 0u),
              "Copy and Paste bind the bones of the mesh to the clip, with the weights of Auto");
    cli_check(toast_is("Paste: Bones 2"), "Paste shows a toast in the place of the one before");
    arm_undone(work, frame, key);
    (void)weights_row_pressed(work, frame, REDDO2D_TREE_ATTACHMENT, "skin", 0u);
}

// a press of the tool at the first two of `places` moved to the last two, and the release
static void weights_dragged(Work *work, const WindowFrame *frame, const float *places, unsigned int mods)
{
    items_boxed(work, frame, places, mods);
    (void)EMBED_CALL(r2d_skeleton_editor.step, R2dSkeletonEditorCfg, .key = NULL);
}

// a press of the tool with no move, and the release
static void weights_clicked(Work *work, const WindowFrame *frame, float x, float y, unsigned int mods)
{
    (void)arm_pressed(work, frame, x, y, mods);
    EMBED_CALL(window_work.released, WorkCfg, .work = work, .frame = frame);
    (void)EMBED_CALL(r2d_skeleton_editor.step, R2dSkeletonEditorCfg, .key = NULL);
}

// the bits of the first 64 vertices of the selection
static unsigned long long weights_vertex_picks(void)
{
    const R2dSkeletonEditorShown shown = shown_read();
    return (shown.vertex_picks != NULL) ? shown.vertex_picks[0] : 0ULL;
}

// the weight of the vertex `vertex` on the first bone of the list, or -1 while the tool has no table
static float weights_first(unsigned int vertex)
{
    const Reddo2dEditWeights *const table = shown_read().weights.table;
    return (table != NULL) ? table->weight[vertex][0] : -1.0f;
}

static int weights_near(float one, float other)
{
    const float far = one - other;
    return (far < 0.01f) && (far > -0.01f);
}

// the pixels of the color `color` in the raster
static unsigned int weights_pixels(const Raster *raster, Color color)
{
    unsigned int count = 0u;
    for (unsigned int down = 0u; down < raster->height; down += 1u)
    {
        for (unsigned int across = 0u; across < raster->width; across += 1u)
        {
            // the sides of the raster are far inside an int
            count += (pixel_at(raster, (int)across, (int)down) == color) ? 1u : 0u;
        }
    }
    return count;
}

// What Spine gives the Weights tool beside its brushes. They are the check that takes the tool and the vertices of the
// selected bones. The edge loop, the slow drag of Direct, the brush of Alt and Influence limit follow
static void weights_helps_checked(Raster *raster, Work *work, const WindowFrame *frame, const Palette *palette,
                                  const char *key)
{
    const unsigned int checks = shown_read().weights.checks;
    (void)weights_pressed(work, frame, R2D_SKELETONVIEW_WEIGHTS_CHECK, 0u);
    cli_check((shown_read().tool == R2D_SKELETON_TOOL_WEIGHTS) && (shown_read().weights.checks == checks),
              "with another tool on, a press on a check takes the Weights tool and keeps the check");
    weights_bone_alone(work, frame, 0u);
    (void)weights_pressed(work, frame, R2D_SKELETONVIEW_WEIGHTS_TOP, 0u);
    unsigned long long weighs = 0ULL;
    for (unsigned int vertex = 0u; vertex < 6u; vertex += 1u)
    {
        weighs |= (weights_first(vertex) > 0.0f) ? (1ULL << vertex) : 0ULL;
    }
    cli_check((weighs != 0ULL) && (weights_vertex_picks() == weighs),
              "the button over the list selects the vertices with a weight on the selected bone");
    weights_clicked(work, frame, 3.0f, -1.0f, MOD_SHIFT);
    // the loop ends at the corners of the strip
    cli_check(weights_vertex_picks() == 7ULL, "a press on the hull with Shift selects its edge loop");
    weights_clicked(work, frame, 6.0f, -1.0f, 0u);
    const float before = weights_first(2u);
    static const float s_rise[4] = {3.0f, 5.0f, 3.0f, 1.0f};
    weights_dragged(work, frame, s_rise, 0u);
    const float whole = weights_first(2u) - before;
    arm_undone(work, frame, key);
    const Rect box = arm_box(frame);
    (void)arm_pressed(work, frame, s_rise[0], s_rise[1], MOD_SHIFT);
    (void)moved_to(work, frame, arm_pixel(box, s_rise[2]), arm_row(box, s_rise[3]), MOD_SHIFT);
    EMBED_CALL(window_work.released, WorkCfg, .work = work, .frame = frame);
    const float slow = weights_first(2u) - before;
    arm_undone(work, frame, key);
    cli_check((slow > 0.0f) && (slow < (0.2f * whole)), "Shift gives a smaller weight for the same drag of Direct");
    (void)weights_pressed(work, frame, R2D_SKELETONVIEW_WEIGHTS_BRUSH + R2D_SKELETON_WEIGHTS_ADD, 0u);
    const int turned = r2d_skeletonview_camera_given(KEY_PRESSED_INPUT("Alt", MOD_ALT, 0u));
    const unsigned int flipped = shown_read().weights.brush;
    const int back = r2d_skeletonview_camera_given(KEY_RELEASED_INPUT("Alt", 0u));
    cli_check(turned && back && (flipped == R2D_SKELETON_WEIGHTS_TAKE) &&
                  (shown_read().weights.brush == R2D_SKELETON_WEIGHTS_ADD),
              "the pane shows Remove while Alt is down, and then Add again");
    (void)weights_pressed(work, frame, R2D_SKELETONVIEW_WEIGHTS_BRUSH + R2D_SKELETON_WEIGHTS_DIRECT, 0u);
    drawn(raster, work, frame, palette);
    const unsigned int rings = weights_pixels(raster, palette->fail);
    (void)EMBED_CALL(r2d_skeleton_weights.slid, R2dSkeletonEditorCfg, .key = key, .at = R2D_SKELETON_WEIGHTS_LIMIT,
                     .place = 0.0f);
    EMBED_CALL(window_work.released, WorkCfg, .work = work, .frame = frame);
    drawn(raster, work, frame, palette);
    cli_check((shown_read().weights.limit == 1u) && (weights_pixels(raster, palette->fail) > rings),
              "a vertex with more bones than Influence limit has a red ring");
    (void)EMBED_CALL(r2d_skeleton_weights.slid, R2dSkeletonEditorCfg, .key = key, .at = R2D_SKELETON_WEIGHTS_LIMIT,
                     .place = 1.0f);
    EMBED_CALL(window_work.released, WorkCfg, .work = work, .frame = frame);
    (void)key_typed(work, frame, "Escape");
    weights_letter(work, frame, "c");
    EMBED_CALL(r2d_skeleton_mesh.edited, R2dSkeletonEditorCfg, .key = key);
    const int made =
        EMBED_CALL(r2d_skeleton_mesh.picked, R2dSkeletonEditorCfg, .key = key, .at = R2D_SKELETON_MESH_RESET);
    EMBED_CALL(r2d_skeleton_mesh.edited, R2dSkeletonEditorCfg, .key = key);
    (void)EMBED_CALL(r2d_skeleton_editor.step, R2dSkeletonEditorCfg, .key = NULL);
    cli_check(made && weights_list_is("upper lower ") && (shown_read().weights.row[0].has != 0u) &&
                  (shown_read().weights.row[1].has != 0u) && view_holds(key, "bind root.upper.lower "),
              "Reset of Edit Mesh keeps the bones, and Auto gives their weights");
    arm_undone(work, frame, key);
}

// The Weights tool on the mesh of `limb` with its two bones: the selection of vertices, Direct, a brush, and the copy
// and paste of weights
static void weights_tool_checked(Work *work, const WindowFrame *frame, const char *key)
{
    weights_letter(work, frame, "g");
    cli_check((shown_read().tool == R2D_SKELETON_TOOL_WEIGHTS) && (shown_read().weights.table != NULL),
              "G picks the Weights tool on the mesh");
    weights_clicked(work, frame, 6.0f, -1.0f, 0u);
    cli_check((weights_vertex_picks() == 4ULL) && (shown_read().weights.row[0].weighs != 0u),
              "a press selects the vertex, and the list shows its weights");
    weights_clicked(work, frame, 6.0f, 1.0f, MOD_CONTROL);
    cli_check(weights_vertex_picks() == 12ULL, "Ctrl adds a vertex");
    weights_bone_alone(work, frame, 0u);
    const float before = weights_first(2u);
    const float rise[4] = {3.0f, 6.0f, 3.0f, -6.0f};
    weights_dragged(work, frame, rise, 0u);
    cli_check((weights_first(2u) > (before + 0.3f)) && (weights_first(3u) > (before + 0.3f)),
              "Direct adds to the weights as the pointer goes up");
    arm_undone(work, frame, key);
    cli_check(weights_near(weights_first(2u), before), "one undo takes back the drag");
    (void)EMBED_CALL(r2d_skeleton_weights.slid, R2dSkeletonEditorCfg, .key = key, .at = R2D_SKELETON_WEIGHTS_WEIGHT,
                     .place = 0.5f);
    (void)EMBED_CALL(r2d_skeleton_weights.slid, R2dSkeletonEditorCfg, .key = key, .at = R2D_SKELETON_WEIGHTS_WEIGHT,
                     .place = 0.25f);
    EMBED_CALL(window_work.released, WorkCfg, .work = work, .frame = frame);
    cli_check(weights_near(weights_first(2u), 0.25f) && weights_near(weights_first(3u), 0.25f),
              "the slider Weight sets the weight");
    arm_undone(work, frame, key);
    cli_check(weights_near(weights_first(2u), before), "one undo takes back the slider");
    weights_clicked(work, frame, 3.0f, -6.0f, 0u);
    cli_check((weights_vertex_picks() == 0ULL) && (shown_read().weights.table != NULL),
              "a press in empty space empties the selection of vertices");
    const float box[4] = {-7.0f, -3.0f, 1.0f, 3.0f};
    weights_dragged(work, frame, box, 0u);
    cli_check(weights_vertex_picks() == 51ULL, "Direct with no vertex draws a box");
    (void)key_typed(work, frame, "Mod+A");
    cli_check(weights_vertex_picks() == 63ULL, "Ctrl+A selects each vertex");
    (void)key_typed(work, frame, "Escape");
    cli_check((weights_vertex_picks() == 0ULL) && (shown_read().weights.table != NULL),
              "Escape empties the vertices, and the mesh stays");
    (void)weights_pressed(work, frame, R2D_SKELETONVIEW_WEIGHTS_BRUSH + R2D_SKELETON_WEIGHTS_ADD, 0u);
    const float near = weights_first(0u);
    const float stroke[4] = {6.5f, 0.0f, 6.0f, 0.0f};
    weights_dragged(work, frame, stroke, 0u);
    cli_check((weights_first(2u) > 0.9f) && (weights_first(3u) > 0.9f) && weights_near(weights_first(0u), near),
              "the brush Add gives the bone to the vertices under it alone");
    const float back[4] = {-6.5f, 0.0f, -6.0f, 0.0f};
    weights_dragged(work, frame, back, MOD_ALT);
    cli_check((weights_first(0u) < 0.1f) && (weights_first(5u) < 0.1f), "Alt gives Remove for Add");
    arm_undone(work, frame, key);
    weights_clicked(work, frame, 6.0f, -1.0f, 0u);
    (void)key_typed(work, frame, "Mod+C");
    weights_clicked(work, frame, 0.0f, -1.0f, 0u);
    const float copied = weights_first(2u);
    (void)key_typed(work, frame, "Mod+V");
    cli_check((weights_vertex_picks() == 2ULL) && weights_near(weights_first(1u), copied),
              "Ctrl+C and Ctrl+V give the weights of a vertex to another");
    arm_undone(work, frame, key);
    arm_undone(work, frame, key);
    cli_check(weights_near(weights_first(2u), before), "one undo takes back the paste, and one the stroke");
    weights_clicked(work, frame, 6.0f, -1.0f, 0u);
    weights_letter(work, frame, "c");
    (void)weights_row_pressed(work, frame, REDDO2D_TREE_BONE, "upper", 0u);
    cli_check((shown_read().tool == REDDO2D_TOOL_ROTATE) && (shown_read().weights.table == NULL),
              "another tool selects a bone");
    weights_letter(work, frame, "g");
    cli_check((weights_vertex_picks() == 4ULL) && (shown_read().weights.table != NULL),
              "the Weights tool takes back its mesh and its vertices");
    (void)weights_pressed(work, frame, R2D_SKELETONVIEW_WEIGHTS_BRUSH + R2D_SKELETON_WEIGHTS_DIRECT, 0u);
    weights_letter(work, frame, "c");
    (void)key_typed(work, frame, "Escape");
}

// Mesh Tools on the mesh with its first corner as the selection. The soft selection gives the near vertices a share, a
// press with Ctrl and Alt takes one out, and a move takes the others along. A check and a slider change it
static void soft_checked(Work *work, const WindowFrame *frame, const char *key)
{
    EMBED_CALL(r2d_skeleton_panes.turned, R2dSkeletonEditorCfg, .at = R2D_SKELETON_PANE_MESH_TOOLS);
    weights_letter(work, frame, "v");
    (void)weights_row_pressed(work, frame, REDDO2D_TREE_ATTACHMENT, "skin", 0u);
    // the skeleton is 16 units wide, and the half of the way is a size of 4 units
    EMBED_CALL(r2d_skeleton_soft.slid, R2dSkeletonEditorCfg, .at = R2D_SKELETON_SOFT_SIZE, .place = 0.5f);
    (void)arm_pressed(work, frame, -6.0f, -1.0f, 0u);
    EMBED_CALL(window_work.released, WorkCfg, .work = work, .frame = frame);
    const float *const off = shown_read().soft.shares;
    (void)pressed(work, frame, R2D_SKELETONVIEW_SOFT + R2D_SKELETONVIEW_SOFT_CHECK + R2D_SKELETON_SOFT_ON);
    EMBED_CALL(window_work.released, WorkCfg, .work = work, .frame = frame);
    const R2dSkeletonSoftShown soft = shown_read().soft;
    cli_check((off == NULL) && (soft.shares != NULL) && (soft.shares[0] == 1.0f) && (soft.shares[5] > 0.0f) &&
                  (soft.shares[5] < 1.0f) && (soft.shares[2] == 0.0f),
              "Soft selection gives a near vertex its share, and a far one none");
    (void)pressed(work, frame, R2D_SKELETONVIEW_SOFT + R2D_SKELETONVIEW_SOFT_CHECK + R2D_SKELETON_SOFT_HULL);
    EMBED_CALL(window_work.released, WorkCfg, .work = work, .frame = frame);
    cli_check(shown_read().soft.shares[5] == 0.0f, "with Hull vertices off the hull stays out");
    (void)pressed(work, frame, R2D_SKELETONVIEW_SOFT + R2D_SKELETONVIEW_SOFT_CHECK + R2D_SKELETON_SOFT_HULL);
    EMBED_CALL(window_work.released, WorkCfg, .work = work, .frame = frame);
    (void)arm_pressed(work, frame, -6.0f, 1.0f, MOD_CONTROL | MOD_ALT);
    EMBED_CALL(window_work.released, WorkCfg, .work = work, .frame = frame);
    const int out = (shown_read().soft.shares[5] == 0.0f) && (shown_read().vertex_picks[0] == 1ULL);
    (void)arm_pressed(work, frame, -6.0f, 1.0f, MOD_CONTROL | MOD_ALT);
    EMBED_CALL(window_work.released, WorkCfg, .work = work, .frame = frame);
    cli_check(out && (shown_read().soft.shares[5] > 0.0f),
              "a press with Ctrl and Alt takes a vertex out of the soft selection, and the next gives it back");
    int x = 0;
    int y = 0;
    const unsigned int feather = R2D_SKELETONVIEW_SOFT + R2D_SKELETONVIEW_SOFT_SLIDER + R2D_SKELETON_SOFT_FEATHER;
    (void)part_found(work, frame, feather, &x, &y);
    // the right half of the row is the line of the slider, and its left half is the number
    (void)EMBED_CALL(window_work.press, WorkCfg, .work = work, .frame = frame, .index = feather, .x = x + 2000, .y = y);
    (void)moved_to(work, frame, x - 2000, y, 0u);
    const R2dSkeletonSoftShown slid = shown_read().soft;
    EMBED_CALL(window_work.released, WorkCfg, .work = work, .frame = frame);
    cli_check((slid.slider == (R2D_SKELETON_SOFT_FEATHER + 1u)) && slid.placed && (slid.shares[5] == 1.0f) &&
                  (shown_read().soft.slider == 0u),
              "a drag of Feather to 0 gives each vertex inside the size the share 1, and shows the rings");
    (void)arm_pressed(work, frame, -6.0f, -1.0f, 0u);
    const unsigned int moved = arm_moved(work, frame, -6.0f, -2.0f);
    cli_check((moved == WORK_EDITED) && (shown_read().soft.shares[5] == 1.0f),
              "a drag writes the mesh, and keeps the shares of its press");
    arm_undone(work, frame, key);
    (void)pressed(work, frame, R2D_SKELETONVIEW_SOFT + R2D_SKELETONVIEW_SOFT_CHECK + R2D_SKELETON_SOFT_ON);
    EMBED_CALL(window_work.released, WorkCfg, .work = work, .frame = frame);
    cli_check(shown_read().soft.shares == NULL, "Soft selection off gives no share");
    EMBED_CALL(r2d_skeleton_panes.turned, R2dSkeletonEditorCfg, .at = R2D_SKELETON_PANE_MESH_TOOLS);
}

// The floating panes. The last pane to open stands over the others, and a press on a pane puts it on top. A drag of the
// title moves the pane with the pointer
static void panes_checked(Work *work, const WindowFrame *frame)
{
    const unsigned int weights = R2D_SKELETON_PANE_WEIGHTS;
    EMBED_CALL(r2d_skeleton_panes.turned, R2dSkeletonEditorCfg, .at = R2D_SKELETON_PANE_PREVIEW);
    const unsigned int last = R2D_SKELETON_PANES - 1u;
    const int opened = shown_read().panes.order[last] == R2D_SKELETON_PANE_PREVIEW;
    (void)pressed(work, frame, R2D_SKELETONVIEW_WEIGHTS + R2D_SKELETONVIEW_WEIGHTS_LIST);
    EMBED_CALL(window_work.released, WorkCfg, .work = work, .frame = frame);
    cli_check(opened && (shown_read().panes.order[last] == weights),
              "the last pane to open stands on top, and a press puts another pane on top");
    int x = 0;
    int y = 0;
    const int found = part_found(work, frame, R2D_SKELETONVIEW_WEIGHTS + 1u, &x, &y);
    (void)EMBED_CALL(window_work.press, WorkCfg, .work = work, .frame = frame, .index = R2D_SKELETONVIEW_WEIGHTS + 1u,
                     .x = x, .y = y);
    (void)moved_to(work, frame, x - 40, y + 10, 0u);
    const R2dSkeletonPanesShown dragged = shown_read().panes;
    EMBED_CALL(window_work.released, WorkCfg, .work = work, .frame = frame);
    int moved_x = 0;
    int moved_y = 0;
    const int moved = part_found(work, frame, R2D_SKELETONVIEW_WEIGHTS + 1u, &moved_x, &moved_y);
    cli_check(found && moved && (dragged.held == (weights + 1u)) && dragged.pane[weights].placed &&
                  (moved_x == (x - 40)) && (moved_y == (y + 10)) && (shown_read().panes.held == 0u),
              "a drag of the title moves the pane, and the release lets it go");
    EMBED_CALL(r2d_skeleton_panes.turned, R2dSkeletonEditorCfg, .at = R2D_SKELETON_PANE_PREVIEW);
}

// The weight of the vertex 0 of the attachment `at` of the selection on its first bone, -1 for none
static float weights_of(unsigned int at)
{
    const R2dSkeletonWeightsShown weights = shown_read().weights;
    return (at < weights.meshes) ? weights.mesh[at].table->weight[0][0] : -1.0f;
}

// The mesh and the clip as the selection, both with the bones upper and lower. The list has the bones of both, and an
// action and a brush change both as one step
static void weights_several_checked(Work *work, const WindowFrame *frame, const char *key)
{
    const unsigned int act = R2D_SKELETONVIEW_WEIGHTS_ACTION;
    (void)key_typed(work, frame, "Escape");
    (void)weights_row_pressed(work, frame, REDDO2D_TREE_ATTACHMENT, "skin", 0u);
    (void)weights_pressed(work, frame, act + R2D_SKELETON_WEIGHTS_BIND, 0u);
    (void)weights_row_pressed(work, frame, REDDO2D_TREE_BONE, "root", 0u);
    (void)key_typed(work, frame, "Escape");
    (void)EMBED_CALL(r2d_skeleton_editor.step, R2dSkeletonEditorCfg, .key = NULL);
    const int three = weights_list_is("upper lower root ");
    (void)weights_row_pressed(work, frame, REDDO2D_TREE_ATTACHMENT, "cut", MOD_CONTROL);
    weights_letter(work, frame, "g");
    (void)EMBED_CALL(r2d_skeleton_editor.step, R2dSkeletonEditorCfg, .key = NULL);
    cli_check(three && weights_list_is("upper lower ") && (shown_read().weights.meshes == 2u),
              "with a mesh and a clip selected, the list has the bones that both have");
    weights_bone_alone(work, frame, 0u);
    (void)weights_pressed(work, frame, R2D_SKELETONVIEW_WEIGHTS_BRUSH + R2D_SKELETON_WEIGHTS_TAKE, 0u);
    const float before[2] = {weights_of(0u), weights_of(1u)};
    // the two have a vertex at the left end, and the brush takes the weight of upper there
    static const float s_stroke[4] = {-6.0f, -2.0f, -6.0f, -1.0f};
    weights_dragged(work, frame, s_stroke, 0u);
    const float after[2] = {weights_of(0u), weights_of(1u)};
    arm_undone(work, frame, key);
    cli_check((after[0] < (before[0] - 0.1f)) && (after[1] < (before[1] - 0.1f)),
              "a brush changes the weights of both");
    cli_check(weights_near(weights_of(0u), before[0]) && weights_near(weights_of(1u), before[1]),
              "one undo takes back the stroke on both");
    (void)weights_pressed(work, frame, R2D_SKELETONVIEW_WEIGHTS_BRUSH + R2D_SKELETON_WEIGHTS_DIRECT, 0u);
    cli_check((weights_pressed(work, frame, act + R2D_SKELETON_WEIGHTS_REMOVE, 0u) == WORK_EDITED) &&
                  !view_holds(key, "bind root.upper 1") && weights_list_is("lower ") &&
                  (shown_read().weights.meshes == 2u),
              "Remove takes the selected bone out of both");
    arm_undone(work, frame, key);
    cli_check(weights_list_is("upper lower ") && view_holds(key, "bind root.upper 1"),
              "one undo gives the bone back to both");
    (void)weights_row_pressed(work, frame, REDDO2D_TREE_ATTACHMENT, "skin", 0u);
    (void)weights_row_pressed(work, frame, REDDO2D_TREE_ATTACHMENT, "cut", MOD_CONTROL);
    (void)weights_pressed(work, frame, act + R2D_SKELETON_WEIGHTS_BIND, 0u);
    (void)weights_row_pressed(work, frame, REDDO2D_TREE_BONE, "root", 0u);
    (void)key_typed(work, frame, "Escape");
    (void)EMBED_CALL(r2d_skeleton_editor.step, R2dSkeletonEditorCfg, .key = NULL);
    // the mesh above the clip takes lines, and the clip leads the selection
    cli_check((shown_read().weights.meshes == 2u) && weights_list_is("upper lower root "),
              "Bind on both keeps both in the selection");
    arm_undone(work, frame, key);
    cli_check((shown_read().weights.meshes == 2u) && weights_list_is("upper lower "),
              "an undo keeps both in the selection");
    weights_letter(work, frame, "c");
    (void)key_typed(work, frame, "Escape");
    (void)weights_row_pressed(work, frame, REDDO2D_TREE_ATTACHMENT, "skin", 0u);
}

// The Weights view of Spine. Bind with a mesh as the selection takes a press on each bone, and Escape binds them. Bind
// with bones as the selection takes a press on a clip. Weld takes a press on the mesh that gives its weights
static void weights_checked(Raster *raster, Work *work, const WindowFrame *frame, const Palette *palette)
{
    static const char s_net[] = "<svg xmlns=\"http://www.w3.org/2000/svg\" width=\"12\" height=\"2\"><g id=\"net\">"
                                "<rect width=\"12\" height=\"2\" fill=\"#0000ff\"/></g></svg>";
    static const char s_limb[] = "skeleton sleeve\n"
                                 "x -8\ny -8\nsize 16 16\nfps 2\nimages sleeve.svg\n"
                                 "bone root\n"
                                 "bone root.upper x -6 length 6\n"
                                 "bone root.upper.lower x 6 length 6\n"
                                 "slot root.skin attachment skin\n"
                                 "slot root.cut attachment cut\n"
                                 "skin default\n"
                                 "attachment root.skin.skin mesh path net hull 6 width 12 height 2\n"
                                 "uvs 0 0 0.5 0 1 0 1 1 0.5 1 0 1\n"
                                 "triangles 0 1 5 1 4 5 1 2 4 2 3 4\n"
                                 "vertices -6 -1 0 -1 6 -1 6 1 0 1 -6 1\n"
                                 "end\n"
                                 "attachment root.cut.cut clipping\n"
                                 "vertices -6 -1 6 -1 6 1 -6 1\n"
                                 "end\n"
                                 "end\n";
    file_written("skel/sleeve.svg", s_net);
    file_written("skel/sleeve.skeleton", s_limb);
    char key_text[NAME_MAX_LEN];
    const char *const key = view_opened("skel/sleeve.skeleton", key_text);
    char path[PATH_MAX_LEN];
    EMBED_CALL(root_internal.full, JupyterRootCtx, .root = s_root, .relative = "skel/sleeve.skeleton", .joined = path);
    (void)EMBED_CALL(r2d_skeleton_editor.opened, R2dSkeletonEditorCfg, .key = key);
    baked(path, s_limb, 1ULL);
    (void)editor_stepped(key, path);
    EMBED_CALL(r2d_skeleton_panes.turned, R2dSkeletonEditorCfg, .at = R2D_SKELETON_PANE_WEIGHTS);
    (void)weights_row_pressed(work, frame, REDDO2D_TREE_ATTACHMENT, "skin", 0u);
    cli_check(pane_shown(R2D_SKELETON_PANE_WEIGHTS) && shown_read().weights.ready && (shown_read().weights.bones == 0u),
              "the Weights pane opens on a mesh with no bones");
    (void)weights_pressed(work, frame, R2D_SKELETONVIEW_WEIGHTS_ACTION + R2D_SKELETON_WEIGHTS_BIND, 0u);
    (void)weights_row_pressed(work, frame, REDDO2D_TREE_BONE, "upper", 0u);
    (void)weights_row_pressed(work, frame, REDDO2D_TREE_BONE, "lower", 0u);
    cli_check((shown_read().weights.mode == R2D_SKELETON_WEIGHTS_BONES) && (arm_picks() == 6ULL) &&
                  view_holds(key, s_limb),
              "Bind holds each bone of a press, and the text stays");
    (void)key_typed(work, frame, "Escape");
    (void)EMBED_CALL(r2d_skeleton_editor.step, R2dSkeletonEditorCfg, .key = NULL);
    cli_check((shown_read().weights.mode == R2D_SKELETON_WEIGHTS_IDLE) && weights_list_is("upper lower ") &&
                  view_holds(key, "bind root.upper 1 0 0 1 -6 0\nbind root.upper.lower 1 0 0 1 0 0\n"),
              "Escape ends Bind, and the mesh has the bones");
    cli_check((shown_read().weights.row[0].has != 0u) && (shown_read().weights.row[1].has != 0u),
              "the first bones take weights from Auto");
    weights_actions_checked(work, frame, key);
    weights_bones_checked(work, frame, key);
    weights_helps_checked(raster, work, frame, palette, key);
    weights_tool_checked(work, frame, key);
    soft_checked(work, frame, key);
    (void)key_typed(work, frame, "Escape");
    (void)weights_row_pressed(work, frame, REDDO2D_TREE_BONE, "upper", 0u);
    (void)weights_row_pressed(work, frame, REDDO2D_TREE_BONE, "lower", MOD_CONTROL);
    (void)weights_pressed(work, frame, R2D_SKELETONVIEW_WEIGHTS_ACTION + R2D_SKELETON_WEIGHTS_BIND, 0u);
    cli_check(shown_read().weights.mode == R2D_SKELETON_WEIGHTS_MESH, "Bind with bones waits for an attachment");
    cli_check((weights_row_pressed(work, frame, REDDO2D_TREE_ATTACHMENT, "cut", 0u) == WORK_EDITED) &&
                  weights_list_is("upper lower ") && (shown_read().weights.mode == R2D_SKELETON_WEIGHTS_IDLE),
              "a press on the clip binds the bones to it");
    weights_bone_alone(work, frame, 0u);
    (void)weights_pressed(work, frame, R2D_SKELETONVIEW_WEIGHTS_LIST + 1u, MOD_CONTROL);
    (void)weights_pressed(work, frame, R2D_SKELETONVIEW_WEIGHTS_ACTION + R2D_SKELETON_WEIGHTS_SWAP, 0u);
    (void)weights_pressed(work, frame, R2D_SKELETONVIEW_WEIGHTS_ACTION + R2D_SKELETON_WEIGHTS_WELD, 0u);
    (void)weights_pressed(work, frame, R2D_SKELETONVIEW_WEIGHTS_OPTION, 0u);
    cli_check(shown_read().weights.mode == R2D_SKELETON_WEIGHTS_WELDING, "Weld with All waits for an attachment");
    cli_check((weights_row_pressed(work, frame, REDDO2D_TREE_ATTACHMENT, "skin", 0u) == WORK_EDITED) &&
                  weights_list_is("upper lower ") && (shown_read().shape_type == REDDO2D_ATTACHMENT_CLIPPING),
              "a press on the mesh gives its weights to the clip, which stays the selection");
    weights_several_checked(work, frame, key);
    panes_checked(work, frame);
    (void)pressed(work, frame, R2D_SKELETONVIEW_WEIGHTS + 2u);
    cli_check(!pane_shown(R2D_SKELETON_PANE_WEIGHTS), "the close mark closes the pane");
}

// a press and its release on the part `at` of the pane `pane`, with `clicks` presses in a row
static int list_pressed(Work *work, const WindowFrame *frame, unsigned int part, unsigned int clicks)
{
    const int answer = key_pressed(work, frame, part, 0, 0, 0u, clicks);
    EMBED_CALL(window_work.released, WorkCfg, .work = work, .frame = frame);
    return answer;
}

// 1 where the entry `entry` of the list `list` is the row of the tree named `name`
static int list_holds(unsigned int list, unsigned int entry, const char *name)
{
    const R2dSkeletonEditorShown shown = shown_read();
    const unsigned int row = shown.lists.rows[list][entry];
    return (row < shown.rows) && EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = shown.tree[row].name, .other = name,
                                            .cap = REDDO2D_CHAIN_BYTES);
}

// the attachment of the one outline on show, by its line in the text of the check, 0 for none
static unsigned int list_outlined(void)
{
    const R2dSkeletonEditorShown shown = shown_read();
    return (shown.outline_count != 0u) && (shown.outlines[0].attachment != REDDO2D_NONE)
               ? (shown.outlines[0].attachment + 1u)
               : 0u;
}

// The Animations view and the Skins view of Spine. A press on a name makes it the active one, and a pin keeps a skin on
// show. The top pin wins, and the active skin wins over each pin where it has none
static void lists_checked(Work *work, const WindowFrame *frame)
{
    static const char s_pinned[] = "skeleton pinned\n"
                                   "x -8\n"
                                   "y -8\n"
                                   "size 16 16\n"
                                   "fps 2\n"
                                   "bone root length 4\n"
                                   "slot root.trim attachment rim\n"
                                   "skin default\n"
                                   "end\n"
                                   "skin crown\n"
                                   "attachment root.trim.rim boundingbox\n"
                                   "vertices -6 -6 -2 -6 -2 -2\n"
                                   "end\n"
                                   "end\n"
                                   "skin helm\n"
                                   "attachment root.trim.rim boundingbox\n"
                                   "vertices 2 2 6 2 6 6\n"
                                   "end\n"
                                   "end\n"
                                   "animation nod\n"
                                   "time 0\n"
                                   "root.rotate(deg 0)\n"
                                   "end\n"
                                   "animation sway\n"
                                   "time 0\n"
                                   "root.rotate(deg 0)\n"
                                   "time 1\n"
                                   "root.rotate(deg 10)\n"
                                   "end\n";
    file_written("skel/pinned.skeleton", s_pinned);
    char key_text[NAME_MAX_LEN];
    const char *const key = view_opened("skel/pinned.skeleton", key_text);
    (void)EMBED_CALL(r2d_skeleton_editor.opened, R2dSkeletonEditorCfg, .key = key);
    baked("skel/pinned.skeleton", s_pinned, 1ULL);
    (void)editor_stepped(key, "skel/pinned.skeleton");
    EMBED_CALL(r2d_skeleton_panes.turned, R2dSkeletonEditorCfg, .at = R2D_SKELETON_PANE_SKINS);
    const unsigned int skins = R2D_SKELETON_LIST_SKINS;
    const unsigned int pins = R2D_SKELETON_LIST_PINS;
    cli_check((shown_read().lists.count[skins] == 3u) && list_holds(skins, 0u, "default") &&
                  list_holds(skins, 1u, "crown") && list_holds(skins, 2u, "helm") && (list_outlined() == 0u),
              "the Skins view lists each skin, and with no active skin the `slot` shows nothing");
    (void)list_pressed(work, frame, R2D_SKELETONVIEW_SKINS + R2D_SKELETONVIEW_LIST_NAME + 2u, 1u);
    const unsigned int helm = list_outlined();
    const unsigned int row = shown_read().lists.rows[skins][2];
    cli_check((helm != 0u) && (shown_read().lists.active[1] == row) &&
                  (shown_read().tree[row].dot == R2D_SKELETON_TREE_DOT_ON),
              "a press on a name makes the skin the active one, as its visibility dot does");
    (void)list_pressed(work, frame, R2D_SKELETONVIEW_SKINS + R2D_SKELETONVIEW_LIST_PIN + 1u, 1u);
    cli_check((shown_read().lists.count[pins] == 1u) && list_holds(pins, 0u, "crown") &&
                  (shown_read().lists.pinned == 2u) && (list_outlined() == helm),
              "a press on a pin puts the skin into the pinned skins, and the active skin wins over it");
    (void)list_pressed(work, frame, R2D_SKELETONVIEW_SKINS + R2D_SKELETONVIEW_LIST_NAME, 1u);
    const unsigned int crown = list_outlined();
    cli_check((crown != 0u) && (crown != helm) && (shown_read().lists.active[1] == REDDO2D_NONE),
              "a press on `default` makes no skin active, and the pinned skin stays on show");
    (void)arm_pressed(work, frame, -6.0f, -6.0f, 0u);
    EMBED_CALL(window_work.released, WorkCfg, .work = work, .frame = frame);
    cli_check(shown_read().shape_slot == REDDO2D_NONE,
              "a press in the viewport takes no attachment of a skin that is not active");
    (void)list_pressed(work, frame, R2D_SKELETONVIEW_SKINS + R2D_SKELETONVIEW_LIST_PIN + 2u, 1u);
    cli_check(list_holds(pins, 0u, "helm") && list_holds(pins, 1u, "crown") && (list_outlined() == helm),
              "a new pin goes on top, and the top pin wins");
    int x = 0;
    int y = 0;
    int lower_x = 0;
    int lower_y = 0;
    const unsigned int first = R2D_SKELETONVIEW_SKINS + R2D_SKELETONVIEW_LIST_PINNED;
    const int found = part_found(work, frame, first, &x, &y) && part_found(work, frame, first + 1u, &lower_x, &lower_y);
    (void)EMBED_CALL(window_work.press, WorkCfg, .work = work, .frame = frame, .index = first, .x = x, .y = y);
    (void)moved_to(work, frame, lower_x, lower_y, 0u);
    const unsigned int held = shown_read().lists.held;
    EMBED_CALL(window_work.released, WorkCfg, .work = work, .frame = frame);
    cli_check(found && (held == 2u) && (shown_read().lists.held == 0u) && list_holds(pins, 0u, "crown") &&
                  list_holds(pins, 1u, "helm") && (list_outlined() == crown),
              "a drag of a pinned skin changes the order, and the viewport follows");
    const int made = list_pressed(work, frame, R2D_SKELETONVIEW_SKINS + R2D_SKELETONVIEW_LIST_BUTTON, 1u);
    (void)EMBED_CALL(r2d_skeleton_editor.step, R2dSkeletonEditorCfg, .key = NULL);
    cli_check((made == (int)WORK_EDITED) && (shown_read().lists.count[skins] == 4u) && list_holds(pins, 0u, "crown") &&
                  list_holds(pins, 1u, "helm"),
              "New makes a skin, and the pins stay on their skins");
    const ViewInput undo = {.type = EDITOR_VIEW_KEY, .name = "undo"};
    view_input(key, &undo);
    (void)EMBED_CALL(r2d_skeleton_editor.step, R2dSkeletonEditorCfg, .key = NULL);
    (void)list_pressed(work, frame, R2D_SKELETONVIEW_SKINS + R2D_SKELETONVIEW_LIST_UNPIN, 1u);
    (void)list_pressed(work, frame, R2D_SKELETONVIEW_SKINS + R2D_SKELETONVIEW_LIST_UNPIN, 1u);
    cli_check((shown_read().lists.count[pins] == 0u) && (shown_read().lists.pinned == 0u) && (list_outlined() == 0u),
              "a press on the pin of a pinned skin takes it off");
    (void)list_pressed(work, frame, R2D_SKELETONVIEW_SKINS + R2D_SKELETONVIEW_LIST_NAME + 1u, 2u);
    cli_check(loom_asks(R2D_SKELETON_TREE_RENAME, "crown"), "a double press on a name opens Rename");
    (void)key_typed(work, frame, "Escape");
    EMBED_CALL(r2d_skeleton_panes.turned, R2dSkeletonEditorCfg, .at = R2D_SKELETON_PANE_SKINS);
    EMBED_CALL(r2d_skeleton_panes.turned, R2dSkeletonEditorCfg, .at = R2D_SKELETON_PANE_ANIMATIONS);
    const unsigned int animations = R2D_SKELETON_LIST_ANIMATIONS;
    cli_check((shown_read().lists.count[animations] == 2u) && list_holds(animations, 0u, "nod") &&
                  list_holds(animations, 1u, "sway"),
              "the Animations view lists each animation");
    (void)list_pressed(work, frame, R2D_SKELETONVIEW_ANIMATIONS + R2D_SKELETONVIEW_LIST_NAME + 1u, 1u);
    cli_check((shown_read().mode == R2D_SKELETON_EDITOR_ANIMATE) && (shown_read().span->frames == 2u) &&
                  (shown_read().lists.active[0] == shown_read().lists.rows[animations][1]),
              "a press on a name makes the animation the active one in animate mode");
    cli_check((right_pressed(work, frame, R2D_SKELETONVIEW_ANIMATIONS + R2D_SKELETONVIEW_LIST_NAME) == WORK_CURSOR) &&
                  (shown_read().lists.active[0] == shown_read().lists.rows[animations][1]),
              "a right press on a name selects the animation in the tree, and the active one stays");
    EMBED_CALL(r2d_skeleton_panes.turned, R2dSkeletonEditorCfg, .at = R2D_SKELETON_PANE_ANIMATIONS);
    (void)pressed(work, frame, R2D_SKELETONVIEW_MODE);
    EMBED_CALL(window_work.released, WorkCfg, .work = work, .frame = frame);
    EMBED_CALL(r2d_skeleton_editor.closed, R2dSkeletonEditorCfg, .key = key);
}

// 1 where the field `field` of Slot Color shows `text`
static int tint_reads(unsigned int field, const char *text)
{
    const char *const own = shown_read().tint.texts[field];
    return (own != NULL) &&
           EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = own, .other = text, .cap = R2D_SKELETON_FIELD_BYTES);
}

// The part `part` of Slot Color pressed at its middle, a drag from there by `x` and `y` pixels, and the release
static void tint_dragged(Work *work, const WindowFrame *frame, unsigned int part, int x, int y)
{
    int middle_x = 0;
    int middle_y = 0;
    const unsigned int index = R2D_SKELETONVIEW_TINT + part;
    (void)part_found(work, frame, index, &middle_x, &middle_y);
    (void)key_pressed(work, frame, index, middle_x, middle_y, 0u, 1u);
    if ((x != 0) || (y != 0))
    {
        (void)moved_to(work, frame, middle_x + x, middle_y + y, 0u);
    }
    EMBED_CALL(window_work.released, WorkCfg, .work = work, .frame = frame);
}

// The Slot Color view of Spine. It takes the color of each selected `slot`, and of the `slot` of a selected attachment
static void tint_checked(Work *work, const WindowFrame *frame)
{
    static const char s_tints[] = "skeleton tints\n"
                                  "x -8\n"
                                  "y -8\n"
                                  "size 16 16\n"
                                  "fps 2\n"
                                  "bone root length 4\n"
                                  "slot root.hat color ff000080 attachment brim\n"
                                  "slot root.coat\n"
                                  "slot root.belt color 00ff00ff\n"
                                  "skin default\n"
                                  "attachment root.hat.brim boundingbox\n"
                                  "vertices -6 -6 -2 -6 -2 -2\n"
                                  "end\n"
                                  "end\n"
                                  "animation nod\n"
                                  "time 0\n"
                                  "root.rotate(deg 0)\n"
                                  "time 1\n"
                                  "root.rotate(deg 10)\n"
                                  "end\n";
    file_written("skel/tints.skeleton", s_tints);
    char key_text[NAME_MAX_LEN];
    const char *const key = view_opened("skel/tints.skeleton", key_text);
    (void)EMBED_CALL(r2d_skeleton_editor.opened, R2dSkeletonEditorCfg, .key = key);
    baked("skel/tints.skeleton", s_tints, 1ULL);
    (void)editor_stepped(key, "skel/tints.skeleton");
    EMBED_CALL(r2d_skeleton_panes.turned, R2dSkeletonEditorCfg, .at = R2D_SKELETON_PANE_SLOT_COLOR);
    (void)pressed(work, frame, R2D_SKELETONVIEW_ROWS + tree_row_found(REDDO2D_TREE_BONE, "root"));
    cli_check(!shown_read().tint.offered, "with a bone as the selection, Slot Color has no `slot`");
    (void)pressed(work, frame, R2D_SKELETONVIEW_ROWS + tree_row_found(REDDO2D_TREE_SLOT, "hat"));
    EMBED_CALL(window_work.released, WorkCfg, .work = work, .frame = frame);
    cli_check(shown_read().tint.offered && tint_reads(R2D_SKELETON_TINT_HUE, "0") &&
                  tint_reads(R2D_SKELETON_TINT_SATURATION, "100") && tint_reads(R2D_SKELETON_TINT_BRIGHTNESS, "100") &&
                  tint_reads(R2D_SKELETON_TINT_RED, "255") && tint_reads(R2D_SKELETON_TINT_GREEN, "0") &&
                  tint_reads(R2D_SKELETON_TINT_ALPHA, "128") && tint_reads(R2D_SKELETON_TINT_HEX, "ff000080"),
              "Slot Color shows the numbers of the selected `slot`");
    (void)pressed(work, frame, R2D_SKELETONVIEW_ROWS + tree_row_found(REDDO2D_TREE_ATTACHMENT, "brim"));
    EMBED_CALL(window_work.released, WorkCfg, .work = work, .frame = frame);
    cli_check(shown_read().tint.offered && tint_reads(R2D_SKELETON_TINT_HEX, "ff000080"),
              "with an attachment as the selection, Slot Color shows its `slot`");
    tint_dragged(work, frame, R2D_SKELETONVIEW_TINT_BAR + R2D_SKELETON_TINT_HELD_ALPHA, 0, -4000);
    cli_check(view_holds(key, "slot root.hat color ff0000ff attachment brim\n") &&
                  view_holds(key, "slot root.belt color 00ff00ff\n"),
              "a drag to the top of the alpha gives that `slot` its whole alpha");
    (void)pressed(work, frame, R2D_SKELETONVIEW_ROWS + tree_row_found(REDDO2D_TREE_SLOT, "hat"));
    (void)EMBED_CALL(window_work.press, WorkCfg, .work = work, .frame = frame,
                     .index = R2D_SKELETONVIEW_ROWS + tree_row_found(REDDO2D_TREE_SLOT, "coat"), .mods = MOD_CONTROL);
    EMBED_CALL(window_work.released, WorkCfg, .work = work, .frame = frame);
    tint_dragged(work, frame, R2D_SKELETONVIEW_TINT_BAR + R2D_SKELETON_TINT_HELD_ALPHA, 0, 4000);
    cli_check(view_holds(key, "slot root.hat color ff000000 attachment brim\nslot root.coat color ffffff00\n"
                              "slot root.belt color 00ff00ff\n"),
              "the alpha goes to each selected `slot`, and each keeps its color");
    const ViewInput undo = {.type = EDITOR_VIEW_KEY, .name = "undo"};
    view_input(key, &undo);
    cli_check(view_holds(key, "slot root.hat color ff0000ff attachment brim\nslot root.coat\n"),
              "one undo takes back the drag from each `slot`");
    cli_check(EMBED_CALL(r2d_skeleton_slot.blended, R2dSkeletonEditorCfg, .at = REDDO2D_BLEND_SCREEN) &&
                  view_holds(key, "slot root.hat color ff0000ff attachment brim blend screen\n"
                                  "slot root.coat blend screen\nslot root.belt color 00ff00ff\n"),
              "Blending goes to each selected `slot`");
    view_input(key, &undo);
    cli_check(EMBED_CALL(r2d_skeleton_slot.tinted, R2dSkeletonEditorCfg, .key = NULL) &&
                  view_holds(key, "slot root.hat color ff0000ff attachment brim dark 000000\n"
                                  "slot root.coat dark 000000\nslot root.belt color 00ff00ff\n"),
              "Tint Black goes to each selected `slot`");
    view_input(key, &undo);
    cli_check(view_holds(key, "slot root.hat color ff0000ff attachment brim\nslot root.coat\n"),
              "one undo takes Tint Black from each of them");
    (void)pressed(work, frame, R2D_SKELETONVIEW_ROWS + tree_row_found(REDDO2D_TREE_SLOT, "belt"));
    EMBED_CALL(window_work.released, WorkCfg, .work = work, .frame = frame);
    tint_dragged(work, frame, R2D_SKELETONVIEW_TINT_BAR + R2D_SKELETON_TINT_HELD_BAR, 0, 4000);
    cli_check(view_holds(key, "slot root.belt color 000000ff\n") && tint_reads(R2D_SKELETON_TINT_HUE, "120") &&
                  tint_reads(R2D_SKELETON_TINT_SATURATION, "100"),
              "the foot of the bar of the brightness is black, and the hue and the saturation stay");
    tint_dragged(work, frame, R2D_SKELETONVIEW_TINT_BAR + R2D_SKELETON_TINT_HELD_BAR, 0, -4000);
    cli_check(view_holds(key, "slot root.belt color 00ff00ff\n"), "the top of the bar gives the color again");
    tint_dragged(work, frame, R2D_SKELETONVIEW_TINT_BAR + R2D_SKELETON_TINT_HELD_AREA, 0, -4000);
    cli_check(shown_read().tint.color >= 0xff000000u, "red stands at the top of the wheel");
    const unsigned int radio = R2D_SKELETONVIEW_TINT + R2D_SKELETONVIEW_TINT_RADIO;
    (void)list_pressed(work, frame, radio + R2D_SKELETON_TINT_RED, 1u);
    tint_dragged(work, frame, R2D_SKELETONVIEW_TINT_BAR + R2D_SKELETON_TINT_HELD_BAR, 0, 4000);
    tint_dragged(work, frame, R2D_SKELETONVIEW_TINT_BAR + R2D_SKELETON_TINT_HELD_AREA, 4000, 4000);
    cli_check((shown_read().tint.channel == R2D_SKELETON_TINT_RED) &&
                  view_holds(key, "slot root.belt color 0000ffff\n"),
              "with R on, the bar has the red, and the area has the blue across and the green up");
    (void)list_pressed(work, frame, radio + R2D_SKELETON_TINT_BRIGHTNESS, 1u);
    const unsigned int field = R2D_SKELETONVIEW_TINT + R2D_SKELETONVIEW_TINT_FIELD;
    (void)list_pressed(work, frame, field + R2D_SKELETON_TINT_GREEN, 1u);
    (void)field_typed(work, frame, "300");
    (void)key_typed(work, frame, "Enter");
    cli_check(view_holds(key, "slot root.belt color 00ffffff\n"), "a typed number goes to the most of its field");
    (void)list_pressed(work, frame, field + R2D_SKELETON_TINT_HEX, 1u);
    (void)field_typed(work, frame, "10203040");
    (void)key_typed(work, frame, "Enter");
    cli_check(view_holds(key, "slot root.belt color 10203040\n"), "the last field takes eight hex digits");
    (void)list_pressed(work, frame, field + R2D_SKELETON_TINT_HEX, 1u);
    (void)field_typed(work, frame, "ffffffff");
    (void)key_typed(work, frame, "Enter");
    cli_check(view_holds(key, "slot root.belt\n"), "white with a whole alpha has no key");
    const int wide = shown_read().tint.small;
    (void)list_pressed(work, frame, R2D_SKELETONVIEW_TINT + R2D_SKELETONVIEW_TINT_SIZE, 1u);
    int x = 0;
    int y = 0;
    cli_check(!wide && shown_read().tint.small && !part_found(work, frame, field + R2D_SKELETON_TINT_HEX, &x, &y),
              "the button of the title hides the numbers");
    (void)list_pressed(work, frame, R2D_SKELETONVIEW_TINT + R2D_SKELETONVIEW_TINT_SIZE, 1u);
    EMBED_CALL(r2d_skeleton_editor.moded, R2dSkeletonEditorCfg, .mode = R2D_SKELETON_EDITOR_ANIMATE);
    (void)pressed(work, frame, R2D_SKELETONVIEW_ROWS + tree_row_found(REDDO2D_TREE_SLOT, "belt"));
    EMBED_CALL(window_work.released, WorkCfg, .work = work, .frame = frame);
    tint_dragged(work, frame, R2D_SKELETONVIEW_TINT_BAR + R2D_SKELETON_TINT_HELD_BAR, 0, 4000);
    cli_check(view_holds(key, "slot root.belt\n") && tint_reads(R2D_SKELETON_TINT_HEX, "000000ff"),
              "in animate mode the color is a change that no key holds");
    (void)k_typed(work, frame);
    cli_check(view_holds(key, "root.belt.rgba(000000ff)\n"), "K keys the color of the `slot`");
    EMBED_CALL(r2d_skeleton_panes.turned, R2dSkeletonEditorCfg, .at = R2D_SKELETON_PANE_SLOT_COLOR);
    (void)pressed(work, frame, R2D_SKELETONVIEW_MODE);
    EMBED_CALL(window_work.released, WorkCfg, .work = work, .frame = frame);
    EMBED_CALL(r2d_skeleton_editor.closed, R2dSkeletonEditorCfg, .key = key);
}

// The number `number` typed into the slider `part` of a floating pane, and Enter. The answer is that of Enter
static int slider_typed(Work *work, const WindowFrame *frame, unsigned int part, const char *number)
{
    (void)list_pressed(work, frame, part, 1u);
    (void)field_typed(work, frame, number);
    return key_typed(work, frame, "Enter");
}

// the height of the tip of the root on show, which turns with the animation
static float playback_tip(void)
{
    return shown_read().bones[0].y1;
}

// 1 where the tip of the root on show stands at `tip`
static int playback_stands(float tip)
{
    const float off = playback_tip() - tip;
    return (off < 0.001f) && (off > -0.001f);
}

// The Playback view of Spine. The play shows poses between the frames with Interpolated on, and at the speed of the
// view. Timeline FPS leaves each key on its frame
static void playback_checked(Work *work, const WindowFrame *frame)
{
    static const char s_played[] = "skeleton played\n"
                                   "x -8\n"
                                   "y -8\n"
                                   "size 16 16\n"
                                   "fps 2\n"
                                   "bone root length 4\n"
                                   "animation nod\n"
                                   "time 0\n"
                                   "root.rotate(deg 0)\n"
                                   "time 1\n"
                                   "root.rotate(deg 80)\n"
                                   "end\n";
    file_written("skel/played.skeleton", s_played);
    char key_text[NAME_MAX_LEN];
    const char *const key = view_opened("skel/played.skeleton", key_text);
    (void)EMBED_CALL(r2d_skeleton_editor.opened, R2dSkeletonEditorCfg, .key = key);
    baked("skel/played.skeleton", s_played, 1ULL);
    (void)editor_stepped(key, "skel/played.skeleton");
    EMBED_CALL(r2d_skeleton_editor.moded, R2dSkeletonEditorCfg, .mode = R2D_SKELETON_EDITOR_ANIMATE);
    EMBED_CALL(r2d_skeleton_panes.turned, R2dSkeletonEditorCfg, .at = R2D_SKELETON_PANE_PLAYBACK);
    const unsigned int check = R2D_SKELETONVIEW_PLAYBACK + R2D_SKELETONVIEW_PLAYBACK_CHECK;
    (void)list_pressed(work, frame, check + R2D_SKELETON_PLAYBACK_INTERPOLATED, 1u);
    const R2dSkeletonPlaybackShown first = shown_read().playback;
    cli_check((first.sliders[R2D_SKELETON_PLAYBACK_FPS] == 2u) &&
                  (first.sliders[R2D_SKELETON_PLAYBACK_SPEED] == 100u) &&
                  (first.checks == (1u << R2D_SKELETON_PLAYBACK_INTERPOLATED)),
              "Playback shows the fps of the text and the speed 100, and a press turns Interpolated on");
    const float rest = playback_tip();
    (void)EMBED_CALL(r2d_skeleton_editor.played, R2dSkeletonEditorCfg, .control = R2D_SKELETON_EDITOR_PLAY,
                     .now_ms = 1000ULL);
    const unsigned long long soon = EMBED_CALL(r2d_skeleton_editor.deadline_ms, R2dSkeletonEditorCfg, .key = NULL);
    (void)EMBED_CALL(r2d_skeleton_editor.step, R2dSkeletonEditorCfg, .now_ms = 1250ULL);
    const float between = playback_tip();
    const unsigned int between_at = shown_read().at;
    cli_check(near(shown_read().moment, 0.5f), "the line of the frame on show stands between the two frames");
    (void)EMBED_CALL(r2d_skeleton_editor.step, R2dSkeletonEditorCfg, .now_ms = 1500ULL);
    const float next = playback_tip();
    // the tip goes one way from the first frame to the next one
    cli_check((soon == 1016ULL) && (between_at == 0u) && (shown_read().at == 1u) &&
                  (((between - rest) * (next - between)) > 0.0f),
              "with Interpolated on, a play shows a pose between two frames");
    (void)list_pressed(work, frame, check + R2D_SKELETON_PLAYBACK_INTERPOLATED, 1u);
    (void)EMBED_CALL(r2d_skeleton_editor.step, R2dSkeletonEditorCfg, .now_ms = 1750ULL);
    cli_check(playback_stands(next), "with Interpolated off, a play shows the frames alone");
    (void)EMBED_CALL(r2d_skeleton_editor.played, R2dSkeletonEditorCfg, .control = R2D_SKELETON_EDITOR_FIRST);
    (void)list_pressed(work, frame, R2D_SKELETONVIEW_PLAYBACK + R2D_SKELETONVIEW_PLAYBACK_SPEED + 4u, 1u);
    (void)EMBED_CALL(r2d_skeleton_editor.played, R2dSkeletonEditorCfg, .control = R2D_SKELETON_EDITOR_PLAY,
                     .now_ms = 3000ULL);
    cli_check((shown_read().playback.sliders[R2D_SKELETON_PLAYBACK_SPEED] == 200u) &&
                  (EMBED_CALL(r2d_skeleton_editor.deadline_ms, R2dSkeletonEditorCfg, .key = NULL) == 3250ULL),
              "the button 200% halves the time of a frame");
    (void)EMBED_CALL(r2d_skeleton_editor.played, R2dSkeletonEditorCfg, .control = R2D_SKELETON_EDITOR_FIRST);
    (void)EMBED_CALL(r2d_skeleton_editor.played, R2dSkeletonEditorCfg, .control = R2D_SKELETON_EDITOR_NEXT);
    (void)list_pressed(work, frame, check + R2D_SKELETON_PLAYBACK_STEPPED, 1u);
    cli_check((shown_read().at == 1u) && playback_stands(rest),
              "with Stepped on, a frame between two keys holds the first of them");
    (void)list_pressed(work, frame, check + R2D_SKELETON_PLAYBACK_STEPPED, 1u);
    (void)list_pressed(work, frame, R2D_SKELETONVIEW_PLAYBACK + R2D_SKELETONVIEW_PLAYBACK_SPEED + 3u, 1u);
    EMBED_CALL(r2d_skeleton_playback.slid, R2dSkeletonEditorCfg, .at = R2D_SKELETON_PLAYBACK_FPS, .to = 4u);
    cli_check((shown_read().playback.sliders[R2D_SKELETON_PLAYBACK_FPS] == 4u) && view_holds(key, s_played),
              "a drag of Timeline FPS shows its number, and the text waits");
    EMBED_CALL(window_work.released, WorkCfg, .work = work, .frame = frame);
    cli_check(view_holds(key, "fps 4\n") && view_holds(key, "time 0.5\nroot.rotate(deg 80)\n") &&
                  (shown_read().playback.sliders[R2D_SKELETON_PLAYBACK_FPS] == 4u),
              "the release gives the text the fps, and the key stays on its frame");
    const ViewInput undo = {.type = EDITOR_VIEW_KEY, .name = "undo"};
    view_input(key, &undo);
    cli_check(view_holds(key, s_played), "one undo takes back the fps and each time");
    const unsigned int rate = R2D_SKELETONVIEW_PLAYBACK + R2D_SKELETONVIEW_PLAYBACK_SLIDER + R2D_SKELETON_PLAYBACK_FPS;
    const int rated = slider_typed(work, frame, rate, "8");
    cli_check((rated == (int)WORK_EDITED) && view_holds(key, "fps 8\n"),
              "a typed Timeline FPS goes into the text at Enter");
    view_input(key, &undo);
    EMBED_CALL(r2d_skeleton_panes.turned, R2dSkeletonEditorCfg, .at = R2D_SKELETON_PANE_PLAYBACK);
    (void)pressed(work, frame, R2D_SKELETONVIEW_MODE);
    EMBED_CALL(window_work.released, WorkCfg, .work = work, .frame = frame);
    EMBED_CALL(r2d_skeleton_editor.closed, R2dSkeletonEditorCfg, .key = key);
}

// the pixel `x`, `y` of the images of the ghosts, 0 past them
static Color ghost_pixel(unsigned int x, unsigned int y)
{
    const R2dSheetFrame layer = shown_read().ghosts.layer;
    Color pixel = 0u;
    const int held =
        r2d_skeleton_editor_row(&(WindowImageRowCfg){.page = layer.page, .x = x, .y = y, .width = 1u, .out = &pixel});
    return held ? pixel : 0u;
}

// 1 where the images of the ghosts cover the box `x`, `y`, `width`, `height` of the frame
static int ghosts_cover(int x, int y, unsigned int width, unsigned int height)
{
    const R2dSheetFrame layer = shown_read().ghosts.layer;
    return (layer.offset_x == x) && (layer.offset_y == y) && (layer.width == width) && (layer.height == height);
}

// the slider `at` of `Ghosting` put at the number `number`, and let go
static void ghosts_slid(Work *work, const WindowFrame *frame, unsigned int at, float number)
{
    const float share = (at >= R2D_SKELETON_GHOST_OFFSETS) ? (0.5f + (number / (2.0f * R2D_SKELETON_GHOST_OFFSET_MOST)))
                                                           : (number / R2D_SKELETON_GHOST_FRAMES_MOST);
    EMBED_CALL(r2d_skeleton_ghosts.slid, R2dSkeletonEditorCfg, .at = at, .place = share);
    EMBED_CALL(window_work.released, WorkCfg, .work = work, .frame = frame);
}

// the pixel `x`, `y` of the layer of Highlight attachments, 0 where it has none
static Color highlight_pixel(unsigned int x, unsigned int y)
{
    const R2dSheetFrame layer = shown_read().highlight;
    Color pixel = 0u;
    const int held =
        r2d_skeleton_editor_row(&(WindowImageRowCfg){.page = layer.page, .x = x, .y = y, .width = 1u, .out = &pixel});
    return held ? pixel : 0u;
}

// 1 where the layer of Highlight attachments covers the box `x`, `y`, `width`, `height` of the frame
static int highlight_covers(int x, int y, unsigned int width, unsigned int height)
{
    const R2dSheetFrame layer = shown_read().highlight;
    return (layer.offset_x == x) && (layer.offset_y == y) && (layer.width == width) && (layer.height == height);
}

// Highlight attachments of Spine: the edge of the image under the pointer shows, and so does that of the selected image
static void highlight_checked(Work *work, const WindowFrame *frame)
{
    static const char s_marquee[] = "skeleton marquee\n"
                                    "x -8\n"
                                    "y -8\n"
                                    "size 16 16\n"
                                    "fps 2\n"
                                    "bone root\n"
                                    "slot root.near attachment near\n"
                                    "slot root.far attachment far color ffffff00\n"
                                    "skin default\n"
                                    "attachment root.near.near region x -4\n"
                                    "rect -2 -2 4 4 color ff0000ff\n"
                                    "end\n"
                                    "attachment root.far.far region x 4\n"
                                    "rect -2 -2 4 4 color 00ff00ff\n"
                                    "end\n"
                                    "end\n";
    file_written("skel/marquee.skeleton", s_marquee);
    char key_text[NAME_MAX_LEN];
    const char *const key = view_opened("skel/marquee.skeleton", key_text);
    (void)EMBED_CALL(r2d_skeleton_editor.opened, R2dSkeletonEditorCfg, .key = key);
    baked("skel/marquee.skeleton", s_marquee, 1ULL);
    (void)editor_stepped(key, "skel/marquee.skeleton");
    EMBED_CALL(r2d_skeleton_editor.moded, R2dSkeletonEditorCfg, .mode = R2D_SKELETON_EDITOR_SETUP);
    EMBED_CALL(r2d_skeleton_bones.cleared, R2dSkeletonEditorCfg, .key = NULL);
    arm_pointed(work, frame, 0.0f, 6.0f);
    cli_check(highlight_covers(0, 0, 0u, 0u), "no edge shows with the pointer off each image and no selection");
    arm_pointed(work, frame, -4.0f, 1.0f);
    cli_check(highlight_covers(0, 4, 8u, 8u), "the edge of the image under the pointer shows");
    cli_check((highlight_pixel(2u, 2u) == 0xa0a0a0a0u) && (highlight_pixel(5u, 4u) == 0xa0a0a0a0u) &&
                  (highlight_pixel(3u, 3u) == 0u) && (highlight_pixel(1u, 2u) == 0u),
              "the edge is one pixel round the image, inside it");
    arm_pointed(work, frame, 0.0f, 6.0f);
    cli_check(highlight_covers(0, 0, 0u, 0u), "the edge goes with the pointer");
    (void)arm_pressed(work, frame, 4.0f, 1.0f, 0u);
    EMBED_CALL(window_work.released, WorkCfg, .work = work, .frame = frame);
    arm_pointed(work, frame, 0.0f, 6.0f);
    cli_check((shown_read().shape_slot == 1u) && highlight_covers(8, 4, 8u, 8u) &&
                  (highlight_pixel(2u, 2u) == 0xffffffffu),
              "the edge of the selected image shows, also where its slot is clear");
    arm_pointed(work, frame, -4.0f, 1.0f);
    cli_check(highlight_covers(0, 4, 16u, 8u) && (highlight_pixel(2u, 2u) == 0xa0a0a0a0u) &&
                  (highlight_pixel(10u, 2u) == 0xffffffffu),
              "the selected image and the image under the pointer show their edges at once");
    setting_put(R2D_SKELETON_SETTING_HIGHLIGHT, 0);
    cli_check(highlight_covers(0, 0, 0u, 0u), "with Highlight attachments off, no edge shows");
    setting_put(R2D_SKELETON_SETTING_HIGHLIGHT, 1);
    cli_check(highlight_covers(0, 4, 16u, 8u), "with Highlight attachments on, the edges show again");
    EMBED_CALL(r2d_skeleton_editor.closed, R2dSkeletonEditorCfg, .key = key);
    view_ended(key);
}

// The `Ghosting` view of Spine. The box of the skeleton moves one unit to the right in each frame, and so the place of
// a ghost tells its frame
static void ghosts_checked(Work *work, const WindowFrame *frame)
{
    static const char s_ghostly[] = "skeleton ghostly\n"
                                    "x -8\n"
                                    "y -8\n"
                                    "size 32 16\n"
                                    "fps 4\n"
                                    "bone root\n"
                                    "bone root.cart\n"
                                    "bone root.idle length 2\n"
                                    "slot root.cart.box attachment crate\n"
                                    "skin default\n"
                                    "attachment root.cart.box.crate region\n"
                                    "rect -2 -2 4 4 color 0000ffff\n"
                                    "end\n"
                                    "end\n"
                                    "animation roll\n"
                                    "time 0\n"
                                    "root.cart.translate(px 0 0)\n"
                                    "time 1\n"
                                    "root.cart.translate(px 4 0)\n"
                                    "time 2\n"
                                    "root.cart.translate(px 8 0)\n"
                                    "end\n";
    file_written("skel/ghostly.skeleton", s_ghostly);
    char key_text[NAME_MAX_LEN];
    const char *const key = view_opened("skel/ghostly.skeleton", key_text);
    (void)EMBED_CALL(r2d_skeleton_editor.opened, R2dSkeletonEditorCfg, .key = key);
    baked("skel/ghostly.skeleton", s_ghostly, 1ULL);
    (void)editor_stepped(key, "skel/ghostly.skeleton");
    EMBED_CALL(r2d_skeleton_editor.moded, R2dSkeletonEditorCfg, .mode = R2D_SKELETON_EDITOR_ANIMATE);
    (void)EMBED_CALL(r2d_skeleton_editor.played, R2dSkeletonEditorCfg, .control = R2D_SKELETON_EDITOR_FIRST);
    for (unsigned int step = 0u; step < 4u; step += 1u)
    {
        (void)EMBED_CALL(r2d_skeleton_editor.played, R2dSkeletonEditorCfg, .control = R2D_SKELETON_EDITOR_NEXT);
    }
    const int looped = shown_read().loop;
    if (!looped)
    {
        (void)EMBED_CALL(r2d_skeleton_editor.played, R2dSkeletonEditorCfg, .control = R2D_SKELETON_EDITOR_LOOP);
    }
    EMBED_CALL(r2d_skeleton_panes.turned, R2dSkeletonEditorCfg, .at = R2D_SKELETON_PANE_GHOSTING);
    const R2dSkeletonGhostsShown first = shown_read().ghosts;
    cli_check((shown_read().at == 4u) && (first.checks[R2D_SKELETON_GHOST_FRAMES] == 0u) && (first.layer.width == 0u) &&
                  (first.line_count == 0u) &&
                  (first.options == ((1u << R2D_SKELETON_GHOST_ANCHOR) | (1u << R2D_SKELETON_GHOST_LOOP))),
              "Ghosting starts with no ghosts, and with Anchor and Loop on");
    const unsigned int ghosts = R2D_SKELETONVIEW_GHOSTS;
    const unsigned int option = ghosts + R2D_SKELETONVIEW_GHOST_OPTION;
    const unsigned int check = ghosts + R2D_SKELETONVIEW_GHOST_CHECK;
    const unsigned int keys = check + (R2D_SKELETON_GHOST_KEYS * R2D_SKELETON_GHOST_CHECKS);
    const unsigned int motion = check + (R2D_SKELETON_GHOST_MOTION * R2D_SKELETON_GHOST_CHECKS);
    (void)list_pressed(work, frame, option + R2D_SKELETON_GHOST_LOOP, 1u);
    (void)list_pressed(work, frame, check + R2D_SKELETON_GHOST_BEFORE, 1u);
    // the step 3 from the frame 0 gives the frames 0 and 3 before the frame 4
    cli_check(ghosts_cover(6, 6, 7u, 4u), "with Anchor on, the ghosts stand at each step from the frame 0");
    cli_check((ghost_pixel(1u, 1u) == 0xa0000009u) && (ghost_pixel(6u, 1u) == 0xa0000009u),
              "Images shows the image of a ghost in the tint of Before");
    (void)list_pressed(work, frame, option + R2D_SKELETON_GHOST_ANCHOR, 1u);
    cli_check(ghosts_cover(7, 6, 4u, 4u), "with Anchor off, the ghosts stand at each step from the frame on show");
    const unsigned int looks = ghosts + R2D_SKELETONVIEW_GHOST_LOOK;
    const unsigned int words = R2D_SKELETONVIEW_BONE_PANE + 1u;
    (void)list_pressed(work, frame, looks, 1u);
    const unsigned int listed = shown_read().picker.pane;
    (void)list_pressed(work, frame, words + R2D_SKELETON_GHOST_SOLID, 1u);
    cli_check((listed == R2D_SKELETON_BONE_PANE_GHOST_LOOK) &&
                  (shown_read().picker.pane == R2D_SKELETON_BONE_PANE_NONE) && (ghost_pixel(1u, 1u) == 0xa0a01409u),
              "a press on a select opens its list, and Solid gives each pixel the color");
    ghosts_slid(work, frame, R2D_SKELETON_GHOST_OFFSETS, 10.0f);
    ghosts_slid(work, frame, R2D_SKELETON_GHOST_OFFSETS + 1u, 2.0f);
    // the ghost is 3 frames before the frame on show, and a positive Y offset goes up
    cli_check(ghosts_cover(-23, 12, 4u, 4u), "the offsets move a ghost for each frame of its distance");
    ghosts_slid(work, frame, R2D_SKELETON_GHOST_OFFSETS, 0.0f);
    ghosts_slid(work, frame, R2D_SKELETON_GHOST_OFFSETS + 1u, 0.0f);
    (void)list_pressed(work, frame, looks, 1u);
    (void)list_pressed(work, frame, words + R2D_SKELETON_GHOST_NONE, 1u);
    (void)list_pressed(work, frame, looks + 1u, 1u);
    (void)list_pressed(work, frame, words + R2D_SKELETON_GHOST_SILHOUETTE, 1u);
    cli_check((ghost_pixel(0u, 1u) == 0xa0a01409u) && (ghost_pixel(1u, 0u) == 0xa0a01409u) &&
                  (ghost_pixel(1u, 1u) == 0u),
              "Silhouette shows the edge of a ghost alone");
    (void)list_pressed(work, frame, looks + 1u, 1u);
    (void)list_pressed(work, frame, words + R2D_SKELETON_GHOST_XRAY, 1u);
    const R2dSkeletonGhostsShown rayed = shown_read().ghosts;
    cli_check((rayed.layer.width == 0u) && (rayed.line_count == 4u) && (rayed.lines[0].color == 0xa0ff200fu),
              "Xray shows the edge of each image as lines");
    (void)list_pressed(work, frame, R2D_SKELETONVIEW_ROWS + tree_row_found(REDDO2D_TREE_BONE, "idle"), 1u);
    (void)list_pressed(work, frame, ghosts + R2D_SKELETONVIEW_GHOST_BUTTON + R2D_SKELETON_GHOST_BONES, 1u);
    const unsigned int idle = shown_read().ghosts.line_count;
    (void)list_pressed(work, frame, ghosts + R2D_SKELETONVIEW_GHOST_BUTTON + R2D_SKELETON_GHOST_LOCK, 1u);
    (void)list_pressed(work, frame, R2D_SKELETONVIEW_ROWS + tree_row_found(REDDO2D_TREE_BONE, "cart"), 1u);
    const unsigned int locked = shown_read().ghosts.line_count;
    (void)list_pressed(work, frame, ghosts + R2D_SKELETONVIEW_GHOST_BUTTON + R2D_SKELETON_GHOST_REFRESH, 1u);
    cli_check(
        (idle == 0u) && (locked == 0u) && (shown_read().ghosts.line_count == 4u),
        "the ghosts show the slots of the selected bones alone, Lock keeps the bones, and Refresh takes the new ones");
    (void)list_pressed(work, frame, ghosts + R2D_SKELETONVIEW_GHOST_BUTTON + R2D_SKELETON_GHOST_LOCK, 1u);
    (void)list_pressed(work, frame, ghosts + R2D_SKELETONVIEW_GHOST_BUTTON + R2D_SKELETON_GHOST_BONES, 1u);
    (void)list_pressed(work, frame, check + R2D_SKELETON_GHOST_BEFORE, 1u);
    (void)list_pressed(work, frame, keys + R2D_SKELETON_GHOST_AFTER, 1u);
    // the bake has no frame at the end, and so the pose bake draws the ghost in the whole frame
    cli_check(ghosts_cover(0, 0, 32u, 16u) && (ghost_pixel(13u, 7u) == 0u) && (ghost_pixel(14u, 7u) == 0xc00000c0u) &&
                  (ghost_pixel(17u, 7u) == 0xc00000c0u) && (ghost_pixel(18u, 7u) == 0u),
              "Keys shows a ghost at the key that stands at the end of the animation");
    (void)list_pressed(work, frame, option + R2D_SKELETON_GHOST_LOOP, 1u);
    cli_check(ghosts_cover(6, 6, 4u, 4u), "with Loop and Repeat on, the ghosts go past the end");
    (void)list_pressed(work, frame, keys + R2D_SKELETON_GHOST_AFTER, 1u);
    (void)list_pressed(work, frame, motion + R2D_SKELETON_GHOST_BEFORE, 1u);
    const R2dSkeletonGhostsShown moved = shown_read().ghosts;
    cli_check((moved.line_count == 4u) && ((moved.lines[0].ends[0] - moved.lines[0].ends[2]) == 3.0f) &&
                  (moved.lines[0].ends[1] == moved.lines[0].ends[3]),
              "Motion Vectors shows a line from each corner to its place 3 frames before");
    ghosts_slid(work, frame, R2D_SKELETON_GHOST_OFFSETS - 1u, 4.0f);
    cli_check(shown_read().ghosts.line_count == 0u, "a line shorter than the threshold does not show");
    const unsigned int numbers = ghosts + R2D_SKELETONVIEW_GHOST_SLIDER;
    const float step_held = shown_read().ghosts.sliders[2];
    (void)list_pressed(work, frame, numbers + 2u, 1u);
    const R2dSkeletonEditorShown opened = shown_read();
    (void)key_typed(work, frame, "Escape");
    (void)slider_typed(work, frame, numbers + 2u, "2.5");
    const float typed_step = shown_read().ghosts.sliders[2];
    (void)slider_typed(work, frame, numbers + 2u, "*2");
    const float doubled = shown_read().ghosts.sliders[2];
    (void)slider_typed(work, frame, numbers + 2u, "0");
    const float least = shown_read().ghosts.sliders[2];
    (void)slider_typed(work, frame, numbers + R2D_SKELETON_GHOST_OFFSETS, "-500");
    const float offset = shown_read().ghosts.sliders[R2D_SKELETON_GHOST_OFFSETS];
    cli_check(opened.field_open && opened.field_selected && near(typed_step, 2.5f) && near(doubled, 5.0f) &&
                  (least > 0.0f) && (least < 1.0f) && near(offset, -R2D_SKELETON_GHOST_OFFSET_MOST),
              "a press on the number of a slider opens its field, and a typed number stays inside the ends");
    ghosts_slid(work, frame, 2u, step_held);
    ghosts_slid(work, frame, R2D_SKELETON_GHOST_OFFSETS, 0.0f);
    ghosts_slid(work, frame, R2D_SKELETON_GHOST_OFFSETS - 1u, 0.0f);
    const unsigned int color = ghosts + R2D_SKELETONVIEW_GHOST_COLOR + (2u * R2D_SKELETON_GHOST_MOTION);
    (void)list_pressed(work, frame, color, 1u);
    const R2dSkeletonPickerShown picker = shown_read().picker;
    int x = 0;
    int y = 0;
    const unsigned int alpha = R2D_SKELETONVIEW_BONE_PANE + R2D_SKELETONVIEW_BONE_PANE_ALPHA;
    (void)part_found(work, frame, alpha, &x, &y);
    (void)key_pressed(work, frame, alpha, x, y, 0u, 1u);
    (void)moved_to(work, frame, x, y - 4000, 0u);
    EMBED_CALL(window_work.released, WorkCfg, .work = work, .frame = frame);
    cli_check((picker.pane >= R2D_SKELETON_BONE_PANE_GHOST_COLOR) && (picker.alphas != 0) &&
                  (shown_read().ghosts.lines[0].color == 0xffff200fu) && view_holds(key, s_ghostly),
              "a press on a color opens the picker, and a drag there changes the ghosts and not the text");
    (void)key_typed(work, frame, "Escape");
    (void)list_pressed(work, frame, ghosts + R2D_SKELETONVIEW_GHOST_SECTION + R2D_SKELETON_GHOST_MOTION, 1u);
    cli_check((shown_read().ghosts.folded == (1u << R2D_SKELETON_GHOST_MOTION)) &&
                  !part_found(work, frame, motion + R2D_SKELETON_GHOST_BEFORE, &x, &y),
              "a press on the name of a section folds it");
    EMBED_CALL(r2d_skeleton_editor.moded, R2dSkeletonEditorCfg, .mode = R2D_SKELETON_EDITOR_SETUP);
    cli_check(shown_read().ghosts.line_count == 0u, "setup mode shows no ghosts");
    (void)list_pressed(work, frame, ghosts + R2D_SKELETONVIEW_GHOST_SECTION + R2D_SKELETON_GHOST_MOTION, 1u);
    (void)list_pressed(work, frame, motion + R2D_SKELETON_GHOST_BEFORE, 1u);
    if (!looped)
    {
        (void)EMBED_CALL(r2d_skeleton_editor.played, R2dSkeletonEditorCfg, .control = R2D_SKELETON_EDITOR_LOOP);
    }
    EMBED_CALL(r2d_skeleton_panes.turned, R2dSkeletonEditorCfg, .at = R2D_SKELETON_PANE_GHOSTING);
    EMBED_CALL(r2d_skeleton_editor.closed, R2dSkeletonEditorCfg, .key = key);
}

// the calls of the check that opens a folder, and what the last one answers. A refusal has the reason `closed`
static unsigned int s_opened = 0u;
static int s_opens = 1;
static int export_opened(const char *path, VerbaLinea *said)
{
    s_opened += (path[0] != '\0') ? 1u : 0u;
    mmgr_line_put(said, s_opens ? "" : "closed");
    return s_opens;
}

// 1 where the task of the Export pane ends inside ten seconds, and the pane then has no refusal
static int export_ended(void)
{
    const unsigned long long begun = clock_milliseconds();
    int ended = 0;
    while (!ended && ((clock_milliseconds() - begun) < 10000ULL))
    {
        ended = EMBED_CALL(r2d_skeleton_exporter.ticked, R2dSkeletonExporterCfg, .at = 0u);
    }
    return ended && (shown_read().exporter.refusal[0] == '\0');
}

// the bytes of the file `name` of the export, 0 for none
static unsigned long long export_bytes(const char *name)
{
    char path[PATH_MAX_LEN];
    VerbaLinea line = mmgr_line_over(path, sizeof(path));
    mmgr_line_put(&line, s_root);
    mmgr_line_put(&line, "/skel/export/");
    mmgr_line_put(&line, name);
    (void)mmgr_line_finish(&line);
    unsigned long long bytes = 0ULL;
    return platform_file_size(path, &bytes) ? bytes : 0ULL;
}

// the place among the rows on show of the row `label` of the Export pane
static unsigned int export_row(const char *label)
{
    unsigned int rows[R2D_SKELETON_EXPORT_ROWS];
    const unsigned int count = EMBED_CALL(r2d_skeleton_export.rows, R2dSkeletonExportCfg,
                                          .settings_read = shown_read().exporter.settings, .rows_out = rows);
    unsigned int at = 0u;
    while ((at < count) &&
           !EMBED_CALL(cellul.eq, CatenaFinitaCfg,
                       .src = EMBED_CALL(r2d_skeleton_export.label, R2dSkeletonExportCfg, .at = rows[at]),
                       .other = label, .cap = 64u))
    {
        at += 1u;
    }
    return R2D_SKELETONVIEW_PANE(R2D_SKELETON_PANE_EXPORT) + R2D_SKELETONVIEW_EXPORT_ROW + at;
}

// the whole path of the file or the folder `relative` of the check into `path` of PATH_MAX_LEN bytes
static void texture_path(const char *relative, char *path)
{
    VerbaLinea line = mmgr_line_over(path, PATH_MAX_LEN);
    mmgr_line_put(&line, s_root);
    mmgr_line_ch(&line, '/');
    mmgr_line_put(&line, relative);
    (void)mmgr_line_finish(&line);
}

// 1 where the check has the file `relative` with a byte
static int texture_file(const char *relative)
{
    char path[PATH_MAX_LEN];
    unsigned long long bytes = 0ULL;
    texture_path(relative, path);
    return platform_file_size(path, &bytes) && (bytes != 0ULL);
}

// the path of `relative` typed whole into the field `row` of the texture pane `pane`
static void texture_typed(Work *work, const WindowFrame *frame, unsigned int pane, unsigned int row,
                          const char *relative)
{
    char path[PATH_MAX_LEN];
    texture_path(relative, path);
    (void)pressed(work, frame, R2D_SKELETONVIEW_PANE(pane) + R2D_SKELETONVIEW_TEXTURE_ROW + row);
    (void)EMBED_CALL(window_work.text, WorkCfg, .work = work, .frame = frame, .text = path,
                     .length = EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = path, .cap = PATH_MAX_LEN));
}

// The Texture Packer and the Texture Unpacker over the images that the export of the check wrote
static void textures_checked(Work *work, const WindowFrame *frame)
{
    const unsigned int packer = R2D_SKELETONVIEW_PANE(R2D_SKELETON_PANE_PACKER);
    const unsigned int unpacker = R2D_SKELETONVIEW_PANE(R2D_SKELETON_PANE_UNPACKER);
    EMBED_CALL(r2d_skeleton_panes.turned, R2dSkeletonEditorCfg, .at = R2D_SKELETON_PANE_PACKER);
    (void)pressed(work, frame, packer + R2D_SKELETONVIEW_TEXTURE_RUN);
    cli_check(EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = shown_read().exporter.texts[2], .other = "moved",
                         .cap = REDDO2D_ART_PATH) &&
                  (shown_read().exporter.task == R2D_SKELETON_EXPORTER_NONE),
              "the atlas takes the name of the project, and no pack starts with no folder");
    texture_typed(work, frame, R2D_SKELETON_PANE_PACKER, 0u, "skel/export");
    texture_typed(work, frame, R2D_SKELETON_PANE_PACKER, 1u, "skel/packed");
    (void)pressed(work, frame, packer + R2D_SKELETONVIEW_TEXTURE_RUN);
    cli_check(export_ended() && texture_file("skel/packed/moved.atlas") && texture_file("skel/packed/moved.png"),
              "Pack writes the atlas of the input folder into the output folder");

    const unsigned int strip = shown_read().exporter.settings->packer.strip_x;
    (void)pressed(work, frame, packer + R2D_SKELETONVIEW_TEXTURE_OPTION);
    const unsigned int settings = R2D_SKELETONVIEW_PANE(R2D_SKELETON_PANE_PACK);
    (void)pressed(work, frame, settings + R2D_SKELETONVIEW_PACK_ROW);
    cli_check(shown_read().panes.pane[R2D_SKELETON_PANE_PACK].open && (shown_read().exporter.packs == 1u) &&
                  (shown_read().exporter.packer->packer.strip_x != strip) &&
                  (shown_read().exporter.settings->packer.strip_x == strip),
              "Settings of the packer opens Pack Settings over settings of its own");
    (void)pressed(work, frame, packer + R2D_SKELETONVIEW_TEXTURE_OPTION);
    cli_check(!shown_read().panes.pane[R2D_SKELETON_PANE_PACK].open, "a second press on Settings closes the pane");
    EMBED_CALL(r2d_skeleton_panes.turned, R2dSkeletonEditorCfg, .at = R2D_SKELETON_PANE_PACKER);

    EMBED_CALL(r2d_skeleton_panes.turned, R2dSkeletonEditorCfg, .at = R2D_SKELETON_PANE_UNPACKER);
    texture_typed(work, frame, R2D_SKELETON_PANE_UNPACKER, 0u, "skel/packed/moved.atlas");
    texture_typed(work, frame, R2D_SKELETON_PANE_UNPACKER, 1u, "skel/unpacked");
    (void)pressed(work, frame, unpacker + R2D_SKELETONVIEW_TEXTURE_OPTION);
    (void)pressed(work, frame, unpacker + R2D_SKELETONVIEW_TEXTURE_RUN);
    cli_check(export_ended() && (shown_read().exporter.straight == 1u) && texture_file("skel/unpacked/moved.png"),
              "Unpack writes the images of the atlas into the output folder");
    texture_typed(work, frame, R2D_SKELETON_PANE_UNPACKER, 0u, "skel/packed/none.atlas");
    (void)pressed(work, frame, unpacker + R2D_SKELETONVIEW_TEXTURE_RUN);
    cli_check(!export_ended() && (shown_read().exporter.dialog == R2D_SKELETON_EXPORTER_UNPACKS) &&
                  (shown_read().exporter.task == R2D_SKELETON_EXPORTER_NONE),
              "an atlas that is not there shows a refusal in the unpacker");
    EMBED_CALL(r2d_skeleton_panes.turned, R2dSkeletonEditorCfg, .at = R2D_SKELETON_PANE_UNPACKER);
}

// 1 where the last draw of the preview panel ends inside ten seconds with a frame. Each read of the editor starts a
// draw that is due, and the second read shows whether one runs
static int export_previewed(void)
{
    const unsigned long long begun = clock_milliseconds();
    int ended = 0;
    while (!ended && ((clock_milliseconds() - begun) < 10000ULL))
    {
        (void)EMBED_CALL(r2d_skeleton_export_preview.ticked, R2dSkeletonExportPreviewCfg, .at = 0u);
        (void)shown_read();
        ended = shown_read().exporter.preview.runs == 0u;
    }
    return ended && (shown_read().exporter.preview.ready == 1u);
}

// a drag of the left button on the part `part` of the panel, from `x`, `y` by `across` and `down`
static void export_preview_dragged(Work *work, const WindowFrame *frame, unsigned int part, int x, int y, int across,
                                   int down)
{
    (void)key_pressed(work, frame, part, x, y, 0u, 1u);
    (void)moved_to(work, frame, x + across, y + down, 0u);
    EMBED_CALL(window_work.released, WorkCfg, .work = work, .frame = frame);
}

// The preview panel of the Export pane, over the settings of a GIF of the skeleton of the check
static void export_preview_checked(Work *work, const WindowFrame *frame)
{
    const unsigned int pane = R2D_SKELETONVIEW_PANE(R2D_SKELETON_PANE_EXPORT);
    const unsigned int first = pane + R2D_SKELETONVIEW_EXPORT_PREVIEW;
    (void)pressed(work, frame, pane + R2D_SKELETONVIEW_EXPORT_BUTTON + 1u);
    const int drew = export_previewed();
    const R2dSkeletonExportPreviewShown opened = shown_read().exporter.preview;
    cli_check(drew && (opened.open == 1u) && (opened.frame.frames == 50u) && (opened.frame.width == 8u) &&
                  (opened.frame.height == 8u) && (opened.frame.bytes != 0ULL),
              "Preview opens the panel with the first frame of the export");
    (void)pressed(work, frame, first + R2D_SKELETONVIEW_EXPORT_PREVIEW_AFTER);
    (void)pressed(work, frame, first + R2D_SKELETONVIEW_EXPORT_PREVIEW_AFTER);
    (void)pressed(work, frame, first + R2D_SKELETONVIEW_EXPORT_PREVIEW_BEFORE);
    cli_check(export_previewed() && (shown_read().exporter.preview.frame.frame == 1u),
              "the arrows step the frame of the panel");
    int left = 0;
    int top = 0;
    int slider_x = 0;
    int slider_y = 0;
    const int found = part_found(work, frame, first + R2D_SKELETONVIEW_EXPORT_PREVIEW_FRAME, &left, &top) &&
                      part_found(work, frame, first + R2D_SKELETONVIEW_EXPORT_PREVIEW_SLIDER, &slider_x, &slider_y);
    export_preview_dragged(work, frame, first + R2D_SKELETONVIEW_EXPORT_PREVIEW_SLIDER, slider_x + 200, slider_y + 4,
                           400, 0);
    cli_check(found && export_previewed() && (shown_read().exporter.preview.frame.frame == 49u),
              "a drag of the slider to its end shows the last frame");
    (void)key_pressed(work, frame, first + R2D_SKELETONVIEW_EXPORT_PREVIEW_SLIDER, slider_x + 4, slider_y + 4, 0u, 1u);
    (void)field_typed(work, frame, "7");
    (void)key_typed(work, frame, "Enter");
    cli_check(export_previewed() && (shown_read().exporter.preview.frame.frame == 7u),
              "the number of the slider takes a typed text");

    static const double s_crop[4] = {0.0, -4.0, 4.0, 4.0};
    EMBED_CALL(r2d_skeleton_exporter.cropped, R2dSkeletonExporterCfg, .crop_read = s_crop);
    const int cropped = export_previewed() && (shown_read().exporter.preview.frame.width == 4u) &&
                        // Crop has rows of its own, and thus the pane is higher
                        part_found(work, frame, first + R2D_SKELETONVIEW_EXPORT_PREVIEW_FRAME, &left, &top) &&
                        part_found(work, frame, first + R2D_SKELETONVIEW_EXPORT_PREVIEW_SLIDER, &slider_x, &slider_y);
    // the place 2, 2 of the frame at the middle of the area, with 10 pixels for a unit
    EMBED_CALL(r2d_skeleton_export_preview.zoomed, R2dSkeletonExportPreviewCfg, .zoom = 10.0f, .x = 2.0f, .y = 2.0f);
    const unsigned int area = first + R2D_SKELETONVIEW_EXPORT_PREVIEW_FRAME;
    const int middle_x = left + (shown_read().exporter.preview.size[0] / 2);
    const int middle_y = top + ((slider_y - R2D_SKELETONVIEW_GAP - top) / 2);
    export_preview_dragged(work, frame, area, middle_x + 20, middle_y + 20, 30, 10);
    const Reddo2dExportSettings cornered = *shown_read().exporter.settings;
    cli_check(cropped && (cornered.crop_place[0] == 0.0) && (cornered.crop_place[1] == -5.0) &&
                  (cornered.crop_size[0] == 7.0) && (cornered.crop_size[1] == 5.0),
              "a drag of an orange corner changes the sides of Crop at that corner");
    cli_check(export_previewed() && (shown_read().exporter.preview.frame.width == 7u) &&
                  (shown_read().exporter.preview.frame.height == 5u),
              "the frame takes the new box of Crop at the release");
    export_preview_dragged(work, frame, area, middle_x, middle_y, 10, -20);
    const Reddo2dExportSettings moved = *shown_read().exporter.settings;
    cli_check((moved.crop_place[0] == 1.0) && (moved.crop_place[1] == -3.0) && (moved.crop_size[0] == 7.0) &&
                  (moved.crop_size[1] == 5.0),
              "a drag inside the box moves Crop");
    int edge_x = 0;
    int edge_y = 0;
    const unsigned int across = first + R2D_SKELETONVIEW_EXPORT_PREVIEW_ACROSS;
    const int edged = part_found(work, frame, across, &edge_x, &edge_y);
    const int wide = shown_read().exporter.preview.size[0];
    export_preview_dragged(work, frame, across, edge_x, edge_y, 40, 0);
    cli_check(edged && (shown_read().exporter.preview.size[0] == (wide + 40)) &&
                  (shown_read().exporter.preview.hold == R2D_SKELETON_EXPORT_PREVIEW_FREE),
              "a drag of the right edge makes the panel wider");
    (void)pressed(work, frame, pane + R2D_SKELETONVIEW_EXPORT_BUTTON + 1u);
    cli_check(shown_read().exporter.preview.open == 0u, "a second press on Preview closes the panel");
    EMBED_CALL(r2d_skeleton_export_preview.ended, R2dSkeletonExportPreviewCfg, .at = 0u);
}

// The Export pane. Its export of an animation goes to the worker, and that of the current pose draws at once
static void export_checked(Work *work, const WindowFrame *frame)
{
    static const char s_moved[] = "skeleton moved\n"
                                  "x -8\n"
                                  "y -8\n"
                                  "size 16 16\n"
                                  "fps 4\n"
                                  "bone root\n"
                                  "slot root.box attachment box\n"
                                  "skin default\n"
                                  "attachment root.box.box region\n"
                                  "rect -2 -2 4 4 color ff0000ff\n"
                                  "end\n"
                                  "end\n"
                                  "animation slide\n"
                                  "time 0\n"
                                  "root.translate(px 0 0) curve bezier 0.25 0 0.75 4 0.5 0 0.75 4\n"
                                  "time 1\n"
                                  "root.translate(px 4 4)\n"
                                  "end\n";
    file_written("skel/moved.skeleton", s_moved);
    char key_text[NAME_MAX_LEN];
    const char *const key = view_opened("skel/moved.skeleton", key_text);
    (void)EMBED_CALL(r2d_skeleton_editor.opened, R2dSkeletonEditorCfg, .key = key);
    baked("skel/moved.skeleton", s_moved, 1ULL);
    (void)editor_stepped(key, "skel/moved.skeleton");
    char path[PATH_MAX_LEN];
    EMBED_CALL(root_internal.full, JupyterRootCtx, .root = s_root, .relative = "skel/moved.skeleton", .joined = path);
    EMBED_CALL(r2d_skeleton_exporter.begun, R2dSkeletonExporterCfg, .path = path, .opened = export_opened);
    cli_check(!EMBED_CALL(r2d_skeleton_exports.ran, R2dSkeletonEditorCfg, .key = key, .on = 1),
              "with no last export, nothing runs again");
    EMBED_CALL(r2d_skeleton_panes.turned, R2dSkeletonEditorCfg, .at = R2D_SKELETON_PANE_EXPORT);

    const unsigned int pane = R2D_SKELETONVIEW_PANE(R2D_SKELETON_PANE_EXPORT);
    const unsigned int run = pane + R2D_SKELETONVIEW_EXPORT_BUTTON + 4u;
    // an inline shape goes out as an image with Pack alone
    (void)pressed(work, frame, export_row("Pack"));
    (void)pressed(work, frame, run);
    cli_check(export_ended() && (export_bytes("moved.json") != 0ULL) && (export_bytes("moved.atlas") != 0ULL),
              "Export writes the JSON into the output folder");
    (void)pressed(work, frame, export_row("Pack Settings"));
    const unsigned int packer = R2D_SKELETONVIEW_PANE(R2D_SKELETON_PANE_PACK);
    const unsigned int strip = shown_read().exporter.settings->packer.strip_x;
    (void)pressed(work, frame, packer + R2D_SKELETONVIEW_PACK_ROW);
    cli_check(shown_read().panes.pane[R2D_SKELETON_PANE_PACK].open &&
                  (shown_read().exporter.settings->packer.strip_x != strip),
              "Pack Settings opens its pane, and a press there turns a setting of the packer");
    (void)pressed(work, frame, packer + R2D_SKELETONVIEW_PACK_ROW + 5u);
    (void)field_typed(work, frame, "9");
    // a press on another row takes the text of the open field
    (void)pressed(work, frame, packer + R2D_SKELETONVIEW_PACK_ROW + 2u);
    cli_check(shown_read().exporter.settings->packer.alpha_threshold == 9.0,
              "a number of the packer takes a typed text");
    (void)pressed(work, frame, packer + R2D_SKELETONVIEW_PACK_DEFAULTS);
    cli_check((shown_read().exporter.settings->packer.strip_x == strip) &&
                  (shown_read().exporter.settings->packer.alpha_threshold == 3.0) &&
                  (shown_read().exporter.settings->pack == 1u),
              "Defaults of the packer puts back its settings alone");
    EMBED_CALL(r2d_skeleton_panes.turned, R2dSkeletonEditorCfg, .at = R2D_SKELETON_PANE_PACK);
    cli_check(shown_read().exporter.warnings_count == 0u, "the newest version holds each thing of the skeleton");
    // the version 3.8 stands three words after the newest one
    (void)pressed(work, frame, export_row("Version"));
    (void)pressed(work, frame, export_row("Version"));
    (void)pressed(work, frame, export_row("Version"));
    (void)pressed(work, frame, run);
    cli_check(export_ended() && (shown_read().exporter.warnings_count == 1u) &&
                  (EMBED_CALL(cellul.find, CatenaFinitaCfg, .src = shown_read().exporter.warnings, .cap = 256u,
                              .other = "15: ", .other_len = 4u) == shown_read().exporter.warnings),
              "an older version that does not hold a curve shows a warning at its line");
    // a press on a check past the last row draws the pane with its warning
    (void)pressed(work, frame, export_row("Warnings"));
    (void)pressed(work, frame, run);
    cli_check(export_ended() && (shown_read().exporter.warnings_count == 0u),
              "with Warnings off, the export shows none");

    (void)pressed(work, frame, pane + R2D_SKELETONVIEW_EXPORT_FORMAT + REDDO2D_FORMAT_GIF);
    cli_check(shown_read().exporter.settings->format == REDDO2D_FORMAT_GIF, "a press on a format shows its settings");
    int scale_x = 0;
    int scale_y = 0;
    const unsigned int scale = export_row("Scale");
    // the slider of the scale starts past its field, and its end is 200
    const int scaled = part_found(work, frame, scale, &scale_x, &scale_y);
    export_preview_dragged(work, frame, scale, scale_x + 80, scale_y + 4, 300, 0);
    cli_check(scaled && (shown_read().exporter.settings->scale == 200.0),
              "a drag of a slider to its end goes to its most");
    (void)pressed(work, frame, scale);
    (void)field_typed(work, frame, "300");
    (void)pressed(work, frame, run);
    cli_check(export_ended() && (export_bytes("moved.gif") != 0ULL) && (shown_read().exporter.settings->scale == 300.0),
              "in setup mode the current animation is the first one, and Export takes the text of an open field");

    (void)pressed(work, frame, pane + R2D_SKELETONVIEW_EXPORT_FORMAT + REDDO2D_FORMAT_PNG);
    (void)pressed(work, frame, export_row("Export type"));
    (void)pressed(work, frame, run);
    cli_check((export_bytes("moved.png") != 0ULL) && (shown_read().exporter.refusal[0] == '\0') &&
                  (shown_read().exporter.task == R2D_SKELETON_EXPORTER_NONE),
              "the current pose exports as one image");

    (void)pressed(work, frame, pane + R2D_SKELETONVIEW_EXPORT_FORMAT + REDDO2D_FORMAT_GIF);
    // the parts of one word are 2 pixels away from those of the next one at least, and Single is the last word
    int single_x = 0;
    int single_y = 0;
    const unsigned int animations = export_row("Animations");
    const int spread = part_found(work, frame, animations, &single_x, &single_y);
    int edge = 0;
    while (part_looked(single_x + edge + 2, single_y) == animations)
    {
        edge += 2;
    }
    (void)key_pressed(work, frame, animations, single_x + edge, single_y, 0u, 1u);
    const Reddo2dExportSettings *const own = shown_read().exporter.settings;
    cli_check(spread && (own->animation_type == REDDO2D_EXPORT_SINGLE) &&
                  EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = own->animation, .other = "slide",
                             .cap = sizeof(own->animation)),
              "a press on Single takes the active animation");
    (void)pressed(work, frame, export_row("Animation"));
    (void)field_typed(work, frame, "none");
    (void)pressed(work, frame, pane + R2D_SKELETONVIEW_EXPORT_NAME);
    cli_check(EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = shown_read().exporter.settings->animation, .other = "slide",
                         .cap = sizeof(own->animation)) &&
                  !shown_read().field_open,
              "the open field of an animation has a list, and a press on a name takes it");
    (void)pressed(work, frame, pane + R2D_SKELETONVIEW_EXPORT_BUTTON);
    cli_check((shown_read().exporter.settings->scale == 100.0) && (shown_read().exporter.settings->output[0] != '\0'),
              "Defaults puts the settings back and keeps the output folder");
    export_preview_checked(work, frame);
    const unsigned int none = s_opened;
    (void)pressed(work, frame, export_row("Open after export"));
    (void)pressed(work, frame, run);
    cli_check((none == 0u) && export_ended() && (s_opened == 1u),
              "with Open after export, the output folder opens at the end of the export");
    s_opens = 0;
    (void)pressed(work, frame, run);
    cli_check(!export_ended() && (shown_read().exporter.refusal[0] == 'c'),
              "a folder that does not open is a refusal of the dialog");
    (void)pressed(work, frame, run + 1u);
    cli_check(!shown_read().panes.pane[R2D_SKELETON_PANE_EXPORT].open, "Cancel closes the pane");
    textures_checked(work, frame);
    EMBED_CALL(r2d_skeleton_editor.closed, R2dSkeletonEditorCfg, .key = key);
}

// The Metrics view of Spine. Its numbers follow the frame on show, the mode and the selected attachments
static void metrics_checked(Work *work, const WindowFrame *frame)
{
    static const char s_measured[] = "skeleton measured\n"
                                     "x -8\n"
                                     "y -8\n"
                                     "size 16 16\n"
                                     "fps 2\n"
                                     "bone root\n"
                                     "slot root.big attachment big\n"
                                     "slot root.small attachment small\n"
                                     "skin default\n"
                                     "attachment root.big.big region\n"
                                     "rect -4 -4 8 8 color ff0000ff\n"
                                     "end\n"
                                     "attachment root.small.small region\n"
                                     "rect -1 -1 2 2 color 00ff00ff\n"
                                     "end\n"
                                     "end\n"
                                     "animation blink\n"
                                     "time 0\n"
                                     "root.small.attachment(small)\n"
                                     "time 0.5\n"
                                     "root.small.attachment()\n"
                                     "time 1\n"
                                     "root.small.attachment(small)\n"
                                     "end\n";
    file_written("skel/measured.skeleton", s_measured);
    char key_text[NAME_MAX_LEN];
    const char *const key = view_opened("skel/measured.skeleton", key_text);
    (void)EMBED_CALL(r2d_skeleton_editor.opened, R2dSkeletonEditorCfg, .key = key);
    baked("skel/measured.skeleton", s_measured, 1ULL);
    (void)editor_stepped(key, "skel/measured.skeleton");
    EMBED_CALL(r2d_skeleton_panes.turned, R2dSkeletonEditorCfg, .at = R2D_SKELETON_PANE_METRICS);
    const R2dSkeletonMetricsShown setup = shown_read().metrics;
    cli_check((setup.counts[REDDO2D_METRICS_BONES] == 1u) && (setup.counts[REDDO2D_METRICS_VISIBLE] == 2u) &&
                  (setup.counts[REDDO2D_METRICS_VERTICES] == 8u) && (setup.counts[REDDO2D_METRICS_AREA] == 68u) &&
                  (setup.counts[REDDO2D_METRICS_KEYS] == 0u) && !setup.picks,
              "Metrics counts the setup pose, with no numbers of an animation");
    (void)list_pressed(work, frame, R2D_SKELETONVIEW_ROWS + tree_row_found(REDDO2D_TREE_ATTACHMENT, "small"), 1u);
    const R2dSkeletonMetricsShown picked = shown_read().metrics;
    cli_check(picked.picks && (picked.picked[REDDO2D_METRICS_VISIBLE] == 1u) &&
                  (picked.picked[REDDO2D_METRICS_AREA] == 4u) && (picked.counts[REDDO2D_METRICS_AREA] == 68u),
              "a selected attachment has numbers of its own");
    EMBED_CALL(r2d_skeleton_editor.moded, R2dSkeletonEditorCfg, .mode = R2D_SKELETON_EDITOR_ANIMATE);
    (void)EMBED_CALL(r2d_skeleton_editor.played, R2dSkeletonEditorCfg, .control = R2D_SKELETON_EDITOR_FIRST);
    const R2dSkeletonMetricsShown whole = shown_read().metrics;
    (void)EMBED_CALL(r2d_skeleton_editor.played, R2dSkeletonEditorCfg, .control = R2D_SKELETON_EDITOR_NEXT);
    const R2dSkeletonMetricsShown less = shown_read().metrics;
    cli_check((whole.counts[REDDO2D_METRICS_TIMELINES] == 1u) && (whole.counts[REDDO2D_METRICS_KEYS] == 3u) &&
                  (whole.counts[REDDO2D_METRICS_VISIBLE] == 2u) && (less.counts[REDDO2D_METRICS_VISIBLE] == 1u) &&
                  (less.counts[REDDO2D_METRICS_AREA] == 64u),
              "in animate mode the numbers follow the frame on show");
    EMBED_CALL(r2d_skeleton_panes.turned, R2dSkeletonEditorCfg, .at = R2D_SKELETON_PANE_METRICS);
    EMBED_CALL(r2d_skeleton_editor.moded, R2dSkeletonEditorCfg, .mode = R2D_SKELETON_EDITOR_SETUP);
    EMBED_CALL(r2d_skeleton_editor.closed, R2dSkeletonEditorCfg, .key = key);
}

// The Timeline view of Spine. Its controls play, its ruler scrubs, and its slider and its button zoom
static void timeline_checked(Raster *raster, Work *work, const WindowFrame *frame, const Palette *palette);

// The frame `number` typed into the frame field, then the bone root keyed there by the button of Rotate
static int place_keyed(Work *work, const WindowFrame *frame, const char *number)
{
    (void)pressed(work, frame, R2D_SKELETONVIEW_FIELD + R2D_SKELETON_FIELD_FRAME);
    (void)field_typed(work, frame, number);
    (void)key_typed(work, frame, "Enter");
    return pressed(work, frame, R2D_SKELETONVIEW_KEYING + REDDO2D_TOOL_ROTATE) == (int)WORK_EDITED;
}

// The keys between two frames and past the end of the animation. A key at a frame and a key a hundredth after it stand
// apart, and each has its own state of the key button
static void places_keyed(Work *work, const WindowFrame *frame, const char *key)
{
    (void)pressed(work, frame, R2D_SKELETONVIEW_ROWS + tree_row_found(REDDO2D_TREE_BONE, "root"));
    const int put = place_keyed(work, frame, "3.01");
    (void)stepped_at(key, 0ULL);
    cli_check(put && view_holds(key, "time 0.301\n") &&
                  (shown_read().key_states[REDDO2D_TOOL_ROTATE] == R2D_SKELETON_EDITOR_KEY_KEYED),
              "a key goes to a place between two frames");
    (void)EMBED_CALL(r2d_skeleton_sheet.framed, R2dSkeletonEditorCfg, .at = 3u);
    const unsigned int before = shown_read().key_states[REDDO2D_TOOL_ROTATE];
    const int beside = place_keyed(work, frame, "3");
    (void)stepped_at(key, 0ULL);
    cli_check((before == R2D_SKELETON_EDITOR_KEY_NONE) && beside && view_holds(key, "time 0.3\n") &&
                  view_holds(key, "time 0.301\n"),
              "a key at a frame leaves the key a hundredth of a frame after it");
    const int past = place_keyed(work, frame, "20");
    (void)stepped_at(key, 0ULL);
    cli_check(past && view_holds(key, "time 2\n") && (shown_read().at == 20u) &&
                  (shown_read().key_states[REDDO2D_TOOL_ROTATE] == R2D_SKELETON_EDITOR_KEY_KEYED),
              "a key goes past the end of the animation, and makes it longer");
}

// The Audio pane: the list with its colors, the wave from the key on, the volume with Mute, and the scrub on its plot
static void audio_pane_checked(Raster *raster, Work *work, const WindowFrame *frame, const Palette *palette)
{
    static const char s_rest[] = "/skel\n"
                                 "size 16 16\n"
                                 "fps 10\n"
                                 "bone root length 4\n"
                                 "event step audio step\n"
                                 "event clap audio clap\n"
                                 "animation walk\n"
                                 "time 0\n"
                                 "root.rotate(deg 0)\n"
                                 "time 0.2\n"
                                 "event step\n"
                                 "time 0.5\n"
                                 "event clap\n"
                                 "time 1\n"
                                 "root.rotate(deg 10)\n"
                                 "end\n";
    static unsigned char s_wave[44u + 9600u] = {'R', 'I', 'F',   'F',   0xa4u, 0x25u, 0u,  0u,    'W',   'A', 'V',
                                                'E', 'f', 'm',   't',   ' ',   16u,   0u,  0u,    0u,    1u,  0u,
                                                1u,  0u,  0x80u, 0xbbu, 0u,    0u,    0u,  0x77u, 1u,    0u,  2u,
                                                0u,  16u, 0u,    'd',   'a',   't',   'a', 0x80u, 0x25u, 0u,  0u};
    char wave_path[PATH_MAX_LEN];
    EMBED_CALL(root_internal.full, JupyterRootCtx, .root = s_root, .relative = "skel/step.wav", .joined = wave_path);
    cli_check(platform_file_written(wave_path, s_wave, sizeof(s_wave)), "skel/step.wav");
    // the folder of the sounds is whole, as the check opens its files by short paths
    char sounding[PATH_MAX_LEN + sizeof(s_rest) + 32u];
    VerbaLinea line = mmgr_line_over(sounding, sizeof(sounding));
    mmgr_line_put(&line, "skeleton sounding\naudio ");
    mmgr_line_put(&line, s_root);
    mmgr_line_put(&line, s_rest);
    cli_check(mmgr_line_finish(&line) != 0u, "the skeleton of the sounds is whole");
    file_written("skel/sounding.skeleton", sounding);
    char key_text[NAME_MAX_LEN];
    const char *const key = view_opened("skel/sounding.skeleton", key_text);
    (void)EMBED_CALL(r2d_skeleton_editor.opened, R2dSkeletonEditorCfg, .key = key);
    baked("skel/sounding.skeleton", sounding, 1ULL);
    (void)editor_stepped(key, "skel/sounding.skeleton");
    EMBED_CALL(r2d_skeleton_editor.moded, R2dSkeletonEditorCfg, .mode = R2D_SKELETON_EDITOR_ANIMATE);
    EMBED_CALL(r2d_skeleton_panes.turned, R2dSkeletonEditorCfg, .at = R2D_SKELETON_PANE_AUDIO);
    const unsigned int first = R2D_SKELETONVIEW_PANE(R2D_SKELETON_PANE_AUDIO);
    cli_check(shown_read().audio.row_count == 2u, "the Audio pane lists the audio keys of the active animation");
    (void)list_pressed(work, frame, first + R2D_SKELETONVIEW_TIMELINE_KEYS, 1u);
    (void)list_pressed(work, frame, first + R2D_SKELETONVIEW_AUDIO_ROW + 1u, 1u);
    const R2dSkeletonEditorShown chosen = shown_read();
    (void)list_pressed(work, frame, first + R2D_SKELETONVIEW_AUDIO_ROW + 1u, 1u);
    cli_check((chosen.at == 5u) && (chosen.audio.chosen == 1u) && (shown_read().audio.chosen == REDDO2D_NONE),
              "a press on a key of the list shows its frame and chooses it, and a second press lets it go");
    (void)slider_typed(work, frame, first + R2D_SKELETONVIEW_AUDIO_VOLUME, "40");
    (void)list_pressed(work, frame, first + R2D_SKELETONVIEW_AUDIO_MUTE, 1u);
    const R2dSkeletonAudioShown quiet = shown_read().audio;
    (void)list_pressed(work, frame, first + R2D_SKELETONVIEW_AUDIO_MUTE, 1u);
    (void)slider_typed(work, frame, first + R2D_SKELETONVIEW_AUDIO_VOLUME, "100");
    cli_check((quiet.volume == 40u) && (quiet.muted == 1u) && (shown_read().audio.volume == 100u) &&
                  (shown_read().audio.muted == 0u),
              "the slider takes a typed volume, and Mute turns on and off");
    (void)list_pressed(work, frame, first + R2D_SKELETONVIEW_AUDIO_OUTPUT, 1u);
    const R2dSkeletonAudioShown choosing = shown_read().audio;
    (void)list_pressed(work, frame, first + R2D_SKELETONVIEW_AUDIO_ROW, 1u);
    cli_check(choosing.choosing && (choosing.output_count >= 1u) && !shown_read().audio.choosing &&
                  (shown_read().audio.output[0] == '\0'),
              "the select box lists the outputs, and a press on the first one takes the default output");
    int x = 0;
    int y = 0;
    const unsigned int ruler = first + R2D_SKELETONVIEW_TIMELINE_RULER;
    const int found = part_found(work, frame, ruler, &x, &y);
    int right = x;
    while (EMBED_CALL(window_work.hit, WorkCfg, .work_read = work, .frame = frame, .x = right + 1, .y = y) == ruler)
    {
        right += 1;
    }
    int foot = y;
    while (EMBED_CALL(window_work.hit, WorkCfg, .work_read = work, .frame = frame, .x = x, .y = foot + 1) == ruler)
    {
        foot += 1;
    }
    const R2dSkeletonEditorShown wide = shown_read();
    const float step = (float)(right + 1 - x) / wide.sheet_across;
    const int third = x + (int)((3.5f - wide.sheet_from) * step);
    (void)EMBED_CALL(window_work.press, WorkCfg, .work = work, .frame = frame, .index = ruler, .x = third,
                     .y = foot - 4);
    const unsigned int pressed_at = shown_read().at;
    (void)moved_to(work, frame, third + (int)step, foot - 4, 0u);
    const unsigned int moved_at = shown_read().at;
    EMBED_CALL(window_work.released, WorkCfg, .work = work, .frame = frame);
    cli_check(found && (pressed_at == 3u) && (moved_at == 4u), "a press on the plot scrubs as one on the ruler");
    int row_x = 0;
    int row_y = 0;
    (void)part_found(work, frame, first + R2D_SKELETONVIEW_AUDIO_ROW, &row_x, &row_y);
    (void)EMBED_CALL(r2d_skeleton_sheet.framed, R2dSkeletonEditorCfg, .at = 9u);
    drawn(raster, work, frame, palette);
    // the wave of silence is a line at the foot of the plot, and it starts at its key
    const Color color = pixel_at(raster, row_x + 10, row_y + 10);
    const int start = x + (int)((2.5f - wide.sheet_from) * step);
    cli_check((color != palette->surface) && (pixel_at(raster, start + 1, foot) == color) &&
                  (pixel_at(raster, start - 2, foot) != color),
              "the wave starts at its key, in the color of the key in the list");
    EMBED_CALL(r2d_skeleton_hide.turned, R2dSkeletonEditorCfg, .at = tree_row_found(REDDO2D_TREE_EVENT, "step"));
    cli_check(shown_read().audio.row_count == 1u, "an event with its dot off leaves the Audio pane");
    EMBED_CALL(r2d_skeleton_panes.turned, R2dSkeletonEditorCfg, .at = R2D_SKELETON_PANE_AUDIO);
    EMBED_CALL(r2d_skeleton_editor.moded, R2dSkeletonEditorCfg, .mode = R2D_SKELETON_EDITOR_SETUP);
    EMBED_CALL(r2d_skeleton_editor.closed, R2dSkeletonEditorCfg, .key = key);
}

// the row `from` of the tree dragged to the place `x`, `y` of the view and dropped there
static void file_dragged(Work *work, const WindowFrame *frame, unsigned int from, int x, int y)
{
    int from_x = 0;
    int from_y = 0;
    cli_check(part_found(work, frame, R2D_SKELETONVIEW_ROWS + from, &from_x, &from_y), "the row of the drag shows");
    (void)EMBED_CALL(window_work.press, WorkCfg, .work = work, .frame = frame, .index = R2D_SKELETONVIEW_ROWS + from,
                     .x = from_x, .y = from_y);
    (void)moved_to(work, frame, x, y, 0u);
    platform_paused(DRAG_WAIT_MS);
    (void)moved_to(work, frame, x, y, 0u);
    EMBED_CALL(window_work.released, WorkCfg, .work = work, .frame = frame);
}

// the row `from` of the tree dropped on its row `to`
static void file_dropped(Work *work, const WindowFrame *frame, unsigned int from, unsigned int to)
{
    int x = 0;
    int y = 0;
    cli_check(part_found(work, frame, R2D_SKELETONVIEW_ROWS + to, &x, &y), "the row of the drop shows");
    file_dragged(work, frame, from, x, y);
}

// The image files that go into the skeleton. Set Parent and a press on a bone put one there. A drag goes onto an
// attachment, into the viewport, and onto a skin placeholder. An audio file drops on an event. One undo takes back each
// of them
static void files_dropped_checked(Work *work, const WindowFrame *frame)
{
    static const char s_rest[] = "/pics\n"
                                 "size 16 16\n"
                                 "fps 10\n"
                                 "bone root length 4\n"
                                 "bone root.arm x 6 length 4\n"
                                 "slot root.old attachment old\n"
                                 "skin default\n"
                                 "attachment root.old.old region x 2 rotation 30\n"
                                 "rect -3 -3 6 6 color ff0000ff\n"
                                 "end\n"
                                 "end\n"
                                 "skin red\n"
                                 "attachment root.old.hat region\n"
                                 "rect -1 -1 2 2 color ff0000ff\n"
                                 "end\n"
                                 "end\n"
                                 "event step\n";
    char folder[PATH_MAX_LEN];
    EMBED_CALL(root_internal.full, JupyterRootCtx, .root = s_root, .relative = "pics/red", .joined = folder);
    cli_check(platform_folders_made(folder, 0755u), "pics/red");
    file_written("pics/arm.png", "x");
    file_written("pics/head.png", "x");
    file_written("pics/red/hand.png", "x");
    file_written("pics/clap.wav", "x");
    char text[(2u * PATH_MAX_LEN) + sizeof(s_rest) + 32u];
    VerbaLinea line = mmgr_line_over(text, sizeof(text));
    mmgr_line_put(&line, "skeleton drops\naudio ");
    mmgr_line_put(&line, s_root);
    mmgr_line_put(&line, "/pics\nimages ");
    mmgr_line_put(&line, s_root);
    mmgr_line_put(&line, s_rest);
    cli_check(mmgr_line_finish(&line) != 0u, "the skeleton of the drops is whole");
    file_written("skel/drops.skeleton", text);
    char key_text[NAME_MAX_LEN];
    const char *const key = view_opened("skel/drops.skeleton", key_text);
    (void)EMBED_CALL(r2d_skeleton_editor.opened, R2dSkeletonEditorCfg, .key = key);
    baked("skel/drops.skeleton", text, 1ULL);
    (void)editor_stepped(key, "skel/drops.skeleton");
    (void)pressed(work, frame, R2D_SKELETONVIEW_ROWS + tree_row_found(REDDO2D_TREE_IMAGE, "head"));
    EMBED_CALL(window_work.released, WorkCfg, .work = work, .frame = frame);
    cli_check(shown_read().properties == R2D_SKELETON_PROPERTIES_IMAGE, "a file under Images has Set Parent");
    (void)list_pressed(work, frame, R2D_SKELETONVIEW_PROPERTIES, 1u);
    const unsigned int parenting = shown_read().parenting;
    (void)pressed(work, frame, R2D_SKELETONVIEW_ROWS + tree_row_found(REDDO2D_TREE_BONE, "arm"));
    cli_check((parenting == R2D_SKELETON_PARENTING_IMAGE) && (shown_read().parenting == 0u) &&
                  view_holds(key, "slot root.old attachment old\nslot root.arm.head attachment head\n") &&
                  view_holds(key, "attachment root.arm.head.head region\n"),
              "Set Parent and a press on a bone make a slot with the image");
    cli_check((shown_read().tree[tree_row_found(REDDO2D_TREE_IMAGE, "head")].media == 2u) &&
                  (shown_read().tree[tree_row_found(REDDO2D_TREE_IMAGE, "head")].media_lit == 0u) &&
                  (tidy_led(REDDO2D_TREE_ATTACHMENT, "head") != 0),
              "the file then has a use, and the new attachment is the selection");
    arm_undone(work, frame, key);
    cli_check(!view_holds(key, "root.arm.head"), "one undo takes back Set Parent of an image");
    baked("skel/drops.skeleton", text, 2ULL);
    (void)editor_stepped(key, "skel/drops.skeleton");
    (void)pressed(work, frame, R2D_SKELETONVIEW_ROWS + tree_row_found(REDDO2D_TREE_IMAGE, "arm"));
    EMBED_CALL(window_work.released, WorkCfg, .work = work, .frame = frame);
    (void)pressed_with(work, frame, R2D_SKELETONVIEW_ROWS + tree_row_found(REDDO2D_TREE_IMAGE, "red/hand"), MOD_SHIFT);
    const unsigned int ranged = shown_read().tree[tree_row_found(REDDO2D_TREE_IMAGE, "head")].media_lit;
    (void)pressed_with(work, frame, R2D_SKELETONVIEW_ROWS + tree_row_found(REDDO2D_TREE_IMAGE, "head"), MOD_CONTROL);
    const R2dSkeletonEditorShown two = shown_read();
    cli_check((ranged == 1u) && (two.tree[tree_row_found(REDDO2D_TREE_IMAGE, "head")].media_lit == 0u) &&
                  (two.tree[tree_row_found(REDDO2D_TREE_IMAGE, "red/hand")].media_lit == 1u) &&
                  (two.tree[tree_row_found(REDDO2D_TREE_IMAGE, "arm")].media_lit == 1u),
              "Shift selects each file up to the press, and Ctrl takes one out");
    file_dropped(work, frame, tree_row_found(REDDO2D_TREE_IMAGE, "red/hand"),
                 tree_row_found(REDDO2D_TREE_ATTACHMENT, "old"));
    cli_check(view_holds(key, "slot root.old attachment arm\n") &&
                  view_holds(key, "attachment root.old.arm region x 2 rotation 30\n"
                                  "attachment root.old.red/hand region x 2 rotation 30\n"),
              "the selected files drop on an attachment together, and take its transform");
    arm_undone(work, frame, key);
    baked("skel/drops.skeleton", text, 3ULL);
    (void)editor_stepped(key, "skel/drops.skeleton");
    int x = 0;
    int y = 0;
    (void)part_found(work, frame, R2D_SKELETONVIEW_VIEWPORT, &x, &y);
    file_dragged(work, frame, tree_row_found(REDDO2D_TREE_IMAGE, "head"), x + 60, y + 60);
    cli_check(view_holds(key, "slot root.head attachment head\n") &&
                  view_holds(key, "attachment root.head.head region x "),
              "an image in the viewport goes under the root bone, at the place of the drop");
    arm_undone(work, frame, key);
    baked("skel/drops.skeleton", text, 4ULL);
    (void)editor_stepped(key, "skel/drops.skeleton");
    (void)EMBED_CALL(r2d_skeleton_editor.skinned, R2dSkeletonEditorCfg, .at = tree_row_found(REDDO2D_TREE_SKIN, "red"));
    file_dropped(work, frame, tree_row_found(REDDO2D_TREE_IMAGE, "red/hand"),
                 tree_row_found(REDDO2D_TREE_PLACEHOLDER, "hat"));
    cli_check(view_holds(key, "skin red\nattachment root.old.hat region path red/hand\nend\n") &&
                  !view_holds(key, "root.old.red/hand"),
              "a skin placeholder takes the image into the active skin, in place of the attachment there");
    arm_undone(work, frame, key);
    cli_check(view_holds(key, "attachment root.old.hat region\nrect") && !view_holds(key, "red/hand"),
              "one undo takes back a drop on a placeholder");
    baked("skel/drops.skeleton", text, 5ULL);
    (void)editor_stepped(key, "skel/drops.skeleton");
    file_dropped(work, frame, tree_row_found(REDDO2D_TREE_SOUND, "clap.wav"),
                 tree_row_found(REDDO2D_TREE_EVENT, "step"));
    cli_check(view_holds(key, "event step audio clap.wav\n"), "an audio file on an event gives its audio path");
    EMBED_CALL(r2d_skeleton_editor.closed, R2dSkeletonEditorCfg, .key = key);
    view_ended(key);
}

// The groups Images and Audio of the tree. Audio has a row for each file of its folder, and the icon of a file that an
// event plays is green. The Inspector has the path and Limit scanning. A typed path goes into the text, and New Event
// of a file makes an event of its name
static void files_node_checked(Raster *raster, Work *work, const WindowFrame *frame, const Palette *palette)
{
    static const char s_rest[] = "/media\n"
                                 "size 16 16\n"
                                 "fps 10\n"
                                 "bone root length 4\n"
                                 "event step audio step\n"
                                 "animation walk\n"
                                 "time 0\n"
                                 "root.rotate(deg 0)\n"
                                 "end\n";
    char folder[PATH_MAX_LEN];
    EMBED_CALL(root_internal.full, JupyterRootCtx, .root = s_root, .relative = "media/gun", .joined = folder);
    cli_check(platform_folders_made(folder, 0755u), "media/gun");
    file_written("media/step.wav", "x");
    file_written("media/gun/shot.mp3", "x");
    char sounding[PATH_MAX_LEN + sizeof(s_rest) + 32u];
    VerbaLinea line = mmgr_line_over(sounding, sizeof(sounding));
    mmgr_line_put(&line, "skeleton files\naudio ");
    mmgr_line_put(&line, s_root);
    mmgr_line_put(&line, s_rest);
    cli_check(mmgr_line_finish(&line) != 0u, "the skeleton of the files is whole");
    file_written("skel/files.skeleton", sounding);
    char key_text[NAME_MAX_LEN];
    const char *const key = view_opened("skel/files.skeleton", key_text);
    (void)EMBED_CALL(r2d_skeleton_editor.opened, R2dSkeletonEditorCfg, .key = key);
    baked("skel/files.skeleton", sounding, 1ULL);
    (void)editor_stepped(key, "skel/files.skeleton");
    const unsigned int step = tree_row_found(REDDO2D_TREE_SOUND, "step.wav");
    const unsigned int shot = tree_row_found(REDDO2D_TREE_SOUND, "gun/shot.mp3");
    const R2dSkeletonEditorShown listed = shown_read();
    cli_check((step < listed.rows) && (shot < step) && (listed.tree[step].media == 2u) &&
                  (listed.tree[shot].media == 1u) &&
                  (tree_row_found(REDDO2D_TREE_GROUP, "Images") < tree_row_found(REDDO2D_TREE_GROUP, "Audio")),
              "Audio has a row for each file of its folder, and knows those that an event plays");
    (void)pressed(work, frame, R2D_SKELETONVIEW_ROWS + tree_row_found(REDDO2D_TREE_GROUP, "Audio"));
    const R2dSkeletonEditorShown group = shown_read();
    cli_check((group.properties == R2D_SKELETON_PROPERTIES_FILES) && (group.constraint.rows == 2u) &&
                  (group.constraint.row[0].lit == 1u),
              "the Inspector of Audio has Limit scanning, which is on, and the path");
    drawn(raster, work, frame, palette);
    (void)list_pressed(work, frame, R2D_SKELETONVIEW_CONSTRAINT, 1u);
    cli_check((shown_read().constraint.row[0].lit == 0u) && (shown_read().rows == listed.rows),
              "a press turns Limit scanning off, and the files stay");
    (void)list_pressed(work, frame, R2D_SKELETONVIEW_CONSTRAINT, 1u);
    file_written("media/late.ogg", "x");
    (void)list_pressed(work, frame, R2D_SKELETONVIEW_PROPERTIES, 1u);
    cli_check(shown_read().rows == (listed.rows + 1u), "Refresh finds a new file of the folder");
    (void)pressed(work, frame, R2D_SKELETONVIEW_ROWS + tree_row_found(REDDO2D_TREE_SOUND, "gun/shot.mp3"));
    cli_check(shown_read().properties == R2D_SKELETON_PROPERTIES_SOUND, "a file under Audio has New Event");
    (void)list_pressed(work, frame, R2D_SKELETONVIEW_PROPERTIES, 1u);
    const unsigned int made = tree_row_found(REDDO2D_TREE_EVENT, "gun/shot");
    const R2dSkeletonEditorShown grown = shown_read();
    cli_check(view_holds(key, "event gun/shot audio gun/shot.mp3\n") && (made < grown.rows) &&
                  (grown.tree[tree_row_found(REDDO2D_TREE_SOUND, "gun/shot.mp3")].media == 2u),
              "New Event of a file makes an event with its name and its path, and the file then has a use");
    (void)pressed(work, frame, R2D_SKELETONVIEW_ROWS + tree_row_found(REDDO2D_TREE_GROUP, "Images"));
    (void)list_pressed(work, frame, R2D_SKELETONVIEW_CONSTRAINT + R2D_SKELETONVIEW_CONSTRAINT_PARTS, 1u);
    (void)field_typed(work, frame, "my art");
    (void)key_typed(work, frame, "Enter");
    cli_check(view_holds(key, "skeleton files\nimages \"my art\"\naudio ") &&
                  (shown_read().properties == R2D_SKELETON_PROPERTIES_FILES),
              "a typed path goes into the text of the skeleton, and Images stays the pick");
    EMBED_CALL(r2d_skeleton_editor.closed, R2dSkeletonEditorCfg, .key = key);
    view_ended(key);
}

static void timeline_checked(Raster *raster, Work *work, const WindowFrame *frame, const Palette *palette)
{
    static const char s_timed[] = "skeleton timed\n"
                                  "x -8\n"
                                  "y -8\n"
                                  "size 16 16\n"
                                  "fps 10\n"
                                  "bone root length 4\n"
                                  "animation nod\n"
                                  "time 0\n"
                                  "root.translate(px 0 0)\n"
                                  "time 0.2\n"
                                  "root.rotate(deg 0)\n"
                                  "time 0.5\n"
                                  "root.rotate(deg 80)\n"
                                  "time 1\n"
                                  "root.translate(px 0 0)\n"
                                  "end\n";
    file_written("skel/timed.skeleton", s_timed);
    char key_text[NAME_MAX_LEN];
    const char *const key = view_opened("skel/timed.skeleton", key_text);
    (void)EMBED_CALL(r2d_skeleton_editor.opened, R2dSkeletonEditorCfg, .key = key);
    baked("skel/timed.skeleton", s_timed, 1ULL);
    (void)editor_stepped(key, "skel/timed.skeleton");
    EMBED_CALL(r2d_skeleton_editor.moded, R2dSkeletonEditorCfg, .mode = R2D_SKELETON_EDITOR_ANIMATE);
    EMBED_CALL(r2d_skeleton_panes.turned, R2dSkeletonEditorCfg, .at = R2D_SKELETON_PANE_TIMELINE);
    const unsigned int first = R2D_SKELETONVIEW_PANE(R2D_SKELETON_PANE_TIMELINE);
    // the columns keep the zoom of the checks before
    (void)list_pressed(work, frame, first + R2D_SKELETONVIEW_TIMELINE_KEYS, 1u);
    (void)list_pressed(work, frame, first + R2D_SKELETONVIEW_TIMELINE_CONTROL + R2D_SKELETON_EDITOR_NEXT, 1u);
    cli_check(shown_read().at == 1u, "a control of the Timeline pane shows the next frame");
    int x = 0;
    int y = 0;
    const unsigned int ruler = first + R2D_SKELETONVIEW_TIMELINE_RULER;
    const int found = part_found(work, frame, ruler, &x, &y);
    int right = x;
    while (EMBED_CALL(window_work.hit, WorkCfg, .work_read = work, .frame = frame, .x = right + 1, .y = y) == ruler)
    {
        right += 1;
    }
    // the ruler has the columns 0 to 10
    const R2dSkeletonEditorShown begun = shown_read();
    const float step = (float)(right + 1 - x) / begun.sheet_across;
    const int fourth = x + (int)(3.5f * step);
    const int past = right + 1 + (int)(2.5f * step);
    (void)EMBED_CALL(window_work.press, WorkCfg, .work = work, .frame = frame, .index = ruler, .x = fourth, .y = y);
    const unsigned int pressed_at = shown_read().at;
    (void)moved_to(work, frame, past, y, 0u);
    const unsigned int past_at = shown_read().at;
    EMBED_CALL(window_work.released, WorkCfg, .work = work, .frame = frame);
    // the column under the pointer is 13, three frames into the next turn
    cli_check(found && (begun.sheet_across == 11.0f) && (pressed_at == 3u) && (past_at == (begun.loop ? 3u : 13u)),
              "a scrub on the ruler goes past the last frame as Repeat gives it");
    (void)list_pressed(work, frame, first + R2D_SKELETONVIEW_TIMELINE_CONTROL + R2D_SKELETON_EDITOR_LOOP, 1u);
    (void)EMBED_CALL(window_work.press, WorkCfg, .work = work, .frame = frame, .index = ruler, .x = fourth, .y = y);
    (void)moved_to(work, frame, past, y, 0u);
    const unsigned int other_at = shown_read().at;
    EMBED_CALL(window_work.released, WorkCfg, .work = work, .frame = frame);
    (void)list_pressed(work, frame, first + R2D_SKELETONVIEW_TIMELINE_CONTROL + R2D_SKELETON_EDITOR_LOOP, 1u);
    cli_check(other_at == (begun.loop ? 13u : 3u), "a press on Repeat changes what a scrub past the last frame shows");
    (void)EMBED_CALL(r2d_skeleton_sheet.framed, R2dSkeletonEditorCfg, .at = 0u);
    drawn(raster, work, frame, palette);
    int foot = y;
    while (EMBED_CALL(window_work.hit, WorkCfg, .work_read = work, .frame = frame, .x = x, .y = foot + 1) == ruler)
    {
        foot += 1;
    }
    const int high = foot + 1 - y;
    const int row = y + high - (high / 4);
    const int end = x + (int)(10.5f * step);
    cli_check((pixel_at(raster, x + (int)(2.5f * step), row) == palette->dot_stopping) &&
                  (pixel_at(raster, x + (int)(5.5f * step), row) == palette->dot_stopping) &&
                  (pixel_at(raster, x + (int)(4.5f * step), row) != palette->dot_stopping) &&
                  (pixel_at(raster, end, y + (high / 2)) == palette->dot_stopping),
              "an orange diamond marks a frame with a key, and an orange line the last key");
    (void)EMBED_CALL(window_work.wheel, WorkCfg, .work = work, .frame = frame, .x = fourth, .y = y, .rows = -4);
    const R2dSkeletonEditorShown zoomed = shown_read();
    cli_check((zoomed.sheet_across < 11.0f) && (zoomed.timeline.share > begun.timeline.share),
              "the wheel over the ruler zooms, and the slider follows");
    (void)EMBED_CALL(window_work.right_press, WorkCfg, .work = work, .frame = frame, .index = ruler, .x = right - 10,
                     .y = y);
    (void)moved_to(work, frame, right - 110, y, 0u);
    EMBED_CALL(window_work.released, WorkCfg, .work = work, .frame = frame);
    cli_check(shown_read().sheet_from > zoomed.sheet_from, "a drag with the right button pans the ruler");
    (void)list_pressed(work, frame, first + R2D_SKELETONVIEW_TIMELINE_KEYS, 1u);
    cli_check((shown_read().sheet_from == 0.0f) && (shown_read().sheet_across == 11.0f),
              "the button beside the slider shows every key");
    (void)key_pressed(work, frame, ruler, x + (int)(3.75f * step), y, MOD_SHIFT, 1u);
    EMBED_CALL(window_work.released, WorkCfg, .work = work, .frame = frame);
    const R2dSkeletonEditorShown between = shown_read();
    cli_check((between.at == 3u) && (between.part >= 20u) && (between.part <= 30u) && (between.moment > 3.1f),
              "a press with Shift shows the place between two frames");
    places_keyed(work, frame, key);
    EMBED_CALL(r2d_skeleton_panes.turned, R2dSkeletonEditorCfg, .at = R2D_SKELETON_PANE_TIMELINE);
    EMBED_CALL(r2d_skeleton_editor.moded, R2dSkeletonEditorCfg, .mode = R2D_SKELETON_EDITOR_SETUP);
    EMBED_CALL(r2d_skeleton_editor.closed, R2dSkeletonEditorCfg, .key = key);
}

// The tools on selected attachments, and on a bone with them. Ctrl on an image and on a row adds an attachment. A drag
// and a field change a region, a mesh and a `boundingbox` together, and one undo takes back all of them. A bone carries
// its image with it, and the image takes no change of its own
static void items_checked(Work *work, const WindowFrame *frame)
{
    static const char s_net[] = "<svg xmlns=\"http://www.w3.org/2000/svg\" width=\"32\" height=\"32\">"
                                "<g id=\"net\"><rect x=\"10\" y=\"12\" width=\"3\" height=\"3\" fill=\"#00ff00\"/>"
                                "</g></svg>";
    static const char s_shelf[] = "skeleton shelf\n"
                                  "x -8\n"
                                  "y -8\n"
                                  "size 16 16\n"
                                  "fps 2\n"
                                  "images shelf.svg\n"
                                  "bone root\n"
                                  "bone root.left x -4\n"
                                  "bone root.right x 4 rotation 180\n"
                                  "slot root.left.body attachment body\n"
                                  "slot root.right.plate attachment plate\n"
                                  "slot root.left.net attachment net\n"
                                  "slot root.right.zone attachment zone\n"
                                  "skin default\n"
                                  "attachment root.left.body.body region x 0 y 0 width 6 height 6\n"
                                  "rect -3 -3 6 6 color ff0000ff\n"
                                  "end\n"
                                  "attachment root.right.plate.plate region x 0 y 0 width 6 height 6\n"
                                  "rect -3 -3 6 6 color 00ff00ff\n"
                                  "end\n"
                                  "attachment root.left.net.net mesh path net hull 3\n"
                                  "uvs 0 0 1 0 0 1\n"
                                  "triangles 0 1 2\n"
                                  "vertices 0 4 3 4 0 7\n"
                                  "end\n"
                                  "attachment root.right.zone.zone boundingbox\n"
                                  "vertices 0 3 3 3 0 6\n"
                                  "end\n"
                                  "end\n";
    file_written("skel/shelf.svg", s_net);
    file_written("skel/shelf.skeleton", s_shelf);
    char key_text[NAME_MAX_LEN];
    const char *const key = view_opened("skel/shelf.skeleton", key_text);
    // the bake reads the art beside the file, and so the store has the file by its whole path
    char path[PATH_MAX_LEN];
    EMBED_CALL(root_internal.full, JupyterRootCtx, .root = s_root, .relative = "skel/shelf.skeleton", .joined = path);
    (void)EMBED_CALL(r2d_skeleton_editor.opened, R2dSkeletonEditorCfg, .key = key);
    baked(path, s_shelf, 1ULL);
    (void)editor_stepped(key, path);
    tree_filter_checked(work, frame, key);
    tree_search_checked(work, frame);
    tree_replace_checked(work, frame, key, path);
    tree_picture_checked(work, frame, key);
    baked(path, s_shelf, 1ULL);
    (void)editor_stepped(key, path);
    EMBED_CALL(r2d_skeleton_editor.picked, R2dSkeletonEditorCfg, .tool = REDDO2D_TOOL_TRANSLATE,
               .axes = REDDO2D_AXES_LOCAL);
    items_box_checked(work, frame);
    item_drop_checked(work, frame, key);
    baked(path, s_shelf, 1ULL);
    (void)editor_stepped(key, path);
    const unsigned int body = tree_row_found(REDDO2D_TREE_ATTACHMENT, "body");
    const unsigned int plate = tree_row_found(REDDO2D_TREE_ATTACHMENT, "plate");
    const unsigned int net = tree_row_found(REDDO2D_TREE_ATTACHMENT, "net");
    const unsigned int zone = tree_row_found(REDDO2D_TREE_ATTACHMENT, "zone");
    (void)arm_pressed(work, frame, -6.6f, -2.6f, 0u);
    EMBED_CALL(window_work.released, WorkCfg, .work = work, .frame = frame);
    (void)arm_pressed(work, frame, 6.6f, 2.6f, MOD_CONTROL);
    EMBED_CALL(window_work.released, WorkCfg, .work = work, .frame = frame);
    (void)editor_stepped(key, path);
    cli_check((slot_picks() == 3ULL) && (shown_read().tree[body].selected != 0u) &&
                  (shown_read().tree[plate].selected != 0u),
              "a Ctrl press on an image adds its attachment to the selection");
    (void)arm_pressed(work, frame, -6.6f, -2.6f, 0u);
    cli_check((arm_moved(work, frame, -5.6f, -2.6f) == WORK_EDITED) &&
                  view_holds(key, "body.body region x 1 y 0 width 6 height 6\n") &&
                  view_holds(key, "plate.plate region x 1 y 0 width 6 height 6\n"),
              "a drag of one image moves each selected attachment along its own axes");
    arm_undone(work, frame, key);
    cli_check(view_holds(key, s_shelf) && (slot_picks() == 3ULL),
              "one undo takes back the drag of both, and the selection stays");
    row_added(work, frame, net);
    row_added(work, frame, zone);
    (void)editor_stepped(key, path);
    cli_check(slot_picks() == 15ULL, "a Ctrl press on a row adds a mesh and a `boundingbox`");
    EMBED_CALL(r2d_skeleton_editor.picked, R2dSkeletonEditorCfg, .tool = REDDO2D_TOOL_TRANSLATE,
               .axes = REDDO2D_AXES_WORLD);
    (void)arm_pressed(work, frame, -7.5f, -7.0f, 0u);
    (void)arm_moved(work, frame, -6.5f, -7.0f);
    cli_check(view_holds(key, "body.body region x 1 y 0 ") && view_holds(key, "plate.plate region x -1 y 0 ") &&
                  view_holds(key, "vertices 1 4 4 4 1 7\n") && view_holds(key, "vertices -1 3 2 3 -1 6\n"),
              "in the axes World a drag from empty space moves regions, a mesh and a `boundingbox` the same way");
    arm_undone(work, frame, key);
    cli_check(view_holds(key, s_shelf), "one undo takes back all of them");
    (void)pressed(work, frame, R2D_SKELETONVIEW_VALUES + 3u);
    (void)field_typed(work, frame, "2");
    (void)key_typed(work, frame, "Enter");
    cli_check(view_holds(key, "body.body region x 0 y 0 width 6 height 6 scaleX 2\n") &&
                  view_holds(key, "plate.plate region x 0 y 0 width 6 height 6 scaleX 2\n") &&
                  view_holds(key, "net.net mesh path net hull 3 scaleX 2\n") &&
                  view_holds(key, "vertices -1 4 5 4 -1 7\n") && view_holds(key, "vertices -1 3 5 3 -1 6\n"),
              "a plain number goes onto each, and a mesh takes the scale in its statement and its vertices");
    (void)editor_stepped(key, path);
    cli_check(slot_picks() == 15ULL, "the selection stays after the write");
    arm_undone(work, frame, key);
    row_added(work, frame, zone);
    row_added(work, frame, net);
    (void)editor_stepped(key, path);
    cli_check(slot_picks() == 3ULL, "a Ctrl press on a selected row takes the attachment out");
    row_added(work, frame, tree_row_found(REDDO2D_TREE_BONE, "left"));
    (void)editor_stepped(key, path);
    cli_check((slot_picks() == 3ULL) && (arm_picks() == 2ULL), "a bone joins the attachments in the selection");
    (void)arm_pressed(work, frame, -7.5f, -7.0f, 0u);
    (void)arm_moved(work, frame, -6.5f, -7.0f);
    cli_check(view_holds(key, "bone root.left x -3 y 0\n") && view_holds(key, "body.body region x 0 y 0 ") &&
                  view_holds(key, "plate.plate region x -1 y 0 "),
              "in the axes World a selected bone carries its selected image");
    arm_undone(work, frame, key);
    EMBED_CALL(r2d_skeleton_compensate.turned, R2dSkeletonEditorCfg, .at = REDDO2D_COMPENSATE_IMAGES);
    (void)arm_pressed(work, frame, -7.5f, -7.0f, 0u);
    (void)arm_moved(work, frame, -6.5f, -7.0f);
    cli_check(view_holds(key, "bone root.left x -3 y 0\n") && view_holds(key, "body.body region x 0 y 0 ") &&
                  view_holds(key, "plate.plate region x -1 y 0 ") && view_holds(key, "vertices -1 4 2 4 -1 7\n"),
              "with Images on, a selected image goes as far as its bone, and the other images of the bone stay");
    arm_undone(work, frame, key);
    EMBED_CALL(r2d_skeleton_compensate.turned, R2dSkeletonEditorCfg, .at = REDDO2D_COMPENSATE_IMAGES);
    cli_check(view_holds(key, s_shelf), "one undo takes back the bone with the attachments");
    (void)pressed(work, frame, R2D_SKELETONVIEW_ROWS + plate);
    (void)editor_stepped(key, path);
    cli_check((slot_picks() == 2ULL) && (arm_picks() == 0ULL), "a press on a row alone selects its attachment alone");
    (void)key_typed(work, frame, "PageUp");
    (void)editor_stepped(key, path);
    cli_check((slot_picks() == 3ULL) && (arm_picks() == 2ULL), "Page Up selects the bone and the attachments again");
    EMBED_CALL(r2d_skeleton_editor.closed, R2dSkeletonEditorCfg, .key = key);
}

// The selection as Spine makes it. With no selection, a drag in empty space selects the bones in a box, and the middle
// button does so over a selection too. With a bone as the selection, the drag from empty space moves it. Page Up and
// Page Down go through the last selections. Ctrl and a digit keep a group, and the digit selects it
static void selects_checked(Work *work, const WindowFrame *frame)
{
    static const char s_pair[] = "skeleton pair\n"
                                 "x -8\n"
                                 "y -8\n"
                                 "size 16 16\n"
                                 "fps 2\n"
                                 "bone root length 1\n"
                                 "bone root.hand x 4 y 4 length 1\n";
    file_written("skel/pair.skeleton", s_pair);
    char key_text[NAME_MAX_LEN];
    const char *const key = view_opened("skel/pair.skeleton", key_text);
    (void)EMBED_CALL(r2d_skeleton_editor.opened, R2dSkeletonEditorCfg, .key = key);
    baked("skel/pair.skeleton", s_pair, 1ULL);
    (void)editor_stepped(key, "skel/pair.skeleton");
    EMBED_CALL(r2d_skeleton_editor.picked, R2dSkeletonEditorCfg, .tool = REDDO2D_TOOL_TRANSLATE,
               .axes = REDDO2D_AXES_PARENT);
    (void)key_typed(work, frame, "Escape");
    (void)arm_pressed(work, frame, -6.0f, -6.0f, 0u);
    (void)arm_moved(work, frame, 6.0f, 6.0f);
    cli_check(shown_read().bone_boxing, "with no selection, a drag in empty space draws a box");
    EMBED_CALL(window_work.released, WorkCfg, .work = work, .frame = frame);
    (void)editor_stepped(key, "skel/pair.skeleton");
    cli_check((arm_picks() == 3ULL) && value_is(1u, "0"), "the box selects its bones, and the toolbar shows the first");
    (void)arm_pressed(work, frame, -6.0f, 6.0f, 0u);
    cli_check((arm_moved(work, frame, -5.0f, 6.0f) == WORK_EDITED) && view_holds(key, "bone root length 1 x 1 y 0\n"),
              "a drag from empty space moves the selected bone");
    arm_undone(work, frame, key);
    const Rect box = arm_box(frame);
    cli_check(EMBED_CALL(window_work.middle_press, WorkCfg, .work = work, .frame = frame,
                         .index = R2D_SKELETONVIEW_VIEWPORT, .x = arm_pixel(box, 3.0f),
                         .y = arm_row(box, 3.0f)) == WORK_TAKEN,
              "the viewport takes the middle button");
    (void)arm_moved(work, frame, 6.0f, 6.0f);
    EMBED_CALL(window_work.released, WorkCfg, .work = work, .frame = frame);
    (void)editor_stepped(key, "skel/pair.skeleton");
    cli_check((arm_picks() == 2ULL) && value_is(1u, "4"), "the middle button selects in a box over a selection");
    (void)key_typed(work, frame, "Mod+1");
    (void)key_typed(work, frame, "Escape");
    (void)editor_stepped(key, "skel/pair.skeleton");
    cli_check(shown_read().values[0] == NULL, "Escape ends the selection");
    (void)key_typed(work, frame, "PageUp");
    (void)editor_stepped(key, "skel/pair.skeleton");
    cli_check((arm_picks() == 2ULL) && value_is(1u, "4"), "Page Up selects the last selection again");
    (void)key_typed(work, frame, "PageUp");
    (void)editor_stepped(key, "skel/pair.skeleton");
    cli_check((arm_picks() == 3ULL) && value_is(1u, "0"), "Page Up again selects the one before it");
    (void)key_typed(work, frame, "PageDown");
    (void)editor_stepped(key, "skel/pair.skeleton");
    cli_check(arm_picks() == 2ULL, "Page Down goes forward");
    (void)key_typed(work, frame, "PageUp");
    (void)EMBED_CALL(window_work.text, WorkCfg, .work = work, .frame = frame, .text = "1", .length = 1ULL);
    (void)editor_stepped(key, "skel/pair.skeleton");
    cli_check((arm_picks() == 2ULL) && value_is(1u, "4"), "the digit selects its group again");
    EMBED_CALL(r2d_skeleton_editor.closed, R2dSkeletonEditorCfg, .key = key);
}

// The pane of the image resize of Spine. The statement of the mesh gives an image of 3 by 4, and the bake has one of
// 6 by 4. The pane stands in the viewport with Yes and No. Yes writes the new texture coordinates, and one undo takes
// them back. Escape is No, and it writes the new size alone
static void resize_checked(Work *work, const WindowFrame *frame)
{
    static const char s_sheet[] = "<svg xmlns=\"http://www.w3.org/2000/svg\" width=\"32\" height=\"32\">"
                                  "<g id=\"face\"><rect x=\"10\" y=\"12\" width=\"6\" height=\"4\" fill=\"#00ff00\"/>"
                                  "</g></svg>";
    static const char s_grown[] = "skeleton grown\n"
                                  "size 16 16\n"
                                  "fps 2\n"
                                  "images grown.svg\n"
                                  "bone root\n"
                                  "slot root.body attachment m\n"
                                  "skin default\n"
                                  "attachment root.body.m mesh path face width 3 height 4 hull 4\n"
                                  "uvs 0 0 1 0 1 1 0 1\n"
                                  "triangles 0 1 2 0 2 3\n"
                                  "vertices -2 -2 4 -2 4 2 -2 2\n"
                                  "end\n"
                                  "end\n";
    static const char s_kept[] = "skeleton grown\n"
                                 "size 16 16\n"
                                 "fps 2\n"
                                 "images grown.svg\n"
                                 "bone root\n"
                                 "slot root.body attachment m\n"
                                 "skin default\n"
                                 "attachment root.body.m mesh path face width 6 height 4 hull 4\n"
                                 "uvs 0.25 0 0.75 0 0.75 1 0.25 1\n"
                                 "triangles 0 1 2 0 2 3\n"
                                 "vertices -2 -2 4 -2 4 2 -2 2\n"
                                 "end\n"
                                 "end\n";
    file_written("skel/grown.svg", s_sheet);
    file_written("skel/grown.skeleton", s_grown);
    char key_text[NAME_MAX_LEN];
    const char *const key = view_opened("skel/grown.skeleton", key_text);
    // the bake reads the art beside the file, and so the store has the file by its whole path
    char path[PATH_MAX_LEN];
    EMBED_CALL(root_internal.full, JupyterRootCtx, .root = s_root, .relative = "skel/grown.skeleton", .joined = path);
    (void)EMBED_CALL(r2d_skeleton_editor.opened, R2dSkeletonEditorCfg, .key = key);
    baked(path, s_grown, 1ULL);
    (void)editor_stepped(key, path);
    const unsigned int yes = R2D_SKELETONVIEW_RESIZE + R2D_SKELETONVIEW_RESIZE_YES;
    int x = 0;
    int y = 0;
    cli_check((shown_read().resize_name != NULL) && part_found(work, frame, yes, &x, &y) &&
                  part_found(work, frame, yes + 1u, &x, &y),
              "a larger image opens the pane with Yes and No");
    cli_check((pressed(work, frame, R2D_SKELETONVIEW_RESIZE) == (int)WORK_TAKEN) && (shown_read().resize_name != NULL),
              "a press on the ground of the pane leaves it open");
    cli_check((pressed(work, frame, yes) == (int)WORK_EDITED) && (shown_read().resize_name == NULL) &&
                  view_holds(key, "face width 6 height 4 hull 4\nuvs 0.25 0 0.75 0 0.75 1 0.25 1\n"),
              "Yes scales the texture coordinates, and the pane closes");
    baked(path, s_kept, 2ULL);
    (void)editor_stepped(key, path);
    cli_check(shown_read().resize_name == NULL, "the bake of the new text asks no question");
    arm_undone(work, frame, key);
    baked(path, s_grown, 3ULL);
    (void)editor_stepped(key, path);
    cli_check(view_holds(key, "face width 3 height 4 hull 4\nuvs 0 0 1 0 1 1 0 1\n") &&
                  (shown_read().resize_name != NULL),
              "one undo takes the answer back, and the pane asks again");
    cli_check((key_typed(work, frame, "Escape") == (int)WORK_EDITED) && (shown_read().resize_name == NULL) &&
                  view_holds(key, "face width 6 height 4 hull 4\nuvs 0 0 1 0 1 1 0 1\n"),
              "Escape is No, and the texture coordinates stay");
    EMBED_CALL(window_work.released, WorkCfg, .work = work, .frame = frame);
}

// Duplicate of Spine for a skin. A press on the skin red shows Duplicate at its name, and it opens a pane. The pane
// shows the options that the skin has a use for. Inherit deform shows while Linked meshes is on. Cancel and Escape
// close the pane with no change. OK puts the new skin and its keys into the text as one step of undo.
//
// Enter on the pane is OK too, and the options that are on stay on for it. A skin with no attachment has no options
static void duplicate_checked(Work *work, const WindowFrame *frame)
{
    static const char s_twin[] = "skeleton twin\n"
                                 "size 16 16\n"
                                 "fps 2\n"
                                 "bone root length 4\n"
                                 "slot root.trim\n"
                                 "skin red\n"
                                 "attachment root.trim.rim mesh\n"
                                 "uvs 0 0 1 0 0 1\n"
                                 "triangles 0 1 2\n"
                                 "vertices 0 0 4 0 0 4\n"
                                 "end\n"
                                 "end\n"
                                 "skin bare\n"
                                 "end\n"
                                 "animation sway\n"
                                 "time 0\n"
                                 "root.trim.deform(rim skin red)\n"
                                 "vertices 1\n"
                                 "end\n";
    file_written("skel/twin.skeleton", s_twin);
    char key_text[NAME_MAX_LEN];
    const char *const key = view_opened("skel/twin.skeleton", key_text);
    (void)EMBED_CALL(r2d_skeleton_editor.opened, R2dSkeletonEditorCfg, .key = key);
    baked("skel/twin.skeleton", s_twin, 1ULL);
    (void)editor_stepped(key, "skel/twin.skeleton");
    const unsigned int part = R2D_SKELETONVIEW_DUPLICATE;
    int x = 0;
    int y = 0;
    (void)pressed(work, frame, R2D_SKELETONVIEW_ROWS + tree_row_found(REDDO2D_TREE_SKIN, "red"));
    cli_check((shown_read().exports == R2D_SKELETON_EXPORT_ON) &&
                  (pressed(work, frame, R2D_SKELETONVIEW_PROPERTIES) == (int)WORK_EDITED) &&
                  view_holds(key, "\nskin red export false\n") && (shown_read().exports == R2D_SKELETON_EXPORT_OFF) &&
                  (pressed(work, frame, R2D_SKELETONVIEW_PROPERTIES) == (int)WORK_EDITED) && view_holds(key, s_twin),
              "a press on Export turns it off for a skin, and a second one turns it on");
    cli_check((shown_read().properties == R2D_SKELETON_PROPERTIES_SKIN) &&
                  (pressed(work, frame, R2D_SKELETONVIEW_TREE_BUTTONS) == (int)WORK_TAKEN) &&
                  shown_read().duplicate_open && part_found(work, frame, part + 1u, &x, &y) &&
                  !part_found(work, frame, part + 2u, &x, &y) && part_found(work, frame, part + 3u, &x, &y) &&
                  part_found(work, frame, part + 4u, &x, &y),
              "Duplicate opens a pane with Linked meshes, Duplicate keys and Rename attachments");
    cli_check((pressed(work, frame, part + 1u) == (int)WORK_TAKEN) &&
                  (shown_read().duplicate_options == REDDO2D_DUPLICATE_LINKED) &&
                  part_found(work, frame, part + 2u, &x, &y),
              "a press on Linked meshes turns it on, and Inherit deform shows");
    cli_check((pressed(work, frame, part + R2D_SKELETONVIEW_DUPLICATE_OK + 1u) == (int)WORK_TAKEN) &&
                  !shown_read().duplicate_open && view_holds(key, "end\nend\nskin bare\nend\nanimation"),
              "Cancel closes the pane with no change");
    (void)pressed(work, frame, R2D_SKELETONVIEW_TREE_BUTTONS);
    cli_check((key_typed(work, frame, "Escape") == (int)WORK_TAKEN) && !shown_read().duplicate_open,
              "Escape closes the pane");
    (void)pressed(work, frame, R2D_SKELETONVIEW_TREE_BUTTONS);
    (void)pressed(work, frame, part + 3u);
    static const char s_made[] = "skin bare\nend\n"
                                 "skin red2\n"
                                 "attachment root.trim.rim linkedmesh parent rim skin red timelines false\n"
                                 "end\n"
                                 "animation sway\n"
                                 "time 0\n"
                                 "root.trim.deform(rim skin red)\n"
                                 "vertices 1\n"
                                 "root.trim.deform(rim skin red2)\n"
                                 "vertices 1\n"
                                 "end\n";
    cli_check((pressed(work, frame, part + R2D_SKELETONVIEW_DUPLICATE_OK) == (int)WORK_EDITED) &&
                  !shown_read().duplicate_open && view_holds(key, s_made),
              "OK puts the skin red2 with a linked mesh, and a copy of the key that names red2");
    EMBED_CALL(window_work.released, WorkCfg, .work = work, .frame = frame);
    // the tree reads the text again at the bake of the new text
    char made[CHECK_COPY];
    (void)EMBED_CALL(document_key.text_each, DocumentKeyCfg, .key = key, .each = text_copied, .context = made);
    baked("skel/twin.skeleton", made, 2ULL);
    (void)EMBED_CALL(r2d_skeleton_editor.step, R2dSkeletonEditorCfg, .key = key);
    cli_check((shown_read().picked_row == tree_row_found(REDDO2D_TREE_SKIN, "red2")) &&
                  (shown_read().properties == R2D_SKELETON_PROPERTIES_SKIN),
              "the new skin is the pick in the tree");
    const ViewInput undo = {.type = EDITOR_VIEW_KEY, .name = "undo"};
    view_input(key, &undo);
    (void)EMBED_CALL(r2d_skeleton_editor.step, R2dSkeletonEditorCfg, .key = key);
    cli_check(view_holds(key, "skin bare\nend\nanimation sway\ntime 0\nroot.trim.deform(rim skin red)\n"
                              "vertices 1\nend\n"),
              "one undo takes back the skin and its key");
    (void)pressed(work, frame, R2D_SKELETONVIEW_ROWS + tree_row_found(REDDO2D_TREE_SKIN, "bare"));
    (void)pressed(work, frame, R2D_SKELETONVIEW_TREE_BUTTONS);
    const int none = !part_found(work, frame, part + 1u, &x, &y) && !part_found(work, frame, part + 3u, &x, &y) &&
                     !part_found(work, frame, part + 4u, &x, &y);
    cli_check(none && (key_typed(work, frame, "Enter") == (int)WORK_EDITED) &&
                  view_holds(key, "skin bare\nend\nskin bare2\nend\nanimation sway\n"),
              "a skin with no attachment shows no option, and Enter makes its duplicate");
    EMBED_CALL(window_work.released, WorkCfg, .work = work, .frame = frame);
    EMBED_CALL(r2d_skeleton_editor.closed, R2dSkeletonEditorCfg, .key = key);
}

// The foot of the Hierarchy cuts the row of the animation, 6 pixels under its top. A press lights that row, and its
// ground stays inside the Hierarchy
static void tree_cut_checked(Raster *raster, Work *work, const WindowFrame *frame, const Palette *palette,
                             const char *key)
{
    const int cut = 8;
    const int wanted = (cut * R2D_SKELETONVIEW_ROW) + 6;
    EMBED_CALL(r2d_view_panels.size_set, R2dViewPanelsCfg, .at = R2D_PANEL_FOOT,
               .size = frame->editor.height - R2D_PANEL_SPACE - R2D_PANEL_TAB - R2D_SKELETONVIEW_ROW - wanted);
    const Rect tree = tree_body(frame);
    const int foot = tree.y + tree.height;
    cli_check((tree.height == wanted) && (work->scroll == 0u),
              "the foot of the Hierarchy cuts the row of the animation");
    (void)pressed(work, frame, R2D_SKELETONVIEW_ROWS + (unsigned int)cut);
    drawn(raster, work, frame, palette);
    const int x = tree.x + tree.width - 2;
    cli_check(pixel_at(raster, x, foot - 1) == palette->selection_idle,
              "a press lights the part of the row that shows");
    cli_check(pixel_at(raster, x, foot + R2D_PANEL_SPACE + 2) != palette->selection_idle,
              "the part of the row past the foot of the Hierarchy does not show");
    EMBED_CALL(r2d_view_panels.size_set, R2dViewPanelsCfg, .at = R2D_PANEL_FOOT, .size = R2D_PANEL_FOOT_HEIGHT);
    const ViewInput off_bone = {.type = VIEW_POSITION, .row = 0ULL, .column = 0ULL};
    view_input(key, &off_bone);
}

// Animate mode: the mode switch at the top left, with Setup lit. Animate makes the first animation active, and the
// next frame shows the bone a quarter turn on. Then the play, the Dopesheet and the keys. Setup goes back, and a press
// on the row of the animation makes it active again
static void animate_checked(Raster *raster, Work *work, const WindowFrame *frame, const Palette *palette,
                            const char *key)
{
    const Rect rect = panel_body(frame, R2D_PANEL_SCENE);
    const int setup_x = rect.x + R2D_SKELETONVIEW_PAD + 1;
    const int setup_y = rect.y + R2D_SKELETONVIEW_GAP + 1;
    const ViewInput off_bone = {.type = VIEW_POSITION, .row = 0ULL, .column = 0ULL};
    view_input(key, &off_bone);
    drawn(raster, work, frame, palette);
    cli_check((EMBED_CALL(window_work.hit, WorkCfg, .work_read = work, .frame = frame, .x = setup_x, .y = setup_y) ==
               R2D_SKELETONVIEW_MODE) &&
                  (pixel_at(raster, setup_x, setup_y) == palette->selection),
              "the mode switch stands at the top left of the viewport, with Setup on the ground of the selection");
    cli_check(pressed(work, frame, R2D_SKELETONVIEW_MODE + 1u) == (int)WORK_TAKEN, "a press on Animate");
    R2dSkeletonEditorShown shown = shown_read();
    cli_check((shown.mode == R2D_SKELETON_EDITOR_ANIMATE) && (shown.span->frames == 2u) && (shown.at == 0u) &&
                  cellul.eq(&(CatenaFinitaCfg){.src = shown.span->name, .other = "turn", .cap = 8ULL}),
              "Animate makes the first animation active at its first frame");
    // the Dopesheet takes its height at the foot under the toolbar, and the box stands in the middle of the rest
    const Rect box = box_placed(frame);
    drawn(raster, work, frame, palette);
    cli_check(pixel_at(raster, box.x + 80, box.y + 64) == 0xff989898u,
              "the first frame shows the bone as the setup pose does");
    (void)pressed(work, frame, R2D_SKELETONVIEW_CONTROL + R2D_SKELETON_EDITOR_NEXT);
    drawn(raster, work, frame, palette);
    cli_check((shown_read().at == 1u) && (pixel_at(raster, box.x + 80, box.y + 64) != 0xff989898u) &&
                  ((pixel_at(raster, box.x + 64, box.y + 80) == 0xff989898u) ||
                   (pixel_at(raster, box.x + 64, box.y + 48) == 0xff989898u)),
              "the next frame shows the bone a quarter turn on");
    (void)pressed(work, frame, R2D_SKELETONVIEW_CONTROL + R2D_SKELETON_EDITOR_NEXT);
    cli_check(shown_read().at == 2u, "with no loop the next frame of the last frame is past the end");
    (void)pressed(work, frame, R2D_SKELETONVIEW_CONTROL + R2D_SKELETON_EDITOR_FIRST);
    cli_check(shown_read().at == 0u, "a press on the first control shows the first frame");
    tree_cut_checked(raster, work, frame, palette, key);
    play_checked(raster, work, frame, palette, key);
    sheet_checked(raster, work, frame, palette, key);
    graph_checked(raster, work, frame, palette, key);
    edits_checked(raster, work, frame, palette, key);
    keys_checked(raster, work, frame, palette, key, box);
    (void)pressed(work, frame, R2D_SKELETONVIEW_MODE);
    cli_check(shown_read().mode == R2D_SKELETON_EDITOR_SETUP, "Setup goes back to the setup pose");
    Position cursor = {0ULL, 0ULL};
    cli_check((pressed(work, frame, R2D_SKELETONVIEW_ROWS + tree_row_found(REDDO2D_TREE_ANIMATION, "turn")) ==
               (int)WORK_CURSOR) &&
                  (shown_read().mode == R2D_SKELETON_EDITOR_ANIMATE) && (shown_read().span->frames == 2u) &&
                  EMBED_CALL(view_cursor_table.cursor, ViewCursorCfg, .key = key, .cursor = &cursor) &&
                  (cursor.line == 12ULL),
              "a press on the row of an animation makes it active, and puts the cursor on its statement");
    (void)pressed(work, frame, R2D_SKELETONVIEW_MODE);
}

// Set Parent of Spine for slots, with the word and with a drag. The attachments keep their places in the world
static void slot_parent_checked(Work *work, const WindowFrame *frame)
{
    static const char s_pegs[] = "skeleton pegs\n"
                                 "x -8\n"
                                 "y -8\n"
                                 "size 16 16\n"
                                 "bone root\n"
                                 "bone root.left x -4\n"
                                 "bone root.right x 4 y 2\n"
                                 "slot root.left.coat attachment coat\n"
                                 "slot root.left.hat\n"
                                 "slot root.right.cane attachment cane\n"
                                 "skin default\n"
                                 "attachment root.left.coat.coat region width 2 height 2 x 1\n"
                                 "attachment root.right.cane.cane region width 2 height 2 x 0.123456\n"
                                 "end\n";
    file_written("skel/pegs.skeleton", s_pegs);
    char key_text[NAME_MAX_LEN];
    const char *const key = view_opened("skel/pegs.skeleton", key_text);
    (void)EMBED_CALL(r2d_skeleton_editor.opened, R2dSkeletonEditorCfg, .key = key);
    baked("skel/pegs.skeleton", s_pegs, 1ULL);
    (void)editor_stepped(key, "skel/pegs.skeleton");
    static const char s_moved[] = "slot root.right.coat attachment coat\n"
                                  "slot root.right.hat\n"
                                  "slot root.right.cane attachment cane\n"
                                  "skin default\n"
                                  "attachment root.right.coat.coat region width 2 height 2 x -7 y -2\n"
                                  "attachment root.right.cane.cane region width 2 height 2 x 0.123456\n";
    (void)loom_pressed(work, frame, REDDO2D_TREE_SLOT, "coat", 1u);
    (void)EMBED_CALL(window_work.press, WorkCfg, .work = work, .frame = frame,
                     .index = R2D_SKELETONVIEW_ROWS + tree_row_found(REDDO2D_TREE_SLOT, "hat"), .mods = MOD_CONTROL);
    EMBED_CALL(window_work.released, WorkCfg, .work = work, .frame = frame);
    cli_check((pressed(work, frame, R2D_SKELETONVIEW_PROPERTIES + 5u) == (int)WORK_TAKEN) &&
                  (shown_read().parenting == R2D_SKELETON_PARENTING_SLOT),
              "a `slot` has Set Parent");
    cli_check((pressed(work, frame, R2D_SKELETONVIEW_ROWS + tree_row_found(REDDO2D_TREE_BONE, "right")) ==
               (int)WORK_EDITED) &&
                  view_holds(key, s_moved) && (shown_read().parenting == 0u),
              "a press on a bone gives it the selected slots, and their attachments keep their places");
    cli_check((shown_read().properties == R2D_SKELETON_PROPERTIES_SLOT) &&
                  (shown_read().tree[tree_row_found(REDDO2D_TREE_SLOT, "coat")].selected != 0u) &&
                  (shown_read().tree[tree_row_found(REDDO2D_TREE_SLOT, "hat")].selected != 0u),
              "the slots stay the selection");
    arm_undone(work, frame, key);
    cli_check(view_holds(key, s_pegs), "one undo takes back Set Parent of the slots");
    baked("skel/pegs.skeleton", s_pegs, 3ULL);
    (void)editor_stepped(key, "skel/pegs.skeleton");
    file_dropped(work, frame, tree_row_found(REDDO2D_TREE_SLOT, "hat"), tree_row_found(REDDO2D_TREE_BONE, "right"));
    cli_check(view_holds(key, "slot root.left.coat attachment coat\nslot root.right.hat\n"),
              "a drag of a `slot` onto a bone does the same");
    arm_undone(work, frame, key);

    baked("skel/pegs.skeleton", s_pegs, 5ULL);
    (void)editor_stepped(key, "skel/pegs.skeleton");
    file_dropped(work, frame, tree_row_found(REDDO2D_TREE_ATTACHMENT, "cane"),
                 tree_row_found(REDDO2D_TREE_SLOT, "coat"));
    cli_check(view_holds(key, "slot root.left.coat attachment coat\nslot root.left.hat\nslot root.right.cane\n") &&
                  view_holds(key, "attachment root.left.coat.cane region width 2 height 2 x 8.12 y 2\n") &&
                  view_holds(key, "attachment root.left.coat.coat region width 2 height 2 x 1\n"),
              "an attachment drops on a `slot`, and keeps its place in the world");
    arm_undone(work, frame, key);
    cli_check(view_holds(key, s_pegs), "one undo takes the attachment back");
    baked("skel/pegs.skeleton", s_pegs, 7ULL);
    (void)editor_stepped(key, "skel/pegs.skeleton");
    (void)loom_pressed(work, frame, REDDO2D_TREE_ATTACHMENT, "coat", 1u);
    (void)EMBED_CALL(window_work.text, WorkCfg, .work = work, .frame = frame, .text = "p", .length = 1ULL);
    cli_check((shown_read().parenting == R2D_SKELETON_PARENTING_ATTACHMENT) &&
                  (pressed(work, frame, R2D_SKELETONVIEW_ROWS + tree_row_found(REDDO2D_TREE_BONE, "right")) ==
                   (int)WORK_EDITED) &&
                  view_holds(key, "slot root.left.coat\nslot root.left.hat\nslot root.right.cane attachment cane\n"
                                  "slot root.right.coat attachment coat\n") &&
                  view_holds(key, "attachment root.right.coat.coat region width 2 height 2 x -7 y -2\n"),
              "Set Parent on a bone gives it a new `slot` with the attachment");
    arm_undone(work, frame, key);
    cli_check(view_holds(key, s_pegs), "one undo takes back the new `slot` too");
    EMBED_CALL(r2d_skeleton_editor.closed, R2dSkeletonEditorCfg, .key = key);
    view_ended(key);
}

// Set Parent and New Bone of Spine for a bone. New Bone puts a bone at the tip. Set Parent takes a press in the tree
// and one in the viewport, and a drag in the tree does the same. Two selected bones go as one step of undo
static void bone_parent_checked(Work *work, const WindowFrame *frame)
{
    static const char s_joint[] = "skeleton joint\n"
                                  "x -8\n"
                                  "y -8\n"
                                  "size 16 16\n"
                                  "bone root x -6 y -6 length 4\n"
                                  "bone root.turn x 2 y 6 length 4\n"
                                  "bone root.reach x 8 y 2\n"
                                  "bone root.goal x 8 y 8\n"
                                  "slot root.turn.tag\n";
    file_written("skel/joint.skeleton", s_joint);
    char key_text[NAME_MAX_LEN];
    const char *const key = view_opened("skel/joint.skeleton", key_text);
    (void)EMBED_CALL(r2d_skeleton_editor.opened, R2dSkeletonEditorCfg, .key = key);
    baked("skel/joint.skeleton", s_joint, 1ULL);
    (void)editor_stepped(key, "skel/joint.skeleton");
    const unsigned int grows = R2D_SKELETONVIEW_PROPERTIES + 4u;
    const unsigned int parents = grows + 1u;
    int x = 0;
    int y = 0;
    (void)pressed(work, frame, R2D_SKELETONVIEW_ROWS + tree_row_found(REDDO2D_TREE_BONE, "root"));
    cli_check(part_found(work, frame, grows, &x, &y) && (shown_read().bone_parents == 0u) &&
                  !part_found(work, frame, parents + 1u, &x, &y),
              "a root has New Bone and no Set Parent");
    (void)pressed(work, frame, R2D_SKELETONVIEW_ROWS + tree_row_found(REDDO2D_TREE_BONE, "turn"));
    cli_check(part_found(work, frame, parents, &x, &y) && (pressed(work, frame, grows) == (int)WORK_EDITED) &&
                  view_holds(key, "bone root.turn x 2 y 6 length 4\nbone root.turn.bone x 4 y 0\nbone root.reach"),
              "New Bone puts a bone at the tip of the bone on show");
    arm_undone(work, frame, key);
    cli_check(tree_row_found(REDDO2D_TREE_BONE, "bone") == shown_read().rows,
              "after an undo the tree follows the text with no new bake");
    (void)pressed(work, frame, R2D_SKELETONVIEW_ROWS + tree_row_found(REDDO2D_TREE_BONE, "turn"));
    cli_check((pressed(work, frame, parents) == (int)WORK_TAKEN) &&
                  (shown_read().parenting == R2D_SKELETON_PARENTING_BONE) &&
                  (key_typed(work, frame, "Escape") == (int)WORK_TAKEN) && (shown_read().parenting == 0u) &&
                  view_holds(key, s_joint),
              "a press on Set Parent turns it on for a bone, and Escape ends it");
    (void)EMBED_CALL(window_work.text, WorkCfg, .work = work, .frame = frame, .text = "p", .length = 1ULL);
    (void)pressed(work, frame, R2D_SKELETONVIEW_ROWS + tree_row_found(REDDO2D_TREE_SLOT, "tag"));
    cli_check((shown_read().parenting == R2D_SKELETON_PARENTING_BONE) && view_holds(key, s_joint),
              "P turns it on too, and a press on a row that is no bone changes nothing");
    static const char s_reached[] = "bone root x -6 y -6 length 4\n"
                                    "bone root.reach x 8 y 2\n"
                                    "bone root.reach.turn x -6 y 4 length 4\n"
                                    "bone root.goal x 8 y 8\n"
                                    "slot root.reach.turn.tag\n";
    cli_check((pressed(work, frame, R2D_SKELETONVIEW_ROWS + tree_row_found(REDDO2D_TREE_BONE, "reach")) ==
               (int)WORK_EDITED) &&
                  view_holds(key, s_reached) && (shown_read().parenting == 0u),
              "a press on a bone puts the selected bone under it, in its place, with its slot");
    const unsigned int moved = tree_row_found(REDDO2D_TREE_BONE, "turn");
    cli_check((shown_read().tree[moved].depth ==
               (shown_read().tree[tree_row_found(REDDO2D_TREE_BONE, "reach")].depth + 1u)) &&
                  (shown_read().properties == R2D_SKELETON_PROPERTIES_BONE),
              "the tree follows the text, and the bone stays the selection");
    arm_undone(work, frame, key);
    cli_check(view_holds(key, s_joint), "one undo takes back Set Parent of a bone");
    baked("skel/joint.skeleton", s_joint, 3ULL);
    (void)editor_stepped(key, "skel/joint.skeleton");
    (void)pressed(work, frame, R2D_SKELETONVIEW_ROWS + tree_row_found(REDDO2D_TREE_BONE, "turn"));
    (void)pressed(work, frame, parents);
    cli_check((arm_pressed(work, frame, 2.0f, -4.0f, 0u) == WORK_EDITED) && view_holds(key, s_reached),
              "a press on a bone in the viewport gives the new parent too");
    arm_undone(work, frame, key);
    baked("skel/joint.skeleton", s_joint, 4ULL);
    (void)editor_stepped(key, "skel/joint.skeleton");
    // the drag in the tree
    const unsigned int from = R2D_SKELETONVIEW_ROWS + tree_row_found(REDDO2D_TREE_BONE, "turn");
    int to_x = 0;
    int to_y = 0;
    (void)part_found(work, frame, R2D_SKELETONVIEW_ROWS + tree_row_found(REDDO2D_TREE_BONE, "reach"), &to_x, &to_y);
    (void)part_found(work, frame, from, &x, &y);
    (void)EMBED_CALL(window_work.press, WorkCfg, .work = work, .frame = frame, .index = from, .x = x, .y = y);
    (void)moved_to(work, frame, x + 1, y, 0u);
    EMBED_CALL(window_work.released, WorkCfg, .work = work, .frame = frame);
    cli_check(view_holds(key, s_joint), "a press with a small move is no drag");
    (void)EMBED_CALL(window_work.press, WorkCfg, .work = work, .frame = frame, .index = from, .x = x, .y = y);
    (void)moved_to(work, frame, to_x, to_y, 0u);
    int due_x = 0;
    int due_y = 0;
    const int waited = r2d_skeletonview_drag_waits() && !r2d_skeletonview_drag_due(&due_x, &due_y);
    EMBED_CALL(window_work.released, WorkCfg, .work = work, .frame = frame);
    cli_check(waited && !r2d_skeletonview_drag_waits() && view_holds(key, s_joint),
              "a drag that ends before its delay moves nothing");
    (void)EMBED_CALL(window_work.press, WorkCfg, .work = work, .frame = frame, .index = from, .x = x, .y = y);
    (void)moved_to(work, frame, to_x, to_y, 0u);
    platform_paused(DRAG_WAIT_MS);
    const int due = r2d_skeletonview_drag_due(&due_x, &due_y) && (due_x == to_x) && (due_y == to_y);
    (void)moved_to(work, frame, due_x, due_y, 0u);
    cli_check(due && !r2d_skeletonview_drag_waits(), "a drag whose pointer stands still begins after its delay");
    (void)moved_to(work, frame, to_x, 0, 0u);
    cli_check(r2d_skeletonview_drag_waits(), "with the pointer over the tree the drag scrolls it");
    (void)moved_to(work, frame, to_x, to_y, 0u);
    (void)EMBED_CALL(window_work.right_press, WorkCfg, .work = work, .frame = frame,
                     .index = R2D_SKELETONVIEW_ROWS + tree_row_found(REDDO2D_TREE_GROUP, "Animations"), .x = to_x,
                     .y = to_y);
    cli_check(!r2d_skeletonview_drag_waits() &&
                  (shown_read().tree[tree_row_found(REDDO2D_TREE_GROUP, "Animations")].closed ==
                   shown_read().tree[tree_row_found(REDDO2D_TREE_GROUP, "Animations")].parent),
              "a right press in the drag closes a row, and the drag goes on");
    cli_check(view_holds(key, s_joint), "a drag changes nothing before its release");
    EMBED_CALL(window_work.released, WorkCfg, .work = work, .frame = frame);
    cli_check(view_holds(key, s_reached), "a drag of a bone onto another in the tree puts it under that bone");
    arm_undone(work, frame, key);
    baked("skel/joint.skeleton", s_joint, 5ULL);
    (void)editor_stepped(key, "skel/joint.skeleton");
    // two bones
    (void)pressed(work, frame, R2D_SKELETONVIEW_ROWS + tree_row_found(REDDO2D_TREE_BONE, "turn"));
    row_added(work, frame, tree_row_found(REDDO2D_TREE_BONE, "reach"));
    (void)EMBED_CALL(window_work.text, WorkCfg, .work = work, .frame = frame, .text = "p", .length = 1ULL);
    cli_check(
        (pressed(work, frame, R2D_SKELETONVIEW_ROWS + tree_row_found(REDDO2D_TREE_BONE, "goal")) == (int)WORK_EDITED) &&
            view_holds(key, "bone root x -6 y -6 length 4\n"
                            "bone root.goal x 8 y 8\n"
                            "bone root.goal.reach x 0 y -6\n"
                            "bone root.goal.turn x -6 y -2 length 4\n"
                            "slot root.goal.turn.tag\n") &&
            (arm_picks() == 12ULL),
        "two selected bones go under the new parent, and both stay the selection");
    arm_undone(work, frame, key);
    cli_check(view_holds(key, s_joint), "one undo takes both back");
    EMBED_CALL(r2d_skeleton_editor.closed, R2dSkeletonEditorCfg, .key = key);
}

// Split of a bone. Its word shows for a bone with a length, and its pane takes the number and the options. Enter in the
// field splits the bone with its number, and one undo takes it back
static void bone_split_checked(Work *work, const WindowFrame *frame)
{
    static const char s_fork[] = "skeleton fork\n"
                                 "x -8\n"
                                 "y -8\n"
                                 "size 16 16\n"
                                 "bone root x -6 y -6 length 4\n"
                                 "bone root.arm x 2 y 6 length 12\n"
                                 "bone root.tag x 8 y 8\n";
    file_written("skel/fork.skeleton", s_fork);
    char key_text[NAME_MAX_LEN];
    const char *const key = view_opened("skel/fork.skeleton", key_text);
    (void)EMBED_CALL(r2d_skeleton_editor.opened, R2dSkeletonEditorCfg, .key = key);
    baked("skel/fork.skeleton", s_fork, 1ULL);
    (void)editor_stepped(key, "skel/fork.skeleton");
    const unsigned int splits = R2D_SKELETONVIEW_PROPERTIES + 6u;
    const unsigned int pane = R2D_SKELETONVIEW_SPLIT;
    int x = 0;
    int y = 0;
    (void)pressed(work, frame, R2D_SKELETONVIEW_ROWS + tree_row_found(REDDO2D_TREE_BONE, "tag"));
    cli_check(!part_found(work, frame, splits, &x, &y) && (shown_read().split.offered == 0u),
              "a bone with no length has no Split");
    (void)pressed(work, frame, R2D_SKELETONVIEW_ROWS + tree_row_found(REDDO2D_TREE_BONE, "arm"));
    cli_check((pressed(work, frame, splits) == (int)WORK_TAKEN) && shown_read().split.open &&
                  (shown_read().split.count == 4u) && (shown_read().split.options == 0u) && view_holds(key, s_fork),
              "Split opens its pane with four bones and no option");
    (void)pressed(work, frame, pane + R2D_SKELETONVIEW_SPLIT_NESTED);
    (void)pressed(work, frame, pane + R2D_SKELETONVIEW_SPLIT_FIBONACCI);
    (void)pressed(work, frame, pane + R2D_SKELETONVIEW_SPLIT_FIELD);
    (void)field_typed(work, frame, "3");
    cli_check((key_typed(work, frame, "Enter") == (int)WORK_EDITED) && !shown_read().split.open &&
                  view_holds(key, "bone root.arm x 2 y 6 length 6\n"
                                  "bone root.arm.arm2 x 6 length 4\n"
                                  "bone root.arm.arm2.arm3 x 4 length 2\n"
                                  "bone root.tag x 8 y 8\n") &&
                  (arm_picks() == 2ULL),
              "Enter in the field splits the bone into nested bones by Fibonacci, and the bone stays the selection");
    arm_undone(work, frame, key);
    cli_check(view_holds(key, s_fork), "one undo takes the split back");
    (void)pressed(work, frame, R2D_SKELETONVIEW_ROWS + tree_row_found(REDDO2D_TREE_BONE, "arm"));
    (void)pressed(work, frame, splits);
    cli_check((shown_read().split.count == 3u) &&
                  (shown_read().split.options == (REDDO2D_SPLIT_NESTED | REDDO2D_SPLIT_FIBONACCI)),
              "the number and the options stay for the next split");
    (void)pressed(work, frame, pane + R2D_SKELETONVIEW_SPLIT_NESTED);
    (void)pressed(work, frame, pane + R2D_SKELETONVIEW_SPLIT_FIBONACCI);
    // the slider
    (void)part_found(work, frame, pane + R2D_SKELETONVIEW_SPLIT_SLIDER, &x, &y);
    (void)EMBED_CALL(window_work.press, WorkCfg, .work = work, .frame = frame,
                     .index = pane + R2D_SKELETONVIEW_SPLIT_SLIDER, .x = x, .y = y);
    (void)moved_to(work, frame, x + 2000, y, 0u);
    cli_check((shown_read().split.count == REDDO2D_SPLITS) && (shown_read().split.share == 1.0f),
              "a drag of the slider to its end gives the most bones");
    (void)moved_to(work, frame, x - 2000, y, 0u);
    EMBED_CALL(window_work.released, WorkCfg, .work = work, .frame = frame);
    (void)moved_to(work, frame, x + 2000, y, 0u);
    cli_check((shown_read().split.count == 2u) && !shown_read().split.held,
              "a drag to its start gives two bones, and the release ends the drag");
    (void)pressed(work, frame, pane + R2D_SKELETONVIEW_SPLIT_FIELD);
    (void)key_typed(work, frame, "Up");
    (void)key_typed(work, frame, "Up");
    cli_check((key_typed(work, frame, "Down") == (int)WORK_TAKEN) && (shown_read().split.count == 3u),
              "the arrow keys in the field step the number");
    cli_check((key_typed(work, frame, "Escape") == (int)WORK_TAKEN) && !shown_read().split.open &&
                  !shown_read().field_open && view_holds(key, s_fork),
              "Escape closes the pane with no change");
    (void)pressed(work, frame, splits);
    cli_check((pressed(work, frame, pane + R2D_SKELETONVIEW_SPLIT_OK) == (int)WORK_EDITED) &&
                  view_holds(key, "bone root.arm x 2 y 6 length 4\n"
                                  "bone root.arm2 x 6 y 6 length 4\n"
                                  "bone root.arm3 x 10 y 6 length 4\n"
                                  "bone root.tag x 8 y 8\n"),
              "OK with no option gives equal bones under the same parent");
    arm_undone(work, frame, key);
    // a root has no Set Parent, and Split stands in its place
    (void)pressed(work, frame, R2D_SKELETONVIEW_ROWS + tree_row_found(REDDO2D_TREE_BONE, "root"));
    (void)pressed(work, frame, splits - 1u);
    cli_check(shown_read().split.open && (shown_read().split.options == REDDO2D_SPLIT_NESTED),
              "Split of a root has Nested on");
    (void)pressed(work, frame, R2D_SKELETONVIEW_ROWS + tree_row_found(REDDO2D_TREE_BONE, "arm"));
    cli_check(!shown_read().split.open, "another selection closes the pane");
    (void)pressed(work, frame, splits);
    cli_check((pressed(work, frame, pane + R2D_SKELETONVIEW_SPLIT_OK + 1u) == (int)WORK_TAKEN) &&
                  !shown_read().split.open && view_holds(key, s_fork),
              "Cancel closes the pane with no change");
    EMBED_CALL(r2d_skeleton_editor.closed, R2dSkeletonEditorCfg, .key = key);
}

// Inherit of the bone `turn` in animate mode, at the frame 0 of the animation `wave`. A press on a check waits for a
// key, and its key button, K and Auto Key each write one
static void bone_inherit_checked(Work *work, const WindowFrame *frame, const char *key)
{
    const unsigned int first = R2D_SKELETONVIEW_BONE_KEYS;
    const unsigned int keying = first + R2D_SKELETONVIEW_BONE_KEYING;
    int x = 0;
    int y = 0;
    cli_check(part_found(work, frame, keying, &x, &y) &&
                  (shown_read().bone.inherit_state == R2D_SKELETON_EDITOR_KEY_NONE),
              "in animate mode Inherit has its key button, with no key");
    cli_check((pressed(work, frame, first + R2D_SKELETON_BONE_SCALE) == (int)WORK_TAKEN) &&
                  (shown_read().bone.on == 0x15u) &&
                  (shown_read().bone.inherit_state == R2D_SKELETON_EDITOR_KEY_CHANGED) &&
                  view_holds(key, "root.rotate(deg 0)\nend\n"),
              "a press on Scale is a change that no key holds");
    cli_check((pressed(work, frame, keying) == (int)WORK_EDITED) &&
                  view_holds(key, "root.rotate(deg 0)\nroot.turn.inherit(noScale)\nend\n") &&
                  view_holds(key, "bone root.turn x 2 y 6\n") &&
                  (shown_read().bone.inherit_state == R2D_SKELETON_EDITOR_KEY_KEYED) && (shown_read().bone.on == 0x15u),
              "the key button writes the key, and the setup pose stays");
    (void)pressed(work, frame, first + R2D_SKELETON_BONE_ROTATION);
    cli_check((shown_read().bone.inherit_state == R2D_SKELETON_EDITOR_KEY_CHANGED) &&
                  EMBED_CALL(r2d_skeleton_key.changes, R2dSkeletonEditorCfg, .key = NULL) &&
                  view_holds(key, "root.rotate(deg 0)\nroot.turn.inherit(onlyTranslation)\nend\n"),
              "K puts the next change into the same key");
    arm_undone(work, frame, key);
    (void)editor_stepped(key, "skel/knob.skeleton");
    cli_check(view_holds(key, "root.turn.inherit(noScale)\n") && (shown_read().bone.on == 0x15u) &&
                  (shown_read().bone.inherit_state == R2D_SKELETON_EDITOR_KEY_KEYED),
              "after an undo the checks follow the key of the text");
    EMBED_CALL(r2d_skeleton_key.automatic, R2dSkeletonEditorCfg, .key = NULL);
    cli_check((pressed(work, frame, first + R2D_SKELETON_BONE_SCALE) == (int)WORK_EDITED) &&
                  view_holds(key, "root.turn.inherit(normal)\n"),
              "with Auto Key the press writes the key");
    EMBED_CALL(r2d_skeleton_key.automatic, R2dSkeletonEditorCfg, .key = NULL);
    (void)pressed(work, frame, first + R2D_SKELETON_BONE_SCALE);
    EMBED_CALL(r2d_skeleton_editor.moded, R2dSkeletonEditorCfg, .mode = R2D_SKELETON_EDITOR_SETUP);
    cli_check((shown_read().bone.on == 0x17u) && (shown_read().bone.inherit_state == R2D_SKELETON_EDITOR_KEY_OFF) &&
                  !part_found(work, frame, keying, &x, &y),
              "setup mode loses the change, shows the setup pose and has no key button");
    EMBED_CALL(r2d_skeleton_editor.moded, R2dSkeletonEditorCfg, .mode = R2D_SKELETON_EDITOR_ANIMATE);
}

// Separate of the bone `turn` in animate mode, at the frame 0 of the animation `wave`. The key button of Translate
// writes a key of both, and Separate splits it and joins it again
static void bone_separate_checked(Work *work, const WindowFrame *frame, const char *key)
{
    const unsigned int check = R2D_SKELETONVIEW_BONE_KEYS + R2D_SKELETONVIEW_BONE_SEPARATE;
    const unsigned int button = R2D_SKELETONVIEW_KEYING + REDDO2D_TOOL_TRANSLATE;
    // the fields of a number go by tool, X before Y, after the one field of Rotate
    const unsigned int across = R2D_SKELETONVIEW_VALUES + 1u;
    const unsigned int bit = 1u << REDDO2D_TOOL_TRANSLATE;
    cli_check(shown_read().bone.separating && (shown_read().bone.separate == 0u) &&
                  (pressed(work, frame, check) == (int)WORK_TAKEN) && (shown_read().bone.separate == bit),
              "Separate goes on for a bone with no key, and the text stays");
    cli_check((pressed(work, frame, button) == (int)WORK_EDITED) &&
                  view_holds(key, "root.turn.translatex(px 0)\nroot.turn.translatey(px 0)\nend\n") &&
                  (shown_read().key_states[REDDO2D_TOOL_TRANSLATE] == R2D_SKELETON_EDITOR_KEY_KEYED),
              "the key button then writes a key of X and a key of Y");
    (void)pressed(work, frame, across);
    (void)field_typed(work, frame, "5");
    (void)key_typed(work, frame, "Enter");
    cli_check(EMBED_CALL(r2d_skeleton_key.changes, R2dSkeletonEditorCfg, .key = NULL) &&
                  view_holds(key, "root.turn.translatex(px 3)\nroot.turn.translatey(px 0)\nend\n"),
              "K after a change of X writes the key of X");
    cli_check((pressed(work, frame, check) == (int)WORK_EDITED) &&
                  view_holds(key, "root.turn.translate(px 3 0)\nend\n") && (shown_read().bone.separate == 0u),
              "Separate off joins the two keys");
    arm_undone(work, frame, key);
    (void)editor_stepped(key, "skel/knob.skeleton");
    cli_check(view_holds(key, "root.turn.translatex(px 3)\nroot.turn.translatey(px 0)\nend\n") &&
                  (shown_read().bone.separate == bit),
              "one undo splits the key again, and the check follows the text");
    // the button in the row of the bone, with a change of X
    const unsigned int row = tree_row_found(REDDO2D_TREE_BONE, "turn");
    const unsigned int still = shown_read().tree[row].key_state;
    (void)pressed(work, frame, across);
    (void)field_typed(work, frame, "+2");
    (void)key_typed(work, frame, "Enter");
    cli_check((still == R2D_SKELETON_EDITOR_KEY_OFF) &&
                  (shown_read().tree[row].key_state == R2D_SKELETON_EDITOR_KEY_CHANGED) &&
                  (pressed(work, frame, R2D_SKELETONVIEW_ROW_BUTTONS + row) == (int)WORK_EDITED) &&
                  view_holds(key, "root.turn.translatex(px 5)\nroot.turn.translatey(px 0)\nend\n") &&
                  (shown_read().tree[row].key_state == R2D_SKELETON_EDITOR_KEY_OFF),
              "a bone with a change has a key button in the tree, and a press keys the change");
}

// The properties of the bones in the Inspector. The bone `reach` is of an IK constraint, and thus has a lock on its
// Inherit. A change goes to each selected bone as one step of undo
static void bone_keys_checked(Raster *raster, Work *work, const WindowFrame *frame, const Palette *palette)
{
    static const char s_knob[] = "skeleton knob\n"
                                 "x -8\n"
                                 "y -8\n"
                                 "size 16 16\n"
                                 "fps 2\n"
                                 "bone root x -6 y -6 length 4\n"
                                 "bone root.turn x 2 y 6 length 3\n"
                                 "bone root.reach x 8 y 2 length 2\n"
                                 "bone root.goal x 8 y 8\n"
                                 "ik grab target root.goal bones root.reach\n"
                                 "animation wave\n"
                                 "time 0\n"
                                 "root.rotate(deg 0)\n"
                                 "end\n";
    const unsigned int first = R2D_SKELETONVIEW_BONE_KEYS;
    file_written("skel/knob.skeleton", s_knob);
    char key_text[NAME_MAX_LEN];
    const char *const key = view_opened("skel/knob.skeleton", key_text);
    (void)EMBED_CALL(r2d_skeleton_editor.opened, R2dSkeletonEditorCfg, .key = key);
    baked("skel/knob.skeleton", s_knob, 1ULL);
    (void)editor_stepped(key, "skel/knob.skeleton");
    int x = 0;
    int y = 0;
    (void)pressed(work, frame, R2D_SKELETONVIEW_ROWS + tree_row_found(REDDO2D_TREE_ANIMATION, "wave"));
    EMBED_CALL(r2d_skeleton_editor.moded, R2dSkeletonEditorCfg, .mode = R2D_SKELETON_EDITOR_SETUP);
    cli_check(!shown_read().bone.offered && !part_found(work, frame, first, &x, &y),
              "the row of an animation shows no properties of a bone");
    (void)pressed(work, frame, R2D_SKELETONVIEW_ROWS + tree_row_found(REDDO2D_TREE_BONE, "turn"));
    (void)editor_stepped(key, "skel/knob.skeleton");
    int every = 1;
    for (unsigned int at = 0u; at < R2D_SKELETONVIEW_BONE_KEYING; at += 1u)
    {
        every = every && part_found(work, frame, first + at, &x, &y);
    }
    const R2dSkeletonBoneShown begun = shown_read().bone;
    cli_check(every && begun.offered, "the row of a bone shows each property of the bone");
    cli_check(
        (begun.on == 0x17u) && (begun.locked == (1u << R2D_SKELETON_BONE_REFLECTION)) && !begun.length_locked &&
            EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = begun.length, .other = "3", .cap = R2D_SKELETON_FIELD_BYTES),
        "a bone shows the defaults of Spine and its length, and Reflection is locked");
    drawn(raster, work, frame, palette);
    cli_check((pressed(work, frame, first + R2D_SKELETON_BONE_REFLECTION) == (int)WORK_TAKEN) &&
                  view_holds(key, "bone root.turn x 2 y 6 length 3\n"),
              "a press on a locked property changes nothing");
    cli_check((pressed(work, frame, first + R2D_SKELETON_BONE_SCALE) == (int)WORK_EDITED) &&
                  view_holds(key, "bone root.turn x 2 y 6 length 3 inherit noScale\n") &&
                  (shown_read().bone.on == 0x15u) && (shown_read().bone.locked == 0u),
              "Scale off keeps the reflection, and opens Reflection");
    cli_check((pressed(work, frame, first + R2D_SKELETON_BONE_REFLECTION) == (int)WORK_EDITED) &&
                  view_holds(key, "bone root.turn x 2 y 6 length 3 inherit noScaleOrReflection\n"),
              "Reflection off gives its own word");
    cli_check((pressed(work, frame, first + R2D_SKELETON_BONE_SCALE) == (int)WORK_EDITED) &&
                  view_holds(key, "bone root.turn x 2 y 6 length 3\n"),
              "a bone that inherits each part has no key");
    // the first bone, the bone of the constraint, and the bone of the row
    rows_picked(work, frame, REDDO2D_TREE_BONE, "turn", "reach");
    (void)editor_stepped(key, "skel/knob.skeleton");
    (void)pressed(work, frame, first + R2D_SKELETON_BONE_NAME);
    cli_check(
        view_holds(key, "bone root.turn x 2 y 6 length 3 name true\nbone root.reach x 8 y 2 length 2 name true\n"),
        "Name goes to each selected bone");
    unsigned int tags = shown_read().tag_count;
    (void)editor_stepped(key, "skel/knob.skeleton");
    tags = shown_read().tag_count;
    cli_check(tags == 2u, "a bone with Name on has its tag while the names of the bones are off");
    arm_undone(work, frame, key);
    cli_check(view_holds(key, "bone root.turn x 2 y 6 length 3\nbone root.reach x 8 y 2 length 2\n"),
              "one undo takes the property back from each bone");
    rows_picked(work, frame, REDDO2D_TREE_BONE, "reach", "turn");
    (void)editor_stepped(key, "skel/knob.skeleton");
    const unsigned int length = first + R2D_SKELETONVIEW_BONE_LENGTH;
    (void)pressed(work, frame, length);
    (void)field_typed(work, frame, "+1.5");
    cli_check((key_typed(work, frame, "Enter") == (int)WORK_EDITED) &&
                  view_holds(key, "bone root.turn x 2 y 6 length 4.5\nbone root.reach x 8 y 2 length 3.5\n"),
              "an amount typed into Length adds to the length of each selected bone");
    (void)pressed(work, frame, length);
    cli_check((key_typed(work, frame, "Up") == (int)WORK_EDITED) &&
                  view_holds(key, "bone root.turn x 2 y 6 length 5.5\nbone root.reach x 8 y 2 length 4.5\n"),
              "the key up adds one to each length");
    (void)key_typed(work, frame, "Escape");
    (void)pressed(work, frame, length);
    (void)field_typed(work, frame, "0");
    (void)key_typed(work, frame, "Enter");
    cli_check(view_holds(key, "bone root.turn x 2 y 6\nbone root.reach x 8 y 2\n"), "a length of 0 has no key");
    (void)pressed(work, frame, R2D_SKELETONVIEW_ROWS + tree_row_found(REDDO2D_TREE_BONE, "reach"));
    (void)editor_stepped(key, "skel/knob.skeleton");
    cli_check((shown_read().bone.locked == 7u) &&
                  (pressed(work, frame, first + R2D_SKELETON_BONE_ROTATION) == (int)WORK_TAKEN) &&
                  view_holds(key, "bone root.reach x 8 y 2\n"),
              "Inherit is locked for a bone of an IK constraint");
    // Select of the root, whose line is from -6 to -2 at the height -6
    (void)pressed(work, frame, R2D_SKELETONVIEW_ROWS + tree_row_found(REDDO2D_TREE_BONE, "root"));
    (void)editor_stepped(key, "skel/knob.skeleton");
    (void)pressed(work, frame, first + R2D_SKELETON_BONE_SELECT);
    cli_check(view_holds(key, "bone root x -6 y -6 length 4 select false\n"), "Select off has its key");
    EMBED_CALL(r2d_skeleton_bones.cleared, R2dSkeletonEditorCfg, .key = NULL);
    (void)arm_pressed(work, frame, -4.0f, -6.0f, 0u);
    EMBED_CALL(window_work.released, WorkCfg, .work = work, .frame = frame);
    cli_check(arm_picks() == 0ULL, "with Select off, a press in the viewport passes over the bone");
    (void)pressed(work, frame, R2D_SKELETONVIEW_ROWS + tree_row_found(REDDO2D_TREE_BONE, "root"));
    (void)editor_stepped(key, "skel/knob.skeleton");
    cli_check(arm_picks() == 1ULL, "with Select off, the tree still selects the bone");
    (void)pressed(work, frame, first + R2D_SKELETON_BONE_SELECT);
    cli_check(view_holds(key, "bone root x -6 y -6 length 4\n"), "Select on takes its key out");
    // the icon, with its pane
    const unsigned int pane = R2D_SKELETONVIEW_BONE_PANE;
    cli_check(!part_found(work, frame, pane + 1u, &x, &y), "no pane shows before its button");
    (void)pressed(work, frame, first + R2D_SKELETONVIEW_BONE_ICON);
    cli_check(part_found(work, frame, pane + 1u, &x, &y) &&
                  part_found(work, frame, pane + R2D_SKELETONVIEW_BONE_ICONS, &x, &y),
              "the button of Icon opens the icons");
    drawn(raster, work, frame, palette);
    cli_check((pressed(work, frame, pane + 2u) == (int)WORK_EDITED) &&
                  view_holds(key, "bone root x -6 y -6 length 4 icon circle\n") &&
                  !part_found(work, frame, pane + 1u, &x, &y),
              "a press on an icon gives it to the bone and closes the pane");
    (void)pressed(work, frame, first + R2D_SKELETONVIEW_BONE_ICON);
    (void)pressed(work, frame, pane + 1u);
    cli_check(view_holds(key, "bone root x -6 y -6 length 4\n"), "the shape of a bone has no key");
    // the color, with its picker
    (void)pressed(work, frame, first + R2D_SKELETONVIEW_BONE_COLOR);
    drawn(raster, work, frame, palette);
    (void)pressed(work, frame, pane + R2D_SKELETONVIEW_BONE_PANE_FIELD);
    (void)field_typed(work, frame, "00f");
    cli_check((key_typed(work, frame, "Enter") == (int)WORK_TAKEN) && view_holds(key, "bone root x -6 y -6 length 4\n"),
              "a color of three digits changes nothing");
    (void)pressed(work, frame, pane + R2D_SKELETONVIEW_BONE_PANE_FIELD);
    (void)field_typed(work, frame, "00ff00");
    cli_check((key_typed(work, frame, "Enter") == (int)WORK_EDITED) &&
                  view_holds(key, "bone root x -6 y -6 length 4 color 00ff00ff\n") &&
                  near(shown_read().picker.hue, 1.0f / 3.0f) && near(shown_read().picker.saturation, 1.0f) &&
                  near(shown_read().picker.value, 1.0f),
              "a typed color goes to the bone, and the picker follows it");
    // the corner at the lower left of the square is black, and the hue of the bar stays
    int left = 0;
    int top = 0;
    (void)part_found(work, frame, pane + R2D_SKELETONVIEW_BONE_PANE_SQUARE, &left, &top);
    (void)EMBED_CALL(window_work.press, WorkCfg, .work = work, .frame = frame,
                     .index = pane + R2D_SKELETONVIEW_BONE_PANE_SQUARE, .x = left, .y = top + 40);
    (void)moved_to(work, frame, left, top + 400, 0u);
    cli_check(view_holds(key, "bone root x -6 y -6 length 4 color 000000ff\n") &&
                  near(shown_read().picker.hue, 1.0f / 3.0f),
              "a drag past the foot of the square stops at black, and the hue stays");
    EMBED_CALL(window_work.released, WorkCfg, .work = work, .frame = frame);
    (void)moved_to(work, frame, left + 40, top, 0u);
    cli_check(view_holds(key, "color 000000ff\n"), "after the release a move changes nothing");
    arm_undone(work, frame, key);
    cli_check(view_holds(key, "bone root x -6 y -6 length 4 color 00ff00ff\n"), "one undo takes the whole drag back");
    // the tree and the looks follow the undo at the next bake
    static const char s_green[] = "skeleton knob\n"
                                  "x -8\n"
                                  "y -8\n"
                                  "size 16 16\n"
                                  "fps 2\n"
                                  "bone root x -6 y -6 length 4 color 00ff00ff\n"
                                  "bone root.turn x 2 y 6\n"
                                  "bone root.reach x 8 y 2\n"
                                  "bone root.goal x 8 y 8\n"
                                  "ik grab target root.goal bones root.reach\n"
                                  "animation wave\n"
                                  "time 0\n"
                                  "root.rotate(deg 0)\n"
                                  "end\n";
    baked("skel/knob.skeleton", s_green, 2ULL);
    (void)editor_stepped(key, "skel/knob.skeleton");
    EMBED_CALL(r2d_skeleton_bones.cleared, R2dSkeletonEditorCfg, .key = NULL);
    (void)pressed(work, frame, R2D_SKELETONVIEW_ROWS + tree_row_found(REDDO2D_TREE_BONE, "turn"));
    (void)editor_stepped(key, "skel/knob.skeleton");
    drawn(raster, work, frame, palette);
    const Rect box = arm_box(frame);
    cli_check(!part_found(work, frame, pane + 1u, &x, &y) &&
                  (pixel_at(raster, arm_pixel(box, -4.0f), arm_row(box, -6.0f)) == 0xff00ff00u),
              "a press off the pane closes it, and the bone draws in its color");
    EMBED_CALL(r2d_skeleton_editor.moded, R2dSkeletonEditorCfg, .mode = R2D_SKELETON_EDITOR_ANIMATE);
    const R2dSkeletonBoneShown animated = shown_read().bone;
    (void)pressed(work, frame, length);
    cli_check(animated.offered && (animated.locked == (1u << R2D_SKELETON_BONE_REFLECTION)) && animated.length_locked &&
                  !shown_read().field_open,
              "animate mode locks Length and keeps Inherit open");
    bone_inherit_checked(work, frame, key);
    bone_separate_checked(work, frame, key);
    EMBED_CALL(r2d_skeleton_editor.moded, R2dSkeletonEditorCfg, .mode = R2D_SKELETON_EDITOR_SETUP);
}

// The color of a `slot` in animate mode: a change that the viewport shows, its key, and Separate of the color and the
// alpha. The `slot` has white as its color at the start
static void slot_color_keys_checked(Raster *raster, Work *work, const WindowFrame *frame, const Palette *palette,
                                    const char *key)
{
    const unsigned int first = R2D_SKELETONVIEW_SLOT_KEYS;
    const unsigned int pane = R2D_SKELETONVIEW_BONE_PANE;
    int x = 0;
    int y = 0;
    const R2dSkeletonSlotShown begun = shown_read().slot;
    cli_check(begun.offered && begun.animates && begun.locked && !begun.separate && (begun.color == 0xffffffffu) &&
                  (begun.states[R2D_SKELETON_SLOT_COLOR] == R2D_SKELETON_EDITOR_KEY_NONE) &&
                  part_found(work, frame, first + R2D_SKELETONVIEW_SLOT_SEPARATE, &x, &y) &&
                  part_found(work, frame, first + R2D_SKELETONVIEW_SLOT_KEYING, &x, &y),
              "animate mode shows Alpha of Separate and one key button, and locks Tint Black and Blending");
    (void)pressed(work, frame, first + R2D_SKELETONVIEW_SLOT_TINT);
    (void)pressed(work, frame, first + R2D_SKELETONVIEW_SLOT_BLEND);
    cli_check(!part_found(work, frame, pane + 1u, &x, &y) && !shown_read().slot.tinted,
              "a press on a locked property of a slot changes nothing");
    (void)pressed(work, frame, first + R2D_SKELETONVIEW_SLOT_COLOR);
    (void)pressed(work, frame, pane + R2D_SKELETONVIEW_BONE_PANE_FIELD);
    (void)field_typed(work, frame, "ff0000");
    cli_check((key_typed(work, frame, "Enter") == (int)WORK_TAKEN) && !view_holds(key, "rgba") &&
                  (shown_read().slot.color == 0xff0000ffu) &&
                  (shown_read().slot.states[R2D_SKELETON_SLOT_COLOR] == R2D_SKELETON_EDITOR_KEY_CHANGED),
              "a typed color is a change that no key holds, and six digits keep the alpha");
    (void)key_typed(work, frame, "Escape");
    (void)editor_stepped(key, "skel/latch.skeleton");
    drawn(raster, work, frame, palette);
    const Rect box = arm_box(frame);
    cli_check(pixel_at(raster, arm_pixel(box, 5.0f), arm_row(box, 5.0f)) == 0xffff0000u,
              "the viewport shows the change");
    cli_check((pressed(work, frame, first + R2D_SKELETONVIEW_SLOT_KEYING) == (int)WORK_EDITED) &&
                  view_holds(key, "root.rotate(deg 0)\nroot.hand.rgba(ff0000ff)\nend\n") &&
                  (shown_read().slot.states[R2D_SKELETON_SLOT_COLOR] == R2D_SKELETON_EDITOR_KEY_KEYED),
              "the key button keys the color with its alpha");
    cli_check((pressed(work, frame, first + R2D_SKELETONVIEW_SLOT_SEPARATE) == (int)WORK_EDITED) &&
                  view_holds(key, "root.hand.rgb(ff0000)\nroot.hand.alpha(1)\nend\n") && shown_read().slot.separate &&
                  part_found(work, frame, first + R2D_SKELETONVIEW_SLOT_KEYING_COLOR, &x, &y) &&
                  part_found(work, frame, first + R2D_SKELETONVIEW_SLOT_OPAQUE, &x, &y),
              "Separate splits the key, and each part has a button of its own");
    // the middle of the bar of the alpha
    (void)pressed(work, frame, first + R2D_SKELETONVIEW_SLOT_OPAQUE);
    drawn(raster, work, frame, palette);
    int left = 0;
    int top = 0;
    (void)part_found(work, frame, pane + R2D_SKELETONVIEW_BONE_PANE_ALPHA, &left, &top);
    (void)EMBED_CALL(window_work.press, WorkCfg, .work = work, .frame = frame,
                     .index = pane + R2D_SKELETONVIEW_BONE_PANE_ALPHA, .x = left, .y = top);
    (void)moved_to(work, frame, left, top + 400, 0u);
    EMBED_CALL(window_work.released, WorkCfg, .work = work, .frame = frame);
    const R2dSkeletonSlotShown faded = shown_read().slot;
    cli_check((faded.color == 0xff000000u) &&
                  (faded.states[R2D_SKELETON_SLOT_ALPHA] == R2D_SKELETON_EDITOR_KEY_CHANGED) &&
                  (faded.states[R2D_SKELETON_SLOT_COLOR] == R2D_SKELETON_EDITOR_KEY_KEYED),
              "a drag to the foot of the bar of the alpha changes the alpha alone");
    (void)key_typed(work, frame, "Escape");
    cli_check(EMBED_CALL(r2d_skeleton_key.changes, R2dSkeletonEditorCfg, .key = NULL) &&
                  view_holds(key, "root.hand.rgb(ff0000)\nroot.hand.alpha(0)\nend\n"),
              "K keys the alpha alone");
    cli_check((pressed(work, frame, first + R2D_SKELETONVIEW_SLOT_SEPARATE) == (int)WORK_EDITED) &&
                  view_holds(key, "root.rotate(deg 0)\nroot.hand.rgba(ff000000)\nend\n") && !shown_read().slot.separate,
              "Separate off joins the two keys");
    // Auto Key keys each move of a drag, and the whole drag is one step of undo
    EMBED_CALL(r2d_skeleton_key.automatic, R2dSkeletonEditorCfg, .key = NULL);
    (void)pressed(work, frame, first + R2D_SKELETONVIEW_SLOT_COLOR);
    (void)part_found(work, frame, pane + R2D_SKELETONVIEW_BONE_PANE_ALPHA, &left, &top);
    (void)EMBED_CALL(window_work.press, WorkCfg, .work = work, .frame = frame,
                     .index = pane + R2D_SKELETONVIEW_BONE_PANE_ALPHA, .x = left, .y = top + 60);
    (void)moved_to(work, frame, left, top + 30, 0u);
    (void)moved_to(work, frame, left, top - 400, 0u);
    EMBED_CALL(window_work.released, WorkCfg, .work = work, .frame = frame);
    EMBED_CALL(r2d_skeleton_key.automatic, R2dSkeletonEditorCfg, .key = NULL);
    (void)key_typed(work, frame, "Escape");
    cli_check(view_holds(key, "root.hand.rgba(ff0000ff)\nend\n"), "Auto Key keys the drag of a color");
    arm_undone(work, frame, key);
    cli_check(view_holds(key, "root.hand.rgba(ff000000)\nend\n") && (shown_read().slot.color == 0xff000000u),
              "one undo takes the whole drag back, and the color follows the text");
}

// The properties of a `slot` in the Inspector, as Spine gives them: Color, Tint Black and Blending. Setup mode writes
// them into the statement of the `slot`
static void slot_keys_checked(Raster *raster, Work *work, const WindowFrame *frame, const Palette *palette)
{
    static const char s_latch[] = "skeleton latch\n"
                                  "x -8\n"
                                  "y -8\n"
                                  "size 16 16\n"
                                  "fps 2\n"
                                  "bone root\n"
                                  "slot root.hand attachment square\n"
                                  "skin default\n"
                                  "attachment root.hand.square region\n"
                                  "rect 3 3 4 4 color ffffffff\n"
                                  "end\n"
                                  "end\n"
                                  "animation wave\n"
                                  "time 0\n"
                                  "root.rotate(deg 0)\n"
                                  "end\n";
    const unsigned int first = R2D_SKELETONVIEW_SLOT_KEYS;
    const unsigned int pane = R2D_SKELETONVIEW_BONE_PANE;
    file_written("skel/latch.skeleton", s_latch);
    char key_text[NAME_MAX_LEN];
    const char *const key = view_opened("skel/latch.skeleton", key_text);
    (void)EMBED_CALL(r2d_skeleton_editor.opened, R2dSkeletonEditorCfg, .key = key);
    baked("skel/latch.skeleton", s_latch, 1ULL);
    (void)editor_stepped(key, "skel/latch.skeleton");
    int x = 0;
    int y = 0;
    (void)pressed(work, frame, R2D_SKELETONVIEW_ROWS + tree_row_found(REDDO2D_TREE_ANIMATION, "wave"));
    EMBED_CALL(r2d_skeleton_editor.moded, R2dSkeletonEditorCfg, .mode = R2D_SKELETON_EDITOR_SETUP);
    cli_check(!shown_read().slot.offered && !part_found(work, frame, first + R2D_SKELETONVIEW_SLOT_COLOR, &x, &y),
              "the row of an animation shows no properties of a slot");
    (void)pressed(work, frame, R2D_SKELETONVIEW_ROWS + tree_row_found(REDDO2D_TREE_SLOT, "hand"));
    (void)editor_stepped(key, "skel/latch.skeleton");
    const R2dSkeletonSlotShown begun = shown_read().slot;
    cli_check(begun.offered && !shown_read().bone.offered && !begun.locked && !begun.tinted &&
                  (begun.color == 0xffffffffu) && (begun.blend == REDDO2D_BLEND_NORMAL) &&
                  part_found(work, frame, first + R2D_SKELETONVIEW_SLOT_COLOR, &x, &y) &&
                  part_found(work, frame, first + R2D_SKELETONVIEW_SLOT_TINT, &x, &y) &&
                  part_found(work, frame, first + R2D_SKELETONVIEW_SLOT_BLEND, &x, &y) &&
                  !part_found(work, frame, first + R2D_SKELETONVIEW_SLOT_KEYING, &x, &y) &&
                  !part_found(work, frame, first + R2D_SKELETONVIEW_SLOT_DARK, &x, &y),
              "the row of a slot shows Color, Tint Black and Blending, with the defaults of Spine");
    drawn(raster, work, frame, palette);
    (void)pressed(work, frame, first + R2D_SKELETONVIEW_SLOT_COLOR);
    drawn(raster, work, frame, palette);
    (void)pressed(work, frame, pane + R2D_SKELETONVIEW_BONE_PANE_FIELD);
    (void)field_typed(work, frame, "00ff0080");
    cli_check((key_typed(work, frame, "Enter") == (int)WORK_EDITED) &&
                  view_holds(key, "slot root.hand attachment square color 00ff0080\n") &&
                  near(shown_read().picker.hue, 1.0f / 3.0f) && near(shown_read().picker.alpha, 128.0f / 255.0f),
              "eight typed digits give the slot its color and its alpha");
    (void)pressed(work, frame, pane + R2D_SKELETONVIEW_BONE_PANE_FIELD);
    (void)field_typed(work, frame, "ffffffff");
    (void)key_typed(work, frame, "Enter");
    cli_check(view_holds(key, "slot root.hand attachment square\n"), "white with a whole alpha has no key");
    // a press off the pane closes it, and goes on to its own part
    cli_check((pressed(work, frame, first + R2D_SKELETONVIEW_SLOT_TINT) == (int)WORK_EDITED) &&
                  view_holds(key, "slot root.hand attachment square dark 000000\n") && shown_read().slot.tinted &&
                  part_found(work, frame, first + R2D_SKELETONVIEW_SLOT_DARK, &x, &y),
              "Tint Black on gives the slot a black dark color and a second button");
    (void)pressed(work, frame, first + R2D_SKELETONVIEW_SLOT_DARK);
    cli_check(!part_found(work, frame, pane + R2D_SKELETONVIEW_BONE_PANE_ALPHA, &x, &y),
              "the picker of the dark color has no alpha");
    (void)pressed(work, frame, pane + R2D_SKELETONVIEW_BONE_PANE_FIELD);
    (void)field_typed(work, frame, "102030");
    cli_check((key_typed(work, frame, "Enter") == (int)WORK_EDITED) &&
                  view_holds(key, "slot root.hand attachment square dark 102030\n"),
              "a typed color goes to the dark color");
    (void)pressed(work, frame, first + R2D_SKELETONVIEW_SLOT_TINT);
    cli_check(view_holds(key, "slot root.hand attachment square\n") && !shown_read().slot.tinted,
              "Tint Black off takes the dark color out");
    (void)pressed(work, frame, first + R2D_SKELETONVIEW_SLOT_BLEND);
    drawn(raster, work, frame, palette);
    cli_check((pressed(work, frame, pane + 1u + REDDO2D_BLEND_SCREEN) == (int)WORK_EDITED) &&
                  view_holds(key, "slot root.hand attachment square blend screen\n") &&
                  (shown_read().slot.blend == REDDO2D_BLEND_SCREEN) && !part_found(work, frame, pane + 1u, &x, &y),
              "Blending opens the blends, and a press gives one to the slot and closes them");
    arm_undone(work, frame, key);
    cli_check(view_holds(key, "slot root.hand attachment square\n"), "one undo takes the blend back");
    EMBED_CALL(r2d_skeleton_editor.moded, R2dSkeletonEditorCfg, .mode = R2D_SKELETON_EDITOR_ANIMATE);
    (void)editor_stepped(key, "skel/latch.skeleton");
    slot_color_keys_checked(raster, work, frame, palette, key);
    EMBED_CALL(r2d_skeleton_editor.moded, R2dSkeletonEditorCfg, .mode = R2D_SKELETON_EDITOR_SETUP);
    cli_check((shown_read().slot.color == 0xffffffffu) && !shown_read().slot.animates,
              "setup mode shows the color of the setup pose");
    EMBED_CALL(r2d_skeleton_editor.closed, R2dSkeletonEditorCfg, .key = key);
}

// the names of the `count` rows under Draw Order, from the front, as `names` with a blank after each
static int drawn_named(unsigned int count, const char *names)
{
    const R2dSkeletonEditorShown shown = shown_read();
    const unsigned int group = tree_row_found(REDDO2D_TREE_GROUP, "Draw Order");
    char text[CHECK_COPY];
    VerbaLinea line = mmgr_line_over(text, sizeof(text));
    int drawn = (group + count) < shown.rows;
    for (unsigned int at = 0u; drawn && (at < count); at += 1u)
    {
        drawn = shown.tree[group + 1u + at].kind == REDDO2D_TREE_DRAWN;
        mmgr_line_put(&line, shown.tree[group + 1u + at].name);
        mmgr_line_ch(&line, ' ');
    }
    (void)mmgr_line_finish(&line);
    return drawn && EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = text, .other = names, .cap = CHECK_COPY);
}

// a drag of the row of the `slot` `name` under Draw Order to the edge `edge` of the row of `over`, 0 for its top
static void drawn_dragged(Work *work, const WindowFrame *frame, const char *name, const char *over, int edge)
{
    int x = 0;
    int y = 0;
    int height = 0;
    const unsigned int to = R2D_SKELETONVIEW_ROWS + tree_row_found(REDDO2D_TREE_DRAWN, over);
    (void)part_found(work, frame, to, &x, &y);
    int part_x = x;
    int part_y = y;
    (void)part_found(work, frame, R2D_SKELETONVIEW_ROWS + tree_row_found(REDDO2D_TREE_DRAWN, name), &part_x, &part_y);
    // the row over a row starts one height before it. The drag begins after its delay
    const unsigned int group = R2D_SKELETONVIEW_ROWS + tree_row_found(REDDO2D_TREE_GROUP, "Draw Order");
    int first_x = 0;
    int first_y = 0;
    (void)part_found(work, frame, group, &first_x, &first_y);
    (void)part_found(work, frame, group + 1u, &x, &height);
    height -= first_y;
    (void)EMBED_CALL(window_work.press, WorkCfg, .work = work, .frame = frame,
                     .index = R2D_SKELETONVIEW_ROWS + tree_row_found(REDDO2D_TREE_DRAWN, name), .x = part_x,
                     .y = part_y + 2);
    platform_paused(DRAG_WAIT_MS);
    (void)moved_to(work, frame, part_x, y + (edge * height) + 2, 0u);
    EMBED_CALL(window_work.released, WorkCfg, .work = work, .frame = frame);
}

// Draw Order of the tree. The `slot` in front stands first. A drag puts a `slot` between two others, and + and - move
// the `slot` of the selection. Setup mode writes the order of the `slot` statements. Animate mode has a change that no
// key holds, and a key button
static void draw_order_checked(Raster *raster, Work *work, const WindowFrame *frame, const Palette *palette)
{
    static const char s_stack[] = "skeleton stack\n"
                                  "x -8\n"
                                  "y -8\n"
                                  "size 16 16\n"
                                  "fps 2\n"
                                  "bone root\n"
                                  "slot root.red attachment card\n"
                                  "slot root.lime attachment card\n"
                                  "slot root.blue attachment card\n"
                                  "skin default\n"
                                  "attachment root.red.card region\n"
                                  "rect 2 2 4 4 color ff0000ff\n"
                                  "end\n"
                                  "attachment root.lime.card region\n"
                                  "rect 2 2 4 4 color 00ff00ff\n"
                                  "end\n"
                                  "attachment root.blue.card region\n"
                                  "rect 2 2 4 4 color 0000ffff\n"
                                  "end\n"
                                  "end\n"
                                  "animation wave\n"
                                  "time 0\n"
                                  "root.rotate(deg 0)\n"
                                  "end\n";
    file_written("skel/stack.skeleton", s_stack);
    char key_text[NAME_MAX_LEN];
    const char *const key = view_opened("skel/stack.skeleton", key_text);
    (void)EMBED_CALL(r2d_skeleton_editor.opened, R2dSkeletonEditorCfg, .key = key);
    baked("skel/stack.skeleton", s_stack, 1ULL);
    (void)editor_stepped(key, "skel/stack.skeleton");
    (void)pressed(work, frame, R2D_SKELETONVIEW_ROWS + tree_row_found(REDDO2D_TREE_ANIMATION, "wave"));
    EMBED_CALL(r2d_skeleton_editor.moded, R2dSkeletonEditorCfg, .mode = R2D_SKELETON_EDITOR_SETUP);
    cli_check(drawn_named(3u, "blue lime red "), "Draw Order lists each slot, that in front first");
    cli_check(
        (pressed(work, frame, R2D_SKELETONVIEW_ROWS + tree_row_found(REDDO2D_TREE_DRAWN, "red")) == (int)WORK_CURSOR) &&
            (shown_read().properties == R2D_SKELETON_PROPERTIES_SLOT) && shown_read().slot.offered &&
            (shown_read().picked_row == tree_row_found(REDDO2D_TREE_DRAWN, "red")),
        "a press on a slot of Draw Order picks it there, with its properties");
    drawn_dragged(work, frame, "red", "blue", 0);
    cli_check(
        view_holds(key, "slot root.lime attachment card\nslot root.blue attachment card\nslot root.red attachment "
                        "card\n") &&
            drawn_named(3u, "red blue lime ") && (shown_read().picked_row == tree_row_found(REDDO2D_TREE_DRAWN, "red")),
        "a drag to the top puts the slot in front, and the pick stays on it");
    arm_undone(work, frame, key);
    cli_check(view_holds(key, "slot root.red attachment card\nslot root.lime attachment card\n") &&
                  drawn_named(3u, "blue lime red ") &&
                  (shown_read().picked_row == tree_row_found(REDDO2D_TREE_DRAWN, "red")),
              "one undo takes the order back, with the pick");
    cli_check((key_typed(work, frame, "=") == (int)WORK_EDITED) && drawn_named(3u, "blue red lime ") &&
                  (key_typed(work, frame, "Shift+=") == (int)WORK_EDITED) && drawn_named(3u, "red blue lime ") &&
                  (key_typed(work, frame, "=") == (int)WORK_TAKEN),
              "+ moves the slot one place to the front, and with Shift by five, up to the front");
    cli_check((key_typed(work, frame, "Shift+-") == (int)WORK_EDITED) && drawn_named(3u, "blue lime red ") &&
                  view_holds(key, "slot root.red attachment card\nslot root.lime attachment card\n"),
              "- moves it to the back");
    (void)pressed(work, frame, R2D_SKELETONVIEW_ROWS + tree_row_found(REDDO2D_TREE_ATTACHMENT, "card"));
    cli_check((key_typed(work, frame, "=") == (int)WORK_EDITED) && drawn_named(3u, "blue red lime ") &&
                  (key_typed(work, frame, "-") == (int)WORK_EDITED) && drawn_named(3u, "blue lime red "),
              "the keys move the slot of a selected attachment");
    // a dot of Draw Order is that of the `slot` in the hierarchy
    (void)pressed(work, frame, R2D_SKELETONVIEW_ROW_CLIPS + tree_row_found(REDDO2D_TREE_DRAWN, "lime"));
    cli_check((shown_read().tree[tree_row_found(REDDO2D_TREE_SLOT, "lime")].viewport == R2D_SKELETON_TREE_DOT_OFF) &&
                  (shown_read().tree[tree_row_found(REDDO2D_TREE_DRAWN, "lime")].viewport == R2D_SKELETON_TREE_DOT_OFF),
              "the visibility dot of a slot is the same in Draw Order and in the hierarchy");
    (void)pressed(work, frame, R2D_SKELETONVIEW_ROW_CLIPS + tree_row_found(REDDO2D_TREE_SLOT, "lime"));

    EMBED_CALL(r2d_skeleton_editor.moded, R2dSkeletonEditorCfg, .mode = R2D_SKELETON_EDITOR_ANIMATE);
    (void)editor_stepped(key, "skel/stack.skeleton");
    const unsigned int button = R2D_SKELETONVIEW_ROW_BUTTONS + tree_row_found(REDDO2D_TREE_GROUP, "Draw Order");
    const unsigned int group = tree_row_found(REDDO2D_TREE_GROUP, "Draw Order");
    (void)pressed(work, frame, R2D_SKELETONVIEW_ROWS + group);
    cli_check((shown_read().picked_row == group) && (shown_read().properties != R2D_SKELETON_PROPERTIES_SKINS),
              "a press on Draw Order selects it");
    cli_check(shown_read().tree[group].key_state == R2D_SKELETON_EDITOR_KEY_NONE,
              "animate mode shows a key button next to Draw Order");
    drawn_dragged(work, frame, "red", "lime", 0);
    (void)editor_stepped(key, "skel/stack.skeleton");
    drawn(raster, work, frame, palette);
    const Rect box = arm_box(frame);
    cli_check(!view_holds(key, "draworder") && drawn_named(3u, "blue red lime ") &&
                  (shown_read().tree[group].key_state == R2D_SKELETON_EDITOR_KEY_CHANGED) &&
                  (pixel_at(raster, arm_pixel(box, 4.0f), arm_row(box, 4.0f)) == 0xff0000ffu),
              "a drag in animate mode is a change that no key holds");
    drawn_dragged(work, frame, "blue", "lime", 1);
    (void)editor_stepped(key, "skel/stack.skeleton");
    drawn(raster, work, frame, palette);
    cli_check(drawn_named(3u, "red lime blue ") &&
                  (pixel_at(raster, arm_pixel(box, 4.0f), arm_row(box, 4.0f)) == 0xffff0000u),
              "the viewport shows the new order");
    cli_check((pressed(work, frame, button) == (int)WORK_EDITED) &&
                  view_holds(key, "root.rotate(deg 0)\nroot.lime.draworder(0)\nroot.blue.draworder(-2)\nend\n") &&
                  (shown_read().tree[group].key_state == R2D_SKELETON_EDITOR_KEY_KEYED) &&
                  drawn_named(3u, "red lime blue "),
              "the key button keys the order, with a statement for each slot that moves");
    cli_check((shown_read().sheet_rows == 3u) && (shown_read().sheet[2].expands == 0u) &&
                  (shown_read().sheet[2].keys == 2u) &&
                  EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = shown_read().sheet[2].name, .other = "Draw Order",
                             .cap = REDDO2D_CHAIN_BYTES),
              "the Dopesheet has the bone of the slot, and then one row for the draw order, with no arrow");
    (void)EMBED_CALL(r2d_skeleton_sheet.keyed, R2dSkeletonEditorCfg, .at = shown_read().sheet[2].first);
    const R2dSkeletonEditorShown chosen = shown_read();
    cli_check((chosen.keys[chosen.sheet[2].first].selected != 0u) &&
                  (chosen.keys[chosen.sheet[2].first + 1u].selected != 0u) && (chosen.sheet[0].keys == 3u),
              "a press on a key of the draw order selects each of its statements");
    cli_check(EMBED_CALL(r2d_skeleton_sheet.deleted, R2dSkeletonEditorCfg, .at = chosen.sheet[2].first) &&
                  view_holds(key, "time 0\nroot.rotate(deg 0)\nend\n"),
              "a double press deletes the whole key of the draw order");
    arm_undone(work, frame, key);
    cli_check(view_holds(key, "root.lime.draworder(0)\nroot.blue.draworder(-2)\nend\n"), "one undo takes it back");
    EMBED_CALL(r2d_skeleton_editor.moded, R2dSkeletonEditorCfg, .mode = R2D_SKELETON_EDITOR_SETUP);
    cli_check(drawn_named(3u, "blue lime red "), "setup mode shows the order of the setup pose");
    (void)pressed(work, frame, R2D_SKELETONVIEW_ROWS + tree_row_found(REDDO2D_TREE_DRAWN, "red"));
    cli_check((key_typed(work, frame, "=") == (int)WORK_EDITED) &&
                  view_holds(key, "slot root.lime attachment card\nslot root.red attachment card\n") &&
                  !view_holds(key, "root.lime.draworder(0)\nroot.blue.draworder(-2)\n"),
              "a new order of the setup pose gives the key new moves");
    EMBED_CALL(r2d_skeleton_editor.moded, R2dSkeletonEditorCfg, .mode = R2D_SKELETON_EDITOR_ANIMATE);
    (void)editor_stepped(key, "skel/stack.skeleton");
    cli_check(drawn_named(3u, "red lime blue "), "the key keeps its order across a new order of the setup pose");
    EMBED_CALL(r2d_skeleton_editor.moded, R2dSkeletonEditorCfg, .mode = R2D_SKELETON_EDITOR_SETUP);
    EMBED_CALL(r2d_skeleton_editor.closed, R2dSkeletonEditorCfg, .key = key);
}

// the text `text` typed into the field `field` of the event on show in place of its text, and put with Enter. The
// answer is that of Enter
static int event_typed(Work *work, const WindowFrame *frame, unsigned int field, const char *text)
{
    (void)pressed(work, frame, R2D_SKELETONVIEW_EVENT + field);
    EMBED_CALL(window_work.released, WorkCfg, .work = work, .frame = frame);
    (void)field_typed(work, frame, text);
    return key_typed(work, frame, "Enter");
}

// 1 where the field `field` of the event on show has the text `text`
static int event_shows(unsigned int field, const char *text)
{
    const R2dSkeletonEditorShown shown = shown_read();
    return shown.event.offered &&
           EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = shown.event.texts[field], .other = text, .cap = CHECK_COPY);
}

// The events of the tree. New Event puts a statement and picks it. Setup mode writes each field into the statement, and
// a default has no key there. Animate mode keys the values with the button of the event, K or Auto Key. A playback
// shows the name of the event for a moment, and its dot hides it
static void events_checked(Raster *raster, Work *work, const WindowFrame *frame, const Palette *palette)
{
    static const char s_bell[] = "skeleton bell\n"
                                 "x -8\n"
                                 "y -8\n"
                                 "size 16 16\n"
                                 "fps 2\n"
                                 "bone root\n"
                                 "event ring int 4\n"
                                 "animation toll\n"
                                 "time 0\n"
                                 "root.rotate(deg 0)\n"
                                 "time 1\n"
                                 "root.rotate(deg 90)\n"
                                 "end\n";
    file_written("skel/bell.skeleton", s_bell);
    char key_text[NAME_MAX_LEN];
    const char *const key = view_opened("skel/bell.skeleton", key_text);
    (void)EMBED_CALL(r2d_skeleton_editor.opened, R2dSkeletonEditorCfg, .key = key);
    baked("skel/bell.skeleton", s_bell, 1ULL);
    (void)editor_stepped(key, "skel/bell.skeleton");
    (void)pressed(work, frame, R2D_SKELETONVIEW_ROWS + tree_row_found(REDDO2D_TREE_ANIMATION, "toll"));
    EMBED_CALL(r2d_skeleton_editor.moded, R2dSkeletonEditorCfg, .mode = R2D_SKELETON_EDITOR_SETUP);
    (void)pressed(work, frame, R2D_SKELETONVIEW_ROWS + tree_row_found(REDDO2D_TREE_GROUP, "Events"));
    cli_check((shown_read().properties == R2D_SKELETON_PROPERTIES_EVENTS) &&
                  (pressed(work, frame, R2D_SKELETONVIEW_PROPERTIES) == (int)WORK_EDITED) &&
                  view_holds(key, "event ring int 4\nevent event\nanimation toll\n") &&
                  (shown_read().picked_row == tree_row_found(REDDO2D_TREE_EVENT, "event")) &&
                  event_shows(R2D_SKELETON_EVENT_INTEGER, "0") && !shown_read().event.audible,
              "New Event puts an event after the last one, and its properties show");
    arm_undone(work, frame, key);
    cli_check(!view_holds(key, "event event\n"), "one undo takes the event back");

    (void)pressed(work, frame, R2D_SKELETONVIEW_ROWS + tree_row_found(REDDO2D_TREE_EVENT, "ring"));
    cli_check(event_shows(R2D_SKELETON_EVENT_INTEGER, "4") && event_shows(R2D_SKELETON_EVENT_FLOAT, "0") &&
                  event_shows(R2D_SKELETON_EVENT_STRING, ""),
              "a press on an event shows its integer, its float and its string");
    cli_check((event_typed(work, frame, R2D_SKELETON_EVENT_STRING, "big bell") == (int)WORK_EDITED) &&
                  view_holds(key, "event ring int 4 string \"big bell\"\n") &&
                  event_shows(R2D_SKELETON_EVENT_STRING, "big bell"),
              "a string goes into the statement in quotes");
    cli_check((event_typed(work, frame, R2D_SKELETON_EVENT_INTEGER, "0") == (int)WORK_EDITED) &&
                  view_holds(key, "event ring string \"big bell\"\n"),
              "an integer at its default has no key");
    cli_check((event_typed(work, frame, R2D_SKELETON_EVENT_INTEGER, "16777217") == (int)WORK_EDITED) &&
                  view_holds(key, "event ring string \"big bell\" int 16777217\n"),
              "an integer past the whole numbers of a float keeps each digit");
    cli_check((event_typed(work, frame, R2D_SKELETON_EVENT_AUDIO, "bells/low") == (int)WORK_EDITED) &&
                  view_holds(key, "audio \"bells/low\"\n") && shown_read().event.audible &&
                  event_shows(R2D_SKELETON_EVENT_VOLUME, "1") && event_shows(R2D_SKELETON_EVENT_BALANCE, "0"),
              "an audio path gives the event a volume and a balance");
    cli_check((event_typed(work, frame, R2D_SKELETON_EVENT_VOLUME, "7") != (int)WORK_EDITED) &&
                  event_shows(R2D_SKELETON_EVENT_VOLUME, "1"),
              "a volume is 1 at most");
    (void)pressed(work, frame, R2D_SKELETONVIEW_EVENT + R2D_SKELETON_EVENT_STRING);
    EMBED_CALL(window_work.released, WorkCfg, .work = work, .frame = frame);
    (void)field_typed(work, frame, "a\xc3\xa9");
    (void)key_typed(work, frame, "Backspace");
    cli_check(shown_read().field_length == 1u, "Backspace erases a whole character");
    (void)field_typed(work, frame, "\"");
    cli_check(shown_read().field_length == 1u, "a string takes no quote");
    (void)key_typed(work, frame, "Escape");
    drawn(raster, work, frame, palette);

    EMBED_CALL(r2d_skeleton_editor.moded, R2dSkeletonEditorCfg, .mode = R2D_SKELETON_EDITOR_ANIMATE);
    (void)editor_stepped(key, "skel/bell.skeleton");
    const unsigned int row = tree_row_found(REDDO2D_TREE_EVENT, "ring");
    cli_check((shown_read().tree[row].key_state == R2D_SKELETON_EDITOR_KEY_NONE) &&
                  (shown_read().tree[row].viewport == R2D_SKELETON_TREE_DOT_ON),
              "animate mode shows a key button and a visibility dot next to the event");
    cli_check((event_typed(work, frame, R2D_SKELETON_EVENT_FLOAT, "2.5") != (int)WORK_EDITED) &&
                  event_shows(R2D_SKELETON_EVENT_FLOAT, "2.5") &&
                  (shown_read().tree[row].key_state == R2D_SKELETON_EDITOR_KEY_CHANGED),
              "a float in animate mode is a change that no key holds");
    cli_check((pressed(work, frame, R2D_SKELETONVIEW_ROW_BUTTONS + row) == (int)WORK_EDITED) &&
                  view_holds(key, "root.rotate(deg 0)\nevent ring int 16777217 float 2.5 string \"big bell\" volume 1 "
                                  "balance 0\ntime 1\n") &&
                  (shown_read().tree[row].key_state == R2D_SKELETON_EDITOR_KEY_KEYED),
              "the key button keys each value of the event");
    cli_check((shown_read().sheet_rows == 2u) && (shown_read().sheet[1].expands == 0u) &&
                  (shown_read().sheet[1].keys == 1u),
              "the Dopesheet has one row for the event, with no arrow");
    EMBED_CALL(r2d_skeleton_editor.moded, R2dSkeletonEditorCfg, .mode = R2D_SKELETON_EDITOR_SETUP);
    cli_check(event_shows(R2D_SKELETON_EVENT_FLOAT, "0"), "setup mode shows the defaults");
    EMBED_CALL(r2d_skeleton_editor.moded, R2dSkeletonEditorCfg, .mode = R2D_SKELETON_EDITOR_ANIMATE);
    cli_check(event_shows(R2D_SKELETON_EVENT_FLOAT, "2.5"), "animate mode shows the values of the key");
    (void)EMBED_CALL(r2d_skeleton_sheet.framed, R2dSkeletonEditorCfg, .at = 1u);
    cli_check(event_shows(R2D_SKELETON_EVENT_FLOAT, "0"), "a frame with no key shows the defaults");
    (void)event_typed(work, frame, R2D_SKELETON_EVENT_INTEGER, "3");
    cli_check((k_typed(work, frame) == (int)WORK_EDITED) &&
                  view_holds(key, "time 0.5\nevent ring int 3 float 0 string \"big bell\" volume 1 balance 0\n"),
              "K keys the change of an event");
    arm_undone(work, frame, key);

    // a playback from the first frame meets the key there
    (void)EMBED_CALL(r2d_skeleton_editor.played, R2dSkeletonEditorCfg, .control = R2D_SKELETON_EDITOR_FIRST,
                     .now_ms = 1000ULL);
    (void)EMBED_CALL(r2d_skeleton_editor.played, R2dSkeletonEditorCfg, .control = R2D_SKELETON_EDITOR_PLAY,
                     .now_ms = 1000ULL);
    unsigned int named = 0u;
    for (unsigned int at = 0u; at < R2D_SKELETON_EVENT_NAMES; at += 1u)
    {
        named += (unsigned int)EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = shown_read().event.names[at],
                                          .other = "ring", .cap = REDDO2D_CHAIN_BYTES);
    }
    drawn(raster, work, frame, palette);
    cli_check(named == 1u, "a playback shows the name of the event that it meets");
    (void)EMBED_CALL(r2d_skeleton_editor.played, R2dSkeletonEditorCfg, .control = R2D_SKELETON_EDITOR_FIRST,
                     .now_ms = 1100ULL);
    cli_check(EMBED_CALL(r2d_skeleton_editor.deadline_ms, R2dSkeletonEditorCfg, .key = key) == 1600ULL,
              "the editor steps again as the name ends");
    (void)EMBED_CALL(r2d_skeleton_editor.step, R2dSkeletonEditorCfg, .key = key, .now_ms = 1600ULL);
    unsigned int left = 0u;
    for (unsigned int at = 0u; at < R2D_SKELETON_EVENT_NAMES; at += 1u)
    {
        left += (unsigned int)(shown_read().event.names[at][0] != '\0');
    }
    cli_check(left == 0u, "the name goes after a moment");
    (void)pressed(work, frame, R2D_SKELETONVIEW_ROW_CLIPS + tree_row_found(REDDO2D_TREE_EVENT, "ring"));
    (void)EMBED_CALL(r2d_skeleton_editor.played, R2dSkeletonEditorCfg, .control = R2D_SKELETON_EDITOR_PLAY,
                     .now_ms = 2000ULL);
    for (unsigned int at = 0u; at < R2D_SKELETON_EVENT_NAMES; at += 1u)
    {
        left += (unsigned int)(shown_read().event.names[at][0] != '\0');
    }
    cli_check((left == 0u) &&
                  (shown_read().tree[tree_row_found(REDDO2D_TREE_EVENT, "ring")].viewport == R2D_SKELETON_TREE_DOT_OFF),
              "an event with its dot off shows no name");
    (void)EMBED_CALL(r2d_skeleton_editor.played, R2dSkeletonEditorCfg, .control = R2D_SKELETON_EDITOR_FIRST,
                     .now_ms = 2000ULL);
    EMBED_CALL(r2d_skeleton_editor.moded, R2dSkeletonEditorCfg, .mode = R2D_SKELETON_EDITOR_SETUP);
    EMBED_CALL(r2d_skeleton_editor.closed, R2dSkeletonEditorCfg, .key = key);
}

// the row of the properties of the constraint on show whose label is `label`, or the count of the rows
static unsigned int constraint_row(const char *label)
{
    const R2dSkeletonEditorShown shown = shown_read();
    unsigned int found = shown.constraint.rows;
    for (unsigned int at = 0u; (found == shown.constraint.rows) && (at < shown.constraint.rows); at += 1u)
    {
        found = EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = shown.constraint.row[at].label, .other = label,
                           .cap = REDDO2D_CHAIN_BYTES)
                    ? at
                    : found;
    }
    return found;
}

// 1 where the row with the label `label` shows the text `text`
static int constraint_shows(const char *label, const char *text)
{
    const R2dSkeletonEditorShown shown = shown_read();
    const unsigned int at = constraint_row(label);
    return (at < shown.constraint.rows) && EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = shown.constraint.row[at].text,
                                                      .other = text, .cap = REDDO2D_CHAIN_BYTES);
}

// a press on the part `part` of the row with the label `label`
static int constraint_pressed(Work *work, const WindowFrame *frame, const char *label, unsigned int part)
{
    const int answer = pressed(
        work, frame, R2D_SKELETONVIEW_CONSTRAINT + (constraint_row(label) * R2D_SKELETONVIEW_CONSTRAINT_PARTS) + part);
    EMBED_CALL(window_work.released, WorkCfg, .work = work, .frame = frame);
    return answer;
}

// the text `text` typed into the field of the row with the label `label`, and put
static int constraint_typed(Work *work, const WindowFrame *frame, const char *label, const char *text)
{
    (void)constraint_pressed(work, frame, label, 0u);
    (void)field_typed(work, frame, text);
    return key_typed(work, frame, "Enter");
}

// the place down of the bone `bone` on show
static float bone_down(unsigned int bone)
{
    return shown_read().bones[bone].y0;
}

// the steps of the view `key` at its deadlines, up to `most` of them or until it has none. 1 where it has none
static int steps_ended(const char *key, unsigned int most)
{
    unsigned long long due = EMBED_CALL(r2d_skeleton_editor.deadline_ms, R2dSkeletonEditorCfg, .key = key);
    for (unsigned int at = 0u; (at < most) && (due != 0ULL); at += 1u)
    {
        (void)stepped_at(key, due);
        due = EMBED_CALL(r2d_skeleton_editor.deadline_ms, R2dSkeletonEditorCfg, .key = key);
    }
    return due == 0ULL;
}

// Simulate and Deterministic of a physics constraint, as Spine gives them. A bone falls in the viewport until the
// physics is still. Reset lets it fall again. Deterministic shows the physics of a play from the frame 0
static void simulate_checked(Raster *raster, Work *work, const WindowFrame *frame, const Palette *palette)
{
    static const char s_swing[] = "skeleton swing\n"
                                  "x -8\n"
                                  "y -8\n"
                                  "size 48 64\n"
                                  "fps 10\n"
                                  "bone root\n"
                                  "bone root.arm length 20\n"
                                  "physics sway bone root.arm y 1 gravity 10 damping 0.8\n"
                                  "animation fall\n"
                                  "time 0\n"
                                  "root.translate(px 0 0)\n"
                                  "time 1\n"
                                  "root.translate(px 0 0)\n"
                                  "end\n";
    file_written("skel/swing.skeleton", s_swing);
    char key_text[NAME_MAX_LEN];
    const char *const key = view_opened("skel/swing.skeleton", key_text);
    (void)EMBED_CALL(r2d_skeleton_editor.opened, R2dSkeletonEditorCfg, .key = key);
    baked("skel/swing.skeleton", s_swing, 1ULL);
    (void)editor_stepped(key, "skel/swing.skeleton");
    (void)pressed(work, frame, R2D_SKELETONVIEW_ROWS + tree_row_found(REDDO2D_TREE_CONSTRAINT, "sway"));
    drawn(raster, work, frame, palette);
    cli_check((shown_read().constraint.row[constraint_row("Simulate")].lit == 1u) &&
                  (shown_read().constraint.row[constraint_row("Deterministic")].lit == 0u),
              "a physics constraint has Simulate on and Deterministic off");
    const float rest = bone_down(0u);
    cli_check(steps_ended(key, 4000u) && ((bone_down(1u) - rest) > 9.9f) && ((bone_down(1u) - rest) < 10.1f),
              "the bone falls in setup mode until the physics is still");
    cli_check((constraint_pressed(work, frame, "Reset", 0u) == (int)WORK_TAKEN) && (bone_down(1u) == rest) &&
                  steps_ended(key, 4000u) && ((bone_down(1u) - rest) > 9.9f),
              "Reset brings the bone to rest, and it falls again");
    (void)constraint_pressed(work, frame, "Simulate", 0u);
    cli_check((bone_down(1u) == rest) && steps_ended(key, 1u), "setup mode with no Simulate shows no physics");

    (void)pressed(work, frame, R2D_SKELETONVIEW_ROWS + tree_row_found(REDDO2D_TREE_ANIMATION, "fall"));
    float places[2][10];
    for (unsigned int stepped = 0u; stepped < 2u; stepped += 1u)
    {
        // the first way takes the frames of the bake, and the second one the poses of the text
        for (unsigned int at = 0u; at < 10u; at += 1u)
        {
            EMBED_CALL(r2d_skeleton_sheet.framed, R2dSkeletonEditorCfg, .at = stepped ? (9u - at) : at);
            places[stepped][stepped ? (9u - at) : at] = bone_down(1u);
        }
        EMBED_CALL(r2d_skeleton_playback.checked, R2dSkeletonEditorCfg, .at = R2D_SKELETON_PLAYBACK_STEPPED);
    }
    int same = 1;
    for (unsigned int at = 0u; at < 10u; at += 1u)
    {
        const float off = places[0][at] - places[1][at];
        same = same && (off < 0.001f) && (off > -0.001f);
    }
    cli_check(same && (places[0][9] > (rest + 5.0f)), "each frame has one physics from the frame 0, in each order");
    (void)pressed(work, frame, R2D_SKELETONVIEW_ROWS + tree_row_found(REDDO2D_TREE_CONSTRAINT, "sway"));
    drawn(raster, work, frame, palette);
    (void)constraint_pressed(work, frame, "Simulate", 0u);
    EMBED_CALL(r2d_skeleton_editor.moded, R2dSkeletonEditorCfg, .mode = R2D_SKELETON_EDITOR_SETUP);
    EMBED_CALL(r2d_skeleton_editor.closed, R2dSkeletonEditorCfg, .key = key);
    view_ended(key);
}

// the word `word` of the Inspector for the selection, as its part of the view
static unsigned int folder_word(unsigned int word)
{
    return R2D_SKELETONVIEW_PROPERTIES + word;
}

// 1 where the row of the kind `kind` with the name `name` has the depth `depth`
static int folder_deep(unsigned int kind, const char *name, unsigned int depth)
{
    const unsigned int row = tree_row_found(kind, name);
    return (row < shown_read().rows) && (shown_read().tree[row].depth == depth);
}

// a press of the middle button on the folder `name` of the tree, with `clicks` presses in a row, and its release
static unsigned int folder_gathered(Work *work, const WindowFrame *frame, const char *name, unsigned int clicks)
{
    const unsigned int index = R2D_SKELETONVIEW_ROWS + tree_row_found(REDDO2D_TREE_FOLDER, name);
    int x = 0;
    int y = 0;
    const int found = part_found(work, frame, index, &x, &y);
    const unsigned int answer = found ? EMBED_CALL(window_work.middle_press, WorkCfg, .work = work, .frame = frame,
                                                   .index = index, .x = x, .y = y, .clicks = clicks)
                                      : WORK_NOTHING;
    EMBED_CALL(window_work.released, WorkCfg, .work = work, .frame = frame);
    return answer;
}

// 1 where the selection has the event `name`
static int event_taken(const char *name)
{
    return shown_read().tree[tree_row_found(REDDO2D_TREE_EVENT, name)].taken != 0u;
}

// The middle button on a folder, and Reset of the order of the constraints in one
static void drawer_checked(Raster *raster, Work *work, const WindowFrame *frame, const Palette *palette)
{
    static const char s_drawer[] = "skeleton drawer\n"
                                   "x -8\n"
                                   "y -8\n"
                                   "size 32 32\n"
                                   "fps 10\n"
                                   "bone root\n"
                                   "bone root.arm length 8\n"
                                   "bone root.aim\n"
                                   "event step\n"
                                   "event attacks/hit\n"
                                   "event attacks/heavy/slam\n"
                                   "event attacks/swing\n"
                                   "ik legs/reach bones root.arm target root.aim order 0\n"
                                   "ik near bones root.arm target root.aim order 1\n"
                                   "transform legs/lead bones root.aim target root order 2\n";
    file_written("skel/drawer.skeleton", s_drawer);
    char key_text[NAME_MAX_LEN];
    const char *const key = view_opened("skel/drawer.skeleton", key_text);
    (void)EMBED_CALL(r2d_skeleton_editor.opened, R2dSkeletonEditorCfg, .key = key);
    baked("skel/drawer.skeleton", s_drawer, 1ULL);
    (void)editor_stepped(key, "skel/drawer.skeleton");
    EMBED_CALL(r2d_skeleton_editor.moded, R2dSkeletonEditorCfg, .mode = R2D_SKELETON_EDITOR_SETUP);
    drawn(raster, work, frame, palette);
    (void)loom_pressed(work, frame, REDDO2D_TREE_EVENT, "step", 1u);
    cli_check((folder_gathered(work, frame, "attacks", 1u) == WORK_CURSOR) && event_taken("attacks/hit") &&
                  event_taken("attacks/swing") && !event_taken("attacks/heavy/slam") && !event_taken("step"),
              "a press of the middle button on a folder selects the records in it");
    cli_check((folder_gathered(work, frame, "attacks", 2u) == WORK_CURSOR) && event_taken("attacks/hit") &&
                  event_taken("attacks/swing") && event_taken("attacks/heavy/slam"),
              "a double press selects the records of its folders too");
    (void)loom_pressed(work, frame, REDDO2D_TREE_FOLDER, "legs", 1u);
    cli_check((pressed(work, frame, R2D_SKELETONVIEW_PROPERTIES) == (int)WORK_EDITED) &&
                  view_holds(key, "ik legs/reach bones root.arm target root.aim order 2\n") &&
                  view_holds(key, "ik near bones root.arm target root.aim order 1\n") &&
                  view_holds(key, "transform legs/lead bones root.aim target root order 0\n"),
              "Reset of a folder of constraints changes the order in the folder");
    cli_check((shown_read().picked_row < shown_read().rows) &&
                  (shown_read().tree[shown_read().picked_row].kind == REDDO2D_TREE_FOLDER),
              "and the folder stays the pick");
    arm_undone(work, frame, key);
    EMBED_CALL(r2d_skeleton_editor.closed, R2dSkeletonEditorCfg, .key = key);
    view_ended(key);
}

// The folders of the tree, as Spine has them. New Folder, Rename, Duplicate and Delete each change the names of the
// records in the folder. A drag puts a record into another folder, and a new record goes into the picked one
static void folders_checked(Raster *raster, Work *work, const WindowFrame *frame, const Palette *palette)
{
    static const char s_cupboard[] = "skeleton cupboard\n"
                                     "x -8\n"
                                     "y -8\n"
                                     "size 32 32\n"
                                     "fps 10\n"
                                     "bone root\n"
                                     "bone root.arm length 8\n"
                                     "bone root.aim\n"
                                     "skin default\n"
                                     "end\n"
                                     "skin hair/red\n"
                                     "end\n"
                                     "event step\n"
                                     "event attacks/hit\n"
                                     "ik near bones root.arm target root.aim order 0\n"
                                     "ik legs/far bones root.arm target root.aim order 1\n"
                                     "ik last bones root.arm target root.aim order 2\n"
                                     "animation emotes/wave\n"
                                     "time 0\n"
                                     "root.rotate(deg 0)\n"
                                     "event attacks/hit\n"
                                     "time 1\n"
                                     "root.rotate(deg 10)\n"
                                     "end\n"
                                     "animation run\n"
                                     "time 0\n"
                                     "root.rotate(deg 0)\n"
                                     "end\n";
    file_written("skel/cupboard.skeleton", s_cupboard);
    char key_text[NAME_MAX_LEN];
    const char *const key = view_opened("skel/cupboard.skeleton", key_text);
    (void)EMBED_CALL(r2d_skeleton_editor.opened, R2dSkeletonEditorCfg, .key = key);
    baked("skel/cupboard.skeleton", s_cupboard, 1ULL);
    (void)editor_stepped(key, "skel/cupboard.skeleton");
    drawn(raster, work, frame, palette);
    const unsigned int wave = tree_row_found(REDDO2D_TREE_ANIMATION, "emotes/wave");
    cli_check(folder_deep(REDDO2D_TREE_FOLDER, "attacks", 1u) && folder_deep(REDDO2D_TREE_EVENT, "attacks/hit", 2u) &&
                  folder_deep(REDDO2D_TREE_FOLDER, "legs", 1u) && (shown_read().tree[wave].hidden == 7u) &&
                  (shown_read().tree[wave].elided == 0u),
              "each folder has a row, and its records show their own names");

    (void)loom_pressed(work, frame, REDDO2D_TREE_ANIMATION, "run", 1u);
    (void)loom_pressed(work, frame, REDDO2D_TREE_ANIMATION, "emotes/wave", 1u);
    cli_check(EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = shown_read().span->name, .other = "emotes/wave",
                         .cap = REDDO2D_CHAIN_BYTES),
              "a press on an animation in a folder plays that animation");
    EMBED_CALL(r2d_skeleton_editor.moded, R2dSkeletonEditorCfg, .mode = R2D_SKELETON_EDITOR_SETUP);

    (void)loom_pressed(work, frame, REDDO2D_TREE_EVENT, "step", 1u);
    cli_check((shown_read().folder_offered == 1u) && (pressed(work, frame, folder_word(0u)) == (int)WORK_EDITED) &&
                  view_holds(key, "event folder/step\n") &&
                  (shown_read().picked_row == tree_row_found(REDDO2D_TREE_FOLDER, "folder")) &&
                  loom_asks(R2D_SKELETON_TREE_RENAME, "folder"),
              "New Folder puts the event into a new folder, and asks for its name");
    (void)field_typed(work, frame, "foot/left");
    cli_check((key_typed(work, frame, "Enter") == (int)WORK_EDITED) && loom_closed() &&
                  view_holds(key, "event foot/left/step\n") && folder_deep(REDDO2D_TREE_FOLDER, "foot/left", 2u) &&
                  (shown_read().picked_row == tree_row_found(REDDO2D_TREE_FOLDER, "foot/left")),
              "a name with a slash makes the folders, and the folder stays the pick");
    cli_check((pressed(work, frame, folder_word(0u)) == (int)WORK_EDITED) && view_holds(key, "event foot/left/event\n"),
              "New Event of a folder puts the event into the folder");
    arm_undone(work, frame, key);
    cli_check(!view_holds(key, "event event\n") && !view_holds(key, "left/event"), "one undo takes back the new event");

    (void)loom_pressed(work, frame, REDDO2D_TREE_FOLDER, "attacks", 1u);
    cli_check((key_typed(work, frame, "Mod+D") == (int)WORK_EDITED) && view_holds(key, "event attacks2/hit\n") &&
                  (shown_read().picked_row == tree_row_found(REDDO2D_TREE_FOLDER, "attacks2")),
              "Duplicate of a folder copies its records under their names, and picks the new folder");
    arm_undone(work, frame, key);
    (void)loom_pressed(work, frame, REDDO2D_TREE_FOLDER, "attacks", 1u);
    (void)key_typed(work, frame, "F2");
    (void)field_typed(work, frame, "moves");
    cli_check((key_typed(work, frame, "Enter") == (int)WORK_EDITED) &&
                  view_holds(key, "root.rotate(deg 0)\nevent moves/hit\n"),
              "Rename of a folder takes the keys of its events along");
    (void)key_typed(work, frame, "Delete");
    (void)pressed(work, frame, R2D_SKELETONVIEW_TREE_EDIT + R2D_SKELETONVIEW_TREE_EDIT_OK);
    cli_check(!view_holds(key, "moves/hit"), "Delete of a folder deletes its records");
    arm_undone(work, frame, key);

    (void)loom_pressed(work, frame, REDDO2D_TREE_FOLDER, "hair", 1u);
    cli_check((key_typed(work, frame, "Mod+D") == (int)WORK_EDITED) && view_holds(key, "skin hair2/red\n") &&
                  view_holds(key, "skin hair/red\n") && !view_holds(key, "skin hair/red2\n"),
              "a folder of skins takes its copy too");
    arm_undone(work, frame, key);
    cli_check(!view_holds(key, "hair2") && !view_holds(key, "red2"), "one undo takes back the copy of the skins");

    EMBED_CALL(r2d_skeleton_panes.turned, R2dSkeletonEditorCfg, .at = R2D_SKELETON_PANE_SKINS);
    drawn(raster, work, frame, palette);
    const unsigned int skins = R2D_SKELETON_LIST_SKINS;
    cli_check((shown_read().lists.count[skins] == 3u) && list_holds(skins, 1u, "hair") &&
                  list_holds(skins, 2u, "hair/red"),
              "the Skins view shows the folders of the skins");
    (void)list_pressed(work, frame, R2D_SKELETONVIEW_SKINS + R2D_SKELETONVIEW_LIST_PIN + 1u, 1u);
    cli_check(list_holds(R2D_SKELETON_LIST_PINS, 0u, "hair/red") && (shown_read().lists.pinned == 6u),
              "the pin of a folder pins its skins");
    (void)list_pressed(work, frame, R2D_SKELETONVIEW_SKINS + R2D_SKELETONVIEW_LIST_PIN + 1u, 1u);
    cli_check(shown_read().lists.count[R2D_SKELETON_LIST_PINS] == 0u, "and a second press takes the pins off");
    (void)right_pressed(work, frame, R2D_SKELETONVIEW_SKINS + R2D_SKELETONVIEW_LIST_NAME + 1u);
    cli_check((shown_read().lists.count[skins] == 2u) &&
                  (shown_read().tree[tree_row_found(REDDO2D_TREE_FOLDER, "hair")].closed == 1u),
              "a right press collapses the folder in the view and in the tree");
    (void)right_pressed(work, frame, R2D_SKELETONVIEW_SKINS + R2D_SKELETONVIEW_LIST_NAME + 1u);
    (void)list_pressed(work, frame, R2D_SKELETONVIEW_SKINS + R2D_SKELETONVIEW_LIST_NAME + 1u, 2u);
    cli_check(loom_asks(R2D_SKELETON_TREE_RENAME, "hair"), "a double press on a folder opens Rename");
    (void)key_typed(work, frame, "Escape");
    EMBED_CALL(r2d_skeleton_panes.turned, R2dSkeletonEditorCfg, .at = R2D_SKELETON_PANE_SKINS);

    drawn(raster, work, frame, palette);
    file_dropped(work, frame, tree_row_found(REDDO2D_TREE_ANIMATION, "run"),
                 tree_row_found(REDDO2D_TREE_FOLDER, "emotes"));
    cli_check(view_holds(key, "animation emotes/run\n"), "an animation drops on a folder and goes into it");
    drawn(raster, work, frame, palette);
    file_dropped(work, frame, tree_row_found(REDDO2D_TREE_ANIMATION, "emotes/wave"),
                 tree_row_found(REDDO2D_TREE_GROUP, "Animations"));
    cli_check(view_holds(key, "animation wave\n"), "a drop on the group takes the animation out of its folder");
    arm_undone(work, frame, key);
    arm_undone(work, frame, key);

    EMBED_CALL(r2d_skeleton_editor.moded, R2dSkeletonEditorCfg, .mode = R2D_SKELETON_EDITOR_SETUP);
    drawn(raster, work, frame, palette);
    file_dropped(work, frame, tree_row_found(REDDO2D_TREE_FOLDER, "legs"),
                 tree_row_found(REDDO2D_TREE_SKIN, "hair/red"));
    cli_check(view_holds(key, "skin hair/red ik legs/far\n") &&
                  view_holds(key, "ik legs/far bones root.arm target root.aim order 1 skin true\n"),
              "a folder of constraints drops on a skin, and the skin takes its constraints");
    arm_undone(work, frame, key);
    cli_check(view_holds(key, "skin hair/red\n") && !view_holds(key, "skin true"), "one undo takes it back");
    drawn(raster, work, frame, palette);
    file_dropped(work, frame, tree_row_found(REDDO2D_TREE_SKIN, "hair/red"), tree_row_found(REDDO2D_TREE_BONE, "arm"));
    cli_check(view_holds(key, "skin hair/red bones root.arm\n") &&
                  view_holds(key, "bone root.arm length 8 skin true\n"),
              "a skin drops on a bone, and takes the bone");
    arm_undone(work, frame, key);
    drawn(raster, work, frame, palette);
    file_dropped(work, frame, tree_row_found(REDDO2D_TREE_BONE, "aim"), tree_row_found(REDDO2D_TREE_SKIN, "hair/red"));
    cli_check(view_holds(key, "skin hair/red bones root.aim\n"), "a bone drops on a skin");
    arm_undone(work, frame, key);
    drawn(raster, work, frame, palette);
    file_dropped(work, frame, tree_row_found(REDDO2D_TREE_BONE, "aim"), tree_row_found(REDDO2D_TREE_SKIN, "default"));
    cli_check(!view_holds(key, "skin true"), "the skin `default` takes no bone");

    EMBED_CALL(r2d_skeleton_editor.moded, R2dSkeletonEditorCfg, .mode = R2D_SKELETON_EDITOR_SETUP);
    (void)loom_pressed(work, frame, REDDO2D_TREE_CONSTRAINT, "last", 1u);
    cli_check(EMBED_CALL(r2d_skeleton_constraint.ordered, R2dSkeletonEditorCfg, .key = key,
                         .at = tree_row_found(REDDO2D_TREE_CONSTRAINT, "last"),
                         .to = tree_row_found(REDDO2D_TREE_CONSTRAINT, "legs/far"), .part = 2u) &&
                  view_holds(key, "ik legs/last bones root.arm target root.aim order 1\n") &&
                  view_holds(key, "ik legs/far bones root.arm target root.aim order 2\n"),
              "a constraint put into a gap of a folder goes into the folder");
    Position cursor = {0ULL, 0ULL};
    cli_check(EMBED_CALL(view_cursor_table.cursor, ViewCursorCfg, .key = key, .cursor = &cursor) &&
                  ((cursor.line + 1ULL) ==
                   (unsigned long long)shown_read().tree[tree_row_found(REDDO2D_TREE_CONSTRAINT, "legs/last")].line),
              "the cursor of the text stays on the constraint");
    arm_undone(work, frame, key);
    cli_check(view_holds(key, "ik last bones root.arm target root.aim order 2\n"),
              "one undo takes back the order and the folder");
    drawn(raster, work, frame, palette);
    EMBED_CALL(r2d_skeleton_editor.closed, R2dSkeletonEditorCfg, .key = key);
    view_ended(key);
}

// the row `at` of Draw Order, 0 for the group
static const R2dSkeletonTreeRow *wardrobe_row(unsigned int at)
{
    return &shown_read().tree[tree_row_found(REDDO2D_TREE_GROUP, "Draw Order") + at];
}

// 1 where the row `at` of Draw Order has the kind `kind` and the name `name`
static int wardrobe_shows(unsigned int at, unsigned int kind, const char *name)
{
    const R2dSkeletonTreeRow *const row = wardrobe_row(at);
    return (row->kind == kind) &&
           EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = row->name, .other = name, .cap = REDDO2D_CHAIN_BYTES);
}

// The folders of the slots under Draw Order, as Spine has them. New Folder and a drag give a `slot` its folder, and a
// folder moves in the order with each `slot` in it. A key of the draw order can part a folder in animate mode
static void wardrobe_checked(Raster *raster, Work *work, const WindowFrame *frame, const Palette *palette)
{
    static const char s_wardrobe[] = "skeleton wardrobe\n"
                                     "x -8\n"
                                     "y -8\n"
                                     "size 32 32\n"
                                     "fps 10\n"
                                     "bone root\n"
                                     "slot root.back\n"
                                     "slot root.hair/one\n"
                                     "slot root.hair/two\n"
                                     "slot root.face\n"
                                     "animation swap\n"
                                     "time 0\n"
                                     "root.back.draworder(1)\n"
                                     "time 1\n"
                                     "root.back.draworder(0)\n"
                                     "end\n";
    file_written("skel/wardrobe.skeleton", s_wardrobe);
    char key_text[NAME_MAX_LEN];
    const char *const key = view_opened("skel/wardrobe.skeleton", key_text);
    (void)EMBED_CALL(r2d_skeleton_editor.opened, R2dSkeletonEditorCfg, .key = key);
    baked("skel/wardrobe.skeleton", s_wardrobe, 1ULL);
    (void)editor_stepped(key, "skel/wardrobe.skeleton");
    drawn(raster, work, frame, palette);
    cli_check(wardrobe_shows(1u, REDDO2D_TREE_DRAWN, "face") && wardrobe_shows(2u, REDDO2D_TREE_FOLDER, "hair") &&
                  wardrobe_shows(3u, REDDO2D_TREE_DRAWN, "hair/two") && (wardrobe_row(3u)->hidden == 5u) &&
                  wardrobe_shows(4u, REDDO2D_TREE_DRAWN, "hair/one") && (wardrobe_row(4u)->depth == 2u) &&
                  wardrobe_shows(5u, REDDO2D_TREE_DRAWN, "back"),
              "the slots of a folder stand under it, that in front first");

    const unsigned int group = tree_row_found(REDDO2D_TREE_GROUP, "Draw Order");
    (void)key_pressed(work, frame, R2D_SKELETONVIEW_ROWS + group + 2u, 0, 0, 0u, 1u);
    EMBED_CALL(window_work.released, WorkCfg, .work = work, .frame = frame);
    cli_check((key_typed(work, frame, "+") == (int)WORK_EDITED) &&
                  view_holds(key, "slot root.back\nslot root.face\nslot root.hair/one\nslot root.hair/two\n") &&
                  wardrobe_shows(1u, REDDO2D_TREE_FOLDER, "hair") && (shown_read().picked_row == (group + 1u)),
              "the key + moves the folder over the next slot, and the folder stays the pick");
    arm_undone(work, frame, key);

    (void)key_pressed(work, frame, R2D_SKELETONVIEW_ROWS + group + 1u, 0, 0, 0u, 1u);
    EMBED_CALL(window_work.released, WorkCfg, .work = work, .frame = frame);
    cli_check(EMBED_CALL(r2d_skeleton_draw_order.placed, R2dSkeletonEditorCfg, .key = key, .at = group + 1u,
                         .to = group + 4u, .part = 2u) &&
                  view_holds(key, "slot root.back\nslot root.hair/one\nslot root.hair/face\nslot root.hair/two\n") &&
                  wardrobe_shows(3u, REDDO2D_TREE_DRAWN, "hair/face"),
              "a slot in a gap of the folder goes into the folder");
    arm_undone(work, frame, key);
    cli_check(view_holds(key, "slot root.hair/two\nslot root.face\n"), "one undo takes back the order and the folder");
    cli_check(EMBED_CALL(r2d_skeleton_draw_order.placed, R2dSkeletonEditorCfg, .key = key, .at = group + 2u,
                         .to = group + 6u, .part = 1u) &&
                  view_holds(key, "slot root.hair/one\nslot root.hair/two\nslot root.back\nslot root.face\n") &&
                  wardrobe_shows(3u, REDDO2D_TREE_FOLDER, "hair"),
              "a folder goes to the back with its slots in their order");
    arm_undone(work, frame, key);
    cli_check(!EMBED_CALL(r2d_skeleton_draw_order.placed, R2dSkeletonEditorCfg, .key = key, .at = group + 2u,
                          .to = group + 4u, .part = 1u),
              "a folder takes no place between its own slots");

    (void)loom_pressed(work, frame, REDDO2D_TREE_SLOT, "back", 1u);
    cli_check((EMBED_CALL(r2d_skeleton_tree.foldered, R2dSkeletonEditorCfg, .key = key) != 0) &&
                  view_holds(key, "slot root.folder/back\n") && view_holds(key, "root.folder/back.draworder(1)\n") &&
                  loom_asks(R2D_SKELETON_TREE_RENAME, "folder"),
              "New Folder takes a slot, and its keys follow");
    (void)key_typed(work, frame, "Escape");
    arm_undone(work, frame, key);

    const unsigned int one = tree_row_found(REDDO2D_TREE_SLOT, "hair/one");
    cli_check((shown_read().tree[one].hidden == 5u) && (shown_read().tree[one].pathed == 0u),
              "a slot under its bone shows its own name");
    EMBED_CALL(r2d_skeleton_sheet.setting_turned, R2dSkeletonEditorCfg, .at = R2D_SKELETON_SETTING_SLOT_PATHS);
    cli_check(shown_read().tree[one].pathed == 1u, "Show slot paths shows the folder with the name");
    drawn(raster, work, frame, palette);
    EMBED_CALL(r2d_skeleton_sheet.setting_turned, R2dSkeletonEditorCfg, .at = R2D_SKELETON_SETTING_SLOT_FOLDERS);
    const R2dSkeletonTreeRow *const under = &shown_read().tree[tree_row_found(REDDO2D_TREE_SLOT, "hair/one")];
    cli_check((under->depth == 2u) && (under->pathed == 0u) && (under[-1].kind == REDDO2D_TREE_FOLDER) &&
                  (under[-1].records == REDDO2D_TREE_SLOT),
              "Show slot folders under bones puts the slots of the bone into their folder");
    (void)key_pressed(work, frame, R2D_SKELETONVIEW_ROWS + tree_row_found(REDDO2D_TREE_FOLDER, "hair"), 0, 0, 0u, 1u);
    EMBED_CALL(window_work.released, WorkCfg, .work = work, .frame = frame);
    cli_check((key_typed(work, frame, "+") == (int)WORK_EDITED) &&
                  view_holds(key, "slot root.back\nslot root.face\nslot root.hair/one\n"),
              "the folder under a bone moves in the draw order too");
    arm_undone(work, frame, key);
    (void)key_typed(work, frame, "F2");
    (void)field_typed(work, frame, "wig");
    cli_check((key_typed(work, frame, "Enter") == (int)WORK_EDITED) &&
                  view_holds(key, "slot root.wig/one\nslot root.wig/two\n") &&
                  (shown_read().tree[shown_read().picked_row].records == REDDO2D_TREE_SLOT),
              "Rename of the folder under a bone gives each of its slots the new path");
    arm_undone(work, frame, key);
    EMBED_CALL(r2d_skeleton_sheet.setting_turned, R2dSkeletonEditorCfg, .at = R2D_SKELETON_SETTING_SLOT_FOLDERS);
    EMBED_CALL(r2d_skeleton_sheet.setting_turned, R2dSkeletonEditorCfg, .at = R2D_SKELETON_SETTING_SLOT_PATHS);

    (void)loom_pressed(work, frame, REDDO2D_TREE_ANIMATION, "swap", 1u);
    cli_check(wardrobe_shows(2u, REDDO2D_TREE_FOLDER, "hair") && wardrobe_shows(3u, REDDO2D_TREE_DRAWN, "hair/two") &&
                  wardrobe_shows(4u, REDDO2D_TREE_DRAWN, "back") && wardrobe_shows(5u, REDDO2D_TREE_FOLDER, "hair") &&
                  wardrobe_shows(6u, REDDO2D_TREE_DRAWN, "hair/one"),
              "a key of the draw order parts the folder");
    EMBED_CALL(r2d_skeleton_editor.moded, R2dSkeletonEditorCfg, .mode = R2D_SKELETON_EDITOR_SETUP);
    cli_check(wardrobe_shows(5u, REDDO2D_TREE_DRAWN, "back"), "setup mode shows the setup order again");
    EMBED_CALL(r2d_skeleton_editor.closed, R2dSkeletonEditorCfg, .key = key);
    view_ended(key);
}

// The properties of a constraint of each kind, as Spine gives them. Setup mode writes them into the statement. Animate
// mode holds a value with a timeline as a change, and a key button and K key it
static void constraints_checked(Raster *raster, Work *work, const WindowFrame *frame, const Palette *palette)
{
    static const char s_winch[] =
        "skeleton winch\n"
        "x -8\n"
        "y -8\n"
        "size 48 32\n"
        "fps 2\n"
        "bone root\n"
        "bone root.arm length 10\n"
        "bone root.arm.hand x 10 length 8\n"
        "bone root.goal x 12 y 6\n"
        "bone root.tail x 4 length 6\n"
        "bone root.hook x 2 length 6\n"
        "slot root.line attachment line\n"
        "ik reach bones root.arm root.arm.hand target root.goal\n"
        "transform copy bones root.tail target root.goal mixRotate 0 mixX 0 mixScaleX 0 mixShearY 0\n"
        "path follow bones root.hook target root.line\n"
        "physics sway bone root.hook\n"
        "skin default\n"
        "attachment root.line.line path\n"
        "vertices 0 0 0 0 0 10 0 20 0 30 0 30\n"
        "end\n"
        "end\n"
        "animation pull\n"
        "time 0\n"
        "root.arm.rotate(deg 0)\n"
        "time 1\n"
        "root.arm.rotate(deg 90)\n"
        "end\n";
    file_written("skel/winch.skeleton", s_winch);
    char key_text[NAME_MAX_LEN];
    const char *const key = view_opened("skel/winch.skeleton", key_text);
    (void)EMBED_CALL(r2d_skeleton_editor.opened, R2dSkeletonEditorCfg, .key = key);
    baked("skel/winch.skeleton", s_winch, 1ULL);
    (void)editor_stepped(key, "skel/winch.skeleton");
    (void)pressed(work, frame, R2D_SKELETONVIEW_ROWS + tree_row_found(REDDO2D_TREE_ANIMATION, "pull"));
    EMBED_CALL(r2d_skeleton_editor.moded, R2dSkeletonEditorCfg, .mode = R2D_SKELETON_EDITOR_SETUP);

    (void)pressed(work, frame, R2D_SKELETONVIEW_ROWS + tree_row_found(REDDO2D_TREE_CONSTRAINT, "reach"));
    drawn(raster, work, frame, palette);
    cli_check(constraint_shows("Parent", "arm") && constraint_shows("Child", "hand") &&
                  constraint_shows("Target", "goal") && constraint_shows("Softness", "0") &&
                  constraint_shows("Mix", "100") && (constraint_row("Compress") == shown_read().constraint.rows) &&
                  (shown_read().constraint.row[constraint_row("Positive")].lit == 1u),
              "an ik of two bones shows its bones, its target, Positive, Softness and Mix, and no Compress");
    cli_check((constraint_typed(work, frame, "Mix", "50") == (int)WORK_EDITED) &&
                  view_holds(key, "target root.goal mix 0.5\n") && constraint_shows("Mix", "50"),
              "a mix on show is 100 times the mix of the statement");
    cli_check((constraint_typed(work, frame, "Mix", "900") == (int)WORK_EDITED) &&
                  view_holds(key, "ik reach bones root.arm root.arm.hand target root.goal\n") &&
                  constraint_shows("Mix", "100"),
              "a mix is 100 at most, and at its default it has no key");
    cli_check((constraint_pressed(work, frame, "Positive", 0u) == (int)WORK_EDITED) &&
                  view_holds(key, "target root.goal bendPositive false\n") &&
                  (shown_read().constraint.row[constraint_row("Positive")].lit == 0u),
              "Positive turns the bend of the ik");
    arm_undone(work, frame, key);
    (void)constraint_pressed(work, frame, "Target", 0u);
    Position cursor = {0ULL, 0ULL};
    (void)EMBED_CALL(view_cursor_table.cursor, ViewCursorCfg, .key = key, .cursor = &cursor);
    cli_check((shown_read().constraint.rows == 0u) && shown_read().bone.offered && (cursor.line == 8ULL),
              "a press on the name of the target selects that bone");

    (void)pressed(work, frame, R2D_SKELETONVIEW_ROWS + tree_row_found(REDDO2D_TREE_CONSTRAINT, "copy"));
    drawn(raster, work, frame, palette);
    cli_check((constraint_pressed(work, frame, "Match", 0u) == (int)WORK_EDITED) &&
                  view_holds(key, "mixShearY 0 x -8 y -6\n") && constraint_shows("Translate X", "-8"),
              "Match sets the offsets to the place of the first bone from the target");
    arm_undone(work, frame, key);
    cli_check(view_holds(key, "mixScaleX 0 mixShearY 0\n"), "one undo takes the offsets of Match back");
    (void)constraint_pressed(work, frame, "Link sliders", 0u);
    cli_check((constraint_typed(work, frame, "Rotate Mix", "40") == (int)WORK_EDITED) &&
                  view_holds(key, "mixRotate 0.4 mixX 0.4 mixScaleX 0.4 mixShearY 0.4 mixY 0.4 mixScaleY 0.4\n"),
              "Link sliders moves each mix with one of them");
    arm_undone(work, frame, key);
    (void)constraint_pressed(work, frame, "Link sliders", 0u);
    cli_check((constraint_typed(work, frame, "Translate X Mix", "20") == (int)WORK_EDITED) &&
                  view_holds(key, "mixRotate 0 mixX 0.2 mixScaleX 0 mixShearY 0 mixY 0\n"),
              "a mix of x alone leaves the mix of y as it is");
    arm_undone(work, frame, key);

    (void)pressed(work, frame, R2D_SKELETONVIEW_ROWS + tree_row_found(REDDO2D_TREE_CONSTRAINT, "follow"));
    drawn(raster, work, frame, palette);
    const unsigned int modes = R2D_SKELETONVIEW_CONSTRAINT +
                               ((constraint_row("Spacing") + 1u) * R2D_SKELETONVIEW_CONSTRAINT_PARTS) +
                               R2D_SKELETONVIEW_CONSTRAINT_CHOICE;
    cli_check(constraint_shows("Bones", "hook") && constraint_shows("Target", "line") &&
                  (pressed(work, frame, modes + 2u) == (int)WORK_EDITED) &&
                  view_holds(key, "target root.line spacingMode percent\n"),
              "a press on Percent sets the mode of the spacing");
    cli_check((constraint_typed(work, frame, "Position", "50") == (int)WORK_EDITED) &&
                  view_holds(key, "spacingMode percent position 0.5\n") && constraint_shows("Position", "50"),
              "a position in percent is a share of the path in the statement");

    (void)pressed(work, frame, R2D_SKELETONVIEW_ROWS + tree_row_found(REDDO2D_TREE_CONSTRAINT, "sway"));
    drawn(raster, work, frame, palette);
    cli_check(
        (constraint_typed(work, frame, "Gravity", "4") == (int)WORK_EDITED) &&
            (constraint_pressed(work, frame, "Gravity", R2D_SKELETONVIEW_CONSTRAINT_GLOBAL) == (int)WORK_EDITED) &&
            view_holds(key, "physics sway bone root.hook gravity 4 gravityGlobal true\n") &&
            (shown_read().constraint.row[constraint_row("Gravity")].global == 2u),
        "a physics constraint takes its gravity, and Global of it");
    cli_check(constraint_pressed(work, frame, "Gravity", R2D_SKELETONVIEW_CONSTRAINT_KEYING) != (int)WORK_EDITED,
              "setup mode has no key button");

    EMBED_CALL(r2d_skeleton_editor.moded, R2dSkeletonEditorCfg, .mode = R2D_SKELETON_EDITOR_ANIMATE);
    (void)editor_stepped(key, "skel/winch.skeleton");
    drawn(raster, work, frame, palette);
    cli_check((constraint_pressed(work, frame, "Reset", R2D_SKELETONVIEW_CONSTRAINT_KEYING) == (int)WORK_EDITED) &&
                  view_holds(key, "root.arm.rotate(deg 0)\nsway.reset()\ntime 1\n") &&
                  (shown_read().constraint.row[constraint_row("Reset")].state == R2D_SKELETON_EDITOR_KEY_KEYED),
              "the key button of Reset puts a reset key");
    arm_undone(work, frame, key);
    (void)pressed(work, frame, R2D_SKELETONVIEW_ROWS + tree_row_found(REDDO2D_TREE_CONSTRAINT, "reach"));
    (void)editor_stepped(key, "skel/winch.skeleton");
    cli_check((shown_read().constraint.row[constraint_row("Mix")].state == R2D_SKELETON_EDITOR_KEY_NONE) &&
                  shown_read().constraint.row[constraint_row("Uniform")].locked,
              "animate mode has a key button for the mix, and Uniform takes no change");
    cli_check((constraint_typed(work, frame, "Mix", "25") != (int)WORK_EDITED) && constraint_shows("Mix", "25") &&
                  (shown_read().constraint.row[constraint_row("Mix")].state == R2D_SKELETON_EDITOR_KEY_CHANGED),
              "a mix in animate mode is a change that no key holds");
    cli_check((constraint_pressed(work, frame, "Mix", R2D_SKELETONVIEW_CONSTRAINT_KEYING) == (int)WORK_EDITED) &&
                  view_holds(key, "root.arm.rotate(deg 0)\nreach.mix(0.25 0 true false false)\ntime 1\n") &&
                  (shown_read().constraint.row[constraint_row("Mix")].state == R2D_SKELETON_EDITOR_KEY_KEYED),
              "the key button keys each value of the mix of an ik");
    (void)pressed(work, frame, R2D_SKELETONVIEW_MARKS + 1u);
    cli_check((shown_read().sheet_rows >= 3u) &&
                  EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = shown_read().sheet[shown_read().sheet_rows - 1u].name,
                             .other = "IK: reach", .cap = REDDO2D_CHAIN_BYTES),
              "the Dopesheet has a row for the constraint under its bone");
    EMBED_CALL(r2d_skeleton_editor.moded, R2dSkeletonEditorCfg, .mode = R2D_SKELETON_EDITOR_SETUP);
    cli_check(constraint_shows("Mix", "100"), "setup mode shows the mix of the statement");
    EMBED_CALL(r2d_skeleton_editor.moded, R2dSkeletonEditorCfg, .mode = R2D_SKELETON_EDITOR_ANIMATE);
    cli_check(constraint_shows("Mix", "25"), "animate mode shows the mix of the key");
    (void)EMBED_CALL(r2d_skeleton_sheet.framed, R2dSkeletonEditorCfg, .at = 1u);
    (void)constraint_typed(work, frame, "Mix", "75");
    cli_check((k_typed(work, frame) == (int)WORK_EDITED) &&
                  view_holds(key, "time 0.5\nreach.mix(0.75 0 true false false)\n"),
              "K keys the change of a constraint");
    (void)EMBED_CALL(r2d_skeleton_sheet.framed, R2dSkeletonEditorCfg, .at = 0u);
    (void)constraint_typed(work, frame, "Mix", "60");
    (void)EMBED_CALL(r2d_skeleton_sheet.framed, R2dSkeletonEditorCfg, .at = 1u);
    (void)EMBED_CALL(r2d_skeleton_sheet.framed, R2dSkeletonEditorCfg, .at = 0u);
    cli_check(constraint_shows("Mix", "25"), "a change of the frame on show loses a change that no key holds");
    drawn(raster, work, frame, palette);
    EMBED_CALL(r2d_skeleton_editor.moded, R2dSkeletonEditorCfg, .mode = R2D_SKELETON_EDITOR_SETUP);
    EMBED_CALL(r2d_skeleton_editor.closed, R2dSkeletonEditorCfg, .key = key);
}

// the bones of the rows `first` and `second` selected with presses in the tree, `second` empty for the first alone
static void bones_selected(Work *work, const WindowFrame *frame, const char *first, const char *second)
{
    (void)pressed(work, frame, R2D_SKELETONVIEW_ROWS + tree_row_found(REDDO2D_TREE_BONE, first));
    EMBED_CALL(window_work.released, WorkCfg, .work = work, .frame = frame);
    if (second[0] != '\0')
    {
        row_added(work, frame, tree_row_found(REDDO2D_TREE_BONE, second));
        EMBED_CALL(window_work.released, WorkCfg, .work = work, .frame = frame);
    }
}

// a press on the row of the kind `kind` with the name `name` in the tree
static int row_pressed(Work *work, const WindowFrame *frame, unsigned int kind, const char *name)
{
    const int answer = pressed(work, frame, R2D_SKELETONVIEW_ROWS + tree_row_found(kind, name));
    EMBED_CALL(window_work.released, WorkCfg, .work = work, .frame = frame);
    return answer;
}

// New of each kind of constraint and the pencils of its names, as Spine gives them. New waits for a press on the target
// in the tree or in the viewport. A press in empty space, and one on a constrained bone of an ik, makes the target
static void choose_checked(Raster *raster, Work *work, const WindowFrame *frame, const Palette *palette)
{
    static const char s_hoist[] = "skeleton hoist\n"
                                  "x -8\n"
                                  "y -8\n"
                                  "size 16 16\n"
                                  "bone root\n"
                                  "bone root.arm length 4\n"
                                  "bone root.arm.hand x 4 length 2\n"
                                  "bone root.goal y 6 length 1\n"
                                  "slot root.line attachment line\n"
                                  "skin default\n"
                                  "attachment root.line.line path\n"
                                  "vertices 7 -7 7 -7 7 -4 7 0 7 4 7 4\n"
                                  "end\n"
                                  "end\n";
    file_written("skel/hoist.skeleton", s_hoist);
    char key_text[NAME_MAX_LEN];
    const char *const key = view_opened("skel/hoist.skeleton", key_text);
    (void)EMBED_CALL(r2d_skeleton_editor.opened, R2dSkeletonEditorCfg, .key = key);
    baked("skel/hoist.skeleton", s_hoist, 1ULL);
    (void)editor_stepped(key, "skel/hoist.skeleton");
    EMBED_CALL(r2d_skeleton_editor.moded, R2dSkeletonEditorCfg, .mode = R2D_SKELETON_EDITOR_SETUP);

    bones_selected(work, frame, "arm", "hand");
    drawn(raster, work, frame, palette);
    cli_check(shown_read().constraint_kinds == ((1u << REDDO2D_CONSTRAINT_IK) | (1u << REDDO2D_CONSTRAINT_TRANSFORM) |
                                                (1u << REDDO2D_CONSTRAINT_PATH) | (1u << REDDO2D_CONSTRAINT_PHYSICS)),
              "two bones have New for each kind");
    cli_check((pressed(work, frame, R2D_SKELETONVIEW_CHOOSE + REDDO2D_CONSTRAINT_PHYSICS) == (int)WORK_EDITED) &&
                  view_holds(key, "physics physics bone root.arm\nphysics ") &&
                  view_holds(key, " bone root.arm.hand\n"),
              "New Physics Constraint gives each bone a constraint of its own, a parent first");
    arm_undone(work, frame, key);
    cli_check(!view_holds(key, "\nphysics "), "one undo takes both back");
    bones_selected(work, frame, "arm", "hand");
    drawn(raster, work, frame, palette);
    cli_check((pressed(work, frame, R2D_SKELETONVIEW_CHOOSE + REDDO2D_CONSTRAINT_IK) == (int)WORK_TAKEN) &&
                  (shown_read().choosing == R2D_SKELETON_CHOOSE_NEW),
              "New IK Constraint waits for its target");
    cli_check((row_pressed(work, frame, REDDO2D_TREE_BONE, "goal") == (int)WORK_EDITED) &&
                  view_holds(key, "end\nend\nik ik bones root.arm root.arm.hand target root.goal\n") &&
                  constraint_shows("Child", "hand") && (shown_read().choosing == R2D_SKELETON_CHOOSE_NONE),
              "a press on a bone in the tree makes the ik, and its properties show");
    drawn(raster, work, frame, palette);
    cli_check((constraint_pressed(work, frame, "Child", R2D_SKELETONVIEW_CONSTRAINT_CLEAR) == (int)WORK_EDITED) &&
                  view_holds(key, "ik ik bones root.arm target root.goal\n") && constraint_shows("Child", ""),
              "the button next to Child takes the second bone out");
    cli_check((constraint_pressed(work, frame, "Child", R2D_SKELETONVIEW_CONSTRAINT_PENCIL) == (int)WORK_TAKEN) &&
                  (row_pressed(work, frame, REDDO2D_TREE_BONE, "root") == (int)WORK_TAKEN) &&
                  (shown_read().choosing == R2D_SKELETON_CHOOSE_CHILD) &&
                  (row_pressed(work, frame, REDDO2D_TREE_BONE, "hand") == (int)WORK_EDITED) &&
                  view_holds(key, "ik ik bones root.arm root.arm.hand target root.goal\n"),
              "the pencil of Child takes a child of the first bone alone");
    (void)constraint_pressed(work, frame, "Target", R2D_SKELETONVIEW_CONSTRAINT_PENCIL);
    cli_check((arm_pressed(work, frame, -6.0f, -6.0f, 0u) == (int)WORK_EDITED) &&
                  view_holds(key, "bone root.bone x -6 y -6\n") &&
                  view_holds(key, "ik ik bones root.arm root.arm.hand target root.bone\n") &&
                  constraint_shows("Target", "bone"),
              "the pencil of the target makes a new bone in empty space");
    arm_undone(work, frame, key);
    cli_check(!view_holds(key, "bone root.bone") && view_holds(key, "root.arm.hand target root.goal\n"),
              "one undo takes back the new bone and the target");
    arm_undone(work, frame, key);
    arm_undone(work, frame, key);
    arm_undone(work, frame, key);
    cli_check(!view_holds(key, "ik ik"), "one undo takes back the new ik");

    bones_selected(work, frame, "arm", "hand");
    (void)pressed(work, frame, R2D_SKELETONVIEW_CHOOSE + REDDO2D_CONSTRAINT_IK);
    cli_check((row_pressed(work, frame, REDDO2D_TREE_BONE, "hand") == (int)WORK_EDITED) &&
                  view_holds(key, "bone root.bone x 6 y 0\n") &&
                  view_holds(key, "ik ik bones root.arm root.arm.hand target root.bone\n"),
              "a press on a constrained bone makes the target at its tip");
    arm_undone(work, frame, key);
    cli_check(!view_holds(key, "root.bone"), "the ik and its new target undo as one step");

    bones_selected(work, frame, "hand", "goal");
    (void)pressed(work, frame, R2D_SKELETONVIEW_CHOOSE + REDDO2D_CONSTRAINT_PATH);
    cli_check((row_pressed(work, frame, REDDO2D_TREE_BONE, "root") == (int)WORK_TAKEN) &&
                  (row_pressed(work, frame, REDDO2D_TREE_ATTACHMENT, "line") == (int)WORK_EDITED) &&
                  view_holds(key, "path path bones root.arm.hand root.goal target root.line\n"),
              "a path constraint takes the `slot` of a path, and no bone");
    (void)constraint_pressed(work, frame, "Bones", R2D_SKELETONVIEW_CONSTRAINT_PENCIL);
    cli_check((row_pressed(work, frame, REDDO2D_TREE_BONE, "goal") == (int)WORK_EDITED) &&
                  view_holds(key, "path path bones root.goal target root.line\n") &&
                  (row_pressed(work, frame, REDDO2D_TREE_BONE, "arm") == (int)WORK_EDITED) &&
                  view_holds(key, "path path bones root.goal root.arm target root.line\n") &&
                  (row_pressed(work, frame, REDDO2D_TREE_BONE, "goal") == (int)WORK_EDITED) &&
                  view_holds(key, "path path bones root.arm target root.line\n"),
              "the pencil of the bones takes each press, in the order of the presses");
    (void)key_typed(work, frame, "Escape");
    cli_check((shown_read().choosing == R2D_SKELETON_CHOOSE_NONE) && constraint_shows("Bones", "arm"),
              "Escape ends the mode, and the constraint stays the selection");

    bones_selected(work, frame, "arm", "");
    cli_check((pressed(work, frame, R2D_SKELETONVIEW_CHOOSE + REDDO2D_CONSTRAINT_PHYSICS) == (int)WORK_EDITED) &&
                  view_holds(key, "target root.line\nphysics physics bone root.arm\n") &&
                  constraint_shows("Bone", "arm"),
              "New Physics Constraint needs no target, and goes after the last constraint");
    bones_selected(work, frame, "arm", "");
    (void)pressed(work, frame, R2D_SKELETONVIEW_CHOOSE + REDDO2D_CONSTRAINT_TRANSFORM);
    cli_check((row_pressed(work, frame, REDDO2D_TREE_BONE, "hand") == (int)WORK_TAKEN) &&
                  !view_holds(key, "transform transform"),
              "a target is not under a constrained bone");
    (void)key_typed(work, frame, "Escape");
    bones_selected(work, frame, "goal", "");
    (void)pressed(work, frame, R2D_SKELETONVIEW_CHOOSE + REDDO2D_CONSTRAINT_TRANSFORM);
    cli_check(
        (row_pressed(work, frame, REDDO2D_TREE_BONE, "hand") == (int)WORK_EDITED) &&
            (tree_row_found(REDDO2D_TREE_CONSTRAINT, "path") < tree_row_found(REDDO2D_TREE_CONSTRAINT, "physics")) &&
            (tree_row_found(REDDO2D_TREE_CONSTRAINT, "physics") < tree_row_found(REDDO2D_TREE_CONSTRAINT, "transform")),
        "the tree has the constraints in the order in which they apply");
    const unsigned int last = tree_row_found(REDDO2D_TREE_CONSTRAINT, "transform");
    cli_check(EMBED_CALL(r2d_skeleton_constraint.ordered, R2dSkeletonEditorCfg, .key = key, .at = last, .to = last - 2u,
                         .part = 1u) &&
                  view_holds(key, "target root.line order 1\nphysics physics bone root.arm order 2\n") &&
                  (tree_row_found(REDDO2D_TREE_CONSTRAINT, "transform") == (last - 2u)),
              "a constraint put into the first gap applies first");
    cli_check(!EMBED_CALL(r2d_skeleton_constraint.ordered, R2dSkeletonEditorCfg, .key = key, .at = last - 2u,
                          .to = last - 1u, .part = 1u),
              "a constraint put into the gap after its own row stays, and the text does not change");
    (void)pressed(work, frame, R2D_SKELETONVIEW_ROWS + tree_row_found(REDDO2D_TREE_GROUP, "Constraints"));
    EMBED_CALL(window_work.released, WorkCfg, .work = work, .frame = frame);
    cli_check(shown_read().properties == R2D_SKELETON_PROPERTIES_CONSTRAINTS, "the row Constraints has Reset");
    cli_check((pressed(work, frame, R2D_SKELETONVIEW_PROPERTIES) == (int)WORK_EDITED) &&
                  (tree_row_found(REDDO2D_TREE_CONSTRAINT, "path") == (last - 2u)) &&
                  (tree_row_found(REDDO2D_TREE_CONSTRAINT, "physics") == (last - 1u)) &&
                  (tree_row_found(REDDO2D_TREE_CONSTRAINT, "transform") == last),
              "Reset puts each constraint after those that move its target or a bone over its bones");
    EMBED_CALL(window_work.released, WorkCfg, .work = work, .frame = frame);
    EMBED_CALL(r2d_skeleton_editor.moded, R2dSkeletonEditorCfg, .mode = R2D_SKELETON_EDITOR_ANIMATE);
    cli_check((shown_read().constraint_kinds == 0u) && (shown_read().choosing == R2D_SKELETON_CHOOSE_NONE),
              "animate mode makes no constraint");
    EMBED_CALL(r2d_skeleton_editor.moded, R2dSkeletonEditorCfg, .mode = R2D_SKELETON_EDITOR_SETUP);
    drawn(raster, work, frame, palette);
    EMBED_CALL(r2d_skeleton_editor.closed, R2dSkeletonEditorCfg, .key = key);
}

// Copy and paste of the settings between two constraints of a kind, as Spine has them: the bones, the target and the
// order stay. In animate mode a paste is a change that K keys. A constraint of another kind takes nothing
static void settings_checked(Raster *raster, Work *work, const WindowFrame *frame, const Palette *palette)
{
    static const char s_hatch[] = "skeleton hatch\n"
                                  "x -8\n"
                                  "y -8\n"
                                  "size 16 16\n"
                                  "bone root\n"
                                  "bone root.arm length 4\n"
                                  "bone root.hand x 4 length 2\n"
                                  "bone root.goal y 6 length 1\n"
                                  "transform copy bones root.arm target root.goal x 3 mixX 0.5 mixY 0.25 local true\n"
                                  "transform twin bones root.hand target root.goal order 1\n"
                                  "physics sway bone root.arm order 2 inertia 0.5 inertiaGlobal true\n"
                                  "physics other bone root.hand order 3\n"
                                  "animation go\n"
                                  "time 0\n"
                                  "root.rotate(deg 0)\n"
                                  "time 1\n"
                                  "root.rotate(deg 0)\n"
                                  "end\n";
    file_written("skel/hatch.skeleton", s_hatch);
    char key_text[NAME_MAX_LEN];
    const char *const key = view_opened("skel/hatch.skeleton", key_text);
    (void)EMBED_CALL(r2d_skeleton_editor.opened, R2dSkeletonEditorCfg, .key = key);
    baked("skel/hatch.skeleton", s_hatch, 1ULL);
    (void)editor_stepped(key, "skel/hatch.skeleton");
    EMBED_CALL(r2d_skeleton_editor.moded, R2dSkeletonEditorCfg, .mode = R2D_SKELETON_EDITOR_SETUP);
    (void)row_pressed(work, frame, REDDO2D_TREE_CONSTRAINT, "copy");
    drawn(raster, work, frame, palette);
    cli_check(key_typed(work, frame, "Mod+C") == (int)WORK_TAKEN, "Ctrl+C copies the settings of a constraint");
    (void)row_pressed(work, frame, REDDO2D_TREE_CONSTRAINT, "twin");
    cli_check(
        (key_typed(work, frame, "Mod+V") == (int)WORK_EDITED) &&
            view_holds(key,
                       "transform twin bones root.hand target root.goal order 1 local true x 3 mixX 0.5 mixY 0.25\n") &&
            constraint_shows("Translate X", "3") && constraint_shows("Translate X Mix", "50"),
        "Ctrl+V gives them to another one, which keeps its bones, its target and its order");
    arm_undone(work, frame, key);
    cli_check(view_holds(key, "transform twin bones root.hand target root.goal order 1\n"),
              "one undo takes back each pasted setting");
    (void)row_pressed(work, frame, REDDO2D_TREE_CONSTRAINT, "other");
    cli_check((key_typed(work, frame, "Mod+V") == (int)WORK_TAKEN) &&
                  view_holds(key, "physics other bone root.hand order 3\n"),
              "a constraint of another kind takes nothing");
    (void)row_pressed(work, frame, REDDO2D_TREE_CONSTRAINT, "sway");
    (void)key_typed(work, frame, "Mod+C");
    (void)row_pressed(work, frame, REDDO2D_TREE_CONSTRAINT, "other");
    cli_check((key_typed(work, frame, "Mod+V") == (int)WORK_EDITED) &&
                  view_holds(key, "physics other bone root.hand order 3 inertia 0.5 inertiaGlobal true\n"),
              "the checks Global go with the settings");
    arm_undone(work, frame, key);
    (void)pressed(work, frame, R2D_SKELETONVIEW_ROWS + tree_row_found(REDDO2D_TREE_ANIMATION, "go"));
    EMBED_CALL(window_work.released, WorkCfg, .work = work, .frame = frame);
    (void)editor_stepped(key, "skel/hatch.skeleton");
    (void)row_pressed(work, frame, REDDO2D_TREE_CONSTRAINT, "other");
    cli_check((shown_read().mode == R2D_SKELETON_EDITOR_ANIMATE) &&
                  (key_typed(work, frame, "Mod+V") == (int)WORK_TAKEN) && constraint_shows("Inertia", "50"),
              "in animate mode a paste is a change that no key holds");
    (void)k_typed(work, frame);
    cli_check(view_holds(key, "other.inertia(0.5)\n"), "K keys the pasted change");
    EMBED_CALL(r2d_skeleton_editor.moded, R2dSkeletonEditorCfg, .mode = R2D_SKELETON_EDITOR_SETUP);
    EMBED_CALL(r2d_skeleton_editor.closed, R2dSkeletonEditorCfg, .key = key);
}

// The shape of a bone in the viewport has a fill between its sides. A bone that a constraint moves has its lines alone
static void bone_shape_checked(Raster *raster, Work *work, const WindowFrame *frame, const Palette *palette)
{
    static const char s_shaft[] = "skeleton shaft\n"
                                  "x -8\n"
                                  "y -8\n"
                                  "size 16 16\n"
                                  "bone root\n"
                                  "bone root.free y 4 length 8\n"
                                  "bone root.tied y -4 length 8\n"
                                  "physics sway bone root.tied\n";
    file_written("skel/shaft.skeleton", s_shaft);
    char key_text[NAME_MAX_LEN];
    const char *const key = view_opened("skel/shaft.skeleton", key_text);
    (void)EMBED_CALL(r2d_skeleton_editor.opened, R2dSkeletonEditorCfg, .key = key);
    baked("skel/shaft.skeleton", s_shaft, 1ULL);
    (void)editor_stepped(key, "skel/shaft.skeleton");
    EMBED_CALL(r2d_skeleton_editor.moded, R2dSkeletonEditorCfg, .mode = R2D_SKELETON_EDITOR_SETUP);
    drawn(raster, work, frame, palette);
    const Rect box = arm_box(frame);
    // 12 pixels along, the sides are 5 pixels from the middle line
    const int x = arm_pixel(box, 0.0f) + 12;
    const int free_y = arm_row(box, 4.0f);
    const int tied_y = arm_row(box, -4.0f);
    cli_check((pixel_at(raster, x, free_y) != palette->well) && (pixel_at(raster, x, free_y + 3) != palette->well) &&
                  (pixel_at(raster, x, free_y - 3) != palette->well) &&
                  (pixel_at(raster, x, free_y + 8) == palette->well),
              "a bone has a fill between its sides");
    cli_check((pixel_at(raster, x, tied_y) == palette->well) && (pixel_at(raster, x, tied_y + 3) == palette->well) &&
                  (pixel_at(raster, x, tied_y + 5) != palette->well) &&
                  (pixel_at(raster, x, tied_y - 5) != palette->well),
              "a bone that a constraint moves is hollow");
    EMBED_CALL(r2d_skeleton_editor.closed, R2dSkeletonEditorCfg, .key = key);
}

// a press on the select button of the type `type`, and its release. 1 where the selection changed
static int related_pressed(Work *work, const WindowFrame *frame, unsigned int type)
{
    const int answer = pressed(work, frame, R2D_SKELETONVIEW_RELATED_BUTTONS + type);
    EMBED_CALL(window_work.released, WorkCfg, .work = work, .frame = frame);
    (void)EMBED_CALL(r2d_skeleton_editor.step, R2dSkeletonEditorCfg, .key = NULL);
    return answer == (int)WORK_CURSOR;
}

// The select buttons of the Inspector on the skeleton of the annotations. A bone gives its constraints, a constraint
// gives its bones and its target, an attachment gives its `slot`, and a `slot` gives its bone
static void related_checked(Work *work, const WindowFrame *frame)
{
    const unsigned int kind = R2D_SKELETON_RELATED_CONSTRAINT;
    const unsigned int arm = tree_row_found(REDDO2D_TREE_BONE, "arm");
    (void)pressed(work, frame, R2D_SKELETONVIEW_ROWS + arm);
    EMBED_CALL(window_work.released, WorkCfg, .work = work, .frame = frame);
    int x = 0;
    int y = 0;
    const unsigned int first = R2D_SKELETONVIEW_RELATED_BUTTONS;
    cli_check((shown_read().tree_edit.related ==
               ((1u << (kind + REDDO2D_CONSTRAINT_IK)) | (1u << (kind + REDDO2D_CONSTRAINT_PATH)))) &&
                  part_found(work, frame, first + kind + REDDO2D_CONSTRAINT_IK, &x, &y) &&
                  part_found(work, frame, first + kind + REDDO2D_CONSTRAINT_PATH, &x, &y) &&
                  !part_found(work, frame, first + R2D_SKELETON_RELATED_BONE, &x, &y),
              "a bone has a select button for each kind of its constraints");
    cli_check(related_pressed(work, frame, kind + REDDO2D_CONSTRAINT_IK) && constraint_shows("Target", "goal"),
              "a press on it selects the constraint");
    // the bones 1 and 2 are the arm and the goal
    cli_check(related_pressed(work, frame, R2D_SKELETON_RELATED_BONE) && (arm_picks() == 6ULL),
              "the bone button of a constraint selects the bones that it moves and its target");
    const unsigned int rail = tree_row_found(REDDO2D_TREE_ATTACHMENT, "rail");
    (void)pressed(work, frame, R2D_SKELETONVIEW_ROWS + rail);
    EMBED_CALL(window_work.released, WorkCfg, .work = work, .frame = frame);
    const int slotted = related_pressed(work, frame, R2D_SKELETON_RELATED_SLOT);
    const unsigned int slot = tree_row_found(REDDO2D_TREE_SLOT, "rail");
    const int selected = shown_read().tree[slot].selected != 0u;
    const int follows = (shown_read().tree_edit.related & (1u << (kind + REDDO2D_CONSTRAINT_PATH))) != 0u;
    cli_check(slotted && selected && follows, "the button of an attachment selects its slot");
    cli_check(related_pressed(work, frame, R2D_SKELETON_RELATED_BONE) && (arm_picks() == 1ULL),
              "the button of a slot selects its bone");
}

// The visibility dots of the animations: a press makes one active, and a press on the dot of the active one leaves none
static void dots_checked(Work *work, const WindowFrame *frame)
{
    static const char s_reel[] = "skeleton reel\nsize 16 16\nfps 2\nbone root length 4\n"
                                 "animation wave\ntime 0\nroot.rotate(deg 0)\ntime 1\nroot.rotate(deg 90)\nend\n"
                                 "animation swing\ntime 0\nroot.rotate(deg 0)\ntime 2\nroot.rotate(deg 9)\nend\n";
    file_written("skel/reel.skeleton", s_reel);
    char key_text[NAME_MAX_LEN];
    const char *const key = view_opened("skel/reel.skeleton", key_text);
    (void)EMBED_CALL(r2d_skeleton_editor.opened, R2dSkeletonEditorCfg, .key = key);
    baked("skel/reel.skeleton", s_reel, 1ULL);
    (void)editor_stepped(key, "skel/reel.skeleton");
    const unsigned int wave = tree_row_found(REDDO2D_TREE_ANIMATION, "wave");
    const unsigned int swing = tree_row_found(REDDO2D_TREE_ANIMATION, "swing");
    (void)pressed(work, frame, R2D_SKELETONVIEW_ROW_BUTTONS + swing);
    const R2dSkeletonEditorShown on = shown_read();
    cli_check((on.tree[swing].dot == R2D_SKELETON_TREE_DOT_ON) && (on.tree[wave].dot == R2D_SKELETON_TREE_DOT_OFF) &&
                  (on.mode == R2D_SKELETON_EDITOR_ANIMATE) && (on.sheet_rows != 0u),
              "a press on the dot of an animation makes it the active one");
    (void)pressed(work, frame, R2D_SKELETONVIEW_ROW_BUTTONS + swing);
    (void)stepped_at(key, 0ULL);
    const R2dSkeletonEditorShown off = shown_read();
    cli_check((off.tree[swing].dot == R2D_SKELETON_TREE_DOT_OFF) && (off.tree[wave].dot == R2D_SKELETON_TREE_DOT_OFF) &&
                  (off.sheet_rows == 0u),
              "a press on the dot of the active animation leaves none active");
    (void)pressed(work, frame, R2D_SKELETONVIEW_ROWS + wave);
    cli_check(shown_read().tree[wave].dot == R2D_SKELETON_TREE_DOT_ON, "a press on its name makes it active too");
    EMBED_CALL(r2d_skeleton_editor.moded, R2dSkeletonEditorCfg, .mode = R2D_SKELETON_EDITOR_SETUP);
    EMBED_CALL(r2d_skeleton_editor.closed, R2dSkeletonEditorCfg, .key = key);
}

// The annotations of the tree: a bone has a link for each constraint that moves it, and a target has a crosshair. A
// press on one selects its constraint
static void notes_checked(Raster *raster, Work *work, const WindowFrame *frame, const Palette *palette)
{
    static const char s_cleat[] = "skeleton cleat\n"
                                  "x -8\n"
                                  "y -8\n"
                                  "size 16 16\n"
                                  "bone root\n"
                                  "bone root.arm length 4\n"
                                  "bone root.goal y 6 length 1\n"
                                  "slot root.rail attachment rail\n"
                                  "skin default\n"
                                  "attachment root.rail.rail path\n"
                                  "vertices 7 -7 7 -7 7 -4 7 0 7 4 7 4\n"
                                  "end\n"
                                  "end\n"
                                  "ik reach bones root.arm target root.goal\n"
                                  "path follow bones root.arm target root.rail\n";
    file_written("skel/cleat.skeleton", s_cleat);
    char key_text[NAME_MAX_LEN];
    const char *const key = view_opened("skel/cleat.skeleton", key_text);
    (void)EMBED_CALL(r2d_skeleton_editor.opened, R2dSkeletonEditorCfg, .key = key);
    baked("skel/cleat.skeleton", s_cleat, 1ULL);
    (void)editor_stepped(key, "skel/cleat.skeleton");
    EMBED_CALL(r2d_skeleton_editor.moded, R2dSkeletonEditorCfg, .mode = R2D_SKELETON_EDITOR_SETUP);
    drawn(raster, work, frame, palette);
    const unsigned int arm = tree_row_found(REDDO2D_TREE_BONE, "arm");
    const unsigned int goal = tree_row_found(REDDO2D_TREE_BONE, "goal");
    const unsigned int rail = tree_row_found(REDDO2D_TREE_SLOT, "rail");
    const R2dSkeletonEditorShown shown = shown_read();
    cli_check((shown.tree[arm].note_count == 2u) && ((shown.tree[arm].notes[0] & R2D_SKELETON_NOTE_TARGET) == 0u) &&
                  (shown.tree[goal].note_count == 1u) &&
                  ((shown.tree[goal].notes[0] & R2D_SKELETON_NOTE_TARGET) != 0u) &&
                  (shown.tree[rail].note_count == 1u) &&
                  (shown.tree[tree_row_found(REDDO2D_TREE_BONE, "root")].note_count == 0u),
              "each bone and target has an annotation for each of its constraints");
    int x = 0;
    int y = 0;
    const unsigned int second = R2D_SKELETONVIEW_NOTES + (arm * R2D_SKELETON_NOTES) + 1u;
    cli_check(part_found(work, frame, second, &x, &y) && (pressed(work, frame, second) == (int)WORK_CURSOR) &&
                  constraint_shows("Target", "rail"),
              "a press on the second annotation of a bone selects the second constraint");
    EMBED_CALL(window_work.released, WorkCfg, .work = work, .frame = frame);
    cli_check((pressed(work, frame, R2D_SKELETONVIEW_NOTES + (goal * R2D_SKELETON_NOTES)) == (int)WORK_CURSOR) &&
                  constraint_shows("Target", "goal"),
              "a press on the annotation of a target selects its constraint");
    EMBED_CALL(window_work.released, WorkCfg, .work = work, .frame = frame);
    related_checked(work, frame);
    EMBED_CALL(r2d_skeleton_editor.closed, R2dSkeletonEditorCfg, .key = key);
}

// The position handle of the selected path: its place, a drag of it in each mode, and a press with Ctrl
static void position_checked(Raster *raster, Work *work, const WindowFrame *frame, const Palette *palette)
{
    static const char s_flume[] = "skeleton flume\n"
                                  "x -8\n"
                                  "y -8\n"
                                  "size 16 16\n"
                                  "fps 10\n"
                                  "bone root\n"
                                  "bone root.arm x -6 length 2\n"
                                  "slot root.rail attachment rail\n"
                                  "skin default\n"
                                  "attachment root.rail.rail path\n"
                                  "vertices 4 -6 4 -6 4 -2 4 2 4 6 4 6\n"
                                  "end\n"
                                  "end\n"
                                  "path follow bones root.arm target root.rail mixRotate 0 mixX 0 position 0.5\n"
                                  "animation go\n"
                                  "time 0\n"
                                  "root.rotate(deg 0)\n"
                                  "time 1\n"
                                  "root.rotate(deg 0)\n"
                                  "end\n";
    file_written("skel/flume.skeleton", s_flume);
    char key_text[NAME_MAX_LEN];
    const char *const key = view_opened("skel/flume.skeleton", key_text);
    (void)EMBED_CALL(r2d_skeleton_editor.opened, R2dSkeletonEditorCfg, .key = key);
    baked("skel/flume.skeleton", s_flume, 1ULL);
    (void)editor_stepped(key, "skel/flume.skeleton");
    EMBED_CALL(r2d_skeleton_editor.moded, R2dSkeletonEditorCfg, .mode = R2D_SKELETON_EDITOR_SETUP);
    (void)row_pressed(work, frame, REDDO2D_TREE_CONSTRAINT, "follow");
    (void)editor_stepped(key, "skel/flume.skeleton");
    cli_check(shown_read().position_count == 0u, "a path that is not the selection has no handle");
    (void)row_pressed(work, frame, REDDO2D_TREE_ATTACHMENT, "rail");
    (void)editor_stepped(key, "skel/flume.skeleton");
    const R2dSkeletonEditorShown shown = shown_read();
    // the frame begins at -8, and the middle of the path is at 4, 0
    cli_check((shown.position_count == 1u) && (shown.positions[0].places[0] > 11.99f) &&
                  (shown.positions[0].places[0] < 12.01f) && (shown.positions[0].places[1] > 7.99f) &&
                  (shown.positions[0].places[1] < 8.01f) && (shown.positions[0].open != 0),
              "the selected path has the handle of its constraint at the position");
    drawn(raster, work, frame, palette);
    const Rect box = arm_box(frame);
    cli_check(pixel_at(raster, arm_pixel(box, 4.0f), arm_row(box, 0.0f)) ==
                  (0xff000000u | (shown.bone_looks[1].color >> 8u)),
              "the handle has the color of the first bone of the constraint");
    cli_check((arm_pressed(work, frame, 4.0f, 0.0f, 0u) == WORK_TAKEN) &&
                  (arm_moved(work, frame, 6.0f, 3.0f) == WORK_EDITED) &&
                  view_holds(key, "target root.rail mixRotate 0 mixX 0 position 0.75\n"),
              "a drag puts the position at the place on the path nearest to the pointer");
    (void)arm_moved(work, frame, 4.0f, 12.0f);
    cli_check(view_holds(key, "mixX 0 position 1.5\n"), "past the end of an open path the position goes on in a line");
    arm_undone(work, frame, key);
    cli_check(view_holds(key, "mixX 0 position 0.5\n"), "one undo takes back the whole drag");
    (void)arm_pressed(work, frame, 4.0f, 0.0f, MOD_CONTROL);
    (void)arm_moved(work, frame, 4.0f, 3.0f);
    cli_check(view_holds(key, "mixX 0 position 0.5\n"), "a press with Ctrl passes the handle");
    EMBED_CALL(window_work.released, WorkCfg, .work = work, .frame = frame);
    (void)pressed(work, frame, R2D_SKELETONVIEW_ROWS + tree_row_found(REDDO2D_TREE_ANIMATION, "go"));
    EMBED_CALL(window_work.released, WorkCfg, .work = work, .frame = frame);
    (void)editor_stepped(key, "skel/flume.skeleton");
    (void)row_pressed(work, frame, REDDO2D_TREE_ATTACHMENT, "rail");
    (void)editor_stepped(key, "skel/flume.skeleton");
    (void)arm_pressed(work, frame, 4.0f, 0.0f, 0u);
    (void)arm_moved(work, frame, 4.0f, -3.0f);
    EMBED_CALL(window_work.released, WorkCfg, .work = work, .frame = frame);
    const R2dSkeletonEditorShown changed = shown_read();
    cli_check((changed.mode == R2D_SKELETON_EDITOR_ANIMATE) && view_holds(key, "mixX 0 position 0.5\n") &&
                  !view_holds(key, "follow.position") && (changed.position_count == 1u) &&
                  (changed.positions[0].places[1] > 4.99f) && (changed.positions[0].places[1] < 5.01f),
              "in animate mode a drag is a change that no key holds, and the handle shows it");
    (void)k_typed(work, frame);
    cli_check(view_holds(key, "follow.position(0.25)\n"), "K keys the position");
    EMBED_CALL(r2d_skeleton_editor.moded, R2dSkeletonEditorCfg, .mode = R2D_SKELETON_EDITOR_SETUP);
    EMBED_CALL(r2d_skeleton_editor.closed, R2dSkeletonEditorCfg, .key = key);
}

// The warnings of the tree, and the kind and the color of the icon of a constraint
static void warnings_checked(Raster *raster, Work *work, const WindowFrame *frame, const Palette *palette)
{
    static const char s_gauge[] = "skeleton gauge\n"
                                  "x -8\n"
                                  "y -8\n"
                                  "size 16 16\n"
                                  "bone root\n"
                                  "bone root.arm length 4 skin true\n"
                                  "bone root.arm.hand skin true\n"
                                  "bone root.nub\n"
                                  "slot root.rail attachment rail\n"
                                  "skin default\n"
                                  "attachment root.rail.rail path\n"
                                  "vertices 4 -6 4 -6 4 -2 4 2 4 6 4 6\n"
                                  "end\n"
                                  "attachment root.rail.glove path\n"
                                  "vertices 1 root.arm.hand 0 0 1 1 root.arm.hand 0 0 1 1 root.arm.hand 0 1 1\n"
                                  "vertices 1 root.arm.hand 0 2 1 1 root.arm.hand 0 3 1 1 root.arm.hand 0 3 1\n"
                                  "end\n"
                                  "end\n"
                                  "skin red bones root.arm\n"
                                  "end\n"
                                  "path follow bones root.nub target root.rail mixRotate 0 mixX 0\n"
                                  "physics sway bone root.nub rotate 1\n";
    file_written("skel/gauge.skeleton", s_gauge);
    char key_text[NAME_MAX_LEN];
    const char *const key = view_opened("skel/gauge.skeleton", key_text);
    (void)EMBED_CALL(r2d_skeleton_editor.opened, R2dSkeletonEditorCfg, .key = key);
    baked("skel/gauge.skeleton", s_gauge, 1ULL);
    (void)editor_stepped(key, "skel/gauge.skeleton");
    EMBED_CALL(r2d_skeleton_editor.moded, R2dSkeletonEditorCfg, .mode = R2D_SKELETON_EDITOR_SETUP);
    drawn(raster, work, frame, palette);
    const R2dSkeletonEditorShown shown = shown_read();
    const R2dSkeletonTreeRow *const hand = &shown.tree[tree_row_found(REDDO2D_TREE_BONE, "hand")];
    const R2dSkeletonTreeRow *const arm = &shown.tree[tree_row_found(REDDO2D_TREE_BONE, "arm")];
    const R2dSkeletonTreeRow *const glove = &shown.tree[tree_row_found(REDDO2D_TREE_ATTACHMENT, "glove")];
    const R2dSkeletonTreeRow *const follow = &shown.tree[tree_row_found(REDDO2D_TREE_CONSTRAINT, "follow")];
    const R2dSkeletonTreeRow *const sway = &shown.tree[tree_row_found(REDDO2D_TREE_CONSTRAINT, "sway")];
    cli_check((hand->warned == 1u) && (arm->warned == 0u) && (glove->warned == 1u) && (sway->warned == 1u) &&
                  (follow->warned == 0u),
              "a bone, an attachment and a constraint show their warnings in the tree");
    cli_check((follow->constraint == REDDO2D_CONSTRAINT_PATH) && (sway->constraint == REDDO2D_CONSTRAINT_PHYSICS) &&
                  (arm->constraint == REDDO2D_NONE),
              "a constraint has the icon of its kind");
    cli_check((follow->constraint_bone == 3u) && (sway->constraint_bone == REDDO2D_NONE),
              "the icon of a path constraint takes the color of its first bone");
    (void)row_pressed(work, frame, REDDO2D_TREE_CONSTRAINT, "sway");
    cli_check(constraint_typed(work, frame, "Rotation", "0") && constraint_typed(work, frame, "Y", "50"),
              "the constraint moves its bone, and turns it no more");
    (void)EMBED_CALL(r2d_skeleton_editor.step, R2dSkeletonEditorCfg, .key = key);
    cli_check(shown_read().tree[tree_row_found(REDDO2D_TREE_CONSTRAINT, "sway")].warned == 0u,
              "an edit that mends the constraint takes its warning away");
    EMBED_CALL(r2d_skeleton_editor.closed, R2dSkeletonEditorCfg, .key = key);
}

// a press with Ctrl on the row of the constraint `name`, and its release
static int constraint_added(Work *work, const WindowFrame *frame, const char *name)
{
    const int answer =
        EMBED_CALL(window_work.press, WorkCfg, .work = work, .frame = frame,
                   .index = R2D_SKELETONVIEW_ROWS + tree_row_found(REDDO2D_TREE_CONSTRAINT, name), .mods = MOD_CONTROL);
    EMBED_CALL(window_work.released, WorkCfg, .work = work, .frame = frame);
    return answer;
}

// whether the row of the constraint `name` is in a selection of several
static int constraint_selected(const char *name)
{
    return shown_read().tree[tree_row_found(REDDO2D_TREE_CONSTRAINT, name)].selected == 1u;
}

// Several constraints as the selection, and the paste of settings to each one of the same kind
static void several_checked(Work *work, const WindowFrame *frame)
{
    static const char s_trio[] = "skeleton trio\n"
                                 "x -8\n"
                                 "y -8\n"
                                 "size 16 16\n"
                                 "bone root length 4\n"
                                 "bone root.arm length 4\n"
                                 "bone root.leg length 4\n"
                                 "bone root.tail length 4\n"
                                 "bone root.goal y 6 length 1\n"
                                 "physics first bone root.arm rotate 0.5 inertia 0.25\n"
                                 "physics second bone root.leg order 1\n"
                                 "ik reach bones root.arm target root.goal order 2\n"
                                 "physics third bone root.tail order 3\n"
                                 "animation go\n"
                                 "time 0\n"
                                 "root.rotate(deg 0)\n"
                                 "time 1\n"
                                 "root.rotate(deg 0)\n"
                                 "end\n";
    file_written("skel/trio.skeleton", s_trio);
    char key_text[NAME_MAX_LEN];
    const char *const key = view_opened("skel/trio.skeleton", key_text);
    (void)EMBED_CALL(r2d_skeleton_editor.opened, R2dSkeletonEditorCfg, .key = key);
    baked("skel/trio.skeleton", s_trio, 1ULL);
    (void)editor_stepped(key, "skel/trio.skeleton");
    EMBED_CALL(r2d_skeleton_editor.moded, R2dSkeletonEditorCfg, .mode = R2D_SKELETON_EDITOR_SETUP);
    (void)row_pressed(work, frame, REDDO2D_TREE_CONSTRAINT, "first");
    (void)key_typed(work, frame, "Mod+C");
    (void)row_pressed(work, frame, REDDO2D_TREE_CONSTRAINT, "second");
    (void)constraint_added(work, frame, "reach");
    (void)constraint_added(work, frame, "third");
    cli_check(constraint_selected("second") && constraint_selected("reach") && constraint_selected("third") &&
                  !constraint_selected("first") && constraint_shows("Inertia", "100"),
              "Ctrl adds constraints to the selection, and the last one shows its properties");
    cli_check((key_typed(work, frame, "Mod+V") == (int)WORK_EDITED) &&
                  view_holds(key, "physics second bone root.leg order 1 rotate 0.5 inertia 0.25\n") &&
                  view_holds(key, "physics third bone root.tail order 3 rotate 0.5 inertia 0.25\n") &&
                  view_holds(key, "ik reach bones root.arm target root.goal order 2\n"),
              "a paste goes to each selected constraint of the same kind");
    arm_undone(work, frame, key);
    cli_check(view_holds(key, "physics second bone root.leg order 1\n") &&
                  view_holds(key, "physics third bone root.tail order 3\n"),
              "one undo takes back the paste of each one");
    (void)constraint_added(work, frame, "third");
    cli_check(constraint_selected("second") && constraint_selected("reach") && !constraint_selected("third"),
              "Ctrl on a selected constraint takes it out");
    (void)row_pressed(work, frame, REDDO2D_TREE_CONSTRAINT, "third");
    cli_check(!constraint_selected("second") && !constraint_selected("reach") && constraint_shows("Inertia", "100"),
              "a press alone selects one constraint alone");
    (void)pressed(work, frame, R2D_SKELETONVIEW_ROWS + tree_row_found(REDDO2D_TREE_ANIMATION, "go"));
    EMBED_CALL(window_work.released, WorkCfg, .work = work, .frame = frame);
    (void)editor_stepped(key, "skel/trio.skeleton");
    (void)row_pressed(work, frame, REDDO2D_TREE_CONSTRAINT, "second");
    (void)constraint_added(work, frame, "third");
    cli_check((shown_read().mode == R2D_SKELETON_EDITOR_ANIMATE) &&
                  (key_typed(work, frame, "Mod+V") == (int)WORK_TAKEN) && constraint_shows("Inertia", "25"),
              "in animate mode the paste is a change of each one");
    (void)k_typed(work, frame);
    cli_check(view_holds(key, "second.inertia(0.25)\n") && view_holds(key, "third.inertia(0.25)\n"),
              "K keys the change of each one");
    EMBED_CALL(r2d_skeleton_editor.moded, R2dSkeletonEditorCfg, .mode = R2D_SKELETON_EDITOR_SETUP);
    EMBED_CALL(r2d_skeleton_editor.closed, R2dSkeletonEditorCfg, .key = key);
}

// Reset All of the physics constraints: a key of each one at the frame on show
static void reset_checked(Work *work, const WindowFrame *frame)
{
    static const char s_chime[] = "skeleton chime\n"
                                  "x -8\n"
                                  "y -8\n"
                                  "size 16 16\n"
                                  "fps 10\n"
                                  "bone root length 4\n"
                                  "bone root.arm length 4\n"
                                  "bone root.leg length 4\n"
                                  "physics first bone root.arm rotate 1\n"
                                  "transform copy bones root.arm target root.leg order 1\n"
                                  "physics second bone root.leg rotate 1 order 2\n"
                                  "animation go\n"
                                  "time 0\n"
                                  "root.rotate(deg 0)\n"
                                  "time 1\n"
                                  "root.rotate(deg 0)\n"
                                  "end\n";
    file_written("skel/chime.skeleton", s_chime);
    char key_text[NAME_MAX_LEN];
    const char *const key = view_opened("skel/chime.skeleton", key_text);
    (void)EMBED_CALL(r2d_skeleton_editor.opened, R2dSkeletonEditorCfg, .key = key);
    baked("skel/chime.skeleton", s_chime, 1ULL);
    (void)editor_stepped(key, "skel/chime.skeleton");
    (void)pressed(work, frame, R2D_SKELETONVIEW_ROWS + tree_row_found(REDDO2D_TREE_ANIMATION, "go"));
    EMBED_CALL(window_work.released, WorkCfg, .work = work, .frame = frame);
    (void)editor_stepped(key, "skel/chime.skeleton");
    (void)row_pressed(work, frame, REDDO2D_TREE_CONSTRAINT, "first");
    cli_check((constraint_pressed(work, frame, "Reset", R2D_SKELETONVIEW_CONSTRAINT_KEYING) == (int)WORK_EDITED) &&
                  view_holds(key, "first.reset()\n") && !view_holds(key, "second.reset()") &&
                  (shown_read().constraint.row[constraint_row("Reset All")].state == R2D_SKELETON_EDITOR_KEY_NONE),
              "Reset keys the picked constraint alone");
    cli_check((constraint_pressed(work, frame, "Reset All", R2D_SKELETONVIEW_CONSTRAINT_KEYING) == (int)WORK_EDITED) &&
                  view_holds(key, "first.reset()\n") && view_holds(key, "second.reset()\n") &&
                  !view_holds(key, "copy.reset()"),
              "Reset All keys each physics constraint, and no other constraint");
    cli_check(shown_read().constraint.row[constraint_row("Reset All")].state == R2D_SKELETON_EDITOR_KEY_KEYED,
              "its key button is red where each one has a reset key");
    arm_undone(work, frame, key);
    cli_check(!view_holds(key, "second.reset()"), "one undo takes them back");
    EMBED_CALL(r2d_skeleton_editor.moded, R2dSkeletonEditorCfg, .mode = R2D_SKELETON_EDITOR_SETUP);
    EMBED_CALL(r2d_skeleton_editor.closed, R2dSkeletonEditorCfg, .key = key);
}

// a press on the part `part` of the row `row` of the sequence
static int sequence_pressed(Work *work, const WindowFrame *frame, unsigned int row, unsigned int part)
{
    const int answer =
        pressed(work, frame, R2D_SKELETONVIEW_CONSTRAINT + (row * R2D_SKELETONVIEW_CONSTRAINT_PARTS) + part);
    EMBED_CALL(window_work.released, WorkCfg, .work = work, .frame = frame);
    return answer;
}

// the text `text` typed into the field of the row `row` of the sequence, and put
static int sequence_typed(Work *work, const WindowFrame *frame, unsigned int row, const char *text)
{
    (void)sequence_pressed(work, frame, row, 0u);
    (void)field_typed(work, frame, text);
    return key_typed(work, frame, "Enter");
}

// 1 where the row `row` of the sequence shows the text `text`
static int sequence_shows(unsigned int row, const char *text)
{
    const R2dSkeletonEditorShown shown = shown_read();
    return (row < shown.constraint.rows) &&
           EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = shown.constraint.row[row].text, .other = text,
                      .cap = R2D_SKELETON_FIELD_BYTES);
}

// The sequence of a region, as the properties of Spine give it. The check finds the numbered images of the art. The
// range and Frame go into the statement. In animate mode a mode, FPS and Frame make a change that the viewport shows.
// K and the key button key it. A check that goes off takes the keys out
static void sequences_checked(Raster *raster, Work *work, const WindowFrame *frame, const Palette *palette)
{
    static const char s_art[] = "<svg xmlns=\"http://www.w3.org/2000/svg\" width=\"8\" height=\"8\">"
                                "<g id=\"walk1\"><rect width=\"8\" height=\"8\" fill=\"#ff0000\"/></g>"
                                "<g id=\"walk2\"><rect width=\"8\" height=\"8\" fill=\"#00ff00\"/></g>"
                                "<g id=\"walk3\"><rect width=\"8\" height=\"8\" fill=\"#0000ff\"/></g></svg>";
    static const char s_strip[] = "skeleton strip\n"
                                  "x -8\n"
                                  "y -8\n"
                                  "size 16 16\n"
                                  "fps 10\n"
                                  "images strip.svg\n"
                                  "bone root\n"
                                  "slot root.body attachment walk2\n"
                                  "slot root.box attachment box\n"
                                  "skin default\n"
                                  "attachment root.body.walk2 region width 8 height 8\n"
                                  "attachment root.box.box region x 6 y 6 width 2 height 2\n"
                                  "rect -1 -1 2 2 color ffffffff\n"
                                  "end\n"
                                  "end\n"
                                  "animation go\n"
                                  "time 0\n"
                                  "root.rotate(deg 0)\n"
                                  "time 1\n"
                                  "root.rotate(deg 0)\n"
                                  "end\n";
    // the places of the rows: the check, the range, then the two rows of modes, FPS and Frame of animate mode
    enum
    {
        ROW_CHECK = 0,
        ROW_RANGE = 1,
        ROW_SETUP_FRAME = 2,
        ROW_MODES = 2,
        ROW_REVERSES = 3,
        ROW_FPS = 4,
        ROW_FRAME = 5
    };
    file_written("skel/strip.svg", s_art);
    file_written("skel/strip.skeleton", s_strip);
    char key_text[NAME_MAX_LEN];
    const char *const key = view_opened("skel/strip.skeleton", key_text);
    // the bake reads the art beside the file, and so the store has the file by its whole path
    char path[PATH_MAX_LEN];
    EMBED_CALL(root_internal.full, JupyterRootCtx, .root = s_root, .relative = "skel/strip.skeleton", .joined = path);
    (void)EMBED_CALL(r2d_skeleton_editor.opened, R2dSkeletonEditorCfg, .key = key);
    baked(path, s_strip, 1ULL);
    (void)editor_stepped(key, path);
    EMBED_CALL(r2d_skeleton_editor.moded, R2dSkeletonEditorCfg, .mode = R2D_SKELETON_EDITOR_SETUP);
    (void)row_pressed(work, frame, REDDO2D_TREE_ATTACHMENT, "box");
    cli_check(shown_read().constraint.rows == 0u, "a region with shapes has no check Sequence");
    (void)row_pressed(work, frame, REDDO2D_TREE_ATTACHMENT, "walk2");
    cli_check((shown_read().constraint.rows == 1u) && (constraint_row("Sequence") == ROW_CHECK) &&
                  (shown_read().constraint.row[ROW_CHECK].lit == 0u),
              "a region with an image has the check Sequence, off");
    cli_check((sequence_pressed(work, frame, ROW_CHECK, 0u) == (int)WORK_EDITED) &&
                  view_holds(key, "walk2 region width 8 height 8 path walk count 3 setup 1\n") &&
                  sequence_shows(ROW_RANGE, "1-3") && sequence_shows(ROW_SETUP_FRAME, "1"),
              "the check finds the numbered images of the art, and the image on show stays");
    cli_check((sequence_typed(work, frame, ROW_SETUP_FRAME, "9") == (int)WORK_EDITED) &&
                  view_holds(key, "path walk count 3 setup 2\n") && sequence_shows(ROW_SETUP_FRAME, "2"),
              "Frame gives the image of the setup pose, the last one at most");
    cli_check((sequence_typed(work, frame, ROW_RANGE, "2-3") == (int)WORK_EDITED) &&
                  view_holds(key, "path walk count 2 setup 1 start 2\n") && sequence_shows(ROW_RANGE, "2-3"),
              "a new range keeps Frame inside its images");
    cli_check((sequence_typed(work, frame, ROW_RANGE, "3-2") == (int)WORK_TAKEN) &&
                  (sequence_typed(work, frame, ROW_RANGE, "2-") == (int)WORK_TAKEN) && sequence_shows(ROW_RANGE, "2-3"),
              "a range that ends before it starts, or with no end, changes nothing");
    arm_undone(work, frame, key);
    cli_check(view_holds(key, "path walk count 3 setup 2\n") && sequence_shows(ROW_RANGE, "1-3"),
              "one undo takes the range back");

    (void)pressed(work, frame, R2D_SKELETONVIEW_ROWS + tree_row_found(REDDO2D_TREE_ANIMATION, "go"));
    EMBED_CALL(window_work.released, WorkCfg, .work = work, .frame = frame);
    (void)editor_stepped(key, path);
    (void)row_pressed(work, frame, REDDO2D_TREE_ATTACHMENT, "walk2");
    cli_check((shown_read().constraint.rows == 6u) && (shown_read().constraint.row[ROW_RANGE].locked != 0) &&
                  (shown_read().constraint.row[ROW_RANGE].state == R2D_SKELETON_EDITOR_KEY_NONE) &&
                  (shown_read().constraint.row[ROW_MODES].lit == 0u) && sequence_shows(ROW_FPS, "10") &&
                  sequence_shows(ROW_FRAME, "2"),
              "animate mode has the key button, Hold, the FPS of the skeleton and Frame");
    (void)sequence_typed(work, frame, ROW_FRAME, "0");
    (void)sequence_pressed(work, frame, ROW_MODES, R2D_SKELETONVIEW_CONSTRAINT_CHOICE + 2u);
    (void)editor_stepped(key, path);
    drawn(raster, work, frame, palette);
    const Rect box = arm_box(frame);
    cli_check((shown_read().constraint.row[ROW_RANGE].state == R2D_SKELETON_EDITOR_KEY_CHANGED) &&
                  (shown_read().constraint.row[ROW_MODES].lit == 2u) && !view_holds(key, "root.body.sequence(") &&
                  (pixel_at(raster, arm_pixel(box, 2.0f), arm_row(box, -2.0f)) == 0xffff0000u),
              "Loop and Frame are a change that no key holds, and the viewport shows its image");
    (void)k_typed(work, frame);
    cli_check(view_holds(key, "root.body.sequence(walk2 loop 0 0.1)\n") &&
                  (shown_read().constraint.row[ROW_RANGE].state == R2D_SKELETON_EDITOR_KEY_KEYED),
              "K keys the change");
    (void)sequence_typed(work, frame, ROW_FPS, "12");
    (void)k_typed(work, frame);
    cli_check(view_holds(key, "root.body.sequence(walk2 loop 0 0.0833333333)\n") && sequence_shows(ROW_FPS, "12"),
              "FPS gives back the number that a key has from it");
    (void)sequence_typed(work, frame, ROW_FPS, "5");
    cli_check((sequence_pressed(work, frame, ROW_RANGE, R2D_SKELETONVIEW_CONSTRAINT_KEYING) == (int)WORK_EDITED) &&
                  view_holds(key, "root.body.sequence(walk2 loop 0 0.2)\n") && !view_holds(key, "loop 0 0.08"),
              "the key button keys the new FPS in the place of the key at the frame");
    (void)EMBED_CALL(r2d_skeleton_sheet.framed, R2dSkeletonEditorCfg, .at = 8u);
    (void)editor_stepped(key, path);
    cli_check((shown_read().constraint.row[ROW_RANGE].state == R2D_SKELETON_EDITOR_KEY_NONE) &&
                  (shown_read().constraint.row[ROW_MODES].lit == 2u) && sequence_shows(ROW_FRAME, "1"),
              "a later frame shows the mode of the last key, and the place that the loop has there");
    (void)sequence_pressed(work, frame, ROW_REVERSES, R2D_SKELETONVIEW_CONSTRAINT_CHOICE + 1u);
    (void)sequence_pressed(work, frame, ROW_RANGE, R2D_SKELETONVIEW_CONSTRAINT_KEYING);
    cli_check(view_holds(key, "time 0.8\nroot.body.sequence(walk2 loopReverse 1 0.2)\n") &&
                  (shown_read().constraint.row[ROW_REVERSES].lit == 1u) &&
                  (shown_read().constraint.row[ROW_MODES].lit >= R2D_SKELETON_CONSTRAINT_CHOICES),
              "a reverse mode keys at another frame, and it lights its word alone");
    EMBED_CALL(r2d_skeleton_editor.moded, R2dSkeletonEditorCfg, .mode = R2D_SKELETON_EDITOR_SETUP);
    (void)row_pressed(work, frame, REDDO2D_TREE_ATTACHMENT, "walk2");
    cli_check((sequence_pressed(work, frame, ROW_CHECK, 0u) == (int)WORK_EDITED) &&
                  view_holds(key, "walk2 region width 8 height 8 path walk3\n") && !view_holds(key, "sequence(") &&
                  view_holds(key, "root.rotate(deg 0)\n") && (shown_read().constraint.rows == 1u),
              "the check off gives the path its number back and takes the keys out");
    arm_undone(work, frame, key);
    cli_check(view_holds(key, "loopReverse 1 0.2)\n") && view_holds(key, "path walk count 3 setup 2\n"),
              "one undo takes the sequence and its keys back");
    EMBED_CALL(r2d_skeleton_editor.closed, R2dSkeletonEditorCfg, .key = key);
}

// The free-form deform of Spine. In animate mode a drag of a vertex of a mesh is a change that no key holds. The
// viewport shows the image on the new vertices. The vertex shows in pink. K keys the deform. A tool on the whole mesh
// moves each vertex, and a `boundingbox` takes a deform as a mesh does
static void mesh_deform_checked(Raster *raster, Work *work, const WindowFrame *frame, const Palette *palette)
{
    static const char s_art[] = "<svg xmlns=\"http://www.w3.org/2000/svg\" width=\"8\" height=\"8\">"
                                "<g id=\"flag\"><rect width=\"8\" height=\"8\" fill=\"#ff0000\"/></g></svg>";
    static const char s_flag[] = "skeleton flag\n"
                                 "x -8\n"
                                 "y -8\n"
                                 "size 16 16\n"
                                 "fps 2\n"
                                 "images flag.svg\n"
                                 "bone root length 1\n"
                                 "slot root.cloth attachment flag\n"
                                 "slot root.zone attachment zone\n"
                                 "skin default\n"
                                 "attachment root.cloth.flag mesh hull 4 width 8 height 8\n"
                                 "uvs 0 0 1 0 1 1 0 1\n"
                                 "triangles 0 1 2 0 2 3\n"
                                 "vertices 0 0 4 0 4 4 0 4\n"
                                 "end\n"
                                 "attachment root.zone.zone boundingbox\n"
                                 "vertices -6 -6 -4 -6 -4 -4\n"
                                 "end\n"
                                 "end\n"
                                 "animation wave\n"
                                 "time 0\n"
                                 "root.rotate(deg 0)\n"
                                 "time 1\n"
                                 "root.rotate(deg 0)\n"
                                 "end\n";
    file_written("skel/flag.svg", s_art);
    file_written("skel/flag.skeleton", s_flag);
    char key_text[NAME_MAX_LEN];
    const char *const key = view_opened("skel/flag.skeleton", key_text);
    // the bake reads the art beside the file, and so the store has the file by its whole path
    char path[PATH_MAX_LEN];
    EMBED_CALL(root_internal.full, JupyterRootCtx, .root = s_root, .relative = "skel/flag.skeleton", .joined = path);
    (void)EMBED_CALL(r2d_skeleton_editor.opened, R2dSkeletonEditorCfg, .key = key);
    baked(path, s_flag, 1ULL);
    (void)editor_stepped(key, path);
    EMBED_CALL(r2d_skeleton_editor.picked, R2dSkeletonEditorCfg, .tool = REDDO2D_TOOL_ROTATE,
               .axes = REDDO2D_AXES_LOCAL);
    (void)pressed(work, frame, R2D_SKELETONVIEW_ROWS + tree_row_found(REDDO2D_TREE_ANIMATION, "wave"));
    EMBED_CALL(window_work.released, WorkCfg, .work = work, .frame = frame);
    (void)editor_stepped(key, path);
    const unsigned int row = tree_row_found(REDDO2D_TREE_ATTACHMENT, "flag");
    const unsigned int zone = tree_row_found(REDDO2D_TREE_ATTACHMENT, "zone");
    cli_check((shown_read().tree[row].key_state == R2D_SKELETON_EDITOR_KEY_NONE) &&
                  (shown_read().tree[zone].key_state == R2D_SKELETON_EDITOR_KEY_NONE),
              "in animate mode, the rows of a mesh and of a boundingbox have a key button");
    (void)row_pressed(work, frame, REDDO2D_TREE_ATTACHMENT, "flag");
    (void)editor_stepped(key, path);
    (void)arm_pressed(work, frame, 4.0f, 4.0f, 0u);
    const unsigned int moved = arm_moved(work, frame, 7.0f, 7.0f);
    const float *const places = outline_placed(0u);
    cli_check((moved == WORK_EDITED) && (places != NULL) && near(places[4] - places[0], 7.0f) &&
                  near(places[5] - places[1], 7.0f) && !view_holds(key, ".deform(") &&
                  (shown_read().tree[row].key_state == R2D_SKELETON_EDITOR_KEY_CHANGED),
              "in animate mode, a drag of a vertex deforms the mesh with no key");
    EMBED_CALL(window_work.released, WorkCfg, .work = work, .frame = frame);
    (void)editor_stepped(key, path);
    // the edge of the selected mesh would cover the pixel
    setting_put(R2D_SKELETON_SETTING_HIGHLIGHT, 0);
    drawn(raster, work, frame, palette);
    const Rect box = arm_box(frame);
    cli_check(pixel_at(raster, arm_pixel(box, 5.3f), arm_row(box, 4.3f)) == 0xffff0000u,
              "the viewport shows the image on the new vertices");
    setting_put(R2D_SKELETON_SETTING_HIGHLIGHT, 1);
    drawn(raster, work, frame, palette);
    cli_check(pixel_at(raster, arm_pixel(box, 5.3f), arm_row(box, 4.3f)) != 0xffff0000u,
              "the edge of the selected mesh shows on the new vertices");
    cli_check((shown_read().vertex_deforms != NULL) && (shown_read().vertex_deforms[0] == 4ULL),
              "the vertex off its setup pose has a mark");
    (void)EMBED_CALL(window_work.press, WorkCfg, .work = work, .frame = frame, .index = R2D_SKELETONVIEW_VIEWPORT,
                     .x = arm_pixel(box, 4.0f), .y = arm_row(box, 0.0f), .mods = MOD_CONTROL, .clicks = 2u);
    EMBED_CALL(window_work.released, WorkCfg, .work = work, .frame = frame);
    drawn(raster, work, frame, palette);
    cli_check((shown_read().vertex_picks[0] == 0xbULL) &&
                  (pixel_at(raster, arm_pixel(box, 7.0f), arm_row(box, 7.0f)) == 0xffff69b4u),
              "Ctrl and a double press on a vertex that is not deformed select each such one, and the other is pink");
    (void)EMBED_CALL(window_work.press, WorkCfg, .work = work, .frame = frame, .index = R2D_SKELETONVIEW_VIEWPORT,
                     .x = arm_pixel(box, 7.0f), .y = arm_row(box, 7.0f), .mods = MOD_CONTROL, .clicks = 2u);
    EMBED_CALL(window_work.released, WorkCfg, .work = work, .frame = frame);
    cli_check(shown_read().vertex_picks[0] == 4ULL, "on a deformed vertex they select each deformed one");
    (void)k_typed(work, frame);
    (void)editor_stepped(key, path);
    cli_check(view_holds(key, "root.rotate(deg 0)\nroot.cloth.deform(flag offset 4)\nvertices 3 3\ntime 1\n") &&
                  (shown_read().tree[row].key_state == R2D_SKELETON_EDITOR_KEY_KEYED),
              "K keys the deform of the mesh");
    arm_undone(work, frame, key);
    (void)editor_stepped(key, path);
    (void)row_pressed(work, frame, REDDO2D_TREE_ATTACHMENT, "zone");
    (void)editor_stepped(key, path);
    (void)arm_pressed(work, frame, -4.0f, -4.0f, 0u);
    (void)arm_moved(work, frame, -4.0f, -2.0f);
    EMBED_CALL(window_work.released, WorkCfg, .work = work, .frame = frame);
    (void)k_typed(work, frame);
    cli_check(view_holds(key, "root.zone.deform(zone offset 5)\nvertices 2\n"),
              "a drag of a vertex of a boundingbox deforms it, and K keys it");
    arm_undone(work, frame, key);
    (void)editor_stepped(key, path);
    (void)row_pressed(work, frame, REDDO2D_TREE_ATTACHMENT, "flag");
    EMBED_CALL(r2d_skeleton_editor.picked, R2dSkeletonEditorCfg, .tool = REDDO2D_TOOL_TRANSLATE,
               .axes = REDDO2D_AXES_LOCAL);
    (void)editor_stepped(key, path);
    (void)arm_pressed(work, frame, 6.0f, -6.0f, 0u);
    (void)arm_moved(work, frame, 7.0f, -6.0f);
    (void)arm_moved(work, frame, 8.0f, -6.0f);
    EMBED_CALL(window_work.released, WorkCfg, .work = work, .frame = frame);
    (void)pressed(work, frame, R2D_SKELETONVIEW_ROW_BUTTONS + row);
    cli_check(view_holds(key, "root.cloth.deform(flag)\nvertices 2 0 2 0 2 0\nvertices 2\n") &&
                  view_holds(key, "mesh hull 4 width 8 height 8\n"),
              "Translate moves each vertex of the mesh, and the key button keys the change");
    EMBED_CALL(r2d_skeleton_editor.moded, R2dSkeletonEditorCfg, .mode = R2D_SKELETON_EDITOR_SETUP);
    (void)editor_stepped(key, path);
    cli_check(shown_read().vertex_deforms == NULL, "setup mode marks no vertex");
    EMBED_CALL(r2d_skeleton_editor.closed, R2dSkeletonEditorCfg, .key = key);
}

// the first key of the item `record` under the first bone of the Dopesheet selected alone
static void sheet_record_keyed(const char *record)
{
    if (shown_read().sheet[1].expanded == 0u)
    {
        EMBED_CALL(r2d_skeleton_sheet.expanded, R2dSkeletonEditorCfg, .at = 1u);
    }
    const R2dSkeletonEditorShown shown = shown_read();
    for (unsigned int row = 0u; row < shown.sheet_rows; row += 1u)
    {
        if ((shown.sheet[row].kind == REDDO2D_DOPESHEET_TIMELINE) &&
            EMBED_CALL(cellul.starts, CatenaFinitaCfg, .src = shown.sheet[row].record, .other = record,
                       .cap = REDDO2D_CHAIN_BYTES))
        {
            (void)EMBED_CALL(r2d_skeleton_sheet.keyed, R2dSkeletonEditorCfg, .at = shown.sheet[row].first);
            return;
        }
    }
}

// The deform key of the `boundingbox` copied, and pasted onto the path that the tree selects. The path takes its
// offsets, and the box has too few vertices for the offsets of the path
static void deform_paste_checked(Work *work, const WindowFrame *frame)
{
    file_written("skel/plait.skeleton", s_braid);
    char key_text[NAME_MAX_LEN];
    const char *const key = view_opened("skel/plait.skeleton", key_text);
    (void)EMBED_CALL(r2d_skeleton_editor.opened, R2dSkeletonEditorCfg, .key = key);
    baked("skel/plait.skeleton", s_braid, 1ULL);
    (void)editor_stepped(key, "skel/plait.skeleton");
    (void)pressed(work, frame, R2D_SKELETONVIEW_MODE + 1u);
    (void)loom_pressed(work, frame, REDDO2D_TREE_ATTACHMENT, "hit", 1u);
    sheet_record_keyed("root.hit");
    (void)key_typed(work, frame, "Mod+C");
    (void)loom_pressed(work, frame, REDDO2D_TREE_ATTACHMENT, "line", 1u);
    (void)EMBED_CALL(r2d_skeleton_sheet.framed, R2dSkeletonEditorCfg, .at = 1u);
    cli_check((key_typed(work, frame, "Mod+V") == (int)WORK_EDITED) &&
                  view_holds(key, "vertices 1 1\ntime 0.5\nroot.line.deform(line offset 4)\nvertices 1 1\nend\n"),
              "Ctrl+V puts a deform key onto the selected attachment");
    arm_undone(work, frame, key);
    cli_check(view_holds(key, s_braid), "one undo takes back the paste of the deform key");
    (void)loom_pressed(work, frame, REDDO2D_TREE_ATTACHMENT, "line", 1u);
    sheet_record_keyed("root.line");
    (void)key_typed(work, frame, "Mod+C");
    (void)loom_pressed(work, frame, REDDO2D_TREE_ATTACHMENT, "hit", 1u);
    cli_check((key_typed(work, frame, "Mod+V") == (int)WORK_TAKEN) && view_holds(key, s_braid),
              "a box with too few vertices takes no deform key of the path");
    EMBED_CALL(r2d_skeleton_editor.closed, R2dSkeletonEditorCfg, .key = key);
    view_ended(key);
}

// the line from 0 of the cursor of the text of the view `key`
static unsigned long long cursor_row(const char *key)
{
    Position cursor = {0ULL, 0ULL};
    (void)EMBED_CALL(view_cursor_table.cursor, ViewCursorCfg, .key = key, .cursor = &cursor);
    return cursor.line;
}

// 1 where the Dopesheet shows the bones of `names`, in that order, a space after each name
static int sheet_bones_shown(const char *names)
{
    const R2dSkeletonEditorShown shown = shown_read();
    char said[CHECK_COPY];
    VerbaLinea line = mmgr_line_over(said, sizeof(said));
    for (unsigned int row = 0u; row < shown.sheet_rows; row += 1u)
    {
        if (shown.sheet[row].kind == REDDO2D_DOPESHEET_RECORD)
        {
            (void)mmgr_line_put(&line, shown.sheet[row].name);
            (void)mmgr_line_put(&line, " ");
        }
    }
    return (mmgr_line_finish(&line) != 0ULL) &&
           EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = said, .other = names, .cap = sizeof(said));
}

// The rows of several selected bones. With none selected, each bone with keys has its row. Ctrl adds the row of a bone
// after the others, in the order of the selection. A `slot` and a constraint show their bone. The lock keeps the rows,
// and Select selects each bone on show. The Graph shows the same bones with their dots on
static void bone_rows_checked(Work *work, const WindowFrame *frame)
{
    static const char s_ladder[] = "skeleton ladder\n"
                                   "size 16 16\n"
                                   "fps 2\n"
                                   "bone root length 4\n"
                                   "bone root.low x 1 length 2\n"
                                   "bone root.mid x 2 length 2\n"
                                   "bone root.top x 3 length 2\n"
                                   "slot root.mid.step\n"
                                   "ik reach bones root.top target root.low\n"
                                   "animation climb\n"
                                   "time 0\n"
                                   "root.low.rotate(deg 0)\n"
                                   "root.mid.rotate(deg 0)\n"
                                   "root.mid.translate(px 0 0)\n"
                                   "root.top.rotate(deg 0)\n"
                                   "root.mid.step.rgba(ff0000ff)\n"
                                   "time 1\n"
                                   "root.mid.rotate(deg 9)\n"
                                   "end\n";
    file_written("skel/ladder.skeleton", s_ladder);
    char key_text[NAME_MAX_LEN];
    const char *const key = view_opened("skel/ladder.skeleton", key_text);
    (void)EMBED_CALL(r2d_skeleton_editor.opened, R2dSkeletonEditorCfg, .key = key);
    baked("skel/ladder.skeleton", s_ladder, 1ULL);
    (void)editor_stepped(key, "skel/ladder.skeleton");
    (void)pressed(work, frame, R2D_SKELETONVIEW_MODE + 1u);
    (void)editor_stepped(key, "skel/ladder.skeleton");
    cli_check(sheet_bones_shown("low mid top "), "with no selection, the Dopesheet shows each bone with keys");
    int name_x = 0;
    int name_y = 0;
    const unsigned long long row_kept = cursor_row(key);
    cli_check(part_found(work, frame, R2D_SKELETONVIEW_NAMES + 1u, &name_x, &name_y) &&
                  (key_pressed(work, frame, R2D_SKELETONVIEW_NAMES + 1u, name_x, name_y, 0u, 1u) == (int)WORK_TAKEN) &&
                  moved_to(work, frame, name_x, name_y + R2D_SKELETONVIEW_ROW, 0u) && sheet_bones_shown("mid low top "),
              "a drag of the name of a bone moves its row down");
    (void)moved_to(work, frame, name_x, name_y + (2 * R2D_SKELETONVIEW_ROW), 0u);
    EMBED_CALL(window_work.released, WorkCfg, .work = work, .frame = frame);
    (void)editor_stepped(key, "skel/ladder.skeleton");
    cli_check(sheet_bones_shown("mid top low ") && (cursor_row(key) == row_kept),
              "the release keeps the new order and selects no bone");
    bones_selected(work, frame, "top", "");
    (void)editor_stepped(key, "skel/ladder.skeleton");
    cli_check(sheet_bones_shown("top "), "a selected bone shows its row alone");
    bones_selected(work, frame, "top", "low");
    (void)editor_stepped(key, "skel/ladder.skeleton");
    cli_check(sheet_bones_shown("top low "),
              "Ctrl adds the row of a bone after the others, in the order of the selection");
    (void)part_found(work, frame, R2D_SKELETONVIEW_NAMES + 2u, &name_x, &name_y);
    (void)key_pressed(work, frame, R2D_SKELETONVIEW_NAMES + 2u, name_x, name_y, 0u, 1u);
    (void)moved_to(work, frame, name_x, name_y - R2D_SKELETONVIEW_ROW, 0u);
    const int up = sheet_bones_shown("low top ");
    (void)moved_to(work, frame, name_x, name_y, 0u);
    EMBED_CALL(window_work.released, WorkCfg, .work = work, .frame = frame);
    (void)editor_stepped(key, "skel/ladder.skeleton");
    cli_check(up && sheet_bones_shown("top low "), "a drag moves the row of a selected bone up and down");
    (void)pressed(work, frame, R2D_SKELETONVIEW_LOCKING);
    (void)loom_pressed(work, frame, REDDO2D_TREE_SLOT, "step", 1u);
    (void)editor_stepped(key, "skel/ladder.skeleton");
    cli_check(sheet_bones_shown("top low "), "the lock keeps the rows while the selection goes to a slot");
    cli_check((pressed(work, frame, R2D_SKELETONVIEW_LOCKING + 2u) == (int)WORK_CURSOR), "Select takes the press");
    (void)editor_stepped(key, "skel/ladder.skeleton");
    (void)pressed(work, frame, R2D_SKELETONVIEW_LOCKING);
    cli_check(sheet_bones_shown("top low "), "Select selects each bone on show, and so the unlocked rows stay");
    (void)loom_pressed(work, frame, REDDO2D_TREE_SLOT, "step", 1u);
    (void)editor_stepped(key, "skel/ladder.skeleton");
    cli_check(sheet_bones_shown("mid ") && (shown_read().sheet[1].keys == 4u), "a slot shows the row of its bone");
    (void)pressed(work, frame, R2D_SKELETONVIEW_MARKS + 1u);
    const R2dSkeletonEditorShown mid = shown_read();
    cli_check((mid.sheet_rows == 5u) && (mid.sheet[1].keys == 3u) &&
                  EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = mid.sheet[4].name, .other = "RGBA: step",
                             .cap = REDDO2D_CHAIN_BYTES),
              "the expanded bone keeps the keys that several rows have at one frame, and the slot has its row");
    (void)loom_pressed(work, frame, REDDO2D_TREE_CONSTRAINT, "reach", 1u);
    (void)editor_stepped(key, "skel/ladder.skeleton");
    cli_check(sheet_bones_shown("top "), "a constraint shows the row of its bone");
    (void)pressed(work, frame, R2D_SKELETONVIEW_TAB + R2D_SKELETON_EDITOR_GRAPH);
    bones_selected(work, frame, "top", "mid");
    (void)editor_stepped(key, "skel/ladder.skeleton");
    const R2dSkeletonEditorShown graph = shown_read();
    unsigned int records = 0u;
    int dotted = graph.graph_rows != 0u;
    for (unsigned int row = 0u; row < graph.graph_rows; row += 1u)
    {
        records += (graph.graph[row].kind == REDDO2D_DOPESHEET_RECORD) ? 1u : 0u;
        dotted = dotted && (graph.graph[row].shown != 0u);
    }
    cli_check((records == 2u) && dotted, "the Graph shows each selected bone, with the dot of each curve on");
    (void)pressed(work, frame, R2D_SKELETONVIEW_TAB + R2D_SKELETON_EDITOR_DOPESHEET);
    (void)pressed(work, frame, R2D_SKELETONVIEW_MODE);
    EMBED_CALL(window_work.released, WorkCfg, .work = work, .frame = frame);
    EMBED_CALL(r2d_skeleton_editor.closed, R2dSkeletonEditorCfg, .key = key);
    view_ended(key);
}

// the timelines whose dots are on in the Graph, a bit for each, and the row of the timeline `timeline` into `row_out`
static unsigned int graph_dots(unsigned int timeline, unsigned int *row_out)
{
    const R2dSkeletonEditorShown shown = shown_read();
    unsigned int dots = 0u;
    for (unsigned int row = 0u; row < shown.graph_rows; row += 1u)
    {
        const unsigned int line = shown.graph[row].timeline;
        const int own = line < 32u;
        dots |= (own && (shown.graph[row].shown != 0u)) ? (1u << line) : 0u;
        *row_out = (own && (line == timeline) && (shown.graph[row].part == 0u)) ? row : *row_out;
    }
    return dots;
}

// The dots of the Graph as in Spine. A press shows one property alone, with each of its curves. Ctrl or a right press
// adds a property
static void graph_dots_checked(Work *work, const WindowFrame *frame)
{
    static const char s_porch[] = "skeleton porch\nsize 32 32\nfps 10\nbone root length 10\n"
                                  "bone root.post length 8\nanimation sway\ntime 0\nroot.post.rotate(deg 0)\n"
                                  "root.post.translate(px 0 0)\nroot.post.scale(1 1)\ntime 1\n"
                                  "root.post.rotate(deg 9)\nroot.post.translate(px 3 5)\n"
                                  "root.post.scale(2 3)\ntime 2\nroot.post.rotate(deg 9)\nend\n";
    file_written("skel/porch.skeleton", s_porch);
    char key_text[NAME_MAX_LEN];
    const char *const key = view_opened("skel/porch.skeleton", key_text);
    (void)EMBED_CALL(r2d_skeleton_editor.opened, R2dSkeletonEditorCfg, .key = key);
    baked("skel/porch.skeleton", s_porch, 1ULL);
    (void)editor_stepped(key, "skel/porch.skeleton");
    (void)pressed(work, frame, R2D_SKELETONVIEW_MODE + 1u);
    (void)pressed(work, frame, R2D_SKELETONVIEW_TAB + R2D_SKELETON_EDITOR_GRAPH);
    bones_selected(work, frame, "post", "");
    (void)editor_stepped(key, "skel/porch.skeleton");
    const unsigned int rotate = 1u << REDDO2D_TIMELINE_ROTATE;
    const unsigned int translate = 1u << REDDO2D_TIMELINE_TRANSLATE;
    const unsigned int scale = 1u << REDDO2D_TIMELINE_SCALE;
    unsigned int row = 0u;
    unsigned int turn = 0u;
    const unsigned int every = graph_dots(REDDO2D_TIMELINE_TRANSLATE, &row);
    (void)graph_dots(REDDO2D_TIMELINE_ROTATE, &turn);
    int x = 0;
    int y = 0;
    cli_check((every == (rotate | translate | scale)) && (row != 0u) && (turn != 0u) &&
                  part_found(work, frame, R2D_SKELETONVIEW_CURVES + row, &x, &y) &&
                  !part_found(work, frame, R2D_SKELETONVIEW_CURVES + row + 1u, &x, &y),
              "a property with two curves has one name, and each dot of a selected bone is on");
    (void)pressed(work, frame, R2D_SKELETONVIEW_DOTS + row);
    EMBED_CALL(window_work.released, WorkCfg, .work = work, .frame = frame);
    cli_check((graph_dots(REDDO2D_TIMELINE_TRANSLATE, &row) == translate) && (shown_read().graph[row].shown == 1u) &&
                  (shown_read().graph[row + 1u].shown == 1u),
              "a press on a dot shows its property alone, with each curve");
    (void)pressed_with(work, frame, R2D_SKELETONVIEW_DOTS + turn, MOD_CONTROL);
    EMBED_CALL(window_work.released, WorkCfg, .work = work, .frame = frame);
    cli_check(graph_dots(REDDO2D_TIMELINE_TRANSLATE, &row) == (rotate | translate), "Ctrl adds a property");
    (void)right_pressed(work, frame, R2D_SKELETONVIEW_DOTS + row);
    EMBED_CALL(window_work.released, WorkCfg, .work = work, .frame = frame);
    cli_check(graph_dots(REDDO2D_TIMELINE_TRANSLATE, &row) == rotate,
              "a right press turns the dot of a property, and each other dot stays");
    (void)pressed(work, frame, R2D_SKELETONVIEW_TAB + R2D_SKELETON_EDITOR_DOPESHEET);
    EMBED_CALL(r2d_skeleton_sheet.expanded, R2dSkeletonEditorCfg, .at = 1u);
    const R2dSkeletonEditorShown sheet = shown_read();
    const R2dSkeletonSheetRow *const turned = &sheet.sheet[2];
    cli_check((sheet.sheet_rows == 5u) && (turned->timeline == REDDO2D_TIMELINE_ROTATE) && (turned->keys == 3u) &&
                  (sheet.keys[turned->first].joins == 1u) && (sheet.keys[turned->first + 1u].joins == 0u) &&
                  (sheet.keys[sheet.sheet[0].first].joins == 0u),
              "a line joins two keys of a property whose values change, and the overview has no line");
    (void)pressed(work, frame, R2D_SKELETONVIEW_MODE);
    EMBED_CALL(window_work.released, WorkCfg, .work = work, .frame = frame);
    EMBED_CALL(r2d_skeleton_editor.closed, R2dSkeletonEditorCfg, .key = key);
    view_ended(key);
}

// The pixels between the part `left` of the view and the part `right` after it, along the first row of `left`. 0 where
// one of them does not show
static int parts_apart(Work *work, const WindowFrame *frame, unsigned int left, unsigned int right)
{
    int from = 0;
    int row = 0;
    int to = 0;
    int other = 0;
    if (!part_found(work, frame, right, &to, &other) || !part_found(work, frame, left, &from, &row))
    {
        return 0;
    }
    while (part_looked(from, row) == left)
    {
        from += 1;
    }
    return to - from;
}

// The presses on the names of the rows. A name selects its item in the tree, Ctrl adds the item, and a right press on
// the name of a bone expands it. With the lock on, a press on a key selects the item of the key, and the key joins the
// selection of keys. In the Graph, a name selects its item too, and so does a right press on a key
static void row_items_checked(Work *work, const WindowFrame *frame)
{
    static const char s_trellis[] = "skeleton trellis\n"
                                    "size 16 16\n"
                                    "fps 2\n"
                                    "bone root length 4\n"
                                    "bone root.low x 1 length 2\n"
                                    "bone root.mid x 2 length 2\n"
                                    "slot root.mid.step\n"
                                    "ik reach bones root.mid target root.low\n"
                                    "animation climb\n"
                                    "time 0\n"
                                    "root.low.rotate(deg 0)\n"
                                    "root.mid.rotate(deg 0)\n"
                                    "root.mid.step.rgba(ff0000ff)\n"
                                    "reach.mix(0.5)\n"
                                    "time 1\n"
                                    "root.mid.rotate(deg 9)\n"
                                    "end\n";
    file_written("skel/trellis.skeleton", s_trellis);
    char key_text[NAME_MAX_LEN];
    const char *const key = view_opened("skel/trellis.skeleton", key_text);
    (void)EMBED_CALL(r2d_skeleton_editor.opened, R2dSkeletonEditorCfg, .key = key);
    baked("skel/trellis.skeleton", s_trellis, 1ULL);
    (void)editor_stepped(key, "skel/trellis.skeleton");
    (void)pressed(work, frame, R2D_SKELETONVIEW_MODE + 1u);
    (void)editor_stepped(key, "skel/trellis.skeleton");
    cli_check(parts_apart(work, frame, R2D_SKELETONVIEW_LOCKING + 3u, R2D_SKELETONVIEW_CURRENT) > R2D_SKELETONVIEW_PAD,
              "Current stands apart from Key shown in the bar");
    cli_check((right_pressed(work, frame, R2D_SKELETONVIEW_NAMES + 2u) == WORK_TAKEN) &&
                  (shown_read().sheet[2].expanded == 1u) && (shown_read().sheet_rows == 6u),
              "a right press on the name of a bone expands it");
    EMBED_CALL(window_work.released, WorkCfg, .work = work, .frame = frame);
    (void)pressed(work, frame, R2D_SKELETONVIEW_LOCKING);
    cli_check((pressed(work, frame, R2D_SKELETONVIEW_NAMES + 4u) == (int)WORK_CURSOR) && (cursor_row(key) == 6ULL),
              "a press on the name of a slot row selects the slot");
    (void)editor_stepped(key, "skel/trellis.skeleton");
    cli_check((pressed(work, frame, R2D_SKELETONVIEW_NAMES + 5u) == (int)WORK_CURSOR) && (cursor_row(key) == 7ULL),
              "a press on the name of a constraint row selects the constraint");
    (void)editor_stepped(key, "skel/trellis.skeleton");
    const R2dSkeletonEditorShown held = shown_read();
    const unsigned int turned = held.sheet[3].first + 1u;
    cli_check((pressed(work, frame, R2D_SKELETONVIEW_KEYS + turned) == (int)WORK_CURSOR) && (cursor_row(key) == 5ULL) &&
                  (shown_read().keys[turned].selected == 1u) && (shown_read().sheet_rows == 6u),
              "with the lock on, a press on a key selects the key and its bone, and the rows stay");
    EMBED_CALL(window_work.released, WorkCfg, .work = work, .frame = frame);
    (void)editor_stepped(key, "skel/trellis.skeleton");
    cli_check(shown_read().keys[turned].selected == 1u, "the key stays selected while its bone has the cursor");
    (void)name_clicked(work, frame, R2D_SKELETONVIEW_NAMES + 1u, 0u);
    (void)editor_stepped(key, "skel/trellis.skeleton");
    (void)name_clicked(work, frame, R2D_SKELETONVIEW_NAMES + 2u, MOD_CONTROL);
    (void)pressed(work, frame, R2D_SKELETONVIEW_LOCKING);
    (void)editor_stepped(key, "skel/trellis.skeleton");
    cli_check(sheet_bones_shown("low mid "), "a press with Ctrl on the name of a bone adds it to the selection");
    (void)name_clicked(work, frame, R2D_SKELETONVIEW_NAMES + 1u, 0u);
    (void)editor_stepped(key, "skel/trellis.skeleton");
    cli_check(sheet_bones_shown("low "), "unlocked, a press on the name of a bone leaves its row alone");
    cli_check((pressed(work, frame, R2D_SKELETONVIEW_NAMES) == (int)WORK_CURSOR) && (cursor_row(key) == 8ULL),
              "a press on the name of the animation selects the animation");
    (void)editor_stepped(key, "skel/trellis.skeleton");
    cli_check(sheet_bones_shown("low mid "), "with an animation as the selection, each bone has its row");
    (void)pressed(work, frame, R2D_SKELETONVIEW_TAB + R2D_SKELETON_EDITOR_GRAPH);
    (void)editor_stepped(key, "skel/trellis.skeleton");
    const R2dSkeletonEditorShown graph = shown_read();
    unsigned int mix = 0u;
    for (unsigned int row = 0u; row < graph.graph_rows; row += 1u)
    {
        mix = (graph.graph[row].item == 8u) ? row : mix;
    }
    cli_check((mix != 0u) && (pressed(work, frame, R2D_SKELETONVIEW_CURVES + mix) == (int)WORK_CURSOR) &&
                  (cursor_row(key) == 7ULL),
              "a press on a name of the Graph selects its item");
    (void)editor_stepped(key, "skel/trellis.skeleton");
    const R2dSkeletonEditorShown plotted = shown_read();
    unsigned int found = 0u;
    for (unsigned int row = 0u; row < plotted.graph_rows; row += 1u)
    {
        found = (plotted.graph[row].timeline == REDDO2D_TIMELINE_ROTATE) ? plotted.graph[row].first_key : found;
    }
    cli_check((right_pressed(work, frame, R2D_SKELETONVIEW_PLOT_KEYS + found + 1u) == WORK_CURSOR) &&
                  (cursor_row(key) == 5ULL),
              "a right press on a key of the Graph selects its bone");
    EMBED_CALL(window_work.released, WorkCfg, .work = work, .frame = frame);
    (void)pressed(work, frame, R2D_SKELETONVIEW_TAB + R2D_SKELETON_EDITOR_DOPESHEET);
    (void)pressed(work, frame, R2D_SKELETONVIEW_MODE);
    EMBED_CALL(window_work.released, WorkCfg, .work = work, .frame = frame);
    EMBED_CALL(r2d_skeleton_editor.closed, R2dSkeletonEditorCfg, .key = key);
    view_ended(key);
}

int program_main(int word_count, char **words)
{
    (void)word_count;
    (void)words;
    (void)pool_made(POOL_BYTES);
    ground_cleared();
    cli_check(EMBED_CALL(window_block_size.init, BlockSizeCfg, .pages = window_block_pages(),
                         .width = CLI_CHECK_MONITOR_WIDTH, .height = CLI_CHECK_MONITOR_HEIGHT),
              "the block is reserved for the monitor");
    char error_text[1024];
    VerbaLinea why = {error_text, sizeof(error_text), 0ULL};
    if (!EMBED_CALL(window_glyphs.init, GlyphsCfg, .faces = window_glyph_faces(), .err_msg = &why))
    {
        (void)mmgr_line_finish(&why);
        cli_check(0, error_text);
        return cli_on_check();
    }
    const Palette *const palette = EMBED_CALL(palette_scheme.palette, PaletteCfg, .scheme = SCHEME_DARK);
    WindowFrame frame = {0};
    EMBED_CALL(frame_scale.layout, FrameScaleCfg, .frame = &frame, .width = 1440u, .height = 920u, .scale = 100);
    Raster raster;
    cli_check(EMBED_CALL(block_raster.init, BlockRasterCfg, .raster = &raster, .width = 1440u, .height = 920u),
              "the raster is taken");
    cli_check_folder("skeleton_editor_tree", s_root);
    char skel[PATH_MAX_LEN];
    EMBED_CALL(root_internal.full, JupyterRootCtx, .root = s_root, .relative = "skel", .joined = skel);
    (void)EMBED_CALL(query_folder_context_internal.folder_init, QueryFolderContextCtx, .folder = skel);
    file_written("skel/dot.skeleton", s_square);
    file_written("skel/bad.skeleton", s_bad);
    char key_text[NAME_MAX_LEN];
    const char *const key = view_opened("skel/dot.skeleton", key_text);
    cli_check(EMBED_CALL(r2d_skeleton_editor.opened, R2dSkeletonEditorCfg, .key = key) &&
                  EMBED_CALL(r2d_skeleton_editor.is_open, R2dSkeletonEditorCfg, .key = key),
              "the tab opens as a skeleton");
    Work work;
    EMBED_CALL(window_work.init, WorkCfg, .work = &work);
    EMBED_CALL(window_work.open, WorkCfg, .work = &work, .table = r2d_skeletonview_work_table(), .frame = &frame);
    // the checks of a play step from frame to frame. The check of the Playback view plays between the frames
    EMBED_CALL(r2d_skeleton_playback.checked, R2dSkeletonEditorCfg, .at = R2D_SKELETON_PLAYBACK_INTERPOLATED);
    cli_check(shown_read().playback.checks == 0u, "Interpolated is on at the start, and a press turns it off");
    cli_check(!editor_stepped(key, "skel/dot.skeleton"), "before the bake the step reads no sheet");
    drawn(&raster, &work, &frame, palette);
    panels_checked(&work, &frame);
    const Rect box = box_placed(&frame);
    cli_check(pixel_at(&raster, box.x + 48, box.y + 48) == palette->well,
              "before the bake the viewport shows no frame");

    baked("skel/dot.skeleton", s_square, 1ULL);
    cli_check(editor_stepped(key, "skel/dot.skeleton"), "the step after the bake reads the setup pose");
    drawn(&raster, &work, &frame, palette);
    cli_check(pixel_at(&raster, box.x + 48, box.y + 48) == 0xffff0000u, "the frame draws in its red at the zoom of 8");
    // the bone runs from the middle of the box four units across, and its middle is two units in
    const int bone_x = box.x + 80;
    const int bone_y = box.y + 64;
    cli_check(pixel_at(&raster, bone_x, bone_y) == 0xff989898u, "the bone draws in the gray that Spine gives it");
    const ViewInput on_bone = {.type = VIEW_POSITION, .row = 5ULL, .column = 0ULL};
    view_input(key, &on_bone);
    drawn(&raster, &work, &frame, palette);
    cli_check(pixel_at(&raster, bone_x, bone_y) == palette->signal,
              "the bone whose statement holds the cursor draws in the signal color");
    const ViewInput off_bone = {.type = VIEW_POSITION, .row = 0ULL, .column = 0ULL};
    view_input(key, &off_bone);

    toolbar_checked(&raster, &work, &frame, palette);
    tree_checked(&raster, &work, &frame, palette, key);

    cli_check(EMBED_CALL(window_work.hit, WorkCfg, .work_read = &work, .frame = &frame, .x = bone_x, .y = bone_y + 2) ==
                  R2D_SKELETONVIEW_VIEWPORT,
              "a pixel of the viewport hits the viewport");
    cli_check(EMBED_CALL(window_work.press, WorkCfg, .work = &work, .frame = &frame, .index = R2D_SKELETONVIEW_VIEWPORT,
                         .x = bone_x, .y = bone_y + 2) == (int)WORK_CURSOR,
              "a press beside a bone takes the bone");
    Position cursor = {0ULL, 0ULL};
    (void)EMBED_CALL(view_cursor_table.cursor, ViewCursorCfg, .key = key, .cursor = &cursor);
    cli_check(cursor.line == 5ULL, "the press puts the cursor on the statement of the bone");
    drag_checked(&work, &frame, key, bone_x, bone_y + 2);
    cli_check(EMBED_CALL(window_work.press, WorkCfg, .work = &work, .frame = &frame, .index = R2D_SKELETONVIEW_VIEWPORT,
                         .x = bone_x, .y = bone_y + 40) == (int)WORK_TAKEN,
              "a press far from every bone takes none");
    EMBED_CALL(window_work.released, WorkCfg, .work = &work, .frame = &frame);
    cli_check(EMBED_CALL(window_work.key, WorkCfg, .work = &work, .frame = &frame, .name = "Backspace") &&
                  view_holds(key, "bone root length 4\n") &&
                  !EMBED_CALL(window_work.key, WorkCfg, .work = &work, .frame = &frame, .name = "Mod+Z") &&
                  EMBED_CALL(window_work.is_open, WorkCfg, .work_read = &work),
              "a key that edits a text does nothing, and another key passes on");
    animate_checked(&raster, &work, &frame, palette, key);
    pose_checked(&raster, &work, &frame, palette);
    vertices_checked(&raster, &work, &frame, palette);
    vertices_tooled_checked(&work, &frame);
    edit_path_checked(&work, &frame);
    edit_box_checked(&work, &frame);
    follow_checked(&work, &frame);
    new_box_checked(&work, &frame);
    deform_checked(&work, &frame);
    skin_checked(&work, &frame);
    link_checked(&work, &frame);
    skins_every_checked(&work, &frame);
    skins_keys_checked(&work, &frame);
    skin_names_checked(&raster, &work, &frame, palette);
    lists_checked(&work, &frame);
    playback_checked(&work, &frame);
    tint_checked(&work, &frame);
    ghosts_checked(&work, &frame);
    highlight_checked(&work, &frame);
    metrics_checked(&work, &frame);
    export_checked(&work, &frame);
    timeline_checked(&raster, &work, &frame, palette);
    audio_pane_checked(&raster, &work, &frame, palette);
    files_node_checked(&raster, &work, &frame, palette);
    files_dropped_checked(&work, &frame);
    folds_checked(&raster, &work, &frame, palette);
    parent_checked(&work, &frame);
    duplicate_checked(&work, &frame);
    resize_checked(&work, &frame);
    values_checked(&work, &frame);
    region_checked(&raster, &work, &frame, palette);
    vertices_values_checked(&work, &frame);
    compensate_checked(&work, &frame);
    selects_checked(&work, &frame);
    bones_checked(&work, &frame);
    items_checked(&work, &frame);
    drawing_checked(&work, &frame);
    weights_checked(&raster, &work, &frame, palette);
    slotted_checked(&work, &frame);
    tree_edit_checked(&work, &frame);
    rows_checked(&work, &frame);
    paste_checked(&work, &frame);
    pixels_checked(&work, &frame);
    options_checked(&work, &frame);
    unimaged_checked(&work, &frame);
    handles_checked(&work, &frame);
    camera_checked(&raster, &work, &frame, palette);
    bone_keys_checked(&raster, &work, &frame, palette);
    slot_keys_checked(&raster, &work, &frame, palette);
    draw_order_checked(&raster, &work, &frame, palette);
    events_checked(&raster, &work, &frame, palette);
    constraints_checked(&raster, &work, &frame, palette);
    simulate_checked(&raster, &work, &frame, palette);
    folders_checked(&raster, &work, &frame, palette);
    drawer_checked(&raster, &work, &frame, palette);
    wardrobe_checked(&raster, &work, &frame, palette);
    choose_checked(&raster, &work, &frame, palette);
    settings_checked(&raster, &work, &frame, palette);
    bone_shape_checked(&raster, &work, &frame, palette);
    dots_checked(&work, &frame);
    notes_checked(&raster, &work, &frame, palette);
    position_checked(&raster, &work, &frame, palette);
    warnings_checked(&raster, &work, &frame, palette);
    several_checked(&work, &frame);
    reset_checked(&work, &frame);
    sequences_checked(&raster, &work, &frame, palette);
    mesh_deform_checked(&raster, &work, &frame, palette);
    bone_parent_checked(&work, &frame);
    slot_parent_checked(&work, &frame);
    deform_paste_checked(&work, &frame);
    bone_rows_checked(&work, &frame);
    graph_dots_checked(&work, &frame);
    row_items_checked(&work, &frame);
    bone_split_checked(&work, &frame);
    bone_checked(&raster, &work, &frame, palette);
    outlines_checked(&raster, &work, &frame, palette);

    char bad_text[NAME_MAX_LEN];
    const char *const bad = view_opened("skel/bad.skeleton", bad_text);
    cli_check(EMBED_CALL(r2d_skeleton_editor.opened, R2dSkeletonEditorCfg, .key = bad), "a second tab opens as one");
    baked("skel/bad.skeleton", s_bad, 1ULL);
    (void)editor_stepped(bad, "skel/bad.skeleton");
    R2dSkeletonEditorShown shown;
    EMBED_CALL(r2d_skeleton_editor.view, R2dSkeletonEditorCfg, .shown_out = &shown);
    drawn(&raster, &work, &frame, palette);
    cli_check((shown.head->refusal_length != 0u) && (shown.rows == 0u) &&
                  (pixel_at(&raster, box.x + 48, box.y + 48) == palette->well),
              "a text that the read refuses shows its refusal in place of the frame, and no tree");
    EMBED_CALL(r2d_skeleton_editor.closed, R2dSkeletonEditorCfg, .key = bad);
    cli_check(!EMBED_CALL(r2d_skeleton_editor.is_open, R2dSkeletonEditorCfg, .key = bad) &&
                  EMBED_CALL(r2d_skeleton_editor.is_open, R2dSkeletonEditorCfg, .key = key),
              "a tab back to its text leaves the other open");
    EMBED_CALL(window_work.close, WorkCfg, .work = &work, .frame = &frame);

    raster.pixels = NULL;
    EMBED_CALL(window_glyphs.free, GlyphsCfg);
    EMBED_CALL(window_block_size.free, BlockSizeCfg);
    return cli_on_check();
}
