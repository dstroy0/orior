// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// view_files.c: the files open as views, which are the window's tabs. The call reads a file where it opens. It stores
// its text whole or paged under a key of its path's own, and applies its grammar. Then it opens the file's view on the
// text at the editor's size.
//
// The session is the views' paths in order, a line each, with the displayed one's first. The call saves it in orior's
// folder under a key of the tree's own.
#include "../../../../includes/editor/view.h"
#include "../../../../includes/command_line/cli_internal_calls.h"

#include "../../../../includes/pool/pool.h"
#include "../../../../includes/messages/messages.h"
#include "../../../../includes/plugins/plugins.h"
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
    CliPosition *place;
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
        const unsigned long long after = EMBED_CALL(cli_text_at_size_classes.back_any, CliTextAtSizeClassesCfg,
                                                    .text = args->path, .at = length, .set = ":");
        reading = (after > 1ULL) && (after < length) &&
                  (EMBED_CALL(cli_text_at_size_classes.end_class, CliTextAtSizeClassesCfg, .text = args->path,
                              .at = after, .size = length, .classes = CLI_TEXT_DIGITS, .set = "") == length);
        if (reading)
        {
            numbers[found] = EMBED_CALL(cli_text_at_size.number, CliTextAtSizeCfg, .text = args->path, .at = after,
                                        .size = length, .end = NULL);
            found += 1u;
            length = after - 1ULL;
        }
    }
    // the last number that the call read is the column where it read two, and the line where it read one
    const unsigned long long line = (found == 2u) ? numbers[1] : numbers[0];
    const unsigned long long col = (found == 2u) ? numbers[0] : 1ULL;
    *args->place = (CliPosition){(line != 0ULL) ? (line - 1ULL) : 0ULL, (col != 0ULL) ? (col - 1ULL) : 0ULL};
    return length;
}

// the bytes of `path` from the tree's top where it is a whole path inside the tree, into `relative`, sized for
// CLI_PATH_MAX_LEN. The call returns how many. A path that is not whole is from the tree's top already
EMBED_INLINE unsigned long long view_files_relative(const ViewFilesCtx *args)
{
    const char *const path = args->path;
    const int whole = EMBED_CALL(cli_path_internal.top, CliPathCtx, .path = path) != 0ULL;
    char full[CLI_PATH_MAX_LEN];
    if (whole && (args->root != NULL) &&
        EMBED_CALL(query_capacity_path_internal.path_full, QueryCapacityPathCtx, .path = path, .full = full,
                   .capacity = sizeof(full)))
    {
        EMBED_CALL(cli_path_root_internal.relative, CliPathRootCtx, .path = full, .root = args->root,
                   .relative_out = args->relative);
    }
    else
    {
        VerbaLinea line = {args->relative, CLI_PATH_MAX_LEN, 0ULL};
        mmgr_line_put(&line, path);
        (void)mmgr_line_finish(&line);
    }
    return cellul.len(&(CatenaFinitaCfg){.src = args->relative, .cap = CLI_PATH_MAX_LEN});
}

// the view whose path is `length` bytes at `path`, or -1
EMBED_INLINE int view_files_by_path(const ViewFilesCtx *args)
{
    const unsigned int count = cli_view_count();
    char path[CLI_PATH_MAX_LEN];
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        if (cli_view_path_at(&(CliViewAtCfg){.at = at, .path_out = path}) &&
            (cellul.len(&(CatenaFinitaCfg){.src = path, .cap = CLI_PATH_MAX_LEN}) == args->length) &&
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
    char text[CLI_ERR_MSG_MAX_LEN];
    VerbaLinea line = {text, sizeof(text), 0ULL};
    cli_message_put(&(CliMessageCfg){.id = "view-files.grammar-not-stored",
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
    char id[CLI_NAME_MAX_LEN];
    char grammar[CLI_NAME_MAX_LEN];
    char why[CLI_ERR_MSG_MAX_LEN];
    VerbaLinea err_msg = {why, sizeof(why), 0ULL};
    const int known = EMBED_CALL(cli_plugins_languages_path.language_for, CliPluginsLanguagesPathCfg,
                                 .path = args->path, .id_out = id);
    grammar[0] = '\0';
    if (known && !EMBED_CALL(cli_plugins_id_key.grammar_store, CliPluginsIdKeyCfg, .id = id, .key = grammar,
                             .err_msg = &err_msg))
    {
        grammar[0] = '\0';
        EMBED_CALL(view_files_uncolored, ViewFilesCtx, .path = args->path, .id = id, .why = &err_msg);
    }
    (void)EMBED_CALL(cli_document_key_grammar.colored_by, CliDocumentKeyGrammarCfg, .key = args->key,
                     .grammar = grammar);
}

int cli_view_file_open(const char *root, const char *path, unsigned int rows, unsigned int columns,
                       const CliPosition *place, VerbaLinea *err_msg)
{
    // the path less the line and the column that it ends in, which put the cursor where the call gets no place
    char path_read[CLI_PATH_MAX_LEN];
    VerbaLinea copied = {path_read, sizeof(path_read), 0ULL};
    mmgr_line_put(&copied, path);
    if (mmgr_line_finish(&copied) == 0ULL)
    {
        mmgr_line_put(err_msg, cli_message("view-files.path-longer-than-path"));
        return -1;
    }
    const unsigned long long whole = cellul.len(&(CatenaFinitaCfg){.src = path_read, .cap = sizeof(path_read)});
    CliPosition read = {0ULL, 0ULL};
    const unsigned long long before =
        EMBED_CALL(view_files_place, ViewFilesCtx, .path = path_read, .length = whole, .place = &read);
    path_read[before] = '\0';
    const CliPosition *const placed_at = (place != NULL) ? place : ((before != whole) ? &read : NULL);
    char relative[CLI_PATH_MAX_LEN];
    const unsigned long long length =
        EMBED_CALL(view_files_relative, ViewFilesCtx, .root = root, .path = path_read, .relative = relative);
    int at = EMBED_CALL(view_files_by_path, ViewFilesCtx, .path = relative, .length = length);
    char key[CLI_PATH_MAX_LEN + sizeof(CLI_VIEW_KEY_HEAD)];
    VerbaLinea keyed = {key, sizeof(key), 0ULL};
    mmgr_line_put(&keyed, CLI_VIEW_KEY_HEAD);
    mmgr_line_put(&keyed, relative);
    if ((at < 0) && (mmgr_line_finish(&keyed) != 0ULL))
    {
        const unsigned int opened = EMBED_CALL(cli_files_opening.open, CliFilesOpenCfg, .root = root, .file = relative,
                                               .key = key, .err_msg = err_msg);
        if (opened == CLI_FILES_OPEN_WAITS)
        {
            return CLI_VIEW_FILE_WAITS;
        }
        if ((opened != CLI_FILES_OPEN_WHOLE) && (opened != CLI_FILES_OPEN_PAGED))
        {
            return -1;
        }
        if (opened == CLI_FILES_OPEN_PAGED)
        {
            (void)EMBED_CALL(cli_document_key_from.page, CliDocumentKeyFromCfg, .key = key, .from = 0ULL,
                             .to = rows + 1ULL);
        }
        else
        {
            (void)EMBED_CALL(cli_document_key_from.cache, CliDocumentKeyFromCfg, .key = key, .from = 0ULL,
                             .to = rows + 1ULL);
        }
        EMBED_CALL(view_files_colored, ViewFilesCtx, .key = key, .path = relative);
        if (!EMBED_CALL(cli_view_table.open, CliViewCfg, .key = key, .path = relative))
        {
            EMBED_CALL(cli_document.release, CliDocumentCfg, .key = key);
            cli_message_put(&(CliMessageCfg){.id = "view-files.no-view-could-opened",
                                             .out = err_msg,
                                             .names = (const char *const[]){"relative"},
                                             .values = (const char *const[]){relative},
                                             .count = 1u});
            return -1;
        }
        const CliViewInput sized = {.type = CLI_VIEW_SIZE, .rows = rows, .columns = columns};
        (void)EMBED_CALL(cli_view_input_table.input, CliViewInputCfg, .key = key, .input = &sized, .err_msg = err_msg);
        // the view opened is last in the table, which is fewer than an int counts
        at = (int)cli_view_count() - 1;
    }
    if (at < 0)
    {
        return -1;
    }
    // the view is among the views
    cli_view_show(&(CliViewAtCfg){.at = (unsigned int)at});
    char opened_key[CLI_NAME_MAX_LEN];
    if ((placed_at != NULL) && cli_view_key(&(CliViewAtCfg){.at = (unsigned int)at, .key_out = opened_key}))
    {
        const CliViewInput placed = {.type = CLI_VIEW_POSITION, .row = placed_at->line, .column = placed_at->col};
        (void)EMBED_CALL(cli_view_input_table.input, CliViewInputCfg, .key = opened_key, .input = &placed,
                         .err_msg = err_msg);
    }
    return at;
}

void cli_view_file_close(const CliViewAtCfg *args)
{
    char key[CLI_NAME_MAX_LEN];
    if (!cli_view_key(&(CliViewAtCfg){.at = args->at, .key_out = key}))
    {
        return;
    }
    EMBED_CALL(cli_view_table.close, CliViewCfg, .key = key);
    EMBED_CALL(cli_document.release, CliDocumentCfg, .key = key);
}

void cli_view_session_save(const CliViewAtCfg *args)
{
    char folder[CLI_PATH_MAX_LEN];
    if ((args->root == NULL) || !EMBED_CALL(cli_folder_internal.home_folder, CliFolderCtx, .folder_out = folder))
    {
        return;
    }
    const unsigned int count = cli_view_count();
    const int displayed = cli_view_displayed();
    unsigned long long bytes = 2ULL;
    char path[CLI_PATH_MAX_LEN];
    // each line: its path, and where its tab is in a group, a tab, the group, a tab and 1 or 0 for its fold
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        bytes += (cli_view_path_at(&(CliViewAtCfg){.at = at, .path_out = path})
                      ? cellul.len(&(CatenaFinitaCfg){.src = path, .cap = CLI_PATH_MAX_LEN})
                      : 0ULL) +
                 CLI_VIEW_GROUP + 4ULL;
    }
    // the view displayed is among the views
    char displayed_path[CLI_PATH_MAX_LEN];
    if ((displayed < 0) ||
        !cli_view_path_at(&(CliViewAtCfg){.at = (unsigned int)displayed, .path_out = displayed_path}))
    {
        displayed_path[0] = '\0';
    }
    bytes += cellul.len(&(CatenaFinitaCfg){.src = displayed_path, .cap = CLI_PATH_MAX_LEN});
    char *const cell = g_platform_guard->temporary_buf_alloc(bytes, g_cli_views_owner);
    if (cell == NULL)
    {
        return;
    }
    VerbaLinea text = {cell, bytes, 0ULL};
    mmgr_line_put(&text, displayed_path);
    mmgr_line_ch(&text, '\n');
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        if (cli_view_path_at(&(CliViewAtCfg){.at = at, .path_out = path}))
        {
            mmgr_line_put(&text, path);
        }
        char group[CLI_VIEW_GROUP];
        if (cli_view_group_at(&(CliViewAtCfg){.at = at, .group_out = group}) && (group[0] != '\0'))
        {
            mmgr_line_ch(&text, '\t');
            mmgr_line_put(&text, group);
            mmgr_line_ch(&text, '\t');
            mmgr_line_ch(&text, cli_view_folded(&(CliViewAtCfg){.at = at}) ? '1' : '0');
        }
        mmgr_line_ch(&text, '\n');
    }
    (void)mmgr_line_finish(&text);
    char key[CLI_PATH_MAX_LEN + sizeof(CLI_VIEW_SESSION_KEY)];
    VerbaLinea keyed = {key, sizeof(key), 0ULL};
    mmgr_line_put(&keyed, CLI_VIEW_SESSION_KEY);
    mmgr_line_put(&keyed, args->root);
    char why[CLI_ERR_MSG_MAX_LEN];
    VerbaLinea err_msg = {why, sizeof(why), 0ULL};
    if (mmgr_line_finish(&keyed) != 0ULL)
    {
        (void)cli_state_value_save(
            &(CliStateValueCfg){.folder = folder, .key = key, .value = cell, .err_msg = &err_msg});
    }
    g_platform_guard->buf_release(cell, g_cli_views_owner);
}

void cli_view_session_restore(const char *root, const CliStateEntries *entries, unsigned int rows, unsigned int columns)
{
    char key[CLI_PATH_MAX_LEN + sizeof(CLI_VIEW_SESSION_KEY)];
    VerbaLinea keyed = {key, sizeof(key), 0ULL};
    mmgr_line_put(&keyed, CLI_VIEW_SESSION_KEY);
    mmgr_line_put(&keyed, (root != NULL) ? root : "");
    // the session's text read out of the entries' cell into a cell of this call
    const unsigned long long size = (mmgr_line_finish(&keyed) != 0ULL)
                                        ? cli_state_entry_size(&(CliStateEntryCfg){.entries = entries, .key = key})
                                        : CLI_STATE_NONE;
    char *const session =
        (size != CLI_STATE_NONE) ? g_platform_guard->temporary_buf_alloc(size + 1ULL, g_cli_editor_owner) : NULL;
    if ((session == NULL) || (cli_state_entry_value(&(CliStateEntryCfg){
                                  .entries = entries, .key = key, .out = session, .capacity = size + 1ULL}) == NULL))
    {
        g_platform_guard->buf_release(session, g_cli_editor_owner);
        return;
    }
    char why[CLI_ERR_MSG_MAX_LEN];
    const unsigned long long displayed_end = EMBED_CALL(cli_text_at_size_classes.to_any, CliTextAtSizeClassesCfg,
                                                        .text = session, .at = 0ULL, .size = size, .set = "\n");
    for (unsigned long long at = displayed_end + 1ULL; at < size;)
    {
        const unsigned long long end = EMBED_CALL(cli_text_at_size_classes.to_any, CliTextAtSizeClassesCfg,
                                                  .text = session, .at = at, .size = size, .set = "\n");
        // the path up to a tab, then the group up to the next tab, then the fold's digit
        const unsigned long long path_end = EMBED_CALL(cli_text_at_size_classes.to_any, CliTextAtSizeClassesCfg,
                                                       .text = session, .at = at, .size = end, .set = "\t");
        const unsigned long long group_end =
            (path_end < end) ? EMBED_CALL(cli_text_at_size_classes.to_any, CliTextAtSizeClassesCfg, .text = session,
                                          .at = path_end + 1ULL, .size = end, .set = "\t")
                             : end;
        char path[CLI_PATH_MAX_LEN];
        VerbaLinea line = {path, sizeof(path), 0ULL};
        mmgr_line_put_n(&line, session + at, path_end - at);
        char group[CLI_VIEW_GROUP];
        VerbaLinea grouped = {group, sizeof(group), 0ULL};
        mmgr_line_put_n(&grouped, session + path_end + ((path_end < end) ? 1ULL : 0ULL),
                        (path_end < end) ? (group_end - path_end - 1ULL) : 0ULL);
        const int folded = (group_end + 1ULL < end) && (session[group_end + 1ULL] == '1');
        VerbaLinea err_msg = {why, sizeof(why), 0ULL};
        if ((path_end > at) && (mmgr_line_finish(&line) != 0ULL))
        {
            const int opened = cli_view_file_open(root, path, rows, columns, NULL, &err_msg);
            // a group past its bound reads as none
            if ((opened >= 0) && (mmgr_line_finish(&grouped) != 0ULL))
            {
                cli_view_group_set(&(CliViewAtCfg){.at = (unsigned int)opened, .group = group, .on = folded});
            }
        }
        at = end + 1ULL;
    }
    char displayed[CLI_PATH_MAX_LEN];
    VerbaLinea line = {displayed, sizeof(displayed), 0ULL};
    mmgr_line_put_n(&line, session, displayed_end);
    VerbaLinea err_msg = {why, sizeof(why), 0ULL};
    if ((displayed_end != 0ULL) && (mmgr_line_finish(&line) != 0ULL))
    {
        (void)cli_view_file_open(root, displayed, rows, columns, NULL, &err_msg);
    }
    g_platform_guard->buf_release(session, g_cli_editor_owner);
}
