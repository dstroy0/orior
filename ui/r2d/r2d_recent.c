// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// r2d_recent.c: the recent projects of Spine, in the menu File. A file in orior's folder has the whole path of each one
// on a line of its own, the newest first. Each r2d reads the file again before it writes it, and as the menu opens
#include "r2d_parts.h"

// the file of the paths in orior's folder, and its folder
#define RECENT_FOLDER "/r2d"
#define RECENT_FILE "/recent.txt"
// the name of the rows in the catalog of the commands, and the command that a row runs on its path
#define RECENT_ROWS "recent-projects"
#define RECENT_COMMAND "open-project"
// the projects that the file has at most, and the bytes of the file at most
#define RECENT_MOST 10u
#define RECENT_BYTES (RECENT_MOST * PATH_MAX_LEN)

// the path of the file into `path`, with its folder made where `makes` is 1. 1, or 0 where there is no such path
static int recent_named(char *path, int makes)
{
    char folder[PATH_MAX_LEN];
    char home[PATH_MAX_LEN];
    if (!EMBED_CALL(folder_internal.home_folder, FolderCtx, .folder_out = home))
    {
        return 0;
    }
    VerbaLinea line = mmgr_line_over(folder, EMBED_SIZEOF(folder));
    mmgr_line_put(&line, home);
    mmgr_line_put(&line, RECENT_FOLDER);
    const int fits = mmgr_line_ok(&line);
    (void)mmgr_line_finish(&line);
    line = mmgr_line_over(path, PATH_MAX_LEN);
    mmgr_line_put(&line, folder);
    mmgr_line_put(&line, RECENT_FILE);
    const int named = fits && mmgr_line_ok(&line);
    (void)mmgr_line_finish(&line);
    return named && (!makes || platform_folders_made(folder, 0755u));
}

// The file read into a temporary cell, with its bytes into `size_out`. EMBED_NULL where the file is not there, is empty
// or is longer than this file writes one. The caller gives the cell back
static char *recent_read(const char *path, unsigned long long *size_out)
{
    unsigned long long size = 0ULL;
    *size_out = 0ULL;
    if (!platform_file_size(path, &size) || (size == 0ULL) || (size > RECENT_BYTES))
    {
        return EMBED_NULL;
    }
    char *const text = g_platform_guard->temporary_buf_alloc((embed_word)size, g_r2d_owner);
    if ((text != EMBED_NULL) && (!platform_file_read(path, text, size, size_out) || (*size_out != size)))
    {
        *size_out = 0ULL;
    }
    return text;
}

// The line from the byte `at` of the text of `size` bytes: its bytes with no end
static embed_word recent_line(const char *text, embed_word size, embed_word at)
{
    const char *const end = EMBED_CALL(cellul.chr, CatenaFinitaCfg, .src = text + at, .cap = size - at, .byte = '\n');
    // the end lies inside the text, at or after the start of the line
    return (end != EMBED_NULL) ? (embed_word)(end - (text + at)) : (size - at);
}

void r2d_recent_put(const char *path)
{
    char file[PATH_MAX_LEN];
    char full[PATH_MAX_LEN];
    if (!EMBED_CALL(query_capacity_path_internal.path_full, QueryCapacityPathCtx, .path = path, .full = full,
                    .capacity = EMBED_SIZEOF(full)) ||
        !recent_named(file, 1))
    {
        return;
    }
    const embed_word length = EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = full, .cap = EMBED_SIZEOF(full));
    // a path with an end of a line in it has no line of its own
    if (recent_line(full, length, 0u) != length)
    {
        return;
    }
    unsigned long long read = 0ULL;
    char *const text = recent_read(file, &read);
    char *const out = g_platform_guard->temporary_buf_alloc(RECENT_BYTES, g_r2d_owner);
    if (out != EMBED_NULL)
    {
        VerbaLinea line = mmgr_line_over(out, RECENT_BYTES);
        mmgr_line_put(&line, full);
        mmgr_line_ch(&line, '\n');
        // the file is under RECENT_BYTES, and a size counts it
        const embed_word size = (embed_word)read;
        unsigned int count = 1u;
        for (embed_word at = 0u; (at < size) && (count < RECENT_MOST);)
        {
            const embed_word bytes = recent_line(text, size, at);
            const int same = (bytes == length) &&
                             (EMBED_CALL(memor.cmp, MemoriaCfg, .src = text + at, .other = full, .bytes = bytes) == 0);
            if (!same && (bytes != 0u))
            {
                (void)mmgr_line_put_n(&line, text + at, bytes);
                mmgr_line_ch(&line, '\n');
                count += 1u;
            }
            at += bytes + 1u;
        }
        const int fits = mmgr_line_ok(&line);
        const unsigned long long made = line.at;
        // a file that does not write leaves the menu as it was, and the project opens all the same
        (void)(fits && platform_file_written(file, out, made));
        g_platform_guard->buf_release(out, g_r2d_owner);
    }
    if (text != EMBED_NULL)
    {
        g_platform_guard->buf_release(text, g_r2d_owner);
    }
}

void r2d_recent_filled(const char *name)
{
    char file[PATH_MAX_LEN];
    unsigned long long read = 0ULL;
    if (!EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = name, .other = RECENT_ROWS, .cap = LABEL_MAX_LEN) ||
        !recent_named(file, 0))
    {
        return;
    }
    char *const text = recent_read(file, &read);
    // the file is under RECENT_BYTES, and a size counts it
    const embed_word size = (embed_word)read;
    for (embed_word at = 0u; at < size;)
    {
        char path[PATH_MAX_LEN];
        const embed_word bytes = recent_line(text, size, at);
        VerbaLinea line = mmgr_line_over(path, EMBED_SIZEOF(path));
        (void)mmgr_line_put_n(&line, text + at, bytes);
        const int fits = mmgr_line_ok(&line);
        (void)mmgr_line_finish(&line);
        unsigned long long there = 0ULL;
        // a project that is not there has no row
        if (fits && platform_file_size(path, &there))
        {
            // a long path shows its end, which has the name
            const embed_word cut = (bytes >= LABEL_MAX_LEN) ? (bytes - (LABEL_MAX_LEN - 1u)) : 0u;
            menus_own_row(&(MenusCfg){.item = &(CommandLineItem){.label = path + cut,
                                                                 .command = RECENT_COMMAND,
                                                                 .keys = "",
                                                                 .args = path,
                                                                 .needs = "",
                                                                 .checks = ""}});
        }
        at += bytes + 1u;
    }
    if (text != EMBED_NULL)
    {
        g_platform_guard->buf_release(text, g_r2d_owner);
    }
}
