// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// skeleton_edit.h: the changes of the panes of skeleton_editor.c. Each call reads the records
// through `state`. It writes no record but those that its caller gives it in the members `own_`. The
// calls hold no state
#ifndef R2D_SKELETON_EDIT_H
#define R2D_SKELETON_EDIT_H
#include "skeleton_call.h"

// the records, and the values that a call takes
typedef struct
{
    const SkeletonState *state;
    SkeletonBone *own_bone;
    SheetBoxEdge *own_box_edge;
    SkeletonChanges *own_changes;
    SkeletonChoose *own_choose;
    Reddo2dEditVertices *own_compensate_made;
    R2dSkeletonCurveDrag *own_curve_drag;
    SkeletonDeform *own_deform;
    Reddo2dEditVertices *own_deform_taken;
    SkeletonSheet *own_dopesheet;
    SkeletonEvent *own_event;
    SkeletonField *own_field;
    SkeletonGhosts *own_ghosts;
    SkeletonGraph *own_graph;
    SkeletonHidden *own_hidden;
    R2dSkeletonPhysics *own_physics;
    SkeletonPicked *own_picked;
    SkeletonPicks *own_picks;
    SkeletonPicture *own_picture;
    Color *own_picture_pixels;
    SkeletonRegionDrag *own_region_drag;
    SkeletonRowSets *own_row_sets;
    SkeletonShape *own_shape;
    SheetDrag *own_sheet_drag;
    SkeletonTimeline *own_timeline;
    R2dSkeletonVertexOrder *own_transforms_order;
    SkeletonTree *own_tree;
    SkeletonTreeEdit *own_tree_edit;
    SkeletonVertexDrag *own_vertex_drag;
    R2dSkeletonVertexWrite *own_vertex_write;
    SkeletonViewport *own_viewport;
    R2dSkeletonWires *own_wires;
    R2dSkeletonChangeKeys *write_out;
    unsigned int lead;
    int inherits;
    const Reddo2dSkeleton *skeleton;
    void *context;
    const CompensateRead *read;
    Reddo2dPose *poses;
    const unsigned long long *picks;
    unsigned int row;
    int on;
    unsigned int records;
    int each;
    float place;
    const char *key;
    unsigned int vertex;
    unsigned long long line_u64;
    unsigned long long *bit;
    unsigned int bone;
    const Reddo2dPose *pose;
    const R2dSkeletonEditorCfg *args;
    const WindowImageRowCfg *args_read;
    unsigned int animation;
    const Reddo2dDopesheetRow *rows;
    unsigned int rows_count;
    const Reddo2dDopesheetKey *keys_read;
    unsigned int keys_count;
    R2dSkeletonSheetView view;
    unsigned long long now_ms;
    const Reddo2dEditVertices *made_read;
    const R2dSkeletonFolds *folds;
    const R2dSkeletonGraphRow *row_read;
    int set_i32;
    int selected;
    R2dSkeletonEditorShown *shown_out_out;
    float rise;
    float start;
    int anchored;
    const R2dSkeletonVertexRead *read_read;
    unsigned int line;
    unsigned int key_u32;
    unsigned int count;
    const Reddo2dAttachment *attachment;
    unsigned int slot_u32;
} SkeletonEditCfg;

// the work of `r2d_skeleton_editor_row` (skeleton_editor.h)
int skeleton_edit_row_called(const SkeletonEditCfg *args);
// the work of `r2d_skeleton_bone_tipped` (skeleton_editor.h)
int skeleton_edit_bone_tipped_called(const SkeletonEditCfg *args);
// the bones of a change into `write`: the bone `lead` and each selected bone, without those that Inherit locks
void skeleton_edit_bone_keys_picked(const SkeletonEditCfg *args);
// The box of the drag kept where its release at `now_ms` comes a pause after its last move
void skeleton_edit_box_kept(const SkeletonEditCfg *args);
// the drag of an edge ended, and each kept box scaled as the keys were
void skeleton_edit_box_edge_released(const SkeletonEditCfg *args);
// Each row of a curve of the Graph given the points of the same curve in the store: their place and their count.
// A store of another animation gives none
void skeleton_edit_store_matched(const SkeletonEditCfg *args);
// a bit for each kind of constraint that New can make for the selected bones
unsigned int skeleton_edit_choose_offered(const SkeletonEditCfg *args);
// the chains of the selected bones as the list, in the order of the table. The bone on show stands for no selection
void skeleton_edit_choose_selection_read(const SkeletonEditCfg *args);
void skeleton_edit_choose_selection_read_used(const void *call, const Reddo2dSkeleton *skeleton, void *context);
// The deforms of the move of `read` given to the pose on show in animate mode. An attachment takes one where the move
// changes it, or where Images keeps it in its place
void skeleton_edit_compensate_deformed(const SkeletonEditCfg *args);
// the rows of the selected constraints marked in the tree, where the selection has several
void skeleton_edit_constraint_picks_states(const SkeletonEditCfg *args);
// the drag and the box of the keys of the Graph ended
void skeleton_edit_curve_released(const SkeletonEditCfg *args);
// the vertices `made` of the attachment that their `slot` shows in `pose` kept as its deform, with no key
void skeleton_edit_deform_moved(const SkeletonEditCfg *args);
// The vertices of the attachment `at` of the read at the frame on show become its deform, where its `slot` shows it
// there. The answer of the read is 1 where the editor keeps them
void skeleton_edit_deform_taken(const SkeletonEditCfg *args);
void skeleton_edit_deform_taken_used(const void *call, const Reddo2dSkeleton *skeleton, void *context);
// the work of `r2d_skeleton_duplicate_opened` (skeleton_editor.h)
int skeleton_edit_duplicate_opened_called(const SkeletonEditCfg *args);
// the work of `r2d_skeleton_duplicate_put` (skeleton_editor.h)
unsigned int skeleton_edit_duplicate_put_called(const SkeletonEditCfg *args);
// the pane of Delete, Rename and Duplicate of the tree closed with no change
void skeleton_edit_tree_edit_closed(const SkeletonEditCfg *args);
// the state of the key button of each event in the tree
void skeleton_edit_event_states(const SkeletonEditCfg *args);
// the work of `r2d_skeleton_field_closed` (skeleton_editor.h)
void skeleton_edit_field_closed_called(const SkeletonEditCfg *args);
// the rows that the filters leave, and those of them on show listed again
void skeleton_edit_fold_seen_listed(const SkeletonEditCfg *args);
// the matches of the search of the tree found again, and the text of its field taken as the search
void skeleton_edit_tree_searched(const SkeletonEditCfg *args);
// the text of the open field put into the search of the tree, where that field is open
void skeleton_edit_tree_search_typed(const SkeletonEditCfg *args);
// The states of the rows of the tree on show taken before a read makes its rows again. The put gives each new row its
// identity and its states from `folds`, and lists the rows on show
void skeleton_edit_folds_put(const SkeletonEditCfg *args);
// the work of `r2d_skeleton_fold_revealed` (skeleton_editor.h)
unsigned int skeleton_edit_fold_revealed_called(const SkeletonEditCfg *args);
// The dot of the curve row `row` set where `set` is 1, and else cleared. A set past the room of the dots leaves it
// clear
void skeleton_edit_graph_dot_put(const SkeletonEditCfg *args);
// The dot of each row of the Graph from the set dots. A record shows its dot where any of its curves does, and the
// overview where any curve does
void skeleton_edit_graph_dots_read(const SkeletonEditCfg *args);
// The dots of new rows turned on. `each` is 1 where the rows show each bone, and else the selection gives the bones.
// Each curve of selected bones turns on, and each curve of a few bones. With more bones, the curves of the first bone
// alone turn on
void skeleton_edit_graph_dots_begun(const SkeletonEditCfg *args);
// each key of the Graph selected where the selection holds its line
void skeleton_edit_graph_selected(const SkeletonEditCfg *args);
// the bones and the slots with a visibility dot in the state off, read from the rows of the tree
//
void skeleton_edit_hidden_read(const SkeletonEditCfg *args);
// the drag of the keys and the box of the Dopesheet ended
void skeleton_edit_keys_released(const SkeletonEditCfg *args);
// the edges of the last read, into `shown`
void skeleton_edit_wires_shown(const SkeletonEditCfg *args);
// the work of `r2d_skeleton_vertices_emptied` (skeleton_editor.h)
int skeleton_edit_vertices_emptied_called(const SkeletonEditCfg *args);
// The picked attachment of the view `key` moved to the placeholder of the row `row`, REDDO2D_NONE for a new one. Set
// Parent then ends. The line of the attachment from 1, or 0 where the text does not change
unsigned int skeleton_edit_parent_moved(const SkeletonEditCfg *args);
// the file of the row `row` into the selection with `on`, or out of it, in the lists and in the row
void skeleton_edit_files_row_lit(const SkeletonEditCfg *args);
// the file of the row `row` alone in the selection of files, or none for a row of another thing
void skeleton_edit_files_alone(const SkeletonEditCfg *args);
// the selection of the vertices emptied, and the vertex `vertex` selected where it is inside the bound
void skeleton_edit_paths_picks_put(const SkeletonEditCfg *args);
// the path of New put into `shown`, while New is the tool of Edit Path
void skeleton_edit_paths_new_shown(const SkeletonEditCfg *args);
// the word of the bits that holds the bit of the bone `bone`
unsigned long long *skeleton_edit_picks_word(const SkeletonEditCfg *args);
// 1 where the bone `bone` is in the selection of the bones
int skeleton_edit_bone_picked(const SkeletonEditCfg *args);
// a `slot` that is alone in the selection kept as the first of it
void skeleton_edit_picks_first_kept(const SkeletonEditCfg *args);
// The word of the selection for the row `row` of the tree, with its bit into `bit`. A row of a bone has one, and so has
// a row of an attachment that its `slot` shows. NULL for each other row
unsigned long long *skeleton_edit_picks_row(const SkeletonEditCfg *args);
// The word of the selection for the bone or the attachment whose statement is at the line `line` from 1, with its bit
// into `bit`. NULL where the line has neither
unsigned long long *skeleton_edit_picks_line(const SkeletonEditCfg *args);
// each row out of the selection that the rows keep
void skeleton_edit_rows_emptied(const SkeletonEditCfg *args);
// 1 where the selection has the row `row`
int skeleton_edit_row_held(const SkeletonEditCfg *args);
// The first row of the selection in the order of the tree, or the count of the rows. A constraint has its row under
// Constraints
unsigned int skeleton_edit_rows_first_held(const SkeletonEditCfg *args);
// the image of the image preview drawn, where it waits for its draw
void skeleton_edit_picture_drawn(const SkeletonEditCfg *args);
// The plot fitted to the keys and the handles of the curves whose dot is on. Where `selected` is 1, it fits the
// selected keys alone. Where those curves hold no selected key, it fits each key
void skeleton_edit_graph_fitted(const SkeletonEditCfg *args);
// the rows of the Graph moved with the pointer to `place`, in rows down the names
void skeleton_edit_graph_rows_panned(const SkeletonEditCfg *args);
// the pose bake of the changes ended, its cells given back, and its frame no longer on show
void skeleton_edit_pose_sheet_ended(const SkeletonEditCfg *args);
// The bones and the outlines on show from the pose `pose` of `skeleton`. A frame whose outlines pass the room of the
// editor shows none
void skeleton_edit_pose_bones_kept(const SkeletonEditCfg *args);
// The bones on show from a pose of `skeleton` in a temporary cell, with the changes. The cell goes back. With no
// pose bake open, this is the road of the bones while no change holds the pose bake
void skeleton_edit_pose_bones_put(const SkeletonEditCfg *args);
void skeleton_edit_pose_bones_put_used(const void *call, const Reddo2dSkeleton *skeleton, void *context);
// the bones of the selection now taken for the ghosts
void skeleton_edit_ghosts_bones_taken(const SkeletonEditCfg *args);
// the work of `r2d_skeleton_ghosts_buttoned` (skeleton_editor.h)
void skeleton_edit_ghosts_buttoned_called(const SkeletonEditCfg *args);
// the attachments in the box of the viewport put into the selection
void skeleton_edit_items_boxed(const SkeletonEditCfg *args);
void skeleton_edit_items_boxed_used(const void *call, const Reddo2dSkeleton *skeleton, void *context);
// The first mesh of `skeleton` whose image the last bake found larger than its statement gives it
//
void skeleton_edit_resize_followed(const SkeletonEditCfg *args);
// the block of the path at the line `line` written with the vertices `made` and the new value of the key `key`
void skeleton_edit_vertices_keyed_put(const SkeletonEditCfg *args);
// The block of the selected path written again with the key of the read turned. A path whose speed is not constant
// takes its `lengths` again, as Spine measures them with the new key. The selection keeps the new value
void skeleton_edit_vertices_keyed(const SkeletonEditCfg *args);
void skeleton_edit_vertices_keyed_used(const void *call, const Reddo2dSkeleton *skeleton, void *context);
// Each row and key that the Dopesheet gives into the tables of the editor, with the names that each row shows
void skeleton_edit_sheet_rows_put(const SkeletonEditCfg *args);
// the marks and the names of the keys of the animation `animation` of `skeleton` into the tables of the editor
void skeleton_edit_sheet_marks_put(const SkeletonEditCfg *args);
// The record of the cursor of the text in `skeleton`, which a paste takes, and the bones on show of the Dopesheet. Both
// come before the read of its rows
void skeleton_edit_sheet_target_found(const SkeletonEditCfg *args);
// the columns of `view` put on show
void skeleton_edit_sheet_view_put(const SkeletonEditCfg *args);
// The columns of the Dopesheet moved so that the frame on show stands at its left edge where it stands outside them.
// Only while Current is on
void skeleton_edit_sheet_current_kept(const SkeletonEditCfg *args);
// the work of `r2d_skeleton_timeline_slid` (skeleton_editor.h)
void skeleton_edit_timeline_slid_called(const SkeletonEditCfg *args);
// the work of `r2d_skeleton_timeline_fitted` (skeleton_editor.h)
void skeleton_edit_timeline_fitted_called(const SkeletonEditCfg *args);
// the work of `r2d_skeleton_sheet_stretched` (skeleton_editor.h)
int skeleton_edit_sheet_stretched_called(const SkeletonEditCfg *args);
// The rise `rise` of a drag of keys with the snaps of Spine, within the values `args->snap` of the pointer. `row` is
// the row of the key of the press, `start` its value at the press, and `anchored` 1 where a key holds the press.
// Shift and Alt flip key snapping for the move. The snap goes to the white line of the Graph
float skeleton_edit_rise_snapped(const SkeletonEditCfg *args);
// Room in the table of the editor for `count` rows. 1, or 0 where the pool gives no larger cell and the table keeps its
// old rows
int skeleton_edit_tree_room_taken(const SkeletonEditCfg *args);
// The rows of the picked group, `slot`, event, constraint and skin found again in the rows of `skeleton`. An event, a
// constraint and a skin keep their pick by their name, as an edit of the text can move their place
void skeleton_edit_tree_picks_found(const SkeletonEditCfg *args);
// The selected path, `boundingbox` or clip ended, with its vertices
void skeleton_edit_shape_cleared(const SkeletonEditCfg *args);
// the `slot` `slot` selected, with no vertex selected where the selection changes
void skeleton_edit_vertices_shaped(const SkeletonEditCfg *args);
// the type of the attachment `attachment` of the selection kept, and whether a path closes and has a constant speed
void skeleton_edit_vertices_kept(const SkeletonEditCfg *args);
// The line of the statement of the attachment of the selection found, and the drag begun where the read asks
void skeleton_edit_vertices_begun(const SkeletonEditCfg *args);
void skeleton_edit_vertices_begun_used(const void *call, const Reddo2dSkeleton *skeleton, void *context);
// The image at the place of the read becomes the selection, and a drag of the tool begins on it. An image that is the
// selection already changes nothing
void skeleton_edit_vertices_imaged(const SkeletonEditCfg *args);
void skeleton_edit_vertices_imaged_used(const void *call, const Reddo2dSkeleton *skeleton, void *context);
// the work of `r2d_skeleton_vertices_alike` (skeleton_editor.h)
int skeleton_edit_vertices_alike_called(const SkeletonEditCfg *args);
// The selected vertices moved to the place of the read, or changed by the tool of the drag. The block of their
// attachment is the write
void skeleton_edit_vertices_moved(const SkeletonEditCfg *args);
void skeleton_edit_vertices_moved_used(const void *call, const Reddo2dSkeleton *skeleton, void *context);
// the drag of vertices ended
void skeleton_edit_vertices_released(const SkeletonEditCfg *args);
// The selection found from the row of the tree at the line of the read: the attachment of a row whose `slot` shows
// it. A row of another kind ends the selection
void skeleton_edit_vertices_row_shaped(const SkeletonEditCfg *args);
void skeleton_edit_vertices_row_shaped_used(const void *call, const Reddo2dSkeleton *skeleton, void *context);
// the work of `r2d_skeleton_weights_boned` (skeleton_editor.h)
void skeleton_edit_weights_boned_called(const SkeletonEditCfg *args);
// the work of `r2d_skeleton_weights_emptied` (skeleton_editor.h)
int skeleton_edit_weights_emptied_called(const SkeletonEditCfg *args);

#endif
