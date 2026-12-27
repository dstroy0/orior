// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// skeleton_shown.h: what the skeleton editor shows, and the arguments of its calls
#ifndef R2D_SKELETON_SHOWN_H
#define R2D_SKELETON_SHOWN_H
#include "../../../includes/reddo/reddo2d/dopesheet.h"
#include "../../../includes/reddo/reddo2d/edit.h"
#include "../../../includes/reddo/reddo2d/edit_weights.h"
#include "../../../includes/reddo/reddo2d/metrics.h"
#include "../../../includes/reddo/reddo2d/state.h"
#include "../../../includes/reddo/reddo2d/tree.h"
#include "../../../includes/reddo/reddo2d/warning.h"
#include "../../../includes/window/image.h"
#include "../sheets/sheets.h"
#include "skeleton_audio.h"
#include "skeleton_bone_fact.h"
#include "skeleton_choose.h"
#include "skeleton_color.h"
#include "skeleton_constraint_rule.h"
#include "skeleton_curves.h"
#include "skeleton_event_field.h"
#include "skeleton_export.h"
#include "skeleton_exporter.h"
#include "skeleton_favor_keys.h"
#include "skeleton_filter.h"
#include "skeleton_ghost.h"
#include "skeleton_key_put.h"
#include "skeleton_list.h"
#include "skeleton_number.h"
#include "skeleton_properties.h"
#include "skeleton_replace.h"
#include "skeleton_sheet_key.h"
#include "skeleton_sheet_row.h"
#include "skeleton_take.h"
#include "skeleton_toast.h"
#include "skeleton_tree_edit.h"
#include "skeleton_tree_related.h"
#include "skeleton_tree_row.h"
#include "skeleton_value_field.h"
#include "skeleton_weight_act.h"
#include "skeleton_weight_list.h"
#include "skeleton_wire.h"

// The kinds of things that a hover and a press of the pointer take in the viewport. As in Spine 4.3, a selection of
// bones takes no attachment, and that of an attachment takes no bone. Attachment Hover takes attachments all the same
#define R2D_SKELETON_TAKES_BONES 1u
#define R2D_SKELETON_TAKES_ATTACHMENTS 2u

typedef struct R2dSkeletonEditorCfg R2dSkeletonEditorCfg;

// the tabs open as a skeleton at most
#define R2D_SKELETON_EDITOR_TABS 16u
// The rows of the tree at most. They are its groups, the most records of each kind that a skeleton holds, and the files
// under Images and Audio. An attachment can show twice, as a placeholder and under it, and the active skin can have a
// row under each placeholder. Each skin can show the names of its keys, at most the words of a statement less 2. The
// editor takes a cell at the count of the rows of the file
//
// The folders of a record count R2D_SKELETON_FOLDERS at most in the mean
#define R2D_SKELETON_FOLDERS 4u
#define R2D_SKELETON_EDITOR_TREE_ROWS                                                                                  \
    (REDDO2D_TREE_GROUPS + REDDO2D_BONES + (2u * REDDO2D_SLOTS) + (3u * REDDO2D_ATTACHMENTS) + REDDO2D_SKINS +         \
     REDDO2D_CONSTRAINTS + REDDO2D_EVENTS + REDDO2D_ANIMATIONS + (REDDO2D_SKINS * (REDDO2D_WORDS - 2u)) +              \
     (R2D_SKELETON_FOLDERS *                                                                                           \
      ((2u * REDDO2D_SLOTS) + REDDO2D_SKINS + REDDO2D_CONSTRAINTS + REDDO2D_EVENTS + REDDO2D_ANIMATIONS)) +            \
     (REDDO2D_MEDIA_KINDS * REDDO2D_MEDIA_MOST))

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

// The rows and the keys of the Dopesheet at most, and the records that stay expanded at most
#define R2D_SKELETON_EDITOR_SHEET_ROWS 1024u
#define R2D_SKELETON_EDITOR_SHEET_KEYS R2D_SKELETON_TAKE_KEYS
#define R2D_SKELETON_EDITOR_EXPANDED 64u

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
// names. Delete confirmation and Double click shortcuts are those of the whole editor. Then come Auto scroll of the
// tree and Tooltips. Show slot folders under bones and Show slot paths of the tree follow.
//
// Then come the settings of the behavior. Those of the Dopesheet are Box select pause, Jump to frame and Jump to key.
// Those of the Graph are Drag to edit, Jump to frame and Jump to key. Last come Middle mouse pans and Zoom to mouse.
//
// Then come their count, and their first state with a bit for each that is on. Toolbar, Rows, Hide viewport skin bones,
// Delete confirmation, Double click shortcuts and Auto scroll start on. Of the behavior, Jump to frame of the Graph and
// Middle mouse pans start off, as in Spine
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
#define R2D_SKELETON_SETTING_SLOT_FOLDERS 12u
#define R2D_SKELETON_SETTING_SLOT_PATHS 13u
#define R2D_SKELETON_SETTING_SHEET_PAUSE 14u
#define R2D_SKELETON_SETTING_SHEET_FRAME 15u
#define R2D_SKELETON_SETTING_SHEET_KEY 16u
#define R2D_SKELETON_SETTING_GRAPH_DRAG 17u
#define R2D_SKELETON_SETTING_GRAPH_FRAME 18u
#define R2D_SKELETON_SETTING_GRAPH_KEY 19u
#define R2D_SKELETON_SETTING_MIDDLE 20u
#define R2D_SKELETON_SETTING_ZOOM 21u
#define R2D_SKELETON_SETTING_ANISOTROPIC 22u
#define R2D_SKELETON_SETTING_EDGES 23u
#define R2D_SKELETON_SETTING_MISSING 24u
#define R2D_SKELETON_SETTING_BACKFACE 25u
#define R2D_SKELETON_SETTING_HIGHLIGHT 26u
#define R2D_SKELETON_SETTING_HIGHLIGHT_SMOOTH 27u
#define R2D_SKELETON_SETTING_MOMENTUM 28u
#define R2D_SKELETON_SETTING_SMOOTH_SCROLL 29u
#define R2D_SKELETON_SETTING_PIXEL_GRID 30u
#define R2D_SKELETON_SETTING_SHOW_FPS 31u
#define R2D_SKELETON_SETTINGS 32u
#define R2D_SKELETON_SETTINGS_FIRST 0x3D6BCF43u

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
#define R2D_SKELETON_PANE_EXPORT 11u
#define R2D_SKELETON_PANE_PACK 12u
#define R2D_SKELETON_PANE_PACKER 13u
#define R2D_SKELETON_PANE_UNPACKER 14u
#define R2D_SKELETON_PANE_AUDIO 15u
#define R2D_SKELETON_PANE_PROBLEMS 16u
#define R2D_SKELETON_PANE_PSD 17u
#define R2D_SKELETON_PANES 18u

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

// what a press of Slot Color holds: the bar of the alpha, the area, or the bar of the channel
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

// A problem as the Problems pane shows it (warning.h). First come the name of its record and that of the bone of its
// weights. Then come the line of the record from 1, and its kind for a constraint, REDDO2D_NONE for another record.
// Last is the skin of an attachment, REDDO2D_NONE for the skin `default` and for another record
typedef struct
{
    Reddo2dProblem problem;
    char name[REDDO2D_CHAIN_BYTES];
    char bone[REDDO2D_CHAIN_BYTES];
    unsigned int line;
    unsigned int constraint;
    unsigned int skin;
} R2dSkeletonProblemRow;

// The Problems pane: the rows on show with their places in the list, and their count. Then come the first of them, the
// count of all the problems, and 1 where one of them has a fix
#define R2D_SKELETON_PROBLEM_ROWS 12u
typedef struct
{
    const R2dSkeletonProblemRow *row[R2D_SKELETON_PROBLEM_ROWS];
    unsigned int place[R2D_SKELETON_PROBLEM_ROWS];
    unsigned int rows;
    unsigned int first;
    unsigned int count;
    int fixes;
} R2dSkeletonProblemsShown;

// The Metrics view of Spine: the numbers of the pose on show at the places REDDO2D_METRICS_* of metrics.h. `picked` has
// those of the selected attachments, and `picks` is 1 where the selection has an attachment
typedef struct
{
    unsigned int counts[REDDO2D_METRICS_COUNT];
    unsigned int picked[REDDO2D_METRICS_COUNT];
    int picks;
} R2dSkeletonMetricsShown;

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
// follows, EMBED_NULL while the soft selection changes nothing. Last come whether a ring has a middle, and that middle
// in the frame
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
// the count of the blends of a `slot`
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

// the names of events that a playback shows at one time at most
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

// The fields of the bar of the Dopesheet: the frame on show, then the ends of the loop range, Loop Start and End of
// Spine. Then their count. From R2D_SKELETON_FIELD_VALUES on come the fields of the transform tools in the toolbar
// (skeleton_value_field.h). Last come the digits of a field of the bar, and the bytes of the text of a field with its
// end
#define R2D_SKELETON_FIELD_FRAME 0u
#define R2D_SKELETON_FIELD_START 1u
#define R2D_SKELETON_FIELD_END 2u
#define R2D_SKELETON_FIELDS 3u
#define R2D_SKELETON_FIELD_VALUES 3u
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
// the fields of the grid of a transform constraint, R2D_SKELETON_GRID_NUMBERS for each line (skeleton_transform_grid.h)
#define R2D_SKELETON_FIELD_GRID (R2D_SKELETON_FIELD_CONSTRAINT + R2D_SKELETON_CONSTRAINT_ROWS)
// the fields of the rows of the Export pane, and then those of the texts of the dialogs (skeleton_exporter.h)
#define R2D_SKELETON_FIELD_EXPORT (R2D_SKELETON_FIELD_GRID + R2D_SKELETON_GRID_FIELDS)
// The fields of the numbers of the sliders of the floating panes: R2D_SKELETON_PANE_SLIDERS for each pane, in the order
// of the panes (skeleton_editor.c)
#define R2D_SKELETON_PANE_SLIDERS 16u
#define R2D_SKELETON_FIELD_SLIDER (R2D_SKELETON_FIELD_EXPORT + R2D_SKELETON_EXPORTER_FIELDS)
#define R2D_SKELETON_SLIDER(pane_, at_) (R2D_SKELETON_FIELD_SLIDER + ((pane_) * R2D_SKELETON_PANE_SLIDERS) + (at_))
#define R2D_SKELETON_FIELD_DIGITS 7u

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

// An attachment of the selection that the Weights tool works on. It has its weights, its `slot`, and its selected
// vertices, EMBED_NULL for none. Last is the place of each of its bones in the bones list from 1. The place is 0 for a
// bone that an attachment of the selection does not have
typedef struct
{
    const Reddo2dEditWeights *table;
    unsigned int slot;
    const unsigned long long *vertex_picks;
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
// or is EMBED_NULL. `mesh` then has each attachment of the selection with weights, the first of them that of `table`,
// and `meshes` is their count. `bone_at` gives the place in the list of each bone of the skeleton, from 1. Then come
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

// the curves of the Graph whose dots stay set at most, and the most records whose dots each set where it shows each
// bone
#define R2D_SKELETON_GRAPH_SHOWN 64u
#define R2D_SKELETON_GRAPH_FEW 4u

// The axes of a drag of keys in the Graph, a bit for each, as the axes buttons of Spine name them. Left/right moves in
// time, and up/down moves in value. Last, each axis
#define R2D_SKELETON_GRAPH_LEFT_RIGHT 1u
#define R2D_SKELETON_GRAPH_UP_DOWN 2u
#define R2D_SKELETON_GRAPH_AXES 3u

// The paperclip icon of an attachment in the tree. First comes a row with no icon. Then comes an attachment that its
// `slot` hides, and last the attachment that its `slot` shows
#define R2D_SKELETON_TREE_CLIP_NONE 0u
#define R2D_SKELETON_TREE_CLIP_OFF 1u
#define R2D_SKELETON_TREE_CLIP_ON 2u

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
// deformed ones, EMBED_NULL for none. Then come the two ends
// of the edge that a drag makes, EMBED_NULL for none. The sides of the image near a vertex of a drag follow, as the two
// ends of each, and their count.
//
// Then comes 1 for a mesh with a linked mesh, or for a linked mesh. A change of its vertices changes each of them.
//
// Last comes Trace: 1 while its settings show, and the setting that a drag holds, from 1, or 0. Then come the settings
// and the most of each
typedef struct
{
    unsigned int editing;
    // 1 where Trace works on several meshes of the selection
    unsigned int several;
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

// the options of the pane of Duplicate, a bit for each in the order of REDDO2D_DUPLICATE_* (edit.h)
#define R2D_SKELETON_DUPLICATE_OPTIONS 4u

// The pane of an edit of the tree. First comes a bit for each type of node that the selection belongs to or uses. Then
// come the edit that is open, and a bit for each edit that the selection takes. Then come a bit for each option that
// the pane shows, and a bit for each one that is on. The name of the node follows, or the count of several nodes. Last
// come the typed name of Rename, and the line of Delete for what else goes
typedef struct
{
    unsigned int related;
    unsigned int action;
    unsigned int actions;
    unsigned int offers;
    unsigned int options;
    const char *name;
    const char *typed;
    const char *note;
} R2dSkeletonTreeEditShown;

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

// What a press on a timeline holds: a scrub on the ruler of the Dopesheet, of the Graph or of a pane. The panes are
// Timeline and Audio. Then come a pan and the slider of the zoom of that pane
#define R2D_SKELETON_TIMELINE_FREE 0u
#define R2D_SKELETON_TIMELINE_SHEET 1u
#define R2D_SKELETON_TIMELINE_PLOT 2u
#define R2D_SKELETON_TIMELINE_PANE 3u
#define R2D_SKELETON_TIMELINE_PANS 4u
#define R2D_SKELETON_TIMELINE_SLIDES 5u

// The timeline of Spine: what a press holds, and the pane of that press. Then the share of the slider of the zoom, from
// 0 to 1
typedef struct
{
    unsigned int hold;
    unsigned int pane;
    float share;
} R2dSkeletonTimelineShown;

// the cameras: that of the viewport, that of the Outline pane, and that of the preview of the Export pane
#define R2D_SKELETON_CAMERA_VIEWPORT 0u
#define R2D_SKELETON_CAMERA_OUTLINE 1u
#define R2D_SKELETON_CAMERA_EXPORT 2u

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
// yet. They are EMBED_NULL and 0 else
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
    // 1 while the Graph follows the keys of the Dopesheet
    int sync_sheeted;
    int view_settings[R2D_SKELETON_SETTINGS];
    const unsigned long long *bones_shown;
    int field_open;
    unsigned int field;
    const char *field_text;
    unsigned int field_length;
    int field_selected;
    // the text of each number field of the transform tools in the picked axes, each EMBED_NULL where no bone is the
    // selection
    const char *values[R2D_SKELETON_VALUES];
    unsigned int loop_ends[2];
    const float *sheet_boxes;
    unsigned int sheet_box_count;
    R2dSkeletonPanesShown panes;
    R2dSkeletonSoftShown soft;
    R2dSkeletonListsShown lists;
    R2dSkeletonPlaybackShown playback;
    R2dSkeletonGhostsShown ghosts;
    R2dSheetFrame highlight;
    R2dSkeletonMetricsShown metrics;
    R2dSkeletonProblemsShown problems;
    R2dSkeletonOutlineShown outline;
    // the Export pane
    R2dSkeletonExporterShown exporter;
    // the text of the toast, empty for none
    const char *toast;
    R2dSkeletonTimelineShown timeline;
    R2dSkeletonAudioShown audio;
    // the frame on show, with the part of a frame that a play or a press is past it. Then the parts of a press alone
    float moment;
    unsigned int part;
    R2dSkeletonTintShown tint;
    R2dSkeletonPreviewShown preview;
    // a bit for each selected bone, and one for each `slot` with a selected attachment, each EMBED_NULL for none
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
    unsigned int shape_inverse;
    unsigned int shape_convex;
    const unsigned long long *vertex_picks;
    // the origin of Rotate and Scale on the vertices, EMBED_NULL for none, and whether a circle shows round it
    const float *origin;
    int origin_circled;
    // the numbers of the handles of the tool, EMBED_NULL for none, and the handle that is lit, from 1
    const float *handles;
    unsigned int handle_lit;
    // the tip of a selected bone under the pointer, which a press takes for its length, and EMBED_NULL for none
    const float *bone_tip;
    // the position handles of the selected path, and their count
    const R2dSkeletonPosition *positions;
    unsigned int position_count;
    // the tool before the one on now, which a press of the right button in the viewport picks
    unsigned int tool_last;
    unsigned int path_editing;
    unsigned int path_tool;
    // a bit for each vertex of the selection off its setup pose in animate mode, EMBED_NULL for none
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
    // the property `Export` of the lead node of the selection, one of R2D_SKELETON_EXPORT_*
    unsigned int exports;
    // 1 where New Folder takes the selection
    unsigned int folder_offered;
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
    // the skin that takes the drop of the pane, empty for a duplicate
    const char *duplicate_skin;
    const char *duplicate_into;
    // the name of the mesh that the pane of the image resize asks for, EMBED_NULL while the pane does not show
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
    // the kinds that the pointer takes in the viewport, bits of R2D_SKELETON_TAKES_*
    unsigned int takes;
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
    // 1 where Set Parent of an attachment shows with no active skin
    unsigned int attachment_parents;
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

#endif
