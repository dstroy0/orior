// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// skeleton_state.h: the records of the state machine of skeleton_editor.c. The records stay in that file.
// Another file reads them through the const pointers of SkeletonState
#ifndef R2D_SKELETON_STATE_H
#define R2D_SKELETON_STATE_H
#include "../../../includes/base/arith/arith.h"
#include "../../../includes/base/system_calls/command_line_base.h"
#include "../../../includes/base/system_calls/command_line_base_calls.h"
#include "../../../includes/codecs/blake3/blake3.h"
#include "../../../includes/platform/platform.h"
#include "../../../includes/reddo/reddo2d/art.h"
#include "../../../includes/reddo/reddo2d/box_select.h"
#include "../../../includes/reddo/reddo2d/dopesheet_row.h"
#include "../../../includes/reddo/reddo2d/draw_order.h"
#include "../../../includes/reddo/reddo2d/edit.h"
#include "../../../includes/reddo/reddo2d/edit_mesh.h"
#include "../../../includes/reddo/reddo2d/edit_mesh_place.h"
#include "../../../includes/reddo/reddo2d/edit_tree.h"
#include "../../../includes/reddo/reddo2d/edit_weights.h"
#include "../../../includes/reddo/reddo2d/edit_weights_tool.h"
#include "../../../includes/reddo/reddo2d/graph.h"
#include "../../../includes/reddo/reddo2d/mesh_source.h"
#include "../../../includes/reddo/reddo2d/skeleton.h"
#include "../../../includes/reddo/reddo2d/skeleton_line.h"
#include "../../../includes/reddo/reddo2d/statement.h"
#include "../../../includes/reddo/reddo2d/tree_folder.h"
#include "../../../includes/reddo/reddo2d/warning.h"
#include "../../../includes/text/text.h"
#include "../console.h"
#include "../r2d_text.h"
#include "cellularum_laboro/cellularum_laboro.h"
#include "clz/clz.h"
#include "memoria_operor/memoria_operor.h"
#include "skeleton_attachment_change.h"
#include "skeleton_audio.h"
#include "skeleton_bits.h"
#include "skeleton_bone_change.h"
#include "skeleton_change.h"
#include "skeleton_clipboard.h"
#include "skeleton_constraint_picks.h"
#include "skeleton_curve_drag.h"
#include "skeleton_deform.h"
#include "skeleton_drawn_row.h"
#include "skeleton_editor.h"
#include "skeleton_editor_bone.h"
#include "skeleton_editor_keys.h"
#include "skeleton_editor_mesh.h"
#include "skeleton_editor_pane.h"
#include "skeleton_editor_tree.h"
#include "skeleton_field.h"
#include "skeleton_folder.h"
#include "skeleton_foot_row.h"
#include "skeleton_frame_outline.h"
#include "skeleton_glide.h"
#include "skeleton_graph_row.h"
#include "skeleton_graph_store.h"
#include "skeleton_highlight.h"
#include "skeleton_jobs.h"
#include "skeleton_key_mark.h"
#include "skeleton_key_type.h"
#include "skeleton_media.h"
#include "skeleton_physics.h"
#include "skeleton_picked_drag.h"
#include "skeleton_pins.h"
#include "skeleton_play.h"
#include "skeleton_plot.h"
#include "skeleton_press.h"
#include "skeleton_preview_name.h"
#include "skeleton_reach.h"
#include "skeleton_row_set.h"
#include "skeleton_separate.h"
#include "skeleton_sequence.h"
#include "skeleton_sheet_pick.h"
#include "skeleton_sheet_view.h"
#include "skeleton_size.h"
#include "skeleton_skin_copy.h"
#include "skeleton_skin_link.h"
#include "skeleton_slot_color.h"
#include "skeleton_slot_order.h"
#include "skeleton_sorted.h"
#include "skeleton_split.h"
#include "skeleton_text.h"
#include "skeleton_timeline_key.h"
#include "skeleton_transform_copy.h"
#include "skeleton_tree_find.h"
#include "skeleton_tree_fold.h"
#include "skeleton_tree_search.h"
#include "skeleton_vertex_number.h"
#include "skeleton_vertex_text.h"

// What the viewport shows: the frame of the store, its bones and its outlines with their places. Then come the pose
// bake of the changes, with the puts that it read, and the frame that it drew. Last come whether a frame shows, and
// whether it is that one. A count grows with each pose on show
typedef struct
{
    R2dSheetFrame frame;
    Reddo2dBakeBone bones[REDDO2D_BONES];
    Reddo2dBakeOutline outlines[REDDO2D_SLOTS];
    unsigned int outline_count;
    float outline_places[2u * R2D_SKELETON_OUTLINE_VERTICES];
    unsigned long long posed_puts;
    // a count that grows with each read or pose of the frame on show
    unsigned long long pose_serial;
    Reddo2dSheet pose_sheet;
    R2dSheetFrame posed_frame;
    // whether a frame is on show. A frame with no image has no width, and its bones and its outlines still show
    int framed;
    int posed;
} SkeletonViewport;

// The main toolbar: the tool, the tool before Create, and the axes. Then come Auto Key, Pixels and the options of
// Compensation
typedef struct
{
    unsigned int tool;
    unsigned int tool_last;
    unsigned int axes;
    int auto_key;
    // whether Pixels is on, 1 or 0
    int pixels;
    // the options of Compensation that are on, REDDO2D_COMPENSATE_* of edit.h
    unsigned int compensate;
} SkeletonTools;

// The tree: its rows with their shapes, their places and those on show, its filters and its search. Then come the
// opened skins, and the bones and the constraints that the skins on show have
typedef struct
{
    // The rows of the tree and their count, in a cell of the persistent tier. The draw reads the rows between two
    // reads of the text, and a cell of the movable tier gives it no fixed place. The cell has room for `tree_room`
    // rows, and a larger count takes a new cell. The same cell holds the attachment of each row that is a path, else
    // REDDO2D_NONE. Then comes the place of the record of each row in the table of its kind. Last in it come the places
    // of the rows on show, `seen` of them
    R2dSkeletonTreeRow *tree;
    unsigned int rows;
    unsigned int tree_room;
    unsigned int *tree_shapes;
    unsigned int *tree_places;
    unsigned int *tree_seen;
    // the bits of the types that the filters of the tree take out, whether they are on, and whether their menu is open
    unsigned int tree_filter_out;
    int tree_filtering;
    int tree_filter_open;
    // the text of the search of the tree, its length, whether it does not read, and whether it filters
    char search_text[R2D_SKELETON_FIELD_LONG];
    unsigned long long search_length;
    int search_wrong;
    int search_filters;
    unsigned int seen;
    // the skins that a press on a skin icon opened, a bit for each place
    unsigned long long skins_opened;
    // Only pinned skins at the last read of the rows, 0 or 1
    unsigned int pinned_alone;
    unsigned long long bones_shown[REDDO2D_POSE_BONE_WORDS];
    unsigned long long bones_viewed[REDDO2D_POSE_BONE_WORDS];
    unsigned long long constraints_shown[REDDO2D_POSE_CONSTRAINT_WORDS];
    int bones_skinned;
    unsigned int skin_plain;
} SkeletonTree;

// What the last press in the tree picked, with its row and its name for each kind. The panes that open on a pick
// follow, and whether Set Parent is on
typedef struct
{
    unsigned int group_picked;
    unsigned int group_row;
    unsigned int slot_picked;
    unsigned int slot_row;
    int slot_drawn;
    // the event that the last press picked with its name and its row, REDDO2D_NONE for none
    unsigned int event_picked;
    char event_name[REDDO2D_CHAIN_BYTES];
    unsigned int event_row;
    // the row of the file that the last press picked under Images or Audio, REDDO2D_NONE for none
    unsigned int file_row;
    // the row of the folder that the last press picked, REDDO2D_NONE for none
    unsigned int folder_row;
    // the constraint that the last press picked with its name, REDDO2D_NONE for none
    unsigned int constraint_picked;
    char constraint_name[REDDO2D_CHAIN_BYTES];
    // The name of the skin that the last press in the tree picked, empty for none, and its row. Then come whether the
    // pane of Duplicate is open, the options that the skin has a use for, and the options that are on
    char skin_picked[REDDO2D_CHAIN_BYTES];
    unsigned int skin_row;
    int duplicate_open;
    unsigned int duplicate_offers;
    unsigned int duplicate_options;
    // A drop on a skin, while the pane asks for its options. First come the skin that gives the copies, and the
    // skin that takes them, empty for a duplicate. Then come the `slot` of a dropped placeholder, REDDO2D_NONE for a
    // skin, and its name
    char merge_from[REDDO2D_CHAIN_BYTES];
    char merge_into[REDDO2D_CHAIN_BYTES];
    unsigned int merge_slot;
    char merge_name[REDDO2D_CHAIN_BYTES];
    // the line of the statement of the mesh whose image is larger now, 0 for none, the size of the image, and its name
    unsigned int resize_line;
    float resize_size[2];
    char resize_name[REDDO2D_CHAIN_BYTES];
    // The bone or the constraint that the last press in the tree picked. First come its kind and place, REDDO2D_NONE
    // for none. Its row follows, and whether the row stands under a skin. Then comes whether Add to Skin is on. Last
    // comes whether a press on its skin icon picked it under each of its skins, and the skin of its row, REDDO2D_NONE
    // for none
    unsigned int link_kind;
    unsigned int link_place;
    unsigned int link_row;
    int link_under;
    int skin_adding;
    int link_every;
    unsigned int link_skin;
    // the row of the attachment that the last press in the tree picked, REDDO2D_NONE for none, and whether Set Parent
    // is on
    unsigned int attachment_row;
    int parenting;
    // 1 where no node of the tree is the selection, while the cursor stands on the statement of the active animation
    int deselected;
} SkeletonPicked;

// The active animation, the frame on show from its first frame, the way of the play and the loop. The time of the next
// frame and the ends of the loop range follow
typedef struct
{
    R2dSheetSpan span;
    // the name of a new animation that waits for its frames, empty for none
    char animation_new[REDDO2D_CHAIN_BYTES];
    unsigned int at;
    int playing;
    int loop;
    unsigned long long due_ms;
    unsigned int loop_ends[2];
} SkeletonPlay;

// The Dopesheet: its rows, its keys, the expanded records and the serial of the text that they come from. The marks and
// the names of the keys follow, then its boxes, its settings and the columns on show
typedef struct
{
    R2dSkeletonSheetRow sheet[R2D_SKELETON_EDITOR_SHEET_ROWS];
    unsigned int sheet_rows;
    R2dSkeletonSheetKey keys[R2D_SKELETON_EDITOR_SHEET_KEYS];
    unsigned int key_count;
    char expanded[R2D_SKELETON_EDITOR_EXPANDED][REDDO2D_CHAIN_BYTES];
    unsigned int expansions;
    unsigned int sheet_first;
    unsigned long long serial;
    int boxing;
    float box[4];
    float box_ends[2];
    unsigned long long box_moved_ms;
    int box_moved;
    float sheet_boxes[R2D_SKELETON_SHEET_BOXES][4];
    unsigned int sheet_box_count;
    unsigned long long marks[R2D_SKELETON_EDITOR_SHEET_KEYS];
    unsigned int mark_count;
    R2dSkeletonKeyName names[R2D_SKELETON_EDITOR_SHEET_KEYS];
    unsigned int name_count;
    char sheet_selected[REDDO2D_CHAIN_BYTES];
    int sheet_shift;
    int sheet_offset;
    int sheet_adjust;
    float sheet_view[2];
    int sheet_hold;
    float sheet_held[2];
    float sheet_pressed[2];
    unsigned int sheet_first_held;
    int sheet_current;
    unsigned int sheet_turned;
} SkeletonSheet;

// The selected keys: the sorted lines of their statements, and those at the start of a box. Last is the row of the last
// press
typedef struct
{
    unsigned int selection[R2D_SKELETON_EDITOR_SHEET_KEYS];
    unsigned int selections;
    unsigned int base[R2D_SKELETON_EDITOR_SHEET_KEYS];
    unsigned int bases;
    unsigned int anchor;
} SkeletonKeyPicks;

// The changes of the bones that no key holds. First come the local values and the bits of those that changed. Then come
// their count and the place of their frame. A count grows as they change
typedef struct
{
    Reddo2dPoseValues changes[REDDO2D_BONES];
    unsigned int changed[REDDO2D_BONES];
    unsigned int change_count;
    unsigned int change_at;
    // a count that grows as the changes of the bones do
    unsigned long long change_serial;
} SkeletonChanges;

// The Graph and the view at the foot: the rows, the keys and the points, the locks and the filters of each view. The
// curves with their dots on follow, then the box of the plot with its holds and its snaps
typedef struct
{
    unsigned int tab;
    R2dSkeletonGraphRow graph[R2D_SKELETON_GRAPH_ROWS];
    unsigned int graph_rows;
    R2dSkeletonGraphKey graph_keys[R2D_SKELETON_GRAPH_KEYS];
    unsigned int graph_key_count;
    R2dSkeletonGraphPoint graph_points[R2D_SKELETON_GRAPH_POINTS];
    unsigned int graph_point_count;
    unsigned int graph_first;
    int locked[R2D_SKELETON_EDITOR_FOOT];
    unsigned int graph_anchor;
    unsigned int filter_out[R2D_SKELETON_EDITOR_FOOT];
    int filtering[R2D_SKELETON_EDITOR_FOOT];
    int filter_open;
    float synced_plot[2];
    char shown_records[R2D_SKELETON_GRAPH_SHOWN][REDDO2D_CHAIN_BYTES];
    unsigned int shown_curves[R2D_SKELETON_GRAPH_SHOWN];
    unsigned int shown_count;
    float plot[4];
    int graph_auto;
    int plot_hold;
    int rows_hold;
    float rows_pressed;
    unsigned int graph_first_held;
    float plot_held[4];
    float plot_pressed[2];
    int plot_boxing;
    float plot_box[4];
    unsigned int graph_axes_off;
    int graph_snap_off;
    int plot_snapped;
    float plot_snap;
    unsigned int graph_shape;
    // the curve that a button of the Graph gave last, REDDO2D_CURVE_*
    unsigned int graph_curve;
    // 1 where the last read of the rows had the Graph follow the Dopesheet
    int sync_sheeted;
} SkeletonGraph;

// The open text field: which one it is, its text and the length of it. Last is 1 where the next typed text takes the
// place of the whole text
typedef struct
{
    int field_open;
    unsigned int field;
    char field_text[R2D_SKELETON_FIELD_LONG];
    unsigned int field_length;
    int field_selected;
} SkeletonField;

// The selected bones and slots, the first `slot` of them, and the line of the cursor that they belong to. The box of
// the viewport follows
typedef struct
{
    unsigned long long bone_picks[R2D_SKELETON_PICK_WORDS];
    unsigned long long slot_picks[R2D_SKELETON_SLOT_WORDS];
    unsigned int slot_first;
    unsigned int pick_bones;
    // the count of the bones that the next bake gives, for a selection put with an edit that changes it. 0 for none
    unsigned int pick_next;
    unsigned long long pick_cursor;
    int bone_boxing;
    int box_adds;
    // how far a box goes before it selects, 0 for one that began in empty space
    float box_grip;
    // 1 where the box takes its vertices out of the soft selection
    int box_flips;
    float bone_box[4];
} SkeletonPicks;

// The selected attachment of the viewport, its type and its keys, its selected vertices, and whether its vertices are
// under edit
typedef struct
{
    unsigned int shape;
    unsigned int shape_type;
    unsigned int shape_closed;
    unsigned int shape_constant;
    unsigned int shape_inverse;
    unsigned int shape_convex;
    unsigned long long vertex_picks[REDDO2D_EDIT_VERTEX_WORDS];
    int path_editing;
    unsigned int path_tool;
} SkeletonShape;

// The editor on show: the key of its view, and the path of its file, which names its sheet in the store of the servers.
// Then come the head of the sheet that it last read, with puts of 0 for none, and the count of every put at that read.
// Last come the active skin and the mode
typedef struct
{
    char key[NAME_MAX_LEN];
    char path[PATH_MAX_LEN];
    R2dSheetHead head;
    unsigned long long count;
    // The active skin, REDDO2D_NONE for none, and the count of the puts of the file that the pose bake read. Then
    // the group that the last press in the tree picked and its row, REDDO2D_NONE for none. Last come the `slot` that
    // the last press picked and its row, REDDO2D_NONE for none, and 1 for a press on its row under Draw Order
    unsigned int skin;
    unsigned int mode;
} SkeletonEditor;

// the page of a frame that names the image preview, after the page of the Preview
#define SKELETON_EDITOR_PICTURE_PAGE (REDDO2D_PAGES + 2u)

// the page of a frame that names the images of the ghosts, after the page of the image preview
#define SKELETON_EDITOR_GHOST_PAGE (REDDO2D_PAGES + 3u)

// the page of a frame that names the edges of Highlight attachments, after the page of the ghosts
#define SKELETON_EDITOR_HIGHLIGHT_PAGE (REDDO2D_PAGES + 4u)

// the page of a frame that names the sharp frame of the viewport, after the page of those edges
#define SKELETON_EDITOR_SHARP_PAGE (REDDO2D_PAGES + 5u)

typedef struct
{
    unsigned int node;
    unsigned int row;
    unsigned long long rest_ms;
    int showing;
    unsigned int attachment;
    unsigned int slot;
    int drawn;
    unsigned int box[4];
} SkeletonPicture;

// The skins on show in the viewport, as the Skins view of Spine keeps them. A read of the text can move a skin in its
// table, and so the editor keeps the name of each. First come the name of the active skin and the count of the skins at
// the last read. Then come the pinned skins. The pin that a drag holds follows, plus 1, and 0 for none. Then comes the
// first entry on show of each list.
//
// Then come the count of the changes of these skins, and that count at the last pose of the Preview. Last comes a bit
// for each attachment that the active skin and the skin `default` do not have. A press in the viewport takes none of
// these
typedef struct
{
    char active[REDDO2D_CHAIN_BYTES];
    unsigned int known;
    R2dSkeletonPins pins;
    unsigned int held;
    unsigned int first[R2D_SKELETON_LISTS];
    unsigned long long serial;
    unsigned long long previewed;
    unsigned long long foreign[REDDO2D_ATTACHMENTS / 64u];
} SkeletonSkins;

// The Playback view and the play between two frames. First come the speed in percent, a bit for each check, the slider
// of the drag plus 1, and the Timeline FPS that the drag shows. Then comes the part of a frame that the play is past
// the frame on show, with the sign of its way. The time of its next step follows.
//
// Then come the frames that the play passed since its start, which give the time of its physics. Last comes the fps of
// the text at its last read
typedef struct
{
    unsigned int speed;
    unsigned int checks;
    unsigned int slider;
    unsigned int fps;
    float part;
    int played;
    unsigned long long next_ms;
    double frames;
    double own;
} SkeletonPlayback;

// The matrices of the selection that the number fields show, EMBED_NULL for none. `attached` takes 0 for a bone, and
// one of R2D_SKELETON_HANDLE_* for an attachment
#define R2D_SKELETON_HANDLE_REGION 1u

#define R2D_SKELETON_HANDLE_VERTICES 2u

// What a drag of Edit Mesh does: nothing, the move of the selected vertices, or a new edge. It also moves a vertex of
// New, or a setting of Trace
#define SKELETON_MESH_DRAG_NONE 0u

// The edit mode of a mesh. First come whether it is on, its tool and its options. Then comes the mesh as the text has
// it, with the place of each vertex in the frame and the bits of the selected vertices. `corners` is the mesh with a
// vertex in each corner of the image. It fixes the place of the whole image in the frame while the mode is on.
//
// The drag comes next: what it does, and whether it left the press and wrote to the text. Then come the place of the
// press in the frame and on the image, and the mesh at the press. The vertex that the drag holds follows. An edge ends
// at the place `end` of the frame, or at the vertex `target` where that is not REDDO2D_NONE. `grip` is the reach of the
// press on the image.
//
// New comes next: whether it is on, and the places on the image of the hull that it makes. Then comes 1 where the next
// bake of the file comes from a write of the edit mode. Trace ends the record: whether its settings show, the settings,
// and the setting that a drag holds, from 1
typedef struct
{
    int on;
    unsigned int tool;
    unsigned int options;
    Reddo2dEditMesh mesh;
    float places[2u * REDDO2D_EDIT_VERTICES];
    unsigned long long picks[REDDO2D_EDIT_VERTEX_WORDS];
    Reddo2dEditMesh corners;
    unsigned int drag;
    int moved;
    int written;
    float press[2];
    float pressed[2];
    Reddo2dEditMesh begun;
    unsigned int vertex;
    float end[2];
    unsigned int target;
    float grip;
    int drawing;
    float drawn[2u * REDDO2D_EDIT_VERTICES];
    float drawn_places[2u * REDDO2D_EDIT_VERTICES];
    unsigned int drawn_count;
    int own;
    int tracing;
    Reddo2dEditTrace trace;
    unsigned int trace_held;
} SkeletonMeshEdit;

// The bones and the events whose rows the Dopesheet and the Graph show, as Spine takes them from the selection.
// `chosen` has those of the last selection, which a cursor on a key keeps. `shown` has those of each view at the foot,
// which its lock keeps, and `places` has them in the last read of the text. `known` is 1 for each view after its first
// read. `seen` is the digest of the last selection.
//
// The cursor of the text can go to the statement of another record while a row of the tree stays the pick. `node` is
// that record, REDDO2D_NONE for none, and the rows are then those of it. `cursor` is the last record of the cursor.
//
// A press on the name of a bone holds its row for a drag. `held` is the bone, REDDO2D_NONE for none, and `held_line` is
// the line of its statement. `held_moved` is 1 after a move of the row
typedef struct
{
    R2dSkeletonRowSet chosen;
    R2dSkeletonRowSet shown[R2D_SKELETON_EDITOR_FOOT];
    R2dSkeletonRowPlaces places[R2D_SKELETON_EDITOR_FOOT];
    int known[R2D_SKELETON_EDITOR_FOOT];
    unsigned char seen[BLAKE3_BYTES];
    unsigned int node;
    unsigned int cursor;
    unsigned int held;
    unsigned int held_line;
    int held_moved;
} SkeletonRowSets;

// the nodes of the selection, taken before a read of the text, and their count
typedef struct
{
    unsigned int *nodes;
    unsigned int count;
} SkeletonRowNodes;

// A move of Adjust: the change of the bones. Then whether the move is the first of the drag, and whether a key took the
// change
typedef struct
{
    const R2dSkeletonBonesSet *set;
    int begun;
    int adjusted;
} SkeletonAdjustMove;

// what a press holds: nothing, a new bone, a bone that takes a new place, or the tip of a bone
#define BONE_NONE 0u

// The press. It holds what the press took, the line of the statement of the bone from 1, and the line that the cursor
// keeps from 1. Then come the place of the press, whether a move left it, and whether a write went to the view. The
// values of each bone at the press follow, with whether they are kept, and the bits of the values that a move changed.
// Then come the bits of the selected bones, whether slots went to the new bone, and the bone that each `slot` had
// before. Last come the place of the pointer, and the tip under it
typedef struct
{
    unsigned int held;
    unsigned long long line;
    unsigned long long cursor;
    float from[2];
    int moved;
    int written;
    int kept;
    Reddo2dPoseValues local[REDDO2D_BONES];
    unsigned int touched[REDDO2D_BONES];
    unsigned long long picks[R2D_SKELETON_PICK_WORDS];
    int slotted;
    unsigned int rode[REDDO2D_SLOTS];
    R2dSkeletonEditorCfg pointer;
    float tip[2];
} SkeletonBone;

// The read of a press or of a move: the arguments of the call, and the run of its write. Then come the place of the
// bone in the table, its new values and the bits of those that change. Last is the chain of a new bone that takes slots
typedef struct
{
    const R2dSkeletonEditorCfg *args;
    R2dSkeletonRun run;
    unsigned int bone;
    Reddo2dPoseValues values;
    unsigned int changed;
    char name[REDDO2D_CHAIN_BYTES];
} SkeletonBoneRead;

// the digits of a color, and the bytes of its word with the alpha and its end
#define COLOR_DIGITS 6u

#define COLOR_DIGITS_ALPHA 8u

// The open pane, one of R2D_SKELETON_BONE_PANE_*, and the color of the picker. Then come the part that a press holds,
// REDDO2D_NONE for none, and whether the drag wrote the text
typedef struct
{
    unsigned int pane;
    R2dSkeletonColorPick pick;
    unsigned int held;
    int written;
} BoneColor;

// The read of the text for one step. First come its run, the bone on show and the new parent by their places in the
// table. Then come the chain of the new parent, and the bits of the bones that moved. `orders` is 1 for the step that
// puts the statements after the new parent, before the step that gives the new chains
typedef struct
{
    R2dSkeletonRun run;
    unsigned int lead;
    unsigned int parent;
    char name[REDDO2D_CHAIN_BYTES];
    int orders;
    unsigned long long picks[R2D_SKELETON_PICK_WORDS];
} BoneParentRead;

// The read of a move of slots: its run, the new bone, the line from 1 that keeps the cursor and the bits of the slots.
// Then comes the bone that each `slot` had. Last are the options of the compensation, with the attachment that goes
// alone
typedef struct
{
    R2dSkeletonRun run;
    unsigned int bone;
    unsigned int slot;
    unsigned int line;
    unsigned long long picks[R2D_SKELETON_SLOT_WORDS];
    unsigned int rode[REDDO2D_SLOTS];
    unsigned int options;
    unsigned int attachment;
} SlotParentRead;

// a read of the text for the most bones or for the split, with the bits of the bones in the new text
typedef struct
{
    R2dSkeletonRun run;
    void (*use)(const Reddo2dSkeleton *skeleton, void *context);
    unsigned long long picks[REDDO2D_POSE_BONE_WORDS];
} BoneSplitRead;

// The drag of an edge of a kept box: whether it holds, and the edge, 2 for each box and 1 for the right. Then the
// frames of the other edge and of the edge, and the place of the press. Last come the factor of the last write, and
// whether a write was
typedef struct
{
    int held;
    unsigned int at;
    double pivot;
    double moving;
    float pressed;
    double factor;
    int written;
} SheetBoxEdge;

// The store of the Graph: the lines of the kept body, the name of its animation, and its curves. The lines are on the
// movable tier, since they stay from a Store to the next. Then comes whether the store holds. Last, 1 once the lines
// have their owner
typedef struct
{
    PlatformText text;
    char animation[REDDO2D_CHAIN_BYTES];
    R2dSkeletonGraphCurves curves;
    int held;
    int begun;
} GraphStore;

// the Outline view of Spine: its camera, whether it shows the ghosts, and the time that its rectangle goes, 0 for none
typedef struct
{
    R2dSkeletonCamera camera;
    int ghosts;
    unsigned long long end_ms;
} SkeletonOutline;

// The mode, one of R2D_SKELETON_CHOOSE_*, and the kind of the constraint. Then come the bones that it
// takes
typedef struct
{
    unsigned int mode;
    unsigned int kind;
    R2dSkeletonChooseList list;
} SkeletonChoose;

// The read of a paste: the parameter of the call that pastes, and the sorted nodes of the selection with their count
typedef struct
{
    const void *call;
    const unsigned int *nodes;
    unsigned int count;
} ClipPasteRead;

// The press of a change. It holds whether one is kept, the skeleton of its text, and the values of each bone. Then come
// the bits of the child values that a move changed, and the options that the last move applied. Last come the options
// that the change forces. The lines of the press are in skeleton_press.c
typedef struct
{
    int held;
    SkeletonTextCopy copy;
    Reddo2dPoseValues local[REDDO2D_BONES];
    unsigned int touched[REDDO2D_BONES];
    unsigned int applied;
    unsigned int forced;
} SkeletonCompensate;

// The read of a move: the change of the bones, and the step of undo. Then come the run of the write, and whether the
// read of the text gave the move
typedef struct
{
    const R2dSkeletonBonesSet *set;
    unsigned int drag;
    R2dSkeletonRun run;
    int made;
    int keyed;
} CompensateRead;

// the marks of what the last read saw
#define CONSTRAINT_MARKS 7u

// The values of each constraint with a change, the timelines that changed, and those that the next put of keys keys.
// The count of the reads that a change asks for follows, then the marks and the read of the picked one. Last come its
// rows with their texts, and Link sliders
typedef struct
{
    float change[REDDO2D_CONSTRAINTS][REDDO2D_CONSTRAINT_VALUES];
    unsigned int changed[REDDO2D_CONSTRAINTS];
    unsigned int keying[REDDO2D_CONSTRAINTS];
    unsigned long long serial;
    unsigned long long marks[CONSTRAINT_MARKS];
    R2dSkeletonConstraintRead read;
    const R2dSkeletonConstraintRule *rows[R2D_SKELETON_CONSTRAINT_ROWS];
    char texts[R2D_SKELETON_CONSTRAINT_ROWS][R2D_SKELETON_FIELD_BYTES];
    char grid_texts[R2D_SKELETON_GRID_FIELDS][R2D_SKELETON_FIELD_BYTES];
    unsigned int row_count;
    int linked;
} SkeletonConstraint;

// the copied settings: whether there are any, the kind of their constraint, its values, and the grid of a transform
typedef struct
{
    int held;
    unsigned int kind;
    double values[REDDO2D_CONSTRAINT_VALUES];
    R2dSkeletonTransformGrid grid;
} ConstraintCopied;

// The properties of the groups Images and Audio, as rows of the same view. The first is the check Limit scanning, and
// the second is the path of the folder. Refresh and Browse are words under them. Under Images, each PSD file then has
// the button Sync and its path
#define FILES_LIMIT 0u

#define FILES_PATH 1u

#define FILES_ROWS 2u

#define FILES_PSD_ROWS 2u
_Static_assert((FILES_ROWS + (FILES_PSD_ROWS * REDDO2D_PSDS)) <= R2D_SKELETON_CONSTRAINT_ROWS,
               "skeleton_state.h: each PSD file has its rows");

// The deforms that no key holds. The cell has the numbers of each attachment one after the other, and then the same
// again as the press of a drag had them. Its room counts the numbers of one half.
// Three sets have a bit for each attachment that a key names. They are its change, its wait for the next put of keys,
// and its change at the press. Last come the slot of the marked vertices from 1, 0 for none, and a bit for each marked
// vertex
typedef struct
{
    float *cell;
    unsigned int room;
    unsigned long long changed[R2D_SKELETON_DEFORM_WORDS];
    unsigned long long keying[R2D_SKELETON_DEFORM_WORDS];
    unsigned long long pressed[R2D_SKELETON_DEFORM_WORDS];
    unsigned int marked;
    unsigned long long marks[REDDO2D_EDIT_VERTEX_WORDS];
} SkeletonDeform;

// The drag that a press began: whether one holds, and whether it is a drag of the Pose tool on a chain. Then come
// whether a write of it went to the
// view, and the place of the press in the units of the pose. Last comes the drag of the edit
typedef struct
{
    int held;
    int chained;
    int written;
    float x;
    float y;
    Reddo2dEditDrag drag;
} SkeletonDrag;

// The read of a press: the place of the press in the units of the pose, and the reach of a press. Then the line of the
// statement of the bone, from 0, and whether the drag began. Last comes whether it is a drag of
// the Pose tool on a chain
typedef struct
{
    float x;
    float y;
    float grip;
    unsigned long long line;
    int begun;
    int chained;
} SkeletonDragRead;

// First come the moves of the keys, with their count. Then come the names of the slots of the text, with their count,
// and the row of Draw Order, REDDO2D_NONE for none. Then come the order of a change and the order of the rows, the
// `slot` at each place. Then come whether a change waits for a key, and the keys that the next put gives it, a word of
// R2D_SKELETON_SLOT_ORDER_* or 0 for none. Last come the slots of the folder of a press on its key button, and whether
// a change waits after that key
typedef struct
{
    R2dSkeletonSlotMove moves[R2D_SKELETON_EDITOR_SHEET_KEYS];
    unsigned int move_count;
    char names[REDDO2D_SLOTS][REDDO2D_CHAIN_BYTES];
    unsigned int slots;
    unsigned int row;
    unsigned int change[REDDO2D_SLOTS];
    unsigned int laid[REDDO2D_SLOTS];
    int changed;
    unsigned int keying;
    unsigned long long folder[R2D_SKELETON_SLOT_ORDER_WORDS];
    int left;
} SkeletonDrawn;

// The open pane of the tree: its edit of R2D_SKELETON_TREE_*, and the node that Rename asks for. Then come the options
// that the pane shows and those that are on, the bits of edit_tree.h. The name in the title, the typed name and the
// line of Delete follow
typedef struct
{
    unsigned int action;
    unsigned int at;
    unsigned int offers;
    unsigned int options;
    char name[REDDO2D_CHAIN_BYTES];
    char typed[REDDO2D_CHAIN_BYTES];
    char note[R2D_SKELETON_TREE_NOTE];
} SkeletonTreeEdit;

// the marks of what the last read of the picked event saw
#define EVENT_MARKS 6u

// the events that hold a change at one time at most
#define EVENT_CHANGES 64u

// The keys, sorted by their event and their frame, with their count. The value of one is 1 where a playback shows its
// name. Then come the changes with their count, and the count of the reads that a change asks for. The marks of the
// read of the picked event follow, then the read, and the texts of its fields. Last come the names on show, each with
// the time that it ends
typedef struct
{
    R2dSkeletonTimelineKey keys[R2D_SKELETON_EDITOR_SHEET_KEYS];
    unsigned int key_count;
    R2dSkeletonEventChange changes[EVENT_CHANGES];
    unsigned int change_count;
    unsigned long long serial;
    unsigned long long marks[EVENT_MARKS];
    R2dSkeletonEventRead read;
    char texts[REDDO2D_EVENT_VALUES][R2D_SKELETON_FIELD_BYTES];
    char names[R2D_SKELETON_EVENT_NAMES][REDDO2D_CHAIN_BYTES];
    unsigned long long ends[R2D_SKELETON_EVENT_NAMES];
} SkeletonEvent;

// The slider: its keys and their count. Then its mode and its place, -1 at the left end and 1 at the right end. Then
// the bytes of the take at the press. Last come whether the keys hold their values, whether a drag holds the slider,
// and whether the drag wrote
typedef struct
{
    R2dSkeletonFavorKey keys[R2D_SKELETON_GRAPH_KEYS];
    unsigned int count;
    unsigned int mode;
    float place;
    unsigned int length;
    int based;
    int held;
    int written;
} FavorSlider;

// The handles on show: the origin, then the way of X and the way of Y, each of the length 1. Then come the handle that
// a press holds, from 1, and the one under the pointer. Last come the origin and the way of the handle under the press
typedef struct
{
    float shown[R2D_SKELETON_HANDLE_NUMBERS];
    unsigned int held;
    unsigned int pointed;
    float origin[2];
    float way[2];
} SkeletonHandles;

#define HIDE_SLOT_WORDS (REDDO2D_SLOTS / 64u)

// a bit for each bone whose dot is off, one for each `slot`, and one for each event
typedef struct
{
    unsigned long long bones[REDDO2D_POSE_BONE_WORDS];
    unsigned long long slots[HIDE_SLOT_WORDS];
    unsigned long long events[REDDO2D_EVENTS / 64u];
} SkeletonHidden;

// First come the keys, sorted by their bone and their frame, with their count. The value of one is its code. Then come
// the bits of the bones with a change, and the code of each change. Last come the bits of the bones that the next put
// of keys keys
typedef struct
{
    R2dSkeletonTimelineKey keys[R2D_SKELETON_EDITOR_SHEET_KEYS];
    unsigned int key_count;
    unsigned long long changed[REDDO2D_POSE_BONE_WORDS];
    unsigned int change[REDDO2D_BONES];
    unsigned long long keying[REDDO2D_POSE_BONE_WORDS];
} SkeletonInherit;

// The drag of the keys of the Dopesheet: the frame of its press and the shift of its last write. Then whether it holds,
// whether it wrote, and whether it copies. Then whether its last write carried the keys after it, and whether that
// write used Offset. Last, whether it takes the whole timelines of its keys, as Shift and Offset do
typedef struct
{
    float place;
    double shift;
    int held;
    int written;
    int copies;
    int carries;
    int offsets;
    int whole;
} SheetDrag;

// the read of a change: the run of the text that it changes, and the line of the picked attachment
typedef struct
{
    R2dSkeletonRun run;
    unsigned int line;
} MeshRead;

// the alpha of the image of the mesh while Dim is on
#define MESH_DIM 0.35f

// The read of a change: the run of the text, the line of the statement of the mesh, the change and its values. A read
// with no change takes the mesh of the text alone. A change that needs the records of the state machine is `changed`,
// and it gets the parameter `call` with the values. Last comes 1 where the read did its work
typedef struct
{
    R2dSkeletonRun run;
    unsigned int line;
    int (*change)(const Reddo2dEditCfg *args);
    int (*changed)(const void *call, const Reddo2dEditCfg *edits);
    const void *call;
    const Reddo2dEditCfg *args;
    int done;
} MeshEditRead;

// the options that are on at the start: selection and visibility of each kind
#define OPTIONS_FIRST 0xdbu

// First come whether a drag moved the origin, its place then, and the selection that it belongs to: the `slot` from 1
// and the vertices. Then come whether a press holds the crosshair and whether the pointer is on it. Last comes the
// place that shows
typedef struct
{
    int moved;
    float place[2];
    unsigned int shape;
    unsigned long long picks[REDDO2D_EDIT_VERTEX_WORDS];
    int held;
    int pointed;
    float shown[2];
} SkeletonOrigin;

// the least size of the soft selection in the world
#define SOFT_SIZE_LEAST 1.0f

// The state of Mesh Tools. First come the checks, the sliders and the slider of the drag plus 1. Then come the vertices
// that the user took out, a bit for each. The rest are the shares of the last read, with what the read had. That is its
// attachment, its selection, the vertices out of it, its settings, and its places with their count
typedef struct
{
    unsigned int checks;
    float sliders[R2D_SKELETON_SOFT_SLIDERS];
    unsigned int slider;
    unsigned long long out[REDDO2D_EDIT_VERTEX_WORDS];
    unsigned int shape;
    unsigned long long read_picks[REDDO2D_EDIT_VERTEX_WORDS];
    unsigned long long read_out[REDDO2D_EDIT_VERTEX_WORDS];
    float read_setting[3];
    unsigned int count;
    float places[2u * REDDO2D_EDIT_VERTICES];
    float share[REDDO2D_EDIT_VERTICES];
} SkeletonSoft;

// The read of a move: the run of the text that it changes, the line of the picked attachment, and the row of the press.
// The row is REDDO2D_NONE for a new placeholder
typedef struct
{
    R2dSkeletonRun run;
    unsigned int line;
    unsigned int row;
} ParentRead;

// The drop of the selected images: the change of the text, and the row that takes them. That row is REDDO2D_NONE for
// the viewport, with the place `x`, `y` in the world
typedef struct
{
    R2dSkeletonChangeImages change;
    unsigned int row;
    float x;
    float y;
} FilesDrop;

// The path that New makes: whether New holds one, and its vertices. Then comes whether a drag follows a press. The drag
// pulls the handles of the knot `vertex`, or moves that vertex of a polygon. Last comes whether a write of the drag
// went to the view
typedef struct
{
    int held;
    Reddo2dEditVertices made;
    int pulling;
    unsigned int vertex;
    int written;
} SkeletonPathNew;

// What the pane holds. First come whether it is open, whether the tree changed after the last find, and whether the
// last replace did not go. Then come its settings, a bit for each match with no check, and the matches. Last is a bit
// for each attachment whose image the art does not have
typedef struct
{
    int open;
    int aged;
    int refused;
    R2dSkeletonReplaceSettings settings;
    unsigned long long off[R2D_SKELETON_REPLACE_WORDS];
    R2dSkeletonReplaceMatches matches;
    unsigned long long missing[REDDO2D_ART_WORDS];
} SkeletonReplace;

// The pose on show. First come the puts of the file, the count of the poses, that of the changes and that of the skins.
// Then come the hidden slots, the mode, the frame and the animation, the count of the outlines, and whether the images
// show
typedef struct
{
    unsigned long long puts;
    unsigned long long poses;
    unsigned long long changes;
    unsigned long long skins;
    SkeletonHidden hidden;
    unsigned int mode;
    unsigned int at;
    unsigned int first;
    unsigned int frames;
    unsigned int outlines;
    unsigned int imaged;
} HighlightPose;

// what the last look for an image took: the pose, the selection, and the pointer with its place
typedef struct
{
    HighlightPose pose;
    unsigned long long picks[R2D_SKELETON_SLOT_WORDS];
    unsigned int lead;
    unsigned int points;
    float point[2];
} HighlightLook;

// what the layer shows: the pose, its slots, and the `slot` under the pointer
typedef struct
{
    HighlightPose pose;
    unsigned long long slots[R2D_SKELETON_SLOT_WORDS];
    unsigned long long hovered;
} HighlightKey;

typedef struct
{
    HighlightLook look;
    HighlightKey key;
    unsigned int hovered;
    // whether the hotkey Attachment Hover is down
    int hovers;
    int sheeted;
    R2dSkeletonGhostLayer layer;
    embed_word room;
} SkeletonHighlight;

// what the sharp frame of the viewport shows: the pose, the view of the viewport on it, and Smoothing
typedef struct
{
    HighlightPose pose;
    Reddo2dBakeView view;
    unsigned int smoothing;
} SharpKey;

// The time in nanoseconds past which the sharp frame waits for a rest of the viewport, and that rest in milliseconds
#define SHARP_MOST_NS 20000000ULL
#define SHARP_REST_MS 120ULL

// The sharp frame of the viewport: the pose on show, drawn from its images at the pixels of the window
// (skeleton_act_pose.c). First come what the viewport asked for last, with its time, and what the frame shows. Then
// come whether that draw gave a frame, and the frame.
//
// Then come the time that the last open of the pose bake took, and that of the last draw. Last comes the time when a
// frame that waits is due, 0 for none
typedef struct
{
    SharpKey asked;
    unsigned long long asked_ms;
    SharpKey key;
    int drawn;
    R2dSheetFrame frame;
    unsigned long long open_ns;
    unsigned long long draw_ns;
    unsigned long long due_ms;
} SkeletonSharp;

// the outlines of a pose, their count and their vertices
typedef struct
{
    Reddo2dBakeOutline outlines[REDDO2D_SLOTS];
    unsigned int count;
    float places[2u * R2D_SKELETON_OUTLINE_VERTICES];
} GhostShape;

// What the ghosts show. First come the puts of the file, the changes of `Ghosting` and of the skins, and the hidden
// slots. Then come the frame on show and the animation. Last come Repeat, Stepped, and whether each skin bone and the
// images show
typedef struct
{
    unsigned long long puts;
    unsigned long long serial;
    unsigned long long skins;
    SkeletonHidden hidden;
    unsigned int at;
    unsigned int first;
    unsigned int frames;
    unsigned int loop;
    unsigned int stepped;
    unsigned int skinned;
    unsigned int imaged;
    unsigned int wanted;
} GhostKey;

// `Ghosting`. First come its settings, the folded sections and the slider of the drag plus 1. Then come whether the
// ghosts show some bones alone, whether Lock is on, and a bit for each bone. `serial` counts the changes of these.
//
// Then come what the ghosts show now, and whether they took the pose bake. The layer and its room in pixels follow,
// with its rectangle in the frame, and then the lines, their room and their count. Last comes the hull of each mesh,
// 0 for another attachment.
//
// The layer and the lines are on the persistent tier, as the draw reads them between two changes of the ghosts
typedef struct
{
    R2dSkeletonGhostSettings settings;
    unsigned int folded;
    unsigned int slider;
    int chosen;
    int locked;
    unsigned long long bones[R2D_SKELETON_PICK_WORDS];
    unsigned long long serial;
    GhostKey key;
    int sheeted;
    R2dSkeletonGhostLayer layer;
    embed_word layer_room;
    R2dSkeletonGhostLine *lines;
    unsigned int line_room;
    unsigned int line_count;
    unsigned int hulls[REDDO2D_ATTACHMENTS];
} SkeletonGhosts;

// What the numbers count: the puts of the file, the count of the poses on show, the mode, and the selected attachments
typedef struct
{
    unsigned long long puts;
    unsigned long long poses;
    unsigned long long slots[R2D_SKELETON_SLOT_WORDS];
    unsigned long long mode;
} MetricsKey;

typedef struct
{
    R2dSkeletonMetricsShown shown;
    MetricsKey key;
} SkeletonMetrics;

// The problems of the last read of the text: their rows with the count. Then come the count of the problems past the
// room of the list, and the first row on show in the pane. An attachment has a row of the influence limit where a
// vertex has more than 1 bone. The slider Influence limit filters these rows
typedef struct
{
    R2dSkeletonProblemRow row[REDDO2D_PROBLEMS];
    unsigned int rows;
    unsigned int past;
    unsigned int first;
} SkeletonProblems;

// An export of the skeleton that a use gives. It has whether it is that of the last export, and whether it is the frame
// of the preview panel. Last is whether it started
typedef struct
{
    int again;
    int preview;
    int started;
} SkeletonExports;

// A put of keys: the bits of the timelines of each bone, then the sorted lines of keys that name the timelines and
// their count. Then comes the place of the keys on the timeline. Last, 1 where each key went into the take
typedef struct
{
    unsigned int *timelines;
    const unsigned int *lines;
    unsigned int lines_count;
    unsigned int place;
    int put;
} SkeletonKeysPut;

// the marks of what the last read saw
#define POSITION_MARKS 8u

// The marks and the handles on show, with the place in the table and the line of the constraint of each one. Then come
// the handle that a press holds from 1, and the way from the press to its place. Last come the place of the press,
// whether a move left it, and whether a write went to the view
typedef struct
{
    unsigned long long marks[POSITION_MARKS];
    R2dSkeletonPosition handles[REDDO2D_CONSTRAINTS];
    unsigned int constraints[REDDO2D_CONSTRAINTS];
    unsigned int lines[REDDO2D_CONSTRAINTS];
    unsigned int count;
    unsigned int held;
    float way[2];
    float from[2];
    int moved;
    int written;
} SkeletonPosition;

// The read of a move: the constraint, the place of the pointer, whether the path gave a position, and that position
typedef struct
{
    unsigned int constraint;
    float x;
    float y;
    int found;
    float position;
} PositionRead;

// The Preview: the active track, and for each
// track its sliders and its switches. Then the slider of the drag plus 1, 0 for none, and the first row of the list.
// Then come the state, its pose bake, its setup pose and its physics. Last come the key and the puts of the read text,
// and the time of the last step
typedef struct
{
    unsigned int track;
    float sliders[REDDO2D_TRACKS][R2D_SKELETON_PREVIEW_SLIDERS];
    unsigned int switches[REDDO2D_TRACKS];
    unsigned int slider;
    unsigned int first;
    Reddo2dState state;
    Reddo2dSheet sheet;
    Reddo2dPose setup;
    Reddo2dPhysics physics;
    R2dSheetFrame frame;
    int ready;
    char key[NAME_MAX_LEN];
    unsigned long long puts;
    unsigned long long last_ms;
    unsigned long long due_ms;
    R2dSkeletonPreviewNames names[REDDO2D_TRACKS];
} SkeletonPreview;

// The drag that a press began: whether one holds, whether it wrote, and the line of the statement of the region from 0.
// Then come the place of the press and the drag of the edit
typedef struct
{
    int held;
    int written;
    unsigned long long line;
    float x;
    float y;
    Reddo2dEditDrag drag;
} SkeletonRegionDrag;

// the pixels that an image must grow by. The size in the text can have a part of a pixel
#define RESIZE_LEAST 1.0

// the most selections of the history
#define SELECTS_KEPT 64u

// A selection: the identity of its row, 0 for none, and the count of the bones that its bits name. Then come the `slot`
// of its first attachment, and the bits
typedef struct
{
    unsigned long long id;
    unsigned long long bones;
    unsigned long long first;
    unsigned long long bone_picks[R2D_SKELETON_PICK_WORDS];
    unsigned long long slot_picks[R2D_SKELETON_SLOT_WORDS];
    unsigned long long vertex_picks[REDDO2D_EDIT_VERTEX_WORDS];
} SkeletonSelect;

// The history with its count, and the place after the selection on now. Then come the groups of the digits, and the
// selection that the view selects again now, EMBED_NULL for none
typedef struct
{
    SkeletonSelect history[SELECTS_KEPT];
    unsigned int count;
    unsigned int at;
    SkeletonSelect groups[R2D_SKELETON_SELECT_GROUPS];
    const SkeletonSelect *again;
} SkeletonSelects;

// A press on a check: the slots that Alpha changes, none for a check of a tool. Then come the tool, the bones that it
// changes, and 1 to hold the two parts apart. Last comes 1 where a key of the take changed
typedef struct
{
    unsigned long long slots[R2D_SKELETON_SLOT_WORDS];
    unsigned int tool;
    unsigned long long picks[REDDO2D_POSE_BONE_WORDS];
    unsigned int separate;
    int changed;
} SeparatePress;

// the marks of what the last read of the selected attachment saw
#define SEQUENCE_MARKS 7u

// The values of each attachment with a change, and a bit for each. A second bit is for those that the next put of keys
// keys. The count of the reads that a change asks for follows, then the marks and the read. Last come the rows on show
// with their texts
typedef struct
{
    double change[REDDO2D_ATTACHMENTS][R2D_SKELETON_SEQUENCE_VALUES];
    unsigned long long changed[R2D_SKELETON_DEFORM_WORDS];
    unsigned long long keying[R2D_SKELETON_DEFORM_WORDS];
    unsigned long long serial;
    unsigned long long marks[SEQUENCE_MARKS];
    R2dSkeletonSequenceRead read;
    unsigned int rows[R2D_SKELETON_SEQUENCE_ROWS];
    char texts[R2D_SKELETON_SEQUENCE_ROWS][R2D_SKELETON_FIELD_BYTES];
    unsigned int row_count;
} SkeletonSequence;

// What the press holds and its pane, and 1 where a scrub goes on from the first frame past the last one
typedef struct
{
    unsigned int hold;
    unsigned int pane;
    int loops;
} SkeletonTimeline;

// the marks of what the last read of the colors saw
#define SLOT_MARKS 7u

// The color of each `slot` with a change, with its alpha and its dark color, each channel from 0 to 1. Then come the
// bits of the parts that changed, and the bits of the parts that the next put of keys keys. The count of the reads that
// a change asks for follows.
//
// Then come the marks of the last read and the count of its slots. The channels of each `slot` follow, whether it has
// Tint Black, and its blend. Last comes the `slot` of each attachment
typedef struct
{
    float change[REDDO2D_SLOTS][R2D_SKELETON_SLOT_CHANNELS];
    unsigned int changed[REDDO2D_SLOTS];
    unsigned int keying[REDDO2D_SLOTS];
    unsigned long long serial;
    unsigned long long marks[SLOT_MARKS];
    unsigned int count;
    float now[REDDO2D_SLOTS][R2D_SKELETON_SLOT_CHANNELS];
    unsigned int tinted[REDDO2D_SLOTS];
    unsigned int blend[REDDO2D_SLOTS];
    unsigned int owners[REDDO2D_ATTACHMENTS];
} SkeletonSlot;

// The numbers of the picker, the channel of the bar, and whether the view hides its numbers. Then come the digits of
// the fields
typedef struct
{
    BoneColor picker;
    unsigned int channel;
    int small;
    char texts[R2D_SKELETON_TINT_FIELDS][R2D_SKELETON_FIELD_BYTES];
} SkeletonTint;

// The copy: what it has of TRANSFORMS_*, whether the paste asks for the axes, and the bones and the attachments. Then
// come the count of the vertices with their places on the bone and in the world, x and y for each
typedef struct
{
    unsigned int holds;
    int asks;
    R2dSkeletonTransformCopied bones;
    R2dSkeletonTransformCopied items;
    unsigned int vertices;
    float local[2u * REDDO2D_EDIT_VERTICES];
    float world[2u * REDDO2D_EDIT_VERTICES];
} SkeletonTransforms;

// the marks of what the last read saw
#define VALUES_MARKS 8u

// the kinds of a selection with numbers: a bone, a region, and an attachment with vertices
#define VALUES_BONE 0u

#define VALUES_REGION 1u

#define VALUES_VERTICES 2u

// First come the marks of the last read, whether the selection has numbers, and its kind of VALUES_*. The line of its
// statement from 0 and the selected vertices follow, then its numbers in each of the axes, with their texts. Then comes
// the drag of a field: the field from 1, 0 for none, and the place of the press in pixels. Then come the value at the
// press, the steps that the drag made, whether it moved, and whether it wrote. Last come the matrices of the selection
// for the handles of the tools
typedef struct
{
    unsigned long long marks[VALUES_MARKS];
    int present;
    unsigned int kind;
    unsigned long long line;
    unsigned long long picks[REDDO2D_EDIT_VERTEX_WORDS];
    R2dSkeletonValueNumbers numbers;
    unsigned int held;
    float from;
    float base;
    float steps;
    int moved;
    int written;
    Reddo2dEditDrag drag;
} SkeletonValues;

// The read of the text for a bone: the line of its statement from 0. For a put, 1, the field and its number for an
// attachment. For a bone comes the act on the number, one of `=`, `+`, `*`, `/` and that of math. The number that it
// takes or the steps of the math follow, and whether the put is a further move of a drag. Then come whether the text
// has the bone, its kind of VALUES_*, and its drag at the begin. Last come its place, its new values, and the bits of
// those that change
typedef struct
{
    unsigned long long line;
    int puts;
    unsigned int at;
    float number;
    char act;
    float operand;
    const R2dSkeletonMath *math;
    int continues;
    int found;
    unsigned int kind;
    int together;
    Reddo2dEditDrag drag;
    Reddo2dPoseValues values;
    unsigned int changed;
} ValuesRead;

// The drag that a press began: whether one holds, and whether a write of it went to the view. The line of the
// statement of the attachment from 1 follows. Where that is the parent of a selected linked mesh, the line of the
// linked mesh comes next, else 0. Then comes the place of the press.
//
// Then come whether the drag is of a tool on
// the whole selection, whether it left the press, and the reach of the press. The tool, the axes, and the origin of a
// tool that a number moves come after it. The rotation and the scale of a mesh at
// the press follow. The drag of the edit and the vertices of a move come next. The paste ends the record, EMBED_NULL
// for a drag
typedef struct
{
    int held;
    int written;
    unsigned int line;
    unsigned long long linked;
    float x;
    float y;
    int tooled;
    int moved;
    float grip;
    unsigned int tool;
    unsigned int axes;
    float center[2];
    float transform[3];
    Reddo2dEditVertexDrag drag;
    Reddo2dEditVertices made;
    const R2dSkeletonVertexPaste *paste;
} SkeletonVertexDrag;

#define VISIBLE_WORDS (REDDO2D_SLOTS / 64u)

// First come the `slot` of each attachment and the attachment of each `slot` in the setup pose, with the count of the
// slots. The keys follow, sorted by their `slot` and their frame, each with its attachment as its value. Then come the
// bits of the slots with a change and the attachment of each change, REDDO2D_NONE for none. Last come the bits of the
// slots that the next put of keys keys
typedef struct
{
    unsigned int slot_of[REDDO2D_ATTACHMENTS];
    unsigned int setup[REDDO2D_SLOTS];
    unsigned int slots;
    R2dSkeletonTimelineKey keys[R2D_SKELETON_EDITOR_SHEET_KEYS];
    unsigned int key_count;
    unsigned long long changed[VISIBLE_WORDS];
    unsigned int change[REDDO2D_SLOTS];
    unsigned long long keying[VISIBLE_WORDS];
} SkeletonVisible;

// The state of the pane. First come whether it is open, its place and its drag, as the Preview holds them, and the mode
// of the next press. Then comes the text of the table: its serial, and the selection that it belongs to.
// The attachment follows: whether the pane has one, the line of its statement from 1, and whether it is a mesh. Then
// come the name of its `slot` and its own name. A bit for each selected bone of the list and a bit for each bone that
// Bind holds follow, then the first row on show.
//
// Last come the open options and the Weld on now, one of REDDO2D_WELD_*. Then come the two sliders of Prune, the slider
// of the drag plus 1, and the count of the weights that Prune takes
typedef struct
{
    unsigned int mode;
    unsigned long long serial;
    unsigned int shape;
    int ready;
    unsigned int line;
    int mesh;
    char slot[REDDO2D_CHAIN_BYTES];
    char item[REDDO2D_CHAIN_BYTES];
    unsigned long long picks;
    unsigned long long bound[R2D_SKELETON_PICK_WORDS];
    unsigned int first;
    unsigned int options;
    unsigned int weld;
    float sliders[R2D_SKELETON_WEIGHTS_SLIDERS];
    unsigned int slider;
    unsigned int pruned;
} SkeletonWeights;

// The other attachments of the selection with weights. First come their count, and the bits of the slots at the last
// read. A bit for each bone of the list that each of them has follows.
// Then come the `slot` of each, its attachment, and the place of each of its bones in the list from 1, 0 for none.
// `cell` holds the table of each, and then the table of each at the press of a stroke. It stays from one read of the
// selection to the next, and thus it is in the persistent tier
typedef struct
{
    unsigned int count;
    unsigned long long picked[R2D_SKELETON_SLOT_WORDS];
    unsigned long long common;
    unsigned int slot[R2D_SKELETON_WEIGHTS_MESHES];
    unsigned int attachment[R2D_SKELETON_WEIGHTS_MESHES];
    unsigned char place[R2D_SKELETON_WEIGHTS_MESHES][REDDO2D_BOUND_BONES];
    Reddo2dEditWeights *cell;
    // The selected vertices of the slots of the selection, but not of the lead: their count, the `slot` of each, and
    // its bits. They stay from one read of the selection to the next
    unsigned int vertex_count;
    unsigned int vertex_slot[R2D_SKELETON_WEIGHTS_MESHES];
    unsigned long long vertex_picks[R2D_SKELETON_WEIGHTS_MESHES][REDDO2D_EDIT_VERTEX_WORDS];
} SkeletonWeightsOthers;

#define WEIGHTS_STROKE_MOVED 2u

// The state of the tool. First come the brush, the bits of the checks and what the stroke does. Then come the press
// with its grip, the last place of the pointer, and whether the press adds or gives the opposite brush. Then come
// whether it takes an edge loop, whether Alt is down, and the weight that Direct gives. Then comes whether the stroke
// wrote to the text.
//
// Last comes the selection of the tool, which stays while another tool is on. It is whether there is one, its `shape`
// and the name of its attachment, its vertices and its bones
typedef struct
{
    unsigned int brush;
    unsigned int checks;
    unsigned int stroke;
    float press[3];
    float last[2];
    int adds;
    int flips;
    int loops;
    int alt;
    float risen;
    int written;
    int kept;
    unsigned int kept_shape;
    char kept_item[REDDO2D_CHAIN_BYTES];
    unsigned long long kept_vertices[REDDO2D_EDIT_VERTEX_WORDS];
    unsigned long long kept_picks;
} SkeletonWeightsTool;

#define PICTURE_SIDE 256u

#define SKELETON_MESH_DRAG_MOVE 1u

// the places after the point of a length, as a factor
#define BONE_KEYS_PLACES 100.0

// the frames past each side of the frame that the middle of the viewport can go
#define CAMERA_PAST 1.0f

// the time that the name of an event shows, in milliseconds
#define EVENT_NAMED_MS 600ULL

#define OPTIONS_TAGS (REDDO2D_BONES + REDDO2D_SLOTS)

// the ghosts at most: each frame on both sides of Frames and of Keys, and that of Current
#define GHOSTS_MOST 1024u

// what the copy has: nothing or the keys of the Dopesheet, transforms, or vertices
#define TRANSFORMS_NONE 0u

#define TRANSFORMS_VERTICES 2u

// the greatest count of bones that Prune leaves
#define WEIGHTS_BONES_MOST ((float)REDDO2D_VERTEX_BONES)

// what the last copy took: nothing, the weights of vertices, or the bones of the list
#define WEIGHTS_COPY_NONE 0u

// the page of a frame that names the frame of the Preview, after the page of the pose bake
#define SKELETON_EDITOR_PREVIEW_PAGE (REDDO2D_PAGES + 1u)

// the least milliseconds between two steps of the play. A refresh of a display at 240 Hz takes longer, and thus each
// refresh has a step
#define PREVIEW_STEP_MS 4ULL

// the kinds of the rows that the history selects. A group and an animation select no record
#define SELECTS_KINDS                                                                                                  \
    (R2D_SKELETON_TREE_KIND(REDDO2D_TREE_BONE) | R2D_SKELETON_TREE_KIND(REDDO2D_TREE_SLOT) |                           \
     R2D_SKELETON_TREE_KIND(REDDO2D_TREE_ATTACHMENT))

#define WEIGHTS_COPY_BONES 2u

#define WEIGHTS_STROKE_PRESSED 1u

// the page of a frame that names the frame of the pose bake, past every page of a sheet
#define SKELETON_EDITOR_POSED_PAGE REDDO2D_PAGES

#define BONE_STRETCHED 3u

// the pause in milliseconds between the last move of a box and its release that keeps the box
#define SHEET_BOX_PAUSE_MS 250ULL

// the weights that the stroke on show made
typedef struct
{
    const Reddo2dEditWeights *made;
} SkeletonWeightsStroke;

// the record of the place `target` in the high half and the timeline in the low half
#define SYNC_PAIR(target_, timeline_) ((((unsigned long long)(target_)) << 32u) | (unsigned long long)(timeline_))

// The image preview of the tree. `node` is the node of the row `row` under the pointer, REDDO2D_NONE where the row has
// no image. `rest_ms` is the end of its rest, 0 for none. `showing` is 1 from the end of a rest until the pointer goes
// off the tree.
//
// `attachment` is the attachment of the node in the pose on show, and `slot` its `slot`. `drawn` is 1 while the pixels
// hold its image, and `box` has the covered box of them
#define PICTURE_REST_MS 600ULL

#define PATHS_FOUND_VERTEX 1u

#define PATHS_FOUND_INSERTED 2u

#define PATHS_FOUND_DELETED 3u

#define PATHS_FOUND_REFUSED 4u

// what the read of a press of New did: nothing, a knot kept in the editor, a knot written, or the close of the path.
// Last comes a vertex of a polygon deleted, where the text keeps its vertices
#define NEW_NONE 0u

#define NEW_KEPT 1u

#define NEW_WRITTEN 2u

#define NEW_CLOSED 3u

#define NEW_DELETED 4u

// the least milliseconds between two poses of a play. A refresh of a display at 240 Hz takes longer, and thus each
// refresh has a pose
#define PLAYBACK_STEP_MS 4ULL

#define TRANSFORMS_BONES 1u

#define SKELETON_MESH_DRAG_EDGE 2u

#define SKELETON_MESH_DRAG_NEW 3u

#define SKELETON_MESH_DRAG_TRACE 4u

#define BONE_CREATED 1u

#define BONE_RECREATED 2u

// the kinds of the tree whose statements give the rows: the records with rows, and an animation, which shows each
// record
#define ROW_SET_KINDS                                                                                                  \
    (R2D_SKELETON_TREE_KIND(REDDO2D_TREE_BONE) | R2D_SKELETON_TREE_KIND(REDDO2D_TREE_SLOT) |                           \
     R2D_SKELETON_TREE_KIND(REDDO2D_TREE_CONSTRAINT) | R2D_SKELETON_TREE_KIND(REDDO2D_TREE_EVENT) |                    \
     R2D_SKELETON_TREE_KIND(REDDO2D_TREE_ANIMATION))

// the least vertices of a hull
#define MESH_HULL 3u

// the share of a step with Shift
#define VALUES_FINE 0.1f

#define WEIGHTS_COPY_VERTICES 1u

// what the stroke does: nothing, a press that is a click until it leaves its grip, or a change of the weights
#define WEIGHTS_STROKE_NONE 0u

// the grips that the pointer rises for the whole weight in Direct
#define WEIGHTS_RISE 25.0f

// the share of a step of Length while Shift is down
#define FIELD_FINE 0.1f

// the pixels of a drag for one step of the value
#define VALUES_PIXELS 4.0f

// the records, each through a pointer that cannot write
typedef struct
{
    const SkeletonJobs *jobs;
    const SkeletonBone *bone;
    const R2dSkeletonBoneFact *bone_keys;
    const unsigned int *bone_keys_count;
    const R2dSkeletonBoneLook *bone_looks;
    const R2dSkeletonPickedDrag *bones;
    const SheetBoxEdge *box_edge;
    const R2dSkeletonCamera *camera;
    const SkeletonChoose *choose;
    const BoneColor *color;
    const char *color_text;
    const SkeletonCompensate *compensate;
    const SkeletonConstraint *constraint;
    const R2dSkeletonConstraintPicks *constraint_picks;
    const int *cursor_held;
    const unsigned long long *cursor_line;
    const R2dSkeletonCurveDrag *curve_drag;
    const SkeletonDeform *deform;
    const SkeletonDrawn *drawn;
    const SkeletonEvent *event;
    const FavorSlider *favor;
    const SkeletonGhosts *ghosts;
    const GraphStore *graph_store;
    const SkeletonHandles *handles;
    const SkeletonHidden *hidden;
    const SkeletonHighlight *highlight;
    const SkeletonSharp *sharp;
    const SkeletonInherit *inherit;
    const SkeletonMetrics *metrics;
    const SkeletonProblems *problems;
    const SkeletonPathNew *new;
    const unsigned int *options_turned;
    const SkeletonOrigin *origin;
    const SkeletonOutline *outline;
    const R2dSkeletonPanesShown *panes;
    const R2dSkeletonPhysics *physics;
    const SkeletonPicture *picture;
    const SkeletonPlayback *playback;
    const SkeletonPosition *position;
    const SkeletonPreview *preview;
    const SkeletonRegionDrag *region_drag;
    const SkeletonReplace *replace;
    const R2dSkeletonSeparate *separate;
    const SkeletonSequence *sequence;
    const Reddo2dEditChain *chain;
    const SkeletonViewport *viewport;
    const SkeletonTools *tools;
    const SkeletonTree *tree;
    const SkeletonPicked *picked;
    const SkeletonPlay *play;
    const SkeletonSheet *dopesheet;
    const SkeletonKeyPicks *key_picks;
    const SkeletonChanges *changes;
    const SkeletonGraph *graph;
    const SkeletonField *field;
    const SkeletonPicks *picks;
    const SkeletonShape *shape;
    const SkeletonEditor *editor;
    const SkeletonMeshEdit *mesh_edit;
    const SkeletonSkins *skins;
    const SkeletonSlot *slot;
    const SkeletonSoft *soft;
    const R2dSkeletonSplitPane *split;
    const unsigned int *tab_count;
    const char (*tabs)[NAME_MAX_LEN];
    const SkeletonTimeline *timeline;
    const SkeletonTransforms *transforms;
    const SkeletonTreeEdit *tree_edit;
    const SkeletonValues *values;
    const SkeletonVertexDrag *vertex_drag;
    const SkeletonVisible *visible;
    const SkeletonWeights *weights;
    const SkeletonWeightsOthers *weights_others;
    const Reddo2dEditWeights *weights_table;
    const SkeletonWeightsTool *weights_tool;
    const R2dSkeletonWires *wires;
    const char *bone_length;
    const Reddo2dEditVertices *bones_vertices;
    const ConstraintCopied *copied;
    const R2dSkeletonGhost *ghost_list;
    const R2dSkeletonGlide *glide;
    const R2dSkeletonTake *keys_take;
    const R2dSkeletonTakeKept *offset_kept;
    const R2dSkeletonTag *options_tags;
    const Color *picture_pixels;
    const SkeletonRowSets *row_sets;
    const SkeletonSelects *selects;
    const R2dSkeletonKeySelected *sheet_selected;
    const char *split_text;
    const SkeletonTint *tint;
    const R2dSkeletonVertexOrder *transforms_order;
    const R2dSkeletonBonesSet *transforms_set;
    const Reddo2dEditVertices *transforms_vertices;
    const R2dSkeletonVertexWrite *vertex_write;
    const Reddo2dEditVertices *vertices_taken;
    const int *weights_leads;
    const unsigned int *weights_lock_count;
    const R2dSkeletonWeightsLock *weights_locks;
    const Reddo2dEditWeights *weights_made;
    const char (*weights_names)[REDDO2D_CHAIN_BYTES];
    const Reddo2dEditWeights *weights_other;
    const R2dSkeletonTakeKept *adjust_kept;
    const R2dSkeletonBonesSet *bone_set;
    const R2dSkeletonClipboard *clipboard;
    const unsigned int *files_browsing;
    const Reddo2dEditMesh *mesh_made;
    const Reddo2dEditMesh *mesh_text;
    const unsigned int *parent_count;
    const char (*parent_names)[REDDO2D_CHAIN_BYTES];
    const SheetDrag *sheet_drag;
    const SkeletonDrag *drag;
    const Reddo2dEditVertices *slot_vertices;
    const R2dSkeletonToastShown *toast;
    const unsigned int *twins;
    const R2dSkeletonBonesSet *values_set;
    const Reddo2dEditWeights *weights_copied;
    const char (*weights_copied_names)[REDDO2D_CHAIN_BYTES];
    const unsigned int *weights_copies;
    const unsigned int *weights_lines;
    const Reddo2dEditVertices *weights_set;
    const Reddo2dEditVertices *weights_set_made;
    const Reddo2dEditVertices *compensate_made;
    const Reddo2dEditVertices *deform_taken;
    const unsigned int *rows_staying;
    const char (*bone_lengths)[R2D_SKELETON_FIELD_BYTES];
    const R2dSkeletonConstraintPicks *constraint_picks_last;
    const R2dSkeletonGhost *ghosts_spare;
    const unsigned int *keys_under;
    const float *mesh_borders;
    const Reddo2dEditVertices *paths_made;
    const unsigned int *paths_sources;
    const Reddo2dEditVertices *paths_taken;
    const unsigned int *sync_count;
    const unsigned long long *sync_curves;
    const Reddo2dEditDrag *transforms_alone;
    const unsigned long long *weights_copied_picks;
    const Reddo2dEditMesh *weights_kept;
    const SkeletonWeightsStroke *weights_stroked;
    const unsigned int *weights_welds;
    const R2dSkeletonWeightsWork *weights_work;
    const float *mesh_line;
    const unsigned int *pose_shown;
    const R2dSkeletonBonesSet *drag_set;
    const char *slider_text;
    const char (*tint_words)[R2D_SKELETON_FIELD_BYTES];
    const Reddo2dPoseValues *vertices_pressed;
    const unsigned char *weights_bone_at;
    const R2dSkeletonWeightsMesh *weights_meshes;
    const char (*weights_other_names)[REDDO2D_CHAIN_BYTES];
    const R2dSkeletonWeightsRow *weights_rows;
} SkeletonState;

// The records, each through a pointer that can write. A module that changes a record gets this one from its caller, and
// a module that only reads gets none
typedef struct
{
    Reddo2dEditMesh *mesh_step;
    GraphStore *graph_store;
    R2dSkeletonTakeKept *adjust_kept;
    SkeletonBone *bone;
    R2dSkeletonBoneFact *bone_keys;
    unsigned int *bone_keys_count;
    char *bone_length;
    char (*bone_lengths)[R2D_SKELETON_FIELD_BYTES];
    R2dSkeletonBoneLook *bone_looks;
    R2dSkeletonBonesSet *bone_set;
    R2dSkeletonPickedDrag *bones;
    Reddo2dEditVertices *bones_vertices;
    SheetBoxEdge *box_edge;
    R2dSkeletonCamera *camera;
    Reddo2dEditChain *chain;
    SkeletonChanges *changes;
    SkeletonChoose *choose;
    R2dSkeletonClipboard *clipboard;
    BoneColor *color;
    char *color_text;
    SkeletonCompensate *compensate;
    Reddo2dEditVertices *compensate_made;
    SkeletonConstraint *constraint;
    R2dSkeletonConstraintPicks *constraint_picks;
    R2dSkeletonConstraintPicks *constraint_picks_last;
    ConstraintCopied *copied;
    int *cursor_held;
    unsigned long long *cursor_line;
    R2dSkeletonCurveDrag *curve_drag;
    SkeletonDeform *deform;
    Reddo2dEditVertices *deform_taken;
    SkeletonSheet *dopesheet;
    SkeletonDrag *drag;
    R2dSkeletonBonesSet *drag_set;
    SkeletonDrawn *drawn;
    SkeletonEvent *event;
    FavorSlider *favor;
    SkeletonField *field;
    unsigned int *files_browsing;
    R2dSkeletonGhost *ghost_list;
    SkeletonGhosts *ghosts;
    R2dSkeletonGhost *ghosts_spare;
    R2dSkeletonGlide *glide;
    SkeletonGraph *graph;
    SkeletonHandles *handles;
    SkeletonHidden *hidden;
    SkeletonHighlight *highlight;
    SkeletonSharp *sharp;
    SkeletonInherit *inherit;
    SkeletonKeyPicks *key_picks;
    R2dSkeletonTake *keys_take;
    unsigned int *keys_under;
    float *mesh_borders;
    SkeletonMeshEdit *mesh_edit;
    float *mesh_line;
    Reddo2dEditMesh *mesh_made;
    Reddo2dEditMesh *mesh_text;
    SkeletonMetrics *metrics;
    SkeletonProblems *problems;
    SkeletonPathNew *new;
    R2dSkeletonTakeKept *offset_kept;
    R2dSkeletonTag *options_tags;
    SkeletonOrigin *origin;
    SkeletonOutline *outline;
    R2dSkeletonPanesShown *panes;
    unsigned int *parent_count;
    char (*parent_names)[REDDO2D_CHAIN_BYTES];
    Reddo2dEditVertices *paths_made;
    unsigned int *paths_sources;
    Reddo2dEditVertices *paths_taken;
    R2dSkeletonPhysics *physics;
    SkeletonPicked *picked;
    SkeletonPicks *picks;
    SkeletonPicture *picture;
    Color *picture_pixels;
    SkeletonPlay *play;
    SkeletonPlayback *playback;
    unsigned int *pose_shown;
    SkeletonPosition *position;
    SkeletonPreview *preview;
    SkeletonRegionDrag *region_drag;
    SkeletonReplace *replace;
    SkeletonRowSets *row_sets;
    unsigned int *rows_staying;
    SkeletonSelects *selects;
    R2dSkeletonSeparate *separate;
    SkeletonSequence *sequence;
    SkeletonShape *shape;
    SheetDrag *sheet_drag;
    R2dSkeletonKeySelected *sheet_selected;
    SkeletonSkins *skins;
    char *slider_text;
    SkeletonSlot *slot;
    Reddo2dEditVertices *slot_vertices;
    SkeletonSoft *soft;
    R2dSkeletonSplitPane *split;
    char *split_text;
    unsigned int *sync_count;
    unsigned long long *sync_curves;
    unsigned int *tab_count;
    char (*tabs)[NAME_MAX_LEN];
    SkeletonTimeline *timeline;
    SkeletonTint *tint;
    char (*tint_words)[R2D_SKELETON_FIELD_BYTES];
    R2dSkeletonToastShown *toast;
    SkeletonTools *tools;
    SkeletonTransforms *transforms;
    Reddo2dEditDrag *transforms_alone;
    R2dSkeletonVertexOrder *transforms_order;
    R2dSkeletonBonesSet *transforms_set;
    Reddo2dEditVertices *transforms_vertices;
    SkeletonTree *tree;
    SkeletonTreeEdit *tree_edit;
    unsigned int *twins;
    SkeletonValues *values;
    R2dSkeletonBonesSet *values_set;
    SkeletonVertexDrag *vertex_drag;
    R2dSkeletonVertexWrite *vertex_write;
    Reddo2dPoseValues *vertices_pressed;
    Reddo2dEditVertices *vertices_taken;
    SkeletonViewport *viewport;
    SkeletonVisible *visible;
    SkeletonWeights *weights;
    unsigned char *weights_bone_at;
    Reddo2dEditWeights *weights_copied;
    char (*weights_copied_names)[REDDO2D_CHAIN_BYTES];
    unsigned long long *weights_copied_picks;
    unsigned int *weights_copies;
    Reddo2dEditMesh *weights_kept;
    int *weights_leads;
    unsigned int *weights_lines;
    unsigned int *weights_lock_count;
    R2dSkeletonWeightsLock *weights_locks;
    Reddo2dEditWeights *weights_made;
    R2dSkeletonWeightsMesh *weights_meshes;
    char (*weights_names)[REDDO2D_CHAIN_BYTES];
    Reddo2dEditWeights *weights_other;
    char (*weights_other_names)[REDDO2D_CHAIN_BYTES];
    SkeletonWeightsOthers *weights_others;
    R2dSkeletonWeightsRow *weights_rows;
    Reddo2dEditVertices *weights_set;
    Reddo2dEditVertices *weights_set_made;
    SkeletonWeightsStroke *weights_stroked;
    Reddo2dEditWeights *weights_table;
    SkeletonWeightsTool *weights_tool;
    unsigned int *weights_welds;
    R2dSkeletonWeightsWork *weights_work;
    R2dSkeletonWires *wires;
} SkeletonOwn;

#endif
