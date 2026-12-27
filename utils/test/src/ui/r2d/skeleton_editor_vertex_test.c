// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// skeleton_editor_vertex_test.c: the vertices of a path, a box and a mesh, their deform keys and their weights. The
// check opens each skeleton of its own in a view and bakes it through the store of the sheets. Then it presses the
// view as a person does
#include "skeleton_editor_check.h"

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
                  EMBED_CALL(r2d_text.cursor, R2dTextCfg, .key = key, .cursor = &cursor) && (cursor.line == 6ULL) &&
                  (arm_picks() == 2ULL),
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
                  EMBED_CALL(r2d_text.cursor, R2dTextCfg, .key = key, .cursor = &cursor) && (cursor.line == 17ULL) &&
                  (shown_read().shape_slot == 2u) && (shown_read().vertex_picks[0] == 2ULL),
              "a press on a corner of the `boundingbox` selects it and the corner");
    cli_check((arm_moved(work, frame, 8.0f, -8.0f) == WORK_EDITED) &&
                  view_holds(key, "boundingbox color 00ff00ff\nvertices -7 -7 8 -8 7 -5 -7 -5\nend\n"),
              "a drag of the corner moves it alone");
    arm_undone(work, frame, key);
    cli_check(view_holds(key, "vertices -7 -7 7 -7 7 -5 -7 -5\n"), "one undo takes back the move of the corner");
    cli_check((arm_pressed(work, frame, 6.0f, 3.0f, 0u) == WORK_CURSOR) &&
                  EMBED_CALL(r2d_text.cursor, R2dTextCfg, .key = key, .cursor = &cursor) && (cursor.line == 13ULL) &&
                  (shown_read().shape_slot == 1u) && (shown_read().shape_type == REDDO2D_ATTACHMENT_PATH) &&
                  (shown_read().vertex_picks[0] == 16ULL),
              "a press on a knot of the path selects the path and the knot");
    cli_check((arm_moved(work, frame, 6.0f, 4.0f) == WORK_EDITED) &&
                  (arm_moved(work, frame, 6.0f, 5.0f) == WORK_EDITED) &&
                  view_holds(key, "vertices -8 3 -6 3 -4 3\nvertices 4 5 6 5 8 5\nend\n"),
              "a drag of the knot moves its handles with it");
    cli_check(EMBED_CALL(r2d_text.cursor, R2dTextCfg, .key = key, .cursor = &cursor) && (cursor.line == 13ULL),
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
    cli_check(origin != EMBED_NULL, "the crosshair of Rotate stands on the selected path");
    if (origin == EMBED_NULL)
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

// the places of the vertices of the outline of the `slot` `slot` on show, EMBED_NULL where it shows none
static const float *outline_placed(unsigned int slot)
{
    const R2dSkeletonEditorShown shown = shown_read();
    const float *placed = EMBED_NULL;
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
    cli_check((moved == WORK_EDITED) && (bent != EMBED_NULL) && near(bent[9] - bent[1], 2.0f) &&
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
    cli_check(!view_holds(key, ".deform(") && (straight != EMBED_NULL) && near(straight[9] - straight[1], 0.0f),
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
    cli_check((shown_read().shape_slot == REDDO2D_NONE) && (shown_read().path_editing == 0u),
              "another skeleton begins with nothing selected and Edit Path off");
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
                  (shown_read().values[5] == EMBED_NULL),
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
    cli_check((arm_moved(work, frame, 2.5f, -0.5f) != WORK_EDITED) && (shown_read().values[0] == EMBED_NULL),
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
                  (shown_read().values[6] == EMBED_NULL),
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

// Inverse and Convex of a clip, which turn the keys of its statement and are lit while they are on
static void clip_keys_checked(Work *work, const WindowFrame *frame)
{
    static const char s_hatch[] = "skeleton hatch\nx -8\ny -8\nsize 16 16\nfps 2\nbone root\n"
                                  "slot root.cut attachment cut\nskin default\n"
                                  "attachment root.cut.cut clipping\nvertices 0 0 4 0 4 4 0 4\nend\nend\n";
    file_written("skel/hatch.skeleton", s_hatch);
    char key_text[NAME_MAX_LEN];
    const char *const key = view_opened("skel/hatch.skeleton", key_text);
    (void)EMBED_CALL(r2d_skeleton_editor.opened, R2dSkeletonEditorCfg, .key = key);
    baked("skel/hatch.skeleton", s_hatch, 1ULL);
    (void)editor_stepped(key, "skel/hatch.skeleton");
    (void)row_pressed(work, frame, REDDO2D_TREE_ATTACHMENT, "cut");
    const unsigned int inverse = R2D_SKELETONVIEW_PROPERTIES + ((shown_read().parent_offered != 0u) ? 3u : 1u);
    cli_check((shown_read().properties == R2D_SKELETON_PROPERTIES_CLIPPING) &&
                  (pressed(work, frame, inverse) == (int)WORK_EDITED) &&
                  view_holds(key, "attachment root.cut.cut clipping inverse true\nvertices 0 0 4 0 4 4 0 4\n") &&
                  (shown_read().shape_inverse == 1u) && (shown_read().shape_convex == 0u),
              "Inverse turns the clip round");
    arm_undone(work, frame, key);
    (void)row_pressed(work, frame, REDDO2D_TREE_ATTACHMENT, "cut");
    cli_check((pressed(work, frame, inverse + 1u) == (int)WORK_EDITED) &&
                  view_holds(key, "attachment root.cut.cut clipping convex true\n") &&
                  (shown_read().shape_convex == 1u),
              "Convex takes the hull of the clip");
    arm_undone(work, frame, key);
    EMBED_CALL(r2d_skeleton_editor.closed, R2dSkeletonEditorCfg, .key = key);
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
    (void)EMBED_CALL(r2d_skeleton_editor.step, R2dSkeletonEditorCfg, .key = EMBED_NULL);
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
    (void)EMBED_CALL(r2d_skeleton_editor.step, R2dSkeletonEditorCfg, .key = EMBED_NULL);
    return answer;
}

// the bones list with one bone for each word of the text: the names in their order, each with a space after it
static int weights_list_is(const char *names)
{
    char text[128];
    const R2dSkeletonWeightsShown weights = shown_read().weights;
    VerbaLinea line = mmgr_line_over(text, EMBED_SIZEOF(text));
    for (unsigned int row = 0u; row < weights.rows; row += 1u)
    {
        mmgr_line_put(&line, weights.row[row].name);
        mmgr_line_put(&line, " ");
    }
    (void)mmgr_line_finish(&line);
    return EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = text, .other = names, .cap = EMBED_SIZEOF(text)) !=
           EMBED_FALSE;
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
    (void)EMBED_CALL(r2d_skeleton_editor.step, R2dSkeletonEditorCfg, .key = EMBED_NULL);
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
    (void)EMBED_CALL(r2d_skeleton_editor.step, R2dSkeletonEditorCfg, .key = EMBED_NULL);
}

// a press of the tool with no move, and the release
static void weights_clicked(Work *work, const WindowFrame *frame, float x, float y, unsigned int mods)
{
    (void)arm_pressed(work, frame, x, y, mods);
    EMBED_CALL(window_work.released, WorkCfg, .work = work, .frame = frame);
    (void)EMBED_CALL(r2d_skeleton_editor.step, R2dSkeletonEditorCfg, .key = EMBED_NULL);
}

// the bits of the first 64 vertices of the selection
static unsigned long long weights_vertex_picks(void)
{
    const R2dSkeletonEditorShown shown = shown_read();
    return (shown.vertex_picks != EMBED_NULL) ? shown.vertex_picks[0] : 0ULL;
}

// the weight of the vertex `vertex` on the first bone of the list, or -1 while the tool has no table
static float weights_first(unsigned int vertex)
{
    const Reddo2dEditWeights *const table = shown_read().weights.table;
    return (table != EMBED_NULL) ? table->weight[vertex][0] : -1.0f;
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
    (void)EMBED_CALL(r2d_skeleton_editor.step, R2dSkeletonEditorCfg, .key = EMBED_NULL);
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
    cli_check((shown_read().tool == R2D_SKELETON_TOOL_WEIGHTS) && (shown_read().weights.table != EMBED_NULL),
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
    cli_check((weights_vertex_picks() == 0ULL) && (shown_read().weights.table != EMBED_NULL),
              "a press in empty space empties the selection of vertices");
    const float box[4] = {-7.0f, -3.0f, 1.0f, 3.0f};
    weights_dragged(work, frame, box, 0u);
    cli_check(weights_vertex_picks() == 51ULL, "Direct with no vertex draws a box");
    (void)key_typed(work, frame, "Mod+A");
    cli_check(weights_vertex_picks() == 63ULL, "Ctrl+A selects each vertex");
    (void)key_typed(work, frame, "Escape");
    cli_check((weights_vertex_picks() == 0ULL) && (shown_read().weights.table != EMBED_NULL),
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
    cli_check((shown_read().tool == REDDO2D_TOOL_ROTATE) && (shown_read().weights.table == EMBED_NULL),
              "another tool selects a bone");
    weights_letter(work, frame, "g");
    cli_check((weights_vertex_picks() == 4ULL) && (shown_read().weights.table != EMBED_NULL),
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
    cli_check((off == EMBED_NULL) && (soft.shares != EMBED_NULL) && (soft.shares[0] == 1.0f) &&
                  (soft.shares[5] > 0.0f) && (soft.shares[5] < 1.0f) && (soft.shares[2] == 0.0f),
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
    cli_check(shown_read().soft.shares == EMBED_NULL, "Soft selection off gives no share");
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

// the bits of the selected vertices of the attachment `at` of the selection
static unsigned long long weights_vertices_of(unsigned int at)
{
    const R2dSkeletonWeightsShown weights = shown_read().weights;
    return ((at < weights.meshes) && (weights.mesh[at].vertex_picks != EMBED_NULL)) ? weights.mesh[at].vertex_picks[0]
                                                                                    : 0ULL;
}

// the weight of the vertex `vertex` of the attachment `at` of the selection on the first bone of the list
static float weights_vertex_of(unsigned int at, unsigned int vertex)
{
    const R2dSkeletonWeightsShown weights = shown_read().weights;
    float weight = -1.0f;
    for (unsigned int bone = 0u; (at < weights.meshes) && (bone < weights.mesh[at].table->bones); bone += 1u)
    {
        weight = (weights.mesh[at].place[bone] == 1u) ? weights.mesh[at].table->weight[vertex][bone] : weight;
    }
    return weight;
}

// The selected vertices of the clip, which leads the selection, and of the mesh beside it. A change works on the
// selected vertices of both, and an attachment with none waits
static void weights_vertices_checked(Work *work, const WindowFrame *frame, const char *key)
{
    (void)weights_pressed(work, frame, R2D_SKELETONVIEW_WEIGHTS_BRUSH + R2D_SKELETON_WEIGHTS_DIRECT, 0u);
    // the clip has no vertex in the middle
    weights_clicked(work, frame, 0.0f, -1.0f, 0u);
    cli_check((weights_vertices_of(0u) == 0ULL) && (weights_vertices_of(1u) == 2ULL) &&
                  (shown_read().weights.row[0].weighs != 0u),
              "a press selects a vertex of the mesh beside the lead, and the list shows its weight");
    const float clip = weights_vertex_of(0u, 1u);
    const float middle = weights_vertex_of(1u, 1u);
    const float edge = weights_vertex_of(1u, 2u);
    static const float s_rise[4] = {3.0f, 6.0f, 3.0f, 3.0f};
    static const float s_fall[4] = {3.0f, 3.0f, 3.0f, 6.0f};
    weights_dragged(work, frame, (middle < 0.5f) ? s_rise : s_fall, 0u);
    cli_check(!weights_near(weights_vertex_of(1u, 1u), middle) && weights_near(weights_vertex_of(1u, 2u), edge) &&
                  weights_near(weights_vertex_of(0u, 1u), clip),
              "Direct changes that vertex alone, and the lead waits");
    arm_undone(work, frame, key);
    cli_check(weights_near(weights_vertex_of(1u, 1u), middle) && (weights_vertices_of(1u) == 2ULL),
              "one undo takes the drag back, and the vertex stays the selection");
    weights_clicked(work, frame, 6.0f, -1.0f, MOD_CONTROL);
    cli_check((weights_vertices_of(0u) == 2ULL) && (weights_vertices_of(1u) == 2ULL),
              "Ctrl adds a vertex of the lead to it");
    (void)EMBED_CALL(r2d_skeleton_weights.slid, R2dSkeletonEditorCfg, .key = key, .at = R2D_SKELETON_WEIGHTS_WEIGHT,
                     .place = 0.25f);
    EMBED_CALL(window_work.released, WorkCfg, .work = work, .frame = frame);
    cli_check(weights_near(weights_vertex_of(0u, 1u), 0.25f) && weights_near(weights_vertex_of(1u, 1u), 0.25f) &&
                  weights_near(weights_vertex_of(1u, 2u), edge) && (shown_read().weights.row[0].mixed == 0u),
              "the slider Weight sets the weight on the selected vertices of both");
    (void)weights_pressed(work, frame, R2D_SKELETONVIEW_WEIGHTS_ACTION + R2D_SKELETON_WEIGHTS_AUTO, 0u);
    cli_check(weights_near(weights_vertex_of(1u, 2u), edge) && (weights_vertices_of(0u) == 2ULL) &&
                  (weights_vertices_of(1u) == 2ULL),
              "Auto leaves the other vertices, and both selections stay");
    arm_undone(work, frame, key);
    arm_undone(work, frame, key);
    cli_check(weights_near(weights_vertex_of(0u, 1u), clip) && weights_near(weights_vertex_of(1u, 1u), middle),
              "an undo for each change takes them back on both");
    static const float s_box[4] = {5.0f, -3.0f, 7.0f, 3.0f};
    (void)key_typed(work, frame, "Escape");
    cli_check((weights_vertices_of(0u) == 0ULL) && (weights_vertices_of(1u) == 0ULL) &&
                  (shown_read().weights.meshes == 2u),
              "Escape takes the vertices of both out of the selection");
    weights_dragged(work, frame, s_box, 0u);
    cli_check((weights_vertices_of(0u) == 6ULL) && (weights_vertices_of(1u) == 12ULL),
              "a box selects the vertices of both");
    EMBED_CALL(r2d_skeleton_weights.all, R2dSkeletonEditorCfg, .key = key);
    cli_check((weights_vertices_of(0u) == 15ULL) && (weights_vertices_of(1u) == 63ULL),
              "Ctrl+A selects each vertex of both");
    (void)key_typed(work, frame, "Escape");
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
    (void)EMBED_CALL(r2d_skeleton_editor.step, R2dSkeletonEditorCfg, .key = EMBED_NULL);
    const int three = weights_list_is("upper lower root ");
    (void)weights_row_pressed(work, frame, REDDO2D_TREE_ATTACHMENT, "cut", MOD_CONTROL);
    weights_letter(work, frame, "g");
    (void)EMBED_CALL(r2d_skeleton_editor.step, R2dSkeletonEditorCfg, .key = EMBED_NULL);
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
    weights_vertices_checked(work, frame, key);
    weights_bone_alone(work, frame, 0u);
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
    (void)EMBED_CALL(r2d_skeleton_editor.step, R2dSkeletonEditorCfg, .key = EMBED_NULL);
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
    (void)EMBED_CALL(r2d_skeleton_editor.step, R2dSkeletonEditorCfg, .key = EMBED_NULL);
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

// a press on the word `word` of a mesh in the properties, in the order of the words of a mesh, and the release
static unsigned int meshes_word_pressed(Work *work, const WindowFrame *frame, unsigned int word)
{
    // the words of an attachment stand before those of a mesh where the skins are not on show alone
    const unsigned int first = (shown_read().properties == R2D_SKELETON_PROPERTIES_ATTACHMENT) ? 2u : 0u;
    // the answer of a press is one of WORK_*, not negative
    const unsigned int answer = (unsigned int)pressed(work, frame, R2D_SKELETONVIEW_PROPERTIES + first + word);
    EMBED_CALL(window_work.released, WorkCfg, .work = work, .frame = frame);
    (void)EMBED_CALL(r2d_skeleton_editor.step, R2dSkeletonEditorCfg, .key = EMBED_NULL);
    return answer;
}

// 1 where the row of the tree with the attachment `name` is a mesh with Wireframe as `wireframe`
static int meshes_wired(const char *name, unsigned int wireframe)
{
    const R2dSkeletonEditorShown shown = shown_read();
    const unsigned int row = tree_row_found(REDDO2D_TREE_ATTACHMENT, name);
    return (row < shown.rows) && (shown.tree[row].mesh == R2D_SKELETON_MESH_ON) &&
           (shown.tree[row].wireframe == wireframe);
}

// The words of a mesh with two attachments in the selection, as Spine 4.3 has them. Mesh turns both regions into
// meshes, and Trace makes the hull of both from their images. Each is one step of undo
static void meshes_several_checked(Work *work, const WindowFrame *frame)
{
    static const char s_shapes[] = "<svg xmlns=\"http://www.w3.org/2000/svg\" width=\"24\" height=\"8\">"
                                   "<g id=\"box\"><rect width=\"8\" height=\"8\" fill=\"#0000ff\"/></g>"
                                   "<g id=\"cone\"><path d=\"M12 0 L20 8 L12 8 Z\" fill=\"#00ff00\"/></g></svg>";
    static const char s_pair[] = "skeleton pair\n"
                                 "x -8\ny -8\nsize 24 16\nfps 2\nimages pair.svg\n"
                                 "bone root\n"
                                 "slot root.left attachment box\n"
                                 "slot root.right attachment cone\n"
                                 "skin default\n"
                                 "attachment root.left.box region path box\n"
                                 "attachment root.right.cone region path cone x 10\n"
                                 "end\n";
    file_written("skel/pair.svg", s_shapes);
    file_written("skel/pair.skeleton", s_pair);
    char key_text[NAME_MAX_LEN];
    const char *const key = view_opened("skel/pair.skeleton", key_text);
    char path[PATH_MAX_LEN];
    EMBED_CALL(root_internal.full, JupyterRootCtx, .root = s_root, .relative = "skel/pair.skeleton", .joined = path);
    (void)EMBED_CALL(r2d_skeleton_editor.opened, R2dSkeletonEditorCfg, .key = key);
    baked(path, s_pair, 1ULL);
    (void)editor_stepped(key, path);
    EMBED_CALL(r2d_skeleton_editor.moded, R2dSkeletonEditorCfg, .mode = R2D_SKELETON_EDITOR_SETUP);
    (void)weights_row_pressed(work, frame, REDDO2D_TREE_ATTACHMENT, "box", 0u);
    (void)weights_row_pressed(work, frame, REDDO2D_TREE_ATTACHMENT, "cone", MOD_CONTROL);
    cli_check((slot_picks() == 3ULL) && (meshes_word_pressed(work, frame, 0u) == WORK_EDITED) &&
                  view_holds(key, "attachment root.left.box mesh path box") &&
                  view_holds(key, "attachment root.right.cone mesh path cone") && (slot_picks() == 3ULL),
              "Mesh turns both regions into meshes, and both stay the selection");
    text_undone(key);
    cli_check(view_holds(key, s_pair), "one undo gives both regions back");
    (void)EMBED_CALL(r2d_skeleton_editor.step, R2dSkeletonEditorCfg, .key = EMBED_NULL);
    (void)weights_row_pressed(work, frame, REDDO2D_TREE_ATTACHMENT, "box", 0u);
    (void)weights_row_pressed(work, frame, REDDO2D_TREE_ATTACHMENT, "cone", MOD_CONTROL);
    (void)meshes_word_pressed(work, frame, 0u);
    cli_check((meshes_word_pressed(work, frame, 1u) == WORK_EDITED) && meshes_wired("box", 1u) &&
                  meshes_wired("cone", 1u),
              "Wireframe goes to both");
    text_undone(key);
    (void)EMBED_CALL(r2d_skeleton_editor.step, R2dSkeletonEditorCfg, .key = EMBED_NULL);
    cli_check(meshes_wired("box", 0u) && meshes_wired("cone", 0u) && (shown_read().mesh.several != 0u),
              "one undo takes Wireframe back from both");
    static const char s_corners[] = "uvs 0 0 1 0 1 1 0 1\n";
    const int boxes = view_holds(key, s_corners);
    cli_check(boxes && (meshes_word_pressed(work, frame, 2u) == WORK_EDITED) && (shown_read().mesh.tracing != 0u) &&
                  (shown_read().mesh.editing == 0u) && (slot_picks() == 3ULL),
              "Trace stands in the place of Edit Mesh, and it shows its settings");
    cli_check(view_holds(key, "mesh path box width 8 height 8 hull 4\n") &&
                  view_holds(key, "mesh path cone width 8 height 8 hull 18\n"),
              "each mesh takes the hull of its own image");
    (void)EMBED_CALL(r2d_skeleton_mesh.traced, R2dSkeletonEditorCfg, .key = key, .at = 4u, .place = 0.125f);
    (void)EMBED_CALL(r2d_skeleton_mesh.valued, R2dSkeletonEditorCfg, .key = key, .place = 0.25f);
    EMBED_CALL(window_work.released, WorkCfg, .work = work, .frame = frame);
    cli_check((shown_read().mesh.trace[4] == 8u) && view_holds(key, "mesh path cone width 8 height 8 hull 4\n") &&
                  (slot_picks() == 3ULL),
              "a drag of Padding makes the hulls again");
    text_undone(key);
    cli_check(view_holds(key, "mesh path cone width 8 height 8 hull 18\n"), "one undo takes the whole drag back");
    (void)EMBED_CALL(r2d_skeleton_editor.step, R2dSkeletonEditorCfg, .key = EMBED_NULL);
    (void)weights_row_pressed(work, frame, REDDO2D_TREE_ATTACHMENT, "box", 0u);
    cli_check((shown_read().mesh.several == 0u) && (shown_read().mesh.tracing == 0u),
              "with one mesh as the selection the settings go");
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
    cli_check((moved == WORK_EDITED) && (places != EMBED_NULL) && near(places[4] - places[0], 7.0f) &&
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
    cli_check((shown_read().vertex_deforms != EMBED_NULL) && (shown_read().vertex_deforms[0] == 4ULL),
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
    cli_check(shown_read().vertex_deforms == EMBED_NULL, "setup mode marks no vertex");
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
    // Ctrl+C takes the keys only while the pointer is outside of the viewport
    EMBED_CALL(window_work.pointed, WorkCfg, .work = work, .frame = frame, .x = 0, .y = 0);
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

int program_main(int word_count, char **words)
{
    (void)word_count;
    (void)words;
    static CheckRoom room;
    if (!room_begun(&room, "skeleton_editor_vertex_tree"))
    {
        return cli_on_check();
    }
    pose_checked(&room.raster, &room.work, &room.frame, room.palette);
    vertices_checked(&room.raster, &room.work, &room.frame, room.palette);
    vertices_tooled_checked(&room.work, &room.frame);
    edit_path_checked(&room.work, &room.frame);
    edit_box_checked(&room.work, &room.frame);
    follow_checked(&room.work, &room.frame);
    new_box_checked(&room.work, &room.frame);
    deform_checked(&room.work, &room.frame);
    region_checked(&room.raster, &room.work, &room.frame, room.palette);
    vertices_values_checked(&room.work, &room.frame);
    clip_keys_checked(&room.work, &room.frame);
    mesh_deform_checked(&room.raster, &room.work, &room.frame, room.palette);
    deform_paste_checked(&room.work, &room.frame);
    weights_checked(&room.raster, &room.work, &room.frame, room.palette);
    meshes_several_checked(&room.work, &room.frame);
    return room_ended(&room);
}
