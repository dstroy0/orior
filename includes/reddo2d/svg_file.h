// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// svg_file.h: the text of an SVG file read whole into a document. The read goes in three steps, each with one cell at
// the count that the step before it gives. The XML takes the nodes and the attributes that the text holds. The sheet
// takes the rules that the `<style>` elements hold. The document takes the shapes, the layers, the resources, the
// groups and the ids that its walk counts (svg_file.c)
#ifndef REDDO2D_SVG_FILE_H
#define REDDO2D_SVG_FILE_H
#include "svg.h"

typedef struct Reddo2dSvgFileCfg Reddo2dSvgFileCfg;

// The cells of a file: the XML, the rules, and the document
#define REDDO2D_SVG_FILE_CELLS 3u

// A file as the read gives it. It holds its XML, its rules and their count, and its document. The text is the caller's,
// and lasts while the file lasts. Last come the cells of the tables, and whether they are on the persistent tier
typedef struct
{
    Reddo2dXml xml;
    Reddo2dSvgRule *rules;
    unsigned int rules_count;
    Reddo2dSvgDocument document;
    void *cells[REDDO2D_SVG_FILE_CELLS];
    unsigned int persistent;
} Reddo2dSvgFile;

// The `length` bytes at `text` read into `file`. The cells come from `owner`, on the persistent tier where `persistent`
// is 1 and on the temporary tier where it is 0. The answer is REDDO2D_READ, or the refusal of a step at the line in
// `line_out`. A refusal gives back each cell that the read took
unsigned int reddo2d_svg_file_read(const Reddo2dSvgFileCfg *args);
// the cells of `file` given back to `owner`
void reddo2d_svg_file_ended(const Reddo2dSvgFileCfg *args);

struct Reddo2dSvgFileCfg
{
    const char *text;
    unsigned int length;
    Reddo2dSvgFile *file;
    const CellOwner *owner;
    unsigned int persistent;
    unsigned int *line_out;
};

typedef struct
{
    unsigned int (*read)(const Reddo2dSvgFileCfg *args);
    void (*ended)(const Reddo2dSvgFileCfg *args);
} Reddo2dSvgFileNs;
EMBED_TABLE_LAYOUT(Reddo2dSvgFileNs, read, ended);
EMBED_TABLE_STORAGE Reddo2dSvgFileNs reddo2d_svg_file EMBED_UNUSED = {
    .read = reddo2d_svg_file_read,
    .ended = reddo2d_svg_file_ended,
};

#endif
