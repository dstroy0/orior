// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// skeletonview.h: a .skeleton as its editor over the text, the work host's view of the CLI's skeleton editor
// (skeleton/skeleton_editor.h). Its layout and its words are those of Spine.
//
// The viewport fills the view on the well's ground. The frame on show stands in its middle, at the largest
// whole zoom that fits, GUI_SKELETONVIEW_ZOOM at most. Each bone lies over the frame as a line from its origin to its
// tip, in the link color. The bone whose statement holds the cursor of the text is in the signal color. A text that
// the read refuses shows its refusal in place of the frame.
//
// The main toolbar stands at the foot of the viewport: Rotate, Translate, Scale and Shear, then Local, Parent and
// World. The tool and the axes that it picks stand on the hover's ground.
//
// In animate mode a key button follows each tool, and Auto Key follows the axes. A key button is green where the lit
// bone has no key of its tool at the frame on show. It shows red where the bone has a key there. It is yellow where
// the bone has a change of the tool that no key holds. Auto Key stands on the hover's ground where it is on.
//
// The tree stands at the right, as tall as the view. Each row of it steps in by its depth. A group stands in the
// second text color, and the row whose statement holds the cursor of the text stands on the hover's ground. The wheel
// scrolls the rows of the tree.
//
// The mode switch, Setup and Animate, stands at the top left of the viewport, and its mode stands on the hover's
// ground. In animate mode the viewport shows the active animation at the frame on show. The Dopesheet stands at the
// foot, under the toolbar: the controls of the playback, then the frame on show and the name of the animation. A
// control that plays, and the loop where it is on, stand on the hover's ground.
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
// The tabs Dopesheet and Graph stand at the right of the controls, and the tab on show stands on the hover's ground.
// The Graph shows the curves of the record of the cursor in a plot, with Frame and Auto before its tab. A press on a
// dot shows or hides its curves. The wheel over the plot zooms it, and a press on its ruler shows its frame. A right
// drag of the plot pans it, and Alt with a right drag zooms each axis apart. A right press elsewhere opens the menu.
//
// A press on a key of the plot selects it, and Ctrl adds it or takes it out. A drag in empty room of the plot draws a
// box. A drag of the selected keys moves them in time and in value, and Shift frees the time from whole frames. A drag
// of a handle of a bezier moves the handle.
//
// The curve buttons Linear, Stepped and Bezier stand in a strip at the foot of the Graph. A press on one gives each
// selected key its curve. The curve that each selected key has stands on the hover's ground.
//
// The keys that edit a text do nothing over the view, and Escape stays over it. Each other key passes on, and thus
// undo takes back a drag. Open As Text gives the text back (skeletonview.c, skeletonview_draw.c)
#ifndef GUI_WINDOW_SKELETONVIEW_H
#define GUI_WINDOW_SKELETONVIEW_H
#include "../../../includes/window/work.h"

// The sizes in unscaled pixels: the toolbar's height, the padding, and the gap between two words. Then the reach of a
// press round a bone, and the largest zoom of the frame. Then the text size of the toolbar and the tree. Then the
// width of the tree, the height of its row, and the step of one depth. Then the side of an icon of the playback.
//
// The sizes of the Dopesheet follow: its height, the width of its names, and the side of a key. Last, the least room
// between two numbers of its ruler
#define GUI_SKELETONVIEW_BAR 32
#define GUI_SKELETONVIEW_PAD 8
#define GUI_SKELETONVIEW_GAP 6
#define GUI_SKELETONVIEW_GRIP 6
#define GUI_SKELETONVIEW_ZOOM 8
#define GUI_SKELETONVIEW_TEXT_SIZE 12u
#define GUI_SKELETONVIEW_TREE 240
#define GUI_SKELETONVIEW_ROW 22
#define GUI_SKELETONVIEW_INDENT 14
#define GUI_SKELETONVIEW_ICON 16u
#define GUI_SKELETONVIEW_SHEET_HEIGHT 200
#define GUI_SKELETONVIEW_NAMES_WIDTH 160
#define GUI_SKELETONVIEW_KEY 8
#define GUI_SKELETONVIEW_TICKS 40
#define GUI_SKELETONVIEW_FAVOR_WIDTH 120

// the words of the toolbar: the tools, then the axes. Then the words of the mode switch, and the controls of the
// playback
#define GUI_SKELETONVIEW_TOOLS 4u
#define GUI_SKELETONVIEW_WORDS 7u
#define GUI_SKELETONVIEW_MODES 2u
#define GUI_SKELETONVIEW_CONTROLS 7u

// What a press is on: from GUI_SKELETONVIEW_WORD on, the word whose index is the number less GUI_SKELETONVIEW_WORD.
// From GUI_SKELETONVIEW_MODE on, the word of the mode switch. From GUI_SKELETONVIEW_KEYING on, the key button of the
// tool whose index is the number less GUI_SKELETONVIEW_KEYING. Then come Auto Key and the viewport.
//
// From GUI_SKELETONVIEW_CONTROL on, the control of the playback. From GUI_SKELETONVIEW_TAB on, the tab of the foot, and
// from GUI_SKELETONVIEW_PLOTTING on, Frame and Auto. From GUI_SKELETONVIEW_CURVING on, the curve buttons of the Graph,
// in the order of REDDO2D_CURVE_*. From GUI_SKELETONVIEW_SHAPING on, its preset buttons, in the order of
// REDDO2D_DOPESHEET_AUTOMATIC and on.
//
// From GUI_SKELETONVIEW_SNAPPING on, the axes buttons Left/right and Up/down, then Snapping. From
// GUI_SKELETONVIEW_HANDLING on, the handle modes Value and Shape, then Store and Swap from GUI_SKELETONVIEW_STORING
// on. From GUI_SKELETONVIEW_SHIFTING on, Shift and Offset of the Dopesheet, and from GUI_SKELETONVIEW_CLIPPING on, its
// clipboard buttons. GUI_SKELETONVIEW_CURRENT is its Current. From GUI_SKELETONVIEW_FIELD on, the fields of
// CLI_SKELETON_FIELD_*, and from GUI_SKELETONVIEW_LOOPING on, Loop Start and End. From GUI_SKELETONVIEW_ROWS on, the
// row of the tree whose index is the number less GUI_SKELETONVIEW_ROWS.
//
// GUI_SKELETONVIEW_SHEET is the empty room of the Dopesheet, and GUI_SKELETONVIEW_RULER is its ruler. From
// GUI_SKELETONVIEW_NAMES on, the name of the row of the Dopesheet whose index is the number less
// GUI_SKELETONVIEW_NAMES. From GUI_SKELETONVIEW_MARKS on, the mark that expands that row. Then, from
// GUI_SKELETONVIEW_KEYS on, the key of the Dopesheet whose index is the number less GUI_SKELETONVIEW_KEYS.
//
// The Graph follows. From GUI_SKELETONVIEW_DOTS on, the dot of the row of the Graph whose index is the number less
// GUI_SKELETONVIEW_DOTS. From GUI_SKELETONVIEW_CURVES on, the name of that row. Then come the plot and its ruler, and
// the left and the right edge of the box of the selected keys from GUI_SKELETONVIEW_PLOT_EDGES on. Then,
// from GUI_SKELETONVIEW_PLOT_KEYS on, the key of the plot whose index is the number less GUI_SKELETONVIEW_PLOT_KEYS.
// Last, from GUI_SKELETONVIEW_PLOT_HANDLES on, two numbers for each key: its handle out, then its handle in
#define GUI_SKELETONVIEW_WORD 1u
#define GUI_SKELETONVIEW_MODE 8u
#define GUI_SKELETONVIEW_KEYING 10u
#define GUI_SKELETONVIEW_AUTO 14u
// the word of the Pose tool, before the words of the toolbar
#define GUI_SKELETONVIEW_POSING 15u
#define GUI_SKELETONVIEW_VIEWPORT 16u
#define GUI_SKELETONVIEW_CONTROL 17u
#define GUI_SKELETONVIEW_TAB 24u
#define GUI_SKELETONVIEW_PLOTTING 26u
#define GUI_SKELETONVIEW_CURVING 28u
#define GUI_SKELETONVIEW_SHAPING 31u
#define GUI_SKELETONVIEW_SNAPPING 37u
#define GUI_SKELETONVIEW_HANDLING 40u
#define GUI_SKELETONVIEW_STORING 42u
#define GUI_SKELETONVIEW_FAVORING 44u
#define GUI_SKELETONVIEW_LOCKING 47u
#define GUI_SKELETONVIEW_FILTERING 51u
#define GUI_SKELETONVIEW_SHIFTING 52u
#define GUI_SKELETONVIEW_CLIPPING 56u
#define GUI_SKELETONVIEW_CURRENT 60u
#define GUI_SKELETONVIEW_FIELD 61u
#define GUI_SKELETONVIEW_LOOPING 64u
#define GUI_SKELETONVIEW_ROWS 96u
#define GUI_SKELETONVIEW_SHEET 0x100000u
#define GUI_SKELETONVIEW_RULER 0x100001u
#define GUI_SKELETONVIEW_NAMES 0x200000u
#define GUI_SKELETONVIEW_MARKS 0x300000u
#define GUI_SKELETONVIEW_KEYS 0x400000u
#define GUI_SKELETONVIEW_DOTS 0x500000u
#define GUI_SKELETONVIEW_CURVES 0x600000u
#define GUI_SKELETONVIEW_PLOT 0x700000u
#define GUI_SKELETONVIEW_PLOT_RULER 0x700001u
#define GUI_SKELETONVIEW_PLOT_EDGES 0x700002u
#define GUI_SKELETONVIEW_PLOT_BEFORE 0x700004u
#define GUI_SKELETONVIEW_PLOT_KEYS 0x800000u
#define GUI_SKELETONVIEW_PLOT_HANDLES 0x900000u
#define GUI_SKELETONVIEW_FILTER 0xa00000u
// the edges of the kept boxes of the Dopesheet, 2 for each box, the left one first
#define GUI_SKELETONVIEW_BOX_EDGES 0xb00000u
// The parts of the floating Preview from GUI_SKELETONVIEW_PREVIEW: the ground, the title, the close mark and the
// frame. Then come the track buttons, the sliders Speed, Mix and Alpha, and the switches Repeat, Hold Previous and
// Additive. Last come the rows of the list of animations on show
#define GUI_SKELETONVIEW_PREVIEW 0xc00000u
#define GUI_SKELETONVIEW_PREVIEW_FRAME 3u
#define GUI_SKELETONVIEW_PREVIEW_TRACKS 4u
#define GUI_SKELETONVIEW_PREVIEW_TRACK_COUNT 15u
#define GUI_SKELETONVIEW_PREVIEW_SLIDERS (GUI_SKELETONVIEW_PREVIEW_TRACKS + GUI_SKELETONVIEW_PREVIEW_TRACK_COUNT)
#define GUI_SKELETONVIEW_PREVIEW_SWITCHES (GUI_SKELETONVIEW_PREVIEW_SLIDERS + 3u)
#define GUI_SKELETONVIEW_PREVIEW_LIST (GUI_SKELETONVIEW_PREVIEW_SWITCHES + 3u)
#define GUI_SKELETONVIEW_PREVIEW_ROWS 8u
#define GUI_SKELETONVIEW_PREVIEW_PARTS (GUI_SKELETONVIEW_PREVIEW_LIST + GUI_SKELETONVIEW_PREVIEW_ROWS)
// From GUI_SKELETONVIEW_ROW_BUTTONS on, the button at the right of the row of the tree whose index is the number less
// GUI_SKELETONVIEW_ROW_BUTTONS. That is the key button of the deform of a path, or the visibility dot of a skin
#define GUI_SKELETONVIEW_ROW_BUTTONS 0xd00000u

// the tabs of the foot, Dopesheet and Graph, and the words of the Graph, Frame and Auto. Then the curve buttons of the
// Graph, its preset buttons, its axes buttons with Snapping, its handle modes, and Store and Swap. Then the modes of
// Favor, the words after the lock, and the filters. Last come Shift and Offset, the clipboard buttons, Loop Start and
// End, and the fields of the bar of the Dopesheet
#define GUI_SKELETONVIEW_TABS 2u
#define GUI_SKELETONVIEW_PLOT_WORDS 2u
#define GUI_SKELETONVIEW_CURVE_WORDS 3u
#define GUI_SKELETONVIEW_PRESET_WORDS 6u
#define GUI_SKELETONVIEW_SNAP_WORDS 3u
#define GUI_SKELETONVIEW_HANDLE_WORDS 2u
#define GUI_SKELETONVIEW_STORE_WORDS 2u
#define GUI_SKELETONVIEW_FAVOR_WORDS 10u
#define GUI_SKELETONVIEW_LOCK_WORDS 3u
#define GUI_SKELETONVIEW_FILTER_WORDS 24u
#define GUI_SKELETONVIEW_SHIFT_WORDS 3u
#define GUI_SKELETONVIEW_CLIP_WORDS 4u
#define GUI_SKELETONVIEW_LOOP_WORDS 2u
#define GUI_SKELETONVIEW_FIELDS 3u
// The parts of the floating Preferences from GUI_SKELETONVIEW_PREFERENCES: the ground, the title, the close mark, and
// each setting of the Dopesheet
#define GUI_SKELETONVIEW_PREFERENCES 66u
#define GUI_SKELETONVIEW_PREFERENCE_ROWS 3u
#define GUI_SKELETONVIEW_PREFERENCE_PARTS (3u + GUI_SKELETONVIEW_PREFERENCE_ROWS)
// From GUI_SKELETONVIEW_PROPERTIES on, the properties under the tree. They are Edit Path, Closed and Constant Speed of
// the selected path, New Skin of the group Skins, or New Skin Placeholder of a `slot`. From GUI_SKELETONVIEW_PATH_TOOLS
// on, the tools of Edit Path: New, Create and Delete
#define GUI_SKELETONVIEW_PROPERTIES 72u
#define GUI_SKELETONVIEW_PROPERTY_WORDS 3u
#define GUI_SKELETONVIEW_PATH_TOOLS 75u
#define GUI_SKELETONVIEW_PATH_TOOL_WORDS 3u
_Static_assert((GUI_SKELETONVIEW_PREFERENCES + GUI_SKELETONVIEW_PREFERENCE_PARTS <= GUI_SKELETONVIEW_PROPERTIES) &&
                   (GUI_SKELETONVIEW_PROPERTIES + GUI_SKELETONVIEW_PROPERTY_WORDS <= GUI_SKELETONVIEW_PATH_TOOLS) &&
                   (GUI_SKELETONVIEW_PATH_TOOLS + GUI_SKELETONVIEW_PATH_TOOL_WORDS <= GUI_SKELETONVIEW_ROWS),
               "skeletonview.h: the properties and the tools of a path stand between the Preferences and the tree");
_Static_assert((GUI_SKELETONVIEW_WORD + GUI_SKELETONVIEW_WORDS <= GUI_SKELETONVIEW_MODE) &&
                   (GUI_SKELETONVIEW_MODE + GUI_SKELETONVIEW_MODES <= GUI_SKELETONVIEW_KEYING) &&
                   (GUI_SKELETONVIEW_KEYING + GUI_SKELETONVIEW_TOOLS <= GUI_SKELETONVIEW_AUTO) &&
                   (GUI_SKELETONVIEW_AUTO < GUI_SKELETONVIEW_POSING) &&
                   (GUI_SKELETONVIEW_POSING < GUI_SKELETONVIEW_VIEWPORT) &&
                   (GUI_SKELETONVIEW_CONTROL + GUI_SKELETONVIEW_CONTROLS <= GUI_SKELETONVIEW_TAB) &&
                   (GUI_SKELETONVIEW_TAB + GUI_SKELETONVIEW_TABS <= GUI_SKELETONVIEW_PLOTTING) &&
                   (GUI_SKELETONVIEW_PLOTTING + GUI_SKELETONVIEW_PLOT_WORDS <= GUI_SKELETONVIEW_CURVING) &&
                   (GUI_SKELETONVIEW_CURVING + GUI_SKELETONVIEW_CURVE_WORDS <= GUI_SKELETONVIEW_SHAPING) &&
                   (GUI_SKELETONVIEW_SHAPING + GUI_SKELETONVIEW_PRESET_WORDS <= GUI_SKELETONVIEW_SNAPPING) &&
                   (GUI_SKELETONVIEW_SNAPPING + GUI_SKELETONVIEW_SNAP_WORDS <= GUI_SKELETONVIEW_HANDLING) &&
                   (GUI_SKELETONVIEW_HANDLING + GUI_SKELETONVIEW_HANDLE_WORDS <= GUI_SKELETONVIEW_STORING) &&
                   (GUI_SKELETONVIEW_STORING + GUI_SKELETONVIEW_STORE_WORDS <= GUI_SKELETONVIEW_ROWS) &&
                   (GUI_SKELETONVIEW_FILTERING < GUI_SKELETONVIEW_SHIFTING) &&
                   (GUI_SKELETONVIEW_SHIFTING + GUI_SKELETONVIEW_SHIFT_WORDS <= GUI_SKELETONVIEW_CLIPPING) &&
                   (GUI_SKELETONVIEW_CLIPPING + GUI_SKELETONVIEW_CLIP_WORDS <= GUI_SKELETONVIEW_CURRENT) &&
                   (GUI_SKELETONVIEW_CURRENT < GUI_SKELETONVIEW_FIELD) &&
                   (GUI_SKELETONVIEW_FIELD + GUI_SKELETONVIEW_FIELDS <= GUI_SKELETONVIEW_LOOPING) &&
                   (GUI_SKELETONVIEW_LOOPING + GUI_SKELETONVIEW_LOOP_WORDS <= GUI_SKELETONVIEW_PREFERENCES) &&
                   (GUI_SKELETONVIEW_PREFERENCES + GUI_SKELETONVIEW_PREFERENCE_PARTS <= GUI_SKELETONVIEW_ROWS),
               "the numbers of each part of the view stand apart");

// the skeleton editor's table of the work host
extern const WorkTable gui_skeletonview_table;

#endif
