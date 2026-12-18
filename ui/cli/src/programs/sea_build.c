// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// sea_build.c: a script built into a single executable of Node's. From Node 25.5 that is by `node --build-sea`, and
// before it by Node's documented steps. The call writes node's copy in pieces from its mapping, and never reads node
// whole
#include "../../../../includes/callback_cfg/callback_cfg.h"
#include "../../../../includes/pool/pool.h"
#include "../../../../includes/messages/messages.h"
#include "../../../../includes/text/text.h"
#include "../../../../includes/executables/executables.h"
#include "../../../../includes/sea/sea.h"
#include "../../../../includes/command_line/cli_internal_calls.h"

// the max bytes of a script read, and the max modules outside Node reported
#define CLI_SEA_SCRIPT (1u << 22u)

#define CLI_SEA_REQUESTED 64u

typedef struct
{
    QuerySink sink;
    const char *text;
    const char *path;
    const char *extension;
    char *out;
    VerbaLinea *line;
    const char *node;
    const char *const *request;
    unsigned int count;
    VerbaLinea *err_msg;
    const char *how;
} SeaBuildCtx;
// a line printed through `sink`
EMBED_INLINE void cli_print(const SeaBuildCtx *args)
{
    EMBED_CALL(args->sink.print, CliEachLineSizeCfg, .context = args->sink.context, .line = args->text,
               .size = cellul.len(&(CatenaFinitaCfg){.src = args->text, .cap = CLI_POOL_BYTES}));
}

// `path` with its file's extension, where it has one, put as `extension` into `out`, sized for CLI_PATH_MAX_LEN
EMBED_INLINE void cli_with_extension(const SeaBuildCtx *args)
{
    const unsigned long long whole = cellul.len(&(CatenaFinitaCfg){.src = args->path, .cap = CLI_POOL_BYTES});
    const unsigned long long name_at = EMBED_CALL(cli_text_at_size_classes.back_any, CliTextAtSizeClassesCfg,
                                                  .text = args->path, .at = whole, .set = "/\\");
    // a dot counts past the name's first character, so that a name that starts with a dot has no extension for it
    const unsigned long long past_first = (name_at < whole) ? (name_at + 1ULL) : whole;
    const unsigned long long dot_end =
        EMBED_CALL(cli_text_at_size_classes.back_any, CliTextAtSizeClassesCfg, .text = args->path + past_first,
                   .at = whole - past_first, .set = ".");
    VerbaLinea line = {args->out, CLI_PATH_MAX_LEN, 0ULL};
    mmgr_line_put_n(&line, args->path, (dot_end != 0ULL) ? (past_first + dot_end - 1ULL) : whole);
    mmgr_line_ch(&line, '.');
    mmgr_line_put(&line, args->extension);
    mmgr_line_finish(&line);
}

// `path` with `/` between its parts, written as a JSON string after `line`
EMBED_INLINE void cli_slash(const SeaBuildCtx *args)
{
    char slashed[CLI_PATH_MAX_LEN];
    memor.cpy(&(MemoriaCfg){.dst = slashed,
                            .src = args->path,
                            .bytes = cellul.len(&(CatenaFinitaCfg){.src = args->path, .cap = CLI_POOL_BYTES}) + 1u});
    EMBED_CALL(cli_text_size_from.swap, CliTextSizeFromCfg, .text_out = slashed,
               .size = cellul.len(&(CatenaFinitaCfg){.src = slashed, .cap = CLI_POOL_BYTES}), .from = '\\', .to = '/');
    char quoted[CLI_PATH_MAX_LEN * 2u];
    VerbaLinea json = {quoted, sizeof(quoted), 0ULL};
    mmgr_line_ch(&json, '"');
    EMBED_CALL(cli_text_size_set.append_mark, CliTextSizeSetCfg, .out = &json, .text = slashed, .set = "\"\\",
               .mark = '\\');
    mmgr_line_ch(&json, '"');
    mmgr_line_finish(&json);
    mmgr_line_put(args->line, quoted);
}

// node run with `args`, `count` of them, each line it writes printed as it ends: 1, or 0 with why given where it fails
EMBED_INLINE int cli_node_run(const SeaBuildCtx *args)
{
    unsigned int count = args->count;
    VerbaLinea *err_msg = args->err_msg;
    char displayed[CLI_PATH_MAX_LEN * 2u];
    VerbaLinea line = {displayed, sizeof(displayed), 0ULL};
    mmgr_line_put(&line, "$ node");
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        mmgr_line_ch(&line, ' ');
        mmgr_line_put(&line, args->request[at]);
    }
    mmgr_line_finish(&line);
    EMBED_CALL(cli_print, SeaBuildCtx, .sink = args->sink, .text = displayed);
    const char *words[8] = {args->node, NULL, NULL, NULL, NULL, NULL, NULL, NULL};
    for (unsigned int at = 0u; (at < count) && (at < 6u); at += 1u)
    {
        words[at + 1u] = args->request[at];
    }
    CliRunResult *const run_result = cli_run_result_alloc();
    char why[CLI_PATH_MAX_LEN];
    VerbaLinea unstarted = {why, sizeof(why), 0ULL};
    if (!EMBED_CALL(cli_words_internal.run, CliWordsCtx, .words = words, .folder = NULL, .settings = NULL, .count = 0u,
                    .run_result = run_result, .err_msg = &unstarted))
    {
        EMBED_CALL(cli_words_internal.run_result_free, CliWordsCtx, .run_result = run_result);
        mmgr_line_put(err_msg, cli_message("sea-build.node"));
        mmgr_line_put_n(err_msg, why, unstarted.at);
        return 0;
    }
    for (unsigned int stream = 0u; stream < 2u; stream += 1u)
    {
        const char *text = (stream == 0u) ? run_result->out : run_result->err;
        while (text[0] != '\0')
        {
            const char *stop = text;
            stop += EMBED_CALL(cli_text_at_size_classes.to_any, CliTextAtSizeClassesCfg, .text = stop, .at = 0ULL,
                               .size = cellul.len(&(CatenaFinitaCfg){.src = stop, .cap = CLI_POOL_BYTES}), .set = "\n");
            const unsigned long long length =
                (unsigned long long)(stop - text) - (((stop > text) && (stop[-1] == '\r')) ? 1ULL : 0ULL);
            EMBED_CALL(args->sink.print, CliEachLineSizeCfg, .context = args->sink.context, .line = text,
                       .size = length);
            text = (stop[0] != '\0') ? (stop + 1) : stop;
        }
    }
    const long long code = run_result->code;
    EMBED_CALL(cli_words_internal.run_result_free, CliWordsCtx, .run_result = run_result);
    if (code != 0LL)
    {
        // the build runs node with two words each time. Thus a request is always there
        cli_message_put(&(CliMessageCfg){.id = "sea-build.node-ended-exit-code",
                                         .out = err_msg,
                                         .names = (const char *const[]){"request"},
                                         .values = (const char *const[]){(count != 0u) // GCOVR_EXCL_BR_WITHOUT_HIT: 1/2
                                                                             ? args->request[0]
                                                                             : ""},
                                         .count = 1u});
        if (code < 0LL)
        {
            mmgr_line_put(err_msg, cli_message("sea-build.message"));
        }
        // the code's size, its sign written apart
        mmgr_line_decimal(err_msg, (unsigned long long)((code < 0LL) ? -code : code), 1u);
        return 0;
    }
    return 1;
}

// a report that the call could not read or write `path`, from the catalog ID `how`
EMBED_INLINE int cli_fail(const SeaBuildCtx *args)
{
    cli_message_put(&(CliMessageCfg){.id = args->how,
                                     .out = args->err_msg,
                                     .names = (const char *const[]){"path"},
                                     .values = (const char *const[]){args->path},
                                     .count = 1u});
    return 0;
}

// What one call of cli_sea_build works in, a cell of the temporary tier that the call takes and gives back. The cell
// counts to g_cli_sea_work_state_owner. g_cli_sea_owner counts what the build holds of the script and of node alone
typedef struct
{
    char requested[CLI_SEA_REQUESTED][CLI_NAME_MAX_LEN];
} CliSeaBuildCell;

// cli_sea_build, working in `cell`
static int cli_sea_build_with(const CliSeaNodeCfg *args, CliSeaBuildCell *cell)
{
    char config_text[CLI_PATH_MAX_LEN * 4u];
    // the reader names the script and the executable, and the build writes each in the room of a path
    const char *const paths[2] = {args->main, args->output};
    for (unsigned int at = 0u; at < 2u; at += 1u)
    {
        if (cellul.len(&(CatenaFinitaCfg){.src = paths[at], .cap = CLI_PATH_MAX_LEN}) == CLI_PATH_MAX_LEN)
        {
            return EMBED_CALL(cli_fail, SeaBuildCtx, .path = paths[at], .how = "sea-build.path-too-long",
                              .err_msg = args->err_msg);
        }
    }
    unsigned long long script_size = 0ULL;
    // the script read as its text, the zero of the slack after it
    const unsigned char *const mapped = EMBED_CALL(cli_path_internal.file_alloc, CliPathCtx, .path = args->main,
                                                   .size_pointer = &script_size, .owner = g_cli_sea_owner);
    if ((mapped == NULL) || (script_size >= CLI_SEA_SCRIPT))
    {
        g_platform_guard->buf_release((void *)(embed_word)mapped, g_cli_sea_owner);
        return EMBED_CALL(cli_fail, SeaBuildCtx, .path = args->main, .how = "sea-build.cannot-read",
                          .err_msg = args->err_msg);
    }
    const unsigned int required = EMBED_CALL(cli_sea_table.outside, CliSeaCfg, .text = (const char *)mapped,
                                             .found = cell->requested, .capacity = CLI_SEA_REQUESTED);
    g_platform_guard->buf_release((void *)(embed_word)mapped, g_cli_sea_owner);
    if (required != 0u)
    {
        char modules[CLI_ERR_MSG_MAX_LEN];
        VerbaLinea modules_line = {modules, sizeof(modules), 0ULL};
        for (unsigned int at = 0u; at < required; at += 1u)
        {
            mmgr_line_put(&modules_line, (at != 0u) ? ", " : "");
            mmgr_line_put(&modules_line, cell->requested[at]);
        }
        (void)mmgr_line_finish(&modules_line);
        cli_message_put(&(CliMessageCfg){.id = "sea-build.modules-not-bundled",
                                         .out = args->err_msg,
                                         .names = (const char *const[]){"main", "modules"},
                                         .values = (const char *const[]){args->main, modules},
                                         .count = 2u});
        return 0;
    }
    memor.cpy(&(MemoriaCfg){.dst = args->made,
                            .src = args->output,
                            .bytes = cellul.len(&(CatenaFinitaCfg){.src = args->output, .cap = CLI_POOL_BYTES}) + 1u});
    // an output named with no extension takes the one a program's file takes here, where it takes one
    const char *const extension = cli_sea_system.program_extension();
    const char *name = args->output;
    const unsigned long long name_end =
        EMBED_CALL(cli_text_at_size_classes.back_any, CliTextAtSizeClassesCfg, .text = args->output,
                   .at = cellul.len(&(CatenaFinitaCfg){.src = args->output, .cap = CLI_POOL_BYTES}), .set = "/\\");
    name = (name_end != 0ULL) ? (args->output + name_end) : name;
    if ((extension != NULL) && (name[0] != '\0') &&
        (cellul.chr(&(CatenaFinitaCfg){.src = name + 1, .cap = CLI_POOL_BYTES, .byte = '.'}) == NULL))
    {
        EMBED_CALL(cli_with_extension, SeaBuildCtx, .path = args->output, .extension = extension, .out = args->made);
    }
    char folder[CLI_PATH_MAX_LEN];
    if (EMBED_CALL(cli_path_out_type_internal.path_parent, CliPathOutTypeCtx, .path = args->made, .out = folder) &&
        !EMBED_CALL(query_folder_context_internal.folder_init, QueryFolderContextCtx, .folder = folder))
    {
        return EMBED_CALL(cli_fail, SeaBuildCtx, .path = folder, .how = "sea-build.cannot-make",
                          .err_msg = args->err_msg);
    }
    unsigned long long major = 0ULL;
    unsigned long long minor = 0ULL;
    if (!EMBED_CALL(cli_executables_version.read, CliExecutablesVersionCfg, .program = args->node, .major = &major,
                    .minor = &minor, .err_msg = args->err_msg))
    {
        return 0;
    }
    const char *const format = args->module ? "module" : "commonjs";
    char config[CLI_PATH_MAX_LEN];
    char config_slashed[CLI_PATH_MAX_LEN];
    EMBED_CALL(cli_with_extension, SeaBuildCtx, .path = args->made, .extension = "sea.json", .out = config);
    memor.cpy(&(MemoriaCfg){.dst = config_slashed,
                            .src = config,
                            .bytes = cellul.len(&(CatenaFinitaCfg){.src = config, .cap = CLI_POOL_BYTES}) + 1u});
    EMBED_CALL(cli_text_size_from.swap, CliTextSizeFromCfg, .text_out = config_slashed,
               .size = cellul.len(&(CatenaFinitaCfg){.src = config_slashed, .cap = CLI_POOL_BYTES}), .from = '\\',
               .to = '/');
    const int builds_itself = (major > 25ULL) || ((major == 25ULL) && (minor >= 5ULL));
    if (!builds_itself && (major < 20ULL))
    {
        cli_message_put(&(CliMessageCfg){
            .id = "sea-build.node-makes-no-single",
            .out = args->err_msg,
            .number_names = (const char *const[]){"major", "minor"},
            .numbers = (const unsigned long long[]){(unsigned long long)(major), (unsigned long long)(minor)},
            .number_count = 2u});
        return 0;
    }
    if (!builds_itself && !EMBED_CALL(cli_sea_system.older_node, CliSeaSystemCfg, .major = major, .minor = minor,
                                      .err_msg = args->err_msg))
    {
        return 0;
    }
    char blob[CLI_PATH_MAX_LEN];
    EMBED_CALL(cli_with_extension, SeaBuildCtx, .path = args->made, .extension = "blob", .out = blob);
    VerbaLinea text = {config_text, sizeof(config_text), 0ULL};
    mmgr_line_put(&text, "{\n  \"main\": ");
    EMBED_CALL(cli_slash, SeaBuildCtx, .line = &text, .path = args->main);
    mmgr_line_put(&text, ",\n  \"output\": ");
    EMBED_CALL(cli_slash, SeaBuildCtx, .line = &text, .path = builds_itself ? args->made : blob);
    if (builds_itself || args->module)
    {
        mmgr_line_put(&text, ",\n  \"mainFormat\": \"");
        mmgr_line_put(&text, format);
        mmgr_line_ch(&text, '"');
    }
    mmgr_line_put(&text, ",\n  \"disableExperimentalSEAWarning\": true\n}\n");
    if (!mmgr_line_ok(&text) || !EMBED_CALL(query_path_bytes_size_internal.file_write, QueryPathBytesSizeCtx,
                                            .path = config, .bytes = config_text, .size = text.at))
    {
        return EMBED_CALL(cli_fail, SeaBuildCtx, .path = config, .how = "sea-build.cannot-write",
                          .err_msg = args->err_msg);
    }
    const char *const arguments[2] = {builds_itself ? "--build-sea" : "--experimental-sea-config", config_slashed};
    if (!EMBED_CALL(cli_node_run, SeaBuildCtx, .node = args->node, .request = arguments, .count = 2u,
                    .sink = args->sink, .err_msg = args->err_msg))
    {
        return 0;
    }
    if (builds_itself)
    {
        return 1;
    }
    unsigned long long data_size = 0ULL;
    const unsigned char *const data = EMBED_CALL(cli_path_internal.file_alloc, CliPathCtx, .path = blob,
                                                 .size_pointer = &data_size, .owner = g_cli_sea_owner);
    if (data == NULL)
    {
        return EMBED_CALL(cli_fail, SeaBuildCtx, .path = blob, .how = "sea-build.cannot-read",
                          .err_msg = args->err_msg);
    }
    char print_line[CLI_PATH_MAX_LEN * 2u];
    VerbaLinea copy = {print_line, sizeof(print_line), 0ULL};
    cli_message_put(&(CliMessageCfg){.id = "sea-build.copying",
                                     .out = &copy,
                                     .names = (const char *const[]){"from", "to"},
                                     .values = (const char *const[]){args->node, args->made},
                                     .count = 2u});
    mmgr_line_finish(&copy);
    EMBED_CALL(cli_print, SeaBuildCtx, .sink = args->sink, .text = print_line);
    unsigned long long size = 0ULL;
    const unsigned char *const program = EMBED_CALL(cli_path_internal.file_alloc, CliPathCtx, .path = args->node,
                                                    .size_pointer = &size, .owner = g_cli_sea_owner);
    int done = program != NULL;
    if (!done)
    {
        EMBED_CALL(cli_fail, SeaBuildCtx, .path = args->node, .how = "sea-build.cannot-read", .err_msg = args->err_msg);
    }
    done =
        done && EMBED_CALL(cli_sea_system.copy, CliSeaSystemCfg, .program = program, .size = size, .data = data,
                           .data_size = data_size, .output = args->made, .sink = args->sink, .err_msg = args->err_msg);
    g_platform_guard->buf_release((void *)(embed_word)program, g_cli_sea_owner);
    g_platform_guard->buf_release((void *)(embed_word)data, g_cli_sea_owner);
    if (done)
    {
        EMBED_CALL(cli_print, SeaBuildCtx, .sink = args->sink, .text = cli_message("sea-build.turned-fuse-1"));
    }
    return done;
}

int cli_sea_build(const CliSeaNodeCfg *args)
{
    CliSeaBuildCell *const cell = g_platform_guard->temporary_buf_alloc(sizeof(*cell), g_cli_sea_work_state_owner);
    if (cell == NULL)
    {
        return 0;
    }
    // the record starts zero, as the statics that it holds did
    memor.set(&(MemoriaCfg){.dst = cell, .val = 0, .bytes = sizeof(*cell)});
    const int done = cli_sea_build_with(args, cell);
    g_platform_guard->buf_release(cell, g_cli_sea_work_state_owner);
    return done;
}
