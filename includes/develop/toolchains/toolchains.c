// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// toolchains.c: the manifest read, orior's own and the reader's, a tool's program found in a folder, and the folders a
// pattern of toolchains.json names
#include "../../base/callback_cfg/callback_cfg.h"
#include "../../base/pool/pool.h"
#include "../../text/messages/messages.h"
#include "../../text/regexp/regexp.h"
#include "../../text/text.h"
#include "ascii_persona_bitorum/ascii_persona_bitorum.h"
#include "embed_types.h"
#include "toolchains_internal.h"

#define PATTERN_LEVELS 16u

const char *toolchains_system(void)
{
    return system_facts()->system_name;
}

typedef struct
{
    const Json *json;
    unsigned int tool;
    const char *text;
    char *out;
    const char *a;
    const char *a_end;
    const char *b;
    const char *b_end;
    const char *path;
    char separator;
    const ToolchainsPaths *found_from;
    ToolchainsPaths *found_into;
    ToolchainsPaths *names;
} ToolchainsCtx;
// whether a tool is for this system: it names none, or this one
EMBED_INLINE int for_here(const ToolchainsCtx *args)
{
    const Json *json = args->json;
    const char *const only = EMBED_CALL(json_tree_node_length.json_string, JsonTreeNodeLengthCfg, .json_read = json,
                                        .node = EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg,
                                                           .json_read = json, .object = args->tool, .name = "only"),
                                        .length_pointer = EMBED_NULL);
    return (only == EMBED_NULL) ||
           (cellul.eq(&(CatenaFinitaCfg){.src = only, .other = toolchains_system(), .cap = POOL_BYTES}));
}

unsigned int toolchains_manifest(const ToolchainsJsonNodesMoreCfg *args)
{
    // the program's own bytes are toolchains.json's text, and the call maps the reader's file to read it
    EMBED_CALL(json_tree_node_node.json_begin, JsonTreeNodeNodeCfg, .json = args->json_out,
               .node_json_node_pointer = EMBED_NULL, .nodes_max = 0u, .text_out = EMBED_NULL, .text_max = 0ULL);
    const char *const bundled_text = (const char *)bundled_toolchains_json();
    char path[PATH_MAX_LEN];
    unsigned long long added_size = 0ULL;
    const unsigned char *added_text = EMBED_NULL;
    if (EMBED_CALL(folder_internal.home_folder, FolderCtx, .folder_out = path))
    {
        VerbaLinea line = {path + cellul.len(&(CatenaFinitaCfg){.src = path, .cap = POOL_BYTES}),
                           PATH_MAX_LEN - cellul.len(&(CatenaFinitaCfg){.src = path, .cap = POOL_BYTES}), 0ULL};
        mmgr_line_put(&line, "/user_toolchains.json");
        added_text = (mmgr_line_finish(&line) != 0ULL)
                         ? EMBED_CALL(path_internal.file_alloc, CommandLinePathCtx, .path = path,
                                      .size_pointer = &added_size, .owner = g_toolchains_owner)
                         : EMBED_NULL;
    }
    // the tree one cell sized to both texts' tokens and bytes and the array stored, the tokens one cell for the larger
    const unsigned int bundled_tokens = EMBED_CALL(json_tree_text.json_tokens_count, JsonTreeTextCfg,
                                                   .text = bundled_text, .size = bundled_toolchains_json_size()) +
                                        1u;
    const unsigned int added_tokens = (added_text != EMBED_NULL)
                                          ? (EMBED_CALL(json_tree_text.json_tokens_count, JsonTreeTextCfg,
                                                        .text = (const char *)added_text, .size = added_size) +
                                             1u)
                                          : 0u;
    const unsigned int tokens_max = (bundled_tokens > added_tokens) ? bundled_tokens : added_tokens;
    CfgJsonToken *const tokens = g_platform_guard->temporary_buf_alloc(
        (unsigned long long)tokens_max * EMBED_SIZEOF(CfgJsonToken), g_toolchains_owner);
    const int reserved = (tokens != EMBED_NULL) &&
                         EMBED_CALL(json_tree_nodes_max.json_reserve, JsonTreeNodesMaxCfg, .json = args->json_out,
                                    .nodes_max = bundled_tokens + added_tokens + 1u + args->nodes_more,
                                    .text_max = bundled_toolchains_json_size() + added_size + 1ULL + args->text_more,
                                    .owner = g_toolchains_owner);
    char why[PATH_MAX_LEN];
    VerbaLinea err_msg = {why, EMBED_SIZEOF(why), 0ULL};
    const unsigned int bundled =
        reserved ? EMBED_CALL(json_tree_text_size_tokens.json_read, JsonTreeTextSizeTokensCfg, .json = args->json_out,
                              .text = bundled_text, .size = bundled_toolchains_json_size(), .tokens = tokens,
                              .tokens_max = tokens_max, .err_msg = &err_msg)
                 : JSON_NONE;
    const unsigned int tools = EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg, .json_read = args->json_out,
                                          .object = bundled, .name = "tools");
    const unsigned int added =
        (EMBED_CALL(json_tree_node_type.json_is, JsonTreeNodeTypeCfg, .json_read = args->json_out, .node = tools,
                    .type = CFG_JSON_ARRAY) &&
         (added_text != EMBED_NULL))
            ? EMBED_CALL(json_tree_text_size_tokens.json_read, JsonTreeTextSizeTokensCfg, .json = args->json_out,
                         .text = (const char *)added_text, .size = added_size, .tokens = tokens,
                         .tokens_max = tokens_max, .err_msg = &err_msg)
            : JSON_NONE;
    g_platform_guard->buf_release(tokens, g_toolchains_owner);
    g_platform_guard->buf_release((void *)(embed_word)added_text, g_toolchains_owner);
    if (!EMBED_CALL(json_tree_node_type.json_is, JsonTreeNodeTypeCfg, .json_read = args->json_out, .node = tools,
                    .type = CFG_JSON_ARRAY))
    {
        return JSON_NONE;
    }
    const unsigned int theirs = EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg, .json_read = args->json_out,
                                           .object = added, .name = "tools");
    for (unsigned int tool = EMBED_CALL(json_tree_node_type.json_is, JsonTreeNodeTypeCfg, .json_read = args->json_out,
                                        .node = theirs, .type = CFG_JSON_ARRAY)
                                 ? args->json_out->node[theirs].first
                                 : JSON_NONE;
         tool != JSON_NONE;)
    {
        const unsigned int next = args->json_out->node[tool].next;
        EMBED_CALL(json_tree_array.json_append, JsonTreeArrayCfg, .json = args->json_out, .array = tools,
                   .value = tool);
        tool = next;
    }
    // those for another system left out
    const unsigned int list_node =
        EMBED_CALL(json_tree_type.json_init, JsonTreeTypeCfg, .json = args->json_out, .type = CFG_JSON_ARRAY);
    for (unsigned int tool = args->json_out->node[tools].first; tool != JSON_NONE;)
    {
        const unsigned int next = args->json_out->node[tool].next;
        if (EMBED_CALL(for_here, ToolchainsCtx, .json = args->json_out, .tool = tool))
        {
            EMBED_CALL(json_tree_array.json_append, JsonTreeArrayCfg, .json = args->json_out, .array = list_node,
                       .value = tool);
        }
        tool = next;
    }
    return args->json_out->full ? JSON_NONE : list_node;
}

unsigned int toolchains_tool(const ToolchainsJsonManifestCfg *args)
{
    for (unsigned int tool = EMBED_CALL(json_tree_node_type.json_is, JsonTreeNodeTypeCfg, .json_read = args->json_out,
                                        .node = args->manifest, .type = CFG_JSON_ARRAY)
                                 ? args->json_out->node[args->manifest].first
                                 : JSON_NONE;
         tool != JSON_NONE; tool = args->json_out->node[tool].next)
    {
        const char *const named =
            EMBED_CALL(json_tree_node_length.json_string, JsonTreeNodeLengthCfg, .json_read = args->json_out,
                       .node = EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg, .json_read = args->json_out,
                                          .object = tool, .name = "id"),
                       .length_pointer = EMBED_NULL);
        if ((named != EMBED_NULL) &&
            (cellul.eq(&(CatenaFinitaCfg){.src = named, .other = args->id, .cap = POOL_BYTES})))
        {
            return tool;
        }
    }
    command_line_message_put(&(MessageCfg){.id = "toolchains.does-not-know",
                                           .out = args->err_msg,
                                           .names = (const char *const[]){"id"},
                                           .values = (const char *const[]){args->id},
                                           .count = 1u});
    return JSON_NONE;
}

unsigned int toolchains_for_system(const ToolchainsJsonMapCfg *args)
{
    const unsigned int here = EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg, .json_read = args->json,
                                         .object = args->map, .name = toolchains_system());
    return (here != JSON_NONE) ? here
                               : EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg, .json_read = args->json,
                                            .object = args->map, .name = "any");
}

// one of the programs of `args` found in the folder `dir` alone
static int toolchains_program_in_folder(const ToolchainsDirCfg *args, const char *dir)
{
    for (unsigned int name = 0u; name < args->count; name += 1u)
    {
        for (unsigned int form = 0u; form < system_facts()->program_end_count; form += 1u)
        {
            VerbaLinea line = {args->path, PATH_MAX_LEN, 0ULL};
            mmgr_line_put(&line, dir);
            mmgr_line_ch(&line, '/');
            mmgr_line_put(&line, args->names[name]);
            mmgr_line_put(&line, system_facts()->program_ends[form]);
            if ((mmgr_line_finish(&line) != 0ULL) &&
                EMBED_CALL(query_path_seconds_internal.is_file, QueryPathSecondsCtx, .path = args->path))
            {
                return 1;
            }
        }
    }
    return 0;
}

int toolchains_program_in(const ToolchainsDirCfg *args)
{
    char real[PATH_MAX_LEN];
    char folder[PATH_MAX_LEN];
    return toolchains_program_in_folder(args, args->dir) ||
           ((args->found != EMBED_NULL) &&
            EMBED_CALL(query_capacity_path_internal.path_full, QueryCapacityPathCtx, .path = args->found, .full = real,
                       .capacity = PATH_MAX_LEN) &&
            EMBED_CALL(path_out_type_internal.path_parent, PathOutTypeCtx, .path = real, .out = folder) &&
            toolchains_program_in_folder(args, folder));
}

int toolchains_tool_program_in(const ToolchainsJsonDirCfg *args)
{
    const char *names[64];
    unsigned int count = 0u;
    const unsigned int programs = EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg, .json_read = args->json,
                                             .object = args->tool, .name = "programs");
    for (unsigned int item = EMBED_CALL(json_tree_node_type.json_is, JsonTreeNodeTypeCfg, .json_read = args->json,
                                        .node = programs, .type = CFG_JSON_ARRAY)
                                 ? args->json->node[programs].first
                                 : JSON_NONE;
         (item != JSON_NONE) && (count < 64u); item = args->json->node[item].next)
    {
        const char *const name = EMBED_CALL(json_tree_node_length.json_string, JsonTreeNodeLengthCfg,
                                            .json_read = args->json, .node = item, .length_pointer = EMBED_NULL);
        if (name != EMBED_NULL)
        {
            names[count] = name;
            count += 1u;
        }
    }
    return EMBED_CALL(toolchains_dir.program_in, ToolchainsDirCfg, .dir = args->dir, .names = names, .count = count,
                      .path = args->path);
}

// A folder as toolchains.json writes it, with its variables filled in: %NAME% on Windows, and ~ and $NAME elsewhere. It
// goes into `out`, sized for PATH_MAX_LEN. A variable that the environment does not set leaves the folder out: 0
EMBED_INLINE int toolchains_expand(const ToolchainsCtx *args)
{
    const char *text = args->text;
    char *out = args->out;
    VerbaLinea line = {out, PATH_MAX_LEN, 0ULL};
    const char *rest = text;
    char value[PATH_MAX_LEN];
    if (rest[0] == '~')
    {
        if (!EMBED_CALL(query_name_value_internal.environment_read, QueryNameValueCtx, .name = "HOME",
                        .value_out = value, .capacity = EMBED_SIZEOF(value)) &&
            !EMBED_CALL(query_name_value_internal.environment_read, QueryNameValueCtx, .name = "USERPROFILE",
                        .value_out = value, .capacity = EMBED_SIZEOF(value)))
        {
            return 0;
        }
        mmgr_line_put(&line, value);
        rest += 1;
    }
    for (;;)
    {
        const char *mark = rest;
        mark += EMBED_CALL(text_at_size_classes.to_any, TextAtSizeClassesCfg, .text = mark, .at = 0ULL,
                           .size = cellul.len(&(CatenaFinitaCfg){.src = mark, .cap = POOL_BYTES}), .set = "%$");
        mmgr_line_put_n(&line, rest, (unsigned long long)(mark - rest));
        if (mark[0] == '\0')
        {
            break;
        }
        const char *const after = mark + 1;
        const char *end = after;
        if (mark[0] == '%')
        {
            end += EMBED_CALL(text_at_size_classes.to_any, TextAtSizeClassesCfg, .text = end, .at = 0ULL,
                              .size = cellul.len(&(CatenaFinitaCfg){.src = end, .cap = POOL_BYTES}), .set = "%");
            if (end[0] == '\0')
            {
                return 0;
            }
        }
        else
        {
            end += EMBED_CALL(text_at_size_classes.end_class, TextAtSizeClassesCfg, .text = end, .at = 0ULL,
                              .size = cellul.len(&(CatenaFinitaCfg){.src = end, .cap = POOL_BYTES}),
                              .classes = TEXT_CHARACTERS | TEXT_DIGITS, .set = "_");
        }
        char name[NAME_MAX_LEN];
        VerbaLinea named = {name, EMBED_SIZEOF(name), 0ULL};
        mmgr_line_put_n(&named, after, (unsigned long long)(end - after));
        if ((mmgr_line_finish(&named) == 0ULL) ||
            !EMBED_CALL(query_name_out_internal.environment_write, QueryNameOutCtx, .name = name, .out = &line))
        {
            return 0;
        }
        rest = (mark[0] == '%') ? (end + 1) : end;
    }
    return mmgr_line_finish(&line) != 0ULL;
}

// whether `name` matches `pattern`, whose * matches any run of characters, case aside on Windows
int toolchains_matches(const ToolchainsPatternCtx *args)
{
    char left[NAME_MAX_LEN];
    char right[NAME_MAX_LEN];
    memor.cpy(&(MemoriaCfg){.dst = left,
                            .src = args->pattern,
                            .bytes = cellul.len(&(CatenaFinitaCfg){.src = args->pattern, .cap = POOL_BYTES}) + 1u});
    memor.cpy(&(MemoriaCfg){.dst = right,
                            .src = args->name,
                            .bytes = cellul.len(&(CatenaFinitaCfg){.src = args->name, .cap = POOL_BYTES}) + 1u});
    if (system_facts()->case_folded)
    {
        EMBED_CALL(text_size_from.lower, TextSizeFromCfg, .text_out = left,
                   .size = cellul.len(&(CatenaFinitaCfg){.src = left, .cap = POOL_BYTES}));
        EMBED_CALL(text_size_from.lower, TextSizeFromCfg, .text_out = right,
                   .size = cellul.len(&(CatenaFinitaCfg){.src = right, .cap = POOL_BYTES}));
    }
    if (cellul.chr(&(CatenaFinitaCfg){.src = left, .cap = POOL_BYTES, .byte = '*'}) == EMBED_NULL)
    {
        return cellul.eq(&(CatenaFinitaCfg){.src = left, .other = right, .cap = POOL_BYTES});
    }
    unsigned long long at = 0ULL;
    const unsigned long long length = cellul.len(&(CatenaFinitaCfg){.src = right, .cap = POOL_BYTES});
    const char *part = left;
    int first = 1;
    for (;;)
    {
        const char *const star = cellul.chr(&(CatenaFinitaCfg){.src = part, .cap = POOL_BYTES, .byte = '*'});
        const unsigned long long size = (star != EMBED_NULL)
                                            ? (unsigned long long)(star - part)
                                            : cellul.len(&(CatenaFinitaCfg){.src = part, .cap = POOL_BYTES});
        if (first)
        {
            if (!EMBED_CALL(text_size_one.same, TextSizeOneCfg, .one = right, .other_pointer = part, .size = size))
            {
                return 0;
            }
            at = size;
            first = 0;
        }
        else if (star == EMBED_NULL)
        {
            return (length >= (at + size)) &&
                   (cellul.eq(&(CatenaFinitaCfg){.src = right + length - size, .other = part, .cap = POOL_BYTES}));
        }
        else
        {
            char piece[NAME_MAX_LEN];
            VerbaLinea line = {piece, EMBED_SIZEOF(piece), 0ULL};
            mmgr_line_put_n(&line, part, size);
            mmgr_line_finish(&line);
            const char *const found = cellul.find(
                &(CatenaFinitaCfg){.src = right + at, .cap = POOL_BYTES, .other = piece, .other_cap = POOL_BYTES});
            if (found == EMBED_NULL)
            {
                return 0;
            }
            at = (unsigned long long)(found - right) + size;
        }
        if (star == EMBED_NULL)
        {
            return 1;
        }
        part = star + 1;
    }
}

// whether the text's first character is a digit
EMBED_INLINE int natural_digit(const ToolchainsCtx *args)
{
    // Explicit cast reads the byte as its code point
    return ascii.in(&(AsciiCfg){.type = MMGR_ASCII_NUM, .byte = (embed_u8)args->text[0]});
}

// the end of the run that starts `text`: of digits where it starts with one, else of what is no digit
EMBED_INLINE const char *natural_run(const ToolchainsCtx *args)
{
    const char *const text = args->text;
    const unsigned long long size = cellul.len(&(CatenaFinitaCfg){.src = text, .cap = POOL_BYTES});
    if (EMBED_CALL(natural_digit, ToolchainsCtx, .text = text))
    {
        return text + EMBED_CALL(text_at_size_classes.end_class, TextAtSizeClassesCfg, .text = text, .at = 0ULL,
                                 .size = size, .classes = TEXT_DIGITS, .set = "");
    }
    return text + EMBED_CALL(text_at_size_classes.to_any, TextAtSizeClassesCfg, .text = text, .at = 0ULL, .size = size,
                             .set = "0123456789");
}

// two runs of digits, `a` to `a_end` and `b` to `b_end`, ordered by the numbers that they write, with their leading
// zeros passed over. Below 0 where `a`'s comes first, 0 where they are equal
EMBED_INLINE embed_iword natural_numbers(const ToolchainsCtx *args)
{
    const char *const a =
        args->a + EMBED_CALL(text_at_size_classes.end_any, TextAtSizeClassesCfg, .text = args->a, .at = 0ULL,
                             .size = (unsigned long long)(args->a_end - args->a), .set = "0");
    const char *const b =
        args->b + EMBED_CALL(text_at_size_classes.end_any, TextAtSizeClassesCfg, .text = args->b, .at = 0ULL,
                             .size = (unsigned long long)(args->b_end - args->b), .set = "0");
    const long long a_size = args->a_end - a;
    const long long b_size = args->b_end - b;
    if (a_size != b_size)
    {
        return (a_size < b_size) ? -1 : 1;
    }
    return memor.cmp(&(MemoriaCfg){.src = a, .other = b, .bytes = (unsigned long long)a_size});
}

// two runs, `a` to `a_end` and `b` to `b_end`, ordered by their characters without case: below 0 where `a`'s comes
// first, 0 where they are equal
EMBED_INLINE embed_iword natural_characters(const ToolchainsCtx *args)
{
    const char *x = args->a;
    const char *y = args->b;
    while ((x < args->a_end) || (y < args->b_end))
    {
        const char left_read = (x < args->a_end) ? x[0] : '\0';
        const char right_read = (y < args->b_end) ? y[0] : '\0';
        // Explicit cast reads the byte as its code point
        const char left = (char)ascii.lower(&(AsciiCfg){.byte = (embed_u8)left_read});
        // Explicit cast reads the byte as its code point
        const char right = (char)ascii.lower(&(AsciiCfg){.byte = (embed_u8)right_read});
        if (left != right)
        {
            return (left < right) ? -1 : 1;
        }
        x += 1;
        y += 1;
    }
    return 0;
}

// Orders names as their numbers read, so that Python314 comes after Python39: below 0 where `a` comes first
int toolchains_natural(const ToolchainsACtx *args)
{
    const char *a = args->a;
    const char *b = args->b;
    while ((a[0] != '\0') && (b[0] != '\0'))
    {
        const char *const a_end = EMBED_CALL(natural_run, ToolchainsCtx, .text = a);
        const char *const b_end = EMBED_CALL(natural_run, ToolchainsCtx, .text = b);
        const int numbers =
            EMBED_CALL(natural_digit, ToolchainsCtx, .text = a) && EMBED_CALL(natural_digit, ToolchainsCtx, .text = b);
        const embed_iword order =
            numbers ? EMBED_CALL(natural_numbers, ToolchainsCtx, .a = a, .a_end = a_end, .b = b, .b_end = b_end)
                    : EMBED_CALL(natural_characters, ToolchainsCtx, .a = a, .a_end = a_end, .b = b, .b_end = b_end);
        if (order != 0)
        {
            return (order < 0) ? -1 : 1;
        }
        a = a_end;
        b = b_end;
    }
    if (a[0] == b[0])
    {
        return 0;
    }
    return (a[0] == '\0') ? -1 : 1;
}

// A level's folders read: those whose names match the part, the newest first
typedef struct
{
    const char *part;
    ToolchainsPaths *names;
} Matching;

static void matching_each(const EachNameIsFolderCfg *args)
{
    const char *name = args->name;
    Matching *const matching = (Matching *)args->context;
    if (!args->is_folder ||
        !EMBED_CALL(toolchains_pattern_internal.matches, ToolchainsPatternCtx, .pattern = matching->part,
                    .name = name) ||
        !toolchains_paths_add(&(ToolchainsPathsCfg){.paths = matching->names, .path = name}))
    {
        return;
    }
    // the name added last moves up past each name that orders before it: the newest stand first
    const unsigned int last = matching->names->count - 1u;
    unsigned int place = last;
    char before[PATH_MAX_LEN];
    (void)g_platform_guard->movable_buf_read(
        &(CarcerMovableCfg){.cell = matching->names->cell,
                            .offset = (embed_word)((place > 0u) ? place - 1u : 0u) * PATH_MAX_LEN,
                            .dst = before,
                            .bytes = PATH_MAX_LEN});
    while ((place > 0u) && (EMBED_CALL(toolchains_a_internal.natural, ToolchainsACtx, .a = before, .b = name) < 0))
    {
        (void)g_platform_guard->movable_buf_write(&(CarcerMovableCfg){.cell = matching->names->cell,
                                                                      .offset = (embed_word)place * PATH_MAX_LEN,
                                                                      .src = before,
                                                                      .bytes = PATH_MAX_LEN});
        place -= 1u;
        (void)g_platform_guard->movable_buf_read(
            &(CarcerMovableCfg){.cell = matching->names->cell,
                                .offset = (embed_word)((place > 0u) ? place - 1u : 0u) * PATH_MAX_LEN,
                                .dst = before,
                                .bytes = PATH_MAX_LEN});
    }
    if (place != last)
    {
        char slot[PATH_MAX_LEN];
        VerbaLinea line = {slot, EMBED_SIZEOF(slot), 0ULL};
        mmgr_line_put(&line, name);
        (void)mmgr_line_finish(&line);
        (void)g_platform_guard->movable_buf_write(&(CarcerMovableCfg){.cell = matching->names->cell,
                                                                      .offset = (embed_word)place * PATH_MAX_LEN,
                                                                      .src = slot,
                                                                      .bytes = PATH_MAX_LEN});
    }
}

// a path so far, `path`, followed by `text` and `separator`, added to `found_into`: 1, or 0 where it does not fit
// PATH_MAX_LEN bytes or the cells refuse it
EMBED_INLINE int folder_joined(const ToolchainsCtx *args)
{
    char out[PATH_MAX_LEN];
    VerbaLinea joined = {out, EMBED_SIZEOF(out), 0ULL};
    mmgr_line_put(&joined, args->path);
    mmgr_line_put(&joined, args->text);
    mmgr_line_ch(&joined, args->separator);
    return (mmgr_line_finish(&joined) != 0ULL) &&
           toolchains_paths_add(&(ToolchainsPathsCfg){.paths = args->found_into, .path = out});
}

// each path so far in `found_from`, followed by the part `text` and `separator`, added to `found_into`, emptied first.
// That is the part as it is, or where it holds a *, each folder in the path whose name matches it, the newest first.
// The cell `names` holds them as the call reads them
EMBED_INLINE void folders_expanded(const ToolchainsCtx *args)
{
    const int pattern = cellul.chr(&(CatenaFinitaCfg){.src = args->text, .cap = POOL_BYTES, .byte = '*'}) != EMBED_NULL;
    args->found_into->count = 0u;
    for (unsigned int at = 0u; at < args->found_from->count; at += 1u)
    {
        char path[PATH_MAX_LEN];
        (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){.cell = args->found_from->cell,
                                                                     .offset = (embed_word)at * PATH_MAX_LEN,
                                                                     .dst = path,
                                                                     .bytes = PATH_MAX_LEN});
        if (!pattern)
        {
            (void)EMBED_CALL(folder_joined, ToolchainsCtx, .path = path, .text = args->text,
                             .separator = args->separator, .found_into = args->found_into);
            continue;
        }
        args->names->count = 0u;
        Matching matching = {args->text, args->names};
        EMBED_CALL(query_folder_each_internal.folder_each, QueryFolderEachCtx, .folder = path, .each = matching_each,
                   .context_bytess = &matching);
        for (unsigned int each = 0u; each < args->names->count; each += 1u)
        {
            char named[PATH_MAX_LEN];
            (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){.cell = args->names->cell,
                                                                         .offset = (embed_word)each * PATH_MAX_LEN,
                                                                         .dst = named,
                                                                         .bytes = PATH_MAX_LEN});
            (void)EMBED_CALL(folder_joined, ToolchainsCtx, .path = path, .text = named, .separator = args->separator,
                             .found_into = args->found_into);
        }
    }
}

int toolchains_paths_add(const ToolchainsPathsCfg *args)
{
    char slot[PATH_MAX_LEN];
    VerbaLinea line = {slot, EMBED_SIZEOF(slot), 0ULL};
    mmgr_line_put(&line, args->path);
    (void)mmgr_line_finish(&line);
    if (!mmgr_line_ok(&line))
    {
        return 0;
    }
    if (args->paths->count == args->paths->capacity)
    {
        const unsigned int capacity = (args->paths->capacity != 0u) ? args->paths->capacity * 2u : 8u;
        const CarcerMovableEntry *const grown =
            g_platform_guard->movable_buf_alloc((unsigned long long)capacity * PATH_MAX_LEN, g_toolchains_owner);
        if (grown == EMBED_NULL)
        {
            return 0;
        }
        for (unsigned int at = 0u; at < args->paths->count; at += 1u)
        {
            char held[PATH_MAX_LEN];
            (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){.cell = args->paths->cell,
                                                                         .offset = (embed_word)at * PATH_MAX_LEN,
                                                                         .dst = held,
                                                                         .bytes = PATH_MAX_LEN});
            (void)g_platform_guard->movable_buf_write(&(CarcerMovableCfg){
                .cell = grown, .offset = (embed_word)at * PATH_MAX_LEN, .src = held, .bytes = EMBED_SIZEOF(held)});
        }
        if (args->paths->cell != EMBED_NULL)
        {
            (void)g_platform_guard->movable_buf_release(args->paths->cell, g_toolchains_owner);
        }
        args->paths->cell = grown;
        args->paths->capacity = capacity;
    }
    (void)g_platform_guard->movable_buf_write(
        &(CarcerMovableCfg){.cell = args->paths->cell,
                            .offset = (embed_word)args->paths->count * PATH_MAX_LEN,
                            .src = slot,
                            .bytes = PATH_MAX_LEN});
    args->paths->count += 1u;
    return 1;
}

void toolchains_paths_release(const ToolchainsPathsCfg *args)
{
    if (args->paths->cell != EMBED_NULL)
    {
        (void)g_platform_guard->movable_buf_release(args->paths->cell, g_toolchains_owner);
    }
    *args->paths = (ToolchainsPaths){EMBED_NULL, 0u, 0u};
}

unsigned int toolchains_folders_get(const ToolchainsCountCfg *args)
{
    ToolchainsPaths *const paths = args->paths;
    char full[PATH_MAX_LEN];
    if (!EMBED_CALL(toolchains_expand, ToolchainsCtx, .text = args->pattern, .out = full))
    {
        return paths->count;
    }
    // the paths found so far and the paths that the next part makes of them, in turn. Also a level's names as the call
    // reads them. Each is in a cell of this call that grows as the parts expand
    ToolchainsPaths found[2] = {{EMBED_NULL, 0u, 0u}, {EMBED_NULL, 0u, 0u}};
    ToolchainsPaths names = {EMBED_NULL, 0u, 0u};
    unsigned int now = 0u;
    (void)toolchains_paths_add(&(ToolchainsPathsCfg){.paths = &found[0], .path = ""});
    // each part of the path in turn, a part with a * read from each folder found so far
    const char *part = full;
    while (part[0] != '\0')
    {
        const char *end = part;
        end += EMBED_CALL(text_at_size_classes.to_any, TextAtSizeClassesCfg, .text = end, .at = 0ULL,
                          .size = cellul.len(&(CatenaFinitaCfg){.src = end, .cap = POOL_BYTES}), .set = "/\\");
        char piece[NAME_MAX_LEN];
        VerbaLinea line = {piece, EMBED_SIZEOF(piece), 0ULL};
        mmgr_line_put_n(&line, part, (unsigned long long)(end - part));
        mmgr_line_finish(&line);
        EMBED_CALL(folders_expanded, ToolchainsCtx, .text = piece, .separator = (end[0] != '\0') ? end[0] : '/',
                   .found_from = &found[now], .found_into = &found[1u - now], .names = &names);
        now = 1u - now;
        part = (end[0] != '\0') ? (end + 1) : end;
    }
    for (unsigned int at = 0u; at < found[now].count; at += 1u)
    {
        char path[PATH_MAX_LEN];
        (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){
            .cell = found[now].cell, .offset = (embed_word)at * PATH_MAX_LEN, .dst = path, .bytes = PATH_MAX_LEN});
        // the separator after the last part left off
        const unsigned long long length = cellul.len(&(CatenaFinitaCfg){.src = path, .cap = POOL_BYTES});
        if ((length > 1u) && ((path[length - 1u] == '/') || (path[length - 1u] == '\\')))
        {
            path[length - 1u] = '\0';
        }
        if (EMBED_CALL(query_path_seconds_internal.is_folder, QueryPathSecondsCtx, .path = path))
        {
            (void)toolchains_paths_add(&(ToolchainsPathsCfg){.paths = paths, .path = path});
        }
    }
    toolchains_paths_release(&(ToolchainsPathsCfg){.paths = &found[0]});
    toolchains_paths_release(&(ToolchainsPathsCfg){.paths = &found[1]});
    toolchains_paths_release(&(ToolchainsPathsCfg){.paths = &names});
    return paths->count;
}

void toolchains_key_get(const ToolchainsDirKeyCfg *args)
{
    memor.cpy(&(MemoriaCfg){.dst = args->key,
                            .src = args->dir,
                            .bytes = cellul.len(&(CatenaFinitaCfg){.src = args->dir, .cap = POOL_BYTES}) + 1u});
    unsigned long long length = cellul.len(&(CatenaFinitaCfg){.src = args->key, .cap = POOL_BYTES});
    length =
        EMBED_CALL(text_at_size_classes.back_end, TextAtSizeClassesCfg, .text = args->key, .at = length, .set = "\\/");
    args->key[length] = '\0';
    if (!system_facts()->case_folded)
    {
        return;
    }
    unsigned int characters[PATH_MAX_LEN];
    const unsigned long long count = EMBED_CALL(regexp_text.characters, RegexpTextCfg, .text = args->key,
                                                .size = length, .characters = characters, .capacity_u64 = PATH_MAX_LEN);
    VerbaLinea line = {args->key, PATH_MAX_LEN, 0ULL};
    for (unsigned long long at = 0ULL; at < count; at += 1ULL)
    {
        EMBED_CALL(line_character_internal.utf8_append, LineLetterCtx, .line = &line,
                   .character = EMBED_CALL(regexp_character.lower, RegexpLetterCfg, .character = characters[at]));
    }
    mmgr_line_finish(&line);
}
