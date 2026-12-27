// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// skeleton_editor_bone_test.c: the tools of the skeleton editor on bones and attachments. The check opens each
// skeleton of its own in a view and bakes it through the store of the sheets. Then it presses the view as a person
// does
#include "skeleton_editor_check.h"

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
    cli_check((shown_read().values[0] == EMBED_NULL) && !part_found(work, frame, part, &x, &y),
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
    (void)field_typed(work, frame, "#");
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
    static const char *const s_broken[4] = {"2+", "(2+3", "2+3)", "valu*2"};
    int kept = 1;
    for (unsigned int at = 0u; at < 4u; at += 1u)
    {
        (void)pressed(work, frame, part + 3u);
        (void)field_typed(work, frame, s_broken[at]);
        kept = kept && (key_typed(work, frame, "Enter") == (int)WORK_TAKEN) && value_is(3u, "2.5");
    }
    cli_check(kept && view_holds(key, "rotation 350 scaleX 2.5\n"), "math that is not whole changes nothing");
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
    cli_check(EMBED_CALL(r2d_text.cursor, R2dTextCfg, .key = key, .cursor = &cursor) && (cursor.line == 7ULL),
              "the new bone is the selection");
    arm_undone(work, frame, key);
    cli_check(!view_holds(key, "bone root.bone") && view_holds(key, "bone root length 4\n"),
              "one undo takes back the new bone and its drag");
    (void)arm_pressed(work, frame, -4.0f, -4.0f, MOD_SHIFT);
    cli_check(view_holds(key, "bone root.bone x -4 y -4\n") &&
                  EMBED_CALL(r2d_text.cursor, R2dTextCfg, .key = key, .cursor = &cursor) && (cursor.line == 5ULL),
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
        (tip != EMBED_NULL) && near(tip[0], shown_read().bones[0].x1) && near(tip[1], shown_read().bones[0].y1);
    EMBED_CALL(r2d_skeleton_editor.picked, R2dSkeletonEditorCfg, .tool = R2D_SKELETON_TOOL_CREATE,
               .axes = REDDO2D_AXES_LOCAL);
    cli_check(marked && (shown_read().bone_tip == EMBED_NULL),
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
    (void)pressed(work, frame, R2D_SKELETONVIEW_VALUES);
    (void)field_typed(work, frame, "10 + v / (4 - 2)");
    (void)key_typed(work, frame, "Enter");
    cli_check(view_holds(key, "bone root.left x -2 length 3 rotation 100\n") &&
                  view_holds(key, "bone root.right x 2 length 3 rotation 10\n"),
              "math in a field works on the number of each selected bone");
    arm_undone(work, frame, key);
    (void)pressed(work, frame, R2D_SKELETONVIEW_VALUES + 1u);
    (void)field_typed(work, frame, "boneLength*2+boneRotation/180");
    (void)key_typed(work, frame, "Enter");
    cli_check(view_holds(key, "bone root.left x -7 length 3 rotation 180") &&
                  view_holds(key, "bone root.right x 6 length 3"),
              "math takes the length and the rotation of each selected bone");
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
    cli_check((arm_picks() == 0ULL) && (shown_read().values[0] == EMBED_NULL),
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
    EMBED_CALL(r2d_skeleton_bones.cleared, R2dSkeletonEditorCfg, .key = EMBED_NULL);
    (void)pressed(work, frame, bones + R2D_SKELETON_OPTION_SELECT);
    (void)arm_pressed(work, frame, -4.0f, -6.0f, 0u);
    EMBED_CALL(window_work.released, WorkCfg, .work = work, .frame = frame);
    cli_check(arm_picks() == 1ULL, "with the selection of bones on, a press selects a bone");
    EMBED_CALL(r2d_skeleton_bones.cleared, R2dSkeletonEditorCfg, .key = EMBED_NULL);
    (void)pressed(work, frame, images + R2D_SKELETON_OPTION_SELECT);
    (void)arm_pressed(work, frame, 2.0f, 2.0f, 0u);
    EMBED_CALL(window_work.released, WorkCfg, .work = work, .frame = frame);
    cli_check(shown_read().shape_slot == REDDO2D_NONE,
              "with the selection of images off, a press passes over a region");
    (void)pressed(work, frame, images + R2D_SKELETON_OPTION_SELECT);
    EMBED_CALL(r2d_skeleton_bones.cleared, R2dSkeletonEditorCfg, .key = EMBED_NULL);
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
    EMBED_CALL(r2d_skeleton_bones.cleared, R2dSkeletonEditorCfg, .key = EMBED_NULL);
    cli_check(bare.framed && (bare.frame->width == 0u) && (bare.outline_count != 0u),
              "a frame with no image is on show with its outlines");
    (void)arm_pressed(work, frame, -4.0f, -6.0f, 0u);
    EMBED_CALL(window_work.released, WorkCfg, .work = work, .frame = frame);
    cli_check(arm_picks() == 1ULL, "a press selects a bone in a frame with no image");
    cli_check(part_found(work, frame, R2D_SKELETONVIEW_VIEWPORT, &x, &y),
              "the pointer finds the viewport of a frame with no image");
    EMBED_CALL(r2d_skeleton_bones.cleared, R2dSkeletonEditorCfg, .key = EMBED_NULL);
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
    EMBED_CALL(r2d_skeleton_bones.cleared, R2dSkeletonEditorCfg, .key = EMBED_NULL);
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
    if (shown.handles == EMBED_NULL)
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
    cli_check(shown_read().handles == EMBED_NULL, "Rotate shows no handles");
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
    EMBED_CALL(r2d_skeleton_bones.cleared, R2dSkeletonEditorCfg, .key = EMBED_NULL);
    (void)arm_pressed(work, frame, 2.0f, 0.0f, 0u);
    EMBED_CALL(window_work.released, WorkCfg, .work = work, .frame = frame);
    cli_check(arm_picks() == 1ULL, "a press selects a bone of a skeleton with no image");
    EMBED_CALL(r2d_skeleton_editor.closed, R2dSkeletonEditorCfg, .key = key);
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
    rows_picked(work, frame, REDDO2D_TREE_BONE, "tip", EMBED_NULL);
    (void)key_typed(work, frame, "Mod+C");
    rows_picked(work, frame, REDDO2D_TREE_BONE, "hand", EMBED_NULL);
    (void)key_typed(work, frame, "Mod+V");
    (void)pressed(work, frame, R2D_SKELETONVIEW_PASTE + R2D_SKELETONVIEW_PASTE_WORLD);
    cli_check(view_holds(key, "bone root.right.hand x 8 y -2 rotation -90 scaleX 2\n"),
              "World puts the bone at the copied place in the world");
    arm_undone(work, frame, key);
    rows_picked(work, frame, REDDO2D_TREE_ATTACHMENT, "body", EMBED_NULL);
    (void)key_typed(work, frame, "Mod+C");
    rows_picked(work, frame, REDDO2D_TREE_ATTACHMENT, "plate", EMBED_NULL);
    (void)key_typed(work, frame, "Mod+V");
    (void)pressed(work, frame, R2D_SKELETONVIEW_PASTE + R2D_SKELETONVIEW_PASTE_WORLD + 1u);
    cli_check(view_holds(key, "plate.plate region x 1 y 2 width 2 height 2 rotation 30 scaleX 2\n"),
              "a region takes the transform of another region");
    arm_undone(work, frame, key);
    rows_picked(work, frame, REDDO2D_TREE_ATTACHMENT, "zone", EMBED_NULL);
    (void)arm_pressed(work, frame, -4.0f, 3.0f, MOD_CONTROL);
    (void)arm_pressed(work, frame, -4.0f, 0.0f, MOD_CONTROL);
    EMBED_CALL(window_work.released, WorkCfg, .work = work, .frame = frame);
    (void)key_typed(work, frame, "Mod+C");
    rows_picked(work, frame, REDDO2D_TREE_ATTACHMENT, "gate", EMBED_NULL);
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
    VerbaLinea line = mmgr_line_over(text, EMBED_SIZEOF(text));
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
    VerbaLinea line = mmgr_line_over(text, EMBED_SIZEOF(text));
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
    EMBED_CALL(r2d_skeleton_tree_filter.reset, R2dSkeletonEditorCfg, .key = EMBED_NULL);
    EMBED_CALL(r2d_skeleton_tree_filter.turned, R2dSkeletonEditorCfg, .key = EMBED_NULL);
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
    cli_check(shown_read().values[0] == EMBED_NULL, "Escape ends the selection");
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
    cli_check((shown_read().resize_name != EMBED_NULL) && part_found(work, frame, yes, &x, &y) &&
                  part_found(work, frame, yes + 1u, &x, &y),
              "a larger image opens the pane with Yes and No");
    cli_check((pressed(work, frame, R2D_SKELETONVIEW_RESIZE) == (int)WORK_TAKEN) &&
                  (shown_read().resize_name != EMBED_NULL),
              "a press on the ground of the pane leaves it open");
    cli_check((pressed(work, frame, yes) == (int)WORK_EDITED) && (shown_read().resize_name == EMBED_NULL) &&
                  view_holds(key, "face width 6 height 4 hull 4\nuvs 0.25 0 0.75 0 0.75 1 0.25 1\n"),
              "Yes scales the texture coordinates, and the pane closes");
    baked(path, s_kept, 2ULL);
    (void)editor_stepped(key, path);
    cli_check(shown_read().resize_name == EMBED_NULL, "the bake of the new text asks no question");
    arm_undone(work, frame, key);
    baked(path, s_grown, 3ULL);
    (void)editor_stepped(key, path);
    cli_check(view_holds(key, "face width 3 height 4 hull 4\nuvs 0 0 1 0 1 1 0 1\n") &&
                  (shown_read().resize_name != EMBED_NULL),
              "one undo takes the answer back, and the pane asks again");
    cli_check((key_typed(work, frame, "Escape") == (int)WORK_EDITED) && (shown_read().resize_name == EMBED_NULL) &&
                  view_holds(key, "face width 6 height 4 hull 4\nuvs 0 0 1 0 1 1 0 1\n"),
              "Escape is No, and the texture coordinates stay");
    EMBED_CALL(window_work.released, WorkCfg, .work = work, .frame = frame);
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
                            "bone root.goal.turn x -6 y -2 length 4\n"
                            "bone root.goal.reach x 0 y -6\n"
                            "slot root.goal.turn.tag\n") &&
            (arm_picks() == 12ULL),
        "two selected bones go under the new parent in their order, and both stay the selection");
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

int program_main(int word_count, char **words)
{
    (void)word_count;
    (void)words;
    static CheckRoom room;
    if (!room_begun(&room, "skeleton_editor_bone_tree"))
    {
        return cli_on_check();
    }
    resize_checked(&room.work, &room.frame);
    values_checked(&room.work, &room.frame);
    compensate_checked(&room.work, &room.frame);
    selects_checked(&room.work, &room.frame);
    bones_checked(&room.work, &room.frame);
    items_checked(&room.work, &room.frame);
    drawing_checked(&room.work, &room.frame);
    paste_checked(&room.work, &room.frame);
    pixels_checked(&room.work, &room.frame);
    options_checked(&room.work, &room.frame);
    unimaged_checked(&room.work, &room.frame);
    handles_checked(&room.work, &room.frame);
    bone_parent_checked(&room.work, &room.frame);
    slot_parent_checked(&room.work, &room.frame);
    bone_split_checked(&room.work, &room.frame);
    bone_checked(&room.raster, &room.work, &room.frame, room.palette);
    bone_shape_checked(&room.raster, &room.work, &room.frame, room.palette);
    return room_ended(&room);
}
