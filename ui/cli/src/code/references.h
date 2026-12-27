// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// references.h: the definition, the references and the rename of the name at a place in the editor. The call answers
// each from the tree that the CLI read, and a file's text from the editor where it holds one. The table of references
// is one, the view's thread's alone. It holds the last references found until the next ones come or it ends
// (cli_references.c)
#ifndef CLI_REFERENCES_H
#define CLI_REFERENCES_H
#include "../../../../includes/program/command_line/command_line_base.h"

// the max bytes of a reference row's text with its end, and the rows: a file, and a reference under it
#define CLI_REFERENCES_ROW_TEXT 1024u
#define CLI_REFERENCES_ROW_FILE 0u
#define CLI_REFERENCES_ROW_PLACE 1u
// A row of the table: its type, and the file's path from the top of the tree. A file row has its name with its bytes,
// the bytes of its folder before the name, its count of references, and whether they show. A reference row has its line
// from 0, its span `col` to `to` in UTF-16 units, and its line's text with the text's bytes. It also has the name's
// place and bytes in the text. The text and the path go into the row's own bytes
typedef struct
{
    unsigned int type;
    const char *path;
    const char *name;
    unsigned long long name_length;
    unsigned long long folder_length;
    unsigned int count;
    int open;
    unsigned long long line;
    unsigned long long col;
    unsigned long long to;
    const char *text;
    unsigned long long text_length;
    unsigned long long match_at;
    unsigned long long match_length;
    char text_copied[CLI_REFERENCES_ROW_TEXT];
    char path_copied[PATH_MAX_LEN];
} CliReferenceRow;
// The lines around a place, as a peek shows them: the first line's number from 0 and how many lines there are. Then
// each line's bytes and its text, cut to CLI_REFERENCES_ROW_TEXT with a zero after it
#define CLI_REFERENCES_PREVIEW_LINES 9u
typedef struct
{
    unsigned long long first;
    unsigned int count;
    unsigned long long length[CLI_REFERENCES_PREVIEW_LINES];
    char text[CLI_REFERENCES_PREVIEW_LINES][CLI_REFERENCES_ROW_TEXT];
} CliReferencesPreview;
typedef struct CliReferencesPlaceCfg CliReferencesPlaceCfg;
// the declaration that the hover shows first for the word `name` at `line` of the view `key`, on the tree `root`'s file
// at `path` (servers_panels.c). That is a parameter or a local of the function that the line is in. Else it is the
// tree's declaration of the word in the file's language. 1 with its file's path into `path_out`, sized for
// PATH_MAX_LEN, and its place into `line_out` and `col_out`. 0 where none is. -1 where the tree's first reading still
// runs and has none yet, and the caller then asks again after it (tree_unwalked)
int cli_references_definition(const CliReferencesPlaceCfg *args);
// The search of a name given to a worker, for the file `path` of the tree at `root`. A later search takes the place of
// one that goes on:
//
// - every reference to the name at `line`, `col` in the tree's files
// - with `callers`, each function that calls the function on `line`. A row stands at the caller's name, with the line's
//   text as a view or the disk holds it
void cli_references_begin(const CliReferencesPlaceCfg *args);
// The end of the search taken once, with its rows in the table in place of the rows before: 1, or 0 where none ended.
// `found_out` takes 1, 0 where the tree knows no name or no function there, or -1 with why given. The call drops the
// search of another tree than `root`
int cli_references_ended(const CliReferencesPlaceCfg *args);
// whether a search goes on
int cli_references_reading(void);
// the name renamed to `name` at every reference, with each file's view edited. The call first opens a file that no view
// holds as one in the tree `root`, at `rows` and `columns`. It writes the references of a file from its last to its
// first. How many it wrote, with the files into `files_out`. 0 where the tree knows no name there or `name` is no name,
// or -1 with why given
int cli_references_rename(const CliReferencesPlaceCfg *args);
// The lines around `line` of the file at `path` of the tree `root`, into `preview_out`. The call reads the editor's
// text where it holds one, else the disk's. The line is the middle line, or nearer the top at the start of the file.
// 1, or 0 where neither holds the file
int cli_references_preview(const CliReferencesPlaceCfg *args);
// the row `at`, read or pressed, and the report's bytes
typedef struct
{
    unsigned int at;
    CliReferenceRow *row;
} CliReferencesAtRowCfg;
typedef struct
{
    unsigned long long *length_out;
    char *text_out;
    char *name_out;
} CliReferencesLengthCfg;
// how many rows the table has
unsigned int cli_references_rows(void);
// the row `at`, into `row`. 1, or 0 past them
int cli_references_row(const CliReferencesAtRowCfg *args);
// a press on the row `at`: a file's rows closed or opened, or a reference's row into `row`. 1 where it was a
// reference's, with its file to open at its place
int cli_references_press(const CliReferencesAtRowCfg *args);
// the report: the counted references and files with the name, or that the call found none. The call copies it with
// its zero into `text_out`, ERR_MSG_MAX_LEN bytes, and its bytes into `length_out`. Where `name_out` is not EMBED_NULL,
// the searched name goes into it with its zero, NAME_MAX_LEN bytes. For the callers, that is the function that
// they call. Returns `text_out`
const char *cli_references_report(const CliReferencesLengthCfg *args);
// the table released
void cli_references_end(void);
struct CliReferencesPlaceCfg
{
    const char *path;
    const char *key;
    unsigned int line;
    unsigned int col;
    const char *name;
    const char *root;
    unsigned int rows;
    unsigned int columns;
    char *path_out;
    unsigned long long *line_out;
    unsigned long long *col_out;
    unsigned int *files_out;
    CliReferencesPreview *preview_out;
    VerbaLinea *err_msg;
    int callers;
    int *found_out;
};

#endif
