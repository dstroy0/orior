// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// sea_build.c: a script built into a single executable of Node's. From Node 25.5 that is by `node --build-sea`, and
// before it by Node's documented steps. The call writes node's copy in pieces from its mapping, and never reads node
// whole
#include "../../../../includes/base/callback_cfg/callback_cfg.h"
#include "../../../../includes/base/pool/pool.h"
#include "../../../../includes/develop/executables/executables.h"
#include "../../../../includes/develop/sea/sea.h"
#include "../../../../includes/program/command_line/command_line_base_calls.h"
#include "../../../../includes/text/messages/messages.h"
#include "../../../../includes/text/text.h"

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
    EMBED_CALL(args->sink.print, EachLineSizeCfg, .context = args->sink.context, .line = args->text,
               .size = cellul.len(&(CatenaFinitaCfg){.src = args->text, .cap = POOL_BYTES}));
}

// `path` with its file's extension, where it has one, put as `extension` into `out`, sized for PATH_MAX_LEN
EMBED_INLINE void cli_with_extension(const SeaBuildCtx *args)
{
    const unsigned long long whole = cellul.len(&(CatenaFinitaCfg){.src = args->path, .cap = POOL_BYTES});
    const unsigned long long name_at =
        EMBED_CALL(text_at_size_classes.back_any, TextAtSizeClassesCfg, .text = args->path, .at = whole, .set = "/\\");
    // a dot counts past the name's first character, so that a name that starts with a dot has no extension for it
    const unsigned long long past_first = (name_at < whole) ? (name_at + 1ULL) : whole;
    const unsigned long long dot_end =
        EMBED_CALL(text_at_size_classes.back_any, TextAtSizeClassesCfg, .text = args->path + past_first,
                   .at = whole - past_first, .set = ".");
    VerbaLinea line = {args->out, PATH_MAX_LEN, 0ULL};
    mmgr_line_put_n(&line, args->path, (dot_end != 0ULL) ? (past_first + dot_end - 1ULL) : whole);
    mmgr_line_ch(&line, '.');
    mmgr_line_put(&line, args->extension);
    mmgr_line_finish(&line);
}

// `path` with `/` between its parts, written as a JSON string after `line`
EMBED_INLINE void cli_slash(const SeaBuildCtx *args)
{
    char slashed[PATH_MAX_LEN];
    memor.cpy(&(MemoriaCfg){.dst = slashed,
                            .src = args->path,
                            .bytes = cellul.len(&(CatenaFinitaCfg){.src = args->path, .cap = POOL_BYTES}) + 1u});
    EMBED_CALL(text_size_from.swap, TextSizeFromCfg, .text_out = slashed,
               .size = cellul.len(&(CatenaFinitaCfg){.src = slashed, .cap = POOL_BYTES}), .from = '\\', .to = '/');
    char quoted[PATH_MAX_LEN * 2u];
    VerbaLinea json = {quoted, EMBED_SIZEOF(quoted), 0ULL};
    mmgr_line_ch(&json, '"');
    EMBED_CALL(text_size_set.append_mark, TextSizeSetCfg, .out = &json, .text = slashed, .set = "\"\\", .mark = '\\');
    mmgr_line_ch(&json, '"');
    mmgr_line_finish(&json);
    mmgr_line_put(args->line, quoted);
}

// node run with `args`, `count` of them, each line it writes printed as it ends: 1, or 0 with why given where it fails
EMBED_INLINE int cli_node_run(const SeaBuildCtx *args)
{
    unsigned int count = args->count;
    VerbaLinea *err_msg = args->err_msg;
    char displayed[PATH_MAX_LEN * 2u];
    VerbaLinea line = {displayed, EMBED_SIZEOF(displayed), 0ULL};
    mmgr_line_put(&line, "$ node");
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        mmgr_line_ch(&line, ' ');
        mmgr_line_put(&line, args->request[at]);
    }
    mmgr_line_finish(&line);
    EMBED_CALL(cli_print, SeaBuildCtx, .sink = args->sink, .text = displayed);
    const char *words[8] = {args->node, EMBED_NULL, EMBED_NULL, EMBED_NULL,
                            EMBED_NULL, EMBED_NULL, EMBED_NULL, EMBED_NULL};
    for (unsigned int at = 0u; (at < count) && (at < 6u); at += 1u)
    {
        words[at + 1u] = args->request[at];
    }
    RunResult *const run_result = run_result_alloc();
    char why[PATH_MAX_LEN];
    VerbaLinea unstarted = {why, EMBED_SIZEOF(why), 0ULL};
    if (!EMBED_CALL(words_internal.run, WordsCtx, .words = words, .folder = EMBED_NULL, .settings = EMBED_NULL,
                    .count = 0u, .run_result = run_result, .err_msg = &unstarted))
    {
        EMBED_CALL(words_internal.run_result_free, WordsCtx, .run_result = run_result);
        mmgr_line_put(err_msg, command_line_message("sea-build.node"));
        mmgr_line_put_n(err_msg, why, unstarted.at);
        return 0;
    }
    for (unsigned int stream = 0u; stream < 2u; stream += 1u)
    {
        const char *text = (stream == 0u) ? run_result->out : run_result->err;
        while (text[0] != '\0')
        {
            const char *stop = text;
            stop += EMBED_CALL(text_at_size_classes.to_any, TextAtSizeClassesCfg, .text = stop, .at = 0ULL,
                               .size = cellul.len(&(CatenaFinitaCfg){.src = stop, .cap = POOL_BYTES}), .set = "\n");
            const unsigned long long length =
                (unsigned long long)(stop - text) - (((stop > text) && (stop[-1] == '\r')) ? 1ULL : 0ULL);
            EMBED_CALL(args->sink.print, EachLineSizeCfg, .context = args->sink.context, .line = text, .size = length);
            text = (stop[0] != '\0') ? (stop + 1) : stop;
        }
    }
    const long long code = run_result->code;
    EMBED_CALL(words_internal.run_result_free, WordsCtx, .run_result = run_result);
    if (code != 0LL)
    {
        // the build runs node with two words each time. Thus a request is always there
        command_line_message_put(
            &(MessageCfg){.id = "sea-build.node-ended-exit-code",
                          .out = err_msg,
                          .names = (const char *const[]){"request"},
                          .values = (const char *const[]){(count != 0u) // GCOVR_EXCL_BR_WITHOUT_HIT: 1/2
                                                              ? args->request[0]
                                                              : ""},
                          .count = 1u});
        if (code < 0LL)
        {
            mmgr_line_put(err_msg, command_line_message("sea-build.message"));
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
    command_line_message_put(&(MessageCfg){.id = args->how,
                                           .out = args->err_msg,
                                           .names = (const char *const[]){"path"},
                                           .values = (const char *const[]){args->path},
                                           .count = 1u});
    return 0;
}

// What one call of sea_build works in, a cell of the temporary tier that the call takes and gives back. The cell
// counts to g_sea_work_state_owner. g_sea_owner counts what the build holds of the script and of node alone
typedef struct
{
    char requested[CLI_SEA_REQUESTED][NAME_MAX_LEN];
} CliSeaBuildCell;

// sea_build, working in `cell`
static int cli_sea_build_with(const SeaNodeCfg *args, CliSeaBuildCell *cell)
{
    char config_text[PATH_MAX_LEN * 4u];
    // the reader names the script and the executable, and the build writes each in the room of a path
    const char *const paths[2] = {args->main, args->output};
    for (unsigned int at = 0u; at < 2u; at += 1u)
    {
        if (cellul.len(&(CatenaFinitaCfg){.src = paths[at], .cap = PATH_MAX_LEN}) == PATH_MAX_LEN)
        {
            return EMBED_CALL(cli_fail, SeaBuildCtx, .path = paths[at], .how = "sea-build.path-too-long",
                              .err_msg = args->err_msg);
        }
    }
    unsigned long long script_size = 0ULL;
    // the script read as its text, the zero of the slack after it
    const unsigned char *const mapped = EMBED_CALL(path_internal.file_alloc, CommandLinePathCtx, .path = args->main,
                                                   .size_pointer = &script_size, .owner = g_sea_owner);
    if ((mapped == EMBED_NULL) || (script_size >= CLI_SEA_SCRIPT))
    {
        g_platform_guard->buf_release((void *)(embed_word)mapped, g_sea_owner);
        return EMBED_CALL(cli_fail, SeaBuildCtx, .path = args->main, .how = "sea-build.cannot-read",
                          .err_msg = args->err_msg);
    }
    const unsigned int required = EMBED_CALL(sea_table.outside, SeaCfg, .text = (const char *)mapped,
                                             .found = cell->requested, .capacity = CLI_SEA_REQUESTED);
    g_platform_guard->buf_release((void *)(embed_word)mapped, g_sea_owner);
    if (required != 0u)
    {
        char modules[ERR_MSG_MAX_LEN];
        VerbaLinea modules_line = {modules, EMBED_SIZEOF(modules), 0ULL};
        for (unsigned int at = 0u; at < required; at += 1u)
        {
            mmgr_line_put(&modules_line, (at != 0u) ? ", " : "");
            mmgr_line_put(&modules_line, cell->requested[at]);
        }
        (void)mmgr_line_finish(&modules_line);
        command_line_message_put(&(MessageCfg){.id = "sea-build.modules-not-bundled",
                                               .out = args->err_msg,
                                               .names = (const char *const[]){"main", "modules"},
                                               .values = (const char *const[]){args->main, modules},
                                               .count = 2u});
        return 0;
    }
    memor.cpy(&(MemoriaCfg){.dst = args->made,
                            .src = args->output,
                            .bytes = cellul.len(&(CatenaFinitaCfg){.src = args->output, .cap = POOL_BYTES}) + 1u});
    // an output named with no extension takes the one a program's file takes here, where it takes one
    const char *const extension = sea_system.program_extension();
    const char *name = args->output;
    const unsigned long long name_end =
        EMBED_CALL(text_at_size_classes.back_any, TextAtSizeClassesCfg, .text = args->output,
                   .at = cellul.len(&(CatenaFinitaCfg){.src = args->output, .cap = POOL_BYTES}), .set = "/\\");
    name = (name_end != 0ULL) ? (args->output + name_end) : name;
    if ((extension != EMBED_NULL) && (name[0] != '\0') &&
        (cellul.chr(&(CatenaFinitaCfg){.src = name + 1, .cap = POOL_BYTES, .byte = '.'}) == EMBED_NULL))
    {
        EMBED_CALL(cli_with_extension, SeaBuildCtx, .path = args->output, .extension = extension, .out = args->made);
    }
    char folder[PATH_MAX_LEN];
    if (EMBED_CALL(path_out_type_internal.path_parent, PathOutTypeCtx, .path = args->made, .out = folder) &&
        !EMBED_CALL(query_folder_context_internal.folder_init, QueryFolderContextCtx, .folder = folder))
    {
        return EMBED_CALL(cli_fail, SeaBuildCtx, .path = folder, .how = "sea-build.cannot-make",
                          .err_msg = args->err_msg);
    }
    unsigned long long major = 0ULL;
    unsigned long long minor = 0ULL;
    if (!EMBED_CALL(executables_version.read, ExecutablesVersionCfg, .program = args->node, .major = &major,
                    .minor = &minor, .err_msg = args->err_msg))
    {
        return 0;
    }
    const char *const format = args->module ? "module" : "commonjs";
    char config[PATH_MAX_LEN];
    char config_slashed[PATH_MAX_LEN];
    EMBED_CALL(cli_with_extension, SeaBuildCtx, .path = args->made, .extension = "sea.json", .out = config);
    memor.cpy(&(MemoriaCfg){.dst = config_slashed,
                            .src = config,
                            .bytes = cellul.len(&(CatenaFinitaCfg){.src = config, .cap = POOL_BYTES}) + 1u});
    EMBED_CALL(text_size_from.swap, TextSizeFromCfg, .text_out = config_slashed,
               .size = cellul.len(&(CatenaFinitaCfg){.src = config_slashed, .cap = POOL_BYTES}), .from = '\\',
               .to = '/');
    const int builds_itself = (major > 25ULL) || ((major == 25ULL) && (minor >= 5ULL));
    if (!builds_itself && (major < 20ULL))
    {
        command_line_message_put(&(MessageCfg){
            .id = "sea-build.node-makes-no-single",
            .out = args->err_msg,
            .number_names = (const char *const[]){"major", "minor"},
            .numbers = (const unsigned long long[]){(unsigned long long)(major), (unsigned long long)(minor)},
            .number_count = 2u});
        return 0;
    }
    if (!builds_itself &&
        !EMBED_CALL(sea_system.older_node, SeaSystemCfg, .major = major, .minor = minor, .err_msg = args->err_msg))
    {
        return 0;
    }
    char blob[PATH_MAX_LEN];
    EMBED_CALL(cli_with_extension, SeaBuildCtx, .path = args->made, .extension = "blob", .out = blob);
    VerbaLinea text = {config_text, EMBED_SIZEOF(config_text), 0ULL};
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
    const unsigned char *const data = EMBED_CALL(path_internal.file_alloc, CommandLinePathCtx, .path = blob,
                                                 .size_pointer = &data_size, .owner = g_sea_owner);
    if (data == EMBED_NULL)
    {
        return EMBED_CALL(cli_fail, SeaBuildCtx, .path = blob, .how = "sea-build.cannot-read",
                          .err_msg = args->err_msg);
    }
    char print_line[PATH_MAX_LEN * 2u];
    VerbaLinea copy = {print_line, EMBED_SIZEOF(print_line), 0ULL};
    command_line_message_put(&(MessageCfg){.id = "sea-build.copying",
                                           .out = &copy,
                                           .names = (const char *const[]){"from", "to"},
                                           .values = (const char *const[]){args->node, args->made},
                                           .count = 2u});
    mmgr_line_finish(&copy);
    EMBED_CALL(cli_print, SeaBuildCtx, .sink = args->sink, .text = print_line);
    unsigned long long size = 0ULL;
    const unsigned char *const program = EMBED_CALL(path_internal.file_alloc, CommandLinePathCtx, .path = args->node,
                                                    .size_pointer = &size, .owner = g_sea_owner);
    int done = program != EMBED_NULL;
    if (!done)
    {
        EMBED_CALL(cli_fail, SeaBuildCtx, .path = args->node, .how = "sea-build.cannot-read", .err_msg = args->err_msg);
    }
    done =
        done && EMBED_CALL(sea_system.copy, SeaSystemCfg, .program = program, .size = size, .data = data,
                           .data_size = data_size, .output = args->made, .sink = args->sink, .err_msg = args->err_msg);
    g_platform_guard->buf_release((void *)(embed_word)program, g_sea_owner);
    g_platform_guard->buf_release((void *)(embed_word)data, g_sea_owner);
    if (done)
    {
        EMBED_CALL(cli_print, SeaBuildCtx, .sink = args->sink, .text = command_line_message("sea-build.turned-fuse-1"));
    }
    return done;
}

int sea_build(const SeaNodeCfg *args)
{
    CliSeaBuildCell *const cell = g_platform_guard->temporary_buf_alloc(EMBED_SIZEOF(*cell), g_sea_work_state_owner);
    if (cell == EMBED_NULL)
    {
        return 0;
    }
    // the record starts zero, as the statics that it holds did
    memor.set(&(MemoriaCfg){.dst = cell, .val = 0, .bytes = EMBED_SIZEOF(*cell)});
    const int done = cli_sea_build_with(args, cell);
    g_platform_guard->buf_release(cell, g_sea_work_state_owner);
    return done;
}
