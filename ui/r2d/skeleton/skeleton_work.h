// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// skeleton_work.h: the changes of the panes of skeleton_editor.c. Each call reads the records
// through `state`. It writes no record but those that its caller gives it in the members `own_`. The
// calls hold no state
#ifndef R2D_SKELETON_WORK_H
#define R2D_SKELETON_WORK_H
#include "skeleton_read.h"

// the records, and the values that a call takes
typedef struct
{
    const SkeletonState *state;
    SkeletonBone *own_bone;
    R2dSkeletonBoneFact *own_bone_keys;
    unsigned int *own_bone_keys_count;
    char *own_bone_length;
    R2dSkeletonBoneLook *own_bone_looks;
    R2dSkeletonPickedDrag *own_bones;
    Reddo2dEditVertices *own_bones_vertices;
    R2dSkeletonCamera *own_camera;
    SkeletonChoose *own_choose;
    BoneColor *own_color;
    SkeletonCompensate *own_compensate;
    SkeletonConstraint *own_constraint;
    R2dSkeletonConstraintPicks *own_constraint_picks;
    int *own_cursor_held;
    unsigned long long *own_cursor_line;
    R2dSkeletonCurveDrag *own_curve_drag;
    SkeletonDeform *own_deform;
    SkeletonDrawn *own_drawn;
    SkeletonEvent *own_event;
    FavorSlider *own_favor;
    R2dSkeletonGhost *own_ghost_list;
    SkeletonGhosts *own_ghosts;
    R2dSkeletonGlide *own_glide;
    SkeletonHandles *own_handles;
    SkeletonHighlight *own_highlight;
    SkeletonInherit *own_inherit;
    R2dSkeletonTake *own_keys_take;
    SkeletonPathNew *own_new;
    R2dSkeletonTakeKept *own_offset_kept;
    R2dSkeletonTag *own_options_tags;
    SkeletonOrigin *own_origin;
    SkeletonOutline *own_outline;
    R2dSkeletonPanesShown *own_panes;
    R2dSkeletonPhysics *own_physics;
    SkeletonPicture *own_picture;
    SkeletonPosition *own_position;
    SkeletonPreview *own_preview;
    SkeletonRegionDrag *own_region_drag;
    SkeletonReplace *own_replace;
    SkeletonRowSets *own_row_sets;
    SkeletonSelects *own_selects;
    R2dSkeletonSeparate *own_separate;
    SkeletonSequence *own_sequence;
    R2dSkeletonKeySelected *own_sheet_selected;
    Reddo2dEditChain *own_chain;
    SkeletonMeshEdit *own_mesh_edit;
    SkeletonSkins *own_skins;
    SkeletonSlot *own_slot;
    SkeletonSoft *own_soft;
    R2dSkeletonSplitPane *own_split;
    char *own_split_text;
    SkeletonTimeline *own_timeline;
    SkeletonTint *own_tint;
    SkeletonTransforms *own_transforms;
    R2dSkeletonBonesSet *own_transforms_set;
    Reddo2dEditVertices *own_transforms_vertices;
    SkeletonTreeEdit *own_tree_edit;
    SkeletonValues *own_values;
    SkeletonVertexDrag *own_vertex_drag;
    R2dSkeletonVertexWrite *own_vertex_write;
    Reddo2dEditVertices *own_vertices_taken;
    SkeletonVisible *own_visible;
    SkeletonWeights *own_weights;
    int *own_weights_leads;
    R2dSkeletonWeightsLock *own_weights_locks;
    Reddo2dEditWeights *own_weights_made;
    char (*own_weights_names)[REDDO2D_CHAIN_BYTES];
    Reddo2dEditWeights *own_weights_other;
    SkeletonWeightsOthers *own_weights_others;
    Reddo2dEditWeights *own_weights_table;
    SkeletonWeightsTool *own_weights_tool;
    R2dSkeletonWires *own_wires;
    const R2dSkeletonEditorCfg *args;
    unsigned int held;
    Reddo2dPose *pose_out;
    unsigned int at;
    float zoom;
    float x;
    float y;
    const char *key;
    CompensateRead *read_out_out;
    unsigned int bits;
    const R2dSkeletonTake *take;
    unsigned int count;
    unsigned int event;
    unsigned int shapes;
    float number_f32;
    R2dSkeletonGhostLayer *layer;
    const float *image;
    unsigned int drag;
    int written;
    unsigned int vertex;
    float grip;
    unsigned int keep;
    const Reddo2dSkeleton *skeleton;
    const R2dSkeletonPhysicsKey *key_read;
    double moment;
    unsigned int animation;
    double frame_f64;
    int opens;
    const unsigned int *nodes;
    int puts;
    unsigned int foot;
    const SkeletonRowNodes *nodes_read;
    unsigned int *places_out;
    unsigned int target;
    char *name_out;
    unsigned int attachment;
    R2dSkeletonBoneShown *shown_out;
    const R2dSkeletonPickedPress *press;
    unsigned int *bone_out;
    R2dSkeletonBonesSet *set_out;
    const R2dSkeletonPickedMove *move;
    unsigned int bone;
    const Reddo2dPoseValues *from_read;
    const Reddo2dPoseValues *values;
    unsigned int changed_u32;
    const float *drag_read;
    unsigned long long now_ms;
    const Reddo2dPose *pose;
    int held_i32;
    unsigned long long line_u64;
    const Reddo2dEditVertices *set_read;
    unsigned int slots;
    const Reddo2dDopesheetRow *sheet;
    unsigned int value_u32;
    unsigned int color;
    const WindowImageRowCfg *args_read;
    unsigned int slot;
    Reddo2dEditDrag *drag_out;
    unsigned int *attachment_out;
    unsigned int *states;
    const float *box;
    int adds;
    const R2dSkeletonVertexRead *read_read;
    const Reddo2dEditVertices *made_read;
    unsigned int line;
    const float *transform;
    const unsigned int *places;
    int up;
    const char *text;
    unsigned long long length;
    const R2dSkeletonTag **tags_out;
    const unsigned long long *picks;
    unsigned int selected;
    unsigned int parts;
    unsigned int dark_u32;
    int keys;
    float column;
    int fine;
    unsigned int axes;
    unsigned int action_u32;
    const char *one_read;
    const char *other_read;
    const float *turn;
    int own_i32;
    unsigned int *slot_out;
    unsigned int *vertex_out;
    unsigned int lead;
} SkeletonWorkCfg;

// the box of a drag whose first place and last place are at `drag`, x and y of each
Reddo2dSelectBox skeleton_work_box(const SkeletonWorkCfg *args);
// The values of each bone of `pose` put back to those of the press. The first read of a press keeps them
void skeleton_work_bone_values_kept(const SkeletonWorkCfg *args);
// a press that holds `held` begun at the place of `args`
void skeleton_work_bone_begun(const SkeletonWorkCfg *args);
// the place of the tip under the pointer, two numbers in the units of the pose, or NULL for none
const float *skeleton_work_bone_tip(const SkeletonWorkCfg *args);
// the press ended
void skeleton_work_bone_released(const SkeletonWorkCfg *args);
// the drag in the color picker of a bone ended
void skeleton_work_bone_color_released(const SkeletonWorkCfg *args);
// the properties of each bone of `skeleton` read, as the text gives them
void skeleton_work_bone_keys_read(const SkeletonWorkCfg *args);
// the text of the length of the bone of the cursor, NULL where no field shows it
const char *skeleton_work_bone_length_text(const SkeletonWorkCfg *args);
// the properties of the bone of the cursor into `shown_out`
void skeleton_work_bone_keys_shown(const SkeletonWorkCfg *args);
// 1 while the pane stands open for the same bones. Another selection closes it
int skeleton_work_split_kept(const SkeletonWorkCfg *args);
// the text of the count of Split
const char *skeleton_work_split_text(const SkeletonWorkCfg *args);
// the count of Split from the `length` bytes at `text`. An empty field keeps the number
void skeleton_work_split_typed(const SkeletonWorkCfg *args);
// the count of Split one step up where `up` is 1, or else down
void skeleton_work_split_stepped(const SkeletonWorkCfg *args);
// the drag of a number of Split ended
void skeleton_work_split_released(const SkeletonWorkCfg *args);
// The drag of the attachment that the `slot` `slot` shows, begun at the place of `press` into `drag`. The answer is the
// attachment that takes the change, or REDDO2D_NONE where the tools take none
unsigned int skeleton_work_item_begun(const SkeletonWorkCfg *args);
// the selection kept as it is in the pose of `press`
void skeleton_work_bones_begun(const SkeletonWorkCfg *args);
// The drag at the press of the kept bone `at`, with its place in the table into `bone`. NULL after the last
Reddo2dEditDrag *skeleton_work_bones_kept(const SkeletonWorkCfg *args);
// the same for the kept attachment `at`
Reddo2dEditDrag *skeleton_work_items_kept(const SkeletonWorkCfg *args);
// the bone `bone` put into `set`, from the values `from` to `values`, with the bits `changed`
void skeleton_work_bones_put(const SkeletonWorkCfg *args);
// the attachment `attachment` put into `set` in the same way
void skeleton_work_items_put(const SkeletonWorkCfg *args);
// the kept selection put into `set`, each with the change of the move `move`
void skeleton_work_bones_moved(const SkeletonWorkCfg *args);
// the rectangle of the Outline pane taken away at the end of its time. 1 where it went at `now_ms`
int skeleton_work_outline_faded(const SkeletonWorkCfg *args);
// The camera of the viewport, its zoom cleared for another skeleton, and the place of the frame in the world taken from
// `skeleton`
void skeleton_work_camera_cleared(const SkeletonWorkCfg *args);
// the place of the box of `skeleton` kept for the camera
void skeleton_work_camera_followed(const SkeletonWorkCfg *args);
// the camera `at` of the viewport or of the Outline put at the zoom `zoom` with the place `x`, `y` in its middle
void skeleton_work_camera_put(const SkeletonWorkCfg *args);
// the momentum of a pan at the time `now_ms`, 1 where the camera moved
int skeleton_work_camera_glided(const SkeletonWorkCfg *args);
// The drag of the Pose tool begun on the bone `bone` of `skeleton`, from `pose`. The chain is each selected bone
// above the bone, then the bone
void skeleton_work_chain_begun(const SkeletonWorkCfg *args);
// the presses for a constraint ended
void skeleton_work_choose_ended(const SkeletonWorkCfg *args);
// a press of the mode on show, on the constraint of the properties or on a new one, with no place yet
R2dSkeletonChooseRead skeleton_work_choose_read_begun(const SkeletonWorkCfg *args);
// Images and Bones on until the change ends, for the Create tool on a bone that the skeleton has
void skeleton_work_compensate_forced(const SkeletonWorkCfg *args);
// the kept text given back, and nothing kept of the press
void skeleton_work_compensate_dropped(const SkeletonWorkCfg *args);
// the change ended, with its kept text given back
void skeleton_work_compensate_released(const SkeletonWorkCfg *args);
// The run of `read` put into the view `key`. Each run of a drag starts at the same line, and it takes the place of the
// run before it. 1 where the text changed
int skeleton_work_compensate_run_put(const SkeletonWorkCfg *args);
// 1 where a constraint has a change that no key holds, and those changes lost
void skeleton_work_constraint_cleared(const SkeletonWorkCfg *args);
// every change of the constraints marked for the next put of keys
void skeleton_work_constraint_keying(const SkeletonWorkCfg *args);
// the end of a put of keys: with `written` at 1, each change of the constraints that has a key goes
void skeleton_work_constraint_keyed(const SkeletonWorkCfg *args);
// the values of the timelines of the bits `bits` put from the read into the table of the changes
void skeleton_work_constraint_amounts_held(const SkeletonWorkCfg *args);
// The copied values that differ made changes of the picked constraint, 1 where one differs
int skeleton_work_constraint_pasted_change(const SkeletonWorkCfg *args);
// the picked constraint made the selection alone
void skeleton_work_constraint_picks_alone(const SkeletonWorkCfg *args);
// The drag begun at the frame `x` and the value `y` of `args`, over the take at the press. The cursor of the text and
// its place against the body go into the drag
void skeleton_work_curve_drag_begun(const SkeletonWorkCfg *args);
// The cursor of the text put back after a write of a drag of the Graph. It goes to the new line of the key that it was
// on, or keeps its place against the body. Thus the Graph keeps its record. None where no drag of the Graph holds
//
void skeleton_work_curve_cursor_kept(const SkeletonWorkCfg *args);
// Room in each half of the cell for `count` numbers. 1, or 0 where the pool gives no larger cell. The cell is on the
// persistent tier, as a change lives from its drag to its key, over many frames
int skeleton_work_deform_room_taken(const SkeletonWorkCfg *args);
// the deforms that no key holds kept as those of a press
void skeleton_work_deform_pressed(const SkeletonWorkCfg *args);
// 1 while the editor holds a deform that no key holds, and each such deform lost
void skeleton_work_deform_cleared(const SkeletonWorkCfg *args);
// every change of the deforms marked for the next put of keys
void skeleton_work_deform_keying(const SkeletonWorkCfg *args);
// the put of keys ended, with `written` at 1 where the text holds them
void skeleton_work_deform_keyed(const SkeletonWorkCfg *args);
// the vertices `set` of the selection that stand off their setup pose marked
void skeleton_work_deform_marked(const SkeletonWorkCfg *args);
// The statement of a bone at the line `line` of the view `key`, from 0, written with the values of `values` that the
// bits of `changed` name. The view takes the line as a replace in the step of undo `drag`. 1 where the text changed
//
int skeleton_work_line_written(const SkeletonWorkCfg *args);
// The row of Draw Order found in the new rows of the tree
void skeleton_work_drawn_rows(const SkeletonWorkCfg *args);
// The keys of the draw order of the animation `animation` of `skeleton` read
void skeleton_work_drawn_keys(const SkeletonWorkCfg *args);
// The order on show, which lays the rows of Draw Order for a text of `slots` slots
const unsigned int *skeleton_work_drawn_order(const SkeletonWorkCfg *args);
// 1 where the draw order has a change that no key holds, and that change lost
void skeleton_work_drawn_cleared(const SkeletonWorkCfg *args);
// every change of the draw order marked for the next put of keys
void skeleton_work_drawn_keying(const SkeletonWorkCfg *args);
// the end of a put of keys: with `written` at 1, the change of the draw order that has a key goes
void skeleton_work_drawn_keyed(const SkeletonWorkCfg *args);
// the bones and the events whose rows show, made from the nodes `nodes` of the selection
void skeleton_work_row_sets_chosen(const SkeletonWorkCfg *args);
// the rows of the view `foot` made those of the selection, where no lock holds them. 1 where they changed
int skeleton_work_row_set_followed(const SkeletonWorkCfg *args);
// a read of the edit `action` of the tree, with the state of its pane
R2dSkeletonTreeEditRead skeleton_work_tree_edit_read_begun(const SkeletonWorkCfg *args);
// the typed name `text` put into the open pane Rename
void skeleton_work_tree_name_typed(const SkeletonWorkCfg *args);
// 1 where the names `one` and `other` are the same
int skeleton_work_tree_names_equal(const SkeletonWorkCfg *args);
// the change of the event `event`, or NULL
R2dSkeletonEventChange *skeleton_work_event_change_found(const SkeletonWorkCfg *args);
// 1 where an event has a change that no key holds, and those changes lost
void skeleton_work_event_cleared(const SkeletonWorkCfg *args);
// every change of the events marked for the next put of keys
void skeleton_work_event_keying(const SkeletonWorkCfg *args);
// the end of a put of keys: with `written` at 1, each change of the events that has a key goes
void skeleton_work_event_keyed(const SkeletonWorkCfg *args);
// the name of each event with a key at the frame on show put on show, as a playback meets it at the time `now_ms`
void skeleton_work_event_passed(const SkeletonWorkCfg *args);
// the folder of the file of the editor, or `.`, put into the PATH_MAX_LEN bytes at `folder`
int skeleton_work_event_faded(const SkeletonWorkCfg *args);
// The selected keys of each curve on show put into the slider at their values now, with their ends for its mode. A
// deform has no value to set, and stays out
void skeleton_work_favor_based(const SkeletonWorkCfg *args);
// the drag of the Favor slider ended, with the slider at its place
void skeleton_work_favor_released(const SkeletonWorkCfg *args);
// 1 where the filters of the view `foot` at the foot show the curve `value` of the row of a timeline `sheet`
//
int skeleton_work_filter_passed(const SkeletonWorkCfg *args);
// The call with `held` 1 reads that line once, and each caller takes it until the call with `held` 0. Each other read
// of the line waits for the ring of the texts
void skeleton_work_cursor_hold(const SkeletonWorkCfg *args);
// the numbers of the handles of the tool, or NULL where none show
const float *skeleton_work_handles(const SkeletonWorkCfg *args);
// the press on a handle of the tool ended
void skeleton_work_handle_released(const SkeletonWorkCfg *args);
// the `inherit` keys of the animation `animation` of `skeleton` read
void skeleton_work_inherit_keys(const SkeletonWorkCfg *args);
// 1 where the inherit of a bone has a change that no key holds, and each such change lost
void skeleton_work_inherit_cleared(const SkeletonWorkCfg *args);
// every change of Inherit marked for the next put of keys
void skeleton_work_inherit_keying(const SkeletonWorkCfg *args);
// the end of a put of keys: with `written` at 1, each change of Inherit that has a key goes
void skeleton_work_inherit_keyed(const SkeletonWorkCfg *args);
// the one take of the key edits
R2dSkeletonTake *skeleton_work_keys_take(const SkeletonWorkCfg *args);
// 1 where the pose bake stays across the new bake of the file. A tool of Edit Mesh changes no pixel of the whole image
//
int skeleton_work_mesh_still(const SkeletonWorkCfg *args);
// the places of the vertices of the mesh in the frame, as the viewport shows them
void skeleton_work_mesh_places_put(const SkeletonWorkCfg *args);
// the mesh of Edit Mesh taken again from `skeleton`, the new read of the text
void skeleton_work_mesh_followed(const SkeletonWorkCfg *args);
// Edit Mesh and its drag ended with no draw, before another file shows
void skeleton_work_mesh_dropped(const SkeletonWorkCfg *args);
// the edges of the attachment `at` of `skeleton` kept
void skeleton_work_wire_kept(const SkeletonWorkCfg *args);
// The edges of the mesh `selected` of `skeleton`, and of each mesh with Wireframe on, kept for the viewport.
// REDDO2D_NONE selects none
void skeleton_work_wires_read(const SkeletonWorkCfg *args);
// 1 where the attachment `attachment` of the last read has the same vertices as another mesh
//
unsigned int skeleton_work_wire_shared(const SkeletonWorkCfg *args);
// The block of the mesh at the line `line` from 1 written with the vertices `made`, and with the rotation, `scaleX` and
// `scaleY` at `transform`. The next replace of the view takes it
void skeleton_work_mesh_shape_put(const SkeletonWorkCfg *args);
// the drag and New ended with no change of the text
void skeleton_work_mesh_tools_ended(const SkeletonWorkCfg *args);
// the selection of the vertices emptied, and the vertex `vertex` selected where it is inside the bound
void skeleton_work_mesh_picks_put(const SkeletonWorkCfg *args);
// the places of the hull of New in the frame
void skeleton_work_mesh_drawn_placed(const SkeletonWorkCfg *args);
// the vertex `vertex` of New put at the place `image`, inside the image
void skeleton_work_mesh_drawn_put(const SkeletonWorkCfg *args);
// A drag `drag` begun at the press of `args`, whose place on the image is `image`. `written` is 1 where the press wrote
void skeleton_work_mesh_drag_begun(const SkeletonWorkCfg *args);
// A press off each vertex. It selects the edge under it, and Shift selects its edge loop, as in Spine. Ctrl adds them
// to the selection. With no Ctrl, a drag then moves the selected vertices. A press on no edge begins a box
unsigned int skeleton_work_mesh_edge_pressed(const SkeletonWorkCfg *args);
// The end of the new edge put at the place `x`, `y` of the frame. It takes the vertex under the pointer. Shift takes
// none, and keeps the edge level or upright in the frame
void skeleton_work_mesh_edge_followed(const SkeletonWorkCfg *args);
// The vertices of Edit Mesh in the box `box` selected. 1, or 0 while the mode is off
int skeleton_work_mesh_boxed(const SkeletonWorkCfg *args);
// the setting `at` of Trace
unsigned int *skeleton_work_trace_setting(const SkeletonWorkCfg *args);
// The press of a drag of keys. It marks the keys that Shift of Spine carries, and it keeps the keys of the take for
// Offset
void skeleton_work_drag_kept(const SkeletonWorkCfg *args);
// the name tags on show into `tags_out`, with their count as the answer
unsigned int skeleton_work_tags_read(const SkeletonWorkCfg *args);
// The place of the origin of Rotate and Scale on the vertices of the selection, two numbers in the units of the pose.
// NULL with another tool, with no attachment as the selection, or in Edit Path and Edit Mesh
const float *skeleton_work_origin(const SkeletonWorkCfg *args);
// the vertex `vertex` put out of the soft selection, or into it again. 1 where the soft selection is on
int skeleton_work_soft_out(const SkeletonWorkCfg *args);
// the drag of a slider of Mesh Tools ended
void skeleton_work_soft_released(const SkeletonWorkCfg *args);
// 1 where a press at the place of `args` takes the crosshair. A selected vertex under a crosshair that no drag moved
// takes the press, and thus one selected vertex still moves
int skeleton_work_origin_reached(const SkeletonWorkCfg *args);
// the crosshair dragged to `x`, `y`, or to a vertex of the selection inside `grip` of it
void skeleton_work_origin_dragged(const SkeletonWorkCfg *args);
// the press on the crosshair ended, and the origin put back at the centroid
void skeleton_work_origin_released(const SkeletonWorkCfg *args);
// the origin of the tools back at its own place
void skeleton_work_origin_dropped(const SkeletonWorkCfg *args);
// New ended, and the editor drops a knot that it holds alone
void skeleton_work_paths_new_ended(const SkeletonWorkCfg *args);
// The vertex `vertex` of the polygon of New deleted. A vertex of New has no weights, and thus two numbers
void skeleton_work_new_deleted(const SkeletonWorkCfg *args);
// the pull of the handles of the new knot ended
void skeleton_work_paths_new_released(const SkeletonWorkCfg *args);
// the line from 1 of the row of the attachment that the `slot` `slot` shows, or 0
unsigned long long skeleton_work_slot_line(const SkeletonWorkCfg *args);
// the matches of Find and replace made old, and the next step finds them again
void skeleton_work_replace_aged(const SkeletonWorkCfg *args);
// A row of the pixels of the image preview. 1, or 0 for a row outside of it
int skeleton_work_picture_row(const SkeletonWorkCfg *args);
// the image preview with no image, which the next pose bake draws again
void skeleton_work_picture_ended(const SkeletonWorkCfg *args);
// the image preview with no row under the pointer, as the tree changed
void skeleton_work_picture_aged(const SkeletonWorkCfg *args);
// the attachment that the image preview shows found in `pose`
void skeleton_work_picture_found(const SkeletonWorkCfg *args);
// The read of the pane with the selected nodes `nodes`, and with its replace where `puts` is 1
R2dSkeletonReplaceRead skeleton_work_replace_read_begun(const SkeletonWorkCfg *args);
// the cursor of the view `key` put on the line `line` from 1, and the bone there stays the selection
//
void skeleton_work_cursor_placed(const SkeletonWorkCfg *args);
// The setup pose of `skeleton` in the skins on show, and then its animation `animation` at the frame `frame`, which can
// stand between two frames. REDDO2D_NONE gives the setup pose alone
void skeleton_work_pose_animated(const SkeletonWorkCfg *args);
// The physics on show taken from the start of the animation of `key` up to its second `moment`, where it is of another
// frame. Two temporary cells hold the setup pose and the pose of a step, and go back
void skeleton_work_physics_forwarded(const SkeletonWorkCfg *args);
// the world of `pose` with the physics of the viewport, in the animation `animation` or the setup pose
void skeleton_work_physics_posed(const SkeletonWorkCfg *args);
// The setup of `skeleton` put on `pose`, with the active animation of animate mode and the changes that no key holds
void skeleton_work_posed(const SkeletonWorkCfg *args);
// the pose of `skeleton` on show, which takes the step of the clock of the physics
Reddo2dPose *skeleton_work_pose_shown_made(const SkeletonWorkCfg *args);
// the layer of the edges with no image
void skeleton_work_highlight_cleared(const SkeletonWorkCfg *args);
// room for the pixels of `layer`, which are then clear. 1, or 0 where the pool gives no larger cell
int skeleton_work_highlight_layer_taken(const SkeletonWorkCfg *args);
// A row of the pixels of the edges of Highlight attachments. 1, or 0 for a row outside of the layer
int skeleton_work_highlight_row(const SkeletonWorkCfg *args);
// the ghosts with no bones of their own, and Lock off
void skeleton_work_ghosts_cleared(const SkeletonWorkCfg *args);
// the hull of each mesh of `skeleton` kept for Xray, and the bones of the ghosts gone with their skeleton
//
void skeleton_work_ghosts_read(const SkeletonWorkCfg *args);
// The images of the `count` ghosts laid out: the box of the ghosts that show pixels goes to the layer, which is then
// clear. The answer is the most pixels of one ghost, 0 where no ghost shows pixels or the pool gives no cell
size_t skeleton_work_ghosts_layer_laid(const SkeletonWorkCfg *args);
// room for the lines of `shapes` shapes. 1, or 0 where the pool gives no larger cell
int skeleton_work_ghosts_lines_taken(const SkeletonWorkCfg *args);
// A row of the pixels of the ghosts. 1, or 0 for a row outside of the layer
int skeleton_work_ghosts_row(const SkeletonWorkCfg *args);
// the drag of a slider of `Ghosting` ended
void skeleton_work_ghosts_released(const SkeletonWorkCfg *args);
// the color `at` of `Ghosting` made `color`
void skeleton_work_ghosts_colored(const SkeletonWorkCfg *args);
// the number `number` put into the slider `at`, inside the ends of the slider
void skeleton_work_ghosts_number_put(const SkeletonWorkCfg *args);
// the state of the key button of each tool into `states`
void skeleton_work_key_states(const SkeletonWorkCfg *args);
// the press on a position handle ended
void skeleton_work_position_released(const SkeletonWorkCfg *args);
// the sliders and the switches of each track at their start: Speed 1, Mix 0.2 seconds, Alpha 1, and Repeat on
void skeleton_work_preview_tracks_cleared(const SkeletonWorkCfg *args);
// the pose bake of the Preview ended, its cells given back
void skeleton_work_preview_sheet_ended(const SkeletonWorkCfg *args);
// the Preview put on show where `opens` is 1, else away
void skeleton_work_preview_turned(const SkeletonWorkCfg *args);
// The setup pose of the Preview, in the skins that the viewport shows
void skeleton_work_preview_posed(const SkeletonWorkCfg *args);
// the Preview closed with the view of its text, and its pose bake ended
void skeleton_work_preview_closed(const SkeletonWorkCfg *args);
// the drag of a slider of the Preview ended
void skeleton_work_preview_released(const SkeletonWorkCfg *args);
// A row of the frame of the Preview copied out, as r2d_skeleton_editor_row gives a row. 1, or 0 outside the frame
//
int skeleton_work_preview_row(const SkeletonWorkCfg *args);
// The drag of the region `attachment` of `skeleton` with the tool of the toolbar begun at `x`, `y`. 1, or 0 in animate
// mode or with a tool that takes no region
int skeleton_work_region_grabbed(const SkeletonWorkCfg *args);
// that region moved to the place of `args`, as a write of its statement. 1 where the text changed
int skeleton_work_region_dragged(const SkeletonWorkCfg *args);
// the drag of a region ended
void skeleton_work_region_released(const SkeletonWorkCfg *args);
// The slots of each selection of the history and of the groups put at their new numbers `places`
//
void skeleton_work_selects_slots_moved(const SkeletonWorkCfg *args);
// The checks of Separate read from the keys of the animation `animation` of `skeleton`. A check that no key holds stays
// up to a change of the animation
void skeleton_work_separate_read(const SkeletonWorkCfg *args);
// the changes of the sequences that no key holds gone
void skeleton_work_sequence_cleared(const SkeletonWorkCfg *args);
// every change of the sequences marked for the next put of keys
void skeleton_work_sequence_keying(const SkeletonWorkCfg *args);
// the end of a put of keys: with `written` at 1, each change of the sequences that has a key goes
void skeleton_work_sequence_keyed(const SkeletonWorkCfg *args);
// The places of the expanded records in the tables of `skeleton` into `places`, sorted. The answer is their
// count. A name that the text no longer declares has no place, and the next place takes its room
unsigned int skeleton_work_sheet_places_found(const SkeletonWorkCfg *args);
// The selected keys into the selected keys before an edit. The answer is their count, 0 where the sort has no room
unsigned int skeleton_work_sheet_selected_named(const SkeletonWorkCfg *args);
// the whole name of the record at the place `target` into `name`, empty for REDDO2D_NONE
void skeleton_work_sheet_record_put(const SkeletonWorkCfg *args);
// the hold of a press on the timeline ended
void skeleton_work_timeline_released(const SkeletonWorkCfg *args);
// The place of the column `column`, in parts of a frame. It is that of a whole frame, or with `fine` that of the
// pointer. Past the animation it is a place of the next turn where a scrub loops
unsigned int skeleton_work_timeline_place(const SkeletonWorkCfg *args);
// a bit for each attachment of `skeleton` that is neither of the active skin nor of the skin `default`
void skeleton_work_skins_foreign(const SkeletonWorkCfg *args);
// 1 where the color of a `slot` has a change that no key holds, and each such change lost
void skeleton_work_slot_cleared(const SkeletonWorkCfg *args);
// every change of the colors of the slots marked for the next put of keys
void skeleton_work_slot_keying(const SkeletonWorkCfg *args);
// the end of a put of keys: with `written` at 1, each change of the colors of the slots that has a key goes
void skeleton_work_slot_keyed(const SkeletonWorkCfg *args);
// The change of the `slot` `slot`: `parts` has the bits of its parts, and `color` and `dark` its colors. With `keys` at
// 1 the next put of keys takes it
void skeleton_work_slot_change_put(const SkeletonWorkCfg *args);
// the drag in the picker of Slot Color ended
void skeleton_work_tint_released(const SkeletonWorkCfg *args);
// the item of a curve: its attachment where it has one, or else its record at `target`
unsigned int skeleton_work_sync_item(const SkeletonWorkCfg *args);
// the selected vertices of `skeleton` in the pose `pose` copied in the order of their selection
void skeleton_work_transforms_vertices_copied(const SkeletonWorkCfg *args);
// the copied transforms and vertices given up, as the clipboard takes keys
void skeleton_work_transforms_dropped(const SkeletonWorkCfg *args);
// the bones of the selection put into the set of the paste in the axes `axes`, each under its parent after the change
void skeleton_work_transforms_bones_pasted(const SkeletonWorkCfg *args);
// the number `number` of the field `at` as the fields show it in the mode on show
float skeleton_work_values_shown(const SkeletonWorkCfg *args);
// the drag of a number field ended
void skeleton_work_values_released(const SkeletonWorkCfg *args);
// The setup pose of `skeleton` in a temporary cell, NULL where the pool has no room. The caller gives it back
Reddo2dPose *skeleton_work_pose_made(const SkeletonWorkCfg *args);
// the write of a block emptied before a read that can put one
void skeleton_work_vertices_write_emptied(const SkeletonWorkCfg *args);
// the vertices of the drag, which a write that holds no drag can take for its own work
Reddo2dEditVertices *skeleton_work_vertices_made(const SkeletonWorkCfg *args);
// The text of the view `key` replaced by the last block that a write put, as the step of undo `drag`. The cursor then
// goes to the first line of the block. 1 where the text changed
int skeleton_work_vertices_replaced(const SkeletonWorkCfg *args);
// The nearest vertex to the place of `args` inside its grip, among the vertices of each outline on show. Where `own`
// is 1, only the outline of the selection counts. A mesh shows its vertices to a press only while it is the selection,
// and a region has none.
// The `slot` and the vertex go into `slot_out` and `vertex_out`
void skeleton_work_vertices_nearest(const SkeletonWorkCfg *args);
// The drag at the press `x`, `y`, with no vertex in it yet. With `written` at 1, its first move joins the last write
void skeleton_work_vertices_drag_put(const SkeletonWorkCfg *args);
// The write of the mesh of the drag, whose tool changed the transform at the press by `turn`: the degrees and the two
// shares. A tool on the whole mesh changes its rotation and its scale, and a tool on some vertices does not
void skeleton_work_vertices_mesh_put(const SkeletonWorkCfg *args);
// the places of the paste put onto the vertices of the press, and each other vertex stays
void skeleton_work_vertices_paste_put(const SkeletonWorkCfg *args);
// The block of the attachment at the line `line` from 1, in the text of `read`, written with the vertices `made`. The
// next replace of the view takes it
void skeleton_work_vertices_put(const SkeletonWorkCfg *args);
// The numbers of the attachment with vertices of the `slot` `slot` into `drag`, as those of a bone on the bone of the
// `slot`. The bits of `picks` name the selected vertices, and NULL stands for none. 1, or 0 where the `slot` shows no
// such attachment, or where the mode moves none
int skeleton_work_vertices_numbered(const SkeletonWorkCfg *args);
// the `slot` of each attachment of `skeleton` read, and the attachment of each `slot` in its setup pose
//
void skeleton_work_visible_setup(const SkeletonWorkCfg *args);
// the attachment keys of the animation `animation` of `skeleton` read
void skeleton_work_visible_keys(const SkeletonWorkCfg *args);
// the `slot` that shows the attachment `attachment`, or REDDO2D_NONE
unsigned int skeleton_work_attachment_slot(const SkeletonWorkCfg *args);
// 1 where the attachment of a `slot` has a change that no key holds, and each such change lost
//
void skeleton_work_visible_cleared(const SkeletonWorkCfg *args);
// every change of the attachments marked for the next put of keys
void skeleton_work_visible_keying(const SkeletonWorkCfg *args);
// The put of keys ended. The changes that it keyed go where `written` is 1
void skeleton_work_visible_keyed(const SkeletonWorkCfg *args);
// a bit for each bone of the table that has a lock on the attachment of the pane
unsigned long long skeleton_work_weights_locked(const SkeletonWorkCfg *args);
// The table that the pane shows. While the sliders of Prune show, it is a copy that Prune changed, and the count of the
// weights that go stands in the state. An action makes that copy anew before it uses it
const Reddo2dEditWeights *skeleton_work_weights_previewed(const SkeletonWorkCfg *args);
// The `slot` `slot` into the other attachments of the selection, where it shows one with weights that the lead `lead`
// and the ones before it are not
void skeleton_work_weights_other_found(const SkeletonWorkCfg *args);
// the tables of the other attachments of the selection given back
void skeleton_work_weights_others_emptied(const SkeletonWorkCfg *args);
// whether the attachment of the Weights pane leads the selection kept, as a change of the weights begins
void skeleton_work_weights_lead_read(const SkeletonWorkCfg *args);
// the table at the press of a stroke or of a slider kept, with nothing written yet
void skeleton_work_weights_stroke_begun(const SkeletonWorkCfg *args);
// the weights of the table back as they were at the press
void skeleton_work_weights_stroke_reset(const SkeletonWorkCfg *args);
// The bones of the selection into those that Bind holds. The answer is 1 where there is one
int skeleton_work_weights_bones_held(const SkeletonWorkCfg *args);
// the `slot` of the attachment whose row of the tree has the line `line` from 1, REDDO2D_NONE for none
unsigned int skeleton_work_weights_line_slot(const SkeletonWorkCfg *args);

#endif
