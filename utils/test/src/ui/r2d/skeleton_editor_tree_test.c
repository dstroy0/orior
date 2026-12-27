// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// skeleton_editor_tree_test.c: the tree of the skeleton editor: its files, its folders, its edits and its rows. The
// check opens each skeleton of its own in a view and bakes it through the store of the sheets. Then it presses the
// view as a person does
#include "skeleton_editor_check.h"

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
    memor.set(&(MemoriaCfg){.dst = raster->pixels,
                            .val = 0,
                            .bytes = (unsigned long long)raster->width * raster->height * EMBED_SIZEOF(Color)});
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
    const R2dTextCfg typed = {
        .key = key, .text = s_base, .length = EMBED_SIZEOF(s_base) - 1u, .from = {5ULL, 0ULL}, .to = {5ULL, 0ULL}};
    text_replaced(&typed);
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
    (void)EMBED_CALL(r2d_text.cursor, R2dTextCfg, .key = key, .cursor = &cursor);
    cli_check((moved == (int)WORK_EDITED) && (shown_read().parenting == 0u) && (cursor.line == 12ULL) &&
                  view_holds(key, "slot root.trim attachment head\n") &&
                  view_holds(key, "skin default\nattachment root.trim.rim path\n") &&
                  view_holds(key, "skin girl\nattachment root.trim.head mesh path hat\nuvs 0 0 1 0 0 1\n"),
              "a press on the placeholder moves the mesh into the active skin, with the cursor on its statement");
    EMBED_CALL(window_work.released, WorkCfg, .work = work, .frame = frame);
    text_undone(key);
    (void)EMBED_CALL(r2d_skeleton_editor.step, R2dSkeletonEditorCfg, .key = key);
    cli_check(view_holds(key, s_dress), "one undo takes back Set Parent");
    (void)pressed(work, frame, R2D_SKELETONVIEW_ROWS + tree_row_found(REDDO2D_TREE_ATTACHMENT, "hat"));
    cli_check((pressed(work, frame, R2D_SKELETONVIEW_PROPERTIES + 1u) == (int)WORK_EDITED) &&
                  view_holds(key, "slot root.trim attachment placeholder\n") &&
                  view_holds(key, "skin girl\nattachment root.trim.placeholder mesh path hat\n"),
              "New Skin Placeholder moves the picked attachment into the active skin for a new placeholder");
    EMBED_CALL(window_work.released, WorkCfg, .work = work, .frame = frame);
    text_undone(key);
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
    text_undone(key);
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
    (void)field_typed(work, frame, "left\"paw");
    cli_check(shown_read().field_length == 4u, "the field takes no quote");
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
    (void)EMBED_CALL(r2d_text.whole, R2dTextCfg, .key = key, .each = text_copied, .context = made);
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
                  (pressed(work, frame, R2D_SKELETONVIEW_PROPERTIES + 3u) == (int)WORK_EDITED) &&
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
    char text[EMBED_SIZEOF(s_tidy) + 64u];
    VerbaLinea out = mmgr_line_over(text, EMBED_SIZEOF(text));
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
            (shown_read().mode == R2D_SKELETON_EDITOR_ANIMATE) && (shown_read().span != EMBED_NULL) &&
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
    char text[(2u * PATH_MAX_LEN) + EMBED_SIZEOF(s_rest) + 32u];
    VerbaLinea line = mmgr_line_over(text, EMBED_SIZEOF(text));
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
    char sounding[PATH_MAX_LEN + EMBED_SIZEOF(s_rest) + 32u];
    VerbaLinea line = mmgr_line_over(sounding, EMBED_SIZEOF(sounding));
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

// a digest of a record, whose value does not count here
#define CHECK_DIGEST "0123456789abcdef0123456789abcdef0123456789abcdef0123456789abcdef"

// the import that a PSD file of the node Images asks for, kept for the check
static char s_synced_path[REDDO2D_ART_PATH];
static Reddo2dPsdSettings s_synced;
static unsigned int s_syncs;

static int psd_synced(const char *path, const Reddo2dPsdSettings *settings)
{
    EMBED_CALL(cellul.copy, CatenaFinitaCfg, .dst = s_synced_path, .src = path, .cap = EMBED_SIZEOF(s_synced_path));
    s_synced = *settings;
    s_syncs += 1u;
    return 0;
}

// The PSD files of the node Images. Each has the button Sync and its path. Sync imports the file again with its
// settings, and a press on the path opens Import PSD with them. A file that is not there is a problem
static void files_psds_checked(Raster *raster, Work *work, const WindowFrame *frame, const Palette *palette)
{
    static const char s_rest[] =
        "/skel/gone.psd\nbone root length 4\nanimation walk\ntime 0\nroot.rotate(deg 0)\nend\n";
    char text[(3u * PATH_MAX_LEN) + EMBED_SIZEOF(s_rest) + 96u];
    char hero[PATH_MAX_LEN + 32u];
    VerbaLinea line = mmgr_line_over(hero, EMBED_SIZEOF(hero));
    mmgr_line_put(&line, s_root);
    mmgr_line_put(&line, "/media/hero.psd");
    cli_check(mmgr_line_finish(&line) != 0u, "the path of the PSD file is whole");
    line = mmgr_line_over(text, EMBED_SIZEOF(text));
    mmgr_line_put(&line, "skeleton layers\nsize 16 16\nfps 10\nimages ");
    mmgr_line_put(&line, s_root);
    mmgr_line_put(&line, "/media\npsd ");
    mmgr_line_put(&line, hero);
    mmgr_line_put(&line, " scale 0.5 delete true\npsd ");
    mmgr_line_put(&line, s_root);
    mmgr_line_put(&line, s_rest);
    cli_check(mmgr_line_finish(&line) != 0u, "the skeleton of the PSD files is whole");
    char folder[PATH_MAX_LEN];
    char path[PATH_MAX_LEN];
    EMBED_CALL(root_internal.full, JupyterRootCtx, .root = s_root, .relative = "media", .joined = folder);
    EMBED_CALL(root_internal.full, JupyterRootCtx, .root = s_root, .relative = "skel/layers.skeleton", .joined = path);
    cli_check(platform_folders_made(folder, 0755u), "media");
    file_written("media/hero.psd", "x");
    file_written("media/given.png", "x");
    file_written("media/other.png", "x");
    file_written("media/hero.import", "import psd hero.psd " CHECK_DIGEST "\nfile given.png " CHECK_DIGEST "\n");
    file_written("skel/layers.skeleton", text);
    char key_text[NAME_MAX_LEN];
    const char *const key = view_opened("skel/layers.skeleton", key_text);
    (void)EMBED_CALL(r2d_skeleton_editor.opened, R2dSkeletonEditorCfg, .key = key);
    EMBED_CALL(r2d_skeleton_exporter.begun, R2dSkeletonExporterCfg, .path = path, .imported = psd_synced);
    baked("skel/layers.skeleton", text, 1ULL);
    (void)editor_stepped(key, "skel/layers.skeleton");
    const unsigned int images = tree_row_found(REDDO2D_TREE_GROUP, "Images");
    (void)pressed(work, frame, R2D_SKELETONVIEW_ROWS + images);
    const R2dSkeletonEditorShown group = shown_read();
    cli_check((group.constraint.rows == 6u) &&
                  EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = group.constraint.row[3].text, .other = hero,
                             .cap = REDDO2D_CHAIN_BYTES) &&
                  (group.constraint.row[3].missing == 0u) && (group.constraint.row[5].missing == 1u),
              "the Inspector of Images has each PSD file, and knows the one that is not there");
    cli_check((group.tree[tree_row_found(REDDO2D_TREE_IMAGE, "given")].media_psd == 1u) &&
                  (group.tree[tree_row_found(REDDO2D_TREE_IMAGE, "other")].media_psd == 0u),
              "an image that the import of a PSD file wrote has its icon, and another image has not");
    cli_check((group.tree[images].warned == 1u) && (group.problems.rows == 1u) &&
                  (group.problems.row[0]->problem.kind == REDDO2D_PROBLEM_PSD) &&
                  EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = group.problems.row[0]->name,
                             .other = group.constraint.row[5].text, .cap = REDDO2D_CHAIN_BYTES),
              "a PSD file that is not there is a problem, and Images has its warning");
    drawn(raster, work, frame, palette);
    (void)list_pressed(work, frame, R2D_SKELETONVIEW_CONSTRAINT + (2u * R2D_SKELETONVIEW_CONSTRAINT_PARTS), 1u);
    cli_check((s_syncs == 1u) &&
                  EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = s_synced_path, .other = hero, .cap = PATH_MAX_LEN) &&
                  (s_synced.scale == 0.5f) && (s_synced.pad == 1u) && (s_synced.clears == 1u) &&
                  (s_synced.into == 1u) && (s_synced.replace == 0u),
              "Sync imports the file into the skeleton with its settings");
    (void)list_pressed(work, frame, R2D_SKELETONVIEW_CONSTRAINT + (3u * R2D_SKELETONVIEW_CONSTRAINT_PARTS), 1u);
    const R2dSkeletonEditorShown settled = shown_read();
    cli_check((s_syncs == 1u) && settled.panes.pane[R2D_SKELETON_PANE_PSD].open &&
                  (settled.exporter.psd.scale == 0.5f) && (settled.exporter.psd.into == 1u) &&
                  EMBED_CALL(cellul.eq, CatenaFinitaCfg,
                             .src = EMBED_CALL(r2d_skeleton_exporter.text, R2dSkeletonExporterCfg,
                                               .at = R2D_SKELETON_EXPORTER_PSD_PATH),
                             .other = hero, .cap = PATH_MAX_LEN),
              "a press on the path opens Import PSD with the file and its settings");
    EMBED_CALL(r2d_skeleton_panes.turned, R2dSkeletonEditorCfg, .at = R2D_SKELETON_PANE_PSD);
    file_written("skel/gone.psd", "x");
    (void)list_pressed(work, frame, R2D_SKELETONVIEW_PROPERTIES, 1u);
    cli_check((shown_read().constraint.row[5].missing == 0u) && (shown_read().problems.rows == 0u),
              "Refresh finds a PSD file that came back");
    EMBED_CALL(r2d_skeleton_editor.closed, R2dSkeletonEditorCfg, .key = key);
    view_ended(key);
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
    (void)EMBED_CALL(r2d_text.whole, R2dTextCfg, .key = key, .each = text_copied, .context = made);
    baked("skel/twin.skeleton", made, 2ULL);
    (void)EMBED_CALL(r2d_skeleton_editor.step, R2dSkeletonEditorCfg, .key = key);
    cli_check((shown_read().picked_row == tree_row_found(REDDO2D_TREE_SKIN, "red2")) &&
                  (shown_read().properties == R2D_SKELETON_PROPERTIES_SKIN),
              "the new skin is the pick in the tree");
    text_undone(key);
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
    cli_check(EMBED_CALL(r2d_text.cursor, R2dTextCfg, .key = key, .cursor = &cursor) &&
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

// the row after the row `label` typed, which has no label of its own
static int constraint_next_typed(Work *work, const WindowFrame *frame, const char *label, const char *text)
{
    const unsigned int row = constraint_row(label) + 1u;
    (void)pressed(work, frame, R2D_SKELETONVIEW_CONSTRAINT + (row * R2D_SKELETONVIEW_CONSTRAINT_PARTS));
    (void)field_typed(work, frame, text);
    return key_typed(work, frame, "Enter");
}

// 1 where the row after the row `label` shows `text`
static int constraint_next_shows(const char *label, const char *text)
{
    const R2dSkeletonEditorShown shown = shown_read();
    const unsigned int at = constraint_row(label) + 1u;
    return (at < shown.constraint.rows) && EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = shown.constraint.row[at].text,
                                                      .other = text, .cap = REDDO2D_CHAIN_BYTES);
}

// New Slider of an animation, and the properties of the slider, as Spine 4.3 gives them. A slider with a bone has the
// range of a property in place of its frame
static void slider_checked(Raster *raster, Work *work, const WindowFrame *frame, const Palette *palette)
{
    static const char s_lever[] = "skeleton lever\n"
                                  "x -8\n"
                                  "y -8\n"
                                  "size 16 16\n"
                                  "fps 10\n"
                                  "bone root\n"
                                  "bone root.knob x 2 length 4\n"
                                  "animation turn\n"
                                  "time 0\n"
                                  "root.rotate(deg 0)\n"
                                  "time 1\n"
                                  "root.rotate(deg 90)\n"
                                  "end\n"
                                  "animation rest\n"
                                  "time 0\n"
                                  "root.rotate(deg 0)\n"
                                  "end\n";
    file_written("skel/lever.skeleton", s_lever);
    char key_text[NAME_MAX_LEN];
    const char *const key = view_opened("skel/lever.skeleton", key_text);
    (void)EMBED_CALL(r2d_skeleton_editor.opened, R2dSkeletonEditorCfg, .key = key);
    baked("skel/lever.skeleton", s_lever, 1ULL);
    (void)editor_stepped(key, "skel/lever.skeleton");
    (void)row_pressed(work, frame, REDDO2D_TREE_ANIMATION, "turn");
    drawn(raster, work, frame, palette);
    cli_check((shown_read().properties == R2D_SKELETON_PROPERTIES_ANIMATION) &&
                  (pressed(work, frame, R2D_SKELETONVIEW_PROPERTIES + 2u) == (int)WORK_EDITED) &&
                  view_holds(key, "\nslider slider animation turn\nanimation turn\n"),
              "New Slider puts a slider of the animation before it");
    EMBED_CALL(r2d_skeleton_editor.moded, R2dSkeletonEditorCfg, .mode = R2D_SKELETON_EDITOR_SETUP);
    drawn(raster, work, frame, palette);
    cli_check(constraint_shows("Animation", "turn") && constraint_shows("Bone", "") && constraint_shows("Frame", "0") &&
                  constraint_shows("Mix", "100") && (constraint_row("From") == shown_read().constraint.rows),
              "the new slider is the selection, and shows its frame and its mix");
    cli_check((constraint_typed(work, frame, "Frame", "5") == (int)WORK_EDITED) &&
                  view_holds(key, "slider slider animation turn time 0.5\n") && constraint_shows("Frame", "5"),
              "the frame goes into the statement as seconds");
    arm_undone(work, frame, key);
    cli_check((constraint_pressed(work, frame, "Loop", 0u) == (int)WORK_EDITED) &&
                  view_holds(key, "slider slider animation turn loop true\n"),
              "Loop turns on");
    arm_undone(work, frame, key);
    cli_check((constraint_pressed(work, frame, "Bone", R2D_SKELETONVIEW_CONSTRAINT_PENCIL) == (int)WORK_TAKEN) &&
                  (row_pressed(work, frame, REDDO2D_TREE_BONE, "knob") == (int)WORK_EDITED) &&
                  view_holds(key, "slider slider animation turn bone root.knob max 1\n") &&
                  constraint_shows("Bone", "knob"),
              "the pencil of Bone takes a bone, and the range ends at the last frame");
    drawn(raster, work, frame, palette);
    cli_check((constraint_row("Frame") == shown_read().constraint.rows) && constraint_next_shows("From", "1") &&
                  constraint_next_shows("To", "10"),
              "a slider with a bone shows the range of the property and of the frames, and no frame");
    cli_check((constraint_next_typed(work, frame, "From", "100") == (int)WORK_EDITED) &&
                  view_holds(key, "bone root.knob max 1 scale 0.01\n") && constraint_next_shows("From", "100"),
              "the end of the range writes the seconds of a unit");
    drawn(raster, work, frame, palette);
    cli_check((constraint_typed(work, frame, "From", "50") == (int)WORK_EDITED) &&
                  view_holds(key, "bone root.knob max 1 scale 0.02 from 50\n") && constraint_next_shows("From", "100"),
              "a new start of the range keeps its end");
    arm_undone(work, frame, key);
    cli_check(view_holds(key, "bone root.knob max 1 scale 0.01\n"), "one undo takes both values back");
    drawn(raster, work, frame, palette);
    const unsigned int scales = R2D_SKELETONVIEW_CONSTRAINT +
                                ((constraint_row("From") - 1u) * R2D_SKELETONVIEW_CONSTRAINT_PARTS) +
                                R2D_SKELETONVIEW_CONSTRAINT_CHOICE;
    cli_check((pressed(work, frame, scales + 1u) == (int)WORK_EDITED) && view_holds(key, " property scaleY\n") &&
                  (shown_read().constraint.row[constraint_row("From") - 1u].lit == 1u),
              "a press on Scale Y sets the property");
    arm_undone(work, frame, key);
    drawn(raster, work, frame, palette);
    cli_check((constraint_pressed(work, frame, "Animation", R2D_SKELETONVIEW_CONSTRAINT_PENCIL) == (int)WORK_TAKEN) &&
                  (row_pressed(work, frame, REDDO2D_TREE_ANIMATION, "rest") == (int)WORK_EDITED) &&
                  view_holds(key, "slider slider animation rest bone root.knob max 1 scale 0.01\n") &&
                  constraint_shows("Animation", "rest"),
              "the pencil of Animation takes another animation");
    drawn(raster, work, frame, palette);
    cli_check((constraint_pressed(work, frame, "Bone", R2D_SKELETONVIEW_CONSTRAINT_CLEAR) == (int)WORK_EDITED) &&
                  view_holds(key, "slider slider animation rest max 1 scale 0.01\n") && constraint_shows("Frame", "0"),
              "the button next to Bone takes the bone out, and the frame shows again");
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
    cli_check((key_typed(work, frame, "Mod+V") == (int)WORK_EDITED) &&
                  view_holds(key, "transform twin bones root.hand target root.goal order 1 local true localTarget true "
                                  "x 3 mixX 0.5 mixY 0.25\n") &&
                  constraint_shows("Translate X Offset", "3") && constraint_shows("Translate X Mix", "50"),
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

// a press on the select button of the type `type`, and its release. 1 where the selection changed
static int related_pressed(Work *work, const WindowFrame *frame, unsigned int type)
{
    const int answer = pressed(work, frame, R2D_SKELETONVIEW_RELATED_BUTTONS + type);
    EMBED_CALL(window_work.released, WorkCfg, .work = work, .frame = frame);
    (void)EMBED_CALL(r2d_skeleton_editor.step, R2dSkeletonEditorCfg, .key = EMBED_NULL);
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
    cli_check((hand->warned == 0u) && (arm->warned == 0u) && (glove->warned == 1u) && (sway->warned == 1u) &&
                  (follow->warned == 0u),
              "an attachment and a constraint show their warnings in the tree, and a bone has none");
    cli_check((follow->inactive == 1u) && (sway->inactive == 0u) && (arm->inactive == 0u),
              "a constraint whose mixes are all 0 is inactive in the tree");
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

// the line from 0 of the cursor of the text of the view `key`
static unsigned long long cursor_row(const char *key)
{
    Position cursor = {0ULL, 0ULL};
    (void)EMBED_CALL(r2d_text.cursor, R2dTextCfg, .key = key, .cursor = &cursor);
    return cursor.line;
}

// 1 where the Dopesheet shows the bones of `names`, in that order, a space after each name
static int sheet_bones_shown(const char *names)
{
    const R2dSkeletonEditorShown shown = shown_read();
    char said[CHECK_COPY];
    VerbaLinea line = mmgr_line_over(said, EMBED_SIZEOF(said));
    for (unsigned int row = 0u; row < shown.sheet_rows; row += 1u)
    {
        if (shown.sheet[row].kind == REDDO2D_DOPESHEET_RECORD)
        {
            (void)mmgr_line_put(&line, shown.sheet[row].name);
            (void)mmgr_line_put(&line, " ");
        }
    }
    return (mmgr_line_finish(&line) != 0ULL) &&
           EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = said, .other = names, .cap = EMBED_SIZEOF(said));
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
    static CheckRoom room;
    if (!room_begun(&room, "skeleton_editor_tree_tree"))
    {
        return cli_on_check();
    }
    files_node_checked(&room.raster, &room.work, &room.frame, room.palette);
    files_psds_checked(&room.raster, &room.work, &room.frame, room.palette);
    files_dropped_checked(&room.work, &room.frame);
    folds_checked(&room.raster, &room.work, &room.frame, room.palette);
    parent_checked(&room.work, &room.frame);
    duplicate_checked(&room.work, &room.frame);
    tree_edit_checked(&room.work, &room.frame);
    rows_checked(&room.work, &room.frame);
    folders_checked(&room.raster, &room.work, &room.frame, room.palette);
    choose_checked(&room.raster, &room.work, &room.frame, room.palette);
    slider_checked(&room.raster, &room.work, &room.frame, room.palette);
    settings_checked(&room.raster, &room.work, &room.frame, room.palette);
    notes_checked(&room.raster, &room.work, &room.frame, room.palette);
    warnings_checked(&room.raster, &room.work, &room.frame, room.palette);
    several_checked(&room.work, &room.frame);
    row_items_checked(&room.work, &room.frame);
    bone_rows_checked(&room.work, &room.frame);
    return room_ended(&room);
}
