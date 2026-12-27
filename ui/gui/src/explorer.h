// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// explorer.h: the explorer's side pane table: the pane of the tree's files, headed by the tree's name. Its rows are the
// folders and files, a folder at a time as the reader opens each. The call reads them where the explorer's listing is
// (editor/files.h). A row is a line down from each folder above it, the folder's arrow, the folder's icon or the file's
// mark, and the name. A pressed folder's row opens or closes it, and a file's opens the file. The call also reads here
// the mark of a file's name, which the other panes draw before a file (explorer.c)
#ifndef GUI_WINDOW_EXPLORER_H
#define GUI_WINDOW_EXPLORER_H
#include "../../../includes/window/file_rows.h"
#include "../../cli/src/command_line/themes.h"
#include "../../cli/src/editor/files.h"
#include "embed_dispatch_layout.h"
#include "pane.h"

typedef struct GuiExplorerFileCfg GuiExplorerFileCfg;

// a file drawn in the pane's row from x: its mark centered in the icon's box in the mark's color. Its name goes after
// the icon's gap in `color`. Where `folder_length` is not 0, its folder goes after the where gap in the quieter color
// at the where size. The call cuts each to `clip`. The x after what the call drew
float gui_explorer_file_draw(const GuiExplorerFileCfg *args);
struct GuiExplorerFileCfg
{
    const GuiPaneCfg *pane;
    int x;
    const char *name;
    unsigned long long length;
    const char *folder;
    unsigned long long folder_length;
    Color color;
    Rect clip;
};

typedef struct
{
    float (*file_draw)(const GuiExplorerFileCfg *args);
} GuiExplorerFileNs;
EMBED_TABLE_LAYOUT(GuiExplorerFileNs, file_draw);
EMBED_TABLE_STORAGE GuiExplorerFileNs gui_explorer_file EMBED_UNUSED = {
    .file_draw = gui_explorer_file_draw,
};

// the explorer's pane table
const GuiPaneTable *gui_explorer_pane_table(void);

// the theme whose icons the marks consult first, EMBED_NULL for none; it stays until the next call
typedef struct
{
    const CliTheme *theme_read;
} GuiExplorerThemeCfg;
void gui_explorer_theme_set(const GuiExplorerThemeCfg *args);

typedef struct
{
    void (*set)(const GuiExplorerThemeCfg *args);
} GuiExplorerThemeNs;
EMBED_TABLE_LAYOUT(GuiExplorerThemeNs, set);
EMBED_TABLE_STORAGE GuiExplorerThemeNs gui_explorer_theme EMBED_UNUSED = {
    .set = gui_explorer_theme_set,
};

#endif
