// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// highlight.c: a grammar read from its JSON into a work state, its patterns, tokens, states and words
#include "../../../../includes/messages/messages.h"
#include "../text/sort.h"
#include "../../../../includes/text/text.h"
#include "highlight_internal.h"

// the max states an include reads through
#define CLI_GRAMMAR_DEPTH 64u

// an own entry that includes and does not rule: the top bit set on its name's text
#define CLI_INCLUDE_MARK 0x80000000u

// One read of a grammar, a record of the call that reads it. That is the work state that the call reads the grammar
// in progress into, and the one that the store passed the read. Also 1 where what the call reads does not fit it. Then
// the grammar's brackets, each pair two characters, the one that opens and the one that closes, none where it has none.
// Last, the name that the grammar's `bracketToken` gives a bracket's token, `delimiter.bracket` where it gives none
typedef struct
{
    CliGrammarWorkState *read;
    int full;
    unsigned int brackets;
    char bracket_name[CLI_NAME_MAX_LEN];
} CliGrammarReading;

typedef struct
{
    const char *role;
    char *out;
    CliGrammar *grammar;
    const char *text;
    unsigned long long length;
    int lower;
    const char *name;
    unsigned int type;
    unsigned int name_u32;
    unsigned int place;
    const char *key;
    unsigned long long size;
    const CliJson *json;
    unsigned int item;
    const char **pair;
    unsigned long long *first;
    unsigned long long *second;
    unsigned int value;
    unsigned int *token;
    VerbaLinea *err_msg;
    CliHighlightRule *rule;
    unsigned int *own;
    unsigned int state;
    unsigned int *seen;
    unsigned int depth;
    unsigned int def;
    const CliGrammar *grammar_read;
    unsigned int node;
    unsigned int indent;
    CliGrammarReading *reading;
} HighlightCtx;
// the name of a bracket's token, written into `out`, followed by `.` and `role` where `role` is not empty
EMBED_INLINE void cli_bracket_by_name(const HighlightCtx *args)
{
    VerbaLinea line = {args->out, CLI_NAME_MAX_LEN, 0ULL};
    mmgr_line_put(&line, args->reading->bracket_name);
    if (args->role[0] != '\0')
    {
        mmgr_line_ch(&line, '.');
        mmgr_line_put(&line, args->role);
    }
    (void)mmgr_line_finish(&line);
}

// `length` bytes of `text` put among the grammar's texts, lower case where `lower` is 1: where they start
EMBED_INLINE unsigned int cli_text(const HighlightCtx *args)
{
    const char *text = args->text;
    unsigned int characters[CLI_NAME_MAX_LEN];
    const unsigned long long count =
        EMBED_CALL(regexp_text.characters, RegexpTextCfg, .text = text, .size = args->length, .characters = characters,
                   .capacity_u64 = CLI_NAME_MAX_LEN);
    VerbaLinea line = {args->grammar->text + args->grammar->text_size,
                       args->reading->read->text_max - args->grammar->text_size, 0ULL};
    if (args->lower && (count < CLI_NAME_MAX_LEN))
    {
        for (unsigned long long at = 0ULL; at < count; at += 1ULL)
        {
            EMBED_CALL(cli_line_character_internal.utf8_append, CliLineLetterCtx, .line = &line,
                       .character = EMBED_CALL(regexp_character.lower, RegexpLetterCfg, .character = characters[at]));
        }
    }
    else
    {
        mmgr_line_put_n(&line, text, args->length);
    }
    if (!mmgr_line_ok(&line))
    {
        args->reading->full = 1;
        return 0u;
    }
    const unsigned int at = args->grammar->text_size;
    // the texts are below the work state's text_max, which an unsigned int counts
    args->grammar->text_size += (unsigned int)mmgr_line_finish(&line) + 1u;
    return at;
}

// The place of a token's name among the names, added where it is new; a bracket's name is the grammar's bracket name
EMBED_INLINE unsigned int cli_name_get(const HighlightCtx *args)
{
    const char *const named =
        (cellul.eq(&(CatenaFinitaCfg){.src = args->name, .other = "@brackets", .cap = CLI_POOL_BYTES}))
            ? args->reading->bracket_name
            : args->name;
    for (unsigned int at = 0u; at < args->grammar->names; at += 1u)
    {
        if (cellul.eq(&(CatenaFinitaCfg){
                .src = args->grammar->text + args->grammar->name[at], .other = named, .cap = CLI_POOL_BYTES}))
        {
            return at;
        }
    }
    if (args->grammar->names >= args->reading->read->names_max)
    {
        args->reading->full = 1;
        return 0u;
    }
    args->grammar->name[args->grammar->names] =
        EMBED_CALL(cli_text, HighlightCtx, .reading = args->reading, .grammar = args->grammar, .text = named,
                   .length = cellul.len(&(CatenaFinitaCfg){.src = named, .cap = CLI_POOL_BYTES}), .lower = 0);
    args->grammar->names += 1u;
    return args->grammar->names - 1u;
}

EMBED_INLINE unsigned int cli_token_init(const HighlightCtx *args)
{
    if (args->grammar->tokens >= args->reading->read->tokens_max)
    {
        args->reading->full = 1;
        return CLI_HIGHLIGHT_NONE;
    }
    const CliHighlightToken token = {args->type, args->name_u32, 0u, 0u};
    args->grammar->token[args->grammar->tokens] = token;
    args->grammar->tokens += 1u;
    return args->grammar->tokens - 1u;
}

// a case put at `place` among the grammar's cases: `size` bytes of `key` naming `name`
EMBED_INLINE void cli_case_append(const HighlightCtx *args)
{
    const CliHighlightCase entry = {
        EMBED_CALL(cli_text, HighlightCtx, .reading = args->reading, .grammar = args->grammar, .text = args->key,
                   .length = args->size, .lower = 0),
        EMBED_CALL(cli_token_init, HighlightCtx, .reading = args->reading, .grammar = args->grammar,
                   .type = CLI_TOKEN_NAME, .name_u32 = cli_name_get(args)),
        CLI_HIGHLIGHT_NONE, 0};
    args->grammar->cases[args->place] = entry;
}

// the pair at `item` of the grammar's brackets, `*pair`, and the bytes its first character takes, `*first`, and its
// second,
// `*second`: 1 where it is two characters that differ, else 0
EMBED_INLINE int cli_pair_split(const HighlightCtx *args)
{
    const CliJson *json = args->json;
    const char **pair = args->pair;
    unsigned long long *first = args->first;
    unsigned long long *second = args->second;
    unsigned long long size = 0ULL;
    *pair = EMBED_CALL(cli_json_tree_node_length.json_string, CliJsonTreeNodeLengthCfg, .json_read = json,
                       .node = args->item, .length_pointer = &size);
    unsigned int opens = 0u;
    unsigned int closes = 0u;
    *first = (*pair != NULL) ? EMBED_CALL(cli_json_tree_length.lossy_character, CliJsonTreeLengthCfg,
                                          .text_bytes = (const unsigned char *)*pair, .length = size, .at = 0ULL,
                                          .character = &opens)
                             : 0ULL;
    *second = (*first < size) ? EMBED_CALL(cli_json_tree_length.lossy_character, CliJsonTreeLengthCfg,
                                           .text_bytes = (const unsigned char *)*pair, .length = size, .at = *first,
                                           .character = &closes)
                              : 0ULL;
    return ((*first + *second) == size) && (*second != 0ULL) && (opens != closes);
}

// the token that `@brackets` names. A bracket that the grammar's brackets give as a pair's first character takes the
// grammar's bracket name with `.open`. One that they give as its second takes that name with `.close`, and any other
// that name. The name goes alone where no pair of two characters of its own gives one
EMBED_INLINE unsigned int cli_brackets_token(const HighlightCtx *args)
{
    const CliJson *json = args->json;
    char opens[CLI_NAME_MAX_LEN];
    char closes[CLI_NAME_MAX_LEN];
    EMBED_CALL(cli_bracket_by_name, HighlightCtx, .reading = args->reading, .role = "open", .out = opens);
    EMBED_CALL(cli_bracket_by_name, HighlightCtx, .reading = args->reading, .role = "close", .out = closes);
    const unsigned int list_entries =
        EMBED_CALL(cli_json_tree_node_type.json_is, CliJsonTreeNodeTypeCfg, .json_read = json,
                   .node = args->reading->brackets, .type = CFG_JSON_ARRAY)
            ? json->node[args->reading->brackets].first
            : CLI_JSON_NONE;
    unsigned int pairs = 0u;
    for (unsigned int item = list_entries; item != CLI_JSON_NONE; item = json->node[item].next)
    {
        const char *pair = NULL;
        unsigned long long first = 0ULL;
        unsigned long long second = 0ULL;
        pairs += EMBED_CALL(cli_pair_split, HighlightCtx, .reading = args->reading, .json = json, .item = item,
                            .pair = &pair, .first = &first, .second = &second)
                     ? 1u
                     : 0u;
    }
    if (pairs == 0u)
    {
        return EMBED_CALL(cli_token_init, HighlightCtx, .reading = args->reading, .grammar = args->grammar,
                          .type = CLI_TOKEN_NAME,
                          .name_u32 = EMBED_CALL(cli_name_get, HighlightCtx, .reading = args->reading,
                                                 .grammar = args->grammar, .name = args->reading->bracket_name));
    }
    const unsigned int made = EMBED_CALL(cli_token_init, HighlightCtx, .reading = args->reading,
                                         .grammar = args->grammar, .type = CLI_TOKEN_CASES, .name_u32 = 0u);
    const unsigned int count = (2u * pairs) + 1u;
    if ((made == CLI_HIGHLIGHT_NONE) || ((args->grammar->case_count + count) > args->reading->read->tokens_max))
    {
        args->reading->full = 1;
        return made;
    }
    const unsigned int first_case = args->grammar->case_count;
    args->grammar->case_count += count;
    args->grammar->token[made].first = first_case;
    args->grammar->token[made].count = count;
    unsigned int place = first_case;
    for (unsigned int item = list_entries; item != CLI_JSON_NONE; item = json->node[item].next)
    {
        const char *pair = NULL;
        unsigned long long first = 0ULL;
        unsigned long long second = 0ULL;
        if (!EMBED_CALL(cli_pair_split, HighlightCtx, .reading = args->reading, .json = json, .item = item,
                        .pair = &pair, .first = &first, .second = &second))
        {
            continue;
        }
        EMBED_CALL(cli_case_append, HighlightCtx, .reading = args->reading, .grammar = args->grammar, .place = place,
                   .key = pair, .size = first, .name = opens);
        EMBED_CALL(cli_case_append, HighlightCtx, .reading = args->reading, .grammar = args->grammar,
                   .place = place + 1u, .key = pair + first, .size = second, .name = closes);
        place += 2u;
    }
    EMBED_CALL(cli_case_append, HighlightCtx, .reading = args->reading, .grammar = args->grammar, .place = place,
               .key = "@default", .size = 8ULL, .name = args->reading->bracket_name);
    return made;
}

// the token a value writes into `token`, none for null: 1, or 0 with why given
static int cli_token_get(const HighlightCtx *args)
{
    const CliJson *json = args->json;
    unsigned int *token = args->token;
    *token = CLI_HIGHLIGHT_NONE;
    if ((args->value == CLI_JSON_NONE) || EMBED_CALL(cli_json_tree_node_type.json_is, CliJsonTreeNodeTypeCfg,
                                                     .json_read = json, .node = args->value, .type = CFG_JSON_NULL))
    {
        return 1;
    }
    const char *const name = EMBED_CALL(cli_json_tree_node_length.json_string, CliJsonTreeNodeLengthCfg,
                                        .json_read = json, .node = args->value, .length_pointer = NULL);
    if ((name != NULL) && cellul.eq(&(CatenaFinitaCfg){.src = name, .other = "@brackets", .cap = CLI_POOL_BYTES}))
    {
        *token = EMBED_CALL(cli_brackets_token, HighlightCtx, .reading = args->reading, .grammar = args->grammar,
                            .json = json);
        return 1;
    }
    if (name != NULL)
    {
        *token = EMBED_CALL(cli_token_init, HighlightCtx, .reading = args->reading, .grammar = args->grammar,
                            .type = CLI_TOKEN_NAME,
                            .name_u32 = EMBED_CALL(cli_name_get, HighlightCtx, .reading = args->reading,
                                                   .grammar = args->grammar, .name = name));
        return 1;
    }
    const unsigned int cases = EMBED_CALL(cli_json_tree_object.json_member, CliJsonTreeObjectCfg, .json_read = json,
                                          .object = args->value, .name = "cases");
    const int grouped = EMBED_CALL(cli_json_tree_node_type.json_is, CliJsonTreeNodeTypeCfg, .json_read = json,
                                   .node = args->value, .type = CFG_JSON_ARRAY);
    if (!grouped && !EMBED_CALL(cli_json_tree_node_type.json_is, CliJsonTreeNodeTypeCfg, .json_read = json,
                                .node = cases, .type = CFG_JSON_OBJECT))
    {
        mmgr_line_put(args->err_msg, cli_message("highlight.token-neither-name-list"));
        return 0;
    }
    const unsigned int list = grouped ? args->value : cases;
    const unsigned int count = json->node[list].count;
    const unsigned int made =
        EMBED_CALL(cli_token_init, HighlightCtx, .reading = args->reading, .grammar = args->grammar,
                   .type = grouped ? CLI_TOKEN_GROUPS : CLI_TOKEN_CASES, .name_u32 = 0u);
    if ((made == CLI_HIGHLIGHT_NONE) || ((args->grammar->case_count + count) > args->reading->read->tokens_max))
    {
        args->reading->full = 1;
        return 1;
    }
    // the range of the cases placed first. Thus the tokens under them go after it
    const unsigned int first = args->grammar->case_count;
    args->grammar->case_count += count;
    args->grammar->token[made].first = first;
    args->grammar->token[made].count = count;
    unsigned int place = first;
    for (unsigned int child = json->node[list].first; child != CLI_JSON_NONE; child = json->node[child].next)
    {
        unsigned int inner = CLI_HIGHLIGHT_NONE;
        if (!EMBED_CALL(cli_token_get, HighlightCtx, .reading = args->reading, .grammar = args->grammar, .json = json,
                        .value = child, .token = &inner, .err_msg = args->err_msg))
        {
            return 0;
        }
        const char *const key = grouped ? NULL : (json->text + json->node[child].key);
        const unsigned int key_text =
            (key != NULL)
                ? EMBED_CALL(cli_text, HighlightCtx, .reading = args->reading, .grammar = args->grammar, .text = key,
                             .length = cellul.len(&(CatenaFinitaCfg){.src = key, .cap = CLI_POOL_BYTES}), .lower = 0)
                : CLI_HIGHLIGHT_NONE;
        const CliHighlightCase entry = {key_text,
                                        (inner != CLI_HIGHLIGHT_NONE)
                                            ? inner
                                            : EMBED_CALL(cli_token_init, HighlightCtx, .reading = args->reading,
                                                         .grammar = args->grammar, .type = CLI_TOKEN_NAME,
                                                         .name_u32 = 0u),
                                        CLI_HIGHLIGHT_NONE, 0};
        args->grammar->cases[place] = entry;
        place += 1u;
    }
    *token = made;
    return 1;
}

// a rule's pattern read, its arrays put after the grammar's: 1, or 0 with why given
static int cli_pattern_get(const HighlightCtx *args)
{
    const CliJson *json = args->json;
    VerbaLinea *err_msg = args->err_msg;
    const char *source = EMBED_CALL(cli_json_tree_node_length.json_string, CliJsonTreeNodeLengthCfg, .json_read = json,
                                    .node = args->value, .length_pointer = NULL);
    const char *flags = "";
    if ((source == NULL) && EMBED_CALL(cli_json_tree_node_type.json_is, CliJsonTreeNodeTypeCfg, .json_read = json,
                                       .node = args->value, .type = CFG_JSON_OBJECT))
    {
        source = EMBED_CALL(cli_json_tree_node_length.json_string, CliJsonTreeNodeLengthCfg, .json_read = json,
                            .node = EMBED_CALL(cli_json_tree_object.json_member, CliJsonTreeObjectCfg,
                                               .json_read = json, .object = args->value, .name = "pattern"),
                            .length_pointer = NULL);
        if (source == NULL)
        {
            mmgr_line_put(err_msg, cli_message("highlight.pattern-no-source"));
            return 0;
        }
        const char *const supplied =
            EMBED_CALL(cli_json_tree_node_length.json_string, CliJsonTreeNodeLengthCfg, .json_read = json,
                       .node = EMBED_CALL(cli_json_tree_object.json_member, CliJsonTreeObjectCfg, .json_read = json,
                                          .object = args->value, .name = "flags"),
                       .length_pointer = NULL);
        flags = (supplied != NULL) ? supplied : "";
    }
    else if (source == NULL)
    {
        mmgr_line_put(err_msg, cli_message("highlight.pattern-neither-text-nor"));
        return 0;
    }
    Regexp read;
    EMBED_CALL(regexp_capacity.capacity, RegexpWorkStateCfg, .regexp_out = &read,
               .work_state = args->reading->read->pattern);
    if (!EMBED_CALL(regexp_source.read, RegexpSourceCfg, .regexp_out = &read, .source = source, .flags = flags,
                    .err_msg = err_msg))
    {
        return 0;
    }
    if (((args->grammar->nodes + read.nodes) > args->reading->read->nodes_max) ||
        ((args->grammar->items + read.items) > args->reading->read->items_max) ||
        ((args->grammar->parts + read.parts) > args->reading->read->parts_max))
    {
        args->reading->full = 1;
        return 1;
    }
    memor.cpy(&(MemoriaCfg){.dst = args->grammar->node + args->grammar->nodes,
                            .src = read.node,
                            .bytes = read.nodes * sizeof(read.node[0])});
    memor.cpy(&(MemoriaCfg){.dst = args->grammar->item + args->grammar->items,
                            .src = read.item,
                            .bytes = read.items * sizeof(read.item[0])});
    memor.cpy(&(MemoriaCfg){.dst = args->grammar->part + args->grammar->parts,
                            .src = read.part,
                            .bytes = read.parts * sizeof(read.part[0])});
    memor.cpy(&(MemoriaCfg){.dst = args->grammar->part_first + args->grammar->parts,
                            .src = read.part_first,
                            .bytes = read.parts * sizeof(read.part_first[0])});
    args->rule->node_first = args->grammar->nodes;
    args->rule->nodes = read.nodes;
    args->rule->item_first = args->grammar->items;
    args->rule->items = read.items;
    args->rule->part_first = args->grammar->parts;
    args->rule->parts = read.parts;
    args->rule->root = read.root;
    args->rule->groups = read.groups;
    args->rule->fold = read.fold;
    args->rule->first = read.first;
    args->rule->anchored = read.anchored;
    args->grammar->nodes += read.nodes;
    args->grammar->items += read.items;
    args->grammar->parts += read.parts;
    return 1;
}

void cli_highlight_pattern(const CliHighlightCtx *args)
{
    args->pattern->node = args->grammar->node + args->rule->node_first;
    args->pattern->nodes = args->rule->nodes;
    args->pattern->item = args->grammar->item + args->rule->item_first;
    args->pattern->items = args->rule->items;
    args->pattern->part = args->grammar->part + args->rule->part_first;
    args->pattern->part_first = args->grammar->part_first + args->rule->part_first;
    args->pattern->parts = args->rule->parts;
    args->pattern->root = args->rule->root;
    args->pattern->groups = args->rule->groups;
    args->pattern->fold = args->rule->fold;
    args->pattern->first = args->rule->first;
    args->pattern->anchored = args->rule->anchored;
}

// one rule of a state read: an include, or a pattern with its token and the state it goes to. 1, or 0 with why given
EMBED_INLINE int cli_rule_read(const HighlightCtx *args)
{
    const CliJson *json = args->json;
    unsigned int *own = args->own;
    const char *const included =
        EMBED_CALL(cli_json_tree_node_length.json_string, CliJsonTreeNodeLengthCfg, .json_read = json,
                   .node = EMBED_CALL(cli_json_tree_object.json_member, CliJsonTreeObjectCfg, .json_read = json,
                                      .object = args->value, .name = "include"),
                   .length_pointer = NULL);
    if (*own >= args->reading->read->own_max)
    {
        args->reading->full = 1;
        return 1;
    }
    if (included != NULL)
    {
        const char *const name = (included[0] == '@') ? (included + 1) : included;
        args->reading->read->own[*own] =
            EMBED_CALL(cli_text, HighlightCtx, .reading = args->reading, .grammar = args->grammar, .text = name,
                       .length = cellul.len(&(CatenaFinitaCfg){.src = name, .cap = CLI_POOL_BYTES}), .lower = 0) |
            CLI_INCLUDE_MARK;
        *own += 1u;
        return 1;
    }
    if (!EMBED_CALL(cli_json_tree_node_type.json_is, CliJsonTreeNodeTypeCfg, .json_read = json, .node = args->value,
                    .type = CFG_JSON_ARRAY))
    {
        mmgr_line_put(args->err_msg, cli_message("highlight.rule-not-list"));
        return 0;
    }
    const unsigned int pattern = EMBED_CALL(cli_json_tree_array_index.json_item, CliJsonTreeArrayIndexCfg,
                                            .json_read = json, .array = args->value, .index = 0u);
    if (pattern == CLI_JSON_NONE)
    {
        mmgr_line_put(args->err_msg, cli_message("highlight.rule-no-pattern"));
        return 0;
    }
    if (args->grammar->rules >= args->reading->read->rules_max)
    {
        args->reading->full = 1;
        return 1;
    }
    CliHighlightRule *const rule = &args->grammar->rule[args->grammar->rules];
    if (!EMBED_CALL(cli_pattern_get, HighlightCtx, .reading = args->reading, .grammar = args->grammar, .json = json,
                    .value = pattern, .rule = rule, .err_msg = args->err_msg))
    {
        return 0;
    }
    const unsigned int action = EMBED_CALL(cli_json_tree_array_index.json_item, CliJsonTreeArrayIndexCfg,
                                           .json_read = json, .array = args->value, .index = 1u);
    const int own_next = EMBED_CALL(cli_json_tree_node_type.json_is, CliJsonTreeNodeTypeCfg, .json_read = json,
                                    .node = action, .type = CFG_JSON_OBJECT) &&
                         (EMBED_CALL(cli_json_tree_object.json_member, CliJsonTreeObjectCfg, .json_read = json,
                                     .object = action, .name = "cases") == CLI_JSON_NONE);
    const unsigned int token = own_next ? EMBED_CALL(cli_json_tree_object.json_member, CliJsonTreeObjectCfg,
                                                     .json_read = json, .object = action, .name = "token")
                                        : action;
    const char *const next =
        EMBED_CALL(cli_json_tree_node_length.json_string, CliJsonTreeNodeLengthCfg, .json_read = json,
                   .node = own_next ? EMBED_CALL(cli_json_tree_object.json_member, CliJsonTreeObjectCfg,
                                                 .json_read = json, .object = action, .name = "next")
                                    : EMBED_CALL(cli_json_tree_array_index.json_item, CliJsonTreeArrayIndexCfg,
                                                 .json_read = json, .array = args->value, .index = 2u),
                   .length_pointer = NULL);
    if (!EMBED_CALL(cli_token_get, HighlightCtx, .reading = args->reading, .grammar = args->grammar, .json = json,
                    .value = token, .token = &rule->token, .err_msg = args->err_msg))
    {
        return 0;
    }
    rule->next =
        (next != NULL)
            ? EMBED_CALL(cli_text, HighlightCtx, .reading = args->reading, .grammar = args->grammar, .text = next,
                         .length = cellul.len(&(CatenaFinitaCfg){.src = next, .cap = CLI_POOL_BYTES}), .lower = 0)
            : CLI_HIGHLIGHT_NONE;
    args->reading->read->own[*own] = args->grammar->rules;
    *own += 1u;
    args->grammar->rules += 1u;
    return 1;
}

// A state's rules with each include read in its place, a state included within itself once
static void cli_on_expand(const HighlightCtx *args)
{
    const CliHighlightList *const own = &args->reading->read->own_state[args->state];
    for (unsigned int at = own->first; at < (own->first + own->count); at += 1u)
    {
        const unsigned int entry = args->reading->read->own[at];
        if ((entry & CLI_INCLUDE_MARK) == 0u)
        {
            if (args->grammar->listing_count >= args->reading->read->listing_max)
            {
                args->reading->full = 1;
                return;
            }
            args->grammar->list_entries[args->grammar->listing_count] = entry;
            args->grammar->listing_count += 1u;
            continue;
        }
        const char *const name = args->grammar->text + (entry & ~CLI_INCLUDE_MARK);
        int already = 0;
        for (unsigned int each = 0u; each < args->depth; each += 1u)
        {
            already =
                already || (cellul.eq(&(CatenaFinitaCfg){
                               .src = args->grammar->text + args->seen[each], .other = name, .cap = CLI_POOL_BYTES}));
        }
        unsigned int included = CLI_HIGHLIGHT_NONE;
        for (unsigned int each = 0u; each < args->grammar->states; each += 1u)
        {
            included =
                (cellul.eq(&(CatenaFinitaCfg){.src = args->grammar->text + args->reading->read->own_state[each].name,
                                              .other = name,
                                              .cap = CLI_POOL_BYTES}))
                    ? each
                    : included;
        }
        if (!already && (args->depth < CLI_GRAMMAR_DEPTH))
        {
            args->seen[args->depth] = entry & ~CLI_INCLUDE_MARK;
            if (included != CLI_HIGHLIGHT_NONE)
            {
                EMBED_CALL(cli_on_expand, HighlightCtx, .reading = args->reading, .grammar = args->grammar,
                           .state = included, .seen = args->seen, .depth = args->depth + 1u);
            }
        }
    }
}

// A word of a list as the sort reads it: its text, and the place of its text in the grammar's texts
typedef struct
{
    const char *text;
    unsigned int place;
} CliHighlightWord;

// two words in the order of their texts
static int cli_word_order(const void *one, const void *other)
{
    return EMBED_CALL(cli_text_size_one.order, CliTextSizeOneCfg, .one = ((const CliHighlightWord *)one)->text,
                      .other_pointer = ((const CliHighlightWord *)other)->text);
}

// The words of `list`, in the order the JSON gives them, put in the order of their texts once. The sort uses a cell
// of the call, and the copy back keeps each word once. 1, or 0 where the cells cannot meet it
EMBED_INLINE int cli_words_sorted(const HighlightCtx *args)
{
    CliHighlightList *const list = &args->grammar->words[args->value];
    const unsigned long long bytes = (unsigned long long)list->count * sizeof(CliHighlightWord);
    if (bytes == 0ULL)
    {
        return 1;
    }
    CliHighlightWord *const words = g_platform_guard->temporary_buf_alloc(bytes, g_cli_grammars_owner);
    if (words == NULL)
    {
        return 0;
    }
    for (unsigned int at = 0u; at < list->count; at += 1u)
    {
        words[at].place = args->grammar->word_text[list->first + at];
        words[at].text = args->grammar->text + words[at].place;
    }
    EMBED_CALL(cli_sort, CliSortCfg, .base = words, .count = list->count, .size = sizeof(words[0]),
               .order = cli_word_order);
    unsigned int kept = 0u;
    for (unsigned int at = 0u; at < list->count; at += 1u)
    {
        if ((kept == 0u) || (cli_word_order(&words[kept - 1u], &words[at]) != 0))
        {
            words[kept] = words[at];
            args->grammar->word_text[list->first + kept] = words[at].place;
            kept += 1u;
        }
    }
    args->grammar->word_count -= list->count - kept;
    list->count = kept;
    g_platform_guard->buf_release(words, g_cli_grammars_owner);
    return 1;
}

// the words of each member of the grammar that is a list, each once, lower case where the grammar ignores case. They go
// in order, for a search by halves to find a word
EMBED_INLINE void cli_words_read(const HighlightCtx *args)
{
    const CliJson *json = args->json;
    for (unsigned int member = json->node[args->def].first; member != CLI_JSON_NONE; member = json->node[member].next)
    {
        if ((json->node[member].type != CFG_JSON_ARRAY) ||
            (args->grammar->word_lists >= args->reading->read->word_lists_max))
        {
            continue;
        }
        const char *const name = json->text + json->node[member].key;
        CliHighlightList *const list = &args->grammar->words[args->grammar->word_lists];
        list->name =
            EMBED_CALL(cli_text, HighlightCtx, .reading = args->reading, .grammar = args->grammar, .text = name,
                       .length = cellul.len(&(CatenaFinitaCfg){.src = name, .cap = CLI_POOL_BYTES}), .lower = 0);
        list->first = args->grammar->word_count;
        list->count = 0u;
        for (unsigned int item = json->node[member].first; item != CLI_JSON_NONE; item = json->node[item].next)
        {
            unsigned long long length = 0ULL;
            const char *const word_text = EMBED_CALL(cli_json_tree_node_length.json_string, CliJsonTreeNodeLengthCfg,
                                                     .json_read = json, .node = item, .length_pointer = &length);
            if ((word_text == NULL) || (args->grammar->word_count >= args->reading->read->words_max))
            {
                continue;
            }
            args->grammar->word_text[list->first + list->count] =
                EMBED_CALL(cli_text, HighlightCtx, .reading = args->reading, .grammar = args->grammar,
                           .text = word_text, .length = length, .lower = args->grammar->ignore_case);
            list->count += 1u;
            args->grammar->word_count += 1u;
        }
        if (!EMBED_CALL(cli_words_sorted, HighlightCtx, .grammar = args->grammar, .value = args->grammar->word_lists))
        {
            args->reading->full = 1;
        }
        args->grammar->word_lists += 1u;
    }
}

// the place among the grammar's states of the state the JSON string `node` names, none where it names none
EMBED_INLINE unsigned int cli_state_by_name(const HighlightCtx *args)
{
    const CliGrammar *grammar = args->grammar_read;
    const CliJson *json = args->json;
    unsigned int node = args->node;
    unsigned long long length = 0ULL;
    const char *const name = EMBED_CALL(cli_json_tree_node_length.json_string, CliJsonTreeNodeLengthCfg,
                                        .json_read = json, .node = node, .length_pointer = &length);
    return (name != NULL) ? EMBED_CALL(cli_highlight_name_internal.state, CliHighlightNameCtx, .grammar = grammar,
                                       .name = name, .length = length)
                          : CLI_HIGHLIGHT_NONE;
}

// the grammar's `indent` at `indent` read, none where it has none. That is each state that it runs with the name that
// its close takes. Then the columns that a tab reaches to the next multiple of. Also the pattern of a line that it
// passes over as a rule of no state. Last, the states that begin a statement where a line begins with them on top. 1,
// or 0 with why given
EMBED_INLINE int cli_indent_read(const HighlightCtx *args)
{
    CliGrammar *grammar = args->grammar;
    const CliJson *json = args->json;
    grammar->tab = 1u;
    grammar->skip = CLI_HIGHLIGHT_NONE;
    const unsigned int states = EMBED_CALL(cli_json_tree_object.json_member, CliJsonTreeObjectCfg, .json_read = json,
                                           .object = args->indent, .name = "states");
    const unsigned int named = EMBED_CALL(cli_json_tree_node_type.json_is, CliJsonTreeNodeTypeCfg, .json_read = json,
                                          .node = states, .type = CFG_JSON_OBJECT)
                                   ? json->node[states].first
                                   : CLI_JSON_NONE;
    for (unsigned int member = named; member != CLI_JSON_NONE; member = json->node[member].next)
    {
        const char *const state = json->text + json->node[member].key;
        const char *const close = EMBED_CALL(cli_json_tree_node_length.json_string, CliJsonTreeNodeLengthCfg,
                                             .json_read = json, .node = member, .length_pointer = NULL);
        const unsigned int at =
            EMBED_CALL(cli_highlight_name_internal.state, CliHighlightNameCtx, .grammar = grammar, .name = state,
                       .length = cellul.len(&(CatenaFinitaCfg){.src = state, .cap = CLI_POOL_BYTES}));
        if ((close != NULL) && (at != CLI_HIGHLIGHT_NONE))
        {
            grammar->state[at].close =
                EMBED_CALL(cli_name_get, HighlightCtx, .reading = args->reading, .grammar = grammar, .name = close);
            grammar->indents = 1;
        }
    }
    const unsigned int begins = EMBED_CALL(cli_json_tree_object.json_member, CliJsonTreeObjectCfg, .json_read = json,
                                           .object = args->indent, .name = "begins");
    const unsigned int list_entries = EMBED_CALL(cli_json_tree_node_type.json_is, CliJsonTreeNodeTypeCfg,
                                                 .json_read = json, .node = begins, .type = CFG_JSON_ARRAY)
                                          ? json->node[begins].first
                                          : CLI_JSON_NONE;
    for (unsigned int item = list_entries; item != CLI_JSON_NONE; item = json->node[item].next)
    {
        const unsigned int at = EMBED_CALL(cli_state_by_name, HighlightCtx, .reading = args->reading,
                                           .grammar_read = grammar, .json = json, .node = item);
        if (at != CLI_HIGHLIGHT_NONE)
        {
            grammar->state[at].begins = 1;
        }
    }
    const unsigned int tab = EMBED_CALL(cli_json_tree_object.json_member, CliJsonTreeObjectCfg, .json_read = json,
                                        .object = args->indent, .name = "tab");
    unsigned int columns = 0u;
    for (unsigned long long digit = 0ULL;
         EMBED_CALL(cli_json_tree_node_type.json_is, CliJsonTreeNodeTypeCfg, .json_read = json, .node = tab,
                    .type = CFG_JSON_NUMBER) &&
         (digit < json->node[tab].length) && (json->text[json->node[tab].text + digit] >= '0') &&
         (json->text[json->node[tab].text + digit] <= '9') && (columns < 1000u);
         digit += 1ULL)
    {
        columns = (columns * 10u) + (unsigned int)(json->text[json->node[tab].text + digit] - '0');
    }
    grammar->tab = (columns != 0u) ? columns : 1u;
    const unsigned int skip = EMBED_CALL(cli_json_tree_object.json_member, CliJsonTreeObjectCfg, .json_read = json,
                                         .object = args->indent, .name = "skip");
    if (!grammar->indents || (skip == CLI_JSON_NONE))
    {
        return 1;
    }
    if (grammar->rules >= args->reading->read->rules_max)
    {
        args->reading->full = 1;
        return 1;
    }
    CliHighlightRule *const rule = &grammar->rule[grammar->rules];
    if (!EMBED_CALL(cli_pattern_get, HighlightCtx, .reading = args->reading, .grammar = grammar, .json = json,
                    .value = skip, .rule = rule, .err_msg = args->err_msg))
    {
        return 0;
    }
    rule->token = CLI_HIGHLIGHT_NONE;
    rule->next = CLI_HIGHLIGHT_NONE;
    grammar->skip = grammar->rules;
    grammar->rules += 1u;
    return 1;
}

int cli_highlight_read(const CliHighlightJsonCtx *args)
{
    if (!EMBED_CALL(cli_json_tree_node_type.json_is, CliJsonTreeNodeTypeCfg, .json_read = args->json, .node = args->def,
                    .type = CFG_JSON_OBJECT))
    {
        mmgr_line_put(args->err_msg, cli_message("highlight.grammar-not-object"));
        return 0;
    }
    CliGrammarReading record = {args->grammar_work_state_pointer, 0, 0u, ""};
    CliGrammarReading *const reading = &record;
    memor.set(&(MemoriaCfg){.dst = args->grammar_out, .val = 0, .bytes = sizeof(*args->grammar_out)});
    args->grammar_out->node = args->grammar_work_state_pointer->node;
    args->grammar_out->item = args->grammar_work_state_pointer->item;
    args->grammar_out->part = args->grammar_work_state_pointer->part;
    args->grammar_out->part_first = args->grammar_work_state_pointer->part_first;
    args->grammar_out->rule = args->grammar_work_state_pointer->rule;
    args->grammar_out->token = args->grammar_work_state_pointer->token;
    args->grammar_out->cases = args->grammar_work_state_pointer->cases;
    args->grammar_out->list_entries = args->grammar_work_state_pointer->list_entries;
    args->grammar_out->state = args->grammar_work_state_pointer->state;
    args->grammar_out->word_text = args->grammar_work_state_pointer->word_text;
    args->grammar_out->words = args->grammar_work_state_pointer->words;
    args->grammar_out->name = args->grammar_work_state_pointer->name;
    args->grammar_out->text = args->grammar_work_state_pointer->text;
    reading->full = 0;
    args->grammar_out->ignore_case =
        EMBED_CALL(cli_json_tree_node_type.json_is, CliJsonTreeNodeTypeCfg, .json_read = args->json,
                   .node = EMBED_CALL(cli_json_tree_object.json_member, CliJsonTreeObjectCfg, .json_read = args->json,
                                      .object = args->def, .name = "ignoreCase"),
                   .type = CFG_JSON_TRUE);
    args->grammar_out->per_line =
        EMBED_CALL(cli_json_tree_node_type.json_is, CliJsonTreeNodeTypeCfg, .json_read = args->json,
                   .node = EMBED_CALL(cli_json_tree_object.json_member, CliJsonTreeObjectCfg, .json_read = args->json,
                                      .object = args->def, .name = "perLine"),
                   .type = CFG_JSON_TRUE);
    reading->brackets = EMBED_CALL(cli_json_tree_object.json_member, CliJsonTreeObjectCfg, .json_read = args->json,
                                   .object = args->def, .name = "brackets");
    unsigned long long bracket_size = 0ULL;
    const char *const bracket_name =
        EMBED_CALL(cli_json_tree_node_length.json_string, CliJsonTreeNodeLengthCfg, .json_read = args->json,
                   .node = EMBED_CALL(cli_json_tree_object.json_member, CliJsonTreeObjectCfg, .json_read = args->json,
                                      .object = args->def, .name = "bracketToken"),
                   .length_pointer = &bracket_size);
    VerbaLinea bracket_line = {reading->bracket_name, sizeof(reading->bracket_name), 0ULL};
    if ((bracket_name != NULL) && (bracket_size != 0ULL))
    {
        mmgr_line_put_n(&bracket_line, bracket_name, bracket_size);
    }
    else
    {
        mmgr_line_put(&bracket_line, "delimiter.bracket");
    }
    (void)mmgr_line_finish(&bracket_line);
    EMBED_CALL(cli_words_read, HighlightCtx, .reading = reading, .grammar = args->grammar_out, .json = args->json,
               .def = args->def);
    const unsigned int tokenizer = EMBED_CALL(cli_json_tree_object.json_member, CliJsonTreeObjectCfg,
                                              .json_read = args->json, .object = args->def, .name = "tokenizer");
    if (!EMBED_CALL(cli_json_tree_node_type.json_is, CliJsonTreeNodeTypeCfg, .json_read = args->json, .node = tokenizer,
                    .type = CFG_JSON_OBJECT))
    {
        mmgr_line_put(args->err_msg, cli_message("highlight.grammar-no-tokenizer"));
        return 0;
    }
    args->grammar_out->name[0] = EMBED_CALL(cli_text, HighlightCtx, .reading = reading, .grammar = args->grammar_out,
                                            .text = "", .length = 0u, .lower = 0);
    args->grammar_out->names = 1u;
    unsigned int own = 0u;
    for (unsigned int state = args->json->node[tokenizer].first; state != CLI_JSON_NONE;
         state = args->json->node[state].next)
    {
        if (!EMBED_CALL(cli_json_tree_node_type.json_is, CliJsonTreeNodeTypeCfg, .json_read = args->json, .node = state,
                        .type = CFG_JSON_ARRAY))
        {
            mmgr_line_put(args->err_msg, cli_message("highlight.state-not-list"));
            return 0;
        }
        if (args->grammar_out->states >= reading->read->states_max)
        {
            reading->full = 1;
            break;
        }
        const char *const name = args->json->text + args->json->node[state].key;
        CliHighlightList *const entry = &reading->read->own_state[args->grammar_out->states];
        entry->name =
            EMBED_CALL(cli_text, HighlightCtx, .reading = reading, .grammar = args->grammar_out, .text = name,
                       .length = cellul.len(&(CatenaFinitaCfg){.src = name, .cap = CLI_POOL_BYTES}), .lower = 0);
        entry->first = own;
        for (unsigned int rule = args->json->node[state].first; rule != CLI_JSON_NONE;
             rule = args->json->node[rule].next)
        {
            if (!EMBED_CALL(cli_rule_read, HighlightCtx, .reading = reading, .grammar = args->grammar_out,
                            .json = args->json, .value = rule, .own = &own, .err_msg = args->err_msg))
            {
                return 0;
            }
        }
        entry->count = own - entry->first;
        args->grammar_out->states += 1u;
    }
    for (unsigned int state = 0u; state < args->grammar_out->states; state += 1u)
    {
        unsigned int seen[CLI_GRAMMAR_DEPTH];
        seen[0] = reading->read->own_state[state].name;
        args->grammar_out->state[state].name = reading->read->own_state[state].name;
        args->grammar_out->state[state].close = CLI_HIGHLIGHT_NONE;
        args->grammar_out->state[state].begins = 0;
        args->grammar_out->state[state].first = args->grammar_out->listing_count;
        EMBED_CALL(cli_on_expand, HighlightCtx, .reading = reading, .grammar = args->grammar_out, .state = state,
                   .seen = seen, .depth = 1u);
        args->grammar_out->state[state].count =
            args->grammar_out->listing_count - args->grammar_out->state[state].first;
        // the characters that a rule of the state that colors or changes the state starts at, with each such rule's
        // first characters joined. Also whether any takes nothing. A rule with the plain token and no next is a skip,
        // the same as a stride over its characters as plain. It joins nothing
        RegexpFirst *const starts = &args->grammar_out->state[state].starts;
        starts->ascii_set[0] = 0ULL;
        starts->ascii_set[1] = 0ULL;
        starts->other = 0;
        starts->empty = 0;
        for (unsigned int each = 0u; each < args->grammar_out->state[state].count; each += 1u)
        {
            const CliHighlightRule *const rule =
                &args->grammar_out->rule[args->grammar_out->list_entries[args->grammar_out->state[state].first + each]];
            const CliHighlightToken *const token =
                (rule->token != CLI_HIGHLIGHT_NONE) ? &args->grammar_out->token[rule->token] : NULL;
            const int plain = (token == NULL) || ((token->type == CLI_TOKEN_NAME) && (token->name == 0u));
            if (plain && (rule->next == CLI_HIGHLIGHT_NONE) && !rule->first.empty)
            {
                continue;
            }
            starts->ascii_set[0] |= rule->first.ascii_set[0];
            starts->ascii_set[1] |= rule->first.ascii_set[1];
            starts->other |= rule->first.other;
            starts->empty |= rule->first.empty;
        }
        // the ASCII characters among them as the table the colorer's stride reads, one byte a character
        for (unsigned int byte = 0u; byte < 128u; byte += 1u)
        {
            args->grammar_out->state[state].starts_at[byte] =
                (unsigned char)((starts->ascii_set[byte / 64u] >> (byte % 64u)) & 1ULL);
        }
    }
    if (!EMBED_CALL(cli_indent_read, HighlightCtx, .reading = reading, .grammar = args->grammar_out, .json = args->json,
                    .indent = EMBED_CALL(cli_json_tree_object.json_member, CliJsonTreeObjectCfg,
                                         .json_read = args->json, .object = args->def, .name = "indent"),
                    .err_msg = args->err_msg))
    {
        return 0;
    }
    // the call reads each case's text once here: `@default` is the fallback, and a text that starts with `@` names a
    // word list
    for (unsigned int at = 0u; at < args->grammar_out->case_count; at += 1u)
    {
        CliHighlightCase *const entry = &args->grammar_out->cases[at];
        const char *const key = (entry->key != CLI_HIGHLIGHT_NONE) ? args->grammar_out->text + entry->key : "";
        entry->fallback = cellul.eq(&(CatenaFinitaCfg){.src = key, .other = "@default", .cap = CLI_POOL_BYTES});
        entry->list = CLI_HIGHLIGHT_NONE;
        for (unsigned int list = 0u; !entry->fallback && (key[0] == '@') && (list < args->grammar_out->word_lists);
             list += 1u)
        {
            if (cellul.eq(&(CatenaFinitaCfg){.src = args->grammar_out->text + args->grammar_out->words[list].name,
                                             .other = key + 1,
                                             .cap = CLI_POOL_BYTES}))
            {
                entry->list = list;
                break;
            }
        }
    }
    if (reading->full)
    {
        mmgr_line_put(args->err_msg, cli_message("highlight.grammar-contains-more-than"));
        return 0;
    }
    return 1;
}
