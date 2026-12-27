// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// cargo_binary.c: the program that runs a Rust test, built as cargo test builds it, for a debugger to start it. The
// call reads it from Cargo's own words of the artifacts it made
#include "../../../../includes/develop/executables/executables.h"
#include "../../../../includes/develop/toolchains/toolchains.h"
#include "../../../../includes/text/json_tree/json_tree.h"
#include "../../../../includes/text/messages/messages.h"
#include "../../../../includes/text/text.h"
#include "cargo_report.h"
#include "cargo_tests.h"

// the max bytes of one line of Cargo's words read
#define CLI_CARGO_LINE_TEXT (1ULL << 20u)

typedef struct
{
    const CliCargoTarget *target;
    const Json *json;
    unsigned int types;
    const char *name;
    const CliCargoFound *one;
    const char *line;
    unsigned long long size;
    char *program;
    const char *out;
    const char *root;
    const char *package;
    VerbaLinea *err_msg;
} CargoBinaryCtx;
// whether Cargo's word of an artifact, its target's types and name, is of the target
EMBED_INLINE int binary_is(const CargoBinaryCtx *args)
{
    const Json *json = args->json;
    int is_lib = 0;
    int is_bin = 0;
    int is_test = 0;
    for (unsigned int index = 0u; EMBED_CALL(json_tree_array_index.json_item, JsonTreeArrayIndexCfg, .json_read = json,
                                             .array = args->types, .index = index) != JSON_NONE;
         index += 1u)
    {
        const char *const type = EMBED_CALL(json_tree_node_length.json_string, JsonTreeNodeLengthCfg, .json_read = json,
                                            .node = EMBED_CALL(json_tree_array_index.json_item, JsonTreeArrayIndexCfg,
                                                               .json_read = json, .array = args->types, .index = index),
                                            .length_pointer = EMBED_NULL);
        if (type == EMBED_NULL)
        {
            continue;
        }
        const embed_word length = cellul.len(&(CatenaFinitaCfg){.src = type, .cap = POOL_BYTES});
        is_lib = is_lib ||
                 ((length >= 3u) &&
                  (cellul.eq(&(CatenaFinitaCfg){.src = type + length - 3u, .other = "lib", .cap = POOL_BYTES}))) ||
                 (cellul.eq(&(CatenaFinitaCfg){.src = type, .other = "proc-macro", .cap = POOL_BYTES}));
        is_bin = is_bin || (cellul.eq(&(CatenaFinitaCfg){.src = type, .other = "bin", .cap = POOL_BYTES}));
        is_test = is_test || (cellul.eq(&(CatenaFinitaCfg){.src = type, .other = "test", .cap = POOL_BYTES}));
    }
    if (args->target->type == CLI_CARGO_LIB)
    {
        return is_lib;
    }
    if (args->target->type == CLI_CARGO_BIN)
    {
        return is_bin &&
               (cellul.eq(&(CatenaFinitaCfg){.src = args->target->name, .other = args->name, .cap = POOL_BYTES}));
    }
    return is_test &&
           (cellul.eq(&(CatenaFinitaCfg){.src = args->target->name, .other = args->name, .cap = POOL_BYTES}));
}

// the program that one line of Cargo's words, `size` bytes of `line`, names for the test, into `program`, sized for
// PATH_MAX_LEN. The call reads the line into a tree with its size, and gives the tree back. 1, 0 where it names
// none, or -1 where the program's path passes the room
EMBED_INLINE int binary_line(const CargoBinaryCtx *args)
{
    unsigned long long size = args->size;
    Json json;
    EMBED_CALL(json_tree_node_node.json_begin, JsonTreeNodeNodeCfg, .json = &json, .node_json_node_pointer = EMBED_NULL,
               .nodes_max = 0u, .text_out = EMBED_NULL, .text_max = 0ULL);
    char why[ERR_MSG_MAX_LEN];
    VerbaLinea unread = {why, EMBED_SIZEOF(why), 0ULL};
    const unsigned int message = (size <= CLI_CARGO_LINE_TEXT)
                                     ? EMBED_CALL(json_tree_text_size_err_msg.json_alloc, JsonTreeTextSizeErrMsgCfg,
                                                  .json = &json, .text = args->line, .size = size, .nodes_more = 0u,
                                                  .text_more = 0ULL, .err_msg = &unread, .owner = g_tests_owner)
                                     : JSON_NONE;
    const char *const reason = EMBED_CALL(json_tree_node_length.json_string, JsonTreeNodeLengthCfg, .json_read = &json,
                                          .node = EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg,
                                                             .json_read = &json, .object = message, .name = "reason"),
                                          .length_pointer = EMBED_NULL);
    const unsigned int test = EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg, .json_read = &json,
                                         .object = EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg,
                                                              .json_read = &json, .object = message, .name = "profile"),
                                         .name = "test");
    const unsigned int target = EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg, .json_read = &json,
                                           .object = message, .name = "target");
    const char *const name = EMBED_CALL(json_tree_node_length.json_string, JsonTreeNodeLengthCfg, .json_read = &json,
                                        .node = EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg,
                                                           .json_read = &json, .object = target, .name = "name"),
                                        .length_pointer = EMBED_NULL);
    const char *const executable =
        EMBED_CALL(json_tree_node_length.json_string, JsonTreeNodeLengthCfg, .json_read = &json,
                   .node = EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg, .json_read = &json,
                                      .object = message, .name = "executable"),
                   .length_pointer = EMBED_NULL);
    const int named = (reason != EMBED_NULL) &&
                      (cellul.eq(&(CatenaFinitaCfg){.src = reason, .other = "compiler-artifact", .cap = POOL_BYTES})) &&
                      EMBED_CALL(json_tree_node_type.json_is, JsonTreeNodeTypeCfg, .json_read = &json, .node = test,
                                 .type = CFG_JSON_TRUE) &&
                      (executable != EMBED_NULL) &&
                      EMBED_CALL(binary_is, CargoBinaryCtx, .target = &args->one->target, .json = &json,
                                 .types = EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg,
                                                     .json_read = &json, .object = target, .name = "type"),
                                 .name = (name != EMBED_NULL) ? name : "");
    // the room of the program is a path's, and Cargo writes the path of a deep tree past it
    const unsigned long long length =
        named ? cellul.len(&(CatenaFinitaCfg){.src = executable, .cap = PATH_MAX_LEN}) : 0ULL;
    const int fits = named && (length < PATH_MAX_LEN);
    if (fits)
    {
        memor.cpy(&(MemoriaCfg){.dst = args->program, .src = executable, .bytes = length + 1u});
    }
    g_platform_guard->buf_release(json.node, mmgr_owner_of_buf(platform_pool_series(), json.node));
    EMBED_CALL(json_tree_node_node.json_begin, JsonTreeNodeNodeCfg, .json = (&json),
               .node_json_node_pointer = EMBED_NULL, .nodes_max = 0u, .text_out = EMBED_NULL, .text_max = 0ULL);
    return fits ? 1 : (named ? -1 : 0);
}

// the program Cargo's words name for the test, read line by line from what it wrote. 1, 0 where none does, or -1
// where the program's path passes the room
EMBED_INLINE int binary_read(const CargoBinaryCtx *args)
{
    unsigned long long size = args->size;
    unsigned long long at = 0ULL;
    while (at < size)
    {
        const TextLine bounds =
            EMBED_CALL(platform_text_at.line_at, TextAtCfg, .text = args->out, .at = at, .size = size);
        const unsigned long long end = bounds.stop;
        const unsigned long long start = at;
        at = bounds.next;
        const int read = EMBED_CALL(binary_line, CargoBinaryCtx, .one = args->one, .line = args->out + start,
                                    .size = end - start, .program = args->program);
        if (read != 0)
        {
            return read;
        }
    }
    return 0;
}

// What one call of binary_build works in, a cell of the temporary tier that the call takes and gives back
typedef struct
{
    char path[PATH_TEXT];
} CliBinaryBuildCell;

// binary_build, working in `cell`
EMBED_INLINE int binary_build_with(const CargoBinaryCtx *args, CliBinaryBuildCell *cell)
{
    const char *root = args->root;
    VerbaLinea *err_msg = args->err_msg;
    char cargo[PATH_MAX_LEN];
    char manifest[PATH_MAX_LEN];
    if (!EMBED_CALL(executables_tool.program, ExecutablesToolCfg, .tool = "rust", .name = "cargo", .path = cargo,
                    .err_msg = err_msg))
    {
        return 0;
    }
    EMBED_CALL(root_internal.full, JupyterRootCtx, .root = root, .relative = args->one->manifest, .joined = manifest);
    const char *words[12] = {cargo, "test", "--no-run", "--message-format=json", "--package", args->one->package};
    unsigned int count = 6u;
    if (args->one->target.type == CLI_CARGO_LIB)
    {
        words[count] = "--lib";
    }
    else if (args->one->target.type == CLI_CARGO_BIN)
    {
        words[count] = "--bin";
    }
    else
    {
        words[count] = "--test";
    }
    count += 1u;
    if (args->one->target.type != CLI_CARGO_LIB)
    {
        words[count] = args->one->target.name;
        count += 1u;
    }
    words[count] = "--manifest-path";
    words[count + 1u] = manifest;
    words[count + 2u] = EMBED_NULL;
    EMBED_CALL(toolchains_count_path.run_path, ToolchainsCountPathCfg, .path = cell->path,
               .size = EMBED_SIZEOF(cell->path));
    const PlatformSetting settings[1] = {{"PATH", cell->path}};
    RunResult *const run_result = run_result_alloc();
    if (!EMBED_CALL(words_internal.run, WordsCtx, .words = words, .folder = args->package, .settings = settings,
                    .count = 1u, .run_result = run_result, .err_msg = err_msg))
    {
        EMBED_CALL(words_internal.run_result_free, WordsCtx, .run_result = run_result);
        return 0;
    }
    const int read = EMBED_CALL(binary_read, CargoBinaryCtx, .one = args->one, .out = run_result->out,
                                .size = run_result->out_size, .program = args->program);
    const int built = read > 0;
    if (read < 0)
    {
        command_line_message_put(&(MessageCfg){.id = "cargo-binary.program-path-too-long",
                                               .out = err_msg,
                                               .names = (const char *const[]){"id"},
                                               .values = (const char *const[]){args->one->test.id},
                                               .count = 1u});
    }
    else if (!built)
    {
        char error[4096];
        char path[PATH_MAX_LEN];
        long long line = 0LL;
        unsigned long long length = 0ULL;
        if (EMBED_CALL(cli_cargo_report_size.cargo_build_error, CliCargoReportSizeCfg, .output = run_result->err,
                       .size = run_result->err_size, .error = error, .capacity = EMBED_SIZEOF(error), .length = &length,
                       .path = path, .line = &line))
        {
            mmgr_line_put(err_msg, command_line_message("cargo-binary.test-s-build-failed"));
            mmgr_line_put_n(err_msg, error, length);
        }
        else
        {
            command_line_message_put(&(MessageCfg){.id = "cargo-binary.cargo-test-built-no",
                                                   .out = err_msg,
                                                   .names = (const char *const[]){"id"},
                                                   .values = (const char *const[]){args->one->test.id},
                                                   .count = 1u});
        }
    }
    EMBED_CALL(words_internal.run_result_free, WordsCtx, .run_result = run_result);
    return built;
}

// the program for the test found `one` built, read and written into `program`: 1, or 0 with why given
EMBED_INLINE int binary_build(const CargoBinaryCtx *args)
{
    CliBinaryBuildCell *const cell = g_platform_guard->temporary_buf_alloc(EMBED_SIZEOF(*cell), g_tests_owner);
    if (cell == EMBED_NULL)
    {
        return 0;
    }
    // the record starts zero, as the statics that it holds did
    memor.set(&(MemoriaCfg){.dst = cell, .val = 0, .bytes = EMBED_SIZEOF(*cell)});
    const int done = binary_build_with(args, cell);
    g_platform_guard->buf_release(cell, g_tests_owner);
    return done;
}

// What one call of cli_cargo_binary works in, a cell of the temporary tier that the call takes and gives back
typedef struct
{
    CliCargoTests binary_tests;
} CliCargoBinaryCell;

// cli_cargo_binary, working in `cell`
static int cli_cargo_binary_with(const CliCargoTestsIdCfg *args, CliCargoBinaryCell *cell)
{
    EMBED_CALL(cli_cargo_tests_table.cargo_find, CliCargoTestsCfg, .root = args->root, .tests = &cell->binary_tests);
    const CliCargoFound *one = EMBED_NULL;
    for (unsigned int at = 0u;
         (one == EMBED_NULL) && (cell->binary_tests.found != EMBED_NULL) && (at < cell->binary_tests.count); at += 1u)
    {
        one = (cellul.eq(&(CatenaFinitaCfg){
                  .src = cell->binary_tests.found[at].test.id, .other = args->id, .cap = POOL_BYTES}))
                  ? &cell->binary_tests.found[at]
                  : EMBED_NULL;
    }
    int built = 0;
    // the name that the harness gives a test joins its modules, and the caller's room for it is a path's
    const unsigned long long full_length =
        (one != EMBED_NULL) ? cellul.len(&(CatenaFinitaCfg){.src = one->full, .cap = PATH_MAX_LEN}) : 0ULL;
    if (one == EMBED_NULL)
    {
        command_line_message_put(&(MessageCfg){.id = "cargo-binary.not-rust-test-project",
                                               .out = args->err_msg,
                                               .names = (const char *const[]){"id"},
                                               .values = (const char *const[]){args->id},
                                               .count = 1u});
    }
    else if (full_length == PATH_MAX_LEN)
    {
        command_line_message_put(&(MessageCfg){.id = "cargo-binary.test-name-too-long",
                                               .out = args->err_msg,
                                               .names = (const char *const[]){"id"},
                                               .values = (const char *const[]){args->id},
                                               .count = 1u});
    }
    else
    {
        char folder[PATH_MAX_LEN];
        VerbaLinea folder_line = {folder, EMBED_SIZEOF(folder), 0ULL};
        mmgr_line_put_n(&folder_line, one->manifest,
                        cellul.len(&(CatenaFinitaCfg){.src = one->manifest, .cap = POOL_BYTES}) - 10u);
        mmgr_line_finish(&folder_line);
        EMBED_CALL(root_internal.full, JupyterRootCtx, .root = args->root, .relative = folder, .joined = args->package);
        built = EMBED_CALL(binary_build, CargoBinaryCtx, .root = args->root, .one = one, .package = args->package,
                           .program = args->program, .err_msg = args->err_msg);
        if (built)
        {
            memor.cpy(&(MemoriaCfg){.dst = args->full, .src = one->full, .bytes = full_length + 1u});
        }
    }
    CliCargoPiece *piece = cell->binary_tests.pieces;
    while (piece != EMBED_NULL)
    {
        CliCargoPiece *const next = piece->next;
        g_platform_guard->buf_release(piece, g_cargo_owner);
        piece = next;
    }
    g_platform_guard->buf_release(cell->binary_tests.found, g_cargo_owner);
    cell->binary_tests = (CliCargoTests){EMBED_NULL, 0u, 0u, EMBED_NULL, 0ULL, 0};
    return built;
}

int cli_cargo_binary(const CliCargoTestsIdCfg *args)
{
    CliCargoBinaryCell *const cell = g_platform_guard->temporary_buf_alloc(EMBED_SIZEOF(*cell), g_tests_owner);
    if (cell == EMBED_NULL)
    {
        return 0;
    }
    // the record starts zero, as the statics that it holds did
    memor.set(&(MemoriaCfg){.dst = cell, .val = 0, .bytes = EMBED_SIZEOF(*cell)});
    const int done = cli_cargo_binary_with(args, cell);
    g_platform_guard->buf_release(cell, g_tests_owner);
    return done;
}
