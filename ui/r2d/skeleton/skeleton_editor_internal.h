// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// skeleton_editor_internal.h: the state of the skeleton editor, which its ten files share. The reads of the store
// are in skeleton_editor.c, the drag is in skeleton_editor_drag.c, and the read of the text and the tree are in
// skeleton_editor_tree.c. The mode and the play are in skeleton_editor_play.c, and the Dopesheet is in
// skeleton_editor_sheet.c. The edits of its keys are in skeleton_editor_keys.c. The pose of animate mode, its changes
// and its key buttons are in skeleton_editor_pose.c.
//
// The rows of the Graph are in skeleton_editor_graph.c, and the box of its plot and its calls are in
// skeleton_editor_plot.c. The edits of the keys of the plot are in skeleton_editor_curve.c
#ifndef R2D_SKELETON_EDITOR_INTERNAL_H
#define R2D_SKELETON_EDITOR_INTERNAL_H
#include "skeleton_editor.h"

#include "../../../includes/editor/document.h"

// The name of a key of the active animation. The line of its statement from 1 comes first. Then come its record,
// its timeline and its frame in one number. The name finds the key again after an edit moves its line
typedef struct
{
    unsigned int line;
    unsigned long long name;
} SkeletonEditorKeyName;

// The editor on show. It holds the key of the view on show, and the whole path of its file. The path names its sheet
// in the store of the servers. It holds the head of the sheet that it last read, with puts of 0 where it read none.
// Then it holds the count of every put at that read.
//
// Then come the frame on show and its bones, and the tool and the axes that the main toolbar picks. Then come the rows
// of the tree and their count.
//
// Last come the mode, the active animation, the frame on show from its first frame, the way of the play, and the loop.
// The time of the next frame of the play follows.
//
// The Dopesheet ends the record: its rows and their count, and its keys and their count. Then come the whole names of
// the expanded records and their count. The first row on show follows, then the serial of the text at
// the last read of the rows.
//
// The selection ends the record: the lines of the statements of its keys, sorted, and their count. Then the
// selection at the start of a box and its count. Then the row of the last press on a key or a name. Then come
// whether a box holds, and its corners.
//
// The keys end the record. The changes that no key holds come first. These are the local values of each bone and the
// bits of edit.h of the values that changed. Then come the count of the bones with a change and the frame of the
// changes.
//
// Then comes whether Auto Key is on. Then come the marks of the keys of the bones and their count, sorted. A mark is
// the bone, its frame and its tool in one number. Then come the names of the keys of the active animation and their
// count, in the order of their lines (skeleton_editor_sheet.c).
//
// Then come the pose bake of the changes and the frame that it drew. Then comes whether that frame shows in place of
// the frame of the store. The pose bake reads the text and the art once, and holds them until the changes go or the
// text changes (skeleton_editor_pose.c).
//
// The Graph ends the record. The view on show at the foot comes first. Then come the rows of the Graph, its keys and
// its points, each with its count, and the first row on show.
//
// Then comes the line of the cursor at the last read of the rows, from 1. The whole name of the record that the rows
// show follows. That name is empty, with `graph_each` 1, where the rows show each bone. Lock of Spine keeps that
// name. `locked` is 1 for each view at the foot while its lock holds.
//
// `graph_anchor` is the row of the curve of the last press on a key or a handle of the Graph. The filters of each view
// at the foot follow: the bits that their mask leaves out, and whether they are on. Then comes whether their menu is
// open (skeleton_editor_filter.c).
//
// The records of the Dopesheet follow: the line of the cursor at their last read, from 1, and the whole name of the
// record on show. Then come the whole name of the record of the selection and its kind of REDDO2D_SKELETON_*. Each
// name is empty, and the kind REDDO2D_NONE, for no record (skeleton_editor_sheet_rows.c). Last come whether Shift of
// Spine is on, and whether Offset is on (skeleton_editor_keys.c).
//
// Then come the curves whose dot is on, each as the whole name of its record and its mark, and their count. A mark
// is the timeline and the place of the curve in one number. Then come the box of the plot and whether Auto is on
// (skeleton_editor_graph.c).
//
// The hold of the plot by the right button ends the record. First comes whether it holds. Then come the box of the
// plot at the press and the place of the press. A place is a share of the plot, across from its left and up from its
// foot (skeleton_editor_plot.c). Last come whether a box of the plot holds, and its corners. They are the frame and the
// value of the press, then those of the pointer (skeleton_editor_curve.c)
typedef struct
{
    char key[NAME_MAX_LEN];
    char path[PATH_MAX_LEN];
    R2dSheetHead head;
    unsigned long long count;
    R2dSheetFrame frame;
    Reddo2dBakeBone bones[REDDO2D_BONES];
    Reddo2dBakeOutline outlines[REDDO2D_SLOTS];
    unsigned int outline_count;
    float outline_places[2u * R2D_SKELETON_OUTLINE_VERTICES];
    unsigned int tool;
    unsigned int tool_last;
    unsigned int axes;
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
    unsigned int seen;
    // the skins that a press on a skin icon opened, a bit for each place
    unsigned long long skins_opened;
    unsigned long long bones_shown[REDDO2D_POSE_BONE_WORDS];
    unsigned long long bones_viewed[REDDO2D_POSE_BONE_WORDS];
    unsigned long long constraints_shown[REDDO2D_POSE_CONSTRAINT_WORDS];
    int bones_skinned;
    unsigned int skin_plain;
    // The active skin, REDDO2D_NONE for none, and the count of the puts of the file that the pose bake read. Then
    // the group that the last press in the tree picked and its row, REDDO2D_NONE for none. Last come the `slot` that
    // the last press picked and its row, REDDO2D_NONE for none, and 1 for a press on its row under Draw Order
    unsigned int skin;
    unsigned long long posed_puts;
    unsigned int group_picked;
    unsigned int group_row;
    unsigned int slot_picked;
    unsigned int slot_row;
    int slot_drawn;
    // the event that the last press picked with its name and its row, REDDO2D_NONE for none
    unsigned int event_picked;
    char event_name[REDDO2D_CHAIN_BYTES];
    unsigned int event_row;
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
    unsigned int mode;
    R2dSheetSpan span;
    unsigned int at;
    int playing;
    int loop;
    unsigned long long due_ms;
    R2dSkeletonSheetRow sheet[R2D_SKELETON_EDITOR_SHEET_ROWS];
    unsigned int sheet_rows;
    R2dSkeletonSheetKey keys[R2D_SKELETON_EDITOR_SHEET_KEYS];
    unsigned int key_count;
    char expanded[R2D_SKELETON_EDITOR_EXPANDED][REDDO2D_CHAIN_BYTES];
    unsigned int expansions;
    unsigned int sheet_first;
    unsigned long long serial;
    unsigned int selection[R2D_SKELETON_EDITOR_SHEET_KEYS];
    unsigned int selections;
    unsigned int base[R2D_SKELETON_EDITOR_SHEET_KEYS];
    unsigned int bases;
    unsigned int anchor;
    int boxing;
    float box[4];
    float box_ends[2];
    unsigned long long box_moved_ms;
    int box_moved;
    float sheet_boxes[R2D_SKELETON_SHEET_BOXES][4];
    unsigned int sheet_box_count;
    Reddo2dPoseValues changes[REDDO2D_BONES];
    unsigned int changed[REDDO2D_BONES];
    unsigned int change_count;
    unsigned int change_at;
    // a count that grows as the changes of the bones do
    unsigned long long change_serial;
    // a count that grows with each read or pose of the frame on show
    unsigned long long pose_serial;
    int auto_key;
    // whether Pixels is on, 1 or 0
    int pixels;
    // the options of Compensation that are on, REDDO2D_COMPENSATE_* of edit.h
    unsigned int compensate;
    unsigned long long marks[R2D_SKELETON_EDITOR_SHEET_KEYS];
    unsigned int mark_count;
    SkeletonEditorKeyName names[R2D_SKELETON_EDITOR_SHEET_KEYS];
    unsigned int name_count;
    Reddo2dSheet pose_sheet;
    R2dSheetFrame posed_frame;
    // whether a frame is on show. A frame with no image has no width, and its bones and its outlines still show
    int framed;
    int posed;
    unsigned int tab;
    R2dSkeletonGraphRow graph[R2D_SKELETON_GRAPH_ROWS];
    unsigned int graph_rows;
    R2dSkeletonGraphKey graph_keys[R2D_SKELETON_GRAPH_KEYS];
    unsigned int graph_key_count;
    R2dSkeletonGraphPoint graph_points[R2D_SKELETON_GRAPH_POINTS];
    unsigned int graph_point_count;
    unsigned int graph_first;
    unsigned long long graph_line;
    char graph_record[REDDO2D_CHAIN_BYTES];
    int graph_each;
    int locked[R2D_SKELETON_EDITOR_FOOT];
    unsigned int graph_anchor;
    unsigned int filter_out[R2D_SKELETON_EDITOR_FOOT];
    int filtering[R2D_SKELETON_EDITOR_FOOT];
    int filter_open;
    unsigned long long sheet_line;
    char sheet_record[REDDO2D_CHAIN_BYTES];
    char sheet_selected[REDDO2D_CHAIN_BYTES];
    unsigned int sheet_selected_kind;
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
    float synced_plot[2];
    int field_open;
    unsigned int field;
    char field_text[R2D_SKELETON_FIELD_LONG];
    unsigned int field_length;
    int field_selected;
    unsigned int loop_ends[2];
    char shown_records[R2D_SKELETON_GRAPH_SHOWN][REDDO2D_CHAIN_BYTES];
    unsigned int shown_curves[R2D_SKELETON_GRAPH_SHOWN];
    unsigned int shown_count;
    float plot[4];
    int graph_auto;
    int plot_hold;
    float plot_held[4];
    float plot_pressed[2];
    int plot_boxing;
    float plot_box[4];
    unsigned int graph_axes_off;
    int graph_snap_off;
    int plot_snapped;
    float plot_snap;
    unsigned int graph_shape;
    unsigned long long bone_picks[R2D_SKELETON_PICK_WORDS];
    unsigned long long slot_picks[R2D_SKELETON_SLOT_WORDS];
    unsigned int slot_first;
    unsigned int pick_bones;
    unsigned long long pick_cursor;
    int bone_boxing;
    int box_adds;
    float bone_box[4];
    unsigned int shape;
    unsigned int shape_type;
    unsigned int shape_closed;
    unsigned int shape_constant;
    unsigned long long vertex_picks[REDDO2D_EDIT_VERTEX_WORDS];
    int path_editing;
    unsigned int path_tool;
} SkeletonEditor;

// the page of a frame that names the frame of the pose bake, past every page of a sheet
#define SKELETON_EDITOR_POSED_PAGE REDDO2D_PAGES
// the page of a frame that names the frame of the Preview, after the page of the pose bake
#define SKELETON_EDITOR_PREVIEW_PAGE (REDDO2D_PAGES + 1u)

// The Preview stepped at `now_ms`, and its frame drawn from the pose of its tracks. 1 where the frame changed
// (skeleton_editor_preview.c)
int skeleton_editor_previewed(unsigned long long now_ms);
// the time of the next step of the open Preview, 0 where it is not open (skeleton_editor_preview.c)
unsigned long long skeleton_editor_preview_deadline(void);
// the Preview closed with the view of its text, and its pose bake ended (skeleton_editor_preview.c)
void skeleton_editor_preview_closed(void);
// the drags of the title and of a slider of the Preview ended (skeleton_editor_preview.c)
void skeleton_editor_preview_released(void);
// A row of the frame of the Preview copied out, as r2d_skeleton_editor_row gives a row. 1, or 0 outside the frame
// (skeleton_editor_preview.c)
int skeleton_editor_preview_row(const WindowImageRowCfg *args);
// the Preview as the view shows it, into `shown` (skeleton_editor_preview.c)
void skeleton_editor_preview_shown(R2dSkeletonPreviewShown *shown);

// the axis of the bone timeline `timeline_` of a tool: 0 for both and for Rotate, 1 for X, and 2 for Y
#define SKELETON_EDITOR_AXIS(timeline_) (((timeline_) == REDDO2D_TIMELINE_ROTATE) ? 0u : (((timeline_) - 1u) % 3u))
_Static_assert((SKELETON_EDITOR_AXIS(REDDO2D_TIMELINE_TRANSLATE) == 0u) &&
                   (SKELETON_EDITOR_AXIS(REDDO2D_TIMELINE_TRANSLATE_Y) == 2u) &&
                   (SKELETON_EDITOR_AXIS(REDDO2D_TIMELINE_SCALE) == 0u) &&
                   (SKELETON_EDITOR_AXIS(REDDO2D_TIMELINE_SHEAR_X) == 1u) &&
                   (SKELETON_EDITOR_AXIS(REDDO2D_TIMELINE_SHEAR_Y) == 2u),
               "skeleton_editor_internal.h: the timelines of X and of Y follow the timeline of both");
// the mark of a key of the bone `bone_` at the frame `frame_` of the tool `tool_` and the axis `axis_`
#define SKELETON_EDITOR_MARK(bone_, frame_, tool_, axis_)                                                              \
    (((unsigned long long)(bone_) << 40u) | ((unsigned long long)(frame_) << 4u) |                                     \
     ((unsigned long long)(axis_) << 2u) | (unsigned long long)(tool_))
// The mark of a deform key of the attachment `attachment_` at the frame `frame_`. The top bit keeps it apart from the
// mark of each key of a bone
#define SKELETON_EDITOR_DEFORM_MARK(attachment_, frame_)                                                               \
    ((1ULL << 63u) | ((unsigned long long)(attachment_) << 40u) | ((unsigned long long)(frame_) << 2u))
// The mark of a color key of the `slot` `slot_` at the frame `frame_`, of the timeline `timeline_`. The bit under the
// top one keeps it apart from the other marks
#define SKELETON_EDITOR_SLOT_MARK(slot_, frame_, timeline_)                                                            \
    ((1ULL << 62u) | ((unsigned long long)(slot_) << 40u) | ((unsigned long long)(frame_) << 5u) |                     \
     (unsigned long long)(timeline_))
_Static_assert((REDDO2D_ATTACHMENTS < (1u << 22u)) && (REDDO2D_BONES < (1u << 22u)) && (REDDO2D_SLOTS < (1u << 22u)) &&
                   (REDDO2D_TIMELINE_RGB2 < (1u << 5u)),
               "skeleton_editor_internal.h: the marks of a path, of a bone and of a slot stand apart");

extern SkeletonEditor g_skeleton_editor;

// A read of the text of a view: `length` bytes of `text`, and the use of the skeleton that it holds, with its context
typedef struct
{
    const char *text;
    unsigned long long length;
    void (*use)(const Reddo2dSkeleton *skeleton, void *context);
    void *context;
} SkeletonEditorRead;

// A run of the text of a view that takes the place of some lines. First come the text of the view and its length. Then
// come the temporary cell of the run with the bytes in it, and the two ends of the lines. Then comes the line from 1
// that the cursor takes, 0 where the text does not change. Last is the step of undo of the run, one of VIEW_DRAG_*
typedef struct
{
    const char *text;
    unsigned long long length;
    char *cell;
    size_t bytes;
    Position ends[2];
    unsigned int line;
    unsigned int drag;
} SkeletonEditorRun;

// A press on the selection for a change of it. First come the skeleton and its pose. Then comes the bone or the
// attachment under the pointer, the other REDDO2D_NONE. Then come the line of its statement from 1, the tool, the axes,
// and the place of the press. With `alone` at 1, the bone takes the change alone. With `every` at 1, no selected bone
// carries another
typedef struct
{
    const Reddo2dSkeleton *skeleton;
    const Reddo2dPose *pose;
    unsigned int bone;
    unsigned int attachment;
    unsigned int line;
    unsigned int tool;
    unsigned int axes;
    float x;
    float y;
    int alone;
    int every;
} SkeletonEditorPress;

// The move of a drag of the one under the pointer: its drag, and its new values with the bits of those that change.
// Then come the reach and the keys of the move
typedef struct
{
    Reddo2dEditDrag *drag;
    const Reddo2dPoseValues *values;
    unsigned int changed;
    float grip;
    unsigned int keep;
} SkeletonEditorMove;

// A change of some bones: the line from 1 of the statement that keeps the cursor, and the count of the bones. Then come
// the place of each bone in the table, its values at the press and its new values. The bits of the values that change
// follow. Then come the changes of attachments with their count. Last comes the bone that each `slot` has at the press,
// NULL where each one keeps its bone
typedef struct
{
    unsigned int line;
    unsigned int count;
    unsigned int bones[REDDO2D_BONES];
    Reddo2dPoseValues from[REDDO2D_BONES];
    Reddo2dPoseValues values[REDDO2D_BONES];
    unsigned int changed[REDDO2D_BONES];
    unsigned int items;
    Reddo2dEditItem item[REDDO2D_SLOTS];
    const unsigned int *rode;
} SkeletonEditorBones;

// The skeleton of the text read into tables of a temporary cell, given to the use, and given back. 1 where the text
// reads, else 0 (skeleton_editor_tree.c)
int skeleton_editor_read(const SkeletonEditorRead *args);
// the rows of the tree read again from the text of the view on show (skeleton_editor_tree.c)
void skeleton_editor_tree_read(void);
// The rows read again where the text changed since their last read. An undo can give back a text that the store has,
// and no bake comes for it. 1 where the rows changed (skeleton_editor_tree.c)
int skeleton_editor_tree_followed(void);
// the sorted identities of the rows of the tree with a state to keep, in a temporary cell, NULL for none
typedef struct
{
    unsigned long long *ids;
    unsigned int count;
} SkeletonFolds;
// The closed rows of the tree on show taken before a read makes its rows again. With `hidden` at 1, they are the rows
// whose visibility dot is off. The put gives each new row its identity and its two states, and lists the rows on show.
// The end gives the cell back (skeleton_editor_fold.c)
SkeletonFolds skeleton_editor_folds_taken(unsigned int hidden);
void skeleton_editor_folds_put(const SkeletonFolds *folds, const SkeletonFolds *hidden);
void skeleton_editor_folds_ended(const SkeletonFolds *folds);
// the properties of each bone of `skeleton` read, as the text gives them (skeleton_editor_bone_keys.c)
void skeleton_editor_bone_keys_read(const Reddo2dSkeleton *skeleton);
// the properties of the bone of the cursor into `shown_out` (skeleton_editor_bone_keys.c)
void skeleton_editor_bone_keys_shown(R2dSkeletonBoneShown *shown_out);
// The value `word` for the key `key_word` of each selected bone, NULL to take the key out. `drag` is the step of undo,
// one of VIEW_DRAG_*. 1 where the text changed (skeleton_editor_bone_keys.c)
int skeleton_editor_bone_key_put(const char *key_word, const char *word, unsigned int drag);
// the look of each bone of the text, and their count (skeleton_editor_bone_keys.c)
unsigned int skeleton_editor_bone_looks(const R2dSkeletonBoneLook **looks_out);
// The open pane and the numbers of the picker into `shown_out`. They come from the bone `bone` or the `slot` `slot` on
// show. The next four are the digits for the field, their count, the typed digits put, and the end of a drag
// (skeleton_editor_bone_color.c)
void skeleton_editor_picker_shown(const R2dSkeletonBoneShown *bone, const R2dSkeletonSlotShown *slot,
                                  R2dSkeletonPickerShown *shown_out);
const char *skeleton_editor_bone_color_text(void);
unsigned int skeleton_editor_bone_color_digits(void);
int skeleton_editor_bone_color_typed(const char *text, unsigned long long length);
void skeleton_editor_bone_color_released(void);
// The state of Split into `shown_out`, and the text of its number for the field. The next three put typed digits, move
// the number up or down by one, and end the hold of the slider (skeleton_editor_bone_split.c)
void skeleton_editor_split_shown(R2dSkeletonSplitShown *shown_out);
const char *skeleton_editor_split_text(void);
void skeleton_editor_split_typed(const char *text, unsigned long long length);
void skeleton_editor_split_stepped(int up);
void skeleton_editor_split_released(void);
// the length of the bone `bone` in the text, 0 for a bone past the table (skeleton_editor_bone_keys.c)
float skeleton_editor_bone_length(unsigned int bone);
// The bone at the line `line` picked in the tree, with the cursor of the text of the view `key` on its statement. The
// rows follow the text before the next bake (skeleton_editor_bone_parent.c)
void skeleton_editor_bone_row_picked(const char *key, unsigned int line);
// 1 where Name or Select of the bone `bone` is on (skeleton_editor_bone_keys.c)
int skeleton_editor_bone_named(unsigned int bone);
int skeleton_editor_bone_selects(unsigned int bone);
// The text of the length of the bone of the cursor, NULL where no field shows it. The next two put a typed text and
// add `steps` to the length of each selected bone. 1 where the text changed (skeleton_editor_bone_keys.c)
const char *skeleton_editor_bone_length_text(void);
int skeleton_editor_bone_length_typed(const char *text, unsigned long long length);
int skeleton_editor_bone_length_stepped(float steps);
// the bones and the slots with a visibility dot in the state off, read from the rows of the tree
// (skeleton_editor_hide.c)
void skeleton_editor_hidden_read(void);
// 1 where the viewport shows the bone `bone`: the tree shows it, and its visibility dot is on (skeleton_editor_hide.c)
int skeleton_editor_bone_viewed(unsigned int bone);
// 1 where the visibility dot of a `slot` is off, or the viewport option hides the images (skeleton_editor_hide.c)
int skeleton_editor_slots_hidden(void);
// The attachments of the hidden slots taken out of `pose`, a pose for the viewport alone. It goes after the world, as a
// hidden path still moves its bones (skeleton_editor_hide.c)
void skeleton_editor_hidden_posed(Reddo2dPose *pose);
// A read of the text of the view: the text, the use of its skeleton, and the place of a press or a move. The keys and
// the grip of the press follow. The line of a row of the tree from 1 follows, then a key or a count of presses, and
// whether a drag begins. The line from 1 of the statement of the selected attachment that the read finds comes next. A
// vertex and an answer of the use come after it. With `finds` at 1, the read finds an image and selects nothing
typedef struct
{
    const char *text;
    unsigned int length;
    void (*use)(const Reddo2dSkeleton *skeleton, void *context);
    float x;
    float y;
    unsigned int keep;
    float grip;
    unsigned int line;
    unsigned int at;
    int begins;
    unsigned int found;
    unsigned int vertex;
    unsigned int answer;
    int finds;
} SkeletonVertexRead;

// The paste of `count` places onto the vertices `vertex` of the selection, x and y for each. With `world` at 1 they
// are places in the world, else on the bone of the `slot`
typedef struct
{
    const unsigned int *vertex;
    unsigned int count;
    const float *places;
    int world;
} SkeletonVertexPaste;

// The text of the view `key` read once for `read`, and its skeleton given to the use of the read
void skeleton_editor_vertices_each(const char *key, SkeletonVertexRead *read);
// The setup pose of `skeleton` in a temporary cell, NULL where the pool has no room. The caller gives it back
Reddo2dPose *skeleton_editor_vertices_posed(const Reddo2dSkeleton *skeleton);
// The attachment that the selected `slot` shows in `pose`, REDDO2D_NONE for none or for no selection
unsigned int skeleton_editor_vertices_shown(const Reddo2dSkeleton *skeleton, const Reddo2dPose *pose);
// The block of the attachment at the line `line` from 1, in the text of `read`, written with the vertices `made`. The
// next replace of the view takes it
void skeleton_editor_vertices_put(const SkeletonVertexRead *read, const Reddo2dSkeleton *skeleton,
                                  const Reddo2dEditVertices *made, unsigned int line);
// the bytes of the block of an attachment that a write puts at most
#define SKELETON_VERTEX_BLOCK_BYTES (256u * 1024u)
// the block of an attachment: its text and its length, its first line from 1, and the count of its lines
typedef struct
{
    const char *text;
    size_t length;
    unsigned int line;
    unsigned int lines;
} SkeletonBlock;
// The block `block` in the text of `read` kept on the write, with a new first line. `head` writes that line from the
// values of `args`. 1, or 0 where the line has no statement or the room is full (skeleton_editor_shape_keys.c)
int skeleton_editor_block_headed(const SkeletonVertexRead *read, const SkeletonBlock *block,
                                 int (*head)(const Reddo2dEditCfg *args), const Reddo2dEditCfg *args);
// The `lines` lines from the line `line`, from 1, of the text of `read` that the write of `out` replaces, kept on the
// write of a block (skeleton_editor_vertices.c)
void skeleton_editor_vertices_span_kept(const SkeletonVertexRead *read, unsigned int line, unsigned int lines,
                                        const VerbaLinea *out);
// the line over the room of the write of a block
VerbaLinea skeleton_editor_vertices_write_over(void);
// the write of a block emptied before a read that can put one
void skeleton_editor_vertices_write_emptied(void);
// the vertices of the drag, which a write that holds no drag can take for its own work
Reddo2dEditVertices *skeleton_editor_vertices_made(void);
// The block of the path at the line `line` from 1, in the text of `read`, written with the vertices `made`. Its first
// line takes the key `key` of R2D_SKELETON_SHAPE_* at the value that `made` holds. The next replace of the view takes
// it
void skeleton_editor_vertices_keyed_put(const SkeletonVertexRead *read, const Reddo2dSkeleton *skeleton,
                                        const Reddo2dEditVertices *made, unsigned int line, unsigned int key);
// The text of the view `key` replaced by the last block that a write put, as the step of undo `drag`. The cursor then
// goes to the first line of the block. 1 where the text changed
int skeleton_editor_vertices_replaced(const char *key, unsigned int drag);
// A drag of the selected vertices begun at `x`, `y`, from the text of the view `key`. Its first move joins the last
// write of the view in one step of undo
void skeleton_editor_vertices_grabbed(const char *key, float x, float y);
// A box of Edit Path ended at the release, with its corners in `box`. The vertices of the path in the box join the
// selection, and with `adds` at 0 they become the whole selection. 1 where Edit Path takes the box
// (skeleton_editor_paths.c)
int skeleton_editor_paths_boxed(const float *box, int adds);
// New begun on the path of the selection in the view `key`, with each vertex deleted (skeleton_editor_paths_new.c)
void skeleton_editor_paths_new_begun(const char *key);
// New ended, and the editor drops a knot that it holds alone
void skeleton_editor_paths_new_ended(void);
// A press of New, with the R2D_SKELETON_PATH_* answer of r2d_skeleton_paths_pressed
unsigned int skeleton_editor_paths_new_pressed(const R2dSkeletonEditorCfg *args);
// 1 while a press of New holds the handles of its knot
int skeleton_editor_paths_new_held(void);
// The handles of the new knot pulled to `x`, `y` in the view `key`. 1 where the view shows a change
int skeleton_editor_paths_new_dragged(const char *key, float x, float y);
// the pull of the handles of the new knot ended
void skeleton_editor_paths_new_released(void);
// the path of New put into `shown`, while New is the tool of Edit Path
void skeleton_editor_paths_new_shown(R2dSkeletonEditorShown *shown);

// The selected path, `boundingbox` or clip ended, with its vertices (skeleton_editor_vertices.c)
void skeleton_editor_shape_cleared(void);
// The selection followed in `skeleton`: the attachment that its `slot` shows. A `slot` that shows no path,
// `boundingbox` or clip ends the selection
void skeleton_editor_shape_followed(const Reddo2dSkeleton *skeleton);
// The drag of the region `attachment` of `skeleton` with the tool of the toolbar begun at `x`, `y`. 1, or 0 in animate
// mode or with a tool that takes no region (skeleton_editor_region.c). The next four are in that file too
int skeleton_editor_region_grabbed(const Reddo2dSkeleton *skeleton, const Reddo2dPose *pose, unsigned int attachment,
                                   float x, float y);
// 1 while a press holds a drag of a region
int skeleton_editor_region_held(void);
// that region moved to the place of `args`, as a write of its statement. 1 where the text changed
int skeleton_editor_region_dragged(const R2dSkeletonEditorCfg *args);
// the drag of a region ended
void skeleton_editor_region_released(void);
// The `slot` whose region or mesh shows its image at `x`, `y`, the last in the draw order first. REDDO2D_NONE for none
unsigned int skeleton_editor_image_found(const Reddo2dSkeleton *skeleton, const Reddo2dPose *pose, float x, float y);
// 1 while a press holds a drag of vertices
int skeleton_editor_vertices_held(void);
// The drag of vertices moved to `x`, `y` in the units of the pose, with the keys `keep` of edit.h. The block of the
// attachment takes the new vertices. 1 where the text changed
int skeleton_editor_vertices_dragged(const char *key, float x, float y, unsigned int keep);
// The tool `tool` on the vertices of the selected attachment, as a drag from `press` to `place`. Both count from
// the origin of the tool, along x and y of the pose. With `continues` at 1, the drag goes on from its first press. 1
// where the attachment changed
int skeleton_editor_vertices_tool_moved(const char *key, unsigned int tool, const float *press, const float *place,
                                        int continues);
// the drag of vertices ended
void skeleton_editor_vertices_released(void);
// The numbers of the attachment with vertices of the `slot` `slot` into `drag`, as those of a bone on the bone of the
// `slot`. The bits of `picks` name the selected vertices, and NULL stands for none. 1, or 0 where the `slot` shows no
// such attachment, or where the mode moves none (skeleton_editor_vertices_values.c)
int skeleton_editor_vertices_numbered(const Reddo2dSkeleton *skeleton, const Reddo2dPose *pose, unsigned int slot,
                                      const unsigned long long *picks, Reddo2dEditDrag *drag);
// The new numbers `to` of `tool` put on that attachment, whose numbers are in `from`. With `continues` at 1, the change
// is from the numbers of the first call of a drag. 1 where the attachment changed (skeleton_editor_vertices_values.c)
int skeleton_editor_vertices_number_put(const char *key, unsigned int tool, const Reddo2dEditDrag *from,
                                        const Reddo2dPoseValues *to, int continues);
// The place of the origin of Rotate and Scale on the vertices of the selection, two numbers in the units of the pose.
// NULL with another tool, with no attachment as the selection, or in Edit Path and Edit Mesh (skeleton_editor_origin.c)
const float *skeleton_editor_origin(void);
// the origin that a drag of the crosshair gave the selection, or NULL for the centroid (skeleton_editor_origin.c)
const float *skeleton_editor_origin_given(void);
// 1 where the pointer is on the crosshair or a press holds it (skeleton_editor_origin.c)
int skeleton_editor_origin_circled(void);
// 1 while a press holds the crosshair (skeleton_editor_origin.c)
int skeleton_editor_origin_held(void);
// the crosshair dragged to `x`, `y`, or to a vertex of the selection inside `grip` of it (skeleton_editor_origin.c)
void skeleton_editor_origin_dragged(float x, float y, float grip);
// the press on the crosshair ended, and the origin put back at the centroid (skeleton_editor_origin.c)
void skeleton_editor_origin_released(void);
void skeleton_editor_origin_dropped(void);
// The frame on show and its bones read from the store. In animate mode it is the frame of the active animation, and
// else the frame of the setup pose. None where the sheet has no such frame (skeleton_editor.c)
void skeleton_editor_frame_read(void);
// The active animation found again by its name in a new sheet, at the same frame where it has one. None where the
// sheet has no animation of the name (skeleton_editor_play.c)
void skeleton_editor_span_found(void);
// The play moved on by the frames that are due at the time `now_ms`. 1 where the frame on show changed
// (skeleton_editor_play.c)
int skeleton_editor_advanced(unsigned long long now_ms);
// The rows of the Dopesheet of the active animation read again from the text of the view on show. None where no
// animation is active (skeleton_editor_sheet.c)
void skeleton_editor_sheet_read(void);
// The rows of the Dopesheet read again where the text of the view on show changed since their last read. 1 where this
// call read them again (skeleton_editor_sheet.c)
int skeleton_editor_sheet_followed(void);
// 1 where a key of the active animation has its statement at `line`, from a binary search (skeleton_editor_sheet.c)
int skeleton_editor_line_named(unsigned int line);
// the line of the cursor of the view on show, from 1, and 0 where it has none (skeleton_editor_graph.c)
unsigned long long skeleton_editor_cursor_line(void);
// The call with `held` 1 reads that line once, and each caller takes it until the call with `held` 0. Each other read
// of the line waits for the ring of the texts (skeleton_editor_graph.c)
void skeleton_editor_cursor_hold(int held);
// The place of the bone, `slot` or constraint of `skeleton` whose statement is at `line`. REDDO2D_NONE where no
// record has its statement there (skeleton_editor_sheet_rows.c)
unsigned int skeleton_editor_statement_found(const Reddo2dSkeleton *skeleton, unsigned long long line);
// The selection and the record on show of the Dopesheet found from the cursor of the text in `skeleton`, before the
// read of its rows (skeleton_editor_sheet_rows.c)
void skeleton_editor_sheet_target_found(const Reddo2dSkeleton *skeleton);
// 1 where the Dopesheet shows the key `key`. Its record shows, and the filters of the Dopesheet show at least one curve
// of its timeline (skeleton_editor_sheet_rows.c)
int skeleton_editor_sheet_key_kept(const Reddo2dSkeleton *skeleton, const Reddo2dKey *key);
// The rows of the Dopesheet read again where the cursor moved to another line that holds no key, while the Dopesheet
// is on show. 1 where this call read them again (skeleton_editor_sheet_rows.c)
int skeleton_editor_sheet_tracked(void);
// the view on show at the foot, R2D_SKELETON_EDITOR_DOPESHEET or R2D_SKELETON_EDITOR_GRAPH (skeleton_editor_rows.c)
unsigned int skeleton_editor_foot(void);
// the rows of the view on show at the foot read again from the text (skeleton_editor_rows.c)
void skeleton_editor_foot_read(void);
// the place in the animations of `skeleton` of the active animation, REDDO2D_NONE where the text has none of its name
// (skeleton_editor_sheet.c)
unsigned int skeleton_editor_animation_found(const Reddo2dSkeleton *skeleton);
// 1 where the selection holds the key whose statement is at `line` from 1, else 0 (skeleton_editor_keys.c)
int skeleton_editor_key_selected(unsigned int line);
// 1 where the `count` sorted lines of `table` hold `line`, from a binary search, else 0 (skeleton_editor_keys.c)
int skeleton_editor_line_held(const unsigned int *table, unsigned int count, unsigned int line);
// The `count` lines of `table` sorted once and kept once each. The answer is the count kept, 0 where the sort has no
// room (skeleton_editor_keys.c)
unsigned int skeleton_editor_lines_sorted(unsigned int *table, unsigned int count);
// The lines of the selection sorted once and kept once each. Then each key of the Dopesheet and of the Graph stands
// selected where the selection holds its line (skeleton_editor_keys.c)
void skeleton_editor_selection_sorted(void);
// The key whose statement is at `line` chosen. Without `adds`, a key outside the selection becomes the whole selection.
// With `adds`, the key joins the selection, or leaves it where the selection holds it (skeleton_editor_keys.c)
void skeleton_editor_line_chosen(unsigned int line, int adds);

// the bytes of the body of an animation that a key edit takes
#define SKELETON_KEYS_BODY (1u << 16u)

// The take of a key edit: the keys of the body of the active animation and their count, and the body. Then the bytes
// of the body and the bytes of each new key after them, and their length. Then the fps of the skeleton, the least time
// of a selected key, and the lines of the body in the text now.
//
// The drag of the Dopesheet ends the record: the frame of its press and the shift of its last write. Then whether it
// holds, whether it wrote, whether it copies, and whether its last write carried the keys after it. Then whether its
// last write used Offset, and whether Offset changed the keys since the press. Last, 1 for each key that Shift
// carries with the drag
typedef struct
{
    Reddo2dDopesheetEntry entries[R2D_SKELETON_EDITOR_SHEET_KEYS];
    unsigned int count;
    Reddo2dDopesheetBody body;
    char text[SKELETON_KEYS_BODY];
    unsigned int length;
    double fps;
    double least;
    unsigned int lines;
    float place;
    double shift;
    int held;
    int written;
    int copies;
    int carries;
    int offsets;
    int wrapped;
    unsigned char carried[R2D_SKELETON_EDITOR_SHEET_KEYS];
} SkeletonKeysTake;

// The tables that a trace of the Graph fills: its rows, its keys and its points, each with its count
typedef struct
{
    R2dSkeletonGraphRow *rows;
    unsigned int *rows_count;
    R2dSkeletonGraphKey *keys;
    unsigned int *key_count;
    R2dSkeletonGraphPoint *points;
    unsigned int *point_count;
} SkeletonGraphOut;

// Each curve of each bone, slot and constraint of the animation `animation` of `skeleton` traced into `out`, as the
// Graph traces its curves. A full table keeps what fits (skeleton_editor_graph.c)
void skeleton_editor_graph_traced(const Reddo2dSkeleton *skeleton, unsigned int animation, const SkeletonGraphOut *out);
// Each row of a curve of the Graph given the points of the same curve in the store: their place and their count.
// A store of another animation gives none (skeleton_editor_buttons.c)
void skeleton_editor_store_matched(void);
// the points of the curves in the store, and whether the store holds (skeleton_editor_buttons.c)
const R2dSkeletonGraphPoint *skeleton_editor_store_points(void);
int skeleton_editor_store_held(void);
// The box of the plot moved to the frame `frame` and the value `value`. The selection is the selection at the start
// of the box, and each key of a curve on show that the box holds (skeleton_editor_plot.c)
void skeleton_editor_plot_swept(float frame, float value);

// The place of the key of the take `take` whose statement is at `line` from 1, REDDO2D_NONE where none is. The keys
// of a take stand in the order of their lines, and a binary search finds one (skeleton_editor_curve.c)
unsigned int skeleton_editor_entry_found(const SkeletonKeysTake *take, unsigned int line);
// The column at the left edge of the Dopesheet and the count of columns across it, each kept inside the frames of the
// animation (skeleton_editor_sheet_view.c)
void skeleton_editor_sheet_viewed(float *from_out, float *across_out);
// The columns of the Dopesheet moved so that the frame on show stands at its left edge where it stands outside them.
// Only while Current is on (skeleton_editor_sheet_view.c)
void skeleton_editor_sheet_current_kept(void);
// 1 where the view setting `at` of the Dopesheet is on, R2D_SKELETON_SETTING_*. The editor keeps the settings that
// differ from their first state (skeleton_editor_sheet_view.c)
int skeleton_editor_setting_on(unsigned int at);
// 1 where the bone `bone` is active and so shows in the viewport, the Dopesheet and the Graph. The read of the tree
// finds the active bones (skeleton_editor_tree.c)
int skeleton_editor_bone_shown(unsigned int bone);
// 1 where the active skin shows the key `key`. A key of a bone shows where the bone is active. A deform key shows where
// its skin is `default` or the active skin, or where Show all skin attachments is on. Each other key shows
// (skeleton_editor_tree.c)
int skeleton_editor_active_kept(const Reddo2dSkeleton *skeleton, const Reddo2dKey *key);
// While Sync is on, the columns of the Dopesheet and the frames of the plot of the Graph agree. A change of the plot
// since the last call moves the columns, and then the plot takes the columns (skeleton_editor_sheet_view.c)
void skeleton_editor_sync_viewed(void);
// 1 where Sync of the Dopesheet is on (skeleton_editor_sync.c)
int skeleton_editor_synced(void);
// The table of the curves on show in the Graph, made from its rows and sorted once (skeleton_editor_sync.c)
void skeleton_editor_sync_found(const Reddo2dSkeleton *skeleton);
// 1 where the Graph shows a curve of the timeline `timeline` of the record at `target`, or where Sync is off
// (skeleton_editor_sync.c)
int skeleton_editor_sync_kept(unsigned int target, unsigned int timeline);
// the order of two words of 64 bits, -1, 0 or 1 (skeleton_editor_sheet.c)
int skeleton_editor_word_order(const void *left, const void *right);
// The ends of the loop range into `start_out` and `end_out`, and 1 where it has both and the start is before the end.
// Else 0, with the first frame and the last (skeleton_editor_fields.c)
int skeleton_editor_loop_range(unsigned int *start_out, unsigned int *end_out);
// 1 where a drag of the Favor slider holds, else 0 (skeleton_editor_favor.c)
int skeleton_editor_favor_held(void);
// the drag of the Favor slider ended, with the slider at its place (skeleton_editor_favor.c)
void skeleton_editor_favor_released(void);
// The mode of the Favor slider, R2D_SKELETON_FAVOR_*, and its place, 0 at its middle where it holds no keys
// (skeleton_editor_favor.c)
unsigned int skeleton_editor_favor_mode(void);
float skeleton_editor_favor_place(void);

// the one take of the key edits (skeleton_editor_keys.c)
SkeletonKeysTake *skeleton_editor_keys_take(void);
// The take of the body of the active animation from the text of the view on show. Each key with a line of the
// selection stands selected in the take. 1, or 0 where the selection is empty or the text does not read
// (skeleton_editor_keys.c)
int skeleton_editor_keys_taken(void);
// The take of the whole body of the active animation, with each key as the selection holds it. 1, or 0 where no
// animation is active or the text does not read (skeleton_editor_keys.c)
int skeleton_editor_keys_whole_taken(void);
// Shift of Spine: each key of the take outside the selection, after the first selected key of its timeline, gets
// its mark in `carried`. Other keys lose the mark
void skeleton_editor_keys_carry_found(void);
// The keys with the mark in `carried` move with the drag where `carries` is 1, and stay where it is 0. A write keeps
// them out of the selection
void skeleton_editor_keys_carry_put(int carries);
// The keys of the take kept at the press of a drag, for Offset (skeleton_editor_offset.c)
void skeleton_editor_offset_kept(void);
// The take given back its keys of the press, where Offset changed them
void skeleton_editor_offset_restored(void);
// Offset of Spine on the take: the selected keys moved `shift` seconds inside the loop of the animation. A write with
// no shift then puts them into the text. 1, or 0 where the keys or the text have no room
int skeleton_editor_offset_wrapped(double shift);
// The keys of the take written with no shift over the body in the text, as the step of undo `drag`. The cursor of the
// view then goes back to its line. Where it is after the body, it moves by the lines that the body gained or lost. 1
// where the text changed (skeleton_editor_keys.c)
int skeleton_editor_keys_placed_written(unsigned int drag);
// Adjust of Spine for the move `set` of a drag in animate mode. The selected keys of the timeline of the tool on each
// bone take the change of that bone. The body goes into the text as
// the step of undo `drag`. 1 where the text changed. 0 where Adjust is off, the tool is Shear, or no selected key
// is on that timeline (skeleton_editor_adjust.c)
int skeleton_editor_adjusted(const SkeletonEditorBones *set, unsigned int drag);
// The keys of the take written by `write` with the selected keys `shift` seconds on, over the body in the text. `drag`
// is the step of undo of the replace. 1 where the text changed. Then the selection holds the new lines of the selected
// keys, and the Dopesheet and the Graph read again (skeleton_editor_keys.c)
int skeleton_editor_keys_written(unsigned int write, double shift, unsigned int drag);
// The selected keys of the take scaled in time by `factor` from the time `pivot`, written as
// skeleton_editor_keys_written writes them. 1 where the text changed (skeleton_editor_keys.c)
int skeleton_editor_keys_scaled(double pivot, double factor, unsigned int drag);
// The cursor of the text put back after a write of a drag of the Graph. It goes to the new line of the key that it was
// on, or keeps its place against the body. Thus the Graph keeps its record. None where no drag of the Graph holds
// (skeleton_editor_curve.c)
void skeleton_editor_curve_cursor_kept(void);
// the drag and the box of the keys of the Graph ended (skeleton_editor_curve.c)
void skeleton_editor_curve_released(void);
// 1 where a drag of the keys of the Graph holds, else 0 (skeleton_editor_curve.c)
int skeleton_editor_curve_held(void);
// the drag of the keys and the box of the Dopesheet ended (skeleton_editor_keys.c)
void skeleton_editor_keys_released(unsigned long long now_ms);
// The box of the drag kept where its release at `now_ms` comes a pause after its last move (skeleton_editor_box.c)
void skeleton_editor_box_kept(unsigned long long now_ms);
// 1 while a drag of an edge of a kept box holds (skeleton_editor_box.c)
int skeleton_editor_box_edge_held(void);
// The selected keys scaled by the edge of the drag at the frame `place`, by whole frames unless `free`. 1 where the
// text changed (skeleton_editor_box.c)
int skeleton_editor_box_edge_moved(float place, int free);
// the drag of an edge ended, and each kept box scaled as the keys were (skeleton_editor_box.c)
void skeleton_editor_box_edge_released(void);
// The keys of the timelines whose bits `timelines` holds for each bone, at the frame on show, written into the body of
// the active animation. Where `lines` is not NULL, its `lines_count` sorted lines of keys give the timelines. The
// values are those of the pose at that frame, with its changes. `drag` is the step of undo of the replace. 1 where the
// text changed (skeleton_editor_pose.c)
int skeleton_editor_keys_put(unsigned int *timelines, const unsigned int *lines, unsigned int lines_count,
                             unsigned int drag);
// The viewport posed again after a move of a deform. Auto Key keys each deform first, with the step of undo `drag`. 1
// where the text changed (skeleton_editor_pose.c)
int skeleton_editor_deform_automatic(unsigned int drag);
// Each attachment and each color of a `slot`, and each inherit of a bone, that waits for a key takes it. The key
// goes at the frame on show, with the step of undo `drag`. 1 where the text changed (skeleton_editor_pose.c)
int skeleton_editor_visible_key(unsigned int drag);
// the `slot` of each attachment of `skeleton` read, and the attachment of each `slot` in its setup pose
// (skeleton_editor_visible.c)
void skeleton_editor_visible_setup(const Reddo2dSkeleton *skeleton);
// the attachment keys of the animation `animation` of `skeleton` read (skeleton_editor_visible.c)
void skeleton_editor_visible_keys(const Reddo2dSkeleton *skeleton, unsigned int animation);
// The paperclip icons of the attachments in the tree, and the key buttons of the slots and of the bones. They go
// after the key buttons of the deforms (skeleton_editor_visible.c)
void skeleton_editor_visible_states(void);
// 1 where the attachment of a `slot` has a change that no key holds, and each such change lost
// (skeleton_editor_visible.c)
int skeleton_editor_visible_held(void);
void skeleton_editor_visible_cleared(void);
// the changes of the attachments put into the slots of `pose` (skeleton_editor_visible.c)
void skeleton_editor_visible_posed(Reddo2dPose *pose);
// each change of an attachment then takes a key at the next put of keys (skeleton_editor_visible.c)
void skeleton_editor_visible_keying(void);
// The keys of the attachments that wait for the put into the take `take`, and 1 into `any` where there is one. 1, or 0
// where the take has no room (skeleton_editor_visible.c)
int skeleton_editor_visible_put(const Reddo2dSkeleton *skeleton, unsigned int animation, SkeletonKeysTake *take,
                                unsigned int *any);
// The put of keys ended. The changes that it keyed go where `written` is 1 (skeleton_editor_visible.c)
void skeleton_editor_visible_keyed(int written);
// The value `word` for the key `key_word` of the statement of the `slot` `slot` in the text of the view `key`, NULL to
// take the key out. `drag` is the step of undo. 1 where the text changed (skeleton_editor_visible.c)
int skeleton_editor_slot_word_put(const char *key, unsigned int slot, const char *key_word, const char *word,
                                  unsigned int drag);
// The same for the statement at the line `line` from 1 of that text (skeleton_editor_visible.c)
int skeleton_editor_line_word_put(const char *key, unsigned int line, const char *key_word, const char *word,
                                  unsigned int drag);
// The statement of a new event put into the text of the view `key`. The answer is its line, 0 for none
// (skeleton_editor_skin.c)
unsigned int skeleton_editor_event_written(const char *key);
// The properties of the picked event into `shown_out` (skeleton_editor_event.c). The next calls are in that file too
void skeleton_editor_event_shown(R2dSkeletonEventShown *shown_out);
// The text of the field `field` of the picked event, NULL where it takes no change. The two calls after it put the text
// of the open field, and step its number. Each gives 1 where the text of the view changed
const char *skeleton_editor_event_text(unsigned int field);
int skeleton_editor_event_typed(unsigned int field, const char *text, unsigned long long length);
int skeleton_editor_event_stepped(unsigned int field, float steps);
// The keys of the events of the animation `animation` of `skeleton` read
void skeleton_editor_event_keys(const Reddo2dSkeleton *skeleton, unsigned int animation);
// the state of the key button of each event in the tree
void skeleton_editor_event_states(void);
// 1 where an event has a change that no key holds, and those changes lost
int skeleton_editor_event_held(void);
void skeleton_editor_event_cleared(void);
// Each change then takes a key at the next put of keys. The next two put those keys and end the put, as the calls for
// the attachments do
void skeleton_editor_event_keying(void);
int skeleton_editor_event_put(const Reddo2dSkeleton *skeleton, unsigned int animation, SkeletonKeysTake *take,
                              unsigned int *any);
void skeleton_editor_event_keyed(int written);
// The name of each event with a key at the frame on show put on show, as a playback meets it at the time `now_ms`. The
// next one takes each name whose time ends, and gives 1 where one went. The last one gives the time that the first name
// ends, 0 for no name
void skeleton_editor_event_passed(unsigned long long now_ms);
int skeleton_editor_event_faded(unsigned long long now_ms);
unsigned long long skeleton_editor_event_deadline(void);
// 1 where the selected attachment can take a sequence, and so its rows show (skeleton_editor_sequence.c). The next
// calls are in that file too. They give the rows into `shown_out`, and do what the calls for the rows of a constraint
// do
int skeleton_editor_sequence_offered(void);
void skeleton_editor_sequence_shown(R2dSkeletonConstraintShown *shown_out);
const char *skeleton_editor_sequence_text(unsigned int at);
int skeleton_editor_sequence_typed(unsigned int at, const char *text, unsigned long long length);
int skeleton_editor_sequence_stepped(unsigned int at, float steps);
int skeleton_editor_sequence_pressed(unsigned int at, unsigned int word);
int skeleton_editor_sequence_key(unsigned int at);
// The changes of the sequences that no key holds put on `pose`. The next calls hold, clear and key those changes, as
// the calls for the constraints do
void skeleton_editor_sequence_posed(Reddo2dPose *pose);
int skeleton_editor_sequence_held(void);
void skeleton_editor_sequence_cleared(void);
void skeleton_editor_sequence_keying(void);
int skeleton_editor_sequence_put(const Reddo2dSkeleton *skeleton, unsigned int animation, SkeletonKeysTake *take,
                                 unsigned int *any);
void skeleton_editor_sequence_keyed(int written);
// The properties of the picked constraint into `shown_out` (skeleton_editor_constraint.c). The next calls are in that
// file too
void skeleton_editor_constraint_shown(R2dSkeletonConstraintShown *shown_out);
// The text of the number in the row `at`, NULL where it takes no change. The two calls after it put the text of the
// open field, and step the number. Each gives 1 where the text of the view changed
const char *skeleton_editor_constraint_text(unsigned int at);
int skeleton_editor_constraint_typed(unsigned int at, const char *text, unsigned long long length);
int skeleton_editor_constraint_stepped(unsigned int at, float steps);
// the changes that no key holds put on the values of the constraints of `pose`
void skeleton_editor_constraint_posed(Reddo2dPose *pose);
// what the pencil of the row `at` gives the constraint, one of R2D_SKELETON_CHOOSE_*, NONE for a row with no pencil
unsigned int skeleton_editor_constraint_choice(unsigned int at);
// 1 where the next press gives a path constraint its target
int skeleton_editor_constraint_path(void);
// The mode of the next press for a constraint, and the kind of a new one (skeleton_editor_choose.c). The next one ends
// the mode. The last one gives a bit for each kind that New can make for the selected bones
unsigned int skeleton_editor_choosing(void);
unsigned int skeleton_editor_choose_kind(void);
void skeleton_editor_choose_ended(void);
unsigned int skeleton_editor_choose_offered(void);
// 1 where a constraint has a change that no key holds, and those changes lost
int skeleton_editor_constraint_held(void);
void skeleton_editor_constraint_cleared(void);
// Each change then takes a key at the next put of keys. The next two put those keys and end the put, as the calls for
// the events do
void skeleton_editor_constraint_keying(void);
int skeleton_editor_constraint_put(const Reddo2dSkeleton *skeleton, unsigned int animation, SkeletonKeysTake *take,
                                   unsigned int *any);
void skeleton_editor_constraint_keyed(int written);
// A bit for each selected constraint, by its place (skeleton_editor_constraint_picks.c). The next calls are in that
// file too. They make the picked constraint the selection alone, find the places again in `skeleton` by the names, and
// mark the rows of several in the tree
unsigned long long skeleton_editor_constraint_picks(void);
void skeleton_editor_constraint_picks_alone(void);
void skeleton_editor_constraint_picks_followed(const Reddo2dSkeleton *skeleton);
void skeleton_editor_constraint_picks_states(void);
// The position `value` for the path constraint at the place `constraint`, whose statement is at the line `line` from 1.
// Setup mode writes it. Animate mode holds it as a change, or keys it with Auto Key. `drag` is the step of undo. 1
// where the text changed
int skeleton_editor_constraint_positioned(unsigned int constraint, unsigned int line, double value, unsigned int drag);
// The position handles of the selected path, with their count into `count_out` (skeleton_editor_position.c). The next
// calls are in that file too. They give 1 while a press holds a handle, move it to `x`, `y` of `args`, and end the
// press. The move gives 1 where the view changes
const R2dSkeletonPosition *skeleton_editor_positions(unsigned int *count_out);
int skeleton_editor_position_held(void);
int skeleton_editor_position_dragged(const R2dSkeletonEditorCfg *args);
void skeleton_editor_position_released(void);
// The properties of the picked `slot` into `shown_out` (skeleton_editor_slot.c). The next calls are in that file too
void skeleton_editor_slot_shown(R2dSkeletonSlotShown *shown_out);
// The color 0xRRGGBBAA of the picked `slot`, or its dark color 0xRRGGBB where `dark` is 1. Setup mode writes it, and
// animate mode holds it as a change or keys it with Auto Key. `drag` is the step of undo. 1 where the text changed
int skeleton_editor_slot_colored(unsigned int color, int dark, unsigned int drag);
// 1 where the color of a `slot` has a change that no key holds, and each such change lost
int skeleton_editor_slot_held(void);
void skeleton_editor_slot_cleared(void);
// the changes of the colors put into the slots of `pose`
void skeleton_editor_slot_posed(Reddo2dPose *pose);
// Each change of a color then takes a key at the next put of keys. The next two put those keys from `pose` and end the
// put, as the calls for the attachments do
void skeleton_editor_slot_keying(void);
int skeleton_editor_slot_put(const Reddo2dSkeleton *skeleton, unsigned int animation, const Reddo2dPose *pose,
                             SkeletonKeysTake *take, unsigned int *any);
void skeleton_editor_slot_keyed(int written);
// The bits `bits` of `count` slots put at the new numbers `places` of the slots (skeleton_editor_draw_order.c). The
// next calls are in that file too
void skeleton_editor_drawn_bits_moved(unsigned long long *bits, const unsigned int *places, unsigned int count);
// The picked slots of the editor found again in `skeleton` by their names, as a new draw order gives new numbers
void skeleton_editor_drawn_followed(const Reddo2dSkeleton *skeleton);
// The row of Draw Order found in the new rows of the tree
void skeleton_editor_drawn_rows(void);
// The keys of the draw order of the animation `animation` of `skeleton` read
void skeleton_editor_drawn_keys(const Reddo2dSkeleton *skeleton, unsigned int animation);
// The rows under Draw Order put in the order on show, and the state of its key button
void skeleton_editor_drawn_states(void);
// 1 where the draw order has a change that no key holds, and that change lost
int skeleton_editor_drawn_held(void);
void skeleton_editor_drawn_cleared(void);
// the change of the draw order put into `pose`
void skeleton_editor_drawn_posed(Reddo2dPose *pose);
// The change then takes a key at the next put of keys. The next two put that key and end the put, as the calls for the
// attachments do
void skeleton_editor_drawn_keying(void);
int skeleton_editor_drawn_put(const Reddo2dSkeleton *skeleton, unsigned int animation, SkeletonKeysTake *take,
                              unsigned int *any);
void skeleton_editor_drawn_keyed(int written);
// The slots of each selection of the history and of the groups put at their new numbers `places`
// (skeleton_editor_selects.c)
void skeleton_editor_selects_slots_moved(const unsigned int *places, unsigned int count);
// The `inherit` keys of the animation `animation` of `skeleton` read (skeleton_editor_inherit.c). The next calls are in
// that file too
void skeleton_editor_inherit_keys(const Reddo2dSkeleton *skeleton, unsigned int animation);
// 1 in animate mode with an animation on show
int skeleton_editor_inherit_animates(void);
// The code of `inherit` of the bone `bone` at the frame on show, with its change. `setup` is the code of its setup pose
unsigned int skeleton_editor_inherit_shown(unsigned int bone, unsigned int setup);
// the state of the key button of Inherit for the bone `bone`, one of R2D_SKELETON_EDITOR_KEY_*
unsigned int skeleton_editor_inherit_state(unsigned int bone);
// 1 where the inherit of a bone has a change that no key holds, and each such change lost
int skeleton_editor_inherit_held(void);
void skeleton_editor_inherit_cleared(void);
// the changes of the inherits put into the bones of `pose`
void skeleton_editor_inherit_posed(Reddo2dPose *pose);
// Each change of an inherit then takes a key at the next put of keys. The next two put those keys and end the put, as
// the calls for the attachments do
void skeleton_editor_inherit_keying(void);
int skeleton_editor_inherit_put(const Reddo2dSkeleton *skeleton, unsigned int animation, SkeletonKeysTake *take,
                                unsigned int *any);
void skeleton_editor_inherit_keyed(int written);
// The code of `codes` as the inherit of each bone whose bit is in `picks`, at the frame on show. With `keys` at 1 or
// Auto Key on, it takes a key. 1 where the text changed
int skeleton_editor_inherit_changed(const unsigned long long *picks, const unsigned int *codes, int keys);
// The checks of Separate read from the keys of the animation `animation` of `skeleton`. A check that no key holds stays
// up to a change of the animation (skeleton_editor_separate.c). The next two are in that file too
void skeleton_editor_separate_read(const Reddo2dSkeleton *skeleton, unsigned int animation);
// each check of Separate turned off
void skeleton_editor_separate_cleared(void);
// a bit for each tool whose keys hold X and Y apart for the bone `bone`
unsigned int skeleton_editor_separate_tools(unsigned int bone);
// 1 where the color keys of the `slot` `slot` hold the color and the alpha apart
int skeleton_editor_separate_faded(unsigned int slot);
// 1 where the sorted marks of the keys hold `mark`, else 0 (skeleton_editor_sheet.c)
int skeleton_editor_mark_held(unsigned long long mark);
// The state of the key button of the deform of each row of the tree that is an attachment with vertices
// (skeleton_editor_deform.c)
void skeleton_editor_deform_states(void);
// The skin that a pose of `skeleton` takes: the active skin, or REDDO2D_NONE where none is active or the skeleton has
// no such skin (skeleton_editor_skin.c)
unsigned int skeleton_editor_skin_of(const Reddo2dSkeleton *skeleton);
// The end of the `length` bytes at `text` into `line` and `units`, as a line from 0 and a column
// (skeleton_editor_skin.c)
void skeleton_editor_text_end(const char *text, unsigned long long length, unsigned long long *line,
                              unsigned long long *units);
// The run `run` of `bytes` bytes made, between the two lines `places` from 1, each 0 for the end of the text. The
// cursor takes the line `line` (skeleton_editor_duplicate.c)
void skeleton_editor_run_made(SkeletonEditorRun *run, const unsigned int *places, size_t bytes, unsigned int line);
// The run `run` put into the text of the view `key` as one step of undo, and its cell given back. The answer is the
// line that the cursor takes, or 0 where the text does not change (skeleton_editor_duplicate.c)
unsigned int skeleton_editor_run_put(const char *key, SkeletonEditorRun *run);
// The run `run` made by `each` from the text of the view `key`, with `context`, and put there. The cursor stays, and so
// does the pick of the tree. 1 where the text changed (skeleton_editor_visible.c)
int skeleton_editor_run_stayed(const char *key, SkeletonEditorRun *run, void (*each)(const EachTextLengthCfg *args),
                               void *context);
// 1 where Set Parent shows for the selected bones, and 1 while it takes the next press (skeleton_editor_bone_parent.c)
int skeleton_editor_bone_parents(void);
int skeleton_editor_bone_parenting(void);
// The bone whose properties show: that of the cursor, or the first selected bone, or REDDO2D_NONE. Then come whether
// the bone `bone` is a root, and the count of the bones of the text (skeleton_editor_bone_keys.c)
unsigned int skeleton_editor_bone_lead(void);
int skeleton_editor_bone_rooted(unsigned int bone);
unsigned int skeleton_editor_bone_count(void);
// the bones of the bits `picks` put into an empty selection, with the cursor at the line `line` from 1
// (skeleton_editor_picks.c)
void skeleton_editor_picks_put(const unsigned long long *picks, unsigned long long line);
// 1 where Set Parent shows: a skin is active, and the pick of the tree is an attachment (skeleton_editor_parent.c)
int skeleton_editor_parent_shown(void);
// 1 where the last press picked an attachment, and the cursor is still on its statement (skeleton_editor_parent.c)
int skeleton_editor_attachment_held(void);
// Mesh of the picked attachment, one of R2D_SKELETON_MESH_* (skeleton_editor_mesh.c)
unsigned int skeleton_editor_mesh_offered(void);
// The size of the image of `attachment` from the last bake of the file into `size_out`, 0 by 0 where the store has none
// (skeleton_editor_mesh.c)
void skeleton_editor_mesh_image_read(const Reddo2dAttachment *attachment, float *size_out);
// 1 while Edit Mesh is on for the picked mesh (skeleton_editor_mesh_edit.c)
unsigned int skeleton_editor_mesh_editing(void);
// 1 while Edit Mesh shows a frame of its own: the whole image, or Dim or Isolate (skeleton_editor_mesh_edit.c)
int skeleton_editor_mesh_viewed(void);
// 1 where the pose bake stays across the new bake of the file. A tool of Edit Mesh changes no pixel of the whole image
// (skeleton_editor_mesh_edit.c)
int skeleton_editor_mesh_still(void);
// the text of the view given to the pose bake, as Edit Mesh shows it (skeleton_editor_mesh_edit.c)
void skeleton_editor_mesh_text(const EachTextLengthCfg *args);
// the slots of `pose` as Dim and Isolate of Edit Mesh show them (skeleton_editor_mesh_edit.c)
void skeleton_editor_mesh_posed(const Reddo2dSkeleton *skeleton, Reddo2dPose *pose);
// the mesh of Edit Mesh taken again from `skeleton`, the new read of the text (skeleton_editor_mesh_edit.c)
void skeleton_editor_mesh_followed(const Reddo2dSkeleton *skeleton);
// Edit Mesh ended where its mesh is no longer the pick. 1 where it ended (skeleton_editor_mesh_edit.c)
int skeleton_editor_mesh_left(void);
// Edit Mesh and its drag ended with no draw, before another file shows (skeleton_editor_mesh_edit.c)
void skeleton_editor_mesh_dropped(void);
// Whether a drag of Edit Mesh holds, and its move to `x`, `y`. 1 where the text or the view changed. The release writes
// the edge that the drag made (skeleton_editor_mesh_tools.c)
int skeleton_editor_mesh_held(void);
int skeleton_editor_mesh_dragged(float x, float y, float grip, unsigned int keep);
void skeleton_editor_mesh_released(void);
// The vertices of Edit Mesh in the box `box` selected. 1, or 0 while the mode is off (skeleton_editor_mesh_tools.c)
int skeleton_editor_mesh_boxed(const float *box, int adds);
// 1 where the selected attachment of the viewport is a mesh (skeleton_editor_mesh_shape.c)
int skeleton_editor_mesh_shaped(void);
// The edges of the mesh `selected` of `skeleton`, and of each mesh with Wireframe on, kept for the viewport.
// REDDO2D_NONE selects none (skeleton_editor_mesh_shape.c)
void skeleton_editor_wires_read(const Reddo2dSkeleton *skeleton, unsigned int selected);
// 1 where the attachment `attachment` of the last read has the same vertices as another mesh
// (skeleton_editor_mesh_shape.c)
unsigned int skeleton_editor_wire_shared(unsigned int attachment);
// the edges of the last read, into `shown` (skeleton_editor_mesh_shape.c)
void skeleton_editor_wires_shown(R2dSkeletonEditorShown *shown);
// The block of the mesh at the line `line` from 1 written with the vertices `made`, and with the rotation, `scaleX` and
// `scaleY` at `transform`. The next replace of the view takes it (skeleton_editor_mesh_shape.c)
void skeleton_editor_mesh_shape_put(const SkeletonVertexRead *read, const Reddo2dSkeleton *skeleton,
                                    const Reddo2dEditVertices *made, unsigned int line, const float *transform);
// the mesh of Edit Mesh as the viewport shows it, into `shown` (skeleton_editor_mesh_tools.c)
void skeleton_editor_mesh_shown(R2dSkeletonMeshShown *shown);
// the settings of Trace, into `shown` (skeleton_editor_mesh_trace.c)
void skeleton_editor_mesh_trace_shown(R2dSkeletonMeshShown *shown);
// the pose bake begun from the text of `args` (skeleton_editor_pose.c)
void skeleton_editor_pose_begun(const EachTextLengthCfg *args);
// The place after the `count` line ends that follow `from` in the text of the read, NULL past its end
// (skeleton_editor_vertices.c)
const char *skeleton_editor_lines_jumped(const SkeletonVertexRead *read, const char *from, unsigned long long count);
// 1 while Set Parent takes the next press in the tree (skeleton_editor_parent.c)
int skeleton_editor_parenting(void);
// The options that the pane of Duplicate shows, the bits of REDDO2D_DUPLICATE_* (skeleton_editor_duplicate.c)
unsigned int skeleton_editor_duplicate_offers(void);
// The first mesh of `skeleton` whose image the last bake found larger than its statement gives it
// (skeleton_editor_resize.c)
void skeleton_editor_resize_followed(const Reddo2dSkeleton *skeleton);
// The name of the mesh that the pane of the image resize asks for, NULL while it does not show
// (skeleton_editor_resize.c)
const char *skeleton_editor_resize_shown(void);
// The numbers of the transform tools read again, where the text, the cursor, the frame or a change of a bone moved. 1
// where what the fields show changed. The next five are in skeleton_editor_values.c too
int skeleton_editor_values_followed(void);
// The matrices of the selection that the number fields show, NULL for none. `attached` takes 0 for a bone, and one of
// R2D_SKELETON_HANDLE_* for an attachment
#define R2D_SKELETON_HANDLE_REGION 1u
#define R2D_SKELETON_HANDLE_VERTICES 2u
const Reddo2dEditDrag *skeleton_editor_values_drag(unsigned int *attached);
// The numbers of the handles of the tool, or NULL, and the handle that is lit, from 1. Then a place moved onto the line
// of the handle under the press, and the end of the press (skeleton_editor_handles.c)
const float *skeleton_editor_handles(void);
unsigned int skeleton_editor_handle_lit(void);
void skeleton_editor_handle_placed(float *x, float *y);
void skeleton_editor_handle_released(void);
// the text of each number field in the picked axes into `texts`, NULL for each where no bone is the selection
void skeleton_editor_values_shown(const char **texts);
// The number `number` into `text` with the places after the point that the factor `places` gives, 100 for two. `text`
// has R2D_SKELETON_FIELD_BYTES bytes (skeleton_editor_values.c)
void skeleton_editor_number_put(float number, double places, char *text);
// The `length` bytes at `text`, which end in a 0, as an act and its number. The act is `+`, `*` or `/` where the text
// begins with it, else `=`. 1, or 0 for a text that is no number (skeleton_editor_values.c)
int skeleton_editor_number_read(const char *text, unsigned long long length, char *act, float *number);
// the number `value` after the act `act` with the number `operand` (skeleton_editor_values.c)
float skeleton_editor_number_acted(char act, float value, float operand);
// the text of the number that a change of the field `at` works on, NULL where the toolbar does not show the field
const char *skeleton_editor_value_text(unsigned int at);
// The `length` bytes at `text`, which end in a 0, put as the value of the number field `at`. A `+`, `*` or `/` at the
// start works on the value. 1 where the bone changed, and 0 also for a text that is no number
int skeleton_editor_value_typed(unsigned int at, const char *text, unsigned long long length);
// the value of the number field `at` moved by `steps` steps, smaller ones for `fine`. 1 where the bone changed
int skeleton_editor_value_stepped(unsigned int at, float steps, int fine);
// the drag of a number field ended
void skeleton_editor_values_released(void);
// 1 where a skin is active, else 0 (skeleton_editor_skin.c)
int skeleton_editor_skinned(void);
// 1 where the picked bone or constraint is the selection, with the cursor on the line of its row
// (skeleton_editor_skin.c)
int skeleton_editor_link_held(void);
// 1 where New can take the pick of the tree for an attachment: a bone or a `slot` in setup mode
// (skeleton_editor_attachment.c)
int skeleton_editor_new_offered(void);
// the properties of the pick of the tree, one of R2D_SKELETON_PROPERTIES_*, and the row that the pick lights
unsigned int skeleton_editor_properties(void);
unsigned int skeleton_editor_picked_row(void);
// The pick of the row `at` of the tree: a bone or a constraint, or none (skeleton_editor_link.c)
void skeleton_editor_link_picked(unsigned int at);
// the row `at` of a new tree kept as the row of the picked bone or constraint, where it is that row
void skeleton_editor_link_found(unsigned int at);
// the visibility dot of each row of the tree that is a skin (skeleton_editor_skin.c)
void skeleton_editor_skin_states(void);
// The attachment that the deform keys and the sequence keys of the attachment `at` name. It is the parent of a linked
// mesh with Timelines, else the attachment itself (skeleton_editor_sequence.c)
unsigned int skeleton_editor_keyer(const Reddo2dSkeleton *skeleton, unsigned int at);
// The vertices `made` of the attachment that their `slot` shows in `pose` kept as its deform, with no key. The next
// calls up to the marks are in the same file (skeleton_editor_deform.c)
void skeleton_editor_deform_moved(const Reddo2dSkeleton *skeleton, const Reddo2dPose *pose,
                                  const Reddo2dEditVertices *made);
// each deform that no key holds put into the slots of `pose`
void skeleton_editor_deform_posed(Reddo2dPose *pose);
// The deforms that no key holds kept as those of a press. The next call puts them into the slots of `pose`, in place
// of those of each move since
void skeleton_editor_deform_pressed(void);
void skeleton_editor_deform_press_posed(Reddo2dPose *pose);
// 1 while the editor holds a deform that no key holds, and each such deform lost
int skeleton_editor_deform_held(void);
void skeleton_editor_deform_cleared(void);
// each deform that no key holds then takes a key at the next put of keys
void skeleton_editor_deform_keying(void);
// The keys of the deforms that wait for the put into the take `take`, and 1 into `any` where there is one. 1, or 0
// where the take has no room
int skeleton_editor_deform_put(const Reddo2dSkeleton *skeleton, unsigned int animation, SkeletonKeysTake *take,
                               unsigned int *any);
// the put of keys ended, with `written` at 1 where the text holds them
void skeleton_editor_deform_keyed(int written);
// The vertices `set` of the selection that stand off their setup pose marked. The second gives a bit for each, NULL
// in setup mode and while the animation plays
void skeleton_editor_deform_marked(const Reddo2dSkeleton *skeleton, const Reddo2dEditVertices *set);
const unsigned long long *skeleton_editor_deform_marks(void);
// Key shown of Spine, with the step of undo `drag`. Each tool of a bone whose timeline has a key on show at the foot
// takes a key at the frame on show. 1 where the text changed (skeleton_editor_pose.c)
int skeleton_editor_key_shown(unsigned int drag);
// The take of the body of the active animation of `skeleton`, from the text that the read context `context` gives
// (skeleton_editor_keys.c)
void skeleton_editor_keys_body_taken(const Reddo2dSkeleton *skeleton, void *context);
// The setup of `skeleton` put on `pose`, at the place of the frames of the bake. In animate mode the active animation
// follows at the frame on show, then the changes that no key holds. Last comes the world (skeleton_editor_pose.c)
void skeleton_editor_posed(const Reddo2dSkeleton *skeleton, Reddo2dPose *pose);
// the bits of the tools of edit.h whose values the bits `changed` of edit.h name (skeleton_editor_pose.c)
unsigned int skeleton_editor_tools(unsigned int changed);
// each change that no key holds lost (skeleton_editor_pose.c)
void skeleton_editor_changes_cleared(void);
// The bones on show posed from the text of the view where a bone holds a change. A change of another frame, or of
// setup mode, goes first (skeleton_editor_pose.c)
void skeleton_editor_changes_followed(void);
// the state of the key button of each tool into `states` (skeleton_editor_pose.c)
void skeleton_editor_key_states(unsigned int *states);
// A move of some bones in animate mode. Each of the `count` bones at `bones`
// keeps its values of `values` as its change, with its bits of `changed`. Auto Key keys them in one write, as one step
// of undo `drag`. 1 where the text changed (skeleton_editor_pose.c)
int skeleton_editor_chain_keyed(const unsigned int *bones, unsigned int count, const Reddo2dPoseValues *values,
                                const unsigned int *changed, unsigned int drag);
// The selection kept as it is in the pose of `press` (skeleton_editor_bones.c). The next nine are in that file too
void skeleton_editor_bones_begun(const SkeletonEditorPress *press);
// The drag of the attachment that the `slot` `slot` shows, begun at the place of `press` into `drag`. The answer is the
// attachment that takes the change, or REDDO2D_NONE where the tools take none
unsigned int skeleton_editor_item_begun(const SkeletonEditorPress *press, unsigned int slot, Reddo2dEditDrag *drag);
// the bone `bone` put into `set`, from the values `from` to `values`, with the bits `changed`
void skeleton_editor_bones_put(SkeletonEditorBones *set, unsigned int bone, const Reddo2dPoseValues *from,
                               const Reddo2dPoseValues *values, unsigned int changed);
// the attachment `attachment` put into `set` in the same way
void skeleton_editor_items_put(SkeletonEditorBones *set, unsigned int attachment, const Reddo2dPoseValues *from,
                               const Reddo2dPoseValues *values, unsigned int changed);
// the kept selection put into `set`, each with the change of the move `move`
void skeleton_editor_bones_moved(SkeletonEditorBones *set, const SkeletonEditorMove *move);
// The change `set` given to the bones in the view `key` as the step of undo `drag`, with Compensation where it is on. 1
// where the text changed
int skeleton_editor_bones_changed(const char *key, const SkeletonEditorBones *set, unsigned int drag);
// the same change with no Compensation, as the Pose tool gives it
int skeleton_editor_bones_written(const char *key, const SkeletonEditorBones *set, unsigned int drag);
// The drag at the press of the kept bone `at`, with its place in the table into `bone`. NULL after the last
Reddo2dEditDrag *skeleton_editor_bones_kept(unsigned int at, unsigned int *bone);
// the same for the kept attachment `at`
Reddo2dEditDrag *skeleton_editor_items_kept(unsigned int at, unsigned int *attachment);
// the line from 1 of the statement of the press
unsigned int skeleton_editor_bones_line(void);
// The options of Compensation that act in the mode, bits of REDDO2D_COMPENSATE_* (skeleton_editor_compensate.c). The
// next three are in that file too
unsigned int skeleton_editor_compensating(void);
// Images and Bones on until the change ends, for the Create tool on a bone that the skeleton has
void skeleton_editor_compensate_forced(void);
// the options that the drag on now applied at its last move, 0 for none
unsigned int skeleton_editor_compensated(void);
// The change `set` in the view `key` with Compensation, as the step of undo `drag`. `changes` takes 1 where the text
// changed. 1, or 0 where Compensation is off, and the caller then writes the bones alone
int skeleton_editor_compensate_moved(const char *key, const SkeletonEditorBones *set, unsigned int drag, int *changes);
// the change ended, with its kept text given back
void skeleton_editor_compensate_released(void);
// 1 where the selection of the bones holds. The bones of the text keep their count, and the cursor stays where the
// last change of the selection left it (skeleton_editor_picks.c)
int skeleton_editor_picks_held(void);
// 1 where the bone `bone` is in the selection of the bones (skeleton_editor_picks.c)
int skeleton_editor_bone_picked(unsigned int bone);
// the cursor of the view `key` put on the line `line` from 1, and the bone there stays the selection
// (skeleton_editor_picks.c)
void skeleton_editor_cursor_placed(const char *key, unsigned long long line);
// 1 while a press of the Create tool or of the length tool holds a bone (skeleton_editor_bone.c). The next three are in
// that file too
int skeleton_editor_bone_held(void);
// the bone that the press holds dragged to `x`, `y` of `args`, with the keys `keep`. 1 where the text changed
int skeleton_editor_bone_dragged(const R2dSkeletonEditorCfg *args);
// the press ended
void skeleton_editor_bone_released(void);
// the place of the tip under the pointer, two numbers in the units of the pose, or NULL for none
const float *skeleton_editor_bone_tip(void);
// the places of `paste` put onto the selected vertices of the view `key`, as one step of undo. 1 where they changed
// (skeleton_editor_vertices.c)
int skeleton_editor_vertices_pasted(const char *key, const SkeletonVertexPaste *paste);
// The order of the selected vertices followed. A new vertex comes after the others, and one that leaves the selection
// goes (skeleton_editor_transforms.c). The next two are in that file too
void skeleton_editor_order_followed(void);
// the copied transforms and vertices given up, as the clipboard takes keys
void skeleton_editor_transforms_dropped(void);
// 1 while the paste asks for World or Local
int skeleton_editor_transforms_asking(void);
// 1 while the pointer is on the viewport (skeleton_editor_bone.c)
int skeleton_editor_bone_pointing(void);
// the place and the grip of the pointer on the viewport, or NULL while it is off (skeleton_editor_bone.c)
const R2dSkeletonEditorCfg *skeleton_editor_bone_pointer(void);
// The camera of the viewport, its zoom cleared for another skeleton, and the place of the frame in the world taken from
// `skeleton` (skeleton_editor_camera.c)
R2dSkeletonCamera skeleton_editor_camera(void);
void skeleton_editor_camera_cleared(void);
void skeleton_editor_camera_followed(const Reddo2dSkeleton *skeleton);
// The viewport options that are on, each at its bit. Then whether the option `column` of the kind `kind` is on, and
// the kind of the attachment type `type` (skeleton_editor_options.c)
unsigned int skeleton_editor_options(void);
int skeleton_editor_option_on(unsigned int kind, unsigned int column);
unsigned int skeleton_editor_option_kind(unsigned int type);
// The line from 1 of the bone under the pointer while the option hides the bones, or 0. Then the name tags on show,
// with their count (skeleton_editor_options.c)
unsigned long long skeleton_editor_bone_hovered(void);
unsigned int skeleton_editor_tags_read(const R2dSkeletonTag **tags_out);
// The place of a region in `values` rounded to a whole or a half pixel. It acts while Pixels is on and `changed` has a
// bit of the place (skeleton_editor_region.c)
void skeleton_editor_region_snapped(Reddo2dPoseValues *values, unsigned int changed);
// a new selection put on the history of the selection (skeleton_editor_selects.c)
void skeleton_editor_selects_followed(void);
// the history and the groups of the selection emptied (skeleton_editor_selects.c)
void skeleton_editor_selects_cleared(void);
// 1 where the selection has the attachment of the `slot` `slot`, else 0 (skeleton_editor_picks.c)
int skeleton_editor_slot_picked(unsigned int slot);
// the `slot` of the first selected attachment, or REDDO2D_NONE (skeleton_editor_picks.c)
unsigned int skeleton_editor_slot_first(void);
// the first selected bone in the order of the text, or REDDO2D_NONE (skeleton_editor_picks.c)
unsigned int skeleton_editor_bone_first(void);
// the line from 1 of the row of the attachment that the `slot` `slot` shows, or 0 (skeleton_editor_picks.c)
unsigned long long skeleton_editor_slot_line(unsigned int slot);
// 1 where the selection has more than one thing, and an attachment is among them (skeleton_editor_picks.c)
int skeleton_editor_picks_several(void);
// the `slot` that shows the attachment `attachment`, or REDDO2D_NONE (skeleton_editor_visible.c)
unsigned int skeleton_editor_attachment_slot(unsigned int attachment);
// the rows of the selected bones and attachments marked in the tree (skeleton_editor_picks.c)
void skeleton_editor_picks_states(void);
// The box of the bones ended at the release, and the bones whose origin lies in it selected. The cursor of the text
// goes to the first of them, where it is on none of them (skeleton_editor_picks.c)
void skeleton_editor_picks_released(void);
// The statement of a bone at the line `line` of the view `key`, from 0, written with the values of `values` that the
// bits of `changed` name. The view takes the line as a replace in the step of undo `drag`. 1 where the text changed
// (skeleton_editor_drag.c)
int skeleton_editor_line_written(const char *key, unsigned long long line, const Reddo2dPoseValues *values,
                                 unsigned int changed, unsigned int drag);
// The drag of the Pose tool begun on the bone `bone` of `skeleton`, from `pose`. The chain is each selected bone
// above the bone, then the bone (skeleton_editor_chain.c)
void skeleton_editor_chain_begun(const Reddo2dSkeleton *skeleton, const Reddo2dPose *pose, unsigned int bone);
// a move of the drag of the Pose tool to `x`, `y`, with the turn of each bone of the chain into `set`
// (skeleton_editor_chain.c)
void skeleton_editor_chain_dragged(float x, float y, SkeletonEditorBones *set);
// The rows of the Graph of the active animation of `skeleton` made, where the Graph is on show
// (skeleton_editor_graph.c)
void skeleton_editor_graph_made(const Reddo2dSkeleton *skeleton);
// The rows of the Graph read again where the Graph is on show and the cursor moved to another line since their last
// read. 1 where this call read them again (skeleton_editor_graph.c)
int skeleton_editor_graph_followed(void);
// each key of the Graph selected where the selection holds its line (skeleton_editor_graph.c)
void skeleton_editor_graph_selected(void);
// The rows of the Graph read again from the text of the view on show. None where the Graph is not on show or no
// animation is active (skeleton_editor_graph.c)
void skeleton_editor_graph_read(void);
// The rise `rise` of a drag of keys with the snaps of Spine, within the values `args->snap` of the pointer. `row` is
// the row of the key of the press, `start` its value at the press, and `anchored` 1 where a key holds the press.
// Shift and Alt flip key snapping for the move. The snap goes to the white line of the Graph (skeleton_editor_snap.c)
float skeleton_editor_rise_snapped(const R2dSkeletonEditorCfg *args, float rise, unsigned int row, float start,
                                   int anchored);
// The share of its length at the press that a handle takes from the pointer. Where `lengths` is 1, the pointer moves
// onto the line of the handle through `key`. `origin` is the handle and `pressed` the pointer, each at the press. 1
// where `lengths` is 0 (skeleton_editor_snap.c)
double skeleton_editor_handle_reached(const float *key, const float *origin, const float *pressed, int lengths,
                                      float *pointer);
// The mask of the filters of the view `foot` at the foot, the bits of R2D_SKELETON_FILTER_*
// (skeleton_editor_filter.c)
unsigned int skeleton_editor_filter_mask(unsigned int foot);
// 1 where the filters of the view `foot` at the foot show the curve `value` of the row of a timeline `sheet`
// (skeleton_editor_filter.c)
int skeleton_editor_filter_passed(const Reddo2dSkeleton *skeleton, const Reddo2dDopesheetRow *sheet, unsigned int value,
                                  unsigned int foot);
// The dot of the curve row `row` set where `set` is 1, and else cleared. A set past the room of the dots leaves it
// clear (skeleton_editor_graph.c)
void skeleton_editor_graph_dot_put(const R2dSkeletonGraphRow *row, int set);
// The dot of each row of the Graph from the set dots. A record shows its dot where any of its curves does, and the
// overview where any curve does (skeleton_editor_graph.c)
void skeleton_editor_graph_dots_read(void);
// The plot fitted to the keys and the handles of the curves whose dot is on. Where `selected` is 1, it fits the
// selected keys alone. Where those curves hold no selected key, it fits each key (skeleton_editor_plot.c)
void skeleton_editor_graph_fitted(int selected);

#endif
