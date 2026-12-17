// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// git.h: the Git tool's side pane table, the graph as the Git pane lists it (code/git.h). Under the pane's head is the
// choice of repository, where the tree has more than one, and a press chooses the next. Then a field for the query,
// which searches the whole history.
//
// Then comes the branch's row, with its name and the commits counted. A row for each commit holds its columns' strokes
// and its dot. It also holds the branches and tags at it in pills, with HEAD's in signal and a tag's in the third mark.
// Last come its subject, its author where authors show, and its day. Under an open commit is a row for each file that
// it changed, with its mark, name, folder and state character. Or there is the notice that it changed none under the
// tree.
//
// A press on the field takes the keys, and a press elsewhere or Escape lets them go. A press on a commit's row opens or
// closes its files. A press on a file's row opens the file (gui_git.c).
#ifndef GUI_WINDOW_GIT_H
#define GUI_WINDOW_GIT_H
#include "pane.h"

// the sizes in unscaled pixels: a column of the graph, the commit row's left padding, the gap between its parts, and
// the row's right padding. Also the branch row, its padding and the gap between its parts. Then a name's padding, its
// least and max widths, its height and its corners' radius. Then the author's max width, the notice's padding, and the
// text sizes of a name, of the author and the day, and of the notice. Then the strokes' width, the dot's radius and a
// merge's dot's. Last, the segments that a stroke that changes column takes
#define GUI_GIT_LANE 12
#define GUI_GIT_PAD 5
#define GUI_GIT_RIGHT_PAD 10
#define GUI_GIT_BRANCH_ROW 24
#define GUI_GIT_BRANCH_PAD 10
#define GUI_GIT_BRANCH_GAP 6
#define GUI_GIT_REF_PAD 5
#define GUI_GIT_REF_MIN 48
#define GUI_GIT_REF_MAX 144
#define GUI_GIT_REF_HEIGHT 16
#define GUI_GIT_REF_RADIUS 4
#define GUI_GIT_AUTHOR_MAX 112
#define GUI_GIT_NONE_PAD 32
#define GUI_GIT_REF_SIZE 11u
#define GUI_GIT_SMALL_SIZE 11u
#define GUI_GIT_NONE_SIZE 12u
#define GUI_GIT_STROKE_F32 1.5f
#define GUI_GIT_DOT_F32 3.5f
#define GUI_GIT_MERGE_DOT_F32 3.0f
#define GUI_GIT_CURVE_STEPS 6u

// The command of the Git pane that the catalog names `name`: the choice moves on to the next repository of the tree
// at `root`. Returns 1, or 0 where `name` is no command of the pane
int gui_git_command_run(const GuiPaneCfg *args);

typedef struct
{
    int (*run)(const GuiPaneCfg *args);
} GuiGitCommandNs;
EMBED_TABLE_LAYOUT(GuiGitCommandNs, run);
EMBED_TABLE_STORAGE GuiGitCommandNs gui_git_command_table EMBED_UNUSED = {
    .run = gui_git_command_run,
};

// the Git tool's pane table
extern const GuiPaneTable gui_git_table;

#endif
