// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// definitions.c: the Definitions pane's rows.
// The call builds the rows in a cell of the temporary tier and keeps them in a movable cell sized to their count.
// The type's rows come from its oracle table (defs.h). The bridge's rows come from the bridge's tree (bridge.h).
// The call reads that tree into a cell of its own and gives the cell back before it returns.
#include "definitions.h"

#include "../command_line/pool.h"
#include "../messages/messages.h"
#include "../text/json_tree.h"
#include "../text/text.h"
#include "ascii_persona_bitorum/ascii_persona_bitorum.h"
#include "bridge.h"
#include "defs.h"
#include "document.h"
#include "view.h"

// the oracle table of a type, from the tree's top, in three parts with the type between them
#define DEFINITIONS_TABLE_HEAD "includes/file_defs/"
#define DEFINITIONS_TABLE_END ".oracle.tsv"
// no column
#define DEFINITIONS_NO_COLUMN 0xffffffffu

// A build of the rows: the rows and how many, and whether a row refused with its reason. Then the columns of the form
// and the gloss in the oracle table, and the table's path. Last, the bridge's tree
typedef struct
{
    CliDefinitionsRow row[CLI_DEFINITIONS_ROWS];
    unsigned int count;
    int refused;
    char why[CLI_DEFINITIONS_TEXT];
    unsigned int form;
    unsigned int gloss;
    char table[CLI_DEFINITIONS_PATH];
    CliJson json;
} DefinitionsBuild;

// The kept rows in a movable cell sized to them, NULL where there are none, and how many. Then the path and the word
// that the rows are for.
static const CarcerMovableEntry *s_definitions_cell;
static unsigned int s_definitions_count;
static char s_definitions_path[CLI_PATH_MAX_LEN];
static char s_definitions_word[CLI_NAME_MAX_LEN];

typedef struct
{
    DefinitionsBuild *build;
    unsigned int kind;
    unsigned int depth;
    const char *text;
    unsigned long long text_length;
    const char *aside;
    unsigned long long aside_length;
    const char *path;
    unsigned long long line;
    unsigned int node;
    const char *name;
    const char *word;
    const char *root;
    unsigned int bridge;
    char *text_out;
} DefinitionsCtx;

// the refusal written into the build with the message `why`, where none came before it
EMBED_INLINE void definitions_refused(const DefinitionsCtx *args)
{
    if (args->build->refused)
    {
        return;
    }
    args->build->refused = 1;
    VerbaLinea why = {args->build->why, sizeof(args->build->why), 0ULL};
    char line_text[24];
    VerbaLinea line = {line_text, sizeof(line_text), 0ULL};
    mmgr_line_decimal(&line, args->line + 1ULL, 1u);
    (void)mmgr_line_finish(&line);
    char rows_text[24];
    VerbaLinea rows = {rows_text, sizeof(rows_text), 0ULL};
    mmgr_line_decimal(&rows, CLI_DEFINITIONS_ROWS, 1u);
    (void)mmgr_line_finish(&rows);
    cli_message_put(
        &(CliMessageCfg){.id = args->name,
                         .out = &why,
                         .names = (const char *const[]){"path", "line", "rows"},
                         .values = (const char *const[]){(args->path != NULL) ? args->path : "", line_text, rows_text},
                         .count = 3u});
    (void)mmgr_line_finish(&why);
}

// One row added: `text_length` bytes of `text` and `aside_length` of `aside`, with the file `path` and its `line`. A
// text past its bound, or a row past the last, is the refusal
EMBED_INLINE void definitions_row_added(const DefinitionsCtx *args)
{
    DefinitionsBuild *const build = args->build;
    const char *const path = (args->path != NULL) ? args->path : "";
    const unsigned long long path_length = cellul.len(&(CatenaFinitaCfg){.src = path, .cap = CLI_PATH_MAX_LEN});
    if (build->refused)
    {
        return;
    }
    if (build->count == CLI_DEFINITIONS_ROWS)
    {
        EMBED_CALL(definitions_refused, DefinitionsCtx, .build = build, .name = "definitions.too-many");
        return;
    }
    if ((args->text_length >= CLI_DEFINITIONS_TEXT) || (args->aside_length >= CLI_DEFINITIONS_TEXT) ||
        (path_length >= CLI_DEFINITIONS_PATH))
    {
        EMBED_CALL(definitions_refused, DefinitionsCtx, .build = build, .name = "definitions.too-long", .path = path,
                   .line = args->line);
        return;
    }
    CliDefinitionsRow *const row = &build->row[build->count];
    row->kind = args->kind;
    row->depth = args->depth;
    memor.cpy(&(MemoriaCfg){.dst = row->text, .src = args->text, .bytes = args->text_length});
    row->text[args->text_length] = '\0';
    memor.cpy(&(MemoriaCfg){.dst = row->aside, .src = args->aside, .bytes = args->aside_length});
    row->aside[args->aside_length] = '\0';
    memor.cpy(&(MemoriaCfg){.dst = row->path, .src = path, .bytes = path_length + 1ULL});
    row->line = args->line;
    build->count += 1u;
}

// One line of the oracle table. The line that names the columns gives the columns of the form and the gloss.
// Each line after it gives a row of the form with its gloss.
static void definitions_form_read(const CliDefsLineEachCfg *args)
{
    DefinitionsBuild *const build = (DefinitionsBuild *)args->context;
    const CliDefsLine *const line = args->line;
    if (args->named)
    {
        for (unsigned int at = 0u; at < line->count; at += 1u)
        {
            build->form = ((line->length[at] == 4ULL) &&
                           (memor.cmp(&(MemoriaCfg){.src = line->cell[at], .other = "form", .bytes = 4ULL}) == 0))
                              ? at
                              : build->form;
            build->gloss = ((line->length[at] == 5ULL) &&
                            (memor.cmp(&(MemoriaCfg){.src = line->cell[at], .other = "gloss", .bytes = 5ULL}) == 0))
                               ? at
                               : build->gloss;
        }
        return;
    }
    if (build->form >= line->count)
    {
        return;
    }
    const int glossed = build->gloss < line->count;
    EMBED_CALL(definitions_row_added, DefinitionsCtx, .build = build, .kind = CLI_DEFINITIONS_FORM, .depth = 1u,
               .text = line->cell[build->form], .text_length = line->length[build->form],
               .aside = glossed ? line->cell[build->gloss] : "",
               .aside_length = glossed ? line->length[build->gloss] : 0ULL, .path = build->table, .line = args->number);
}

// The type's rows: its head, then its forms. The type is the ending of the path's name after its last dot. A path with
// no ending, or a type with no oracle table, gives none
EMBED_INLINE void definitions_type_read(const DefinitionsCtx *args)
{
    DefinitionsBuild *const build = args->build;
    const char *const path = args->path;
    const unsigned long long length = cellul.len(&(CatenaFinitaCfg){.src = path, .cap = CLI_PATH_MAX_LEN});
    const unsigned long long name =
        EMBED_CALL(cli_text_at_size_classes.back_any, CliTextAtSizeClassesCfg, .text = path, .at = length, .set = "/");
    const unsigned long long past_dot = EMBED_CALL(cli_text_at_size_classes.back_any, CliTextAtSizeClassesCfg,
                                                   .text = path + name, .at = length - name, .set = ".");
    if (past_dot <= 1ULL)
    {
        return;
    }
    const char *const type = path + name + past_dot;
    const unsigned long long type_length = length - name - past_dot;
    VerbaLinea table = {build->table, sizeof(build->table), 0ULL};
    mmgr_line_put(&table, DEFINITIONS_TABLE_HEAD);
    mmgr_line_put_n(&table, type, type_length);
    mmgr_line_ch(&table, '/');
    mmgr_line_put_n(&table, type, type_length);
    mmgr_line_put(&table, DEFINITIONS_TABLE_END);
    if ((type_length == 0ULL) || (mmgr_line_finish(&table) == 0ULL))
    {
        return;
    }
    char whole[CLI_PATH_MAX_LEN];
    EMBED_CALL(cli_root_internal.full, CliRootCtx, .root = args->root, .relative = build->table, .joined = whole);
    const unsigned int head = build->count;
    EMBED_CALL(definitions_row_added, DefinitionsCtx, .build = build, .kind = CLI_DEFINITIONS_HEAD, .text = type,
               .text_length = type_length, .aside = "", .path = build->table);
    build->form = DEFINITIONS_NO_COLUMN;
    build->gloss = DEFINITIONS_NO_COLUMN;
    if (!EMBED_CALL(cli_defs_path.lines, CliDefsPathCfg, .path = whole, .each = definitions_form_read,
                    .context = build) &&
        !build->refused)
    {
        build->count = head;
    }
}

// a string member of a node of the bridge's tree, the empty text where it has none
EMBED_INLINE const char *definitions_text(const DefinitionsCtx *args)
{
    const char *const text =
        EMBED_CALL(cli_json_tree_node_length.json_string, CliJsonTreeNodeLengthCfg, .json_read = &args->build->json,
                   .node = EMBED_CALL(cli_json_tree_object.json_member, CliJsonTreeObjectCfg,
                                      .json_read = &args->build->json, .object = args->node, .name = args->name),
                   .length_pointer = NULL);
    return (text != NULL) ? text : "";
}

// the `line` of a node of the bridge's tree, counted from 0, 0 where it has none
EMBED_INLINE unsigned long long definitions_line(const DefinitionsCtx *args)
{
    const CliJson *const json = &args->build->json;
    const unsigned int line = EMBED_CALL(cli_json_tree_object.json_member, CliJsonTreeObjectCfg, .json_read = json,
                                         .object = args->node, .name = "line");
    unsigned long long number = 0ULL;
    if (!EMBED_CALL(cli_json_tree_node_type.json_is, CliJsonTreeNodeTypeCfg, .json_read = json, .node = line,
                    .type = CFG_JSON_NUMBER))
    {
        return 0ULL;
    }
    const CliJsonNode *const one = &json->node[line];
    // each digit is a step of the number
    for (unsigned long long at = 0ULL; at < one->length; at += 1ULL)
    {
        const char digit = json->text[one->text + at];
        // Explicit cast reads the byte as its code point
        if (!ascii.in(&(AsciiCfg){.type = MMGR_ASCII_NUM, .byte = (embed_u8)digit}))
        {
            break;
        }
        number = (number * 10ULL) + (unsigned long long)(digit - '0');
    }
    return number;
}

// the first item of a node of `type`, CLI_JSON_NONE where the node is of another type or has no items.
EMBED_INLINE unsigned int definitions_first(const DefinitionsCtx *args)
{
    return EMBED_CALL(cli_json_tree_node_type.json_is, CliJsonTreeNodeTypeCfg, .json_read = &args->build->json,
                      .node = args->node, .type = args->kind)
               ? args->build->json.node[args->node].first
               : CLI_JSON_NONE;
}

// The note `node`'s `word`, a space and its `rest`, with the spaces at the ends left off, into `text_out`. That has
// room for CLI_DEFINITIONS_TEXT bytes twice. The result is its bytes. A text that does not fit gives the room's whole
// count, which the row refuses
EMBED_INLINE unsigned long long definitions_note_text(const DefinitionsCtx *args)
{
    char text[CLI_DEFINITIONS_TEXT * 2u];
    VerbaLinea line = {text, sizeof(text), 0ULL};
    mmgr_line_put(
        &line, EMBED_CALL(definitions_text, DefinitionsCtx, .build = args->build, .node = args->node, .name = "word"));
    mmgr_line_ch(&line, ' ');
    mmgr_line_put(
        &line, EMBED_CALL(definitions_text, DefinitionsCtx, .build = args->build, .node = args->node, .name = "rest"));
    if (!mmgr_line_ok(&line))
    {
        return sizeof(text);
    }
    unsigned long long from = 0ULL;
    unsigned long long to = 0ULL;
    EMBED_CALL(cli_text_size_from_u_64s.trim, CliTextSizeFromU64sCfg, .text = text, .size = line.at, .from_u64s = &from,
               .to_u64s = &to);
    memor.cpy(&(MemoriaCfg){.dst = args->text_out, .src = text + from, .bytes = to - from});
    return to - from;
}

// the key's pairs, each with its verdict, and the notes of each under it
EMBED_INLINE void definitions_pairs_read(const DefinitionsCtx *args)
{
    DefinitionsBuild *const build = args->build;
    const unsigned int pairs = EMBED_CALL(cli_json_tree_object.json_member, CliJsonTreeObjectCfg,
                                          .json_read = &build->json, .object = args->node, .name = "pairs");
    for (unsigned int pair =
             EMBED_CALL(definitions_first, DefinitionsCtx, .build = build, .node = pairs, .kind = CFG_JSON_ARRAY);
         pair != CLI_JSON_NONE; pair = build->json.node[pair].next)
    {
        char text[CLI_DEFINITIONS_TEXT * 2u];
        VerbaLinea line = {text, sizeof(text), 0ULL};
        mmgr_line_put(&line,
                      EMBED_CALL(definitions_text, DefinitionsCtx, .build = build, .node = pair, .name = "first"));
        mmgr_line_put(&line, " ~ ");
        mmgr_line_put(&line,
                      EMBED_CALL(definitions_text, DefinitionsCtx, .build = build, .node = pair, .name = "second"));
        const unsigned long long length = mmgr_line_ok(&line) ? line.at : sizeof(text);
        // the verdict under the pair, the empty text where the pair has none
        const unsigned int verdict = EMBED_CALL(cli_json_tree_object.json_member, CliJsonTreeObjectCfg,
                                                .json_read = &build->json, .object = pair, .name = "verdict");
        char verdict_text[CLI_DEFINITIONS_TEXT * 2u];
        const unsigned long long verdict_length =
            EMBED_CALL(cli_json_tree_node_type.json_is, CliJsonTreeNodeTypeCfg, .json_read = &build->json,
                       .node = verdict, .type = CFG_JSON_OBJECT)
                ? EMBED_CALL(definitions_note_text, DefinitionsCtx, .build = build, .node = verdict,
                             .text_out = verdict_text)
                : 0ULL;
        EMBED_CALL(definitions_row_added, DefinitionsCtx, .build = build, .kind = CLI_DEFINITIONS_PAIR, .depth = 1u,
                   .text = text, .text_length = length, .aside = verdict_text, .aside_length = verdict_length,
                   .path = args->path,
                   .line = EMBED_CALL(definitions_line, DefinitionsCtx, .build = build, .node = pair));
        const unsigned int notes = EMBED_CALL(cli_json_tree_object.json_member, CliJsonTreeObjectCfg,
                                              .json_read = &build->json, .object = pair, .name = "notes");
        for (unsigned int note =
                 EMBED_CALL(definitions_first, DefinitionsCtx, .build = build, .node = notes, .kind = CFG_JSON_ARRAY);
             note != CLI_JSON_NONE; note = build->json.node[note].next)
        {
            char note_text[CLI_DEFINITIONS_TEXT * 2u];
            EMBED_CALL(definitions_row_added, DefinitionsCtx, .build = build, .kind = CLI_DEFINITIONS_NOTE, .depth = 2u,
                       .text = note_text,
                       .text_length = EMBED_CALL(definitions_note_text, DefinitionsCtx, .build = build, .node = note,
                                                 .text_out = note_text),
                       .aside = "", .path = args->path,
                       .line = EMBED_CALL(definitions_line, DefinitionsCtx, .build = build, .node = note));
        }
    }
}

// the name that each .klm gives the key `word`, under a head of its own where any is
EMBED_INLINE void definitions_maps_read(const DefinitionsCtx *args)
{
    DefinitionsBuild *const build = args->build;
    const unsigned int maps = EMBED_CALL(cli_json_tree_object.json_member, CliJsonTreeObjectCfg,
                                         .json_read = &build->json, .object = args->bridge, .name = "maps");
    int any = 0;
    for (unsigned int map =
             EMBED_CALL(definitions_first, DefinitionsCtx, .build = build, .node = maps, .kind = CFG_JSON_ARRAY);
         map != CLI_JSON_NONE; map = build->json.node[map].next)
    {
        const unsigned int names = EMBED_CALL(cli_json_tree_object.json_member, CliJsonTreeObjectCfg,
                                              .json_read = &build->json, .object = map, .name = "names");
        for (unsigned int entry =
                 EMBED_CALL(definitions_first, DefinitionsCtx, .build = build, .node = names, .kind = CFG_JSON_OBJECT);
             entry != CLI_JSON_NONE; entry = build->json.node[entry].next)
        {
            const char *const named = build->json.text + build->json.node[entry].key;
            const char *const key =
                EMBED_CALL(definitions_text, DefinitionsCtx, .build = build, .node = entry, .name = "key");
            if (!cellul.eq(&(CatenaFinitaCfg){.src = key, .other = args->word, .cap = CLI_POOL_BYTES}) &&
                !cellul.eq(&(CatenaFinitaCfg){.src = named, .other = args->word, .cap = CLI_POOL_BYTES}))
            {
                continue;
            }
            if (!any)
            {
                EMBED_CALL(definitions_row_added, DefinitionsCtx, .build = build, .kind = CLI_DEFINITIONS_HEAD,
                           .text = "maps", .text_length = 4ULL, .aside = "");
                any = 1;
            }
            const char *const language =
                EMBED_CALL(definitions_text, DefinitionsCtx, .build = build, .node = map, .name = "language");
            EMBED_CALL(
                definitions_row_added, DefinitionsCtx, .build = build, .kind = CLI_DEFINITIONS_MAP, .depth = 1u,
                .text = language, .text_length = cellul.len(&(CatenaFinitaCfg){.src = language, .cap = CLI_POOL_BYTES}),
                .aside = named, .aside_length = cellul.len(&(CatenaFinitaCfg){.src = named, .cap = CLI_POOL_BYTES}),
                .path = EMBED_CALL(definitions_text, DefinitionsCtx, .build = build, .node = map, .name = "path"),
                .line = EMBED_CALL(definitions_line, DefinitionsCtx, .build = build, .node = entry));
        }
    }
}

// each ruleset's entries of the key `word`, each with its type, under a head of its own where any is
EMBED_INLINE void definitions_rulesets_read(const DefinitionsCtx *args)
{
    DefinitionsBuild *const build = args->build;
    const unsigned int rulesets = EMBED_CALL(cli_json_tree_object.json_member, CliJsonTreeObjectCfg,
                                             .json_read = &build->json, .object = args->bridge, .name = "rulesets");
    int any = 0;
    for (unsigned int ruleset =
             EMBED_CALL(definitions_first, DefinitionsCtx, .build = build, .node = rulesets, .kind = CFG_JSON_ARRAY);
         ruleset != CLI_JSON_NONE; ruleset = build->json.node[ruleset].next)
    {
        const char *const path =
            EMBED_CALL(definitions_text, DefinitionsCtx, .build = build, .node = ruleset, .name = "path");
        const unsigned long long length = cellul.len(&(CatenaFinitaCfg){.src = path, .cap = CLI_POOL_BYTES});
        const unsigned long long file = EMBED_CALL(cli_text_at_size_classes.back_any, CliTextAtSizeClassesCfg,
                                                   .text = path, .at = length, .set = "/");
        const unsigned int entries =
            EMBED_CALL(cli_json_tree_object.json_member, CliJsonTreeObjectCfg, .json_read = &build->json,
                       .object = EMBED_CALL(cli_json_tree_object.json_member, CliJsonTreeObjectCfg,
                                            .json_read = &build->json, .object = ruleset, .name = "entries"),
                       .name = args->word);
        for (unsigned int entry =
                 EMBED_CALL(definitions_first, DefinitionsCtx, .build = build, .node = entries, .kind = CFG_JSON_ARRAY);
             entry != CLI_JSON_NONE; entry = build->json.node[entry].next)
        {
            if (!any)
            {
                EMBED_CALL(definitions_row_added, DefinitionsCtx, .build = build, .kind = CLI_DEFINITIONS_HEAD,
                           .text = "rulesets", .text_length = 8ULL, .aside = "");
                any = 1;
            }
            const char *const type =
                EMBED_CALL(definitions_text, DefinitionsCtx, .build = build, .node = entry, .name = "type");
            EMBED_CALL(definitions_row_added, DefinitionsCtx, .build = build, .kind = CLI_DEFINITIONS_RULESET,
                       .depth = 1u, .text = path + file, .text_length = length - file, .aside = type,
                       .aside_length = cellul.len(&(CatenaFinitaCfg){.src = type, .cap = CLI_POOL_BYTES}), .path = path,
                       .line = EMBED_CALL(definitions_line, DefinitionsCtx, .build = build, .node = entry));
        }
    }
}

// The bridge's rows for the key `word`, where the file at `path` is in the bridge's folder and the word is a key of
// its Lstar.klq. The bridge's tree goes in a cell of its own, given back before the call returns
EMBED_INLINE void definitions_bridge_read(const DefinitionsCtx *args)
{
    DefinitionsBuild *const build = args->build;
    if ((args->word[0] == '\0') ||
        !cellul.starts(&(CatenaFinitaCfg){.src = args->path, .other = CLI_BRIDGE_DIR "/", .cap = CLI_PATH_MAX_LEN}))
    {
        return;
    }
    const unsigned int bridge = EMBED_CALL(cli_bridge.read, CliBridgeCfg, .json = &build->json, .root = args->root);
    const unsigned int klq = EMBED_CALL(cli_json_tree_object.json_member, CliJsonTreeObjectCfg,
                                        .json_read = &build->json, .object = bridge, .name = "klq");
    const unsigned int key =
        EMBED_CALL(cli_json_tree_object.json_member, CliJsonTreeObjectCfg, .json_read = &build->json,
                   .object = EMBED_CALL(cli_json_tree_object.json_member, CliJsonTreeObjectCfg,
                                        .json_read = &build->json, .object = klq, .name = "keys"),
                   .name = args->word);
    if (EMBED_CALL(cli_json_tree_node_type.json_is, CliJsonTreeNodeTypeCfg, .json_read = &build->json, .node = key,
                   .type = CFG_JSON_OBJECT))
    {
        const char *const klq_path =
            EMBED_CALL(definitions_text, DefinitionsCtx, .build = build, .node = klq, .name = "path");
        EMBED_CALL(definitions_row_added, DefinitionsCtx, .build = build, .kind = CLI_DEFINITIONS_HEAD,
                   .text = klq_path,
                   .text_length = cellul.len(&(CatenaFinitaCfg){.src = klq_path, .cap = CLI_POOL_BYTES}), .aside = "",
                   .path = klq_path);
        EMBED_CALL(
            definitions_row_added, DefinitionsCtx, .build = build, .kind = CLI_DEFINITIONS_KEY, .text = args->word,
            .text_length = cellul.len(&(CatenaFinitaCfg){.src = args->word, .cap = CLI_NAME_MAX_LEN}), .aside = "",
            .path = klq_path, .line = EMBED_CALL(definitions_line, DefinitionsCtx, .build = build, .node = key));
        EMBED_CALL(definitions_pairs_read, DefinitionsCtx, .build = build, .node = key, .path = klq_path);
        EMBED_CALL(definitions_maps_read, DefinitionsCtx, .build = build, .bridge = bridge, .word = args->word);
        EMBED_CALL(definitions_rulesets_read, DefinitionsCtx, .build = build, .bridge = bridge, .word = args->word);
    }
    g_platform_guard->buf_release(build->json.node, mmgr_owner_of_buf(platform_pool_series(), build->json.node));
    EMBED_CALL(cli_json_tree_node_node.json_begin, CliJsonTreeNodeNodeCfg, .json = &build->json,
               .node_json_node_pointer = NULL, .nodes_max = 0u, .text_out = NULL, .text_max = 0ULL);
}

// the kept rows let go, none kept, for no path and no word
EMBED_INLINE void definitions_released(const DefinitionsCtx *args)
{
    (void)args;
    if (s_definitions_cell != NULL)
    {
        (void)g_platform_guard->movable_buf_release(s_definitions_cell, g_cli_editor_owner);
    }
    s_definitions_cell = NULL;
    s_definitions_count = 0u;
    s_definitions_path[0] = '\0';
    s_definitions_word[0] = '\0';
}

// The build's rows kept in a movable cell sized to them. A refused build keeps one row of the refusal and its reason
EMBED_INLINE void definitions_published(const DefinitionsCtx *args)
{
    DefinitionsBuild *const build = args->build;
    if (build->refused)
    {
        build->row[0] = (CliDefinitionsRow){.kind = CLI_DEFINITIONS_REFUSED};
        memor.cpy(&(MemoriaCfg){.dst = build->row[0].text, .src = build->why, .bytes = sizeof(build->why)});
        build->count = 1u;
    }
    if (build->count == 0u)
    {
        return;
    }
    const embed_word bytes = (embed_word)build->count * sizeof(CliDefinitionsRow);
    s_definitions_cell = g_platform_guard->movable_buf_alloc(bytes, g_cli_editor_owner);
    if (s_definitions_cell == NULL)
    {
        return;
    }
    (void)g_platform_guard->movable_buf_write(
        &(CarcerMovableCfg){.cell = s_definitions_cell, .offset = 0u, .src = build->row, .bytes = bytes});
    s_definitions_count = build->count;
}

// The one row of the refusal for want of memory for the build, kept in a movable cell of its own.
EMBED_INLINE void definitions_memory_refused(const DefinitionsCtx *args)
{
    (void)args;
    CliDefinitionsRow row = {.kind = CLI_DEFINITIONS_REFUSED};
    VerbaLinea why = {row.text, sizeof(row.text), 0ULL};
    cli_message_put(&(CliMessageCfg){.id = "definitions.not-enough-memory", .out = &why});
    (void)mmgr_line_finish(&why);
    s_definitions_cell = g_platform_guard->movable_buf_alloc(sizeof(row), g_cli_editor_owner);
    if (s_definitions_cell == NULL)
    {
        return;
    }
    (void)g_platform_guard->movable_buf_write(
        &(CarcerMovableCfg){.cell = s_definitions_cell, .offset = 0u, .src = &row, .bytes = sizeof(row)});
    s_definitions_count = 1u;
}

int cli_definitions_read(const CliDefinitionsCfg *args)
{
    char word[CLI_NAME_MAX_LEN];
    word[0] = '\0';
    CliPosition cursor = {0ULL, 0ULL};
    if ((args->key == NULL) || (args->path == NULL) ||
        !cli_view_cursor(&(CliViewCursorCfg){.key = args->key, .cursor = &cursor, .anchor = NULL}))
    {
        const int had = s_definitions_count != 0u;
        EMBED_CALL(definitions_released, DefinitionsCtx, .build = NULL);
        return had;
    }
    unsigned long long from = 0ULL;
    unsigned long long to = 0ULL;
    if (!EMBED_CALL(cli_view_line.word_at, CliViewLineCfg, .key = args->key, .line_value = cursor.line,
                    .col_value = cursor.col, .from = &from, .to = &to, .word_text = word, .capacity = sizeof(word)))
    {
        word[0] = '\0';
    }
    const unsigned long long path_length = cellul.len(&(CatenaFinitaCfg){.src = args->path, .cap = CLI_PATH_MAX_LEN});
    const unsigned long long word_length = cellul.len(&(CatenaFinitaCfg){.src = word, .cap = sizeof(word)});
    if (!args->again && (s_definitions_path[0] != '\0') &&
        cellul.eq(&(CatenaFinitaCfg){.src = s_definitions_path, .other = args->path, .cap = CLI_PATH_MAX_LEN}) &&
        cellul.eq(&(CatenaFinitaCfg){.src = s_definitions_word, .other = word, .cap = CLI_NAME_MAX_LEN}))
    {
        return 0;
    }
    EMBED_CALL(definitions_released, DefinitionsCtx, .build = NULL);
    if (path_length >= sizeof(s_definitions_path))
    {
        return 1;
    }
    memor.cpy(&(MemoriaCfg){.dst = s_definitions_path, .src = args->path, .bytes = path_length + 1ULL});
    memor.cpy(&(MemoriaCfg){.dst = s_definitions_word, .src = word, .bytes = word_length + 1ULL});
    DefinitionsBuild *const build = g_platform_guard->temporary_buf_alloc(sizeof(*build), g_cli_editor_owner);
    if (build == NULL)
    {
        EMBED_CALL(definitions_memory_refused, DefinitionsCtx, .build = NULL);
        return 1;
    }
    build->count = 0u;
    build->refused = 0;
    build->why[0] = '\0';
    EMBED_CALL(cli_json_tree_node_node.json_begin, CliJsonTreeNodeNodeCfg, .json = &build->json,
               .node_json_node_pointer = NULL, .nodes_max = 0u, .text_out = NULL, .text_max = 0ULL);
    EMBED_CALL(definitions_type_read, DefinitionsCtx, .build = build, .path = args->path, .root = args->root);
    EMBED_CALL(definitions_bridge_read, DefinitionsCtx, .build = build, .path = args->path, .word = word,
               .root = args->root);
    EMBED_CALL(definitions_published, DefinitionsCtx, .build = build);
    g_platform_guard->buf_release(build, g_cli_editor_owner);
    return 1;
}

unsigned int cli_definitions_rows(const CliDefinitionsCfg *args)
{
    (void)args;
    return s_definitions_count;
}

int cli_definitions_row(const CliDefinitionsCfg *args)
{
    if (args->at >= s_definitions_count)
    {
        return 0;
    }
    return g_platform_guard->movable_buf_read(
               &(CarcerMovableCfg){.cell = s_definitions_cell,
                                   .offset = (embed_word)args->at * sizeof(CliDefinitionsRow),
                                   .dst = args->row,
                                   .bytes = sizeof(CliDefinitionsRow)}) != 0;
}

const char *cli_definitions_word(const CliDefinitionsCfg *args)
{
    (void)args;
    return s_definitions_word;
}
