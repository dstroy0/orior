// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// r2d_project.h: the folders and the files of the project of r2d as rows. The rows are the entries of the top folder,
// folders first and then by name. The entries of an open folder come after it, one step deeper (r2d_project.c)
#ifndef R2D_PROJECT_H
#define R2D_PROJECT_H
#include "../../includes/program/command_line/command_line_base.h"
#include "embed_dispatch_layout.h"

typedef struct R2dProjectCfg R2dProjectCfg;

// the most folders that are open at one time
#define R2D_PROJECT_OPEN 256u

// A row. It holds the path from the top folder, the place of the name in it, and the depth. Then it holds whether the
// row is a folder, and whether the folder is open
typedef struct
{
    char path[PATH_MAX_LEN];
    unsigned int name_at;
    unsigned int depth;
    int dir;
    int open;
} R2dProjectRow;

// the folder `root` as the top folder of the project, with every other folder closed
void r2d_project_begun(const R2dProjectCfg *args);
// the count of the rows
unsigned int r2d_project_rows(const R2dProjectCfg *args);
// the row `at` into `row_out`. 1, or 0 past the rows
int r2d_project_row(const R2dProjectCfg *args);
// The folder at `path` opens where `open` is 1, and closes where it is 0. 1, or 0 where R2D_PROJECT_OPEN folders are
// open
int r2d_project_opened(const R2dProjectCfg *args);
// the next read of a row lists the folders again, as another program can change them
void r2d_project_stale(const R2dProjectCfg *args);
// each cell of the rows goes back
void r2d_project_ended(const R2dProjectCfg *args);

struct R2dProjectCfg
{
    const char *root;
    const char *path;
    unsigned int at;
    int open;
    R2dProjectRow *row_out;
};

typedef struct
{
    void (*begun)(const R2dProjectCfg *args);
    unsigned int (*rows)(const R2dProjectCfg *args);
    int (*row)(const R2dProjectCfg *args);
    int (*opened)(const R2dProjectCfg *args);
    void (*stale)(const R2dProjectCfg *args);
    void (*ended)(const R2dProjectCfg *args);
} R2dProjectNs;
EMBED_TABLE_LAYOUT(R2dProjectNs, begun, rows, row, opened, stale, ended);
EMBED_TABLE_STORAGE R2dProjectNs r2d_project EMBED_UNUSED = {
    .begun = r2d_project_begun,
    .rows = r2d_project_rows,
    .row = r2d_project_row,
    .opened = r2d_project_opened,
    .stale = r2d_project_stale,
    .ended = r2d_project_ended,
};

#endif
