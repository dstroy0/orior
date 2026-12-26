// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// skeleton_call.h: the changes of the panes of skeleton_editor.c. Each call reads the records
// through `state`. It writes no record but those that its caller gives it in the members `own_`. The
// calls hold no state
#ifndef R2D_SKELETON_CALL_H
#define R2D_SKELETON_CALL_H
#include "skeleton_work.h"

// the records, and the values that a call takes
typedef struct
{
    const SkeletonState *state;
    R2dSkeletonTakeKept *own_adjust_kept;
    SkeletonBone *own_bone;
    R2dSkeletonBonesSet *own_bone_set;
    R2dSkeletonPickedDrag *own_bones;
    Reddo2dEditVertices *own_bones_vertices;
    SheetBoxEdge *own_box_edge;
    R2dSkeletonCamera *own_camera;
    R2dSkeletonTakeClip *own_clipboard;
    SkeletonCompensate *own_compensate;
    SkeletonConstraint *own_constraint;
    ConstraintCopied *own_copied;
    R2dSkeletonCurveDrag *own_curve_drag;
    SkeletonDeform *own_deform;
    SkeletonEvent *own_event;
    unsigned int *own_files_browsing;
    SkeletonGhosts *own_ghosts;
    R2dSkeletonGlide *own_glide;
    SkeletonHandles *own_handles;
    R2dSkeletonTake *own_keys_take;
    Reddo2dEditMesh *own_mesh_made;
    Reddo2dEditMesh *own_mesh_text;
    SkeletonMetrics *own_metrics;
    SkeletonPathNew *own_new;
    R2dSkeletonTakeKept *own_offset_kept;
    SkeletonOrigin *own_origin;
    SkeletonOutline *own_outline;
    R2dSkeletonPanesShown *own_panes;
    unsigned int *own_parent_count;
    char (*own_parent_names)[REDDO2D_CHAIN_BYTES];
    R2dSkeletonPhysics *own_physics;
    SkeletonPlayback *own_playback;
    SkeletonPosition *own_position;
    SkeletonPreview *own_preview;
    SkeletonReplace *own_replace;
    SkeletonRowSets *own_row_sets;
    SkeletonSelects *own_selects;
    R2dSkeletonSeparate *own_separate;
    SkeletonSequence *own_sequence;
    SheetDrag *own_sheet_drag;
    Reddo2dEditChain *own_chain;
    SkeletonDrag *own_drag;
    SkeletonMeshEdit *own_mesh_edit;
    SkeletonSkins *own_skins;
    SkeletonSlot *own_slot;
    Reddo2dEditVertices *own_slot_vertices;
    SkeletonSoft *own_soft;
    unsigned int *own_tab_count;
    char (*own_tabs)[NAME_MAX_LEN];
    R2dSkeletonToastShown *own_toast;
    SkeletonTransforms *own_transforms;
    R2dSkeletonVertexOrder *own_transforms_order;
    unsigned int *own_twins;
    SkeletonValues *own_values;
    R2dSkeletonBonesSet *own_values_set;
    R2dSkeletonVertexWrite *own_vertex_write;
    Reddo2dEditVertices *own_vertices_taken;
    SkeletonWeights *own_weights;
    Reddo2dEditWeights *own_weights_copied;
    char (*own_weights_copied_names)[REDDO2D_CHAIN_BYTES];
    unsigned int *own_weights_copies;
    unsigned int *own_weights_lines;
    unsigned int *own_weights_lock_count;
    R2dSkeletonWeightsLock *own_weights_locks;
    char (*own_weights_names)[REDDO2D_CHAIN_BYTES];
    Reddo2dEditWeights *own_weights_other;
    SkeletonWeightsOthers *own_weights_others;
    Reddo2dEditVertices *own_weights_set;
    Reddo2dEditVertices *own_weights_set_made;
    Reddo2dEditWeights *own_weights_table;
    SkeletonWeightsTool *own_weights_tool;
    const Reddo2dSkeleton *skeleton;
    void *context;
    const EachTextLengthCfg *args;
    unsigned int event;
    R2dSkeletonEventRead *read_out_out;
    HighlightPose *out_out_out;
    unsigned int pane;
    unsigned long long now_ms;
    const R2dSkeletonEditorCfg *args_read;
    SkeletonSelect *select;
    unsigned int at;
    R2dSkeletonConstraintShown *shown_out;
    unsigned int animation;
    R2dSkeletonEventShown *shown_out_out;
    unsigned int field;
    double shift;
    unsigned int *count_out;
    const R2dSkeletonToast *toast;
    const char *key;
    R2dSkeletonChangeBlock *made_out;
    unsigned int *place_out;
    const float *places;
    unsigned int count;
    const char *action;
    unsigned int kinds;
    unsigned long long line_u64;
    const Reddo2dPose *pose;
    const ValuesRead *read_read;
    Reddo2dEditDrag *drag_out;
    Reddo2dPoseValues *values;
    Reddo2dPose *pose_out;
    unsigned int bone;
    int every;
    float x;
    float y;
    unsigned int lead;
    unsigned int slot_u32;
    Reddo2dEditMesh *mesh_out;
    Reddo2dEditVertices *set_out;
    Reddo2dEditWeights *weights;
} SkeletonCallCfg;

// the toast `toast` put on show
void skeleton_call_toasted(const SkeletonCallCfg *args);
// The first row of the kinds `kinds` whose statement is at the line `line` from 1, or the count of the rows for none
unsigned int skeleton_call_tree_row_lined(const SkeletonCallCfg *args);
// the work of `r2d_skeleton_editor_opened` (skeleton_editor.h)
int skeleton_call_opened_called(const SkeletonCallCfg *args);
// The keys of the take from the kept keys, or from a new take of the body at the first move. Then the selected keys
// of the timeline of the tool on the bone take the change of the move
void skeleton_call_adjust_skeleton_used(const SkeletonCallCfg *args);
void skeleton_call_adjust_skeleton_used_used(const void *call, const Reddo2dSkeleton *skeleton, void *context);
// the skeleton of the text of the view read, and the keys of Adjust changed. The read gives the text on to the use,
// which only reads it
void skeleton_call_adjust_text_read(const SkeletonCallCfg *args);
void skeleton_call_adjust_text_read_used(const EachTextLengthCfg *args);
// The press of Create in `skeleton`. With Alt it finds the bone under the cursor. Else it makes the run of a new bone
// under that bone
void skeleton_call_bone_pressed(const SkeletonCallCfg *args);
void skeleton_call_bone_pressed_used(const void *call, const Reddo2dSkeleton *skeleton, void *context);
// the bone of the press drawn from its press to the pointer in `skeleton`
void skeleton_call_bone_drawn(const SkeletonCallCfg *args);
void skeleton_call_bone_drawn_used(const void *call, const Reddo2dSkeleton *skeleton, void *context);
// The length of each selected bone of `skeleton` changed by the way of the pointer, as a run of the text
void skeleton_call_bone_stretched(const SkeletonCallCfg *args);
void skeleton_call_bone_stretched_used(const void *call, const Reddo2dSkeleton *skeleton, void *context);
// The chains of the bones that move into the names: each selected bone with no selected bone over it. The new parent
// and each bone over it stay
void skeleton_call_bone_parent_names_read(const SkeletonCallCfg *args);
void skeleton_call_bone_parent_names_read_used(const void *call, const Reddo2dSkeleton *skeleton, void *context);
// the run of the move of the bone at its place among the names, in `skeleton`
void skeleton_call_bone_parent_moved(const SkeletonCallCfg *args);
void skeleton_call_bone_parent_moved_used(const void *call, const Reddo2dSkeleton *skeleton, void *context);
// the bits of the bones that moved, and the line of the last of them from 1
void skeleton_call_bone_parent_picks_read(const SkeletonCallCfg *args);
void skeleton_call_bone_parent_picks_read_used(const void *call, const Reddo2dSkeleton *skeleton, void *context);
// the run of the new chains of the slots in `skeleton`
void skeleton_call_slot_parent_moved(const SkeletonCallCfg *args);
void skeleton_call_slot_parent_moved_used(const void *call, const Reddo2dSkeleton *skeleton, void *context);
// The run of the attachments of the slots at their new bone in `skeleton`, each at its place in the world. The bone
// itself has no change
void skeleton_call_slot_parent_placed(const SkeletonCallCfg *args);
void skeleton_call_slot_parent_placed_used(const void *call, const Reddo2dSkeleton *skeleton, void *context);
// the run of a new bone at the tip of the bone on show, in `skeleton`
void skeleton_call_bone_parent_grown(const SkeletonCallCfg *args);
void skeleton_call_bone_parent_grown_used(const void *call, const Reddo2dSkeleton *skeleton, void *context);
// the work of `r2d_skeleton_sheet_edged` (skeleton_editor.h)
int skeleton_call_sheet_edged_called(const SkeletonCallCfg *args);
// the work of `r2d_skeleton_camera_placed` (skeleton_editor.h)
void skeleton_call_camera_placed_called(const SkeletonCallCfg *args);
// the press of the read on `skeleton`, over the pose on show
void skeleton_call_choose_skeleton_read(const SkeletonCallCfg *args);
void skeleton_call_choose_skeleton_read_used(const void *call, const Reddo2dSkeleton *skeleton, void *context);
// the work of `r2d_skeleton_clip_copied` (skeleton_editor.h)
int skeleton_call_clip_copied_called(const SkeletonCallCfg *args);
// The keys of the clipboard put into the take, onto the nodes of the paste in `skeleton`. A press on a key keeps the
// record of the Dopesheet as the selection. That record comes in where the tree has one node at most
void skeleton_call_clip_put(const SkeletonCallCfg *args);
void skeleton_call_clip_put_used(const void *call, const Reddo2dSkeleton *skeleton, void *context);
// the options that the drag on now applied at its last move, 0 for none
unsigned int skeleton_call_compensated(const SkeletonCallCfg *args);
// the values of each bone in the pose on show, and the deforms there, kept as those of the press
void skeleton_call_compensate_posed(const SkeletonCallCfg *args);
void skeleton_call_compensate_posed_used(const void *call, const Reddo2dSkeleton *skeleton, void *context);
// the text of the view kept in a cell of the movable tier, which outlasts the call until the release
void skeleton_call_compensate_text_kept(const SkeletonCallCfg *args);
void skeleton_call_compensate_text_kept_used(const EachTextLengthCfg *args);
// the picked constraint of `skeleton` into the read `context`, at the frame on show
void skeleton_call_constraint_read(const SkeletonCallCfg *args);
void skeleton_call_constraint_read_used(const void *call, const Reddo2dSkeleton *skeleton, void *context);
// The picked constraint read again where a mark of the last read is new. A play shows a new frame each few
// milliseconds, and the properties follow it as it stops
void skeleton_call_constraint_followed(const SkeletonCallCfg *args);
// the work of `r2d_skeleton_files_browsing` (skeleton_editor.h)
int skeleton_call_files_browsing_called(const SkeletonCallCfg *args);
// the name whose pencil takes the next press, R2D_CONSTRAINT_NAMES for none
unsigned int skeleton_call_constraint_name_chosen(const SkeletonCallCfg *args);
// the properties of the picked constraint into `shown_out`
void skeleton_call_constraint_shown(const SkeletonCallCfg *args);
// what the pencil of the row `at` gives the constraint, one of R2D_SKELETON_CHOOSE_*, NONE for a row with no pencil
unsigned int skeleton_call_constraint_choice(const SkeletonCallCfg *args);
// The text of the number in the row `at`, NULL where it takes no change. The two calls after it put the text of the
// open field, and step the number. Each gives 1 where the text of the view changed
const char *skeleton_call_constraint_text(const SkeletonCallCfg *args);
// the work of `r2d_skeleton_constraint_copied` (skeleton_editor.h)
int skeleton_call_constraint_copied_called(const SkeletonCallCfg *args);
// the work of `r2d_skeleton_constraint_noted` (skeleton_editor.h)
unsigned int skeleton_call_constraint_noted_called(const SkeletonCallCfg *args);
// the work of `r2d_skeleton_graph_grabbed` (skeleton_editor.h)
int skeleton_call_graph_grabbed_called(const SkeletonCallCfg *args);
// the work of `r2d_skeleton_graph_edged` (skeleton_editor.h)
int skeleton_call_graph_edged_called(const SkeletonCallCfg *args);
// The pose of `skeleton` that the editor shows, in a temporary cell. The drag of the bone whose statement is at the
// line of the read then begins from that pose, and the pose goes back
void skeleton_call_drag_skeleton_posed(const SkeletonCallCfg *args);
void skeleton_call_drag_skeleton_posed_used(const void *call, const Reddo2dSkeleton *skeleton, void *context);
// the work of `r2d_skeleton_editor_grabbed` (skeleton_editor.h)
int skeleton_call_grabbed_called(const SkeletonCallCfg *args);
// The one row that a press picked, or the row whose statement holds the cursor of the text. An attachment shares its
// line with its placeholder, and so the picked one comes first. The count of the rows for none
unsigned int skeleton_call_tree_row_one(const SkeletonCallCfg *args);
// each set of the rows emptied, and thus each view shows each record
void skeleton_call_row_sets_emptied(const SkeletonCallCfg *args);
// the line of the statement of the active animation in `skeleton` into the run of the read
void skeleton_call_tree_animation_read(const SkeletonCallCfg *args);
void skeleton_call_tree_animation_read_used(const void *call, const Reddo2dSkeleton *skeleton, void *context);
// a use of a R2dSkeletonFolderCfg whose `path` gives a vacant one
void skeleton_call_folder_vacant_read(const SkeletonCallCfg *args);
void skeleton_call_folder_vacant_read_used(const void *call, const Reddo2dSkeleton *skeleton, void *context);
// 1 where New Folder takes the selection
int skeleton_call_folder_offered(const SkeletonCallCfg *args);
// the row of the animation that leads the selection, or the count of the rows
unsigned int skeleton_call_animation_row_led(const SkeletonCallCfg *args);
// 1 where an animation leads the selection
int skeleton_call_animation_led(const SkeletonCallCfg *args);
// 1 where the checkbox `Layered` of the animation that leads the selection is on
unsigned int skeleton_call_animation_layered(const SkeletonCallCfg *args);
// the row of the selection whose property `Export` shows, the count of the rows for none
unsigned int skeleton_call_exports_row_led(const SkeletonCallCfg *args);
// the state of the checkbox Export of the row that leads the selection, R2D_SKELETON_EXPORT_NONE for a row with none
unsigned int skeleton_call_exports(const SkeletonCallCfg *args);
// The edits that the selection takes, a bit for each at R2D_SKELETON_TREE_*. The skin `default` takes Duplicate alone,
// and a bone or a constraint under a skin takes none, as Remove takes it out of the skin
unsigned int skeleton_call_tree_actions_offered(const SkeletonCallCfg *args);
// The keys of the events of the animation `animation` of `skeleton` read
void skeleton_call_event_keys(const SkeletonCallCfg *args);
// the event of the read `context` in `skeleton`, with its values at the frame on show
void skeleton_call_event_read(const SkeletonCallCfg *args);
void skeleton_call_event_read_used(const void *call, const Reddo2dSkeleton *skeleton, void *context);
// The event `event` read into `read`, with its change over the values of the text. 1 where the text has it
int skeleton_call_event_taken(const SkeletonCallCfg *args);
// The picked event read again where a mark of the last read is new. A play shows a new frame each few milliseconds,
// and the values follow it as it stops
void skeleton_call_event_followed(const SkeletonCallCfg *args);
// The properties of the picked event into `shown_out`. The next calls are in that file too
void skeleton_call_event_shown(const SkeletonCallCfg *args);
// The text of the field `field` of the picked event, NULL where it takes no change. The two calls after it put the text
// of the open field, and step its number. Each gives 1 where the text of the view changed
const char *skeleton_call_event_text(const SkeletonCallCfg *args);
// the sounds of the event keys of `skeleton` read for the active animation
void skeleton_call_event_audio_read(const SkeletonCallCfg *args);
void skeleton_call_event_audio_read_used(const void *call, const Reddo2dSkeleton *skeleton, void *context);
// the sounds of the event keys read again for a play
void skeleton_call_event_sounded(const SkeletonCallCfg *args);
// The states of the rows of the tree on show taken before a read makes its rows again. The put gives each new row its
// identity and its states from `folds`, and lists the rows on show
R2dSkeletonFolds skeleton_call_folds_taken(const SkeletonCallCfg *args);
// the work of `r2d_skeleton_fold_stepped` (skeleton_editor.h)
unsigned int skeleton_call_fold_stepped_called(const SkeletonCallCfg *args);
// the work of `r2d_skeleton_handle_pressed` (skeleton_editor.h)
int skeleton_call_handle_pressed_called(const SkeletonCallCfg *args);
// The take of the body of the active animation of `skeleton`, from the text that the read context `context` gives
//
void skeleton_call_keys_body_taken(const SkeletonCallCfg *args);
void skeleton_call_keys_body_taken_used(const void *call, const Reddo2dSkeleton *skeleton, void *context);
// the take of the body from the text of the view. The read gives the text on to the use, which only reads it
void skeleton_call_keys_text_taken(const SkeletonCallCfg *args);
void skeleton_call_keys_text_taken_used(const EachTextLengthCfg *args);
// The take of the whole body of the active animation, with each key as the selection holds it. 1, or 0 where no
// animation is active or the text does not read
int skeleton_call_keys_whole_taken(const SkeletonCallCfg *args);
// The take of the body of the active animation from the text of the view on show. Each key with a line of the
// selection stands selected in the take. 1, or 0 where the selection is empty or the text does not read
//
int skeleton_call_keys_taken(const SkeletonCallCfg *args);
// the work of `r2d_skeleton_sheet_held` (skeleton_editor.h)
int skeleton_call_sheet_held_called(const SkeletonCallCfg *args);
// The statements of the press, for the skin of the read. A read with none takes the active skin of `skeleton`
void skeleton_call_link_put(const SkeletonCallCfg *args);
void skeleton_call_link_put_used(const void *call, const Reddo2dSkeleton *skeleton, void *context);
// the links of a skin read from the text `args`
void skeleton_call_link_text_read(const SkeletonCallCfg *args);
void skeleton_call_link_text_read_used(const EachTextLengthCfg *args);
// The skins that name the record of the press, read from the text of the view
void skeleton_call_link_skins_read(const SkeletonCallCfg *args);
void skeleton_call_link_skins_read_used(const void *call, const Reddo2dSkeleton *skeleton, void *context);
// The change of the picked attachment in `skeleton` into a cell of the temporary tier
void skeleton_call_mesh_change_made(const SkeletonCallCfg *args);
void skeleton_call_mesh_change_made_used(const void *call, const Reddo2dSkeleton *skeleton, void *context);
// The edit mode begun on the mesh of the read: the mesh of the text, and the mesh with a vertex in each corner
void skeleton_call_mesh_begun(const SkeletonCallCfg *args);
void skeleton_call_mesh_begun_used(const void *call, const Reddo2dSkeleton *skeleton, void *context);
// The statement of the mesh at the line of the read written again, with no transform or with `wireframe` turned. That
// of a linked mesh takes `timelines` turned
void skeleton_call_mesh_head_put(const SkeletonCallCfg *args);
void skeleton_call_mesh_head_put_used(const void *call, const Reddo2dSkeleton *skeleton, void *context);
// The take given back its keys of the press, where Offset changed them
void skeleton_call_offset_restored(const SkeletonCallCfg *args);
// Offset of Spine on the take: the selected keys moved `shift` seconds inside the loop of the animation. A write with
// no shift then puts them into the text. 1, or 0 where the keys or the text have no room
int skeleton_call_offset_wrapped(const SkeletonCallCfg *args);
// the shares made again for the `count` places at `places`, where something of the last read changed
void skeleton_call_soft_read(const SkeletonCallCfg *args);
// the share of each vertex of the selection in the soft selection, NULL where it is off
const float *skeleton_call_soft_shares(const SkeletonCallCfg *args);
// Mesh Tools as the view shows it
R2dSkeletonSoftShown skeleton_call_soft_shown(const SkeletonCallCfg *args);
// the run of the move in `skeleton`. A press on the old attachment copies its transform, and one on the placeholder
// does not
void skeleton_call_parent_made(const SkeletonCallCfg *args);
void skeleton_call_parent_made_used(const void *call, const Reddo2dSkeleton *skeleton, void *context);
// the run of the images in `skeleton`. A text that changed since the last read of the tree takes no image
void skeleton_call_files_images_made(const SkeletonCallCfg *args);
void skeleton_call_files_images_made_used(const void *call, const Reddo2dSkeleton *skeleton, void *context);
// The vertices of the path of the selection taken from the setup pose of `skeleton`, with each vertex deleted
void skeleton_call_new_begun(const SkeletonCallCfg *args);
void skeleton_call_new_begun_used(const void *call, const Reddo2dSkeleton *skeleton, void *context);
// the images that the art of `skeleton` does not have
void skeleton_call_replace_missing_read(const SkeletonCallCfg *args);
void skeleton_call_replace_missing_read_used(const void *call, const Reddo2dSkeleton *skeleton, void *context);
// the matches of the read in `skeleton`, with its active skin
void skeleton_call_replace_read(const SkeletonCallCfg *args);
void skeleton_call_replace_read_used(const void *call, const Reddo2dSkeleton *skeleton, void *context);
// a new search for the images that are not in the art, where Find and replace looks for them
void skeleton_call_replace_missing_found(const SkeletonCallCfg *args);
// the work of `r2d_skeleton_playback_slid` (skeleton_editor.h)
void skeleton_call_playback_slid_called(const SkeletonCallCfg *args);
// the work of `r2d_skeleton_editor_deadline_ms` (skeleton_editor.h)
unsigned long long skeleton_call_deadline_ms_called(const SkeletonCallCfg *args);
// the mode of the physics of the viewport, one of R2D_SKELETON_PHYSICS_*
unsigned int skeleton_call_physics_mode(const SkeletonCallCfg *args);
// 1 where the clock of Simulate gives the pose on show
int skeleton_call_physics_shown(const SkeletonCallCfg *args);
// 1 where the clock of the physics waits. A drag with Compensation works from the pose of its press, and an export
// takes the pose on show
int skeleton_call_physics_waits(const SkeletonCallCfg *args);
// the clock of the physics moved to `now_ms`. 1 where the pose on show moved
int skeleton_call_physics_ticked(const SkeletonCallCfg *args);
// the time of the next step of the physics, 0 while its clock waits
unsigned long long skeleton_call_physics_deadline(const SkeletonCallCfg *args);
// the pose on show into `out`, whose bytes are clear
void skeleton_call_highlight_pose_read(const SkeletonCallCfg *args);
// the work of `r2d_skeleton_ghosts_slid` (skeleton_editor.h)
void skeleton_call_ghosts_slid_called(const SkeletonCallCfg *args);
// the numbers of the pose on show of `skeleton`
void skeleton_call_metrics_counted(const SkeletonCallCfg *args);
void skeleton_call_metrics_counted_used(const void *call, const Reddo2dSkeleton *skeleton, void *context);
// Metrics counted again where the pose on show, the text or the selection changed
void skeleton_call_metrics_followed(const SkeletonCallCfg *args);
// The skeleton of the text of the view exported. The pose of the viewport starts at the box of the skeleton. The places
// of an export are those of the world, and so each bone moves by the start of the box
void skeleton_call_exports_skeleton_used(const SkeletonCallCfg *args);
void skeleton_call_exports_skeleton_used_used(const void *call, const Reddo2dSkeleton *skeleton, void *context);
// the skeleton of the text of the view read for its export, which only reads the text
void skeleton_call_exports_text_read(const SkeletonCallCfg *args);
void skeleton_call_exports_text_read_used(const EachTextLengthCfg *args);
// The Export pane as the view shows it (skeleton_exporter.c). The preview of the pane goes after the text and the
// settings on show
void skeleton_call_exporter_followed(const SkeletonCallCfg *args);
// The take of the body of the active animation of `skeleton`, then each key of the put into the take. The values of
// each key come from a pose of the frame on show in a temporary cell, which goes back
void skeleton_call_pose_text_keyed(const SkeletonCallCfg *args);
void skeleton_call_pose_text_keyed_used(const void *call, const Reddo2dSkeleton *skeleton, void *context);
// the put of keys from the text of the view. The read gives the text on to the use, which only reads it
void skeleton_call_pose_text_taken(const SkeletonCallCfg *args);
void skeleton_call_pose_text_taken_used(const EachTextLengthCfg *args);
// the handles of the selected path of `skeleton`
void skeleton_call_position_handles_read(const SkeletonCallCfg *args);
void skeleton_call_position_handles_read_used(const void *call, const Reddo2dSkeleton *skeleton, void *context);
// the position nearest to the pointer of the read `context`, on the path of its constraint
void skeleton_call_position_nearest_read(const SkeletonCallCfg *args);
void skeleton_call_position_nearest_read_used(const void *call, const Reddo2dSkeleton *skeleton, void *context);
// the position handles of the selected path, with their count into `count_out`
const R2dSkeletonPosition *skeleton_call_positions(const SkeletonCallCfg *args);
// the work of `r2d_skeleton_position_pressed` (skeleton_editor.h)
int skeleton_call_position_pressed_called(const SkeletonCallCfg *args);
// the work of `r2d_skeleton_preview_animated` (skeleton_editor.h)
int skeleton_call_preview_animated_called(const SkeletonCallCfg *args);
// the work of `r2d_skeleton_preview_valued` (skeleton_editor.h)
int skeleton_call_preview_valued_called(const SkeletonCallCfg *args);
// The pose bake of the text of the view begun, as the pose bake of the changes begins. A text past the bound of the
// servers begins nothing, and a refusal leaves the pose bake closed
void skeleton_call_preview_sheet_begun(const SkeletonCallCfg *args);
void skeleton_call_preview_sheet_begun_used(const EachTextLengthCfg *args);
// The text of the view read again where its puts changed. The animations of the tracks go over to the new read by
// their names, and the setup pose and the physics start again
void skeleton_call_preview_read(const SkeletonCallCfg *args);
// The Preview stepped at `now_ms`, and its frame drawn from the pose of its tracks. 1 where the frame changed
//
int skeleton_call_previewed(const SkeletonCallCfg *args);
// the work of `r2d_skeleton_rows_held` (skeleton_editor.h)
int skeleton_call_rows_held_called(const SkeletonCallCfg *args);
// the selection on now into `select`, with the identity 0 where no such row holds the cursor
void skeleton_call_selects_read(const SkeletonCallCfg *args);
// a new selection put on the history of the selection
void skeleton_call_selects_followed(const SkeletonCallCfg *args);
// the work of `r2d_skeleton_select_found` (skeleton_editor.h)
unsigned int skeleton_call_select_found_called(const SkeletonCallCfg *args);
// the history and the groups of the selection emptied
void skeleton_call_selects_cleared(const SkeletonCallCfg *args);
// each check of Separate turned off
void skeleton_call_separate_cleared(const SkeletonCallCfg *args);
// the take of the body of the active animation of `skeleton`, with the keys of each bone of the press changed
void skeleton_call_separate_skeleton_used(const SkeletonCallCfg *args);
void skeleton_call_separate_skeleton_used_used(const void *call, const Reddo2dSkeleton *skeleton, void *context);
// the skeleton of the text of the view read, and its keys changed. The read gives the text on to the use, which only
// reads it
void skeleton_call_separate_text_read(const SkeletonCallCfg *args);
void skeleton_call_separate_text_read_used(const EachTextLengthCfg *args);
// the selected attachment of `skeleton` into the read `context`
void skeleton_call_sequence_read(const SkeletonCallCfg *args);
void skeleton_call_sequence_read_used(const void *call, const Reddo2dSkeleton *skeleton, void *context);
// The selected attachment read again where a mark of the last read is new, as the properties of a constraint do
void skeleton_call_sequence_followed(const SkeletonCallCfg *args);
// 1 where the selected attachment can take a sequence, and so its rows show
int skeleton_call_sequence_offered(const SkeletonCallCfg *args);
// the properties of the pick of the tree, one of R2D_SKELETON_PROPERTIES_*, and the row that the pick lights
unsigned int skeleton_call_properties(const SkeletonCallCfg *args);
// the work of `r2d_skeleton_lists_scrolled` (skeleton_editor.h)
void skeleton_call_lists_scrolled_called(const SkeletonCallCfg *args);
// The block of the read put into the text of the view `key` as one step of undo. The line of its statement from 1, or
// 0 where the text takes no block
unsigned int skeleton_call_skin_new_written(const SkeletonCallCfg *args);
// the properties of each `slot` of `skeleton` at the frame on show
void skeleton_call_slot_read(const SkeletonCallCfg *args);
void skeleton_call_slot_read_used(const void *call, const Reddo2dSkeleton *skeleton, void *context);
// The properties of the slots read again where a mark of the last read is new, and where something shows them. A play
// shows a new frame each few milliseconds, and the properties follow it as it stops
void skeleton_call_slot_followed(const SkeletonCallCfg *args);
// The order of the selected vertices followed. A new vertex comes after the others, and one that leaves the selection
// goes
void skeleton_call_order_followed(const SkeletonCallCfg *args);
// the toast of the action `action` on the copy
void skeleton_call_transforms_toasted(const SkeletonCallCfg *args);
// The new values of the bone or the attachment that `drag` keeps, after the act of `read` on its own number, into
// `values`. The answer has the bits of those that change
unsigned int skeleton_call_values_one_put(const SkeletonCallCfg *args);
// each kept attachment of the selection put into the set of the put `read`
void skeleton_call_values_items_put(const SkeletonCallCfg *args);
// The set of a put of `read` on the bone `bone`, or REDDO2D_NONE for an attachment, and on the rest of the selection.
// An act that adds works from the selection as it was at the first move. Else each one takes its number under its
// parent after the change of that parent
void skeleton_call_values_set_made(const SkeletonCallCfg *args);
// The bone whose statement is at the line of the read, posed as the editor shows it. Else it is the region there in
// setup mode, or else the selected attachment with vertices.
// A put takes its new values, and else the fields take its numbers
void skeleton_call_values_posed(const SkeletonCallCfg *args);
void skeleton_call_values_posed_used(const void *call, const Reddo2dSkeleton *skeleton, void *context);
// The numbers of the transform tools read again, where the text, the cursor, the frame or a change of a bone moved. 1
// where what the fields show changed
int skeleton_call_values_followed(const SkeletonCallCfg *args);
// The weights of the attachment `at` that the `slot` `slot` shows into `weights`. A mesh goes into `mesh`, and the
// vertices of another attachment into `set`. 1, or 0 where the attachment passes a bound
int skeleton_call_weights_read(const SkeletonCallCfg *args);
// The tables of the other attachments of the selection read from `pose`, whose lead is the attachment `lead`. The list
// then has the bones that each attachment has
void skeleton_call_weights_others_read(const SkeletonCallCfg *args);
// The table of the selection read from `skeleton`, with the names of its bones. Another attachment ends the picks
void skeleton_call_weights_text_read(const SkeletonCallCfg *args);
void skeleton_call_weights_text_read_used(const void *call, const Reddo2dSkeleton *skeleton, void *context);
// the line of the statement of the attachment that the shape of the editor shows, and whether it is a mesh
void skeleton_call_weights_line_read(const SkeletonCallCfg *args);
void skeleton_call_weights_line_read_used(const void *call, const Reddo2dSkeleton *skeleton, void *context);
// the work of `r2d_skeleton_weights_begun` (skeleton_editor.h)
void skeleton_call_weights_begun_called(const SkeletonCallCfg *args);
// the brush moved from its last place to `x`, `y`
void skeleton_call_weights_brushed(const SkeletonCallCfg *args);
// The names of the selected bones of the list as the copy, and with `every` those of each bone where none is in the
// selection. 1 where there is one
int skeleton_call_weights_bones_copied(const SkeletonCallCfg *args);
// The weight that the slider Weight shows: that of the first selected bone on the first selected vertex, or 0. While a
// drag changes the weights, it is the greatest weight of the selected bones on the selected vertices
float skeleton_call_weights_slider_weight(const SkeletonCallCfg *args);
// the work of `r2d_skeleton_panes_raised` (skeleton_editor.h)
void skeleton_call_panes_raised_called(const SkeletonCallCfg *args);
// the pane `pane` put on show over the others
void skeleton_call_pane_opened(const SkeletonCallCfg *args);
// the work of `r2d_skeleton_panes_placed` (skeleton_editor.h)
int skeleton_call_panes_placed_called(const SkeletonCallCfg *args);
// The pane of the slider `at` of the floating panes, and its place in the pane into `place`. The answer is
// R2D_SKELETON_PANES for no slider
unsigned int skeleton_call_slider_pane(const SkeletonCallCfg *args);
// the work of `r2d_skeleton_weights_picked` (skeleton_editor.h)
void skeleton_call_weights_picked_called(const SkeletonCallCfg *args);
// the work of `r2d_skeleton_weights_locked` (skeleton_editor.h)
void skeleton_call_weights_locked_called(const SkeletonCallCfg *args);

#endif
