// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// highlight_store.c: the stored grammars, each a movable cell of its own under its key. The call gives a cell back when
// another grammar takes its place. Also a grammar read, and lines colored by the grammar stored under a key.
//
// The call takes the lock to find the grammar and to store one, and never as it colors lines. A coloring copies the
// grammar it reads into a temporary cell of its own. It works in a work state that it claims by a mark. Thus as many
// colorings run at once as threads ask for them. The cells are the one cellblock's, counted to the grammars' own mark,
// which their report gives.
#include "../code/symbols.h"
#include "../command_line/callback_cfg.h"
#include "highlight_internal.h"

// The lines passed over: their state, the lines and their count, and whether the last ends the text. Also where they
// go: the coloring written as JSON into `out`, or each line's leaves passed to `each`. The state that the last ends in
// goes into `ended`
typedef struct
{
    const char *state;
    const char *const *lines;
    unsigned int count;
    int ends;
    VerbaLinea *out;
    CliLeavesEach each;
    void *context;
    VerbaLinea *ended;
} CliColored;
// the grammars stored at max, the list's one cell taken at that
#define CLI_GRAMMARS_MAX 1024u

// A stored grammar: its key, its movable cell and the cell's bytes, and its parts' counts. Also its names table, how
// many names it holds, and the serial of its build. A coloring copies the cell into a temporary cell of its own, and
// sets the parts out over the copy. Thus no pointer reads the cell
typedef struct
{
    char key[CLI_NAME_MAX_LEN];
    int used;
    const CarcerMovableEntry *region;
    unsigned long long size;
    CliGrammar grammar;
    const CarcerMovableEntry *name_table;
    unsigned int name_count;
    unsigned int name_serial;
} CliGrammarEntry;

// the stored grammars, in a movable cell of the entries it fits, and how many it fits. Also the read grammar, and the
// lock that the store and the read of the grammars take. Last, what the grammars and the work states occupy in the
// cellblock
static const CarcerMovableEntry *s_grammars;
static unsigned int s_grammar_capacity;
static CliGrammar s_read;
// the serial of the last names table's build, 0 before the first
static unsigned int s_name_serial;

// The names that a grammar's tokens take, as the call counts and lays them out. They are how many and their bytes so
// far, and the table that holds them, NULL in the count. Last, the offset in it where the names' bytes start
typedef struct
{
    unsigned int count;
    unsigned long long bytes;
    unsigned char *table;
    unsigned long long text_at;
} CliGrammarNamesLaid;

void cli_highlight_cells_usage_write(const CliHighlightCfg *args)
{
    cli_pool_owner_usage_write(g_cli_grammars_owner, args->out);
}

typedef struct
{
    unsigned char *region;
    unsigned long long bytes;
    unsigned long long at;
    CliGrammar *grammar;
    const CliGrammar *read;
    CliGrammar *copy;
    const char *key;
    const CliJson *json;
    unsigned int def;
    CliGrammarWorkState *work_state;
    VerbaLinea *err_msg;
    unsigned long long bound;
    unsigned int limit;
    unsigned char *cell;
    unsigned long long *at_pointer;
    CliHighlightWorkState *highlight_work_state_pointer;
    unsigned char **cell_pointer;
    const char *const *lines;
    unsigned int count;
    const CliColored *colored;
    const CliGrammarEntry *listed;
    CliGrammarEntry *entry_out;
    CliGrammarNamesLaid *laid;
    const char *text;
    unsigned long long size;
    int deep;
    unsigned int depth;
} HighlightStoreCtx;
// a stored grammar's cell copied into a temporary cell, with its parts set out over the copy into `grammar`. The copy,
// for the caller to give back. NULL where the call could not take it, or could not read the cell
static unsigned char *cli_grammar_copied(const HighlightStoreCtx *args);

// a part's bytes rounded up to a whole word
EMBED_INLINE unsigned long long cli_words_get(const HighlightStoreCtx *args)
{
    return (args->bytes + 7ULL) & ~7ULL;
}

// the place `at` bytes into a region, none where the region is none and the call only counts its size
EMBED_INLINE void *cli_position(const HighlightStoreCtx *args)
{
    return (args->region != NULL) ? (void *)(args->region + args->at) : NULL;
}

// each part of a grammar arranged at `region` by its counts, in order, each on a word: the bytes they take
EMBED_INLINE unsigned long long cli_layout(const HighlightStoreCtx *args)
{
    unsigned long long at = 0ULL;
    args->grammar->node = (RegexpNode *)EMBED_CALL(cli_position, HighlightStoreCtx, .region = args->region, .at = at);
    at += EMBED_CALL(cli_words_get, HighlightStoreCtx, .bytes = args->grammar->nodes * sizeof(RegexpNode));
    args->grammar->item = (RegexpItem *)EMBED_CALL(cli_position, HighlightStoreCtx, .region = args->region, .at = at);
    at += EMBED_CALL(cli_words_get, HighlightStoreCtx, .bytes = args->grammar->items * sizeof(RegexpItem));
    args->grammar->part = (unsigned int *)EMBED_CALL(cli_position, HighlightStoreCtx, .region = args->region, .at = at);
    at += EMBED_CALL(cli_words_get, HighlightStoreCtx, .bytes = args->grammar->parts * sizeof(unsigned int));
    args->grammar->part_first =
        (RegexpFirst *)EMBED_CALL(cli_position, HighlightStoreCtx, .region = args->region, .at = at);
    at += EMBED_CALL(cli_words_get, HighlightStoreCtx, .bytes = args->grammar->parts * sizeof(RegexpFirst));
    args->grammar->rule =
        (CliHighlightRule *)EMBED_CALL(cli_position, HighlightStoreCtx, .region = args->region, .at = at);
    at += EMBED_CALL(cli_words_get, HighlightStoreCtx, .bytes = args->grammar->rules * sizeof(CliHighlightRule));
    args->grammar->token =
        (CliHighlightToken *)EMBED_CALL(cli_position, HighlightStoreCtx, .region = args->region, .at = at);
    at += EMBED_CALL(cli_words_get, HighlightStoreCtx, .bytes = args->grammar->tokens * sizeof(CliHighlightToken));
    args->grammar->cases =
        (CliHighlightCase *)EMBED_CALL(cli_position, HighlightStoreCtx, .region = args->region, .at = at);
    at += EMBED_CALL(cli_words_get, HighlightStoreCtx, .bytes = args->grammar->case_count * sizeof(CliHighlightCase));
    args->grammar->list_entries =
        (unsigned int *)EMBED_CALL(cli_position, HighlightStoreCtx, .region = args->region, .at = at);
    at += EMBED_CALL(cli_words_get, HighlightStoreCtx, .bytes = args->grammar->listing_count * sizeof(unsigned int));
    args->grammar->state =
        (CliHighlightList *)EMBED_CALL(cli_position, HighlightStoreCtx, .region = args->region, .at = at);
    at += EMBED_CALL(cli_words_get, HighlightStoreCtx, .bytes = args->grammar->states * sizeof(CliHighlightList));
    args->grammar->word_text =
        (unsigned int *)EMBED_CALL(cli_position, HighlightStoreCtx, .region = args->region, .at = at);
    at += EMBED_CALL(cli_words_get, HighlightStoreCtx, .bytes = args->grammar->word_count * sizeof(unsigned int));
    args->grammar->words =
        (CliHighlightList *)EMBED_CALL(cli_position, HighlightStoreCtx, .region = args->region, .at = at);
    at += EMBED_CALL(cli_words_get, HighlightStoreCtx, .bytes = args->grammar->word_lists * sizeof(CliHighlightList));
    args->grammar->name = (unsigned int *)EMBED_CALL(cli_position, HighlightStoreCtx, .region = args->region, .at = at);
    at += EMBED_CALL(cli_words_get, HighlightStoreCtx, .bytes = args->grammar->names * sizeof(unsigned int));
    args->grammar->text = (char *)EMBED_CALL(cli_position, HighlightStoreCtx, .region = args->region, .at = at);
    at += EMBED_CALL(cli_words_get, HighlightStoreCtx, .bytes = args->grammar->text_size);
    return at;
}

// the grammar read copied into a region arranged at `region`, stored as `copy`
EMBED_INLINE void cli_copy(const HighlightStoreCtx *args)
{
    CliGrammar *copy = args->copy;
    *copy = *args->read;
    EMBED_CALL(cli_layout, HighlightStoreCtx, .grammar = copy, .region = args->region);
    memor.cpy(
        &(MemoriaCfg){.dst = copy->node, .src = args->read->node, .bytes = args->read->nodes * sizeof(RegexpNode)});
    memor.cpy(
        &(MemoriaCfg){.dst = copy->item, .src = args->read->item, .bytes = args->read->items * sizeof(RegexpItem)});
    memor.cpy(
        &(MemoriaCfg){.dst = copy->part, .src = args->read->part, .bytes = args->read->parts * sizeof(unsigned int)});
    memor.cpy(&(MemoriaCfg){
        .dst = copy->part_first, .src = args->read->part_first, .bytes = args->read->parts * sizeof(RegexpFirst)});
    memor.cpy(&(MemoriaCfg){
        .dst = copy->rule, .src = args->read->rule, .bytes = args->read->rules * sizeof(CliHighlightRule)});
    memor.cpy(&(MemoriaCfg){
        .dst = copy->token, .src = args->read->token, .bytes = args->read->tokens * sizeof(CliHighlightToken)});
    memor.cpy(&(MemoriaCfg){
        .dst = copy->cases, .src = args->read->cases, .bytes = args->read->case_count * sizeof(CliHighlightCase)});
    memor.cpy(&(MemoriaCfg){.dst = copy->list_entries,
                            .src = args->read->list_entries,
                            .bytes = args->read->listing_count * sizeof(unsigned int)});
    memor.cpy(&(MemoriaCfg){
        .dst = copy->state, .src = args->read->state, .bytes = args->read->states * sizeof(CliHighlightList)});
    memor.cpy(&(MemoriaCfg){
        .dst = copy->word_text, .src = args->read->word_text, .bytes = args->read->word_count * sizeof(unsigned int)});
    memor.cpy(&(MemoriaCfg){
        .dst = copy->words, .src = args->read->words, .bytes = args->read->word_lists * sizeof(CliHighlightList)});
    memor.cpy(
        &(MemoriaCfg){.dst = copy->name, .src = args->read->name, .bytes = args->read->names * sizeof(unsigned int)});
    memor.cpy(&(MemoriaCfg){.dst = copy->text, .src = args->read->text, .bytes = args->read->text_size});
}

// the list of the stored grammars, taken once at CLI_GRAMMARS_MAX entries with every place empty, where none is. 1, or
// 0 where the cellblock cannot meet it. The call runs under the lock
static int cli_grammars_taken(void)
{
    if (s_grammars != NULL)
    {
        return 1;
    }
    const unsigned long long bytes = (unsigned long long)CLI_GRAMMARS_MAX * sizeof(CliGrammarEntry);
    unsigned char *const zeroes = g_platform_guard->temporary_buf_alloc(bytes, g_cli_grammars_owner);
    const CarcerMovableEntry *const cell =
        (zeroes != NULL) ? g_platform_guard->movable_buf_alloc(bytes, g_cli_grammars_owner) : NULL;
    if (cell == NULL)
    {
        g_platform_guard->persistent_buf_release(zeroes, g_cli_grammars_owner);
        return 0;
    }
    memor.set(&(MemoriaCfg){.dst = zeroes, .val = 0, .bytes = (embed_word)bytes});
    (void)g_platform_guard->movable_buf_write(&(CarcerMovableCfg){.cell = cell, .src = zeroes, .bytes = bytes});
    g_platform_guard->persistent_buf_release(zeroes, g_cli_grammars_owner);
    s_grammars = cell;
    s_grammar_capacity = CLI_GRAMMARS_MAX;
    return 1;
}

// one name counted or laid out, a '.' and `depth` after it where it is a depth's
EMBED_INLINE void cli_grammar_name_lay(const HighlightStoreCtx *args)
{
    char suffix[16];
    VerbaLinea line = {suffix, sizeof(suffix), 0ULL};
    if (args->deep)
    {
        mmgr_line_ch(&line, '.');
        mmgr_line_decimal(&line, args->depth, 1u);
    }
    const unsigned long long suffix_size = mmgr_line_finish(&line);
    CliGrammarNamesLaid *const laid = args->laid;
    if (laid->table != NULL)
    {
        const unsigned long long place = laid->text_at + laid->bytes;
        memor.cpy(&(MemoriaCfg){.dst = laid->table + place, .src = args->text, .bytes = args->size});
        memor.cpy(&(MemoriaCfg){.dst = laid->table + place + args->size, .src = suffix, .bytes = suffix_size});
        laid->table[place + args->size + suffix_size] = 0u;
        // the names' bytes are inside the table, whose size an unsigned int counts
        const unsigned int offset = (unsigned int)place;
        memor.cpy(&(MemoriaCfg){.dst = laid->table + ((unsigned long long)laid->count * sizeof(offset)),
                                .src = &offset,
                                .bytes = sizeof(offset)});
    }
    laid->bytes += args->size + suffix_size + 1ULL;
    laid->count += 1u;
}

// every name of the grammar `read`, counted or laid out. First comes each name in order. Then comes a name for each
// depth of each name that counts a pair's depth. The empty name is the only one where the grammar gives no name
EMBED_INLINE void cli_grammar_names_lay(const HighlightStoreCtx *args)
{
    const CliGrammar *const read = args->read;
    if (read->names == 0u)
    {
        EMBED_CALL(cli_grammar_name_lay, HighlightStoreCtx, .laid = args->laid, .text = "", .size = 0ULL);
        return;
    }
    for (unsigned int at = 0u; at < read->names; at += 1u)
    {
        const char *const name = read->text + read->name[at];
        EMBED_CALL(cli_grammar_name_lay, HighlightStoreCtx, .laid = args->laid, .text = name,
                   .size = cellul.len(&(CatenaFinitaCfg){.src = name, .cap = CLI_POOL_BYTES}));
    }
    for (unsigned int at = 0u; at < read->names; at += 1u)
    {
        const char *const name = read->text + read->name[at];
        if ((EMBED_CALL(cli_symbols_query.name_roles, CliSymbolsQueryCfg, .name = name) & CLI_ROLE_PAIR) == 0u)
        {
            continue;
        }
        const unsigned long long size = cellul.len(&(CatenaFinitaCfg){.src = name, .cap = CLI_POOL_BYTES});
        for (unsigned int depth = 0u; depth < CLI_HIGHLIGHT_DEPTHS; depth += 1u)
        {
            EMBED_CALL(cli_grammar_name_lay, HighlightStoreCtx, .laid = args->laid, .text = name, .size = size,
                       .deep = 1, .depth = depth);
        }
    }
}

// the names table of the grammar `read`, laid out in a movable cell with its size. It holds the place of each name,
// then the names, each with a 0 at its end. The entry `entry_out` takes the table, its count and a new serial. 1, or 0
// where the cellblock cannot meet it
EMBED_INLINE int cli_grammar_names_build(const HighlightStoreCtx *args)
{
    CliGrammarNamesLaid counted = {0u, 0ULL, NULL, 0ULL};
    EMBED_CALL(cli_grammar_names_lay, HighlightStoreCtx, .read = args->read, .laid = &counted);
    const unsigned long long text_at = (unsigned long long)counted.count * sizeof(unsigned int);
    const unsigned long long bytes = text_at + counted.bytes;
    unsigned char *const table = g_platform_guard->temporary_buf_alloc(bytes, g_cli_grammars_owner);
    const CarcerMovableEntry *const cell =
        (table != NULL) ? g_platform_guard->movable_buf_alloc(bytes, g_cli_grammars_owner) : NULL;
    if (cell != NULL)
    {
        CliGrammarNamesLaid laid = {0u, 0ULL, table, text_at};
        EMBED_CALL(cli_grammar_names_lay, HighlightStoreCtx, .read = args->read, .laid = &laid);
        (void)g_platform_guard->movable_buf_write(&(CarcerMovableCfg){.cell = cell, .src = table, .bytes = bytes});
        s_name_serial += 1u;
        args->entry_out->name_table = cell;
        args->entry_out->name_count = laid.count;
        args->entry_out->name_serial = s_name_serial;
    }
    g_platform_guard->persistent_buf_release(table, g_cli_grammars_owner);
    return cell != NULL;
}

// the grammar at `def`, read into `capacity` and stored under `key` in a cell of its own. The call first takes out of
// its place one that the store held there before. 1, or 0 with why
EMBED_INLINE int cli_grammar_store(const HighlightStoreCtx *args)
{
    const CliJson *json = args->json;
    unsigned int def = args->def;
    CliGrammarWorkState *work_state = args->work_state;
    VerbaLinea *err_msg = args->err_msg;
    if (!EMBED_CALL(cli_highlight_json_internal.read, CliHighlightJsonCtx, .json = json, .def = def,
                    .grammar_work_state_pointer = work_state, .grammar_out = &s_read, .err_msg = err_msg))
    {
        return 0;
    }
    CliGrammar positioned = s_read;
    const unsigned long long size = EMBED_CALL(cli_layout, HighlightStoreCtx, .grammar = &positioned, .region = NULL);
    if (!cli_grammars_taken())
    {
        mmgr_line_put(err_msg, "the grammars stored take more than impero supports");
        return 0;
    }
    unsigned int entry_at = s_grammar_capacity;
    unsigned int free_at = s_grammar_capacity;
    for (unsigned int at = 0u; at < s_grammar_capacity; at += 1u)
    {
        CliGrammarEntry listed = {0};
        (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){
            .cell = s_grammars, .offset = (embed_word)at * sizeof(listed), .dst = &listed, .bytes = sizeof(listed)});
        entry_at = (listed.used &&
                    (cellul.eq(&(CatenaFinitaCfg){.src = listed.key, .other = args->key, .cap = CLI_POOL_BYTES})))
                       ? at
                       : entry_at;
        free_at = (!listed.used && (free_at == s_grammar_capacity)) ? at : free_at;
    }
    if (entry_at != s_grammar_capacity)
    {
        CliGrammarEntry listed = {0};
        (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){.cell = s_grammars,
                                                                     .offset = (embed_word)entry_at * sizeof(listed),
                                                                     .dst = &listed,
                                                                     .bytes = sizeof(listed)});
        (void)g_platform_guard->movable_buf_release(listed.region, g_cli_grammars_owner);
        (void)g_platform_guard->movable_buf_release(listed.name_table, g_cli_grammars_owner);
        listed.name_table = NULL;
        listed.used = 0;
        listed.region = NULL;
        (void)g_platform_guard->movable_buf_write(
            &(CarcerMovableCfg){.cell = s_grammars,
                                .offset = (embed_word)entry_at * sizeof(CliGrammarEntry),
                                .src = &listed,
                                .bytes = sizeof(CliGrammarEntry)});
        free_at = entry_at;
    }
    if (cellul.len(&(CatenaFinitaCfg){.src = args->key, .cap = CLI_POOL_BYTES}) >= CLI_NAME_MAX_LEN)
    {
        mmgr_line_put(err_msg, "a grammar's key is longer than impero supports");
        return 0;
    }
    if (free_at == s_grammar_capacity)
    {
        mmgr_line_put(err_msg, "the grammars stored take more than impero supports");
        return 0;
    }
    // the parts arranged in a temporary cell, then written whole into a movable cell sized to them
    unsigned char *const arranged = g_platform_guard->temporary_buf_alloc(size, g_cli_grammars_owner);
    const CarcerMovableEntry *const region =
        (arranged != NULL) ? g_platform_guard->movable_buf_alloc(size, g_cli_grammars_owner) : NULL;
    if (region == NULL)
    {
        g_platform_guard->persistent_buf_release(arranged, g_cli_grammars_owner);
        mmgr_line_put(err_msg, "the grammars stored take more than impero supports");
        return 0;
    }
    CliGrammarEntry grammar;
    memor.set(&(MemoriaCfg){.dst = &grammar, .val = 0, .bytes = sizeof(grammar)});
    memor.cpy(&(MemoriaCfg){.dst = grammar.key,
                            .src = args->key,
                            .bytes = cellul.len(&(CatenaFinitaCfg){.src = args->key, .cap = CLI_POOL_BYTES}) + 1u});
    grammar.region = region;
    grammar.size = size;
    if (!EMBED_CALL(cli_grammar_names_build, HighlightStoreCtx, .read = &s_read, .entry_out = &grammar))
    {
        (void)g_platform_guard->movable_buf_release(region, g_cli_grammars_owner);
        g_platform_guard->persistent_buf_release(arranged, g_cli_grammars_owner);
        mmgr_line_put(err_msg, "the grammars stored take more than impero supports");
        return 0;
    }
    EMBED_CALL(cli_copy, HighlightStoreCtx, .read = &s_read, .region = arranged, .copy = &grammar.grammar);
    (void)g_platform_guard->movable_buf_write(&(CarcerMovableCfg){.cell = region, .src = arranged, .bytes = size});
    g_platform_guard->persistent_buf_release(arranged, g_cli_grammars_owner);
    // the entry retains the parts' counts; a reader positions the pointers out over its own copy
    grammar.grammar = positioned;
    grammar.used = 1;
    (void)g_platform_guard->movable_buf_write(
        &(CarcerMovableCfg){.cell = s_grammars,
                            .offset = (embed_word)free_at * sizeof(CliGrammarEntry),
                            .src = &grammar,
                            .bytes = sizeof(CliGrammarEntry)});
    return 1;
}

static unsigned char *cli_grammar_copied(const HighlightStoreCtx *args)
{
    unsigned char *const copy = g_platform_guard->temporary_buf_alloc(args->listed->size, g_cli_grammars_owner);
    if (copy == NULL)
    {
        return NULL;
    }
    if (!g_platform_guard->movable_buf_read(
            &(CarcerMovableCfg){.cell = args->listed->region, .dst = copy, .bytes = args->listed->size}))
    {
        g_platform_guard->persistent_buf_release(copy, g_cli_grammars_owner);
        return NULL;
    }
    *args->grammar = args->listed->grammar;
    (void)EMBED_CALL(cli_layout, HighlightStoreCtx, .grammar = args->grammar, .region = copy);
    return copy;
}

// a part's count as the grammar's JSON bounds it, no more than the part's limit
EMBED_INLINE unsigned int cli_bound(const HighlightStoreCtx *args)
{
    // a count no more than the limit, which an unsigned int stores
    return (args->bound < args->limit) ? (unsigned int)args->bound : args->limit;
}

// a work state's part of `bytes`, placed `*at` bytes into its cell. None where the cell is none and the call only
// counts the work state's size. `*at` moves past it to the next word
EMBED_INLINE void *cli_work_state_part(const HighlightStoreCtx *args)
{
    unsigned long long *at = args->at_pointer;
    void *const part = EMBED_CALL(cli_position, HighlightStoreCtx, .region = args->cell, .at = *at);
    *at += cli_words_get(args);
    return part;
}

// each part of a read's work state placed in `cell` in order, at the counts the work state contains: the bytes they
// take
EMBED_INLINE unsigned long long cli_grammar_parts(const HighlightStoreCtx *args)
{
    unsigned long long at = 0ULL;
    args->work_state->node = EMBED_CALL(cli_work_state_part, HighlightStoreCtx, .cell = args->cell, .at_pointer = &at,
                                        .bytes = args->work_state->nodes_max * sizeof(RegexpNode));
    args->work_state->item = EMBED_CALL(cli_work_state_part, HighlightStoreCtx, .cell = args->cell, .at_pointer = &at,
                                        .bytes = args->work_state->items_max * sizeof(RegexpItem));
    args->work_state->part = EMBED_CALL(cli_work_state_part, HighlightStoreCtx, .cell = args->cell, .at_pointer = &at,
                                        .bytes = args->work_state->parts_max * sizeof(unsigned int));
    args->work_state->part_first =
        EMBED_CALL(cli_work_state_part, HighlightStoreCtx, .cell = args->cell, .at_pointer = &at,
                   .bytes = args->work_state->parts_max * sizeof(RegexpFirst));
    args->work_state->rule = EMBED_CALL(cli_work_state_part, HighlightStoreCtx, .cell = args->cell, .at_pointer = &at,
                                        .bytes = args->work_state->rules_max * sizeof(CliHighlightRule));
    args->work_state->token = EMBED_CALL(cli_work_state_part, HighlightStoreCtx, .cell = args->cell, .at_pointer = &at,
                                         .bytes = args->work_state->tokens_max * sizeof(CliHighlightToken));
    args->work_state->cases = EMBED_CALL(cli_work_state_part, HighlightStoreCtx, .cell = args->cell, .at_pointer = &at,
                                         .bytes = args->work_state->tokens_max * sizeof(CliHighlightCase));
    args->work_state->list_entries =
        EMBED_CALL(cli_work_state_part, HighlightStoreCtx, .cell = args->cell, .at_pointer = &at,
                   .bytes = args->work_state->listing_max * sizeof(unsigned int));
    args->work_state->state = EMBED_CALL(cli_work_state_part, HighlightStoreCtx, .cell = args->cell, .at_pointer = &at,
                                         .bytes = args->work_state->states_max * sizeof(CliHighlightList));
    args->work_state->word_text =
        EMBED_CALL(cli_work_state_part, HighlightStoreCtx, .cell = args->cell, .at_pointer = &at,
                   .bytes = args->work_state->words_max * sizeof(unsigned int));
    args->work_state->words = EMBED_CALL(cli_work_state_part, HighlightStoreCtx, .cell = args->cell, .at_pointer = &at,
                                         .bytes = args->work_state->word_lists_max * sizeof(CliHighlightList));
    args->work_state->name = EMBED_CALL(cli_work_state_part, HighlightStoreCtx, .cell = args->cell, .at_pointer = &at,
                                        .bytes = args->work_state->names_max * sizeof(unsigned int));
    args->work_state->text = EMBED_CALL(cli_work_state_part, HighlightStoreCtx, .cell = args->cell, .at_pointer = &at,
                                        .bytes = args->work_state->text_max);
    args->work_state->own = EMBED_CALL(cli_work_state_part, HighlightStoreCtx, .cell = args->cell, .at_pointer = &at,
                                       .bytes = args->work_state->own_max * sizeof(unsigned int));
    args->work_state->own_state =
        EMBED_CALL(cli_work_state_part, HighlightStoreCtx, .cell = args->cell, .at_pointer = &at,
                   .bytes = args->work_state->states_max * sizeof(CliHighlightList));
    args->work_state->pattern = EMBED_CALL(cli_work_state_part, HighlightStoreCtx, .cell = args->cell,
                                           .at_pointer = &at, .bytes = sizeof(RegexpWorkState));
    return at;
}

// The parts of a read's work state at the sizes that the grammar's JSON bounds, with its `nodes` and the `used` bytes
// of its texts:
//
// - a pattern's nodes and parts: no more than three for each of its characters, and one more.
// - its items: no more than its characters.
// - rules, own entries, states, words and their lists: no more than the JSON's nodes. Tokens are two for each, and
//   names one more.
// - the texts: no more than four bytes for each byte, and a terminator each.
// - the listed rules, which a state's includes repeat, at their limit.
//
// The work state is one cell. A first pass over its parts gives its size, and a second places them in it. The cell, for
// the caller to give back, or NULL where the cellblock cannot meet it
EMBED_INLINE unsigned char *cli_grammar_capacity(const HighlightStoreCtx *args)
{
    const unsigned long long nodes = args->json->nodes;
    const unsigned long long bytes = args->json->used;
    args->work_state->nodes_max =
        EMBED_CALL(cli_bound, HighlightStoreCtx, .bound = 3ULL * (bytes + nodes), .limit = CLI_GRAMMAR_NODES);
    args->work_state->items_max = EMBED_CALL(cli_bound, HighlightStoreCtx, .bound = bytes, .limit = CLI_GRAMMAR_ITEMS);
    args->work_state->parts_max =
        EMBED_CALL(cli_bound, HighlightStoreCtx, .bound = 3ULL * (bytes + nodes), .limit = CLI_GRAMMAR_PARTS);
    args->work_state->rules_max = EMBED_CALL(cli_bound, HighlightStoreCtx, .bound = nodes, .limit = CLI_GRAMMAR_RULES);
    args->work_state->tokens_max =
        EMBED_CALL(cli_bound, HighlightStoreCtx, .bound = 2ULL * nodes, .limit = CLI_GRAMMAR_TOKENS);
    args->work_state->listing_max = CLI_GRAMMAR_LISTING;
    args->work_state->states_max =
        EMBED_CALL(cli_bound, HighlightStoreCtx, .bound = nodes, .limit = CLI_GRAMMAR_STATES);
    args->work_state->words_max = EMBED_CALL(cli_bound, HighlightStoreCtx, .bound = nodes, .limit = CLI_GRAMMAR_WORDS);
    args->work_state->word_lists_max =
        EMBED_CALL(cli_bound, HighlightStoreCtx, .bound = nodes, .limit = CLI_GRAMMAR_WORD_LISTS);
    args->work_state->names_max =
        EMBED_CALL(cli_bound, HighlightStoreCtx, .bound = nodes + 1ULL, .limit = CLI_GRAMMAR_NAMES);
    args->work_state->own_max = EMBED_CALL(cli_bound, HighlightStoreCtx, .bound = nodes, .limit = CLI_GRAMMAR_OWN);
    args->work_state->text_max =
        EMBED_CALL(cli_bound, HighlightStoreCtx, .bound = (4ULL * bytes) + nodes + 1ULL, .limit = CLI_GRAMMAR_TEXT);
    unsigned char *const cell = g_platform_guard->temporary_buf_alloc(
        EMBED_CALL(cli_grammar_parts, HighlightStoreCtx, .work_state = args->work_state, .cell = NULL),
        g_cli_grammars_owner);
    if (cell != NULL)
    {
        (void)EMBED_CALL(cli_grammar_parts, HighlightStoreCtx, .work_state = args->work_state, .cell = cell);
    }
    return cell;
}

// each part of a coloring's work state placed in `cell` in order, at the counts the work state contains: the bytes they
// take
EMBED_INLINE unsigned long long cli_coloring_parts(const HighlightStoreCtx *args)
{
    unsigned long long at = 0ULL;
    args->highlight_work_state_pointer->characters =
        EMBED_CALL(cli_work_state_part, HighlightStoreCtx, .cell = args->cell, .at_pointer = &at,
                   .bytes = args->highlight_work_state_pointer->max * sizeof(unsigned int));
    args->highlight_work_state_pointer->cols =
        EMBED_CALL(cli_work_state_part, HighlightStoreCtx, .cell = args->cell, .at_pointer = &at,
                   .bytes = (args->highlight_work_state_pointer->max + 1ULL) * sizeof(unsigned int));
    // a run for each character, one past the colored part, and one for an empty line. Also a mark for each stacked
    // state, and one more
    args->highlight_work_state_pointer->run_col = EMBED_CALL(
        cli_work_state_part, HighlightStoreCtx, .cell = args->cell, .at_pointer = &at,
        .bytes = (args->highlight_work_state_pointer->max + 3ULL + CLI_HIGHLIGHT_STACK) * sizeof(unsigned int));
    args->highlight_work_state_pointer->run_name = EMBED_CALL(
        cli_work_state_part, HighlightStoreCtx, .cell = args->cell, .at_pointer = &at,
        .bytes = (args->highlight_work_state_pointer->max + 3ULL + CLI_HIGHLIGHT_STACK) * sizeof(unsigned int));
    args->highlight_work_state_pointer->stack =
        EMBED_CALL(cli_work_state_part, HighlightStoreCtx, .cell = args->cell, .at_pointer = &at,
                   .bytes = (unsigned long long)CLI_HIGHLIGHT_STACK * CLI_NAME_MAX_LEN);
    args->highlight_work_state_pointer->picked =
        EMBED_CALL(cli_work_state_part, HighlightStoreCtx, .cell = args->cell, .at_pointer = &at,
                   .bytes = (4ULL * args->highlight_work_state_pointer->max) + 1ULL);
    args->highlight_work_state_pointer->key =
        EMBED_CALL(cli_work_state_part, HighlightStoreCtx, .cell = args->cell, .at_pointer = &at,
                   .bytes = (4ULL * args->highlight_work_state_pointer->max) + 1ULL);
    args->highlight_work_state_pointer->endings =
        EMBED_CALL(cli_work_state_part, HighlightStoreCtx, .cell = args->cell, .at_pointer = &at,
                   .bytes = args->highlight_work_state_pointer->endings_size);
    return at;
}

// the work state of a coloring of `count` lines, taken in one cell as the coloring begins. It is as wide as the longest
// line's characters. A line's characters are no more than its bytes, nor than the limit of a line's read. A first pass
// over its parts gives its size, and a second places them in it. The work state, with its cell into `*cell` for the
// coloring to give back as it ends. NULL where the cellblock cannot meet it
EMBED_INLINE CliHighlightWorkState *cli_coloring_capacity(const HighlightStoreCtx *args)
{
    unsigned char **cell = args->cell_pointer;
    unsigned int count = args->count;
    unsigned long long max = 0ULL;
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        const unsigned long long bytes = cellul.len(&(CatenaFinitaCfg){.src = args->lines[at], .cap = CLI_POOL_BYTES});
        max = (bytes > max) ? bytes : max;
    }
    args->highlight_work_state_pointer->max = (max < CLI_HIGHLIGHT_CHARACTERS) ? max : CLI_HIGHLIGHT_CHARACTERS;
    args->highlight_work_state_pointer->count = count;
    // each line's ending, and the byte the endings reserve back for their terminator
    args->highlight_work_state_pointer->endings_size =
        (args->highlight_work_state_pointer->count * CLI_HIGHLIGHT_ENDING) + 1ULL;
    *cell = g_platform_guard->temporary_buf_alloc(
        EMBED_CALL(cli_coloring_parts, HighlightStoreCtx,
                   .highlight_work_state_pointer = args->highlight_work_state_pointer, .cell = NULL),
        g_cli_grammars_owner);
    if (*cell == NULL)
    {
        return NULL;
    }
    (void)EMBED_CALL(cli_coloring_parts, HighlightStoreCtx,
                     .highlight_work_state_pointer = args->highlight_work_state_pointer, .cell = *cell);
    return args->highlight_work_state_pointer;
}

int cli_highlight_store(const CliHighlightKeyJsonCfg *args)
{
    CliGrammarWorkState work_state;
    unsigned char *const cell =
        EMBED_CALL(cli_grammar_capacity, HighlightStoreCtx, .work_state = &work_state, .json = args->json);
    const int stored =
        (cell != NULL) && EMBED_CALL(cli_grammar_store, HighlightStoreCtx, .key = args->key, .json = args->json,
                                     .def = args->def, .work_state = &work_state, .err_msg = args->err_msg);
    g_platform_guard->persistent_buf_release(cell, g_cli_grammars_owner);
    if (cell == NULL)
    {
        mmgr_line_put(args->err_msg, "no capacity to read a grammar into");
    }
    return stored;
}

// the place of the grammar stored under `key`, s_grammar_capacity where none is; under the lock
EMBED_INLINE unsigned int cli_grammar_entry_get(const HighlightStoreCtx *args)
{
    unsigned int entry_at = 0u;
    while (entry_at < s_grammar_capacity)
    {
        CliGrammarEntry listed = {0};
        (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){.cell = s_grammars,
                                                                     .offset = (embed_word)entry_at * sizeof(listed),
                                                                     .dst = &listed,
                                                                     .bytes = sizeof(listed)});
        if (listed.used &&
            (cellul.eq(&(CatenaFinitaCfg){.src = listed.key, .other = args->key, .cap = CLI_POOL_BYTES})))
        {
            break;
        }
        entry_at += 1u;
    }
    return entry_at;
}

// the lines colored with the grammar stored under `key`, as `colored` says where they go. The call takes the lock to
// find the grammar and copy it into a temporary cell. It colors the lines in a work state that it claims with no lock.
// 1, or 0 with why
static int cli_color(const HighlightStoreCtx *args)
{
    const unsigned int entry_at = cli_grammar_entry_get(args);
    const int has_entry = entry_at != s_grammar_capacity;
    unsigned char *region = NULL;
    CliGrammar grammar;
    if (has_entry)
    {
        CliGrammarEntry listed = {0};
        (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){.cell = s_grammars,
                                                                     .offset = (embed_word)entry_at * sizeof(listed),
                                                                     .dst = &listed,
                                                                     .bytes = sizeof(listed)});
        region = EMBED_CALL(cli_grammar_copied, HighlightStoreCtx, .listed = &listed, .grammar = &grammar);
    }
    if (!has_entry)
    {
        mmgr_line_put(args->err_msg, "no grammar is stored under ");
        mmgr_line_put(args->err_msg, args->key);
        return 0;
    }
    if (region == NULL)
    {
        mmgr_line_put(args->err_msg, "the grammar's copy could not be taken");
        return 0;
    }
    CliHighlightWorkState reserved;
    unsigned char *cell = NULL;
    CliHighlightWorkState *const work_state =
        EMBED_CALL(cli_coloring_capacity, HighlightStoreCtx, .highlight_work_state_pointer = &reserved,
                   .cell_pointer = &cell, .lines = args->colored->lines, .count = args->colored->count);
    if ((work_state != NULL) && (args->colored->each != NULL))
    {
        EMBED_CALL(cli_highlight_capacity_state_internal.leaves_get, CliHighlightWorkStateStateCtx, .grammar = &grammar,
                   .work_state = work_state, .state = args->colored->state, .lines = args->colored->lines,
                   .count = args->colored->count, .ends = args->colored->ends, .each = args->colored->each,
                   .context = args->colored->context, .ended = args->colored->ended);
    }
    else if (work_state != NULL)
    {
        EMBED_CALL(cli_highlight_capacity_internal.lines, CliHighlightWorkStateCtx, .grammar = &grammar,
                   .work_state = work_state, .state = args->colored->state, .lines = args->colored->lines,
                   .count = args->colored->count, .out = args->colored->out);
    }
    g_platform_guard->persistent_buf_release(cell, g_cli_grammars_owner);
    g_platform_guard->persistent_buf_release(region, g_cli_grammars_owner);
    if (work_state == NULL)
    {
        mmgr_line_put(args->err_msg, "the coloring could not be taken");
        return 0;
    }
    return 1;
}

int cli_highlight_color(const CliHighlightKeyErrMsgCfg *args)
{
    const CliColored colored = {args->state, args->lines, args->count, 0, args->out, NULL, NULL, NULL};
    return EMBED_CALL(cli_color, HighlightStoreCtx, .key = args->key, .colored = &colored, .err_msg = args->err_msg);
}

int cli_highlight_leaves(const CliHighlightKeyCfg *args)
{
    const CliColored colored = {args->state, args->lines, args->count,   args->ends,
                                NULL,        args->each,  args->context, args->ended};
    return EMBED_CALL(cli_color, HighlightStoreCtx, .key = args->key, .colored = &colored, .err_msg = args->err_msg);
}

unsigned int cli_highlight_names_each(const CliHighlightKeyContextCfg *args)
{
    const unsigned int entry_at = EMBED_CALL(cli_grammar_entry_get, HighlightStoreCtx, .key = args->key);
    if (entry_at == s_grammar_capacity)
    {
        return 0u;
    }
    CliGrammarEntry listed = {0};
    (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){
        .cell = s_grammars, .offset = (embed_word)entry_at * sizeof(listed), .dst = &listed, .bytes = sizeof(listed)});
    CliGrammar grammar;
    unsigned char *const region =
        EMBED_CALL(cli_grammar_copied, HighlightStoreCtx, .listed = &listed, .grammar = &grammar);
    if (region == NULL)
    {
        return 0u;
    }
    for (unsigned int at = 0u; at < grammar.names; at += 1u)
    {
        EMBED_CALL(args->each_name_each, CliNameEachCfg, .context = args->context, .place = at,
                   .name = grammar.text + grammar.name[at]);
    }
    g_platform_guard->persistent_buf_release(region, g_cli_grammars_owner);
    return grammar.names;
}

// the entry of the grammar stored under `key`, read into `entry_out`. 1, or 0 where the store holds no grammar with a
// names table there
EMBED_INLINE int cli_grammar_listed(const HighlightStoreCtx *args)
{
    const unsigned int entry_at = EMBED_CALL(cli_grammar_entry_get, HighlightStoreCtx, .key = args->key);
    if (entry_at == s_grammar_capacity)
    {
        return 0;
    }
    (void)g_platform_guard->movable_buf_read(
        &(CarcerMovableCfg){.cell = s_grammars,
                            .offset = (embed_word)entry_at * sizeof(CliGrammarEntry),
                            .dst = args->entry_out,
                            .bytes = sizeof(CliGrammarEntry)});
    return args->entry_out->name_table != NULL;
}

unsigned int cli_highlight_names_count(const CliHighlightNamesCfg *args)
{
    CliGrammarEntry listed = {0};
    const int stored = EMBED_CALL(cli_grammar_listed, HighlightStoreCtx, .key = args->key, .entry_out = &listed);
    if (args->serial != NULL)
    {
        *args->serial = stored ? listed.name_serial : 0u;
    }
    return stored ? listed.name_count : 1u;
}

int cli_highlight_name_read(const CliHighlightNamesCfg *args)
{
    CliGrammarEntry listed = {0};
    if (!EMBED_CALL(cli_grammar_listed, HighlightStoreCtx, .key = args->key, .entry_out = &listed))
    {
        return args->name == 0u;
    }
    if (args->name >= listed.name_count)
    {
        return 0;
    }
    unsigned int place = 0u;
    (void)g_platform_guard->movable_buf_read(
        &(CarcerMovableCfg){.cell = listed.name_table,
                            .offset = (unsigned long long)args->name * sizeof(place),
                            .dst = &place,
                            .bytes = sizeof(place)});
    const unsigned long long length =
        g_platform_guard->movable_buf_measure(&(CarcerMovableCfg){.cell = listed.name_table, .offset = place});
    // the name put after `out` a part at a time through this call's own bytes
    char part[64];
    unsigned long long done = 0ULL;
    while (done < length)
    {
        const unsigned long long taken = ((length - done) < sizeof(part)) ? (length - done) : sizeof(part);
        (void)g_platform_guard->movable_buf_read(
            &(CarcerMovableCfg){.cell = listed.name_table, .offset = place + done, .dst = part, .bytes = taken});
        mmgr_line_put_n(args->out, part, taken);
        done += taken;
    }
    return 1;
}

unsigned int cli_highlight_name_place(const CliHighlightNamesCfg *args)
{
    CliGrammarEntry listed = {0};
    if (!EMBED_CALL(cli_grammar_listed, HighlightStoreCtx, .key = args->key, .entry_out = &listed))
    {
        return (args->text[0] == '\0') ? 0u : 1u;
    }
    const unsigned long long bytes = cellul.len(&(CatenaFinitaCfg){.src = args->text, .cap = CLI_POOL_BYTES}) + 1ULL;
    for (unsigned int at = 0u; at < listed.name_count; at += 1u)
    {
        unsigned int place = 0u;
        (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){.cell = listed.name_table,
                                                                     .offset = (unsigned long long)at * sizeof(place),
                                                                     .dst = &place,
                                                                     .bytes = sizeof(place)});
        if (g_platform_guard->movable_buf_compare(&(CarcerMovableCfg){
                .cell = listed.name_table, .offset = place, .src = args->text, .bytes = bytes}) == 0)
        {
            return at;
        }
    }
    return listed.name_count;
}

void cli_highlight_runs_write(const CliHighlightCfg *args)
{
    mmgr_line_ch(args->out, '[');
    for (unsigned int run = 0u; run < args->leaves->runs; run += 1u)
    {
        mmgr_line_put(args->out, (run != 0u) ? "," : "");
        mmgr_line_decimal(args->out, args->leaves->col[run], 1u);
        mmgr_line_ch(args->out, ',');
        mmgr_line_decimal(args->out, args->leaves->name[run], 1u);
    }
    mmgr_line_ch(args->out, ']');
}

unsigned int cli_highlight_state(const CliHighlightNameCtx *args)
{
    for (unsigned int at = 0u; at < args->grammar->states; at += 1u)
    {
        const char *const named = args->grammar->text + args->grammar->state[at].name;
        if ((cellul.len(&(CatenaFinitaCfg){.src = named, .cap = CLI_POOL_BYTES}) == args->length) &&
            (memor.cmp(&(MemoriaCfg){.src = named, .other = args->name, .bytes = args->length}) == 0))
        {
            return at;
        }
    }
    return CLI_HIGHLIGHT_NONE;
}

int cli_highlight_has_word(const CliHighlightLengthCtx *args)
{
    unsigned int low = 0u;
    unsigned int high = args->list->count;
    while (low < high)
    {
        const unsigned int middle = low + ((high - low) / 2u);
        // the stored word has a terminator, and `word` contains no terminator within its length. Thus a compare over
        // `length` bytes orders a shorter stored word by its terminator, and a longer one by the byte after `length`
        const char *const word_at = args->grammar->text + args->grammar->word_text[args->list->first + middle];
        embed_iword order = memor.cmp(&(MemoriaCfg){.src = word_at, .other = args->word_text, .bytes = args->length});
        if (order == 0)
        {
            if (word_at[args->length] != '\0')
            {
                order = 1;
            }
            else
            {
                order = 0;
            }
        }
        if (order == 0)
        {
            return 1;
        }
        if (order < 0)
        {
            low = middle + 1u;
        }
        else
        {
            high = middle;
        }
    }
    return 0;
}
