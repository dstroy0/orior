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
#include "../../../includes/reddo/reddo2d/dopesheet.h"
#include "../../../includes/reddo/reddo2d/edit.h"
#include "../../../includes/reddo/reddo2d/edit_weights.h"
#include "../../../includes/reddo/reddo2d/metrics.h"
#include "../../../includes/reddo/reddo2d/state.h"
#include "../../../includes/reddo/reddo2d/tree.h"
#include "../../../includes/window/image.h"
#include "../sheets/sheets.h"

typedef struct R2dSkeletonEditorCfg R2dSkeletonEditorCfg;

// the tabs open as a skeleton at most
#define R2D_SKELETON_EDITOR_TABS 16u
// The rows of the tree at most: its groups, and the most records of each kind that a skeleton holds. An attachment
// can show twice, as a placeholder and under it, and the active skin can have a row under each placeholder. Each skin
// can show the names of its keys, at most the words of a statement less 2. The editor takes a cell at the count of the
// rows of the file. Then the deepest depth of a row
#define R2D_SKELETON_EDITOR_TREE_ROWS                                                                                  \
    (REDDO2D_TREE_GROUPS + REDDO2D_BONES + (2u * REDDO2D_SLOTS) + (3u * REDDO2D_ATTACHMENTS) + REDDO2D_SKINS +         \
     REDDO2D_CONSTRAINTS + REDDO2D_EVENTS + REDDO2D_ANIMATIONS + (REDDO2D_SKINS * (REDDO2D_WORDS - 2u)))
#define R2D_SKELETON_EDITOR_TREE_DEEPEST 16u

// the modes of the editor
#define R2D_SKELETON_EDITOR_SETUP 0u
#define R2D_SKELETON_EDITOR_ANIMATE 1u

// The controls of the playback, in the order of Spine's Dopesheet. They go to the first frame and to the frame before.
// Then they play backward and play forward, and go to the next frame and to the last frame. Last come the loop and the
// count
#define R2D_SKELETON_EDITOR_FIRST 0u
#define R2D_SKELETON_EDITOR_PREVIOUS 1u
#define R2D_SKELETON_EDITOR_REVERSE 2u
#define R2D_SKELETON_EDITOR_PLAY 3u
#define R2D_SKELETON_EDITOR_NEXT 4u
#define R2D_SKELETON_EDITOR_LAST 5u
#define R2D_SKELETON_EDITOR_LOOP 6u
#define R2D_SKELETON_EDITOR_CONTROLS 7u

// The state of a key button, as Spine colors one. It is off where no bone is lit or the mode is Setup. It is none
// where the bone has no key of the tool at the frame on show, and keyed where it has one. The state CHANGED stands
// where the bone has a change of the tool that no key holds
#define R2D_SKELETON_EDITOR_KEY_OFF 0u
#define R2D_SKELETON_EDITOR_KEY_NONE 1u
#define R2D_SKELETON_EDITOR_KEY_KEYED 2u
#define R2D_SKELETON_EDITOR_KEY_CHANGED 3u

// The rows and the keys of the Dopesheet at most, and the records that stay expanded at most
#define R2D_SKELETON_EDITOR_SHEET_ROWS 1024u
#define R2D_SKELETON_EDITOR_SHEET_KEYS 8192u
#define R2D_SKELETON_EDITOR_EXPANDED 64u

// A row of the Dopesheet: its kind, one of REDDO2D_DOPESHEET_*. Then come 1 for a row that can expand or else 0, 1 for
// an expanded row or else 0, and the line of its statement from 1. Then the place of its first key in the keys of the
// Dopesheet, and the count of its keys. Last come the name that it shows, and the whole name of its record, empty for
// the overview
typedef struct
{
    unsigned int kind;
    unsigned int expands;
    unsigned int expanded;
    unsigned int line;
    unsigned int first;
    unsigned int keys;
    char name[REDDO2D_CHAIN_BYTES];
    char record[REDDO2D_CHAIN_BYTES];
} R2dSkeletonSheetRow;

// A key of the Dopesheet: its frame, its curve to the next key of its timeline, and the line of its statement from 1.
// Then 1 where the selection holds it, else 0. Last, the parts that it stands after its frame (dopesheet.h)
typedef struct
{
    unsigned int frame;
    unsigned int curve;
    unsigned int line;
    unsigned int selected;
    unsigned int part;
} R2dSkeletonSheetKey;

// the place of the key `key` as a count of frames
EMBED_INLINE float r2d_skeleton_key_frames(const R2dSkeletonSheetKey *key)
{
    // a frame of an animation is a few thousand at most, far inside the places of a float
    return (float)key->frame + ((float)key->part / (float)REDDO2D_DOPESHEET_PARTS);
}

// the frame `frame` with the `part` parts after it onto `line`, with a point only where a part follows
EMBED_INLINE void r2d_skeleton_frames_put(VerbaLinea *line, unsigned int frame, unsigned int part)
{
    // a frame of the timeline is far inside the places of a double
    mmgr_line_general(line, (double)frame + ((double)part / (double)REDDO2D_DOPESHEET_PARTS), 15u, 0u, EMBED_FALSE);
}

// the last frame that the timeline shows, past the end of each animation
#define R2D_SKELETON_FRAMES_MOST 65535u

// The views at the foot of animate mode, as Spine names them, and their count. One of them is on show at a time
#define R2D_SKELETON_EDITOR_DOPESHEET 0u
#define R2D_SKELETON_EDITOR_GRAPH 1u
#define R2D_SKELETON_EDITOR_FOOT 2u

// The view settings, as Spine names them. Those of the Dopesheet are Toolbar, Rows and Sync. Those of the tree are Show
// all skin attachments, Hide skin names, Hide skin bones and constraints, Hide viewport skin bones, and Hide skeleton
// names. Delete confirmation and Double click shortcuts are those of the whole editor. Last comes Auto scroll of the
// tree.
//
// Then come their count, and their first state with a bit for each that is on. Toolbar, Rows, Hide viewport skin bones,
// Delete confirmation, Double click shortcuts and Auto scroll start on
#define R2D_SKELETON_SETTING_TOOLBAR 0u
#define R2D_SKELETON_SETTING_ROWS 1u
#define R2D_SKELETON_SETTING_SYNC 2u
#define R2D_SKELETON_SETTING_SKIN_ATTACHMENTS 3u
#define R2D_SKELETON_SETTING_SKIN_NAMES 4u
#define R2D_SKELETON_SETTING_TREE_SKIN 5u
#define R2D_SKELETON_SETTING_VIEWPORT_SKIN 6u
#define R2D_SKELETON_SETTING_SKELETON_NAMES 7u
#define R2D_SKELETON_SETTING_CONFIRM 8u
#define R2D_SKELETON_SETTING_DOUBLE 9u
#define R2D_SKELETON_SETTING_SCROLL 10u
#define R2D_SKELETON_SETTING_TOOLTIPS 11u
#define R2D_SKELETON_SETTINGS 12u
#define R2D_SKELETON_SETTINGS_FIRST 0xF43u

// the kept boxes of the Dopesheet at most
#define R2D_SKELETON_SHEET_BOXES 8u

// The sliders of a track of the Preview, as Spine names them: Speed, Mix and Alpha. Then the switches: Repeat, Hold
// Previous and Additive. Speed goes from 0 to R2D_SKELETON_PREVIEW_SPEED_MOST, Mix in seconds from 0 to
// R2D_SKELETON_PREVIEW_MIX_MOST, and Alpha from 0 to 1
#define R2D_SKELETON_PREVIEW_SPEED 0u
#define R2D_SKELETON_PREVIEW_MIX 1u
#define R2D_SKELETON_PREVIEW_ALPHA 2u
#define R2D_SKELETON_PREVIEW_SLIDERS 3u
#define R2D_SKELETON_PREVIEW_REPEAT 0u
#define R2D_SKELETON_PREVIEW_HOLD 1u
#define R2D_SKELETON_PREVIEW_ADDITIVE 2u
#define R2D_SKELETON_PREVIEW_SWITCHES 3u
#define R2D_SKELETON_PREVIEW_SPEED_MOST 2.0f
#define R2D_SKELETON_PREVIEW_MIX_MOST 2.0f

// The floating panes of the view, one for each view of Spine that stands beside the viewport
#define R2D_SKELETON_PANE_PREVIEW 0u
#define R2D_SKELETON_PANE_WEIGHTS 1u
#define R2D_SKELETON_PANE_MESH_TOOLS 2u
#define R2D_SKELETON_PANE_ANIMATIONS 3u
#define R2D_SKELETON_PANE_SKINS 4u
#define R2D_SKELETON_PANE_PLAYBACK 5u
#define R2D_SKELETON_PANE_SLOT_COLOR 6u
#define R2D_SKELETON_PANE_GHOSTING 7u
#define R2D_SKELETON_PANE_METRICS 8u
#define R2D_SKELETON_PANE_OUTLINE 9u
#define R2D_SKELETON_PANE_TIMELINE 10u
#define R2D_SKELETON_PANES 11u

// A floating pane: whether it is open, whether a drag gave it a place, and that place from the top left of the view
typedef struct
{
    int open;
    int placed;
    float place[2];
} R2dSkeletonPane;

// The floating panes, R2D_SKELETON_PANE_* each, and their order, the pane on top last. Then come the pane that a drag
// of its title holds plus 1, 0 for none, and the place of that press in the pane
typedef struct
{
    R2dSkeletonPane pane[R2D_SKELETON_PANES];
    unsigned int order[R2D_SKELETON_PANES];
    unsigned int held;
    float grip[2];
} R2dSkeletonPanesShown;

// The lists of the Animations view and of the Skins view of Spine, and the rows of each on show
#define R2D_SKELETON_LIST_ANIMATIONS 0u
#define R2D_SKELETON_LIST_SKINS 1u
#define R2D_SKELETON_LIST_PINS 2u
#define R2D_SKELETON_LISTS 3u
#define R2D_SKELETON_LIST_ROWS 8u

// The lists as the view shows them. First come the count of each list and its first entry on show. Then come the row of
// the tree of each entry on show, REDDO2D_NONE for none. The row of the active animation and that of the active skin
// follow, REDDO2D_NONE for none. Last come a bit for each skin on show that has a pin, and the pin that a drag holds
// plus 1, 0 for none
typedef struct
{
    unsigned int count[R2D_SKELETON_LISTS];
    unsigned int first[R2D_SKELETON_LISTS];
    unsigned int rows[R2D_SKELETON_LISTS][R2D_SKELETON_LIST_ROWS];
    unsigned int active[2];
    unsigned int pinned;
    unsigned int held;
} R2dSkeletonListsShown;

// The Slot Color view of Spine. Its numbers are the hue, the saturation and the brightness, then red, green, blue and
// the alpha. The first six have a radio button, and the bar shows the number of the one that is on. The area shows the
// two others of its three. The last field has the hex digits
#define R2D_SKELETON_TINT_HUE 0u
#define R2D_SKELETON_TINT_SATURATION 1u
#define R2D_SKELETON_TINT_BRIGHTNESS 2u
#define R2D_SKELETON_TINT_RED 3u
#define R2D_SKELETON_TINT_GREEN 4u
#define R2D_SKELETON_TINT_BLUE 5u
#define R2D_SKELETON_TINT_CHANNELS 6u
#define R2D_SKELETON_TINT_ALPHA 6u
#define R2D_SKELETON_TINT_HEX 7u
#define R2D_SKELETON_TINT_FIELDS 8u
// what a press of the view holds: the bar of the alpha, the area, or the bar of the channel
#define R2D_SKELETON_TINT_HELD_ALPHA 0u
#define R2D_SKELETON_TINT_HELD_AREA 1u
#define R2D_SKELETON_TINT_HELD_BAR 2u

// Slot Color as the view shows it: 1 where the selection has a `slot`, and 1 where the view hides its numbers. Then
// come the channel of the bar and the color 0xRRGGBBAA. The place of the color in the area and on the bar follows, from
// 0 to 1. Last come the digits of the fields
typedef struct
{
    int offered;
    int small;
    unsigned int channel;
    unsigned int color;
    float mark[2];
    float bar;
    const char *texts[R2D_SKELETON_TINT_FIELDS];
} R2dSkeletonTintShown;

// The Playback view of Spine: its sliders Timeline FPS and Speed, the most of each, and its checks Stepped and
// Interpolated. The least of a slider is 1. The speed is in percent
#define R2D_SKELETON_PLAYBACK_FPS 0u
#define R2D_SKELETON_PLAYBACK_SPEED 1u
#define R2D_SKELETON_PLAYBACK_SLIDERS 2u
#define R2D_SKELETON_PLAYBACK_FPS_MOST 60u
#define R2D_SKELETON_PLAYBACK_SPEED_MOST 200u
#define R2D_SKELETON_PLAYBACK_STEPPED 0u
#define R2D_SKELETON_PLAYBACK_INTERPOLATED 1u
#define R2D_SKELETON_PLAYBACK_CHECKS 2u

// Playback as the view shows it: the number of each slider, the slider of the drag plus 1, 0 for none, and a bit for
// each check
typedef struct
{
    unsigned int sliders[R2D_SKELETON_PLAYBACK_SLIDERS];
    unsigned int slider;
    unsigned int checks;
} R2dSkeletonPlaybackShown;

// The `Ghosting` view of Spine. Its sections are Frames, Keys and Motion Vectors. The checks of a section are Before,
// After and, for Frames alone, Current. Each section has a color for Before and one for After. Frames and Keys have two
// selects each: how a ghost shows its images, and how it shows its outline
#define R2D_SKELETON_GHOST_FRAMES 0u
#define R2D_SKELETON_GHOST_KEYS 1u
#define R2D_SKELETON_GHOST_MOTION 2u
#define R2D_SKELETON_GHOST_SECTIONS 3u
#define R2D_SKELETON_GHOST_BEFORE 0u
#define R2D_SKELETON_GHOST_AFTER 1u
#define R2D_SKELETON_GHOST_CURRENT 2u
#define R2D_SKELETON_GHOST_CHECKS 3u
#define R2D_SKELETON_GHOST_COLORS (2u * R2D_SKELETON_GHOST_SECTIONS)
#define R2D_SKELETON_GHOST_LOOKS 4u
// the ways of a select: none, then Images or Silhouette, then Solid or Xray
#define R2D_SKELETON_GHOST_NONE 0u
#define R2D_SKELETON_GHOST_IMAGES 1u
#define R2D_SKELETON_GHOST_SOLID 2u
#define R2D_SKELETON_GHOST_SILHOUETTE 1u
#define R2D_SKELETON_GHOST_XRAY 2u
#define R2D_SKELETON_GHOST_WAYS 3u
// The sliders: three for each section, which are the frames before, the frames after and the step. The third one of
// Motion Vectors is the threshold in pixels. Then come the X offset and the Y offset in pixels for each frame
#define R2D_SKELETON_GHOST_SECTION_SLIDERS 3u
#define R2D_SKELETON_GHOST_OFFSETS (R2D_SKELETON_GHOST_SECTION_SLIDERS * R2D_SKELETON_GHOST_SECTIONS)
#define R2D_SKELETON_GHOST_SLIDERS (R2D_SKELETON_GHOST_OFFSETS + 2u)
#define R2D_SKELETON_GHOST_FRAMES_MOST 30.0f
#define R2D_SKELETON_GHOST_OFFSET_MOST 100.0f
// the options, a bit for each, and the buttons of the bones
#define R2D_SKELETON_GHOST_ANCHOR 0u
#define R2D_SKELETON_GHOST_TOP 1u
#define R2D_SKELETON_GHOST_LOOP 2u
#define R2D_SKELETON_GHOST_OPTIONS 3u
#define R2D_SKELETON_GHOST_BONES 0u
#define R2D_SKELETON_GHOST_LOCK 1u
#define R2D_SKELETON_GHOST_REFRESH 2u
#define R2D_SKELETON_GHOST_BUTTONS 3u

// The Metrics view of Spine: the numbers of the pose on show at the places REDDO2D_METRICS_* of metrics.h. `picked` has
// those of the selected attachments, and `picks` is 1 where the selection has an attachment
typedef struct
{
    unsigned int counts[REDDO2D_METRICS_COUNT];
    unsigned int picked[REDDO2D_METRICS_COUNT];
    int picks;
} R2dSkeletonMetricsShown;

// a line of a ghost in the pixels of the frame before its trim, and its color 0xAARRGGBB
typedef struct
{
    float ends[4];
    unsigned int color;
} R2dSkeletonGhostLine;

// `Ghosting` as the view shows it. First come a bit for each check of each section and a bit for each folded section.
// Then come the colors 0xRRGGBBAA, the ways of the selects and the numbers of the sliders. The slider of the drag plus
// 1 follows, 0 for none, and then a bit for each option and one for each lit button.
//
// `layer` has the images of the ghosts, 0 by 0 where none shows. Its offsets are the place of its left top corner in
// the frame, with y down. Last come the lines of the ghosts and their count
typedef struct
{
    unsigned int checks[R2D_SKELETON_GHOST_SECTIONS];
    unsigned int folded;
    unsigned int colors[R2D_SKELETON_GHOST_COLORS];
    unsigned int looks[R2D_SKELETON_GHOST_LOOKS];
    float sliders[R2D_SKELETON_GHOST_SLIDERS];
    unsigned int slider;
    unsigned int options;
    unsigned int buttons;
    R2dSheetFrame layer;
    const R2dSkeletonGhostLine *lines;
    unsigned int line_count;
} R2dSkeletonGhostsShown;

// The Mesh Tools view of Spine: its checks Soft selection and Hull vertices, and its sliders Size and Feather
#define R2D_SKELETON_SOFT_ON 0u
#define R2D_SKELETON_SOFT_HULL 1u
#define R2D_SKELETON_SOFT_CHECKS 2u
#define R2D_SKELETON_SOFT_SIZE 0u
#define R2D_SKELETON_SOFT_FEATHER 1u
#define R2D_SKELETON_SOFT_SLIDERS 2u

// Mesh Tools as the view shows it. First come a bit for each check, and the values of the sliders from 0 to 1. Then
// come the size in the world, and the slider of the drag plus 1, 0 for none. The share of each vertex of the selection
// follows, NULL while the soft selection changes nothing. Last come whether a ring has a middle, and that middle in the
// frame
typedef struct
{
    unsigned int checks;
    float sliders[R2D_SKELETON_SOFT_SLIDERS];
    float size;
    unsigned int slider;
    const float *shares;
    int placed;
    float middle[2];
} R2dSkeletonSoftShown;

// The floating Preview as the view shows it. First come the active track, and the animation of each track,
// REDDO2D_NONE for none. Then come the
// sliders of each track and its switches, a bit for each. Then come the slider of the drag plus 1, 0 for none, and the
// first row of the list of animations.
//
// Last come whether the pose bake reads, and the animations of its skeleton with their count. Then come the frame of
// the last pose and the size of the box of the skeleton
typedef struct
{
    unsigned int track;
    unsigned int animations[REDDO2D_TRACKS];
    float sliders[REDDO2D_TRACKS][R2D_SKELETON_PREVIEW_SLIDERS];
    unsigned int switches[REDDO2D_TRACKS];
    unsigned int slider;
    unsigned int first;
    int ready;
    const Reddo2dAnimation *list;
    unsigned int list_count;
    R2dSheetFrame frame;
    float size[2];
} R2dSkeletonPreviewShown;

// The kinds of the viewport options: bones, images, and the other attachments. Then the columns of each kind:
// selection, visibility and name tags. An option is a kind times the count of the columns, and then its column
#define R2D_SKELETON_OPTION_BONES 0u
#define R2D_SKELETON_OPTION_IMAGES 1u
#define R2D_SKELETON_OPTION_OTHERS 2u
#define R2D_SKELETON_OPTION_KINDS 3u
#define R2D_SKELETON_OPTION_SELECT 0u
#define R2D_SKELETON_OPTION_SHOW 1u
#define R2D_SKELETON_OPTION_NAME 2u
#define R2D_SKELETON_OPTION_COLUMNS 3u

// a name tag in the viewport: the row of the tree with its name, and the place of its middle in the frame
typedef struct
{
    unsigned int row;
    float x;
    float y;
} R2dSkeletonTag;

// The properties of a bone that a press turns on or off: the checks of Inherit, then Name and Select, and their count
#define R2D_SKELETON_BONE_ROTATION 0u
#define R2D_SKELETON_BONE_SCALE 1u
#define R2D_SKELETON_BONE_REFLECTION 2u
#define R2D_SKELETON_BONE_CHECKS 3u
#define R2D_SKELETON_BONE_NAME 3u
#define R2D_SKELETON_BONE_SELECT 4u
#define R2D_SKELETON_BONE_TURNS 5u
// The pane open in the Inspector: none, the icons of a bone, or the picker of a color of a bone. Then come the picker
// of the color of a `slot`, the picker of its dark color, and its blends. Last are the parts of the picker that a press
// holds
#define R2D_SKELETON_BONE_PANE_NONE 0u
#define R2D_SKELETON_BONE_PANE_ICON 1u
#define R2D_SKELETON_BONE_PANE_COLOR 2u
#define R2D_SKELETON_BONE_PANE_SLOT 3u
#define R2D_SKELETON_BONE_PANE_DARK 4u
#define R2D_SKELETON_BONE_PANE_BLEND 5u
// from the first on, the color `at` of `Ghosting`, and then the select `at` of `Ghosting`
#define R2D_SKELETON_BONE_PANE_GHOST_COLOR 6u
#define R2D_SKELETON_BONE_PANE_GHOST_LOOK (R2D_SKELETON_BONE_PANE_GHOST_COLOR + R2D_SKELETON_GHOST_COLORS)
#define R2D_SKELETON_BONE_PANE_COUNT (R2D_SKELETON_BONE_PANE_GHOST_LOOK + R2D_SKELETON_GHOST_LOOKS)
#define R2D_SKELETON_BONE_COLOR_SQUARE 0u
#define R2D_SKELETON_BONE_COLOR_HUE 1u
#define R2D_SKELETON_BONE_COLOR_ALPHA 2u
// the parts of the color of a `slot` with keys of their own under Separate, their count, and the count of the blends
#define R2D_SKELETON_SLOT_COLOR 0u
#define R2D_SKELETON_SLOT_ALPHA 1u
#define R2D_SKELETON_SLOT_PARTS 2u
#define R2D_SKELETON_SLOT_BLENDS 4u

// The position handle of a path constraint on the selected path, in the units of the pose. The places are those that
// reddo2d_path.handle gives (pose.h). `open` is 1 where the path has lines past its ends. `bone` is the first bone of
// the constraint, whose color the handle takes
typedef struct
{
    float places[REDDO2D_PATH_PLACES];
    int open;
    unsigned int bone;
} R2dSkeletonPosition;

// the color 0xRRGGBBAA of a bone, 1 where a constraint moves it, and its icon, empty for the shape of a bone
typedef struct
{
    unsigned int color;
    unsigned int constrained;
    char icon[REDDO2D_CHAIN_BYTES];
} R2dSkeletonBoneLook;

// The properties of the bone of the cursor. `offered` is 0 where the selection has no bone. Then come a bit for each
// property that is on, and one for each that takes no press. Last come the text of the length, and 1 where it takes no
// press
typedef struct
{
    int offered;
    unsigned int on;
    unsigned int locked;
    // the state of the key button of Inherit, one of R2D_SKELETON_EDITOR_KEY_*
    unsigned int inherit_state;
    // 1 where the checks of Separate show, and a bit for each tool with its check on
    int separating;
    unsigned int separate;
    const char *length;
    int length_locked;
    // the color 0xRRGGBBAA, and the icon
    unsigned int color;
    const char *icon;
} R2dSkeletonBoneShown;

// The properties of the picked `slot`. `offered` is 0 where the selection has no `slot`. `animates` is 1 where the
// color takes keys, and `locked` is 1 where Tint Black and Blending take no press.
//
// Then come 1 with Separate on, the
// color 0xRRGGBBAA and the dark color 0xRRGGBB. Then come 1 with Tint Black on, and the blend, a code of
// REDDO2D_BLEND_*. Last are the states of the key buttons of the color and of the alpha, each one of
// R2D_SKELETON_EDITOR_KEY_*. With Separate off, the button of the color is for both
typedef struct
{
    int offered;
    int animates;
    int locked;
    int separate;
    unsigned int color;
    unsigned int dark;
    int tinted;
    unsigned int blend;
    unsigned int states[R2D_SKELETON_SLOT_PARTS];
} R2dSkeletonSlotShown;

// The open pane of the Inspector, one of R2D_SKELETON_BONE_PANE_*. Then come 1 where its picker has an alpha, the
// digits of the color, and the numbers of the picker from 0 to 1. Last is the part of the picker that a press holds
typedef struct
{
    unsigned int pane;
    int alphas;
    const char *text;
    float hue;
    float saturation;
    float value;
    float alpha;
    unsigned int held;
} R2dSkeletonPickerShown;

// Split of a bone. First come whether it shows for the selected bones and whether its pane is open. Then come the
// options that are on, bits of REDDO2D_SPLIT_*, and the number of bones with its text. Last come the share of the
// number on the slider from 0 to 1, and 1 while a press holds the slider
typedef struct
{
    unsigned int offered;
    int open;
    unsigned int options;
    unsigned int count;
    const char *text;
    float share;
    int held;
} R2dSkeletonSplitShown;

// The fields of the properties of an event, as Spine orders them, and their count. Then come the names of events that a
// playback shows at one time at most
#define R2D_SKELETON_EVENT_INTEGER 0u
#define R2D_SKELETON_EVENT_FLOAT 1u
#define R2D_SKELETON_EVENT_STRING 2u
#define R2D_SKELETON_EVENT_AUDIO 3u
#define R2D_SKELETON_EVENT_VOLUME 4u
#define R2D_SKELETON_EVENT_BALANCE 5u
#define R2D_SKELETON_EVENT_FIELDS 6u
#define R2D_SKELETON_EVENT_NAMES 4u

// The properties of the picked event. `offered` is 0 where the selection is no event. `audible` is 1 for an event with
// an audio path, which has a volume and a balance. `locked` is 1 where no field takes a change, and `audio_locked`
// where the audio path takes none.
//
// Then come the text of each field, and the names that a playback shows, each empty for none
typedef struct
{
    int offered;
    int audible;
    int locked;
    int audio_locked;
    const char *texts[R2D_SKELETON_EVENT_FIELDS];
    const char *names[R2D_SKELETON_EVENT_NAMES];
} R2dSkeletonEventShown;

// The types of a row of the properties of a constraint. They are a name of a bone or a `slot`, a check, a number, a
// choice of words, and a button. Then come the key button of Reset, and Link sliders. The most rows of a constraint
// follow, and the most words of a choice
#define R2D_SKELETON_CONSTRAINT_NAME 0u
#define R2D_SKELETON_CONSTRAINT_CHECK 1u
#define R2D_SKELETON_CONSTRAINT_NUMBER 2u
#define R2D_SKELETON_CONSTRAINT_WORDS 3u
#define R2D_SKELETON_CONSTRAINT_ACT 4u
#define R2D_SKELETON_CONSTRAINT_KEY 5u
#define R2D_SKELETON_CONSTRAINT_LINK 6u
#define R2D_SKELETON_CONSTRAINT_ROWS 20u
#define R2D_SKELETON_CONSTRAINT_CHOICES 4u

// A row of those properties: its label, its type and its text. `lit` is 1 for a check that is on, and for a choice it
// is the place of its word. `state` is the state of its key button, one of R2D_SKELETON_EDITOR_KEY_*.
//
// `global` is 0 for a row with no check Global, 1 for the check off, and 2 for it on. `locked` is 1 where the row takes
// no change, and `beside` where it shares the line of the row before it. `words` are those of a choice, NULL past the
// last
typedef struct
{
    const char *label;
    unsigned int type;
    const char *text;
    unsigned int lit;
    unsigned int state;
    unsigned int global;
    int locked;
    int beside;
    // 1 for a name with a pencil, 2 for one with a pencil and a button that clears it, and else 0
    unsigned int edits;
    const char *const *words;
} R2dSkeletonConstraintRow;

// The properties of the picked constraint. A selected region or mesh gives the rows of its sequence there
// (skeleton_editor.c). There are 0 rows for each other selection
typedef struct
{
    unsigned int rows;
    R2dSkeletonConstraintRow row[R2D_SKELETON_CONSTRAINT_ROWS];
} R2dSkeletonConstraintShown;

// The fields of the bar of the Dopesheet: the frame on show, then the ends of the loop range, Loop Start and End of
// Spine. Then their count. From R2D_SKELETON_FIELD_VALUES on come the fields of the transform tools in the toolbar:
// one for Rotate, and two for each of Translate, Scale and Shear. Their count follows. Last come the digits of a field
// of the bar, and the bytes of the text of a field with its end
#define R2D_SKELETON_FIELD_FRAME 0u
#define R2D_SKELETON_FIELD_START 1u
#define R2D_SKELETON_FIELD_END 2u
#define R2D_SKELETON_FIELDS 3u
#define R2D_SKELETON_FIELD_VALUES 3u
#define R2D_SKELETON_VALUES 7u
// the field of Length of a bone in the Inspector, after the fields of the tools (skeleton_editor.c)
#define R2D_SKELETON_FIELD_LENGTH (R2D_SKELETON_FIELD_VALUES + R2D_SKELETON_VALUES)
// the field of the digits of a color, and the digits that it takes (skeleton_editor.c)
#define R2D_SKELETON_FIELD_COLOR (R2D_SKELETON_FIELD_LENGTH + 1u)
#define R2D_SKELETON_COLOR_DIGITS "0123456789abcdefABCDEF"
// the field of the number of bones of Split (skeleton_editor.c)
#define R2D_SKELETON_FIELD_SPLIT (R2D_SKELETON_FIELD_COLOR + 1u)
// the field of the name in the pane of Rename (skeleton_editor.c)
#define R2D_SKELETON_FIELD_RENAME (R2D_SKELETON_FIELD_SPLIT + 1u)
// the field of the text search of the tree (skeleton_editor.c)
#define R2D_SKELETON_FIELD_SEARCH (R2D_SKELETON_FIELD_RENAME + 1u)
// the fields Find and Replace of the pane of Find and replace (skeleton_editor.c)
#define R2D_SKELETON_FIELD_FIND (R2D_SKELETON_FIELD_SEARCH + 1u)
#define R2D_SKELETON_FIELD_REPLACE (R2D_SKELETON_FIELD_FIND + 1u)
// the fields of an event, in the order of R2D_SKELETON_EVENT_* (skeleton_editor.c)
#define R2D_SKELETON_FIELD_TINT (R2D_SKELETON_FIELD_REPLACE + 1u)
#define R2D_SKELETON_FIELD_EVENT (R2D_SKELETON_FIELD_TINT + R2D_SKELETON_TINT_FIELDS)
// the fields of the rows of a constraint (skeleton_editor.c)
#define R2D_SKELETON_FIELD_CONSTRAINT (R2D_SKELETON_FIELD_EVENT + R2D_SKELETON_EVENT_FIELDS)
// The fields of the numbers of the sliders of the floating panes: R2D_SKELETON_PANE_SLIDERS for each pane, in the order
// of the panes (skeleton_editor.c)
#define R2D_SKELETON_PANE_SLIDERS 16u
#define R2D_SKELETON_FIELD_SLIDER (R2D_SKELETON_FIELD_CONSTRAINT + R2D_SKELETON_CONSTRAINT_ROWS)
#define R2D_SKELETON_SLIDER(pane_, at_) (R2D_SKELETON_FIELD_SLIDER + ((pane_) * R2D_SKELETON_PANE_SLIDERS) + (at_))
#define R2D_SKELETON_FIELD_DIGITS 7u
#define R2D_SKELETON_FIELD_BYTES 24u
// the bytes of the string and of the audio path of an event, with the end
#define R2D_SKELETON_FIELD_LONG 256u

// The options of Find and replace, each the place of its bit, and their count. In order they are `Match case`,
// `First occurence`, `Regular expression`, `Unused` and `Missing images`
#define R2D_SKELETON_REPLACE_CASE 0u
#define R2D_SKELETON_REPLACE_FIRST 1u
#define R2D_SKELETON_REPLACE_REGEX 2u
#define R2D_SKELETON_REPLACE_UNUSED 3u
#define R2D_SKELETON_REPLACE_MISSING 4u
#define R2D_SKELETON_REPLACE_OPTIONS 5u
// its scopes, and their count: Entire project, Tree selection and Current skin
#define R2D_SKELETON_REPLACE_PROJECT 0u
#define R2D_SKELETON_REPLACE_SELECTION 1u
#define R2D_SKELETON_REPLACE_SKIN 2u
#define R2D_SKELETON_REPLACE_SCOPES 3u
// the matches that the pane has room for
#define R2D_SKELETON_REPLACE_ROWS 14u

// A match of Find and replace: its name, and the name after the replace. Then come whether its check is on, whether the
// replace changes the name, and whether the new name can go
typedef struct
{
    char name[REDDO2D_CHAIN_BYTES];
    char made[REDDO2D_CHAIN_BYTES];
    int on;
    int changes;
    int fits;
} R2dSkeletonReplaceRow;

// The pane of Find and replace: whether it is open, its two texts, the bits of its options, and its scope. Then come
// whether it looks at the paths, and the bits of its types (edit_tree.h). `wrong` is 1 where its regular expression
// does not read. The count of the matches, that of those with a check, and the first match on show follow. Last are the
// matches on show
typedef struct
{
    int open;
    const char *find;
    const char *with;
    unsigned int options;
    unsigned int scope;
    int paths;
    unsigned int types;
    int wrong;
    unsigned int count;
    unsigned int checked;
    unsigned int first;
    unsigned int rows;
    const R2dSkeletonReplaceRow *row;
} R2dSkeletonReplaceShown;

// The actions of the Weights view of Spine, in the order of its buttons, and their count. The value NONE stands for no
// open options
#define R2D_SKELETON_WEIGHTS_BIND 0u
#define R2D_SKELETON_WEIGHTS_REMOVE 1u
#define R2D_SKELETON_WEIGHTS_AUTO 2u
#define R2D_SKELETON_WEIGHTS_SMOOTH 3u
#define R2D_SKELETON_WEIGHTS_PRUNE 4u
#define R2D_SKELETON_WEIGHTS_WELD 5u
#define R2D_SKELETON_WEIGHTS_SWAP 6u
#define R2D_SKELETON_WEIGHTS_UPDATE 7u
#define R2D_SKELETON_WEIGHTS_ACTIONS 8u
#define R2D_SKELETON_WEIGHTS_NONE 0xffffffffu

// What takes the next press in the viewport or the tree: nothing of the pane, a bone for Bind, or the attachment for
// Bind. Weld takes the attachment that gives its weights
#define R2D_SKELETON_WEIGHTS_IDLE 0u
#define R2D_SKELETON_WEIGHTS_BONES 1u
#define R2D_SKELETON_WEIGHTS_MESH 2u
#define R2D_SKELETON_WEIGHTS_WELDING 3u

// The rows of the bones list on show. Then come the sliders: Bones and Threshold of Prune, Weight of Direct, and
// Strength, Size and Feather of the brushes
#define R2D_SKELETON_WEIGHTS_ROWS 8u
#define R2D_SKELETON_WEIGHTS_WEIGHT 2u
#define R2D_SKELETON_WEIGHTS_STRENGTH 3u
#define R2D_SKELETON_WEIGHTS_SIZE 4u
#define R2D_SKELETON_WEIGHTS_FEATHER 5u
#define R2D_SKELETON_WEIGHTS_LIMIT 6u
#define R2D_SKELETON_WEIGHTS_SLIDERS 7u

// the modes of the Weights tool in the order of Spine, and their count. TAKE is its Remove
#define R2D_SKELETON_WEIGHTS_DIRECT 0u
#define R2D_SKELETON_WEIGHTS_ADD 1u
#define R2D_SKELETON_WEIGHTS_TAKE 2u
#define R2D_SKELETON_WEIGHTS_REPLACE 3u
#define R2D_SKELETON_WEIGHTS_BRUSHES 4u

// the bits of the checks Pies, Overlay and Selected, and their count
#define R2D_SKELETON_WEIGHTS_PIES 1u
#define R2D_SKELETON_WEIGHTS_OVERLAY 2u
#define R2D_SKELETON_WEIGHTS_SELECTED 4u
#define R2D_SKELETON_WEIGHTS_CHECKS 3u

// what a move of a stroke of the tool did: nothing in the text, a change of the text, or the start of a box
#define R2D_SKELETON_WEIGHTS_STAYS 0u
#define R2D_SKELETON_WEIGHTS_WRITES 1u
#define R2D_SKELETON_WEIGHTS_BOXES 2u

// A bone of the bones list. First come its name, the line of its statement from 1, and its place in the bones of the
// attachment. Then come 1 where the selection
// of the list has it, and 1 where it has a lock. Then comes whether a vertex has a weight on it. Last come whether a
// selected vertex gives a weight, that weight from 0 to 1, and 1 where the selected vertices differ
typedef struct
{
    const char *name;
    unsigned int line;
    unsigned int bone;
    unsigned int picked;
    unsigned int locked;
    unsigned int has;
    unsigned int weighs;
    float weight;
    unsigned int mixed;
} R2dSkeletonWeightsRow;

// An attachment of the selection that the Weights tool works on. It has its weights, its `slot`, and the place of each
// of its bones in the bones list from 1. The place is 0 for a bone that an attachment of the selection does not have
typedef struct
{
    const Reddo2dEditWeights *table;
    unsigned int slot;
    unsigned char place[REDDO2D_BOUND_BONES];
} R2dSkeletonWeightsMesh;

// the most attachments of the selection that weights work on at once
#define R2D_SKELETON_WEIGHTS_MESHES 16u

// The floating Weights pane as the view shows it. First come what the next press does, and whether the selection can
// take weights. Then come the bones of
// the list, the first row on show, and the rows with their count.
// The open options follow, PRUNE, WELD or NONE, and the Weld on now, one of REDDO2D_WELD_*. Then come the values of
// the sliders, the slider of the drag plus 1, and the count of the weights that Prune takes.
//
// Last comes the tool: its mode, the bits of its checks, and the limit of the bones of a vertex. Then comes the radius
// of its brush in the world. A bit for each selected bone of the list follows. Then come a number that is not 0 while a
// stroke holds the pointer, and its press with the grip.
//
// `table` has the weights while the tool works on them,
// or is NULL. `mesh` then has each attachment of the selection with weights, the first of them that of `table`, and
// `meshes` is their count. `bone_at` gives the place in the list of each bone of the skeleton, from 1. Then come
// whether the pointer is on the viewport, and its place
typedef struct
{
    unsigned int mode;
    int ready;
    unsigned int bones;
    unsigned int first;
    unsigned int rows;
    const R2dSkeletonWeightsRow *row;
    unsigned int options;
    unsigned int weld;
    float sliders[R2D_SKELETON_WEIGHTS_SLIDERS];
    unsigned int slider;
    unsigned int pruned;
    unsigned int brush;
    unsigned int checks;
    unsigned int limit;
    float radius;
    unsigned long long picks;
    unsigned int stroke;
    float press[3];
    const Reddo2dEditWeights *table;
    const R2dSkeletonWeightsMesh *mesh;
    unsigned int meshes;
    const unsigned char *bone_at;
    int pointing;
    float pointer[2];
} R2dSkeletonWeightsShown;

// The rows, the keys and the points of the Graph at most. Then the curves whose dots stay set at most, and the most
// records whose dots each set where the Graph shows each bone
#define R2D_SKELETON_GRAPH_ROWS 256u
#define R2D_SKELETON_GRAPH_KEYS 4096u
#define R2D_SKELETON_GRAPH_POINTS 32768u
#define R2D_SKELETON_GRAPH_SHOWN 64u
#define R2D_SKELETON_GRAPH_FEW 4u

// The axes of a drag of keys in the Graph, a bit for each, as the axes buttons of Spine name them. Left/right moves in
// time, and up/down moves in value. Last, each axis
#define R2D_SKELETON_GRAPH_LEFT_RIGHT 1u
#define R2D_SKELETON_GRAPH_UP_DOWN 2u
#define R2D_SKELETON_GRAPH_AXES 3u

// The modes of the Favor slider of the Graph, as Spine names them. They are Favor, Blend, Shift, Linear, Average
// (curve), Average (frame), Average (all), Default, Setup and Store. Last, their count
#define R2D_SKELETON_FAVOR_FAVOR 0u
#define R2D_SKELETON_FAVOR_BLEND 1u
#define R2D_SKELETON_FAVOR_SHIFT 2u
#define R2D_SKELETON_FAVOR_LINEAR 3u
#define R2D_SKELETON_FAVOR_AVERAGE_CURVE 4u
#define R2D_SKELETON_FAVOR_AVERAGE_FRAME 5u
#define R2D_SKELETON_FAVOR_AVERAGE_ALL 6u
#define R2D_SKELETON_FAVOR_DEFAULT 7u
#define R2D_SKELETON_FAVOR_SETUP 8u
#define R2D_SKELETON_FAVOR_STORE 9u
#define R2D_SKELETON_FAVOR_MODES 10u

// The filters of the Graph and of the Dopesheet, in the order of their words in the menu of Spine. Translate, Scale and
// Shear each hold their X and their Y. Current tool holds the bone transform of the tool of the main toolbar. ALL holds
// each filter
#define R2D_SKELETON_FILTER_ROTATE 0u
#define R2D_SKELETON_FILTER_TRANSLATE 1u
#define R2D_SKELETON_FILTER_TRANSLATE_X 2u
#define R2D_SKELETON_FILTER_TRANSLATE_Y 3u
#define R2D_SKELETON_FILTER_SCALE 4u
#define R2D_SKELETON_FILTER_SCALE_X 5u
#define R2D_SKELETON_FILTER_SCALE_Y 6u
#define R2D_SKELETON_FILTER_SHEAR 7u
#define R2D_SKELETON_FILTER_SHEAR_X 8u
#define R2D_SKELETON_FILTER_SHEAR_Y 9u
#define R2D_SKELETON_FILTER_TOOL 10u
#define R2D_SKELETON_FILTER_RGBA 11u
#define R2D_SKELETON_FILTER_RGB 12u
#define R2D_SKELETON_FILTER_ALPHA 13u
#define R2D_SKELETON_FILTER_ATTACH 14u
#define R2D_SKELETON_FILTER_DEFORM 15u
#define R2D_SKELETON_FILTER_EVENT 16u
#define R2D_SKELETON_FILTER_DRAWORDER 17u
#define R2D_SKELETON_FILTER_IK 18u
#define R2D_SKELETON_FILTER_TRANSFORM 19u
#define R2D_SKELETON_FILTER_PATH 20u
#define R2D_SKELETON_FILTER_PHYSICS 21u
#define R2D_SKELETON_FILTERS 22u
#define R2D_SKELETON_FILTER_ALL ((1u << R2D_SKELETON_FILTERS) - 1u)

// A row of the Graph: its kind, one of REDDO2D_DOPESHEET_*, where a row of a timeline is one curve. Then 1 where its
// dot is on, else 0. Then the line of the statement of its record, or of the first key of its curve, from 1.
//
// A curve then holds its timeline, its place among the curves of its key, and the count of those curves. The place of
// its first point and the count of its points follow. Then come the place of its first key and the count of its keys.
// Then come the name that it shows, and the whole name of its record, empty for the overview. The same curve in the
// store of the Graph comes next: the place of its first point, and the count of its points, 0 for none. Last come the
// values of the curve at rest, in the units of its keys: the default of Spine, then the setup pose (skeleton.h)
typedef struct
{
    unsigned int kind;
    unsigned int shown;
    unsigned int line;
    unsigned int timeline;
    unsigned int value;
    unsigned int curves;
    unsigned int first_point;
    unsigned int points;
    unsigned int first_key;
    unsigned int keys;
    char name[REDDO2D_CHAIN_BYTES];
    char record[REDDO2D_CHAIN_BYTES];
    unsigned int stored_first;
    unsigned int stored_points;
    float rest[2];
} R2dSkeletonGraphRow;

// a point of a curve of the Graph: its frame and its value
typedef struct
{
    float frame;
    float value;
} R2dSkeletonGraphPoint;

// A key of a curve of the Graph: its frame, its value, and the line of its statement from 1. Then 1 where the selection
// holds it, and 1 where it has the handles of a bezier. Then come the frame and the value of the handle out of the
// key, then those of the handle into the next key. Then comes the curve of the key, REDDO2D_CURVE_*. Last come the
// states of its handles, automatic and separate
typedef struct
{
    float frame;
    float value;
    unsigned int line;
    unsigned int selected;
    unsigned int handled;
    float handles[4];
    unsigned int curve;
    unsigned int automatic;
    unsigned int separate;
} R2dSkeletonGraphKey;

// The visibility dot of a skin in the tree. A row has no dot, or the dot of a skin that is not active, or the dot of
// the active skin
#define R2D_SKELETON_TREE_DOT_NONE 0u
#define R2D_SKELETON_TREE_DOT_OFF 1u
#define R2D_SKELETON_TREE_DOT_ON 2u
#define R2D_SKELETON_TREE_DOT_SKIN 3u
// The paperclip icon of an attachment in the tree. First comes a row with no icon. Then comes an attachment that its
// `slot` hides, and last the attachment that its `slot` shows
#define R2D_SKELETON_TREE_CLIP_NONE 0u
#define R2D_SKELETON_TREE_CLIP_OFF 1u
#define R2D_SKELETON_TREE_CLIP_ON 2u

// The properties under the tree, as the selection gives them: none, those of a path, those of the group Skins, and
// those of a `slot`. Then come Add to Skin and Remove of a bone or a constraint, and Duplicate of a skin. Set
// Parent of an attachment follows, those of a `boundingbox` and of a clip, and those of a bone. Last is Mesh of a
// region or of a mesh while no skin is active
#define R2D_SKELETON_PROPERTIES_NONE 0u
#define R2D_SKELETON_PROPERTIES_PATH 1u
#define R2D_SKELETON_PROPERTIES_SKINS 2u
#define R2D_SKELETON_PROPERTIES_SLOT 3u
#define R2D_SKELETON_PROPERTIES_LINK 4u
#define R2D_SKELETON_PROPERTIES_UNLINK 5u
#define R2D_SKELETON_PROPERTIES_SKIN 6u
#define R2D_SKELETON_PROPERTIES_ATTACHMENT 7u
#define R2D_SKELETON_PROPERTIES_BOUNDINGBOX 8u
#define R2D_SKELETON_PROPERTIES_CLIPPING 9u
#define R2D_SKELETON_PROPERTIES_BONE 10u
#define R2D_SKELETON_PROPERTIES_MESH 11u
#define R2D_SKELETON_PROPERTIES_EVENTS 12u
#define R2D_SKELETON_PROPERTIES_CONSTRAINTS 13u
// Clean Up and `Layered` of an animation
#define R2D_SKELETON_PROPERTIES_ANIMATION 14u
// New Animation of the group Animations
#define R2D_SKELETON_PROPERTIES_ANIMATIONS 15u
// Mesh of an attachment: an attachment with no Mesh, a region of an image, a mesh, and a linked mesh
#define R2D_SKELETON_MESH_NONE 0u
#define R2D_SKELETON_MESH_OFF 1u
#define R2D_SKELETON_MESH_ON 2u
#define R2D_SKELETON_MESH_LINKED 3u
// The words of Edit Mesh of Spine in their order. Modify, Create and Delete are its tools. New, Reset, Generate and
// Trace follow, and then the options. Each option is a bit in the order of its word
#define R2D_SKELETON_MESH_MODIFY 0u
#define R2D_SKELETON_MESH_CREATE 1u
#define R2D_SKELETON_MESH_DELETE 2u
#define R2D_SKELETON_MESH_NEW 3u
#define R2D_SKELETON_MESH_RESET 4u
#define R2D_SKELETON_MESH_GENERATE 5u
#define R2D_SKELETON_MESH_TRACE 6u
#define R2D_SKELETON_MESH_TOOLS 7u
#define R2D_SKELETON_MESH_WORDS 11u
#define R2D_SKELETON_MESH_TRIANGLES 1u
#define R2D_SKELETON_MESH_DIM 2u
#define R2D_SKELETON_MESH_ISOLATE 4u
#define R2D_SKELETON_MESH_DEFORMED 8u
// The settings of Trace of Spine in their order: Detail, Concavity, Refinement, Alpha threshold and Padding. Refresh
// comes after them
#define R2D_SKELETON_TRACE_SETTINGS 5u
#define R2D_SKELETON_TRACE_REFRESH 5u

// The mesh of Edit Mesh as the viewport shows it. First come 1 where the edit mode is on, its tool and the bits of its
// options. Then comes 1 for the open hull that New makes.
//
// The places of the vertices in the frame follow, x and y of each. Their count and the count of the vertices of the
// hull come with them. Then come the manual edges and the triangles, as
// the places of their vertices, each with its count. The bits of the selected vertices follow, and those of the
// deformed ones, NULL for none. Then come the two ends
// of the edge that a drag makes, NULL for none. The sides of the image near a vertex of a drag follow, as the two ends
// of each, and their count.
//
// Then comes 1 for a mesh with a linked mesh, or for a linked mesh. A change of its vertices changes each of them.
//
// Last comes Trace: 1 while its settings show, and the setting that a drag holds, from 1, or 0. Then come the settings
// and the most of each
typedef struct
{
    unsigned int editing;
    unsigned int tool;
    unsigned int options;
    unsigned int open;
    const float *places;
    unsigned int vertices;
    unsigned int hull;
    const unsigned int *edge;
    unsigned int edges;
    const unsigned int *triangle;
    unsigned int triangles;
    const unsigned long long *picks;
    const unsigned long long *deforms;
    const float *line;
    const float *border;
    unsigned int borders;
    unsigned int shared;
    unsigned int tracing;
    unsigned int trace_held;
    unsigned int trace[R2D_SKELETON_TRACE_SETTINGS];
    unsigned int trace_most[R2D_SKELETON_TRACE_SETTINGS];
} R2dSkeletonMeshShown;

// The edges of a mesh outside of Edit Mesh. First come the place of its attachment, 1 where Wireframe is on, and 1
// where another mesh has the same vertices. The counts of its vertices and of the vertices of its hull follow. Then
// come its manual edges and its triangles, as the places of their vertices, each with its count
typedef struct
{
    unsigned int attachment;
    unsigned int wireframe;
    unsigned int shared;
    unsigned int vertices;
    unsigned int hull;
    const unsigned int *edge;
    unsigned int edges;
    const unsigned int *triangle;
    unsigned int triangles;
} R2dSkeletonWire;
// the options of the pane of Duplicate, a bit for each in the order of REDDO2D_DUPLICATE_* (edit.h)
#define R2D_SKELETON_DUPLICATE_OPTIONS 4u

// The edits of the selected nodes of the tree, in the order of their buttons in the Inspector. Then come the options of
// their panes: Delete placeholders, Rename slot, Rename attachment and Keep image path. Duplicate keys, Duplicate
// constraints and Duplicate bones and targets follow
#define R2D_SKELETON_TREE_NONE 0u
#define R2D_SKELETON_TREE_DUPLICATE 1u
#define R2D_SKELETON_TREE_RENAME 2u
#define R2D_SKELETON_TREE_DELETE 3u
#define R2D_SKELETON_TREE_ACTIONS 4u
#define R2D_SKELETON_TREE_OPTIONS 7u

// The pane of an edit of the tree. First come the edit that is open, and a bit for each edit that the selection takes.
// Then come a bit for each option that the pane shows, and a bit for each one that is on. The name of the node follows,
// or the count of several nodes. Last come the typed name of Rename, and the line of Delete for what else goes
typedef struct
{
    unsigned int action;
    unsigned int actions;
    unsigned int offers;
    unsigned int options;
    const char *name;
    const char *typed;
    const char *note;
} R2dSkeletonTreeEditShown;

// The filters of the tree, as Spine names the types of its nodes, and their count. Then come the bits of all of them,
// and those of the attachments
#define R2D_SKELETON_TREE_FILTER_BONES 0u
#define R2D_SKELETON_TREE_FILTER_SLOTS 1u
#define R2D_SKELETON_TREE_FILTER_PLACEHOLDERS 2u
#define R2D_SKELETON_TREE_FILTER_REGION 3u
#define R2D_SKELETON_TREE_FILTER_MESH 4u
#define R2D_SKELETON_TREE_FILTER_BOUNDINGBOX 5u
#define R2D_SKELETON_TREE_FILTER_CLIPPING 6u
#define R2D_SKELETON_TREE_FILTER_PATH 7u
#define R2D_SKELETON_TREE_FILTER_POINT 8u
#define R2D_SKELETON_TREE_FILTERS 9u
#define R2D_SKELETON_TREE_FILTER_ALL ((1u << R2D_SKELETON_TREE_FILTERS) - 1u)
#define R2D_SKELETON_TREE_FILTER_ATTACHMENTS (R2D_SKELETON_TREE_FILTER_ALL & ~7u)

// A row of the tree: its kind, one of REDDO2D_TREE_*, its depth from 0, and the line of its statement from 1. A group
// with no records has the line 0. The state of the key button follows, one of
// R2D_SKELETON_EDITOR_KEY_*. A path has the button of its deform, and a `slot` has that of the attachment that it
// shows. It is R2D_SKELETON_EDITOR_KEY_OFF outside animate mode and for each other row.
//
// An attachment has a paperclip icon at the left of its button, one of R2D_SKELETON_TREE_CLIP_*.
//
// The button at its right comes next, one of R2D_SKELETON_TREE_DOT_*. A skin shows its visibility dot. A bone or a
// constraint with `skin true` shows the skin icon. Then comes 1 where a press on the skin icon picked the row. Last
// come the name that the row shows and the name of its skin. The skin is empty but for an attachment under a
// placeholder with Show all skin attachments on.
//
// The count of the bytes at the start of the name that the row leaves out stands before the name. With Hide skin names
// on, that is the name of the active skin and its slash, and an ellipsis draws there. It is 0 for each other row.
//
// The Mesh of an attachment comes after the line, one of R2D_SKELETON_MESH_*, then 1 for a mesh with Wireframe on. Then
// comes 1 for a linked mesh with Inherit timelines on.
//
// A bone and a `slot` of the hierarchy have a visibility dot for the viewport, R2D_SKELETON_TREE_DOT_ON or
// R2D_SKELETON_TREE_DOT_OFF. It is R2D_SKELETON_TREE_DOT_NONE for each other row.
//
// The identity of the row comes first in the record. `parent` is 1 where the row has rows under it, and `closed` is 1
// where its arrow hides them (skeleton_editor.c). `selected` is 1 for a row of the selection.
// `taken` is 1 where the selection keeps the row by its identity, as it does a row that is no bone and no constraint.
// `layered` is 1 for an animation with its checkbox on.
// `matched` is 1 where the text of the search matches the name of the row.
//
// `filter` is the type of the node for the filters, R2D_SKELETON_TREE_FILTER_*, or R2D_SKELETON_TREE_FILTERS for a row
// that no filter takes out. `out` is 1 where a filter takes the row out. `indent` is the depth with no row that is out,
// and `leads` is 1 where a row under it can show.
//
// Last in the record are the annotations of a bone or a `slot`, and their count. Each is the place of a constraint,
// with R2D_SKELETON_NOTE_TARGET where the row is its target. A row shows the first R2D_SKELETON_NOTES of them
#define R2D_SKELETON_NOTES 4u
#define R2D_SKELETON_NOTE_TARGET 0x80000000u
typedef struct
{
    unsigned long long id;
    unsigned int parent;
    unsigned int closed;
    unsigned int kind;
    unsigned int depth;
    unsigned int matched;
    unsigned int filter;
    unsigned int out;
    unsigned int indent;
    unsigned int leads;
    unsigned int line;
    unsigned int mesh;
    unsigned int wireframe;
    unsigned int inherits;
    unsigned int key_state;
    unsigned int clip;
    unsigned int viewport;
    unsigned int dot;
    unsigned int picked;
    unsigned int selected;
    unsigned int taken;
    unsigned int layered;
    unsigned int hidden;
    // the place of the bone of the row, REDDO2D_NONE for a row of another kind
    unsigned int bone;
    char name[REDDO2D_CHAIN_BYTES];
    char skin[REDDO2D_CHAIN_BYTES];
    unsigned int note_count;
    unsigned int notes[R2D_SKELETON_NOTES];
    // 1 where the row has a warning (warning.h)
    unsigned int warned;
    // The kind of a constraint, REDDO2D_NONE for a row of another kind. Then comes the bone that gives its icon the
    // color, REDDO2D_NONE for none
    unsigned int constraint;
    unsigned int constraint_bone;
} R2dSkeletonTreeRow;

// The camera of the viewport: the pixels of one unit of the pose, 0 where the whole frame fits the viewport. Then the
// place at the middle of the viewport in the units of the frame. Then the place of the start of the frame in the world.
// Last, 1 while the rulers show
typedef struct
{
    float zoom;
    float x;
    float y;
    float left;
    float top;
    int rulers;
} R2dSkeletonCamera;

// What a press on a timeline holds: a scrub on the ruler of the Dopesheet, of the Graph or of the Timeline pane. Then
// come a pan and the slider of the zoom of that pane
#define R2D_SKELETON_TIMELINE_FREE 0u
#define R2D_SKELETON_TIMELINE_SHEET 1u
#define R2D_SKELETON_TIMELINE_PLOT 2u
#define R2D_SKELETON_TIMELINE_PANE 3u
#define R2D_SKELETON_TIMELINE_PANS 4u
#define R2D_SKELETON_TIMELINE_SLIDES 5u

// The timeline of Spine: what a press holds, and the share of the slider of the zoom from 0 to 1
typedef struct
{
    unsigned int hold;
    float share;
} R2dSkeletonTimelineShown;

// the cameras: that of the viewport, and that of the Outline pane
#define R2D_SKELETON_CAMERA_VIEWPORT 0u
#define R2D_SKELETON_CAMERA_OUTLINE 1u

// The Outline view of Spine: its camera, 1 where it shows the ghosts, and 1 while the rectangle of the viewport shows
typedef struct
{
    R2dSkeletonCamera camera;
    int ghosts;
    int shines;
} R2dSkeletonOutlineShown;

// What the editor shows: the key of the view on show, the head of the sheet, the frame on show, and its bones. Then the
// tool and the axes of the main toolbar, and the rows of the tree and their count. The head has puts of 0 before the
// first bake of the text.
//
// Then come the mode and the active animation, with no frames where none is active. Last come the frame on show from
// the first frame of the animation, the way of the play, and whether the play loops. The way is 1 forward, -1
// backward, and 0 for none.
//
// The Dopesheet ends the record: its rows and their count, its keys and their count, and the frames of its ruler. The
// first row on show follows. Then come whether a box holds, and its corners: the frame and the row of the press, then
// those of the pointer. A frame of a corner counts from the middle of the column of frame 0, and a row from the top of
// row 0.
//
// The keys end the record: the state of the key button of each tool, R2D_SKELETON_EDITOR_KEY_*, for the bone whose
// statement holds the cursor. Then comes whether Auto Key is on.
//
// The Graph ends the record. The view on show at the foot comes first, R2D_SKELETON_EDITOR_DOPESHEET or
// R2D_SKELETON_EDITOR_GRAPH. Then come the rows of the Graph, its keys and its points, each with its count. The first
// row on show follows.
//
// The box of the plot comes next. It holds the frame at its left and the value at its foot, then the frames across it
// and the values up it. Then comes whether Auto fits the plot to the curves at each read. Last come whether a box of
// the plot holds, and its corners: the frame and the value of the press, then those of the pointer.
//
// The axes and the snapping of a drag of keys come last. `graph_axes` has a bit for each axis that a drag moves,
// R2D_SKELETON_GRAPH_LEFT_RIGHT and R2D_SKELETON_GRAPH_UP_DOWN. Then comes whether Snapping is on. Last come whether
// the drag snapped, and the value that it snapped to, for the white line of Spine.
//
// The handle mode of Spine comes next, 0 for Value and 1 for Shape (dopesheet.h). Then come the points of the
// curves in the store of the Graph, and whether Store holds them. The Favor slider comes last: its mode,
// R2D_SKELETON_FAVOR_*, and its place, -1 at its left end and 1 at its right end. Then comes whether a drag holds it.
// Then comes whether Lock of Spine holds the records of the view on show at the foot.
//
// The filters of that view follow. First come the bits of R2D_SKELETON_FILTER_* in the mask. Then come whether the
// filters are on and whether their menu is open. Then come whether Shift, Offset and Adjust of the Dopesheet are on.
//
// Then come the column at the left edge of the Dopesheet, the count of columns across it, and whether Current is on.
// Column c holds the frame c. The view settings of the Dopesheet and of the tree follow, 1 for each that is on, in the
// order of R2D_SKELETON_SETTING_*. Then come the bits of the bones that the viewport shows, one for each bone.
//
// Last come the fields of the bar of the Dopesheet. First comes whether a field is open, and which,
// R2D_SKELETON_FIELD_*. Then come its digits, their count, and whether its text is whole as the selection. Last come
// the ends of the loop range, REDDO2D_NONE for an end that the range does not hold.
//
// The floating Preferences come last. First comes whether they are open, then whether a drag placed them. Then come
// their place from the top left of the view in pixels, and whether a drag of their title holds them. Last comes the
// place of the press in the pane.
//
// The kept boxes of the Dopesheet follow, 4 numbers for each, and their count. A kept box holds the frame of its first
// key, its first row, the frame of its last key, and the row after its last.
//
// The selection of the bones, its box and whether a drag holds the box come next. The outlines of the frame on show
// follow: their records, their count and their vertices, x and y of each (bake.h).
//
// The selected path, `boundingbox` or clip follows. Its `slot` comes first, REDDO2D_NONE for none, then the type of
// its attachment. Then come whether a path closes, whether its speed is constant, and the bits of its selected
// vertices. Whether Edit Path of Spine is on and its tool of R2D_SKELETON_PATH_* follow.
//
// The world places of the selection that the editor keeps end the record, x and y of each vertex. Their count and
// whether the path closes come with them. They are the path that New makes, or a deform that the bake does not show
// yet. They are NULL and 0 else
typedef struct
{
    const char *key;
    const R2dSheetHead *head;
    const R2dSheetFrame *frame;
    const Reddo2dBakeBone *bones;
    unsigned int tool;
    unsigned int axes;
    const R2dSkeletonTreeRow *tree;
    unsigned int rows;
    unsigned int mode;
    const R2dSheetSpan *span;
    unsigned int at;
    int playing;
    int loop;
    const R2dSkeletonSheetRow *sheet;
    unsigned int sheet_rows;
    const R2dSkeletonSheetKey *keys;
    unsigned int key_count;
    unsigned int frames;
    unsigned int sheet_first;
    int boxing;
    float box[4];
    unsigned int key_states[REDDO2D_TOOLS];
    int auto_key;
    // the options of Compensation that act in the mode, and those that the drag on now applies, REDDO2D_COMPENSATE_*
    unsigned int compensate;
    unsigned int compensated;
    unsigned int tab;
    const R2dSkeletonGraphRow *graph;
    unsigned int graph_rows;
    const R2dSkeletonGraphKey *graph_keys;
    unsigned int graph_key_count;
    const R2dSkeletonGraphPoint *graph_points;
    unsigned int graph_point_count;
    unsigned int graph_first;
    float plot[4];
    int graph_auto;
    int plot_boxing;
    float plot_box[4];
    unsigned int graph_axes;
    int graph_snapping;
    int plot_snapped;
    float plot_snap;
    unsigned int graph_shape;
    const R2dSkeletonGraphPoint *graph_stored;
    int graph_storing;
    unsigned int graph_favor_mode;
    float graph_favor;
    int graph_favoring;
    int locked;
    unsigned int filter;
    int filtering;
    int filter_open;
    int sheet_shift;
    int sheet_offset;
    int sheet_adjust;
    float sheet_from;
    float sheet_across;
    int sheet_current;
    int view_settings[R2D_SKELETON_SETTINGS];
    const unsigned long long *bones_shown;
    int field_open;
    unsigned int field;
    const char *field_text;
    unsigned int field_length;
    int field_selected;
    // the text of each number field of the transform tools in the picked axes, each NULL where no bone is the selection
    const char *values[R2D_SKELETON_VALUES];
    unsigned int loop_ends[2];
    const float *sheet_boxes;
    unsigned int sheet_box_count;
    R2dSkeletonPanesShown panes;
    R2dSkeletonSoftShown soft;
    R2dSkeletonListsShown lists;
    R2dSkeletonPlaybackShown playback;
    R2dSkeletonGhostsShown ghosts;
    R2dSkeletonMetricsShown metrics;
    R2dSkeletonOutlineShown outline;
    R2dSkeletonTimelineShown timeline;
    // the frame on show, with the part of a frame that a play or a press is past it. Then the parts of a press alone
    float moment;
    unsigned int part;
    R2dSkeletonTintShown tint;
    R2dSkeletonPreviewShown preview;
    // a bit for each selected bone, and one for each `slot` with a selected attachment, each NULL for none
    const unsigned long long *bone_picks;
    const unsigned long long *slot_picks;
    int bone_boxing;
    float bone_box[4];
    const Reddo2dBakeOutline *outlines;
    unsigned int outline_count;
    const float *outline_places;
    unsigned int shape_slot;
    unsigned int shape_type;
    unsigned int shape_closed;
    unsigned int shape_constant;
    const unsigned long long *vertex_picks;
    // the origin of Rotate and Scale on the vertices, NULL for none, and whether a circle shows round it
    const float *origin;
    int origin_circled;
    // the numbers of the handles of the tool, NULL for none, and the handle that is lit, from 1
    const float *handles;
    unsigned int handle_lit;
    // the tip of a selected bone under the pointer, which a press takes for its length, and NULL for none
    const float *bone_tip;
    // the position handles of the selected path, and their count
    const R2dSkeletonPosition *positions;
    unsigned int position_count;
    // the tool before the one on now, which a press of the right button in the viewport picks
    unsigned int tool_last;
    unsigned int path_editing;
    unsigned int path_tool;
    // a bit for each vertex of the selection off its setup pose in animate mode, NULL for none
    const unsigned long long *vertex_deforms;
    const float *shape_places;
    unsigned int shape_count;
    unsigned int shape_places_closed;
    unsigned int properties;
    unsigned int picked_row;
    // 1 where the rows of the selection light and the cursor of the text lights none, and 1 where the picked animation
    // has its checkbox `Layered` on
    unsigned int rows_taken;
    unsigned int animation_layered;
    // the rows of the tree on show, as their places in the tree, and their count
    const unsigned int *tree_seen;
    unsigned int seen;
    // The bits of the types of nodes that the tree shows, whether its filters are on, and whether their menu is open
    unsigned int tree_filter;
    int tree_filtering;
    int tree_filter_open;
    // The text of the search of the tree and its length, whether its regular expression does not read, and whether the
    // tree shows its matches. Last is whether the filters take out each node that does not match
    const char *search_text;
    unsigned long long search_length;
    int search_wrong;
    int searching;
    int search_filters;
    // the pane of Find and replace
    R2dSkeletonReplaceShown replace;
    R2dSkeletonWeightsShown weights;
    // the image preview: its image, 0 by 0 while none shows, and the row of the tree that it belongs to
    R2dSheetFrame picture;
    unsigned int picture_row;
    unsigned int skin_adding;
    // whether the pane of Duplicate is open, the options that it shows, those that are on, and the name of the skin
    int duplicate_open;
    unsigned int duplicate_offers;
    unsigned int duplicate_options;
    const char *duplicate_skin;
    // the name of the mesh that the pane of the image resize asks for, NULL while the pane does not show
    const char *resize_name;
    // whether a frame is on show, also one with no image
    int framed;
    // whether Pixels is on
    int pixels;
    R2dSkeletonBoneShown bone;
    R2dSkeletonSlotShown slot;
    R2dSkeletonEventShown event;
    R2dSkeletonConstraintShown constraint;
    R2dSkeletonPickerShown picker;
    R2dSkeletonSplitShown split;
    R2dSkeletonTreeEditShown tree_edit;
    // the look of each bone of the text, in its order, and their count
    const R2dSkeletonBoneLook *bone_looks;
    unsigned int bone_look_count;
    R2dSkeletonCamera camera;
    // the bit `at` of each viewport option that is on, and the name tags on show
    unsigned int options;
    const R2dSkeletonTag *tags;
    unsigned int tag_count;
    // the line from 1 of the hidden bone under the pointer, or 0
    unsigned long long bone_hovered;
    // whether the pane of the paste asks for World or Local, and whether the pointer is on the viewport
    int pasting;
    int pointed;
    // what Set Parent takes the next press for, one of R2D_SKELETON_PARENTING_*, 0 while it is off
    unsigned int parenting;
    // The mode of the next press for a constraint, one of R2D_SKELETON_CHOOSE_*, and the kind of a new constraint. Then
    // come 1 where the press takes a path, and a bit for each kind of constraint that New can make
    unsigned int choosing;
    unsigned int choosing_kind;
    int choosing_path;
    unsigned int constraint_kinds;
    // 1 where Set Parent of a bone shows
    unsigned int bone_parents;
    unsigned int parent_offered;
    unsigned int new_offered;
    // Mesh of the picked attachment, one of R2D_SKELETON_MESH_*
    unsigned int mesh_offered;
    // 1 where Wireframe of the picked mesh is on, and 1 where Inherit timelines of the picked linked mesh is on
    unsigned int mesh_wireframe;
    unsigned int mesh_inherits;
    R2dSkeletonMeshShown mesh;
    // the edges of the selected mesh and of each mesh with Wireframe on, and their count
    const R2dSkeletonWire *wires;
    unsigned int wire_count;
} R2dSkeletonEditorShown;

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
    void (*current_turned)(const R2dSkeletonEditorCfg *args);
    void (*setting_turned)(const R2dSkeletonEditorCfg *args);
    void (*setting_set)(const R2dSkeletonEditorCfg *args);
    int (*setting)(const R2dSkeletonEditorCfg *args);
    int (*edged)(const R2dSkeletonEditorCfg *args);
} R2dSkeletonSheetNs;
EMBED_TABLE_LAYOUT(R2dSkeletonSheetNs, framed, expanded, keyed, scrolled, all, held, boxed, swept, deleted,
                   shift_turned, offset_turned, adjust_turned, zoomed, pan_held, panned, current_turned, setting_turned,
                   setting_set, setting, edged);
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
    .current_turned = r2d_skeleton_sheet_current_turned,
    .setting_turned = r2d_skeleton_sheet_setting_turned,
    .setting_set = r2d_skeleton_sheet_setting_set,
    .setting = r2d_skeleton_sheet_setting,
    .edged = r2d_skeleton_sheet_edged,
};

// Auto Key turned on where it is off, and off where it is on
void r2d_skeleton_key_automatic(const R2dSkeletonEditorCfg *args);
// The key button of the tool `tool` used. The bone whose statement holds the cursor keys that tool at the frame on
// show, with its values there. 1 where the text changed
int r2d_skeleton_key_set(const R2dSkeletonEditorCfg *args);
// K of Spine: a key of each change at the frame on show, as one step of undo. 1 where the text changed
int r2d_skeleton_key_changes(const R2dSkeletonEditorCfg *args);
// Key shown of Spine: a key at the frame on show of each tool of a bone whose timeline has a key on show. The keys on
// show are those of the curves of the Graph, or of the rows of the Dopesheet. The keys are one step of undo. 1 where
// the text changed
int r2d_skeleton_key_shown(const R2dSkeletonEditorCfg *args);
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
} R2dSkeletonKeyNs;
EMBED_TABLE_LAYOUT(R2dSkeletonKeyNs, automatic, set, changes, shown, deformed, boned);
EMBED_TABLE_STORAGE R2dSkeletonKeyNs r2d_skeleton_key EMBED_UNUSED = {
    .automatic = r2d_skeleton_key_automatic,
    .set = r2d_skeleton_key_set,
    .changes = r2d_skeleton_key_changes,
    .shown = r2d_skeleton_key_shown,
    .deformed = r2d_skeleton_key_deformed,
    .boned = r2d_skeleton_key_boned,
};

// Each option of Compensation that the bits `at` of REDDO2D_COMPENSATE_* name turned on or off
// (skeleton_editor.c)
void r2d_skeleton_compensate_turned(const R2dSkeletonEditorCfg *args);

// the call of Compensation
typedef struct
{
    void (*turned)(const R2dSkeletonEditorCfg *args);
} R2dSkeletonCompensateNs;
EMBED_TABLE_LAYOUT(R2dSkeletonCompensateNs, turned);
EMBED_TABLE_STORAGE R2dSkeletonCompensateNs r2d_skeleton_compensate EMBED_UNUSED = {
    .turned = r2d_skeleton_compensate_turned,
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
// from its left and up from its foot. The hold ends at the release of the editor (r2d_skeleton_editor.released)
void r2d_skeleton_graph_held(const R2dSkeletonEditorCfg *args);
// The plot of the hold moved with the pointer to the place `x`, `y`, as the right drag of Spine pans it. 1, or 0 with
// no hold
int r2d_skeleton_graph_panned(const R2dSkeletonEditorCfg *args);
// The plot of the hold zoomed round the place of the press, as Alt with the right drag of Spine zooms it. Each axis
// zooms by the move of the pointer along it, and a move to the right or up zooms in. 1, or 0 with no hold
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
} R2dSkeletonGraphNs;
EMBED_TABLE_LAYOUT(R2dSkeletonGraphNs, tabbed, dotted, framed, automatic, before, axis_turned, snapping_turned,
                   handle_moded, stored, swapped, zoomed, scrolled, held, panned, stretched, keyed, grabbed, boxed,
                   moved, handled, edged, curved, shaped);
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
} R2dSkeletonRowsNs;
EMBED_TABLE_LAYOUT(R2dSkeletonRowsNs, locked, refreshed, selected, all);
EMBED_TABLE_STORAGE R2dSkeletonRowsNs r2d_skeleton_rows EMBED_UNUSED = {
    .locked = r2d_skeleton_rows_locked,
    .refreshed = r2d_skeleton_rows_refreshed,
    .selected = r2d_skeleton_rows_selected,
    .all = r2d_skeleton_rows_all,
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

// Copy of Spine: the clipboard keeps the selected keys of the active animation, each with its statement and its
// curve. The text stays. 1, or 0 where the selection holds no key or the clipboard has no room
int r2d_skeleton_clip_copied(const R2dSkeletonEditorCfg *args);
// Cut of Spine: a copy of the selected keys, then their delete as one step of undo. 1 where the text changed
int r2d_skeleton_clip_cut(const R2dSkeletonEditorCfg *args);
// Paste of Spine: the keys of the clipboard put into the active animation at the frame on show. Each keeps its time
// from the first of them, and a key of the same timeline at that time goes. The pasted keys become the selection,
// as one step of undo. 1 where the text changed
int r2d_skeleton_clip_pasted(const R2dSkeletonEditorCfg *args);

// The field `at`, R2D_SKELETON_FIELD_*, opened with its number selected. A box opens empty where the range has no such
// end
void r2d_skeleton_field_opened(const R2dSkeletonEditorCfg *args);
// The `length` bytes of `text` typed into the open field. Digits go over the selection, or after the digits. Another
// byte, or digits past the room of the field, change nothing. 1 where a field is open, else 0
int r2d_skeleton_field_typed(const R2dSkeletonEditorCfg *args);
// The key `name` pressed in the open field. Backspace erases, Enter or Tab puts the number, and Escape closes the
// field. The frame field shows its frame, and a box sets its end, or clears it where it is empty. A field of a tool
// puts its value, and an arrow key steps it. 0 where no field is open, 2 where a value changed, and else 1
int r2d_skeleton_field_key(const R2dSkeletonEditorCfg *args);
// the open field closed with no change
void r2d_skeleton_field_closed(const R2dSkeletonEditorCfg *args);
// Loop Start of Spine for `at` 0, and End for 1. The end goes to the frame on show, or clears where the range holds it
void r2d_skeleton_loop_set(const R2dSkeletonEditorCfg *args);

// the fields of the bar of the Dopesheet and the ends of the loop range
typedef struct
{
    void (*opened)(const R2dSkeletonEditorCfg *args);
    int (*typed)(const R2dSkeletonEditorCfg *args);
    int (*key)(const R2dSkeletonEditorCfg *args);
    void (*closed)(const R2dSkeletonEditorCfg *args);
    void (*loop_set)(const R2dSkeletonEditorCfg *args);
} R2dSkeletonFieldNs;
EMBED_TABLE_LAYOUT(R2dSkeletonFieldNs, opened, typed, key, closed, loop_set);
EMBED_TABLE_STORAGE R2dSkeletonFieldNs r2d_skeleton_field EMBED_UNUSED = {
    .opened = r2d_skeleton_field_opened,
    .typed = r2d_skeleton_field_typed,
    .key = r2d_skeleton_field_key,
    .closed = r2d_skeleton_field_closed,
    .loop_set = r2d_skeleton_loop_set,
};

// A press on the number field `at` of the transform tools, at the height `y` in pixels. It opens the field, and a drag
// can begin there (skeleton_editor.c)
void r2d_skeleton_value_pressed(const R2dSkeletonEditorCfg *args);
// 1 while a press holds a number field
int r2d_skeleton_value_held(const R2dSkeletonEditorCfg *args);
// The drag of that field to the height `y` in pixels. Up makes the value greater. REDDO2D_EDIT_ANGLE in `keep`, for
// Shift, makes the steps smaller. The writes of one drag undo as one step. 1 where the bone changed
int r2d_skeleton_value_dragged(const R2dSkeletonEditorCfg *args);
// The wheel turned `rows` rows over the field `at`, one step for a turn, with `keep` as for the drag. 1 where the bone
// changed
int r2d_skeleton_value_turned(const R2dSkeletonEditorCfg *args);
// The key `name` with no field open. An arrow key steps the value of the picked tool. Left and Right take
// the first number, and Up and Down the second. Shift makes the step smaller. Up moves the bone up the screen.
//
// 0 for another key, with no bone as the selection or with the Pose tool. 2 where the bone changed, and else 1
int r2d_skeleton_value_keyed(const R2dSkeletonEditorCfg *args);

typedef struct
{
    void (*pressed)(const R2dSkeletonEditorCfg *args);
    int (*held)(const R2dSkeletonEditorCfg *args);
    int (*dragged)(const R2dSkeletonEditorCfg *args);
    int (*turned)(const R2dSkeletonEditorCfg *args);
    int (*keyed)(const R2dSkeletonEditorCfg *args);
} R2dSkeletonValueNs;
EMBED_TABLE_LAYOUT(R2dSkeletonValueNs, pressed, held, dragged, turned, keyed);
EMBED_TABLE_STORAGE R2dSkeletonValueNs r2d_skeleton_value EMBED_UNUSED = {
    .pressed = r2d_skeleton_value_pressed,
    .held = r2d_skeleton_value_held,
    .dragged = r2d_skeleton_value_dragged,
    .turned = r2d_skeleton_value_turned,
    .keyed = r2d_skeleton_value_keyed,
};

// The pane of Duplicate opened for the picked skin of the view `key`, with the options that the skin has a use for. 1,
// or 0 with no skin picked (skeleton_editor.c)
int r2d_skeleton_duplicate_opened(const R2dSkeletonEditorCfg *args);
// The option `at` of the pane turned on or off, where the pane shows it
void r2d_skeleton_duplicate_turned(const R2dSkeletonEditorCfg *args);
// Duplicate of Spine on the view `key`, with the options that are on. The new skin and the new keys go into the text as
// one step of undo, and the pane closes. The line of the new skin statement from 1, or 0 where the text does not change
unsigned int r2d_skeleton_duplicate_put(const R2dSkeletonEditorCfg *args);
// the pane of Duplicate closed with no change
void r2d_skeleton_duplicate_closed(const R2dSkeletonEditorCfg *args);

typedef struct
{
    int (*opened)(const R2dSkeletonEditorCfg *args);
    void (*turned)(const R2dSkeletonEditorCfg *args);
    unsigned int (*put)(const R2dSkeletonEditorCfg *args);
    void (*closed)(const R2dSkeletonEditorCfg *args);
} R2dSkeletonDuplicateNs;
EMBED_TABLE_LAYOUT(R2dSkeletonDuplicateNs, opened, turned, put, closed);
EMBED_TABLE_STORAGE R2dSkeletonDuplicateNs r2d_skeleton_duplicate EMBED_UNUSED = {
    .opened = r2d_skeleton_duplicate_opened,
    .turned = r2d_skeleton_duplicate_turned,
    .put = r2d_skeleton_duplicate_put,
    .closed = r2d_skeleton_duplicate_closed,
};

// The pane of the edit `at` of R2D_SKELETON_TREE_* opened for the selected nodes of the tree of the view `key`. A skin
// has the pane of r2d_skeleton_duplicate for its Duplicate. 1, or 0 where the selection does not take the edit
// (skeleton_editor.c)
int r2d_skeleton_tree_opened(const R2dSkeletonEditorCfg *args);
// The option `at` of the pane turned on or off, where the pane shows it
void r2d_skeleton_tree_turned(const R2dSkeletonEditorCfg *args);
// The edit of the pane on the view `key`, as one step of undo. The copies of Duplicate become the selection, and Delete
// ends the selection. Rename asks for the next node, and it asks again where the name cannot stand. Each other pane
// closes. The line from 1 that the cursor of the text takes, or 0 where the text does not change
unsigned int r2d_skeleton_tree_put(const R2dSkeletonEditorCfg *args);
// the pane closed with no change
void r2d_skeleton_tree_closed(const R2dSkeletonEditorCfg *args);
// The row `at` put into the selection or out of it, as Ctrl with a press does it for a row of each kind. The second
// selects each row on show from the lead row to the row `at`, as Shift does it, and with `adds` at 1 the others stay.
// The answer is the line from 1 that the cursor of the text takes, or 0 for an empty selection (skeleton_editor.c)
unsigned int r2d_skeleton_tree_added(const R2dSkeletonEditorCfg *args);
unsigned int r2d_skeleton_tree_ranged(const R2dSkeletonEditorCfg *args);
// The selection ended. The active animation stays, and it is then not the selection (skeleton_editor.c)
void r2d_skeleton_tree_deselected(const R2dSkeletonEditorCfg *args);

typedef struct
{
    int (*opened)(const R2dSkeletonEditorCfg *args);
    void (*turned)(const R2dSkeletonEditorCfg *args);
    unsigned int (*put)(const R2dSkeletonEditorCfg *args);
    void (*closed)(const R2dSkeletonEditorCfg *args);
    unsigned int (*added)(const R2dSkeletonEditorCfg *args);
    unsigned int (*ranged)(const R2dSkeletonEditorCfg *args);
    void (*deselected)(const R2dSkeletonEditorCfg *args);
} R2dSkeletonTreeNs;
EMBED_TABLE_LAYOUT(R2dSkeletonTreeNs, opened, turned, put, closed, added, ranged, deselected);
EMBED_TABLE_STORAGE R2dSkeletonTreeNs r2d_skeleton_tree EMBED_UNUSED = {
    .opened = r2d_skeleton_tree_opened,
    .turned = r2d_skeleton_tree_turned,
    .put = r2d_skeleton_tree_put,
    .closed = r2d_skeleton_tree_closed,
    .added = r2d_skeleton_tree_added,
    .ranged = r2d_skeleton_tree_ranged,
    .deselected = r2d_skeleton_tree_deselected,
};

// Clean Up of the selected animations in the view `key`, and `Layered` of them turned on or off, each as one step of
// undo. Each selected animation takes the state that the lead one goes to. 1, or 0 where the text does not change
// (skeleton_editor.c)
int r2d_skeleton_animation_cleaned(const R2dSkeletonEditorCfg *args);
int r2d_skeleton_animation_layered(const R2dSkeletonEditorCfg *args);
// New Animation in the view `key`, as one step of undo. The new animation is the selection, and becomes the active one
// at the next sheet. The line of its statement from 1, or 0 where the text does not change (skeleton_editor.c)
unsigned int r2d_skeleton_animation_made(const R2dSkeletonEditorCfg *args);

typedef struct
{
    int (*cleaned)(const R2dSkeletonEditorCfg *args);
    int (*layered)(const R2dSkeletonEditorCfg *args);
    unsigned int (*made)(const R2dSkeletonEditorCfg *args);
} R2dSkeletonAnimationNs;
EMBED_TABLE_LAYOUT(R2dSkeletonAnimationNs, cleaned, layered, made);
EMBED_TABLE_STORAGE R2dSkeletonAnimationNs r2d_skeleton_animation EMBED_UNUSED = {
    .cleaned = r2d_skeleton_animation_cleaned,
    .layered = r2d_skeleton_animation_layered,
    .made = r2d_skeleton_animation_made,
};

// The answer on the pane of the image resize for the view `key`: Yes for `at` 1, and No for 0. Yes scales the texture
// coordinates of the mesh. Its statement takes the new size of the image with each answer, as one step of undo. The
// line of the statement from 1, or 0 where the pane does not show (skeleton_editor.c)
unsigned int r2d_skeleton_resize_answered(const R2dSkeletonEditorCfg *args);

typedef struct
{
    unsigned int (*answered)(const R2dSkeletonEditorCfg *args);
} R2dSkeletonResizeNs;
EMBED_TABLE_LAYOUT(R2dSkeletonResizeNs, answered);
EMBED_TABLE_STORAGE R2dSkeletonResizeNs r2d_skeleton_resize EMBED_UNUSED = {
    .answered = r2d_skeleton_resize_answered,
};

// The camera `at`, R2D_SKELETON_CAMERA_*, at the zoom `zoom`, with the place `x`, `y` of the frame at its middle. A
// zoom of 0 fits the whole frame (skeleton_editor.c)
void r2d_skeleton_camera_placed(const R2dSkeletonEditorCfg *args);
// the rulers of the viewport turned on or off (skeleton_editor.c)
void r2d_skeleton_camera_ruled(const R2dSkeletonEditorCfg *args);

typedef struct
{
    void (*placed)(const R2dSkeletonEditorCfg *args);
    void (*ruled)(const R2dSkeletonEditorCfg *args);
} R2dSkeletonCameraNs;
EMBED_TABLE_LAYOUT(R2dSkeletonCameraNs, placed, ruled);
EMBED_TABLE_STORAGE R2dSkeletonCameraNs r2d_skeleton_camera EMBED_UNUSED = {
    .placed = r2d_skeleton_camera_placed,
    .ruled = r2d_skeleton_camera_ruled,
};

// A press on a timeline, which holds `at`, R2D_SKELETON_TIMELINE_*. A press on a ruler puts the frame on show at the
// column `place`. 1 where a frame shows (skeleton_editor.c). The next calls are in that file too
int r2d_skeleton_timeline_held(const R2dSkeletonEditorCfg *args);
// The frame on show at the column `place` in a scrub. With Repeat on, a scrub that began on a frame of the animation
// goes on from its first frame past its last one. 1 while a press holds
int r2d_skeleton_timeline_scrubbed(const R2dSkeletonEditorCfg *args);
// the zoom of the columns from the share `place` of the slider, round the middle of the ruler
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

// the rectangle of the viewport shown in the Outline pane for a moment from `now_ms` on (skeleton_editor.c)
void r2d_skeleton_outline_shone(const R2dSkeletonEditorCfg *args);
// the ghosts of the Outline pane turned on or off (skeleton_editor.c)
void r2d_skeleton_outline_ghosted(const R2dSkeletonEditorCfg *args);

typedef struct
{
    void (*shone)(const R2dSkeletonEditorCfg *args);
    void (*ghosted)(const R2dSkeletonEditorCfg *args);
} R2dSkeletonOutlineNs;
EMBED_TABLE_LAYOUT(R2dSkeletonOutlineNs, shone, ghosted);
EMBED_TABLE_STORAGE R2dSkeletonOutlineNs r2d_skeleton_outline EMBED_UNUSED = {
    .shone = r2d_skeleton_outline_shone,
    .ghosted = r2d_skeleton_outline_ghosted,
};

// The viewport option `at` turned on or off: a kind times R2D_SKELETON_OPTION_COLUMNS, and then the column
// (skeleton_editor.c)
void r2d_skeleton_options_turned(const R2dSkeletonEditorCfg *args);

typedef struct
{
    void (*turned)(const R2dSkeletonEditorCfg *args);
} R2dSkeletonOptionsNs;
EMBED_TABLE_LAYOUT(R2dSkeletonOptionsNs, turned);
EMBED_TABLE_STORAGE R2dSkeletonOptionsNs r2d_skeleton_options EMBED_UNUSED = {
    .turned = r2d_skeleton_options_turned,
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

// The part `at` of the color of the picked `slot` keyed at the frame on show, R2D_SKELETON_SLOT_COLOR or _ALPHA. With
// Separate off, one key holds both. 1 where the text changed (skeleton_editor.c)
int r2d_skeleton_slot_keyed(const R2dSkeletonEditorCfg *args);
// Tint Black of the picked `slot` turned on or off, with its color keys in each animation, as one step of undo. 1 where
// the text changed (skeleton_editor.c)
int r2d_skeleton_slot_tinted(const R2dSkeletonEditorCfg *args);
// The blend `at` of REDDO2D_BLEND_* given to the picked `slot`. 1 where the text changed (skeleton_editor.c)
int r2d_skeleton_slot_blended(const R2dSkeletonEditorCfg *args);
// Separate of the color and the alpha of the picked `slot` turned on or off, for the active animation. 1 where the text
// changed (skeleton_editor.c)
int r2d_skeleton_slot_separated(const R2dSkeletonEditorCfg *args);

typedef struct
{
    int (*keyed)(const R2dSkeletonEditorCfg *args);
    int (*tinted)(const R2dSkeletonEditorCfg *args);
    int (*blended)(const R2dSkeletonEditorCfg *args);
    int (*separated)(const R2dSkeletonEditorCfg *args);
} R2dSkeletonSlotNs;
EMBED_TABLE_LAYOUT(R2dSkeletonSlotNs, keyed, tinted, blended, separated);
EMBED_TABLE_STORAGE R2dSkeletonSlotNs r2d_skeleton_slot EMBED_UNUSED = {
    .keyed = r2d_skeleton_slot_keyed,
    .tinted = r2d_skeleton_slot_tinted,
    .blended = r2d_skeleton_slot_blended,
    .separated = r2d_skeleton_slot_separated,
};

// New Event of Spine in the text of the view `key`, as one step of undo. The new event becomes the pick. The answer is
// the line of its statement from 1, or 0 where the text does not change (skeleton_editor.c)
unsigned int r2d_skeleton_event_made(const R2dSkeletonEditorCfg *args);
// The event of the row `at` of the tree keyed at the frame on show with its values on show. 1 where the text changed
// (skeleton_editor.c)
int r2d_skeleton_event_keyed(const R2dSkeletonEditorCfg *args);

typedef struct
{
    unsigned int (*made)(const R2dSkeletonEditorCfg *args);
    int (*keyed)(const R2dSkeletonEditorCfg *args);
} R2dSkeletonEventNs;
EMBED_TABLE_LAYOUT(R2dSkeletonEventNs, made, keyed);
EMBED_TABLE_STORAGE R2dSkeletonEventNs r2d_skeleton_event EMBED_UNUSED = {
    .made = r2d_skeleton_event_made,
    .keyed = r2d_skeleton_event_keyed,
};

// A press on the row `at` of the properties of the picked constraint: a check, the word `to` of a choice, Match, or
// Link sliders. 1 where the text changed (skeleton_editor.c). The next three are in that file too
int r2d_skeleton_constraint_pressed(const R2dSkeletonEditorCfg *args);
// The bones or the target of the name in the row `at`. The bones become the selection. The answer is the line of the
// first one from 1, 0 for none
unsigned long long r2d_skeleton_constraint_named(const R2dSkeletonEditorCfg *args);
// The timeline of the row `at` keyed at the frame on show with its values on show. 1 where the text changed
int r2d_skeleton_constraint_keyed(const R2dSkeletonEditorCfg *args);
// Global of the row `at` turned in the statement. 1 where the text changed
int r2d_skeleton_constraint_globaled(const R2dSkeletonEditorCfg *args);
// The constraint of the row `at` under Constraints put into the gap `to` of the list, 0 over its first row, in setup
// mode. 1 where the text changed (skeleton_editor.c). The next one is Reset, in that file too
int r2d_skeleton_constraint_ordered(const R2dSkeletonEditorCfg *args);
int r2d_skeleton_constraint_settled(const R2dSkeletonEditorCfg *args);
// Copy of the settings of the picked constraint, 1 where there is one. With `on` 0 the copy goes, as another copy is
// newer. The paste gives them to each selected constraint of the same kind, with its bones, its target and its order
// kept. The answer is one of R2D_SKELETON_PASTE_*: NONE with nothing copied, or whether the text changed
int r2d_skeleton_constraint_copied(const R2dSkeletonEditorCfg *args);
#define R2D_SKELETON_PASTE_NONE 0u
#define R2D_SKELETON_PASTE_TAKEN 1u
#define R2D_SKELETON_PASTE_WRITTEN 2u
unsigned int r2d_skeleton_constraint_pasted(const R2dSkeletonEditorCfg *args);
// The row under Constraints of the annotation `to` of the row `at`, the count of the rows for none
// (skeleton_editor.c)
unsigned int r2d_skeleton_constraint_noted(const R2dSkeletonEditorCfg *args);

typedef struct
{
    int (*pressed)(const R2dSkeletonEditorCfg *args);
    unsigned long long (*named)(const R2dSkeletonEditorCfg *args);
    int (*keyed)(const R2dSkeletonEditorCfg *args);
    int (*globaled)(const R2dSkeletonEditorCfg *args);
    int (*ordered)(const R2dSkeletonEditorCfg *args);
    int (*settled)(const R2dSkeletonEditorCfg *args);
    int (*copied)(const R2dSkeletonEditorCfg *args);
    unsigned int (*pasted)(const R2dSkeletonEditorCfg *args);
    unsigned int (*noted)(const R2dSkeletonEditorCfg *args);
} R2dSkeletonConstraintNs;
EMBED_TABLE_LAYOUT(R2dSkeletonConstraintNs, pressed, named, keyed, globaled, ordered, settled, copied, pasted, noted);
EMBED_TABLE_STORAGE R2dSkeletonConstraintNs r2d_skeleton_constraint EMBED_UNUSED = {
    .pressed = r2d_skeleton_constraint_pressed,
    .named = r2d_skeleton_constraint_named,
    .keyed = r2d_skeleton_constraint_keyed,
    .globaled = r2d_skeleton_constraint_globaled,
    .ordered = r2d_skeleton_constraint_ordered,
    .settled = r2d_skeleton_constraint_settled,
    .copied = r2d_skeleton_constraint_copied,
    .pasted = r2d_skeleton_constraint_pasted,
    .noted = r2d_skeleton_constraint_noted,

};

// What the next press on a bone or on a `slot` gives a constraint. It is the target of a new one, a target, its bones,
// or the second bone of an ik. The last one takes that second bone out, with no press
#define R2D_SKELETON_CHOOSE_NONE 0u
#define R2D_SKELETON_CHOOSE_NEW 1u
#define R2D_SKELETON_CHOOSE_TARGET 2u
#define R2D_SKELETON_CHOOSE_BONES 3u
#define R2D_SKELETON_CHOOSE_CHILD 4u
#define R2D_SKELETON_CHOOSE_CLEARED 5u
// New of a constraint of the kind `at`, REDDO2D_CONSTRAINT_*, for the selected bones of the view `key`. The next press
// is its target, and a second call ends the mode. A physics constraint goes into the text at once. The answer is the
// line of its statement, 0 while the text does not change (skeleton_editor.c). The next three are in that file
unsigned int r2d_skeleton_choose_begun(const R2dSkeletonEditorCfg *args);
// The pencil of the name in the row `at` of the properties turned on or off. With `on` 1 the name goes out of the
// constraint at once. The answer is as for a new constraint
unsigned int r2d_skeleton_choose_turned(const R2dSkeletonEditorCfg *args);
// A press in the mode, on the statement at the line `line` from 1, 0 for none. With `on` 1 the press is in the viewport
// at `x`, `y`, and one on no bone makes the target there. The answer is as for a new constraint
unsigned int r2d_skeleton_choose_put(const R2dSkeletonEditorCfg *args);
void r2d_skeleton_choose_ended(const R2dSkeletonEditorCfg *args);

typedef struct
{
    unsigned int (*begun)(const R2dSkeletonEditorCfg *args);
    unsigned int (*turned)(const R2dSkeletonEditorCfg *args);
    unsigned int (*put)(const R2dSkeletonEditorCfg *args);
    void (*ended)(const R2dSkeletonEditorCfg *args);
} R2dSkeletonChooseNs;
EMBED_TABLE_LAYOUT(R2dSkeletonChooseNs, begun, turned, put, ended);
EMBED_TABLE_STORAGE R2dSkeletonChooseNs r2d_skeleton_choose EMBED_UNUSED = {
    .begun = r2d_skeleton_choose_begun,
    .turned = r2d_skeleton_choose_turned,
    .put = r2d_skeleton_choose_put,
    .ended = r2d_skeleton_choose_ended,
};

// The `slot` of the row `at` under Draw Order put into the gap `to` of the list, 0 over its first row. Setup mode
// writes the new order. Animate mode holds it as a change, or keys it with Auto Key. 1 where the text changed
// (skeleton_editor.c). The next three are in that file too
int r2d_skeleton_draw_order_placed(const R2dSkeletonEditorCfg *args);
// 1 where the selection has a `slot`: the picked `slot`, or that of the picked attachment
int r2d_skeleton_draw_order_offered(const R2dSkeletonEditorCfg *args);
// that `slot` moved by `steps` places toward the front, or toward the back below 0, as far as the list goes
int r2d_skeleton_draw_order_stepped(const R2dSkeletonEditorCfg *args);
// the draw order on show keyed at the frame on show. 1 where the text changed
int r2d_skeleton_draw_order_keyed(const R2dSkeletonEditorCfg *args);

typedef struct
{
    int (*placed)(const R2dSkeletonEditorCfg *args);
    int (*offered)(const R2dSkeletonEditorCfg *args);
    int (*stepped)(const R2dSkeletonEditorCfg *args);
    int (*keyed)(const R2dSkeletonEditorCfg *args);
} R2dSkeletonDrawOrderNs;
EMBED_TABLE_LAYOUT(R2dSkeletonDrawOrderNs, placed, offered, stepped, keyed);
EMBED_TABLE_STORAGE R2dSkeletonDrawOrderNs r2d_skeleton_draw_order EMBED_UNUSED = {
    .placed = r2d_skeleton_draw_order_placed,
    .offered = r2d_skeleton_draw_order_offered,
    .stepped = r2d_skeleton_draw_order_stepped,
    .keyed = r2d_skeleton_draw_order_keyed,
};

// The pane `at` of R2D_SKELETON_BONE_PANE_* opened, or closed where it is open (skeleton_editor.c). The next
// calls are in that file too
void r2d_skeleton_bone_color_opened(const R2dSkeletonEditorCfg *args);
// The icon `name` given to each selected bone, empty for the shape of a bone. 1 where the text changed
int r2d_skeleton_bone_color_iconed(const R2dSkeletonEditorCfg *args);
// A press on the part `at` of the picker, whether a press holds a part, and the move to the place `x`, `y` of the part.
// The place goes from 0 to 1 on each side. The move answers 1 where the text changed
void r2d_skeleton_bone_color_pressed(const R2dSkeletonEditorCfg *args);
int r2d_skeleton_bone_color_held(const R2dSkeletonEditorCfg *args);
int r2d_skeleton_bone_color_dragged(const R2dSkeletonEditorCfg *args);
// the color 0xRRGGBB of the hue `place`, the saturation `x` and the value `y`, each from 0 to 1
unsigned int r2d_skeleton_bone_color_made(const R2dSkeletonEditorCfg *args);

typedef struct
{
    void (*opened)(const R2dSkeletonEditorCfg *args);
    int (*iconed)(const R2dSkeletonEditorCfg *args);
    void (*pressed)(const R2dSkeletonEditorCfg *args);
    int (*held)(const R2dSkeletonEditorCfg *args);
    int (*dragged)(const R2dSkeletonEditorCfg *args);
    unsigned int (*made)(const R2dSkeletonEditorCfg *args);
} R2dSkeletonBoneColorNs;
EMBED_TABLE_LAYOUT(R2dSkeletonBoneColorNs, opened, iconed, pressed, held, dragged, made);
EMBED_TABLE_STORAGE R2dSkeletonBoneColorNs r2d_skeleton_bone_color EMBED_UNUSED = {
    .opened = r2d_skeleton_bone_color_opened,
    .iconed = r2d_skeleton_bone_color_iconed,
    .pressed = r2d_skeleton_bone_color_pressed,
    .held = r2d_skeleton_bone_color_held,
    .dragged = r2d_skeleton_bone_color_dragged,
    .made = r2d_skeleton_bone_color_made,
};

// The pane of Split of Spine opened for the selected bones, or closed (skeleton_editor.c). The next calls
// are in that file too
void r2d_skeleton_split_opened(const R2dSkeletonEditorCfg *args);
void r2d_skeleton_split_closed(const R2dSkeletonEditorCfg *args);
// the option `at` of REDDO2D_SPLIT_* turned on or off
void r2d_skeleton_split_turned(const R2dSkeletonEditorCfg *args);
// The number of bones at the share `place` of the slider, which the press then holds. The next answers 1 while it does
void r2d_skeleton_split_slid(const R2dSkeletonEditorCfg *args);
int r2d_skeleton_split_held(const R2dSkeletonEditorCfg *args);
// The selected bones of the view `key` split as the pane has it, as one step of undo, and the pane closed. They stay
// the selection. The line of the bone on show from 1, or 0 where the text does not change
unsigned int r2d_skeleton_split_put(const R2dSkeletonEditorCfg *args);

typedef struct
{
    void (*opened)(const R2dSkeletonEditorCfg *args);
    void (*closed)(const R2dSkeletonEditorCfg *args);
    void (*turned)(const R2dSkeletonEditorCfg *args);
    void (*slid)(const R2dSkeletonEditorCfg *args);
    int (*held)(const R2dSkeletonEditorCfg *args);
    unsigned int (*put)(const R2dSkeletonEditorCfg *args);
} R2dSkeletonSplitNs;
EMBED_TABLE_LAYOUT(R2dSkeletonSplitNs, opened, closed, turned, slid, held, put);
EMBED_TABLE_STORAGE R2dSkeletonSplitNs r2d_skeleton_split EMBED_UNUSED = {
    .opened = r2d_skeleton_split_opened,
    .closed = r2d_skeleton_split_closed,
    .turned = r2d_skeleton_split_turned,
    .slid = r2d_skeleton_split_slid,
    .held = r2d_skeleton_split_held,
    .put = r2d_skeleton_split_put,
};

// Pixels of Spine turned on or off. While it is on, a tool puts a region at whole and half pixels alone
// (skeleton_editor.c)
void r2d_skeleton_pixels_turned(const R2dSkeletonEditorCfg *args);

typedef struct
{
    void (*turned)(const R2dSkeletonEditorCfg *args);
} R2dSkeletonPixelsNs;
EMBED_TABLE_LAYOUT(R2dSkeletonPixelsNs, turned);
EMBED_TABLE_STORAGE R2dSkeletonPixelsNs r2d_skeleton_pixels EMBED_UNUSED = {
    .turned = r2d_skeleton_pixels_turned,
};

// Copy of Spine for the selection of the view `key`. The selected vertices go first, else the bones and the
// attachments, each with its values and its place in the world. 1, or 0 where the selection has none of them
// (skeleton_editor.c). The next three are in that file too
int r2d_skeleton_transform_copied(const R2dSkeletonEditorCfg *args);
// The paste asked for. The pane of World and Local shows where the copy can go onto the selection. 1, or 0 where the
// last copy was of keys
int r2d_skeleton_transform_asked(const R2dSkeletonEditorCfg *args);
// The copy put onto the selection of the view `key` in the axes `axes`, World or Local, and the pane closed. 1 where
// the selection changed
int r2d_skeleton_transform_pasted(const R2dSkeletonEditorCfg *args);
// the pane of the paste closed with no paste
void r2d_skeleton_transform_closed(const R2dSkeletonEditorCfg *args);

typedef struct
{
    int (*copied)(const R2dSkeletonEditorCfg *args);
    int (*asked)(const R2dSkeletonEditorCfg *args);
    int (*pasted)(const R2dSkeletonEditorCfg *args);
    void (*closed)(const R2dSkeletonEditorCfg *args);
} R2dSkeletonTransformNs;
EMBED_TABLE_LAYOUT(R2dSkeletonTransformNs, copied, asked, pasted, closed);
EMBED_TABLE_STORAGE R2dSkeletonTransformNs r2d_skeleton_transform EMBED_UNUSED = {
    .copied = r2d_skeleton_transform_copied,
    .asked = r2d_skeleton_transform_asked,
    .pasted = r2d_skeleton_transform_pasted,
    .closed = r2d_skeleton_transform_closed,
};

// what Set Parent takes while it is on: an attachment, or the selected bones
#define R2D_SKELETON_PARENTING_ATTACHMENT 1u
#define R2D_SKELETON_PARENTING_BONE 2u
// Set Parent of Spine turned on or off for the picked attachment, or for the selected bones in setup mode. It turns on
// for an attachment only while a skin is active (skeleton_editor.c)
void r2d_skeleton_parent_turned(const R2dSkeletonEditorCfg *args);
// The picked attachment of the view `key` moved into the active skin, for the skin placeholder of the row `at` of the
// tree. The change goes into the text as one step of undo, and Set Parent ends. The line of the attachment from 1, or 0
// where the text does not change
unsigned int r2d_skeleton_parent_put(const R2dSkeletonEditorCfg *args);
// New Skin Placeholder of Spine for the picked attachment of the view `key`. The attachment moves into the active skin
// for a new placeholder of its `slot`, as one step of undo. The line of the attachment from 1, or 0 where the text does
// not change
unsigned int r2d_skeleton_parent_made(const R2dSkeletonEditorCfg *args);
// The selected bones of the view `key` moved under the bone of the row `at` of the tree, as one step of undo. Each
// keeps its place in the world and stays the selection, and Set Parent ends. The line of a moved bone from 1, or 0
// where no bone moves (skeleton_editor.c)
unsigned int r2d_skeleton_parent_bone_put(const R2dSkeletonEditorCfg *args);
// New Bone of Spine at the tip of the bone on show of the view `key`, as one step of undo. The new bone is the
// selection. Its line from 1, or 0 where the text does not change (skeleton_editor.c)
unsigned int r2d_skeleton_parent_grown(const R2dSkeletonEditorCfg *args);

typedef struct
{
    void (*turned)(const R2dSkeletonEditorCfg *args);
    unsigned int (*put)(const R2dSkeletonEditorCfg *args);
    unsigned int (*made)(const R2dSkeletonEditorCfg *args);
    unsigned int (*bone_put)(const R2dSkeletonEditorCfg *args);
    unsigned int (*grown)(const R2dSkeletonEditorCfg *args);
} R2dSkeletonParentNs;
EMBED_TABLE_LAYOUT(R2dSkeletonParentNs, turned, put, made, bone_put, grown);
EMBED_TABLE_STORAGE R2dSkeletonParentNs r2d_skeleton_parent EMBED_UNUSED = {
    .turned = r2d_skeleton_parent_turned,
    .put = r2d_skeleton_parent_put,
    .made = r2d_skeleton_parent_made,
    .bone_put = r2d_skeleton_parent_bone_put,
    .grown = r2d_skeleton_parent_grown,
};

// Mesh of Spine for the picked attachment of the view `key`, in setup mode. A region of an image becomes a mesh, and a
// mesh becomes a region, as one step of undo. The line of the attachment from 1, or 0 where the text does not change
// (skeleton_editor.c)
unsigned int r2d_skeleton_mesh_turned(const R2dSkeletonEditorCfg *args);
// Edit Mesh of Spine turned on or off for the picked mesh. It goes on with the Modify tool and no selected vertex
// (skeleton_editor.c)
void r2d_skeleton_mesh_edited(const R2dSkeletonEditorCfg *args);
// The word `at` of Edit Mesh pressed, from R2D_SKELETON_MESH_MODIFY on. A tool becomes the tool, and an option turns.
// New begins a new hull, and closes it where it is on. 1 where the text changed (skeleton_editor.c)
int r2d_skeleton_mesh_picked(const R2dSkeletonEditorCfg *args);
// the next tool of Edit Mesh, as the right press of Spine gives it. New ends
void r2d_skeleton_mesh_switched(const R2dSkeletonEditorCfg *args);
// A press in Edit Mesh at `x`, `y` in the units of the pose, with `at` presses in a row. `adds` is 1 for Ctrl, and
// `keep` has REDDO2D_EDIT_ANGLE for Shift. The answer is a R2D_SKELETON_PATH_* value
unsigned int r2d_skeleton_mesh_pressed(const R2dSkeletonEditorCfg *args);
// the selected vertices of Edit Mesh deleted. 1 where the text changed
int r2d_skeleton_mesh_deleted(const R2dSkeletonEditorCfg *args);
// Reset of the properties of a mesh: its vertices go where their UVs lie on the image, with no weights and no deform
// keys. 1 where the text changed
int r2d_skeleton_mesh_reset(const R2dSkeletonEditorCfg *args);
// Freeze of the properties of a mesh: its rotation goes to 0 and its scale to 1, and its vertices stay. 1 where the
// text changed (skeleton_editor.c)
int r2d_skeleton_mesh_frozen(const R2dSkeletonEditorCfg *args);
// Wireframe of the picked mesh turned. 1 where the text changed (skeleton_editor.c)
int r2d_skeleton_mesh_wired(const R2dSkeletonEditorCfg *args);
// `New Linked Mesh` of Spine for the picked mesh or linked mesh of the view `key`, as one step of undo. The linked mesh
// is the selection. The line of its statement from 1, or 0 where the text does not change
// (skeleton_editor.c)
unsigned int r2d_skeleton_mesh_linked(const R2dSkeletonEditorCfg *args);
// Inherit timelines of the picked linked mesh turned. 1 where the text changed (skeleton_editor.c)
int r2d_skeleton_mesh_inherited(const R2dSkeletonEditorCfg *args);
// A press on the part `at` of the settings of Trace: a setting, or R2D_SKELETON_TRACE_REFRESH. A press on a setting
// begins its drag at the share `place`, from 0 to 1. 1 where the text changed (skeleton_editor.c)
int r2d_skeleton_mesh_traced(const R2dSkeletonEditorCfg *args);
// The setting of the drag moved to the share `place`, and the hull made again. 1 where the text changed
// (skeleton_editor.c)
int r2d_skeleton_mesh_valued(const R2dSkeletonEditorCfg *args);

typedef struct
{
    unsigned int (*turned)(const R2dSkeletonEditorCfg *args);
    void (*edited)(const R2dSkeletonEditorCfg *args);
    int (*picked)(const R2dSkeletonEditorCfg *args);
    void (*switched)(const R2dSkeletonEditorCfg *args);
    unsigned int (*pressed)(const R2dSkeletonEditorCfg *args);
    int (*deleted)(const R2dSkeletonEditorCfg *args);
    int (*reset)(const R2dSkeletonEditorCfg *args);
    int (*frozen)(const R2dSkeletonEditorCfg *args);
    int (*wired)(const R2dSkeletonEditorCfg *args);
    int (*traced)(const R2dSkeletonEditorCfg *args);
    int (*valued)(const R2dSkeletonEditorCfg *args);
    unsigned int (*linked)(const R2dSkeletonEditorCfg *args);
    int (*inherited)(const R2dSkeletonEditorCfg *args);
} R2dSkeletonMeshNs;
EMBED_TABLE_LAYOUT(R2dSkeletonMeshNs, turned, edited, picked, switched, pressed, deleted, reset, frozen, wired, traced,
                   valued, linked, inherited);
EMBED_TABLE_STORAGE R2dSkeletonMeshNs r2d_skeleton_mesh EMBED_UNUSED = {
    .turned = r2d_skeleton_mesh_turned,
    .edited = r2d_skeleton_mesh_edited,
    .picked = r2d_skeleton_mesh_picked,
    .switched = r2d_skeleton_mesh_switched,
    .pressed = r2d_skeleton_mesh_pressed,
    .deleted = r2d_skeleton_mesh_deleted,
    .reset = r2d_skeleton_mesh_reset,
    .frozen = r2d_skeleton_mesh_frozen,
    .wired = r2d_skeleton_mesh_wired,
    .traced = r2d_skeleton_mesh_traced,
    .valued = r2d_skeleton_mesh_valued,
    .linked = r2d_skeleton_mesh_linked,
    .inherited = r2d_skeleton_mesh_inherited,
};

// The bone of the statement at the line `line`, from 1, selected (skeleton_editor.c). An attachment that its
// `slot` shows goes the same way. Where `adds` is 1, as Ctrl gives, it goes into the selection or out of it.
// Else one outside the selection becomes the whole selection, and a selected one keeps the selection.
//
// The answer is the line from 1 that the cursor of the text takes, and that is the line of the statement. Where the
// thing went out, it is the line of the first one in the selection, or 0 where the selection is empty
unsigned long long r2d_skeleton_bones_picked(const R2dSkeletonEditorCfg *args);
// the selection of the bones ended
void r2d_skeleton_bones_cleared(const R2dSkeletonEditorCfg *args);
// A box begun at `x`, `y` in the units of the pose. At the release it takes each bone whose origin is in it, and each
// attachment whose outline meets it. Where `adds` is 1, they join the selection. Else they become the whole selection.
// A box that did not go as far as `grip` takes nothing
void r2d_skeleton_bones_boxed(const R2dSkeletonEditorCfg *args);
// the far corner of the box of the bones moved to `x`, `y`. 1, or 0 with no box
int r2d_skeleton_bones_swept(const R2dSkeletonEditorCfg *args);

typedef struct
{
    unsigned long long (*picked)(const R2dSkeletonEditorCfg *args);
    void (*cleared)(const R2dSkeletonEditorCfg *args);
    void (*boxed)(const R2dSkeletonEditorCfg *args);
    int (*swept)(const R2dSkeletonEditorCfg *args);
} R2dSkeletonBonesNs;
EMBED_TABLE_LAYOUT(R2dSkeletonBonesNs, picked, cleared, boxed, swept);
EMBED_TABLE_STORAGE R2dSkeletonBonesNs r2d_skeleton_bones EMBED_UNUSED = {
    .picked = r2d_skeleton_bones_picked,
    .cleared = r2d_skeleton_bones_cleared,
    .boxed = r2d_skeleton_bones_boxed,
    .swept = r2d_skeleton_bones_swept,
};

// the groups of the selection, one for each digit, and the two steps through its history
#define R2D_SKELETON_SELECT_GROUPS 10u
#define R2D_SKELETON_SELECT_BACK 10u
#define R2D_SKELETON_SELECT_FORWARD 11u

// The row of the tree of the group `at` from 0, or of the selection a step back or forward for the two numbers above.
// The view then selects that row, and `put` gives it its bones and its vertices. REDDO2D_NONE where there is none
// (skeleton_editor.c). The next two are in that file too
unsigned int r2d_skeleton_select_found(const R2dSkeletonEditorCfg *args);
// the selected bones and vertices of the selection that `found` gave last
void r2d_skeleton_select_put(const R2dSkeletonEditorCfg *args);
// the selection on now kept as the group `at` from 0
void r2d_skeleton_select_stored(const R2dSkeletonEditorCfg *args);

// the calls of the history and the groups of the selection
typedef struct
{
    unsigned int (*found)(const R2dSkeletonEditorCfg *args);
    void (*put)(const R2dSkeletonEditorCfg *args);
    void (*stored)(const R2dSkeletonEditorCfg *args);
} R2dSkeletonSelectNs;
EMBED_TABLE_LAYOUT(R2dSkeletonSelectNs, found, put, stored);
EMBED_TABLE_STORAGE R2dSkeletonSelectNs r2d_skeleton_select EMBED_UNUSED = {
    .found = r2d_skeleton_select_found,
    .put = r2d_skeleton_select_put,
    .stored = r2d_skeleton_select_stored,
};

// the keys of a path that Closed and Constant Speed of Spine turn
#define R2D_SKELETON_SHAPE_CLOSED 0u
#define R2D_SKELETON_SHAPE_CONSTANT 1u
#define R2D_SKELETON_SHAPE_KEYS 2u

// A press at `x`, `y` in the units of the pose on a vertex of an outline, inside `grip` of it. Where `at` is 0, only
// the vertices of the selection count, and else those of each outline. The press selects the attachment and the
// vertex, and with `adds` the vertex goes into the selection or out of it. A press without `adds`
// begins a drag of the selected vertices. The answer is the line of the statement of the attachment from 1, or 0 for
// no vertex (skeleton_editor.c)
unsigned long long r2d_skeleton_vertices_pressed(const R2dSkeletonEditorCfg *args);
// A double press with Ctrl at `x`, `y` on a vertex of the selection in animate mode, inside `grip` of it. Each deformed
// vertex becomes the selection where that vertex has a mark, else each vertex with none, as in Spine. 1, or 0 for no
// vertex there (skeleton_editor.c)
int r2d_skeleton_vertices_alike(const R2dSkeletonEditorCfg *args);
// A drag of the tool of the toolbar on the selected attachment begun, from the press at `x`, `y` in empty space.
// Rotate, Translate and Scale change the selected vertices, or each vertex where the selection has none. A release with
// no move deselects the vertices. 1, or 0 with no attachment as the selection or a tool that takes none
// (skeleton_editor.c)
int r2d_skeleton_vertices_tooled(const R2dSkeletonEditorCfg *args);
// A press at `x`, `y` inside the image of a region or of a mesh that is not the selection. The one in front becomes the
// selection, and a drag of the tool of the toolbar begins on it. The answer is the line of its statement from 1. It is
// 0 for no such image, in the edit of a path or a mesh, or with Shear or the Pose tool. With `adds` at 1, or for an
// image among several selected things, the answer is the line alone (skeleton_editor.c)
unsigned long long r2d_skeleton_vertices_imaged(const R2dSkeletonEditorCfg *args);
// The row of the tree at the line `line` from 1 pressed. A path, a `boundingbox`, a clip, a mesh or a region that its
// `slot` shows becomes the selection, and a row of another kind ends the selection
void r2d_skeleton_vertices_shaped(const R2dSkeletonEditorCfg *args);
// The key `at` of R2D_SKELETON_SHAPE_* of the selected path turned in its statement. 1 where the text changed
int r2d_skeleton_vertices_keyed(const R2dSkeletonEditorCfg *args);
// The selected vertices of the selected mesh deselected, and the mesh stays the selection. 1, or 0 where the selection
// is no mesh or has no vertex (skeleton_editor.c)
int r2d_skeleton_vertices_emptied(const R2dSkeletonEditorCfg *args);

// A press on the paperclip icon of the row `at` of the tree, in the view `key`. The `slot` then shows the attachment,
// or none where it showed that attachment. In animate mode the change waits for a key, or Auto Key keys it. 1 where the
// text changed (skeleton_editor.c)
int r2d_skeleton_visible_turned(const R2dSkeletonEditorCfg *args);
// A press on the key button of the `slot` of the row `at`. The attachment that the `slot` shows takes a key at the
// frame on show. 1 where the text changed (skeleton_editor.c)
int r2d_skeleton_visible_keyed(const R2dSkeletonEditorCfg *args);

typedef struct
{
    int (*turned)(const R2dSkeletonEditorCfg *args);
    int (*keyed)(const R2dSkeletonEditorCfg *args);
} R2dSkeletonVisibleNs;
EMBED_TABLE_LAYOUT(R2dSkeletonVisibleNs, turned, keyed);
EMBED_TABLE_STORAGE R2dSkeletonVisibleNs r2d_skeleton_visible EMBED_UNUSED = {
    .turned = r2d_skeleton_visible_turned,
    .keyed = r2d_skeleton_visible_keyed,
};

typedef struct
{
    unsigned long long (*pressed)(const R2dSkeletonEditorCfg *args);
    void (*shaped)(const R2dSkeletonEditorCfg *args);
    int (*keyed)(const R2dSkeletonEditorCfg *args);
    int (*tooled)(const R2dSkeletonEditorCfg *args);
    int (*emptied)(const R2dSkeletonEditorCfg *args);
    unsigned long long (*imaged)(const R2dSkeletonEditorCfg *args);
    int (*alike)(const R2dSkeletonEditorCfg *args);
} R2dSkeletonVerticesNs;
EMBED_TABLE_LAYOUT(R2dSkeletonVerticesNs, pressed, shaped, keyed, tooled, emptied, imaged, alike);
EMBED_TABLE_STORAGE R2dSkeletonVerticesNs r2d_skeleton_vertices EMBED_UNUSED = {
    .pressed = r2d_skeleton_vertices_pressed,
    .shaped = r2d_skeleton_vertices_shaped,
    .keyed = r2d_skeleton_vertices_keyed,
    .tooled = r2d_skeleton_vertices_tooled,
    .emptied = r2d_skeleton_vertices_emptied,
    .imaged = r2d_skeleton_vertices_imaged,
    .alike = r2d_skeleton_vertices_alike,
};

// A press at `x`, `y` on the crosshair of the origin of Rotate and Scale, inside `grip` of it. A drag then moves the
// origin. 1, or 0 where the press is not on it (skeleton_editor.c)
int r2d_skeleton_origin_pressed(const R2dSkeletonEditorCfg *args);
// The pointer moved to `x`, `y` with no press, and `at` is 1 where it is on the viewport (skeleton_editor.c)
void r2d_skeleton_origin_pointed(const R2dSkeletonEditorCfg *args);

typedef struct
{
    int (*pressed)(const R2dSkeletonEditorCfg *args);
    void (*pointed)(const R2dSkeletonEditorCfg *args);
} R2dSkeletonOriginNs;
EMBED_TABLE_LAYOUT(R2dSkeletonOriginNs, pressed, pointed);
EMBED_TABLE_STORAGE R2dSkeletonOriginNs r2d_skeleton_origin EMBED_UNUSED = {
    .pressed = r2d_skeleton_origin_pressed,
    .pointed = r2d_skeleton_origin_pointed,
};

// The numbers of the handles of Translate, Scale and Shear: the origin, the way of X and the way of Y, each x and y
#define R2D_SKELETON_HANDLE_NUMBERS 6u

// A press on the handle `at`, 1 for X and 2 for Y. The tool that begins next follows the line of the handle until the
// release. 1, or 0 where no handles show (skeleton_editor.c)
int r2d_skeleton_handle_pressed(const R2dSkeletonEditorCfg *args);
// the pointer moved onto the handle `at` with no press, or off the handles for 0 (skeleton_editor.c)
void r2d_skeleton_handle_pointed(const R2dSkeletonEditorCfg *args);

typedef struct
{
    int (*pressed)(const R2dSkeletonEditorCfg *args);
    void (*pointed)(const R2dSkeletonEditorCfg *args);
} R2dSkeletonHandleNs;
EMBED_TABLE_LAYOUT(R2dSkeletonHandleNs, pressed, pointed);
EMBED_TABLE_STORAGE R2dSkeletonHandleNs r2d_skeleton_handle EMBED_UNUSED = {
    .pressed = r2d_skeleton_handle_pressed,
    .pointed = r2d_skeleton_handle_pointed,
};

// The keys of a press of the Create tool. Alt of Spine puts the selected bone in a new place, and Shift keeps the
// parent as the selection
#define R2D_SKELETON_CREATE_AGAIN 1u
#define R2D_SKELETON_CREATE_KEEPS 2u

// A press of the Create tool at `x`, `y` in the view `key`, with the keys `keep`. It makes a bone under the selected
// bone, and the moves of the drag point the bone and give its length. The slots of the selected attachments go to the
// new bone, which takes the name of the first.
//
// The answer is the line from 1 of the selection.
// It is 0 in animate mode, or where the selection is no bone (skeleton_editor.c). The next two are in that file
// too
unsigned long long r2d_skeleton_bone_created(const R2dSkeletonEditorCfg *args);
// A press at `x`, `y` on the tip of a selected bone, inside `grip` of it, in setup mode with Rotate, Translate or
// Scale. The drag then changes the length of each selected bone. 1, or 0 where the press is on none
int r2d_skeleton_bone_tipped(const R2dSkeletonEditorCfg *args);
// the pointer moved to `x`, `y` with no press, and `at` is 1 where it is on the viewport
void r2d_skeleton_bone_pointed(const R2dSkeletonEditorCfg *args);

typedef struct
{
    unsigned long long (*created)(const R2dSkeletonEditorCfg *args);
    int (*tipped)(const R2dSkeletonEditorCfg *args);
    void (*pointed)(const R2dSkeletonEditorCfg *args);
} R2dSkeletonBoneNs;
EMBED_TABLE_LAYOUT(R2dSkeletonBoneNs, created, tipped, pointed);
EMBED_TABLE_STORAGE R2dSkeletonBoneNs r2d_skeleton_bone EMBED_UNUSED = {
    .created = r2d_skeleton_bone_created,
    .tipped = r2d_skeleton_bone_tipped,
    .pointed = r2d_skeleton_bone_pointed,
};

// A press at `x`, `y` on a position handle of the selected path, inside `grip` of it. The drag then moves the position
// of its constraint along the path. 1, or 0 where the press is on none (skeleton_editor.c)
int r2d_skeleton_position_pressed(const R2dSkeletonEditorCfg *args);

typedef struct
{
    int (*pressed)(const R2dSkeletonEditorCfg *args);
} R2dSkeletonPositionNs;
EMBED_TABLE_LAYOUT(R2dSkeletonPositionNs, pressed);
EMBED_TABLE_STORAGE R2dSkeletonPositionNs r2d_skeleton_position EMBED_UNUSED = {
    .pressed = r2d_skeleton_position_pressed,
};

// The tools of Edit Path of Spine. New makes the path again from new knots. Create puts a knot on a curve, and Delete
// deletes a knot
#define R2D_SKELETON_PATH_NEW 0u
#define R2D_SKELETON_PATH_CREATE 1u
#define R2D_SKELETON_PATH_DELETE 2u
#define R2D_SKELETON_PATH_TOOLS 3u

// The answers of a press in Edit Path. The press takes no vertex and no curve, it selects a vertex, or it changes the
// text. A press that the tool refuses does nothing
#define R2D_SKELETON_PATH_PASSED 0u
#define R2D_SKELETON_PATH_PICKED 1u
#define R2D_SKELETON_PATH_EDITED 2u
#define R2D_SKELETON_PATH_REFUSED 3u

// Edit Path of Spine turned on or off. It goes on only in setup mode, with a path as the selection, and with the
// Create tool (skeleton_editor.c)
void r2d_skeleton_paths_turned(const R2dSkeletonEditorCfg *args);
// The tool `at` of R2D_SKELETON_PATH_* picked in the view `key`. New deletes each vertex of the path, and its first
// knot stays in the editor until the second
void r2d_skeleton_paths_picked(const R2dSkeletonEditorCfg *args);
// The tool of Edit Path changed from Create to Delete, or from Delete to Create, as the right press of Spine does. New
// goes to Create
void r2d_skeleton_paths_switched(const R2dSkeletonEditorCfg *args);
// A press in Edit Path at `x`, `y` in the units of the pose, with `at` presses in a row. The answer is a
// R2D_SKELETON_PATH_* value.
//
// A press on a vertex selects it, and with Ctrl in `adds` it goes into the selection or out of it. The Delete tool, or
// a double press, deletes the knot of the vertex. The Create tool puts a knot on a curve inside `grip` of the press,
// and begins its drag. The New tool puts a knot after the last, and a drag pulls its handles. A press of New on the
// first knot closes the path
unsigned int r2d_skeleton_paths_pressed(const R2dSkeletonEditorCfg *args);
// `New Bounding Box`, `New Clipping`, `New Path` or `New Point` of Spine for the picked bone or `slot` of the view
// `key`, as one step of undo. `at` is the type of the attachment, a REDDO2D_ATTACHMENT_* value. A new outline is the
// selection, and its edit turns on with the New tool. The line of its statement from 1, or 0 where the text does not
// change (skeleton_editor.c)
unsigned int r2d_skeleton_paths_made(const R2dSkeletonEditorCfg *args);

typedef struct
{
    void (*turned)(const R2dSkeletonEditorCfg *args);
    void (*picked)(const R2dSkeletonEditorCfg *args);
    void (*switched)(const R2dSkeletonEditorCfg *args);
    unsigned int (*pressed)(const R2dSkeletonEditorCfg *args);
    unsigned int (*made)(const R2dSkeletonEditorCfg *args);
} R2dSkeletonPathsNs;
EMBED_TABLE_LAYOUT(R2dSkeletonPathsNs, turned, picked, switched, pressed, made);
EMBED_TABLE_STORAGE R2dSkeletonPathsNs r2d_skeleton_paths EMBED_UNUSED = {
    .turned = r2d_skeleton_paths_turned,
    .picked = r2d_skeleton_paths_picked,
    .switched = r2d_skeleton_paths_switched,
    .pressed = r2d_skeleton_paths_pressed,
    .made = r2d_skeleton_paths_made,
};

// The floating pane `at` of R2D_SKELETON_PANE_* opened over the other panes, or closed. A close of the Preview ends its
// pose bake, and the tracks keep their animations (skeleton_editor.c)
void r2d_skeleton_panes_turned(const R2dSkeletonEditorCfg *args);
// the pane `at` put over the other panes (skeleton_editor.c)
void r2d_skeleton_panes_raised(const R2dSkeletonEditorCfg *args);
// A drag of the title of the pane `at` begun, with the press at `x`, `y` in the pane. A closed pane begins no drag
void r2d_skeleton_panes_held(const R2dSkeletonEditorCfg *args);
// The pane of the drag placed at `x`, `y` from the top left of the view. 1, or 0 with no drag (skeleton_editor.c)
int r2d_skeleton_panes_placed(const R2dSkeletonEditorCfg *args);

typedef struct
{
    void (*turned)(const R2dSkeletonEditorCfg *args);
    void (*raised)(const R2dSkeletonEditorCfg *args);
    void (*held)(const R2dSkeletonEditorCfg *args);
    int (*placed)(const R2dSkeletonEditorCfg *args);
} R2dSkeletonPanesNs;
EMBED_TABLE_LAYOUT(R2dSkeletonPanesNs, turned, raised, held, placed);
EMBED_TABLE_STORAGE R2dSkeletonPanesNs r2d_skeleton_panes EMBED_UNUSED = {
    .turned = r2d_skeleton_panes_turned,
    .raised = r2d_skeleton_panes_raised,
    .held = r2d_skeleton_panes_held,
    .placed = r2d_skeleton_panes_placed,
};

// the check `at` of Mesh Tools turned, and its slider `at` put at the share `place` of its way (skeleton_editor.c)
void r2d_skeleton_soft_checked(const R2dSkeletonEditorCfg *args);
void r2d_skeleton_soft_slid(const R2dSkeletonEditorCfg *args);

typedef struct
{
    void (*checked)(const R2dSkeletonEditorCfg *args);
    void (*slid)(const R2dSkeletonEditorCfg *args);
} R2dSkeletonSoftNs;
EMBED_TABLE_LAYOUT(R2dSkeletonSoftNs, checked, slid);
EMBED_TABLE_STORAGE R2dSkeletonSoftNs r2d_skeleton_soft EMBED_UNUSED = {
    .checked = r2d_skeleton_soft_checked,
    .slid = r2d_skeleton_soft_slid,
};

// The list `at` of R2D_SKELETON_LIST_* moved by `rows` rows, from its first entry to its last (skeleton_editor.c)
void r2d_skeleton_lists_scrolled(const R2dSkeletonEditorCfg *args);
// The skin of the row `at` of the tree made the active skin, or no skin active where it is the active one. The skin
// `default` makes no skin active. 1, or 0 where the row is no skin (skeleton_editor.c)
int r2d_skeleton_lists_skinned(const R2dSkeletonEditorCfg *args);
// The pin of the skin of the row `at` of the tree put on over the other pins, or taken off. 1, or 0 where the row is no
// skin or is the skin `default` (skeleton_editor.c)
int r2d_skeleton_lists_pinned(const R2dSkeletonEditorCfg *args);
// a drag of the pin `at` begun, the top pin 0 (skeleton_editor.c)
void r2d_skeleton_lists_held(const R2dSkeletonEditorCfg *args);
// the pin of the drag moved to the place `at` among the pins. 1 where a drag holds one (skeleton_editor.c)
int r2d_skeleton_lists_moved(const R2dSkeletonEditorCfg *args);

// the lists of the Animations view and of the Skins view
typedef struct
{
    void (*scrolled)(const R2dSkeletonEditorCfg *args);
    int (*skinned)(const R2dSkeletonEditorCfg *args);
    int (*pinned)(const R2dSkeletonEditorCfg *args);
    void (*held)(const R2dSkeletonEditorCfg *args);
    int (*moved)(const R2dSkeletonEditorCfg *args);
} R2dSkeletonListsNs;
EMBED_TABLE_LAYOUT(R2dSkeletonListsNs, scrolled, skinned, pinned, held, moved);
EMBED_TABLE_STORAGE R2dSkeletonListsNs r2d_skeleton_lists EMBED_UNUSED = {
    .scrolled = r2d_skeleton_lists_scrolled,
    .skinned = r2d_skeleton_lists_skinned,
    .pinned = r2d_skeleton_lists_pinned,
    .held = r2d_skeleton_lists_held,
    .moved = r2d_skeleton_lists_moved,
};

// The color 0xRRGGBB of the place `x`, `y` of the area of Slot Color, from 0 to 1 and from the top left. The channel
// `at` has the number `place`, from 0 to 1. For the brightness the area is a wheel, with the hue round it and the
// saturation from its middle (skeleton_editor.c)
unsigned int r2d_skeleton_tint_made(const R2dSkeletonEditorCfg *args);
// the channel `at` on the bar of Slot Color, and its numbers shown or hidden (skeleton_editor.c)
void r2d_skeleton_tint_channeled(const R2dSkeletonEditorCfg *args);
void r2d_skeleton_tint_sized(const R2dSkeletonEditorCfg *args);
// A press on the part `at` of Slot Color, one of R2D_SKELETON_TINT_HELD_*. The next call takes its drag to the place
// `x`, `y` of the part, from 0 to 1. The color goes to each selected `slot`, as one step of undo. 1 where the text
// changed (skeleton_editor.c)
void r2d_skeleton_tint_pressed(const R2dSkeletonEditorCfg *args);
int r2d_skeleton_tint_dragged(const R2dSkeletonEditorCfg *args);
// what the press holds, one of R2D_SKELETON_TINT_HELD_*, or REDDO2D_NONE (skeleton_editor.c)
unsigned int r2d_skeleton_tint_held(const R2dSkeletonEditorCfg *args);

typedef struct
{
    unsigned int (*made)(const R2dSkeletonEditorCfg *args);
    void (*channeled)(const R2dSkeletonEditorCfg *args);
    void (*sized)(const R2dSkeletonEditorCfg *args);
    void (*pressed)(const R2dSkeletonEditorCfg *args);
    int (*dragged)(const R2dSkeletonEditorCfg *args);
    unsigned int (*held)(const R2dSkeletonEditorCfg *args);
} R2dSkeletonTintNs;
EMBED_TABLE_LAYOUT(R2dSkeletonTintNs, made, channeled, sized, pressed, dragged, held);
EMBED_TABLE_STORAGE R2dSkeletonTintNs r2d_skeleton_tint EMBED_UNUSED = {
    .made = r2d_skeleton_tint_made,
    .channeled = r2d_skeleton_tint_channeled,
    .sized = r2d_skeleton_tint_sized,
    .pressed = r2d_skeleton_tint_pressed,
    .dragged = r2d_skeleton_tint_dragged,
    .held = r2d_skeleton_tint_held,
};

// The slider `at` of Playback put at the number `to` for a drag. Speed takes it at once, and the text takes Timeline
// FPS at the end of the drag (skeleton_editor.c)
void r2d_skeleton_playback_slid(const R2dSkeletonEditorCfg *args);
// The end of the drag of a slider of Playback. The text of the view `key` takes the new Timeline FPS as one step of
// undo, and each key stays on its frame. 1 where the text changed (skeleton_editor.c)
int r2d_skeleton_playback_released(const R2dSkeletonEditorCfg *args);
// the check `at` of Playback turned (skeleton_editor.c)
void r2d_skeleton_playback_checked(const R2dSkeletonEditorCfg *args);

typedef struct
{
    void (*slid)(const R2dSkeletonEditorCfg *args);
    int (*released)(const R2dSkeletonEditorCfg *args);
    void (*checked)(const R2dSkeletonEditorCfg *args);
} R2dSkeletonPlaybackNs;
EMBED_TABLE_LAYOUT(R2dSkeletonPlaybackNs, slid, released, checked);
EMBED_TABLE_STORAGE R2dSkeletonPlaybackNs r2d_skeleton_playback EMBED_UNUSED = {
    .slid = r2d_skeleton_playback_slid,
    .released = r2d_skeleton_playback_released,
    .checked = r2d_skeleton_playback_checked,
};

// The check `at` of the section `to` of `Ghosting` turned, and the section `to` folded or unfolded (skeleton_editor.c).
// The next calls are in that file too
void r2d_skeleton_ghosts_checked(const R2dSkeletonEditorCfg *args);
void r2d_skeleton_ghosts_folded(const R2dSkeletonEditorCfg *args);
// the select `at` put at the way `to`
void r2d_skeleton_ghosts_looked(const R2dSkeletonEditorCfg *args);
// the slider `at` put at the share `place`, from 0 to 1
void r2d_skeleton_ghosts_slid(const R2dSkeletonEditorCfg *args);
// the option `at` turned
void r2d_skeleton_ghosts_optioned(const R2dSkeletonEditorCfg *args);
// The button `at` of the bones pressed. The first gives ghosts to the selected bones alone, or to each bone. The next
// one locks those bones, and the last takes the bones that are the selection now
void r2d_skeleton_ghosts_buttoned(const R2dSkeletonEditorCfg *args);

typedef struct
{
    void (*checked)(const R2dSkeletonEditorCfg *args);
    void (*folded)(const R2dSkeletonEditorCfg *args);
    void (*looked)(const R2dSkeletonEditorCfg *args);
    void (*slid)(const R2dSkeletonEditorCfg *args);
    void (*optioned)(const R2dSkeletonEditorCfg *args);
    void (*buttoned)(const R2dSkeletonEditorCfg *args);
} R2dSkeletonGhostsNs;
EMBED_TABLE_LAYOUT(R2dSkeletonGhostsNs, checked, folded, looked, slid, optioned, buttoned);
EMBED_TABLE_STORAGE R2dSkeletonGhostsNs r2d_skeleton_ghosts EMBED_UNUSED = {
    .checked = r2d_skeleton_ghosts_checked,
    .folded = r2d_skeleton_ghosts_folded,
    .looked = r2d_skeleton_ghosts_looked,
    .slid = r2d_skeleton_ghosts_slid,
    .optioned = r2d_skeleton_ghosts_optioned,
    .buttoned = r2d_skeleton_ghosts_buttoned,
};

// the track `at` made the active track of the Preview
void r2d_skeleton_preview_tracked(const R2dSkeletonEditorCfg *args);
// The animation `at` set on the active track, or the track emptied where it plays that animation. 1, or 0 where the
// Preview does not read or the animation is past the table
int r2d_skeleton_preview_animated(const R2dSkeletonEditorCfg *args);
// the track `at` emptied over its Mix. 1, or 0 for a track past the table
int r2d_skeleton_preview_cleared(const R2dSkeletonEditorCfg *args);
// The slider `at` of the active track put at `place`, inside its range, and kept for a drag. 1, or 0 for a slider
// past the table
int r2d_skeleton_preview_valued(const R2dSkeletonEditorCfg *args);
// the switch `at` of the active track turned on or off
void r2d_skeleton_preview_switched(const R2dSkeletonEditorCfg *args);
// the list of animations of the Preview moved by `rows` rows, from its first animation to its last
void r2d_skeleton_preview_scrolled(const R2dSkeletonEditorCfg *args);

typedef struct
{
    void (*tracked)(const R2dSkeletonEditorCfg *args);
    int (*animated)(const R2dSkeletonEditorCfg *args);
    int (*cleared)(const R2dSkeletonEditorCfg *args);
    int (*valued)(const R2dSkeletonEditorCfg *args);
    void (*switched)(const R2dSkeletonEditorCfg *args);
    void (*scrolled)(const R2dSkeletonEditorCfg *args);
} R2dSkeletonPreviewNs;
EMBED_TABLE_LAYOUT(R2dSkeletonPreviewNs, tracked, animated, cleared, valued, switched, scrolled);
EMBED_TABLE_STORAGE R2dSkeletonPreviewNs r2d_skeleton_preview EMBED_UNUSED = {

    .tracked = r2d_skeleton_preview_tracked,
    .animated = r2d_skeleton_preview_animated,
    .cleared = r2d_skeleton_preview_cleared,
    .valued = r2d_skeleton_preview_valued,
    .switched = r2d_skeleton_preview_switched,
    .scrolled = r2d_skeleton_preview_scrolled,
};

// The row `at` of the tree closed or opened, the other of its two states. With `every`, each row under it
// takes the same state, as Alt does in Unity
void r2d_skeleton_fold_turned(const R2dSkeletonEditorCfg *args);
// Each closed row over the record of the line `line` opened. The answer is the place of the row of the record among the
// rows on show, or REDDO2D_NONE where the tree has no such row
unsigned int r2d_skeleton_fold_revealed(const R2dSkeletonEditorCfg *args);
// The selected rows closed with `on`, or opened, and each row under them with them, as Collapse and Expand of Spine.
// With `every` or with no selection, each row of the tree. Expand of the whole tree leaves the skins as they are
void r2d_skeleton_fold_put(const R2dSkeletonEditorCfg *args);
// The row on show after the lead row of the selection with `on`, or the row before it. With no selection, the first row
// of the tree. The answer is REDDO2D_NONE where there is none
unsigned int r2d_skeleton_fold_stepped(const R2dSkeletonEditorCfg *args);

// the arrows of the tree
typedef struct
{
    void (*turned)(const R2dSkeletonEditorCfg *args);
    unsigned int (*revealed)(const R2dSkeletonEditorCfg *args);
    void (*put)(const R2dSkeletonEditorCfg *args);
    unsigned int (*stepped)(const R2dSkeletonEditorCfg *args);
} R2dSkeletonFoldNs;
EMBED_TABLE_LAYOUT(R2dSkeletonFoldNs, turned, revealed, put, stepped);
EMBED_TABLE_STORAGE R2dSkeletonFoldNs r2d_skeleton_fold EMBED_UNUSED = {
    .turned = r2d_skeleton_fold_turned,
    .revealed = r2d_skeleton_fold_revealed,
    .put = r2d_skeleton_fold_put,
    .stepped = r2d_skeleton_fold_stepped,
};

// The menu of the filters of the tree opened with `on`, or closed (skeleton_editor.c)
void r2d_skeleton_tree_filter_opened(const R2dSkeletonEditorCfg *args);
// The types of the bits `at` shown alone. With `adds`, they go where each of them shows, and else they join. The
// filters go on
void r2d_skeleton_tree_filter_picked(const R2dSkeletonEditorCfg *args);
// A press on a button for the types of the bits `at`. They go where one of them shows, and else they join. With the
// filters off, the press starts from all types
void r2d_skeleton_tree_filter_pressed(const R2dSkeletonEditorCfg *args);
// the filters turned on or off
void r2d_skeleton_tree_filter_turned(const R2dSkeletonEditorCfg *args);
// Text search filters of Spine turned on or off. The filters go on with it
void r2d_skeleton_tree_filter_searched(const R2dSkeletonEditorCfg *args);
// Reset of Spine: each type shows, and Text search filters goes off
void r2d_skeleton_tree_filter_reset(const R2dSkeletonEditorCfg *args);

// the filters of the tree
typedef struct
{
    void (*opened)(const R2dSkeletonEditorCfg *args);
    void (*picked)(const R2dSkeletonEditorCfg *args);
    void (*pressed)(const R2dSkeletonEditorCfg *args);
    void (*turned)(const R2dSkeletonEditorCfg *args);
    void (*searched)(const R2dSkeletonEditorCfg *args);
    void (*reset)(const R2dSkeletonEditorCfg *args);
} R2dSkeletonTreeFilterNs;
EMBED_TABLE_LAYOUT(R2dSkeletonTreeFilterNs, opened, picked, pressed, turned, searched, reset);
EMBED_TABLE_STORAGE R2dSkeletonTreeFilterNs r2d_skeleton_tree_filter EMBED_UNUSED = {
    .opened = r2d_skeleton_tree_filter_opened,
    .picked = r2d_skeleton_tree_filter_picked,
    .pressed = r2d_skeleton_tree_filter_pressed,
    .turned = r2d_skeleton_tree_filter_turned,
    .searched = r2d_skeleton_tree_filter_searched,
    .reset = r2d_skeleton_tree_filter_reset,
};

// The row of the next match of the search after the lead row of the selection with `on`, or of the one before it. The
// search goes round at the ends of the tree. REDDO2D_NONE where no row that the filters show matches
// (skeleton_editor.c)
unsigned int r2d_skeleton_search_stepped(const R2dSkeletonEditorCfg *args);
// the text of the search emptied, and its field closed
void r2d_skeleton_search_cleared(const R2dSkeletonEditorCfg *args);

// the text search of the tree
typedef struct
{
    unsigned int (*stepped)(const R2dSkeletonEditorCfg *args);
    void (*cleared)(const R2dSkeletonEditorCfg *args);
} R2dSkeletonSearchNs;
EMBED_TABLE_LAYOUT(R2dSkeletonSearchNs, stepped, cleared);
EMBED_TABLE_STORAGE R2dSkeletonSearchNs r2d_skeleton_search EMBED_UNUSED = {
    .stepped = r2d_skeleton_search_stepped,
    .cleared = r2d_skeleton_search_cleared,
};

// The image preview of the tree, as in Spine. The pointer rests at `now_ms` on the row `at` of the tree, or on no row
// with an image where `at` is REDDO2D_NONE. `on` is 0 for a pointer off the tree (skeleton_editor.c).
//
// The image of a `slot`, a region or a mesh shows after a rest, and the viewport shows its attachment. While it shows,
// each other row of the tree shows its image at once. With Tooltips off, no rest shows an image
void r2d_skeleton_picture_pointed(const R2dSkeletonEditorCfg *args);
// F1 of Spine: the image of the row under the pointer with no rest, with Tooltips off too. 1 where a row has one
int r2d_skeleton_picture_asked(const R2dSkeletonEditorCfg *args);

// the image preview of the tree
typedef struct
{
    void (*pointed)(const R2dSkeletonEditorCfg *args);
    int (*asked)(const R2dSkeletonEditorCfg *args);
} R2dSkeletonPictureNs;
EMBED_TABLE_LAYOUT(R2dSkeletonPictureNs, pointed, asked);
EMBED_TABLE_STORAGE R2dSkeletonPictureNs r2d_skeleton_picture EMBED_UNUSED = {
    .pointed = r2d_skeleton_picture_pointed,
    .asked = r2d_skeleton_picture_asked,
};

// The pane of Find and replace opened with `on` at 1, with its field Find open, or closed (skeleton_editor.c)
void r2d_skeleton_replace_opened(const R2dSkeletonEditorCfg *args);
// the option `at` turned, R2D_SKELETON_REPLACE_CASE and those after it
void r2d_skeleton_replace_turned(const R2dSkeletonEditorCfg *args);
// the scope `at` picked, R2D_SKELETON_REPLACE_PROJECT and those after it
void r2d_skeleton_replace_scoped(const R2dSkeletonEditorCfg *args);
// Field of Spine: the paths with `on` at 1, or the names
void r2d_skeleton_replace_fielded(const R2dSkeletonEditorCfg *args);
// the type `at` picked alone, REDDO2D_FIND_*, or turned with `adds`
void r2d_skeleton_replace_typed(const R2dSkeletonEditorCfg *args);
// the check of the match `at` turned, or with `every` the check of each match put on with `on` and off with none
void r2d_skeleton_replace_checked(const R2dSkeletonEditorCfg *args);
// the matches on show moved by `rows`, no further than the last one
void r2d_skeleton_replace_scrolled(const R2dSkeletonEditorCfg *args);
// Select of Spine: the matches with a check as the selection of the tree. The answer is the line of the first one from
// 1, 0 for none
unsigned int r2d_skeleton_replace_selected(const R2dSkeletonEditorCfg *args);
// Replace of Spine in the text of the view `key`, as one step of undo. Each match with a check whose new name can go
// takes it, and an image keeps its `path`. 1 where the text changed
int r2d_skeleton_replace_put(const R2dSkeletonEditorCfg *args);

// Find and replace over the names and the paths of the tree
typedef struct
{
    void (*opened)(const R2dSkeletonEditorCfg *args);
    void (*turned)(const R2dSkeletonEditorCfg *args);
    void (*scoped)(const R2dSkeletonEditorCfg *args);
    void (*fielded)(const R2dSkeletonEditorCfg *args);
    void (*typed)(const R2dSkeletonEditorCfg *args);
    void (*checked)(const R2dSkeletonEditorCfg *args);
    void (*scrolled)(const R2dSkeletonEditorCfg *args);
    unsigned int (*selected)(const R2dSkeletonEditorCfg *args);
    int (*put)(const R2dSkeletonEditorCfg *args);
} R2dSkeletonReplaceNs;
EMBED_TABLE_LAYOUT(R2dSkeletonReplaceNs, opened, turned, scoped, fielded, typed, checked, scrolled, selected, put);
EMBED_TABLE_STORAGE R2dSkeletonReplaceNs r2d_skeleton_replace EMBED_UNUSED = {
    .opened = r2d_skeleton_replace_opened,
    .turned = r2d_skeleton_replace_turned,
    .scoped = r2d_skeleton_replace_scoped,
    .fielded = r2d_skeleton_replace_fielded,
    .typed = r2d_skeleton_replace_typed,
    .checked = r2d_skeleton_replace_checked,
    .scrolled = r2d_skeleton_replace_scrolled,
    .selected = r2d_skeleton_replace_selected,
    .put = r2d_skeleton_replace_put,
};

// The action `at` of R2D_SKELETON_WEIGHTS_* on the selection of the view `key`. Bind turns its mode, and Prune and Weld
// show their options. The answer of this call and of the others that answer an int is 1 where the text changed
int r2d_skeleton_weights_acted(const R2dSkeletonEditorCfg *args);
// The option `at` of the open options. For Weld it is one of REDDO2D_WELD_*, and a press on an attachment then gives
// the weights. For Prune, 0 prunes and 1 closes the options
int r2d_skeleton_weights_opted(const R2dSkeletonEditorCfg *args);
// The slider `at` put at the share `place`, from 0 to 1. Weight gives that weight to the selected bones on the selected
// vertices in the view `key`, and 1 where the text changed
int r2d_skeleton_weights_slid(const R2dSkeletonEditorCfg *args);
// The bone `at` of the list picked alone, or turned in the picks with `adds`, and its lock turned. With `flips`, the
// release of a press on a picked bone leaves that bone alone, or takes it out where it is alone
void r2d_skeleton_weights_picked(const R2dSkeletonEditorCfg *args);
void r2d_skeleton_weights_locked(const R2dSkeletonEditorCfg *args);
// the selected bones of the list moved to the place `handle` with the bone `at`
int r2d_skeleton_weights_ordered(const R2dSkeletonEditorCfg *args);
void r2d_skeleton_weights_scrolled(const R2dSkeletonEditorCfg *args);
// The press of Bind or Weld on the statement at the line `line` from 1, a bone or an attachment on show
int r2d_skeleton_weights_pressed(const R2dSkeletonEditorCfg *args);
// the mode `at` of the tool, one of R2D_SKELETON_WEIGHTS_DIRECT to _REPLACE, and the check at the bit `at` turned
void r2d_skeleton_weights_moded(const R2dSkeletonEditorCfg *args);
void r2d_skeleton_weights_checked(const R2dSkeletonEditorCfg *args);
// Alt down where `flips` is 1: 1 where the pane shows the opposite brush, or its own again
int r2d_skeleton_weights_flipped(const R2dSkeletonEditorCfg *args);
// each vertex with a weight on a selected bone of the list as the selection
void r2d_skeleton_weights_boned(const R2dSkeletonEditorCfg *args);
// A press of the tool at `x`, `y`, with `adds` for Ctrl and `flips` for the opposite brush. REDDO2D_EDIT_ANGLE in
// `keep` is Shift: the press takes an edge loop, and a move of Direct gives a smaller part of the weight. Then come a
// move of it to `x`, `y` in the view `key`, one of STAYS, WRITES and BOXES, and its release. The release answers 1
// where a stroke, a vertex or a bone of the list took the press
void r2d_skeleton_weights_begun(const R2dSkeletonEditorCfg *args);
unsigned int r2d_skeleton_weights_stroked(const R2dSkeletonEditorCfg *args);
int r2d_skeleton_weights_clicked(const R2dSkeletonEditorCfg *args);
// while the tool is on: the selected vertices out of the selection, 1 where there was one, and each vertex into it
int r2d_skeleton_weights_emptied(const R2dSkeletonEditorCfg *args);
void r2d_skeleton_weights_all(const R2dSkeletonEditorCfg *args);
// The weights of the selected vertices copied, or the selected bones of the list where the tool has no vertex. With
// `every`, a list with no selected bone gives each bone. 1 where there is a copy.
//
// Then the paste into the view `key`: the copied weights on as many selected vertices, or the copied bones bound to the
// attachment. 0 where there is no paste, 2 where the text changed, else 1
int r2d_skeleton_weights_copied(const R2dSkeletonEditorCfg *args);
int r2d_skeleton_weights_pasted(const R2dSkeletonEditorCfg *args);

// the Weights pane and the Weights tool
typedef struct
{
    int (*acted)(const R2dSkeletonEditorCfg *args);
    int (*opted)(const R2dSkeletonEditorCfg *args);
    int (*slid)(const R2dSkeletonEditorCfg *args);
    void (*picked)(const R2dSkeletonEditorCfg *args);
    void (*locked)(const R2dSkeletonEditorCfg *args);
    int (*ordered)(const R2dSkeletonEditorCfg *args);
    void (*scrolled)(const R2dSkeletonEditorCfg *args);
    int (*pressed)(const R2dSkeletonEditorCfg *args);
    void (*moded)(const R2dSkeletonEditorCfg *args);
    void (*checked)(const R2dSkeletonEditorCfg *args);
    void (*begun)(const R2dSkeletonEditorCfg *args);
    unsigned int (*stroked)(const R2dSkeletonEditorCfg *args);
    int (*clicked)(const R2dSkeletonEditorCfg *args);
    int (*emptied)(const R2dSkeletonEditorCfg *args);
    void (*all)(const R2dSkeletonEditorCfg *args);
    int (*copied)(const R2dSkeletonEditorCfg *args);
    int (*pasted)(const R2dSkeletonEditorCfg *args);
    int (*flipped)(const R2dSkeletonEditorCfg *args);
    void (*boned)(const R2dSkeletonEditorCfg *args);
} R2dSkeletonWeightsNs;
EMBED_TABLE_LAYOUT(R2dSkeletonWeightsNs, acted, opted, slid, picked, locked, ordered, scrolled, pressed, moded, checked,
                   begun, stroked, clicked, emptied, all, copied, pasted, flipped, boned);
EMBED_TABLE_STORAGE R2dSkeletonWeightsNs r2d_skeleton_weights EMBED_UNUSED = {

    .acted = r2d_skeleton_weights_acted,
    .opted = r2d_skeleton_weights_opted,
    .slid = r2d_skeleton_weights_slid,
    .picked = r2d_skeleton_weights_picked,
    .locked = r2d_skeleton_weights_locked,
    .ordered = r2d_skeleton_weights_ordered,
    .scrolled = r2d_skeleton_weights_scrolled,
    .pressed = r2d_skeleton_weights_pressed,
    .moded = r2d_skeleton_weights_moded,
    .checked = r2d_skeleton_weights_checked,
    .begun = r2d_skeleton_weights_begun,
    .stroked = r2d_skeleton_weights_stroked,
    .clicked = r2d_skeleton_weights_clicked,
    .emptied = r2d_skeleton_weights_emptied,
    .all = r2d_skeleton_weights_all,
    .copied = r2d_skeleton_weights_copied,
    .pasted = r2d_skeleton_weights_pasted,
    .flipped = r2d_skeleton_weights_flipped,
    .boned = r2d_skeleton_weights_boned,
};

// A press on the visibility dot of the row `at` of the tree, a bone or a `slot`. The dot takes the other of its two
// states, and with `every` each dot under it takes the same state (skeleton_editor.c)
void r2d_skeleton_hide_turned(const R2dSkeletonEditorCfg *args);
// each bone and each `slot` on show in the viewport again (skeleton_editor.c)
void r2d_skeleton_hide_none(const R2dSkeletonEditorCfg *args);

typedef struct
{
    void (*turned)(const R2dSkeletonEditorCfg *args);
    void (*none)(const R2dSkeletonEditorCfg *args);
} R2dSkeletonHideNs;
EMBED_TABLE_LAYOUT(R2dSkeletonHideNs, turned, none);
EMBED_TABLE_STORAGE R2dSkeletonHideNs r2d_skeleton_hide EMBED_UNUSED = {
    .turned = r2d_skeleton_hide_turned,
    .none = r2d_skeleton_hide_none,
};

// the clipboard of the keys
typedef struct
{
    int (*copied)(const R2dSkeletonEditorCfg *args);
    int (*cut)(const R2dSkeletonEditorCfg *args);
    int (*pasted)(const R2dSkeletonEditorCfg *args);
} R2dSkeletonClipNs;
EMBED_TABLE_LAYOUT(R2dSkeletonClipNs, copied, cut, pasted);
EMBED_TABLE_STORAGE R2dSkeletonClipNs r2d_skeleton_clip EMBED_UNUSED = {
    .copied = r2d_skeleton_clip_copied,
    .cut = r2d_skeleton_clip_cut,
    .pasted = r2d_skeleton_clip_pasted,
};

#endif
