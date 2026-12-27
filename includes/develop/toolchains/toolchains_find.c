// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// toolchains_find.c: each tool found, as the search last found it where nothing that it reads changed since. Also every
// tool written as the window reads it, a tool's version queried, and its install line and page
#include "../../base/callback_cfg/callback_cfg.h"
#include "../../program/machine/report.h"
#include "../../text/messages/messages.h"
#include "../../text/text.h"
#include "ascii_persona_bitorum/ascii_persona_bitorum.h"
#include "embed_types.h"
#include "toolchains_internal.h"

// how long a program can take to report its version before the code stops it, in milliseconds
#define PATIENCE 6000ULL

// the PATH's folders for one call
static char (*s_toolchains_path)[PATH_MAX_LEN];

unsigned int toolchains_find_path(const char (**folders_out)[PATH_MAX_LEN])
{
    unsigned int count = 0u;
    g_platform_guard->buf_release(s_toolchains_path, g_toolchains_owner);
    s_toolchains_path = toolchains_path_allocated(&count, g_toolchains_owner);
    // Explicit cast adds a const to each folder, which no caller writes
    *folders_out = (const char (*)[PATH_MAX_LEN])s_toolchains_path;
    return count;
}

void toolchains_find_release(const ToolchainsJsonCtx *args)
{
    if (args->json != EMBED_NULL)
    {
        g_platform_guard->buf_release(args->json->node, mmgr_owner_of_buf(platform_pool_series(), args->json->node));
        EMBED_CALL(json_tree_node_node.json_begin, JsonTreeNodeNodeCfg, .json = args->json,
                   .node_json_node_pointer = EMBED_NULL, .nodes_max = 0u, .text_out = EMBED_NULL, .text_max = 0ULL);
    }
    g_platform_guard->buf_release(s_toolchains_path, g_toolchains_owner);
    s_toolchains_path = EMBED_NULL;
}

typedef struct
{
    const Json *json;
    unsigned int tool;
    const char *dir;
    Found *found;
    const char *state;
    const char *program;
    VerbaLinea *out;
    const char *text;
    const Found *found_read;
    VerbaLinea *err_msg;
    const char *key;
    int added;
    int (*seen)(const EachTypeCfg *args);
    const void *context_read;
    unsigned long long length;
    unsigned long long *length_out;
    const RunResult *run_result_read;
} ToolchainsFindCtx;
// whether the search passes over the folder for the tool: a part of it is a name that `notIn` lists, case aside
EMBED_INLINE int passed_over(const ToolchainsFindCtx *args)
{
    const Json *json = args->json;
    const unsigned int not_in = EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg, .json_read = json,
                                           .object = args->tool, .name = "notIn");
    for (unsigned int item = EMBED_CALL(json_tree_node_type.json_is, JsonTreeNodeTypeCfg, .json_read = json,
                                        .node = not_in, .type = CFG_JSON_ARRAY)
                                 ? json->node[not_in].first
                                 : JSON_NONE;
         item != JSON_NONE; item = json->node[item].next)
    {
        const char *const name = EMBED_CALL(json_tree_node_length.json_string, JsonTreeNodeLengthCfg, .json_read = json,
                                            .node = item, .length_pointer = EMBED_NULL);
        const unsigned long long length =
            (name != EMBED_NULL) ? cellul.len(&(CatenaFinitaCfg){.src = name, .cap = POOL_BYTES}) : 0ULL;
        const char *part = args->dir;
        while ((name != EMBED_NULL) && (part[0] != '\0'))
        {
            const char *end = part;
            end += EMBED_CALL(text_at_size_classes.to_any, TextAtSizeClassesCfg, .text = end, .at = 0ULL,
                              .size = cellul.len(&(CatenaFinitaCfg){.src = end, .cap = POOL_BYTES}), .set = "/\\");
            if (((unsigned long long)(end - part) == length) &&
                cellul.starts(&(CatenaFinitaCfg){.src = part, .other = name, .cap = length, .ci = 1}))
            {
                return 1;
            }
            part = (end[0] != '\0') ? (end + 1) : end;
        }
    }
    return 0;
}

// whether the folder contains what the tool's `contains` names, where it names one
EMBED_INLINE int dir_has_tool(const ToolchainsFindCtx *args)
{
    const Json *json = args->json;
    const char *const inner =
        EMBED_CALL(json_tree_node_length.json_string, JsonTreeNodeLengthCfg, .json_read = json,
                   .node = EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg, .json_read = json,
                                      .object = args->tool, .name = "contains"),
                   .length_pointer = EMBED_NULL);
    if (inner == EMBED_NULL)
    {
        return 1;
    }
    char path[PATH_MAX_LEN];
    VerbaLinea line = {path, EMBED_SIZEOF(path), 0ULL};
    mmgr_line_put(&line, args->dir);
    mmgr_line_ch(&line, '/');
    mmgr_line_put(&line, inner);
    return (mmgr_line_finish(&line) != 0ULL) &&
           EMBED_CALL(query_path_seconds_internal.is_folder, QueryPathSecondsCtx, .path = path);
}

// the program found set with its state, and its folder
EMBED_INLINE void toolchains_set(const ToolchainsFindCtx *args)
{
    const char *state = args->state;
    args->found->state = state;
    args->found->has_program = 1;
    memor.cpy(&(MemoriaCfg){.dst = args->found->program,
                            .src = args->program,
                            .bytes = cellul.len(&(CatenaFinitaCfg){.src = args->program, .cap = POOL_BYTES}) + 1u});
    memor.cpy(&(MemoriaCfg){.dst = args->found->folder,
                            .src = args->program,
                            .bytes = cellul.len(&(CatenaFinitaCfg){.src = args->program, .cap = POOL_BYTES}) + 1u});
    char *cut = args->found->folder + cellul.len(&(CatenaFinitaCfg){.src = args->found->folder, .cap = POOL_BYTES});
    cut = args->found->folder + EMBED_CALL(text_at_size_classes.back_any, TextAtSizeClassesCfg,
                                           .text = args->found->folder,
                                           .at = (unsigned long long)(cut - args->found->folder), .set = "/\\");
    cut -= (cut > args->found->folder) ? 1 : 0;
    cut[0] = '\0';
}

void toolchains_find(const ToolchainsJsonCfg *args)
{
    const Json *json = args->json;
    unsigned int tool = args->tool;
    const char (*path)[PATH_MAX_LEN] = args->path_callback;
    unsigned int count = args->count;
    Found *found = args->found;
    found->state = "missing";
    found->has_program = 0;
    found->program[0] = '\0';
    found->folder[0] = '\0';
    char program[PATH_MAX_LEN];
    const char *const env = EMBED_CALL(json_tree_node_length.json_string, JsonTreeNodeLengthCfg, .json_read = json,
                                       .node = EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg,
                                                          .json_read = json, .object = tool, .name = "env"),
                                       .length_pointer = EMBED_NULL);
    if ((env != EMBED_NULL) && EMBED_CALL(query_name_value_internal.environment_read, QueryNameValueCtx, .name = env,
                                          .value_out = program, .capacity = EMBED_SIZEOF(program)))
    {
        EMBED_CALL(toolchains_set, ToolchainsFindCtx, .found = found, .state = "env", .program = program);
        return;
    }
    const char *const id = EMBED_CALL(json_tree_node_length.json_string, JsonTreeNodeLengthCfg, .json_read = json,
                                      .node = EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg,
                                                         .json_read = json, .object = tool, .name = "id"),
                                      .length_pointer = EMBED_NULL);
    TreeEnvironment environment;
    if ((id != EMBED_NULL) && (cellul.eq(&(CatenaFinitaCfg){.src = id, .other = "python", .cap = POOL_BYTES})) &&
        EMBED_CALL(toolchains_table.environment, ToolchainsCfg, .environment_out = &environment) &&
        environment.has_python)
    {
        EMBED_CALL(toolchains_set, ToolchainsFindCtx, .found = found, .state = "tree", .program = environment.python);
        return;
    }
    if ((id == EMBED_NULL) || EMBED_CALL(toolchains_id_internal.found_cache, ToolchainsIdCtx, .id = id,
                                         .path_callback = path, .count = count, .found = found))
    {
        return;
    }
    char chosen[PATH_MAX_LEN];
    if (EMBED_CALL(toolchains_id_folder.choose, ToolchainsIdFolderCfg, .id = id, .folder = chosen) &&
        EMBED_CALL(toolchains_json_dir.tool_program_in, ToolchainsJsonDirCfg, .json = json, .tool = tool, .dir = chosen,
                   .path = program))
    {
        EMBED_CALL(toolchains_set, ToolchainsFindCtx, .found = found, .state = "chosen", .program = program);
        EMBED_CALL(toolchains_id_path_internal.found_append, ToolchainsIdPathCtx, .id = id, .path_callback = path,
                   .count = count, .found_read = found);
        return;
    }
    const unsigned int programs = EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg, .json_read = json,
                                             .object = tool, .name = "programs");
    for (unsigned int item = EMBED_CALL(json_tree_node_type.json_is, JsonTreeNodeTypeCfg, .json_read = json,
                                        .node = programs, .type = CFG_JSON_ARRAY)
                                 ? json->node[programs].first
                                 : JSON_NONE;
         item != JSON_NONE; item = json->node[item].next)
    {
        const char *const name = EMBED_CALL(json_tree_node_length.json_string, JsonTreeNodeLengthCfg, .json_read = json,
                                            .node = item, .length_pointer = EMBED_NULL);
        for (unsigned int at = 0u; (name != EMBED_NULL) && (at < count); at += 1u)
        {
            if (!EMBED_CALL(passed_over, ToolchainsFindCtx, .json = json, .tool = tool, .dir = path[at]) &&
                EMBED_CALL(dir_has_tool, ToolchainsFindCtx, .json = json, .tool = tool, .dir = path[at]) &&
                EMBED_CALL(toolchains_dir.program_in, ToolchainsDirCfg, .dir = path[at], .names = &name, .count = 1u,
                           .path = program))
            {
                EMBED_CALL(toolchains_set, ToolchainsFindCtx, .found = found, .state = "path", .program = program);
                EMBED_CALL(toolchains_id_path_internal.found_append, ToolchainsIdPathCtx, .id = id,
                           .path_callback = path, .count = count, .found_read = found);
                return;
            }
        }
    }
    // a tool off the PATH is where the reader chose for it, and nowhere that the code guesses
    EMBED_CALL(toolchains_id_path_internal.found_append, ToolchainsIdPathCtx, .id = id, .path_callback = path,
               .count = count, .found_read = found);
}

// a text written as a JSON string, or null where it is none
EMBED_INLINE void quoted_or_null(const ToolchainsFindCtx *args)
{
    VerbaLinea *out = args->out;
    const char *text = args->text;
    if (text == EMBED_NULL)
    {
        mmgr_line_put(out, "null");
        return;
    }
    EMBED_CALL(json_tree_text_length.json_quote, JsonTreeTextLengthCfg, .out = out, .text = text,
               .length = cellul.len(&(CatenaFinitaCfg){.src = text, .cap = POOL_BYTES}));
}

// what a run wrote, its output then its errors, each ended with a line's end and the whole with a 0. It goes in a
// buffer of 64 KiB, and the code does not take what does not fit
EMBED_INLINE const char *version_output_read(const ToolchainsFindCtx *args)
{
    static char s_output_buf[1u << 16u];
    const char *const texts[2] = {args->run_result_read->out, args->run_result_read->err};
    const unsigned long long sizes[2] = {args->run_result_read->out_size, args->run_result_read->err_size};
    unsigned long long read = 0ULL;
    for (unsigned int stream = 0u; stream < 2u; stream += 1u)
    {
        // two bytes stay free of what the code takes, for the line's end and the 0 after it
        const unsigned long long room =
            ((read + 2ULL) < EMBED_SIZEOF(s_output_buf)) ? (EMBED_SIZEOF(s_output_buf) - read - 2ULL) : 0ULL;
        const unsigned long long taken = (sizes[stream] < room) ? sizes[stream] : room;
        memor.cpy(&(MemoriaCfg){.dst = s_output_buf + read, .src = texts[stream], .bytes = (embed_word)taken});
        read += taken;
        s_output_buf[read] = '\n';
        read += (read + 1ULL < EMBED_SIZEOF(s_output_buf)) ? 1ULL : 0ULL;
    }
    s_output_buf[read] = '\0';
    return s_output_buf;
}

// whether the `length` bytes at `text` hold a dotted number: a digit, a point and a digit
EMBED_INLINE int version_dotted(const ToolchainsFindCtx *args)
{
    for (unsigned long long at = 0ULL; (at + 3ULL) <= args->length; at += 1ULL)
    {
        const char *const three = args->text + at;
        // Explicit cast reads the byte as its code point
        if (ascii.in(&(AsciiCfg){.type = MMGR_ASCII_NUM, .byte = (embed_u8)three[0]}) && (three[1] == '.') &&
            ascii.in(&(AsciiCfg){.type = MMGR_ASCII_NUM, .byte = (embed_u8)three[2]}))
        {
            return 1;
        }
    }
    return 0;
}

// the line of `text` that tells a version: the first that holds a dotted number, else the first not blank. Its white
// either side goes, and its length goes in `length_out`: EMBED_NULL where every line is blank
EMBED_INLINE const char *version_line_pick(const ToolchainsFindCtx *args)
{
    const char *first = EMBED_NULL;
    unsigned long long first_length = 0ULL;
    const char *at = args->text;
    while (at[0] != '\0')
    {
        const char *const end =
            at + EMBED_CALL(text_at_size_classes.to_any, TextAtSizeClassesCfg, .text = at, .at = 0ULL,
                            .size = cellul.len(&(CatenaFinitaCfg){.src = at, .cap = POOL_BYTES}), .set = "\n");
        const char *const from = at + EMBED_CALL(text_at_size_classes.end_any, TextAtSizeClassesCfg, .text = at,
                                                 .at = 0ULL, .size = (unsigned long long)(end - at), .set = TEXT_WHITE);
        const unsigned long long length = EMBED_CALL(text_at_size_classes.back_end, TextAtSizeClassesCfg, .text = from,
                                                     .at = (unsigned long long)(end - from), .set = TEXT_WHITE);
        if (EMBED_CALL(version_dotted, ToolchainsFindCtx, .text = from, .length = length))
        {
            *args->length_out = length;
            return from;
        }
        if ((length > 0ULL) && (first == EMBED_NULL))
        {
            first = from;
            first_length = length;
        }
        at = (end[0] != '\0') ? (end + 1) : end;
    }
    *args->length_out = first_length;
    return first;
}

// the bytes of the first 120 characters of the `length` bytes at `text`, a character whole
EMBED_INLINE unsigned long long version_cut(const ToolchainsFindCtx *args)
{
    unsigned long long cut = 0ULL;
    unsigned int characters = 0u;
    while ((cut < args->length) && (characters < 120u))
    {
        cut += 1ULL;
        while ((cut < args->length) && ((((unsigned char)args->text[cut]) & 0xc0u) == 0x80u))
        {
            cut += 1ULL;
        }
        characters += 1u;
    }
    return cut;
}

// What tool `tool` reports its version is into `out`: the first line it writes with a dotted number, else its first
// line, at max 120 characters. 1, or 0 with why given
static int toolchains_version_get(const ToolchainsFindCtx *args)
{
    const Json *json = args->json;
    VerbaLinea *err_msg = args->err_msg;
    const char *const named = EMBED_CALL(json_tree_node_length.json_string, JsonTreeNodeLengthCfg, .json_read = json,
                                         .node = EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg,
                                                            .json_read = json, .object = args->tool, .name = "name"),
                                         .length_pointer = EMBED_NULL);
    const char *const id = EMBED_CALL(json_tree_node_length.json_string, JsonTreeNodeLengthCfg, .json_read = json,
                                      .node = EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg,
                                                         .json_read = json, .object = args->tool, .name = "id"),
                                      .length_pointer = EMBED_NULL);
    // A tool of the reader's own file can lack a name, as the setup line and the page take it. Its id names it then
    const char *const name = (named != EMBED_NULL) ? named : ((id != EMBED_NULL) ? id : "");
    const unsigned int version = EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg, .json_read = json,
                                            .object = args->tool, .name = "version");
    if (!EMBED_CALL(json_tree_node_type.json_is, JsonTreeNodeTypeCfg, .json_read = json, .node = version,
                    .type = CFG_JSON_ARRAY))
    {
        command_line_message_put(&(MessageCfg){.id = "toolchains-find.does-not-ask",
                                               .out = err_msg,
                                               .names = (const char *const[]){"name"},
                                               .values = (const char *const[]){name},
                                               .count = 1u});
        return 0;
    }
    if (!args->found_read->has_program)
    {
        command_line_message_put(&(MessageCfg){.id = "toolchains-find.not-found",
                                               .out = err_msg,
                                               .names = (const char *const[]){"name"},
                                               .values = (const char *const[]){name},
                                               .count = 1u});
        return 0;
    }
    const char *words[32];
    unsigned int count = 0u;
    words[count] = args->found_read->program;
    count += 1u;
    for (unsigned int item = json->node[version].first; (item != JSON_NONE) && (count < 31u);
         item = json->node[item].next)
    {
        const char *const word_text = EMBED_CALL(json_tree_node_length.json_string, JsonTreeNodeLengthCfg,
                                                 .json_read = json, .node = item, .length_pointer = EMBED_NULL);
        if (word_text != EMBED_NULL)
        {
            words[count] = word_text;
            count += 1u;
        }
    }
    words[count] = EMBED_NULL;
    // The run reads the output and the errors as they come. A command that prints more than a pipe holds thus ends.
    // A wait on its end before any read would block it until the patience ran out. The run ends the command with every
    // process under it as the patience runs out
    RunResult *const run_result = run_result_alloc();
    if (!EMBED_CALL(words_internal.run_result_within, WordsCtx, .words = words, .folder = EMBED_NULL,
                    .settings = EMBED_NULL, .count = 0u, .input = EMBED_NULL, .length = 0ULL,
                    .milliseconds_u64 = PATIENCE, .priority = PLATFORM_PRIORITY_GUEST, .run_result = run_result,
                    .err_msg = err_msg))
    {
        EMBED_CALL(words_internal.run_result_free, WordsCtx, .run_result = run_result);
        return 0;
    }
    if (run_result->stopped)
    {
        EMBED_CALL(words_internal.run_result_free, WordsCtx, .run_result = run_result);
        command_line_message_put(&(MessageCfg){.id = "toolchains-find.did-not-report-version",
                                               .out = err_msg,
                                               .names = (const char *const[]){"name"},
                                               .values = (const char *const[]){name},
                                               .count = 1u});
        return 0;
    }
    const char *const output = EMBED_CALL(version_output_read, ToolchainsFindCtx, .run_result_read = run_result);
    EMBED_CALL(words_internal.run_result_free, WordsCtx, .run_result = run_result);
    unsigned long long length = 0ULL;
    const char *const line = EMBED_CALL(version_line_pick, ToolchainsFindCtx, .text = output, .length_out = &length);
    if (line == EMBED_NULL)
    {
        command_line_message_put(&(MessageCfg){.id = "toolchains-find.printed-nothing",
                                               .out = err_msg,
                                               .names = (const char *const[]){"name"},
                                               .values = (const char *const[]){name},
                                               .count = 1u});
        return 0;
    }
    mmgr_line_put_n(args->out, line, EMBED_CALL(version_cut, ToolchainsFindCtx, .text = line, .length = length));
    return 1;
}

int toolchains_version(const ToolchainsIdErrMsgCfg *args)
{
    Json json;
    const unsigned int tool =
        EMBED_CALL(toolchains_json_manifest.tool, ToolchainsJsonManifestCfg, .json_out = &json,
                   .manifest = EMBED_CALL(toolchains_json_nodes_more.manifest, ToolchainsJsonNodesMoreCfg,
                                          .json_out = &json, .nodes_more = 0u, .text_more = 0ULL),
                   .id = args->id, .err_msg = args->err_msg);
    int done = 0;
    if (tool != JSON_NONE)
    {
        Found found;
        const char (*folders)[PATH_MAX_LEN] = EMBED_NULL;
        const unsigned int count = toolchains_find_path(&folders);
        EMBED_CALL(toolchains_json.find, ToolchainsJsonCfg, .json = &json, .tool = tool, .path_callback = folders,
                   .count = count, .found = &found);
        done = EMBED_CALL(toolchains_version_get, ToolchainsFindCtx, .json = &json, .tool = tool, .found_read = &found,
                          .out = args->out, .err_msg = args->err_msg);
    }
    EMBED_CALL(toolchains_json_internal.find_release, ToolchainsJsonCtx, .json = &json);
    return done;
}

int toolchains_found_folder(const ToolchainsIdFolderCfg *args)
{
    char why_text[PATH_MAX_LEN];
    VerbaLinea why = mmgr_line_over(why_text, EMBED_SIZEOF(why_text));
    Json json;
    const unsigned int tool =
        EMBED_CALL(toolchains_json_manifest.tool, ToolchainsJsonManifestCfg, .json_out = &json,
                   .manifest = EMBED_CALL(toolchains_json_nodes_more.manifest, ToolchainsJsonNodesMoreCfg,
                                          .json_out = &json, .nodes_more = 0u, .text_more = 0ULL),
                   .id = args->id, .err_msg = &why);
    int done = 0;
    if (tool != JSON_NONE)
    {
        Found found;
        const char (*folders)[PATH_MAX_LEN] = EMBED_NULL;
        const unsigned int count = toolchains_find_path(&folders);
        EMBED_CALL(toolchains_json.find, ToolchainsJsonCfg, .json = &json, .tool = tool, .path_callback = folders,
                   .count = count, .found = &found);
        done = found.has_program;
        if (done)
        {
            memor.cpy(
                &(MemoriaCfg){.dst = args->folder,
                              .src = found.folder,
                              .bytes = cellul.len(&(CatenaFinitaCfg){.src = found.folder, .cap = PATH_MAX_LEN}) + 1u});
        }
    }
    EMBED_CALL(toolchains_json_internal.find_release, ToolchainsJsonCtx, .json = &json);
    return done;
}

int toolchains_where(const ToolchainsIdProgramCfg *args)
{
    Json json;
    const unsigned int tool =
        EMBED_CALL(toolchains_json_manifest.tool, ToolchainsJsonManifestCfg, .json_out = &json,
                   .manifest = EMBED_CALL(toolchains_json_nodes_more.manifest, ToolchainsJsonNodesMoreCfg,
                                          .json_out = &json, .nodes_more = 0u, .text_more = 0ULL),
                   .id = args->id, .err_msg = args->err_msg);
    int done = 0;
    if (tool != JSON_NONE)
    {
        Found found;
        const char (*folders)[PATH_MAX_LEN] = EMBED_NULL;
        const unsigned int count = toolchains_find_path(&folders);
        EMBED_CALL(toolchains_json.find, ToolchainsJsonCfg, .json = &json, .tool = tool, .path_callback = folders,
                   .count = count, .found = &found);
        // a program beside the one found is in the same folder, as a toolkit puts its programs together
        char beside[PATH_MAX_LEN];
        const char *const program = (args->program == EMBED_NULL) ? found.program : beside;
        done = found.has_program &&
               ((args->program == EMBED_NULL) ||
                EMBED_CALL(toolchains_dir.program_in, ToolchainsDirCfg, .dir = found.folder, .found = found.program,
                           .names = &args->program, .count = 1u, .path = beside));
        if (done)
        {
            mmgr_line_put(args->out, program);
        }
        else
        {
            command_line_message_put(&(MessageCfg){
                .id = "toolchains-find.no-found-give-folder",
                .out = args->err_msg,
                .names = (const char *const[]){"id", "id2"},
                .values = (const char *const[]){(args->program != EMBED_NULL) ? args->program : args->id, args->id},
                .count = 2u});
        }
    }
    EMBED_CALL(toolchains_json_internal.find_release, ToolchainsJsonCtx, .json = &json);
    return done;
}

// a member of a tool written: its text, or its list of texts, or null
EMBED_INLINE void member_write(const ToolchainsFindCtx *args)
{
    const Json *json = args->json;
    VerbaLinea *out = args->out;
    const unsigned int value = EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg, .json_read = json,
                                          .object = args->tool, .name = args->key);
    if (EMBED_CALL(json_tree_node_type.json_is, JsonTreeNodeTypeCfg, .json_read = json, .node = value,
                   .type = CFG_JSON_ARRAY))
    {
        EMBED_CALL(json_tree_node_out.json_write, JsonTreeNodeOutCfg, .json_read = json, .node = value, .out = out,
                   .indent = 0u, .sorted = 0);
        return;
    }
    EMBED_CALL(quoted_or_null, ToolchainsFindCtx, .out = out,
               .text = EMBED_CALL(json_tree_node_length.json_string, JsonTreeNodeLengthCfg, .json_read = json,
                                  .node = value, .length_pointer = EMBED_NULL));
}

// a tool's id, name, group and system, each quoted, empty where it gives none. Then its programs and its formats, an
// empty list where it gives none, written into `out`
EMBED_INLINE void tool_names_write(const ToolchainsFindCtx *args)
{
    const Json *const json = args->json;
    static const char *const s_keys[4] = {"id", "name", "group", "for"};
    for (unsigned int key = 0u; key < 4u; key += 1u)
    {
        mmgr_line_put(args->out, (key != 0u) ? ",\"" : "\"");
        mmgr_line_put(args->out, s_keys[key]);
        mmgr_line_put(args->out, "\":");
        const char *const text =
            EMBED_CALL(json_tree_node_length.json_string, JsonTreeNodeLengthCfg, .json_read = json,
                       .node = EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg, .json_read = json,
                                          .object = args->tool, .name = s_keys[key]),
                       .length_pointer = EMBED_NULL);
        EMBED_CALL(quoted_or_null, ToolchainsFindCtx, .out = args->out, .text = (text != EMBED_NULL) ? text : "");
    }
    mmgr_line_put(args->out, ",\"programs\":");
    EMBED_CALL(member_write, ToolchainsFindCtx, .json = json, .tool = args->tool, .key = "programs", .out = args->out);
    mmgr_line_put(args->out, ",\"formats\":");
    const unsigned int formats = EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg, .json_read = json,
                                            .object = args->tool, .name = "formats");
    if (EMBED_CALL(json_tree_node_type.json_is, JsonTreeNodeTypeCfg, .json_read = json, .node = formats,
                   .type = CFG_JSON_ARRAY))
    {
        EMBED_CALL(json_tree_node_out.json_write, JsonTreeNodeOutCfg, .json_read = json, .node = formats,
                   .out = args->out, .indent = 0u, .sorted = 0);
    }
    else
    {
        mmgr_line_put(args->out, "[]");
    }
}

// whether a tool is in use: its manifest marks it `needed`, `added` holds it in the tree, or `seen` answers for one of
// the types it `uses`
EMBED_INLINE int toolchains_tool_used(const ToolchainsFindCtx *args)
{
    const Json *const json = args->json;
    if (args->added || EMBED_CALL(json_tree_node_type.json_is, JsonTreeNodeTypeCfg, .json_read = json,
                                  .node = EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg, .json_read = json,
                                                     .object = args->tool, .name = "needed"),
                                  .type = CFG_JSON_TRUE))
    {
        return 1;
    }
    const unsigned int uses = EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg, .json_read = json,
                                         .object = args->tool, .name = "uses");
    if ((args->seen == EMBED_NULL) || !EMBED_CALL(json_tree_node_type.json_is, JsonTreeNodeTypeCfg, .json_read = json,
                                                  .node = uses, .type = CFG_JSON_ARRAY))
    {
        return 0;
    }
    for (unsigned int use = json->node[uses].first; use != JSON_NONE; use = json->node[use].next)
    {
        const char *const type = EMBED_CALL(json_tree_node_length.json_string, JsonTreeNodeLengthCfg, .json_read = json,
                                            .node = use, .length_pointer = EMBED_NULL);
        if ((type != EMBED_NULL) && EMBED_CALL(args->seen, EachTypeCfg, .context = args->context_read,
                                               .type = (type[0] == '*') ? (type + 1) : type))
        {
            return 1;
        }
    }
    return 0;
}

// whether a tool's manifest lists its version command
EMBED_INLINE int tool_versioned(const ToolchainsFindCtx *args)
{
    return EMBED_CALL(json_tree_node_type.json_is, JsonTreeNodeTypeCfg, .json_read = args->json,
                      .node = EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg, .json_read = args->json,
                                         .object = args->tool, .name = "version"),
                      .type = CFG_JSON_ARRAY);
}

// a tool's setup, versioned, needed, added and used marks written into `out`. The text `text` is the tool's id,
// EMBED_NULL where it gives none, and the code sets `added` from it
EMBED_INLINE void tool_flags_write(const ToolchainsFindCtx *args)
{
    const Json *const json = args->json;
    mmgr_line_put(args->out,
                  (EMBED_CALL(toolchains_json_map.for_system, ToolchainsJsonMapCfg, .json = json,
                              .map = EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg, .json_read = json,
                                                .object = args->tool, .name = "setup")) != JSON_NONE)
                      ? ",\"setup\":true"
                      : ",\"setup\":false");
    mmgr_line_put(args->out, EMBED_CALL(tool_versioned, ToolchainsFindCtx, .json = json, .tool = args->tool)
                                 ? ",\"versioned\":true"
                                 : ",\"versioned\":false");
    mmgr_line_put(args->out, EMBED_CALL(json_tree_node_type.json_is, JsonTreeNodeTypeCfg, .json_read = json,
                                        .node = EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg,
                                                           .json_read = json, .object = args->tool, .name = "needed"),
                                        .type = CFG_JSON_TRUE)
                                 ? ",\"needed\":true"
                                 : ",\"needed\":false");
    const int added =
        (args->text != EMBED_NULL) && EMBED_CALL(toolchains_id_folder.add, ToolchainsIdFolderCfg, .id = args->text);
    mmgr_line_put(args->out, added ? ",\"added\":true" : ",\"added\":false");
    mmgr_line_put(args->out, EMBED_CALL(toolchains_tool_used, ToolchainsFindCtx, .json = json, .tool = args->tool,
                                        .added = added, .seen = args->seen, .context_read = args->context_read)
                                 ? ",\"used\":true"
                                 : ",\"used\":false");
}

// the version that a found tool's version command prints, written into `out` as its "version" key. The code writes
// nothing where the manifest lists no version command, the search finds no program, or the command fails
EMBED_INLINE void tool_version_write(const ToolchainsFindCtx *args)
{
    if (!args->found_read->has_program ||
        !EMBED_CALL(tool_versioned, ToolchainsFindCtx, .json = args->json, .tool = args->tool))
    {
        return;
    }
    char line[512];
    char err_buf[PATH_MAX_LEN];
    VerbaLinea version_line = {line, EMBED_SIZEOF(line), 0ULL};
    VerbaLinea err_msg = {err_buf, EMBED_SIZEOF(err_buf), 0ULL};
    if (EMBED_CALL(toolchains_version_get, ToolchainsFindCtx, .json = args->json, .tool = args->tool,
                   .found_read = args->found_read, .out = &version_line, .err_msg = &err_msg))
    {
        mmgr_line_finish(&version_line);
        mmgr_line_put(args->out, ",\"version\":");
        EMBED_CALL(quoted_or_null, ToolchainsFindCtx, .out = args->out, .text = line);
    }
}

void toolchains_check(const ToolchainsVersionsCfg *args)
{
    VerbaLinea *out = args->out;
    Json json;
    const unsigned int manifest = EMBED_CALL(toolchains_json_nodes_more.manifest, ToolchainsJsonNodesMoreCfg,
                                             .json_out = &json, .nodes_more = 0u, .text_more = 0ULL);
    const char (*folders)[PATH_MAX_LEN] = EMBED_NULL;
    const unsigned int count = toolchains_find_path(&folders);
    toolchains_found_ref();
    mmgr_line_ch(out, '[');
    int first = 1;
    for (unsigned int tool = EMBED_CALL(json_tree_node_type.json_is, JsonTreeNodeTypeCfg, .json_read = &json,
                                        .node = manifest, .type = CFG_JSON_ARRAY)
                                 ? json.node[manifest].first
                                 : JSON_NONE;
         tool != JSON_NONE; tool = json.node[tool].next)
    {
        Found found;
        EMBED_CALL(toolchains_json.find, ToolchainsJsonCfg, .json = &json, .tool = tool, .path_callback = folders,
                   .count = count, .found = &found);
        const char *const id = EMBED_CALL(json_tree_node_length.json_string, JsonTreeNodeLengthCfg, .json_read = &json,
                                          .node = EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg,
                                                             .json_read = &json, .object = tool, .name = "id"),
                                          .length_pointer = EMBED_NULL);
        char chosen[PATH_MAX_LEN];
        const int has_chosen = (id != EMBED_NULL) && EMBED_CALL(toolchains_id_folder.choose, ToolchainsIdFolderCfg,
                                                                .id = id, .folder = chosen);
        const unsigned int install =
            EMBED_CALL(toolchains_json_map.for_system, ToolchainsJsonMapCfg, .json = &json,
                       .map = EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg, .json_read = &json,
                                         .object = tool, .name = "install"));
        mmgr_line_put(out, first ? "{" : ",{");
        first = 0;
        EMBED_CALL(tool_names_write, ToolchainsFindCtx, .json = &json, .tool = tool, .out = out);
        mmgr_line_put(out, ",\"state\":");
        EMBED_CALL(quoted_or_null, ToolchainsFindCtx, .out = out, .text = found.state);
        mmgr_line_put(out, ",\"program\":");
        EMBED_CALL(quoted_or_null, ToolchainsFindCtx, .out = out,
                   .text = found.has_program ? found.program : EMBED_NULL);
        mmgr_line_put(out, ",\"folder\":");
        EMBED_CALL(quoted_or_null, ToolchainsFindCtx, .out = out,
                   .text = found.has_program ? found.folder : EMBED_NULL);
        mmgr_line_put(out, ",\"chosen\":");
        EMBED_CALL(quoted_or_null, ToolchainsFindCtx, .out = out, .text = has_chosen ? chosen : EMBED_NULL);
        mmgr_line_put(out, ",\"install\":");
        EMBED_CALL(quoted_or_null, ToolchainsFindCtx, .out = out,
                   .text = EMBED_CALL(json_tree_node_length.json_string, JsonTreeNodeLengthCfg, .json_read = &json,
                                      .node = install, .length_pointer = EMBED_NULL));
        EMBED_CALL(tool_flags_write, ToolchainsFindCtx, .json = &json, .tool = tool, .out = out, .text = id,
                   .seen = args->seen, .context_read = args->context_read);
        if (args->versions)
        {
            EMBED_CALL(tool_version_write, ToolchainsFindCtx, .json = &json, .tool = tool, .found_read = &found,
                       .out = out);
        }
        mmgr_line_ch(out, '}');
    }
    mmgr_line_ch(out, ']');
    toolchains_found_let();
    EMBED_CALL(toolchains_json_internal.find_release, ToolchainsJsonCtx, .json = &json);
}

int toolchains_setup_line(const ToolchainsIdErrMsgCfg *args)
{
    Json json;
    const unsigned int tool =
        EMBED_CALL(toolchains_json_manifest.tool, ToolchainsJsonManifestCfg, .json_out = &json,
                   .manifest = EMBED_CALL(toolchains_json_nodes_more.manifest, ToolchainsJsonNodesMoreCfg,
                                          .json_out = &json, .nodes_more = 0u, .text_more = 0ULL),
                   .id = args->id, .err_msg = args->err_msg);
    const char *const line =
        (tool != JSON_NONE)
            ? EMBED_CALL(json_tree_node_length.json_string, JsonTreeNodeLengthCfg, .json_read = &json,
                         .node = EMBED_CALL(toolchains_json_map.for_system, ToolchainsJsonMapCfg, .json = &json,
                                            .map = EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg,
                                                              .json_read = &json, .object = tool, .name = "setup")),
                         .length_pointer = EMBED_NULL)
            : EMBED_NULL;
    if ((tool != JSON_NONE) && (line == EMBED_NULL))
    {
        const char *const name =
            EMBED_CALL(json_tree_node_length.json_string, JsonTreeNodeLengthCfg, .json_read = &json,
                       .node = EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg, .json_read = &json,
                                          .object = tool, .name = "name"),
                       .length_pointer = EMBED_NULL);
        command_line_message_put(
            &(MessageCfg){.id = "toolchains-find.no-way-install",
                          .out = args->err_msg,
                          .names = (const char *const[]){"id", "toolchains_system"},
                          .values = (const char *const[]){(name != EMBED_NULL) ? name : args->id, toolchains_system()},
                          .count = 2u});
    }
    if (line != EMBED_NULL)
    {
        mmgr_line_put(args->out, line);
    }
    EMBED_CALL(toolchains_json_internal.find_release, ToolchainsJsonCtx, .json = &json);
    return line != EMBED_NULL;
}

int toolchains_open_install(const ToolchainsIdErrMsgCfg *args)
{
    Json json;
    char url[PATH_MAX_LEN];
    const unsigned int tool =
        EMBED_CALL(toolchains_json_manifest.tool, ToolchainsJsonManifestCfg, .json_out = &json,
                   .manifest = EMBED_CALL(toolchains_json_nodes_more.manifest, ToolchainsJsonNodesMoreCfg,
                                          .json_out = &json, .nodes_more = 0u, .text_more = 0ULL),
                   .id = args->id, .err_msg = args->err_msg);
    const char *const page =
        (tool != JSON_NONE)
            ? EMBED_CALL(json_tree_node_length.json_string, JsonTreeNodeLengthCfg, .json_read = &json,
                         .node = EMBED_CALL(toolchains_json_map.for_system, ToolchainsJsonMapCfg, .json = &json,
                                            .map = EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg,
                                                              .json_read = &json, .object = tool, .name = "install")),
                         .length_pointer = EMBED_NULL)
            : EMBED_NULL;
    if ((tool != JSON_NONE) && (page == EMBED_NULL))
    {
        const char *const name =
            EMBED_CALL(json_tree_node_length.json_string, JsonTreeNodeLengthCfg, .json_read = &json,
                       .node = EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg, .json_read = &json,
                                          .object = tool, .name = "name"),
                       .length_pointer = EMBED_NULL);
        command_line_message_put(
            &(MessageCfg){.id = "toolchains-find.no-install-page",
                          .out = args->err_msg,
                          .names = (const char *const[]){"id", "toolchains_system"},
                          .values = (const char *const[]){(name != EMBED_NULL) ? name : args->id, toolchains_system()},
                          .count = 2u});
    }
    // a page cut short would open another page
    const int fits = (page != EMBED_NULL) &&
                     (cellul.len(&(CatenaFinitaCfg){.src = page, .cap = EMBED_SIZEOF(url)}) < EMBED_SIZEOF(url));
    (void)cellul.copy(&(CatenaFinitaCfg){.dst = url, .src = fits ? page : "", .cap = EMBED_SIZEOF(url)});
    EMBED_CALL(toolchains_json_internal.find_release, ToolchainsJsonCtx, .json = &json);
    if (page == EMBED_NULL)
    {
        return 0;
    }
    if (!fits)
    {
        command_line_message_put(&(MessageCfg){.id = "toolchains-find.install-page-too-long",
                                               .out = args->err_msg,
                                               .names = (const char *const[]){"id"},
                                               .values = (const char *const[]){args->id},
                                               .count = 1u});
        return 0;
    }
    if (!cellul.starts(&(CatenaFinitaCfg){.src = url, .other = "https://", .cap = POOL_BYTES}))
    {
        command_line_message_put(&(MessageCfg){.id = "toolchains-find.not-https-page",
                                               .out = args->err_msg,
                                               .names = (const char *const[]){"url"},
                                               .values = (const char *const[]){url},
                                               .count = 1u});
        return 0;
    }
    if (!EMBED_CALL(report_err_msg.open_url, ReportErrMsgCfg, .url = url, .err_msg = args->err_msg))
    {
        return 0;
    }
    mmgr_line_put(args->out, url);
    return 1;
}
