// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// skeleton_move.h: the changes of the panes of skeleton_editor.c. Each call reads the records
// through `state`. It writes no record but those that its caller gives it in the members `own_`. The
// calls hold no state
#ifndef R2D_SKELETON_MOVE_H
#define R2D_SKELETON_MOVE_H
#include "skeleton_step.h"

// the records, and the values that a call takes
typedef struct
{
    const SkeletonState *state;
    R2dSkeletonTakeKept *own_adjust_kept;
    SkeletonBone *own_bone;
    char *own_bone_length;
    char (*own_bone_lengths)[R2D_SKELETON_FIELD_BYTES];
    R2dSkeletonBonesSet *own_bone_set;
    R2dSkeletonPickedDrag *own_bones;
    Reddo2dEditVertices *own_bones_vertices;
    SkeletonChanges *own_changes;
    R2dSkeletonTakeClip *own_clipboard;
    SkeletonCompensate *own_compensate;
    Reddo2dEditVertices *own_compensate_made;
    SkeletonConstraint *own_constraint;
    R2dSkeletonConstraintPicks *own_constraint_picks;
    R2dSkeletonCurveDrag *own_curve_drag;
    SkeletonDeform *own_deform;
    SkeletonSheet *own_dopesheet;
    SkeletonDrawn *own_drawn;
    SkeletonEvent *own_event;
    SkeletonField *own_field;
    SkeletonGhosts *own_ghosts;
    SkeletonGraph *own_graph;
    SkeletonHighlight *own_highlight;
    SkeletonInherit *own_inherit;
    SkeletonKeyPicks *own_key_picks;
    R2dSkeletonTake *own_keys_take;
    unsigned int *own_keys_under;
    Reddo2dEditMesh *own_mesh_made;
    Reddo2dEditMesh *own_mesh_text;
    SkeletonPathNew *own_new;
    SkeletonOrigin *own_origin;
    unsigned int *own_paths_sources;
    R2dSkeletonPhysics *own_physics;
    SkeletonPicked *own_picked;
    SkeletonPicks *own_picks;
    SkeletonPicture *own_picture;
    Color *own_picture_pixels;
    SkeletonPlay *own_play;
    SkeletonPlayback *own_playback;
    unsigned int *own_pose_shown;
    SkeletonPosition *own_position;
    SkeletonPreview *own_preview;
    SkeletonRegionDrag *own_region_drag;
    SkeletonReplace *own_replace;
    SkeletonSequence *own_sequence;
    SkeletonShape *own_shape;
    SheetDrag *own_sheet_drag;
    SkeletonDrag *own_drag;
    R2dSkeletonBonesSet *own_drag_set;
    SkeletonMeshEdit *own_mesh_edit;
    char *own_slider_text;
    SkeletonSlot *own_slot;
    SkeletonSoft *own_soft;
    R2dSkeletonSplitPane *own_split;
    char *own_split_text;
    SkeletonTint *own_tint;
    char (*own_tint_words)[R2D_SKELETON_FIELD_BYTES];
    R2dSkeletonToastShown *own_toast;
    SkeletonTransforms *own_transforms;
    R2dSkeletonVertexOrder *own_transforms_order;
    SkeletonTree *own_tree;
    SkeletonTreeEdit *own_tree_edit;
    SkeletonValues *own_values;
    R2dSkeletonBonesSet *own_values_set;
    SkeletonVertexDrag *own_vertex_drag;
    R2dSkeletonVertexWrite *own_vertex_write;
    Reddo2dPoseValues *own_vertices_pressed;
    Reddo2dEditVertices *own_vertices_taken;
    SkeletonViewport *own_viewport;
    SkeletonVisible *own_visible;
    SkeletonWeights *own_weights;
    char (*own_weights_copied_names)[REDDO2D_CHAIN_BYTES];
    Reddo2dEditMesh *own_weights_kept;
    int *own_weights_leads;
    unsigned int *own_weights_lines;
    R2dSkeletonWeightsLock *own_weights_locks;
    Reddo2dEditWeights *own_weights_made;
    char (*own_weights_names)[REDDO2D_CHAIN_BYTES];
    Reddo2dEditWeights *own_weights_other;
    SkeletonWeightsOthers *own_weights_others;
    Reddo2dEditVertices *own_weights_set;
    Reddo2dEditVertices *own_weights_set_made;
    SkeletonWeightsStroke *own_weights_stroked;
    Reddo2dEditWeights *own_weights_table;
    SkeletonWeightsTool *own_weights_tool;
    unsigned int *own_weights_welds;
    R2dSkeletonWeightsWork *own_weights_work;
    R2dSkeletonWires *own_wires;
    R2dSkeletonFieldOwner own;
    R2dSkeletonFieldStep step;
    const char *name;
    unsigned int at;
    unsigned int part;
    const R2dSkeletonEditorCfg *args;
    float steps;
    const char *text;
    unsigned long long length;
    unsigned int pane;
    float number;
} SkeletonMoveCfg;

// the work of `r2d_skeleton_editor_press` (skeleton_editor.h)
unsigned long long skeleton_move_press_called(const SkeletonMoveCfg *args);
// the work of `r2d_skeleton_paths_made` (skeleton_editor.h)
unsigned int skeleton_move_paths_made_called(const SkeletonMoveCfg *args);
// the length of each selected bone moved by `steps`. 1 where the text of the view changed
int skeleton_move_bone_length_stepped(const SkeletonMoveCfg *args);
// the work of `r2d_skeleton_graph_curved` (skeleton_editor.h)
int skeleton_move_graph_curved_called(const SkeletonMoveCfg *args);
// the work of `r2d_skeleton_graph_shaped` (skeleton_editor.h)
int skeleton_move_graph_shaped_called(const SkeletonMoveCfg *args);
// the work of `r2d_skeleton_clip_cut` (skeleton_editor.h)
int skeleton_move_clip_cut_called(const SkeletonMoveCfg *args);
// the work of `r2d_skeleton_editor_dragged` (skeleton_editor.h)
int skeleton_move_dragged_called(const SkeletonMoveCfg *args);
// the work of `r2d_skeleton_draw_order_keyed` (skeleton_editor.h)
int skeleton_move_draw_order_keyed_called(const SkeletonMoveCfg *args);
// the text of the open field put, 1 where a value of the skeleton changed
int skeleton_move_field_put(const SkeletonMoveCfg *args);
// the step `step` given to the field with the owner `own`, 1 where a value of the skeleton changed
int skeleton_move_field_step_put(const SkeletonMoveCfg *args);
// The key `name` as a step of the open field: up adds one step, down takes one, and Shift makes it smaller. The field
// shows the new value, whole as the selection. 1 where the value changed
int skeleton_move_field_stepped(const SkeletonMoveCfg *args);
// the work of `r2d_skeleton_field_key` (skeleton_editor.h)
int skeleton_move_field_key_called(const SkeletonMoveCfg *args);
// the work of `r2d_skeleton_field_closed` (skeleton_editor.h)
void skeleton_move_field_closed_called(const SkeletonMoveCfg *args);
// the work of `r2d_skeleton_mesh_switched` (skeleton_editor.h)
void skeleton_move_mesh_switched_called(const SkeletonMoveCfg *args);
// the work of `r2d_skeleton_mesh_deleted` (skeleton_editor.h)
int skeleton_move_mesh_deleted_called(const SkeletonMoveCfg *args);
// The line from 1 of the bone under the pointer while the option hides the bones, or 0. Then the name tags on show,
// with their count
unsigned long long skeleton_move_bone_hovered(const SkeletonMoveCfg *args);
// the work of `r2d_skeleton_paths_turned` (skeleton_editor.h)
void skeleton_move_paths_turned_called(const SkeletonMoveCfg *args);
// the work of `r2d_skeleton_bones_cleared` (skeleton_editor.h)
void skeleton_move_bones_cleared_called(const SkeletonMoveCfg *args);
// the work of `r2d_skeleton_replace_opened` (skeleton_editor.h)
void skeleton_move_replace_opened_called(const SkeletonMoveCfg *args);
// the place `part` parts after the frame `at` put on show, with no play
void skeleton_move_position_put(const SkeletonMoveCfg *args);
// the work of `r2d_skeleton_playback_released` (skeleton_editor.h)
int skeleton_move_playback_released_called(const SkeletonMoveCfg *args);
// The new animation made the active one, where the sheet has its frames. 1 where it is, or 0
int skeleton_move_play_new_found(const SkeletonMoveCfg *args);
// The active animation found again by its name in a new sheet, at the same frame where it has one. None where the
// sheet has no animation of the name
void skeleton_move_span_found(const SkeletonMoveCfg *args);
// the pointer where it can take an image: on no bone, with no drag and no play. NULL for none
const R2dSkeletonEditorCfg *skeleton_move_highlight_pointer(const SkeletonMoveCfg *args);
// the edges of Highlight attachments made again where the selection, the pointer or the pose changed
void skeleton_move_highlight_followed(const SkeletonMoveCfg *args);
// the work of `r2d_skeleton_key_shown` (skeleton_editor.h)
int skeleton_move_key_shown_called(const SkeletonMoveCfg *args);
// the work of `r2d_skeleton_sheet_framed` (skeleton_editor.h)
int skeleton_move_sheet_framed_called(const SkeletonMoveCfg *args);
// the work of `r2d_skeleton_sheet_scrolled` (skeleton_editor.h)
void skeleton_move_sheet_scrolled_called(const SkeletonMoveCfg *args);
// the work of `r2d_skeleton_sheet_panned` (skeleton_editor.h)
int skeleton_move_sheet_panned_called(const SkeletonMoveCfg *args);
// the work of `r2d_skeleton_animation_dotted` (skeleton_editor.h)
int skeleton_move_animation_dotted_called(const SkeletonMoveCfg *args);
// the work of `r2d_skeleton_editor_skin_made` (skeleton_editor.h)
unsigned int skeleton_move_skin_made_called(const SkeletonMoveCfg *args);
// the work of `r2d_skeleton_slot_blended` (skeleton_editor.h)
int skeleton_move_slot_blended_called(const SkeletonMoveCfg *args);
// the work of `r2d_skeleton_value_dragged` (skeleton_editor.h)
int skeleton_move_value_dragged_called(const SkeletonMoveCfg *args);
// the work of `r2d_skeleton_value_turned` (skeleton_editor.h)
int skeleton_move_value_turned_called(const SkeletonMoveCfg *args);
// the work of `r2d_skeleton_value_keyed` (skeleton_editor.h)
int skeleton_move_value_keyed_called(const SkeletonMoveCfg *args);
// the work of `r2d_skeleton_weights_clicked` (skeleton_editor.h)
int skeleton_move_weights_clicked_called(const SkeletonMoveCfg *args);
// the number `number` put into the slider `at` of the pane `pane`. 1 where the text of the skeleton changed
int skeleton_move_slider_number_put(const SkeletonMoveCfg *args);
// The number of the slider `at` of the floating panes as its field shows it, NULL for no slider. Then a typed text put
// into it, and a step of it. Each answer is 1 where the text of the skeleton changed
int skeleton_move_slider_typed(const SkeletonMoveCfg *args);
// the number of the slider `at` of its pane moved by `steps`. 1 where it changed
int skeleton_move_slider_stepped(const SkeletonMoveCfg *args);

#endif
