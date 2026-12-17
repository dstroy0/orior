// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// changes.h: the Commit tool's side pane table, the Changes. It has a row for each file that differs from the last
// commit, read where the git module lists them (code/git.h). A row holds a box lit while the next commit takes the
// file, and the file's mark. Also its name in its state's color, its folder quieter after it, and its state's character
// at the right.
//
// A press on a row's box leaves the file out, or takes it again. A press on its arrow opens the file's changes under
// it. That gives a row for each change with the lines it covers. Under it is a row for each line of it with its sign,
// each with a box of its own. Thus the next commit takes the file in part. A press elsewhere on the row opens the file.
//
// Over the rows is the pane's head. It holds the bar: the tree read again, the taken files rolled back on a second
// press, and the branch pulled and pushed. With the bar go how many commits it is behind and ahead. Then a box that
// takes or leaves every file, beside how many go in. Then the box for the commit's message, which takes the keys, then
// Commit and Commit and Push, and git's refusal under them.
//
// This file draws the changed file's row once for every pane that lists files with their states (changes.c).
#ifndef GUI_WINDOW_CHANGES_H
#define GUI_WINDOW_CHANGES_H
#include "pane.h"

typedef struct GuiChangesFileCfg GuiChangesFileCfg;

// the sizes in unscaled pixels: the gap before the state character, the state character's text size, and the taken
// box's side and its corners' radius. Also the gap after it, the bar's tool side, its icon's side, and the gap between
// tools. Then the width of a count after a tool and its text size, and the taken count's text size. Last, the refusal's
// row and its text size
#define GUI_CHANGES_GAP 8
#define GUI_CHANGES_STATE_SIZE 11u
#define GUI_CHANGES_BOX 11
#define GUI_CHANGES_BOX_RADIUS 2
#define GUI_CHANGES_BOX_GAP 6
#define GUI_CHANGES_TOOL 20
#define GUI_CHANGES_TOOL_ICON 14
#define GUI_CHANGES_TOOL_GAP 4
#define GUI_CHANGES_COUNT 16
#define GUI_CHANGES_COUNT_SIZE 11u
#define GUI_CHANGES_TAKEN_SIZE 12u
#define GUI_CHANGES_REPORT 20
#define GUI_CHANGES_REPORT_SIZE 12u
// a change's and a line's row text size, and the max units of a line the row shows with the bytes they may take
#define GUI_CHANGES_LINE_SIZE 12u
#define GUI_CHANGES_LINE_UNITS 256ULL
#define GUI_CHANGES_LINE_BYTES 769u

// the color of a `state` character: a changed file in the third mark's, and one added or not yet tracked in the
// second's. One gone is in the first's, and any other is in the text's quieter color
GuiColor gui_changes_state_color(const GuiChangesFileCfg *args);
// a changed file drawn in the pane's row from x. Its state character is at the row's right padding, in the state's
// color, bold in the code face. Before it goes the file, through the explorer's file drawing: its name in `color`, and
// its folder, `folder_length` bytes of `path`, quieter. Both stop before the character and at `clip`. The call returns
// the x after the name and folder
float gui_changes_file_draw(const GuiChangesFileCfg *args);
struct GuiChangesFileCfg
{
    const GuiPaneCfg *pane;
    int x;
    const char *path;
    const char *name;
    unsigned long long name_length;
    unsigned long long folder_length;
    char state;
    GuiColor color;
    GuiRect clip;
};

typedef struct
{
    GuiColor (*state_color)(const GuiChangesFileCfg *args);
    float (*file_draw)(const GuiChangesFileCfg *args);
} GuiChangesFileNs;
EMBED_TABLE_LAYOUT(GuiChangesFileNs, state_color, file_draw);
EMBED_TABLE_STORAGE GuiChangesFileNs gui_changes_file EMBED_UNUSED = {
    .state_color = gui_changes_state_color,
    .file_draw = gui_changes_file_draw,
};

// The command of the Changes pane that the catalog names `name`, run in the tree at `root`. A commit saves every view
// first with `save_all`, and a roll back reads each open view of its files again with `file_reread`. Both take
// `context`. Returns 1, or 0 where `name` is no command of the pane
int gui_changes_command_run(const GuiPaneCfg *args);
// the ID of the command that the pane's tool `which` runs, empty where the tool runs no command
const char *gui_changes_command(const GuiPaneCfg *args);

typedef struct
{
    int (*run)(const GuiPaneCfg *args);
    const char *(*command)(const GuiPaneCfg *args);
} GuiChangesCommandNs;
EMBED_TABLE_LAYOUT(GuiChangesCommandNs, run, command);
EMBED_TABLE_STORAGE GuiChangesCommandNs gui_changes_command_table EMBED_UNUSED = {
    .run = gui_changes_command_run,
    .command = gui_changes_command,
};

// the Commit tool's pane table
extern const GuiPaneTable gui_changes_table;

#endif
