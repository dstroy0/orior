// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// sheets.h: the sheets that the servers bake, one for each file of a skeleton. The own check of the servers bakes the
// text of a skeleton once and puts its sheet here (servers_sheets_bake.c). The preview reads the sheet of its file,
// and owns no cell of it (servers_sheets.c).
//
// Only a job of the ring of the sheets reads and writes them. Each read names the count of puts of the head that the
// reader holds, and refuses where a put came after it. The reader then reads the head again
#ifndef CLI_SERVERS_SHEETS_H
#define CLI_SERVERS_SHEETS_H
#include "../../../../includes/command_line/command_line_base.h"
#include "../../../../includes/reddo/reddo2d/sheet.h"
#include "embed_dispatch_layout.h"

// the files whose sheets the servers keep at once
#define CLI_SHEETS 8u
// the bytes of the text of a refusal at most: a path, a line, and a reason of the answers of reddo2d
#define CLI_SHEETS_REFUSAL (PATH_MAX_LEN + 192u)
// the pixels of every frame of a bake at most, and the bytes of the text of a skeleton at most
#define CLI_SHEETS_BUDGET (1ULL << 28u)
#define CLI_SHEETS_TEXT (1ULL << 26u)

// A frame of the sheet, from its region of the atlas: its page, and its place and size on the page. Then where the
// trim cut it from its frame, and the milliseconds that it shows for
typedef struct
{
    unsigned int page;
    unsigned int x;
    unsigned int y;
    unsigned int width;
    unsigned int height;
    embed_i32 offset_x;
    embed_i32 offset_y;
    unsigned int duration;
} CliSheetFrame;

// An animation of the sheet: its name, the lines of its head and its `end`, and its first frame and count of frames
typedef struct
{
    char name[REDDO2D_CHAIN_BYTES];
    unsigned int line;
    unsigned int end_line;
    unsigned int first;
    unsigned int frames;
} CliSheetSpan;

// The head of a sheet. It holds the count of puts of its file, the name of the skeleton and the size of its frames.
// Then come the name and the size of each page, and the count of the pages, of the animations and of the frames. Then
// come the frame of the setup pose, REDDO2D_NONE where the sheet has none. Then come the count of the bones and the
// line of each bone, from 1.
//
// Then come the count of the outlines of a frame and the room of their vertices (bake.h).
// Last come the text of a refusal and its bytes, 0 where the bake reads whole
typedef struct
{
    unsigned long long puts;
    char name[REDDO2D_CHAIN_BYTES];
    unsigned int width;
    unsigned int height;
    char page_names[REDDO2D_PAGES][REDDO2D_CHAIN_BYTES];
    unsigned int page_width[REDDO2D_PAGES];
    unsigned int page_height[REDDO2D_PAGES];
    unsigned int pages;
    unsigned int spans;
    unsigned int frames;
    unsigned int setup;
    unsigned int bones;
    unsigned int bone_lines[REDDO2D_BONES];
    unsigned int outlines;
    unsigned int outline_room;
    char refusal[CLI_SHEETS_REFUSAL];
    unsigned int refusal_length;
} CliSheetHead;

typedef struct CliServersSheetsCfg CliServersSheetsCfg;

// The sheet of the skeleton at the whole path `path`, whose text is the `size` bytes at `text`, baked and put. A
// refusal names the path from the top of the tree `root`, where the path is inside it. A text and art with
// the digest of the last put bake nothing, and take the refusal of that put. The diagnostics of the sheet go onto
// `out` as an array: none, or the refusal at its line. `run` is the count of the check, 0 for a check of the tree. A
// put of a lower count than the last put of the file puts nothing (servers_sheets_bake.c)
void cli_servers_sheets_baked(const CliServersSheetsCfg *args);
// the count of every put, which grows at each put of any file. A reader whose count changes reads its head again
unsigned long long cli_servers_sheets_count(void);
// The head of the sheet of `path` into `head_out`. 1, or 0 where the servers keep no sheet of the file
int cli_servers_sheets_head(const CliServersSheetsCfg *args);
// The animation `at` of the sheet of `path` into `span_out`. 1, or 0 where the puts of the file are not `puts` or the
// sheet has no such animation
int cli_servers_sheets_span(const CliServersSheetsCfg *args);
// The frame `at` of the sheet of `path` into `frame_out`. 1, or 0 as for a span
int cli_servers_sheets_frame(const CliServersSheetsCfg *args);
// The `width` pixels from `x` of the row `y` of the page `page` of the sheet of `path` into `row_out`. 1, or 0 where
// the puts of the file are not `puts` or the row passes the page
int cli_servers_sheets_row(const CliServersSheetsCfg *args);
// The bones of the frame `at` of the sheet of `path` into `bones_out`, which has room for the bones of the head. Each
// is in the pixels of the frame before its trim (bake.h). 1, or 0 as for a span
int cli_servers_sheets_bones(const CliServersSheetsCfg *args);
// The outlines of the frame `at` of the sheet of `path` into `outlines_out`, which has room for `count` records. Their
// vertices go into `places_out` as x and y, which has room for `room` vertices. Each is in the pixels of the frame
// before its trim (bake.h). 1, or 0 as for a span, or where the outlines of a frame pass the room
int cli_servers_sheets_outlines(const CliServersSheetsCfg *args);
// every sheet given back, with none kept
void cli_servers_sheets_ended(void);

struct CliServersSheetsCfg
{
    const char *root;
    const char *path;
    const char *text;
    unsigned long long size;
    unsigned long long run;
    VerbaLinea *out;
    unsigned long long puts;
    unsigned int at;
    unsigned int page;
    unsigned int x;
    unsigned int y;
    unsigned int width;
    CliSheetHead *head_out;
    CliSheetSpan *span_out;
    CliSheetFrame *frame_out;
    embed_u32 *row_out;
    Reddo2dBakeBone *bones_out;
    Reddo2dBakeOutline *outlines_out;
    float *places_out;
    unsigned int count;
    unsigned int room;
};

typedef struct
{
    void (*baked)(const CliServersSheetsCfg *args);
    int (*head)(const CliServersSheetsCfg *args);
    int (*span)(const CliServersSheetsCfg *args);
    int (*frame)(const CliServersSheetsCfg *args);
    int (*row)(const CliServersSheetsCfg *args);
    int (*bones)(const CliServersSheetsCfg *args);
    int (*outlines)(const CliServersSheetsCfg *args);
} CliServersSheetsNs;
EMBED_TABLE_LAYOUT(CliServersSheetsNs, baked, head, span, frame, row, bones, outlines);
EMBED_TABLE_STORAGE CliServersSheetsNs cli_servers_sheets EMBED_UNUSED = {
    .baked = cli_servers_sheets_baked,
    .head = cli_servers_sheets_head,
    .span = cli_servers_sheets_span,
    .frame = cli_servers_sheets_frame,
    .row = cli_servers_sheets_row,
    .bones = cli_servers_sheets_bones,
    .outlines = cli_servers_sheets_outlines,
};

#endif
