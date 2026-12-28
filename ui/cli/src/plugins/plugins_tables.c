// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// plugins_tables.c: the grammar of a language plugin, made whole before the colorer stores it. Each word list that a
// table of the tree fills reads from that table. `{name}` in the paths of the tables is the name of the plugin's
// folder. A rule whose pattern is a word list takes the words of the list as its pattern. Also the folders of a plugin
#include "../editor/defs.h"
#include "base/pool/pool.h"
#include "program/plugins/plugins.h"
#include "text/messages/messages.h"
#include "text/regexp/regexp.h"
#include "text/text.h"

// the patterns that read a list of a table: the rows that a cell in one column keeps. Also each cell that a pattern
// takes or leaves out
enum
{
    CLI_TABLES_ROWS_MATCH,
    CLI_TABLES_ROWS_SKIP,
    CLI_TABLES_MATCH,
    CLI_TABLES_SKIP,
    CLI_TABLES_PATTERNS
};
// A list that a table fills, as the read of its table goes: the tree of its node, and the node. The places of the
// columns of its words, and of the column that keeps its rows, CLI_DEFS_CELLS for none. Its patterns, each read where
// the grammar gives it. Where its words go, and whether the list holds one yet
typedef struct
{
    const Json *json;
    unsigned int list;
    unsigned int column[CLI_DEFS_CELLS];
    unsigned int columns;
    unsigned int rows_by;
    Regexp pattern[CLI_TABLES_PATTERNS];
    int supplied[CLI_TABLES_PATTERNS];
    VerbaLinea *out;
    int written;
} CliTableList;
// the bytes of a grammar and of a pattern, and the max groups of the pattern of a list plus one. Also the max
// characters of a cell that a pattern matches
#define CLI_TABLES_CAPACITY (4ULL << 20u)
#define CLI_TABLES_PATTERN_CAPACITY (1ULL << 20u)
#define CLI_TABLES_GROUPS 8u
#define CLI_TABLES_CHARACTERS 1024u

// the tree of the tables, as the window opens it
static char s_tree[PATH_MAX_LEN];
static int s_has_tree;

void plugins_set_tree(const PluginsRootCfg *args)
{
    memor.cpy(&(MemoriaCfg){.dst = s_tree,
                            .src = args->root,
                            .bytes = cellul.len(&(CatenaFinitaCfg){.src = args->root, .cap = POOL_BYTES}) + 1u});
    s_has_tree = 1;
    // a plugin maps the folders of the tree to its languages, and the call reads the languages again for the tree
    plugins_languages_changed();
}

int plugins_tree(const PluginsTreeCfg *args)
{
    const int has = s_has_tree;
    memor.cpy(&(MemoriaCfg){.dst = args->tree_out, .src = s_tree, .bytes = EMBED_SIZEOF(s_tree)});
    return has;
}

typedef struct
{
    VerbaLinea *line;
    const char *text;
    unsigned long long length;
    const char *name;
    const Json *json;
    unsigned int table;
    const char *tree;
    char *path;
    const Regexp *pattern;
    unsigned int *characters;
    unsigned long long *count;
    unsigned long long *from;
    unsigned long long *to;
    Regexp *pattern_out;
    RegexpWorkState *work_state;
    const char *source;
    VerbaLinea *err_msg;
    CliTableList *list;
    const char *cell;
    const CliDefsLine *line_defs_line_pointer;
    unsigned int list_u32;
    VerbaLinea *out;
    unsigned int grammar;
    const char *before;
    const char *after;
    VerbaLinea *source_verba_linea_pointer;
    unsigned int rule;
    unsigned int written;
    int *failed;
} PluginsTablesCtx;
// `length` bytes of `text` put into `line`, `name` for each `{name}` in them
EMBED_INLINE void cli_tables_by_name(const PluginsTablesCtx *args)
{
    for (unsigned long long at = 0ULL; at < args->length; at += 1ULL)
    {
        if (((at + 6ULL) <= args->length) &&
            (memor.cmp(&(MemoriaCfg){.src = args->text + at, .other = "{name}", .bytes = 6u}) == 0))
        {
            mmgr_line_put(args->line, args->name);
            at += 5ULL;
        }
        else
        {
            mmgr_line_ch(args->line, args->text[at]);
        }
    }
}

// the table that the string `table` of `json` names, with `name` for `{name}`, as a path in the tree `tree`. It goes
// into `path`, with room for PATH_MAX_LEN: 1, or 0 where it names none or the path does not fit
EMBED_INLINE int cli_tables_path(const PluginsTablesCtx *args)
{
    const Json *json = args->json;
    unsigned long long length = 0ULL;
    const char *const text = EMBED_CALL(json_tree_node_length.json_string, JsonTreeNodeLengthCfg, .json_read = json,
                                        .node = args->table, .length_pointer = &length);
    VerbaLinea line = {args->path, PATH_MAX_LEN, 0ULL};
    mmgr_line_put(&line, args->tree);
    mmgr_line_ch(&line, '/');
    EMBED_CALL(cli_tables_by_name, PluginsTablesCtx, .line = &line, .text = (text != EMBED_NULL) ? text : "",
               .length = (text != EMBED_NULL) ? length : 0ULL, .name = args->name);
    return (text != EMBED_NULL) && (mmgr_line_finish(&line) != 0ULL);
}

// `length` bytes of `text`, its characters in `characters` with room for CLI_TABLES_CHARACTERS, and their count in
// `count`. `pattern` matches them from the first character on. 1 with the span of the first group in `from` and `to`,
// or the span of the whole match where no group took part. 0 where it matches nowhere
EMBED_INLINE int cli_tables_find(const PluginsTablesCtx *args)
{
    const char *text = args->text;
    unsigned long long length = args->length;
    unsigned int *characters = args->characters;
    unsigned long long *count = args->count;
    unsigned long long *from = args->from;
    unsigned long long *to = args->to;
    *count = EMBED_CALL(regexp_text.characters, RegexpTextCfg, .text = text, .size = length, .characters = characters,
                        .capacity_u64 = CLI_TABLES_CHARACTERS);
    RegexpSpan span[CLI_TABLES_GROUPS];
    const unsigned long long last = args->pattern->anchored ? 0ULL : *count;
    for (unsigned long long at = 0ULL; at <= last; at += 1ULL)
    {
        if (EMBED_CALL(regexp_text_u_32s.match_into, RegexpTextU32sCfg, .regexp = args->pattern,
                       .text_u32s = characters, .length = *count, .at = at, .groups = span))
        {
            const unsigned int group = ((args->pattern->groups != 0u) && span[1].set) ? 1u : 0u;
            *from = span[group].from;
            *to = span[group].to;
            return 1;
        }
    }
    return 0;
}

// whether `pattern` matches anywhere in `length` bytes of `text`
EMBED_INLINE int cli_tables_matches(const PluginsTablesCtx *args)
{
    unsigned int characters[CLI_TABLES_CHARACTERS];
    unsigned long long count = 0ULL;
    unsigned long long from = 0ULL;
    unsigned long long to = 0ULL;
    return EMBED_CALL(cli_tables_find, PluginsTablesCtx, .pattern = args->pattern, .text = args->text,
                      .length = args->length, .characters = characters, .count = &count, .from = &from, .to = &to);
}

// the pattern `source` read into `pattern` in `capacity`: 1, or 0 with why given where it does not read or has more
// groups than CLI_TABLES_GROUPS holds
EMBED_INLINE int cli_tables_pattern_read(const PluginsTablesCtx *args)
{
    RegexpWorkState *work_state = args->work_state;
    const char *source = args->source;
    VerbaLinea *err_msg = args->err_msg;
    EMBED_CALL(regexp_capacity.capacity, RegexpWorkStateCfg, .regexp_out = args->pattern_out, .work_state = work_state);
    if (!EMBED_CALL(regexp_source.read, RegexpSourceCfg, .regexp_out = args->pattern_out, .source = source, .flags = "",
                    .err_msg = err_msg))
    {
        return 0;
    }
    if (args->pattern_out->groups >= CLI_TABLES_GROUPS)
    {
        mmgr_line_put(err_msg, command_line_message("plugins-tables.table-s-pattern-more"));
        return 0;
    }
    return 1;
}

// the word one cell gives a list, where its patterns take it, written after those before
EMBED_INLINE void cli_tables_word(const PluginsTablesCtx *args)
{
    unsigned long long length = args->length;
    unsigned int characters[CLI_TABLES_CHARACTERS];
    unsigned long long count = 0ULL;
    unsigned long long from = 0ULL;
    unsigned long long to = 0ULL;
    if (args->list->supplied[CLI_TABLES_SKIP] &&
        EMBED_CALL(cli_tables_matches, PluginsTablesCtx, .pattern = &args->list->pattern[CLI_TABLES_SKIP],
                   .text = args->cell, .length = length))
    {
        return;
    }
    if (args->list->supplied[CLI_TABLES_MATCH])
    {
        if (!EMBED_CALL(cli_tables_find, PluginsTablesCtx, .pattern = &args->list->pattern[CLI_TABLES_MATCH],
                        .text = args->cell, .length = length, .characters = characters, .count = &count, .from = &from,
                        .to = &to))
        {
            return;
        }
    }
    else
    {
        count = EMBED_CALL(regexp_text.characters, RegexpTextCfg, .text = args->cell, .size = length,
                           .characters = characters, .capacity_u64 = CLI_TABLES_CHARACTERS);
        to = count;
    }
    char word_text[NAME_MAX_LEN];
    VerbaLinea line = {word_text, EMBED_SIZEOF(word_text), 0ULL};
    for (unsigned long long at = from; at < to; at += 1ULL)
    {
        EMBED_CALL(line_character_internal.utf8_append, LineLetterCtx, .line = &line, .character = characters[at]);
    }
    const unsigned long long size = mmgr_line_finish(&line);
    if (size == 0ULL)
    {
        return;
    }
    mmgr_line_put(args->list->out, args->list->written ? "," : "");
    EMBED_CALL(json_tree_text_length.json_quote, JsonTreeTextLengthCfg, .out = args->list->out, .text = word_text,
               .length = size);
    args->list->written = 1;
}

// the place of the column `name` names among the cells of `line`, CLI_DEFS_CELLS where none is it
EMBED_INLINE unsigned int cli_tables_column(const PluginsTablesCtx *args)
{
    for (unsigned int at = 0u; at < args->line_defs_line_pointer->count; at += 1u)
    {
        if ((args->line_defs_line_pointer->length[at] == args->length) &&
            (memor.cmp(&(MemoriaCfg){.src = args->line_defs_line_pointer->cell[at],
                                     .other = args->name,
                                     .bytes = (embed_word)args->length}) == 0))
        {
            return at;
        }
    }
    return CLI_DEFS_CELLS;
}

// one line of the table of a list. The line that names the columns gives their places. Each row after it is kept or
// not, and its cells in the columns of the list give words
static void cli_tables_line(const CliDefsLineEachCfg *args)
{
    const CliDefsLine *line = args->line;
    CliTableList *const list = (CliTableList *)args->context;
    const Json *const json = list->json;
    if (args->named)
    {
        const unsigned int columns = EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg, .json_read = json,
                                                .object = list->list, .name = "columns");
        for (unsigned int item = EMBED_CALL(json_tree_node_type.json_is, JsonTreeNodeTypeCfg, .json_read = json,
                                            .node = columns, .type = CFG_JSON_ARRAY)
                                     ? json->node[columns].first
                                     : JSON_NONE;
             (item != JSON_NONE) && (list->columns < CLI_DEFS_CELLS); item = json->node[item].next)
        {
            unsigned long long length = 0ULL;
            const char *const name = EMBED_CALL(json_tree_node_length.json_string, JsonTreeNodeLengthCfg,
                                                .json_read = json, .node = item, .length_pointer = &length);
            const unsigned int place = (name != EMBED_NULL)
                                           ? EMBED_CALL(cli_tables_column, PluginsTablesCtx,
                                                        .line_defs_line_pointer = line, .name = name, .length = length)
                                           : CLI_DEFS_CELLS;
            if (place != CLI_DEFS_CELLS)
            {
                list->column[list->columns] = place;
                list->columns += 1u;
            }
        }
        unsigned long long length = 0ULL;
        const char *const by =
            EMBED_CALL(json_tree_node_length.json_string, JsonTreeNodeLengthCfg, .json_read = json,
                       .node = EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg, .json_read = json,
                                          .object = EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg,
                                                               .json_read = json, .object = list->list, .name = "rows"),
                                          .name = "column"),
                       .length_pointer = &length);
        list->rows_by = (by != EMBED_NULL) ? EMBED_CALL(cli_tables_column, PluginsTablesCtx,
                                                        .line_defs_line_pointer = line, .name = by, .length = length)
                                           : CLI_DEFS_CELLS;
        return;
    }
    const int saved_by_rows = list->supplied[CLI_TABLES_ROWS_MATCH] || list->supplied[CLI_TABLES_ROWS_SKIP];
    if (saved_by_rows)
    {
        const int has = list->rows_by < line->count;
        const char *const cell = has ? line->cell[list->rows_by] : "";
        const unsigned long long length = has ? line->length[list->rows_by] : 0ULL;
        if ((list->supplied[CLI_TABLES_ROWS_MATCH] &&
             !EMBED_CALL(cli_tables_matches, PluginsTablesCtx, .pattern = &list->pattern[CLI_TABLES_ROWS_MATCH],
                         .text = cell, .length = length)) ||
            (list->supplied[CLI_TABLES_ROWS_SKIP] &&
             EMBED_CALL(cli_tables_matches, PluginsTablesCtx, .pattern = &list->pattern[CLI_TABLES_ROWS_SKIP],
                        .text = cell, .length = length)))
        {
            return;
        }
    }
    for (unsigned int at = 0u; at < list->columns; at += 1u)
    {
        if (list->column[at] < line->count)
        {
            EMBED_CALL(cli_tables_word, PluginsTablesCtx, .list = list, .cell = line->cell[list->column[at]],
                       .length = line->length[list->column[at]]);
        }
    }
}

// the list at `list` in `json` that a table fills, its words in `out` as a JSON array, none where its table does not
// read. 1, or 0 with why where one of its patterns does not read
EMBED_INLINE int cli_tables_list_write(const PluginsTablesCtx *args)
{
    const Json *json = args->json;
    unsigned int list = args->list_u32;
    const char *name = args->name;
    VerbaLinea *out = args->out;
    char path[PATH_MAX_LEN];
    RegexpWorkState *const work_state =
        g_platform_guard->temporary_buf_alloc(CLI_TABLES_PATTERNS * EMBED_SIZEOF(RegexpWorkState), g_plugins_owner);
    if (work_state == EMBED_NULL)
    {
        mmgr_line_put(args->err_msg, command_line_message("plugins-tables.not-enough-memory-patterns"));
        return 0;
    }
    CliTableList read = {.json = json, .list = list, .rows_by = CLI_DEFS_CELLS, .out = out};
    const unsigned int rows =
        EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg, .json_read = json, .object = list, .name = "rows");
    const char *const sources[CLI_TABLES_PATTERNS] = {
        EMBED_CALL(json_tree_node_length.json_string, JsonTreeNodeLengthCfg, .json_read = json,
                   .node = EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg, .json_read = json,
                                      .object = rows, .name = "match"),
                   .length_pointer = EMBED_NULL),
        EMBED_CALL(json_tree_node_length.json_string, JsonTreeNodeLengthCfg, .json_read = json,
                   .node = EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg, .json_read = json,
                                      .object = rows, .name = "skip"),
                   .length_pointer = EMBED_NULL),
        EMBED_CALL(json_tree_node_length.json_string, JsonTreeNodeLengthCfg, .json_read = json,
                   .node = EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg, .json_read = json,
                                      .object = list, .name = "match"),
                   .length_pointer = EMBED_NULL),
        EMBED_CALL(json_tree_node_length.json_string, JsonTreeNodeLengthCfg, .json_read = json,
                   .node = EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg, .json_read = json,
                                      .object = list, .name = "skip"),
                   .length_pointer = EMBED_NULL)};
    int patterns_read = 1;
    unsigned int place = 0u;
    while (patterns_read && (place < CLI_TABLES_PATTERNS))
    {
        read.supplied[place] = sources[place] != EMBED_NULL;
        patterns_read =
            !read.supplied[place] ||
            EMBED_CALL(cli_tables_pattern_read, PluginsTablesCtx, .pattern_out = &read.pattern[place],
                       .work_state = &work_state[place], .source = sources[place], .err_msg = args->err_msg);
        place += 1u;
    }
    mmgr_line_ch(out, '[');
    // `table` is the path of one table, or a list of paths. The first table that the tree has gives the words
    const unsigned int tables =
        EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg, .json_read = json, .object = list, .name = "table");
    const int listed = EMBED_CALL(json_tree_node_type.json_is, JsonTreeNodeTypeCfg, .json_read = json, .node = tables,
                                  .type = CFG_JSON_ARRAY);
    int found = 0;
    for (unsigned int item = listed ? json->node[tables].first : tables; patterns_read && !found && (item != JSON_NONE);
         item = listed ? json->node[item].next : JSON_NONE)
    {
        found =
            EMBED_CALL(cli_tables_path, PluginsTablesCtx, .json = json, .table = item, .tree = args->tree, .name = name,
                       .path = path) &&
            EMBED_CALL(cli_defs_path.lines, CliDefsPathCfg, .path = path, .each = cli_tables_line, .context = &read);
    }
    mmgr_line_ch(out, ']');
    g_platform_guard->buf_release(work_state, g_plugins_owner);
    return patterns_read;
}

// the grammar at `grammar` in `json` written into `out` with each list a table fills read from it: 1, or 0 with why
// given
EMBED_INLINE int cli_tables_lists_write(const PluginsTablesCtx *args)
{
    const Json *json = args->json;
    const char *name = args->name;
    VerbaLinea *out = args->out;
    int whole = 1;
    mmgr_line_ch(out, '{');
    for (unsigned int member = json->node[args->grammar].first; whole && (member != JSON_NONE);
         member = json->node[member].next)
    {
        const char *const key = json->text + json->node[member].key;
        mmgr_line_put(out, (member != json->node[args->grammar].first) ? "," : "");
        EMBED_CALL(json_tree_text_length.json_quote, JsonTreeTextLengthCfg, .out = out, .text = key,
                   .length = cellul.len(&(CatenaFinitaCfg){.src = key, .cap = POOL_BYTES}));
        mmgr_line_ch(out, ':');
        if (EMBED_CALL(json_tree_node_type.json_is, JsonTreeNodeTypeCfg, .json_read = json, .node = member,
                       .type = CFG_JSON_OBJECT) &&
            (EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg, .json_read = json, .object = member,
                        .name = "table") != JSON_NONE))
        {
            whole = EMBED_CALL(cli_tables_list_write, PluginsTablesCtx, .json = json, .list_u32 = member,
                               .tree = args->tree, .name = name, .out = out, .err_msg = args->err_msg);
        }
        else
        {
            EMBED_CALL(json_tree_node_out.json_write, JsonTreeNodeOutCfg, .json_read = json, .node = member, .out = out,
                       .indent = 0u, .sorted = 0);
        }
    }
    mmgr_line_ch(out, '}');
    return whole;
}

// the words of the list `name` of the grammar at `grammar` in `json`, each escaped, the longest first. They go between
// `before` and `after` into `source` as one pattern. The return is the count of its words
EMBED_INLINE unsigned int cli_tables_words_pattern(const PluginsTablesCtx *args)
{
    const Json *json = args->json;
    const char *name = args->name;
    const unsigned int list = EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg, .json_read = json,
                                         .object = args->grammar, .name = name);
    if (!EMBED_CALL(json_tree_node_type.json_is, JsonTreeNodeTypeCfg, .json_read = json, .node = list,
                    .type = CFG_JSON_ARRAY))
    {
        return 0u;
    }
    unsigned long long longest = 0ULL;
    for (unsigned int item = json->node[list].first; item != JSON_NONE; item = json->node[item].next)
    {
        unsigned long long length = 0ULL;
        longest = ((EMBED_CALL(json_tree_node_length.json_string, JsonTreeNodeLengthCfg, .json_read = json,
                               .node = item, .length_pointer = &length) != EMBED_NULL) &&
                   (length > longest))
                      ? length
                      : longest;
    }
    mmgr_line_put(args->source_verba_linea_pointer, args->before);
    mmgr_line_put(args->source_verba_linea_pointer, "(?:");
    unsigned int reserved = 0u;
    for (unsigned long long size = longest; size != 0ULL; size -= 1ULL)
    {
        for (unsigned int item = json->node[list].first; item != JSON_NONE; item = json->node[item].next)
        {
            unsigned long long length = 0ULL;
            const char *const word_text = EMBED_CALL(json_tree_node_length.json_string, JsonTreeNodeLengthCfg,
                                                     .json_read = json, .node = item, .length_pointer = &length);
            if ((word_text == EMBED_NULL) || (length != size))
            {
                continue;
            }
            mmgr_line_put(args->source_verba_linea_pointer, (reserved != 0u) ? "|" : "");
            EMBED_CALL(text_size_set.append_marked_n, TextSizeSetCfg, .out = args->source_verba_linea_pointer,
                       .text = word_text, .size = length, .set = "\\^$.|?*+()[]{}", .mark = '\\');
            reserved += 1u;
        }
    }
    mmgr_line_ch(args->source_verba_linea_pointer, ')');
    mmgr_line_put(args->source_verba_linea_pointer, args->after);
    return reserved;
}

// one rule of a state in `out`, after `written` rules before it. A rule whose pattern is a word list takes the words of
// the list as its pattern. The call leaves it out where the list has none. Whether the call wrote it; 0 with why
// in `failed` where the pool refused its pattern a cell
EMBED_INLINE int cli_tables_rule_write(const PluginsTablesCtx *args)
{
    const Json *json = args->json;
    VerbaLinea *out = args->out;
    int *failed = args->failed;
    const unsigned int pattern = EMBED_CALL(json_tree_array_index.json_item, JsonTreeArrayIndexCfg, .json_read = json,
                                            .array = args->rule, .index = 0u);
    const char *const words = EMBED_CALL(json_tree_node_length.json_string, JsonTreeNodeLengthCfg, .json_read = json,
                                         .node = EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg,
                                                            .json_read = json, .object = pattern, .name = "words"),
                                         .length_pointer = EMBED_NULL);
    if (words == EMBED_NULL)
    {
        mmgr_line_put(out, (args->written != 0u) ? "," : "");
        EMBED_CALL(json_tree_node_out.json_write, JsonTreeNodeOutCfg, .json_read = json, .node = args->rule, .out = out,
                   .indent = 0u, .sorted = 0);
        return 1;
    }
    const char *const before = EMBED_CALL(json_tree_node_length.json_string, JsonTreeNodeLengthCfg, .json_read = json,
                                          .node = EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg,
                                                             .json_read = json, .object = pattern, .name = "before"),
                                          .length_pointer = EMBED_NULL);
    const char *const after = EMBED_CALL(json_tree_node_length.json_string, JsonTreeNodeLengthCfg, .json_read = json,
                                         .node = EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg,
                                                            .json_read = json, .object = pattern, .name = "after"),
                                         .length_pointer = EMBED_NULL);
    PlatformText source;
    platform_text_begun(&source, CLI_TABLES_PATTERN_CAPACITY, platform_place_g_plugins_owner, PLATFORM_TIER_TEMPORARY);
    if (source.cell == EMBED_NULL)
    {
        *failed = 1;
        return 0;
    }
    const unsigned int reserved =
        EMBED_CALL(cli_tables_words_pattern, PluginsTablesCtx, .json = json, .grammar = args->grammar, .name = words,
                   .before = (before != EMBED_NULL) ? before : "", .after = (after != EMBED_NULL) ? after : "",
                   .source_verba_linea_pointer = &source.line);
    if (reserved != 0u)
    {
        mmgr_line_put(out, (args->written != 0u) ? ",[" : "[");
        EMBED_CALL(json_tree_text_length.json_quote, JsonTreeTextLengthCfg, .out = out, .text = source.cell,
                   .length = platform_text_size(&source));
        for (unsigned int item = json->node[pattern].next; item != JSON_NONE; item = json->node[item].next)
        {
            mmgr_line_ch(out, ',');
            EMBED_CALL(json_tree_node_out.json_write, JsonTreeNodeOutCfg, .json_read = json, .node = item, .out = out,
                       .indent = 0u, .sorted = 0);
        }
        mmgr_line_ch(out, ']');
    }
    platform_text_ended(&source);
    return reserved != 0u;
}

// the grammar at `grammar` in `json`, its lists filled, in `out`. Each rule whose pattern is a word list takes the
// words of that list. 1, or 0 with why
EMBED_INLINE int cli_tables_rules_write(const PluginsTablesCtx *args)
{
    const Json *json = args->json;
    VerbaLinea *out = args->out;
    int failed = 0;
    mmgr_line_ch(out, '{');
    for (unsigned int member = json->node[args->grammar].first; member != JSON_NONE; member = json->node[member].next)
    {
        const char *const key = json->text + json->node[member].key;
        mmgr_line_put(out, (member != json->node[args->grammar].first) ? "," : "");
        EMBED_CALL(json_tree_text_length.json_quote, JsonTreeTextLengthCfg, .out = out, .text = key,
                   .length = cellul.len(&(CatenaFinitaCfg){.src = key, .cap = POOL_BYTES}));
        mmgr_line_ch(out, ':');
        if (!cellul.eq(&(CatenaFinitaCfg){.src = key, .other = "tokenizer", .cap = POOL_BYTES}) ||
            !EMBED_CALL(json_tree_node_type.json_is, JsonTreeNodeTypeCfg, .json_read = json, .node = member,
                        .type = CFG_JSON_OBJECT))
        {
            EMBED_CALL(json_tree_node_out.json_write, JsonTreeNodeOutCfg, .json_read = json, .node = member, .out = out,
                       .indent = 0u, .sorted = 0);
            continue;
        }
        mmgr_line_ch(out, '{');
        for (unsigned int state = json->node[member].first; state != JSON_NONE; state = json->node[state].next)
        {
            const char *const name = json->text + json->node[state].key;
            mmgr_line_put(out, (state != json->node[member].first) ? "," : "");
            EMBED_CALL(json_tree_text_length.json_quote, JsonTreeTextLengthCfg, .out = out, .text = name,
                       .length = cellul.len(&(CatenaFinitaCfg){.src = name, .cap = POOL_BYTES}));
            mmgr_line_put(out, ":[");
            unsigned int written = 0u;
            for (unsigned int rule = EMBED_CALL(json_tree_node_type.json_is, JsonTreeNodeTypeCfg, .json_read = json,
                                                .node = state, .type = CFG_JSON_ARRAY)
                                         ? json->node[state].first
                                         : JSON_NONE;
                 rule != JSON_NONE; rule = json->node[rule].next)
            {
                written += EMBED_CALL(cli_tables_rule_write, PluginsTablesCtx, .json = json, .grammar = args->grammar,
                                      .rule = rule, .written = written, .out = out, .failed = &failed)
                               ? 1u
                               : 0u;
            }
            mmgr_line_ch(out, ']');
        }
        mmgr_line_ch(out, '}');
    }
    mmgr_line_ch(out, '}');
    if (failed)
    {
        mmgr_line_put(args->err_msg, command_line_message("plugins-tables.not-enough-memory-pattern"));
    }
    return !failed;
}

int plugins_grammar_resolved(const PluginsErrMsgJsonCfg *args)
{
    PlatformText lists;
    platform_text_begun(&lists, CLI_TABLES_CAPACITY, platform_place_g_plugins_owner, PLATFORM_TIER_TEMPORARY);
    if (lists.cell == EMBED_NULL)
    {
        mmgr_line_put(args->err_msg, command_line_message("highlight-store.not-enough-memory-grammar"));
        return 0;
    }
    int whole = EMBED_CALL(cli_tables_lists_write, PluginsTablesCtx, .json = args->json, .grammar = args->grammar,
                           .tree = args->tree, .name = args->name, .out = &lists.line, .err_msg = args->err_msg) &&
                mmgr_line_ok(&lists.line);
    Json filled;
    EMBED_CALL(json_tree_node_node.json_begin, JsonTreeNodeNodeCfg, .json = &filled,
               .node_json_node_pointer = EMBED_NULL, .nodes_max = 0u, .text_out = EMBED_NULL, .text_max = 0ULL);
    const unsigned int filled_grammar =
        whole ? EMBED_CALL(json_tree_text_size_err_msg.json_alloc, JsonTreeTextSizeErrMsgCfg, .json = &filled,
                           .text = lists.cell, .size = platform_text_size(&lists), .nodes_more = 0u, .text_more = 0ULL,
                           .err_msg = args->err_msg, .owner = g_plugins_owner)
              : JSON_NONE;
    whole = (filled_grammar != JSON_NONE) &&
            EMBED_CALL(cli_tables_rules_write, PluginsTablesCtx, .json = &filled, .grammar = filled_grammar,
                       .out = args->out, .err_msg = args->err_msg);
    g_platform_guard->buf_release(filled.node, mmgr_owner_of_buf(platform_pool_series(), filled.node));
    EMBED_CALL(json_tree_node_node.json_begin, JsonTreeNodeNodeCfg, .json = (&filled),
               .node_json_node_pointer = EMBED_NULL, .nodes_max = 0u, .text_out = EMBED_NULL, .text_max = 0ULL);
    platform_text_ended(&lists);
    return whole;
}

// One row of a folder's table, matched against a plugin's `unless`: the place of its column, the pattern, and whether a
// row matched
typedef struct
{
    const Json *json;
    unsigned int unless;
    unsigned int column;
    const Regexp *pattern;
    int matched;
} CliTablesUnless;

static void cli_tables_unless_line(const CliDefsLineEachCfg *args)
{
    const CliDefsLine *line = args->line;
    CliTablesUnless *const unless = (CliTablesUnless *)args->context;
    if (args->named)
    {
        unsigned long long length = 0ULL;
        const char *const by =
            EMBED_CALL(json_tree_node_length.json_string, JsonTreeNodeLengthCfg, .json_read = unless->json,
                       .node = EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg, .json_read = unless->json,
                                          .object = unless->unless, .name = "column"),
                       .length_pointer = &length);
        unless->column = (by != EMBED_NULL) ? EMBED_CALL(cli_tables_column, PluginsTablesCtx,
                                                         .line_defs_line_pointer = line, .name = by, .length = length)
                                            : CLI_DEFS_CELLS;
        return;
    }
    unless->matched =
        unless->matched || ((unless->pattern != EMBED_NULL) && (unless->column < line->count) &&
                            EMBED_CALL(cli_tables_matches, PluginsTablesCtx, .pattern = unless->pattern,
                                       .text = line->cell[unless->column], .length = line->length[unless->column]));
}

int plugins_folder_exists(const PluginsJsonCfg *args)
{
    const unsigned int except = EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg, .json_read = args->json,
                                           .object = args->each_u32, .name = "except");
    for (unsigned int item = EMBED_CALL(json_tree_node_type.json_is, JsonTreeNodeTypeCfg, .json_read = args->json,
                                        .node = except, .type = CFG_JSON_ARRAY)
                                 ? args->json->node[except].first
                                 : JSON_NONE;
         item != JSON_NONE; item = args->json->node[item].next)
    {
        const char *const left_out = EMBED_CALL(json_tree_node_length.json_string, JsonTreeNodeLengthCfg,
                                                .json_read = args->json, .node = item, .length_pointer = EMBED_NULL);
        if ((left_out != EMBED_NULL) &&
            cellul.eq(&(CatenaFinitaCfg){.src = left_out, .other = args->name, .cap = POOL_BYTES}))
        {
            return 0;
        }
    }
    char folder[PATH_MAX_LEN];
    char path[PATH_MAX_LEN];
    const unsigned int folders = EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg, .json_read = args->json,
                                            .object = args->each_u32, .name = "folder");
    const unsigned int table = EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg, .json_read = args->json,
                                          .object = args->each_u32, .name = "table");
    const int listed = EMBED_CALL(json_tree_node_type.json_is, JsonTreeNodeTypeCfg, .json_read = args->json,
                                  .node = folders, .type = CFG_JSON_ARRAY);
    const unsigned int unless = EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg, .json_read = args->json,
                                           .object = args->each_u32, .name = "unless");
    const char *const source =
        EMBED_CALL(json_tree_node_length.json_string, JsonTreeNodeLengthCfg, .json_read = args->json,
                   .node = EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg, .json_read = args->json,
                                      .object = unless, .name = "match"),
                   .length_pointer = EMBED_NULL);
    RegexpWorkState *const work_state =
        (source != EMBED_NULL) ? g_platform_guard->temporary_buf_alloc(EMBED_SIZEOF(RegexpWorkState), g_plugins_owner)
                               : EMBED_NULL;
    char why[PATH_MAX_LEN];
    VerbaLinea err_msg = {why, EMBED_SIZEOF(why), 0ULL};
    Regexp pattern;
    const int read =
        (work_state != EMBED_NULL) && EMBED_CALL(cli_tables_pattern_read, PluginsTablesCtx, .pattern_out = &pattern,
                                                 .work_state = work_state, .source = source, .err_msg = &err_msg);
    // the first of the plugin's folders that holds the table tells whether the language exists
    int found = 0;
    int exists = 0;
    for (unsigned int item = listed ? args->json->node[folders].first : folders;
         ((source == EMBED_NULL) || read) && !found && (item != JSON_NONE);
         item = listed ? args->json->node[item].next : JSON_NONE)
    {
        CliTablesUnless matched = {args->json, unless, CLI_DEFS_CELLS, read ? &pattern : EMBED_NULL, 0};
        found = EMBED_CALL(cli_tables_path, PluginsTablesCtx, .json = args->json, .table = item, .tree = args->tree,
                           .name = args->name, .path = folder) &&
                EMBED_CALL(cli_tables_path, PluginsTablesCtx, .json = args->json, .table = table, .tree = folder,
                           .name = args->name, .path = path) &&
                EMBED_CALL(cli_defs_path.lines, CliDefsPathCfg, .path = path, .each = cli_tables_unless_line,
                           .context = &matched);
        exists = found && !matched.matched;
    }
    g_platform_guard->buf_release(work_state, g_plugins_owner);
    return exists;
}
