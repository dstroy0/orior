// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// executables.c: a toolchain's program, found where the toolchains window finds the tool. Also a program's version, and
// a tool's output read. Last, the file that a job's build made, read back from its id and the lines that its build
// printed
#include "../../../../includes/pool/pool.h"
#include "../../../../includes/messages/messages.h"
#include "../text/json_tree.h"
#include "../../../../includes/text/text.h"
#include "../toolchains/toolchains.h"
#include "ascii_persona_bitorum/ascii_persona_bitorum.h"
#include "embed_types.h"
#include "executables_internal.h"
#include "../command_line/cli_internal_calls.h"

int cli_executables_program(const CliExecutablesToolCfg *args)
{
    char *path = args->path;
    VerbaLinea *err_msg = args->err_msg;
    // the manifest's tree and the PATH's folders each a cell of the search's, and the program found
    CliFound found_tool;
    CliJson json;
    char why[CLI_NAME_MAX_LEN];
    VerbaLinea unknown = {why, sizeof(why), 0ULL};
    const unsigned int one =
        EMBED_CALL(cli_toolchains_json_manifest.tool, CliToolchainsJsonManifestCfg, .json_out = &json,
                   .manifest = EMBED_CALL(cli_toolchains_json_nodes_more.manifest, CliToolchainsJsonNodesMoreCfg,
                                          .json_out = &json, .nodes_more = 0u, .text_more = 0ULL),
                   .id = args->tool, .err_msg = &unknown);
    if (one == CLI_JSON_NONE)
    {
        g_platform_guard->buf_release(json.node, mmgr_owner_of_buf(platform_pool_series(), json.node));
        EMBED_CALL(cli_json_tree_node_node.json_begin, CliJsonTreeNodeNodeCfg, .json = (&json),
                   .node_json_node_pointer = NULL, .nodes_max = 0u, .text_out = NULL, .text_max = 0ULL);
        cli_message_put(&(CliMessageCfg){.id = "executables.no-toolchain",
                                         .out = err_msg,
                                         .names = (const char *const[]){"tool"},
                                         .values = (const char *const[]){args->tool},
                                         .count = 1u});
        return 0;
    }
    unsigned int count = 0u;
    char (*const folders)[CLI_PATH_MAX_LEN] = cli_toolchains_path_allocated(&count, g_cli_executables_owner);
    EMBED_CALL(cli_toolchains_json.find, CliToolchainsJsonCfg, .json = &json, .tool = one,
               .path_callback = (const char (*)[CLI_PATH_MAX_LEN])folders, .count = count, .found = &found_tool);
    g_platform_guard->buf_release(folders, g_cli_executables_owner);
    char folder[CLI_PATH_MAX_LEN];
    const char *const names[1] = {args->name};
    const int found = found_tool.has_program &&
                      EMBED_CALL(cli_path_out_type_internal.path_parent, CliPathOutTypeCtx, .path = found_tool.program,
                                 .out = folder) &&
                      EMBED_CALL(cli_toolchains_dir.program_in, CliToolchainsDirCfg, .dir = folder, .names = names,
                                 .count = 1u, .path = path);
    if (!found)
    {
        const char *const displayed =
            EMBED_CALL(cli_json_tree_node_length.json_string, CliJsonTreeNodeLengthCfg, .json_read = &json,
                       .node = EMBED_CALL(cli_json_tree_object.json_member, CliJsonTreeObjectCfg, .json_read = &json,
                                          .object = one, .name = "name"),
                       .length_pointer = NULL);
        cli_message_put(&(CliMessageCfg){.id = "executables.builds-not-found-file",
                                         .out = err_msg,
                                         .names = (const char *const[]){"tool"},
                                         .values = (const char *const[]){(displayed != NULL) ? displayed : args->tool},
                                         .count = 1u});
    }
    g_platform_guard->buf_release(json.node, mmgr_owner_of_buf(platform_pool_series(), json.node));
    EMBED_CALL(cli_json_tree_node_node.json_begin, CliJsonTreeNodeNodeCfg, .json = (&json),
               .node_json_node_pointer = NULL, .nodes_max = 0u, .text_out = NULL, .text_max = 0ULL);
    return found;
}

int cli_executables_version_read(const CliExecutablesVersionCfg *args)
{
    VerbaLinea *err_msg = args->err_msg;
    const char *const words[3] = {args->program, "--version", NULL};
    CliRunResult *const run_result = cli_run_result_alloc();
    char why[CLI_PATH_MAX_LEN];
    VerbaLinea unstarted = {why, sizeof(why), 0ULL};
    if (!EMBED_CALL(cli_words_internal.run, CliWordsCtx, .words = words, .folder = NULL, .settings = NULL, .count = 0u,
                    .run_result = run_result, .err_msg = &unstarted))
    {
        EMBED_CALL(cli_words_internal.run_result_free, CliWordsCtx, .run_result = run_result);
        mmgr_line_put(err_msg, args->program);
        mmgr_line_put(err_msg, ": ");
        mmgr_line_put_n(err_msg, why, unstarted.at);
        return 0;
    }
    const char *text = run_result->out;
    const char *end = run_result->out + run_result->out_size;
    text += EMBED_CALL(cli_text_at_size_classes.end_any, CliTextAtSizeClassesCfg, .text = text, .at = 0ULL,
                       .size = (unsigned long long)(end - text), .set = CLI_TEXT_WHITE);
    end = text + EMBED_CALL(cli_text_at_size_classes.back_end, CliTextAtSizeClassesCfg, .text = text,
                            .at = (unsigned long long)(end - text), .set = CLI_TEXT_WHITE);
    const char *const trimmed = text;
    text += EMBED_CALL(cli_text_at_size_classes.end_any, CliTextAtSizeClassesCfg, .text = text, .at = 0ULL,
                       .size = (unsigned long long)(end - text), .set = "v");
    // the parts between the dots that are numbers
    unsigned long long numbers[3] = {0ULL, 0ULL, 0ULL};
    unsigned int read = 0u;
    while ((text < end) && (read < 3u))
    {
        const char *stop = text;
        stop += EMBED_CALL(cli_text_at_size_classes.to_any, CliTextAtSizeClassesCfg, .text = stop, .at = 0ULL,
                           .size = (unsigned long long)(end - stop), .set = ".");
        int number = stop > text;
        unsigned long long value = 0ULL;
        const char *digit = text;
        while (number && (digit < stop))
        {
            // Explicit cast reads the byte as its code point
            number = ascii.in(&(AsciiCfg){.type = MMGR_ASCII_NUM, .byte = (embed_u8)digit[0]});
            value = (value * 10ULL) + (unsigned long long)(digit[0] - '0');
            digit += 1;
        }
        if (number)
        {
            numbers[read] = value;
            read += 1u;
        }
        text = (stop < end) ? (stop + 1) : stop;
    }
    if (read < 3u)
    {
        cli_message_put(&(CliMessageCfg){.id = "executables.reports-no-version",
                                         .out = err_msg,
                                         .names = (const char *const[]){"program"},
                                         .values = (const char *const[]){args->program},
                                         .count = 1u});
        mmgr_line_put_n(err_msg, trimmed, (unsigned long long)(end - trimmed));
        EMBED_CALL(cli_words_internal.run_result_free, CliWordsCtx, .run_result = run_result);
        return 0;
    }
    EMBED_CALL(cli_words_internal.run_result_free, CliWordsCtx, .run_result = run_result);
    *args->major = numbers[0];
    *args->minor = numbers[1];
    if (args->patch != NULL)
    {
        *args->patch = numbers[2];
    }
    return 1;
}

int cli_executables_output(const CliExecutablesNameCtx *args)
{
    const char *tool = args->tool;
    const char *name = args->name;
    VerbaLinea *err_msg = args->err_msg;
    char program[CLI_PATH_MAX_LEN];
    if (!EMBED_CALL(cli_executables_tool.program, CliExecutablesToolCfg, .tool = tool, .name = name, .path = program,
                    .err_msg = err_msg))
    {
        return 0;
    }
    const char *words[16] = {program};
    for (unsigned int at = 0u; (at < args->count) && (at < 14u); at += 1u)
    {
        words[at + 1u] = args->request[at];
    }
    words[((args->count < 14u) ? args->count : 14u) + 1u] = NULL;
    char why[CLI_PATH_MAX_LEN];
    VerbaLinea unstarted = {why, sizeof(why), 0ULL};
    const int started =
        EMBED_CALL(cli_words_internal.run, CliWordsCtx, .words = words, .folder = args->folder, .settings = NULL,
                   .count = 0u, .run_result = args->run_result, .err_msg = &unstarted);
    if (!started || (args->run_result->code != 0LL))
    {
        mmgr_line_put(err_msg, name);
        mmgr_line_ch(err_msg, ' ');
        mmgr_line_put(err_msg, (args->count != 0u) ? args->request[0] : "");
        mmgr_line_put(err_msg, ": ");
        const char *from = started ? args->run_result->err : why;
        const char *to = started ? (args->run_result->err + args->run_result->err_size) : (why + unstarted.at);
        // the message's white space at either end left off
        from += cellul.span(&(CatenaFinitaCfg){.src = from, .cap = (size_t)(to - from), .other = CLI_TEXT_WHITE});
        to -= cellul.span_last(&(CatenaFinitaCfg){.src = from, .cap = (size_t)(to - from), .other = CLI_TEXT_WHITE});
        mmgr_line_put_n(err_msg, from, (unsigned long long)(to - from));
        return 0;
    }
    return 1;
}

typedef struct
{
    const char *manifest;
    char *out;
    VerbaLinea *err_msg;
    const char *const *parts;
    unsigned int count;
} ExecutablesCtx;
// the folder that Cargo builds the package of `manifest` into, as `cargo metadata` reports it when it runs in the
// package's folder. Cargo reads the package's own settings there as its build does. The call puts it into `out`, sized
// for CLI_PATH_MAX_LEN. 1, or 0 with why
EMBED_INLINE int cli_cargo_target(const ExecutablesCtx *args)
{
    char *out = args->out;
    VerbaLinea *err_msg = args->err_msg;
    char cargo[CLI_PATH_MAX_LEN];
    if (!EMBED_CALL(cli_executables_tool.program, CliExecutablesToolCfg, .tool = "rust", .name = "cargo", .path = cargo,
                    .err_msg = err_msg))
    {
        return 0;
    }
    const char *const words[9] = {
        cargo, "metadata", "--no-deps", "--format-version", "1", "--offline", "--manifest-path", args->manifest, NULL};
    char folder[CLI_PATH_MAX_LEN];
    const int has_folder =
        EMBED_CALL(cli_path_out_type_internal.path_parent, CliPathOutTypeCtx, .path = args->manifest, .out = folder);
    CliRunResult *const run_result = cli_run_result_alloc();
    char why[CLI_PATH_MAX_LEN];
    VerbaLinea unstarted = {why, sizeof(why), 0ULL};
    // The manifest's path is the tree, a slash and Cargo.toml (cli_executables_init), and it always has its folder. The
    // coverage report drops the arm of a manifest with none
    const int started = EMBED_CALL(cli_words_internal.run, CliWordsCtx, // GCOVR_EXCL_BR_WITHOUT_HIT: 1/2
                                   .words = words, .folder = has_folder ? folder : NULL, .settings = NULL, .count = 0u,
                                   .run_result = run_result, .err_msg = &unstarted);
    if (!started || (run_result->code != 0LL))
    {
        const char *from = started ? run_result->err : why;
        const char *to = started ? (run_result->err + run_result->err_size) : (why + unstarted.at);
        // the message's white space at either end left off
        from += cellul.span(&(CatenaFinitaCfg){.src = from, .cap = (size_t)(to - from), .other = CLI_TEXT_WHITE});
        to -= cellul.span_last(&(CatenaFinitaCfg){.src = from, .cap = (size_t)(to - from), .other = CLI_TEXT_WHITE});
        mmgr_line_put(err_msg, cli_message("executables.cargo-metadata"));
        mmgr_line_put_n(err_msg, from, (unsigned long long)(to - from));
        EMBED_CALL(cli_words_internal.run_result_free, CliWordsCtx, .run_result = run_result);
        return 0;
    }
    // Cargo's answer read into a tree sized to it
    CliJson json;
    char reason[CLI_NAME_MAX_LEN];
    VerbaLinea unread = {reason, sizeof(reason), 0ULL};
    const unsigned int root =
        EMBED_CALL(cli_json_tree_text_size_err_msg.json_alloc, CliJsonTreeTextSizeErrMsgCfg, .json = &json,
                   .text = run_result->out, .size = run_result->out_size, .nodes_more = 0u, .text_more = 0ULL,
                   .err_msg = &unread, .owner = g_cli_executables_owner);
    EMBED_CALL(cli_words_internal.run_result_free, CliWordsCtx, .run_result = run_result);
    if (root == CLI_JSON_NONE)
    {
        g_platform_guard->buf_release(json.node, mmgr_owner_of_buf(platform_pool_series(), json.node));
        EMBED_CALL(cli_json_tree_node_node.json_begin, CliJsonTreeNodeNodeCfg, .json = (&json),
                   .node_json_node_pointer = NULL, .nodes_max = 0u, .text_out = NULL, .text_max = 0ULL);
        mmgr_line_put(err_msg, cli_message("executables.cargo-metadata"));
        mmgr_line_put_n(err_msg, reason, unread.at);
        return 0;
    }
    const char *const target =
        EMBED_CALL(cli_json_tree_node_length.json_string, CliJsonTreeNodeLengthCfg, .json_read = &json,
                   .node = EMBED_CALL(cli_json_tree_object.json_member, CliJsonTreeObjectCfg, .json_read = &json,
                                      .object = root, .name = "target_directory"),
                   .length_pointer = NULL);
    if (target == NULL)
    {
        g_platform_guard->buf_release(json.node, mmgr_owner_of_buf(platform_pool_series(), json.node));
        EMBED_CALL(cli_json_tree_node_node.json_begin, CliJsonTreeNodeNodeCfg, .json = (&json),
                   .node_json_node_pointer = NULL, .nodes_max = 0u, .text_out = NULL, .text_max = 0ULL);
        mmgr_line_put(err_msg, cli_message("executables.cargo-metadata-no-target"));
        return 0;
    }
    // Cargo names the folder, and out holds the room of a path
    const unsigned long long length = cellul.len(&(CatenaFinitaCfg){.src = target, .cap = CLI_PATH_MAX_LEN});
    const int fits = length < CLI_PATH_MAX_LEN;
    if (fits)
    {
        memor.cpy(&(MemoriaCfg){.dst = out, .src = target, .bytes = length + 1u});
    }
    else
    {
        mmgr_line_put(err_msg, cli_message("executables.cargo-target-too-long"));
    }
    g_platform_guard->buf_release(json.node, mmgr_owner_of_buf(platform_pool_series(), json.node));
    EMBED_CALL(cli_json_tree_node_node.json_begin, CliJsonTreeNodeNodeCfg, .json = (&json),
               .node_json_node_pointer = NULL, .nodes_max = 0u, .text_out = NULL, .text_max = 0ULL);
    return fits;
}

// the program that .NET's build made, from the last line it printed for the project, into `out`, sized for
// CLI_PATH_MAX_LEN. A folder that it published to contains the program, and an assembly has the program beside it. 1,
// or 0 with why
int cli_dotnet_artifact(const CliExecutablesNameOutErrMsgCtx *args)
{
    const CliRunLines *lines = args->lines;
    char mark[CLI_NAME_MAX_LEN + 4u];
    VerbaLinea marked = {mark, sizeof(mark), 0ULL};
    mmgr_line_put(&marked, args->name);
    mmgr_line_put(&marked, " -> ");
    mmgr_line_finish(&marked);
    const unsigned long long mark_length = cellul.len(&(CatenaFinitaCfg){.src = mark, .cap = CLI_POOL_BYTES});
    const unsigned int count =
        EMBED_CALL(cli_runner_lines_index.lines_count, CliRunnerLinesIndexCfg, .lines_read = lines);
    const unsigned long long longest =
        EMBED_CALL(cli_runner_lines_index.lines_longest, CliRunnerLinesIndexCfg, .lines_read = lines);
    // each line read out of the run's rings into one temporary cell sized for the longest, the newest first
    char *const read =
        (count != 0u) ? g_platform_guard->temporary_buf_alloc(longest + 1ULL, g_cli_executables_owner) : NULL;
    for (unsigned int index = (read != NULL) ? count : 0u; index > 0u; index -= 1u)
    {
        unsigned long long length =
            EMBED_CALL(cli_runner_lines_index.lines_read, CliRunnerLinesIndexCfg, .lines_read = lines,
                       .index = index - 1u, .out = read, .capacity = longest + 1ULL);
        const char *from = read;
        EMBED_CALL(cli_executables_text_length_internal.scan_trim, CliExecutablesTextLengthCtx, .text_pointer = &from,
                   .length_pointer = &length);
        if ((length < mark_length) || (memor.cmp(&(MemoriaCfg){.src = from, .other = mark, .bytes = mark_length}) != 0))
        {
            continue;
        }
        const char *path = from + mark_length;
        unsigned long long size = length - mark_length;
        EMBED_CALL(cli_executables_text_length_internal.scan_trim, CliExecutablesTextLengthCtx, .text_pointer = &path,
                   .length_pointer = &size);
        char file[CLI_NAME_MAX_LEN];
        EMBED_CALL(cli_executables_name_out_folder_internal.program_file, CliExecutablesNameOutFolderCtx,
                   .name = args->name, .out = file);
        VerbaLinea line = {args->out, CLI_PATH_MAX_LEN, 0ULL};
        mmgr_line_put_n(&line, path, size);
        mmgr_line_finish(&line);
        // The line ends in a byte past the mark that is no blank, and the path holds it. The test of its size never
        // fails, and the coverage report drops it
        const int folder = ((size > 0ULL) && // GCOVR_EXCL_BR_WITHOUT_HIT: 1/2
                            ((path[size - 1ULL] == '/') || (path[size - 1ULL] == '\\'))) ||
                           EMBED_CALL(query_path_seconds_internal.is_folder, QueryPathSecondsCtx, .path = args->out);
        const int assembly = (size > 4ULL) && (path[size - 4ULL] == '.') && ((path[size - 3ULL] | 0x20) == 'd') &&
                             ((path[size - 2ULL] | 0x20) == 'l') && ((path[size - 1ULL] | 0x20) == 'l');
        if (folder || assembly)
        {
            char artifact[CLI_PATH_MAX_LEN];
            if (folder)
            {
                memor.cpy(&(MemoriaCfg){
                    .dst = artifact,
                    .src = args->out,
                    .bytes = cellul.len(&(CatenaFinitaCfg){.src = args->out, .cap = CLI_POOL_BYTES}) + 1u});
            }
            else if (!EMBED_CALL(cli_path_out_type_internal.path_parent, CliPathOutTypeCtx, .path = args->out,
                                 .out = artifact))
            {
                artifact[0] = '\0';
            }
            VerbaLinea joined = {args->out, CLI_PATH_MAX_LEN, 0ULL};
            mmgr_line_put(&joined, artifact);
            const unsigned long long artifact_length =
                cellul.len(&(CatenaFinitaCfg){.src = artifact, .cap = CLI_POOL_BYTES});
            const int slashed = (artifact_length > 0ULL) && ((artifact[artifact_length - 1ULL] == '/') ||
                                                             (artifact[artifact_length - 1ULL] == '\\'));
            mmgr_line_put(&joined, ((artifact_length > 0ULL) && !slashed) ? "/" : "");
            mmgr_line_put(&joined, file);
            mmgr_line_finish(&joined);
        }
        g_platform_guard->buf_release(read, g_cli_executables_owner);
        return 1;
    }
    g_platform_guard->buf_release(read, g_cli_executables_owner);
    cli_message_put(&(CliMessageCfg){.id = "executables.dotnet-named-no-file",
                                     .out = args->err_msg,
                                     .names = (const char *const[]){"name"},
                                     .values = (const char *const[]){args->name},
                                     .count = 1u});
    return 0;
}

// `parts`, `count` of them, joined by `/` into `out`, sized for CLI_PATH_MAX_LEN
EMBED_INLINE void cli_parts(const ExecutablesCtx *args)
{
    VerbaLinea line = {args->out, CLI_PATH_MAX_LEN, 0ULL};
    for (unsigned int at = 0u; at < args->count; at += 1u)
    {
        mmgr_line_put(&line, (at != 0u) ? "/" : "");
        mmgr_line_put(&line, args->parts[at]);
    }
    mmgr_line_finish(&line);
}

int cli_executables_init(const CliExecutablesPathCfg *args)
{
    const char *const colon =
        EMBED_CALL(cli_text_byte.last, CliTextByteCfg, .text = args->id,
                   .length_value = cellul.len(&(CatenaFinitaCfg){.src = args->id, .cap = CLI_POOL_BYTES}), .byte = ':');
    // The colon is the id's last, and "executable/" holds none. A colon of an id that starts with it thus lies past
    // it, and the coverage report drops the test of a colon before it
    if ((!cellul.starts(&(CatenaFinitaCfg){// GCOVR_EXCL_BR_WITHOUT_HIT: 1/2
                                           .src = args->id,
                                           .other = "executable/",
                                           .cap = CLI_POOL_BYTES})) ||
        (colon == NULL) || (colon < (args->id + 11)))
    {
        cli_message_put(&(CliMessageCfg){.id = "executables.not-executable-job",
                                         .out = args->err_msg,
                                         .names = (const char *const[]){"id"},
                                         .values = (const char *const[]){args->id},
                                         .count = 1u});
        return 0;
    }
    char script[CLI_PATH_MAX_LEN];
    VerbaLinea scripted = {script, sizeof(script), 0ULL};
    mmgr_line_put_n(&scripted, args->id + 11, (unsigned long long)(colon - (args->id + 11)));
    mmgr_line_finish(&scripted);
    const char *const name = colon + 1;
    char full[CLI_PATH_MAX_LEN];
    const char *const halves[2] = {args->root, script};
    EMBED_CALL(cli_parts, ExecutablesCtx, .parts = halves, .count = 2u, .out = full);
    char folder[CLI_PATH_MAX_LEN];
    if (!EMBED_CALL(cli_path_out_type_internal.path_parent, CliPathOutTypeCtx, .path = full, .out = folder))
    {
        memor.cpy(
            &(MemoriaCfg){.dst = folder,
                          .src = args->root,
                          .bytes = cellul.len(&(CatenaFinitaCfg){.src = args->root, .cap = CLI_POOL_BYTES}) + 1u});
    }
    const char *base = full;
    const unsigned long long base_end =
        EMBED_CALL(cli_text_at_size_classes.back_any, CliTextAtSizeClassesCfg, .text = full,
                   .at = cellul.len(&(CatenaFinitaCfg){.src = full, .cap = CLI_POOL_BYTES}), .set = "/\\");
    // The tree and the script join with a slash (cli_parts), and the path always holds one. The coverage report drops
    // the arm of a path with none
    base = (base_end != 0ULL) ? (full + base_end) : base; // GCOVR_EXCL_BR_WITHOUT_HIT: 1/2
    const unsigned int type =
        EMBED_CALL(cli_executables_name_out_folder_internal.type_get, CliExecutablesNameOutFolderCtx, .name = base);
    if (type == CLI_TYPE_NONE)
    {
        cli_message_put(&(CliMessageCfg){.id = "executables.not-build-script",
                                         .out = args->err_msg,
                                         .names = (const char *const[]){"script"},
                                         .values = (const char *const[]){script},
                                         .count = 1u});
        return 0;
    }
    char file[CLI_NAME_MAX_LEN];
    EMBED_CALL(cli_executables_name_out_folder_internal.program_file, CliExecutablesNameOutFolderCtx, .name = name,
               .out = file);
    int found = 1;
    if (type == CLI_TYPE_CARGO)
    {
        const char *const profile = EMBED_CALL(cli_executables_key_internal.first, CliExecutablesKeyCtx,
                                               .values = args->values, .key = "profile", .fallback = "dev");
        const char *const profile_folder =
            (cellul.eq(&(CatenaFinitaCfg){.src = profile, .other = "dev", .cap = CLI_POOL_BYTES})) ? "debug" : profile;
        const char *const target = EMBED_CALL(cli_executables_key_internal.first, CliExecutablesKeyCtx,
                                              .values = args->values, .key = "target", .fallback = "this machine");
        char built[CLI_PATH_MAX_LEN] = "";
        found = EMBED_CALL(cli_cargo_target, ExecutablesCtx, .manifest = full, .out = built, .err_msg = args->err_msg);
        if (cellul.eq(&(CatenaFinitaCfg){.src = target, .other = "this machine", .cap = CLI_POOL_BYTES}))
        {
            const char *const parts[3] = {built, profile_folder, file};
            EMBED_CALL(cli_parts, ExecutablesCtx, .parts = parts, .count = 3u, .out = args->path);
        }
        else
        {
            char named[CLI_NAME_MAX_LEN];
            VerbaLinea line = {named, sizeof(named), 0ULL};
            mmgr_line_put(&line, name);
            mmgr_line_put(
                &line,
                (cellul.find(&(CatenaFinitaCfg){
                     .src = target, .cap = CLI_POOL_BYTES, .other = "windows", .other_cap = CLI_POOL_BYTES}) != NULL)
                    ? ".exe"
                    : "");
            mmgr_line_finish(&line);
            const char *const parts[4] = {built, target, profile_folder, named};
            EMBED_CALL(cli_parts, ExecutablesCtx, .parts = parts, .count = 4u, .out = args->path);
        }
    }
    else if ((type == CLI_TYPE_CMAKE) || (type == CLI_TYPE_MESON))
    {
        const int cmake = type == CLI_TYPE_CMAKE;
        const char *const config = cmake ? EMBED_CALL(cli_executables_key_internal.first, CliExecutablesKeyCtx,
                                                      .values = args->values, .key = "config", .fallback = "Debug")
                                         : EMBED_CALL(cli_executables_key_internal.first, CliExecutablesKeyCtx,
                                                      .values = args->values, .key = "buildtype", .fallback = "debug");
        char relative[CLI_PATH_MAX_LEN];
        EMBED_CALL(cli_executables_out_internal.build_folder, CliExecutablesOutCtx, .root = args->root, .script = full,
                   .tool = cmake ? "cmake" : "meson", .out = relative);
        char build[CLI_PATH_MAX_LEN];
        VerbaLinea line = {build, sizeof(build), 0ULL};
        mmgr_line_put(&line, args->root);
        mmgr_line_ch(&line, '/');
        mmgr_line_put(&line, relative);
        mmgr_line_put(&line, config);
        mmgr_line_finish(&line);
        found = cmake ? EMBED_CALL(cli_executables_name_out_internal.cmake_artifact, CliExecutablesNameOutCtx,
                                   .build = build, .name = name, .config = config, .out = args->path,
                                   .err_msg = args->err_msg)
                      : EMBED_CALL(cli_executables_name_out_internal.meson_artifact, CliExecutablesNameOutCtx,
                                   .build = build, .name = name, .out = args->path, .err_msg = args->err_msg);
    }
    else if (type == CLI_TYPE_GO)
    {
        const char *host_system = NULL;
        const char *host_processor = NULL;
        EMBED_CALL(cli_executables_system_internal.go_host, CliExecutablesSystemCtx, .system = &host_system,
                   .processor = &host_processor);
        const char *const system = EMBED_CALL(cli_executables_key_internal.first, CliExecutablesKeyCtx,
                                              .values = args->values, .key = "GOOS", .fallback = host_system);
        char pair[CLI_NAME_MAX_LEN];
        VerbaLinea line = {pair, sizeof(pair), 0ULL};
        mmgr_line_put(&line, system);
        mmgr_line_ch(&line, '-');
        mmgr_line_put(&line, EMBED_CALL(cli_executables_key_internal.first, CliExecutablesKeyCtx,
                                        .values = args->values, .key = "GOARCH", .fallback = host_processor));
        mmgr_line_finish(&line);
        char named[CLI_NAME_MAX_LEN];
        VerbaLinea program = {named, sizeof(named), 0ULL};
        mmgr_line_put(&program, name);
        mmgr_line_put(&program,
                      (cellul.eq(&(CatenaFinitaCfg){.src = system, .other = "windows", .cap = CLI_POOL_BYTES})) ? ".exe"
                                                                                                                : "");
        mmgr_line_finish(&program);
        const char *const parts[5] = {args->root, "build", "exe", pair, named};
        EMBED_CALL(cli_parts, ExecutablesCtx, .parts = parts, .count = 5u, .out = args->path);
    }
    else if (type == CLI_TYPE_NPM)
    {
        const char *const parts[4] = {args->root, "build", "exe", file};
        EMBED_CALL(cli_parts, ExecutablesCtx, .parts = parts, .count = 4u, .out = args->path);
    }
    else if (type == CLI_TYPE_DOTNET)
    {
        found = EMBED_CALL(cli_executables_name_out_err_msg_internal.dotnet_artifact, CliExecutablesNameOutErrMsgCtx,
                           .name = name, .lines = args->lines, .out = args->path, .err_msg = args->err_msg);
    }
    else if (type == CLI_TYPE_ZIG)
    {
        const char *const parts[4] = {folder, "zig-out", "bin", file};
        EMBED_CALL(cli_parts, ExecutablesCtx, .parts = parts, .count = 4u, .out = args->path);
    }
    else
    {
        char exe[CLI_NAME_MAX_LEN];
        char under[CLI_PATH_MAX_LEN];
        // the spec read, a cell of its size taken for the reading
        char *const spec = EMBED_CALL(cli_executables_walk_internal.text_alloc, CliExecutablesWalkCtx, .path = full);
        if (spec == NULL)
        {
            cli_message_put(&(CliMessageCfg){.id = "executables.cannot-read",
                                             .out = args->err_msg,
                                             .names = (const char *const[]){"script"},
                                             .values = (const char *const[]){script},
                                             .count = 1u});
            return 0;
        }
        found = EMBED_CALL(cli_executables_text_exe_internal.spec_init, CliExecutablesTextExeCtx, .text = spec,
                           .exe_capacity = exe, .path_out = under);
        g_platform_guard->buf_release(spec, g_cli_executables_owner);
        if (!found)
        {
            cli_message_put(&(CliMessageCfg){.id = "executables.not-pyinstaller-spec",
                                             .out = args->err_msg,
                                             .names = (const char *const[]){"script"},
                                             .values = (const char *const[]){script},
                                             .count = 1u});
            return 0;
        }
        const char *const parts[2] = {folder, under};
        EMBED_CALL(cli_parts, ExecutablesCtx, .parts = parts, .count = 2u, .out = args->path);
    }
    if (found && !EMBED_CALL(query_path_seconds_internal.is_file, QueryPathSecondsCtx, .path = args->path))
    {
        cli_message_put(&(CliMessageCfg){.id = "executables.build-made-no",
                                         .out = args->err_msg,
                                         .names = (const char *const[]){"path"},
                                         .values = (const char *const[]){args->path},
                                         .count = 1u});
        return 0;
    }
    return found;
}
