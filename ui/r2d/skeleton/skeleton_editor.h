// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// skeleton_editor.h: the skeleton editor of reddo2d, the model of the view over the text of a .skeleton. Its views and
// its tools are those of Spine. The tab stays a view of the text, and each edit of the editor writes that text.
//
// A tab opens as a skeleton under the key of its view, and the editor shows the tab on display. The servers bake the
// sheet of each text once, and keep it in their store (sheets.h). The editor owns no cell of the sheet. It reads the
// setup pose, its frame and its bones from the store by the puts of the head that it last read.
//
// The viewport shows the frame of the setup pose and its bones. A place of the viewport is in the units of the pose,
// from the top left of the frame. One unit is a pixel of the frame.
//
// The main toolbar picks the tool, Rotate, Translate, Scale or Shear, and the axes, Local, Parent or World. A press on
// a bone selects it. A drag of the bone moves it by the tool in the axes, and the statement of the bone takes its new
// values. The writes of one drag undo as one step (skeleton_editor.c).
//
// The tree shows the bones as a hierarchy, with their slots and attachments, then the skins, the constraints, the
// events and the animations (reddo2d/tree.h). Each new sheet reads the text of the view again for the tree. A text
// that does not read keeps the tree of the last text that did (skeleton_editor.c).
//
// The mode is Setup or Animate, as Spine's switch names them. Animate mode shows the active animation at the frame on
// show, with its bones. A pick of an animation in the tree makes it the active animation and goes to animate mode. The
// controls of the playback move the frame on show, or play the animation forward or backward. A new sheet finds the
// active animation again by its name (skeleton_editor.c).
//
// A drag of a bone in animate mode gives the bone a change that no key holds. A change of the frame on show loses it.
// A key button keys its tool on the lit bone, K keys each change, and Auto Key keys each change as the drag makes it.
// Each key goes into the body of the active animation at the frame on show (skeleton_editor.c).
//
// The Dopesheet and the Graph are two tabs at the foot of animate mode, and one of them is on show. The Graph shows a
// curve for each value of each timeline of the record whose statement or key holds the cursor. With no such record, it
// shows the curves of each bone. A dot shows or hides curves, and the two tabs share one selection of keys. Frame and
// Auto fit the plot, and the wheel zooms it. A right drag pans it, and Alt with a right drag zooms each axis apart
// (skeleton_editor.c).
//
// A press on a key of the plot selects it, and a drag in empty room draws a box. A drag of the selected keys moves them
// in time, and each of their curves on show by the rise of the pointer. A drag of a handle of a bezier gives its key a
// bezier of its own (skeleton_editor.c)
#ifndef R2D_SKELETON_EDITOR_H
#define R2D_SKELETON_EDITOR_H
#include "skeleton_shown.h"

// The tab under the view `key` opened as a skeleton. 1, or 0 where R2D_SKELETON_EDITOR_TABS tabs are open as one
int r2d_skeleton_editor_opened(const R2dSkeletonEditorCfg *args);
// the tab under the view `key` back to its text
void r2d_skeleton_editor_closed(const R2dSkeletonEditorCfg *args);
// whether the tab under the view `key` is open as a skeleton
int r2d_skeleton_editor_is_open(const R2dSkeletonEditorCfg *args);
// The editor set to the view `key` of the file at `path` from the top of the tree `root`. A new file forgets the head
// and the drag of the last one
void r2d_skeleton_editor_shown(const R2dSkeletonEditorCfg *args);
// The step at the time `now_ms`. A new sheet of the file reads its head, the frame on show and its bones. A play that
// is due moves the frame on show. A change of the text reads the rows of the Dopesheet again. 1 where what the editor
// shows changed
int r2d_skeleton_editor_step(const R2dSkeletonEditorCfg *args);
// the time of the next frame of the play, 0 where no animation plays
unsigned long long r2d_skeleton_editor_deadline_ms(const R2dSkeletonEditorCfg *args);
// The mode `mode` set. Animate mode with no active animation makes the first animation active. Setup mode ends the
// play
void r2d_skeleton_editor_moded(const R2dSkeletonEditorCfg *args);
// The animation of the row `at` of the tree made active at its first frame, in animate mode. 1, or 0 where the row is
// not an animation of the sheet
int r2d_skeleton_editor_animated(const R2dSkeletonEditorCfg *args);
// The visibility dot of the skin of the row `at` of the tree used, as Spine sets the active skin. The skin becomes the
// active skin, or no skin is active where it was. 1, or 0 where the row has no dot (skeleton_editor.c)
int r2d_skeleton_editor_skinned(const R2dSkeletonEditorCfg *args);
// The row `at` of the tree picked by a press. The group Skins picked shows New Skin under the tree, and a `slot` picked
// shows New Skin Placeholder. A skin picked shows Duplicate. With `adds` at 1 the other rows of the selection stay
// (skeleton_editor.c)
void r2d_skeleton_editor_tree_picked(const R2dSkeletonEditorCfg *args);
// New Skin of Spine on the view `key`: the block of a new skin goes into the text as one step of undo. The line of its
// statement from 1, or 0 where the text takes no block (skeleton_editor.c)
unsigned int r2d_skeleton_editor_skin_made(const R2dSkeletonEditorCfg *args);
// New Skin Placeholder of Spine on the view `key`: a `placeholder` statement of the picked `slot` goes into the text as
// one step of undo. The line of the statement from 1, or 0 where no press picked a `slot` or the text takes none
// (skeleton_editor.c)
unsigned int r2d_skeleton_editor_placeholder_made(const R2dSkeletonEditorCfg *args);
// A press on the skin icon of the row `at`. Each skin that names its bone or its constraint opens, and the rows of the
// record under them are the selection, as in Spine. The answer is the line from 1 of the first of them, 0 for none
// (skeleton_editor.c)
unsigned int r2d_skeleton_editor_skin_row(const R2dSkeletonEditorCfg *args);
// Add to Skin of Spine on the view `key`. With the mode off, the mode goes on and the picked bone or constraint goes
// into the active skin. With the mode on, the mode goes off. 1 where the text changes (skeleton_editor.c)
int r2d_skeleton_editor_skin_added(const R2dSkeletonEditorCfg *args);
// The picked bone or constraint into the active skin while the mode of Add to Skin is on. 1 where the text changes
int r2d_skeleton_editor_skin_linked(const R2dSkeletonEditorCfg *args);
// Remove of Spine: the picked bone or constraint under the active skin out of it. 1 where the text changes
int r2d_skeleton_editor_skin_removed(const R2dSkeletonEditorCfg *args);
// The control `control` of the playback used at the time `now_ms`. 1, or 0 where no animation is active in animate
// mode
int r2d_skeleton_editor_played(const R2dSkeletonEditorCfg *args);
// The frame `at` of the active animation put on show, no further than its last frame, and the play ended. 1, or 0
// where no animation is active in animate mode
int r2d_skeleton_sheet_framed(const R2dSkeletonEditorCfg *args);
// the row `at` of the Dopesheet collapsed where it shows its timelines, and else expanded
void r2d_skeleton_sheet_expanded(const R2dSkeletonEditorCfg *args);
// The key `at` of the Dopesheet selected with each key of its row at its frame, and its frame put on show. With `adds`,
// the selection keeps its keys and the key leaves it where it holds it, else joins it. Without `adds`, the key alone
// stays selected where the selection does not hold it. Its row is the row of Ctrl+A.
//
// The answer is the line of its statement from 1, and 0 where the Dopesheet has no such key
unsigned long long r2d_skeleton_sheet_keyed(const R2dSkeletonEditorCfg *args);
// the first row of the Dopesheet on show set to `at`, no further than its last row
void r2d_skeleton_sheet_scrolled(const R2dSkeletonEditorCfg *args);
// The selection takes each key of the row of the last press on a key. Where the selection holds each of them, or no
// row has a press, the selection takes each key on show
void r2d_skeleton_sheet_all(const R2dSkeletonEditorCfg *args);
// The selection takes the key before each selected key on its timeline, in place of the selected keys. With no such key
// the selection stays
void r2d_skeleton_sheet_previous(const R2dSkeletonEditorCfg *args);
// The drag of the selected keys begun at the frame `place`, and their copies where `copies`. The drag reads the body
// of the active animation from the text of the view. 1, or 0 where the selection is empty or the body does not read
int r2d_skeleton_sheet_held(const R2dSkeletonEditorCfg *args);
// The box of the Dopesheet begun at the frame `place` and the row `row_place`. With `adds`, the keys in the box join
// the selection, and else they take its place
void r2d_skeleton_sheet_boxed(const R2dSkeletonEditorCfg *args);
// The pointer of a drag of the Dopesheet at the frame `place` and the row `row_place`. A drag of keys moves them by
// whole frames, or by the frame of the pointer where `free`, no earlier than 0. The body of the animation takes the
// move as one replace. The first replace begins a step of undo, and each later one joins it. A box selects each key
// whose frame and row it holds.
//
// 1 where the text changed
int r2d_skeleton_sheet_swept(const R2dSkeletonEditorCfg *args);
// The selected keys deleted from the text as one step of undo. Where `at` is a key of the Dopesheet, the delete
// takes it alone. 1 where the text changed
int r2d_skeleton_sheet_deleted(const R2dSkeletonEditorCfg *args);
// Shift of Spine turned on or off. While it is on, each move of keys carries the keys after them, as Alt does
void r2d_skeleton_sheet_shift_turned(const R2dSkeletonEditorCfg *args);
// Offset of Spine turned on or off. While it is on, each move of keys moves them inside the loop, as Ctrl and Alt do.
// Offset goes before Shift
void r2d_skeleton_sheet_offset_turned(const R2dSkeletonEditorCfg *args);
// Adjust of Spine turned on or off. While it is on, a drag of a bone in animate mode with Rotate, Translate or Scale
// changes keys. Each selected key of the timeline of the tool on that bone takes the change of the drag
void r2d_skeleton_sheet_adjust_turned(const R2dSkeletonEditorCfg *args);
// The columns of the Dopesheet zoomed by `rows` turns of the wheel round the column `x`. A turn down zooms out, and the
// view shows each frame at most
void r2d_skeleton_sheet_zoomed(const R2dSkeletonEditorCfg *args);
// A press of the right button begins a hold of the Dopesheet. `x` is the place across the ruler as a share of it, and
// `y` the place down the rows in rows. The hold ends at the release of the editor (r2d_skeleton_editor.released)
void r2d_skeleton_sheet_pan_held(const R2dSkeletonEditorCfg *args);
// The Dopesheet of the hold moved with the pointer to the place `x`, `y`, as the right drag of Spine pans it. The
// columns move left and right, and the rows by whole rows up and down. 1, or 0 with no hold
int r2d_skeleton_sheet_panned(const R2dSkeletonEditorCfg *args);
// The columns of the hold zoomed round the place of the press, as Alt with the right drag of Spine zooms them. The move
// of the pointer to `x` gives the zoom, and a move to the right zooms in. 1, or 0 with no hold
int r2d_skeleton_sheet_stretched(const R2dSkeletonEditorCfg *args);
// Current of Spine turned on or off. While it is on, the columns of the Dopesheet follow the frame on show in a
// playback
void r2d_skeleton_sheet_current_turned(const R2dSkeletonEditorCfg *args);
// The view setting `at` of the Dopesheet or of the tree turned on or off, R2D_SKELETON_SETTING_*. With Toolbar off, the
// Dopesheet shows no bar and no strip at its foot. With Rows off, it shows no names, and its keys take the whole width.
// With Sync on, the foot shows the Graph over the Dopesheet, and the Dopesheet shows the curves on show in the Graph
// alone.
//
// With Show all skin attachments on, the tree shows the attachment of each skin under each placeholder. With it off,
// the tree shows that of the active skin alone. The Dopesheet and the Graph then show no deform of the attachment of
// another skin.
//
// A name of the tree can start with the name of the active skin and a slash. With Hide skin names on, an ellipsis
// stands in their place.
//
// A skin bone or a skin constraint is not active where the active skin does not name it. With Hide skin bones and
// constraints on, the tree shows no row for it. With Hide viewport skin bones on, the viewport, the Dopesheet and the
// Graph show no bone that is not active. With it off, each bone is active, and so shows with its attachments
void r2d_skeleton_sheet_setting_turned(const R2dSkeletonEditorCfg *args);
// the view setting `at` on where `on` is 1, and off where it is 0. Where it is so already, nothing changes
void r2d_skeleton_sheet_setting_set(const R2dSkeletonEditorCfg *args);
// 1 where the view setting `at` is on, or 0
int r2d_skeleton_sheet_setting(const R2dSkeletonEditorCfg *args);
// A drag of the edge `at` of the kept boxes begun, 2 for each box and 1 for the right edge, with the press at the
// frame `place`. 1, or 0 for a box of one frame or no selection (skeleton_editor.c)
int r2d_skeleton_sheet_edged(const R2dSkeletonEditorCfg *args);
// what the viewport shows, into `shown_out`
void r2d_skeleton_editor_view(const R2dSkeletonEditorCfg *args);
// The Pose tool of Spine, after Rotate, Translate, Scale and Shear of edit.h. It keys the timelines of the tools that
// its drag changes, and has no key button of its own
#define R2D_SKELETON_TOOL_POSE REDDO2D_TOOLS
// The Create tool of Spine. It makes bones in setup mode alone
#define R2D_SKELETON_TOOL_CREATE (R2D_SKELETON_TOOL_POSE + 1u)
// the Weights tool of Spine, which works on the selection of the Weights pane
#define R2D_SKELETON_TOOL_WEIGHTS (R2D_SKELETON_TOOL_CREATE + 1u)
// the most vertices of the outlines of a frame that the editor shows: a frame with more shows no outline
#define R2D_SKELETON_OUTLINE_VERTICES 16384u
// the words of the bits of the selected bones, one bit for each bone in the order of the skeleton
#define R2D_SKELETON_PICK_WORDS (REDDO2D_BONES / 64u)
// the words with a bit for each `slot`
#define R2D_SKELETON_SLOT_WORDS (REDDO2D_SLOTS / 64u)
_Static_assert((REDDO2D_BONES % 64u) == 0u, "skeleton_editor.h: the bits of the selected bones fill whole words");

// the tool `tool` and the axes `axes` picked
void r2d_skeleton_editor_picked(const R2dSkeletonEditorCfg *args);
// The line of the statement of the bone nearest the place `x`, `y`, from 1. 0 where no bone is inside `grip` units of
// the place
unsigned long long r2d_skeleton_editor_press(const R2dSkeletonEditorCfg *args);
// The drag of the bone whose statement is at `line`, from 0, begun at the place `x`, `y`. Where the selection has more
// than one thing, `line` can be that of an attachment, and the whole selection takes the drag. The drag reads the text
// of the view, and poses its setup as the bake does. In animate mode it poses the active animation at the frame on
// show, with the changes that no key holds. 1, or 0 where the text does not read, or where no bone has its statement at
// `line`
int r2d_skeleton_editor_grabbed(const R2dSkeletonEditorCfg *args);
// The bone of the drag moved to the place `x`, `y`, with `grip` units the reach of a press. In setup mode its
// statement takes its new values as one replace. In animate mode the bone holds a change that no key holds, and Auto
// Key keys it. The first replace of a drag begins a step of undo, and each later one joins it. 1 where the text or
// the bones on show changed
int r2d_skeleton_editor_dragged(const R2dSkeletonEditorCfg *args);
// the drag of a bone, of the keys or of a box ended
void r2d_skeleton_editor_released(const R2dSkeletonEditorCfg *args);
// The `width` pixels of the row `y` of the page `page` of the sheet from the pixel `x`, copied into `out`. 1, or 0
// where the store holds no such page, or the row passes the page
int r2d_skeleton_editor_row(const WindowImageRowCfg *args);

// The open skeleton for a call that changes it: its records and its text. The new lines go onto `lines_out`, in the
// place of those between the two lines at `places_out` from 1, each 0 for the end of the text
typedef struct
{
    const Reddo2dSkeleton *skeleton_read;
    const char *text;
    unsigned long long length;
    PlatformText *lines_out;
    unsigned int *places_out;
    void *context;
} R2dSkeletonLinesCfg;
// the call: 1, or 0 where it refuses
typedef int(R2dSkeletonLinesGiven)(const R2dSkeletonLinesCfg *args);

struct R2dSkeletonEditorCfg
{
    const char *key;
    const char *root;
    const char *path;
    unsigned long long line;
    float x;
    float y;
    float grip;
    unsigned int tool;
    unsigned int axes;
    R2dSkeletonEditorShown *shown_out;
    unsigned long long now_ms;
    unsigned int mode;
    unsigned int at;
    unsigned int control;
    float place;
    float row_place;
    int free;
    int copies;
    int adds;
    int rows;
    unsigned int handle;
    unsigned int curve;
    unsigned int preset;
    int separates;
    int carries;
    int offsets;
    float snap;
    int flips;
    unsigned int lengths;
    const char *name;
    const char *text;
    unsigned long long length;
    unsigned int keep;
    int every;
    int on;
    float zoom;
    unsigned int to;
    int steps;
    unsigned int part;
    const Reddo2dBakeView *view_read;
    R2dSheetFrame *frame_out;
    R2dSkeletonLinesGiven *lines;
    void *context;
};

typedef struct
{
    int (*opened)(const R2dSkeletonEditorCfg *args);
    void (*closed)(const R2dSkeletonEditorCfg *args);
    int (*is_open)(const R2dSkeletonEditorCfg *args);
    void (*shown)(const R2dSkeletonEditorCfg *args);
    int (*step)(const R2dSkeletonEditorCfg *args);
    unsigned long long (*deadline_ms)(const R2dSkeletonEditorCfg *args);
    void (*moded)(const R2dSkeletonEditorCfg *args);
    int (*animated)(const R2dSkeletonEditorCfg *args);
    int (*played)(const R2dSkeletonEditorCfg *args);
    void (*view)(const R2dSkeletonEditorCfg *args);
    void (*picked)(const R2dSkeletonEditorCfg *args);
    unsigned long long (*press)(const R2dSkeletonEditorCfg *args);
    int (*grabbed)(const R2dSkeletonEditorCfg *args);
    int (*dragged)(const R2dSkeletonEditorCfg *args);
    void (*released)(const R2dSkeletonEditorCfg *args);
    int (*row)(const WindowImageRowCfg *args);
    int (*skinned)(const R2dSkeletonEditorCfg *args);
    void (*tree_picked)(const R2dSkeletonEditorCfg *args);
    unsigned int (*skin_made)(const R2dSkeletonEditorCfg *args);
    unsigned int (*placeholder_made)(const R2dSkeletonEditorCfg *args);
    int (*skin_added)(const R2dSkeletonEditorCfg *args);
    int (*skin_linked)(const R2dSkeletonEditorCfg *args);
    int (*skin_removed)(const R2dSkeletonEditorCfg *args);
    unsigned int (*skin_row)(const R2dSkeletonEditorCfg *args);
} R2dSkeletonEditorNs;
EMBED_TABLE_LAYOUT(R2dSkeletonEditorNs, opened, closed, is_open, shown, step, deadline_ms, moded, animated, played,
                   view, picked, press, grabbed, dragged, released, row, skinned, tree_picked, skin_made,
                   placeholder_made, skin_added, skin_linked, skin_removed, skin_row);
EMBED_TABLE_STORAGE R2dSkeletonEditorNs r2d_skeleton_editor EMBED_UNUSED = {
    .opened = r2d_skeleton_editor_opened,
    .closed = r2d_skeleton_editor_closed,
    .is_open = r2d_skeleton_editor_is_open,
    .shown = r2d_skeleton_editor_shown,
    .step = r2d_skeleton_editor_step,
    .deadline_ms = r2d_skeleton_editor_deadline_ms,
    .moded = r2d_skeleton_editor_moded,
    .animated = r2d_skeleton_editor_animated,
    .played = r2d_skeleton_editor_played,
    .view = r2d_skeleton_editor_view,
    .picked = r2d_skeleton_editor_picked,
    .press = r2d_skeleton_editor_press,
    .grabbed = r2d_skeleton_editor_grabbed,
    .dragged = r2d_skeleton_editor_dragged,
    .released = r2d_skeleton_editor_released,
    .row = r2d_skeleton_editor_row,
    .skinned = r2d_skeleton_editor_skinned,
    .tree_picked = r2d_skeleton_editor_tree_picked,
    .skin_made = r2d_skeleton_editor_skin_made,
    .placeholder_made = r2d_skeleton_editor_placeholder_made,
    .skin_added = r2d_skeleton_editor_skin_added,
    .skin_linked = r2d_skeleton_editor_skin_linked,
    .skin_removed = r2d_skeleton_editor_skin_removed,
    .skin_row = r2d_skeleton_editor_skin_row,
};

#endif
