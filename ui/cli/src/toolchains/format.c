// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// format.c: a file's language by the plugins, the toolchain that formats a language, and a text formatted by it
#include "../../../../includes/program/command_line/command_line_base.h"
#include "../../../../includes/program/plugins/plugins.h"
#include "../../../../includes/text/messages/messages.h"
#include "../../../../includes/text/text.h"
#include "ascii_persona_bitorum/ascii_persona_bitorum.h"
#include "embed_types.h"
#include "format_internal.h"

CliFormatWorkState *cli_format_work_taken(void)
{
    CliFormatWorkState *const work = g_platform_guard->temporary_buf_alloc(EMBED_SIZEOF(*work), g_toolchains_owner);
    if (work == EMBED_NULL)
    {
        return EMBED_NULL;
    }
    memor.set(&(MemoriaCfg){.dst = work, .val = 0, .bytes = EMBED_SIZEOF(*work)});
    EMBED_CALL(json_tree_node_node.json_begin, JsonTreeNodeNodeCfg, .json = &work->json,
               .node_json_node_pointer = EMBED_NULL, .nodes_max = 0u, .text_out = EMBED_NULL, .text_max = 0ULL);
    return work;
}

void cli_format_work_given(CliFormatWorkState *work)
{
    g_platform_guard->buf_release(work->json.node, mmgr_owner_of_buf(platform_pool_series(), work->json.node));
    g_platform_guard->buf_release(work->settings, g_toolchains_owner);
    g_platform_guard->buf_release(work, g_toolchains_owner);
}

// A choice of a file's language: the extension in lower case, and the plugin chosen and where it came from
typedef struct
{
    char extension[NAME_MAX_LEN];
    char id[NAME_MAX_LEN];
    int chosen;
} CliLanguageChoice;

typedef struct
{
    const char *one;
    unsigned long long one_length;
    const char *other;
    const char *word_text;
    const char *file;
    const char *edition;
    unsigned long long *used;
    CliFormatWorkState *work;
} FormatCtx;
// whether two texts are the same, ASCII's case aside
EMBED_INLINE int same_case_aside(const FormatCtx *args)
{
    if (args->one_length != cellul.len(&(CatenaFinitaCfg){.src = args->other, .cap = POOL_BYTES}))
    {
        return 0;
    }
    for (unsigned long long at = 0ULL; at < args->one_length; at += 1ULL)
    {
        // Explicit cast reads the byte as its code point
        const char left = (char)ascii.lower(&(AsciiCfg){.byte = (embed_u8)args->one[at]});
        // Explicit cast reads the byte as its code point
        const char right = (char)ascii.lower(&(AsciiCfg){.byte = (embed_u8)args->other[at]});
        if (left != right)
        {
            return 0;
        }
    }
    return 1;
}

static void cli_plugin_each(const EachPluginCfg *args)
{
    // Explicit cast reads the context as the look's choice
    CliLanguageChoice *const choice = (CliLanguageChoice *)args->context;
    // the tree the plugins module keeps for the plugin. The record views the kept tree's cells, and this
    // reader gives none of them back
    const Json json = (args->plugin->json != EMBED_NULL) ? *args->plugin->json : (Json){0};
    const unsigned int root = (args->plugin->json != EMBED_NULL) ? args->plugin->root : JSON_NONE;
    const unsigned int extensions = EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg, .json_read = &json,
                                               .object = root, .name = "extensions");
    int names = 0;
    for (unsigned int at = 0u;
         !names && (EMBED_CALL(json_tree_array_index.json_item, JsonTreeArrayIndexCfg, .json_read = &json,
                               .array = extensions, .index = at) != JSON_NONE);
         at += 1u)
    {
        unsigned long long length = 0ULL;
        const char *const one = EMBED_CALL(json_tree_node_length.json_string, JsonTreeNodeLengthCfg, .json_read = &json,
                                           .node = EMBED_CALL(json_tree_array_index.json_item, JsonTreeArrayIndexCfg,
                                                              .json_read = &json, .array = extensions, .index = at),
                                           .length_pointer = &length);
        names = (one != EMBED_NULL) &&
                EMBED_CALL(same_case_aside, FormatCtx, .one = one, .one_length = length, .other = choice->extension);
    }
    if (names && (!choice->chosen ||
                  (cellul.eq(&(CatenaFinitaCfg){.src = args->plugin->source, .other = "user", .cap = POOL_BYTES}))))
    {
        memor.cpy(
            &(MemoriaCfg){.dst = choice->id,
                          .src = args->plugin->id,
                          .bytes = cellul.len(&(CatenaFinitaCfg){.src = args->plugin->id, .cap = POOL_BYTES}) + 1u});
        choice->chosen = 1;
    }
}

int cli_format_language_get(const CliFormatCfg *args)
{
    const char *name = args->path;
    const unsigned long long name_end =
        EMBED_CALL(text_at_size_classes.back_any, TextAtSizeClassesCfg, .text = args->path,
                   .at = cellul.len(&(CatenaFinitaCfg){.src = args->path, .cap = POOL_BYTES}), .set = "/\\");
    name = (name_end != 0ULL) ? (args->path + name_end) : name;
    const char *const dot =
        EMBED_CALL(text_byte.last, TextByteCfg, .text = name,
                   .length_value = cellul.len(&(CatenaFinitaCfg){.src = name, .cap = POOL_BYTES}), .byte = '.');
    if ((dot == EMBED_NULL) || (dot == name))
    {
        return 0;
    }
    // the extension and the plugin chosen for it, a record of this call
    CliLanguageChoice choice;
    memor.set(&(MemoriaCfg){.dst = &choice, .val = 0, .bytes = EMBED_SIZEOF(choice)});
    (void)EMBED_CALL(text_out_capacity.lowered_into, TextOutCapacityCfg, .out_capacity = choice.extension,
                     .capacity = NAME_MAX_LEN, .text = dot + 1);
    choice.chosen = 0;
    EMBED_CALL(plugins_each_table.each, PluginsEachCfg, .each = cli_plugin_each, .context = &choice);
    const int chosen = choice.chosen;
    if (chosen)
    {
        memor.cpy(&(MemoriaCfg){.dst = args->id,
                                .src = choice.id,
                                .bytes = cellul.len(&(CatenaFinitaCfg){.src = choice.id, .cap = POOL_BYTES}) + 1u});
    }
    return chosen;
}

unsigned int cli_format_tool(const CliFormatLanguageCtx *args)
{
    Json *const json = &args->work->json;
    g_platform_guard->buf_release(json->node, mmgr_owner_of_buf(platform_pool_series(), json->node));
    EMBED_CALL(json_tree_node_node.json_begin, JsonTreeNodeNodeCfg, .json = json, .node_json_node_pointer = EMBED_NULL,
               .nodes_max = 0u, .text_out = EMBED_NULL, .text_max = 0ULL);
    const unsigned int manifest = EMBED_CALL(toolchains_json_nodes_more.manifest, ToolchainsJsonNodesMoreCfg,
                                             .json_out = json, .nodes_more = 0u, .text_more = 0ULL);
    for (unsigned int index = 0u; EMBED_CALL(json_tree_array_index.json_item, JsonTreeArrayIndexCfg, .json_read = json,
                                             .array = manifest, .index = index) != JSON_NONE;
         index += 1u)
    {
        const unsigned int tool = EMBED_CALL(json_tree_array_index.json_item, JsonTreeArrayIndexCfg, .json_read = json,
                                             .array = manifest, .index = index);
        const unsigned int format = EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg, .json_read = json,
                                               .object = tool, .name = "format");
        const unsigned int formats = EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg, .json_read = json,
                                                .object = tool, .name = "formats");
        for (unsigned int at = 0u;
             (format != JSON_NONE) && (EMBED_CALL(json_tree_array_index.json_item, JsonTreeArrayIndexCfg,
                                                  .json_read = json, .array = formats, .index = at) != JSON_NONE);
             at += 1u)
        {
            const char *const one =
                EMBED_CALL(json_tree_node_length.json_string, JsonTreeNodeLengthCfg, .json_read = json,
                           .node = EMBED_CALL(json_tree_array_index.json_item, JsonTreeArrayIndexCfg, .json_read = json,
                                              .array = formats, .index = at),
                           .length_pointer = EMBED_NULL);
            if ((one != EMBED_NULL) &&
                (cellul.eq(&(CatenaFinitaCfg){.src = one, .other = args->language, .cap = POOL_BYTES})))
            {
                return tool;
            }
        }
    }
    command_line_message_put(&(MessageCfg){.id = "format.no-formatter",
                                           .out = args->err_msg,
                                           .names = (const char *const[]){"language"},
                                           .values = (const char *const[]){args->language},
                                           .count = 1u});
    unsigned int written = 0u;
    for (unsigned int index = 0u; EMBED_CALL(json_tree_array_index.json_item, JsonTreeArrayIndexCfg, .json_read = json,
                                             .array = manifest, .index = index) != JSON_NONE;
         index += 1u)
    {
        const unsigned int tool = EMBED_CALL(json_tree_array_index.json_item, JsonTreeArrayIndexCfg, .json_read = json,
                                             .array = manifest, .index = index);
        const char *const name = EMBED_CALL(json_tree_node_length.json_string, JsonTreeNodeLengthCfg, .json_read = json,
                                            .node = EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg,
                                                               .json_read = json, .object = tool, .name = "name"),
                                            .length_pointer = EMBED_NULL);
        if ((EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg, .json_read = json, .object = tool,
                        .name = "format") != JSON_NONE) &&
            (name != EMBED_NULL))
        {
            mmgr_line_put(args->err_msg, (written != 0u) ? ", " : "");
            mmgr_line_put(args->err_msg, name);
            written += 1u;
        }
    }
    return JSON_NONE;
}

// cli_format_program_get, working in `work`
static int cli_format_program_get_with(const CliFormatLanguageCfg *args, CliFormatWorkState *work)
{
    char why[NAME_MAX_LEN * 4u];
    VerbaLinea unknown = {why, EMBED_SIZEOF(why), 0ULL};
    const unsigned int tool = EMBED_CALL(cli_format_language_internal.tool, CliFormatLanguageCtx, .work = work,
                                         .language = args->language, .err_msg = &unknown);
    const char *const named =
        (tool != JSON_NONE)
            ? EMBED_CALL(
                  json_tree_node_length.json_string, JsonTreeNodeLengthCfg, .json_read = &work->json,
                  .node = EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg, .json_read = &work->json,
                                     .object = EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg,
                                                          .json_read = &work->json, .object = tool, .name = "format"),
                                     .name = "program"),
                  .length_pointer = EMBED_NULL)
            : EMBED_NULL;
    // the reader's own file adds tools, and a program past the caller's room names no formatter
    const unsigned long long length =
        (named != EMBED_NULL) ? cellul.len(&(CatenaFinitaCfg){.src = named, .cap = NAME_MAX_LEN}) : NAME_MAX_LEN;
    const int fits = length < NAME_MAX_LEN;
    if (fits)
    {
        memor.cpy(&(MemoriaCfg){.dst = args->program, .src = named, .bytes = length + 1u});
    }
    g_platform_guard->buf_release(work->json.node, mmgr_owner_of_buf(platform_pool_series(), work->json.node));
    EMBED_CALL(json_tree_node_node.json_begin, JsonTreeNodeNodeCfg, .json = (&work->json),
               .node_json_node_pointer = EMBED_NULL, .nodes_max = 0u, .text_out = EMBED_NULL, .text_max = 0ULL);
    g_platform_guard->buf_release(work->settings, g_toolchains_owner);
    work->settings = EMBED_NULL;
    work->settings_size = 0ULL;
    return fits;
}

int cli_format_program_get(const CliFormatLanguageCfg *args)
{
    CliFormatWorkState *const work = cli_format_work_taken();
    if (work == EMBED_NULL)
    {
        return 0;
    }
    const int done = cli_format_program_get_with(args, work);
    cli_format_work_given(work);
    return done;
}

void cli_format_edition_get(const CliFormatCtx *args)
{
    static const char *const s_names[1] = {"Cargo.toml"};
    memor.cpy(&(MemoriaCfg){.dst = args->edition,
                            .src = "2021",
                            .bytes = cellul.len(&(CatenaFinitaCfg){.src = "2021", .cap = POOL_BYTES}) + 1u});
    if (!EMBED_CALL(cli_format_path_internal.nearest, CliFormatPathCtx, .work = args->work, .path = args->path,
                    .names = s_names, .count = 1u))
    {
        return;
    }
    for (const char *line = args->work->settings; line[0] != '\0';)
    {
        const char *end = cellul.chr(&(CatenaFinitaCfg){.src = line, .cap = POOL_BYTES, .byte = '\n'});
        end = (end != EMBED_NULL) ? end : (line + cellul.len(&(CatenaFinitaCfg){.src = line, .cap = POOL_BYTES}));
        const char *at = line;
        line = (end[0] == '\n') ? (end + 1) : end;
        at += EMBED_CALL(text_at_size_classes.end_any, TextAtSizeClassesCfg, .text = at, .at = 0ULL,
                         .size = (unsigned long long)(end - at), .set = " \t");
        if (((end - at) < 7) || (memor.cmp(&(MemoriaCfg){.src = at, .other = "edition", .bytes = 7u}) != 0))
        {
            continue;
        }
        at += 7;
        at += EMBED_CALL(text_at_size_classes.end_any, TextAtSizeClassesCfg, .text = at, .at = 0ULL,
                         .size = (unsigned long long)(end - at), .set = " \t");
        if ((at >= end) || (at[0] != '='))
        {
            continue;
        }
        at += 1;
        const char *stop = end;
        at += EMBED_CALL(text_at_size_classes.end_any, TextAtSizeClassesCfg, .text = at, .at = 0ULL,
                         .size = (unsigned long long)(stop - at), .set = "  \t\n\v\f\r\"");
        stop = at + EMBED_CALL(text_at_size_classes.back_end, TextAtSizeClassesCfg, .text = at,
                               .at = (unsigned long long)(stop - at), .set = "  \t\n\v\f\r\"");
        // the edition lies between its quotes, its end at or past its start
        const unsigned long long length = (unsigned long long)(stop - at);
        if (length < NAME_MAX_LEN)
        {
            memor.cpy(&(MemoriaCfg){.dst = args->edition, .src = at, .bytes = length});
            args->edition[length] = '\0';
        }
        return;
    }
}

// a formatter's word with `{file}` and `{edition}` written in, put after the words: its start, or EMBED_NULL where they
// are full
EMBED_INLINE const char *cli_word_fill(const FormatCtx *args)
{
    unsigned long long *used = args->used;
    char *const start = args->work->words + *used;
    VerbaLinea line = {start, WORDS_TEXT - *used, 0ULL};
    const unsigned long long whole = cellul.len(&(CatenaFinitaCfg){.src = args->word_text, .cap = POOL_BYTES});
    for (unsigned long long at = 0ULL; at < whole;)
    {
        const unsigned long long stop = EMBED_CALL(text_at_size_classes.to_any, TextAtSizeClassesCfg,
                                                   .text = args->word_text, .at = at, .size = whole, .set = "{");
        mmgr_line_put_n(&line, args->word_text + at, (embed_word)(stop - at));
        at = stop;
        if (stop == whole)
        {
            break;
        }
        if (cellul.starts(&(CatenaFinitaCfg){.src = args->word_text + stop, .other = "{file}", .cap = POOL_BYTES}))
        {
            mmgr_line_put(&line, args->file);
            at += 6ULL;
        }
        else if (cellul.starts(
                     &(CatenaFinitaCfg){.src = args->word_text + stop, .other = "{edition}", .cap = POOL_BYTES}))
        {
            mmgr_line_put(&line, args->edition);
            at += 9ULL;
        }
        else
        {
            mmgr_line_ch(&line, '{');
            at += 1ULL;
        }
    }
    mmgr_line_finish(&line);
    if (!mmgr_line_ok(&line))
    {
        return EMBED_NULL;
    }
    *used += line.at + 1ULL;
    return start;
}

// cli_format, working in `work`
static int cli_format_with(const CliFormatPathCfg *args, CliFormatWorkState *work)
{
    const Json *const json = &work->json;
    const unsigned int tool = EMBED_CALL(cli_format_language_internal.tool, CliFormatLanguageCtx, .work = work,
                                         .language = args->language, .err_msg = args->err_msg);
    if (tool == JSON_NONE)
    {
        g_platform_guard->buf_release(work->json.node, mmgr_owner_of_buf(platform_pool_series(), work->json.node));
        EMBED_CALL(json_tree_node_node.json_begin, JsonTreeNodeNodeCfg, .json = (&work->json),
                   .node_json_node_pointer = EMBED_NULL, .nodes_max = 0u, .text_out = EMBED_NULL, .text_max = 0ULL);
        g_platform_guard->buf_release(work->settings, g_toolchains_owner);
        work->settings = EMBED_NULL;
        work->settings_size = 0ULL;
        return 0;
    }
    const unsigned int format = EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg, .json_read = json,
                                           .object = tool, .name = "format");
    const char *const named = EMBED_CALL(json_tree_node_length.json_string, JsonTreeNodeLengthCfg, .json_read = json,
                                         .node = EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg,
                                                            .json_read = json, .object = format, .name = "program"),
                                         .length_pointer = EMBED_NULL);
    const char *const tool_name =
        EMBED_CALL(json_tree_node_length.json_string, JsonTreeNodeLengthCfg, .json_read = json,
                   .node = EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg, .json_read = json,
                                      .object = tool, .name = "name"),
                   .length_pointer = EMBED_NULL);
    const char *const program_name = (named != EMBED_NULL) ? named : "";
    unsigned int count = 0u;
    char (*const folders)[PATH_MAX_LEN] = toolchains_path_allocated(&count, g_toolchains_owner);
    EMBED_CALL(toolchains_json.find, ToolchainsJsonCfg, .json = json, .tool = tool,
               .path_callback = (const char (*)[PATH_MAX_LEN])folders, .count = count, .found = &work->found);
    g_platform_guard->buf_release(folders, g_toolchains_owner);
    char program[PATH_MAX_LEN];
    const char *const names[1] = {program_name};
    if ((work->found.folder[0] == '\0') ||
        !EMBED_CALL(toolchains_dir.program_in, ToolchainsDirCfg, .dir = work->found.folder, .names = names, .count = 1u,
                    .path = program))
    {
        command_line_message_put(
            &(MessageCfg){.id = "format.not-found-use-file",
                          .out = args->err_msg,
                          .names = (const char *const[]){"program_name"},
                          .values = (const char *const[]){(tool_name != EMBED_NULL) ? tool_name : program_name},
                          .count = 1u});
        g_platform_guard->buf_release(work->json.node, mmgr_owner_of_buf(platform_pool_series(), work->json.node));
        EMBED_CALL(json_tree_node_node.json_begin, JsonTreeNodeNodeCfg, .json = (&work->json),
                   .node_json_node_pointer = EMBED_NULL, .nodes_max = 0u, .text_out = EMBED_NULL, .text_max = 0ULL);
        g_platform_guard->buf_release(work->settings, g_toolchains_owner);
        work->settings = EMBED_NULL;
        work->settings_size = 0ULL;
        return 0;
    }
    const unsigned int arguments = EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg, .json_read = json,
                                              .object = format, .name = "args");
    char edition[NAME_MAX_LEN] = "";
    for (unsigned int at = 0u; EMBED_CALL(json_tree_array_index.json_item, JsonTreeArrayIndexCfg, .json_read = json,
                                          .array = arguments, .index = at) != JSON_NONE;
         at += 1u)
    {
        const char *const word_text =
            EMBED_CALL(json_tree_node_length.json_string, JsonTreeNodeLengthCfg, .json_read = json,
                       .node = EMBED_CALL(json_tree_array_index.json_item, JsonTreeArrayIndexCfg, .json_read = json,
                                          .array = arguments, .index = at),
                       .length_pointer = EMBED_NULL);
        if ((word_text != EMBED_NULL) &&
            (cellul.find(&(CatenaFinitaCfg){
                 .src = word_text, .cap = POOL_BYTES, .other = "{edition}", .other_cap = POOL_BYTES}) != EMBED_NULL))
        {
            EMBED_CALL(cli_format_internal.edition_get, CliFormatCtx, .work = work, .path = args->path,
                       .edition = edition);
            break;
        }
    }
    const char *words[WORDS_MAX + 2u] = {program};
    unsigned int word_count = 1u;
    unsigned long long used = 0ULL;
    for (unsigned int at = 0u;
         (word_count <= WORDS_MAX) && (EMBED_CALL(json_tree_array_index.json_item, JsonTreeArrayIndexCfg,
                                                  .json_read = json, .array = arguments, .index = at) != JSON_NONE);
         at += 1u)
    {
        const char *const word_text =
            EMBED_CALL(json_tree_node_length.json_string, JsonTreeNodeLengthCfg, .json_read = json,
                       .node = EMBED_CALL(json_tree_array_index.json_item, JsonTreeArrayIndexCfg, .json_read = json,
                                          .array = arguments, .index = at),
                       .length_pointer = EMBED_NULL);
        const char *const filled = (word_text != EMBED_NULL)
                                       ? EMBED_CALL(cli_word_fill, FormatCtx, .work = work, .word_text = word_text,
                                                    .file = args->path, .edition = edition, .used = &used)
                                       : EMBED_NULL;
        if (filled != EMBED_NULL)
        {
            words[word_count] = filled;
            word_count += 1u;
        }
    }
    words[word_count] = EMBED_NULL;
    EMBED_CALL(toolchains_count_path.run_path, ToolchainsCountPathCfg, .path = work->path,
               .size = EMBED_SIZEOF(work->path));
    const PlatformSetting settings[1] = {{"PATH", work->path}};
    char folder[PATH_MAX_LEN];
    const int in_folder =
        EMBED_CALL(path_out_type_internal.path_parent, PathOutTypeCtx, .path = args->path, .out = folder) &&
        EMBED_CALL(query_path_seconds_internal.is_folder, QueryPathSecondsCtx, .path = folder);
    RunResult *const run_result = run_result_alloc();
    char why[NAME_MAX_LEN];
    VerbaLinea unstarted = {why, EMBED_SIZEOF(why), 0ULL};
    const int started = EMBED_CALL(words_internal.run_result_within, WordsCtx, .words = words,
                                   .folder = in_folder ? folder : EMBED_NULL, .settings = settings, .count = 1u,
                                   .input = args->text, .length = args->length, .milliseconds_u64 = CLI_FORMAT_PATIENCE,
                                   .run_result = run_result, .err_msg = &unstarted);
    g_platform_guard->buf_release(work->json.node, mmgr_owner_of_buf(platform_pool_series(), work->json.node));
    EMBED_CALL(json_tree_node_node.json_begin, JsonTreeNodeNodeCfg, .json = (&work->json),
               .node_json_node_pointer = EMBED_NULL, .nodes_max = 0u, .text_out = EMBED_NULL, .text_max = 0ULL);
    g_platform_guard->buf_release(work->settings, g_toolchains_owner);
    work->settings = EMBED_NULL;
    work->settings_size = 0ULL;
    const int formatted = started && !run_result->stopped && (run_result->code == 0LL);
    if (!started)
    {
        mmgr_line_put(args->err_msg, program);
        mmgr_line_put(args->err_msg, ": ");
        mmgr_line_put_n(args->err_msg, why, unstarted.at);
    }
    else if (run_result->stopped)
    {
        command_line_message_put(&(MessageCfg){.id = "format.took-longer-than-30",
                                               .out = args->err_msg,
                                               .names = (const char *const[]){"program_name"},
                                               .values = (const char *const[]){program_name},
                                               .count = 1u});
    }
    else if (!formatted)
    {
        EMBED_CALL(cli_format_err_msg_internal.fail, CliFormatErrMsgCtx, .work = work, .program = program_name,
                   .path = args->path, .run_result = run_result, .err_msg = args->err_msg);
    }
    else if (!EMBED_CALL(cli_format_bytes_internal.utf8, CliFormatBytesCtx, .work = work, .bytes = run_result->out,
                         .size = run_result->out_size))
    {
        command_line_message_put(&(MessageCfg){.id = "format.wrote-text-not-utf",
                                               .out = args->err_msg,
                                               .names = (const char *const[]){"program_name"},
                                               .values = (const char *const[]){program_name},
                                               .count = 1u});
        EMBED_CALL(words_internal.run_result_free, WordsCtx, .run_result = run_result);
        return 0;
    }
    else if (args->raw)
    {
        mmgr_line_put_n(args->out, run_result->out, run_result->out_size);
    }
    else
    {
        EMBED_CALL(json_tree_text_length.json_quote, JsonTreeTextLengthCfg, .out = args->out, .text = run_result->out,
                   .length = run_result->out_size);
    }
    EMBED_CALL(words_internal.run_result_free, WordsCtx, .run_result = run_result);
    return formatted;
}

int cli_format(const CliFormatPathCfg *args)
{
    CliFormatWorkState *const work = cli_format_work_taken();
    if (work == EMBED_NULL)
    {
        return 0;
    }
    const int done = cli_format_with(args, work);
    cli_format_work_given(work);
    return done;
}
