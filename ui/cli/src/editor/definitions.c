// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// definitions.c: the Definitions pane's rows.
// The call builds the rows in a cell of the temporary tier and keeps them in a movable cell sized to their count.
// The type's rows come from its oracle table (defs.h). The bridge's rows come from the bridge's tree (bridge.h).
// The call reads that tree into a cell of its own and gives the cell back before it returns.
// The search's text is in a movable cell of its own, taken once at its max (typed.h).
#include "definitions.h"

#include "../../../../includes/base/pool/pool.h"
#include "../../../../includes/develop/editor/document.h"
#include "../../../../includes/develop/editor/view.h"
#include "../../../../includes/text/json_tree/json_tree.h"
#include "../../../../includes/text/messages/messages.h"
#include "../../../../includes/text/text.h"
#include "../../../../includes/text/typed.h"
#include "ascii_persona_bitorum/ascii_persona_bitorum.h"
#include "bridge.h"
#include "defs.h"

// the oracle table of a type, from the tree's top, in three parts with the type between them
#define DEFINITIONS_TABLE_HEAD "includes/file_defs/"
#define DEFINITIONS_TABLE_END ".oracle.tsv"
// no column
#define DEFINITIONS_NO_COLUMN 0xffffffffu
// the bytes of one line of the view that the call reads for its words. A longer line gives no words
#define DEFINITIONS_LINE_ROOM 1024u
// the blanks between the words of a line, and the bytes of the first word of a ruleset's entry
#define DEFINITIONS_BLANKS " \t\r"
#define DEFINITIONS_ENTRY_WORD "abcdefghijklmnopqrstuvwxyz_"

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
    Json json;
} DefinitionsBuild;

// The words of one line of the view, three at max, each with its end, and how many
typedef struct
{
    char word[3][NAME_MAX_LEN];
    unsigned int count;
} DefinitionsWords;

// The kept rows in a movable cell sized to them, EMBED_NULL where there are none, and how many. Then the path and the
// key that the rows are for. Then whether the key is a name of the file's map. Then whether the word under the cursor
// stands for a key that the bridge does not hold. Then the cursor's line and the word under it, as the last read found
// them. Last, the search's text, and whether a change to it waits for the next read.
static const CarcerMovableEntry *s_definitions_cell;
static unsigned int s_definitions_count;
static char s_definitions_path[PATH_MAX_LEN];
static char s_definitions_word[NAME_MAX_LEN];
static int s_definitions_mapped;
static int s_definitions_fallback;
static unsigned long long s_definitions_line;
static char s_definitions_under[NAME_MAX_LEN];
static Typed s_definitions_query;
static int s_definitions_stale;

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
    const char *under;
    const char *root;
    const char *view;
    const char *query;
    unsigned int bridge;
    int mapped;
    int fallback;
    char *text_out;
    int *mapped_out;
    int *fallback_out;
    DefinitionsWords *words;
} DefinitionsCtx;

// the refusal written into the build with the message `why`, where none came before it
EMBED_INLINE void definitions_refused(const DefinitionsCtx *args)
{
    if (args->build->refused)
    {
        return;
    }
    args->build->refused = 1;
    VerbaLinea why = {args->build->why, EMBED_SIZEOF(args->build->why), 0ULL};
    char line_text[24];
    VerbaLinea line = {line_text, EMBED_SIZEOF(line_text), 0ULL};
    mmgr_line_decimal(&line, args->line + 1ULL, 1u);
    (void)mmgr_line_finish(&line);
    char rows_text[24];
    VerbaLinea rows = {rows_text, EMBED_SIZEOF(rows_text), 0ULL};
    mmgr_line_decimal(&rows, CLI_DEFINITIONS_ROWS, 1u);
    (void)mmgr_line_finish(&rows);
    command_line_message_put(&(MessageCfg){
        .id = args->name,
        .out = &why,
        .names = (const char *const[]){"path", "line", "rows"},
        .values = (const char *const[]){(args->path != EMBED_NULL) ? args->path : "", line_text, rows_text},
        .count = 3u});
    (void)mmgr_line_finish(&why);
}

// One row added: `text_length` bytes of `text` and `aside_length` of `aside`, with the file `path` and its `line`. A
// text past its bound, or a row past the last, is the refusal
EMBED_INLINE void definitions_row_added(const DefinitionsCtx *args)
{
    DefinitionsBuild *const build = args->build;
    const char *const path = (args->path != EMBED_NULL) ? args->path : "";
    const unsigned long long path_length = cellul.len(&(CatenaFinitaCfg){.src = path, .cap = PATH_MAX_LEN});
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

// the ending of the name of the file at `path` after its last dot, the empty text where it has none
EMBED_INLINE const char *definitions_ending(const DefinitionsCtx *args)
{
    const char *const path = args->path;
    const unsigned long long length = cellul.len(&(CatenaFinitaCfg){.src = path, .cap = PATH_MAX_LEN});
    const unsigned long long name =
        EMBED_CALL(text_at_size_classes.back_any, TextAtSizeClassesCfg, .text = path, .at = length, .set = "/");
    const unsigned long long past_dot = EMBED_CALL(text_at_size_classes.back_any, TextAtSizeClassesCfg,
                                                   .text = path + name, .at = length - name, .set = ".");
    return (past_dot <= 1ULL) ? "" : path + name + past_dot;
}

// The type's rows: its head, then its forms. The type is the ending of the path's name after its last dot. A path with
// no ending, or a type with no oracle table, gives none
EMBED_INLINE void definitions_type_read(const DefinitionsCtx *args)
{
    DefinitionsBuild *const build = args->build;
    const char *const type = EMBED_CALL(definitions_ending, DefinitionsCtx, .path = args->path);
    const unsigned long long type_length = cellul.len(&(CatenaFinitaCfg){.src = type, .cap = PATH_MAX_LEN});
    VerbaLinea table = {build->table, EMBED_SIZEOF(build->table), 0ULL};
    mmgr_line_put(&table, DEFINITIONS_TABLE_HEAD);
    mmgr_line_put_n(&table, type, type_length);
    mmgr_line_ch(&table, '/');
    mmgr_line_put_n(&table, type, type_length);
    mmgr_line_put(&table, DEFINITIONS_TABLE_END);
    if ((type_length == 0ULL) || (mmgr_line_finish(&table) == 0ULL))
    {
        return;
    }
    char whole[PATH_MAX_LEN];
    EMBED_CALL(root_internal.full, JupyterRootCtx, .root = args->root, .relative = build->table, .joined = whole);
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

// whether `text` is `word`
EMBED_INLINE int definitions_is(const DefinitionsCtx *args)
{
    return cellul.eq(&(CatenaFinitaCfg){.src = args->text, .other = args->word, .cap = NAME_MAX_LEN});
}

// The first three words of the line `line` of the text under `view` into `words`. A line past the room of the read
// gives no words, and a word past NAME_MAX_LEN ends the words before it
EMBED_INLINE void definitions_words_read(const DefinitionsCtx *args)
{
    DefinitionsWords *const words = args->words;
    words->count = 0u;
    char text[DEFINITIONS_LINE_ROOM];
    VerbaLinea line = {text, EMBED_SIZEOF(text), 0ULL};
    if (!EMBED_CALL(document_key.lines_read, DocumentKeyCfg, .key = args->view, .first = args->line, .last = args->line,
                    .out = &line))
    {
        return;
    }
    const unsigned long long length = line.at;
    unsigned long long at = 0ULL;
    while (words->count < 3u)
    {
        at += cellul.span(&(CatenaFinitaCfg){.src = text + at, .cap = length - at, .other = DEFINITIONS_BLANKS});
        if (at >= length)
        {
            return;
        }
        const unsigned long long size =
            cellul.span_not(&(CatenaFinitaCfg){.src = text + at, .cap = length - at, .other = DEFINITIONS_BLANKS});
        if (size >= NAME_MAX_LEN)
        {
            return;
        }
        memor.cpy(&(MemoriaCfg){.dst = words->word[words->count], .src = text + at, .bytes = size});
        words->word[words->count][size] = '\0';
        words->count += 1u;
        at += size;
    }
}

// `text` copied with its end into `text_out`, sized for NAME_MAX_LEN
EMBED_INLINE void definitions_name_put(const DefinitionsCtx *args)
{
    const unsigned long long length = cellul.len(&(CatenaFinitaCfg){.src = args->text, .cap = NAME_MAX_LEN - 1u});
    memor.cpy(&(MemoriaCfg){.dst = args->text_out, .src = args->text, .bytes = length});
    args->text_out[length] = '\0';
}

// The key on the line `line` of the file at `path`, viewed under `view`, into `text_out`, the empty text for none. The
// word `under` is under the cursor. Where the key is a name of the file's map, `mapped_out` gets 1. Where the word
// under the cursor stands for the key that the bridge does not hold, `fallback_out` gets 1. Only a file of the bridge's
// folder, a .klq and a .klm have a key
EMBED_INLINE void definitions_key_find(const DefinitionsCtx *args)
{
    char *const key = args->text_out;
    key[0] = '\0';
    *args->mapped_out = 0;
    *args->fallback_out = 0;
    const char *const ending = EMBED_CALL(definitions_ending, DefinitionsCtx, .path = args->path);
    const int klq = EMBED_CALL(definitions_is, DefinitionsCtx, .text = ending, .word = "klq");
    const int klm = EMBED_CALL(definitions_is, DefinitionsCtx, .text = ending, .word = "klm");
    if (!klq && !klm &&
        !cellul.starts(&(CatenaFinitaCfg){.src = args->path, .other = CLI_BRIDGE_DIR "/", .cap = PATH_MAX_LEN}))
    {
        return;
    }
    DefinitionsWords words;
    if (klq)
    {
        const unsigned long long last =
            (args->line > CLI_DEFINITIONS_ABOVE) ? args->line - CLI_DEFINITIONS_ABOVE : 0ULL;
        // each line above the cursor is a step of the walk up to the line of its key
        for (unsigned long long above = args->line + 1ULL; above > last; above -= 1ULL)
        {
            EMBED_CALL(definitions_words_read, DefinitionsCtx, .view = args->view, .line = above - 1ULL,
                       .words = &words);
            const int keyed =
                (words.count >= 2u) && EMBED_CALL(definitions_is, DefinitionsCtx, .text = words.word[0], .word = "key");
            const int paired = (words.count >= 2u) && (above - 1ULL == args->line) &&
                               EMBED_CALL(definitions_is, DefinitionsCtx, .text = words.word[0], .word = "pair");
            if (keyed || paired)
            {
                EMBED_CALL(definitions_name_put, DefinitionsCtx, .text = words.word[1], .text_out = key);
                return;
            }
        }
        return;
    }
    EMBED_CALL(definitions_words_read, DefinitionsCtx, .view = args->view, .line = args->line, .words = &words);
    if (klm)
    {
        if ((words.count >= 2u) && EMBED_CALL(definitions_is, DefinitionsCtx, .text = words.word[0], .word = "key"))
        {
            EMBED_CALL(definitions_name_put, DefinitionsCtx, .text = words.word[(words.count >= 3u) ? 2u : 1u],
                       .text_out = key);
        }
        else if ((words.count >= 2u) &&
                 (EMBED_CALL(definitions_is, DefinitionsCtx, .text = words.word[0], .word = "type") ||
                  EMBED_CALL(definitions_is, DefinitionsCtx, .text = words.word[0], .word = "breaks")))
        {
            EMBED_CALL(definitions_name_put, DefinitionsCtx, .text = words.word[1], .text_out = key);
            *args->mapped_out = 1;
        }
        return;
    }
    const unsigned long long first_length =
        (words.count >= 2u) ? cellul.len(&(CatenaFinitaCfg){.src = words.word[0], .cap = NAME_MAX_LEN}) : 0ULL;
    const int entry =
        (first_length != 0ULL) &&
        (cellul.span(&(CatenaFinitaCfg){.src = words.word[0], .cap = first_length, .other = DEFINITIONS_ENTRY_WORD}) ==
         first_length);
    EMBED_CALL(definitions_name_put, DefinitionsCtx, .text = entry ? words.word[1] : args->under, .text_out = key);
    *args->fallback_out = entry;
}

// a string member of a node of the bridge's tree, the empty text where it has none
EMBED_INLINE const char *definitions_text(const DefinitionsCtx *args)
{
    const char *const text =
        EMBED_CALL(json_tree_node_length.json_string, JsonTreeNodeLengthCfg, .json_read = &args->build->json,
                   .node = EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg, .json_read = &args->build->json,
                                      .object = args->node, .name = args->name),
                   .length_pointer = EMBED_NULL);
    return (text != EMBED_NULL) ? text : "";
}

// the `line` of a node of the bridge's tree, counted from 0, 0 where it has none
EMBED_INLINE unsigned long long definitions_line(const DefinitionsCtx *args)
{
    const Json *const json = &args->build->json;
    const unsigned int line = EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg, .json_read = json,
                                         .object = args->node, .name = "line");
    unsigned long long number = 0ULL;
    if (!EMBED_CALL(json_tree_node_type.json_is, JsonTreeNodeTypeCfg, .json_read = json, .node = line,
                    .type = CFG_JSON_NUMBER))
    {
        return 0ULL;
    }
    const JsonTreeJsonNode *const one = &json->node[line];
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

// the first item of a node of `type`, JSON_NONE where the node is of another type or has no items.
EMBED_INLINE unsigned int definitions_first(const DefinitionsCtx *args)
{
    return EMBED_CALL(json_tree_node_type.json_is, JsonTreeNodeTypeCfg, .json_read = &args->build->json,
                      .node = args->node, .type = args->kind)
               ? args->build->json.node[args->node].first
               : JSON_NONE;
}

// the member `name` of the node `node` of the bridge's tree
EMBED_INLINE unsigned int definitions_member(const DefinitionsCtx *args)
{
    return EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg, .json_read = &args->build->json,
                      .object = args->node, .name = args->name);
}

// The note `node`'s `word`, a space and its `rest`, with the spaces at the ends left off, into `text_out`. That has
// room for CLI_DEFINITIONS_TEXT bytes twice. The result is its bytes. A text that does not fit gives the room's whole
// count, which the row refuses
EMBED_INLINE unsigned long long definitions_note_text(const DefinitionsCtx *args)
{
    char text[CLI_DEFINITIONS_TEXT * 2u];
    VerbaLinea line = {text, EMBED_SIZEOF(text), 0ULL};
    mmgr_line_put(
        &line, EMBED_CALL(definitions_text, DefinitionsCtx, .build = args->build, .node = args->node, .name = "word"));
    mmgr_line_ch(&line, ' ');
    mmgr_line_put(
        &line, EMBED_CALL(definitions_text, DefinitionsCtx, .build = args->build, .node = args->node, .name = "rest"));
    if (!mmgr_line_ok(&line))
    {
        return EMBED_SIZEOF(text);
    }
    unsigned long long from = 0ULL;
    unsigned long long to = 0ULL;
    EMBED_CALL(text_size_from_u_64s.trim, TextSizeFromU64sCfg, .text = text, .size = line.at, .from_u64s = &from,
               .to_u64s = &to);
    memor.cpy(&(MemoriaCfg){.dst = args->text_out, .src = text + from, .bytes = to - from});
    return to - from;
}

// the row of the note `node` at `depth`, in the file at `path`
EMBED_INLINE void definitions_note_added(const DefinitionsCtx *args)
{
    char note_text[CLI_DEFINITIONS_TEXT * 2u];
    EMBED_CALL(definitions_row_added, DefinitionsCtx, .build = args->build, .kind = CLI_DEFINITIONS_NOTE,
               .depth = args->depth, .text = note_text,
               .text_length = EMBED_CALL(definitions_note_text, DefinitionsCtx, .build = args->build,
                                         .node = args->node, .text_out = note_text),
               .aside = "", .path = args->path,
               .line = EMBED_CALL(definitions_line, DefinitionsCtx, .build = args->build, .node = args->node));
}

// the verdict's word of the pair `node`, the empty text where the pair has none
EMBED_INLINE const char *definitions_verdict_word(const DefinitionsCtx *args)
{
    const unsigned int verdict =
        EMBED_CALL(definitions_member, DefinitionsCtx, .build = args->build, .node = args->node, .name = "verdict");
    return EMBED_CALL(json_tree_node_type.json_is, JsonTreeNodeTypeCfg, .json_read = &args->build->json,
                      .node = verdict, .type = CFG_JSON_OBJECT)
               ? EMBED_CALL(definitions_text, DefinitionsCtx, .build = args->build, .node = verdict, .name = "word")
               : "";
}

// The pairs of the key `node` counted, and those of an open and of a closed verdict, into `text_out` as the tally.
// That has room for CLI_DEFINITIONS_TEXT bytes. A key with no pairs has the empty text. The result is its bytes
EMBED_INLINE unsigned long long definitions_tally(const DefinitionsCtx *args)
{
    DefinitionsBuild *const build = args->build;
    unsigned long long pairs = 0ULL;
    unsigned long long open = 0ULL;
    unsigned long long closed = 0ULL;
    for (unsigned int pair = EMBED_CALL(definitions_first, DefinitionsCtx, .build = build,
                                        .node = EMBED_CALL(definitions_member, DefinitionsCtx, .build = build,
                                                           .node = args->node, .name = "pairs"),
                                        .kind = CFG_JSON_ARRAY);
         pair != JSON_NONE; pair = build->json.node[pair].next)
    {
        const char *const verdict = EMBED_CALL(definitions_verdict_word, DefinitionsCtx, .build = build, .node = pair);
        pairs += 1ULL;
        open += EMBED_CALL(definitions_is, DefinitionsCtx, .text = verdict, .word = "open") ? 1ULL : 0ULL;
        closed += EMBED_CALL(definitions_is, DefinitionsCtx, .text = verdict, .word = "closed") ? 1ULL : 0ULL;
    }
    if (pairs == 0ULL)
    {
        return 0ULL;
    }
    VerbaLinea tally = {args->text_out, CLI_DEFINITIONS_TEXT, 0ULL};
    command_line_message_put(&(MessageCfg){.id = "definitions.tally",
                                           .out = &tally,
                                           .number_names = (const char *const[]){"pairs", "open", "closed"},
                                           .numbers = (const unsigned long long[]){pairs, open, closed},
                                           .number_count = 3u});
    return mmgr_line_finish(&tally);
}

// The key's pairs, each with its verdict, and the notes of each under it. A key with no pairs has a quiet row that
// says so, at the key's line
EMBED_INLINE void definitions_pairs_read(const DefinitionsCtx *args)
{
    DefinitionsBuild *const build = args->build;
    const unsigned int pairs =
        EMBED_CALL(definitions_member, DefinitionsCtx, .build = build, .node = args->node, .name = "pairs");
    unsigned int count = 0u;
    for (unsigned int pair =
             EMBED_CALL(definitions_first, DefinitionsCtx, .build = build, .node = pairs, .kind = CFG_JSON_ARRAY);
         pair != JSON_NONE; pair = build->json.node[pair].next)
    {
        count += 1u;
        char text[CLI_DEFINITIONS_TEXT * 2u];
        VerbaLinea line = {text, EMBED_SIZEOF(text), 0ULL};
        mmgr_line_put(&line,
                      EMBED_CALL(definitions_text, DefinitionsCtx, .build = build, .node = pair, .name = "first"));
        mmgr_line_put(&line, " ~ ");
        mmgr_line_put(&line,
                      EMBED_CALL(definitions_text, DefinitionsCtx, .build = build, .node = pair, .name = "second"));
        const unsigned long long length = mmgr_line_ok(&line) ? line.at : EMBED_SIZEOF(text);
        // the verdict under the pair, the empty text where the pair has none
        const unsigned int verdict =
            EMBED_CALL(definitions_member, DefinitionsCtx, .build = build, .node = pair, .name = "verdict");
        char verdict_text[CLI_DEFINITIONS_TEXT * 2u];
        const unsigned long long verdict_length =
            EMBED_CALL(json_tree_node_type.json_is, JsonTreeNodeTypeCfg, .json_read = &build->json, .node = verdict,
                       .type = CFG_JSON_OBJECT)
                ? EMBED_CALL(definitions_note_text, DefinitionsCtx, .build = build, .node = verdict,
                             .text_out = verdict_text)
                : 0ULL;
        EMBED_CALL(definitions_row_added, DefinitionsCtx, .build = build, .kind = CLI_DEFINITIONS_PAIR, .depth = 1u,
                   .text = text, .text_length = length, .aside = verdict_text, .aside_length = verdict_length,
                   .path = args->path,
                   .line = EMBED_CALL(definitions_line, DefinitionsCtx, .build = build, .node = pair));
        const unsigned int notes =
            EMBED_CALL(definitions_member, DefinitionsCtx, .build = build, .node = pair, .name = "notes");
        for (unsigned int note =
                 EMBED_CALL(definitions_first, DefinitionsCtx, .build = build, .node = notes, .kind = CFG_JSON_ARRAY);
             note != JSON_NONE; note = build->json.node[note].next)
        {
            EMBED_CALL(definitions_note_added, DefinitionsCtx, .build = build, .node = note, .depth = 2u,
                       .path = args->path);
        }
    }
    if (count == 0u)
    {
        const char *const none = command_line_message("definitions.no-pairs");
        EMBED_CALL(definitions_row_added, DefinitionsCtx, .build = build, .kind = CLI_DEFINITIONS_NOTE, .depth = 1u,
                   .text = none,
                   .text_length = cellul.len(&(CatenaFinitaCfg){.src = none, .cap = CLI_DEFINITIONS_TEXT}), .aside = "",
                   .path = args->path,
                   .line = EMBED_CALL(definitions_line, DefinitionsCtx, .build = build, .node = args->node));
    }
}

// The name that each .klm gives the key `word`, under a head of its own where any is. The name shows its key after an
// arrow where the two differ. Under each name go its type and its breaks
EMBED_INLINE void definitions_maps_read(const DefinitionsCtx *args)
{
    DefinitionsBuild *const build = args->build;
    const unsigned int maps =
        EMBED_CALL(definitions_member, DefinitionsCtx, .build = build, .node = args->bridge, .name = "maps");
    int any = 0;
    for (unsigned int map =
             EMBED_CALL(definitions_first, DefinitionsCtx, .build = build, .node = maps, .kind = CFG_JSON_ARRAY);
         map != JSON_NONE; map = build->json.node[map].next)
    {
        const unsigned int names =
            EMBED_CALL(definitions_member, DefinitionsCtx, .build = build, .node = map, .name = "names");
        const char *const map_path =
            EMBED_CALL(definitions_text, DefinitionsCtx, .build = build, .node = map, .name = "path");
        for (unsigned int entry =
                 EMBED_CALL(definitions_first, DefinitionsCtx, .build = build, .node = names, .kind = CFG_JSON_OBJECT);
             entry != JSON_NONE; entry = build->json.node[entry].next)
        {
            const char *const named = build->json.text + build->json.node[entry].key;
            const char *const key =
                EMBED_CALL(definitions_text, DefinitionsCtx, .build = build, .node = entry, .name = "key");
            if (!EMBED_CALL(definitions_is, DefinitionsCtx, .text = key, .word = args->word) &&
                !EMBED_CALL(definitions_is, DefinitionsCtx, .text = named, .word = args->word))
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
            char aside[CLI_DEFINITIONS_TEXT * 2u];
            VerbaLinea line = {aside, EMBED_SIZEOF(aside), 0ULL};
            mmgr_line_put(&line, named);
            if ((key[0] != '\0') && !EMBED_CALL(definitions_is, DefinitionsCtx, .text = key, .word = named))
            {
                mmgr_line_put(&line, " \xE2\x86\x92 ");
                mmgr_line_put(&line, key);
            }
            EMBED_CALL(
                definitions_row_added, DefinitionsCtx, .build = build, .kind = CLI_DEFINITIONS_MAP, .depth = 1u,
                .text = language, .text_length = cellul.len(&(CatenaFinitaCfg){.src = language, .cap = POOL_BYTES}),
                .aside = aside, .aside_length = mmgr_line_ok(&line) ? line.at : EMBED_SIZEOF(aside), .path = map_path,
                .line = EMBED_CALL(definitions_line, DefinitionsCtx, .build = build, .node = entry));
            const unsigned int type =
                EMBED_CALL(definitions_member, DefinitionsCtx, .build = build, .node = entry, .name = "type");
            if (EMBED_CALL(json_tree_node_type.json_is, JsonTreeNodeTypeCfg, .json_read = &build->json, .node = type,
                           .type = CFG_JSON_OBJECT))
            {
                EMBED_CALL(definitions_note_added, DefinitionsCtx, .build = build, .node = type, .depth = 2u,
                           .path = map_path);
            }
            const unsigned int breaks =
                EMBED_CALL(definitions_member, DefinitionsCtx, .build = build, .node = entry, .name = "breaks");
            for (unsigned int broken = EMBED_CALL(definitions_first, DefinitionsCtx, .build = build, .node = breaks,
                                                  .kind = CFG_JSON_ARRAY);
                 broken != JSON_NONE; broken = build->json.node[broken].next)
            {
                EMBED_CALL(definitions_note_added, DefinitionsCtx, .build = build, .node = broken, .depth = 2u,
                           .path = map_path);
            }
        }
    }
}

// each ruleset's entries of the key `word`, each with its type, under a head of its own where any is
EMBED_INLINE void definitions_rulesets_read(const DefinitionsCtx *args)
{
    DefinitionsBuild *const build = args->build;
    const unsigned int rulesets =
        EMBED_CALL(definitions_member, DefinitionsCtx, .build = build, .node = args->bridge, .name = "rulesets");
    int any = 0;
    for (unsigned int ruleset =
             EMBED_CALL(definitions_first, DefinitionsCtx, .build = build, .node = rulesets, .kind = CFG_JSON_ARRAY);
         ruleset != JSON_NONE; ruleset = build->json.node[ruleset].next)
    {
        const char *const path =
            EMBED_CALL(definitions_text, DefinitionsCtx, .build = build, .node = ruleset, .name = "path");
        const unsigned long long length = cellul.len(&(CatenaFinitaCfg){.src = path, .cap = POOL_BYTES});
        const unsigned long long file =
            EMBED_CALL(text_at_size_classes.back_any, TextAtSizeClassesCfg, .text = path, .at = length, .set = "/");
        const unsigned int entries = EMBED_CALL(
            definitions_member, DefinitionsCtx, .build = build,
            .node = EMBED_CALL(definitions_member, DefinitionsCtx, .build = build, .node = ruleset, .name = "entries"),
            .name = args->word);
        for (unsigned int entry =
                 EMBED_CALL(definitions_first, DefinitionsCtx, .build = build, .node = entries, .kind = CFG_JSON_ARRAY);
             entry != JSON_NONE; entry = build->json.node[entry].next)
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
                       .aside_length = cellul.len(&(CatenaFinitaCfg){.src = type, .cap = POOL_BYTES}), .path = path,
                       .line = EMBED_CALL(definitions_line, DefinitionsCtx, .build = build, .node = entry));
        }
    }
}

// the head row of the path of Lstar.klq, the node `node`, which opens it at its top: the path
EMBED_INLINE const char *definitions_klq_head(const DefinitionsCtx *args)
{
    const char *const klq_path =
        EMBED_CALL(definitions_text, DefinitionsCtx, .build = args->build, .node = args->node, .name = "path");
    EMBED_CALL(definitions_row_added, DefinitionsCtx, .build = args->build, .kind = CLI_DEFINITIONS_HEAD,
               .text = klq_path, .text_length = cellul.len(&(CatenaFinitaCfg){.src = klq_path, .cap = POOL_BYTES}),
               .aside = "", .path = klq_path);
    return klq_path;
}

// the bridge's tree given back, with the build's tree empty again
EMBED_INLINE void definitions_tree_released(const DefinitionsCtx *args)
{
    DefinitionsBuild *const build = args->build;
    if (build->json.node != EMBED_NULL)
    {
        g_platform_guard->buf_release(build->json.node, mmgr_owner_of_buf(platform_pool_series(), build->json.node));
    }
    EMBED_CALL(json_tree_node_node.json_begin, JsonTreeNodeNodeCfg, .json = &build->json,
               .node_json_node_pointer = EMBED_NULL, .nodes_max = 0u, .text_out = EMBED_NULL, .text_max = 0ULL);
}

// The key of the name `word` in the map of the file at `path`, the empty text where the map does not name it
EMBED_INLINE const char *definitions_map_key(const DefinitionsCtx *args)
{
    DefinitionsBuild *const build = args->build;
    const unsigned int maps =
        EMBED_CALL(definitions_member, DefinitionsCtx, .build = build, .node = args->bridge, .name = "maps");
    for (unsigned int map =
             EMBED_CALL(definitions_first, DefinitionsCtx, .build = build, .node = maps, .kind = CFG_JSON_ARRAY);
         map != JSON_NONE; map = build->json.node[map].next)
    {
        if (EMBED_CALL(definitions_is, DefinitionsCtx,
                       .text =
                           EMBED_CALL(definitions_text, DefinitionsCtx, .build = build, .node = map, .name = "path"),
                       .word = args->path))
        {
            const unsigned int entry = EMBED_CALL(
                definitions_member, DefinitionsCtx, .build = build,
                .node = EMBED_CALL(definitions_member, DefinitionsCtx, .build = build, .node = map, .name = "names"),
                .name = args->word);
            return EMBED_CALL(definitions_text, DefinitionsCtx, .build = build, .node = entry, .name = "key");
        }
    }
    return "";
}

// The bridge's rows for the key `word`. Where `mapped` is 1, the word is a name of the map of the file at `path`, and
// its key stands in its place. Where the bridge holds no such key, the word `under` stands in its place where it is not
// empty. The bridge's tree goes in a cell of its own, given back before the call returns
EMBED_INLINE void definitions_bridge_read(const DefinitionsCtx *args)
{
    DefinitionsBuild *const build = args->build;
    if (args->word[0] == '\0')
    {
        return;
    }
    const unsigned int bridge = EMBED_CALL(cli_bridge.read, CliBridgeCfg, .json = &build->json, .root = args->root);
    const unsigned int klq =
        EMBED_CALL(definitions_member, DefinitionsCtx, .build = build, .node = bridge, .name = "klq");
    const unsigned int keys =
        EMBED_CALL(definitions_member, DefinitionsCtx, .build = build, .node = klq, .name = "keys");
    const char *word = args->word;
    if (args->mapped)
    {
        const char *const mapped = EMBED_CALL(definitions_map_key, DefinitionsCtx, .build = build, .bridge = bridge,
                                              .path = args->path, .word = word);
        word = (mapped[0] != '\0') ? mapped : word;
    }
    unsigned int key = EMBED_CALL(definitions_member, DefinitionsCtx, .build = build, .node = keys, .name = word);
    const int held = EMBED_CALL(json_tree_node_type.json_is, JsonTreeNodeTypeCfg, .json_read = &build->json,
                                .node = key, .type = CFG_JSON_OBJECT);
    if (!held && (args->under != EMBED_NULL) && (args->under[0] != '\0'))
    {
        word = args->under;
        key = EMBED_CALL(definitions_member, DefinitionsCtx, .build = build, .node = keys, .name = word);
    }
    if (EMBED_CALL(json_tree_node_type.json_is, JsonTreeNodeTypeCfg, .json_read = &build->json, .node = key,
                   .type = CFG_JSON_OBJECT))
    {
        const char *const klq_path = EMBED_CALL(definitions_klq_head, DefinitionsCtx, .build = build, .node = klq);
        EMBED_CALL(definitions_row_added, DefinitionsCtx, .build = build, .kind = CLI_DEFINITIONS_KEY, .text = word,
                   .text_length = cellul.len(&(CatenaFinitaCfg){.src = word, .cap = NAME_MAX_LEN}), .aside = "",
                   .path = klq_path, .line = EMBED_CALL(definitions_line, DefinitionsCtx, .build = build, .node = key));
        EMBED_CALL(definitions_pairs_read, DefinitionsCtx, .build = build, .node = key, .path = klq_path);
        EMBED_CALL(definitions_maps_read, DefinitionsCtx, .build = build, .bridge = bridge, .word = word);
        EMBED_CALL(definitions_rulesets_read, DefinitionsCtx, .build = build, .bridge = bridge, .word = word);
    }
    EMBED_CALL(definitions_tree_released, DefinitionsCtx, .build = build);
}

// The keys of the bridge whose names hold the search's text `query`, case folded, in Lstar.klq's order. A head of
// Lstar.klq's path comes first, and each key has its tally. The bridge's tree goes in a cell of its own, given back
// before the call returns
EMBED_INLINE void definitions_listed_read(const DefinitionsCtx *args)
{
    DefinitionsBuild *const build = args->build;
    const unsigned int bridge = EMBED_CALL(cli_bridge.read, CliBridgeCfg, .json = &build->json, .root = args->root);
    const unsigned int klq =
        EMBED_CALL(definitions_member, DefinitionsCtx, .build = build, .node = bridge, .name = "klq");
    const unsigned int keys =
        EMBED_CALL(definitions_member, DefinitionsCtx, .build = build, .node = klq, .name = "keys");
    const unsigned int first =
        EMBED_CALL(definitions_first, DefinitionsCtx, .build = build, .node = keys, .kind = CFG_JSON_OBJECT);
    const char *const klq_path =
        (first != JSON_NONE) ? EMBED_CALL(definitions_klq_head, DefinitionsCtx, .build = build, .node = klq) : "";
    for (unsigned int key = first; key != JSON_NONE; key = build->json.node[key].next)
    {
        const char *const name = build->json.text + build->json.node[key].key;
        if (!cellul.has(&(CatenaFinitaCfg){.src = name,
                                           .cap = POOL_BYTES,
                                           .other = args->query,
                                           .other_cap = PLATFORM_TEXT_TO_TERMINATOR,
                                           .ci = 1}))
        {
            continue;
        }
        char tally[CLI_DEFINITIONS_TEXT];
        EMBED_CALL(definitions_row_added, DefinitionsCtx, .build = build, .kind = CLI_DEFINITIONS_LISTED, .depth = 1u,
                   .text = name, .text_length = cellul.len(&(CatenaFinitaCfg){.src = name, .cap = POOL_BYTES}),
                   .aside = tally,
                   .aside_length =
                       EMBED_CALL(definitions_tally, DefinitionsCtx, .build = build, .node = key, .text_out = tally),
                   .path = klq_path, .line = EMBED_CALL(definitions_line, DefinitionsCtx, .build = build, .node = key));
    }
    EMBED_CALL(definitions_tree_released, DefinitionsCtx, .build = build);
}

// the kept rows let go, none kept, for no path and no key
EMBED_INLINE void definitions_released(const DefinitionsCtx *args)
{
    (void)args;
    if (s_definitions_cell != EMBED_NULL)
    {
        (void)g_platform_guard->movable_buf_release(s_definitions_cell, g_editor_owner);
    }
    s_definitions_cell = EMBED_NULL;
    s_definitions_count = 0u;
    s_definitions_path[0] = '\0';
    s_definitions_word[0] = '\0';
    s_definitions_under[0] = '\0';
    s_definitions_mapped = 0;
    s_definitions_fallback = 0;
}

// The build's rows kept in a movable cell sized to them. A refused build keeps one row of the refusal and its reason
EMBED_INLINE void definitions_published(const DefinitionsCtx *args)
{
    DefinitionsBuild *const build = args->build;
    if (build->refused)
    {
        build->row[0] = (CliDefinitionsRow){.kind = CLI_DEFINITIONS_REFUSED};
        memor.cpy(&(MemoriaCfg){.dst = build->row[0].text, .src = build->why, .bytes = EMBED_SIZEOF(build->why)});
        build->count = 1u;
    }
    if (build->count == 0u)
    {
        return;
    }
    const embed_word bytes = (embed_word)build->count * EMBED_SIZEOF(CliDefinitionsRow);
    s_definitions_cell = g_platform_guard->movable_buf_alloc(bytes, g_editor_owner);
    if (s_definitions_cell == EMBED_NULL)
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
    VerbaLinea why = {row.text, EMBED_SIZEOF(row.text), 0ULL};
    command_line_message_put(&(MessageCfg){.id = "definitions.not-enough-memory", .out = &why});
    (void)mmgr_line_finish(&why);
    s_definitions_cell = g_platform_guard->movable_buf_alloc(EMBED_SIZEOF(row), g_editor_owner);
    if (s_definitions_cell == EMBED_NULL)
    {
        return;
    }
    (void)g_platform_guard->movable_buf_write(
        &(CarcerMovableCfg){.cell = s_definitions_cell, .offset = 0u, .src = &row, .bytes = EMBED_SIZEOF(row)});
    s_definitions_count = 1u;
}

// Whether the rows are the rows of the path `path` and the key `word`, as `mapped` and `fallback` say. Where the word
// under the cursor stands for the key, the word `under` must also be the same
EMBED_INLINE int definitions_kept(const DefinitionsCtx *args)
{
    return (s_definitions_path[0] != '\0') &&
           cellul.eq(&(CatenaFinitaCfg){.src = s_definitions_path, .other = args->path, .cap = PATH_MAX_LEN}) &&
           EMBED_CALL(definitions_is, DefinitionsCtx, .text = s_definitions_word, .word = args->word) &&
           (s_definitions_mapped == args->mapped) && (s_definitions_fallback == args->fallback) &&
           (!s_definitions_fallback ||
            EMBED_CALL(definitions_is, DefinitionsCtx, .text = s_definitions_under, .word = args->under));
}

// The rows built for the key `word` of the file at `path`, or for the search's text `query` where it is not empty. The
// word `under` stands for the key where the bridge does not hold it, and EMBED_NULL gives no such word
EMBED_INLINE void definitions_built(const DefinitionsCtx *args)
{
    DefinitionsBuild *const build = g_platform_guard->temporary_buf_alloc(EMBED_SIZEOF(*build), g_editor_owner);
    if (build == EMBED_NULL)
    {
        EMBED_CALL(definitions_memory_refused, DefinitionsCtx, .build = EMBED_NULL);
        return;
    }
    build->count = 0u;
    build->refused = 0;
    build->why[0] = '\0';
    EMBED_CALL(json_tree_node_node.json_begin, JsonTreeNodeNodeCfg, .json = &build->json,
               .node_json_node_pointer = EMBED_NULL, .nodes_max = 0u, .text_out = EMBED_NULL, .text_max = 0ULL);
    if (args->query[0] != '\0')
    {
        EMBED_CALL(definitions_listed_read, DefinitionsCtx, .build = build, .query = args->query, .root = args->root);
    }
    else
    {
        EMBED_CALL(definitions_type_read, DefinitionsCtx, .build = build, .path = args->path, .root = args->root);
        EMBED_CALL(definitions_bridge_read, DefinitionsCtx, .build = build, .path = args->path, .word = args->word,
                   .under = args->under, .mapped = args->mapped, .root = args->root);
    }
    EMBED_CALL(definitions_published, DefinitionsCtx, .build = build);
    g_platform_guard->buf_release(build, g_editor_owner);
}

int cli_definitions_read(const CliDefinitionsCfg *args)
{
    char under[NAME_MAX_LEN];
    under[0] = '\0';
    Position cursor = {0ULL, 0ULL};
    if ((args->key == EMBED_NULL) || (args->path == EMBED_NULL) ||
        !view_cursor(&(ViewCursorCfg){.key = args->key, .cursor = &cursor, .anchor = EMBED_NULL}))
    {
        const int had = s_definitions_count != 0u;
        EMBED_CALL(definitions_released, DefinitionsCtx, .build = EMBED_NULL);
        return had;
    }
    unsigned long long from = 0ULL;
    unsigned long long to = 0ULL;
    if (!EMBED_CALL(editor_view_line.word_at, ViewLineCfg, .key = args->key, .line_value = cursor.line,
                    .col_value = cursor.col, .from = &from, .to = &to, .word_text = under,
                    .capacity = EMBED_SIZEOF(under)))
    {
        under[0] = '\0';
    }
    const unsigned long long path_length = cellul.len(&(CatenaFinitaCfg){.src = args->path, .cap = PATH_MAX_LEN});
    const int again = args->again || s_definitions_stale;
    // the place is as the last read found it: the same path, line and word
    if (!again && (s_definitions_path[0] != '\0') && (cursor.line == s_definitions_line) &&
        cellul.eq(&(CatenaFinitaCfg){.src = s_definitions_path, .other = args->path, .cap = PATH_MAX_LEN}) &&
        EMBED_CALL(definitions_is, DefinitionsCtx, .text = s_definitions_under, .word = under))
    {
        return 0;
    }
    char key[NAME_MAX_LEN];
    int mapped = 0;
    int fallback = 0;
    EMBED_CALL(definitions_key_find, DefinitionsCtx, .view = args->key, .path = args->path, .line = cursor.line,
               .under = under, .text_out = key, .mapped_out = &mapped, .fallback_out = &fallback);
    const int kept = !again && EMBED_CALL(definitions_kept, DefinitionsCtx, .path = args->path, .word = key,
                                          .mapped = mapped, .fallback = fallback, .under = under);
    s_definitions_line = cursor.line;
    EMBED_CALL(definitions_name_put, DefinitionsCtx, .text = under, .text_out = s_definitions_under);
    if (kept)
    {
        return 0;
    }
    char query[CLI_DEFINITIONS_QUERY];
    (void)EMBED_CALL(text_typed.copy, TypedCfg, .typed_read = &s_definitions_query, .dst = query,
                     .capacity = EMBED_SIZEOF(query));
    EMBED_CALL(definitions_released, DefinitionsCtx, .build = EMBED_NULL);
    s_definitions_stale = 0;
    if (path_length >= EMBED_SIZEOF(s_definitions_path))
    {
        return 1;
    }
    memor.cpy(&(MemoriaCfg){.dst = s_definitions_path, .src = args->path, .bytes = path_length + 1ULL});
    EMBED_CALL(definitions_name_put, DefinitionsCtx, .text = key, .text_out = s_definitions_word);
    EMBED_CALL(definitions_name_put, DefinitionsCtx, .text = under, .text_out = s_definitions_under);
    s_definitions_line = cursor.line;
    s_definitions_mapped = mapped;
    s_definitions_fallback = fallback;
    EMBED_CALL(definitions_built, DefinitionsCtx, .path = args->path, .word = key,
               .under = fallback ? under : EMBED_NULL, .mapped = mapped, .query = query, .root = args->root);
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
                                   .offset = (embed_word)args->at * EMBED_SIZEOF(CliDefinitionsRow),
                                   .dst = args->row,
                                   .bytes = EMBED_SIZEOF(CliDefinitionsRow)}) != 0;
}

const char *cli_definitions_word(const CliDefinitionsCfg *args)
{
    (void)args;
    return s_definitions_word;
}

void cli_definitions_type(const CliDefinitionsCfg *args)
{
    EMBED_CALL(text_typed.put, TypedCfg, .typed = &s_definitions_query, .text = args->text, .size = args->length,
               .max = CLI_DEFINITIONS_QUERY, .owner = g_editor_owner);
    s_definitions_stale = 1;
}

void cli_definitions_erase(const CliDefinitionsCfg *args)
{
    (void)args;
    EMBED_CALL(text_typed.erase, TypedCfg, .typed = &s_definitions_query, .owner = g_editor_owner);
    s_definitions_stale = 1;
}

void cli_definitions_clear(const CliDefinitionsCfg *args)
{
    (void)args;
    EMBED_CALL(text_typed.release, TypedCfg, .typed = &s_definitions_query, .owner = g_editor_owner);
    s_definitions_stale = 1;
}

unsigned long long cli_definitions_query(const CliDefinitionsCfg *args)
{
    return EMBED_CALL(text_typed.copy, TypedCfg, .typed_read = &s_definitions_query, .dst = args->text_out,
                      .capacity = CLI_DEFINITIONS_QUERY);
}
