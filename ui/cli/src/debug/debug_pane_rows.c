// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// debug_pane_rows.c: the Debug pane's rows.
//
// Frames: the call reads the stopped thread's stack once a stop. Each frame holds its function, its file's name and
// line, and its path. The path goes from the tree's top where the file is in the tree.
//
// Variables: each watch evaluated in the chosen frame, then the chosen frame's scopes. The first scope is open until a
// close, and the rest stay shut until an open. Then the variables of each open scope, and under each open variable its
// own, to CLI_DEBUG_DEPTH levels. The call reads them again whole as the reader chooses a frame, or as a row opens or
// closes. A row's key is its path of labels. The open set keeps, in byte order for a binary search, the keys whose rows
// are the reverse of how they first show.
//
// Console: a ring of lines over one movable text cell. A piece of output with no line end runs on into the last line of
// its type. Past CLI_DEBUG_CONSOLE_LINES lines, the oldest line goes, and its bytes go with the next compaction. The
// call reads every entry and text out of its cell by copy where it uses it.
#include "debug_internal.h"
#include "debug_pane_internal.h"

#include "../command_line/rings.h"
#include "../text/text.h"

// the bytes of a scratch that a session's answer goes into, and the max bytes of a row's key. Also the first size of
// the console's text cell, and the notices of the views with no rows of their own
#define ROWS_ANSWER (1ULL << 20u)
#define ROWS_KEY 4096u
#define ROWS_CONSOLE_TEXT 4096ULL
#define ROWS_FRAMES_NONE "The call stack shows when the program stops."
#define ROWS_FRAMES_RUNNING "The program runs."
#define ROWS_VARIABLES_NONE "Variables show here when the program stops."

typedef struct
{
    const char *root;
    const char *text;
    unsigned long long length;
    unsigned long long extra;
    long long reference;
    unsigned int depth;
    unsigned int at;
    CliDebugPaneStore *store;
    const CliJson *json;
    CliJson *tree;
    int framed;
    unsigned int node;
    const char *name;
    unsigned long long *length_out;
    long long *value;
    CliDebugPaneEntry *entry_out;
    CliDebugPaneRow *row;
} DebugPaneRowsCtx;

// whether `length` bytes of `text` start a path outside any tree: a root, a drive or a share
EMBED_INLINE int rows_absolute(const DebugPaneRowsCtx *args)
{
    // The call reads the top from the first three bytes of the text, with a terminator. The read stays inside the text.
    // A drive with no separator after it is no root
    char head[4] = {0};
    memor.cpy(&(MemoriaCfg){.dst = head, .src = args->text, .bytes = (args->length < 3ULL) ? args->length : 3ULL});
    const unsigned long long top = EMBED_CALL(cli_path_internal.top, CliPathCtx, .path = head);
    return (top != 0ULL) && (top != 2ULL);
}

// a path that the adapter wrote, as the JSON string that the pane reads it as. It goes from the tree's top where it is
// under the tree that `context` carries, else as it came
static void rows_path_written(const CliDebugPathWrittenCfg *args)
{
    const char *const root = (const char *)args->context;
    const unsigned long long path_length = cellul.len(&(CatenaFinitaCfg){.src = args->path, .cap = CLI_PATH_MAX_LEN});
    const unsigned long long root_length =
        (root != NULL) ? cellul.len(&(CatenaFinitaCfg){.src = root, .cap = CLI_PATH_MAX_LEN}) : 0ULL;
    int under = (root_length != 0ULL) && (path_length > root_length + 1ULL);
    for (unsigned long long at = 0ULL; under && (at < root_length); at += 1ULL)
    {
        const char path_byte = (args->path[at] == '\\') ? '/' : args->path[at];
        const char root_byte = (root[at] == '\\') ? '/' : root[at];
        under = path_byte == root_byte;
    }
    under = under && ((args->path[root_length] == '/') || (args->path[root_length] == '\\'));
    const unsigned long long from = under ? root_length + 1ULL : 0ULL;
    EMBED_CALL(cli_json_tree_length_out.json_quoted_lossy, CliJsonTreeLengthOutCfg, .out = args->out,
               .text_bytes = (const unsigned char *)(args->path + from), .length = path_length - from);
}

// the string member `name` of `node`, its bytes into `length_out`: NULL where it has none
EMBED_INLINE const char *rows_member(const DebugPaneRowsCtx *args)
{
    *args->length_out = 0ULL;
    return EMBED_CALL(cli_json_tree_node_length.json_string, CliJsonTreeNodeLengthCfg, .json_read = args->json,
                      .node = EMBED_CALL(cli_json_tree_object.json_member, CliJsonTreeObjectCfg,
                                         .json_read = args->json, .object = args->node, .name = args->name),
                      .length_pointer = args->length_out);
}

// the number member `name` of `node` into `value`: 1, or 0 where it has none
EMBED_INLINE int rows_number(const DebugPaneRowsCtx *args)
{
    return EMBED_CALL(cli_debug_json_node_internal.debug_sign, CliDebugJsonNodeCtx, .json = args->json,
                      .node = EMBED_CALL(cli_json_tree_object.json_member, CliJsonTreeObjectCfg,
                                         .json_read = args->json, .object = args->node, .name = args->name),
                      .value = args->value);
}

// the order of `length` bytes of `text` against the key of the open set's entry `at`: below 0, 0 or above 0; the key
// read into this call's bytes
EMBED_INLINE int rows_key_order(const DebugPaneRowsCtx *args)
{
    CliDebugPaneStore *const flipped = &g_cli_debug_pane.flipped;
    CliDebugPaneEntry entry;
    (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){.cell = flipped->entry,
                                                                 .offset = CLI_DEBUG_PANE_ENTRY_AT(args->at),
                                                                 .dst = &entry,
                                                                 .bytes = sizeof(CliDebugPaneEntry)});
    char key[ROWS_KEY];
    EMBED_CALL(cli_debug_pane_internal.text_read, CliDebugPaneCtx, .store = flipped, .offset = entry.text,
               .length = entry.text_length, .text_out = key, .capacity = sizeof(key));
    const unsigned long long shorter = (args->length < entry.text_length) ? args->length : entry.text_length;
    const unsigned long long differs = cellul.diff(
        &(CatenaFinitaCfg){.src = args->text, .cap = (size_t)shorter, .other = key, .other_cap = (size_t)shorter});
    if (differs < shorter)
    {
        // a byte read as unsigned carries its eight bits, the order the keys sort by
        return ((unsigned char)args->text[differs] < (unsigned char)key[differs]) ? -1 : 1;
    }
    if (args->length == entry.text_length)
    {
        return 0;
    }
    return (args->length < entry.text_length) ? -1 : 1;
}

// the first entry of the open set whose key is at least `length` bytes of `text`, by a binary search over the sorted
// keys
EMBED_INLINE unsigned int rows_key_place(const DebugPaneRowsCtx *args)
{
    unsigned int low = 0u;
    unsigned int high = g_cli_debug_pane.flipped.count;
    while (low < high)
    {
        const unsigned int middle = low + ((high - low) / 2u);
        if (EMBED_CALL(rows_key_order, DebugPaneRowsCtx, .text = args->text, .length = args->length, .at = middle) > 0)
        {
            low = middle + 1u;
        }
        else
        {
            high = middle;
        }
    }
    return low;
}

// whether the key of `length` bytes of `text` is in the open set
EMBED_INLINE int rows_flipped(const DebugPaneRowsCtx *args)
{
    const unsigned int place = EMBED_CALL(rows_key_place, DebugPaneRowsCtx, .text = args->text, .length = args->length);
    return (place < g_cli_debug_pane.flipped.count) &&
           (EMBED_CALL(rows_key_order, DebugPaneRowsCtx, .text = args->text, .length = args->length, .at = place) == 0);
}

// a row's texts put into the store, with `length` bytes of `text` as its first. The entry is zero but for the text. The
// call returns its place, CLI_DEBUG_PANE_NO_ENTRY where the cells cannot meet it, and writes the entry into `entry_out`
EMBED_INLINE unsigned int rows_entry(const DebugPaneRowsCtx *args)
{
    const unsigned int at = EMBED_CALL(cli_debug_pane_internal.entry_put, CliDebugPaneCtx, .store = args->store);
    if (at == CLI_DEBUG_PANE_NO_ENTRY)
    {
        return at;
    }
    CliDebugPaneEntry *const entry = args->entry_out;
    *entry = (CliDebugPaneEntry){0};
    entry->text = EMBED_CALL(cli_debug_pane_internal.text_put, CliDebugPaneCtx, .store = args->store,
                             .text = args->text, .length = args->length);
    entry->text_length = (entry->text != CLI_DEBUG_PANE_NONE) ? args->length : 0ULL;
    entry->text = (entry->text != CLI_DEBUG_PANE_NONE) ? entry->text : 0ULL;
    (void)g_platform_guard->movable_buf_write(&(CarcerMovableCfg){.cell = args->store->entry,
                                                                  .offset = CLI_DEBUG_PANE_ENTRY_AT(at),
                                                                  .src = entry,
                                                                  .bytes = sizeof(CliDebugPaneEntry)});
    return at;
}

// the key of `length` bytes of `text` put into the open set where it is not there, else taken out. The call takes the
// set's cells anew, to fit the keys left, as one goes
EMBED_INLINE void rows_flip(const DebugPaneRowsCtx *args)
{
    CliDebugPaneStore *const flipped = &g_cli_debug_pane.flipped;
    const unsigned int place = EMBED_CALL(rows_key_place, DebugPaneRowsCtx, .text = args->text, .length = args->length);
    if ((place < flipped->count) &&
        (EMBED_CALL(rows_key_order, DebugPaneRowsCtx, .text = args->text, .length = args->length, .at = place) == 0))
    {
        CliDebugPaneStore left = {0};
        for (unsigned int at = 0u; at < flipped->count; at += 1u)
        {
            if (at == place)
            {
                continue;
            }
            CliDebugPaneEntry entry;
            (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){.cell = flipped->entry,
                                                                         .offset = CLI_DEBUG_PANE_ENTRY_AT(at),
                                                                         .dst = &entry,
                                                                         .bytes = sizeof(CliDebugPaneEntry)});
            char key[ROWS_KEY];
            EMBED_CALL(cli_debug_pane_internal.text_read, CliDebugPaneCtx, .store = flipped, .offset = entry.text,
                       .length = entry.text_length, .text_out = key, .capacity = sizeof(key));
            CliDebugPaneEntry retained;
            if (EMBED_CALL(rows_entry, DebugPaneRowsCtx, .store = &left, .text = key, .length = entry.text_length,
                           .entry_out = &retained) == CLI_DEBUG_PANE_NO_ENTRY)
            {
                break;
            }
        }
        EMBED_CALL(cli_debug_pane_internal.store_empty, CliDebugPaneCtx, .store = flipped);
        *flipped = left;
        return;
    }
    const unsigned long long text = EMBED_CALL(cli_debug_pane_internal.text_put, CliDebugPaneCtx, .store = flipped,
                                               .text = args->text, .length = args->length);
    const unsigned int last = (text != CLI_DEBUG_PANE_NONE)
                                  ? EMBED_CALL(cli_debug_pane_internal.entry_put, CliDebugPaneCtx, .store = flipped)
                                  : CLI_DEBUG_PANE_NO_ENTRY;
    if (last == CLI_DEBUG_PANE_NO_ENTRY)
    {
        return;
    }
    // the entries from the place on moved up one, from the last down, the new key's entry written at the place
    for (unsigned int at = last; at > place; at -= 1u)
    {
        CliDebugPaneEntry moved;
        (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){.cell = flipped->entry,
                                                                     .offset = CLI_DEBUG_PANE_ENTRY_AT(at - 1u),
                                                                     .dst = &moved,
                                                                     .bytes = sizeof(CliDebugPaneEntry)});
        (void)g_platform_guard->movable_buf_write(&(CarcerMovableCfg){.cell = flipped->entry,
                                                                      .offset = CLI_DEBUG_PANE_ENTRY_AT(at),
                                                                      .src = &moved,
                                                                      .bytes = sizeof(CliDebugPaneEntry)});
    }
    CliDebugPaneEntry entry = {0};
    entry.text = text;
    entry.text_length = args->length;
    (void)g_platform_guard->movable_buf_write(&(CarcerMovableCfg){.cell = flipped->entry,
                                                                  .offset = CLI_DEBUG_PANE_ENTRY_AT(place),
                                                                  .src = &entry,
                                                                  .bytes = sizeof(CliDebugPaneEntry)});
}

// the request's answer, `length` bytes of `text`, read into `tree` in a cell sized to it, the caller's to release:
// its root, CLI_JSON_NONE where it is not JSON
EMBED_INLINE unsigned int rows_answer_read(const DebugPaneRowsCtx *args)
{
    char why[CLI_ERR_MSG_MAX_LEN];
    VerbaLinea err_msg = {why, sizeof(why), 0ULL};
    return EMBED_CALL(cli_json_tree_text_size_err_msg.json_alloc, CliJsonTreeTextSizeErrMsgCfg, .json = args->tree,
                      .text = args->text, .size = args->length, .err_msg = &err_msg, .owner = g_cli_debug_pane_owner);
}

// the variables of `reference` put after the store's rows at `depth`. Each key is `length` bytes of `text`, a slash and
// its name. Under each open one go its own, to CLI_DEBUG_DEPTH levels
EMBED_INLINE void rows_variables_under(const DebugPaneRowsCtx *args)
{
    char *const scratch = g_platform_guard->temporary_buf_alloc(ROWS_ANSWER, g_cli_debug_pane_owner);
    if (scratch == NULL)
    {
        return;
    }
    VerbaLinea out = {scratch, ROWS_ANSWER, 0ULL};
    char why[CLI_ERR_MSG_MAX_LEN];
    VerbaLinea err_msg = {why, sizeof(why), 0ULL};
    const int answered = g_cli_debug_pane.requests->variables(&(CliDebugOutCfg){
        .out = &out, .err_msg = &err_msg, .id = g_cli_debug_pane.session, .reference = args->reference});
    CliJson json = {0};
    const unsigned int root =
        (answered && mmgr_line_ok(&out))
            ? EMBED_CALL(rows_answer_read, DebugPaneRowsCtx, .tree = &json, .text = scratch, .length = out.at)
            : CLI_JSON_NONE;
    g_platform_guard->persistent_buf_release(scratch, g_cli_debug_pane_owner);
    for (unsigned int at = 0u; root != CLI_JSON_NONE; at += 1u)
    {
        const unsigned int one = EMBED_CALL(cli_json_tree_array_index.json_item, CliJsonTreeArrayIndexCfg,
                                            .json_read = &json, .array = root, .index = at);
        if (one == CLI_JSON_NONE)
        {
            break;
        }
        unsigned long long name_length = 0ULL;
        unsigned long long value_length = 0ULL;
        unsigned long long type_length = 0ULL;
        long long reference = 0LL;
        const char *const name = EMBED_CALL(rows_member, DebugPaneRowsCtx, .json = &json, .node = one, .name = "name",
                                            .length_out = &name_length);
        const char *const value = EMBED_CALL(rows_member, DebugPaneRowsCtx, .json = &json, .node = one, .name = "value",
                                             .length_out = &value_length);
        const char *const type = EMBED_CALL(rows_member, DebugPaneRowsCtx, .json = &json, .node = one, .name = "type",
                                            .length_out = &type_length);
        (void)EMBED_CALL(rows_number, DebugPaneRowsCtx, .json = &json, .node = one, .name = "reference",
                         .value = &reference);
        char key[ROWS_KEY];
        VerbaLinea key_line = {key, sizeof(key), 0ULL};
        mmgr_line_put_n(&key_line, args->text, args->length);
        mmgr_line_ch(&key_line, '/');
        mmgr_line_put_n(&key_line, (name != NULL) ? name : "", name_length);
        const int keyed = mmgr_line_ok(&key_line);
        const int opens = reference != 0LL;
        const int open =
            opens && keyed && EMBED_CALL(rows_flipped, DebugPaneRowsCtx, .text = key, .length = key_line.at);
        CliDebugPaneEntry entry;
        const unsigned int place =
            EMBED_CALL(rows_entry, DebugPaneRowsCtx, .store = args->store, .text = (name != NULL) ? name : "",
                       .length = name_length, .entry_out = &entry);
        if (place == CLI_DEBUG_PANE_NO_ENTRY)
        {
            break;
        }
        entry.type = CLI_DEBUG_ROW_VARIABLE;
        entry.depth = args->depth;
        entry.opens = opens ? 1u : 0u;
        entry.open = open ? 1u : 0u;
        entry.reference = reference;
        entry.second = EMBED_CALL(cli_debug_pane_internal.text_put, CliDebugPaneCtx, .store = args->store,
                                  .text = (value != NULL) ? value : "", .length = value_length);
        entry.second_length = value_length;
        entry.third = EMBED_CALL(cli_debug_pane_internal.text_put, CliDebugPaneCtx, .store = args->store,
                                 .text = (type != NULL) ? type : "", .length = type_length);
        entry.third_length = type_length;
        entry.key = EMBED_CALL(cli_debug_pane_internal.text_put, CliDebugPaneCtx, .store = args->store, .text = key,
                               .length = keyed ? key_line.at : 0ULL);
        entry.key_length = keyed ? key_line.at : 0ULL;
        (void)g_platform_guard->movable_buf_write(&(CarcerMovableCfg){.cell = args->store->entry,
                                                                      .offset = CLI_DEBUG_PANE_ENTRY_AT(place),
                                                                      .src = &entry,
                                                                      .bytes = sizeof(CliDebugPaneEntry)});
        if (open && (args->depth < CLI_DEBUG_DEPTH))
        {
            EMBED_CALL(rows_variables_under, DebugPaneRowsCtx, .store = args->store, .reference = reference,
                       .depth = args->depth + 1u, .text = key, .length = key_line.at);
        }
    }
    g_platform_guard->persistent_buf_release(json.node, g_cli_debug_pane_owner);
}

// a watch's row put into the store. Its expression is `length` bytes of `text`, with its end after them. The call
// evaluates it in the frame `reference` where one is `framed`. The row holds its value and type, or why the evaluation
// failed as its value
EMBED_INLINE void rows_watch(const DebugPaneRowsCtx *args)
{
    CliDebugPaneEntry entry;
    const unsigned int place = EMBED_CALL(rows_entry, DebugPaneRowsCtx, .store = args->store, .text = args->text,
                                          .length = args->length, .entry_out = &entry);
    if (place == CLI_DEBUG_PANE_NO_ENTRY)
    {
        return;
    }
    entry.type = CLI_DEBUG_ROW_WATCH;
    (void)g_platform_guard->movable_buf_write(&(CarcerMovableCfg){.cell = args->store->entry,
                                                                  .offset = CLI_DEBUG_PANE_ENTRY_AT(place),
                                                                  .src = &entry,
                                                                  .bytes = sizeof(CliDebugPaneEntry)});
    if (!args->framed)
    {
        return;
    }
    char *const scratch = g_platform_guard->temporary_buf_alloc(ROWS_ANSWER, g_cli_debug_pane_owner);
    if (scratch == NULL)
    {
        return;
    }
    VerbaLinea out = {scratch, ROWS_ANSWER, 0ULL};
    char why[CLI_ERR_MSG_MAX_LEN];
    VerbaLinea err_msg = {why, sizeof(why), 0ULL};
    const int evaluated = g_cli_debug_pane.requests->evaluate(&(CliDebugOutErrMsgCfg){.out = &out,
                                                                                      .err_msg = &err_msg,
                                                                                      .id = g_cli_debug_pane.session,
                                                                                      .frame = args->reference,
                                                                                      .expression = args->text,
                                                                                      .has_frame = 1,
                                                                                      .context_text = "watch"});
    CliJson json = {0};
    const unsigned int root =
        (evaluated && mmgr_line_ok(&out))
            ? EMBED_CALL(rows_answer_read, DebugPaneRowsCtx, .tree = &json, .text = scratch, .length = out.at)
            : CLI_JSON_NONE;
    unsigned long long value_length = 0ULL;
    unsigned long long type_length = 0ULL;
    const char *const value = (root != CLI_JSON_NONE)
                                  ? EMBED_CALL(rows_member, DebugPaneRowsCtx, .json = &json, .node = root,
                                               .name = "value", .length_out = &value_length)
                                  : NULL;
    const char *const type = (root != CLI_JSON_NONE)
                                 ? EMBED_CALL(rows_member, DebugPaneRowsCtx, .json = &json, .node = root,
                                              .name = "type", .length_out = &type_length)
                                 : NULL;
    const int failed = value == NULL;
    const unsigned long long refused = mmgr_line_ok(&err_msg) ? err_msg.at : 0ULL;
    entry.failed = failed ? 1u : 0u;
    entry.second = EMBED_CALL(cli_debug_pane_internal.text_put, CliDebugPaneCtx, .store = args->store,
                              .text = failed ? why : value, .length = failed ? refused : value_length);
    entry.second_length = failed ? refused : value_length;
    entry.third = EMBED_CALL(cli_debug_pane_internal.text_put, CliDebugPaneCtx, .store = args->store,
                             .text = (type != NULL) ? type : "", .length = type_length);
    entry.third_length = type_length;
    (void)g_platform_guard->movable_buf_write(&(CarcerMovableCfg){.cell = args->store->entry,
                                                                  .offset = CLI_DEBUG_PANE_ENTRY_AT(place),
                                                                  .src = &entry,
                                                                  .bytes = sizeof(CliDebugPaneEntry)});
    g_platform_guard->persistent_buf_release(json.node, g_cli_debug_pane_owner);
    g_platform_guard->persistent_buf_release(scratch, g_cli_debug_pane_owner);
}

// the chosen frame's scopes put into the store, each open one's variables under it
EMBED_INLINE void rows_scopes(const DebugPaneRowsCtx *args)
{
    char *const scratch = g_platform_guard->temporary_buf_alloc(ROWS_ANSWER, g_cli_debug_pane_owner);
    if (scratch == NULL)
    {
        return;
    }
    VerbaLinea out = {scratch, ROWS_ANSWER, 0ULL};
    char why[CLI_ERR_MSG_MAX_LEN];
    VerbaLinea err_msg = {why, sizeof(why), 0ULL};
    const int answered = g_cli_debug_pane.requests->scopes(&(CliDebugOutErrMsgCfg){
        .out = &out, .err_msg = &err_msg, .id = g_cli_debug_pane.session, .frame = args->reference, .has_frame = 1});
    CliJson json = {0};
    const unsigned int root =
        (answered && mmgr_line_ok(&out))
            ? EMBED_CALL(rows_answer_read, DebugPaneRowsCtx, .tree = &json, .text = scratch, .length = out.at)
            : CLI_JSON_NONE;
    g_platform_guard->persistent_buf_release(scratch, g_cli_debug_pane_owner);
    for (unsigned int at = 0u; root != CLI_JSON_NONE; at += 1u)
    {
        const unsigned int one = EMBED_CALL(cli_json_tree_array_index.json_item, CliJsonTreeArrayIndexCfg,
                                            .json_read = &json, .array = root, .index = at);
        if (one == CLI_JSON_NONE)
        {
            break;
        }
        unsigned long long name_length = 0ULL;
        long long reference = 0LL;
        const char *const name = EMBED_CALL(rows_member, DebugPaneRowsCtx, .json = &json, .node = one, .name = "name",
                                            .length_out = &name_length);
        (void)EMBED_CALL(rows_number, DebugPaneRowsCtx, .json = &json, .node = one, .name = "reference",
                         .value = &reference);
        const int expensive = EMBED_CALL(cli_debug_json_node_internal.debug_true, CliDebugJsonNodeCtx, .json = &json,
                                         .node = EMBED_CALL(cli_json_tree_object.json_member, CliJsonTreeObjectCfg,
                                                            .json_read = &json, .object = one, .name = "expensive"));
        char key[ROWS_KEY];
        VerbaLinea key_line = {key, sizeof(key), 0ULL};
        mmgr_line_put(&key_line, "scope:");
        mmgr_line_put_n(&key_line, (name != NULL) ? name : "", name_length);
        const int keyed = mmgr_line_ok(&key_line);
        // the first scope, a frame's own variables, is open until a close. The rest, and one that the adapter reports
        // as slow to read, stay shut until an open
        const int first = (at == 0u) && !expensive;
        const int flipped = keyed && EMBED_CALL(rows_flipped, DebugPaneRowsCtx, .text = key, .length = key_line.at);
        const int opens = reference != 0LL;
        const int open = opens && (first != flipped);
        CliDebugPaneEntry entry;
        const unsigned int place =
            EMBED_CALL(rows_entry, DebugPaneRowsCtx, .store = args->store, .text = (name != NULL) ? name : "",
                       .length = name_length, .entry_out = &entry);
        if (place == CLI_DEBUG_PANE_NO_ENTRY)
        {
            break;
        }
        entry.type = CLI_DEBUG_ROW_SCOPE;
        entry.opens = opens ? 1u : 0u;
        entry.open = open ? 1u : 0u;
        entry.reference = reference;
        entry.key = EMBED_CALL(cli_debug_pane_internal.text_put, CliDebugPaneCtx, .store = args->store, .text = key,
                               .length = keyed ? key_line.at : 0ULL);
        entry.key_length = keyed ? key_line.at : 0ULL;
        (void)g_platform_guard->movable_buf_write(&(CarcerMovableCfg){.cell = args->store->entry,
                                                                      .offset = CLI_DEBUG_PANE_ENTRY_AT(place),
                                                                      .src = &entry,
                                                                      .bytes = sizeof(CliDebugPaneEntry)});
        if (open)
        {
            EMBED_CALL(rows_variables_under, DebugPaneRowsCtx, .store = args->store, .reference = reference,
                       .depth = 1u, .text = key, .length = key_line.at);
        }
    }
    g_platform_guard->persistent_buf_release(json.node, g_cli_debug_pane_owner);
}

void cli_debug_pane_variables_read(const CliDebugPaneCtx *args)
{
    (void)args;
    CliDebugPaneStore built = {0};
    const CliDebugPaneStore *const frames = &g_cli_debug_pane.frames;
    const int framed =
        g_cli_debug_pane.has_session && g_cli_debug_pane.paused && (g_cli_debug_pane.frame_at < frames->count);
    CliDebugPaneEntry chosen = {0};
    if (framed)
    {
        (void)g_platform_guard->movable_buf_read(
            &(CarcerMovableCfg){.cell = frames->entry,
                                .offset = CLI_DEBUG_PANE_ENTRY_AT(g_cli_debug_pane.frame_at),
                                .dst = &chosen,
                                .bytes = sizeof(CliDebugPaneEntry)});
    }
    const long long frame = framed ? chosen.reference : 0LL;
    CliDebugPaneStore *const watches = &g_cli_debug_pane.watches;
    for (unsigned int at = 0u; at < watches->count; at += 1u)
    {
        CliDebugPaneEntry watch;
        (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){.cell = watches->entry,
                                                                     .offset = CLI_DEBUG_PANE_ENTRY_AT(at),
                                                                     .dst = &watch,
                                                                     .bytes = sizeof(CliDebugPaneEntry)});
        char expression[CLI_DEBUG_FIELD_MAX];
        EMBED_CALL(cli_debug_pane_internal.text_read, CliDebugPaneCtx, .store = watches, .offset = watch.text,
                   .length = watch.text_length, .text_out = expression, .capacity = sizeof(expression));
        EMBED_CALL(rows_watch, DebugPaneRowsCtx, .store = &built, .text = expression,
                   .length = cellul.len(&(CatenaFinitaCfg){.src = expression, .cap = sizeof(expression)}),
                   .reference = frame, .framed = framed);
    }
    if (framed)
    {
        EMBED_CALL(rows_scopes, DebugPaneRowsCtx, .store = &built, .reference = frame);
    }
    EMBED_CALL(cli_debug_pane_internal.store_empty, CliDebugPaneCtx, .store = &g_cli_debug_pane.variables);
    g_cli_debug_pane.variables = built;
}

void cli_debug_pane_frames_read(const CliDebugPaneCtx *args)
{
    EMBED_CALL(cli_debug_pane_internal.store_empty, CliDebugPaneCtx, .store = &g_cli_debug_pane.frames);
    char *const scratch = g_platform_guard->temporary_buf_alloc(ROWS_ANSWER, g_cli_debug_pane_owner);
    if (scratch == NULL)
    {
        return;
    }
    VerbaLinea out = {scratch, ROWS_ANSWER, 0ULL};
    char why[CLI_ERR_MSG_MAX_LEN];
    VerbaLinea err_msg = {why, sizeof(why), 0ULL};
    CliJson json = {0};
    // a stop that carries no thread stops the first the adapter lists
    if (!g_cli_debug_pane.has_thread &&
        g_cli_debug_pane.requests->threads(
            &(CliDebugOutErrMsgIdStepCfg){.out = &out, .err_msg = &err_msg, .id = g_cli_debug_pane.session}) &&
        mmgr_line_ok(&out))
    {
        const unsigned int threads =
            EMBED_CALL(rows_answer_read, DebugPaneRowsCtx, .tree = &json, .text = scratch, .length = out.at);
        long long thread = 0LL;
        g_cli_debug_pane.has_thread =
            (threads != CLI_JSON_NONE) &&
            EMBED_CALL(rows_number, DebugPaneRowsCtx, .json = &json,
                       .node = EMBED_CALL(cli_json_tree_array_index.json_item, CliJsonTreeArrayIndexCfg,
                                          .json_read = &json, .array = threads, .index = 0u),
                       .name = "id", .value = &thread);
        g_cli_debug_pane.thread = thread;
        g_platform_guard->persistent_buf_release(json.node, g_cli_debug_pane_owner);
        json = (CliJson){0};
        out.at = 0ULL;
    }
    // the tree's root rides the request's context, which the path writer reads and never writes
    const int answered =
        g_cli_debug_pane.has_thread &&
        g_cli_debug_pane.requests->stack(&(CliDebugOutErrMsgIdThreadCfg){.out = &out,
                                                                         .err_msg = &err_msg,
                                                                         .id = g_cli_debug_pane.session,
                                                                         .thread = g_cli_debug_pane.thread,
                                                                         .named = rows_path_written,
                                                                         .context = (void *)args->root});
    const unsigned int root =
        (answered && mmgr_line_ok(&out))
            ? EMBED_CALL(rows_answer_read, DebugPaneRowsCtx, .tree = &json, .text = scratch, .length = out.at)
            : CLI_JSON_NONE;
    g_platform_guard->persistent_buf_release(scratch, g_cli_debug_pane_owner);
    CliDebugPaneStore *const frames = &g_cli_debug_pane.frames;
    for (unsigned int at = 0u; root != CLI_JSON_NONE; at += 1u)
    {
        const unsigned int one = EMBED_CALL(cli_json_tree_array_index.json_item, CliJsonTreeArrayIndexCfg,
                                            .json_read = &json, .array = root, .index = at);
        if (one == CLI_JSON_NONE)
        {
            break;
        }
        unsigned long long name_length = 0ULL;
        unsigned long long path_length = 0ULL;
        long long id = 0LL;
        long long line = 0LL;
        const char *const name = EMBED_CALL(rows_member, DebugPaneRowsCtx, .json = &json, .node = one, .name = "name",
                                            .length_out = &name_length);
        const char *const path = EMBED_CALL(rows_member, DebugPaneRowsCtx, .json = &json, .node = one, .name = "path",
                                            .length_out = &path_length);
        (void)EMBED_CALL(rows_number, DebugPaneRowsCtx, .json = &json, .node = one, .name = "id", .value = &id);
        (void)EMBED_CALL(rows_number, DebugPaneRowsCtx, .json = &json, .node = one, .name = "line", .value = &line);
        CliDebugPaneEntry entry;
        const unsigned int place =
            EMBED_CALL(rows_entry, DebugPaneRowsCtx, .store = frames, .text = (name != NULL) ? name : "",
                       .length = name_length, .entry_out = &entry);
        if (place == CLI_DEBUG_PANE_NO_ENTRY)
        {
            break;
        }
        entry.type = CLI_DEBUG_ROW_FRAME;
        entry.reference = id;
        // the request writes a line counted from 0 in its low 32 bits
        entry.line = (unsigned int)(line & 0xffffffffLL);
        if (path != NULL)
        {
            // the file's name, the last part of its path, and its line counted from 1
            unsigned long long base = 0ULL;
            for (unsigned long long each = 0ULL; each < path_length; each += 1ULL)
            {
                base = ((path[each] == '/') || (path[each] == '\\')) ? each + 1ULL : base;
            }
            char where[CLI_PATH_MAX_LEN + 16u];
            VerbaLinea where_line = {where, sizeof(where), 0ULL};
            mmgr_line_put_n(&where_line, path + base, path_length - base);
            mmgr_line_ch(&where_line, ':');
            mmgr_line_decimal(&where_line, (unsigned long long)entry.line + 1ULL, 1u);
            const unsigned long long where_length = mmgr_line_ok(&where_line) ? where_line.at : 0ULL;
            entry.second = EMBED_CALL(cli_debug_pane_internal.text_put, CliDebugPaneCtx, .store = frames, .text = where,
                                      .length = where_length);
            entry.second_length = where_length;
            entry.third = EMBED_CALL(cli_debug_pane_internal.text_put, CliDebugPaneCtx, .store = frames, .text = path,
                                     .length = path_length);
            entry.third_length = path_length;
        }
        (void)g_platform_guard->movable_buf_write(&(CarcerMovableCfg){.cell = frames->entry,
                                                                      .offset = CLI_DEBUG_PANE_ENTRY_AT(place),
                                                                      .src = &entry,
                                                                      .bytes = sizeof(CliDebugPaneEntry)});
    }
    g_platform_guard->persistent_buf_release(json.node, g_cli_debug_pane_owner);
}

void cli_debug_pane_ended(const CliDebugPaneCtx *args)
{
    EMBED_CALL(cli_debug_pane_internal.store_empty, CliDebugPaneCtx, .store = &g_cli_debug_pane.frames);
    if (g_cli_debug_pane.session_texts != NULL)
    {
        (void)g_platform_guard->movable_buf_release(g_cli_debug_pane.session_texts, g_cli_debug_pane_owner);
    }
    g_cli_debug_pane.session_texts = NULL;
    g_cli_debug_pane.has_session = 0;
    g_cli_debug_pane.paused = 0;
    g_cli_debug_pane.has_thread = 0;
    g_cli_debug_pane.step_back = 0;
    g_cli_debug_pane.frame_at = 0u;
    EMBED_CALL(cli_debug_pane_internal.status_set, CliDebugPaneCtx, .text = args->text, .length = args->length);
    EMBED_CALL(cli_debug_pane_internal.variables_read, CliDebugPaneCtx, .root = args->root);
}

// the console's line `at` past its oldest, the segment that far past the ring's front
EMBED_INLINE CliDebugPaneEntry *rows_console_at(const DebugPaneRowsCtx *args)
{
    CliDebugPaneStore *const console = &g_cli_debug_pane.console;
    size_t front = 0u;
    (void)anularis.seg_front(&(AnularisCfg){.ring = &console->ring, .out_index = &front});
    return &console->ring_entry[MMGR_RING_WRAP(front + args->at, CLI_DEBUG_CONSOLE_RING)];
}

// the console's text cell fit to carry `extra` bytes more. Where the lines outgrow the cell, the call copies the live
// lines' texts, in their order, into a new movable cell. The new cell is twice the bytes that they and the extra take.
// The copy goes through a cell of this call, and the call releases the old cell. 1, or 0 where the cells cannot meet it
EMBED_INLINE int rows_console_fit(const DebugPaneRowsCtx *args)
{
    CliDebugPaneStore *const console = &g_cli_debug_pane.console;
    if (console->used + args->extra <= console->size)
    {
        return 1;
    }
    unsigned long long live = 0ULL;
    for (unsigned int at = 0u; at < console->count; at += 1u)
    {
        live += EMBED_CALL(rows_console_at, DebugPaneRowsCtx, .at = at)->text_length + 1ULL;
    }
    const unsigned long long wanted = (live + args->extra) * 2ULL;
    const unsigned long long size = (wanted > ROWS_CONSOLE_TEXT) ? wanted : ROWS_CONSOLE_TEXT;
    const CarcerMovableEntry *const grown = g_platform_guard->movable_buf_alloc(size, g_cli_debug_pane_owner);
    char *const copied =
        (grown != NULL) ? g_platform_guard->temporary_buf_alloc(live + 1ULL, g_cli_debug_pane_owner) : NULL;
    if (copied == NULL)
    {
        if (grown != NULL)
        {
            (void)g_platform_guard->movable_buf_release(grown, g_cli_debug_pane_owner);
        }
        return 0;
    }
    unsigned long long used = 0ULL;
    for (unsigned int at = 0u; at < console->count; at += 1u)
    {
        CliDebugPaneEntry *const line = EMBED_CALL(rows_console_at, DebugPaneRowsCtx, .at = at);
        (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){
            .cell = console->text, .offset = line->text, .dst = copied + used, .bytes = line->text_length + 1ULL});
        line->text = used;
        used += line->text_length + 1ULL;
    }
    if (used != 0ULL)
    {
        (void)g_platform_guard->movable_buf_write(
            &(CarcerMovableCfg){.cell = grown, .offset = 0ULL, .src = copied, .bytes = used});
    }
    g_platform_guard->persistent_buf_release(copied, g_cli_debug_pane_owner);
    if (console->text != NULL)
    {
        (void)g_platform_guard->movable_buf_release(console->text, g_cli_debug_pane_owner);
    }
    console->text = grown;
    console->size = size;
    console->used = used;
    return 1;
}

// a line put after the console's last. The ring sits over its segments at the first line. Past CLI_DEBUG_CONSOLE_LINES,
// the call releases the oldest line. The line, NULL where the cells cannot meet it
EMBED_INLINE CliDebugPaneEntry *rows_console_line(const DebugPaneRowsCtx *args)
{
    (void)args;
    CliDebugPaneStore *const console = &g_cli_debug_pane.console;
    if (console->ring_entry == NULL)
    {
        // the ring borrows its bytes from the console's part of the rings block. Thus they stay fixed, outside the
        // pool, where they punch no hole in the persistent tier
        console->ring_entry =
            (CliDebugPaneEntry *)(void *)EMBED_CALL(cli_rings.part, CliRingsPartCfg, .part = CLI_RINGS_DEBUG_CONSOLE);
        console->capacity = CLI_DEBUG_CONSOLE_RING;
        (void)anularis.init(&(AnularisCfg){.ring = &console->ring,
                                           .buf = (embed_u8 *)(void *)console->ring_entry,
                                           .capacity = CLI_DEBUG_CONSOLE_RING_BYTES,
                                           .segment_count = CLI_DEBUG_CONSOLE_RING,
                                           .segment_bytes = sizeof(CliDebugPaneEntry)});
    }
    if (anularis.seg_inflight(&(AnularisCfg){.ring = &console->ring}) == CLI_DEBUG_CONSOLE_LINES)
    {
        anularis.seg_release(&(AnularisCfg){.ring = &console->ring});
    }
    size_t segment = 0u;
    (void)anularis.seg_next(&(AnularisCfg){.ring = &console->ring, .out_index = &segment});
    CliDebugPaneEntry *const line = &console->ring_entry[segment];
    *line = (CliDebugPaneEntry){0};
    anularis.seg_publish(&(AnularisCfg){.ring = &console->ring});
    // the lines in flight are at max CLI_DEBUG_CONSOLE_LINES, inside an unsigned int
    console->count = (unsigned int)anularis.seg_inflight(&(AnularisCfg){.ring = &console->ring});
    return line;
}

void cli_debug_pane_line_write(const CliDebugPaneCtx *args)
{
    CliDebugPaneStore *const console = &g_cli_debug_pane.console;
    const char end = '\0';
    unsigned long long from = 0ULL;
    while (from < args->length)
    {
        // the line's newline found a word at a time
        const unsigned long long stop = EMBED_CALL(cli_text_at_size_classes.to_any, CliTextAtSizeClassesCfg,
                                                   .text = args->text, .at = from, .size = args->length, .set = "\n");
        const int ended = stop < args->length;
        const unsigned long long piece = stop - from;
        const CliDebugPaneEntry *const last =
            (console->count != 0u) ? EMBED_CALL(rows_console_at, DebugPaneRowsCtx, .at = console->count - 1u) : NULL;
        const int runs_on = (last != NULL) && (last->line_type == args->type) && !last->ended;
        if (runs_on)
        {
            // the last line's text is at the end of the cell, its end the cell's last byte used
            if (!EMBED_CALL(rows_console_fit, DebugPaneRowsCtx, .extra = piece))
            {
                return;
            }
            CliDebugPaneEntry *const line = EMBED_CALL(rows_console_at, DebugPaneRowsCtx, .at = console->count - 1u);
            if (piece != 0ULL)
            {
                (void)g_platform_guard->movable_buf_write(&(CarcerMovableCfg){
                    .cell = console->text, .offset = console->used - 1ULL, .src = args->text + from, .bytes = piece});
            }
            console->used += piece;
            (void)g_platform_guard->movable_buf_write(
                &(CarcerMovableCfg){.cell = console->text, .offset = console->used - 1ULL, .src = &end, .bytes = 1ULL});
            line->text_length += piece;
            line->ended = ended ? 1u : 0u;
        }
        else
        {
            if (!EMBED_CALL(rows_console_fit, DebugPaneRowsCtx, .extra = piece + 1ULL))
            {
                return;
            }
            CliDebugPaneEntry *const line = EMBED_CALL(rows_console_line, DebugPaneRowsCtx, .extra = 0ULL);
            if (line == NULL)
            {
                return;
            }
            line->type = CLI_DEBUG_ROW_LINE;
            line->line_type = args->type;
            line->failed = (args->type == CLI_DEBUG_LINE_STDERR) ? 1u : 0u;
            line->text = console->used;
            line->text_length = piece;
            line->ended = ended ? 1u : 0u;
            if (piece != 0ULL)
            {
                (void)g_platform_guard->movable_buf_write(&(CarcerMovableCfg){
                    .cell = console->text, .offset = console->used, .src = args->text + from, .bytes = piece});
            }
            (void)g_platform_guard->movable_buf_write(&(CarcerMovableCfg){
                .cell = console->text, .offset = console->used + piece, .src = &end, .bytes = 1ULL});
            console->used += piece + 1ULL;
        }
        from = stop + (ended ? 1ULL : 0ULL);
    }
}

// the store a view's rows are in
EMBED_INLINE CliDebugPaneStore *rows_store(const DebugPaneRowsCtx *args)
{
    switch (args->at)
    {
    case CLI_DEBUG_VIEW_FRAMES:
        return &g_cli_debug_pane.frames;
    case CLI_DEBUG_VIEW_VARIABLES:
        return &g_cli_debug_pane.variables;
    default:
        return &g_cli_debug_pane.console;
    }
}

unsigned int cli_debug_pane_rows(const CliDebugPaneViewCfg *args)
{
    const CliDebugPaneStore *const store = EMBED_CALL(rows_store, DebugPaneRowsCtx, .at = args->view);
    return ((store->count == 0u) && (args->view != CLI_DEBUG_VIEW_CONSOLE)) ? 1u : store->count;
}

// the entry of a store positioned into the row: its texts copied out of the store's text cell into the row's own bytes
EMBED_INLINE void rows_positioned(const DebugPaneRowsCtx *args)
{
    const CliDebugPaneEntry *const entry = args->entry_out;
    CliDebugPaneRow *const row = args->row;
    row->type = entry->type;
    row->depth = entry->depth;
    row->opens = entry->opens;
    row->open = entry->open;
    row->failed = entry->failed;
    row->line_type = entry->line_type;
    row->line = entry->line;
    EMBED_CALL(cli_debug_pane_internal.text_read, CliDebugPaneCtx, .store = args->store, .offset = entry->text,
               .length = entry->text_length, .text_out = row->text_copied, .capacity = sizeof(row->text_copied));
    EMBED_CALL(cli_debug_pane_internal.text_read, CliDebugPaneCtx, .store = args->store, .offset = entry->second,
               .length = entry->second_length, .text_out = row->second_copied, .capacity = sizeof(row->second_copied));
    EMBED_CALL(cli_debug_pane_internal.text_read, CliDebugPaneCtx, .store = args->store, .offset = entry->third,
               .length = entry->third_length, .text_out = row->third_copied, .capacity = sizeof(row->third_copied));
    row->text = row->text_copied;
    row->text_length = cellul.len(&(CatenaFinitaCfg){.src = row->text_copied, .cap = sizeof(row->text_copied)});
    row->second = row->second_copied;
    row->second_length = cellul.len(&(CatenaFinitaCfg){.src = row->second_copied, .cap = sizeof(row->second_copied)});
    row->third = row->third_copied;
    row->third_length = cellul.len(&(CatenaFinitaCfg){.src = row->third_copied, .cap = sizeof(row->third_copied)});
}

int cli_debug_pane_row(const CliDebugPaneViewCfg *args)
{
    CliDebugPaneStore *const store = EMBED_CALL(rows_store, DebugPaneRowsCtx, .at = args->view);
    CliDebugPaneRow *const row = args->row;
    *row = (CliDebugPaneRow){0};
    row->text = "";
    row->second = "";
    row->third = "";
    if ((store->count == 0u) && (args->view != CLI_DEBUG_VIEW_CONSOLE) && (args->at == 0u))
    {
        const char *const notice = (args->view == CLI_DEBUG_VIEW_VARIABLES) ? ROWS_VARIABLES_NONE
                                   : g_cli_debug_pane.has_session           ? ROWS_FRAMES_RUNNING
                                                                            : ROWS_FRAMES_NONE;
        row->type = CLI_DEBUG_ROW_NOTICE;
        row->text = notice;
        row->text_length = cellul.len(&(CatenaFinitaCfg){.src = notice, .cap = 64ULL});
        return 1;
    }
    if (args->at >= store->count)
    {
        return 0;
    }
    CliDebugPaneEntry entry;
    if (args->view == CLI_DEBUG_VIEW_CONSOLE)
    {
        entry = *EMBED_CALL(rows_console_at, DebugPaneRowsCtx, .at = args->at);
    }
    else
    {
        (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){.cell = store->entry,
                                                                     .offset = CLI_DEBUG_PANE_ENTRY_AT(args->at),
                                                                     .dst = &entry,
                                                                     .bytes = sizeof(CliDebugPaneEntry)});
    }
    EMBED_CALL(rows_positioned, DebugPaneRowsCtx, .store = store, .entry_out = &entry, .row = row);
    row->current = (args->view == CLI_DEBUG_VIEW_FRAMES) && (args->at == g_cli_debug_pane.frame_at);
    return 1;
}

int cli_debug_pane_toggle(const CliDebugPaneViewCfg *args)
{
    CliDebugPaneStore *const variables = &g_cli_debug_pane.variables;
    if ((args->view != CLI_DEBUG_VIEW_VARIABLES) || (args->at >= variables->count))
    {
        return 0;
    }
    CliDebugPaneEntry entry;
    (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){.cell = variables->entry,
                                                                 .offset = CLI_DEBUG_PANE_ENTRY_AT(args->at),
                                                                 .dst = &entry,
                                                                 .bytes = sizeof(CliDebugPaneEntry)});
    if (entry.type == CLI_DEBUG_ROW_WATCH)
    {
        // the watches are first, the row's place the watch's
        CliDebugPaneStore *const watches = &g_cli_debug_pane.watches;
        CliDebugPaneStore left = {0};
        for (unsigned int at = 0u; at < watches->count; at += 1u)
        {
            if (at == args->at)
            {
                continue;
            }
            CliDebugPaneEntry watch;
            (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){.cell = watches->entry,
                                                                         .offset = CLI_DEBUG_PANE_ENTRY_AT(at),
                                                                         .dst = &watch,
                                                                         .bytes = sizeof(CliDebugPaneEntry)});
            char expression[CLI_DEBUG_FIELD_MAX];
            EMBED_CALL(cli_debug_pane_internal.text_read, CliDebugPaneCtx, .store = watches, .offset = watch.text,
                       .length = watch.text_length, .text_out = expression, .capacity = sizeof(expression));
            CliDebugPaneEntry retained;
            (void)EMBED_CALL(rows_entry, DebugPaneRowsCtx, .store = &left, .text = expression,
                             .length = cellul.len(&(CatenaFinitaCfg){.src = expression, .cap = sizeof(expression)}),
                             .entry_out = &retained);
        }
        EMBED_CALL(cli_debug_pane_internal.store_empty, CliDebugPaneCtx, .store = watches);
        *watches = left;
    }
    else if (entry.opens && (entry.key_length != 0ULL))
    {
        char key[ROWS_KEY];
        EMBED_CALL(cli_debug_pane_internal.text_read, CliDebugPaneCtx, .store = variables, .offset = entry.key,
                   .length = entry.key_length, .text_out = key, .capacity = sizeof(key));
        EMBED_CALL(rows_flip, DebugPaneRowsCtx, .text = key,
                   .length = cellul.len(&(CatenaFinitaCfg){.src = key, .cap = sizeof(key)}));
    }
    else
    {
        return 0;
    }
    EMBED_CALL(cli_debug_pane_internal.variables_read, CliDebugPaneCtx, .root = args->root);
    return 1;
}

int cli_debug_pane_press(const CliDebugPaneViewCfg *args)
{
    CliDebugPaneStore *const frames = &g_cli_debug_pane.frames;
    if ((args->view != CLI_DEBUG_VIEW_FRAMES) || (args->at >= frames->count))
    {
        return 0;
    }
    g_cli_debug_pane.frame_at = args->at;
    EMBED_CALL(cli_debug_pane_internal.variables_read, CliDebugPaneCtx, .root = args->root);
    CliDebugPaneEntry entry;
    (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){.cell = frames->entry,
                                                                 .offset = CLI_DEBUG_PANE_ENTRY_AT(args->at),
                                                                 .dst = &entry,
                                                                 .bytes = sizeof(CliDebugPaneEntry)});
    // the path outlives the call, read into the pane's own bytes
    static char s_pressed_path[CLI_PATH_MAX_LEN];
    EMBED_CALL(cli_debug_pane_internal.text_read, CliDebugPaneCtx, .store = frames, .offset = entry.third,
               .length = entry.third_length, .text_out = s_pressed_path, .capacity = sizeof(s_pressed_path));
    if ((entry.third_length == 0ULL) ||
        EMBED_CALL(rows_absolute, DebugPaneRowsCtx, .text = s_pressed_path, .length = entry.third_length))
    {
        return 0;
    }
    *args->open_out = (CliDebugPaneOpen){s_pressed_path, entry.line, 1};
    return 1;
}
