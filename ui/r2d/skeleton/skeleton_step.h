// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// skeleton_step.h: the changes of the panes of skeleton_editor.c. Each call reads the records
// through `state`. It writes no record but those that its caller gives it in the members `own_`. The
// calls hold no state
#ifndef R2D_SKELETON_STEP_H
#define R2D_SKELETON_STEP_H
#include "skeleton_act.h"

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
    SheetBoxEdge *own_box_edge;
    R2dSkeletonCamera *own_camera;
    SkeletonChanges *own_changes;
    SkeletonChoose *own_choose;
    BoneColor *own_color;
    SkeletonCompensate *own_compensate;
    Reddo2dEditVertices *own_compensate_made;
    SkeletonConstraint *own_constraint;
    R2dSkeletonConstraintPicks *own_constraint_picks;
    R2dSkeletonCurveDrag *own_curve_drag;
    SkeletonDeform *own_deform;
    Reddo2dEditVertices *own_deform_taken;
    SkeletonSheet *own_dopesheet;
    SkeletonDrawn *own_drawn;
    SkeletonEvent *own_event;
    FavorSlider *own_favor;
    SkeletonField *own_field;
    R2dSkeletonGhost *own_ghost_list;
    SkeletonGhosts *own_ghosts;
    R2dSkeletonGhost *own_ghosts_spare;
    SkeletonGraph *own_graph;
    SkeletonHighlight *own_highlight;
    SkeletonInherit *own_inherit;
    SkeletonKeyPicks *own_key_picks;
    R2dSkeletonTake *own_keys_take;
    unsigned int *own_keys_under;
    float *own_mesh_borders;
    float *own_mesh_line;
    Reddo2dEditMesh *own_mesh_made;
    Reddo2dEditMesh *own_mesh_text;
    SkeletonPathNew *own_new;
    SkeletonOrigin *own_origin;
    R2dSkeletonPanesShown *own_panes;
    unsigned int *own_parent_count;
    char (*own_parent_names)[REDDO2D_CHAIN_BYTES];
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
    SkeletonRowSets *own_row_sets;
    unsigned int *own_rows_staying;
    SkeletonSelects *own_selects;
    R2dSkeletonSeparate *own_separate;
    SkeletonSequence *own_sequence;
    SkeletonShape *own_shape;
    SheetDrag *own_sheet_drag;
    R2dSkeletonKeySelected *own_sheet_selected;
    SkeletonDrag *own_drag;
    R2dSkeletonBonesSet *own_drag_set;
    SkeletonMeshEdit *own_mesh_edit;
    SkeletonSkins *own_skins;
    char *own_slider_text;
    SkeletonSlot *own_slot;
    Reddo2dEditVertices *own_slot_vertices;
    SkeletonSoft *own_soft;
    char *own_split_text;
    SkeletonTimeline *own_timeline;
    SkeletonTint *own_tint;
    char (*own_tint_words)[R2D_SKELETON_FIELD_BYTES];
    R2dSkeletonToastShown *own_toast;
    SkeletonTools *own_tools;
    SkeletonTransforms *own_transforms;
    Reddo2dEditDrag *own_transforms_alone;
    R2dSkeletonVertexOrder *own_transforms_order;
    R2dSkeletonBonesSet *own_transforms_set;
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
    unsigned char *own_weights_bone_at;
    Reddo2dEditWeights *own_weights_copied;
    char (*own_weights_copied_names)[REDDO2D_CHAIN_BYTES];
    unsigned long long *own_weights_copied_picks;
    unsigned int *own_weights_copies;
    Reddo2dEditMesh *own_weights_kept;
    int *own_weights_leads;
    unsigned int *own_weights_lines;
    R2dSkeletonWeightsLock *own_weights_locks;
    Reddo2dEditWeights *own_weights_made;
    R2dSkeletonWeightsMesh *own_weights_meshes;
    char (*own_weights_names)[REDDO2D_CHAIN_BYTES];
    Reddo2dEditWeights *own_weights_other;
    char (*own_weights_other_names)[REDDO2D_CHAIN_BYTES];
    SkeletonWeightsOthers *own_weights_others;
    R2dSkeletonWeightsRow *own_weights_rows;
    Reddo2dEditVertices *own_weights_set;
    Reddo2dEditVertices *own_weights_set_made;
    SkeletonWeightsStroke *own_weights_stroked;
    Reddo2dEditWeights *own_weights_table;
    SkeletonWeightsTool *own_weights_tool;
    unsigned int *own_weights_welds;
    R2dSkeletonWeightsWork *own_weights_work;
    R2dSkeletonWires *own_wires;
    const char *key;
    R2dSkeletonChooseRead *read_out;
    unsigned int color;
    unsigned int alpha;
    unsigned int drag;
    CompensateRead *read_out_out;
    const Reddo2dSkeleton *skeleton;
    const Reddo2dPose *to;
    const unsigned int *changed;
    void *context;
    unsigned int bits;
    int keys;
    unsigned int constraint;
    int written;
    unsigned int at;
    double value;
    const R2dSkeletonConstraintRule *rule;
    const R2dSkeletonTake *take;
    float x;
    int free;
    const R2dSkeletonEditorCfg *args;
    const unsigned int *order;
    unsigned int slot;
    unsigned int count;
    unsigned int place;
    unsigned int event;
    const R2dSkeletonEventValues *values;
    unsigned int field;
    double number;
    const char *text;
    unsigned long long length;
    R2dSkeletonFieldOwner own;
    unsigned int row;
    float y;
    unsigned int kind;
    const char *path;
    unsigned int line;
    unsigned long long target;
    const unsigned int *nodes;
    const char *from;
    const char *to_read;
    int moved;
    unsigned int records;
    R2dSkeletonFolderRead *read_folder_read;
    unsigned int write;
    double shift;
    double pivot;
    double factor;
    float place_f32;
    float row_place;
    unsigned long long now_ms;
    int drawing;
    const float *image;
    unsigned int vertex;
    unsigned int lead;
    void (*use)(const Reddo2dSkeleton *skeleton, void *context);
    R2dSkeletonChangeOrder *ordered;
    int way;
    int ranges;
    unsigned int *timelines;
    const unsigned int *lines;
    unsigned int lines_count;
    int fresh;
    int on;
    unsigned int *nodes_out;
    int alone;
    unsigned int next;
    SeparatePress *press_out;
    unsigned int amount;
    R2dSkeletonSequenceWrite *write_out_out;
    const R2dSkeletonBonesSet *set;
    const char *key_word;
    const char *word;
    const unsigned int *bones;
    const Reddo2dPoseValues *values_read;
    int *changes;
    float steps;
    const unsigned long long *picks;
    const unsigned int *codes;
    int adds;
    float grip;
    unsigned int keep;
    R2dSkeletonMeshShown *shown_out;
    const float *box;
    float frame;
    float value_f32;
    R2dSkeletonRun *run;
    unsigned int word_u32;
    int dark;
    int fine;
    unsigned int tool;
    const Reddo2dEditDrag *from_read;
    const Reddo2dPoseValues *to_pose_values;
    int continues;
    const R2dSkeletonVertexPaste *paste;
    const float *press;
    const float *place_read;
    unsigned int from_u32;
    unsigned int to_u32;
    unsigned int parts;
    const unsigned int *dark_read;
    int tinted;
    unsigned long long *picks_out;
    unsigned int before;
    R2dSkeletonTreeEditRead *read_tree_edit_read;
    unsigned int action;
    unsigned long long line_u64;
    unsigned int *count_out;
    int done;
    char act;
    float operand;
    float base;
    R2dSkeletonChangeWord *read_change_word;
    int changed_i32;
    const R2dSkeletonWeightsWork *work;
    float share;
    const Reddo2dEditWeights *table;
    R2dSkeletonWeightsShown *shown_out_out;
} SkeletonStepCfg;

// the work of `r2d_skeleton_editor_picked` (skeleton_editor.h)
void skeleton_step_picked_called(const SkeletonStepCfg *args);
// Adjust of Spine for the move `set` of a drag in animate mode. The selected keys of the timeline of the tool on each
// bone take the change of that bone. The body goes into the text as
// the step of undo `drag`. 1 where the text changed. 0 where Adjust is off, the tool is Shear, or no selected key
// is on that timeline
int skeleton_step_adjusted(const SkeletonStepCfg *args);
// the work of `r2d_skeleton_mesh_linked` (skeleton_editor.h)
unsigned int skeleton_step_mesh_linked_called(const SkeletonStepCfg *args);
// the work of `r2d_skeleton_bone_created` (skeleton_editor.h)
unsigned long long skeleton_step_bone_created_called(const SkeletonStepCfg *args);
// the bone that the press holds dragged to `x`, `y` of `args`, with the keys `keep`. 1 where the text changed
int skeleton_step_bone_dragged(const SkeletonStepCfg *args);
// The color 0xRRGGBB and the alpha `alpha` given to the owner of the open picker. A bone and a dark color take no alpha
int skeleton_step_color_put(const SkeletonStepCfg *args);
// the typed digits `text` put into the color that the picker shows. 1 where the text of the view changed
int skeleton_step_bone_color_typed(const SkeletonStepCfg *args);
// the work of `r2d_skeleton_bone_color_dragged` (skeleton_editor.h)
int skeleton_step_bone_color_dragged_called(const SkeletonStepCfg *args);
// The value `word` for the key `key_word` of each selected bone, NULL to take the key out. `drag` is the step of undo,
// one of VIEW_DRAG_*. 1 where the text changed
int skeleton_step_bone_key_put(const SkeletonStepCfg *args);
// the work of `r2d_skeleton_bone_keys_turned` (skeleton_editor.h)
int skeleton_step_bone_keys_turned_called(const SkeletonStepCfg *args);
// the work of `r2d_skeleton_bone_keys_keyed` (skeleton_editor.h)
int skeleton_step_bone_keys_keyed_called(const SkeletonStepCfg *args);
// the typed text `text` put into the length of each selected bone. 1 where the text of the view changed
int skeleton_step_bone_length_typed(const SkeletonStepCfg *args);
// The bone at the line `line` picked in the tree, with the cursor of the text of the view `key` on its statement
void skeleton_step_bone_row_picked(const SkeletonStepCfg *args);
// the work of `r2d_skeleton_parent_bone_put` (skeleton_editor.h)
unsigned int skeleton_step_parent_bone_put_called(const SkeletonStepCfg *args);
// the work of `r2d_skeleton_parent_slots_put` (skeleton_editor.h)
unsigned int skeleton_step_parent_slots_put_called(const SkeletonStepCfg *args);
// the work of `r2d_skeleton_parent_grown` (skeleton_editor.h)
unsigned int skeleton_step_parent_grown_called(const SkeletonStepCfg *args);
// The change `set` given to the bones in the view `key` as the step of undo `drag`, with Compensation where it is on. 1
// where the text changed
int skeleton_step_bones_changed(const SkeletonStepCfg *args);
// the same change with no Compensation, as the Pose tool gives it
int skeleton_step_bones_written(const SkeletonStepCfg *args);
// The selected keys scaled by the edge of the drag at the frame `place`, by whole frames unless `free`. 1 where the
// text changed
int skeleton_step_box_edge_moved(const SkeletonStepCfg *args);
// The press of `read` put into the text of the view `key`. The constraint then is the pick of the tree, with the cursor
// on its statement. The answer is the line of its statement, 0 where the text does not change
unsigned int skeleton_step_choose_put(const SkeletonStepCfg *args);
// the work of `r2d_skeleton_choose_begun` (skeleton_editor.h)
unsigned int skeleton_step_choose_begun_called(const SkeletonStepCfg *args);
// the work of `r2d_skeleton_choose_turned` (skeleton_editor.h)
unsigned int skeleton_step_choose_turned_called(const SkeletonStepCfg *args);
// the work of `r2d_skeleton_choose_put` (skeleton_editor.h)
unsigned int skeleton_step_choose_put_called(const SkeletonStepCfg *args);
// the work of `r2d_skeleton_clip_pasted` (skeleton_editor.h)
int skeleton_step_clip_pasted_called(const SkeletonStepCfg *args);
// Each changed bone and each child bone with a change given to the pose on show in animate mode
void skeleton_step_compensate_keyed(const SkeletonStepCfg *args);
// the move of the read worked out from the press, in the skeleton of the text of the press
void skeleton_step_compensate_moved(const SkeletonStepCfg *args);
void skeleton_step_compensate_moved_used(const void *call, const Reddo2dSkeleton *skeleton, void *context);
// The change `set` in the view `key` with Compensation, as the step of undo `drag`. `changes` takes 1 where the text
// changed. 1, or 0 where Compensation is off, and the caller then writes the bones alone
int skeleton_step_editor_compensate_moved(const SkeletonStepCfg *args);
// The path `path` put into the text of the view `key` for the files of the kind `kind`, as one step of undo. The cursor
// stays on its statement. 1 where the text changed
int skeleton_step_files_path_put(const SkeletonStepCfg *args);
// the work of `r2d_skeleton_files_browsed` (skeleton_editor.h)
int skeleton_step_files_browsed_called(const SkeletonStepCfg *args);
// the value `value` of the row `rule` put into the statement of the picked constraint. `drag` is the step of undo
int skeleton_step_constraint_written(const SkeletonStepCfg *args);
// The timelines of the bits `bits` of the constraint at the place `constraint` made changes, whose values are in the
// table. They take a key where Auto Key is on or `keys` is 1. `drag` is the step of undo. 1 where the text changed
int skeleton_step_constraint_held_put(const SkeletonStepCfg *args);
// The timelines of the bits `bits` of the picked constraint as changes, from the values of the read. They take a key
// where Auto Key is on or `keys` is 1. 1 where the text changed
int skeleton_step_constraint_changed(const SkeletonStepCfg *args);
// The position `value` for the path constraint at the place `constraint`, whose statement is at the line `line` from 1.
// Setup mode writes it. Animate mode holds it as a change, or keys it with Auto Key. `drag` is the step of undo. 1
// where the text changed
int skeleton_step_constraint_positioned(const SkeletonStepCfg *args);
// The value `value` for the row `at`, and for each other weight with it where Link sliders is on. 1 where the text
// changed
int skeleton_step_constraint_put(const SkeletonStepCfg *args);
// The text of the number in the row `at`, NULL where it takes no change. The two calls after it put the text of the
// open field, and step the number. Each gives 1 where the text of the view changed
int skeleton_step_constraint_typed(const SkeletonStepCfg *args);
// the number of the row `at` of the properties moved by `steps`. 1 where it changed
int skeleton_step_constraint_stepped(const SkeletonStepCfg *args);
// the six offsets that Match gives, written as one step of undo
int skeleton_step_constraint_match(const SkeletonStepCfg *args);
// the work of `r2d_skeleton_constraint_pressed` (skeleton_editor.h)
int skeleton_step_constraint_pressed_called(const SkeletonStepCfg *args);
// the work of `r2d_skeleton_constraint_named` (skeleton_editor.h)
unsigned long long skeleton_step_constraint_named_called(const SkeletonStepCfg *args);
// the work of `r2d_skeleton_constraint_keyed` (skeleton_editor.h)
int skeleton_step_constraint_keyed_called(const SkeletonStepCfg *args);
// The copied values that differ put into the statement of the picked constraint. `written` is 1 where the step of undo
// has a write already, and the answer is 1 where it has one now
int skeleton_step_constraint_pasted_setup(const SkeletonStepCfg *args);
// the work of `r2d_skeleton_constraint_pasted` (skeleton_editor.h)
unsigned int skeleton_step_constraint_pasted_called(const SkeletonStepCfg *args);
// the work of `r2d_skeleton_constraint_globaled` (skeleton_editor.h)
int skeleton_step_constraint_globaled_called(const SkeletonStepCfg *args);
// the order of `ordered` put into the text of the view `key`. 1 where the text changed
int skeleton_step_ordered_put(const SkeletonStepCfg *args);
// the work of `r2d_skeleton_constraint_ordered` (skeleton_editor.h)
int skeleton_step_constraint_ordered_called(const SkeletonStepCfg *args);
// the work of `r2d_skeleton_constraint_settled` (skeleton_editor.h)
int skeleton_step_constraint_settled_called(const SkeletonStepCfg *args);
// the work of `r2d_skeleton_graph_keyed` (skeleton_editor.h)
unsigned long long skeleton_step_graph_keyed_called(const SkeletonStepCfg *args);
// the work of `r2d_skeleton_graph_deleted` (skeleton_editor.h)
int skeleton_step_graph_deleted_called(const SkeletonStepCfg *args);
// the work of `r2d_skeleton_graph_handled` (skeleton_editor.h)
int skeleton_step_graph_handled_called(const SkeletonStepCfg *args);
// The selected keys scaled by the edge of the drag at the frame `x`, by whole frames unless `free`. The other edge
// stays, and `shift` of the drag keeps the factor of the last write. 1 where the text changed
int skeleton_step_curve_edge_moved(const SkeletonStepCfg *args);
// the work of `r2d_skeleton_graph_moved` (skeleton_editor.h)
int skeleton_step_graph_moved_called(const SkeletonStepCfg *args);
// the work of `r2d_skeleton_key_deformed` (skeleton_editor.h)
int skeleton_step_key_deformed_called(const SkeletonStepCfg *args);
// the move of the pointer to the place of `args` given to what the press holds, 1 where the view changed
int skeleton_step_drag_moved(const SkeletonStepCfg *args);
// The picked slots of the editor found again in `skeleton` by their names, as a new draw order gives new numbers
void skeleton_step_drawn_followed(const SkeletonStepCfg *args);
// The rows under Draw Order put in the order on show, and the state of its key button
void skeleton_step_drawn_states(const SkeletonStepCfg *args);
// The new order `order` as a change of the frame on show, or keyed where Auto Key is on or `keys` is 1. 1 where the
// text changed
int skeleton_step_drawn_changed(const SkeletonStepCfg *args);
// The `count` slots from the `slot` `slot` on moved to the place `place` of the draw order, 0 for the back. The others
// keep their order. 1 where the text changed
int skeleton_step_drawn_moved(const SkeletonStepCfg *args);
// the work of `r2d_skeleton_draw_order_placed` (skeleton_editor.h)
int skeleton_step_draw_order_placed_called(const SkeletonStepCfg *args);
// the work of `r2d_skeleton_draw_order_stepped` (skeleton_editor.h)
int skeleton_step_draw_order_stepped_called(const SkeletonStepCfg *args);
// The selected nodes of the tree in the order of their kinds and their places, in a cell of the temporary tier, with
// their count. A folder gives each of its records. NULL where the pool has no cell
unsigned int *skeleton_step_tree_nodes_taken(const SkeletonStepCfg *args);
// the text of the view on show read by `use`, which takes the nodes of the selection as its context
void skeleton_step_row_sets_read(const SkeletonStepCfg *args);
// 1 where the selection is not that of the last call
int skeleton_step_row_sets_moved(const SkeletonStepCfg *args);
// The pane of the edit `action` opened on the selection of the view `key`. Rename opens on its node at `at`. 1, or 0
// where the edit takes no node
int skeleton_step_tree_edit_begun(const SkeletonStepCfg *args);
// the work of `r2d_skeleton_tree_opened` (skeleton_editor.h)
int skeleton_step_tree_opened_called(const SkeletonStepCfg *args);
// the work of `r2d_skeleton_tree_turned` (skeleton_editor.h)
void skeleton_step_tree_turned_called(const SkeletonStepCfg *args);
// The names that the editor holds of what it shows, from the text after a rename. Each thing keeps its place
void skeleton_step_tree_names_read(const SkeletonStepCfg *args);
void skeleton_step_tree_names_read_used(const void *call, const Reddo2dSkeleton *skeleton, void *context);
// The copies of `read` selected in the tree of the view `key`. The line of the first one from 1, or 1 for none
unsigned int skeleton_step_tree_copies_selected(const SkeletonStepCfg *args);
// Nothing selected in the view `key`. The line from 1 that the cursor of the text takes: that of the active animation
// in animate mode, else the first line
unsigned int skeleton_step_tree_selection_cleared(const SkeletonStepCfg *args);
// The nodes of `read` stay the selection after their rename, and the cursor of the text stays on its line
unsigned int skeleton_step_tree_names_followed(const SkeletonStepCfg *args);
// Rename after OK. It goes to the next node where `done` is 1. Else the field of the pane opens again, as the name
// cannot stand
void skeleton_step_tree_rename_next(const SkeletonStepCfg *args);
// The move `read` of records into another folder, put into the text of the view `key`. Its nodes are those of the
// selection, or its own where it has some
int skeleton_step_folder_written(const SkeletonStepCfg *args);
// The folder of the path `path` with its last slash picked, for the records of the kind `records`
void skeleton_step_folder_path_picked(const SkeletonStepCfg *args);
// The `count` nodes `nodes` of a drag put into the folder `to`. `from` is the path of the folder of the drag, and is
// empty for a record alone. With `moved` at 1 the write joins the step of undo of the move
int skeleton_step_folder_dragged(const SkeletonStepCfg *args);
// the typed path given to the picked folder. 1, or 0 where it cannot stand
int skeleton_step_folder_renamed(const SkeletonStepCfg *args);
// The copy of the picked folder of skins, with a copy of each of its skins, as one step of undo. The line of the first
// skin from 1, or 0 where the text does not change
unsigned int skeleton_step_folder_skins_copied(const SkeletonStepCfg *args);
// the work of `r2d_skeleton_tree_foldered` (skeleton_editor.h)
int skeleton_step_tree_foldered_called(const SkeletonStepCfg *args);
// the work of `r2d_skeleton_tree_dropped` (skeleton_editor.h)
int skeleton_step_tree_dropped_called(const SkeletonStepCfg *args);
// The new record of the kind `kind` at the line `line` put into the picked folder of its kind, in the step of undo of
// the record
void skeleton_step_folder_record_taken(const SkeletonStepCfg *args);
// the work of `r2d_skeleton_tree_put` (skeleton_editor.h)
unsigned int skeleton_step_tree_put_called(const SkeletonStepCfg *args);
// The edit `use` of the selected nodes put into the text of the view `key`. The selection stays, and the cursor goes
// with the statement of the row `lead`. 1, or 0 where the text does not change
int skeleton_step_nodes_written(const SkeletonStepCfg *args);
// The values `values` of the event `event` as a change, keyed where Auto Key is on or `keys` is 1. 1 where the text
// changed
int skeleton_step_event_changed(const SkeletonStepCfg *args);
// The field `field` of the picked event put: the number `number`, or the `length` bytes at `text`. 1 where the text of
// the view changed
int skeleton_step_event_put(const SkeletonStepCfg *args);
// The text of the field `field` of the picked event, NULL where it takes no change. The two calls after it put the text
// of the open field, and step its number. Each gives 1 where the text of the view changed
int skeleton_step_event_typed(const SkeletonStepCfg *args);
// the number of the field `field` of the event moved by `steps`. 1 where it changed
int skeleton_step_event_stepped(const SkeletonStepCfg *args);
// the work of `r2d_skeleton_event_keyed` (skeleton_editor.h)
int skeleton_step_event_keyed_called(const SkeletonStepCfg *args);
// the work of `r2d_skeleton_event_made` (skeleton_editor.h)
unsigned int skeleton_step_event_made_called(const SkeletonStepCfg *args);
// the keys of the curves on show at the frame on show put into the selection
void skeleton_step_favor_shown_selected(const SkeletonStepCfg *args);
// the work of `r2d_skeleton_favor_grabbed` (skeleton_editor.h)
int skeleton_step_favor_grabbed_called(const SkeletonStepCfg *args);
// the work of `r2d_skeleton_favor_moved` (skeleton_editor.h)
int skeleton_step_favor_moved_called(const SkeletonStepCfg *args);
// the text on show of a field with the owner `own`, NULL where it takes no change
const char *skeleton_step_field_text_shown(const SkeletonStepCfg *args);
// the field `field` past those of the bar opened with its text selected, where the view shows it
void skeleton_step_field_value_opened(const SkeletonStepCfg *args);
// the work of `r2d_skeleton_field_opened` (skeleton_editor.h)
void skeleton_step_field_opened_called(const SkeletonStepCfg *args);
// the work of `r2d_skeleton_field_typed` (skeleton_editor.h)
int skeleton_step_field_typed_called(const SkeletonStepCfg *args);
// The number of the open field `field` of the bar put. The frame field shows its frame, and a box sets its end of the
// loop range, or clears it where it is empty. Each end is the last frame at most
void skeleton_step_field_bar_put(const SkeletonStepCfg *args);
// The code of `codes` as the inherit of each bone whose bit is in `picks`, at the frame on show. With `keys` at 1 or
// Auto Key on, it takes a key. 1 where the text changed
int skeleton_step_inherit_changed(const SkeletonStepCfg *args);
// the work of `r2d_skeleton_sheet_keyed` (skeleton_editor.h)
unsigned long long skeleton_step_sheet_keyed_called(const SkeletonStepCfg *args);
// The key whose statement is at `line` chosen. Without `adds`, a key outside the selection becomes the whole selection.
// With `adds`, the key joins the selection, or leaves it where the selection holds it
void skeleton_step_line_chosen(const SkeletonStepCfg *args);
// the work of `r2d_skeleton_sheet_boxed` (skeleton_editor.h)
void skeleton_step_sheet_boxed_called(const SkeletonStepCfg *args);
// The box moved to the frame `place` and the row `row_place` at `now_ms`. The selection is the selection at the start
// of the box, and each key whose frame and row the box holds. The box keeps the frames of the first and the last key
// that it holds
void skeleton_step_keys_box_swept(const SkeletonStepCfg *args);
// The keys of the take written by `write`: the selected keys `shift` seconds on, or scaled by `factor` from the time
// `pivot` for a scale. `drag` is the step of undo of the replace. 1 where the text changed
int skeleton_step_keys_body_written(const SkeletonStepCfg *args);
// The keys of the take written by `write` with the selected keys `shift` seconds on, over the body in the text. `drag`
// is the step of undo of the replace. 1 where the text changed. Then the selection holds the new lines of the selected
// keys, and the Dopesheet and the Graph read again
int skeleton_step_keys_written(const SkeletonStepCfg *args);
// The selected keys of the take scaled in time by `factor` from the time `pivot`, written as
// skeleton_editor_keys_written writes them. 1 where the text changed
int skeleton_step_keys_scaled(const SkeletonStepCfg *args);
// The keys of the take written with no shift over the body in the text, as the step of undo `drag`. The cursor of the
// view then goes back to its line. Where it is after the body, it moves by the lines that the body gained or lost. 1
// where the text changed
int skeleton_step_keys_placed_written(const SkeletonStepCfg *args);
// the work of `r2d_skeleton_sheet_swept` (skeleton_editor.h)
int skeleton_step_sheet_swept_called(const SkeletonStepCfg *args);
// the work of `r2d_skeleton_sheet_deleted` (skeleton_editor.h)
int skeleton_step_sheet_deleted_called(const SkeletonStepCfg *args);
// the work of `r2d_skeleton_tree_skinned` (skeleton_editor.h)
int skeleton_step_tree_skinned_called(const SkeletonStepCfg *args);
// The pick of the row `at` of the tree: a bone or a constraint, or none
void skeleton_step_link_picked(const SkeletonStepCfg *args);
// the row `at` of a new tree kept as the row of the picked bone or constraint, where it is that row
void skeleton_step_link_found(const SkeletonStepCfg *args);
// the work of `r2d_skeleton_editor_skin_row` (skeleton_editor.h)
unsigned int skeleton_step_skin_row_called(const SkeletonStepCfg *args);
// the work of `r2d_skeleton_mesh_turned` (skeleton_editor.h)
unsigned int skeleton_step_mesh_turned_called(const SkeletonStepCfg *args);
// the viewport shown again after the options or New changed what it shows
void skeleton_step_mesh_reviewed(const SkeletonStepCfg *args);
// the edit mode ended, and the viewport back to the frame of the store
void skeleton_step_mesh_ended(const SkeletonStepCfg *args);
// Edit Mesh ended where its mesh is no longer the pick. 1 where it ended
int skeleton_step_mesh_left(const SkeletonStepCfg *args);
// the work of `r2d_skeleton_mesh_edited` (skeleton_editor.h)
void skeleton_step_mesh_edited_called(const SkeletonStepCfg *args);
// New begun or ended. The viewport shows the whole image while it is on
void skeleton_step_mesh_drawing_put(const SkeletonStepCfg *args);
// The hull of New closed into the text. 1, or 0 where its places give no hull, and New then goes on
int skeleton_step_mesh_drawn_closed(const SkeletonStepCfg *args);
// the work of `r2d_skeleton_mesh_picked` (skeleton_editor.h)
int skeleton_step_mesh_picked_called(const SkeletonStepCfg *args);
// The selected vertices deleted, or the vertex `vertex` alone where the selection does not hold it. 1 where the text
// changed
int skeleton_step_mesh_vertices_deleted(const SkeletonStepCfg *args);
// A press of New at the place `image` on the image, with `grip` its reach in the frame
unsigned int skeleton_step_mesh_drawn_pressed(const SkeletonStepCfg *args);
// The press on the vertex `vertex`: its selection, and the drag that the tool gives it
unsigned int skeleton_step_mesh_vertex_pressed(const SkeletonStepCfg *args);
// the work of `r2d_skeleton_mesh_pressed` (skeleton_editor.h)
unsigned int skeleton_step_mesh_pressed_called(const SkeletonStepCfg *args);
// Whether a drag of Edit Mesh holds, and its move to `x`, `y`. 1 where the text or the view changed. The release writes
// the edge that the drag made
int skeleton_step_mesh_dragged(const SkeletonStepCfg *args);
// the mesh of Edit Mesh as the viewport shows it, into `shown`
void skeleton_step_mesh_shown(const SkeletonStepCfg *args);
// The hull made again from the image with the settings. `drag` is the step of undo. 1 where the text changed
int skeleton_step_trace_made(const SkeletonStepCfg *args);
// the settings of Trace turned on or off. They go on with a new hull. 1 where the text changed
//
int skeleton_step_mesh_trace_turned(const SkeletonStepCfg *args);
// the work of `r2d_skeleton_mesh_traced` (skeleton_editor.h)
int skeleton_step_mesh_traced_called(const SkeletonStepCfg *args);
// the work of `r2d_skeleton_mesh_valued` (skeleton_editor.h)
int skeleton_step_mesh_valued_called(const SkeletonStepCfg *args);
// the settings of Trace, into `shown`
void skeleton_step_mesh_trace_shown(const SkeletonStepCfg *args);
// the work of `r2d_skeleton_soft_slid` (skeleton_editor.h)
void skeleton_step_soft_slid_called(const SkeletonStepCfg *args);
// the work of `r2d_skeleton_files_lit` (skeleton_editor.h)
void skeleton_step_files_lit_called(const SkeletonStepCfg *args);
// The new attachments from the line `line` on, `count` lines, as the selection of the tree and of the viewport
void skeleton_step_files_selected(const SkeletonStepCfg *args);
// The new attachment at the line `line` of the view `key` into the active skin, for the skin placeholder of the row
// with the identity `target`. The write joins the step of undo of the one before. Its new line, or `line` where it
// stays
unsigned int skeleton_step_files_skinned(const SkeletonStepCfg *args);
// The selected images dropped on the row `row`, or on the viewport at the place `x`, `y` for REDDO2D_NONE. The line of
// the first new attachment, or 0
unsigned int skeleton_step_files_images_dropped(const SkeletonStepCfg *args);
// the picked audio file as the audio path of the event of the row `row`. The line of the event, or 0
unsigned int skeleton_step_files_sound_dropped(const SkeletonStepCfg *args);
// the work of `r2d_skeleton_files_dropped` (skeleton_editor.h)
unsigned int skeleton_step_files_dropped_called(const SkeletonStepCfg *args);
// A box of Edit Path ended at the release, with its corners in `box`. The vertices of the path in the box join the
// selection, and with `adds` at 0 they become the whole selection. 1 where Edit Path takes the box
//
int skeleton_step_paths_boxed(const SkeletonStepCfg *args);
// the rows of the selected bones and attachments marked in the tree
void skeleton_step_picks_states(const SkeletonStepCfg *args);
// the work of `r2d_skeleton_bones_cleared` (skeleton_editor.h)
void skeleton_step_bones_cleared_called(const SkeletonStepCfg *args);
// the row `row` put into the selection with `on` at 1, or out of it
void skeleton_step_row_put(const SkeletonStepCfg *args);
// the rows of the `count` sorted nodes at `nodes` put into the selection with `on` at 1, or out of it
void skeleton_step_nodes_put(const SkeletonStepCfg *args);
// The `count` nodes at `nodes` sorted and added to the selection. With `alone` at 1, the selection has no other
// node
void skeleton_step_rows_chosen(const SkeletonStepCfg *args);
// The lead row put into the selection that Ctrl or Shift changes, as a press alone keeps it by the cursor. The answer
// is its row, or the count of the rows where nothing is the selection
unsigned int skeleton_step_rows_lead_kept(const SkeletonStepCfg *args);
// The row `next` made the lead row in place of `lead`. The answer is the line that the cursor of the text takes, 0 for
// none
unsigned int skeleton_step_rows_led(const SkeletonStepCfg *args);
// the work of `r2d_skeleton_tree_added` (skeleton_editor.h)
unsigned int skeleton_step_tree_added_called(const SkeletonStepCfg *args);
// the work of `r2d_skeleton_tree_ranged` (skeleton_editor.h)
unsigned int skeleton_step_tree_ranged_called(const SkeletonStepCfg *args);
// the work of `r2d_skeleton_tree_gathered` (skeleton_editor.h)
unsigned int skeleton_step_tree_gathered_called(const SkeletonStepCfg *args);
// the rest of the pointer on an image ended at `now_ms`. 1 where the image preview then shows
int skeleton_step_picture_followed(const SkeletonStepCfg *args);
// The matches found again in the text of the view. A find of other nodes, `fresh` 1, puts each check on
void skeleton_step_replace_found(const SkeletonStepCfg *args);
// the matches of Find and replace found again, where the text changed
void skeleton_step_replace_followed(const SkeletonStepCfg *args);
// the text of the open field put into Find and replace, and its matches found again
void skeleton_step_replace_typed(const SkeletonStepCfg *args);
// the work of `r2d_skeleton_replace_checked` (skeleton_editor.h)
void skeleton_step_replace_checked_called(const SkeletonStepCfg *args);
// the work of `r2d_skeleton_replace_selected` (skeleton_editor.h)
unsigned int skeleton_step_replace_selected_called(const SkeletonStepCfg *args);
// the work of `r2d_skeleton_replace_put` (skeleton_editor.h)
int skeleton_step_replace_put_called(const SkeletonStepCfg *args);
// the work of `r2d_skeleton_tree_linked` (skeleton_editor.h)
unsigned int skeleton_step_tree_linked_called(const SkeletonStepCfg *args);
// the work of `r2d_skeleton_tree_deselected` (skeleton_editor.h)
void skeleton_step_tree_deselected_called(const SkeletonStepCfg *args);
// the work of `r2d_skeleton_bones_boxed` (skeleton_editor.h)
void skeleton_step_bones_boxed_called(const SkeletonStepCfg *args);
// The box of the bones ended at the release, and the bones whose origin lies in it selected. The cursor of the text
// goes to the first of them, where it is on none of them
void skeleton_step_picks_released(const SkeletonStepCfg *args);
// The pose of the play at `now_ms`, between two frames of the animation. 1 where it is time for one. A play with Repeat
// on holds the end of the animation, where no frame follows
int skeleton_step_playback_between_shown(const SkeletonStepCfg *args);
// The frame on show moved one frame the way `way`, 1 forward and -1 backward. At an end it goes round to the other end
// where the loop is on. Else it goes on past the end of the animation, and backward it stops at the frame 0. With
// `ranges`, a play with the loop on stays inside the loop range where it has both its ends. A frame outside the range
// goes round into it
void skeleton_step_play_stepped(const SkeletonStepCfg *args);
// The play moved on by the frames that are due at the time `now_ms`. 1 where the frame on show changed
//
int skeleton_step_advanced(const SkeletonStepCfg *args);
// The play started the way `way` at the time `now_ms`, or ended where it plays that way. A play backward with no loop
// starts at the last frame where the frame 0 is on show
void skeleton_step_play_started(const SkeletonStepCfg *args);
// the work of `r2d_skeleton_editor_played` (skeleton_editor.h)
int skeleton_step_played_called(const SkeletonStepCfg *args);
// The box of the plot moved to the frame `frame` and the value `value`. The selection is the selection at the start
// of the box, and each key of a curve on show that the box holds
void skeleton_step_plot_swept(const SkeletonStepCfg *args);
// the work of `r2d_skeleton_graph_boxed` (skeleton_editor.h)
void skeleton_step_graph_boxed_called(const SkeletonStepCfg *args);
// the ghosts made again where what they show changed. 1 while they need the pose bake to stay open
void skeleton_step_ghosts_followed(const SkeletonStepCfg *args);
// The keys of the timelines whose bits `timelines` holds for each bone written, then each value that they key loses its
// change. Where `lines` is not NULL, its `lines_count` sorted lines of keys give the timelines. `drag` is the step of
// undo of the replace. 1 where the text changed
int skeleton_step_pose_keyed(const SkeletonStepCfg *args);
// A move of some bones in animate mode. Each of the `count` bones at `bones`
// keeps its values of `values` as its change, with its bits of `changed`. Auto Key keys them in one write, as one step
// of undo `drag`. 1 where the text changed
int skeleton_step_chain_keyed(const SkeletonStepCfg *args);
// the work of `r2d_skeleton_key_set` (skeleton_editor.h)
int skeleton_step_key_set_called(const SkeletonStepCfg *args);
// the work of `r2d_skeleton_key_boned` (skeleton_editor.h)
int skeleton_step_key_boned_called(const SkeletonStepCfg *args);
// the work of `r2d_skeleton_key_changes` (skeleton_editor.h)
int skeleton_step_key_changes_called(const SkeletonStepCfg *args);
// The viewport posed again after a move of a deform. Auto Key keys each deform first, with the step of undo `drag`. 1
// where the text changed
int skeleton_step_deform_automatic(const SkeletonStepCfg *args);
// Each attachment and each color of a `slot`, and each inherit of a bone, that waits for a key takes it. The key
// goes at the frame on show, with the step of undo `drag`. 1 where the text changed
int skeleton_step_visible_key(const SkeletonStepCfg *args);
// The keys of the timelines whose bits `timelines` holds for each bone, at the frame on show, written into the body of
// the active animation. Where `lines` is not NULL, its `lines_count` sorted lines of keys give the timelines. The
// values are those of the pose at that frame, with its changes. `drag` is the step of undo of the replace. 1 where the
// text changed
int skeleton_step_keys_put(const SkeletonStepCfg *args);
// Key shown of Spine, with the step of undo `drag`. Each tool of a bone whose timeline has a key on show at the foot
// takes a key at the frame on show. 1 where the text changed
int skeleton_step_key_shown(const SkeletonStepCfg *args);
// the position handle under the press moved to `x`, `y` of `args`. 1 where the text or the pose changed
int skeleton_step_position_dragged(const SkeletonStepCfg *args);
// the physics of the constraint `constraint` at rest in the viewport and in the Preview, with a new pose
void skeleton_step_physics_rested(const SkeletonStepCfg *args);
// the work of `r2d_skeleton_rows_selected` (skeleton_editor.h)
unsigned long long skeleton_step_rows_selected_called(const SkeletonStepCfg *args);
// the work of `r2d_skeleton_select_put` (skeleton_editor.h)
void skeleton_step_select_put_called(const SkeletonStepCfg *args);
// The keys of the press changed in the text, as one step of undo. 1 where the text changed
int skeleton_step_separate_written(const SkeletonStepCfg *args);
// the work of `r2d_skeleton_slot_separated` (skeleton_editor.h)
int skeleton_step_slot_separated_called(const SkeletonStepCfg *args);
// the work of `r2d_skeleton_bone_keys_separated` (skeleton_editor.h)
int skeleton_step_bone_keys_separated_called(const SkeletonStepCfg *args);
// the write `write` put into the text of the selected attachment as one step of undo. 1 where the text changed
int skeleton_step_sequence_written(const SkeletonStepCfg *args);
// The check Sequence turned. On, the art gives the range. Off, the path takes the number of the setup frame back, and
// the keys of the sequence go. 1 where the text changed
int skeleton_step_sequence_turned(const SkeletonStepCfg *args);
// the range at `text` given to the sequence. 1 where the text changed
int skeleton_step_sequence_ranged(const SkeletonStepCfg *args);
// The value `value` for the value `amount` of a key of the selected attachment, as a change of the frame on show. It
// takes a key where Auto Key is on or `keys` is 1. 1 where the text changed
int skeleton_step_sequence_changed(const SkeletonStepCfg *args);
// The number `number` for FPS or for Frame, the row `row`, inside its bounds. 1 where the text changed
int skeleton_step_sequence_number_given(const SkeletonStepCfg *args);
// the typed text `text` put into the row `at` of the sequence. 1 where it changed
int skeleton_step_sequence_typed(const SkeletonStepCfg *args);
// the number of the row `at` of the sequence moved by `steps`. 1 where it changed
int skeleton_step_sequence_stepped(const SkeletonStepCfg *args);
// a press on the word `word` of the row `at` of the sequence. 1 where it changed
int skeleton_step_sequence_pressed(const SkeletonStepCfg *args);
// the key of the mode of the sequence set from the row `at`. 1 where it changed
int skeleton_step_sequence_key(const SkeletonStepCfg *args);
// The rows of the Dopesheet read again where the text of the view on show changed since their last read. 1 where this
// call read them again
int skeleton_step_sheet_followed(const SkeletonStepCfg *args);
// the work of `r2d_skeleton_sheet_framed` (skeleton_editor.h)
int skeleton_step_sheet_framed_called(const SkeletonStepCfg *args);
// the work of `r2d_skeleton_timeline_held` (skeleton_editor.h)
int skeleton_step_timeline_held_called(const SkeletonStepCfg *args);
// the work of `r2d_skeleton_timeline_scrubbed` (skeleton_editor.h)
int skeleton_step_timeline_scrubbed_called(const SkeletonStepCfg *args);
// the work of `r2d_skeleton_sheet_setting_turned` (skeleton_editor.h)
void skeleton_step_sheet_setting_turned_called(const SkeletonStepCfg *args);
// While Sync is on, the columns of the Dopesheet and the frames of the plot of the Graph agree. A change of the plot
// since the last call moves the columns, and then the plot takes the columns
void skeleton_step_sync_viewed(const SkeletonStepCfg *args);
// the rows, the Dopesheet and the frame read again after a change of the skins on show
void skeleton_step_skins_changed(const SkeletonStepCfg *args);
// the work of `r2d_skeleton_lists_pinned` (skeleton_editor.h)
int skeleton_step_lists_pinned_called(const SkeletonStepCfg *args);
// the work of `r2d_skeleton_lists_moved` (skeleton_editor.h)
int skeleton_step_lists_moved_called(const SkeletonStepCfg *args);
// The statement of a new event put into the text of the view `key`. The answer is its line, 0 for none
//
unsigned int skeleton_step_event_written(const SkeletonStepCfg *args);
// the work of `r2d_skeleton_animation_made` (skeleton_editor.h)
unsigned int skeleton_step_animation_made_called(const SkeletonStepCfg *args);
// The changes of the slots on show, or in the text with `keys` at 1. `drag` is the step of undo. 1 where the text
// changed
int skeleton_step_slot_changes_shown(const SkeletonStepCfg *args);
// The parts `parts` of each selected `slot` changed on show, or keyed where Auto Key is on or `keys` is 1. Each one has
// its color. With `dark_read` it takes that dark color where it has Tint Black, and with NULL it keeps its own. `drag`
// is the step of undo. 1 where the text changed
int skeleton_step_slots_changed(const SkeletonStepCfg *args);
// The word `word` for the key `key_word` in the statement of each selected `slot`, NULL to take the key out. With
// `tinted` at 1 a `slot` without Tint Black keeps its statement
int skeleton_step_slots_written(const SkeletonStepCfg *args);
// The color 0xRRGGBBAA of the picked `slot`, or its dark color 0xRRGGBB where `dark` is 1. Setup mode writes it, and
// animate mode holds it as a change or keys it with Auto Key. `drag` is the step of undo. 1 where the text changed
int skeleton_step_slot_colored(const SkeletonStepCfg *args);
// the work of `r2d_skeleton_slot_keyed` (skeleton_editor.h)
int skeleton_step_slot_keyed_called(const SkeletonStepCfg *args);
// The bits of the selected slots into `picks`, with the `slot` of each selected attachment. The answer is the first
// `slot`, or REDDO2D_NONE
unsigned int skeleton_step_tint_picked(const SkeletonStepCfg *args);
// Slot Color as the view shows it
R2dSkeletonTintShown skeleton_step_tint_shown(const SkeletonStepCfg *args);
// The parts `parts` of the color `color`, 0xRRGGBBAA, put on each selected `slot`. `drag` is the step of undo. 1 where
// the text changed
int skeleton_step_tint_put(const SkeletonStepCfg *args);
// the color of the picker put on the slots, with the parts that differ from the color `before`, 0xRRGGBBAA
int skeleton_step_tint_picker_put(const SkeletonStepCfg *args);
// the work of `r2d_skeleton_tint_dragged` (skeleton_editor.h)
int skeleton_step_tint_dragged_called(const SkeletonStepCfg *args);
// the digits of the field `field` of Slot Color, NULL where no field shows them
const char *skeleton_step_tint_text(const SkeletonStepCfg *args);
// the typed text `text` put into the field `field` of Slot Color. 1 where a color changed
int skeleton_step_tint_typed(const SkeletonStepCfg *args);
// the number of the field `field` of Slot Color moved by `steps`. 1 where a color changed
int skeleton_step_tint_stepped(const SkeletonStepCfg *args);
// the work of `r2d_skeleton_slot_tinted` (skeleton_editor.h)
int skeleton_step_slot_tinted_called(const SkeletonStepCfg *args);
// the work of `r2d_skeleton_transform_pasted` (skeleton_editor.h)
int skeleton_step_transform_pasted_called(const SkeletonStepCfg *args);
// The act `act` with the number `operand` on the field `at` as the step of undo `drag`, from the number `base` that it
// shows. With `continues` at 1, the put is a further move of a drag of the field. 1 where the selection changed
int skeleton_step_values_put(const SkeletonStepCfg *args);
// The `length` bytes at `text`, which end in a 0, put as the value of the number field `at`. A `+`, `*` or `/` at the
// start works on the value. 1 where the bone changed, and 0 also for a text that is no number
int skeleton_step_value_typed(const SkeletonStepCfg *args);
// the value of the number field `at` moved by `steps` steps, smaller ones for `fine`. 1 where the bone changed
int skeleton_step_value_stepped(const SkeletonStepCfg *args);
// the work of `r2d_skeleton_value_pressed` (skeleton_editor.h)
void skeleton_step_value_pressed_called(const SkeletonStepCfg *args);
// The selection followed in `skeleton`: the attachment that its `slot` shows. A `slot` that shows no path,
// `boundingbox` or clip ends the selection
void skeleton_step_shape_followed(const SkeletonStepCfg *args);
// The drag of vertices moved to `x`, `y` in the units of the pose, with the keys `keep` of edit.h. The block of the
// attachment takes the new vertices. 1 where the text changed
int skeleton_step_vertices_dragged(const SkeletonStepCfg *args);
// The tool `tool` on the vertices of the selected attachment, as a drag from `press` to `place`. Both count from
// the origin of the tool, along x and y of the pose. With `continues` at 1, the drag goes on from its first press. 1
// where the attachment changed
int skeleton_step_vertices_tool_moved(const SkeletonStepCfg *args);
// the places of `paste` put onto the selected vertices of the view `key`, as one step of undo. 1 where they changed
//
int skeleton_step_vertices_pasted(const SkeletonStepCfg *args);
// The new numbers `to` of `tool` put on that attachment, whose numbers are in `from`. With `continues` at 1, the change
// is from the numbers of the first call of a drag. 1 where the attachment changed
int skeleton_step_vertices_number_put(const SkeletonStepCfg *args);
// The run `run` made by `use` from the text of the view `key`, with `context`, and put there. The cursor stays, and so
// does the pick of the tree. 1 where the text changed
int skeleton_step_run_stayed(const SkeletonStepCfg *args);
// the change `read` put into the text of the view `key`. 1 where the text changed
int skeleton_step_visible_written(const SkeletonStepCfg *args);
// The value `word` for the key `key_word` of the statement at the line `line` from 1 of the text of the view `key`,
// NULL to take the key out. `drag` is the step of undo. 1 where the text changed
int skeleton_step_line_word_put(const SkeletonStepCfg *args);
// the work of `r2d_skeleton_visible_turned` (skeleton_editor.h)
int skeleton_step_visible_turned_called(const SkeletonStepCfg *args);
// the work of `r2d_skeleton_visible_keyed` (skeleton_editor.h)
int skeleton_step_visible_keyed_called(const SkeletonStepCfg *args);
// The work s_weights_work done on the attachment of the pane, and its block written into the text of the view `key` as
// the step of undo `drag`. 1 where the text changed
int skeleton_step_weights_written(const SkeletonStepCfg *args);
// A change of the weights in the view `key` ended. The cursor goes back to the statement that leads the selection, and
// the tree and the table read the new text. A change of an attachment above the lead moves the line of the lead, and
// the selection follows it
void skeleton_step_weights_settled(const SkeletonStepCfg *args);
// The work s_weights_work done on each other attachment of the selection in the view `key`. Where `changed` is 1, the
// lead has it too, and its write began the step of undo. The selected bones are those with the names of the bones of
// the lead. The answer is 1 where the text of one of them changed
int skeleton_step_weights_others_put(const SkeletonStepCfg *args);
// The action `work` on the selection of the view `key` as one step of undo. The selection stays. 1 where the text
// changed
int skeleton_step_weights_put(const SkeletonStepCfg *args);
// The tables of the other attachments of the selection written into the text of the view `key`. The writes are a part
// of the step of undo of the stroke. A write can move the lines under it, and thus each write reads its line first. 1
// where the text changed
int skeleton_step_weights_others_stroked(const SkeletonStepCfg *args);
// The table written into the text of the view `key`, as a part of the step of undo of the stroke. The table stays as
// it is until the stroke ends. 1 where the text changed
int skeleton_step_weights_stroke_put(const SkeletonStepCfg *args);
// the end of a stroke or of a slider
void skeleton_step_weights_stroke_ended(const SkeletonStepCfg *args);
// 1 while the Weights tool works on the weights of the selection, and the change of the tool from `from` to `to`
//
void skeleton_step_weights_tooled(const SkeletonStepCfg *args);
// the work of `r2d_skeleton_weights_stroked` (skeleton_editor.h)
unsigned int skeleton_step_weights_stroked_called(const SkeletonStepCfg *args);
// the work of `r2d_skeleton_weights_copied` (skeleton_editor.h)
int skeleton_step_weights_copied_called(const SkeletonStepCfg *args);
// the work of `r2d_skeleton_weights_pasted` (skeleton_editor.h)
int skeleton_step_weights_pasted_called(const SkeletonStepCfg *args);
// the slider Weight put at `share`: the selected bones take that weight on the selected vertices
int skeleton_step_weights_slider_set(const SkeletonStepCfg *args);
// what the viewport shows of the tool into `shown`, with the weights of `table`
void skeleton_step_weights_tool_shown(const SkeletonStepCfg *args);
// Bind turned. Its end with an attachment as the selection binds the bones that it holds. 1 where the text changed
int skeleton_step_weights_bind_turned(const SkeletonStepCfg *args);
// the end of the drag of a slider of the Weights pane
void skeleton_step_weights_released(const SkeletonStepCfg *args);
// the work of `r2d_skeleton_weights_acted` (skeleton_editor.h)
int skeleton_step_weights_acted_called(const SkeletonStepCfg *args);
// the work of `r2d_skeleton_weights_opted` (skeleton_editor.h)
int skeleton_step_weights_opted_called(const SkeletonStepCfg *args);
// the work of `r2d_skeleton_weights_slid` (skeleton_editor.h)
int skeleton_step_weights_slid_called(const SkeletonStepCfg *args);
// The number of the slider `at` of the floating panes as its field shows it, NULL for no slider. Then a typed text put
// into it, and a step of it. Each answer is 1 where the text of the skeleton changed
const char *skeleton_step_slider_text(const SkeletonStepCfg *args);
// the work of `r2d_skeleton_weights_ordered` (skeleton_editor.h)
int skeleton_step_weights_ordered_called(const SkeletonStepCfg *args);
// the work of `r2d_skeleton_weights_pressed` (skeleton_editor.h)
int skeleton_step_weights_pressed_called(const SkeletonStepCfg *args);
// the floating Weights pane as the view shows it
R2dSkeletonWeightsShown skeleton_step_weights_shown(const SkeletonStepCfg *args);

#endif
