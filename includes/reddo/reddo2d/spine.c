// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// spine.c: the import of a skeleton of Spine. The import parses the JSON once into a cell of the temporary tier, as
// the read of a map does (map.c). It counts the bones, the `slot` records and the constraints, and takes one cell for
// their tables. It sorts each table once by name, and gives each bone and `slot` its chain. The keys of an animation
// take one more cell, at the most keys of one animation. The import writes the text, and gives each cell back before
// it returns.
//
// The import keeps no data that only the editor of Spine reads. That data is the edges of a mesh, the hash, and the
// turn and the size of the icon of a bone
#include "cellularum_laboro/cellularum_laboro.h"
#include "json_minimal.h"
#include "memoria_operor/memoria_operor.h"
#include "spine_binary_internal.h"

// the bound of the records of each table, in the order of the tables
static const unsigned int s_table_bounds[SPINE_TABLES] = {REDDO2D_BONES, REDDO2D_SLOTS, REDDO2D_CONSTRAINTS};

// The cells of an import: the parse of the JSON, the ruleset, the tables of the records, and the keys of an animation
typedef struct
{
    void *tokens;
    void *rules;
    void *tables;
    void *keys;
} SpineCells;

// the bytes of a table of `count` records of `size` bytes, aligned to 8
static unsigned long long spine_table_bytes(unsigned long long count, unsigned long long size)
{
    return ((count * size) + 7ULL) & ~7ULL;
}

// the order of two records by their names in Spine, and of two constraints of one name by their kinds
static int spine_record_order(const void *left, const void *right)
{
    const SpineRecord *const left_record = (const SpineRecord *)left;
    const SpineRecord *const right_record = (const SpineRecord *)right;
    const embed_iword order = EMBED_CALL(memor.cmp, MemoriaCfg, .src = left_record->name, .other = right_record->name,
                                         .bytes = REDDO2D_CHAIN_BYTES);
    if (order != 0)
    {
        return (order < 0) ? -1 : 1;
    }
    return (left_record->kind < right_record->kind) ? -1 : ((left_record->kind > right_record->kind) ? 1 : 0);
}

// The version of the import from the member `spine` of the head `skeleton`, as SPINE_VERSION gives it. A version after
// the last one takes the shape of the last one with a note. The same holds for a version that is not there, and for one
// whose form does not read. The version picks the ruleset. Thus its member and its head are the same in each version,
// and their names stand here. The answer is REDDO2D_READ, or REDDO2D_UNKNOWN for a version before the first
static unsigned int spine_version_read(SpineImport *import, unsigned int root)
{
    char text[REDDO2D_CHAIN_BYTES];
    const unsigned int head = spine_member(import, root, "skeleton");
    const unsigned int spine = (head == 0u) ? 0u : spine_member(import, head, "spine");
    // a member that is no text leaves the text empty, and the digits of the text alone decide
    text[0] = '\0';
    if (spine != 0u)
    {
        (void)spine_text(import, spine, EMBED_NULL, SPINE_NAME, text, REDDO2D_CHAIN_BYTES);
    }
    const char *end = EMBED_NULL;
    const embed_word major = EMBED_CALL(cellul.to_ulong, TransfiguroCfg, .src = text, .end = &end);
    const embed_bool dotted = (end != text) && (end[0] == '.');
    const char *const second = dotted ? (end + 1) : end;
    const embed_word minor = dotted ? EMBED_CALL(cellul.to_ulong, TransfiguroCfg, .src = second, .end = &end) : 0u;
    const embed_bool whole = dotted && (end != second) && (major < 100u) && (minor < 100u);
    // a version of two numbers below 100 is far inside an unsigned int
    import->given = whole ? SPINE_VERSION((unsigned int)major, (unsigned int)minor) : (SPINE_VERSION_LAST + 1u);
    import->version = (import->given > SPINE_VERSION_LAST) ? SPINE_VERSION_LAST : import->given;
    if (import->given > SPINE_VERSION_LAST)
    {
        spine_note_put(import, (spine != 0u) ? spine : head,
                       "the version is not one that the import knows, and it reads as 4.3", spine);
    }
    import->node = (spine != 0u) ? spine : import->node;
    return (import->given < SPINE_VERSION_FIRST) ? REDDO2D_UNKNOWN : REDDO2D_READ;
}

// Whether one list holds the constraints of each kind. The ruleset then gives the record of each a type
static embed_bool spine_constraints_listed(const SpineImport *import)
{
    const unsigned int record = spine_ruled(import, spine_kind_words[0], EMBED_NULL);
    return (record != REDDO2D_NONE) && (import->rules->records[record].type[0] != '\0');
}

// The kind of the constraint `node` of a list of each kind into `kind`. The answer is REDDO2D_READ, or REDDO2D_UNKNOWN
// for a kind that the format does not hold
static unsigned int spine_kind_read(SpineImport *import, unsigned int node, unsigned int *kind)
{
    char type[REDDO2D_CHAIN_BYTES];
    const SpineRules rules = spine_record_rules(import, spine_ruled(import, spine_kind_words[0], EMBED_NULL));
    const unsigned int answer = spine_text(import, spine_key_member(import, node, rules, "type"), EMBED_NULL,
                                           SPINE_NAME, type, REDDO2D_CHAIN_BYTES);
    *kind = REDDO2D_NONE;
    for (unsigned int at = 0u; at < SPINE_ROWS(spine_kind_words); at += 1u)
    {
        *kind = (spine_ruled(import, spine_kind_words[at], type) != REDDO2D_NONE) ? at : *kind;
    }
    return ((answer == REDDO2D_READ) && (*kind == REDDO2D_NONE)) ? REDDO2D_UNKNOWN : answer;
}

// The count of the records of each table into `counts`. The answer is REDDO2D_READ, or REDDO2D_TOO_LARGE for a table
// past its bound
static unsigned int spine_counted(SpineImport *import, unsigned int root, unsigned int *counts)
{
    counts[SPINE_BONES] =
        spine_count(import, spine_record_member(import, root, spine_ruled(import, "bone", EMBED_NULL)));
    counts[SPINE_SLOTS] =
        spine_count(import, spine_record_member(import, root, spine_ruled(import, "slot", EMBED_NULL)));
    counts[SPINE_CONSTRAINTS] = 0u;
    // one list of each kind counts once, by the record of the first kind
    const unsigned int kinds = spine_constraints_listed(import) ? 1u : SPINE_ROWS(spine_kind_words);
    for (unsigned int kind = 0u; kind < kinds; kind += 1u)
    {
        const unsigned int record = spine_ruled(import, spine_kind_words[kind], EMBED_NULL);
        counts[SPINE_CONSTRAINTS] += spine_count(import, spine_record_member(import, root, record));
    }
    for (unsigned int table = 0u; table < SPINE_TABLES; table += 1u)
    {
        if (counts[table] > s_table_bounds[table])
        {
            return REDDO2D_TOO_LARGE;
        }
    }
    return REDDO2D_READ;
}

// The record of the place `order` of the table `table` from the node `node` of the kind `kind`, with its name. The
// name of a bone or a `slot` is a link of a chain. The answer is REDDO2D_READ, or a refusal of spine_text
static unsigned int spine_record_filled(SpineImport *import, unsigned int table, unsigned int order, unsigned int node,
                                        unsigned int kind)
{
    SpineRecord *const record = &import->records[table][order];
    record->order = order;
    record->node = node;
    record->kind = kind;
    static const char *const s_words[SPINE_CONSTRAINTS] = {"bone", "slot"};
    const embed_bool constraint = table == SPINE_CONSTRAINTS;
    const SpineRules rules = spine_record_rules(
        import, spine_ruled(import, constraint ? spine_kind_words[kind] : s_words[table], EMBED_NULL));
    return spine_text(import, spine_key_member(import, node, rules, "chain"), EMBED_NULL,
                      constraint ? SPINE_NAME : SPINE_LINK, record->name, REDDO2D_CHAIN_BYTES);
}

// The records of the table `table` from the array `array`, from the place `first`, each of the kind `kind`. A kind of
// REDDO2D_NONE takes the kind of each from its `type`. The answer is REDDO2D_READ, or a refusal of a read
static unsigned int spine_records_filled(SpineImport *import, unsigned int table, unsigned int array,
                                         unsigned int first, unsigned int kind)
{
    unsigned int element = array + 1u;
    unsigned int answer = REDDO2D_READ;
    for (unsigned int at = 0u; (answer == REDDO2D_READ) && (at < spine_count(import, array)); at += 1u)
    {
        unsigned int element_kind = kind;
        answer = (kind == REDDO2D_NONE) ? spine_kind_read(import, element, &element_kind) : REDDO2D_READ;
        answer =
            (answer == REDDO2D_READ) ? spine_record_filled(import, table, first + at, element, element_kind) : answer;
        element = import->tokens[element].next;
    }
    return answer;
}

// The chain `front`, a dot and `name` put into `chain`, or `name` alone where `front` is empty. The answer is
// REDDO2D_READ, or REDDO2D_TEXT_LONG past REDDO2D_CHAIN_BYTES
static unsigned int spine_chain_joined(char *chain, const char *front, const char *name)
{
    // a chain and a name are below REDDO2D_CHAIN_BYTES bytes
    const unsigned int front_length =
        (unsigned int)EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = front, .cap = REDDO2D_CHAIN_BYTES);
    const unsigned int name_length =
        (unsigned int)EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = name, .cap = REDDO2D_CHAIN_BYTES);
    const unsigned int dot = (front_length == 0u) ? 0u : 1u;
    if ((front_length + dot + name_length) >= REDDO2D_CHAIN_BYTES)
    {
        return REDDO2D_TEXT_LONG;
    }
    EMBED_CALL(memor.set, MemoriaCfg, .dst = chain, .val = 0u, .bytes = REDDO2D_CHAIN_BYTES);
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = chain, .src = front, .bytes = front_length);
    chain[front_length] = (dot != 0u) ? '.' : '\0';
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = chain + front_length + dot, .src = name, .bytes = name_length);
    return REDDO2D_READ;
}

// The `slot` `slot` of the bone of the chain `front`, its link changed where a child bone of that bone has its name.
// Spine keeps the names of the bones apart from those of the `slot` records, and the chains of the format share one
// table. Thus the link of such a `slot` is its name and `-slot`. The answer is REDDO2D_READ, REDDO2D_TEXT_LONG, or
// REDDO2D_TWICE where a bone or a `slot` has the name of that link
static unsigned int spine_slot_apart(SpineImport *import, SpineRecord *slot, const char *front)
{
    static const char s_slot[] = "-slot";
    const SpineRecord *const bones = import->records[SPINE_BONES];
    const unsigned int bone = spine_found(bones, import->counts[SPINE_BONES], slot->name);
    if ((bone == REDDO2D_NONE) || !EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = bones[bone].chain,
                                              .other = slot->chain, .cap = REDDO2D_CHAIN_BYTES))
    {
        return REDDO2D_READ;
    }
    import->node = slot->node;
    // a name is below REDDO2D_CHAIN_BYTES bytes, and the link takes the suffix after it where both fit
    const embed_word length = EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = slot->name, .cap = REDDO2D_CHAIN_BYTES);
    if ((length + EMBED_SIZEOF(s_slot)) > REDDO2D_CHAIN_BYTES)
    {
        return REDDO2D_TEXT_LONG;
    }
    char link[REDDO2D_CHAIN_BYTES];
    EMBED_CALL(memor.set, MemoriaCfg, .dst = link, .val = 0u, .bytes = REDDO2D_CHAIN_BYTES);
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = link, .src = slot->name, .bytes = length);
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = link + length, .src = s_slot, .bytes = EMBED_SIZEOF(s_slot));
    const unsigned int answer = spine_chain_joined(slot->chain, front, link);
    const embed_bool taken =
        (spine_found(import->records[SPINE_SLOTS], import->counts[SPINE_SLOTS], link) != REDDO2D_NONE) ||
        (spine_found(bones, import->counts[SPINE_BONES], link) != REDDO2D_NONE);
    return ((answer == REDDO2D_READ) && taken) ? REDDO2D_TWICE : answer;
}

// The chain of each bone and each `slot`, in the order of the file. A bone takes the chain of its parent, which comes
// before it, and a `slot` the chain of its bone. The answer is REDDO2D_READ, REDDO2D_NAME_UNKNOWN for a parent that
// comes after its bone, or a refusal of a read
static unsigned int spine_chains_found(SpineImport *import)
{
    SpineRecord *const bones = import->records[SPINE_BONES];
    const SpineRules bone_rules = spine_record_rules(import, spine_ruled(import, "bone", EMBED_NULL));
    const SpineRules slot_rules = spine_record_rules(import, spine_ruled(import, "slot", EMBED_NULL));
    unsigned int answer = REDDO2D_READ;
    for (unsigned int order = 0u; (answer == REDDO2D_READ) && (order < import->counts[SPINE_BONES]); order += 1u)
    {
        SpineRecord *const bone = &bones[import->orders[SPINE_BONES][order]];
        unsigned int parent = REDDO2D_NONE;
        const unsigned int named = spine_key_member(import, bone->node, bone_rules, "parent");
        answer = (named == 0u) ? REDDO2D_READ : spine_record_named(import, named, EMBED_NULL, SPINE_BONES, &parent);
        if ((answer == REDDO2D_READ) && (parent != REDDO2D_NONE) && (bones[parent].order >= order))
        {
            answer = REDDO2D_NAME_UNKNOWN;
        }
        answer = (answer == REDDO2D_READ)
                     ? spine_chain_joined(bone->chain, (parent == REDDO2D_NONE) ? "" : bones[parent].chain, bone->name)
                     : answer;
    }
    SpineRecord *const slots = import->records[SPINE_SLOTS];
    for (unsigned int at = 0u; (answer == REDDO2D_READ) && (at < import->counts[SPINE_SLOTS]); at += 1u)
    {
        unsigned int bone = 0u;
        answer = spine_record_named(import, spine_key_member(import, slots[at].node, slot_rules, "bone"), EMBED_NULL,
                                    SPINE_BONES, &bone);
        answer =
            (answer == REDDO2D_READ) ? spine_chain_joined(slots[at].chain, bones[bone].chain, slots[at].name) : answer;
        answer = (answer == REDDO2D_READ) ? spine_slot_apart(import, &slots[at], bones[bone].chain) : answer;
    }
    return answer;
}

// The tables of the import laid in one cell at `counts`, filled, and sorted by name. The answer is REDDO2D_READ, a
// refusal of a read, REDDO2D_TWICE for two records of one name, or REDDO2D_NO_CELL
static unsigned int spine_tables_laid(SpineImport *import, unsigned int root, const unsigned int *counts,
                                      SpineCells *cells)
{
    unsigned long long total = 0ULL;
    for (unsigned int table = 0u; table < SPINE_TABLES; table += 1u)
    {
        total += spine_table_bytes(counts[table], EMBED_SIZEOF(SpineRecord)) +
                 spine_table_bytes(counts[table], EMBED_SIZEOF(unsigned int));
    }
    // the counts are inside their bounds, as spine_counted checks, and their bytes fit a size
    unsigned char *const cell = g_platform_guard->temporary_buf_alloc((embed_word)total + 8u, import->owner);
    cells->tables = cell;
    if (cell == EMBED_NULL)
    {
        return REDDO2D_NO_CELL;
    }
    // the bytes of the cell fit a size, as the take above holds
    EMBED_CALL(memor.set, MemoriaCfg, .dst = cell, .val = 0u, .bytes = (embed_word)total + 8u);
    unsigned long long at = 0ULL;
    for (unsigned int table = 0u; table < SPINE_TABLES; table += 1u)
    {
        import->records[table] = (SpineRecord *)(void *)(cell + at);
        at += spine_table_bytes(counts[table], EMBED_SIZEOF(SpineRecord));
        import->orders[table] = (unsigned int *)(void *)(cell + at);
        at += spine_table_bytes(counts[table], EMBED_SIZEOF(unsigned int));
        import->counts[table] = counts[table];
    }
    const unsigned int bones = spine_record_member(import, root, spine_ruled(import, "bone", EMBED_NULL));
    const unsigned int slots = spine_record_member(import, root, spine_ruled(import, "slot", EMBED_NULL));
    unsigned int answer = spine_records_filled(import, SPINE_BONES, bones, 0u, 0u);
    answer = (answer == REDDO2D_READ) ? spine_records_filled(import, SPINE_SLOTS, slots, 0u, 0u) : answer;
    // one list holds each kind, and each of its constraints gives its type
    const embed_bool listed = spine_constraints_listed(import);
    unsigned int first = 0u;
    for (unsigned int kind = 0u; kind < (listed ? 1u : SPINE_ROWS(spine_kind_words)); kind += 1u)
    {
        const unsigned int group =
            spine_record_member(import, root, spine_ruled(import, spine_kind_words[kind], EMBED_NULL));
        answer = (answer == REDDO2D_READ)
                     ? spine_records_filled(import, SPINE_CONSTRAINTS, group, first, listed ? REDDO2D_NONE : kind)
                     : answer;
        first += spine_count(import, group);
    }
    for (unsigned int table = 0u; (answer == REDDO2D_READ) && (table < SPINE_TABLES); table += 1u)
    {
        const unsigned int second_place = statement_sorted(
            import->records[table], counts[table], EMBED_SIZEOF(SpineRecord), spine_record_order, import->owner);
        answer =
            (second_place == REDDO2D_NONE) ? REDDO2D_NO_CELL : ((second_place != 0u) ? REDDO2D_TWICE : REDDO2D_READ);
        // the place after the first of two records of one name is its second record
        import->node = ((second_place != REDDO2D_NONE) && (second_place != 0u))
                           ? import->records[table][second_place].node
                           : import->node;
        for (unsigned int place = 0u; place < counts[table]; place += 1u)
        {
            import->orders[table][import->records[table][place].order] = place;
        }
    }
    return (answer == REDDO2D_READ) ? spine_chains_found(import) : answer;
}

// The cell of the keys of an animation, at the most keys of one animation. The answer is REDDO2D_READ, a refusal of
// the walk of the timelines, or REDDO2D_NO_CELL
static unsigned int spine_keys_laid(SpineImport *import, SpineCells *cells)
{
    unsigned int most_keys = 0u;
    const unsigned int answer = spine_keys_counted(import, &most_keys);
    if (answer != REDDO2D_READ)
    {
        return answer;
    }
    // each key comes from a node of the JSON, and thus the keys are fewer than the tokens, whose cell fits a size
    cells->keys = g_platform_guard->temporary_buf_alloc(
        (embed_word)spine_table_bytes(most_keys, EMBED_SIZEOF(SpineKey)) + 8u, import->owner);
    import->keys = (SpineKey *)cells->keys;
    return (cells->keys == EMBED_NULL) ? REDDO2D_NO_CELL : REDDO2D_READ;
}

// the cells of the import given back
static void spine_cells_ended(SpineCells *cells, const CellOwner *owner)
{
    void **const held_cells[] = {&cells->keys, &cells->tables, &cells->rules, &cells->tokens};
    for (unsigned int at = 0u; at < SPINE_ROWS(held_cells); at += 1u)
    {
        if (*held_cells[at] != EMBED_NULL)
        {
            g_platform_guard->buf_release(*held_cells[at], owner);
            *held_cells[at] = EMBED_NULL;
        }
    }
}

// The `images` of the head into `images_out`, before any read but the version. Thus a refusal of a later part keeps
// them. A text that does not read stays empty here, as the write of the head refuses it at its line
static void spine_images_read(SpineImport *import, char *images_out)
{
    const unsigned int record = spine_ruled(import, "head", EMBED_NULL);
    const unsigned int head = spine_record_member(import, 0u, record);
    const unsigned int images = spine_key_member(import, head, spine_record_rules(import, record), "images");
    if (spine_text(import, images, EMBED_NULL, SPINE_TEXT, images_out, REDDO2D_CHAIN_BYTES) != REDDO2D_READ)
    {
        images_out[0] = '\0';
    }
    // a refusal of the next part names its own node
    import->node = 0u;
}

// The JSON of the call `args` imported, as spine.h gives it. `binary` is whether a binary gave that JSON
static unsigned int spine_json_imported(const Reddo2dSpineCfg *args, embed_bool binary)
{
    const unsigned long long size = platform_text_size(args->text_out);
    const unsigned long long parts_size = (args->parts != EMBED_NULL) ? platform_text_size(args->parts) : 0ULL;
    *args->line_out = 0u;
    SpineCells cells = {EMBED_NULL, EMBED_NULL, EMBED_NULL, EMBED_NULL};
    const unsigned int bound = cfg_json_tokens_counted(args->text, args->length);
    // the tokens are no more than the bytes of the text, and so their bytes fit a size
    cells.tokens = g_platform_guard->temporary_buf_alloc(
        (embed_word)spine_table_bytes(bound, EMBED_SIZEOF(CfgJsonToken)) + 8u, args->owner);
    if (cells.tokens == EMBED_NULL)
    {
        return REDDO2D_NO_CELL;
    }
    CfgJsonParse parsed;
    if (!cfg_json_parse_metadata(args->text, args->length, cells.tokens, bound, &parsed))
    {
        spine_cells_ended(&cells, args->owner);
        // the line of a refusal in a file whose length is an unsigned int
        *args->line_out = (unsigned int)parsed.line;
        return REDDO2D_MARKUP;
    }
    SpineImport import;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &import, .val = 0u, .bytes = EMBED_SIZEOF(import));
    import.text = args->text;
    import.tokens = (const CfgJsonToken *)cells.tokens;
    import.binary = binary;
    import.notes = args->notes_out;
    import.boxed = args->boxed_out;
    import.parts = args->parts;
    import.out = &args->text_out->line;
    import.owner = args->owner;
    unsigned int counts[SPINE_TABLES] = {0u, 0u, 0u};
    unsigned int answer = (import.tokens[0].type == CFG_JSON_OBJECT) ? spine_version_read(&import, 0u) : REDDO2D_MARKUP;
    if (args->late_out != EMBED_NULL)
    {
        *args->late_out = (import.given > SPINE_VERSION_LAST) ? 1u : 0u;
    }
    Reddo2dRules rules;
    answer = (answer == REDDO2D_READ) ? spine_rules_begun(&import, &rules, &cells.rules) : answer;
    if ((args->images_out != EMBED_NULL) && (answer == REDDO2D_READ))
    {
        spine_images_read(&import, args->images_out);
    }
    answer = (answer == REDDO2D_READ) ? spine_counted(&import, 0u, counts) : answer;
    answer = (answer == REDDO2D_READ) ? spine_tables_laid(&import, 0u, counts, &cells) : answer;
    answer = (answer == REDDO2D_READ) ? spine_keys_laid(&import, &cells) : answer;
    answer = (answer == REDDO2D_READ) ? spine_records_written(&import, args->name) : answer;
    answer = (answer == REDDO2D_READ) ? spine_skins_written(&import) : answer;
    answer = (answer == REDDO2D_READ) ? spine_animations_written(&import) : answer;
    answer = (answer == REDDO2D_READ) ? spine_unknown_noted(&import) : answer;
    if (answer != REDDO2D_READ)
    {
        *args->line_out = (answer == REDDO2D_NO_CELL) ? 0u : spine_line(&import, import.node);
        platform_text_cut(args->text_out, size);
        if (args->parts != EMBED_NULL)
        {
            platform_text_cut(args->parts, parts_size);
        }
    }
    spine_cells_ended(&cells, args->owner);
    return answer;
}

// The JavaScript or Minimal text of the call `args` imported through its JSON, which has the same lines. The answer is
// that of the import, or a refusal of the text
static unsigned int spine_minimal_imported(const Reddo2dSpineCfg *args)
{
    // the JSON grows across many writes, and so it takes the movable tier, as the JSON of a binary does
    PlatformText json;
    // the place of an owner is a row of the list of owners, which an unsigned int holds
    platform_text_begun(&json, REDDO2D_FILE_BYTES, platform_owner_place(args->owner), PLATFORM_TIER_MOVABLE);
    unsigned int answer = EMBED_CALL(reddo2d_json_minimal.put, Reddo2dJsonMinimalCfg, .text = args->text,
                                     .length = args->length, .text_out = &json, .line_out = args->line_out);
    const char *const bytes = (answer == REDDO2D_READ) ? platform_text_bytes(&json) : EMBED_NULL;
    answer = ((answer == REDDO2D_READ) && (bytes == EMBED_NULL)) ? REDDO2D_NO_CELL : answer;
    if (answer == REDDO2D_READ)
    {
        Reddo2dSpineCfg import = *args;
        import.text = bytes;
        // the text is REDDO2D_FILE_BYTES at most, which an unsigned int holds
        import.length = (unsigned int)platform_text_size(&json);
        answer = spine_json_imported(&import, EMBED_FALSE);
    }
    platform_text_ended(&json);
    return answer;
}

unsigned int reddo2d_spine_imported(const Reddo2dSpineCfg *args)
{
    if (args->late_out != EMBED_NULL)
    {
        *args->late_out = 0u;
    }
    if (args->boxed_out != EMBED_NULL)
    {
        *args->boxed_out = 0u;
    }
    if (args->byte_out != EMBED_NULL)
    {
        *args->byte_out = 0u;
    }
    if (args->images_out != EMBED_NULL)
    {
        args->images_out[0] = '\0';
    }
    // the bytes of the file read with no sign, which each char of the text holds the same
    const unsigned int version = spine_binary_version((const unsigned char *)(const void *)args->text, args->length);
    if (version == 0u)
    {
        const unsigned int read = spine_json_imported(args, EMBED_FALSE);
        return (read == REDDO2D_MARKUP) ? spine_minimal_imported(args) : read;
    }
    *args->line_out = 0u;
    if (args->late_out != EMBED_NULL)
    {
        *args->late_out = (version > SPINE_VERSION_LAST) ? 1u : 0u;
    }
    // the JSON of the binary grows across many writes, and so it takes the movable tier, as the text of an import does
    PlatformText json;
    // the place of an owner is a row of the list of owners, which an unsigned int holds
    platform_text_begun(&json, REDDO2D_FILE_BYTES, platform_owner_place(args->owner), PLATFORM_TIER_MOVABLE);
    unsigned int answer = spine_binary_written(args, &json);
    const char *const bytes = (answer == REDDO2D_READ) ? platform_text_bytes(&json) : EMBED_NULL;
    answer = ((answer == REDDO2D_READ) && (bytes == EMBED_NULL)) ? REDDO2D_NO_CELL : answer;
    if (answer == REDDO2D_READ)
    {
        Reddo2dSpineCfg import = *args;
        import.text = bytes;
        // the text is REDDO2D_FILE_BYTES at most, which an unsigned int holds
        import.length = (unsigned int)platform_text_size(&json);
        answer = spine_json_imported(&import, EMBED_TRUE);
        // a line of that JSON names no line of the binary
        *args->line_out = 0u;
    }
    platform_text_ended(&json);
    return answer;
}
