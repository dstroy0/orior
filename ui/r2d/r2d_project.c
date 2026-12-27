// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// r2d_project.c: the rows of the project (r2d_project.h). The program keeps the paths of the open folders. It counts
// the entries of the top folder and of each open folder, takes one cell at that count, and fills it from the top
#include "r2d_project.h"
#include "../../includes/base/callback_cfg/callback_cfg.h"
#include "../../includes/base/pool/pool.h"
#include "../../includes/text/text.h"
#include "r2d_text.h"

// the most bytes of the name of an entry with its end, as 255 units of UTF-16 take 765 bytes of UTF-8
#define R2D_PROJECT_NAME 768u

// an entry of a folder while the program lists it
typedef struct
{
    char name[R2D_PROJECT_NAME];
    int dir;
} ProjectEntry;

// what each entry of a folder goes to. With no `entry` the call only counts
typedef struct
{
    ProjectEntry *entry;
    unsigned int count;
    unsigned int capacity;
} ProjectListing;

// the folder at `path` that the program puts into the rows at the depth `depth`
typedef struct
{
    const char *path;
    unsigned int depth;
} ProjectFolder;

// the top folder, and the paths of the open folders with their count
static char s_root[PATH_MAX_LEN];
static char s_open[R2D_PROJECT_OPEN][PATH_MAX_LEN];
static unsigned int s_open_count;
// the rows in one movable cell, the rows that it has room for and the count of them, and whether they are out of date
static const CarcerMovableEntry *s_rows;
static unsigned int s_capacity;
static unsigned int s_count;
static int s_stale;

// the place of the open folder `path`, or the count of the open folders where no open folder has the path
static unsigned int project_open_at(const char *path)
{
    unsigned int at = 0u;
    while ((at < s_open_count) &&
           !EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = s_open[at], .other = path, .cap = PATH_MAX_LEN))
    {
        at += 1u;
    }
    return at;
}

// the path `folder` with a slash and `name` after it into `path_out`, or `name` alone where the folder is empty. 0
// where the path is too long
static int project_path_put(const char *folder, const char *name, char *path_out)
{
    VerbaLinea line = mmgr_line_over(path_out, PATH_MAX_LEN);
    mmgr_line_put(&line, folder);
    if (folder[0] != '\0')
    {
        mmgr_line_ch(&line, '/');
    }
    mmgr_line_put(&line, name);
    return mmgr_line_finish(&line) != 0ULL;
}

// one entry of a folder counted, or put into the listing. The folder of git and the files that a text puts beside its
// own are no part of a project
static void project_entry_each(const EachNameIsFolderCfg *args)
{
    // the context is the listing of the call
    ProjectListing *const listing = (ProjectListing *)args->context;
    const unsigned long long length =
        EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = args->name, .cap = R2D_PROJECT_NAME);
    if ((length >= R2D_PROJECT_NAME) ||
        EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = args->name, .other = ".git", .cap = R2D_PROJECT_NAME) ||
        EMBED_CALL(cellul.has, CatenaFinitaCfg, .src = args->name, .cap = R2D_PROJECT_NAME, .other = R2D_TEXT_BESIDE,
                   .other_cap = EMBED_SIZEOF(R2D_TEXT_BESIDE), .other_len = EMBED_SIZEOF(R2D_TEXT_BESIDE) - 1u))
    {
        return;
    }
    if ((listing->entry != EMBED_NULL) && (listing->count < listing->capacity))
    {
        ProjectEntry *const entry = &listing->entry[listing->count];
        (void)EMBED_CALL(memor.cpy, MemoriaCfg, .dst = entry->name, .src = args->name, .bytes = length + 1ULL);
        entry->dir = args->is_folder;
    }
    listing->count += ((listing->entry == EMBED_NULL) || (listing->count < listing->capacity)) ? 1u : 0u;
}

// each entry of the folder at `path` from the top folder given to `listing`
static void project_folder_each(const char *path, ProjectListing *listing)
{
    char full[PATH_MAX_LEN];
    if (path[0] == '\0')
    {
        (void)EMBED_CALL(cellul.copy, CatenaFinitaCfg, .dst = full, .src = s_root, .cap = EMBED_SIZEOF(full));
    }
    else if (!project_path_put(s_root, path, full))
    {
        return;
    }
    // a folder that does not read has no entries, as one that another program took away
    (void)EMBED_CALL(query_folder_each_internal.folder_each, QueryFolderEachCtx, .folder = full,
                     .each = project_entry_each, .context_bytess = listing);
}

// the count of the entries of the folder at `path`
static unsigned int project_folder_count(const char *path)
{
    ProjectListing listing = {EMBED_NULL, 0u, 0u};
    project_folder_each(path, &listing);
    return listing.count;
}

// the order of two entries: folders first, then by name with no regard to case
static int project_entry_order(const void *left, const void *right)
{
    const ProjectEntry *const one = (const ProjectEntry *)left;
    const ProjectEntry *const other = (const ProjectEntry *)right;
    if (one->dir != other->dir)
    {
        return one->dir ? -1 : 1;
    }
    if (EMBED_CALL(text_size_one.before_folded, TextSizeOneCfg, .one = one->name, .other_pointer = other->name))
    {
        return -1;
    }
    return EMBED_CALL(text_size_one.before_folded, TextSizeOneCfg, .one = other->name, .other_pointer = one->name) ? 1
                                                                                                                   : 0;
}

// The entries of the folder put into the rows in their order. The rows of an open folder follow its own row
static void project_folder_put(const ProjectFolder *args)
{
    const unsigned int count = project_folder_count(args->path);
    // the entries and the space of the sort last for this call alone
    ProjectEntry *const entry =
        (count != 0u) ? g_platform_guard->temporary_buf_alloc((unsigned long long)count * 2ULL * EMBED_SIZEOF(*entry),
                                                              g_r2d_owner)
                      : EMBED_NULL;
    if (entry == EMBED_NULL)
    {
        return;
    }
    ProjectListing listing = {entry, 0u, count};
    project_folder_each(args->path, &listing);
    (void)EMBED_CALL(memor.sort, MemoriaCfg, .dst = entry, .scratch = entry + count, .count = listing.count,
                     .bytes = EMBED_SIZEOF(*entry), .order = project_entry_order);
    for (unsigned int at = 0u; (at < listing.count) && (s_count < s_capacity); at += 1u)
    {
        R2dProjectRow row = {.depth = args->depth, .dir = entry[at].dir};
        if (!project_path_put(args->path, entry[at].name, row.path))
        {
            continue;
        }
        // a path is shorter than PATH_MAX_LEN, which an unsigned int holds
        row.name_at =
            (args->path[0] == '\0')
                ? 0u
                : (unsigned int)EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = args->path, .cap = PATH_MAX_LEN) + 1u;
        row.open = row.dir && (project_open_at(row.path) < s_open_count);
        (void)EMBED_CALL(g_platform_guard->movable_buf_write, CarcerMovableCfg, .cell = s_rows,
                         .offset = (embed_word)s_count * EMBED_SIZEOF(row), .src = &row, .bytes = EMBED_SIZEOF(row));
        s_count += 1u;
        if (row.open)
        {
            EMBED_CALL(project_folder_put, ProjectFolder, .path = row.path, .depth = args->depth + 1u);
        }
    }
    g_platform_guard->buf_release(entry, g_r2d_owner);
}

// the cell of the rows given back
static void project_rows_release(void)
{
    if (s_rows != EMBED_NULL)
    {
        (void)g_platform_guard->movable_buf_release(s_rows, g_r2d_owner);
    }
    s_rows = EMBED_NULL;
    s_capacity = 0u;
    s_count = 0u;
}

// the rows listed again where they are out of date
static void project_listed(void)
{
    if (!s_stale || (s_root[0] == '\0'))
    {
        return;
    }
    s_stale = 0;
    project_rows_release();
    unsigned int count = project_folder_count("");
    for (unsigned int at = 0u; at < s_open_count; at += 1u)
    {
        count += project_folder_count(s_open[at]);
    }
    if (count == 0u)
    {
        return;
    }
    s_rows = g_platform_guard->movable_buf_alloc((unsigned long long)count * EMBED_SIZEOF(R2dProjectRow), g_r2d_owner);
    if (s_rows == EMBED_NULL)
    {
        // the next read tries again
        s_stale = 1;
        return;
    }
    s_capacity = count;
    EMBED_CALL(project_folder_put, ProjectFolder, .path = "", .depth = 0u);
}

void r2d_project_begun(const R2dProjectCfg *args)
{
    project_rows_release();
    s_open_count = 0u;
    s_stale = 1;
    (void)EMBED_CALL(cellul.copy, CatenaFinitaCfg, .dst = s_root, .src = args->root, .cap = EMBED_SIZEOF(s_root));
}

unsigned int r2d_project_rows(const R2dProjectCfg *args)
{
    (void)args;
    project_listed();
    return s_count;
}

int r2d_project_row(const R2dProjectCfg *args)
{
    project_listed();
    if (args->at >= s_count)
    {
        return 0;
    }
    return EMBED_CALL(g_platform_guard->movable_buf_read, CarcerMovableCfg, .cell = s_rows,
                      .offset = (embed_word)args->at * EMBED_SIZEOF(*args->row_out), .dst = args->row_out,
                      .bytes = EMBED_SIZEOF(*args->row_out)) != 0;
}

int r2d_project_opened(const R2dProjectCfg *args)
{
    const unsigned int at = project_open_at(args->path);
    const int open = at < s_open_count;
    if (open == args->open)
    {
        return 1;
    }
    if (open)
    {
        // the last open folder takes the place of the closed one
        s_open_count -= 1u;
        (void)EMBED_CALL(memor.move_down, MemoriaCfg, .dst = s_open[at], .src = s_open[s_open_count],
                         .bytes = EMBED_SIZEOF(s_open[at]));
        s_stale = 1;
        return 1;
    }
    if (s_open_count == R2D_PROJECT_OPEN)
    {
        return 0;
    }
    (void)EMBED_CALL(cellul.copy, CatenaFinitaCfg, .dst = s_open[s_open_count], .src = args->path, .cap = PATH_MAX_LEN);
    s_open_count += 1u;
    s_stale = 1;
    return 1;
}

void r2d_project_stale(const R2dProjectCfg *args)
{
    (void)args;
    s_stale = 1;
}

void r2d_project_ended(const R2dProjectCfg *args)
{
    (void)args;
    project_rows_release();
    s_open_count = 0u;
    s_root[0] = '\0';
    s_stale = 0;
}
