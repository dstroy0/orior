// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// servers_plugins.c: the language servers that script plugins bring. A plugin's `server` in its plugin.json names its
// `program`, found by the toolchain that `toolchain` names. It also names the `args` that it starts with. `{folder}` in
// one, and in the options, stands for the folder where the toolchain found the program. Then come the `languages` it
// serves, `*` every one. Last, in `ids`, the protocol's name of a language where it is not orior's.
//
// The window starts one as it starts its plugin, at the tree's top, with the options that the plugin gives. It stops it
// as it stops the plugin. As it starts, the server gets every file of its languages that the editor has open. After
// that it gets each file that the editor opens, changes and closes.
//
// The store keeps its diagnostics as a checker's findings under the plugin's id. What else it sends goes to the window
// as the event `plugin-server`, `{plugin, method, params, request}`. Here `request` is the id of a request that waits
// until the plugin answers it, null for a notification.
#include "../../../../includes/callback_cfg/callback_cfg.h"
#include "../../../../includes/job_ring/job_ring.h"
#include "../machine/overseer.h"
#include "../../../../includes/messages/messages.h"
#include "../../../../includes/plugins/plugins.h"
#include "../../../../includes/toolchains/toolchains.h"
#include "../../../../includes/servers/servers_internal.h"
#include "../../../../includes/command_line/cli_internal.h"

// A plugin's server that runs: whether its place is in use, its plugin's id, and the server. Also the languages it
// serves and the protocol's name of each, and where what it sends goes
typedef struct
{
    int used;
    char id[CLI_NAME_MAX_LEN];
    CliLsp *lsp;
    char language[CLI_SERVERS_LANGUAGES][CLI_NAME_MAX_LEN];
    char named[CLI_SERVERS_LANGUAGES][CLI_NAME_MAX_LEN];
    unsigned int languages;
    CliServersSink sink;
} CliPluginServer;
// What the editor does to a file, sent to each plugin server: the file, and its language where it opens. Also its text
// and its size where it opens or changes, and whether it closes
typedef struct
{
    const char *path;
    const char *language;
    const char *text;
    unsigned long long size;
    int closes;
} CliPluginsChange;
// the max plugins whose servers run at once
#define CLI_SERVERS_PLUGINS 8u

// the places of the plugins' servers, each read and written in a job of the plugins ring. A place in use with no
// server is one whose start goes on
static CliPluginServer s_plugin[CLI_SERVERS_PLUGINS];

// The jobs that reach the places, one at a time, on a claim and job ring of their own
static CliJobRing s_plugins_jobs = CLI_JOB_RING_INIT(s_plugins_jobs);

// `run` with `context` run as one job of the plugins ring
static void cli_plugins_run(void (*run)(void *context), void *context)
{
    cli_job_ring_run(&s_plugins_jobs, run, context);
}

// A look at the place of a plugin's server: the plugin's id, its place, and the server there
typedef struct
{
    const char *id;
    unsigned int at;
    CliLsp *lsp;
} PluginsLook;

// What a plugin's start reads: its id, its plugin.json read into a tree, and that plugin.json's root there
typedef struct
{
    const char *id;
    CliJson json;
    unsigned int root;
} CliPluginRead;

typedef struct
{
    const char *id;
    const CliPluginServer *plugin;
    const char *language;
    const char *params;
    unsigned long long size;
    const CliServersSink *sink;
    const char *method;
    const char *request;
    const CliJson *json;
    unsigned int server;
    CliPluginServer *plugin_out;
    const CliPluginsChange *change;
} ServersPluginsCtx;
// the place of the server of plugin `id`, one that runs or starts, or CLI_SERVERS_PLUGINS where it has none. The
// call runs in a job of the plugins ring
EMBED_INLINE unsigned int plugins_position(const ServersPluginsCtx *args)
{
    unsigned int at = 0u;
    while ((at < CLI_SERVERS_PLUGINS) &&
           !(s_plugin[at].used &&
             cellul.eq(&(CatenaFinitaCfg){.src = s_plugin[at].id, .other = args->id, .cap = CLI_NAME_MAX_LEN})))
    {
        at += 1u;
    }
    return at;
}

// the protocol's name of `language` for the plugin's server. It is its own where the server serves `*`, every language,
// and `ids` names no other for it. NULL where it does not serve it
EMBED_INLINE const char *plugins_by_name(const ServersPluginsCtx *args)
{
    int every = 0;
    for (unsigned int at = 0u; at < args->plugin->languages; at += 1u)
    {
        if (cellul.eq(&(CatenaFinitaCfg){
                .src = args->plugin->language[at], .other = args->language, .cap = CLI_NAME_MAX_LEN}))
        {
            return args->plugin->named[at];
        }
        every = every || cellul.eq(&(CatenaFinitaCfg){.src = args->plugin->language[at], .other = "*", .cap = 2u});
    }
    return every ? args->language : NULL;
}

// What a plugin's server sends unprompted. Its diagnostics go to the servers' own receiver, and the servers store them.
// Each other message goes to the window as the event `plugin-server`. A request's answer waits until the plugin
// answers it through cli_servers_plugin_answer
static void plugins_recv(const CliLspRecvCfg *args)
{
    CliPluginServer *const plugin = (CliPluginServer *)args->context;
    if (cellul.eq(
            &(CatenaFinitaCfg){.src = args->method, .other = "textDocument/publishDiagnostics", .cap = CLI_POOL_BYTES}))
    {
        cli_servers_recv(&(CliLspRecvCfg){.context = &plugin->sink,
                                          .method = args->method,
                                          .params = args->params,
                                          .size = args->size,
                                          .answer = args->answer});
        return;
    }
    char request[64];
    const int later = EMBED_CALL(cli_lsp.answer_later, CliLspCfg, .id = request, .capacity = sizeof(request));
    const unsigned long long capacity = args->size + 512ULL;
    char *const text = g_platform_guard->temporary_buf_alloc(capacity, g_cli_servers_owner);
    VerbaLinea event = mmgr_line_over(text, (text != NULL) ? capacity : 0ULL);
    mmgr_line_put(&event, "{\"plugin\":");
    EMBED_CALL(cli_json_tree_length_out.json_quoted_lossy, CliJsonTreeLengthOutCfg, .out = &event,
               .text_bytes = (const unsigned char *)plugin->id,
               .length = cellul.len(&(CatenaFinitaCfg){.src = plugin->id, .cap = CLI_NAME_MAX_LEN}));
    mmgr_line_put(&event, ",\"method\":");
    EMBED_CALL(cli_json_tree_length_out.json_quoted_lossy, CliJsonTreeLengthOutCfg, .out = &event,
               .text_bytes = (const unsigned char *)args->method,
               .length = cellul.len(&(CatenaFinitaCfg){.src = args->method, .cap = CLI_POOL_BYTES}));
    mmgr_line_put(&event, ",\"params\":");
    mmgr_line_put_n(&event, args->params, args->size);
    mmgr_line_put(&event, ",\"request\":");
    mmgr_line_put(&event, later ? request : "null");
    mmgr_line_put(&event, "}");
    if ((plugin->sink.emit != NULL) && mmgr_line_ok(&event))
    {
        EMBED_CALL(plugin->sink.emit, CliEachEventJsonSizeCfg, .context = plugin->sink.context,
                   .event = "plugin-server", .json = text, .size = event.at);
    }
    g_platform_guard->buf_release(text, g_cli_servers_owner);
}

// What one start of a plugin's server holds: the start's own arguments, the place that it takes, whether its
// server started, and the server
typedef struct
{
    const CliServersRootSinkCfg *start;
    unsigned int at;
    int started;
    CliLsp *lsp;
} PluginsStarting;

// the languages of the plugin's `server` read into its place: each name, and its name in the protocol from `ids`
static void plugins_languages_read(const CliJson *json, unsigned int server, CliPluginServer *plugin)
{
    const unsigned int languages = EMBED_CALL(cli_json_tree_object.json_member, CliJsonTreeObjectCfg, .json_read = json,
                                              .object = server, .name = "languages");
    const unsigned int ids = EMBED_CALL(cli_json_tree_object.json_member, CliJsonTreeObjectCfg, .json_read = json,
                                        .object = server, .name = "ids");
    plugin->languages = 0u;
    unsigned int item = EMBED_CALL(cli_json_tree_node_type.json_is, CliJsonTreeNodeTypeCfg, .json_read = json,
                                   .node = languages, .type = CFG_JSON_ARRAY)
                            ? json->node[languages].first
                            : CLI_JSON_NONE;
    while ((item != CLI_JSON_NONE) && (plugin->languages < CLI_SERVERS_LANGUAGES))
    {
        const char *const name = EMBED_CALL(cli_json_tree_node_length.json_string, CliJsonTreeNodeLengthCfg,
                                            .json_read = json, .node = item, .length_pointer = NULL);
        const char *const named =
            EMBED_CALL(cli_json_tree_node_length.json_string, CliJsonTreeNodeLengthCfg, .json_read = json,
                       .node = (name != NULL) ? EMBED_CALL(cli_json_tree_object.json_member, CliJsonTreeObjectCfg,
                                                           .json_read = json, .object = ids, .name = name)
                                              : CLI_JSON_NONE,
                       .length_pointer = NULL);
        if (name != NULL)
        {
            (void)cellul.copy(
                &(CatenaFinitaCfg){.dst = plugin->language[plugin->languages], .src = name, .cap = CLI_NAME_MAX_LEN});
            (void)cellul.copy(&(CatenaFinitaCfg){.dst = plugin->named[plugin->languages],
                                                 .src = (named != NULL) ? named : name,
                                                 .cap = CLI_NAME_MAX_LEN});
            plugin->languages += 1u;
        }
        item = json->node[item].next;
    }
}

// The methods of the array `methods` of the server `server` in `json` into `names`, CLI_LSP_METHODS at most, and their
// count into `count`. A server with no array takes no method. 1, or 0 with why given where the member is no array of
// strings or it has more than CLI_LSP_METHODS
static int plugins_methods_read(const CliJson *json, unsigned int server, const char **names, unsigned int *count,
                                VerbaLinea *err_msg)
{
    const unsigned int methods = EMBED_CALL(cli_json_tree_object.json_member, CliJsonTreeObjectCfg, .json_read = json,
                                            .object = server, .name = "methods");
    *count = 0u;
    if (methods == CLI_JSON_NONE)
    {
        return 1;
    }
    if (!EMBED_CALL(cli_json_tree_node_type.json_is, CliJsonTreeNodeTypeCfg, .json_read = json, .node = methods,
                    .type = CFG_JSON_ARRAY))
    {
        mmgr_line_put(err_msg, cli_message("servers-plugins.methods-plugin-server-not"));
        return 0;
    }
    for (unsigned int item = json->node[methods].first; item != CLI_JSON_NONE; item = json->node[item].next)
    {
        const char *const name = EMBED_CALL(cli_json_tree_node_length.json_string, CliJsonTreeNodeLengthCfg,
                                            .json_read = json, .node = item, .length_pointer = NULL);
        if (name == NULL)
        {
            mmgr_line_put(err_msg, cli_message("servers-plugins.method-plugin-server-not"));
            return 0;
        }
        if (*count == CLI_LSP_METHODS)
        {
            cli_message_put(
                &(CliMessageCfg){.id = "servers-plugins.methods-plugin-server-more",
                                 .out = err_msg,
                                 .number_names = (const char *const[]){"methods"},
                                 .numbers = (const unsigned long long[]){(unsigned long long)(CLI_LSP_METHODS)},
                                 .number_count = 1u});
            return 0;
        }
        names[*count] = name;
        *count += 1u;
    }
    return 1;
}

// The plugin's server started from its kept plugin.json, as cli_plugins_settings_of passes the plugin. Its toolchain
// finds its program. Its first words come before the words of its `args`. The options take `{folder}` as
// the program's folder
static void plugins_started(const CliEachPluginCfg *args)
{
    PluginsStarting *const starting = (PluginsStarting *)args->context;
    const CliServersRootSinkCfg *const start = starting->start;
    const CliJson *const json = args->plugin->json;
    const unsigned int server = EMBED_CALL(cli_plugins_setting_table.setting, CliPluginsSettingCfg, .json = json,
                                           .node = args->plugin->root, .key = "server");
    char program[CLI_PATH_MAX_LEN];
    char folder[CLI_PATH_MAX_LEN];
    if (server == CLI_JSON_NONE)
    {
        mmgr_line_put(start->err_msg, cli_message("servers-plugins.plugin-s-plugin-json"));
        return;
    }
    if (!EMBED_CALL(cli_servers_err_msg_json_internal.plugin_program, CliServersErrMsgJsonCtx,
                    .err_msg = start->err_msg, .json = json, .server_u32 = server, .program = program,
                    .folder_out = folder))
    {
        return;
    }
    CliWords *const words = (CliWords *)g_platform_guard->temporary_buf_alloc(sizeof(CliWords), g_cli_servers_owner);
    const unsigned long long capacity = (start->length * 2ULL) + CLI_PATH_MAX_LEN + 16ULL;
    char *const options = g_platform_guard->temporary_buf_alloc(capacity, g_cli_servers_owner);
    if ((words == NULL) || (options == NULL))
    {
        mmgr_line_put(start->err_msg, cli_message("servers-plugins.no-room-start-plugin"));
        g_platform_guard->buf_release(words, g_cli_servers_owner);
        g_platform_guard->buf_release(options, g_cli_servers_owner);
        return;
    }
    words->count = 0u;
    words->used = 0u;
    words->full = 0;
    for (unsigned int at = 0u; at < start->firsts; at += 1u)
    {
        EMBED_CALL(cli_words_words_internal.words_append, CliWordsWordsCtx, .words_words_pointer = words,
                   .word_text = start->first_characters[at]);
    }
    EMBED_CALL(cli_servers_json_server_internal.plugin_args, CliServersJsonServerCtx, .json = json,
               .server_u32 = server, .folder = folder, .words = words);
    VerbaLinea optioned = mmgr_line_over(options, capacity);
    EMBED_CALL(cli_servers_text_internal.plugin_folder_append, CliServersTextCtx, .written = &optioned,
               .text = (start->options != NULL) ? start->options : "null",
               .length = (start->options != NULL) ? start->length : 4ULL, .folder = folder, .escaped = 1);
    // the place is the start's own until the job that puts the server there, as no reader reads a place with no
    // server
    CliPluginServer *const plugin = &s_plugin[starting->at];
    plugins_languages_read(json, server, plugin);
    plugin->sink = (start->sink != NULL) ? *start->sink : (CliServersSink){0};
    const char *methods[CLI_LSP_METHODS];
    unsigned int method_count = 0u;
    const int methods_read = plugins_methods_read(json, server, methods, &method_count, start->err_msg);
    CliLsp *const lsp =
        (methods_read && !words->full && mmgr_line_ok(&optioned))
            ? EMBED_CALL(cli_lsp_err_msg.start, CliLspErrMsgCfg, .err_msg = start->err_msg, .program = program,
                         .request = words->word_text, .count = words->count, .root = start->root, .options = options,
                         .length = optioned.at, .recv = plugins_recv, .context = plugin, .overseen = start->id,
                         .overseen_role = CLI_OVERSEER_SERVER, .methods = methods, .method_count = method_count)
            : NULL;
    starting->lsp = lsp;
    starting->started = (lsp != NULL);
    g_platform_guard->buf_release(words, g_cli_servers_owner);
    g_platform_guard->buf_release(options, g_cli_servers_owner);
}

// the place of the plugin's server reserved, as a job of the plugins ring. That is its own place where one runs or
// starts, else a free place marked in use with the plugin's id and no server. CLI_SERVERS_PLUGINS where every place is
// in use
static void plugins_reserved_job(void *context)
{
    // Explicit cast reads the context as the look at the place
    PluginsLook *const look = (PluginsLook *)context;
    look->at = EMBED_CALL(plugins_position, ServersPluginsCtx, .id = look->id);
    if (look->at < CLI_SERVERS_PLUGINS)
    {
        look->lsp = s_plugin[look->at].lsp;
        return;
    }
    unsigned int at = 0u;
    while ((at < CLI_SERVERS_PLUGINS) && s_plugin[at].used)
    {
        at += 1u;
    }
    if (at < CLI_SERVERS_PLUGINS)
    {
        s_plugin[at].used = 1;
        s_plugin[at].lsp = NULL;
        s_plugin[at].languages = 0u;
        (void)cellul.copy(&(CatenaFinitaCfg){.dst = s_plugin[at].id, .src = look->id, .cap = CLI_NAME_MAX_LEN});
    }
    look->at = (at < CLI_SERVERS_PLUGINS) ? at : CLI_SERVERS_PLUGINS;
    look->lsp = NULL;
}

// the server that a start made put in its place, or the place made free where none started, as a job of the plugins
// ring
static void plugins_placed_job(void *context)
{
    // Explicit cast reads the context as the start
    PluginsStarting *const starting = (PluginsStarting *)context;
    s_plugin[starting->at].lsp = starting->lsp;
    s_plugin[starting->at].used = (starting->lsp != NULL);
}

// The hand-over of the open files to a plugin's server that just started. It holds the start, and the files kept by
// their paths with their texts
typedef struct
{
    const PluginsStarting *starting;
    CliKeyed opened;
} PluginsHanding;

// One look at the place of a server that just started: the place, its server and a file's language. Then the
// protocol's name of the language copied out, empty where the server does not serve it
typedef struct
{
    unsigned int at;
    const CliLsp *lsp;
    const char *language;
    char name[CLI_NAME_MAX_LEN];
} PluginsNamed;

// a file that the editor has open, kept by its path with its text. The call runs in a job of the stores ring
static void plugins_open_kept(const CliEachKeyedEntryCfg *args)
{
    // Explicit cast reads the context as the files kept
    CliKeyed *const opened = (CliKeyed *)args->context;
    // the store holds the path beside the key, after the key's end. A path past the bound of a path is not a file
    // that the editor can open, and the hand-over leaves it out
    char path[CLI_PATH_MAX_LEN];
    if (args->entry.adjacent_size >= sizeof(path))
    {
        return;
    }
    (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){.cell = args->entry.cell,
                                                                 .offset = (embed_word)(args->entry.key_size + 1u),
                                                                 .dst = path,
                                                                 .bytes = (embed_word)args->entry.adjacent_size});
    path[args->entry.adjacent_size] = '\0';
    (void)EMBED_CALL(cli_keyed_key_adjacent.put, CliKeyedKeyAdjacentCfg, .keyed_out = opened, .key = path,
                     .adjacent_value = "", .text_cell = args->entry.cell, .text_at = args->entry.text_at,
                     .size_value = args->entry.text_size);
}

// each file that the editor has open kept, as a job of the stores ring
static void plugins_open_kept_job(void *context)
{
    EMBED_CALL(cli_keyed_each_table.each, CliKeyedEachCfg, .keyed = &g_cli_servers_texts, .each = plugins_open_kept,
               .context = context);
}

// the protocol's name of a language for the server in the place, copied out, as a job of the plugins ring
static void plugins_named_job(void *context)
{
    // Explicit cast reads the context as the look
    PluginsNamed *const named = (PluginsNamed *)context;
    const char *const name = (s_plugin[named->at].lsp == named->lsp)
                                 ? EMBED_CALL(plugins_by_name, ServersPluginsCtx, .plugin = &s_plugin[named->at],
                                              .language = named->language)
                                 : NULL;
    (void)cellul.copy(
        &(CatenaFinitaCfg){.dst = named->name, .src = (name != NULL) ? name : "", .cap = CLI_NAME_MAX_LEN});
}

// a file kept, opened in the server that just started where the server serves its language and does not have it open
static void plugins_open_handed(const CliEachKeyedEntryCfg *args)
{
    // Explicit cast reads the context as the hand-over
    const PluginsHanding *const handing = (const PluginsHanding *)args->context;
    CliLsp *const lsp = handing->starting->lsp;
    // the files kept hold only the paths within the bound of a path
    char path[CLI_PATH_MAX_LEN];
    (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){
        .cell = args->entry.cell, .offset = 0u, .dst = path, .bytes = (embed_word)args->entry.key_size});
    path[args->entry.key_size] = '\0';
    char language[CLI_NAME_MAX_LEN];
    if (!EMBED_CALL(cli_plugins_languages_path.language_for, CliPluginsLanguagesPathCfg, .path = path,
                    .id_out = language))
    {
        return;
    }
    PluginsNamed named = {handing->starting->at, lsp, language, {0}};
    cli_plugins_run(plugins_named_job, &named);
    if ((named.name[0] == '\0') || EMBED_CALL(cli_lsp_path_out.has, CliLspPathOutCfg, .lsp = lsp, .path = path))
    {
        return;
    }
    char ignored[256];
    VerbaLinea quiet = {ignored, sizeof(ignored), 0ULL};
    (void)EMBED_CALL(cli_lsp_err_msg_text.open, CliLspErrMsgTextCfg, .lsp = lsp, .path = path,
                     .language_id = named.name, .cell = args->entry.cell, .at = args->entry.text_at,
                     .length = args->entry.text_size, .err_msg = &quiet);
}

// The files that the editor has open, handed to the server that the start started. A job of the stores ring copies
// them, and the sends come after the job. The server's reader puts what the server sends through that ring, and a
// send in the job can wait on the reader
static void plugins_handed(const PluginsStarting *starting)
{
    PluginsHanding handing;
    memor.set(&(MemoriaCfg){.dst = &handing, .val = 0, .bytes = sizeof(handing)});
    handing.starting = starting;
    EMBED_CALL(cli_keyed_name.begin, CliKeyedNameCfg, .keyed_out = &handing.opened,
               .name = "files to hand a plugin's server", .entries_max = g_cli_servers_texts.entries_max);
    cli_servers_stores_run(plugins_open_kept_job, &handing.opened);
    EMBED_CALL(cli_keyed_each_table.each, CliKeyedEachCfg, .keyed = &handing.opened, .each = plugins_open_handed,
               .context = &handing);
    EMBED_CALL(cli_keyed_name.clear, CliKeyedNameCfg, .keyed_out = &handing.opened);
}

int cli_servers_plugin_start(const CliServersRootSinkCfg *args)
{
    // a place found in use is the plugin's own, whose server runs or starts
    PluginsLook look = {args->id, CLI_SERVERS_PLUGINS, NULL};
    cli_plugins_run(plugins_reserved_job, &look);
    if ((look.at < CLI_SERVERS_PLUGINS) && (look.lsp != NULL))
    {
        return 1;
    }
    if (look.at == CLI_SERVERS_PLUGINS)
    {
        mmgr_line_put(args->err_msg, cli_message("servers-plugins.servers-too-many-plugins"));
        return 0;
    }
    PluginsStarting starting = {args, look.at, 0, NULL};
    (void)EMBED_CALL(cli_plugins_settings_of_table.of, CliPluginsSettingsOfCfg, .id = args->id, .each = plugins_started,
                     .context = &starting);
    // the hand-over holds the server of its own, because a stop can take the place's hold once the server is there
    if (starting.started)
    {
        EMBED_CALL(cli_lsp_context.ref, CliLspContextCfg, .lsp = starting.lsp);
    }
    cli_plugins_run(plugins_placed_job, &starting);
    if (starting.started)
    {
        plugins_handed(&starting);
        EMBED_CALL(cli_lsp_context.unref, CliLspContextCfg, .lsp = starting.lsp);
    }
    return starting.started;
}

int cli_servers_plugin_answer(const CliServersErrMsgIdCfg *args)
{
    CliLsp *const lsp = EMBED_CALL(cli_servers_err_msg_server_internal.plugin_get, CliServersErrMsgServerCtx,
                                   .id = args->id, .err_msg = args->err_msg);
    const int done =
        (lsp != NULL) && EMBED_CALL(cli_lsp_answered_table.answered, CliLspAnsweredCfg, .lsp = lsp, .id = args->request,
                                    .result = args->result_text, .size = args->length, .err_msg = args->err_msg);
    if (lsp != NULL)
    {
        EMBED_CALL(cli_lsp_context.unref, CliLspContextCfg, .lsp = lsp);
    }
    return done;
}

// the place of the plugin's server made free where the server runs, and the server taken, as a job of the plugins
// ring
static void plugins_taken_job(void *context)
{
    // Explicit cast reads the context as the look at the place
    PluginsLook *const look = (PluginsLook *)context;
    look->at = EMBED_CALL(plugins_position, ServersPluginsCtx, .id = look->id);
    look->lsp = (look->at < CLI_SERVERS_PLUGINS) ? s_plugin[look->at].lsp : NULL;
    if (look->lsp != NULL)
    {
        s_plugin[look->at].used = 0;
        s_plugin[look->at].lsp = NULL;
    }
}

// the server of the plugin that runs, referenced, as a job of the plugins ring: NULL where none runs
static void plugins_referenced_job(void *context)
{
    // Explicit cast reads the context as the look at the place
    PluginsLook *const look = (PluginsLook *)context;
    look->at = EMBED_CALL(plugins_position, ServersPluginsCtx, .id = look->id);
    look->lsp = (look->at < CLI_SERVERS_PLUGINS) ? s_plugin[look->at].lsp : NULL;
    if (look->lsp != NULL)
    {
        EMBED_CALL(cli_lsp_context.ref, CliLspContextCfg, .lsp = look->lsp);
    }
}

void cli_servers_plugin_stop(const CliServersRootSinkCfg *args)
{
    // the place made free in a job where its server runs, and the server stopped after the job. A place whose start
    // goes on stays the start's
    PluginsLook look = {args->id, CLI_SERVERS_PLUGINS, NULL};
    cli_plugins_run(plugins_taken_job, &look);
    CliLsp *const lsp = look.lsp;
    if (lsp != NULL)
    {
        EMBED_CALL(cli_lsp_context.stop, CliLspContextCfg, .lsp = lsp);
        EMBED_CALL(cli_lsp_context.unref, CliLspContextCfg, .lsp = lsp);
    }
}

// the server of plugin `id`, referenced, or NULL with why given where none runs
CliLsp *cli_servers_plugin_get(const CliServersErrMsgServerCtx *args)
{
    PluginsLook look = {args->id, CLI_SERVERS_PLUGINS, NULL};
    cli_plugins_run(plugins_referenced_job, &look);
    CliLsp *const lsp = look.lsp;
    if (lsp == NULL)
    {
        cli_message_put(&(CliMessageCfg){.id = "servers-plugins.no-server-plugin-runs",
                                         .out = args->err_msg,
                                         .names = (const char *const[]){"id"},
                                         .values = (const char *const[]){args->id},
                                         .count = 1u});
    }
    return lsp;
}

int cli_servers_plugin_request(const CliServersErrMsgCfg *args)
{
    const char *method = args->method;
    const char *params = args->params;
    unsigned long long length = args->length;
    unsigned long long wait = args->wait;
    VerbaLinea *err_msg = args->err_msg;
    CliLsp *const lsp = EMBED_CALL(cli_servers_err_msg_server_internal.plugin_get, CliServersErrMsgServerCtx,
                                   .id = args->id, .err_msg = err_msg);
    CliLspAnswer answer = {NULL, NULL, 0ULL};
    const int done = (lsp != NULL) && EMBED_CALL(cli_lsp_err_msg_length.request, CliLspErrMsgLengthCfg, .lsp = lsp,
                                                 .method = method, .params = params, .length = length, .wait = wait,
                                                 .answer = &answer, .err_msg = err_msg);
    if (lsp != NULL)
    {
        EMBED_CALL(cli_lsp_context.unref, CliLspContextCfg, .lsp = lsp);
    }
    if (done)
    {
        (void)mmgr_line_put_n(args->result, answer.text, answer.size);
    }
    g_platform_guard->buf_release(answer.message, g_cli_servers_owner);
    return done;
}

int cli_servers_plugin_notify(const CliServersErrMsgCfg *args)
{
    const char *method = args->method;
    const char *params = args->params;
    unsigned long long length = args->length;
    VerbaLinea *err_msg = args->err_msg;
    CliLsp *const lsp = EMBED_CALL(cli_servers_err_msg_server_internal.plugin_get, CliServersErrMsgServerCtx,
                                   .id = args->id, .err_msg = err_msg);
    const int done =
        (lsp != NULL) && EMBED_CALL(cli_lsp_err_msg_length.notify, CliLspErrMsgLengthCfg, .lsp = lsp, .method = method,
                                    .params = params, .length = length, .err_msg = err_msg);
    if (lsp != NULL)
    {
        EMBED_CALL(cli_lsp_context.unref, CliLspContextCfg, .lsp = lsp);
    }
    return done;
}

// The servers that a change goes to: the change, and each server referenced with the name of the file's language for
// it. The name is NULL where the server does not serve it. Each name is a copy in `names`, which a stop of its server
// does not change. Last, their count
typedef struct
{
    const CliPluginsChange *change;
    CliLsp *owners[CLI_SERVERS_PLUGINS];
    const char *named[CLI_SERVERS_PLUGINS];
    char names[CLI_SERVERS_PLUGINS][CLI_NAME_MAX_LEN];
    unsigned int count;
} PluginsGathered;

// each running server that serves the changed file's language or has the file open, referenced, as a job of the
// plugins ring
static void plugins_gathered_job(void *context)
{
    // Explicit cast reads the context as the servers gathered
    PluginsGathered *const gathered = (PluginsGathered *)context;
    for (unsigned int at = 0u; at < CLI_SERVERS_PLUGINS; at += 1u)
    {
        const char *const name =
            (s_plugin[at].used && (s_plugin[at].lsp != NULL) && (gathered->change->language != NULL))
                ? EMBED_CALL(plugins_by_name, ServersPluginsCtx, .plugin = &s_plugin[at],
                             .language = gathered->change->language)
                : NULL;
        if (s_plugin[at].used && (s_plugin[at].lsp != NULL) &&
            ((name != NULL) || EMBED_CALL(cli_lsp_path_out.has, CliLspPathOutCfg, .lsp = s_plugin[at].lsp,
                                          .path = gathered->change->path)))
        {
            EMBED_CALL(cli_lsp_context.ref, CliLspContextCfg, .lsp = s_plugin[at].lsp);
            gathered->owners[gathered->count] = s_plugin[at].lsp;
            // the name copied out of the place, which a later start can take
            (void)cellul.copy(&(CatenaFinitaCfg){
                .dst = gathered->names[gathered->count], .src = (name != NULL) ? name : "", .cap = CLI_NAME_MAX_LEN});
            gathered->named[gathered->count] = (name != NULL) ? gathered->names[gathered->count] : NULL;
            gathered->count += 1u;
        }
    }
}

// what the editor did to a file, sent to each plugin server that serves it or has it open. The call returns how many
// servers got it
static unsigned int plugins_change_send(const ServersPluginsCtx *args)
{
    // the servers that serve the file or have it open gathered and referenced in a job, and each sent the change
    // after it
    PluginsGathered gathered = {args->change, {NULL}, {NULL}, {{0}}, 0u};
    cli_plugins_run(plugins_gathered_job, &gathered);
    CliLsp *const *const owners = gathered.owners;
    const char *const *const named = gathered.named;
    const unsigned int count = gathered.count;
    char why[256];
    VerbaLinea err_msg = {why, sizeof(why), 0ULL};
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        const int has =
            EMBED_CALL(cli_lsp_path_out.has, CliLspPathOutCfg, .lsp = owners[at], .path = args->change->path);
        if (args->change->closes && has)
        {
            (void)EMBED_CALL(cli_lsp_err_msg_text.close, CliLspErrMsgTextCfg, .lsp = owners[at],
                             .path = args->change->path, .err_msg = &err_msg);
        }
        else if (!args->change->closes && has)
        {
            (void)EMBED_CALL(cli_lsp_err_msg_text.change, CliLspErrMsgTextCfg, .lsp = owners[at],
                             .path = args->change->path, .text = args->change->text, .length = args->change->size,
                             .err_msg = &err_msg);
        }
        else if (!args->change->closes && (named[at] != NULL))
        {
            (void)EMBED_CALL(cli_lsp_err_msg_text.open, CliLspErrMsgTextCfg, .lsp = owners[at],
                             .path = args->change->path, .language_id = named[at], .text = args->change->text,
                             .length = args->change->size, .err_msg = &err_msg);
        }
        EMBED_CALL(cli_lsp_context.unref, CliLspContextCfg, .lsp = owners[at]);
    }
    return count;
}

int cli_servers_plugins_open(const CliServersPathSizeLanguageCtx *args)
{
    const CliPluginsChange change = {args->path, args->language, args->text, args->size, 0};
    return EMBED_CALL(plugins_change_send, ServersPluginsCtx, .change = &change) > 0u;
}

void cli_servers_plugins_change(const CliServersPathSizeLanguageCtx *args)
{
    const CliPluginsChange change = {args->path, NULL, args->text, args->size, 0};
    (void)EMBED_CALL(plugins_change_send, ServersPluginsCtx, .change = &change);
}

void cli_servers_plugins_close(const CliServersPathLspCtx *args)
{
    const CliPluginsChange change = {args->path, NULL, "", 0ULL, 1};
    (void)EMBED_CALL(plugins_change_send, ServersPluginsCtx, .change = &change);
}

// A look for the next plugin server that has a file open: the look's arguments, and the server found
typedef struct
{
    const CliServersPathIdCtx *args;
    CliLsp *found;
} PluginsOwner;

// the next plugin server from `at` that has the file open, referenced, its id written, as a job of the plugins
// ring
static void plugins_owner_job(void *context)
{
    // Explicit cast reads the context as the look for an owner
    PluginsOwner *const owner = (PluginsOwner *)context;
    const CliServersPathIdCtx *const args = owner->args;
    unsigned int *at = args->at_pointer;
    const char *path = args->path;
    CliLsp *found = NULL;
    while ((found == NULL) && (*at < CLI_SERVERS_PLUGINS))
    {
        const CliPluginServer *const plugin = &s_plugin[*at];
        *at += 1u;
        if (plugin->used && (plugin->lsp != NULL) &&
            EMBED_CALL(cli_lsp_path_out.has, CliLspPathOutCfg, .lsp = plugin->lsp, .path = path))
        {
            EMBED_CALL(cli_lsp_context.ref, CliLspContextCfg, .lsp = plugin->lsp);
            found = plugin->lsp;
            memor.cpy(&(MemoriaCfg){.dst = args->id_out, .src = plugin->id, .bytes = CLI_NAME_MAX_LEN});
        }
    }
    owner->found = found;
}

CliLsp *cli_servers_plugin_owner_get(const CliServersPathIdCtx *args)
{
    PluginsOwner owner = {args, NULL};
    cli_plugins_run(plugins_owner_job, &owner);
    return owner.found;
}
