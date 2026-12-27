// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// file_saving.h: the save of a paged text into its own file, and the copy of that file before the first edit.
//
// A save writes the text into a file beside its own. That file then takes the place of the text's file in one step, and
// the text goes on from it. A worker writes, and the caller can edit the text in that time. A text with such an edit
// goes on from the file before the save, which first takes a name beside.
//
// The pieces of a text name lines of its file, and another program can change that file. Thus a worker copies the file
// beside it as the first edit comes, and the text goes on from the copy.
//
// The caller owns the record of a text, and gives the ends of the names beside the file. Two programs with one file
// open each give their own ends. One thread at a time makes the calls. An answer is a value, and the caller has the
// words for it (file_saving.c)
#ifndef FILE_SAVING_H
#define FILE_SAVING_H
#include "file_paging.h"

typedef struct FileSavingOpenCfg FileSavingOpenCfg;
typedef struct FileSavingCfg FileSavingCfg;
typedef struct FileSavingPathCfg FileSavingPathCfg;
typedef struct FileSavingWrittenCfg FileSavingWrittenCfg;

// how the save of a text stands: none, one that goes on, one at its end, or a refusal
typedef enum
{
    FILE_SAVING_NONE = 0,
    FILE_SAVING_GOES_ON,
    FILE_SAVING_DONE,
    FILE_SAVING_REFUSED
} FileSavingState;

// The step that a save came to. The first is the write of the file beside. The next is the move of the text's file to
// its name beside. The last is the move of the new file into its place
typedef enum
{
    FILE_SAVING_STEP_WRITE = 0,
    FILE_SAVING_STEP_BESIDE,
    FILE_SAVING_STEP_PLACE
} FileSavingStep;

// A paged text with the file that it saves to. The two ends are of the name of the file before a save, and of the name
// of the new file. `shared` is 1 where other programs change the file.
//
// `before` is 1 where the text reads the file before, beside its own. `kept` is 1 where an edit asked for a copy since
// the last save, which a refusal of the system does not repeat. `mark` is the mark of the file as the text read it.
//
// The rest tells the last save: how it stands, its step, its answer, and the error of the system where a move failed
typedef struct
{
    FilePaged *paged;
    char file[PLATFORM_PATH_BYTES];
    const char *ending_before;
    const char *ending_next;
    int shared;
    int before;
    int kept;
    unsigned long long mark;
    FileSavingState state;
    FileSavingStep step;
    FilePageAnswer answer;
    unsigned int error;
} FileSaving;

// The path beside the file at `path`, in its folder: a dot, the name of the file and `ending`, into the `capacity`
// bytes at `adjacent`. 1, or 0 where it does not fit (file_saving.c)
int file_saving_adjacent(const FileSavingPathCfg *args);
// The mark of the file at `path` as it is now, from the time of its last write and its size, into `mark`. A clock of
// files can give two writes one time, and thus the size counts too. 1, or 0 where no file is there (file_saving.c)
int file_saving_mark(const char *path, unsigned long long *mark);

// The record of the text that `paged` is to open from the file at `path`. The call comes before file_paging_open, as a
// change between the two must not go past the mark. The ends must outlast the text. 1, or 0 where a path beside the
// file does not fit (file_saving.c)
int file_saving_opened(const FileSavingOpenCfg *args);
// The step before each edit of the text. The first one begins the copy of the file, and a later one takes the copy at
// its end. FILE_PAGE_CHANGED is the answer where the file is not the one that the text read, and the text must then
// open again. Every other case is FILE_PAGE_DONE (file_saving.c)
FilePageAnswer file_saving_edit(const FileSavingCfg *args);

// The begin of a save of the text as it now reads, after the end of a save that goes on. `written` runs on the
// worker, with the file as it is and the new file beside it, before the one takes the place of the other. The answer
// is FILE_PAGE_DONE, or the refusal with nothing begun (file_saving.c)
FilePageAnswer file_saving_begin(const FileSavingCfg *args);
// How the save of the text stands, with no wait. The call ends a save whose work is over. It gives an end or a refusal
// once, and the record then has the step, the answer and the error of the refusal (file_saving.c)
FileSavingState file_saving_state(const FileSavingCfg *args);
// A save of the text from its begin to its end, with the wait for the worker. FILE_PAGE_DONE is the answer where the
// file has the text (file_saving.c)
FilePageAnswer file_saving_run(const FileSavingCfg *args);
// the wait for the save of the text and for the copy of its file, with the end of each (file_saving.c)
void file_saving_ended(const FileSavingCfg *args);
// The text let go: the end of its work, the close of its paged file, and no file of it left beside its own. No read of
// its index can go on (file_saving.c)
void file_saving_close(const FileSavingCfg *args);

struct FileSavingOpenCfg
{
    FileSaving *saving;
    FilePaged *paged;
    const char *path;
    const char *ending_before;
    const char *ending_next;
    int shared;
};

struct FileSavingCfg
{
    FileSaving *saving;
    void (*written)(const FileSavingWrittenCfg *args);
    void *context;
};

struct FileSavingPathCfg
{
    const char *path;
    const char *ending;
    char *adjacent;
    unsigned long long capacity;
};

// a file that a save is to replace, and the new file written beside it
struct FileSavingWrittenCfg
{
    const char *file;
    const char *adjacent;
    void *context;
};

#endif
