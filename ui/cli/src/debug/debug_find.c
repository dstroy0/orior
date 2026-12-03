// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// debug_find.c: the adapter that debugs a language, from the first toolchain found of those that have one for it. Also
// a program built for debugging, into build/debug/. The CMake or Meson build that makes it builds it, or the `builds`
// of the toolchain of its language
#include "../command_line/pool.h"
#include "../programs/executables.h"
#include "../toolchains/toolchains.h"
#include "debug_internal.h"

#include "../messages/messages.h"
#include "../text/text.h"

// the max toolchains one search names, and the max lines of a failed build reported
#define CLI_DEBUG_NAMED 64u
#define CLI_DEBUG_TAIL 12u

typedef struct
{
    CliJson *manifest;
    const CliJson *json;
    unsigned int array;
    const char *text;
    const unsigned int *named;
    unsigned int count;
    VerbaLinea *out;
    unsigned int *named_out;
    unsigned int *words;
    const char *ahead;
    unsigned long long size;
    const char *path;
    char *out_capacity;
    char *stem;
    unsigned int named_value;
    unsigned int words_node;
    const char *out_text;
    const char *program;
    CliWords *words_words_pointer;
    VerbaLinea *err_msg;
    char (*folders)[CLI_PATH_MAX_LEN];
} DebugFindCtx;
// a search's toolchains and the PATH's folders `folders` given back
EMBED_INLINE void find_release(const DebugFindCtx *args)
{
    g_platform_guard->persistent_buf_release(args->manifest->node,
                                             mmgr_owner_of_buf(platform_pool_series(), args->manifest->node));
    EMBED_CALL(cli_json_tree_node_node.json_begin, CliJsonTreeNodeNodeCfg, .json = args->manifest,
               .node_json_node_pointer = NULL, .nodes_max = 0u, .text_out = NULL, .text_max = 0ULL);
    g_platform_guard->persistent_buf_release(args->folders, g_cli_debug_owner);
}

// whether the array `array` of `json` contains the string `text`
EMBED_INLINE int find_contains(const DebugFindCtx *args)
{
    const CliJson *json = args->json;
    unsigned int array = args->array;
    for (unsigned int at = 0u; EMBED_CALL(cli_json_tree_array_index.json_item, CliJsonTreeArrayIndexCfg,
                                          .json_read = json, .array = array, .index = at) != CLI_JSON_NONE;
         at += 1u)
    {
        const char *const one =
            EMBED_CALL(cli_json_tree_node_length.json_string, CliJsonTreeNodeLengthCfg, .json_read = json,
                       .node = EMBED_CALL(cli_json_tree_array_index.json_item, CliJsonTreeArrayIndexCfg,
                                          .json_read = json, .array = array, .index = at),
                       .length_pointer = NULL);
        if ((one != NULL) && (cellul.eq(&(CatenaFinitaCfg){.src = one, .other = args->text, .cap = CLI_POOL_BYTES})))
        {
            return 1;
        }
    }
    return 0;
}

// the names of the toolchains `named`, `count` of them, joined by the word "or" of the locale into `out`
EMBED_INLINE void find_names_join(const DebugFindCtx *args)
{
    const CliJson *json = args->json;
    for (unsigned int at = 0u; at < args->count; at += 1u)
    {
        mmgr_line_put(args->out, (at > 0u) ? cli_message("list.or") : "");
        mmgr_line_put(args->out,
                      EMBED_CALL(cli_debug_json_node_fallback_internal.text, CliDebugJsonNodeFallbackCtx, .json = json,
                                 .node = EMBED_CALL(cli_json_tree_object.json_member, CliJsonTreeObjectCfg,
                                                    .json_read = json, .object = args->named[at], .name = "name"),
                                 .fallback = ""));
    }
}

// the toolchains `named`, `count` of them, with the one of id `ahead` put first, the others in their order
EMBED_INLINE void find_ahead_first(const DebugFindCtx *args)
{
    const CliJson *json = args->json;
    unsigned int first = 0u;
    for (unsigned int at = 0u; at < args->count; at += 1u)
    {
        if (!cellul.eq(&(CatenaFinitaCfg){
                .src = EMBED_CALL(cli_debug_json_node_fallback_internal.text, CliDebugJsonNodeFallbackCtx, .json = json,
                                  .node = EMBED_CALL(cli_json_tree_object.json_member, CliJsonTreeObjectCfg,
                                                     .json_read = json, .object = args->named_out[at], .name = "id"),
                                  .fallback = ""),
                .other = args->ahead,
                .cap = CLI_POOL_BYTES}))
        {
            continue;
        }
        const unsigned int tool = args->named_out[at];
        const unsigned int word_text = args->words[at];
        for (unsigned int moved = at; moved > first; moved -= 1u)
        {
            args->named_out[moved] = args->named_out[moved - 1u];
            args->words[moved] = args->words[moved - 1u];
        }
        args->named_out[first] = tool;
        args->words[first] = word_text;
        first += 1u;
    }
}

int cli_debug_adapter(const CliDebugErrMsgCtx *args)
{
    // the PATH's folders, a cell of this search, and the tool found
    char (*folders_found)[CLI_PATH_MAX_LEN] = NULL;
    CliFound found_tool = {0};
    CliJson *json = args->json_out;
    unsigned int *spec = args->spec;
    unsigned int named[CLI_DEBUG_NAMED];
    unsigned int specs[CLI_DEBUG_NAMED];
    unsigned int count = 0u;
    CliJson manifest_json;
    const unsigned int manifest = EMBED_CALL(cli_toolchains_json_nodes_more.manifest, CliToolchainsJsonNodesMoreCfg,
                                             .json_out = &manifest_json, .nodes_more = 0u, .text_more = 0ULL);
    const char *const system = cli_toolchains_system();
    for (unsigned int at = 0u;
         (EMBED_CALL(cli_json_tree_array_index.json_item, CliJsonTreeArrayIndexCfg, .json_read = &manifest_json,
                     .array = manifest, .index = at) != CLI_JSON_NONE) &&
         (count < CLI_DEBUG_NAMED);
         at += 1u)
    {
        const unsigned int one = EMBED_CALL(cli_json_tree_array_index.json_item, CliJsonTreeArrayIndexCfg,
                                            .json_read = &manifest_json, .array = manifest, .index = at);
        const unsigned int debugger = EMBED_CALL(cli_json_tree_object.json_member, CliJsonTreeObjectCfg,
                                                 .json_read = &manifest_json, .object = one, .name = "debugger");
        const unsigned int systems = EMBED_CALL(cli_json_tree_object.json_member, CliJsonTreeObjectCfg,
                                                .json_read = &manifest_json, .object = debugger, .name = "systems");
        const int on_system =
            (EMBED_CALL(cli_json_tree_array_index.json_item, CliJsonTreeArrayIndexCfg, .json_read = &manifest_json,
                        .array = systems, .index = 0u) == CLI_JSON_NONE) ||
            EMBED_CALL(find_contains, DebugFindCtx, .json = &manifest_json, .array = systems, .text = system);
        if (EMBED_CALL(cli_json_tree_node_type.json_is, CliJsonTreeNodeTypeCfg, .json_read = &manifest_json,
                       .node = debugger, .type = CFG_JSON_OBJECT) &&
            EMBED_CALL(find_contains, DebugFindCtx, .json = &manifest_json,
                       .array = EMBED_CALL(cli_json_tree_object.json_member, CliJsonTreeObjectCfg,
                                           .json_read = &manifest_json, .object = debugger, .name = "languages"),
                       .text = args->language) &&
            on_system)
        {
            named[count] = one;
            specs[count] = debugger;
            count += 1u;
        }
    }
    if (count == 0u)
    {
        EMBED_CALL(find_release, DebugFindCtx, .folders = folders_found, .manifest = &manifest_json);
        cli_message_put(&(CliMessageCfg){.id = "debug-find.impero-no-debugger",
                                         .out = args->err_msg,
                                         .names = (const char *const[]){"language"},
                                         .values = (const char *const[]){args->language},
                                         .count = 1u});
        return 0;
    }
    EMBED_CALL(find_ahead_first, DebugFindCtx, .json = &manifest_json, .named_out = named, .words = specs,
               .count = count, .ahead = args->ahead);
    unsigned int folders = 0u;
    folders_found = cli_toolchains_path_allocated(&folders, g_cli_debug_owner);
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        EMBED_CALL(cli_toolchains_json.find, CliToolchainsJsonCfg, .json = &manifest_json, .tool = named[at],
                   .path_callback = (const char (*)[CLI_PATH_MAX_LEN])folders_found, .count = folders,
                   .found = &found_tool);
        const char *const names[1] = {
            EMBED_CALL(cli_debug_json_node_fallback_internal.text, CliDebugJsonNodeFallbackCtx, .json = &manifest_json,
                       .node = EMBED_CALL(cli_json_tree_object.json_member, CliJsonTreeObjectCfg,
                                          .json_read = &manifest_json, .object = specs[at], .name = "program"),
                       .fallback = "")};
        if ((found_tool.folder[0] != '\0') &&
            EMBED_CALL(cli_toolchains_dir.program_in, CliToolchainsDirCfg, .dir = found_tool.folder, .names = names,
                       .count = 1u, .path = args->program))
        {
            *spec = EMBED_CALL(cli_json_tree_node.json_copy_from, CliJsonTreeNodeCfg, .to = json,
                               .from = &manifest_json, .node = specs[at]);
            memor.cpy(&(MemoriaCfg){
                .dst = args->tool,
                .src = EMBED_CALL(cli_debug_json_node_fallback_internal.text, CliDebugJsonNodeFallbackCtx,
                                  .json = &manifest_json,
                                  .node = EMBED_CALL(cli_json_tree_object.json_member, CliJsonTreeObjectCfg,
                                                     .json_read = &manifest_json, .object = named[at], .name = "name"),
                                  .fallback = ""),
                .bytes = cellul.len(&(CatenaFinitaCfg){
                             .src = EMBED_CALL(cli_debug_json_node_fallback_internal.text, CliDebugJsonNodeFallbackCtx,
                                               .json = &manifest_json,
                                               .node = EMBED_CALL(cli_json_tree_object.json_member,
                                                                  CliJsonTreeObjectCfg, .json_read = &manifest_json,
                                                                  .object = named[at], .name = "name"),
                                               .fallback = ""),
                             .cap = CLI_POOL_BYTES}) +
                         1u});
            memor.cpy(&(MemoriaCfg){
                .dst = args->tool_id,
                .src = EMBED_CALL(cli_debug_json_node_fallback_internal.text, CliDebugJsonNodeFallbackCtx,
                                  .json = &manifest_json,
                                  .node = EMBED_CALL(cli_json_tree_object.json_member, CliJsonTreeObjectCfg,
                                                     .json_read = &manifest_json, .object = named[at], .name = "id"),
                                  .fallback = ""),
                .bytes = cellul.len(&(CatenaFinitaCfg){
                             .src = EMBED_CALL(cli_debug_json_node_fallback_internal.text, CliDebugJsonNodeFallbackCtx,
                                               .json = &manifest_json,
                                               .node = EMBED_CALL(cli_json_tree_object.json_member,
                                                                  CliJsonTreeObjectCfg, .json_read = &manifest_json,
                                                                  .object = named[at], .name = "id"),
                                               .fallback = ""),
                             .cap = CLI_POOL_BYTES}) +
                         1u});
            EMBED_CALL(find_release, DebugFindCtx, .folders = folders_found, .manifest = &manifest_json);
            return 1;
        }
    }
    char tools[CLI_PATH_MAX_LEN];
    VerbaLinea tools_line = {tools, sizeof(tools), 0ULL};
    EMBED_CALL(find_names_join, DebugFindCtx, .json = &manifest_json, .named = named, .count = count,
               .out = &tools_line);
    (void)mmgr_line_finish(&tools_line);
    EMBED_CALL(find_release, DebugFindCtx, .folders = folders_found, .manifest = &manifest_json);
    cli_message_put(&(CliMessageCfg){.id = "toolchains.debugger-not-found",
                                     .out = args->err_msg,
                                     .names = (const char *const[]){"tools"},
                                     .values = (const char *const[]){tools},
                                     .count = 1u});
    return 0;
}

// the last lines of what a build wrote that are not blank, CLI_DEBUG_TAIL of them at max, joined by "\n" into `out`
EMBED_INLINE void find_tail(const DebugFindCtx *args)
{
    const char *text = args->text;
    unsigned long long size = args->size;
    VerbaLinea *out = args->out;
    unsigned long long starts[CLI_DEBUG_TAIL];
    unsigned long long ends[CLI_DEBUG_TAIL];
    unsigned int count = 0u;
    for (unsigned long long start = 0ULL; start < size;)
    {
        const CliTextLine bounds =
            EMBED_CALL(cli_text_at.line_at, CliTextAtCfg, .text = text, .at = start, .size = size);
        const unsigned long long next = bounds.next;
        unsigned long long end = bounds.stop;
        end = ((end > start) && (text[end - 1ULL] == '\r')) ? end - 1ULL : end;
        int blank = 1;
        {
            unsigned long long at = start;
            while (blank && (at < end))
            {
                blank = (cellul.chr(&(CatenaFinitaCfg){.src = " \t\f\v\r", .cap = CLI_POOL_BYTES, .byte = text[at]}) !=
                         NULL);
                at += 1ULL;
            }
        }
        if (!blank)
        {
            const unsigned int place = (count < CLI_DEBUG_TAIL) ? count : CLI_DEBUG_TAIL - 1u;
            for (unsigned int moved = 0u; (count >= CLI_DEBUG_TAIL) && (moved + 1u < CLI_DEBUG_TAIL); moved += 1u)
            {
                starts[moved] = starts[moved + 1u];
                ends[moved] = ends[moved + 1u];
            }
            starts[place] = start;
            ends[place] = end;
            count = (count < CLI_DEBUG_TAIL) ? count + 1u : count;
        }
        start = next;
    }
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        mmgr_line_put(out, (at > 0u) ? "\n" : "");
        EMBED_CALL(cli_json_tree_length_out.lossy, CliJsonTreeLengthOutCfg, .out = out,
                   .text_bytes = (const unsigned char *)text + starts[at], .length = ends[at] - starts[at]);
    }
}

int cli_debug_build_program(const CliDebugErrMsgProgramCtx *args)
{
    char tool[CLI_PATH_MAX_LEN];
    if (!EMBED_CALL(cli_executables_tool.program, CliExecutablesToolCfg, .tool = args->made->tool,
                    .name = args->made->tool, .path = tool, .err_msg = args->err_msg))
    {
        return 0;
    }
    char path[CLI_PATH_TEXT];
    EMBED_CALL(cli_toolchains_count_path.run_path, CliToolchainsCountPathCfg, .path = path, .size = sizeof(path));
    const PlatformSetting settings[1] = {{"PATH", path}};
    const int meson = (cellul.eq(&(CatenaFinitaCfg){.src = args->made->tool, .other = "meson", .cap = CLI_POOL_BYTES}));
    const char *const meson_words[6] = {tool, "compile", "-C", args->made->build, args->made->target, NULL};
    const char *const cmake_words[9] = {
        tool, "--build", args->made->build, "--target", args->made->target, "--config", args->made->config, NULL, NULL};
    char why[CLI_ERR_MSG_MAX_LEN];
    VerbaLinea err_buf = {why, sizeof(why), 0ULL};
    CliRunResult *const run_result = cli_run_result_alloc();
    if (!EMBED_CALL(cli_words_internal.run, CliWordsCtx, .words = meson ? meson_words : cmake_words, .folder = NULL,
                    .settings = settings, .count = 1u, .run_result = run_result, .err_msg = &err_buf))
    {
        EMBED_CALL(cli_words_internal.run_result_free, CliWordsCtx, .run_result = run_result);
        mmgr_line_put(args->err_msg, tool);
        mmgr_line_put(args->err_msg, ": ");
        mmgr_line_put_n(args->err_msg, err_buf.out, err_buf.at);
        return 0;
    }
    if (run_result->code != 0LL)
    {
        // what the build wrote to its output, then to its errors, as one text, a cell of their size
        char *const both = g_platform_guard->temporary_buf_alloc(run_result->out_size + run_result->err_size + 1ULL,
                                                                 g_cli_debug_owner);
        cli_message_put(&(CliMessageCfg){.id = "debug-find.build-failed",
                                         .out = args->err_msg,
                                         .names = (const char *const[]){"target"},
                                         .values = (const char *const[]){args->made->target},
                                         .count = 1u});
        if (both != NULL)
        {
            memor.cpy(&(MemoriaCfg){.dst = both, .src = run_result->out, .bytes = run_result->out_size});
            memor.cpy(&(MemoriaCfg){
                .dst = both + run_result->out_size, .src = run_result->err, .bytes = run_result->err_size});
            mmgr_line_put(args->err_msg, ":\n");
            EMBED_CALL(find_tail, DebugFindCtx, .text = both, .size = run_result->out_size + run_result->err_size,
                       .out = args->err_msg);
        }
        g_platform_guard->persistent_buf_release(both, g_cli_debug_owner);
        EMBED_CALL(cli_words_internal.run_result_free, CliWordsCtx, .run_result = run_result);
        return 0;
    }
    EMBED_CALL(cli_words_internal.run_result_free, CliWordsCtx, .run_result = run_result);
    memor.cpy(
        &(MemoriaCfg){.dst = args->program,
                      .src = args->made->program,
                      .bytes = cellul.len(&(CatenaFinitaCfg){.src = args->made->program, .cap = CLI_POOL_BYTES}) + 1u});
    return 1;
}

// the extension that the file `path` names, lowercase, into `out`, sized for CLI_NAME_MAX_LEN. It is empty where the
// file has none. Also its name without its extension into `stem`, sized for CLI_PATH_MAX_LEN
EMBED_INLINE void find_name_parts(const DebugFindCtx *args)
{
    char *out = args->out_capacity;
    const char *name = args->path;
    const unsigned long long name_end =
        EMBED_CALL(cli_text_at_size_classes.back_any, CliTextAtSizeClassesCfg, .text = args->path,
                   .at = cellul.len(&(CatenaFinitaCfg){.src = args->path, .cap = CLI_POOL_BYTES}), .set = "/\\");
    name = (name_end != 0ULL) ? (args->path + name_end) : name;
    const char *const dot =
        EMBED_CALL(cli_text_byte.last, CliTextByteCfg, .text = name,
                   .length_value = cellul.len(&(CatenaFinitaCfg){.src = name, .cap = CLI_POOL_BYTES}), .byte = '.');
    const int has = (dot != NULL) && (dot != name);
    VerbaLinea extension = {out, CLI_NAME_MAX_LEN, 0ULL};
    EMBED_CALL(cli_text_out_name.append_lower, CliTextOutNameCfg, .out = &extension, .text = has ? (dot + 1) : "");
    mmgr_line_finish(&extension);
    VerbaLinea stem_line = {args->stem, CLI_PATH_MAX_LEN, 0ULL};
    mmgr_line_put_n(&stem_line, name,
                    has ? (unsigned long long)(dot - name)
                        : cellul.len(&(CatenaFinitaCfg){.src = name, .cap = CLI_POOL_BYTES}));
    mmgr_line_finish(&stem_line);
}

// the words of the build of the found toolchain `named`, at `program`, filled in, put into `words`. That is the file's
// path, the program that it makes, and the toolchain's program. Each other "{name}" is the toolchain's program of that
// name in its folder. 1, or 0 with why given
EMBED_INLINE int find_build_words(const DebugFindCtx *args)
{
    const CliJson *json = args->json;
    const char *path = args->path;
    const char *out = args->out_text;
    CliWords *words = args->words_words_pointer;
    char folder[CLI_PATH_MAX_LEN];
    if (!EMBED_CALL(cli_path_out_type_internal.path_parent, CliPathOutTypeCtx, .path = args->program, .out = folder))
    {
        folder[0] = '\0';
    }
    for (unsigned int at = 0u; EMBED_CALL(cli_json_tree_array_index.json_item, CliJsonTreeArrayIndexCfg,
                                          .json_read = json, .array = args->words_node, .index = at) != CLI_JSON_NONE;
         at += 1u)
    {
        unsigned long long length = 0ULL;
        const char *const word_text =
            EMBED_CALL(cli_json_tree_node_length.json_string, CliJsonTreeNodeLengthCfg, .json_read = json,
                       .node = EMBED_CALL(cli_json_tree_array_index.json_item, CliJsonTreeArrayIndexCfg,
                                          .json_read = json, .array = args->words_node, .index = at),
                       .length_pointer = &length);
        const char *const text = (word_text != NULL) ? word_text : "";
        if (cellul.eq(&(CatenaFinitaCfg){.src = text, .other = "{path}", .cap = CLI_POOL_BYTES}))
        {
            EMBED_CALL(cli_words_words_internal.words_append, CliWordsWordsCtx, .words_words_pointer = words,
                       .word_text = path);
        }
        else if (cellul.eq(&(CatenaFinitaCfg){.src = text, .other = "{out}", .cap = CLI_POOL_BYTES}))
        {
            EMBED_CALL(cli_words_words_internal.words_append, CliWordsWordsCtx, .words_words_pointer = words,
                       .word_text = out);
        }
        else if (cellul.eq(&(CatenaFinitaCfg){.src = text, .other = "{program}", .cap = CLI_POOL_BYTES}))
        {
            EMBED_CALL(cli_words_words_internal.words_append, CliWordsWordsCtx, .words_words_pointer = words,
                       .word_text = args->program);
        }
        else if ((length >= 2ULL) && (text[0] == '{') && (text[length - 1ULL] == '}'))
        {
            char name[CLI_NAME_MAX_LEN];
            char found[CLI_PATH_MAX_LEN];
            VerbaLinea name_line = {name, sizeof(name), 0ULL};
            mmgr_line_put_n(&name_line, text + 1, length - 2ULL);
            mmgr_line_finish(&name_line);
            const char *const names[1] = {name};
            if (!EMBED_CALL(cli_toolchains_dir.program_in, CliToolchainsDirCfg, .dir = folder, .names = names,
                            .count = 1u, .path = found))
            {
                const char *const toolchain =
                    EMBED_CALL(cli_debug_json_node_fallback_internal.text, CliDebugJsonNodeFallbackCtx, .json = json,
                               .node = EMBED_CALL(cli_json_tree_object.json_member, CliJsonTreeObjectCfg,
                                                  .json_read = json, .object = args->named_value, .name = "name"),
                               .fallback = "");
                cli_message_put(&(CliMessageCfg){.id = "toolchains.program-not-in-folder",
                                                 .out = args->err_msg,
                                                 .names = (const char *const[]){"toolchain", "program", "folder"},
                                                 .values = (const char *const[]){toolchain, name, folder},
                                                 .count = 3u});
                return 0;
            }
            EMBED_CALL(cli_words_words_internal.words_append, CliWordsWordsCtx, .words_words_pointer = words,
                       .word_text = found);
        }
        else
        {
            EMBED_CALL(cli_words_words_internal.words_append, CliWordsWordsCtx, .words_words_pointer = words,
                       .word_text = text);
        }
    }
    return 1;
}

int cli_debug_build(const CliDebugErrMsgLanguageCtx *args)
{
    // the PATH's folders, a cell of this search, and the tool found
    char (*folders_found)[CLI_PATH_MAX_LEN] = NULL;
    CliFound found_tool = {0};
    const char *path = args->path;
    int *built = args->built;
    char extension[CLI_NAME_MAX_LEN];
    char stem[CLI_PATH_MAX_LEN];
    char keys[2][CLI_NAME_MAX_LEN];
    EMBED_CALL(find_name_parts, DebugFindCtx, .path = path, .out_capacity = extension, .stem = stem);
    VerbaLinea key = {keys[0], sizeof(keys[0]), 0ULL};
    mmgr_line_put(&key, args->language);
    mmgr_line_ch(&key, '.');
    mmgr_line_put(&key, extension);
    mmgr_line_finish(&key);
    memor.cpy(
        &(MemoriaCfg){.dst = keys[1],
                      .src = args->language,
                      .bytes = cellul.len(&(CatenaFinitaCfg){.src = args->language, .cap = CLI_POOL_BYTES}) + 1u});
    unsigned int named[CLI_DEBUG_NAMED];
    unsigned int words_of[CLI_DEBUG_NAMED];
    unsigned int count = 0u;
    *built = 0;
    CliJson json;
    const unsigned int manifest = EMBED_CALL(cli_toolchains_json_nodes_more.manifest, CliToolchainsJsonNodesMoreCfg,
                                             .json_out = &json, .nodes_more = 0u, .text_more = 0ULL);
    for (unsigned int one = 0u; one < 2u; one += 1u)
    {
        for (unsigned int at = 0u; (EMBED_CALL(cli_json_tree_array_index.json_item, CliJsonTreeArrayIndexCfg,
                                               .json_read = &json, .array = manifest, .index = at) != CLI_JSON_NONE) &&
                                   (count < CLI_DEBUG_NAMED);
             at += 1u)
        {
            const unsigned int tool = EMBED_CALL(cli_json_tree_array_index.json_item, CliJsonTreeArrayIndexCfg,
                                                 .json_read = &json, .array = manifest, .index = at);
            const unsigned int words =
                EMBED_CALL(cli_json_tree_object.json_member, CliJsonTreeObjectCfg, .json_read = &json,
                           .object = EMBED_CALL(cli_json_tree_object.json_member, CliJsonTreeObjectCfg,
                                                .json_read = &json, .object = tool, .name = "builds"),
                           .name = keys[one]);
            if (words != CLI_JSON_NONE)
            {
                named[count] = tool;
                words_of[count] = words;
                count += 1u;
            }
        }
    }
    if (count == 0u)
    {
        EMBED_CALL(find_release, DebugFindCtx, .folders = folders_found, .manifest = &json);
        return 1;
    }
    EMBED_CALL(find_ahead_first, DebugFindCtx, .json = &json, .named_out = named, .words = words_of, .count = count,
               .ahead = args->ahead);
    unsigned int folders = 0u;
    folders_found = cli_toolchains_path_allocated(&folders, g_cli_debug_owner);
    unsigned int chosen = count;
    char compiler[CLI_PATH_MAX_LEN];
    {
        unsigned int at = 0u;
        while ((at < count) && (chosen == count))
        {
            EMBED_CALL(cli_toolchains_json.find, CliToolchainsJsonCfg, .json = &json, .tool = named[at],
                       .path_callback = (const char (*)[CLI_PATH_MAX_LEN])folders_found, .count = folders,
                       .found = &found_tool);
            if (found_tool.has_program)
            {
                chosen = at;
                memor.cpy(&(MemoriaCfg){
                    .dst = compiler,
                    .src = found_tool.program,
                    .bytes = cellul.len(&(CatenaFinitaCfg){.src = found_tool.program, .cap = CLI_POOL_BYTES}) + 1u});
            }
            at += 1u;
        }
    }
    if (chosen == count)
    {
        char tools[CLI_PATH_MAX_LEN];
        VerbaLinea tools_line = {tools, sizeof(tools), 0ULL};
        EMBED_CALL(find_names_join, DebugFindCtx, .json = &json, .named = named, .count = count, .out = &tools_line);
        (void)mmgr_line_finish(&tools_line);
        EMBED_CALL(find_release, DebugFindCtx, .folders = folders_found, .manifest = &json);
        cli_message_put(&(CliMessageCfg){.id = "toolchains.compiler-not-found",
                                         .out = args->err_msg,
                                         .names = (const char *const[]){"tools"},
                                         .values = (const char *const[]){tools},
                                         .count = 1u});
        return 0;
    }
    char out_folder[CLI_PATH_MAX_LEN];
    char build_folder[CLI_PATH_MAX_LEN];
    EMBED_CALL(cli_root_internal.full, CliRootCtx, .root = args->root, .relative = "build", .joined = build_folder);
    EMBED_CALL(cli_root_internal.full, CliRootCtx, .root = build_folder, .relative = "debug", .joined = out_folder);
    if (!EMBED_CALL(query_folder_context_internal.folder_init, QueryFolderContextCtx, .folder = out_folder))
    {
        EMBED_CALL(find_release, DebugFindCtx, .folders = folders_found, .manifest = &json);
        mmgr_line_put(args->err_msg, cli_message("debug-find.build-debug-cannot-make"));
        return 0;
    }
    char out[CLI_PATH_MAX_LEN];
    // the stem's own extension, where it has one, gives way to the ending a program's name takes on this system
    if (g_cli_system_facts.program_end[0] != '\0')
    {
        char *const dot =
            EMBED_CALL(cli_text_byte.last, CliTextByteCfg, .text = stem,
                       .length_value = cellul.len(&(CatenaFinitaCfg){.src = stem, .cap = CLI_POOL_BYTES}), .byte = '.');
        if ((dot != NULL) && (dot != stem))
        {
            *dot = '\0';
        }
        VerbaLinea exe = {stem + cellul.len(&(CatenaFinitaCfg){.src = stem, .cap = CLI_POOL_BYTES}),
                          CLI_PATH_MAX_LEN - cellul.len(&(CatenaFinitaCfg){.src = stem, .cap = CLI_POOL_BYTES}), 0ULL};
        mmgr_line_put(&exe, g_cli_system_facts.program_end);
        mmgr_line_finish(&exe);
    }
    EMBED_CALL(cli_root_internal.full, CliRootCtx, .root = out_folder, .relative = stem, .joined = out);
    // the build's words, a cell of this call
    CliWords *const build_words = g_platform_guard->temporary_buf_alloc(sizeof(*build_words), g_cli_debug_owner);
    if (build_words == NULL)
    {
        EMBED_CALL(find_release, DebugFindCtx, .folders = folders_found, .manifest = &json);
        mmgr_line_put(args->err_msg, cli_message("debug-find.cell-words-build-read"));
        return 0;
    }
    build_words->count = 0u;
    build_words->used = 0u;
    build_words->full = 0;
    const int filled = EMBED_CALL(find_build_words, DebugFindCtx, .json = &json, .named_value = named[chosen],
                                  .words_node = words_of[chosen], .path = path, .out_text = out, .program = compiler,
                                  .words_words_pointer = build_words, .err_msg = args->err_msg);
    EMBED_CALL(find_release, DebugFindCtx, .folders = folders_found, .manifest = &json);
    if (filled && (build_words->count == 0u))
    {
        mmgr_line_put(args->err_msg, cli_message("debug-find.build-no-program"));
    }
    if (!filled || (build_words->count == 0u))
    {
        g_platform_guard->persistent_buf_release(build_words, g_cli_debug_owner);
        return 0;
    }
    char run_path[CLI_PATH_TEXT];
    EMBED_CALL(cli_toolchains_count_path.run_path, CliToolchainsCountPathCfg, .path = run_path,
               .size = sizeof(run_path));
    const PlatformSetting settings[1] = {{"PATH", run_path}};
    char why[CLI_ERR_MSG_MAX_LEN];
    VerbaLinea err_buf = {why, sizeof(why), 0ULL};
    CliRunResult *const run_result = cli_run_result_alloc();
    const int run_result_well =
        EMBED_CALL(cli_words_internal.run_result_within, CliWordsCtx, .words = build_words->word_text,
                   .folder = args->root, .settings = settings, .count = 1u, .input = NULL, .length = 0ULL,
                   .milliseconds_u64 = CLI_DEBUG_BUILDING, .run_result = run_result, .err_msg = &err_buf);
    if (!run_result_well)
    {
        mmgr_line_put(args->err_msg, build_words->word_text[0]);
        mmgr_line_put(args->err_msg, ": ");
        mmgr_line_put_n(args->err_msg, err_buf.out, err_buf.at);
    }
    if (run_result_well && run_result->stopped)
    {
        mmgr_line_put(args->err_msg, cli_message("debug-find.build-took-longer-than"));
    }
    else if (run_result_well && (run_result->code != 0LL))
    {
        unsigned long long length = 0ULL;
        mmgr_line_put(args->err_msg, cli_message("debug-find.build-debugging-failed"));
        // its errors, then its output, trimmed at both ends
        const unsigned long long start = args->err_msg->at;
        EMBED_CALL(cli_json_tree_length_out.lossy, CliJsonTreeLengthOutCfg, .out = args->err_msg,
                   .text_bytes = (const unsigned char *)run_result->err, .length = run_result->err_size);
        EMBED_CALL(cli_json_tree_length_out.lossy, CliJsonTreeLengthOutCfg, .out = args->err_msg,
                   .text_bytes = (const unsigned char *)run_result->out, .length = run_result->out_size);
        while ((args->err_msg->at > start) &&
               (cellul.chr(&(CatenaFinitaCfg){.src = " \t\r\n\f\v",
                                              .cap = CLI_POOL_BYTES,
                                              .byte = args->err_msg->out[args->err_msg->at - 1ULL]}) != NULL))
        {
            args->err_msg->at -= 1ULL;
        }
        while ((start + length < args->err_msg->at) &&
               (cellul.chr(&(CatenaFinitaCfg){
                    .src = " \t\r\n\f\v", .cap = CLI_POOL_BYTES, .byte = args->err_msg->out[start + length]}) != NULL))
        {
            length += 1ULL;
        }
        memor.move_down(&(MemoriaCfg){.dst = args->err_msg->out + start,
                                      .src = args->err_msg->out + start + length,
                                      .bytes = args->err_msg->at - start - length});
        args->err_msg->at -= length;
    }
    const int done = run_result_well && !run_result->stopped && (run_result->code == 0LL);
    EMBED_CALL(cli_words_internal.run_result_free, CliWordsCtx, .run_result = run_result);
    g_platform_guard->persistent_buf_release(build_words, g_cli_debug_owner);
    if (done)
    {
        memor.cpy(&(MemoriaCfg){.dst = args->program,
                                .src = out,
                                .bytes = cellul.len(&(CatenaFinitaCfg){.src = out, .cap = CLI_POOL_BYTES}) + 1u});
        *built = 1;
    }
    return done;
}
