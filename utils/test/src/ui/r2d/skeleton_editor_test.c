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
#include "skeleton_editor_check.h"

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
    const Position on_bone = {5ULL, 0ULL};
    text_cursor_put(key, on_bone);
    drawn(raster, work, frame, palette);
    cli_check((pixel_at(raster, tree_x + rect.width - 2, row_y) == palette->selection_idle) &&
                  (pixel_at(raster, tree_x + rect.width - 2, row_y + R2D_SKELETONVIEW_ROW) == palette->surface),
              "the row whose statement holds the cursor stands on the ground of a current row");
    Position cursor = {0ULL, 0ULL};
    cli_check((EMBED_CALL(window_work.press, WorkCfg, .work = work, .frame = frame,
                          .index = R2D_SKELETONVIEW_ROWS + 1u) == (int)WORK_CURSOR) &&
                  EMBED_CALL(r2d_text.cursor, R2dTextCfg, .key = key, .cursor = &cursor) && (cursor.line == 6ULL),
              "a press on the row of the slot puts the cursor on its statement");
    cli_check((EMBED_CALL(window_work.press, WorkCfg, .work = work, .frame = frame,
                          .index = R2D_SKELETONVIEW_ROWS + 3u) == (int)WORK_CURSOR) &&
                  (EMBED_CALL(window_work.press, WorkCfg, .work = work, .frame = frame,
                              .index = R2D_SKELETONVIEW_ROWS + 13u) == (int)WORK_TAKEN),
              "a press on a group with no records ends the selection, and one past the last row takes nothing");
    (void)EMBED_CALL(window_work.wheel, WorkCfg, .work = work, .frame = frame, .x = tree_x + 20, .y = row_y, .rows = 3);
    cli_check(work->scroll == 0u, "a tree whose rows all show does not scroll");
    const Position off_bone = {0ULL, 0ULL};
    text_cursor_put(key, off_bone);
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
    text_undone(key);
    cli_check(view_holds(key, "bone root length 4\n"), "one undo takes back the whole drag");
}

// the toolbar with the setting `at` at `value`, laid in a Scene `width` wide
static SkeletonviewLaid toolbar_laid(const Work *work, const WindowFrame *frame, unsigned int at, unsigned int value,
                                     int width)
{
    EMBED_CALL(r2d_skeleton_size.put, R2dSkeletonSizeCfg, .at = at, .value = value);
    view_looked(work, frame);
    SkeletonviewLaid laid = s_looked_laid;
    laid.bar.width = width;
    EMBED_CALL(skeletonview_rows_laid, SkeletonviewCtx, .work = &s_looked, .shown = &s_looked_shown, .laid_out = &laid);
    EMBED_CALL(r2d_skeleton_size.put, R2dSkeletonSizeCfg, .at = at, .value = 0u);
    return laid;
}

// Toolbar position moves each part of the toolbar by one distance, half the room for the center and all of it for the
// right. Toolbar text labels hides the labels, and Automatic hides them where the toolbar does not fit with them
static void toolbar_settings_checked(const Work *work, const WindowFrame *frame)
{
    const int wide = 3000;
    const int narrow = 200;
    const SkeletonviewLaid left = toolbar_laid(work, frame, R2D_SKELETON_SIZE_TOOLBAR, 0u, wide);
    const SkeletonviewLaid center = toolbar_laid(work, frame, R2D_SKELETON_SIZE_TOOLBAR, 1u, wide);
    const SkeletonviewLaid right = toolbar_laid(work, frame, R2D_SKELETON_SIZE_TOOLBAR, 2u, wide);
    const int whole = right.posing.x - left.posing.x;
    const int half = center.posing.x - left.posing.x;
    const Rect last = right.automatic;
    cli_check((whole > 0) && (half == (whole / 2)) &&
                  ((last.x + last.width + R2D_SKELETONVIEW_PAD) == (right.bar.x + right.bar.width)),
              "the toolbar stands at the left, in the center or at the right of its row");
    cli_check(((right.words[R2D_SKELETONVIEW_TOOLS].x - left.words[R2D_SKELETONVIEW_TOOLS].x) == whole) &&
                  ((right.values[1].x - left.values[1].x) == whole) &&
                  ((right.weighing.x - left.weighing.x) == whole) &&
                  ((right.compensating[0].x - left.compensating[0].x) == whole),
              "the tools, the number fields, the axes and Compensation move as one");
    const SkeletonviewLaid hidden =
        toolbar_laid(work, frame, R2D_SKELETON_SIZE_LABELS, R2D_SKELETON_LABELS_HIDDEN, wide);
    const SkeletonviewLaid shown =
        toolbar_laid(work, frame, R2D_SKELETON_SIZE_LABELS, R2D_SKELETON_LABELS_SHOWN, narrow);
    const SkeletonviewLaid tight =
        toolbar_laid(work, frame, R2D_SKELETON_SIZE_LABELS, R2D_SKELETON_LABELS_AUTOMATIC, narrow);
    cli_check(left.labels && !hidden.labels && (hidden.posing.width == hidden.posing.height) &&
                  (hidden.words[0].width == hidden.words[0].height) && (left.words[0].width > hidden.words[0].width),
              "with its label hidden, a tool is the square of its icon");
    cli_check(shown.labels && !tight.labels, "Automatic hides the labels where the toolbar does not fit with them");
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
                  EMBED_CALL(r2d_text.cursor, R2dTextCfg, .key = key, .cursor = &cursor) && (cursor.line == 16ULL),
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
                  EMBED_CALL(r2d_text.cursor, R2dTextCfg, .key = key, .cursor = &cursor) && (cursor.line == 5ULL),
              "a press on the name Rotate picks Rotate and selects the bone");
    cli_check(name_clicked(work, frame, R2D_SKELETONVIEW_NAMES + 1u, 0u) &&
                  EMBED_CALL(r2d_text.cursor, R2dTextCfg, .key = key, .cursor = &cursor) && (cursor.line == 5ULL),
              "a press on the name of the bone puts the cursor on its statement");
    (void)pressed(work, frame, R2D_SKELETONVIEW_MARKS + 1u);
    cli_check((shown_read().sheet_rows == 2u) && (pressed(work, frame, R2D_SKELETONVIEW_SHEET) == (int)WORK_TAKEN),
              "the mark collapses the bone again, and a press on empty room takes nothing");
    EMBED_CALL(r2d_skeleton_editor.picked, R2dSkeletonEditorCfg, .tool = 1u, .axes = 2u);
    (void)EMBED_CALL(r2d_skeleton_sheet.framed, R2dSkeletonEditorCfg, .at = 0u);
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

// the release of the press, then one undo in the view `key` and a step of the editor. 1 where the text of the animation
// is as it was
static int undone(Work *work, const WindowFrame *frame, const char *key)
{
    EMBED_CALL(window_work.released, WorkCfg, .work = work, .frame = frame);
    text_undone(key);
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
    const R2dTextCfg curved = {.key = key,
                               .text = s_bezier,
                               .length = EMBED_SIZEOF(s_bezier) - 1u,
                               .from = {13ULL, 0ULL},
                               .to = {14ULL, 0ULL}};
    text_replaced(&curved);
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
    text_undone(key);
    (void)EMBED_CALL(r2d_skeleton_editor.step, R2dSkeletonEditorCfg, .key = key);
    cli_check(view_holds(key, "time 0 curve bezier 0.25 0 0.75 1\nroot.rotate(deg 0)\ntime 1\n"),
              "one undo takes back the drag of the handle");
    cli_check((key_pressed(work, frame, handles, out_x, out_y, MOD_ALT, 1u) == (int)WORK_TAKEN) &&
                  (moved_to(work, frame, out_x, out_y - 20, 0u) == WORK_EDITED) &&
                  view_holds(key, " 0.75 180 separate\ntime 1\n"),
              "Alt at the press on a handle makes its key separate, as in Spine");
    EMBED_CALL(window_work.released, WorkCfg, .work = work, .frame = frame);
    text_undone(key);
    (void)EMBED_CALL(r2d_skeleton_editor.step, R2dSkeletonEditorCfg, .key = key);
    cli_check((key_pressed(work, frame, handles, out_x, out_y, 0u, 1u) == (int)WORK_TAKEN) &&
                  (moved_to(work, frame, out_x + 20, out_y - 20, MOD_SHIFT) == WORK_EDITED) &&
                  (shown_read().graph_keys[first].handles[0] > 0.52f) &&
                  near(shown_read().graph_keys[first].handles[1], 0.0f),
              "Shift holds the handle on its line through its key, and changes its length alone");
    EMBED_CALL(window_work.released, WorkCfg, .work = work, .frame = frame);
    text_undone(key);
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
    text_undone(key);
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
    text_undone(key);
    text_undone(key);
    cli_check(undone(work, frame, key), "three undos take back the three curves");
    (void)EMBED_CALL(r2d_skeleton_graph.keyed, R2dSkeletonEditorCfg, .at = first + 1u);
    cli_check(
        curve_buttoned(work, frame, key, REDDO2D_CURVE_STEPPED, "time 0\nroot.rotate(deg 0) curve stepped\ntime 1\n"),
        "with the last key as the selection, a curve button changes the curve before it");
    cli_check(undone(work, frame, key), "one undo takes back the curve before the last key");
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
    text_undone(key);
    text_undone(key);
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
    const R2dTextCfg curved = {.key = key,
                               .text = s_bezier,
                               .length = EMBED_SIZEOF(s_bezier) - 1u,
                               .from = {13ULL, 0ULL},
                               .to = {14ULL, 0ULL}};
    text_replaced(&curved);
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
    text_undone(key);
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
    text_undone(key);
    text_undone(key);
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
    const Position on_bone = {5ULL, 0ULL};
    text_cursor_put(key, on_bone);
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
    const Position on_bone = {5ULL, 0ULL};
    const Position on_slot = {6ULL, 0ULL};
    const Position on_head = {0ULL, 0ULL};
    text_cursor_put(key, on_bone);
    (void)EMBED_CALL(r2d_skeleton_editor.step, R2dSkeletonEditorCfg, .key = key);
    cli_check((found == 15u) && !shown_read().locked && (shown_read().graph_rows == 3u),
              "the bar holds Lock, Refresh, Select and Key shown, and the Graph shows the bone of the cursor");
    cli_check((pressed(work, frame, R2D_SKELETONVIEW_LOCKING) == (int)WORK_TAKEN) && shown_read().locked,
              "a press on the lock locks the Graph");
    text_cursor_put(key, on_slot);
    (void)EMBED_CALL(r2d_skeleton_editor.step, R2dSkeletonEditorCfg, .key = key);
    cli_check(shown_read().graph_rows == 3u, "the lock keeps the bone while the cursor is on the slot");
    cli_check((pressed(work, frame, R2D_SKELETONVIEW_LOCKING + 1u) == (int)WORK_TAKEN) &&
                  (shown_read().graph_rows == 3u) && shown_read().locked,
              "Refresh shows the bone of the slot of the cursor, and the lock stays");
    text_cursor_put(key, on_bone);
    (void)EMBED_CALL(r2d_skeleton_editor.step, R2dSkeletonEditorCfg, .key = key);

    cli_check((pressed(work, frame, R2D_SKELETONVIEW_LOCKING + 1u) == (int)WORK_TAKEN) &&
                  (shown_read().graph_rows == 3u),
              "Refresh shows the bone of the cursor");
    text_cursor_put(key, on_head);
    (void)EMBED_CALL(r2d_skeleton_editor.step, R2dSkeletonEditorCfg, .key = key);
    Position cursor = {0ULL, 0ULL};
    cli_check((pressed(work, frame, R2D_SKELETONVIEW_LOCKING + 2u) == (int)WORK_CURSOR) &&
                  EMBED_CALL(r2d_text.cursor, R2dTextCfg, .key = key, .cursor = &cursor) && (cursor.line == 5ULL),
              "Select puts the cursor on the statement of the bone on show");
    cli_check((pressed(work, frame, R2D_SKELETONVIEW_LOCKING) == (int)WORK_TAKEN) && !shown_read().locked &&
                  (shown_read().graph_rows == 3u),
              "a second press on the lock unlocks the Graph, which follows the cursor on the bone");
}

// Key Shown Hold with a stepped curve from the first key of rotate. The new key at frame 1 has the value of that key,
// and the curve between the two is then linear. With a linear curve the new key has a value of its own, and the first
// key stays. One undo takes back each
static void key_shown_hold_checked(const char *key)
{
    static const char s_stepped[] = " curve stepped";
    const Position end = {13ULL, 6ULL};
    cli_check((EMBED_CALL(r2d_skeleton_key.shown_hold, R2dSkeletonEditorCfg, .key = key) == 1) &&
                  view_holds(key, "time 0\nroot.rotate(deg 0)\ntime 0.5\nroot.rotate(deg 90)\ntime 1\n"),
              "Key Shown Hold with another value is Key shown");
    text_undone(key);
    text_replaced(
        &(R2dTextCfg){.key = key, .text = s_stepped, .length = EMBED_SIZEOF(s_stepped) - 1u, .from = end, .to = end});
    (void)EMBED_CALL(r2d_skeleton_editor.step, R2dSkeletonEditorCfg, .key = key);
    (void)EMBED_CALL(r2d_skeleton_sheet.framed, R2dSkeletonEditorCfg, .at = 1u);
    cli_check((EMBED_CALL(r2d_skeleton_key.shown_hold, R2dSkeletonEditorCfg, .key = key) == 1) &&
                  view_holds(key, "time 0 curve stepped\nroot.rotate(deg 0) curve linear\ntime 0.5"),
              "Key Shown Hold with the value of the key before it makes the curve from that key linear");
    text_undone(key);
    cli_check(view_holds(key, "time 0 curve stepped\nroot.rotate(deg 0)\ntime 1\n"),
              "one undo takes back Key Shown Hold");
    text_undone(key);
    (void)EMBED_CALL(r2d_skeleton_editor.step, R2dSkeletonEditorCfg, .key = key);
    (void)EMBED_CALL(r2d_skeleton_sheet.framed, R2dSkeletonEditorCfg, .at = 1u);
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
    key_shown_hold_checked(key);
    (void)EMBED_CALL(r2d_skeleton_sheet.framed, R2dSkeletonEditorCfg, .at = 0u);
}

// Paste Keys Hold at frame 1 of the first key of rotate, which has a stepped curve in the text. The value of the two
// keys is the same, and the curve between them is then linear. One undo takes back the paste with the curve
static void paste_hold_checked(const char *key)
{
    static const char s_stepped[] = " curve stepped";
    const Position end = {13ULL, 6ULL};
    text_replaced(
        &(R2dTextCfg){.key = key, .text = s_stepped, .length = EMBED_SIZEOF(s_stepped) - 1u, .from = end, .to = end});
    (void)EMBED_CALL(r2d_skeleton_editor.step, R2dSkeletonEditorCfg, .key = key);
    (void)EMBED_CALL(r2d_skeleton_sheet.framed, R2dSkeletonEditorCfg, .at = 1u);
    cli_check(
        (EMBED_CALL(r2d_skeleton_clip.pasted_hold, R2dSkeletonEditorCfg, .key = key) == 1) &&
            view_holds(key, "time 0 curve stepped\nroot.rotate(deg 0) curve linear\ntime 0.5\nroot.rotate(deg 0)"),
        "Paste Keys Hold makes the curve between two equal values linear");
    text_undone(key);
    cli_check(view_holds(key, "time 0 curve stepped\nroot.rotate(deg 0)\ntime 1\n"),
              "one undo takes back Paste Keys Hold");
    text_undone(key);
    (void)EMBED_CALL(r2d_skeleton_editor.step, R2dSkeletonEditorCfg, .key = key);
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
    cli_check((EMBED_CALL(r2d_skeleton_clip.pasted, R2dSkeletonEditorCfg, .key = key) == 1) &&
                  !view_holds(key, "curve linear"),
              "a paste leaves the curves of the keys");
    text_undone(key);
    paste_hold_checked(key);
    (void)EMBED_CALL(r2d_skeleton_graph.keyed, R2dSkeletonEditorCfg, .at = first);
    cli_check((key_typed(work, frame, "Mod+X") == (int)WORK_EDITED) && !view_holds(key, "deg 0)") &&
                  (EMBED_CALL(r2d_skeleton_sheet.framed, R2dSkeletonEditorCfg, .at = 0u) != 0) &&
                  (key_typed(work, frame, "Mod+V") == (int)WORK_EDITED) &&
                  view_holds(key, "time 0\nroot.rotate(deg 0)\ntime 1\nroot.rotate(deg 180)\nend\n"),
              "Ctrl+X takes the key out, and Ctrl+V at its frame puts it back");
    text_undone(key);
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
    const Position placed = {row, 0ULL};
    text_cursor_put(key, placed);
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
    const R2dTextCfg attached = {.key = key,
                                 .text = s_attached,
                                 .length = EMBED_SIZEOF(s_attached) - 1u,
                                 .from = {16ULL, 0ULL},
                                 .to = {16ULL, 0ULL}};
    text_replaced(&attached);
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
                  EMBED_CALL(r2d_text.cursor, R2dTextCfg, .key = key, .cursor = &cursor) && (cursor.line == 5ULL),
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
    const R2dTextCfg tipped = {
        .key = key, .text = s_tip, .length = EMBED_SIZEOF(s_tip) - 1u, .from = {6ULL, 0ULL}, .to = {6ULL, 0ULL}};
    text_replaced(&tipped);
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
    text_undone(key);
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
    EMBED_CALL(r2d_skeleton_timeline.fitted, R2dSkeletonEditorCfg, .key = EMBED_NULL);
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
    text_undone(key);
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
    EMBED_CALL(r2d_skeleton_timeline.fitted, R2dSkeletonEditorCfg, .key = EMBED_NULL);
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
    const unsigned long long animation = (shown.span != EMBED_NULL) ? (unsigned long long)shown.span->line : 0ULL;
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
        lines[at] =
            EMBED_CALL(r2d_text.cursor, R2dTextCfg, .key = key, .cursor = &cursor) ? (cursor.line + 1ULL) : 0ULL;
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
    (void)EMBED_CALL(r2d_text.cursor, R2dTextCfg, .key = key, .cursor = &cursor);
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

// The fields of the bar of the Dopesheet, with keys at 1.5 and 2 seconds that give the animation turn 4 frames. The
// store bakes the text with the key, and the first text again after the undo. The frame field shows a typed frame. Loop
// Start and End set the ends of the loop range, and a playback with Repeat stays inside it. A box sets an end, and an
// empty box clears it
static void sheet_fields_checked(Work *work, const WindowFrame *frame, const char *key)
{
    static const char s_later[] = "time 1.5\nroot.rotate(deg 0)\ntime 2\nroot.rotate(deg 90)\n";
    const R2dTextCfg later = {
        .key = key, .text = s_later, .length = EMBED_SIZEOF(s_later) - 1u, .from = {17ULL, 0ULL}, .to = {17ULL, 0ULL}};
    text_replaced(&later);
    char text[CHECK_COPY];
    memor.set(&(MemoriaCfg){.dst = text, .val = 0, .bytes = EMBED_SIZEOF(text)});
    (void)EMBED_CALL(r2d_text.whole, R2dTextCfg, .key = key, .each = text_copied, .context = text);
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
                  EMBED_CALL(r2d_text.cursor, R2dTextCfg, .key = key, .cursor = &cursor) && (cursor.line == 5ULL),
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
    const R2dTextCfg added = {
        .key = key, .text = loop, .length = EMBED_SIZEOF(loop) - 1u, .from = {17ULL, 0ULL}, .to = {17ULL, 0ULL}};
    text_replaced(&added);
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
    text_undone(key);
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
    EMBED_CALL(r2d_skeleton_timeline.fitted, R2dSkeletonEditorCfg, .key = EMBED_NULL);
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

// 1 where the selection holds each key of the Dopesheet at the frame `frame`, and no other key
static int keys_selected_at(unsigned int frame)
{
    const R2dSkeletonEditorShown shown = shown_read();
    int same = shown.key_count != 0u;
    for (unsigned int at = 0u; at < shown.key_count; at += 1u)
    {
        same = same && ((shown.keys[at].selected != 0u) == (shown.keys[at].frame == frame));
    }
    return same;
}

// Adjust with Translate, with keys of translate at 0 and 1 seconds and each key selected. A drag of the bone four units
// across adds 4 to each key of translate, and the keys of rotate stay. The text keeps no change that no key holds. One
// undo takes back the drag, and two more the keys of translate
static void adjust_checked(Work *work, const WindowFrame *frame, const char *key, Rect box)
{
    static const char s_later[] = "root.translate(px 10 0)\n";
    static const char s_first[] = "root.translate(px 0 0)\n";
    const R2dTextCfg later = {
        .key = key, .text = s_later, .length = EMBED_SIZEOF(s_later) - 1u, .from = {17ULL, 0ULL}, .to = {17ULL, 0ULL}};
    text_replaced(&later);
    const R2dTextCfg first = {
        .key = key, .text = s_first, .length = EMBED_SIZEOF(s_first) - 1u, .from = {15ULL, 0ULL}, .to = {15ULL, 0ULL}};
    text_replaced(&first);
    (void)EMBED_CALL(r2d_skeleton_editor.step, R2dSkeletonEditorCfg, .key = key);
    EMBED_CALL(r2d_skeleton_sheet.all, R2dSkeletonEditorCfg, .key = key);
    EMBED_CALL(r2d_skeleton_sheet.all, R2dSkeletonEditorCfg, .key = key);
    EMBED_CALL(r2d_skeleton_sheet.previous, R2dSkeletonEditorCfg, .key = key);
    cli_check(keys_selected_at(0u), "Select Previous Keys selects the key before each selected key");
    EMBED_CALL(r2d_skeleton_sheet.previous, R2dSkeletonEditorCfg, .key = key);
    cli_check(keys_selected_at(0u), "with no key before the selected keys, the selection stays");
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
    text_undone(key);
    (void)EMBED_CALL(r2d_skeleton_editor.step, R2dSkeletonEditorCfg, .key = key);
    cli_check(view_holds(key, "root.translate(px 0 0)\ntime 1\nroot.rotate(deg 180)\nroot.translate(px 10 0)\n"),
              "one undo takes back the drag with Adjust");
    (void)pressed(work, frame, R2D_SKELETONVIEW_SHIFTING + 2u);
    text_undone(key);
    cli_check(undone(work, frame, key) && !shown_read().sheet_adjust,
              "two more undos take back the keys of translate, and a second press turns Adjust off");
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
    const Position off_bone = {0ULL, 0ULL};
    text_cursor_put(key, off_bone);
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
    const Position off_bone = {0ULL, 0ULL};
    text_cursor_put(key, off_bone);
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
                  EMBED_CALL(r2d_text.cursor, R2dTextCfg, .key = key, .cursor = &cursor) && (cursor.line == 12ULL),
              "a press on the row of an animation makes it active, and puts the cursor on its statement");
    (void)pressed(work, frame, R2D_SKELETONVIEW_MODE);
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
    VerbaLinea why = mmgr_line_over(error_text, EMBED_SIZEOF(error_text));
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
    const Position on_bone = {5ULL, 0ULL};
    text_cursor_put(key, on_bone);
    drawn(&raster, &work, &frame, palette);
    cli_check(pixel_at(&raster, bone_x, bone_y) == palette->signal,
              "the bone whose statement holds the cursor draws in the signal color");
    const Position off_bone = {0ULL, 0ULL};
    text_cursor_put(key, off_bone);

    toolbar_checked(&raster, &work, &frame, palette);
    toolbar_settings_checked(&work, &frame);
    tree_checked(&raster, &work, &frame, palette, key);

    cli_check(EMBED_CALL(window_work.hit, WorkCfg, .work_read = &work, .frame = &frame, .x = bone_x, .y = bone_y + 2) ==
                  R2D_SKELETONVIEW_VIEWPORT,
              "a pixel of the viewport hits the viewport");
    cli_check(EMBED_CALL(window_work.press, WorkCfg, .work = &work, .frame = &frame, .index = R2D_SKELETONVIEW_VIEWPORT,
                         .x = bone_x, .y = bone_y + 2) == (int)WORK_CURSOR,
              "a press beside a bone takes the bone");
    Position cursor = {0ULL, 0ULL};
    (void)EMBED_CALL(r2d_text.cursor, R2dTextCfg, .key = key, .cursor = &cursor);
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

    raster.pixels = EMBED_NULL;
    EMBED_CALL(window_glyphs.free, GlyphsCfg);
    EMBED_CALL(window_block_size.free, BlockSizeCfg);
    return cli_on_check();
}
