// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// skeleton_act.h: the changes of the panes of skeleton_editor.c. Each call reads the records
// through `state`. It writes no record but those that its caller gives it in the members `own_`. The
// calls hold no state
#ifndef R2D_SKELETON_ACT_H
#define R2D_SKELETON_ACT_H
#include "skeleton_edit.h"

// the records, and the values that a call takes
typedef struct
{
    const SkeletonState *state;
    char (*own_bone_lengths)[R2D_SKELETON_FIELD_BYTES];
    R2dSkeletonPickedDrag *own_bones;
    Reddo2dEditVertices *own_bones_vertices;
    BoneColor *own_color;
    char *own_color_text;
    R2dSkeletonConstraintPicks *own_constraint_picks;
    R2dSkeletonConstraintPicks *own_constraint_picks_last;
    SkeletonSheet *own_dopesheet;
    SkeletonDrawn *own_drawn;
    R2dSkeletonGhost *own_ghost_list;
    SkeletonGhosts *own_ghosts;
    R2dSkeletonGhost *own_ghosts_spare;
    SkeletonGraph *own_graph;
    SkeletonHidden *own_hidden;
    SkeletonHighlight *own_highlight;
    SkeletonKeyPicks *own_key_picks;
    unsigned int *own_keys_under;
    float *own_mesh_borders;
    Reddo2dEditMesh *own_mesh_made;
    Reddo2dEditMesh *own_mesh_text;
    SkeletonPathNew *own_new;
    R2dSkeletonPanesShown *own_panes;
    Reddo2dEditVertices *own_paths_made;
    unsigned int *own_paths_sources;
    Reddo2dEditVertices *own_paths_taken;
    R2dSkeletonPhysics *own_physics;
    SkeletonPicked *own_picked;
    SkeletonPicks *own_picks;
    SkeletonPicture *own_picture;
    Color *own_picture_pixels;
    SkeletonPlay *own_play;
    SkeletonPlayback *own_playback;
    SkeletonPreview *own_preview;
    SkeletonRegionDrag *own_region_drag;
    SkeletonShape *own_shape;
    R2dSkeletonKeySelected *own_sheet_selected;
    SkeletonMeshEdit *own_mesh_edit;
    SkeletonSlot *own_slot;
    SkeletonSoft *own_soft;
    R2dSkeletonSplitPane *own_split;
    char *own_split_text;
    unsigned int *own_sync_count;
    unsigned long long *own_sync_curves;
    R2dSkeletonToastShown *own_toast;
    SkeletonTransforms *own_transforms;
    Reddo2dEditDrag *own_transforms_alone;
    R2dSkeletonVertexOrder *own_transforms_order;
    R2dSkeletonBonesSet *own_transforms_set;
    Reddo2dEditVertices *own_transforms_vertices;
    SkeletonTree *own_tree;
    SkeletonVertexDrag *own_vertex_drag;
    R2dSkeletonVertexWrite *own_vertex_write;
    SkeletonViewport *own_viewport;
    SkeletonWeights *own_weights;
    char (*own_weights_copied_names)[REDDO2D_CHAIN_BYTES];
    Reddo2dEditMesh *own_weights_kept;
    unsigned int *own_weights_lines;
    R2dSkeletonWeightsLock *own_weights_locks;
    Reddo2dEditWeights *own_weights_made;
    char (*own_weights_names)[REDDO2D_CHAIN_BYTES];
    Reddo2dEditWeights *own_weights_other;
    SkeletonWeightsOthers *own_weights_others;
    Reddo2dEditVertices *own_weights_set;
    Reddo2dEditVertices *own_weights_set_made;
    Reddo2dEditWeights *own_weights_table;
    unsigned int *own_weights_welds;
    R2dSkeletonWires *own_wires;
    const char *key;
    void (*use)(const Reddo2dSkeleton *skeleton, void *context);
    R2dSkeletonAttachmentMove *read_out;
    int joins;
    R2dSkeletonChangeKeys *write_out;
    char act;
    float operand;
    unsigned int field;
    unsigned int kind;
    const char *path;
    unsigned int count;
    GhostShape *shape;
    GhostShape *shapes;
    int loops;
    const R2dSkeletonGhost *ghost;
    Color *plane;
    R2dSkeletonGhostPixels *out;
    float frame;
    int drawn;
    const R2dSkeletonEditorCfg *args;
    void (*moved_out)(const R2dSkeletonPlotCfg *args);
    unsigned int line;
    const unsigned int *lines;
    unsigned int under;
    int adds;
    unsigned int at;
    R2dSkeletonSkinLink *read_skin_link;
    unsigned int first;
    unsigned int one;
    unsigned int other;
    const Reddo2dSkeleton *skeleton;
    void *context;
    unsigned int change;
    MeshEditRead *read_mesh_edit_read;
    const Reddo2dPose *pose;
    const Reddo2dEditMesh *made;
    R2dSkeletonVertexRead *read_vertex_read;
    R2dSkeletonChangeOrder *ordered;
    unsigned int drag;
    unsigned long long now_ms;
    unsigned int part;
    unsigned int names;
    const char *key_word;
    const char *word;
    float steps;
    Reddo2dPose *pose_out;
    unsigned int *count_out;
    int (*change_out)(const Reddo2dEditCfg *args);
    int (*changed_out)(const void *call, const Reddo2dEditCfg *edits);
    const void *call;
    const Reddo2dEditCfg *args_read;
    const EachTextLengthCfg *args_each_text_length_cfg;
    float x;
    float y;
    const R2dSkeletonBoneShown *bone;
    const R2dSkeletonSlotShown *slot_read;
    R2dSkeletonPickerShown *shown_out_out;
    const unsigned long long *picks;
    unsigned long long line_u64;
    R2dSkeletonPreviewShown *shown_preview_shown;
    R2dSkeletonSlotShown *shown_out_slot_shown;
    R2dSkeletonSplitShown *shown_out_split_shown;
    const Reddo2dKey *key_read;
    R2dSkeletonTreeEditShown *shown_out_tree_edit_shown;
    const Reddo2dEditMesh *from_edit_mesh;
    Reddo2dEditMesh *mesh_out;
    const R2dSkeletonPickedPress *press_read;
    unsigned int *own_out;
    unsigned int axes;
    int begins;
    int written;
    const Reddo2dEditVertices *set_read;
    const Reddo2dEditMesh *mesh;
    Reddo2dEditVertices *made_out;
    Reddo2dEditMesh *mesh_made;
    const R2dSkeletonEditorCfg *press_editor_cfg;
    int opens;
} SkeletonActCfg;

// The open pane and the numbers of the picker into `shown_out`. They come from the bone `bone` or the `slot` `slot` on
// show
void skeleton_act_picker_shown(const SkeletonActCfg *args);
// The write put into the text of the view, with the cursor still on the statement of the bone on show. The rows of the
// tree and the properties follow the text before the next bake. 1 where the text changed
int skeleton_act_bone_keys_put(const SkeletonActCfg *args);
// The value `word` for the key `key_word` of each selected bone, NULL to take the key out. `drag` is the step of undo,
// one of VIEW_DRAG_*. 1 where the text changed
int skeleton_act_bone_key_put(const SkeletonActCfg *args);
// The length of each selected bone after the act `act` with the number `operand`. No length is below 0
int skeleton_act_bone_length_put(const SkeletonActCfg *args);
// the length of the bone on show moved by `steps`. 1 where the text changed
int skeleton_act_bone_length_stepped(const SkeletonActCfg *args);
// the state of Split into `shown_out`, and the text of its number for the field
void skeleton_act_split_shown(const SkeletonActCfg *args);
// The path `path` put into the text of the view `key` for the files of the kind `kind`, as one step of undo. The cursor
// stays on its statement. 1 where the text changed
int skeleton_act_files_path_put(const SkeletonActCfg *args);
// the order of `ordered` put into the text of the view `key`. 1 where the text changed
int skeleton_act_ordered_put(const SkeletonActCfg *args);
// The selected constraints found again in `skeleton` by their names, as a change of the text can move their places
void skeleton_act_constraint_picks_followed(const SkeletonActCfg *args);
// The state of the key button of the deform of each row of the tree that is an attachment with vertices
//
void skeleton_act_deform_states(const SkeletonActCfg *args);
// The rows of Draw Order laid again where the order on show is another one
void skeleton_act_drawn_laid(const SkeletonActCfg *args);
// what the pane of Delete, Rename and Duplicate of the tree shows, and the edits that the selection takes, into
// `shown_out`
void skeleton_act_tree_edit_shown(const SkeletonActCfg *args);
// the keys of the curves on show at the frame on show put into the selection
void skeleton_act_favor_shown_selected(const SkeletonActCfg *args);
// The number of the open field `field` of the bar put. The frame field shows its frame, and a box sets its end of the
// loop range, or clears it where it is empty. Each end is the last frame at most
void skeleton_act_field_bar_put(const SkeletonActCfg *args);
// the work of `r2d_skeleton_hide_turned` (skeleton_editor.h)
void skeleton_act_hide_turned_called(const SkeletonActCfg *args);
// the `under` sorted lines at `lines` chosen in the selection, for a press on the key of the line `line`
void skeleton_act_keys_lines_chosen(const SkeletonActCfg *args);
// the keys under the key `at` chosen
void skeleton_act_keys_under_chosen(const SkeletonActCfg *args);
// The key whose statement is at `line` chosen. Without `adds`, a key outside the selection becomes the whole selection.
// With `adds`, the key joins the selection, or leaves it where the selection holds it
void skeleton_act_line_chosen(const SkeletonActCfg *args);
// The statements of `read` put into the text of the view `key`. The first write is the state `first` of a step of undo,
// and the others join it. 1, or 0 where the text does not change
int skeleton_act_link_lines_written(const SkeletonActCfg *args);
// The picked record put into the active skin, or out of the skin of its row, in the text of the view `key`. The
// writes are one step of undo. A pick by the skin icon takes it out of each opened skin. 1, or 0 where the text does
// not change
int skeleton_act_link_written(const SkeletonActCfg *args);
// The nodes `one` and `other` linked, where one of them is a skin and the other is a bone or a constraint. 1, or 0
// where the text does not change
int skeleton_act_link_nodes_written(const SkeletonActCfg *args);
// The sides of the image near a vertex of the drag, while Deformed is on. The answer holds the two ends of each in the
// frame, and their count goes into `count_out`
const float *skeleton_act_mesh_borders(const SkeletonActCfg *args);
// The mesh `made` of the attachment `at` onto the run of the read, in place of the mesh of the text
void skeleton_act_mesh_run_made(const SkeletonActCfg *args);
// The change of the read made from the mesh of the text of `skeleton`, and written onto its run
void skeleton_act_mesh_change_run(const SkeletonActCfg *args);
void skeleton_act_mesh_change_run_used(const void *call, const Reddo2dSkeleton *skeleton, void *context);
// The change `change` of the mesh whose statement is at the line `line` of the view `key`, put into its text. The rest
// is as for skeleton_editor_mesh_changed, and the pick stays. The new line of the statement, or 0 where the change
// refuses
unsigned int skeleton_act_mesh_line_changed(const SkeletonActCfg *args);
// The change `change` of the mesh written into the text of the view on show. `args` has the values that the change
// takes. The change works on `mesh_read` of `args`, or on the mesh of the text where that is NULL. `drag` is the step
// of undo of the write. The mesh of the edit mode is then the new mesh. 1, or 0 where the change refuses
//
int skeleton_act_mesh_changed(const SkeletonActCfg *args);
// The text of the read with the corners of the image in place of its mesh, given to the pose bake
void skeleton_act_mesh_corners_put(const SkeletonActCfg *args);
void skeleton_act_mesh_corners_put_used(const void *call, const Reddo2dSkeleton *skeleton, void *context);
// the text of the view given to the pose bake, as Edit Mesh shows it
void skeleton_act_mesh_text(const SkeletonActCfg *args);
void skeleton_act_mesh_text_used(const EachTextLengthCfg *args);
// the change `change` of the statement of the picked mesh of the tree. 1 where the text changed
int skeleton_act_mesh_head_changed(const SkeletonActCfg *args);
// The run that `use` makes with `read`, put into the text of the view `key`. It joins the step of undo with `joins` at
// 1. The line that the cursor takes, 0 where the text does not change
unsigned int skeleton_act_attachment_parent_put(const SkeletonActCfg *args);
// the work of `r2d_skeleton_paths_picked` (skeleton_editor.h)
void skeleton_act_paths_picked_called(const SkeletonActCfg *args);
// The run of the read put into the text of the view `key` as the step of undo `drag`. The cursor goes to the statement
// of the attachment, and its row in the tree stays lit. 1 where the text changed
int skeleton_act_paths_put(const SkeletonActCfg *args);
// The edit of a press on the path `at` of the selection, with the vertices of the path taken from `pose`. The edit
// finds the vertex at the press. As the tool and the count of presses ask, it deletes the knot of the vertex or puts a
// new knot on a curve. The answer goes into the read
void skeleton_act_paths_edited(const SkeletonActCfg *args);
// The press on the path of the selection, read from the setup pose of `skeleton`
void skeleton_act_paths_pressed(const SkeletonActCfg *args);
void skeleton_act_paths_pressed_used(const void *call, const Reddo2dSkeleton *skeleton, void *context);
// the work of `r2d_skeleton_paths_pressed` (skeleton_editor.h)
unsigned int skeleton_act_paths_pressed_called(const SkeletonActCfg *args);
// New begun on the path of the selection in the view `key`, with each vertex deleted
void skeleton_act_paths_new_begun(const SkeletonActCfg *args);
// The vertices of New onto the run of the read, in the block of the attachment `at`. A path takes its `closed` too, and
// the strip shows it before the next bake. The vertices are all new, and the deform keys of the attachment go
void skeleton_act_new_put(const SkeletonActCfg *args);
// The press of New at the place of the read, in the setup pose of `skeleton`. A press on the first knot closes the
// path, and another press puts a new knot after the last. A path of two knots or more goes into the block of the path.
// A press on a vertex of a polygon holds it, and a double press deletes it
void skeleton_act_new_pressed(const SkeletonActCfg *args);
void skeleton_act_new_pressed_used(const void *call, const Reddo2dSkeleton *skeleton, void *context);
// A press of New, with the R2D_SKELETON_PATH_* answer of r2d_skeleton_paths_pressed
unsigned int skeleton_act_paths_new_pressed(const SkeletonActCfg *args);
// The handles of the knot `vertex` of New pulled to the place of the read, or that vertex of a polygon moved there. The
// block takes the vertices where they are enough for the text
void skeleton_act_new_pulled(const SkeletonActCfg *args);
void skeleton_act_new_pulled_used(const void *call, const Reddo2dSkeleton *skeleton, void *context);
// The handles of the new knot pulled to `x`, `y` in the view `key`. 1 where the view shows a change
int skeleton_act_paths_new_dragged(const SkeletonActCfg *args);
// the selection emptied, and kept for the bones of the text now
void skeleton_act_picks_emptied(const SkeletonActCfg *args);
// the bones of the bits `picks` put into an empty selection, with the cursor at the line `line` from 1
//
void skeleton_act_picks_put(const SkeletonActCfg *args);
// the work of `r2d_skeleton_bones_picked` (skeleton_editor.h)
unsigned long long skeleton_act_bones_picked_called(const SkeletonActCfg *args);
// the viewport and the image drawn again for the row under the pointer, or as they are with no preview
void skeleton_act_picture_changed(const SkeletonActCfg *args);
// the rest of the pointer on an image ended at `now_ms`. 1 where the image preview then shows
int skeleton_act_picture_followed(const SkeletonActCfg *args);
// the work of `r2d_skeleton_picture_pointed` (skeleton_editor.h)
void skeleton_act_picture_pointed_called(const SkeletonActCfg *args);
// the work of `r2d_skeleton_picture_asked` (skeleton_editor.h)
int skeleton_act_picture_asked_called(const SkeletonActCfg *args);
// The span of the animation `at` of the sheet read into the editor. It has no frames where the store holds none
void skeleton_act_play_span_read(const SkeletonActCfg *args);
// the place `part` parts after the frame `at` put on show, with no play
void skeleton_act_position_put(const SkeletonActCfg *args);
// The pose of the play at `now_ms`, between the frame on show and the next one. 1 where it is time for one. A play with
// Repeat on holds the end of the animation, where no frame follows
int skeleton_act_playback_between_shown(const SkeletonActCfg *args);
// the work of `r2d_skeleton_playback_released` (skeleton_editor.h)
int skeleton_act_playback_released_called(const SkeletonActCfg *args);
// the work of `r2d_skeleton_graph_dotted` (skeleton_editor.h)
void skeleton_act_graph_dotted_called(const SkeletonActCfg *args);
// The plot of the press moved to the pointer by the rule `moved`, or the rows of the Graph. 1 where a drag holds them
int skeleton_act_graph_dragged(const SkeletonActCfg *args);
// the pose bake begun from the text of `args`
void skeleton_act_pose_begun(const SkeletonActCfg *args);
void skeleton_act_pose_begun_used(const EachTextLengthCfg *args);
// The frame of the pose bake drawn from a pose of its skeleton with the changes, and the bones on show from that pose.
// The pose takes a temporary cell, which goes back. The frame of the pose bake then stands in place of the frame of the
// store. 1 where the frame draws
int skeleton_act_pose_sheet_drawn(const SkeletonActCfg *args);
// the pose bake begun from the text of the view where it is not open. 1 where it is open
int skeleton_act_pose_sheet_opened(const SkeletonActCfg *args);
// The bones on show posed from the changes or in the active skin. The pose bake begins where it is not open, and its
// frame shows. Else, or where the pose bake does not begin, the bones come from a read of the text of the view
void skeleton_act_pose_bones_posed(const SkeletonActCfg *args);
// The light of the bone or the attachment under the pointer drawn into its pixels, from the pose `pose`. The draw runs
// again only where what it shows changed
int skeleton_act_highlight_drawn(const SkeletonActCfg *args);
// the pose bake open for the ghosts, begun where it is not. 1 where it is open
int skeleton_act_ghosts_sheet_begun(const SkeletonActCfg *args);
// The pose at the frame `frame` in the pose bake, with no slots but those of the bones of the ghosts. The frame draws
// where `drawn` is 1, and the outlines go into `shape` where it is not NULL. 1 where the pose bake is open
int skeleton_act_ghosts_posed(const SkeletonActCfg *args);
// the outlines at the frame `frame` into `shape`, from the bake or from a pose. 1 where they are there
int skeleton_act_ghosts_shaped(const SkeletonActCfg *args);
// the lines of Motion Vectors on the sides whose checks are on. `shapes` has room for two shapes
void skeleton_act_ghosts_motion_listed(const SkeletonActCfg *args);
// The pixels of the ghost `ghost` into `out`. `plane` has room for a frame of the bake, whose rows go there. The pose
// bake keeps the pixels of a pose. 1 where the pixels are there
int skeleton_act_ghosts_pixels(const SkeletonActCfg *args);
// The `count` ghosts of the list drawn, each one once: its images onto the layer, and its Xray as lines. `shape` has
// room for the outlines of a pose
void skeleton_act_ghosts_drawn(const SkeletonActCfg *args);
// the ghosts of the frame on show made: the list, then the layer and the lines
void skeleton_act_ghosts_made(const SkeletonActCfg *args);
// the Preview as the view shows it, into `shown`
void skeleton_act_preview_shown(const SkeletonActCfg *args);
// The attachments on show whose outline meets the box of the viewport put into the selection
void skeleton_act_items_boxed(const SkeletonActCfg *args);
// the work of `r2d_skeleton_resize_answered` (skeleton_editor.h)
unsigned int skeleton_act_resize_answered_called(const SkeletonActCfg *args);
// the work of `r2d_skeleton_vertices_keyed` (skeleton_editor.h)
int skeleton_act_vertices_keyed_called(const SkeletonActCfg *args);
// The selection after an edit from the `count` selected keys before it, of `names` keys in all. A key with the name of
// a selected key stands selected at its new line. A selected key whose name no key has can keep its line. The edit
// must keep the count of keys, and a key must stand at that line
void skeleton_act_sheet_selected_found(const SkeletonActCfg *args);
// the work of `r2d_skeleton_sheet_expanded` (skeleton_editor.h)
void skeleton_act_sheet_expanded_called(const SkeletonActCfg *args);
// the visibility dot of each row of the tree that is a skin
void skeleton_act_skin_states(const SkeletonActCfg *args);
// the properties of the picked `slot` into `shown_out`
void skeleton_act_slot_shown(const SkeletonActCfg *args);
// The table of the curves on show in the Graph, made from its rows and sorted once
void skeleton_act_sync_found(const SkeletonActCfg *args);
// 1 where the Graph shows a curve of the timeline `timeline` of the record at `target`, or where Sync is off
//
int skeleton_act_sync_kept(const SkeletonActCfg *args);
// The attachment `at` of the selection with its drag, NULL past the last. The attachment of the cursor is one also
// where the selection has no other thing
const Reddo2dEditDrag *skeleton_act_transforms_item(const SkeletonActCfg *args);
// the selected bones and attachments of `skeleton` in the pose `pose` copied. An empty selection keeps the last copy
void skeleton_act_transforms_bones_copied(const SkeletonActCfg *args);
// the transforms of the selected bones and attachments of `skeleton` kept for a paste
void skeleton_act_transforms_copied(const SkeletonActCfg *args);
void skeleton_act_transforms_copied_used(const void *call, const Reddo2dSkeleton *skeleton, void *context);
// the work of `r2d_skeleton_transform_copied` (skeleton_editor.h)
int skeleton_act_transform_copied_called(const SkeletonActCfg *args);
// the attachments of the selection put into the set of the paste, on the changed bones
void skeleton_act_transforms_items_pasted(const SkeletonActCfg *args);
// the set of the paste made for the selection of `skeleton`, in the axes `at` of the read
void skeleton_act_transforms_pasted(const SkeletonActCfg *args);
void skeleton_act_transforms_pasted_used(const void *call, const Reddo2dSkeleton *skeleton, void *context);
// The text of the view `key` read once for `read`, and its skeleton given to the use of the read
void skeleton_act_vertices_each(const SkeletonActCfg *args);
// the work of `r2d_skeleton_vertices_imaged` (skeleton_editor.h)
unsigned long long skeleton_act_vertices_imaged_called(const SkeletonActCfg *args);
// The line from 1 of the statement of the selected attachment, read from the text of the view `key`. Where `begins`
// is 1, a drag of the selected vertices begins at `x`, `y`. With `written` at 1, its first move joins the last write
unsigned long long skeleton_act_vertices_grabbed(const SkeletonActCfg *args);
// the work of `r2d_skeleton_vertices_pressed` (skeleton_editor.h)
unsigned long long skeleton_act_vertices_pressed_called(const SkeletonActCfg *args);
// the work of `r2d_skeleton_vertices_tooled` (skeleton_editor.h)
int skeleton_act_vertices_tooled_called(const SkeletonActCfg *args);
// A drag of the selected vertices begun at `x`, `y`, from the text of the view `key`. Its first move joins the last
// write of the view in one step of undo
void skeleton_act_editor_vertices_grabbed(const SkeletonActCfg *args);
// the work of `r2d_skeleton_vertices_shaped` (skeleton_editor.h)
void skeleton_act_vertices_shaped_called(const SkeletonActCfg *args);
// The paperclip icons of the attachments in the tree, and the key buttons of the slots and of the bones. They go
// after the key buttons of the deforms
void skeleton_act_visible_states(const SkeletonActCfg *args);
// the table read again from the text of the view on show
void skeleton_act_weights_table_read(const SkeletonActCfg *args);
// the weights of the selected vertices read again, where the text, the selection or the mode changed
int skeleton_act_weights_followed(const SkeletonActCfg *args);
// The action on the attachment of `set`, or of `mesh`, from `pose`. Its new vertices go into `made`, or into
// `mesh_made` for a mesh. 1 where they changed
int skeleton_act_weights_changed(const SkeletonActCfg *args);
// the weights of the mesh changed for the read of a change, whose `call` is a SkeletonActCfg
int skeleton_act_weights_mesh_changed_used(const void *call, const Reddo2dEditCfg *edits);
// the action on a path, a `boundingbox` or a clip, with its deform keys carried
void skeleton_act_weights_vertices_changed(const SkeletonActCfg *args);
void skeleton_act_weights_vertices_changed_used(const void *call, const Reddo2dSkeleton *skeleton, void *context);
// The bones of the mesh `from` bound to the new mesh `mesh` in the pose `pose`, with the weights of Auto. 1, or 0 where
// the pool has no cell
int skeleton_act_weights_kept(const SkeletonActCfg *args);
// The edge loop of the hull or of the manual edges under the press `press` into the selection, as Shift does in Edit
// Mesh. 1 where the press is on an edge of the mesh
int skeleton_act_weights_loop_picked(const SkeletonActCfg *args);
// the Weights pane put on show where `opens` is 1, else away
void skeleton_act_weights_turned(const SkeletonActCfg *args);
// the work of `r2d_skeleton_panes_turned` (skeleton_editor.h)
void skeleton_act_panes_turned_called(const SkeletonActCfg *args);

#endif
