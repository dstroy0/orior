// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// symbol_commands.c: the commands on the name at the cursor, each a row of one table with its function. A refactoring
// has no row. The catalog of the menus gives the kind of its action to the language server
#include "symbol_commands.h"

#include "view_layout.h"
#include "view_opens.h"
#include "view_panes.h"

#include "../code/references.h"

#include "../../../../includes/develop/code/symbols.h"
#include "../../../../includes/develop/editor/view.h"
#include "../../../../includes/develop/servers/servers.h"
#include "../../../../includes/develop/servers/servers_internal.h"
#include "../../../../includes/program/command_line/command_line.h"
#include "../../../../includes/program/command_line/command_line_base.h"
#include "../../../../includes/text/messages/messages.h"

// the max bytes of the titles that one ask of the actions gives, a line each, and of the edits of one action
#define SYMBOL_ACTIONS_BYTES 8192u
#define SYMBOL_ACT_BYTES (1u << 20u)

static unsigned int s_wish;
static CliSymbolPeek s_peek;
static int s_peeks;

// the view on display: its key, the path of its file, and its cursor
typedef struct
{
    char key[NAME_MAX_LEN];
    char path[PATH_MAX_LEN];
    Position cursor;
    Position anchor;
} SymbolPlace;

// The declaration that a command asked for: the place and the name, and whether a peek shows it. It waits in the course
// of the first reading of the tree
typedef struct
{
    SymbolPlace place;
    char word[NAME_MAX_LEN];
    int peek;
    int waits;
} SymbolDefinition;
static SymbolDefinition s_definition;

// the search that a command asked for last: its place, whether it is for the callers, and whether a peek shows it
typedef struct
{
    SymbolPlace place;
    int callers;
    int peek;
} SymbolSearch;
static SymbolSearch s_search;

// One ask of the fixes: for the actions at the place of a view, or with `act` for the edits of the action titled
// `title`. `path` is the whole path of the view's file. `only` is the kind of the actions, empty for each kind
typedef struct
{
    int act;
    SymbolPlace place;
    char path[PATH_MAX_LEN];
    TextPosition from;
    TextPosition to;
    char only[NAME_MAX_LEN];
    char title[PATH_MAX_LEN];
    char root[PATH_MAX_LEN];
} SymbolFixesAsk;

// The asks of the fixes, one at a time on a worker of the servers. The worker reads `ask` and writes the answer, and
// `ran` is 1 at the end. The window's thread alone touches the rest, and the answer once `ran` is 1:
//
// - `next`: the ask that waits for the end of the one that runs, where `waits` is 1
// - `going`: 1 from the begin of the ask until the step takes its end
// - `serial`: the greatest serial of the open texts at the begin
// - `count`: the count of the titles, or whether the action ran
// - `titled`, `known`: whether `titles` and `why` have a text
static struct
{
    SymbolFixesAsk ask;
    SymbolFixesAsk next;
    int waits;
    int going;
    embed_atomic_u32 ran;
    unsigned long long serial;
    int count;
    int titled;
    int known;
    char titles[SYMBOL_ACTIONS_BYTES];
    char why[ERR_MSG_MAX_LEN];
    PlatformText edits;
} s_fixes;

static int symbol_is(const char *one, const char *other)
{
    return cellul.eq(&(CatenaFinitaCfg){.src = one, .other = other, .cap = LABEL_MAX_LEN});
}

static int symbol_is_path(const char *one, const char *other)
{
    return cellul.eq(&(CatenaFinitaCfg){.src = one, .other = other, .cap = PATH_MAX_LEN});
}

// the message `id` as the notice of a refusal. Always 0
static int symbol_refused(const char *id)
{
    notice_post(&(NoticesCfg){.text = command_line_message(id), .failed = 1});
    return 0;
}

// the text of `err_msg` as the notice of a refusal, or the message `id` where it is empty. Always 0
static int symbol_refused_why(VerbaLinea *err_msg, const char *why, const char *id)
{
    const int known = mmgr_line_finish(err_msg) != 0ULL;
    notice_post(&(NoticesCfg){.text = known ? why : command_line_message(id), .failed = 1});
    return 0;
}

// the message `id` with `name` in it as a notice
static void symbol_noticed(const char *id, const char *name, int failed)
{
    char said[ERR_MSG_MAX_LEN + 256u];
    VerbaLinea line = {said, EMBED_SIZEOF(said), 0ULL};
    command_line_message_put(&(MessageCfg){.id = id,
                                           .out = &line,
                                           .names = (const char *const[]){"name"},
                                           .values = (const char *const[]){name},
                                           .count = 1u});
    (void)mmgr_line_finish(&line);
    notice_post(&(NoticesCfg){.text = said, .failed = failed});
}

// the view on display into `place`, its path from the top of the tree. 1, or 0 where no file is on display
static int symbol_placed(SymbolPlace *place)
{
    const int displayed = editor_view_displayed();
    // the view on display is among the views where it is not negative
    return (displayed >= 0) && editor_view_key(&(ViewAtCfg){.at = (unsigned int)displayed, .key_out = place->key}) &&
           EMBED_CALL(view_path_type.path, ViewPathTypeCfg, .key = place->key, .path_out = place->path) &&
           view_cursor(&(ViewCursorCfg){.key = place->key, .cursor = &place->cursor, .anchor = &place->anchor});
}

// whether the view and the cursor of `place` are still the ones on display
static int symbol_unmoved(const SymbolPlace *place)
{
    SymbolPlace now;
    return symbol_placed(&now) && symbol_is(now.key, place->key) && (now.cursor.line == place->cursor.line) &&
           (now.cursor.col == place->cursor.col);
}

// the place of symbol_placed. 1, or 0 with a notice where no file is on display
static int symbol_place(SymbolPlace *place)
{
    return symbol_placed(place) || symbol_refused("editor.no-file");
}

// the name at the cursor of `place` into `word`. 1, or 0 with a notice where the cursor is on no name
static int symbol_word(const SymbolPlace *place, char word[NAME_MAX_LEN])
{
    unsigned long long from = 0ULL;
    unsigned long long to = 0ULL;
    return EMBED_CALL(editor_view_line.word_at, ViewLineCfg, .key = place->key, .line_value = place->cursor.line,
                      .col_value = place->cursor.col, .from = &from, .to = &to, .word_text = word,
                      .capacity = NAME_MAX_LEN) ||
           symbol_refused("editor.no-symbol");
}

// the peek asked for under the cursor of `place`. The caller then writes the path, the name and the place into it
static void symbol_peek_asked(const SymbolPlace *place, int one)
{
    s_peek = (CliSymbolPeek){.line = place->cursor.line, .one = one};
    (void)cellul.copy(&(CatenaFinitaCfg){.dst = s_peek.key, .src = place->key, .cap = EMBED_SIZEOF(s_peek.key)});
    s_peeks = 1;
}

// ---- the declaration and the references ----

// The declaration that s_definition asks for, opened or shown in a peek. In the course of the first reading of the tree
// it waits for cli_symbol_commands_step. 1, or 0 with a notice where the tree has none
static int symbol_defined(void)
{
    const SymbolPlace *const place = &s_definition.place;
    char found[PATH_MAX_LEN];
    unsigned long long line = 0ULL;
    unsigned long long col = 0ULL;
    // a line of a file is far inside what an unsigned int counts
    const int defined = cli_references_definition(&(CliReferencesPlaceCfg){.root = command_line_root(),
                                                                           .path = place->path,
                                                                           .key = place->key,
                                                                           .line = (unsigned int)place->cursor.line,
                                                                           .name = s_definition.word,
                                                                           .path_out = found,
                                                                           .line_out = &line,
                                                                           .col_out = &col});
    s_definition.waits = defined < 0;
    if (defined < 0)
    {
        return 1;
    }
    if (defined == 0)
    {
        return symbol_refused("window-commands.window-cannot-find-declaration");
    }
    const Position declared = {line, col};
    if (!s_definition.peek)
    {
        return cli_view_opens_place(found, &declared);
    }
    symbol_peek_asked(place, 1);
    s_peek.place = declared;
    (void)cellul.copy(&(CatenaFinitaCfg){.dst = s_peek.path, .src = found, .cap = EMBED_SIZEOF(s_peek.path)});
    return 1;
}

static int symbol_definition(const CliViewCommandsCfg *args)
{
    // the new ask takes the place of one that waits
    s_definition.waits = 0;
    s_definition.peek = symbol_is(args->name, "peek-definition");
    return symbol_place(&s_definition.place) && symbol_word(&s_definition.place, s_definition.word) && symbol_defined();
}

// whether the table of the references has a row with a place. A peek shows no other row
static int symbol_rows(void)
{
    CliReferenceRow row;
    int found = 0;
    for (unsigned int at = 0u; !found && (at < cli_references_rows()); at += 1u)
    {
        found = cli_references_row(&(CliReferencesAtRowCfg){.at = at, .row = &row}) &&
                (row.type == CLI_REFERENCES_ROW_PLACE);
    }
    return found;
}

// the References pane shown, or read again where it shows
static void symbol_references_shown(void)
{
    const unsigned int tool = EMBED_CALL(cli_view_layout.tool, CliViewLayoutCfg, .name = "references");
    // the tools are fewer than an int counts
    if ((tool < cli_view_tools_count) && (cli_view_panes()->sides.displayed != (int)tool))
    {
        EMBED_CALL(cli_view_panes_table.turn, CliViewPanesCfg, .at = tool);
        return;
    }
    s_wish |= CLI_SYMBOL_WISH_REFERENCES;
}

// The references of the name at the cursor, or the callers of the function on its line, given to a worker. A peek shows
// them under the line, and the other commands show them in the References pane
static int symbol_references(const CliViewCommandsCfg *args)
{
    if (!symbol_place(&s_search.place))
    {
        return 0;
    }
    const int peek_callers = symbol_is(args->name, "peek-call-hierarchy");
    s_search.callers = peek_callers || symbol_is(args->name, "show-call-hierarchy");
    s_search.peek = peek_callers || symbol_is(args->name, "peek-references");
    // a place in a file is far inside what an unsigned int counts
    cli_references_begin(&(CliReferencesPlaceCfg){.path = s_search.place.path,
                                                  .line = (unsigned int)s_search.place.cursor.line,
                                                  .col = (unsigned int)s_search.place.cursor.col,
                                                  .root = command_line_root(),
                                                  .callers = s_search.callers});
    return 1;
}

// the peek of the search that ended, asked for under its line
static void symbol_search_peeked(void)
{
    const SymbolPlace *const place = &s_search.place;
    if (!symbol_unmoved(place))
    {
        return;
    }
    if (!symbol_rows())
    {
        (void)symbol_refused("reference-peek.no-results");
        return;
    }
    symbol_peek_asked(place, 0);
    (void)cellul.copy(&(CatenaFinitaCfg){.dst = s_peek.path, .src = place->path, .cap = EMBED_SIZEOF(s_peek.path)});
    if (s_search.callers)
    {
        // the title of the callers names the function that they call
        char report[ERR_MSG_MAX_LEN];
        unsigned long long length = 0ULL;
        (void)cli_references_report(
            &(CliReferencesLengthCfg){.length_out = &length, .text_out = report, .name_out = s_peek.name});
    }
}

// the search that ended shown, or its refusal in a notice. 1 where one ended
static int symbol_searched(void)
{
    char why[ERR_MSG_MAX_LEN];
    VerbaLinea err_msg = {why, EMBED_SIZEOF(why), 0ULL};
    int found = 0;
    if (!cli_references_ended(
            &(CliReferencesPlaceCfg){.root = command_line_root(), .err_msg = &err_msg, .found_out = &found}))
    {
        return 0;
    }
    if (found != 1)
    {
        (void)symbol_refused_why(&err_msg, why,
                                 s_search.callers ? "window-notice.no-function" : "window-notice.no-symbol");
    }
    else if (s_search.peek)
    {
        symbol_search_peeked();
    }
    else
    {
        symbol_references_shown();
    }
    return 1;
}

// ---- the rename ----

// the count `count` with the message of one or of many into `out`
static void symbol_counted(char out[NAME_MAX_LEN], const char *single, const char *many, unsigned long long count)
{
    VerbaLinea line = {out, NAME_MAX_LEN, 0ULL};
    command_line_message_put(&(MessageCfg){.id = (count == 1ULL) ? single : many,
                                           .out = &line,
                                           .number_names = (const char *const[]){"count"},
                                           .numbers = (const unsigned long long[]){count},
                                           .number_count = 1u});
    (void)mmgr_line_finish(&line);
}

int cli_symbol_commands_renamed(const char *path, const Position *place, const char *name)
{
    char why[ERR_MSG_MAX_LEN];
    VerbaLinea err_msg = {why, EMBED_SIZEOF(why), 0ULL};
    unsigned int files = 0u;
    // a place in a file is far inside what an unsigned int counts
    const int written = cli_references_rename(&(CliReferencesPlaceCfg){.path = path,
                                                                       .line = (unsigned int)place->line,
                                                                       .col = (unsigned int)place->col,
                                                                       .name = name,
                                                                       .root = command_line_root(),
                                                                       .rows = CLI_VIEW_OPENS_ROWS,
                                                                       .columns = CLI_VIEW_OPENS_COLUMNS,
                                                                       .files_out = &files,
                                                                       .err_msg = &err_msg});
    if (written <= 0)
    {
        return symbol_refused_why(&err_msg, why, "window-notice.no-symbol");
    }
    char places[NAME_MAX_LEN];
    char renamed[NAME_MAX_LEN];
    // an int that is positive counts the places written
    symbol_counted(places, "window-commands.place", "window-commands.places", (unsigned long long)written);
    symbol_counted(renamed, "window-commands.file", "window-commands.files", files);
    char said[ERR_MSG_MAX_LEN];
    VerbaLinea line = {said, EMBED_SIZEOF(said), 0ULL};
    command_line_message_put(&(MessageCfg){.id = "window-commands.renamed",
                                           .out = &line,
                                           .names = (const char *const[]){"places", "files", "name"},
                                           .values = (const char *const[]){places, renamed, name},
                                           .count = 3u});
    (void)mmgr_line_finish(&line);
    notice_post(&(NoticesCfg){.text = said, .failed = 0});
    s_wish |= CLI_SYMBOL_WISH_SHOWN;
    return 1;
}

// the name at the cursor renamed to the word, or the box for the new name at the cursor where there is no word
static int symbol_rename(const CliViewCommandsCfg *args)
{
    SymbolPlace place;
    char word[NAME_MAX_LEN];
    if (!symbol_place(&place))
    {
        return 0;
    }
    if (args->count != 0u)
    {
        return cli_symbol_commands_renamed(place.path, &place.cursor, args->words[0]);
    }
    if (!symbol_word(&place, word))
    {
        return 0;
    }
    s_wish |= CLI_SYMBOL_WISH_RENAME;
    return 1;
}

// ---- the fixes and the refactorings ----

// The greatest serial of the texts that the views show. An edit gives its text a serial that no text had before, and
// thus the greatest one moves with each edit
static unsigned long long symbol_serial(void)
{
    unsigned long long greatest = 0ULL;
    char key[NAME_MAX_LEN];
    DocumentMarks marks;
    for (unsigned int at = 0u; at < editor_view_count(); at += 1u)
    {
        if (editor_view_key(&(ViewAtCfg){.at = at, .key_out = key}) && document_marks(key, &marks))
        {
            greatest = (marks.serial > greatest) ? marks.serial : greatest;
        }
    }
    return greatest;
}

// The ask of the fixes run on a worker of the servers. The language server can take seconds to answer
static void symbol_fixes_run(const ServersJobCfg *args)
{
    (void)args;
    const SymbolFixesAsk *const ask = &s_fixes.ask;
    VerbaLinea err_msg = {s_fixes.why, EMBED_SIZEOF(s_fixes.why), 0ULL};
    if (ask->act)
    {
        s_fixes.count = servers_act(&(ServersActionsCfg){
            .title = ask->title, .root = ask->root, .out = &s_fixes.edits.line, .err_msg = &err_msg});
    }
    else
    {
        VerbaLinea out = {s_fixes.titles, EMBED_SIZEOF(s_fixes.titles), 0ULL};
        s_fixes.count = servers_actions(&(ServersActionsCfg){.path = ask->path,
                                                             .from = ask->from,
                                                             .to = ask->to,
                                                             .only = (ask->only[0] != '\0') ? ask->only : EMBED_NULL,
                                                             .out = &out,
                                                             .err_msg = &err_msg});
        s_fixes.titled = mmgr_line_finish(&out) != 0ULL;
    }
    s_fixes.known = mmgr_line_finish(&err_msg) != 0ULL;
    EMBED_ATOMIC_STORE(&s_fixes.ran, 1u);
}

// the ask that waits given to a worker, where no ask runs
static void symbol_fixes_begin(void)
{
    if (s_fixes.going || !s_fixes.waits)
    {
        return;
    }
    s_fixes.waits = 0;
    s_fixes.going = 1;
    s_fixes.ask = s_fixes.next;
    s_fixes.serial = symbol_serial();
    if (s_fixes.ask.act)
    {
        platform_text_begun(&s_fixes.edits, SYMBOL_ACT_BYTES, platform_place_g_servers_owner, PLATFORM_TIER_MOVABLE);
    }
    EMBED_ATOMIC_STORE(&s_fixes.ran, 0u);
    if (!EMBED_CALL(servers_run_internal.later, ServersRunCtx, .run = symbol_fixes_run, .job = EMBED_NULL,
                    .size = 0ULL))
    {
        // the pool has no cell for the job, and this thread asks
        symbol_fixes_run(EMBED_NULL);
    }
}

// The ask `ask` begun, or left to wait for the end of the one that runs. A later ask takes the place of one that
// waits, except of a fix to apply. 1, or 0 where such a fix waits
static int symbol_fixes_asked(const SymbolFixesAsk *ask)
{
    if (s_fixes.waits && s_fixes.next.act)
    {
        return 0;
    }
    s_fixes.next = *ask;
    s_fixes.waits = 1;
    symbol_fixes_begin();
    return 1;
}

// the action titled `title` of the last ask, asked of its server. 1, or 0 where another fix waits
static int symbol_acted(const char *title)
{
    SymbolFixesAsk ask;
    memor.set(&(MemoriaCfg){.dst = &ask, .val = 0, .bytes = EMBED_SIZEOF(ask)});
    ask.act = 1;
    (void)cellul.copy(&(CatenaFinitaCfg){.dst = ask.title, .src = title, .cap = EMBED_SIZEOF(ask.title)});
    (void)cellul.copy(&(CatenaFinitaCfg){.dst = ask.root, .src = command_line_root(), .cap = EMBED_SIZEOF(ask.root)});
    return symbol_fixes_asked(&ask);
}

// The edits of the action that its server answered written into the views, with a notice. An edit of an open text since
// the ask moved the places of the edits, and the action then writes none
static void symbol_act_ended(void)
{
    const SymbolFixesAsk *const ask = &s_fixes.ask;
    char why[ERR_MSG_MAX_LEN] = "";
    VerbaLinea err_msg = {why, EMBED_SIZEOF(why), 0ULL};
    mmgr_line_put(&err_msg, s_fixes.why);
    int done = s_fixes.count;
    const unsigned long long size = platform_text_size(&s_fixes.edits);
    if (done && (size > 0ULL))
    {
        const int same = symbol_is_path(ask->root, command_line_root()) && (symbol_serial() == s_fixes.serial);
        const char *const edits = same ? platform_text_bytes(&s_fixes.edits) : EMBED_NULL;
        unsigned int files = 0u;
        if (!same)
        {
            mmgr_line_put(&err_msg, command_line_message("window-notice.no-code-actions"));
        }
        done = (edits != EMBED_NULL) && (servers_edits_write(&(ServersEditsCfg){.root = ask->root,
                                                                                .text = edits,
                                                                                .size = size,
                                                                                .rows = CLI_VIEW_OPENS_ROWS,
                                                                                .columns = CLI_VIEW_OPENS_COLUMNS,
                                                                                .files_out = &files,
                                                                                .err_msg = &err_msg}) >= 0);
    }
    (void)mmgr_line_finish(&err_msg);
    platform_text_ended(&s_fixes.edits);
    if (!done)
    {
        symbol_noticed("window-edit.quick-fix-did-not", why, 1);
        return;
    }
    symbol_noticed("window-edit.applied", ask->title, 0);
    s_wish |= CLI_SYMBOL_WISH_SHOWN;
}

// The titles of the actions that the server answered as the rows of a menu. The one action of a kind runs at once. A
// view or a cursor that moved since the ask gets no menu
static void symbol_actions_ended(void)
{
    const int count = s_fixes.count;
    if (!symbol_unmoved(&s_fixes.ask.place))
    {
        return;
    }
    if ((count <= 0) || !s_fixes.titled)
    {
        const int known = (count < 0) && s_fixes.known;
        notice_post(&(NoticesCfg){.text = known ? s_fixes.why : command_line_message("window-notice.no-code-actions"),
                                  .failed = 1});
        return;
    }
    // each title ends in place at the end of its line, and is a row of the menu
    char *line = s_fixes.titles;
    menus_own_begin();
    for (int at = 0; at < count; at += 1)
    {
        const char *const found = cellul.chr(&(CatenaFinitaCfg){
            .src = line, .cap = EMBED_SIZEOF(s_fixes.titles) - (embed_word)(line - s_fixes.titles), .byte = '\n'});
        if (found == EMBED_NULL)
        {
            break;
        }
        char *const end = line + (found - line);
        *end = '\0';
        menus_own_row(
            &(MenusCfg){.item = &(CommandLineItem){line, "quick-fix-apply", "", line, "", "", 0, 0, 0, 0, 0u}});
        line = end + 1;
    }
    if ((count == 1) && (s_fixes.ask.only[0] != '\0'))
    {
        (void)symbol_acted(s_fixes.titles);
        return;
    }
    s_wish |= CLI_SYMBOL_WISH_ACTIONS;
}

// the ask that ended shown or applied, and the one that waits begun. 1 where one ended
static int symbol_fixes_ended(void)
{
    if (!s_fixes.going || (EMBED_ATOMIC_LOAD(&s_fixes.ran) == 0u))
    {
        return 0;
    }
    s_fixes.going = 0;
    if (s_fixes.ask.act)
    {
        symbol_act_ended();
    }
    // an ask that waits takes the place of this one's menu
    else if (!s_fixes.waits)
    {
        symbol_actions_ended();
    }
    symbol_fixes_begin();
    return 1;
}

// The actions at the cursor or over the selection asked of the language server of the file. `only` narrows them to one
// kind, EMBED_NULL for each kind. 1, or 0 with a notice
static int symbol_actions(const char *only)
{
    SymbolFixesAsk ask;
    memor.set(&(MemoriaCfg){.dst = &ask, .val = 0, .bytes = EMBED_SIZEOF(ask)});
    if (!symbol_place(&ask.place))
    {
        return 0;
    }
    // the language servers know a file by its whole path, which a view has where a server serves it
    if (!EMBED_CALL(view_full_type.serve, ViewFullTypeCfg, .key = ask.place.key, .full_out = ask.path))
    {
        return symbol_refused("window-notice.no-code-actions");
    }
    const SymbolPlace *const place = &ask.place;
    const int before = (place->anchor.line < place->cursor.line) ||
                       ((place->anchor.line == place->cursor.line) && (place->anchor.col < place->cursor.col));
    const Position from = before ? place->anchor : place->cursor;
    const Position to = before ? place->cursor : place->anchor;
    // a place in a file is far inside what an unsigned int counts
    ask.from = (TextPosition){(unsigned int)from.line, (unsigned int)from.col};
    ask.to = (TextPosition){(unsigned int)to.line, (unsigned int)to.col};
    if (only != EMBED_NULL)
    {
        (void)cellul.copy(&(CatenaFinitaCfg){.dst = ask.only, .src = only, .cap = EMBED_SIZEOF(ask.only)});
    }
    return symbol_fixes_asked(&ask);
}

static int symbol_fixes(const CliViewCommandsCfg *args)
{
    (void)args;
    return symbol_actions(EMBED_NULL);
}

static int symbol_fix(const CliViewCommandsCfg *args)
{
    return symbol_acted(args->words[0]);
}

int cli_symbol_commands_waits(void)
{
    return s_definition.waits || s_fixes.going || cli_references_reading();
}

int cli_symbol_commands_step(void)
{
    const int searched = symbol_searched();
    const int ended = symbol_fixes_ended() || searched;
    if (!s_definition.waits || tree_unwalked())
    {
        return ended;
    }
    s_definition.waits = 0;
    if (symbol_unmoved(&s_definition.place))
    {
        (void)symbol_defined();
    }
    return ended || !s_definition.waits;
}

int cli_symbol_commands_command(const CliViewCommandsCfg *args)
{
    // `least` is the count of the words that the command needs
    static const struct
    {
        const char *name;
        unsigned int least;
        int (*run)(const CliViewCommandsCfg *args);
    } s_commands[] = {
        {"definition", 0u, symbol_definition},
        {"find-all-references", 0u, symbol_references},
        {"peek-call-hierarchy", 0u, symbol_references},
        {"peek-definition", 0u, symbol_definition},
        {"peek-references", 0u, symbol_references},
        {"quick-fix", 0u, symbol_fixes},
        {"quick-fix-apply", 1u, symbol_fix},
        {"rename", 0u, symbol_rename},
        {"show-call-hierarchy", 0u, symbol_references},
    };
    for (unsigned int at = 0u; at < EMBED_SIZEOF(s_commands) / EMBED_SIZEOF(s_commands[0]); at += 1u)
    {
        if (symbol_is(args->name, s_commands[at].name))
        {
            *args->ran_out = (args->count < s_commands[at].least)
                                 ? EMBED_CALL(cli_view_commands.ask, CliViewCommandsCfg, .name = args->name)
                                 : s_commands[at].run(args);
            return 1;
        }
    }
    // the item of a refactoring has the kind of its action
    CommandLineItem item;
    if (!menus_named(&(MenusCfg){.name = args->name, .item = &item}) || (item.action == EMBED_NULL) ||
        (item.action[0] == '\0'))
    {
        return 0;
    }
    *args->ran_out = symbol_actions(item.action);
    return 1;
}

unsigned int cli_symbol_commands_wish_taken(void)
{
    const unsigned int wish = s_wish;
    s_wish = 0u;
    return wish;
}

const CliSymbolPeek *cli_symbol_commands_peek_taken(void)
{
    const int peeks = s_peeks;
    s_peeks = 0;
    return peeks ? &s_peek : EMBED_NULL;
}
