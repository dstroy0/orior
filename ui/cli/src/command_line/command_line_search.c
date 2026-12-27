// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// command_line_search.c: `imp edit search`, every line in the tree's files that contains a text, written as grep
// writes it
#include "../../../../includes/program/command_line/command_line_internal.h"
#include "../../../../includes/text/json_tree/json_tree.h"
#include "../../../../includes/text/messages/messages.h"
#include "../../../../includes/text/text.h"
#include "../editor/files.h"

// the bytes that hold a search's hits, and a hit's line
#define CLI_SEARCH_HITS_CAPACITY (32ULL << 20u)
#define CLI_SEARCH_LINE_MORE 64ULL

typedef struct
{
    const Json *hits;
    unsigned int hit;
} CommandLineSearchCtx;
// one hit of the tree `hits` written to the output as path:line:column: line
EMBED_INLINE void search_hit_write(const CommandLineSearchCtx *args)
{
    unsigned long long path_length = 0ULL;
    const char *const path =
        EMBED_CALL(json_tree_node_length.json_string, JsonTreeNodeLengthCfg, .json_read = args->hits,
                   .node = EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg, .json_read = args->hits,
                                      .object = args->hit, .name = "path"),
                   .length_pointer = &path_length);
    unsigned long long length = 0ULL;
    const char *const text =
        EMBED_CALL(json_tree_node_length.json_string, JsonTreeNodeLengthCfg, .json_read = args->hits,
                   .node = EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg, .json_read = args->hits,
                                      .object = args->hit, .name = "text"),
                   .length_pointer = &length);
    const unsigned long long line_capacity = path_length + length + CLI_SEARCH_LINE_MORE;
    char *const line_cell = g_platform_guard->temporary_buf_alloc(line_capacity, g_command_line_owner);
    VerbaLinea line = mmgr_line_over(line_cell, line_capacity);
    mmgr_line_put(&line, (path != EMBED_NULL) ? path : "");
    static const char *const s_numbers[2] = {"line", "col"};
    for (unsigned int number = 0u; number < 2u; number += 1u)
    {
        const unsigned int node = EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg, .json_read = args->hits,
                                             .object = args->hit, .name = s_numbers[number]);
        mmgr_line_ch(&line, ':');
        if (EMBED_CALL(json_tree_node_type.json_is, JsonTreeNodeTypeCfg, .json_read = args->hits, .node = node,
                       .type = CFG_JSON_NUMBER))
        {
            mmgr_line_put_n(&line, args->hits->text + args->hits->node[node].text, args->hits->node[node].length);
        }
    }
    mmgr_line_put(&line, ": ");
    unsigned long long from = 0ULL;
    unsigned long long to = 0ULL;
    const char *const found = (text != EMBED_NULL) ? text : "";
    EMBED_CALL(text_size_from_u_64s.trim, TextSizeFromU64sCfg, .text = found, .size = length, .from_u64s = &from,
               .to_u64s = &to);
    mmgr_line_put_n(&line, found + from, to - from);
    EMBED_CALL(command_line_text_size_internal.out_line, CommandLineTextSizeCtx, .text = line.out,
               .size = mmgr_line_ok(&line) ? line.at : 0ULL);
    g_platform_guard->buf_release(line.out, g_command_line_owner);
}

// What one call of command_line_console_search works in, a cell of the temporary tier that the call takes and gives
// back
typedef struct
{
    CliPatterns none;
} CliConsoleSearchCell;

// command_line_console_search, working in `cell`
static int cli_console_search_with(const CommandLineWordsCountCtx *args, const CliConsoleSearchCell *cell)
{
    const char *named = args->named;
    CliSearching how = {0, 0, 0, 0};
    char query_text[1u << 12u];
    VerbaLinea query = {query_text, EMBED_SIZEOF(query_text), 0ULL};
    for (unsigned int at = 0u; at < args->count; at += 1u)
    {
        const int is_case = cellul.eq(&(CatenaFinitaCfg){.src = args->words[at], .other = "--case", .cap = POOL_BYTES});
        const int is_word = cellul.eq(&(CatenaFinitaCfg){.src = args->words[at], .other = "--word", .cap = POOL_BYTES});
        const int is_regex =
            cellul.eq(&(CatenaFinitaCfg){.src = args->words[at], .other = "--regex", .cap = POOL_BYTES});
        const int is_shape =
            cellul.eq(&(CatenaFinitaCfg){.src = args->words[at], .other = "--shape", .cap = POOL_BYTES});
        how.match_case = how.match_case || is_case;
        how.word_text = how.word_text || is_word;
        how.regex = how.regex || is_regex;
        how.shape = how.shape || is_shape;
        if (!is_case && !is_word && !is_regex && !is_shape)
        {
            mmgr_line_put(&query, (query.at > 0ULL) ? " " : "");
            mmgr_line_put(&query, args->words[at]);
        }
    }
    if (mmgr_line_finish(&query) == 0ULL)
    {
        EMBED_CALL(command_line_internal.err, CommandLineCommandLineCtx,
                   .text = command_line_message("command-line-search.search-needs-text-imp"));
        return WRONG;
    }
    char root_text[PATH_MAX_LEN];
    char why[1u << 14u];
    VerbaLinea err_msg = {why, EMBED_SIZEOF(why), 0ULL};
    if (!EMBED_CALL(command_line_named.tree, CommandLineNamedCfg, .named = named, .root = root_text,
                    .err_msg = &err_msg))
    {
        EMBED_CALL(command_line_text_size_internal.err_line, CommandLineTextSizeCtx, .text = why,
                   .size = mmgr_line_ok(&err_msg) ? err_msg.at : 0ULL);
        return NO_CODE;
    }
    PlatformText found;
    platform_text_begun(&found, CLI_SEARCH_HITS_CAPACITY, platform_place_g_command_line_owner, PLATFORM_TIER_TEMPORARY);
    if (found.cell == EMBED_NULL)
    {
        EMBED_CALL(command_line_internal.err, CommandLineCommandLineCtx,
                   .text = command_line_message("command-line-search.not-enough-memory-search"));
        return WRONG;
    }
    if (!EMBED_CALL(cli_files_root_out_err_msg.search, FilesRootOutErrMsgCfg, .root = root_text, .query = query_text,
                    .how = how, .set = &cell->none, .out = &found.line, .err_msg = &err_msg))
    {
        platform_text_ended(&found);
        EMBED_CALL(command_line_text_size_internal.err_line, CommandLineTextSizeCtx, .text = why,
                   .size = mmgr_line_ok(&err_msg) ? err_msg.at : 0ULL);
        return WRONG;
    }
    Json hits;
    EMBED_CALL(json_tree_node_node.json_begin, JsonTreeNodeNodeCfg, .json = &hits, .node_json_node_pointer = EMBED_NULL,
               .nodes_max = 0u, .text_out = EMBED_NULL, .text_max = 0ULL);
    err_msg.at = 0ULL;
    const unsigned int list =
        EMBED_CALL(json_tree_text_size_err_msg.json_alloc, JsonTreeTextSizeErrMsgCfg, .json = &hits, .text = found.cell,
                   .size = mmgr_line_ok(&found.line) ? platform_text_size(&found) : 0ULL, .nodes_more = 0u,
                   .text_more = 0ULL, .err_msg = &err_msg, .owner = g_command_line_owner);
    platform_text_ended(&found);
    const int any = EMBED_CALL(json_tree_node_type.json_is, JsonTreeNodeTypeCfg, .json_read = &hits, .node = list,
                               .type = CFG_JSON_ARRAY) &&
                    (hits.node[list].count != 0u);
    for (unsigned int hit = any ? hits.node[list].first : JSON_NONE; hit != JSON_NONE; hit = hits.node[hit].next)
    {
        EMBED_CALL(search_hit_write, CommandLineSearchCtx, .hits = &hits, .hit = hit);
    }
    g_platform_guard->buf_release(hits.node, mmgr_owner_of_buf(platform_pool_series(), hits.node));
    EMBED_CALL(json_tree_node_node.json_begin, JsonTreeNodeNodeCfg, .json = (&hits),
               .node_json_node_pointer = EMBED_NULL, .nodes_max = 0u, .text_out = EMBED_NULL, .text_max = 0ULL);
    return any ? 0 : 1;
}

int command_line_console_search(const CommandLineWordsCountCtx *args)
{
    CliConsoleSearchCell *const cell = g_platform_guard->temporary_buf_alloc(EMBED_SIZEOF(*cell), g_command_line_owner);
    if (cell == EMBED_NULL)
    {
        return 0;
    }
    // the record starts zero, as the statics that it holds did
    memor.set(&(MemoriaCfg){.dst = cell, .val = 0, .bytes = EMBED_SIZEOF(*cell)});
    const int done = cli_console_search_with(args, cell);
    g_platform_guard->buf_release(cell, g_command_line_owner);
    return done;
}
