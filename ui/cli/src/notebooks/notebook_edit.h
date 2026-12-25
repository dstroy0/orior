// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// notebook_edit.h: the edits to the cells of an open notebook (notebook_edit.c). One cell at a time has an editor's
// view on its document. The view opens as the cell takes the keys and closes as the cell lets them go, and every input
// goes to the view. The cell's rows follow its lines, and the notebook takes its own keys before the view sees them.
// Also the calls that add, retype, move, clear and delete cells. Also the menu of a cell, made of the menus' own rows,
// with the commands that its rows run
#ifndef NOTEBOOK_EDIT_H
#define NOTEBOOK_EDIT_H
#include "../../../../includes/develop/editor/view.h"
#include "../../../../includes/program/command_line/command_line_base.h"
#include "embed_dispatch_layout.h"

typedef struct CliNotebookEditFocusCfg CliNotebookEditFocusCfg;
typedef struct CliNotebookEditKeyCfg CliNotebookEditKeyCfg;
typedef struct CliNotebookEditCellCfg CliNotebookEditCellCfg;
typedef struct CliNotebookEditMenuCfg CliNotebookEditMenuCfg;

// the columns that the view of the cell under edit lays its rows out to
#define CLI_NOTEBOOK_EDIT_COLUMNS 1024u

// the keys passed to the cell `cell` of the notebook under `key`. The cell that had them lets them go first. A view
// opens on the cell's document, sized to its lines and one more, with its cursor at `line` and `column`: 1, or 0 with
// why written
int cli_notebook_cell_focus(const CliNotebookEditFocusCfg *args);
// the keys let go by the cell that has them. Its view closes, and its rows follow its lines
void cli_notebook_cell_blur(const CliNotebookEditFocusCfg *args);
// the input `input` passed to the view of the cell that has the keys. The rows of the cell and the rows after it follow
// a change in its lines. The call marks the cell edited, and marks the notebook changed where its text changed: 1, or 0
// where no cell has the keys
int cli_notebook_cell_input(const CliNotebookEditFocusCfg *args);
// the key `word` pressed while a cell of the notebook under `key` has the keys. Shift+Enter runs the cell and gives the
// keys to the next cell, and at the last cell it lets them go. Ctrl+Enter and Meta+Enter run the cell, and the keys
// stay on it. Escape lets them go: 1 where the key was the notebook's, before the view sees it
int cli_notebook_cell_key(const CliNotebookEditKeyCfg *args);
// a cell of `type` added after the cell `cell`, or at the end where `cell` is CLI_NOTEBOOK_NONE, and the keys passed to
// it. The call gives 1, or 0 where no such cell is or the cells cannot meet it. It marks the notebook changed where it
// changed
int cli_notebook_cell_add(const CliNotebookEditCellCfg *args);
// the cell `cell` changed from code to markdown or back, with its outputs cleared: 1, or 0 where no such cell is or the
// cells cannot meet it. The call marks the notebook changed where it changed
int cli_notebook_cell_retype(const CliNotebookEditCellCfg *args);
// the cell `cell` moved by `by`, one up or one down: 1, or 0 where no such cell is or the cells cannot meet it. The
// call marks the notebook changed where it changed
int cli_notebook_cell_move(const CliNotebookEditCellCfg *args);
// the outputs of the cell `cell` cleared: 1, or 0 where no such cell is or the cells cannot meet it. The call marks the
// notebook changed where it changed
int cli_notebook_cell_outputs_clear(const CliNotebookEditCellCfg *args);
// the cell `cell` deleted. The code keeps a cell that ran among the cells gone, for the cells that are on it. The call
// gives 1, or 0 where no such cell is or the cells cannot meet it. It marks the notebook changed where it changed
int cli_notebook_cell_remove(const CliNotebookEditCellCfg *args);
// the menu of the cell `cell`, made of the menus' own rows: 1, or 0 where no such cell is. Its rows hold Run and Debug,
// which waits on the debugger. Then Change to Markdown or Change to Code, Move Up, Move Down, Clear Outputs and Delete.
// The menu refuses Move Up and Move Down each at its own end
int cli_notebook_cell_menu(const CliNotebookEditMenuCfg *args);
// the command `word` of a row run on the cell `cell`, or on the cell that the menu was for where `cell` is
// CLI_NOTEBOOK_NONE. The command notebook-show-all shows the output `output` whole: 1 where the word was the notebook's
int cli_notebook_cell_command(const CliNotebookEditMenuCfg *args);
// whether `menu_word` is a command of a cell, one that cli_notebook_cell_command runs
int cli_notebook_cell_named(const CliNotebookEditMenuCfg *args);

struct CliNotebookEditFocusCfg
{
    const char *key;
    unsigned int cell;
    unsigned long long line;
    unsigned long long column;
    const ViewInput *input;
    VerbaLinea *err_msg;
};

struct CliNotebookEditKeyCfg
{
    const char *key;
    const char *pressed;
};

struct CliNotebookEditCellCfg
{
    const char *key;
    unsigned int cell;
    unsigned int type;
    int by;
};

struct CliNotebookEditMenuCfg
{
    const char *key;
    unsigned int cell;
    unsigned int output;
    const char *menu_word;
};

typedef struct
{
    int (*focus)(const CliNotebookEditFocusCfg *args);
    void (*blur)(const CliNotebookEditFocusCfg *args);
    int (*input)(const CliNotebookEditFocusCfg *args);
} CliNotebookEditFocusNs;
EMBED_TABLE_LAYOUT(CliNotebookEditFocusNs, focus, blur, input);
EMBED_TABLE_STORAGE CliNotebookEditFocusNs cli_notebook_edit_focus EMBED_UNUSED = {
    .focus = cli_notebook_cell_focus,
    .blur = cli_notebook_cell_blur,
    .input = cli_notebook_cell_input,
};

typedef struct
{
    int (*key)(const CliNotebookEditKeyCfg *args);
} CliNotebookEditKeyNs;
EMBED_TABLE_LAYOUT(CliNotebookEditKeyNs, key);
EMBED_TABLE_STORAGE CliNotebookEditKeyNs cli_notebook_edit_key EMBED_UNUSED = {
    .key = cli_notebook_cell_key,
};

typedef struct
{
    int (*add)(const CliNotebookEditCellCfg *args);
    int (*retype)(const CliNotebookEditCellCfg *args);
    int (*move)(const CliNotebookEditCellCfg *args);
    int (*outputs_clear)(const CliNotebookEditCellCfg *args);
    int (*remove)(const CliNotebookEditCellCfg *args);
} CliNotebookEditCellNs;
EMBED_TABLE_LAYOUT(CliNotebookEditCellNs, add, retype, move, outputs_clear, remove);
EMBED_TABLE_STORAGE CliNotebookEditCellNs cli_notebook_edit_cell EMBED_UNUSED = {
    .add = cli_notebook_cell_add,
    .retype = cli_notebook_cell_retype,
    .move = cli_notebook_cell_move,
    .outputs_clear = cli_notebook_cell_outputs_clear,
    .remove = cli_notebook_cell_remove,
};

typedef struct
{
    int (*menu)(const CliNotebookEditMenuCfg *args);
    int (*command)(const CliNotebookEditMenuCfg *args);
    int (*named)(const CliNotebookEditMenuCfg *args);
} CliNotebookEditMenuNs;
EMBED_TABLE_LAYOUT(CliNotebookEditMenuNs, menu, command, named);
EMBED_TABLE_STORAGE CliNotebookEditMenuNs cli_notebook_edit_menu EMBED_UNUSED = {
    .menu = cli_notebook_cell_menu,
    .command = cli_notebook_cell_command,
    .named = cli_notebook_cell_named,
};

#endif
