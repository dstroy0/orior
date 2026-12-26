// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// view_files.c: the files open as views, which are the window's tabs. The call reads a file where it opens. It stores
// its text whole or paged under a key of its path's own, and applies its grammar. Then it opens the file's view on the
// text at the editor's size.
//
// The session is the views' paths in order, a line each, with the displayed one's first. The call saves it in orior's
// folder under a key of the tree's own.
#include "../../../../includes/develop/editor/view.h"
#include "../../../../includes/program/command_line/command_line_base_calls.h"

#include "../../../../includes/base/pool/pool.h"
#include "../../../../includes/program/plugins/plugins.h"
#include "../../../../includes/text/messages/messages.h"
#include "../../../../includes/text/text.h"
#include "files.h"

// the key in orior's folder that holds the session, with the tree's folder after it
#define CLI_VIEW_SESSION_KEY "window.session."

typedef struct
{
    const char *root;
    const char *path;
    const char *key;
    char *relative;
    unsigned long long length;
    unsigned int rows;
    Position *place;
    const char *id;
    const VerbaLinea *why;
} ViewFilesCtx;

// the line and the column that the `length` bytes at `path` end in, each a colon and digits counted from 1. They go as
// a place counted from 0 into `place`, and a line alone goes to the line's start. The call returns how many bytes are
// before them, `length` where the bytes end in no colon and digits
EMBED_INLINE unsigned long long view_files_place(const ViewFilesCtx *args)
{
    unsigned long long length = args->length;
    unsigned long long numbers[2] = {0ULL, 0ULL};
    unsigned int found = 0u;
    int reading = 1;
    while (reading && (found < 2u))
    {
        const unsigned long long after = EMBED_CALL(text_at_size_classes.back_any, TextAtSizeClassesCfg,
                                                    .text = args->path, .at = length, .set = ":");
        reading = (after > 1ULL) && (after < length) &&
                  (EMBED_CALL(text_at_size_classes.end_class, TextAtSizeClassesCfg, .text = args->path, .at = after,
                              .size = length, .classes = TEXT_DIGITS, .set = "") == length);
        if (reading)
        {
            numbers[found] = EMBED_CALL(text_at_size.number, TextAtSizeCfg, .text = args->path, .at = after,
                                        .size = length, .end = NULL);
            found += 1u;
            length = after - 1ULL;
        }
    }
    // the last number that the call read is the column where it read two, and the line where it read one
    const unsigned long long line = (found == 2u) ? numbers[1] : numbers[0];
    const unsigned long long col = (found == 2u) ? numbers[0] : 1ULL;
    *args->place = (Position){(line != 0ULL) ? (line - 1ULL) : 0ULL, (col != 0ULL) ? (col - 1ULL) : 0ULL};
    return length;
}

// the bytes of `path` from the tree's top where it is a whole path inside the tree, into `relative`, sized for
// PATH_MAX_LEN. The call returns how many. A path that is not whole is from the tree's top already
EMBED_INLINE unsigned long long view_files_relative(const ViewFilesCtx *args)
{
    const char *const path = args->path;
    const int whole = EMBED_CALL(path_internal.top, CommandLinePathCtx, .path = path) != 0ULL;
    char full[PATH_MAX_LEN];
    if (whole && (args->root != NULL) &&
        EMBED_CALL(query_capacity_path_internal.path_full, QueryCapacityPathCtx, .path = path, .full = full,
                   .capacity = sizeof(full)))
    {
        EMBED_CALL(path_root_internal.relative, PathRootCtx, .path = full, .root = args->root,
                   .relative_out = args->relative);
    }
    else
    {
        VerbaLinea line = {args->relative, PATH_MAX_LEN, 0ULL};
        mmgr_line_put(&line, path);
        (void)mmgr_line_finish(&line);
    }
    return cellul.len(&(CatenaFinitaCfg){.src = args->relative, .cap = PATH_MAX_LEN});
}

// the view whose path is `length` bytes at `path`, or -1
EMBED_INLINE int view_files_by_path(const ViewFilesCtx *args)
{
    const unsigned int count = editor_view_count();
    char path[PATH_MAX_LEN];
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        if (view_path_at(&(ViewAtCfg){.at = at, .path_out = path}) &&
            (cellul.len(&(CatenaFinitaCfg){.src = path, .cap = PATH_MAX_LEN}) == args->length) &&
            (memor.cmp(&(MemoriaCfg){.src = path, .other = args->path, .bytes = args->length}) == 0))
        {
            // the views are fewer than an int counts
            return (int)at;
        }
    }
    return -1;
}

// The grammar of the language `id` did not store for the file at `path`. The error stream gets one line that names the
// file, the language and the reason. Thus the window's log shows why the file has no colors
EMBED_INLINE void view_files_uncolored(const ViewFilesCtx *args)
{
    char text[ERR_MSG_MAX_LEN];
    VerbaLinea line = {text, sizeof(text), 0ULL};
    command_line_message_put(&(MessageCfg){.id = "view-files.grammar-not-stored",
                                           .out = &line,
                                           .names = (const char *const[]){"id", "path"},
                                           .values = (const char *const[]){args->id, args->path},
                                           .count = 2u});
    mmgr_line_put_n(&line, args->why->out, args->why->at);
    mmgr_line_ch(&line, '\n');
    EMBED_CALL(query_errors_internal.terminal_write, QueryErrorsCtx, .errors = 1, .text = text,
               .length = mmgr_line_finish(&line));
}

// the text under `key` set to color by the grammar of the language its path is of
EMBED_INLINE void view_files_colored(const ViewFilesCtx *args)
{
    char id[NAME_MAX_LEN];
    char grammar[NAME_MAX_LEN];
    char why[ERR_MSG_MAX_LEN];
    VerbaLinea err_msg = {why, sizeof(why), 0ULL};
    const int known =
        EMBED_CALL(plugins_languages_path.language_for, PluginsLanguagesPathCfg, .path = args->path, .id_out = id);
    grammar[0] = '\0';
    if (known &&
        !EMBED_CALL(plugins_id_key.grammar_store, PluginsIdKeyCfg, .id = id, .key = grammar, .err_msg = &err_msg))
    {
        grammar[0] = '\0';
        EMBED_CALL(view_files_uncolored, ViewFilesCtx, .path = args->path, .id = id, .why = &err_msg);
    }
    (void)EMBED_CALL(document_key_grammar.colored_by, DocumentKeyGrammarCfg, .key = args->key, .grammar = grammar);
}

// what a byte of the size of a file adds to its mark, an odd number that spreads the sizes over the times
#define VIEW_FILE_SIZE_SPREAD 0x9e3779b97f4a7c15ULL

int view_file_mark(const char *full, unsigned long long *mark)
{
    unsigned long long time_us = 0ULL;
    unsigned long long size = 0ULL;
    if (!platform_file_modified(full, &time_us) || !platform_file_size(full, &size))
    {
        return 0;
    }
    *mark = time_us + (size * VIEW_FILE_SIZE_SPREAD);
    return 1;
}

// the mark of the file at `relative` under `root` kept with its view, as the open read the file
static void view_files_marked(const char *root, const char *relative, const char *key)
{
    char full[PATH_MAX_LEN];
    unsigned long long mark = 0ULL;
    EMBED_CALL(root_internal.full, JupyterRootCtx, .root = root, .relative = relative, .joined = full);
    (void)view_file_mark(full, &mark);
    (void)view_disk_mark(&(ViewDiskCfg){.key = key, .mark = mark});
}

int view_file_reread(const ViewAtCfg *args)
{
    char key[NAME_MAX_LEN];
    char relative[PATH_MAX_LEN];
    char why[ERR_MSG_MAX_LEN];
    VerbaLinea err_msg = {why, sizeof(why), 0ULL};
    if (!editor_view_key(&(ViewAtCfg){.at = args->at, .key_out = key}) ||
        !view_path_at(&(ViewAtCfg){.at = args->at, .path_out = relative}))
    {
        return 0;
    }
    EMBED_CALL(editor_document.release, DocumentCfg, .key = key);
    const unsigned int opened = EMBED_CALL(cli_files_opening.open, CliFilesOpenCfg, .root = args->root,
                                           .file = relative, .key = key, .err_msg = &err_msg);
    if (opened != CLI_FILES_OPEN_PAGED)
    {
        return 0;
    }
    (void)EMBED_CALL(document_key_from.page, DocumentKeyFromCfg, .key = key, .from = 0ULL, .to = 1ULL);
    EMBED_CALL(view_files_colored, ViewFilesCtx, .key = key, .path = relative);
    view_files_marked(args->root, relative, key);
    return 1;
}

int view_file_open(const char *root, const char *path, unsigned int rows, unsigned int columns, const Position *place,
                   VerbaLinea *err_msg)
{
    // the path less the line and the column that it ends in, which put the cursor where the call gets no place
    char path_read[PATH_MAX_LEN];
    VerbaLinea copied = {path_read, sizeof(path_read), 0ULL};
    mmgr_line_put(&copied, path);
    if (mmgr_line_finish(&copied) == 0ULL)
    {
        mmgr_line_put(err_msg, command_line_message("view-files.path-longer-than-path"));
        return -1;
    }
    const unsigned long long whole = cellul.len(&(CatenaFinitaCfg){.src = path_read, .cap = sizeof(path_read)});
    Position read = {0ULL, 0ULL};
    const unsigned long long before =
        EMBED_CALL(view_files_place, ViewFilesCtx, .path = path_read, .length = whole, .place = &read);
    path_read[before] = '\0';
    const Position *const placed_at = (place != NULL) ? place : ((before != whole) ? &read : NULL);
    char relative[PATH_MAX_LEN];
    const unsigned long long length =
        EMBED_CALL(view_files_relative, ViewFilesCtx, .root = root, .path = path_read, .relative = relative);
    int at = EMBED_CALL(view_files_by_path, ViewFilesCtx, .path = relative, .length = length);
    char key[PATH_MAX_LEN + sizeof(VIEW_KEY_HEAD)];
    VerbaLinea keyed = {key, sizeof(key), 0ULL};
    mmgr_line_put(&keyed, VIEW_KEY_HEAD);
    mmgr_line_put(&keyed, relative);
    if ((at < 0) && (mmgr_line_finish(&keyed) != 0ULL))
    {
        const unsigned int opened = EMBED_CALL(cli_files_opening.open, CliFilesOpenCfg, .root = root, .file = relative,
                                               .key = key, .err_msg = err_msg);
        if (opened == CLI_FILES_OPEN_WAITS)
        {
            return VIEW_FILE_WAITS;
        }
        if ((opened != CLI_FILES_OPEN_WHOLE) && (opened != CLI_FILES_OPEN_PAGED) && (opened != CLI_FILES_OPEN_PAGES))
        {
            return -1;
        }
        if (opened == CLI_FILES_OPEN_PAGED)
        {
            (void)EMBED_CALL(document_key_from.page, DocumentKeyFromCfg, .key = key, .from = 0ULL, .to = rows + 1ULL);
        }
        else
        {
            (void)EMBED_CALL(document_key_from.cache, DocumentKeyFromCfg, .key = key, .from = 0ULL, .to = rows + 1ULL);
        }
        EMBED_CALL(view_files_colored, ViewFilesCtx, .key = key, .path = relative);
        if (!EMBED_CALL(view_table.open, ViewCfg, .key = key, .path = relative))
        {
            EMBED_CALL(editor_document.release, DocumentCfg, .key = key);
            command_line_message_put(&(MessageCfg){.id = "view-files.no-view-could-opened",
                                                   .out = err_msg,
                                                   .names = (const char *const[]){"relative"},
                                                   .values = (const char *const[]){relative},
                                                   .count = 1u});
            return -1;
        }
        view_files_marked(root, relative, key);
        const ViewInput sized = {.type = VIEW_SIZE, .rows = rows, .columns = columns};
        (void)EMBED_CALL(view_input_table.input, ViewInputCfg, .key = key, .input = &sized, .err_msg = err_msg);
        // the view opened is last in the table, which is fewer than an int counts
        at = (int)editor_view_count() - 1;
    }
    if (at < 0)
    {
        return -1;
    }
    // the view is among the views
    view_show(&(ViewAtCfg){.at = (unsigned int)at});
    char opened_key[NAME_MAX_LEN];
    if ((placed_at != NULL) && editor_view_key(&(ViewAtCfg){.at = (unsigned int)at, .key_out = opened_key}))
    {
        const ViewInput placed = {.type = VIEW_POSITION, .row = placed_at->line, .column = placed_at->col};
        (void)EMBED_CALL(view_input_table.input, ViewInputCfg, .key = opened_key, .input = &placed, .err_msg = err_msg);
    }
    return at;
}

void view_file_close(const ViewAtCfg *args)
{
    char key[NAME_MAX_LEN];
    if (!editor_view_key(&(ViewAtCfg){.at = args->at, .key_out = key}))
    {
        return;
    }
    EMBED_CALL(view_table.close, ViewCfg, .key = key);
    EMBED_CALL(editor_document.release, DocumentCfg, .key = key);
}

void view_session_save(const ViewAtCfg *args)
{
    char folder[PATH_MAX_LEN];
    if ((args->root == NULL) || !EMBED_CALL(folder_internal.home_folder, FolderCtx, .folder_out = folder))
    {
        return;
    }
    const unsigned int count = editor_view_count();
    const int displayed = editor_view_displayed();
    unsigned long long bytes = 2ULL;
    char path[PATH_MAX_LEN];
    // each line: its path, and where its tab is in a group, a tab, the group, a tab and 1 or 0 for its fold
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        bytes += (view_path_at(&(ViewAtCfg){.at = at, .path_out = path})
                      ? cellul.len(&(CatenaFinitaCfg){.src = path, .cap = PATH_MAX_LEN})
                      : 0ULL) +
                 VIEW_GROUP + 4ULL;
    }
    // the view displayed is among the views
    char displayed_path[PATH_MAX_LEN];
    if ((displayed < 0) || !view_path_at(&(ViewAtCfg){.at = (unsigned int)displayed, .path_out = displayed_path}))
    {
        displayed_path[0] = '\0';
    }
    bytes += cellul.len(&(CatenaFinitaCfg){.src = displayed_path, .cap = PATH_MAX_LEN});
    char *const cell = g_platform_guard->temporary_buf_alloc(bytes, g_views_owner);
    if (cell == NULL)
    {
        return;
    }
    VerbaLinea text = {cell, bytes, 0ULL};
    mmgr_line_put(&text, displayed_path);
    mmgr_line_ch(&text, '\n');
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        if (view_path_at(&(ViewAtCfg){.at = at, .path_out = path}))
        {
            mmgr_line_put(&text, path);
        }
        char group[VIEW_GROUP];
        if (view_group_at(&(ViewAtCfg){.at = at, .group_out = group}) && (group[0] != '\0'))
        {
            mmgr_line_ch(&text, '\t');
            mmgr_line_put(&text, group);
            mmgr_line_ch(&text, '\t');
            mmgr_line_ch(&text, view_folded(&(ViewAtCfg){.at = at}) ? '1' : '0');
        }
        mmgr_line_ch(&text, '\n');
    }
    (void)mmgr_line_finish(&text);
    char key[PATH_MAX_LEN + sizeof(CLI_VIEW_SESSION_KEY)];
    VerbaLinea keyed = {key, sizeof(key), 0ULL};
    mmgr_line_put(&keyed, CLI_VIEW_SESSION_KEY);
    mmgr_line_put(&keyed, args->root);
    char why[ERR_MSG_MAX_LEN];
    VerbaLinea err_msg = {why, sizeof(why), 0ULL};
    if (mmgr_line_finish(&keyed) != 0ULL)
    {
        (void)state_value_save(&(StateValueCfg){.folder = folder, .key = key, .value = cell, .err_msg = &err_msg});
    }
    g_platform_guard->buf_release(cell, g_views_owner);
}

void view_session_restore(const char *root, const StateEntries *entries, unsigned int rows, unsigned int columns)
{
    char key[PATH_MAX_LEN + sizeof(CLI_VIEW_SESSION_KEY)];
    VerbaLinea keyed = {key, sizeof(key), 0ULL};
    mmgr_line_put(&keyed, CLI_VIEW_SESSION_KEY);
    mmgr_line_put(&keyed, (root != NULL) ? root : "");
    // the session's text read out of the entries' cell into a cell of this call
    const unsigned long long size = (mmgr_line_finish(&keyed) != 0ULL)
                                        ? state_entry_size(&(StateEntryCfg){.entries = entries, .key = key})
                                        : STATE_NONE;
    char *const session =
        (size != STATE_NONE) ? g_platform_guard->temporary_buf_alloc(size + 1ULL, g_editor_owner) : NULL;
    if ((session == NULL) || (state_entry_value(&(StateEntryCfg){
                                  .entries = entries, .key = key, .out = session, .capacity = size + 1ULL}) == NULL))
    {
        g_platform_guard->buf_release(session, g_editor_owner);
        return;
    }
    char why[ERR_MSG_MAX_LEN];
    const unsigned long long displayed_end = EMBED_CALL(text_at_size_classes.to_any, TextAtSizeClassesCfg,
                                                        .text = session, .at = 0ULL, .size = size, .set = "\n");
    for (unsigned long long at = displayed_end + 1ULL; at < size;)
    {
        const unsigned long long end = EMBED_CALL(text_at_size_classes.to_any, TextAtSizeClassesCfg, .text = session,
                                                  .at = at, .size = size, .set = "\n");
        // the path up to a tab, then the group up to the next tab, then the fold's digit
        const unsigned long long path_end = EMBED_CALL(text_at_size_classes.to_any, TextAtSizeClassesCfg,
                                                       .text = session, .at = at, .size = end, .set = "\t");
        const unsigned long long group_end =
            (path_end < end) ? EMBED_CALL(text_at_size_classes.to_any, TextAtSizeClassesCfg, .text = session,
                                          .at = path_end + 1ULL, .size = end, .set = "\t")
                             : end;
        char path[PATH_MAX_LEN];
        VerbaLinea line = {path, sizeof(path), 0ULL};
        mmgr_line_put_n(&line, session + at, path_end - at);
        char group[VIEW_GROUP];
        VerbaLinea grouped = {group, sizeof(group), 0ULL};
        mmgr_line_put_n(&grouped, session + path_end + ((path_end < end) ? 1ULL : 0ULL),
                        (path_end < end) ? (group_end - path_end - 1ULL) : 0ULL);
        const int folded = (group_end + 1ULL < end) && (session[group_end + 1ULL] == '1');
        VerbaLinea err_msg = {why, sizeof(why), 0ULL};
        if ((path_end > at) && (mmgr_line_finish(&line) != 0ULL))
        {
            const int opened = view_file_open(root, path, rows, columns, NULL, &err_msg);
            // a group past its bound reads as none
            if ((opened >= 0) && (mmgr_line_finish(&grouped) != 0ULL))
            {
                view_group_set(&(ViewAtCfg){.at = (unsigned int)opened, .group = group, .on = folded});
            }
        }
        at = end + 1ULL;
    }
    char displayed[PATH_MAX_LEN];
    VerbaLinea line = {displayed, sizeof(displayed), 0ULL};
    mmgr_line_put_n(&line, session, displayed_end);
    VerbaLinea err_msg = {why, sizeof(why), 0ULL};
    if ((displayed_end != 0ULL) && (mmgr_line_finish(&line) != 0ULL))
    {
        (void)view_file_open(root, displayed, rows, columns, NULL, &err_msg);
    }
    g_platform_guard->buf_release(session, g_editor_owner);
}
