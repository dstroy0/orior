// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// files_search_hits.h: the lines that a search's workers find. Each worker's go in a store that only it writes until it
// ends. The code reads the stores back as one list, in the order of the files and of the lines in each
// (files_search_hits.c). A worker takes its files in their order and reads each from its start. Thus the lines in its
// store are in that order, and no file's lines are in two stores
#ifndef FILES_SEARCH_HITS_H
#define FILES_SEARCH_HITS_H
#include "embed_dispatch_layout.h"
#include "files_internal.h"

typedef struct CliFilesSearchHitsCfg CliFilesSearchHitsCfg;

// the bytes of each cell a store takes, which fits many lines of the max bytes one takes
#define CLI_HIT_CELL_BYTES (64ULL * 1024ULL)

// A found line, stored until the search ends: the line that its worker stored after it. Also the bytes of its text,
// which are in the cell directly after it, the line and column, its file's place, and its text's size
typedef struct CliSearchHit CliSearchHit;
struct CliSearchHit
{
    CliSearchHit *next;
    const unsigned char *text;
    unsigned long long line;
    unsigned long long col;
    unsigned int file;
    unsigned int size;
};

// A cell of lines, which are directly after this: the cell its store took after it and the cell's bytes in use
typedef struct CliHitCell CliHitCell;
struct CliHitCell
{
    CliHitCell *next;
    unsigned long long used;
};

// One worker's lines: the first that the code still reads back, the last stored, and how many the store holds. Also the
// cells that they are in, first and last. All zero is an empty store
typedef struct
{
    CliSearchHit *first;
    CliSearchHit *last;
    unsigned int lives;
    CliHitCell *cell_first;
    CliHitCell *cell_last;
} CliSearchHits;

// A line kept after a search, a record of the kept lines' movable cell. That is its line and column counted from 1, its
// file's place among the searched files, its text's bytes, and the text's place in the cell
typedef struct
{
    unsigned long long line;
    unsigned long long col;
    unsigned int file;
    unsigned int size;
    unsigned long long text_at;
} CliStandingLine;

// a line stored last in the store `hits`, its text cut to CLI_HIT_BYTES. A store with CLI_HITS_MAX lines lets the line
// go, as the line comes after each of them. A store whose take the cellblock refuses lets it go too
void cli_hits_put(const CliFilesSearchHitsCfg *args);
// the first line that remains among the `stores` stores from `hits`, taken off its store. EMBED_NULL where none remains
const CliSearchHit *cli_hits_next(const CliFilesSearchHitsCfg *args);
// the cells of the `stores` stores from `hits` released, each store empty again

struct CliFilesSearchHitsCfg
{
    CliSearchHits *hits;
    unsigned int stores;
    unsigned int file;
    unsigned long long line;
    unsigned long long col;
    const unsigned char *text;
    unsigned long long size;
};

// how many lines the last search kept, where the caller asked it to, in one movable cell (files_search.c)
unsigned int cli_search_located_count(void);
// the located line `at` into `line_out`; a line's text into `out` of `capacity` bytes; the file `file`'s first row and
// its path into `path_out`
typedef struct
{
    unsigned int at;
    CliStandingLine *line_out;
    const CliStandingLine *line;
    char *out;
    unsigned long long capacity;
    unsigned int file;
    char *path_out;
} CliSearchLocatedCfg;
// the kept line `at`, in the order of the files and of the lines in each, read into `line_out`. 1, or 0 where none is
// there
int cli_search_located_line(const CliSearchLocatedCfg *args);
// a kept line's text copied into `out` of `capacity` bytes with its end, cut to the capacity. The bytes copied
unsigned long long cli_search_located_text(const CliSearchLocatedCfg *args);
// how many files the code found the lines in
unsigned int cli_search_located_files(void);
// the first line of the file `file` among them, the count where `file` is past the last
unsigned int cli_search_located_file_first(const CliSearchLocatedCfg *args);
// the file `file`'s path from the tree's top
const char *cli_search_located_path(const CliSearchLocatedCfg *args);
// the lines let go with the files that the code found them in, and their cell released
void cli_search_located_free(void);

typedef struct
{
    void (*hits_put)(const CliFilesSearchHitsCfg *args);
    const CliSearchHit *(*hits_next)(const CliFilesSearchHitsCfg *args);
} CliFilesSearchHitsNs;
EMBED_TABLE_LAYOUT(CliFilesSearchHitsNs, hits_put, hits_next);
EMBED_TABLE_STORAGE CliFilesSearchHitsNs cli_files_search_hits EMBED_UNUSED = {
    .hits_put = cli_hits_put,
    .hits_next = cli_hits_next,
};

#endif
