// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// skeletonview.h: a .skeleton as its editor over the text, the work host's view of the CLI's skeleton editor
// (skeleton/skeleton_editor.h). Its layout and its words are those of Spine.
//
// The viewport fills the view on the well's ground. The frame of the setup pose stands in its middle, at the largest
// whole zoom that fits, GUI_SKELETONVIEW_ZOOM at most. Each bone lies over the frame as a line from its origin to its
// tip, in the link color. The bone whose statement holds the cursor of the text is in the signal color. A text that
// the read refuses shows its refusal in place of the frame.
//
// The main toolbar stands at the foot of the viewport: Rotate, Translate, Scale and Shear, then Local, Parent and
// World. The tool and the axes that it picks stand on the hover's ground.
//
// The tree stands at the right, as tall as the view. Each row of it steps in by its depth. A group stands in the
// second text color, and the row whose statement holds the cursor of the text stands on the hover's ground. The wheel
// scrolls the rows of the tree.
//
// A press on a word picks it. A press on a bone or on a row of the tree selects it: the cursor of the text goes to its
// statement. A drag of the bone moves it by the tool in the axes, and its statement takes the new values. The keys
// that edit a text do nothing over the view, and Escape stays over it. Each other key passes on, and thus undo takes
// back a drag. Open As Text gives the text back (skeletonview.c)
#ifndef GUI_WINDOW_SKELETONVIEW_H
#define GUI_WINDOW_SKELETONVIEW_H
#include "../../../includes/window/work.h"

// The sizes in unscaled pixels: the toolbar's height, the padding, and the gap between two words. Then the reach of a
// press round a bone, and the largest zoom of the frame. Then the text size of the toolbar and the tree. Last, the
// width of the tree, the height of its row, and the step of one depth
#define GUI_SKELETONVIEW_BAR 32
#define GUI_SKELETONVIEW_PAD 8
#define GUI_SKELETONVIEW_GAP 6
#define GUI_SKELETONVIEW_GRIP 6
#define GUI_SKELETONVIEW_ZOOM 8
#define GUI_SKELETONVIEW_TEXT_SIZE 12u
#define GUI_SKELETONVIEW_TREE 240
#define GUI_SKELETONVIEW_ROW 22
#define GUI_SKELETONVIEW_INDENT 14

// the words of the toolbar: the tools, then the axes
#define GUI_SKELETONVIEW_TOOLS 4u
#define GUI_SKELETONVIEW_WORDS 7u

// What a press is on: from GUI_SKELETONVIEW_WORD on, the word whose index is the number less GUI_SKELETONVIEW_WORD.
// Then the viewport. Last, from GUI_SKELETONVIEW_ROWS on, the row of the tree whose index is the number less
// GUI_SKELETONVIEW_ROWS
#define GUI_SKELETONVIEW_WORD 1u
#define GUI_SKELETONVIEW_VIEWPORT 16u
#define GUI_SKELETONVIEW_ROWS 32u

// the skeleton editor's table of the work host
extern const GuiWorkTable gui_skeletonview_table;

#endif
