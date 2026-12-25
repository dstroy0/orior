// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// skeleton_editor.c: the tabs open as a skeleton, and the reads of the store for the editor on show. Each step loads
// the count of every put. A change of the count reads the head again. A new sheet of the file reads the rows of the
// tree and the Dopesheet from the text of the view. It also reads the frame on show and its bones once
#include "skeleton_editor.h"
#include "../../../includes/arith/arith.h"
#include "../../../includes/command_line/command_line_base.h"
#include "../../../includes/command_line/command_line_base_calls.h"
#include "../../../includes/editor/document.h"
#include "../../../includes/editor/view.h"
#include "../../../includes/platform/platform.h"
#include "../../../includes/reddo/reddo2d/art.h"
#include "../../../includes/reddo/reddo2d/box_select.h"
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
#include "../../../includes/reddo/reddo2d/warning.h"
#include "../../../includes/text/text.h"
#include "../console.h"
#include "skeleton_attachment_change.h"
#include "skeleton_audio.h"
#include "skeleton_bits.h"
#include "skeleton_bone_change.h"
#include "skeleton_change.h"
#include "skeleton_curve_drag.h"
#include "skeleton_deform.h"
#include "skeleton_frame_outline.h"
#include "skeleton_graph_store.h"
#include "skeleton_key_mark.h"
#include "skeleton_media.h"
#include "skeleton_plot.h"
#include "skeleton_separate.h"
#include "skeleton_sequence.h"
#include "skeleton_sheet_view.h"
#include "skeleton_skin_copy.h"
#include "skeleton_skin_link.h"
#include "skeleton_slot_order.h"
#include "skeleton_sorted.h"
#include "skeleton_timeline_key.h"
#include "skeleton_transform_copy.h"
#include "skeleton_tree_find.h"
#include "skeleton_tree_fold.h"
#include "skeleton_tree_search.h"
#include "skeleton_vertex_number.h"
#include "skeleton_vertex_text.h"

#include "cellularum_laboro/cellularum_laboro.h"
#include "clz/clz.h"
#include "memoria_operor/memoria_operor.h"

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
// count, in the order of their lines (skeleton_editor.c).
//
// Then come the pose bake of the changes and the frame that it drew. Then comes whether that frame shows in place of
// the frame of the store. The pose bake reads the text and the art once, and holds them until the changes go or the
// text changes (skeleton_editor.c).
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
// open (skeleton_editor.c).
//
// The records of the Dopesheet follow: the line of the cursor at their last read, from 1, and the whole name of the
// record on show. Then come the whole name of the record of the selection and its kind of REDDO2D_SKELETON_*. Each
// name is empty, and the kind REDDO2D_NONE, for no record (skeleton_editor.c). Last come whether Shift of
// Spine is on, and whether Offset is on (skeleton_editor.c).
//
// Then come the curves whose dot is on, each as the whole name of its record and its mark, and their count. A mark
// is the timeline and the place of the curve in one number. Then come the box of the plot and whether Auto is on
// (skeleton_editor.c).
//
// The hold of the plot by the right button ends the record. First comes whether it holds. Then come the box of the
// plot at the press and the place of the press. A place is a share of the plot, across from its left and up from its
// foot (skeleton_editor.c). Last come whether a box of the plot holds, and its corners. They are the frame and the
// value of the press, then those of the pointer (skeleton_editor.c)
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
    // the row of the file that the last press picked under Images or Audio, REDDO2D_NONE for none
    unsigned int file_row;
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
    // the name of a new animation that waits for its frames, empty for none
    char animation_new[REDDO2D_CHAIN_BYTES];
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
    R2dSkeletonKeyName names[R2D_SKELETON_EDITOR_SHEET_KEYS];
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
    // the count of the bones that the next bake gives, for a selection put with an edit that changes it. 0 for none
    unsigned int pick_next;
    // 1 where no node of the tree is the selection, while the cursor stands on the statement of the active animation
    int deselected;
    unsigned long long pick_cursor;
    int bone_boxing;
    int box_adds;
    // how far a box goes before it selects, 0 for one that began in empty space
    float box_grip;
    // 1 where the box takes its vertices out of the soft selection
    int box_flips;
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
// the page of a frame that names the image preview, after the page of the Preview
#define SKELETON_EDITOR_PICTURE_PAGE (REDDO2D_PAGES + 2u)
// the page of a frame that names the images of the ghosts, after the page of the image preview
#define SKELETON_EDITOR_GHOST_PAGE (REDDO2D_PAGES + 3u)

// The image preview of the tree. `node` is the node of the row `row` under the pointer, REDDO2D_NONE where the row has
// no image. `rest_ms` is the end of its rest, 0 for none. `showing` is 1 from the end of a rest until the pointer goes
// off the tree.
//
// `attachment` is the attachment of the node in the pose on show, and `slot` its `slot`. `drawn` is 1 while the pixels
// hold its image, and `box` has the covered box of them
#define PICTURE_REST_MS 600ULL
#define PICTURE_SIDE 256u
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
static SkeletonPicture s_picture = {.node = REDDO2D_NONE, .attachment = REDDO2D_NONE, .slot = REDDO2D_NONE};
static Color s_picture_pixels[PICTURE_SIDE * PICTURE_SIDE];

// The Preview stepped at `now_ms`, and its frame drawn from the pose of its tracks. 1 where the frame changed
// (skeleton_editor.c)
static int skeleton_editor_previewed(unsigned long long now_ms);
// the time of the next step of the open Preview, 0 where it is not open (skeleton_editor.c)
static unsigned long long skeleton_editor_preview_deadline(void);
// the Preview closed with the view of its text, and its pose bake ended (skeleton_editor.c)
static void skeleton_editor_preview_closed(void);
// The floating panes. `s_panes` holds the state of each, and pane_opened puts the pane `pane` on show over the others
static R2dSkeletonPanesShown s_panes = {
    .order = {R2D_SKELETON_PANE_PREVIEW, R2D_SKELETON_PANE_WEIGHTS, R2D_SKELETON_PANE_MESH_TOOLS,
              R2D_SKELETON_PANE_ANIMATIONS, R2D_SKELETON_PANE_SKINS, R2D_SKELETON_PANE_PLAYBACK,
              R2D_SKELETON_PANE_SLOT_COLOR, R2D_SKELETON_PANE_GHOSTING, R2D_SKELETON_PANE_METRICS,
              R2D_SKELETON_PANE_OUTLINE, R2D_SKELETON_PANE_TIMELINE, R2D_SKELETON_PANE_EXPORT, R2D_SKELETON_PANE_PACK,
              R2D_SKELETON_PANE_PACKER, R2D_SKELETON_PANE_UNPACKER, R2D_SKELETON_PANE_AUDIO}};
static void pane_opened(unsigned int pane);

// The skins on show in the viewport, as the Skins view of Spine keeps them. A read of the text can move a skin in its
// table, and so the editor keeps the name of each. First come the name of the active skin and the count of the skins at
// the last read. Then come the pinned skins, the top one first: their places in the table, their names and their
// count. The pin that a drag holds follows, plus 1, and 0 for none. Then comes the first entry on show of each list.
//
// Then come the count of the changes of these skins, and that count at the last pose of the Preview. Last comes a bit
// for each attachment that the active skin and the skin `default` do not have. A press in the viewport takes none of
// these
typedef struct
{
    char active[REDDO2D_CHAIN_BYTES];
    unsigned int known;
    unsigned int places[REDDO2D_SKINS];
    char names[REDDO2D_SKINS][REDDO2D_CHAIN_BYTES];
    unsigned int count;
    unsigned int held;
    unsigned int first[R2D_SKELETON_LISTS];
    unsigned long long serial;
    unsigned long long previewed;
    unsigned long long foreign[REDDO2D_ATTACHMENTS / 64u];
} SkeletonSkins;
static SkeletonSkins s_skins;

// the lists of the Animations view and of the Skins view as the view shows them (skeleton_editor.c)
static R2dSkeletonListsShown skeleton_editor_lists_shown(void);

// The Playback view and the play between two frames. First come the speed in percent, a bit for each check, the slider
// of the drag plus 1, and the Timeline FPS that the drag shows. Then comes the part of a frame that the play is past
// the frame on show, with the sign of its way. The time of its next step follows.
//
// Then come the frames that the play passed since its start, which give the time of its physics, and that physics.
// Last comes the fps of the text at its last read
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
    Reddo2dPhysics physics;
    double own;
} SkeletonPlayback;
static SkeletonPlayback s_playback = {.speed = 100u, .checks = 1u << R2D_SKELETON_PLAYBACK_INTERPOLATED};
// The place on show in parts of a frame (dopesheet.h), and the parts after its frame. A play counts whole frames. Then
// the place as a count of frames, and the place of the key `key` of `skeleton`
static unsigned int skeleton_editor_place(void);
static unsigned int skeleton_editor_part(void);
static float skeleton_editor_frames(void);
static unsigned int skeleton_editor_key_place(const Reddo2dSkeleton *skeleton, const Reddo2dKey *key);
// the place `part` parts after the frame `at` put on show, with no play
static void position_put(unsigned int at, unsigned int part);
// 1 while the play shows poses between the frames, and 1 where the viewport takes a pose of the text for a check of
// Playback (skeleton_editor.c). The last is Playback as the view shows it
static int skeleton_editor_playback_between(void);
static int skeleton_editor_playback_posing(void);
static R2dSkeletonPlaybackShown skeleton_editor_playback_shown(void);
// The frame on show, with the part of a frame that a play is past it (skeleton_editor.c). Then come the timeline as the
// view shows it, and the end of the hold of a press on it
static float skeleton_editor_moment(void);
static R2dSkeletonTimelineShown skeleton_editor_timeline_shown(void);
static void skeleton_editor_timeline_released(void);
// The number of the slider `at` of the floating panes as its field shows it, NULL for no slider. Then a typed text put
// into it, and a step of it. Each answer is 1 where the text of the skeleton changed (skeleton_editor.c)
static const char *skeleton_editor_slider_text(unsigned int at);
static int skeleton_editor_slider_typed(unsigned int at, const char *text, unsigned long long length);
static int skeleton_editor_slider_stepped(unsigned int at, float steps);
// Metrics counted again where the pose on show, the text or the selection changed (skeleton_editor.c). Then come its
// numbers as the view shows them
static void skeleton_editor_metrics_followed(void);
static R2dSkeletonMetricsShown skeleton_editor_metrics_shown(void);
// The Export pane as the view shows it (skeleton_exporter.c). The preview of the pane goes after the text and the
// settings on show
static R2dSkeletonExporterShown skeleton_editor_exporter_shown(void);
static void skeleton_editor_exporter_followed(void);
// The ghosts made again where what they show changed, and 1 while they need the pose bake to stay open
// (skeleton_editor.c). Then come `Ghosting` as the view shows it, a row of the images of the ghosts, and the end of the
// drag of a slider. The last two are the color `at` of `Ghosting`, 0xRRGGBBAA, and that color put at `color`
static void skeleton_editor_ghosts_followed(void);
static int skeleton_editor_ghosts_posing(void);
static R2dSkeletonGhostsShown skeleton_editor_ghosts_shown(void);
static int skeleton_editor_ghosts_row(const WindowImageRowCfg *args);
static void skeleton_editor_ghosts_released(void);
static unsigned int skeleton_editor_ghosts_color(unsigned int at);
static void skeleton_editor_ghosts_colored(unsigned int at, unsigned int color);
// the hull of each mesh of `skeleton` kept for Xray, and the bones of the ghosts gone with their skeleton
// (skeleton_editor.c)
static void skeleton_editor_ghosts_read(const Reddo2dSkeleton *skeleton);
static void skeleton_editor_ghosts_cleared(void);
// The shares of the drag of the vertices that goes on, and 1 while a stroke or a slider of the Weights tool goes on
// (skeleton_editor.c)
static const float *skeleton_editor_vertices_shares(void);
static int skeleton_editor_weights_stroking(void);
// Mesh Tools as the view shows it, and the end of the drag of its slider. Then comes the soft selection for a drag of
// the vertices. The share of each vertex of the selection on show follows, NULL while it changes nothing. The last puts
// the vertex `vertex` out of the soft selection, or into it again, and answers 0 while the soft selection is off
// (skeleton_editor.c)
static R2dSkeletonSoftShown skeleton_editor_soft_shown(void);
static void skeleton_editor_soft_released(void);
static Reddo2dEditSoft skeleton_editor_soft(void);
static const float *skeleton_editor_soft_shares(void);
static int skeleton_editor_soft_out(unsigned int vertex);
// the drag of a slider of the Preview ended (skeleton_editor.c)
static void skeleton_editor_preview_released(void);
// A row of the frame of the Preview copied out, as r2d_skeleton_editor_row gives a row. 1, or 0 outside the frame
// (skeleton_editor.c)
static int skeleton_editor_preview_row(const WindowImageRowCfg *args);
// the Preview as the view shows it, into `shown` (skeleton_editor.c)
static void skeleton_editor_preview_shown(R2dSkeletonPreviewShown *shown);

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

// the rows of the tree read again from the text of the view on show (skeleton_editor.c)
static void skeleton_editor_tree_read(void);
// The rows read again where the text changed since their last read. An undo can give back a text that the store has,
// and no bake comes for it. 1 where the rows changed (skeleton_editor.c)
static int skeleton_editor_tree_followed(void);
// The states of the rows of the tree on show taken before a read makes its rows again. The put gives each new row its
// identity and its states from `folds`, and lists the rows on show (skeleton_editor.c)
static R2dSkeletonFolds skeleton_editor_folds_taken(void);
static void skeleton_editor_folds_put(const R2dSkeletonFolds *folds);
// the properties of each bone of `skeleton` read, as the text gives them (skeleton_editor.c)
static void skeleton_editor_bone_keys_read(const Reddo2dSkeleton *skeleton);
// the properties of the bone of the cursor into `shown_out` (skeleton_editor.c)
static void skeleton_editor_bone_keys_shown(R2dSkeletonBoneShown *shown_out);
// The value `word` for the key `key_word` of each selected bone, NULL to take the key out. `drag` is the step of undo,
// one of VIEW_DRAG_*. 1 where the text changed (skeleton_editor.c)
static int skeleton_editor_bone_key_put(const char *key_word, const char *word, unsigned int drag);
// the look of each bone of the text, and their count (skeleton_editor.c)
static unsigned int skeleton_editor_bone_looks(const R2dSkeletonBoneLook **looks_out);
// The open pane and the numbers of the picker into `shown_out`. They come from the bone `bone` or the `slot` `slot` on
// show. The next four are the digits for the field, their count, the typed digits put, and the end of a drag
// (skeleton_editor.c)
static void skeleton_editor_picker_shown(const R2dSkeletonBoneShown *bone, const R2dSkeletonSlotShown *slot,
                                         R2dSkeletonPickerShown *shown_out);
static const char *skeleton_editor_bone_color_text(void);
static unsigned int skeleton_editor_bone_color_digits(void);
static int skeleton_editor_bone_color_typed(const char *text, unsigned long long length);
static void skeleton_editor_bone_color_released(void);
// The state of Split into `shown_out`, and the text of its number for the field. The next three put typed digits, move
// the number up or down by one, and end the hold of the slider (skeleton_editor.c)
static void skeleton_editor_split_shown(R2dSkeletonSplitShown *shown_out);
static const char *skeleton_editor_split_text(void);
static void skeleton_editor_split_typed(const char *text, unsigned long long length);
static void skeleton_editor_split_stepped(int up);
static void skeleton_editor_split_released(void);
// the length of the bone `bone` in the text, 0 for a bone past the table (skeleton_editor.c)
static float skeleton_editor_bone_length(unsigned int bone);
// The bone at the line `line` picked in the tree, with the cursor of the text of the view `key` on its statement. The
// rows follow the text before the next bake (skeleton_editor.c)
static void skeleton_editor_bone_row_picked(const char *key, unsigned int line);
// 1 where Name or Select of the bone `bone` is on (skeleton_editor.c)
static int skeleton_editor_bone_named(unsigned int bone);
static int skeleton_editor_bone_selects(unsigned int bone);
// The text of the length of the bone of the cursor, NULL where no field shows it. The next two put a typed text and
// add `steps` to the length of each selected bone. 1 where the text changed (skeleton_editor.c)
static const char *skeleton_editor_bone_length_text(void);
static int skeleton_editor_bone_length_typed(const char *text, unsigned long long length);
static int skeleton_editor_bone_length_stepped(float steps);
// the bones and the slots with a visibility dot in the state off, read from the rows of the tree
// (skeleton_editor.c)
static void skeleton_editor_hidden_read(void);
// 1 where the viewport shows the bone `bone`: the tree shows it, and its visibility dot is on (skeleton_editor.c)
static int skeleton_editor_bone_viewed(unsigned int bone);
// 1 where the visibility dot of a `slot` is off, or the viewport option hides the images (skeleton_editor.c)
static int skeleton_editor_slots_hidden(void);
// The attachments of the hidden slots taken out of `pose`, a pose for the viewport alone. It goes after the world, as a
// hidden path still moves its bones (skeleton_editor.c)
static void skeleton_editor_hidden_posed(Reddo2dPose *pose);
// The text of the view `key` read once for `read`, and its skeleton given to the use of the read
static void skeleton_editor_vertices_each(const char *key, R2dSkeletonVertexRead *read);
// The setup pose of `skeleton` in a temporary cell, NULL where the pool has no room. The caller gives it back
static Reddo2dPose *skeleton_editor_pose_made(const Reddo2dSkeleton *skeleton);
// The attachment that the selected `slot` shows in `pose`, REDDO2D_NONE for none or for no selection
static unsigned int skeleton_editor_vertices_shown(const Reddo2dSkeleton *skeleton, const Reddo2dPose *pose);
// The block of the attachment at the line `line` from 1, in the text of `read`, written with the vertices `made`. The
// next replace of the view takes it
static void skeleton_editor_vertices_put(const R2dSkeletonVertexRead *read, const Reddo2dSkeleton *skeleton,
                                         const Reddo2dEditVertices *made, unsigned int line);
// the write of a block emptied before a read that can put one
static void skeleton_editor_vertices_write_emptied(void);
// the vertices of the drag, which a write that holds no drag can take for its own work
static Reddo2dEditVertices *skeleton_editor_vertices_made(void);

// The text of the view `key` replaced by the last block that a write put, as the step of undo `drag`. The cursor then
// goes to the first line of the block. 1 where the text changed
static int skeleton_editor_vertices_replaced(const char *key, unsigned int drag);
// A drag of the selected vertices begun at `x`, `y`, from the text of the view `key`. Its first move joins the last
// write of the view in one step of undo
static void skeleton_editor_vertices_grabbed(const char *key, float x, float y);
// A box of Edit Path ended at the release, with its corners in `box`. The vertices of the path in the box join the
// selection, and with `adds` at 0 they become the whole selection. 1 where Edit Path takes the box
// (skeleton_editor.c)
static int skeleton_editor_paths_boxed(const float *box, int adds);
// New begun on the path of the selection in the view `key`, with each vertex deleted (skeleton_editor.c)
static void skeleton_editor_paths_new_begun(const char *key);
// New ended, and the editor drops a knot that it holds alone
static void skeleton_editor_paths_new_ended(void);
// A press of New, with the R2D_SKELETON_PATH_* answer of r2d_skeleton_paths_pressed
static unsigned int skeleton_editor_paths_new_pressed(const R2dSkeletonEditorCfg *args);
// 1 while a press of New holds the handles of its knot
static int skeleton_editor_paths_new_held(void);
// The handles of the new knot pulled to `x`, `y` in the view `key`. 1 where the view shows a change
static int skeleton_editor_paths_new_dragged(const char *key, float x, float y);
// the pull of the handles of the new knot ended
static void skeleton_editor_paths_new_released(void);
// the path of New put into `shown`, while New is the tool of Edit Path
static void skeleton_editor_paths_new_shown(R2dSkeletonEditorShown *shown);

// The selected path, `boundingbox` or clip ended, with its vertices (skeleton_editor.c)
static void skeleton_editor_shape_cleared(void);
// The selection followed in `skeleton`: the attachment that its `slot` shows. A `slot` that shows no path,
// `boundingbox` or clip ends the selection
static void skeleton_editor_shape_followed(const Reddo2dSkeleton *skeleton);
// The drag of the region `attachment` of `skeleton` with the tool of the toolbar begun at `x`, `y`. 1, or 0 in animate
// mode or with a tool that takes no region (skeleton_editor.c). The next four are in that file too
static int skeleton_editor_region_grabbed(const Reddo2dSkeleton *skeleton, const Reddo2dPose *pose,
                                          unsigned int attachment, float x, float y);
// 1 while a press holds a drag of a region
static int skeleton_editor_region_held(void);
// that region moved to the place of `args`, as a write of its statement. 1 where the text changed
static int skeleton_editor_region_dragged(const R2dSkeletonEditorCfg *args);
// the drag of a region ended
static void skeleton_editor_region_released(void);
// The `slot` whose region or mesh shows its image at `x`, `y`, the last in the draw order first. REDDO2D_NONE for none
static unsigned int skeleton_editor_image_found(const Reddo2dSkeleton *skeleton, const Reddo2dPose *pose, float x,
                                                float y);
// The attachments on show whose outline meets the box of the viewport put into the selection (skeleton_editor.c)
static void skeleton_editor_items_boxed(void);
// 1 while a box is on that went as far as its grip
static int skeleton_editor_box_shown(void);
// 1 while a press holds a drag of vertices
static int skeleton_editor_vertices_held(void);
// The drag of vertices moved to `x`, `y` in the units of the pose, with the keys `keep` of edit.h. The block of the
// attachment takes the new vertices. 1 where the text changed
static int skeleton_editor_vertices_dragged(const char *key, float x, float y, unsigned int keep);
// The tool `tool` on the vertices of the selected attachment, as a drag from `press` to `place`. Both count from
// the origin of the tool, along x and y of the pose. With `continues` at 1, the drag goes on from its first press. 1
// where the attachment changed
static int skeleton_editor_vertices_tool_moved(const char *key, unsigned int tool, const float *press,
                                               const float *place, int continues);
// the drag of vertices ended
static void skeleton_editor_vertices_released(void);
// The numbers of the attachment with vertices of the `slot` `slot` into `drag`, as those of a bone on the bone of the
// `slot`. The bits of `picks` name the selected vertices, and NULL stands for none. 1, or 0 where the `slot` shows no
// such attachment, or where the mode moves none (skeleton_editor.c)
static int skeleton_editor_vertices_numbered(const Reddo2dSkeleton *skeleton, const Reddo2dPose *pose,
                                             unsigned int slot, const unsigned long long *picks, Reddo2dEditDrag *drag);
// The new numbers `to` of `tool` put on that attachment, whose numbers are in `from`. With `continues` at 1, the change
// is from the numbers of the first call of a drag. 1 where the attachment changed (skeleton_editor.c)
static int skeleton_editor_vertices_number_put(const char *key, unsigned int tool, const Reddo2dEditDrag *from,
                                               const Reddo2dPoseValues *to, int continues);
// The place of the origin of Rotate and Scale on the vertices of the selection, two numbers in the units of the pose.
// NULL with another tool, with no attachment as the selection, or in Edit Path and Edit Mesh (skeleton_editor.c)
static const float *skeleton_editor_origin(void);
// the origin that a drag of the crosshair gave the selection, or NULL for the centroid (skeleton_editor.c)
static const float *skeleton_editor_origin_given(void);
// 1 where the pointer is on the crosshair or a press holds it (skeleton_editor.c)
static int skeleton_editor_origin_circled(void);
// 1 while a press holds the crosshair (skeleton_editor.c)
static int skeleton_editor_origin_held(void);
// the crosshair dragged to `x`, `y`, or to a vertex of the selection inside `grip` of it (skeleton_editor.c)
static void skeleton_editor_origin_dragged(float x, float y, float grip);
// the press on the crosshair ended, and the origin put back at the centroid (skeleton_editor.c)
static void skeleton_editor_origin_released(void);
static void skeleton_editor_origin_dropped(void);
// The frame on show and its bones read from the store. In animate mode it is the frame of the active animation, and
// else the frame of the setup pose. None where the sheet has no such frame (skeleton_editor.c)
static void skeleton_editor_frame_read(void);
// The active animation found again by its name in a new sheet, at the same frame where it has one. None where the
// sheet has no animation of the name (skeleton_editor.c)
static void skeleton_editor_span_found(void);
// The play moved on by the frames that are due at the time `now_ms`. 1 where the frame on show changed
// (skeleton_editor.c)
static int skeleton_editor_advanced(unsigned long long now_ms);
// The rows of the Dopesheet of the active animation read again from the text of the view on show. None where no
// animation is active (skeleton_editor.c)
static void skeleton_editor_sheet_read(void);
// The rows of the Dopesheet read again where the text of the view on show changed since their last read. 1 where this
// call read them again (skeleton_editor.c)
static int skeleton_editor_sheet_followed(void);
// 1 where a key of the active animation has its statement at `line`, from a binary search (skeleton_editor.c)
static int skeleton_editor_line_named(unsigned int line);
// the line of the cursor of the view on show, from 1, and 0 where it has none (skeleton_editor.c)
static unsigned long long skeleton_editor_cursor_line(void);
// The call with `held` 1 reads that line once, and each caller takes it until the call with `held` 0. Each other read
// of the line waits for the ring of the texts (skeleton_editor.c)
static void skeleton_editor_cursor_hold(int held);
// The selection and the record on show of the Dopesheet found from the cursor of the text in `skeleton`, before the
// read of its rows (skeleton_editor.c)
static void skeleton_editor_sheet_target_found(const Reddo2dSkeleton *skeleton);
// 1 where the Dopesheet shows the key `key`. Its record shows, and the filters of the Dopesheet show at least one curve
// of its timeline (skeleton_editor.c)
static int skeleton_editor_sheet_key_kept(const Reddo2dSkeleton *skeleton, const Reddo2dKey *key);
// The rows of the Dopesheet read again where the cursor moved to another line that holds no key, while the Dopesheet
// is on show. 1 where this call read them again (skeleton_editor.c)
static int skeleton_editor_sheet_tracked(void);
// the view on show at the foot, R2D_SKELETON_EDITOR_DOPESHEET or R2D_SKELETON_EDITOR_GRAPH (skeleton_editor.c)
static unsigned int skeleton_editor_foot(void);
// the rows of the view on show at the foot read again from the text (skeleton_editor.c)
static void skeleton_editor_foot_read(void);
// the place in the animations of `skeleton` of the active animation, REDDO2D_NONE where the text has none of its name
// (skeleton_editor.c)
static unsigned int skeleton_editor_animation_found(const Reddo2dSkeleton *skeleton);
// 1 where the selection holds the key whose statement is at `line` from 1, else 0 (skeleton_editor.c)
static int skeleton_editor_key_selected(unsigned int line);
// The lines of the selection sorted once and kept once each. Then each key of the Dopesheet and of the Graph stands
// selected where the selection holds its line (skeleton_editor.c)
static void skeleton_editor_selection_sorted(void);
// The key whose statement is at `line` chosen. Without `adds`, a key outside the selection becomes the whole selection.
// With `adds`, the key joins the selection, or leaves it where the selection holds it (skeleton_editor.c)
static void skeleton_editor_line_chosen(unsigned int line, int adds);

// Each row of a curve of the Graph given the points of the same curve in the store: their place and their count.
// A store of another animation gives none (skeleton_editor.c)
static void skeleton_editor_store_matched(void);
// the points of the curves in the store, and whether the store holds (skeleton_editor.c)
static const R2dSkeletonGraphPoint *skeleton_editor_store_points(void);
static int skeleton_editor_store_held(void);
// The box of the plot moved to the frame `frame` and the value `value`. The selection is the selection at the start
// of the box, and each key of a curve on show that the box holds (skeleton_editor.c)
static void skeleton_editor_plot_swept(float frame, float value);

// The column at the left edge of the Dopesheet and the count of columns across it, each kept inside the frames of the
// animation (skeleton_editor.c)
static void skeleton_editor_sheet_viewed(float *from_out, float *across_out);
// The columns of the Dopesheet moved so that the frame on show stands at its left edge where it stands outside them.
// Only while Current is on (skeleton_editor.c)
static void skeleton_editor_sheet_current_kept(void);
// the bits of the types that the filters of the tree take out now
static unsigned int tree_filter_bits(void);
// the matches of the search of the tree found again, and the text of its field taken as the search
static void tree_searched(void);
static void tree_search_typed(void);
// What the pane of Find and replace shows. Then the text of an open field of the pane goes into the pane. The matches
// are then old where the text of the view changed, and the next step finds them again (skeleton_editor.c)
static R2dSkeletonReplaceShown skeleton_editor_replace_shown(void);
// The floating Weights pane as the view shows it. The next call reads the table of its weights again where the text or
// the selection changed, and then answers 1. Then comes the end of a drag of a slider. Last come the bones that Bind
// holds, a bit for each, or NULL while it holds none (skeleton_editor.c)
static R2dSkeletonWeightsShown skeleton_editor_weights_shown(void);
static int skeleton_editor_weights_followed(void);
static void skeleton_editor_weights_released(void);
static const unsigned long long *skeleton_editor_weights_bound(void);
// The bones of the mesh `from` bound to the new mesh `mesh` in the pose `pose`, with the weights of Auto. 1, or 0 where
// the pool has no cell (skeleton_editor.c)
static int skeleton_editor_weights_kept(const Reddo2dPose *pose, const Reddo2dEditMesh *from, Reddo2dEditMesh *mesh);
// 1 while the Weights tool works on the weights of the selection, and the change of the tool from `from` to `to`
// (skeleton_editor.c)
static int skeleton_editor_weighing(void);
static void skeleton_editor_weights_tooled(unsigned int from, unsigned int to);
static const char *skeleton_editor_replace_text(unsigned int field);
static void skeleton_editor_replace_typed(void);
static void skeleton_editor_replace_aged(void);
static void skeleton_editor_replace_followed(void);
// The image preview of the tree. The first two give the frame that shows and a row of its pixels. The next two give
// whether it holds the pose bake, and the time of the end of a rest. Then the clock at `now_ms` ends a rest, 1 where
// the image came.
//
// The tree changed, and no row is under the pointer until it moves. Next, the pose shows the attachment
// of the row, and its image draws from the pose bake. Last, the pose bake ended, and the image with it
// (skeleton_editor.c)
static R2dSheetFrame skeleton_editor_picture_frame(void);
static int skeleton_editor_picture_row(const WindowImageRowCfg *args);
static int skeleton_editor_picture_viewed(void);
static unsigned long long skeleton_editor_picture_deadline(void);
static int skeleton_editor_picture_followed(unsigned long long now_ms);
static void skeleton_editor_picture_aged(void);
static void skeleton_editor_picture_found(const Reddo2dSkeleton *skeleton, const Reddo2dPose *pose);
static void skeleton_editor_picture_posed(const Reddo2dSkeleton *skeleton, Reddo2dPose *pose);
static void skeleton_editor_picture_drawn(void);
static void skeleton_editor_picture_ended(void);
// 1 where the view setting `at` of the Dopesheet is on, R2D_SKELETON_SETTING_*. The editor keeps the settings that
// differ from their first state (skeleton_editor.c)
static int skeleton_editor_setting_on(unsigned int at);
// 1 where the bone `bone` is active and so shows in the viewport, the Dopesheet and the Graph. The read of the tree
// finds the active bones (skeleton_editor.c)
static int skeleton_editor_bone_shown(unsigned int bone);
// 1 where the active skin shows the key `key`. A key of a bone shows where the bone is active. A deform key shows where
// its skin is `default` or the active skin, or where Show all skin attachments is on. Each other key shows
// (skeleton_editor.c)
static int skeleton_editor_active_kept(const Reddo2dSkeleton *skeleton, const Reddo2dKey *key);
// While Sync is on, the columns of the Dopesheet and the frames of the plot of the Graph agree. A change of the plot
// since the last call moves the columns, and then the plot takes the columns (skeleton_editor.c)
static void skeleton_editor_sync_viewed(void);
// 1 where Sync of the Dopesheet is on (skeleton_editor.c)
static int skeleton_editor_synced(void);
// The table of the curves on show in the Graph, made from its rows and sorted once (skeleton_editor.c)
static void skeleton_editor_sync_found(const Reddo2dSkeleton *skeleton);
// 1 where the Graph shows a curve of the timeline `timeline` of the record at `target`, or where Sync is off
// (skeleton_editor.c)
static int skeleton_editor_sync_kept(unsigned int target, unsigned int timeline);
// The ends of the loop range into `start_out` and `end_out`, and 1 where it has both and the start is before the end.
// Else 0, with the first frame and the last (skeleton_editor.c)
static int skeleton_editor_loop_range(unsigned int *start_out, unsigned int *end_out);
// 1 where a drag of the Favor slider holds, else 0 (skeleton_editor.c)
static int skeleton_editor_favor_held(void);
// the drag of the Favor slider ended, with the slider at its place (skeleton_editor.c)
static void skeleton_editor_favor_released(void);
// The mode of the Favor slider, R2D_SKELETON_FAVOR_*, and its place, 0 at its middle where it holds no keys
// (skeleton_editor.c)
static unsigned int skeleton_editor_favor_mode(void);
static float skeleton_editor_favor_place(void);

// the one take of the key edits (skeleton_editor.c)
static R2dSkeletonTake *skeleton_editor_keys_take(void);
// The take of the body of the active animation from the text of the view on show. Each key with a line of the
// selection stands selected in the take. 1, or 0 where the selection is empty or the text does not read
// (skeleton_editor.c)
static int skeleton_editor_keys_taken(void);
// The take of the whole body of the active animation, with each key as the selection holds it. 1, or 0 where no
// animation is active or the text does not read (skeleton_editor.c)
static int skeleton_editor_keys_whole_taken(void);
// The take given back its keys of the press, where Offset changed them
static void skeleton_editor_offset_restored(void);
// The press of a drag of keys. It marks the keys that Shift of Spine carries, and it keeps the keys of the take for
// Offset
static void skeleton_editor_drag_kept(void);
// Offset of Spine on the take: the selected keys moved `shift` seconds inside the loop of the animation. A write with
// no shift then puts them into the text. 1, or 0 where the keys or the text have no room
static int skeleton_editor_offset_wrapped(double shift);
// The keys of the take written with no shift over the body in the text, as the step of undo `drag`. The cursor of the
// view then goes back to its line. Where it is after the body, it moves by the lines that the body gained or lost. 1
// where the text changed (skeleton_editor.c)
static int skeleton_editor_keys_placed_written(unsigned int drag);
// Adjust of Spine for the move `set` of a drag in animate mode. The selected keys of the timeline of the tool on each
// bone take the change of that bone. The body goes into the text as
// the step of undo `drag`. 1 where the text changed. 0 where Adjust is off, the tool is Shear, or no selected key
// is on that timeline (skeleton_editor.c)
static int skeleton_editor_adjusted(const R2dSkeletonBonesSet *set, unsigned int drag);
// The keys of the take written by `write` with the selected keys `shift` seconds on, over the body in the text. `drag`
// is the step of undo of the replace. 1 where the text changed. Then the selection holds the new lines of the selected
// keys, and the Dopesheet and the Graph read again (skeleton_editor.c)
static int skeleton_editor_keys_written(unsigned int write, double shift, unsigned int drag);
// The selected keys of the take scaled in time by `factor` from the time `pivot`, written as
// skeleton_editor_keys_written writes them. 1 where the text changed (skeleton_editor.c)
static int skeleton_editor_keys_scaled(double pivot, double factor, unsigned int drag);
// The cursor of the text put back after a write of a drag of the Graph. It goes to the new line of the key that it was
// on, or keeps its place against the body. Thus the Graph keeps its record. None where no drag of the Graph holds
// (skeleton_editor.c)
static void skeleton_editor_curve_cursor_kept(void);
// the drag and the box of the keys of the Graph ended (skeleton_editor.c)
static void skeleton_editor_curve_released(void);
// 1 where a drag of the keys of the Graph holds, else 0 (skeleton_editor.c)
static int skeleton_editor_curve_held(void);
// the drag of the keys and the box of the Dopesheet ended (skeleton_editor.c)
static void skeleton_editor_keys_released(unsigned long long now_ms);
// The box of the drag kept where its release at `now_ms` comes a pause after its last move (skeleton_editor.c)
static void skeleton_editor_box_kept(unsigned long long now_ms);
// 1 while a drag of an edge of a kept box holds (skeleton_editor.c)
static int skeleton_editor_box_edge_held(void);
// The selected keys scaled by the edge of the drag at the frame `place`, by whole frames unless `free`. 1 where the
// text changed (skeleton_editor.c)
static int skeleton_editor_box_edge_moved(float place, int free);
// the drag of an edge ended, and each kept box scaled as the keys were (skeleton_editor.c)
static void skeleton_editor_box_edge_released(void);
// The keys of the timelines whose bits `timelines` holds for each bone, at the frame on show, written into the body of
// the active animation. Where `lines` is not NULL, its `lines_count` sorted lines of keys give the timelines. The
// values are those of the pose at that frame, with its changes. `drag` is the step of undo of the replace. 1 where the
// text changed (skeleton_editor.c)
static int skeleton_editor_keys_put(unsigned int *timelines, const unsigned int *lines, unsigned int lines_count,
                                    unsigned int drag);
// The viewport posed again after a move of a deform. Auto Key keys each deform first, with the step of undo `drag`. 1
// where the text changed (skeleton_editor.c)
static int skeleton_editor_deform_automatic(unsigned int drag);
// Each attachment and each color of a `slot`, and each inherit of a bone, that waits for a key takes it. The key
// goes at the frame on show, with the step of undo `drag`. 1 where the text changed (skeleton_editor.c)
static int skeleton_editor_visible_key(unsigned int drag);
// the `slot` of each attachment of `skeleton` read, and the attachment of each `slot` in its setup pose
// (skeleton_editor.c)
static void skeleton_editor_visible_setup(const Reddo2dSkeleton *skeleton);
// the attachment keys of the animation `animation` of `skeleton` read (skeleton_editor.c)
static void skeleton_editor_visible_keys(const Reddo2dSkeleton *skeleton, unsigned int animation);
// The paperclip icons of the attachments in the tree, and the key buttons of the slots and of the bones. They go
// after the key buttons of the deforms (skeleton_editor.c)
static void skeleton_editor_visible_states(void);
// 1 where the attachment of a `slot` has a change that no key holds, and each such change lost
// (skeleton_editor.c)
static int skeleton_editor_visible_held(void);
static void skeleton_editor_visible_cleared(void);
// the changes of the attachments put into the slots of `pose` (skeleton_editor.c)
static void skeleton_editor_visible_posed(Reddo2dPose *pose);
// each change of an attachment then takes a key at the next put of keys (skeleton_editor.c)
static void skeleton_editor_visible_keying(void);
// The keys of the attachments that wait for the put into the take `take`, and 1 into `any` where there is one. 1, or 0
// where the take has no room (skeleton_editor.c)
static int skeleton_editor_visible_put(const R2dSkeletonKeyPutCfg *put);
// The put of keys ended. The changes that it keyed go where `written` is 1 (skeleton_editor.c)
static void skeleton_editor_visible_keyed(int written);
// The value `word` for the key `key_word` of the statement of the `slot` `slot` in the text of the view `key`, NULL to
// take the key out. `drag` is the step of undo. 1 where the text changed (skeleton_editor.c)
static int skeleton_editor_slot_word_put(const char *key, unsigned int slot, const char *key_word, const char *word,
                                         unsigned int drag);
// The same for the statement at the line `line` from 1 of that text (skeleton_editor.c)
static int skeleton_editor_line_word_put(const char *key, unsigned int line, const char *key_word, const char *word,
                                         unsigned int drag);
// The statement of a new event put into the text of the view `key`. The answer is its line, 0 for none
// (skeleton_editor.c)
static unsigned int skeleton_editor_event_written(const char *key);
// The properties of the picked event into `shown_out` (skeleton_editor.c). The next calls are in that file too
static void skeleton_editor_event_shown(R2dSkeletonEventShown *shown_out);
// The text of the field `field` of the picked event, NULL where it takes no change. The two calls after it put the text
// of the open field, and step its number. Each gives 1 where the text of the view changed
static const char *skeleton_editor_event_text(unsigned int field);
static int skeleton_editor_event_typed(unsigned int field, const char *text, unsigned long long length);
static int skeleton_editor_event_stepped(unsigned int field, float steps);
// The keys of the events of the animation `animation` of `skeleton` read
static void skeleton_editor_event_keys(const Reddo2dSkeleton *skeleton, unsigned int animation);
// the state of the key button of each event in the tree
static void skeleton_editor_event_states(void);
// 1 where an event has a change that no key holds, and those changes lost
static int skeleton_editor_event_held(void);
static void skeleton_editor_event_cleared(void);
// Each change then takes a key at the next put of keys. The next two put those keys and end the put, as the calls for
// the attachments do
static void skeleton_editor_event_keying(void);
static int skeleton_editor_event_put(const R2dSkeletonKeyPutCfg *put);
static void skeleton_editor_event_keyed(int written);
// The name of each event with a key at the frame on show put on show, as a playback meets it at the time `now_ms`. The
// next one takes each name whose time ends, and gives 1 where one went. The last one gives the time that the first name
// ends, 0 for no name
static void skeleton_editor_event_passed(unsigned long long now_ms);
// the sounds of the event keys read again for a play (skeleton_editor.c)
static void skeleton_editor_event_sounded(void);
// what the Audio pane shows (skeleton_editor.c)
static R2dSkeletonAudioShown skeleton_editor_audio_shown(void);
// the folder of the file of the editor, or `.`, put into the PATH_MAX_LEN bytes at `folder` (skeleton_editor.c)
static void skeleton_editor_folder(char *folder);
static int skeleton_editor_event_faded(unsigned long long now_ms);
static unsigned long long skeleton_editor_event_deadline(void);
// 1 where the selected attachment can take a sequence, and so its rows show (skeleton_editor.c). The next
// calls are in that file too. They give the rows into `shown_out`, and do what the calls for the rows of a constraint
// do
static int skeleton_editor_sequence_offered(void);
static void skeleton_editor_sequence_shown(R2dSkeletonConstraintShown *shown_out);
static const char *skeleton_editor_sequence_text(unsigned int at);
static int skeleton_editor_sequence_typed(unsigned int at, const char *text, unsigned long long length);
static int skeleton_editor_sequence_stepped(unsigned int at, float steps);
static int skeleton_editor_sequence_pressed(unsigned int at, unsigned int word);
static int skeleton_editor_sequence_key(unsigned int at);
// The changes of the sequences that no key holds put on `pose`. The next calls hold, clear and key those changes, as
// the calls for the constraints do
static void skeleton_editor_sequence_posed(Reddo2dPose *pose);
static int skeleton_editor_sequence_held(void);
static void skeleton_editor_sequence_cleared(void);
static void skeleton_editor_sequence_keying(void);
static int skeleton_editor_sequence_put(const R2dSkeletonKeyPutCfg *put);
static void skeleton_editor_sequence_keyed(int written);
// The properties of the picked constraint into `shown_out` (skeleton_editor.c). The next calls are in that
// file too
static void skeleton_editor_constraint_shown(R2dSkeletonConstraintShown *shown_out);
// The text of the number in the row `at`, NULL where it takes no change. The two calls after it put the text of the
// open field, and step the number. Each gives 1 where the text of the view changed
static const char *skeleton_editor_constraint_text(unsigned int at);
static int skeleton_editor_constraint_typed(unsigned int at, const char *text, unsigned long long length);
static int skeleton_editor_constraint_stepped(unsigned int at, float steps);
// the changes that no key holds put on the values of the constraints of `pose`
static void skeleton_editor_constraint_posed(Reddo2dPose *pose);
// what the pencil of the row `at` gives the constraint, one of R2D_SKELETON_CHOOSE_*, NONE for a row with no pencil
static unsigned int skeleton_editor_constraint_choice(unsigned int at);
// 1 where the next press gives a path constraint its target
static int skeleton_editor_constraint_path(void);
// The mode of the next press for a constraint, and the kind of a new one (skeleton_editor.c). The next one ends
// the mode. The last one gives a bit for each kind that New can make for the selected bones
static unsigned int skeleton_editor_choosing(void);
static unsigned int skeleton_editor_choose_kind(void);
static void skeleton_editor_choose_ended(void);
static unsigned int skeleton_editor_choose_offered(void);
// 1 where a constraint has a change that no key holds, and those changes lost
static int skeleton_editor_constraint_held(void);
static void skeleton_editor_constraint_cleared(void);
// Each change then takes a key at the next put of keys. The next two put those keys and end the put, as the calls for
// the events do
static void skeleton_editor_constraint_keying(void);
static int skeleton_editor_constraint_put(const R2dSkeletonKeyPutCfg *put);
static void skeleton_editor_constraint_keyed(int written);
// A bit for each selected constraint, by its place (skeleton_editor.c). The next calls are in that
// file too. They make the picked constraint the selection alone, find the places again in `skeleton` by the names, and
// mark the rows of several in the tree
static unsigned long long skeleton_editor_constraint_picks(void);
static void skeleton_editor_constraint_picks_alone(void);
static void skeleton_editor_constraint_picks_followed(const Reddo2dSkeleton *skeleton);
static void skeleton_editor_constraint_picks_states(void);
// The position `value` for the path constraint at the place `constraint`, whose statement is at the line `line` from 1.
// Setup mode writes it. Animate mode holds it as a change, or keys it with Auto Key. `drag` is the step of undo. 1
// where the text changed
static int skeleton_editor_constraint_positioned(unsigned int constraint, unsigned int line, double value,
                                                 unsigned int drag);
// The position handles of the selected path, with their count into `count_out` (skeleton_editor.c). The next
// calls are in that file too. They give 1 while a press holds a handle, move it to `x`, `y` of `args`, and end the
// press. The move gives 1 where the view changes
static const R2dSkeletonPosition *skeleton_editor_positions(unsigned int *count_out);
static int skeleton_editor_position_held(void);
static int skeleton_editor_position_dragged(const R2dSkeletonEditorCfg *args);
static void skeleton_editor_position_released(void);
// The properties of the picked `slot` into `shown_out` (skeleton_editor.c). The next calls are in that file too
static void skeleton_editor_slot_shown(R2dSkeletonSlotShown *shown_out);
// Slot Color as the view shows it, the digits of its field `field`, and the end of its drag. The next two put a typed
// text into the field, and add `steps` to its number. 1 where the text changed (skeleton_editor.c)
static R2dSkeletonTintShown skeleton_editor_tint_shown(void);
static const char *skeleton_editor_tint_text(unsigned int field);
static void skeleton_editor_tint_released(void);
static int skeleton_editor_tint_typed(unsigned int field, const char *text, unsigned long long length);
static int skeleton_editor_tint_stepped(unsigned int field, float steps);
// The color 0xRRGGBBAA of the picked `slot`, or its dark color 0xRRGGBB where `dark` is 1. Setup mode writes it, and
// animate mode holds it as a change or keys it with Auto Key. `drag` is the step of undo. 1 where the text changed
static int skeleton_editor_slot_colored(unsigned int color, int dark, unsigned int drag);
// 1 where the color of a `slot` has a change that no key holds, and each such change lost
static int skeleton_editor_slot_held(void);
static void skeleton_editor_slot_cleared(void);
// the changes of the colors put into the slots of `pose`
static void skeleton_editor_slot_posed(Reddo2dPose *pose);
// Each change of a color then takes a key at the next put of keys. The next two put those keys from `pose` and end the
// put, as the calls for the attachments do
static void skeleton_editor_slot_keying(void);
static int skeleton_editor_slot_put(const R2dSkeletonKeyPutCfg *put);
static void skeleton_editor_slot_keyed(int written);
// The picked slots of the editor found again in `skeleton` by their names, as a new draw order gives new numbers
static void skeleton_editor_drawn_followed(const Reddo2dSkeleton *skeleton);
// The row of Draw Order found in the new rows of the tree
static void skeleton_editor_drawn_rows(void);
// The keys of the draw order of the animation `animation` of `skeleton` read
static void skeleton_editor_drawn_keys(const Reddo2dSkeleton *skeleton, unsigned int animation);
// The rows under Draw Order put in the order on show, and the state of its key button
static void skeleton_editor_drawn_states(void);
// 1 where the draw order has a change that no key holds, and that change lost
static int skeleton_editor_drawn_held(void);
static void skeleton_editor_drawn_cleared(void);
// the change of the draw order put into `pose`
static void skeleton_editor_drawn_posed(Reddo2dPose *pose);
// The change then takes a key at the next put of keys. The next two put that key and end the put, as the calls for the
// attachments do
static void skeleton_editor_drawn_keying(void);
static int skeleton_editor_drawn_put(const R2dSkeletonKeyPutCfg *put);
static void skeleton_editor_drawn_keyed(int written);
// The slots of each selection of the history and of the groups put at their new numbers `places`
// (skeleton_editor.c)
static void skeleton_editor_selects_slots_moved(const unsigned int *places, unsigned int count);
// The `inherit` keys of the animation `animation` of `skeleton` read (skeleton_editor.c). The next calls are in
// that file too
static void skeleton_editor_inherit_keys(const Reddo2dSkeleton *skeleton, unsigned int animation);
// 1 in animate mode with an animation on show
static int skeleton_editor_inherit_animates(void);
// The code of `inherit` of the bone `bone` at the frame on show, with its change. `setup` is the code of its setup pose
static unsigned int skeleton_editor_inherit_shown(unsigned int bone, unsigned int setup);
// the state of the key button of Inherit for the bone `bone`, one of R2D_SKELETON_EDITOR_KEY_*
static unsigned int skeleton_editor_inherit_state(unsigned int bone);
// 1 where the inherit of a bone has a change that no key holds, and each such change lost
static int skeleton_editor_inherit_held(void);
static void skeleton_editor_inherit_cleared(void);
// the changes of the inherits put into the bones of `pose`
static void skeleton_editor_inherit_posed(Reddo2dPose *pose);
// Each change of an inherit then takes a key at the next put of keys. The next two put those keys and end the put, as
// the calls for the attachments do
static void skeleton_editor_inherit_keying(void);
static int skeleton_editor_inherit_put(const R2dSkeletonKeyPutCfg *put);
static void skeleton_editor_inherit_keyed(int written);
// The code of `codes` as the inherit of each bone whose bit is in `picks`, at the frame on show. With `keys` at 1 or
// Auto Key on, it takes a key. 1 where the text changed
static int skeleton_editor_inherit_changed(const unsigned long long *picks, const unsigned int *codes, int keys);
// The checks of Separate read from the keys of the animation `animation` of `skeleton`. A check that no key holds stays
// up to a change of the animation (skeleton_editor.c). The next two are in that file too
static void skeleton_editor_separate_read(const Reddo2dSkeleton *skeleton, unsigned int animation);
// each check of Separate turned off
static void skeleton_editor_separate_cleared(void);
// a bit for each tool whose keys hold X and Y apart for the bone `bone`
static unsigned int skeleton_editor_separate_tools(unsigned int bone);
// 1 where the color keys of the `slot` `slot` hold the color and the alpha apart
static int skeleton_editor_separate_faded(unsigned int slot);
// for each `slot`, not 0 where its keys hold its color and its alpha apart
static const unsigned int *skeleton_editor_separate_slots(void);
// 1 where the sorted marks of the keys hold `mark`, else 0 (skeleton_editor.c)
static int skeleton_editor_mark_held(unsigned long long mark);
// The state of the key button of the deform of each row of the tree that is an attachment with vertices
// (skeleton_editor.c)
static void skeleton_editor_deform_states(void);
// The skin that a pose of `skeleton` takes: the active skin, or REDDO2D_NONE where none is active or the skeleton has
// no such skin (skeleton_editor.c)
static unsigned int skeleton_editor_skin_of(const Reddo2dSkeleton *skeleton);
// The run `run` put into the text of the view `key` as one step of undo, and its cell given back. The answer is the
// line that the cursor takes, or 0 where the text does not change (skeleton_editor.c)
static unsigned int skeleton_editor_run_put(const char *key, R2dSkeletonRun *run);
// The skeleton of the text of the view `key` given to `use` with `context`. The run `run` takes the text first, and it
// is NULL for a use with no run (skeleton_editor.c)
static void skeleton_editor_text_used(const char *key, void (*use)(const Reddo2dSkeleton *skeleton, void *context),
                                      void *context, R2dSkeletonRun *run);
// The run `run` made by `use` from the text of the view `key`, with `context`, and put there. The cursor stays, and so
// does the pick of the tree. 1 where the text changed (skeleton_editor.c)
static int skeleton_editor_run_stayed(const char *key, R2dSkeletonRun *run,
                                      void (*use)(const Reddo2dSkeleton *skeleton, void *context), void *context);
// 1 where Set Parent shows for the selected bones, and 1 while it takes the next press (skeleton_editor.c)
static int skeleton_editor_bone_parents(void);
static int skeleton_editor_bone_parenting(void);
// The bone whose properties show: that of the cursor, or the first selected bone, or REDDO2D_NONE. Then come whether
// the bone `bone` is a root, and the count of the bones of the text (skeleton_editor.c)
static unsigned int skeleton_editor_bone_lead(void);
static int skeleton_editor_bone_rooted(unsigned int bone);
static unsigned int skeleton_editor_bone_count(void);
// the bones of the bits `picks` put into an empty selection, with the cursor at the line `line` from 1
// (skeleton_editor.c)
static void skeleton_editor_picks_put(const unsigned long long *picks, unsigned long long line);
// 1 where Set Parent shows: a skin is active, and the pick of the tree is an attachment (skeleton_editor.c)
static int skeleton_editor_parent_shown(void);
// 1 where the last press picked an attachment, and the cursor is still on its statement (skeleton_editor.c)
static int skeleton_editor_attachment_held(void);
// Mesh of the picked attachment, one of R2D_SKELETON_MESH_* (skeleton_editor.c)
static unsigned int skeleton_editor_mesh_offered(void);
// The size of the image of `attachment` from the last bake of the file into `size_out`, 0 by 0 where the store has none
// (skeleton_editor.c)
static void skeleton_editor_mesh_image_read(const Reddo2dAttachment *attachment, float *size_out);
// 1 while Edit Mesh is on for the picked mesh (skeleton_editor.c)
static unsigned int skeleton_editor_mesh_editing(void);
// 1 while Edit Mesh shows a frame of its own: the whole image, or Dim or Isolate (skeleton_editor.c)
static int skeleton_editor_mesh_viewed(void);
// 1 where the pose bake stays across the new bake of the file. A tool of Edit Mesh changes no pixel of the whole image
// (skeleton_editor.c)
static int skeleton_editor_mesh_still(void);
// the text of the view given to the pose bake, as Edit Mesh shows it (skeleton_editor.c)
static void skeleton_editor_mesh_text(const EachTextLengthCfg *args);
// the slots of `pose` as Dim and Isolate of Edit Mesh show them (skeleton_editor.c)
static void skeleton_editor_mesh_posed(const Reddo2dSkeleton *skeleton, Reddo2dPose *pose);
// the mesh of Edit Mesh taken again from `skeleton`, the new read of the text (skeleton_editor.c)
static void skeleton_editor_mesh_followed(const Reddo2dSkeleton *skeleton);
// Edit Mesh ended where its mesh is no longer the pick. 1 where it ended (skeleton_editor.c)
static int skeleton_editor_mesh_left(void);
// Edit Mesh and its drag ended with no draw, before another file shows (skeleton_editor.c)
static void skeleton_editor_mesh_dropped(void);
// Whether a drag of Edit Mesh holds, and its move to `x`, `y`. 1 where the text or the view changed. The release writes
// the edge that the drag made (skeleton_editor.c)
static int skeleton_editor_mesh_held(void);
static int skeleton_editor_mesh_dragged(float x, float y, float grip, unsigned int keep);
static void skeleton_editor_mesh_released(void);
// The vertices of Edit Mesh in the box `box` selected. 1, or 0 while the mode is off (skeleton_editor.c)
static int skeleton_editor_mesh_boxed(const float *box, int adds);
// 1 where the selected attachment of the viewport is a mesh (skeleton_editor.c)
static int skeleton_editor_mesh_shaped(void);
// The edges of the mesh `selected` of `skeleton`, and of each mesh with Wireframe on, kept for the viewport.
// REDDO2D_NONE selects none (skeleton_editor.c)
static void skeleton_editor_wires_read(const Reddo2dSkeleton *skeleton, unsigned int selected);
// 1 where the attachment `attachment` of the last read has the same vertices as another mesh
// (skeleton_editor.c)
static unsigned int skeleton_editor_wire_shared(unsigned int attachment);
// the edges of the last read, into `shown` (skeleton_editor.c)
static void skeleton_editor_wires_shown(R2dSkeletonEditorShown *shown);
// The block of the mesh at the line `line` from 1 written with the vertices `made`, and with the rotation, `scaleX` and
// `scaleY` at `transform`. The next replace of the view takes it (skeleton_editor.c)
static void skeleton_editor_mesh_shape_put(const R2dSkeletonVertexRead *read, const Reddo2dSkeleton *skeleton,
                                           const Reddo2dEditVertices *made, unsigned int line, const float *transform);
// the mesh of Edit Mesh as the viewport shows it, into `shown` (skeleton_editor.c)
static void skeleton_editor_mesh_shown(R2dSkeletonMeshShown *shown);
// the settings of Trace, into `shown` (skeleton_editor.c)
static void skeleton_editor_mesh_trace_shown(R2dSkeletonMeshShown *shown);
// the pose bake begun from the text of `args` (skeleton_editor.c)
static void skeleton_editor_pose_begun(const EachTextLengthCfg *args);
// 1 while Set Parent takes the next press in the tree (skeleton_editor.c)
static int skeleton_editor_parenting(void);
// The options that the pane of Duplicate shows, the bits of REDDO2D_DUPLICATE_* (skeleton_editor.c)
static unsigned int skeleton_editor_duplicate_offers(void);
// The pane of Delete, Rename and Duplicate of the tree closed with no change (skeleton_editor.c). The next one gives
// what the pane shows, and the edits that the selection takes. The last two are the name in the field of Rename, NULL
// while Rename does not ask, and a typed name
static void skeleton_editor_tree_edit_closed(void);
static void skeleton_editor_tree_edit_shown(R2dSkeletonTreeEditShown *shown_out);
static const char *skeleton_editor_tree_name_text(void);
static void skeleton_editor_tree_name_typed(const char *text);
// The first mesh of `skeleton` whose image the last bake found larger than its statement gives it
// (skeleton_editor.c)
static void skeleton_editor_resize_followed(const Reddo2dSkeleton *skeleton);
// The name of the mesh that the pane of the image resize asks for, NULL while it does not show
// (skeleton_editor.c)
static const char *skeleton_editor_resize_shown(void);
// The numbers of the transform tools read again, where the text, the cursor, the frame or a change of a bone moved. 1
// where what the fields show changed. The next five are in skeleton_editor.c too
static int skeleton_editor_values_followed(void);
// The matrices of the selection that the number fields show, NULL for none. `attached` takes 0 for a bone, and one of
// R2D_SKELETON_HANDLE_* for an attachment
#define R2D_SKELETON_HANDLE_REGION 1u
#define R2D_SKELETON_HANDLE_VERTICES 2u
static const Reddo2dEditDrag *skeleton_editor_values_drag(unsigned int *attached);
// The numbers of the handles of the tool, or NULL, and the handle that is lit, from 1. Then a place moved onto the line
// of the handle under the press, and the end of the press (skeleton_editor.c)
static const float *skeleton_editor_handles(void);
static unsigned int skeleton_editor_handle_lit(void);
static void skeleton_editor_handle_placed(float *x, float *y);
static void skeleton_editor_handle_released(void);
// the text of each number field in the picked axes into `texts`, NULL for each where no bone is the selection
static void skeleton_editor_values_shown(const char **texts);
// the text of the number that a change of the field `at` works on, NULL where the toolbar does not show the field
static const char *skeleton_editor_value_text(unsigned int at);
// The `length` bytes at `text`, which end in a 0, put as the value of the number field `at`. A `+`, `*` or `/` at the
// start works on the value. 1 where the bone changed, and 0 also for a text that is no number
static int skeleton_editor_value_typed(unsigned int at, const char *text, unsigned long long length);
// the value of the number field `at` moved by `steps` steps, smaller ones for `fine`. 1 where the bone changed
static int skeleton_editor_value_stepped(unsigned int at, float steps, int fine);
// the drag of a number field ended
static void skeleton_editor_values_released(void);
// 1 where a skin is active, else 0 (skeleton_editor.c)
static int skeleton_editor_skinned(void);
// 1 where the picked bone or constraint is the selection, with the cursor on the line of its row
// (skeleton_editor.c)
static int skeleton_editor_link_held(void);
// 1 where New can take the pick of the tree for an attachment: a bone or a `slot` in setup mode
// (skeleton_editor.c)
static int skeleton_editor_new_offered(void);
// the properties of the pick of the tree, one of R2D_SKELETON_PROPERTIES_*, and the row that the pick lights
static unsigned int skeleton_editor_properties(void);
static unsigned int skeleton_editor_picked_row(void);
// The pick of the row `at` of the tree: a bone or a constraint, or none (skeleton_editor.c)
static void skeleton_editor_link_picked(unsigned int at);
// the row `at` of a new tree kept as the row of the picked bone or constraint, where it is that row
static void skeleton_editor_link_found(unsigned int at);
// the visibility dot of each row of the tree that is a skin (skeleton_editor.c)
static void skeleton_editor_skin_states(void);
// The vertices `made` of the attachment that their `slot` shows in `pose` kept as its deform, with no key. The next
// calls up to the marks are in the same file (skeleton_editor.c)
static void skeleton_editor_deform_moved(const Reddo2dSkeleton *skeleton, const Reddo2dPose *pose,
                                         const Reddo2dEditVertices *made);
// each deform that no key holds put into the slots of `pose`
static void skeleton_editor_deform_posed(Reddo2dPose *pose);
// The deforms that no key holds kept as those of a press. The next call puts them into the slots of `pose`, in place
// of those of each move since
static void skeleton_editor_deform_pressed(void);
static void skeleton_editor_deform_press_posed(Reddo2dPose *pose);
// 1 while the editor holds a deform that no key holds, and each such deform lost
static int skeleton_editor_deform_held(void);
static void skeleton_editor_deform_cleared(void);
// each deform that no key holds then takes a key at the next put of keys
static void skeleton_editor_deform_keying(void);
// The keys of the deforms that wait for the put into the take `take`, and 1 into `any` where there is one. 1, or 0
// where the take has no room
static int skeleton_editor_deform_put(const R2dSkeletonKeyPutCfg *put);
// the put of keys ended, with `written` at 1 where the text holds them
static void skeleton_editor_deform_keyed(int written);
// The vertices `set` of the selection that stand off their setup pose marked. The second gives a bit for each, NULL
// in setup mode and while the animation plays
static void skeleton_editor_deform_marked(const Reddo2dSkeleton *skeleton, const Reddo2dEditVertices *set);
static const unsigned long long *skeleton_editor_deform_marks(void);
// Key shown of Spine, with the step of undo `drag`. Each tool of a bone whose timeline has a key on show at the foot
// takes a key at the frame on show. 1 where the text changed (skeleton_editor.c)
static int skeleton_editor_key_shown(unsigned int drag);
// The take of the body of the active animation of `skeleton`, from the text that the read context `context` gives
// (skeleton_editor.c)
static void skeleton_editor_keys_body_taken(const Reddo2dSkeleton *skeleton, void *context);
// The setup of `skeleton` put on `pose`, at the place of the frames of the bake. In animate mode the active animation
// follows at the frame on show, then the changes that no key holds. Last comes the world (skeleton_editor.c)
static void skeleton_editor_posed(const Reddo2dSkeleton *skeleton, Reddo2dPose *pose);
// the bits of the tools of edit.h whose values the bits `changed` of edit.h name (skeleton_editor.c)
static unsigned int skeleton_editor_tools(unsigned int changed);
// each change that no key holds lost (skeleton_editor.c)
static void skeleton_editor_changes_cleared(void);
// The bones on show posed from the text of the view where a bone holds a change. A change of another frame, or of
// setup mode, goes first (skeleton_editor.c)
static void skeleton_editor_changes_followed(void);
// the state of the key button of each tool into `states` (skeleton_editor.c)
static void skeleton_editor_key_states(unsigned int *states);
// A move of some bones in animate mode. Each of the `count` bones at `bones`
// keeps its values of `values` as its change, with its bits of `changed`. Auto Key keys them in one write, as one step
// of undo `drag`. 1 where the text changed (skeleton_editor.c)
static int skeleton_editor_chain_keyed(const unsigned int *bones, unsigned int count, const Reddo2dPoseValues *values,
                                       const unsigned int *changed, unsigned int drag);
// The selection kept as it is in the pose of `press` (skeleton_editor.c). The next nine are in that file too
static void skeleton_editor_bones_begun(const SkeletonEditorPress *press);
// The drag of the attachment that the `slot` `slot` shows, begun at the place of `press` into `drag`. The answer is the
// attachment that takes the change, or REDDO2D_NONE where the tools take none
static unsigned int skeleton_editor_item_begun(const SkeletonEditorPress *press, unsigned int slot,
                                               Reddo2dEditDrag *drag);
// the bone `bone` put into `set`, from the values `from` to `values`, with the bits `changed`
static void skeleton_editor_bones_put(R2dSkeletonBonesSet *set, unsigned int bone, const Reddo2dPoseValues *from,
                                      const Reddo2dPoseValues *values, unsigned int changed);
// the attachment `attachment` put into `set` in the same way
static void skeleton_editor_items_put(R2dSkeletonBonesSet *set, unsigned int attachment, const Reddo2dPoseValues *from,
                                      const Reddo2dPoseValues *values, unsigned int changed);
// the kept selection put into `set`, each with the change of the move `move`
static void skeleton_editor_bones_moved(R2dSkeletonBonesSet *set, const SkeletonEditorMove *move);
// The change `set` given to the bones in the view `key` as the step of undo `drag`, with Compensation where it is on. 1
// where the text changed
static int skeleton_editor_bones_changed(const char *key, const R2dSkeletonBonesSet *set, unsigned int drag);
// the same change with no Compensation, as the Pose tool gives it
static int skeleton_editor_bones_written(const char *key, const R2dSkeletonBonesSet *set, unsigned int drag);
// The drag at the press of the kept bone `at`, with its place in the table into `bone`. NULL after the last
static Reddo2dEditDrag *skeleton_editor_bones_kept(unsigned int at, unsigned int *bone);
// the same for the kept attachment `at`
static Reddo2dEditDrag *skeleton_editor_items_kept(unsigned int at, unsigned int *attachment);
// the line from 1 of the statement of the press
static unsigned int skeleton_editor_bones_line(void);
// The options of Compensation that act in the mode, bits of REDDO2D_COMPENSATE_* (skeleton_editor.c). The
// next three are in that file too
static unsigned int skeleton_editor_compensating(void);
// Images and Bones on until the change ends, for the Create tool on a bone that the skeleton has
static void skeleton_editor_compensate_forced(void);
// the options that the drag on now applied at its last move, 0 for none
static unsigned int skeleton_editor_compensated(void);
// The change `set` in the view `key` with Compensation, as the step of undo `drag`. `changes` takes 1 where the text
// changed. 1, or 0 where Compensation is off, and the caller then writes the bones alone
static int skeleton_editor_compensate_moved(const char *key, const R2dSkeletonBonesSet *set, unsigned int drag,
                                            int *changes);
// the change ended, with its kept text given back
static void skeleton_editor_compensate_released(void);
// 1 where the selection of the bones holds. The bones of the text keep their count, and the cursor stays where the
// last change of the selection left it (skeleton_editor.c)
static int skeleton_editor_picks_held(void);
// 1 where the bone `bone` is in the selection of the bones (skeleton_editor.c)
static int skeleton_editor_bone_picked(unsigned int bone);
// the cursor of the view `key` put on the line `line` from 1, and the bone there stays the selection
// (skeleton_editor.c)
static void skeleton_editor_cursor_placed(const char *key, unsigned long long line);
// 1 while a press of the Create tool or of the length tool holds a bone (skeleton_editor.c). The next three are in
// that file too
static int skeleton_editor_bone_held(void);
// the bone that the press holds dragged to `x`, `y` of `args`, with the keys `keep`. 1 where the text changed
static int skeleton_editor_bone_dragged(const R2dSkeletonEditorCfg *args);
// the press ended
static void skeleton_editor_bone_released(void);
// the place of the tip under the pointer, two numbers in the units of the pose, or NULL for none
static const float *skeleton_editor_bone_tip(void);
// the places of `paste` put onto the selected vertices of the view `key`, as one step of undo. 1 where they changed
// (skeleton_editor.c)
static int skeleton_editor_vertices_pasted(const char *key, const R2dSkeletonVertexPaste *paste);
// The order of the selected vertices followed. A new vertex comes after the others, and one that leaves the selection
// goes (skeleton_editor.c). The next two are in that file too
static void skeleton_editor_order_followed(void);
// the copied transforms and vertices given up, as the clipboard takes keys
static void skeleton_editor_transforms_dropped(void);
// 1 while the paste asks for World or Local
static int skeleton_editor_transforms_asking(void);
// 1 while the pointer is on the viewport (skeleton_editor.c)
static int skeleton_editor_bone_pointing(void);
// the place and the grip of the pointer on the viewport, or NULL while it is off (skeleton_editor.c)
static const R2dSkeletonEditorCfg *skeleton_editor_bone_pointer(void);
// The camera of the viewport, its zoom cleared for another skeleton, and the place of the frame in the world taken from
// `skeleton` (skeleton_editor.c)
static R2dSkeletonCamera skeleton_editor_camera(void);
static void skeleton_editor_camera_cleared(void);
static void skeleton_editor_camera_followed(const Reddo2dSkeleton *skeleton);
// What the Outline pane shows. The next one takes its rectangle away at the end of its time, and gives 1 where it went.
// The last one gives that time, 0 while no rectangle shows (skeleton_editor.c)
static R2dSkeletonOutlineShown skeleton_editor_outline_shown(void);
static int skeleton_editor_outline_faded(unsigned long long now_ms);
static unsigned long long skeleton_editor_outline_deadline(void);
// the toast on show
static R2dSkeletonToastShown s_toast;

static void skeleton_editor_toasted(const R2dSkeletonToast *toast)
{
    EMBED_CALL(r2d_skeleton_toast.put, R2dSkeletonToastCfg, .toast = toast, .shown = &s_toast);
}

// The viewport options that are on, each at its bit. Then whether the option `column` of the kind `kind` is on, and
// the kind of the attachment type `type` (skeleton_editor.c)
static unsigned int skeleton_editor_options(void);
static int skeleton_editor_option_on(unsigned int kind, unsigned int column);
// The line from 1 of the bone under the pointer while the option hides the bones, or 0. Then the name tags on show,
// with their count (skeleton_editor.c)
static unsigned long long skeleton_editor_bone_hovered(void);
static unsigned int skeleton_editor_tags_read(const R2dSkeletonTag **tags_out);
// The place of a region in `values` rounded to a whole or a half pixel. It acts while Pixels is on and `changed` has a
// bit of the place (skeleton_editor.c)
static void skeleton_editor_region_snapped(Reddo2dPoseValues *values, unsigned int changed);
// a new selection put on the history of the selection (skeleton_editor.c)
static void skeleton_editor_selects_followed(void);
// the history and the groups of the selection emptied (skeleton_editor.c)
static void skeleton_editor_selects_cleared(void);
// 1 where the selection has the attachment of the `slot` `slot`, else 0 (skeleton_editor.c)
static int skeleton_editor_slot_picked(unsigned int slot);
// the `slot` of the first selected attachment, or REDDO2D_NONE (skeleton_editor.c)
static unsigned int skeleton_editor_slot_first(void);
// the first selected bone in the order of the text, or REDDO2D_NONE (skeleton_editor.c)
static unsigned int skeleton_editor_bone_first(void);
// the line from 1 of the row of the attachment that the `slot` `slot` shows, or 0 (skeleton_editor.c)
static unsigned long long skeleton_editor_slot_line(unsigned int slot);
// 1 where the selection has more than one thing, and an attachment is among them (skeleton_editor.c)
static int skeleton_editor_picks_several(void);
// the `slot` that shows the attachment `attachment`, or REDDO2D_NONE (skeleton_editor.c)
static unsigned int skeleton_editor_attachment_slot(unsigned int attachment);
// the rows of the selected bones and attachments marked in the tree (skeleton_editor.c)
static void skeleton_editor_picks_states(void);
// 1 where the selection keeps a row by its identity, and each such row out of the selection. Then come the rows of the
// `count` sorted nodes at `nodes`, put into the selection with `on` at 1 or out of it. The next two say whether an
// animation leads the selection, and whether its checkbox `Layered` is on (skeleton_editor.c)
static int skeleton_editor_rows_taken(void);
static void skeleton_editor_rows_emptied(void);
static void skeleton_editor_nodes_put(const unsigned int *nodes, unsigned int count, int on);
static int skeleton_editor_animation_led(void);
static unsigned int skeleton_editor_animation_layered(void);
static unsigned int skeleton_editor_exports(void);
// The box of the bones ended at the release, and the bones whose origin lies in it selected. The cursor of the text
// goes to the first of them, where it is on none of them (skeleton_editor.c)
static void skeleton_editor_picks_released(void);
// The statement of a bone at the line `line` of the view `key`, from 0, written with the values of `values` that the
// bits of `changed` name. The view takes the line as a replace in the step of undo `drag`. 1 where the text changed
// (skeleton_editor.c)
static int skeleton_editor_line_written(const char *key, unsigned long long line, const Reddo2dPoseValues *values,
                                        unsigned int changed, unsigned int drag);
// The drag of the Pose tool begun on the bone `bone` of `skeleton`, from `pose`. The chain is each selected bone
// above the bone, then the bone (skeleton_editor.c)
static void skeleton_editor_chain_begun(const Reddo2dSkeleton *skeleton, const Reddo2dPose *pose, unsigned int bone);
// a move of the drag of the Pose tool to `x`, `y`, with the turn of each bone of the chain into `set`
// (skeleton_editor.c)
static void skeleton_editor_chain_dragged(float x, float y, R2dSkeletonBonesSet *set);
// The rows of the Graph of the active animation of `skeleton` made, where the Graph is on show
// (skeleton_editor.c)
static void skeleton_editor_graph_made(const Reddo2dSkeleton *skeleton);
// The rows of the Graph read again where the Graph is on show and the cursor moved to another line since their last
// read. 1 where this call read them again (skeleton_editor.c)
static int skeleton_editor_graph_followed(void);
// each key of the Graph selected where the selection holds its line (skeleton_editor.c)
static void skeleton_editor_graph_selected(void);
// The rows of the Graph read again from the text of the view on show. None where the Graph is not on show or no
// animation is active (skeleton_editor.c)
static void skeleton_editor_graph_read(void);
// The rise `rise` of a drag of keys with the snaps of Spine, within the values `args->snap` of the pointer. `row` is
// the row of the key of the press, `start` its value at the press, and `anchored` 1 where a key holds the press.
// Shift and Alt flip key snapping for the move. The snap goes to the white line of the Graph (skeleton_editor.c)
static float skeleton_editor_rise_snapped(const R2dSkeletonEditorCfg *args, float rise, unsigned int row, float start,
                                          int anchored);
// The mask of the filters of the view `foot` at the foot, the bits of R2D_SKELETON_FILTER_*
// (skeleton_editor.c)
static unsigned int skeleton_editor_filter_mask(unsigned int foot);
// the filters of the view `foot` at the foot, with the tool of the main toolbar (skeleton_editor.c)
static R2dSkeletonFilter skeleton_editor_filter_read(unsigned int foot);
// 1 where the filters of the view `foot` at the foot show the curve `value` of the row of a timeline `sheet`
// (skeleton_editor.c)
static int skeleton_editor_filter_passed(const Reddo2dSkeleton *skeleton, const Reddo2dDopesheetRow *sheet,
                                         unsigned int value, unsigned int foot);
// The dot of the curve row `row` set where `set` is 1, and else cleared. A set past the room of the dots leaves it
// clear (skeleton_editor.c)
static void skeleton_editor_graph_dot_put(const R2dSkeletonGraphRow *row, int set);
// The dot of each row of the Graph from the set dots. A record shows its dot where any of its curves does, and the
// overview where any curve does (skeleton_editor.c)
static void skeleton_editor_graph_dots_read(void);
// The plot fitted to the keys and the handles of the curves whose dot is on. Where `selected` is 1, it fits the
// selected keys alone. Where those curves hold no selected key, it fits each key (skeleton_editor.c)
static void skeleton_editor_graph_fitted(int selected);

// What a drag of Edit Mesh does: nothing, the move of the selected vertices, or a new edge. It also moves a vertex of
// New, or a setting of Trace
#define SKELETON_MESH_DRAG_NONE 0u
#define SKELETON_MESH_DRAG_MOVE 1u
#define SKELETON_MESH_DRAG_EDGE 2u
#define SKELETON_MESH_DRAG_NEW 3u
#define SKELETON_MESH_DRAG_TRACE 4u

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

// 1 where the viewport shows the whole image with no deformation: Deformed is off, or New is on
// (skeleton_editor.c)
static int skeleton_editor_mesh_flat(void);
// The place `x`, `y` of the frame on the image of `mesh` into `image_out`. The answer is the count of units of the
// image in a unit of the frame there, or 0 for a mesh with no area (skeleton_editor.c)
static float skeleton_editor_mesh_image_at(const Reddo2dEditMesh *mesh, float x, float y, float *image_out);
// the place `image` on the image in the frame into `place_out`, while the viewport shows the whole image
// (skeleton_editor.c)
static void skeleton_editor_mesh_placed(const float *image, float *place_out);
// The sides of the image near a vertex of the drag, while Deformed is on. The answer holds the two ends of each in the
// frame, and their count goes into `count_out` (skeleton_editor.c)
static const float *skeleton_editor_mesh_borders(unsigned int *count_out);
// The change `change` of the mesh whose statement is at the line `line` of the view `key`, put into its text. The rest
// is as for skeleton_editor_mesh_changed, and the pick stays. The new line of the statement, or 0 where the change
// refuses (skeleton_editor.c)
static unsigned int skeleton_editor_mesh_line_changed(const char *key, unsigned int line,
                                                      int (*change)(const Reddo2dEditCfg *args),
                                                      const Reddo2dEditCfg *args, unsigned int drag);
// The change `change` of the mesh written into the text of the view on show. `args` has the values that the change
// takes. The change works on `mesh_read` of `args`, or on the mesh of the text where that is NULL. `drag` is the step
// of undo of the write. The mesh of the edit mode is then the new mesh. 1, or 0 where the change refuses
// (skeleton_editor.c)
static int skeleton_editor_mesh_changed(int (*change)(const Reddo2dEditCfg *args), const Reddo2dEditCfg *args,
                                        unsigned int drag);
// the viewport shown again after the options or New changed what it shows (skeleton_editor.c)
static void skeleton_editor_mesh_reviewed(void);
// the settings of Trace turned on or off. They go on with a new hull. 1 where the text changed
// (skeleton_editor.c)
static int skeleton_editor_mesh_trace_turned(void);
// the drag and New ended with no change of the text (skeleton_editor.c)
static void skeleton_editor_mesh_tools_ended(void);

static SkeletonEditor s_skeleton_editor;

// the find `find` with `.kinds`, `.kind` and the like in the rows of the tree on show
#define TREE_FOUND(find_, ...)                                                                                         \
    EMBED_CALL(find_, R2dSkeletonTreeFindCfg, .rows_read = s_skeleton_editor.tree,                                     \
               .places_read = s_skeleton_editor.tree_places, .count = s_skeleton_editor.rows, __VA_ARGS__)

// The first row of the kinds `kinds` whose statement is at the line `line` from 1, or the count of the rows for none
static unsigned int tree_row_lined(unsigned int kinds, unsigned long long line)
{
    return TREE_FOUND(r2d_skeleton_tree_find.lined, .kinds = kinds, .line = line);
}

// The row of the kind `kind` at the place `place`, or the count of the rows for none. For a constraint it is the row
// under Constraints
static unsigned int tree_row_placed(unsigned int kind, unsigned int place)
{
    return TREE_FOUND(r2d_skeleton_tree_find.placed, .kind = kind, .place = place);
}

// the node of the row `row` of the tree, REDDO2D_NONE for a row that is no node
static unsigned int tree_row_node(unsigned int row)
{
    return TREE_FOUND(r2d_skeleton_tree_find.node, .at = row);
}

// the box of a drag whose first place and last place are at `drag`, x and y of each
static Reddo2dSelectBox skeleton_editor_box(const float drag[4])
{
    return EMBED_CALL(reddo2d_box_select.dragged, Reddo2dBoxSelectCfg, .from = {drag[0], drag[1]},
                      .to = {drag[2], drag[3]});
}

// the kind of an attachment of the type `type` for the viewport options, R2D_SKELETON_OPTION_IMAGES or _OTHERS
static unsigned int skeleton_editor_option_kind(unsigned int type)
{
    return EMBED_CALL(r2d_skeleton_frame_outline.imaged, R2dSkeletonFrameOutlineCfg, .type = type)
               ? R2D_SKELETON_OPTION_IMAGES
               : R2D_SKELETON_OPTION_OTHERS;
}

// the row `row` that a find gives, with REDDO2D_NONE for none
static unsigned int tree_row_kept(unsigned int row)
{
    return (row < s_skeleton_editor.rows) ? row : REDDO2D_NONE;
}

static SkeletonMeshEdit s_skeleton_mesh = {.options = R2D_SKELETON_MESH_TRIANGLES,
                                           .trace = {.detail = 30u, .concavity = 50u, .refinement = 20u, .alpha = 10u}};

// the keys of the views of the tabs open as a skeleton, and their count
static char s_tabs[R2D_SKELETON_EDITOR_TABS][NAME_MAX_LEN];
static unsigned int s_tab_count;

// the place of the key `key` in the tabs open as a skeleton, R2D_SKELETON_EDITOR_TABS where it has none
static unsigned int skeleton_tab_at(const char *key)
{
    unsigned int found = R2D_SKELETON_EDITOR_TABS;
    for (unsigned int at = 0u; at < s_tab_count; at += 1u)
    {
        found =
            EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = s_tabs[at], .other = key, .cap = NAME_MAX_LEN) ? at : found;
    }
    return found;
}

int r2d_skeleton_editor_opened(const R2dSkeletonEditorCfg *args)
{
    if (skeleton_tab_at(args->key) != R2D_SKELETON_EDITOR_TABS)
    {
        return 1;
    }
    if (s_tab_count == R2D_SKELETON_EDITOR_TABS)
    {
        return 0;
    }
    EMBED_CALL(cellul.copy, CatenaFinitaCfg, .dst = s_tabs[s_tab_count], .src = args->key, .cap = NAME_MAX_LEN);
    s_tab_count += 1u;
    return 1;
}

void r2d_skeleton_editor_closed(const R2dSkeletonEditorCfg *args)
{
    const unsigned int at = skeleton_tab_at(args->key);
    if (at == R2D_SKELETON_EDITOR_TABS)
    {
        return;
    }
    // the last key takes the place of the closed one, and the order of the tabs means nothing
    s_tab_count -= 1u;
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = s_tabs[at], .src = s_tabs[s_tab_count], .bytes = NAME_MAX_LEN);
    if (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = s_skeleton_editor.key, .other = args->key, .cap = NAME_MAX_LEN))
    {
        skeleton_editor_mesh_dropped();
        skeleton_editor_selects_cleared();
        r2d_skeleton_transform_closed(args);
        r2d_skeleton_editor_released(args);
        skeleton_editor_changes_cleared();
        skeleton_editor_preview_closed();
        EMBED_CALL(r2d_skeleton_audio.ended, R2dSkeletonAudioCfg, .event = 0u);
        EMBED_CALL(r2d_skeleton_media.ended, R2dSkeletonMediaCfg, .kind = 0u);
        s_skeleton_editor.key[0] = '\0';
    }
}

int r2d_skeleton_editor_is_open(const R2dSkeletonEditorCfg *args)
{
    return skeleton_tab_at(args->key) != R2D_SKELETON_EDITOR_TABS;
}

void r2d_skeleton_editor_shown(const R2dSkeletonEditorCfg *args)
{
    SkeletonEditor *const editor = &s_skeleton_editor;
    char path[PATH_MAX_LEN];
    if (args->root != NULL)
    {
        EMBED_CALL(root_internal.full, JupyterRootCtx, .root = args->root, .relative = args->path, .joined = path);
    }
    else
    {
        EMBED_CALL(cellul.copy, CatenaFinitaCfg, .dst = path, .src = args->path, .cap = PATH_MAX_LEN);
    }
    EMBED_CALL(cellul.copy, CatenaFinitaCfg, .dst = editor->key, .src = args->key, .cap = NAME_MAX_LEN);
    if (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = path, .other = editor->path, .cap = PATH_MAX_LEN))
    {
        return;
    }
    skeleton_editor_mesh_dropped();
    r2d_skeleton_editor_released(args);
    EMBED_CALL(cellul.copy, CatenaFinitaCfg, .dst = editor->path, .src = path, .cap = PATH_MAX_LEN);
    skeleton_editor_camera_cleared();
    editor->head = (R2dSheetHead){0};
    editor->frame = (R2dSheetFrame){0};
    editor->rows = 0u;
    editor->seen = 0u;
    editor->mode = R2D_SKELETON_EDITOR_SETUP;
    editor->span = (R2dSheetSpan){0};
    editor->at = 0u;
    editor->playing = 0;
    s_playback.part = 0.0f;
    s_playback.played = 0;
    editor->field_open = 0;
    // each skeleton begins with its whole animation across the Dopesheet
    editor->sheet_view[0] = 0.0f;
    editor->sheet_view[1] = 0.0f;
    editor->loop_ends[0] = REDDO2D_NONE;
    editor->loop_ends[1] = REDDO2D_NONE;
    editor->sheet_rows = 0u;
    editor->key_count = 0u;
    editor->expansions = 0u;
    editor->sheet_first = 0u;
    editor->selections = 0u;
    editor->anchor = REDDO2D_NONE;
    editor->boxing = 0;
    editor->mark_count = 0u;
    editor->graph_rows = 0u;
    editor->graph_key_count = 0u;
    editor->graph_point_count = 0u;
    editor->graph_first = 0u;
    editor->graph_record[0] = '\0';
    editor->graph_each = 0;
    editor->shown_count = 0u;
    editor->plot[2] = 0.0f;
    editor->skin = REDDO2D_NONE;
    s_skins.active[0] = '\0';
    s_skins.known = 0u;
    s_skins.count = 0u;
    s_skins.held = 0u;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = s_skins.first, .val = 0, .bytes = sizeof(s_skins.first));
    s_skins.serial += 1ULL;
    skeleton_editor_ghosts_cleared();
    editor->group_picked = REDDO2D_NONE;
    editor->event_picked = REDDO2D_NONE;
    editor->event_row = REDDO2D_NONE;
    editor->event_name[0] = '\0';
    editor->file_row = REDDO2D_NONE;
    editor->constraint_picked = REDDO2D_NONE;
    editor->constraint_name[0] = '\0';
    skeleton_editor_constraint_picks_alone();
    editor->slot_picked = REDDO2D_NONE;
    editor->slot_row = REDDO2D_NONE;
    editor->slot_drawn = 0;
    editor->skin_picked[0] = '\0';
    editor->skin_row = REDDO2D_NONE;
    editor->duplicate_open = 0;
    skeleton_editor_tree_edit_closed();
    editor->resize_line = 0u;
    editor->link_kind = REDDO2D_TREE_GROUP;
    editor->link_place = REDDO2D_NONE;
    editor->link_row = REDDO2D_NONE;
    editor->link_under = 0;
    editor->skin_adding = 0;
    editor->link_every = 0;
    editor->link_skin = REDDO2D_NONE;
    editor->attachment_row = REDDO2D_NONE;
    editor->parenting = 0;
    skeleton_editor_choose_ended();
    editor->skins_opened = 0ULL;
    editor->bones_skinned = 0;
    editor->skin_plain = REDDO2D_NONE;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = editor->bones_shown, .val = 0xff, .bytes = sizeof(editor->bones_shown));
    EMBED_CALL(memor.set, MemoriaCfg, .dst = editor->constraints_shown, .val = 0xff,
               .bytes = sizeof(editor->constraints_shown));
    skeleton_editor_hidden_read();
    skeleton_editor_separate_cleared();
    skeleton_editor_changes_cleared();
    // the count of every put is never this, and so the next step reads the head
    editor->count = ~0ULL;
}

static void skeleton_editor_frame_read(void)
{
    SkeletonEditor *const editor = &s_skeleton_editor;
    const int animated = (editor->mode == R2D_SKELETON_EDITOR_ANIMATE) && (editor->span.frames != 0u);
    // past the end of the animation, the bake gives its last frame, and the pose bake draws the pose there
    const unsigned int last = animated ? (editor->span.frames - 1u) : 0u;
    const unsigned int held = (editor->at < last) ? editor->at : last;
    const unsigned int at = animated ? (editor->span.first + held) : editor->head.setup;
    const int framed = (editor->head.refusal_length == 0u) && (editor->head.frames != 0u) && (at != REDDO2D_NONE);
    editor->framed = framed && EMBED_CALL(r2d_sheets.frame, CliServersSheetsCfg, .path = editor->path,
                                          .puts = editor->head.puts, .at = at, .frame_out = &editor->frame);
    if (!editor->framed)
    {
        editor->frame = (R2dSheetFrame){0};
    }
    if (!framed || !EMBED_CALL(r2d_sheets.bones, CliServersSheetsCfg, .path = editor->path, .puts = editor->head.puts,
                               .at = at, .bones_out = editor->bones))
    {
        EMBED_CALL(memor.set, MemoriaCfg, .dst = editor->bones, .val = 0u, .bytes = sizeof(editor->bones));
    }
    const int outlined =
        framed && EMBED_CALL(r2d_sheets.outlines, CliServersSheetsCfg, .path = editor->path, .puts = editor->head.puts,
                             .at = at, .outlines_out = editor->outlines, .places_out = editor->outline_places,
                             .count = REDDO2D_SLOTS, .room = R2D_SKELETON_OUTLINE_VERTICES);
    editor->outline_count = outlined ? editor->head.outlines : 0u;
    editor->pose_serial += 1ULL;
    skeleton_editor_changes_followed();
}

// A new sheet of the file read: its head, the rows of the tree, the active animation, the Dopesheet, and the frame on
// show. 1 where the puts of the file changed
static int skeleton_sheet_read(void)
{
    SkeletonEditor *const editor = &s_skeleton_editor;
    const unsigned long long count = r2d_sheets_count();
    if ((editor->path[0] == '\0') || (count == editor->count))
    {
        return 0;
    }
    editor->count = count;
    const unsigned long long had = editor->head.puts;
    if (!EMBED_CALL(r2d_sheets.head, CliServersSheetsCfg, .path = editor->path, .head_out = &editor->head))
    {
        editor->head = (R2dSheetHead){0};
    }
    if (editor->head.puts == had)
    {
        return 0;
    }
    // the selection of an edit that made or took bones holds for the bones of its bake too
    if ((editor->pick_next != 0u) && (editor->pick_next == editor->head.bones))
    {
        editor->pick_bones = editor->head.bones;
        editor->pick_next = 0u;
    }
    EMBED_CALL(r2d_console.put, R2dConsoleCfg, .text = editor->head.refusal, .length = editor->head.refusal_length);
    skeleton_editor_tree_read();
    skeleton_editor_span_found();
    skeleton_editor_sheet_read();
    skeleton_editor_frame_read();
    return 1;
}

int r2d_skeleton_editor_step(const R2dSkeletonEditorCfg *args)
{
    skeleton_editor_replace_followed();
    const int read = skeleton_sheet_read() | skeleton_editor_tree_followed() | skeleton_editor_mesh_left();
    const int faded =
        skeleton_editor_event_faded(args->now_ms) | skeleton_editor_outline_faded(args->now_ms) |
        EMBED_CALL(r2d_skeleton_toast.faded, R2dSkeletonToastCfg, .shown = &s_toast, .now_ms = args->now_ms);
    const int advanced = skeleton_editor_advanced(args->now_ms) | faded;
    const int followed = skeleton_editor_sheet_followed();
    // the Dopesheet follows the cursor first, and while Sync is on, its read makes the Graph too
    const int tracked = skeleton_editor_sheet_tracked();
    const int graphed = skeleton_editor_graph_followed();
    const int previewed = skeleton_editor_previewed(args->now_ms);
    const int valued = skeleton_editor_values_followed() | skeleton_editor_picture_followed(args->now_ms) |
                       skeleton_editor_weights_followed();
    skeleton_editor_selects_followed();
    skeleton_editor_order_followed();
    return read | advanced | followed | graphed | tracked | previewed | valued;
}

void r2d_skeleton_editor_view(const R2dSkeletonEditorCfg *args)
{
    skeleton_editor_cursor_hold(1);
    skeleton_editor_sync_viewed();
    skeleton_editor_deform_states();
    // the rows of the draw order go to their places before the slots get their states
    skeleton_editor_drawn_states();
    skeleton_editor_visible_states();
    skeleton_editor_event_states();
    skeleton_editor_skin_states();
    skeleton_editor_picks_states();
    skeleton_editor_constraint_picks_states();
    skeleton_editor_ghosts_followed();
    skeleton_editor_metrics_followed();
    skeleton_editor_exporter_followed();
    const SkeletonEditor *const editor = &s_skeleton_editor;
    unsigned int states[REDDO2D_TOOLS];
    skeleton_editor_key_states(states);
    unsigned int position_count = 0u;
    const R2dSkeletonPosition *const positions = skeleton_editor_positions(&position_count);
    *args->shown_out = (R2dSkeletonEditorShown){
        .key = editor->key,
        .head = &editor->head,
        .frame = editor->posed ? &editor->posed_frame : &editor->frame,
        .bones = editor->bones,
        .tool = editor->tool,
        .axes = editor->axes,
        .tree = editor->tree,
        .rows = editor->rows,
        .tree_seen = editor->tree_seen,
        .seen = editor->seen,
        .tree_filter = R2D_SKELETON_TREE_FILTER_ALL & ~tree_filter_bits(),
        .tree_filtering = editor->tree_filtering,
        .tree_filter_open = editor->tree_filter_open,
        .search_text = editor->search_text,
        .search_length = editor->search_length,
        .search_wrong = editor->search_wrong,
        .searching = (editor->search_length != 0ULL) && !editor->search_wrong,
        .search_filters = editor->tree_filtering && editor->search_filters,
        .replace = skeleton_editor_replace_shown(),
        .weights = skeleton_editor_weights_shown(),
        .panes = s_panes,
        .soft = skeleton_editor_soft_shown(),
        .lists = skeleton_editor_lists_shown(),
        .playback = skeleton_editor_playback_shown(),
        .ghosts = skeleton_editor_ghosts_shown(),
        .metrics = skeleton_editor_metrics_shown(),
        .exporter = skeleton_editor_exporter_shown(),
        .outline = skeleton_editor_outline_shown(),
        .toast = s_toast.text,
        .timeline = skeleton_editor_timeline_shown(),
        .audio = skeleton_editor_audio_shown(),
        .moment = skeleton_editor_moment(),
        .part = skeleton_editor_part(),
        .picture = skeleton_editor_picture_frame(),
        .picture_row = s_picture.row,
        .mode = editor->mode,
        .span = &editor->span,
        .at = editor->at,
        .playing = editor->playing,
        .loop = editor->loop,
        .sheet = editor->sheet,
        .sheet_rows = editor->sheet_rows,
        .keys = editor->keys,
        .key_count = editor->key_count,
        .frames = editor->span.frames,
        .sheet_first = editor->sheet_first,
        .boxing = editor->boxing,
        .box = {editor->box[0], editor->box[1], editor->box[2], editor->box[3]},
        .key_states = {states[0], states[1], states[2], states[3]},
        .auto_key = editor->auto_key,
        .compensate = skeleton_editor_compensating(),
        .compensated = skeleton_editor_compensated(),
        .tab = editor->tab,
        .graph = editor->graph,
        .graph_rows = editor->graph_rows,
        .graph_keys = editor->graph_keys,
        .graph_key_count = editor->graph_key_count,
        .graph_points = editor->graph_points,
        .graph_point_count = editor->graph_point_count,
        .graph_first = editor->graph_first,
        .plot = {editor->plot[0], editor->plot[1], editor->plot[2], editor->plot[3]},
        .graph_auto = editor->graph_auto,
        .plot_boxing = editor->plot_boxing,
        .plot_box = {editor->plot_box[0], editor->plot_box[1], editor->plot_box[2], editor->plot_box[3]},
        .graph_axes = R2D_SKELETON_GRAPH_AXES & ~editor->graph_axes_off,
        .graph_snapping = !editor->graph_snap_off,
        .plot_snapped = editor->plot_snapped,
        .plot_snap = editor->plot_snap,
        .graph_shape = editor->graph_shape,
        .graph_stored = skeleton_editor_store_points(),
        .graph_storing = skeleton_editor_store_held(),
        .graph_favor_mode = skeleton_editor_favor_mode(),
        .graph_favor = skeleton_editor_favor_place(),
        .graph_favoring = skeleton_editor_favor_held(),
        .locked = s_skeleton_editor.locked[skeleton_editor_foot()],
        .filter = skeleton_editor_filter_mask(skeleton_editor_foot()),
        .filtering = s_skeleton_editor.filtering[skeleton_editor_foot()],
        .filter_open = s_skeleton_editor.filter_open,
        .sheet_shift = s_skeleton_editor.sheet_shift,
        .sheet_offset = s_skeleton_editor.sheet_offset,
        .sheet_adjust = s_skeleton_editor.sheet_adjust,
        .sheet_current = s_skeleton_editor.sheet_current,
        .view_settings = {skeleton_editor_setting_on(R2D_SKELETON_SETTING_TOOLBAR),
                          skeleton_editor_setting_on(R2D_SKELETON_SETTING_ROWS),
                          skeleton_editor_setting_on(R2D_SKELETON_SETTING_SYNC),
                          skeleton_editor_setting_on(R2D_SKELETON_SETTING_SKIN_ATTACHMENTS),
                          skeleton_editor_setting_on(R2D_SKELETON_SETTING_SKIN_NAMES),
                          skeleton_editor_setting_on(R2D_SKELETON_SETTING_TREE_SKIN),
                          skeleton_editor_setting_on(R2D_SKELETON_SETTING_VIEWPORT_SKIN),
                          skeleton_editor_setting_on(R2D_SKELETON_SETTING_SKELETON_NAMES),
                          skeleton_editor_setting_on(R2D_SKELETON_SETTING_CONFIRM),
                          skeleton_editor_setting_on(R2D_SKELETON_SETTING_DOUBLE),
                          skeleton_editor_setting_on(R2D_SKELETON_SETTING_SCROLL),
                          skeleton_editor_setting_on(R2D_SKELETON_SETTING_TOOLTIPS)},
        .bones_shown = s_skeleton_editor.bones_viewed,
        .field_open = s_skeleton_editor.field_open,
        .field = s_skeleton_editor.field,
        .field_text = s_skeleton_editor.field_text,
        .field_length = s_skeleton_editor.field_length,
        .field_selected = s_skeleton_editor.field_selected,
        .loop_ends = {s_skeleton_editor.loop_ends[0], s_skeleton_editor.loop_ends[1]},
        .sheet_boxes = &s_skeleton_editor.sheet_boxes[0][0],
        .sheet_box_count = s_skeleton_editor.sheet_box_count,
        // the bones that Bind holds stand lit in place of the selection
        .bone_picks = (skeleton_editor_weights_bound() != NULL)
                          ? skeleton_editor_weights_bound()
                          : (skeleton_editor_picks_held() ? editor->bone_picks : NULL),
        .slot_picks = skeleton_editor_picks_held() ? editor->slot_picks : NULL,
        .bone_boxing = skeleton_editor_box_shown(),
        .bone_box = {editor->bone_box[0], editor->bone_box[1], editor->bone_box[2], editor->bone_box[3]},
        .outlines = editor->outlines,
        .outline_count = editor->outline_count,
        .outline_places = editor->outline_places,
        .shape_slot = (editor->shape != 0u) ? (editor->shape - 1u) : REDDO2D_NONE,
        .shape_type = editor->shape_type,
        .shape_closed = editor->shape_closed,
        .shape_constant = editor->shape_constant,
        .vertex_picks = editor->vertex_picks,
        .origin = skeleton_editor_origin(),
        .origin_circled = skeleton_editor_origin_circled(),
        .camera = skeleton_editor_camera(),
        .handles = skeleton_editor_handles(),
        .handle_lit = skeleton_editor_handle_lit(),
        .bone_tip = skeleton_editor_bone_tip(),
        .positions = positions,
        .position_count = position_count,
        .tool_last = editor->tool_last,
        // Edit Path shows only in setup mode, with a path, a `boundingbox` or a clip as the selection
        .path_editing =
            (editor->path_editing && (editor->shape != 0u) && (editor->mode == R2D_SKELETON_EDITOR_SETUP)) ? 1u : 0u,
        .path_tool = editor->path_tool,
        .properties = skeleton_editor_properties(),
        .new_offered = skeleton_editor_new_offered() ? 1u : 0u,
        .parent_offered = skeleton_editor_parent_shown() ? 1u : 0u,
        .mesh_offered = skeleton_editor_mesh_offered(),
        .mesh_wireframe = (skeleton_editor_mesh_offered() != R2D_SKELETON_MESH_NONE)
                              ? editor->tree[editor->attachment_row].wireframe
                              : 0u,
        .mesh_inherits = (skeleton_editor_mesh_offered() == R2D_SKELETON_MESH_LINKED)
                             ? editor->tree[editor->attachment_row].inherits
                             : 0u,
        .picked_row = skeleton_editor_picked_row(),
        .rows_taken = skeleton_editor_rows_taken() ? 1u : 0u,
        .animation_layered = skeleton_editor_animation_layered(),
        .exports = skeleton_editor_exports(),
        .skin_adding = editor->skin_adding ? 1u : 0u,
        .duplicate_open = editor->duplicate_open,
        .duplicate_offers = skeleton_editor_duplicate_offers(),
        .duplicate_options = editor->duplicate_options,
        .duplicate_skin = editor->skin_picked,
        .resize_name = skeleton_editor_resize_shown(),
        .framed = editor->framed,
        .pixels = editor->pixels,
        .options = skeleton_editor_options(),
        .bone_hovered = skeleton_editor_bone_hovered(),
        .pasting = skeleton_editor_transforms_asking(),
        .pointed = skeleton_editor_bone_pointing(),
        .choosing = skeleton_editor_choosing(),
        .choosing_kind = skeleton_editor_choose_kind(),
        .choosing_path = skeleton_editor_constraint_path(),
        .constraint_kinds = skeleton_editor_choose_offered(),
        .parenting = skeleton_editor_parenting()
                         ? R2D_SKELETON_PARENTING_ATTACHMENT
                         : (skeleton_editor_bone_parenting() ? R2D_SKELETON_PARENTING_BONE : 0u),
        .bone_parents = skeleton_editor_bone_parents() ? 1u : 0u};
    args->shown_out->tag_count = skeleton_editor_tags_read(&args->shown_out->tags);
    skeleton_editor_bone_keys_shown(&args->shown_out->bone);
    skeleton_editor_slot_shown(&args->shown_out->slot);
    args->shown_out->tint = skeleton_editor_tint_shown();
    skeleton_editor_event_shown(&args->shown_out->event);
    skeleton_editor_constraint_shown(&args->shown_out->constraint);
    skeleton_editor_picker_shown(&args->shown_out->bone, &args->shown_out->slot, &args->shown_out->picker);
    skeleton_editor_split_shown(&args->shown_out->split);
    skeleton_editor_tree_edit_shown(&args->shown_out->tree_edit);
    args->shown_out->bone_look_count = skeleton_editor_bone_looks(&args->shown_out->bone_looks);
    skeleton_editor_preview_shown(&args->shown_out->preview);
    args->shown_out->vertex_deforms = skeleton_editor_deform_marks();
    skeleton_editor_paths_new_shown(args->shown_out);
    skeleton_editor_mesh_shown(&args->shown_out->mesh);
    skeleton_editor_wires_shown(args->shown_out);
    skeleton_editor_sheet_viewed(&args->shown_out->sheet_from, &args->shown_out->sheet_across);
    skeleton_editor_values_shown(args->shown_out->values);
    skeleton_editor_cursor_hold(0);
}

void r2d_skeleton_editor_picked(const R2dSkeletonEditorCfg *args)
{
    SkeletonEditor *const editor = &s_skeleton_editor;
    // animate mode makes no bone
    const int refused = (args->tool == R2D_SKELETON_TOOL_CREATE) && (editor->mode == R2D_SKELETON_EDITOR_ANIMATE);
    const unsigned int tool = refused ? editor->tool : args->tool;
    const unsigned int before = editor->tool;
    editor->tool_last = (tool != before) ? before : editor->tool_last;
    editor->tool = tool;
    editor->axes = args->axes;
    skeleton_editor_weights_tooled(before, tool);
}

unsigned long long r2d_skeleton_editor_press(const R2dSkeletonEditorCfg *args)
{
    const SkeletonEditor *const editor = &s_skeleton_editor;
    float nearest = args->grip * args->grip;
    unsigned long long line = 0ULL;
    // with the selection of bones off, a press finds none
    const int takes =
        editor->framed && skeleton_editor_option_on(R2D_SKELETON_OPTION_BONES, R2D_SKELETON_OPTION_SELECT);
    const unsigned int bones = takes ? editor->head.bones : 0u;
    for (unsigned int at = 0u; at < bones; at += 1u)
    {
        const Reddo2dBakeBone *const bone = &editor->bones[at];
        // a bone with Select off gives way to what is behind it
        const int shown = skeleton_editor_bone_viewed(at) && skeleton_editor_bone_selects(at);
        // the place of the press along the bone, from 0 at its origin to 1 at its tip
        const float across = bone->x1 - bone->x0;
        const float down = bone->y1 - bone->y0;
        const float along = (across * across) + (down * down);
        const float reach = ((args->x - bone->x0) * across) + ((args->y - bone->y0) * down);
        const float share = arith_min_f32(arith_max_f32(reach / arith_max_f32(along, 1.0f), 0.0f), 1.0f);
        const float off_x = args->x - (bone->x0 + (share * across));
        const float off_y = args->y - (bone->y0 + (share * down));
        const float far = (off_x * off_x) + (off_y * off_y);
        const int nearer = shown && (far <= nearest);
        nearest = nearer ? far : nearest;
        line = nearer ? editor->head.bone_lines[at] : line;
    }
    return line;
}

int r2d_skeleton_editor_row(const WindowImageRowCfg *args)
{
    const SkeletonEditor *const editor = &s_skeleton_editor;
    if (args->page == SKELETON_EDITOR_PREVIEW_PAGE)
    {
        return skeleton_editor_preview_row(args);
    }
    if (args->page == SKELETON_EDITOR_PICTURE_PAGE)
    {
        return skeleton_editor_picture_row(args);
    }
    if (args->page == SKELETON_EDITOR_GHOST_PAGE)
    {
        return skeleton_editor_ghosts_row(args);
    }
    if (args->page != SKELETON_EDITOR_POSED_PAGE)
    {
        return EMBED_CALL(r2d_sheets.row, CliServersSheetsCfg, .path = editor->path, .puts = editor->head.puts,
                          .page = args->page, .x = args->x, .y = args->y, .width = args->width, .row_out = args->out);
    }
    const Raster *const frame = &editor->pose_sheet.pose_bake.frame;
    const int inside = editor->posed && (args->y < frame->height) && (args->x <= frame->width) &&
                       (args->width <= (frame->width - args->x));
    if (inside)
    {
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = args->out,
                   .src = frame->pixels + ((size_t)args->y * frame->width) + args->x,
                   .bytes = (size_t)args->width * sizeof(Color));
    }
    return inside;
}

// Adjust of Spine in a drag of a bone in animate mode. While Adjust is on, a drag with
// Rotate, Translate or Scale changes selected keys. They are those of the timeline of its tool on each bone of the
// drag. Each key takes the change of the drag, and so the keys keep their distances (dopesheet_key.c).
//
// The first move takes the body of the active animation and keeps its keys. Each move starts from the kept keys
// again, and writes the body as one step of undo. A drag with no selected key on that timeline is a change that no key
// holds, as with Adjust off

static R2dSkeletonTakeKept s_adjust_kept;

// A move of Adjust: the change of the bones. Then whether the move is the first of the drag, and whether a key took the
// change
typedef struct
{
    const R2dSkeletonBonesSet *set;
    int begun;
    int adjusted;
} SkeletonAdjustMove;

// The keys of the take from the kept keys, or from a new take of the body at the first move. Then the selected keys
// of the timeline of the tool on the bone take the change of the move
static void adjust_skeleton_used(const Reddo2dSkeleton *skeleton, void *context)
{
    const EachTextLengthCfg *const text = (const EachTextLengthCfg *)context;
    SkeletonAdjustMove *const move = (SkeletonAdjustMove *)text->context;
    R2dSkeletonTake *const take = skeleton_editor_keys_take();
    if (move->begun)
    {
        skeleton_editor_keys_body_taken(skeleton, context);
        EMBED_CALL(r2d_skeleton_take.kept, R2dSkeletonTakeCfg, .take_read = take, .kept = &s_adjust_kept);
    }
    EMBED_CALL(r2d_skeleton_take.restored, R2dSkeletonTakeCfg, .take = take, .kept_read = &s_adjust_kept);
    const unsigned int animation = skeleton_editor_animation_found(skeleton);
    move->adjusted = (take->fps > 0.0) && (animation != REDDO2D_NONE) &&
                     EMBED_CALL(r2d_skeleton_take.adjusted, R2dSkeletonTakeCfg, .take = take, .skeleton = skeleton,
                                .animation = animation, .set = move->set, .tool = s_skeleton_editor.tool);
}

// the skeleton of the text of the view read, and the keys of Adjust changed. The read gives the text on to the use,
// which only reads it
static void adjust_text_read(const EachTextLengthCfg *args)
{
    // the context of the read is not const, and the use reads the text through it and writes nothing
    (void)EMBED_CALL(r2d_skeleton_run.read, R2dSkeletonRunCfg, .text = args->text, .length = args->length,
                     .use = adjust_skeleton_used, .context = (void *)args, .owner = g_skeleton_owner);
}

static int skeleton_editor_adjusted(const R2dSkeletonBonesSet *set, unsigned int drag)
{
    const SkeletonEditor *const editor = &s_skeleton_editor;
    R2dSkeletonTake *const take = skeleton_editor_keys_take();
    SkeletonAdjustMove move = {set, drag == VIEW_DRAG_BEGUN, 0};
    if ((editor->sheet_adjust == 0) || (editor->tool >= REDDO2D_TOOL_SHEAR) ||
        (editor->mode != R2D_SKELETON_EDITOR_ANIMATE) || (editor->span.frames == 0u) || (editor->selections == 0u) ||
        (!move.begun && (s_adjust_kept.count == 0u)))
    {
        return 0;
    }
    if (move.begun)
    {
        take->count = 0u;
        take->fps = 0.0;
        s_adjust_kept.count = 0u;
    }
    (void)EMBED_CALL(document_key.text_each, DocumentKeyCfg, .key = editor->key, .each = adjust_text_read,
                     .context = &move);
    return move.adjusted && skeleton_editor_keys_placed_written(drag);
}

// `New Bounding Box`, `New Clipping`, `New Path` and `New Point` of Spine. They show in
// the Inspector in setup mode while a bone or a `slot` is the pick. The new attachment goes into the text as one step
// of undo (edit_attachment.c). The edit of an outline then turns on with the New tool, and each press in the viewport
// puts a vertex

static int skeleton_editor_new_offered(void)
{
    const SkeletonEditor *const editor = &s_skeleton_editor;
    const int bone = (editor->link_kind == REDDO2D_TREE_BONE) && !editor->skin_adding && skeleton_editor_link_held();
    return (editor->mode == R2D_SKELETON_EDITOR_SETUP) && ((editor->slot_picked != REDDO2D_NONE) || bone);
}

unsigned int r2d_skeleton_paths_made(const R2dSkeletonEditorCfg *args)
{
    SkeletonEditor *const editor = &s_skeleton_editor;
    if (!skeleton_editor_new_offered())
    {
        return 0u;
    }
    const int slotted = editor->slot_picked != REDDO2D_NONE;
    R2dSkeletonChangeAttachment read = {
        .type = args->at, .slot = editor->slot_picked, .bone = slotted ? REDDO2D_NONE : editor->link_place};
    skeleton_editor_text_used(args->key, r2d_skeleton_change.attachment, &read, &read.run);
    const unsigned int line = skeleton_editor_run_put(args->key, &read.run);
    if (line == 0u)
    {
        return 0u;
    }
    // the new attachment is the selection, and its row takes the light from the row of the pick
    editor->slot_picked = REDDO2D_NONE;
    editor->slot_row = REDDO2D_NONE;
    EMBED_CALL(r2d_skeleton_vertices.shaped, R2dSkeletonEditorCfg, .key = args->key, .line = line);
    if (editor->shape != 0u)
    {
        editor->path_editing = 0;
        EMBED_CALL(r2d_skeleton_paths.turned, R2dSkeletonEditorCfg, .key = args->key);
        EMBED_CALL(r2d_skeleton_paths.picked, R2dSkeletonEditorCfg, .key = args->key, .at = R2D_SKELETON_PATH_NEW);
    }
    return line;
}

unsigned int r2d_skeleton_mesh_linked(const R2dSkeletonEditorCfg *args)
{
    const SkeletonEditor *const editor = &s_skeleton_editor;
    const unsigned int offered = skeleton_editor_mesh_offered();
    if ((offered != R2D_SKELETON_MESH_ON) && (offered != R2D_SKELETON_MESH_LINKED))
    {
        return 0u;
    }
    R2dSkeletonChangeAttachment read = {.type = REDDO2D_ATTACHMENT_LINKEDMESH,
                                        .line = editor->tree[editor->attachment_row].line};
    skeleton_editor_text_used(args->key, r2d_skeleton_change.attachment, &read, &read.run);
    const unsigned int line = skeleton_editor_run_put(args->key, &read.run);
    if (line != 0u)
    {
        // the rows take their new lines before the next bake. The linked mesh is the pick of the tree and the selection
        // of the viewport
        skeleton_editor_tree_read();
        const unsigned int row = tree_row_lined(R2D_SKELETON_TREE_KIND(REDDO2D_TREE_ATTACHMENT), line);
        EMBED_CALL(r2d_skeleton_editor.tree_picked, R2dSkeletonEditorCfg, .at = row);
        EMBED_CALL(r2d_skeleton_vertices.shaped, R2dSkeletonEditorCfg, .key = args->key, .line = line);
    }
    return line;
}

// The Create tool and the bone length tool of Spine in the viewport, both in setup mode alone.
// A press with Create makes a bone under the selected bone, and the drag from there gives the bone its turn and its
// length. With Alt they put the selected bone there again, and its child bones and its attachments
// keep their place in the world (skeleton_editor.c).
//
// With selected attachments beside the parent, the press also takes their slots to the new bone, which has the name of
// the first `slot`. The attachments keep their place in the world as they do with Alt.
//
//
// With Rotate, Translate or Scale, a press on the tip of a selected bone holds the tip. The drag changes the length of
// each selected bone, and with Alt each child bone goes with the tip of its parent.
//
// Each move reads the text of the view and works from the values of the press. Thus no round of a move goes into the
// next one. The writes of one press and its drag undo as one step

// what a press holds: nothing, a new bone, a bone that takes a new place, or the tip of a bone
#define BONE_NONE 0u
#define BONE_CREATED 1u
#define BONE_RECREATED 2u
#define BONE_STRETCHED 3u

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

static SkeletonBone s_bone;
// the change of the last move of the Create tool, a set of one bone
static R2dSkeletonBonesSet s_bone_set;

// The read of a press or of a move: the arguments of the call, and the run of its write. Then come the place of the
// bone in the table, its new values and the bits of those that change
typedef struct
{
    const R2dSkeletonEditorCfg *args;
    R2dSkeletonRun run;
    unsigned int bone;
    Reddo2dPoseValues values;
    unsigned int changed;
} SkeletonBoneRead;

// the text of the view `key` read as a skeleton, and given to `use` with `read`
static void bone_text_each(const char *key, void (*use)(const Reddo2dSkeleton *skeleton, void *context),
                           SkeletonBoneRead *read)
{
    skeleton_editor_text_used(key, use, read, &read->run);
}

// The press of Create in `skeleton`. With Alt it finds the bone under the cursor. Else it makes the run of a new bone
// under that bone
static void bone_pressed(const Reddo2dSkeleton *skeleton, void *context)
{
    SkeletonBoneRead *const read = (SkeletonBoneRead *)context;
    read->bone = EMBED_CALL(reddo2d_skeleton_line.found, Reddo2dSkeletonLineCfg, .skeleton_read = skeleton,
                            .kind = REDDO2D_SKELETON_BONE, .line = s_bone.cursor);
    const int first = skeleton->count.bones == 0u;
    const unsigned int parent = skeleton_editor_bone_first();
    if (((read->args->keep & R2D_SKELETON_CREATE_AGAIN) == 0u) && (parent < skeleton->count.bones) &&
        (skeleton_editor_slot_first() < skeleton->count.slots))
    {
        read->bone = parent;
        s_bone.cursor = skeleton->bones[parent].line;
        s_bone.slotted =
            EMBED_CALL(r2d_skeleton_bone_change.slotted, R2dSkeletonBoneChangeCfg, .skeleton_read = skeleton,
                       .run = &read->run, .bone = parent, .slot = skeleton_editor_slot_first(),
                       .slot_picks_read = s_skeleton_editor.slot_picks, .rode_out = s_bone.rode);
        return;
    }
    if (((read->args->keep & R2D_SKELETON_CREATE_AGAIN) != 0u) || ((read->bone == REDDO2D_NONE) && !first))
    {
        return;
    }
    Reddo2dPose *const pose = skeleton_editor_pose_made(skeleton);
    if (pose != NULL)
    {
        EMBED_CALL(r2d_skeleton_bone_change.made, R2dSkeletonBoneChangeCfg, .skeleton_read = skeleton,
                   .run = &read->run, .pose = pose, .bone = read->bone, .x = read->args->x, .y = read->args->y);
        g_platform_guard->buf_release(pose, g_skeleton_owner);
    }
}

// The values of each bone of `pose` put back to those of the press. The first read of a press keeps them
static void bone_values_kept(Reddo2dPose *pose)
{
    for (unsigned int at = 0u; at < pose->skeleton->count.bones; at += 1u)
    {
        s_bone.local[at] = s_bone.kept ? s_bone.local[at] : pose->bones[at].local;
        pose->bones[at].local = s_bone.local[at];
    }
    s_bone.kept = 1;
}

// the bone of the press drawn from its press to the pointer in `skeleton`
static void bone_drawn(const Reddo2dSkeleton *skeleton, void *context)
{
    SkeletonBoneRead *const read = (SkeletonBoneRead *)context;
    read->bone = EMBED_CALL(reddo2d_skeleton_line.found, Reddo2dSkeletonLineCfg, .skeleton_read = skeleton,
                            .kind = REDDO2D_SKELETON_BONE, .line = s_bone.line);
    Reddo2dPose *const pose = (read->bone != REDDO2D_NONE) ? skeleton_editor_pose_made(skeleton) : NULL;
    if (pose == NULL)
    {
        return;
    }
    bone_values_kept(pose);
    read->changed = EMBED_CALL(reddo2d_edit_bone.drawn, Reddo2dEditCfg, .poses = pose, .bone = read->bone,
                               .values_read = &s_bone.local[read->bone], .places_read = s_bone.from, .x = read->args->x,
                               .y = read->args->y, .grip = read->args->grip, .values_out = &read->values);
    g_platform_guard->buf_release(pose, g_skeleton_owner);
}

// The length of each selected bone of `skeleton` changed by the way of the pointer, as a run of the text
static void bone_stretched(const Reddo2dSkeleton *skeleton, void *context)
{
    SkeletonBoneRead *const read = (SkeletonBoneRead *)context;
    const unsigned int bone = EMBED_CALL(reddo2d_skeleton_line.found, Reddo2dSkeletonLineCfg, .skeleton_read = skeleton,
                                         .kind = REDDO2D_SKELETON_BONE, .line = s_bone.line);
    Reddo2dPose *const pose = (bone != REDDO2D_NONE) ? skeleton_editor_pose_made(skeleton) : NULL;
    if (pose == NULL)
    {
        return;
    }
    bone_values_kept(pose);
    EMBED_CALL(r2d_skeleton_bone_change.stretched, R2dSkeletonBoneChangeCfg, .skeleton_read = skeleton,
               .run = &read->run, .pose = pose, .bone = bone, .from_read = s_bone.from, .x = read->args->x,
               .y = read->args->y, .keep = read->args->keep, .picks_read = s_bone.picks, .touched_out = s_bone.touched);
    g_platform_guard->buf_release(pose, g_skeleton_owner);
}

// a press that holds `held` begun at the place of `args`
static void bone_begun(const R2dSkeletonEditorCfg *args, unsigned int held)
{
    s_bone.held = held;
    s_bone.from[0] = args->x;
    s_bone.from[1] = args->y;
    s_bone.moved = 0;
    s_bone.written = 0;
    s_bone.kept = 0;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = s_bone.touched, .val = 0, .bytes = sizeof(s_bone.touched));
}

unsigned long long r2d_skeleton_bone_created(const R2dSkeletonEditorCfg *args)
{
    if (s_skeleton_editor.mode != R2D_SKELETON_EDITOR_SETUP)
    {
        return 0ULL;
    }
    s_bone.cursor = skeleton_editor_cursor_line();
    s_bone.slotted = 0;
    SkeletonBoneRead read = {.args = args, .bone = REDDO2D_NONE};
    bone_text_each(args->key, bone_pressed, &read);
    if ((args->keep & R2D_SKELETON_CREATE_AGAIN) != 0u)
    {
        if (read.bone == REDDO2D_NONE)
        {
            return 0ULL;
        }
        bone_begun(args, BONE_RECREATED);
        s_bone.line = s_bone.cursor;
        s_bone.moved = 1;
        // the press alone puts the bone there with no length
        (void)skeleton_editor_bone_dragged(args);
        return s_bone.cursor;
    }
    read.run.drag = VIEW_DRAG_BEGUN;
    const unsigned int line = skeleton_editor_run_put(args->key, &read.run);
    if (line == 0u)
    {
        return 0ULL;
    }
    bone_begun(args, s_bone.slotted ? BONE_RECREATED : BONE_CREATED);
    s_bone.written = 1;
    s_bone.line = line;
    const int keeps = ((args->keep & R2D_SKELETON_CREATE_KEEPS) != 0u) && (read.bone != REDDO2D_NONE);
    s_bone.cursor = keeps ? s_bone.cursor : line;
    skeleton_editor_cursor_placed(args->key, s_bone.cursor);
    if (s_bone.slotted)
    {
        // the press alone puts the bone there with no length, and its attachments stay in their place
        s_bone.moved = 1;
        (void)skeleton_editor_bone_dragged(args);
    }
    return s_bone.cursor;
}

// The bone whose tip is nearest the place of `args` inside its grip, among the selected bones on show. A bone shorter
// than the grip gives way to the tool. REDDO2D_NONE for none
static unsigned int bone_tipped(const R2dSkeletonEditorCfg *args)
{
    const SkeletonEditor *const editor = &s_skeleton_editor;
    const int tooled = (editor->mode == R2D_SKELETON_EDITOR_SETUP) && (editor->tool <= REDDO2D_TOOL_SCALE);
    const unsigned int bones = (tooled && editor->framed) ? editor->head.bones : 0u;
    const unsigned long long line = skeleton_editor_cursor_line();
    const float reach = args->grip * args->grip;
    float nearest = reach;
    unsigned int found = REDDO2D_NONE;
    for (unsigned int at = 0u; at < bones; at += 1u)
    {
        const Reddo2dBakeBone *const bone = &editor->bones[at];
        const float across = args->x - bone->x1;
        const float down = args->y - bone->y1;
        const float far = (across * across) + (down * down);
        const float long_x = bone->x1 - bone->x0;
        const float long_y = bone->y1 - bone->y0;
        const int picked = skeleton_editor_bone_picked(at) || ((unsigned long long)editor->head.bone_lines[at] == line);
        const int nearer = picked && skeleton_editor_bone_viewed(at) && (far <= nearest) &&
                           (((long_x * long_x) + (long_y * long_y)) > reach);
        nearest = nearer ? far : nearest;
        found = nearer ? at : found;
    }
    return found;
}

int r2d_skeleton_bone_tipped(const R2dSkeletonEditorCfg *args)
{
    const unsigned int bone = bone_tipped(args);
    if (bone == REDDO2D_NONE)
    {
        return 0;
    }
    const SkeletonEditor *const editor = &s_skeleton_editor;
    bone_begun(args, BONE_STRETCHED);
    s_bone.cursor = skeleton_editor_cursor_line();
    s_bone.line = editor->head.bone_lines[bone];
    EMBED_CALL(memor.set, MemoriaCfg, .dst = s_bone.picks, .val = 0, .bytes = sizeof(s_bone.picks));
    for (unsigned int at = 0u; at < editor->head.bones; at += 1u)
    {
        const int picked = skeleton_editor_bone_picked(at) || (at == bone);
        s_bone.picks[(at / 64u) % R2D_SKELETON_PICK_WORDS] |= (unsigned long long)picked << (at % 64u);
    }
    return 1;
}

void r2d_skeleton_bone_pointed(const R2dSkeletonEditorCfg *args)
{
    s_bone.pointer = (R2dSkeletonEditorCfg){.x = args->x, .y = args->y, .grip = args->grip, .at = args->at};
}

static const float *skeleton_editor_bone_tip(void)
{
    // each read finds the tip again, and thus the mark follows the bone and the tool
    const int seeks = (s_bone.pointer.at != 0u) && (s_bone.held == BONE_NONE);
    const unsigned int bone = seeks ? bone_tipped(&s_bone.pointer) : REDDO2D_NONE;
    if (bone == REDDO2D_NONE)
    {
        return NULL;
    }
    s_bone.tip[0] = s_skeleton_editor.bones[bone].x1;
    s_bone.tip[1] = s_skeleton_editor.bones[bone].y1;
    return s_bone.tip;
}

static const R2dSkeletonEditorCfg *skeleton_editor_bone_pointer(void)
{
    return (s_bone.pointer.at != 0u) ? &s_bone.pointer : NULL;
}

static int skeleton_editor_bone_pointing(void)
{
    return s_bone.pointer.at != 0u;
}

static int skeleton_editor_bone_held(void)
{
    return s_bone.held != BONE_NONE;
}

static int skeleton_editor_bone_dragged(const R2dSkeletonEditorCfg *args)
{
    s_bone.pointer.x = args->x;
    s_bone.pointer.y = args->y;
    // a move that stays at the press writes nothing until the drag writes once
    s_bone.moved = s_bone.moved || (args->x != s_bone.from[0]) || (args->y != s_bone.from[1]);
    if (!s_bone.moved)
    {
        return 0;
    }
    SkeletonBoneRead read = {.args = args, .bone = REDDO2D_NONE};
    const unsigned int drag = s_bone.written ? VIEW_DRAG_MOVED : VIEW_DRAG_BEGUN;
    int taken = 0;
    if (s_bone.held == BONE_STRETCHED)
    {
        bone_text_each(args->key, bone_stretched, &read);
        read.run.drag = drag;
        taken = skeleton_editor_run_put(args->key, &read.run) != 0u;
    }
    else
    {
        bone_text_each(args->key, bone_drawn, &read);
        if (read.changed == 0u)
        {
            return 0;
        }
        const int again = s_bone.held == BONE_RECREATED;
        if (again)
        {
            skeleton_editor_compensate_forced();
            s_bone_set.count = 0u;
            s_bone_set.items = 0u;
            s_bone_set.rode = s_bone.slotted ? s_bone.rode : NULL;
            // a line of a text under REDDO2D_FILE_BYTES fits an unsigned int
            s_bone_set.line = (unsigned int)s_bone.line;
            const Reddo2dPoseValues *const local = &s_bone.local[read.bone];
            // each move writes the text of the press again, and a value that is as it was there needs no write
            const unsigned int kept =
                ((read.values.rotation == local->rotation) ? REDDO2D_EDIT_BIT(REDDO2D_BONE_ROTATION) : 0u) |
                ((read.values.length == local->length) ? REDDO2D_EDIT_BIT(REDDO2D_BONE_LENGTH) : 0u);
            skeleton_editor_bones_put(&s_bone_set, read.bone, local, &read.values, read.changed & ~kept);
        }
        if (!again || !skeleton_editor_compensate_moved(args->key, &s_bone_set, drag, &taken))
        {
            taken = skeleton_editor_line_written(args->key, s_bone.line - 1ULL, &read.values, read.changed, drag);
        }
    }
    s_bone.written = s_bone.written || taken;
    if (taken)
    {
        skeleton_editor_cursor_placed(args->key, s_bone.cursor);
    }
    return taken;
}

static void skeleton_editor_bone_released(void)
{
    s_bone.held = BONE_NONE;
}

// Icon and Color of the selected bones, the colors of the picked `slot`, and the panes
// that change them. The picker of a color has a square of the saturation and the value, and a bar of the hue. The color
// of a `slot` has a bar of the alpha too. A field under them has the hex digits. A drag in the picker is one step of
// undo.
//
// The picker keeps its own hue, saturation and value. A gray has no hue, and thus the bar keeps its hue there. A color
// of the bone that the three numbers do not give puts new numbers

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

static BoneColor s_color = {.held = REDDO2D_NONE};
// the digits of the color on show
static char s_color_text[R2D_SKELETON_FIELD_BYTES];

// 1 where the open pane is the picker of a color of `Ghosting`
static int color_ghosting(void)
{
    return (s_color.pane >= R2D_SKELETON_BONE_PANE_GHOST_COLOR) && (s_color.pane < R2D_SKELETON_BONE_PANE_GHOST_LOOK);
}

// 1 where the open pane is a picker with an alpha
static int color_alphas(void)
{
    return (s_color.pane == R2D_SKELETON_BONE_PANE_SLOT) || color_ghosting();
}

// 1 where the open pane is a picker
static int color_picking(void)
{
    return (s_color.pane == R2D_SKELETON_BONE_PANE_COLOR) || (s_color.pane == R2D_SKELETON_BONE_PANE_SLOT) ||
           (s_color.pane == R2D_SKELETON_BONE_PANE_DARK) || color_ghosting();
}

// The digits of the color 0xRRGGBB and the alpha `alpha` into `text`, R2D_SKELETON_FIELD_BYTES bytes. A picker with no
// alpha gives six digits
static void color_digits(unsigned int color, unsigned int alpha, char *text)
{
    const int alphas = color_alphas();
    EMBED_CALL(r2d_skeleton_color.digits, R2dSkeletonColorCfg, .color = alphas ? ((color << 8u) | alpha) : color,
               .count = skeleton_editor_bone_color_digits(), .text_out = text);
}

// The color 0xRRGGBB and the alpha `alpha` given to the owner of the open picker. A bone and a dark color take no alpha
static int color_put(unsigned int color, unsigned int alpha, unsigned int drag)
{
    if (color_ghosting())
    {
        // the text has no part in `Ghosting`
        skeleton_editor_ghosts_colored(s_color.pane - R2D_SKELETON_BONE_PANE_GHOST_COLOR, (color << 8u) | alpha);
        return 0;
    }
    if (s_color.pane != R2D_SKELETON_BONE_PANE_COLOR)
    {
        const int dark = s_color.pane == R2D_SKELETON_BONE_PANE_DARK;
        return skeleton_editor_slot_colored(dark ? color : ((color << 8u) | alpha), dark, drag);
    }
    char digits[R2D_SKELETON_FIELD_BYTES];
    EMBED_CALL(r2d_skeleton_color.digits, R2dSkeletonColorCfg, .color = (color << 8u) | 0xffu,
               .count = COLOR_DIGITS_ALPHA, .text_out = digits);
    // the gray of Spine is the default, and has no key
    return skeleton_editor_bone_key_put("color", (color == 0x989898u) ? NULL : digits, drag);
}

static void skeleton_editor_picker_shown(const R2dSkeletonBoneShown *bone, const R2dSkeletonSlotShown *slot,
                                         R2dSkeletonPickerShown *shown_out)
{
    *shown_out = (R2dSkeletonPickerShown){.pane = R2D_SKELETON_BONE_PANE_NONE, .held = REDDO2D_NONE};
    // a pane goes with its button, and the panes of `Ghosting` go with the `Ghosting` pane
    const int offers[R2D_SKELETON_BONE_PANE_BLEND + 1u] = {
        [R2D_SKELETON_BONE_PANE_ICON] = bone->offered,
        [R2D_SKELETON_BONE_PANE_COLOR] = bone->offered,
        [R2D_SKELETON_BONE_PANE_SLOT] = slot->offered,
        [R2D_SKELETON_BONE_PANE_DARK] = slot->offered && slot->tinted,
        [R2D_SKELETON_BONE_PANE_BLEND] = slot->offered && !slot->locked};
    const int ghosts = s_color.pane > R2D_SKELETON_BONE_PANE_BLEND;
    const int offered = ghosts ? s_panes.pane[R2D_SKELETON_PANE_GHOSTING].open : offers[ghosts ? 0u : s_color.pane];
    s_color.pane = offered ? s_color.pane : R2D_SKELETON_BONE_PANE_NONE;
    shown_out->pane = s_color.pane;
    if (!color_picking())
    {
        return;
    }
    const unsigned int own = (s_color.pane == R2D_SKELETON_BONE_PANE_SLOT) ? slot->color : bone->color;
    const unsigned int light =
        color_ghosting() ? skeleton_editor_ghosts_color(s_color.pane - R2D_SKELETON_BONE_PANE_GHOST_COLOR) : own;
    const unsigned int color = (s_color.pane == R2D_SKELETON_BONE_PANE_DARK) ? slot->dark : (light >> 8u);
    s_color.pick = EMBED_CALL(r2d_skeleton_color.picked, R2dSkeletonColorCfg, .pick = s_color.pick, .color = color);
    s_color.pick.alpha = color_alphas() ? (light & 0xffu) : 0xffu;
    color_digits(color, s_color.pick.alpha, s_color_text);
    shown_out->alphas = color_alphas();
    shown_out->text = s_color_text;
    shown_out->hue = s_color.pick.hue;
    shown_out->saturation = s_color.pick.saturation;
    shown_out->value = s_color.pick.value;
    // a byte fits a float
    shown_out->alpha = (float)s_color.pick.alpha / 255.0f;
    shown_out->held = s_color.held;
}

static const char *skeleton_editor_bone_color_text(void)
{
    return color_picking() ? s_color_text : NULL;
}

static unsigned int skeleton_editor_bone_color_digits(void)
{
    return color_alphas() ? COLOR_DIGITS_ALPHA : COLOR_DIGITS;
}

static int skeleton_editor_bone_color_typed(const char *text, unsigned long long length)
{
    unsigned int color = 0u;
    const unsigned int digits = color_picking()
                                    ? EMBED_CALL(r2d_skeleton_color.typed, R2dSkeletonColorCfg, .text = text,
                                                 .length = length, .pick = s_color.pick, .color_out = &color)
                                    : 0u;
    // a picker with no alpha takes six digits
    if ((digits == 0u) || (digits > skeleton_editor_bone_color_digits()))
    {
        return 0;
    }
    return color_put(color >> 8u, color & 0xffu, VIEW_DRAG_NONE);
}

void r2d_skeleton_bone_color_opened(const R2dSkeletonEditorCfg *args)
{
    // a second press on the button of the open pane closes it
    s_color.pane = (args->at == s_color.pane) ? R2D_SKELETON_BONE_PANE_NONE : args->at;
}

int r2d_skeleton_bone_color_iconed(const R2dSkeletonEditorCfg *args)
{
    s_color.pane = R2D_SKELETON_BONE_PANE_NONE;
    return skeleton_editor_bone_key_put("icon", (args->name[0] != '\0') ? args->name : NULL, VIEW_DRAG_NONE);
}

void r2d_skeleton_bone_color_pressed(const R2dSkeletonEditorCfg *args)
{
    s_color.held = args->at;
    s_color.written = 0;
}

int r2d_skeleton_bone_color_held(const R2dSkeletonEditorCfg *args)
{
    (void)args;
    return s_color.held != REDDO2D_NONE;
}

int r2d_skeleton_bone_color_dragged(const R2dSkeletonEditorCfg *args)
{
    const float across = arith_max_f32(arith_min_f32(args->x, 1.0f), 0.0f);
    const float down = arith_max_f32(arith_min_f32(args->y, 1.0f), 0.0f);
    const unsigned int before = EMBED_CALL(r2d_skeleton_color.rgb, R2dSkeletonColorCfg, .pick = s_color.pick);
    const unsigned int alpha = s_color.pick.alpha;
    if (s_color.held == R2D_SKELETON_BONE_COLOR_ALPHA)
    {
        // a share from 0 to 1 gives a byte. The top of the bar is a whole alpha
        s_color.pick.alpha = (unsigned int)arith_round_f32((1.0f - down) * 255.0f);
    }
    else if (s_color.held == R2D_SKELETON_BONE_COLOR_HUE)
    {
        s_color.pick.hue = down;
    }
    else
    {
        s_color.pick.saturation = across;
        s_color.pick.value = 1.0f - down;
    }
    const unsigned int color = EMBED_CALL(r2d_skeleton_color.rgb, R2dSkeletonColorCfg, .pick = s_color.pick);
    if ((color == before) && (s_color.pick.alpha == alpha))
    {
        return 0;
    }
    const int changed = color_put(color, s_color.pick.alpha, s_color.written ? VIEW_DRAG_MOVED : VIEW_DRAG_BEGUN);
    s_color.written = s_color.written || changed;
    return changed;
}

static void skeleton_editor_bone_color_released(void)
{
    s_color.held = REDDO2D_NONE;
}

// The properties of the selected bones, as Spine gives them: Inherit, Length, Name and
// Select. The panel shows those of the bone of the cursor, or of the first selected bone. A change goes to each
// selected bone, as one step of undo. A property at its default has no key in the text.
//
// The three checks of Inherit are Rotation, Scale and Reflection. The bones of an IK constraint need the rotation and
// the scale of their parents, and thus Inherit takes no press for them.
//
// With Name on, the viewport always shows the name of the bone. With Select off, a press or a box in the viewport
// passes over the bone, and the tree still selects it. Length is a value of the setup pose, and so animate mode locks
// it. Inherit takes keys there (skeleton_editor.c)

// the places after the point of a length, as a factor
#define BONE_KEYS_PLACES 100.0

static R2dSkeletonBoneFact s_bone_keys[REDDO2D_BONES];
static unsigned int s_bone_keys_count;
static R2dSkeletonBoneLook s_bone_looks[REDDO2D_BONES];
// the length on show, and the new length of each bone of a write
static char s_bone_length[R2D_SKELETON_FIELD_BYTES];
static char s_bone_lengths[REDDO2D_BONES][R2D_SKELETON_FIELD_BYTES];

static void skeleton_editor_bone_keys_read(const Reddo2dSkeleton *skeleton)
{
    s_bone_keys_count = skeleton->count.bones;
    EMBED_CALL(r2d_skeleton_bone_fact.read, R2dSkeletonBoneFactCfg, .skeleton_read = skeleton, .facts_out = s_bone_keys,
               .looks_out = s_bone_looks);
}

static int skeleton_editor_bone_named(unsigned int bone)
{
    return (bone < s_bone_keys_count) && s_bone_keys[bone].named;
}

static int skeleton_editor_bone_selects(unsigned int bone)
{
    return (bone >= s_bone_keys_count) || s_bone_keys[bone].selects;
}

static float skeleton_editor_bone_length(unsigned int bone)
{
    return (bone < s_bone_keys_count) ? s_bone_keys[bone].length : 0.0f;
}

static int skeleton_editor_bone_rooted(unsigned int bone)
{
    return (bone >= s_bone_keys_count) || s_bone_keys[bone].rooted;
}

static unsigned int skeleton_editor_bone_count(void)
{
    return s_bone_keys_count;
}

static unsigned int skeleton_editor_bone_lead(void)
{
    const SkeletonEditor *const editor = &s_skeleton_editor;
    const unsigned long long line = skeleton_editor_cursor_line();
    unsigned int found = REDDO2D_NONE;
    for (unsigned int at = 0u; (line != 0ULL) && (at < editor->head.bones); at += 1u)
    {
        found = ((unsigned long long)editor->head.bone_lines[at] == line) ? at : found;
    }
    found = (found != REDDO2D_NONE) ? found : skeleton_editor_bone_first();
    return (found < s_bone_keys_count) ? found : REDDO2D_NONE;
}

// the bones of a change into `write`: the bone `lead` and each selected bone, without those that Inherit locks
static void bone_keys_picked(R2dSkeletonChangeKeys *write, unsigned int lead, int inherits)
{
    write->count = s_bone_keys_count;
    write->line = s_skeleton_editor.head.bone_lines[lead];
    for (unsigned int at = 0u; at < s_bone_keys_count; at += 1u)
    {
        const int takes = ((at == lead) || skeleton_editor_bone_picked(at)) && !(inherits && s_bone_keys[at].bound);
        // a truth is 1 or 0
        write->picks[at / 64u] |= (unsigned long long)takes << (at % 64u);
    }
}

// The write put into the text of the view, with the cursor still on the statement of the bone on show. The rows of the
// tree and the properties follow the text before the next bake. 1 where the text changed
static int bone_keys_put(R2dSkeletonChangeKeys *write)
{
    const char *const key = s_skeleton_editor.key;
    skeleton_editor_text_used(key, r2d_skeleton_change.boned, write, &write->run);
    const unsigned int line = skeleton_editor_run_put(key, &write->run);
    if (line != 0u)
    {
        skeleton_editor_cursor_placed(key, line);
        skeleton_editor_tree_read();
    }
    return line != 0u;
}

static int skeleton_editor_bone_key_put(const char *key_word, const char *word, unsigned int drag)
{
    const unsigned int lead = skeleton_editor_bone_lead();
    if (lead == REDDO2D_NONE)
    {
        return 0;
    }
    R2dSkeletonChangeKeys write = {.key_word = key_word, .run = {.drag = drag}};
    bone_keys_picked(&write, lead, 0);
    for (unsigned int at = 0u; at < s_bone_keys_count; at += 1u)
    {
        write.words[at] = word;
    }
    return bone_keys_put(&write);
}

static unsigned int skeleton_editor_bone_looks(const R2dSkeletonBoneLook **looks_out)
{
    *looks_out = s_bone_looks;
    return s_bone_keys_count;
}

int r2d_skeleton_bone_keys_turned(const R2dSkeletonEditorCfg *args)
{
    static const unsigned int s_checks[R2D_SKELETON_BONE_CHECKS] = {REDDO2D_EDIT_ROTATION, REDDO2D_EDIT_SCALE,
                                                                    REDDO2D_EDIT_REFLECTION};
    const unsigned int lead = skeleton_editor_bone_lead();
    R2dSkeletonBoneShown shown;
    skeleton_editor_bone_keys_shown(&shown);
    if ((lead == REDDO2D_NONE) || (args->at >= R2D_SKELETON_BONE_TURNS) || (((shown.locked >> args->at) & 1u) != 0u))
    {
        return 0;
    }
    const int on = ((shown.on >> args->at) & 1u) == 0u;
    const int inherits = args->at < R2D_SKELETON_BONE_CHECKS;
    if (!inherits)
    {
        // Name is off and Select is on by default
        const int name = args->at == R2D_SKELETON_BONE_NAME;
        const char *const word = name ? (on ? "true" : NULL) : (on ? NULL : "false");
        return skeleton_editor_bone_key_put(name ? "name" : "select", word, VIEW_DRAG_NONE);
    }
    R2dSkeletonChangeKeys write = {.key_word = "inherit"};
    bone_keys_picked(&write, lead, inherits);
    const unsigned int check = s_checks[args->at];
    unsigned int codes[REDDO2D_BONES] = {0u};
    for (unsigned int at = 0u; at < s_bone_keys_count; at += 1u)
    {
        const unsigned int own = EMBED_CALL(reddo2d_edit_bone.checks, Reddo2dEditCfg,
                                            .options = skeleton_editor_inherit_shown(at, s_bone_keys[at].inherit));
        const unsigned int next = on ? (own | check) : (own & ~check);
        write.words[at] = EMBED_CALL(reddo2d_edit_bone.inherited, Reddo2dEditCfg, .options = next);
        codes[at] = EMBED_CALL(reddo2d_edit_bone.coded, Reddo2dEditCfg, .options = next);
    }
    return (s_skeleton_editor.mode == R2D_SKELETON_EDITOR_ANIMATE)
               ? skeleton_editor_inherit_changed(write.picks, codes, 0)
               : bone_keys_put(&write);
}

int r2d_skeleton_bone_keys_keyed(const R2dSkeletonEditorCfg *args)
{
    (void)args;
    const unsigned int lead = skeleton_editor_bone_lead();
    if (lead == REDDO2D_NONE)
    {
        return 0;
    }
    R2dSkeletonChangeKeys write = {.key_word = NULL};
    bone_keys_picked(&write, lead, 1);
    unsigned int codes[REDDO2D_BONES] = {0u};
    for (unsigned int at = 0u; at < s_bone_keys_count; at += 1u)
    {
        codes[at] = skeleton_editor_inherit_shown(at, s_bone_keys[at].inherit);
    }
    return skeleton_editor_inherit_changed(write.picks, codes, 1);
}

static const char *skeleton_editor_bone_length_text(void)
{
    const unsigned int lead = skeleton_editor_bone_lead();
    if ((lead == REDDO2D_NONE) || (s_skeleton_editor.mode != R2D_SKELETON_EDITOR_SETUP))
    {
        return NULL;
    }
    EMBED_CALL(r2d_skeleton_number.put, R2dSkeletonNumberCfg, .number = s_bone_keys[lead].length,
               .places = BONE_KEYS_PLACES, .text_out = s_bone_length);
    return s_bone_length;
}

// The length of each selected bone after the act `act` with the number `operand`. No length is below 0
static int bone_length_put(char act, float operand)
{
    const unsigned int lead = skeleton_editor_bone_lead();
    if ((lead == REDDO2D_NONE) || (s_skeleton_editor.mode != R2D_SKELETON_EDITOR_SETUP))
    {
        return 0;
    }
    R2dSkeletonChangeKeys write = {.key_word = "length"};
    bone_keys_picked(&write, lead, 0);
    for (unsigned int at = 0u; at < s_bone_keys_count; at += 1u)
    {
        const float length = arith_max_f32(EMBED_CALL(r2d_skeleton_number.acted, R2dSkeletonNumberCfg, .act = act,
                                                      .number = s_bone_keys[at].length, .operand = operand),
                                           0.0f);
        EMBED_CALL(r2d_skeleton_number.put, R2dSkeletonNumberCfg, .number = length, .places = BONE_KEYS_PLACES,
                   .text_out = s_bone_lengths[at]);
        // a length that rounds to 0 is the default, and its text is a `0` alone
        const int none = (s_bone_lengths[at][0] == '0') && (s_bone_lengths[at][1] == '\0');
        write.words[at] = none ? NULL : s_bone_lengths[at];
    }
    return bone_keys_put(&write);
}

static int skeleton_editor_bone_length_typed(const char *text, unsigned long long length)
{
    char act = '=';
    float number = 0.0f;
    return EMBED_CALL(r2d_skeleton_number.read, R2dSkeletonNumberCfg, .text = text, .length = length, .act_out = &act,
                      .number_out = &number) &&
           bone_length_put(act, number);
}

static int skeleton_editor_bone_length_stepped(float steps)
{
    return bone_length_put('+', steps);
}

static void skeleton_editor_bone_keys_shown(R2dSkeletonBoneShown *shown_out)
{
    const unsigned int lead = skeleton_editor_bone_lead();
    *shown_out = (R2dSkeletonBoneShown){.length = NULL};
    // a picked `slot` shows its own properties
    if ((lead == REDDO2D_NONE) || (s_skeleton_editor.slot_picked != REDDO2D_NONE))
    {
        return;
    }
    const R2dSkeletonBoneFact *const read = &s_bone_keys[lead];
    const unsigned int checks = EMBED_CALL(reddo2d_edit_bone.checks, Reddo2dEditCfg,
                                           .options = skeleton_editor_inherit_shown(lead, read->inherit));
    const int setup = s_skeleton_editor.mode == R2D_SKELETON_EDITOR_SETUP;
    const int inherited = (setup || skeleton_editor_inherit_animates()) && !read->bound;
    const unsigned int inherits = (1u << R2D_SKELETON_BONE_CHECKS) - 1u;
    const int reflects = (checks & (REDDO2D_EDIT_ROTATION | REDDO2D_EDIT_SCALE)) == REDDO2D_EDIT_ROTATION;
    shown_out->offered = 1;
    // the bits of the checks of Inherit are the first bits of the properties, in the same order
    shown_out->on = checks | (read->named ? (1u << R2D_SKELETON_BONE_NAME) : 0u) |
                    (read->selects ? (1u << R2D_SKELETON_BONE_SELECT) : 0u);
    shown_out->separating = skeleton_editor_inherit_animates();
    shown_out->separate = skeleton_editor_separate_tools(lead);
    shown_out->inherit_state = read->bound ? R2D_SKELETON_EDITOR_KEY_OFF : skeleton_editor_inherit_state(lead);
    shown_out->locked = inherited ? (reflects ? 0u : (1u << R2D_SKELETON_BONE_REFLECTION)) : inherits;
    EMBED_CALL(r2d_skeleton_number.put, R2dSkeletonNumberCfg, .number = read->length, .places = BONE_KEYS_PLACES,
               .text_out = s_bone_length);
    shown_out->length = s_bone_length;
    shown_out->length_locked = !setup;
    shown_out->color = s_bone_looks[lead].color;
    shown_out->icon = s_bone_looks[lead].icon;
}
_Static_assert((REDDO2D_EDIT_ROTATION == (1u << R2D_SKELETON_BONE_ROTATION)) &&
                   (REDDO2D_EDIT_SCALE == (1u << R2D_SKELETON_BONE_SCALE)) &&
                   (REDDO2D_EDIT_REFLECTION == (1u << R2D_SKELETON_BONE_REFLECTION)),
               "skeleton_editor.c: the bits of Inherit are the bits of its properties");

// Set Parent and New Bone of Spine for the selected bones, in setup mode alone. Set
// Parent takes the next press on a bone, in the tree or in the viewport. A drag of a bone onto another in the tree does
// the same (skeletonview_parent.c).
//
// Each selected bone goes under the new parent and keeps its place in the world (edit_bone_parent.c). A bone under
// another selected bone goes with that one. The moves undo as one step, and the bones stay the selection.
//
// New Bone puts a bone at the tip of the bone on show. The new bone is then the selection

// The chains of the bones that move, and their count. A bone that moved has its new chain here
static char s_parent_names[REDDO2D_BONES][REDDO2D_CHAIN_BYTES];
static unsigned int s_parent_count;

// The read of the text for one step. First come its run, the bone on show and the new parent by their places in the
// table. Then come the chain of the new parent, the place of the move among the names, and the bits of the bones that
// moved
typedef struct
{
    R2dSkeletonRun run;
    unsigned int lead;
    unsigned int parent;
    char name[REDDO2D_CHAIN_BYTES];
    unsigned int at;
    unsigned long long picks[R2D_SKELETON_PICK_WORDS];
} BoneParentRead;

// the text of the view `key` read as a skeleton, and given to `use` with `read`
static void bone_parent_text_each(const char *key, void (*use)(const Reddo2dSkeleton *skeleton, void *context),
                                  BoneParentRead *read)
{
    skeleton_editor_text_used(key, use, read, &read->run);
}

static int skeleton_editor_bone_parents(void)
{
    const SkeletonEditor *const editor = &s_skeleton_editor;
    const unsigned int lead = skeleton_editor_bone_lead();
    return (editor->mode == R2D_SKELETON_EDITOR_SETUP) && !editor->skin_adding && !skeleton_editor_parent_shown() &&
           (lead != REDDO2D_NONE) && !skeleton_editor_bone_rooted(lead);
}

static int skeleton_editor_bone_parenting(void)
{
    return s_skeleton_editor.parenting && skeleton_editor_bone_parents();
}

// The chains of the bones that move into the names: each selected bone with no selected bone over it. The new parent
// and each bone over it stay
static void bone_parent_names_read(const Reddo2dSkeleton *skeleton, void *context)
{
    BoneParentRead *const read = (BoneParentRead *)context;
    // a text that changed since the last read of the tree moves nothing
    if ((read->parent >= skeleton->count.bones) || (skeleton->count.bones != skeleton_editor_bone_count()))
    {
        return;
    }
    EMBED_CALL(cellul.copy, CatenaFinitaCfg, .dst = read->name, .src = skeleton->bones[read->parent].name,
               .cap = REDDO2D_CHAIN_BYTES);
    static const unsigned long long s_none[R2D_SKELETON_PICK_WORDS] = {0ULL};
    s_parent_count = EMBED_CALL(r2d_skeleton_bone_change.moving, R2dSkeletonBoneChangeCfg, .skeleton_read = skeleton,
                                .bone = read->lead, .parent = read->parent,
                                .picks_read = skeleton_editor_picks_held() ? s_skeleton_editor.bone_picks : s_none,
                                .names_out = s_parent_names);
}

// the run of the move of the bone at its place among the names, in `skeleton`
static void bone_parent_moved(const Reddo2dSkeleton *skeleton, void *context)
{
    BoneParentRead *const read = (BoneParentRead *)context;
    Reddo2dPose *const pose = skeleton_editor_pose_made(skeleton);
    if (pose != NULL)
    {
        EMBED_CALL(r2d_skeleton_bone_change.parented, R2dSkeletonBoneChangeCfg, .skeleton_read = skeleton,
                   .run = &read->run, .pose = pose, .parent_name = read->name, .name_out = s_parent_names[read->at]);
        g_platform_guard->buf_release(pose, g_skeleton_owner);
    }
}

// the bits of the bones that moved, and the line of the last of them from 1
static void bone_parent_picks_read(const Reddo2dSkeleton *skeleton, void *context)
{
    BoneParentRead *const read = (BoneParentRead *)context;
    for (unsigned int at = 0u; at < s_parent_count; at += 1u)
    {
        const unsigned int bone =
            EMBED_CALL(reddo2d_skeleton_line.named, Reddo2dSkeletonLineCfg, .skeleton_read = skeleton,
                       .kind = REDDO2D_SKELETON_BONE, .name = s_parent_names[at]);
        if (bone != REDDO2D_NONE)
        {
            read->picks[bone / 64u] |= 1ULL << (bone % 64u);
            read->run.line = skeleton->bones[bone].line;
        }
    }
}

static void skeleton_editor_bone_row_picked(const char *key, unsigned int line)
{
    skeleton_editor_cursor_placed(key, line);
    skeleton_editor_tree_read();
    EMBED_CALL(r2d_skeleton_editor.tree_picked, R2dSkeletonEditorCfg,
               .at = tree_row_lined(R2D_SKELETON_TREE_KIND(REDDO2D_TREE_BONE), line));
}

unsigned int r2d_skeleton_parent_bone_put(const R2dSkeletonEditorCfg *args)
{
    SkeletonEditor *const editor = &s_skeleton_editor;
    if (!skeleton_editor_bone_parents() || (args->at >= editor->rows) ||
        (editor->tree[args->at].kind != REDDO2D_TREE_BONE))
    {
        return 0u;
    }
    BoneParentRead names = {.lead = skeleton_editor_bone_lead(), .parent = editor->tree[args->at].bone};
    s_parent_count = 0u;
    bone_parent_text_each(args->key, bone_parent_names_read, &names);
    unsigned int moved = 0u;
    for (unsigned int at = 0u; at < s_parent_count; at += 1u)
    {
        BoneParentRead read = {.at = at, .run = {.drag = (moved != 0u) ? VIEW_DRAG_MOVED : VIEW_DRAG_BEGUN}};
        EMBED_CALL(cellul.copy, CatenaFinitaCfg, .dst = read.name, .src = names.name, .cap = REDDO2D_CHAIN_BYTES);
        bone_parent_text_each(args->key, bone_parent_moved, &read);
        moved += (skeleton_editor_run_put(args->key, &read.run) != 0u) ? 1u : 0u;
    }
    if (moved == 0u)
    {
        return 0u;
    }
    editor->parenting = 0;
    BoneParentRead picks = {.lead = REDDO2D_NONE};
    bone_parent_text_each(args->key, bone_parent_picks_read, &picks);
    skeleton_editor_bone_row_picked(args->key, picks.run.line);
    skeleton_editor_picks_put(picks.picks, picks.run.line);
    return picks.run.line;
}

// the run of a new bone at the tip of the bone on show, in `skeleton`
static void bone_parent_grown(const Reddo2dSkeleton *skeleton, void *context)
{
    BoneParentRead *const read = (BoneParentRead *)context;
    if ((read->lead >= skeleton->count.bones) || (skeleton->count.bones != skeleton_editor_bone_count()))
    {
        return;
    }
    Reddo2dPose *const pose = skeleton_editor_pose_made(skeleton);
    if (pose != NULL)
    {
        EMBED_CALL(r2d_skeleton_bone_change.grown, R2dSkeletonBoneChangeCfg, .skeleton_read = skeleton,
                   .run = &read->run, .pose = pose, .bone = read->lead);
        g_platform_guard->buf_release(pose, g_skeleton_owner);
    }
}

unsigned int r2d_skeleton_parent_grown(const R2dSkeletonEditorCfg *args)
{
    if (!skeleton_editor_new_offered())
    {
        return 0u;
    }
    BoneParentRead read = {.lead = skeleton_editor_bone_lead()};
    bone_parent_text_each(args->key, bone_parent_grown, &read);
    const unsigned int line = skeleton_editor_run_put(args->key, &read.run);
    if (line != 0u)
    {
        EMBED_CALL(r2d_skeleton_bones.cleared, R2dSkeletonEditorCfg, .key = NULL);
        skeleton_editor_bone_row_picked(args->key, line);
    }
    return line;
}

// Split of Spine for the selected bones, in setup mode alone. Its pane takes the number
// of bones, Nested and Fibonacci, and they stay for the next split. OK splits each selected bone with a length, as one
// step of undo (edit_bone_split.c). The bones stay the selection.
//
// The slider and the field stop at the most bones that fit. The new bones of a root always nest, and thus Nested stays
// on for one. A change of the selection closes the pane

// the number of bones of the first split, and the least number of a split
#define SPLIT_FIRST 4u
#define SPLIT_LEAST 2u
// the least length that has a hundredth after the round
#define SPLIT_LENGTH 0.005f

// The pane: whether it is open, the number of bones, the options, and the most bones that fit. Then come the bones that
// it opened for, and whether a press holds its slider
typedef struct
{
    int open;
    unsigned int count;
    unsigned int options;
    unsigned int most;
    unsigned long long picks[REDDO2D_POSE_BONE_WORDS];
    int held;
} BoneSplitPane;

// a read of the text for the most bones or for the split, with the bits of the bones in the new text
typedef struct
{
    R2dSkeletonRun run;
    void (*use)(const Reddo2dSkeleton *skeleton, void *context);
    unsigned long long picks[REDDO2D_POSE_BONE_WORDS];
} BoneSplitRead;

static BoneSplitPane s_split = {.count = SPLIT_FIRST};
static char s_split_text[R2D_SKELETON_FIELD_BYTES];

// the bits of the bone on show and of each selected bone into `picks`. 1 where one of them has a length
static int split_picks_read(unsigned long long *picks)
{
    const unsigned int lead = skeleton_editor_bone_lead();
    const unsigned int count = skeleton_editor_bone_count();
    int long_enough = 0;
    for (unsigned int at = 0u; (lead != REDDO2D_NONE) && (at < count); at += 1u)
    {
        const int takes = (at == lead) || skeleton_editor_bone_picked(at);
        // a truth is 1 or 0
        picks[at / 64u] |= (unsigned long long)takes << (at % 64u);
        long_enough = long_enough || (takes && (skeleton_editor_bone_length(at) >= SPLIT_LENGTH));
    }
    return long_enough;
}

// 1 where Split shows, with the bits of its bones in `picks`
static int split_offered(unsigned long long *picks)
{
    return split_picks_read(picks) && (s_skeleton_editor.slot_picked == REDDO2D_NONE) && skeleton_editor_new_offered();
}

// 1 while the pane stands open for the same bones. Another selection closes it
static int split_kept(void)
{
    unsigned long long picks[REDDO2D_POSE_BONE_WORDS] = {0ULL};
    if (s_split.open && (!split_offered(picks) || (EMBED_CALL(memor.cmp, MemoriaCfg, .src = picks,
                                                              .other = s_split.picks, .bytes = sizeof(picks)) != 0)))
    {
        s_split.open = 0;
        s_split.held = 0;
    }
    return s_split.open;
}

// the options of the split, with Nested on for a root
static unsigned int split_options(void)
{
    return s_split.options |
           (skeleton_editor_bone_rooted(skeleton_editor_bone_lead()) ? (unsigned int)REDDO2D_SPLIT_NESTED : 0u);
}

// the number of bones on show: that of the user, or the most that fit
static unsigned int split_count(void)
{
    return (s_split.count < s_split.most) ? s_split.count : s_split.most;
}

// the most bones that fit, into the pane
static void split_most_found(const Reddo2dSkeleton *skeleton, void *context)
{
    (void)context;
    s_split.most = EMBED_CALL(reddo2d_edit_bone.splits, Reddo2dEditCfg, .skeleton_read = skeleton,
                              .vertex_picks = s_split.picks, .options = split_options(), .owner = g_skeleton_owner);
}

static void split_most_read(void)
{
    BoneSplitRead read = {.use = split_most_found};
    s_split.most = 0u;
    skeleton_editor_text_used(s_skeleton_editor.key, read.use, &read, &read.run);
}

// the run of the split in `skeleton`
static void split_made(const Reddo2dSkeleton *skeleton, void *context)
{
    BoneSplitRead *const read = (BoneSplitRead *)context;
    // a text that changed since the last read of the tree splits nothing
    if (skeleton->count.bones != skeleton_editor_bone_count())
    {
        return;
    }
    Reddo2dPose *const pose = skeleton_editor_pose_made(skeleton);
    if (pose != NULL)
    {
        EMBED_CALL(r2d_skeleton_bone_change.split, R2dSkeletonBoneChangeCfg, .skeleton_read = skeleton,
                   .run = &read->run, .pose = pose, .bone = skeleton_editor_bone_lead(), .count = split_count(),
                   .options = split_options(), .picks_read = s_split.picks, .picks_out = read->picks);
        g_platform_guard->buf_release(pose, g_skeleton_owner);
    }
}

void r2d_skeleton_split_opened(const R2dSkeletonEditorCfg *args)
{
    (void)args;
    unsigned long long picks[REDDO2D_POSE_BONE_WORDS] = {0ULL};
    s_split.open = split_offered(picks);
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = s_split.picks, .src = picks, .bytes = sizeof(picks));
    if (s_split.open)
    {
        split_most_read();
    }
}

void r2d_skeleton_split_closed(const R2dSkeletonEditorCfg *args)
{
    (void)args;
    s_split.open = 0;
    s_split.held = 0;
}

void r2d_skeleton_split_turned(const R2dSkeletonEditorCfg *args)
{
    if (split_kept())
    {
        s_split.options ^= args->at & (REDDO2D_SPLIT_NESTED | REDDO2D_SPLIT_FIBONACCI);
        // the chain of a nested bone is longer, and thus fewer of them can fit
        split_most_read();
    }
}

int r2d_skeleton_split_held(const R2dSkeletonEditorCfg *args)
{
    (void)args;
    return s_split.held && split_kept();
}

void r2d_skeleton_split_slid(const R2dSkeletonEditorCfg *args)
{
    if (split_kept() && (s_split.most >= SPLIT_LEAST))
    {
        s_split.held = 1;
        // the share goes from 0 to 1, and the number is REDDO2D_SPLITS at most
        const float across = arith_clamp_f32(args->place, 0.0f, 1.0f) * (float)(s_split.most - SPLIT_LEAST);
        s_split.count = SPLIT_LEAST + (unsigned int)arith_round_f32(across);
    }
}

unsigned int r2d_skeleton_split_put(const R2dSkeletonEditorCfg *args)
{
    if (!split_kept())
    {
        return 0u;
    }
    BoneSplitRead read = {.use = split_made};
    skeleton_editor_text_used(args->key, read.use, &read, &read.run);
    const unsigned int line = skeleton_editor_run_put(args->key, &read.run);
    s_split.open = 0;
    if (line != 0u)
    {
        skeleton_editor_bone_row_picked(args->key, line);
        skeleton_editor_picks_put(read.picks, line);
    }
    return line;
}

static void skeleton_editor_split_shown(R2dSkeletonSplitShown *shown_out)
{
    unsigned long long picks[REDDO2D_POSE_BONE_WORDS] = {0ULL};
    const unsigned int count = split_count();
    const int slides = s_split.most > SPLIT_LEAST;
    *shown_out =
        (R2dSkeletonSplitShown){.offered = split_offered(picks) ? 1u : 0u,
                                .open = split_kept(),
                                .options = split_options(),
                                .count = count,
                                .share = (slides && (count >= SPLIT_LEAST))
                                             ? ((float)(count - SPLIT_LEAST) / (float)(s_split.most - SPLIT_LEAST))
                                             : 0.0f,
                                .held = s_split.held,
                                .text = skeleton_editor_split_text()};
}

static const char *skeleton_editor_split_text(void)
{
    EMBED_CALL(r2d_skeleton_number.put, R2dSkeletonNumberCfg, .number = (float)split_count(), .places = 1.0,
               .text_out = s_split_text);
    return s_split_text;
}

static void skeleton_editor_split_typed(const char *text, unsigned long long length)
{
    // an empty field keeps the number
    if (split_kept() && (length != 0ULL))
    {
        const unsigned long long asked = EMBED_CALL(cellul.to_ulong, TransfiguroCfg, .src = text);
        const unsigned int most = (s_split.most > SPLIT_LEAST) ? s_split.most : SPLIT_LEAST;
        // the number is `most` at most, inside an unsigned int
        const unsigned int count = (asked < (unsigned long long)most) ? (unsigned int)asked : most;
        s_split.count = (count > SPLIT_LEAST) ? count : SPLIT_LEAST;
    }
}

static void skeleton_editor_split_stepped(int up)
{
    if (split_kept())
    {
        const unsigned int count = split_count();
        const unsigned int less = (count > SPLIT_LEAST) ? (count - 1u) : SPLIT_LEAST;
        const unsigned int more = (count < s_split.most) ? (count + 1u) : count;
        s_split.count = up ? more : less;
    }
}

static void skeleton_editor_split_released(void)
{
    s_split.held = 0;
}

// A change of the selected bones and attachments together, as in Spine. A press of a tool
// keeps each of them as it is then. Each move gives them the change of the one under the pointer, each along its own
// axes (edit_bone.c). In the axes World, Translate leaves out each one that a selected bone carries.
//
// An attachment has a place, a rotation and a scale on the bone of its `slot`, as a bone has on its parent. Setup mode
// alone changes an attachment, and Shear changes none.
//
// Compensation takes the change first where it is on, or where an attachment is in it (skeleton_editor.c).
// Else setup mode writes the statements of the bones as one run of the text, and animate mode keeps the change of each
// (skeleton_editor.c)

// the words with a bit for each attachment
#define BONES_ATTACHMENT_WORDS (REDDO2D_ATTACHMENTS / 64u)
// the values that an attachment has
#define BONES_ITEM                                                                                                     \
    (REDDO2D_EDIT_BIT(REDDO2D_BONE_X) | REDDO2D_EDIT_BIT(REDDO2D_BONE_Y) | REDDO2D_EDIT_BIT(REDDO2D_BONE_ROTATION) |   \
     REDDO2D_EDIT_BIT(REDDO2D_BONE_SCALE_X) | REDDO2D_EDIT_BIT(REDDO2D_BONE_SCALE_Y))

// The press on the selection: the bone and the attachment under the pointer, each REDDO2D_NONE for none, and the line
// of its statement from 1. Then come the bones that take the change, with their places in the table and their drags.
// Last come the attachments in the same way, in the order of the table
typedef struct
{
    unsigned int bone;
    unsigned int attachment;
    unsigned int line;
    unsigned int count;
    unsigned int bones[REDDO2D_BONES];
    Reddo2dEditDrag drags[REDDO2D_BONES];
    unsigned int items;
    unsigned int item[REDDO2D_SLOTS];
    Reddo2dEditDrag item_drags[REDDO2D_SLOTS];
} SkeletonBones;

static SkeletonBones s_bones;
// a bit for each attachment of the last begins that is a region
static unsigned long long s_bones_regions[BONES_ATTACHMENT_WORDS];

// 1 where the selection has a bone above the bone `bone` of `skeleton`
static int bones_under(const Reddo2dSkeleton *skeleton, unsigned int bone)
{
    int under = 0;
    unsigned int at = skeleton->bones[bone].parent;
    // a skeleton has no loop of parents, and the bound ends the walk at the most bones
    for (unsigned int step = 0u; !under && (at != REDDO2D_NONE) && (step < REDDO2D_BONES); step += 1u)
    {
        under = skeleton_editor_bone_picked(at);
        at = skeleton->bones[at].parent;
    }
    return under;
}

static unsigned int skeleton_editor_item_begun(const SkeletonEditorPress *press, unsigned int slot,
                                               Reddo2dEditDrag *drag)
{
    const Reddo2dSkeleton *const skeleton = press->skeleton;
    const unsigned int shown = (slot < skeleton->count.slots) ? press->pose->slots[slot].attachment : REDDO2D_NONE;
    // Spine keys no transform of a region
    if ((shown == REDDO2D_NONE) || ((s_skeleton_editor.mode == R2D_SKELETON_EDITOR_ANIMATE) &&
                                    (skeleton->attachments[shown].type == REDDO2D_ATTACHMENT_REGION)))
    {
        return REDDO2D_NONE;
    }
    if (EMBED_CALL(reddo2d_edit_region.begun, Reddo2dEditCfg, .pose_read = press->pose, .attachment = shown,
                   .tool = press->tool, .axes = press->axes, .x = press->x, .y = press->y, .drag = drag))
    {
        s_bones_regions[(shown / 64u) % BONES_ATTACHMENT_WORDS] |= 1ULL << (shown % 64u);
        return shown;
    }
    s_bones_regions[(shown / 64u) % BONES_ATTACHMENT_WORDS] &= ~(1ULL << (shown % 64u));
    if (!skeleton_editor_vertices_numbered(skeleton, press->pose, slot, NULL, drag))
    {
        return REDDO2D_NONE;
    }
    drag->tool = press->tool;
    drag->axes = press->axes;
    drag->from_x = press->x;
    drag->from_y = press->y;
    drag->last_x = press->x;
    drag->last_y = press->y;
    // the vertices of a linked mesh are those of its parent, and the change goes there
    const Reddo2dAttachment *const attachment = &skeleton->attachments[shown];
    return (attachment->type == REDDO2D_ATTACHMENT_LINKEDMESH) ? attachment->parent : shown;
}

// 1 where a selected bone carries what stands on the bone `bone` of a `slot`. A bone moves its images with it where
// Images of Compensation is off, and Bones keeps each child bone in its place
static int bones_carries(const Reddo2dSkeleton *skeleton, unsigned int bone)
{
    const unsigned int options = skeleton_editor_compensating();
    const int keeps = (options & REDDO2D_COMPENSATE_BONES) != 0u;
    const int images = (options & REDDO2D_COMPENSATE_IMAGES) != 0u;
    return (!keeps && bones_under(skeleton, bone)) || (!images && skeleton_editor_bone_picked(bone));
}

// the attachments of the selection kept for the press, in the order of the table
static void bones_items_begun(const SkeletonEditorPress *press, int carries)
{
    const Reddo2dSkeleton *const skeleton = press->skeleton;
    // the `slot` of each attachment of the selection, from 1
    unsigned int slot_of[REDDO2D_ATTACHMENTS] = {0u};
    Reddo2dEditDrag drag;
    for (unsigned int slot = 0u; slot < skeleton->count.slots; slot += 1u)
    {
        const int takes = skeleton_editor_slot_picked(slot) &&
                          !(carries && !press->every && bones_carries(skeleton, skeleton->slots[slot].bone));
        const unsigned int at = takes ? skeleton_editor_item_begun(press, slot, &drag) : REDDO2D_NONE;
        if (at < REDDO2D_ATTACHMENTS)
        {
            slot_of[at] = slot + 1u;
        }
    }
    for (unsigned int at = 0u; (at < skeleton->count.attachments) && (s_bones.items < REDDO2D_SLOTS); at += 1u)
    {
        if (slot_of[at] != 0u)
        {
            s_bones.item[s_bones.items] = skeleton_editor_item_begun(press, slot_of[at] - 1u, &drag);
            s_bones.item_drags[s_bones.items] = drag;
            s_bones.items += 1u;
        }
    }
}

static void skeleton_editor_bones_begun(const SkeletonEditorPress *press)
{
    const Reddo2dSkeleton *const skeleton = press->skeleton;
    s_bones.count = 0u;
    s_bones.items = 0u;
    s_bones.bone = press->bone;
    s_bones.attachment = press->attachment;
    s_bones.line = press->line;
    const int several = !press->alone && skeleton_editor_picks_held();
    // Bones of Compensation keeps a child bone in its place, and then no selected bone carries another
    const int keeps = (skeleton_editor_compensating() & REDDO2D_COMPENSATE_BONES) != 0u;
    const int carries = (press->tool == REDDO2D_TOOL_TRANSLATE) && (press->axes == REDDO2D_AXES_WORLD);
    for (unsigned int at = 0u; at < skeleton->count.bones; at += 1u)
    {
        const int picked = several && skeleton_editor_bone_picked(at);
        const int carried = picked && carries && !press->every && !keeps && bones_under(skeleton, at);
        if (carried || (!picked && (at != press->bone)))
        {
            continue;
        }
        s_bones.bones[s_bones.count] = at;
        EMBED_CALL(reddo2d_edit.begun, Reddo2dEditCfg, .pose_read = press->pose, .bone = at, .tool = press->tool,
                   .axes = press->axes, .x = press->x, .y = press->y, .drag = &s_bones.drags[s_bones.count]);
        s_bones.count += 1u;
    }
    if (several && (press->tool < REDDO2D_TOOL_SHEAR))
    {
        bones_items_begun(press, carries);
    }
}

static Reddo2dEditDrag *skeleton_editor_bones_kept(unsigned int at, unsigned int *bone)
{
    *bone = (at < s_bones.count) ? s_bones.bones[at] : REDDO2D_NONE;
    return (at < s_bones.count) ? &s_bones.drags[at] : NULL;
}

static Reddo2dEditDrag *skeleton_editor_items_kept(unsigned int at, unsigned int *attachment)
{
    *attachment = (at < s_bones.items) ? s_bones.item[at] : REDDO2D_NONE;
    return (at < s_bones.items) ? &s_bones.item_drags[at] : NULL;
}

static unsigned int skeleton_editor_bones_line(void)
{
    return s_bones.line;
}

static void skeleton_editor_bones_put(R2dSkeletonBonesSet *set, unsigned int bone, const Reddo2dPoseValues *from,
                                      const Reddo2dPoseValues *values, unsigned int changed)
{
    if (set->count < REDDO2D_BONES)
    {
        set->bones[set->count] = bone;
        set->from[set->count] = *from;
        set->values[set->count] = *values;
        set->changed[set->count] = changed;
        set->count += 1u;
    }
}

static void skeleton_editor_items_put(R2dSkeletonBonesSet *set, unsigned int attachment, const Reddo2dPoseValues *from,
                                      const Reddo2dPoseValues *values, unsigned int changed)
{
    if (set->items < REDDO2D_SLOTS)
    {
        set->item[set->items] =
            (Reddo2dEditItem){.attachment = attachment, .from = *from, .to = *values, .changed = changed & BONES_ITEM};
        const unsigned long long word = s_bones_regions[(attachment / 64u) % BONES_ATTACHMENT_WORDS];
        if (((word >> (attachment % 64u)) & 1ULL) != 0ULL)
        {
            skeleton_editor_region_snapped(&set->item[set->items].to, changed);
        }
        set->items += 1u;
    }
}

static void skeleton_editor_bones_moved(R2dSkeletonBonesSet *set, const SkeletonEditorMove *move)
{
    set->count = 0u;
    set->items = 0u;
    set->line = s_bones.line;
    for (unsigned int at = 0u; at < s_bones.count; at += 1u)
    {
        const int lead = s_bones.bones[at] == s_bones.bone;
        Reddo2dPoseValues values = *move->values;
        const unsigned int changed = lead ? move->changed
                                          : EMBED_CALL(reddo2d_edit_bone.followed, Reddo2dEditCfg, .drag = move->drag,
                                                       .drag_read = &s_bones.drags[at], .grip = move->grip,
                                                       .keep = move->keep, .values_out = &values);
        skeleton_editor_bones_put(set, s_bones.bones[at], &s_bones.drags[at].local, &values, changed);
    }
    for (unsigned int at = 0u; at < s_bones.items; at += 1u)
    {
        const int lead = s_bones.item[at] == s_bones.attachment;
        Reddo2dPoseValues values = *move->values;
        const unsigned int changed = lead ? move->changed
                                          : EMBED_CALL(reddo2d_edit_bone.followed, Reddo2dEditCfg, .drag = move->drag,
                                                       .drag_read = &s_bones.item_drags[at], .grip = move->grip,
                                                       .keep = move->keep, .values_out = &values);
        skeleton_editor_items_put(set, s_bones.item[at], &s_bones.item_drags[at].local, &values, changed);
    }
}

static int skeleton_editor_bones_changed(const char *key, const R2dSkeletonBonesSet *set, unsigned int drag)
{
    int taken = 0;
    return skeleton_editor_compensate_moved(key, set, drag, &taken) ? taken
                                                                    : skeleton_editor_bones_written(key, set, drag);
}

static int skeleton_editor_bones_written(const char *key, const R2dSkeletonBonesSet *set, unsigned int drag)
{
    if (s_skeleton_editor.mode == R2D_SKELETON_EDITOR_ANIMATE)
    {
        return skeleton_editor_chain_keyed(set->bones, set->count, set->values, set->changed, drag);
    }
    R2dSkeletonChangeBones write = {.set = set};
    skeleton_editor_text_used(key, r2d_skeleton_change.bones, &write, &write.run);
    write.run.drag = drag;
    const unsigned int line = skeleton_editor_run_put(key, &write.run);
    if (line != 0u)
    {
        skeleton_editor_cursor_placed(key, line);
    }
    return line != 0u;
}

// The box selection of the Dopesheet, as Spine keeps it. A drag and a quick release leave no
// box. A pause before the release keeps the box round the keys that it holds. It goes from the frame of the first key
// to the frame of the last, over its rows. Ctrl keeps the boxes before it, and a box without Ctrl takes their place.
//
// A drag of an edge of a kept box scales the selected keys in time from its other edge. They move by whole frames
// unless Shift frees them. Each kept box then scales with the keys. A press on a key outside the selection,
// Ctrl+A, a delete and a move of the keys end the kept boxes

// the pause in milliseconds between the last move of a box and its release that keeps the box
#define SHEET_BOX_PAUSE_MS 250ULL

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

static SheetBoxEdge s_box_edge = {0, 0u, 0.0, 0.0, 0.0f, 1.0, 0};

static void skeleton_editor_box_kept(unsigned long long now_ms)
{
    SkeletonEditor *const editor = &s_skeleton_editor;
    const unsigned int count = editor->sheet_box_count;
    const int paused = editor->boxing && editor->box_moved && (now_ms >= editor->box_moved_ms) &&
                       ((now_ms - editor->box_moved_ms) >= SHEET_BOX_PAUSE_MS);
    // a box that holds no key, or no room for one more, keeps nothing
    if (!paused || !(editor->box_ends[1] >= editor->box_ends[0]) || (count >= R2D_SKELETON_SHEET_BOXES))
    {
        return;
    }
    const float *const box = editor->box;
    const float top = arith_floor_f32(arith_max_f32(arith_min_f32(box[1], box[3]), 0.0f));
    // the rows of the Dopesheet are far inside the places of a float
    const float bottom = arith_min_f32(arith_ceil_f32(arith_max_f32(box[1], box[3])), (float)editor->sheet_rows);
    editor->sheet_boxes[count][0] = editor->box_ends[0];
    editor->sheet_boxes[count][1] = top;
    editor->sheet_boxes[count][2] = editor->box_ends[1];
    editor->sheet_boxes[count][3] = bottom;
    editor->sheet_box_count = count + 1u;
}

int r2d_skeleton_sheet_edged(const R2dSkeletonEditorCfg *args)
{
    const SkeletonEditor *const editor = &s_skeleton_editor;
    const unsigned int box = args->at / 2u;
    const unsigned int side = args->at & 1u;
    s_box_edge.held = 0;
    // a box of one frame has no width to scale
    if ((box >= editor->sheet_box_count) || !(editor->sheet_boxes[box][2] > editor->sheet_boxes[box][0]) ||
        !skeleton_editor_keys_taken())
    {
        return 0;
    }
    const float *const kept = editor->sheet_boxes[box];
    s_box_edge = (SheetBoxEdge){
        1, args->at, (double)kept[(side != 0u) ? 0u : 2u], (double)kept[(side != 0u) ? 2u : 0u], args->place, 1.0, 0};
    return 1;
}

static int skeleton_editor_box_edge_held(void)
{
    return s_box_edge.held;
}

static int skeleton_editor_box_edge_moved(float place, int free)
{
    SheetBoxEdge *const edge = &s_box_edge;
    const R2dSkeletonTake *const take = skeleton_editor_keys_take();
    // a drag across the Dopesheet is far inside the places of a double
    const double factor =
        EMBED_CALL(r2d_skeleton_take.factor, R2dSkeletonTakeCfg, .frames = (double)(place - edge->pressed),
                   .free = free, .moving = edge->moving, .pivot = edge->pivot);
    if (factor == edge->factor)
    {
        return 0;
    }
    const int written =
        skeleton_editor_keys_scaled(edge->pivot / take->fps, factor, edge->written ? VIEW_DRAG_MOVED : VIEW_DRAG_BEGUN);
    edge->factor = written ? factor : edge->factor;
    edge->written = edge->written || written;
    return written;
}

static void skeleton_editor_box_edge_released(void)
{
    SkeletonEditor *const editor = &s_skeleton_editor;
    SheetBoxEdge *const edge = &s_box_edge;
    const double factor = edge->written ? edge->factor : 1.0;
    for (unsigned int at = 0u; at < editor->sheet_box_count; at += 1u)
    {
        float *const kept = editor->sheet_boxes[at];
        // a frame of an animation is far inside the places of a float
        const float one = (float)(edge->pivot + (((double)kept[0] - edge->pivot) * factor));
        const float other = (float)(edge->pivot + (((double)kept[2] - edge->pivot) * factor));
        // a scale by a negative factor turns the box round
        kept[0] = arith_min_f32(one, other);
        kept[2] = arith_max_f32(one, other);
    }
    *edge = (SheetBoxEdge){0, 0u, 0.0, 0.0, 0.0f, 1.0, 0};
}

// The buttons of the Graph that write the keys, as Spine gives them. A curve button gives
// each selected key its curve, and a preset button shapes the handles of each selected key. Each is one step of undo.
//
// Store keeps the body of the active animation and each curve of it. The Graph draws each kept curve behind the same
// curve on show. A second Store lets the store go. Swap puts the kept body in place of the body in the text, as one
// step of undo. The store then keeps the body that Swap replaced, with its curves.
//
// One sort puts the kept curves in the order of the name of their record, their timeline and their curve. Each read
// of the Graph finds the kept curve of each of its curves by a binary search

// The store of the Graph: the bytes of the kept body and their length, the name of its animation, and its curves.
// Last comes whether the store holds
typedef struct
{
    char text[R2D_SKELETON_TAKE_BYTES];
    unsigned int length;
    char animation[REDDO2D_CHAIN_BYTES];
    R2dSkeletonGraphCurves curves;
    int held;
} GraphStore;

static GraphStore s_graph_store;

int r2d_skeleton_graph_curved(const R2dSkeletonEditorCfg *args)
{
    skeleton_editor_curve_released();
    return skeleton_editor_keys_taken() &&
           EMBED_CALL(r2d_skeleton_take.curved, R2dSkeletonTakeCfg, .take = skeleton_editor_keys_take(),
                      .curve = args->curve) &&
           skeleton_editor_keys_written(REDDO2D_DOPESHEET_MOVED, 0.0, VIEW_DRAG_NONE);
}

int r2d_skeleton_graph_shaped(const R2dSkeletonEditorCfg *args)
{
    skeleton_editor_curve_released();
    return skeleton_editor_keys_taken() &&
           EMBED_CALL(r2d_skeleton_take.shaped, R2dSkeletonTakeCfg, .take = skeleton_editor_keys_take(),
                      .preset = args->preset, .owner = g_skeleton_owner) &&
           skeleton_editor_keys_written(REDDO2D_DOPESHEET_MOVED, 0.0, VIEW_DRAG_NONE);
}

// Each curve of the active animation of `skeleton` traced into the curves at `context`, and their rows sorted
static void store_used(const Reddo2dSkeleton *skeleton, void *context)
{
    R2dSkeletonGraphCurves *const curves = (R2dSkeletonGraphCurves *)context;
    const unsigned int animation = skeleton_editor_animation_found(skeleton);
    unsigned int rows = 0u;
    if (animation != REDDO2D_NONE)
    {
        rows = EMBED_CALL(r2d_skeleton_curves.traced, R2dSkeletonCurvesCfg, .skeleton_read = skeleton,
                          .animation = animation, .filter = skeleton_editor_filter_read(R2D_SKELETON_EDITOR_GRAPH),
                          .key_kept = skeleton_editor_active_kept, .sheet_rows = R2D_SKELETON_EDITOR_SHEET_ROWS,
                          .sheet_keys = R2D_SKELETON_EDITOR_SHEET_KEYS, .rows_out = curves->rows,
                          .keys_out = curves->keys, .points_out = curves->points, .owner = g_skeleton_owner)
                   .rows;
    }
    EMBED_CALL(r2d_skeleton_graph_store.sorted, R2dSkeletonGraphStoreCfg, .curves = curves, .rows_count = rows,
               .owner = g_skeleton_owner);
}

// each curve of the active animation of the text of the view traced into `curves`
static void store_curves_traced(R2dSkeletonGraphCurves *curves)
{
    skeleton_editor_text_used(s_skeleton_editor.key, store_used, curves, NULL);
}

static void skeleton_editor_store_matched(void)
{
    SkeletonEditor *const editor = &s_skeleton_editor;
    const GraphStore *const store = &s_graph_store;
    const int same = store->held && EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = store->animation,
                                               .other = editor->span.name, .cap = REDDO2D_CHAIN_BYTES);
    EMBED_CALL(r2d_skeleton_graph_store.matched, R2dSkeletonGraphStoreCfg, .rows = editor->graph,
               .rows_count = editor->graph_rows, .curves_read = same ? &store->curves : NULL);
}

static const R2dSkeletonGraphPoint *skeleton_editor_store_points(void)
{
    return s_graph_store.curves.points;
}

static int skeleton_editor_store_held(void)
{
    return s_graph_store.held;
}

int r2d_skeleton_graph_stored(const R2dSkeletonEditorCfg *args)
{
    (void)args;
    GraphStore *const store = &s_graph_store;
    skeleton_editor_curve_released();
    if (store->held)
    {
        store->held = 0;
        skeleton_editor_store_matched();
        return 1;
    }
    if (!skeleton_editor_keys_whole_taken())
    {
        return 0;
    }
    const R2dSkeletonTake *const take = skeleton_editor_keys_take();
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = store->text, .src = take->text, .bytes = take->length);
    store->length = take->length;
    EMBED_CALL(cellul.copy, CatenaFinitaCfg, .dst = store->animation, .src = s_skeleton_editor.span.name,
               .cap = REDDO2D_CHAIN_BYTES);
    store_curves_traced(&store->curves);
    store->held = 1;
    skeleton_editor_store_matched();
    return 1;
}

int r2d_skeleton_graph_swapped(const R2dSkeletonEditorCfg *args)
{
    (void)args;
    SkeletonEditor *const editor = &s_skeleton_editor;
    GraphStore *const store = &s_graph_store;
    skeleton_editor_curve_released();
    const int same = store->held && EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = store->animation,
                                               .other = editor->span.name, .cap = REDDO2D_CHAIN_BYTES);
    if (!same || !skeleton_editor_keys_whole_taken())
    {
        return 0;
    }
    const R2dSkeletonTake *const take = skeleton_editor_keys_take();
    // The curves of the body in the text go into a temporary cell before the write. The store takes them, and the
    // body, only where the view takes the write
    R2dSkeletonGraphCurves *const curves =
        g_platform_guard->temporary_buf_alloc(sizeof(R2dSkeletonGraphCurves), g_skeleton_owner);
    char *const kept = g_platform_guard->temporary_buf_alloc((size_t)take->length + 1u, g_skeleton_owner);
    int taken = (curves != NULL) && (kept != NULL);
    if (taken)
    {
        store_curves_traced(curves);
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = kept, .src = take->text, .bytes = take->length);
        const unsigned long long first = (unsigned long long)take->body.line - 1ULL;
        const ViewInput replaced = {.type = VIEW_REPLACE,
                                    .text = store->text,
                                    .length = store->length,
                                    .from = {first, 0ULL},
                                    .to = {first + take->lines, 0ULL},
                                    .drag = VIEW_DRAG_NONE};
        char why[ERR_MSG_MAX_LEN];
        VerbaLinea err_msg = mmgr_line_over(why, sizeof(why));
        const unsigned int length = take->length;
        taken = EMBED_CALL(view_input_table.input, ViewInputCfg, .key = editor->key, .input = &replaced,
                           .err_msg = &err_msg) != 0;
        if (taken)
        {
            EMBED_CALL(memor.cpy, MemoriaCfg, .dst = store->text, .src = kept, .bytes = length);
            store->length = length;
            EMBED_CALL(memor.cpy, MemoriaCfg, .dst = &store->curves, .src = curves,
                       .bytes = sizeof(R2dSkeletonGraphCurves));
        }
    }
    void *const cells[2] = {kept, curves};
    for (unsigned int at = 0u; at < 2u; at += 1u)
    {
        if (cells[at] != NULL)
        {
            g_platform_guard->buf_release(cells[at], g_skeleton_owner);
        }
    }
    if (!taken)
    {
        return 0;
    }
    editor->selections = 0u;
    skeleton_editor_sheet_read();
    return 1;
}

// The zoom and the place of the viewport, and whether its rulers show. Another skeleton
// begins with its whole frame in the viewport, and the rulers stay as they are. The text keeps no trace of them.
//
// The camera keeps the place at the middle of the viewport. Thus a new size of the viewport shows more or less of the
// frame on each side alike. The view turns the pointer into a zoom and a place (ui/r2d/view/skeletonview_camera.c)

// the frames past each side of the frame that the middle of the viewport can go
#define CAMERA_PAST 1.0f

static R2dSkeletonCamera s_camera;

static R2dSkeletonCamera skeleton_editor_camera(void)
{
    return s_camera;
}

// the milliseconds that the rectangle of the viewport shows in the Outline pane
#define OUTLINE_SHINES_MS 1000ULL

// the Outline view of Spine: its camera, whether it shows the ghosts, and the time that its rectangle goes, 0 for none
typedef struct
{
    R2dSkeletonCamera camera;
    int ghosts;
    unsigned long long end_ms;
} SkeletonOutline;

static SkeletonOutline s_outline = {.ghosts = 1};

static R2dSkeletonOutlineShown skeleton_editor_outline_shown(void)
{
    return (R2dSkeletonOutlineShown){
        .camera = s_outline.camera, .ghosts = s_outline.ghosts, .shines = s_outline.end_ms != 0ULL};
}

static int skeleton_editor_outline_faded(unsigned long long now_ms)
{
    const int ends = (s_outline.end_ms != 0ULL) && (now_ms >= s_outline.end_ms);
    s_outline.end_ms = ends ? 0ULL : s_outline.end_ms;
    return ends;
}

static unsigned long long skeleton_editor_outline_deadline(void)
{
    return s_outline.end_ms;
}

void r2d_skeleton_outline_shone(const R2dSkeletonEditorCfg *args)
{
    s_outline.end_ms = args->now_ms + OUTLINE_SHINES_MS;
}

void r2d_skeleton_outline_ghosted(const R2dSkeletonEditorCfg *args)
{
    (void)args;
    s_outline.ghosts = !s_outline.ghosts;
}

static void skeleton_editor_camera_cleared(void)
{
    s_camera.zoom = 0.0f;
    s_outline.camera.zoom = 0.0f;
}

static void skeleton_editor_camera_followed(const Reddo2dSkeleton *skeleton)
{
    // the place of the box of a skeleton is far inside the range of a float
    s_camera.left = (float)skeleton->x;
    s_camera.top = (float)skeleton->y;
}

void r2d_skeleton_camera_placed(const R2dSkeletonEditorCfg *args)
{
    if (args->at == R2D_SKELETON_CAMERA_EXPORT)
    {
        EMBED_CALL(r2d_skeleton_export_preview.zoomed, R2dSkeletonExportPreviewCfg, .zoom = args->zoom, .x = args->x,
                   .y = args->y);
        return;
    }
    const R2dSheetHead *const head = &s_skeleton_editor.head;
    // a frame is a few thousand pixels a side, far inside a float
    const float width = (float)head->width;
    const float height = (float)head->height;
    R2dSkeletonCamera *const camera = (args->at == R2D_SKELETON_CAMERA_OUTLINE) ? &s_outline.camera : &s_camera;
    camera->zoom = arith_max_f32(args->zoom, 0.0f);
    camera->x = arith_clamp_f32(args->x, -CAMERA_PAST * width, (1.0f + CAMERA_PAST) * width);
    camera->y = arith_clamp_f32(args->y, -CAMERA_PAST * height, (1.0f + CAMERA_PAST) * height);
}

void r2d_skeleton_camera_ruled(const R2dSkeletonEditorCfg *args)
{
    (void)args;
    s_camera.rulers = !s_camera.rulers;
}

// The drag of the Pose tool of Spine on a chain of bones. A press on a bone begins the chain.
// The chain is each selected bone above the bone, from the root down, then the bone. With no selected bone above it,
// the chain is the bone alone, and it turns to point at the pointer.
//
// Each move turns the chain until the tip of its last bone reaches the pointer (edit_chain.c). In setup mode the
// statement of each bone takes its new turn, and the writes of one drag undo as one step. In animate mode the turns are
// changes that no key holds, and Auto Key keys them in one write (skeleton_editor.c)

// the chain of the drag of the Pose tool
static Reddo2dEditChain s_skeleton_chain;

static void skeleton_editor_chain_begun(const Reddo2dSkeleton *skeleton, const Reddo2dPose *pose, unsigned int bone)
{
    unsigned int above[REDDO2D_BONES];
    unsigned int count = 0u;
    // The walk goes up from the parent of the bone to its root. Each bone takes the next place, and a selected bone
    // keeps it. A skeleton has no loop of parents, and the bound ends the walk at the most bones
    unsigned int at = skeleton->bones[bone].parent;
    for (unsigned int step = 0u; (at != REDDO2D_NONE) && (step + 1u < REDDO2D_BONES); step += 1u)
    {
        above[count] = at;
        count += skeleton_editor_bone_picked(at) ? 1u : 0u;
        at = skeleton->bones[at].parent;
    }
    unsigned int bones[REDDO2D_BONES];
    for (unsigned int place = 0u; place < count; place += 1u)
    {
        bones[place] = above[count - 1u - place];
    }
    bones[count] = bone;
    EMBED_CALL(reddo2d_edit.chain_begun, Reddo2dEditCfg, .pose_read = pose, .bones = bones, .count = count + 1u,
               .chain = &s_skeleton_chain);
}

static void skeleton_editor_chain_dragged(float x, float y, R2dSkeletonBonesSet *set)
{
    const Reddo2dEditChain *const chain = &s_skeleton_chain;
    const unsigned int changed = EMBED_CALL(reddo2d_edit.chain_moved, Reddo2dEditCfg, .chain_read = chain, .x = x,
                                            .y = y, .values_out = set->values);
    set->count = chain->count;
    set->items = 0u;
    set->line = skeleton_editor_bones_line();
    for (unsigned int at = 0u; at < chain->count; at += 1u)
    {
        set->bones[at] = chain->bones[at];
        set->from[at] = chain->local[at];
        set->changed[at] = changed;
    }
}

// New of a constraint, and the pencils of its properties, as Spine has them. All of them
// belong to setup mode. New takes the selected bones and begins the choose target mode. The next press on a bone, in
// the tree or in the viewport, is the target. A path constraint takes a `slot` or a path. A physics constraint has no
// target, and New puts it at once.
//
// A press in empty space makes a new bone there, and that bone is the target. For an ik, a press on a constrained bone
// makes the target at the tip of that bone, so that the bones stay in place. The new bone goes under the root, and it
// undoes with the constraint as one step.
//
// The pencil of the target takes a press in the same way. The pencil of the bones of a transform or of a path takes
// each press. A bone goes to the end of the list, or out of it. Space and Escape end the mode. The pencils of an ik
// take one bone each, and the button next to Child takes the child out

// The mode, one of R2D_SKELETON_CHOOSE_*, and the kind of the constraint. Then come the bones that it
// takes
typedef struct
{
    unsigned int mode;
    unsigned int kind;
    R2dSkeletonChooseList list;
} SkeletonChoose;

static SkeletonChoose s_choose;

static unsigned int skeleton_editor_choosing(void)
{
    return (s_skeleton_editor.mode == R2D_SKELETON_EDITOR_SETUP) ? s_choose.mode : R2D_SKELETON_CHOOSE_NONE;
}

static unsigned int skeleton_editor_choose_kind(void)
{
    return s_choose.kind;
}

static void skeleton_editor_choose_ended(void)
{
    s_choose.mode = R2D_SKELETON_CHOOSE_NONE;
}

static unsigned int skeleton_editor_choose_offered(void)
{
    const SkeletonEditor *const editor = &s_skeleton_editor;
    if (!skeleton_editor_new_offered() || (editor->slot_picked != REDDO2D_NONE) ||
        (skeleton_editor_bone_lead() == REDDO2D_NONE))
    {
        return 0u;
    }
    unsigned int count = 0u;
    for (unsigned int bone = 0u; bone < editor->head.bones; bone += 1u)
    {
        count += (unsigned int)skeleton_editor_bone_picked(bone);
    }
    // an ik takes two bones at most, and a physics constraint takes one. The bone on show stands for no selection
    return (1u << REDDO2D_CONSTRAINT_TRANSFORM) | (1u << REDDO2D_CONSTRAINT_PATH) |
           ((count <= 2u) ? (1u << REDDO2D_CONSTRAINT_IK) : 0u) |
           ((count <= 1u) ? (1u << REDDO2D_CONSTRAINT_PHYSICS) : 0u);
}

// a press of the mode on show, on the constraint of the properties or on a new one, with no place yet
static R2dSkeletonChooseRead choose_read_begun(void)
{
    return (R2dSkeletonChooseRead){.mode = s_choose.mode,
                                   .list = &s_choose.list,
                                   .kind = s_choose.kind,
                                   .constraint = s_skeleton_editor.constraint_picked};
}

// the press of the read on `skeleton`, over the pose on show
static void choose_skeleton_read(const Reddo2dSkeleton *skeleton, void *context)
{
    Reddo2dPose *const pose = skeleton_editor_pose_made(skeleton);
    if (pose == NULL)
    {
        return;
    }
    ((R2dSkeletonChooseRead *)context)->pose = pose;
    r2d_skeleton_choose_made(skeleton, context);
    g_platform_guard->buf_release(pose, g_skeleton_owner);
}

// The press of `read` put into the text of the view `key`. The constraint then is the pick of the tree, with the cursor
// on its statement. The answer is the line of its statement, 0 where the text does not change
static unsigned int choose_put(const char *key, R2dSkeletonChooseRead *read)
{
    skeleton_editor_text_used(key, choose_skeleton_read, read, &read->run);
    R2dSkeletonChooseRead next = choose_read_begun();
    if (read->grows)
    {
        read->run.drag = VIEW_DRAG_BEGUN;
        next.line = skeleton_editor_run_put(key, &read->run);
        if (next.line == 0u)
        {
            return 0u;
        }
        skeleton_editor_text_used(key, choose_skeleton_read, &next, &next.run);
        next.run.drag = VIEW_DRAG_MOVED;
    }
    const unsigned int line = skeleton_editor_run_put(key, read->grows ? &next.run : &read->run);
    if (line == 0u)
    {
        return 0u;
    }
    // the pencil of the bones of a transform or of a path stays on for the next bone
    const unsigned int kind = read->grows ? next.kind : read->kind;
    const int lists = (s_choose.mode == R2D_SKELETON_CHOOSE_BONES) &&
                      ((kind == REDDO2D_CONSTRAINT_TRANSFORM) || (kind == REDDO2D_CONSTRAINT_PATH));
    skeleton_editor_cursor_placed(key, line);
    skeleton_editor_tree_read();
    // the pick of a row ends the mode
    EMBED_CALL(r2d_skeleton_editor.tree_picked, R2dSkeletonEditorCfg,
               .at = tree_row_lined(R2D_SKELETON_TREE_KIND(REDDO2D_TREE_CONSTRAINT), line));
    s_choose.mode = lists ? R2D_SKELETON_CHOOSE_BONES : R2D_SKELETON_CHOOSE_NONE;
    return line;
}

// the chains of the selected bones as the list, in the order of the table. The bone on show stands for no selection
static void choose_selection_read(const Reddo2dSkeleton *skeleton, void *context)
{
    (void)context;
    const unsigned int lead = skeleton_editor_bone_lead();
    const int held = skeleton_editor_picks_held();
    for (unsigned int bone = 0u; bone < skeleton->count.bones; bone += 1u)
    {
        if (held ? skeleton_editor_bone_picked(bone) : (bone == lead))
        {
            EMBED_CALL(cellul.copy, CatenaFinitaCfg, .dst = s_choose.list.names[s_choose.list.count],
                       .src = skeleton->bones[bone].name, .cap = REDDO2D_CHAIN_BYTES);
            s_choose.list.count += 1u;
        }
    }
}

unsigned int r2d_skeleton_choose_begun(const R2dSkeletonEditorCfg *args)
{
    const int again = (s_choose.mode == R2D_SKELETON_CHOOSE_NEW) && (s_choose.kind == args->at);
    s_choose.mode = R2D_SKELETON_CHOOSE_NONE;
    if (again || (args->at > REDDO2D_CONSTRAINT_PHYSICS) ||
        (((skeleton_editor_choose_offered() >> args->at) & 1u) == 0u))
    {
        return 0u;
    }
    s_choose.kind = args->at;
    s_choose.list.count = 0u;
    skeleton_editor_text_used(args->key, choose_selection_read, NULL, NULL);
    if (s_choose.list.count == 0u)
    {
        return 0u;
    }
    s_choose.mode = R2D_SKELETON_CHOOSE_NEW;
    if (args->at != REDDO2D_CONSTRAINT_PHYSICS)
    {
        return 0u;
    }
    R2dSkeletonChooseRead read = choose_read_begun();
    const unsigned int line = choose_put(args->key, &read);
    s_choose.mode = R2D_SKELETON_CHOOSE_NONE;
    return line;
}

unsigned int r2d_skeleton_choose_turned(const R2dSkeletonEditorCfg *args)
{
    const unsigned int mode = skeleton_editor_constraint_choice(args->at);
    const int again = s_choose.mode == mode;
    s_choose.mode = R2D_SKELETON_CHOOSE_NONE;
    if (again || (mode == R2D_SKELETON_CHOOSE_NONE) || (s_skeleton_editor.mode != R2D_SKELETON_EDITOR_SETUP))
    {
        return 0u;
    }
    s_choose.list.count = 0u;
    s_choose.mode = args->on ? R2D_SKELETON_CHOOSE_CLEARED : mode;
    if (!args->on)
    {
        return 0u;
    }
    R2dSkeletonChooseRead read = choose_read_begun();
    const unsigned int line = choose_put(args->key, &read);
    s_choose.mode = R2D_SKELETON_CHOOSE_NONE;
    return line;
}

unsigned int r2d_skeleton_choose_put(const R2dSkeletonEditorCfg *args)
{
    if (skeleton_editor_choosing() == R2D_SKELETON_CHOOSE_NONE)
    {
        return 0u;
    }
    R2dSkeletonChooseRead read = choose_read_begun();
    // the count of the lines of a text under REDDO2D_FILE_BYTES fits an unsigned int
    read.line = (unsigned int)args->line;
    read.placed = args->on;
    read.x = args->x;
    read.y = args->y;
    return choose_put(args->key, &read);
}

void r2d_skeleton_choose_ended(const R2dSkeletonEditorCfg *args)
{
    (void)args;
    skeleton_editor_choose_ended();
}

// The clipboard of the keys, as the clipboard buttons of Spine give it. Copy keeps the
// selected keys of the active animation, each with its statement and its curve. Cut keeps them, then deletes them.
//
// Paste puts the kept keys into the active animation at the frame on show. Each key keeps its time from the first
// kept key. A key of the same timeline at that time goes. The pasted keys become the selection, and a paste is one
// step of undo (dopesheet_paste.c).
//
// A key of a bone transform goes onto the bone of the selection, as Spine pastes it. A key of the attachment or the
// color of a `slot` goes onto the `slot` of the selection. Each other key stays on its own record

static R2dSkeletonTakeClip s_clipboard;

int r2d_skeleton_clip_copied(const R2dSkeletonEditorCfg *args)
{
    (void)args;
    if (!skeleton_editor_keys_taken() || !EMBED_CALL(r2d_skeleton_take.copied, R2dSkeletonTakeCfg,
                                                     .take_read = skeleton_editor_keys_take(), .clip = &s_clipboard))
    {
        return 0;
    }
    // a paste takes the last copy, of keys or of transforms
    skeleton_editor_transforms_dropped();
    skeleton_editor_toasted(
        &(R2dSkeletonToast){.action = "Copy", .things = {"Keys", NULL}, .counts = {s_clipboard.count, 0u}});
    return 1;
}

int r2d_skeleton_clip_cut(const R2dSkeletonEditorCfg *args)
{
    (void)args;
    return r2d_skeleton_clip_copied(&(R2dSkeletonEditorCfg){.key = NULL}) &&
           EMBED_CALL(r2d_skeleton_sheet.deleted, R2dSkeletonEditorCfg, .at = R2D_SKELETON_EDITOR_SHEET_KEYS);
}

int r2d_skeleton_clip_pasted(const R2dSkeletonEditorCfg *args)
{
    (void)args;
    const SkeletonEditor *const editor = &s_skeleton_editor;
    if ((s_clipboard.count == 0u) || (editor->mode != R2D_SKELETON_EDITOR_ANIMATE) ||
        !skeleton_editor_keys_whole_taken())
    {
        return 0;
    }
    R2dSkeletonTake *const take = skeleton_editor_keys_take();
    // a frame of an animation is far inside the places of a double
    const double start = (double)skeleton_editor_place() / ((double)REDDO2D_DOPESHEET_PARTS * take->fps);
    const int written =
        EMBED_CALL(r2d_skeleton_take.pasted, R2dSkeletonTakeCfg, .take = take, .clip_read = &s_clipboard,
                   .seconds = start, .kind = editor->sheet_selected_kind, .record = editor->sheet_selected) &&
        skeleton_editor_keys_written(REDDO2D_DOPESHEET_MOVED, 0.0, VIEW_DRAG_NONE);
    if (written)
    {
        skeleton_editor_toasted(
            &(R2dSkeletonToast){.action = "Paste", .things = {"Keys", NULL}, .counts = {s_clipboard.count, 0u}});
    }
    return written;
}

// Compensation of Spine for the drag and the number fields of a bone. With Images on, the
// attachments of the bone stay in their place, and with Bones on its child bones do (edit_compensate.c).
//
// The first change of a drag keeps the text and the values of each bone, and each move works from them. Thus no round
// of a move goes into the next one. In setup mode a move is one write, from the first changed statement to the last.
// The writes of a drag undo as one step.
//
// In animate mode the child bones take a change as the bone does, and each
// attachment with vertices takes a deform. Auto Key keys each. Spine keys no transform of a region, and thus a region
// goes with its bone there.
//
// While a drag applies one of the two, its word stands in the color of a change

// The press of a change. It holds whether one is kept, the cell of its text and the length, and the values of each
// bone. Then come the bits of the child values that a move changed. Whether a write went to the view and its end
// there follow, and then the options that the last move applied. Last come the options that the change forces
typedef struct
{
    int held;
    const CarcerMovableEntry *cell;
    unsigned long long length;
    Reddo2dPoseValues local[REDDO2D_BONES];
    unsigned int touched[REDDO2D_BONES];
    int put;
    Position end;
    unsigned int applied;
    unsigned int forced;
} SkeletonCompensate;

static SkeletonCompensate s_compensate;
// the vertices of an attachment after the move, kept here until the write has them in its text
static Reddo2dEditVertices s_compensate_made;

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

static unsigned int skeleton_editor_compensating(void)
{
    return s_skeleton_editor.compensate & (REDDO2D_COMPENSATE_IMAGES | REDDO2D_COMPENSATE_BONES);
}

// the options that the change on now takes: those that are on, and those that it forces
static unsigned int compensate_options(void)
{
    return skeleton_editor_compensating() | s_compensate.forced;
}

static unsigned int skeleton_editor_compensated(void)
{
    // a word lights only where its option is on
    return s_compensate.applied & skeleton_editor_compensating();
}

static void skeleton_editor_compensate_forced(void)
{
    s_compensate.forced = REDDO2D_COMPENSATE_IMAGES | REDDO2D_COMPENSATE_BONES;
}

void r2d_skeleton_compensate_turned(const R2dSkeletonEditorCfg *args)
{
    s_skeleton_editor.compensate ^= args->at & (REDDO2D_COMPENSATE_IMAGES | REDDO2D_COMPENSATE_BONES);
}

// the kept text given back, and nothing kept of the press
static void compensate_dropped(void)
{
    if (s_compensate.cell != NULL)
    {
        (void)g_platform_guard->movable_buf_release(s_compensate.cell, g_skeleton_owner);
        s_compensate.cell = NULL;
    }
    s_compensate.held = 0;
    s_compensate.applied = 0u;
}

static void skeleton_editor_compensate_released(void)
{
    compensate_dropped();
    s_compensate.forced = 0u;
}

// the values of each bone in the pose on show, and the deforms there, kept as those of the press
static void compensate_posed(const Reddo2dSkeleton *skeleton, void *context)
{
    (void)context;
    Reddo2dPose *const pose = skeleton_editor_pose_made(skeleton);
    if (pose == NULL)
    {
        return;
    }
    for (unsigned int at = 0u; at < skeleton->count.bones; at += 1u)
    {
        s_compensate.local[at] = pose->bones[at].local;
    }
    skeleton_editor_deform_pressed();
    g_platform_guard->buf_release(pose, g_skeleton_owner);
    s_compensate.held = 1;
}

// the text of the view kept in a cell of the movable tier, which outlasts the call until the release
static void compensate_text_kept(const EachTextLengthCfg *args)
{
    // a text is under REDDO2D_FILE_BYTES, and so the bytes are far inside a size
    const size_t bytes = (size_t)args->length;
    s_compensate.cell = g_platform_guard->movable_buf_alloc(bytes, g_skeleton_owner);
    s_compensate.length = args->length;
    if ((s_compensate.cell != NULL) && g_platform_guard->movable_buf_write(&(CarcerMovableCfg){
                                           .cell = s_compensate.cell, .offset = 0u, .src = args->text, .bytes = bytes}))
    {
        (void)EMBED_CALL(r2d_skeleton_run.read, R2dSkeletonRunCfg, .text = args->text, .length = args->length,
                         .use = compensate_posed, .context = args->context, .owner = g_skeleton_owner);
    }
}

// The deforms of the move of `read` given to the pose on show in animate mode. An attachment takes one where the move
// changes it, or where Images keeps it in its place
static void compensate_deformed(const CompensateRead *read, const Reddo2dSkeleton *skeleton, Reddo2dPose *poses,
                                const unsigned long long *picks)
{
    for (unsigned int at = 0u; at < skeleton->count.attachments; at += 1u)
    {
        if (EMBED_CALL(reddo2d_edit_compensation.deformed, Reddo2dEditCfg, .poses = poses, .vertex_picks = picks,
                       .items_read = read->set->item, .count = read->set->items, .bones = read->set->rode,
                       .options = compensate_options(), .attachment = at, .vertices_out = &s_compensate_made))
        {
            skeleton_editor_deform_moved(skeleton, &poses[0], &s_compensate_made);
        }
    }
    if (s_skeleton_editor.auto_key != 0)
    {
        skeleton_editor_deform_keying();
    }
}

// Each changed bone and each child bone with a change given to the pose on show in animate mode
static void compensate_keyed(CompensateRead *read, const Reddo2dSkeleton *skeleton, const Reddo2dPose *to,
                             const unsigned int *changed)
{
    unsigned int bones[REDDO2D_BONES];
    unsigned int bits[REDDO2D_BONES];
    Reddo2dPoseValues values[REDDO2D_BONES];
    unsigned int count = 0u;
    for (unsigned int at = 0u; at < skeleton->count.bones; at += 1u)
    {
        // a value that a move before this one changed goes with it, also where it is back at the press
        s_compensate.touched[at] |= changed[at];
        if (s_compensate.touched[at] != 0u)
        {
            bones[count] = at;
            bits[count] = s_compensate.touched[at];
            values[count] = to->bones[at].local;
            count += 1u;
        }
    }
    read->keyed = skeleton_editor_chain_keyed(bones, count, values, bits, read->drag);
}

// the move of the read worked out from the press, in the skeleton of the text of the press
static void compensate_moved(const Reddo2dSkeleton *skeleton, void *context)
{
    CompensateRead *const read = (CompensateRead *)context;
    Reddo2dPose *const poses = g_platform_guard->temporary_buf_alloc(2u * sizeof(Reddo2dPose), g_skeleton_owner);
    if (poses == NULL)
    {
        return;
    }
    skeleton_editor_posed(skeleton, &poses[0]);
    for (unsigned int at = 0u; at < skeleton->count.bones; at += 1u)
    {
        poses[0].bones[at].local = s_compensate.local[at];
    }
    skeleton_editor_deform_press_posed(&poses[0]);
    const R2dSkeletonBonesSet *const set = read->set;
    unsigned int changed[REDDO2D_BONES] = {0u};
    unsigned long long picks[R2D_SKELETON_PICK_WORDS] = {0ULL};
    Reddo2dPoseValues values[REDDO2D_BONES];
    for (unsigned int at = 0u; at < set->count; at += 1u)
    {
        const unsigned int bone = set->bones[at] % REDDO2D_BONES;
        values[bone] = set->values[at];
        changed[bone] = set->changed[at];
        picks[bone / 64u] |= 1ULL << (bone % 64u);
    }
    const unsigned int options =
        EMBED_CALL(reddo2d_edit_compensation.posed, Reddo2dEditCfg, .poses = poses, .vertex_picks = picks,
                   .values_read = values, .options = compensate_options(), .changed_out = changed);
    s_compensate.applied = options;
    if (s_skeleton_editor.mode == R2D_SKELETON_EDITOR_ANIMATE)
    {
        compensate_deformed(read, skeleton, poses, picks);
        compensate_keyed(read, skeleton, &poses[1], changed);
    }
    else
    {
        EMBED_CALL(r2d_skeleton_bone_change.compensated, R2dSkeletonBoneChangeCfg, .skeleton_read = skeleton,
                   .run = &read->run, .pose = poses, .set_read = set, .picks_read = picks, .changed_read = changed,
                   .options = compensate_options(), .vertices_out = &s_compensate_made);
    }
    read->made = 1;
    g_platform_guard->buf_release(poses, g_skeleton_owner);
}

// The run of `read` put into the view `key`. Each run of a drag starts at the same line, and it takes the place of the
// run before it. 1 where the text changed
static int compensate_run_put(const char *key, CompensateRead *read)
{
    R2dSkeletonRun *const run = &read->run;
    if ((run->cell == NULL) || (run->line == 0u))
    {
        return (int)skeleton_editor_run_put(key, run);
    }
    run->ends[1] = s_compensate.put ? s_compensate.end : run->ends[1];
    // the end of the run counts from its first line, which it takes from column 0
    Position end = {0ULL, 0ULL};
    end.line = EMBED_CALL(r2d_skeleton_run.end, R2dSkeletonRunCfg, .text = run->cell, .length = run->bytes,
                          .units_out = &end.col);
    end.line += run->ends[0].line;
    const int put = skeleton_editor_run_put(key, run) != 0u;
    s_compensate.end = put ? end : s_compensate.end;
    s_compensate.put = s_compensate.put || put;
    if (put)
    {
        // the cursor goes back to the statement of the bone, and the bone stays the selection
        skeleton_editor_cursor_placed(key, run->line);
    }
    return put;
}

static int skeleton_editor_compensate_moved(const char *key, const R2dSkeletonBonesSet *set, unsigned int drag,
                                            int *changes)
{
    if ((compensate_options() == 0u) && (set->items == 0u))
    {
        return 0;
    }
    const int selected = skeleton_editor_picks_held();
    if (!s_compensate.held)
    {
        compensate_dropped();
        s_compensate.put = 0;
        EMBED_CALL(memor.set, MemoriaCfg, .dst = s_compensate.touched, .val = 0, .bytes = sizeof(s_compensate.touched));
        (void)EMBED_CALL(document_key.text_each, DocumentKeyCfg, .key = key, .each = compensate_text_kept,
                         .context = NULL);
    }
    // a text is under REDDO2D_FILE_BYTES, and so the bytes are far inside a size
    const size_t bytes = (size_t)s_compensate.length;
    char *const text = s_compensate.held ? g_platform_guard->temporary_buf_alloc(bytes, g_skeleton_owner) : NULL;
    if (text == NULL)
    {
        return 0;
    }
    CompensateRead read = {.set = set, .drag = drag};
    read.run.text = text;
    read.run.length = s_compensate.length;
    read.run.drag = drag;
    read.run.owner = g_skeleton_owner;
    if (g_platform_guard->movable_buf_read(
            &(CarcerMovableCfg){.cell = s_compensate.cell, .offset = 0u, .dst = text, .bytes = bytes}))
    {
        (void)EMBED_CALL(r2d_skeleton_run.read, R2dSkeletonRunCfg, .text = text, .length = s_compensate.length,
                         .use = compensate_moved, .context = &read, .owner = g_skeleton_owner);
    }
    if (read.made)
    {
        const int animate = s_skeleton_editor.mode == R2D_SKELETON_EDITOR_ANIMATE;
        *changes = animate ? read.keyed : compensate_run_put(key, &read);
        if (selected && !animate && *changes)
        {
            // the statement can have a new line, and the selection stays with it
            s_skeleton_editor.pick_cursor = skeleton_editor_cursor_line() - 1ULL;
        }
    }
    g_platform_guard->buf_release(text, g_skeleton_owner);
    return read.made;
}

// The properties of the picked constraint, as Spine gives them. Each kind of constraint
// has a table of rows. A row is a name, a check, a number, a choice of words, or a button. A weight shows from 0 to
// 100, and the text of the skeleton holds it from 0 to 1.
//
// In setup mode a change goes into the statement of the constraint, and a value at its default has no key there. In
// animate mode a value with a timeline takes a change that no key holds, and the viewport shows it. Auto Key keys it at
// once, and K keys it with the other changes. The key button of a row keys each value of its timeline.
//
// The values on show come from a pose of the text at the frame on show. The read runs again only where the text, the
// frame, the constraint or a change is new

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
    unsigned int row_count;
    int linked;
} SkeletonConstraint;

static SkeletonConstraint s_constraint;

// the copied settings: whether there are any, the kind of their constraint, and its values
typedef struct
{
    int held;
    unsigned int kind;
    double values[REDDO2D_CONSTRAINT_VALUES];
} ConstraintCopied;

static ConstraintCopied s_copied;

static int skeleton_editor_constraint_held(void)
{
    unsigned int any = 0u;
    for (unsigned int at = 0u; at < REDDO2D_CONSTRAINTS; at += 1u)
    {
        any |= s_constraint.changed[at];
    }
    return any != 0u;
}

static void skeleton_editor_constraint_cleared(void)
{
    EMBED_CALL(memor.set, MemoriaCfg, .dst = s_constraint.changed, .val = 0, .bytes = sizeof(s_constraint.changed));
    EMBED_CALL(memor.set, MemoriaCfg, .dst = s_constraint.keying, .val = 0, .bytes = sizeof(s_constraint.keying));
    s_constraint.serial += 1ULL;
}

static void skeleton_editor_constraint_keying(void)
{
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = s_constraint.keying, .src = s_constraint.changed,
               .bytes = sizeof(s_constraint.keying));
}

static void skeleton_editor_constraint_keyed(int written)
{
    for (unsigned int at = 0u; at < REDDO2D_CONSTRAINTS; at += 1u)
    {
        s_constraint.changed[at] &= ~(written ? s_constraint.keying[at] : 0u);
        s_constraint.keying[at] = 0u;
    }
    s_constraint.serial += 1ULL;
}

static void skeleton_editor_constraint_posed(Reddo2dPose *pose)
{
    const Reddo2dSkeleton *const skeleton = pose->skeleton;
    for (unsigned int at = 0u; at < skeleton->count.constraints; at += 1u)
    {
        for (unsigned int line = 0u; line < R2D_CONSTRAINT_TIMELINES; line += 1u)
        {
            unsigned int count = 0u;
            const unsigned int first = EMBED_CALL(r2d_skeleton_constraint_rule.first, R2dSkeletonConstraintRuleCfg,
                                                  .kind = skeleton->constraints[at].kind,
                                                  .timeline = REDDO2D_TIMELINE_MIX + line, .count_out = &count);
            const int own = ((s_constraint.changed[at] >> line) & 1u) != 0u;
            for (unsigned int value = first; own && (value < (first + count)); value += 1u)
            {
                pose->constraint[at][value] = s_constraint.change[at][value];
            }
        }
    }
}

static int skeleton_editor_constraint_put(const R2dSkeletonKeyPutCfg *put)
{
    R2dSkeletonKeyPutCfg own = *put;
    own.keying = s_constraint.keying;
    own.values_read = s_constraint.change;
    return r2d_skeleton_key_put.constraints(&own);
}

// the picked constraint of `skeleton` into the read `context`, at the frame on show
static void constraint_read(const Reddo2dSkeleton *skeleton, void *context)
{
    R2dSkeletonConstraintRead *const read = (R2dSkeletonConstraintRead *)context;
    const unsigned int constraint = read->constraint;
    Reddo2dPose *const pose = (constraint < skeleton->count.constraints) ? skeleton_editor_pose_made(skeleton) : NULL;
    if (pose == NULL)
    {
        return;
    }
    const int animates = skeleton_editor_inherit_animates();
    *read = EMBED_CALL(r2d_skeleton_constraint_rule.read, R2dSkeletonConstraintRuleCfg, .skeleton_read = skeleton,
                       .pose_read = pose, .constraint = constraint, .animates = animates,
                       .animation = animates ? skeleton_editor_animation_found(skeleton) : REDDO2D_NONE,
                       .place = skeleton_editor_place());
    g_platform_guard->buf_release(pose, g_skeleton_owner);
}

// The picked constraint read again where a mark of the last read is new. A play shows a new frame each few
// milliseconds, and the properties follow it as it stops
static void constraint_followed(void)
{
    const SkeletonEditor *const editor = &s_skeleton_editor;
    DocumentMarks marks;
    const int placed = (editor->key[0] != '\0') && document_marks(editor->key, &marks);
    const unsigned long long seen[CONSTRAINT_MARKS] = {
        placed ? marks.serial : 0ULL, editor->mode,   skeleton_editor_place(), editor->constraint_picked,
        s_constraint.serial,          s_skins.serial, editor->span.frames};
    if (editor->playing ||
        (EMBED_CALL(memor.cmp, MemoriaCfg, .src = seen, .other = s_constraint.marks, .bytes = sizeof(seen)) == 0))
    {
        return;
    }
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = s_constraint.marks, .src = seen, .bytes = sizeof(seen));
    R2dSkeletonConstraintRead *const read = &s_constraint.read;
    *read = (R2dSkeletonConstraintRead){.constraint = editor->constraint_picked};
    s_constraint.row_count = 0u;
    if (placed && (editor->constraint_picked != REDDO2D_NONE))
    {
        skeleton_editor_text_used(editor->key, constraint_read, read, NULL);
    }
    const unsigned int count = read->found
                                   ? EMBED_CALL(r2d_skeleton_constraint_rule.ruled, R2dSkeletonConstraintRuleCfg,
                                                .read_from = read, .rules_out = s_constraint.rows)
                                   : 0u;
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        const R2dSkeletonConstraintRule *const rule = s_constraint.rows[at];
        // a value of a constraint is far inside the range of a float
        const float number = (float)(read->values[rule->value] * EMBED_CALL(r2d_skeleton_constraint_rule.scale,
                                                                            R2dSkeletonConstraintRuleCfg, .rule = rule,
                                                                            .read_from = &s_constraint.read));
        EMBED_CALL(r2d_skeleton_number.put, R2dSkeletonNumberCfg, .number = number, .places = R2D_CONSTRAINT_PLACES,
                   .text_out = s_constraint.texts[at]);
    }
    s_constraint.row_count = count;
}

// 1 where the row `rule` takes no change now
static int constraint_locked(const R2dSkeletonConstraintRule *rule)
{
    return EMBED_CALL(r2d_skeleton_constraint_rule.locked, R2dSkeletonConstraintRuleCfg, .rule = rule,
                      .setup = s_skeleton_editor.mode == R2D_SKELETON_EDITOR_SETUP,
                      .animates = skeleton_editor_inherit_animates());
}

// the state of the key button of the row `rule`, one of R2D_SKELETON_EDITOR_KEY_*
static unsigned int constraint_state(const R2dSkeletonConstraintRule *rule)
{
    const R2dSkeletonConstraintRead *const read = &s_constraint.read;
    const int found = read->constraint < REDDO2D_CONSTRAINTS;
    return EMBED_CALL(r2d_skeleton_constraint_rule.state, R2dSkeletonConstraintRuleCfg, .rule = rule, .read_from = read,
                      .changed = found ? s_constraint.changed[read->constraint] : 0u,
                      .animates = skeleton_editor_inherit_animates());
}

// The properties of the groups Images and Audio, as rows of the same view. The first is the check Limit scanning, and
// the second is the path of the folder. Refresh and Browse are words under them
#define FILES_LIMIT 0u
#define FILES_PATH 1u
#define FILES_ROWS 2u

// the node whose folder a person chooses in the picker of the system
static unsigned int s_files_browsing;

// the kind of the files of the picked group, REDDO2D_MEDIA_KINDS where the pick is another one
static unsigned int files_kind(void)
{
    const unsigned int group = s_skeleton_editor.group_picked;
    const unsigned int other = (group == REDDO2D_TREE_AUDIO) ? REDDO2D_MEDIA_AUDIO : REDDO2D_MEDIA_KINDS;
    return (group == REDDO2D_TREE_IMAGES) ? REDDO2D_MEDIA_IMAGES : other;
}

static int skeleton_editor_files_offered(void)
{
    return files_kind() != REDDO2D_MEDIA_KINDS;
}

// the path of the picked group, NULL for the row of the check
static const char *files_text(unsigned int at)
{
    R2dSkeletonMediaShown media;
    EMBED_CALL(r2d_skeleton_media.shown, R2dSkeletonMediaCfg, .shown_out = &media);
    return (at == FILES_PATH) ? media.paths[files_kind()] : NULL;
}

static void files_shown(R2dSkeletonConstraintShown *shown_out)
{
    R2dSkeletonMediaShown media;
    EMBED_CALL(r2d_skeleton_media.shown, R2dSkeletonMediaCfg, .shown_out = &media);
    const unsigned int kind = files_kind();
    *shown_out = (R2dSkeletonConstraintShown){.rows = FILES_ROWS};
    shown_out->row[FILES_LIMIT] = (R2dSkeletonConstraintRow){.label = "Limit scanning",
                                                             .type = R2D_SKELETON_CONSTRAINT_CHECK,
                                                             .text = "",
                                                             .lit = media.limited[kind],
                                                             .state = R2D_SKELETON_EDITOR_KEY_OFF};
    shown_out->row[FILES_PATH] = (R2dSkeletonConstraintRow){.label = "Path",
                                                            .type = R2D_SKELETON_CONSTRAINT_NUMBER,
                                                            .text = media.paths[kind],
                                                            .state = R2D_SKELETON_EDITOR_KEY_OFF};
}

// The path `path` put into the text of the view `key` for the files of the kind `kind`, as one step of undo. The cursor
// stays on its statement. 1 where the text changed
static int files_path_put(const char *key, unsigned int kind, const char *path)
{
    static const char *const s_words[REDDO2D_MEDIA_KINDS] = {"images", "audio"};
    Position cursor = {0ULL, 0ULL};
    const int held = EMBED_CALL(view_cursor_table.cursor, ViewCursorCfg, .key = key, .cursor = &cursor);
    R2dSkeletonChangeHead change = {.key_word = s_words[kind % REDDO2D_MEDIA_KINDS], .word = path};
    skeleton_editor_text_used(key, r2d_skeleton_change.head, &change, &change.run);
    const unsigned int line = skeleton_editor_run_put(key, &change.run);
    if (line == 0u)
    {
        return 0;
    }
    if (held)
    {
        // a cursor past the statement moves with its own line
        const int past = (cursor.line + 1ULL) > (unsigned long long)line;
        const long long moved = (long long)cursor.line + (past ? change.moves : 0);
        skeleton_editor_cursor_placed(key, (unsigned long long)moved + 1ULL);
    }
    skeleton_editor_tree_read();
    return 1;
}

int r2d_skeleton_files_browsing(const R2dSkeletonEditorCfg *args)
{
    (void)args;
    const unsigned int kind = files_kind();
    if ((kind == REDDO2D_MEDIA_KINDS) ||
        !EMBED_CALL(r2d_skeleton_exporter.asked, R2dSkeletonExporterCfg, .at = R2D_SKELETON_EXPORTER_MEDIA_FOLDER))
    {
        return 0;
    }
    s_files_browsing = kind;
    return 1;
}

int r2d_skeleton_files_browsed(const R2dSkeletonEditorCfg *args)
{
    const char *const chosen =
        EMBED_CALL(r2d_skeleton_exporter.text, R2dSkeletonExporterCfg, .at = R2D_SKELETON_EXPORTER_MEDIA);
    if ((chosen == NULL) || (chosen[0] == '\0'))
    {
        return 0;
    }
    char folder[PATH_MAX_LEN];
    char path[REDDO2D_CHAIN_BYTES];
    skeleton_editor_folder(folder);
    const int named = EMBED_CALL(r2d_skeleton_media.relative, R2dSkeletonMediaCfg, .folder = folder, .path = chosen,
                                 .path_out = path);
    EMBED_CALL(r2d_skeleton_exporter.typed, R2dSkeletonExporterCfg, .at = R2D_SKELETON_EXPORTER_MEDIA, .text = "",
               .length = 0u);
    return named && files_path_put(args->key, s_files_browsing, path);
}

void r2d_skeleton_files_refreshed(const R2dSkeletonEditorCfg *args)
{
    (void)args;
    EMBED_CALL(r2d_skeleton_media.refreshed, R2dSkeletonMediaCfg, .kind = 0u);
    // the first bake of a file gives its first rows
    if (s_skeleton_editor.rows != 0u)
    {
        skeleton_editor_tree_read();
    }
}

static void skeleton_editor_constraint_shown(R2dSkeletonConstraintShown *shown_out)
{
    if (skeleton_editor_files_offered())
    {
        files_shown(shown_out);
        return;
    }
    // the rows of a sequence are rows of the same view
    if (skeleton_editor_sequence_offered())
    {
        skeleton_editor_sequence_shown(shown_out);
        return;
    }
    constraint_followed();
    const R2dSkeletonConstraintRead *const read = &s_constraint.read;
    *shown_out = (R2dSkeletonConstraintShown){.rows = s_constraint.row_count};
    for (unsigned int at = 0u; at < s_constraint.row_count; at += 1u)
    {
        const R2dSkeletonConstraintRule *const rule = s_constraint.rows[at];
        R2dSkeletonConstraintRow *const row = &shown_out->row[at];
        const int named = rule->type == R2D_SKELETON_CONSTRAINT_NAME;
        const int linking = rule->type == R2D_SKELETON_CONSTRAINT_LINK;
        *row = (R2dSkeletonConstraintRow){.label = rule->label,
                                          .type = rule->type,
                                          .text = named ? read->names[rule->value] : s_constraint.texts[at],
                                          // a mode is a small whole number, and a check is 1 or 0
                                          .lit = linking ? (unsigned int)s_constraint.linked
                                                         : (unsigned int)(read->values[rule->value] > 0.0),
                                          .state = constraint_state(rule),
                                          .locked = constraint_locked(rule),
                                          .beside = (rule->flags & R2D_CONSTRAINT_BESIDE) != 0u};
        if (named && (s_skeleton_editor.mode == R2D_SKELETON_EDITOR_SETUP))
        {
            const int clears = (rule->value == R2D_CONSTRAINT_CHILD) && (read->links == 2u);
            row->edits = clears ? 2u : 1u;
            // the pencil of the mode on now is lit
            row->lit = (unsigned int)(skeleton_editor_choosing() == skeleton_editor_constraint_choice(at));
        }
        if (rule->type == R2D_SKELETON_CONSTRAINT_WORDS)
        {
            row->lit = (unsigned int)read->values[rule->value];
            row->words =
                EMBED_CALL(r2d_skeleton_constraint_rule.words, R2dSkeletonConstraintRuleCfg, .rule = rule, .text = 0);
        }
        if ((rule->flags & R2D_CONSTRAINT_GLOBAL) != 0u)
        {
            const unsigned int value = REDDO2D_PHYSICS_INERTIA_GLOBAL + (rule->value - REDDO2D_PHYSICS_INERTIA);
            row->global = (read->values[value] != 0.0) ? 2u : 1u;
        }
    }
}

static unsigned int skeleton_editor_constraint_choice(unsigned int at)
{
    static const unsigned int s_choices[R2D_CONSTRAINT_NAMES] = {R2D_SKELETON_CHOOSE_BONES, R2D_SKELETON_CHOOSE_CHILD,
                                                                 R2D_SKELETON_CHOOSE_TARGET};
    const int named = (at < s_constraint.row_count) && (s_constraint.rows[at]->type == R2D_SKELETON_CONSTRAINT_NAME);
    return named ? s_choices[s_constraint.rows[at]->value] : R2D_SKELETON_CHOOSE_NONE;
}

static int skeleton_editor_constraint_path(void)
{
    const unsigned int mode = skeleton_editor_choosing();
    const int news = (mode == R2D_SKELETON_CHOOSE_NEW) && (skeleton_editor_choose_kind() == REDDO2D_CONSTRAINT_PATH);
    const int own = (mode == R2D_SKELETON_CHOOSE_TARGET) && s_constraint.read.found &&
                    (s_constraint.read.kind == REDDO2D_CONSTRAINT_PATH);
    return news || own;
}

static const char *skeleton_editor_constraint_text(unsigned int at)
{
    if (skeleton_editor_files_offered())
    {
        return files_text(at);
    }
    if (skeleton_editor_sequence_offered())
    {
        return skeleton_editor_sequence_text(at);
    }
    constraint_followed();
    const int numbered =
        (at < s_constraint.row_count) && (s_constraint.rows[at]->type == R2D_SKELETON_CONSTRAINT_NUMBER);
    return (numbered && !constraint_locked(s_constraint.rows[at])) ? s_constraint.texts[at] : NULL;
}

// the value `value` of the row `rule` put into the statement of the picked constraint. `drag` is the step of undo
static int constraint_written(const R2dSkeletonConstraintRule *rule, double value, unsigned int drag)
{
    char word[R2D_CONSTRAINT_WORD_BYTES];
    const int held = EMBED_CALL(r2d_skeleton_constraint_rule.worded, R2dSkeletonConstraintRuleCfg, .rule = rule,
                                .value = value, .text_out = word);
    return skeleton_editor_line_word_put(s_skeleton_editor.key, s_constraint.read.line, rule->word, held ? word : NULL,
                                         drag);
}

// The timelines of the bits `bits` of the constraint at the place `constraint` made changes, whose values are in the
// table. They take a key where Auto Key is on or `keys` is 1. `drag` is the step of undo. 1 where the text changed
static int constraint_held_put(unsigned int constraint, unsigned int bits, int keys, unsigned int drag)
{
    SkeletonEditor *const editor = &s_skeleton_editor;
    // a change of another frame went with that frame
    editor->change_at = skeleton_editor_place();
    s_constraint.changed[constraint] |= bits;
    s_constraint.serial += 1ULL;
    if (keys || (editor->auto_key != 0))
    {
        s_constraint.keying[constraint] |= bits;
        return skeleton_editor_visible_key(drag);
    }
    skeleton_editor_frame_read();
    return 0;
}

// the values of the timelines of the bits `bits` put from the read into the table of the changes
static void constraint_amounts_held(unsigned int bits)
{
    const R2dSkeletonConstraintRead *const read = &s_constraint.read;
    for (unsigned int line = 0u; line < R2D_CONSTRAINT_TIMELINES; line += 1u)
    {
        unsigned int count = 0u;
        const unsigned int first =
            EMBED_CALL(r2d_skeleton_constraint_rule.first, R2dSkeletonConstraintRuleCfg, .kind = read->kind,
                       .timeline = REDDO2D_TIMELINE_MIX + line, .count_out = &count);
        const int own = ((bits >> line) & 1u) != 0u;
        for (unsigned int value = first; own && (value < (first + count)); value += 1u)
        {
            // a value of a constraint is far inside the range of a float
            s_constraint.change[read->constraint][value] = (float)read->values[value];
        }
    }
}

// The timelines of the bits `bits` of the picked constraint as changes, from the values of the read. They take a key
// where Auto Key is on or `keys` is 1. 1 where the text changed
static int constraint_changed(unsigned int bits, int keys)
{
    constraint_amounts_held(bits);
    return constraint_held_put(s_constraint.read.constraint, bits, keys, VIEW_DRAG_NONE);
}

static int skeleton_editor_constraint_positioned(unsigned int constraint, unsigned int line, double value,
                                                 unsigned int drag)
{
    if (s_skeleton_editor.mode == R2D_SKELETON_EDITOR_SETUP)
    {
        char word[R2D_SKELETON_FIELD_BYTES];
        VerbaLinea out = mmgr_line_over(word, sizeof(word));
        statement_value_put(&out, value);
        (void)mmgr_line_finish(&out);
        return skeleton_editor_line_word_put(s_skeleton_editor.key, line, "position", word, drag);
    }
    if (!skeleton_editor_inherit_animates() || (constraint >= REDDO2D_CONSTRAINTS))
    {
        return 0;
    }
    // a position is a few lengths of a path, far inside the range of a float
    s_constraint.change[constraint][REDDO2D_PATH_POSITION] = (float)value;
    return constraint_held_put(constraint, R2D_CONSTRAINT_BIT(REDDO2D_TIMELINE_POSITION), 0, drag);
}

// The value `value` for the row `at`, and for each other weight with it where Link sliders is on. 1 where the text
// changed
static int constraint_put(unsigned int at, double value)
{
    const R2dSkeletonConstraintRule *const rule = s_constraint.rows[at];
    R2dSkeletonConstraintRead *const read = &s_constraint.read;
    if ((value == read->values[rule->value]) || constraint_locked(rule))
    {
        return 0;
    }
    const int links = s_constraint.linked && ((rule->flags & R2D_CONSTRAINT_LINKED) != 0u);
    if (s_skeleton_editor.mode == R2D_SKELETON_EDITOR_ANIMATE)
    {
        for (unsigned int row = 0u; row < s_constraint.row_count; row += 1u)
        {
            const R2dSkeletonConstraintRule *const other = s_constraint.rows[row];
            const int takes = (row == at) || (links && ((other->flags & R2D_CONSTRAINT_LINKED) != 0u));
            read->values[other->value] = takes ? value : read->values[other->value];
        }
        return constraint_changed(R2D_CONSTRAINT_BIT(rule->timeline), 0);
    }
    double values[R2D_SKELETON_CONSTRAINT_ROWS];
    const unsigned int puts =
        EMBED_CALL(r2d_skeleton_constraint_rule.linked, R2dSkeletonConstraintRuleCfg, .rules_read = s_constraint.rows,
                   .rules = s_constraint.row_count, .read_from = read, .at = at, .links = links, .value = value,
                   .values_out = values);
    int written = 0;
    // each write reads the rows again, and thus the walk takes the rows of now
    const R2dSkeletonConstraintRule *rows[R2D_SKELETON_CONSTRAINT_ROWS];
    const unsigned int count = s_constraint.row_count;
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = rows, .src = s_constraint.rows, .bytes = sizeof(rows));
    for (unsigned int row = 0u; row < count; row += 1u)
    {
        if (((puts >> row) & 1u) != 0u)
        {
            written |= constraint_written(rows[row], values[row], written ? VIEW_DRAG_MOVED : VIEW_DRAG_BEGUN);
        }
    }
    return written;
}

static int skeleton_editor_constraint_typed(unsigned int at, const char *text, unsigned long long length)
{
    if (skeleton_editor_files_offered())
    {
        return (at == FILES_PATH) && files_path_put(s_skeleton_editor.key, files_kind(), text);
    }
    if (skeleton_editor_sequence_offered())
    {
        return skeleton_editor_sequence_typed(at, text, length);
    }
    char act = '=';
    float operand = 0.0f;
    if ((skeleton_editor_constraint_text(at) == NULL) ||
        !EMBED_CALL(r2d_skeleton_number.read, R2dSkeletonNumberCfg, .text = text, .length = length, .act_out = &act,
                    .number_out = &operand))
    {
        return 0;
    }
    const R2dSkeletonConstraintRule *const rule = s_constraint.rows[at];
    const double scale = EMBED_CALL(r2d_skeleton_constraint_rule.scale, R2dSkeletonConstraintRuleCfg, .rule = rule,
                                    .read_from = &s_constraint.read);
    // a value of a constraint is far inside the range of a float
    const float held = (float)(s_constraint.read.values[rule->value] * scale);
    const double number = (double)EMBED_CALL(r2d_skeleton_number.acted, R2dSkeletonNumberCfg, .act = act,
                                             .number = held, .operand = operand);
    return constraint_put(at, EMBED_CALL(r2d_skeleton_constraint_rule.bounded, R2dSkeletonConstraintRuleCfg,
                                         .rule = rule, .read_from = &s_constraint.read, .value = number));
}

static int skeleton_editor_constraint_stepped(unsigned int at, float steps)
{
    if (skeleton_editor_files_offered())
    {
        return 0;
    }
    if (skeleton_editor_sequence_offered())
    {
        return skeleton_editor_sequence_stepped(at, steps);
    }
    if (skeleton_editor_constraint_text(at) == NULL)
    {
        return 0;
    }
    const R2dSkeletonConstraintRule *const rule = s_constraint.rows[at];
    const double scale = EMBED_CALL(r2d_skeleton_constraint_rule.scale, R2dSkeletonConstraintRuleCfg, .rule = rule,
                                    .read_from = &s_constraint.read);
    const double number = (s_constraint.read.values[rule->value] * scale) + ((double)steps * rule->step);
    return constraint_put(at, EMBED_CALL(r2d_skeleton_constraint_rule.bounded, R2dSkeletonConstraintRuleCfg,
                                         .rule = rule, .read_from = &s_constraint.read, .value = number));
}

// the six offsets that Match gives, written as one step of undo
static int constraint_match(void)
{
    // each write reads the constraint again, and thus the walk takes the rows and the offsets of now
    const R2dSkeletonConstraintRead read = s_constraint.read;
    const R2dSkeletonConstraintRule *rows[R2D_SKELETON_CONSTRAINT_ROWS];
    const unsigned int count = s_constraint.row_count;
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = rows, .src = s_constraint.rows, .bytes = sizeof(rows));
    int written = 0;
    for (unsigned int row = 0u; row < count; row += 1u)
    {
        double value = 0.0;
        if (EMBED_CALL(r2d_skeleton_constraint_rule.offset, R2dSkeletonConstraintRuleCfg, .rule = rows[row],
                       .read_from = &read, .values_out = &value))
        {
            written |= constraint_written(rows[row], value, written ? VIEW_DRAG_MOVED : VIEW_DRAG_BEGUN);
        }
    }
    return written;
}

int r2d_skeleton_constraint_pressed(const R2dSkeletonEditorCfg *args)
{
    if (skeleton_editor_files_offered())
    {
        if (args->at == FILES_LIMIT)
        {
            EMBED_CALL(r2d_skeleton_media.limited, R2dSkeletonMediaCfg, .kind = files_kind());
            skeleton_editor_tree_read();
        }
        return 0;
    }
    if (skeleton_editor_sequence_offered())
    {
        return skeleton_editor_sequence_pressed(args->at, args->to);
    }
    constraint_followed();
    if (args->at >= s_constraint.row_count)
    {
        return 0;
    }
    const R2dSkeletonConstraintRule *const rule = s_constraint.rows[args->at];
    if (rule->type == R2D_SKELETON_CONSTRAINT_LINK)
    {
        s_constraint.linked = !s_constraint.linked;
        return 0;
    }
    if (constraint_locked(rule))
    {
        return 0;
    }
    if (rule->type == R2D_SKELETON_CONSTRAINT_ACT)
    {
        return constraint_match();
    }
    if ((rule->type == R2D_SKELETON_CONSTRAINT_WORDS) && (args->to < R2D_SKELETON_CONSTRAINT_CHOICES) &&
        (EMBED_CALL(r2d_skeleton_constraint_rule.words, R2dSkeletonConstraintRuleCfg, .rule = rule,
                    .text = 1)[args->to] != NULL))
    {
        // a place of a word is a small whole number
        return constraint_put(args->at, (double)args->to);
    }
    return (rule->type == R2D_SKELETON_CONSTRAINT_CHECK) &&
           constraint_put(args->at, (s_constraint.read.values[rule->value] != 0.0) ? 0.0 : 1.0);
}

unsigned long long r2d_skeleton_constraint_named(const R2dSkeletonEditorCfg *args)
{
    constraint_followed();
    const R2dSkeletonConstraintRead *const read = &s_constraint.read;
    if ((args->at >= s_constraint.row_count) || (s_constraint.rows[args->at]->type != R2D_SKELETON_CONSTRAINT_NAME))
    {
        return 0ULL;
    }
    const unsigned int name = s_constraint.rows[args->at]->value;
    if (name == R2D_CONSTRAINT_TARGET)
    {
        return read->target_line;
    }
    if (name == R2D_CONSTRAINT_CHILD)
    {
        return (read->links == 2u) ? read->bone_lines[1] : 0ULL;
    }
    // each bone of the constraint becomes the selection, and the cursor goes to the first of them
    const unsigned int bones = (read->kind == REDDO2D_CONSTRAINT_IK) ? 1u : read->links;
    EMBED_CALL(r2d_skeleton_bones.cleared, R2dSkeletonEditorCfg, .key = NULL);
    for (unsigned int at = 0u; (at < bones) && (at < REDDO2D_BONES); at += 1u)
    {
        (void)EMBED_CALL(r2d_skeleton_bones.picked, R2dSkeletonEditorCfg, .line = read->bone_lines[bones - 1u - at],
                         .adds = at != 0u);
    }
    return (bones != 0u) ? read->bone_lines[0] : 0ULL;
}

int r2d_skeleton_constraint_keyed(const R2dSkeletonEditorCfg *args)
{
    if (skeleton_editor_sequence_offered())
    {
        return skeleton_editor_sequence_key(args->at);
    }
    constraint_followed();
    if ((args->at >= s_constraint.row_count) ||
        (constraint_state(s_constraint.rows[args->at]) == R2D_SKELETON_EDITOR_KEY_OFF))
    {
        return 0;
    }
    const R2dSkeletonConstraintRule *const rule = s_constraint.rows[args->at];
    if ((rule->timeline == REDDO2D_TIMELINE_RESET) && (rule->value == R2D_CONSTRAINT_RESET_ALL))
    {
        // a reset has no value, and one put of keys takes the key of each constraint
        const unsigned long long physics = s_constraint.read.physics;
        for (unsigned int at = 0u; at < REDDO2D_CONSTRAINTS; at += 1u)
        {
            const unsigned int bit =
                (((physics >> (at % 64u)) & 1ULL) != 0ULL) ? R2D_CONSTRAINT_BIT(rule->timeline) : 0u;
            s_constraint.changed[at] |= bit;
            s_constraint.keying[at] |= bit;
        }
        s_skeleton_editor.change_at = skeleton_editor_place();
        s_constraint.serial += 1ULL;
        return skeleton_editor_visible_key(VIEW_DRAG_NONE);
    }
    return constraint_changed(R2D_CONSTRAINT_BIT(rule->timeline), 1);
}

int r2d_skeleton_constraint_copied(const R2dSkeletonEditorCfg *args)
{
    constraint_followed();
    const R2dSkeletonConstraintRead *const read = &s_constraint.read;
    s_copied.held = args->on && read->found;
    if (s_copied.held)
    {
        s_copied.kind = read->kind;
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = s_copied.values, .src = read->values, .bytes = sizeof(read->values));
        skeleton_editor_toasted(
            &(R2dSkeletonToast){.action = "Copy", .things = {"Constraints", NULL}, .counts = {1u, 0u}});
    }
    return s_copied.held;
}

// The copied values that differ put into the statement of the picked constraint. `written` is 1 where the step of undo
// has a write already, and the answer is 1 where it has one now
static int constraint_pasted_setup(int written)
{
    // each write reads the rows again, and thus the walk takes the rows and the values of now
    const R2dSkeletonConstraintRule *rows[R2D_SKELETON_CONSTRAINT_ROWS];
    double values[REDDO2D_CONSTRAINT_VALUES];
    const unsigned int count = s_constraint.row_count;
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = rows, .src = s_constraint.rows, .bytes = sizeof(rows));
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = values, .src = s_constraint.read.values, .bytes = sizeof(values));
    int led = 0;
    for (unsigned int row = 0u; row < count; row += 1u)
    {
        const R2dSkeletonConstraintRule *const rule = rows[row];
        if (!EMBED_CALL(r2d_skeleton_constraint_rule.valued, R2dSkeletonConstraintRuleCfg, .rule = rule))
        {
            continue;
        }
        const double value = s_copied.values[rule->value];
        const int differs = value != values[rule->value];
        // a value that the statement leaves out can follow the value before it
        if (differs || led)
        {
            written |= constraint_written(rule, value, written ? VIEW_DRAG_MOVED : VIEW_DRAG_BEGUN);
        }
        led = differs && ((rule->flags & R2D_CONSTRAINT_LEADS) != 0u);
        const unsigned int own = rule->value - REDDO2D_PHYSICS_INERTIA;
        const int global = (rule->flags & R2D_CONSTRAINT_GLOBAL) != 0u;
        const double on = global ? s_copied.values[REDDO2D_PHYSICS_INERTIA_GLOBAL + own] : 0.0;
        if (global && (on != values[REDDO2D_PHYSICS_INERTIA_GLOBAL + own]))
        {
            written |= skeleton_editor_line_word_put(
                s_skeleton_editor.key, s_constraint.read.line,
                EMBED_CALL(r2d_skeleton_constraint_rule.global_word, R2dSkeletonConstraintRuleCfg, .at = own),
                (on != 0.0) ? "true" : NULL, written ? VIEW_DRAG_MOVED : VIEW_DRAG_BEGUN);
        }
    }
    return written;
}

// The copied values that differ made changes of the picked constraint, 1 where one differs
static int constraint_pasted_change(void)
{
    R2dSkeletonConstraintRead *const read = &s_constraint.read;
    // a value with no timeline belongs to setup mode
    unsigned int bits = 0u;
    for (unsigned int row = 0u; row < s_constraint.row_count; row += 1u)
    {
        const R2dSkeletonConstraintRule *const rule = s_constraint.rows[row];
        const int takes = EMBED_CALL(r2d_skeleton_constraint_rule.valued, R2dSkeletonConstraintRuleCfg, .rule = rule) &&
                          !constraint_locked(rule) && (s_copied.values[rule->value] != read->values[rule->value]);
        bits |= takes ? R2D_CONSTRAINT_BIT(rule->timeline) : 0u;
        read->values[rule->value] = takes ? s_copied.values[rule->value] : read->values[rule->value];
    }
    constraint_amounts_held(bits);
    s_constraint.changed[read->constraint] |= bits;
    s_constraint.keying[read->constraint] |= (s_skeleton_editor.auto_key != 0) ? bits : 0u;
    return bits != 0u;
}

unsigned int r2d_skeleton_constraint_pasted(const R2dSkeletonEditorCfg *args)
{
    (void)args;
    if (!s_copied.held)
    {
        return R2D_SKELETON_PASTE_NONE;
    }
    SkeletonEditor *const editor = &s_skeleton_editor;
    const int setup = editor->mode == R2D_SKELETON_EDITOR_SETUP;
    const unsigned int picked = editor->constraint_picked;
    const unsigned long long picks = skeleton_editor_constraint_picks();
    unsigned int takes = 0u;
    int written = 0;
    for (unsigned int at = 0u; at < REDDO2D_CONSTRAINTS; at += 1u)
    {
        if (((picks >> at) & 1ULL) == 0ULL)
        {
            continue;
        }
        // the read follows the picked constraint, and each selected one has its turn there
        editor->constraint_picked = at;
        constraint_followed();
        if (s_constraint.read.found && (s_constraint.read.kind == s_copied.kind))
        {
            written = setup ? constraint_pasted_setup(written) : (constraint_pasted_change() || written);
            takes += 1u;
        }
    }
    editor->constraint_picked = picked;
    skeleton_editor_toasted(
        &(R2dSkeletonToast){.action = "Paste", .things = {"Constraints", NULL}, .counts = {takes, 0u}});
    if (!setup && written)
    {
        // each change then takes its key in one step of undo
        editor->change_at = skeleton_editor_place();
        s_constraint.serial += 1ULL;
        written = (editor->auto_key != 0) && skeleton_editor_visible_key(VIEW_DRAG_NONE);
        skeleton_editor_frame_read();
    }
    return written ? R2D_SKELETON_PASTE_WRITTEN : R2D_SKELETON_PASTE_TAKEN;
}

int r2d_skeleton_constraint_globaled(const R2dSkeletonEditorCfg *args)
{
    constraint_followed();
    if ((args->at >= s_constraint.row_count) || (s_skeleton_editor.mode != R2D_SKELETON_EDITOR_SETUP) ||
        ((s_constraint.rows[args->at]->flags & R2D_CONSTRAINT_GLOBAL) == 0u))
    {
        return 0;
    }
    const unsigned int own = s_constraint.rows[args->at]->value - REDDO2D_PHYSICS_INERTIA;
    const int on = s_constraint.read.values[REDDO2D_PHYSICS_INERTIA_GLOBAL + own] != 0.0;
    return skeleton_editor_line_word_put(
        s_skeleton_editor.key, s_constraint.read.line,
        EMBED_CALL(r2d_skeleton_constraint_rule.global_word, R2dSkeletonConstraintRuleCfg, .at = own),
        on ? NULL : "true", VIEW_DRAG_NONE);
}

// The order of the constraints in the tree, as in Spine. The constraint at the top
// applies first. In setup mode a drag puts a constraint between two others, and Reset of the row Constraints gives an
// order that fits them (constraint_order.h). Both write the keys `order` as one step of undo

// the order of `ordered` put into the text of the view `key`. 1 where the text changed
static int ordered_put(const char *key, R2dSkeletonChangeOrder *ordered)
{
    if (s_skeleton_editor.mode != R2D_SKELETON_EDITOR_SETUP)
    {
        return 0;
    }
    skeleton_editor_text_used(key, r2d_skeleton_change.order, ordered, &ordered->run);
    if (skeleton_editor_run_put(key, &ordered->run) == 0u)
    {
        return 0;
    }
    skeleton_editor_tree_read();
    return 1;
}

int r2d_skeleton_constraint_ordered(const R2dSkeletonEditorCfg *args)
{
    const SkeletonEditor *const editor = &s_skeleton_editor;
    if ((args->at >= editor->rows) || (editor->tree[args->at].kind != REDDO2D_TREE_CONSTRAINT))
    {
        return 0;
    }
    unsigned int first = args->at;
    while ((first > 0u) && (editor->tree[first - 1u].kind == REDDO2D_TREE_CONSTRAINT))
    {
        first -= 1u;
    }
    const unsigned int gap = first + args->to;
    const int inside = (gap < editor->rows) && (editor->tree[gap].kind == REDDO2D_TREE_CONSTRAINT);
    R2dSkeletonChangeOrder ordered = {.moved = editor->tree_places[args->at],
                                      .before = inside ? editor->tree_places[gap] : REDDO2D_NONE};
    return (ordered.moved != ordered.before) && ordered_put(args->key, &ordered);
}

unsigned int r2d_skeleton_constraint_noted(const R2dSkeletonEditorCfg *args)
{
    const SkeletonEditor *const editor = &s_skeleton_editor;
    if ((args->at >= editor->rows) || (args->to >= editor->tree[args->at].note_count))
    {
        return editor->rows;
    }
    return tree_row_placed(REDDO2D_TREE_CONSTRAINT, editor->tree[args->at].notes[args->to] & ~R2D_SKELETON_NOTE_TARGET);
}

int r2d_skeleton_constraint_settled(const R2dSkeletonEditorCfg *args)
{
    R2dSkeletonChangeOrder ordered = {.moved = REDDO2D_NONE, .before = REDDO2D_NONE};
    return ordered_put(args->key, &ordered);
}

// Several constraints as the selection, as in Spine. The last one in shows its properties, and a paste of settings goes
// to each one of its kind.
//
// Each selected constraint keeps its name. An edit of the text can move the places of the constraints, and the names
// find them again

_Static_assert(REDDO2D_CONSTRAINTS <= 64u, "skeleton_editor.c: a word has a bit for each constraint");

// a bit for each selected constraint by its place, and the name of each one
typedef struct
{
    unsigned long long picks;
    char names[REDDO2D_CONSTRAINTS][REDDO2D_CHAIN_BYTES];
} ConstraintPicks;

static ConstraintPicks s_constraint_picks;

static unsigned long long skeleton_editor_constraint_picks(void)
{
    return s_constraint_picks.picks;
}

static void skeleton_editor_constraint_picks_alone(void)
{
    const SkeletonEditor *const editor = &s_skeleton_editor;
    const unsigned int place = editor->constraint_picked;
    s_constraint_picks.picks = 0ULL;
    if (place < REDDO2D_CONSTRAINTS)
    {
        s_constraint_picks.picks = 1ULL << place;
        EMBED_CALL(cellul.copy, CatenaFinitaCfg, .dst = s_constraint_picks.names[place], .src = editor->constraint_name,
                   .cap = REDDO2D_CHAIN_BYTES);
    }
}

static void skeleton_editor_constraint_picks_followed(const Reddo2dSkeleton *skeleton)
{
    // the names of the last read, while those of this one take their places
    static ConstraintPicks s_last;
    s_last = s_constraint_picks;
    s_constraint_picks.picks = 0ULL;
    for (unsigned int at = 0u; at < REDDO2D_CONSTRAINTS; at += 1u)
    {
        if (((s_last.picks >> at) & 1ULL) == 0ULL)
        {
            continue;
        }
        const unsigned int found =
            EMBED_CALL(reddo2d_skeleton.found, Reddo2dSkeletonCfg, .skeleton_read = skeleton, .name = s_last.names[at]);
        if ((found != REDDO2D_NONE) && (REDDO2D_SKELETON_KIND(found) == REDDO2D_SKELETON_CONSTRAINT))
        {
            const unsigned int place = REDDO2D_SKELETON_INDEX(found) % REDDO2D_CONSTRAINTS;
            s_constraint_picks.picks |= 1ULL << place;
            EMBED_CALL(cellul.copy, CatenaFinitaCfg, .dst = s_constraint_picks.names[place], .src = s_last.names[at],
                       .cap = REDDO2D_CHAIN_BYTES);
        }
    }
}

static void skeleton_editor_constraint_picks_states(void)
{
    SkeletonEditor *const editor = &s_skeleton_editor;
    const unsigned long long picks = s_constraint_picks.picks;
    // one constraint alone lights by the cursor, and one among rows of other kinds does not
    const int several =
        ((picks & (picks - 1ULL)) != 0ULL) || skeleton_editor_picks_held() || skeleton_editor_rows_taken();
    for (unsigned int row = 0u; several && (row < editor->rows); row += 1u)
    {
        const unsigned int place = editor->tree_places[row];
        const int own = (editor->tree[row].kind == REDDO2D_TREE_CONSTRAINT) && (place < REDDO2D_CONSTRAINTS) &&
                        (((picks >> (place % 64u)) & 1ULL) != 0ULL);
        editor->tree[row].selected = own ? 1u : editor->tree[row].selected;
    }
}

// The edits of the keys in the plot of the Graph, as Spine does them. The Graph and the
// Dopesheet share one selection of the lines of keys. A press on a key selects it and shows its frame. A drag in empty
// room draws a box, and the box selects each key of a curve on show that it holds.
//
// A drag of a selected key takes the body of the active animation once, at its press (skeleton_editor.c). Each
// curve on show of each selected key goes into the drag, with its key as the take holds it. Each move starts again from
// the take. Each curve takes its value at the press plus the rise of the pointer, and the keys move by the frames of
// the pointer. One undo takes back the whole drag.
//
// A drag of a handle of a bezier holds its one curve. The handle follows the pointer inside its step, and the key takes
// a bezier of its own (dopesheet_curve.c). A key outside the selection becomes the selection at the press. The other
// handle of the same key turns with it, unless the key is separate. Alt at the press makes the key separate, and Alt
// down again in the drag turns that. Shift changes the length of the handle alone, and Ctrl with Shift changes the
// length of both handles (skeleton_editor.c).
//
// A drag of an edge of the box of the selected keys scales them in time from the other edge.
//
// The cursor of the text names the record of the Graph. Thus each write puts the cursor back on the key that it was on,
// or at its place against the body

static R2dSkeletonCurveDrag s_curve_drag;

unsigned long long r2d_skeleton_graph_keyed(const R2dSkeletonEditorCfg *args)
{
    SkeletonEditor *const editor = &s_skeleton_editor;
    if (args->at >= editor->graph_key_count)
    {
        return 0ULL;
    }
    editor->graph_anchor = EMBED_CALL(r2d_skeleton_plot.row, R2dSkeletonPlotCfg, .rows = editor->graph,
                                      .rows_count = editor->graph_rows, .keys = editor->graph_keys, .at = args->at);
    const unsigned int line = editor->graph_keys[args->at].line;
    const float frame = editor->graph_keys[args->at].frame;
    skeleton_editor_line_chosen(line, args->adds);
    // the frame of the curve is the time of its key at the fps of the text
    const unsigned int place = EMBED_CALL(reddo2d_dopesheet_rate.placed, Reddo2dDopesheetCfg,
                                          .seconds = (double)frame / s_playback.own, .fps = s_playback.own);
    (void)r2d_skeleton_sheet_framed(
        &(R2dSkeletonEditorCfg){.at = place / REDDO2D_DOPESHEET_PARTS, .part = place % REDDO2D_DOPESHEET_PARTS});
    return line;
}

// The drag begun at the frame `x` and the value `y` of `args`, over the take at the press. The cursor of the text and
// its place against the body go into the drag
static void curve_drag_begun(const R2dSkeletonTake *take, const R2dSkeletonEditorCfg *args)
{
    R2dSkeletonCurveDrag *const drag = &s_curve_drag;
    drag->length = take->length;
    drag->pressed[0] = args->x;
    drag->pressed[1] = args->y;
    drag->shift = 0.0;
    drag->rise = 0.0f;
    drag->written = 0;
    Position cursor = {0ULL, 0ULL};
    drag->placed = EMBED_CALL(view_cursor_table.cursor, ViewCursorCfg, .key = s_skeleton_editor.key, .cursor = &cursor);
    const unsigned long long end = (unsigned long long)take->body.line - 1ULL + take->lines;
    // a line of a text that reads as a skeleton is far inside an unsigned int
    drag->cursor_entry = EMBED_CALL(r2d_skeleton_take.found, R2dSkeletonTakeCfg, .take_read = take,
                                    .line = (unsigned int)(cursor.line + 1ULL));
    drag->after = cursor.line >= end;
    drag->cursor_line = drag->after ? (cursor.line - end) : cursor.line;
    drag->cursor_column = cursor.col;
}

int r2d_skeleton_graph_grabbed(const R2dSkeletonEditorCfg *args)
{
    const SkeletonEditor *const editor = &s_skeleton_editor;
    R2dSkeletonCurveDrag *const drag = &s_curve_drag;
    drag->held = 0;
    drag->handle = REDDO2D_NONE;
    drag->edge = REDDO2D_NONE;
    if (!skeleton_editor_keys_taken())
    {
        return 0;
    }
    const R2dSkeletonTake *const take = skeleton_editor_keys_take();
    drag->count = EMBED_CALL(r2d_skeleton_curve_drag.kept, R2dSkeletonCurveDragCfg, .rows = editor->graph,
                             .rows_count = editor->graph_rows, .keys = editor->graph_keys, .take_read = take,
                             .curves_out = drag->curves);
    curve_drag_begun(take, args);
    skeleton_editor_drag_kept();
    drag->carries = 0;
    drag->offsets = 0;
    // the key of the press anchors the snaps of the drag
    const unsigned int row =
        (args->at < editor->graph_key_count)
            ? EMBED_CALL(r2d_skeleton_plot.row, R2dSkeletonPlotCfg, .rows = editor->graph,
                         .rows_count = editor->graph_rows, .keys = editor->graph_keys, .at = args->at)
            : REDDO2D_NONE;
    const unsigned int entry = (row != REDDO2D_NONE)
                                   ? EMBED_CALL(r2d_skeleton_take.found, R2dSkeletonTakeCfg, .take_read = take,
                                                .line = editor->graph_keys[args->at].line)
                                   : REDDO2D_NONE;
    const unsigned int value = (row != REDDO2D_NONE) ? editor->graph[row].value : REDDO2D_NONE;
    drag->anchor = REDDO2D_NONE;
    drag->anchor_row = row;
    drag->anchor_value = (row != REDDO2D_NONE) ? editor->graph_keys[args->at].value : 0.0f;
    for (unsigned int at = 0u; (entry != REDDO2D_NONE) && (at < drag->count); at += 1u)
    {
        const int pressed = (drag->curves[at].entry == entry) && (drag->curves[at].value == value);
        drag->anchor = pressed ? at : drag->anchor;
    }
    drag->held = drag->count != 0u;
    return drag->held;
}

int r2d_skeleton_graph_handled(const R2dSkeletonEditorCfg *args)
{
    SkeletonEditor *const editor = &s_skeleton_editor;
    R2dSkeletonCurveDrag *const drag = &s_curve_drag;
    drag->held = 0;
    drag->handle = REDDO2D_NONE;
    drag->edge = REDDO2D_NONE;
    const unsigned int row =
        (args->at < editor->graph_key_count)
            ? EMBED_CALL(r2d_skeleton_plot.row, R2dSkeletonPlotCfg, .rows = editor->graph,
                         .rows_count = editor->graph_rows, .keys = editor->graph_keys, .at = args->at)
            : REDDO2D_NONE;
    if ((row == REDDO2D_NONE) || (args->handle > 1u) || (editor->graph_keys[args->at].handled == 0u))
    {
        return 0;
    }
    const R2dSkeletonGraphKey key = editor->graph_keys[args->at];
    const unsigned int value = editor->graph[row].value;
    editor->graph_anchor = row;
    skeleton_editor_line_chosen(key.line, 0);
    const unsigned int entry = skeleton_editor_keys_taken()
                                   ? EMBED_CALL(r2d_skeleton_take.found, R2dSkeletonTakeCfg,
                                                .take_read = skeleton_editor_keys_take(), .line = key.line)
                                   : REDDO2D_NONE;
    if (entry == REDDO2D_NONE)
    {
        return 0;
    }
    const R2dSkeletonTake *const take = skeleton_editor_keys_take();
    (void)EMBED_CALL(r2d_skeleton_take.value_kept, R2dSkeletonTakeCfg, .take_read = take, .line = key.line,
                     .value = value, .value_out = &drag->curves[0]);
    drag->count = 1u;
    drag->kept = take->entries[entry];
    // the other handle of the key is in the key before for the handle 0, and in the next key for the handle 1
    const R2dSkeletonGraphRow *const curve = &editor->graph[row];
    const unsigned int place = args->at - curve->first_key;
    const int beside = (args->handle == 0u) ? (place > 0u) : (place + 1u < curve->keys);
    const unsigned int other = (args->handle == 0u) ? (args->at - 1u) : (args->at + 1u);
    drag->partner = beside ? EMBED_CALL(r2d_skeleton_take.found, R2dSkeletonTakeCfg, .take_read = take,
                                        .line = editor->graph_keys[other].line)
                           : REDDO2D_NONE;
    drag->partner_kept = (drag->partner != REDDO2D_NONE) ? take->entries[drag->partner] : drag->kept;
    // Alt at the press separates the two handles of the key of the handle, as in Spine
    const Reddo2dDopesheetEntry *const pivot =
        (args->handle == 0u) ? &drag->kept : ((drag->partner != REDDO2D_NONE) ? &drag->partner_kept : NULL);
    drag->separated = (args->separates != 0) || ((pivot != NULL) && (pivot->separate != 0u));
    drag->separating = args->separates != 0;
    // the handle out of a key leaves the key, and the handle into the next key leaves that key
    const R2dSkeletonGraphKey *const owner =
        (beside || (args->handle == 0u)) ? &editor->graph_keys[args->at + args->handle] : &editor->graph_keys[args->at];
    drag->key[0] = owner->frame;
    drag->key[1] = owner->value;
    drag->origin[0] = key.handles[2u * args->handle];
    drag->origin[1] = key.handles[(2u * args->handle) + 1u];
    curve_drag_begun(take, args);
    drag->handle = args->handle;
    drag->held = 1;
    return 1;
}

int r2d_skeleton_graph_edged(const R2dSkeletonEditorCfg *args)
{
    const SkeletonEditor *const editor = &s_skeleton_editor;
    R2dSkeletonCurveDrag *const drag = &s_curve_drag;
    drag->held = 0;
    drag->handle = REDDO2D_NONE;
    drag->edge = REDDO2D_NONE;
    // the box of the selected keys of the curves on show, from its first frame to its last
    float ends[2] = {0.0f, 0.0f};
    const int boxed = EMBED_CALL(r2d_skeleton_plot.ends, R2dSkeletonPlotCfg, .rows = editor->graph,
                                 .rows_count = editor->graph_rows, .keys = editor->graph_keys, .box_out = ends);
    if ((args->at > 1u) || !boxed || !skeleton_editor_keys_taken())
    {
        return 0;
    }
    curve_drag_begun(skeleton_editor_keys_take(), args);
    drag->shift = 1.0;
    drag->ends[0] = ends[0];
    drag->ends[1] = ends[1];
    drag->edge = args->at;
    drag->held = 1;
    return 1;
}

// The selected keys scaled by the edge of the drag at the frame `x`, by whole frames unless `free`. The other edge
// stays, and `shift` of the drag keeps the factor of the last write. 1 where the text changed
static int curve_edge_moved(const R2dSkeletonTake *take, float x, int free)
{
    R2dSkeletonCurveDrag *const drag = &s_curve_drag;
    const double moving = (double)drag->ends[drag->edge];
    const double pivot = (double)drag->ends[drag->edge ^ 1u];
    // a drag across the plot is far inside the places of a double
    const double factor =
        EMBED_CALL(r2d_skeleton_take.factor, R2dSkeletonTakeCfg, .frames = (double)(x - drag->pressed[0]), .free = free,
                   .moving = moving, .pivot = pivot);
    if (factor == drag->shift)
    {
        return 0;
    }
    const int written =
        skeleton_editor_keys_scaled(pivot / take->fps, factor, drag->written ? VIEW_DRAG_MOVED : VIEW_DRAG_BEGUN);
    drag->shift = written ? factor : drag->shift;
    drag->written = drag->written || written;
    return written;
}

static void skeleton_editor_curve_cursor_kept(void)
{
    const R2dSkeletonCurveDrag *const drag = &s_curve_drag;
    if (!drag->held || !drag->placed)
    {
        return;
    }
    const R2dSkeletonTake *const take = skeleton_editor_keys_take();
    const unsigned long long first = (unsigned long long)take->body.line - 1ULL;
    const int on_key = (drag->cursor_entry != REDDO2D_NONE) && (take->entries[drag->cursor_entry].line != REDDO2D_NONE);
    const unsigned long long row = on_key        ? (first + take->entries[drag->cursor_entry].line)
                                   : drag->after ? (first + take->lines + drag->cursor_line)
                                                 : drag->cursor_line;
    const ViewInput placed = {.type = VIEW_POSITION, .row = row, .column = drag->cursor_column};
    char why[ERR_MSG_MAX_LEN];
    VerbaLinea err_msg = mmgr_line_over(why, sizeof(why));
    (void)EMBED_CALL(view_input_table.input, ViewInputCfg, .key = s_skeleton_editor.key, .input = &placed,
                     .err_msg = &err_msg);
}

int r2d_skeleton_graph_moved(const R2dSkeletonEditorCfg *args)
{
    R2dSkeletonCurveDrag *const drag = &s_curve_drag;
    if (s_skeleton_editor.plot_boxing)
    {
        skeleton_editor_plot_swept(args->x, args->y);
        return 0;
    }
    if (!drag->held)
    {
        return 0;
    }
    R2dSkeletonTake *const take = skeleton_editor_keys_take();
    if (drag->edge != REDDO2D_NONE)
    {
        return curve_edge_moved(take, args->x, args->free);
    }
    // Ctrl and Alt in a move of keys are Offset of Spine, which moves keys before 0 to the end of the loop
    const int handles = drag->handle != REDDO2D_NONE;
    const int offsets = !handles && (args->offsets != 0);
    // A handle follows the pointer, and keys move by whole frames unless free. A drag across the plot is far inside the
    // places of a double
    const double reached = EMBED_CALL(r2d_skeleton_take.shift, R2dSkeletonTakeCfg, .take_read = take,
                                      .frames = (double)(args->x - drag->pressed[0]),
                                      .free = handles || (args->free != 0), .wraps = handles || offsets);
    // the axes buttons hold a drag of keys to its time or to its value
    const unsigned int axes = R2D_SKELETON_GRAPH_AXES & ~s_skeleton_editor.graph_axes_off;
    const int across = handles || ((axes & R2D_SKELETON_GRAPH_LEFT_RIGHT) != 0u);
    const int up = handles || ((axes & R2D_SKELETON_GRAPH_UP_DOWN) != 0u);
    // Shift holds a handle to its line through its key, and Ctrl with Shift scales the other handle too
    float pointer[2] = {args->x, args->y};
    const double factor = (handles && (args->lengths != 0u))
                              ? EMBED_CALL(r2d_skeleton_curve_drag.length, R2dSkeletonCurveDragCfg, .drag = drag,
                                           .plot = s_skeleton_editor.plot, .pointer = pointer)
                              : 0.0;
    // Alt down again in the drag turns the separate state of the key
    const int turned = handles && (args->separates != 0) && !drag->separating;
    drag->separated = turned ? !drag->separated : drag->separated;
    drag->separating = args->separates != 0;
    const double held = (double)(pointer[0] - drag->pressed[0]) / take->fps;
    const double shift = handles ? held : (across ? reached : 0.0);
    const float pulled = up ? (pointer[1] - drag->pressed[1]) : 0.0f;
    const float rise = handles ? pulled
                               : skeleton_editor_rise_snapped(args, pulled, drag->anchor_row, drag->anchor_value,
                                                              drag->anchor != REDDO2D_NONE);
    // Alt in a move of keys carries the keys after them in time, as Shift of Spine does
    const int carries = !handles && (args->carries != 0);
    if ((shift == drag->shift) && (rise == drag->rise) && !turned && (carries == drag->carries) &&
        (offsets == drag->offsets))
    {
        return 0;
    }
    skeleton_editor_offset_restored();
    EMBED_CALL(r2d_skeleton_take.carried, R2dSkeletonTakeCfg, .take = take, .carries = carries);
    const R2dSkeletonCurveDragCfg turn = {
        .take = take, .drag = drag, .shift = shift, .rise = rise, .factor = (args->lengths > 1u) ? factor : 0.0};
    const int put = (handles ? r2d_skeleton_curve_drag.handled(&turn) : r2d_skeleton_curve_drag.risen(&turn)) &&
                    (!offsets || skeleton_editor_offset_wrapped(shift));
    const int written = put && skeleton_editor_keys_written(REDDO2D_DOPESHEET_MOVED, (handles || offsets) ? 0.0 : shift,
                                                            drag->written ? VIEW_DRAG_MOVED : VIEW_DRAG_BEGUN);
    drag->shift = written ? shift : drag->shift;
    drag->rise = written ? rise : drag->rise;
    drag->carries = written ? carries : drag->carries;
    drag->offsets = written ? offsets : drag->offsets;
    drag->written = drag->written || written;
    return written;
}

static int skeleton_editor_curve_held(void)
{
    return s_curve_drag.held;
}

static void skeleton_editor_curve_released(void)
{
    s_curve_drag.held = 0;
    s_curve_drag.written = 0;
    s_curve_drag.edge = REDDO2D_NONE;
    s_skeleton_editor.plot_boxing = 0;
    s_skeleton_editor.plot_snapped = 0;
}

// The deforms of animate mode, as Spine keys a move of vertices. A drag of the vertices of a
// mesh, a path, a `boundingbox` or a clip gives its attachment a change that no key holds. Images of Compensation gives
// one to each attachment with vertices of a bone. The editor holds the new numbers of each such attachment. The pose
// takes them in place of those of the text, and thus the image and the outline show them.
//
// Auto Key keys a change at each move of the drag, and K keys it with the changes of the bones. A key writes the deform
// of the attachment at the frame on show (dopesheet.h). A linked mesh with Timelines keys its parent. A change of the
// frame on show or of the mode loses the change, as it loses a change of a bone.
//
// The row of each such attachment in the tree has a key button in animate mode, as in Spine. The button shows red where
// a deform key of the attachment stands at the frame on show. It shows orange where the editor keeps a change of it,
// and green else.
//
// The vertices of the selection that stand off their setup pose at the frame on show have a mark. The viewport draws
// them in pink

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

static SkeletonDeform s_deform;
// the vertices of an attachment that its key button keys, kept here until the take gives all of them
static Reddo2dEditVertices s_deform_taken;

// Room in each half of the cell for `count` numbers. 1, or 0 where the pool gives no larger cell. The cell is on the
// persistent tier, as a change lives from its drag to its key, over many frames
static int deform_room_taken(unsigned int count)
{
    if (count <= s_deform.room)
    {
        return 1;
    }
    float *const cell = g_platform_guard->persistent_buf_alloc(2u * (size_t)count * sizeof(float), g_skeleton_owner);
    if (cell == NULL)
    {
        return 0;
    }
    if (s_deform.cell != NULL)
    {
        g_platform_guard->buf_release(s_deform.cell, g_skeleton_owner);
    }
    // a larger count comes with another text, and the changes of the old one go
    skeleton_editor_deform_cleared();
    s_deform.cell = cell;
    s_deform.room = count;
    return 1;
}

static void skeleton_editor_deform_posed(Reddo2dPose *pose)
{
    EMBED_CALL(r2d_skeleton_deform.given, R2dSkeletonDeformCfg, .pose = pose, .bits_read = s_deform.changed,
               .numbers = s_deform.cell, .room = s_deform.room);
}

static void skeleton_editor_deform_pressed(void)
{
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = s_deform.pressed, .src = s_deform.changed,
               .bytes = sizeof(s_deform.pressed));
    if (skeleton_editor_deform_held())
    {
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = s_deform.cell + s_deform.room, .src = s_deform.cell,
                   .bytes = (size_t)s_deform.room * sizeof(float));
    }
}

static void skeleton_editor_deform_press_posed(Reddo2dPose *pose)
{
    // a cell that a move took after the press holds no press, and then each bit is 0
    EMBED_CALL(r2d_skeleton_deform.given, R2dSkeletonDeformCfg, .pose = pose, .bits_read = s_deform.pressed,
               .numbers = (s_deform.cell != NULL) ? (s_deform.cell + s_deform.room) : NULL, .room = s_deform.room,
               .alone = 1);
}

static void skeleton_editor_deform_moved(const Reddo2dSkeleton *skeleton, const Reddo2dPose *pose,
                                         const Reddo2dEditVertices *made)
{
    SkeletonEditor *const editor = &s_skeleton_editor;
    const unsigned int shown = pose->slots[made->slot].attachment;
    const unsigned int target =
        (shown < skeleton->count.attachments)
            ? EMBED_CALL(r2d_skeleton_deform.keyer, R2dSkeletonDeformCfg, .skeleton = skeleton, .at = shown)
            : REDDO2D_NONE;
    if ((target >= REDDO2D_ATTACHMENTS) ||
        (EMBED_CALL(r2d_skeleton_deform.numbers, R2dSkeletonDeformCfg, .skeleton = skeleton, .at = target) !=
         made->numbers) ||
        !deform_room_taken(EMBED_CALL(r2d_skeleton_deform.first, R2dSkeletonDeformCfg, .skeleton = skeleton,
                                      .at = skeleton->count.attachments)))
    {
        return;
    }
    EMBED_CALL(memor.cpy, MemoriaCfg,
               .dst = s_deform.cell +
                      EMBED_CALL(r2d_skeleton_deform.first, R2dSkeletonDeformCfg, .skeleton = skeleton, .at = target),
               .src = made->number, .bytes = (size_t)made->numbers * sizeof(float));
    s_deform.changed[target / 64u] |= 1ULL << (target % 64u);
    // a change of another frame went with that frame
    editor->change_at = skeleton_editor_place();
    editor->change_serial += 1ULL;
}

static int skeleton_editor_deform_held(void)
{
    return EMBED_CALL(r2d_skeleton_bits.any, R2dSkeletonBitsCfg, .bits_read = s_deform.changed,
                      .words = R2D_SKELETON_DEFORM_WORDS);
}

static void skeleton_editor_deform_cleared(void)
{
    EMBED_CALL(memor.set, MemoriaCfg, .dst = s_deform.changed, .val = 0, .bytes = sizeof(s_deform.changed));
    EMBED_CALL(memor.set, MemoriaCfg, .dst = s_deform.keying, .val = 0, .bytes = sizeof(s_deform.keying));
    EMBED_CALL(memor.set, MemoriaCfg, .dst = s_deform.pressed, .val = 0, .bytes = sizeof(s_deform.pressed));
}

static void skeleton_editor_deform_keying(void)
{
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = s_deform.keying, .src = s_deform.changed,
               .bytes = sizeof(s_deform.keying));
}

static void skeleton_editor_deform_keyed(int written)
{
    EMBED_CALL(r2d_skeleton_bits.keyed, R2dSkeletonBitsCfg, .bits = s_deform.changed, .keying = s_deform.keying,
               .words = R2D_SKELETON_DEFORM_WORDS, .written = written);
}

static int skeleton_editor_deform_put(const R2dSkeletonKeyPutCfg *put)
{
    R2dSkeletonKeyPutCfg own = *put;
    own.bits_read = s_deform.keying;
    own.deforms = s_deform.cell;
    return r2d_skeleton_key_put.deforms(&own);
}

static void skeleton_editor_deform_states(void)
{
    SkeletonEditor *const editor = &s_skeleton_editor;
    const int animate = (editor->mode == R2D_SKELETON_EDITOR_ANIMATE) && (editor->span.frames != 0u);
    for (unsigned int row = 0u; row < editor->rows; row += 1u)
    {
        const unsigned int shape = editor->tree_shapes[row];
        const int keyed = skeleton_editor_mark_held(R2D_SKELETON_DEFORM_MARK(shape, skeleton_editor_place()));
        const unsigned int held = keyed ? R2D_SKELETON_EDITOR_KEY_KEYED : R2D_SKELETON_EDITOR_KEY_NONE;
        const unsigned int state = EMBED_CALL(r2d_skeleton_bits.held, R2dSkeletonBitsCfg, .bits_read = s_deform.changed,
                                              .words = R2D_SKELETON_DEFORM_WORDS, .at = shape)
                                       ? R2D_SKELETON_EDITOR_KEY_CHANGED
                                       : held;
        editor->tree[row].key_state = (animate && (shape != REDDO2D_NONE)) ? state : R2D_SKELETON_EDITOR_KEY_OFF;
    }
}

// The vertices of the attachment `at` of the read at the frame on show become its deform, where its `slot` shows it
// there. The answer of the read is 1 where the editor keeps them
static void deform_taken(const Reddo2dSkeleton *skeleton, void *context)
{
    R2dSkeletonVertexRead *const read = (R2dSkeletonVertexRead *)context;
    if (read->at >= skeleton->count.attachments)
    {
        return;
    }
    Reddo2dPose *const pose = skeleton_editor_pose_made(skeleton);
    if (pose == NULL)
    {
        return;
    }
    const unsigned int slot = skeleton->attachments[read->at].slot;
    const unsigned int shown = (slot < skeleton->count.slots) ? pose->slots[slot].attachment : REDDO2D_NONE;
    if ((shown < skeleton->count.attachments) &&
        (EMBED_CALL(r2d_skeleton_deform.keyer, R2dSkeletonDeformCfg, .skeleton = skeleton, .at = shown) == read->at) &&
        EMBED_CALL(reddo2d_edit.vertices_taken, Reddo2dEditCfg, .pose_read = pose, .slot = slot,
                   .vertices_out = &s_deform_taken))
    {
        skeleton_editor_deform_moved(skeleton, pose, &s_deform_taken);
        read->answer = EMBED_CALL(r2d_skeleton_bits.held, R2dSkeletonBitsCfg, .bits_read = s_deform.changed,
                                  .words = R2D_SKELETON_DEFORM_WORDS, .at = read->at)
                           ? 1u
                           : 0u;
    }
    g_platform_guard->buf_release(pose, g_skeleton_owner);
}

int r2d_skeleton_key_deformed(const R2dSkeletonEditorCfg *args)
{
    const SkeletonEditor *const editor = &s_skeleton_editor;
    const unsigned int shape = (args->at < editor->rows) ? editor->tree_shapes[args->at] : REDDO2D_NONE;
    if ((shape >= REDDO2D_ATTACHMENTS) || (editor->mode != R2D_SKELETON_EDITOR_ANIMATE))
    {
        return 0;
    }
    const int held = EMBED_CALL(r2d_skeleton_bits.held, R2dSkeletonBitsCfg, .bits_read = s_deform.changed,
                                .words = R2D_SKELETON_DEFORM_WORDS, .at = shape);
    if (!held)
    {
        R2dSkeletonVertexRead read = {.use = deform_taken, .at = shape};
        skeleton_editor_vertices_each(args->key, &read);
        if (read.answer == 0u)
        {
            return 0;
        }
    }
    const unsigned long long bit = 1ULL << (shape % 64u);
    s_deform.keying[shape / 64u] |= bit;
    const int written = skeleton_editor_visible_key(VIEW_DRAG_NONE);
    // the vertices as the frame shows them are no change
    s_deform.changed[shape / 64u] &= ~(held ? 0ULL : bit);
    return written;
}

static void skeleton_editor_deform_marked(const Reddo2dSkeleton *skeleton, const Reddo2dEditVertices *set)
{
    const int animate = s_skeleton_editor.mode == R2D_SKELETON_EDITOR_ANIMATE;
    s_deform.marked = animate ? (set->slot + 1u) : 0u;
    if (animate)
    {
        EMBED_CALL(reddo2d_edit_vertices.deformed, Reddo2dEditCfg, .skeleton_read = skeleton, .vertices_read = set,
                   .picks_out = s_deform.marks);
    }
}

static const unsigned long long *skeleton_editor_deform_marks(void)
{
    const SkeletonEditor *const editor = &s_skeleton_editor;
    const int shows = (editor->mode == R2D_SKELETON_EDITOR_ANIMATE) && !editor->playing && (editor->shape != 0u) &&
                      (s_deform.marked == editor->shape);
    return shows ? s_deform.marks : NULL;
}

// The drag of a bone in the viewport of the skeleton editor. A press on a bone reads the text
// of the view once. It poses the setup as the bake does, and begins a drag of the bone (edit.h). In animate mode the
// pose is that of the frame on show, with its changes. The read takes its tables and its pose each in a temporary
// cell, and gives both back.
//
// Each move gives the bone its new values. In setup mode the statement of the bone takes them. The statement is a line
// of the text, and the view takes the new line as one replace. In animate mode the values are a change of the bone
// that no key holds (skeleton_editor.c). While Adjust is on, they change the selected keys of the bone in place
// of that (skeleton_editor.c)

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

static SkeletonDrag s_skeleton_drag;
// the change of the last move, for each bone of the drag
static R2dSkeletonBonesSet s_skeleton_drag_set;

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

// The pose of `skeleton` that the editor shows, in a temporary cell. The drag of the bone whose statement is at the
// line of the read then begins from that pose, and the pose goes back
static void drag_skeleton_posed(const Reddo2dSkeleton *skeleton, void *context)
{
    SkeletonDragRead *const read = (SkeletonDragRead *)context;
    const SkeletonEditor *const editor = &s_skeleton_editor;
    // the lines of a skeleton count from 1
    const unsigned int bone = EMBED_CALL(reddo2d_skeleton_line.found, Reddo2dSkeletonLineCfg, .skeleton_read = skeleton,
                                         .kind = REDDO2D_SKELETON_BONE, .line = read->line + 1ULL);
    // an attachment takes the drag here only with others of the selection
    const int shaped = (bone == REDDO2D_NONE) && (editor->shape != 0u) && skeleton_editor_picks_several() &&
                       (editor->tool < REDDO2D_TOOL_SHEAR);
    Reddo2dPose *const pose = ((bone != REDDO2D_NONE) || shaped)
                                  ? g_platform_guard->temporary_buf_alloc(sizeof(Reddo2dPose), g_skeleton_owner)
                                  : NULL;
    if (pose == NULL)
    {
        return;
    }
    skeleton_editor_posed(skeleton, pose);
    SkeletonEditorPress press = {.skeleton = skeleton,
                                 .pose = pose,
                                 .bone = bone,
                                 .attachment = REDDO2D_NONE,
                                 // a line of a text under REDDO2D_FILE_BYTES fits an unsigned int
                                 .line = (unsigned int)read->line + 1u,
                                 .tool = editor->tool,
                                 .axes = editor->axes,
                                 .x = read->x,
                                 .y = read->y};
    if (shaped)
    {
        press.attachment = skeleton_editor_item_begun(&press, editor->shape - 1u, &s_skeleton_drag.drag);
        read->begun = press.attachment != REDDO2D_NONE;
        skeleton_editor_bones_begun(&press);
        g_platform_guard->buf_release(pose, g_skeleton_owner);
        return;
    }
    // the Pose tool translates the bone from a press at its origin, and else turns its chain
    const Reddo2dPoseBone *const posed = &pose->bones[bone];
    const float across = read->x - posed->world_x;
    const float down = read->y - posed->world_y;
    const int posing = editor->tool == R2D_SKELETON_TOOL_POSE;
    const int origin = ((across * across) + (down * down)) <= (read->grip * read->grip);
    read->chained = posing && !origin;
    if (read->chained)
    {
        skeleton_editor_chain_begun(skeleton, pose, bone);
    }
    // the Pose tool translates the dragged bone alone
    press.alone = posing;
    press.tool = posing ? REDDO2D_TOOL_TRANSLATE : editor->tool;
    EMBED_CALL(reddo2d_edit.begun, Reddo2dEditCfg, .pose_read = pose, .bone = bone, .tool = press.tool,
               .axes = editor->axes, .x = read->x, .y = read->y, .drag = &s_skeleton_drag.drag);
    skeleton_editor_bones_begun(&press);
    read->begun = 1;
    g_platform_guard->buf_release(pose, g_skeleton_owner);
}

int r2d_skeleton_editor_grabbed(const R2dSkeletonEditorCfg *args)
{
    SkeletonDragRead read = {args->x, args->y, args->grip, args->line, 0, 0};
    skeleton_editor_handle_placed(&read.x, &read.y);
    s_skeleton_drag.held = 0;
    skeleton_editor_text_used(args->key, drag_skeleton_posed, &read, NULL);
    s_skeleton_drag.held = read.begun;
    s_skeleton_drag.chained = read.chained;
    s_skeleton_drag.written = 0;
    s_skeleton_drag.x = read.x;
    s_skeleton_drag.y = read.y;
    return read.begun;
}

// the move of the pointer to the place of `args` given to what the press holds, 1 where the view changed
static int drag_moved(const R2dSkeletonEditorCfg *args);

int r2d_skeleton_editor_dragged(const R2dSkeletonEditorCfg *args)
{
    // a handle under a press keeps the pointer on its line
    R2dSkeletonEditorCfg placed = *args;
    skeleton_editor_handle_placed(&placed.x, &placed.y);
    return drag_moved(&placed);
}

static int drag_moved(const R2dSkeletonEditorCfg *args)
{
    if (skeleton_editor_bone_held())
    {
        return skeleton_editor_bone_dragged(args);
    }
    if (skeleton_editor_position_held())
    {
        return skeleton_editor_position_dragged(args);
    }
    if (skeleton_editor_mesh_held())
    {
        return skeleton_editor_mesh_dragged(args->x, args->y, args->grip, args->keep);
    }
    if (skeleton_editor_paths_new_held())
    {
        return skeleton_editor_paths_new_dragged(args->key, args->x, args->y);
    }
    if (skeleton_editor_origin_held())
    {
        skeleton_editor_origin_dragged(args->x, args->y, args->grip);
        return 0;
    }
    if (skeleton_editor_region_held())
    {
        return skeleton_editor_region_dragged(args);
    }
    if (skeleton_editor_vertices_held())
    {
        return skeleton_editor_vertices_dragged(args->key, args->x, args->y, args->keep);
    }
    // a move that stays at the press writes nothing until the drag writes once
    const int still = !s_skeleton_drag.written && (args->x == s_skeleton_drag.x) && (args->y == s_skeleton_drag.y);
    if (!s_skeleton_drag.held || still)
    {
        return 0;
    }
    Reddo2dPoseValues values;
    const unsigned int changed =
        EMBED_CALL(reddo2d_edit.moved, Reddo2dEditCfg, .drag = &s_skeleton_drag.drag, .x = args->x, .y = args->y,
                   .grip = args->grip, .keep = args->keep, .values_out = &values);
    const unsigned int drag = s_skeleton_drag.written ? VIEW_DRAG_MOVED : VIEW_DRAG_BEGUN;
    R2dSkeletonBonesSet *const set = &s_skeleton_drag_set;
    const int chained = s_skeleton_drag.chained;
    if (chained)
    {
        skeleton_editor_chain_dragged(args->x, args->y, set);
    }
    else
    {
        skeleton_editor_bones_moved(set, &(SkeletonEditorMove){.drag = &s_skeleton_drag.drag,
                                                               .values = &values,
                                                               .changed = changed,
                                                               .grip = args->grip,
                                                               .keep = args->keep});
    }
    const int animate = s_skeleton_editor.mode == R2D_SKELETON_EDITOR_ANIMATE;
    const int adjusted = animate && !chained && skeleton_editor_adjusted(set, drag);
    // the turns of a chain reach the pointer with each bone under the one before it, and take no Compensation
    int (*const change)(const char *, const R2dSkeletonBonesSet *, unsigned int) =
        chained ? skeleton_editor_bones_written : skeleton_editor_bones_changed;
    const int taken = adjusted || change(args->key, set, drag);
    s_skeleton_drag.written = s_skeleton_drag.written || taken;
    // the bones on show follow each move of animate mode, also where no key takes it
    return animate || taken;
}

static int skeleton_editor_line_written(const char *key, unsigned long long line, const Reddo2dPoseValues *values,
                                        unsigned int changed, unsigned int drag)
{
    R2dSkeletonChangeLine write = {.values = values, .changed = changed, .line = line};
    (void)EMBED_CALL(document_key.text_each, DocumentKeyCfg, .key = key, .each = r2d_skeleton_change.stated,
                     .context = &write);
    if (!write.differs)
    {
        return 0;
    }
    const ViewInput replaced = {.type = VIEW_REPLACE,
                                .text = write.put,
                                .length = write.length,
                                .from = {line, 0ULL},
                                .to = {line, write.units},
                                .drag = drag};
    char why[ERR_MSG_MAX_LEN];
    VerbaLinea err_msg = mmgr_line_over(why, sizeof(why));
    return EMBED_CALL(view_input_table.input, ViewInputCfg, .key = key, .input = &replaced, .err_msg = &err_msg) != 0;
}

void r2d_skeleton_editor_released(const R2dSkeletonEditorCfg *args)
{
    skeleton_editor_bone_color_released();
    skeleton_editor_tint_released();
    skeleton_editor_split_released();
    s_skeleton_drag.held = 0;
    s_skeleton_drag.chained = 0;
    s_skeleton_drag.written = 0;
    skeleton_editor_values_released();
    skeleton_editor_compensate_released();
    skeleton_editor_bone_released();
    skeleton_editor_position_released();
    skeleton_editor_picks_released();
    skeleton_editor_vertices_released();
    skeleton_editor_region_released();
    skeleton_editor_origin_released();
    skeleton_editor_handle_released();
    skeleton_editor_paths_new_released();
    skeleton_editor_mesh_released();
    s_skeleton_editor.plot_hold = 0;
    s_skeleton_editor.sheet_hold = 0;
    skeleton_editor_timeline_released();
    EMBED_CALL(r2d_skeleton_audio.released, R2dSkeletonAudioCfg, .event = 0u);
    s_panes.held = 0u;
    s_skins.held = 0u;
    skeleton_editor_soft_released();
    skeleton_editor_ghosts_released();
    skeleton_editor_preview_released();
    skeleton_editor_weights_released();
    skeleton_editor_keys_released(args->now_ms);
    skeleton_editor_curve_released();
    skeleton_editor_favor_released();
    EMBED_CALL(r2d_skeleton_export_preview.released, R2dSkeletonExportPreviewCfg, .at = 0u);
}

// Draw Order of the tree, as in Spine. The slots stand under it, and a `slot` higher in
// the list draws on top of those below. A drag moves a `slot` up or down in the list, and so do the keys + and -.
//
// In setup mode a move puts the `slot` statements in their new order. The keys of the draw order keep their orders. In
// animate mode a move is a change that no key holds, and the viewport and the tree show it. Auto Key keys it at once,
// and K keys it with the other changes. The key button of Draw Order keys the order on show.
//
// A `slot` has its place in the text as its number in the editor. A new order gives the slots new numbers, and an undo
// gives them back. Thus each read of the tree finds the picked slots again by their names

// First come the moves of the keys, with their count. Then come the names of the slots of the text, with their count,
// and the row of Draw Order, REDDO2D_NONE for none. Then comes the order of a change, the `slot` at each place. Last
// come whether a change waits for a key, and whether the next put of keys keys it
typedef struct
{
    R2dSkeletonSlotMove moves[R2D_SKELETON_EDITOR_SHEET_KEYS];
    unsigned int move_count;
    char names[REDDO2D_SLOTS][REDDO2D_CHAIN_BYTES];
    unsigned int slots;
    unsigned int row;
    unsigned int change[REDDO2D_SLOTS];
    int changed;
    int keying;
} SkeletonDrawn;

static SkeletonDrawn s_drawn = {.row = REDDO2D_NONE};

static void skeleton_editor_drawn_followed(const Reddo2dSkeleton *skeleton)
{
    SkeletonEditor *const editor = &s_skeleton_editor;
    SkeletonDrawn *const drawn = &s_drawn;
    unsigned int places[REDDO2D_SLOTS];
    if (EMBED_CALL(r2d_skeleton_slot_order.renumbered, R2dSkeletonSlotOrderCfg, .skeleton_read = skeleton,
                   .names_read = (const char (*)[REDDO2D_CHAIN_BYTES])drawn->names, .slots = drawn->slots,
                   .order_out = places))
    {
        editor->slot_picked = (editor->slot_picked < drawn->slots) ? places[editor->slot_picked] : editor->slot_picked;
        editor->slot_first = (editor->slot_first < drawn->slots) ? places[editor->slot_first] : editor->slot_first;
        EMBED_CALL(r2d_skeleton_bits.moved, R2dSkeletonBitsCfg, .bits = editor->slot_picks,
                   .words = R2D_SKELETON_SLOT_WORDS, .places_read = places, .count = drawn->slots);
        skeleton_editor_selects_slots_moved(places, drawn->slots);
    }
    drawn->slots = skeleton->count.slots;
    for (unsigned int slot = 0u; slot < drawn->slots; slot += 1u)
    {
        EMBED_CALL(cellul.copy, CatenaFinitaCfg, .dst = drawn->names[slot], .src = skeleton->slots[slot].name,
                   .cap = REDDO2D_CHAIN_BYTES);
    }
}

static void skeleton_editor_drawn_rows(void)
{
    s_drawn.row = tree_row_kept(tree_row_placed(REDDO2D_TREE_GROUP, REDDO2D_TREE_DRAW_ORDER));
}

static void skeleton_editor_drawn_keys(const Reddo2dSkeleton *skeleton, unsigned int animation)
{
    s_drawn.move_count =
        EMBED_CALL(r2d_skeleton_slot_order.keys, R2dSkeletonSlotOrderCfg, .skeleton_read = skeleton,
                   .animation = animation, .moves_out = s_drawn.moves, .room = R2D_SKELETON_EDITOR_SHEET_KEYS);
}

// The place of the last key of the draw order up to the place on show, REDDO2D_NONE for none
static unsigned int drawn_key_frame(void)
{
    return EMBED_CALL(r2d_skeleton_slot_order.last, R2dSkeletonSlotOrderCfg, .moves_read = s_drawn.moves,
                      .count = skeleton_editor_inherit_animates() ? s_drawn.move_count : 0u,
                      .place = skeleton_editor_place());
}

// the order on show into `order`, the `slot` at each place, with the change that no key holds
static void drawn_order_shown(unsigned int *order)
{
    const SkeletonDrawn *const drawn = &s_drawn;
    if (drawn->changed && draw_order_whole(drawn->change, drawn->slots))
    {
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = order, .src = drawn->change, .bytes = sizeof(drawn->change));
        return;
    }
    EMBED_CALL(r2d_skeleton_slot_order.shown, R2dSkeletonSlotOrderCfg, .moves_read = drawn->moves,
               .count = drawn->move_count, .place = drawn_key_frame(), .slots = drawn->slots, .order_out = order);
}

static void skeleton_editor_drawn_states(void)
{
    SkeletonEditor *const editor = &s_skeleton_editor;
    const SkeletonDrawn *const drawn = &s_drawn;
    if ((drawn->row >= editor->rows) || ((drawn->row + drawn->slots) >= editor->rows))
    {
        return;
    }
    const unsigned int first = drawn->row + 1u;
    unsigned int order[REDDO2D_SLOTS];
    drawn_order_shown(order);
    // the row of each `slot` now
    unsigned int rows[REDDO2D_SLOTS];
    for (unsigned int at = 0u; at < drawn->slots; at += 1u)
    {
        rows[editor->tree_places[first + at]] = first + at;
    }
    // the `slot` in front stands first. Each `slot` goes to its row, and the `slot` that was there takes its old row
    for (unsigned int at = 0u; at < drawn->slots; at += 1u)
    {
        const unsigned int slot = order[drawn->slots - 1u - at];
        const unsigned int from = rows[slot];
        const unsigned int to = first + at;
        const unsigned int other = editor->tree_places[to];
        if (from != to)
        {
            const R2dSkeletonTreeRow row = editor->tree[to];
            editor->tree[to] = editor->tree[from];
            editor->tree[from] = row;
            editor->tree_places[to] = slot;
            editor->tree_places[from] = other;
            rows[slot] = to;
            rows[other] = from;
        }
    }
    const int own = editor->slot_drawn && (editor->slot_picked < drawn->slots);
    editor->slot_row = own ? rows[editor->slot_picked] : editor->slot_row;
    const unsigned int keyed =
        (drawn_key_frame() == skeleton_editor_place()) ? R2D_SKELETON_EDITOR_KEY_KEYED : R2D_SKELETON_EDITOR_KEY_NONE;
    const unsigned int state = drawn->changed ? R2D_SKELETON_EDITOR_KEY_CHANGED : keyed;
    // a skeleton with no `slot` has no order to key
    editor->tree[drawn->row].key_state =
        (skeleton_editor_inherit_animates() && (drawn->slots != 0u)) ? state : R2D_SKELETON_EDITOR_KEY_OFF;
}

static int skeleton_editor_drawn_held(void)
{
    return s_drawn.changed;
}

static void skeleton_editor_drawn_cleared(void)
{
    s_drawn.changed = 0;
    s_drawn.keying = 0;
}

static void skeleton_editor_drawn_posed(Reddo2dPose *pose)
{
    if (s_drawn.changed && draw_order_whole(s_drawn.change, pose->skeleton->count.slots))
    {
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = pose->order, .src = s_drawn.change, .bytes = sizeof(pose->order));
    }
}

static void skeleton_editor_drawn_keying(void)
{
    s_drawn.keying = s_drawn.changed;
}

static int skeleton_editor_drawn_put(const R2dSkeletonKeyPutCfg *put)
{
    R2dSkeletonKeyPutCfg own = *put;
    own.places_read = s_drawn.keying ? s_drawn.change : NULL;
    return r2d_skeleton_key_put.order(&own);
}

static void skeleton_editor_drawn_keyed(int written)
{
    s_drawn.changed = s_drawn.changed && !(written && s_drawn.keying);
    s_drawn.keying = 0;
}

// The new order `order` as a change of the frame on show, or keyed where Auto Key is on or `keys` is 1. 1 where the
// text changed
static int drawn_changed(const unsigned int *order, int keys)
{
    SkeletonEditor *const editor = &s_skeleton_editor;
    // a change of another frame went with that frame
    editor->change_at = skeleton_editor_place();
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = s_drawn.change, .src = order, .bytes = sizeof(s_drawn.change));
    s_drawn.changed = 1;
    if (keys || (editor->auto_key != 0))
    {
        s_drawn.keying = 1;
        return skeleton_editor_visible_key(VIEW_DRAG_NONE);
    }
    skeleton_editor_frame_read();
    return 0;
}

// The `slot` `slot` moved to the place `place` of the draw order, 0 for the back. The others keep their order. 1 where
// the text changed
static int drawn_moved(unsigned int slot, unsigned int place)
{
    SkeletonEditor *const editor = &s_skeleton_editor;
    unsigned int order[REDDO2D_SLOTS] = {0u};
    drawn_order_shown(order);
    if (!EMBED_CALL(r2d_skeleton_slot_order.moved, R2dSkeletonSlotOrderCfg, .order_out = order, .slots = s_drawn.slots,
                    .slot = slot, .place = place))
    {
        return 0;
    }
    if (editor->mode != R2D_SKELETON_EDITOR_SETUP)
    {
        return skeleton_editor_inherit_animates() && drawn_changed(order, 0);
    }
    // The cursor stays on the `slot`, or on the picked attachment. In setup mode the place of a `slot` is its number,
    // and thus its statement goes to the line of the `slot` at the new place
    const unsigned int own =
        (editor->slot_picked != REDDO2D_NONE) ? (s_drawn.row + s_drawn.slots - place) : editor->attachment_row;
    R2dSkeletonChangeDrawn setup = {
        .slots = s_drawn.slots, .order = order, .line = (own < editor->rows) ? editor->tree[own].line : 0u};
    if (setup.line == 0u)
    {
        return 0;
    }
    skeleton_editor_text_used(editor->key, r2d_skeleton_change.drawn, &setup, &setup.run);
    const unsigned int line = skeleton_editor_run_put(editor->key, &setup.run);
    if (line == 0u)
    {
        return 0;
    }
    skeleton_editor_cursor_placed(editor->key, line);
    skeleton_editor_tree_read();
    return 1;
}

int r2d_skeleton_draw_order_placed(const R2dSkeletonEditorCfg *args)
{
    const SkeletonEditor *const editor = &s_skeleton_editor;
    const int drawn = (args->at < editor->rows) && (editor->tree[args->at].kind == REDDO2D_TREE_DRAWN);
    if (!drawn || (args->to > s_drawn.slots) || (s_drawn.row >= editor->rows))
    {
        return 0;
    }
    const unsigned int from = args->at - (s_drawn.row + 1u);
    // the rows below the gap move up by one where the `slot` comes from above it
    const unsigned int to = (args->to > from) ? (args->to - 1u) : args->to;
    return (from < s_drawn.slots) && (to < s_drawn.slots) &&
           drawn_moved(editor->tree_places[args->at], s_drawn.slots - 1u - to);
}

// The `slot` of the selection: the picked `slot`, or that of the picked attachment. REDDO2D_NONE for none
static unsigned int drawn_slot_picked(void)
{
    const SkeletonEditor *const editor = &s_skeleton_editor;
    if (editor->slot_picked != REDDO2D_NONE)
    {
        return editor->slot_picked;
    }
    return TREE_FOUND(r2d_skeleton_tree_find.slot,
                      .at = skeleton_editor_attachment_held() ? editor->attachment_row : editor->rows);
}

int r2d_skeleton_draw_order_offered(const R2dSkeletonEditorCfg *args)
{
    (void)args;
    return drawn_slot_picked() != REDDO2D_NONE;
}

int r2d_skeleton_draw_order_stepped(const R2dSkeletonEditorCfg *args)
{
    const unsigned int slot = drawn_slot_picked();
    if (slot >= s_drawn.slots)
    {
        return 0;
    }
    unsigned int order[REDDO2D_SLOTS] = {0u};
    drawn_order_shown(order);
    long long place = 0LL;
    for (unsigned int at = 0u; at < s_drawn.slots; at += 1u)
    {
        place = (order[at] == slot) ? (long long)at : place;
    }
    const long long last = (long long)s_drawn.slots - 1LL;
    place += (long long)args->steps;
    place = (place < 0LL) ? 0LL : ((place > last) ? last : place);
    // the place is from 0 to the last place
    return drawn_moved(slot, (unsigned int)place);
}

int r2d_skeleton_draw_order_keyed(const R2dSkeletonEditorCfg *args)
{
    (void)args;
    if (!skeleton_editor_inherit_animates() || (s_drawn.slots == 0u))
    {
        return 0;
    }
    unsigned int order[REDDO2D_SLOTS] = {0u};
    drawn_order_shown(order);
    return drawn_changed(order, 1);
}

// Duplicate of Spine for the picked skin. A press on a skin in the tree picks it by its
// name, and Duplicate then shows under the tree. Duplicate opens a pane with the options that the skin has a use for.
//
// Linked meshes shows for a skin with a mesh, and Inherit deform shows while Linked meshes is on. Duplicate keys shows
// for a skin with deform keys. Rename attachments shows for a skin with an image. The options that are on stay on for
// the next skin. OK puts the new skin into the text as one step of undo (edit_duplicate.c), and Cancel closes the pane

static unsigned int skeleton_editor_duplicate_offers(void)
{
    const SkeletonEditor *const editor = &s_skeleton_editor;
    const int linked = (editor->duplicate_options & REDDO2D_DUPLICATE_LINKED) != 0u;
    // Inherit deform is an option of Linked meshes
    return editor->duplicate_offers & (linked ? ~0u : ~REDDO2D_DUPLICATE_INHERIT);
}

int r2d_skeleton_duplicate_opened(const R2dSkeletonEditorCfg *args)
{
    SkeletonEditor *const editor = &s_skeleton_editor;
    if (editor->skin_picked[0] == '\0')
    {
        return 0;
    }
    R2dSkeletonSkinCopy copy = {.skin = editor->skin_picked};
    skeleton_editor_text_used(args->key, r2d_skeleton_skin_copy.offered, &copy, NULL);
    editor->duplicate_offers = copy.options;
    editor->duplicate_open = 1;
    return 1;
}

void r2d_skeleton_duplicate_closed(const R2dSkeletonEditorCfg *args)
{
    (void)args;
    s_skeleton_editor.duplicate_open = 0;
}

void r2d_skeleton_duplicate_turned(const R2dSkeletonEditorCfg *args)
{
    // the options are the 4 bits of REDDO2D_DUPLICATE_*, and so the shift stays inside the word
    const unsigned int option = (args->at < R2D_SKELETON_DUPLICATE_OPTIONS) ? (1u << args->at) : 0u;
    s_skeleton_editor.duplicate_options ^= option & skeleton_editor_duplicate_offers();
}

static unsigned int skeleton_editor_run_put(const char *key, R2dSkeletonRun *run)
{
    int taken = 0;
    if (run->line != 0u)
    {
        const ViewInput put = {.type = VIEW_REPLACE,
                               .text = run->cell,
                               .length = run->bytes,
                               .from = run->ends[0],
                               .to = run->ends[1],
                               .drag = run->drag};
        char why[ERR_MSG_MAX_LEN];
        VerbaLinea err_msg = mmgr_line_over(why, sizeof(why));
        taken = EMBED_CALL(view_input_table.input, ViewInputCfg, .key = key, .input = &put, .err_msg = &err_msg) != 0;
    }
    if (run->cell != NULL)
    {
        g_platform_guard->buf_release(run->cell, g_skeleton_owner);
        run->cell = NULL;
    }
    return taken ? run->line : 0u;
}

unsigned int r2d_skeleton_duplicate_put(const R2dSkeletonEditorCfg *args)
{
    SkeletonEditor *const editor = &s_skeleton_editor;
    if (!editor->duplicate_open)
    {
        return 0u;
    }
    editor->duplicate_open = 0;
    R2dSkeletonSkinCopy read = {.skin = editor->skin_picked,
                                .options = editor->duplicate_options & skeleton_editor_duplicate_offers()};
    skeleton_editor_text_used(args->key, r2d_skeleton_skin_copy.made, &read, &read.run);
    const unsigned int line = skeleton_editor_run_put(args->key, &read.run);
    if (line != 0u)
    {
        // the new skin becomes the pick, and the next read of the tree finds its row
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = editor->skin_picked, .src = read.name, .bytes = sizeof(read.name));
        editor->skin_row = REDDO2D_NONE;
    }
    return line;
}

// Delete, Rename and Duplicate of Spine for the selected nodes of the tree, any count of them and of any type
// (edit_tree.h). The nodes are the lit rows of the tree. A `slot` under Draw Order is that `slot`, and a group is no
// node. The first root bone and the skin `default` take no Delete, and a root bone takes no Duplicate.
//
// Each edit opens a pane with the options that the nodes have a use for. The options that are on stay on for the next
// pane. The pane of Delete says what else goes. Rename asks for each node in turn, and each name is one step of undo.
// Duplicate selects the new nodes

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

// the images stay at a rename until a press turns Keep image path off
//
// Then comes the count of the rows that keep their state at their places over the next read of the tree, 0 for none
static unsigned int s_rows_staying;
static SkeletonTreeEdit s_tree_edit = {.options = REDDO2D_RENAME_KEEP_PATH};

// the text of the view `key` read as a skeleton, and given to `use` with `read`
static void tree_edit_text_each(const char *key, void (*use)(const Reddo2dSkeleton *skeleton, void *context),
                                R2dSkeletonTreeEditRead *read)
{
    skeleton_editor_text_used(key, use, read, &read->run);
}

// The one row that a press picked, or the row whose statement holds the cursor of the text. An attachment shares its
// line with its placeholder, and so the picked one comes first. The count of the rows for none
static unsigned int tree_row_one(void)
{
    const SkeletonEditor *const editor = &s_skeleton_editor;
    const unsigned int picked = skeleton_editor_picked_row();
    if (picked != REDDO2D_NONE)
    {
        return picked;
    }
    const unsigned long long line = skeleton_editor_cursor_line();
    if ((editor->attachment_row < editor->rows) &&
        ((unsigned long long)editor->tree[editor->attachment_row].line == line))
    {
        return editor->attachment_row;
    }
    const unsigned int row = tree_row_lined(R2D_SKELETON_TREE_KINDS_RECORDS, line);
    // the cursor stands on the active animation while nothing is the selection
    const int active = editor->deselected && (row < editor->rows) && (editor->tree[row].kind == REDDO2D_TREE_ANIMATION);
    return active ? editor->rows : row;
}

// 1 where the selected rows are the selection, and 0 where a picked row that no Ctrl press put among them is it alone
static int tree_rows_among(void)
{
    const SkeletonEditor *const editor = &s_skeleton_editor;
    const unsigned int picked = skeleton_editor_picked_row();
    return (picked >= editor->rows) || (editor->tree[picked].selected != 0u);
}

// The selected nodes of the tree in the order of their kinds and their places, in a cell of the temporary tier, with
// their count. NULL where the pool has no cell
static unsigned int *tree_nodes_taken(unsigned int *count_out)
{
    const SkeletonEditor *const editor = &s_skeleton_editor;
    *count_out = 0u;
    (void)skeleton_editor_tree_followed();
    skeleton_editor_picks_states();
    skeleton_editor_constraint_picks_states();
    unsigned int *const nodes =
        g_platform_guard->temporary_buf_alloc(((size_t)editor->rows + 1u) * sizeof(unsigned int), g_skeleton_owner);
    if (nodes == NULL)
    {
        return NULL;
    }
    const int several = tree_rows_among();
    unsigned int count = 0u;
    for (unsigned int row = 0u; several && (row < editor->rows); row += 1u)
    {
        nodes[count] = tree_row_node(row);
        count += ((editor->tree[row].selected != 0u) && (nodes[count] != REDDO2D_NONE)) ? 1u : 0u;
    }
    if (count == 0u)
    {
        nodes[0] = tree_row_node(tree_row_one());
        count = (nodes[0] != REDDO2D_NONE) ? 1u : 0u;
    }
    // a bone under a skin and the bone itself are one node
    *count_out = EMBED_CALL(r2d_skeleton_sorted.lines, R2dSkeletonSortedCfg, .dst = nodes, .count = count,
                            .owner = g_skeleton_owner);
    return nodes;
}

// a read of the edit `action` of the tree, with the state of its pane
static R2dSkeletonTreeEditRead tree_edit_read_begun(unsigned int action)
{
    return (R2dSkeletonTreeEditRead){.action = action,
                                     .at = s_tree_edit.at,
                                     .options = s_tree_edit.options,
                                     .plain = s_skeleton_editor.skin_plain,
                                     .name = s_tree_edit.name,
                                     .typed = s_tree_edit.typed,
                                     .offers = s_tree_edit.offers};
}

static void skeleton_editor_tree_edit_closed(void)
{
    SkeletonEditor *const editor = &s_skeleton_editor;
    editor->field_open = editor->field_open && (editor->field != R2D_SKELETON_FIELD_RENAME);
    s_tree_edit.action = R2D_SKELETON_TREE_NONE;
}

// The pane of the edit `action` opened on the selection of the view `key`. Rename opens on its node at `at`. 1, or 0
// where the edit takes no node
static int tree_edit_begun(const char *key, unsigned int action, unsigned int at)
{
    skeleton_editor_tree_edit_closed();
    s_tree_edit.at = at;
    R2dSkeletonTreeEditRead read = tree_edit_read_begun(action);
    read.nodes = tree_nodes_taken(&read.count);
    if (read.nodes == NULL)
    {
        return 0;
    }
    tree_edit_text_each(key, r2d_skeleton_tree_edit_opened, &read);
    g_platform_guard->buf_release(read.nodes, g_skeleton_owner);
    s_tree_edit.action = read.ready ? action : R2D_SKELETON_TREE_NONE;
    if (read.ready)
    {
        s_tree_edit.offers = read.offers;
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = s_tree_edit.name, .src = read.title,
                   .bytes = sizeof(s_tree_edit.name));
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = s_tree_edit.note, .src = read.note, .bytes = sizeof(s_tree_edit.note));
    }
    if (read.ready && (action == R2D_SKELETON_TREE_RENAME))
    {
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = s_tree_edit.typed, .src = s_tree_edit.name,
                   .bytes = sizeof(s_tree_edit.typed));
        EMBED_CALL(r2d_skeleton_field.opened, R2dSkeletonEditorCfg, .at = R2D_SKELETON_FIELD_RENAME);
    }
    return read.ready;
}

int r2d_skeleton_tree_opened(const R2dSkeletonEditorCfg *args)
{
    const unsigned int action = args->at;
    if ((action == R2D_SKELETON_TREE_NONE) || (action >= R2D_SKELETON_TREE_ACTIONS))
    {
        return 0;
    }
    // a skin has its own pane of Duplicate
    if ((action == R2D_SKELETON_TREE_DUPLICATE) && (s_skeleton_editor.skin_row != REDDO2D_NONE))
    {
        skeleton_editor_tree_edit_closed();
        return r2d_skeleton_duplicate_opened(args);
    }
    s_skeleton_editor.duplicate_open = 0;
    return tree_edit_begun(args->key, action, 0u);
}

void r2d_skeleton_tree_closed(const R2dSkeletonEditorCfg *args)
{
    (void)args;
    skeleton_editor_tree_edit_closed();
}

void r2d_skeleton_tree_turned(const R2dSkeletonEditorCfg *args)
{
    if ((s_tree_edit.action == R2D_SKELETON_TREE_NONE) || (args->at >= R2D_SKELETON_TREE_OPTIONS))
    {
        return;
    }
    s_tree_edit.options ^= r2d_skeleton_tree_edit_option(args->at) & s_tree_edit.offers;
    R2dSkeletonTreeEditRead read = tree_edit_read_begun(s_tree_edit.action);
    read.nodes = tree_nodes_taken(&read.count);
    if (read.nodes != NULL)
    {
        tree_edit_text_each(args->key, r2d_skeleton_tree_edit_offered, &read);
        s_tree_edit.offers = read.offers;
        g_platform_guard->buf_release(read.nodes, g_skeleton_owner);
    }
    if (s_tree_edit.action == R2D_SKELETON_TREE_RENAME)
    {
        EMBED_CALL(r2d_skeleton_field.opened, R2dSkeletonEditorCfg, .at = R2D_SKELETON_FIELD_RENAME);
    }
}

static const char *skeleton_editor_tree_name_text(void)
{
    return (s_tree_edit.action == R2D_SKELETON_TREE_RENAME) ? s_tree_edit.typed : NULL;
}

static void skeleton_editor_tree_name_typed(const char *text)
{
    EMBED_CALL(cellul.copy, CatenaFinitaCfg, .dst = s_tree_edit.typed, .src = text, .cap = REDDO2D_CHAIN_BYTES);
}

// 1 where the names `one` and `other` are the same
static int tree_names_equal(const char *one, const char *other)
{
    return EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = one, .other = other, .cap = REDDO2D_CHAIN_BYTES) !=
           EMBED_FALSE;
}

// The names that the editor holds of what it shows, from the text after a rename. Each thing keeps its place
static void tree_names_read(const Reddo2dSkeleton *skeleton, void *context)
{
    const R2dSkeletonTreeEditRead *const read = (const R2dSkeletonTreeEditRead *)context;
    SkeletonEditor *const editor = &s_skeleton_editor;
    if (editor->event_picked < skeleton->count.events)
    {
        EMBED_CALL(cellul.copy, CatenaFinitaCfg, .dst = editor->event_name,
                   .src = skeleton->events[editor->event_picked].name, .cap = REDDO2D_CHAIN_BYTES);
    }
    if (editor->constraint_picked < skeleton->count.constraints)
    {
        EMBED_CALL(cellul.copy, CatenaFinitaCfg, .dst = editor->constraint_name,
                   .src = skeleton->constraints[editor->constraint_picked].name, .cap = REDDO2D_CHAIN_BYTES);
    }
    for (unsigned int at = 0u; at < skeleton->count.constraints; at += 1u)
    {
        EMBED_CALL(cellul.copy, CatenaFinitaCfg, .dst = s_constraint_picks.names[at],
                   .src = skeleton->constraints[at].name, .cap = REDDO2D_CHAIN_BYTES);
    }
    const unsigned int skin = (editor->skin_row < editor->rows) ? editor->tree_places[editor->skin_row] : REDDO2D_NONE;
    if (skin < skeleton->count.skins)
    {
        EMBED_CALL(cellul.copy, CatenaFinitaCfg, .dst = editor->skin_picked, .src = skeleton->skins[skin].name,
                   .cap = REDDO2D_CHAIN_BYTES);
    }
    // the active animation keeps its frames under its new name
    if ((REDDO2D_SKELETON_KIND(read->nodes[0]) == REDDO2D_SKELETON_ANIMATION) &&
        tree_names_equal(editor->span.name, s_tree_edit.name))
    {
        EMBED_CALL(cellul.copy, CatenaFinitaCfg, .dst = editor->span.name, .src = s_tree_edit.typed,
                   .cap = REDDO2D_CHAIN_BYTES);
    }
}

// The copies of `read` selected in the tree of the view `key`. The line of the first one from 1, or 1 for none
static unsigned int tree_copies_selected(const char *key, R2dSkeletonTreeEditRead *read)
{
    SkeletonEditor *const editor = &s_skeleton_editor;
    // the copy of the active animation has its frames, and it becomes the active one at the next bake
    if ((read->count == 1u) && (REDDO2D_SKELETON_KIND(read->nodes[0]) == REDDO2D_SKELETON_ANIMATION) &&
        tree_names_equal(editor->span.name, s_tree_edit.name) && (editor->span.frames != 0u))
    {
        EMBED_CALL(cellul.copy, CatenaFinitaCfg, .dst = editor->span.name, .src = read->names[0],
                   .cap = REDDO2D_CHAIN_BYTES);
    }
    tree_edit_text_each(key, r2d_skeleton_tree_edit_copied, read);
    skeleton_editor_tree_read();
    const unsigned int row =
        TREE_FOUND(r2d_skeleton_tree_find.noded,
                   .node = (read->kind != 0u) ? REDDO2D_SKELETON_PLACE(read->kind, read->place) : REDDO2D_NONE);
    r2d_skeleton_editor_tree_picked(&(R2dSkeletonEditorCfg){.at = row});
    const unsigned int line = (row < editor->rows) ? editor->tree[row].line : 1u;
    r2d_skeleton_bones_cleared(&(R2dSkeletonEditorCfg){.key = NULL});
    skeleton_editor_cursor_placed(key, line);
    // each copy becomes a part of the selection
    const unsigned int copies = EMBED_CALL(r2d_skeleton_sorted.lines, R2dSkeletonSortedCfg, .dst = read->nodes,
                                           .count = read->copies, .owner = g_skeleton_owner);
    if ((copies > 1u) || (read->kind == REDDO2D_SKELETON_BONE) || (read->kind == REDDO2D_NODE_ATTACHMENT))
    {
        const unsigned long long none[R2D_SKELETON_PICK_WORDS] = {0ULL};
        skeleton_editor_picks_put(none, line);
        skeleton_editor_nodes_put(read->nodes, copies, 1);
    }
    return line;
}

// the line of the statement of the active animation in `skeleton` into the run of the read
static void tree_animation_read(const Reddo2dSkeleton *skeleton, void *context)
{
    R2dSkeletonTreeEditRead *const read = (R2dSkeletonTreeEditRead *)context;
    const unsigned int animation = skeleton_editor_animation_found(skeleton);
    read->run.line = (animation != REDDO2D_NONE) ? skeleton->animations[animation].line : 1u;
}

// Nothing selected in the view `key`. The line from 1 that the cursor of the text takes: that of the active animation
// in animate mode, else the first line
static unsigned int tree_selection_cleared(const char *key, R2dSkeletonTreeEditRead *read)
{
    SkeletonEditor *const editor = &s_skeleton_editor;
    read->run.line = 1u;
    if ((editor->mode == R2D_SKELETON_EDITOR_ANIMATE) && (editor->span.frames != 0u))
    {
        tree_edit_text_each(key, tree_animation_read, read);
    }
    r2d_skeleton_tree_deselected(&(R2dSkeletonEditorCfg){.key = NULL});
    skeleton_editor_cursor_placed(key, read->run.line);
    skeleton_editor_tree_read();
    return read->run.line;
}

// The nodes of `read` stay the selection after their rename, and the cursor of the text stays on its line
static unsigned int tree_names_followed(const char *key, R2dSkeletonTreeEditRead *read, unsigned long long line)
{
    tree_edit_text_each(key, tree_names_read, read);
    skeleton_editor_cursor_placed(key, (line != 0ULL) ? line : 1ULL);
    // a new name changes the identity of its row, and each row keeps its state at its place
    s_rows_staying = s_skeleton_editor.rows;
    skeleton_editor_tree_read();
    s_rows_staying = 0u;
    // a line of a text under REDDO2D_FILE_BYTES fits an unsigned int
    return (line != 0ULL) ? (unsigned int)line : 1u;
}

// Rename after OK. It goes to the next node where `done` is 1, and closes the pane after the last one. Else the field
// of the pane opens again, as the name cannot stand
static void tree_rename_next(const char *key, int done)
{
    if (!done)
    {
        EMBED_CALL(r2d_skeleton_field.opened, R2dSkeletonEditorCfg, .at = R2D_SKELETON_FIELD_RENAME);
        return;
    }
    (void)tree_edit_begun(key, R2D_SKELETON_TREE_RENAME, s_tree_edit.at + 1u);
}

unsigned int r2d_skeleton_tree_put(const R2dSkeletonEditorCfg *args)
{
    const unsigned int action = s_tree_edit.action;
    // a name that stays is no change
    if ((action == R2D_SKELETON_TREE_RENAME) && tree_names_equal(s_tree_edit.typed, s_tree_edit.name))
    {
        tree_rename_next(args->key, 1);
        return 0u;
    }
    R2dSkeletonTreeEditRead read = tree_edit_read_begun(action);
    read.nodes = (action != R2D_SKELETON_TREE_NONE) ? tree_nodes_taken(&read.count) : NULL;
    if (read.nodes == NULL)
    {
        return 0u;
    }
    const unsigned long long cursor = skeleton_editor_cursor_line();
    if (action == R2D_SKELETON_TREE_DUPLICATE)
    {
        read.names =
            g_platform_guard->temporary_buf_alloc(((size_t)read.count + 1u) * REDDO2D_CHAIN_BYTES, g_skeleton_owner);
    }
    tree_edit_text_each(args->key, r2d_skeleton_tree_edit_put, &read);
    unsigned int line = skeleton_editor_run_put(args->key, &read.run);
    if ((line != 0u) && (read.gone_keys != 0u))
    {
        skeleton_editor_toasted(&(R2dSkeletonToast){
            .action = "Delete", .things = {"Attachment keys", NULL}, .counts = {read.gone_keys, 0u}});
    }
    if (line != 0u)
    {
        line = (action == R2D_SKELETON_TREE_DELETE)
                   ? tree_selection_cleared(args->key, &read)
                   : ((action == R2D_SKELETON_TREE_RENAME) ? tree_names_followed(args->key, &read, cursor)
                                                           : tree_copies_selected(args->key, &read));
    }
    if (read.names != NULL)
    {
        g_platform_guard->buf_release(read.names, g_skeleton_owner);
    }
    g_platform_guard->buf_release(read.nodes, g_skeleton_owner);
    if (action == R2D_SKELETON_TREE_RENAME)
    {
        tree_rename_next(args->key, line != 0u);
    }
    else
    {
        skeleton_editor_tree_edit_closed();
    }
    return line;
}

// Clean Up and `Layered` of Spine for the selected animations of the tree. Clean Up deletes each key that changes no
// pose (dopesheet_clean.c). `Layered` says that an animation goes on top of other animations, and Clean Up then keeps
// its first keys. Each one is one step of undo

// the row of the animation that leads the selection, or the count of the rows
static unsigned int animation_row_led(void)
{
    const SkeletonEditor *const editor = &s_skeleton_editor;
    const unsigned int row = tree_row_one();
    return ((row < editor->rows) && (editor->tree[row].kind == REDDO2D_TREE_ANIMATION)) ? row : editor->rows;
}

static int skeleton_editor_animation_led(void)
{
    return animation_row_led() < s_skeleton_editor.rows;
}

static unsigned int skeleton_editor_animation_layered(void)
{
    const unsigned int row = animation_row_led();
    return (row < s_skeleton_editor.rows) ? s_skeleton_editor.tree[row].layered : 0u;
}

// the row of the selection whose property `Export` shows, the count of the rows for none
static unsigned int exports_row_led(void)
{
    const SkeletonEditor *const editor = &s_skeleton_editor;
    const unsigned int row = tree_row_one();
    const int shows =
        !editor->skin_adding && (row < editor->rows) && (editor->tree[row].exports != R2D_SKELETON_EXPORT_NONE);
    return shows ? row : editor->rows;
}

static unsigned int skeleton_editor_exports(void)
{
    const unsigned int row = exports_row_led();
    return (row < s_skeleton_editor.rows) ? s_skeleton_editor.tree[row].exports : R2D_SKELETON_EXPORT_NONE;
}

// The edit `use` of the selected nodes put into the text of the view `key`. The selection stays, and the cursor goes
// with the statement of the row `lead`. 1, or 0 where the text does not change
static int nodes_written(const char *key, unsigned int lead,
                         void (*use)(const Reddo2dSkeleton *skeleton, void *context))
{
    SkeletonEditor *const editor = &s_skeleton_editor;
    R2dSkeletonChangeNodes read = {.nodes = NULL};
    if (lead >= editor->rows)
    {
        return 0;
    }
    const unsigned int own = tree_row_node(lead);
    unsigned int *const nodes = tree_nodes_taken(&read.count);
    if (nodes == NULL)
    {
        return 0;
    }
    read.nodes = nodes;
    read.lead = own;
    skeleton_editor_text_used(key, use, &read, &read.run);
    const int written = skeleton_editor_run_put(key, &read.run) != 0u;
    g_platform_guard->buf_release(nodes, g_skeleton_owner);
    if (!written)
    {
        return 0;
    }
    // the lines of the selected keys move with the text
    editor->selections = 0u;
    skeleton_editor_tree_read();
    const unsigned int row = TREE_FOUND(r2d_skeleton_tree_find.noded, .node = own);
    if (row < editor->rows)
    {
        const int held = skeleton_editor_picks_held();
        skeleton_editor_cursor_placed(key, editor->tree[row].line);
        editor->pick_cursor = held ? ((unsigned long long)editor->tree[row].line - 1ULL) : editor->pick_cursor;
    }
    return 1;
}

int r2d_skeleton_animation_cleaned(const R2dSkeletonEditorCfg *args)
{
    return nodes_written(args->key, animation_row_led(), r2d_skeleton_change.cleaned);
}

int r2d_skeleton_animation_layered(const R2dSkeletonEditorCfg *args)
{
    return nodes_written(args->key, animation_row_led(), r2d_skeleton_change.layered);
}

int r2d_skeleton_tree_exported(const R2dSkeletonEditorCfg *args)
{
    return nodes_written(args->key, exports_row_led(), r2d_skeleton_change.exported);
}

// The edits that the selection takes, a bit for each at R2D_SKELETON_TREE_*. The skin `default` takes Duplicate alone,
// and a bone or a constraint under a skin takes none, as Remove takes it out of the skin
static unsigned int tree_actions_offered(void)
{
    const SkeletonEditor *const editor = &s_skeleton_editor;
    const unsigned int every =
        (1u << R2D_SKELETON_TREE_DUPLICATE) | (1u << R2D_SKELETON_TREE_RENAME) | (1u << R2D_SKELETON_TREE_DELETE);
    if (editor->link_under && skeleton_editor_link_held())
    {
        return 0u;
    }
    unsigned int several = 0u;
    const int among = tree_rows_among();
    for (unsigned int row = 0u; among && (row < editor->rows); row += 1u)
    {
        several |= editor->tree[row].selected;
    }
    const unsigned int node = tree_row_node(tree_row_one());
    const int plain = (node != REDDO2D_NONE) && (REDDO2D_SKELETON_KIND(node) == REDDO2D_SKELETON_SKIN) &&
                      (REDDO2D_SKELETON_INDEX(node) == editor->skin_plain);
    const unsigned int one = (node != REDDO2D_NONE) ? every : 0u;
    return plain ? (1u << R2D_SKELETON_TREE_DUPLICATE) : ((several != 0u) ? every : one);
}

static void skeleton_editor_tree_edit_shown(R2dSkeletonTreeEditShown *shown_out)
{
    *shown_out = (R2dSkeletonTreeEditShown){.action = s_tree_edit.action,
                                            .actions = tree_actions_offered(),
                                            .offers = r2d_skeleton_tree_edit_rows(s_tree_edit.offers),
                                            .options = r2d_skeleton_tree_edit_rows(s_tree_edit.options),
                                            .name = s_tree_edit.name,
                                            .typed = s_tree_edit.typed,
                                            .note = s_tree_edit.note};
    const SkeletonEditor *const editor = &s_skeleton_editor;
    const unsigned int one = tree_row_one();
    const int several = tree_rows_among();
    for (unsigned int row = 0u; row < editor->rows; row += 1u)
    {
        const int own = (row == one) || (several && (editor->tree[row].selected != 0u));
        shown_out->related |= own ? editor->tree[row].related : 0u;
    }
}

// The properties of the picked event, as Spine gives them: Integer, Float, String and Audio
// Path. An event with an audio path has Volume and Balance too. In setup mode a change goes into the statement of the
// event, and a value at its default has no key there.
//
// In animate mode a change is a change that no key holds, and Audio Path takes none. Auto Key keys it at once, and K
// keys it with the other changes. The key button of the event in the tree keys the values on show. These are the
// values of the key at the frame on show, or else those of the setup pose.
//
// A playback shows the name of each event that it meets for a moment, over the skeleton. An event with its visibility
// dot off shows no name. Nor does an event that the filters of the Dopesheet and of the Graph both leave out.
//
// The sound of an event with an audio path plays with its key (skeleton_audio.h). The dot turns it off too

// the marks of what the last read of the picked event saw
#define EVENT_MARKS 6u
// the events that hold a change at one time at most
#define EVENT_CHANGES 64u
// the time that the name of an event shows, in milliseconds
#define EVENT_NAMED_MS 600ULL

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

static SkeletonEvent s_event;

// the change of the event `event`, or NULL
static R2dSkeletonEventChange *event_change_found(unsigned int event)
{
    R2dSkeletonEventChange *found = NULL;
    for (unsigned int at = 0u; at < s_event.change_count; at += 1u)
    {
        found = (s_event.changes[at].event == event) ? &s_event.changes[at] : found;
    }
    return found;
}

static int skeleton_editor_event_held(void)
{
    return s_event.change_count != 0u;
}

static void skeleton_editor_event_cleared(void)
{
    s_event.change_count = 0u;
    s_event.serial += 1ULL;
}

static void skeleton_editor_event_keying(void)
{
    for (unsigned int at = 0u; at < s_event.change_count; at += 1u)
    {
        s_event.changes[at].keying = 1u;
    }
}

static void skeleton_editor_event_keyed(int written)
{
    unsigned int kept = 0u;
    for (unsigned int at = 0u; at < s_event.change_count; at += 1u)
    {
        const int stays = !written || (s_event.changes[at].keying == 0u);
        s_event.changes[at].keying = 0u;
        if (stays && (kept != at))
        {
            s_event.changes[kept] = s_event.changes[at];
        }
        kept += (unsigned int)stays;
    }
    s_event.change_count = kept;
    s_event.serial += 1ULL;
}

static int skeleton_editor_event_put(const R2dSkeletonKeyPutCfg *put)
{
    R2dSkeletonKeyPutCfg own = *put;
    own.events = s_event.changes;
    own.count = s_event.change_count;
    return r2d_skeleton_key_put.events(&own);
}

static void event_audio_read(const Reddo2dSkeleton *skeleton, void *context);

static void skeleton_editor_event_keys(const Reddo2dSkeleton *skeleton, unsigned int animation)
{
    s_event.key_count = 0u;
    s_event.serial += 1ULL;
    if ((s_skeleton_editor.playing != 0) || s_panes.pane[R2D_SKELETON_PANE_AUDIO].open)
    {
        // the text can change while a play goes on, and while the Audio pane shows the keys
        event_audio_read(skeleton, NULL);
    }
    const Reddo2dAnimation *const held = &skeleton->animations[animation];
    unsigned int count = 0u;
    for (unsigned int at = 0u; (at < held->keys) && (count < R2D_SKELETON_EDITOR_SHEET_KEYS); at += 1u)
    {
        const Reddo2dKey *const key = &skeleton->keys[held->first_key + at];
        if (key->timeline != REDDO2D_TIMELINE_EVENT)
        {
            continue;
        }
        const Reddo2dDopesheetRow row = {
            .kind = REDDO2D_DOPESHEET_TIMELINE, .target = key->target, .timeline = REDDO2D_TIMELINE_EVENT};
        const int named = skeleton_editor_filter_passed(skeleton, &row, 0u, R2D_SKELETON_EDITOR_DOPESHEET) ||
                          skeleton_editor_filter_passed(skeleton, &row, 0u, R2D_SKELETON_EDITOR_GRAPH);
        s_event.keys[count] = (R2dSkeletonTimelineKey){
            REDDO2D_SKELETON_INDEX(key->target), skeleton_editor_key_place(skeleton, key), at, (unsigned int)named};
        count += 1u;
    }
    s_event.key_count = EMBED_CALL(r2d_skeleton_timeline_key.sorted, R2dSkeletonTimelineKeyCfg, .keys = s_event.keys,
                                   .count = count, .owner = g_skeleton_owner);
}

static void skeleton_editor_event_states(void)
{
    SkeletonEditor *const editor = &s_skeleton_editor;
    const int animates = skeleton_editor_inherit_animates();
    for (unsigned int at = 0u; at < editor->rows; at += 1u)
    {
        if (editor->tree[at].kind != REDDO2D_TREE_EVENT)
        {
            continue;
        }
        const unsigned int event = editor->tree_places[at];
        const unsigned int keyed =
            EMBED_CALL(r2d_skeleton_timeline_key.held, R2dSkeletonTimelineKeyCfg, .keys_read = s_event.keys,
                       .count = s_event.key_count, .target = event, .frame = skeleton_editor_place(), .parts = 1u)
                ? R2D_SKELETON_EDITOR_KEY_KEYED
                : R2D_SKELETON_EDITOR_KEY_NONE;
        const unsigned int held = (event_change_found(event) != NULL) ? R2D_SKELETON_EDITOR_KEY_CHANGED : keyed;
        editor->tree[at].key_state = animates ? held : R2D_SKELETON_EDITOR_KEY_OFF;
    }
}

// the event of the read `context` in `skeleton`, with its values at the frame on show
static void event_read(const Reddo2dSkeleton *skeleton, void *context)
{
    EMBED_CALL(r2d_skeleton_event_field.read, R2dSkeletonEventFieldCfg, .skeleton_read = skeleton,
               .animation =
                   skeleton_editor_inherit_animates() ? skeleton_editor_animation_found(skeleton) : REDDO2D_NONE,
               .place = skeleton_editor_place(), .read_out = (R2dSkeletonEventRead *)context);
}

// The event `event` read into `read`, with its change over the values of the text. 1 where the text has it
static int event_taken(unsigned int event, R2dSkeletonEventRead *read)
{
    *read = (R2dSkeletonEventRead){.event = event};
    skeleton_editor_text_used(s_skeleton_editor.key, event_read, read, NULL);
    const R2dSkeletonEventChange *const change = event_change_found(event);
    if (read->found && (change != NULL) && skeleton_editor_inherit_animates())
    {
        read->values = change->values;
    }
    return read->found;
}

// The picked event read again where a mark of the last read is new. A play shows a new frame each few milliseconds,
// and the values follow it as it stops
static void event_followed(void)
{
    const SkeletonEditor *const editor = &s_skeleton_editor;
    DocumentMarks marks;
    const int placed = (editor->key[0] != '\0') && document_marks(editor->key, &marks);
    const unsigned long long seen[EVENT_MARKS] = {placed ? marks.serial : 0ULL, editor->mode,   skeleton_editor_place(),
                                                  editor->event_picked,         s_event.serial, editor->span.frames};
    if (editor->playing ||
        (EMBED_CALL(memor.cmp, MemoriaCfg, .src = seen, .other = s_event.marks, .bytes = sizeof(seen)) == 0))
    {
        return;
    }
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = s_event.marks, .src = seen, .bytes = sizeof(seen));
    s_event.read.found = 0;
    if (placed && (editor->event_picked != REDDO2D_NONE))
    {
        (void)event_taken(editor->event_picked, &s_event.read);
    }
    for (unsigned int at = 0u; at < REDDO2D_EVENT_VALUES; at += 1u)
    {
        VerbaLinea line = mmgr_line_over(s_event.texts[at], R2D_SKELETON_FIELD_BYTES);
        statement_value_put(&line, s_event.read.found ? s_event.read.values.amounts[at] : 0.0);
        (void)mmgr_line_finish(&line);
    }
}

// the number of the field `field` in the values of an event, REDDO2D_EVENT_VALUES for a field with a text
static unsigned int event_amount(unsigned int field)
{
    return EMBED_CALL(r2d_skeleton_event_field.amount, R2dSkeletonEventFieldCfg, .field = field);
}

// the text of the field `field` of the read
static const char *event_field_text(unsigned int field)
{
    const unsigned int amount = event_amount(field);
    const char *const text = (field == R2D_SKELETON_EVENT_AUDIO) ? s_event.read.audio : s_event.read.values.string;
    return (amount < REDDO2D_EVENT_VALUES) ? s_event.texts[amount] : text;
}

static void skeleton_editor_event_shown(R2dSkeletonEventShown *shown_out)
{
    event_followed();
    *shown_out = (R2dSkeletonEventShown){.offered = s_event.read.found && s_event.read.values.whole};
    shown_out->audible = s_event.read.audio[0] != '\0';
    // animate mode with no animation takes no change at all
    const int setup = s_skeleton_editor.mode == R2D_SKELETON_EDITOR_SETUP;
    shown_out->locked = !setup && !skeleton_editor_inherit_animates();
    shown_out->audio_locked = !setup;
    for (unsigned int field = 0u; field < R2D_SKELETON_EVENT_FIELDS; field += 1u)
    {
        shown_out->texts[field] = event_field_text(field);
    }
    for (unsigned int at = 0u; at < R2D_SKELETON_EVENT_NAMES; at += 1u)
    {
        shown_out->names[at] = s_event.names[at];
    }
}

static const char *skeleton_editor_event_text(unsigned int field)
{
    R2dSkeletonEventShown shown;
    skeleton_editor_event_shown(&shown);
    const int locked = shown.locked || ((field == R2D_SKELETON_EVENT_AUDIO) && shown.audio_locked);
    return (shown.offered && !locked && (field < R2D_SKELETON_EVENT_FIELDS)) ? shown.texts[field] : NULL;
}

// The values `values` of the event `event` as a change, keyed where Auto Key is on or `keys` is 1. 1 where the text
// changed
static int event_changed(unsigned int event, const R2dSkeletonEventValues *values, int keys)
{
    SkeletonEditor *const editor = &s_skeleton_editor;
    R2dSkeletonEventChange *change = event_change_found(event);
    if ((change == NULL) && (s_event.change_count < EVENT_CHANGES))
    {
        change = &s_event.changes[s_event.change_count];
        s_event.change_count += 1u;
    }
    if (change == NULL)
    {
        return 0;
    }
    *change = (R2dSkeletonEventChange){event, 0u, *values};
    // a change of another frame went with that frame
    editor->change_at = skeleton_editor_place();
    s_event.serial += 1ULL;
    if (keys || (editor->auto_key != 0))
    {
        change->keying = 1u;
        return skeleton_editor_visible_key(VIEW_DRAG_NONE);
    }
    skeleton_editor_frame_read();
    return 0;
}

// The field `field` of the picked event put: the number `number`, or the `length` bytes at `text`. 1 where the text of
// the view changed
static int event_put(unsigned int field, double number, const char *text, unsigned long long length)
{
    const R2dSkeletonEventRead *const read = &s_event.read;
    const unsigned int amount = event_amount(field);
    const int numbered = amount < REDDO2D_EVENT_VALUES;
    const double kept =
        numbered ? EMBED_CALL(r2d_skeleton_event_field.kept, R2dSkeletonEventFieldCfg, .field = field, .number = number)
                 : number;
    // a number past a bound can give the value on show, which changes nothing
    if (numbered && (kept == read->values.amounts[amount]))
    {
        return 0;
    }
    if (s_skeleton_editor.mode == R2D_SKELETON_EDITOR_ANIMATE)
    {
        R2dSkeletonEventValues values = read->values;
        if (numbered)
        {
            values.amounts[amount] = kept;
        }
        else
        {
            EMBED_CALL(memor.cpy, MemoriaCfg, .dst = values.string, .src = text, .bytes = (size_t)length);
            values.string[length] = '\0';
        }
        return event_changed(read->event, &values, 0);
    }
    char word[R2D_SKELETON_EVENT_WORD];
    const R2dSkeletonEventFieldCfg stated = {
        .field = field, .number = kept, .text = text, .length = length, .word_out = word};
    return skeleton_editor_line_word_put(s_skeleton_editor.key, read->line, r2d_skeleton_event_field.key(&stated),
                                         r2d_skeleton_event_field.word(&stated), VIEW_DRAG_NONE);
}

static int skeleton_editor_event_typed(unsigned int field, const char *text, unsigned long long length)
{
    if (skeleton_editor_event_text(field) == NULL)
    {
        return 0;
    }
    const unsigned int amount = event_amount(field);
    if (amount >= REDDO2D_EVENT_VALUES)
    {
        // a text that is the text on show changes nothing
        const int same = EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = event_field_text(field), .other = text,
                                    .cap = R2D_SKELETON_FIELD_LONG);
        return !same && event_put(field, 0.0, text, length);
    }
    double number = 0.0;
    return EMBED_CALL(r2d_skeleton_event_field.typed, R2dSkeletonEventFieldCfg, .field = field,
                      .number = s_event.read.values.amounts[amount], .text = text, .length = length,
                      .number_out = &number) &&
           event_put(field, number, NULL, 0ULL);
}

static int skeleton_editor_event_stepped(unsigned int field, float steps)
{
    const unsigned int amount =
        (skeleton_editor_event_text(field) != NULL) ? event_amount(field) : REDDO2D_EVENT_VALUES;
    if (amount >= REDDO2D_EVENT_VALUES)
    {
        return 0;
    }
    return event_put(field,
                     EMBED_CALL(r2d_skeleton_event_field.stepped, R2dSkeletonEventFieldCfg, .field = field,
                                .number = s_event.read.values.amounts[amount], .steps = steps),
                     NULL, 0ULL);
}

int r2d_skeleton_event_keyed(const R2dSkeletonEditorCfg *args)
{
    const SkeletonEditor *const editor = &s_skeleton_editor;
    if ((args->at >= editor->rows) || (editor->tree[args->at].kind != REDDO2D_TREE_EVENT) ||
        !skeleton_editor_inherit_animates())
    {
        return 0;
    }
    R2dSkeletonEventRead read;
    const int taken = event_taken(editor->tree_places[args->at], &read) && read.values.whole;
    return taken && event_changed(read.event, &read.values, 1);
}

unsigned int r2d_skeleton_event_made(const R2dSkeletonEditorCfg *args)
{
    const unsigned int line = skeleton_editor_event_written(args->key);
    if (line == 0u)
    {
        return 0u;
    }
    skeleton_editor_tree_read();
    // the new event becomes the pick, and its properties show
    EMBED_CALL(r2d_skeleton_editor.tree_picked, R2dSkeletonEditorCfg,
               .at = tree_row_lined(R2D_SKELETON_TREE_KIND(REDDO2D_TREE_EVENT), line));
    return line;
}

// the sounds of the event keys of `skeleton` read for the active animation
static void event_audio_read(const Reddo2dSkeleton *skeleton, void *context)
{
    (void)context;
    char folder[PATH_MAX_LEN];
    skeleton_editor_folder(folder);
    EMBED_CALL(r2d_skeleton_audio.read, R2dSkeletonAudioCfg, .skeleton_read = skeleton,
               .animation = skeleton_editor_animation_found(skeleton), .folder = folder, .owner = g_skeleton_owner);
}

static R2dSkeletonAudioShown skeleton_editor_audio_shown(void)
{
    R2dSkeletonAudioShown shown;
    EMBED_CALL(r2d_skeleton_audio.view, R2dSkeletonAudioCfg, .shown_out = &shown);
    return shown;
}

static void skeleton_editor_event_sounded(void)
{
    skeleton_editor_text_used(s_skeleton_editor.key, event_audio_read, NULL, NULL);
}

static void skeleton_editor_event_passed(unsigned long long now_ms)
{
    const SkeletonEditor *const editor = &s_skeleton_editor;
    for (unsigned int at = 0u; at < editor->rows; at += 1u)
    {
        const R2dSkeletonTreeRow *const row = &editor->tree[at];
        const unsigned int event = editor->tree_places[at];
        if ((row->kind != REDDO2D_TREE_EVENT) || (row->viewport == R2D_SKELETON_TREE_DOT_OFF) ||
            !EMBED_CALL(r2d_skeleton_timeline_key.held, R2dSkeletonTimelineKeyCfg, .keys_read = s_event.keys,
                        .count = s_event.key_count, .target = event, .frame = editor->at * REDDO2D_DOPESHEET_PARTS,
                        .parts = REDDO2D_DOPESHEET_PARTS))
        {
            continue;
        }
        (void)EMBED_CALL(r2d_skeleton_audio.played, R2dSkeletonAudioCfg, .event = event,
                         .place = editor->at * REDDO2D_DOPESHEET_PARTS, .parts = REDDO2D_DOPESHEET_PARTS);
        unsigned int named = 0u;
        for (unsigned int key = 0u; key < s_event.key_count; key += 1u)
        {
            named |= (s_event.keys[key].target == event) ? s_event.keys[key].value : 0u;
        }
        // the name takes its own place again, or the place of the name that ends first
        unsigned int place = 0u;
        for (unsigned int each = 0u; each < R2D_SKELETON_EVENT_NAMES; each += 1u)
        {
            place = (s_event.ends[each] < s_event.ends[place]) ? each : place;
        }
        for (unsigned int each = 0u; each < R2D_SKELETON_EVENT_NAMES; each += 1u)
        {
            const int same = EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = s_event.names[each], .other = row->name,
                                        .cap = REDDO2D_CHAIN_BYTES);
            place = same ? each : place;
        }
        if (named != 0u)
        {
            EMBED_CALL(cellul.copy, CatenaFinitaCfg, .dst = s_event.names[place], .src = row->name,
                       .cap = REDDO2D_CHAIN_BYTES);
            s_event.ends[place] = now_ms + EVENT_NAMED_MS;
        }
    }
}

static int skeleton_editor_event_faded(unsigned long long now_ms)
{
    int faded = 0;
    for (unsigned int at = 0u; at < R2D_SKELETON_EVENT_NAMES; at += 1u)
    {
        const int ends = (s_event.ends[at] != 0ULL) && (now_ms >= s_event.ends[at]);
        s_event.names[at][0] = ends ? '\0' : s_event.names[at][0];
        s_event.ends[at] = ends ? 0ULL : s_event.ends[at];
        faded |= ends;
    }
    return faded;
}

static unsigned long long skeleton_editor_event_deadline(void)
{
    unsigned long long soonest = 0ULL;
    for (unsigned int at = 0u; at < R2D_SKELETON_EVENT_NAMES; at += 1u)
    {
        const unsigned long long end = s_event.ends[at];
        soonest = ((end != 0ULL) && ((soonest == 0ULL) || (end < soonest))) ? end : soonest;
    }
    return soonest;
}

// The Favor slider of the Graph, as Spine gives it. A drag of the slider moves the selected
// keys of the curves on show. The middle of the slider keeps the values of the keys. Each end gives each key a value
// of the mode of the slider, and a place past an end goes further, as an overshoot.
//
// Favor, Blend and Shift move the keys of a curve toward the key before them at the left end. They move them toward the
// key after them at the right end. Each other mode gives one target. The right end puts each key on its target, and
// the left end moves each key away from its target by the same amount.
//
// The slider keeps the values of the keys at its middle across drags. A press over other keys, or over keys that an
// edit moved, takes the values of the keys again, with the slider at its middle. The heart does the same at a press.
// Each drag is one step of undo.
//
// A drag with no selection keys each curve on show at the frame on show first, as Key shown does. The new keys are
// then the selection, and the keys and the drag are one step of undo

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

static FavorSlider s_favor;

// The selected keys of each curve on show put into the slider at their values now, with their ends for its mode. A
// deform has no value to set, and stays out
static void favor_based(void)
{
    const SkeletonEditor *const editor = &s_skeleton_editor;
    FavorSlider *const favor = &s_favor;
    favor->count = EMBED_CALL(r2d_skeleton_favor_keys.keyed, R2dSkeletonFavorKeysCfg, .rows = editor->graph,
                              .rows_count = editor->graph_rows, .keys = editor->graph_keys,
                              .store = s_graph_store.held ? &s_graph_store.curves : NULL, .mode = favor->mode,
                              .keys_out = favor->keys, .owner = g_skeleton_owner);
    favor->place = 0.0f;
    favor->based = favor->count != 0u;
}

// the keys of the curves on show at the frame on show put into the selection
static void favor_shown_selected(void)
{
    SkeletonEditor *const editor = &s_skeleton_editor;
    editor->selections =
        EMBED_CALL(r2d_skeleton_plot.lines, R2dSkeletonPlotCfg, .rows = editor->graph, .rows_count = editor->graph_rows,
                   .keys = editor->graph_keys, .frame = skeleton_editor_frames(), .lines_out = editor->selection);
    skeleton_editor_selection_sorted();
}

int r2d_skeleton_favor_grabbed(const R2dSkeletonEditorCfg *args)
{
    (void)args;
    const SkeletonEditor *const editor = &s_skeleton_editor;
    FavorSlider *const favor = &s_favor;
    favor->held = 0;
    // with no selection the keys of Key shown begin the step of undo of the drag, and the moves add to it
    const int keyed = (editor->selections == 0u) && skeleton_editor_key_shown(VIEW_DRAG_BEGUN);
    if (keyed)
    {
        favor_shown_selected();
    }
    favor->written = keyed;
    if (!favor->based || !EMBED_CALL(r2d_skeleton_favor_keys.matched, R2dSkeletonFavorKeysCfg, .rows = editor->graph,
                                     .rows_count = editor->graph_rows, .keys = editor->graph_keys,
                                     .favor_read = favor->keys, .count = favor->count, .place = favor->place))
    {
        favor_based();
    }
    if ((favor->count == 0u) || !skeleton_editor_keys_taken())
    {
        return 0;
    }
    const R2dSkeletonTake *const take = skeleton_editor_keys_take();
    if (!EMBED_CALL(r2d_skeleton_favor_keys.taken, R2dSkeletonFavorKeysCfg, .take_read = take, .favor = favor->keys,
                    .count = favor->count))
    {
        favor->based = 0;
        return 0;
    }
    favor->length = take->length;
    favor->held = 1;
    return 1;
}

int r2d_skeleton_favor_moved(const R2dSkeletonEditorCfg *args)
{
    FavorSlider *const favor = &s_favor;
    if (!favor->held || (args->x == favor->place))
    {
        return 0;
    }
    R2dSkeletonTake *const take = skeleton_editor_keys_take();
    take->length = favor->length;
    const int put = EMBED_CALL(r2d_skeleton_favor_keys.put, R2dSkeletonFavorKeysCfg, .take = take,
                               .favor_read = favor->keys, .count = favor->count, .place = args->x);
    const int written = put && skeleton_editor_keys_written(REDDO2D_DOPESHEET_MOVED, 0.0,
                                                            favor->written ? VIEW_DRAG_MOVED : VIEW_DRAG_BEGUN);
    favor->place = written ? args->x : favor->place;
    favor->written = favor->written || written;
    return written;
}

void r2d_skeleton_favor_moded(const R2dSkeletonEditorCfg *args)
{
    if (args->at < R2D_SKELETON_FAVOR_MODES)
    {
        s_favor.mode = args->at;
        s_favor.based = 0;
        s_favor.place = 0.0f;
    }
}

void r2d_skeleton_favor_centered(const R2dSkeletonEditorCfg *args)
{
    (void)args;
    s_favor.based = 0;
    s_favor.place = 0.0f;
}

static int skeleton_editor_favor_held(void)
{
    return s_favor.held;
}

static void skeleton_editor_favor_released(void)
{
    s_favor.held = 0;
    s_favor.written = 0;
}

static unsigned int skeleton_editor_favor_mode(void)
{
    return s_favor.mode;
}

static float skeleton_editor_favor_place(void)
{
    return s_favor.based ? s_favor.place : 0.0f;
}

// The fields of the bar of the Dopesheet and the loop range, as Spine gives them. The frame
// field shows the frame on show. The boxes of Loop Start and End show the ends of the loop range, and each is empty
// while the range has no such end.
//
// A press on a field opens it with its number selected. A digit goes over the selection, or after the digits. Backspace
// erases, Enter or Tab puts the number, and Escape closes the field with no change. An empty box clears its end.
// The number fields of the transform tools open and take text in the same way (skeleton_editor.c). So does the
// field of Length of a bone (skeleton_editor.c).
//
// Loop Start and End set their end to the frame on show, and a second press clears it. While the range has both ends
// and Repeat is on, a playback stays inside the range. The range is not part of the text

// the bytes that a field of the bar takes, and those that a field of a transform tool takes
#define FIELD_DIGITS "0123456789"
#define FIELD_NUMBERS "0123456789+-*/."
// the bytes that no text of an event takes, as a quoted word of the grammar has no escape
#define FIELD_UNWORDED "\"\r\n\t"
// the bytes that no name of a thing takes, as a statement would end the name there
#define FIELD_UNNAMED "\" \t\r\n(),"
// the share of a step of Length while Shift is down
#define FIELD_FINE 0.1f

// the bytes of a frame, which can stand between two frames
#define FIELD_FRAMES "0123456789."

// the number that the field `field` shows, REDDO2D_NONE for an end that the loop range does not hold
static unsigned int field_number(unsigned int field)
{
    const SkeletonEditor *const editor = &s_skeleton_editor;
    const unsigned int ends[R2D_SKELETON_FIELDS] = {editor->at, editor->loop_ends[0], editor->loop_ends[1]};
    return ends[(field < R2D_SKELETON_FIELDS) ? field : 0u];
}

// 1 where the field `field` is one of Slot Color, and 1 where it has hex digits
static int field_tinted(unsigned int field)
{
    return (field >= R2D_SKELETON_FIELD_TINT) && (field < R2D_SKELETON_FIELD_EVENT);
}

static int field_hexed(unsigned int field)
{
    return (field == R2D_SKELETON_FIELD_COLOR) || (field == (R2D_SKELETON_FIELD_TINT + R2D_SKELETON_TINT_HEX));
}

// 1 where the field `field` is one of an event
static int field_evented(unsigned int field)
{
    return (field >= R2D_SKELETON_FIELD_EVENT) && (field < R2D_SKELETON_FIELD_CONSTRAINT);
}

// 1 where the field `field` is one of a constraint
static int field_constrained(unsigned int field)
{
    return (field >= R2D_SKELETON_FIELD_CONSTRAINT) && (field < R2D_SKELETON_FIELD_EXPORT);
}

// 1 where the field `field` is one of the Export pane
static int field_exported(unsigned int field)
{
    return (field >= R2D_SKELETON_FIELD_EXPORT) && (field < R2D_SKELETON_FIELD_SLIDER);
}

// The text of the field `field` of the Export pane. A text that has no room in a field gives NULL
static const char *field_export_text(unsigned int field)
{
    const char *const text =
        EMBED_CALL(r2d_skeleton_exporter.text, R2dSkeletonExporterCfg, .at = field - R2D_SKELETON_FIELD_EXPORT);
    const int fits = (text != NULL) && (EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = text, .cap = REDDO2D_ART_PATH) <
                                        R2D_SKELETON_FIELD_LONG);
    return fits ? text : NULL;
}

// the typed text of the open field put into the settings of the Export pane
static void field_export_put(void)
{
    const SkeletonEditor *const editor = &s_skeleton_editor;
    EMBED_CALL(r2d_skeleton_exporter.typed, R2dSkeletonExporterCfg, .at = editor->field - R2D_SKELETON_FIELD_EXPORT,
               .text = editor->field_text, .length = editor->field_length);
}

// 1 where the field `field` is the number of a slider of a floating pane
static int field_slides(unsigned int field)
{
    return field >= R2D_SKELETON_FIELD_SLIDER;
}

// 1 where the field `field` is Find or Replace of the pane of Find and replace
static int field_replaces(unsigned int field)
{
    return (field == R2D_SKELETON_FIELD_FIND) || (field == R2D_SKELETON_FIELD_REPLACE);
}

// 1 where the field `field` has a text of an event, a text to find or to put, or the name of Rename. Each but the last
// takes each byte but a quote and a control byte
static int field_worded(unsigned int field)
{
    return (field == R2D_SKELETON_FIELD_RENAME) || (field == R2D_SKELETON_FIELD_SEARCH) || field_replaces(field) ||
           field_exported(field) || (field == (R2D_SKELETON_FIELD_EVENT + R2D_SKELETON_EVENT_STRING)) ||
           (field == (R2D_SKELETON_FIELD_EVENT + R2D_SKELETON_EVENT_AUDIO)) ||
           (field_constrained(field) && skeleton_editor_files_offered());
}

// the field `field` of a transform tool opened with its number selected, where the toolbar shows it
static void field_value_opened(unsigned int field)
{
    SkeletonEditor *const editor = &s_skeleton_editor;
    const char *text = NULL;
    if (field == R2D_SKELETON_FIELD_COLOR)
    {
        text = skeleton_editor_bone_color_text();
    }
    else if (field == R2D_SKELETON_FIELD_LENGTH)
    {
        text = skeleton_editor_bone_length_text();
    }
    else if (field == R2D_SKELETON_FIELD_SPLIT)
    {
        text = skeleton_editor_split_text();
    }
    else if (field == R2D_SKELETON_FIELD_RENAME)
    {
        text = skeleton_editor_tree_name_text();
    }
    else if (field == R2D_SKELETON_FIELD_SEARCH)
    {
        text = editor->search_text;
    }
    else if (field_replaces(field))
    {
        text = skeleton_editor_replace_text(field);
    }
    else if (field_tinted(field))
    {
        text = skeleton_editor_tint_text(field - R2D_SKELETON_FIELD_TINT);
    }
    else if (field_evented(field))
    {
        text = skeleton_editor_event_text(field - R2D_SKELETON_FIELD_EVENT);
    }
    else if (field_constrained(field))
    {
        text = skeleton_editor_constraint_text(field - R2D_SKELETON_FIELD_CONSTRAINT);
    }
    else if (field_exported(field))
    {
        text = field_export_text(field);
    }
    else if (field_slides(field))
    {
        text = skeleton_editor_slider_text(field - R2D_SKELETON_FIELD_SLIDER);
    }
    else
    {
        text = skeleton_editor_value_text(field - R2D_SKELETON_FIELD_VALUES);
    }
    editor->field_open = text != NULL;
    if (text != NULL)
    {
        editor->field = field;
        // the text is shorter than R2D_SKELETON_FIELD_LONG, far inside an unsigned int
        editor->field_length =
            (unsigned int)EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = text, .cap = R2D_SKELETON_FIELD_LONG);
        EMBED_CALL(cellul.copy, CatenaFinitaCfg, .dst = editor->field_text, .src = text,
                   .cap = R2D_SKELETON_FIELD_LONG);
        editor->field_selected = 1;
    }
}

void r2d_skeleton_field_opened(const R2dSkeletonEditorCfg *args)
{
    SkeletonEditor *const editor = &s_skeleton_editor;
    if (args->at >= R2D_SKELETON_FIELD_VALUES)
    {
        field_value_opened(args->at);
        return;
    }
    if (editor->mode != R2D_SKELETON_EDITOR_ANIMATE)
    {
        return;
    }
    const unsigned int number = field_number(args->at);
    VerbaLinea line = {editor->field_text, sizeof(editor->field_text), 0u, NULL, NULL, 0u};
    if (number != REDDO2D_NONE)
    {
        const unsigned int part = (args->at == R2D_SKELETON_FIELD_FRAME) ? skeleton_editor_part() : 0u;
        r2d_skeleton_frames_put(&line, number, part);
    }
    editor->field = args->at;
    editor->field_open = 1;
    // a frame has a few digits at most, far inside an unsigned int
    editor->field_length = (unsigned int)line.at;
    editor->field_selected = 1;
}

int r2d_skeleton_field_typed(const R2dSkeletonEditorCfg *args)
{
    SkeletonEditor *const editor = &s_skeleton_editor;
    if (!editor->field_open)
    {
        return 0;
    }
    // the number of bones of Split and a number of Slot Color have digits alone, as a frame has
    const int valued = (editor->field >= R2D_SKELETON_FIELD_VALUES) && (editor->field != R2D_SKELETON_FIELD_SPLIT) &&
                       !field_tinted(editor->field);
    const int colored = field_hexed(editor->field);
    const unsigned int numbers = valued ? (R2D_SKELETON_FIELD_BYTES - 1u) : R2D_SKELETON_FIELD_DIGITS;
    // a color has its own count of digits
    const int worded = field_worded(editor->field);
    const unsigned int hexed = field_tinted(editor->field) ? COLOR_DIGITS_ALPHA : skeleton_editor_bone_color_digits();
    const unsigned int kinds = colored ? hexed : numbers;
    const unsigned int room = worded ? (R2D_SKELETON_FIELD_LONG - 1u) : kinds;
    const char *const whole = (editor->field == R2D_SKELETON_FIELD_FRAME) ? FIELD_FRAMES : FIELD_DIGITS;
    const char *const taken = colored ? R2D_SKELETON_COLOR_DIGITS : (valued ? FIELD_NUMBERS : whole);
    const char *const refused = (editor->field == R2D_SKELETON_FIELD_RENAME) ? FIELD_UNNAMED : FIELD_UNWORDED;
    const unsigned long long digits =
        worded ? cellul.span_not(&(CatenaFinitaCfg){.src = args->text, .cap = args->length, .other = refused})
               : cellul.span(&(CatenaFinitaCfg){.src = args->text, .cap = args->length, .other = taken});
    const unsigned int kept = editor->field_selected ? 0u : editor->field_length;
    // a typed text of digits that has no room or holds another byte changes nothing
    if ((digits != args->length) || (args->length > (unsigned long long)(room - kept)))
    {
        return 1;
    }
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = editor->field_text + kept, .src = args->text, .bytes = args->length);
    // the digits are fewer than R2D_SKELETON_FIELD_BYTES, far inside an unsigned int
    editor->field_length = kept + (unsigned int)args->length;
    editor->field_selected = 0;
    tree_search_typed();
    skeleton_editor_replace_typed();
    return 1;
}

// The number of the open field put. The frame field shows its frame, and a box sets its end of the loop range, or
// clears it where it is empty. Each end is the last frame at most. A field of a transform tool puts its value. 1 where
// a value changed
static int field_put(void)
{
    SkeletonEditor *const editor = &s_skeleton_editor;
    const unsigned int field = editor->field;
    editor->field_open = 0;
    editor->field_text[editor->field_length] = '\0';
    if (field == R2D_SKELETON_FIELD_COLOR)
    {
        return skeleton_editor_bone_color_typed(editor->field_text, editor->field_length);
    }
    if (field == R2D_SKELETON_FIELD_SPLIT)
    {
        skeleton_editor_split_typed(editor->field_text, editor->field_length);
        return 0;
    }
    if (field == R2D_SKELETON_FIELD_RENAME)
    {
        skeleton_editor_tree_name_typed(editor->field_text);
        return 0;
    }
    if ((field == R2D_SKELETON_FIELD_SEARCH) || field_replaces(field))
    {
        // each typed character is in the search and in the pane
        return 0;
    }
    if (field == R2D_SKELETON_FIELD_LENGTH)
    {
        return skeleton_editor_bone_length_typed(editor->field_text, editor->field_length);
    }
    if (field_tinted(field))
    {
        return skeleton_editor_tint_typed(field - R2D_SKELETON_FIELD_TINT, editor->field_text, editor->field_length);
    }
    if (field_evented(field))
    {
        return skeleton_editor_event_typed(field - R2D_SKELETON_FIELD_EVENT, editor->field_text, editor->field_length);
    }
    if (field_constrained(field))
    {
        return skeleton_editor_constraint_typed(field - R2D_SKELETON_FIELD_CONSTRAINT, editor->field_text,
                                                editor->field_length);
    }
    if (field_exported(field))
    {
        field_export_put();
        return 0;
    }
    if (field_slides(field))
    {
        return skeleton_editor_slider_typed(field - R2D_SKELETON_FIELD_SLIDER, editor->field_text,
                                            editor->field_length);
    }
    if (field >= R2D_SKELETON_FIELD_VALUES)
    {
        return skeleton_editor_value_typed(field - R2D_SKELETON_FIELD_VALUES, editor->field_text, editor->field_length);
    }
    if (editor->span.frames == 0u)
    {
        return 0;
    }
    const unsigned long long asked = cellul.to_ulong(&(TransfiguroCfg){.src = editor->field_text});
    const unsigned int last = editor->span.frames - 1u;
    // the number is the last frame at most, inside an unsigned int
    const unsigned int frame = (asked < (unsigned long long)last) ? (unsigned int)asked : last;
    if (field == R2D_SKELETON_FIELD_FRAME)
    {
        char act = '=';
        float typed = 0.0f;
        if (EMBED_CALL(r2d_skeleton_number.read, R2dSkeletonNumberCfg, .text = editor->field_text,
                       .length = editor->field_length, .act_out = &act, .number_out = &typed))
        {
            const float most = arith_min_f32(typed, (float)R2D_SKELETON_FRAMES_MOST);
            // the parts of the last frame of the timeline are far inside an unsigned int
            const unsigned int place = (unsigned int)arith_round_f32(most * (float)REDDO2D_DOPESHEET_PARTS);
            position_put(place / REDDO2D_DOPESHEET_PARTS, place % REDDO2D_DOPESHEET_PARTS);
        }
        return 0;
    }
    editor->loop_ends[field - R2D_SKELETON_FIELD_START] = (editor->field_length != 0u) ? frame : REDDO2D_NONE;
    return 0;
}

// The key `name` as a step of the open field of a transform tool: up adds one step, down takes one, and Shift makes it
// smaller. The field shows the new value, whole as the selection. 1 where the value changed
static int field_stepped(const char *name)
{
    static const char *const s_steps[4] = {"Up", "Down", "Shift+Up", "Shift+Down"};
    const unsigned int field = s_skeleton_editor.field;
    int changed = 0;
    // the digits of a color and a text have no step
    const int steps_on = (field >= R2D_SKELETON_FIELD_VALUES) && !field_hexed(field) && !field_worded(field);
    for (unsigned int at = 0u; steps_on && (at < 4u); at += 1u)
    {
        if (cellul.eq(&(CatenaFinitaCfg){.src = name, .other = s_steps[at], .cap = 16ULL}))
        {
            const float steps = ((at % 2u) == 0u) ? 1.0f : -1.0f;
            const int fine = at >= 2u;
            if (field == R2D_SKELETON_FIELD_SPLIT)
            {
                skeleton_editor_split_stepped(steps > 0.0f);
                field_value_opened(field);
                continue;
            }
            const float share = fine ? (steps * FIELD_FINE) : steps;
            if (field_tinted(field))
            {
                changed = skeleton_editor_tint_stepped(field - R2D_SKELETON_FIELD_TINT, steps);
            }
            else if (field_evented(field))
            {
                changed = skeleton_editor_event_stepped(field - R2D_SKELETON_FIELD_EVENT, share);
            }
            else if (field_constrained(field))
            {
                changed = skeleton_editor_constraint_stepped(field - R2D_SKELETON_FIELD_CONSTRAINT, share);
            }
            else if (field_slides(field))
            {
                changed = skeleton_editor_slider_stepped(field - R2D_SKELETON_FIELD_SLIDER, share);
            }
            else
            {
                changed = (field == R2D_SKELETON_FIELD_LENGTH)
                              ? skeleton_editor_bone_length_stepped(share)
                              : skeleton_editor_value_stepped(field - R2D_SKELETON_FIELD_VALUES, steps, fine);
            }
            field_value_opened(field);
        }
    }
    return changed;
}

int r2d_skeleton_field_key(const R2dSkeletonEditorCfg *args)
{
    SkeletonEditor *const editor = &s_skeleton_editor;
    if (!editor->field_open)
    {
        return 0;
    }
    const int erases = cellul.eq(&(CatenaFinitaCfg){.src = args->name, .other = "Backspace", .cap = 16ULL});
    const int puts = cellul.eq(&(CatenaFinitaCfg){.src = args->name, .other = "Enter", .cap = 16ULL}) ||
                     cellul.eq(&(CatenaFinitaCfg){.src = args->name, .other = "Tab", .cap = 16ULL});
    if (cellul.eq(&(CatenaFinitaCfg){.src = args->name, .other = "Escape", .cap = 16ULL}))
    {
        editor->field_open = 0;
    }
    if (erases)
    {
        const unsigned int held = editor->field_selected ? 0u : editor->field_length;
        unsigned int left = held - (held != 0u);
        // a character of a text has 4 bytes at most, and each byte after its first begins with the bits 10
        for (unsigned int at = 0u; (at < 3u) && (left != 0u); at += 1u)
        {
            // a byte read with no sign
            left -= (unsigned int)(((unsigned char)editor->field_text[left] & 0xC0u) == 0x80u);
        }
        editor->field_length = left;
        editor->field_selected = 0;
        tree_search_typed();
        skeleton_editor_replace_typed();
    }
    const int changed = puts ? field_put() : field_stepped(args->name);
    return changed ? 2 : 1;
}

void r2d_skeleton_field_closed(const R2dSkeletonEditorCfg *args)
{
    (void)args;
    SkeletonEditor *const editor = &s_skeleton_editor;
    if (editor->field_open && (editor->field == R2D_SKELETON_FIELD_RENAME))
    {
        // a press on an option of the pane keeps the typed name
        editor->field_text[editor->field_length] = '\0';
        skeleton_editor_tree_name_typed(editor->field_text);
    }
    if (editor->field_open && field_exported(editor->field))
    {
        // a press on Export takes the typed text too
        field_export_put();
    }
    editor->field_open = 0;
}

void r2d_skeleton_loop_set(const R2dSkeletonEditorCfg *args)
{
    SkeletonEditor *const editor = &s_skeleton_editor;
    if ((args->at > 1u) || (editor->mode != R2D_SKELETON_EDITOR_ANIMATE) || (editor->span.frames == 0u))
    {
        return;
    }
    unsigned int *const end = &editor->loop_ends[args->at];
    *end = (*end == REDDO2D_NONE) ? editor->at : REDDO2D_NONE;
}

static int skeleton_editor_loop_range(unsigned int *start_out, unsigned int *end_out)
{
    const SkeletonEditor *const editor = &s_skeleton_editor;
    const unsigned int last = (editor->span.frames != 0u) ? (editor->span.frames - 1u) : 0u;
    const unsigned int start = editor->loop_ends[0];
    const unsigned int end = editor->loop_ends[1];
    const int set = (start != REDDO2D_NONE) && (end != REDDO2D_NONE) && (start < end) && (end <= last);
    *start_out = set ? start : 0u;
    *end_out = set ? end : last;
    return set;
}

// The filters of the Graph and of the Dopesheet, as Spine has them. Each view at the foot
// has its own mask, and the menu and the buttons act on the view on show. Each curve has the bit of its filter, or no
// bit, and then it shows at all times. While the filters are on, the Graph shows a curve only where the mask holds its
// bit. The Dopesheet shows the keys of a timeline where the mask holds the bit of one of its curves.
//
// Current tool adds the bits of the bone transform of the tool of the main toolbar. A press on a filter picks it
// alone, and with Ctrl or Shift it turns the filter in the mask. Reset puts each filter in the mask.
//
// The editor keeps the bits that the mask leaves out, so that the mask of a new editor holds each filter

static unsigned int skeleton_editor_filter_mask(unsigned int foot)
{
    // the view at the foot is 0 or 1, and the mask keeps it inside the table
    return R2D_SKELETON_FILTER_ALL & ~s_skeleton_editor.filter_out[foot & 1u];
}

// the filters of the view `foot` at the foot, with the tool of the main toolbar
static R2dSkeletonFilter skeleton_editor_filter_read(unsigned int foot)
{
    return (R2dSkeletonFilter){.on = s_skeleton_editor.filtering[foot & 1u],
                               .mask = skeleton_editor_filter_mask(foot),
                               .tool = s_skeleton_editor.tool};
}

unsigned int r2d_skeleton_filter_bits(const R2dSkeletonEditorCfg *args)
{
    return EMBED_CALL(r2d_skeleton_filter_row.bits, R2dSkeletonFilterRowCfg, .at = args->at);
}

static int skeleton_editor_filter_passed(const Reddo2dSkeleton *skeleton, const Reddo2dDopesheetRow *sheet,
                                         unsigned int value, unsigned int foot)
{
    return EMBED_CALL(r2d_skeleton_filter_row.passed, R2dSkeletonFilterRowCfg, .skeleton_read = skeleton,
                      .sheet = sheet, .value = value, .filter = skeleton_editor_filter_read(foot));
}

void r2d_skeleton_filter_opened(const R2dSkeletonEditorCfg *args)
{
    (void)args;
    s_skeleton_editor.filter_open = !s_skeleton_editor.filter_open;
}

void r2d_skeleton_filter_closed(const R2dSkeletonEditorCfg *args)
{
    (void)args;
    s_skeleton_editor.filter_open = 0;
}

void r2d_skeleton_filter_picked(const R2dSkeletonEditorCfg *args)
{
    SkeletonEditor *const editor = &s_skeleton_editor;
    const unsigned int bits = EMBED_CALL(r2d_skeleton_filter_bits, R2dSkeletonEditorCfg, .at = args->at);
    if (bits == 0u)
    {
        return;
    }
    // Ctrl or Shift turns the filter: it leaves where the mask holds each of its bits, and else it joins
    const unsigned int foot = skeleton_editor_foot();
    const unsigned int mask = skeleton_editor_filter_mask(foot);
    const unsigned int whole = ((mask & bits) == bits) ? (mask & ~bits) : (mask | bits);
    editor->filter_out[foot] = R2D_SKELETON_FILTER_ALL & ~(args->adds ? whole : bits);
    editor->filtering[foot] = 1;
    skeleton_editor_foot_read();
}

void r2d_skeleton_filter_turned(const R2dSkeletonEditorCfg *args)
{
    (void)args;
    const unsigned int foot = skeleton_editor_foot();
    s_skeleton_editor.filtering[foot] = !s_skeleton_editor.filtering[foot];
    skeleton_editor_foot_read();
}

void r2d_skeleton_filter_reset(const R2dSkeletonEditorCfg *args)
{
    (void)args;
    s_skeleton_editor.filter_out[skeleton_editor_foot()] = 0u;
    skeleton_editor_foot_read();
}

// The arrows of the tree (skeleton_tree_fold.h). The table of the editor holds each row, and `tree_seen` lists the rows
// on show

static R2dSkeletonFolds skeleton_editor_folds_taken(void)
{
    const SkeletonEditor *const editor = &s_skeleton_editor;
    return EMBED_CALL(r2d_skeleton_tree_fold.taken, R2dSkeletonTreeFoldCfg, .rows_read = editor->tree,
                      .count = editor->rows, .owner = g_skeleton_owner);
}

static unsigned int tree_filter_bits(void)
{
    return s_skeleton_editor.tree_filtering ? s_skeleton_editor.tree_filter_out : 0u;
}

// 1 where the filters take out each node that does not match the text of the search
static int tree_search_filters(void)
{
    const SkeletonEditor *const editor = &s_skeleton_editor;
    return editor->tree_filtering && editor->search_filters && (editor->search_length != 0ULL) && !editor->search_wrong;
}

// the rows that the filters leave, and those of them on show listed again
static void fold_seen_listed(void)
{
    SkeletonEditor *const editor = &s_skeleton_editor;
    const unsigned int bits = tree_filter_bits();
    EMBED_CALL(r2d_skeleton_tree_fold.filtered, R2dSkeletonTreeFoldCfg, .rows_out = editor->tree, .count = editor->rows,
               .places_read = editor->tree_places, .bits = bits, .matching = tree_search_filters());
    editor->seen = EMBED_CALL(r2d_skeleton_tree_fold.listed, R2dSkeletonTreeFoldCfg, .rows_read = editor->tree,
                              .count = editor->rows, .places_read = editor->tree_places, .bits = bits,
                              .seen_out = editor->tree_seen);
}

// The place of the row `row` among the rows on show. A row that is not on show has the place of the next row after it
static unsigned int fold_place(unsigned int row)
{
    const SkeletonEditor *const editor = &s_skeleton_editor;
    unsigned int place = 0u;
    while ((place < editor->seen) && (editor->tree_seen[place] != row))
    {
        place += 1u;
    }
    if (place < editor->seen)
    {
        return place;
    }
    place = 0u;
    while ((place < editor->seen) && (editor->tree_seen[place] < row))
    {
        place += 1u;
    }
    return place;
}

void r2d_skeleton_tree_filter_opened(const R2dSkeletonEditorCfg *args)
{
    s_skeleton_editor.tree_filter_open = args->on != 0;
}

void r2d_skeleton_tree_filter_picked(const R2dSkeletonEditorCfg *args)
{
    SkeletonEditor *const editor = &s_skeleton_editor;
    const unsigned int bits = args->at & R2D_SKELETON_TREE_FILTER_ALL;
    const unsigned int shows = R2D_SKELETON_TREE_FILTER_ALL & ~editor->tree_filter_out;
    const unsigned int whole = ((shows & bits) == bits) ? (shows & ~bits) : (shows | bits);
    editor->tree_filter_out = R2D_SKELETON_TREE_FILTER_ALL & ~(args->adds ? whole : bits);
    editor->tree_filtering = 1;
    fold_seen_listed();
}

void r2d_skeleton_tree_filter_pressed(const R2dSkeletonEditorCfg *args)
{
    SkeletonEditor *const editor = &s_skeleton_editor;
    const unsigned int bits = args->at & R2D_SKELETON_TREE_FILTER_ALL;
    const unsigned int shows = R2D_SKELETON_TREE_FILTER_ALL & ~tree_filter_bits();
    editor->tree_filter_out =
        R2D_SKELETON_TREE_FILTER_ALL & ~(((shows & bits) != 0u) ? (shows & ~bits) : (shows | bits));
    editor->tree_filtering = 1;
    fold_seen_listed();
}

void r2d_skeleton_tree_filter_turned(const R2dSkeletonEditorCfg *args)
{
    (void)args;
    s_skeleton_editor.tree_filtering = !s_skeleton_editor.tree_filtering;
    fold_seen_listed();
}

void r2d_skeleton_tree_filter_reset(const R2dSkeletonEditorCfg *args)
{
    (void)args;
    s_skeleton_editor.tree_filter_out = 0u;
    s_skeleton_editor.search_filters = 0;
    fold_seen_listed();
}

// Each closed row over a match opened, where the filters show the matches alone
static void tree_matches_opened(void)
{
    SkeletonEditor *const editor = &s_skeleton_editor;
    // for each depth, 1 where a row at it or under it matches, between here and the last row over it
    unsigned int below[R2D_SKELETON_EDITOR_TREE_DEEPEST + 2u] = {0u};
    for (unsigned int at = tree_search_filters() ? editor->rows : 0u; at > 0u; at -= 1u)
    {
        R2dSkeletonTreeRow *const row = &editor->tree[at - 1u];
        const unsigned int depth =
            (row->depth <= R2D_SKELETON_EDITOR_TREE_DEEPEST) ? row->depth : R2D_SKELETON_EDITOR_TREE_DEEPEST;
        row->closed &= below[depth + 1u] ^ 1u;
        below[depth] |= below[depth + 1u] | row->matched;
        below[depth + 1u] = 0u;
    }
}

void r2d_skeleton_tree_filter_searched(const R2dSkeletonEditorCfg *args)
{
    (void)args;
    SkeletonEditor *const editor = &s_skeleton_editor;
    editor->search_filters = !(editor->tree_filtering && editor->search_filters);
    editor->tree_filtering |= editor->search_filters;
    tree_matches_opened();
    fold_seen_listed();
}

// The text search of the tree, as Spine has it. The text matches a part of a name without case. `*` in it is any
// characters and `?` is any one character, and `\` before one of them, before `/` or before itself takes the character
// itself. A text with `/` at both ends is a regular expression. A group and a row of Draw Order never match

// the rows of the tree searched for the text of the search, with the matches put into the rows
static void tree_searched(void)
{
    SkeletonEditor *const editor = &s_skeleton_editor;
    const size_t room = ((size_t)editor->rows + 1u) * sizeof(unsigned int);
    unsigned int *const matched = g_platform_guard->temporary_buf_alloc(room, g_skeleton_owner);
    // a pool with no room gives no match
    const int reads = (matched == NULL) ||
                      EMBED_CALL(r2d_skeleton_tree_search.matched, R2dSkeletonTreeSearchCfg, .rows_read = editor->tree,
                                 .rows = editor->rows, .text = editor->search_text, .length = editor->search_length,
                                 .matched_out = matched, .owner = g_skeleton_owner);
    editor->search_wrong = !reads;
    for (unsigned int at = 0u; at < editor->rows; at += 1u)
    {
        editor->tree[at].matched = (matched != NULL) ? matched[at] : 0u;
    }
    if (matched != NULL)
    {
        g_platform_guard->buf_release(matched, g_skeleton_owner);
    }
}

static void tree_search_typed(void)
{
    SkeletonEditor *const editor = &s_skeleton_editor;
    if (editor->field != R2D_SKELETON_FIELD_SEARCH)
    {
        return;
    }
    // the text of a field is shorter than its room
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = editor->search_text, .src = editor->field_text,
               .bytes = editor->field_length);
    editor->search_text[editor->field_length] = '\0';
    editor->search_length = editor->field_length;
    tree_searched();
    tree_matches_opened();
    fold_seen_listed();
}

void r2d_skeleton_search_cleared(const R2dSkeletonEditorCfg *args)
{
    (void)args;
    SkeletonEditor *const editor = &s_skeleton_editor;
    editor->field_open = editor->field_open && (editor->field != R2D_SKELETON_FIELD_SEARCH);
    editor->search_text[0] = '\0';
    editor->search_length = 0ULL;
    tree_searched();
    fold_seen_listed();
}

unsigned int r2d_skeleton_search_stepped(const R2dSkeletonEditorCfg *args)
{
    const SkeletonEditor *const editor = &s_skeleton_editor;
    return EMBED_CALL(r2d_skeleton_tree_search.stepped, R2dSkeletonTreeSearchCfg, .rows_read = editor->tree,
                      .rows = editor->rows, .at = tree_row_one(), .forward = args->on);
}

static void skeleton_editor_folds_put(const R2dSkeletonFolds *folds)
{
    SkeletonEditor *const editor = &s_skeleton_editor;
    EMBED_CALL(r2d_skeleton_tree_fold.put, R2dSkeletonTreeFoldCfg, .rows_out = editor->tree, .count = editor->rows,
               .folds = folds, .stays = (s_rows_staying != 0u) && (s_rows_staying == editor->rows));
    fold_seen_listed();
}

void r2d_skeleton_fold_turned(const R2dSkeletonEditorCfg *args)
{
    SkeletonEditor *const editor = &s_skeleton_editor;
    if ((args->at >= editor->rows) || (editor->tree[args->at].parent == 0u))
    {
        return;
    }
    const unsigned int closed = (editor->tree[args->at].closed == 0u) ? 1u : 0u;
    const unsigned int depth = editor->tree[args->at].depth;
    editor->tree[args->at].closed = closed;
    for (unsigned int at = args->at + 1u; args->every && (at < editor->rows) && (editor->tree[at].depth > depth);
         at += 1u)
    {
        editor->tree[at].closed = editor->tree[at].parent & closed;
    }
    fold_seen_listed();
}

void r2d_skeleton_fold_put(const R2dSkeletonEditorCfg *args)
{
    SkeletonEditor *const editor = &s_skeleton_editor;
    const unsigned int closing = (args->on != 0) ? 1u : 0u;
    (void)skeleton_editor_tree_followed();
    skeleton_editor_picks_states();
    skeleton_editor_constraint_picks_states();
    const unsigned int lead = tree_row_one();
    const int among = tree_rows_among();
    unsigned int taken = (lead < editor->rows) ? 1u : 0u;
    for (unsigned int at = 0u; among && (at < editor->rows); at += 1u)
    {
        taken |= editor->tree[at].selected;
    }
    const int whole = args->every || (taken == 0u);
    // the depth of the row that takes the rows under it along, and a depth past each row for none
    unsigned int over = REDDO2D_NONE;
    for (unsigned int at = 0u; at < editor->rows; at += 1u)
    {
        R2dSkeletonTreeRow *const row = &editor->tree[at];
        over = (row->depth <= over) ? REDDO2D_NONE : over;
        const int chosen = whole || (at == lead) || (among && (row->selected != 0u));
        const int under = over != REDDO2D_NONE;
        const int stays = whole && (closing == 0u) && (row->kind == REDDO2D_TREE_SKIN);
        row->closed = ((chosen || under) && !stays) ? (row->parent & closing) : row->closed;
        over = (chosen && !under) ? row->depth : over;
    }
    fold_seen_listed();
}

unsigned int r2d_skeleton_fold_stepped(const R2dSkeletonEditorCfg *args)
{
    const SkeletonEditor *const editor = &s_skeleton_editor;
    const unsigned int lead = tree_row_one();
    if ((lead >= editor->rows) || (editor->seen == 0u))
    {
        return (editor->seen != 0u) ? editor->tree_seen[0] : REDDO2D_NONE;
    }
    // the count of the rows on show before the lead row. The row after them is the lead row, or it is not on show
    const unsigned int before = fold_place(lead);
    if (args->on == 0)
    {
        return (before != 0u) ? editor->tree_seen[before - 1u] : REDDO2D_NONE;
    }
    const int seen = (before < editor->seen) && (editor->tree_seen[before] == lead);
    const unsigned int after = before + (seen ? 1u : 0u);
    return (after < editor->seen) ? editor->tree_seen[after] : REDDO2D_NONE;
}

unsigned int r2d_skeleton_fold_revealed(const R2dSkeletonEditorCfg *args)
{
    SkeletonEditor *const editor = &s_skeleton_editor;
    const unsigned int row = tree_row_lined(R2D_SKELETON_TREE_KINDS_RECORDS, args->line);
    if (row >= editor->rows)
    {
        return REDDO2D_NONE;
    }
    // each row over it that is less deep than the last parent found is its next parent
    unsigned int depth = editor->tree[row].depth;
    for (unsigned int at = row; at > 0u; at -= 1u)
    {
        R2dSkeletonTreeRow *const over = &editor->tree[at - 1u];
        const int parent = over->depth < depth;
        over->closed = (parent && (over->out == 0u)) ? 0u : over->closed;
        depth = parent ? over->depth : depth;
    }
    fold_seen_listed();
    return (editor->tree[row].out == 0u) ? fold_place(row) : REDDO2D_NONE;
}

// The Graph of the skeleton editor, as Spine shows it beside the Dopesheet. The Graph shows
// the curves of the record whose statement or key holds the cursor of the text. With no such record, it shows the
// curves of each bone. Lock keeps the record on show, or each bone, while the cursor moves (skeleton_editor.c).
// Its rows are the overview, then each record, then each curve of each timeline of the record.
//
// A curve with a set dot shows in the plot. A new record sets the dot of each of its curves. With each bone on show,
// the dots of the first bone alone stay set where more than R2D_SKELETON_GRAPH_FEW bones show. The set dots stay as the
// whole name of their record and their mark. A dot thus keeps its state where the text moves its record.
//
// The Graph reads the text at each new sheet, at each change of the text, and at each move of the cursor to another
// line. The rows and the keys of the Dopesheet go first into temporary cells, and the curves into others. Then each
// goes into the tables of the editor at the frames of the skeleton, and the cells go back

// the mark of the curve `value_` of the timeline `timeline_`
#define GRAPH_MARK(timeline_, value_) (((timeline_) << 8u) | (value_))

// the line that the read of the view under way holds, and whether one is under way
static unsigned long long s_cursor_line;
static int s_cursor_held;

static void skeleton_editor_cursor_hold(int held)
{
    s_cursor_held = 0;
    s_cursor_line = held ? skeleton_editor_cursor_line() : 0ULL;
    s_cursor_held = held;
}

static unsigned long long skeleton_editor_cursor_line(void)
{
    if (s_cursor_held)
    {
        return s_cursor_line;
    }
    Position cursor = {0ULL, 0ULL};
    return EMBED_CALL(view_cursor_table.cursor, ViewCursorCfg, .key = s_skeleton_editor.key, .cursor = &cursor)
               ? (cursor.line + 1ULL)
               : 0ULL;
}

// the place among the set dots of the curve `mark` of the record `record`, R2D_SKELETON_GRAPH_SHOWN where none is
static unsigned int graph_shown_at(const char *record, unsigned int mark)
{
    const SkeletonEditor *const editor = &s_skeleton_editor;
    unsigned int found = R2D_SKELETON_GRAPH_SHOWN;
    for (unsigned int at = 0u; at < editor->shown_count; at += 1u)
    {
        const int same = (editor->shown_curves[at] == mark) &&
                         EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = editor->shown_records[at], .other = record,
                                    .cap = REDDO2D_CHAIN_BYTES);
        found = same ? at : found;
    }
    return found;
}

static void skeleton_editor_graph_dot_put(const R2dSkeletonGraphRow *row, int set)
{
    SkeletonEditor *const editor = &s_skeleton_editor;
    const unsigned int mark = GRAPH_MARK(row->timeline, row->value);
    const unsigned int at = graph_shown_at(row->record, mark);
    if (!set && (at != R2D_SKELETON_GRAPH_SHOWN))
    {
        // the last dot takes the place of the cleared one, and the order of the dots means nothing
        editor->shown_count -= 1u;
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = editor->shown_records[at],
                   .src = editor->shown_records[editor->shown_count], .bytes = REDDO2D_CHAIN_BYTES);
        editor->shown_curves[at] = editor->shown_curves[editor->shown_count];
    }
    if (set && (at == R2D_SKELETON_GRAPH_SHOWN) && (editor->shown_count < R2D_SKELETON_GRAPH_SHOWN))
    {
        EMBED_CALL(cellul.copy, CatenaFinitaCfg, .dst = editor->shown_records[editor->shown_count], .src = row->record,
                   .cap = REDDO2D_CHAIN_BYTES);
        editor->shown_curves[editor->shown_count] = mark;
        editor->shown_count += 1u;
    }
}

static void skeleton_editor_graph_dots_read(void)
{
    SkeletonEditor *const editor = &s_skeleton_editor;
    unsigned int record = 0u;
    for (unsigned int at = 0u; at < editor->graph_rows; at += 1u)
    {
        R2dSkeletonGraphRow *const row = &editor->graph[at];
        const int curve = row->kind == REDDO2D_DOPESHEET_TIMELINE;
        record = (row->kind == REDDO2D_DOPESHEET_RECORD) ? at : record;
        // a search gives a place, and the place of no dot is the room of the dots
        row->shown = curve ? (unsigned int)(graph_shown_at(row->record, GRAPH_MARK(row->timeline, row->value)) !=
                                            R2D_SKELETON_GRAPH_SHOWN)
                           : 0u;
        editor->graph[record].shown |= row->shown;
        editor->graph[0].shown |= row->shown;
    }
}

// The dots of a new record or of each bone turned on. Each curve of the record, or of each of a few bones, turns on.
// With more bones, the curves of the first bone alone turn on
static void graph_dots_begun(unsigned int records)
{
    SkeletonEditor *const editor = &s_skeleton_editor;
    editor->shown_count = 0u;
    unsigned int record = 0u;
    for (unsigned int at = 0u; at < editor->graph_rows; at += 1u)
    {
        const R2dSkeletonGraphRow *const row = &editor->graph[at];
        // a row of a record adds 1, and another row adds 0
        record += (unsigned int)(row->kind == REDDO2D_DOPESHEET_RECORD);
        const int set = !editor->graph_each || (records <= R2D_SKELETON_GRAPH_FEW) || (record == 1u);
        if ((row->kind == REDDO2D_DOPESHEET_TIMELINE) && set)
        {
            skeleton_editor_graph_dot_put(row, 1);
        }
    }
}

static void skeleton_editor_graph_selected(void)
{
    SkeletonEditor *const editor = &s_skeleton_editor;
    for (unsigned int at = 0u; at < editor->graph_key_count; at += 1u)
    {
        // a search gives 1 or 0
        editor->graph_keys[at].selected = (unsigned int)skeleton_editor_key_selected(editor->graph_keys[at].line);
    }
}

static void skeleton_editor_graph_made(const Reddo2dSkeleton *skeleton)
{
    SkeletonEditor *const editor = &s_skeleton_editor;
    editor->graph_rows = 0u;
    editor->graph_key_count = 0u;
    editor->graph_point_count = 0u;
    const int graph = (editor->tab == R2D_SKELETON_EDITOR_GRAPH) || skeleton_editor_synced();
    const unsigned int animation = graph ? skeleton_editor_animation_found(skeleton) : REDDO2D_NONE;
    if (animation == REDDO2D_NONE)
    {
        return;
    }
    editor->graph_line = skeleton_editor_cursor_line();
    // a lock keeps the record of its name, and each bone where no thing has the name now
    const unsigned int kept = (editor->graph_each || (editor->graph_record[0] == '\0'))
                                  ? REDDO2D_NONE
                                  : EMBED_CALL(reddo2d_skeleton.found, Reddo2dSkeletonCfg, .skeleton_read = skeleton,
                                               .name = editor->graph_record);
    const unsigned int target =
        editor->locked[R2D_SKELETON_EDITOR_GRAPH]
            ? kept
            : EMBED_CALL(reddo2d_skeleton_line.target, Reddo2dSkeletonLineCfg, .skeleton_read = skeleton,
                         .animation = animation, .line = editor->graph_line);
    // the places of the bones are in the order of their index, and so sorted
    unsigned int places[REDDO2D_BONES];
    const unsigned int bones = (skeleton->count.bones < REDDO2D_BONES) ? skeleton->count.bones : REDDO2D_BONES;
    for (unsigned int at = 0u; at < bones; at += 1u)
    {
        places[at] = REDDO2D_SKELETON_PLACE(REDDO2D_SKELETON_BONE, at);
    }
    places[0] = (target != REDDO2D_NONE) ? target : places[0];
    const R2dSkeletonCurvesCount count =
        EMBED_CALL(r2d_skeleton_curves.made, R2dSkeletonCurvesCfg, .skeleton_read = skeleton, .animation = animation,
                   .places = places, .places_count = (target != REDDO2D_NONE) ? 1u : bones,
                   .filter = skeleton_editor_filter_read(R2D_SKELETON_EDITOR_GRAPH),
                   .key_kept = skeleton_editor_active_kept, .sheet_rows = R2D_SKELETON_EDITOR_SHEET_ROWS,
                   .sheet_keys = R2D_SKELETON_EDITOR_SHEET_KEYS, .rows_out = editor->graph,
                   .keys_out = editor->graph_keys, .points_out = editor->graph_points, .owner = g_skeleton_owner);
    editor->graph_rows = count.rows;
    editor->graph_key_count = count.keys;
    editor->graph_point_count = count.points;
    const Reddo2dDopesheetRow lit = {REDDO2D_DOPESHEET_RECORD, target, REDDO2D_NONE, 0u, 0u, 0u, 0u};
    const char *const record = (target != REDDO2D_NONE) ? EMBED_CALL(reddo2d_dopesheet.record, Reddo2dDopesheetCfg,
                                                                     .skeleton_read = skeleton, .row = &lit)
                                                        : "";
    const int each = target == REDDO2D_NONE;
    const int changed =
        (each != editor->graph_each) || !EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = editor->graph_record,
                                                    .other = record, .cap = REDDO2D_CHAIN_BYTES);
    EMBED_CALL(cellul.copy, CatenaFinitaCfg, .dst = editor->graph_record, .src = record, .cap = REDDO2D_CHAIN_BYTES);
    editor->graph_each = each;
    if (changed)
    {
        graph_dots_begun(count.records);
    }
    skeleton_editor_graph_dots_read();
    skeleton_editor_graph_selected();
    skeleton_editor_store_matched();
    editor->graph_first = (editor->graph_first < editor->graph_rows) ? editor->graph_first : 0u;
    // the plot stays under the pointer while a drag of keys holds it
    if (!skeleton_editor_curve_held() && !skeleton_editor_favor_held() &&
        (editor->graph_auto || changed || (editor->plot[2] <= 0.0f)))
    {
        skeleton_editor_graph_fitted(0);
    }
}

static void graph_used(const Reddo2dSkeleton *skeleton, void *context)
{
    (void)context;
    skeleton_editor_graph_made(skeleton);
}

static void skeleton_editor_graph_read(void)
{
    SkeletonEditor *const editor = &s_skeleton_editor;
    // while Sync is on, the read of the Dopesheet makes the Graph first, and then its own rows
    if (skeleton_editor_synced())
    {
        skeleton_editor_sheet_read();
        return;
    }
    editor->graph_rows = 0u;
    editor->graph_key_count = 0u;
    editor->graph_point_count = 0u;
    editor->graph_line = skeleton_editor_cursor_line();
    if ((editor->tab == R2D_SKELETON_EDITOR_GRAPH) && (editor->span.frames != 0u))
    {
        skeleton_editor_text_used(editor->key, graph_used, NULL, NULL);
    }
}

static int skeleton_editor_graph_followed(void)
{
    const SkeletonEditor *const editor = &s_skeleton_editor;
    const int graph = (editor->tab == R2D_SKELETON_EDITOR_GRAPH) || skeleton_editor_synced();
    if (!graph || (editor->span.frames == 0u) || editor->locked[R2D_SKELETON_EDITOR_GRAPH] ||
        (skeleton_editor_cursor_line() == editor->graph_line))
    {
        return 0;
    }
    skeleton_editor_graph_read();
    return 1;
}

// The X and Y handles of Translate, Scale and Shear in the viewport, as in Spine. They stand
// at the origin of the selection, along the axes that the tool counts along. Those are the picked axes for Translate,
// and the axes of the bone or the attachment for Scale and Shear.
//
// A drag of a handle of Translate or Scale keeps the pointer on the line of the handle. Thus the tool changes one axis
// alone, for each thing of the selection. A press on a handle of Shear takes the axis of the handle, and the drag turns
// that axis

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

static SkeletonHandles s_handles;

static const float *skeleton_editor_handles(void)
{
    const SkeletonEditor *const editor = &s_skeleton_editor;
    unsigned int attached = 0u;
    const int edits = (editor->path_editing && (editor->mode == R2D_SKELETON_EDITOR_SETUP)) ||
                      (skeleton_editor_mesh_editing() != 0u) || editor->playing;
    const int tooled = (editor->tool > REDDO2D_TOOL_ROTATE) && (editor->tool <= REDDO2D_TOOL_SHEAR);
    const Reddo2dEditDrag *const kept = (tooled && !edits) ? skeleton_editor_values_drag(&attached) : NULL;
    // an attachment takes no shear
    if ((kept == NULL) || ((attached != 0u) && (editor->tool == REDDO2D_TOOL_SHEAR)))
    {
        return NULL;
    }
    Reddo2dEditDrag drag = *kept;
    drag.tool = editor->tool;
    drag.axes = editor->axes;
    if ((attached == R2D_SKELETON_HANDLE_VERTICES) && (drag.tool == REDDO2D_TOOL_SCALE))
    {
        // the vertices stretch along the axes of the bone of their `slot`
        drag.world.a = drag.parent.a;
        drag.world.b = drag.parent.b;
        drag.world.c = drag.parent.c;
        drag.world.d = drag.parent.d;
    }
    if (!EMBED_CALL(reddo2d_edit_bone.axed, Reddo2dEditCfg, .drag_read = &drag, .transform_out = &s_handles.shown[2]))
    {
        return NULL;
    }
    // a moved origin of Scale takes its handles with it
    const float *const origin = skeleton_editor_origin();
    s_handles.shown[0] = (origin != NULL) ? origin[0] : drag.world.x;
    s_handles.shown[1] = (origin != NULL) ? origin[1] : drag.world.y;
    return s_handles.shown;
}

int r2d_skeleton_handle_pressed(const R2dSkeletonEditorCfg *args)
{
    const float *const shown = skeleton_editor_handles();
    s_handles.held = ((shown != NULL) && (args->at <= 2u)) ? args->at : 0u;
    if (s_handles.held == 0u)
    {
        return 0;
    }
    const unsigned int way = 2u * s_handles.held;
    s_handles.origin[0] = shown[0];
    s_handles.origin[1] = shown[1];
    s_handles.way[0] = shown[way];
    s_handles.way[1] = shown[way + 1u];
    return 1;
}

void r2d_skeleton_handle_pointed(const R2dSkeletonEditorCfg *args)
{
    s_handles.pointed = args->at;
}

static unsigned int skeleton_editor_handle_lit(void)
{
    return (s_handles.held != 0u) ? s_handles.held : s_handles.pointed;
}

static void skeleton_editor_handle_placed(float *x, float *y)
{
    // Shear follows the turn of the pointer round the origin, and takes it where it is
    if ((s_handles.held == 0u) || (s_skeleton_editor.tool == REDDO2D_TOOL_SHEAR))
    {
        return;
    }
    const float along =
        ((*x - s_handles.origin[0]) * s_handles.way[0]) + ((*y - s_handles.origin[1]) * s_handles.way[1]);
    *x = s_handles.origin[0] + (along * s_handles.way[0]);
    *y = s_handles.origin[1] + (along * s_handles.way[1]);
}

static void skeleton_editor_handle_released(void)
{
    s_handles.held = 0u;
}

// The visibility dots of the bones and the slots in the tree, as in Spine. A press on a dot
// hides the bone or the attachments of the `slot` in the viewport. A press of the right button takes each row under it
// too. Ctrl+H shows them all again.
//
// The dots change the viewport alone. The text keeps no trace of them, no key holds them, and the bake shows each
// attachment. A hidden bone still moves the bones under it, and its keys stay in the Dopesheet. The rows of the tree
// hold the state of each dot over a read of the text (skeleton_editor.c)

#define HIDE_SLOT_WORDS (REDDO2D_SLOTS / 64u)
_Static_assert((REDDO2D_SLOTS % 64u) == 0u, "skeleton_editor.c: the bits of the slots fill whole words");

// a bit for each bone whose dot is off, one for each `slot`, and one for each event
typedef struct
{
    unsigned long long bones[REDDO2D_POSE_BONE_WORDS];
    unsigned long long slots[HIDE_SLOT_WORDS];
    unsigned long long events[REDDO2D_EVENTS / 64u];
} SkeletonHidden;

static SkeletonHidden s_hidden;

static void skeleton_editor_hidden_read(void)
{
    SkeletonEditor *const editor = &s_skeleton_editor;
    TREE_FOUND(r2d_skeleton_tree_find.undotted, .kind = REDDO2D_TREE_BONE, .bits_out = s_hidden.bones,
               .words = REDDO2D_POSE_BONE_WORDS);
    TREE_FOUND(r2d_skeleton_tree_find.undotted, .kind = REDDO2D_TREE_SLOT, .bits_out = s_hidden.slots,
               .words = HIDE_SLOT_WORDS);
    TREE_FOUND(r2d_skeleton_tree_find.undotted, .kind = REDDO2D_TREE_EVENT, .bits_out = s_hidden.events,
               .words = REDDO2D_EVENTS / 64u);
    EMBED_CALL(r2d_skeleton_audio.hidden, R2dSkeletonAudioCfg, .hidden = s_hidden.events);
    // the rows of the draw order stand after the hierarchy, and take the dots of its slots
    for (unsigned int at = 0u; at < editor->rows; at += 1u)
    {
        const unsigned int place = editor->tree_places[at];
        if ((editor->tree[at].kind == REDDO2D_TREE_DRAWN) && (place < REDDO2D_SLOTS))
        {
            const int off = ((s_hidden.slots[place / 64u] >> (place % 64u)) & 1ULL) != 0ULL;
            editor->tree[at].viewport = off ? R2D_SKELETON_TREE_DOT_OFF : R2D_SKELETON_TREE_DOT_ON;
        }
    }
    for (unsigned int word = 0u; word < REDDO2D_POSE_BONE_WORDS; word += 1u)
    {
        editor->bones_viewed[word] = editor->bones_shown[word] & ~s_hidden.bones[word];
    }
}

static int skeleton_editor_bone_viewed(unsigned int bone)
{
    const unsigned long long *const bits = s_skeleton_editor.bones_viewed;
    return (bone < REDDO2D_BONES) && (((bits[bone / 64u] >> (bone % 64u)) & 1ULL) != 0ULL);
}

static int skeleton_editor_slots_hidden(void)
{
    unsigned long long any = 0ULL;
    for (unsigned int word = 0u; word < HIDE_SLOT_WORDS; word += 1u)
    {
        any |= s_hidden.slots[word];
    }
    return (any != 0ULL) || !skeleton_editor_option_on(R2D_SKELETON_OPTION_IMAGES, R2D_SKELETON_OPTION_SHOW);
}

static void skeleton_editor_hidden_posed(Reddo2dPose *pose)
{
    const Reddo2dSkeleton *const skeleton = pose->skeleton;
    const int imaged = skeleton_editor_option_on(R2D_SKELETON_OPTION_IMAGES, R2D_SKELETON_OPTION_SHOW);
    for (unsigned int slot = 0u; slot < skeleton->count.slots; slot += 1u)
    {
        const unsigned int shown = pose->slots[slot].attachment;
        // the visibility of images takes each region and each mesh out
        const int image =
            !imaged && (shown < skeleton->count.attachments) &&
            (skeleton_editor_option_kind(skeleton->attachments[shown].type) == R2D_SKELETON_OPTION_IMAGES);
        const int off = image || (((s_hidden.slots[slot / 64u] >> (slot % 64u)) & 1ULL) != 0ULL);
        pose->slots[slot].attachment = off ? REDDO2D_NONE : pose->slots[slot].attachment;
    }
}

void r2d_skeleton_hide_turned(const R2dSkeletonEditorCfg *args)
{
    SkeletonEditor *const editor = &s_skeleton_editor;
    // a `slot` under Draw Order shows the dot of its row in the hierarchy
    const int drawn = (args->at < editor->rows) && (editor->tree[args->at].kind == REDDO2D_TREE_DRAWN);
    const unsigned int row = drawn ? tree_row_placed(REDDO2D_TREE_SLOT, editor->tree_places[args->at]) : args->at;
    if ((row >= editor->rows) || (editor->tree[row].viewport == R2D_SKELETON_TREE_DOT_NONE))
    {
        return;
    }
    const unsigned int state =
        (editor->tree[row].viewport == R2D_SKELETON_TREE_DOT_ON) ? R2D_SKELETON_TREE_DOT_OFF : R2D_SKELETON_TREE_DOT_ON;
    const unsigned int depth = editor->tree[row].depth;
    editor->tree[row].viewport = state;
    for (unsigned int at = row + 1u; args->every && (at < editor->rows) && (editor->tree[at].depth > depth); at += 1u)
    {
        const int dotted = editor->tree[at].viewport != R2D_SKELETON_TREE_DOT_NONE;
        editor->tree[at].viewport = dotted ? state : R2D_SKELETON_TREE_DOT_NONE;
    }
    skeleton_editor_hidden_read();
    skeleton_editor_frame_read();
}

void r2d_skeleton_hide_none(const R2dSkeletonEditorCfg *args)
{
    (void)args;
    SkeletonEditor *const editor = &s_skeleton_editor;
    for (unsigned int at = 0u; at < editor->rows; at += 1u)
    {
        const int dotted = editor->tree[at].viewport != R2D_SKELETON_TREE_DOT_NONE;
        editor->tree[at].viewport = dotted ? R2D_SKELETON_TREE_DOT_ON : R2D_SKELETON_TREE_DOT_NONE;
    }
    skeleton_editor_hidden_read();
    skeleton_editor_frame_read();
}

// Inherit of the bones in animate mode, as Spine keys it. A press on a check there is a
// change that no key holds, and the viewport shows it. Auto Key keys it at once, and K keys it with the other changes.
//
// The row of Inherit has a key button in animate mode, which keys what each selected bone inherits. The button shows
// red where a key stands at the frame on show, orange where a change waits for a key, and green else.
//
// A read of the Dopesheet gives the `inherit` keys of the active animation. What a bone inherits at a frame comes from
// its last key up to that frame, or else from its setup pose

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

static SkeletonInherit s_inherit;

static void skeleton_editor_inherit_keys(const Reddo2dSkeleton *skeleton, unsigned int animation)
{
    SkeletonInherit *const inherit = &s_inherit;
    inherit->key_count = 0u;
    const Reddo2dAnimation *const held = &skeleton->animations[animation];
    unsigned int count = 0u;
    for (unsigned int at = 0u; (at < held->keys) && (count < R2D_SKELETON_EDITOR_SHEET_KEYS); at += 1u)
    {
        const Reddo2dKey *const key = &skeleton->keys[held->first_key + at];
        if (key->timeline != REDDO2D_TIMELINE_INHERIT)
        {
            continue;
        }
        const unsigned int frame = skeleton_editor_key_place(skeleton, key);
        // the value is a code of REDDO2D_INHERIT_*, a small whole number
        inherit->keys[count] =
            (R2dSkeletonTimelineKey){REDDO2D_SKELETON_INDEX(key->target), frame, at, (unsigned int)key->value[0]};
        count += 1u;
    }
    inherit->key_count = EMBED_CALL(r2d_skeleton_timeline_key.sorted, R2dSkeletonTimelineKeyCfg, .keys = inherit->keys,
                                    .count = count, .owner = g_skeleton_owner);
}

static int skeleton_editor_inherit_animates(void)
{
    const SkeletonEditor *const editor = &s_skeleton_editor;
    return (editor->mode == R2D_SKELETON_EDITOR_ANIMATE) && (editor->span.frames != 0u);
}

// the last key of the bone `bone` up to the frame on show in animate mode, or NULL
static const R2dSkeletonTimelineKey *inherit_key(unsigned int bone)
{
    return skeleton_editor_inherit_animates()
               ? EMBED_CALL(r2d_skeleton_timeline_key.last, R2dSkeletonTimelineKeyCfg, .keys_read = s_inherit.keys,
                            .count = s_inherit.key_count, .target = bone, .frame = skeleton_editor_place())
               : NULL;
}

static unsigned int skeleton_editor_inherit_shown(unsigned int bone, unsigned int setup)
{
    const R2dSkeletonTimelineKey *const key = inherit_key(bone);
    const unsigned int held = (key != NULL) ? key->value : setup;
    // a change shows in animate mode alone
    const int changed = skeleton_editor_inherit_animates() &&
                        EMBED_CALL(r2d_skeleton_bits.held, R2dSkeletonBitsCfg, .bits_read = s_inherit.changed,
                                   .words = REDDO2D_POSE_BONE_WORDS, .at = bone);
    return changed ? s_inherit.change[bone] : held;
}

static unsigned int skeleton_editor_inherit_state(unsigned int bone)
{
    if (!skeleton_editor_inherit_animates() || (bone >= REDDO2D_BONES))
    {
        return R2D_SKELETON_EDITOR_KEY_OFF;
    }
    const R2dSkeletonTimelineKey *const key = inherit_key(bone);
    const unsigned int keyed = ((key != NULL) && (key->frame == skeleton_editor_place()))
                                   ? R2D_SKELETON_EDITOR_KEY_KEYED
                                   : R2D_SKELETON_EDITOR_KEY_NONE;
    return EMBED_CALL(r2d_skeleton_bits.held, R2dSkeletonBitsCfg, .bits_read = s_inherit.changed,
                      .words = REDDO2D_POSE_BONE_WORDS, .at = bone)
               ? R2D_SKELETON_EDITOR_KEY_CHANGED
               : keyed;
}

static int skeleton_editor_inherit_held(void)
{
    return EMBED_CALL(r2d_skeleton_bits.any, R2dSkeletonBitsCfg, .bits_read = s_inherit.changed,
                      .words = REDDO2D_POSE_BONE_WORDS);
}

static void skeleton_editor_inherit_cleared(void)
{
    EMBED_CALL(memor.set, MemoriaCfg, .dst = s_inherit.changed, .val = 0, .bytes = sizeof(s_inherit.changed));
    EMBED_CALL(memor.set, MemoriaCfg, .dst = s_inherit.keying, .val = 0, .bytes = sizeof(s_inherit.keying));
}

static void skeleton_editor_inherit_posed(Reddo2dPose *pose)
{
    for (unsigned int bone = 0u; bone < pose->skeleton->count.bones; bone += 1u)
    {
        Reddo2dPoseValues *const local = &pose->bones[bone].local;
        local->inherit = EMBED_CALL(r2d_skeleton_bits.held, R2dSkeletonBitsCfg, .bits_read = s_inherit.changed,
                                    .words = REDDO2D_POSE_BONE_WORDS, .at = bone)
                             ? s_inherit.change[bone]
                             : local->inherit;
    }
}

static void skeleton_editor_inherit_keying(void)
{
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = s_inherit.keying, .src = s_inherit.changed,
               .bytes = sizeof(s_inherit.keying));
}

static int skeleton_editor_inherit_put(const R2dSkeletonKeyPutCfg *put)
{
    R2dSkeletonKeyPutCfg own = *put;
    own.bits_read = s_inherit.keying;
    own.places_read = s_inherit.change;
    return r2d_skeleton_key_put.inherits(&own);
}

static void skeleton_editor_inherit_keyed(int written)
{
    EMBED_CALL(r2d_skeleton_bits.keyed, R2dSkeletonBitsCfg, .bits = s_inherit.changed, .keying = s_inherit.keying,
               .words = REDDO2D_POSE_BONE_WORDS, .written = written);
}

static int skeleton_editor_inherit_changed(const unsigned long long *picks, const unsigned int *codes, int keys)
{
    SkeletonEditor *const editor = &s_skeleton_editor;
    if (!skeleton_editor_inherit_animates())
    {
        return 0;
    }
    // a change of another frame went with that frame
    editor->change_at = skeleton_editor_place();
    const int keying = keys || (editor->auto_key != 0);
    for (unsigned int bone = 0u; bone < REDDO2D_BONES; bone += 1u)
    {
        if (EMBED_CALL(r2d_skeleton_bits.held, R2dSkeletonBitsCfg, .bits_read = picks, .words = REDDO2D_POSE_BONE_WORDS,
                       .at = bone))
        {
            const unsigned long long bit = 1ULL << (bone % 64u);
            s_inherit.change[bone] = codes[bone];
            s_inherit.changed[bone / 64u] |= bit;
            s_inherit.keying[bone / 64u] |= keying ? bit : 0ULL;
        }
    }
    if (keying)
    {
        return skeleton_editor_visible_key(VIEW_DRAG_NONE);
    }
    skeleton_editor_frame_read();
    return 0;
}

// The edits of the keys of the Dopesheet, as Spine does them. The selection holds the lines of
// the statements of its keys, sorted. A key of each row with a line of the selection stands selected.
//
// A drag of keys takes the body of the active animation once, at its start. Each move writes the body again from that
// take. Thus a move does not add to the round of the move before it. A delete takes the body and writes it once

static R2dSkeletonTake s_keys_take;

// The drag of the keys of the Dopesheet: the frame of its press and the shift of its last write. Then whether it holds,
// whether it wrote, and whether it copies. Then whether its last write carried the keys after it, and whether that
// write used Offset
typedef struct
{
    float place;
    double shift;
    int held;
    int written;
    int copies;
    int carries;
    int offsets;
} SheetDrag;

static SheetDrag s_sheet_drag;

static R2dSkeletonTake *skeleton_editor_keys_take(void)
{
    return &s_keys_take;
}

static int skeleton_editor_key_selected(unsigned int line)
{
    const SkeletonEditor *const editor = &s_skeleton_editor;
    return EMBED_CALL(r2d_skeleton_sorted.held, R2dSkeletonSortedCfg, .src = editor->selection,
                      .count = editor->selections, .bytes = sizeof(unsigned int), .name = line);
}

static void skeleton_editor_selection_sorted(void)
{
    SkeletonEditor *const editor = &s_skeleton_editor;
    editor->selections = EMBED_CALL(r2d_skeleton_sorted.lines, R2dSkeletonSortedCfg, .dst = editor->selection,
                                    .count = editor->selections, .owner = g_skeleton_owner);
    for (unsigned int at = 0u; at < editor->key_count; at += 1u)
    {
        // a search gives 1 or 0
        editor->keys[at].selected = (unsigned int)skeleton_editor_key_selected(editor->keys[at].line);
    }
    skeleton_editor_graph_selected();
}

// the row of the Dopesheet that holds the key `at`, REDDO2D_NONE where none holds it
static unsigned int keys_row_found(unsigned int at)
{
    const SkeletonEditor *const editor = &s_skeleton_editor;
    unsigned int found = REDDO2D_NONE;
    for (unsigned int row = 0u; row < editor->sheet_rows; row += 1u)
    {
        const R2dSkeletonSheetRow *const held = &editor->sheet[row];
        found = ((at >= held->first) && ((at - held->first) < held->keys)) ? row : found;
    }
    return found;
}

// the lines of the keys under the pressed key
static unsigned int s_keys_under[R2D_SKELETON_EDITOR_SHEET_KEYS];

// The lines of the keys of the row of the key `at` at its frame into s_keys_under, sorted. A press on a key of the
// overview or of a record selects the keys under it, as in Spine. The answer is their count
static unsigned int keys_under_found(unsigned int at)
{
    const SkeletonEditor *const editor = &s_skeleton_editor;
    const unsigned int row = keys_row_found(at);
    if (row == REDDO2D_NONE)
    {
        return 0u;
    }
    const R2dSkeletonSheetRow *const held = &editor->sheet[row];
    unsigned int count = 0u;
    for (unsigned int key = held->first; key < (held->first + held->keys); key += 1u)
    {
        // a key at another place leaves its place to the next key
        s_keys_under[count] = editor->keys[key].line;
        count += (unsigned int)((editor->keys[key].frame == editor->keys[at].frame) &&
                                (editor->keys[key].part == editor->keys[at].part));
    }
    return EMBED_CALL(r2d_skeleton_sorted.lines, R2dSkeletonSortedCfg, .dst = s_keys_under, .count = count,
                      .owner = g_skeleton_owner);
}

// The keys under the key `at` chosen. With `adds` they leave a selection that holds the key, and join one that does
// not. Without `adds`, a key outside the selection makes them the whole selection
static void keys_under_chosen(unsigned int at, int adds)
{
    SkeletonEditor *const editor = &s_skeleton_editor;
    const int held = skeleton_editor_key_selected(editor->keys[at].line);
    const unsigned int under = keys_under_found(at);
    const unsigned int before = ((adds == 0) && !held) ? 0u : editor->selections;
    unsigned int kept = 0u;
    for (unsigned int each = 0u; each < before; each += 1u)
    {
        editor->selection[kept] = editor->selection[each];
        kept +=
            (unsigned int)!EMBED_CALL(r2d_skeleton_sorted.held, R2dSkeletonSortedCfg, .src = s_keys_under,
                                      .count = under, .bytes = sizeof(unsigned int), .name = editor->selection[each]);
    }
    // the selection holds only the lines of keys, each once, and thus the keys outside it have room
    const unsigned int joined = ((adds != 0) && held) ? 0u : under;
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = &editor->selection[kept], .src = s_keys_under,
               .bytes = (size_t)joined * sizeof(unsigned int));
    editor->selections = kept + joined;
    skeleton_editor_selection_sorted();
}

unsigned long long r2d_skeleton_sheet_keyed(const R2dSkeletonEditorCfg *args)
{
    SkeletonEditor *const editor = &s_skeleton_editor;
    if (args->at >= editor->key_count)
    {
        return 0ULL;
    }
    const R2dSkeletonSheetKey *const key = &editor->keys[args->at];
    const unsigned int line = key->line;
    editor->anchor = keys_row_found(args->at);
    const unsigned int frame = key->frame;
    const unsigned int part = key->part;
    // a press on a key outside the selection ends the kept boxes
    editor->sheet_box_count = ((args->adds != 0) || skeleton_editor_key_selected(line)) ? editor->sheet_box_count : 0u;
    keys_under_chosen(args->at, args->adds);
    (void)r2d_skeleton_sheet_framed(&(R2dSkeletonEditorCfg){.at = frame, .part = part});
    return line;
}

static void skeleton_editor_line_chosen(unsigned int line, int adds)
{
    SkeletonEditor *const editor = &s_skeleton_editor;
    const int held = skeleton_editor_key_selected(line);
    unsigned int kept = 0u;
    for (unsigned int at = 0u; at < editor->selections; at += 1u)
    {
        editor->selection[kept] = editor->selection[at];
        // the line of the key leaves the selection, and each other line stays
        kept += (unsigned int)(editor->selection[at] != line);
    }
    // Without `adds`, a key outside the selection becomes the whole selection. The key stays in the selection, except
    // where `adds` takes it out. The selection holds only the lines of keys. Thus a key outside the selection has room
    kept = ((adds == 0) && !held) ? 0u : kept;
    editor->selection[kept] = line;
    // the key joins or not, and so it adds 1 or 0
    editor->selections = kept + (unsigned int)!((adds != 0) && held);
    skeleton_editor_selection_sorted();
}

void r2d_skeleton_sheet_all(const R2dSkeletonEditorCfg *args)
{
    (void)args;
    SkeletonEditor *const editor = &s_skeleton_editor;
    const int anchored = editor->anchor < editor->sheet_rows;
    const R2dSkeletonSheetRow *const row = anchored ? &editor->sheet[editor->anchor] : NULL;
    int whole = 1;
    for (unsigned int at = 0u; anchored && (at < row->keys); at += 1u)
    {
        whole = whole && (editor->keys[row->first + at].selected != 0u);
    }
    const unsigned int first = (anchored && !whole) ? row->first : 0u;
    const unsigned int count = (anchored && !whole) ? row->keys : editor->key_count;
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        editor->selection[at] = editor->keys[first + at].line;
    }
    editor->selections = count;
    editor->sheet_box_count = 0u;
    skeleton_editor_selection_sorted();
}

void r2d_skeleton_sheet_boxed(const R2dSkeletonEditorCfg *args)
{
    SkeletonEditor *const editor = &s_skeleton_editor;
    editor->selections = (args->adds != 0) ? editor->selections : 0u;
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = editor->base, .src = editor->selection,
               .bytes = (size_t)editor->selections * sizeof(unsigned int));
    editor->bases = editor->selections;
    editor->boxing = 1;
    // a box without Ctrl takes the place of the kept boxes
    editor->sheet_box_count = (args->adds != 0) ? editor->sheet_box_count : 0u;
    editor->box_moved = 0;
    editor->box_ends[0] = 3.0e38f;
    editor->box_ends[1] = -3.0e38f;
    editor->box[0] = args->place;
    editor->box[1] = args->row_place;
    editor->box[2] = args->place;
    editor->box[3] = args->row_place;
    skeleton_editor_selection_sorted();
}

// The box moved to the frame `place` and the row `row_place` at `now_ms`. The selection is the selection at the start
// of the box, and each key whose frame and row the box holds. The box keeps the frames of the first and the last key
// that it holds
static void keys_box_swept(float place, float row_place, unsigned long long now_ms)
{
    SkeletonEditor *const editor = &s_skeleton_editor;
    editor->box[2] = place;
    editor->box[3] = row_place;
    editor->box_moved_ms = now_ms;
    editor->box_moved = 1;
    float ends[2] = {3.0e38f, -3.0e38f};
    const Reddo2dSelectBox box = skeleton_editor_box(editor->box);
    editor->selections = 0u;
    for (unsigned int row = 0u; row < editor->sheet_rows; row += 1u)
    {
        const R2dSkeletonSheetRow *const held = &editor->sheet[row];
        // a row of the Dopesheet is far inside the places of a float
        const int crossed = (box.top < (float)(row + 1u)) && (box.bottom > (float)row);
        for (unsigned int at = held->first; at < (held->first + held->keys); at += 1u)
        {
            const R2dSkeletonSheetKey *const key = &editor->keys[at];
            // a frame of an animation is far inside the places of a float
            const float stands = r2d_skeleton_key_frames(key);
            const int inside = crossed && (box.left <= stands) && (stands <= box.right);
            ends[0] = (inside && (stands < ends[0])) ? stands : ends[0];
            ends[1] = (inside && (stands > ends[1])) ? stands : ends[1];
            const int chosen =
                inside || EMBED_CALL(r2d_skeleton_sorted.held, R2dSkeletonSortedCfg, .src = editor->base,
                                     .count = editor->bases, .bytes = sizeof(unsigned int), .name = key->line);
            // each key adds its line once at most, and the keys fit the selection
            editor->selection[editor->selections] = key->line;
            editor->selections += (unsigned int)chosen;
        }
    }
    editor->box_ends[0] = ends[0];
    editor->box_ends[1] = ends[1];
    skeleton_editor_selection_sorted();
}

// The take of the body of the active animation of `skeleton`, from the text that the context names. The take selects
// each key with a line of the selection
static void skeleton_editor_keys_body_taken(const Reddo2dSkeleton *skeleton, void *context)
{
    const EachTextLengthCfg *const text = (const EachTextLengthCfg *)context;
    const SkeletonEditor *const editor = &s_skeleton_editor;
    (void)EMBED_CALL(r2d_skeleton_take.filled, R2dSkeletonTakeCfg, .take = &s_keys_take, .skeleton = skeleton,
                     .animation = skeleton_editor_animation_found(skeleton), .text = text->text,
                     // a text past an unsigned int does not read as a skeleton
                     .length = (text->length < 0xFFFFFFFFULL) ? (unsigned int)text->length : 0u,
                     .lines_read = editor->selection, .lines_count = editor->selections, .owner = g_skeleton_owner);
}

// the take of the body from the text of the view. The read gives the text on to the use, which only reads it
static void keys_text_taken(const EachTextLengthCfg *args)
{
    // the context of the read is not const, and the use reads the text through it and writes nothing
    (void)EMBED_CALL(r2d_skeleton_run.read, R2dSkeletonRunCfg, .text = args->text, .length = args->length,
                     .use = skeleton_editor_keys_body_taken, .context = (void *)args, .owner = g_skeleton_owner);
}

static int skeleton_editor_keys_whole_taken(void)
{
    s_keys_take.count = 0u;
    s_keys_take.fps = 0.0;
    if (s_skeleton_editor.span.frames == 0u)
    {
        return 0;
    }
    (void)EMBED_CALL(document_key.text_each, DocumentKeyCfg, .key = s_skeleton_editor.key, .each = keys_text_taken,
                     .context = NULL);
    return s_keys_take.fps > 0.0;
}

static int skeleton_editor_keys_taken(void)
{
    s_keys_take.count = 0u;
    return (s_skeleton_editor.selections != 0u) && skeleton_editor_keys_whole_taken() && (s_keys_take.count != 0u);
}

// The keys of the take written by `write`: the selected keys `shift` seconds on, or scaled by `factor` from the time
// `pivot` for a scale. `drag` is the step of undo of the replace. 1 where the text changed
static int keys_body_written(unsigned int write, double shift, double pivot, double factor, unsigned int drag)
{
    SkeletonEditor *const editor = &s_skeleton_editor;
    R2dSkeletonTake *const take = &s_keys_take;
    R2dSkeletonTakeBody made = {NULL, 0u, 0u};
    if (!EMBED_CALL(r2d_skeleton_take.written, R2dSkeletonTakeCfg, .take = take, .write = write, .shift = shift,
                    .pivot = pivot, .factor = factor, .shape = editor->graph_shape, .body_out = &made,
                    .owner = g_skeleton_owner))
    {
        return 0;
    }
    const unsigned long long first = (unsigned long long)take->body.line - 1ULL;
    const ViewInput replaced = {.type = VIEW_REPLACE,
                                .text = made.cell,
                                .length = made.bytes,
                                .from = {first, 0ULL},
                                .to = {first + take->lines, 0ULL},
                                .drag = drag};
    char why[ERR_MSG_MAX_LEN];
    VerbaLinea err_msg = mmgr_line_over(why, sizeof(why));
    const int taken = EMBED_CALL(view_input_table.input, ViewInputCfg, .key = editor->key, .input = &replaced,
                                 .err_msg = &err_msg) != 0;
    g_platform_guard->buf_release(made.cell, g_skeleton_owner);
    if (!taken)
    {
        return 0;
    }
    take->lines = made.lines;
    skeleton_editor_curve_cursor_kept();
    editor->selections =
        EMBED_CALL(r2d_skeleton_take.lines, R2dSkeletonTakeCfg, .take_read = take, .lines_out = editor->selection);
    skeleton_editor_sheet_read();
    skeleton_editor_selection_sorted();
    return 1;
}

static int skeleton_editor_keys_written(unsigned int write, double shift, unsigned int drag)
{
    return keys_body_written(write, shift, 0.0, 1.0, drag);
}

static int skeleton_editor_keys_scaled(double pivot, double factor, unsigned int drag)
{
    return keys_body_written(REDDO2D_DOPESHEET_SCALED, 0.0, pivot, factor, drag);
}

static int skeleton_editor_keys_placed_written(unsigned int drag)
{
    const SkeletonEditor *const editor = &s_skeleton_editor;
    const R2dSkeletonTake *const take = &s_keys_take;
    Position cursor = {0ULL, 0ULL};
    const int placed = EMBED_CALL(view_cursor_table.cursor, ViewCursorCfg, .key = editor->key, .cursor = &cursor);
    const unsigned long long end = (unsigned long long)take->body.line - 1ULL + take->lines;
    const unsigned long long before = take->lines;
    if (!keys_body_written(REDDO2D_DOPESHEET_MOVED, 0.0, 0.0, 1.0, drag))
    {
        return 0;
    }
    // The replace puts the cursor after the body, and the cursor goes back to its line. A line after the body moves by
    // the lines that the body gained or lost, and the body keeps at least one line
    const unsigned long long row = (cursor.line >= end) ? (cursor.line + take->lines - before) : cursor.line;
    const ViewInput placed_back = {.type = VIEW_POSITION, .row = row, .column = cursor.col};
    char why[ERR_MSG_MAX_LEN];
    VerbaLinea err_msg = mmgr_line_over(why, sizeof(why));
    if (placed)
    {
        (void)EMBED_CALL(view_input_table.input, ViewInputCfg, .key = editor->key, .input = &placed_back,
                         .err_msg = &err_msg);
    }
    return 1;
}

int r2d_skeleton_sheet_held(const R2dSkeletonEditorCfg *args)
{
    s_sheet_drag.held = 0;
    if (!skeleton_editor_keys_taken())
    {
        return 0;
    }
    s_sheet_drag = (SheetDrag){.place = args->place, .held = 1, .copies = args->copies};
    skeleton_editor_drag_kept();
    return 1;
}

int r2d_skeleton_sheet_swept(const R2dSkeletonEditorCfg *args)
{
    SheetDrag *const drag = &s_sheet_drag;
    R2dSkeletonTake *const take = &s_keys_take;
    if (skeleton_editor_box_edge_held())
    {
        return skeleton_editor_box_edge_moved(args->place, args->free);
    }
    if (s_skeleton_editor.boxing)
    {
        keys_box_swept(args->place, args->row_place, args->now_ms);
        return 0;
    }
    if (!drag->held)
    {
        return 0;
    }
    // Offset of Spine moves keys before 0 to the end of the loop. Ctrl and Alt in a move or Offset in the bar turn it
    // on, and it goes before Shift
    const SkeletonEditor *const editor = &s_skeleton_editor;
    const int offsets = ((args->offsets != 0) || (editor->sheet_offset != 0)) && (drag->copies == 0);
    // a drag across the Dopesheet is far inside the places of a double
    const double shift =
        EMBED_CALL(r2d_skeleton_take.shift, R2dSkeletonTakeCfg, .take_read = take,
                   .frames = (double)(args->place - drag->place), .free = args->free, .wraps = offsets);
    const unsigned int write = (drag->copies != 0) ? REDDO2D_DOPESHEET_COPIED : REDDO2D_DOPESHEET_MOVED;
    // Shift in the bar or Alt in a move carries the keys after the selection, as Shift of Spine does
    const int carries = ((args->carries != 0) || (editor->sheet_shift != 0)) && !offsets && (drag->copies == 0);
    const int turned = (carries != drag->carries) || (offsets != drag->offsets);
    if ((shift == drag->shift) && !turned)
    {
        return 0;
    }
    skeleton_editor_offset_restored();
    EMBED_CALL(r2d_skeleton_take.carried, R2dSkeletonTakeCfg, .take = take, .carries = carries);
    const int put = !offsets || skeleton_editor_offset_wrapped(shift);
    const int written = put && skeleton_editor_keys_written(write, offsets ? 0.0 : shift,
                                                            drag->written ? VIEW_DRAG_MOVED : VIEW_DRAG_BEGUN);
    drag->carries = written ? carries : drag->carries;
    drag->offsets = written ? offsets : drag->offsets;
    drag->shift = written ? shift : drag->shift;
    drag->written = drag->written || written;
    // a move of the keys ends the kept boxes
    s_skeleton_editor.sheet_box_count = written ? 0u : s_skeleton_editor.sheet_box_count;
    return written;
}

int r2d_skeleton_sheet_deleted(const R2dSkeletonEditorCfg *args)
{
    SkeletonEditor *const editor = &s_skeleton_editor;
    if (args->at < editor->key_count)
    {
        editor->selections = 0u;
        keys_under_chosen(args->at, 0);
    }
    s_sheet_drag.held = 0;
    if (!skeleton_editor_keys_taken())
    {
        return 0;
    }
    const int written = skeleton_editor_keys_written(REDDO2D_DOPESHEET_DELETED, 0.0, VIEW_DRAG_NONE);
    editor->selections = written ? 0u : editor->selections;
    editor->sheet_box_count = written ? 0u : editor->sheet_box_count;
    skeleton_editor_selection_sorted();
    return written;
}

static void skeleton_editor_keys_released(unsigned long long now_ms)
{
    skeleton_editor_box_kept(now_ms);
    skeleton_editor_box_edge_released();
    s_sheet_drag.held = 0;
    s_sheet_drag.written = 0;
    s_skeleton_editor.boxing = 0;
    s_skeleton_editor.box_moved = 0;
}

// Add to Skin and Remove of Spine, for the bones and the constraints of the active skin.
//
// A press on a bone or a constraint in the tree picks it. Add to Skin puts its chain in a list of the active skin, and
// the bone or the constraint takes `skin true`. The mode of Add to Skin then stays on. Each press on a bone or a
// constraint adds it too, until a second press of Add to Skin, Space or Escape.
//
// A bone or a constraint under a skin shows Remove. Remove takes its chain out of that skin. Where no other skin names
// it, it loses its key `skin` too. The writes of one press undo as one step.
//
// A press on the skin icon of a bone or a constraint opens each skin that names it, and picks it under each of them.
// Remove then takes it out of each of those skins, as Spine does

// the statements of the press, for the active skin of `skeleton`
static void link_put(const Reddo2dSkeleton *skeleton, void *context)
{
    R2dSkeletonSkinLink *const read = (R2dSkeletonSkinLink *)context;
    read->skin = skeleton_editor_skin_of(skeleton);
    r2d_skeleton_skin_link_made(skeleton, read);
}

static void link_text_read(const EachTextLengthCfg *args)
{
    R2dSkeletonSkinLink *const read = (R2dSkeletonSkinLink *)args->context;
    // a text of a view is under REDDO2D_FILE_BYTES and fits an unsigned int
    read->text = args->text;
    read->length = (unsigned int)args->length;
    (void)EMBED_CALL(r2d_skeleton_run.read, R2dSkeletonRunCfg, .text = args->text, .length = args->length,
                     .use = link_put, .context = read, .owner = g_skeleton_owner);
}

// The picked record put into the active skin, or out of the skin of its row, in the text of the view `key`. The
// writes are one step of undo. A pick by the skin icon takes it out of each opened skin. 1, or 0 where the text does
// not change
static int link_written(const char *key, int adds)
{
    const SkeletonEditor *const editor = &s_skeleton_editor;
    if (editor->link_place == REDDO2D_NONE)
    {
        return 0;
    }
    // the skin of the row is under REDDO2D_SKINS, and so the shift stays inside the word
    const unsigned long long row_skin =
        (editor->link_skin != REDDO2D_NONE) ? (1ULL << (editor->link_skin & 63u)) : 0ULL;
    const unsigned long long removes = editor->link_every ? editor->skins_opened : row_skin;
    R2dSkeletonSkinLink read = {
        .kind = editor->link_kind, .place = editor->link_place, .adds = adds, .removes = removes};
    // the cell holds a statement for each skin that the press writes, and one for the record
    read.room = r2d_skeleton_skin_link_room(&read);
    read.cell =
        g_platform_guard->temporary_buf_alloc((size_t)read.room * R2D_SKELETON_SKIN_LINK_BYTES, g_skeleton_owner);
    if (read.cell == NULL)
    {
        return 0;
    }
    (void)EMBED_CALL(document_key.text_each, DocumentKeyCfg, .key = key, .each = link_text_read, .context = &read);
    unsigned int drag = VIEW_DRAG_BEGUN;
    int written = 0;
    for (unsigned int at = 0u; at < read.count; at += 1u)
    {
        const R2dSkeletonSkinLinkLine *const one = &read.lines[at];
        const ViewInput replaced = {.type = VIEW_REPLACE,
                                    .text = one->put,
                                    .length = one->length,
                                    .from = {one->line, 0ULL},
                                    .to = {one->line, one->units},
                                    .drag = drag};
        char why[ERR_MSG_MAX_LEN];
        VerbaLinea err_msg = mmgr_line_over(why, sizeof(why));
        const int taken =
            EMBED_CALL(view_input_table.input, ViewInputCfg, .key = key, .input = &replaced, .err_msg = &err_msg) != 0;
        written = written || taken;
        // the first write begins the step of undo, and the next joins it
        drag = taken ? VIEW_DRAG_MOVED : drag;
    }
    g_platform_guard->buf_release(read.cell, g_skeleton_owner);
    return written;
}

static void skeleton_editor_link_picked(unsigned int at)
{
    SkeletonEditor *const editor = &s_skeleton_editor;
    const unsigned int kind = (at < editor->rows) ? editor->tree[at].kind : REDDO2D_TREE_GROUP;
    const int record = (kind == REDDO2D_TREE_BONE) || (kind == REDDO2D_TREE_CONSTRAINT);
    editor->link_kind = record ? kind : REDDO2D_TREE_GROUP;
    editor->link_place = record ? editor->tree_places[at] : REDDO2D_NONE;
    editor->link_row = record ? at : REDDO2D_NONE;
    editor->link_skin = record ? TREE_FOUND(r2d_skeleton_tree_find.skin, .at = at) : REDDO2D_NONE;
    editor->link_under = editor->link_skin != REDDO2D_NONE;
    editor->link_every = 0;
    for (unsigned int row = 0u; row < editor->rows; row += 1u)
    {
        editor->tree[row].picked = 0u;
    }
}

static void skeleton_editor_link_found(unsigned int at)
{
    SkeletonEditor *const editor = &s_skeleton_editor;
    const int same = (editor->tree[at].kind == editor->link_kind) && (editor->tree_places[at] == editor->link_place);
    // the row under a skin and the row of the record keep apart by the skin above them. A pick by the skin icon takes
    // the record under each skin
    const unsigned int skin = TREE_FOUND(r2d_skeleton_tree_find.skin, .at = at);
    const int found = same && (editor->link_every ? (skin != REDDO2D_NONE) : (skin == editor->link_skin));
    editor->tree[at].picked = (found && editor->link_every) ? 1u : 0u;
    editor->link_row = (found && (editor->link_row == REDDO2D_NONE)) ? at : editor->link_row;
}

// The skins that name the record of the press, read from the text of the view
static void link_skins_read(const Reddo2dSkeleton *skeleton, void *context)
{
    const SkeletonEditor *const editor = &s_skeleton_editor;
    const int bone = editor->link_kind == REDDO2D_TREE_BONE;
    *(unsigned long long *)context =
        EMBED_CALL(reddo2d_skeleton_line.skins, Reddo2dSkeletonLineCfg, .skeleton_read = skeleton,
                   .kind = bone ? REDDO2D_SKELETON_BONE : REDDO2D_SKELETON_CONSTRAINT, .place = editor->link_place);
}

unsigned int r2d_skeleton_editor_skin_row(const R2dSkeletonEditorCfg *args)
{
    SkeletonEditor *const editor = &s_skeleton_editor;
    if ((args->at >= editor->rows) || (editor->tree[args->at].dot != R2D_SKELETON_TREE_DOT_SKIN))
    {
        return 0u;
    }
    skeleton_editor_link_picked(args->at);
    unsigned long long skins = 0ULL;
    skeleton_editor_text_used(editor->key, link_skins_read, &skins, NULL);
    if (skins == 0ULL)
    {
        return 0u;
    }
    editor->skins_opened = skins;
    editor->link_under = 1;
    editor->link_every = 1;
    skeleton_editor_tree_read();
    return (editor->link_row < editor->rows) ? editor->tree[editor->link_row].line : 0u;
}

int r2d_skeleton_editor_skin_added(const R2dSkeletonEditorCfg *args)
{
    SkeletonEditor *const editor = &s_skeleton_editor;
    const int ends = editor->skin_adding;
    editor->skin_adding = !ends;
    return ends ? 0 : link_written(args->key, 1);
}

int r2d_skeleton_editor_skin_linked(const R2dSkeletonEditorCfg *args)
{
    const SkeletonEditor *const editor = &s_skeleton_editor;
    return (editor->skin_adding && !editor->link_under) ? link_written(args->key, 1) : 0;
}

int r2d_skeleton_editor_skin_removed(const R2dSkeletonEditorCfg *args)
{
    return s_skeleton_editor.link_under ? link_written(args->key, 0) : 0;
}

// Mesh of Spine for the picked attachment of the tree, in setup mode. It turns a region into a
// mesh with a vertex in each corner, and a mesh back into its region (edit_mesh.c). Each change is one step of undo,
// and the attachment stays the pick.
//
// A region can leave out its size, and its image then gives it. The last bake of the file holds the size of each image

// the read of a change: the run of the text that it changes, and the line of the picked attachment
typedef struct
{
    R2dSkeletonRun run;
    unsigned int line;
} MeshRead;

static unsigned int skeleton_editor_mesh_offered(void)
{
    const SkeletonEditor *const editor = &s_skeleton_editor;
    const int held = (editor->mode == R2D_SKELETON_EDITOR_SETUP) && skeleton_editor_attachment_held();
    return held ? editor->tree[editor->attachment_row].mesh : R2D_SKELETON_MESH_NONE;
}

static void skeleton_editor_mesh_image_read(const Reddo2dAttachment *attachment, float *size_out)
{
    Reddo2dBakeImage image = {.width = 0u, .height = 0u};
    const int found = EMBED_CALL(r2d_sheets.image, CliServersSheetsCfg, .path = s_skeleton_editor.path,
                                 .name = attachment->path, .image_out = &image);
    // The side of an image is under 2 to the 24, and a float holds it whole. The attachment can give its size, and the
    // change refuses one with no size
    size_out[0] = found ? (float)image.width : 0.0f;
    size_out[1] = found ? (float)image.height : 0.0f;
}

// The change of the picked attachment in `skeleton` into a cell of the temporary tier
static void mesh_change_made(const Reddo2dSkeleton *skeleton, void *context)
{
    MeshRead *const read = (MeshRead *)context;
    const unsigned int at = EMBED_CALL(reddo2d_skeleton_line.found, Reddo2dSkeletonLineCfg, .skeleton_read = skeleton,
                                       .kind = REDDO2D_LINE_ATTACHMENT, .line = read->line);
    Reddo2dPose *const pose = (at != REDDO2D_NONE) ? skeleton_editor_pose_made(skeleton) : NULL;
    if (pose != NULL)
    {
        float size[2];
        skeleton_editor_mesh_image_read(&skeleton->attachments[at], size);
        EMBED_CALL(r2d_skeleton_attachment_change.meshed, R2dSkeletonAttachmentChangeCfg, .skeleton_read = skeleton,
                   .run = &read->run, .line = read->line, .pose_read = pose, .size_read = size);
        g_platform_guard->buf_release(pose, g_skeleton_owner);
    }
}

unsigned int r2d_skeleton_mesh_turned(const R2dSkeletonEditorCfg *args)
{
    const SkeletonEditor *const editor = &s_skeleton_editor;
    const unsigned int offered = skeleton_editor_mesh_offered();
    // a linked mesh takes the vertices of its parent, and so it does not become a region
    if ((offered != R2D_SKELETON_MESH_OFF) && (offered != R2D_SKELETON_MESH_ON))
    {
        return 0u;
    }
    MeshRead read = {.line = editor->tree[editor->attachment_row].line};
    skeleton_editor_text_used(args->key, mesh_change_made, &read, &read.run);
    const unsigned int line = skeleton_editor_run_put(args->key, &read.run);
    if (line != 0u)
    {
        // The rows take their new lines and Mesh its new state before the next bake. A new mesh is the selection of the
        // viewport, and a region is not
        skeleton_editor_tree_read();
        EMBED_CALL(r2d_skeleton_vertices.shaped, R2dSkeletonEditorCfg, .key = args->key, .line = line);
    }
    return line;
}

// The gray lines of Edit Mesh. With Deformed on, a vertex stops at the side of the
// image, and the viewport does not show that side. While a drag holds a vertex near a side, the side shows as a gray
// line, as in Spine.
//
// The mesh can bend the image. Thus the line follows the triangle at the vertex, and it is exact at the vertex

static const float *skeleton_editor_mesh_borders(unsigned int *count_out)
{
    static float s_borders[4u * REDDO2D_MESH_PLACE_SIDES];
    const SkeletonMeshEdit *const edit = &s_skeleton_mesh;
    const int shows = (edit->drag == SKELETON_MESH_DRAG_MOVE) && !skeleton_editor_mesh_flat();
    *count_out = shows ? EMBED_CALL(reddo2d_mesh_place.bordered, Reddo2dMeshPlaceCfg, .mesh_read = &edit->mesh,
                                    .vertex_picks = edit->picks, .grip = edit->grip, .lines_out = s_borders)
                       : 0u;
    return s_borders;
}

// Edit Mesh of Spine, the edit mode of the picked mesh in setup mode. It holds the mesh of
// the text, and it writes each change of a tool into the text (skeleton_editor.c).
//
// With Deformed off, the viewport shows the whole image with no deformation, and each vertex at its place on the image.
// The image is that of a mesh with a vertex in each corner. The pose bake of the editor thus reads the text with that
// mesh in place of the picked one. The place of the image in the frame stays while the mode is on.
//
// With Deformed on, the viewport shows the mesh as it looks outside of the edit mode. Each triangle then maps a place
// of the frame to its place on the image. Dim makes the image of the mesh faint, and Isolate shows no other attachment

// the alpha of the image of the mesh while Dim is on
#define MESH_DIM 0.35f

// the mesh of the text at a change, and the mesh that the change makes
static Reddo2dEditMesh s_mesh_text;
static Reddo2dEditMesh s_mesh_made;

// The read of a change: the run of the text, the line of the statement of the mesh, the change and its values. A read
// with no change takes the mesh of the text alone. Last comes 1 where the read did its work
typedef struct
{
    R2dSkeletonRun run;
    unsigned int line;
    int (*change)(const Reddo2dEditCfg *args);
    const Reddo2dEditCfg *args;
    int done;
} MeshEditRead;

static unsigned int skeleton_editor_mesh_editing(void)
{
    return (s_skeleton_mesh.on && (skeleton_editor_mesh_offered() == R2D_SKELETON_MESH_ON)) ? 1u : 0u;
}

static int skeleton_editor_mesh_flat(void)
{
    return ((s_skeleton_mesh.options & R2D_SKELETON_MESH_DEFORMED) == 0u) || s_skeleton_mesh.drawing;
}

static int skeleton_editor_mesh_viewed(void)
{
    const unsigned int options = R2D_SKELETON_MESH_DIM | R2D_SKELETON_MESH_ISOLATE;
    return (skeleton_editor_mesh_editing() != 0u) &&
           (skeleton_editor_mesh_flat() || ((s_skeleton_mesh.options & options) != 0u));
}

static int skeleton_editor_mesh_still(void)
{
    // a change of the mesh changes no pixel of the whole image, and its bake needs no new read of the art
    const int still = s_skeleton_mesh.own && skeleton_editor_mesh_viewed() && skeleton_editor_mesh_flat();
    s_skeleton_mesh.own = 0;
    return still;
}

static void skeleton_editor_mesh_placed(const float *image, float *place_out)
{
    EMBED_CALL(reddo2d_mesh_place.cornered, Reddo2dMeshPlaceCfg, .mesh_read = &s_skeleton_mesh.corners, .x = image[0],
               .y = image[1], .place_out = place_out);
}

static float skeleton_editor_mesh_image_at(const Reddo2dEditMesh *mesh, float x, float y, float *image_out)
{
    return EMBED_CALL(reddo2d_mesh_place.imaged, Reddo2dMeshPlaceCfg,
                      .mesh_read = skeleton_editor_mesh_flat() ? &s_skeleton_mesh.corners : mesh, .x = x, .y = y,
                      .place_out = image_out);
}

// the places of the vertices of the mesh in the frame, as the viewport shows them
static void mesh_places_put(void)
{
    SkeletonMeshEdit *const edit = &s_skeleton_mesh;
    const Reddo2dEditMesh *const mesh = &edit->mesh;
    if (!skeleton_editor_mesh_flat())
    {
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = edit->places, .src = mesh->set.world,
                   .bytes = 2u * mesh->set.vertices * sizeof(float));
        return;
    }
    for (unsigned int vertex = 0u; vertex < mesh->set.vertices; vertex += 1u)
    {
        const float image[2] = {mesh->uv[2u * vertex] * mesh->width, mesh->uv[(2u * vertex) + 1u] * mesh->height};
        skeleton_editor_mesh_placed(image, &edit->places[2u * vertex]);
    }
}

// The attachment of `skeleton` at the line `line` of its statement taken as a mesh into `mesh_out`, from the pose
// `pose`. The place of the attachment, or REDDO2D_NONE where it is no mesh
static unsigned int mesh_text_taken(const Reddo2dSkeleton *skeleton, const Reddo2dPose *pose, unsigned int line,
                                    Reddo2dEditMesh *mesh_out)
{
    const unsigned int at = EMBED_CALL(reddo2d_skeleton_line.found, Reddo2dSkeletonLineCfg, .skeleton_read = skeleton,
                                       .kind = REDDO2D_LINE_ATTACHMENT, .line = line);
    if (at == REDDO2D_NONE)
    {
        return REDDO2D_NONE;
    }
    float size[2];
    skeleton_editor_mesh_image_read(&skeleton->attachments[at], size);
    return EMBED_CALL(reddo2d_edit_mesh.taken, Reddo2dEditCfg, .pose_read = pose, .attachment = at,
                      .image_width = size[0], .image_height = size[1], .mesh_out = mesh_out)
               ? at
               : REDDO2D_NONE;
}

// The mesh `made` of the attachment `at` onto the run of the read, in place of the mesh of the text
static void mesh_run_made(MeshEditRead *read, const Reddo2dSkeleton *skeleton, const Reddo2dPose *pose, unsigned int at,
                          const Reddo2dEditMesh *made)
{
    const size_t room = EMBED_CALL(reddo2d_mesh_place.mesh_room, Reddo2dMeshPlaceCfg, .skeleton_read = skeleton,
                                   .length = read->run.length, .mesh_read = made);
    read->run.cell = g_platform_guard->temporary_buf_alloc(room, g_skeleton_owner);
    if (read->run.cell == NULL)
    {
        return;
    }
    VerbaLinea out = mmgr_line_over(read->run.cell, room);
    unsigned int places[2] = {0u, 0u};
    unsigned int line = 0u;
    read->done = EMBED_CALL(reddo2d_edit_mesh.written, Reddo2dEditCfg, .text = read->run.text,
                            // a text under REDDO2D_FILE_BYTES fits an unsigned int
                            .length = (unsigned int)read->run.length, .skeleton_read = skeleton, .pose_read = pose,
                            .attachment = at, .mesh_read = made, .mesh_from_read = &s_mesh_text, .out = &out,
                            .places_out = places, .lines_out = &line, .owner = g_skeleton_owner);
    EMBED_CALL(r2d_skeleton_run.made, R2dSkeletonRunCfg, .run = &read->run, .places_read = places, .bytes = out.at,
               .line = read->done ? line : 0u);
}

// The change of the read made from the mesh of the text of `skeleton`, and written onto its run
static void mesh_change_run(const Reddo2dSkeleton *skeleton, void *context)
{
    MeshEditRead *const read = (MeshEditRead *)context;
    Reddo2dPose *const pose = skeleton_editor_pose_made(skeleton);
    const unsigned int at = (pose != NULL) ? mesh_text_taken(skeleton, pose, read->line, &s_mesh_text) : REDDO2D_NONE;
    if (at != REDDO2D_NONE)
    {
        Reddo2dEditCfg args = *read->args;
        args.skeleton_read = skeleton;
        args.pose_read = pose;
        args.mesh_read = (args.mesh_read != NULL) ? args.mesh_read : &s_mesh_text;
        args.mesh_out = &s_mesh_made;
        int made = read->change(&args);
        // a new mesh has no weights: it keeps the bones of the old one, and Auto gives their weights
        if (made && (s_mesh_text.set.weighted != 0u) && (s_mesh_made.renewed != 0u))
        {
            made = skeleton_editor_weights_kept(pose, &s_mesh_text, &s_mesh_made);
        }
        if (made)
        {
            mesh_run_made(read, skeleton, pose, at, &s_mesh_made);
        }
    }
    if (pose != NULL)
    {
        g_platform_guard->buf_release(pose, g_skeleton_owner);
    }
}

// The edit mode begun on the mesh of the read: the mesh of the text, and the mesh with a vertex in each corner
static void mesh_begun(const Reddo2dSkeleton *skeleton, void *context)
{
    MeshEditRead *const read = (MeshEditRead *)context;
    Reddo2dPose *const pose = skeleton_editor_pose_made(skeleton);
    if (pose == NULL)
    {
        return;
    }
    SkeletonMeshEdit *const edit = &s_skeleton_mesh;
    read->done = (mesh_text_taken(skeleton, pose, read->line, &edit->mesh) != REDDO2D_NONE) &&
                 EMBED_CALL(reddo2d_edit_mesh.cornered, Reddo2dEditCfg, .skeleton_read = skeleton, .pose_read = pose,
                            .mesh_read = &edit->mesh, .mesh_out = &edit->corners);
    g_platform_guard->buf_release(pose, g_skeleton_owner);
}

static unsigned int skeleton_editor_mesh_line_changed(const char *key, unsigned int line,
                                                      int (*change)(const Reddo2dEditCfg *args),
                                                      const Reddo2dEditCfg *args, unsigned int drag)
{
    MeshEditRead read = {.line = line, .change = change, .args = args};
    skeleton_editor_text_used(key, mesh_change_run, &read, &read.run);
    read.run.drag = drag;
    return skeleton_editor_run_put(key, &read.run);
}

static int skeleton_editor_mesh_changed(int (*change)(const Reddo2dEditCfg *args), const Reddo2dEditCfg *args,
                                        unsigned int drag)
{
    SkeletonEditor *const editor = &s_skeleton_editor;
    if (skeleton_editor_mesh_offered() != R2D_SKELETON_MESH_ON)
    {
        return 0;
    }
    R2dSkeletonTreeRow *const row = &editor->tree[editor->attachment_row];
    const unsigned int line = skeleton_editor_mesh_line_changed(editor->key, row->line, change, args, drag);
    if (line == 0u)
    {
        return 0;
    }
    SkeletonMeshEdit *const edit = &s_skeleton_mesh;
    row->line = line;
    if (edit->on)
    {
        edit->own = 1;
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = &edit->mesh, .src = &s_mesh_made, .bytes = sizeof(Reddo2dEditMesh));
        mesh_places_put();
    }
    // the cursor stays on the statement of the mesh, and the mesh stays the pick
    char why[ERR_MSG_MAX_LEN];
    VerbaLinea err_msg = mmgr_line_over(why, sizeof(why));
    const ViewInput placed = {.type = VIEW_POSITION, .row = (unsigned long long)line - 1ULL};
    (void)EMBED_CALL(view_input_table.input, ViewInputCfg, .key = editor->key, .input = &placed, .err_msg = &err_msg);
    if (drag == VIEW_DRAG_NONE)
    {
        // the rows after the mesh take their new lines before the next bake. A drag reads them at its release
        skeleton_editor_tree_read();
    }
    return 1;
}

static void skeleton_editor_mesh_followed(const Reddo2dSkeleton *skeleton)
{
    SkeletonMeshEdit *const edit = &s_skeleton_mesh;
    if ((skeleton_editor_mesh_editing() == 0u) || (edit->drag != SKELETON_MESH_DRAG_NONE))
    {
        return;
    }
    Reddo2dPose *const pose = skeleton_editor_pose_made(skeleton);
    if (pose == NULL)
    {
        return;
    }
    const unsigned int line = s_skeleton_editor.tree[s_skeleton_editor.attachment_row].line;
    const unsigned int vertices = edit->mesh.set.vertices;
    const int taken = mesh_text_taken(skeleton, pose, line, &edit->mesh) != REDDO2D_NONE;
    g_platform_guard->buf_release(pose, g_skeleton_owner);
    if (!taken)
    {
        skeleton_editor_mesh_dropped();
        return;
    }
    if (vertices != edit->mesh.set.vertices)
    {
        // the bits name vertices of another list
        EMBED_CALL(memor.set, MemoriaCfg, .dst = edit->picks, .val = 0, .bytes = sizeof(edit->picks));
    }
    mesh_places_put();
}

static void skeleton_editor_mesh_reviewed(void)
{
    mesh_places_put();
    // the pose bake reads the text again as the viewport now shows it, or goes where the store has the frame
    skeleton_editor_changes_cleared();
    skeleton_editor_frame_read();
}

static void skeleton_editor_mesh_dropped(void)
{
    s_skeleton_mesh.on = 0;
    s_skeleton_mesh.tracing = 0;
    skeleton_editor_mesh_tools_ended();
}

// the edit mode ended, and the viewport back to the frame of the store
static void mesh_ended(void)
{
    skeleton_editor_mesh_dropped();
    skeleton_editor_changes_cleared();
    skeleton_editor_frame_read();
}

static int skeleton_editor_mesh_left(void)
{
    // a press on another row, a move of the cursor and animate mode each end the edit mode
    const int left = s_skeleton_mesh.on && (skeleton_editor_mesh_editing() == 0u);
    if (left)
    {
        mesh_ended();
    }
    return left;
}

void r2d_skeleton_mesh_edited(const R2dSkeletonEditorCfg *args)
{
    SkeletonMeshEdit *const edit = &s_skeleton_mesh;
    if (edit->on)
    {
        mesh_ended();
        return;
    }
    const SkeletonEditor *const editor = &s_skeleton_editor;
    if (skeleton_editor_mesh_offered() != R2D_SKELETON_MESH_ON)
    {
        return;
    }
    MeshEditRead read = {.line = editor->tree[editor->attachment_row].line};
    skeleton_editor_text_used(editor->key, mesh_begun, &read, NULL);
    if (!read.done)
    {
        return;
    }
    skeleton_editor_mesh_tools_ended();
    edit->on = 1;
    edit->own = 0;
    edit->tool = R2D_SKELETON_MESH_MODIFY;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = edit->picks, .val = 0, .bytes = sizeof(edit->picks));
    // the bits of the viewport can name vertices that an edit deletes
    (void)r2d_skeleton_vertices_emptied(args);
    skeleton_editor_mesh_reviewed();
}

static void skeleton_editor_mesh_posed(const Reddo2dSkeleton *skeleton, Reddo2dPose *pose)
{
    if (!skeleton_editor_mesh_viewed())
    {
        return;
    }
    const unsigned int slot = s_skeleton_mesh.mesh.set.slot;
    const unsigned int options = s_skeleton_mesh.options;
    for (unsigned int at = 0u; at < skeleton->count.slots; at += 1u)
    {
        const int hides = (at != slot) && ((options & R2D_SKELETON_MESH_ISOLATE) != 0u);
        pose->slots[at].attachment = hides ? REDDO2D_NONE : pose->slots[at].attachment;
    }
    // the edit mode shows its mesh also where the `slot` shows another attachment
    pose->slots[slot].attachment = s_skeleton_mesh.mesh.set.attachment;
    pose->slots[slot].color[3] *= ((options & R2D_SKELETON_MESH_DIM) != 0u) ? MESH_DIM : 1.0f;
}

// The text of the read with the corners of the image in place of its mesh, given to the pose bake
static void mesh_corners_put(const Reddo2dSkeleton *skeleton, void *context)
{
    MeshEditRead *const read = (MeshEditRead *)context;
    Reddo2dPose *const pose = skeleton_editor_pose_made(skeleton);
    const unsigned int at = (pose != NULL) ? mesh_text_taken(skeleton, pose, read->line, &s_mesh_text) : REDDO2D_NONE;
    if (at != REDDO2D_NONE)
    {
        mesh_run_made(read, skeleton, pose, at, &s_skeleton_mesh.corners);
    }
    if (pose != NULL)
    {
        g_platform_guard->buf_release(pose, g_skeleton_owner);
    }
}

static void skeleton_editor_mesh_text(const EachTextLengthCfg *args)
{
    if (!skeleton_editor_mesh_viewed() || !skeleton_editor_mesh_flat())
    {
        skeleton_editor_pose_begun(args);
        return;
    }
    const SkeletonEditor *const editor = &s_skeleton_editor;
    MeshEditRead read = {.run = {.text = args->text, .length = args->length},
                         .line = editor->tree[editor->attachment_row].line};
    (void)EMBED_CALL(r2d_skeleton_run.read, R2dSkeletonRunCfg, .text = args->text, .length = args->length,
                     .use = mesh_corners_put, .context = &read, .owner = g_skeleton_owner);
    if (read.run.line != 0u)
    {
        unsigned long long length = 0ULL;
        char *const whole = EMBED_CALL(r2d_skeleton_run.spliced, R2dSkeletonRunCfg, .run = &read.run,
                                       .owner = g_skeleton_owner, .length_out = &length);
        if (whole != NULL)
        {
            skeleton_editor_pose_begun(&(EachTextLengthCfg){.text = whole, .length = length, .context = NULL});
            g_platform_guard->buf_release(whole, g_skeleton_owner);
        }
    }
    if (read.run.cell != NULL)
    {
        g_platform_guard->buf_release(read.run.cell, g_skeleton_owner);
    }
}

// A mesh outside of Edit Mesh. The viewport draws the edges and the vertices of the
// selected mesh, and of each mesh with Wireframe on. The tools of the toolbar work on a selected mesh as they work on a
// path (skeleton_editor.c).
//
// A mesh has vertices alone, and its rotation and its scale are for the user, as in Spine. Rotate and Scale on the
// whole mesh move its vertices and change `rotation`, `scaleX` and `scaleY` of its statement. Freeze takes the three
// keys out, and the vertices stay

// The most meshes whose edges the viewport draws, and the room of the places of their triangles and manual edges. The
// selected mesh comes first, and a mesh past the room draws no edges
#define MESH_WIRES 64u
#define MESH_WIRE_PLACES 65536u

// the write of a block of an attachment that the next replace of the view takes
static R2dSkeletonVertexWrite s_vertex_write;

static R2dSkeletonWire s_wires[MESH_WIRES];
static unsigned int s_wire_count;
static unsigned int s_wire_place[MESH_WIRE_PLACES];
static unsigned int s_wire_places;

// the `count` places of vertices from the number `first` of `skeleton`, kept in the room of the wires
static const unsigned int *wire_places_kept(const Reddo2dSkeleton *skeleton, unsigned int first, unsigned int count)
{
    unsigned int *const kept = &s_wire_place[s_wire_places];
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        // the read keeps each place of a vertex a whole number that is not past the count of the vertices
        kept[at] = (unsigned int)skeleton->numbers[first + at];
    }
    s_wire_places += count;
    return kept;
}

// The edges of the attachment `at` of `skeleton` kept, where it is a mesh and the room holds them. A linked mesh has
// the edges of its parent
static void wire_kept(const Reddo2dSkeleton *skeleton, unsigned int at)
{
    const Reddo2dAttachment *const own = &skeleton->attachments[at];
    const Reddo2dMeshSourceCfg source = {.skeleton_read = skeleton, .attachment = at};
    const Reddo2dAttachment *const mesh = reddo2d_mesh_source.of(&source);
    const unsigned int room = MESH_WIRE_PLACES - s_wire_places;
    if ((mesh->type != REDDO2D_ATTACHMENT_MESH) || (s_wire_count == MESH_WIRES) || (mesh->triangles > room) ||
        (mesh->edges > (room - mesh->triangles)))
    {
        return;
    }
    const unsigned int hull = reddo2d_mesh_source.hull(&source);
    const unsigned int *const triangle = wire_places_kept(skeleton, mesh->first_triangle, mesh->triangles);
    const unsigned int *const edge = wire_places_kept(skeleton, mesh->first_edge, mesh->edges);
    s_wires[s_wire_count] = (R2dSkeletonWire){.attachment = at,
                                              .wireframe = (own->value[REDDO2D_ATTACHMENT_WIREFRAME] != 0.0) ? 1u : 0u,
                                              .shared = reddo2d_mesh_source.shared(&source) ? 1u : 0u,
                                              .vertices = mesh->vertices,
                                              .hull = (hull != 0u) ? hull : mesh->vertices,
                                              .edge = edge,
                                              .edges = mesh->edges / 2u,
                                              .triangle = triangle,
                                              .triangles = mesh->triangles / 3u};
    s_wire_count += 1u;
}

static void skeleton_editor_wires_read(const Reddo2dSkeleton *skeleton, unsigned int selected)
{
    skeleton_editor_ghosts_read(skeleton);
    s_wire_count = 0u;
    s_wire_places = 0u;
    if (selected != REDDO2D_NONE)
    {
        wire_kept(skeleton, selected);
    }
    for (unsigned int at = 0u; at < skeleton->count.attachments; at += 1u)
    {
        const int picked = skeleton_editor_slot_picked(skeleton_editor_attachment_slot(at));
        if ((at != selected) && (picked || (skeleton->attachments[at].value[REDDO2D_ATTACHMENT_WIREFRAME] != 0.0)))
        {
            wire_kept(skeleton, at);
        }
    }
}

static void skeleton_editor_wires_shown(R2dSkeletonEditorShown *shown)
{
    shown->wires = s_wires;
    shown->wire_count = s_wire_count;
}

static unsigned int skeleton_editor_wire_shared(unsigned int attachment)
{
    unsigned int shared = 0u;
    for (unsigned int at = 0u; at < s_wire_count; at += 1u)
    {
        shared |= (s_wires[at].attachment == attachment) ? s_wires[at].shared : 0u;
    }
    return shared;
}

static int skeleton_editor_mesh_shaped(void)
{
    return (s_skeleton_editor.shape != 0u) && (s_skeleton_editor.shape_type == REDDO2D_ATTACHMENT_MESH);
}

int r2d_skeleton_vertices_emptied(const R2dSkeletonEditorCfg *args)
{
    (void)args;
    unsigned long long *const picks = s_skeleton_editor.vertex_picks;
    unsigned long long picked = 0ULL;
    for (unsigned int word = 0u; word < REDDO2D_EDIT_VERTEX_WORDS; word += 1u)
    {
        picked |= picks[word];
    }
    const int empties = skeleton_editor_mesh_shaped() && (picked != 0ULL);
    if (empties)
    {
        EMBED_CALL(memor.set, MemoriaCfg, .dst = picks, .val = 0, .bytes = sizeof(s_skeleton_editor.vertex_picks));
    }
    return empties;
}

static void skeleton_editor_mesh_shape_put(const R2dSkeletonVertexRead *read, const Reddo2dSkeleton *skeleton,
                                           const Reddo2dEditVertices *made, unsigned int line, const float *transform)
{
    const Reddo2dEditCfg values = {.transform_read = transform};
    (void)EMBED_CALL(r2d_skeleton_vertex_text.put, R2dSkeletonVertexTextCfg, .read = read, .skeleton_read = skeleton,
                     .vertices_read = made, .line = line, .head = reddo2d_edit_mesh.transformed, .values_read = &values,
                     .write_out = &s_vertex_write);
}

// The statement of the mesh at the line of the read written again, with no transform or with `wireframe` turned. That
// of a linked mesh takes `timelines` turned
static void mesh_head_put(const Reddo2dSkeleton *skeleton, void *context)
{
    const R2dSkeletonVertexRead *const read = (const R2dSkeletonVertexRead *)context;
    (void)EMBED_CALL(r2d_skeleton_vertex_text.stated, R2dSkeletonVertexTextCfg, .read = read, .skeleton_read = skeleton,
                     .change = read->at, .write_out = &s_vertex_write);
}

// the change `change` of the statement of the picked mesh of the tree. 1 where the text changed
static int mesh_head_changed(const char *key, unsigned int change)
{
    const SkeletonEditor *const editor = &s_skeleton_editor;
    const unsigned int offered =
        (change == R2D_SKELETON_MESH_INHERITS) ? R2D_SKELETON_MESH_LINKED : R2D_SKELETON_MESH_ON;
    if (skeleton_editor_mesh_offered() != offered)
    {
        return 0;
    }
    R2dSkeletonVertexRead read = {
        .use = mesh_head_put, .line = editor->tree[editor->attachment_row].line, .at = change};
    skeleton_editor_vertices_write_emptied();
    skeleton_editor_vertices_each(key, &read);
    if (!skeleton_editor_vertices_replaced(key, VIEW_DRAG_NONE))
    {
        return 0;
    }
    // the row and the edges take the new statement before the next bake
    skeleton_editor_tree_read();
    return 1;
}

int r2d_skeleton_mesh_frozen(const R2dSkeletonEditorCfg *args)
{
    return mesh_head_changed(args->key, R2D_SKELETON_MESH_FREEZES);
}

int r2d_skeleton_mesh_wired(const R2dSkeletonEditorCfg *args)
{
    return mesh_head_changed(args->key, R2D_SKELETON_MESH_WIRES);
}

int r2d_skeleton_mesh_inherited(const R2dSkeletonEditorCfg *args)
{
    return mesh_head_changed(args->key, R2D_SKELETON_MESH_INHERITS);
}

// The tools of Edit Mesh of Spine. Modify moves the selected vertices on the image.
// Create puts a new vertex at a press, and a drag from a vertex makes a manual edge. Delete deletes vertices and manual
// edges. A double press on a vertex deletes it with each tool, and a right press changes the tool.
//
// An edge follows the pointer, and the release writes it. It ends at the vertex under the pointer, or at a new vertex.
// Shift takes no vertex, and keeps the edge level or upright.
//
// New makes a hull from the places that the user presses. The mesh of the text stays until the hull closes, by a press
// on its first vertex or on New again

// the least vertices of a hull
#define MESH_HULL 3u

static void skeleton_editor_mesh_tools_ended(void)
{
    s_skeleton_mesh.drag = SKELETON_MESH_DRAG_NONE;
    s_skeleton_mesh.moved = 0;
    s_skeleton_mesh.written = 0;
    s_skeleton_mesh.drawing = 0;
    s_skeleton_mesh.drawn_count = 0u;
}

// the selection of the vertices emptied, and the vertex `vertex` selected where it is inside the bound
static void mesh_picks_put(unsigned int vertex)
{
    unsigned long long *const picks = s_skeleton_mesh.picks;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = picks, .val = 0, .bytes = sizeof(s_skeleton_mesh.picks));
    if (vertex < REDDO2D_EDIT_VERTICES)
    {
        picks[vertex / 64u] = 1ULL << (vertex % 64u);
    }
}

// the bit of the vertex `vertex` in the selection
static int mesh_picked(unsigned int vertex)
{
    return ((s_skeleton_mesh.picks[vertex / 64u] >> (vertex % 64u)) & 1ULL) != 0ULL;
}

// the places of the hull of New in the frame
static void mesh_drawn_placed(void)
{
    SkeletonMeshEdit *const edit = &s_skeleton_mesh;
    for (unsigned int vertex = 0u; vertex < edit->drawn_count; vertex += 1u)
    {
        skeleton_editor_mesh_placed(&edit->drawn[2u * vertex], &edit->drawn_places[2u * vertex]);
    }
}

// the vertex `vertex` of New put at the place `image`, inside the image
static void mesh_drawn_put(unsigned int vertex, const float *image)
{
    SkeletonMeshEdit *const edit = &s_skeleton_mesh;
    edit->drawn[2u * vertex] = arith_min_f32(arith_max_f32(image[0], 0.0f), edit->corners.width);
    edit->drawn[(2u * vertex) + 1u] = arith_min_f32(arith_max_f32(image[1], 0.0f), edit->corners.height);
    skeleton_editor_mesh_placed(&edit->drawn[2u * vertex], &edit->drawn_places[2u * vertex]);
}

// New begun or ended. The viewport shows the whole image while it is on
static void mesh_drawing_put(int drawing)
{
    skeleton_editor_mesh_tools_ended();
    s_skeleton_mesh.drawing = drawing;
    mesh_picks_put(REDDO2D_NONE);
    skeleton_editor_mesh_reviewed();
}

// The hull of New closed into the text. 1, or 0 where its places give no hull, and New then goes on
static int mesh_drawn_closed(void)
{
    SkeletonMeshEdit *const edit = &s_skeleton_mesh;
    const Reddo2dEditCfg args = {.places_read = edit->drawn, .count = edit->drawn_count};
    if (!skeleton_editor_mesh_changed(reddo2d_edit_mesh.drawn, &args, VIEW_DRAG_NONE))
    {
        return 0;
    }
    mesh_drawing_put(0);
    return 1;
}

int r2d_skeleton_mesh_picked(const R2dSkeletonEditorCfg *args)
{
    SkeletonMeshEdit *const edit = &s_skeleton_mesh;
    if ((skeleton_editor_mesh_editing() == 0u) || (args->at >= R2D_SKELETON_MESH_WORDS))
    {
        return 0;
    }
    if (args->at >= R2D_SKELETON_MESH_TOOLS)
    {
        edit->options ^= 1u << (args->at - R2D_SKELETON_MESH_TOOLS);
        skeleton_editor_mesh_reviewed();
        return 0;
    }
    const int traces = args->at == R2D_SKELETON_MESH_TRACE;
    // each other tool closes the settings of Trace
    edit->tracing = edit->tracing && traces;
    if (args->at == R2D_SKELETON_MESH_NEW)
    {
        // a press on New while it is on closes the hull, and a hull with too few vertices goes
        if (edit->drawing && (edit->drawn_count >= MESH_HULL))
        {
            return mesh_drawn_closed();
        }
        mesh_drawing_put(!edit->drawing);
        return 0;
    }
    if (edit->drawing)
    {
        mesh_drawing_put(0);
    }
    if (args->at <= R2D_SKELETON_MESH_DELETE)
    {
        edit->tool = args->at;
        return 0;
    }
    if (traces)
    {
        return skeleton_editor_mesh_trace_turned();
    }
    const Reddo2dEditCfg none = {.mesh_read = NULL};
    const int changed = skeleton_editor_mesh_changed(
        (args->at == R2D_SKELETON_MESH_RESET) ? reddo2d_edit_mesh.cornered : reddo2d_edit_mesh.generated, &none,
        VIEW_DRAG_NONE);
    if (changed)
    {
        mesh_picks_put(REDDO2D_NONE);
    }
    return changed;
}

int r2d_skeleton_mesh_reset(const R2dSkeletonEditorCfg *args)
{
    (void)args;
    const Reddo2dEditCfg none = {.mesh_read = NULL};
    return skeleton_editor_mesh_changed(reddo2d_edit_mesh.reset, &none, VIEW_DRAG_NONE);
}

void r2d_skeleton_mesh_switched(const R2dSkeletonEditorCfg *args)
{
    (void)args;
    if (s_skeleton_mesh.drawing)
    {
        mesh_drawing_put(0);
        return;
    }
    s_skeleton_mesh.tool =
        (s_skeleton_mesh.tool >= R2D_SKELETON_MESH_DELETE) ? R2D_SKELETON_MESH_MODIFY : (s_skeleton_mesh.tool + 1u);
}

// The selected vertices deleted, or the vertex `vertex` alone where the selection does not hold it. 1 where the text
// changed
static int mesh_vertices_deleted(unsigned int vertex)
{
    if ((vertex != REDDO2D_NONE) && !mesh_picked(vertex))
    {
        mesh_picks_put(vertex);
    }
    const Reddo2dEditCfg args = {.vertex_picks = s_skeleton_mesh.picks};
    const int deleted = skeleton_editor_mesh_changed(reddo2d_edit_mesh.vertices_deleted, &args, VIEW_DRAG_NONE);
    if (deleted)
    {
        mesh_picks_put(REDDO2D_NONE);
    }
    return deleted;
}

int r2d_skeleton_mesh_deleted(const R2dSkeletonEditorCfg *args)
{
    (void)args;
    return (skeleton_editor_mesh_editing() != 0u) && !s_skeleton_mesh.drawing && mesh_vertices_deleted(REDDO2D_NONE);
}

// A press of New at the place `image` on the image, with `grip` its reach in the frame
static unsigned int mesh_drawn_pressed(const R2dSkeletonEditorCfg *args, const float *image)
{
    SkeletonMeshEdit *const edit = &s_skeleton_mesh;
    const unsigned int found =
        EMBED_CALL(reddo2d_mesh_place.nearest, Reddo2dMeshPlaceCfg, .places_read = edit->drawn_places,
                   .count = edit->drawn_count, .x = args->x, .y = args->y, .grip = args->grip);
    // a double press deletes the vertex, and the first press of it on the first vertex closes the hull before
    if ((found == 0u) && (edit->drawn_count >= MESH_HULL))
    {
        return mesh_drawn_closed() ? R2D_SKELETON_PATH_EDITED : R2D_SKELETON_PATH_REFUSED;
    }
    if ((found != REDDO2D_NONE) && (args->at >= 2u))
    {
        const size_t rest = 2u * (size_t)(edit->drawn_count - found - 1u) * sizeof(float);
        EMBED_CALL(memor.move_down, MemoriaCfg, .dst = &edit->drawn[2u * found], .src = &edit->drawn[2u * (found + 1u)],
                   .bytes = rest);
        edit->drawn_count -= 1u;
        mesh_drawn_placed();
        return R2D_SKELETON_PATH_PICKED;
    }
    if ((found == REDDO2D_NONE) && (edit->drawn_count >= REDDO2D_EDIT_VERTICES))
    {
        return R2D_SKELETON_PATH_REFUSED;
    }
    edit->vertex = (found != REDDO2D_NONE) ? found : edit->drawn_count;
    if (found == REDDO2D_NONE)
    {
        edit->drawn_count += 1u;
        mesh_drawn_put(edit->vertex, image);
    }
    edit->drag = SKELETON_MESH_DRAG_NEW;
    return R2D_SKELETON_PATH_PICKED;
}

// A drag `drag` begun at the press of `args`, whose place on the image is `image`. `written` is 1 where the press wrote
static void mesh_drag_begun(const R2dSkeletonEditorCfg *args, const float *image, unsigned int drag, int written)
{
    SkeletonMeshEdit *const edit = &s_skeleton_mesh;
    edit->drag = drag;
    edit->moved = 0;
    edit->written = written;
    edit->press[0] = args->x;
    edit->press[1] = args->y;
    edit->pressed[0] = image[0];
    edit->pressed[1] = image[1];
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = &edit->begun, .src = &edit->mesh, .bytes = sizeof(Reddo2dEditMesh));
}

// The press on the vertex `vertex`: its selection, and the drag that the tool gives it
static unsigned int mesh_vertex_pressed(const R2dSkeletonEditorCfg *args, unsigned int vertex, const float *image)
{
    SkeletonMeshEdit *const edit = &s_skeleton_mesh;
    if (args->adds)
    {
        edit->picks[vertex / 64u] ^= 1ULL << (vertex % 64u);
        return R2D_SKELETON_PATH_PICKED;
    }
    if ((edit->tool == R2D_SKELETON_MESH_DELETE) || (args->at >= 2u))
    {
        return mesh_vertices_deleted(vertex) ? R2D_SKELETON_PATH_EDITED : R2D_SKELETON_PATH_REFUSED;
    }
    const int creates = edit->tool == R2D_SKELETON_MESH_CREATE;
    if (creates || !mesh_picked(vertex))
    {
        mesh_picks_put(vertex);
    }
    edit->vertex = vertex;
    mesh_drag_begun(args, image, creates ? SKELETON_MESH_DRAG_EDGE : SKELETON_MESH_DRAG_MOVE, 0);
    return R2D_SKELETON_PATH_PICKED;
}

// A press off each vertex. It selects the edge under it, and Shift selects its edge loop, as in Spine. Ctrl adds them
// to the selection. With no Ctrl, a drag then moves the selected vertices. A press on no edge begins a box
static unsigned int mesh_edge_pressed(const R2dSkeletonEditorCfg *args, const float *image)
{
    SkeletonMeshEdit *const edit = &s_skeleton_mesh;
    unsigned long long picks[REDDO2D_EDIT_VERTEX_WORDS] = {0ULL};
    const int found = (edit->tool == R2D_SKELETON_MESH_MODIFY) &&
                      EMBED_CALL(reddo2d_edit_mesh.edge_picked, Reddo2dEditCfg, .mesh_read = &edit->mesh, .x = image[0],
                                 .y = image[1], .grip = edit->grip, .picks_out = picks,
                                 .options = ((args->keep & REDDO2D_EDIT_ANGLE) != 0u) ? REDDO2D_MESH_LOOP : 0u);
    if (!args->adds)
    {
        mesh_picks_put(REDDO2D_NONE);
    }
    for (unsigned int word = 0u; word < REDDO2D_EDIT_VERTEX_WORDS; word += 1u)
    {
        edit->picks[word] |= picks[word];
    }
    if (found && !args->adds)
    {
        mesh_drag_begun(args, image, SKELETON_MESH_DRAG_MOVE, 0);
    }
    return found ? R2D_SKELETON_PATH_PICKED : R2D_SKELETON_PATH_PASSED;
}

unsigned int r2d_skeleton_mesh_pressed(const R2dSkeletonEditorCfg *args)
{
    SkeletonMeshEdit *const edit = &s_skeleton_mesh;
    if (skeleton_editor_mesh_editing() == 0u)
    {
        return R2D_SKELETON_PATH_PASSED;
    }
    float image[2] = {0.0f, 0.0f};
    const float scale = skeleton_editor_mesh_image_at(&edit->mesh, args->x, args->y, image);
    edit->grip = args->grip * scale;
    if (edit->drawing)
    {
        return mesh_drawn_pressed(args, image);
    }
    const int creates = (edit->tool == R2D_SKELETON_MESH_CREATE) && !args->adds;
    // Shift of Create takes no vertex
    const int free = creates && ((args->keep & REDDO2D_EDIT_ANGLE) != 0u);
    const unsigned int vertex =
        free ? REDDO2D_NONE
             : EMBED_CALL(reddo2d_mesh_place.nearest, Reddo2dMeshPlaceCfg, .places_read = edit->places,
                          .count = edit->mesh.set.vertices, .x = args->x, .y = args->y, .grip = args->grip);
    if (vertex != REDDO2D_NONE)
    {
        return mesh_vertex_pressed(args, vertex, image);
    }
    if (creates)
    {
        unsigned int made = REDDO2D_NONE;
        const Reddo2dEditCfg change = {.x = image[0], .y = image[1], .grip = edit->grip, .lines_out = &made};
        if (!skeleton_editor_mesh_changed(reddo2d_edit_mesh.vertex_made, &change, VIEW_DRAG_BEGUN))
        {
            return R2D_SKELETON_PATH_REFUSED;
        }
        mesh_picks_put(made);
        edit->vertex = made;
        mesh_drag_begun(args, image, SKELETON_MESH_DRAG_EDGE, 1);
        return R2D_SKELETON_PATH_EDITED;
    }
    const unsigned int edge = ((edit->tool == R2D_SKELETON_MESH_DELETE) && !args->adds)
                                  ? EMBED_CALL(reddo2d_edit_mesh.edge_found, Reddo2dEditCfg, .mesh_read = &edit->mesh,
                                               .x = image[0], .y = image[1], .grip = edit->grip)
                                  : REDDO2D_NONE;
    if (edge != REDDO2D_NONE)
    {
        const Reddo2dEditCfg change = {.edge = edge};
        const int goes = skeleton_editor_mesh_changed(reddo2d_edit_mesh.edge_deleted, &change, VIEW_DRAG_NONE) != 0;
        if (!goes)
        {
            skeleton_editor_toasted(&(R2dSkeletonToast){.action = "Delete", .things = {"Edges", NULL}});
        }
        return goes ? R2D_SKELETON_PATH_EDITED : R2D_SKELETON_PATH_REFUSED;
    }
    return mesh_edge_pressed(args, image);
}

static int skeleton_editor_mesh_held(void)
{
    return s_skeleton_mesh.drag != SKELETON_MESH_DRAG_NONE;
}

// The end of the new edge put at the place `x`, `y` of the frame. It takes the vertex under the pointer. Shift takes
// none, and keeps the edge level or upright in the frame
static void mesh_edge_followed(float x, float y, float grip, unsigned int keep)
{
    SkeletonMeshEdit *const edit = &s_skeleton_mesh;
    const float *const from = &edit->places[2u * edit->vertex];
    const int straight = (keep & REDDO2D_EDIT_ANGLE) != 0u;
    const int level = arith_abs_f32(x - from[0]) >= arith_abs_f32(y - from[1]);
    edit->target = straight ? REDDO2D_NONE
                            : EMBED_CALL(reddo2d_mesh_place.nearest, Reddo2dMeshPlaceCfg, .places_read = edit->places,
                                         .count = edit->mesh.set.vertices, .x = x, .y = y, .grip = grip);
    const int joins = edit->target != REDDO2D_NONE;
    edit->end[0] = joins ? edit->places[2u * edit->target] : ((straight && !level) ? from[0] : x);
    edit->end[1] = joins ? edit->places[(2u * edit->target) + 1u] : ((straight && level) ? from[1] : y);
}

static int skeleton_editor_mesh_dragged(float x, float y, float grip, unsigned int keep)
{
    SkeletonMeshEdit *const edit = &s_skeleton_mesh;
    const Reddo2dEditMesh *const mesh = (edit->drag == SKELETON_MESH_DRAG_MOVE) ? &edit->begun : &edit->mesh;
    float image[2] = {0.0f, 0.0f};
    // the view gives the move of a setting of Trace as a share, and not as a place of the frame
    if ((edit->drag == SKELETON_MESH_DRAG_TRACE) || (skeleton_editor_mesh_image_at(mesh, x, y, image) == 0.0f))
    {
        return 0;
    }
    if (edit->drag == SKELETON_MESH_DRAG_NEW)
    {
        mesh_drawn_put(edit->vertex, image);
        return 1;
    }
    const float across = x - edit->press[0];
    const float down = y - edit->press[1];
    if (edit->drag == SKELETON_MESH_DRAG_EDGE)
    {
        // a hand that shakes inside the reach of the press makes no edge
        edit->moved = edit->moved || (((across * across) + (down * down)) > (grip * grip));
        mesh_edge_followed(x, y, grip, keep);
        return edit->moved;
    }
    // a move that stays at the press writes nothing until the drag writes once
    if (!edit->written && (across == 0.0f) && (down == 0.0f))
    {
        return 0;
    }
    const Reddo2dEditCfg args = {.mesh_read = &edit->begun,
                                 .vertex_picks = edit->picks,
                                 .x = image[0] - edit->pressed[0],
                                 .y = image[1] - edit->pressed[1],
                                 .options = skeleton_editor_mesh_flat() ? 0u : REDDO2D_MESH_DEFORMED};
    const int taken =
        skeleton_editor_mesh_changed(reddo2d_edit_mesh.moved, &args, edit->written ? VIEW_DRAG_MOVED : VIEW_DRAG_BEGUN);
    edit->written = edit->written || taken;
    return taken;
}

// A new vertex at the end of the edge, and the edge from the vertex of `args` to it. The shares of the vertices are
// those that the new vertex gives, as an edge changes no vertex
static int mesh_edge_drawn(const Reddo2dEditCfg *args)
{
    static Reddo2dEditMesh s_step;
    unsigned int made = 0u;
    Reddo2dEditCfg step = *args;
    step.mesh_out = &s_step;
    step.lines_out = &made;
    if (!reddo2d_edit_mesh.vertex_made(&step))
    {
        return 0;
    }
    step = *args;
    step.mesh_read = &s_step;
    // a new vertex of the hull moves each vertex after it on by one place
    step.vertex = args->vertex + ((args->vertex >= made) ? 1u : 0u);
    step.vertex_to = made;
    if (reddo2d_edit_mesh.edge_made(&step))
    {
        return 1;
    }
    // two vertices that follow each other on the hull have their edge already, and the vertex stays
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = args->mesh_out, .src = &s_step, .bytes = sizeof(Reddo2dEditMesh));
    return 1;
}

static void skeleton_editor_mesh_released(void)
{
    SkeletonMeshEdit *const edit = &s_skeleton_mesh;
    const unsigned int drag = edit->drag;
    const int moved = edit->moved;
    int written = edit->written;
    edit->drag = SKELETON_MESH_DRAG_NONE;
    edit->moved = 0;
    edit->written = 0;
    const int ends = (drag == SKELETON_MESH_DRAG_EDGE) && moved && (edit->target != edit->vertex);
    if (ends)
    {
        const int joins = edit->target != REDDO2D_NONE;
        float image[2] = {0.0f, 0.0f};
        (void)skeleton_editor_mesh_image_at(&edit->mesh, edit->end[0], edit->end[1], image);
        const Reddo2dEditCfg args = {
            .vertex = edit->vertex, .vertex_to = edit->target, .x = image[0], .y = image[1], .grip = edit->grip};
        // the vertex of the press and its edge undo as one step
        const int made = skeleton_editor_mesh_changed(joins ? reddo2d_edit_mesh.edge_made : mesh_edge_drawn, &args,
                                                      written ? VIEW_DRAG_MOVED : VIEW_DRAG_BEGUN);
        written = written || made;
        mesh_picks_put(made ? REDDO2D_NONE : edit->vertex);
    }
    if (written)
    {
        // the rows after the mesh take their new lines
        skeleton_editor_tree_read();
    }
}

static int skeleton_editor_mesh_boxed(const float *box, int adds)
{
    SkeletonMeshEdit *const edit = &s_skeleton_mesh;
    if (skeleton_editor_mesh_editing() == 0u)
    {
        return 0;
    }
    if (!adds)
    {
        mesh_picks_put(REDDO2D_NONE);
    }
    EMBED_CALL(reddo2d_box_select.picked, Reddo2dBoxSelectCfg, .box = skeleton_editor_box(box),
               .places_read = edit->places, .count = edit->mesh.set.vertices, .picks_out = edit->picks);
    return 1;
}

static void skeleton_editor_mesh_shown(R2dSkeletonMeshShown *shown)
{
    static float s_line[4];
    const SkeletonMeshEdit *const edit = &s_skeleton_mesh;
    *shown = (R2dSkeletonMeshShown){.editing = skeleton_editor_mesh_editing()};
    if (shown->editing == 0u)
    {
        return;
    }
    shown->tool = edit->drawing ? R2D_SKELETON_MESH_NEW : edit->tool;
    shown->options = edit->options;
    shown->open = edit->drawing ? 1u : 0u;
    shown->places = edit->drawing ? edit->drawn_places : edit->places;
    shown->vertices = edit->drawing ? edit->drawn_count : edit->mesh.set.vertices;
    shown->hull = edit->drawing ? edit->drawn_count : edit->mesh.hull;
    shown->edge = edit->mesh.edge;
    shown->edges = edit->drawing ? 0u : edit->mesh.edges;
    shown->triangle = edit->mesh.triangle;
    shown->triangles = edit->drawing ? 0u : edit->mesh.triangles;
    shown->picks = edit->picks;
    shown->border = skeleton_editor_mesh_borders(&shown->borders);
    shown->shared = skeleton_editor_wire_shared(edit->mesh.set.attachment);
    skeleton_editor_mesh_trace_shown(shown);
    if ((edit->drag == SKELETON_MESH_DRAG_EDGE) && edit->moved)
    {
        s_line[0] = edit->places[2u * edit->vertex];
        s_line[1] = edit->places[(2u * edit->vertex) + 1u];
        s_line[2] = edit->end[0];
        s_line[3] = edit->end[1];
        shown->line = s_line;
    }
}

// Trace of Edit Mesh of Spine. Trace makes the hull of the mesh from the pixels of its
// image, and shows its settings. Each change of a setting makes the hull again, and a drag of a setting is one step of
// undo. Refresh makes another hull with the same settings.
//
// The pixels come from the pose bake of the editor, which holds the image of each mesh (skeleton_editor.c)

// the most of each setting, in the order of R2D_SKELETON_TRACE_*
static const unsigned int s_trace_most[R2D_SKELETON_TRACE_SETTINGS] = {100u, 100u, 100u, 255u, 32u};

// the setting `at` of Trace
static unsigned int *trace_setting(unsigned int at)
{
    Reddo2dEditTrace *const trace = &s_skeleton_mesh.trace;
    unsigned int *const settings[R2D_SKELETON_TRACE_SETTINGS] = {&trace->detail, &trace->concavity, &trace->refinement,
                                                                 &trace->alpha, &trace->padding};
    return settings[at];
}

// The hull made again from the image with the settings. `drag` is the step of undo. 1 where the text changed
static int trace_made(unsigned int drag)
{
    SkeletonEditor *const editor = &s_skeleton_editor;
    SkeletonMeshEdit *const edit = &s_skeleton_mesh;
    if (editor->pose_sheet.pose_bake.cell == NULL)
    {
        // with Deformed on, the viewport shows the frame of the store, and no pose bake is open
        (void)EMBED_CALL(document_key.text_each, DocumentKeyCfg, .key = editor->key, .each = skeleton_editor_mesh_text,
                         .context = NULL);
        editor->posed_puts = editor->head.puts;
    }
    if (editor->pose_sheet.pose_bake.cell == NULL)
    {
        return 0;
    }
    Raster image = {0};
    EMBED_CALL(reddo2d_bake.image, Reddo2dBakeCfg, .pose_bake = &editor->pose_sheet.pose_bake,
               .attachment = edit->mesh.set.attachment, .image_out = &image);
    const Reddo2dEditCfg args = {.image_read = &image, .trace_read = &edit->trace, .owner = g_skeleton_owner};
    const int made = skeleton_editor_mesh_changed(reddo2d_edit_mesh.traced, &args, drag);
    if (made)
    {
        // the bits name vertices of another list
        EMBED_CALL(memor.set, MemoriaCfg, .dst = edit->picks, .val = 0, .bytes = sizeof(edit->picks));
    }
    return made;
}

static int skeleton_editor_mesh_trace_turned(void)
{
    s_skeleton_mesh.tracing = !s_skeleton_mesh.tracing;
    return s_skeleton_mesh.tracing && trace_made(VIEW_DRAG_NONE);
}

int r2d_skeleton_mesh_traced(const R2dSkeletonEditorCfg *args)
{
    SkeletonMeshEdit *const edit = &s_skeleton_mesh;
    if ((skeleton_editor_mesh_editing() == 0u) || !edit->tracing || (args->at > R2D_SKELETON_TRACE_SETTINGS))
    {
        return 0;
    }
    if (args->at == R2D_SKELETON_TRACE_REFRESH)
    {
        edit->trace.seed += 1u;
        return trace_made(VIEW_DRAG_NONE);
    }
    edit->drag = SKELETON_MESH_DRAG_TRACE;
    edit->written = 0;
    edit->trace_held = args->at + 1u;
    return r2d_skeleton_mesh_valued(args);
}

int r2d_skeleton_mesh_valued(const R2dSkeletonEditorCfg *args)
{
    SkeletonMeshEdit *const edit = &s_skeleton_mesh;
    if (edit->drag != SKELETON_MESH_DRAG_TRACE)
    {
        return 0;
    }
    const unsigned int at = edit->trace_held - 1u;
    unsigned int *const setting = trace_setting(at);
    // a share is from 0 to 1, and a setting is 255 at most
    const unsigned int value =
        (unsigned int)arith_round_f32(arith_clamp_f32(args->place, 0.0f, 1.0f) * (float)s_trace_most[at]);
    if (value == *setting)
    {
        return 0;
    }
    *setting = value;
    const int made = trace_made(edit->written ? VIEW_DRAG_MOVED : VIEW_DRAG_BEGUN);
    edit->written = edit->written || made;
    return made;
}

static void skeleton_editor_mesh_trace_shown(R2dSkeletonMeshShown *shown)
{
    shown->tracing = s_skeleton_mesh.tracing ? 1u : 0u;
    shown->trace_held = (s_skeleton_mesh.drag == SKELETON_MESH_DRAG_TRACE) ? s_skeleton_mesh.trace_held : 0u;
    for (unsigned int at = 0u; at < R2D_SKELETON_TRACE_SETTINGS; at += 1u)
    {
        shown->trace[at] = *trace_setting(at);
        shown->trace_most[at] = s_trace_most[at];
    }
}

// Offset of Spine in a drag of keys. Ctrl and Alt in the drag move the selected keys inside
// the loop range (dopesheet_offset.c). Where the range has no two ends, they move inside the loop of the animation. The
// editor keeps the keys of the take at the press. Each move starts from them again, and thus a move adds a key at the
// loop once at most

static R2dSkeletonTakeKept s_offset_kept;

static void skeleton_editor_offset_restored(void)
{
    if (s_keys_take.wrapped != 0)
    {
        EMBED_CALL(r2d_skeleton_take.restored, R2dSkeletonTakeCfg, .take = &s_keys_take, .kept_read = &s_offset_kept);
    }
}

static void skeleton_editor_drag_kept(void)
{
    EMBED_CALL(r2d_skeleton_take.marked, R2dSkeletonTakeCfg, .take = &s_keys_take, .owner = g_skeleton_owner);
    EMBED_CALL(r2d_skeleton_take.kept, R2dSkeletonTakeCfg, .take_read = &s_keys_take, .kept = &s_offset_kept);
}

static int skeleton_editor_offset_wrapped(double shift)
{
    unsigned int start = 0u;
    unsigned int end = 0u;
    const int ranged = skeleton_editor_loop_range(&start, &end) && (s_keys_take.fps > 0.0);
    const double fps = (s_keys_take.fps > 0.0) ? s_keys_take.fps : 1.0;
    // a frame of an animation is far inside the places of a double
    return EMBED_CALL(r2d_skeleton_take.offset, R2dSkeletonTakeCfg, .take = &s_keys_take, .shift = shift,
                      .loop_from = ranged ? ((double)start / fps) : 0.0, .loop_to = ranged ? ((double)end / fps) : 0.0,
                      .owner = g_skeleton_owner);
}

// The viewport options of Spine. Bones, images and the other attachments each have three
// options: selection, visibility and name tags. An image is a region or a mesh.
//
// With selection off, a press or a box in the viewport passes over the kind, and the tree still selects it. With
// visibility off, the viewport shows none of the kind but the selection. A hidden bone still takes a press, and it
// shows while the pointer is on it. The options change the viewport alone, and the text keeps no trace of them.
//
// A name tag stands at the middle of its bone or attachment. Its number is the row of the tree with the name

// the options that are on at the start: selection and visibility of each kind
#define OPTIONS_FIRST 0xdbu
_Static_assert((R2D_SKELETON_OPTION_COLUMNS == 3u) && (R2D_SKELETON_OPTION_SELECT == 0u) &&
                   (R2D_SKELETON_OPTION_SHOW == 1u) && (R2D_SKELETON_OPTION_KINDS == 3u),
               "skeleton_editor.c: OPTIONS_FIRST has the bits of selection and visibility of each kind");

#define OPTIONS_TAGS (REDDO2D_BONES + REDDO2D_SLOTS)

// a bit for each option that is not as at the start, and the name tags on show
static unsigned int s_options_turned;
static R2dSkeletonTag s_options_tags[OPTIONS_TAGS];

static unsigned int skeleton_editor_options(void)
{
    return OPTIONS_FIRST ^ s_options_turned;
}

static int skeleton_editor_option_on(unsigned int kind, unsigned int column)
{
    return ((skeleton_editor_options() >> ((kind * R2D_SKELETON_OPTION_COLUMNS) + column)) & 1u) != 0u;
}

void r2d_skeleton_options_turned(const R2dSkeletonEditorCfg *args)
{
    if (args->at >= (R2D_SKELETON_OPTION_KINDS * R2D_SKELETON_OPTION_COLUMNS))
    {
        return;
    }
    s_options_turned ^= 1u << args->at;
    // the frame on show draws again with the images or with none
    skeleton_editor_frame_read();
}

static unsigned long long skeleton_editor_bone_hovered(void)
{
    const int hidden = !skeleton_editor_option_on(R2D_SKELETON_OPTION_BONES, R2D_SKELETON_OPTION_SHOW);
    const R2dSkeletonEditorCfg *const pointer = hidden ? skeleton_editor_bone_pointer() : NULL;
    return (pointer != NULL) ? r2d_skeleton_editor_press(pointer) : 0ULL;
}

static unsigned int skeleton_editor_tags_read(const R2dSkeletonTag **tags_out)
{
    const SkeletonEditor *const editor = &s_skeleton_editor;
    *tags_out = s_options_tags;
    const int boned = skeleton_editor_option_on(R2D_SKELETON_OPTION_BONES, R2D_SKELETON_OPTION_NAME);
    const int named = skeleton_editor_option_on(R2D_SKELETON_OPTION_IMAGES, R2D_SKELETON_OPTION_NAME) ||
                      skeleton_editor_option_on(R2D_SKELETON_OPTION_OTHERS, R2D_SKELETON_OPTION_NAME);
    if (!editor->framed)
    {
        return 0u;
    }
    // the outline of each `slot` on show, from 1, and 0 for none
    unsigned int outline_of[REDDO2D_SLOTS];
    EMBED_CALL(memor.set, MemoriaCfg, .dst = outline_of, .val = 0, .bytes = sizeof(outline_of));
    for (unsigned int at = 0u; named && (at < editor->outline_count); at += 1u)
    {
        const Reddo2dBakeOutline *const outline = &editor->outlines[at];
        const int tagged =
            (outline->slot < REDDO2D_SLOTS) && (outline->attachment != REDDO2D_NONE) && (outline->count != 0u) &&
            skeleton_editor_option_on(skeleton_editor_option_kind(outline->type), R2D_SKELETON_OPTION_NAME);
        if (tagged)
        {
            outline_of[outline->slot] = at + 1u;
        }
    }
    unsigned int count = 0u;
    for (unsigned int row = 0u; (row < editor->rows) && (count < OPTIONS_TAGS); row += 1u)
    {
        const unsigned int kind = editor->tree[row].kind;
        const unsigned int place = editor->tree_places[row];
        // a bone with its own Name on has its tag also while the option is off
        if ((kind == REDDO2D_TREE_BONE) && (boned || skeleton_editor_bone_named(place)) &&
            (place < editor->head.bones) && skeleton_editor_bone_viewed(place))
        {
            const Reddo2dBakeBone *const bone = &editor->bones[place];
            s_options_tags[count] =
                (R2dSkeletonTag){.row = row, .x = (bone->x0 + bone->x1) * 0.5f, .y = (bone->y0 + bone->y1) * 0.5f};
            count += 1u;
        }
        const unsigned int slot =
            (named && (kind == REDDO2D_TREE_ATTACHMENT)) ? skeleton_editor_attachment_slot(place) : REDDO2D_NONE;
        if ((slot < REDDO2D_SLOTS) && (outline_of[slot] != 0u))
        {
            float middle[2];
            EMBED_CALL(r2d_skeleton_frame_outline.middle, R2dSkeletonFrameOutlineCfg,
                       .outline_read = &editor->outlines[outline_of[slot] - 1u], .places_read = editor->outline_places,
                       .middle_out = middle);
            s_options_tags[count] = (R2dSkeletonTag){.row = row, .x = middle[0], .y = middle[1]};
            // one tag for each `slot`
            outline_of[slot] = 0u;
            count += 1u;
        }
    }
    return count;
}

// The origin of Rotate and Scale on the vertices of the selection, as in Spine. A crosshair
// shows it. It stands at the centroid of the vertices that the tool takes, and a drag of the crosshair moves it. The
// drag snaps to the vertices of the selection. A circle shows round the crosshair where a press takes it.
//
// A moved origin belongs to its selection. Another selection, a drag of the vertices and Translate each put the origin
// back at the centroid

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

static SkeletonOrigin s_origin;

// 1 where a drag moved the origin of the selection on show
static int origin_kept(void)
{
    const SkeletonEditor *const editor = &s_skeleton_editor;
    return s_origin.moved && (s_origin.shape == editor->shape) &&
           (EMBED_CALL(memor.cmp, MemoriaCfg, .src = s_origin.picks, .other = editor->vertex_picks,
                       .bytes = sizeof(s_origin.picks)) == 0);
}

// The places of the vertices of the selection on show, with their count into `count`. NULL where the viewport shows no
// attachment as the selection
static const float *origin_vertices(unsigned int *count)
{
    const SkeletonEditor *const editor = &s_skeleton_editor;
    const float *places = NULL;
    for (unsigned int at = 0u; at < editor->outline_count; at += 1u)
    {
        const Reddo2dBakeOutline *const outline = &editor->outlines[at];
        if ((editor->shape == (outline->slot + 1u)) && (outline->attachment != REDDO2D_NONE))
        {
            places = &editor->outline_places[2u * outline->first];
            *count = (outline->count < REDDO2D_EDIT_VERTICES) ? outline->count : REDDO2D_EDIT_VERTICES;
        }
    }
    return places;
}

static const float *skeleton_editor_origin(void)
{
    const SkeletonEditor *const editor = &s_skeleton_editor;
    const int setup = editor->mode == R2D_SKELETON_EDITOR_SETUP;
    const int tooled = (editor->tool == REDDO2D_TOOL_ROTATE) || (editor->tool == REDDO2D_TOOL_SCALE);
    // each of several selected things goes round its own origin, and no crosshair shows
    const int edits =
        (editor->path_editing && setup) || (skeleton_editor_mesh_editing() != 0u) || skeleton_editor_picks_several();
    // a region goes round its middle, and shows no crosshair
    const int takes = (editor->shape != 0u) && (editor->shape_type != REDDO2D_ATTACHMENT_REGION);
    unsigned int count = 0u;
    const float *const places = (tooled && takes && !edits) ? origin_vertices(&count) : NULL;
    if ((places == NULL) || (EMBED_CALL(reddo2d_edit_vertices.centered, Reddo2dEditCfg, .places_read = places,
                                        .count = count, .options = editor->shape_type,
                                        .vertex_picks = editor->vertex_picks, .transform_out = s_origin.shown) == 0u))
    {
        return NULL;
    }
    const int kept = origin_kept();
    s_origin.shown[0] = kept ? s_origin.place[0] : s_origin.shown[0];
    s_origin.shown[1] = kept ? s_origin.place[1] : s_origin.shown[1];
    return s_origin.shown;
}

static const float *skeleton_editor_origin_given(void)
{
    return origin_kept() ? s_origin.place : NULL;
}

static int skeleton_editor_origin_circled(void)
{
    return s_origin.held || s_origin.pointed;
}

// The Mesh Tools of Spine. The soft selection takes the vertices near the selected ones along with a change, each by
// its share (edit.h). It works on the vertices of a mesh, a path, a `boundingbox` and a clip, and on their weights.
//
// The shares belong to the places at the press. Thus they stay as they are while a drag or a stroke goes on, and the
// viewport shows the shares that the change has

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

static SkeletonSoft s_soft = {.checks = 1u << R2D_SKELETON_SOFT_HULL, .sliders = {0.25f, 1.0f}};

// The radius in the world for the share `share` of a slider: that share of half the greater side of the skeleton
static float soft_radius(float share)
{
    const R2dSheetHead *const head = &s_skeleton_editor.head;
    // the sides of a skeleton are a few thousand units, far inside a float
    const float side = (float)((head->width > head->height) ? head->width : head->height);
    return arith_max_f32(SOFT_SIZE_LEAST, share * side * 0.5f);
}

// the share of a slider that gives the radius `radius` in the world
static float soft_share(float radius)
{
    const R2dSheetHead *const head = &s_skeleton_editor.head;
    // the sides of a skeleton are a few thousand units, far inside a float
    const float side = (float)((head->width > head->height) ? head->width : head->height);
    return (side > 0.0f) ? arith_clamp_f32((2.0f * radius) / side, 0.0f, 1.0f) : 0.0f;
}

static Reddo2dEditSoft skeleton_editor_soft(void)
{
    const SkeletonEditor *const editor = &s_skeleton_editor;
    const int on = ((s_soft.checks >> R2D_SKELETON_SOFT_ON) & 1u) != 0u;
    const int hulls = ((s_soft.checks >> R2D_SKELETON_SOFT_HULL) & 1u) != 0u;
    unsigned int shown = REDDO2D_NONE;
    for (unsigned int at = 0u; at < editor->outline_count; at += 1u)
    {
        shown = (editor->shape == (editor->outlines[at].slot + 1u)) ? editor->outlines[at].attachment : shown;
    }
    unsigned int hull = 0u;
    for (unsigned int at = 0u; !hulls && (shown != REDDO2D_NONE) && (at < s_wire_count); at += 1u)
    {
        hull = (s_wires[at].attachment == shown) ? s_wires[at].hull : hull;
    }
    return (Reddo2dEditSoft){.size = on ? soft_radius(s_soft.sliders[R2D_SKELETON_SOFT_SIZE]) : 0.0f,
                             .feather = s_soft.sliders[R2D_SKELETON_SOFT_FEATHER],
                             .hull = hull,
                             .out = s_soft.out};
}

// the shares made again for the `count` places at `places`, where something of the last read changed
static void soft_read(const float *places, unsigned int count)
{
    const SkeletonEditor *const editor = &s_skeleton_editor;
    const Reddo2dEditSoft soft = skeleton_editor_soft();
    // the hull of a mesh is a small whole number that a float holds
    const float setting[3] = {soft.size, soft.feather, (float)soft.hull};
    const size_t bytes = 2u * (size_t)count * sizeof(float);
    const int same = (s_soft.shape == editor->shape) && (s_soft.count == count) &&
                     (EMBED_CALL(memor.cmp, MemoriaCfg, .src = setting, .other = s_soft.read_setting,
                                 .bytes = sizeof(setting)) == 0) &&
                     (EMBED_CALL(memor.cmp, MemoriaCfg, .src = editor->vertex_picks, .other = s_soft.read_picks,
                                 .bytes = sizeof(s_soft.read_picks)) == 0) &&
                     (EMBED_CALL(memor.cmp, MemoriaCfg, .src = s_soft.out, .other = s_soft.read_out,
                                 .bytes = sizeof(s_soft.read_out)) == 0) &&
                     (EMBED_CALL(memor.cmp, MemoriaCfg, .src = places, .other = s_soft.places, .bytes = bytes) == 0);
    if (same)
    {
        return;
    }
    s_soft.shape = editor->shape;
    s_soft.count = count;
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = s_soft.read_setting, .src = setting, .bytes = sizeof(setting));
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = s_soft.read_picks, .src = editor->vertex_picks,
               .bytes = sizeof(s_soft.read_picks));
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = s_soft.read_out, .src = s_soft.out, .bytes = sizeof(s_soft.read_out));
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = s_soft.places, .src = places, .bytes = bytes);
    EMBED_CALL(reddo2d_edit_vertices.softened, Reddo2dEditCfg, .places_read = places, .count = count,
               .options = editor->shape_type, .vertex_picks = editor->vertex_picks, .soft_read = &soft,
               .shares_out = s_soft.share);
}

static const float *skeleton_editor_soft_shares(void)
{
    const SkeletonEditor *const editor = &s_skeleton_editor;
    const int on = ((s_soft.checks >> R2D_SKELETON_SOFT_ON) & 1u) != 0u;
    unsigned long long picked = 0ULL;
    for (unsigned int word = 0u; word < REDDO2D_EDIT_VERTEX_WORDS; word += 1u)
    {
        picked |= editor->vertex_picks[word];
    }
    if ((picked == 0ULL) || (editor->shape == 0u))
    {
        // the next selection starts with no vertex out of it
        EMBED_CALL(memor.set, MemoriaCfg, .dst = s_soft.out, .val = 0, .bytes = sizeof(s_soft.out));
    }
    if (!on || (picked == 0ULL) || (editor->shape_type == REDDO2D_ATTACHMENT_REGION) ||
        (skeleton_editor_mesh_editing() != 0u))
    {
        return NULL;
    }
    if (skeleton_editor_vertices_held())
    {
        return skeleton_editor_vertices_shares();
    }
    unsigned int count = 0u;
    const float *const places = origin_vertices(&count);
    if (places == NULL)
    {
        return NULL;
    }
    if (!skeleton_editor_weights_stroking())
    {
        soft_read(places, count);
    }
    return s_soft.share;
}

static int skeleton_editor_soft_out(unsigned int vertex)
{
    const int on = ((s_soft.checks >> R2D_SKELETON_SOFT_ON) & 1u) != 0u;
    if (on && (vertex < REDDO2D_EDIT_VERTICES))
    {
        s_soft.out[vertex / 64u] ^= 1ULL << (vertex % 64u);
    }
    return on;
}

static R2dSkeletonSoftShown skeleton_editor_soft_shown(void)
{
    const SkeletonEditor *const editor = &s_skeleton_editor;
    R2dSkeletonSoftShown shown = {.checks = s_soft.checks,
                                  .sliders = {s_soft.sliders[0], s_soft.sliders[1]},
                                  .size = soft_radius(s_soft.sliders[R2D_SKELETON_SOFT_SIZE]),
                                  .slider = s_soft.slider,
                                  .shares = skeleton_editor_soft_shares()};
    unsigned int count = 0u;
    const float *const places = (s_soft.slider != 0u) ? origin_vertices(&count) : NULL;
    // the rings go round the middle of the selected vertices, or of each vertex where none is
    shown.placed =
        (places != NULL) && (EMBED_CALL(reddo2d_edit_vertices.centered, Reddo2dEditCfg, .places_read = places,
                                        .count = count, .options = editor->shape_type,
                                        .vertex_picks = editor->vertex_picks, .transform_out = shown.middle) != 0u);
    return shown;
}

static void skeleton_editor_soft_released(void)
{
    s_soft.slider = 0u;
}

void r2d_skeleton_soft_checked(const R2dSkeletonEditorCfg *args)
{
    s_soft.checks ^= (args->at < R2D_SKELETON_SOFT_CHECKS) ? (1u << args->at) : 0u;
}

void r2d_skeleton_soft_slid(const R2dSkeletonEditorCfg *args)
{
    if (args->at >= R2D_SKELETON_SOFT_SLIDERS)
    {
        return;
    }
    s_soft.slider = args->at + 1u;
    s_soft.sliders[args->at] = arith_clamp_f32(args->place, 0.0f, 1.0f);
}

// the vertex of the selection nearest to the place `x`, `y` inside `grip`, REDDO2D_NONE for none, and its place into
// `place`
static unsigned int origin_vertex(float x, float y, float grip, float *place)
{
    unsigned int count = 0u;
    const float *const places = origin_vertices(&count);
    const unsigned int found = EMBED_CALL(reddo2d_mesh_place.nearest, Reddo2dMeshPlaceCfg, .places_read = places,
                                          .count = count, .x = x, .y = y, .grip = grip);
    if (found != REDDO2D_NONE)
    {
        place[0] = places[2u * found];
        place[1] = places[(2u * found) + 1u];
    }
    return found;
}

// 1 where a press at the place of `args` takes the crosshair. A selected vertex under a crosshair that no drag moved
// takes the press, and thus one selected vertex still moves
static int origin_reached(const R2dSkeletonEditorCfg *args)
{
    const float *const origin = skeleton_editor_origin();
    if (origin == NULL)
    {
        return 0;
    }
    const float across = origin[0] - args->x;
    const float down = origin[1] - args->y;
    if (((across * across) + (down * down)) > (args->grip * args->grip))
    {
        return 0;
    }
    float place[2] = {0.0f, 0.0f};
    const unsigned int vertex = origin_vertex(args->x, args->y, args->grip, place);
    const int picked =
        (vertex != REDDO2D_NONE) && (((s_skeleton_editor.vertex_picks[vertex / 64u] >> (vertex % 64u)) & 1ULL) != 0ULL);
    return origin_kept() || !picked;
}

int r2d_skeleton_origin_pressed(const R2dSkeletonEditorCfg *args)
{
    s_origin.held = origin_reached(args);
    return s_origin.held;
}

void r2d_skeleton_origin_pointed(const R2dSkeletonEditorCfg *args)
{
    s_origin.pointed = (args->at != 0u) && origin_reached(args);
}

static int skeleton_editor_origin_held(void)
{
    return s_origin.held;
}

static void skeleton_editor_origin_dragged(float x, float y, float grip)
{
    const SkeletonEditor *const editor = &s_skeleton_editor;
    s_origin.place[0] = x;
    s_origin.place[1] = y;
    (void)origin_vertex(x, y, grip, s_origin.place);
    s_origin.moved = 1;
    s_origin.shape = editor->shape;
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = s_origin.picks, .src = editor->vertex_picks,
               .bytes = sizeof(s_origin.picks));
}

static void skeleton_editor_origin_released(void)
{
    s_origin.held = 0;
}

static void skeleton_editor_origin_dropped(void)
{
    s_origin.moved = 0;
}

// Set Parent of Spine for an attachment. A press on an attachment in the tree picks it, and
// Set Parent shows under the tree while a skin is active. Set Parent then takes the next press in the tree.
//
// A press on a skin placeholder moves the attachment into the active skin for that placeholder (edit_parent.c). A press
// on the attachment under a placeholder does the same, and the old attachment goes. A region then takes the transform
// of the old region. The change is one step of undo, and it ends the mode. A press on another row changes nothing, and
// the mode stays.
//
// New Skin Placeholder stands beside Set Parent. It moves the attachment into the active skin for a new placeholder

// The read of a move: the run of the text that it changes, the line of the picked attachment, and the row of the press.
// The row is REDDO2D_NONE for a new placeholder
typedef struct
{
    R2dSkeletonRun run;
    unsigned int line;
    unsigned int row;
} ParentRead;

static int skeleton_editor_attachment_held(void)
{
    const SkeletonEditor *const editor = &s_skeleton_editor;
    const unsigned int row = editor->attachment_row;
    return (row < editor->rows) && (editor->tree[row].kind == REDDO2D_TREE_ATTACHMENT) &&
           (skeleton_editor_cursor_line() == (unsigned long long)editor->tree[row].line);
}

static int skeleton_editor_parent_shown(void)
{
    return skeleton_editor_skinned() && skeleton_editor_attachment_held();
}

static int skeleton_editor_parenting(void)
{
    return s_skeleton_editor.parenting && skeleton_editor_parent_shown();
}

void r2d_skeleton_parent_turned(const R2dSkeletonEditorCfg *args)
{
    (void)args;
    const int on = skeleton_editor_parenting() || skeleton_editor_bone_parenting();
    s_skeleton_editor.parenting = !on && (skeleton_editor_parent_shown() || skeleton_editor_bone_parents());
}

// the run of the move in `skeleton`. A press on the old attachment copies its transform, and one on the placeholder
// does not
static void parent_made(const Reddo2dSkeleton *skeleton, void *context)
{
    ParentRead *const read = (ParentRead *)context;
    const SkeletonEditor *const editor = &s_skeleton_editor;
    const int renewed = read->row == REDDO2D_NONE;
    const unsigned int target = renewed ? REDDO2D_NONE : editor->tree_places[read->row];
    // the row is of the last read of the tree, and an edit of the text can move its record
    const int stays = renewed || ((target < skeleton->count.attachments) &&
                                  (skeleton->attachments[target].line == editor->tree[read->row].line));
    if (stays)
    {
        EMBED_CALL(r2d_skeleton_attachment_change.parented, R2dSkeletonAttachmentChangeCfg, .skeleton_read = skeleton,
                   .run = &read->run, .line = read->line, .skin = skeleton_editor_skin_of(skeleton), .target = target,
                   .copies = !renewed && (editor->tree[read->row].kind == REDDO2D_TREE_ATTACHMENT));
    }
}

// The picked attachment of the view `key` moved to the placeholder of the row `row`, REDDO2D_NONE for a new one. Set
// Parent then ends. The line of the attachment from 1, or 0 where the text does not change
static unsigned int parent_moved(const char *key, unsigned int row)
{
    SkeletonEditor *const editor = &s_skeleton_editor;
    ParentRead read = {.line = editor->tree[editor->attachment_row].line, .row = row};
    skeleton_editor_text_used(key, parent_made, &read, &read.run);
    const unsigned int line = skeleton_editor_run_put(key, &read.run);
    if (line != 0u)
    {
        editor->parenting = 0;
        editor->attachment_row = REDDO2D_NONE;
    }
    return line;
}

unsigned int r2d_skeleton_parent_made(const R2dSkeletonEditorCfg *args)
{
    return skeleton_editor_parent_shown() ? parent_moved(args->key, REDDO2D_NONE) : 0u;
}

unsigned int r2d_skeleton_parent_put(const R2dSkeletonEditorCfg *args)
{
    const SkeletonEditor *const editor = &s_skeleton_editor;
    if (skeleton_editor_bone_parenting())
    {
        return r2d_skeleton_parent_bone_put(args);
    }
    if (!skeleton_editor_parenting() || (args->at >= editor->rows))
    {
        return 0u;
    }
    const unsigned int kind = editor->tree[args->at].kind;
    // the attachments of each skin follow their placeholder, and those of the skin `default` follow their `slot`
    unsigned int above = args->at;
    while ((above > 0u) &&
           ((editor->tree[above].kind == REDDO2D_TREE_ATTACHMENT) || (editor->tree[above].kind == REDDO2D_TREE_VACANT)))
    {
        above -= 1u;
    }
    const int under = (kind == REDDO2D_TREE_ATTACHMENT) && (editor->tree[above].kind == REDDO2D_TREE_PLACEHOLDER);
    if ((kind != REDDO2D_TREE_PLACEHOLDER) && (kind != REDDO2D_TREE_VACANT) && !under)
    {
        return 0u;
    }
    return parent_moved(args->key, args->at);
}

// Edit Path of Spine in the skeleton editor, with `Edit Bounding Box` and `Edit Clipping`. It
// goes on from the properties of the selection in setup mode, and Space, Escape or the same button turn it off. A
// polygon takes one vertex where a path takes a knot.
//
// The Create tool puts a new knot on a curve where a press finds no vertex, and the new knot then follows the pointer.
// The Delete tool deletes the knot of a pressed vertex, with its handles, and so does a double press with Create. A
// press on a vertex selects it, and its drag moves it as outside Edit Path. A right press changes the tool.
//
// A press that finds no vertex and no curve begins a box. At the release, the vertices of the path in the box become
// the selection, or join it with Ctrl. Each edit writes the block of the path and its deform keys as one run

// What the read of a press found. It found no vertex and no curve, or a vertex. Or it put a new knot, deleted a knot,
// or met a path that refuses the delete
#define PATHS_FOUND_NONE 0u
#define PATHS_FOUND_VERTEX 1u
#define PATHS_FOUND_INSERTED 2u
#define PATHS_FOUND_DELETED 3u
#define PATHS_FOUND_REFUSED 4u

// the vertices of the path at a press, and the vertices after its edit
static Reddo2dEditVertices s_paths_taken;
static Reddo2dEditVertices s_paths_made;

// the selection of the vertices emptied, and the vertex `vertex` selected where it is inside the bound
static void paths_picks_put(unsigned int vertex)
{
    unsigned long long *const picks = s_skeleton_editor.vertex_picks;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = picks, .val = 0, .bytes = sizeof(s_skeleton_editor.vertex_picks));
    if (vertex < REDDO2D_EDIT_VERTICES)
    {
        picks[vertex / 64u] = 1ULL << (vertex % 64u);
    }
}

void r2d_skeleton_paths_turned(const R2dSkeletonEditorCfg *args)
{
    (void)args;
    SkeletonEditor *const editor = &s_skeleton_editor;
    const int can = (editor->shape != 0u) && (editor->mode == R2D_SKELETON_EDITOR_SETUP);
    editor->path_editing = !editor->path_editing && can;
    editor->path_tool = R2D_SKELETON_PATH_CREATE;
    skeleton_editor_paths_new_ended();
}

void r2d_skeleton_paths_picked(const R2dSkeletonEditorCfg *args)
{
    if (args->at >= R2D_SKELETON_PATH_TOOLS)
    {
        return;
    }
    // a press on New while it is on ends it, and Create is the tool again
    const int ends = (args->at == R2D_SKELETON_PATH_NEW) && (s_skeleton_editor.path_tool == R2D_SKELETON_PATH_NEW);
    s_skeleton_editor.path_tool = ends ? R2D_SKELETON_PATH_CREATE : args->at;
    skeleton_editor_paths_new_ended();
    if (s_skeleton_editor.path_tool == R2D_SKELETON_PATH_NEW)
    {
        paths_picks_put(REDDO2D_NONE);
        skeleton_editor_paths_new_begun(args->key);
    }
}

void r2d_skeleton_paths_switched(const R2dSkeletonEditorCfg *args)
{
    (void)args;
    s_skeleton_editor.path_tool =
        (s_skeleton_editor.path_tool == R2D_SKELETON_PATH_CREATE) ? R2D_SKELETON_PATH_DELETE : R2D_SKELETON_PATH_CREATE;
    skeleton_editor_paths_new_ended();
}

// the place of each vertex of the path before its edit, REDDO2D_NONE for a new one
static unsigned int s_paths_sources[REDDO2D_EDIT_VERTICES];

// The run of the read put into the text of the view `key` as the step of undo `drag`. The cursor goes to the statement
// of the attachment, and its row in the tree stays lit. 1 where the text changed
static int paths_put(const char *key, R2dSkeletonVertexRead *read, unsigned int drag)
{
    read->run.drag = drag;
    const unsigned int line = skeleton_editor_run_put(key, &read->run);
    if (line == 0u)
    {
        return 0;
    }
    char why[ERR_MSG_MAX_LEN];
    VerbaLinea err_msg = mmgr_line_over(why, sizeof(why));
    const ViewInput placed = {.type = VIEW_POSITION, .row = (unsigned long long)line - 1ULL, .column = 0ULL};
    (void)EMBED_CALL(view_input_table.input, ViewInputCfg, .key = key, .input = &placed, .err_msg = &err_msg);
    return 1;
}

// The edit of a press on the path `at` of the selection, with the vertices of the path taken from `pose`. The edit
// finds the vertex at the press. As the tool and the count of presses ask, it deletes the knot of the vertex or puts a
// new knot on a curve. The answer goes into the read
static void paths_edited(R2dSkeletonVertexRead *read, const Reddo2dSkeleton *skeleton, const Reddo2dPose *pose,
                         unsigned int at)
{
    const SkeletonEditor *const editor = &s_skeleton_editor;
    const unsigned int vertex = EMBED_CALL(reddo2d_edit.vertex_found, Reddo2dEditCfg, .vertices_read = &s_paths_taken,
                                           .x = read->x, .y = read->y, .grip = read->grip);
    const int deletes =
        (vertex != REDDO2D_NONE) && ((editor->path_tool == R2D_SKELETON_PATH_DELETE) || (read->at >= 2u));
    if (deletes)
    {
        const int deleted = EMBED_CALL(reddo2d_edit.vertex_deleted, Reddo2dEditCfg, .vertices_read = &s_paths_taken,
                                       .vertex = vertex, .vertices_out = &s_paths_made, .sources_out = s_paths_sources);
        read->answer = deleted ? PATHS_FOUND_DELETED : PATHS_FOUND_REFUSED;
    }
    else if (vertex != REDDO2D_NONE)
    {
        read->answer = PATHS_FOUND_VERTEX;
        return;
    }
    else if ((editor->path_tool == R2D_SKELETON_PATH_CREATE) && !read->begins &&
             EMBED_CALL(reddo2d_edit.knot_inserted, Reddo2dEditCfg, .vertices_read = &s_paths_taken, .pose_read = pose,
                        .x = read->x, .y = read->y, .grip = read->grip, .vertices_out = &s_paths_made,
                        .sources_out = s_paths_sources))
    {
        // the new knot lies on its curve at the place nearest the press, inside the grip
        read->vertex = EMBED_CALL(reddo2d_edit.vertex_found, Reddo2dEditCfg, .vertices_read = &s_paths_made,
                                  .x = read->x, .y = read->y, .grip = read->grip);
        read->answer = PATHS_FOUND_INSERTED;
    }
    if ((read->answer == PATHS_FOUND_DELETED) || (read->answer == PATHS_FOUND_INSERTED))
    {
        const Reddo2dEditCfg change = {.skeleton_read = skeleton,
                                       .pose_read = pose,
                                       .attachment = at,
                                       .vertices_from_read = &s_paths_taken,
                                       .vertices_read = &s_paths_made,
                                       .sources_read = s_paths_sources};
        EMBED_CALL(r2d_skeleton_vertex_text.carried, R2dSkeletonVertexTextCfg, .read_out = read,
                   .values_read = &change);
    }
}

// The press on the path of the selection, read from the setup pose of `skeleton`
static void paths_pressed(const Reddo2dSkeleton *skeleton, void *context)
{
    R2dSkeletonVertexRead *const read = (R2dSkeletonVertexRead *)context;
    Reddo2dPose *const pose = skeleton_editor_pose_made(skeleton);
    if (pose == NULL)
    {
        return;
    }
    const unsigned int at = skeleton_editor_vertices_shown(skeleton, pose);
    const int taken =
        (at != REDDO2D_NONE) && EMBED_CALL(reddo2d_edit.vertices_taken, Reddo2dEditCfg, .pose_read = pose,
                                           .slot = s_skeleton_editor.shape - 1u, .vertices_out = &s_paths_taken);
    if (taken)
    {
        paths_edited(read, skeleton, pose, at);
    }
    g_platform_guard->buf_release(pose, g_skeleton_owner);
}

unsigned int r2d_skeleton_paths_pressed(const R2dSkeletonEditorCfg *args)
{
    if (s_skeleton_editor.path_tool == R2D_SKELETON_PATH_NEW)
    {
        return skeleton_editor_paths_new_pressed(args);
    }
    // Ctrl selects and puts no knot, as the read holds it in `begins`
    R2dSkeletonVertexRead read = {.use = paths_pressed,
                                  .x = args->x,
                                  .y = args->y,
                                  .grip = args->grip,
                                  .at = args->at,
                                  .begins = args->adds,
                                  .vertex = REDDO2D_NONE};
    skeleton_editor_vertices_each(args->key, &read);
    if (read.answer == PATHS_FOUND_VERTEX)
    {
        (void)r2d_skeleton_vertices_pressed(&(R2dSkeletonEditorCfg){
            .key = args->key, .x = args->x, .y = args->y, .grip = args->grip, .adds = args->adds, .at = 0u});
        return R2D_SKELETON_PATH_PICKED;
    }
    if (read.answer == PATHS_FOUND_INSERTED)
    {
        // the new knot and its drag join one step of undo
        if (!paths_put(args->key, &read, VIEW_DRAG_BEGUN))
        {
            return R2D_SKELETON_PATH_REFUSED;
        }
        paths_picks_put(read.vertex);
        skeleton_editor_vertices_grabbed(args->key, args->x, args->y);
        return R2D_SKELETON_PATH_EDITED;
    }
    if (read.answer == PATHS_FOUND_DELETED)
    {
        paths_picks_put(REDDO2D_NONE);
        return paths_put(args->key, &read, VIEW_DRAG_NONE) ? R2D_SKELETON_PATH_EDITED : R2D_SKELETON_PATH_REFUSED;
    }
    if (read.answer == PATHS_FOUND_REFUSED)
    {
        return R2D_SKELETON_PATH_REFUSED;
    }
    if (!args->adds)
    {
        paths_picks_put(REDDO2D_NONE);
    }
    return R2D_SKELETON_PATH_PASSED;
}

static int skeleton_editor_paths_boxed(const float *box, int adds)
{
    SkeletonEditor *const editor = &s_skeleton_editor;
    // A mesh with nothing beside it in the selection takes a box with each tool but the Pose tool and Create. The box
    // of those two selects bones
    const int meshed = skeleton_editor_mesh_shaped() && !skeleton_editor_picks_several() &&
                       (editor->tool < R2D_SKELETON_TOOL_POSE) && (skeleton_editor_mesh_editing() == 0u);
    if ((!editor->path_editing && !meshed && !skeleton_editor_weighing()) || (editor->shape == 0u))
    {
        return 0;
    }
    // Ctrl and Alt take the vertices of the box out of the soft selection
    unsigned long long *const picks = editor->box_flips ? s_soft.out : editor->vertex_picks;
    if (!adds)
    {
        paths_picks_put(REDDO2D_NONE);
    }
    for (unsigned int at = 0u; at < editor->outline_count; at += 1u)
    {
        const Reddo2dBakeOutline *const outline = &editor->outlines[at];
        if ((outline->attachment == REDDO2D_NONE) || (editor->shape != (outline->slot + 1u)))
        {
            continue;
        }
        EMBED_CALL(reddo2d_box_select.picked, Reddo2dBoxSelectCfg, .box = skeleton_editor_box(box),
                   .places_read = &editor->outline_places[2u * outline->first],
                   .count = (outline->count < REDDO2D_EDIT_VERTICES) ? outline->count : REDDO2D_EDIT_VERTICES,
                   .picks_out = picks);
    }
    return 1;
}

// The New tool of Edit Path in Spine. New deletes each vertex of the path, and each press
// then puts a knot after the last knot. A drag from the press pulls the handles of the new knot. A press on the first
// knot closes the path, and the tool goes back to Create.
//
// A path has two knots at least. Thus the first knot stays in the editor, and the viewport draws it from there. From
// the second knot on, each knot writes the block of the path again, open until the close. Each knot and its drag undo
// as one step.
//
// A polygon has three vertices at least, and each press puts one. A press on a vertex holds it for a drag, and a double
// press deletes it. A press on the first of three vertices or more ends New

// what the read of a press of New did: nothing, a knot kept in the editor, a knot written, or the close of the path.
// Last comes a vertex of a polygon deleted, where the text keeps its vertices
#define NEW_NONE 0u
#define NEW_KEPT 1u
#define NEW_WRITTEN 2u
#define NEW_CLOSED 3u
#define NEW_DELETED 4u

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

static SkeletonPathNew s_new;

// The vertices of the path of the selection taken from the setup pose of `skeleton`, with each vertex deleted
static void new_begun(const Reddo2dSkeleton *skeleton, void *context)
{
    (void)context;
    Reddo2dPose *const pose = skeleton_editor_pose_made(skeleton);
    if (pose == NULL)
    {
        return;
    }
    const unsigned int at = skeleton_editor_vertices_shown(skeleton, pose);
    s_new.held = (at != REDDO2D_NONE) && EMBED_CALL(reddo2d_edit.vertices_taken, Reddo2dEditCfg, .pose_read = pose,
                                                    .slot = s_skeleton_editor.shape - 1u, .vertices_out = &s_new.made);
    g_platform_guard->buf_release(pose, g_skeleton_owner);
    // a new path has no vertices and no weights, and it is open until the close
    s_new.made.vertices = 0u;
    s_new.made.numbers = 0u;
    s_new.made.weights = 0u;
    s_new.made.weighted = 0u;
    s_new.made.closed = 0u;
}

static void skeleton_editor_paths_new_begun(const char *key)
{
    s_new.held = 0;
    s_new.pulling = 0;
    R2dSkeletonVertexRead read = {.use = new_begun};
    skeleton_editor_vertices_each(key, &read);
}

static void skeleton_editor_paths_new_ended(void)
{
    s_new.held = 0;
    s_new.pulling = 0;
}

// the vertices that the text takes at least: those of two knots, or three of a polygon
static unsigned int new_least(void)
{
    return (s_new.made.type == REDDO2D_ATTACHMENT_PATH) ? 6u : 3u;
}

// The vertices of New onto the run of the read, in the block of the attachment `at`. A path takes its `closed` too, and
// the strip shows it before the next bake. The vertices are all new, and the deform keys of the attachment go
static void new_put(R2dSkeletonVertexRead *read, const Reddo2dSkeleton *skeleton, const Reddo2dPose *pose,
                    unsigned int at)
{
    const int path = s_new.made.type == REDDO2D_ATTACHMENT_PATH;
    s_skeleton_editor.shape_closed = path ? s_new.made.closed : s_skeleton_editor.shape_closed;
    const Reddo2dEditCfg change = {.skeleton_read = skeleton,
                                   .pose_read = pose,
                                   .attachment = at,
                                   .vertices_from_read = &s_new.made,
                                   .vertices_read = &s_new.made,
                                   .key_word = path ? "closed" : NULL,
                                   .value_word = (s_new.made.closed != 0u) ? "true" : "false"};
    EMBED_CALL(r2d_skeleton_vertex_text.carried, R2dSkeletonVertexTextCfg, .read_out = read, .values_read = &change);
}

// The vertex `vertex` of the polygon of New deleted. A vertex of New has no weights, and thus two numbers
static void new_deleted(unsigned int vertex)
{
    Reddo2dEditVertices *const made = &s_new.made;
    const size_t tail = 2u * (size_t)(made->vertices - vertex - 1u) * sizeof(float);
    EMBED_CALL(memor.move_down, MemoriaCfg, .dst = &made->number[2u * vertex], .src = &made->number[2u * (vertex + 1u)],
               .bytes = tail);
    EMBED_CALL(memor.move_down, MemoriaCfg, .dst = &made->world[2u * vertex], .src = &made->world[2u * (vertex + 1u)],
               .bytes = tail);
    made->vertices -= 1u;
    made->numbers -= 2u;
}

// The press of New at the place of the read, in the setup pose of `skeleton`. A press on the first knot closes the
// path, and another press puts a new knot after the last. A path of two knots or more goes into the block of the path.
// A press on a vertex of a polygon holds it, and a double press deletes it
static void new_pressed(const Reddo2dSkeleton *skeleton, void *context)
{
    R2dSkeletonVertexRead *const read = (R2dSkeletonVertexRead *)context;
    Reddo2dPose *const pose = skeleton_editor_pose_made(skeleton);
    if (pose == NULL)
    {
        return;
    }
    const unsigned int at = skeleton_editor_vertices_shown(skeleton, pose);
    Reddo2dEditVertices *const made = &s_new.made;
    const unsigned int found = EMBED_CALL(reddo2d_edit.vertex_found, Reddo2dEditCfg, .vertices_read = made,
                                          .x = read->x, .y = read->y, .grip = read->grip);
    const int path = made->type == REDDO2D_ATTACHMENT_PATH;
    // a vertex of the first knot is one of the first three
    const int closes = (made->vertices >= new_least()) && (found < (path ? 3u : 1u));
    made->closed = (closes && path) ? 1u : 0u;
    const int holds = !path && !closes && (found != REDDO2D_NONE);
    const int deletes = holds && (read->at >= 2u);
    if (deletes)
    {
        new_deleted(found);
    }
    const int appended = !closes && !holds &&
                         EMBED_CALL(reddo2d_edit.knot_appended, Reddo2dEditCfg, .vertices_read = made,
                                    .pose_read = pose, .x = read->x, .y = read->y, .vertices_out = made);
    // the knot of a path comes before the handle after it
    s_new.vertex = holds ? found : (made->vertices - (path ? 2u : 1u));
    const int writes = (at != REDDO2D_NONE) && (closes || appended || deletes) && (made->vertices >= new_least());
    if (writes)
    {
        new_put(read, skeleton, pose, at);
    }
    const unsigned int kept = (appended || holds) ? NEW_KEPT : NEW_NONE;
    const unsigned int changed = writes ? NEW_WRITTEN : kept;
    read->answer = closes ? NEW_CLOSED : (deletes ? NEW_DELETED : changed);
    g_platform_guard->buf_release(pose, g_skeleton_owner);
}

static unsigned int skeleton_editor_paths_new_pressed(const R2dSkeletonEditorCfg *args)
{
    if (!s_new.held)
    {
        return R2D_SKELETON_PATH_REFUSED;
    }
    R2dSkeletonVertexRead read = {.use = new_pressed, .x = args->x, .y = args->y, .grip = args->grip, .at = args->at};
    skeleton_editor_vertices_each(args->key, &read);
    if (read.answer == NEW_CLOSED)
    {
        const int written = paths_put(args->key, &read, VIEW_DRAG_NONE);
        skeleton_editor_paths_new_ended();
        s_skeleton_editor.path_tool = R2D_SKELETON_PATH_CREATE;
        return written ? R2D_SKELETON_PATH_EDITED : R2D_SKELETON_PATH_REFUSED;
    }
    if (read.answer == NEW_DELETED)
    {
        s_new.pulling = 0;
        return paths_put(args->key, &read, VIEW_DRAG_NONE) ? R2D_SKELETON_PATH_EDITED : R2D_SKELETON_PATH_PICKED;
    }
    // the knot and the drag of its handles join one step of undo
    const int written = (read.answer == NEW_WRITTEN) && paths_put(args->key, &read, VIEW_DRAG_BEGUN);
    s_new.pulling = (read.answer == NEW_KEPT) || written;
    s_new.written = written;
    return written ? R2D_SKELETON_PATH_EDITED
                   : ((read.answer == NEW_KEPT) ? R2D_SKELETON_PATH_PICKED : R2D_SKELETON_PATH_REFUSED);
}

static int skeleton_editor_paths_new_held(void)
{
    return s_new.held && s_new.pulling;
}

// The handles of the knot `vertex` of New pulled to the place of the read, or that vertex of a polygon moved there. The
// block takes the vertices where they are enough for the text
static void new_pulled(const Reddo2dSkeleton *skeleton, void *context)
{
    R2dSkeletonVertexRead *const read = (R2dSkeletonVertexRead *)context;
    Reddo2dPose *const pose = skeleton_editor_pose_made(skeleton);
    if (pose == NULL)
    {
        return;
    }
    const unsigned int at = skeleton_editor_vertices_shown(skeleton, pose);
    Reddo2dEditVertices *const made = &s_new.made;
    const int pulled = EMBED_CALL(reddo2d_edit.knot_pulled, Reddo2dEditCfg, .vertices_read = made, .pose_read = pose,
                                  .vertex = s_new.vertex, .x = read->x, .y = read->y, .vertices_out = made);
    if (pulled && (at != REDDO2D_NONE) && (made->vertices >= new_least()))
    {
        new_put(read, skeleton, pose, at);
    }
    read->answer = pulled ? NEW_KEPT : NEW_NONE;
    g_platform_guard->buf_release(pose, g_skeleton_owner);
}

static int skeleton_editor_paths_new_dragged(const char *key, float x, float y)
{
    R2dSkeletonVertexRead read = {.use = new_pulled, .x = x, .y = y};
    skeleton_editor_vertices_each(key, &read);
    const int taken = paths_put(key, &read, s_new.written ? VIEW_DRAG_MOVED : VIEW_DRAG_BEGUN);
    s_new.written = s_new.written || taken;
    return taken || (read.answer == NEW_KEPT);
}

static void skeleton_editor_paths_new_released(void)
{
    s_new.pulling = 0;
}

static void skeleton_editor_paths_new_shown(R2dSkeletonEditorShown *shown)
{
    const int showing = s_new.held && (shown->path_editing != 0u) && (shown->path_tool == R2D_SKELETON_PATH_NEW);
    if (showing)
    {
        shown->shape_places = s_new.made.world;
        shown->shape_count = s_new.made.vertices;
        shown->shape_places_closed = 0u;
    }
}

// The selection of the bones and the attachments, as Spine selects more than one thing. The
// selection holds one bit for each bone, in the order of the skeleton, and one for each `slot` whose attachment is in
// it. It holds while the bones of the text keep their count. It holds while the cursor of the text stays at the line of
// the last change of the selection too. A move of the cursor to another statement ends the selection, and the bone of
// the cursor alone stays lit.
//
// A press on a bone outside the selection makes the bone the whole selection, and a press on a selected bone keeps the
// selection. Ctrl puts the bone into the selection or out of it.
//
// A box selects each bone whose origin lies in it at the release, and each attachment whose outline meets it. With
// Ctrl, they join the selection. A drag with Ctrl that begins on a bone or an attachment is a box too

// the word of the bits that holds the bit of the bone `bone`
static unsigned long long *picks_word(unsigned int bone)
{
    return &s_skeleton_editor.bone_picks[(bone / 64u) % R2D_SKELETON_PICK_WORDS];
}

// the line of the cursor of the text from 0, or REDDO2D_NONE where the view has no cursor
static unsigned long long picks_cursor(void)
{
    const unsigned long long line = skeleton_editor_cursor_line();
    return (line != 0ULL) ? (line - 1ULL) : (unsigned long long)REDDO2D_NONE;
}

static int skeleton_editor_picks_held(void)
{
    const SkeletonEditor *const editor = &s_skeleton_editor;
    return (editor->pick_bones == editor->head.bones) && (picks_cursor() == editor->pick_cursor);
}

// the selection emptied, and kept for the bones of the text now
static void picks_emptied(void)
{
    SkeletonEditor *const editor = &s_skeleton_editor;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = editor->bone_picks, .val = 0u, .bytes = sizeof(editor->bone_picks));
    EMBED_CALL(memor.set, MemoriaCfg, .dst = editor->slot_picks, .val = 0u, .bytes = sizeof(editor->slot_picks));
    editor->pick_bones = editor->head.bones;
    editor->pick_next = 0u;
}

static int skeleton_editor_bone_picked(unsigned int bone)
{
    return skeleton_editor_picks_held() && (bone < REDDO2D_BONES) &&
           (((*picks_word(bone) >> (bone % 64u)) & 1ULL) != 0ULL);
}

static void skeleton_editor_picks_put(const unsigned long long *picks, unsigned long long line)
{
    SkeletonEditor *const editor = &s_skeleton_editor;
    picks_emptied();
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = editor->bone_picks, .src = picks, .bytes = sizeof(editor->bone_picks));
    // the lines of a skeleton count from 1, and the line of the cursor from 0
    editor->pick_cursor = line - 1ULL;
    editor->pick_next = skeleton_editor_bone_count();
}

static unsigned long long skeleton_editor_slot_line(unsigned int slot)
{
    const SkeletonEditor *const editor = &s_skeleton_editor;
    unsigned long long line = 0ULL;
    for (unsigned int row = 0u; (line == 0ULL) && (row < editor->rows); row += 1u)
    {
        const int own = (editor->tree[row].kind == REDDO2D_TREE_ATTACHMENT) &&
                        (skeleton_editor_attachment_slot(editor->tree_places[row]) == slot);
        line = own ? editor->tree[row].line : 0ULL;
    }
    return line;
}

static int skeleton_editor_slot_picked(unsigned int slot)
{
    return skeleton_editor_picks_held() && (slot < REDDO2D_SLOTS) &&
           (((s_skeleton_editor.slot_picks[slot / 64u] >> (slot % 64u)) & 1ULL) != 0ULL);
}

static int skeleton_editor_picks_several(void)
{
    const SkeletonEditor *const editor = &s_skeleton_editor;
    unsigned long long slots = 0ULL;
    unsigned int filled = 0u;
    int pairs = 0;
    for (unsigned int word = 0u; word < R2D_SKELETON_PICK_WORDS; word += 1u)
    {
        const unsigned long long own = editor->bone_picks[word];
        filled += (own != 0ULL) ? 1u : 0u;
    }
    for (unsigned int word = 0u; word < R2D_SKELETON_SLOT_WORDS; word += 1u)
    {
        const unsigned long long own = editor->slot_picks[word];
        slots |= own;
        filled += (own != 0ULL) ? 1u : 0u;
        // a word with its lowest bit gone has a bit left where it had two
        pairs = pairs || ((own & (own - 1ULL)) != 0ULL);
    }
    return (slots != 0ULL) && (pairs || (filled > 1u)) && skeleton_editor_picks_held();
}

// a `slot` that is alone in the selection kept as the first of it
static void picks_first_kept(void)
{
    SkeletonEditor *const editor = &s_skeleton_editor;
    unsigned int slots = 0u;
    for (unsigned int word = 0u; word < R2D_SKELETON_SLOT_WORDS; word += 1u)
    {
        const unsigned long long own = editor->slot_picks[word];
        slots += (own != 0ULL) ? 1u : 0u;
        // a word with its lowest bit gone has a bit left where it had two
        slots += ((own & (own - 1ULL)) != 0ULL) ? 1u : 0u;
    }
    editor->slot_first = (slots == 1u) ? EMBED_CALL(r2d_skeleton_bits.lowest, R2dSkeletonBitsCfg,
                                                    .bits_read = editor->slot_picks, .words = R2D_SKELETON_SLOT_WORDS)
                                       : editor->slot_first;
}

static unsigned int skeleton_editor_slot_first(void)
{
    const SkeletonEditor *const editor = &s_skeleton_editor;
    if (!skeleton_editor_picks_held())
    {
        return REDDO2D_NONE;
    }
    return skeleton_editor_slot_picked(editor->slot_first)
               ? editor->slot_first
               : EMBED_CALL(r2d_skeleton_bits.lowest, R2dSkeletonBitsCfg, .bits_read = editor->slot_picks,
                            .words = R2D_SKELETON_SLOT_WORDS);
}

static unsigned int skeleton_editor_bone_first(void)
{
    return skeleton_editor_picks_held()
               ? EMBED_CALL(r2d_skeleton_bits.lowest, R2dSkeletonBitsCfg, .bits_read = s_skeleton_editor.bone_picks,
                            .words = R2D_SKELETON_PICK_WORDS)
               : REDDO2D_NONE;
}

// The word of the selection for the row `row` of the tree, with its bit into `bit`. A row of a bone has one, and so has
// a row of an attachment that its `slot` shows. NULL for each other row
static unsigned long long *picks_row(unsigned int row, unsigned long long *bit)
{
    SkeletonEditor *const editor = &s_skeleton_editor;
    const unsigned int kind = editor->tree[row].kind;
    const unsigned int place = editor->tree_places[row];
    if ((kind == REDDO2D_TREE_BONE) && (place < REDDO2D_BONES))
    {
        *bit = 1ULL << (place % 64u);
        return picks_word(place);
    }
    const unsigned int slot = (kind == REDDO2D_TREE_ATTACHMENT) ? skeleton_editor_attachment_slot(place) : REDDO2D_NONE;
    if (slot >= REDDO2D_SLOTS)
    {
        return NULL;
    }
    *bit = 1ULL << (slot % 64u);
    return &editor->slot_picks[slot / 64u];
}

static void skeleton_editor_picks_states(void)
{
    SkeletonEditor *const editor = &s_skeleton_editor;
    const int held = skeleton_editor_picks_held();
    for (unsigned int row = 0u; row < editor->rows; row += 1u)
    {
        unsigned long long bit = 0ULL;
        const unsigned long long *const word = held ? picks_row(row, &bit) : NULL;
        const int picked = (word != NULL) && ((*word & bit) != 0ULL);
        editor->tree[row].selected = picked ? 1u : editor->tree[row].taken;
    }
}

// The word of the selection for the bone or the attachment whose statement is at the line `line` from 1, with its bit
// into `bit`. NULL where the line has neither
static unsigned long long *picks_line(unsigned long long line, unsigned long long *bit)
{
    const SkeletonEditor *const editor = &s_skeleton_editor;
    for (unsigned int at = 0u; at < editor->head.bones; at += 1u)
    {
        if ((unsigned long long)editor->head.bone_lines[at] == line)
        {
            *bit = 1ULL << (at % 64u);
            return picks_word(at);
        }
    }
    unsigned long long *word = NULL;
    for (unsigned int row = 0u; (word == NULL) && (row < editor->rows); row += 1u)
    {
        word = ((unsigned long long)editor->tree[row].line == line) ? picks_row(row, bit) : NULL;
    }
    return word;
}

unsigned long long r2d_skeleton_bones_picked(const R2dSkeletonEditorCfg *args)
{
    const SkeletonEditor *const editor = &s_skeleton_editor;
    unsigned long long bit = 0ULL;
    unsigned long long *const word = picks_line(args->line, &bit);
    if (word == NULL)
    {
        return 0ULL;
    }
    if (!skeleton_editor_picks_held())
    {
        // the bone or the attachment of the cursor is a selection too, and Ctrl adds to it
        unsigned long long lit = 0ULL;
        unsigned long long *const cursor = args->adds ? picks_line(picks_cursor() + 1ULL, &lit) : NULL;
        picks_emptied();
        if (cursor != NULL)
        {
            *cursor |= lit;
            picks_first_kept();
        }
    }
    else if (!args->adds && ((*word & bit) == 0ULL))
    {
        picks_emptied();
    }
    *word = args->adds ? (*word ^ bit) : (*word | bit);
    picks_first_kept();
    unsigned long long line = ((*word & bit) != 0ULL) ? args->line : 0ULL;
    for (unsigned int at = 0u; (line == 0ULL) && (at < editor->head.bones); at += 1u)
    {
        const int picked = ((*picks_word(at) >> (at % 64u)) & 1ULL) != 0ULL;
        line = picked ? editor->head.bone_lines[at] : line;
    }
    for (unsigned int row = 0u; (line == 0ULL) && (row < editor->rows); row += 1u)
    {
        unsigned long long own = 0ULL;
        const unsigned long long *const held = picks_row(row, &own);
        line = ((held != NULL) && ((*held & own) != 0ULL)) ? editor->tree[row].line : line;
    }
    // the view puts the cursor on the statement of the bone, at its line from 0
    s_skeleton_editor.pick_cursor = (line != 0ULL) ? (line - 1ULL) : (unsigned long long)REDDO2D_NONE;
    return line;
}

void r2d_skeleton_bones_cleared(const R2dSkeletonEditorCfg *args)
{
    (void)args;
    picks_emptied();
    skeleton_editor_rows_emptied();
    skeleton_editor_shape_cleared();
}

// Several rows of the tree as the selection, of each kind, as in Spine. Ctrl with a press puts a row into the selection
// or out of it. Shift with a press selects each row from the lead row to the row of the press.
//
// The picks of the bones have a bit for each bone, and for each attachment that its `slot` shows. The picks of the
// constraints have a bit for each constraint. A row of each other kind has `taken`, which stays over a read of the text
// by the identity of the row. The cursor of the text stands on the lead row, which shows its properties

static int skeleton_editor_rows_taken(void)
{
    const SkeletonEditor *const editor = &s_skeleton_editor;
    unsigned int taken = 0u;
    for (unsigned int row = 0u; row < editor->rows; row += 1u)
    {
        taken |= editor->tree[row].taken;
    }
    return taken != 0u;
}

static void skeleton_editor_rows_emptied(void)
{
    SkeletonEditor *const editor = &s_skeleton_editor;
    for (unsigned int row = 0u; row < editor->rows; row += 1u)
    {
        editor->tree[row].taken = 0u;
    }
}

// 1 where the row `row` is that of a constraint with a bit in the picks
static int row_constrains(unsigned int row)
{
    const SkeletonEditor *const editor = &s_skeleton_editor;
    return (editor->tree[row].kind == REDDO2D_TREE_CONSTRAINT) && (editor->tree_places[row] < REDDO2D_CONSTRAINTS);
}

// 1 where the selection has the row `row`
static int row_held(unsigned int row)
{
    const SkeletonEditor *const editor = &s_skeleton_editor;
    unsigned long long bit = 0ULL;
    const unsigned long long *const word = picks_row(row, &bit);
    if (word != NULL)
    {
        return (*word & bit) != 0ULL;
    }
    return row_constrains(row) ? (((s_constraint_picks.picks >> editor->tree_places[row]) & 1ULL) != 0ULL)
                               : (editor->tree[row].taken != 0u);
}

// the row `row` put into the selection with `on` at 1, or out of it
static void row_put(unsigned int row, int on)
{
    SkeletonEditor *const editor = &s_skeleton_editor;
    unsigned long long bit = 0ULL;
    unsigned long long *const word = picks_row(row, &bit);
    if (word != NULL)
    {
        *word = on ? (*word | bit) : (*word & ~bit);
        return;
    }
    if (!row_constrains(row))
    {
        editor->tree[row].taken = on ? 1u : 0u;
        return;
    }
    const unsigned int place = editor->tree_places[row];
    const unsigned long long own = 1ULL << place;
    s_constraint_picks.picks = on ? (s_constraint_picks.picks | own) : (s_constraint_picks.picks & ~own);
    EMBED_CALL(cellul.copy, CatenaFinitaCfg, .dst = s_constraint_picks.names[place], .src = editor->tree[row].name,
               .cap = REDDO2D_CHAIN_BYTES);
}

// Each row of the `count` sorted nodes at `nodes` put into the selection with `on` at 1, or out of it. A `slot` has a
// row in the hierarchy and a row under Draw Order, and the two go together
static void skeleton_editor_nodes_put(const unsigned int *nodes, unsigned int count, int on)
{
    const SkeletonEditor *const editor = &s_skeleton_editor;
    for (unsigned int row = 0u; row < editor->rows; row += 1u)
    {
        const unsigned int node = tree_row_node(row);
        if ((node != REDDO2D_NONE) && EMBED_CALL(r2d_skeleton_sorted.held, R2dSkeletonSortedCfg, .src = nodes,
                                                 .count = count, .bytes = sizeof(unsigned int), .name = node))
        {
            row_put(row, on);
        }
    }
    picks_first_kept();
}

// The lead row put into the selection that Ctrl or Shift changes, as a press alone keeps it by the cursor. The answer
// is its row, or the count of the rows where nothing is the selection
static unsigned int rows_lead_kept(void)
{
    SkeletonEditor *const editor = &s_skeleton_editor;
    const unsigned int lead = tree_row_one();
    if (!skeleton_editor_picks_held())
    {
        picks_emptied();
        editor->pick_cursor = picks_cursor();
    }
    const unsigned int node = tree_row_node(lead);
    if (node == REDDO2D_NONE)
    {
        return editor->rows;
    }
    skeleton_editor_nodes_put(&node, 1u, 1);
    return lead;
}

// The first row of the selection in the order of the tree, or the count of the rows. A constraint has its row under
// Constraints
static unsigned int rows_first_held(void)
{
    const SkeletonEditor *const editor = &s_skeleton_editor;
    unsigned int row = 0u;
    while ((row < editor->rows) && ((tree_row_node(row) == REDDO2D_NONE) || !row_held(row)))
    {
        row += 1u;
    }
    return ((row < editor->rows) && row_constrains(row))
               ? tree_row_placed(REDDO2D_TREE_CONSTRAINT, editor->tree_places[row])
               : row;
}

// The row `next` made the lead row in place of `lead`. The answer is the line that the cursor of the text takes, or 0
// for a `next` past the rows
static unsigned int rows_led(unsigned int next, unsigned int lead)
{
    SkeletonEditor *const editor = &s_skeleton_editor;
    skeleton_editor_tree_edit_closed();
    if (next >= editor->rows)
    {
        return 0u;
    }
    if (next != lead)
    {
        r2d_skeleton_editor_tree_picked(&(R2dSkeletonEditorCfg){.at = next, .adds = 1});
    }
    // the lines of a skeleton count from 1, and the line of the cursor from 0
    editor->pick_cursor = (unsigned long long)editor->tree[next].line - 1ULL;
    return editor->tree[next].line;
}

unsigned int r2d_skeleton_tree_added(const R2dSkeletonEditorCfg *args)
{
    const SkeletonEditor *const editor = &s_skeleton_editor;
    const unsigned int node = tree_row_node(args->at);
    const unsigned int lead = rows_lead_kept();
    if (node == REDDO2D_NONE)
    {
        return rows_led(lead, lead);
    }
    unsigned long long bit = 0ULL;
    // a bone, an attachment on show and a constraint take the lead as they go in, and a row of another kind does not
    const int leads = (picks_row(args->at, &bit) != NULL) || row_constrains(args->at);
    const int goes = row_held(args->at);
    skeleton_editor_nodes_put(&node, 1u, !goes);
    const int stays = !leads && (lead < editor->rows) && row_held(lead);
    return rows_led(stays ? lead : (goes ? rows_first_held() : args->at), lead);
}

unsigned int r2d_skeleton_tree_ranged(const R2dSkeletonEditorCfg *args)
{
    const SkeletonEditor *const editor = &s_skeleton_editor;
    const unsigned int lead = rows_lead_kept();
    unsigned int *const nodes = (tree_row_node(args->at) != REDDO2D_NONE)
                                    ? g_platform_guard->temporary_buf_alloc(
                                          ((size_t)editor->seen + 2u) * sizeof(unsigned int), g_skeleton_owner)
                                    : NULL;
    if (nodes == NULL)
    {
        return rows_led(lead, lead);
    }
    if (!args->adds)
    {
        picks_emptied();
        skeleton_editor_rows_emptied();
        s_constraint_picks.picks = 0ULL;
    }
    const unsigned int from = (lead < editor->rows) ? lead : args->at;
    // the range goes over the rows as they stand on show
    const unsigned int from_place = fold_place(from);
    const unsigned int at_place = fold_place(args->at);
    const unsigned int first = (from_place < at_place) ? from_place : at_place;
    const unsigned int last = (from_place < at_place) ? at_place : from_place;
    // the place of a lead row that is not on show is that of the next row, which stands past the end of the range
    const int past =
        (last == from_place) && (last != first) && ((last >= editor->seen) || (editor->tree_seen[last] != from));
    // a closed arrow can hide the lead row, and it stays in the selection
    nodes[0] = tree_row_node(from);
    unsigned int count = 1u;
    for (unsigned int at = first; (at < editor->seen) && ((at < last) || ((at == last) && !past)); at += 1u)
    {
        nodes[count] = tree_row_node(editor->tree_seen[at]);
        count += (nodes[count] != REDDO2D_NONE) ? 1u : 0u;
    }
    skeleton_editor_nodes_put(nodes,
                              EMBED_CALL(r2d_skeleton_sorted.lines, R2dSkeletonSortedCfg, .dst = nodes, .count = count,
                                         .owner = g_skeleton_owner),
                              1);
    g_platform_guard->buf_release(nodes, g_skeleton_owner);
    return rows_led(from, lead);
}

// Find and replace of Spine over the names of the nodes, or over the paths of the images. Each change of the pane finds
// the matches again from the text of the view (skeleton_replace.c)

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
static SkeletonReplace s_replace = {.settings = {.types = REDDO2D_FIND_ALL}};

static R2dSkeletonReplaceShown skeleton_editor_replace_shown(void)
{
    return (R2dSkeletonReplaceShown){.open = s_replace.open,
                                     .find = s_replace.settings.find,
                                     .with = s_replace.settings.with,
                                     .options = s_replace.settings.options,
                                     .scope = s_replace.settings.scope,
                                     .paths = s_replace.settings.paths,
                                     .types = s_replace.settings.types,
                                     .wrong = s_replace.matches.wrong,
                                     .count = s_replace.matches.count,
                                     .checked = s_replace.matches.checked,
                                     .first = s_replace.matches.first,
                                     .rows = s_replace.matches.rows,
                                     .row = s_replace.matches.row};
}

static const char *skeleton_editor_replace_text(unsigned int field)
{
    return s_replace.open ? ((field == R2D_SKELETON_FIELD_FIND) ? s_replace.settings.find : s_replace.settings.with)
                          : NULL;
}

static void skeleton_editor_replace_aged(void)
{
    s_replace.aged = 1;
}

// The image preview of the tree, as in Spine. A rest of the pointer on a `slot`, a region or a mesh opens the pose bake
// of the text. The viewport then shows the attachment of the row in its `slot`, and the pose bake draws its image
// alone (bake_picture.c)
static int skeleton_editor_picture_viewed(void)
{
    return s_picture.showing && (s_picture.node != REDDO2D_NONE);
}

static R2dSheetFrame skeleton_editor_picture_frame(void)
{
    const int shows = skeleton_editor_picture_viewed() && s_picture.drawn;
    return (R2dSheetFrame){.page = SKELETON_EDITOR_PICTURE_PAGE,
                           .x = s_picture.box[0],
                           .y = s_picture.box[1],
                           .width = shows ? s_picture.box[2] : 0u,
                           .height = shows ? s_picture.box[3] : 0u};
}

static int skeleton_editor_picture_row(const WindowImageRowCfg *args)
{
    const int inside = s_picture.drawn && (args->y < PICTURE_SIDE) && (args->x <= PICTURE_SIDE) &&
                       (args->width <= (PICTURE_SIDE - args->x));
    if (inside)
    {
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = args->out,
                   .src = &s_picture_pixels[((size_t)args->y * PICTURE_SIDE) + args->x],
                   .bytes = (size_t)args->width * sizeof(Color));
    }
    return inside;
}

static unsigned long long skeleton_editor_picture_deadline(void)
{
    return s_picture.rest_ms;
}

static void skeleton_editor_picture_ended(void)
{
    s_picture.drawn = 0;
}

static void skeleton_editor_picture_aged(void)
{
    // the places of the nodes and of the rows are those of the new tree
    s_picture = (SkeletonPicture){.node = REDDO2D_NONE, .attachment = REDDO2D_NONE, .slot = REDDO2D_NONE};
}

static void skeleton_editor_picture_found(const Reddo2dSkeleton *skeleton, const Reddo2dPose *pose)
{
    const int viewed = skeleton_editor_picture_viewed();
    const unsigned int kind = viewed ? REDDO2D_SKELETON_KIND(s_picture.node) : 0u;
    const unsigned int index = viewed ? REDDO2D_SKELETON_INDEX(s_picture.node) : 0u;
    const int slotted = (kind == REDDO2D_SKELETON_SLOT) && (index < skeleton->count.slots);
    const unsigned int own = (kind == REDDO2D_NODE_ATTACHMENT) ? index : REDDO2D_NONE;
    const unsigned int found = slotted ? pose->slots[index].attachment : own;
    const int imaged = (found < skeleton->count.attachments) &&
                       (skeleton_editor_option_kind(skeleton->attachments[found].type) == R2D_SKELETON_OPTION_IMAGES);
    s_picture.drawn = s_picture.drawn && imaged && (found == s_picture.attachment);
    s_picture.attachment = imaged ? found : REDDO2D_NONE;
    s_picture.slot = imaged ? skeleton->attachments[found].slot : REDDO2D_NONE;
}

static void skeleton_editor_picture_posed(const Reddo2dSkeleton *skeleton, Reddo2dPose *pose)
{
    if (s_picture.slot < skeleton->count.slots)
    {
        pose->slots[s_picture.slot].attachment = s_picture.attachment;
    }
}

static void skeleton_editor_picture_drawn(void)
{
    if ((s_picture.attachment == REDDO2D_NONE) || s_picture.drawn)
    {
        return;
    }
    Raster raster = {.width = PICTURE_SIDE, .height = PICTURE_SIDE, .pixels = s_picture_pixels};
    s_picture.drawn =
        EMBED_CALL(reddo2d_bake.pictured, Reddo2dBakeCfg, .pose_bake = &s_skeleton_editor.pose_sheet.pose_bake,
                   .attachment = s_picture.attachment, .image_out = &raster, .box_out = s_picture.box) == REDDO2D_READ;
}

// the viewport and the image drawn again for the row under the pointer, or as they are with no preview
static void picture_changed(void)
{
    s_picture.attachment = REDDO2D_NONE;
    s_picture.slot = REDDO2D_NONE;
    s_picture.drawn = 0;
    skeleton_editor_frame_read();
}

static int skeleton_editor_picture_followed(unsigned long long now_ms)
{
    const int ends = (s_picture.rest_ms != 0ULL) && (now_ms >= s_picture.rest_ms);
    if (ends)
    {
        s_picture.rest_ms = 0ULL;
        s_picture.showing = 1;
        picture_changed();
    }
    return ends;
}

// the node of the row `row` where a `slot` or an attachment stands there, else REDDO2D_NONE
static unsigned int picture_row_node(unsigned int row)
{
    const unsigned int node = tree_row_node(row);
    const unsigned int kind = (node != REDDO2D_NONE) ? REDDO2D_SKELETON_KIND(node) : 0u;
    return ((kind == REDDO2D_SKELETON_SLOT) || (kind == REDDO2D_NODE_ATTACHMENT)) ? node : REDDO2D_NONE;
}

void r2d_skeleton_picture_pointed(const R2dSkeletonEditorCfg *args)
{
    const unsigned int node = args->on ? picture_row_node(args->at) : REDDO2D_NONE;
    if (args->on && (node == s_picture.node))
    {
        s_picture.row = args->at;
        return;
    }
    const int viewed = skeleton_editor_picture_viewed();
    const int tips = skeleton_editor_setting_on(R2D_SKELETON_SETTING_TOOLTIPS);
    s_picture.node = node;
    s_picture.row = args->at;
    s_picture.showing = s_picture.showing && args->on && tips;
    const int rests = tips && (node != REDDO2D_NONE) && !s_picture.showing;
    s_picture.rest_ms = rests ? (args->now_ms + PICTURE_REST_MS) : 0ULL;
    if (viewed || skeleton_editor_picture_viewed())
    {
        picture_changed();
    }
}

int r2d_skeleton_picture_asked(const R2dSkeletonEditorCfg *args)
{
    (void)args;
    if (s_picture.node == REDDO2D_NONE)
    {
        return 0;
    }
    s_picture.rest_ms = 0ULL;
    s_picture.showing = 1;
    picture_changed();
    return 1;
}

// the images that the art of `skeleton` does not have
static void replace_missing_read(const Reddo2dSkeleton *skeleton, void *context)
{
    (void)context;
    char folder[PATH_MAX_LEN];
    skeleton_editor_folder(folder);
    (void)EMBED_CALL(reddo2d_art.missing, Reddo2dArtCfg, .folder = folder, .skeleton_read = skeleton,
                     .missing_out = s_replace.missing, .owner = g_skeleton_owner);
}

// the matches of the read in `skeleton`, with its active skin
static void replace_read(const Reddo2dSkeleton *skeleton, void *context)
{
    R2dSkeletonReplaceRead *const read = (R2dSkeletonReplaceRead *)context;
    read->skin = skeleton_editor_skin_of(skeleton);
    r2d_skeleton_replace_read(skeleton, read);
}

// The read of the pane with the selected nodes `nodes`, and with its replace where `puts` is 1
static R2dSkeletonReplaceRead replace_read_begun(const unsigned int *nodes, unsigned int count, int puts)
{
    return (R2dSkeletonReplaceRead){.settings = &s_replace.settings,
                                    .off = s_replace.off,
                                    .missing = s_replace.missing,
                                    .refused = s_replace.refused,
                                    .puts = puts,
                                    .nodes = nodes,
                                    .count = count,
                                    .matches = &s_replace.matches};
}

// The matches found again in the text of the view. A find of other nodes, `fresh` 1, puts each check on
static void replace_found(int fresh)
{
    if (!s_replace.open)
    {
        return;
    }
    if (fresh)
    {
        EMBED_CALL(memor.set, MemoriaCfg, .dst = s_replace.off, .val = 0, .bytes = sizeof(s_replace.off));
        s_replace.matches.first = 0u;
        s_replace.refused = 0;
    }
    unsigned int count = 0u;
    unsigned int *const nodes = tree_nodes_taken(&count);
    R2dSkeletonReplaceRead read = replace_read_begun(nodes, count, 0);
    skeleton_editor_text_used(s_skeleton_editor.key, replace_read, &read, &read.run);
    if (nodes != NULL)
    {
        g_platform_guard->buf_release(nodes, g_skeleton_owner);
    }
    s_replace.aged = 0;
}

static void replace_missing_found(void)
{
    if (((s_replace.settings.options >> R2D_SKELETON_REPLACE_MISSING) & 1u) != 0u)
    {
        R2dSkeletonTreeEditRead read = {.action = R2D_SKELETON_TREE_NONE};
        tree_edit_text_each(s_skeleton_editor.key, replace_missing_read, &read);
    }
}

static void skeleton_editor_replace_followed(void)
{
    if (s_replace.open && s_replace.aged)
    {
        replace_missing_found();
        replace_found(1);
    }
}

static void skeleton_editor_replace_typed(void)
{
    const SkeletonEditor *const editor = &s_skeleton_editor;
    if (!s_replace.open || !field_replaces(editor->field))
    {
        return;
    }
    const int finds = editor->field == R2D_SKELETON_FIELD_FIND;
    char *const text = finds ? s_replace.settings.find : s_replace.settings.with;
    // the text of a field is shorter than its room
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = text, .src = editor->field_text, .bytes = editor->field_length);
    text[editor->field_length] = '\0';
    s_replace.refused = 0;
    replace_found(finds);
}

void r2d_skeleton_replace_opened(const R2dSkeletonEditorCfg *args)
{
    SkeletonEditor *const editor = &s_skeleton_editor;
    s_replace.open = args->on != 0;
    editor->field_open = editor->field_open && !field_replaces(editor->field);
    if (s_replace.open)
    {
        replace_missing_found();
        replace_found(1);
        EMBED_CALL(r2d_skeleton_field.opened, R2dSkeletonEditorCfg, .at = R2D_SKELETON_FIELD_FIND);
    }
}

void r2d_skeleton_replace_turned(const R2dSkeletonEditorCfg *args)
{
    s_replace.settings.options ^= 1u << (args->at % R2D_SKELETON_REPLACE_OPTIONS);
    replace_missing_found();
    replace_found(1);
}

void r2d_skeleton_replace_scoped(const R2dSkeletonEditorCfg *args)
{
    s_replace.settings.scope = args->at % R2D_SKELETON_REPLACE_SCOPES;
    replace_found(1);
}

void r2d_skeleton_replace_fielded(const R2dSkeletonEditorCfg *args)
{
    s_replace.settings.paths = args->on != 0;
    replace_found(1);
}

void r2d_skeleton_replace_typed(const R2dSkeletonEditorCfg *args)
{
    const unsigned int bit = 1u << (args->at % REDDO2D_FIND_TYPES);
    s_replace.settings.types = args->adds ? (s_replace.settings.types ^ bit) : bit;
    replace_found(1);
}

void r2d_skeleton_replace_checked(const R2dSkeletonEditorCfg *args)
{
    if (args->every)
    {
        EMBED_CALL(memor.set, MemoriaCfg, .dst = s_replace.off, .val = (args->on != 0) ? 0 : 0xff,
                   .bytes = sizeof(s_replace.off));
    }
    else if (args->at < s_replace.matches.count)
    {
        s_replace.off[args->at / 64u] ^= 1ULL << (args->at % 64u);
    }
    s_replace.refused = 0;
    replace_found(0);
}

void r2d_skeleton_replace_scrolled(const R2dSkeletonEditorCfg *args)
{
    // the matches are a few thousand at most, and so are the rows of one turn
    const long long first = (long long)s_replace.matches.first + (long long)args->rows;
    s_replace.matches.first = (first > 0) ? (unsigned int)first : 0u;
    replace_found(0);
}

unsigned int r2d_skeleton_replace_selected(const R2dSkeletonEditorCfg *args)
{
    (void)args;
    const unsigned int lead = rows_lead_kept();
    if (!s_replace.open)
    {
        return 0u;
    }
    unsigned int *const nodes = g_platform_guard->temporary_buf_alloc(
        ((size_t)s_replace.matches.count + 1u) * sizeof(unsigned int), g_skeleton_owner);
    if (nodes == NULL)
    {
        return 0u;
    }
    const unsigned int count = r2d_skeleton_replace_nodes(&s_replace.matches, s_replace.off, nodes);
    unsigned int line = 0u;
    if (count != 0u)
    {
        picks_emptied();
        skeleton_editor_rows_emptied();
        s_constraint_picks.picks = 0ULL;
        skeleton_editor_nodes_put(nodes,
                                  EMBED_CALL(r2d_skeleton_sorted.lines, R2dSkeletonSortedCfg, .dst = nodes,
                                             .count = count, .owner = g_skeleton_owner),
                                  1);
        line = rows_led(rows_first_held(), lead);
    }
    g_platform_guard->buf_release(nodes, g_skeleton_owner);
    return line;
}

int r2d_skeleton_replace_put(const R2dSkeletonEditorCfg *args)
{
    if (!s_replace.open)
    {
        return 0;
    }
    unsigned int count = 0u;
    unsigned int *const nodes = tree_nodes_taken(&count);
    R2dSkeletonReplaceRead read = replace_read_begun(nodes, count, 1);
    // a new name changes the identity of its row, and each row keeps its state at its place
    s_rows_staying = s_skeleton_editor.rows;
    const int changed = skeleton_editor_run_stayed(args->key, &read.run, replace_read, &read);
    s_rows_staying = 0u;
    if (nodes != NULL)
    {
        g_platform_guard->buf_release(nodes, g_skeleton_owner);
    }
    // names that the judge let go can still not read together, and then each arrow has the color of an error
    s_replace.refused = !changed && (read.run.text != NULL);
    replace_found(changed);
    return changed;
}

unsigned int r2d_skeleton_tree_linked(const R2dSkeletonEditorCfg *args)
{
    SkeletonEditor *const editor = &s_skeleton_editor;
    unsigned int count = 0u;
    unsigned int *const nodes = tree_nodes_taken(&count);
    if (nodes == NULL)
    {
        return 0u;
    }
    unsigned int line = 0u;
    // each node has a row at least, and a node goes in once
    const unsigned int room = editor->rows;
    unsigned int *const found =
        g_platform_guard->temporary_buf_alloc(((size_t)room + 1u) * sizeof(unsigned int), g_skeleton_owner);
    R2dSkeletonTreeRelated use = {.from = nodes, .from_count = count, .type = args->at, .nodes = found, .room = room};
    if (found != NULL)
    {
        skeleton_editor_text_used(editor->key, r2d_skeleton_tree_related.found, &use, NULL);
    }
    if (use.count != 0u)
    {
        picks_emptied();
        skeleton_editor_rows_emptied();
        s_constraint_picks.picks = 0ULL;
        skeleton_editor_nodes_put(found,
                                  EMBED_CALL(r2d_skeleton_sorted.lines, R2dSkeletonSortedCfg, .dst = found,
                                             .count = use.count, .owner = g_skeleton_owner),
                                  1);
        // the lead row of the old selection goes out of it
        line = rows_led(rows_first_held(), editor->rows);
    }
    if (found != NULL)
    {
        g_platform_guard->buf_release(found, g_skeleton_owner);
    }
    g_platform_guard->buf_release(nodes, g_skeleton_owner);
    return line;
}

void r2d_skeleton_tree_deselected(const R2dSkeletonEditorCfg *args)
{
    (void)args;
    r2d_skeleton_editor_tree_picked(&(R2dSkeletonEditorCfg){.at = s_skeleton_editor.rows});
    r2d_skeleton_bones_cleared(&(R2dSkeletonEditorCfg){.key = NULL});
    s_skeleton_editor.deselected = 1;
}

void r2d_skeleton_bones_boxed(const R2dSkeletonEditorCfg *args)
{
    SkeletonEditor *const editor = &s_skeleton_editor;
    editor->bone_boxing = 1;
    editor->box_adds = args->adds;
    editor->box_grip = args->grip;
    editor->box_flips = args->flips;
    editor->bone_box[0] = args->x;
    editor->bone_box[1] = args->y;
    editor->bone_box[2] = args->x;
    editor->bone_box[3] = args->y;
}

int r2d_skeleton_bones_swept(const R2dSkeletonEditorCfg *args)
{
    SkeletonEditor *const editor = &s_skeleton_editor;
    if (!editor->bone_boxing)
    {
        return 0;
    }
    editor->bone_box[2] = args->x;
    editor->bone_box[3] = args->y;
    return 1;
}

static int skeleton_editor_box_shown(void)
{
    const SkeletonEditor *const editor = &s_skeleton_editor;
    const float across = arith_abs_f32(editor->bone_box[2] - editor->bone_box[0]);
    const float down = arith_abs_f32(editor->bone_box[3] - editor->bone_box[1]);
    return editor->bone_boxing && (arith_max_f32(across, down) >= editor->box_grip);
}

static void skeleton_editor_cursor_placed(const char *key, unsigned long long line)
{
    // the lines of a skeleton count from 1, and the lines of the view from 0
    const ViewInput placed = {.type = VIEW_POSITION, .row = line - 1ULL, .column = 0ULL};
    char why[ERR_MSG_MAX_LEN];
    VerbaLinea err_msg = mmgr_line_over(why, sizeof(why));
    (void)EMBED_CALL(view_input_table.input, ViewInputCfg, .key = key, .input = &placed, .err_msg = &err_msg);
}

static void skeleton_editor_picks_released(void)
{
    SkeletonEditor *const editor = &s_skeleton_editor;
    const int boxes = skeleton_editor_box_shown();
    editor->bone_boxing = 0;
    // a press with Ctrl on a thing that did not go far is no box
    if (!boxes)
    {
        return;
    }
    if (skeleton_editor_paths_boxed(editor->bone_box, editor->box_adds) ||
        skeleton_editor_mesh_boxed(editor->bone_box, editor->box_adds))
    {
        return;
    }
    if (!editor->box_adds || !skeleton_editor_picks_held())
    {
        picks_emptied();
    }
    editor->pick_cursor = picks_cursor();
    const Reddo2dSelectBox box = skeleton_editor_box(editor->bone_box);
    // the bones on show are those of a frame, and a view with no frame shows none
    const unsigned int bones = editor->framed ? editor->head.bones : 0u;
    // with the selection of bones off, a box takes none
    const int takes = skeleton_editor_option_on(R2D_SKELETON_OPTION_BONES, R2D_SKELETON_OPTION_SELECT);
    // the first bone in the box, and whether the cursor is on a selected bone
    unsigned int first = REDDO2D_NONE;
    int stays = 0;
    for (unsigned int at = 0u; at < bones; at += 1u)
    {
        const Reddo2dBakeBone *const bone = &editor->bones[at];
        const int inside = takes && skeleton_editor_bone_viewed(at) && skeleton_editor_bone_selects(at) &&
                           (bone->x0 >= box.left) && (bone->x0 <= box.right) && (bone->y0 >= box.top) &&
                           (bone->y0 <= box.bottom);
        *picks_word(at) |= (unsigned long long)inside << (at % 64u);
        first = (inside && (first == REDDO2D_NONE)) ? at : first;
        const int lit = (unsigned long long)editor->head.bone_lines[at] == (editor->pick_cursor + 1ULL);
        const int picked = ((*picks_word(at) >> (at % 64u)) & 1ULL) != 0ULL;
        stays = stays || (lit && picked);
    }
    skeleton_editor_items_boxed();
    unsigned long long line = (first != REDDO2D_NONE) ? (unsigned long long)editor->head.bone_lines[first] : 0ULL;
    for (unsigned int slot = 0u; slot < REDDO2D_SLOTS; slot += 1u)
    {
        const int picked = ((editor->slot_picks[slot / 64u] >> (slot % 64u)) & 1ULL) != 0ULL;
        const unsigned long long own = picked ? skeleton_editor_slot_line(slot) : 0ULL;
        stays = stays || ((own != 0ULL) && (own == (editor->pick_cursor + 1ULL)));
        line = (line == 0ULL) ? own : line;
    }
    picks_first_kept();
    // the row of the cursor leads the selection, and the Inspector shows its properties
    const unsigned long long lead = stays ? (editor->pick_cursor + 1ULL) : line;
    const unsigned int row = tree_row_lined(
        R2D_SKELETON_TREE_KIND(REDDO2D_TREE_BONE) | R2D_SKELETON_TREE_KIND(REDDO2D_TREE_ATTACHMENT), lead);
    if (row < editor->rows)
    {
        r2d_skeleton_editor_tree_picked(&(R2dSkeletonEditorCfg){.at = row, .adds = editor->box_adds});
    }
    if ((line == 0ULL) || stays)
    {
        return;
    }
    // the lines of a skeleton count from 1, and the lines of the view from 0
    skeleton_editor_cursor_placed(editor->key, line);
    editor->pick_cursor = line - 1ULL;
    EMBED_CALL(r2d_skeleton_vertices.shaped, R2dSkeletonEditorCfg, .key = editor->key, .line = line);
}

// The mode of the skeleton editor, its active animation, and the play of that animation. The
// frame on show counts from the first frame of the animation. A play moves it on at the end of the time of each frame,
// as the bake gives that time. A play that reaches an end goes round where the loop is on, and stops where it is off

// The span of the animation `at` of the sheet read into the editor. It has no frames where the store holds none
static void play_span_read(unsigned int at)
{
    SkeletonEditor *const editor = &s_skeleton_editor;
    if ((at == REDDO2D_NONE) || !EMBED_CALL(r2d_sheets.span, CliServersSheetsCfg, .path = editor->path,
                                            .puts = editor->head.puts, .at = at, .span_out = &editor->span))
    {
        editor->span = (R2dSheetSpan){0};
    }
}

// The time of the frame on show in milliseconds at the speed of Playback, 1 at least
static unsigned long long play_duration(void)
{
    const unsigned long long duration = s_skeleton_editor.frame.duration;
    const unsigned long long slowed = (duration * 100ULL) / (unsigned long long)s_playback.speed;
    return (slowed != 0ULL) ? slowed : 1ULL;
}

// The Playback view of Spine. Timeline FPS changes the fps of the text, and each key stays on its frame. Speed is the
// speed of the play alone, and the text does not hold it.
//
// With Interpolated on, the play shows a pose of the text at each step of a display, between the frames too. With it
// off, the play shows the frames alone. With Stepped on, each key holds up to the next one

// the milliseconds between two poses of a play, one refresh of a display at 60 Hz
#define PLAYBACK_STEP_MS 16ULL

static int skeleton_editor_playback_between(void)
{
    const SkeletonEditor *const editor = &s_skeleton_editor;
    return (editor->mode == R2D_SKELETON_EDITOR_ANIMATE) && (editor->playing != 0) &&
           (((s_playback.checks >> R2D_SKELETON_PLAYBACK_INTERPOLATED) & 1u) != 0u);
}

static unsigned int skeleton_editor_part(void)
{
    const int rests = !s_playback.played && (s_skeleton_editor.playing == 0);
    // the part is a share of a frame from 0 up to 1
    return rests ? (unsigned int)arith_round_f32(s_playback.part * (float)REDDO2D_DOPESHEET_PARTS) : 0u;
}

static unsigned int skeleton_editor_place(void)
{
    return (s_skeleton_editor.at * REDDO2D_DOPESHEET_PARTS) + skeleton_editor_part();
}

static float skeleton_editor_frames(void)
{
    // a place on the timeline is a few million parts at most, inside the places of a float
    return (float)skeleton_editor_place() / (float)REDDO2D_DOPESHEET_PARTS;
}

static unsigned int skeleton_editor_key_place(const Reddo2dSkeleton *skeleton, const Reddo2dKey *key)
{
    return EMBED_CALL(reddo2d_dopesheet_rate.placed, Reddo2dDopesheetCfg, .seconds = key->time, .fps = skeleton->fps);
}

// the place `part` parts after the frame `at` put on show, with no play. The changes that no key holds go with a new
// place
static void position_put(unsigned int at, unsigned int part)
{
    SkeletonEditor *const editor = &s_skeleton_editor;
    editor->at = (at < R2D_SKELETON_FRAMES_MOST) ? at : R2D_SKELETON_FRAMES_MOST;
    editor->playing = 0;
    s_playback.played = 0;
    s_playback.part = (float)(part % REDDO2D_DOPESHEET_PARTS) / (float)REDDO2D_DOPESHEET_PARTS;
    skeleton_editor_frame_read();
}

// 1 where the bake of the servers has no pose for the place on show: between two frames, and past the end
static int position_poses(void)
{
    return (skeleton_editor_part() != 0u) || (s_skeleton_editor.at >= s_skeleton_editor.span.frames);
}

static int skeleton_editor_playback_posing(void)
{
    const SkeletonEditor *const editor = &s_skeleton_editor;
    const int stepped = ((s_playback.checks >> R2D_SKELETON_PLAYBACK_STEPPED) & 1u) != 0u;
    return (editor->mode == R2D_SKELETON_EDITOR_ANIMATE) && (editor->span.frames != 0u) &&
           (stepped || skeleton_editor_playback_between() || position_poses());
}

// The pose of the play at `now_ms`, between the frame on show and the next one. 1 where it is time for one. A play with
// Repeat on holds the end of the animation, where no frame follows
static int playback_between_shown(unsigned long long now_ms)
{
    const SkeletonEditor *const editor = &s_skeleton_editor;
    if (!skeleton_editor_playback_between() || (now_ms < s_playback.next_ms))
    {
        return 0;
    }
    const unsigned long long whole = play_duration();
    const unsigned long long left = editor->due_ms - now_ms;
    // the milliseconds of a frame are far inside a float
    const float part = 1.0f - arith_min_f32((float)left / (float)whole, 1.0f);
    const int last = editor->loop && ((editor->at + 1u) >= editor->span.frames);
    const int ends = (editor->playing > 0) ? last : (editor->at == 0u);
    s_playback.part = ends ? 0.0f : (part * (float)editor->playing);
    s_playback.played = 1;
    s_playback.next_ms = now_ms + PLAYBACK_STEP_MS;
    skeleton_editor_frame_read();
    return 1;
}

static float skeleton_editor_moment(void)
{
    // a frame of an animation is a few thousand at most, far inside the places of a float
    return (float)s_skeleton_editor.at + s_playback.part;
}

static R2dSkeletonPlaybackShown skeleton_editor_playback_shown(void)
{
    // an fps of a text is a small number, 0 at least
    const unsigned int own = (unsigned int)arith_round_f32((float)s_playback.own);
    return (R2dSkeletonPlaybackShown){
        .sliders = {(s_playback.slider == (R2D_SKELETON_PLAYBACK_FPS + 1u)) ? s_playback.fps : own, s_playback.speed},
        .slider = s_playback.slider,
        .checks = s_playback.checks};
}

void r2d_skeleton_playback_slid(const R2dSkeletonEditorCfg *args)
{
    if (args->at >= R2D_SKELETON_PLAYBACK_SLIDERS)
    {
        return;
    }
    const int speeds = args->at == R2D_SKELETON_PLAYBACK_SPEED;
    const unsigned int most = speeds ? R2D_SKELETON_PLAYBACK_SPEED_MOST : R2D_SKELETON_PLAYBACK_FPS_MOST;
    const unsigned int low = (args->to < most) ? args->to : most;
    const unsigned int number = (low > 1u) ? low : 1u;
    s_playback.slider = args->at + 1u;
    s_playback.speed = speeds ? number : s_playback.speed;
    s_playback.fps = speeds ? s_playback.fps : number;
}

void r2d_skeleton_playback_checked(const R2dSkeletonEditorCfg *args)
{
    // a check past the table changes nothing
    s_playback.checks ^= (args->at < R2D_SKELETON_PLAYBACK_CHECKS) ? (1u << args->at) : 0u;
    s_playback.part = 0.0f;
    skeleton_editor_frame_read();
}

int r2d_skeleton_playback_released(const R2dSkeletonEditorCfg *args)
{
    const int rates = s_playback.slider == (R2D_SKELETON_PLAYBACK_FPS + 1u);
    s_playback.slider = 0u;
    if (!rates || (s_playback.fps == skeleton_editor_playback_shown().sliders[R2D_SKELETON_PLAYBACK_FPS]))
    {
        return 0;
    }
    Position cursor = {0ULL, 0ULL};
    (void)EMBED_CALL(view_cursor_table.cursor, ViewCursorCfg, .key = args->key, .cursor = &cursor);
    R2dSkeletonChangeRate rate = {.fps = (double)s_playback.fps};
    skeleton_editor_text_used(args->key, r2d_skeleton_change.rate, &rate, &rate.run);
    if (skeleton_editor_run_put(args->key, &rate.run) == 0u)
    {
        return 0;
    }
    skeleton_editor_cursor_placed(args->key, cursor.line + 1ULL);
    skeleton_editor_tree_read();
    return 1;
}

// The frame on show moved one frame the way `way`, 1 forward and -1 backward. At an end it goes round to the other end
// where the loop is on. Else it goes on past the end of the animation, and backward it stops at the frame 0. With
// `ranges`, a play with the loop on stays inside the loop range where it has both its ends. A frame outside the range
// goes round into it
static void play_stepped(int way, int ranges)
{
    SkeletonEditor *const editor = &s_skeleton_editor;
    unsigned int low = 0u;
    unsigned int high = 0u;
    const int ranged = skeleton_editor_loop_range(&low, &high) && ranges && editor->loop;
    low = ranged ? low : 0u;
    high = ranged ? high : (editor->span.frames - 1u);
    const int forward = way > 0;
    const unsigned int beyond = editor->loop ? high : R2D_SKELETON_FRAMES_MOST;
    const unsigned int end = forward ? beyond : low;
    const unsigned int round = forward ? low : high;
    // a step back from a place between two frames goes to the frame before it
    const unsigned int back = (skeleton_editor_part() != 0u) ? 0u : 1u;
    const int at_end = forward ? (editor->at >= end) : ((editor->at <= end) && (back != 0u));
    const int outside = ranged && ((editor->at < low) || (editor->at > high));
    const unsigned int next = forward ? (editor->at + 1u) : (editor->at - back);
    editor->playing = (at_end && !editor->loop) ? 0 : editor->playing;
    editor->at = (at_end || outside) ? (editor->loop ? round : end) : next;
    s_playback.part = 0.0f;
    s_playback.played = 0;
    s_playback.frames += 1.0;
    skeleton_editor_sheet_current_kept();
    skeleton_editor_frame_read();
}

// The new animation made the active one, where the sheet has its frames. 1 where it is, or 0
static int play_new_found(void)
{
    SkeletonEditor *const editor = &s_skeleton_editor;
    if ((editor->animation_new[0] == '\0') || (editor->head.refusal_length != 0u))
    {
        return 0;
    }
    unsigned int ordinal = 0u;
    const unsigned int row =
        TREE_FOUND(r2d_skeleton_tree_find.animation, .name = editor->animation_new, .ordinal_out = &ordinal);
    R2dSheetSpan span = {0};
    const int framed = (row < editor->rows) &&
                       EMBED_CALL(r2d_sheets.span, CliServersSheetsCfg, .path = editor->path, .puts = editor->head.puts,
                                  .at = ordinal, .span_out = &span) &&
                       EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = span.name, .other = editor->animation_new,
                                  .cap = REDDO2D_CHAIN_BYTES);
    if (!framed)
    {
        return 0;
    }
    editor->animation_new[0] = '\0';
    return EMBED_CALL(r2d_skeleton_editor.animated, R2dSkeletonEditorCfg, .at = row);
}

static void skeleton_editor_span_found(void)
{
    SkeletonEditor *const editor = &s_skeleton_editor;
    if (play_new_found())
    {
        return;
    }
    // a text that the bake refuses keeps the active animation for the next text that bakes
    if ((editor->span.frames == 0u) || (editor->head.refusal_length != 0u))
    {
        return;
    }
    char name[REDDO2D_CHAIN_BYTES];
    EMBED_CALL(cellul.copy, CatenaFinitaCfg, .dst = name, .src = editor->span.name, .cap = REDDO2D_CHAIN_BYTES);
    unsigned int ordinal = 0u;
    const unsigned int row = TREE_FOUND(r2d_skeleton_tree_find.animation, .name = name, .ordinal_out = &ordinal);
    play_span_read((row < editor->rows) ? ordinal : REDDO2D_NONE);
    const int kept = (editor->span.frames != 0u) && EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = editor->span.name,
                                                               .other = name, .cap = REDDO2D_CHAIN_BYTES);
    editor->span = kept ? editor->span : (R2dSheetSpan){0};
    editor->playing = kept ? editor->playing : 0;
    editor->loop_ends[0] = kept ? editor->loop_ends[0] : REDDO2D_NONE;
    editor->loop_ends[1] = kept ? editor->loop_ends[1] : REDDO2D_NONE;
    editor->at = kept ? editor->at : 0u;
    s_playback.part = kept ? s_playback.part : 0.0f;
}

static int skeleton_editor_advanced(unsigned long long now_ms)
{
    SkeletonEditor *const editor = &s_skeleton_editor;
    if ((editor->playing == 0) || (editor->span.frames == 0u))
    {
        EMBED_CALL(r2d_skeleton_audio.stopped, R2dSkeletonAudioCfg, .event = 0u);
        // a play that ended leaves the frame on show whole, and a press between two frames keeps its place
        const int left = s_playback.played && (s_playback.part != 0.0f);
        s_playback.part = s_playback.played ? 0.0f : s_playback.part;
        s_playback.played = 0;
        if (left)
        {
            skeleton_editor_frame_read();
        }
        return left;
    }
    if (now_ms < editor->due_ms)
    {
        return playback_between_shown(now_ms);
    }
    play_stepped(editor->playing, 1);
    s_playback.next_ms = now_ms + PLAYBACK_STEP_MS;
    skeleton_editor_event_passed(now_ms);
    // a play that falls behind by more than a frame starts its count again from now
    const unsigned long long next = editor->due_ms + play_duration();
    editor->due_ms = (next > now_ms) ? next : (now_ms + play_duration());
    return 1;
}

unsigned long long r2d_skeleton_editor_deadline_ms(const R2dSkeletonEditorCfg *args)
{
    (void)args;
    const SkeletonEditor *const editor = &s_skeleton_editor;
    const int plays =
        (editor->mode == R2D_SKELETON_EDITOR_ANIMATE) && (editor->playing != 0) && (editor->span.frames != 0u);
    // the poses between two frames come before the next frame
    const int between = plays && skeleton_editor_playback_between() && (s_playback.next_ms < editor->due_ms);
    const unsigned long long played = plays ? (between ? s_playback.next_ms : editor->due_ms) : 0ULL;
    const unsigned long long previewed = skeleton_editor_preview_deadline();
    // the soonest of the times, where each is not 0
    // the sounds of a play that stopped end at once, and the time 1 is long past
    const int sounds = !plays && EMBED_CALL(r2d_skeleton_audio.sounding, R2dSkeletonAudioCfg, .event = 0u);
    const unsigned long long times[6] = {
        previewed,
        skeleton_editor_event_deadline(),
        skeleton_editor_picture_deadline(),
        skeleton_editor_outline_deadline(),
        sounds ? 1ULL : 0ULL,
        EMBED_CALL(r2d_skeleton_toast.deadline, R2dSkeletonToastCfg, .shown_read = &s_toast)};
    unsigned long long soonest = played;
    for (unsigned int at = 0u; at < 6u; at += 1u)
    {
        const int sooner = (times[at] != 0ULL) && ((soonest == 0ULL) || (times[at] < soonest));
        soonest = sooner ? times[at] : soonest;
    }
    return soonest;
}

void r2d_skeleton_editor_moded(const R2dSkeletonEditorCfg *args)
{
    SkeletonEditor *const editor = &s_skeleton_editor;
    const int animate = args->mode == R2D_SKELETON_EDITOR_ANIMATE;
    editor->mode = animate ? R2D_SKELETON_EDITOR_ANIMATE : R2D_SKELETON_EDITOR_SETUP;
    editor->playing = animate ? editor->playing : 0;
    // animate mode makes no bone, and the tool before Create takes over
    editor->tool = (animate && (editor->tool == R2D_SKELETON_TOOL_CREATE)) ? editor->tool_last : editor->tool;
    if (animate && (editor->span.frames == 0u))
    {
        play_span_read((editor->head.spans != 0u) ? 0u : REDDO2D_NONE);
        editor->at = 0u;
        s_playback.part = 0.0f;
        skeleton_editor_sheet_read();
    }
    skeleton_editor_frame_read();
}

int r2d_skeleton_editor_animated(const R2dSkeletonEditorCfg *args)
{
    SkeletonEditor *const editor = &s_skeleton_editor;
    if ((args->at >= editor->rows) || (editor->tree[args->at].kind != REDDO2D_TREE_ANIMATION))
    {
        return 0;
    }
    unsigned int ordinal = 0u;
    for (unsigned int at = 0u; at < args->at; at += 1u)
    {
        // a row is an animation or not, and so it adds 1 or 0
        ordinal += (unsigned int)(editor->tree[at].kind == REDDO2D_TREE_ANIMATION);
    }
    play_span_read(ordinal);
    editor->loop_ends[0] = REDDO2D_NONE;
    editor->loop_ends[1] = REDDO2D_NONE;
    skeleton_editor_changes_cleared();
    skeleton_editor_sheet_read();
    editor->mode = R2D_SKELETON_EDITOR_ANIMATE;
    position_put(0u, 0u);
    return editor->span.frames != 0u;
}

// The play started the way `way` at the time `now_ms`, or ended where it plays that way. A play backward with no loop
// starts at the last frame where the frame 0 is on show
static void play_started(int way, unsigned long long now_ms)
{
    SkeletonEditor *const editor = &s_skeleton_editor;
    if (editor->playing == way)
    {
        editor->playing = 0;
        return;
    }
    const int again = (way < 0) && (editor->at == 0u) && !editor->loop;
    editor->at = again ? (editor->span.frames - 1u) : editor->at;
    editor->playing = way;
    s_playback.played = 0;
    // the physics of the play begins at rest
    s_playback.part = 0.0f;
    s_playback.frames = 0.0;
    s_playback.next_ms = now_ms + PLAYBACK_STEP_MS;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &s_playback.physics, .val = 0, .bytes = sizeof(Reddo2dPhysics));
    skeleton_editor_frame_read();
    skeleton_editor_event_sounded();
    skeleton_editor_event_passed(now_ms);
    editor->due_ms = now_ms + play_duration();
}

int r2d_skeleton_editor_played(const R2dSkeletonEditorCfg *args)
{
    SkeletonEditor *const editor = &s_skeleton_editor;
    if ((editor->mode != R2D_SKELETON_EDITOR_ANIMATE) || (editor->span.frames == 0u) ||
        (args->control >= R2D_SKELETON_EDITOR_CONTROLS))
    {
        return 0;
    }
    const unsigned int control = args->control;
    const int stops = (control != R2D_SKELETON_EDITOR_REVERSE) && (control != R2D_SKELETON_EDITOR_PLAY) &&
                      (control != R2D_SKELETON_EDITOR_LOOP);
    editor->playing = stops ? 0 : editor->playing;
    if ((control == R2D_SKELETON_EDITOR_PREVIOUS) || (control == R2D_SKELETON_EDITOR_NEXT))
    {
        play_stepped((control == R2D_SKELETON_EDITOR_NEXT) ? 1 : -1, 0);
        return 1;
    }
    if ((control == R2D_SKELETON_EDITOR_REVERSE) || (control == R2D_SKELETON_EDITOR_PLAY))
    {
        play_started((control == R2D_SKELETON_EDITOR_PLAY) ? 1 : -1, args->now_ms);
        return 1;
    }
    editor->loop = (control == R2D_SKELETON_EDITOR_LOOP) ? !editor->loop : editor->loop;
    editor->at = (control == R2D_SKELETON_EDITOR_FIRST) ? 0u : editor->at;
    editor->at = (control == R2D_SKELETON_EDITOR_LAST) ? (editor->span.frames - 1u) : editor->at;
    // Repeat alone leaves the place on show
    s_playback.part = stops ? 0.0f : s_playback.part;
    skeleton_editor_frame_read();
    return 1;
}

// The calls of the Graph of the skeleton editor, and the box of its plot. The box holds the
// frame at its left, the value at its foot, the frames across it and the values up it. Frame fits the box to the
// curves, Auto fits it at each read, and the wheel zooms it round a place. A right drag pans the box, and Alt with a
// right drag zooms each axis of it apart

// The zoom of one turn of the wheel, and the most turns that one call takes. Then the least room of the plot along
// an axis
#define PLOT_ZOOM 1.1f
#define PLOT_TURNS 64
#define PLOT_LEAST 0.001f
// the turns of the wheel that Alt with a right drag across the whole plot zooms by
#define PLOT_STRETCH 16.0f

static void skeleton_editor_graph_fitted(int selected)
{
    SkeletonEditor *const editor = &s_skeleton_editor;
    EMBED_CALL(r2d_skeleton_plot.fitted, R2dSkeletonPlotCfg, .rows = editor->graph, .rows_count = editor->graph_rows,
               .keys = editor->graph_keys, .selected = selected, .frames = editor->span.frames,
               .box_out = editor->plot);
}

void r2d_skeleton_graph_tabbed(const R2dSkeletonEditorCfg *args)
{
    s_skeleton_editor.tab =
        (args->at == R2D_SKELETON_EDITOR_GRAPH) ? R2D_SKELETON_EDITOR_GRAPH : R2D_SKELETON_EDITOR_DOPESHEET;
    // while Sync is on, the foot holds each view, and a change of the tab changes no rows
    if (!skeleton_editor_synced())
    {
        skeleton_editor_graph_read();
    }
}

void r2d_skeleton_graph_dotted(const R2dSkeletonEditorCfg *args)
{
    SkeletonEditor *const editor = &s_skeleton_editor;
    if (args->at >= editor->graph_rows)
    {
        return;
    }
    const R2dSkeletonGraphRow *const row = &editor->graph[args->at];
    // the dot of the overview reaches each row, the dot of a record its curves, and the dot of a curve itself
    const unsigned int last = (row->kind == REDDO2D_DOPESHEET_OVERVIEW) ? editor->graph_rows : (args->at + 1u);
    unsigned int end = last;
    while ((row->kind == REDDO2D_DOPESHEET_RECORD) && (end < editor->graph_rows) &&
           (editor->graph[end].kind == REDDO2D_DOPESHEET_TIMELINE))
    {
        end += 1u;
    }
    const int set = row->shown == 0u;
    for (unsigned int at = args->at; at < end; at += 1u)
    {
        if (editor->graph[at].kind == REDDO2D_DOPESHEET_TIMELINE)
        {
            skeleton_editor_graph_dot_put(&editor->graph[at], set);
        }
    }
    skeleton_editor_graph_dots_read();
    if (editor->graph_auto)
    {
        skeleton_editor_graph_fitted(0);
    }
    // while Sync is on, the rows of the Dopesheet follow the curves on show
    if (skeleton_editor_synced())
    {
        skeleton_editor_sheet_read();
    }
}

void r2d_skeleton_graph_framed(const R2dSkeletonEditorCfg *args)
{
    (void)args;
    skeleton_editor_graph_fitted(1);
}

void r2d_skeleton_graph_before(const R2dSkeletonEditorCfg *args)
{
    (void)args;
    SkeletonEditor *const editor = &s_skeleton_editor;
    // a quarter of the frames on show more stands before frame 0, and Auto goes off so that no fit takes it away
    editor->plot[0] -= editor->plot[2] * 0.25f;
    editor->graph_auto = 0;
}

void r2d_skeleton_graph_automatic(const R2dSkeletonEditorCfg *args)
{
    (void)args;
    SkeletonEditor *const editor = &s_skeleton_editor;
    editor->graph_auto = !editor->graph_auto;
    if (editor->graph_auto)
    {
        skeleton_editor_graph_fitted(0);
    }
}

void r2d_skeleton_graph_axis_turned(const R2dSkeletonEditorCfg *args)
{
    SkeletonEditor *const editor = &s_skeleton_editor;
    // the bit of the axis, 0 for no such axis
    const unsigned int axis = (args->at < 2u) ? (1u << args->at) : 0u;
    const unsigned int off = editor->graph_axes_off ^ axis;
    editor->graph_axes_off = (off == R2D_SKELETON_GRAPH_AXES) ? editor->graph_axes_off : off;
}

void r2d_skeleton_graph_snapping_turned(const R2dSkeletonEditorCfg *args)
{
    (void)args;
    s_skeleton_editor.graph_snap_off = !s_skeleton_editor.graph_snap_off;
}

void r2d_skeleton_graph_handle_moded(const R2dSkeletonEditorCfg *args)
{
    s_skeleton_editor.graph_shape = (args->at < 2u) ? args->at : s_skeleton_editor.graph_shape;
}

void r2d_skeleton_graph_zoomed(const R2dSkeletonEditorCfg *args)
{
    SkeletonEditor *const editor = &s_skeleton_editor;
    const int turns = (args->rows < -PLOT_TURNS) ? -PLOT_TURNS : ((args->rows > PLOT_TURNS) ? PLOT_TURNS : args->rows);
    const int count = (turns < 0) ? -turns : turns;
    float factor = 1.0f;
    for (int turn = 0; turn < count; turn += 1)
    {
        factor *= PLOT_ZOOM;
    }
    factor = (turns < 0) ? (1.0f / factor) : factor;
    const float places[2] = {args->x, args->y};
    for (unsigned int axis = 0u; axis < 2u; axis += 1u)
    {
        const float had = editor->plot[axis + 2u];
        const float asked = had * factor;
        const float room =
            (asked < PLOT_LEAST) ? PLOT_LEAST : ((asked > R2D_SKELETON_PLOT_MOST) ? R2D_SKELETON_PLOT_MOST : asked);
        const float share = (had > 0.0f) ? (room / had) : 1.0f;
        editor->plot[axis] = places[axis] - ((places[axis] - editor->plot[axis]) * share);
        editor->plot[axis + 2u] = room;
    }
}

void r2d_skeleton_graph_scrolled(const R2dSkeletonEditorCfg *args)
{
    SkeletonEditor *const editor = &s_skeleton_editor;
    const unsigned int last = (editor->graph_rows != 0u) ? (editor->graph_rows - 1u) : 0u;
    editor->graph_first = (args->at < last) ? args->at : last;
}

void r2d_skeleton_graph_held(const R2dSkeletonEditorCfg *args)
{
    SkeletonEditor *const editor = &s_skeleton_editor;
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = editor->plot_held, .src = editor->plot, .bytes = sizeof(editor->plot));
    editor->plot_pressed[0] = args->x;
    editor->plot_pressed[1] = args->y;
    editor->plot_hold = 1;
}

int r2d_skeleton_graph_panned(const R2dSkeletonEditorCfg *args)
{
    SkeletonEditor *const editor = &s_skeleton_editor;
    const float places[2] = {args->x, args->y};
    for (unsigned int axis = 0u; editor->plot_hold && (axis < 2u); axis += 1u)
    {
        editor->plot[axis] =
            editor->plot_held[axis] - ((places[axis] - editor->plot_pressed[axis]) * editor->plot_held[axis + 2u]);
    }
    return editor->plot_hold;
}

int r2d_skeleton_graph_stretched(const R2dSkeletonEditorCfg *args)
{
    SkeletonEditor *const editor = &s_skeleton_editor;
    const float places[2] = {args->x, args->y};
    for (unsigned int axis = 0u; editor->plot_hold && (axis < 2u); axis += 1u)
    {
        // a move across the whole plot is PLOT_STRETCH turns of the wheel, and a move to the right or up zooms in
        const float turns = (editor->plot_pressed[axis] - places[axis]) * PLOT_STRETCH;
        const float clamped = arith_min_f32(arith_max_f32(turns, -(float)PLOT_TURNS), (float)PLOT_TURNS);
        const float asked = editor->plot_held[axis + 2u] * arith_pow_f32(PLOT_ZOOM, clamped);
        const float room = arith_min_f32(arith_max_f32(asked, PLOT_LEAST), R2D_SKELETON_PLOT_MOST);
        const float pressed = editor->plot_held[axis] + (editor->plot_pressed[axis] * editor->plot_held[axis + 2u]);
        editor->plot[axis] = pressed - (editor->plot_pressed[axis] * room);
        editor->plot[axis + 2u] = room;
    }
    return editor->plot_hold;
}

static void skeleton_editor_plot_swept(float frame, float value)
{
    SkeletonEditor *const editor = &s_skeleton_editor;
    editor->plot_box[2] = frame;
    editor->plot_box[3] = value;
    // the values of the Graph go up, and `top` of the box is thus its least value
    const Reddo2dSelectBox box = skeleton_editor_box(editor->plot_box);
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = editor->selection, .src = editor->base,
               .bytes = (size_t)editor->bases * sizeof(unsigned int));
    // the sort keeps each line once
    editor->selections =
        EMBED_CALL(r2d_skeleton_plot.inside, R2dSkeletonPlotCfg, .rows = editor->graph,
                   .rows_count = editor->graph_rows, .keys = editor->graph_keys, .box = box,
                   .lines_out = editor->selection, .count = editor->bases, .room = R2D_SKELETON_EDITOR_SHEET_KEYS);
    skeleton_editor_selection_sorted();
}

void r2d_skeleton_graph_boxed(const R2dSkeletonEditorCfg *args)
{
    SkeletonEditor *const editor = &s_skeleton_editor;
    editor->selections = (args->adds != 0) ? editor->selections : 0u;
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = editor->base, .src = editor->selection,
               .bytes = (size_t)editor->selections * sizeof(unsigned int));
    editor->bases = editor->selections;
    editor->plot_boxing = 1;
    editor->plot_box[0] = args->x;
    editor->plot_box[1] = args->y;
    editor->plot_box[2] = args->x;
    editor->plot_box[3] = args->y;
    skeleton_editor_selection_sorted();
}

// The pose of animate mode and its keys, as Spine keys a pose. A drag of a bone in animate mode
// gives the bone a change that no key holds. The editor holds the local values of each bone with a change, and the
// bits of the values that changed. A change of the frame on show or of the mode loses the changes. An edit of the text
// from outside the editor loses them too.
//
// The first change begins a pose bake of the text (sheet.h). The pose bake reads the text and the art once, and each
// move then draws one frame with the changes. That frame and its bones show in place of those of the bake. The pose
// bake ends where the changes go, or where a key changes the text. While a skin is active, the pose bake draws each
// frame on show in that skin, with no change too.
//
// A key button keys its tool on the bone whose statement holds the cursor. K keys each change, and Auto Key keys each
// change of a drag as the drag makes it. Key shown keys each tool of a bone whose timeline has a key on show. A bone
// with Separate on takes a key of X, a key of Y, or each of them, for the values that changed. A put of
// keys takes the body of the active animation, and adds each key to the take at the frame on show. Then it writes the
// body once (skeleton_editor.c)

// The setup pose of `skeleton` in the skins on show, and then its animation `animation` at the frame `frame`, which can
// stand between two frames. REDDO2D_NONE gives the setup pose alone
static void pose_animated(const Reddo2dSkeleton *skeleton, Reddo2dPose *pose, unsigned int animation, double frame)
{
    // the place of the box of a skeleton is far inside the range of a float
    EMBED_CALL(reddo2d_pose.setup, Reddo2dPoseCfg, .skeleton_read = skeleton, .pose = pose,
               .skin = skeleton_editor_skin_of(skeleton), .pins_read = s_skins.places, .pins = s_skins.count,
               .x = (float)-skeleton->x, .y = (float)-skeleton->y,
               .every_bone = !skeleton_editor_setting_on(R2D_SKELETON_SETTING_VIEWPORT_SKIN));
    if (animation != REDDO2D_NONE)
    {
        EMBED_CALL(reddo2d_pose.animated, Reddo2dPoseCfg, .pose = pose, .animation = animation,
                   .time = frame / skeleton->fps, .stepped = (s_playback.checks >> R2D_SKELETON_PLAYBACK_STEPPED) & 1u);
    }
}

static void skeleton_editor_posed(const Reddo2dSkeleton *skeleton, Reddo2dPose *pose)
{
    const SkeletonEditor *const editor = &s_skeleton_editor;
    const unsigned int animation = ((editor->mode == R2D_SKELETON_EDITOR_ANIMATE) && (skeleton->fps > 0.0))
                                       ? skeleton_editor_animation_found(skeleton)
                                       : REDDO2D_NONE;
    // a frame of an animation is far inside the places of a double
    pose_animated(skeleton, pose, animation, (double)editor->at + (double)s_playback.part);
    if (animation != REDDO2D_NONE)
    {
        for (unsigned int at = 0u; at < skeleton->count.bones; at += 1u)
        {
            // a change of the tools has no part in what the bone inherits
            const unsigned int inherit = pose->bones[at].local.inherit;
            pose->bones[at].local = (editor->changed[at] != 0u) ? editor->changes[at] : pose->bones[at].local;
            pose->bones[at].local.inherit = inherit;
        }
        skeleton_editor_inherit_posed(pose);
        skeleton_editor_visible_posed(pose);
        skeleton_editor_deform_posed(pose);
        skeleton_editor_slot_posed(pose);
        skeleton_editor_drawn_posed(pose);
        skeleton_editor_sequence_posed(pose);
        skeleton_editor_constraint_posed(pose);
    }
    // a play between the frames steps its physics, as the bake steps it from frame to frame
    const int plays = (animation != REDDO2D_NONE) && skeleton_editor_playback_between();
    const double passed = s_playback.frames + (double)arith_abs_f32(s_playback.part);
    EMBED_CALL(reddo2d_pose.world, Reddo2dPoseCfg, .pose = pose, .physics = plays ? &s_playback.physics : NULL,
               .physics_mode = plays ? REDDO2D_PHYSICS_UPDATE : REDDO2D_PHYSICS_NONE,
               .time = plays ? (passed / skeleton->fps) : 0.0);
}

// the timeline of both of each tool
static const unsigned int s_pose_timelines[REDDO2D_TOOLS] = {REDDO2D_TIMELINE_ROTATE, REDDO2D_TIMELINE_TRANSLATE,
                                                             REDDO2D_TIMELINE_SCALE, REDDO2D_TIMELINE_SHEAR};

// The bits of the timelines that key the values `changed` of the bone `bone`. A tool with Separate on keys X alone, Y
// alone, or each of them, and another tool keys both as one
static unsigned int pose_timelines(unsigned int bone, unsigned int changed)
{
    return EMBED_CALL(r2d_skeleton_key_put.timelines, R2dSkeletonKeyPutCfg, .changed = changed,
                      .apart = skeleton_editor_separate_tools(bone));
}

static unsigned int skeleton_editor_tools(unsigned int changed)
{
    const unsigned int place = REDDO2D_EDIT_BIT(REDDO2D_BONE_X) | REDDO2D_EDIT_BIT(REDDO2D_BONE_Y);
    const unsigned int scale = REDDO2D_EDIT_BIT(REDDO2D_BONE_SCALE_X) | REDDO2D_EDIT_BIT(REDDO2D_BONE_SCALE_Y);
    const unsigned int shear = REDDO2D_EDIT_BIT(REDDO2D_BONE_SHEAR_X) | REDDO2D_EDIT_BIT(REDDO2D_BONE_SHEAR_Y);
    // each test gives 1 or 0, and so each tool adds its bit or nothing
    return ((unsigned int)((changed & REDDO2D_EDIT_BIT(REDDO2D_BONE_ROTATION)) != 0u) << REDDO2D_TOOL_ROTATE) |
           ((unsigned int)((changed & place) != 0u) << REDDO2D_TOOL_TRANSLATE) |
           ((unsigned int)((changed & scale) != 0u) << REDDO2D_TOOL_SCALE) |
           ((unsigned int)((changed & shear) != 0u) << REDDO2D_TOOL_SHEAR);
}

// the pose bake of the changes ended, its cells given back, and its frame no longer on show
static void pose_sheet_ended(void)
{
    SkeletonEditor *const editor = &s_skeleton_editor;
    EMBED_CALL(reddo2d_sheet.pose_ended, Reddo2dSheetCfg, .sheet = &editor->pose_sheet, .owner = g_skeleton_owner);
    editor->posed = 0;
    skeleton_editor_picture_ended();
}

static void skeleton_editor_changes_cleared(void)
{
    SkeletonEditor *const editor = &s_skeleton_editor;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = editor->changed, .val = 0u, .bytes = sizeof(editor->changed));
    editor->change_count = 0u;
    editor->change_serial += 1ULL;
    skeleton_editor_deform_cleared();
    skeleton_editor_visible_cleared();
    skeleton_editor_inherit_cleared();
    skeleton_editor_slot_cleared();
    skeleton_editor_drawn_cleared();
    skeleton_editor_event_cleared();
    skeleton_editor_constraint_cleared();
    skeleton_editor_sequence_cleared();
    pose_sheet_ended();
}

// The outlines of the pose `pose` of `skeleton` into `outlines`, which has room for REDDO2D_SLOTS records. Their
// vertices go into `places`, which has room for R2D_SKELETON_OUTLINE_VERTICES vertices. The scale is 1, as in the bake
// of the servers. The answer is the count of the outlines, 0 where their vertices pass that room
static unsigned int pose_outlined(const Reddo2dSkeleton *skeleton, const Reddo2dPose *pose,
                                  Reddo2dBakeOutline *outlines, float *places)
{
    const SkeletonEditor *const editor = &s_skeleton_editor;
    unsigned int count = 0u;
    const unsigned int room =
        EMBED_CALL(reddo2d_bake.outline_room, Reddo2dBakeCfg, .skeleton_read = skeleton, .count_out = &count);
    const int fits = room <= R2D_SKELETON_OUTLINE_VERTICES;
    if (fits)
    {
        // the images of the last bake give the size of a region that leaves out its own
        const unsigned int images = editor->head.images;
        Reddo2dBakeImage *const cell =
            (images != 0u)
                ? g_platform_guard->temporary_buf_alloc((size_t)images * sizeof(Reddo2dBakeImage), g_skeleton_owner)
                : NULL;
        const int held = (cell != NULL) && EMBED_CALL(r2d_sheets.images, CliServersSheetsCfg, .path = editor->path,
                                                      .images_out = cell, .count = images);
        EMBED_CALL(reddo2d_bake.outlined, Reddo2dBakeCfg, .skeleton_read = skeleton, .pose_read = pose, .scale = 1u,
                   .images_read = held ? cell : NULL, .images = held ? images : 0u, .outlines_out = outlines,
                   .places_out = places);
        if (cell != NULL)
        {
            g_platform_guard->buf_release(cell, g_skeleton_owner);
        }
    }
    return fits ? count : 0u;
}

// The bones and the outlines on show from the pose `pose` of `skeleton`. A frame whose outlines pass the room of the
// editor shows none
static void pose_bones_kept(const Reddo2dSkeleton *skeleton, const Reddo2dPose *pose)
{
    SkeletonEditor *const editor = &s_skeleton_editor;
    editor->outline_count = pose_outlined(skeleton, pose, editor->outlines, editor->outline_places);
    for (unsigned int at = 0u; at < skeleton->count.bones; at += 1u)
    {
        const Reddo2dPoseBone *const bone = &pose->bones[at];
        // a length of a bone is far inside the range of a float
        const float length = (float)skeleton->bones[at].value[REDDO2D_BONE_LENGTH];
        editor->bones[at] = (Reddo2dBakeBone){bone->world_x, bone->world_y, bone->world_x + (bone->a * length),
                                              bone->world_y + (bone->c * length)};
    }
}

// The bones on show from a pose of `skeleton` in a temporary cell, with the changes. The cell goes back. With no
// pose bake open, this is the road of the bones while no change holds the pose bake
static void pose_bones_put(const Reddo2dSkeleton *skeleton, void *context)
{
    (void)context;
    Reddo2dPose *const pose = skeleton_editor_pose_made(skeleton);
    if (pose == NULL)
    {
        return;
    }
    skeleton_editor_hidden_posed(pose);
    pose_bones_kept(skeleton, pose);
    g_platform_guard->buf_release(pose, g_skeleton_owner);
}

// The pose bake of the text of the view begun, at the whole scale 1 of the bake of the servers. The art reads from the
// folder of the file. A text past the bound of the servers begins nothing, and a refusal leaves the pose bake closed
static void skeleton_editor_pose_begun(const EachTextLengthCfg *args)
{
    SkeletonEditor *const editor = &s_skeleton_editor;
    char folder[PATH_MAX_LEN];
    skeleton_editor_folder(folder);
    unsigned int line = 0u;
    unsigned int step = 0u;
    if (args->length < R2D_SHEETS_TEXT)
    {
        // the length is under R2D_SHEETS_TEXT, as checked, and fits an unsigned int
        (void)EMBED_CALL(reddo2d_sheet.pose_begun, Reddo2dSheetCfg, .text = args->text,
                         .length = (unsigned int)args->length, .folder = folder, .sheet = &editor->pose_sheet,
                         .owner = g_skeleton_owner, .line_out = &line, .step_out = &step);
    }
}

// The frame of the pose bake drawn from a pose of its skeleton with the changes, and the bones on show from that pose.
// The pose takes a temporary cell, which goes back. The frame of the pose bake then stands in place of the frame of the
// store. 1 where the frame draws
static int pose_sheet_drawn(void)
{
    SkeletonEditor *const editor = &s_skeleton_editor;
    const Reddo2dSkeleton *const skeleton = &editor->pose_sheet.skeleton;
    Reddo2dPose *const pose = skeleton_editor_pose_made(skeleton);
    if (pose == NULL)
    {
        return 0;
    }
    skeleton_editor_picture_found(skeleton, pose);
    // the mesh of Edit Mesh shows also in a hidden `slot`
    skeleton_editor_hidden_posed(pose);
    skeleton_editor_mesh_posed(skeleton, pose);
    pose_bones_kept(skeleton, pose);
    // the outlines on show stay those of the attachments with no preview
    skeleton_editor_picture_posed(skeleton, pose);
    unsigned int line = 0u;
    const unsigned int answer = EMBED_CALL(reddo2d_sheet.posed, Reddo2dSheetCfg, .sheet = &editor->pose_sheet,
                                           .pose_read = pose, .line_out = &line);
    g_platform_guard->buf_release(pose, g_skeleton_owner);
    skeleton_editor_picture_drawn();
    const Reddo2dPoseBake *const pose_bake = &editor->pose_sheet.pose_bake;
    // a frame is inside a page, and each of its sides is far inside an int
    editor->posed_frame =
        (R2dSheetFrame){.page = SKELETON_EDITOR_POSED_PAGE,
                        .x = pose_bake->box[0],
                        .y = pose_bake->box[1],
                        .width = pose_bake->box[2],
                        .height = pose_bake->box[3],
                        .offset_x = (embed_i32)pose_bake->box[0],
                        .offset_y = (embed_i32)(pose_bake->frame.height - pose_bake->box[1] - pose_bake->box[3])};
    return answer == REDDO2D_READ;
}

// The bones on show posed from the changes or in the active skin. The pose bake begins where it is not open, and its
// frame shows. Else, or where the pose bake does not begin, the bones come from a read of the text of the view
static void pose_bones_posed(void)
{
    SkeletonEditor *const editor = &s_skeleton_editor;
    editor->pose_serial += 1ULL;
    if (editor->pose_sheet.pose_bake.cell == NULL)
    {
        (void)EMBED_CALL(document_key.text_each, DocumentKeyCfg, .key = editor->key, .each = skeleton_editor_mesh_text,
                         .context = NULL);
        editor->posed_puts = editor->head.puts;
    }
    editor->posed = (editor->pose_sheet.pose_bake.cell != NULL) && pose_sheet_drawn();
    if (!editor->posed)
    {
        skeleton_editor_text_used(editor->key, pose_bones_put, NULL, NULL);
    }
}

// The `Ghosting` view of Spine. A ghost is a pose of the active animation at another time, drawn under the skeleton or
// over it. The keys of the text make a ghost, and a change that no key holds has no part in it.
//
// Frames gives a ghost at each step of frames round the frame on show, and Keys gives one at each frame with a key.
// With Anchor on, the steps of Frames count from the frame 0. With Loop on, and Repeat on, the ghosts go past the ends
// of the animation. A ghost stands off by the offsets for each frame between it and the frame on show.
//
// A ghost at a frame of the bake takes the image of that frame. Another pose goes through the pose bake of the text. A
// time between two frames needs it, and so does Stepped. An active skin, a pinned skin, a hidden `slot` and a ghost of
// some bones alone need it too.
//
// The images of the ghosts are one layer, the farthest ghost first. The layer changes only where what it shows does.
// Motion Vectors and Xray are lines, and the view draws them at the pixels of the window

// the ghosts at most: each frame on both sides of Frames and of Keys, and that of Current
#define GHOSTS_MOST 1024u
_Static_assert(GHOSTS_MOST > (4u * (unsigned int)R2D_SKELETON_GHOST_FRAMES_MOST),
               "skeleton_editor.c: the ghosts have room for each frame of each section");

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
    size_t layer_room;
    R2dSkeletonGhostLine *lines;
    unsigned int line_room;
    unsigned int line_count;
    unsigned int hulls[REDDO2D_ATTACHMENTS];
} SkeletonGhosts;

static SkeletonGhosts s_ghosts = {
    .settings = {.colors = {0xff200fa0u, 0x0f20ffa0u, 0xffffffc0u, 0xffffffc0u, 0xff200fa0u, 0x0f20ffffu},
                 .looks = {R2D_SKELETON_GHOST_IMAGES, R2D_SKELETON_GHOST_NONE, R2D_SKELETON_GHOST_IMAGES,
                           R2D_SKELETON_GHOST_NONE},
                 .sliders = {6.0f, 6.0f, 3.0f, 6.0f, 6.0f, 1.0f, 3.0f, 3.0f, 0.0f, 0.0f, 0.0f},
                 .options = (1u << R2D_SKELETON_GHOST_ANCHOR) | (1u << R2D_SKELETON_GHOST_LOOP)}};
static R2dSkeletonGhost s_ghost_list[GHOSTS_MOST];

// 1 where the check `check` of the section `section` is on
static int ghosts_checked(unsigned int section, unsigned int check)
{
    return EMBED_CALL(r2d_skeleton_ghost.checked, R2dSkeletonGhostCfg, .settings = &s_ghosts.settings,
                      .section = section, .check = check);
}

// 1 where a check is on and an animation shows
static int ghosts_wanted(void)
{
    const SkeletonEditor *const editor = &s_skeleton_editor;
    const unsigned int any = s_ghosts.settings.checks[R2D_SKELETON_GHOST_FRAMES] |
                             s_ghosts.settings.checks[R2D_SKELETON_GHOST_KEYS] |
                             s_ghosts.settings.checks[R2D_SKELETON_GHOST_MOTION];
    return (any != 0u) && (editor->mode == R2D_SKELETON_EDITOR_ANIMATE) && (editor->span.frames != 0u);
}

// 1 where the ghosts show some bones alone
static int ghosts_boned(void)
{
    unsigned long long any = 0ULL;
    for (unsigned int word = 0u; word < R2D_SKELETON_PICK_WORDS; word += 1u)
    {
        any |= s_ghosts.bones[word];
    }
    return s_ghosts.chosen && (any != 0ULL);
}

static int skeleton_editor_ghosts_posing(void)
{
    return s_ghosts.sheeted && ghosts_wanted();
}

// the bones of the selection now taken for the ghosts
static void ghosts_bones_taken(void)
{
    const SkeletonEditor *const editor = &s_skeleton_editor;
    unsigned long long bones[R2D_SKELETON_PICK_WORDS] = {0ULL};
    const unsigned long long line = skeleton_editor_cursor_line();
    for (unsigned int at = 0u; at < editor->head.bones; at += 1u)
    {
        const int own = skeleton_editor_bone_picked(at) || ((unsigned long long)editor->head.bone_lines[at] == line);
        bones[at / 64u] |= (unsigned long long)own << (at % 64u);
    }
    const int same =
        EMBED_CALL(memor.cmp, MemoriaCfg, .src = bones, .other = s_ghosts.bones, .bytes = sizeof(bones)) == 0;
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = s_ghosts.bones, .src = bones, .bytes = sizeof(bones));
    s_ghosts.serial += same ? 0ULL : 1ULL;
}

static void skeleton_editor_ghosts_cleared(void)
{
    EMBED_CALL(memor.set, MemoriaCfg, .dst = s_ghosts.bones, .val = 0, .bytes = sizeof(s_ghosts.bones));
    s_ghosts.locked = 0;
    s_ghosts.serial += 1ULL;
}

static void skeleton_editor_ghosts_read(const Reddo2dSkeleton *skeleton)
{
    EMBED_CALL(r2d_skeleton_ghost.hulls, R2dSkeletonGhostCfg, .skeleton = skeleton, .hulls_out = s_ghosts.hulls);
}

// 1 where the frame `frame` needs the pose bake, as the bake of the servers does not have its pose
static int ghosts_poses(float frame)
{
    const SkeletonEditor *const editor = &s_skeleton_editor;
    const int stepped = ((s_playback.checks >> R2D_SKELETON_PLAYBACK_STEPPED) & 1u) != 0u;
    const int skins = editor->bones_skinned && !skeleton_editor_setting_on(R2D_SKELETON_SETTING_VIEWPORT_SKIN);
    return stepped || skins || skeleton_editor_skinned() || (s_skins.count != 0u) || skeleton_editor_slots_hidden() ||
           ghosts_boned() || (frame != arith_floor_f32(frame)) || (frame >= (float)editor->span.frames);
}

// The pose bake open for the ghosts, begun where it is not. 1 where it is open
static int ghosts_sheet_begun(void)
{
    SkeletonEditor *const editor = &s_skeleton_editor;
    if (editor->pose_sheet.pose_bake.cell == NULL)
    {
        (void)EMBED_CALL(document_key.text_each, DocumentKeyCfg, .key = editor->key, .each = skeleton_editor_mesh_text,
                         .context = NULL);
        editor->posed_puts = editor->head.puts;
    }
    s_ghosts.sheeted = 1;
    return editor->pose_sheet.pose_bake.cell != NULL;
}

// The pose at the frame `frame` in the pose bake, with no slots but those of the bones of the ghosts. The frame draws
// where `drawn` is 1, and the outlines go into `shape` where it is not NULL. 1 where the pose bake is open
static int ghosts_posed(float frame, int drawn, GhostShape *shape)
{
    const Reddo2dSkeleton *const skeleton = &s_skeleton_editor.pose_sheet.skeleton;
    Reddo2dPose *const pose =
        ghosts_sheet_begun() ? g_platform_guard->temporary_buf_alloc(sizeof(Reddo2dPose), g_skeleton_owner) : NULL;
    if (pose == NULL)
    {
        return 0;
    }
    pose_animated(skeleton, pose, (skeleton->fps > 0.0) ? skeleton_editor_animation_found(skeleton) : REDDO2D_NONE,
                  (double)frame);
    skeleton_editor_hidden_posed(pose);
    const int boned = ghosts_boned();
    for (unsigned int slot = 0u; boned && (slot < skeleton->count.slots); slot += 1u)
    {
        const unsigned int bone = skeleton->slots[slot].bone % REDDO2D_BONES;
        const int own = ((s_ghosts.bones[bone / 64u] >> (bone % 64u)) & 1ULL) != 0ULL;
        pose->slots[slot].attachment = own ? pose->slots[slot].attachment : REDDO2D_NONE;
    }
    EMBED_CALL(reddo2d_pose.world, Reddo2dPoseCfg, .pose = pose, .physics = NULL, .physics_mode = REDDO2D_PHYSICS_NONE);
    if (shape != NULL)
    {
        shape->count = pose_outlined(skeleton, pose, shape->outlines, shape->places);
    }
    unsigned int line = 0u;
    const int answer =
        !drawn || (EMBED_CALL(reddo2d_sheet.posed, Reddo2dSheetCfg, .sheet = &s_skeleton_editor.pose_sheet,
                              .pose_read = pose, .line_out = &line) == REDDO2D_READ);
    g_platform_guard->buf_release(pose, g_skeleton_owner);
    return answer;
}

// the outlines of the frame `frame` of the bake into `shape`. 1 where the bake has them
static int ghosts_outlined(float frame, GhostShape *shape)
{
    const SkeletonEditor *const editor = &s_skeleton_editor;
    // the frame is a whole number inside the animation
    const int held =
        EMBED_CALL(r2d_sheets.outlines, CliServersSheetsCfg, .path = editor->path, .puts = editor->head.puts,
                   .at = editor->span.first + (unsigned int)frame, .outlines_out = shape->outlines,
                   .places_out = shape->places, .count = REDDO2D_SLOTS, .room = R2D_SKELETON_OUTLINE_VERTICES);
    shape->count = held ? editor->head.outlines : 0u;
    return held;
}

// the outlines at the frame `frame` into `shape`, from the bake or from a pose. 1 where they are there
static int ghosts_shaped(float frame, GhostShape *shape)
{
    return ghosts_poses(frame) ? ghosts_posed(frame, 0, shape) : ghosts_outlined(frame, shape);
}

// the outlines of `shape`, as the logic of the ghosts reads them
static R2dSkeletonGhostShape ghosts_shape_read(const GhostShape *shape)
{
    return (R2dSkeletonGhostShape){.outlines = shape->outlines, .count = shape->count, .places = shape->places};
}

// the lines of Motion Vectors on the sides whose checks are on. `shapes` has room for two shapes
static void ghosts_motion_listed(GhostShape *shapes, int loops)
{
    const float at = skeleton_editor_frames();
    if ((s_ghosts.settings.checks[R2D_SKELETON_GHOST_MOTION] == 0u) || !ghosts_shaped(at, &shapes[0]))
    {
        return;
    }
    for (unsigned int side = R2D_SKELETON_GHOST_BEFORE; side <= R2D_SKELETON_GHOST_AFTER; side += 1u)
    {
        const float frame =
            EMBED_CALL(r2d_skeleton_ghost.side, R2dSkeletonGhostCfg, .settings = &s_ghosts.settings, .check = side,
                       .at = at, .frames = s_skeleton_editor.span.frames, .loops = loops);
        if (ghosts_checked(R2D_SKELETON_GHOST_MOTION, side) && ghosts_shaped(frame, &shapes[1]))
        {
            s_ghosts.line_count = EMBED_CALL(
                r2d_skeleton_ghost.vectors, R2dSkeletonGhostCfg, .settings = &s_ghosts.settings, .check = side,
                .shape = ghosts_shape_read(&shapes[0]), .other = ghosts_shape_read(&shapes[1]),
                .lines_out = s_ghosts.lines, .count = s_ghosts.line_count, .room = s_ghosts.line_room);
        }
    }
}

// The frame of the ghost `ghost` in the bake. A ghost of the pose bake can cover the whole frame
static void ghosts_framed(R2dSkeletonGhost *ghost)
{
    const SkeletonEditor *const editor = &s_skeleton_editor;
    ghost->posed = ghosts_poses(ghost->frame);
    // the frame of a ghost with no pose of its own is a whole number inside the animation
    if (ghost->posed ||
        !EMBED_CALL(r2d_sheets.frame, CliServersSheetsCfg, .path = editor->path, .puts = editor->head.puts,
                    .at = editor->span.first + (unsigned int)ghost->frame, .frame_out = &ghost->sheet))
    {
        const unsigned int size = ghost->posed ? 1u : 0u;
        ghost->sheet = (R2dSheetFrame){.width = size * editor->head.width, .height = size * editor->head.height};
    }
}

// The images of the `count` ghosts laid out: the box of the ghosts that show pixels goes to the layer, which is then
// clear. The answer is the most pixels of one ghost, 0 where no ghost shows pixels or the pool gives no cell
static size_t ghosts_layer_laid(unsigned int count)
{
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        ghosts_framed(&s_ghost_list[at]);
    }
    R2dSkeletonGhostLayer layer;
    const size_t most =
        EMBED_CALL(r2d_skeleton_ghost.laid, R2dSkeletonGhostCfg, .settings = &s_ghosts.settings, .ghosts = s_ghost_list,
                   .count = count, .height = s_skeleton_editor.head.height, .layer_out = &layer);
    const size_t room = (size_t)layer.width * layer.height;
    layer.pixels = s_ghosts.layer.pixels;
    if (room > s_ghosts.layer_room)
    {
        Color *const cell = g_platform_guard->persistent_buf_alloc(room * sizeof(Color), g_skeleton_owner);
        if (cell == NULL)
        {
            return 0u;
        }
        if (layer.pixels != NULL)
        {
            g_platform_guard->buf_release(layer.pixels, g_skeleton_owner);
        }
        layer.pixels = cell;
        s_ghosts.layer_room = room;
    }
    if (room != 0u)
    {
        EMBED_CALL(memor.set, MemoriaCfg, .dst = layer.pixels, .val = 0, .bytes = room * sizeof(Color));
    }
    s_ghosts.layer = layer;
    return most;
}

// The pixels of the ghost `ghost` into `out`. `plane` has room for a frame of the bake, whose rows go there. The pose
// bake keeps the pixels of a pose. 1 where the pixels are there
static int ghosts_pixels(const R2dSkeletonGhost *ghost, Color *plane, GhostShape *shape, R2dSkeletonGhostPixels *out)
{
    const SkeletonEditor *const editor = &s_skeleton_editor;
    if (ghost->posed)
    {
        if (!ghosts_posed(ghost->frame, 1, shape))
        {
            return 0;
        }
        const Reddo2dPoseBake *const bake = &editor->pose_sheet.pose_bake;
        // the pixels of a frame are inside its raster, whose sides are a few thousand
        *out = (R2dSkeletonGhostPixels){.pixels = bake->frame.pixels + ((size_t)bake->box[1] * bake->frame.width) +
                                                  bake->box[0],
                                        .pitch = bake->frame.width,
                                        .x = (int)bake->box[0],
                                        .y = (int)bake->box[1],
                                        .width = bake->box[2],
                                        .height = bake->box[3]};
        return 1;
    }
    const R2dSheetFrame *const frame = &ghost->sheet;
    int held = (shape == NULL) || ghosts_outlined(ghost->frame, shape);
    for (unsigned int row = 0u; held && (row < frame->height); row += 1u)
    {
        held = EMBED_CALL(r2d_sheets.row, CliServersSheetsCfg, .path = editor->path, .puts = editor->head.puts,
                          .page = frame->page, .x = frame->x, .y = frame->y + row, .width = frame->width,
                          .row_out = plane + ((size_t)row * frame->width));
    }
    // the offsets and the sides of a frame are a few thousand pixels, far inside an int
    *out = (R2dSkeletonGhostPixels){.pixels = plane,
                                    .pitch = frame->width,
                                    .x = frame->offset_x,
                                    .y = (int)editor->head.height - frame->offset_y - (int)frame->height,
                                    .width = frame->width,
                                    .height = frame->height};
    return held;
}

// room for the lines of `shapes` shapes. 1, or 0 where the pool gives no larger cell
static int ghosts_lines_taken(unsigned int shapes)
{
    const unsigned int count = shapes * s_skeleton_editor.head.outline_room;
    if (count <= s_ghosts.line_room)
    {
        return 1;
    }
    R2dSkeletonGhostLine *const cell =
        g_platform_guard->persistent_buf_alloc((size_t)count * sizeof(R2dSkeletonGhostLine), g_skeleton_owner);
    if (cell == NULL)
    {
        return 0;
    }
    if (s_ghosts.lines != NULL)
    {
        g_platform_guard->buf_release(s_ghosts.lines, g_skeleton_owner);
    }
    s_ghosts.lines = cell;
    s_ghosts.line_room = count;
    return 1;
}

// The `count` ghosts of the list drawn, each one once: its images onto the layer, and its Xray as lines. `shape` has
// room for the outlines of a pose
static void ghosts_drawn(unsigned int count, GhostShape *shape)
{
    const size_t most = ghosts_layer_laid(count);
    const unsigned int width = s_skeleton_editor.head.width;
    // the plane of a ghost comes first, then the two rows of its edge
    const size_t cells = most + (2u * (size_t)width);
    Color *const plane = g_platform_guard->temporary_buf_alloc(cells * sizeof(Color), g_skeleton_owner);
    if (plane == NULL)
    {
        s_ghosts.layer.width = 0u;
        s_ghosts.layer.height = 0u;
        return;
    }
    Color *const rows = plane + most;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = rows, .val = 0, .bytes = 2u * (size_t)width * sizeof(Color));
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        const R2dSkeletonGhost *const ghost = &s_ghost_list[at];
        const int rayed = ghost->outline == R2D_SKELETON_GHOST_XRAY;
        const int layered = (most != 0u) && ((ghost->images != R2D_SKELETON_GHOST_NONE) ||
                                             (ghost->outline == R2D_SKELETON_GHOST_SILHOUETTE));
        R2dSkeletonGhostPixels pixels = {0};
        const int held = layered ? ghosts_pixels(ghost, plane, rayed ? shape : NULL, &pixels)
                                 : (rayed && ghosts_shaped(ghost->frame, shape));
        if (held && layered)
        {
            EMBED_CALL(r2d_skeleton_ghost.put, R2dSkeletonGhostCfg, .settings = &s_ghosts.settings, .ghost = ghost,
                       .pixels = &pixels, .layer = &s_ghosts.layer, .rows = rows, .room = width);
        }
        if (held && rayed)
        {
            s_ghosts.line_count =
                EMBED_CALL(r2d_skeleton_ghost.rayed, R2dSkeletonGhostCfg, .settings = &s_ghosts.settings,
                           .ghost = ghost, .shape = ghosts_shape_read(shape), .hulls = s_ghosts.hulls,
                           .lines_out = s_ghosts.lines, .count = s_ghosts.line_count, .room = s_ghosts.line_room);
        }
    }
    g_platform_guard->buf_release(plane, g_skeleton_owner);
}

// the ghosts of the frame on show made: the list, then the layer and the lines
static void ghosts_made(void)
{
    const SkeletonEditor *const editor = &s_skeleton_editor;
    const int loops = (editor->loop != 0) && (((s_ghosts.settings.options >> R2D_SKELETON_GHOST_LOOP) & 1u) != 0u);
    // the overview of the Dopesheet has each key in the order of its frames
    const int listed = (editor->sheet_rows != 0u) && (editor->sheet[0].kind == REDDO2D_DOPESHEET_OVERVIEW);
    static R2dSkeletonGhost spare[GHOSTS_MOST];
    const unsigned int count = EMBED_CALL(
        r2d_skeleton_ghost.listed, R2dSkeletonGhostCfg, .settings = &s_ghosts.settings, .at = skeleton_editor_frames(),
        .frames = editor->span.frames, .loops = loops, .keys = listed ? &editor->keys[editor->sheet[0].first] : NULL,
        .key_count = listed ? editor->sheet[0].keys : 0u, .ghosts_out = s_ghost_list, .spare = spare,
        .room = GHOSTS_MOST);
    GhostShape *const shapes = g_platform_guard->temporary_buf_alloc(2u * sizeof(GhostShape), g_skeleton_owner);
    if (shapes == NULL)
    {
        return;
    }
    if (ghosts_lines_taken(count + 2u))
    {
        if (count != 0u)
        {
            ghosts_drawn(count, shapes);
        }
        ghosts_motion_listed(shapes, loops);
    }
    g_platform_guard->buf_release(shapes, g_skeleton_owner);
}

static void skeleton_editor_ghosts_followed(void)
{
    SkeletonEditor *const editor = &s_skeleton_editor;
    if (s_ghosts.chosen && !s_ghosts.locked && ghosts_wanted())
    {
        ghosts_bones_taken();
    }
    GhostKey key;
    // the compare reads each byte, and so the bytes between the parts are clear too
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &key, .val = 0, .bytes = sizeof(key));
    key.wanted = ghosts_wanted() ? 1u : 0u;
    if (key.wanted != 0u)
    {
        key.puts = editor->head.puts;
        key.serial = s_ghosts.serial;
        key.skins = s_skins.serial;
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = &key.hidden, .src = &s_hidden, .bytes = sizeof(s_hidden));
        key.at = skeleton_editor_place();
        key.first = editor->span.first;
        key.frames = editor->span.frames;
        // each of these is 1 or 0
        key.loop = (unsigned int)(editor->loop != 0);
        key.stepped = (s_playback.checks >> R2D_SKELETON_PLAYBACK_STEPPED) & 1u;
        key.skinned = (unsigned int)skeleton_editor_setting_on(R2D_SKELETON_SETTING_VIEWPORT_SKIN);
        key.imaged = (unsigned int)skeleton_editor_option_on(R2D_SKELETON_OPTION_IMAGES, R2D_SKELETON_OPTION_SHOW);
    }
    if (EMBED_CALL(memor.cmp, MemoriaCfg, .src = &key, .other = &s_ghosts.key, .bytes = sizeof(key)) == 0)
    {
        return;
    }
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = &s_ghosts.key, .src = &key, .bytes = sizeof(key));
    s_ghosts.layer.width = 0u;
    s_ghosts.layer.height = 0u;
    s_ghosts.line_count = 0u;
    s_ghosts.sheeted = 0;
    if (key.wanted != 0u)
    {
        ghosts_made();
    }
    // the ghosts drew in the pose bake, and the frame on show draws there again
    if (s_ghosts.sheeted && editor->posed)
    {
        editor->posed = pose_sheet_drawn();
    }
}

static int skeleton_editor_ghosts_row(const WindowImageRowCfg *args)
{
    const int inside = (args->y < s_ghosts.layer.height) && (args->x <= s_ghosts.layer.width) &&
                       (args->width <= (s_ghosts.layer.width - args->x));
    if (inside)
    {
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = args->out,
                   .src = s_ghosts.layer.pixels + ((size_t)args->y * s_ghosts.layer.width) + args->x,
                   .bytes = (size_t)args->width * sizeof(Color));
    }
    return inside;
}

static R2dSkeletonGhostsShown skeleton_editor_ghosts_shown(void)
{
    R2dSkeletonGhostsShown shown = {.folded = s_ghosts.folded,
                                    .slider = s_ghosts.slider,
                                    .options = s_ghosts.settings.options,
                                    .buttons = (s_ghosts.chosen ? (1u << R2D_SKELETON_GHOST_BONES) : 0u) |
                                               (s_ghosts.locked ? (1u << R2D_SKELETON_GHOST_LOCK) : 0u),
                                    .layer = {.page = SKELETON_EDITOR_GHOST_PAGE,
                                              .width = s_ghosts.layer.width,
                                              .height = s_ghosts.layer.height,
                                              .offset_x = s_ghosts.layer.x,
                                              .offset_y = s_ghosts.layer.y},
                                    .lines = s_ghosts.lines,
                                    .line_count = s_ghosts.line_count};
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = shown.checks, .src = s_ghosts.settings.checks,
               .bytes = sizeof(shown.checks));
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = shown.colors, .src = s_ghosts.settings.colors,
               .bytes = sizeof(shown.colors));
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = shown.looks, .src = s_ghosts.settings.looks, .bytes = sizeof(shown.looks));
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = shown.sliders, .src = s_ghosts.settings.sliders,
               .bytes = sizeof(shown.sliders));
    return shown;
}

static void skeleton_editor_ghosts_released(void)
{
    s_ghosts.slider = 0u;
}

static unsigned int skeleton_editor_ghosts_color(unsigned int at)
{
    return (at < R2D_SKELETON_GHOST_COLORS) ? s_ghosts.settings.colors[at] : 0u;
}

static void skeleton_editor_ghosts_colored(unsigned int at, unsigned int color)
{
    if (at < R2D_SKELETON_GHOST_COLORS)
    {
        s_ghosts.settings.colors[at] = color;
        s_ghosts.serial += 1ULL;
    }
}

void r2d_skeleton_ghosts_checked(const R2dSkeletonEditorCfg *args)
{
    // Current is a check of Frames alone
    const unsigned int checks =
        (args->to == R2D_SKELETON_GHOST_FRAMES) ? R2D_SKELETON_GHOST_CHECKS : R2D_SKELETON_GHOST_CURRENT;
    if ((args->to < R2D_SKELETON_GHOST_SECTIONS) && (args->at < checks))
    {
        s_ghosts.settings.checks[args->to] ^= 1u << args->at;
        s_ghosts.serial += 1ULL;
    }
}

void r2d_skeleton_ghosts_folded(const R2dSkeletonEditorCfg *args)
{
    s_ghosts.folded ^= (args->to < R2D_SKELETON_GHOST_SECTIONS) ? (1u << args->to) : 0u;
}

void r2d_skeleton_ghosts_looked(const R2dSkeletonEditorCfg *args)
{
    if ((args->at < R2D_SKELETON_GHOST_LOOKS) && (args->to < R2D_SKELETON_GHOST_WAYS))
    {
        s_ghosts.settings.looks[args->at] = args->to;
        s_ghosts.serial += 1ULL;
    }
}

// the number `number` put into the slider `at`, inside the ends of the slider
static void ghosts_number_put(unsigned int at, float number)
{
    const float kept = EMBED_CALL(r2d_skeleton_ghost.ended, R2dSkeletonGhostCfg, .slider = at, .number = number);
    s_ghosts.serial += (kept != s_ghosts.settings.sliders[at]) ? 1ULL : 0ULL;
    s_ghosts.settings.sliders[at] = kept;
}

void r2d_skeleton_ghosts_slid(const R2dSkeletonEditorCfg *args)
{
    if (args->at >= R2D_SKELETON_GHOST_SLIDERS)
    {
        return;
    }
    s_ghosts.slider = args->at + 1u;
    ghosts_number_put(
        args->at, EMBED_CALL(r2d_skeleton_ghost.slid, R2dSkeletonGhostCfg, .slider = args->at, .number = args->place));
}

void r2d_skeleton_ghosts_optioned(const R2dSkeletonEditorCfg *args)
{
    if (args->at < R2D_SKELETON_GHOST_OPTIONS)
    {
        s_ghosts.settings.options ^= 1u << args->at;
        s_ghosts.serial += 1ULL;
    }
}

void r2d_skeleton_ghosts_buttoned(const R2dSkeletonEditorCfg *args)
{
    const int bones = args->at == R2D_SKELETON_GHOST_BONES;
    s_ghosts.chosen = bones ? !s_ghosts.chosen : s_ghosts.chosen;
    s_ghosts.locked = (args->at == R2D_SKELETON_GHOST_LOCK) ? !s_ghosts.locked : s_ghosts.locked;
    s_ghosts.serial += bones ? 1ULL : 0ULL;
    // the first button takes the selection too, and thus Lock has the bones of that press
    if ((bones && s_ghosts.chosen) || (args->at == R2D_SKELETON_GHOST_REFRESH))
    {
        ghosts_bones_taken();
    }
}

// The Metrics view of Spine: the numbers of the pose on show (metrics.h). They count while the pane is open, and only
// where the pose, the text or the selected attachments changed. The outlines on show give the vertices. The skeleton
// comes from the open pose bake, or else from a read of the text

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
static SkeletonMetrics s_metrics;

// the numbers of the pose on show of `skeleton`
static void metrics_counted(const Reddo2dSkeleton *skeleton, void *context)
{
    (void)context;
    const SkeletonEditor *const editor = &s_skeleton_editor;
    Reddo2dPose *const pose = skeleton_editor_pose_made(skeleton);
    if (pose == NULL)
    {
        return;
    }
    skeleton_editor_hidden_posed(pose);
    const int animated = (editor->mode == R2D_SKELETON_EDITOR_ANIMATE) && (editor->span.frames != 0u);
    (void)EMBED_CALL(reddo2d_metrics.counted, Reddo2dMetricsCfg, .skeleton_read = skeleton, .pose_read = pose,
                     .outlines_read = editor->outlines, .outlines = editor->outline_count,
                     .places_read = editor->outline_places,
                     .animation = animated ? skeleton_editor_animation_found(skeleton) : REDDO2D_NONE,
                     .slots_read = s_metrics.key.slots, .owner = g_skeleton_owner, .counts_out = s_metrics.shown.counts,
                     .picked_out = s_metrics.shown.picked);
    g_platform_guard->buf_release(pose, g_skeleton_owner);
}

static void skeleton_editor_metrics_followed(void)
{
    const SkeletonEditor *const editor = &s_skeleton_editor;
    if (!s_panes.pane[R2D_SKELETON_PANE_METRICS].open)
    {
        return;
    }
    MetricsKey key = {.puts = editor->head.puts, .poses = editor->pose_serial, .mode = editor->mode};
    unsigned long long any = 0ULL;
    for (unsigned int word = 0u; skeleton_editor_picks_held() && (word < R2D_SKELETON_SLOT_WORDS); word += 1u)
    {
        key.slots[word] = editor->slot_picks[word];
        any |= key.slots[word];
    }
    if (EMBED_CALL(memor.cmp, MemoriaCfg, .src = &key, .other = &s_metrics.key, .bytes = sizeof(key)) == 0)
    {
        return;
    }
    s_metrics.key = key;
    s_metrics.shown = (R2dSkeletonMetricsShown){.picks = any != 0ULL};
    if (editor->pose_sheet.pose_bake.cell != NULL)
    {
        metrics_counted(&editor->pose_sheet.skeleton, NULL);
        return;
    }
    skeleton_editor_text_used(editor->key, metrics_counted, NULL, NULL);
}

static R2dSkeletonMetricsShown skeleton_editor_metrics_shown(void)
{
    return s_metrics.shown;
}

static R2dSkeletonExporterShown skeleton_editor_exporter_shown(void)
{
    R2dSkeletonExporterShown shown;
    EMBED_CALL(r2d_skeleton_exporter.shown, R2dSkeletonExporterCfg, .shown_out = &shown);
    return shown;
}

// An export of the text that a read gives. It has the key of the view, and whether it is that of the last export. Then
// come whether it is the frame of the preview panel, and whether it started
typedef struct
{
    const char *key;
    int again;
    int preview;
    int started;
} SkeletonExports;

// The skeleton of the text of the view exported. The pose of the viewport starts at the box of the skeleton. The places
// of an export are those of the world, and so each bone moves by the start of the box
static void exports_skeleton_used(const Reddo2dSkeleton *skeleton, void *context)
{
    const EachTextLengthCfg *const text = (const EachTextLengthCfg *)context;
    SkeletonExports *const exports = (SkeletonExports *)text->context;
    Reddo2dPose *const pose = skeleton_editor_pose_made(skeleton);
    for (unsigned int bone = 0u; (pose != NULL) && (bone < skeleton->count.bones); bone += 1u)
    {
        // the place of the box of a skeleton is far inside the range of a float
        pose->bones[bone].world_x += (float)skeleton->x;
        pose->bones[bone].world_y += (float)skeleton->y;
    }
    // with no active animation, the current one is the first, which animate mode shows (r2d_skeleton_editor_moded)
    const unsigned int active = skeleton_editor_animation_found(skeleton);
    const unsigned int first = (skeleton->count.animations != 0u) ? 0u : REDDO2D_NONE;
    // the text of a skeleton is under 64 MiB, and fits an unsigned int
    exports->started =
        EMBED_CALL(r2d_skeleton_exporter.started, R2dSkeletonExporterCfg, .key = exports->key, .again = exports->again,
                   .preview = exports->preview, .text = text->text, .length = (unsigned int)text->length,
                   .animation = (active != REDDO2D_NONE) ? active : first, .skin = skeleton_editor_skin_of(skeleton),
                   .pins_read = s_skins.places, .pins = s_skins.count, .pose_read = pose);
    if (pose != NULL)
    {
        g_platform_guard->buf_release(pose, g_skeleton_owner);
    }
}

// the skeleton of the text of the view read for its export, which only reads the text
static void exports_text_read(const EachTextLengthCfg *args)
{
    (void)EMBED_CALL(r2d_skeleton_run.read, R2dSkeletonRunCfg, .text = args->text, .length = args->length,
                     .use = exports_skeleton_used, .context = (void *)args, .owner = g_skeleton_owner);
}

int r2d_skeleton_exports_ran(const R2dSkeletonEditorCfg *args)
{
    SkeletonExports exports = {.key = args->key, .again = args->on};
    (void)EMBED_CALL(document_key.text_each, DocumentKeyCfg, .key = args->key, .each = exports_text_read,
                     .context = &exports);
    return exports.started;
}

static void skeleton_editor_exporter_followed(void)
{
    const SkeletonEditor *const editor = &s_skeleton_editor;
    if (!s_panes.pane[R2D_SKELETON_PANE_EXPORT].open)
    {
        return;
    }
    const R2dSkeletonExporterShown shown = skeleton_editor_exporter_shown();
    if (EMBED_CALL(r2d_skeleton_export_preview.due, R2dSkeletonExportPreviewCfg, .settings_read = shown.settings,
                   .puts = editor->head.puts, .poses = editor->pose_serial, .name = editor->span.name,
                   .skin = editor->skin, .pins_read = s_skins.places, .pins = s_skins.count))
    {
        SkeletonExports exports = {.key = editor->key, .preview = 1};
        (void)EMBED_CALL(document_key.text_each, DocumentKeyCfg, .key = editor->key, .each = exports_text_read,
                         .context = &exports);
    }
}

static void skeleton_editor_changes_followed(void)
{
    SkeletonEditor *const editor = &s_skeleton_editor;
    const int changes = (editor->change_count != 0u) || skeleton_editor_deform_held() ||
                        skeleton_editor_visible_held() || skeleton_editor_inherit_held() ||
                        skeleton_editor_slot_held() || skeleton_editor_drawn_held() || skeleton_editor_event_held() ||
                        skeleton_editor_constraint_held() || skeleton_editor_sequence_held();
    const int lost = changes && ((editor->mode != R2D_SKELETON_EDITOR_ANIMATE) || (editor->span.frames == 0u) ||
                                 (skeleton_editor_place() != editor->change_at));
    if (lost)
    {
        skeleton_editor_changes_cleared();
    }
    // A pose bake of an older put of the file reads the text again. With Hide viewport skin bones off, each bone is
    // active, and the pose bake shows the attachments of the skin bones
    const int posing = changes || skeleton_editor_skinned() || (s_skins.count != 0u) ||
                       skeleton_editor_playback_posing() || skeleton_editor_mesh_viewed() ||
                       skeleton_editor_slots_hidden() || skeleton_editor_picture_viewed() ||
                       (editor->bones_skinned && !skeleton_editor_setting_on(R2D_SKELETON_SETTING_VIEWPORT_SKIN));
    // the ghosts keep the pose bake open where they show poses that the bake does not have
    const int kept = posing || skeleton_editor_ghosts_posing();
    if (!kept || ((editor->posed_puts != editor->head.puts) && !skeleton_editor_mesh_still()))
    {
        pose_sheet_ended();
    }
    editor->posed = editor->posed && posing;
    editor->posed_puts = editor->head.puts;
    if (posing)
    {
        pose_bones_posed();
    }
}

// The place of the bone whose statement holds the cursor of the view on show, REDDO2D_NONE where none does or the
// mode is Setup
static unsigned int pose_lit_bone(void)
{
    const SkeletonEditor *const editor = &s_skeleton_editor;
    const int animated = (editor->mode == R2D_SKELETON_EDITOR_ANIMATE) && (editor->span.frames != 0u);
    const unsigned long long line = animated ? skeleton_editor_cursor_line() : 0ULL;
    unsigned int found = REDDO2D_NONE;
    const unsigned int bones = (line != 0ULL) ? editor->head.bones : 0u;
    for (unsigned int at = 0u; at < bones; at += 1u)
    {
        found = ((unsigned long long)editor->head.bone_lines[at] == line) ? at : found;
    }
    return found;
}

static void skeleton_editor_key_states(unsigned int *states)
{
    const SkeletonEditor *const editor = &s_skeleton_editor;
    const unsigned int bone = pose_lit_bone();
    const int lit = bone != REDDO2D_NONE;
    const unsigned int tools = lit ? skeleton_editor_tools(editor->changed[bone]) : 0u;
    for (unsigned int tool = 0u; tool < REDDO2D_TOOLS; tool += 1u)
    {
        const int both =
            lit && skeleton_editor_mark_held(R2D_SKELETON_BONE_MARK(bone, skeleton_editor_place(), tool, 0u));
        // X and Y apart show a key where each of them has one
        const int apart = lit &&
                          skeleton_editor_mark_held(R2D_SKELETON_BONE_MARK(bone, skeleton_editor_place(), tool, 1u)) &&
                          skeleton_editor_mark_held(R2D_SKELETON_BONE_MARK(bone, skeleton_editor_place(), tool, 2u));
        const int keyed = both || apart;
        const unsigned int held = keyed ? R2D_SKELETON_EDITOR_KEY_KEYED : R2D_SKELETON_EDITOR_KEY_NONE;
        const unsigned int state = (((tools >> tool) & 1u) != 0u) ? R2D_SKELETON_EDITOR_KEY_CHANGED : held;
        states[tool] = lit ? state : R2D_SKELETON_EDITOR_KEY_OFF;
    }
}

// The keys of the timelines whose bits `timelines` holds for each bone written, then each value that they key loses its
// change. Where `lines` is not NULL, its `lines_count` sorted lines of keys give the timelines. `drag` is the step of
// undo of the replace. 1 where the text changed
static int pose_keyed(unsigned int *timelines, const unsigned int *lines, unsigned int lines_count, unsigned int drag)
{
    SkeletonEditor *const editor = &s_skeleton_editor;
    const int written = skeleton_editor_keys_put(timelines, lines, lines_count, drag);
    skeleton_editor_deform_keyed(written);
    skeleton_editor_visible_keyed(written);
    skeleton_editor_inherit_keyed(written);
    skeleton_editor_slot_keyed(written);
    skeleton_editor_drawn_keyed(written);
    skeleton_editor_event_keyed(written);
    skeleton_editor_constraint_keyed(written);
    skeleton_editor_sequence_keyed(written);
    if (!written)
    {
        return 0;
    }
    // the pose bake holds the text before the keys, and a change left begins a new pose bake from the new text
    pose_sheet_ended();

    unsigned int count = 0u;
    for (unsigned int bone = 0u; bone < REDDO2D_BONES; bone += 1u)
    {
        editor->changed[bone] &=
            ~EMBED_CALL(r2d_skeleton_key_put.values, R2dSkeletonKeyPutCfg, .changed = timelines[bone]);
        // a bone with a change left adds 1, and else 0
        count += (unsigned int)(editor->changed[bone] != 0u);
    }
    editor->change_count = count;
    return 1;
}

static int skeleton_editor_chain_keyed(const unsigned int *bones, unsigned int count, const Reddo2dPoseValues *values,
                                       const unsigned int *changed, unsigned int drag)
{
    SkeletonEditor *const editor = &s_skeleton_editor;
    editor->change_at = (editor->change_count != 0u) ? editor->change_at : skeleton_editor_place();
    editor->change_serial += 1ULL;
    unsigned int tools[REDDO2D_BONES] = {0u};
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        const unsigned int bone = bones[at];
        editor->change_count += (editor->changed[bone] == 0u) ? 1u : 0u;
        editor->changes[bone] = values[at];
        editor->changed[bone] |= changed[at];
        tools[bone] = pose_timelines(bone, changed[at]);
    }
    const int written = (editor->auto_key != 0) && pose_keyed(tools, NULL, 0u, drag);
    pose_bones_posed();
    return written;
}

void r2d_skeleton_key_automatic(const R2dSkeletonEditorCfg *args)
{
    (void)args;
    s_skeleton_editor.auto_key = !s_skeleton_editor.auto_key;
}

int r2d_skeleton_key_set(const R2dSkeletonEditorCfg *args)
{
    const unsigned int bone = pose_lit_bone();
    if ((bone == REDDO2D_NONE) || (args->tool >= REDDO2D_TOOLS))
    {
        return 0;
    }
    unsigned int tools[REDDO2D_BONES] = {0u};
    const unsigned int values =
        EMBED_CALL(r2d_skeleton_key_put.values, R2dSkeletonKeyPutCfg, .changed = 1u << s_pose_timelines[args->tool]);
    // each selected bone takes a key, and the bone of the cursor does
    for (unsigned int at = 0u; at < s_skeleton_editor.head.bones; at += 1u)
    {
        const int takes = (at == bone) || skeleton_editor_bone_picked(at);
        tools[at] = takes ? pose_timelines(at, values) : 0u;
    }
    return pose_keyed(tools, NULL, 0u, VIEW_DRAG_NONE);
}

int r2d_skeleton_key_boned(const R2dSkeletonEditorCfg *args)
{
    const SkeletonEditor *const editor = &s_skeleton_editor;
    const int boned = (args->at < editor->rows) && (editor->tree[args->at].kind == REDDO2D_TREE_BONE);
    const unsigned int bone = boned ? editor->tree_places[args->at] : REDDO2D_NONE;
    if ((bone >= REDDO2D_BONES) || (editor->changed[bone] == 0u))
    {
        return 0;
    }
    unsigned int tools[REDDO2D_BONES] = {0u};
    tools[bone] = pose_timelines(bone, editor->changed[bone]);
    return pose_keyed(tools, NULL, 0u, VIEW_DRAG_NONE);
}

int r2d_skeleton_key_changes(const R2dSkeletonEditorCfg *args)
{
    (void)args;
    const SkeletonEditor *const editor = &s_skeleton_editor;
    const int changes = (editor->change_count != 0u) || skeleton_editor_deform_held() ||
                        skeleton_editor_visible_held() || skeleton_editor_inherit_held() ||
                        skeleton_editor_slot_held() || skeleton_editor_drawn_held() || skeleton_editor_event_held() ||
                        skeleton_editor_constraint_held() || skeleton_editor_sequence_held();
    if (!changes || (editor->mode != R2D_SKELETON_EDITOR_ANIMATE))
    {
        return 0;
    }
    unsigned int tools[REDDO2D_BONES];
    for (unsigned int bone = 0u; bone < REDDO2D_BONES; bone += 1u)
    {
        tools[bone] = pose_timelines(bone, editor->changed[bone]);
    }
    skeleton_editor_deform_keying();
    skeleton_editor_visible_keying();
    skeleton_editor_inherit_keying();
    skeleton_editor_slot_keying();
    skeleton_editor_drawn_keying();
    skeleton_editor_event_keying();
    skeleton_editor_constraint_keying();
    skeleton_editor_sequence_keying();
    return pose_keyed(tools, NULL, 0u, VIEW_DRAG_NONE);
}

static int skeleton_editor_deform_automatic(unsigned int drag)
{
    int written = 0;
    if (s_skeleton_editor.auto_key != 0)
    {
        skeleton_editor_deform_keying();
        written = skeleton_editor_visible_key(drag);
    }
    pose_bones_posed();
    return written;
}

static int skeleton_editor_visible_key(unsigned int drag)
{
    unsigned int tools[REDDO2D_BONES] = {0u};
    return pose_keyed(tools, NULL, 0u, drag);
}

// A put of keys: the bits of the timelines of each bone, then the sorted lines of keys that name the timelines and
// their count. Last, 1 where each key went into the take
typedef struct
{
    unsigned int *timelines;
    const unsigned int *lines;
    unsigned int lines_count;
    int put;
} SkeletonKeysPut;

// The take of the body of the active animation of `skeleton`, then each key of the put into the take. The values of
// each key come from a pose of the frame on show in a temporary cell, which goes back
static void pose_text_keyed(const Reddo2dSkeleton *skeleton, void *context)
{
    const EachTextLengthCfg *const text = (const EachTextLengthCfg *)context;
    SkeletonKeysPut *const put = (SkeletonKeysPut *)text->context;
    R2dSkeletonTake *const take = skeleton_editor_keys_take();
    skeleton_editor_keys_body_taken(skeleton, context);
    Reddo2dPose *const pose =
        (take->fps > 0.0) ? g_platform_guard->temporary_buf_alloc(sizeof(Reddo2dPose), g_skeleton_owner) : NULL;
    if (pose == NULL)
    {
        return;
    }
    skeleton_editor_posed(skeleton, pose);
    const unsigned int animation = skeleton_editor_animation_found(skeleton);
    unsigned int any = 0u;
    const R2dSkeletonKeyPutCfg keys = {.take = take,
                                       .skeleton = skeleton,
                                       .animation = animation,
                                       .frame = s_skeleton_editor.at,
                                       .part = skeleton_editor_part(),
                                       .pose = pose,
                                       .any = &any,
                                       .timelines = put->timelines,
                                       .places_read = put->lines,
                                       .count = put->lines_count};
    if (put->lines != NULL)
    {
        r2d_skeleton_key_put.lines(&keys);
    }
    const int kept = r2d_skeleton_key_put.bones(&keys) && skeleton_editor_deform_put(&keys) &&
                     skeleton_editor_visible_put(&keys) && skeleton_editor_inherit_put(&keys) &&
                     skeleton_editor_slot_put(&keys) && skeleton_editor_drawn_put(&keys) &&
                     skeleton_editor_event_put(&keys) && skeleton_editor_constraint_put(&keys) &&
                     skeleton_editor_sequence_put(&keys);
    put->put = kept && (any != 0u);
    g_platform_guard->buf_release(pose, g_skeleton_owner);
}

// the put of keys from the text of the view. The read gives the text on to the use, which only reads it
static void pose_text_taken(const EachTextLengthCfg *args)
{
    // the context of the read is not const, and the use reads the text through it and writes nothing
    (void)EMBED_CALL(r2d_skeleton_run.read, R2dSkeletonRunCfg, .text = args->text, .length = args->length,
                     .use = pose_text_keyed, .context = (void *)args, .owner = g_skeleton_owner);
}

static int skeleton_editor_keys_put(unsigned int *timelines, const unsigned int *lines, unsigned int lines_count,
                                    unsigned int drag)
{
    const SkeletonEditor *const editor = &s_skeleton_editor;
    R2dSkeletonTake *const take = skeleton_editor_keys_take();
    take->count = 0u;
    take->fps = 0.0;
    s_sheet_drag.held = 0;
    if ((editor->mode != R2D_SKELETON_EDITOR_ANIMATE) || (editor->span.frames == 0u))
    {
        return 0;
    }
    SkeletonKeysPut put = {timelines, lines, lines_count, 0};
    (void)EMBED_CALL(document_key.text_each, DocumentKeyCfg, .key = editor->key, .each = pose_text_taken,
                     .context = &put);
    return put.put && skeleton_editor_keys_placed_written(drag);
}

// the lines of the keys on show for Key Shown, sorted once and kept once each
static unsigned int s_pose_shown[R2D_SKELETON_EDITOR_SHEET_KEYS];

static int skeleton_editor_key_shown(unsigned int drag)
{
    const SkeletonEditor *const editor = &s_skeleton_editor;
    const int graph = editor->tab == R2D_SKELETON_EDITOR_GRAPH;
    const unsigned int rows = graph ? editor->graph_rows : editor->sheet_rows;
    unsigned int count = 0u;
    for (unsigned int row = 0u; row < rows; row += 1u)
    {
        // a curve of the Graph with its dot on, or a row of the Dopesheet after its overview
        const int taken =
            graph ? ((editor->graph[row].kind == REDDO2D_DOPESHEET_TIMELINE) && (editor->graph[row].shown != 0u))
                  : (editor->sheet[row].kind != REDDO2D_DOPESHEET_OVERVIEW);
        const unsigned int first = graph ? editor->graph[row].first_key : editor->sheet[row].first;
        const unsigned int keys = taken ? (graph ? editor->graph[row].keys : editor->sheet[row].keys) : 0u;
        for (unsigned int at = 0u; (at < keys) && (count < R2D_SKELETON_EDITOR_SHEET_KEYS); at += 1u)
        {
            s_pose_shown[count] = graph ? editor->graph_keys[first + at].line : editor->keys[first + at].line;
            count += 1u;
        }
    }
    count = EMBED_CALL(r2d_skeleton_sorted.lines, R2dSkeletonSortedCfg, .dst = s_pose_shown, .count = count,
                       .owner = g_skeleton_owner);
    unsigned int tools[REDDO2D_BONES] = {0u};
    return (count != 0u) && pose_keyed(tools, s_pose_shown, count, drag);
}

int r2d_skeleton_key_shown(const R2dSkeletonEditorCfg *args)
{
    (void)args;
    return skeleton_editor_key_shown(VIEW_DRAG_NONE);
}

// The position handle of a path in the viewport, as in Spine. While a path is the
// selection, each path constraint with that path as its target has a handle at its position. A drag of the handle puts
// the position at the place on the path nearest to the pointer.
//
// Setup mode writes the position into the statement, and one press with its drag undoes as one step. In animate mode
// the position is a change that no key holds, which Auto Key keys at once and K keys.
//
// The handles come from a pose of the text. The read runs again only where the text, the pose on show or the selection
// is new. A playback shows no handle, as each of its frames is on show for a few milliseconds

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

static SkeletonPosition s_position;

// The read of a move: the constraint, the place of the pointer, whether the path gave a position, and that position
typedef struct
{
    unsigned int constraint;
    float x;
    float y;
    int found;
    float position;
} PositionRead;

// the handles of the selected path of `skeleton`
static void position_handles_read(const Reddo2dSkeleton *skeleton, void *context)
{
    (void)context;
    Reddo2dPose *const pose = skeleton_editor_pose_made(skeleton);
    if (pose == NULL)
    {
        return;
    }
    for (unsigned int at = 0u; at < skeleton->count.constraints; at += 1u)
    {
        const Reddo2dConstraint *const constraint = &skeleton->constraints[at];
        const int own = (constraint->kind == REDDO2D_CONSTRAINT_PATH) && (constraint->links != 0u) &&
                        ((REDDO2D_SKELETON_INDEX(constraint->target) + 1u) == s_skeleton_editor.shape);
        R2dSkeletonPosition *const handle = &s_position.handles[s_position.count % REDDO2D_CONSTRAINTS];
        const unsigned int shape = own ? EMBED_CALL(reddo2d_path.handle, Reddo2dPoseCfg, .pose_read = pose,
                                                    .constraint = at, .positions_out = handle->places)
                                       : REDDO2D_PATH_NONE;
        if (shape != REDDO2D_PATH_NONE)
        {
            handle->open = shape == REDDO2D_PATH_OPEN;
            handle->bone = REDDO2D_SKELETON_INDEX(skeleton->links[constraint->first_link]);
            s_position.constraints[s_position.count] = at;
            s_position.lines[s_position.count] = constraint->line;
            s_position.count += 1u;
        }
    }
    g_platform_guard->buf_release(pose, g_skeleton_owner);
}

// the position nearest to the pointer of the read `context`, on the path of its constraint
static void position_nearest_read(const Reddo2dSkeleton *skeleton, void *context)
{
    PositionRead *const read = (PositionRead *)context;
    Reddo2dPose *const pose = skeleton_editor_pose_made(skeleton);
    if (pose == NULL)
    {
        return;
    }
    read->found = EMBED_CALL(reddo2d_path.nearest, Reddo2dPoseCfg, .pose_read = pose, .constraint = read->constraint,
                             .x = read->x, .y = read->y, .positions_out = &read->position);
    g_platform_guard->buf_release(pose, g_skeleton_owner);
}

static const R2dSkeletonPosition *skeleton_editor_positions(unsigned int *count_out)
{
    const SkeletonEditor *const editor = &s_skeleton_editor;
    DocumentMarks marks;
    const int placed = (editor->key[0] != '\0') && document_marks(editor->key, &marks);
    const int shows = placed && editor->framed && !editor->playing && (editor->shape != 0u) &&
                      (editor->shape_type == REDDO2D_ATTACHMENT_PATH);
    const unsigned long long seen[POSITION_MARKS] = {
        shows ? 1ULL : 0ULL, shows ? marks.serial : 0ULL, editor->mode,       skeleton_editor_place(), editor->shape,
        s_skins.serial,      editor->pose_serial,         editor->span.frames};
    if (EMBED_CALL(memor.cmp, MemoriaCfg, .src = seen, .other = s_position.marks, .bytes = sizeof(seen)) != 0)
    {
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = s_position.marks, .src = seen, .bytes = sizeof(seen));
        s_position.count = 0u;
        if (shows)
        {
            skeleton_editor_text_used(editor->key, position_handles_read, NULL, NULL);
        }
    }
    *count_out = s_position.count;
    return s_position.handles;
}

int r2d_skeleton_position_pressed(const R2dSkeletonEditorCfg *args)
{
    unsigned int count = 0u;
    const R2dSkeletonPosition *const handles = skeleton_editor_positions(&count);
    float nearest = args->grip * args->grip;
    unsigned int found = 0u;
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        const float across = handles[at].places[0] - args->x;
        const float down = handles[at].places[1] - args->y;
        const float far = (across * across) + (down * down);
        const int nearer = far <= nearest;
        nearest = nearer ? far : nearest;
        found = nearer ? (at + 1u) : found;
    }
    if (found == 0u)
    {
        return 0;
    }
    s_position.held = found;
    s_position.from[0] = args->x;
    s_position.from[1] = args->y;
    s_position.way[0] = handles[found - 1u].places[0] - args->x;
    s_position.way[1] = handles[found - 1u].places[1] - args->y;
    s_position.moved = 0;
    s_position.written = 0;
    return 1;
}

static int skeleton_editor_position_held(void)
{
    return s_position.held != 0u;
}

static int skeleton_editor_position_dragged(const R2dSkeletonEditorCfg *args)
{
    // a move that stays at the press writes nothing until the drag writes once
    s_position.moved = s_position.moved || (args->x != s_position.from[0]) || (args->y != s_position.from[1]);
    if (!s_position.moved)
    {
        return 0;
    }
    const unsigned int handle = s_position.held - 1u;
    PositionRead read = {.constraint = s_position.constraints[handle],
                         .x = args->x + s_position.way[0],
                         .y = args->y + s_position.way[1]};
    skeleton_editor_text_used(args->key, position_nearest_read, &read, NULL);
    if (!read.found)
    {
        return 0;
    }
    const int taken =
        skeleton_editor_constraint_positioned(read.constraint, s_position.lines[handle], (double)read.position,
                                              s_position.written ? VIEW_DRAG_MOVED : VIEW_DRAG_BEGUN);
    s_position.written = s_position.written || taken;
    // the frame on show follows each move of animate mode, also where no key takes it
    return taken || (s_skeleton_editor.mode == R2D_SKELETON_EDITOR_ANIMATE);
}

static void skeleton_editor_position_released(void)
{
    s_position.held = 0u;
}

// The floating Preview of the skeleton editor, as the Preview view of Spine plays a
// skeleton. The pane plays the text of the view on the tracks of an animation state (state.h). A pose bake of the text
// draws each pose of the state, and the pane shows that frame. An edit of the text begins the pose bake again, and each
// track keeps its animations by their names.
//
// A press on an animation sets it on the active track, as setAnimation of Spine does. A second press empties the
// track, as setEmptyAnimation does. Speed and Alpha change the track at once. Mix, Repeat, Hold Previous and Additive
// apply to the next animation set on the track. Track 0 shows no Alpha, Hold Previous or Additive

// the milliseconds between two steps of the play, about the rate of a display
#define PREVIEW_STEP_MS 16ULL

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
    char names[REDDO2D_TRACKS][REDDO2D_TRACK_ENTRIES][REDDO2D_CHAIN_BYTES];
} SkeletonPreview;

static SkeletonPreview s_preview;

// the sliders and the switches of each track at their start: Speed 1, Mix 0.2 seconds, Alpha 1, and Repeat on
static void preview_tracks_cleared(void)
{
    SkeletonPreview *const preview = &s_preview;
    EMBED_CALL(reddo2d_state.cleared, Reddo2dStateCfg, .state = &preview->state);
    for (unsigned int at = 0u; at < REDDO2D_TRACKS; at += 1u)
    {
        preview->sliders[at][R2D_SKELETON_PREVIEW_SPEED] = 1.0f;
        preview->sliders[at][R2D_SKELETON_PREVIEW_MIX] = 0.2f;
        preview->sliders[at][R2D_SKELETON_PREVIEW_ALPHA] = 1.0f;
        preview->switches[at] = 1u << R2D_SKELETON_PREVIEW_REPEAT;
    }
    preview->track = 0u;
    preview->first = 0u;
}

// the pose bake of the Preview ended, its cells given back
static void preview_sheet_ended(void)
{
    EMBED_CALL(reddo2d_sheet.pose_ended, Reddo2dSheetCfg, .sheet = &s_preview.sheet, .owner = g_skeleton_owner);
    s_preview.ready = 0;
}

// the Preview put on show where `opens` is 1, else away
static void preview_turned(int opens)
{
    SkeletonPreview *const preview = &s_preview;
    if (opens && (preview->sheet.pose_bake.cell == NULL))
    {
        preview_tracks_cleared();
    }
    if (!opens)
    {
        preview_sheet_ended();
    }
    preview->slider = 0u;
    preview->last_ms = 0ULL;
}

void r2d_skeleton_preview_tracked(const R2dSkeletonEditorCfg *args)
{
    s_preview.track = (args->at < REDDO2D_TRACKS) ? args->at : s_preview.track;
}

// the animation that the track `track` plays last, REDDO2D_NONE where it is empty or mixes out
static unsigned int preview_animation(unsigned int track)
{
    const Reddo2dStateTrack *const held = &s_preview.state.tracks[track];
    return (held->count != 0u) ? held->entries[held->count - 1u].play.animation : REDDO2D_NONE;
}

int r2d_skeleton_preview_animated(const R2dSkeletonEditorCfg *args)
{
    SkeletonPreview *const preview = &s_preview;
    const unsigned int track = preview->track;
    if (!preview->ready)
    {
        return 0;
    }
    const double mix = (double)preview->sliders[track][R2D_SKELETON_PREVIEW_MIX];
    if (preview_animation(track) == args->at)
    {
        return EMBED_CALL(reddo2d_state.emptied, Reddo2dStateCfg, .state = &preview->state, .track = track,
                          .mix_duration = mix);
    }
    const unsigned int switches = preview->switches[track];
    // Hold Previous and Additive are not for track 0
    const unsigned int upper = (unsigned int)(track != 0u);
    return EMBED_CALL(reddo2d_state.set, Reddo2dStateCfg, .state = &preview->state,
                      .skeleton_read = &preview->sheet.skeleton, .track = track, .animation = args->at,
                      .loop = (switches >> R2D_SKELETON_PREVIEW_REPEAT) & 1u,
                      .hold_previous = upper & ((switches >> R2D_SKELETON_PREVIEW_HOLD) & 1u),
                      .additive = upper & ((switches >> R2D_SKELETON_PREVIEW_ADDITIVE) & 1u), .mix_duration = mix);
}

int r2d_skeleton_preview_cleared(const R2dSkeletonEditorCfg *args)
{
    SkeletonPreview *const preview = &s_preview;
    if (args->at >= REDDO2D_TRACKS)
    {
        return 0;
    }
    return EMBED_CALL(reddo2d_state.emptied, Reddo2dStateCfg, .state = &preview->state, .track = args->at,
                      .mix_duration = (double)preview->sliders[args->at][R2D_SKELETON_PREVIEW_MIX]);
}

int r2d_skeleton_preview_valued(const R2dSkeletonEditorCfg *args)
{
    SkeletonPreview *const preview = &s_preview;
    static const float s_most[R2D_SKELETON_PREVIEW_SLIDERS] = {R2D_SKELETON_PREVIEW_SPEED_MOST,
                                                               R2D_SKELETON_PREVIEW_MIX_MOST, 1.0f};
    if (args->at >= R2D_SKELETON_PREVIEW_SLIDERS)
    {
        return 0;
    }
    const unsigned int track = preview->track;
    const float value = arith_clamp_f32(args->place, 0.0f, s_most[args->at]);
    preview->sliders[track][args->at] = value;
    preview->state.tracks[track].speed = preview->sliders[track][R2D_SKELETON_PREVIEW_SPEED];
    preview->state.tracks[track].alpha = preview->sliders[track][R2D_SKELETON_PREVIEW_ALPHA];
    preview->slider = args->at + 1u;
    return 1;
}

void r2d_skeleton_preview_switched(const R2dSkeletonEditorCfg *args)
{
    SkeletonPreview *const preview = &s_preview;
    // a switch past the table changes nothing
    const unsigned int bit = (args->at < R2D_SKELETON_PREVIEW_SWITCHES) ? (1u << args->at) : 0u;
    preview->switches[preview->track] ^= bit;
}

void r2d_skeleton_preview_scrolled(const R2dSkeletonEditorCfg *args)
{
    SkeletonPreview *const preview = &s_preview;
    const unsigned int count = preview->ready ? preview->sheet.skeleton.count.animations : 0u;
    // a turn of the wheel is a few rows, far inside an int
    const long long first = (long long)preview->first + (long long)args->rows;
    const long long last = (count > 0u) ? (long long)(count - 1u) : 0LL;
    // the first row lies from 0 to the last animation
    preview->first = (unsigned int)((first < 0LL) ? 0LL : ((first > last) ? last : first));
}

// The name of the animation of each entry of the state kept, before the read that ends the skeleton
static void preview_names_kept(void)
{
    SkeletonPreview *const preview = &s_preview;
    for (unsigned int track = 0u; track < REDDO2D_TRACKS; track += 1u)
    {
        const Reddo2dStateTrack *const held = &preview->state.tracks[track];
        for (unsigned int entry = 0u; entry < held->count; entry += 1u)
        {
            const unsigned int animation = held->entries[entry].play.animation;
            const char *const name = (preview->ready && (animation != REDDO2D_NONE))
                                         ? preview->sheet.skeleton.animations[animation].name
                                         : "";
            EMBED_CALL(cellul.copy, CatenaFinitaCfg, .dst = preview->names[track][entry], .src = name,
                       .cap = REDDO2D_CHAIN_BYTES);
        }
    }
}

// Each entry of the state put on the animation of its kept name in the new skeleton. An entry with no animation of
// that name plays an empty animation
static void preview_names_found(void)
{
    SkeletonPreview *const preview = &s_preview;
    const Reddo2dSkeleton *const skeleton = &preview->sheet.skeleton;
    for (unsigned int track = 0u; track < REDDO2D_TRACKS; track += 1u)
    {
        Reddo2dStateTrack *const held = &preview->state.tracks[track];
        for (unsigned int entry = 0u; entry < held->count; entry += 1u)
        {
            const char *const name = preview->names[track][entry];
            const unsigned int place = (name[0] != '\0') ? EMBED_CALL(reddo2d_skeleton.found, Reddo2dSkeletonCfg,
                                                                      .skeleton_read = skeleton, .name = name)
                                                         : REDDO2D_NONE;
            const int animation =
                (place != REDDO2D_NONE) && (REDDO2D_SKELETON_KIND(place) == REDDO2D_SKELETON_ANIMATION);
            held->entries[entry].play.animation = animation ? REDDO2D_SKELETON_INDEX(place) : REDDO2D_NONE;
        }
    }
}

// The pose bake of the text of the view begun, as the pose bake of the changes begins. A text past the bound of the
// servers begins nothing, and a refusal leaves the pose bake closed
static void preview_sheet_begun(const EachTextLengthCfg *args)
{
    SkeletonPreview *const preview = &s_preview;
    char folder[PATH_MAX_LEN];
    skeleton_editor_folder(folder);
    unsigned int line = 0u;
    unsigned int step = 0u;
    if (args->length < R2D_SHEETS_TEXT)
    {
        // the length is under R2D_SHEETS_TEXT, as checked, and fits an unsigned int
        preview->ready = EMBED_CALL(reddo2d_sheet.pose_begun, Reddo2dSheetCfg, .text = args->text,
                                    .length = (unsigned int)args->length, .folder = folder, .sheet = &preview->sheet,
                                    .owner = g_skeleton_owner, .line_out = &line, .step_out = &step) == REDDO2D_READ;
    }
}

// The setup pose of the Preview, in the skins that the viewport shows
static void preview_posed(void)
{
    SkeletonPreview *const preview = &s_preview;
    const Reddo2dSkeleton *const skeleton = &preview->sheet.skeleton;
    // the place of the box of a skeleton is far inside the range of a float
    EMBED_CALL(reddo2d_pose.setup, Reddo2dPoseCfg, .skeleton_read = skeleton, .pose = &preview->setup,
               .skin = skeleton_editor_skin_of(skeleton), .pins_read = s_skins.places, .pins = s_skins.count,
               .x = (float)-skeleton->x, .y = (float)-skeleton->y);
    s_skins.previewed = s_skins.serial;
}

// The text of the view read again where its puts changed. The animations of the tracks go over to the new read by
// their names, and the setup pose and the physics start again
static void preview_read(void)
{
    SkeletonPreview *const preview = &s_preview;
    const SkeletonEditor *const editor = &s_skeleton_editor;
    const int same =
        EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = preview->key, .other = editor->key, .cap = NAME_MAX_LEN);
    if ((preview->sheet.pose_bake.cell != NULL) && same && (preview->puts == editor->head.puts))
    {
        if (preview->ready && (s_skins.previewed != s_skins.serial))
        {
            preview_posed();
        }
        return;
    }
    preview_names_kept();
    preview_sheet_ended();
    preview->puts = editor->head.puts;
    EMBED_CALL(cellul.copy, CatenaFinitaCfg, .dst = preview->key, .src = editor->key, .cap = NAME_MAX_LEN);
    (void)EMBED_CALL(document_key.text_each, DocumentKeyCfg, .key = editor->key, .each = preview_sheet_begun,
                     .context = NULL);
    if (!preview->ready)
    {
        return;
    }
    preview_names_found();
    preview_posed();
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &preview->physics, .val = 0u, .bytes = sizeof(Reddo2dPhysics));
    preview->first = 0u;
}

static int skeleton_editor_previewed(unsigned long long now_ms)
{
    SkeletonPreview *const preview = &s_preview;
    if (!s_panes.pane[R2D_SKELETON_PANE_PREVIEW].open || (now_ms < preview->due_ms))
    {
        return 0;
    }
    preview_read();
    if (!preview->ready)
    {
        return 0;
    }
    // the time between two steps of a display is far inside a double
    const double delta = (preview->last_ms != 0ULL) ? ((double)(now_ms - preview->last_ms) / 1000.0) : 0.0;
    preview->last_ms = now_ms;
    preview->due_ms = now_ms + PREVIEW_STEP_MS;
    Reddo2dPose *const pose = g_platform_guard->temporary_buf_alloc(sizeof(Reddo2dPose), g_skeleton_owner);
    if (pose == NULL)
    {
        return 0;
    }
    EMBED_CALL(reddo2d_state.stepped, Reddo2dStateCfg, .state = &preview->state, .delta = delta);
    EMBED_CALL(reddo2d_state.applied, Reddo2dStateCfg, .state = &preview->state, .pose_read = &preview->setup,
               .pose = pose, .physics = &preview->physics);
    unsigned int line = 0u;
    (void)EMBED_CALL(reddo2d_sheet.posed, Reddo2dSheetCfg, .sheet = &preview->sheet, .pose_read = pose,
                     .line_out = &line);
    g_platform_guard->buf_release(pose, g_skeleton_owner);
    const Reddo2dPoseBake *const pose_bake = &preview->sheet.pose_bake;
    // a frame is inside a page, and each of its sides is far inside an int
    preview->frame =
        (R2dSheetFrame){.page = SKELETON_EDITOR_PREVIEW_PAGE,
                        .x = pose_bake->box[0],
                        .y = pose_bake->box[1],
                        .width = pose_bake->box[2],
                        .height = pose_bake->box[3],
                        .offset_x = (embed_i32)pose_bake->box[0],
                        .offset_y = (embed_i32)(pose_bake->frame.height - pose_bake->box[1] - pose_bake->box[3])};
    return 1;
}

static unsigned long long skeleton_editor_preview_deadline(void)
{
    return s_panes.pane[R2D_SKELETON_PANE_PREVIEW].open ? s_preview.due_ms : 0ULL;
}

static void skeleton_editor_preview_closed(void)
{
    preview_sheet_ended();
    s_panes.pane[R2D_SKELETON_PANE_PREVIEW].open = 0;
    s_panes.held = 0u;
    s_preview.slider = 0u;
    s_preview.key[0] = '\0';
}

static void skeleton_editor_preview_released(void)
{
    s_preview.slider = 0u;
}

static int skeleton_editor_preview_row(const WindowImageRowCfg *args)
{
    const Raster *const frame = &s_preview.sheet.pose_bake.frame;
    const int inside = s_preview.ready && (args->y < frame->height) && (args->x <= frame->width) &&
                       (args->width <= (frame->width - args->x));
    if (inside)
    {
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = args->out,
                   .src = frame->pixels + ((size_t)args->y * frame->width) + args->x,
                   .bytes = (size_t)args->width * sizeof(Color));
    }
    return inside;
}

static void skeleton_editor_preview_shown(R2dSkeletonPreviewShown *shown)
{
    const SkeletonPreview *const preview = &s_preview;
    const Reddo2dSkeleton *const skeleton = &preview->sheet.skeleton;
    *shown = (R2dSkeletonPreviewShown){

        .track = preview->track,
        .slider = preview->slider,
        .first = preview->first,
        .ready = preview->ready,
        .list = preview->ready ? skeleton->animations : NULL,
        .list_count = preview->ready ? skeleton->count.animations : 0u,
        .frame = preview->frame,
        // the size of the box of a skeleton is far inside the range of a float
        .size = {preview->ready ? (float)skeleton->width : 0.0f, preview->ready ? (float)skeleton->height : 0.0f}};
    for (unsigned int at = 0u; at < REDDO2D_TRACKS; at += 1u)
    {
        shown->animations[at] = preview_animation(at);
        shown->switches[at] = preview->switches[at];
        for (unsigned int slider = 0u; slider < R2D_SKELETON_PREVIEW_SLIDERS; slider += 1u)
        {
            shown->sliders[at][slider] = preview->sliders[at][slider];
        }
    }
}

// The image that a press in the viewport finds, and the drag of a region attachment, as in
// Spine. A press inside the image of a region or of a mesh selects it, the last in the draw order first. The selection
// of the attachment is that of a path (skeleton_editor.c).
//
// The drag changes the place, the rotation or the scale in the statement of the region (edit_region.c). Spine keys no
// transform of a region, and thus animate mode moves none. The writes of one drag undo as one step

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

static SkeletonRegionDrag s_region_drag;

static int skeleton_editor_region_grabbed(const Reddo2dSkeleton *skeleton, const Reddo2dPose *pose,
                                          unsigned int attachment, float x, float y)
{
    const SkeletonEditor *const editor = &s_skeleton_editor;
    s_region_drag.held = 0;
    s_region_drag.written = 0;
    if ((editor->mode != R2D_SKELETON_EDITOR_SETUP) || (editor->tool >= REDDO2D_TOOL_SHEAR))
    {
        return 0;
    }
    s_region_drag.held =
        EMBED_CALL(reddo2d_edit_region.begun, Reddo2dEditCfg, .pose_read = pose, .attachment = attachment,
                   .tool = editor->tool, .axes = editor->axes, .x = x, .y = y, .drag = &s_region_drag.drag);
    // the lines of a skeleton count from 1
    s_region_drag.line = (unsigned long long)skeleton->attachments[attachment].line - 1ULL;
    s_region_drag.x = x;
    s_region_drag.y = y;
    return s_region_drag.held;
}

static int skeleton_editor_region_held(void)
{
    return s_region_drag.held;
}

static int skeleton_editor_region_dragged(const R2dSkeletonEditorCfg *args)
{
    // a move that stays at the press writes nothing until the drag writes once
    if (!s_region_drag.written && (args->x == s_region_drag.x) && (args->y == s_region_drag.y))
    {
        return 0;
    }
    Reddo2dPoseValues values;
    const unsigned int changed =
        EMBED_CALL(reddo2d_edit.moved, Reddo2dEditCfg, .drag = &s_region_drag.drag, .x = args->x, .y = args->y,
                   .grip = args->grip, .keep = args->keep, .values_out = &values);
    skeleton_editor_region_snapped(&values, changed);
    const int taken = skeleton_editor_line_written(args->key, s_region_drag.line, &values, changed,
                                                   s_region_drag.written ? VIEW_DRAG_MOVED : VIEW_DRAG_BEGUN);
    s_region_drag.written = s_region_drag.written || taken;
    return taken;
}

void r2d_skeleton_pixels_turned(const R2dSkeletonEditorCfg *args)
{
    (void)args;
    s_skeleton_editor.pixels = !s_skeleton_editor.pixels;
}

static void skeleton_editor_region_snapped(Reddo2dPoseValues *values, unsigned int changed)
{
    const unsigned int place = REDDO2D_EDIT_BIT(REDDO2D_BONE_X) | REDDO2D_EDIT_BIT(REDDO2D_BONE_Y);
    if (!s_skeleton_editor.pixels || ((changed & place) == 0u))
    {
        return;
    }
    // a rounded 0 below 0 adds 0 and loses its sign
    values->x = (arith_round_f32(values->x * 2.0f) * 0.5f) + 0.0f;
    values->y = (arith_round_f32(values->y * 2.0f) * 0.5f) + 0.0f;
}

static void skeleton_editor_region_released(void)
{
    s_region_drag.held = 0;
    s_region_drag.written = 0;
}

static void items_boxed(const Reddo2dSkeleton *skeleton, void *context)
{
    (void)context;
    SkeletonEditor *const editor = &s_skeleton_editor;
    // Shear and the Pose tool take no image, and a kind with its selection off takes no box
    const int images = (editor->tool < REDDO2D_TOOL_SHEAR) &&
                       skeleton_editor_option_on(R2D_SKELETON_OPTION_IMAGES, R2D_SKELETON_OPTION_SELECT);
    const int others = skeleton_editor_option_on(R2D_SKELETON_OPTION_OTHERS, R2D_SKELETON_OPTION_SELECT) &&
                       skeleton_editor_option_on(R2D_SKELETON_OPTION_OTHERS, R2D_SKELETON_OPTION_SHOW);
    EMBED_CALL(r2d_skeleton_frame_outline.boxed, R2dSkeletonFrameOutlineCfg, .skeleton_read = skeleton,
               .outlines_read = editor->outlines, .count = editor->outline_count, .places_read = editor->outline_places,
               .foreign_read = s_skins.foreign, .drag_read = editor->bone_box, .images = images, .others = others,
               .slots_out = editor->slot_picks);
}

static void skeleton_editor_items_boxed(void)
{
    R2dSkeletonVertexRead read = {.use = items_boxed};
    if (s_skeleton_editor.outline_count != 0u)
    {
        skeleton_editor_vertices_each(s_skeleton_editor.key, &read);
    }
}

static unsigned int skeleton_editor_image_found(const Reddo2dSkeleton *skeleton, const Reddo2dPose *pose, float x,
                                                float y)
{
    const SkeletonEditor *const editor = &s_skeleton_editor;
    // with the selection of images off, a press finds none
    const int selects = skeleton_editor_option_on(R2D_SKELETON_OPTION_IMAGES, R2D_SKELETON_OPTION_SELECT);
    return EMBED_CALL(r2d_skeleton_frame_outline.front, R2dSkeletonFrameOutlineCfg, .skeleton_read = skeleton,
                      .outlines_read = editor->outlines, .count = selects ? editor->outline_count : 0u,
                      .places_read = editor->outline_places, .foreign_read = s_skins.foreign, .order_read = pose->order,
                      .x = x, .y = y);
}

// The image resize of Spine for a mesh. The statement of a mesh holds the size of its image.
// An image that the last bake found larger than that opens a pane with the question of Spine.
//
// Yes scales the texture coordinates, and so the image contents keep their size. No leaves the mesh as it is. The
// statement takes the new size with each answer, as one step of undo. The question shows in setup mode, for one mesh at
// a time, and not while Edit Mesh or the pane of Duplicate is open

// the pixels that an image must grow by. The size in the text can have a part of a pixel
#define RESIZE_LEAST 1.0

// 1 where the image of the mesh `attachment` is larger than the size of its statement, with its size in `size_out`
static int resize_larger(const Reddo2dAttachment *attachment, float *size_out)
{
    const unsigned int sides = (1u << REDDO2D_ATTACHMENT_WIDTH) | (1u << REDDO2D_ATTACHMENT_HEIGHT);
    if ((attachment->type != REDDO2D_ATTACHMENT_MESH) || ((attachment->given & sides) != sides))
    {
        return 0;
    }
    skeleton_editor_mesh_image_read(attachment, size_out);
    // a float widens to a double with no loss
    const double wider = (double)size_out[0] - attachment->value[REDDO2D_ATTACHMENT_WIDTH];
    const double taller = (double)size_out[1] - attachment->value[REDDO2D_ATTACHMENT_HEIGHT];
    // an image that the store does not have is 0 by 0
    return (size_out[0] > 0.0f) && (size_out[1] > 0.0f) && ((wider >= RESIZE_LEAST) || (taller >= RESIZE_LEAST));
}

static void skeleton_editor_resize_followed(const Reddo2dSkeleton *skeleton)
{
    SkeletonEditor *const editor = &s_skeleton_editor;
    editor->resize_line = 0u;
    for (unsigned int at = 0u; (editor->resize_line == 0u) && (at < skeleton->count.attachments); at += 1u)
    {
        const Reddo2dAttachment *const attachment = &skeleton->attachments[at];
        if (resize_larger(attachment, editor->resize_size))
        {
            editor->resize_line = attachment->line;
            EMBED_CALL(memor.cpy, MemoriaCfg, .dst = editor->resize_name, .src = attachment->name,
                       .bytes = sizeof(editor->resize_name));
        }
    }
}

static const char *skeleton_editor_resize_shown(void)
{
    const SkeletonEditor *const editor = &s_skeleton_editor;
    const int open = (editor->resize_line != 0u) && (editor->mode == R2D_SKELETON_EDITOR_SETUP) &&
                     !editor->duplicate_open && (skeleton_editor_mesh_editing() == 0u);
    return open ? editor->resize_name : NULL;
}

unsigned int r2d_skeleton_resize_answered(const R2dSkeletonEditorCfg *args)
{
    SkeletonEditor *const editor = &s_skeleton_editor;
    if (skeleton_editor_resize_shown() == NULL)
    {
        return 0u;
    }
    const Reddo2dEditCfg change = {.image_width = editor->resize_size[0],
                                   .image_height = editor->resize_size[1],
                                   .options = (args->at != 0u) ? REDDO2D_MESH_CONTENTS : 0u};
    const unsigned int line = skeleton_editor_mesh_line_changed(args->key, editor->resize_line,
                                                                reddo2d_edit_mesh.resized, &change, VIEW_DRAG_NONE);
    editor->resize_line = 0u;
    if (line != 0u)
    {
        // the rows take their new lines, and the next mesh with a larger image has its question
        skeleton_editor_tree_read();
    }
    return line;
}

// The buttons of Spine that choose the records of the Graph and of the Dopesheet. Each acts
// on the view on show at the foot. Unlocked, the Graph shows the record of the cursor of the text, or each bone where
// the cursor is on no record. The Dopesheet shows the record of its selection (skeleton_editor.c).
//
// Lock keeps the records on show while the cursor moves. Refresh shows the records of the cursor again, and the lock
// stays. Select puts the cursor on the statement of the first record on show.
//
// Ctrl+A selects each key of the curve of the last press on a key or a handle. Where the selection holds each of them,
// or no curve on show has a press, it selects each key on show

_Static_assert(R2D_SKELETON_GRAPH_KEYS <= R2D_SKELETON_EDITOR_SHEET_KEYS,
               "the selection must hold each key of the Graph");

static unsigned int skeleton_editor_foot(void)
{
    return (s_skeleton_editor.tab == R2D_SKELETON_EDITOR_GRAPH) ? R2D_SKELETON_EDITOR_GRAPH
                                                                : R2D_SKELETON_EDITOR_DOPESHEET;
}

static void skeleton_editor_foot_read(void)
{
    if (skeleton_editor_foot() == R2D_SKELETON_EDITOR_GRAPH)
    {
        skeleton_editor_graph_read();
        return;
    }
    skeleton_editor_sheet_read();
}

void r2d_skeleton_rows_locked(const R2dSkeletonEditorCfg *args)
{
    (void)args;
    SkeletonEditor *const editor = &s_skeleton_editor;
    const unsigned int foot = skeleton_editor_foot();
    editor->locked[foot] = !editor->locked[foot];
    skeleton_editor_foot_read();
}

void r2d_skeleton_rows_refreshed(const R2dSkeletonEditorCfg *args)
{
    (void)args;
    SkeletonEditor *const editor = &s_skeleton_editor;
    const unsigned int foot = skeleton_editor_foot();
    const int locked = editor->locked[foot];
    editor->locked[foot] = 0;
    skeleton_editor_foot_read();
    editor->locked[foot] = locked;
}

unsigned long long r2d_skeleton_rows_selected(const R2dSkeletonEditorCfg *args)
{
    (void)args;
    const SkeletonEditor *const editor = &s_skeleton_editor;
    const int graph = skeleton_editor_foot() == R2D_SKELETON_EDITOR_GRAPH;
    unsigned long long line = 0ULL;
    for (unsigned int at = graph ? editor->graph_rows : editor->sheet_rows; at > 0u; at -= 1u)
    {
        const unsigned int kind = graph ? editor->graph[at - 1u].kind : editor->sheet[at - 1u].kind;
        const unsigned int found = graph ? editor->graph[at - 1u].line : editor->sheet[at - 1u].line;
        line = (kind == REDDO2D_DOPESHEET_RECORD) ? (unsigned long long)found : line;
    }
    return line;
}

void r2d_skeleton_rows_all(const R2dSkeletonEditorCfg *args)
{
    (void)args;
    SkeletonEditor *const editor = &s_skeleton_editor;
    const unsigned int anchor = editor->graph_anchor;
    const int anchored = (anchor < editor->graph_rows) && (editor->graph[anchor].kind == REDDO2D_DOPESHEET_TIMELINE) &&
                         (editor->graph[anchor].shown != 0u);
    int whole = 1;
    for (unsigned int at = 0u; anchored && (at < editor->graph[anchor].keys); at += 1u)
    {
        whole = whole && (editor->graph_keys[editor->graph[anchor].first_key + at].selected != 0u);
    }
    unsigned int count = 0u;
    for (unsigned int row = 0u; row < editor->graph_rows; row += 1u)
    {
        const R2dSkeletonGraphRow *const curve = &editor->graph[row];
        const int taken = (curve->kind == REDDO2D_DOPESHEET_TIMELINE) && (curve->shown != 0u) &&
                          (!anchored || whole || (row == anchor));
        for (unsigned int at = 0u; taken && (at < curve->keys); at += 1u)
        {
            editor->selection[count] = editor->graph_keys[curve->first_key + at].line;
            count += 1u;
        }
    }
    editor->selections = count;
    skeleton_editor_selection_sorted();
}

// The selection history and the selection groups of Spine. Each step of the editor compares
// the selection with the last one, and a new selection goes on the history. Page Up goes back through the history, and
// Page Down goes forward. A new selection after a step back takes the place of the later ones. Ctrl and a digit keep
// the selection as a group, and the digit alone selects the group again.
//
// A selection names the row of the tree that the cursor of the text is on, by its identity. Thus it holds while an edit
// moves the statements. The bits of the selected bones, of the
// selected attachments and of the selected vertices go with it. A step goes past a
// selection whose row is not in the tree any more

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
// selection that the view selects again now, NULL for none
typedef struct
{
    SkeletonSelect history[SELECTS_KEPT];
    unsigned int count;
    unsigned int at;
    SkeletonSelect groups[R2D_SKELETON_SELECT_GROUPS];
    const SkeletonSelect *again;
} SkeletonSelects;

static SkeletonSelects s_selects;

// the slots of the selection `select` put at their new numbers `places`
static void selects_moved(SkeletonSelect *select, const unsigned int *places, unsigned int count)
{
    EMBED_CALL(r2d_skeleton_bits.moved, R2dSkeletonBitsCfg, .bits = select->slot_picks,
               .words = R2D_SKELETON_SLOT_WORDS, .places_read = places, .count = count);
    select->first = (select->first < count) ? places[select->first] : select->first;
}

static void skeleton_editor_selects_slots_moved(const unsigned int *places, unsigned int count)
{
    for (unsigned int at = 0u; at < s_selects.count; at += 1u)
    {
        selects_moved(&s_selects.history[at], places, count);
    }
    for (unsigned int at = 0u; at < R2D_SKELETON_SELECT_GROUPS; at += 1u)
    {
        selects_moved(&s_selects.groups[at], places, count);
    }
}

// the row of the tree with the identity of `select`, or REDDO2D_NONE
static unsigned int selects_row(const SkeletonSelect *select)
{
    return tree_row_kept(TREE_FOUND(r2d_skeleton_tree_find.identified, .id = select->id));
}

// the kinds of the rows that the history selects. A group and an animation select no record
#define SELECTS_KINDS                                                                                                  \
    (R2D_SKELETON_TREE_KIND(REDDO2D_TREE_BONE) | R2D_SKELETON_TREE_KIND(REDDO2D_TREE_SLOT) |                           \
     R2D_SKELETON_TREE_KIND(REDDO2D_TREE_ATTACHMENT))

// the selection on now into `select`, with the identity 0 where no such row holds the cursor
static void selects_read(SkeletonSelect *select)
{
    const SkeletonEditor *const editor = &s_skeleton_editor;
    *select = (SkeletonSelect){.id = 0ULL};
    // the lines of the rows count from 1, and the line of the cursor from 0
    const unsigned long long line = skeleton_editor_cursor_line();
    const unsigned int found = tree_row_lined(SELECTS_KINDS, line);
    if (found == editor->rows)
    {
        return;
    }
    select->id = editor->tree[found].id;
    if (skeleton_editor_picks_held())
    {
        select->bones = editor->pick_bones;
        select->first = skeleton_editor_slot_first();
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = select->bone_picks, .src = editor->bone_picks,
                   .bytes = sizeof(select->bone_picks));
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = select->slot_picks, .src = editor->slot_picks,
                   .bytes = sizeof(select->slot_picks));
    }
    if (editor->shape != 0u)
    {
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = select->vertex_picks, .src = editor->vertex_picks,
                   .bytes = sizeof(select->vertex_picks));
    }
}

// 1 where the two selections are the same. A record has no padding, and each byte of it counts
static int selects_same(const SkeletonSelect *left, const SkeletonSelect *right)
{
    return EMBED_CALL(memor.cmp, MemoriaCfg, .src = left, .other = right, .bytes = sizeof(*left)) == 0;
}

_Static_assert(sizeof(SkeletonSelect) ==
                   ((3u + R2D_SKELETON_PICK_WORDS + R2D_SKELETON_SLOT_WORDS + REDDO2D_EDIT_VERTEX_WORDS) *
                    sizeof(unsigned long long)),
               "skeleton_editor.c: a selection has no padding, and a compare of its bytes is whole");

static void skeleton_editor_selects_followed(void)
{
    SkeletonSelects *const selects = &s_selects;
    // a box on now selects at its release
    if (s_skeleton_editor.bone_boxing)
    {
        return;
    }
    SkeletonSelect now;
    selects_read(&now);
    if ((now.id == 0ULL) || ((selects->at != 0u) && selects_same(&now, &selects->history[selects->at - 1u])))
    {
        return;
    }
    if (selects->at == SELECTS_KEPT)
    {
        EMBED_CALL(memor.move_down, MemoriaCfg, .dst = &selects->history[0], .src = &selects->history[1],
                   .bytes = (SELECTS_KEPT - 1u) * sizeof(selects->history[0]));
        selects->at -= 1u;
    }
    selects->history[selects->at] = now;
    selects->at += 1u;
    selects->count = selects->at;
}

unsigned int r2d_skeleton_select_found(const R2dSkeletonEditorCfg *args)
{
    SkeletonSelects *const selects = &s_selects;
    selects->again = NULL;
    if (args->at < R2D_SKELETON_SELECT_GROUPS)
    {
        selects->again = &selects->groups[args->at];
        return selects_row(selects->again);
    }
    SkeletonSelect now;
    selects_read(&now);
    const int back = args->at == R2D_SKELETON_SELECT_BACK;
    // with no selection on, a step back gives the last one
    unsigned int at = selects->at + ((back && (now.id == 0ULL)) ? 1u : 0u);
    unsigned int row = REDDO2D_NONE;
    while ((row == REDDO2D_NONE) && (back ? (at > 1u) : (at < selects->count)))
    {
        at = back ? (at - 1u) : (at + 1u);
        row = selects_row(&selects->history[at - 1u]);
    }
    if (row != REDDO2D_NONE)
    {
        selects->at = at;
        selects->again = &selects->history[at - 1u];
    }
    return row;
}

void r2d_skeleton_select_put(const R2dSkeletonEditorCfg *args)
{
    (void)args;
    SkeletonEditor *const editor = &s_skeleton_editor;
    const SkeletonSelect *const again = s_selects.again;
    s_selects.again = NULL;
    if (again == NULL)
    {
        return;
    }
    // the bits of the bones hold while the skeleton keeps the count of its bones
    if ((again->bones != 0ULL) && (again->bones == (unsigned long long)editor->head.bones))
    {
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = editor->bone_picks, .src = again->bone_picks,
                   .bytes = sizeof(editor->bone_picks));
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = editor->slot_picks, .src = again->slot_picks,
                   .bytes = sizeof(editor->slot_picks));
        // the first is the place of a `slot`, or REDDO2D_NONE
        editor->slot_first = (unsigned int)again->first;
        editor->pick_bones = editor->head.bones;
        // the cursor is on the row that the view selected, and its line counts from 1
        editor->pick_cursor = skeleton_editor_cursor_line() - 1ULL;
    }
    if (editor->shape != 0u)
    {
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = editor->vertex_picks, .src = again->vertex_picks,
                   .bytes = sizeof(editor->vertex_picks));
    }
}

void r2d_skeleton_select_stored(const R2dSkeletonEditorCfg *args)
{
    if (args->at < R2D_SKELETON_SELECT_GROUPS)
    {
        selects_read(&s_selects.groups[args->at]);
    }
}

static void skeleton_editor_selects_cleared(void)
{
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &s_selects, .val = 0, .bytes = sizeof(s_selects));
}

// Separate of Spine for the bones in animate mode. With the check Translate, Scale or Shear
// on, the keys of that tool hold X and Y apart, for the active animation alone. A press changes the keys that each
// selected bone has, as one step of undo (dopesheet_separate.c). The check Alpha of a `slot` does the same for its
// color and its alpha.
//
// The keys of X and of Y in the text say that a bone has Separate on. A bone with no key of the tool has no such place
// in the text. The editor then holds the check, up to a change of the animation or of the file

static R2dSkeletonSeparate s_separate;

static void skeleton_editor_separate_cleared(void)
{
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &s_separate, .val = 0, .bytes = sizeof(s_separate));
}

static void skeleton_editor_separate_read(const Reddo2dSkeleton *skeleton, unsigned int animation)
{
    const R2dSkeletonSeparate before = s_separate;
    EMBED_CALL(r2d_skeleton_separate.followed, R2dSkeletonSeparateCfg, .skeleton_read = skeleton,
               .animation = animation, .before_read = &before, .after_out = &s_separate);
}

static unsigned int skeleton_editor_separate_tools(unsigned int bone)
{
    return (bone < REDDO2D_BONES) ? s_separate.tools[bone] : 0u;
}

static int skeleton_editor_separate_faded(unsigned int slot)
{
    return (slot < REDDO2D_SLOTS) && (s_separate.faded[slot] != 0u);
}

static const unsigned int *skeleton_editor_separate_slots(void)
{
    return s_separate.faded;
}

// A press on a check: the `slot` of Alpha, REDDO2D_NONE for a check of a tool. Then come the tool, the bones that it
// changes, and 1 to hold the two parts apart. Last comes 1 where a key of the take changed
typedef struct
{
    unsigned int slot;
    unsigned int tool;
    unsigned long long picks[REDDO2D_POSE_BONE_WORDS];
    unsigned int separate;
    int changed;
} SeparatePress;

// the take of the body of the active animation of `skeleton`, with the keys of each bone of the press changed
static void separate_skeleton_used(const Reddo2dSkeleton *skeleton, void *context)
{
    const EachTextLengthCfg *const text = (const EachTextLengthCfg *)context;
    SeparatePress *const press = (SeparatePress *)text->context;
    R2dSkeletonTake *const take = skeleton_editor_keys_take();
    skeleton_editor_keys_body_taken(skeleton, context);
    const unsigned int animation = skeleton_editor_animation_found(skeleton);
    press->changed = (take->fps > 0.0) && (animation != REDDO2D_NONE) &&
                     EMBED_CALL(r2d_skeleton_take.separated, R2dSkeletonTakeCfg, .take = take, .skeleton = skeleton,
                                .animation = animation, .bones_read = press->picks, .tool = press->tool,
                                .slot = press->slot, .separate = press->separate, .owner = g_skeleton_owner);
}

// the skeleton of the text of the view read, and its keys changed. The read gives the text on to the use, which only
// reads it
static void separate_text_read(const EachTextLengthCfg *args)
{
    // the context of the read is not const, and the use reads the text through it and writes nothing
    (void)EMBED_CALL(r2d_skeleton_run.read, R2dSkeletonRunCfg, .text = args->text, .length = args->length,
                     .use = separate_skeleton_used, .context = (void *)args, .owner = g_skeleton_owner);
}

// The keys of the press changed in the text, as one step of undo. 1 where the text changed
static int separate_written(SeparatePress *press)
{
    R2dSkeletonTake *const take = skeleton_editor_keys_take();
    take->count = 0u;
    take->fps = 0.0;
    (void)EMBED_CALL(document_key.text_each, DocumentKeyCfg, .key = s_skeleton_editor.key, .each = separate_text_read,
                     .context = press);
    return press->changed && skeleton_editor_keys_placed_written(VIEW_DRAG_NONE);
}

int r2d_skeleton_slot_separated(const R2dSkeletonEditorCfg *args)
{
    (void)args;
    const unsigned int slot = s_skeleton_editor.slot_picked;
    if ((slot >= REDDO2D_SLOTS) || !skeleton_editor_inherit_animates())
    {
        return 0;
    }
    SeparatePress press = {.slot = slot, .separate = (s_separate.faded[slot] == 0u) ? 1u : 0u};
    const int written = separate_written(&press);
    // a write that the view refuses leaves the check as it was
    s_separate.faded[slot] = (written || !press.changed) ? press.separate : s_separate.faded[slot];
    return written;
}

int r2d_skeleton_bone_keys_separated(const R2dSkeletonEditorCfg *args)
{
    const unsigned int lead = skeleton_editor_bone_lead();
    if ((lead == REDDO2D_NONE) || (args->tool == REDDO2D_TOOL_ROTATE) || (args->tool >= REDDO2D_TOOLS) ||
        !skeleton_editor_inherit_animates())
    {
        return 0;
    }
    const unsigned int bit = 1u << args->tool;
    SeparatePress press = {
        .slot = REDDO2D_NONE, .tool = args->tool, .separate = ((s_separate.tools[lead] & bit) == 0u) ? 1u : 0u};
    for (unsigned int bone = 0u; bone < skeleton_editor_bone_count(); bone += 1u)
    {
        const int takes = (bone == lead) || skeleton_editor_bone_picked(bone);
        // a truth is 1 or 0
        press.picks[bone / 64u] |= (unsigned long long)takes << (bone % 64u);
    }
    const int written = separate_written(&press);
    // a write that the view refuses leaves each check as it was
    if (written || !press.changed)
    {
        const R2dSkeletonSeparate before = s_separate;
        EMBED_CALL(r2d_skeleton_separate.turned, R2dSkeletonSeparateCfg, .before_read = &before,
                   .picks_read = press.picks, .tool = press.tool, .separate = press.separate, .after_out = &s_separate);
    }
    return written;
}

// The sequence of the selected region, mesh or linked mesh, as the properties of Spine give
// it. Setup mode has the check Sequence, the field of the range of the numbers, and Frame. The check finds the numbered
// images in the art. The path then has no number, and it takes the number of the frame on show back as the check goes
// off.
//
// Animate mode has the key button next to the range, the seven modes, FPS and Frame. The values are those of the key
// at or before the frame on show. Frame is the place in the sequence there, and a new key goes on from it. A change
// waits for its key as a change of a constraint does. Auto Key keys it at once, and K keys it with the others.
//
// The rows are rows of the properties of a constraint (skeleton_editor.c), which gives them to the view

// the marks of what the last read of the selected attachment saw
#define SEQUENCE_MARKS 7u

_Static_assert(R2D_SKELETON_SEQUENCE_ROWS <= R2D_SKELETON_CONSTRAINT_ROWS,
               "skeleton_editor.c: the rows fit the record on show");

// the modes of each of the two rows, as Spine names them
static const char *const s_sequence_modes[2][R2D_SKELETON_CONSTRAINT_CHOICES] = {
    {"Hold", "Once", "Loop", "Pingpong"}, {"Once reverse", "Loop reverse", "Pingpong reverse", NULL}};
_Static_assert((REDDO2D_SEQUENCE_HOLD == 0u) && (REDDO2D_SEQUENCE_PINGPONG == 3u) &&
                   (REDDO2D_SEQUENCE_ONCE_REVERSE == R2D_SKELETON_CONSTRAINT_CHOICES) &&
                   (REDDO2D_SEQUENCE_PINGPONG_REVERSE == 6u),
               "skeleton_editor.c: the modes go by the places of their words");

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

static SkeletonSequence s_sequence;

// the selected attachment of `skeleton` into the read `context`
static void sequence_read(const Reddo2dSkeleton *skeleton, void *context)
{
    const unsigned int animation =
        skeleton_editor_inherit_animates() ? skeleton_editor_animation_found(skeleton) : REDDO2D_NONE;
    EMBED_CALL(r2d_skeleton_sequence.read, R2dSkeletonSequenceCfg, .skeleton = skeleton, .animation = animation,
               .place = skeleton_editor_place(), .frames = skeleton_editor_frames(), .changed_read = s_sequence.changed,
               .changes_read = s_sequence.change, .read_out = (R2dSkeletonSequenceRead *)context);
}

// 1 where the properties of the sequence are those of animate mode
static int sequence_animates(void)
{
    return s_skeleton_editor.mode == R2D_SKELETON_EDITOR_ANIMATE;
}

static int skeleton_editor_sequence_held(void)
{
    return EMBED_CALL(r2d_skeleton_bits.any, R2dSkeletonBitsCfg, .bits_read = s_sequence.changed,
                      .words = R2D_SKELETON_DEFORM_WORDS);
}

static void skeleton_editor_sequence_cleared(void)
{
    EMBED_CALL(memor.set, MemoriaCfg, .dst = s_sequence.changed, .val = 0, .bytes = sizeof(s_sequence.changed));
    EMBED_CALL(memor.set, MemoriaCfg, .dst = s_sequence.keying, .val = 0, .bytes = sizeof(s_sequence.keying));
    s_sequence.serial += 1ULL;
}

static void skeleton_editor_sequence_keying(void)
{
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = s_sequence.keying, .src = s_sequence.changed,
               .bytes = sizeof(s_sequence.keying));
}

static void skeleton_editor_sequence_keyed(int written)
{
    EMBED_CALL(r2d_skeleton_bits.keyed, R2dSkeletonBitsCfg, .bits = s_sequence.changed, .keying = s_sequence.keying,
               .words = R2D_SKELETON_DEFORM_WORDS, .written = written);
    s_sequence.serial += 1ULL;
}

static void skeleton_editor_sequence_posed(Reddo2dPose *pose)
{
    EMBED_CALL(r2d_skeleton_sequence.posed, R2dSkeletonSequenceCfg, .pose = pose, .changed_read = s_sequence.changed,
               .changes_read = s_sequence.change);
}

static int skeleton_editor_sequence_put(const R2dSkeletonKeyPutCfg *put)
{
    R2dSkeletonKeyPutCfg own = *put;
    own.bits_read = s_sequence.keying;
    own.sequences = s_sequence.change;
    return r2d_skeleton_key_put.sequences(&own);
}

// The selected attachment read again where a mark of the last read is new, as the properties of a constraint do
static void sequence_followed(void)
{
    const SkeletonEditor *const editor = &s_skeleton_editor;
    DocumentMarks marks;
    const int held = skeleton_editor_attachment_held() && (editor->constraint_picked == REDDO2D_NONE);
    const unsigned int row_line = held ? editor->tree[editor->attachment_row].line : 0u;
    const int placed = (editor->key[0] != '\0') && document_marks(editor->key, &marks);
    const unsigned long long seen[SEQUENCE_MARKS] = {placed ? marks.serial : 0ULL,
                                                     editor->mode,
                                                     skeleton_editor_place(),
                                                     row_line,
                                                     s_sequence.serial,
                                                     s_skins.serial,
                                                     editor->span.frames};
    // a play shows a new frame each few milliseconds, and the properties follow it as it stops
    const int plays = editor->playing && (row_line == s_sequence.read.row_line);
    if (plays ||
        (EMBED_CALL(memor.cmp, MemoriaCfg, .src = seen, .other = s_sequence.marks, .bytes = sizeof(seen)) == 0))
    {
        return;
    }
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = s_sequence.marks, .src = seen, .bytes = sizeof(seen));
    R2dSkeletonSequenceRead *const read = &s_sequence.read;
    *read = (R2dSkeletonSequenceRead){.row_line = row_line, .keyer = REDDO2D_NONE};
    s_sequence.row_count = 0u;
    if (placed && (row_line != 0u))
    {
        skeleton_editor_text_used(editor->key, sequence_read, read, NULL);
    }
    s_sequence.row_count = EMBED_CALL(r2d_skeleton_sequence.rows, R2dSkeletonSequenceCfg, .read = read,
                                      .animates = sequence_animates(), .rows_out = s_sequence.rows);
    for (unsigned int at = 0u; at < s_sequence.row_count; at += 1u)
    {
        EMBED_CALL(r2d_skeleton_sequence.text, R2dSkeletonSequenceCfg, .read = read, .animates = sequence_animates(),
                   .row = s_sequence.rows[at], .text_out = s_sequence.texts[at]);
    }
}

// 1 where the row `row` takes no change now. The check and the range belong to setup mode
static int sequence_locked(unsigned int row)
{
    const int setup = s_skeleton_editor.mode == R2D_SKELETON_EDITOR_SETUP;
    return !setup && ((row <= R2D_SKELETON_SEQUENCE_RANGE) || !skeleton_editor_inherit_animates());
}

static int skeleton_editor_sequence_offered(void)
{
    sequence_followed();
    return s_sequence.row_count != 0u;
}

static void skeleton_editor_sequence_shown(R2dSkeletonConstraintShown *shown_out)
{
    // the labels of the rows, and those that stand beside the row before them
    static const char *const s_labels[R2D_SKELETON_SEQUENCE_ROWS] = {"Sequence", "", "", "", "FPS", "Frame"};
    static const unsigned int s_types[R2D_SKELETON_SEQUENCE_ROWS] = {
        R2D_SKELETON_CONSTRAINT_CHECK, R2D_SKELETON_CONSTRAINT_NUMBER, R2D_SKELETON_CONSTRAINT_WORDS,
        R2D_SKELETON_CONSTRAINT_WORDS, R2D_SKELETON_CONSTRAINT_NUMBER, R2D_SKELETON_CONSTRAINT_NUMBER};
    const R2dSkeletonSequenceRead *const read = &s_sequence.read;
    const int animates = skeleton_editor_inherit_animates() && (read->keyer != REDDO2D_NONE);
    const unsigned int keyed = read->keyed ? R2D_SKELETON_EDITOR_KEY_KEYED : R2D_SKELETON_EDITOR_KEY_NONE;
    const unsigned int state = EMBED_CALL(r2d_skeleton_bits.held, R2dSkeletonBitsCfg, .bits_read = s_sequence.changed,
                                          .words = R2D_SKELETON_DEFORM_WORDS, .at = read->keyer)
                                   ? R2D_SKELETON_EDITOR_KEY_CHANGED
                                   : keyed;
    // the read holds the mode below 7
    const unsigned int mode = (unsigned int)read->amounts[REDDO2D_SEQUENCE_MODE];
    *shown_out = (R2dSkeletonConstraintShown){.rows = s_sequence.row_count};
    for (unsigned int at = 0u; at < s_sequence.row_count; at += 1u)
    {
        const unsigned int row = s_sequence.rows[at];
        const int worded = s_types[row] == R2D_SKELETON_CONSTRAINT_WORDS;
        const unsigned int first = (row == R2D_SKELETON_SEQUENCE_REVERSES) ? R2D_SKELETON_CONSTRAINT_CHOICES : 0u;
        // a mode of the other row lights no word
        const unsigned int word = (mode >= first) ? (mode - first) : R2D_SKELETON_CONSTRAINT_CHOICES;
        shown_out->row[at] = (R2dSkeletonConstraintRow){
            .label = s_labels[row],
            .type = s_types[row],
            .text = s_sequence.texts[at],
            .lit = worded ? word : (unsigned int)(read->sequence.count != 0u),
            .state = ((row == R2D_SKELETON_SEQUENCE_RANGE) && animates) ? state : R2D_SKELETON_EDITOR_KEY_OFF,
            .locked = sequence_locked(row),
            .beside = (row == R2D_SKELETON_SEQUENCE_RANGE) ||
                      ((row == R2D_SKELETON_SEQUENCE_FRAME) && (s_sequence.rows[at - 1u] == R2D_SKELETON_SEQUENCE_FPS)),
            .words = worded ? s_sequence_modes[(row == R2D_SKELETON_SEQUENCE_REVERSES) ? 1u : 0u] : NULL};
    }
}

static const char *skeleton_editor_sequence_text(unsigned int at)
{
    const unsigned int row = (at < s_sequence.row_count) ? s_sequence.rows[at] : R2D_SKELETON_SEQUENCE_CHECK;
    const int numbered = (row == R2D_SKELETON_SEQUENCE_RANGE) || (row == R2D_SKELETON_SEQUENCE_FPS) ||
                         (row == R2D_SKELETON_SEQUENCE_FRAME);
    return (numbered && !sequence_locked(row)) ? s_sequence.texts[at] : NULL;
}

// the write `write` put into the text of the selected attachment as one step of undo. 1 where the text changed
static int sequence_written(R2dSkeletonSequenceWrite *write)
{
    write->line = s_sequence.read.row_line;
    write->run.drag = VIEW_DRAG_NONE;
    return skeleton_editor_run_stayed(s_skeleton_editor.key, &write->run, r2d_skeleton_sequence_made, write);
}

// The check Sequence turned. On, the art gives the range. Off, the path takes the number of the setup frame back, and
// the keys of the sequence go. 1 where the text changed
static int sequence_turned(void)
{
    const R2dSkeletonSequenceRead *const read = &s_sequence.read;
    if (read->sequence.count == 0u)
    {
        char folder[PATH_MAX_LEN];
        skeleton_editor_folder(folder);
        R2dSkeletonSequenceWrite found = {.finds = 1, .folder = folder};
        return sequence_written(&found);
    }
    char path[REDDO2D_CHAIN_BYTES];
    R2dSkeletonSequenceWrite none = {.path = path};
    return EMBED_CALL(r2d_skeleton_sequence.path, R2dSkeletonSequenceCfg, .read = read, .text_out = path) &&
           sequence_written(&none);
}

// the range at `text` given to the sequence. 1 where the text changed
static int sequence_ranged(const char *text, unsigned long long length)
{
    R2dSkeletonSequenceWrite write = {.path = NULL};
    return EMBED_CALL(r2d_skeleton_sequence.ranged, R2dSkeletonSequenceCfg, .read = &s_sequence.read, .text = text,
                      .length = length, .sequence_out = &write.sequence) &&
           sequence_written(&write);
}

// The value `value` for the value `amount` of a key of the selected attachment, as a change of the frame on show. It
// takes a key where Auto Key is on or `keys` is 1. 1 where the text changed
static int sequence_changed(unsigned int amount, double value, int keys)
{
    SkeletonEditor *const editor = &s_skeleton_editor;
    const R2dSkeletonSequenceRead *const read = &s_sequence.read;
    if (!skeleton_editor_inherit_animates() || (read->keyer >= REDDO2D_ATTACHMENTS))
    {
        return 0;
    }
    EMBED_CALL(r2d_skeleton_sequence.amounts, R2dSkeletonSequenceCfg, .read = read, .row = amount, .number = value,
               .amounts_out = s_sequence.change[read->keyer]);
    const unsigned long long bit = 1ULL << (read->keyer % 64u);
    // a change of another frame went with that frame
    editor->change_at = skeleton_editor_place();
    s_sequence.changed[read->keyer / 64u] |= bit;
    s_sequence.serial += 1ULL;
    if (keys || (editor->auto_key != 0))
    {
        s_sequence.keying[read->keyer / 64u] |= bit;
        return skeleton_editor_visible_key(VIEW_DRAG_NONE);
    }
    skeleton_editor_frame_read();
    return 0;
}

// the number of the row `row` on show, FPS or Frame
static double sequence_number_held(unsigned int row)
{
    return EMBED_CALL(r2d_skeleton_sequence.number, R2dSkeletonSequenceCfg, .read = &s_sequence.read,
                      .animates = sequence_animates(), .row = row);
}

// The number `number` for FPS or for Frame, the row `row`, inside its bounds. 1 where the text changed
static int sequence_number_given(unsigned int row, double number)
{
    const R2dSkeletonSequenceRead *const read = &s_sequence.read;
    const double kept =
        EMBED_CALL(r2d_skeleton_sequence.ended, R2dSkeletonSequenceCfg, .read = read, .row = row, .number = number);
    if (kept == sequence_number_held(row))
    {
        return 0;
    }
    if (row == R2D_SKELETON_SEQUENCE_FPS)
    {
        return sequence_changed(REDDO2D_SEQUENCE_DELAY, 1.0 / kept, 0);
    }
    if (sequence_animates())
    {
        return sequence_changed(REDDO2D_SEQUENCE_INDEX, kept, 0);
    }
    R2dSkeletonSequenceWrite write = {.sequence = read->sequence};
    // the bounds keep the frame a whole number under REDDO2D_SEQUENCE_IMAGES
    write.sequence.setup = (unsigned int)kept;
    return sequence_written(&write);
}

static int skeleton_editor_sequence_typed(unsigned int at, const char *text, unsigned long long length)
{
    if (skeleton_editor_sequence_text(at) == NULL)
    {
        return 0;
    }
    const unsigned int row = s_sequence.rows[at];
    char act = '=';
    float operand = 0.0f;
    if (row == R2D_SKELETON_SEQUENCE_RANGE)
    {
        return sequence_ranged(text, length);
    }
    // a number of a row is far inside the range of a float
    return EMBED_CALL(r2d_skeleton_number.read, R2dSkeletonNumberCfg, .text = text, .length = length, .act_out = &act,
                      .number_out = &operand) &&
           sequence_number_given(row,
                                 (double)EMBED_CALL(r2d_skeleton_number.acted, R2dSkeletonNumberCfg, .act = act,
                                                    .number = (float)sequence_number_held(row), .operand = operand));
}

static int skeleton_editor_sequence_stepped(unsigned int at, float steps)
{
    if ((skeleton_editor_sequence_text(at) == NULL) || (s_sequence.rows[at] == R2D_SKELETON_SEQUENCE_RANGE))
    {
        return 0;
    }
    const unsigned int row = s_sequence.rows[at];
    // a step of a frame is a whole one, also a fine step
    const double whole = (steps > 0.0f) ? 1.0 : -1.0;
    return sequence_number_given(row, sequence_number_held(row) +
                                          ((row == R2D_SKELETON_SEQUENCE_FPS) ? (double)steps : whole));
}

static int skeleton_editor_sequence_pressed(unsigned int at, unsigned int word)
{
    const unsigned int row = (at < s_sequence.row_count) ? s_sequence.rows[at] : R2D_SKELETON_SEQUENCE_RANGE;
    if (sequence_locked(row))
    {
        return 0;
    }
    if (row == R2D_SKELETON_SEQUENCE_CHECK)
    {
        return sequence_turned();
    }
    const int modes = (row == R2D_SKELETON_SEQUENCE_MODES) || (row == R2D_SKELETON_SEQUENCE_REVERSES);
    const unsigned int first = (row == R2D_SKELETON_SEQUENCE_REVERSES) ? R2D_SKELETON_CONSTRAINT_CHOICES : 0u;
    const double mode = (double)(first + word);
    return modes && (word < R2D_SKELETON_CONSTRAINT_CHOICES) &&
           (s_sequence_modes[(row == R2D_SKELETON_SEQUENCE_REVERSES) ? 1u : 0u][word] != NULL) &&
           (mode != s_sequence.read.amounts[REDDO2D_SEQUENCE_MODE]) && sequence_changed(REDDO2D_SEQUENCE_MODE, mode, 0);
}

static int skeleton_editor_sequence_key(unsigned int at)
{
    const R2dSkeletonSequenceRead *const read = &s_sequence.read;
    return (at < s_sequence.row_count) && (s_sequence.rows[at] == R2D_SKELETON_SEQUENCE_RANGE) &&
           sequence_changed(REDDO2D_SEQUENCE_MODE, read->amounts[REDDO2D_SEQUENCE_MODE], 1);
}

// Closed and Constant Speed of Spine, which turn the keys `closed` and `constantSpeed`
// of the statement of the selected path. The block of the path takes the new key in its first line as one replace

// the keys of the statement of a path that Closed and Constant Speed turn, in the order of R2D_SKELETON_SHAPE_*
static const char *const s_shape_keys[R2D_SKELETON_SHAPE_KEYS] = {"closed", "constantSpeed"};
static const unsigned int s_shape_values[R2D_SKELETON_SHAPE_KEYS] = {REDDO2D_ATTACHMENT_CLOSED,
                                                                     REDDO2D_ATTACHMENT_CONSTANT_SPEED};

static void skeleton_editor_vertices_keyed_put(const R2dSkeletonVertexRead *read, const Reddo2dSkeleton *skeleton,
                                               const Reddo2dEditVertices *made, unsigned int line, unsigned int key)
{
    if (key >= R2D_SKELETON_SHAPE_KEYS)
    {
        return;
    }
    const unsigned int values[R2D_SKELETON_SHAPE_KEYS] = {made->closed, made->constant};
    const Reddo2dEditCfg head = {.key_word = s_shape_keys[key], .value_word = (values[key] != 0u) ? "true" : "false"};
    if (!EMBED_CALL(r2d_skeleton_vertex_text.put, R2dSkeletonVertexTextCfg, .read = read, .skeleton_read = skeleton,
                    .vertices_read = made, .line = line, .head = reddo2d_edit.attachment_keyed, .values_read = &head,
                    .write_out = &s_vertex_write))
    {
        return;
    }
    // the strip shows the new value before the next bake of the text
    unsigned int *const shown[R2D_SKELETON_SHAPE_KEYS] = {&s_skeleton_editor.shape_closed,
                                                          &s_skeleton_editor.shape_constant};
    *shown[key] = values[key];
}

// The block of the selected path written again with the key of the read turned. A path whose speed is not constant
// takes its `lengths` again, as Spine measures them with the new key. The selection keeps the new value
static void vertices_keyed(const Reddo2dSkeleton *skeleton, void *context)
{
    const R2dSkeletonVertexRead *const read = (const R2dSkeletonVertexRead *)context;
    Reddo2dPose *const pose = skeleton_editor_pose_made(skeleton);
    if (pose == NULL)
    {
        return;
    }
    const unsigned int at = skeleton_editor_vertices_shown(skeleton, pose);
    Reddo2dEditVertices *const made = skeleton_editor_vertices_made();
    const int taken = (at != REDDO2D_NONE) && (skeleton->attachments[at].type == REDDO2D_ATTACHMENT_PATH) &&
                      EMBED_CALL(reddo2d_edit.vertices_taken, Reddo2dEditCfg, .pose_read = pose,
                                 .slot = s_skeleton_editor.shape - 1u, .vertices_out = made);
    g_platform_guard->buf_release(pose, g_skeleton_owner);
    if (!taken)
    {
        return;
    }
    const Reddo2dAttachment *const attachment = &skeleton->attachments[at];
    const int on = attachment->value[s_shape_values[read->at]] != 0.0;
    unsigned int *const values[R2D_SKELETON_SHAPE_KEYS] = {&made->closed, &made->constant};
    *values[read->at] = on ? 0u : 1u;
    skeleton_editor_vertices_keyed_put(read, skeleton, made, attachment->line, read->at);
}

int r2d_skeleton_vertices_keyed(const R2dSkeletonEditorCfg *args)
{
    if (args->at >= R2D_SKELETON_SHAPE_KEYS)
    {
        return 0;
    }
    R2dSkeletonVertexRead read = {.use = vertices_keyed, .at = args->at};
    skeleton_editor_vertices_write_emptied();
    skeleton_editor_vertices_each(args->key, &read);
    return skeleton_editor_vertices_replaced(args->key, VIEW_DRAG_NONE);
}

// The Dopesheet of the skeleton editor. It reads the text of the view on show at each new
// sheet, at each pick of an animation and mode, and at each expand. The rows and keys go first into temporary cells at
// the bounds of the editor. Then each goes into the tables of the editor with the names that it shows, and the cells go
// back. The same read of the text makes the rows of the Graph (skeleton_editor.c).
//
// The expanded records stay as their whole names. A record thus keeps its state where the text moves it. Each read
// also keeps a mark of each key of a bone, for the key buttons

// The places of the expanded records in the tables of `skeleton` into `places`, sorted. The answer is their
// count. A name that the text no longer declares has no place, and the next place takes its room
static unsigned int sheet_places_found(const Reddo2dSkeleton *skeleton, unsigned int *places)
{
    const SkeletonEditor *const editor = &s_skeleton_editor;
    unsigned int count = 0u;
    for (unsigned int at = 0u; at < editor->expansions; at += 1u)
    {
        const unsigned int place = EMBED_CALL(reddo2d_skeleton.found, Reddo2dSkeletonCfg, .skeleton_read = skeleton,
                                              .name = editor->expanded[at]);
        places[count] = place;
        // the search finds a name or not, and so it adds 1 or 0
        count += (unsigned int)(place != REDDO2D_NONE);
    }
    unsigned int scratch[R2D_SKELETON_EDITOR_EXPANDED];
    if (count > 1u)
    {
        (void)EMBED_CALL(memor.sort, MemoriaCfg, .dst = places, .bytes = sizeof(unsigned int), .scratch = scratch,
                         .count = count, .order = r2d_skeleton_sorted.line_order);
    }
    return count;
}

static unsigned int skeleton_editor_animation_found(const Reddo2dSkeleton *skeleton)
{
    return EMBED_CALL(reddo2d_skeleton_line.named, Reddo2dSkeletonLineCfg, .skeleton_read = skeleton,
                      .kind = REDDO2D_SKELETON_ANIMATION, .name = s_skeleton_editor.span.name);
}

// Each row and key that the Dopesheet gives into the tables of the editor, with the names that each row shows
static void sheet_rows_put(const Reddo2dSkeleton *skeleton, unsigned int animation, const Reddo2dDopesheetRow *rows,
                           unsigned int rows_count, const Reddo2dDopesheetKey *keys, unsigned int keys_count)
{
    SkeletonEditor *const editor = &s_skeleton_editor;
    EMBED_CALL(r2d_skeleton_sheet_row.made, R2dSkeletonSheetRowCfg, .skeleton_read = skeleton, .animation = animation,
               .rows_read = rows, .count = rows_count, .rows_out = editor->sheet);
    EMBED_CALL(r2d_skeleton_sheet_row.keyed, R2dSkeletonSheetRowCfg, .keys_read = keys, .count = keys_count,
               .lines_read = editor->selection, .lines = editor->selections, .keys_out = editor->keys);
    editor->sheet_rows = rows_count;
    editor->key_count = keys_count;
}

// 1 where the sorted marks of the keys hold `mark`, from a binary search, else 0
static int skeleton_editor_mark_held(unsigned long long mark)
{
    const SkeletonEditor *const editor = &s_skeleton_editor;
    return EMBED_CALL(r2d_skeleton_sorted.held, R2dSkeletonSortedCfg, .src = editor->marks, .count = editor->mark_count,
                      .bytes = sizeof(editor->marks[0]), .name = mark, .wide = 1);
}

// the marks and the names of the keys of the animation `animation` of `skeleton` into the tables of the editor
static void sheet_marks_put(const Reddo2dSkeleton *skeleton, unsigned int animation)
{
    SkeletonEditor *const editor = &s_skeleton_editor;
    editor->mark_count =
        EMBED_CALL(r2d_skeleton_key_mark.made, R2dSkeletonKeyMarkCfg, .skeleton_read = skeleton, .animation = animation,
                   .room = R2D_SKELETON_EDITOR_SHEET_KEYS, .marks_out = editor->marks, .names_out = editor->names,
                   .names_count_out = &editor->name_count, .owner = g_skeleton_owner);
}

// The Dopesheet of the active animation of `skeleton` into temporary cells at the bounds of the editor, then into the
// tables of the editor. A full table keeps the rows and the keys that fit
static void sheet_rows_made(const Reddo2dSkeleton *skeleton, void *context)
{
    (void)context;
    skeleton_editor_graph_made(skeleton);
    skeleton_editor_sync_found(skeleton);
    const unsigned int animation = skeleton_editor_animation_found(skeleton);
    if (animation == REDDO2D_NONE)
    {
        return;
    }
    unsigned int places[R2D_SKELETON_EDITOR_EXPANDED];
    const unsigned int expansions = sheet_places_found(skeleton, places);
    skeleton_editor_sheet_target_found(skeleton);
    Reddo2dDopesheetRow *const rows = g_platform_guard->temporary_buf_alloc(
        (size_t)R2D_SKELETON_EDITOR_SHEET_ROWS * sizeof(Reddo2dDopesheetRow), g_skeleton_owner);
    Reddo2dDopesheetKey *const keys = g_platform_guard->temporary_buf_alloc(
        (size_t)R2D_SKELETON_EDITOR_SHEET_KEYS * sizeof(Reddo2dDopesheetKey), g_skeleton_owner);
    unsigned int rows_count = 0u;
    unsigned int keys_count = 0u;
    if ((rows != NULL) && (keys != NULL))
    {
        (void)EMBED_CALL(
            reddo2d_dopesheet.made, Reddo2dDopesheetCfg, .skeleton_read = skeleton, .animation = animation,
            .expanded = places, .expansions = expansions, .rows_out = rows, .rows_room = R2D_SKELETON_EDITOR_SHEET_ROWS,
            .keys_out = keys, .keys_room = R2D_SKELETON_EDITOR_SHEET_KEYS, .rows_count_out = &rows_count,
            .keys_count_out = &keys_count, .owner = g_skeleton_owner, .key_kept = skeleton_editor_sheet_key_kept);
        sheet_rows_put(skeleton, animation, rows, rows_count, keys, keys_count);
        sheet_marks_put(skeleton, animation);
        skeleton_editor_visible_keys(skeleton, animation);
        skeleton_editor_inherit_keys(skeleton, animation);
        skeleton_editor_drawn_keys(skeleton, animation);
        skeleton_editor_event_keys(skeleton, animation);
        skeleton_editor_separate_read(skeleton, animation);
    }
    if (keys != NULL)
    {
        g_platform_guard->buf_release(keys, g_skeleton_owner);
    }
    if (rows != NULL)
    {
        g_platform_guard->buf_release(rows, g_skeleton_owner);
    }
}

static void skeleton_editor_sheet_read(void)
{
    SkeletonEditor *const editor = &s_skeleton_editor;
    DocumentMarks marks;
    editor->serial = document_marks(editor->key, &marks) ? marks.serial : 0ULL;
    editor->sheet_rows = 0u;
    editor->key_count = 0u;
    editor->mark_count = 0u;
    editor->name_count = 0u;
    editor->graph_rows = 0u;
    editor->graph_key_count = 0u;
    editor->graph_point_count = 0u;
    if (editor->span.frames != 0u)
    {
        skeleton_editor_text_used(editor->key, sheet_rows_made, NULL, NULL);
    }
    editor->sheet_first = (editor->sheet_first < editor->sheet_rows) ? editor->sheet_first : 0u;
}

// the selected keys before an edit, sorted by name
static R2dSkeletonKeySelected s_sheet_selected[R2D_SKELETON_EDITOR_SHEET_KEYS];

// The selected keys into the selected keys before an edit. The answer is their count, 0 where the sort has no room
static unsigned int sheet_selected_named(void)
{
    const SkeletonEditor *const editor = &s_skeleton_editor;
    return EMBED_CALL(r2d_skeleton_key_mark.selected, R2dSkeletonKeyMarkCfg, .names_read = editor->names,
                      .names = editor->name_count, .lines_read = editor->selection, .lines = editor->selections,
                      .selected_out = s_sheet_selected, .owner = g_skeleton_owner);
}

static int skeleton_editor_line_named(unsigned int line)
{
    const SkeletonEditor *const editor = &s_skeleton_editor;
    return EMBED_CALL(r2d_skeleton_sorted.held, R2dSkeletonSortedCfg, .src = editor->names, .count = editor->name_count,
                      .bytes = sizeof(editor->names[0]), .name = line);
}

// The selection after an edit from the `count` selected keys before it, of `names` keys in all. A key with the name of
// a selected key stands selected at its new line. A selected key whose name no key has can keep its line. The edit
// must keep the count of keys, and a key must stand at that line
static void sheet_selected_found(unsigned int count, unsigned int names)
{
    SkeletonEditor *const editor = &s_skeleton_editor;
    editor->selections = EMBED_CALL(r2d_skeleton_key_mark.carried, R2dSkeletonKeyMarkCfg,
                                    .selected_out = s_sheet_selected, .count = count, .names_read = editor->names,
                                    .names = editor->name_count, .stays = names == editor->name_count,
                                    .lines_out = editor->selection, .room = R2D_SKELETON_EDITOR_SHEET_KEYS);
    skeleton_editor_selection_sorted();
}

static int skeleton_editor_sheet_followed(void)
{
    SkeletonEditor *const editor = &s_skeleton_editor;
    DocumentMarks marks;
    if ((editor->span.frames == 0u) || !document_marks(editor->key, &marks) || (marks.serial == editor->serial))
    {
        return 0;
    }
    // An edit of the text from outside the editor loses the changes that no key holds. The selection follows its keys
    // by their names
    const unsigned int selected = sheet_selected_named();
    const unsigned int names = editor->name_count;
    skeleton_editor_changes_cleared();
    skeleton_editor_sheet_read();
    sheet_selected_found(selected, names);
    skeleton_editor_frame_read();
    return 1;
}

int r2d_skeleton_sheet_framed(const R2dSkeletonEditorCfg *args)
{
    SkeletonEditor *const editor = &s_skeleton_editor;
    if ((editor->mode != R2D_SKELETON_EDITOR_ANIMATE) || (editor->span.frames == 0u))
    {
        return 0;
    }
    position_put(args->at, args->part);
    return 1;
}

void r2d_skeleton_sheet_expanded(const R2dSkeletonEditorCfg *args)
{
    SkeletonEditor *const editor = &s_skeleton_editor;
    if ((args->at >= editor->sheet_rows) || (editor->sheet[args->at].expands == 0u))
    {
        return;
    }
    const char *const record = editor->sheet[args->at].record;
    unsigned int found = R2D_SKELETON_EDITOR_EXPANDED;
    for (unsigned int at = 0u; at < editor->expansions; at += 1u)
    {
        found = EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = editor->expanded[at], .other = record,
                           .cap = REDDO2D_CHAIN_BYTES)
                    ? at
                    : found;
    }
    if (found != R2D_SKELETON_EDITOR_EXPANDED)
    {
        // the last name takes the place of the collapsed one, and the order of the names means nothing
        editor->expansions -= 1u;
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = editor->expanded[found], .src = editor->expanded[editor->expansions],
                   .bytes = REDDO2D_CHAIN_BYTES);
    }
    else if (editor->expansions < R2D_SKELETON_EDITOR_EXPANDED)
    {
        EMBED_CALL(cellul.copy, CatenaFinitaCfg, .dst = editor->expanded[editor->expansions], .src = record,
                   .cap = REDDO2D_CHAIN_BYTES);
        editor->expansions += 1u;
    }
    skeleton_editor_sheet_read();
}

void r2d_skeleton_sheet_scrolled(const R2dSkeletonEditorCfg *args)
{
    SkeletonEditor *const editor = &s_skeleton_editor;
    const unsigned int last = (editor->sheet_rows != 0u) ? (editor->sheet_rows - 1u) : 0u;
    editor->sheet_first = (args->at < last) ? args->at : last;
}

// The records that the Dopesheet shows, as Spine chooses its bone rows. The selection
// holds the record whose statement holds the cursor of the text, as a press on a bone selects it. A cursor on the
// statement of an animation selects no record. A cursor on another line keeps the selection, as a press on a key
// keeps the selection of Spine.
//
// Unlocked, the Dopesheet shows the record of the selection alone, or each record with no selection. Lock keeps the
// record on show while the selection changes. The filters of the Dopesheet leave out each key of a timeline whose
// curves the mask leaves out (skeleton_editor.c). While Sync is on, it shows the keys of the curves on show in
// the Graph alone (skeleton_editor.c). Shift and Offset of its bar each turn on or off here

// the place of the record on show while a read makes the rows, REDDO2D_NONE where each record shows
static unsigned int s_sheet_target = REDDO2D_NONE;

// the place of the record of the whole name `name` in `skeleton`, REDDO2D_NONE for an empty name or a lost record
static unsigned int sheet_record_found(const Reddo2dSkeleton *skeleton, const char *name)
{
    return (name[0] == '\0')
               ? REDDO2D_NONE
               : EMBED_CALL(reddo2d_skeleton.found, Reddo2dSkeletonCfg, .skeleton_read = skeleton, .name = name);
}

// the whole name of the record at the place `target` into `name`, empty for REDDO2D_NONE
static void sheet_record_put(const Reddo2dSkeleton *skeleton, unsigned int target, char *name)
{
    const Reddo2dDopesheetRow row = {REDDO2D_DOPESHEET_RECORD, target, REDDO2D_NONE, 0u, 0u, 0u, 0u};
    EMBED_CALL(cellul.copy, CatenaFinitaCfg, .dst = name,
               .src = (target != REDDO2D_NONE) ? EMBED_CALL(reddo2d_dopesheet.record, Reddo2dDopesheetCfg,
                                                            .skeleton_read = skeleton, .row = &row)
                                               : "",
               .cap = REDDO2D_CHAIN_BYTES);
}

static void skeleton_editor_sheet_target_found(const Reddo2dSkeleton *skeleton)
{
    SkeletonEditor *const editor = &s_skeleton_editor;
    const unsigned long long line = skeleton_editor_cursor_line();
    editor->sheet_line = line;
    const int animated = EMBED_CALL(reddo2d_skeleton_line.found, Reddo2dSkeletonLineCfg, .skeleton_read = skeleton,
                                    .kind = REDDO2D_SKELETON_ANIMATION, .line = line) != REDDO2D_NONE;
    const unsigned int statement =
        EMBED_CALL(reddo2d_skeleton_line.record, Reddo2dSkeletonLineCfg, .skeleton_read = skeleton, .line = line);
    const unsigned int kept = sheet_record_found(skeleton, editor->sheet_selected);
    const unsigned int selection = (statement != REDDO2D_NONE) ? statement : (animated ? REDDO2D_NONE : kept);
    const unsigned int target =
        editor->locked[R2D_SKELETON_EDITOR_DOPESHEET] ? sheet_record_found(skeleton, editor->sheet_record) : selection;
    sheet_record_put(skeleton, selection, editor->sheet_selected);
    editor->sheet_selected_kind = (selection != REDDO2D_NONE) ? REDDO2D_SKELETON_KIND(selection) : REDDO2D_NONE;
    sheet_record_put(skeleton, target, editor->sheet_record);
    s_sheet_target = target;
}

static int skeleton_editor_sheet_key_kept(const Reddo2dSkeleton *skeleton, const Reddo2dKey *key)
{
    const unsigned int target = key->target;
    const unsigned int timeline = key->timeline;
    const Reddo2dDopesheetRow row = {REDDO2D_DOPESHEET_TIMELINE, target, timeline, 0u, 0u, 0u, 0u};
    // The draw order is of all the slots, and its record shows with one of them or with Draw Order as the selection
    const int related =
        (timeline == REDDO2D_TIMELINE_DRAWORDER) && ((REDDO2D_SKELETON_KIND(s_sheet_target) == REDDO2D_SKELETON_SLOT) ||
                                                     (s_skeleton_editor.group_picked == REDDO2D_TREE_DRAW_ORDER));
    const int shown = ((s_sheet_target == REDDO2D_NONE) || (target == s_sheet_target) || related) &&
                      skeleton_editor_sync_kept(target, timeline) && skeleton_editor_active_kept(skeleton, key);
    return shown && (skeleton_editor_filter_passed(skeleton, &row, 0u, R2D_SKELETON_EDITOR_DOPESHEET) ||
                     skeleton_editor_filter_passed(skeleton, &row, 1u, R2D_SKELETON_EDITOR_DOPESHEET));
}

void r2d_skeleton_sheet_shift_turned(const R2dSkeletonEditorCfg *args)
{
    (void)args;
    s_skeleton_editor.sheet_shift = !s_skeleton_editor.sheet_shift;
}

void r2d_skeleton_sheet_offset_turned(const R2dSkeletonEditorCfg *args)
{
    (void)args;
    s_skeleton_editor.sheet_offset = !s_skeleton_editor.sheet_offset;
}

void r2d_skeleton_sheet_adjust_turned(const R2dSkeletonEditorCfg *args)
{
    (void)args;
    s_skeleton_editor.sheet_adjust = !s_skeleton_editor.sheet_adjust;
}

static int skeleton_editor_sheet_tracked(void)
{
    SkeletonEditor *const editor = &s_skeleton_editor;
    const unsigned long long line = skeleton_editor_cursor_line();
    // the marks of the keys on a timeline are those of the overview of the Dopesheet
    const int sheet = (editor->tab == R2D_SKELETON_EDITOR_DOPESHEET) || skeleton_editor_synced() ||
                      s_panes.pane[R2D_SKELETON_PANE_TIMELINE].open || s_panes.pane[R2D_SKELETON_PANE_AUDIO].open;
    if (!sheet || (editor->span.frames == 0u) || (line == editor->sheet_line))
    {
        return 0;
    }
    // a cursor on a key keeps the selection, and the rows stay as they are
    editor->sheet_line = line;
    // the line of a key of an animation is far inside an unsigned int
    if (skeleton_editor_line_named((unsigned int)line))
    {
        return 0;
    }
    skeleton_editor_sheet_read();
    return 1;
}

// The frames of the Dopesheet on show, as Spine navigates them. The view holds the
// column at its left edge and the count of columns across it. A count of 0 fits each frame and the end of the last. The
// view can show columns past the end of the animation too, where a press puts the place on show.
// Column c of the view holds the frame c.
//
// The wheel over the ruler zooms the columns round the pointer. A right drag pans the columns left and right, and the
// rows up and down. While Current is on, the columns follow the frame on show in a playback. While Sync is on, the
// frames of the plot of the Graph follow the columns. A zoom or a pan of the plot moves the columns

// the view of the Dopesheet, with the frames of its animation, for a call of skeleton_sheet_view.h
static R2dSkeletonSheetViewCfg sheet_view_read(void)
{
    const SkeletonEditor *const editor = &s_skeleton_editor;
    return (R2dSkeletonSheetViewCfg){.view = {.from = editor->sheet_view[0], .across = editor->sheet_view[1]},
                                     .frames = editor->span.frames,
                                     .most = R2D_SKELETON_FRAMES_MOST};
}

// the columns of `view` put on show
static void sheet_view_put(R2dSkeletonSheetView view)
{
    s_skeleton_editor.sheet_view[0] = view.from;
    s_skeleton_editor.sheet_view[1] = view.across;
}

static void skeleton_editor_sheet_viewed(float *from_out, float *across_out)
{
    const R2dSkeletonSheetViewCfg read = sheet_view_read();
    const R2dSkeletonSheetView shown = r2d_skeleton_sheet_view.shown(&read);
    *from_out = shown.from;
    *across_out = shown.across;
}

static void skeleton_editor_sheet_current_kept(void)
{
    SkeletonEditor *const editor = &s_skeleton_editor;
    R2dSkeletonSheetViewCfg read = sheet_view_read();
    // a frame of an animation is a few thousand at most, far inside the places of a float
    read.column = (float)editor->at;
    // the count of the columns stays, also where it is 0
    editor->sheet_view[0] =
        (editor->sheet_current ? r2d_skeleton_sheet_view.followed(&read) : r2d_skeleton_sheet_view.shown(&read)).from;
}

void r2d_skeleton_sheet_zoomed(const R2dSkeletonEditorCfg *args)
{
    R2dSkeletonSheetViewCfg read = sheet_view_read();
    read.column = args->x;
    read.turns = args->rows;
    sheet_view_put(r2d_skeleton_sheet_view.zoomed(&read));
}

// The timeline of Spine. A press on a ruler of frames holds a scrub, and each move of it puts the frame on show under
// the pointer. The Timeline pane has the columns of the Dopesheet

// What the press holds and its pane, and 1 where a scrub goes on from the first frame past the last one
typedef struct
{
    unsigned int hold;
    unsigned int pane;
    int loops;
} SkeletonTimeline;

static SkeletonTimeline s_timeline;

static R2dSkeletonTimelineShown skeleton_editor_timeline_shown(void)
{
    const R2dSkeletonSheetViewCfg read = sheet_view_read();
    return (R2dSkeletonTimelineShown){
        .hold = s_timeline.hold, .pane = s_timeline.pane, .share = r2d_skeleton_sheet_view.share(&read)};
}

static void skeleton_editor_timeline_released(void)
{
    s_timeline = (SkeletonTimeline){.hold = R2D_SKELETON_TIMELINE_FREE};
}

// The place of the column `column`, in parts of a frame. It is that of a whole frame, or with `fine` that of the
// pointer. Past the animation it is a place of the next turn where a scrub loops
static unsigned int timeline_place(float column, int fine)
{
    return EMBED_CALL(r2d_skeleton_sheet_view.place, R2dSkeletonSheetViewCfg, .column = column, .fine = fine,
                      .loops = s_timeline.loops, .frames = s_skeleton_editor.span.frames,
                      .most = R2D_SKELETON_FRAMES_MOST);
}

int r2d_skeleton_timeline_held(const R2dSkeletonEditorCfg *args)
{
    const SkeletonEditor *const editor = &s_skeleton_editor;
    const int scrubs = (args->at >= R2D_SKELETON_TIMELINE_SHEET) && (args->at <= R2D_SKELETON_TIMELINE_PANE);
    if ((editor->mode != R2D_SKELETON_EDITOR_ANIMATE) || (editor->span.frames == 0u))
    {
        return 0;
    }
    s_timeline.hold = args->at;
    s_timeline.pane = args->control;
    // the frames of an animation are a few thousand at most, far inside the places of a float
    s_timeline.loops = scrubs && editor->loop && (args->place < (float)editor->span.frames);
    const unsigned int place = timeline_place(args->place, args->on);
    return scrubs && EMBED_CALL(r2d_skeleton_sheet.framed, R2dSkeletonEditorCfg, .at = place / REDDO2D_DOPESHEET_PARTS,
                                .part = place % REDDO2D_DOPESHEET_PARTS);
}

int r2d_skeleton_timeline_scrubbed(const R2dSkeletonEditorCfg *args)
{
    const SkeletonEditor *const editor = &s_skeleton_editor;
    if ((s_timeline.hold == R2D_SKELETON_TIMELINE_FREE) || (editor->span.frames == 0u))
    {
        return 0;
    }
    const unsigned int place = timeline_place(args->place, args->on);
    // a move on the place on show keeps the changes that no key holds
    if (place != skeleton_editor_place())
    {
        (void)EMBED_CALL(r2d_skeleton_sheet.framed, R2dSkeletonEditorCfg, .at = place / REDDO2D_DOPESHEET_PARTS,
                         .part = place % REDDO2D_DOPESHEET_PARTS);
    }
    return 1;
}

void r2d_skeleton_timeline_slid(const R2dSkeletonEditorCfg *args)
{
    const SkeletonEditor *const editor = &s_skeleton_editor;
    if ((editor->mode != R2D_SKELETON_EDITOR_ANIMATE) || (editor->span.frames == 0u))
    {
        return;
    }
    s_timeline.hold = R2D_SKELETON_TIMELINE_SLIDES;
    s_timeline.pane = args->control;
    R2dSkeletonSheetViewCfg read = sheet_view_read();
    read.share = args->place;
    sheet_view_put(r2d_skeleton_sheet_view.slid(&read));
}

void r2d_skeleton_timeline_fitted(const R2dSkeletonEditorCfg *args)
{
    (void)args;
    const SkeletonEditor *const editor = &s_skeleton_editor;
    const R2dSkeletonSheetRow *const row = &editor->sheet[0];
    if ((editor->sheet_rows == 0u) || (row->kind != REDDO2D_DOPESHEET_OVERVIEW) || (row->keys == 0u))
    {
        return;
    }
    R2dSkeletonSheetViewCfg read = sheet_view_read();
    read.keys = &editor->keys[row->first];
    read.key_count = row->keys;
    sheet_view_put(r2d_skeleton_sheet_view.fitted(&read));
}

void r2d_skeleton_sheet_pan_held(const R2dSkeletonEditorCfg *args)
{
    SkeletonEditor *const editor = &s_skeleton_editor;
    skeleton_editor_sheet_viewed(&editor->sheet_held[0], &editor->sheet_held[1]);
    editor->sheet_pressed[0] = args->x;
    editor->sheet_pressed[1] = args->y;
    editor->sheet_first_held = editor->sheet_first;
    editor->sheet_hold = 1;
}

int r2d_skeleton_sheet_panned(const R2dSkeletonEditorCfg *args)
{
    SkeletonEditor *const editor = &s_skeleton_editor;
    if (!editor->sheet_hold)
    {
        return 0;
    }
    const float from = editor->sheet_held[0] - ((args->x - editor->sheet_pressed[0]) * editor->sheet_held[1]);
    R2dSkeletonSheetViewCfg read = sheet_view_read();
    read.view = (R2dSkeletonSheetView){.from = from, .across = editor->sheet_held[1]};
    editor->sheet_view[0] = r2d_skeleton_sheet_view.shown(&read).from;
    // a move of the pointer is a few hundred rows at most, far inside an int
    const int rows = (int)arith_round_f32(args->y - editor->sheet_pressed[1]);
    const long long first = (long long)editor->sheet_first_held - (long long)rows;
    // the first row lies between 0 and the last row, inside an unsigned int
    EMBED_CALL(r2d_skeleton_sheet.scrolled, R2dSkeletonEditorCfg, .at = (first < 0LL) ? 0u : (unsigned int)first);
    return 1;
}

void r2d_skeleton_sheet_current_turned(const R2dSkeletonEditorCfg *args)
{
    (void)args;
    SkeletonEditor *const editor = &s_skeleton_editor;
    editor->sheet_current = !editor->sheet_current;
}

void r2d_skeleton_sheet_setting_turned(const R2dSkeletonEditorCfg *args)
{
    if (args->at < R2D_SKELETON_SETTINGS)
    {
        s_skeleton_editor.sheet_turned ^= 1u << args->at;
    }
    // Each setting of the tree changes its rows. Hide viewport skin bones changes the active bones and the pose too
    if (args->at >= R2D_SKELETON_SETTING_SKIN_ATTACHMENTS)
    {
        skeleton_editor_tree_read();
    }
    // Sync changes the rows of the Dopesheet and whether the Graph has rows. The settings of the skins change the keys
    // that each of them shows
    if ((args->at == R2D_SKELETON_SETTING_SYNC) || (args->at == R2D_SKELETON_SETTING_SKIN_ATTACHMENTS) ||
        (args->at == R2D_SKELETON_SETTING_VIEWPORT_SKIN))
    {
        skeleton_editor_sheet_read();
    }
    if (args->at == R2D_SKELETON_SETTING_VIEWPORT_SKIN)
    {
        skeleton_editor_changes_followed();
    }
}

void r2d_skeleton_sheet_setting_set(const R2dSkeletonEditorCfg *args)
{
    if ((args->at < R2D_SKELETON_SETTINGS) && (skeleton_editor_setting_on(args->at) != (args->on != 0)))
    {
        r2d_skeleton_sheet_setting_turned(args);
    }
}

int r2d_skeleton_sheet_setting(const R2dSkeletonEditorCfg *args)
{
    return (args->at < R2D_SKELETON_SETTINGS) && skeleton_editor_setting_on(args->at);
}

static void skeleton_editor_sync_viewed(void)
{
    SkeletonEditor *const editor = &s_skeleton_editor;
    if (!skeleton_editor_synced() || (editor->plot[2] <= 0.0f))
    {
        return;
    }
    // where nothing moved the plot, it holds the copies of the last call. An exact compare thus finds a move
    const int moved = (editor->plot[0] != editor->synced_plot[0]) || (editor->plot[2] != editor->synced_plot[1]);
    if (moved)
    {
        // a frame of the plot stands in the middle of its column
        R2dSkeletonSheetViewCfg read = sheet_view_read();
        read.from = editor->plot[0] + 0.5f;
        read.across = editor->plot[2];
        sheet_view_put(r2d_skeleton_sheet_view.put(&read));
    }
    float from = 0.0f;
    float across = 0.0f;
    skeleton_editor_sheet_viewed(&from, &across);
    editor->plot[0] = from - 0.5f;
    editor->plot[2] = across;
    editor->synced_plot[0] = editor->plot[0];
    editor->synced_plot[1] = editor->plot[2];
}

static int skeleton_editor_setting_on(unsigned int at)
{
    return (((s_skeleton_editor.sheet_turned ^ R2D_SKELETON_SETTINGS_FIRST) >> at) & 1u) != 0u;
}

// The active skin of the skeleton editor, as Spine sets it. Each skin in the tree has a
// visibility dot, and the skin `default` has none. A press on the dot of a skin makes it the active skin. A press on
// the dot of the active skin leaves no skin active. The tree shows the attachments of the active skin under their
// placeholders.
//
// A press on the group Skins picks it, and New Skin then shows under the tree. New Skin puts the block of a new skin
// into the text (edit_skin.c), and the cursor goes to its statement. A press on a `slot` picks it, and New Skin
// Placeholder then shows. It puts a `placeholder` statement after the statement of the `slot`. A press on a skin picks
// it, and Duplicate then shows (skeleton_editor.c).
//
// The pose of the editor takes the active skin (pose.h). While a skin is active, the pose bake draws each frame on
// show in that skin, and its bones and outlines show (skeleton_editor.c)

static unsigned int skeleton_editor_skin_of(const Reddo2dSkeleton *skeleton)
{
    const unsigned int skin = s_skeleton_editor.skin;
    return (skin < skeleton->count.skins) ? skin : REDDO2D_NONE;
}

static int skeleton_editor_link_held(void)
{
    const SkeletonEditor *const editor = &s_skeleton_editor;
    return (editor->link_row < editor->rows) &&
           (skeleton_editor_cursor_line() == (unsigned long long)editor->tree[editor->link_row].line);
}

static unsigned int skeleton_editor_properties(void)
{
    const SkeletonEditor *const editor = &s_skeleton_editor;
    const int skinned = editor->skin != REDDO2D_NONE;
    // The selected attachment of the viewport shows its properties before each pick of the tree. A mesh and a region
    // show those of their row
    if ((editor->shape != 0u) && !skeleton_editor_mesh_shaped() && (editor->shape_type != REDDO2D_ATTACHMENT_REGION))
    {
        const unsigned int polygon = (editor->shape_type == REDDO2D_ATTACHMENT_CLIPPING)
                                         ? R2D_SKELETON_PROPERTIES_CLIPPING
                                         : R2D_SKELETON_PROPERTIES_BOUNDINGBOX;
        return (editor->shape_type == REDDO2D_ATTACHMENT_PATH) ? R2D_SKELETON_PROPERTIES_PATH : polygon;
    }
    // Add to Skin takes the active skin, and Remove the skins of the rows of the pick
    const int held = skeleton_editor_link_held();
    if (editor->group_picked == REDDO2D_TREE_SKINS)
    {
        return R2D_SKELETON_PROPERTIES_SKINS;
    }
    if (editor->group_picked == REDDO2D_TREE_EVENTS)
    {
        return R2D_SKELETON_PROPERTIES_EVENTS;
    }
    if (editor->group_picked == REDDO2D_TREE_ANIMATIONS)
    {
        return R2D_SKELETON_PROPERTIES_ANIMATIONS;
    }
    if (editor->group_picked == REDDO2D_TREE_CONSTRAINTS)
    {
        const int setup = editor->mode == R2D_SKELETON_EDITOR_SETUP;
        return setup ? R2D_SKELETON_PROPERTIES_CONSTRAINTS : R2D_SKELETON_PROPERTIES_NONE;
    }
    if (skeleton_editor_files_offered())
    {
        return R2D_SKELETON_PROPERTIES_FILES;
    }
    if (editor->file_row < editor->rows)
    {
        const int sound = editor->tree[editor->file_row].kind == REDDO2D_TREE_SOUND;
        return sound ? R2D_SKELETON_PROPERTIES_SOUND : R2D_SKELETON_PROPERTIES_NONE;
    }
    if (editor->event_picked != REDDO2D_NONE)
    {
        return R2D_SKELETON_PROPERTIES_NONE;
    }
    if (editor->slot_picked != REDDO2D_NONE)
    {
        return R2D_SKELETON_PROPERTIES_SLOT;
    }
    if (!editor->skin_adding && skeleton_editor_animation_led())
    {
        return R2D_SKELETON_PROPERTIES_ANIMATION;
    }
    // Add to Skin stays while its mode is on
    if ((editor->skin_row != REDDO2D_NONE) && !editor->skin_adding)
    {
        return R2D_SKELETON_PROPERTIES_SKIN;
    }
    if (!editor->skin_adding && skeleton_editor_parent_shown())
    {
        return R2D_SKELETON_PROPERTIES_ATTACHMENT;
    }
    if (!editor->skin_adding && (skeleton_editor_mesh_offered() != R2D_SKELETON_MESH_NONE))
    {
        return R2D_SKELETON_PROPERTIES_MESH;
    }
    if (skinned && (editor->skin_adding || (held && !editor->link_under)))
    {
        return R2D_SKELETON_PROPERTIES_LINK;
    }
    if (held && editor->link_under)
    {
        return R2D_SKELETON_PROPERTIES_UNLINK;
    }
    return skeleton_editor_new_offered() ? R2D_SKELETON_PROPERTIES_BONE : R2D_SKELETON_PROPERTIES_NONE;
}

static unsigned int skeleton_editor_picked_row(void)
{
    const SkeletonEditor *const editor = &s_skeleton_editor;
    if (editor->group_picked != REDDO2D_NONE)
    {
        return editor->group_row;
    }
    if (editor->file_row != REDDO2D_NONE)
    {
        return editor->file_row;
    }
    if (editor->event_picked != REDDO2D_NONE)
    {
        return editor->event_row;
    }
    if (editor->slot_picked != REDDO2D_NONE)
    {
        return editor->slot_row;
    }
    if (editor->skin_row != REDDO2D_NONE)
    {
        return editor->skin_row;
    }
    // a bone or a constraint under a skin lights its own row, and not the row of the record
    return (editor->link_under && skeleton_editor_link_held()) ? editor->link_row : REDDO2D_NONE;
}

static int skeleton_editor_skinned(void)
{
    return s_skeleton_editor.skin != REDDO2D_NONE;
}

// 1 where the row `row` of the tree is a skin with a visibility dot, which each skin but `default` has
static int skin_dotted(unsigned int row)
{
    const R2dSkeletonTreeRow *const held = &s_skeleton_editor.tree[row];
    return (held->kind == REDDO2D_TREE_SKIN) &&
           !EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = held->name, .other = "default", .cap = REDDO2D_CHAIN_BYTES);
}

// the rows, the Dopesheet and the frame read again after a change of the skins on show (skeleton_editor.c)
static void skins_changed(void);

// 1 where the row `row` is the active animation
static int animation_shown(unsigned int row)
{
    const SkeletonEditor *const editor = &s_skeleton_editor;
    return (editor->tree[row].kind == REDDO2D_TREE_ANIMATION) && (editor->span.frames != 0u) &&
           EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = editor->tree[row].name, .other = editor->span.name,
                      .cap = REDDO2D_CHAIN_BYTES);
}

int r2d_skeleton_animation_dotted(const R2dSkeletonEditorCfg *args)
{
    SkeletonEditor *const editor = &s_skeleton_editor;
    if ((args->at >= editor->rows) || (editor->tree[args->at].kind != REDDO2D_TREE_ANIMATION))
    {
        return 0;
    }
    if (!animation_shown(args->at))
    {
        (void)r2d_skeleton_editor_animated(args);
        return 1;
    }
    // with no active animation, the viewport shows the setup pose and the Dopesheet has no row
    editor->span = (R2dSheetSpan){0};
    editor->loop_ends[0] = REDDO2D_NONE;
    editor->loop_ends[1] = REDDO2D_NONE;
    skeleton_editor_changes_cleared();
    skeleton_editor_sheet_read();
    position_put(0u, 0u);
    return 1;
}

static void skeleton_editor_skin_states(void)
{
    SkeletonEditor *const editor = &s_skeleton_editor;
    for (unsigned int row = 0u; row < editor->rows; row += 1u)
    {
        const unsigned int shown =
            (editor->tree_places[row] == editor->skin) ? R2D_SKELETON_TREE_DOT_ON : R2D_SKELETON_TREE_DOT_OFF;
        // the skin icon of a bone or a constraint stays
        const unsigned int kept = (editor->tree[row].dot == R2D_SKELETON_TREE_DOT_SKIN) ? R2D_SKELETON_TREE_DOT_SKIN
                                                                                        : R2D_SKELETON_TREE_DOT_NONE;
        editor->tree[row].dot = skin_dotted(row) ? shown : kept;
        if (editor->tree[row].kind == REDDO2D_TREE_ANIMATION)
        {
            editor->tree[row].dot = animation_shown(row) ? R2D_SKELETON_TREE_DOT_ON : R2D_SKELETON_TREE_DOT_OFF;
        }
    }
}

int r2d_skeleton_editor_skinned(const R2dSkeletonEditorCfg *args)
{
    SkeletonEditor *const editor = &s_skeleton_editor;
    if ((args->at >= editor->rows) || !skin_dotted(args->at))
    {
        return 0;
    }
    const unsigned int place = editor->tree_places[args->at];
    const int off = editor->skin == place;
    editor->skin = off ? REDDO2D_NONE : place;
    EMBED_CALL(cellul.copy, CatenaFinitaCfg, .dst = s_skins.active, .src = off ? "" : editor->tree[args->at].name,
               .cap = REDDO2D_CHAIN_BYTES);
    skins_changed();
    return 1;
}

// The Animations view and the Skins view of Spine. Each one lists the rows of the tree of its kind, also those that the
// tree does not show. A pinned skin shows in the viewport with the active skin. The attachment of the top pin wins, and
// the active skin wins over each pin where it has no pin of its own.
//
// The skins stay over an edit of the text. A skin whose name changes keeps its pin by its place, where the count of the
// skins stays the same

// The place of the skin named `name` in the table of `skeleton`, whose place was `place` at the last read. A new name
// goes into `name`. The answer is REDDO2D_NONE where the skin is not there
static unsigned int skins_place(const Reddo2dSkeleton *skeleton, char *name, unsigned int place)
{
    unsigned int found = REDDO2D_NONE;
    for (unsigned int at = 0u; (name[0] != '\0') && (found == REDDO2D_NONE) && (at < skeleton->count.skins); at += 1u)
    {
        found = EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = skeleton->skins[at].name, .other = name,
                           .cap = REDDO2D_CHAIN_BYTES)
                    ? at
                    : found;
    }
    const int renamed = (name[0] != '\0') && (found == REDDO2D_NONE) && (place < skeleton->count.skins) &&
                        (skeleton->count.skins == s_skins.known);
    found = renamed ? place : found;
    EMBED_CALL(cellul.copy, CatenaFinitaCfg, .dst = name,
               .src = (found != REDDO2D_NONE) ? skeleton->skins[found].name : "", .cap = REDDO2D_CHAIN_BYTES);
    return found;
}

// The active skin and the pins found again in `skeleton`. A pin whose skin is not there goes
static void skeleton_editor_skins_followed(const Reddo2dSkeleton *skeleton)
{
    SkeletonEditor *const editor = &s_skeleton_editor;
    const unsigned int active = skins_place(skeleton, s_skins.active, editor->skin);
    int same = active == editor->skin;
    editor->skin = active;
    unsigned int kept = 0u;
    for (unsigned int at = 0u; at < s_skins.count; at += 1u)
    {
        const unsigned int place = skins_place(skeleton, s_skins.names[at], s_skins.places[at]);
        same = same && (place == s_skins.places[at]);
        if ((place != REDDO2D_NONE) && (kept != at))
        {
            EMBED_CALL(memor.cpy, MemoriaCfg, .dst = s_skins.names[kept], .src = s_skins.names[at],
                       .bytes = REDDO2D_CHAIN_BYTES);
        }
        s_skins.places[kept] = place;
        kept += (place != REDDO2D_NONE) ? 1u : 0u;
    }
    s_skins.count = kept;
    s_skins.known = skeleton->count.skins;
    s_skins.serial += same ? 0ULL : 1ULL;
}

// a bit for each attachment of `skeleton` that is neither of the active skin nor of the skin `default`
static void skeleton_editor_skins_foreign(const Reddo2dSkeleton *skeleton)
{
    const SkeletonEditor *const editor = &s_skeleton_editor;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = s_skins.foreign, .val = 0, .bytes = sizeof(s_skins.foreign));
    for (unsigned int at = 0u; at < skeleton->count.attachments; at += 1u)
    {
        const unsigned int skin = skeleton->attachments[at].skin;
        const unsigned long long foreign = ((skin != editor->skin) && (skin != editor->skin_plain)) ? 1ULL : 0ULL;
        s_skins.foreign[at / 64u] |= foreign << (at % 64u);
    }
}

// The rows, the Dopesheet and the frame read again after a change of the skins on show. The skins choose the bones and
// the attachments whose keys show
static void skins_changed(void)
{
    s_skins.serial += 1ULL;
    skeleton_editor_tree_read();
    skeleton_editor_sheet_read();
    skeleton_editor_frame_read();
}

// the place of the skin `place` among the pins, the count of the pins where it has none
static unsigned int skins_pin(unsigned int place)
{
    unsigned int at = 0u;
    while ((at < s_skins.count) && (s_skins.places[at] != place))
    {
        at += 1u;
    }
    return at;
}

// the pin `from` moved to the place `to`, and each pin between them one place the other way
static void skins_pin_moved(unsigned int from, unsigned int to)
{
    unsigned int at = from;
    while (at != to)
    {
        const unsigned int next = (to > at) ? (at + 1u) : (at - 1u);
        char name[REDDO2D_CHAIN_BYTES];
        const unsigned int place = s_skins.places[at];
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = name, .src = s_skins.names[at], .bytes = sizeof(name));
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = s_skins.names[at], .src = s_skins.names[next], .bytes = sizeof(name));
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = s_skins.names[next], .src = name, .bytes = sizeof(name));
        s_skins.places[at] = s_skins.places[next];
        s_skins.places[next] = place;
        at = next;
    }
}

static R2dSkeletonListsShown skeleton_editor_lists_shown(void)
{
    const SkeletonEditor *const editor = &s_skeleton_editor;
    R2dSkeletonListsShown shown = {.active = {REDDO2D_NONE, REDDO2D_NONE}, .held = s_skins.held};
    // REDDO2D_NONE has each bit on
    EMBED_CALL(memor.set, MemoriaCfg, .dst = shown.rows, .val = 0xff, .bytes = sizeof(shown.rows));
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = shown.first, .src = s_skins.first, .bytes = sizeof(shown.first));
    const int open = s_panes.pane[R2D_SKELETON_PANE_ANIMATIONS].open || s_panes.pane[R2D_SKELETON_PANE_SKINS].open;
    const unsigned int rows = open ? editor->rows : 0u;
    for (unsigned int row = 0u; row < rows; row += 1u)
    {
        const unsigned int kind = editor->tree[row].kind;
        if ((kind != REDDO2D_TREE_ANIMATION) && (kind != REDDO2D_TREE_SKIN))
        {
            continue;
        }
        const int skin = kind == REDDO2D_TREE_SKIN;
        const unsigned int list = skin ? R2D_SKELETON_LIST_SKINS : R2D_SKELETON_LIST_ANIMATIONS;
        // an entry over the first on show wraps past the rows on show
        const unsigned int entry = shown.count[list] - shown.first[list];
        shown.count[list] += 1u;
        const int active =
            skin ? (editor->tree_places[row] == editor->skin)
                 : ((editor->span.frames != 0u) && EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = editor->tree[row].name,
                                                              .other = editor->span.name, .cap = REDDO2D_CHAIN_BYTES));
        shown.active[list] = active ? row : shown.active[list];
        const unsigned int pin = skin ? skins_pin(editor->tree_places[row]) : s_skins.count;
        if (entry < R2D_SKELETON_LIST_ROWS)
        {
            shown.rows[list][entry] = row;
            shown.pinned |= (pin < s_skins.count) ? (1u << entry) : 0u;
        }
        const unsigned int place = pin - shown.first[R2D_SKELETON_LIST_PINS];
        if ((pin < s_skins.count) && (place < R2D_SKELETON_LIST_ROWS))
        {
            shown.rows[R2D_SKELETON_LIST_PINS][place] = row;
        }
    }
    shown.count[R2D_SKELETON_LIST_PINS] = s_skins.count;
    return shown;
}

void r2d_skeleton_lists_scrolled(const R2dSkeletonEditorCfg *args)
{
    if (args->at >= R2D_SKELETON_LISTS)
    {
        return;
    }
    const unsigned int count = skeleton_editor_lists_shown().count[args->at];
    // a turn of the wheel is a few rows, far inside an int
    const long long first = (long long)s_skins.first[args->at] + (long long)args->rows;
    const long long last = (count > 0u) ? (long long)(count - 1u) : 0LL;
    // the first entry lies from 0 to the last one
    s_skins.first[args->at] = (unsigned int)((first < 0LL) ? 0LL : ((first > last) ? last : first));
}

int r2d_skeleton_lists_skinned(const R2dSkeletonEditorCfg *args)
{
    SkeletonEditor *const editor = &s_skeleton_editor;
    if ((args->at >= editor->rows) || (editor->tree[args->at].kind != REDDO2D_TREE_SKIN))
    {
        return 0;
    }
    if (skin_dotted(args->at))
    {
        return r2d_skeleton_editor_skinned(args);
    }
    if (editor->skin != REDDO2D_NONE)
    {
        editor->skin = REDDO2D_NONE;
        s_skins.active[0] = '\0';
        skins_changed();
    }
    return 1;
}

int r2d_skeleton_lists_pinned(const R2dSkeletonEditorCfg *args)
{
    const SkeletonEditor *const editor = &s_skeleton_editor;
    if ((args->at >= editor->rows) || !skin_dotted(args->at))
    {
        return 0;
    }
    const unsigned int place = editor->tree_places[args->at];
    const unsigned int pin = skins_pin(place);
    if (pin < s_skins.count)
    {
        skins_pin_moved(pin, s_skins.count - 1u);
        s_skins.count -= 1u;
    }
    else if (s_skins.count < REDDO2D_SKINS)
    {
        s_skins.places[pin] = place;
        EMBED_CALL(cellul.copy, CatenaFinitaCfg, .dst = s_skins.names[pin], .src = editor->tree[args->at].name,
                   .cap = REDDO2D_CHAIN_BYTES);
        s_skins.count += 1u;
        skins_pin_moved(pin, 0u);
    }
    s_skins.held = 0u;
    skins_changed();
    return 1;
}

void r2d_skeleton_lists_held(const R2dSkeletonEditorCfg *args)
{
    s_skins.held = (args->at < s_skins.count) ? (args->at + 1u) : 0u;
}

int r2d_skeleton_lists_moved(const R2dSkeletonEditorCfg *args)
{
    if ((s_skins.held == 0u) || (s_skins.held > s_skins.count))
    {
        return 0;
    }
    const unsigned int to = (args->at < s_skins.count) ? args->at : (s_skins.count - 1u);
    if (to != (s_skins.held - 1u))
    {
        skins_pin_moved(s_skins.held - 1u, to);
        s_skins.held = to + 1u;
        skins_changed();
    }
    return 1;
}

void r2d_skeleton_editor_tree_picked(const R2dSkeletonEditorCfg *args)
{
    SkeletonEditor *const editor = &s_skeleton_editor;
    const int inside = args->at < editor->rows;
    const int ordered = editor->group_picked == REDDO2D_TREE_DRAW_ORDER;
    editor->deselected = 0;
    if (!args->adds)
    {
        skeleton_editor_rows_emptied();
    }
    const int group = inside && (editor->tree[args->at].kind == REDDO2D_TREE_GROUP);
    editor->group_picked = group ? editor->tree_places[args->at] : REDDO2D_NONE;
    editor->group_row = group ? args->at : REDDO2D_NONE;
    const int event = inside && (editor->tree[args->at].kind == REDDO2D_TREE_EVENT);
    editor->event_picked = event ? editor->tree_places[args->at] : REDDO2D_NONE;
    editor->event_row = event ? args->at : REDDO2D_NONE;
    const int file = inside && (editor->tree[args->at].media != 0u);
    editor->file_row = file ? args->at : REDDO2D_NONE;
    EMBED_CALL(cellul.copy, CatenaFinitaCfg, .dst = editor->event_name, .src = event ? editor->tree[args->at].name : "",
               .cap = REDDO2D_CHAIN_BYTES);
    const int constrains = inside && (editor->tree[args->at].kind == REDDO2D_TREE_CONSTRAINT);
    editor->constraint_picked = constrains ? editor->tree_places[args->at] : REDDO2D_NONE;
    EMBED_CALL(cellul.copy, CatenaFinitaCfg, .dst = editor->constraint_name,
               .src = constrains ? editor->tree[args->at].name : "", .cap = REDDO2D_CHAIN_BYTES);
    if (!args->adds)
    {
        skeleton_editor_constraint_picks_alone();
    }
    editor->slot_drawn = inside && (editor->tree[args->at].kind == REDDO2D_TREE_DRAWN);
    const int slot = editor->slot_drawn || (inside && (editor->tree[args->at].kind == REDDO2D_TREE_SLOT));
    editor->slot_picked = slot ? editor->tree_places[args->at] : REDDO2D_NONE;
    editor->slot_row = slot ? args->at : REDDO2D_NONE;
    const int skin = inside && (editor->tree[args->at].kind == REDDO2D_TREE_SKIN);
    EMBED_CALL(cellul.copy, CatenaFinitaCfg, .dst = editor->skin_picked, .src = skin ? editor->tree[args->at].name : "",
               .cap = REDDO2D_CHAIN_BYTES);
    editor->skin_row = skin ? args->at : REDDO2D_NONE;
    editor->duplicate_open = 0;
    // another selection leaves the active animation as it is
    editor->animation_new[0] = '\0';
    skeleton_editor_tree_edit_closed();
    const int attached = inside && (editor->tree[args->at].kind == REDDO2D_TREE_ATTACHMENT);
    editor->attachment_row = attached ? args->at : REDDO2D_NONE;
    editor->parenting = 0;
    skeleton_editor_choose_ended();
    skeleton_editor_link_picked(args->at);
    // the Dopesheet shows the record of the draw order with Draw Order as the selection
    if (ordered != (editor->group_picked == REDDO2D_TREE_DRAW_ORDER))
    {
        skeleton_editor_sheet_read();
    }
}

// The block of the read put into the text of the view `key` as one step of undo. The line of its statement from 1, or
// 0 where the text takes no block
static unsigned int skin_new_written(const char *key, R2dSkeletonChangeBlock *made)
{
    skeleton_editor_text_used(key, r2d_skeleton_change.block, made, &made->run);
    return skeleton_editor_run_put(key, &made->run);
}

unsigned int r2d_skeleton_editor_placeholder_made(const R2dSkeletonEditorCfg *args)
{
    const unsigned int slot = s_skeleton_editor.slot_picked;
    if (slot == REDDO2D_NONE)
    {
        return 0u;
    }
    R2dSkeletonChangeBlock made = {.slot = slot, .block_made = reddo2d_edit.placeholder_made};
    return skin_new_written(args->key, &made);
}

static unsigned int skeleton_editor_event_written(const char *key)
{
    const SkeletonEditor *const editor = &s_skeleton_editor;
    const int sound = (editor->file_row < editor->rows) && (editor->tree[editor->file_row].kind == REDDO2D_TREE_SOUND);
    R2dSkeletonChangeBlock made = {.slot = REDDO2D_NONE,
                                   .block_made = reddo2d_edit_event.made,
                                   .word = sound ? editor->tree[editor->file_row].name : NULL};
    return skin_new_written(key, &made);
}

unsigned int r2d_skeleton_animation_made(const R2dSkeletonEditorCfg *args)
{
    R2dSkeletonChangeBlock made = {.slot = REDDO2D_NONE, .block_made = reddo2d_edit_animation.made};
    const unsigned int line = skin_new_written(args->key, &made);
    if (line == 0u)
    {
        return 0u;
    }
    skeleton_editor_tree_read();
    SkeletonEditor *const editor = &s_skeleton_editor;
    const unsigned int row = tree_row_lined(R2D_SKELETON_TREE_KIND(REDDO2D_TREE_ANIMATION), line);
    EMBED_CALL(r2d_skeleton_editor.tree_picked, R2dSkeletonEditorCfg, .at = row);
    // the sheet has no frames of the new animation yet, and the next sheet makes it the active one
    EMBED_CALL(cellul.copy, CatenaFinitaCfg, .dst = editor->animation_new,
               .src = (row < editor->rows) ? editor->tree[row].name : "", .cap = REDDO2D_CHAIN_BYTES);
    return line;
}

unsigned int r2d_skeleton_editor_skin_made(const R2dSkeletonEditorCfg *args)
{
    R2dSkeletonChangeBlock made = {.slot = REDDO2D_NONE, .block_made = reddo2d_edit.skin_made};
    return skin_new_written(args->key, &made);
}

// The properties of the picked `slot`, as Spine gives them: Color, Tint Black and Blending. In
// setup mode a change goes into the statement of the `slot`. A property at its default has no key in the text. Tint
// Black and Blending are values of the setup pose alone, and so animate mode locks them.
//
// In animate mode a change of the color is a change that no key holds, and the viewport shows it. Auto Key keys it at
// once, and K keys it with the other changes. The key button next to the color keys the color on show. With Separate on
// (skeleton_editor.c), the color and its alpha each have a key button of their own.
//
// The dark color of Tint Black goes with the color.
//
// The colors come from a pose of the text at the frame on show, one read for each `slot`. The properties and the Slot
// Color view both show them. The read runs again only where the text, the frame or a change is new

// the marks of what the last read of the colors saw
#define SLOT_MARKS 7u
// the channels of a color with its alpha, before those of its dark color
#define SLOT_LIGHTS 4u
// the bits of the two parts of a color
#define SLOT_COLOR_BIT (1u << R2D_SKELETON_SLOT_COLOR)
#define SLOT_ALPHA_BIT (1u << R2D_SKELETON_SLOT_ALPHA)
// the words of the blends in the order of their codes
static const char *const s_slot_blends[R2D_SKELETON_SLOT_BLENDS] = {"normal", "additive", "multiply", "screen"};
_Static_assert((REDDO2D_BLEND_NORMAL == 0u) && (REDDO2D_BLEND_ADDITIVE == 1u) && (REDDO2D_BLEND_MULTIPLY == 2u) &&
                   (REDDO2D_BLEND_SCREEN == 3u),
               "skeleton_editor.c: the words of the blends stand in the order of their codes");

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

static SkeletonSlot s_slot;

// the bits of each `slot` in `bits` as one
static unsigned int slot_any(const unsigned int *bits)
{
    unsigned int any = 0u;
    for (unsigned int slot = 0u; slot < REDDO2D_SLOTS; slot += 1u)
    {
        any |= bits[slot];
    }
    return any;
}

static int skeleton_editor_slot_held(void)
{
    return slot_any(s_slot.changed) != 0u;
}

static void skeleton_editor_slot_cleared(void)
{
    EMBED_CALL(memor.set, MemoriaCfg, .dst = s_slot.changed, .val = 0, .bytes = sizeof(s_slot.changed));
    EMBED_CALL(memor.set, MemoriaCfg, .dst = s_slot.keying, .val = 0, .bytes = sizeof(s_slot.keying));
    s_slot.serial += 1ULL;
}

static void skeleton_editor_slot_keying(void)
{
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = s_slot.keying, .src = s_slot.changed, .bytes = sizeof(s_slot.keying));
}

static void skeleton_editor_slot_keyed(int written)
{
    for (unsigned int slot = 0u; slot < REDDO2D_SLOTS; slot += 1u)
    {
        s_slot.changed[slot] &= ~(written ? s_slot.keying[slot] : 0u);
        s_slot.keying[slot] = 0u;
    }
    s_slot.serial += 1ULL;
}

static void skeleton_editor_slot_posed(Reddo2dPose *pose)
{
    for (unsigned int slot = 0u; slot < pose->skeleton->count.slots; slot += 1u)
    {
        Reddo2dPoseSlot *const own = &pose->slots[slot];
        const float *const change = s_slot.change[slot];
        const int color = (s_slot.changed[slot] & SLOT_COLOR_BIT) != 0u;
        for (unsigned int channel = 0u; channel < 3u; channel += 1u)
        {
            own->color[channel] = color ? change[channel] : own->color[channel];
            own->dark[channel] = color ? change[SLOT_LIGHTS + channel] : own->dark[channel];
        }
        own->color[3] = ((s_slot.changed[slot] & SLOT_ALPHA_BIT) != 0u) ? change[3] : own->color[3];
    }
}

static int skeleton_editor_slot_put(const R2dSkeletonKeyPutCfg *put)
{
    R2dSkeletonKeyPutCfg own = *put;
    own.keying = s_slot.keying;
    own.faded = skeleton_editor_separate_slots();
    return r2d_skeleton_key_put.colors(&own);
}

// 1 where the frame on show has a key of the timeline `timeline` of the `slot` `slot`
static int slot_marked(unsigned int slot, unsigned int timeline)
{
    return skeleton_editor_mark_held(R2D_SKELETON_SLOT_MARK(slot, skeleton_editor_place(), timeline));
}

// the state of the key button of the part `part` of the color of the `slot` `slot`, one of R2D_SKELETON_EDITOR_KEY_*
static unsigned int slot_state(unsigned int slot, unsigned int part, int separate)
{
    const int whole = slot_marked(slot, REDDO2D_TIMELINE_RGBA) || slot_marked(slot, REDDO2D_TIMELINE_RGBA2);
    const int color = slot_marked(slot, REDDO2D_TIMELINE_RGB) || slot_marked(slot, REDDO2D_TIMELINE_RGB2);
    const int alpha = slot_marked(slot, REDDO2D_TIMELINE_ALPHA);
    const int keyed = whole || (separate && ((part == R2D_SKELETON_SLOT_ALPHA) ? alpha : color));
    const unsigned int changed = s_slot.changed[slot] & (separate ? (1u << part) : (SLOT_COLOR_BIT | SLOT_ALPHA_BIT));
    const unsigned int held = keyed ? R2D_SKELETON_EDITOR_KEY_KEYED : R2D_SKELETON_EDITOR_KEY_NONE;
    return (changed != 0u) ? R2D_SKELETON_EDITOR_KEY_CHANGED : held;
}

// the properties of each `slot` of `skeleton` at the frame on show
static void slot_read(const Reddo2dSkeleton *skeleton, void *context)
{
    (void)context;
    Reddo2dPose *const pose = skeleton_editor_pose_made(skeleton);
    if (pose == NULL)
    {
        return;
    }
    for (unsigned int slot = 0u; slot < skeleton->count.slots; slot += 1u)
    {
        const Reddo2dSlot *const own = &skeleton->slots[slot];
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = s_slot.now[slot], .src = pose->slots[slot].color,
                   .bytes = SLOT_LIGHTS * sizeof(float));
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = &s_slot.now[slot][SLOT_LIGHTS], .src = pose->slots[slot].dark,
                   .bytes = (R2D_SKELETON_SLOT_CHANNELS - SLOT_LIGHTS) * sizeof(float));
        s_slot.tinted[slot] = (own->given >> REDDO2D_SLOT_DARK) & 1u;
        // a blend is a code of REDDO2D_BLEND_*, a small whole number
        s_slot.blend[slot] = (unsigned int)own->value[REDDO2D_SLOT_BLEND];
    }
    for (unsigned int at = 0u; at < skeleton->count.attachments; at += 1u)
    {
        s_slot.owners[at] = skeleton->attachments[at].slot;
    }
    s_slot.count = skeleton->count.slots;
    g_platform_guard->buf_release(pose, g_skeleton_owner);
}

// The properties of the slots read again where a mark of the last read is new, and where something shows them. A play
// shows a new frame each few milliseconds, and the properties follow it as it stops
static void slot_followed(void)
{
    const SkeletonEditor *const editor = &s_skeleton_editor;
    if ((editor->slot_picked == REDDO2D_NONE) && !s_panes.pane[R2D_SKELETON_PANE_SLOT_COLOR].open)
    {
        return;
    }
    DocumentMarks marks;
    const int placed = (editor->key[0] != '\0') && document_marks(editor->key, &marks);
    const unsigned long long seen[SLOT_MARKS] = {placed ? marks.serial : 0ULL, editor->mode,   skeleton_editor_place(),
                                                 editor->span.first,           s_skins.serial, s_slot.serial,
                                                 editor->span.frames};
    if (editor->playing ||
        (EMBED_CALL(memor.cmp, MemoriaCfg, .src = seen, .other = s_slot.marks, .bytes = sizeof(seen)) == 0))
    {
        return;
    }
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = s_slot.marks, .src = seen, .bytes = sizeof(seen));
    s_slot.count = 0u;
    if (placed)
    {
        skeleton_editor_text_used(editor->key, slot_read, NULL, NULL);
    }
}

static void skeleton_editor_slot_shown(R2dSkeletonSlotShown *shown_out)
{
    slot_followed();
    *shown_out = (R2dSkeletonSlotShown){0};
    const unsigned int slot = s_skeleton_editor.slot_picked;
    if (slot >= s_slot.count)
    {
        return;
    }
    shown_out->offered = 1;
    shown_out->color =
        EMBED_CALL(r2d_skeleton_color.packed, R2dSkeletonColorCfg, .channels = s_slot.now[slot], .count = SLOT_LIGHTS);
    shown_out->dark =
        EMBED_CALL(r2d_skeleton_color.packed, R2dSkeletonColorCfg, .channels = &s_slot.now[slot][SLOT_LIGHTS],
                   .count = R2D_SKELETON_SLOT_CHANNELS - SLOT_LIGHTS);
    shown_out->tinted = s_slot.tinted[slot] != 0u;
    shown_out->blend = s_slot.blend[slot];
    const int animates = skeleton_editor_inherit_animates();
    const int separate = animates && skeleton_editor_separate_faded(slot);
    shown_out->animates = animates;
    // animate mode with no animation takes no change at all
    shown_out->locked = s_skeleton_editor.mode != R2D_SKELETON_EDITOR_SETUP;
    shown_out->separate = separate;
    for (unsigned int part = 0u; part < R2D_SKELETON_SLOT_PARTS; part += 1u)
    {
        shown_out->states[part] = animates ? slot_state(slot, part, separate) : R2D_SKELETON_EDITOR_KEY_OFF;
    }
}

// The change of the `slot` `slot`: `parts` has the bits of its parts, and `color` and `dark` its colors. With `keys` at
// 1 the next put of keys takes it
static void slot_change_put(unsigned int slot, unsigned int parts, unsigned int color, unsigned int dark, int keys)
{
    float *const change = s_slot.change[slot];
    for (unsigned int channel = 0u; channel < SLOT_LIGHTS; channel += 1u)
    {
        // a byte fits a float
        const float share = (float)((color >> (24u - (8u * channel))) & 0xffu) / 255.0f;
        const unsigned int part = (channel == 3u) ? SLOT_ALPHA_BIT : SLOT_COLOR_BIT;
        change[channel] = ((parts & part) != 0u) ? share : change[channel];
    }
    for (unsigned int channel = 0u; ((parts & SLOT_COLOR_BIT) != 0u) && (channel < 3u); channel += 1u)
    {
        // a byte fits a float
        change[SLOT_LIGHTS + channel] = (float)((dark >> (16u - (8u * channel))) & 0xffu) / 255.0f;
    }
    s_slot.changed[slot] |= parts;
    s_slot.keying[slot] |= keys ? parts : 0u;
}

// The changes of the slots on show, or in the text with `keys` at 1. `drag` is the step of undo. 1 where the text
// changed
static int slot_changes_shown(int keys, unsigned int drag)
{
    SkeletonEditor *const editor = &s_skeleton_editor;
    // a change of another frame went with that frame
    editor->change_at = skeleton_editor_place();
    s_slot.serial += 1ULL;
    if (keys)
    {
        return skeleton_editor_visible_key(drag);
    }
    skeleton_editor_frame_read();
    return 0;
}

// The change of the picked `slot` on show, or keyed where Auto Key is on or `keys` is 1. `parts`, `color` and `dark`
// are those of `slot_change_put`. `drag` is the step of undo. 1 where the text changed
static int slot_changed(unsigned int parts, unsigned int color, unsigned int dark, int keys, unsigned int drag)
{
    const SkeletonEditor *const editor = &s_skeleton_editor;
    const int keyed = keys || (editor->auto_key != 0);
    if ((editor->slot_picked >= REDDO2D_SLOTS) || !skeleton_editor_inherit_animates())
    {
        return 0;
    }
    slot_change_put(editor->slot_picked, parts, color, dark, keyed);
    return slot_changes_shown(keyed, drag);
}

// the word `word` for the key `key_word` in the statement of the picked `slot`, NULL to take the key out
static int slot_written(const char *key_word, const char *word, unsigned int drag)
{
    const SkeletonEditor *const editor = &s_skeleton_editor;
    return (editor->mode == R2D_SKELETON_EDITOR_SETUP) && (editor->slot_picked != REDDO2D_NONE) &&
           skeleton_editor_slot_word_put(editor->key, editor->slot_picked, key_word, word, drag);
}

static int skeleton_editor_slot_colored(unsigned int color, int dark, unsigned int drag)
{
    R2dSkeletonSlotShown shown;
    skeleton_editor_slot_shown(&shown);
    if (!shown.offered || (dark && !shown.tinted) || (color == (dark ? shown.dark : shown.color)))
    {
        return 0;
    }
    if (!shown.locked)
    {
        char word[R2D_SKELETON_FIELD_BYTES];
        EMBED_CALL(r2d_skeleton_color.digits, R2dSkeletonColorCfg, .color = color,
                   .count = dark ? COLOR_DIGITS : COLOR_DIGITS_ALPHA, .text_out = word);
        // white with a whole alpha is the default, and has no key. A dark color says that Tint Black is on, and stays
        return slot_written(dark ? "dark" : "color", (!dark && (color == 0xffffffffu)) ? NULL : word, drag);
    }
    const unsigned int turned = color ^ shown.color;
    const unsigned int light =
        (((turned >> 8u) != 0u) ? SLOT_COLOR_BIT : 0u) | (((turned & 0xffu) != 0u) ? SLOT_ALPHA_BIT : 0u);
    return dark ? slot_changed(SLOT_COLOR_BIT, shown.color, color, 0, drag)
                : slot_changed(light, color, shown.dark, 0, drag);
}

int r2d_skeleton_slot_keyed(const R2dSkeletonEditorCfg *args)
{
    R2dSkeletonSlotShown shown;
    skeleton_editor_slot_shown(&shown);
    if (!shown.offered || (args->at >= R2D_SKELETON_SLOT_PARTS))
    {
        return 0;
    }
    const unsigned int parts = shown.separate ? (1u << args->at) : (SLOT_COLOR_BIT | SLOT_ALPHA_BIT);
    return slot_changed(parts, shown.color, shown.dark, 1, VIEW_DRAG_NONE);
}

int r2d_skeleton_slot_blended(const R2dSkeletonEditorCfg *args)
{
    if (args->at >= R2D_SKELETON_SLOT_BLENDS)
    {
        return 0;
    }
    return slot_written("blend", (args->at != REDDO2D_BLEND_NORMAL) ? s_slot_blends[args->at] : NULL, VIEW_DRAG_NONE);
}

// The Slot Color view of Spine. It has a color picker for the selected slots, and an attachment of the selection stands
// for its `slot`. The first `slot` of the selection gives the color on show.
//
// A press on the area, on a bar or in a field changes each selected `slot`. A change of the alpha leaves the color of
// each `slot` as it is, and a change of the color leaves its alpha. In setup mode the statements take the change. In
// animate mode it is a change that no key holds, as a change in the Inspector is

// The numbers of the picker, the channel of the bar, and whether the view hides its numbers. Then come the digits of
// the fields
typedef struct
{
    BoneColor picker;
    unsigned int channel;
    int small;
    char texts[R2D_SKELETON_TINT_FIELDS][R2D_SKELETON_FIELD_BYTES];
} SkeletonTint;
static SkeletonTint s_tint = {.picker = {.held = REDDO2D_NONE}, .channel = R2D_SKELETON_TINT_BRIGHTNESS};

static char s_tint_words[REDDO2D_SLOTS][R2D_SKELETON_FIELD_BYTES];

// The bits of the selected slots into `picks`, with the `slot` of each selected attachment. The answer is the first
// `slot`, or REDDO2D_NONE
static unsigned int tint_picked(unsigned long long *picks)
{
    unsigned int count = 0u;
    unsigned int *const nodes = tree_nodes_taken(&count);
    const unsigned int lead = EMBED_CALL(r2d_skeleton_tree_find.slotted, R2dSkeletonTreeFindCfg, .nodes_read = nodes,
                                         .count = (nodes != NULL) ? count : 0u, .places_read = s_slot.owners,
                                         .slots = s_slot.count, .bits_out = picks, .words = R2D_SKELETON_SLOT_WORDS);
    if (nodes != NULL)
    {
        g_platform_guard->buf_release(nodes, g_skeleton_owner);
    }
    return lead;
}

static R2dSkeletonTintShown skeleton_editor_tint_shown(void)
{
    R2dSkeletonTintShown shown = {.small = s_tint.small, .channel = s_tint.channel};
    if (!s_panes.pane[R2D_SKELETON_PANE_SLOT_COLOR].open)
    {
        return shown;
    }
    slot_followed();
    unsigned long long picks[R2D_SKELETON_SLOT_WORDS];
    const unsigned int lead = tint_picked(picks);
    if (lead == REDDO2D_NONE)
    {
        return shown;
    }
    shown.offered = 1;
    shown.color =
        EMBED_CALL(r2d_skeleton_color.packed, R2dSkeletonColorCfg, .channels = s_slot.now[lead], .count = SLOT_LIGHTS);
    R2dSkeletonColorPick *const pick = &s_tint.picker.pick;
    *pick = EMBED_CALL(r2d_skeleton_color.picked, R2dSkeletonColorCfg, .pick = *pick, .color = shown.color >> 8u);
    pick->alpha = shown.color & 0xffu;
    const R2dSkeletonColorMark mark = EMBED_CALL(r2d_skeleton_color.marked, R2dSkeletonColorCfg, .pick = *pick,
                                                 .field = s_tint.channel, .channels = s_slot.now[lead]);
    shown.mark[0] = mark.across;
    shown.mark[1] = mark.down;
    shown.bar = mark.bar;
    for (unsigned int field = 0u; field < R2D_SKELETON_TINT_FIELDS; field += 1u)
    {
        EMBED_CALL(r2d_skeleton_color.texted, R2dSkeletonColorCfg, .pick = *pick, .color = shown.color, .field = field,
                   .text_out = s_tint.texts[field]);
        shown.texts[field] = s_tint.texts[field];
    }
    return shown;
}

// The parts `parts` of the color `color`, 0xRRGGBBAA, put on each selected `slot`. `drag` is the step of undo. 1 where
// the text changed
static int tint_put(unsigned int parts, unsigned int color, unsigned int drag)
{
    const SkeletonEditor *const editor = &s_skeleton_editor;
    const int sets = editor->mode == R2D_SKELETON_EDITOR_SETUP;
    R2dSkeletonChangeKeys write = {.run = {.drag = drag}, .count = s_slot.count, .key_word = "color"};
    if ((parts == 0u) || (!sets && !skeleton_editor_inherit_animates()) || (tint_picked(write.picks) == REDDO2D_NONE))
    {
        return 0;
    }
    const unsigned int mask =
        (((parts & SLOT_COLOR_BIT) != 0u) ? 0xffffff00u : 0u) | (((parts & SLOT_ALPHA_BIT) != 0u) ? 0xffu : 0u);
    const int keys = editor->auto_key != 0;
    for (unsigned int slot = 0u; slot < s_slot.count; slot += 1u)
    {
        if (((write.picks[slot / 64u] >> (slot % 64u)) & 1ULL) == 0ULL)
        {
            continue;
        }
        const unsigned int own = (EMBED_CALL(r2d_skeleton_color.packed, R2dSkeletonColorCfg,
                                             .channels = s_slot.now[slot], .count = SLOT_LIGHTS) &
                                  ~mask) |
                                 (color & mask);
        if (!sets)
        {
            slot_change_put(slot, parts, own,
                            EMBED_CALL(r2d_skeleton_color.packed, R2dSkeletonColorCfg,
                                       .channels = &s_slot.now[slot][SLOT_LIGHTS],
                                       .count = R2D_SKELETON_SLOT_CHANNELS - SLOT_LIGHTS),
                            keys);
            continue;
        }
        EMBED_CALL(r2d_skeleton_color.digits, R2dSkeletonColorCfg, .color = own, .count = COLOR_DIGITS_ALPHA,
                   .text_out = s_tint_words[slot]);
        // white with a whole alpha is the default, and has no key
        write.words[slot] = (own != 0xffffffffu) ? s_tint_words[slot] : NULL;
    }
    return sets ? skeleton_editor_run_stayed(editor->key, &write.run, r2d_skeleton_change.slotted, &write)
                : slot_changes_shown(keys, drag);
}

void r2d_skeleton_tint_channeled(const R2dSkeletonEditorCfg *args)
{
    s_tint.channel = (args->at < R2D_SKELETON_TINT_CHANNELS) ? args->at : s_tint.channel;
}

void r2d_skeleton_tint_sized(const R2dSkeletonEditorCfg *args)
{
    (void)args;
    s_tint.small = !s_tint.small;
}

void r2d_skeleton_tint_pressed(const R2dSkeletonEditorCfg *args)
{
    s_tint.picker.held = args->at;
    s_tint.picker.written = 0;
}

unsigned int r2d_skeleton_tint_held(const R2dSkeletonEditorCfg *args)
{
    (void)args;
    return s_tint.picker.held;
}

static void skeleton_editor_tint_released(void)
{
    s_tint.picker.held = REDDO2D_NONE;
}

// the color of the picker put on the slots, with the parts that differ from the color `before`, 0xRRGGBBAA
static int tint_picker_put(unsigned int before, unsigned int drag)
{
    const unsigned int color = EMBED_CALL(r2d_skeleton_color.rgba, R2dSkeletonColorCfg, .pick = s_tint.picker.pick);
    const unsigned int turned = color ^ before;
    const unsigned int parts =
        (((turned >> 8u) != 0u) ? SLOT_COLOR_BIT : 0u) | (((turned & 0xffu) != 0u) ? SLOT_ALPHA_BIT : 0u);
    return tint_put(parts, color, drag);
}

int r2d_skeleton_tint_dragged(const R2dSkeletonEditorCfg *args)
{
    BoneColor *const picker = &s_tint.picker;
    if (!skeleton_editor_tint_shown().offered || (picker->held == REDDO2D_NONE))
    {
        return 0;
    }
    const unsigned int before = EMBED_CALL(r2d_skeleton_color.rgba, R2dSkeletonColorCfg, .pick = picker->pick);
    const float across = arith_clamp_f32(args->x, 0.0f, 1.0f);
    const float down = arith_clamp_f32(args->y, 0.0f, 1.0f);
    const float up = 1.0f - down;
    if (picker->held == R2D_SKELETON_TINT_HELD_ALPHA)
    {
        s_tint.picker.pick = EMBED_CALL(r2d_skeleton_color.numbered, R2dSkeletonColorCfg, .pick = s_tint.picker.pick,
                                        .field = R2D_SKELETON_TINT_ALPHA, .number = up);
    }
    else if (picker->held == R2D_SKELETON_TINT_HELD_BAR)
    {
        // the bar of the hue goes down from red, and each other bar goes up from 0
        s_tint.picker.pick =
            EMBED_CALL(r2d_skeleton_color.numbered, R2dSkeletonColorCfg, .pick = s_tint.picker.pick,
                       .field = s_tint.channel, .number = (s_tint.channel == R2D_SKELETON_TINT_HUE) ? down : up);
    }
    else
    {
        picker->pick = EMBED_CALL(r2d_skeleton_color.dragged, R2dSkeletonColorCfg, .pick = picker->pick,
                                  .field = s_tint.channel, .x = across, .y = down);
    }
    const int changed = tint_picker_put(before, picker->written ? VIEW_DRAG_MOVED : VIEW_DRAG_BEGUN);
    picker->written = picker->written || changed;
    return changed;
}

static const char *skeleton_editor_tint_text(unsigned int field)
{
    return (skeleton_editor_tint_shown().offered && (field < R2D_SKELETON_TINT_FIELDS)) ? s_tint.texts[field] : NULL;
}

static int skeleton_editor_tint_typed(unsigned int field, const char *text, unsigned long long length)
{
    if (!skeleton_editor_tint_shown().offered || (length == 0ULL))
    {
        return 0;
    }
    const unsigned int before = EMBED_CALL(r2d_skeleton_color.rgba, R2dSkeletonColorCfg, .pick = s_tint.picker.pick);
    if (field != R2D_SKELETON_TINT_HEX)
    {
        // a field has a few digits, and its number fits a float
        const float asked = (float)cellul.to_ulong(&(TransfiguroCfg){.src = text});
        s_tint.picker.pick =
            EMBED_CALL(r2d_skeleton_color.numbered, R2dSkeletonColorCfg, .pick = s_tint.picker.pick, .field = field,
                       .number = arith_min_f32(
                           asked / EMBED_CALL(r2d_skeleton_color.most, R2dSkeletonColorCfg, .field = field), 1.0f));
        return tint_picker_put(before, VIEW_DRAG_NONE);
    }
    unsigned int color = 0u;
    if (EMBED_CALL(r2d_skeleton_color.typed, R2dSkeletonColorCfg, .text = text, .length = length,
                   .pick = s_tint.picker.pick, .color_out = &color) == 0u)
    {
        return 0;
    }
    s_tint.picker.pick =
        EMBED_CALL(r2d_skeleton_color.picked, R2dSkeletonColorCfg, .pick = s_tint.picker.pick, .color = color >> 8u);
    s_tint.picker.pick.alpha = color & 0xffu;
    return tint_picker_put(before, VIEW_DRAG_NONE);
}

static int skeleton_editor_tint_stepped(unsigned int field, float steps)
{
    if (!skeleton_editor_tint_shown().offered || (field >= R2D_SKELETON_TINT_HEX))
    {
        return 0;
    }
    const unsigned int before = EMBED_CALL(r2d_skeleton_color.rgba, R2dSkeletonColorCfg, .pick = s_tint.picker.pick);
    // the digits of a field are its number on show
    const float now = (float)cellul.to_ulong(&(TransfiguroCfg){.src = s_tint.texts[field]});
    s_tint.picker.pick = EMBED_CALL(
        r2d_skeleton_color.numbered, R2dSkeletonColorCfg, .pick = s_tint.picker.pick, .field = field,
        .number = arith_clamp_f32(
            (now + steps) / EMBED_CALL(r2d_skeleton_color.most, R2dSkeletonColorCfg, .field = field), 0.0f, 1.0f));
    return tint_picker_put(before, VIEW_DRAG_NONE);
}

int r2d_skeleton_slot_tinted(const R2dSkeletonEditorCfg *args)
{
    (void)args;
    const char *const key = s_skeleton_editor.key;
    R2dSkeletonSlotShown shown;
    skeleton_editor_slot_shown(&shown);
    if (!shown.offered || shown.locked)
    {
        return 0;
    }
    R2dSkeletonChangeTint turn = {.slot = s_skeleton_editor.slot_picked, .tint = shown.tinted ? 0u : 1u};
    skeleton_editor_text_used(key, r2d_skeleton_change.tint, &turn, &turn.run);
    const unsigned int line = skeleton_editor_run_put(key, &turn.run);
    if (line == 0u)
    {
        return 0;
    }
    skeleton_editor_cursor_placed(key, line);
    skeleton_editor_tree_read();
    return 1;
}

// The snaps of a drag of keys in the plot of the Graph, as Spine does them. With key
// snapping, the key of the press takes the value of a key near it, and a key of the same curve comes first. With
// Snapping, a rise within reach of 0 keeps the values of the press.
//
// A drag of a handle with Shift keeps the handle on its line through its key, and changes its length alone

static float skeleton_editor_rise_snapped(const R2dSkeletonEditorCfg *args, float rise, unsigned int row, float start,
                                          int anchored)
{
    SkeletonEditor *const editor = &s_skeleton_editor;
    const int snapping = editor->graph_snap_off == 0;
    const int keys = anchored && (snapping != (args->flips != 0));
    float found = 0.0f;
    const int near = keys && EMBED_CALL(r2d_skeleton_plot.near, R2dSkeletonPlotCfg, .rows = editor->graph,
                                        .rows_count = editor->graph_rows, .keys = editor->graph_keys, .at = row,
                                        .value = start + rise, .reach = args->snap, .value_out = &found);
    const int kept = snapping && !near && (rise <= args->snap) && (rise >= -args->snap);
    editor->plot_snapped = near || (kept && anchored);
    editor->plot_snap = near ? found : start;
    return near ? (found - start) : (kept ? 0.0f : rise);
}

// Sync of the Dopesheet, as Spine does it. While Sync is on, the Dopesheet shows the rows of
// the curves on show in the Graph alone. Each read of the rows makes the Graph first. Then a table of the record and
// the timeline of each curve on show fills, and a sort puts it in order once. A binary search of it keeps or drops each
// key of the Dopesheet

// the record and the timeline of each curve on show in the Graph, sorted, and their count
static unsigned long long s_sync_curves[R2D_SKELETON_GRAPH_ROWS];
static unsigned int s_sync_count = 0u;

// the record of the place `target` in the high half and the timeline in the low half
#define SYNC_PAIR(target_, timeline_) ((((unsigned long long)(target_)) << 32u) | (unsigned long long)(timeline_))

static int skeleton_editor_synced(void)
{
    return skeleton_editor_setting_on(R2D_SKELETON_SETTING_SYNC);
}

static void skeleton_editor_sync_found(const Reddo2dSkeleton *skeleton)
{
    const SkeletonEditor *const editor = &s_skeleton_editor;
    unsigned int count = 0u;
    for (unsigned int at = 0u; at < editor->graph_rows; at += 1u)
    {
        const R2dSkeletonGraphRow *const row = &editor->graph[at];
        const int curve = (row->kind == REDDO2D_DOPESHEET_TIMELINE) && (row->shown != 0u);
        const unsigned int target = curve ? EMBED_CALL(reddo2d_skeleton.found, Reddo2dSkeletonCfg,
                                                       .skeleton_read = skeleton, .name = row->record)
                                          : REDDO2D_NONE;
        s_sync_curves[count] = SYNC_PAIR(target, row->timeline);
        count += (target != REDDO2D_NONE) ? 1u : 0u;
    }
    // a table that no sort put in order keeps no curve, and so the Dopesheet shows no key
    s_sync_count = EMBED_CALL(r2d_skeleton_sorted.made, R2dSkeletonSortedCfg, .dst = s_sync_curves, .count = count,
                              .bytes = sizeof(unsigned long long), .order = r2d_skeleton_sorted.name_order,
                              .owner = g_skeleton_owner);
}

static int skeleton_editor_sync_kept(unsigned int target, unsigned int timeline)
{
    if (!skeleton_editor_synced())
    {
        return 1;
    }
    return EMBED_CALL(r2d_skeleton_sorted.held, R2dSkeletonSortedCfg, .src = s_sync_curves, .count = s_sync_count,
                      .bytes = sizeof(s_sync_curves[0]), .name = SYNC_PAIR(target, timeline), .wide = 1);
}

// The copy and the paste of the transforms of bones and attachments, and of the places of
// vertices, as in Spine. A copy takes the selected vertices, or else the selected bones and attachments. It keeps the
// values of each one, and its place in the world.
//
// A paste asks for World or Local first. Where the copy has each thing of the selection by its name, each takes its own
// values back. Else the first of the selection takes the first of the copy, and so on in the order of the hierarchy. A
// copy of one goes onto each of the selection.
//
// Vertices go onto the same count of vertices, in the order in which each selection took them.
//
// Setup mode writes the statements as one step of undo. In animate mode the values are changes of the bones, which Auto
// Key or K keys

// what the copy has: nothing or the keys of the Dopesheet, transforms, or vertices
#define TRANSFORMS_NONE 0u
#define TRANSFORMS_BONES 1u
#define TRANSFORMS_VERTICES 2u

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

static SkeletonTransforms s_transforms;
static R2dSkeletonVertexOrder s_transforms_order;
// the change of the last paste
static R2dSkeletonBonesSet s_transforms_set;
// the vertices of the copy as the read gives them
static Reddo2dEditVertices s_transforms_vertices;

static void skeleton_editor_order_followed(void)
{
    EMBED_CALL(r2d_skeleton_transform_copy.ordered, R2dSkeletonTransformCopyCfg, .shape = s_skeleton_editor.shape,
               .picks = s_skeleton_editor.vertex_picks, .order_out = &s_transforms_order);
}

// the press on the selection of `skeleton` in the pose `pose`, for each bone and each attachment of it
static SkeletonEditorPress transforms_press(const Reddo2dSkeleton *skeleton, const Reddo2dPose *pose)
{
    const unsigned long long line = skeleton_editor_cursor_line();
    const unsigned int bone = EMBED_CALL(reddo2d_skeleton_line.found, Reddo2dSkeletonLineCfg, .skeleton_read = skeleton,
                                         .kind = REDDO2D_SKELETON_BONE, .line = line);
    return (SkeletonEditorPress){.skeleton = skeleton,
                                 .pose = pose,
                                 .bone = bone,
                                 .attachment = REDDO2D_NONE,
                                 // a line of a text under REDDO2D_FILE_BYTES fits an unsigned int
                                 .line = (unsigned int)line,
                                 .tool = REDDO2D_TOOL_TRANSLATE,
                                 .axes = REDDO2D_AXES_LOCAL,
                                 .every = 1};
}

// The attachment `at` of the selection with its drag, NULL past the last. The attachment of the cursor is one also
// where the selection has no other thing
static const Reddo2dEditDrag *transforms_item(const SkeletonEditorPress *press, unsigned int at, unsigned int *own)
{
    static Reddo2dEditDrag s_alone;
    const SkeletonEditor *const editor = &s_skeleton_editor;
    const int alone = (editor->shape != 0u) && !skeleton_editor_picks_held();
    if (!alone)
    {
        return skeleton_editor_items_kept(at, own);
    }
    *own = (at == 0u) ? skeleton_editor_item_begun(press, editor->shape - 1u, &s_alone) : REDDO2D_NONE;
    return (*own != REDDO2D_NONE) ? &s_alone : NULL;
}

// the selected vertices of `skeleton` in the pose `pose` copied in the order of their selection
static void transforms_vertices_copied(const Reddo2dSkeleton *skeleton, const Reddo2dPose *pose)
{
    SkeletonTransforms *const transforms = &s_transforms;
    const unsigned int slot = s_skeleton_editor.shape - 1u;
    if ((slot >= skeleton->count.slots) || !EMBED_CALL(reddo2d_edit.vertices_taken, Reddo2dEditCfg, .pose_read = pose,
                                                       .slot = slot, .vertices_out = &s_transforms_vertices))
    {
        return;
    }
    const unsigned int count =
        EMBED_CALL(r2d_skeleton_transform_copy.places, R2dSkeletonTransformCopyCfg, .order = &s_transforms_order,
                   .vertices = &s_transforms_vertices, .bone = &pose->bones[skeleton->slots[slot].bone],
                   .world_out = transforms->world, .local_out = transforms->local);
    // with no place, the last copy stays
    if (count != 0u)
    {
        transforms->vertices = count;
        transforms->holds = TRANSFORMS_VERTICES;
    }
}

// the selected bones and attachments of `skeleton` in the pose `pose` copied. An empty selection keeps the last copy
static void transforms_bones_copied(const Reddo2dSkeleton *skeleton, const Reddo2dPose *pose)
{
    SkeletonTransforms *const transforms = &s_transforms;
    const SkeletonEditorPress press = transforms_press(skeleton, pose);
    skeleton_editor_bones_begun(&press);
    unsigned int own = REDDO2D_NONE;
    unsigned int other = REDDO2D_NONE;
    if ((skeleton_editor_bones_kept(0u, &own) == NULL) && (transforms_item(&press, 0u, &other) == NULL))
    {
        return;
    }
    transforms->bones.count = 0u;
    transforms->items.count = 0u;
    const Reddo2dEditDrag *kept = skeleton_editor_bones_kept(0u, &own);
    for (unsigned int at = 1u; kept != NULL; at += 1u)
    {
        EMBED_CALL(r2d_skeleton_transform_copy.put, R2dSkeletonTransformCopyCfg, .copied_out = &transforms->bones,
                   .name = skeleton->bones[own].name, .drag = kept);
        kept = skeleton_editor_bones_kept(at, &own);
    }
    kept = transforms_item(&press, 0u, &own);
    for (unsigned int at = 1u; kept != NULL; at += 1u)
    {
        EMBED_CALL(r2d_skeleton_transform_copy.put, R2dSkeletonTransformCopyCfg, .copied_out = &transforms->items,
                   .name = skeleton->slots[skeleton->attachments[own].slot].name, .drag = kept);
        kept = transforms_item(&press, at, &own);
    }
    transforms->holds = TRANSFORMS_BONES;
}

static void transforms_copied(const Reddo2dSkeleton *skeleton, void *context)
{
    R2dSkeletonVertexRead *const read = (R2dSkeletonVertexRead *)context;
    Reddo2dPose *const pose = skeleton_editor_pose_made(skeleton);
    if (pose == NULL)
    {
        return;
    }
    const unsigned int before = s_transforms.holds;
    s_transforms.holds = TRANSFORMS_NONE;
    if ((s_skeleton_editor.shape != 0u) && (s_transforms_order.count != 0u))
    {
        transforms_vertices_copied(skeleton, pose);
    }
    else
    {
        transforms_bones_copied(skeleton, pose);
    }
    read->answer = (s_transforms.holds != TRANSFORMS_NONE) ? 1u : 0u;
    s_transforms.holds = (read->answer != 0u) ? s_transforms.holds : before;
    g_platform_guard->buf_release(pose, g_skeleton_owner);
}

// the toast of the action `action` on the copy
static void transforms_toasted(const char *action)
{
    const SkeletonTransforms *const transforms = &s_transforms;
    const int vertices = transforms->holds == TRANSFORMS_VERTICES;
    const R2dSkeletonToast points = {
        .action = action, .things = {"Vertices", NULL}, .counts = {transforms->vertices, 0u}};
    const R2dSkeletonToast items = {.action = action,
                                    .things = {"Bones", "Attachments"},
                                    .counts = {transforms->bones.count, transforms->items.count}};
    skeleton_editor_toasted(vertices ? &points : &items);
}

int r2d_skeleton_transform_copied(const R2dSkeletonEditorCfg *args)
{
    skeleton_editor_order_followed();
    R2dSkeletonVertexRead read = {.use = transforms_copied};
    skeleton_editor_vertices_each(args->key, &read);
    if (read.answer != 0u)
    {
        transforms_toasted("Copy");
    }
    return read.answer != 0u;
}

static void skeleton_editor_transforms_dropped(void)
{
    s_transforms.holds = TRANSFORMS_NONE;
    s_transforms.asks = 0;
}

int r2d_skeleton_transform_asked(const R2dSkeletonEditorCfg *args)
{
    (void)args;
    skeleton_editor_order_followed();
    const SkeletonTransforms *const transforms = &s_transforms;
    const int counted = (transforms->holds == TRANSFORMS_VERTICES) && (s_skeleton_editor.shape != 0u) &&
                        (s_transforms_order.count == transforms->vertices);
    s_transforms.asks = counted || (transforms->holds == TRANSFORMS_BONES);
    return transforms->holds != TRANSFORMS_NONE;
}

static int skeleton_editor_transforms_asking(void)
{
    return s_transforms.asks;
}

void r2d_skeleton_transform_closed(const R2dSkeletonEditorCfg *args)
{
    (void)args;
    s_transforms.asks = 0;
}

// the bones of the selection put into the set of the paste in the axes `axes`, each under its parent after the change
static void transforms_bones_pasted(const SkeletonEditorPress *press, Reddo2dPose *pose, unsigned int axes)
{
    const Reddo2dSkeleton *const skeleton = press->skeleton;
    const R2dSkeletonTransformCopied *const copied = &s_transforms.bones;
    unsigned int own = REDDO2D_NONE;
    int named = 1;
    Reddo2dEditDrag *kept = skeleton_editor_bones_kept(0u, &own);
    for (unsigned int at = 1u; named && (kept != NULL); at += 1u)
    {
        named = EMBED_CALL(r2d_skeleton_transform_copy.named, R2dSkeletonTransformCopyCfg, .copied = copied,
                           .name = skeleton->bones[own].name);
        kept = skeleton_editor_bones_kept(at, &own);
    }
    kept = skeleton_editor_bones_kept(0u, &own);
    // the kept bones have the order of the table, and there a parent stands before its children
    for (unsigned int at = 1u; kept != NULL; at += 1u)
    {
        const Reddo2dEditTransform *const copy =
            EMBED_CALL(r2d_skeleton_transform_copy.given, R2dSkeletonTransformCopyCfg, .copied = copied, .at = at - 1u,
                       .name = skeleton->bones[own].name, .by_name = named);
        if (copy != NULL)
        {
            Reddo2dPoseValues values;
            EMBED_CALL(reddo2d_edit.begun, Reddo2dEditCfg, .pose_read = pose, .bone = own, .tool = press->tool,
                       .axes = press->axes, .drag = kept);
            const unsigned int changed = EMBED_CALL(reddo2d_edit_transform.pasted, Reddo2dEditCfg, .drag_read = kept,
                                                    .copy_read = copy, .axes = axes, .values_out = &values);
            skeleton_editor_bones_put(&s_transforms_set, own, &kept->local, &values, changed);
            pose->bones[own].local = values;
            EMBED_CALL(reddo2d_pose.world, Reddo2dPoseCfg, .pose = pose);
        }
        kept = skeleton_editor_bones_kept(at, &own);
    }
}

// the attachments of the selection put into the set of the paste, on the changed bones
static void transforms_items_pasted(const SkeletonEditorPress *press, unsigned int axes)
{
    const Reddo2dSkeleton *const skeleton = press->skeleton;
    const R2dSkeletonTransformCopied *const copied = &s_transforms.items;
    unsigned int own = REDDO2D_NONE;
    int named = 1;
    const Reddo2dEditDrag *kept = transforms_item(press, 0u, &own);
    for (unsigned int at = 1u; named && (kept != NULL); at += 1u)
    {
        named = EMBED_CALL(r2d_skeleton_transform_copy.named, R2dSkeletonTransformCopyCfg, .copied = copied,
                           .name = skeleton->slots[skeleton->attachments[own].slot].name);
        kept = transforms_item(press, at, &own);
    }
    kept = transforms_item(press, 0u, &own);
    for (unsigned int at = 1u; kept != NULL; at += 1u)
    {
        const char *const name = skeleton->slots[skeleton->attachments[own].slot].name;
        const Reddo2dEditTransform *const copy =
            EMBED_CALL(r2d_skeleton_transform_copy.given, R2dSkeletonTransformCopyCfg, .copied = copied, .at = at - 1u,
                       .name = name, .by_name = named);
        if (copy != NULL)
        {
            Reddo2dPoseValues values;
            const unsigned int changed = EMBED_CALL(reddo2d_edit_transform.pasted, Reddo2dEditCfg, .drag_read = kept,
                                                    .copy_read = copy, .axes = axes, .values_out = &values);
            skeleton_editor_items_put(&s_transforms_set, own, &kept->local, &values, changed);
        }
        kept = transforms_item(press, at, &own);
    }
}

// the set of the paste made for the selection of `skeleton`, in the axes `at` of the read
static void transforms_pasted(const Reddo2dSkeleton *skeleton, void *context)
{
    const R2dSkeletonVertexRead *const read = (const R2dSkeletonVertexRead *)context;
    Reddo2dPose *const pose = skeleton_editor_pose_made(skeleton);
    if (pose == NULL)
    {
        return;
    }
    const SkeletonEditorPress press = transforms_press(skeleton, pose);
    skeleton_editor_bones_begun(&press);
    s_transforms_set.line = skeleton_editor_bones_line();
    transforms_bones_pasted(&press, pose, read->at);
    skeleton_editor_bones_begun(&press);
    transforms_items_pasted(&press, read->at);
    g_platform_guard->buf_release(pose, g_skeleton_owner);
}

int r2d_skeleton_transform_pasted(const R2dSkeletonEditorCfg *args)
{
    SkeletonTransforms *const transforms = &s_transforms;
    if (!transforms->asks)
    {
        return 0;
    }
    transforms->asks = 0;
    if (transforms->holds == TRANSFORMS_VERTICES)
    {
        skeleton_editor_order_followed();
        const R2dSkeletonVertexOrder *const order = &s_transforms_order;
        if ((order->count != transforms->vertices) || (order->shape == 0u))
        {
            return 0;
        }
        const int world = args->axes == REDDO2D_AXES_WORLD;
        transforms_toasted("Paste");
        return skeleton_editor_vertices_pasted(
            args->key, &(R2dSkeletonVertexPaste){.vertex = order->vertex,
                                                 .count = order->count,
                                                 .places = world ? transforms->world : transforms->local,
                                                 .world = world});
    }
    s_transforms_set.count = 0u;
    s_transforms_set.items = 0u;
    R2dSkeletonVertexRead read = {.use = transforms_pasted, .at = args->axes};
    skeleton_editor_vertices_each(args->key, &read);
    if ((s_transforms_set.count == 0u) && (s_transforms_set.items == 0u))
    {
        return 0;
    }
    skeleton_editor_toasted(&(R2dSkeletonToast){.action = "Paste",
                                                .things = {"Bones", "Attachments"},
                                                .counts = {s_transforms_set.count, s_transforms_set.items}});
    const int changed = skeleton_editor_bones_changed(args->key, &s_transforms_set, VIEW_DRAG_NONE);
    skeleton_editor_compensate_released();
    // the bones on show follow the change of animate mode, also where no key takes it
    return changed || (s_skeleton_editor.mode == R2D_SKELETON_EDITOR_ANIMATE);
}

// The read of the text of a view into a skeleton, and the tree of the editor. The read counts
// the tables of the text first, then takes one temporary cell at that count, and gives it back after the use.
//
// The tree reads the text of the view on show at each new sheet. Its rows go first into a temporary cell at their
// count. Then each row goes into the table of the editor with the name that it shows, and the cell goes back. The
// table is a cell of the persistent tier, and a count past its room takes a larger cell

// Room in the table of the editor for `count` rows. 1, or 0 where the pool gives no larger cell and the table keeps its
// old rows
static int tree_room_taken(unsigned int count)
{
    SkeletonEditor *const editor = &s_skeleton_editor;
    if (count <= editor->tree_room)
    {
        return 1;
    }
    const size_t row_bytes = sizeof(R2dSkeletonTreeRow) + (3u * sizeof(unsigned int));
    char *const cell = g_platform_guard->persistent_buf_alloc((size_t)count * row_bytes, g_skeleton_owner);
    if (cell == NULL)
    {
        return 0;
    }
    if (editor->tree != NULL)
    {
        g_platform_guard->buf_release(editor->tree, g_skeleton_owner);
    }
    // The rows come first, then the shapes, the places and the rows on show. Each part is at the alignment of an
    // unsigned int
    editor->tree = (R2dSkeletonTreeRow *)(void *)cell;
    editor->tree_shapes = (unsigned int *)(void *)(cell + ((size_t)count * sizeof(R2dSkeletonTreeRow)));
    editor->tree_places = editor->tree_shapes + count;
    editor->tree_seen = editor->tree_places + count;
    editor->tree_room = count;
    return 1;
}

// The rows of the picked group, `slot`, event, constraint and skin found again in the rows of `skeleton`. An event, a
// constraint and a skin keep their pick by their name, as an edit of the text can move their place
static void tree_picks_found(const Reddo2dSkeleton *skeleton)
{
    SkeletonEditor *const editor = &s_skeleton_editor;
    editor->group_row = tree_row_kept(tree_row_placed(REDDO2D_TREE_GROUP, editor->group_picked));
    editor->slot_row = tree_row_kept(
        tree_row_placed(editor->slot_drawn ? REDDO2D_TREE_DRAWN : REDDO2D_TREE_SLOT, editor->slot_picked));
    editor->event_row = tree_row_kept(TREE_FOUND(r2d_skeleton_tree_find.named, .skeleton_read = skeleton,
                                                 .kind = REDDO2D_TREE_EVENT, .name = editor->event_name));
    editor->event_picked = (editor->event_row != REDDO2D_NONE) ? editor->tree_places[editor->event_row] : REDDO2D_NONE;
    const unsigned int constraint = TREE_FOUND(r2d_skeleton_tree_find.named, .skeleton_read = skeleton,
                                               .kind = REDDO2D_TREE_CONSTRAINT, .name = editor->constraint_name);
    editor->constraint_picked = (constraint < editor->rows) ? editor->tree_places[constraint] : REDDO2D_NONE;
    editor->skin_row = tree_row_kept(TREE_FOUND(r2d_skeleton_tree_find.named, .skeleton_read = skeleton,
                                                .kind = REDDO2D_TREE_SKIN, .name = editor->skin_picked));
}

// The rows of the tree of `skeleton` into a temporary cell at their count. The attachments of the active skin stand
// under their placeholders, and its bones and constraints under it. Each row goes into the table of the editor with
// the name that it shows, and the cell goes back
static void tree_rows_made(const Reddo2dSkeleton *skeleton, void *context)
{
    (void)context;
    SkeletonEditor *const editor = &s_skeleton_editor;
    skeleton_editor_skins_followed(skeleton);
    s_playback.own = skeleton->fps;
    // the tree takes the place of the active skin plus 1, and 0 for none
    const unsigned int skin = skeleton_editor_skin_of(skeleton);
    const unsigned int active = (skin != REDDO2D_NONE) ? (skin + 1u) : 0u;
    EMBED_CALL(reddo2d_pose.active, Reddo2dPoseCfg, .skeleton_read = skeleton, .skin = skin,
               .pins_read = s_skins.places, .pins = s_skins.count,
               .every_bone = !skeleton_editor_setting_on(R2D_SKELETON_SETTING_VIEWPORT_SKIN),
               .bones_out = editor->bones_shown, .constraints_out = editor->constraints_shown);
    const int hidden = skeleton_editor_setting_on(R2D_SKELETON_SETTING_TREE_SKIN);
    int skinned = 0;
    for (unsigned int at = 0u; at < skeleton->count.bones; at += 1u)
    {
        skinned = skinned || (skeleton->bones[at].value[REDDO2D_BONE_SKIN] != 0.0);
    }
    editor->bones_skinned = skinned;
    skeleton_editor_bone_keys_read(skeleton);
    const unsigned int plain =
        EMBED_CALL(reddo2d_skeleton.found, Reddo2dSkeletonCfg, .skeleton_read = skeleton, .name = "default");
    const int defaulted = (plain != REDDO2D_NONE) && (REDDO2D_SKELETON_KIND(plain) == REDDO2D_SKELETON_SKIN);
    editor->skin_plain = defaulted ? REDDO2D_SKELETON_INDEX(plain) : REDDO2D_NONE;
    skeleton_editor_skins_foreign(skeleton);
    const int every_skin = skeleton_editor_setting_on(R2D_SKELETON_SETTING_SKIN_ATTACHMENTS);
    char folder[PATH_MAX_LEN];
    skeleton_editor_folder(folder);
    EMBED_CALL(r2d_skeleton_media.followed, R2dSkeletonMediaCfg, .skeleton_read = skeleton, .folder = folder,
               .owner = g_skeleton_owner);
    R2dSkeletonMediaShown media;
    EMBED_CALL(r2d_skeleton_media.shown, R2dSkeletonMediaCfg, .shown_out = &media);
    const unsigned int count =
        EMBED_CALL(reddo2d_tree.counted, Reddo2dTreeCfg, .skeleton_read = skeleton, .active = active,
                   .opened = editor->skins_opened, .every_skin = (unsigned int)(every_skin != 0),
                   .images_read = media.files[REDDO2D_MEDIA_IMAGES], .audio_read = media.files[REDDO2D_MEDIA_AUDIO]);
    // the rows of the last read have the state of each arrow, and the room can take their cell away. The picked
    // attachment keeps its pick by its identity, as a new order of the slots moves its row
    const unsigned long long attachment =
        (editor->attachment_row < editor->rows) ? editor->tree[editor->attachment_row].id : 0ULL;
    const unsigned long long file = (editor->file_row < editor->rows) ? editor->tree[editor->file_row].id : 0ULL;
    const R2dSkeletonFolds folds = skeleton_editor_folds_taken();
    if ((count > R2D_SKELETON_EDITOR_TREE_ROWS) || !tree_room_taken(count))
    {
        EMBED_CALL(r2d_skeleton_tree_fold.ended, R2dSkeletonTreeFoldCfg, .folds = &folds, .owner = g_skeleton_owner);
        return;
    }
    Reddo2dTreeRow *const rows =
        g_platform_guard->temporary_buf_alloc((size_t)count * sizeof(Reddo2dTreeRow), g_skeleton_owner);
    if (rows == NULL)
    {
        // a larger cell holds no row yet
        editor->rows = 0u;
        editor->seen = 0u;
        EMBED_CALL(r2d_skeleton_tree_fold.ended, R2dSkeletonTreeFoldCfg, .folds = &folds, .owner = g_skeleton_owner);
        return;
    }
    editor->rows = EMBED_CALL(
        reddo2d_tree.rows, Reddo2dTreeCfg, .skeleton_read = skeleton, .rows_out = rows, .room = count,
        .deepest = R2D_SKELETON_EDITOR_TREE_DEEPEST, .active = active, .opened = editor->skins_opened,
        .bones_shown = hidden ? editor->bones_shown : NULL,
        .constraints_shown = hidden ? editor->constraints_shown : NULL, .every_skin = (unsigned int)(every_skin != 0),
        .images_read = media.files[REDDO2D_MEDIA_IMAGES], .audio_read = media.files[REDDO2D_MEDIA_AUDIO]);
    skeleton_editor_drawn_followed(skeleton);
    skeleton_editor_constraint_picks_followed(skeleton);
    editor->link_row = REDDO2D_NONE;
    const char *const hidden_skin =
        (skeleton_editor_setting_on(R2D_SKELETON_SETTING_SKIN_NAMES) && (skin != REDDO2D_NONE))
            ? skeleton->skins[skin].name
            : "";
    const char *const hidden_skeleton =
        skeleton_editor_setting_on(R2D_SKELETON_SETTING_SKELETON_NAMES) ? skeleton->name : "";
    // the rows under a skin follow its row, deeper than it
    int in_skin = 0;
    Reddo2dWarnings warnings;
    EMBED_CALL(reddo2d_warning.read, Reddo2dWarningCfg, .skeleton_read = skeleton, .warnings_out = &warnings);
    for (unsigned int at = 0u; at < editor->rows; at += 1u)
    {
        in_skin = (rows[at].kind == REDDO2D_TREE_SKIN) || (in_skin && (rows[at].depth > 1u));
        R2dSkeletonTreeRow *const row = &editor->tree[at];
        const R2dSkeletonTreeRowCfg from = {.skeleton_read = skeleton,
                                            .warnings_read = &warnings,
                                            .from = &rows[at],
                                            .row_read = row,
                                            .in_skin = in_skin,
                                            .every_skin = every_skin,
                                            .plain = editor->skin_plain,
                                            .active = skin,
                                            .hidden_skin = hidden_skin,
                                            .hidden_skeleton = hidden_skeleton,
                                            .media_read = &media};
        const R2dSkeletonTreeRow made = r2d_skeleton_tree_row.made(&from);
        *row = made;
        row->key_state = R2D_SKELETON_EDITOR_KEY_OFF;
        row->clip = R2D_SKELETON_TREE_CLIP_NONE;
        row->picked = 0u;
        editor->tree_places[at] = rows[at].place;
        editor->tree_shapes[at] = r2d_skeleton_tree_row.shape(&from);
        const unsigned int node = tree_row_node(at);
        R2dSkeletonTreeRelated related = {.from = &node, .from_count = 1u, .type = REDDO2D_NONE};
        r2d_skeleton_tree_related.found(skeleton, &related);
        row->related = related.types;
        skeleton_editor_link_found(at);
    }
    g_platform_guard->buf_release(rows, g_skeleton_owner);
    tree_picks_found(skeleton);
    tree_searched();
    skeleton_editor_replace_aged();
    skeleton_editor_picture_aged();
    skeleton_editor_folds_put(&folds);
    const unsigned int picked = TREE_FOUND(r2d_skeleton_tree_find.identified, .id = attachment);
    editor->attachment_row = (picked < editor->rows) ? picked : editor->attachment_row;
    editor->file_row = tree_row_kept(TREE_FOUND(r2d_skeleton_tree_find.identified, .id = file));
    EMBED_CALL(r2d_skeleton_tree_fold.ended, R2dSkeletonTreeFoldCfg, .folds = &folds, .owner = g_skeleton_owner);
    skeleton_editor_drawn_rows();
    skeleton_editor_hidden_read();
    skeleton_editor_visible_setup(skeleton);
    skeleton_editor_shape_followed(skeleton);
}

// the serial of the text that the rows come from
static unsigned long long s_tree_serial;

static void skeleton_editor_tree_read(void)
{
    DocumentMarks marks;
    s_tree_serial = document_marks(s_skeleton_editor.key, &marks) ? marks.serial : 0ULL;
    skeleton_editor_text_used(s_skeleton_editor.key, tree_rows_made, NULL, NULL);
}

static int skeleton_editor_tree_followed(void)
{
    SkeletonEditor *const editor = &s_skeleton_editor;
    DocumentMarks marks;
    // the first bake of a file gives its first rows
    if ((editor->rows == 0u) || !document_marks(editor->key, &marks) || (marks.serial == s_tree_serial))
    {
        return 0;
    }
    // Undo and redo can move the line of the statement that leads the selection. The selection keeps it by the identity
    // of its row while the cursor stands on it
    const unsigned int leads = tree_row_lined(R2D_SKELETON_TREE_KINDS_ALL, editor->pick_cursor + 1ULL);
    const unsigned long long lead = (leads < editor->rows) ? editor->tree[leads].id : 0ULL;
    skeleton_editor_tree_read();
    const unsigned long long line = skeleton_editor_cursor_line();
    for (unsigned int row = 0u; (lead != 0ULL) && (line != 0ULL) && (row < editor->rows); row += 1u)
    {
        const int stays = (editor->tree[row].id == lead) && ((unsigned long long)editor->tree[row].line == line);
        editor->pick_cursor = stays ? (line - 1ULL) : editor->pick_cursor;
    }
    return 1;
}

static int skeleton_editor_bone_shown(unsigned int bone)
{
    const unsigned long long *const bits = s_skeleton_editor.bones_shown;
    // a place past the bones has no bit, and so shows
    return (bone >= REDDO2D_BONES) || (((bits[bone >> 6u] >> (bone & 63u)) & 1ULL) != 0ULL);
}

static int skeleton_editor_active_kept(const Reddo2dSkeleton *skeleton, const Reddo2dKey *key)
{
    if (REDDO2D_SKELETON_KIND(key->target) == REDDO2D_SKELETON_BONE)
    {
        return skeleton_editor_bone_shown(REDDO2D_SKELETON_INDEX(key->target));
    }
    return !REDDO2D_TIMELINE_ATTACHED(key->timeline) ||
           skeleton_editor_setting_on(R2D_SKELETON_SETTING_SKIN_ATTACHMENTS) ||
           (key->skin == s_skeleton_editor.skin_plain) || (key->skin == skeleton_editor_skin_of(skeleton));
}

// The number fields of the transform tools in the toolbar, as in Spine. They show the values
// of the selected bone or attachment in the picked axes. Rotate has one, and Translate, Scale and Shear have two each
// (edit.h).
//
// A press opens a field with its number selected. Enter or Tab puts the text. A `+` before a number adds it to the
// value, `+-` takes it away, `*` multiplies and `/` divides. The arrow keys, the wheel over a field and a drag up or
// down change the value by steps, and Shift makes the steps smaller. With no field open, the arrow keys change the
// value of the picked tool. Left and Right take the first number, and Up and Down the second.
//
// Scale in the axes World shows the scale of the bone with that of its parents. While a field of Scale is open, both
// show the scale of the bone alone, and a change works on that.
// A change works on each selected bone and attachment, with the number of each. In the axes World, a bone under another
// selected bone moves with it where the change adds to a place.
//
// In setup mode the statement of the bone takes the value, and Rotate shows 0 to 360. In animate mode the value is a
// change of the bone, which Auto Key or K keys, as a drag in the viewport is (skeleton_editor.c)

// the marks of what the last read saw
#define VALUES_MARKS 8u
// the kinds of a selection with numbers: a bone, a region, and an attachment with vertices
#define VALUES_BONE 0u
#define VALUES_REGION 1u
#define VALUES_VERTICES 2u
// the pixels of a drag for one step of the value
#define VALUES_PIXELS 4.0f
// the share of a step with Shift
#define VALUES_FINE 0.1f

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

static SkeletonValues s_values;
// the change of the last put, for each bone that takes it
static R2dSkeletonBonesSet s_values_set;

// The read of the text for a bone: the line of its statement from 0. For a put, 1, the field and its number for an
// attachment. For a bone comes the act on the number, one of `=`, `+`, `*` and `/`. The number that it
// takes follows, and whether the put is a further move of a drag. Then come whether the text has the bone, its kind of
// VALUES_*, and its drag at the begin. Last come its place, its new values, and the bits of those that change
typedef struct
{
    unsigned long long line;
    int puts;
    unsigned int at;
    float number;
    char act;
    float operand;
    int continues;
    int found;
    unsigned int kind;
    int together;
    Reddo2dEditDrag drag;
    Reddo2dPoseValues values;
    unsigned int changed;
} ValuesRead;

// the axes of the number of the field `at` that a change works on
static unsigned int values_axes(unsigned int at)
{
    return EMBED_CALL(r2d_skeleton_value_field.axes, R2dSkeletonValueFieldCfg, .at = at,
                      .axes = s_skeleton_editor.axes);
}

// the number `number` of the field `at` as the fields show it in the mode on show
static float values_shown(unsigned int at, float number)
{
    return EMBED_CALL(r2d_skeleton_value_field.shown, R2dSkeletonValueFieldCfg, .at = at, .number = number,
                      .setup = s_skeleton_editor.mode == R2D_SKELETON_EDITOR_SETUP);
}

// The new values of the bone or the attachment that `drag` keeps, after the act of `read` on its own number, into
// `values`. The answer has the bits of those that change
static unsigned int values_one_put(const Reddo2dPose *pose, const ValuesRead *read, Reddo2dEditDrag *drag,
                                   Reddo2dPoseValues *values)
{
    const SkeletonEditor *const editor = &s_skeleton_editor;
    return EMBED_CALL(r2d_skeleton_value_field.put, R2dSkeletonValueFieldCfg, .pose = pose, .drag = drag,
                      .at = read->at, .axes = editor->axes, .setup = editor->mode == R2D_SKELETON_EDITOR_SETUP,
                      .act = read->act, .operand = read->operand, .values_out = values);
}

// each kept attachment of the selection put into the set of the put `read`
static void values_items_put(const Reddo2dPose *pose, const ValuesRead *read)
{
    unsigned int own = REDDO2D_NONE;
    Reddo2dEditDrag *kept = skeleton_editor_items_kept(0u, &own);
    for (unsigned int at = 1u; kept != NULL; at += 1u)
    {
        Reddo2dPoseValues values;
        const unsigned int changed = values_one_put(pose, read, kept, &values);
        skeleton_editor_items_put(&s_values_set, own, &kept->local, &values, changed);
        kept = skeleton_editor_items_kept(at, &own);
    }
}

// The set of a put of `read` on the bone `bone`, or REDDO2D_NONE for an attachment, and on the rest of the selection.
// An act that adds works from the selection as it was at the first move. Else each one takes its number under its
// parent after the change of that parent
static void values_set_made(const Reddo2dSkeleton *skeleton, Reddo2dPose *pose, const ValuesRead *read,
                            unsigned int bone)
{
    const int adds = read->act == '+';
    const SkeletonEditorPress press = {
        .skeleton = skeleton,
        .pose = pose,
        .bone = bone,
        .attachment = REDDO2D_NONE,
        // a line of a text under REDDO2D_FILE_BYTES fits an unsigned int
        .line = (unsigned int)read->line + 1u,
        .tool = EMBED_CALL(r2d_skeleton_value_field.tool, R2dSkeletonValueFieldCfg, .at = read->at),
        .axes = s_skeleton_editor.axes,
        .every = !adds};
    if (!read->continues)
    {
        skeleton_editor_bones_begun(&press);
    }
    s_values_set.count = 0u;
    s_values_set.items = 0u;
    s_values_set.line = skeleton_editor_bones_line();
    unsigned int own = REDDO2D_NONE;
    Reddo2dEditDrag *kept = skeleton_editor_bones_kept(0u, &own);
    // the kept bones have the order of the table, and there a parent stands before its children
    for (unsigned int at = 1u; kept != NULL; at += 1u)
    {
        if (!adds)
        {
            EMBED_CALL(reddo2d_edit.begun, Reddo2dEditCfg, .pose_read = pose, .bone = own, .tool = press.tool,
                       .axes = press.axes, .drag = kept);
        }
        Reddo2dPoseValues values;
        const unsigned int changed = values_one_put(pose, read, kept, &values);
        skeleton_editor_bones_put(&s_values_set, own, &kept->local, &values, changed);
        if (!adds)
        {
            pose->bones[own].local = values;
            EMBED_CALL(reddo2d_pose.world, Reddo2dPoseCfg, .pose = pose);
        }
        kept = skeleton_editor_bones_kept(at, &own);
    }
    if (!adds)
    {
        // the attachments take their numbers on the changed bones
        skeleton_editor_bones_begun(&press);
    }
    values_items_put(pose, read);
}

// The bone whose statement is at the line of the read, posed as the editor shows it. Else it is the region there in
// setup mode, or else the selected attachment with vertices.
// A put takes its new values, and else the fields take its numbers
static void values_posed(const Reddo2dSkeleton *skeleton, void *context)
{
    ValuesRead *const read = (ValuesRead *)context;
    // the lines of a skeleton count from 1
    const unsigned int bone = EMBED_CALL(reddo2d_skeleton_line.found, Reddo2dSkeletonLineCfg, .skeleton_read = skeleton,
                                         .kind = REDDO2D_SKELETON_BONE, .line = read->line + 1ULL);
    unsigned int region = REDDO2D_NONE;
    const unsigned int regions =
        (s_skeleton_editor.mode == R2D_SKELETON_EDITOR_SETUP) ? skeleton->count.attachments : 0u;
    for (unsigned int at = 0u; at < regions; at += 1u)
    {
        const Reddo2dAttachment *const attachment = &skeleton->attachments[at];
        const int own = ((unsigned long long)attachment->line == (read->line + 1ULL)) &&
                        (attachment->type == REDDO2D_ATTACHMENT_REGION);
        region = own ? at : region;
    }
    const int owned = (bone != REDDO2D_NONE) || (region != REDDO2D_NONE);
    Reddo2dPose *const pose = (owned || (s_skeleton_editor.shape != 0u)) ? skeleton_editor_pose_made(skeleton) : NULL;
    if (pose == NULL)
    {
        return;
    }
    Reddo2dEditDrag *const drag = &read->drag;
    const unsigned int tool = EMBED_CALL(r2d_skeleton_value_field.tool, R2dSkeletonValueFieldCfg, .at = read->at);
    int found = 1;
    if (bone != REDDO2D_NONE)
    {
        EMBED_CALL(reddo2d_edit.begun, Reddo2dEditCfg, .pose_read = pose, .bone = bone, .tool = tool,
                   .axes = s_skeleton_editor.axes, .drag = drag);
    }
    else if (region != REDDO2D_NONE)
    {
        found = EMBED_CALL(reddo2d_edit_region.begun, Reddo2dEditCfg, .pose_read = pose, .attachment = region,
                           .tool = tool, .axes = s_skeleton_editor.axes, .drag = drag);
    }
    else
    {
        found = skeleton_editor_vertices_numbered(skeleton, pose, s_skeleton_editor.shape - 1u,
                                                  s_skeleton_editor.vertex_picks, drag);
    }
    read->together = (bone != REDDO2D_NONE) || skeleton_editor_picks_several();
    if (found && read->puts && read->together)
    {
        values_set_made(skeleton, pose, read, bone);
    }
    else if (found && read->puts)
    {
        read->changed =
            EMBED_CALL(reddo2d_edit_values.put, Reddo2dEditCfg, .pose_read = pose, .drag = drag, .tool = tool,
                       .axes = s_skeleton_editor.axes,
                       .options = EMBED_CALL(r2d_skeleton_value_field.second, R2dSkeletonValueFieldCfg, .at = read->at),
                       .x = read->number, .values_out = &read->values);
    }
    else if (found)
    {
        s_values.drag = *drag;
        EMBED_CALL(r2d_skeleton_value_field.read, R2dSkeletonValueFieldCfg, .pose = pose, .drag = drag,
                   .setup = s_skeleton_editor.mode == R2D_SKELETON_EDITOR_SETUP, .numbers_out = &s_values.numbers);
    }

    const unsigned int attached = (region != REDDO2D_NONE) ? VALUES_REGION : VALUES_VERTICES;
    read->kind = (bone != REDDO2D_NONE) ? VALUES_BONE : attached;
    read->found = found;
    g_platform_guard->buf_release(pose, g_skeleton_owner);
}

static int skeleton_editor_values_followed(void)
{
    const SkeletonEditor *const editor = &s_skeleton_editor;
    // a playback shows a new frame each few milliseconds, and the fields follow it as it stops
    if (editor->playing || (editor->key[0] == '\0'))
    {
        return 0;
    }
    DocumentMarks marks;
    Position cursor = {0ULL, 0ULL};
    const int placed = document_marks(editor->key, &marks) &&
                       EMBED_CALL(view_cursor_table.cursor, ViewCursorCfg, .key = editor->key, .cursor = &cursor);
    const unsigned long long seen[VALUES_MARKS] = {placed ? marks.serial : 0ULL,
                                                   placed ? (cursor.line + 1ULL) : 0ULL,
                                                   editor->mode,
                                                   skeleton_editor_place(),
                                                   s_skins.serial,
                                                   editor->change_serial,
                                                   editor->count,
                                                   editor->shape};
    if ((EMBED_CALL(memor.cmp, MemoriaCfg, .src = seen, .other = s_values.marks, .bytes = sizeof(seen)) == 0) &&
        (EMBED_CALL(memor.cmp, MemoriaCfg, .src = editor->vertex_picks, .other = s_values.picks,
                    .bytes = sizeof(s_values.picks)) == 0))
    {
        return 0;
    }
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = s_values.marks, .src = seen, .bytes = sizeof(seen));
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = s_values.picks, .src = editor->vertex_picks,
               .bytes = sizeof(s_values.picks));
    ValuesRead read = {.line = cursor.line};
    if (placed)
    {
        skeleton_editor_text_used(editor->key, values_posed, &read, NULL);
    }
    const int changes = read.found || s_values.present;
    s_values.present = read.found;
    s_values.kind = read.kind;
    s_values.line = cursor.line;
    return changes;
}

static const Reddo2dEditDrag *skeleton_editor_values_drag(unsigned int *attached)
{
    // the kinds of a selection with numbers are those of the handles
    _Static_assert((VALUES_BONE == 0u) && (VALUES_REGION == R2D_SKELETON_HANDLE_REGION) &&
                       (VALUES_VERTICES == R2D_SKELETON_HANDLE_VERTICES),
                   "skeleton_editor.c: the kinds are the attachments of the handles");
    *attached = s_values.kind;
    return s_values.present ? &s_values.drag : NULL;
}

// 1 where the toolbar shows the field `at`. An attachment has no shear
static int values_showing(unsigned int at)
{
    return s_values.present && (at < R2D_SKELETON_VALUES) && (s_skeleton_editor.axes < R2D_SKELETON_VALUE_AXES) &&
           ((s_values.kind == VALUES_BONE) ||
            (EMBED_CALL(r2d_skeleton_value_field.tool, R2dSkeletonValueFieldCfg, .at = at) != REDDO2D_TOOL_SHEAR));
}

static void skeleton_editor_values_shown(const char **texts)
{
    const SkeletonEditor *const editor = &s_skeleton_editor;
    // the open field, where it is one of the two of Scale
    const int scales = editor->field_open && (editor->field >= R2D_SKELETON_FIELD_VALUES) &&
                       (EMBED_CALL(r2d_skeleton_value_field.tool, R2dSkeletonValueFieldCfg,
                                   .at = editor->field - R2D_SKELETON_FIELD_VALUES) == REDDO2D_TOOL_SCALE);
    for (unsigned int at = 0u; at < R2D_SKELETON_VALUES; at += 1u)
    {
        texts[at] = values_showing(at) ? s_values.numbers.text[scales ? values_axes(at) : editor->axes][at] : NULL;
    }
}

// The act `act` with the number `operand` on the field `at` as the step of undo `drag`, from the number `base` that it
// shows. With `continues` at 1, the put is a further move of a drag of the field. 1 where the selection changed
static int values_put(unsigned int at, char act, float operand, float base, unsigned int drag, int continues)
{
    const SkeletonEditor *const editor = &s_skeleton_editor;
    const int setup = editor->mode == R2D_SKELETON_EDITOR_SETUP;
    ValuesRead read = {.line = s_values.line,
                       .puts = 1,
                       .at = at,
                       .number = values_shown(at, EMBED_CALL(r2d_skeleton_number.acted, R2dSkeletonNumberCfg,
                                                             .act = act, .number = base, .operand = operand)),
                       .act = act,
                       .operand = operand,
                       .continues = continues};
    if (s_values.present)
    {
        skeleton_editor_text_used(editor->key, values_posed, &read, NULL);
    }
    if (!read.found)
    {
        return 0;
    }
    int changed = 1;
    if (read.together)
    {
        // the bones on show follow the change of animate mode, also where no key takes it
        changed = skeleton_editor_bones_changed(editor->key, &s_values_set, drag) || !setup;
        // the drag of a field keeps its press until the release
        if (s_values.held == 0u)
        {
            skeleton_editor_compensate_released();
        }
    }
    else if (read.kind == VALUES_VERTICES)
    {
        changed = skeleton_editor_vertices_number_put(
            editor->key, EMBED_CALL(r2d_skeleton_value_field.tool, R2dSkeletonValueFieldCfg, .at = at), &read.drag,
            &read.values, continues);
        // the drag of a field keeps its press until the release
        if (s_values.held == 0u)
        {
            skeleton_editor_vertices_released();
        }
    }
    else
    {
        skeleton_editor_region_snapped(&read.values, read.changed);
        changed = skeleton_editor_line_written(editor->key, read.line, &read.values, read.changed, drag);
    }
    (void)skeleton_editor_values_followed();
    return changed;
}

static const char *skeleton_editor_value_text(unsigned int at)
{
    return values_showing(at) ? s_values.numbers.text[values_axes(at)][at] : NULL;
}

static int skeleton_editor_value_typed(unsigned int at, const char *text, unsigned long long length)
{
    if (skeleton_editor_value_text(at) == NULL)
    {
        return 0;
    }
    const float value = s_values.numbers.number[values_axes(at)][at];
    char act = '=';
    float number = 0.0f;
    return EMBED_CALL(r2d_skeleton_number.read, R2dSkeletonNumberCfg, .text = text, .length = length, .act_out = &act,
                      .number_out = &number) &&
           values_put(at, act, number, value, VIEW_DRAG_NONE, 0);
}

static int skeleton_editor_value_stepped(unsigned int at, float steps, int fine)
{
    if (skeleton_editor_value_text(at) == NULL)
    {
        return 0;
    }
    const float step =
        EMBED_CALL(r2d_skeleton_value_field.step, R2dSkeletonValueFieldCfg, .at = at) * (fine ? VALUES_FINE : 1.0f);
    return values_put(at, '+', steps * step, s_values.numbers.number[values_axes(at)][at], VIEW_DRAG_NONE, 0);
}

void r2d_skeleton_value_pressed(const R2dSkeletonEditorCfg *args)
{
    s_values.held = 0u;
    if (skeleton_editor_value_text(args->at) == NULL)
    {
        return;
    }
    EMBED_CALL(r2d_skeleton_field.opened, R2dSkeletonEditorCfg, .at = R2D_SKELETON_FIELD_VALUES + args->at);
    s_values.held = args->at + 1u;
    s_values.from = args->y;
    s_values.base = s_values.numbers.number[values_axes(args->at)][args->at];
    s_values.steps = 0.0f;
    s_values.moved = 0;
    s_values.written = 0;
}

int r2d_skeleton_value_held(const R2dSkeletonEditorCfg *args)
{
    (void)args;
    return s_values.held != 0u;
}

int r2d_skeleton_value_dragged(const R2dSkeletonEditorCfg *args)
{
    if (s_values.held == 0u)
    {
        return 0;
    }
    const unsigned int at = s_values.held - 1u;
    const float share = ((args->keep & REDDO2D_EDIT_ANGLE) != 0u) ? VALUES_FINE : 1.0f;
    // up on the screen is a smaller y, and it makes the value greater
    const float steps = arith_round_f32((s_values.from - args->y) / VALUES_PIXELS) * share;
    if (steps == s_values.steps)
    {
        return 0;
    }
    // the drag shows its value in place of the open field
    EMBED_CALL(r2d_skeleton_field.closed, R2dSkeletonEditorCfg, .key = NULL);
    s_values.steps = steps;
    const int changed =
        values_put(at, '+', steps * EMBED_CALL(r2d_skeleton_value_field.step, R2dSkeletonValueFieldCfg, .at = at),
                   s_values.base, s_values.written ? VIEW_DRAG_MOVED : VIEW_DRAG_BEGUN, s_values.moved);
    s_values.moved = 1;
    s_values.written = s_values.written || changed;
    return changed;
}

int r2d_skeleton_value_turned(const R2dSkeletonEditorCfg *args)
{
    EMBED_CALL(r2d_skeleton_field.closed, R2dSkeletonEditorCfg, .key = NULL);
    // the wheel up turns a count of rows below 0, and it makes the value greater
    const float steps = (args->rows < 0) ? 1.0f : -1.0f;
    return (args->rows != 0) && skeleton_editor_value_stepped(args->at, steps, (args->keep & REDDO2D_EDIT_ANGLE) != 0u);
}

int r2d_skeleton_value_keyed(const R2dSkeletonEditorCfg *args)
{
    // each arrow key, with 1 for the second number of the tool, its steps, and 1 for the smaller steps of Shift
    static const struct
    {
        const char *name;
        unsigned int second;
        float steps;
        int fine;
    } s_arrows[8] = {{"Up", 1u, 1.0f, 0},          {"Down", 1u, -1.0f, 0},      {"Right", 0u, 1.0f, 0},
                     {"Left", 0u, -1.0f, 0},       {"Shift+Up", 1u, 1.0f, 1},   {"Shift+Down", 1u, -1.0f, 1},
                     {"Shift+Right", 0u, 1.0f, 1}, {"Shift+Left", 0u, -1.0f, 1}};
    const unsigned int tool = s_skeleton_editor.tool;
    if ((tool >= REDDO2D_TOOLS) || !s_values.present)
    {
        return 0;
    }
    int answer = 0;
    for (unsigned int each = 0u; each < 8u; each += 1u)
    {
        if (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = args->name, .other = s_arrows[each].name, .cap = 16ULL))
        {
            const unsigned int at = (tool == REDDO2D_TOOL_ROTATE) ? 0u : ((2u * tool) - 1u + s_arrows[each].second);
            // a place grows down the screen, and Up moves the bone up
            const int down = (tool == REDDO2D_TOOL_TRANSLATE) && (s_arrows[each].second != 0u);
            const float steps = down ? -s_arrows[each].steps : s_arrows[each].steps;
            answer = skeleton_editor_value_stepped(at, steps, s_arrows[each].fine) ? 2 : 1;
        }
    }
    return answer;
}

static void skeleton_editor_values_released(void)
{
    s_values.held = 0u;
}

// The selected path, `boundingbox`, clip or mesh of the skeleton editor, and the drag of
// its vertices. A press on a vertex of an outline selects its attachment and the vertex. With Ctrl, the press puts the
// vertex into the selection or out of it. A press on the row of the attachment in the tree selects it too.
//
// A press without Ctrl begins a drag of the selected vertices (edit.h). Each move reads the text of the view once and
// poses it. In setup mode, the block of the attachment then takes its new lines of `vertices` as one replace. In
// animate mode, the attachment takes a deform (skeleton_editor.c). The writes of one drag undo as one step.
//
// The selection holds its `slot`, and each read of the tree follows the attachment that the `slot` shows. A region is a
// selection too, with no vertices, and its drag changes its statement (skeleton_editor.c)

// The drag that a press began: whether one holds, and whether a write of it went to the view. The line of the
// statement of the attachment from 1 follows. Where that is the parent of a selected linked mesh, the line of the
// linked mesh comes next, else 0. Then comes the place of the press.
//
// Then come whether the drag is of a tool on
// the whole selection, whether it left the press, and the reach of the press. The tool, the axes, and the origin of a
// tool that a number moves come after it. The rotation and the scale of a mesh at
// the press follow. The drag of the edit and the vertices of a move come next. The paste ends the record, NULL for a
// drag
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

static SkeletonVertexDrag s_vertex_drag;

// the attachment of a path, a `boundingbox`, a clip, a mesh, a linked mesh or a region
static int vertices_typed(unsigned int type)
{
    return (type == REDDO2D_ATTACHMENT_PATH) || (type == REDDO2D_ATTACHMENT_BOUNDINGBOX) ||
           (type == REDDO2D_ATTACHMENT_CLIPPING) || (type == REDDO2D_ATTACHMENT_MESH) ||
           (type == REDDO2D_ATTACHMENT_LINKEDMESH) || (type == REDDO2D_ATTACHMENT_REGION);
}

static void skeleton_editor_shape_cleared(void)
{
    SkeletonEditor *const editor = &s_skeleton_editor;
    editor->shape = 0u;
    editor->path_editing = 0;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = editor->vertex_picks, .val = 0, .bytes = sizeof(editor->vertex_picks));
}

// the `slot` `slot` selected, with no vertex selected where the selection changes
static void vertices_shaped(unsigned int slot)
{
    if (s_skeleton_editor.shape != (slot + 1u))
    {
        skeleton_editor_shape_cleared();
        s_skeleton_editor.shape = slot + 1u;
    }
}

static Reddo2dPose *skeleton_editor_pose_made(const Reddo2dSkeleton *skeleton)
{
    Reddo2dPose *const pose = g_platform_guard->temporary_buf_alloc(sizeof(Reddo2dPose), g_skeleton_owner);
    if (pose != NULL)
    {
        skeleton_editor_posed(skeleton, pose);
    }
    return pose;
}

static unsigned int skeleton_editor_vertices_shown(const Reddo2dSkeleton *skeleton, const Reddo2dPose *pose)
{
    const unsigned int slot = s_skeleton_editor.shape - 1u;
    return ((s_skeleton_editor.shape != 0u) && (slot < skeleton->count.slots)) ? pose->slots[slot].attachment
                                                                               : REDDO2D_NONE;
}

// the type of the attachment `attachment` of the selection kept, and whether a path closes and has a constant speed
static void vertices_kept(const Reddo2dAttachment *attachment)
{
    SkeletonEditor *const editor = &s_skeleton_editor;
    // a linked mesh has the vertices of its parent, and the tools take it as a mesh
    editor->shape_type =
        (attachment->type == REDDO2D_ATTACHMENT_LINKEDMESH) ? REDDO2D_ATTACHMENT_MESH : attachment->type;
    editor->shape_closed = (attachment->value[REDDO2D_ATTACHMENT_CLOSED] != 0.0) ? 1u : 0u;
    editor->shape_constant = (attachment->value[REDDO2D_ATTACHMENT_CONSTANT_SPEED] != 0.0) ? 1u : 0u;
}

static void skeleton_editor_shape_followed(const Reddo2dSkeleton *skeleton)
{
    SkeletonEditor *const editor = &s_skeleton_editor;
    skeleton_editor_camera_followed(skeleton);

    skeleton_editor_mesh_followed(skeleton);
    skeleton_editor_resize_followed(skeleton);
    if (editor->shape == 0u)
    {
        skeleton_editor_wires_read(skeleton, REDDO2D_NONE);
        return;
    }
    Reddo2dPose *const pose = skeleton_editor_pose_made(skeleton);
    const unsigned int at = (pose != NULL) ? skeleton_editor_vertices_shown(skeleton, pose) : REDDO2D_NONE;
    if (pose != NULL)
    {
        g_platform_guard->buf_release(pose, g_skeleton_owner);
    }
    if ((at == REDDO2D_NONE) || !vertices_typed(skeleton->attachments[at].type))
    {
        skeleton_editor_shape_cleared();
        skeleton_editor_wires_read(skeleton, REDDO2D_NONE);
        return;
    }
    vertices_kept(&skeleton->attachments[at]);
    skeleton_editor_wires_read(skeleton, at);
}

static void skeleton_editor_vertices_write_emptied(void)
{
    s_vertex_write.made = 0;
}

static Reddo2dEditVertices *skeleton_editor_vertices_made(void)
{
    return &s_vertex_drag.made;
}

static void skeleton_editor_vertices_each(const char *key, R2dSkeletonVertexRead *read)
{
    read->run.owner = g_skeleton_owner;
    (void)EMBED_CALL(document_key.text_each, DocumentKeyCfg, .key = key, .each = r2d_skeleton_vertex_text_read,
                     .context = read);
}

static int skeleton_editor_vertices_replaced(const char *key, unsigned int drag)
{
    R2dSkeletonVertexWrite *const write = &s_vertex_write;
    const int made = write->made;
    // the write goes to the view once
    write->made = 0;
    if (!made || !write->differs)
    {
        return 0;
    }
    const ViewInput replaced = {.type = VIEW_REPLACE,
                                .text = write->put,
                                .length = write->length,
                                .from = {write->first, 0ULL},
                                .to = {write->last, write->units},
                                .drag = drag};
    char why[ERR_MSG_MAX_LEN];
    VerbaLinea err_msg = mmgr_line_over(why, sizeof(why));
    if (EMBED_CALL(view_input_table.input, ViewInputCfg, .key = key, .input = &replaced, .err_msg = &err_msg) == 0)
    {
        return 0;
    }
    const int linked = s_vertex_drag.held && (s_vertex_drag.linked != 0ULL);
    if (linked && (s_vertex_drag.linked > write->first))
    {
        // the linked mesh after its parent takes a new line where the block of the parent has a new count of lines
        unsigned long long ends = 0ULL;
        unsigned long long units = 0ULL;
        ends = EMBED_CALL(r2d_skeleton_run.end, R2dSkeletonRunCfg, .text = write->put, .length = write->length,
                          .units_out = &units);
        s_vertex_drag.linked += ends - (write->last - write->first);
    }
    // the cursor stays on the statement of the attachment, and its row in the tree stays lit
    const ViewInput placed = {
        .type = VIEW_POSITION, .row = linked ? (s_vertex_drag.linked - 1ULL) : write->first, .column = 0ULL};
    (void)EMBED_CALL(view_input_table.input, ViewInputCfg, .key = key, .input = &placed, .err_msg = &err_msg);
    return 1;
}

// The line of the statement of the attachment of the selection found, and the drag begun where the read asks
static void vertices_begun(const Reddo2dSkeleton *skeleton, void *context)
{
    R2dSkeletonVertexRead *const read = (R2dSkeletonVertexRead *)context;
    Reddo2dPose *const pose = skeleton_editor_pose_made(skeleton);
    if (pose == NULL)
    {
        return;
    }
    const unsigned int at = skeleton_editor_vertices_shown(skeleton, pose);
    read->found = (at != REDDO2D_NONE) ? skeleton->attachments[at].line : 0u;
    if (at != REDDO2D_NONE)
    {
        vertices_kept(&skeleton->attachments[at]);
    }

    if (read->begins && (at != REDDO2D_NONE) && (skeleton->attachments[at].type == REDDO2D_ATTACHMENT_REGION))
    {
        (void)skeleton_editor_region_grabbed(skeleton, pose, at, read->x, read->y);
    }
    else if (read->begins && (at != REDDO2D_NONE))
    {
        // the first drag of a new vertex takes no other vertex along
        const Reddo2dEditSoft soft = skeleton_editor_soft();
        s_vertex_drag.held =
            EMBED_CALL(reddo2d_edit.vertices_begun, Reddo2dEditCfg, .pose_read = pose,
                       .slot = s_skeleton_editor.shape - 1u, .vertex_picks = s_skeleton_editor.vertex_picks,
                       .places_read = skeleton_editor_origin_given(), .soft_read = s_vertex_drag.written ? NULL : &soft,
                       .x = read->x, .y = read->y, .vertex_drag = &s_vertex_drag.drag);
        // the vertices of a linked mesh go to its parent
        const Reddo2dAttachment *const source = &skeleton->attachments[s_vertex_drag.drag.press.attachment];
        s_vertex_drag.line = source->line;
        s_vertex_drag.linked = (source->line != read->found) ? read->found : 0u;
        const double *const value = source->value;
        // the rotation and the scale of a mesh are far inside the range of a float
        s_vertex_drag.transform[0] = (float)value[REDDO2D_ATTACHMENT_ROTATION];
        s_vertex_drag.transform[1] = (float)value[REDDO2D_ATTACHMENT_SCALE_X];
        s_vertex_drag.transform[2] = (float)value[REDDO2D_ATTACHMENT_SCALE_Y];
    }
    g_platform_guard->buf_release(pose, g_skeleton_owner);
}

// The nearest vertex to the place of `args` inside its grip, among the vertices of each outline on show. Where `own`
// is 1, only the outline of the selection counts. A mesh shows its vertices to a press only while it is the selection,
// and a region has none.
// The `slot` and the vertex go into `slot_out` and `vertex_out`
static void vertices_nearest(const R2dSkeletonEditorCfg *args, int own, unsigned int *slot_out,
                             unsigned int *vertex_out)
{
    const SkeletonEditor *const editor = &s_skeleton_editor;
    // hidden outlines, and outlines with their selection off, take a press only as the selection
    const int others = !own && skeleton_editor_option_on(R2D_SKELETON_OPTION_OTHERS, R2D_SKELETON_OPTION_SELECT) &&
                       skeleton_editor_option_on(R2D_SKELETON_OPTION_OTHERS, R2D_SKELETON_OPTION_SHOW);
    // with no selection, the `slot` is past each `slot` of the skeleton
    EMBED_CALL(r2d_skeleton_frame_outline.vertex, R2dSkeletonFrameOutlineCfg, .outlines_read = editor->outlines,
               .count = editor->outline_count, .places_read = editor->outline_places, .foreign_read = s_skins.foreign,
               .slot = editor->shape - 1u, .others = others, .x = args->x, .y = args->y, .grip = args->grip,
               .slot_out = slot_out, .vertex_out = vertex_out);
}

// The drag at the press `x`, `y`, with no vertex in it yet. With `written` at 1, its first move joins the last write
static void vertices_drag_put(float x, float y, int written)
{
    skeleton_editor_region_released();
    s_vertex_drag.held = 0;
    s_vertex_drag.tooled = 0;
    s_vertex_drag.moved = 0;
    s_vertex_drag.written = written;
    s_vertex_drag.tool = s_skeleton_editor.tool;
    s_vertex_drag.axes = s_skeleton_editor.axes;
    s_vertex_drag.x = x;
    s_vertex_drag.y = y;
}

// The image at the place of the read becomes the selection, and a drag of the tool begins on it. An image that is the
// selection already changes nothing
static void vertices_imaged(const Reddo2dSkeleton *skeleton, void *context)
{
    R2dSkeletonVertexRead *const read = (R2dSkeletonVertexRead *)context;
    Reddo2dPose *const pose = skeleton_editor_pose_made(skeleton);
    if (pose == NULL)
    {
        return;
    }
    const unsigned int slot = skeleton_editor_image_found(skeleton, pose, read->x, read->y);
    const unsigned int at = (slot != REDDO2D_NONE) ? pose->slots[slot].attachment : REDDO2D_NONE;
    g_platform_guard->buf_release(pose, g_skeleton_owner);
    if ((at != REDDO2D_NONE) && read->finds)
    {
        read->found = skeleton->attachments[at].line;
    }
    else if ((at != REDDO2D_NONE) && skeleton_editor_picks_several() && skeleton_editor_slot_picked(slot))
    {
        // the drag of the whole selection begins with this attachment
        vertices_shaped(slot);
        vertices_kept(&skeleton->attachments[at]);
        read->found = skeleton->attachments[at].line;
    }
    else if ((at != REDDO2D_NONE) && ((slot + 1u) != s_skeleton_editor.shape))
    {
        vertices_shaped(slot);
        vertices_kept(&skeleton->attachments[at]);
        skeleton_editor_wires_read(skeleton, at);
        vertices_begun(skeleton, context);
    }
}

unsigned long long r2d_skeleton_vertices_imaged(const R2dSkeletonEditorCfg *args)
{
    const SkeletonEditor *const editor = &s_skeleton_editor;
    // the edit of the vertices of an attachment keeps its selection, and Shear and the Pose tool take bones alone
    if ((editor->tool >= REDDO2D_TOOL_SHEAR) || editor->path_editing || (skeleton_editor_mesh_editing() != 0u))
    {
        return 0ULL;
    }
    vertices_drag_put(args->x, args->y, 0);
    R2dSkeletonVertexRead read = {.use = vertices_imaged, .x = args->x, .y = args->y, .begins = 1, .finds = args->adds};
    skeleton_editor_vertices_each(args->key, &read);
    s_vertex_drag.tooled = s_vertex_drag.held;
    s_vertex_drag.grip = args->grip;
    return read.found;
}

// The line from 1 of the statement of the selected attachment, read from the text of the view `key`. Where `begins`
// is 1, a drag of the selected vertices begins at `x`, `y`. With `written` at 1, its first move joins the last write
static unsigned long long vertices_grabbed(const char *key, float x, float y, int begins, int written)
{
    R2dSkeletonVertexRead read = {.use = vertices_begun, .x = x, .y = y, .begins = begins};
    vertices_drag_put(x, y, written);
    skeleton_editor_vertices_each(key, &read);
    return read.found;
}

unsigned long long r2d_skeleton_vertices_pressed(const R2dSkeletonEditorCfg *args)
{
    SkeletonEditor *const editor = &s_skeleton_editor;
    unsigned int slot = REDDO2D_NONE;
    unsigned int vertex = REDDO2D_NONE;
    const int several = skeleton_editor_picks_several();
    // the vertices of one attachment alone take a press first
    if (several && (args->at == 0u))
    {
        return 0ULL;
    }
    vertices_nearest(args, args->at == 0u, &slot, &vertex);
    if ((vertex == REDDO2D_NONE) || (vertex >= REDDO2D_EDIT_VERTICES))
    {
        return 0ULL;
    }
    if ((args->at != 0u) && (args->adds || (several && skeleton_editor_slot_picked(slot))))
    {
        // the view puts the attachment into the selection, or drags the whole selection
        return skeleton_editor_slot_line(slot);
    }
    vertices_shaped(slot);
    if (args->adds && args->flips && skeleton_editor_soft_out(vertex))
    {
        return vertices_grabbed(args->key, args->x, args->y, 0, 0);
    }
    unsigned long long *const word = &editor->vertex_picks[vertex / 64u];
    const unsigned long long bit = 1ULL << (vertex % 64u);
    const int picked = (*word & bit) != 0ULL;
    if (!args->adds && !picked)
    {
        EMBED_CALL(memor.set, MemoriaCfg, .dst = editor->vertex_picks, .val = 0, .bytes = sizeof(editor->vertex_picks));
    }
    *word = args->adds ? (*word ^ bit) : (*word | bit);
    skeleton_editor_order_followed();
    return vertices_grabbed(args->key, args->x, args->y, !args->adds, 0);
}

int r2d_skeleton_vertices_alike(const R2dSkeletonEditorCfg *args)
{
    SkeletonEditor *const editor = &s_skeleton_editor;
    const unsigned long long *const marks = skeleton_editor_deform_marks();
    unsigned int slot = REDDO2D_NONE;
    unsigned int vertex = REDDO2D_NONE;
    if (marks != NULL)
    {
        vertices_nearest(args, 1, &slot, &vertex);
    }
    if (vertex >= REDDO2D_EDIT_VERTICES)
    {
        return 0;
    }
    unsigned int count = 0u;
    for (unsigned int at = 0u; at < editor->outline_count; at += 1u)
    {
        count = (editor->outlines[at].slot == slot) ? editor->outlines[at].count : count;
    }
    EMBED_CALL(r2d_skeleton_bits.alike, R2dSkeletonBitsCfg, .bits_read = marks, .words = REDDO2D_EDIT_VERTEX_WORDS,
               .at = vertex, .count = count, .bits = editor->vertex_picks);
    skeleton_editor_order_followed();
    return 1;
}

int r2d_skeleton_vertices_tooled(const R2dSkeletonEditorCfg *args)
{
    const SkeletonEditor *const editor = &s_skeleton_editor;
    // an attachment takes no shear, and a press of the Pose tool in empty space begins a box
    if ((editor->shape == 0u) || (editor->tool >= REDDO2D_TOOL_SHEAR))
    {
        return 0;
    }
    float x = args->x;
    float y = args->y;
    skeleton_editor_handle_placed(&x, &y);
    (void)vertices_grabbed(args->key, x, y, 1, 0);
    s_vertex_drag.tooled = s_vertex_drag.held;
    s_vertex_drag.grip = args->grip;
    return s_vertex_drag.held || skeleton_editor_region_held();
}

static void skeleton_editor_vertices_grabbed(const char *key, float x, float y)
{
    (void)vertices_grabbed(key, x, y, 1, 1);
}

static int skeleton_editor_vertices_held(void)
{
    return s_vertex_drag.held;
}

static const float *skeleton_editor_vertices_shares(void)
{
    return s_vertex_drag.drag.share;
}

// The write of the mesh of the drag, whose tool changed the transform at the press by `turn`: the degrees and the two
// shares. A tool on the whole mesh changes its rotation and its scale, and a tool on some vertices does not
static void vertices_mesh_put(const R2dSkeletonVertexRead *read, const Reddo2dSkeleton *skeleton, const float *turn)
{
    unsigned long long picked = 0ULL;
    for (unsigned int word = 0u; word < REDDO2D_EDIT_VERTEX_WORDS; word += 1u)
    {
        picked |= s_vertex_drag.drag.picks[word];
    }
    const int whole = s_vertex_drag.tooled && (picked == 0ULL);
    const float *const from = s_vertex_drag.transform;
    const float degrees = from[0] + (whole ? turn[0] : 0.0f);
    const float under = (degrees > 180.0f) ? (degrees - 360.0f) : degrees;
    const float transform[3] = {(under <= -180.0f) ? (under + 360.0f) : under, from[1] * (whole ? turn[1] : 1.0f),
                                from[2] * (whole ? turn[2] : 1.0f)};
    skeleton_editor_mesh_shape_put(read, skeleton, &s_vertex_drag.made, s_vertex_drag.line, transform);
}

// the places of the paste put onto the vertices of the press, and each other vertex stays
static void vertices_paste_put(const Reddo2dPose *pose)
{
    float places[2u * REDDO2D_EDIT_VERTICES];
    EMBED_CALL(r2d_skeleton_vertex_number.pasted, R2dSkeletonVertexNumberCfg, .pose_read = pose,
               .vertices_read = &s_vertex_drag.drag.press, .paste_read = s_vertex_drag.paste, .place_out = places);
    EMBED_CALL(reddo2d_edit_transform.vertices, Reddo2dEditCfg, .vertex_drag_read = &s_vertex_drag.drag,
               .pose_read = pose, .places_read = places, .vertices_out = &s_vertex_drag.made);
}

// The selected vertices moved to the place of the read, or changed by the tool of the drag. The block of their
// attachment is the write
static void vertices_moved(const Reddo2dSkeleton *skeleton, void *context)
{
    const R2dSkeletonVertexRead *const read = (const R2dSkeletonVertexRead *)context;
    Reddo2dPose *const pose = skeleton_editor_pose_made(skeleton);
    if (pose == NULL)
    {
        return;
    }
    float turn[3] = {0.0f, 1.0f, 1.0f};
    void (*const change)(const Reddo2dEditCfg *) =
        s_vertex_drag.tooled ? reddo2d_edit_vertices.transformed : reddo2d_edit.vertices_moved;
    if (s_vertex_drag.paste != NULL)
    {
        vertices_paste_put(pose);
    }
    else
    {
        EMBED_CALL(change, Reddo2dEditCfg, .vertex_drag_read = &s_vertex_drag.drag, .pose_read = pose, .x = read->x,
                   .y = read->y, .keep = read->keep, .tool = s_vertex_drag.tool, .axes = s_vertex_drag.axes,
                   .grip = s_vertex_drag.grip, .vertices_out = &s_vertex_drag.made, .transform_out = turn);
    }
    const int animate = s_skeleton_editor.mode == R2D_SKELETON_EDITOR_ANIMATE;
    if (animate)
    {
        skeleton_editor_deform_moved(skeleton, pose, &s_vertex_drag.made);
    }
    g_platform_guard->buf_release(pose, g_skeleton_owner);
    if (animate)
    {
        return;
    }
    if (s_vertex_drag.made.type == REDDO2D_ATTACHMENT_MESH)
    {
        vertices_mesh_put(read, skeleton, turn);
        return;
    }
    skeleton_editor_vertices_put(read, skeleton, &s_vertex_drag.made, s_vertex_drag.line);
}

static void skeleton_editor_vertices_put(const R2dSkeletonVertexRead *read, const Reddo2dSkeleton *skeleton,
                                         const Reddo2dEditVertices *made, unsigned int line)
{
    (void)EMBED_CALL(r2d_skeleton_vertex_text.put, R2dSkeletonVertexTextCfg, .read = read, .skeleton_read = skeleton,
                     .vertices_read = made, .line = line, .write_out = &s_vertex_write);
}

static int skeleton_editor_vertices_dragged(const char *key, float x, float y, unsigned int keep)
{
    // a move that stays at the press writes nothing until the drag writes once
    if (!s_vertex_drag.written && (x == s_vertex_drag.x) && (y == s_vertex_drag.y))
    {
        return 0;
    }
    s_vertex_drag.moved = 1;
    if (!s_vertex_drag.tooled || (s_vertex_drag.tool == REDDO2D_TOOL_TRANSLATE))
    {
        skeleton_editor_origin_dropped();
    }
    R2dSkeletonVertexRead read = {.use = vertices_moved, .x = x, .y = y, .keep = keep};
    s_vertex_write.made = 0;
    skeleton_editor_vertices_each(key, &read);
    const unsigned int drag = s_vertex_drag.written ? VIEW_DRAG_MOVED : VIEW_DRAG_BEGUN;
    // in animate mode the viewport shows the deform at each move, and Auto Key keys it
    const int animate = s_skeleton_editor.mode == R2D_SKELETON_EDITOR_ANIMATE;
    const int taken = animate ? skeleton_editor_deform_automatic(drag) : skeleton_editor_vertices_replaced(key, drag);
    s_vertex_drag.written = s_vertex_drag.written || taken;
    return animate || taken;
}

static int skeleton_editor_vertices_tool_moved(const char *key, unsigned int tool, const float *press,
                                               const float *place, int continues)
{
    if (!continues || !s_vertex_drag.held)
    {
        (void)vertices_grabbed(key, 0.0f, 0.0f, 1, 0);
        if (!s_vertex_drag.held)
        {
            return 0;
        }
        const Reddo2dEditVertexDrag *const drag = &s_vertex_drag.drag;
        float *const center = s_vertex_drag.center;
        (void)EMBED_CALL(reddo2d_edit_vertices.centered, Reddo2dEditCfg, .places_read = drag->press.world,
                         .count = drag->press.vertices, .options = drag->press.type, .vertex_picks = drag->picks,
                         .transform_out = center);
        center[0] = (drag->origin_given != 0u) ? drag->origin[0] : center[0];
        center[1] = (drag->origin_given != 0u) ? drag->origin[1] : center[1];
    }
    const float *const center = s_vertex_drag.center;
    s_vertex_drag.tooled = 1;
    // a number moves the vertices also where it is the number at the press, and the release keeps the selection
    s_vertex_drag.moved = 1;
    s_vertex_drag.tool = tool;
    s_vertex_drag.axes = REDDO2D_AXES_LOCAL;
    s_vertex_drag.grip = 0.0f;
    s_vertex_drag.drag.from_x = center[0] + press[0];
    s_vertex_drag.drag.from_y = center[1] + press[1];
    s_vertex_drag.x = s_vertex_drag.drag.from_x;
    s_vertex_drag.y = s_vertex_drag.drag.from_y;
    return skeleton_editor_vertices_dragged(key, center[0] + place[0], center[1] + place[1], 0u);
}

static int skeleton_editor_vertices_pasted(const char *key, const R2dSkeletonVertexPaste *paste)
{
    (void)vertices_grabbed(key, 0.0f, 0.0f, 1, 0);
    if (!s_vertex_drag.held)
    {
        skeleton_editor_region_released();
        return 0;
    }
    s_vertex_drag.paste = paste;
    // the paste gives the places, and a place off the press makes the move
    const int taken = skeleton_editor_vertices_dragged(key, 1.0f, 0.0f, 0u);
    s_vertex_drag.paste = NULL;
    skeleton_editor_vertices_released();
    return taken;
}

static void skeleton_editor_vertices_released(void)
{
    // a press in empty space that no drag follows deselects the vertices, and keeps the attachment
    if (s_vertex_drag.held && s_vertex_drag.tooled && !s_vertex_drag.moved)
    {
        EMBED_CALL(memor.set, MemoriaCfg, .dst = s_skeleton_editor.vertex_picks, .val = 0,
                   .bytes = sizeof(s_skeleton_editor.vertex_picks));
    }
    s_vertex_drag.tooled = 0;
    s_vertex_drag.held = 0;
    s_vertex_drag.written = 0;
}

// The selection found from the row of the tree at the line of the read: the attachment of a row whose `slot` shows
// it. A row of another kind ends the selection
static void vertices_row_shaped(const Reddo2dSkeleton *skeleton, void *context)
{
    const R2dSkeletonVertexRead *const read = (const R2dSkeletonVertexRead *)context;
    Reddo2dPose *const pose = skeleton_editor_pose_made(skeleton);
    unsigned int found = REDDO2D_NONE;
    unsigned int kept = REDDO2D_NONE;
    for (unsigned int at = 0u; (pose != NULL) && (at < skeleton->count.attachments); at += 1u)
    {
        const Reddo2dAttachment *const attachment = &skeleton->attachments[at];
        const int shown = (attachment->line == read->line) && vertices_typed(attachment->type) &&
                          (pose->slots[attachment->slot].attachment == at);
        found = shown ? attachment->slot : found;
        kept = shown ? at : kept;
    }
    if (pose != NULL)
    {
        g_platform_guard->buf_release(pose, g_skeleton_owner);
    }
    if (found == REDDO2D_NONE)
    {
        skeleton_editor_shape_cleared();
        skeleton_editor_wires_read(skeleton, REDDO2D_NONE);
        return;
    }
    vertices_shaped(found);
    vertices_kept(&skeleton->attachments[kept]);
    skeleton_editor_wires_read(skeleton, kept);
}

void r2d_skeleton_vertices_shaped(const R2dSkeletonEditorCfg *args)
{
    // a line of a text under REDDO2D_FILE_BYTES fits an unsigned int
    R2dSkeletonVertexRead read = {.use = vertices_row_shaped, .line = (unsigned int)args->line};
    skeleton_editor_vertices_each(args->key, &read);
}

// The numbers of the tools on a path, a `boundingbox`, a clip or a mesh, for the
// number fields of the toolbar (skeleton_editor.c). Spine gives such an attachment the numbers of a bone, and
// its parent is the bone of its `slot`.
//
// The place is the centroid of the vertices of the hull of a mesh, or of all the vertices of another attachment. With
// selected vertices it is their centroid. A whole mesh has the rotation and the scale of its statement. Else the
// rotation is 0 and the scale is 1, and a new number turns or stretches the vertices by it.
//
// A new number is a move of the drag of the vertices, from a computed press to a computed place
// (skeleton_editor.c)

// the vertices of the selection in the last read, kept here until the read gives all of them
static Reddo2dEditVertices s_vertices_taken;
// the numbers of the attachment at the press of a drag of a field
static Reddo2dPoseValues s_vertices_pressed;

static int skeleton_editor_vertices_numbered(const Reddo2dSkeleton *skeleton, const Reddo2dPose *pose,
                                             unsigned int slot, const unsigned long long *picks, Reddo2dEditDrag *drag)
{
    const unsigned int at = (slot < skeleton->count.slots) ? pose->slots[slot].attachment : REDDO2D_NONE;
    if ((at == REDDO2D_NONE) || (skeleton->attachments[at].type == REDDO2D_ATTACHMENT_REGION) ||
        !EMBED_CALL(reddo2d_edit.vertices_taken, Reddo2dEditCfg, .pose_read = pose, .slot = slot,
                    .vertices_out = &s_vertices_taken) ||
        (s_vertices_taken.vertices == 0u))
    {
        return 0;
    }
    if (picks != NULL)
    {
        skeleton_editor_deform_marked(skeleton, &s_vertices_taken);
    }
    return EMBED_CALL(r2d_skeleton_vertex_number.read, R2dSkeletonVertexNumberCfg, .pose_read = pose,
                      .vertices_read = &s_vertices_taken, .picks_read = picks,
                      .setup = s_skeleton_editor.mode == R2D_SKELETON_EDITOR_SETUP, .drag_out = drag);
}

static int skeleton_editor_vertices_number_put(const char *key, unsigned int tool, const Reddo2dEditDrag *from,
                                               const Reddo2dPoseValues *to, int continues)
{
    if (!continues)
    {
        s_vertices_pressed = from->local;
    }
    float press[2];
    float place[2];
    return EMBED_CALL(r2d_skeleton_vertex_number.moved, R2dSkeletonVertexNumberCfg, .tool = tool,
                      .parent_read = &from->parent, .from_read = &s_vertices_pressed, .to_read = to, .press_out = press,
                      .place_out = place) &&
           skeleton_editor_vertices_tool_moved(key, tool, press, place, continues);
}

// The attachment that each `slot` shows, as Spine sets it from the tree. Each attachment has
// a paperclip icon, and a press on it shows the attachment in its `slot`. A press on the icon of the attachment on show
// hides it, as a `slot` shows one attachment or none.
//
// In setup mode a press writes `attachment` of the `slot` statement. In animate mode it is a change that no key holds,
// and the viewport shows it. Auto Key keys it at once, and K keys it with the other changes. The row of a `slot` has a
// key button there, which keys the attachment that the `slot` shows. The button shows red where a key stands at the
// frame on show, orange where a change waits for a key, and green else. The row of a bone has the button only while a
// change of its transform waits for a key (skeleton_editor.c).
//
// A read of the tree gives the attachment of each `slot` in the setup pose. A read of the Dopesheet gives the
// attachment keys of the active animation. The attachment on show at a frame comes from the last key of the `slot` up
// to it

#define VISIBLE_WORDS (REDDO2D_SLOTS / 64u)
_Static_assert((REDDO2D_SLOTS % 64u) == 0u, "skeleton_editor.c: the bits of the slots fill whole words");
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

static SkeletonVisible s_visible;

// the attachment `name` of the `slot` `slot` in the active skin, or else in the skin `default`. REDDO2D_NONE for none
static unsigned int visible_found(const Reddo2dSkeleton *skeleton, unsigned int slot, const char *name)
{
    const unsigned int skins[2] = {skeleton_editor_skin_of(skeleton), s_skeleton_editor.skin_plain};
    unsigned int found = REDDO2D_NONE;
    for (unsigned int at = 0u; (found == REDDO2D_NONE) && (name[0] != '\0') && (at < 2u); at += 1u)
    {
        found = (skins[at] < skeleton->count.skins)
                    ? EMBED_CALL(reddo2d_skeleton.attachment, Reddo2dSkeletonCfg, .skeleton_read = skeleton,
                                 .skin = skins[at], .slot = slot, .name = name)
                    : REDDO2D_NONE;
    }
    return found;
}

static void skeleton_editor_visible_setup(const Reddo2dSkeleton *skeleton)
{
    SkeletonVisible *const visible = &s_visible;
    for (unsigned int at = 0u; at < skeleton->count.attachments; at += 1u)
    {
        visible->slot_of[at] = skeleton->attachments[at].slot;
    }
    visible->slots = skeleton->count.slots;
    for (unsigned int slot = 0u; slot < skeleton->count.slots; slot += 1u)
    {
        visible->setup[slot] = visible_found(skeleton, slot, skeleton->slots[slot].attachment);
    }
}

static void skeleton_editor_visible_keys(const Reddo2dSkeleton *skeleton, unsigned int animation)
{
    SkeletonVisible *const visible = &s_visible;
    visible->key_count = 0u;
    const Reddo2dAnimation *const held = &skeleton->animations[animation];
    unsigned int count = 0u;
    for (unsigned int at = 0u; (at < held->keys) && (count < R2D_SKELETON_EDITOR_SHEET_KEYS); at += 1u)
    {
        const Reddo2dKey *const key = &skeleton->keys[held->first_key + at];
        if (key->timeline != REDDO2D_TIMELINE_ATTACHMENT)
        {
            continue;
        }
        const unsigned int slot = REDDO2D_SKELETON_INDEX(key->target);
        visible->keys[count] = (R2dSkeletonTimelineKey){slot, skeleton_editor_key_place(skeleton, key), at,
                                                        visible_found(skeleton, slot, key->name)};
        count += 1u;
    }
    visible->key_count = EMBED_CALL(r2d_skeleton_timeline_key.sorted, R2dSkeletonTimelineKeyCfg, .keys = visible->keys,
                                    .count = count, .owner = g_skeleton_owner);
}

// the last key of the `slot` `slot` up to the frame on show in animate mode, or NULL
static const R2dSkeletonTimelineKey *visible_key(unsigned int slot)
{
    return skeleton_editor_inherit_animates()
               ? EMBED_CALL(r2d_skeleton_timeline_key.last, R2dSkeletonTimelineKeyCfg, .keys_read = s_visible.keys,
                            .count = s_visible.key_count, .target = slot, .frame = skeleton_editor_place())
               : NULL;
}

// the attachment that the `slot` `slot` shows at the frame on show, with its change
static unsigned int visible_shown(unsigned int slot)
{
    const R2dSkeletonTimelineKey *const key = visible_key(slot);
    const unsigned int held = (key != NULL) ? key->value : s_visible.setup[slot];
    return EMBED_CALL(r2d_skeleton_bits.held, R2dSkeletonBitsCfg, .bits_read = s_visible.changed,
                      .words = VISIBLE_WORDS, .at = slot)
               ? s_visible.change[slot]
               : held;
}

static unsigned int skeleton_editor_attachment_slot(unsigned int attachment)
{
    const unsigned int slot = (attachment < REDDO2D_ATTACHMENTS) ? s_visible.slot_of[attachment] : REDDO2D_NONE;
    return ((slot < s_visible.slots) && (visible_shown(slot) == attachment)) ? slot : REDDO2D_NONE;
}

static void skeleton_editor_visible_states(void)
{
    SkeletonEditor *const editor = &s_skeleton_editor;
    const int animate = (editor->mode == R2D_SKELETON_EDITOR_ANIMATE) && (editor->span.frames != 0u);
    for (unsigned int row = 0u; row < editor->rows; row += 1u)
    {
        R2dSkeletonTreeRow *const held = &editor->tree[row];
        const unsigned int place = editor->tree_places[row];
        const int attached = (held->kind == REDDO2D_TREE_ATTACHMENT) && (place < REDDO2D_ATTACHMENTS) &&
                             (s_visible.slot_of[place] < s_visible.slots);
        const int shown = attached && (visible_shown(s_visible.slot_of[place]) == place);
        const unsigned int clip = shown ? R2D_SKELETON_TREE_CLIP_ON : R2D_SKELETON_TREE_CLIP_OFF;
        held->clip = attached ? clip : R2D_SKELETON_TREE_CLIP_NONE;
        if (animate && (held->kind == REDDO2D_TREE_BONE) && (place < REDDO2D_BONES))
        {
            held->key_state =
                (editor->changed[place] != 0u) ? R2D_SKELETON_EDITOR_KEY_CHANGED : R2D_SKELETON_EDITOR_KEY_OFF;
        }
        const int slotted = (held->kind == REDDO2D_TREE_SLOT) || (held->kind == REDDO2D_TREE_DRAWN);
        if (animate && slotted && (place < s_visible.slots))
        {
            const R2dSkeletonTimelineKey *const key = visible_key(place);
            const unsigned int keyed = ((key != NULL) && (key->frame == skeleton_editor_place()))
                                           ? R2D_SKELETON_EDITOR_KEY_KEYED
                                           : R2D_SKELETON_EDITOR_KEY_NONE;
            held->key_state = EMBED_CALL(r2d_skeleton_bits.held, R2dSkeletonBitsCfg, .bits_read = s_visible.changed,
                                         .words = VISIBLE_WORDS, .at = place)
                                  ? R2D_SKELETON_EDITOR_KEY_CHANGED
                                  : keyed;
        }
    }
}

static int skeleton_editor_visible_held(void)
{
    return EMBED_CALL(r2d_skeleton_bits.any, R2dSkeletonBitsCfg, .bits_read = s_visible.changed,
                      .words = VISIBLE_WORDS);
}

static void skeleton_editor_visible_cleared(void)
{
    EMBED_CALL(memor.set, MemoriaCfg, .dst = s_visible.changed, .val = 0, .bytes = sizeof(s_visible.changed));
    EMBED_CALL(memor.set, MemoriaCfg, .dst = s_visible.keying, .val = 0, .bytes = sizeof(s_visible.keying));
}

static void skeleton_editor_visible_posed(Reddo2dPose *pose)
{
    for (unsigned int slot = 0u; slot < pose->skeleton->count.slots; slot += 1u)
    {
        Reddo2dPoseSlot *const own = &pose->slots[slot];
        const int changed = EMBED_CALL(r2d_skeleton_bits.held, R2dSkeletonBitsCfg, .bits_read = s_visible.changed,
                                       .words = VISIBLE_WORDS, .at = slot);
        const unsigned int shown = changed ? s_visible.change[slot] : own->attachment;
        // a deform key and a sequence key belong to the attachment that the change hides
        own->deform_key = (shown == own->attachment) ? own->deform_key : REDDO2D_NONE;
        own->sequence = (shown == own->attachment) ? own->sequence : REDDO2D_NONE;
        own->attachment = shown;
    }
}

static void skeleton_editor_visible_keying(void)
{
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = s_visible.keying, .src = s_visible.changed,
               .bytes = sizeof(s_visible.keying));
}

static int skeleton_editor_visible_put(const R2dSkeletonKeyPutCfg *put)
{
    R2dSkeletonKeyPutCfg own = *put;
    own.bits_read = s_visible.keying;
    own.places_read = s_visible.change;
    return r2d_skeleton_key_put.attachments(&own);
}

static void skeleton_editor_visible_keyed(int written)
{
    EMBED_CALL(r2d_skeleton_bits.keyed, R2dSkeletonBitsCfg, .bits = s_visible.changed, .keying = s_visible.keying,
               .words = VISIBLE_WORDS, .written = written);
}

static void skeleton_editor_folder(char *folder)
{
    if (!EMBED_CALL(path_out_type_internal.path_parent, PathOutTypeCtx, .path = s_skeleton_editor.path, .out = folder))
    {
        folder[0] = '.';
        folder[1] = '\0';
    }
}

static void skeleton_editor_text_used(const char *key, void (*use)(const Reddo2dSkeleton *skeleton, void *context),
                                      void *context, R2dSkeletonRun *run)
{
    R2dSkeletonRunUse used = {.use = use, .context = context, .run = run, .owner = g_skeleton_owner};
    (void)EMBED_CALL(document_key.text_each, DocumentKeyCfg, .key = key, .each = r2d_skeleton_run_used,
                     .context = &used);
}

static int skeleton_editor_run_stayed(const char *key, R2dSkeletonRun *run,
                                      void (*use)(const Reddo2dSkeleton *skeleton, void *context), void *context)
{
    Position cursor = {0ULL, 0ULL};
    const int held = EMBED_CALL(view_cursor_table.cursor, ViewCursorCfg, .key = key, .cursor = &cursor);
    skeleton_editor_text_used(key, use, context, run);
    if (skeleton_editor_run_put(key, run) == 0u)
    {
        return 0;
    }
    if (held)
    {
        char why[ERR_MSG_MAX_LEN];
        VerbaLinea err_msg = mmgr_line_over(why, sizeof(why));
        // the statement keeps its line, and so does each statement after it
        const ViewInput placed = {.type = VIEW_POSITION, .row = cursor.line, .column = 0ULL};
        (void)EMBED_CALL(view_input_table.input, ViewInputCfg, .key = key, .input = &placed, .err_msg = &err_msg);
    }
    skeleton_editor_tree_read();
    if (held && (s_skeleton_editor.attachment_row != REDDO2D_NONE))
    {
        // the picked attachment is the selection of the viewport only while its slot shows it
        EMBED_CALL(r2d_skeleton_vertices.shaped, R2dSkeletonEditorCfg, .key = key, .line = cursor.line + 1ULL);
    }
    return 1;
}

// the change `read` put into the text of the view `key`. 1 where the text changed
static int visible_written(const char *key, R2dSkeletonChangeWord *read)
{
    return skeleton_editor_run_stayed(key, &read->run, r2d_skeleton_change.word, read);
}

static int skeleton_editor_slot_word_put(const char *key, unsigned int slot, const char *key_word, const char *word,
                                         unsigned int drag)
{
    R2dSkeletonChangeWord read = {
        .run = {.drag = drag}, .slot = slot, .attachment = REDDO2D_NONE, .key_word = key_word, .word = word};
    return visible_written(key, &read);
}

static int skeleton_editor_line_word_put(const char *key, unsigned int line, const char *key_word, const char *word,
                                         unsigned int drag)
{
    R2dSkeletonChangeWord read = {.run = {.drag = drag},
                                  .slot = REDDO2D_NONE,
                                  .attachment = REDDO2D_NONE,
                                  .key_word = key_word,
                                  .word = word,
                                  .line = line};
    return (line != 0u) && visible_written(key, &read);
}

int r2d_skeleton_visible_turned(const R2dSkeletonEditorCfg *args)
{
    SkeletonEditor *const editor = &s_skeleton_editor;
    if ((args->at >= editor->rows) || (editor->tree[args->at].clip == R2D_SKELETON_TREE_CLIP_NONE))
    {
        return 0;
    }
    const unsigned int place = editor->tree_places[args->at];
    const unsigned int slot = s_visible.slot_of[place];
    const unsigned int next = (visible_shown(slot) == place) ? REDDO2D_NONE : place;
    if (editor->mode == R2D_SKELETON_EDITOR_SETUP)
    {
        R2dSkeletonChangeWord read = {.slot = slot, .attachment = next};
        return visible_written(args->key, &read);
    }
    if (editor->span.frames == 0u)
    {
        return 0;
    }
    editor->change_at =
        ((editor->change_count != 0u) || skeleton_editor_visible_held()) ? editor->change_at : skeleton_editor_place();
    s_visible.change[slot] = next;
    s_visible.changed[slot / 64u] |= 1ULL << (slot % 64u);
    if (editor->auto_key)
    {
        s_visible.keying[slot / 64u] |= 1ULL << (slot % 64u);
        return skeleton_editor_visible_key(VIEW_DRAG_NONE);
    }
    skeleton_editor_frame_read();
    return 0;
}

int r2d_skeleton_visible_keyed(const R2dSkeletonEditorCfg *args)
{
    SkeletonEditor *const editor = &s_skeleton_editor;
    const int slotted =
        (args->at < editor->rows) &&
        ((editor->tree[args->at].kind == REDDO2D_TREE_SLOT) || (editor->tree[args->at].kind == REDDO2D_TREE_DRAWN)) &&
        (editor->tree[args->at].key_state != R2D_SKELETON_EDITOR_KEY_OFF);
    const unsigned int slot = slotted ? editor->tree_places[args->at] : REDDO2D_NONE;
    if (slot >= s_visible.slots)
    {
        return 0;
    }
    const unsigned long long bit = 1ULL << (slot % 64u);
    s_visible.change[slot] = visible_shown(slot);
    editor->change_at =
        ((editor->change_count != 0u) || skeleton_editor_visible_held()) ? editor->change_at : skeleton_editor_place();
    s_visible.changed[slot / 64u] |= bit;
    s_visible.keying[slot / 64u] |= bit;
    return skeleton_editor_visible_key(VIEW_DRAG_NONE);
}

// The Weights view of Spine: the bones that the selected mesh, path, `boundingbox` or clip is bound to, and the actions
// on their weights. The engine is edit_weights.h, and the pane is skeletonview_weights.c.
//
// Bind with an attachment as the selection takes a press on each bone, and binds them all as it ends. Bind with bones
// as the selection takes a press on the attachment. Weld takes a press on the attachment that gives the weights.
//
// The table of the weights comes from the text, once for each text and each selection. An action reads the text again,
// changes that table and writes the block of the attachment as one step of undo. The deform keys follow it. A lock
// belongs to one bone of one attachment, and the text keeps no trace of it

// the greatest count of bones that Prune leaves
#define WEIGHTS_BONES_MOST ((float)REDDO2D_VERTEX_BONES)

// what the last copy took: nothing, the weights of vertices, or the bones of the list
#define WEIGHTS_COPY_NONE 0u
#define WEIGHTS_COPY_VERTICES 1u
#define WEIGHTS_COPY_BONES 2u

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
} SkeletonWeightsOthers;

static SkeletonWeightsOthers s_weights_others;
// the attachments that the view shows, and the table that a stroke writes
static R2dSkeletonWeightsMesh s_weights_meshes[R2D_SKELETON_WEIGHTS_MESHES + 1u];
static const Reddo2dEditWeights *s_weights_stroked;
static SkeletonWeights s_weights = {.sliders = {4.0f, 0.05f, 0.0f, 1.0f, 0.25f, 0.5f, WEIGHTS_BONES_MOST}};
static R2dSkeletonWeightsLock s_weights_locks[R2D_SKELETON_WEIGHTS_LOCKS];
static unsigned int s_weights_lock_count;
static R2dSkeletonWeightsWork s_weights_work;
// the table of the selection, the table of an action, and that of the other attachment of Weld
static Reddo2dEditWeights s_weights_table;
static Reddo2dEditWeights s_weights_made;
static Reddo2dEditWeights s_weights_other;
static Reddo2dEditVertices s_weights_set;
static Reddo2dEditVertices s_weights_set_made;
// the copied weights, the vertices that they come from, and the names of their bones
static Reddo2dEditWeights s_weights_copied;
static unsigned long long s_weights_copied_picks[REDDO2D_EDIT_VERTEX_WORDS];
static char s_weights_copied_names[REDDO2D_BOUND_BONES][REDDO2D_CHAIN_BYTES];
static unsigned int s_weights_copies = WEIGHTS_COPY_NONE;
// the name and the line of the statement of each bone of the table, and the rows that the pane shows
static char s_weights_names[REDDO2D_BOUND_BONES][REDDO2D_CHAIN_BYTES];
static unsigned int s_weights_lines[REDDO2D_BOUND_BONES];
static R2dSkeletonWeightsRow s_weights_rows[R2D_SKELETON_WEIGHTS_ROWS];

// The weights of the attachment `at` that the `slot` `slot` shows into `weights`. A mesh goes into `mesh`, and the
// vertices of another attachment into `set`. 1, or 0 where the attachment passes a bound
static int weights_read(const Reddo2dPose *pose, unsigned int slot, unsigned int at, Reddo2dEditMesh *mesh,
                        Reddo2dEditVertices *set, Reddo2dEditWeights *weights)
{
    const Reddo2dSkeleton *const skeleton = pose->skeleton;
    const int meshed = skeleton->attachments[at].type == REDDO2D_ATTACHMENT_MESH;
    const int taken = meshed ? (mesh_text_taken(skeleton, pose, skeleton->attachments[at].line, mesh) != REDDO2D_NONE)
                             : EMBED_CALL(reddo2d_edit.vertices_taken, Reddo2dEditCfg, .pose_read = pose, .slot = slot,
                                          .vertices_out = set);
    return taken && EMBED_CALL(reddo2d_weights.taken, Reddo2dWeightsCfg, .pose_read = pose,
                               .vertices_read = meshed ? &mesh->set : set, .weights = weights);
}

// a bit for each bone of the table that has a lock on the attachment of the pane
static unsigned long long weights_locked(void)
{
    return EMBED_CALL(r2d_skeleton_weight_list.locked, R2dSkeletonWeightListCfg, .names = s_weights_names,
                      .count = s_weights_table.bones, .slot = s_weights.slot, .item = s_weights.item,
                      .locks = s_weights_locks, .lock_count = s_weights_lock_count);
}

// The selected vertices for the engine, NULL where none is, and it then takes each vertex
static const unsigned long long *weights_vertices(void)
{
    const unsigned long long *const picks = s_skeleton_editor.vertex_picks;
    unsigned long long picked = 0ULL;
    for (unsigned int word = 0u; word < REDDO2D_EDIT_VERTEX_WORDS; word += 1u)
    {
        picked |= picks[word];
    }
    return (picked != 0ULL) ? picks : NULL;
}

// The table that the pane shows. While the sliders of Prune show, it is a copy that Prune changed, and the count of the
// weights that go stands in the state. An action makes that copy anew before it uses it
static const Reddo2dEditWeights *weights_previewed(void)
{
    s_weights.pruned = 0u;
    if (!s_weights.ready || (s_weights.options != R2D_SKELETON_WEIGHTS_PRUNE))
    {
        return &s_weights_table;
    }
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = &s_weights_made, .src = &s_weights_table,
               .bytes = sizeof(Reddo2dEditWeights));
    // The slider of the bones is from 1 to 7. One weight at least stays on each vertex, and thus the call reads no pose
    s_weights.pruned = EMBED_CALL(reddo2d_weights.pruned, Reddo2dWeightsCfg, .weights = &s_weights_made,
                                  .vertex_picks = weights_vertices(), .count = (unsigned int)s_weights.sliders[0],
                                  .value = s_weights.sliders[1]);
    for (unsigned int other = 0u; (weights_vertices() == NULL) && (other < s_weights_others.count); other += 1u)
    {
        s_weights.pruned +=
            EMBED_CALL(reddo2d_weights.pruned, Reddo2dWeightsCfg, .weights = &s_weights_others.cell[other],
                       .count = (unsigned int)s_weights.sliders[0], .value = s_weights.sliders[1], .counts_alone = 1u);
    }
    return &s_weights_made;
}

// The `slot` `slot` into the other attachments of the selection, where it shows one with weights that the lead `lead`
// and the ones before it are not
static void weights_other_found(const Reddo2dPose *pose, unsigned int slot, unsigned int lead)
{
    SkeletonWeightsOthers *const others = &s_weights_others;
    const unsigned int at =
        EMBED_CALL(reddo2d_weights_tool.attached, Reddo2dWeightsToolCfg, .pose_read = pose, .slot = slot);
    int known = (at == REDDO2D_NONE) || (at == lead) || (others->count == R2D_SKELETON_WEIGHTS_MESHES);
    for (unsigned int other = 0u; other < others->count; other += 1u)
    {
        known = known || (others->attachment[other] == at);
    }
    if (!known)
    {
        others->slot[others->count] = slot;
        others->attachment[others->count] = at;
        others->count += 1u;
    }
}

static void weights_others_emptied(void)
{
    if (s_weights_others.cell != NULL)
    {
        g_platform_guard->buf_release(s_weights_others.cell, g_skeleton_owner);
        s_weights_others.cell = NULL;
    }
    s_weights_others.count = 0u;
}

// The tables of the other attachments of the selection read from `pose`, whose lead is the attachment `lead`. The list
// then has the bones that each attachment has
static void weights_others_read(const Reddo2dPose *pose, unsigned int lead)
{
    SkeletonWeightsOthers *const others = &s_weights_others;
    for (unsigned int slot = 0u; slot < pose->skeleton->count.slots; slot += 1u)
    {
        if (skeleton_editor_slot_picked(slot))
        {
            weights_other_found(pose, slot, lead);
        }
    }
    others->cell = (others->count == 0u)
                       ? NULL
                       : g_platform_guard->persistent_buf_alloc(2u * (size_t)others->count * sizeof(Reddo2dEditWeights),
                                                                g_skeleton_owner);
    // with no cell, the weights work on the lead alone
    others->count = (others->cell != NULL) ? others->count : 0u;
    unsigned int kept = 0u;
    for (unsigned int other = 0u; other < others->count; other += 1u)
    {
        Reddo2dEditWeights *const table = &others->cell[kept];
        // the read of a mesh and of vertices needs a room of its own, and no change is under way
        if (!weights_read(pose, others->slot[other], others->attachment[other], &s_mesh_made, &s_weights_set_made,
                          table))
        {
            continue;
        }
        others->common &=
            EMBED_CALL(reddo2d_weights_tool.matched, Reddo2dWeightsToolCfg, .weights_read = &s_weights_table,
                       .other_read = table, .places_out = others->place[kept]);
        others->slot[kept] = others->slot[other];
        others->attachment[kept] = others->attachment[other];
        kept += 1u;
    }
    others->count = kept;
}

// the bits of the bones of the other attachment `other` that are in the selection of the list
static unsigned long long weights_other_picks(unsigned int other)
{
    return EMBED_CALL(reddo2d_weights_tool.placed, Reddo2dWeightsToolCfg, .bone_picks = s_weights.picks,
                      .places_read = s_weights_others.place[other], .count = s_weights_others.cell[other].bones);
}

// The table of the selection read from `skeleton`, with the names of its bones. Another attachment ends the picks
static void weights_text_read(const Reddo2dSkeleton *skeleton, void *context)
{
    (void)context;
    SkeletonWeights *const weights = &s_weights;
    Reddo2dPose *const pose = skeleton_editor_pose_made(skeleton);
    if (pose == NULL)
    {
        return;
    }
    const unsigned int slot = s_skeleton_editor.shape - 1u;
    // with no selection, the `slot` is past each `slot` of the skeleton
    const unsigned int at =
        EMBED_CALL(reddo2d_weights_tool.attached, Reddo2dWeightsToolCfg, .pose_read = pose, .slot = slot);
    weights->ready =
        (at != REDDO2D_NONE) && weights_read(pose, slot, at, &s_mesh_text, &s_weights_set, &s_weights_table);
    if (weights->ready)
    {
        weights_others_read(pose, at);
    }
    g_platform_guard->buf_release(pose, g_skeleton_owner);
    if (!weights->ready)
    {
        return;
    }
    const Reddo2dAttachment *const attachment = &skeleton->attachments[at];
    const char *const owner = skeleton->slots[slot].name;
    const int same = tree_names_equal(weights->slot, owner) && tree_names_equal(weights->item, attachment->name);
    weights->line = attachment->line;
    weights->mesh = attachment->type == REDDO2D_ATTACHMENT_MESH;
    EMBED_CALL(cellul.copy, CatenaFinitaCfg, .dst = weights->slot, .src = owner, .cap = REDDO2D_CHAIN_BYTES);
    EMBED_CALL(cellul.copy, CatenaFinitaCfg, .dst = weights->item, .src = attachment->name, .cap = REDDO2D_CHAIN_BYTES);
    const unsigned int bones = s_weights_table.bones;
    for (unsigned int bone = 0u; bone < bones; bone += 1u)
    {
        const Reddo2dBone *const own = &skeleton->bones[s_weights_table.bone[bone]];
        s_weights_lines[bone] = own->line;
        EMBED_CALL(cellul.copy, CatenaFinitaCfg, .dst = s_weights_names[bone], .src = own->name,
                   .cap = REDDO2D_CHAIN_BYTES);
    }
    const unsigned long long whole = (bones < 64u) ? ((1ULL << bones) - 1ULL) : ~0ULL;
    s_weights_others.common &= whole;
    weights->picks = same ? (weights->picks & s_weights_others.common) : 0ULL;
    weights->first = same ? weights->first : 0u;
    s_weights_table.locked = weights_locked();
}

// the bits of the slots of the selection into `slots`, each 0 where the selection is empty
static void weights_slots_read(unsigned long long *slots)
{
    const int held = skeleton_editor_picks_held();
    for (unsigned int word = 0u; word < R2D_SKELETON_SLOT_WORDS; word += 1u)
    {
        slots[word] = held ? s_skeleton_editor.slot_picks[word] : 0ULL;
    }
}

// the table read again from the text of the view on show
static void weights_table_read(void)
{
    const SkeletonEditor *const editor = &s_skeleton_editor;
    DocumentMarks marks;
    s_weights.serial = document_marks(editor->key, &marks) ? marks.serial : 0ULL;
    s_weights.shape = editor->shape;
    s_weights.ready = 0;
    weights_others_emptied();
    s_weights_others.common = ~0ULL;
    weights_slots_read(s_weights_others.picked);
    if (editor->shape != 0u)
    {
        R2dSkeletonVertexRead read = {.use = weights_text_read};
        skeleton_editor_vertices_each(editor->key, &read);
    }
    s_weights_table.bones = s_weights.ready ? s_weights_table.bones : 0u;
}

static int skeleton_editor_weights_followed(void)
{
    const SkeletonEditor *const editor = &s_skeleton_editor;
    DocumentMarks marks;
    unsigned long long slots[R2D_SKELETON_SLOT_WORDS];
    weights_slots_read(slots);
    const int same =
        EMBED_CALL(memor.cmp, MemoriaCfg, .src = slots, .other = s_weights_others.picked, .bytes = sizeof(slots)) == 0;
    if (!s_panes.pane[R2D_SKELETON_PANE_WEIGHTS].open || !document_marks(editor->key, &marks) ||
        ((marks.serial == s_weights.serial) && (editor->shape == s_weights.shape) && same))
    {
        return 0;
    }
    weights_table_read();
    return 1;
}

// the vertices that the last Weld changed on each attachment
static unsigned int s_weights_welds;

// The action on the attachment of `set`, or of `mesh`, from `pose`. Its new vertices go into `made`, or into
// `mesh_made` for a mesh. 1 where they changed
static int weights_changed(const Reddo2dPose *pose, const Reddo2dEditVertices *set, const Reddo2dEditMesh *mesh,
                           Reddo2dEditVertices *made, Reddo2dEditMesh *mesh_made)
{
    const unsigned int action = s_weights_work.action;
    const int stroked = action == R2D_SKELETON_WEIGHTS_STROKE;
    const Reddo2dEditWeights *other = stroked ? s_weights_stroked : &s_weights_copied;
    const Reddo2dEditMesh *other_mesh = NULL;
    if (action == R2D_SKELETON_WEIGHTS_WELD)
    {
        const unsigned int at = EMBED_CALL(reddo2d_weights_tool.attached, Reddo2dWeightsToolCfg, .pose_read = pose,
                                           .slot = s_weights_work.slot);
        // the mesh and the vertices of the change take the other attachment until the put writes them
        if ((at == REDDO2D_NONE) ||
            !weights_read(pose, s_weights_work.slot, at, &s_mesh_made, &s_weights_set_made, &s_weights_other))
        {
            return 0;
        }
        other = &s_weights_other;
        other_mesh = (pose->skeleton->attachments[at].type == REDDO2D_ATTACHMENT_MESH) ? &s_mesh_made : NULL;
    }
    return EMBED_CALL(
        r2d_skeleton_weight_act.changed, R2dSkeletonWeightActCfg, .work_read = &s_weights_work, .pose_read = pose,
        .vertices_read = set, .vertices_out = made, .mesh_read = mesh, .mesh_out = mesh_made,
        .locked = s_weights_table.locked, .bone_picks = s_weights.picks, .vertex_picks = weights_vertices(),
        // the slider of the bones is from 1 to 7
        .most = (unsigned int)s_weights.sliders[0], .least = s_weights.sliders[1], .bound_read = s_weights.bound,
        .other_read = other, .other_mesh_read = other_mesh, .weld = s_weights.weld, .welds_out = &s_weights_welds,
        .names = s_weights_copied_names, .copied_picks_read = s_weights_copied_picks, .made_out = &s_weights_made,
        .room_out = &s_weights_other, .owner = g_skeleton_owner);
}

// the action on a mesh, as a change of its block
static int weights_mesh_changed(const Reddo2dEditCfg *args)
{
    return weights_changed(args->pose_read, &args->mesh_read->set, args->mesh_read, NULL, args->mesh_out);
}

// the action on a path, a `boundingbox` or a clip, with its deform keys carried
static void weights_vertices_changed(const Reddo2dSkeleton *skeleton, void *context)
{
    R2dSkeletonVertexRead *const read = (R2dSkeletonVertexRead *)context;
    Reddo2dPose *const pose = skeleton_editor_pose_made(skeleton);
    if (pose == NULL)
    {
        return;
    }
    const unsigned int slot = s_skeleton_editor.shape - 1u;
    const unsigned int at =
        EMBED_CALL(reddo2d_weights_tool.attached, Reddo2dWeightsToolCfg, .pose_read = pose, .slot = slot);
    if ((at != REDDO2D_NONE) &&
        EMBED_CALL(reddo2d_edit.vertices_taken, Reddo2dEditCfg, .pose_read = pose, .slot = slot,
                   .vertices_out = &s_weights_set) &&
        weights_changed(pose, &s_weights_set, NULL, &s_weights_set_made, NULL))
    {
        // each vertex keeps its place
        for (unsigned int vertex = 0u; vertex < s_weights_set.vertices; vertex += 1u)
        {
            s_paths_sources[vertex] = vertex;
        }
        const Reddo2dEditCfg change = {.skeleton_read = skeleton,
                                       .pose_read = pose,
                                       .attachment = at,
                                       .vertices_from_read = &s_weights_set,
                                       .vertices_read = &s_weights_set_made,
                                       .sources_read = s_paths_sources};
        EMBED_CALL(r2d_skeleton_vertex_text.carried, R2dSkeletonVertexTextCfg, .read_out = read,
                   .values_read = &change);
    }
    g_platform_guard->buf_release(pose, g_skeleton_owner);
}

// The work s_weights_work done on the attachment of the pane, and its block written into the text of the view `key` as
// the step of undo `drag`. 1 where the text changed
static int weights_written(const char *key, unsigned int drag)
{
    if (s_weights.mesh)
    {
        const Reddo2dEditCfg none = {.owner = g_skeleton_owner};
        const unsigned int line =
            skeleton_editor_mesh_line_changed(key, s_weights.line, weights_mesh_changed, &none, drag);
        s_weights.line = (line != 0u) ? line : s_weights.line;
        return line != 0u;
    }
    R2dSkeletonVertexRead read = {.use = weights_vertices_changed};
    skeleton_editor_vertices_each(key, &read);
    read.run.drag = drag;
    return skeleton_editor_run_put(key, &read.run) != 0u;
}

// 1 where the attachment of the pane leads the selection as a change of the weights begins
static int s_weights_leads;

static void weights_lead_read(void)
{
    s_weights_leads =
        skeleton_editor_picks_held() && ((s_skeleton_editor.pick_cursor + 1ULL) == (unsigned long long)s_weights.line);
}

// A change of the weights in the view `key` ended. The cursor goes back to the statement that leads the selection, and
// the tree and the table read the new text. A change of an attachment above the lead moves the line of the lead, and
// the selection follows it
static void weights_settled(const char *key)
{
    SkeletonEditor *const editor = &s_skeleton_editor;
    if (s_weights_leads && (s_weights.line != 0u))
    {
        editor->pick_cursor = (unsigned long long)s_weights.line - 1ULL;
    }
    const int leads = s_weights_leads || skeleton_editor_picks_held();
    const unsigned long long line = leads ? (editor->pick_cursor + 1ULL) : (unsigned long long)s_weights.line;
    skeleton_editor_cursor_placed(key, line);
    skeleton_editor_tree_read();
    weights_table_read();
}

// The work s_weights_work done on each other attachment of the selection in the view `key`. Where `changed` is 1, the
// lead has it too, and its write began the step of undo. The selected bones are those with the names of the bones of
// the lead. The answer is 1 where the text of one of them changed
static int weights_others_put(const char *key, int changed)
{
    static char s_names[REDDO2D_BOUND_BONES][REDDO2D_CHAIN_BYTES];
    SkeletonEditor *const editor = &s_skeleton_editor;
    const unsigned int shape = editor->shape;
    const unsigned int first = s_weights.first;
    const unsigned long long picks = s_weights.picks;
    const unsigned int named = s_weights_table.bones;
    const unsigned int count = s_weights_others.count;
    const unsigned int action = s_weights_work.action;
    // Remove, Auto and Swap work on the selected bones of the list, and the other actions do not
    const int picking = (action == R2D_SKELETON_WEIGHTS_REMOVE) || (action == R2D_SKELETON_WEIGHTS_AUTO) ||
                        (action == R2D_SKELETON_WEIGHTS_SWAP);
    unsigned int slots[R2D_SKELETON_WEIGHTS_MESHES];
    int written = changed;
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = s_names, .src = s_weights_names, .bytes = sizeof(s_names));
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = slots, .src = s_weights_others.slot, .bytes = sizeof(slots));
    for (unsigned int other = 0u; other < count; other += 1u)
    {
        editor->shape = slots[other] + 1u;
        weights_table_read();
        const unsigned long long own =
            EMBED_CALL(r2d_skeleton_weight_list.named, R2dSkeletonWeightListCfg, .names = s_weights_names,
                       .count = s_weights_table.bones, .other_names = s_names, .others = named, .picks = picks);
        // No selected bone means each bone, and an attachment that has none of the selected ones stays. The attachment
        // that gives the weights of Weld stays too
        const int gives = (action == R2D_SKELETON_WEIGHTS_WELD) && (slots[other] == s_weights_work.slot);
        if (s_weights.ready && !gives && (!picking || (picks == 0ULL) || (own != 0ULL)))
        {
            s_weights.picks = own;
            written |= weights_written(key, written ? VIEW_DRAG_MOVED : VIEW_DRAG_BEGUN);
        }
    }
    editor->shape = shape;
    weights_table_read();
    s_weights.picks = picks;
    s_weights.first = first;
    return written;
}

static int skeleton_editor_weights_kept(const Reddo2dPose *pose, const Reddo2dEditMesh *from, Reddo2dEditMesh *mesh)
{
    static Reddo2dEditMesh s_bound;
    return EMBED_CALL(r2d_skeleton_weight_act.kept, R2dSkeletonWeightActCfg, .pose_read = pose, .mesh_read = from,
                      .mesh_out = mesh, .mesh_room = &s_bound, .made_out = &s_weights_made,
                      .room_out = &s_weights_other, .owner = g_skeleton_owner);
}

// The action `work` on the selection of the view `key` as one step of undo. The selection stays. 1 where the text
// changed
static int weights_put(const char *key, const R2dSkeletonWeightsWork *work)
{
    // Edit Mesh holds the vertices of the mesh, and the weights wait for its end
    if ((s_skeleton_editor.shape == 0u) || (skeleton_editor_mesh_editing() != 0u))
    {
        return 0;
    }
    weights_table_read();
    if (!s_weights.ready)
    {
        return 0;
    }
    s_weights_work = *work;
    // The selected vertices belong to the lead, and an action with them changes it alone. So do a new order of the list
    // and a paste of weights
    const int every = (s_weights_others.count != 0u) && (weights_vertices() == NULL) &&
                      (work->action != R2D_SKELETON_WEIGHTS_ORDER) && (work->action != R2D_SKELETON_WEIGHTS_PASTE);
    weights_lead_read();
    int changed = weights_written(key, every ? VIEW_DRAG_BEGUN : VIEW_DRAG_NONE);
    if (every)
    {
        changed = weights_others_put(key, changed);
    }
    if (changed)
    {
        weights_settled(key);
    }
    return changed;
}

// The Weights tool of Spine: a drag in the viewport changes the weights of the selected bones of the list. Direct moves
// the weights of the selected vertices by the rise of the pointer. The three brushes change each vertex under them, or
// the selected vertices alone.
//
// A stroke works on the table of the pane, from the table at its press. Each move writes the block of the attachment,
// and the moves of one stroke undo as one step. The sliders of the pane change the table in the same way

// what the stroke does: nothing, a press that is a click until it leaves its grip, or a change of the weights
#define WEIGHTS_STROKE_NONE 0u
#define WEIGHTS_STROKE_PRESSED 1u
#define WEIGHTS_STROKE_MOVED 2u
// the grips that the pointer rises for the whole weight in Direct
#define WEIGHTS_RISE 25.0f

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

static SkeletonWeightsTool s_weights_tool = {.checks = R2D_SKELETON_WEIGHTS_PIES};
// the place in the list of each bone of the skeleton, from 1, and 0 for a bone that the list does not have
static unsigned char s_weights_bone_at[REDDO2D_BONES];

static int skeleton_editor_weighing(void)
{
    return (s_skeleton_editor.tool == R2D_SKELETON_TOOL_WEIGHTS) && s_weights.ready &&
           (s_skeleton_editor.shape != 0u) && (skeleton_editor_mesh_editing() == 0u);
}

// the radius of the brush in the world
static float weights_radius(void)
{
    return soft_radius(s_weights.sliders[R2D_SKELETON_WEIGHTS_SIZE]);
}

static int skeleton_editor_weights_stroking(void)
{
    return (s_weights_tool.stroke == WEIGHTS_STROKE_MOVED) || (s_weights.slider != 0u);
}

// The vertices of the table put at their places in the frame on show, where the brush finds them
static void weights_places_put(Reddo2dEditWeights *table, unsigned int slot)
{
    const SkeletonEditor *const editor = &s_skeleton_editor;
    for (unsigned int at = 0u; at < editor->outline_count; at += 1u)
    {
        const Reddo2dBakeOutline *const outline = &editor->outlines[at];
        const int own =
            (outline->attachment != REDDO2D_NONE) && (outline->slot == slot) && (outline->count == table->vertices);
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = table->world,
                   .src = &editor->outline_places[own ? (2u * outline->first) : 0u],
                   .bytes = own ? (2u * (size_t)outline->count * sizeof(float)) : 0u);
    }
}

// the table at the press of a stroke or of a slider kept, with nothing written yet
static void weights_stroke_begun(void)
{
    s_weights_tool.written = 0;
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = &s_weights_other, .src = &s_weights_table,
               .bytes = sizeof(Reddo2dEditWeights));
    const unsigned int others = s_weights_others.count;
    if (others != 0u)
    {
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = &s_weights_others.cell[others], .src = s_weights_others.cell,
                   .bytes = (size_t)others * sizeof(Reddo2dEditWeights));
    }
}

// the weights of the table back as they were at the press
static void weights_stroke_reset(void)
{
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = s_weights_table.weight, .src = s_weights_other.weight,
               .bytes = sizeof(s_weights_table.weight));
}

// the line of the statement of the attachment that the shape of the editor shows, and whether it is a mesh
static void weights_line_read(const Reddo2dSkeleton *skeleton, void *context)
{
    (void)context;
    Reddo2dPose *const pose = skeleton_editor_pose_made(skeleton);
    if (pose == NULL)
    {
        return;
    }
    const unsigned int at = EMBED_CALL(reddo2d_weights_tool.attached, Reddo2dWeightsToolCfg, .pose_read = pose,
                                       .slot = s_skeleton_editor.shape - 1u);
    g_platform_guard->buf_release(pose, g_skeleton_owner);
    s_weights.line = (at != REDDO2D_NONE) ? skeleton->attachments[at].line : 0u;
    s_weights.mesh = (at != REDDO2D_NONE) && (skeleton->attachments[at].type == REDDO2D_ATTACHMENT_MESH);
}

// The tables of the other attachments of the selection written into the text of the view `key`. The writes are a part
// of the step of undo of the stroke. A write can move the lines under it, and thus each write reads its line first. 1
// where the text changed
static int weights_others_stroked(const char *key)
{
    SkeletonEditor *const editor = &s_skeleton_editor;
    const unsigned int shape = editor->shape;
    int changed = 0;
    for (unsigned int other = 0u; other < s_weights_others.count; other += 1u)
    {
        if (weights_other_picks(other) == 0ULL)
        {
            continue;
        }
        editor->shape = s_weights_others.slot[other] + 1u;
        R2dSkeletonVertexRead read = {.use = weights_line_read};
        skeleton_editor_vertices_each(key, &read);
        s_weights_stroked = &s_weights_others.cell[other];
        const int written =
            (s_weights.line != 0u) && weights_written(key, s_weights_tool.written ? VIEW_DRAG_MOVED : VIEW_DRAG_BEGUN);
        s_weights_tool.written |= written;
        changed |= written;
    }
    editor->shape = shape;
    R2dSkeletonVertexRead lead = {.use = weights_line_read};
    skeleton_editor_vertices_each(key, &lead);
    return changed;
}

// The table written into the text of the view `key`, as a part of the step of undo of the stroke. The table stays as
// it is until the stroke ends. 1 where the text changed
static int weights_stroke_put(const char *key)
{
    s_weights_work = (R2dSkeletonWeightsWork){.action = R2D_SKELETON_WEIGHTS_STROKE};
    s_weights_stroked = &s_weights_table;
    if (!s_weights_tool.written)
    {
        weights_lead_read();
    }
    int changed = weights_written(key, s_weights_tool.written ? VIEW_DRAG_MOVED : VIEW_DRAG_BEGUN);
    s_weights_tool.written |= changed;
    if ((weights_vertices() == NULL) && (s_weights_others.count != 0u))
    {
        changed |= weights_others_stroked(key);
    }
    DocumentMarks marks;
    s_weights.serial = document_marks(key, &marks) ? marks.serial : s_weights.serial;
    return changed;
}

// the end of a stroke or of a slider
static void weights_stroke_ended(const char *key)
{
    if (s_weights_tool.written)
    {
        weights_settled(key);
    }
    s_weights_tool.written = 0;
    s_weights_tool.stroke = WEIGHTS_STROKE_NONE;
}

static void skeleton_editor_weights_tooled(unsigned int from, unsigned int to)
{
    SkeletonEditor *const editor = &s_skeleton_editor;
    SkeletonWeightsTool *const tool = &s_weights_tool;
    if (from == to)
    {
        return;
    }
    tool->stroke = WEIGHTS_STROKE_NONE;
    if ((from == R2D_SKELETON_TOOL_WEIGHTS) && s_weights.ready && (editor->shape != 0u))
    {
        tool->kept = 1;
        tool->kept_shape = editor->shape;
        tool->kept_picks = s_weights.picks;
        EMBED_CALL(cellul.copy, CatenaFinitaCfg, .dst = tool->kept_item, .src = s_weights.item,
                   .cap = REDDO2D_CHAIN_BYTES);
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = tool->kept_vertices, .src = editor->vertex_picks,
                   .bytes = sizeof(tool->kept_vertices));
    }
    if (to != R2D_SKELETON_TOOL_WEIGHTS)
    {
        return;
    }
    // the tool takes its bones and its settings from the pane
    pane_opened(R2D_SKELETON_PANE_WEIGHTS);
    weights_table_read();
    const unsigned long long line =
        (tool->kept && !s_weights.ready) ? skeleton_editor_slot_line(tool->kept_shape - 1u) : 0ULL;
    if (line == 0ULL)
    {
        return;
    }
    EMBED_CALL(r2d_skeleton_bones.cleared, R2dSkeletonEditorCfg, .key = NULL);
    EMBED_CALL(r2d_skeleton_vertices.shaped, R2dSkeletonEditorCfg, .key = editor->key, .line = line);
    skeleton_editor_cursor_placed(editor->key, line);
    weights_table_read();
    if (s_weights.ready && (editor->shape == tool->kept_shape) && tree_names_equal(tool->kept_item, s_weights.item))
    {
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = editor->vertex_picks, .src = tool->kept_vertices,
                   .bytes = sizeof(tool->kept_vertices));
        s_weights.picks = tool->kept_picks;
        skeleton_editor_order_followed();
    }
}

// the brush that works now: with Alt it is Remove for Add, and Add for Remove
static unsigned int weights_brush(int flips)
{
    const unsigned int own = s_weights_tool.brush;
    const unsigned int turned =
        (own == R2D_SKELETON_WEIGHTS_ADD) ? R2D_SKELETON_WEIGHTS_TAKE : R2D_SKELETON_WEIGHTS_ADD;
    const int turns = flips && ((own == R2D_SKELETON_WEIGHTS_ADD) || (own == R2D_SKELETON_WEIGHTS_TAKE));
    return turns ? turned : own;
}

int r2d_skeleton_weights_flipped(const R2dSkeletonEditorCfg *args)
{
    const unsigned int before = weights_brush(s_weights_tool.alt);
    s_weights_tool.alt = args->flips;
    return skeleton_editor_weighing() && (before != weights_brush(args->flips));
}

void r2d_skeleton_weights_boned(const R2dSkeletonEditorCfg *args)
{
    (void)args;
    if (!skeleton_editor_weighing() || (s_weights.picks == 0ULL))
    {
        return;
    }
    unsigned long long vertices[REDDO2D_EDIT_VERTEX_WORDS] = {0ULL};
    EMBED_CALL(reddo2d_weights_tool.boned, Reddo2dWeightsToolCfg, .weights_read = &s_weights_table,
               .bone_picks = s_weights.picks, .picks_out = vertices);
    paths_picks_put(REDDO2D_NONE);
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = s_skeleton_editor.vertex_picks, .src = vertices,
               .bytes = sizeof(vertices));
    skeleton_editor_order_followed();
}

void r2d_skeleton_weights_moded(const R2dSkeletonEditorCfg *args)
{
    s_weights_tool.brush = (args->at < R2D_SKELETON_WEIGHTS_BRUSHES) ? args->at : s_weights_tool.brush;
}

void r2d_skeleton_weights_checked(const R2dSkeletonEditorCfg *args)
{
    s_weights_tool.checks ^= (args->at < R2D_SKELETON_WEIGHTS_CHECKS) ? (1u << args->at) : 0u;
}

void r2d_skeleton_weights_begun(const R2dSkeletonEditorCfg *args)
{
    SkeletonWeightsTool *const tool = &s_weights_tool;
    tool->stroke = WEIGHTS_STROKE_PRESSED;
    tool->press[0] = args->x;
    tool->press[1] = args->y;
    tool->press[2] = args->grip;
    tool->last[0] = args->x;
    tool->last[1] = args->y;
    tool->adds = args->adds;
    tool->flips = args->flips;
    tool->loops = (args->keep & REDDO2D_EDIT_ANGLE) != 0u;
    tool->risen = 0.0f;
    if (skeleton_editor_weighing())
    {
        weights_places_put(&s_weights_table, s_skeleton_editor.shape - 1u);
        for (unsigned int other = 0u; other < s_weights_others.count; other += 1u)
        {
            weights_places_put(&s_weights_others.cell[other], s_weights_others.slot[other]);
        }
        weights_stroke_begun();
    }
}

// the brush moved from its last place to `x`, `y`
static void weights_brushed(float x, float y)
{
    SkeletonWeightsTool *const tool = &s_weights_tool;
    const Reddo2dWeightBrush brush = {// the brushes stand after Direct in the order of REDDO2D_BRUSH_*
                                      .kind = weights_brush(tool->flips) - R2D_SKELETON_WEIGHTS_ADD,
                                      .strength = s_weights.sliders[R2D_SKELETON_WEIGHTS_STRENGTH],
                                      .size = weights_radius(),
                                      .feather = s_weights.sliders[R2D_SKELETON_WEIGHTS_FEATHER]};
    EMBED_CALL(reddo2d_weights_tool.brushed, Reddo2dWeightsToolCfg, .weights = &s_weights_table,
               .begun_read = &s_weights_other, .brush_read = &brush, .bone_picks = s_weights.picks,
               .vertex_picks = weights_vertices(), .shares_read = skeleton_editor_soft_shares(),
               .from = {tool->last[0], tool->last[1]}, .to = {x, y});
    // with no selected vertex, the brush works on each attachment of the selection
    for (unsigned int other = 0u; (weights_vertices() == NULL) && (other < s_weights_others.count); other += 1u)
    {
        const unsigned long long picks = weights_other_picks(other);
        if (picks != 0ULL)
        {
            EMBED_CALL(reddo2d_weights_tool.brushed, Reddo2dWeightsToolCfg, .weights = &s_weights_others.cell[other],
                       .begun_read = &s_weights_others.cell[s_weights_others.count + other], .brush_read = &brush,
                       .bone_picks = picks, .from = {tool->last[0], tool->last[1]}, .to = {x, y});
        }
    }
    tool->last[0] = x;
    tool->last[1] = y;
}

unsigned int r2d_skeleton_weights_stroked(const R2dSkeletonEditorCfg *args)
{
    SkeletonWeightsTool *const tool = &s_weights_tool;
    const float across = args->x - tool->press[0];
    const float down = args->y - tool->press[1];
    const float near = tool->press[2] * 0.5f;
    const int still =
        (tool->stroke == WEIGHTS_STROKE_PRESSED) && (((across * across) + (down * down)) <= (near * near));
    if ((tool->stroke == WEIGHTS_STROKE_NONE) || still)
    {
        return R2D_SKELETON_WEIGHTS_STAYS;
    }
    const int weighs = skeleton_editor_weighing();
    const int direct = tool->brush == R2D_SKELETON_WEIGHTS_DIRECT;
    // Direct with no selected vertex draws a box, and so does each mode with Ctrl
    if ((tool->stroke == WEIGHTS_STROKE_PRESSED) && (tool->adds || !weighs || (direct && (weights_vertices() == NULL))))
    {
        tool->stroke = WEIGHTS_STROKE_NONE;
        EMBED_CALL(r2d_skeleton_bones.boxed, R2dSkeletonEditorCfg, .x = tool->press[0], .y = tool->press[1],
                   .adds = tool->adds, .flips = tool->adds && tool->flips);
        return R2D_SKELETON_WEIGHTS_BOXES;
    }
    tool->stroke = WEIGHTS_STROKE_MOVED;
    if (!weighs || (s_weights.picks == 0ULL))
    {
        return R2D_SKELETON_WEIGHTS_STAYS;
    }
    if (direct)
    {
        // while Shift is down, the same way of the pointer gives a smaller part of the weight
        const float share = ((args->keep & REDDO2D_EDIT_ANGLE) != 0u) ? VALUES_FINE : 1.0f;
        tool->risen += share * ((tool->last[1] - args->y) / (tool->press[2] * WEIGHTS_RISE));
        tool->last[0] = args->x;
        tool->last[1] = args->y;
        weights_stroke_reset();
        EMBED_CALL(reddo2d_weights.moved, Reddo2dWeightsCfg, .weights = &s_weights_table, .bone_picks = s_weights.picks,
                   .vertex_picks = weights_vertices(), .shares_read = skeleton_editor_soft_shares(),
                   .value = tool->risen);
    }
    else
    {
        weights_brushed(args->x, args->y);
    }
    return weights_stroke_put(args->key) ? R2D_SKELETON_WEIGHTS_WRITES : R2D_SKELETON_WEIGHTS_STAYS;
}

// The edge loop of the hull or of the manual edges under the press `press` into the selection, as Shift does in Edit
// Mesh. 1 where the press is on an edge of the mesh
static int weights_loop_picked(const R2dSkeletonEditorCfg *press)
{
    // the read gives the mesh of the selection
    weights_table_read();
    float image[2] = {0.0f, 0.0f};
    unsigned long long picks[REDDO2D_EDIT_VERTEX_WORDS] = {0ULL};
    const float scale = (s_weights.ready && s_weights.mesh)
                            ? EMBED_CALL(reddo2d_mesh_place.imaged, Reddo2dMeshPlaceCfg, .mesh_read = &s_mesh_text,
                                         .x = press->x, .y = press->y, .place_out = image)
                            : 0.0f;
    if ((scale == 0.0f) ||
        !EMBED_CALL(reddo2d_edit_mesh.edge_picked, Reddo2dEditCfg, .mesh_read = &s_mesh_text, .x = image[0],
                    .y = image[1], .grip = press->grip * scale, .picks_out = picks, .options = REDDO2D_MESH_LOOP))
    {
        return 0;
    }
    if (!s_weights_tool.adds)
    {
        paths_picks_put(REDDO2D_NONE);
    }
    for (unsigned int word = 0u; word < REDDO2D_EDIT_VERTEX_WORDS; word += 1u)
    {
        s_skeleton_editor.vertex_picks[word] |= picks[word];
    }
    skeleton_editor_order_followed();
    return 1;
}

int r2d_skeleton_weights_clicked(const R2dSkeletonEditorCfg *args)
{
    SkeletonWeightsTool *const tool = &s_weights_tool;
    if (tool->stroke != WEIGHTS_STROKE_PRESSED)
    {
        weights_stroke_ended(args->key);
        return 1;
    }
    tool->stroke = WEIGHTS_STROKE_NONE;
    if (!skeleton_editor_weighing())
    {
        return 0;
    }
    const R2dSkeletonEditorCfg press = {.x = tool->press[0], .y = tool->press[1], .grip = tool->press[2]};
    unsigned int slot = REDDO2D_NONE;
    unsigned int vertex = REDDO2D_NONE;
    vertices_nearest(&press, 1, &slot, &vertex);
    if ((vertex < REDDO2D_EDIT_VERTICES) && tool->adds && tool->flips && skeleton_editor_soft_out(vertex))
    {
        return 1;
    }
    if (vertex < REDDO2D_EDIT_VERTICES)
    {
        const unsigned long long bit = 1ULL << (vertex % 64u);
        if (!tool->adds)
        {
            paths_picks_put(REDDO2D_NONE);
        }
        s_skeleton_editor.vertex_picks[vertex / 64u] ^= bit;
        skeleton_editor_order_followed();
        return 1;
    }
    if (tool->loops && weights_loop_picked(&press))
    {
        return 1;
    }
    const unsigned long long line = r2d_skeleton_editor_press(&press);
    for (unsigned int bone = 0u; (line != 0ULL) && (bone < s_weights_table.bones); bone += 1u)
    {
        if (line == (unsigned long long)s_weights_lines[bone])
        {
            const unsigned long long own = 1ULL << bone;
            s_weights.picks = tool->adds ? (s_weights.picks ^ own) : own;
            return 1;
        }
    }
    return 0;
}

int r2d_skeleton_weights_emptied(const R2dSkeletonEditorCfg *args)
{
    (void)args;
    const int empties = skeleton_editor_weighing() && (weights_vertices() != NULL);
    if (empties)
    {
        paths_picks_put(REDDO2D_NONE);
        skeleton_editor_order_followed();
    }
    return empties;
}

void r2d_skeleton_weights_all(const R2dSkeletonEditorCfg *args)
{
    (void)args;
    const unsigned int vertices = skeleton_editor_weighing() ? s_weights_table.vertices : 0u;
    for (unsigned int vertex = 0u; vertex < vertices; vertex += 1u)
    {
        s_skeleton_editor.vertex_picks[vertex / 64u] |= 1ULL << (vertex % 64u);
    }
    skeleton_editor_order_followed();
}

// The names of the selected bones of the list as the copy, and with `every` those of each bone where none is in the
// selection. 1 where there is one
static int weights_bones_copied(int every)
{
    const unsigned int count =
        EMBED_CALL(r2d_skeleton_weight_list.copied, R2dSkeletonWeightListCfg, .names = s_weights_names,
                   .count = s_weights_table.bones, .picks = s_weights.picks, .every = every,
                   .other_names = s_weights_copied_names);
    s_weights_copied.bones = (count != 0u) ? count : s_weights_copied.bones;
    s_weights_copies = (count != 0u) ? WEIGHTS_COPY_BONES : s_weights_copies;
    if (count != 0u)
    {
        skeleton_editor_toasted(
            &(R2dSkeletonToast){.action = "Copy", .things = {"Bones", NULL}, .counts = {count, 0u}});
    }
    return count != 0u;
}

int r2d_skeleton_weights_copied(const R2dSkeletonEditorCfg *args)
{
    if (!s_weights.ready || (s_weights_table.bones == 0u))
    {
        return 0;
    }
    if (!skeleton_editor_weighing() || (weights_vertices() == NULL))
    {
        return weights_bones_copied(args->every);
    }
    s_weights_copies = WEIGHTS_COPY_VERTICES;
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = &s_weights_copied, .src = &s_weights_table,
               .bytes = sizeof(Reddo2dEditWeights));
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = s_weights_copied_picks, .src = s_skeleton_editor.vertex_picks,
               .bytes = sizeof(s_weights_copied_picks));
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = s_weights_copied_names, .src = s_weights_names,
               .bytes = sizeof(s_weights_copied_names));
    skeleton_editor_order_followed();
    skeleton_editor_toasted(
        &(R2dSkeletonToast){.action = "Copy", .things = {"Vertices", NULL}, .counts = {s_transforms_order.count, 0u}});
    return 1;
}

int r2d_skeleton_weights_pasted(const R2dSkeletonEditorCfg *args)
{
    if (s_weights.ready && (s_weights_copies == WEIGHTS_COPY_BONES))
    {
        const int bound = weights_put(args->key, &(R2dSkeletonWeightsWork){.action = R2D_SKELETON_WEIGHTS_BONES_PASTE});
        const unsigned int bones = bound ? s_weights_copied.bones : 0u;
        skeleton_editor_toasted(
            &(R2dSkeletonToast){.action = "Paste", .things = {"Bones", NULL}, .counts = {bones, 0u}});
        return bound ? 2 : 1;
    }
    if (!skeleton_editor_weighing() || (weights_vertices() == NULL) || (s_weights_copies == WEIGHTS_COPY_NONE))
    {
        return 0;
    }
    skeleton_editor_order_followed();
    const unsigned int vertices = s_transforms_order.count;
    const int pasted = weights_put(args->key, &(R2dSkeletonWeightsWork){.action = R2D_SKELETON_WEIGHTS_PASTE});
    skeleton_editor_toasted(
        &(R2dSkeletonToast){.action = "Paste", .things = {"Vertices", NULL}, .counts = {pasted ? vertices : 0u, 0u}});
    return pasted ? 2 : 1;
}

// The weight that the slider Weight shows: that of the first selected bone on the first selected vertex, or 0. While a
// drag changes the weights, it is the greatest weight of the selected bones on the selected vertices
static float weights_slider_weight(void)
{
    return EMBED_CALL(reddo2d_weights_tool.weighed, Reddo2dWeightsToolCfg, .weights_read = &s_weights_table,
                      .bone_picks = s_weights.picks, .vertex_picks = weights_vertices(),
                      .greatest = skeleton_editor_weights_stroking() ? 1u : 0u);
}

// the slider Weight put at `share`: the selected bones take that weight on the selected vertices
static int weights_slider_set(const char *key, float share)
{
    if (!s_weights.ready || (s_weights.picks == 0ULL) || (weights_vertices() == NULL))
    {
        return 0;
    }
    weights_stroke_reset();
    EMBED_CALL(reddo2d_weights.set, Reddo2dWeightsCfg, .weights = &s_weights_table, .bone_picks = s_weights.picks,
               .vertex_picks = weights_vertices(), .shares_read = skeleton_editor_soft_shares(), .value = share);
    return weights_stroke_put(key);
}

// what the viewport shows of the tool into `shown`, with the weights of `table`
static void weights_tool_shown(const Reddo2dEditWeights *table, R2dSkeletonWeightsShown *shown)
{
    const SkeletonWeightsTool *const tool = &s_weights_tool;
    const int weighs = skeleton_editor_weighing();
    EMBED_CALL(memor.set, MemoriaCfg, .dst = s_weights_bone_at, .val = 0, .bytes = sizeof(s_weights_bone_at));
    R2dSkeletonWeightsMesh *const lead = &s_weights_meshes[0];
    lead->table = table;
    lead->slot = s_skeleton_editor.shape - 1u;
    for (unsigned int bone = 0u; weighs && (bone < s_weights_table.bones); bone += 1u)
    {
        const int common = ((s_weights_others.common >> bone) & 1ULL) != 0ULL;
        // the list has REDDO2D_BOUND_BONES bones at most, and a byte holds their count
        lead->place[bone] = common ? (unsigned char)(bone + 1u) : 0u;
        s_weights_bone_at[s_weights_table.bone[bone] % REDDO2D_BONES] = lead->place[bone];
    }
    for (unsigned int other = 0u; weighs && (other < s_weights_others.count); other += 1u)
    {
        R2dSkeletonWeightsMesh *const mesh = &s_weights_meshes[1u + other];
        mesh->table = &s_weights_others.cell[other];
        mesh->slot = s_weights_others.slot[other];
        EMBED_CALL(r2d_skeleton_weight_list.shared, R2dSkeletonWeightListCfg, .count = mesh->table->bones,
                   .places_read = s_weights_others.place[other], .common = s_weights_others.common,
                   .places_out = mesh->place);
    }
    shown->mesh = s_weights_meshes;
    shown->meshes = weighs ? (1u + s_weights_others.count) : 0u;
    shown->brush = weights_brush(tool->alt || ((tool->stroke == WEIGHTS_STROKE_MOVED) && tool->flips));
    // the slider of the limit is from 1 to 7
    shown->limit = (unsigned int)s_weights.sliders[R2D_SKELETON_WEIGHTS_LIMIT];
    shown->checks = tool->checks;
    shown->radius = weights_radius();
    shown->picks = s_weights.picks;
    shown->stroke = tool->stroke;
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = shown->press, .src = tool->press, .bytes = sizeof(shown->press));
    shown->table = weighs ? table : NULL;
    shown->bone_at = weighs ? s_weights_bone_at : NULL;
    const R2dSkeletonEditorCfg *const pointer = skeleton_editor_bone_pointer();
    const int strokes = tool->stroke == WEIGHTS_STROKE_MOVED;
    shown->pointing = strokes || (pointer != NULL);
    shown->pointer[0] = strokes ? tool->last[0] : ((pointer != NULL) ? pointer->x : 0.0f);
    shown->pointer[1] = strokes ? tool->last[1] : ((pointer != NULL) ? pointer->y : 0.0f);
}

// The bones of the selection into those that Bind holds. The answer is 1 where there is one
static int weights_bones_held(void)
{
    const SkeletonEditor *const editor = &s_skeleton_editor;
    const unsigned int lead = skeleton_editor_bone_lead();
    unsigned long long held = 0ULL;
    for (unsigned int word = 0u; word < R2D_SKELETON_PICK_WORDS; word += 1u)
    {
        s_weights.bound[word] = skeleton_editor_picks_held() ? editor->bone_picks[word] : 0ULL;
        held |= s_weights.bound[word];
    }
    if ((held == 0ULL) && (lead < REDDO2D_BONES))
    {
        s_weights.bound[lead / 64u] = 1ULL << (lead % 64u);
        held = 1ULL;
    }
    return held != 0ULL;
}

// Bind turned. Its end with an attachment as the selection binds the bones that it holds. 1 where the text changed
static int weights_bind_turned(const char *key)
{
    SkeletonWeights *const weights = &s_weights;
    if (weights->mode != R2D_SKELETON_WEIGHTS_IDLE)
    {
        const int binds = weights->mode == R2D_SKELETON_WEIGHTS_BONES;
        weights->mode = R2D_SKELETON_WEIGHTS_IDLE;
        return binds && weights_put(key, &(R2dSkeletonWeightsWork){.action = R2D_SKELETON_WEIGHTS_BIND});
    }
    weights_table_read();
    const int bones = weights_bones_held();
    if (weights->ready)
    {
        // the selection is the attachment, and each bone comes from a press
        EMBED_CALL(memor.set, MemoriaCfg, .dst = weights->bound, .val = 0, .bytes = sizeof(weights->bound));
    }
    weights->mode =
        weights->ready ? R2D_SKELETON_WEIGHTS_BONES : (bones ? R2D_SKELETON_WEIGHTS_MESH : R2D_SKELETON_WEIGHTS_IDLE);
    return 0;
}

// the Weights pane put on show where `opens` is 1, else away
static void weights_turned(int opens)
{
    s_weights.mode = R2D_SKELETON_WEIGHTS_IDLE;
    s_weights.options = R2D_SKELETON_WEIGHTS_NONE;
    s_weights.slider = 0u;
    if (opens)
    {
        weights_table_read();
    }
    else
    {
        weights_others_emptied();
    }
}

void r2d_skeleton_panes_raised(const R2dSkeletonEditorCfg *args)
{
    unsigned int place = 0u;
    while ((place < R2D_SKELETON_PANES) && (s_panes.order[place] != args->at))
    {
        place += 1u;
    }
    for (; (place + 1u) < R2D_SKELETON_PANES; place += 1u)
    {
        s_panes.order[place] = s_panes.order[place + 1u];
        s_panes.order[place + 1u] = args->at;
    }
}

static void pane_opened(unsigned int pane)
{
    s_panes.pane[pane].open = 1;
    r2d_skeleton_panes_raised(&(R2dSkeletonEditorCfg){.at = pane});
}

void r2d_skeleton_panes_turned(const R2dSkeletonEditorCfg *args)
{
    if (args->at >= R2D_SKELETON_PANES)
    {
        return;
    }
    const int opens = !s_panes.pane[args->at].open;
    s_panes.pane[args->at].open = opens;
    s_panes.held = 0u;
    if (opens)
    {
        r2d_skeleton_panes_raised(args);
    }
    if (args->at == R2D_SKELETON_PANE_PREVIEW)
    {
        preview_turned(opens);
    }
    else if (args->at == R2D_SKELETON_PANE_WEIGHTS)
    {
        weights_turned(opens);
    }
    else if ((args->at == R2D_SKELETON_PANE_AUDIO) && opens)
    {
        skeleton_editor_event_sounded();
    }
}

void r2d_skeleton_panes_held(const R2dSkeletonEditorCfg *args)
{
    const int open = (args->at < R2D_SKELETON_PANES) && s_panes.pane[args->at].open;
    s_panes.held = open ? (args->at + 1u) : 0u;
    s_panes.grip[0] = args->x;
    s_panes.grip[1] = args->y;
}

int r2d_skeleton_panes_placed(const R2dSkeletonEditorCfg *args)
{
    if (s_panes.held == 0u)
    {
        return 0;
    }
    R2dSkeletonPane *const pane = &s_panes.pane[s_panes.held - 1u];
    pane->place[0] = args->x;
    pane->place[1] = args->y;
    pane->placed = 1;
    return 1;
}

static void skeleton_editor_weights_released(void)
{
    if (s_weights.slider != 0u)
    {
        weights_stroke_ended(s_skeleton_editor.key);
    }
    s_weights.slider = 0u;
}

int r2d_skeleton_weights_acted(const R2dSkeletonEditorCfg *args)
{
    SkeletonWeights *const weights = &s_weights;
    if (args->at == R2D_SKELETON_WEIGHTS_BIND)
    {
        weights->options = R2D_SKELETON_WEIGHTS_NONE;
        return weights_bind_turned(args->key);
    }
    weights->mode = R2D_SKELETON_WEIGHTS_IDLE;
    if ((args->at == R2D_SKELETON_WEIGHTS_PRUNE) || (args->at == R2D_SKELETON_WEIGHTS_WELD))
    {
        // the two show their options first, and a second press hides them
        weights->options = (weights->options == args->at) ? R2D_SKELETON_WEIGHTS_NONE : args->at;
        return 0;
    }
    weights->options = R2D_SKELETON_WEIGHTS_NONE;
    if (args->at >= R2D_SKELETON_WEIGHTS_ACTIONS)
    {
        return 0;
    }
    const int changed = weights_put(args->key, &(R2dSkeletonWeightsWork){.action = args->at});
    if (changed && (args->at == R2D_SKELETON_WEIGHTS_REMOVE))
    {
        weights->picks = 0ULL;
    }
    return changed;
}

int r2d_skeleton_weights_opted(const R2dSkeletonEditorCfg *args)
{
    SkeletonWeights *const weights = &s_weights;
    if (weights->options == R2D_SKELETON_WEIGHTS_WELD)
    {
        const int ends = (weights->mode == R2D_SKELETON_WEIGHTS_WELDING) && (weights->weld == args->at);
        weights->weld = args->at;
        weights->mode = ends ? R2D_SKELETON_WEIGHTS_IDLE : R2D_SKELETON_WEIGHTS_WELDING;
        return 0;
    }
    const int prunes = (weights->options == R2D_SKELETON_WEIGHTS_PRUNE) && (args->at == 0u);
    weights->options = R2D_SKELETON_WEIGHTS_NONE;
    return prunes && weights_put(args->key, &(R2dSkeletonWeightsWork){.action = R2D_SKELETON_WEIGHTS_PRUNE});
}

// 1 where the slider `at` gives a count of bones
static int weights_counts(unsigned int at)
{
    return (at == 0u) || (at == R2D_SKELETON_WEIGHTS_LIMIT);
}

int r2d_skeleton_weights_slid(const R2dSkeletonEditorCfg *args)
{
    if (args->at >= R2D_SKELETON_WEIGHTS_SLIDERS)
    {
        return 0;
    }
    const float share = arith_clamp_f32(args->place, 0.0f, 1.0f);
    if (s_weights.slider == 0u)
    {
        weights_stroke_begun();
    }
    s_weights.slider = args->at + 1u;
    s_weights.sliders[args->at] =
        weights_counts(args->at) ? arith_round_f32(1.0f + (share * (WEIGHTS_BONES_MOST - 1.0f))) : share;
    return (args->at == R2D_SKELETON_WEIGHTS_WEIGHT) && weights_slider_set(args->key, share);
}

// The numbers of the sliders of the floating panes, as the text boxes of the sliders of Spine. A press on the number of
// a slider opens its field, and a typed number goes into the slider at Enter or Tab. A number can have a fraction, and
// +, * or / before it changes the number that the slider has. Up and Down step it

// the count of the sliders of each pane whose numbers take a text, in the order of the panes
static const unsigned int s_slider_counts[R2D_SKELETON_PANES] = {
    [R2D_SKELETON_PANE_PREVIEW] = R2D_SKELETON_PREVIEW_SLIDERS,
    [R2D_SKELETON_PANE_WEIGHTS] = R2D_SKELETON_WEIGHTS_SLIDERS,
    [R2D_SKELETON_PANE_MESH_TOOLS] = R2D_SKELETON_SOFT_SLIDERS,
    [R2D_SKELETON_PANE_PLAYBACK] = R2D_SKELETON_PLAYBACK_SLIDERS,
    [R2D_SKELETON_PANE_GHOSTING] = R2D_SKELETON_GHOST_SLIDERS,
    [R2D_SKELETON_PANE_EXPORT] = 1u,
    [R2D_SKELETON_PANE_AUDIO] = 1u,
};
_Static_assert((R2D_SKELETON_GHOST_SLIDERS <= R2D_SKELETON_PANE_SLIDERS) &&
                   (R2D_SKELETON_WEIGHTS_SLIDERS <= R2D_SKELETON_PANE_SLIDERS),
               "skeleton_editor.c: the sliders of a pane pass R2D_SKELETON_PANE_SLIDERS");

// The pane of the slider `at` of the floating panes, and its place in the pane into `place`. The answer is
// R2D_SKELETON_PANES for no slider
static unsigned int slider_pane(unsigned int at, unsigned int *place)
{
    const unsigned int pane = at / R2D_SKELETON_PANE_SLIDERS;
    *place = at % R2D_SKELETON_PANE_SLIDERS;
    const int held = (pane < R2D_SKELETON_PANES) && (*place < s_slider_counts[pane]);
    return held ? pane : R2D_SKELETON_PANES;
}

// the number that the slider `at` of the pane `pane` shows
static float slider_number(unsigned int pane, unsigned int at)
{
    const float radius =
        (pane == R2D_SKELETON_PANE_WEIGHTS) ? weights_radius() : soft_radius(s_soft.sliders[R2D_SKELETON_SOFT_SIZE]);
    switch (pane)
    {
    case R2D_SKELETON_PANE_PREVIEW:
        return s_preview.sliders[s_preview.track][at];
    case R2D_SKELETON_PANE_WEIGHTS:
        return weights_counts(at) ? s_weights.sliders[at]
                                  : ((at == R2D_SKELETON_WEIGHTS_SIZE) ? radius : (100.0f * s_weights.sliders[at]));
    case R2D_SKELETON_PANE_MESH_TOOLS:
        return (at == R2D_SKELETON_SOFT_SIZE) ? radius : (100.0f * s_soft.sliders[at]);
    case R2D_SKELETON_PANE_PLAYBACK:
        // the number of a slider of Playback is a few hundred at most
        return (float)skeleton_editor_playback_shown().sliders[at];
    case R2D_SKELETON_PANE_EXPORT:
        // the frames of an export are 2^20 at most, and a float holds each whole
        return (float)skeleton_editor_exporter_shown().preview.at;
    case R2D_SKELETON_PANE_AUDIO:
        // the volume is 100 at most
        return (float)skeleton_editor_audio_shown().volume;
    default:
        return s_ghosts.settings.sliders[at];
    }
}

// the number `number` put into the slider `at` of the pane `pane`. 1 where the text of the skeleton changed
static int slider_number_put(unsigned int pane, unsigned int at, float number)
{
    const char *const key = s_skeleton_editor.key;
    int changed = 0;
    if (pane == R2D_SKELETON_PANE_PREVIEW)
    {
        (void)r2d_skeleton_preview_valued(&(R2dSkeletonEditorCfg){.at = at, .place = number});
        skeleton_editor_preview_released();
    }
    else if (pane == R2D_SKELETON_PANE_WEIGHTS)
    {
        const float counted = (number - 1.0f) / (WEIGHTS_BONES_MOST - 1.0f);
        const float shared = (at == R2D_SKELETON_WEIGHTS_SIZE) ? soft_share(number) : (0.01f * number);
        changed = r2d_skeleton_weights_slid(
            &(R2dSkeletonEditorCfg){.key = key, .at = at, .place = weights_counts(at) ? counted : shared});
        skeleton_editor_weights_released();
    }
    else if (pane == R2D_SKELETON_PANE_MESH_TOOLS)
    {
        r2d_skeleton_soft_slid(&(R2dSkeletonEditorCfg){
            .at = at, .place = (at == R2D_SKELETON_SOFT_SIZE) ? soft_share(number) : (0.01f * number)});
        skeleton_editor_soft_released();
    }
    else if (pane == R2D_SKELETON_PANE_PLAYBACK)
    {
        // a number below 0 is 0, and the slider keeps the number inside its ends
        r2d_skeleton_playback_slid(&(R2dSkeletonEditorCfg){
            .at = at,
            .to = (unsigned int)arith_round_f32(arith_clamp_f32(number, 0.0f, (float)R2D_SKELETON_FRAMES_MOST))});
        changed = r2d_skeleton_playback_released(&(R2dSkeletonEditorCfg){.key = key});
    }
    else if (pane == R2D_SKELETON_PANE_AUDIO)
    {
        // the volume goes from 0 to 100
        const float volume = arith_clamp_f32(number, 0.0f, (float)R2D_SKELETON_AUDIO_VOLUME_MOST);
        EMBED_CALL(r2d_skeleton_audio.loudness, R2dSkeletonAudioCfg, .volume = (unsigned int)arith_round_f32(volume),
                   .muted = skeleton_editor_audio_shown().muted);
    }
    else if (pane == R2D_SKELETON_PANE_EXPORT)
    {
        // a number below 0 is 0, and the panel stops at the last frame
        EMBED_CALL(r2d_skeleton_export_preview.framed, R2dSkeletonExportPreviewCfg,
                   .at = (unsigned int)arith_round_f32(arith_clamp_f32(number, 0.0f, (float)(1u << 20u))));
    }
    else
    {
        ghosts_number_put(at, number);
    }
    return changed;
}

static const char *skeleton_editor_slider_text(unsigned int at)
{
    static char s_text[R2D_SKELETON_FIELD_BYTES];
    unsigned int place = 0u;
    const unsigned int pane = slider_pane(at, &place);
    if (pane == R2D_SKELETON_PANES)
    {
        return NULL;
    }
    VerbaLinea line = mmgr_line_over(s_text, sizeof(s_text));
    // two places after the point hold each number of a slider
    const double hundredths = (double)arith_round_f32(100.0f * slider_number(pane, place));
    mmgr_line_general(&line, (hundredths / 100.0) + 0.0, 15u, 0u, EMBED_FALSE);
    (void)mmgr_line_finish(&line);
    return s_text;
}

static int skeleton_editor_slider_typed(unsigned int at, const char *text, unsigned long long length)
{
    unsigned int place = 0u;
    const unsigned int pane = slider_pane(at, &place);
    char act = '=';
    float operand = 0.0f;
    if ((pane == R2D_SKELETON_PANES) || !EMBED_CALL(r2d_skeleton_number.read, R2dSkeletonNumberCfg, .text = text,
                                                    .length = length, .act_out = &act, .number_out = &operand))
    {
        return 0;
    }
    return slider_number_put(pane, place,
                             EMBED_CALL(r2d_skeleton_number.acted, R2dSkeletonNumberCfg, .act = act,
                                        .number = slider_number(pane, place), .operand = operand));
}

static int skeleton_editor_slider_stepped(unsigned int at, float steps)
{
    unsigned int place = 0u;
    const unsigned int pane = slider_pane(at, &place);
    return (pane != R2D_SKELETON_PANES) && slider_number_put(pane, place, slider_number(pane, place) + steps);
}

void r2d_skeleton_weights_picked(const R2dSkeletonEditorCfg *args)
{
    if (args->at >= s_weights_table.bones)
    {
        return;
    }
    const unsigned long long bit = 1ULL << args->at;
    if (args->flips)
    {
        // the release of a press on a picked bone, with no drag: of several bones it alone stays, and one bone goes
        s_weights.picks = (s_weights.picks == bit) ? 0ULL : bit;
        return;
    }
    // a press on a picked bone keeps the picks for a drag, and with `adds` it turns the bone alone
    s_weights.picks =
        args->adds ? (s_weights.picks ^ bit) : (((s_weights.picks & bit) != 0ULL) ? s_weights.picks : bit);
}

void r2d_skeleton_weights_locked(const R2dSkeletonEditorCfg *args)
{
    if (args->at < s_weights_table.bones)
    {
        s_weights_lock_count =
            EMBED_CALL(r2d_skeleton_weight_list.turned, R2dSkeletonWeightListCfg, .names = s_weights_names,
                       .bone = args->at, .slot = s_weights.slot, .item = s_weights.item, .locks = s_weights_locks,
                       .lock_count = s_weights_lock_count);
        s_weights_table.locked = weights_locked();
    }
}

int r2d_skeleton_weights_ordered(const R2dSkeletonEditorCfg *args)
{
    const unsigned int bones = s_weights_table.bones;
    // the bones of the drag give no place for the drop
    if ((args->at >= bones) || (args->handle >= bones) || (args->at == args->handle) ||
        (((s_weights.picks >> args->handle) & 1ULL) != 0ULL))
    {
        return 0;
    }
    unsigned int moves = 0u;
    unsigned int before = (args->at < args->handle) ? 1u : 0u;
    for (unsigned int bone = 0u; bone < bones; bone += 1u)
    {
        const int moving = ((s_weights.picks >> bone) & 1ULL) != 0ULL;
        moves += moving ? 1u : 0u;
        before += (!moving && (bone < args->handle)) ? 1u : 0u;
    }
    const int changed = weights_put(
        args->key,
        &(R2dSkeletonWeightsWork){.action = R2D_SKELETON_WEIGHTS_ORDER, .from = args->at, .to = args->handle});
    // The bones that moved are the picks, side by side. The drop takes a bone that stays, and thus they are at most 63
    s_weights.picks = changed ? (((1ULL << moves) - 1ULL) << before) : s_weights.picks;
    return changed;
}

// the count of the bones of the list: those that each attachment of the selection has
static unsigned int weights_listed(void)
{
    unsigned int count = 0u;
    for (unsigned int bone = 0u; bone < s_weights_table.bones; bone += 1u)
    {
        // a bit is 1 or 0
        count += (unsigned int)((s_weights_others.common >> bone) & 1ULL);
    }
    return count;
}

void r2d_skeleton_weights_scrolled(const R2dSkeletonEditorCfg *args)
{
    const unsigned int bones = weights_listed();
    const long long most = (bones > R2D_SKELETON_WEIGHTS_ROWS) ? (long long)(bones - R2D_SKELETON_WEIGHTS_ROWS) : 0LL;
    const long long asked = (long long)s_weights.first + (long long)args->rows;
    // the first row lies between 0 and the count of the bones
    s_weights.first = (unsigned int)((asked < 0LL) ? 0LL : ((asked > most) ? most : asked));
}

// the `slot` of the attachment whose row of the tree has the line `line` from 1, REDDO2D_NONE for none
static unsigned int weights_line_slot(unsigned long long line)
{
    unsigned int found = REDDO2D_NONE;
    for (unsigned int slot = 0u; (found == REDDO2D_NONE) && (slot < REDDO2D_SLOTS); slot += 1u)
    {
        found = (skeleton_editor_slot_line(slot) == line) ? slot : found;
    }
    return found;
}

int r2d_skeleton_weights_pressed(const R2dSkeletonEditorCfg *args)
{
    const SkeletonEditor *const editor = &s_skeleton_editor;
    SkeletonWeights *const weights = &s_weights;
    if (args->line == 0ULL)
    {
        return 0;
    }
    if (weights->mode == R2D_SKELETON_WEIGHTS_BONES)
    {
        for (unsigned int bone = 0u; bone < editor->head.bones; bone += 1u)
        {
            const int own = (unsigned long long)editor->head.bone_lines[bone] == args->line;
            weights->bound[bone / 64u] ^= (own ? 1ULL : 0ULL) << (bone % 64u);
        }
        return 0;
    }
    const unsigned int slot = weights_line_slot(args->line);
    if (slot == REDDO2D_NONE)
    {
        return 0;
    }
    const int welds = weights->mode == R2D_SKELETON_WEIGHTS_WELDING;
    weights->mode = R2D_SKELETON_WEIGHTS_IDLE;
    weights->options = R2D_SKELETON_WEIGHTS_NONE;
    if (welds)
    {
        // an attachment gives itself no weights
        s_weights_welds = 0u;
        const int welded =
            ((slot + 1u) != editor->shape) &&
            weights_put(args->key, &(R2dSkeletonWeightsWork){.action = R2D_SKELETON_WEIGHTS_WELD, .slot = slot});
        // with no overlap or no common bones the count is 0
        skeleton_editor_toasted(
            &(R2dSkeletonToast){.action = "Weld", .things = {"Vertices", NULL}, .counts = {s_weights_welds, 0u}});
        return welded;
    }
    EMBED_CALL(r2d_skeleton_vertices.shaped, R2dSkeletonEditorCfg, .key = args->key, .line = args->line);
    return weights_put(args->key, &(R2dSkeletonWeightsWork){.action = R2D_SKELETON_WEIGHTS_BIND});
}

static const unsigned long long *skeleton_editor_weights_bound(void)
{
    return (s_weights.mode == R2D_SKELETON_WEIGHTS_BONES) ? s_weights.bound : NULL;
}

static R2dSkeletonWeightsShown skeleton_editor_weights_shown(void)
{
    const SkeletonWeights *const weights = &s_weights;
    const unsigned int bones = s_panes.pane[R2D_SKELETON_PANE_WEIGHTS].open ? weights_listed() : 0u;
    const unsigned int most = (bones > R2D_SKELETON_WEIGHTS_ROWS) ? (bones - R2D_SKELETON_WEIGHTS_ROWS) : 0u;
    const unsigned int first = (weights->first < most) ? weights->first : most;
    const unsigned int left = bones - first;
    const unsigned int rows = (left < R2D_SKELETON_WEIGHTS_ROWS) ? left : R2D_SKELETON_WEIGHTS_ROWS;
    const Reddo2dEditWeights *const table = weights_previewed();
    unsigned int at = 0u;
    for (unsigned int bone = 0u; bone < s_weights_table.bones; bone += 1u)
    {
        if (((s_weights_others.common >> bone) & 1ULL) == 0ULL)
        {
            continue;
        }
        if ((at >= first) && (at < (first + rows)))
        {
            s_weights_rows[at - first] =
                EMBED_CALL(r2d_skeleton_weight_list.row, R2dSkeletonWeightListCfg, .weights_read = table, .bone = bone,
                           .names = s_weights_names, .lines_read = s_weights_lines, .picks = weights->picks,
                           .locked = s_weights_table.locked, .vertex_picks = weights_vertices());
        }
        at += 1u;
    }
    R2dSkeletonWeightsShown shown = {.mode = weights->mode,
                                     .ready = weights->ready,
                                     .bones = bones,
                                     .first = first,
                                     .rows = rows,
                                     .row = s_weights_rows,
                                     .options = weights->options,
                                     .weld = weights->weld,
                                     .slider = weights->slider,
                                     .pruned = weights->pruned};
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = shown.sliders, .src = weights->sliders, .bytes = sizeof(shown.sliders));
    shown.sliders[R2D_SKELETON_WEIGHTS_WEIGHT] = weights_slider_weight();
    weights_tool_shown(table, &shown);
    return shown;
}
