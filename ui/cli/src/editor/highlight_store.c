// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// highlight_store.c: the stored grammars, each a movable cell of its own under its key. The call gives a cell back when
// another grammar takes its place. Also a grammar read, and lines colored by the grammar stored under a key.
//
// The stored grammars are one published table. A reader finds a grammar and copies it inside a pass of the table's
// turnstiles, and colors lines with the copy after the pass. A store swaps a new table in, drains the passes, and only
// then gives back what the old table led to. Thus as many colorings run at once as threads ask for them. The cells are
// the one cellblock's, counted to the grammars' own mark, which their report gives.
#include "../../../../includes/base/callback_cfg/callback_cfg.h"
#include "../../../../includes/develop/code/symbols.h"
#include "../../../../includes/text/messages/messages.h"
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
    char key[NAME_MAX_LEN];
    int used;
    const CarcerMovableEntry *region;
    unsigned long long size;
    CliGrammar grammar;
    const CarcerMovableEntry *name_table;
    unsigned int name_count;
    unsigned int name_serial;
} CliGrammarEntry;

// The token of the stored grammars' table, a movable cell of CLI_GRAMMARS_MAX entries, and 0 before the first store.
// The atomic word holds the integer of the token's address. A reader reads the table inside a pass of these
// turnstiles, and no call writes a table after its swap
static embed_atomic_word s_grammars;
static EmbedTurnstiles s_grammars_turnstiles;
// the serial of the last names table's build, 0 before the first. Each build takes the next by one fetch-add
static embed_atomic_u32 s_name_serial;

// the table of the stored grammars as the word holds it now, EMBED_NULL before the first store. The caller is in a pass
static const CarcerMovableEntry *cli_grammars_table(void)
{
    // the atomic word holds the integer of the token's address
    return (const CarcerMovableEntry *)(embed_word)EMBED_CALL(embed_atomic_word_table.load, EmbedAtomicWordLoadCfg,
                                                              .word = &s_grammars);
}

// the entry at `at` of `table` read into `entry_out`, an empty entry where `table` is EMBED_NULL
static void cli_grammars_entry_read(const CarcerMovableEntry *table, unsigned int at, CliGrammarEntry *entry_out)
{
    memor.set(&(MemoriaCfg){.dst = entry_out, .val = 0, .bytes = EMBED_SIZEOF(*entry_out)});
    if (table != EMBED_NULL)
    {
        (void)g_platform_guard->movable_buf_read(
            &(CarcerMovableCfg){.cell = table,
                                .offset = (embed_word)at * EMBED_SIZEOF(*entry_out),
                                .dst = entry_out,
                                .bytes = EMBED_SIZEOF(*entry_out)});
    }
}

// The names that a grammar's tokens take, as the call counts and lays them out. They are how many and their bytes so
// far, and the table that holds them, EMBED_NULL in the count. Last, the offset in it where the names' bytes start
typedef struct
{
    unsigned int count;
    unsigned long long bytes;
    unsigned char *table;
    unsigned long long text_at;
} CliGrammarNamesLaid;

void cli_highlight_cells_usage_write(const CliHighlightCfg *args)
{
    pool_owner_usage_write(g_grammars_owner, args->out);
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
    const Json *json;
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
// for the caller to give back. EMBED_NULL where the call could not take it, or could not read the cell
static unsigned char *cli_grammar_copied(const HighlightStoreCtx *args);

// a part's bytes rounded up to a whole word
EMBED_INLINE unsigned long long cli_words_get(const HighlightStoreCtx *args)
{
    return (args->bytes + 7ULL) & ~7ULL;
}

// the place `at` bytes into a region, none where the region is none and the call only counts its size
EMBED_INLINE void *cli_position(const HighlightStoreCtx *args)
{
    return (args->region != EMBED_NULL) ? (void *)(args->region + args->at) : EMBED_NULL;
}

// each part of a grammar arranged at `region` by its counts, in order, each on a word: the bytes they take
EMBED_INLINE unsigned long long cli_layout(const HighlightStoreCtx *args)
{
    unsigned long long at = 0ULL;
    args->grammar->node = (RegexpNode *)EMBED_CALL(cli_position, HighlightStoreCtx, .region = args->region, .at = at);
    at += EMBED_CALL(cli_words_get, HighlightStoreCtx, .bytes = args->grammar->nodes * EMBED_SIZEOF(RegexpNode));
    args->grammar->item = (RegexpItem *)EMBED_CALL(cli_position, HighlightStoreCtx, .region = args->region, .at = at);
    at += EMBED_CALL(cli_words_get, HighlightStoreCtx, .bytes = args->grammar->items * EMBED_SIZEOF(RegexpItem));
    args->grammar->part = (unsigned int *)EMBED_CALL(cli_position, HighlightStoreCtx, .region = args->region, .at = at);
    at += EMBED_CALL(cli_words_get, HighlightStoreCtx, .bytes = args->grammar->parts * EMBED_SIZEOF(unsigned int));
    args->grammar->part_first =
        (RegexpFirst *)EMBED_CALL(cli_position, HighlightStoreCtx, .region = args->region, .at = at);
    at += EMBED_CALL(cli_words_get, HighlightStoreCtx, .bytes = args->grammar->parts * EMBED_SIZEOF(RegexpFirst));
    args->grammar->rule =
        (CliHighlightRule *)EMBED_CALL(cli_position, HighlightStoreCtx, .region = args->region, .at = at);
    at += EMBED_CALL(cli_words_get, HighlightStoreCtx, .bytes = args->grammar->rules * EMBED_SIZEOF(CliHighlightRule));
    args->grammar->token =
        (CliHighlightToken *)EMBED_CALL(cli_position, HighlightStoreCtx, .region = args->region, .at = at);
    at +=
        EMBED_CALL(cli_words_get, HighlightStoreCtx, .bytes = args->grammar->tokens * EMBED_SIZEOF(CliHighlightToken));
    args->grammar->cases =
        (CliHighlightCase *)EMBED_CALL(cli_position, HighlightStoreCtx, .region = args->region, .at = at);
    at += EMBED_CALL(cli_words_get, HighlightStoreCtx,
                     .bytes = args->grammar->case_count * EMBED_SIZEOF(CliHighlightCase));
    args->grammar->list_entries =
        (unsigned int *)EMBED_CALL(cli_position, HighlightStoreCtx, .region = args->region, .at = at);
    at += EMBED_CALL(cli_words_get, HighlightStoreCtx,
                     .bytes = args->grammar->listing_count * EMBED_SIZEOF(unsigned int));
    args->grammar->state =
        (CliHighlightList *)EMBED_CALL(cli_position, HighlightStoreCtx, .region = args->region, .at = at);
    at += EMBED_CALL(cli_words_get, HighlightStoreCtx, .bytes = args->grammar->states * EMBED_SIZEOF(CliHighlightList));
    args->grammar->word_text =
        (unsigned int *)EMBED_CALL(cli_position, HighlightStoreCtx, .region = args->region, .at = at);
    at += EMBED_CALL(cli_words_get, HighlightStoreCtx, .bytes = args->grammar->word_count * EMBED_SIZEOF(unsigned int));
    args->grammar->words =
        (CliHighlightList *)EMBED_CALL(cli_position, HighlightStoreCtx, .region = args->region, .at = at);
    at += EMBED_CALL(cli_words_get, HighlightStoreCtx,
                     .bytes = args->grammar->word_lists * EMBED_SIZEOF(CliHighlightList));
    args->grammar->name = (unsigned int *)EMBED_CALL(cli_position, HighlightStoreCtx, .region = args->region, .at = at);
    at += EMBED_CALL(cli_words_get, HighlightStoreCtx, .bytes = args->grammar->names * EMBED_SIZEOF(unsigned int));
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
    memor.cpy(&(MemoriaCfg){
        .dst = copy->node, .src = args->read->node, .bytes = args->read->nodes * EMBED_SIZEOF(RegexpNode)});
    memor.cpy(&(MemoriaCfg){
        .dst = copy->item, .src = args->read->item, .bytes = args->read->items * EMBED_SIZEOF(RegexpItem)});
    memor.cpy(&(MemoriaCfg){
        .dst = copy->part, .src = args->read->part, .bytes = args->read->parts * EMBED_SIZEOF(unsigned int)});
    memor.cpy(&(MemoriaCfg){.dst = copy->part_first,
                            .src = args->read->part_first,
                            .bytes = args->read->parts * EMBED_SIZEOF(RegexpFirst)});
    memor.cpy(&(MemoriaCfg){
        .dst = copy->rule, .src = args->read->rule, .bytes = args->read->rules * EMBED_SIZEOF(CliHighlightRule)});
    memor.cpy(&(MemoriaCfg){
        .dst = copy->token, .src = args->read->token, .bytes = args->read->tokens * EMBED_SIZEOF(CliHighlightToken)});
    memor.cpy(&(MemoriaCfg){.dst = copy->cases,
                            .src = args->read->cases,
                            .bytes = args->read->case_count * EMBED_SIZEOF(CliHighlightCase)});
    memor.cpy(&(MemoriaCfg){.dst = copy->list_entries,
                            .src = args->read->list_entries,
                            .bytes = args->read->listing_count * EMBED_SIZEOF(unsigned int)});
    memor.cpy(&(MemoriaCfg){
        .dst = copy->state, .src = args->read->state, .bytes = args->read->states * EMBED_SIZEOF(CliHighlightList)});
    memor.cpy(&(MemoriaCfg){.dst = copy->word_text,
                            .src = args->read->word_text,
                            .bytes = args->read->word_count * EMBED_SIZEOF(unsigned int)});
    memor.cpy(&(MemoriaCfg){.dst = copy->words,
                            .src = args->read->words,
                            .bytes = args->read->word_lists * EMBED_SIZEOF(CliHighlightList)});
    memor.cpy(&(MemoriaCfg){
        .dst = copy->name, .src = args->read->name, .bytes = args->read->names * EMBED_SIZEOF(unsigned int)});
    memor.cpy(&(MemoriaCfg){.dst = copy->text, .src = args->read->text, .bytes = args->read->text_size});
}

// one name counted or laid out, a '.' and `depth` after it where it is a depth's
EMBED_INLINE void cli_grammar_name_lay(const HighlightStoreCtx *args)
{
    char suffix[16];
    VerbaLinea line = {suffix, EMBED_SIZEOF(suffix), 0ULL};
    if (args->deep)
    {
        mmgr_line_ch(&line, '.');
        mmgr_line_decimal(&line, args->depth, 1u);
    }
    const unsigned long long suffix_size = mmgr_line_finish(&line);
    CliGrammarNamesLaid *const laid = args->laid;
    if (laid->table != EMBED_NULL)
    {
        const unsigned long long place = laid->text_at + laid->bytes;
        memor.cpy(&(MemoriaCfg){.dst = laid->table + place, .src = args->text, .bytes = args->size});
        memor.cpy(&(MemoriaCfg){.dst = laid->table + place + args->size, .src = suffix, .bytes = suffix_size});
        laid->table[place + args->size + suffix_size] = 0u;
        // the names' bytes are inside the table, whose size an unsigned int counts
        const unsigned int offset = (unsigned int)place;
        memor.cpy(&(MemoriaCfg){.dst = laid->table + ((unsigned long long)laid->count * EMBED_SIZEOF(offset)),
                                .src = &offset,
                                .bytes = EMBED_SIZEOF(offset)});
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
                   .size = cellul.len(&(CatenaFinitaCfg){.src = name, .cap = POOL_BYTES}));
    }
    for (unsigned int at = 0u; at < read->names; at += 1u)
    {
        const char *const name = read->text + read->name[at];
        if ((EMBED_CALL(symbols_query.name_roles, SymbolsQueryCfg, .name = name) & ROLE_PAIR) == 0u)
        {
            continue;
        }
        const unsigned long long size = cellul.len(&(CatenaFinitaCfg){.src = name, .cap = POOL_BYTES});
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
    CliGrammarNamesLaid counted = {0u, 0ULL, EMBED_NULL, 0ULL};
    EMBED_CALL(cli_grammar_names_lay, HighlightStoreCtx, .read = args->read, .laid = &counted);
    const unsigned long long text_at = (unsigned long long)counted.count * EMBED_SIZEOF(unsigned int);
    const unsigned long long bytes = text_at + counted.bytes;
    unsigned char *const table = g_platform_guard->temporary_buf_alloc(bytes, g_grammars_owner);
    const CarcerMovableEntry *const cell =
        (table != EMBED_NULL) ? g_platform_guard->movable_buf_alloc(bytes, g_grammars_owner) : EMBED_NULL;
    if (cell != EMBED_NULL)
    {
        CliGrammarNamesLaid laid = {0u, 0ULL, table, text_at};
        EMBED_CALL(cli_grammar_names_lay, HighlightStoreCtx, .read = args->read, .laid = &laid);
        (void)g_platform_guard->movable_buf_write(&(CarcerMovableCfg){.cell = cell, .src = table, .bytes = bytes});
        args->entry_out->name_table = cell;
        args->entry_out->name_count = laid.count;
        args->entry_out->name_serial = EMBED_CALL(embed_atomic_u32_table.fetch_add, EmbedAtomicU32FetchAddCfg,
                                                  .word = &s_name_serial, .value = 1u) +
                                       1u;
    }
    g_platform_guard->buf_release(table, g_grammars_owner);
    return cell != EMBED_NULL;
}

// The grammar `grammar` put into the published table, in the place of one under its key or in a free place. One pass
// holds the read of the table, the new table and the compare-and-swap of the word. Thus no store's drain gives the
// table back while the swap compares against it.
//
// A swap that lands drains the passes before it. Then it gives back the old table and the cells of the grammar that it
// took the place of. A swap that fails reads the new table again. 1, or 0 where the table is full or the cellblock
// cannot meet it
static int cli_grammar_published(const CliGrammarEntry *grammar)
{
    const unsigned long long bytes = (unsigned long long)CLI_GRAMMARS_MAX * EMBED_SIZEOF(CliGrammarEntry);
    // Explicit cast reads the temporary cell as the entries of the table that the store makes
    CliGrammarEntry *const entries = (CliGrammarEntry *)g_platform_guard->temporary_buf_alloc(bytes, g_grammars_owner);
    if (entries == EMBED_NULL)
    {
        return 0;
    }
    int published = 0;
    int full = 0;
    while (!published && !full)
    {
        // Explicit cast carries the address of a local of this thread as the place that the pass enters at
        const unsigned int place = EMBED_CALL(embed_turnstile_enter, EmbedTurnstileEnterCfg, &s_grammars_turnstiles,
                                              (embed_atomic_uptr_value)(embed_word)&published);
        const CarcerMovableEntry *const old = cli_grammars_table();
        if (old != EMBED_NULL)
        {
            (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){.cell = old, .dst = entries, .bytes = bytes});
        }
        else
        {
            memor.set(&(MemoriaCfg){.dst = entries, .val = 0, .bytes = (embed_word)bytes});
        }
        unsigned int entry_at = CLI_GRAMMARS_MAX;
        unsigned int free_at = CLI_GRAMMARS_MAX;
        for (unsigned int at = 0u; at < CLI_GRAMMARS_MAX; at += 1u)
        {
            entry_at =
                (entries[at].used && (entry_at == CLI_GRAMMARS_MAX) &&
                 cellul.eq(&(CatenaFinitaCfg){.src = entries[at].key, .other = grammar->key, .cap = NAME_MAX_LEN}))
                    ? at
                    : entry_at;
            free_at = (!entries[at].used && (free_at == CLI_GRAMMARS_MAX)) ? at : free_at;
        }
        const unsigned int to = (entry_at != CLI_GRAMMARS_MAX) ? entry_at : free_at;
        full = to == CLI_GRAMMARS_MAX;
        const CliGrammarEntry replaced = full ? (CliGrammarEntry){0} : entries[to];
        const CarcerMovableEntry *table = EMBED_NULL;
        if (!full)
        {
            entries[to] = *grammar;
            table = g_platform_guard->movable_buf_alloc(bytes, g_grammars_owner);
            full = (table == EMBED_NULL) || !g_platform_guard->movable_buf_write(&(CarcerMovableCfg){
                                                .cell = table, .offset = 0ULL, .src = entries, .bytes = bytes});
        }
        // the atomic word holds the integer of the token's address
        embed_atomic_word_value expected = (embed_atomic_word_value)(embed_word)old;
        published = !full && EMBED_CALL(embed_atomic_word_table.swap_if, EmbedAtomicWordSwapIfCfg, .word = &s_grammars,
                                        .expected = &expected, .value = (embed_atomic_word_value)(embed_word)table);
        EMBED_CALL(embed_turnstile_leave, EmbedTurnstileLeaveCfg, &s_grammars_turnstiles, place);
        if (!published)
        {
            (void)g_platform_guard->movable_buf_release(table, g_grammars_owner);
            continue;
        }
        // the passes that began before the swap end before the old table and the old grammar go back
        EMBED_CALL(embed_turnstiles_drain, EmbedTurnstilesDrainCfg, &s_grammars_turnstiles);
        (void)g_platform_guard->movable_buf_release(old, g_grammars_owner);
        if (replaced.used)
        {
            (void)g_platform_guard->movable_buf_release(replaced.region, g_grammars_owner);
            (void)g_platform_guard->movable_buf_release(replaced.name_table, g_grammars_owner);
        }
    }
    g_platform_guard->buf_release(entries, g_grammars_owner);
    return published;
}

// The grammar at `def`, read into `capacity` and stored under `key` in a cell of its own. It takes the place of one
// that the store kept under that key before. 1, or 0 with why
EMBED_INLINE int cli_grammar_store(const HighlightStoreCtx *args)
{
    const Json *json = args->json;
    unsigned int def = args->def;
    CliGrammarWorkState *work_state = args->work_state;
    VerbaLinea *err_msg = args->err_msg;
    CliGrammar read;
    if (!EMBED_CALL(cli_highlight_json_internal.read, CliHighlightJsonCtx, .json = json, .def = def,
                    .grammar_work_state_pointer = work_state, .grammar_out = &read, .err_msg = err_msg))
    {
        return 0;
    }
    CliGrammar positioned = read;
    const unsigned long long size =
        EMBED_CALL(cli_layout, HighlightStoreCtx, .grammar = &positioned, .region = EMBED_NULL);
    if (cellul.len(&(CatenaFinitaCfg){.src = args->key, .cap = POOL_BYTES}) >= NAME_MAX_LEN)
    {
        mmgr_line_put(err_msg, command_line_message("highlight-store.grammar-s-key-longer"));
        return 0;
    }
    // the parts arranged in a temporary cell, then written whole into a movable cell sized to them
    unsigned char *const arranged = g_platform_guard->temporary_buf_alloc(size, g_grammars_owner);
    const CarcerMovableEntry *const region =
        (arranged != EMBED_NULL) ? g_platform_guard->movable_buf_alloc(size, g_grammars_owner) : EMBED_NULL;
    if (region == EMBED_NULL)
    {
        g_platform_guard->buf_release(arranged, g_grammars_owner);
        mmgr_line_put(err_msg, command_line_message("highlight-store.stored-grammars-larger-than"));
        return 0;
    }
    CliGrammarEntry grammar;
    memor.set(&(MemoriaCfg){.dst = &grammar, .val = 0, .bytes = EMBED_SIZEOF(grammar)});
    memor.cpy(&(MemoriaCfg){.dst = grammar.key,
                            .src = args->key,
                            .bytes = cellul.len(&(CatenaFinitaCfg){.src = args->key, .cap = POOL_BYTES}) + 1u});
    grammar.region = region;
    grammar.size = size;
    if (!EMBED_CALL(cli_grammar_names_build, HighlightStoreCtx, .read = &read, .entry_out = &grammar))
    {
        (void)g_platform_guard->movable_buf_release(region, g_grammars_owner);
        g_platform_guard->buf_release(arranged, g_grammars_owner);
        mmgr_line_put(err_msg, command_line_message("highlight-store.stored-grammars-larger-than"));
        return 0;
    }
    EMBED_CALL(cli_copy, HighlightStoreCtx, .read = &read, .region = arranged, .copy = &grammar.grammar);
    (void)g_platform_guard->movable_buf_write(&(CarcerMovableCfg){.cell = region, .src = arranged, .bytes = size});
    g_platform_guard->buf_release(arranged, g_grammars_owner);
    // the entry retains the parts' counts; a reader positions the pointers out over its own copy
    grammar.grammar = positioned;
    grammar.used = 1;
    if (!cli_grammar_published(&grammar))
    {
        (void)g_platform_guard->movable_buf_release(grammar.region, g_grammars_owner);
        (void)g_platform_guard->movable_buf_release(grammar.name_table, g_grammars_owner);
        mmgr_line_put(err_msg, command_line_message("highlight-store.stored-grammars-larger-than"));
        return 0;
    }
    return 1;
}

static unsigned char *cli_grammar_copied(const HighlightStoreCtx *args)
{
    unsigned char *const copy = g_platform_guard->temporary_buf_alloc(args->listed->size, g_grammars_owner);
    if (copy == EMBED_NULL)
    {
        return EMBED_NULL;
    }
    if (!g_platform_guard->movable_buf_read(
            &(CarcerMovableCfg){.cell = args->listed->region, .dst = copy, .bytes = args->listed->size}))
    {
        g_platform_guard->buf_release(copy, g_grammars_owner);
        return EMBED_NULL;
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
                                        .bytes = args->work_state->nodes_max * EMBED_SIZEOF(RegexpNode));
    args->work_state->item = EMBED_CALL(cli_work_state_part, HighlightStoreCtx, .cell = args->cell, .at_pointer = &at,
                                        .bytes = args->work_state->items_max * EMBED_SIZEOF(RegexpItem));
    args->work_state->part = EMBED_CALL(cli_work_state_part, HighlightStoreCtx, .cell = args->cell, .at_pointer = &at,
                                        .bytes = args->work_state->parts_max * EMBED_SIZEOF(unsigned int));
    args->work_state->part_first =
        EMBED_CALL(cli_work_state_part, HighlightStoreCtx, .cell = args->cell, .at_pointer = &at,
                   .bytes = args->work_state->parts_max * EMBED_SIZEOF(RegexpFirst));
    args->work_state->rule = EMBED_CALL(cli_work_state_part, HighlightStoreCtx, .cell = args->cell, .at_pointer = &at,
                                        .bytes = args->work_state->rules_max * EMBED_SIZEOF(CliHighlightRule));
    args->work_state->token = EMBED_CALL(cli_work_state_part, HighlightStoreCtx, .cell = args->cell, .at_pointer = &at,
                                         .bytes = args->work_state->tokens_max * EMBED_SIZEOF(CliHighlightToken));
    args->work_state->cases = EMBED_CALL(cli_work_state_part, HighlightStoreCtx, .cell = args->cell, .at_pointer = &at,
                                         .bytes = args->work_state->tokens_max * EMBED_SIZEOF(CliHighlightCase));
    args->work_state->list_entries =
        EMBED_CALL(cli_work_state_part, HighlightStoreCtx, .cell = args->cell, .at_pointer = &at,
                   .bytes = args->work_state->listing_max * EMBED_SIZEOF(unsigned int));
    args->work_state->state = EMBED_CALL(cli_work_state_part, HighlightStoreCtx, .cell = args->cell, .at_pointer = &at,
                                         .bytes = args->work_state->states_max * EMBED_SIZEOF(CliHighlightList));
    args->work_state->word_text =
        EMBED_CALL(cli_work_state_part, HighlightStoreCtx, .cell = args->cell, .at_pointer = &at,
                   .bytes = args->work_state->words_max * EMBED_SIZEOF(unsigned int));
    args->work_state->words = EMBED_CALL(cli_work_state_part, HighlightStoreCtx, .cell = args->cell, .at_pointer = &at,
                                         .bytes = args->work_state->word_lists_max * EMBED_SIZEOF(CliHighlightList));
    args->work_state->name = EMBED_CALL(cli_work_state_part, HighlightStoreCtx, .cell = args->cell, .at_pointer = &at,
                                        .bytes = args->work_state->names_max * EMBED_SIZEOF(unsigned int));
    args->work_state->text = EMBED_CALL(cli_work_state_part, HighlightStoreCtx, .cell = args->cell, .at_pointer = &at,
                                        .bytes = args->work_state->text_max);
    args->work_state->own = EMBED_CALL(cli_work_state_part, HighlightStoreCtx, .cell = args->cell, .at_pointer = &at,
                                       .bytes = args->work_state->own_max * EMBED_SIZEOF(unsigned int));
    args->work_state->own_state =
        EMBED_CALL(cli_work_state_part, HighlightStoreCtx, .cell = args->cell, .at_pointer = &at,
                   .bytes = args->work_state->states_max * EMBED_SIZEOF(CliHighlightList));
    args->work_state->pattern = EMBED_CALL(cli_work_state_part, HighlightStoreCtx, .cell = args->cell,
                                           .at_pointer = &at, .bytes = EMBED_SIZEOF(RegexpWorkState));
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
// the caller to give back, or EMBED_NULL where the cellblock cannot meet it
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
        EMBED_CALL(cli_grammar_parts, HighlightStoreCtx, .work_state = args->work_state, .cell = EMBED_NULL),
        g_grammars_owner);
    if (cell != EMBED_NULL)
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
                   .bytes = args->highlight_work_state_pointer->max * EMBED_SIZEOF(unsigned int));
    args->highlight_work_state_pointer->cols =
        EMBED_CALL(cli_work_state_part, HighlightStoreCtx, .cell = args->cell, .at_pointer = &at,
                   .bytes = (args->highlight_work_state_pointer->max + 1ULL) * EMBED_SIZEOF(unsigned int));
    // a run for each character, one past the colored part, and one for an empty line. Also a mark for each stacked
    // state, and one more
    args->highlight_work_state_pointer->run_col = EMBED_CALL(
        cli_work_state_part, HighlightStoreCtx, .cell = args->cell, .at_pointer = &at,
        .bytes = (args->highlight_work_state_pointer->max + 3ULL + CLI_HIGHLIGHT_STACK) * EMBED_SIZEOF(unsigned int));
    args->highlight_work_state_pointer->run_name = EMBED_CALL(
        cli_work_state_part, HighlightStoreCtx, .cell = args->cell, .at_pointer = &at,
        .bytes = (args->highlight_work_state_pointer->max + 3ULL + CLI_HIGHLIGHT_STACK) * EMBED_SIZEOF(unsigned int));
    args->highlight_work_state_pointer->stack =
        EMBED_CALL(cli_work_state_part, HighlightStoreCtx, .cell = args->cell, .at_pointer = &at,
                   .bytes = (unsigned long long)CLI_HIGHLIGHT_STACK * NAME_MAX_LEN);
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
// coloring to give back as it ends. EMBED_NULL where the cellblock cannot meet it
EMBED_INLINE CliHighlightWorkState *cli_coloring_capacity(const HighlightStoreCtx *args)
{
    unsigned char **cell = args->cell_pointer;
    unsigned int count = args->count;
    unsigned long long max = 0ULL;
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        const unsigned long long bytes = cellul.len(&(CatenaFinitaCfg){.src = args->lines[at], .cap = POOL_BYTES});
        max = (bytes > max) ? bytes : max;
    }
    args->highlight_work_state_pointer->max = (max < CLI_HIGHLIGHT_CHARACTERS) ? max : CLI_HIGHLIGHT_CHARACTERS;
    args->highlight_work_state_pointer->count = count;
    // each line's ending, and the byte the endings reserve back for their terminator
    args->highlight_work_state_pointer->endings_size =
        (args->highlight_work_state_pointer->count * CLI_HIGHLIGHT_ENDING) + 1ULL;
    *cell = g_platform_guard->temporary_buf_alloc(
        EMBED_CALL(cli_coloring_parts, HighlightStoreCtx,
                   .highlight_work_state_pointer = args->highlight_work_state_pointer, .cell = EMBED_NULL),
        g_grammars_owner);
    if (*cell == EMBED_NULL)
    {
        return EMBED_NULL;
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
        (cell != EMBED_NULL) && EMBED_CALL(cli_grammar_store, HighlightStoreCtx, .key = args->key, .json = args->json,
                                           .def = args->def, .work_state = &work_state, .err_msg = args->err_msg);
    g_platform_guard->buf_release(cell, g_grammars_owner);
    if (cell == EMBED_NULL)
    {
        mmgr_line_put(args->err_msg, command_line_message("highlight-store.no-capacity-read-grammar"));
    }
    return stored;
}

// The entry of the grammar stored under `key` read into `entry_out`. 1, or 0 where the table holds none. The caller is
// in a pass, and reads the entry's cells only within it
EMBED_INLINE int cli_grammar_entry_get(const HighlightStoreCtx *args)
{
    const CarcerMovableEntry *const table = cli_grammars_table();
    for (unsigned int at = 0u; (table != EMBED_NULL) && (at < CLI_GRAMMARS_MAX); at += 1u)
    {
        cli_grammars_entry_read(table, at, args->entry_out);
        if (args->entry_out->used &&
            cellul.eq(&(CatenaFinitaCfg){.src = args->entry_out->key, .other = args->key, .cap = POOL_BYTES}))
        {
            return 1;
        }
    }
    return 0;
}

// the lines colored with the grammar stored under `key`, as `colored` says where they go. The call finds the grammar
// and copies it into a temporary cell inside a pass. It colors the lines with the copy after the pass, in a work state
// of its own. 1, or 0 with why
static int cli_color(const HighlightStoreCtx *args)
{
    CliGrammarEntry listed;
    // Explicit cast carries the address of a local of this thread as the place that the pass enters at
    const unsigned int place = EMBED_CALL(embed_turnstile_enter, EmbedTurnstileEnterCfg, &s_grammars_turnstiles,
                                          (embed_atomic_uptr_value)(embed_word)&listed);
    const int has_entry = EMBED_CALL(cli_grammar_entry_get, HighlightStoreCtx, .key = args->key, .entry_out = &listed);
    unsigned char *region = EMBED_NULL;
    CliGrammar grammar;
    if (has_entry)
    {
        region = EMBED_CALL(cli_grammar_copied, HighlightStoreCtx, .listed = &listed, .grammar = &grammar);
    }
    EMBED_CALL(embed_turnstile_leave, EmbedTurnstileLeaveCfg, &s_grammars_turnstiles, place);
    if (!has_entry)
    {
        command_line_message_put(&(MessageCfg){.id = "highlight-store.no-grammar-stored-under",
                                               .out = args->err_msg,
                                               .names = (const char *const[]){"key"},
                                               .values = (const char *const[]){args->key},
                                               .count = 1u});
        return 0;
    }
    if (region == EMBED_NULL)
    {
        mmgr_line_put(args->err_msg, command_line_message("highlight-store.not-enough-memory-grammar"));
        return 0;
    }
    CliHighlightWorkState reserved;
    unsigned char *cell = EMBED_NULL;
    CliHighlightWorkState *const work_state =
        EMBED_CALL(cli_coloring_capacity, HighlightStoreCtx, .highlight_work_state_pointer = &reserved,
                   .cell_pointer = &cell, .lines = args->colored->lines, .count = args->colored->count);
    if ((work_state != EMBED_NULL) && (args->colored->each != EMBED_NULL))
    {
        EMBED_CALL(cli_highlight_capacity_state_internal.leaves_get, CliHighlightWorkStateStateCtx, .grammar = &grammar,
                   .work_state = work_state, .state = args->colored->state, .lines = args->colored->lines,
                   .count = args->colored->count, .ends = args->colored->ends, .each = args->colored->each,
                   .context = args->colored->context, .ended = args->colored->ended);
    }
    else if (work_state != EMBED_NULL)
    {
        EMBED_CALL(cli_highlight_capacity_internal.lines, CliHighlightWorkStateCtx, .grammar = &grammar,
                   .work_state = work_state, .state = args->colored->state, .lines = args->colored->lines,
                   .count = args->colored->count, .out = args->colored->out);
    }
    g_platform_guard->buf_release(cell, g_grammars_owner);
    g_platform_guard->buf_release(region, g_grammars_owner);
    if (work_state == EMBED_NULL)
    {
        mmgr_line_put(args->err_msg, command_line_message("highlight-store.not-enough-memory-syntax"));
        return 0;
    }
    return 1;
}

int cli_highlight_color(const CliHighlightKeyErrMsgCfg *args)
{
    const CliColored colored = {args->state, args->lines, args->count, 0,
                                args->out,   EMBED_NULL,  EMBED_NULL,  EMBED_NULL};
    return EMBED_CALL(cli_color, HighlightStoreCtx, .key = args->key, .colored = &colored, .err_msg = args->err_msg);
}

int cli_highlight_leaves(const CliHighlightKeyCfg *args)
{
    const CliColored colored = {args->state, args->lines, args->count,   args->ends,
                                EMBED_NULL,  args->each,  args->context, args->ended};
    return EMBED_CALL(cli_color, HighlightStoreCtx, .key = args->key, .colored = &colored, .err_msg = args->err_msg);
}

unsigned int cli_highlight_names_each(const CliHighlightKeyContextCfg *args)
{
    CliGrammarEntry listed;
    CliGrammar grammar;
    // Explicit cast carries the address of a local of this thread as the place that the pass enters at
    const unsigned int place = EMBED_CALL(embed_turnstile_enter, EmbedTurnstileEnterCfg, &s_grammars_turnstiles,
                                          (embed_atomic_uptr_value)(embed_word)&listed);
    unsigned char *const region =
        EMBED_CALL(cli_grammar_entry_get, HighlightStoreCtx, .key = args->key, .entry_out = &listed)
            ? EMBED_CALL(cli_grammar_copied, HighlightStoreCtx, .listed = &listed, .grammar = &grammar)
            : EMBED_NULL;
    EMBED_CALL(embed_turnstile_leave, EmbedTurnstileLeaveCfg, &s_grammars_turnstiles, place);
    if (region == EMBED_NULL)
    {
        return 0u;
    }
    for (unsigned int at = 0u; at < grammar.names; at += 1u)
    {
        EMBED_CALL(args->each_name_each, NameEachCfg, .context = args->context, .place = at,
                   .name = grammar.text + grammar.name[at]);
    }
    g_platform_guard->buf_release(region, g_grammars_owner);
    return grammar.names;
}

// the entry of the grammar stored under `key`, read into `entry_out`. 1, or 0 where the store holds no grammar with a
// names table there. The caller is in a pass, and reads the names table only within it
EMBED_INLINE int cli_grammar_listed(const HighlightStoreCtx *args)
{
    return EMBED_CALL(cli_grammar_entry_get, HighlightStoreCtx, .key = args->key, .entry_out = args->entry_out) &&
           (args->entry_out->name_table != EMBED_NULL);
}

unsigned int cli_highlight_names_count(const CliHighlightNamesCfg *args)
{
    CliGrammarEntry listed = {0};
    // Explicit cast carries the address of a local of this thread as the place that the pass enters at
    const unsigned int place = EMBED_CALL(embed_turnstile_enter, EmbedTurnstileEnterCfg, &s_grammars_turnstiles,
                                          (embed_atomic_uptr_value)(embed_word)&listed);
    const int stored = EMBED_CALL(cli_grammar_listed, HighlightStoreCtx, .key = args->key, .entry_out = &listed);
    EMBED_CALL(embed_turnstile_leave, EmbedTurnstileLeaveCfg, &s_grammars_turnstiles, place);
    if (args->serial != EMBED_NULL)
    {
        *args->serial = stored ? listed.name_serial : 0u;
    }
    return stored ? listed.name_count : 1u;
}

// the name at `name` of the entry `listed` put after `out`. The caller is in a pass. 1, or 0 where the table has no
// name there
static int cli_grammar_name_put(const CliHighlightNamesCfg *args, const CliGrammarEntry *listed)
{
    if (args->name >= listed->name_count)
    {
        return 0;
    }
    unsigned int place = 0u;
    (void)g_platform_guard->movable_buf_read(
        &(CarcerMovableCfg){.cell = listed->name_table,
                            .offset = (unsigned long long)args->name * EMBED_SIZEOF(place),
                            .dst = &place,
                            .bytes = EMBED_SIZEOF(place)});
    const unsigned long long length =
        g_platform_guard->movable_buf_measure(&(CarcerMovableCfg){.cell = listed->name_table, .offset = place});
    // the name put after `out` a part at a time through this call's own bytes
    char part[64];
    unsigned long long done = 0ULL;
    while (done < length)
    {
        const unsigned long long taken = ((length - done) < EMBED_SIZEOF(part)) ? (length - done) : EMBED_SIZEOF(part);
        (void)g_platform_guard->movable_buf_read(
            &(CarcerMovableCfg){.cell = listed->name_table, .offset = place + done, .dst = part, .bytes = taken});
        mmgr_line_put_n(args->out, part, taken);
        done += taken;
    }
    return 1;
}

int cli_highlight_name_read(const CliHighlightNamesCfg *args)
{
    CliGrammarEntry listed = {0};
    // Explicit cast carries the address of a local of this thread as the place that the pass enters at
    const unsigned int place = EMBED_CALL(embed_turnstile_enter, EmbedTurnstileEnterCfg, &s_grammars_turnstiles,
                                          (embed_atomic_uptr_value)(embed_word)&listed);
    const int answer = EMBED_CALL(cli_grammar_listed, HighlightStoreCtx, .key = args->key, .entry_out = &listed)
                           ? cli_grammar_name_put(args, &listed)
                           : (args->name == 0u);
    EMBED_CALL(embed_turnstile_leave, EmbedTurnstileLeaveCfg, &s_grammars_turnstiles, place);
    return answer;
}

// the place of the name `text` among those of the entry `listed`, its count where it holds none. The caller is in a
// pass
static unsigned int cli_grammar_name_found(const CliHighlightNamesCfg *args, const CliGrammarEntry *listed)
{
    const unsigned long long bytes = cellul.len(&(CatenaFinitaCfg){.src = args->text, .cap = POOL_BYTES}) + 1ULL;
    for (unsigned int at = 0u; at < listed->name_count; at += 1u)
    {
        unsigned int place = 0u;
        (void)g_platform_guard->movable_buf_read(
            &(CarcerMovableCfg){.cell = listed->name_table,
                                .offset = (unsigned long long)at * EMBED_SIZEOF(place),
                                .dst = &place,
                                .bytes = EMBED_SIZEOF(place)});
        if (g_platform_guard->movable_buf_compare(&(CarcerMovableCfg){
                .cell = listed->name_table, .offset = place, .src = args->text, .bytes = bytes}) == 0)
        {
            return at;
        }
    }
    return listed->name_count;
}

unsigned int cli_highlight_name_place(const CliHighlightNamesCfg *args)
{
    CliGrammarEntry listed = {0};
    // Explicit cast carries the address of a local of this thread as the place that the pass enters at
    const unsigned int place = EMBED_CALL(embed_turnstile_enter, EmbedTurnstileEnterCfg, &s_grammars_turnstiles,
                                          (embed_atomic_uptr_value)(embed_word)&listed);
    const unsigned int found = EMBED_CALL(cli_grammar_listed, HighlightStoreCtx, .key = args->key, .entry_out = &listed)
                                   ? cli_grammar_name_found(args, &listed)
                                   : ((args->text[0] == '\0') ? 0u : 1u);
    EMBED_CALL(embed_turnstile_leave, EmbedTurnstileLeaveCfg, &s_grammars_turnstiles, place);
    return found;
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
        if ((cellul.len(&(CatenaFinitaCfg){.src = named, .cap = POOL_BYTES}) == args->length) &&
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
