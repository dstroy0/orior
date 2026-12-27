// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// skeleton_read.h: what the state machine of skeleton_editor.c shows and answers. Each call reads the
// records through `state` and holds no state
#ifndef R2D_SKELETON_READ_H
#define R2D_SKELETON_READ_H
#include "skeleton_state.h"

// the records, and the values that a call takes
typedef struct
{
    const SkeletonState *state;
    unsigned int row;
    const R2dSkeletonEditorCfg *args;
    unsigned int color;
    unsigned int alpha;
    char *text_out;
    const R2dSkeletonConstraintRule *rule;
    unsigned int *order;
    unsigned int place;
    unsigned int field;
    unsigned int at;
    R2dSkeletonConstraintShown *shown_out;
    char *path_out;
    unsigned int *nodes_out;
    unsigned int section;
    unsigned int check;
    R2dSkeletonGhost *ghost_out;
    float frame;
    GhostShape *shape_out;
    const GhostShape *shape;
    const char *record;
    unsigned int timeline;
    unsigned int bone;
    unsigned int vertex;
    const Reddo2dSkeleton *skeleton;
    const Reddo2dPose *pose;
    unsigned int line;
    Reddo2dEditMesh *mesh_out;
    float x;
    float y;
    float grip;
    float *place_out;
    unsigned int *count_out;
    Reddo2dBakeOutline *outlines;
    float *places_out;
    unsigned int changed;
    unsigned int track;
    const Reddo2dAttachment *attachment;
    float *size_out;
    SkeletonSelect *select_out;
    const unsigned int *places;
    unsigned int count;
    const SkeletonSelect *select;
    const SkeletonSelect *left;
    const SkeletonSelect *right;
    const char *name;
    const R2dSkeletonBoneLook **looks_out;
    R2dSkeletonBonesSet *set;
    Reddo2dPose *pose_out;
    const R2dSkeletonKeyPutCfg *put;
    unsigned int foot;
    char *folder;
    float *x_out;
    float *y_out;
    unsigned int setup;
    unsigned int *start_out;
    unsigned int *end_out;
    unsigned long long mark;
    const Reddo2dEditMesh *mesh;
    float *image_out;
    const float *image;
    unsigned int type;
    unsigned int kind;
    unsigned int column;
    Reddo2dPoseValues *values_out;
    const char *key;
    R2dSkeletonRun *run;
    unsigned int slot;
    float *from_out;
    float *across_out;
    unsigned int *attached;
    const char **texts;
    unsigned int pane;
    const unsigned long long *picks;
    unsigned int part;
    int separate;
    float share;
    float radius;
    unsigned long long *picks_out;
    int flips;
    unsigned int other;
    Reddo2dEditWeights *table;
    unsigned long long *slots;
    unsigned long long *bits_out;
} SkeletonReadCfg;

// the find `find` with `.kinds`, `.kind` and the like in the rows of the tree on show
#define SKELETON_READ_FOUND(find_, ...)                                                                                \
    EMBED_CALL(find_, R2dSkeletonTreeFindCfg, .rows_read = args->state->tree->tree,                                    \
               .places_read = args->state->tree->tree_places, .count = args->state->tree->rows, __VA_ARGS__)

// The row of the kind `kind` at the place `place`, or the count of the rows for none. For a constraint it is the row
// under Constraints
unsigned int skeleton_read_tree_row_placed(const SkeletonReadCfg *args);
// the node of the row `row` of the tree, REDDO2D_NONE for a row that is no node
unsigned int skeleton_read_tree_row_node(const SkeletonReadCfg *args);
// the kind of an attachment of the type `type` for the viewport options, R2D_SKELETON_OPTION_IMAGES or _OTHERS
unsigned int skeleton_read_option_kind(const SkeletonReadCfg *args);
// the row `row` that a find gives, with REDDO2D_NONE for none
unsigned int skeleton_read_tree_row_kept(const SkeletonReadCfg *args);
// the place of the key `key` in the tabs open as a skeleton, R2D_SKELETON_EDITOR_TABS where it has none
unsigned int skeleton_read_skeleton_tab_at(const SkeletonReadCfg *args);
// 1 where New can take the pick of the tree for an attachment: a bone or a `slot` in setup mode
//
int skeleton_read_new_offered(const SkeletonReadCfg *args);
// The bone whose tip the place of `args` reaches, among the selected bones on show. REDDO2D_NONE for none
unsigned int skeleton_read_bone_tipped(const SkeletonReadCfg *args);
// the place and the grip of the pointer on the viewport, or EMBED_NULL while it is off
const R2dSkeletonEditorCfg *skeleton_read_bone_pointer(const SkeletonReadCfg *args);
// 1 while the pointer is on the viewport
int skeleton_read_bone_pointing(const SkeletonReadCfg *args);
// 1 while a press of the Create tool or of the length tool holds a bone
int skeleton_read_bone_held(const SkeletonReadCfg *args);
// 1 where the open pane is the picker of a color of `Ghosting`
int skeleton_read_color_ghosting(const SkeletonReadCfg *args);
// 1 where the open pane is a picker with an alpha
int skeleton_read_color_alphas(const SkeletonReadCfg *args);
// 1 where the open pane is a picker
int skeleton_read_color_picking(const SkeletonReadCfg *args);
// The digits of the color 0xRRGGBB and the alpha `alpha` into `text`, R2D_SKELETON_FIELD_BYTES bytes. A picker with no
// alpha gives six digits
void skeleton_read_color_digits(const SkeletonReadCfg *args);
// the typed digits of the color of the open picker, EMBED_NULL where no picker is open
const char *skeleton_read_bone_color_text(const SkeletonReadCfg *args);
// the count of the digits of that color: 8 with an alpha, and else 6
unsigned int skeleton_read_bone_color_digits(const SkeletonReadCfg *args);
// 1 where Name or Select of the bone `bone` is on
int skeleton_read_bone_named(const SkeletonReadCfg *args);
// 1 where Select of the bone `bone` is on
int skeleton_read_bone_selects(const SkeletonReadCfg *args);
// 1 where the bone `bone` is a root
int skeleton_read_bone_rooted(const SkeletonReadCfg *args);
// the count of the bones of the text
unsigned int skeleton_read_bone_count(const SkeletonReadCfg *args);
// the bone whose properties show: that of the cursor, or the first selected bone, or REDDO2D_NONE
unsigned int skeleton_read_bone_lead(const SkeletonReadCfg *args);
// the kinds that the pointer takes in the viewport beside the selection, bits of R2D_SKELETON_TAKES_*
unsigned int skeleton_read_kinds_taken(const SkeletonReadCfg *args);
// the look of each bone of the text, and their count
unsigned int skeleton_read_bone_looks(const SkeletonReadCfg *args);
// 1 where Set Parent takes the selected bones
int skeleton_read_bone_parents(const SkeletonReadCfg *args);
// 1 while Set Parent takes the next press for the selected bones
int skeleton_read_bone_parenting(const SkeletonReadCfg *args);
// 1 where Set Parent takes the selected slots, and 1 while it is on for them
int skeleton_read_slot_parents(const SkeletonReadCfg *args);
// 1 while Set Parent takes the next press for the selected slots
int skeleton_read_slot_parenting(const SkeletonReadCfg *args);
// 1 where Split shows, with the bits of its bones in `picks`
int skeleton_read_split_offered(const SkeletonReadCfg *args);
// the options of the split, with Nested on for a root
unsigned int skeleton_read_split_options(const SkeletonReadCfg *args);
// the number of bones on show: that of the user, or the most that fit
unsigned int skeleton_read_split_count(const SkeletonReadCfg *args);
// the line from 1 of the statement of the press
unsigned int skeleton_read_bones_line(const SkeletonReadCfg *args);
// 1 while a drag of an edge of a kept box holds
int skeleton_read_box_edge_held(const SkeletonReadCfg *args);
// the points of the curves in the store, and whether the store holds
const R2dSkeletonGraphPoint *skeleton_read_store_points(const SkeletonReadCfg *args);
// 1 where the store of the Graph holds curves
int skeleton_read_store_held(const SkeletonReadCfg *args);
// The camera of the viewport, its zoom cleared for another skeleton, and the place of the frame in the world taken from
// `skeleton`
R2dSkeletonCamera skeleton_read_camera(const SkeletonReadCfg *args);
// the Outline pane as the view shows it
R2dSkeletonOutlineShown skeleton_read_outline_shown(const SkeletonReadCfg *args);
// the time at which the rectangle of the Outline pane goes away, 0 while none shows
unsigned long long skeleton_read_outline_deadline(const SkeletonReadCfg *args);
// a move of the drag of the Pose tool to `x`, `y`, with the turn of each bone of the chain into `set`
//
void skeleton_read_chain_dragged(const SkeletonReadCfg *args);
// the mode of the next press for a constraint
unsigned int skeleton_read_choosing(const SkeletonReadCfg *args);
// the kind of the new constraint that takes the presses
unsigned int skeleton_read_choose_kind(const SkeletonReadCfg *args);
// the options of Compensation that act in the mode on show, bits of REDDO2D_COMPENSATE_*
unsigned int skeleton_read_compensating(const SkeletonReadCfg *args);
// the options that the change on now takes: those that are on, and those that it forces
unsigned int skeleton_read_compensate_options(const SkeletonReadCfg *args);
// 1 where a constraint has a change that no key holds, and those changes lost
int skeleton_read_constraint_held(const SkeletonReadCfg *args);
// the changes that no key holds put on the values of the constraints of `pose`
void skeleton_read_constraint_posed(const SkeletonReadCfg *args);
// The changed values of the constraints put into the take of `put` as keys. 1, or 0 where the take has no room
int skeleton_read_constraint_put(const SkeletonReadCfg *args);
// 1 where the row `rule` takes no change now
int skeleton_read_constraint_locked(const SkeletonReadCfg *args);
// the state of the key button of the row `rule`, one of R2D_SKELETON_EDITOR_KEY_*
unsigned int skeleton_read_constraint_state(const SkeletonReadCfg *args);
// the kind of the files of the picked group, REDDO2D_MEDIA_KINDS where the pick is another one
unsigned int skeleton_read_files_kind(const SkeletonReadCfg *args);
// 1 where the group Images or Audio is the pick, whose properties are Limit and the path
int skeleton_read_files_offered(const SkeletonReadCfg *args);
// the path of the picked group, EMBED_NULL for the row of the check
const char *skeleton_read_files_text(const SkeletonReadCfg *args);
// the rows of the group Images or Audio into `shown_out`: Limit and the path
void skeleton_read_files_shown(const SkeletonReadCfg *args);
// 1 where the next press gives a path constraint its target
int skeleton_read_constraint_path(const SkeletonReadCfg *args);
// a bit for each selected constraint, by its place
unsigned long long skeleton_read_constraint_picks(const SkeletonReadCfg *args);
// 1 where a drag of the keys of the Graph holds, else 0
int skeleton_read_curve_held(const SkeletonReadCfg *args);
// each deform that no key holds put into the slots of `pose`
void skeleton_read_deform_posed(const SkeletonReadCfg *args);
// the deforms of the last press put into the slots of `pose`
void skeleton_read_deform_press_posed(const SkeletonReadCfg *args);
// 1 while the editor holds a deform that no key holds, and each such deform lost
int skeleton_read_deform_held(const SkeletonReadCfg *args);
// The keys of the deforms that wait for the put into the take `take`, and 1 into `any` where there is one. 1, or 0
// where the take has no room
int skeleton_read_deform_put(const SkeletonReadCfg *args);
// A bit for each selected vertex that stands off its setup pose. EMBED_NULL in setup mode and while the animation plays
const unsigned long long *skeleton_read_deform_marks(const SkeletonReadCfg *args);
// The place of the last key of the draw order up to the place on show, REDDO2D_NONE for none
unsigned int skeleton_read_drawn_key_frame(const SkeletonReadCfg *args);
// the order on show into `order`, the `slot` at each place, with the change that no key holds
void skeleton_read_drawn_order_shown(const SkeletonReadCfg *args);
// the order of the keys at the place on show into `order`, with no change
void skeleton_read_drawn_order_keyed(const SkeletonReadCfg *args);
// the slots of the folder of the row `row` into `bits_out`, a bit for each, also those of another run of the folder
void skeleton_read_drawn_folder_slots(const SkeletonReadCfg *args);
// the rows of the tree with Draw Order, for the calls of skeleton_drawn_row.h
R2dSkeletonDrawnRowCfg skeleton_read_drawn_rows_read(const SkeletonReadCfg *args);
// the row after the last row of Draw Order
unsigned int skeleton_read_drawn_rows_end(const SkeletonReadCfg *args);
// the row of the `slot` at the place `place` from the front, or the count of the rows for none
unsigned int skeleton_read_drawn_row_at(const SkeletonReadCfg *args);
// the slots of the row `row` under Draw Order
R2dSkeletonDrawnRun skeleton_read_drawn_run_read(const SkeletonReadCfg *args);
// 1 where the draw order has a change that no key holds, and that change lost
int skeleton_read_drawn_held(const SkeletonReadCfg *args);
// the change of the draw order put into `pose`
void skeleton_read_drawn_posed(const SkeletonReadCfg *args);
// The changed draw order put into the take of `put` as its key and the keys of its folders. 1, or 0 where the take has
// no room
int skeleton_read_drawn_put(const SkeletonReadCfg *args);
// 1 where the row `row` is a folder of slots
int skeleton_read_drawn_foldered(const SkeletonReadCfg *args);
// The `slot` of the selection: the picked `slot`, or that of the picked attachment. REDDO2D_NONE for none
unsigned int skeleton_read_drawn_slot_picked(const SkeletonReadCfg *args);
// the row of the picked folder of slots under Draw Order, or the count of the rows for none
unsigned int skeleton_read_drawn_folder_picked(const SkeletonReadCfg *args);
// The options that the pane of Duplicate shows, the bits of REDDO2D_DUPLICATE_*
unsigned int skeleton_read_duplicate_offers(const SkeletonReadCfg *args);
// the copy of the drop that the pane asks for, with the options that are on
R2dSkeletonSkinCopy skeleton_read_merge_copy(const SkeletonReadCfg *args);
// The run `run` put into the text of the view `key` as one step of undo, and its cell given back. The answer is the
// line that the cursor takes, or 0 where the text does not change
unsigned int skeleton_read_run_put(const SkeletonReadCfg *args);
// 1 where the selected rows are the selection, and 0 where a picked row that no Ctrl press put among them is it alone
int skeleton_read_tree_rows_among(const SkeletonReadCfg *args);
// 1 where a folder of the tree is the pick
int skeleton_read_folder_picked(const SkeletonReadCfg *args);
// The nodes of the records of the picked folder into `nodes`, with their count as the answer. A folder can show several
// times, under several bones or parted by the order. It is one folder, and its path finds each record
unsigned int skeleton_read_folder_nodes(const SkeletonReadCfg *args);
// the typed name of the open pane Rename, EMBED_NULL where it is not open
const char *skeleton_read_tree_name_text(const SkeletonReadCfg *args);
// The path of the folder of the row `row`, and the path that a record takes in the gap of a drag
void skeleton_read_folder_path(const SkeletonReadCfg *args);
// the path of the folder that a record takes in the gap of the drag `args`, into `path`
void skeleton_read_folder_gap_read(const SkeletonReadCfg *args);
// 1 where an event has a change that no key holds, and those changes lost
int skeleton_read_event_held(const SkeletonReadCfg *args);
// The changed events put into the take of `put` as keys. 1, or 0 where the take has no room
int skeleton_read_event_put(const SkeletonReadCfg *args);
// the number of the field `field` in the values of an event, REDDO2D_EVENT_VALUES for a field with a text
unsigned int skeleton_read_event_amount(const SkeletonReadCfg *args);
// the text of the field `field` of the read
const char *skeleton_read_event_field_text(const SkeletonReadCfg *args);
// what the Audio pane shows
R2dSkeletonAudioShown skeleton_read_audio_shown(const SkeletonReadCfg *args);
// the time at which the first name of an event on show goes away, 0 for none
unsigned long long skeleton_read_event_deadline(const SkeletonReadCfg *args);
// 1 where a drag of the Favor slider holds, else 0
int skeleton_read_favor_held(const SkeletonReadCfg *args);
// The mode of the Favor slider, R2D_SKELETON_FAVOR_*, and its place, 0 at its middle where it holds no keys
//
unsigned int skeleton_read_favor_mode(const SkeletonReadCfg *args);
// the place of the Favor slider, 0 at its middle where it holds no keys
float skeleton_read_favor_place(const SkeletonReadCfg *args);
// the number that the field `field` shows, REDDO2D_NONE for an end that the loop range does not hold
unsigned int skeleton_read_field_number(const SkeletonReadCfg *args);
// the field `field` for the calls of skeleton_field.h
R2dSkeletonFieldCfg skeleton_read_field_read(const SkeletonReadCfg *args);
// The text of the field `at` of the Export pane. A text that has no room in a field gives EMBED_NULL
const char *skeleton_read_field_export_text(const SkeletonReadCfg *args);
// the typed text of the open field put into the settings of the Export pane
void skeleton_read_field_export_put(const SkeletonReadCfg *args);
// The ends of the loop range into `start_out` and `end_out`, and 1 where it has both and the start is before the end.
// Else 0, with the first frame and the last
int skeleton_read_loop_range(const SkeletonReadCfg *args);
// The mask of the filters of the view `foot` at the foot, the bits of R2D_SKELETON_FILTER_*
//
unsigned int skeleton_read_filter_mask(const SkeletonReadCfg *args);
// the filters of the view `foot` at the foot, with the tool of the main toolbar
R2dSkeletonFilter skeleton_read_filter_read(const SkeletonReadCfg *args);
// the bits of the types that the filters of the tree take out now
unsigned int skeleton_read_tree_filter_bits(const SkeletonReadCfg *args);
// 1 where the filters take out each node that does not match the text of the search
int skeleton_read_tree_search_filters(const SkeletonReadCfg *args);
// The place of the row `row` among the rows on show. A row that is not on show has the place of the next row after it
unsigned int skeleton_read_fold_place(const SkeletonReadCfg *args);
// Each closed row over a match opened, where the filters show the matches alone
void skeleton_read_tree_matches_opened(const SkeletonReadCfg *args);
// the line of the cursor of the view on show, from 1, and 0 where it has none
unsigned long long skeleton_read_cursor_line(const SkeletonReadCfg *args);
// the place among the set dots of the timeline `timeline` of the record `record`, R2D_SKELETON_GRAPH_SHOWN where none
// is
unsigned int skeleton_read_graph_shown_at(const SkeletonReadCfg *args);
// 1 where the row `at` of the Graph keeps a dot of its own
int skeleton_read_graph_row_dotted(const SkeletonReadCfg *args);
// the handle of the tool that is lit, from 1, and 0 for none
unsigned int skeleton_read_handle_lit(const SkeletonReadCfg *args);
// the place `x`, `y` moved onto the line of the handle that the press holds
void skeleton_read_handle_placed(const SkeletonReadCfg *args);
// 1 where the viewport shows the bone `bone`: the tree shows it, and its visibility dot is on
int skeleton_read_bone_viewed(const SkeletonReadCfg *args);
// 1 where the visibility dot of a `slot` is off, or the viewport option hides the images
int skeleton_read_slots_hidden(const SkeletonReadCfg *args);
// The attachments of the hidden slots taken out of `pose`, a pose for the viewport alone. It goes after the world, as a
// hidden path still moves its bones
void skeleton_read_hidden_posed(const SkeletonReadCfg *args);
// 1 in animate mode with an animation on show
int skeleton_read_inherit_animates(const SkeletonReadCfg *args);
// the last key of the bone `bone` up to the frame on show in animate mode, or EMBED_NULL
const R2dSkeletonTimelineKey *skeleton_read_inherit_key(const SkeletonReadCfg *args);
// The code of `inherit` of the bone `bone` at the frame on show, with its change. `setup` is the code of its setup pose
unsigned int skeleton_read_inherit_shown(const SkeletonReadCfg *args);
// the state of the key button of Inherit for the bone `bone`, one of R2D_SKELETON_EDITOR_KEY_*
unsigned int skeleton_read_inherit_state(const SkeletonReadCfg *args);
// 1 where the inherit of a bone has a change that no key holds, and each such change lost
int skeleton_read_inherit_held(const SkeletonReadCfg *args);
// the changes of the inherits put into the bones of `pose`
void skeleton_read_inherit_posed(const SkeletonReadCfg *args);
// The changed Inherit of the bones put into the take of `put` as keys. 1, or 0 where the take has no room
int skeleton_read_inherit_put(const SkeletonReadCfg *args);
// 1 where the selection holds the key whose statement is at `line` from 1, else 0
int skeleton_read_key_selected(const SkeletonReadCfg *args);
// the rows and the keys of the Dopesheet, for the calls of skeleton_sheet_pick.h on the key or the row `at`
R2dSkeletonSheetPickCfg skeleton_read_keys_pick_read(const SkeletonReadCfg *args);
// The nodes of the row `row` into `nodes`, with their count: its own, or those of the constraints of a folder
unsigned int skeleton_read_link_row_nodes(const SkeletonReadCfg *args);
// Mesh of the picked attachment, one of R2D_SKELETON_MESH_*
unsigned int skeleton_read_mesh_offered(const SkeletonReadCfg *args);
// The size of the image of `attachment` from the last bake of the file into `size_out`, 0 by 0 where the store has none
//
void skeleton_read_mesh_image_read(const SkeletonReadCfg *args);
// 1 where the selection has more than one attachment, in setup mode. The words of a mesh then work on each of them of
// the kind of the picked one
int skeleton_read_mesh_several(const SkeletonReadCfg *args);
// 1 where Trace works on several meshes of the selection, with no Edit Mesh
int skeleton_read_mesh_tracing(const SkeletonReadCfg *args);
// 1 while Edit Mesh is on for the picked mesh
unsigned int skeleton_read_mesh_editing(const SkeletonReadCfg *args);
// 1 where the viewport shows the whole image with no deformation: Deformed is off, or New is on
//
int skeleton_read_mesh_flat(const SkeletonReadCfg *args);
// 1 while Edit Mesh shows a frame of its own: the whole image, or Dim or Isolate
int skeleton_read_mesh_viewed(const SkeletonReadCfg *args);
// the place `image` on the image in the frame into `place_out`, while the viewport shows the whole image
//
void skeleton_read_mesh_placed(const SkeletonReadCfg *args);
// The place `x`, `y` of the frame on the image of `mesh` into `image_out`. The answer is the count of units of the
// image in a unit of the frame there, or 0 for a mesh with no area
float skeleton_read_mesh_image_at(const SkeletonReadCfg *args);
// The attachment of `skeleton` at the line `line` of its statement taken as a mesh into `mesh_out`, from the pose
// `pose`. The place of the attachment, or REDDO2D_NONE where it is no mesh
unsigned int skeleton_read_mesh_text_taken(const SkeletonReadCfg *args);
// the slots of `pose` as Dim and Isolate of Edit Mesh show them
void skeleton_read_mesh_posed(const SkeletonReadCfg *args);
// 1 where the selected attachment of the viewport is a mesh
int skeleton_read_mesh_shaped(const SkeletonReadCfg *args);
// the bit of the vertex `vertex` in the selection
int skeleton_read_mesh_picked(const SkeletonReadCfg *args);
// Whether a drag of Edit Mesh holds, and its move to `x`, `y`. 1 where the text or the view changed. The release writes
// the edge that the drag made
int skeleton_read_mesh_held(const SkeletonReadCfg *args);
// the viewport options that are on, each at its bit
unsigned int skeleton_read_options(const SkeletonReadCfg *args);
// 1 where the viewport option `column` of the kind `kind` is on
int skeleton_read_option_on(const SkeletonReadCfg *args);
// 1 where a drag moved the origin of the selection on show
int skeleton_read_origin_kept(const SkeletonReadCfg *args);
// The places of the vertices of the selection on show, with their count into `count`. EMBED_NULL where the viewport
// shows no attachment as the selection
const float *skeleton_read_origin_vertices(const SkeletonReadCfg *args);
// the origin that a drag of the crosshair gave the selection, or EMBED_NULL for the centroid
const float *skeleton_read_origin_given(const SkeletonReadCfg *args);
// 1 where the pointer is on the crosshair or a press holds it
int skeleton_read_origin_circled(const SkeletonReadCfg *args);
// The radius in the world for the share `share` of a slider: that share of half the greater side of the skeleton
float skeleton_read_soft_radius(const SkeletonReadCfg *args);
// the share of a slider that gives the radius `radius` in the world
float skeleton_read_soft_share(const SkeletonReadCfg *args);
// the soft selection for a change of the vertices of the attachment that the `slot` `slot` shows
Reddo2dEditSoft skeleton_read_soft(const SkeletonReadCfg *args);
// the vertex of the selection nearest to the place `x`, `y` inside `grip`, REDDO2D_NONE for none, and its place into
// `place`
unsigned int skeleton_read_origin_vertex(const SkeletonReadCfg *args);
// 1 while a press holds the crosshair
int skeleton_read_origin_held(const SkeletonReadCfg *args);
// 1 where the last press picked an attachment, and the cursor is still on its statement
int skeleton_read_attachment_held(const SkeletonReadCfg *args);
// 1 where Set Parent shows: a skin is active, and the pick of the tree is an attachment
int skeleton_read_parent_shown(const SkeletonReadCfg *args);
// 1 where Set Parent takes the picked attachment with no active skin, in setup mode
int skeleton_read_attachment_parents(const SkeletonReadCfg *args);
// 1 while Set Parent takes the next press in the tree
int skeleton_read_parenting(const SkeletonReadCfg *args);
// 1 where Set Parent takes the selected image files
int skeleton_read_image_parents(const SkeletonReadCfg *args);
// 1 while Set Parent takes the next press for the selected image files
int skeleton_read_image_parenting(const SkeletonReadCfg *args);
// the kind of the files of the row `row`, REDDO2D_MEDIA_KINDS for a row of another thing
unsigned int skeleton_read_files_row_kind(const SkeletonReadCfg *args);
// 1 where the row `row` is a skin placeholder, or an attachment under one
int skeleton_read_files_row_skinned(const SkeletonReadCfg *args);
// the vertices that the text takes at least: those of two knots, or three of a polygon
unsigned int skeleton_read_new_least(const SkeletonReadCfg *args);
// 1 while a press of New holds the handles of its knot
int skeleton_read_paths_new_held(const SkeletonReadCfg *args);
// the line of the cursor of the text from 0, or REDDO2D_NONE where the view has no cursor
unsigned long long skeleton_read_picks_cursor(const SkeletonReadCfg *args);
// 1 where the selection of the bones holds. The bones of the text keep their count, and the cursor stays where the
// last change of the selection left it
int skeleton_read_picks_held(const SkeletonReadCfg *args);
// 1 where the selection has the attachment of the `slot` `slot`, else 0
int skeleton_read_slot_picked(const SkeletonReadCfg *args);
// 1 where the selection has more than one thing, and an attachment is among them
int skeleton_read_picks_several(const SkeletonReadCfg *args);
// the `slot` of the first selected attachment, or REDDO2D_NONE
unsigned int skeleton_read_slot_first(const SkeletonReadCfg *args);
// the first selected bone in the order of the text, or REDDO2D_NONE
unsigned int skeleton_read_bone_first(const SkeletonReadCfg *args);
// 1 where the selection keeps a row by its identity
int skeleton_read_rows_taken(const SkeletonReadCfg *args);
// 1 where the row `row` is that of a constraint with a bit in the picks
int skeleton_read_row_constrains(const SkeletonReadCfg *args);
// the pane of Find and replace as the view shows it
R2dSkeletonReplaceShown skeleton_read_replace_shown(const SkeletonReadCfg *args);
// the text of the field Find or Replace of the open pane, EMBED_NULL where it is not open
const char *skeleton_read_replace_text(const SkeletonReadCfg *args);
// The image preview of the tree, as in Spine. A rest of the pointer on a `slot`, a region or a mesh opens the pose bake
// of the text. The viewport then shows the attachment of the row in its `slot`, and the pose bake draws its image
// alone (bake_picture.c)
int skeleton_read_picture_viewed(const SkeletonReadCfg *args);
// the frame of the image preview, with no width where none shows
R2dSheetFrame skeleton_read_picture_frame(const SkeletonReadCfg *args);
// the time of the end of the rest that shows the image preview, 0 for none
unsigned long long skeleton_read_picture_deadline(const SkeletonReadCfg *args);
// the attachment of the image preview put into its `slot` in `pose`
void skeleton_read_picture_posed(const SkeletonReadCfg *args);
// the node of the row `row` where a `slot` or an attachment stands there, else REDDO2D_NONE
unsigned int skeleton_read_picture_row_node(const SkeletonReadCfg *args);
// 1 where the last open field is Find or Replace of the pane
int skeleton_read_replace_fielded(const SkeletonReadCfg *args);
// 1 while a box is on that went as far as its grip
int skeleton_read_box_shown(const SkeletonReadCfg *args);
// The time of the frame on show in milliseconds at the speed of Playback, 1 at least
unsigned long long skeleton_read_play_duration(const SkeletonReadCfg *args);
// 1 while the play shows poses between the frames
int skeleton_read_playback_between(const SkeletonReadCfg *args);
// the parts of a frame that the place on show is past its frame, 0 while the animation plays
unsigned int skeleton_read_part(const SkeletonReadCfg *args);
// the place on show in parts of a frame (dopesheet.h)
unsigned int skeleton_read_place(const SkeletonReadCfg *args);
// the place on show as a count of frames
float skeleton_read_frames(const SkeletonReadCfg *args);
// 1 where the bake of the servers has no pose for the place on show: between two frames, and past the end
int skeleton_read_position_poses(const SkeletonReadCfg *args);
// 1 where the viewport takes a pose of the text for the place on show or for a check of Playback
int skeleton_read_playback_posing(const SkeletonReadCfg *args);
// the frame on show, with the part of a frame that a play is past it
float skeleton_read_moment(const SkeletonReadCfg *args);
// Playback as the view shows it
R2dSkeletonPlaybackShown skeleton_read_playback_shown(const SkeletonReadCfg *args);
// a bit for each constraint with a spring that failed
unsigned long long skeleton_read_physics_failed(const SkeletonReadCfg *args);
// The bits of the timelines that key the values `changed` of the bone `bone`. A tool with Separate on keys X alone, Y
// alone, or each of them, and another tool keys both as one
unsigned int skeleton_read_pose_timelines(const SkeletonReadCfg *args);
// The outlines of the pose `pose` of `skeleton` into `outlines`, which has room for REDDO2D_SLOTS records. Their
// vertices go into `places`, which has room for R2D_SKELETON_OUTLINE_VERTICES vertices. The scale is 1, as in the bake
// of the servers. The answer is the count of the outlines, 0 where their vertices pass that room
unsigned int skeleton_read_pose_outlined(const SkeletonReadCfg *args);
// what the pose bakes do with an image that no art has, by the setting `Missing images`
unsigned int skeleton_read_missing(const SkeletonReadCfg *args);
// 1 where the pose bakes draw no back of an image, by the setting `Backface culling`
unsigned int skeleton_read_culled(const SkeletonReadCfg *args);
// 1 where the edges can show. Edit Mesh and the image preview have pictures of their own in the pose bake
int skeleton_read_highlight_wanted(const SkeletonReadCfg *args);
// 1 while the edges of Highlight attachments need the pose bake to stay open
int skeleton_read_highlight_posing(const SkeletonReadCfg *args);
// the `slot` of the selection, REDDO2D_NONE for none
unsigned int skeleton_read_highlight_lead(const SkeletonReadCfg *args);
// the layer of the edges of Highlight attachments, as a frame on its own page
R2dSheetFrame skeleton_read_highlight_shown(const SkeletonReadCfg *args);
// 1 where the check `check` of the section `section` is on
int skeleton_read_ghosts_checked(const SkeletonReadCfg *args);
// 1 where a check is on and an animation shows
int skeleton_read_ghosts_wanted(const SkeletonReadCfg *args);
// 1 where the ghosts show some bones alone
int skeleton_read_ghosts_boned(const SkeletonReadCfg *args);
// 1 where the viewport shows the sharp frame: a frame is on show, and Pixel grid is off
int skeleton_read_sharp_wanted(const SkeletonReadCfg *args);
// 1 while the ghosts need the pose bake to stay open
int skeleton_read_ghosts_posing(const SkeletonReadCfg *args);
// 1 where the frame `frame` needs the pose bake, as the bake of the servers does not have its pose
int skeleton_read_ghosts_poses(const SkeletonReadCfg *args);
// the outlines of the frame `frame` of the bake into `shape`. 1 where the bake has them
int skeleton_read_ghosts_outlined(const SkeletonReadCfg *args);
// the outlines of `shape`, as the logic of the ghosts reads them
R2dSkeletonGhostShape skeleton_read_ghosts_shape_read(const SkeletonReadCfg *args);
// The frame of the ghost `ghost` in the bake. A ghost of the pose bake can cover the whole frame
void skeleton_read_ghosts_framed(const SkeletonReadCfg *args);
// `Ghosting` as the view shows it
R2dSkeletonGhostsShown skeleton_read_ghosts_shown(const SkeletonReadCfg *args);
// the color `at` of `Ghosting`, 0 for no such color
unsigned int skeleton_read_ghosts_color(const SkeletonReadCfg *args);
// Metrics as the view shows it
R2dSkeletonMetricsShown skeleton_read_metrics_shown(const SkeletonReadCfg *args);
// 1 where Show all skin attachments shows the attachments of the skin `at`. With Only pinned skins on, that is a
// pinned skin alone
int skeleton_read_skin_listed(const SkeletonReadCfg *args);
// 1 where the problem `at` of the list is one now. The slider Influence limit takes some of them out
int skeleton_read_problem_on(const SkeletonReadCfg *args);
// the problems as the view shows them
R2dSkeletonProblemsShown skeleton_read_problems_shown(const SkeletonReadCfg *args);
// The row of the tree of the problem `at`, REDDO2D_NONE where the tree does not have it. An attachment of a skin that
// is not active has no row
unsigned int skeleton_read_problem_row(const SkeletonReadCfg *args);
// the row of the skin that shows the attachment of the problem `at`, REDDO2D_NONE where the tree has the attachment now
unsigned int skeleton_read_problem_skin(const SkeletonReadCfg *args);
// The Export pane as the view shows it (skeleton_exporter.c). The preview of the pane goes after the text and the
// settings on show
R2dSkeletonExporterShown skeleton_read_exporter_shown(const SkeletonReadCfg *args);
// The place of the bone whose statement holds the cursor of the view on show, REDDO2D_NONE where none does or the
// mode is Setup
unsigned int skeleton_read_pose_lit_bone(const SkeletonReadCfg *args);
// 1 while a press holds a position handle
int skeleton_read_position_held(const SkeletonReadCfg *args);
// the animation that the track `track` plays last, REDDO2D_NONE where it is empty or mixes out
unsigned int skeleton_read_preview_animation(const SkeletonReadCfg *args);
// the time of the next step of the open Preview, 0 where it is not open
unsigned long long skeleton_read_preview_deadline(const SkeletonReadCfg *args);
// 1 while a press holds a drag of a region
int skeleton_read_region_held(const SkeletonReadCfg *args);
// The place of a region in `values` rounded to a whole or a half pixel. It acts while Pixels is on and `changed` has a
// bit of the place
void skeleton_read_region_snapped(const SkeletonReadCfg *args);
// The `slot` whose region or mesh shows its image at `x`, `y`, the last in the draw order first. REDDO2D_NONE for none
unsigned int skeleton_read_image_found(const SkeletonReadCfg *args);
// 1 where the image of the mesh `attachment` is larger than the size of its statement, with its size in `size_out`
int skeleton_read_resize_larger(const SkeletonReadCfg *args);
// The name of the mesh that the pane of the image resize asks for, EMBED_NULL while it does not show
//
const char *skeleton_read_resize_shown(const SkeletonReadCfg *args);
// the view on show at the foot, R2D_SKELETON_EDITOR_DOPESHEET or R2D_SKELETON_EDITOR_GRAPH
unsigned int skeleton_read_foot(const SkeletonReadCfg *args);
// the rows of the view at the foot with their keys
R2dSkeletonFootRowCfg skeleton_read_foot_rows(const SkeletonReadCfg *args);
// the slots of the selection `select` put at their new numbers `places`
void skeleton_read_selects_moved(const SkeletonReadCfg *args);
// the row of the tree with the identity of `select`, or REDDO2D_NONE
unsigned int skeleton_read_selects_row(const SkeletonReadCfg *args);
// 1 where the two selections are the same. A record has no padding, and each byte of it counts
int skeleton_read_selects_same(const SkeletonReadCfg *args);
// a bit for each tool whose keys hold X and Y apart for the bone `bone`
unsigned int skeleton_read_separate_tools(const SkeletonReadCfg *args);
// 1 where the color keys of the `slot` `slot` hold the color and the alpha apart
int skeleton_read_separate_faded(const SkeletonReadCfg *args);
// for each `slot`, not 0 where its keys hold its color and its alpha apart
const unsigned int *skeleton_read_separate_slots(const SkeletonReadCfg *args);
// 1 where the properties of the sequence are those of animate mode
int skeleton_read_sequence_animates(const SkeletonReadCfg *args);
// 1 where a sequence has a change that no key holds
int skeleton_read_sequence_held(const SkeletonReadCfg *args);
// the changes of the sequences that no key holds put on `pose`
void skeleton_read_sequence_posed(const SkeletonReadCfg *args);
// The changed sequences put into the take of `put` as keys. 1, or 0 where the take has no room
int skeleton_read_sequence_put(const SkeletonReadCfg *args);
// 1 where the row `row` takes no change now. The check and the range belong to setup mode
int skeleton_read_sequence_locked(const SkeletonReadCfg *args);
// the rows of the sequence of the selected attachment into `shown_out`
void skeleton_read_sequence_shown(const SkeletonReadCfg *args);
// the text of the number field in the row `at` of the sequence, EMBED_NULL for a row that takes no text now
const char *skeleton_read_sequence_text(const SkeletonReadCfg *args);
// the number of the row `row` on show, FPS or Frame
double skeleton_read_sequence_number_held(const SkeletonReadCfg *args);
// the place in the animations of `skeleton` of the active animation, REDDO2D_NONE where the text has none of its name
//
unsigned int skeleton_read_animation_found(const SkeletonReadCfg *args);
// 1 where the sorted marks of the keys hold `mark`, else 0
int skeleton_read_mark_held(const SkeletonReadCfg *args);
// the place of the record of the whole name `name` in `skeleton`, REDDO2D_NONE for an empty name or a lost record
//
unsigned int skeleton_read_sheet_record_found(const SkeletonReadCfg *args);
// the view of the Dopesheet, with the frames of its animation, for a call of skeleton_sheet_view.h
R2dSkeletonSheetViewCfg skeleton_read_sheet_view_read(const SkeletonReadCfg *args);
// The column at the left edge of the Dopesheet and the count of columns across it, each kept inside the frames of the
// animation
void skeleton_read_sheet_viewed(const SkeletonReadCfg *args);
// the timeline as the view shows it
R2dSkeletonTimelineShown skeleton_read_timeline_shown(const SkeletonReadCfg *args);
// 1 where the view setting `at` of the Dopesheet is on, R2D_SKELETON_SETTING_*. The editor keeps the settings that
// differ from their first state
int skeleton_read_setting_on(const SkeletonReadCfg *args);
// The skin that a pose of `skeleton` takes: the active skin, or REDDO2D_NONE where none is active or the skeleton has
// no such skin
unsigned int skeleton_read_skin_of(const SkeletonReadCfg *args);
// 1 where the picked bone or constraint is the selection, with the cursor on the line of its row
//
int skeleton_read_link_held(const SkeletonReadCfg *args);
// the row of the tree that the pick lights, REDDO2D_NONE for none
unsigned int skeleton_read_picked_row(const SkeletonReadCfg *args);
// 1 where a skin is active, else 0
int skeleton_read_skinned(const SkeletonReadCfg *args);
// 1 where the row `row` is the active animation
int skeleton_read_animation_shown(const SkeletonReadCfg *args);
// the lists of the Animations view and of the Skins view as the view shows them
R2dSkeletonListsShown skeleton_read_lists_shown(const SkeletonReadCfg *args);
// 1 where the color of a `slot` has a change that no key holds, and each such change lost
int skeleton_read_slot_held(const SkeletonReadCfg *args);
// the changes of the colors put into the slots of `pose`
void skeleton_read_slot_posed(const SkeletonReadCfg *args);
// The changed colors of the slots put into the take of `put` as keys. 1, or 0 where the take has no room
int skeleton_read_slot_put(const SkeletonReadCfg *args);
// 1 where the frame on show has a key of the timeline `timeline` of the `slot` `slot`
int skeleton_read_slot_marked(const SkeletonReadCfg *args);
// the state of the key button of the part `part` of the color of the `slot` `slot`, one of R2D_SKELETON_EDITOR_KEY_*
unsigned int skeleton_read_slot_state(const SkeletonReadCfg *args);
// 1 where the `slot` `slot` has a bit in `picks`
int skeleton_read_slot_among(const SkeletonReadCfg *args);
// 1 where Sync of the Dopesheet is on
int skeleton_read_synced(const SkeletonReadCfg *args);
// 1 while Sync is on and the Graph follows the keys of the Dopesheet
int skeleton_read_sync_sheeted(const SkeletonReadCfg *args);
// the press on the selection of `skeleton` in the pose `pose`, for each bone and each attachment of it
R2dSkeletonPickedPress skeleton_read_transforms_press(const SkeletonReadCfg *args);
// 1 while the paste asks for World or Local
int skeleton_read_transforms_asking(const SkeletonReadCfg *args);
// 1 where the bone `bone` is active and so shows in the viewport, the Dopesheet and the Graph. The read of the tree
// finds the active bones
int skeleton_read_bone_shown(const SkeletonReadCfg *args);
// the axes of the number of the field `at` that a change works on
unsigned int skeleton_read_values_axes(const SkeletonReadCfg *args);
// The matrices of the selection that the number fields show, EMBED_NULL for none. `attached` takes 0 for a bone, and
// one of R2D_SKELETON_HANDLE_* for an attachment
const Reddo2dEditDrag *skeleton_read_values_drag(const SkeletonReadCfg *args);
// 1 where the toolbar shows the field `at`. An attachment has no shear
int skeleton_read_values_showing(const SkeletonReadCfg *args);
// the text of each number field in the picked axes into `texts`, EMBED_NULL for each where no bone is the selection
void skeleton_read_values_shown(const SkeletonReadCfg *args);
// the text of the number that a change of the field `at` works on, EMBED_NULL where the toolbar does not show the field
const char *skeleton_read_value_text(const SkeletonReadCfg *args);
// the attachment of a path, a `boundingbox`, a clip, a mesh, a linked mesh or a region
int skeleton_read_vertices_typed(const SkeletonReadCfg *args);
// The attachment that the selected `slot` shows in `pose`, REDDO2D_NONE for none or for no selection
unsigned int skeleton_read_vertices_shown(const SkeletonReadCfg *args);
// 1 while a press holds a drag of vertices
int skeleton_read_vertices_held(const SkeletonReadCfg *args);
// The shares of the drag of the vertices that goes on, and 1 while a stroke or a slider of the Weights tool goes on
//
const float *skeleton_read_vertices_shares(const SkeletonReadCfg *args);
// the attachment `name` of the `slot` `slot` in the active skin, or else in the skin `default`. REDDO2D_NONE for none
unsigned int skeleton_read_visible_found(const SkeletonReadCfg *args);
// the last key of the `slot` `slot` up to the frame on show in animate mode, or EMBED_NULL
const R2dSkeletonTimelineKey *skeleton_read_visible_key(const SkeletonReadCfg *args);
// the attachment that the `slot` `slot` shows at the frame on show, with its change
unsigned int skeleton_read_visible_shown(const SkeletonReadCfg *args);
// 1 where the attachment of a `slot` has a change that no key holds, and each such change lost
//
int skeleton_read_visible_held(const SkeletonReadCfg *args);
// the changes of the attachments put into the slots of `pose`
void skeleton_read_visible_posed(const SkeletonReadCfg *args);
// The keys of the attachments that wait for the put into the take `take`, and 1 into `any` where there is one. 1, or 0
// where the take has no room
int skeleton_read_visible_put(const SkeletonReadCfg *args);
// the folder of the file of the editor, or `.`, put into the PATH_MAX_LEN bytes at `folder`
void skeleton_read_folder(const SkeletonReadCfg *args);
// The selected vertices for the engine, EMBED_NULL where none is, and it then takes each vertex
const unsigned long long *skeleton_read_weights_vertices(const SkeletonReadCfg *args);
// the selected vertices of the other attachment `other` while the Weights tool works, EMBED_NULL where none is
const unsigned long long *skeleton_read_weights_other_vertices(const SkeletonReadCfg *args);
// 1 where an attachment of the selection has a selected vertex. A change then works on the selected vertices alone
int skeleton_read_weights_vertexed(const SkeletonReadCfg *args);
// 1 where a change passes the other attachment `other`, and the lead for REDDO2D_NONE. It has no selected vertex then,
// and another attachment has one
int skeleton_read_weights_waits(const SkeletonReadCfg *args);
// the bits of the bones of the other attachment `other` that are in the selection of the list
unsigned long long skeleton_read_weights_other_picks(const SkeletonReadCfg *args);
// the bits of the slots of the selection into `slots`, each 0 where the selection is empty
void skeleton_read_weights_slots_read(const SkeletonReadCfg *args);
// 1 while the Weights tool works on the weights of the selection, and the change of the tool from `from` to `to`
//
int skeleton_read_weighing(const SkeletonReadCfg *args);
// the radius of the brush in the world
float skeleton_read_weights_radius(const SkeletonReadCfg *args);
// 1 while a stroke or a slider of the Weights tool goes on
int skeleton_read_weights_stroking(const SkeletonReadCfg *args);
// The vertices of the table put at their places in the frame on show, where the brush finds them
void skeleton_read_weights_places_put(const SkeletonReadCfg *args);
// the brush that works now: with Alt it is Remove for Add, and Add for Remove
unsigned int skeleton_read_weights_brush(const SkeletonReadCfg *args);
// 1 where the slider `at` gives a count of bones
int skeleton_read_weights_counts(const SkeletonReadCfg *args);
// the number that the slider `at` of the pane `pane` shows
float skeleton_read_slider_number(const SkeletonReadCfg *args);
// the count of the bones of the list: those that each attachment of the selection has
unsigned int skeleton_read_weights_listed(const SkeletonReadCfg *args);
// a bit for each bone that Bind holds, EMBED_NULL while Bind takes no bones
const unsigned long long *skeleton_read_weights_bound(const SkeletonReadCfg *args);

#endif
