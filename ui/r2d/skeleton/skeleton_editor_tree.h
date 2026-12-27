// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// skeleton_editor_tree.h: the calls of the skeleton editor (skeleton_editor.h) for the tree and its edits
#ifndef R2D_SKELETON_EDITOR_TREE_H
#define R2D_SKELETON_EDITOR_TREE_H
#include "skeleton_shown.h"

// The pane of Duplicate opened for the picked skin of the view `key`, with the options that the skin has a use for. 1,
// or 0 with no skin picked (skeleton_editor.c)
int r2d_skeleton_duplicate_opened(const R2dSkeletonEditorCfg *args);
// The option `at` of the pane turned on or off, where the pane shows it
void r2d_skeleton_duplicate_turned(const R2dSkeletonEditorCfg *args);
// Duplicate of Spine on the view `key`, with the options that are on. The new skin and the new keys go into the text as
// one step of undo, and the pane closes. The line of the new skin statement from 1, or 0 where the text does not change
unsigned int r2d_skeleton_duplicate_put(const R2dSkeletonEditorCfg *args);
// The row `at` of a drag, a skin or a skin placeholder of the active skin, put on the skin of the row `to` in setup
// mode. The pane of Duplicate then asks for the options, and its `put` gives the skin the copies. 1, or 0 where the
// skin takes none (skeleton_editor.c)
int r2d_skeleton_duplicate_merged(const R2dSkeletonEditorCfg *args);
// the pane of Duplicate closed with no change
void r2d_skeleton_duplicate_closed(const R2dSkeletonEditorCfg *args);

typedef struct
{
    int (*opened)(const R2dSkeletonEditorCfg *args);
    void (*turned)(const R2dSkeletonEditorCfg *args);
    unsigned int (*put)(const R2dSkeletonEditorCfg *args);
    void (*closed)(const R2dSkeletonEditorCfg *args);
    int (*merged)(const R2dSkeletonEditorCfg *args);
} R2dSkeletonDuplicateNs;
EMBED_TABLE_LAYOUT(R2dSkeletonDuplicateNs, opened, turned, put, closed, merged);
EMBED_TABLE_STORAGE R2dSkeletonDuplicateNs r2d_skeleton_duplicate EMBED_UNUSED = {
    .opened = r2d_skeleton_duplicate_opened,
    .turned = r2d_skeleton_duplicate_turned,
    .put = r2d_skeleton_duplicate_put,
    .closed = r2d_skeleton_duplicate_closed,
    .merged = r2d_skeleton_duplicate_merged,
};

// The pane of the edit `at` of R2D_SKELETON_TREE_* opened for the selected nodes of the tree of the view `key`. A skin
// has the pane of r2d_skeleton_duplicate for its Duplicate. 1, or 0 where the selection does not take the edit
// (skeleton_editor.c)
int r2d_skeleton_tree_opened(const R2dSkeletonEditorCfg *args);
// The option `at` of the pane turned on or off, where the pane shows it
void r2d_skeleton_tree_turned(const R2dSkeletonEditorCfg *args);
// The edit of the pane on the view `key`, as one step of undo. The copies of Duplicate become the selection, and Delete
// ends the selection. Rename asks for the next node, and it asks again where the name cannot stand. Each other pane
// closes. The line from 1 that the cursor of the text takes, or 0 where the text does not change
unsigned int r2d_skeleton_tree_put(const R2dSkeletonEditorCfg *args);
// the pane closed with no change
void r2d_skeleton_tree_closed(const R2dSkeletonEditorCfg *args);
// The row `at` put into the selection or out of it, as Ctrl with a press does it for a row of each kind. The second
// selects each row on show from the lead row to the row `at`, as Shift does it, and with `adds` at 1 the others stay.
// The answer is the line from 1 that the cursor of the text takes, or 0 for an empty selection (skeleton_editor.c)
unsigned int r2d_skeleton_tree_added(const R2dSkeletonEditorCfg *args);
unsigned int r2d_skeleton_tree_ranged(const R2dSkeletonEditorCfg *args);
// The records of the folder of the row `at` as the new selection. With `every` at 1 those of the folders in it go in
// too. The answer is the line from 1 that the cursor of the text takes, or 0 where the row has none (skeleton_editor.c)
unsigned int r2d_skeleton_tree_gathered(const R2dSkeletonEditorCfg *args);
// The selection ended. The active animation stays, and it is then not the selection (skeleton_editor.c)
void r2d_skeleton_tree_deselected(const R2dSkeletonEditorCfg *args);
// The nodes of the type `at` of R2D_SKELETON_RELATED_* that the selection belongs to or uses, as the new selection. The
// answer is the line from 1 that the cursor of the text takes, or 0 where there is none
unsigned int r2d_skeleton_tree_linked(const R2dSkeletonEditorCfg *args);
// `Export` of the selected skins, attachments and animations in the view `key` turned on or off, as one step of undo.
// Each one takes the state that the lead one goes to. 1, or 0 where the text does not change (skeleton_editor.c)
int r2d_skeleton_tree_exported(const R2dSkeletonEditorCfg *args);
// New Folder: the selected records of the kind of the lead one go into a new folder beside them. The folder becomes the
// selection, and the pane of Rename asks for its name. 1, or 0 where the text does not change (skeleton_editor.c)
int r2d_skeleton_tree_foldered(const R2dSkeletonEditorCfg *args);
// The selection, a record or a folder of the row `at`, put into the folder of the row `to`. That is a folder, a record
// in it, or the group for no folder. 1, or 0 where the text does not change (skeleton_editor.c)
int r2d_skeleton_tree_dropped(const R2dSkeletonEditorCfg *args);
// The row `at` of a drag put on the row `to`, in setup mode. One of them is a skin, and the other is a bone, a
// constraint or a folder of constraints. The skin takes each of them, as Add to Skin does. Each selected node goes with
// the row of the drag. 1, or 0 where the text does not change (skeleton_editor.c)
int r2d_skeleton_tree_skinned(const R2dSkeletonEditorCfg *args);

typedef struct
{
    int (*opened)(const R2dSkeletonEditorCfg *args);
    void (*turned)(const R2dSkeletonEditorCfg *args);
    unsigned int (*put)(const R2dSkeletonEditorCfg *args);
    void (*closed)(const R2dSkeletonEditorCfg *args);
    unsigned int (*added)(const R2dSkeletonEditorCfg *args);
    unsigned int (*ranged)(const R2dSkeletonEditorCfg *args);
    unsigned int (*gathered)(const R2dSkeletonEditorCfg *args);
    void (*deselected)(const R2dSkeletonEditorCfg *args);
    unsigned int (*linked)(const R2dSkeletonEditorCfg *args);
    int (*exported)(const R2dSkeletonEditorCfg *args);
    int (*foldered)(const R2dSkeletonEditorCfg *args);
    int (*dropped)(const R2dSkeletonEditorCfg *args);
    int (*skinned)(const R2dSkeletonEditorCfg *args);
} R2dSkeletonTreeNs;
EMBED_TABLE_LAYOUT(R2dSkeletonTreeNs, opened, turned, put, closed, added, ranged, gathered, deselected, linked,
                   exported, foldered, dropped, skinned);
EMBED_TABLE_STORAGE R2dSkeletonTreeNs r2d_skeleton_tree EMBED_UNUSED = {
    .opened = r2d_skeleton_tree_opened,
    .turned = r2d_skeleton_tree_turned,
    .put = r2d_skeleton_tree_put,
    .closed = r2d_skeleton_tree_closed,
    .added = r2d_skeleton_tree_added,
    .ranged = r2d_skeleton_tree_ranged,
    .gathered = r2d_skeleton_tree_gathered,
    .deselected = r2d_skeleton_tree_deselected,
    .linked = r2d_skeleton_tree_linked,
    .exported = r2d_skeleton_tree_exported,
    .foldered = r2d_skeleton_tree_foldered,
    .dropped = r2d_skeleton_tree_dropped,
    .skinned = r2d_skeleton_tree_skinned,
};

// The picker of the system opened for the folder of the picked group, Images or Audio. 1 where it opened
// (skeleton_editor.c)
int r2d_skeleton_files_browsing(const R2dSkeletonEditorCfg *args);
// The folder that a person chose there put into the text of the view `key`, once. 1 where the text changed
int r2d_skeleton_files_browsed(const R2dSkeletonEditorCfg *args);
// Refresh of Spine: the files under Images and Audio read again, and the rows of the tree with them. A change of a file
// beside the skeleton does this too
void r2d_skeleton_files_refreshed(const R2dSkeletonEditorCfg *args);
// The lines that `lines` gives for the open skeleton of the view `key` put into its text, as one step of undo. The
// files read again, as for Refresh. 1, or 0 where the call refuses or the text does not read
int r2d_skeleton_files_merged(const R2dSkeletonEditorCfg *args);

// The file of the row `at` put into the selection of files, or taken out of it, as a press with Ctrl does. With `every`
// each file on show from the pick to that row goes in, as a press with Shift does, and with `adds` the others stay
void r2d_skeleton_files_lit(const R2dSkeletonEditorCfg *args);
// The selected files dropped on the row `at` of the tree, in setup mode, as one step of undo. An audio file on an event
// gives the event its audio path.
//
// An image on a bone makes a `slot` there with a region of the image, and one on a `slot` makes the region in it. An
// image on an attachment takes the transform of that attachment. For a skin placeholder, the active skin takes the
// image there. The first new attachment is the selection. Its line from 1, or that of the event, and 0 where the text
// does not change
unsigned int r2d_skeleton_files_dropped(const R2dSkeletonEditorCfg *args);
// the selected images dropped on the viewport at the place `x`, `y` of the world, each in a new `slot` of the root bone
unsigned int r2d_skeleton_files_placed(const R2dSkeletonEditorCfg *args);

typedef struct
{
    int (*browsing)(const R2dSkeletonEditorCfg *args);
    int (*browsed)(const R2dSkeletonEditorCfg *args);
    void (*refreshed)(const R2dSkeletonEditorCfg *args);
    void (*lit)(const R2dSkeletonEditorCfg *args);
    unsigned int (*dropped)(const R2dSkeletonEditorCfg *args);
    unsigned int (*placed)(const R2dSkeletonEditorCfg *args);
    int (*merged)(const R2dSkeletonEditorCfg *args);
} R2dSkeletonFilesNs;
EMBED_TABLE_LAYOUT(R2dSkeletonFilesNs, browsing, browsed, refreshed, lit, dropped, placed, merged);
EMBED_TABLE_STORAGE R2dSkeletonFilesNs r2d_skeleton_files EMBED_UNUSED = {
    .browsing = r2d_skeleton_files_browsing,
    .browsed = r2d_skeleton_files_browsed,
    .refreshed = r2d_skeleton_files_refreshed,
    .lit = r2d_skeleton_files_lit,
    .dropped = r2d_skeleton_files_dropped,
    .placed = r2d_skeleton_files_placed,
    .merged = r2d_skeleton_files_merged,
};

// New of a constraint of the kind `at`, REDDO2D_CONSTRAINT_*, for the selected bones of the view `key`. The next press
// is its target, and a second call ends the mode. A physics constraint goes into the text at once. The answer is the
// line of its statement, 0 while the text does not change (skeleton_editor.c). The next three are in that file
unsigned int r2d_skeleton_choose_begun(const R2dSkeletonEditorCfg *args);
// The pencil of the name in the row `at` of the properties turned on or off. With `on` 1 the name goes out of the
// constraint at once. The answer is as for a new constraint
unsigned int r2d_skeleton_choose_turned(const R2dSkeletonEditorCfg *args);
// A press in the mode, on the statement at the line `line` from 1, 0 for none. With `on` 1 the press is in the viewport
// at `x`, `y`, and one on no bone makes the target there. The answer is as for a new constraint
unsigned int r2d_skeleton_choose_put(const R2dSkeletonEditorCfg *args);
void r2d_skeleton_choose_ended(const R2dSkeletonEditorCfg *args);

typedef struct
{
    unsigned int (*begun)(const R2dSkeletonEditorCfg *args);
    unsigned int (*turned)(const R2dSkeletonEditorCfg *args);
    unsigned int (*put)(const R2dSkeletonEditorCfg *args);
    void (*ended)(const R2dSkeletonEditorCfg *args);
} R2dSkeletonChooseNs;
EMBED_TABLE_LAYOUT(R2dSkeletonChooseNs, begun, turned, put, ended);
EMBED_TABLE_STORAGE R2dSkeletonChooseNs r2d_skeleton_choose EMBED_UNUSED = {
    .begun = r2d_skeleton_choose_begun,
    .turned = r2d_skeleton_choose_turned,
    .put = r2d_skeleton_choose_put,
    .ended = r2d_skeleton_choose_ended,
};

// what Set Parent takes while it is on: an attachment, the selected bones, the selected image files or the selected
// slots
#define R2D_SKELETON_PARENTING_ATTACHMENT 1u
#define R2D_SKELETON_PARENTING_BONE 2u
#define R2D_SKELETON_PARENTING_IMAGE 3u
#define R2D_SKELETON_PARENTING_SLOT 4u
// Set Parent of Spine turned on or off for the picked attachment, or for the selected bones or slots in setup mode. In
// animate mode it takes an attachment only while a skin is active (skeleton_editor.c)
void r2d_skeleton_parent_turned(const R2dSkeletonEditorCfg *args);
// The picked attachment of the view `key` moved into the active skin, for the skin placeholder of the row `at` of the
// tree. The change goes into the text as one step of undo, and Set Parent ends. The line of the attachment from 1, or 0
// where the text does not change
unsigned int r2d_skeleton_parent_put(const R2dSkeletonEditorCfg *args);
// New Skin Placeholder of Spine for the picked attachment of the view `key`. The attachment moves into the active skin
// for a new placeholder of its `slot`, as one step of undo. The line of the attachment from 1, or 0 where the text does
// not change
unsigned int r2d_skeleton_parent_made(const R2dSkeletonEditorCfg *args);
// The selected bones of the view `key` moved under the bone of the row `at` of the tree, as one step of undo. Each
// keeps its place in the world and stays the selection, and Set Parent ends. The line of a moved bone from 1, or 0
// where no bone moves (skeleton_editor.c)
unsigned int r2d_skeleton_parent_bone_put(const R2dSkeletonEditorCfg *args);
// The selected slots of the view `key` moved to the bone of the row `at` of the tree, as one step of undo. The
// attachments keep their places in the world, and the slots stay the selection. The line of a `slot` from 1, or 0 where
// no `slot` moves (skeleton_editor.c)
unsigned int r2d_skeleton_parent_slots_put(const R2dSkeletonEditorCfg *args);
// The picked attachment of the view `key` moved to the row `at` of the tree in setup mode, as one step of undo. A
// `slot` takes it, and a bone gets a new `slot` for it. With a skin active, a skin placeholder takes it into that skin.
// In a `slot` it keeps its place in the world. The line of the attachment from 1, or 0 where it does not move
// (skeleton_editor.c)
unsigned int r2d_skeleton_parent_attachment_put(const R2dSkeletonEditorCfg *args);
// New Bone of Spine at the tip of the bone on show of the view `key`, as one step of undo. The new bone is the
// selection. Its line from 1, or 0 where the text does not change (skeleton_editor.c)
unsigned int r2d_skeleton_parent_grown(const R2dSkeletonEditorCfg *args);

typedef struct
{
    void (*turned)(const R2dSkeletonEditorCfg *args);
    unsigned int (*put)(const R2dSkeletonEditorCfg *args);
    unsigned int (*made)(const R2dSkeletonEditorCfg *args);
    unsigned int (*bone_put)(const R2dSkeletonEditorCfg *args);
    unsigned int (*slots_put)(const R2dSkeletonEditorCfg *args);
    unsigned int (*attachment_put)(const R2dSkeletonEditorCfg *args);
    unsigned int (*grown)(const R2dSkeletonEditorCfg *args);
} R2dSkeletonParentNs;
EMBED_TABLE_LAYOUT(R2dSkeletonParentNs, turned, put, made, bone_put, slots_put, attachment_put, grown);
EMBED_TABLE_STORAGE R2dSkeletonParentNs r2d_skeleton_parent EMBED_UNUSED = {
    .turned = r2d_skeleton_parent_turned,
    .put = r2d_skeleton_parent_put,
    .made = r2d_skeleton_parent_made,
    .bone_put = r2d_skeleton_parent_bone_put,
    .slots_put = r2d_skeleton_parent_slots_put,
    .attachment_put = r2d_skeleton_parent_attachment_put,
    .grown = r2d_skeleton_parent_grown,
};

// the groups of the selection, one for each digit, and the two steps through its history
#define R2D_SKELETON_SELECT_GROUPS 10u
#define R2D_SKELETON_SELECT_BACK 10u
#define R2D_SKELETON_SELECT_FORWARD 11u

// The row of the tree of the group `at` from 0, or of the selection a step back or forward for the two numbers above.
// The view then selects that row, and `put` gives it its bones and its vertices. REDDO2D_NONE where there is none
// (skeleton_editor.c). The next two are in that file too
unsigned int r2d_skeleton_select_found(const R2dSkeletonEditorCfg *args);
// the selected bones and vertices of the selection that `found` gave last
void r2d_skeleton_select_put(const R2dSkeletonEditorCfg *args);
// the selection on now kept as the group `at` from 0
void r2d_skeleton_select_stored(const R2dSkeletonEditorCfg *args);

// the calls of the history and the groups of the selection
typedef struct
{
    unsigned int (*found)(const R2dSkeletonEditorCfg *args);
    void (*put)(const R2dSkeletonEditorCfg *args);
    void (*stored)(const R2dSkeletonEditorCfg *args);
} R2dSkeletonSelectNs;
EMBED_TABLE_LAYOUT(R2dSkeletonSelectNs, found, put, stored);
EMBED_TABLE_STORAGE R2dSkeletonSelectNs r2d_skeleton_select EMBED_UNUSED = {
    .found = r2d_skeleton_select_found,
    .put = r2d_skeleton_select_put,
    .stored = r2d_skeleton_select_stored,
};

// The keys that a word of the Inspector turns. Closed and Constant Speed are those of a path, and Inverse and Convex
// those of a clip
#define R2D_SKELETON_SHAPE_CLOSED 0u
#define R2D_SKELETON_SHAPE_CONSTANT 1u
#define R2D_SKELETON_SHAPE_INVERSE 2u
#define R2D_SKELETON_SHAPE_CONVEX 3u
#define R2D_SKELETON_SHAPE_KEYS 4u

// A press at `x`, `y` in the units of the pose on a vertex of an outline, inside `grip` of it. Where `at` is 0, only
// the vertices of the selection count, and else those of each outline. The press selects the attachment and the
// vertex, and with `adds` the vertex goes into the selection or out of it. A press without `adds`
// begins a drag of the selected vertices. The answer is the line of the statement of the attachment from 1, or 0 for
// no vertex (skeleton_editor.c)
unsigned long long r2d_skeleton_vertices_pressed(const R2dSkeletonEditorCfg *args);
// A double press with Ctrl at `x`, `y` on a vertex of the selection in animate mode, inside `grip` of it. Each deformed
// vertex becomes the selection where that vertex has a mark, else each vertex with none, as in Spine. 1, or 0 for no
// vertex there (skeleton_editor.c)
int r2d_skeleton_vertices_alike(const R2dSkeletonEditorCfg *args);
// A drag of the tool of the toolbar on the selected attachment begun, from the press at `x`, `y` in empty space.
// Rotate, Translate and Scale change the selected vertices, or each vertex where the selection has none. A release with
// no move deselects the vertices. 1, or 0 with no attachment as the selection or a tool that takes none
// (skeleton_editor.c)
int r2d_skeleton_vertices_tooled(const R2dSkeletonEditorCfg *args);
// A press at `x`, `y` inside the image of a region or of a mesh that is not the selection. The one in front becomes the
// selection, and a drag of the tool of the toolbar begins on it. The answer is the line of its statement from 1. It is
// 0 for no such image, in the edit of a path or a mesh, or with Shear or the Pose tool. With `adds` at 1, or for an
// image among several selected things, the answer is the line alone (skeleton_editor.c)
unsigned long long r2d_skeleton_vertices_imaged(const R2dSkeletonEditorCfg *args);
// The row of the tree at the line `line` from 1 pressed. A path, a `boundingbox`, a clip, a mesh or a region that its
// `slot` shows becomes the selection, and a row of another kind ends the selection
void r2d_skeleton_vertices_shaped(const R2dSkeletonEditorCfg *args);
// The key `at` of R2D_SKELETON_SHAPE_* of the selected path turned in its statement. 1 where the text changed
int r2d_skeleton_vertices_keyed(const R2dSkeletonEditorCfg *args);
// The selected vertices of the selected mesh deselected, and the mesh stays the selection. 1, or 0 where the selection
// is no mesh or has no vertex (skeleton_editor.c)
int r2d_skeleton_vertices_emptied(const R2dSkeletonEditorCfg *args);

// A press on the paperclip icon of the row `at` of the tree, in the view `key`. The `slot` then shows the attachment,
// or none where it showed that attachment. In animate mode the change waits for a key, or Auto Key keys it. 1 where the
// text changed (skeleton_editor.c)
int r2d_skeleton_visible_turned(const R2dSkeletonEditorCfg *args);
// A press on the key button of the `slot` of the row `at`. The attachment that the `slot` shows takes a key at the
// frame on show. 1 where the text changed (skeleton_editor.c)
int r2d_skeleton_visible_keyed(const R2dSkeletonEditorCfg *args);

typedef struct
{
    int (*turned)(const R2dSkeletonEditorCfg *args);
    int (*keyed)(const R2dSkeletonEditorCfg *args);
} R2dSkeletonVisibleNs;
EMBED_TABLE_LAYOUT(R2dSkeletonVisibleNs, turned, keyed);
EMBED_TABLE_STORAGE R2dSkeletonVisibleNs r2d_skeleton_visible EMBED_UNUSED = {
    .turned = r2d_skeleton_visible_turned,
    .keyed = r2d_skeleton_visible_keyed,
};

// The row `at` of the tree closed or opened, the other of its two states. With `every`, each row under it
// takes the same state, as Alt does in Unity
void r2d_skeleton_fold_turned(const R2dSkeletonEditorCfg *args);
// Each closed row over the record of the line `line` opened. The answer is the place of the row of the record among the
// rows on show, or REDDO2D_NONE where the tree has no such row
unsigned int r2d_skeleton_fold_revealed(const R2dSkeletonEditorCfg *args);
// The selected rows closed with `on`, or opened, and each row under them with them, as Collapse and Expand of Spine.
// With `every` or with no selection, each row of the tree. Expand of the whole tree leaves the skins as they are
void r2d_skeleton_fold_put(const R2dSkeletonEditorCfg *args);
// The row on show after the lead row of the selection with `on`, or the row before it. With no selection, the first row
// of the tree. The answer is REDDO2D_NONE where there is none
unsigned int r2d_skeleton_fold_stepped(const R2dSkeletonEditorCfg *args);

// the arrows of the tree
typedef struct
{
    void (*turned)(const R2dSkeletonEditorCfg *args);
    unsigned int (*revealed)(const R2dSkeletonEditorCfg *args);
    void (*put)(const R2dSkeletonEditorCfg *args);
    unsigned int (*stepped)(const R2dSkeletonEditorCfg *args);
} R2dSkeletonFoldNs;
EMBED_TABLE_LAYOUT(R2dSkeletonFoldNs, turned, revealed, put, stepped);
EMBED_TABLE_STORAGE R2dSkeletonFoldNs r2d_skeleton_fold EMBED_UNUSED = {
    .turned = r2d_skeleton_fold_turned,
    .revealed = r2d_skeleton_fold_revealed,
    .put = r2d_skeleton_fold_put,
    .stepped = r2d_skeleton_fold_stepped,
};

// The menu of the filters of the tree opened with `on`, or closed (skeleton_editor.c)
void r2d_skeleton_tree_filter_opened(const R2dSkeletonEditorCfg *args);
// The types of the bits `at` shown alone. With `adds`, they go where each of them shows, and else they join. The
// filters go on
void r2d_skeleton_tree_filter_picked(const R2dSkeletonEditorCfg *args);
// A press on a button for the types of the bits `at`. They go where one of them shows, and else they join. With the
// filters off, the press starts from all types
void r2d_skeleton_tree_filter_pressed(const R2dSkeletonEditorCfg *args);
// the filters turned on or off
void r2d_skeleton_tree_filter_turned(const R2dSkeletonEditorCfg *args);
// Text search filters of Spine turned on or off. The filters go on with it
void r2d_skeleton_tree_filter_searched(const R2dSkeletonEditorCfg *args);
// Reset of Spine: each type shows, and Text search filters goes off
void r2d_skeleton_tree_filter_reset(const R2dSkeletonEditorCfg *args);

// the filters of the tree
typedef struct
{
    void (*opened)(const R2dSkeletonEditorCfg *args);
    void (*picked)(const R2dSkeletonEditorCfg *args);
    void (*pressed)(const R2dSkeletonEditorCfg *args);
    void (*turned)(const R2dSkeletonEditorCfg *args);
    void (*searched)(const R2dSkeletonEditorCfg *args);
    void (*reset)(const R2dSkeletonEditorCfg *args);
} R2dSkeletonTreeFilterNs;
EMBED_TABLE_LAYOUT(R2dSkeletonTreeFilterNs, opened, picked, pressed, turned, searched, reset);
EMBED_TABLE_STORAGE R2dSkeletonTreeFilterNs r2d_skeleton_tree_filter EMBED_UNUSED = {
    .opened = r2d_skeleton_tree_filter_opened,
    .picked = r2d_skeleton_tree_filter_picked,
    .pressed = r2d_skeleton_tree_filter_pressed,
    .turned = r2d_skeleton_tree_filter_turned,
    .searched = r2d_skeleton_tree_filter_searched,
    .reset = r2d_skeleton_tree_filter_reset,
};

// The row of the next match of the search after the lead row of the selection with `on`, or of the one before it. The
// search goes round at the ends of the tree. REDDO2D_NONE where no row that the filters show matches
// (skeleton_editor.c)
unsigned int r2d_skeleton_search_stepped(const R2dSkeletonEditorCfg *args);
// the text of the search emptied, and its field closed
void r2d_skeleton_search_cleared(const R2dSkeletonEditorCfg *args);

// the text search of the tree
typedef struct
{
    unsigned int (*stepped)(const R2dSkeletonEditorCfg *args);
    void (*cleared)(const R2dSkeletonEditorCfg *args);
} R2dSkeletonSearchNs;
EMBED_TABLE_LAYOUT(R2dSkeletonSearchNs, stepped, cleared);
EMBED_TABLE_STORAGE R2dSkeletonSearchNs r2d_skeleton_search EMBED_UNUSED = {
    .stepped = r2d_skeleton_search_stepped,
    .cleared = r2d_skeleton_search_cleared,
};

// The image preview of the tree, as in Spine. The pointer rests at `now_ms` on the row `at` of the tree, or on no row
// with an image where `at` is REDDO2D_NONE. `on` is 0 for a pointer off the tree (skeleton_editor.c).
//
// The image of a `slot`, a region or a mesh shows after a rest, and the viewport shows its attachment. While it shows,
// each other row of the tree shows its image at once. With Tooltips off, no rest shows an image
void r2d_skeleton_picture_pointed(const R2dSkeletonEditorCfg *args);
// F1 of Spine: the image of the row under the pointer with no rest, with Tooltips off too. 1 where a row has one
int r2d_skeleton_picture_asked(const R2dSkeletonEditorCfg *args);

// the image preview of the tree
typedef struct
{
    void (*pointed)(const R2dSkeletonEditorCfg *args);
    int (*asked)(const R2dSkeletonEditorCfg *args);
} R2dSkeletonPictureNs;
EMBED_TABLE_LAYOUT(R2dSkeletonPictureNs, pointed, asked);
EMBED_TABLE_STORAGE R2dSkeletonPictureNs r2d_skeleton_picture EMBED_UNUSED = {
    .pointed = r2d_skeleton_picture_pointed,
    .asked = r2d_skeleton_picture_asked,
};

// The pane of Find and replace opened with `on` at 1, with its field Find open, or closed (skeleton_editor.c)
void r2d_skeleton_replace_opened(const R2dSkeletonEditorCfg *args);
// the option `at` turned, R2D_SKELETON_REPLACE_CASE and those after it
void r2d_skeleton_replace_turned(const R2dSkeletonEditorCfg *args);
// the scope `at` picked, R2D_SKELETON_REPLACE_PROJECT and those after it
void r2d_skeleton_replace_scoped(const R2dSkeletonEditorCfg *args);
// Field of Spine: the paths with `on` at 1, or the names
void r2d_skeleton_replace_fielded(const R2dSkeletonEditorCfg *args);
// the type `at` picked alone, REDDO2D_FIND_*, or turned with `adds`
void r2d_skeleton_replace_typed(const R2dSkeletonEditorCfg *args);
// the check of the match `at` turned, or with `every` the check of each match put on with `on` and off with none
void r2d_skeleton_replace_checked(const R2dSkeletonEditorCfg *args);
// the matches on show moved by `rows`, no further than the last one
void r2d_skeleton_replace_scrolled(const R2dSkeletonEditorCfg *args);
// Select of Spine: the matches with a check as the selection of the tree. The answer is the line of the first one from
// 1, 0 for none
unsigned int r2d_skeleton_replace_selected(const R2dSkeletonEditorCfg *args);
// Replace of Spine in the text of the view `key`, as one step of undo. Each match with a check whose new name can go
// takes it, and an image keeps its `path`. 1 where the text changed
int r2d_skeleton_replace_put(const R2dSkeletonEditorCfg *args);

// Find and replace over the names and the paths of the tree
typedef struct
{
    void (*opened)(const R2dSkeletonEditorCfg *args);
    void (*turned)(const R2dSkeletonEditorCfg *args);
    void (*scoped)(const R2dSkeletonEditorCfg *args);
    void (*fielded)(const R2dSkeletonEditorCfg *args);
    void (*typed)(const R2dSkeletonEditorCfg *args);
    void (*checked)(const R2dSkeletonEditorCfg *args);
    void (*scrolled)(const R2dSkeletonEditorCfg *args);
    unsigned int (*selected)(const R2dSkeletonEditorCfg *args);
    int (*put)(const R2dSkeletonEditorCfg *args);
} R2dSkeletonReplaceNs;
EMBED_TABLE_LAYOUT(R2dSkeletonReplaceNs, opened, turned, scoped, fielded, typed, checked, scrolled, selected, put);
EMBED_TABLE_STORAGE R2dSkeletonReplaceNs r2d_skeleton_replace EMBED_UNUSED = {
    .opened = r2d_skeleton_replace_opened,
    .turned = r2d_skeleton_replace_turned,
    .scoped = r2d_skeleton_replace_scoped,
    .fielded = r2d_skeleton_replace_fielded,
    .typed = r2d_skeleton_replace_typed,
    .checked = r2d_skeleton_replace_checked,
    .scrolled = r2d_skeleton_replace_scrolled,
    .selected = r2d_skeleton_replace_selected,
    .put = r2d_skeleton_replace_put,
};

// A press on the visibility dot of the row `at` of the tree, a bone or a `slot`. The dot takes the other of its two
// states, and with `every` each dot under it takes the same state (skeleton_editor.c)
void r2d_skeleton_hide_turned(const R2dSkeletonEditorCfg *args);
// each bone and each `slot` on show in the viewport again (skeleton_editor.c)
void r2d_skeleton_hide_none(const R2dSkeletonEditorCfg *args);

typedef struct
{
    void (*turned)(const R2dSkeletonEditorCfg *args);
    void (*none)(const R2dSkeletonEditorCfg *args);
} R2dSkeletonHideNs;
EMBED_TABLE_LAYOUT(R2dSkeletonHideNs, turned, none);
EMBED_TABLE_STORAGE R2dSkeletonHideNs r2d_skeleton_hide EMBED_UNUSED = {
    .turned = r2d_skeleton_hide_turned,
    .none = r2d_skeleton_hide_none,
};

#endif
