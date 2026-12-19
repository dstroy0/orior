// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// servers_sheets_internal.h: what the bake of a sheet and the store of the sheets share. The bake makes a sheet in
// movable cells on a thread of the servers (servers_sheets_bake.c), and the store takes the cells whole
// (servers_sheets.c)
#ifndef CLI_SERVERS_SHEETS_INTERNAL_H
#define CLI_SERVERS_SHEETS_INTERNAL_H
#include "../../../../includes/codecs/blake3/blake3.h"
#include "sheets.h"

// The mark of a bake. It holds the digest of the text, and the art that the skeleton names with its stamp. Then it
// holds the refusal of the bake with its line and its step. A check whose text and art match the mark bakes nothing,
// and takes its refusal
typedef struct
{
    unsigned char digest[BLAKE3_BYTES];
    char images[REDDO2D_CHAIN_BYTES];
    Reddo2dArtStamp stamp;
    unsigned int answer;
    unsigned int line;
    unsigned int step;
} CliSheetMark;

// A sheet as the bake makes it. It holds its mark and its head. Then it holds the movable cell of each page, of the
// frames and of the animations. Then comes the cell of the bones of each frame, the frames in the order of their table.
// Last is the cell of the outlines of each frame in the same order: the records of a frame, then their vertices. A
// cell is NULL where its table is empty
typedef struct
{
    CliSheetMark mark;
    CliSheetHead head;
    const CarcerMovableEntry *pages[REDDO2D_PAGES];
    const CarcerMovableEntry *frames;
    const CarcerMovableEntry *spans;
    const CarcerMovableEntry *bones;
    const CarcerMovableEntry *outlines;
} CliSheetMade;

// The mark of the sheet of the file of `key` into `mark_out`. 1, or 0 where the store keeps no sheet of the file
int cli_servers_sheets_marked(const char *key, CliSheetMark *mark_out);
// The sheet `made` of the file of `key`, from the check `run`, put into the store, which takes its cells. Where the
// store does not take it, the call gives its cells back. 1 where the store takes it
int cli_servers_sheets_put(const char *key, unsigned long long run, CliSheetMade *made);
// the cells of `made` given back, with none left
void cli_servers_sheets_released(CliSheetMade *made);

#endif
