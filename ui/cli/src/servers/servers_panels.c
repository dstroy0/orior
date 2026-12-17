// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// servers_panels.c: the panels over the editor and the language server of the shown view, on the window's thread. The
// hover rests on the pointer's cell, the tree first and the server after. The completion ranks the file's words at once
// and the server's items after. The signature waits on a bracket or a comma, the tree's first and the server's over it.
// Where each panel is on the screen is the window's. These carry what each panel shows
//
// This file holds the hover and the rank of the completion's items. servers_panels_serve.c holds the rest of
// the panels.
#include "servers_panels_internal.h"

Panels g_cli_servers_panels;

// A hover ask on its way to a worker: the ask it answers, the word, and the view's key. Then the file's tree path and
// the word's place in the text.
typedef struct
{
    unsigned long long ask;
    char word[CLI_PANELS_WORD];
    char key[CLI_NAME_MAX_LEN];
    char path[CLI_PATH_MAX_LEN];
    unsigned long long line;
    unsigned long long from;
    unsigned long long to;
} PanelsHoverJob;

// A hover answer for the view thread: the ask it answers, the word's place, and the bytes of Markdown after this head.
// Then whether the tree's walk still ran as the ask found no declaration.
typedef struct
{
    unsigned long long ask;
    unsigned long long line;
    unsigned long long from;
    unsigned long long to;
    unsigned long long length;
    int reading;
} PanelsHoverLanded;

// The hover answers on their way from the workers to the view thread: a ticket ring of movable cells, each an answer.
// The workers take tickets and push, and the view thread pops in order. The ring's turnstiles, and its entries in the
// hover's part of the rings block. On the view thread only: the next ticket to pop. The view thread pops each ticket in
// turn, and thus a worker pushes each ticket that it takes. A worker that finds no free entry sleeps on the wake until
// the view thread lets an entry go
static EmbedTurnstiles s_hover_turnstiles;
static EmbedTicketRing s_hover_ring;
static embed_atomic_u32 s_hover_ticket;
static CliWake s_hover_wake = CLI_WAKE_INIT;
static embed_u32 s_hover_taken;
static int s_hover_ring_positioned;

// On the view thread: the hover answers' ring put over its part of the rings block, once. That comes before the first
// take or the first ask, with no answer on it.
void panels_hover_ring_positioned(void)
{
    if (s_hover_ring_positioned)
    {
        return;
    }
    memor.set(&(MemoriaCfg){.dst = &s_hover_turnstiles, .val = 0, .bytes = sizeof(s_hover_turnstiles)});
    EmbedTicketRingSlot *const slots =
        (EmbedTicketRingSlot *)(void *)EMBED_CALL(cli_rings.part, CliRingsPartCfg, .part = CLI_RINGS_HOVER_ANSWERS);
    memor.set(&(MemoriaCfg){.dst = slots, .val = 0, .bytes = CLI_PANELS_HOVER_RING_BYTES});
    EMBED_CALL(embed_ticket_ring_begin, EmbedTicketRingBeginCfg, &s_hover_ring, slots, CLI_PANELS_HOVER_RING_SHIFT);
    EMBED_CALL(embed_atomic_u32_table.store, EmbedAtomicU32StoreCfg, .word = &s_hover_ticket, .value = 0u);
    s_hover_taken = 0u;
    s_hover_ring_positioned = 1;
}

// the max lines above the pointer's a parameter or a local is sought in, and the lines read at once
#define CLI_PANELS_LOCAL_LINES 512ULL
#define CLI_PANELS_LOCAL_CHUNK 64ULL

// the column, in UTF-16 units, where `word` first stands in `size` bytes of `text`, 0 where it does not
EMBED_INLINE unsigned long long panels_word_col(const PanelsCtx *args)
{
    const unsigned long long length = cellul.len(&(CatenaFinitaCfg){.src = args->word, .cap = CLI_PANELS_WORD});
    // A declaration has a name with bytes: a definition refuses an empty name, and a word has a byte at the least.
    // Thus the length is never 0
    for (unsigned long long at = 0ULL;
         (length != 0ULL) && (at + length <= args->size); // GCOVR_EXCL_BR_WITHOUT_HIT: 1/2
         at += 1ULL)
    {
        if (memor.cmp(&(MemoriaCfg){.src = args->text + at, .other = args->word, .bytes = (embed_word)length}) == 0)
        {
            return EMBED_CALL(cli_text_size_byte.units, CliTextSizeByteCfg, .text = args->text, .size = at);
        }
    }
    return 0ULL;
}

// the first declaration found kept as the one Go to Definition goes to: its file, its line and the word's column on
// the line `text`, `size` bytes
EMBED_INLINE void panels_defined(const PanelsCtx *args)
{
    if (args->hover_ask->defined_found)
    {
        return;
    }
    VerbaLinea defined = {args->hover_ask->defined, sizeof(args->hover_ask->defined), 0ULL};
    mmgr_line_put(&defined, args->path);
    args->hover_ask->defined_found = mmgr_line_finish(&defined) != 0ULL;
    args->hover_ask->defined_line = args->line;
    args->hover_ask->defined_col = EMBED_CALL(panels_word_col, PanelsCtx, .text = args->text, .size = args->size,
                                              .word = args->hover_ask->word_text);
}

// the key of the view displayed, else NULL
const char *panels_viewed_key(const PanelsCtx *args)
{
    (void)args;
    const int displayed = cli_view_displayed();
    // a view's place is not negative past the test; the call copies the key into the panels' own buffer
    static char s_viewed_key[CLI_NAME_MAX_LEN];
    return ((displayed >= 0) && cli_view_key(&(CliViewAtCfg){.at = (unsigned int)displayed, .key_out = s_viewed_key}))
               ? s_viewed_key
               : NULL;
}

// a byte a word holds
int panels_word_byte(const PanelsCtx *args)
{
    const unsigned char value = (unsigned char)args->text[0];
    // Explicit cast reads the byte as its code point
    return ascii.in(&(AsciiCfg){.type = MMGR_ASCII_ALPHA, .byte = (embed_u8)value}) ||
           (ascii.in(&(AsciiCfg){.type = MMGR_ASCII_NUM, .byte = (embed_u8)value})) || (value == '_') ||
           (value == '$') || (value >= 0x80u);
}

// the hover gone, and its timer to go with it
void panels_hover_hide(const PanelsCtx *args)
{
    (void)args;
    g_cli_servers_panels.hover_displayed = 0;
    g_cli_servers_panels.hover_length = 0ULL;
    g_cli_servers_panels.hover_hide_ms = 0ULL;
    g_cli_servers_panels.hover_take_ms = 0ULL;
}

// the list closed, and nothing forced open; its cell is for the next
void panels_completion_close(const PanelsCtx *args)
{
    (void)args;
    g_cli_servers_panels.completion_forced = 0;
    g_cli_servers_panels.completion_open = 0;
}

// the signature gone, a wait for one with it
void panels_signature_hide(const PanelsCtx *args)
{
    (void)args;
    g_cli_servers_panels.signature_displayed = 0;
    g_cli_servers_panels.signature_due_ms = 0ULL;
}

void cli_servers_panels_hide(void)
{
    EMBED_CALL(panels_hover_hide, PanelsCtx, .at = 0u);
    EMBED_CALL(panels_completion_close, PanelsCtx, .at = 0u);
    EMBED_CALL(panels_signature_hide, PanelsCtx, .at = 0u);
    g_cli_servers_panels.hover_due_ms = 0ULL;
    g_cli_servers_panels.hover_ask += 1ULL;
    g_cli_servers_panels.completion_wanted = 0;
}

// whether the pointer is on the hover's word, a unit either side
EMBED_INLINE int panels_pointer_on_word(const PanelsCtx *args)
{
    (void)args;
    const char *const key = EMBED_CALL(panels_viewed_key, PanelsCtx, .at = 0u);
    unsigned long long line = 0ULL;
    unsigned long long col = 0ULL;
    // The pointer is in the text only where a view was shown as it moved, and the view thread alone changes the view.
    // Thus a pointer in the text finds a key
    return g_cli_servers_panels.pointer_in_text && g_cli_servers_panels.hover_displayed &&
           (key != NULL) && // GCOVR_EXCL_BR_WITHOUT_HIT: 1/2
           EMBED_CALL(cli_view_row.position_at, CliViewRowCfg, .key = key, .row = g_cli_servers_panels.pointer_row,
                      .column = g_cli_servers_panels.pointer_column, .line = &line, .col = &col) &&
           (line == g_cli_servers_panels.hover_line) && ((col + 1ULL) >= g_cli_servers_panels.hover_from) &&
           (col <= g_cli_servers_panels.hover_to);
}

void cli_servers_panels_pointer(const CliServersPanelsPointerCfg *args)
{
    const unsigned long long now_ms = cli_clock_milliseconds();
    const int in_text = args->in_text && (EMBED_CALL(panels_viewed_key, PanelsCtx, .at = 0u) != NULL);
    const int moved = !g_cli_servers_panels.pointer_in_text || (args->row != g_cli_servers_panels.pointer_row) ||
                      (args->column != g_cli_servers_panels.pointer_column);
    if (in_text)
    {
        if (moved)
        {
            g_cli_servers_panels.hover_due_ms = now_ms + CLI_PANELS_HOVER_REST_MS;
        }
        else
        {
            g_cli_servers_panels.hover_due_ms = g_cli_servers_panels.hover_due_ms;
        }
    }
    else
    {
        g_cli_servers_panels.hover_due_ms = 0ULL;
    }
    g_cli_servers_panels.hover_ask += (moved || !in_text) ? 1ULL : 0ULL;
    g_cli_servers_panels.pointer_in_text = in_text;
    g_cli_servers_panels.pointer_row = in_text ? args->row : g_cli_servers_panels.pointer_row;
    g_cli_servers_panels.pointer_column = in_text ? args->column : g_cli_servers_panels.pointer_column;
    if (!g_cli_servers_panels.hover_displayed)
    {
        return;
    }
    if (args->on_hover || EMBED_CALL(panels_pointer_on_word, PanelsCtx, .at = 0u))
    {
        g_cli_servers_panels.hover_hide_ms = 0ULL;
    }
    else if (g_cli_servers_panels.hover_hide_ms == 0ULL)
    {
        g_cli_servers_panels.hover_hide_ms = now_ms + CLI_PANELS_HOVER_LINGER_MS;
    }
}

// a declaration of the hover's word written: its own line `text` as code, then its `type` and place, `path` and `line`
EMBED_INLINE void panels_declaration_write(const PanelsCtx *args)
{
    if (args->text[0] != '\0')
    {
        mmgr_line_put(args->out, "```\n");
        mmgr_line_put(args->out, args->text);
        mmgr_line_put(args->out, "\n```\n\n");
    }
    mmgr_line_put(args->out, args->type);
    mmgr_line_put(args->out, " `");
    mmgr_line_put(args->out, args->path);
    mmgr_line_ch(args->out, ':');
    mmgr_line_decimal(args->out, args->line + 1ULL, 1u);
    mmgr_line_ch(args->out, '`');
}

// The hover's word as a parameter or a local of the function the pointer is in, off the runs the walk saved. The call
// reads the lines above the pointer's upward, to the line the grammar marks identifier.declaration.function. It reads
// that line's own parameters too. The topmost run named identifier.parameter or identifier.local with the word as its
// text is the declaration. The walk gives every later use of a declared name the same name.
//
// The call writes the declaration's line as the tree writes its lines, with its type and place. 1, or 0 where it finds
// none
EMBED_INLINE int panels_hover_local_run(const PanelsCtx *args)
{
    PanelsHoverAsk *const ask = args->hover_ask;
    if (EMBED_CALL(cli_document_names.count, CliDocumentNamesCfg, .key = ask->key) == 0u)
    {
        return 0;
    }
    const unsigned int parameter =
        EMBED_CALL(cli_document_names.place, CliDocumentNamesCfg, .key = ask->key, .text = "identifier.parameter");
    const unsigned int local =
        EMBED_CALL(cli_document_names.place, CliDocumentNamesCfg, .key = ask->key, .text = "identifier.local");
    const unsigned int head = EMBED_CALL(cli_document_names.place, CliDocumentNamesCfg, .key = ask->key,
                                         .text = "identifier.declaration.function");
    const unsigned long long low = (ask->line > CLI_PANELS_LOCAL_LINES) ? (ask->line - CLI_PANELS_LOCAL_LINES) : 0ULL;
    unsigned long long end = ask->line + 1ULL;
    unsigned long long found_line = 0ULL;
    const char *type = NULL;
    int ended = 0;
    while (!ended && (end > low))
    {
        const unsigned long long first = ((end - low) > CLI_PANELS_LOCAL_CHUNK) ? (end - CLI_PANELS_LOCAL_CHUNK) : low;
        unsigned long long number[CLI_PANELS_LOCAL_CHUNK];
        const unsigned long long count = end - first;
        for (unsigned long long at = 0ULL; at < count; at += 1ULL)
        {
            number[at] = first + at;
        }
        if (!EMBED_CALL(cli_document_runs.runs_walk, CliDocumentRunsCfg, .key = ask->key, .number = number,
                        .count = count, .mirrored = 0))
        {
            break;
        }
        for (unsigned long long at = count; (at > 0ULL) && !ended; at -= 1ULL)
        {
            const unsigned long long line = first + at - 1ULL;
            const unsigned int runs = EMBED_CALL(cli_document_line_run_table.count, CliDocumentLineRunCfg,
                                                 .key = ask->key, .line = line, .mirrored = 0);
            unsigned long long units_count = 0ULL;
            (void)EMBED_CALL(cli_document_line.line_units, CliDocumentLineUnitsCfg, .key = ask->key, .line = line,
                             .count = &units_count);
            for (unsigned int run = 0u; run < runs; run += 1u)
            {
                unsigned int name = 0u;
                unsigned int bounds[2] = {0u, 0u};
                (void)EMBED_CALL(cli_document_line_run_table.read, CliDocumentLineRunCfg, .key = ask->key, .line = line,
                                 .mirrored = 0, .run = run, .column = &bounds[0], .name = &name);
                ended = ended || ((name == head) && (line < ask->line));
                const int is_parameter = name == parameter;
                if (!is_parameter && (name != local))
                {
                    continue;
                }
                if ((run + 1u) < runs)
                {
                    (void)EMBED_CALL(cli_document_line_run_table.read, CliDocumentLineRunCfg, .key = ask->key,
                                     .line = line, .mirrored = 0, .run = run + 1u, .column = &bounds[1]);
                }
                const unsigned long long from = bounds[0];
                const unsigned long long to = ((run + 1u) < runs) ? bounds[1] : units_count;
                // a run longer than the word's bytes is not the word, as each unit is a byte of it at the least
                if ((to > units_count) || (from >= to) || ((to - from) >= CLI_PANELS_WORD))
                {
                    continue;
                }
                // the run's units read into this call's own array, from the run's first unit on
                unsigned short units[CLI_PANELS_WORD];
                unsigned long long whole = 0ULL;
                (void)EMBED_CALL(cli_document_line.line_units, CliDocumentLineUnitsCfg, .key = ask->key, .line = line,
                                 .count = &whole, .dst = units, .capacity = to - from, .from = from);
                char text[CLI_PANELS_WORD];
                VerbaLinea out = {text, sizeof(text), 0ULL};
                EMBED_CALL(cli_document_units_count.units_utf8, CliDocumentUnitsCountCfg, .out = &out, .units = units,
                           .count = to - from);
                if ((mmgr_line_finish(&out) != 0ULL) &&
                    cellul.eq(&(CatenaFinitaCfg){.src = text, .other = ask->word_text, .cap = sizeof(text)}))
                {
                    type = is_parameter ? "parameter" : "local";
                    found_line = line;
                }
            }
        }
        end = first;
    }
    if (type == NULL)
    {
        return 0;
    }
    char line_text[CLI_PANELS_LINE_MAX];
    VerbaLinea read = {line_text, sizeof(line_text), 0ULL};
    if (!EMBED_CALL(cli_document_key.lines_read, CliDocumentKeyCfg, .key = ask->key, .first = found_line,
                    .last = found_line, .state = NULL, .capacity = 0ULL, .out = &read))
    {
        return 0;
    }
    const unsigned long long size = read.at;
    const unsigned long long start = EMBED_CALL(cli_text_at_size_classes.end_any, CliTextAtSizeClassesCfg,
                                                .text = line_text, .at = 0ULL, .size = size, .set = " \t");
    EMBED_CALL(panels_defined, PanelsCtx, .hover_ask = ask, .path = ask->path, .line = found_line, .text = line_text,
               .size = size);
    // the Markdown written into the asker's line, where it gives one; a line it does not hold goes back to as it was
    VerbaLinea *const out = ask->out;
    const size_t begun = (out != NULL) ? out->at : 0u;
    if (out != NULL)
    {
        mmgr_line_put(out, "```\n");
        mmgr_line_put_n(out, line_text + start, size - start);
        mmgr_line_put(out, "\n```\n\n");
        EMBED_CALL(panels_declaration_write, PanelsCtx, .text = "", .type = type, .path = ask->path, .line = found_line,
                   .out = out);
    }
    // A hover's line holds CLI_PANELS_HOVER_MAX bytes, and a declaration's line and place fit in far fewer. Thus the
    // Markdown always fits
    if ((out != NULL) && !mmgr_line_ok(out)) // GCOVR_EXCL_BR_WITHOUT_HIT: 1/4
    {                                        // GCOVR_EXCL_START
        out->at = begun;
        return 0;
    } // GCOVR_EXCL_STOP
    ask->length = (out != NULL) ? (out->at - begun) : 0ULL;
    return 1;
}

// A hover's read of the tree's declarations: the ask, the hovered file's language, and whether the tree knows it. Then
// the line the Markdown goes after, and how many parts it wrote
typedef struct
{
    PanelsHoverAsk *ask;
    char wanted[CLI_NAME_MAX_LEN];
    int known;
    VerbaLinea *out;
    unsigned int parts;
} PanelsHoverFound;

// one declaration the tree finds, where its name is the word and its file opens in the hovered file's language. The
// call keeps its line as the definition and writes it into the asker's line as Markdown
static void panels_hover_found(const CliEachFoundCfg *args)
{
    PanelsHoverFound *const found = (PanelsHoverFound *)args->context;
    PanelsHoverAsk *const ask = found->ask;
    if (found->parts >= CLI_PANELS_HOVER_DECLARATIONS)
    {
        return;
    }
    char id[CLI_NAME_MAX_LEN];
    const int same =
        !found->known || (EMBED_CALL(cli_plugins_languages_path.language_for, CliPluginsLanguagesPathCfg,
                                     .path = args->path, .id_out = id) &&
                          cellul.eq(&(CatenaFinitaCfg){.src = id, .other = found->wanted, .cap = sizeof(id)}));
    if (!same || (args->name_length >= CLI_PANELS_WORD) ||
        !cellul.eq(&(CatenaFinitaCfg){.src = args->name, .other = ask->word_text, .cap = CLI_PANELS_WORD}))
    {
        return;
    }
    // the declaration's own line cut to the hover's max
    char text[CLI_PANELS_LINE_MAX];
    const unsigned long long text_length =
        (args->text_length < (sizeof(text) - 1ULL)) ? args->text_length : (sizeof(text) - 1ULL);
    memor.cpy(&(MemoriaCfg){.dst = text, .src = args->text, .bytes = text_length});
    text[text_length] = '\0';
    EMBED_CALL(panels_defined, PanelsCtx, .hover_ask = ask, .path = args->path, .line = args->line, .text = text,
               .size = text_length);
    if (found->out != NULL)
    {
        mmgr_line_put(found->out, (found->parts > 0u) ? CLI_PANELS_HOVER_BETWEEN : "");
        EMBED_CALL(panels_declaration_write, PanelsCtx, .text = text, .type = args->type, .path = args->path,
                   .line = args->line, .out = found->out);
    }
    found->parts += 1u;
}

// the tree's declarations of the word as Markdown in a cell sized to them. Only files that open in the hovered file's
// language plugin give declarations
static void panels_hover_tree_run(void *context)
{
    PanelsHoverAsk *const ask = (PanelsHoverAsk *)context;
    if (EMBED_CALL(panels_hover_local_run, PanelsCtx, .hover_ask = ask))
    {
        return;
    }
    // In the remote mode the far imp walks its own tree, and the declarations come from it
    const int remote = cli_command_line_remote();
    if (!remote)
    {
        EMBED_CALL(cli_symbols_root.tree_walk, CliSymbolsRootCfg, .root = ask->root);
    }
    PanelsHoverFound found = {ask, {0}, 0, ask->out, 0u};
    found.known = EMBED_CALL(cli_plugins_languages_path.language_for, CliPluginsLanguagesPathCfg, .path = ask->path,
                             .id_out = found.wanted);
    // the Markdown written into the asker's line, where it gives one
    VerbaLinea *const out = ask->out;
    const size_t begun = (out != NULL) ? out->at : 0u;
    const CliSymbolsQueryMaxCfg query = {
        .query = ask->word_text, .max = CLI_PANELS_DECLARATIONS, .each = panels_hover_found, .context = &found};
    ask->reading =
        remote ? cli_remote_symbols_declarations(&query)
               : EMBED_CALL(cli_symbols_query_max.tree_declarations_each, CliSymbolsQueryMaxCfg, .query = query.query,
                            .max = query.max, .each = query.each, .context = query.context);
    const unsigned int parts = found.parts;
    if (out == NULL)
    {
        return;
    }
    // CLI_PANELS_HOVER_DECLARATIONS declarations, each a line of CLI_PANELS_LINE_MAX bytes at most with its place, fit
    // in a hover's CLI_PANELS_HOVER_MAX bytes. Thus only a hover of no part goes back
    if ((parts == 0u) || !mmgr_line_ok(out)) // GCOVR_EXCL_BR_WITHOUT_HIT: 1/4
    {
        out->at = begun;
    }
    ask->length = out->at - begun;
}

// A worker reads the hover's declarations from the tree. The answer goes into a movable cell of its own. The worker
// pushes the cell's entry on the answers' ring under a ticket of its own. A cell without a free ring entry waits for
// one. The view thread takes it as it next steps.
static void panels_hover_job(const CliServersJobCfg *args)
{
    if (args->size < sizeof(PanelsHoverJob))
    {
        return;
    }
    // the call reads the job's bytes where the jobs ring hands them, for as long as it runs
    const PanelsHoverJob *const job = (const PanelsHoverJob *)args->job;
    // the Markdown goes into this call's own array, no larger than the hover the view thread shows
    char text[CLI_PANELS_HOVER_MAX];
    VerbaLinea written = mmgr_line_over(text, sizeof(text));
    PanelsHoverAsk asked = {
        job->ask, job->word, g_cli_servers_panels.root, job->line, job->from, job->to, &written, 0ULL, 0, job->key, ""};
    VerbaLinea path = {asked.path, sizeof(asked.path), 0ULL};
    mmgr_line_put(&path, job->path);
    (void)mmgr_line_finish(&path);
    panels_hover_tree_run(&asked);
    const PanelsHoverLanded head = {job->ask, job->line, job->from, job->to, asked.length, asked.reading};
    const CarcerMovableEntry *const landed =
        g_platform_guard->movable_buf_alloc(sizeof(head) + asked.length, g_cli_servers_owner);
    if (landed != NULL)
    {
        (void)g_platform_guard->movable_buf_write(
            &(CarcerMovableCfg){.cell = landed, .src = &head, .bytes = sizeof(head)});
        if (asked.length != 0ULL)
        {
            (void)g_platform_guard->movable_buf_write(
                &(CarcerMovableCfg){.cell = landed, .offset = sizeof(head), .src = text, .bytes = asked.length});
        }
    }
    if (landed == NULL)
    {
        return;
    }
    const embed_u32 ticket = EMBED_ATOMIC_ADD_32(&s_hover_ticket, 1u);
    const embed_u64 stamp = EMBED_CALL(embed_ticket_stamp, EmbedTicketStampCfg, ticket_order_epoch(), ticket);
    // Explicit cast carries the cell's address as the pass's entry
    const embed_atomic_uptr_value address = (embed_atomic_uptr_value)(embed_word)landed;
    // the entry of the ticket a lap back comes free first. That keeps every live ticket within one lap of the ring, as
    // the ring's proofs need. The view thread's release wakes the wait
    for (;;)
    {
        const unsigned int woken = EMBED_CALL(cli_wake_internal.wake_read, CliWakeCtx, .wake = &s_hover_wake);
        if (ticket_order_room(&s_hover_ring, ticket))
        {
            break;
        }
        EMBED_CALL(cli_wake_internal.wake_wait_seen, CliWakeCtx, .wake = &s_hover_wake, .seen = woken);
    }
    embed_word seen = 0u;
    (void)EMBED_CALL(embed_ticket_ring_pass_grant, EmbedTicketRingPassGrantCfg, &s_hover_turnstiles, address,
                     &s_hover_ring, stamp, &seen);
    // Explicit cast carries the entry, read only, as the ring's job
    (void)EMBED_CALL(embed_ticket_ring_pass_push, EmbedTicketRingPassPushCfg, &s_hover_turnstiles, address,
                     &s_hover_ring, stamp, (void *)(embed_word)landed, &seen);
}

// On the view thread: the call pops every answer on the ring in the order of its ticket. An answer to the ask that
// still runs is the hover. The call copies its Markdown into the hover's own bytes and cuts it to them. The call drops
// an answer to an ask the pointer left. For a word the tree's walk did not reach yet, it asks again after the rest.
//
// It does that while the pointer stays on the word. Each cell goes back, and its ring entry comes free.
void panels_hover_answers_taken(const PanelsCtx *args)
{
    (void)args;
    panels_hover_ring_positioned();
    // Explicit cast carries the ring's address as the pass's entry
    const embed_atomic_uptr_value address = (embed_atomic_uptr_value)(embed_word)&s_hover_ring;
    embed_word stamp = 0u;
    while (ticket_order_pushed(&s_hover_ring, s_hover_taken, &stamp))
    {
        void *job = NULL;
        embed_u64 seen = 0u;
        // the entry carries its push, and the view thread alone pops. Thus the pop of a pushed entry takes it
        if (/* GCOVR_EXCL_BR_WITHOUT_HIT: 1/2 */ !EMBED_CALL(embed_ticket_ring_pass_pop, EmbedTicketRingPassPopCfg,
                                                             &s_hover_turnstiles, address, &s_hover_ring, stamp, &job,
                                                             &seen))
        {
            break; // GCOVR_EXCL_LINE
        }
        const CarcerMovableEntry *const landed = job;
        PanelsHoverLanded head;
        (void)g_platform_guard->movable_buf_read(
            &(CarcerMovableCfg){.cell = landed, .dst = &head, .bytes = sizeof(head)});
        if (head.ask == g_cli_servers_panels.hover_ask)
        {
            // the hide also stops the takes: the answer asked for is here
            EMBED_CALL(panels_hover_hide, PanelsCtx, .at = 0u);
            // a worker's answer is the Markdown of its own array of CLI_PANELS_HOVER_MAX bytes, which it never fills
            const unsigned long long retained =
                /* GCOVR_EXCL_BR_WITHOUT_HIT: 1/2 */ (head.length < CLI_PANELS_HOVER_MAX) ? head.length
                                                                                          : CLI_PANELS_HOVER_MAX - 1ULL;
            if (retained != 0ULL)
            {
                (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){
                    .cell = landed, .offset = sizeof(head), .dst = g_cli_servers_panels.hover_text, .bytes = retained});
                g_cli_servers_panels.hover_text[retained] = '\0';
                g_cli_servers_panels.hover_length = retained;
                g_cli_servers_panels.hover_displayed = 1;
            }
            g_cli_servers_panels.hover_line = head.line;
            g_cli_servers_panels.hover_from = head.from;
            g_cli_servers_panels.hover_to = head.to;
            if ((retained == 0ULL) && head.reading)
            {
                g_cli_servers_panels.hover_due_ms = cli_clock_milliseconds() + CLI_PANELS_HOVER_REST_MS;
            }
        }
        (void)g_platform_guard->movable_buf_release(landed, g_cli_servers_owner);
        (void)EMBED_CALL(embed_ticket_ring_drain_release, EmbedTicketRingDrainReleaseCfg, &s_hover_turnstiles,
                         &s_hover_ring, stamp, &seen);
        s_hover_taken += 1u;
        EMBED_CALL(cli_wake_internal.wake_all, CliWakeCtx, .wake = &s_hover_wake);
    }
}

int cli_references_definition(const CliReferencesPlaceCfg *args)
{
    if ((args->root == NULL) || (args->name == NULL) || (args->name[0] == '\0'))
    {
        return 0;
    }
    PanelsHoverAsk asked = {0ULL, args->name, args->root, args->line, 0ULL, 0ULL, NULL, 0ULL, 0, args->key, ""};
    VerbaLinea path = {asked.path, sizeof(asked.path), 0ULL};
    mmgr_line_put(&path, args->path);
    (void)mmgr_line_finish(&path);
    panels_hover_tree_run(&asked);
    // the tree's first reading started by the ask: waited for, no longer than CLI_PANELS_DEFINITION_WAIT_MS, and the
    // declarations asked for again once it read them
    if (!asked.defined_found && asked.reading)
    {
        (void)cli_tree_unwalked_within(CLI_PANELS_DEFINITION_WAIT_MS);
        asked.reading = 0;
        panels_hover_tree_run(&asked);
    }
    if (!asked.defined_found)
    {
        return 0;
    }
    VerbaLinea out = {args->path_out, CLI_PATH_MAX_LEN, 0ULL};
    mmgr_line_put(&out, asked.defined);
    (void)mmgr_line_finish(&out);
    *args->line_out = asked.defined_line;
    *args->col_out = asked.defined_col;
    return 1;
}

// The hover asked for at the column `from` of the line `line` of the view under `key`. A place with no word lets the
// hover displayed go. The tree's read of the word goes to a worker, and the view thread goes on
EMBED_INLINE void panels_hover_ask_at(const PanelsCtx *args)
{
    const char *const key = args->key;
    const unsigned long long line = args->line;
    unsigned long long from = 0ULL;
    unsigned long long to = 0ULL;
    char word_text[CLI_PANELS_WORD];
    if ((g_cli_servers_panels.root == NULL) ||
        !EMBED_CALL(cli_view_line.word_at, CliViewLineCfg, .key = key, .line_value = line, .col_value = args->from,
                    .from = &from, .to = &to, .word_text = word_text, .capacity = sizeof(word_text)))
    {
        EMBED_CALL(panels_hover_hide, PanelsCtx, .at = 0u);
        return;
    }
    PanelsHoverJob job = {g_cli_servers_panels.hover_ask, "", "", "", line, from, to};
    VerbaLinea word = {job.word, sizeof(job.word), 0ULL};
    mmgr_line_put(&word, word_text);
    (void)mmgr_line_finish(&word);
    VerbaLinea viewed = {job.key, sizeof(job.key), 0ULL};
    mmgr_line_put(&viewed, key);
    (void)mmgr_line_finish(&viewed);
    if (!EMBED_CALL(cli_view_path_type.path, CliViewPathTypeCfg, .key = key, .path_out = job.path))
    {
        job.path[0] = '\0';
    }
    // The view thread comes back on its own deadline to take the answer. The worker pushes it on the ring and wakes
    // nothing
    const unsigned long long now_ms = cli_clock_milliseconds();
    if (EMBED_CALL(cli_servers_run_internal.later, CliServersRunCtx, .run = panels_hover_job, .job = &job,
                   .size = sizeof(job)))
    {
        g_cli_servers_panels.hover_asked_ms = now_ms;
        g_cli_servers_panels.hover_take_ms = now_ms + CLI_PANELS_HOVER_TAKE_MS;
    }
}

// The hover asked for at the pointer's cell. A pointer at rest on the word displayed does not ask again. A place with
// no word lets the hover displayed go, unless the pointer is on it
void panels_hover_ask(const PanelsCtx *args)
{
    (void)args;
    const char *const key = EMBED_CALL(panels_viewed_key, PanelsCtx, .at = 0u);
    if ((key == NULL) || (g_cli_servers_panels.root == NULL) || EMBED_CALL(panels_pointer_on_word, PanelsCtx, .at = 0u))
    {
        return;
    }
    unsigned long long line = 0ULL;
    unsigned long long col = 0ULL;
    if (!EMBED_CALL(cli_view_row.position_at, CliViewRowCfg, .key = key, .row = g_cli_servers_panels.pointer_row,
                    .column = g_cli_servers_panels.pointer_column, .line = &line, .col = &col))
    {
        EMBED_CALL(panels_hover_hide, PanelsCtx, .at = 0u);
        return;
    }
    EMBED_CALL(panels_hover_ask_at, PanelsCtx, .key = key, .line = line, .from = col);
}

void cli_servers_panels_caret_hover(void)
{
    const char *const key = EMBED_CALL(panels_viewed_key, PanelsCtx, .at = 0u);
    CliPosition cursor;
    if ((key != NULL) && EMBED_CALL(cli_view_cursor_table.cursor, CliViewCursorCfg, .key = key, .cursor = &cursor))
    {
        EMBED_CALL(panels_hover_ask_at, PanelsCtx, .key = key, .line = cursor.line, .from = cursor.col);
    }
}

// the item's score for the prefix. 5 where its label starts with it, and 4 where it starts with it in any case. 3 where
// it has it inside in any case. 2 where it has its characters in order in any case. 1 for no prefix, 0 for no answer.
// The caller reads the item's label into `text` and its lowered label into `lowered`
EMBED_INLINE unsigned int panels_item_score(const PanelsCtx *args)
{
    const PanelsItem *const item = args->item;
    const char *const label = args->text;
    const char *const lowered = args->lowered;
    const unsigned long long want = args->length;
    if (want == 0ULL)
    {
        return 1u;
    }
    if (want > item->label_length)
    {
        return 0u;
    }
    if (memor.cmp(&(MemoriaCfg){.src = label, .other = args->prefix, .bytes = want}) == 0)
    {
        return 5u;
    }
    if (memor.cmp(&(MemoriaCfg){.src = lowered, .other = args->prefix_lowered, .bytes = want}) == 0)
    {
        return 4u;
    }
    char first[2] = {args->prefix_lowered[0], '\0'};
    const unsigned long long last = item->label_length - want + 1ULL;
    for (unsigned long long start = EMBED_CALL(cli_text_at_size_classes.to_any, CliTextAtSizeClassesCfg,
                                               .text = lowered, .at = 0ULL, .size = last, .set = first);
         start < last; start = EMBED_CALL(cli_text_at_size_classes.to_any, CliTextAtSizeClassesCfg, .text = lowered,
                                          .at = start + 1ULL, .size = last, .set = first))
    {
        if (memor.cmp(&(MemoriaCfg){.src = lowered + start, .other = args->prefix_lowered, .bytes = want}) == 0)
        {
            return 3u;
        }
    }
    unsigned long long at = 0ULL;
    for (unsigned long long character = 0ULL; character < want; character += 1ULL)
    {
        first[0] = args->prefix_lowered[character];
        at = EMBED_CALL(cli_text_at_size_classes.to_any, CliTextAtSizeClassesCfg, .text = lowered, .at = at,
                        .size = item->label_length, .set = first);
        if (at >= item->label_length)
        {
            return 0u;
        }
        at += 1ULL;
    }
    return 2u;
}

// the list's cell with the items in rank, which the order reads as it compares two
static const CarcerMovableEntry *s_ranking;

// two items in rank order: the higher score first, then the shorter label, then the labels' bytes. The order reads each
// item out of the cell at its place
static int panels_item_order(const void *one, const void *other)
{
    PanelsItem first;
    PanelsItem second;
    (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){
        .cell = s_ranking,
        .offset = offsetof(PanelsCompletion, item) + ((unsigned long long)*(const unsigned int *)one * sizeof(first)),
        .dst = &first,
        .bytes = sizeof(first)});
    (void)g_platform_guard->movable_buf_read(
        &(CarcerMovableCfg){.cell = s_ranking,
                            .offset = offsetof(PanelsCompletion, item) +
                                      ((unsigned long long)*(const unsigned int *)other * sizeof(second)),
                            .dst = &second,
                            .bytes = sizeof(second)});
    if (first.score != second.score)
    {
        return (first.score > second.score) ? -1 : 1;
    }
    if (first.label_length != second.label_length)
    {
        return (first.label_length < second.label_length) ? -1 : 1;
    }
    const embed_iword order = g_platform_guard->movable_buf_compare(
        &(CarcerMovableCfg){.cell = s_ranking,
                            .other_cell = s_ranking,
                            .offset = offsetof(PanelsCompletion, text) + first.label,
                            .other_offset = offsetof(PanelsCompletion, text) + second.label,
                            .bytes = first.label_length});
    if (order == 0)
    {
        return 0;
    }
    return (order < 0) ? -1 : 1;
}

// The items the prefix answers ranked in the list's cell `list`. The row chosen stays on its item where the list still
// displays that item. The call reads each item, its label and its lowered label out of the cell, and writes its score
// back. It sorts the ranked places in its own array and writes them back whole
void panels_completion_rank(const PanelsCtx *args)
{
    const CarcerMovableEntry *const list = args->list;
    PanelsListHead head;
    (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){.cell = list, .dst = &head, .bytes = sizeof(head)});
    unsigned int ranked[CLI_PANELS_ITEMS_MAX];
    unsigned int saved = head.items;
    if (head.count > 0u)
    {
        (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){
            .cell = list,
            .offset = offsetof(PanelsCompletion, ranked) + ((unsigned long long)head.chosen * sizeof(saved)),
            .dst = &saved,
            .bytes = sizeof(saved)});
    }
    head.count = 0u;
    for (unsigned int at = 0u; at < head.items; at += 1u)
    {
        const unsigned long long item_at =
            offsetof(PanelsCompletion, item) + ((unsigned long long)at * sizeof(PanelsItem));
        PanelsItem item;
        (void)g_platform_guard->movable_buf_read(
            &(CarcerMovableCfg){.cell = list, .offset = item_at, .dst = &item, .bytes = sizeof(item)});
        char label[CLI_PANELS_LABEL_MAX];
        char lowered[CLI_PANELS_LABEL_MAX];
        (void)g_platform_guard->movable_buf_read(
            &(CarcerMovableCfg){.cell = list,
                                .offset = offsetof(PanelsCompletion, text) + item.label,
                                .dst = label,
                                .bytes = item.label_length});
        (void)g_platform_guard->movable_buf_read(
            &(CarcerMovableCfg){.cell = list,
                                .offset = offsetof(PanelsCompletion, text) + item.lowered,
                                .dst = lowered,
                                .bytes = item.label_length});
        item.score = EMBED_CALL(panels_item_score, PanelsCtx, .item = &item, .text = label, .lowered = lowered,
                                .length = head.prefix_length, .prefix = head.prefix, .prefix_lowered = head.lowered);
        (void)g_platform_guard->movable_buf_write(&(CarcerMovableCfg){.cell = list,
                                                                      .offset = item_at + offsetof(PanelsItem, score),
                                                                      .src = &item.score,
                                                                      .bytes = sizeof(item.score)});
        if (item.score > 0u)
        {
            ranked[head.count] = at;
            head.count += 1u;
        }
    }
    s_ranking = list;
    EMBED_CALL(cli_sort, CliSortCfg, .base = ranked, .count = head.count, .size = sizeof(ranked[0]),
               .order = panels_item_order);
    s_ranking = NULL;
    head.chosen = 0u;
    for (unsigned int at = 0u; at < head.count; at += 1u)
    {
        if (ranked[at] == saved)
        {
            head.chosen = at;
        }
    }
    if (head.count != 0u)
    {
        (void)g_platform_guard->movable_buf_write(&(CarcerMovableCfg){.cell = list,
                                                                      .offset = offsetof(PanelsCompletion, ranked),
                                                                      .src = ranked,
                                                                      .bytes = head.count * sizeof(ranked[0])});
    }
    (void)g_platform_guard->movable_buf_write(&(CarcerMovableCfg){.cell = list, .src = &head, .bytes = sizeof(head)});
}

// the first row displayed moved as far as it must to show the row chosen
void panels_completion_scrolled(const PanelsCtx *args)
{
    if (args->head->chosen < args->head->first)
    {
        args->head->first = args->head->chosen;
    }
    else if (args->head->chosen >= (args->head->first + CLI_COMPLETION_ROWS))
    {
        args->head->first = args->head->chosen - CLI_COMPLETION_ROWS + 1u;
    }
    const unsigned int max = (args->head->count > CLI_COMPLETION_ROWS) ? (args->head->count - CLI_COMPLETION_ROWS) : 0u;
    args->head->first = (args->head->first > max) ? max : args->head->first;
}

// the placeholder of a tab stop, from `from` in `length` bytes of `text`, written to `out` up to the brace that closes
// the stop. Each stop inside it becomes its own placeholder, and an escaped byte goes as itself. The call gives the
// place past that brace, or the text's end
EMBED_INLINE unsigned long long panels_placeholder_write(const PanelsCtx *args)
{
    const char *const text = args->text;
    const unsigned long long length = args->length;
    VerbaLinea *const out = args->out;
    unsigned long long each = args->from;
    unsigned long long depth = 1ULL;
    while ((each < length) && (depth > 0ULL))
    {
        const unsigned long long inner = EMBED_CALL(cli_text_at_size_classes.to_any, CliTextAtSizeClassesCfg,
                                                    .text = text, .at = each, .size = length, .set = "\\$}");
        mmgr_line_put_n(out, text + each, inner - each);
        each = inner;
        if (each >= length)
        {
            return each;
        }
        if ((text[each] == '\\') && ((each + 1ULL) < length))
        {
            mmgr_line_ch(out, text[each + 1ULL]);
            each += 2ULL;
        }
        else if ((text[each] == '$') && ((each + 1ULL) < length) && (text[each + 1ULL] == '{'))
        {
            depth += 1ULL;
            each = EMBED_CALL(cli_text_at_size_classes.end_class, CliTextAtSizeClassesCfg, .text = text,
                              .at = each + 2ULL, .size = length, .classes = CLI_TEXT_DIGITS, .set = "");
            each += ((each < length) && (text[each] == ':')) ? 1ULL : 0ULL;
        }
        else if (text[each] == '}')
        {
            depth -= 1ULL;
            each += 1ULL;
        }
        else
        {
            mmgr_line_ch(out, text[each]);
            each += 1ULL;
        }
    }
    return each;
}

// the tab stop whose `$` is just before `from` in `length` bytes of `text`, written to `out` as the text it inserts.
// `$n` and `${n}` give nothing, `${n:text}` gives its placeholder, and `${n|a,b|}` gives its first choice. The call
// gives the place past it
EMBED_INLINE unsigned long long panels_stop_write(const PanelsCtx *args)
{
    const char *const text = args->text;
    const unsigned long long length = args->length;
    unsigned long long each = args->from;
    if ((each < length) && (text[each] != '{'))
    {
        return EMBED_CALL(cli_text_at_size_classes.end_class, CliTextAtSizeClassesCfg, .text = text, .at = each,
                          .size = length, .classes = CLI_TEXT_DIGITS, .set = "");
    }
    each += (each < length) ? 1ULL : 0ULL;
    each = EMBED_CALL(cli_text_at_size_classes.end_class, CliTextAtSizeClassesCfg, .text = text, .at = each,
                      .size = length, .classes = CLI_TEXT_DIGITS, .set = "");
    if ((each < length) && (text[each] == ':'))
    {
        return EMBED_CALL(panels_placeholder_write, PanelsCtx, .text = text, .length = length, .out = args->out,
                          .from = each + 1ULL);
    }
    if ((each < length) && (text[each] == '|'))
    {
        each += 1ULL;
        const unsigned long long stop = EMBED_CALL(cli_text_at_size_classes.to_any, CliTextAtSizeClassesCfg,
                                                   .text = text, .at = each, .size = length, .set = ",|");
        mmgr_line_put_n(args->out, text + each, stop - each);
        each = stop;
    }
    each = EMBED_CALL(cli_text_at_size_classes.to_any, CliTextAtSizeClassesCfg, .text = text, .at = each,
                      .size = length, .set = "}");
    return each + ((each < length) ? 1ULL : 0ULL);
}

// `length` bytes of a snippet `text` written as the text it inserts. A tab stop with a placeholder, `${n:text}`, gives
// its placeholder, and so do the stops inside it. A stop with choices, `${n|a,b|}`, gives its first choice. A bare
// stop,
// `$n` or `${n}`, gives nothing, and an escaped byte gives itself
void panels_snippet_write(const PanelsCtx *args)
{
    const char *const text = args->text;
    const unsigned long long length = args->length;
    VerbaLinea *const out = args->out;
    unsigned long long each = 0ULL;
    while (each < length)
    {
        const unsigned long long plain = EMBED_CALL(cli_text_at_size_classes.to_any, CliTextAtSizeClassesCfg,
                                                    .text = text, .at = each, .size = length, .set = "\\$");
        mmgr_line_put_n(out, text + each, plain - each);
        each = plain;
        if ((each < length) && (text[each] == '\\'))
        {
            const unsigned long long escaped = (each + 1ULL < length) ? (each + 1ULL) : each;
            mmgr_line_ch(out, text[escaped]);
            each = escaped + 1ULL;
        }
        else if (each < length)
        {
            each = EMBED_CALL(panels_stop_write, PanelsCtx, .text = text, .length = length, .out = out,
                              .from = each + 1ULL);
        }
    }
}

// `length` bytes of `text` copied into the list's text after its bytes in use, cut to `max` with their end. The call
// gives the copy's place in the text, and its bytes into `length_out`. CLI_PANELS_TEXT_MAX where the text has no room
static unsigned int panels_text_put(const PanelsCtx *args)
{
    PanelsListHead *const head = args->head;
    const unsigned long long retained = (args->length < args->max) ? args->length : args->max - 1ULL;
    if (head->text_used + retained + 1ULL > CLI_PANELS_TEXT_MAX)
    {
        *args->length_out = 0u;
        return CLI_PANELS_TEXT_MAX;
    }
    // the text in use is below CLI_PANELS_TEXT_MAX, inside an unsigned int, as is a text cut to its max
    const unsigned int at = (unsigned int)head->text_used;
    const char end = '\0';
    if (retained != 0ULL)
    {
        (void)g_platform_guard->movable_buf_write(&(CarcerMovableCfg){
            .cell = args->list, .offset = offsetof(PanelsCompletion, text) + at, .src = args->text, .bytes = retained});
    }
    (void)g_platform_guard->movable_buf_write(&(CarcerMovableCfg){
        .cell = args->list, .offset = offsetof(PanelsCompletion, text) + at + retained, .src = &end, .bytes = 1u});
    head->text_used += retained + 1ULL;
    *args->length_out = (unsigned int)retained;
    return at;
}

// an item put after the list's items. Its label of `length` bytes at `text`, its type, its detail and its insert of
// `insert_length` bytes go into the list's text. The call lowers the label once. 1, or 0 where the items or the text
// are full, and then the text stays as it was
int panels_item_put(const PanelsCtx *args)
{
    const CarcerMovableEntry *const list = args->list;
    PanelsListHead *const head = args->head;
    const unsigned long long used = head->text_used;
    if (head->items == CLI_PANELS_ITEMS_MAX)
    {
        return 0;
    }
    // the label lowered in this call's own array before it goes into the cell
    const unsigned long long lowered_length =
        (args->length < CLI_PANELS_LABEL_MAX) ? args->length : (CLI_PANELS_LABEL_MAX - 1ULL);
    char lowered[CLI_PANELS_LABEL_MAX];
    if (lowered_length != 0ULL)
    {
        memor.cpy(&(MemoriaCfg){.dst = lowered, .src = args->text, .bytes = lowered_length});
    }
    EMBED_CALL(cli_text_size_from.lower, CliTextSizeFromCfg, .size = lowered_length, .text_out = lowered);
    PanelsItem item = {0};
    unsigned int lowered_put = 0u;
    item.label = EMBED_CALL(panels_text_put, PanelsCtx, .list = list, .head = head, .text = args->text,
                            .length = args->length, .max = CLI_PANELS_LABEL_MAX, .length_out = &item.label_length);
    item.lowered = EMBED_CALL(panels_text_put, PanelsCtx, .list = list, .head = head, .text = lowered,
                              .length = lowered_length, .max = CLI_PANELS_LABEL_MAX, .length_out = &lowered_put);
    item.type = EMBED_CALL(panels_text_put, PanelsCtx, .list = list, .head = head, .text = args->type,
                           .length = cellul.len(&(CatenaFinitaCfg){.src = args->type, .cap = CLI_POOL_BYTES}),
                           .max = CLI_PANELS_TYPE_MAX, .length_out = &item.type_length);
    item.detail = EMBED_CALL(panels_text_put, PanelsCtx, .list = list, .head = head, .text = args->detail,
                             .length = cellul.len(&(CatenaFinitaCfg){.src = args->detail, .cap = CLI_POOL_BYTES}),
                             .max = CLI_PANELS_DETAIL_MAX, .length_out = &item.detail_length);
    item.insert =
        EMBED_CALL(panels_text_put, PanelsCtx, .list = list, .head = head, .text = args->insert,
                   .length = args->insert_length, .max = CLI_PANELS_INSERT_MAX, .length_out = &item.insert_length);
    if ((item.label == CLI_PANELS_TEXT_MAX) || (item.lowered == CLI_PANELS_TEXT_MAX) ||
        (item.type == CLI_PANELS_TEXT_MAX) || (item.detail == CLI_PANELS_TEXT_MAX) ||
        (item.insert == CLI_PANELS_TEXT_MAX))
    {
        head->text_used = used;
        return 0;
    }
    (void)g_platform_guard->movable_buf_write(&(CarcerMovableCfg){
        .cell = list,
        .offset = offsetof(PanelsCompletion, item) + ((unsigned long long)head->items * sizeof(item)),
        .src = &item,
        .bytes = sizeof(item)});
    head->items += 1u;
    return 1;
}
