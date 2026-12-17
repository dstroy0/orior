// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// toolchains_own.c: orior's own folder, and whether it is on the PATH. Also a folder added to the reader's own PATH and
// taken off it again. Last, a line of the reader's shell profiles, put in and taken out
#include "../../../../includes/messages/messages.h"
#include "../../../../includes/text/text.h"
#include "toolchains_internal.h"
#include "../command_line/cli_internal_calls.h"

int cli_toolchains_own(const CliToolchainsErrMsgFolderOnPathCfg *args)
{
    int *on_path = args->on_path;
    char program[CLI_PATH_MAX_LEN];
    char full[CLI_PATH_MAX_LEN];
    if (!EMBED_CALL(cli_path_capacity_internal.program_own, CliPathCapacityCtx, .path_out = program,
                    .capacity_bytes = sizeof(program)))
    {
        mmgr_line_put(args->err_msg, cli_message("toolchains-own.cannot-find-executable-file"));
        return 0;
    }
    if (!EMBED_CALL(query_capacity_path_internal.path_full, QueryCapacityPathCtx, .path = program, .full = full,
                    .capacity = sizeof(full)))
    {
        memor.cpy(&(MemoriaCfg){.dst = full,
                                .src = program,
                                .bytes = cellul.len(&(CatenaFinitaCfg){.src = program, .cap = CLI_POOL_BYTES}) + 1u});
    }
    char *cut = full + cellul.len(&(CatenaFinitaCfg){.src = full, .cap = CLI_POOL_BYTES});
    cut = full + EMBED_CALL(cli_text_at_size_classes.back_any, CliTextAtSizeClassesCfg, .text = full,
                            .at = (unsigned long long)(cut - full), .set = "/\\");
    if (cut == full)
    {
        mmgr_line_put(args->err_msg, cli_message("toolchains-own.orior-s-program-no"));
        return 0;
    }
    cut[-1] = '\0';
    memor.cpy(&(MemoriaCfg){.dst = args->folder,
                            .src = full,
                            .bytes = cellul.len(&(CatenaFinitaCfg){.src = full, .cap = CLI_POOL_BYTES}) + 1u});
    char key[CLI_PATH_MAX_LEN];
    EMBED_CALL(cli_toolchains_dir_key.key_get, CliToolchainsDirKeyCfg, .dir = args->folder, .key = key);
    const unsigned int count = cli_toolchains_find_path();
    *on_path = 0;
    for (unsigned int at = 0u; !*on_path && (at < count); at += 1u)
    {
        char saved_path[CLI_PATH_MAX_LEN];
        EMBED_CALL(cli_toolchains_dir_key.key_get, CliToolchainsDirKeyCfg, .dir = g_cli_toolchains_path[at],
                   .key = saved_path);
        *on_path = cellul.eq(&(CatenaFinitaCfg){.src = saved_path, .other = key, .cap = CLI_POOL_BYTES});
    }
    EMBED_CALL(cli_toolchains_json_internal.find_release, CliToolchainsJsonCtx, .json = NULL);
    return 1;
}

typedef struct
{
    const char *folder;
    const char *line;
    unsigned long long length;
    int remove;
    VerbaLinea *err_msg;
    VerbaLinea *out;
    const char *start;
    const char *end;
} ToolchainsOwnCtx;

// the reader's shell profiles: ~/.profile and, on macOS, ~/.zprofile, each made where it is not there; and
// ~/.bash_profile and ~/.bash_login where they are there
#define TOOLCHAINS_PROFILES 4u
static const char *const s_profile_names[TOOLCHAINS_PROFILES] = {"/.profile", "/.zprofile", "/.bash_profile",
                                                                 "/.bash_login"};

// whether the trimmed line from `start` to `end` is the line of `length` bytes at `line`
EMBED_INLINE int profile_line_same(const ToolchainsOwnCtx *args)
{
    const char *start = args->start;
    const char *end = args->end;
    start += EMBED_CALL(cli_text_at_size_classes.end_any, CliTextAtSizeClassesCfg, .text = start, .at = 0ULL,
                        .size = (unsigned long long)(end - start), .set = CLI_TEXT_WHITE);
    end = start + EMBED_CALL(cli_text_at_size_classes.back_end, CliTextAtSizeClassesCfg, .text = start,
                             .at = (unsigned long long)(end - start), .set = CLI_TEXT_WHITE);
    return ((unsigned long long)(end - start) == args->length) &&
           (memor.cmp(&(MemoriaCfg){.src = start, .other = args->line, .bytes = args->length}) == 0);
}

// What one call of profile_line_each works in, a cell of the temporary tier that the call takes and gives back
typedef struct
{
    char file[1u << 20u];
    char retained[1u << 20u];
} CliProfileLineEachCell;

// profile_line_each, working in `cell`
EMBED_INLINE int profile_line_each_with(const ToolchainsOwnCtx *args, CliProfileLineEachCell *cell)
{
    char home[CLI_PATH_MAX_LEN];
    if (!EMBED_CALL(query_name_value_internal.environment_read, QueryNameValueCtx, .name = "HOME", .value_out = home,
                    .capacity = sizeof(home)))
    {
        mmgr_line_put(args->err_msg, cli_message("toolchains-own.home-not-set"));
        return 0;
    }
    for (unsigned int at = 0u; at < TOOLCHAINS_PROFILES; at += 1u)
    {
        char path[CLI_PATH_MAX_LEN];
        VerbaLinea named = {path, sizeof(path), 0ULL};
        mmgr_line_put(&named, home);
        mmgr_line_put(&named, s_profile_names[at]);
        mmgr_line_finish(&named);
        // ~/.zprofile only where zsh is the reader's shell unless they choose another
        if ((at == 1u) && !g_cli_system_facts.zsh_default)
        {
            continue;
        }
        const int there_file = EMBED_CALL(query_path_seconds_internal.is_file, QueryPathSecondsCtx, .path = path);
        if ((at >= 2u) && !there_file)
        {
            continue;
        }
        if (args->remove && !there_file)
        {
            continue;
        }
        unsigned long long size =
            qry_member_file_read(path, (unsigned char *)cell->file, sizeof(cell->file) - args->length - 4u);
        size = (size == QRY_MEMBER_UNREAD) ? 0ULL : size;
        // every line of the file read, the one wanted found, and on removal every other line retained
        VerbaLinea retained = {cell->retained, sizeof(cell->retained), 0ULL};
        int there = 0;
        const char *from = cell->file;
        const char *place = cell->file;
        while (place <= (cell->file + size))
        {
            if ((place == (cell->file + size)) || (place[0] == '\n'))
            {
                const int same = EMBED_CALL(profile_line_same, ToolchainsOwnCtx, .line = args->line,
                                            .length = args->length, .start = from, .end = place);
                there = there || same;
                if (!same && (place > from))
                {
                    mmgr_line_put_n(&retained, from, (unsigned long long)(place - from));
                    mmgr_line_ch(&retained, '\n');
                }
                from = place + 1;
            }
            place += 1;
        }
        if (args->remove ? !there : there)
        {
            continue;
        }
        const char *text = cell->retained;
        unsigned long long written = mmgr_line_finish(&retained);
        if (!args->remove)
        {
            VerbaLinea whole = {cell->file, sizeof(cell->file), size};
            if ((size != 0ULL) && (cell->file[size - 1u] != '\n'))
            {
                mmgr_line_ch(&whole, '\n');
            }
            mmgr_line_put_n(&whole, args->line, args->length);
            mmgr_line_ch(&whole, '\n');
            // The read above leaves the line's bytes and four more free in the cell. The end and the line take the
            // line's bytes and two. Thus the whole fits its cell
            if (!mmgr_line_ok(&whole)) // GCOVR_EXCL_BR_WITHOUT_HIT: 1/2
            {                          // GCOVR_EXCL_START
                cli_message_put(&(CliMessageCfg){.id = "toolchains-own.too-large-add-line",
                                                 .out = args->err_msg,
                                                 .names = (const char *const[]){"path"},
                                                 .values = (const char *const[]){path},
                                                 .count = 1u});
                return 0;
            } // GCOVR_EXCL_STOP
            text = cell->file;
            written = whole.at;
        }
        if (!EMBED_CALL(query_path_bytes_size_internal.file_write, QueryPathBytesSizeCtx, .path = path, .bytes = text,
                        .size = written))
        {
            cli_message_put(&(CliMessageCfg){.id = "deploy-tar.cannot-write",
                                             .out = args->err_msg,
                                             .names = (const char *const[]){"path"},
                                             .values = (const char *const[]){path},
                                             .count = 1u});
            return 0;
        }
    }
    return 1;
}

// The line `line`, `length` bytes, put at the end of each of the reader's shell profiles, or taken out of each where
// `remove`. The call leaves a line already there as it is. On removal, it leaves a profile without the line as it is
EMBED_INLINE int profile_line_each(const ToolchainsOwnCtx *args)
{
    CliProfileLineEachCell *const cell = g_platform_guard->temporary_buf_alloc(sizeof(*cell), g_cli_toolchains_owner);
    if (cell == NULL)
    {
        return 0;
    }
    // the record starts zero, as the statics that it holds did
    memor.set(&(MemoriaCfg){.dst = cell, .val = 0, .bytes = sizeof(*cell)});
    const int done = profile_line_each_with(args, cell);
    g_platform_guard->buf_release(cell, g_cli_toolchains_owner);
    return done;
}

// the profile line that puts `folder` on the PATH, into `out`: its length
EMBED_INLINE unsigned long long path_line_made(const ToolchainsOwnCtx *args)
{
    mmgr_line_put(args->out, "export PATH=\"$PATH:");
    EMBED_CALL(cli_text_size_set.append_mark, CliTextSizeSetCfg, .out = args->out, .text = args->folder, .set = "\"",
               .mark = '\\');
    mmgr_line_ch(args->out, '"');
    return mmgr_line_finish(args->out);
}

// What one call of registry_path_folder_cut works in, a cell of the temporary tier that the call takes and gives back
typedef struct
{
    char now[CLI_PATH_TEXT];
    char next[CLI_PATH_TEXT];
} CliRegistryPathFolderCutCell;

// registry_path_folder_cut, working in `cell`
EMBED_INLINE int registry_path_folder_cut_with(const ToolchainsOwnCtx *args, CliRegistryPathFolderCutCell *cell)
{
    if (!EMBED_CALL(cli_out_capacity_internal.registry_user_value, CliOutCapacityCtx, .name = "Path", .out = cell->now,
                    .capacity = sizeof(cell->now)))
    {
        return 1;
    }
    char wanted[CLI_PATH_MAX_LEN];
    EMBED_CALL(cli_toolchains_dir_key.key_get, CliToolchainsDirKeyCfg, .dir = args->folder, .key = wanted);
    VerbaLinea next = {cell->next, sizeof(cell->next), 0ULL};
    int cut = 0;
    const char parting[2] = {g_cli_system_facts.list_separator, '\0'};
    const unsigned long long size = cellul.len(&(CatenaFinitaCfg){.src = cell->now, .cap = CLI_POOL_BYTES});
    for (unsigned long long from = 0ULL; from <= size;)
    {
        // each entry of the Path, to the next separator or to the Path's end
        const unsigned long long place = EMBED_CALL(cli_text_at_size_classes.to_any, CliTextAtSizeClassesCfg,
                                                    .text = cell->now, .at = from, .size = size, .set = parting);
        char entry[CLI_PATH_MAX_LEN];
        const unsigned long long length = place - from;
        // An entry past a path's room is no folder that orior puts on the Path, whose folders fit one. It stays as it
        // is, since Windows takes a longer folder there
        int same = 0;
        if ((length > 0ULL) && (length < sizeof(entry)))
        {
            memor.cpy(&(MemoriaCfg){.dst = entry, .src = cell->now + from, .bytes = length});
            entry[length] = '\0';
            char key[CLI_PATH_MAX_LEN];
            EMBED_CALL(cli_toolchains_dir_key.key_get, CliToolchainsDirKeyCfg, .dir = entry, .key = key);
            same = cellul.eq(&(CatenaFinitaCfg){.src = key, .other = wanted, .cap = CLI_POOL_BYTES});
        }
        cut = cut || same;
        if (!same && (length > 0ULL))
        {
            if (next.at != 0ULL)
            {
                mmgr_line_ch(&next, g_cli_system_facts.list_separator);
            }
            mmgr_line_put_n(&next, cell->now + from, length);
        }
        from = place + 1ULL;
    }
    (void)mmgr_line_finish(&next);
    if (cut && !EMBED_CALL(cli_err_msg_name_internal.registry_set_user_value, CliErrMsgNameCtx, .name = "Path",
                           .value = cell->next, .err_msg = args->err_msg))
    {
        return 0;
    }
    if (cut)
    {
        cli_registry_announce();
    }
    return 1;
}

// `folder` taken out of the reader's Path in the registry, with each entry compared by its key. Every open program gets
// notice that it changed. The call leaves a Path without the folder as it is
EMBED_INLINE int registry_path_folder_cut(const ToolchainsOwnCtx *args)
{
    CliRegistryPathFolderCutCell *const cell =
        g_platform_guard->temporary_buf_alloc(sizeof(*cell), g_cli_toolchains_owner);
    if (cell == NULL)
    {
        return 0;
    }
    // the record starts zero, as the statics that it holds did
    memor.set(&(MemoriaCfg){.dst = cell, .val = 0, .bytes = sizeof(*cell)});
    const int done = registry_path_folder_cut_with(args, cell);
    g_platform_guard->buf_release(cell, g_cli_toolchains_owner);
    return done;
}

// What one call of cli_add_folder works in, a cell of the temporary tier that the call takes and gives back
typedef struct
{
    char now[CLI_PATH_TEXT];
    char next[CLI_PATH_TEXT];
} CliAddFolderCell;

// cli_add_folder, working in `cell`
EMBED_INLINE int cli_add_folder_with(const ToolchainsOwnCtx *args, CliAddFolderCell *cell)
{
    const char *folder = args->folder;
    VerbaLinea *err_msg = args->err_msg;
    if (g_cli_system_facts.path_in_profiles)
    {
        char line[CLI_PATH_MAX_LEN * 2u];
        VerbaLinea made = {line, sizeof(line), 0ULL};
        const unsigned long long length = EMBED_CALL(path_line_made, ToolchainsOwnCtx, .folder = folder, .out = &made);
        return EMBED_CALL(profile_line_each, ToolchainsOwnCtx, .line = line, .length = length, .remove = 0,
                          .err_msg = err_msg);
    }
    if (!EMBED_CALL(cli_out_capacity_internal.registry_user_value, CliOutCapacityCtx, .name = "Path", .out = cell->now,
                    .capacity = sizeof(cell->now)))
    {
        cell->now[0] = '\0';
    }
    if (EMBED_CALL(cli_toolchains_folder.join, CliToolchainsFolderCfg, .path_read = cell->now, .folder_read = folder,
                   .out_capacity = cell->next, .size = sizeof(cell->next)))
    {
        if (!EMBED_CALL(cli_err_msg_name_internal.registry_set_user_value, CliErrMsgNameCtx, .name = "Path",
                        .value = cell->next, .err_msg = err_msg))
        {
            return 0;
        }
        cli_registry_announce();
    }
    return 1;
}

// A folder added to the reader's own PATH. Where the reader's shell profiles hold the PATH, the folder goes in a line
// at the end of each. Else it goes in the reader's Path in the registry, as text whose variables expand, and every open
// program learns of the change
EMBED_INLINE int cli_add_folder(const ToolchainsOwnCtx *args)
{
    CliAddFolderCell *const cell = g_platform_guard->temporary_buf_alloc(sizeof(*cell), g_cli_toolchains_owner);
    if (cell == NULL)
    {
        return 0;
    }
    // the record starts zero, as the statics that it holds did
    memor.set(&(MemoriaCfg){.dst = cell, .val = 0, .bytes = sizeof(*cell)});
    const int done = cli_add_folder_with(args, cell);
    g_platform_guard->buf_release(cell, g_cli_toolchains_owner);
    return done;
}

int cli_toolchains_add_to_path(const CliToolchainsErrMsgFolderCfg *args)
{
    if (cellul.eq(&(CatenaFinitaCfg){.src = args->what, .other = "orior", .cap = CLI_POOL_BYTES}))
    {
        int on_path = 0;
        if (!EMBED_CALL(cli_toolchains_err_msg_folder_on_path.own, CliToolchainsErrMsgFolderOnPathCfg,
                        .folder = args->folder, .on_path = &on_path, .err_msg = args->err_msg))
        {
            return 0;
        }
    }
    else
    {
        CliJson json;
        CliFound found;
        const unsigned int tool =
            EMBED_CALL(cli_toolchains_json_manifest.tool, CliToolchainsJsonManifestCfg, .json_out = &json,
                       .manifest = EMBED_CALL(cli_toolchains_json_nodes_more.manifest, CliToolchainsJsonNodesMoreCfg,
                                              .json_out = &json, .nodes_more = 0u, .text_more = 0ULL),
                       .id = args->what, .err_msg = args->err_msg);
        if (tool == CLI_JSON_NONE)
        {
            EMBED_CALL(cli_toolchains_json_internal.find_release, CliToolchainsJsonCtx, .json = &json);
            return 0;
        }
        const unsigned int count = cli_toolchains_find_path();
        EMBED_CALL(cli_toolchains_json.find, CliToolchainsJsonCfg, .json = &json, .tool = tool,
                   .path_callback = (const char (*)[CLI_PATH_MAX_LEN])g_cli_toolchains_path, .count = count,
                   .found = &found);
        const char *const name =
            EMBED_CALL(cli_json_tree_node_length.json_string, CliJsonTreeNodeLengthCfg, .json_read = &json,
                       .node = EMBED_CALL(cli_json_tree_object.json_member, CliJsonTreeObjectCfg, .json_read = &json,
                                          .object = tool, .name = "name"),
                       .length_pointer = NULL);
        if (!found.has_program)
        {
            cli_message_put(&(CliMessageCfg){.id = "toolchains-own.not-found-install-give",
                                             .out = args->err_msg,
                                             .names = (const char *const[]){"what"},
                                             .values = (const char *const[]){(name != NULL) ? name : args->what},
                                             .count = 1u});
            EMBED_CALL(cli_toolchains_json_internal.find_release, CliToolchainsJsonCtx, .json = &json);
            return 0;
        }
        memor.cpy(
            &(MemoriaCfg){.dst = args->folder,
                          .src = found.folder,
                          .bytes = cellul.len(&(CatenaFinitaCfg){.src = found.folder, .cap = CLI_POOL_BYTES}) + 1u});
        EMBED_CALL(cli_toolchains_json_internal.find_release, CliToolchainsJsonCtx, .json = &json);
    }
    return EMBED_CALL(cli_add_folder, ToolchainsOwnCtx, .folder = args->folder, .err_msg = args->err_msg);
}

int cli_toolchains_path_folder_add(const CliToolchainsErrMsgFolderCfg *args)
{
    return EMBED_CALL(cli_add_folder, ToolchainsOwnCtx, .folder = args->folder, .err_msg = args->err_msg);
}

int cli_toolchains_path_folder_remove(const CliToolchainsErrMsgFolderCfg *args)
{
    if (!g_cli_system_facts.path_in_profiles)
    {
        return EMBED_CALL(registry_path_folder_cut, ToolchainsOwnCtx, .folder = args->folder, .err_msg = args->err_msg);
    }
    char line[CLI_PATH_MAX_LEN * 2u];
    VerbaLinea made = {line, sizeof(line), 0ULL};
    const unsigned long long length =
        EMBED_CALL(path_line_made, ToolchainsOwnCtx, .folder = args->folder, .out = &made);
    return EMBED_CALL(profile_line_each, ToolchainsOwnCtx, .line = line, .length = length, .remove = 1,
                      .err_msg = args->err_msg);
}

int cli_toolchains_profile_line_add(const CliToolchainsErrMsgFolderCfg *args)
{
    return EMBED_CALL(profile_line_each, ToolchainsOwnCtx, .line = args->what,
                      .length = cellul.len(&(CatenaFinitaCfg){.src = args->what, .cap = CLI_POOL_BYTES}), .remove = 0,
                      .err_msg = args->err_msg);
}

int cli_toolchains_profile_line_remove(const CliToolchainsErrMsgFolderCfg *args)
{
    return EMBED_CALL(profile_line_each, ToolchainsOwnCtx, .line = args->what,
                      .length = cellul.len(&(CatenaFinitaCfg){.src = args->what, .cap = CLI_POOL_BYTES}), .remove = 1,
                      .err_msg = args->err_msg);
}
