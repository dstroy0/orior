// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// servers_panels_serve.c: the words that the completion lists and the keys that it takes. Also the signature
// that the panels read, and the views that the panels send to their language servers.
#include "servers_panels_internal.h"

// The entries of the table of items in a list, a power of two above twice the items at max. Each entry is an item's
// place plus one, 0 for an empty entry
// the labels of the run of the newest words
#define PANELS_SEEN_RUN 256u

// a label of the list: the hash of its bytes, and its item
typedef struct
{
    unsigned int hash;
    unsigned int item;
} PanelsLabel;

// The words put into a completion list: the list's cell and its head in the caller's record. Then whether the cell has
// room for one more. Then the labels of the items: an order of them sorted by their hash, `ordered` of them. Also a run
// of the newest, `run_count` of them, and the room that a sort writes as it merges
typedef struct
{
    const CarcerMovableEntry *list;
    PanelsListHead *head;
    int room;
    PanelsLabel order[CLI_PANELS_ITEMS_MAX];
    unsigned int ordered;
    PanelsLabel run[PANELS_SEEN_RUN];
    unsigned int run_count;
    PanelsLabel sort_room[CLI_PANELS_ITEMS_MAX];
} PanelsWordsPut;

// the FNV-1a hash of `length` bytes of `label`
static unsigned int panels_label_hash(const char *label, unsigned long long length)
{
    unsigned int hash = 2166136261u;
    for (unsigned long long at = 0ULL; at < length; at += 1ULL)
    {
        hash = (hash ^ (unsigned char)label[at]) * 16777619u;
    }
    return hash;
}

// the order of two labels, by their hash: below 0, 0 or above 0
static int panels_label_order(const void *left, const void *right)
{
    const PanelsLabel *const one = (const PanelsLabel *)left;
    const PanelsLabel *const other = (const PanelsLabel *)right;
    return (one->hash < other->hash) ? -1 : ((one->hash > other->hash) ? 1 : 0);
}

// 1 where the item `item` of the list's cell has the label of `length` bytes of `label`
static int panels_label_is(const PanelsWordsPut *put, unsigned int item, const char *label, unsigned long long length)
{
    PanelsItem given;
    (void)g_platform_guard->movable_buf_read(
        &(CarcerMovableCfg){.cell = put->list,
                            .offset = offsetof(PanelsCompletion, item) + ((unsigned long long)item * sizeof(given)),
                            .dst = &given,
                            .bytes = sizeof(given)});
    return (given.label_length == length) && (g_platform_guard->movable_buf_compare(&(CarcerMovableCfg){
                                                  .cell = put->list,
                                                  .offset = offsetof(PanelsCompletion, text) + given.label,
                                                  .src = label,
                                                  .bytes = length}) == 0);
}

// 1 where the list holds an item of the label of `length` bytes of `label`. The call looks in the run first, then in
// the order from the first label of the hash, which a binary search finds
static int panels_seen(const PanelsWordsPut *put, const char *label, unsigned long long length)
{
    const unsigned int hash = panels_label_hash(label, length);
    for (unsigned int each = 0u; each < put->run_count; each += 1u)
    {
        if ((put->run[each].hash == hash) && panels_label_is(put, put->run[each].item, label, length))
        {
            return 1;
        }
    }
    unsigned int low = 0u;
    unsigned int high = put->ordered;
    while (low < high)
    {
        const unsigned int middle = low + ((high - low) / 2u);
        if (put->order[middle].hash < hash)
        {
            low = middle + 1u;
        }
        else
        {
            high = middle;
        }
    }
    for (unsigned int each = low; (each < put->ordered) && (put->order[each].hash == hash); each += 1u)
    {
        if (panels_label_is(put, put->order[each].item, label, length))
        {
            return 1;
        }
    }
    return 0;
}

// the label of the item `item` noted into the run. Where the run is full, the call sorts it once and merges it into the
// order, from its end first
static void panels_seen_noted(PanelsWordsPut *put, const char *label, unsigned long long length, unsigned int item)
{
    if (put->run_count == PANELS_SEEN_RUN)
    {
        (void)memor.sort(&(MemoriaCfg){.dst = put->run,
                                       .scratch = put->sort_room,
                                       .count = put->run_count,
                                       .bytes = sizeof(PanelsLabel),
                                       .order = panels_label_order});
        unsigned int from_order = put->ordered;
        unsigned int from_run = put->run_count;
        unsigned int to = put->ordered + put->run_count;
        while (from_run != 0u)
        {
            const int order_first =
                (from_order != 0u) && (put->order[from_order - 1u].hash > put->run[from_run - 1u].hash);
            to -= 1u;
            if (order_first)
            {
                from_order -= 1u;
                put->order[to] = put->order[from_order];
            }
            else
            {
                from_run -= 1u;
                put->order[to] = put->run[from_run];
            }
        }
        put->ordered += put->run_count;
        put->run_count = 0u;
    }
    put->run[put->run_count] = (PanelsLabel){panels_label_hash(label, length), item};
    put->run_count += 1u;
}

// one word of the file put after the list's items, where the cell has room and the server gave no item of that label
static void panels_word_put(const CliEachTextLengthCfg *args)
{
    PanelsWordsPut *const put = (PanelsWordsPut *)args->context;
    const char *const label = args->text;
    const unsigned long long label_length = args->length;
    const unsigned long long retained =
        (label_length < CLI_PANELS_LABEL_MAX) ? label_length : (CLI_PANELS_LABEL_MAX - 1ULL);
    // the word typed itself adds nothing to the list
    const int typed = (retained == put->head->prefix_length) &&
                      (memor.cmp(&(MemoriaCfg){.src = label, .other = put->head->prefix, .bytes = retained}) == 0);
    if (!put->room || (retained == 0ULL) || typed)
    {
        return;
    }
    // a word in the list already, from the server, the tree or the edited line, goes in once
    if (panels_seen(put, label, retained))
    {
        return;
    }
    put->room = EMBED_CALL(panels_item_put, PanelsCtx, .list = put->list, .head = put->head, .text = label,
                           .length = label_length, .type = "word", .detail = "", .insert = label,
                           .insert_length = label_length);
    if (put->room)
    {
        panels_seen_noted(put, label, retained, put->head->items - 1u);
    }
}

// The items that the list holds, put in the order of labels, every one before the first word, and the order sorted
// once. The call reads each label out of the list's cell into this call's own array
static void panels_seen_fill(PanelsWordsPut *put)
{
    for (unsigned int at = 0u; at < put->head->items; at += 1u)
    {
        PanelsItem given;
        char label[CLI_PANELS_LABEL_MAX];
        (void)g_platform_guard->movable_buf_read(
            &(CarcerMovableCfg){.cell = put->list,
                                .offset = offsetof(PanelsCompletion, item) + ((unsigned long long)at * sizeof(given)),
                                .dst = &given,
                                .bytes = sizeof(given)});
        const unsigned long long length =
            (given.label_length < CLI_PANELS_LABEL_MAX) ? given.label_length : (CLI_PANELS_LABEL_MAX - 1ULL);
        (void)g_platform_guard->movable_buf_read(
            &(CarcerMovableCfg){.cell = put->list,
                                .offset = offsetof(PanelsCompletion, text) + given.label,
                                .dst = label,
                                .bytes = length});
        put->order[put->ordered] = (PanelsLabel){panels_label_hash(label, length), at};
        put->ordered += 1u;
    }
    (void)memor.sort(&(MemoriaCfg){.dst = put->order,
                                   .scratch = put->sort_room,
                                   .count = put->ordered,
                                   .bytes = sizeof(PanelsLabel),
                                   .order = panels_label_order});
}

// The list put in the list's cell `list` from the server's items and the words of the view `key`. A word the server
// gave goes in once. The call lowers each label once, flattens each snippet once, and copies every text into the cell.
// The items end where the items or the text are full. The call keeps the head in its own record and writes it into the
// cell last
EMBED_INLINE void panels_completion_positioned(const PanelsCtx *args)
{
    const CarcerMovableEntry *const list = args->list;
    PanelsListHead head_record;
    PanelsListHead *const head = &head_record;
    const unsigned int from_server = (args->server != NULL) ? args->server->count : 0u;
    memor.set(&(MemoriaCfg){.dst = head, .val = 0, .bytes = sizeof(*head)});
    head->line = args->line;
    head->from = args->from;
    head->prefix_length = (args->length < (CLI_PANELS_WORD - 1ULL)) ? args->length : (CLI_PANELS_WORD - 1ULL);
    if (head->prefix_length != 0ULL)
    {
        memor.cpy(&(MemoriaCfg){.dst = head->prefix, .src = args->prefix, .bytes = head->prefix_length});
        memor.cpy(&(MemoriaCfg){.dst = head->lowered, .src = args->prefix, .bytes = head->prefix_length});
    }
    head->prefix[head->prefix_length] = '\0';
    head->lowered[head->prefix_length] = '\0';
    EMBED_CALL(cli_text_size_from.lower, CliTextSizeFromCfg, .size = head->prefix_length, .text_out = head->lowered);
    int room = 1;
    for (unsigned int at = 0u; room && (at < from_server); at += 1u)
    {
        const CliServerItem *const one = &args->server->item[at];
        const unsigned long long label_length =
            cellul.len(&(CatenaFinitaCfg){.src = one->label, .cap = CLI_POOL_BYTES});
        if (label_length == 0ULL)
        {
            continue;
        }
        const unsigned long long insert_length =
            cellul.len(&(CatenaFinitaCfg){.src = one->insert, .cap = CLI_POOL_BYTES});
        const char *const insert = (insert_length != 0ULL) ? one->insert : one->label;
        const unsigned long long inserted = (insert_length != 0ULL) ? insert_length : label_length;
        // a snippet flattened to what it inserts, in a buffer of the insert's max; one past it inserts its label
        char flat_text[CLI_PANELS_INSERT_MAX];
        VerbaLinea flat = {flat_text, sizeof(flat_text), 0ULL};
        if (one->snippet)
        {
            EMBED_CALL(panels_snippet_write, PanelsCtx, .text = insert, .length = inserted, .out = &flat);
        }
        const int flattened = one->snippet && mmgr_line_ok(&flat);
        room = EMBED_CALL(panels_item_put, PanelsCtx, .list = list, .head = head, .text = one->label,
                          .length = label_length, .type = one->type, .detail = one->detail,
                          .insert = flattened ? flat_text : (one->snippet ? one->label : insert),
                          .insert_length = flattened ? flat.at : (one->snippet ? label_length : inserted));
    }
    // The file's own words: first the names of the file's branch in the tree, as its walk or its save joined them. Then
    // the words of the line under edit. No read of the text goes past that line
    PanelsWordsPut put;
    put.list = list;
    put.head = head;
    put.room = room;
    put.ordered = 0u;
    put.run_count = 0u;
    panels_seen_fill(&put);
    char path[CLI_PATH_MAX_LEN];
    if ((args->key != NULL) &&
        EMBED_CALL(cli_view_path_type.path, CliViewPathTypeCfg, .key = args->key, .path_out = path) &&
        (path[0] != '\0'))
    {
        // in the remote mode the names come from the far imp's tree
        const CliSymbolsPathEachCfg names = {.path = path, .each = panels_word_put, .context = &put};
        (void)(cli_command_line_remote()
                   ? cli_remote_symbols_names(&names)
                   : EMBED_CALL(cli_symbols_path_each.names_each, CliSymbolsPathEachCfg, .path = names.path,
                                .each = names.each, .context = names.context));
    }
    if (args->key != NULL)
    {
        cli_view_words_each(&(CliViewWordsCfg){.key = args->key, .each = panels_word_put, .context = &put});
    }
    (void)g_platform_guard->movable_buf_write(&(CarcerMovableCfg){.cell = list, .src = head, .bytes = sizeof(*head)});
}

// The built list's cell made the cell displayed, in place of the last, the row chosen saved on its item. The list
// closes where nothing answers. It closes where the one answer is the typed word and no key forced the list. It also
// closes where the prefix is empty and no list was open or forced open. Else the two cells change places, and the built
// list is the open list
EMBED_INLINE void panels_completion_are(const PanelsCtx *args)
{
    (void)args;
    const CarcerMovableEntry *const built = g_cli_servers_panels.completion_built;
    // the list that was: its first row and its row chosen's label, read out of its cell
    PanelsListHead previous = {0};
    const int was = g_cli_servers_panels.completion_open && (g_cli_servers_panels.completion != NULL);
    if (was)
    {
        (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){
            .cell = g_cli_servers_panels.completion, .offset = 0ULL, .dst = &previous, .bytes = sizeof(previous)});
    }
    char was_label[CLI_PANELS_LABEL_MAX] = "";
    unsigned int was_label_length = 0u;
    if (was && (previous.count > 0u))
    {
        PanelsItem chosen;
        {
            unsigned int ranked_at = 0u;
            (void)g_platform_guard->movable_buf_read(
                &(CarcerMovableCfg){.cell = g_cli_servers_panels.completion,
                                    .offset = offsetof(PanelsCompletion, ranked) +
                                              ((unsigned long long)previous.chosen * sizeof(ranked_at)),
                                    .dst = &ranked_at,
                                    .bytes = sizeof(ranked_at)});
            (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){
                .cell = g_cli_servers_panels.completion,
                .offset = offsetof(PanelsCompletion, item) + ((unsigned long long)ranked_at * sizeof(PanelsItem)),
                .dst = &chosen,
                .bytes = sizeof(PanelsItem)});
        }
        was_label_length = chosen.label_length;
        if (chosen.label_length != 0u)
        {
            (void)g_platform_guard->movable_buf_read(
                &(CarcerMovableCfg){.cell = g_cli_servers_panels.completion,
                                    .offset = offsetof(PanelsCompletion, text) + chosen.label,
                                    .dst = was_label,
                                    .bytes = chosen.label_length});
        }
        was_label[chosen.label_length] = '\0';
    }
    EMBED_CALL(panels_completion_rank, PanelsCtx, .list = built);
    PanelsListHead head;
    (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){.cell = built, .dst = &head, .bytes = sizeof(head)});
    if (was && (previous.count > 0u))
    {
        for (unsigned int at = 0u; at < head.count; at += 1u)
        {
            unsigned int ranked_at = 0u;
            (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){
                .cell = built,
                .offset = offsetof(PanelsCompletion, ranked) + ((unsigned long long)at * sizeof(ranked_at)),
                .dst = &ranked_at,
                .bytes = sizeof(ranked_at)});
            PanelsItem item;
            (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){
                .cell = built,
                .offset = offsetof(PanelsCompletion, item) + ((unsigned long long)ranked_at * sizeof(item)),
                .dst = &item,
                .bytes = sizeof(item)});
            if ((item.label_length == was_label_length) && (g_platform_guard->movable_buf_compare(&(CarcerMovableCfg){
                                                                .cell = built,
                                                                .offset = offsetof(PanelsCompletion, text) + item.label,
                                                                .src = was_label,
                                                                .bytes = item.label_length}) == 0))
            {
                head.chosen = at;
                break;
            }
        }
        head.first = previous.first;
    }
    int alone = 0;
    if (head.count == 1u)
    {
        unsigned int ranked_at = 0u;
        (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){.cell = built,
                                                                     .offset = offsetof(PanelsCompletion, ranked),
                                                                     .dst = &ranked_at,
                                                                     .bytes = sizeof(ranked_at)});
        PanelsItem only;
        (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){
            .cell = built,
            .offset = offsetof(PanelsCompletion, item) + ((unsigned long long)ranked_at * sizeof(only)),
            .dst = &only,
            .bytes = sizeof(only)});
        alone = (only.label_length == head.prefix_length) &&
                (g_platform_guard->movable_buf_compare(
                     &(CarcerMovableCfg){.cell = built,
                                         .offset = offsetof(PanelsCompletion, text) + only.label,
                                         .src = head.prefix,
                                         .bytes = head.prefix_length}) == 0);
    }
    const int empty = (head.prefix_length == 0ULL) && !g_cli_servers_panels.completion_forced && !was;
    if ((head.count == 0u) || (alone && !g_cli_servers_panels.completion_forced) || empty)
    {
        EMBED_CALL(panels_completion_close, PanelsCtx, .at = 0u);
        return;
    }
    EMBED_CALL(panels_completion_scrolled, PanelsCtx, .head = &head);
    (void)g_platform_guard->movable_buf_write(&(CarcerMovableCfg){.cell = built, .src = &head, .bytes = sizeof(head)});
    g_cli_servers_panels.completion_built = g_cli_servers_panels.completion;
    g_cli_servers_panels.completion = built;
    g_cli_servers_panels.completion_open = 1;
}

// the completions asked for the word before the cursor: the file's words, positioned in the built list's cell
EMBED_INLINE void panels_completion_ask(const PanelsCtx *args)
{
    (void)args;
    g_cli_servers_panels.completion_wanted = 0;
    const char *const key = EMBED_CALL(panels_viewed_key, PanelsCtx, .at = 0u);
    unsigned long long from = 0ULL;
    char prefix[CLI_PANELS_WORD];
    CliPosition cursor;
    if ((key == NULL) ||
        !EMBED_CALL(cli_view_from.prefix, CliViewFromCfg, .key = key, .from = &from, .prefix = prefix,
                    .capacity = sizeof(prefix)) ||
        !EMBED_CALL(cli_view_cursor_table.cursor, CliViewCursorCfg, .key = key, .cursor = &cursor))
    {
        return;
    }
    g_cli_servers_panels.cursor = cursor;
    if ((g_cli_servers_panels.completion == NULL) || (g_cli_servers_panels.completion_built == NULL))
    {
        return;
    }
    EMBED_CALL(panels_completion_positioned, PanelsCtx, .list = g_cli_servers_panels.completion_built, .server = NULL,
               .key = key, .line = cursor.line, .from = from, .prefix = prefix,
               .length = cellul.len(&(CatenaFinitaCfg){.src = prefix, .cap = sizeof(prefix)}));
    EMBED_CALL(panels_completion_are, PanelsCtx, .at = 0u);
}

// The list, where it is open, follows the frame's cursor. Where the word before the cursor changed, the call filters
// the list again in its own cell by that word. The list closes where the cursor left the line. It also closes where
// that word no longer starts at the prefix's start
EMBED_INLINE void panels_completion_follow(const PanelsCtx *args)
{
    PanelsListHead head = {0};
    const int opened = g_cli_servers_panels.completion_open && (g_cli_servers_panels.completion != NULL);
    if (!opened)
    {
        return;
    }
    (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){
        .cell = g_cli_servers_panels.completion, .offset = 0ULL, .dst = &head, .bytes = sizeof(head)});
    unsigned long long from = 0ULL;
    char prefix[CLI_PANELS_WORD];
    if ((g_cli_servers_panels.cursor.line != head.line) ||
        !EMBED_CALL(cli_view_from.prefix, CliViewFromCfg, .key = args->key, .from = &from, .prefix = prefix,
                    .capacity = sizeof(prefix)) ||
        (from != head.from))
    {
        EMBED_CALL(panels_completion_close, PanelsCtx, .at = 0u);
        return;
    }
    const unsigned long long length = cellul.len(&(CatenaFinitaCfg){.src = prefix, .cap = sizeof(prefix)});
    if ((length == 0ULL) && !g_cli_servers_panels.completion_forced)
    {
        EMBED_CALL(panels_completion_close, PanelsCtx, .at = 0u);
        return;
    }
    if ((length == head.prefix_length) &&
        (memor.cmp(&(MemoriaCfg){.src = prefix, .other = head.prefix, .bytes = length}) == 0))
    {
        return;
    }
    memor.cpy(&(MemoriaCfg){.dst = head.prefix, .src = prefix, .bytes = length + 1ULL});
    memor.cpy(&(MemoriaCfg){.dst = head.lowered, .src = prefix, .bytes = length + 1ULL});
    EMBED_CALL(cli_text_size_from.lower, CliTextSizeFromCfg, .size = length, .text_out = head.lowered);
    head.prefix_length = length;
    (void)g_platform_guard->movable_buf_write(
        &(CarcerMovableCfg){.cell = g_cli_servers_panels.completion, .src = &head, .bytes = sizeof(head)});
    EMBED_CALL(panels_completion_rank, PanelsCtx, .list = g_cli_servers_panels.completion);
    (void)g_platform_guard->movable_buf_read(
        &(CarcerMovableCfg){.cell = g_cli_servers_panels.completion, .dst = &head, .bytes = sizeof(head)});
    if (head.count == 0u)
    {
        EMBED_CALL(panels_completion_close, PanelsCtx, .at = 0u);
        return;
    }
    EMBED_CALL(panels_completion_scrolled, PanelsCtx, .head = &head);
    (void)g_platform_guard->movable_buf_write(
        &(CarcerMovableCfg){.cell = g_cli_servers_panels.completion, .src = &head, .bytes = sizeof(head)});
    g_cli_servers_panels.completion_open = 1;
}

// the row `at` of the list accepted: its insert copied out of the cell and written over the prefix before the cursor,
// the list closed
EMBED_INLINE void panels_completion_accept(const PanelsCtx *args)
{
    PanelsListHead head = {0};
    const char *const key = EMBED_CALL(panels_viewed_key, PanelsCtx, .at = 0u);
    const int opened = g_cli_servers_panels.completion_open && (g_cli_servers_panels.completion != NULL);
    if (opened)
    {
        (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){
            .cell = g_cli_servers_panels.completion, .offset = 0ULL, .dst = &head, .bytes = sizeof(head)});
    }
    if (!opened || (key == NULL) || (args->at >= head.count))
    {
        EMBED_CALL(panels_completion_close, PanelsCtx, .at = 0u);
        return;
    }
    PanelsItem item;
    {
        unsigned int ranked_at = 0u;
        (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){
            .cell = g_cli_servers_panels.completion,
            .offset = offsetof(PanelsCompletion, ranked) + ((unsigned long long)args->at * sizeof(ranked_at)),
            .dst = &ranked_at,
            .bytes = sizeof(ranked_at)});
        (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){
            .cell = g_cli_servers_panels.completion,
            .offset = offsetof(PanelsCompletion, item) + ((unsigned long long)ranked_at * sizeof(PanelsItem)),
            .dst = &item,
            .bytes = sizeof(PanelsItem)});
    }
    char insert[CLI_PANELS_INSERT_MAX];
    if (item.insert_length != 0u)
    {
        (void)g_platform_guard->movable_buf_read(
            &(CarcerMovableCfg){.cell = g_cli_servers_panels.completion,
                                .offset = offsetof(PanelsCompletion, text) + item.insert,
                                .dst = insert,
                                .bytes = item.insert_length});
    }
    insert[item.insert_length] = '\0';
    const unsigned long long back =
        ((g_cli_servers_panels.cursor.line == head.line) && (g_cli_servers_panels.cursor.col >= head.from))
            ? (g_cli_servers_panels.cursor.col - head.from)
            : head.prefix_length;
    const CliViewInput accepted = {
        .type = CLI_VIEW_COMPLETE, .text = insert, .length = item.insert_length, .column = back};
    char why[CLI_ERR_MSG_MAX_LEN];
    VerbaLinea err_msg = {why, sizeof(why), 0ULL};
    (void)EMBED_CALL(cli_view_input_table.input, CliViewInputCfg, .key = key, .input = &accepted, .err_msg = &err_msg);
    g_cli_servers_panels.changed = 1;
    EMBED_CALL(panels_completion_close, PanelsCtx, .at = 0u);
}

void cli_servers_panels_accept(const CliServersPanelsCfg *args)
{
    EMBED_CALL(panels_completion_accept, PanelsCtx, .at = args->at);
}

void cli_servers_panels_wheel(const CliServersPanelsCfg *args)
{
    PanelsListHead head = {0};
    const int opened = g_cli_servers_panels.completion_open && (g_cli_servers_panels.completion != NULL);
    if (opened)
    {
        (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){
            .cell = g_cli_servers_panels.completion, .offset = 0ULL, .dst = &head, .bytes = sizeof(head)});
    }
    if (!opened || (head.count <= CLI_COMPLETION_ROWS))
    {
        return;
    }
    const unsigned int max = head.count - CLI_COMPLETION_ROWS;
    if (args->rows < 0)
    {
        // the args->rows turned up, a count far inside what an unsigned int represents
        const unsigned int up = (unsigned int)(-args->rows);
        head.first = (head.first > up) ? (head.first - up) : 0u;
    }
    else
    {
        // the args->rows turned are not negative
        head.first += (unsigned int)args->rows;
        head.first = (head.first > max) ? max : head.first;
    }
    (void)g_platform_guard->movable_buf_write(&(CarcerMovableCfg){
        .cell = g_cli_servers_panels.completion, .offset = 0ULL, .src = &head, .bytes = sizeof(PanelsListHead)});
}

// a key's effect on the open list, 1 where the key was the list's
EMBED_INLINE int panels_completion_key(const PanelsCtx *args)
{
    PanelsListHead head = {0};
    const int opened = g_cli_servers_panels.completion_open && (g_cli_servers_panels.completion != NULL);
    if (opened)
    {
        (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){
            .cell = g_cli_servers_panels.completion, .offset = 0ULL, .dst = &head, .bytes = sizeof(head)});
    }
    if (!opened || (head.count == 0u))
    {
        return 0;
    }
    const char *const name = args->text;
    const unsigned int count = head.count;
    if (cellul.eq(&(CatenaFinitaCfg){.src = name, .other = "Up", .cap = 64ULL}))
    {
        head.chosen = (head.chosen + count - 1u) % count;
    }
    else if (cellul.eq(&(CatenaFinitaCfg){.src = name, .other = "Down", .cap = 64ULL}))
    {
        head.chosen = (head.chosen + 1u) % count;
    }
    else if (cellul.eq(&(CatenaFinitaCfg){.src = name, .other = "PageUp", .cap = 64ULL}))
    {
        head.chosen = (head.chosen > CLI_COMPLETION_ROWS) ? (head.chosen - CLI_COMPLETION_ROWS) : 0u;
    }
    else if (cellul.eq(&(CatenaFinitaCfg){.src = name, .other = "PageDown", .cap = 64ULL}))
    {
        head.chosen =
            ((head.chosen + CLI_COMPLETION_ROWS) < count) ? (head.chosen + CLI_COMPLETION_ROWS) : (count - 1u);
    }
    else if (cellul.eq(&(CatenaFinitaCfg){.src = name, .other = "Enter", .cap = 64ULL}) ||
             cellul.eq(&(CatenaFinitaCfg){.src = name, .other = "Tab", .cap = 64ULL}))
    {
        EMBED_CALL(panels_completion_accept, PanelsCtx, .at = head.chosen);
        return 1;
    }
    else if (cellul.eq(&(CatenaFinitaCfg){.src = name, .other = "Escape", .cap = 64ULL}))
    {
        EMBED_CALL(panels_completion_close, PanelsCtx, .at = 0u);
        return 1;
    }
    else
    {
        return 0;
    }
    EMBED_CALL(panels_completion_scrolled, PanelsCtx, .head = &head);
    (void)g_platform_guard->movable_buf_write(&(CarcerMovableCfg){
        .cell = g_cli_servers_panels.completion, .offset = 0ULL, .src = &head, .bytes = sizeof(PanelsListHead)});
    return 1;
}

int cli_servers_panels_key(const CliServersPanelsCfg *args)
{
    if (EMBED_CALL(panels_completion_key, PanelsCtx, .text = args->name))
    {
        return 1;
    }
    if (cellul.eq(&(CatenaFinitaCfg){.src = args->name, .other = "Escape", .cap = 64ULL}) &&
        (g_cli_servers_panels.signature_displayed || g_cli_servers_panels.hover_displayed))
    {
        cli_servers_panels_hide();
        return 1;
    }
    if (cellul.eq(&(CatenaFinitaCfg){.src = args->name, .other = "Mod+Space", .cap = 64ULL}))
    {
        g_cli_servers_panels.completion_forced = 1;
        EMBED_CALL(panels_completion_ask, PanelsCtx, .at = 0u);
        return 1;
    }
    EMBED_CALL(panels_hover_hide, PanelsCtx, .at = 0u);
    // a key that takes characters out saves the list open on the prefix left; any other key closes it
    if (g_cli_servers_panels.completion_open)
    {
        const int edits = cellul.eq(&(CatenaFinitaCfg){.src = args->name, .other = "Backspace", .cap = 64ULL}) ||
                          cellul.eq(&(CatenaFinitaCfg){.src = args->name, .other = "Delete", .cap = 64ULL});
        g_cli_servers_panels.completion_wanted = edits;
        if (!edits)
        {
            EMBED_CALL(panels_completion_close, PanelsCtx, .at = 0u);
        }
    }
    return 0;
}

void cli_servers_panels_text(const CliServersPanelsCfg *args)
{
    g_cli_servers_panels.changed = 1;
    EMBED_CALL(panels_hover_hide, PanelsCtx, .at = 0u);
    if ((args->length > 0ULL) && EMBED_CALL(panels_word_byte, PanelsCtx, .text = args->text + args->length - 1ULL))
    {
        g_cli_servers_panels.completion_wanted = 1;
    }
    else
    {
        g_cli_servers_panels.completion_wanted = 0;
        EMBED_CALL(panels_completion_close, PanelsCtx, .at = 0u);
    }
    if (EMBED_CALL(cli_text_at_size_classes.to_any, CliTextAtSizeClassesCfg, .text = args->text, .at = 0ULL,
                   .size = args->length, .set = "(,") < args->length)
    {
        g_cli_servers_panels.signature_due_ms = cli_clock_milliseconds() + CLI_PANELS_SIGNATURE_WAIT_MS;
    }
}

static void panels_signature_tree_run(void *context);
static void panels_signature_tree_done(void *context);

// A signature's lines as the document gives them: the ask they answer, the state the first line enters in, and the
// cursor's line among them
typedef struct
{
    PanelsSignatureAsk *ask;
    char state[CLI_PANELS_STATE];
    unsigned long long line;
} PanelsSignatureLines;

// the tree's signature of the call read off the lines the document gives
static void panels_signature_lines_read(const CliEachTextLengthCfg *args)
{
    PanelsSignatureLines *const lines = (PanelsSignatureLines *)args->context;
    PanelsSignatureAsk *const ask = lines->ask;
    char why[CLI_ERR_MSG_MAX_LEN];
    VerbaLinea ignored = {why, sizeof(why), 0ULL};
    // in the remote mode the far imp reads the signature off the same lines, from its own tree
    const CliSymbolsPathTextSizeOutCfg read = {.path = ask->path,
                                               .text = args->text,
                                               .size = args->length,
                                               .state = (lines->state[0] != '\0') ? lines->state : "root",
                                               .line = (unsigned int)lines->line,
                                               .col = (unsigned int)ask->cursor.col,
                                               .err_msg = &ignored,
                                               .store = &g_cli_servers_panels.signature};
    ask->found = cli_command_line_remote()
                     ? cli_remote_symbols_signature(&read)
                     : EMBED_CALL(cli_symbols_path_text_size_out.signature_read, CliSymbolsPathTextSizeOutCfg,
                                  .path = read.path, .text = read.text, .size = read.size, .state = read.state,
                                  .line = read.line, .col = read.col, .err_msg = read.err_msg, .store = read.store);
}

// the signature asked for the call the cursor is in, the tree's first, the cursor's place recorded as the one asked
// about
EMBED_INLINE void panels_signature_ask(const PanelsCtx *args)
{
    (void)args;
    const char *const key = EMBED_CALL(panels_viewed_key, PanelsCtx, .at = 0u);
    char path[CLI_PATH_MAX_LEN];
    CliPosition cursor;
    if ((key == NULL) || g_cli_servers_panels.signature_asking ||
        !EMBED_CALL(cli_view_path_type.path, CliViewPathTypeCfg, .key = key, .path_out = path) ||
        !EMBED_CALL(cli_view_cursor_table.cursor, CliViewCursorCfg, .key = key, .cursor = &cursor))
    {
        return;
    }
    PanelsSignatureAsk ask = {key, path, cursor, 0};
    g_cli_servers_panels.signature_position = cursor;
    g_cli_servers_panels.signature_asking = 1;
    panels_signature_tree_run(&ask);
    panels_signature_tree_done(&ask);
}

void cli_servers_panels_signature_show(void)
{
    EMBED_CALL(panels_signature_ask, PanelsCtx, .at = 0u);
}

// the text's lines from CLI_PANELS_SIGNATURE_LINES above the cursor's to the cursor's. For a paged text, the lines the
// page read. The read starts in the first line's state, and gives the tree's signature of the call
static void panels_signature_tree_run(void *context)
{
    PanelsSignatureAsk *const ask = (PanelsSignatureAsk *)context;
    unsigned long long low = 0ULL;
    unsigned long long high = 0ULL;
    (void)EMBED_CALL(cli_document_key_low.bounds, CliDocumentKeyLowCfg, .key = ask->key, .low = &low, .high = &high);
    const unsigned long long line = ask->cursor.line;
    const unsigned long long reach =
        (line > (CLI_PANELS_SIGNATURE_LINES - 1ULL)) ? (line - (CLI_PANELS_SIGNATURE_LINES - 1ULL)) : 0ULL;
    const unsigned long long start = (reach > low) ? reach : low;
    const unsigned long long top = (start < line) ? start : line;
    PanelsSignatureLines lines = {ask, {0}, line - top};
    (void)EMBED_CALL(cli_document_key.lines_each, CliDocumentKeyCfg, .key = ask->key, .first = top, .last = line,
                     .state = lines.state, .capacity = sizeof(lines.state), .each = panels_signature_lines_read,
                     .context = &lines);
}

// the tree's answer is, where the ask wrote one into the store
static void panels_signature_tree_done(void *context)
{
    PanelsSignatureAsk *const ask = (PanelsSignatureAsk *)context;
    EMBED_CALL(panels_signature_hide, PanelsCtx, .at = 0u);
    g_cli_servers_panels.signature_displayed = ask->found;
    ask->found = 0;
    g_cli_servers_panels.signature_asking = 0;
}

// What a serve job does: open the file in its server with its text, send its changed text, or send where its view rests
#define PANELS_SERVE_OPEN 0u
#define PANELS_SERVE_CHANGE 1u
#define PANELS_SERVE_VIEW 2u

// A serve job: what it does; the file's whole path and its language; the view's key, whose text the job reads. The
// view's first and last lines and the lines that open the regions around its first line, outermost first; and the
// problems' sink
struct PanelsServeJob
{
    unsigned int does;
    char full[CLI_PATH_MAX_LEN];
    char language[CLI_NAME_MAX_LEN];
    char key[CLI_NAME_MAX_LEN];
    unsigned int first;
    unsigned int last;
    unsigned int openers;
    unsigned int opener[CLI_PANELS_OPENERS];
    CliServersSink sink;
};

// the view's text the document gives sent to the job's server: opened in it, or sent as its changed text
static void panels_serve_text(const CliEachTextLengthCfg *args)
{
    const PanelsServeJob *const job = (const PanelsServeJob *)args->context;
    char why[CLI_ERR_MSG_MAX_LEN];
    VerbaLinea ignored = {why, sizeof(why), 0ULL};
    if (job->does == PANELS_SERVE_OPEN)
    {
        int served = 0;
        (void)EMBED_CALL(cli_servers_root.open, CliServersRootCfg, .root = g_cli_servers_panels.root, .path = job->full,
                         .language = job->language, .text = args->text, .size = args->length, .sink = &job->sink,
                         .served = &served, .err_msg = &ignored);
        return;
    }
    (void)EMBED_CALL(cli_servers_root.change, CliServersRootCfg, .path = job->full, .text = args->text,
                     .size = args->length, .err_msg = &ignored);
}

// One serve job on a thread of the servers, lined up by the view thread, which goes on at once. For an open or a
// change, the document reads the view's text on this thread and gives it to panels_serve_text. The server's open and
// change cut a slice, and the slice cut walks the file and its includes
static void panels_serve_job(const CliServersJobCfg *args)
{
    const PanelsServeJob *const job = (const PanelsServeJob *)args->job;
    char why[CLI_ERR_MSG_MAX_LEN];
    VerbaLinea ignored = {why, sizeof(why), 0ULL};
    if (job->does == PANELS_SERVE_VIEW)
    {
        char output_text[16];
        VerbaLinea output = {output_text, sizeof(output_text), 0ULL};
        (void)EMBED_CALL(cli_servers_path_out_err_msg.view, CliServersPathOutErrMsgCfg, .path = job->full,
                         .first = job->first, .last = job->last, .opener = job->opener, .openers = job->openers,
                         .out = &output, .err_msg = &ignored);
        return;
    }
    (void)EMBED_CALL(cli_document_key.text_each, CliDocumentKeyCfg, .key = job->key, .each = panels_serve_text,
                     .context = (void *)(embed_word)job);
}

// the serve job `job` passed to a thread of the servers: 1, or 0 where the jobs ring is full
static int panels_serve_later(const PanelsCtx *args)
{
    return EMBED_CALL(cli_servers_run_internal.later, CliServersRunCtx, .run = panels_serve_job, .job = args->job,
                      .size = sizeof(*args->job));
}

// the view under `key` opened in its language's server. The open goes in line for a thread of the servers with the
// view's text. The call marks the view served, and sends its view at the next step. That needs a view on a file of the
// tree, in a language the plugins know
static void panels_open_send(const PanelsCtx *args)
{
    char path[CLI_PATH_MAX_LEN];
    if ((g_cli_servers_panels.root == NULL) ||
        !EMBED_CALL(cli_view_path_type.path, CliViewPathTypeCfg, .key = args->key, .path_out = path) ||
        (path[0] == '\0'))
    {
        return;
    }
    PanelsServeJob job = {.does = PANELS_SERVE_OPEN};
    const int known = EMBED_CALL(cli_plugins_languages_path.language_for, CliPluginsLanguagesPathCfg, .path = path,
                                 .id_out = job.language);
    if (!known)
    {
        return;
    }
    VerbaLinea keyed = {job.key, sizeof(job.key), 0ULL};
    mmgr_line_put(&keyed, args->key);
    if (mmgr_line_finish(&keyed) == 0ULL)
    {
        return;
    }
    EMBED_CALL(cli_root_internal.full, CliRootCtx, .root = g_cli_servers_panels.root, .relative = path,
               .joined = job.full);
    job.sink = cli_servers_problems_sink(&(CliServersProblemsCfg){.root = g_cli_servers_panels.root});
    const int lined = EMBED_CALL(panels_serve_later, PanelsCtx, .job = &job);
    if (lined && EMBED_CALL(cli_view_full.served_set, CliViewFullCfg, .key = args->key, .full = job.full))
    {
        g_cli_servers_panels.view_sent = 0;
        g_cli_servers_panels.view_due_ms = cli_clock_milliseconds();
    }
}

// The view under `key`, about to close, lets go of its server. The server closes where its file has no view it serves.
// A view opened again under the same key opens in its server again
static void panels_closing(const char *key)
{
    if (cellul.eq(&(CatenaFinitaCfg){.src = key, .other = g_cli_servers_panels.open_key, .cap = CLI_NAME_MAX_LEN}))
    {
        g_cli_servers_panels.open_key[0] = '\0';
    }
    // the view sent is this one no more. The panels send a view opened again under its key anew
    if (cellul.eq(&(CatenaFinitaCfg){
            .src = key, .other = g_cli_servers_panels.sent_key, .cap = sizeof(g_cli_servers_panels.sent_key)}))
    {
        g_cli_servers_panels.sent_key[0] = '\0';
        g_cli_servers_panels.view_sent = 0;
    }
    char full[CLI_PATH_MAX_LEN];
    if (!EMBED_CALL(cli_view_full_type.serve, CliViewFullTypeCfg, .key = key, .full_out = full))
    {
        return;
    }
    // the view lets go of its server first. Then a view of the same file that the server still serves saves the
    // server's copy
    (void)EMBED_CALL(cli_view_full.served_set, CliViewFullCfg, .key = key, .full = "");
    char why[CLI_ERR_MSG_MAX_LEN];
    VerbaLinea ignored = {why, sizeof(why), 0ULL};
    if (!EMBED_CALL(cli_view_full.serving, CliViewFullCfg, .full = full))
    {
        (void)EMBED_CALL(cli_servers_path_out_err_msg_from_to.close, CliServersPathOutErrMsgFromToCfg, .path = full,
                         .err_msg = &ignored);
    }
}

// the view's text sent to the server on a thread of the servers. That needs a view the server serves, with a text that
// changed since the server last took it
static void panels_sync_post(const PanelsCtx *args)
{
    (void)args;
    const char *const key = EMBED_CALL(panels_viewed_key, PanelsCtx, .at = 0u);
    PanelsServeJob job = {.does = PANELS_SERVE_CHANGE};
    if ((key == NULL) || !EMBED_CALL(cli_view_full_type.serve, CliViewFullTypeCfg, .key = key, .full_out = job.full))
    {
        return;
    }
    if (!EMBED_CALL(cli_view_table.changed_clear, CliViewCfg, .key = key))
    {
        return;
    }
    g_cli_servers_panels.changed = 0;
    VerbaLinea keyed = {job.key, sizeof(job.key), 0ULL};
    mmgr_line_put(&keyed, key);
    if (mmgr_line_finish(&keyed) != 0ULL)
    {
        (void)EMBED_CALL(panels_serve_later, PanelsCtx, .job = &job);
    }
}

// the place where the view of the tab displayed rests, sent to the server on a thread of the servers. A view the server
// does not serve yet opens in its server first
EMBED_INLINE void panels_view_send(const PanelsCtx *args)
{
    (void)args;
    g_cli_servers_panels.view_due_ms = 0ULL;
    const char *const key = EMBED_CALL(panels_viewed_key, PanelsCtx, .at = 0u);
    if (key == NULL)
    {
        return;
    }
    PanelsServeJob job = {.does = PANELS_SERVE_VIEW};
    if (!EMBED_CALL(cli_view_full_type.serve, CliViewFullTypeCfg, .key = key, .full_out = job.full))
    {
        // a view opens in its server once, the first time it rests
        if (!cellul.eq(&(CatenaFinitaCfg){.src = key, .other = g_cli_servers_panels.open_key, .cap = CLI_NAME_MAX_LEN}))
        {
            memor.cpy(&(MemoriaCfg){
                .dst = g_cli_servers_panels.open_key,
                .src = key,
                .bytes = (embed_word)cellul.len(&(CatenaFinitaCfg){.src = key, .cap = CLI_NAME_MAX_LEN - 1u}) + 1u});
            EMBED_CALL(panels_open_send, PanelsCtx, .key = key);
        }
        return;
    }
    const unsigned long long first = g_cli_servers_panels.view_top;
    const unsigned int rows = g_cli_servers_panels.rows;
    unsigned long long last = first + ((rows > 0u) ? (rows - 1u) : 0u);
    last = ((g_cli_servers_panels.view_lines > 0ULL) && (last >= g_cli_servers_panels.view_lines))
               ? (g_cli_servers_panels.view_lines - 1ULL)
               : last;
    // a line of a text a view shows is below 2^32
    job.first = (unsigned int)first;
    job.last = (unsigned int)last;
    job.openers = EMBED_CALL(cli_document_key_line.openers, CliDocumentKeyLineCfg, .key = key, .line = job.first,
                             .opener = job.opener, .max_u32 = CLI_PANELS_OPENERS);
    if (EMBED_CALL(panels_serve_later, PanelsCtx, .job = &job))
    {
        g_cli_servers_panels.view_sent = 1;
        g_cli_servers_panels.view_rows = rows;
        VerbaLinea sent = {g_cli_servers_panels.sent_key, sizeof(g_cli_servers_panels.sent_key), 0ULL};
        mmgr_line_put(&sent, key);
        (void)mmgr_line_finish(&sent);
    }
}

// a frame of a view put in place. For the view displayed, the panels follow its cursor, its top line, its lines and
// its rows. Where the cursor or the view moved, the panels ask the server again
static void panels_drawn(const CliViewDrawn *args)
{
    const char *const key = EMBED_CALL(panels_viewed_key, PanelsCtx, .at = 0u);
    if ((key == NULL) || !cellul.eq(&(CatenaFinitaCfg){.src = key, .other = args->key, .cap = CLI_NAME_MAX_LEN}))
    {
        return;
    }
    g_cli_servers_panels.rows = args->rows;
    g_cli_servers_panels.cursor = args->cursor;
    // the server has where this view rests: the view sent is this one, at this top and these rows
    const int rested =
        g_cli_servers_panels.view_sent && (g_cli_servers_panels.view_top == args->top) &&
        (g_cli_servers_panels.view_rows == args->rows) &&
        cellul.eq(&(CatenaFinitaCfg){
            .src = g_cli_servers_panels.sent_key, .other = key, .cap = sizeof(g_cli_servers_panels.sent_key)});
    g_cli_servers_panels.view_top = args->top;
    g_cli_servers_panels.view_lines = args->lines;
    if (!rested)
    {
        g_cli_servers_panels.view_sent = 0;
        g_cli_servers_panels.view_due_ms = cli_clock_milliseconds() + CLI_PANELS_VIEW_REST_MS;
    }
    EMBED_CALL(panels_completion_follow, PanelsCtx, .key = key);
    EMBED_CALL(panels_hints_follow, PanelsCtx, .key = key);
    EMBED_CALL(panels_sync_post, PanelsCtx, .at = 0u);
    if (g_cli_servers_panels.completion_wanted)
    {
        EMBED_CALL(panels_completion_ask, PanelsCtx, .at = 0u);
    }
    const int moved = (args->cursor.line != g_cli_servers_panels.signature_position.line) ||
                      (args->cursor.col != g_cli_servers_panels.signature_position.col);
    if (g_cli_servers_panels.signature_displayed && !g_cli_servers_panels.signature_asking && moved)
    {
        EMBED_CALL(panels_signature_ask, PanelsCtx, .at = 0u);
    }
}

unsigned long long cli_servers_panels_due_ms(void)
{
    const unsigned long long dues[] = {g_cli_servers_panels.hover_due_ms,  g_cli_servers_panels.hover_take_ms,
                                       g_cli_servers_panels.hover_hide_ms, g_cli_servers_panels.signature_due_ms,
                                       g_cli_servers_panels.view_due_ms,   g_cli_servers_panels.hints_due_ms,
                                       g_cli_servers_panels.hints_take_ms};
    unsigned long long earliest = 0ULL;
    for (unsigned int at = 0u; at < (sizeof(dues) / sizeof(dues[0])); at += 1u)
    {
        earliest = ((dues[at] != 0ULL) && ((earliest == 0ULL) || (dues[at] < earliest))) ? dues[at] : earliest;
    }
    return earliest;
}

// What the panels show, as the step compares it before and after: the hover and its place, the list open, and the
// signature. A step that changes none of it owes no frame.
typedef struct
{
    int hover_displayed;
    unsigned long long hover_length;
    unsigned long long hover_line;
    unsigned long long hover_from;
    unsigned long long hover_to;
    int completion_open;
    int signature_displayed;
} PanelsShown;

// what the panels show now
EMBED_INLINE PanelsShown panels_shown(const PanelsCtx *args)
{
    (void)args;
    return (PanelsShown){g_cli_servers_panels.hover_displayed,    g_cli_servers_panels.hover_length,
                         g_cli_servers_panels.hover_line,         g_cli_servers_panels.hover_from,
                         g_cli_servers_panels.hover_to,           g_cli_servers_panels.completion_open,
                         g_cli_servers_panels.signature_displayed};
}

int cli_servers_panels_step(void)
{
    const unsigned long long now_ms = cli_clock_milliseconds();
    const PanelsShown before = EMBED_CALL(panels_shown, PanelsCtx, .at = 0u);
    int asked = 0;
    EMBED_CALL(panels_hover_answers_taken, PanelsCtx, .at = 0u);
    // The view thread takes an answer still to come at the next deadline, until CLI_PANELS_HOVER_ANSWER_MS after the
    // ask
    if ((g_cli_servers_panels.hover_take_ms != 0ULL) && (now_ms >= g_cli_servers_panels.hover_take_ms))
    {
        g_cli_servers_panels.hover_take_ms =
            ((now_ms - g_cli_servers_panels.hover_asked_ms) < CLI_PANELS_HOVER_ANSWER_MS)
                ? now_ms + CLI_PANELS_HOVER_TAKE_MS
                : 0ULL;
    }
    if ((g_cli_servers_panels.hover_hide_ms != 0ULL) && (now_ms >= g_cli_servers_panels.hover_hide_ms))
    {
        EMBED_CALL(panels_hover_hide, PanelsCtx, .at = 0u);
    }
    if ((g_cli_servers_panels.hover_due_ms != 0ULL) && (now_ms >= g_cli_servers_panels.hover_due_ms))
    {
        g_cli_servers_panels.hover_due_ms = 0ULL;
        g_cli_servers_panels.hover_ask += 1ULL;
        EMBED_CALL(panels_hover_ask, PanelsCtx, .at = 0u);
    }
    if ((g_cli_servers_panels.signature_due_ms != 0ULL) && (now_ms >= g_cli_servers_panels.signature_due_ms))
    {
        g_cli_servers_panels.signature_due_ms = 0ULL;
        EMBED_CALL(panels_signature_ask, PanelsCtx, .at = 0u);
        // a signature asked for anew can change what it shows while it stays displayed
        asked = g_cli_servers_panels.signature_displayed;
    }
    if ((g_cli_servers_panels.view_due_ms != 0ULL) && (now_ms >= g_cli_servers_panels.view_due_ms))
    {
        EMBED_CALL(panels_view_send, PanelsCtx, .at = 0u);
    }
    // hints that came or went change the editor's rows
    asked = EMBED_CALL(panels_hints_step, PanelsCtx, .at = 0u) || asked;
    const PanelsShown after = EMBED_CALL(panels_shown, PanelsCtx, .at = 0u);
    // The step compares member by member. The padding of PanelsShown holds no set value, and a compare of its bytes can
    // differ where no member changed
    return asked || (before.hover_displayed != after.hover_displayed) || (before.hover_length != after.hover_length) ||
           (before.hover_line != after.hover_line) || (before.hover_from != after.hover_from) ||
           (before.hover_to != after.hover_to) || (before.completion_open != after.completion_open) ||
           (before.signature_displayed != after.signature_displayed);
}

// the views' moments the panels take: each frame put in place, and each view about to close. A view opens in its
// server as it first rests, not as it opens
static const CliViewWatcher s_panels_watcher = {panels_drawn, NULL, panels_closing};

void cli_servers_panels_begin(const CliServersPanelsCfg *args)
{
    g_cli_servers_panels.root = args->root;
    panels_hover_ring_positioned();
    panels_hints_ring_positioned();
    // the two list cells, the one displayed and the one built, each taken once at its max
    if (g_cli_servers_panels.completion == NULL)
    {
        g_cli_servers_panels.completion =
            g_platform_guard->movable_buf_alloc(sizeof(PanelsCompletion), g_cli_servers_owner);
    }
    if (g_cli_servers_panels.completion_built == NULL)
    {
        g_cli_servers_panels.completion_built =
            g_platform_guard->movable_buf_alloc(sizeof(PanelsCompletion), g_cli_servers_owner);
    }
    cli_view_watch(&(CliViewAtCfg){.watcher = &s_panels_watcher});
}

void cli_servers_panels_end(void)
{
    cli_view_watch(&(CliViewAtCfg){.watcher = NULL});
    cli_servers_panels_hide();
    // every answer pushed and not taken goes back with the panels
    EMBED_CALL(panels_hover_answers_taken, PanelsCtx, .at = 0u);
    panels_hints_ended();
    (void)g_platform_guard->movable_buf_release(g_cli_servers_panels.completion, g_cli_servers_owner);
    g_cli_servers_panels.completion = NULL;
    (void)g_platform_guard->movable_buf_release(g_cli_servers_panels.completion_built, g_cli_servers_owner);
    g_cli_servers_panels.completion_built = NULL;
    g_cli_servers_panels.root = NULL;
}

int cli_servers_panels_hover(const CliServersPanelsCfg *args)
{
    if (!g_cli_servers_panels.hover_displayed)
    {
        return 0;
    }
    *args->hover_out = (CliHoverPanel){g_cli_servers_panels.hover_text, g_cli_servers_panels.hover_length,
                                       g_cli_servers_panels.hover_line, g_cli_servers_panels.hover_from,
                                       g_cli_servers_panels.hover_to};
    return 1;
}

int cli_servers_panels_completion(const CliServersPanelsCfg *args)
{
    // the prefix copied into the panels' own bytes, which the caller reads before the next read
    static char s_prefix[CLI_PANELS_WORD];
    PanelsListHead head = {0};
    const int opened = g_cli_servers_panels.completion_open && (g_cli_servers_panels.completion != NULL);
    if (opened)
    {
        (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){
            .cell = g_cli_servers_panels.completion, .offset = 0ULL, .dst = &head, .bytes = sizeof(head)});
    }
    if (!opened || (head.count == 0u))
    {
        return 0;
    }
    const unsigned int rows =
        ((head.count - head.first) < CLI_COMPLETION_ROWS) ? (head.count - head.first) : CLI_COMPLETION_ROWS;
    memor.cpy(&(MemoriaCfg){.dst = s_prefix, .src = head.prefix, .bytes = head.prefix_length + 1ULL});
    *args->panel = (CliCompletionPanel){head.line, head.from, s_prefix, head.count, head.first, rows, head.chosen};
    return 1;
}

int cli_servers_panels_completion_row(const CliServersPanelsCfg *args)
{
    // the texts of the row `args->row` copied out of the cell into the rows' own bytes, one set for each row displayed.
    // The caller reads them before the list changes
    static char s_label[CLI_COMPLETION_ROWS][CLI_PANELS_LABEL_MAX];
    static char s_type[CLI_COMPLETION_ROWS][CLI_PANELS_TYPE_MAX];
    static char s_detail[CLI_COMPLETION_ROWS][CLI_PANELS_DETAIL_MAX];
    PanelsListHead head = {0};
    const int opened = g_cli_servers_panels.completion_open && (g_cli_servers_panels.completion != NULL);
    if (opened)
    {
        (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){
            .cell = g_cli_servers_panels.completion, .offset = 0ULL, .dst = &head, .bytes = sizeof(head)});
    }
    if ((args->row >= CLI_COMPLETION_ROWS) || !opened || ((head.first + args->row) >= head.count))
    {
        return 0;
    }
    PanelsItem item;
    {
        unsigned int ranked_at = 0u;
        (void)g_platform_guard->movable_buf_read(
            &(CarcerMovableCfg){.cell = g_cli_servers_panels.completion,
                                .offset = offsetof(PanelsCompletion, ranked) +
                                          ((unsigned long long)(head.first + args->row) * sizeof(ranked_at)),
                                .dst = &ranked_at,
                                .bytes = sizeof(ranked_at)});
        (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){
            .cell = g_cli_servers_panels.completion,
            .offset = offsetof(PanelsCompletion, item) + ((unsigned long long)ranked_at * sizeof(PanelsItem)),
            .dst = &item,
            .bytes = sizeof(PanelsItem)});
    }
    if (item.label_length != 0u)
    {
        (void)g_platform_guard->movable_buf_read(
            &(CarcerMovableCfg){.cell = g_cli_servers_panels.completion,
                                .offset = offsetof(PanelsCompletion, text) + item.label,
                                .dst = s_label[args->row],
                                .bytes = item.label_length});
    }
    s_label[args->row][item.label_length] = '\0';
    if (item.type_length != 0u)
    {
        (void)g_platform_guard->movable_buf_read(
            &(CarcerMovableCfg){.cell = g_cli_servers_panels.completion,
                                .offset = offsetof(PanelsCompletion, text) + item.type,
                                .dst = s_type[args->row],
                                .bytes = item.type_length});
    }
    s_type[args->row][item.type_length] = '\0';
    if (item.detail_length != 0u)
    {
        (void)g_platform_guard->movable_buf_read(
            &(CarcerMovableCfg){.cell = g_cli_servers_panels.completion,
                                .offset = offsetof(PanelsCompletion, text) + item.detail,
                                .dst = s_detail[args->row],
                                .bytes = item.detail_length});
    }
    s_detail[args->row][item.detail_length] = '\0';
    // the prefix marks a label it starts, case aside; a prefix is far inside what an unsigned int represents
    *args->out =
        (CliCompletionRow){s_label[args->row],
                           item.label_length,
                           s_type[args->row],
                           s_detail[args->row],
                           item.detail_length,
                           ((head.prefix_length > 0ULL) && (item.score >= 4u)) ? (unsigned int)head.prefix_length : 0u};
    return 1;
}

const CliSignaturePanel *cli_servers_panels_signature(void)
{
    return g_cli_servers_panels.signature_displayed ? &g_cli_servers_panels.signature.panel : NULL;
}
