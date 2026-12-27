// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// skeleton_editor_keys.h: the calls of the skeleton editor (skeleton_editor.h) for the Dopesheet, the Graph and the
// keys
#ifndef R2D_SKELETON_EDITOR_KEYS_H
#define R2D_SKELETON_EDITOR_KEYS_H
#include "skeleton_editor_bone.h"
#include "skeleton_shown.h"

// the calls of the Dopesheet of the skeleton editor
typedef struct
{
    int (*framed)(const R2dSkeletonEditorCfg *args);
    void (*expanded)(const R2dSkeletonEditorCfg *args);
    unsigned long long (*keyed)(const R2dSkeletonEditorCfg *args);
    void (*scrolled)(const R2dSkeletonEditorCfg *args);
    void (*all)(const R2dSkeletonEditorCfg *args);
    int (*held)(const R2dSkeletonEditorCfg *args);
    void (*boxed)(const R2dSkeletonEditorCfg *args);
    int (*swept)(const R2dSkeletonEditorCfg *args);
    int (*deleted)(const R2dSkeletonEditorCfg *args);
    void (*shift_turned)(const R2dSkeletonEditorCfg *args);
    void (*offset_turned)(const R2dSkeletonEditorCfg *args);
    void (*adjust_turned)(const R2dSkeletonEditorCfg *args);
    void (*zoomed)(const R2dSkeletonEditorCfg *args);
    void (*pan_held)(const R2dSkeletonEditorCfg *args);
    int (*panned)(const R2dSkeletonEditorCfg *args);
    int (*stretched)(const R2dSkeletonEditorCfg *args);
    void (*current_turned)(const R2dSkeletonEditorCfg *args);
    void (*setting_turned)(const R2dSkeletonEditorCfg *args);
    void (*setting_set)(const R2dSkeletonEditorCfg *args);
    int (*setting)(const R2dSkeletonEditorCfg *args);
    int (*edged)(const R2dSkeletonEditorCfg *args);
    void (*previous)(const R2dSkeletonEditorCfg *args);
} R2dSkeletonSheetNs;
EMBED_TABLE_LAYOUT(R2dSkeletonSheetNs, framed, expanded, keyed, scrolled, all, held, boxed, swept, deleted,
                   shift_turned, offset_turned, adjust_turned, zoomed, pan_held, panned, stretched, current_turned,
                   setting_turned, setting_set, setting, edged, previous);
EMBED_TABLE_STORAGE R2dSkeletonSheetNs r2d_skeleton_sheet EMBED_UNUSED = {
    .framed = r2d_skeleton_sheet_framed,
    .expanded = r2d_skeleton_sheet_expanded,
    .keyed = r2d_skeleton_sheet_keyed,
    .scrolled = r2d_skeleton_sheet_scrolled,
    .all = r2d_skeleton_sheet_all,
    .held = r2d_skeleton_sheet_held,
    .boxed = r2d_skeleton_sheet_boxed,
    .swept = r2d_skeleton_sheet_swept,
    .deleted = r2d_skeleton_sheet_deleted,
    .shift_turned = r2d_skeleton_sheet_shift_turned,
    .offset_turned = r2d_skeleton_sheet_offset_turned,
    .adjust_turned = r2d_skeleton_sheet_adjust_turned,
    .zoomed = r2d_skeleton_sheet_zoomed,
    .pan_held = r2d_skeleton_sheet_pan_held,
    .panned = r2d_skeleton_sheet_panned,
    .stretched = r2d_skeleton_sheet_stretched,
    .current_turned = r2d_skeleton_sheet_current_turned,
    .setting_turned = r2d_skeleton_sheet_setting_turned,
    .setting_set = r2d_skeleton_sheet_setting_set,
    .setting = r2d_skeleton_sheet_setting,
    .edged = r2d_skeleton_sheet_edged,
    .previous = r2d_skeleton_sheet_previous,
};

// Auto Key turned on where it is off, and off where it is on
void r2d_skeleton_key_automatic(const R2dSkeletonEditorCfg *args);
// The key button of the tool `tool` used. The bone whose statement holds the cursor keys that tool at the frame on
// show, with its values there. With `every`, each transform tool takes a key. 1 where the text changed
int r2d_skeleton_key_set(const R2dSkeletonEditorCfg *args);
// Key Constrained of Spine: a key of each selected bone at the frame on show, with its values after the constraints. A
// tool whose values no constraint changed takes no key. 1 where the text changed (skeleton_editor.c)
int r2d_skeleton_key_constrained(const R2dSkeletonEditorCfg *args);
// K of Spine: a key of each change at the frame on show, as one step of undo. 1 where the text changed
int r2d_skeleton_key_changes(const R2dSkeletonEditorCfg *args);
// Key shown of Spine: a key at the frame on show of each tool of a bone whose timeline has a key on show. The keys on
// show are those of the curves of the Graph, or of the rows of the Dopesheet. The keys are one step of undo. 1 where
// the text changed
int r2d_skeleton_key_shown(const R2dSkeletonEditorCfg *args);
// Key Shown Hold of Spine: the keys of Key shown, where a new key can have the values of the key before it. The curve
// from that key is then linear, and thus the value holds between the two. All of it is one step of undo. 1 where the
// text changed
int r2d_skeleton_key_shown_hold(const R2dSkeletonEditorCfg *args);
// The key button of the mesh, the path, the `boundingbox` or the clip of the row `at` of the tree used, as Spine keys a
// deform. Its change that no key holds takes the key, else its vertices at the frame on show. Its `slot` must show it
// there. 1 where the text changed (skeleton_editor.c)
int r2d_skeleton_key_deformed(const R2dSkeletonEditorCfg *args);
// The key button of the bone of the row `at` of the tree used. Each change of its transform that no key holds takes a
// key. 1 where the text changed (skeleton_editor.c)
int r2d_skeleton_key_boned(const R2dSkeletonEditorCfg *args);

// the calls of the keys of the skeleton editor
typedef struct
{
    void (*automatic)(const R2dSkeletonEditorCfg *args);
    int (*set)(const R2dSkeletonEditorCfg *args);
    int (*changes)(const R2dSkeletonEditorCfg *args);
    int (*shown)(const R2dSkeletonEditorCfg *args);
    int (*deformed)(const R2dSkeletonEditorCfg *args);
    int (*boned)(const R2dSkeletonEditorCfg *args);
    int (*constrained)(const R2dSkeletonEditorCfg *args);
    int (*shown_hold)(const R2dSkeletonEditorCfg *args);
} R2dSkeletonKeyNs;
EMBED_TABLE_LAYOUT(R2dSkeletonKeyNs, automatic, set, changes, shown, deformed, boned, constrained, shown_hold);
EMBED_TABLE_STORAGE R2dSkeletonKeyNs r2d_skeleton_key EMBED_UNUSED = {
    .automatic = r2d_skeleton_key_automatic,
    .set = r2d_skeleton_key_set,
    .changes = r2d_skeleton_key_changes,
    .shown = r2d_skeleton_key_shown,
    .deformed = r2d_skeleton_key_deformed,
    .boned = r2d_skeleton_key_boned,
    .constrained = r2d_skeleton_key_constrained,
    .shown_hold = r2d_skeleton_key_shown_hold,
};

// The view `at` put on show at the foot, R2D_SKELETON_EDITOR_DOPESHEET or R2D_SKELETON_EDITOR_GRAPH. The Graph reads
// its rows from the text of the view
void r2d_skeleton_graph_tabbed(const R2dSkeletonEditorCfg *args);
// The dot of the row `at` of the Graph turned on where it is off, and off where it is on. The dot of a record turns
// each of its curves, and the dot of the overview each curve of the Graph
void r2d_skeleton_graph_dotted(const R2dSkeletonEditorCfg *args);
// Frame of Spine: the plot fitted to the selected keys of the curves whose dot is on. Where those curves hold no
// selected key, it fits them whole
void r2d_skeleton_graph_framed(const R2dSkeletonEditorCfg *args);
// Auto turned on where it is off, and off where it is on. Auto fits the plot to the curves at each read
void r2d_skeleton_graph_automatic(const R2dSkeletonEditorCfg *args);
// The arrow under frame 0 of the Graph: the plot moves a quarter of its frames to the right, so that more room
// stands before frame 0. Auto goes off
void r2d_skeleton_graph_before(const R2dSkeletonEditorCfg *args);
// The axis `at` of a drag of keys turned on where it is off, and off where it is on. The axis is
// R2D_SKELETON_GRAPH_LEFT_RIGHT or R2D_SKELETON_GRAPH_UP_DOWN, as the axes buttons of Spine. One axis stays on at least
void r2d_skeleton_graph_axis_turned(const R2dSkeletonEditorCfg *args);
// Snapping turned on where it is off, and off where it is on
void r2d_skeleton_graph_snapping_turned(const R2dSkeletonEditorCfg *args);
// The handle mode of Spine set to `at`, 0 for Value and 1 for Shape. A move and a scale of keys keep the handles of
// each key by it. Another number changes nothing
void r2d_skeleton_graph_handle_moded(const R2dSkeletonEditorCfg *args);
// Store of Spine: the body of the active animation and each of its curves kept. The Graph draws the kept curves
// behind the curves on show. Where the store holds, Store lets it go. 1, or 0 where no animation is active
int r2d_skeleton_graph_stored(const R2dSkeletonEditorCfg *args);
// Swap of Spine: the body in the store put in place of the body of the active animation, as one step of undo. The
// store keeps the body that it replaced. 1 where the text changed, and 0 where the store holds no body of the active
// animation
int r2d_skeleton_graph_swapped(const R2dSkeletonEditorCfg *args);
// A press of the Favor slider of Spine, which holds the selected keys of the curves on show for a drag. A press over
// other keys, or over keys that an edit moved, puts the slider at its middle first. 1 where the slider holds keys
int r2d_skeleton_favor_grabbed(const R2dSkeletonEditorCfg *args);
// The Favor slider moved to `x`, -1 at its left end and 1 at its right end, with a place past an end as an overshoot.
// Each key of the slider takes its value at that place, and a drag is one step of undo. 1 where the text changed
int r2d_skeleton_favor_moved(const R2dSkeletonEditorCfg *args);
// the mode of the Favor slider set to `at`, R2D_SKELETON_FAVOR_*, with the slider at its middle
void r2d_skeleton_favor_moded(const R2dSkeletonEditorCfg *args);
// The heart of Spine: the Favor slider at its middle, with the keys where they are. The next press takes them again
void r2d_skeleton_favor_centered(const R2dSkeletonEditorCfg *args);
// Lock of Spine turned in the view on show at the foot. A lock keeps the records of that view while the cursor of the
// text moves. An unlock shows the records of the cursor again
void r2d_skeleton_rows_locked(const R2dSkeletonEditorCfg *args);
// Refresh of Spine: the view on show at the foot shows the records of the cursor of the text, and a lock stays
void r2d_skeleton_rows_refreshed(const R2dSkeletonEditorCfg *args);
// Select of Spine: the line from 1 of the statement of the first record on show in the view at the foot. The cursor
// of the text goes there. 0 where no record is on show
unsigned long long r2d_skeleton_rows_selected(const R2dSkeletonEditorCfg *args);
// Ctrl+A in the Graph: the selection takes each key of the curve of the last press on a key or a handle. Where the
// selection holds each of them, or no curve on show has a press, the selection takes each key on show
void r2d_skeleton_rows_all(const R2dSkeletonEditorCfg *args);
// A press on the name of the row `at` of the view at the foot, which holds the row for a drag as in Spine. 1 where the
// row is that of a bone, or 0 where it holds no row
int r2d_skeleton_rows_held(const R2dSkeletonEditorCfg *args);
// The row of the hold moved with the pointer to `row_place`, in rows down from the first name on show. The bone takes
// the place under the pointer with each row of its own. 1, or 0 with no hold
int r2d_skeleton_rows_dragged(const R2dSkeletonEditorCfg *args);
// The hold ended. The line of the statement of its bone, or 0 where the row moved or no row has a hold
unsigned int r2d_skeleton_rows_dropped(const R2dSkeletonEditorCfg *args);
// the bits of the filter `at` of R2D_SKELETON_FILTER_*, Filter and Reset of the menu after them with none
unsigned int r2d_skeleton_filter_bits(const R2dSkeletonEditorCfg *args);
// the menu of the filters of the view on show at the foot opened, or closed where it is open
void r2d_skeleton_filter_opened(const R2dSkeletonEditorCfg *args);
// the menu of the filters closed
void r2d_skeleton_filter_closed(const R2dSkeletonEditorCfg *args);
// The filter `at` picked alone, or turned in the mask where `adds` is 1, as Ctrl or Shift does. The filters go on
void r2d_skeleton_filter_picked(const R2dSkeletonEditorCfg *args);
// the filters of the view on show at the foot turned on or off
void r2d_skeleton_filter_turned(const R2dSkeletonEditorCfg *args);
// Reset of Spine: each filter in the mask of the view on show at the foot
void r2d_skeleton_filter_reset(const R2dSkeletonEditorCfg *args);
// The plot zoomed by `rows` turns of the wheel round the frame `x` and the value `y`, both axes by the same amount. A
// turn down zooms out
void r2d_skeleton_graph_zoomed(const R2dSkeletonEditorCfg *args);
// the first row of the Graph on show set to `at`, no further than its last row
void r2d_skeleton_graph_scrolled(const R2dSkeletonEditorCfg *args);
// A press of the right button at the place `x`, `y` begins a hold of the plot. A place is a share of the plot, across
// from its left and up from its foot. With `on`, the hold is that of the names, and `row_place` is the place down them
// in rows. The hold ends at the release of the editor (r2d_skeleton_editor.released)
void r2d_skeleton_graph_held(const R2dSkeletonEditorCfg *args);
// The plot of the hold moved with the pointer to the place `x`, `y`, as the right drag of Spine pans it. A hold of the
// names moves the rows by whole rows to `row_place`. 1, or 0 with no hold
int r2d_skeleton_graph_panned(const R2dSkeletonEditorCfg *args);
// The plot of the hold zoomed round the place of the press, as Alt with the right drag of Spine zooms it. Each axis
// zooms by the move of the pointer along it, and a move to the right or up zooms in. A hold of the names moves the rows
// as `panned` does. 1, or 0 with no hold
int r2d_skeleton_graph_stretched(const R2dSkeletonEditorCfg *args);
// A press on the key `at` of the Graph. It selects the key and shows its frame, as a press in the Dopesheet does. With
// `adds` the key joins the selection, or leaves it. The answer is the line of its statement from 1, 0 for no key
unsigned long long r2d_skeleton_graph_keyed(const R2dSkeletonEditorCfg *args);
// A drag of the selected keys begun at the frame `x` and the value `y` of the plot, on the key `at` of the Graph. Each
// curve on show of a selected key goes into the drag, and the key `at` takes its snaps. 1, or 0 where it takes none
int r2d_skeleton_graph_grabbed(const R2dSkeletonEditorCfg *args);
// A drag of the handle `handle` of the bezier of the key `at` of the Graph, begun at the frame `x` and the value `y`.
// The handle 0 goes out of the key, and the handle 1 goes into the next key. A key outside the selection becomes the
// selection. The other handle of the same key turns into one line with the handle, unless that key is separate.
// With `separates`, as Alt gives it, that key becomes separate first. 1, or 0 where the key has no handles
int r2d_skeleton_graph_handled(const R2dSkeletonEditorCfg *args);
// A drag of the edge `at` of the box of the selected keys of the Graph, begun at the frame `x`. The edge 0 is its
// left, and the edge 1 its right. The moves scale each selected key in time from the other edge, by whole frames of the
// edge unless free. An edge past the other edge puts the keys in the other order. 1, or 0 where the keys stand at one
// frame
int r2d_skeleton_graph_edged(const R2dSkeletonEditorCfg *args);
// A box of the plot begun at the frame `x` and the value `y`. Without `adds` the selection starts empty
void r2d_skeleton_graph_boxed(const R2dSkeletonEditorCfg *args);
// The pointer at the frame `x` and the value `y` of the plot. A box takes it as its second corner. A drag moves its
// keys by whole frames, or with the pointer where `free` is 1, and each curve by the rise of the pointer. A handle
// follows the pointer, and its key takes a bezier of its own. 1 where the text changed. The drag and the box end at the
// release of the editor (r2d_skeleton_editor.released)
int r2d_skeleton_graph_moved(const R2dSkeletonEditorCfg *args);
// A curve button of Spine: each selected key with a curve takes the curve `curve`, REDDO2D_CURVE_LINEAR, _STEPPED or
// _BEZIER, as one step of undo. A bezier takes the handles of a line, and a bezier again resets them so. 1 where the
// text changed
int r2d_skeleton_graph_curved(const R2dSkeletonEditorCfg *args);
// A preset button of Spine: each selected key with a curve takes the preset `preset`, REDDO2D_DOPESHEET_AUTOMATIC to
// _EASE_IN, as one step of undo (dopesheet.h). 1 where the text changed
int r2d_skeleton_graph_shaped(const R2dSkeletonEditorCfg *args);

// the key `at` of the Graph deleted alone, as one step of undo: 1 where the text changed
int r2d_skeleton_graph_deleted(const R2dSkeletonEditorCfg *args);

// the calls of the Graph of the skeleton editor
typedef struct
{
    void (*tabbed)(const R2dSkeletonEditorCfg *args);
    void (*dotted)(const R2dSkeletonEditorCfg *args);
    void (*framed)(const R2dSkeletonEditorCfg *args);
    void (*automatic)(const R2dSkeletonEditorCfg *args);
    void (*before)(const R2dSkeletonEditorCfg *args);
    void (*axis_turned)(const R2dSkeletonEditorCfg *args);
    void (*snapping_turned)(const R2dSkeletonEditorCfg *args);
    void (*handle_moded)(const R2dSkeletonEditorCfg *args);
    int (*stored)(const R2dSkeletonEditorCfg *args);
    int (*swapped)(const R2dSkeletonEditorCfg *args);
    void (*zoomed)(const R2dSkeletonEditorCfg *args);
    void (*scrolled)(const R2dSkeletonEditorCfg *args);
    void (*held)(const R2dSkeletonEditorCfg *args);
    int (*panned)(const R2dSkeletonEditorCfg *args);
    int (*stretched)(const R2dSkeletonEditorCfg *args);
    unsigned long long (*keyed)(const R2dSkeletonEditorCfg *args);
    int (*grabbed)(const R2dSkeletonEditorCfg *args);
    void (*boxed)(const R2dSkeletonEditorCfg *args);
    int (*moved)(const R2dSkeletonEditorCfg *args);
    int (*handled)(const R2dSkeletonEditorCfg *args);
    int (*edged)(const R2dSkeletonEditorCfg *args);
    int (*curved)(const R2dSkeletonEditorCfg *args);
    int (*shaped)(const R2dSkeletonEditorCfg *args);
    int (*deleted)(const R2dSkeletonEditorCfg *args);
} R2dSkeletonGraphNs;
EMBED_TABLE_LAYOUT(R2dSkeletonGraphNs, tabbed, dotted, framed, automatic, before, axis_turned, snapping_turned,
                   handle_moded, stored, swapped, zoomed, scrolled, held, panned, stretched, keyed, grabbed, boxed,
                   moved, handled, edged, curved, shaped, deleted);
EMBED_TABLE_STORAGE R2dSkeletonGraphNs r2d_skeleton_graph EMBED_UNUSED = {
    .tabbed = r2d_skeleton_graph_tabbed,
    .dotted = r2d_skeleton_graph_dotted,
    .framed = r2d_skeleton_graph_framed,
    .automatic = r2d_skeleton_graph_automatic,
    .before = r2d_skeleton_graph_before,
    .axis_turned = r2d_skeleton_graph_axis_turned,
    .snapping_turned = r2d_skeleton_graph_snapping_turned,
    .handle_moded = r2d_skeleton_graph_handle_moded,
    .stored = r2d_skeleton_graph_stored,
    .swapped = r2d_skeleton_graph_swapped,
    .zoomed = r2d_skeleton_graph_zoomed,
    .scrolled = r2d_skeleton_graph_scrolled,
    .held = r2d_skeleton_graph_held,
    .panned = r2d_skeleton_graph_panned,
    .stretched = r2d_skeleton_graph_stretched,
    .keyed = r2d_skeleton_graph_keyed,
    .grabbed = r2d_skeleton_graph_grabbed,
    .boxed = r2d_skeleton_graph_boxed,
    .moved = r2d_skeleton_graph_moved,
    .handled = r2d_skeleton_graph_handled,
    .edged = r2d_skeleton_graph_edged,
    .curved = r2d_skeleton_graph_curved,
    .shaped = r2d_skeleton_graph_shaped,
    .deleted = r2d_skeleton_graph_deleted,
};

// the Favor slider of the Graph
typedef struct
{
    int (*grabbed)(const R2dSkeletonEditorCfg *args);
    int (*moved)(const R2dSkeletonEditorCfg *args);
    void (*moded)(const R2dSkeletonEditorCfg *args);
    void (*centered)(const R2dSkeletonEditorCfg *args);
} R2dSkeletonFavorNs;
EMBED_TABLE_LAYOUT(R2dSkeletonFavorNs, grabbed, moved, moded, centered);
EMBED_TABLE_STORAGE R2dSkeletonFavorNs r2d_skeleton_favor EMBED_UNUSED = {
    .grabbed = r2d_skeleton_favor_grabbed,
    .moved = r2d_skeleton_favor_moved,
    .moded = r2d_skeleton_favor_moded,
    .centered = r2d_skeleton_favor_centered,
};

// the buttons that choose the records of the Graph and of the Dopesheet
typedef struct
{
    void (*locked)(const R2dSkeletonEditorCfg *args);
    void (*refreshed)(const R2dSkeletonEditorCfg *args);
    unsigned long long (*selected)(const R2dSkeletonEditorCfg *args);
    void (*all)(const R2dSkeletonEditorCfg *args);
    int (*held)(const R2dSkeletonEditorCfg *args);
    int (*dragged)(const R2dSkeletonEditorCfg *args);
    unsigned int (*dropped)(const R2dSkeletonEditorCfg *args);
} R2dSkeletonRowsNs;
EMBED_TABLE_LAYOUT(R2dSkeletonRowsNs, locked, refreshed, selected, all, held, dragged, dropped);
EMBED_TABLE_STORAGE R2dSkeletonRowsNs r2d_skeleton_rows EMBED_UNUSED = {
    .locked = r2d_skeleton_rows_locked,
    .refreshed = r2d_skeleton_rows_refreshed,
    .selected = r2d_skeleton_rows_selected,
    .all = r2d_skeleton_rows_all,
    .held = r2d_skeleton_rows_held,
    .dragged = r2d_skeleton_rows_dragged,
    .dropped = r2d_skeleton_rows_dropped,
};

// the filters of the Graph and of the Dopesheet, and their menu
typedef struct
{
    unsigned int (*bits)(const R2dSkeletonEditorCfg *args);
    void (*opened)(const R2dSkeletonEditorCfg *args);
    void (*closed)(const R2dSkeletonEditorCfg *args);
    void (*picked)(const R2dSkeletonEditorCfg *args);
    void (*turned)(const R2dSkeletonEditorCfg *args);
    void (*reset)(const R2dSkeletonEditorCfg *args);
} R2dSkeletonFilterNs;
EMBED_TABLE_LAYOUT(R2dSkeletonFilterNs, bits, opened, closed, picked, turned, reset);
EMBED_TABLE_STORAGE R2dSkeletonFilterNs r2d_skeleton_filter EMBED_UNUSED = {
    .bits = r2d_skeleton_filter_bits,
    .opened = r2d_skeleton_filter_opened,
    .closed = r2d_skeleton_filter_closed,
    .picked = r2d_skeleton_filter_picked,
    .turned = r2d_skeleton_filter_turned,
    .reset = r2d_skeleton_filter_reset,
};

// A press on a timeline, which holds `at`, R2D_SKELETON_TIMELINE_*. A press on a ruler puts the frame on show at the
// column `place`. `control` is the floating pane of the press, for a press on one. 1 where a frame shows
// (skeleton_editor.c). The next calls are in that file too
int r2d_skeleton_timeline_held(const R2dSkeletonEditorCfg *args);
// The frame on show at the column `place` in a scrub. With Repeat on, a scrub that began on a frame of the animation
// goes on from its first frame past its last one. 1 while a press holds
int r2d_skeleton_timeline_scrubbed(const R2dSkeletonEditorCfg *args);
// the zoom of the columns from the share `place` of the slider in the pane `control`, round the middle of the ruler
void r2d_skeleton_timeline_slid(const R2dSkeletonEditorCfg *args);
// Zoom Keys of Spine: the columns from the first key to the last one across the ruler
void r2d_skeleton_timeline_fitted(const R2dSkeletonEditorCfg *args);

typedef struct
{
    int (*held)(const R2dSkeletonEditorCfg *args);
    int (*scrubbed)(const R2dSkeletonEditorCfg *args);
    void (*slid)(const R2dSkeletonEditorCfg *args);
    void (*fitted)(const R2dSkeletonEditorCfg *args);
} R2dSkeletonTimelineNs;
EMBED_TABLE_LAYOUT(R2dSkeletonTimelineNs, held, scrubbed, slid, fitted);
EMBED_TABLE_STORAGE R2dSkeletonTimelineNs r2d_skeleton_timeline EMBED_UNUSED = {
    .held = r2d_skeleton_timeline_held,
    .scrubbed = r2d_skeleton_timeline_scrubbed,
    .slid = r2d_skeleton_timeline_slid,
    .fitted = r2d_skeleton_timeline_fitted,
};

// The property `at` of each selected bone turned on or off, one of R2D_SKELETON_BONE_*, as the bone of the cursor
// turns. 1 where the text changed (skeleton_editor.c)
int r2d_skeleton_bone_keys_turned(const R2dSkeletonEditorCfg *args);

// Inherit of each selected bone keyed at the frame on show, as one step of undo. 1 where the text changed
// (skeleton_editor.c)
int r2d_skeleton_bone_keys_keyed(const R2dSkeletonEditorCfg *args);

// Separate of the tool `tool` turned on or off for each selected bone, as the bone of the cursor turns. Its keys in the
// active animation change as one step of undo. 1 where the text changed (skeleton_editor.c)
int r2d_skeleton_bone_keys_separated(const R2dSkeletonEditorCfg *args);

typedef struct
{
    int (*turned)(const R2dSkeletonEditorCfg *args);
    int (*keyed)(const R2dSkeletonEditorCfg *args);
    int (*separated)(const R2dSkeletonEditorCfg *args);
} R2dSkeletonBoneKeysNs;
EMBED_TABLE_LAYOUT(R2dSkeletonBoneKeysNs, turned, keyed, separated);
EMBED_TABLE_STORAGE R2dSkeletonBoneKeysNs r2d_skeleton_bone_keys EMBED_UNUSED = {
    .turned = r2d_skeleton_bone_keys_turned,
    .keyed = r2d_skeleton_bone_keys_keyed,
    .separated = r2d_skeleton_bone_keys_separated,
};

// the clipboard of the keys
typedef struct
{
    int (*copied)(const R2dSkeletonEditorCfg *args);
    int (*cut)(const R2dSkeletonEditorCfg *args);
    int (*pasted)(const R2dSkeletonEditorCfg *args);
    int (*pasted_hold)(const R2dSkeletonEditorCfg *args);
} R2dSkeletonClipNs;
EMBED_TABLE_LAYOUT(R2dSkeletonClipNs, copied, cut, pasted, pasted_hold);
EMBED_TABLE_STORAGE R2dSkeletonClipNs r2d_skeleton_clip EMBED_UNUSED = {
    .copied = r2d_skeleton_clip_copied,
    .cut = r2d_skeleton_clip_cut,
    .pasted = r2d_skeleton_clip_pasted,
    .pasted_hold = r2d_skeleton_clip_pasted_hold,
};

#endif
