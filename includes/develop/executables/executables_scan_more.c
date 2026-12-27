// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// executables_scan_more.c: a Go file's package, a .NET project's program, and the string that a call's keyword takes.
// Also a build.zig's executables, the program that a PyInstaller spec freezes, and a package.json's bins
#include "../../text/json_tree/json_tree.h"
#include "../../text/text.h"
#include "ascii_persona_bitorum/ascii_persona_bitorum.h"
#include "embed_types.h"
#include "executables_internal.h"

int executables_go_package(const ExecutablesTextOutCtx *args)
{
    int in_comment = 0;
    const char *line = args->text;
    while (line[0] != '\0')
    {
        const char *stop = line;
        stop += EMBED_CALL(text_at_size_classes.to_any, TextAtSizeClassesCfg, .text = stop, .at = 0ULL,
                           .size = cellul.len(&(CatenaFinitaCfg){.src = stop, .cap = POOL_BYTES}), .set = "\n");
        const char *const next = (stop[0] != '\0') ? (stop + 1) : stop;
        const char *from = line;
        unsigned long long length = (unsigned long long)(stop - line);
        EMBED_CALL(executables_text_length_internal.scan_trim, ExecutablesTextLengthCtx, .text_pointer = &from,
                   .length_pointer = &length);
        line = next;
        // whether the line closes a comment it is in
        int closes = 0;
        {
            unsigned long long at = 0ULL;
            while (!closes && ((at + 1ULL) < length))
            {
                closes = (from[at] == '*') && (from[at + 1ULL] == '/');
                at += 1ULL;
            }
        }
        if (in_comment)
        {
            in_comment = !closes;
            continue;
        }
        if ((length == 0ULL) || ((length >= 2ULL) && (from[0] == '/') && (from[1] == '/')))
        {
            continue;
        }
        if ((length >= 2ULL) && (from[0] == '/') && (from[1] == '*'))
        {
            in_comment = !closes;
            continue;
        }
        if ((length < 8ULL) || (memor.cmp(&(MemoriaCfg){.src = from, .other = "package ", .bytes = 8u}) != 0))
        {
            return 0;
        }
        const char *const end = from + length;
        // the white space after `package `, then the word
        const char *const word_text = from + 8 +
                                      cellul.span(&(CatenaFinitaCfg){
                                          .src = from + 8, .cap = (embed_word)(end - (from + 8)), .other = TEXT_WHITE});
        const char *const word_past =
            word_text + cellul.span_not(&(CatenaFinitaCfg){
                            .src = word_text, .cap = (embed_word)(end - word_text), .other = TEXT_WHITE});
        EMBED_CALL(executables_length_text_internal.scan_copy, ExecutablesLengthTextCtx, .text = word_text,
                   .length = (unsigned long long)(word_past - word_text), .out = args->out, .capacity = NAME_MAX_LEN);
        return 1;
    }
    return 0;
}

typedef struct
{
    const char *text;
    const char *tag;
    unsigned long long *length;
    unsigned long long length_value;
    const char *word_text;
} ExecutablesScanMoreCtx;
// the text of the first element `tag` contains in an MSBuild project, trimmed: its start, its length into `length`, or
// EMBED_NULL where it has none
EMBED_INLINE const char *msbuild_value(const ExecutablesScanMoreCtx *args)
{
    const char *text = args->text;
    unsigned long long *length = args->length;
    char open[NAME_MAX_LEN];
    char close[NAME_MAX_LEN];
    VerbaLinea opened = {open, EMBED_SIZEOF(open), 0ULL};
    VerbaLinea closed = {close, EMBED_SIZEOF(close), 0ULL};
    mmgr_line_ch(&opened, '<');
    mmgr_line_put(&opened, args->tag);
    mmgr_line_ch(&opened, '>');
    mmgr_line_put(&closed, "</");
    mmgr_line_put(&closed, args->tag);
    mmgr_line_ch(&closed, '>');
    mmgr_line_finish(&opened);
    mmgr_line_finish(&closed);
    const char *const found =
        cellul.find(&(CatenaFinitaCfg){.src = text, .cap = POOL_BYTES, .other = open, .other_cap = POOL_BYTES});
    if (found == EMBED_NULL)
    {
        return EMBED_NULL;
    }
    const char *start = found + cellul.len(&(CatenaFinitaCfg){.src = open, .cap = POOL_BYTES});
    const char *const end =
        cellul.find(&(CatenaFinitaCfg){.src = start, .cap = POOL_BYTES, .other = close, .other_cap = POOL_BYTES});
    if (end == EMBED_NULL)
    {
        return EMBED_NULL;
    }
    *length = (unsigned long long)(end - start);
    EMBED_CALL(executables_text_length_internal.scan_trim, ExecutablesTextLengthCtx, .text_pointer = &start,
               .length_pointer = length);
    return start;
}

// whether `length` bytes of `text` are `word`, ASCII's case aside
EMBED_INLINE int executables_same(const ExecutablesScanMoreCtx *args)
{
    if (args->length_value != cellul.len(&(CatenaFinitaCfg){.src = args->word_text, .cap = POOL_BYTES}))
    {
        return 0;
    }
    for (unsigned long long at = 0ULL; at < args->length_value; at += 1ULL)
    {
        // Explicit cast reads the byte as its code point
        const char character = (ascii.in(&(AsciiCfg){.type = MMGR_ASCII_UPPER, .byte = (embed_u8)args->text[at]}))
                                   ? (char)(args->text[at] + ('a' - 'A'))
                                   : args->text[at];
        if (character != args->word_text[at])
        {
            return 0;
        }
    }
    return 1;
}

int executables_dotnet_program(const ExecutablesTextOutCtx *args)
{
    unsigned long long length = 0ULL;
    const char *const output =
        EMBED_CALL(msbuild_value, ExecutablesScanMoreCtx, .text = args->text, .tag = "OutputType", .length = &length);
    if ((output == EMBED_NULL) || (!EMBED_CALL(executables_same, ExecutablesScanMoreCtx, .text = output,
                                               .length_value = length, .word_text = "exe") &&
                                   !EMBED_CALL(executables_same, ExecutablesScanMoreCtx, .text = output,
                                               .length_value = length, .word_text = "winexe")))
    {
        return 0;
    }
    unsigned long long name_length = 0ULL;
    const char *const name = EMBED_CALL(msbuild_value, ExecutablesScanMoreCtx, .text = args->text,
                                        .tag = "AssemblyName", .length = &name_length);
    int named = (name != EMBED_NULL) && (name_length != 0ULL);
    {
        unsigned long long at = 0ULL;
        while (named && ((at + 1ULL) < name_length))
        {
            named = !((name[at] == '$') && (name[at + 1ULL] == '('));
            at += 1ULL;
        }
    }
    if (named)
    {
        EMBED_CALL(executables_length_text_internal.scan_copy, ExecutablesLengthTextCtx, .text = name,
                   .length = name_length, .out = args->out, .capacity = NAME_MAX_LEN);
        return 1;
    }
    // the project file's name without its extension
    const char *stem = args->project;
    const unsigned long long stem_end =
        EMBED_CALL(text_at_size_classes.back_any, TextAtSizeClassesCfg, .text = args->project,
                   .at = cellul.len(&(CatenaFinitaCfg){.src = args->project, .cap = POOL_BYTES}), .set = "/\\");
    stem = (stem_end != 0ULL) ? (args->project + stem_end) : stem;
    const char *dot = EMBED_NULL;
    const unsigned long long dot_end =
        (stem[0] != '\0')
            ? EMBED_CALL(text_at_size_classes.back_any, TextAtSizeClassesCfg, .text = stem + 1,
                         .at = cellul.len(&(CatenaFinitaCfg){.src = stem + 1, .cap = POOL_BYTES}), .set = ".")
            : 0ULL;
    dot = (dot_end != 0ULL) ? (stem + dot_end) : EMBED_NULL;
    EMBED_CALL(executables_length_text_internal.scan_copy, ExecutablesLengthTextCtx, .text = stem,
               .length = (dot != EMBED_NULL) ? (unsigned long long)(dot - stem)
                                             : cellul.len(&(CatenaFinitaCfg){.src = stem, .cap = POOL_BYTES}),
               .out = args->out, .capacity = NAME_MAX_LEN);
    return stem[0] != '\0';
}

int executables_keyword(const ExecutablesLengthCtx *args)
{
    const unsigned long long key_length = cellul.len(&(CatenaFinitaCfg){.src = args->key, .cap = POOL_BYTES});
    unsigned long long from = 0ULL;
    while ((from + key_length) <= args->length)
    {
        unsigned long long at = from;
        while (((at + key_length) <= args->length) &&
               (memor.cmp(&(MemoriaCfg){.src = args->call + at, .other = args->key, .bytes = key_length}) != 0))
        {
            at += 1ULL;
        }
        if ((at + key_length) > args->length)
        {
            return 0;
        }
        from = at + key_length;
        const char before = (at > 0ULL) ? args->call[at - 1ULL] : ' ';
        // Explicit cast reads the byte as its code point
        if (ascii.in(&(AsciiCfg){.type = MMGR_ASCII_ALPHA, .byte = (embed_u8)before}) ||
            (ascii.in(&(AsciiCfg){.type = MMGR_ASCII_NUM, .byte = (embed_u8)before})) || (before == '_') ||
            ((unsigned char)before >= 0x80u))
        {
            continue;
        }
        unsigned long long rest =
            from + cellul.span(&(CatenaFinitaCfg){.src = args->call + from,
                                                  .cap = (args->length > from) ? (args->length - from) : 0ULL,
                                                  .other = TEXT_WHITE});
        if ((rest >= args->length) || (args->call[rest] != '='))
        {
            continue;
        }
        rest += 1ULL;
        rest += cellul.span(&(CatenaFinitaCfg){.src = args->call + rest,
                                               .cap = (args->length > rest) ? (args->length - rest) : 0ULL,
                                               .other = TEXT_WHITE});
        if ((rest >= args->length) || ((args->call[rest] != '"') && (args->call[rest] != '\'')))
        {
            return 0;
        }
        const char quote = args->call[rest];
        // the quote that closes the value, else the end of the call
        const char *const closed = (const char *)memor.chr(&(MemoriaCfg){
            .src = args->call + rest + 1ULL, .bytes = args->length - rest - 1ULL, .val = (embed_u8)quote});
        const unsigned long long end =
            (closed != EMBED_NULL) ? (unsigned long long)(closed - args->call) : args->length;
        EMBED_CALL(executables_length_text_internal.scan_copy, ExecutablesLengthTextCtx,
                   .text = args->call + rest + 1ULL, .length = end - rest - 1ULL, .out = args->out,
                   .capacity = NAME_MAX_LEN);
        return 1;
    }
    return 0;
}

void executables_zig_exes(const ExecutablesNamesCtx *args)
{
    args->names->count = 0u;
    // each line up to its `//`, the lines joined by a newline, no longer than the text
    const unsigned long long capacity = cellul.len(&(CatenaFinitaCfg){.src = args->text, .cap = POOL_BYTES}) + 1ULL;
    char *const code_cell = g_platform_guard->temporary_buf_alloc(capacity, g_executables_owner);
    if (code_cell == EMBED_NULL)
    {
        return;
    }
    VerbaLinea code = {code_cell, capacity, 0ULL};
    const char *line = args->text;
    int first = 1;
    while (line[0] != '\0')
    {
        const char *stop = line;
        stop += EMBED_CALL(text_at_size_classes.to_any, TextAtSizeClassesCfg, .text = stop, .at = 0ULL,
                           .size = cellul.len(&(CatenaFinitaCfg){.src = stop, .cap = POOL_BYTES}), .set = "\n");
        const char *end = ((stop > line) && (stop[-1] == '\r')) ? (stop - 1) : stop;
        const unsigned long long code_size = (unsigned long long)(end - line);
        const unsigned long long comment = EMBED_CALL(text_at_size_first.to_pair, TextAtSizeFirstCfg, .text = line,
                                                      .at = 0ULL, .size = code_size, .first = '/', .second = '/');
        end = (comment < code_size) ? (line + comment) : end;
        mmgr_line_put(&code, first ? "" : "\n");
        mmgr_line_put_n(&code, line, (unsigned long long)(end - line));
        line = (stop[0] != '\0') ? (stop + 1) : stop;
        first = 0;
    }
    mmgr_line_finish(&code);
    Call *calls = EMBED_NULL;
    const unsigned int count = EMBED_CALL(executables_code_command_internal.calls_alloc, ExecutablesCodeCommandCtx,
                                          .code = code_cell, .command = "addExecutable", .calls_pointer = &calls);
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        // the call's white space before it left off
        const unsigned long long leading =
            cellul.span(&(CatenaFinitaCfg){.src = calls[at].text, .cap = calls[at].length, .other = TEXT_WHITE});
        const char *const call = calls[at].text + leading;
        const unsigned long long length = calls[at].length - leading;
        char name[NAME_MAX_LEN];
        name[0] = '\0';
        if ((length > 0ULL) && (call[0] == '"'))
        {
            unsigned long long end = 1ULL;
            end = EMBED_CALL(text_at_size_classes.to_any, TextAtSizeClassesCfg, .text = call, .at = end, .size = length,
                             .set = "\"");
            EMBED_CALL(executables_length_text_internal.scan_copy, ExecutablesLengthTextCtx, .text = call + 1,
                       .length = end - 1ULL, .out = name, .capacity = EMBED_SIZEOF(name));
        }
        else if (!EMBED_CALL(executables_length_internal.keyword, ExecutablesLengthCtx, .call = call, .length = length,
                             .key = ".name", .out = name))
        {
            name[0] = '\0';
        }
        if (name[0] != '\0')
        {
            EMBED_CALL(executables_name_names_internal.names_append, ExecutablesNameNamesCtx, .names = args->names,
                       .name = name, .length = cellul.len(&(CatenaFinitaCfg){.src = name, .cap = POOL_BYTES}),
                       .value = EMBED_NULL);
        }
    }
    g_platform_guard->buf_release(calls, g_executables_owner);
    g_platform_guard->buf_release(code_cell, g_executables_owner);
}

int executables_spec_init(const ExecutablesTextExeCtx *args)
{
    char *const code =
        EMBED_CALL(executables_text_internal.uncommented_alloc, ExecutablesTextCtx, .text = args->text, .quote = '\'');
    if (code == EMBED_NULL)
    {
        return 0;
    }
    int found = EMBED_CALL(executables_code_internal.calls, ExecutablesCodeCtx, .code = code, .command = "Analysis",
                           .calls = EMBED_NULL, .capacity_u32 = 0u) != 0u;
    int named = 0;
    Call *calls = EMBED_NULL;
    const unsigned int exes = found
                                  ? EMBED_CALL(executables_code_command_internal.calls_alloc, ExecutablesCodeCommandCtx,
                                               .code = code, .command = "EXE", .calls_pointer = &calls)
                                  : 0u;
    {
        unsigned int at = 0u;
        while (!named && (at < exes))
        {
            named = EMBED_CALL(executables_length_internal.keyword, ExecutablesLengthCtx, .call = calls[at].text,
                               .length = calls[at].length, .key = "name", .out = args->exe_capacity);
            at += 1u;
        }
    }
    g_platform_guard->buf_release(calls, g_executables_owner);
    calls = EMBED_NULL;
    found = found && named;
    char folder[NAME_MAX_LEN];
    int collected = 0;
    const unsigned int collects =
        found ? EMBED_CALL(executables_code_command_internal.calls_alloc, ExecutablesCodeCommandCtx, .code = code,
                           .command = "COLLECT", .calls_pointer = &calls)
              : 0u;
    {
        unsigned int at = 0u;
        while (!collected && (at < collects))
        {
            collected = EMBED_CALL(executables_length_internal.keyword, ExecutablesLengthCtx, .call = calls[at].text,
                                   .length = calls[at].length, .key = "name", .out = folder);
            at += 1u;
        }
    }
    g_platform_guard->buf_release(calls, g_executables_owner);
    g_platform_guard->buf_release(code, g_executables_owner);
    if (!found)
    {
        return 0;
    }
    const unsigned long long length = cellul.len(&(CatenaFinitaCfg){.src = args->exe_capacity, .cap = POOL_BYTES});
    if ((length >= 4ULL) &&
        (cellul.eq(&(CatenaFinitaCfg){.src = args->exe_capacity + length - 4ULL, .other = ".exe", .cap = POOL_BYTES})))
    {
        args->exe_capacity[length - 4ULL] = '\0';
    }
    char file[NAME_MAX_LEN];
    EMBED_CALL(executables_name_out_folder_internal.program_file, ExecutablesNameOutFolderCtx,
               .name = args->exe_capacity, .out = file);
    VerbaLinea line = {args->path_out, PATH_MAX_LEN, 0ULL};
    mmgr_line_put(&line, "dist/");
    if (collected)
    {
        mmgr_line_put(&line, folder);
        mmgr_line_ch(&line, '/');
    }
    mmgr_line_put(&line, file);
    mmgr_line_finish(&line);
    return 1;
}

void executables_npm_bins(const ExecutablesNamesTextModuleCtx *args)
{
    int *module = args->module;
    args->names->count = 0u;
    *module = 0;
    Json json;
    EMBED_CALL(json_tree_node_node.json_begin, JsonTreeNodeNodeCfg, .json = &json, .node_json_node_pointer = EMBED_NULL,
               .nodes_max = 0u, .text_out = EMBED_NULL, .text_max = 0ULL);
    char why[NAME_MAX_LEN];
    VerbaLinea err_msg = {why, EMBED_SIZEOF(why), 0ULL};
    const unsigned int package =
        EMBED_CALL(json_tree_text_size_err_msg.json_alloc, JsonTreeTextSizeErrMsgCfg, .json = &json, .text = args->text,
                   .size = cellul.len(&(CatenaFinitaCfg){.src = args->text, .cap = POOL_BYTES}), .nodes_more = 0u,
                   .text_more = 0ULL, .err_msg = &err_msg, .owner = g_executables_owner);
    if ((package == JSON_NONE) || !EMBED_CALL(json_tree_node_type.json_is, JsonTreeNodeTypeCfg, .json_read = &json,
                                              .node = package, .type = CFG_JSON_OBJECT))
    {
        g_platform_guard->buf_release(json.node, mmgr_owner_of_buf(platform_pool_series(), json.node));
        EMBED_CALL(json_tree_node_node.json_begin, JsonTreeNodeNodeCfg, .json = (&json),
                   .node_json_node_pointer = EMBED_NULL, .nodes_max = 0u, .text_out = EMBED_NULL, .text_max = 0ULL);
        return;
    }
    const char *const type = EMBED_CALL(json_tree_node_length.json_string, JsonTreeNodeLengthCfg, .json_read = &json,
                                        .node = EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg,
                                                           .json_read = &json, .object = package, .name = "type"),
                                        .length_pointer = EMBED_NULL);
    *module =
        (type != EMBED_NULL) && (cellul.eq(&(CatenaFinitaCfg){.src = type, .other = "module", .cap = POOL_BYTES}));
    const char *full = EMBED_CALL(json_tree_node_length.json_string, JsonTreeNodeLengthCfg, .json_read = &json,
                                  .node = EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg,
                                                     .json_read = &json, .object = package, .name = "name"),
                                  .length_pointer = EMBED_NULL);
    full = (full != EMBED_NULL) ? full : "";
    const char *const name =
        (EMBED_CALL(text_byte.last, TextByteCfg, .text = full,
                    .length_value = cellul.len(&(CatenaFinitaCfg){.src = full, .cap = POOL_BYTES}),
                    .byte = '/') != EMBED_NULL)
            ? (EMBED_CALL(text_byte.last, TextByteCfg, .text = full,
                          .length_value = cellul.len(&(CatenaFinitaCfg){.src = full, .cap = POOL_BYTES}), .byte = '/') +
               1)
            : full;
    const unsigned int bin = EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg, .json_read = &json,
                                        .object = package, .name = "bin");
    const char *const entry = EMBED_CALL(json_tree_node_length.json_string, JsonTreeNodeLengthCfg, .json_read = &json,
                                         .node = bin, .length_pointer = EMBED_NULL);
    if ((entry != EMBED_NULL) && (name[0] != '\0'))
    {
        EMBED_CALL(executables_name_names_internal.names_append, ExecutablesNameNamesCtx, .names = args->names,
                   .name = name, .length = cellul.len(&(CatenaFinitaCfg){.src = name, .cap = POOL_BYTES}),
                   .value = entry);
    }
    else if (EMBED_CALL(json_tree_node_type.json_is, JsonTreeNodeTypeCfg, .json_read = &json, .node = bin,
                        .type = CFG_JSON_OBJECT))
    {
        for (unsigned int member = json.node[bin].first; member != JSON_NONE; member = json.node[member].next)
        {
            const char *const script = EMBED_CALL(json_tree_node_length.json_string, JsonTreeNodeLengthCfg,
                                                  .json_read = &json, .node = member, .length_pointer = EMBED_NULL);
            if (script != EMBED_NULL)
            {
                const char *const key = json.text + json.node[member].key;
                EMBED_CALL(executables_name_names_internal.names_append, ExecutablesNameNamesCtx, .names = args->names,
                           .name = key, .length = cellul.len(&(CatenaFinitaCfg){.src = key, .cap = POOL_BYTES}),
                           .value = script);
            }
        }
    }
    g_platform_guard->buf_release(json.node, mmgr_owner_of_buf(platform_pool_series(), json.node));
    EMBED_CALL(json_tree_node_node.json_begin, JsonTreeNodeNodeCfg, .json = (&json),
               .node_json_node_pointer = EMBED_NULL, .nodes_max = 0u, .text_out = EMBED_NULL, .text_max = 0ULL);
}
