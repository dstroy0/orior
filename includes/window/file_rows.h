// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// file_rows.h: the rows of a list of files. A row has a line down from each folder above it. Then it has the arrow and
// the icon of a folder, or the mark of a file, and the name. The mark of a file comes from its type or its name
// (file_rows.c)
#ifndef WINDOW_FILE_ROWS_H
#define WINDOW_FILE_ROWS_H
#include "../graphics/raster/raster.h"
#include "embed_dispatch_layout.h"
#include "palette.h"
#include "tree_rows.h"

typedef struct FileRowsCfg FileRowsCfg;
typedef struct FileMarkCfg FileMarkCfg;

// The sizes in the page's pixels. They are the icon's box, the gap after it, and the text size of a mark. Then the gap
// before the folder of a file, and the text size of that folder
#define FILE_ROW_ICON 16
#define FILE_ROW_ICON_GAP 8
#define FILE_ROW_MARK_SIZE 11u
#define FILE_ROW_WHERE_GAP 8
#define FILE_ROW_WHERE_SIZE 11u

// The most bytes of the text of a mark with its end, and of the name that the call reads the mark from
#define FILE_MARK_MAX 64u
// the answer of a mark with a color of its own, and the answer of a program that has no mark for the name
#define FILE_MARK_OWN (WINDOW_MARKS + 1u)
#define FILE_MARK_NONE 0xFFFFFFFFu

// The mark of the file `name` of `length` bytes, with its text into `text`, which has room for FILE_MARK_MAX. The
// answer is the number of a mark color of the palette from 1, or 0 for the quieter color. It is FILE_MARK_OWN where the
// mark has its own color, which goes into `color_out`
unsigned int window_file_rows_mark(const FileMarkCfg *args);
// The call of a program that gives a mark before the marks of the types, as the icons of a theme do. It answers as the
// mark does, or FILE_MARK_NONE. EMBED_NULL takes the marks of the types alone
void window_file_rows_marks_from(unsigned int (*marks)(const FileMarkCfg *args));

// A file in the row `rect` from `x`. Its mark goes in the middle of the icon's box, and its name after the gap in
// `color`. Where `folder_length` is not 0, the folder of the file goes after the name in the quieter color. `clip` cuts
// each of them. The call answers with the x after the last text
float window_file_rows_file(const FileRowsCfg *args);
// The whole row of a folder or a file at the depth `depth`, from its lines to its name
void window_file_rows_row(const FileRowsCfg *args);

struct FileMarkCfg
{
    const char *name;
    unsigned long long length;
    char *text;
    const Palette *palette;
    Color *color_out;
};

struct FileRowsCfg
{
    Raster *raster;
    const Palette *palette;
    Rect rect;
    Rect clip;
    int scale;
    int share;
    int x;
    const char *name;
    unsigned long long length;
    const char *folder;
    unsigned long long folder_length;
    Color color;
    unsigned int depth;
    int dir;
    int open;
};

typedef struct
{
    unsigned int (*mark)(const FileMarkCfg *args);
    float (*file)(const FileRowsCfg *args);
    void (*row)(const FileRowsCfg *args);
} FileRowsNs;
EMBED_TABLE_LAYOUT(FileRowsNs, mark, file, row);
EMBED_TABLE_STORAGE FileRowsNs window_file_rows EMBED_UNUSED = {
    .mark = window_file_rows_mark,
    .file = window_file_rows_file,
    .row = window_file_rows_row,
};

#endif
