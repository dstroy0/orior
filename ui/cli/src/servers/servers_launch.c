// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// servers_launch.c: a server started. The call finds its program the way that its toolchain finds programs. Its options
// are the projects that it gets, and what a tree adds whose code runs or stays off. Its environment is the PATH that
// every step runs with. Also clangd given the build's database and its compilers, and Visual Studio's environment where
// one is cl
#include "../builds/compile_db.h"
#include "../command_line/callback_cfg.h"
#include "../command_line/pool.h"
#include "../machine/trust.h"
#include "../toolchains/toolchains.h"
#include "servers_internal.h"

#include "../messages/messages.h"
#include "../text/text.h"

// how many folders below the top a search for projects goes. Also the bytes that the call writes the projects found and
// a server's options in
#define CLI_SERVERS_PROJECT_DEPTH 6u
#define CLI_SERVERS_FOUND_CAPACITY (1ULL << 20u)
#define CLI_SERVERS_OPTIONS_CAPACITY (1ULL << 20u)

// where what each server sends unprompted goes, a place for each server started, taken in turn
static CliServersSink s_server_sinks[64];
static embed_atomic_u32 s_server_sink_next;

// The search for projects: the file name to look for, the folder read and its depth, and the projects found. Their
// paths go one after another, each with its zero after it, in a line, with their count
typedef struct
{
    const char *name;
    const char *at;
    unsigned int at_depth;
    PlatformText found;
    unsigned int count;
} CliServersProjects;

// What a server starts with, a cell taken as it starts and given back once it did: its program's folder, and its words.
// Also the build's database that clangd gets, and the PATH that every step runs with. Then come the folders that its
// box holds beside its own, and the folder of its builds, build/<tool> in the tree
typedef struct
{
    CliFound found;
    CliWords words;
    CliDatabase database;
    char path[CLI_PATH_TEXT];
    const char *box_read[CLI_BOX_MORE];
    const char *box_write[CLI_BOX_MORE];
    const char *box_run[CLI_BOX_MORE];
    PlatformBox more;
    char built[CLI_PATH_MAX_LEN];
} CliServersLaunching;

// an entry of a folder the search reads: a folder gone into, no deeper than the search goes, or a project
static void launch_project_entry(const CliEachNameIsFolderCfg *args)
{
    void *context = args->context;
    CliServersProjects *const projects = context;
    static const char *const s_not[4] = {"target", "build", "node_modules", "archive"};
    char path[CLI_PATH_MAX_LEN];
    if (args->is_folder)
    {
        int skipped = (args->name[0] == '.') || (projects->at_depth >= CLI_SERVERS_PROJECT_DEPTH);
        for (unsigned int at = 0u; at < 4u; at += 1u)
        {
            skipped =
                skipped || cellul.eq(&(CatenaFinitaCfg){.src = args->name, .other = s_not[at], .cap = CLI_POOL_BYTES});
        }
        if (!skipped)
        {
            EMBED_CALL(cli_root_internal.full, CliRootCtx, .root = projects->at, .relative = args->name,
                       .joined = path);
            const char *const above = projects->at;
            projects->at = path;
            projects->at_depth += 1u;
            (void)EMBED_CALL(query_folder_each_internal.folder_each, QueryFolderEachCtx, .folder = path,
                             .each = launch_project_entry, .context_bytess = projects);
            projects->at = above;
            projects->at_depth -= 1u;
        }
        return;
    }
    if (cellul.eq(&(CatenaFinitaCfg){.src = args->name, .other = projects->name, .cap = CLI_POOL_BYTES}))
    {
        EMBED_CALL(cli_root_internal.full, CliRootCtx, .root = projects->at, .relative = args->name, .joined = path);
        mmgr_line_put_n(&projects->found.line, path,
                        cellul.len(&(CatenaFinitaCfg){.src = path, .cap = CLI_POOL_BYTES}) + 1u);
        projects->count += 1u;
    }
}

void cli_servers_projects_in(const CliServersRootOutCtx *args)
{
    CliServersProjects projects = {args->name, args->root, 0u, {NULL}, 0u};
    platform_text_begun(&projects.found, CLI_SERVERS_FOUND_CAPACITY, platform_place_g_cli_servers_launch_owner,
                        PLATFORM_TIER_TEMPORARY);
    (void)EMBED_CALL(query_folder_each_internal.folder_each, QueryFolderEachCtx, .folder = args->root,
                     .each = launch_project_entry, .context_bytess = &projects);
    // the projects in order, each by where it starts among those found
    const unsigned int count = mmgr_line_ok(&projects.found.line) ? projects.count : 0u;
    const char **const found =
        (count != 0u) ? g_platform_guard->temporary_buf_alloc(count * sizeof(*found), g_cli_servers_launch_owner)
                      : NULL;
    const unsigned int list_entries = (found != NULL) ? count : 0u;
    const char *path = projects.found.cell;
    for (unsigned int at = 0u; at < list_entries; at += 1u)
    {
        found[at] = path;
        path += cellul.len(&(CatenaFinitaCfg){.src = path, .cap = CLI_POOL_BYTES}) + 1u;
    }
    for (unsigned int at = 1u; at < list_entries; at += 1u)
    {
        const char *const swap = found[at];
        unsigned int place = at;
        while ((place > 0u) && (EMBED_CALL(cli_text_size_one.order, CliTextSizeOneCfg, .one = found[place - 1u],
                                           .other_pointer = swap) > 0))
        {
            found[place] = found[place - 1u];
            place -= 1u;
        }
        found[place] = swap;
    }
    mmgr_line_ch(args->out, '[');
    for (unsigned int at = 0u; at < list_entries; at += 1u)
    {
        mmgr_line_put(args->out, (at > 0u) ? "," : "");
        EMBED_CALL(cli_json_tree_length_out.json_quoted_lossy, CliJsonTreeLengthOutCfg, .out = args->out,
                   .text_bytes = (const unsigned char *)found[at],
                   .length = cellul.len(&(CatenaFinitaCfg){.src = found[at], .cap = CLI_POOL_BYTES}));
    }
    mmgr_line_ch(args->out, ']');
    g_platform_guard->persistent_buf_release(found, g_cli_servers_launch_owner);
    platform_text_ended(&projects.found);
}

typedef struct
{
    const char *root;
    const CliServerSpec *spec;
    VerbaLinea *out;
} ServersLaunchCtx;
// the options that a server starts with: the projects that it gets, then what the tree adds, `null` where neither is
EMBED_INLINE void launch_options(const ServersLaunchCtx *args)
{
    const char *root = args->root;
    VerbaLinea *out = args->out;
    const char *const added = EMBED_CALL(cli_trust_tree_words.block, CliTrustTreeWordsCfg, .tree = root)
                                  ? args->spec->blocked_args
                                  : args->spec->trusted;
    const int adds = (added[0] == '{');
    if ((args->spec->projects[0] == '\0') && !adds)
    {
        mmgr_line_put(out, "null");
        return;
    }
    mmgr_line_ch(out, '{');
    int members = 0;
    if (args->spec->projects[0] != '\0')
    {
        mmgr_line_put(out, "\"linkedProjects\":");
        EMBED_CALL(cli_servers_root_out_internal.projects_in, CliServersRootOutCtx, .root = root,
                   .name = args->spec->projects, .out = out);
        members = 1;
    }
    if (adds)
    {
        unsigned long long from = 1ULL;
        unsigned long long to = cellul.len(&(CatenaFinitaCfg){.src = added, .cap = CLI_POOL_BYTES});
        to -= ((to > 1u) && (added[to - 1u] == '}')) ? 1u : 0u;
        unsigned long long inner_from = 0ULL;
        unsigned long long inner_to = 0ULL;
        EMBED_CALL(cli_text_size_from_u_64s.trim, CliTextSizeFromU64sCfg, .text = added + from, .size = to - from,
                   .from_u64s = &inner_from, .to_u64s = &inner_to);
        if (inner_to > inner_from)
        {
            mmgr_line_put(out, members ? "," : "");
            mmgr_line_put_n(out, added + from + inner_from, inner_to - inner_from);
        }
    }
    mmgr_line_ch(out, '}');
}

CliLsp *cli_servers_launch(const CliServersRootCtx *args)
{
    const char *root = args->root;
    VerbaLinea *err_msg = args->err_msg;
    CliJson manifest_json;
    const unsigned int manifest = EMBED_CALL(cli_toolchains_json_nodes_more.manifest, CliToolchainsJsonNodesMoreCfg,
                                             .json_out = &manifest_json, .nodes_more = 0u, .text_more = 0ULL);
    char quiet[256];
    VerbaLinea ignored = {quiet, sizeof(quiet), 0ULL};
    const unsigned int tool =
        EMBED_CALL(cli_toolchains_json_manifest.tool, CliToolchainsJsonManifestCfg, .json_out = &manifest_json,
                   .manifest = manifest, .id = args->spec_read->tool, .err_msg = &ignored);
    CliServersLaunching *const launching =
        g_platform_guard->temporary_buf_alloc(sizeof(*launching), g_cli_servers_launch_owner);
    if (launching != NULL)
    {
        memor.set(&(MemoriaCfg){.dst = &launching->found, .val = 0, .bytes = sizeof(launching->found)});
    }
    if ((launching != NULL) && (tool != CLI_JSON_NONE))
    {
        unsigned int count = 0u;
        char (*const folders)[CLI_PATH_MAX_LEN] = cli_toolchains_path_allocated(&count, g_cli_servers_launch_owner);
        EMBED_CALL(cli_toolchains_json.find, CliToolchainsJsonCfg, .json = &manifest_json, .tool = tool,
                   .path_callback = (const char (*)[CLI_PATH_MAX_LEN])folders, .count = count,
                   .found = &launching->found);
        g_platform_guard->persistent_buf_release(folders, g_cli_servers_launch_owner);
    }
    g_platform_guard->persistent_buf_release(manifest_json.node,
                                             mmgr_owner_of_buf(platform_pool_series(), manifest_json.node));
    EMBED_CALL(cli_json_tree_node_node.json_begin, CliJsonTreeNodeNodeCfg, .json = (&manifest_json),
               .node_json_node_pointer = NULL, .nodes_max = 0u, .text_out = NULL, .text_max = 0ULL);
    if (launching == NULL)
    {
        cli_message_put(&(CliMessageCfg){.id = "servers-launch.not-enough-memory-start",
                                         .out = err_msg,
                                         .names = (const char *const[]){"program"},
                                         .values = (const char *const[]){args->spec_read->program},
                                         .count = 1u});
        return NULL;
    }
    char program[CLI_PATH_MAX_LEN];
    const char *const names[1] = {args->spec_read->program};
    if ((launching->found.folder[0] == '\0') ||
        !EMBED_CALL(cli_toolchains_dir.program_in, CliToolchainsDirCfg, .dir = launching->found.folder, .names = names,
                    .count = 1u, .path = program))
    {
        cli_message_put(
            &(CliMessageCfg){.id = "servers-launch.not-found-use-file",
                             .out = err_msg,
                             .names = (const char *const[]){"program", "name"},
                             .values = (const char *const[]){args->spec_read->program, args->spec_read->name},
                             .count = 2u});
        g_platform_guard->persistent_buf_release(launching, g_cli_servers_launch_owner);
        return NULL;
    }
    PlatformText options;
    platform_text_begun(&options, CLI_SERVERS_OPTIONS_CAPACITY, platform_place_g_cli_servers_launch_owner,
                        PLATFORM_TIER_TEMPORARY);
    EMBED_CALL(launch_options, ServersLaunchCtx, .root = root, .spec = args->spec_read, .out = &options.line);
    CliWords *const words = &launching->words;
    words->count = 0u;
    words->used = 0u;
    words->full = 0;
    for (unsigned int at = 0u; at < args->spec_read->args; at += 1u)
    {
        EMBED_CALL(cli_words_words_internal.words_append, CliWordsWordsCtx, .words_words_pointer = words,
                   .word_text = args->spec_read->arg[at]);
    }
    EMBED_CALL(cli_toolchains_count_path.run_path, CliToolchainsCountPathCfg, .path = launching->path,
               .size = sizeof(launching->path));
    const CliVsEnvironment *vs = NULL;
    if (cellul.eq(&(CatenaFinitaCfg){.src = args->spec_read->program, .other = "clangd", .cap = CLI_POOL_BYTES}))
    {
        (void)EMBED_CALL(cli_compile_db_root_database.refresh, CliCompileDbRootDatabaseCfg, .root = root,
                         .database = &launching->database);
        EMBED_CALL(cli_compile_db_database.words, CliCompileDbDatabaseCfg, .database_read = &launching->database,
                   .words = words);
        vs = launching->database.msvc ? cli_compile_db_vs_environment() : NULL;
    }
    // the folders of the server's box in toolchains.json, beside the box's own. The box borrows the paths of the spec
    const CliServerSpec *const spec = args->spec_read;
    for (unsigned int at = 0u; at < CLI_BOX_MORE; at += 1u)
    {
        launching->box_read[at] = spec->box_read[at];
        launching->box_write[at] = spec->box_write[at];
        launching->box_run[at] = spec->box_run[at];
    }
    launching->more = (PlatformBox){.reads = launching->box_read,
                                    .read_count = spec->box_reads,
                                    .writes = launching->box_write,
                                    .write_count = spec->box_writes,
                                    .runs = launching->box_run,
                                    .run_count = spec->box_runs};
    VerbaLinea built = {launching->built, sizeof(launching->built), 0ULL};
    mmgr_line_put(&built, root);
    mmgr_line_put(&built, "/build/");
    mmgr_line_put(&built, spec->tool);
    const int built_whole = mmgr_line_finish(&built) != 0ULL;
    const unsigned int builds = (spec->build_setting[0] != '\0') ? 1u : 0u;
    // The settings of the server's environment, in a cell of their count. They are the PATH and Visual Studio's where
    // one is cl. Then comes the folder of its builds, where its box names a setting for it
    const unsigned int max = 1u + ((vs != NULL) ? vs->count : 0u) + builds;
    PlatformSetting *const setting =
        g_platform_guard->temporary_buf_alloc(max * sizeof(*setting), g_cli_servers_launch_owner);
    char *vs_path = NULL;
    unsigned int settings = (setting != NULL) ? 1u : 0u;
    const unsigned int vs_settings = ((setting != NULL) && (vs != NULL)) ? vs->count : 0u;
    if (setting != NULL)
    {
        setting[0] = (PlatformSetting){"PATH", launching->path};
    }
    for (unsigned int at = 0u; at < vs_settings; at += 1u)
    {
        char upper[8] = {0};
        const unsigned long long named = cellul.len(&(CatenaFinitaCfg){.src = vs->name[at], .cap = CLI_POOL_BYTES});
        const unsigned long long copied = (named < 7ULL) ? named : 7ULL;
        memor.cpy(&(MemoriaCfg){.dst = upper, .src = vs->name[at], .bytes = (embed_word)copied});
        EMBED_CALL(cli_text_size_from.raise, CliTextSizeFromCfg, .text_out = upper, .size = copied);
        if ((cellul.len(&(CatenaFinitaCfg){.src = vs->name[at], .cap = CLI_POOL_BYTES}) == 4u) &&
            (cellul.eq(&(CatenaFinitaCfg){.src = upper, .other = "PATH", .cap = CLI_POOL_BYTES})))
        {
            // Visual Studio's PATH before the one every step runs with, in a cell of the two and the mark between
            const unsigned long long joined_size =
                cellul.len(&(CatenaFinitaCfg){.src = vs->value[at], .cap = CLI_POOL_BYTES}) +
                cellul.len(&(CatenaFinitaCfg){.src = launching->path, .cap = CLI_POOL_BYTES}) + 2ULL;
            g_platform_guard->persistent_buf_release(vs_path, g_cli_servers_launch_owner);
            vs_path = g_platform_guard->temporary_buf_alloc(joined_size, g_cli_servers_launch_owner);
            VerbaLinea joined = mmgr_line_over(vs_path, joined_size);
            mmgr_line_put(&joined, vs->value[at]);
            mmgr_line_ch(&joined, g_cli_system_facts.list_separator);
            mmgr_line_put(&joined, launching->path);
            setting[0].value = (mmgr_line_finish(&joined) != 0ULL) ? vs_path : launching->path;
            continue;
        }
        setting[settings] = (PlatformSetting){vs->name[at], vs->value[at]};
        settings += 1u;
    }
    if ((setting != NULL) && (builds != 0u))
    {
        setting[settings] = (PlatformSetting){spec->build_setting, launching->built};
        settings += 1u;
    }
    // the next sink's place taken by one atomic add, so that two launches at once take two places
    CliServersSink *const server_sink = &s_server_sinks[EMBED_ATOMIC_ADD_32(&s_server_sink_next, 1u) % 64u];
    *server_sink = *args->sink;
    char why[1024];
    VerbaLinea reason = {why, sizeof(why), 0ULL};
    const int boxed = spec->box_whole && built_whole;
    const int met = boxed && (setting != NULL) && mmgr_line_ok(&options.line);
    if (!boxed)
    {
        mmgr_line_put(&reason, "its box in toolchains.json names more folders than a box holds, or a path past "
                               "its bound");
    }
    else if (!met)
    {
        mmgr_line_put(&reason, cli_message("servers-launch.cells-cannot-meet-options"));
    }
    CliLsp *const server =
        met ? EMBED_CALL(cli_lsp_err_msg.start, CliLspErrMsgCfg, .program = program, .request = words->word_text,
                         .count = words->count, .root = root, .options = options.cell,
                         .length = platform_text_size(&options), .settings = setting, .setting_count = settings,
                         .recv = cli_servers_recv, .context = server_sink, .overseen = args->spec_read->tool,
                         .methods = g_cli_servers_methods, .method_count = CLI_SERVERS_METHODS,
                         .more = &launching->more, .err_msg = &reason)
            : NULL;
    g_platform_guard->persistent_buf_release(vs_path, g_cli_servers_launch_owner);
    g_platform_guard->persistent_buf_release(setting, g_cli_servers_launch_owner);
    platform_text_ended(&options);
    g_platform_guard->persistent_buf_release(launching, g_cli_servers_launch_owner);
    if (server == NULL)
    {
        cli_message_put(&(CliMessageCfg){.id = "servers-launch.did-not-start",
                                         .out = err_msg,
                                         .names = (const char *const[]){"program"},
                                         .values = (const char *const[]){args->spec_read->program},
                                         .count = 1u});
        if (args->spec_read->setup[0] != '\0')
        {
            mmgr_line_put(err_msg, " (");
            mmgr_line_put_n(err_msg, why, reason.at);
            cli_message_put(&(CliMessageCfg){.id = "servers-launch.installs",
                                             .out = err_msg,
                                             .names = (const char *const[]){"setup"},
                                             .values = (const char *const[]){args->spec_read->setup},
                                             .count = 1u});
        }
        else
        {
            mmgr_line_put(err_msg, ": ");
            mmgr_line_put_n(err_msg, why, reason.at);
        }
    }
    return server;
}
