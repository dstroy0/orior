// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// file_paging.h: a file that the code reads and writes a window at a time. The code never holds the file whole.
//
// An index records the byte that each 1024th line starts at. A read of lines starts at the nearest start that the
// index records before them. The code splits the lines at each "\n", and takes off a "\r" before it. A file that ends
// in "\n" has an empty line last.
//
// The text is a list of pieces. Each piece is a run of the file's lines or a run of lines in the shadow. The shadow is
// a file that the caller names, and an edit writes its lines there. An edit takes the lines that it reaches out of
// their pieces, and puts a piece of its own lines in their place. The code never writes the file itself. A write puts
// every piece in turn into a file that the caller names (file_paging_index.c, file_paging_lines.c,
// file_paging_edit.c)
#ifndef FILE_PAGING_H
#define FILE_PAGING_H
#include "../../platform/platform.h"
#include "embed_atomic.h"
#include "locus_carcerum/locus_carcerum.h"

typedef struct FilePagingOpenCfg FilePagingOpenCfg;
typedef struct FilePagingCfg FilePagingCfg;
typedef struct FilePagingLinesCfg FilePagingLinesCfg;
typedef struct FilePagingReadCfg FilePagingReadCfg;
typedef struct FilePagingRangesCfg FilePagingRangesCfg;
typedef struct FilePagingBlockCfg FilePagingBlockCfg;
typedef struct FilePagingPutCfg FilePagingPutCfg;
typedef struct FilePagingPutEachCfg FilePagingPutEachCfg;
typedef struct FilePagingPieceCfg FilePagingPieceCfg;
typedef struct FilePagingCopyCfg FilePagingCopyCfg;

// How many lines apart the index records a start, and how many bytes apart at max. Thus a read of long lines starts
// near them. Also the max starts that the index records, and the lines that a write reads at a time. Also the max lines
// and bytes that one read gives
#define FILE_PAGE_STEP 1024ULL
#define FILE_PAGE_SPAN (64ULL * 1024ULL)
#define FILE_PAGE_STARTS (1u << 18u)
#define FILE_PAGE_BLOCK 16384ULL
#define FILE_PAGE_READ_LINES (1u << 15u)
#define FILE_PAGE_READ_TEXT (1u << 24u)

// the bytes that the index reads at a time, and how many of the file's first bytes set its end of line
#define FILE_PAGE_CHUNK (1ULL << 20u)
#define FILE_PAGE_HEAD (64ULL * 1024ULL)

// the max bytes of the lines of one edit, and the bytes that a write stages before each write to its file
#define FILE_PAGE_PUT (1u << 25u)
#define FILE_PAGE_WRITE_STAGE (1ULL << 20u)

// The answer of a call. FILE_PAGE_DONE is success, and each other value names the refusal. The file did not read,
// the index has no start yet, or the pool did not meet a cell. The shadow did not read or did not take a write.
//
// A line is longer than one read holds, and its number goes into the call's `line`. A put reaches past the text, or its
// edits do not go up. An edit of it holds more than FILE_PAGE_PUT bytes. The index did not read the whole file before a
// write. The write's file did not take the text. The file is not the one that the text read (file_saving.c)
typedef enum
{
    FILE_PAGE_DONE = 0,
    FILE_PAGE_UNREAD,
    FILE_PAGE_UNINDEXED,
    FILE_PAGE_NO_ROOM,
    FILE_PAGE_SHADOW_UNREAD,
    FILE_PAGE_SHADOW_UNWRITTEN,
    FILE_PAGE_LINE_LONGER,
    FILE_PAGE_PAST_TEXT,
    FILE_PAGE_PUT_LARGER,
    FILE_PAGE_INDEX_OPEN,
    FILE_PAGE_UNWRITTEN,
    FILE_PAGE_CHANGED
} FilePageAnswer;

// The index of a file's lines as far as the code read it. That is the byte that a line starts at, recorded
// FILE_PAGE_STEP lines or FILE_PAGE_SPAN bytes after the one before, whichever comes first. Also the line that each
// is, in order. Each list is a movable cell of `starts_max`, sized to the file, at most FILE_PAGE_STARTS. Also how
// many lines there are, whether the index is whole, whether its read goes on, and whether the read must stop
typedef struct
{
    const CarcerMovableEntry *start;
    const CarcerMovableEntry *line;
    unsigned long long starts_max;
    embed_atomic_u64 starts;
    embed_atomic_u64 lines;
    embed_atomic_u32 done;
    embed_atomic_u32 read_state;
    embed_atomic_u32 cancel;
} FilePageIndex;

// A run of lines. Of the file, it is from a line to before another, with `open` for up to the file's end, however many
// lines the index finds. Else it is `lines` lines in the shadow, from its byte `from` to before its byte `to`, each
// ended by "\n"
typedef struct
{
    int written;
    unsigned long long from;
    unsigned long long to;
    int open;
    unsigned long long lines;
} FilePagePiece;

// A file open paged. That is its path and its shadow's, the shadow's bytes, the file's size and the end of line that
// its first line ends with. Also its index, and its pieces in a movable cell sized to them. Also the count of the puts
// that changed it since it opened, and the owner of every cell that the code takes for it
typedef struct
{
    char path[PLATFORM_PATH_BYTES];
    char shadow[PLATFORM_PATH_BYTES];
    unsigned long long shadow_used;
    unsigned long long size;
    const char *eol;
    FilePageIndex index;
    const CarcerMovableEntry *piece;
    unsigned int pieces;
    unsigned long long edits;
    const CellOwner *owner;
} FilePaged;

// An edit: the `size` bytes at `text`, lines each ended by "\n", in place of the lines from `from` to before `to`
typedef struct
{
    unsigned long long from;
    unsigned long long to;
    const char *text;
    unsigned long long size;
} FilePageEdit;

// The lines of a text from `from` to before `to`
typedef struct
{
    unsigned long long from;
    unsigned long long to;
} FilePageRange;

// Lines that a read gives, each with where it starts in the text and its bytes as the file holds them. One cell holds
// the starts, the lengths and the text, sized to the lines requested and the bytes they take. That is up to
// FILE_PAGE_READ_LINES lines and FILE_PAGE_READ_TEXT bytes, past which the read is full
typedef struct
{
    unsigned char *cell;
    unsigned long long *start;
    unsigned long long *length;
    unsigned long long lines_max;
    unsigned long long count;
    char *text;
    unsigned long long text_max;
    unsigned long long used;
    int full;
    const CellOwner *owner;
} FilePageLines;

// the file at `path` open as `paged`, its shadow at `shadow`, every cell taken for `owner`. Its index has its first
// start and has not read. The caller reads it through file_paging_index_read. An empty `shadow` opens the file for
// reads alone, and each put gives FILE_PAGE_SHADOW_UNWRITTEN (file_paging_index.c)
FilePageAnswer file_paging_open(const FilePagingOpenCfg *args);
// the index of `paged` read a chunk at a time to the file's end, or until its `cancel` is 1. The read holds a pass
// of the pool between chunks. It ends where the pool refuses a pass (file_paging_index.c)
void file_paging_index_read(const FilePagingCfg *args);
// the cells of `paged` given back, and its shadow removed where it has one. Its index read must be over
// (file_paging_index.c)
void file_paging_close(const FilePagingCfg *args);
// how many lines the index of `paged` read so far (file_paging_index.c)
unsigned long long file_paging_indexed(const FilePagingCfg *args);
// the lines of `paged` in all as far as the index read them, and whether the index is whole, into `done`
// (file_paging_index.c)
unsigned long long file_paging_total(const FilePagingCfg *args);
// how many lines `piece` holds when the index read `indexed` lines (file_paging_index.c)
unsigned long long file_paging_piece_lines(const FilePagingPieceCfg *args);
// the bytes that the lines of `paged` from `from` to before `to` read, as the code knows them (file_paging_lines.c)
unsigned long long file_paging_reach(const FilePagingReadCfg *args);
// the lines of `paged` from `from` to before `to`, as far as it holds them, into `lines`. The call takes a larger cell
// for them where theirs is too small. A read cut short marks the lines full (file_paging_lines.c)
FilePageAnswer file_paging_lines_get(const FilePagingReadCfg *args);
// The lines of the `count` ranges at `range`, one range after the other in `lines`. The ranges go up, and two can
// touch. A list that does not go up gives FILE_PAGE_PAST_TEXT. A read past the bounds of `lines` marks them full. The
// lines that it gives are then the first of the list with none left out, and the caller goes on after them
// (file_paging_lines.c)
FilePageAnswer file_paging_ranges_get(const FilePagingRangesCfg *args);
// the lines of `paged` from `from`, up to `*block_max` of them and none past `total`, read whole into `lines`. The
// call halves `*block_max` while a read of that many is full. It puts the line after the last into `to`. A single
// line that a read cannot hold gives FILE_PAGE_LINE_LONGER, and its number goes into `line` (file_paging_lines.c)
FilePageAnswer file_paging_block_read(const FilePagingBlockCfg *args);

// the lines stored in a cell of `lines_first` lines and `text_first` bytes (file_paging_lines.c)
FilePageAnswer file_paging_lines_reserve(const FilePagingLinesCfg *args);
// the lines emptied, with their cell kept (file_paging_lines.c)
void file_paging_lines_clear(const FilePagingLinesCfg *args);
// whether `lines_more` lines and `text_more` bytes fit: 1, or 0 with the lines full (file_paging_lines.c)
int file_paging_lines_capacity(const FilePagingLinesCfg *args);
// a line of `size` bytes at `bytes` put after the lines, with the lines full where it does not fit
// (file_paging_lines.c)
void file_paging_lines_append(const FilePagingLinesCfg *args);
// the cell of the lines given back (file_paging_lines.c)
void file_paging_lines_free(const FilePagingLinesCfg *args);

// the `size` bytes at `text`, lines each ended by "\n", put in place of the lines of `paged` from `from` to before
// `to`. The bytes go after the shadow's, and a piece of them takes the place of those lines (file_paging_edit.c)
FilePageAnswer file_paging_put(const FilePagingPutCfg *args);
// The `count` edits at `edit` put as one put, in one walk over the pieces. The lines of each edit are the lines of the
// text before the call. No edit starts before the end of the edit before it. Every edit goes in, or the text stays as
// it is with the refusal given (file_paging_edit.c)
FilePageAnswer file_paging_put_each(const FilePagingPutEachCfg *args);
// every line of `paged` written to the file at `path`, which the call makes or replaces. The lines end in the end of
// line of the file's first line. The index must be whole (file_paging_edit.c)
FilePageAnswer file_paging_write(const FilePagingOpenCfg *args);
// The text of `paged_read` as it is now, into `copy`, whose index must be whole. The copy has its own pieces, and it
// reads the file, the shadow and the index of `paged_read`. Thus a write of the copy gives this text while edits change
// `paged_read`, which must stay open. The free gives back the pieces of the copy, and no other cell
// (file_paging_edit.c)
FilePageAnswer file_paging_copy(const FilePagingCopyCfg *args);
void file_paging_copy_free(const FilePagingCopyCfg *args);

struct FilePagingOpenCfg
{
    FilePaged *paged;
    const char *path;
    const char *shadow;
    const CellOwner *owner;
};

struct FilePagingCopyCfg
{
    const FilePaged *paged_read;
    FilePaged *copy;
};

struct FilePagingCfg
{
    FilePaged *paged;
    int *done;
};

struct FilePagingLinesCfg
{
    FilePageLines *lines;
    unsigned long long lines_first;
    unsigned long long text_first;
    unsigned long long lines_more;
    unsigned long long text_more;
    const char *bytes;
    unsigned long long size;
    const CellOwner *owner;
};

struct FilePagingReadCfg
{
    FilePaged *paged;
    unsigned long long from;
    unsigned long long to;
    FilePageLines *lines;
};

struct FilePagingRangesCfg
{
    FilePaged *paged;
    const FilePageRange *range;
    unsigned long long count;
    FilePageLines *lines;
};

struct FilePagingBlockCfg
{
    FilePaged *paged;
    unsigned long long from;
    unsigned long long total;
    unsigned long long *block_max;
    unsigned long long *to;
    unsigned long long *line;
    FilePageLines *lines;
};

struct FilePagingPutCfg
{
    FilePaged *paged;
    unsigned long long from;
    unsigned long long to;
    const char *text;
    unsigned long long size;
};

struct FilePagingPutEachCfg
{
    FilePaged *paged;
    const FilePageEdit *edit;
    unsigned long long count;
};

struct FilePagingPieceCfg
{
    const FilePagePiece *piece;
    unsigned long long indexed;
};

#endif
