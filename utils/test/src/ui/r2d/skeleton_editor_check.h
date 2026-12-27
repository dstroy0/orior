// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// skeleton_editor_check.h: what the checks of the skeleton editor share. That is the room of a check, the skeletons
// that more than one of them opens, and the presses and the reads of the view
#ifndef SKELETON_EDITOR_CHECK_H
#define SKELETON_EDITOR_CHECK_H
#include "../../../../../includes/program/command_line/command_line.h"
#include "../../../../../includes/reddo/reddo2d/edit_tree.h"
#include "../../../../../includes/window/block.h"
#include "../../../../../includes/window/input_event.h"
#include "../../../../../includes/window/tree_rows.h"
#include "../../../../../ui/r2d/r2d.h"
#include "../../../../../ui/r2d/r2d_icons.h"
#include "../../../../../ui/r2d/r2d_text.h"
#include "../../../../../ui/r2d/skeleton/skeleton_editor.h"
#include "../../../../../ui/r2d/skeleton/skeleton_ground.h"
#include "../../../../../ui/r2d/view/consoleview.h"
#include "../../../../../ui/r2d/view/skeletonview.h"
#include "../../../../../ui/r2d/view/skeletonview_internal.h"
#include "../../../../../ui/r2d/view/viewpanels.h"
#include "../cli/cli_check.h"

// The view as one read of the editor gives it. The searches of the check find each part in it, and an input makes it
// old
EMBED_UNUSED static R2dSkeletonEditorShown s_looked_shown;

EMBED_UNUSED static SkeletonviewLaid s_looked_laid;

EMBED_UNUSED static WorkCfg s_looked;

// the view read for the calls of part_looked that follow, with no input between
EMBED_UNUSED static void view_looked(const Work *work, const WindowFrame *frame)
{
    s_looked = (WorkCfg){.work_read = work, .frame = frame, .rect = frame->editor, .table = work->open};
    EMBED_CALL(skeletonview_read, SkeletonviewCtx, .work = &s_looked, .shown_out = &s_looked_shown,
               .laid_out = &s_looked_laid);
}

// the part of the view at the place `x`, `y`, as window_work.hit answers it
EMBED_UNUSED static unsigned int part_looked(int x, int y)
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

EMBED_UNUSED static char s_root[PATH_MAX_LEN];

// a time past the delay of a drag in the tree, in milliseconds
#define DRAG_WAIT_MS 260ULL

// the file `relative` of the tree written with `text`
EMBED_UNUSED static void file_written(const char *relative, const char *text)
{
    char path[PATH_MAX_LEN];
    EMBED_CALL(root_internal.full, JupyterRootCtx, .root = s_root, .relative = relative, .joined = path);
    cli_check(EMBED_CALL(query_path_bytes_size_internal.file_write, QueryPathBytesSizeCtx, .path = path, .bytes = text,
                         .size = cellul.len(&(CatenaFinitaCfg){.src = text, .cap = 1ULL << 20u})),
              relative);
}

// The text `text` of the file `relative` baked by the bake `run`, as r2d bakes it. The window has no tree, and so the
// store names the file by `relative`
EMBED_UNUSED static void baked(const char *relative, const char *text, unsigned long long run)
{
    EMBED_CALL(r2d_sheets.baked, CliServersSheetsCfg, .path = relative, .text = text,
               .size = cellul.len(&(CatenaFinitaCfg){.src = text, .cap = 1ULL << 20u}), .run = run);
}

// the key of the view of the file `relative`, opened, into `key`, NAME_MAX_LEN bytes
EMBED_UNUSED static const char *view_opened(const char *relative, char *key)
{
    char why_text[ERR_MSG_MAX_LEN];
    VerbaLinea why = mmgr_line_over(why_text, EMBED_SIZEOF(why_text));
    const int opened =
        EMBED_CALL(r2d_text.opened, R2dTextCfg, .root = s_root, .path = relative, .key_out = key, .err_msg = &why);
    cli_check(opened, relative);
    return opened ? key : EMBED_NULL;
}

// the view `key` closed, which gives its place back
EMBED_UNUSED static void view_ended(const char *key)
{
    EMBED_CALL(r2d_text.closed, R2dTextCfg, .key = key);
}

// one undo in the text `key`
EMBED_UNUSED static void text_undone(const char *key)
{
    char why[ERR_MSG_MAX_LEN];
    VerbaLinea err_msg = mmgr_line_over(why, EMBED_SIZEOF(why));
    cli_check(EMBED_CALL(r2d_text.stepped, R2dTextCfg, .key = key, .name = "undo", .err_msg = &err_msg),
              "the text takes the undo");
}

// the cursor of the text `key` put at `place`
EMBED_UNUSED static void text_cursor_put(const char *key, Position place)
{
    cli_check(EMBED_CALL(r2d_text.placed, R2dTextCfg, .key = key, .from = place), "the text takes the cursor");
}

// the write `input` put into its text
EMBED_UNUSED static void text_replaced(const R2dTextCfg *input)
{
    cli_check(r2d_text.replaced(input), "the text takes the write");
}

// the bytes of a copy of the text of a view
#define CHECK_COPY 2048u

// the text of a view copied into the text of the context, cut at its room
EMBED_UNUSED static void text_copied(const EachTextLengthCfg *args)
{
    char *const out = (char *)args->context;
    const embed_word bytes = (args->length < (CHECK_COPY - 1u)) ? (embed_word)args->length : (CHECK_COPY - 1u);
    memor.cpy(&(MemoriaCfg){.dst = out, .src = args->text, .bytes = bytes});
    out[bytes] = '\0';
}

// whether the text of the view `key` holds `line`. The text clears first. Thus no text of an earlier read stays past
// the end of this one
EMBED_UNUSED static int view_holds(const char *key, const char *line)
{
    char text[CHECK_COPY];
    memor.set(&(MemoriaCfg){.dst = text, .val = 0, .bytes = EMBED_SIZEOF(text)});
    (void)EMBED_CALL(r2d_text.whole, R2dTextCfg, .key = key, .each = text_copied, .context = text);
    const embed_word length = cellul.len(&(CatenaFinitaCfg){.src = line, .cap = EMBED_SIZEOF(text)});
    return cellul.has(&(CatenaFinitaCfg){
        .src = text, .cap = EMBED_SIZEOF(text), .other = line, .other_cap = length + 1u, .other_len = length});
}

// the editor shown on the view `key` of the file `relative`, and stepped
EMBED_UNUSED static int editor_stepped(const char *key, const char *relative)
{
    EMBED_CALL(r2d_skeleton_editor.shown, R2dSkeletonEditorCfg, .key = key, .root = command_line_root(),
               .path = relative);
    return EMBED_CALL(r2d_skeleton_editor.step, R2dSkeletonEditorCfg, .key = key);
}

// the raster cleared and the view drawn over it
EMBED_UNUSED static void drawn(Raster *raster, const Work *work, const WindowFrame *frame, const Palette *palette)
{
    memor.set(&(MemoriaCfg){.dst = raster->pixels,
                            .val = 0,
                            .bytes = (unsigned long long)raster->width * raster->height * EMBED_SIZEOF(Color)});
    EMBED_CALL(window_work.draw, WorkCfg, .work_read = work, .frame = frame, .raster = raster, .palette = palette);
}

// the pixel at x, y of the raster, both inside it
EMBED_UNUSED static Color pixel_at(const Raster *raster, int x, int y)
{
    // the places of the check are inside the raster, and so not negative
    return raster->pixels[((unsigned int)y * raster->width) + (unsigned int)x];
}

// the body of the panel `panel` of the view, with the Animation panel in animate mode alone
EMBED_UNUSED static Rect panel_body(const WindowFrame *frame, unsigned int panel)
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
EMBED_UNUSED static Rect tree_body(const WindowFrame *frame)
{
    const Rect body = panel_body(frame, R2D_PANEL_HIERARCHY);
    return (Rect){body.x, body.y + R2D_SKELETONVIEW_ROW, body.width, body.height - R2D_SKELETONVIEW_ROW};
}

// the answer of a press on the part `index` of the view
EMBED_UNUSED static int pressed(Work *work, const WindowFrame *frame, unsigned int index)
{
    return EMBED_CALL(window_work.press, WorkCfg, .work = work, .frame = frame, .index = index);
}

// a press on the name `index` of a bone and its release, which selects the bone, with the modifier keys `mods`
EMBED_UNUSED static int name_clicked(Work *work, const WindowFrame *frame, unsigned int index, unsigned int mods)
{
    const int answer = EMBED_CALL(window_work.press, WorkCfg, .work = work, .frame = frame, .index = index,
                                  .mods = mods, .clicks = 1u);
    EMBED_CALL(window_work.released, WorkCfg, .work = work, .frame = frame);
    return answer == (int)WORK_TAKEN;
}

// what the editor shows
EMBED_UNUSED static R2dSkeletonEditorShown shown_read(void)
{
    R2dSkeletonEditorShown shown;
    EMBED_CALL(r2d_skeleton_editor.view, R2dSkeletonEditorCfg, .shown_out = &shown);
    return shown;
}

// the step of the editor at the time `now_ms`, and whether what it shows changed
EMBED_UNUSED static int stepped_at(const char *key, unsigned long long now_ms)
{
    return EMBED_CALL(r2d_skeleton_editor.step, R2dSkeletonEditorCfg, .key = key, .now_ms = now_ms);
}

// the time of a toast on show over, for a check that waits for another time
EMBED_UNUSED static void toast_gone(const char *key)
{
    (void)stepped_at(key, 1ULL);
    (void)stepped_at(key, 1ULL + R2D_SKELETON_TOAST_MS);
}

static unsigned int moved_to(Work *work, const WindowFrame *frame, int x, int y, unsigned int mods);

// whether `one` and `other` are less than a hundredth apart
EMBED_UNUSED static int near(float one, float other)
{
    return ((one - other) < 0.01f) && ((other - one) < 0.01f);
}

// the press `index` at the place `x`, `y`, with the modifier keys `mods` and `clicks` presses in a row
EMBED_UNUSED static int key_pressed(Work *work, const WindowFrame *frame, unsigned int index, int x, int y,
                                    unsigned int mods, unsigned int clicks)
{
    return EMBED_CALL(window_work.press, WorkCfg, .work = work, .frame = frame, .index = index, .x = x, .y = y,
                      .mods = mods, .clicks = clicks);
}

// the move of the pointer to the place `x`, `y` while a press holds, with the modifier keys `mods`
EMBED_UNUSED static unsigned int moved_to(Work *work, const WindowFrame *frame, int x, int y, unsigned int mods)
{
    return EMBED_CALL(window_work.moved, WorkCfg, .work = work, .frame = frame, .x = x, .y = y, .mods = mods);
}

// The press of the part `index` with the modifiers `mods`
EMBED_UNUSED static int pressed_with(Work *work, const WindowFrame *frame, unsigned int index, unsigned int mods)
{
    return EMBED_CALL(window_work.press, WorkCfg, .work = work, .frame = frame, .index = index, .mods = mods);
}

// the key `name` given to the view, with its answer
EMBED_UNUSED static int key_typed(Work *work, const WindowFrame *frame, const char *name)
{
    return EMBED_CALL(window_work.key, WorkCfg, .work = work, .frame = frame, .name = name);
}

// a view setting put on or off
EMBED_UNUSED static void setting_put(unsigned int at, int on)
{
    EMBED_CALL(r2d_skeleton_sheet.setting_set, R2dSkeletonEditorCfg, .at = at, .on = on);
}

// The room that can hold the part `index` of the view. The Hierarchy holds the parts of a row of the tree, and the
// Inspector holds the properties. The whole editor is the room of each other part
EMBED_UNUSED static Rect part_room(const WindowFrame *frame, unsigned int index)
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
    for (unsigned long long at = 0ULL; at < (EMBED_SIZEOF(firsts) / EMBED_SIZEOF(firsts[0])); at += 1ULL)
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
EMBED_UNUSED static int part_found(Work *work, const WindowFrame *frame, unsigned int index, int *x_out, int *y_out)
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

// The press of the right button at the part `index` of the view, found where it stands. The answer of the view
EMBED_UNUSED static unsigned int right_pressed(Work *work, const WindowFrame *frame, unsigned int index)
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
EMBED_UNUSED static int pane_shown(unsigned int pane)
{
    return shown_read().panes.pane[pane].open;
}

// `text` typed into the view, one byte
EMBED_UNUSED static int field_typed(Work *work, const WindowFrame *frame, const char *text)
{
    return EMBED_CALL(window_work.text, WorkCfg, .work = work, .frame = frame, .text = text,
                      .length = EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = text, .cap = R2D_SKELETON_MATH_BYTES));
}

// the state of the key button of the tool `tool` of edit.h
EMBED_UNUSED static unsigned int key_state(unsigned int tool)
{
    return shown_read().key_states[tool];
}

// K typed over the view
EMBED_UNUSED static int k_typed(Work *work, const WindowFrame *frame)
{
    return EMBED_CALL(window_work.text, WorkCfg, .work = work, .frame = frame, .text = "k", .length = 1ULL);
}

// A square with a straight path three units under the root, from six units left to six units right. A green
// `boundingbox` runs from seven units left to seven units right, between seven and five units over the root
EMBED_UNUSED static const char s_rope[] = "skeleton rope\n"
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

// the pixel of the place `units` of the pose across the box `box`, at the zoom of 8
EMBED_UNUSED static int arm_pixel(Rect box, float units)
{
    // a place of the arm is a few units, a few dozen pixels
    return box.x + 64 + (int)(units * 8.0f);
}

// the pixel of the place `units` of the pose down the box `box`, at the zoom of 8
EMBED_UNUSED static int arm_row(Rect box, float units)
{
    // a place of the arm is a few units, a few dozen pixels
    return box.y + 64 + (int)(units * 8.0f);
}

// The box of the frame in the viewport. In animate mode the Dopesheet takes its height at the foot, and the box stands
// in the middle of the rest
EMBED_UNUSED static Rect arm_box(const WindowFrame *frame)
{
    const Rect rect = panel_body(frame, R2D_PANEL_SCENE);
    const int width = rect.width;
    const int height = rect.height - R2D_SKELETONVIEW_TOOLBAR;
    return (Rect){rect.x + ((width - 128) / 2), rect.y + ((height - 128) / 2), 128, 128};
}

// the press of the viewport at the place x, y of the pose, with the keys `mods`
EMBED_UNUSED static unsigned int arm_pressed(Work *work, const WindowFrame *frame, float x, float y, unsigned int mods)
{
    const Rect box = arm_box(frame);
    // the answer of a press is a small count
    return (unsigned int)EMBED_CALL(window_work.press, WorkCfg, .work = work, .frame = frame,
                                    .index = R2D_SKELETONVIEW_VIEWPORT, .x = arm_pixel(box, x), .y = arm_row(box, y),
                                    .mods = mods);
}

// the move of the pointer to the place x, y of the pose
EMBED_UNUSED static unsigned int arm_moved(Work *work, const WindowFrame *frame, float x, float y)
{
    const Rect box = arm_box(frame);
    return moved_to(work, frame, arm_pixel(box, x), arm_row(box, y), 0u);
}

// the bits of the selected bones in the first word, or 0 where the selection is empty
EMBED_UNUSED static unsigned long long arm_picks(void)
{
    const R2dSkeletonEditorShown shown = shown_read();
    return (shown.bone_picks != EMBED_NULL) ? shown.bone_picks[0] : 0ULL;
}

// one undo in the view `key`, after the release of the press
EMBED_UNUSED static void arm_undone(Work *work, const WindowFrame *frame, const char *key)
{
    EMBED_CALL(window_work.released, WorkCfg, .work = work, .frame = frame);
    text_undone(key);
    (void)EMBED_CALL(r2d_skeleton_editor.step, R2dSkeletonEditorCfg, .key = key);
}

// the row of the tree of the kind `kind` whose name is `name`, or the count of the rows where none is
EMBED_UNUSED static unsigned int tree_row_found(unsigned int kind, const char *name)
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

// the count of the rows of the tree of the kind `kind` named `name`
EMBED_UNUSED static unsigned int tree_rows_counted(unsigned int kind, const char *name)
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

// 1 where the number field `at` of the toolbar shows `text`
EMBED_UNUSED static int value_is(unsigned int at, const char *text)
{
    const R2dSkeletonEditorShown shown = shown_read();
    return (shown.values[at] != EMBED_NULL) &&
           (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = shown.values[at], .other = text,
                       .cap = R2D_SKELETON_FIELD_BYTES) != EMBED_FALSE);
}

// the row `row` pressed with Ctrl
EMBED_UNUSED static void row_added(Work *work, const WindowFrame *frame, unsigned int row)
{
    (void)EMBED_CALL(window_work.press, WorkCfg, .work = work, .frame = frame, .index = R2D_SKELETONVIEW_ROWS + row,
                     .mods = MOD_CONTROL);
}

// the row of the kind `kind` with the name `name` pressed, `clicks` times
EMBED_UNUSED static int loom_pressed(Work *work, const WindowFrame *frame, unsigned int kind, const char *name,
                                     unsigned int clicks)
{
    const int pressed_once = key_pressed(work, frame, R2D_SKELETONVIEW_ROWS + tree_row_found(kind, name), 0, 0, 0u, 1u);
    EMBED_CALL(window_work.released, WorkCfg, .work = work, .frame = frame);
    return (clicks < 2u)
               ? pressed_once
               : key_pressed(work, frame, R2D_SKELETONVIEW_ROWS + tree_row_found(kind, name), 0, 0, 0u, clicks);
}

// 1 where the pane of the edit `action` is open with the name `name` in its title
EMBED_UNUSED static int loom_asks(unsigned int action, const char *name)
{
    const R2dSkeletonEditorShown shown = shown_read();
    return (shown.tree_edit.action == action) &&
           (cellul.eq(&(CatenaFinitaCfg){.src = shown.tree_edit.name, .other = name, .cap = REDDO2D_CHAIN_BYTES}) !=
            EMBED_FALSE);
}

// 1 where the row of the kind `kind` with the name `name` is in the selection
EMBED_UNUSED static int tidy_held(unsigned int kind, const char *name)
{
    const unsigned int row = tree_row_found(kind, name);
    const R2dSkeletonEditorShown shown = shown_read();
    return (row < shown.rows) && (shown.tree[row].selected != 0u);
}

// the row of the kind `kind` with the name `name` pressed with the modifiers `mods`
EMBED_UNUSED static int tidy_pressed(Work *work, const WindowFrame *frame, unsigned int kind, const char *name,
                                     unsigned int mods)
{
    const int answer = key_pressed(work, frame, R2D_SKELETONVIEW_ROWS + tree_row_found(kind, name), 0, 0, mods, 1u);
    EMBED_CALL(window_work.released, WorkCfg, .work = work, .frame = frame);
    return answer;
}

// 1 where the row of `name` is on show in the tree, under no closed row
EMBED_UNUSED static int tidy_seen(unsigned int kind, const char *name)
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
EMBED_UNUSED static int tidy_led(unsigned int kind, const char *name)
{
    return tidy_held(kind, name) || (shown_read().picked_row == tree_row_found(kind, name));
}

// a press of the right button on the part `index`
EMBED_UNUSED static unsigned int tidy_right_pressed(Work *work, const WindowFrame *frame, unsigned int index)
{
    const unsigned int answer =
        EMBED_CALL(window_work.right_press, WorkCfg, .work = work, .frame = frame, .index = index);
    EMBED_CALL(window_work.released, WorkCfg, .work = work, .frame = frame);
    return answer;
}

// a press on the button `at` of the top of the tree, `clicks` presses in a row
EMBED_UNUSED static void bar_pressed(Work *work, const WindowFrame *frame, unsigned int at, unsigned int clicks)
{
    (void)key_pressed(work, frame, R2D_SKELETONVIEW_TREE_BAR + at, 0, 0, 0u, clicks);
    EMBED_CALL(window_work.released, WorkCfg, .work = work, .frame = frame);
}

// the bits of the slots with a selected attachment
EMBED_UNUSED static unsigned long long slot_picks(void)
{
    const R2dSkeletonEditorShown shown = shown_read();
    return (shown.slot_picks != EMBED_NULL) ? shown.slot_picks[0] : 0ULL;
}

// the pointer moved to the place x, y of the pose with no press
EMBED_UNUSED static void arm_pointed(Work *work, const WindowFrame *frame, float x, float y)
{
    const Rect box = arm_box(frame);
    EMBED_CALL(window_work.pointed, WorkCfg, .work = work, .frame = frame, .x = arm_pixel(box, x),
               .y = arm_row(box, y));
}

// the checkers and the gradient of the background clear, so that the checks find the plain well
EMBED_UNUSED static void ground_cleared(void)
{
    for (unsigned int at = R2D_SKELETON_GROUND_CHECKERS; at < R2D_SKELETON_GROUNDS; at += 1u)
    {
        (void)EMBED_CALL(r2d_skeleton_ground.put, R2dSkeletonGroundCfg, .at = at, .text = "00000000", .length = 8ULL);
    }
}

// the thing of the row `name` of the kind `kind` alone in the selection, and then the row `other` with it where it is
// not EMBED_NULL
EMBED_UNUSED static void rows_picked(Work *work, const WindowFrame *frame, unsigned int kind, const char *name,
                                     const char *other)
{
    (void)pressed(work, frame, R2D_SKELETONVIEW_ROWS + tree_row_found(kind, name));
    if (other != EMBED_NULL)
    {
        row_added(work, frame, tree_row_found(kind, other));
    }
}

// A press at one place of the pose, a move to another and the release, with the modifier keys `mods`
EMBED_UNUSED static void items_boxed(Work *work, const WindowFrame *frame, const float *places, unsigned int mods)
{
    (void)arm_pressed(work, frame, places[0], places[1], mods);
    (void)arm_moved(work, frame, places[2], places[3]);
    EMBED_CALL(window_work.released, WorkCfg, .work = work, .frame = frame);
}

// a press and its release on the part `at` of the pane `pane`, with `clicks` presses in a row
EMBED_UNUSED static int list_pressed(Work *work, const WindowFrame *frame, unsigned int part, unsigned int clicks)
{
    const int answer = key_pressed(work, frame, part, 0, 0, 0u, clicks);
    EMBED_CALL(window_work.released, WorkCfg, .work = work, .frame = frame);
    return answer;
}

// 1 where the entry `entry` of the list `list` is the row of the tree named `name`
EMBED_UNUSED static int list_holds(unsigned int list, unsigned int entry, const char *name)
{
    const R2dSkeletonEditorShown shown = shown_read();
    const unsigned int row = shown.lists.rows[list][entry];
    return (row < shown.rows) && EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = shown.tree[row].name, .other = name,
                                            .cap = REDDO2D_CHAIN_BYTES);
}

// the row `from` of the tree dragged to the place `x`, `y` of the view and dropped there
EMBED_UNUSED static void file_dragged(Work *work, const WindowFrame *frame, unsigned int from, int x, int y)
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
EMBED_UNUSED static void file_dropped(Work *work, const WindowFrame *frame, unsigned int from, unsigned int to)
{
    int x = 0;
    int y = 0;
    cli_check(part_found(work, frame, R2D_SKELETONVIEW_ROWS + to, &x, &y), "the row of the drop shows");
    file_dragged(work, frame, from, x, y);
}

// the row of the properties of the constraint on show whose label is `label`, or the count of the rows
EMBED_UNUSED static unsigned int constraint_row(const char *label)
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
EMBED_UNUSED static int constraint_shows(const char *label, const char *text)
{
    const R2dSkeletonEditorShown shown = shown_read();
    const unsigned int at = constraint_row(label);
    return (at < shown.constraint.rows) && EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = shown.constraint.row[at].text,
                                                      .other = text, .cap = REDDO2D_CHAIN_BYTES);
}

// a press on the part `part` of the row with the label `label`
EMBED_UNUSED static int constraint_pressed(Work *work, const WindowFrame *frame, const char *label, unsigned int part)
{
    const int answer = pressed(
        work, frame, R2D_SKELETONVIEW_CONSTRAINT + (constraint_row(label) * R2D_SKELETONVIEW_CONSTRAINT_PARTS) + part);
    EMBED_CALL(window_work.released, WorkCfg, .work = work, .frame = frame);
    return answer;
}

// the text `text` typed into the field of the row with the label `label`, and put
EMBED_UNUSED static int constraint_typed(Work *work, const WindowFrame *frame, const char *label, const char *text)
{
    (void)constraint_pressed(work, frame, label, 0u);
    (void)field_typed(work, frame, text);
    return key_typed(work, frame, "Enter");
}

// the bones of the rows `first` and `second` selected with presses in the tree, `second` empty for the first alone
EMBED_UNUSED static void bones_selected(Work *work, const WindowFrame *frame, const char *first, const char *second)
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
EMBED_UNUSED static int row_pressed(Work *work, const WindowFrame *frame, unsigned int kind, const char *name)
{
    const int answer = pressed(work, frame, R2D_SKELETONVIEW_ROWS + tree_row_found(kind, name));
    EMBED_CALL(window_work.released, WorkCfg, .work = work, .frame = frame);
    return answer;
}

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

// what each check of the skeleton editor needs: the frame and the raster of a window, the palette, and the work
typedef struct
{
    WindowFrame frame;
    Raster raster;
    const Palette *palette;
    Work work;
} CheckRoom;

// the room of the check of the name `tree`, whose files go under a folder of that name. 1, or 0 where the faces do not
// read
EMBED_UNUSED static int room_begun(CheckRoom *room, const char *tree)
{
    (void)pool_made(POOL_BYTES);
    ground_cleared();
    cli_check(EMBED_CALL(window_block_size.init, BlockSizeCfg, .pages = window_block_pages(),
                         .width = CLI_CHECK_MONITOR_WIDTH, .height = CLI_CHECK_MONITOR_HEIGHT),
              "the block is reserved for the monitor");
    char error_text[1024];
    VerbaLinea why = mmgr_line_over(error_text, EMBED_SIZEOF(error_text));
    if (!EMBED_CALL(window_glyphs.init, GlyphsCfg, .faces = window_glyph_faces(), .err_msg = &why))
    {
        (void)mmgr_line_finish(&why);
        cli_check(0, error_text);
        return 0;
    }
    room->palette = EMBED_CALL(palette_scheme.palette, PaletteCfg, .scheme = SCHEME_DARK);
    EMBED_CALL(frame_scale.layout, FrameScaleCfg, .frame = &room->frame, .width = 1440u, .height = 920u, .scale = 100);
    cli_check(EMBED_CALL(block_raster.init, BlockRasterCfg, .raster = &room->raster, .width = 1440u, .height = 920u),
              "the raster is taken");
    cli_check_folder(tree, s_root);
    char skel[PATH_MAX_LEN];
    EMBED_CALL(root_internal.full, JupyterRootCtx, .root = s_root, .relative = "skel", .joined = skel);
    (void)EMBED_CALL(query_folder_context_internal.folder_init, QueryFolderContextCtx, .folder = skel);
    EMBED_CALL(window_work.init, WorkCfg, .work = &room->work);
    EMBED_CALL(window_work.open, WorkCfg, .work = &room->work, .table = r2d_skeletonview_work_table(),
               .frame = &room->frame);
    // the checks of a play step from frame to frame. The check of the Playback view plays between the frames
    EMBED_CALL(r2d_skeleton_playback.checked, R2dSkeletonEditorCfg, .at = R2D_SKELETON_PLAYBACK_INTERPOLATED);
    return 1;
}

// the room given back, and the exit code of the check
EMBED_UNUSED static int room_ended(CheckRoom *room)
{
    EMBED_CALL(window_work.close, WorkCfg, .work = &room->work, .frame = &room->frame);
    room->raster.pixels = EMBED_NULL;
    EMBED_CALL(window_glyphs.free, GlyphsCfg);
    EMBED_CALL(window_block_size.free, BlockSizeCfg);
    return cli_on_check();
}

#endif
