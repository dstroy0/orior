// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// checkers.c: the checkers the manifest knows, found and run over a file or a tree, and their findings written by file
#include "../../../../includes/base/pool/pool.h"
#include "../../../../includes/develop/toolchains/toolchains.h"
#include "../../../../includes/program/command_line/command_line_base.h"
#include "../../../../includes/text/json_tree/json_tree.h"
#include "../../../../includes/text/messages/messages.h"
#include "../../../../includes/text/text.h"
#include "../machine/trust.h"
#include "checkers_internal.h"

// The work state that a check reads into: the manifest, in a cell of its own, and the toolchain found. Also the
// checker's words, the PATH that it runs with, and its findings
typedef struct
{
    Json json;
    Found found;
    char words[WORDS_TEXT];
    char path[PATH_TEXT];
    CliFindings findings;
} CliCheckWorkState;

// the work state of one call taken, a cell of the temporary tier with its tree empty. The result is the work state,
// or EMBED_NULL where no cell is free
static CliCheckWorkState *checkers_work_taken(void)
{
    CliCheckWorkState *const work = g_platform_guard->temporary_buf_alloc(EMBED_SIZEOF(*work), g_toolchains_owner);
    if (work == EMBED_NULL)
    {
        return EMBED_NULL;
    }
    EMBED_CALL(json_tree_node_node.json_begin, JsonTreeNodeNodeCfg, .json = &work->json,
               .node_json_node_pointer = EMBED_NULL, .nodes_max = 0u, .text_out = EMBED_NULL, .text_max = 0ULL);
    return work;
}

// the manifest read into the work state, the one read before given back: its array of toolchains
static unsigned int cli_manifest(CliCheckWorkState *work)
{
    g_platform_guard->buf_release(work->json.node, mmgr_owner_of_buf(platform_pool_series(), work->json.node));
    EMBED_CALL(json_tree_node_node.json_begin, JsonTreeNodeNodeCfg, .json = (&work->json),
               .node_json_node_pointer = EMBED_NULL, .nodes_max = 0u, .text_out = EMBED_NULL, .text_max = 0ULL);
    return EMBED_CALL(toolchains_json_nodes_more.manifest, ToolchainsJsonNodesMoreCfg, .json_out = &work->json,
                      .nodes_more = 0u, .text_more = 0ULL);
}

typedef struct
{
    unsigned int node;
    const char *key;
    const char *otherwise;
    unsigned int manifest;
    const char *id;
    const char *text;
    const char *lower;
    unsigned long long size;
    VerbaLinea *err_msg;
    unsigned int tool;
    const char *args_key;
    const char *file;
    const char *root;
    const char *input;
    unsigned long long length;
    VerbaLinea *out;
    CliCheckWorkState *work;
} CheckersCtx;
// a member's string, `otherwise` where it is none
EMBED_INLINE const char *cli_string_or(const CheckersCtx *args)
{
    unsigned int node = args->node;
    const char *const text =
        EMBED_CALL(json_tree_node_length.json_string, JsonTreeNodeLengthCfg, .json_read = &args->work->json,
                   .node = EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg, .json_read = &args->work->json,
                                      .object = node, .name = args->key),
                   .length_pointer = EMBED_NULL);
    return (text != EMBED_NULL) ? text : args->otherwise;
}

// the toolchain of the checker `id` in the manifest read: the tool, or JSON_NONE where it has no checker
EMBED_INLINE unsigned int cli_checker_get(const CheckersCtx *args)
{
    for (unsigned int at = 0u;
         EMBED_CALL(json_tree_array_index.json_item, JsonTreeArrayIndexCfg, .json_read = &args->work->json,
                    .array = args->manifest, .index = at) != JSON_NONE;
         at += 1u)
    {
        const unsigned int tool = EMBED_CALL(json_tree_array_index.json_item, JsonTreeArrayIndexCfg,
                                             .json_read = &args->work->json, .array = args->manifest, .index = at);
        if ((EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg, .json_read = &args->work->json, .object = tool,
                        .name = "checker") != JSON_NONE) &&
            (cellul.eq(&(CatenaFinitaCfg){.src = EMBED_CALL(cli_string_or, CheckersCtx, .work = args->work,
                                                            .node = tool, .key = "id", .otherwise = ""),
                                          .other = args->id,
                                          .cap = POOL_BYTES})))
        {
            return tool;
        }
    }
    return JSON_NONE;
}

// whether a text is `lower`, ASCII's case aside
EMBED_INLINE int cli_same_lower(const CheckersCtx *args)
{
    return cellul.eq(&(CatenaFinitaCfg){.src = args->text, .other = args->lower, .cap = POOL_BYTES, .ci = 1});
}

int cli_checkers_by_name(const CliCheckersNameCfg *args)
{
    char required[NAME_MAX_LEN];
    const char *from = args->name;
    from += EMBED_CALL(text_at_size_classes.end_any, TextAtSizeClassesCfg, .text = from, .at = 0ULL,
                       .size = cellul.len(&(CatenaFinitaCfg){.src = from, .cap = POOL_BYTES}), .set = TEXT_WHITE);
    memor.cpy(&(MemoriaCfg){
        .dst = required, .src = from, .bytes = cellul.len(&(CatenaFinitaCfg){.src = from, .cap = POOL_BYTES}) + 1u});
    unsigned long long length = cellul.len(&(CatenaFinitaCfg){.src = required, .cap = POOL_BYTES});
    length = EMBED_CALL(text_at_size_classes.back_end, TextAtSizeClassesCfg, .text = required, .at = length,
                        .set = TEXT_WHITE);
    required[length] = '\0';
    EMBED_CALL(text_size_from.lower, TextSizeFromCfg, .text_out = required,
               .size = cellul.len(&(CatenaFinitaCfg){.src = required, .cap = POOL_BYTES}));
    CliCheckWorkState *const work = checkers_work_taken();
    if (work == EMBED_NULL)
    {
        return 0;
    }
    const unsigned int manifest = cli_manifest(work);
    int found = 0;
    for (unsigned int at = 0u;
         !found && (EMBED_CALL(json_tree_array_index.json_item, JsonTreeArrayIndexCfg, .json_read = &work->json,
                               .array = manifest, .index = at) != JSON_NONE);
         at += 1u)
    {
        const unsigned int tool = EMBED_CALL(json_tree_array_index.json_item, JsonTreeArrayIndexCfg,
                                             .json_read = &work->json, .array = manifest, .index = at);
        const char *const tool_id =
            EMBED_CALL(cli_string_or, CheckersCtx, .work = work, .node = tool, .key = "id", .otherwise = "");
        // the reader's own file adds tools, and an id past the caller's room names no checker
        found = (cellul.len(&(CatenaFinitaCfg){.src = tool_id, .cap = NAME_MAX_LEN}) < NAME_MAX_LEN) &&
                (EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg, .json_read = &work->json, .object = tool,
                            .name = "checker") != JSON_NONE) &&
                (EMBED_CALL(cli_same_lower, CheckersCtx, .work = work, .text = tool_id, .lower = required) ||
                 EMBED_CALL(cli_same_lower, CheckersCtx, .work = work,
                            .text = EMBED_CALL(cli_string_or, CheckersCtx, .work = work, .node = tool, .key = "name",
                                               .otherwise = ""),
                            .lower = required));
        if (found)
        {
            memor.cpy(&(MemoriaCfg){.dst = args->id_out,
                                    .src = tool_id,
                                    .bytes = cellul.len(&(CatenaFinitaCfg){.src = tool_id, .cap = POOL_BYTES}) + 1u});
        }
    }
    g_platform_guard->buf_release(work->json.node, mmgr_owner_of_buf(platform_pool_series(), work->json.node));
    EMBED_CALL(json_tree_node_node.json_begin, JsonTreeNodeNodeCfg, .json = (&work->json),
               .node_json_node_pointer = EMBED_NULL, .nodes_max = 0u, .text_out = EMBED_NULL, .text_max = 0ULL);
    g_platform_guard->buf_release(work, g_toolchains_owner);
    return found;
}

int cli_checkers_reads_tree(const CliCheckersCfg *args)
{
    CliCheckWorkState *const work = checkers_work_taken();
    if (work == EMBED_NULL)
    {
        return 0;
    }
    const unsigned int tool =
        EMBED_CALL(cli_checker_get, CheckersCtx, .work = work, .manifest = cli_manifest(work), .id = args->id);
    const unsigned int spec = EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg, .json_read = &work->json,
                                         .object = tool, .name = "checker");
    const int tree = EMBED_CALL(json_tree_node_type.json_is, JsonTreeNodeTypeCfg, .json_read = &work->json,
                                .node = EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg,
                                                   .json_read = &work->json, .object = spec, .name = "tree"),
                                .type = CFG_JSON_ARRAY);
    g_platform_guard->buf_release(work->json.node, mmgr_owner_of_buf(platform_pool_series(), work->json.node));
    EMBED_CALL(json_tree_node_node.json_begin, JsonTreeNodeNodeCfg, .json = (&work->json),
               .node_json_node_pointer = EMBED_NULL, .nodes_max = 0u, .text_out = EMBED_NULL, .text_max = 0ULL);
    g_platform_guard->buf_release(work, g_toolchains_owner);
    return tree;
}

int cli_checkers_reads_input(const CliCheckersCfg *args)
{
    CliCheckWorkState *const work = checkers_work_taken();
    if (work == EMBED_NULL)
    {
        return 0;
    }
    const unsigned int tool =
        EMBED_CALL(cli_checker_get, CheckersCtx, .work = work, .manifest = cli_manifest(work), .id = args->id);
    const unsigned int spec = EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg, .json_read = &work->json,
                                         .object = tool, .name = "checker");
    const int input = EMBED_CALL(json_tree_node_type.json_is, JsonTreeNodeTypeCfg, .json_read = &work->json,
                                 .node = EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg,
                                                    .json_read = &work->json, .object = spec, .name = "stdin"),
                                 .type = CFG_JSON_TRUE);
    g_platform_guard->buf_release(work->json.node, mmgr_owner_of_buf(platform_pool_series(), work->json.node));
    EMBED_CALL(json_tree_node_node.json_begin, JsonTreeNodeNodeCfg, .json = (&work->json),
               .node_json_node_pointer = EMBED_NULL, .nodes_max = 0u, .text_out = EMBED_NULL, .text_max = 0ULL);
    g_platform_guard->buf_release(work, g_toolchains_owner);
    return input;
}

int cli_checkers_checks(const CliCheckersCfg *args)
{
    CliCheckWorkState *const work = checkers_work_taken();
    if (work == EMBED_NULL)
    {
        return 0;
    }
    const unsigned int tool =
        EMBED_CALL(cli_checker_get, CheckersCtx, .work = work, .manifest = cli_manifest(work), .id = args->id);
    const unsigned int languages =
        EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg, .json_read = &work->json,
                   .object = EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg, .json_read = &work->json,
                                        .object = tool, .name = "checker"),
                   .name = "languages");
    int checks = 0;
    for (unsigned int at = 0u;
         !checks && (EMBED_CALL(json_tree_array_index.json_item, JsonTreeArrayIndexCfg, .json_read = &work->json,
                                .array = languages, .index = at) != JSON_NONE);
         at += 1u)
    {
        const char *const one =
            EMBED_CALL(json_tree_node_length.json_string, JsonTreeNodeLengthCfg, .json_read = &work->json,
                       .node = EMBED_CALL(json_tree_array_index.json_item, JsonTreeArrayIndexCfg,
                                          .json_read = &work->json, .array = languages, .index = at),
                       .length_pointer = EMBED_NULL);
        checks = (one != EMBED_NULL) &&
                 (cellul.eq(&(CatenaFinitaCfg){.src = one, .other = args->language, .cap = POOL_BYTES}));
    }
    g_platform_guard->buf_release(work->json.node, mmgr_owner_of_buf(platform_pool_series(), work->json.node));
    EMBED_CALL(json_tree_node_node.json_begin, JsonTreeNodeNodeCfg, .json = (&work->json),
               .node_json_node_pointer = EMBED_NULL, .nodes_max = 0u, .text_out = EMBED_NULL, .text_max = 0ULL);
    g_platform_guard->buf_release(work, g_toolchains_owner);
    return checks;
}

// whether `size` bytes contain no more than whitespace, and the last line of them that is not blank written into
// `err_msg`
EMBED_INLINE int cli_blank_text(const CheckersCtx *args)
{
    for (unsigned long long at = 0ULL; at < args->size; at += 1ULL)
    {
        if ((args->text[at] != ' ') && ((args->text[at] < '\t') || (args->text[at] > '\r')))
        {
            return 0;
        }
    }
    return 1;
}

EMBED_INLINE void cli_last_line(const CheckersCtx *args)
{
    const char *text = args->text;
    unsigned long long size = args->size;
    unsigned long long end = size;
    end = EMBED_CALL(text_at_size_classes.back_end, TextAtSizeClassesCfg, .text = text, .at = end, .set = TEXT_WHITE);
    unsigned long long start = end;
    start = EMBED_CALL(text_at_size_classes.back_any, TextAtSizeClassesCfg, .text = text, .at = start, .set = "\n");
    start = EMBED_CALL(text_at_size_classes.end_any, TextAtSizeClassesCfg, .text = text, .at = start, .size = end,
                       .set = TEXT_WHITE);
    EMBED_CALL(json_tree_length_out.lossy, JsonTreeLengthOutCfg, .out = args->err_msg,
               .text_bytes = (const unsigned char *)text + start, .length = end - start);
}

// the checker `tool` run with the words of its spec's `args_key`, with `{file}` written as `file`, from the tree
// `root`. Where the caller gives `input`, its `length` bytes go on the checker's input. The call reads its findings
// into the work state. 1, or 0 with why
static int cli_on_check(const CheckersCtx *args)
{
    const char *root = args->root;
    const char *input = args->input;
    unsigned long long length = args->length;
    VerbaLinea *err_msg = args->err_msg;
    const Json *const json = &args->work->json;
    const char *const name =
        EMBED_CALL(cli_string_or, CheckersCtx, .work = args->work, .node = args->tool, .key = "name", .otherwise = "");
    const unsigned int spec = EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg, .json_read = json,
                                         .object = args->tool, .name = "checker");
    const char *const program_name =
        EMBED_CALL(cli_string_or, CheckersCtx, .work = args->work, .node = spec, .key = "program", .otherwise = "");
    const char *const reads =
        EMBED_CALL(cli_string_or, CheckersCtx, .work = args->work, .node = spec, .key = "reads", .otherwise = "");
    if (EMBED_CALL(cli_trust_tree_words.block, CliTrustTreeWordsCfg, .tree = root))
    {
        command_line_message_put(&(MessageCfg){.id = "checkers.does-not-run-project",
                                               .out = err_msg,
                                               .names = (const char *const[]){"name"},
                                               .values = (const char *const[]){name},
                                               .count = 1u});
        return 0;
    }
    unsigned int folders = 0u;
    char (*const path)[PATH_MAX_LEN] = toolchains_path_allocated(&folders, g_toolchains_owner);
    EMBED_CALL(toolchains_json.find, ToolchainsJsonCfg, .json = json, .tool = args->tool,
               .path_callback = (const char (*)[PATH_MAX_LEN])path, .count = folders, .found = &args->work->found);
    g_platform_guard->buf_release(path, g_toolchains_owner);
    char program[PATH_MAX_LEN];
    const char *const names[1] = {program_name};
    if ((args->work->found.folder[0] == '\0') ||
        !EMBED_CALL(toolchains_dir.program_in, ToolchainsDirCfg, .dir = args->work->found.folder,
                    .found = args->work->found.program, .names = names, .count = 1u, .path = program))
    {
        command_line_message_put(&(MessageCfg){.id = "checkers.not-found-use-file",
                                               .out = err_msg,
                                               .names = (const char *const[]){"name"},
                                               .values = (const char *const[]){name},
                                               .count = 1u});
        return 0;
    }
    const char *words[WORDS_MAX + 2u] = {program};
    unsigned int count = 1u;
    VerbaLinea filled = {args->work->words, EMBED_SIZEOF(args->work->words), 0ULL};
    const unsigned int arguments = EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg, .json_read = json,
                                              .object = spec, .name = args->args_key);
    for (unsigned int at = 0u;
         (count <= WORDS_MAX) && (EMBED_CALL(json_tree_array_index.json_item, JsonTreeArrayIndexCfg, .json_read = json,
                                             .array = arguments, .index = at) != JSON_NONE);
         at += 1u)
    {
        const char *const word_text =
            EMBED_CALL(json_tree_node_length.json_string, JsonTreeNodeLengthCfg, .json_read = json,
                       .node = EMBED_CALL(json_tree_array_index.json_item, JsonTreeArrayIndexCfg, .json_read = json,
                                          .array = arguments, .index = at),
                       .length_pointer = EMBED_NULL);
        if (word_text == EMBED_NULL)
        {
            continue;
        }
        const unsigned long long start = filled.at;
        if (args->file != EMBED_NULL)
        {
            EMBED_CALL(text_out_name.append_fill, TextOutNameCfg, .out = &filled, .text = word_text, .name = "{file}",
                       .value = args->file);
        }
        else
        {
            mmgr_line_put(&filled, word_text);
        }
        mmgr_line_ch(&filled, '\0');
        words[count] = args->work->words + start;
        count += mmgr_line_ok(&filled) ? 1u : 0u;
    }
    words[count] = EMBED_NULL;
    EMBED_CALL(toolchains_count_path.run_path, ToolchainsCountPathCfg, .path = args->work->path,
               .size = EMBED_SIZEOF(args->work->path));
    const PlatformSetting settings[1] = {{"PATH", args->work->path}};
    RunResult *const run_result = run_result_alloc();
    char why[NAME_MAX_LEN];
    VerbaLinea unstarted = {why, EMBED_SIZEOF(why), 0ULL};
    if (!EMBED_CALL(words_internal.run_result_feed, WordsCtx, .words = words, .folder = root, .settings = settings,
                    .count = 1u, .input = input, .length = length, .run_result = run_result, .err_msg = &unstarted))
    {
        EMBED_CALL(words_internal.run_result_free, WordsCtx, .run_result = run_result);
        mmgr_line_put(err_msg, program);
        mmgr_line_put(err_msg, ": ");
        mmgr_line_put_n(err_msg, why, unstarted.at);
        return 0;
    }
    if (EMBED_CALL(cli_blank_text, CheckersCtx, .work = args->work, .text = run_result->out,
                   .size = run_result->out_size) &&
        !EMBED_CALL(cli_blank_text, CheckersCtx, .work = args->work, .text = run_result->err,
                    .size = run_result->err_size) &&
        (!cellul.eq(&(CatenaFinitaCfg){.src = reads, .other = "lines", .cap = POOL_BYTES})))
    {
        mmgr_line_put(err_msg, name);
        mmgr_line_put(err_msg, ": ");
        EMBED_CALL(cli_last_line, CheckersCtx, .work = args->work, .text = run_result->err,
                   .size = run_result->err_size, .err_msg = err_msg);
        EMBED_CALL(words_internal.run_result_free, WordsCtx, .run_result = run_result);
        return 0;
    }
    EMBED_CALL(cli_checkers_name_internal.read, CliCheckersNameCtx, .name = name, .reads = reads,
               .out = run_result->out, .out_size = run_result->out_size, .err = run_result->err,
               .err_size = run_result->err_size, .root = root, .path = args->file, .findings = &args->work->findings);
    EMBED_CALL(words_internal.run_result_free, WordsCtx, .run_result = run_result);
    return 1;
}

// the findings written by file, as `[[path, [diagnostic]]]`
EMBED_INLINE void cli_findings_write(const CheckersCtx *args)
{
    VerbaLinea *out = args->out;
    const CliFindings *const findings = &args->work->findings;
    mmgr_line_ch(out, '[');
    for (unsigned int file = 0u; file < findings->files; file += 1u)
    {
        mmgr_line_put(out, (file != 0u) ? ",[" : "[");
        EMBED_CALL(json_tree_text_length.json_quote, JsonTreeTextLengthCfg, .out = out, .text = findings->path[file],
                   .length = cellul.len(&(CatenaFinitaCfg){.src = findings->path[file], .cap = POOL_BYTES}));
        mmgr_line_put(out, ",[");
        unsigned int written = 0u;
        for (unsigned int at = 0u; at < findings->findings; at += 1u)
        {
            if (findings->file_of[at] == file)
            {
                mmgr_line_put(out, (written != 0u) ? "," : "");
                mmgr_line_put_n(out, findings->text + findings->start[at], findings->length[at]);
                written += 1u;
            }
        }
        mmgr_line_put(out, "]]");
    }
    mmgr_line_ch(out, ']');
}

int cli_checkers_check_file(const CliCheckersOutCfg *args)
{
    CliCheckWorkState *const work = checkers_work_taken();
    if (work == EMBED_NULL)
    {
        mmgr_line_put(args->err_msg, command_line_message("checkers.not-enough-memory-check"));
        return 0;
    }
    const unsigned int tool =
        EMBED_CALL(cli_checker_get, CheckersCtx, .work = work, .manifest = cli_manifest(work), .id = args->id);
    if (tool == JSON_NONE)
    {
        command_line_message_put(&(MessageCfg){.id = "checkers.not-manifest",
                                               .out = args->err_msg,
                                               .names = (const char *const[]){"id"},
                                               .values = (const char *const[]){args->id},
                                               .count = 1u});
        g_platform_guard->buf_release(work->json.node, mmgr_owner_of_buf(platform_pool_series(), work->json.node));
        EMBED_CALL(json_tree_node_node.json_begin, JsonTreeNodeNodeCfg, .json = (&work->json),
                   .node_json_node_pointer = EMBED_NULL, .nodes_max = 0u, .text_out = EMBED_NULL, .text_max = 0ULL);
        g_platform_guard->buf_release(work, g_toolchains_owner);
        return 0;
    }
    const unsigned int spec = EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg, .json_read = &work->json,
                                         .object = tool, .name = "checker");
    const int stdin_read = EMBED_CALL(json_tree_node_type.json_is, JsonTreeNodeTypeCfg, .json_read = &work->json,
                                      .node = EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg,
                                                         .json_read = &work->json, .object = spec, .name = "stdin"),
                                      .type = CFG_JSON_TRUE);
    unsigned long long size = 0ULL;
    const unsigned char *const mapped =
        (stdin_read && (args->text == EMBED_NULL))
            ? EMBED_CALL(path_internal.file_alloc, CommandLinePathCtx, .path = args->path, .size_pointer = &size,
                         .owner = g_toolchains_owner)
            : EMBED_NULL;
    const char *input;
    if (stdin_read)
    {
        if (args->text != EMBED_NULL)
        {
            input = args->text;
        }
        else if (mapped != EMBED_NULL)
        {
            input = (const char *)mapped;
        }
        else
        {
            input = "";
        }
    }
    else
    {
        input = EMBED_NULL;
    }
    const unsigned long long input_length = (args->text != EMBED_NULL) ? args->length : size;
    const int checked =
        EMBED_CALL(cli_on_check, CheckersCtx, .work = work, .tool = tool, .args_key = "args", .file = args->path,
                   .root = args->root, .input = input, .length = input_length, .err_msg = args->err_msg);
    g_platform_guard->buf_release((void *)(embed_word)mapped, g_toolchains_owner);
    if (checked)
    {
        EMBED_CALL(cli_checkers_path_internal.file, CliCheckersPathCtx, .findings = &work->findings, .path = args->path,
                   .first = 1);
        EMBED_CALL(cli_findings_write, CheckersCtx, .work = work, .out = args->out);
    }
    g_platform_guard->buf_release(work->json.node, mmgr_owner_of_buf(platform_pool_series(), work->json.node));
    EMBED_CALL(json_tree_node_node.json_begin, JsonTreeNodeNodeCfg, .json = (&work->json),
               .node_json_node_pointer = EMBED_NULL, .nodes_max = 0u, .text_out = EMBED_NULL, .text_max = 0ULL);
    g_platform_guard->buf_release(work, g_toolchains_owner);
    return checked;
}

int cli_checkers_check_tree(const CliCheckersOutCfg *args)
{
    CliCheckWorkState *const work = checkers_work_taken();
    if (work == EMBED_NULL)
    {
        mmgr_line_put(args->err_msg, command_line_message("checkers.not-enough-memory-check"));
        return 0;
    }
    const unsigned int tool =
        EMBED_CALL(cli_checker_get, CheckersCtx, .work = work, .manifest = cli_manifest(work), .id = args->id);
    const unsigned int spec = EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg, .json_read = &work->json,
                                         .object = tool, .name = "checker");
    if (!EMBED_CALL(json_tree_node_type.json_is, JsonTreeNodeTypeCfg, .json_read = &work->json,
                    .node = EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg, .json_read = &work->json,
                                       .object = spec, .name = "tree"),
                    .type = CFG_JSON_ARRAY))
    {
        mmgr_line_put(args->out, "[]");
        g_platform_guard->buf_release(work->json.node, mmgr_owner_of_buf(platform_pool_series(), work->json.node));
        EMBED_CALL(json_tree_node_node.json_begin, JsonTreeNodeNodeCfg, .json = (&work->json),
                   .node_json_node_pointer = EMBED_NULL, .nodes_max = 0u, .text_out = EMBED_NULL, .text_max = 0ULL);
        g_platform_guard->buf_release(work, g_toolchains_owner);
        return 1;
    }
    const int checked =
        EMBED_CALL(cli_on_check, CheckersCtx, .work = work, .tool = tool, .args_key = "tree", .file = EMBED_NULL,
                   .root = args->root, .input = EMBED_NULL, .length = 0ULL, .err_msg = args->err_msg);
    if (checked)
    {
        EMBED_CALL(cli_findings_write, CheckersCtx, .work = work, .out = args->out);
    }
    g_platform_guard->buf_release(work->json.node, mmgr_owner_of_buf(platform_pool_series(), work->json.node));
    EMBED_CALL(json_tree_node_node.json_begin, JsonTreeNodeNodeCfg, .json = (&work->json),
               .node_json_node_pointer = EMBED_NULL, .nodes_max = 0u, .text_out = EMBED_NULL, .text_max = 0ULL);
    g_platform_guard->buf_release(work, g_toolchains_owner);
    return checked;
}
