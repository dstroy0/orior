// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// skeletonview.h: a .skeleton as its editor over the text, the work host's view of the CLI's skeleton editor
// (skeleton/skeleton_editor.h). Its layout and its words are those of Spine.
//
// The view has the panels of the Unity editor (viewpanels.h): the Hierarchy, the Scene, the Inspector, and in animate
// mode the Animation panel. The viewport fills the Scene on the well's ground. The frame on show stands in its middle,
// at the largest whole zoom that fits, R2D_SKELETONVIEW_ZOOM at most. Each bone lies over the frame as a line from its
// origin to its tip, in the link color. The bone whose statement holds the cursor of the text is in the signal color. A
// text that the read refuses shows its refusal in place of the frame.
//
// The main toolbar stands at the foot of the viewport: Rotate, Translate, Scale and Shear, then Local, Parent and
// World. The tool and the axes that it picks stand on the ground of the selection.
//
// In animate mode a key button follows each tool, and Auto Key follows the axes. A key button is green where the lit
// bone has no key of its tool at the frame on show. It shows red where the bone has a key there. It is yellow where
// the bone has a change of the tool that no key holds. Auto Key stands on the ground of the selection where it is on.
//
// The tree stands in the Hierarchy, at the left. Each row of it steps in by its depth. A group stands in the
// second text color. The row whose statement holds the cursor of the text stands on the ground of a current row of the
// explorer. The wheel scrolls the rows of the tree. The Inspector shows the name of the selected row, then the
// words of its record.
//
// The mode switch, Setup and Animate, stands at the top left of the viewport, and its mode stands on the ground of the
// selection. In animate mode the viewport shows the active animation at the frame on show. The Dopesheet stands in the
// Animation panel, at the foot. It holds the controls of the playback, then the frame on show and the name of the
// animation. A control that plays, and the loop where it is on, stand on the ground of the selection.
//
// Under the controls, the ruler of the frames stands over the keys, and the names of the rows stand at its left. A
// line of the signal color marks the frame on show. The selected key stands in the signal color. A mark expands a row
// of a record to the rows of its timelines. A press on the ruler shows its frame, and a press on a key selects it.
//
// A press on a word picks it. A press on a bone or on a row of the tree selects it: the cursor of the text goes to its
// statement. A press on the row of an animation also makes it the active animation, in animate mode. In setup mode, a
// drag of the bone moves it by the tool in the axes, and its statement takes the new values. In animate mode, the drag
// gives the bone a change that no key holds. A press on a key button keys its tool, and K keys each change.
//
// The tabs Dopesheet and Graph stand at the right of the controls, and the tab on show stands on the ground of the
// selection. The Graph shows the curves of the record of the cursor in a plot, with Frame and Auto before its tab. A
// press on a dot shows or hides its curves. The wheel over the plot zooms it, and a press on its ruler shows its frame.
// A right drag of the plot pans it, and Alt with a right drag zooms each axis apart. A right press elsewhere opens the
// menu.
//
// A press on a key of the plot selects it, and Ctrl adds it or takes it out. A drag in empty room of the plot draws a
// box. A drag of the selected keys moves them in time and in value, and Shift frees the time from whole frames. A drag
// of a handle of a bezier moves the handle.
//
// The curve buttons Linear, Stepped and Bezier stand in a strip at the foot of the Graph. A press on one gives each
// selected key its curve. The curve that each selected key has stands on the ground of the selection.
//
// The keys that edit a text do nothing over the view, and Escape stays over it. Each other key passes on, and thus
// undo takes back a drag. Open As Text gives the text back (skeletonview.c, skeletonview_draw.c)
#ifndef R2D_SKELETONVIEW_H
#define R2D_SKELETONVIEW_H
#include "../../../includes/window/input_event.h"
#include "../../../includes/window/work.h"
#include "../skeleton/skeleton_shown.h"
#include "viewpanels.h"

// The sizes in unscaled pixels: the toolbar's height, the padding, and the gap between two words. Then the reach of a
// press round a bone, and the largest zoom of the frame. Then the text size of the toolbar and the tree. Then the
// height of a row of the tree, and the step of one depth. Then the side of an icon of the playback.
//
// The sizes of the Dopesheet follow: the width of its names, and the side of a key. Last, the least room
// between two numbers of its ruler
#define R2D_SKELETONVIEW_BAR 32
#define R2D_SKELETONVIEW_TOOLBAR 58
#define R2D_SKELETONVIEW_PAD 8
#define R2D_SKELETONVIEW_GAP 6
#define R2D_SKELETONVIEW_GRIP 6
#define R2D_SKELETONVIEW_ZOOM 8
#define R2D_SKELETONVIEW_TEXT_SIZE 12u
#define R2D_SKELETONVIEW_ROW 22
#define R2D_SKELETONVIEW_INDENT 14
#define R2D_SKELETONVIEW_TWISTY 16
#define R2D_SKELETONVIEW_ICON 16u
#define R2D_SKELETONVIEW_NAMES_WIDTH 160
#define R2D_SKELETONVIEW_KEY 8
#define R2D_SKELETONVIEW_TICKS 40
#define R2D_SKELETONVIEW_FAVOR_WIDTH 120

// the words of the toolbar: the tools, then the axes. Then the words of the mode switch, and the controls of the
// playback
#define R2D_SKELETONVIEW_TOOLS 4u
#define R2D_SKELETONVIEW_WORDS 7u
#define R2D_SKELETONVIEW_MODES 2u
#define R2D_SKELETONVIEW_CONTROLS 7u

// What a press is on: from R2D_SKELETONVIEW_WORD on, the word whose index is the number less R2D_SKELETONVIEW_WORD.
// From R2D_SKELETONVIEW_MODE on, the word of the mode switch. From R2D_SKELETONVIEW_KEYING on, the key button of the
// tool whose index is the number less R2D_SKELETONVIEW_KEYING. Then come Auto Key and the viewport.
//
// From R2D_SKELETONVIEW_CONTROL on, the control of the playback. From R2D_SKELETONVIEW_TAB on, the tab of the foot, and
// from R2D_SKELETONVIEW_PLOTTING on, Frame and Auto. From R2D_SKELETONVIEW_CURVING on, the curve buttons of the Graph,
// in the order of REDDO2D_CURVE_*. From R2D_SKELETONVIEW_SHAPING on, its preset buttons, in the order of
// REDDO2D_DOPESHEET_AUTOMATIC and on.
//
// From R2D_SKELETONVIEW_SNAPPING on, the axes buttons Left/right and Up/down, then Snapping. From
// R2D_SKELETONVIEW_HANDLING on, the handle modes Value and Shape, then Store and Swap from R2D_SKELETONVIEW_STORING
// on. From R2D_SKELETONVIEW_SHIFTING on, Shift and Offset of the Dopesheet, and from R2D_SKELETONVIEW_CLIPPING on, its
// clipboard buttons. R2D_SKELETONVIEW_CURRENT is its Current. From R2D_SKELETONVIEW_FIELD on, the fields of
// R2D_SKELETON_FIELD_*, and from R2D_SKELETONVIEW_LOOPING on, Loop Start and End. From R2D_SKELETONVIEW_ROWS on, the
// row of the tree whose index is the number less R2D_SKELETONVIEW_ROWS.
//
// R2D_SKELETONVIEW_SHEET is the empty room of the Dopesheet, and R2D_SKELETONVIEW_RULER is its ruler. From
// R2D_SKELETONVIEW_NAMES on, the name of the row of the Dopesheet whose index is the number less
// R2D_SKELETONVIEW_NAMES. From R2D_SKELETONVIEW_MARKS on, the mark that expands that row. Then, from
// R2D_SKELETONVIEW_KEYS on, the key of the Dopesheet whose index is the number less R2D_SKELETONVIEW_KEYS.
//
// The Graph follows. From R2D_SKELETONVIEW_DOTS on, the dot of the row of the Graph whose index is the number less
// R2D_SKELETONVIEW_DOTS. From R2D_SKELETONVIEW_CURVES on, the name of that row. Then come the plot and its ruler, and
// the left and the right edge of the box of the selected keys from R2D_SKELETONVIEW_PLOT_EDGES on. Then,
// from R2D_SKELETONVIEW_PLOT_KEYS on, the key of the plot whose index is the number less R2D_SKELETONVIEW_PLOT_KEYS.
// Last, from R2D_SKELETONVIEW_PLOT_HANDLES on, two numbers for each key: its handle out, then its handle in
#define R2D_SKELETONVIEW_WORD 1u
#define R2D_SKELETONVIEW_MODE 8u
#define R2D_SKELETONVIEW_KEYING 10u
#define R2D_SKELETONVIEW_AUTO 14u
// the word of the Pose tool, before the words of the toolbar
#define R2D_SKELETONVIEW_POSING 15u
#define R2D_SKELETONVIEW_VIEWPORT 16u
#define R2D_SKELETONVIEW_CONTROL 17u
#define R2D_SKELETONVIEW_TAB 24u
#define R2D_SKELETONVIEW_PLOTTING 26u
#define R2D_SKELETONVIEW_CURVING 28u
#define R2D_SKELETONVIEW_SHAPING 31u
#define R2D_SKELETONVIEW_SNAPPING 37u
#define R2D_SKELETONVIEW_HANDLING 40u
#define R2D_SKELETONVIEW_STORING 42u
#define R2D_SKELETONVIEW_FAVORING 44u
#define R2D_SKELETONVIEW_LOCKING 47u
#define R2D_SKELETONVIEW_FILTERING 51u
#define R2D_SKELETONVIEW_SHIFTING 52u
#define R2D_SKELETONVIEW_CLIPPING 56u
#define R2D_SKELETONVIEW_CURRENT 60u
#define R2D_SKELETONVIEW_FIELD 61u
#define R2D_SKELETONVIEW_LOOPING 64u
#define R2D_SKELETONVIEW_ROWS 104u
#define R2D_SKELETONVIEW_SHEET 0x100000u
#define R2D_SKELETONVIEW_RULER 0x100001u
#define R2D_SKELETONVIEW_NAMES 0x200000u
#define R2D_SKELETONVIEW_MARKS 0x300000u
#define R2D_SKELETONVIEW_KEYS 0x400000u
#define R2D_SKELETONVIEW_DOTS 0x500000u
#define R2D_SKELETONVIEW_CURVES 0x600000u
#define R2D_SKELETONVIEW_PLOT 0x700000u
#define R2D_SKELETONVIEW_PLOT_RULER 0x700001u
#define R2D_SKELETONVIEW_PLOT_EDGES 0x700002u
#define R2D_SKELETONVIEW_PLOT_BEFORE 0x700004u
#define R2D_SKELETONVIEW_PLOT_KEYS 0x800000u
#define R2D_SKELETONVIEW_PLOT_HANDLES 0x900000u
#define R2D_SKELETONVIEW_FILTER 0xa00000u
// the edges of the kept boxes of the Dopesheet, 2 for each box, the left one first
#define R2D_SKELETONVIEW_BOX_EDGES 0xb00000u
// the warning of the viewport, which opens the Problems pane
#define R2D_SKELETONVIEW_PROBLEMS 0xbfffffu
// The parts of the floating panes. The parts of the pane `pane_` of R2D_SKELETON_PANE_* start at
// R2D_SKELETONVIEW_PANE. The first three are the ground, the title and the close mark, and the parts of its own follow
#define R2D_SKELETONVIEW_PANE_SPAN 0x1000u
#define R2D_SKELETONVIEW_PANE_PARTS 128u
#define R2D_SKELETONVIEW_PANE_OWN 3u
#define R2D_SKELETONVIEW_PANE(pane_) (0xc00000u + ((pane_) * R2D_SKELETONVIEW_PANE_SPAN))
// The parts of its own of the Preview. First come the frame, the track buttons, and the sliders Speed, Mix and Alpha.
// Then come the switches Repeat, Hold Previous and Additive, and the rows of the list of animations on show
#define R2D_SKELETONVIEW_PREVIEW R2D_SKELETONVIEW_PANE(R2D_SKELETON_PANE_PREVIEW)
#define R2D_SKELETONVIEW_PREVIEW_FRAME 3u
#define R2D_SKELETONVIEW_PREVIEW_TRACKS 4u
#define R2D_SKELETONVIEW_PREVIEW_TRACK_COUNT 15u
#define R2D_SKELETONVIEW_PREVIEW_SLIDERS (R2D_SKELETONVIEW_PREVIEW_TRACKS + R2D_SKELETONVIEW_PREVIEW_TRACK_COUNT)
#define R2D_SKELETONVIEW_PREVIEW_SWITCHES (R2D_SKELETONVIEW_PREVIEW_SLIDERS + 3u)
#define R2D_SKELETONVIEW_PREVIEW_LIST (R2D_SKELETONVIEW_PREVIEW_SWITCHES + 3u)
#define R2D_SKELETONVIEW_PREVIEW_ROWS 8u
#define R2D_SKELETONVIEW_PREVIEW_PARTS (R2D_SKELETONVIEW_PREVIEW_LIST + R2D_SKELETONVIEW_PREVIEW_ROWS)
// From R2D_SKELETONVIEW_ROW_BUTTONS on, the button at the right of the row of the tree whose index is the number less
// R2D_SKELETONVIEW_ROW_BUTTONS. That is the key button of the deform of a path or of the attachment of a `slot`, or the
// visibility dot of a skin
#define R2D_SKELETONVIEW_ROW_BUTTONS 0xd00000u
// The parts of the pane of Duplicate from R2D_SKELETONVIEW_DUPLICATE: the ground, the options in the order of
// REDDO2D_DUPLICATE_*, then OK and Cancel
#define R2D_SKELETONVIEW_DUPLICATE 0xe00000u
#define R2D_SKELETONVIEW_DUPLICATE_OK 5u
#define R2D_SKELETONVIEW_DUPLICATE_PARTS 7u
// From R2D_SKELETONVIEW_ROW_ARROWS on, the arrow of the row of the tree whose index is the number less
// R2D_SKELETONVIEW_ROW_ARROWS. A row with no rows under it has none
#define R2D_SKELETONVIEW_ROW_ARROWS 0xf00000u
// From R2D_SKELETONVIEW_ROW_CLIPS on, the icon at the left of the button of the row of the tree whose index is the
// number less R2D_SKELETONVIEW_ROW_CLIPS. That is the paperclip of an attachment, or the visibility dot of a bone or a
// `slot`
#define R2D_SKELETONVIEW_ROW_CLIPS 0x1000000u
// From R2D_SKELETONVIEW_VALUES on, the number fields of the transform tools in the second row of the toolbar
#define R2D_SKELETONVIEW_VALUES 0x1200000u
// from here on, Images and Bones of Compensation, under the axes
#define R2D_SKELETONVIEW_COMPENSATE 0x1300000u
#define R2D_SKELETONVIEW_COMPENSATE_WORDS 2u
// the Create tool, under the Pose tool
#define R2D_SKELETONVIEW_CREATING 0x1400000u
// the word Weights of the toolbar, the Weights tool
#define R2D_SKELETONVIEW_WEIGHING 0x1400001u
// the word Pixels after the words of Compensation, in setup mode alone
#define R2D_SKELETONVIEW_PIXELS 0x1600000u
// The viewport options from R2D_SKELETONVIEW_OPTIONS: three buttons for each kind, and then the ground of their panel
#define R2D_SKELETONVIEW_OPTIONS 0x1700000u
#define R2D_SKELETONVIEW_OPTION_GROUND 9u
#define R2D_SKELETONVIEW_OPTION_PARTS 10u
// The properties of a bone in the Inspector from R2D_SKELETONVIEW_BONE_KEYS: R2D_SKELETON_BONE_*. Then come the field
// of Length, the buttons of Icon and Color, and the key button of Inherit. Last are the checks of Separate
#define R2D_SKELETONVIEW_BONE_KEYS 0x1A00000u
#define R2D_SKELETONVIEW_BONE_LENGTH 5u
#define R2D_SKELETONVIEW_BONE_ICON 6u
#define R2D_SKELETONVIEW_BONE_COLOR 7u
#define R2D_SKELETONVIEW_BONE_KEYING 8u
#define R2D_SKELETONVIEW_BONE_SEPARATE 9u
#define R2D_SKELETONVIEW_BONE_PARTS 12u
// The open pane of the Inspector from R2D_SKELETONVIEW_BONE_PANE. Its ground comes first, and then the icons. The
// picker has the square, the bar of the hue, the field and the bar of the alpha in their place. The blends stand
// there too, in the order of their codes
#define R2D_SKELETONVIEW_BONE_PANE 0x1B00000u
#define R2D_SKELETONVIEW_BONE_ICONS 23u
#define R2D_SKELETONVIEW_BONE_PANE_SQUARE 1u
#define R2D_SKELETONVIEW_BONE_PANE_HUE 2u
#define R2D_SKELETONVIEW_BONE_PANE_FIELD 3u
#define R2D_SKELETONVIEW_BONE_PANE_ALPHA 4u
#define R2D_SKELETONVIEW_BONE_PANE_PARTS 24u
// The pane of Split from R2D_SKELETONVIEW_SPLIT: the ground, the slider and the field of the number, the two options,
// then OK and Cancel
#define R2D_SKELETONVIEW_SPLIT 0x1C00000u
#define R2D_SKELETONVIEW_SPLIT_SLIDER 1u
#define R2D_SKELETONVIEW_SPLIT_FIELD 2u
#define R2D_SKELETONVIEW_SPLIT_NESTED 3u
#define R2D_SKELETONVIEW_SPLIT_FIBONACCI 4u
#define R2D_SKELETONVIEW_SPLIT_OK 5u
#define R2D_SKELETONVIEW_SPLIT_PARTS 7u
// the fields of an event in the Inspector from R2D_SKELETONVIEW_EVENT, in the order of R2D_SKELETON_EVENT_*
#define R2D_SKELETONVIEW_EVENT 0x1E00000u
// The parts of the rows of a constraint in the Inspector from R2D_SKELETONVIEW_CONSTRAINT, and the count of the parts
// of a row. Its property comes first, then its key button and Global. The words of its choice follow, and then its
// label
#define R2D_SKELETONVIEW_CONSTRAINT 0x1F00000u
#define R2D_SKELETONVIEW_CONSTRAINT_KEYING 1u
#define R2D_SKELETONVIEW_CONSTRAINT_GLOBAL 2u
#define R2D_SKELETONVIEW_CONSTRAINT_CHOICE 3u
#define R2D_SKELETONVIEW_CONSTRAINT_PARTS 8u
// a name has its pencil and the button that clears it in the places of the key button and of Global
#define R2D_SKELETONVIEW_CONSTRAINT_PENCIL R2D_SKELETONVIEW_CONSTRAINT_KEYING
#define R2D_SKELETONVIEW_CONSTRAINT_CLEAR R2D_SKELETONVIEW_CONSTRAINT_GLOBAL
// the words of a new constraint from R2D_SKELETONVIEW_CHOOSE, in the order of REDDO2D_CONSTRAINT_*
#define R2D_SKELETONVIEW_CHOOSE 0x2000000u
#define R2D_SKELETONVIEW_CHOOSE_WORDS 4u
// the annotations of the rows of the tree from R2D_SKELETONVIEW_NOTES, R2D_SKELETON_NOTES for each row. They are the
// last parts of the view
#define R2D_SKELETONVIEW_NOTES 0x2100000u
// The properties of a `slot` in the Inspector from R2D_SKELETONVIEW_SLOT_KEYS. First come the check Alpha of Separate,
// the button of the color with its alpha, and the key button beside it. With Separate on, the button of the color with
// no alpha follows. Then come the button of the dark color, the key button of the color, Tint Black, and Blending
#define R2D_SKELETONVIEW_SLOT_KEYS 0x1D00000u
#define R2D_SKELETONVIEW_SLOT_SEPARATE 0u
#define R2D_SKELETONVIEW_SLOT_COLOR 1u
#define R2D_SKELETONVIEW_SLOT_KEYING 2u
#define R2D_SKELETONVIEW_SLOT_OPAQUE 3u
#define R2D_SKELETONVIEW_SLOT_DARK 4u
#define R2D_SKELETONVIEW_SLOT_KEYING_COLOR 5u
#define R2D_SKELETONVIEW_SLOT_TINT 6u
#define R2D_SKELETONVIEW_SLOT_BLEND 7u
#define R2D_SKELETONVIEW_SLOT_PARTS 8u
// The zoom of the viewport from R2D_SKELETONVIEW_CAMERA: the button of the rulers, and the slider. Then come the button
// of the zoom 100%, the button that fits the skeleton, and the ground of their panel
#define R2D_SKELETONVIEW_CAMERA 0x1900000u
#define R2D_SKELETONVIEW_CAMERA_RULER 0u
#define R2D_SKELETONVIEW_CAMERA_SLIDER 1u
#define R2D_SKELETONVIEW_CAMERA_ACTUAL 2u
#define R2D_SKELETONVIEW_CAMERA_FIT 3u
#define R2D_SKELETONVIEW_CAMERA_GROUND 4u
#define R2D_SKELETONVIEW_CAMERA_PARTS 5u
// The buttons Duplicate, Rename and Delete at the name in the Inspector from R2D_SKELETONVIEW_TREE_BUTTONS. From
// R2D_SKELETONVIEW_RELATED_BUTTONS come the ones that select a related node, a button for each type of it. The parts
// of the pane of these edits come from R2D_SKELETONVIEW_TREE_EDIT: the ground, the field of Rename, and the options in
// the order of R2D_SKELETON_TREE_OPTIONS. OK and Cancel follow. Then comes the least width of the pane inside its edge
#define R2D_SKELETONVIEW_TREE_BUTTONS 0x1480000u
#define R2D_SKELETONVIEW_TREE_BUTTON_COUNT 3u
#define R2D_SKELETONVIEW_RELATED_BUTTONS (R2D_SKELETONVIEW_TREE_BUTTONS + R2D_SKELETONVIEW_TREE_BUTTON_COUNT)
#define R2D_SKELETONVIEW_TREE_EDIT 0x1680000u
#define R2D_SKELETONVIEW_TREE_EDIT_FIELD 1u
#define R2D_SKELETONVIEW_TREE_EDIT_OPTION 2u
#define R2D_SKELETONVIEW_TREE_EDIT_OK 10u
#define R2D_SKELETONVIEW_TREE_EDIT_PARTS 12u
#define R2D_SKELETONVIEW_TREE_EDIT_WIDTH 260
// The buttons at the top of the tree from R2D_SKELETONVIEW_TREE_BAR on: Expand, Collapse and Auto scroll, then the
// button of the menu of the filters. Last come the buttons that show or hide the bones, the slots and the attachments
#define R2D_SKELETONVIEW_TREE_BAR 0x1580000u
#define R2D_SKELETONVIEW_TREE_BAR_FILTER 3u
#define R2D_SKELETONVIEW_TREE_BAR_TYPES 4u
#define R2D_SKELETONVIEW_TREE_BAR_PARTS 7u
// The menu of the filters of the tree from R2D_SKELETONVIEW_TREE_FILTER on: each type of node, then Text search
// filters, Filter and Reset
#define R2D_SKELETONVIEW_TREE_FILTER 0x15C0000u
#define R2D_SKELETONVIEW_TREE_FILTER_WORDS 12u
// The search box at the top of the tree from R2D_SKELETONVIEW_TREE_SEARCH on. Then come its previous and next buttons
// and the button of Find and replace
#define R2D_SKELETONVIEW_TREE_SEARCH 0x15E0000u
#define R2D_SKELETONVIEW_TREE_SEARCH_PARTS 4u
// The parts of the pane of Find and replace from R2D_SKELETONVIEW_REPLACE on: its ground, the fields Find and Replace,
// the options and the scopes. Then come Name and Path, the types, and All, None, Select, Replace and Cancel. Last are
// the matches on show
#define R2D_SKELETONVIEW_REPLACE 0x16C0000u
#define R2D_SKELETONVIEW_REPLACE_FIND 1u
#define R2D_SKELETONVIEW_REPLACE_OPTION 3u
#define R2D_SKELETONVIEW_REPLACE_SCOPE (R2D_SKELETONVIEW_REPLACE_OPTION + R2D_SKELETON_REPLACE_OPTIONS)
#define R2D_SKELETONVIEW_REPLACE_FIELD (R2D_SKELETONVIEW_REPLACE_SCOPE + R2D_SKELETON_REPLACE_SCOPES)
#define R2D_SKELETONVIEW_REPLACE_TYPE (R2D_SKELETONVIEW_REPLACE_FIELD + 2u)
#define R2D_SKELETONVIEW_REPLACE_ACTION (R2D_SKELETONVIEW_REPLACE_TYPE + 13u)
#define R2D_SKELETONVIEW_REPLACE_ACTIONS 5u
#define R2D_SKELETONVIEW_REPLACE_ROW (R2D_SKELETONVIEW_REPLACE_ACTION + R2D_SKELETONVIEW_REPLACE_ACTIONS)
#define R2D_SKELETONVIEW_REPLACE_PARTS (R2D_SKELETONVIEW_REPLACE_ROW + R2D_SKELETON_REPLACE_ROWS)
// The parts of its own of the Weights pane: the names and the
// colors of the bones list. Then come the actions, the two options of Weld or of Prune, and the sliders. The three
// checks and the four modes of the tool follow. Last come the buttons over the list: its vertices, Copy and Paste
#define R2D_SKELETONVIEW_WEIGHTS R2D_SKELETONVIEW_PANE(R2D_SKELETON_PANE_WEIGHTS)
#define R2D_SKELETONVIEW_WEIGHTS_LIST 3u
#define R2D_SKELETONVIEW_WEIGHTS_COLOR (R2D_SKELETONVIEW_WEIGHTS_LIST + R2D_SKELETON_WEIGHTS_ROWS)
#define R2D_SKELETONVIEW_WEIGHTS_ACTION (R2D_SKELETONVIEW_WEIGHTS_COLOR + R2D_SKELETON_WEIGHTS_ROWS)
#define R2D_SKELETONVIEW_WEIGHTS_OPTION (R2D_SKELETONVIEW_WEIGHTS_ACTION + R2D_SKELETON_WEIGHTS_ACTIONS)
#define R2D_SKELETONVIEW_WEIGHTS_SLIDER (R2D_SKELETONVIEW_WEIGHTS_OPTION + 2u)
#define R2D_SKELETONVIEW_WEIGHTS_CHECK (R2D_SKELETONVIEW_WEIGHTS_SLIDER + R2D_SKELETON_WEIGHTS_SLIDERS)
#define R2D_SKELETONVIEW_WEIGHTS_BRUSH (R2D_SKELETONVIEW_WEIGHTS_CHECK + R2D_SKELETON_WEIGHTS_CHECKS)
#define R2D_SKELETONVIEW_WEIGHTS_TOP (R2D_SKELETONVIEW_WEIGHTS_BRUSH + R2D_SKELETON_WEIGHTS_BRUSHES)
#define R2D_SKELETONVIEW_WEIGHTS_TOPS 3u
#define R2D_SKELETONVIEW_WEIGHTS_PARTS (R2D_SKELETONVIEW_WEIGHTS_TOP + R2D_SKELETONVIEW_WEIGHTS_TOPS)
// The parts of its own of the Mesh Tools pane: the two checks, then the two sliders
#define R2D_SKELETONVIEW_SOFT R2D_SKELETONVIEW_PANE(R2D_SKELETON_PANE_MESH_TOOLS)
#define R2D_SKELETONVIEW_SOFT_CHECK 3u
#define R2D_SKELETONVIEW_SOFT_SLIDER (R2D_SKELETONVIEW_SOFT_CHECK + R2D_SKELETON_SOFT_CHECKS)
#define R2D_SKELETONVIEW_SOFT_PARTS (R2D_SKELETONVIEW_SOFT_SLIDER + R2D_SKELETON_SOFT_SLIDERS)
// The parts of its own of the Animations pane and of the Skins pane: the buttons of the title, then the names of the
// list. The Skins pane has the pin of each name too. Then come the names of the pinned skins and their pins
#define R2D_SKELETONVIEW_ANIMATIONS R2D_SKELETONVIEW_PANE(R2D_SKELETON_PANE_ANIMATIONS)
#define R2D_SKELETONVIEW_SKINS R2D_SKELETONVIEW_PANE(R2D_SKELETON_PANE_SKINS)
#define R2D_SKELETONVIEW_LIST_BUTTON 3u
#define R2D_SKELETONVIEW_LIST_NEW 0u
#define R2D_SKELETONVIEW_LIST_DUPLICATE 1u
#define R2D_SKELETONVIEW_LIST_DELETE 2u
#define R2D_SKELETONVIEW_LIST_BUTTONS 3u
#define R2D_SKELETONVIEW_LIST_NAME (R2D_SKELETONVIEW_LIST_BUTTON + R2D_SKELETONVIEW_LIST_BUTTONS)
#define R2D_SKELETONVIEW_LIST_PIN (R2D_SKELETONVIEW_LIST_NAME + R2D_SKELETON_LIST_ROWS)
#define R2D_SKELETONVIEW_LIST_PINNED (R2D_SKELETONVIEW_LIST_PIN + R2D_SKELETON_LIST_ROWS)
#define R2D_SKELETONVIEW_LIST_UNPIN (R2D_SKELETONVIEW_LIST_PINNED + R2D_SKELETON_LIST_ROWS)
#define R2D_SKELETONVIEW_LIST_PARTS (R2D_SKELETONVIEW_LIST_UNPIN + R2D_SKELETON_LIST_ROWS)
// the parts of its own of the Playback pane: the sliders, the buttons of the speed, then the checks
#define R2D_SKELETONVIEW_PLAYBACK R2D_SKELETONVIEW_PANE(R2D_SKELETON_PANE_PLAYBACK)
#define R2D_SKELETONVIEW_PLAYBACK_SLIDER 3u
#define R2D_SKELETONVIEW_PLAYBACK_SPEED (R2D_SKELETONVIEW_PLAYBACK_SLIDER + R2D_SKELETON_PLAYBACK_SLIDERS)
#define R2D_SKELETONVIEW_PLAYBACK_SPEEDS 5u
#define R2D_SKELETONVIEW_PLAYBACK_CHECK (R2D_SKELETONVIEW_PLAYBACK_SPEED + R2D_SKELETONVIEW_PLAYBACK_SPEEDS)
#define R2D_SKELETONVIEW_PLAYBACK_PARTS (R2D_SKELETONVIEW_PLAYBACK_CHECK + R2D_SKELETON_PLAYBACK_CHECKS)
// The parts of its own of the Slot Color pane: the bar of the alpha, the area, the bar of the channel and the sample.
// Then come the button that hides the numbers, the radio buttons and the fields
#define R2D_SKELETONVIEW_TINT R2D_SKELETONVIEW_PANE(R2D_SKELETON_PANE_SLOT_COLOR)
#define R2D_SKELETONVIEW_TINT_BAR 3u
#define R2D_SKELETONVIEW_TINT_BARS 3u
#define R2D_SKELETONVIEW_TINT_SAMPLE (R2D_SKELETONVIEW_TINT_BAR + R2D_SKELETONVIEW_TINT_BARS)
#define R2D_SKELETONVIEW_TINT_SIZE (R2D_SKELETONVIEW_TINT_SAMPLE + 1u)
#define R2D_SKELETONVIEW_TINT_RADIO (R2D_SKELETONVIEW_TINT_SIZE + 1u)
#define R2D_SKELETONVIEW_TINT_FIELD (R2D_SKELETONVIEW_TINT_RADIO + R2D_SKELETON_TINT_CHANNELS)
#define R2D_SKELETONVIEW_TINT_PARTS (R2D_SKELETONVIEW_TINT_FIELD + R2D_SKELETON_TINT_FIELDS)
// The parts of its own of the `Ghosting` pane: the names of the sections, the checks of each section, the colors and
// the selects. Then come the sliders, the options and the buttons of the bones
#define R2D_SKELETONVIEW_GHOSTS R2D_SKELETONVIEW_PANE(R2D_SKELETON_PANE_GHOSTING)
#define R2D_SKELETONVIEW_GHOST_SECTION 3u
#define R2D_SKELETONVIEW_GHOST_CHECK (R2D_SKELETONVIEW_GHOST_SECTION + R2D_SKELETON_GHOST_SECTIONS)
#define R2D_SKELETONVIEW_GHOST_COLOR                                                                                   \
    (R2D_SKELETONVIEW_GHOST_CHECK + (R2D_SKELETON_GHOST_SECTIONS * R2D_SKELETON_GHOST_CHECKS))
#define R2D_SKELETONVIEW_GHOST_LOOK (R2D_SKELETONVIEW_GHOST_COLOR + R2D_SKELETON_GHOST_COLORS)
#define R2D_SKELETONVIEW_GHOST_SLIDER (R2D_SKELETONVIEW_GHOST_LOOK + R2D_SKELETON_GHOST_LOOKS)
#define R2D_SKELETONVIEW_GHOST_OPTION (R2D_SKELETONVIEW_GHOST_SLIDER + R2D_SKELETON_GHOST_SLIDERS)
#define R2D_SKELETONVIEW_GHOST_BUTTON (R2D_SKELETONVIEW_GHOST_OPTION + R2D_SKELETON_GHOST_OPTIONS)
#define R2D_SKELETONVIEW_GHOST_PARTS (R2D_SKELETONVIEW_GHOST_BUTTON + R2D_SKELETON_GHOST_BUTTONS)
// the Metrics pane has its ground, its title and its close mark, and no parts of its own
#define R2D_SKELETONVIEW_METRICS_PARTS 3u
// the parts of its own of the Problems pane: the button that fixes each problem, the rows, and the Fix button of each
#define R2D_SKELETONVIEW_PROBLEMS_MEND 3u
#define R2D_SKELETONVIEW_PROBLEMS_ROW 4u
#define R2D_SKELETONVIEW_PROBLEMS_FIX (R2D_SKELETONVIEW_PROBLEMS_ROW + R2D_SKELETON_PROBLEM_ROWS)
#define R2D_SKELETONVIEW_PROBLEMS_PARTS (R2D_SKELETONVIEW_PROBLEMS_FIX + R2D_SKELETON_PROBLEM_ROWS)
// The parts of the Outline pane: the check of the ghosts, and the slider of the zoom. Then come the button of the zoom
// 100%, the button that fits the skeleton, and the frame
#define R2D_SKELETONVIEW_OUTLINE_GHOSTING 3u
#define R2D_SKELETONVIEW_OUTLINE_SLIDER 4u
#define R2D_SKELETONVIEW_OUTLINE_ACTUAL 5u
#define R2D_SKELETONVIEW_OUTLINE_FIT 6u
#define R2D_SKELETONVIEW_OUTLINE_FRAME 7u
#define R2D_SKELETONVIEW_OUTLINE_PARTS 8u
// The parts of the Timeline pane: the controls of the playback, the slider of the zoom, the button that shows every
// key, and the ruler
#define R2D_SKELETONVIEW_TIMELINE_CONTROL 3u
#define R2D_SKELETONVIEW_TIMELINE_SLIDER (R2D_SKELETONVIEW_TIMELINE_CONTROL + R2D_SKELETONVIEW_CONTROLS)
#define R2D_SKELETONVIEW_TIMELINE_KEYS (R2D_SKELETONVIEW_TIMELINE_SLIDER + 1u)
#define R2D_SKELETONVIEW_TIMELINE_RULER (R2D_SKELETONVIEW_TIMELINE_KEYS + 1u)
#define R2D_SKELETONVIEW_TIMELINE_PARTS (R2D_SKELETONVIEW_TIMELINE_RULER + 1u)
// The parts of the Audio pane: those of the Timeline pane, the rows of its list, and the slider of the volume. Then
// come Mute and the select box of the output
#define R2D_SKELETONVIEW_AUDIO_ROW R2D_SKELETONVIEW_TIMELINE_PARTS
#define R2D_SKELETONVIEW_AUDIO_VOLUME (R2D_SKELETONVIEW_AUDIO_ROW + R2D_SKELETON_AUDIO_ROWS)
#define R2D_SKELETONVIEW_AUDIO_MUTE (R2D_SKELETONVIEW_AUDIO_VOLUME + 1u)
#define R2D_SKELETONVIEW_AUDIO_OUTPUT (R2D_SKELETONVIEW_AUDIO_MUTE + 1u)
#define R2D_SKELETONVIEW_AUDIO_PARTS (R2D_SKELETONVIEW_AUDIO_OUTPUT + 1u)
// The parts of the Export pane: the formats, the settings of the format on show, the output folder and its picker. Then
// come Defaults, Preview, Load, Save and Export.
//
// Last are the parts of the preview panel from R2D_SKELETONVIEW_EXPORT_PREVIEW on. The frame comes first, then its
// slider and the two arrows. Then come the slider of the zoom, the button of the zoom 100%, and the button that fits
// the frame. The right edge and the low edge of the pane follow
#define R2D_SKELETONVIEW_EXPORT_FORMAT 3u
#define R2D_SKELETONVIEW_EXPORT_ROW (R2D_SKELETONVIEW_EXPORT_FORMAT + REDDO2D_FORMATS)
#define R2D_SKELETONVIEW_EXPORT_OUTPUT (R2D_SKELETONVIEW_EXPORT_ROW + R2D_SKELETON_EXPORT_SHOWN)
#define R2D_SKELETONVIEW_EXPORT_BROWSE (R2D_SKELETONVIEW_EXPORT_OUTPUT + 1u)
#define R2D_SKELETONVIEW_EXPORT_BUTTON (R2D_SKELETONVIEW_EXPORT_BROWSE + 1u)
#define R2D_SKELETONVIEW_EXPORT_BUTTONS 6u
#define R2D_SKELETONVIEW_EXPORT_PREVIEW (R2D_SKELETONVIEW_EXPORT_BUTTON + R2D_SKELETONVIEW_EXPORT_BUTTONS)
#define R2D_SKELETONVIEW_EXPORT_PREVIEW_FRAME 0u
#define R2D_SKELETONVIEW_EXPORT_PREVIEW_SLIDER 1u
#define R2D_SKELETONVIEW_EXPORT_PREVIEW_BEFORE 2u
#define R2D_SKELETONVIEW_EXPORT_PREVIEW_AFTER 3u
#define R2D_SKELETONVIEW_EXPORT_PREVIEW_ZOOM 4u
#define R2D_SKELETONVIEW_EXPORT_PREVIEW_ACTUAL 5u
#define R2D_SKELETONVIEW_EXPORT_PREVIEW_FIT 6u
#define R2D_SKELETONVIEW_EXPORT_PREVIEW_ACROSS 7u
#define R2D_SKELETONVIEW_EXPORT_PREVIEW_DOWN 8u
// the names of the list under an open field, over each other part of the pane
#define R2D_SKELETONVIEW_EXPORT_NAME (R2D_SKELETONVIEW_EXPORT_PREVIEW + 9u)
#define R2D_SKELETONVIEW_EXPORT_PARTS (R2D_SKELETONVIEW_EXPORT_NAME + R2D_SKELETON_LIST_ROWS)
// The parts of the Pack Settings pane: the rows on show, then Defaults, Load and Save
#define R2D_SKELETONVIEW_PACK_ROW 3u
#define R2D_SKELETONVIEW_PACK_DEFAULTS (R2D_SKELETONVIEW_PACK_ROW + R2D_SKELETON_EXPORT_SHOWN)
#define R2D_SKELETONVIEW_PACK_BUTTONS 3u
#define R2D_SKELETONVIEW_PACK_PARTS (R2D_SKELETONVIEW_PACK_DEFAULTS + R2D_SKELETONVIEW_PACK_BUTTONS)
// The parts of the Texture Packer pane, of the Texture Unpacker pane and of the Import PSD pane. They are the fields,
// their pickers, the options, and the button that runs the work
#define R2D_SKELETONVIEW_TEXTURE_ROWS 3u
#define R2D_SKELETONVIEW_TEXTURE_ROW 3u
#define R2D_SKELETONVIEW_TEXTURE_BROWSE (R2D_SKELETONVIEW_TEXTURE_ROW + R2D_SKELETONVIEW_TEXTURE_ROWS)
#define R2D_SKELETONVIEW_TEXTURE_OPTION (R2D_SKELETONVIEW_TEXTURE_BROWSE + R2D_SKELETONVIEW_TEXTURE_ROWS)
#define R2D_SKELETONVIEW_TEXTURE_OPTIONS 5u
#define R2D_SKELETONVIEW_TEXTURE_RUN (R2D_SKELETONVIEW_TEXTURE_OPTION + R2D_SKELETONVIEW_TEXTURE_OPTIONS)
#define R2D_SKELETONVIEW_TEXTURE_PARTS (R2D_SKELETONVIEW_TEXTURE_RUN + 1u)
// from R2D_SKELETONVIEW_TAGS on, the name tag of the row of the tree whose index is the number less it
#define R2D_SKELETONVIEW_TAGS 0x1800000u
// the parts of the pane of the paste from R2D_SKELETONVIEW_PASTE: the ground, then World and Local
#define R2D_SKELETONVIEW_PASTE 0x1500000u
#define R2D_SKELETONVIEW_PASTE_WORLD 1u
#define R2D_SKELETONVIEW_PASTE_PARTS 3u
// the parts of the pane of the image resize from R2D_SKELETONVIEW_RESIZE: the ground, then Yes and No
#define R2D_SKELETONVIEW_RESIZE 0x1100000u
#define R2D_SKELETONVIEW_RESIZE_YES 1u
#define R2D_SKELETONVIEW_RESIZE_PARTS 3u

// the tabs of the foot, Dopesheet and Graph, and the words of the Graph, Frame and Auto. Then the curve buttons of the
// Graph, its preset buttons, its axes buttons with Snapping, its handle modes, and Store and Swap. Then the modes of
// Favor, the words after the lock, and the filters. Last come Shift and Offset, the clipboard buttons, Loop Start and
// End, and the fields of the bar of the Dopesheet
#define R2D_SKELETONVIEW_TABS 2u
#define R2D_SKELETONVIEW_PLOT_WORDS 2u
#define R2D_SKELETONVIEW_CURVE_WORDS 3u
#define R2D_SKELETONVIEW_PRESET_WORDS 6u
#define R2D_SKELETONVIEW_SNAP_WORDS 3u
#define R2D_SKELETONVIEW_HANDLE_WORDS 2u
#define R2D_SKELETONVIEW_STORE_WORDS 2u
#define R2D_SKELETONVIEW_FAVOR_WORDS 10u
#define R2D_SKELETONVIEW_LOCK_WORDS 3u
#define R2D_SKELETONVIEW_FILTER_WORDS 25u
#define R2D_SKELETONVIEW_SHIFT_WORDS 3u
#define R2D_SKELETONVIEW_CLIP_WORDS 4u
#define R2D_SKELETONVIEW_LOOP_WORDS 2u
#define R2D_SKELETONVIEW_FIELDS 3u
// From R2D_SKELETONVIEW_PROPERTIES on, the properties under the tree. A selected path has Edit Path, Closed and
// Constant Speed. The group Skins has New Skin, and the group Events New Event. A `slot` has New Skin Placeholder. The
// last word of a skin, of an attachment and of an animation is `Export`.
//
//
//
// From R2D_SKELETONVIEW_PATH_TOOLS on, the tools of Edit Path: New, Create and Delete. From R2D_SKELETONVIEW_MESH_TOOLS
// on, the words of Edit Mesh in the order of R2D_SKELETON_MESH_MODIFY. From R2D_SKELETONVIEW_MESH_TRACES on, the
// settings of Trace, and then Refresh
#define R2D_SKELETONVIEW_PROPERTIES 75u
#define R2D_SKELETONVIEW_PROPERTY_WORDS 9u
#define R2D_SKELETONVIEW_PATH_TOOLS 84u
#define R2D_SKELETONVIEW_PATH_TOOL_WORDS 3u
#define R2D_SKELETONVIEW_MESH_TOOLS 87u
#define R2D_SKELETONVIEW_MESH_TOOL_WORDS 11u
#define R2D_SKELETONVIEW_MESH_TRACES 98u
#define R2D_SKELETONVIEW_TRACE_PARTS 6u
_Static_assert((R2D_SKELETONVIEW_PROPERTIES + R2D_SKELETONVIEW_PROPERTY_WORDS <= R2D_SKELETONVIEW_PATH_TOOLS) &&
                   (R2D_SKELETONVIEW_PATH_TOOLS + R2D_SKELETONVIEW_PATH_TOOL_WORDS <= R2D_SKELETONVIEW_MESH_TOOLS) &&
                   (R2D_SKELETONVIEW_MESH_TOOLS + R2D_SKELETONVIEW_MESH_TOOL_WORDS <= R2D_SKELETONVIEW_MESH_TRACES) &&
                   (R2D_SKELETONVIEW_MESH_TRACES + R2D_SKELETONVIEW_TRACE_PARTS <= R2D_SKELETONVIEW_ROWS),
               "skeletonview.h: the properties and the tools of a path and of a mesh stand before the tree");
_Static_assert((R2D_SKELETONVIEW_WORD + R2D_SKELETONVIEW_WORDS <= R2D_SKELETONVIEW_MODE) &&
                   (R2D_SKELETONVIEW_MODE + R2D_SKELETONVIEW_MODES <= R2D_SKELETONVIEW_KEYING) &&
                   (R2D_SKELETONVIEW_KEYING + R2D_SKELETONVIEW_TOOLS <= R2D_SKELETONVIEW_AUTO) &&
                   (R2D_SKELETONVIEW_AUTO < R2D_SKELETONVIEW_POSING) &&
                   (R2D_SKELETONVIEW_POSING < R2D_SKELETONVIEW_VIEWPORT) &&
                   (R2D_SKELETONVIEW_CONTROL + R2D_SKELETONVIEW_CONTROLS <= R2D_SKELETONVIEW_TAB) &&
                   (R2D_SKELETONVIEW_TAB + R2D_SKELETONVIEW_TABS <= R2D_SKELETONVIEW_PLOTTING) &&
                   (R2D_SKELETONVIEW_PLOTTING + R2D_SKELETONVIEW_PLOT_WORDS <= R2D_SKELETONVIEW_CURVING) &&
                   (R2D_SKELETONVIEW_CURVING + R2D_SKELETONVIEW_CURVE_WORDS <= R2D_SKELETONVIEW_SHAPING) &&
                   (R2D_SKELETONVIEW_SHAPING + R2D_SKELETONVIEW_PRESET_WORDS <= R2D_SKELETONVIEW_SNAPPING) &&
                   (R2D_SKELETONVIEW_SNAPPING + R2D_SKELETONVIEW_SNAP_WORDS <= R2D_SKELETONVIEW_HANDLING) &&
                   (R2D_SKELETONVIEW_HANDLING + R2D_SKELETONVIEW_HANDLE_WORDS <= R2D_SKELETONVIEW_STORING) &&
                   (R2D_SKELETONVIEW_STORING + R2D_SKELETONVIEW_STORE_WORDS <= R2D_SKELETONVIEW_ROWS) &&
                   (R2D_SKELETONVIEW_FILTERING < R2D_SKELETONVIEW_SHIFTING) &&
                   (R2D_SKELETONVIEW_SHIFTING + R2D_SKELETONVIEW_SHIFT_WORDS <= R2D_SKELETONVIEW_CLIPPING) &&
                   (R2D_SKELETONVIEW_CLIPPING + R2D_SKELETONVIEW_CLIP_WORDS <= R2D_SKELETONVIEW_CURRENT) &&
                   (R2D_SKELETONVIEW_CURRENT < R2D_SKELETONVIEW_FIELD) &&
                   (R2D_SKELETONVIEW_FIELD + R2D_SKELETONVIEW_FIELDS <= R2D_SKELETONVIEW_LOOPING) &&
                   (R2D_SKELETONVIEW_LOOPING + R2D_SKELETONVIEW_LOOP_WORDS <= R2D_SKELETONVIEW_PROPERTIES),
               "the numbers of each part of the view stand apart");

// the skeleton editor's table of the work host
const WorkTable *r2d_skeletonview_work_table(void);
// 1 where the tree of `shown` draws its row `at` as a part of the selection. `lit` is the line of the cursor of the
// text from 1, 0 for none (skeletonview_draw.c)
int r2d_skeletonview_row_lit(const R2dSkeletonEditorShown *shown, unsigned int at, unsigned long long lit);

// A key pressed or released, or the end of the focus. The view keeps whether J and U are down, for the pan and the zoom
// of a drag. It keeps whether Alt is down for the brushes of the Weights tool, and the answer is 1 where the pane shows
// another brush (skeletonview_camera.c)
int r2d_skeletonview_camera_given(const Input *input);

// 1 while a press on a row of the tree that can begin a drag is down, or 0
int r2d_skeletonview_drag_held(void);
// 1 while a drag in the tree waits for its start or scrolls the tree, or 0. Then 1 where such a drag needs its last
// move again now, with the place of that move into `x_out` and `y_out` (skeletonview_tree_drag.c)
int r2d_skeletonview_drag_waits(void);
int r2d_skeletonview_drag_due(int *x_out, int *y_out);
// 1 while the rows of a list slide after a scroll, with Smooth scrolling, or 0. Then 1 where the slides need a new
// frame at the time `now_ms`, with the frame that ends them (skeletonview_slides.c)
int r2d_skeletonview_slides_move(void);
int r2d_skeletonview_slides_stepped(unsigned long long now_ms);

// The panels of the skeleton view beside the Scene in the mode `mode_`. The foot holds the Project and the Console
// (consoleview.h), and the Animation panel in animate mode
#define R2D_SKELETONVIEW_PANELS(mode_)                                                                                 \
    (R2D_PANEL_BIT(R2D_PANEL_HIERARCHY) | R2D_PANEL_BIT(R2D_PANEL_INSPECTOR) | R2D_FOOT_BIT(R2D_FOOT_PROJECT) |        \
     R2D_FOOT_BIT(R2D_FOOT_CONSOLE) |                                                                                  \
     (((mode_) == R2D_SKELETON_EDITOR_ANIMATE) ? R2D_FOOT_BIT(R2D_FOOT_ANIMATION) : 0u))

#endif
