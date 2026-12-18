// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// terminal_tabs.c: the terminal's tabs, on the window's thread. Each tab is a pane as the editor's are. It holds a text
// paged over the tab's file under a key of its own, with a view on it. The view scrolls the file and chooses in it, and
// the window draws from it. The xterm grammar plugin colors it. The tab also holds its shell, and the xterm that writes
// the shell's output into the rows at the text's foot through the pages (xterm.h).
//
// A line that leaves the main screen's top joins the history above the rows where it is. The file is `<number>.log` in
// the folder that the reader's settings name, and it keeps the lines that the settings name. The lines written over it
// go through to it as the output rests and as they mount up. They also go through as the tab closes and as the window
// ends. A tab of that number reads it back as it starts.
//
// Besides the tabs, the terminal holds the tab displayed, and the one beside it in a split panel. Also the one that the
// keys go to, whether the panel is open and takes the keys, and its height. Each step drains every shell, whether its
// tab shows or not. A closed tab waits, with its shell hung up on, until the shell ends before its cell goes.
//
// A shell starts the first time its tab shows. It starts in the folder that its tab last was in, where that is a
// folder, and else in the tree's top folder. One that ended starts again at the next key typed into it.
//
// A printed tab starts no shell. It prints what a command of the window's menus writes, and then the command's end. The
// text comes on a ring from the command's thread, and each step prints what waits.
//
// The terminal stores its place as a value of orior's folder TERMINAL_PLACE_REST_MS after the last change, and as the
// window ends. The place is whether the panel is open, the tab displayed and the one beside it, the height, and each
// tab's number and folder. The terminal reads it back as the window starts.
#include "../../../../includes/terminal/terminal_tabs.h"
#include "../../../../includes/messages/messages.h"
#include "embed_types.h"
#include "../../../../includes/command_line/cli_internal_calls.h"

#include "../../../../includes/pool/pool.h"
#include "../../../../includes/command_line/rings.h"
#include "../editor/pages.h"
#include "../../../../includes/editor/view.h"
#include "../../../../includes/machine/state.h"
#include "../../../../includes/plugins/plugins.h"
#include "../../../../includes/text/text.h"
#include "ascii_persona_bitorum/ascii_persona_bitorum.h"
#include "keys.h"

// the panel's height at first, in pixels at a scale of one. The max tabs, and the max closed tabs that wait for their
// shells to end. How long the window's end waits for every shell, the max bytes that a paste sends, and the max bytes
// that a key sends. The head of a tab's key, and the ending of a tab's file.
//
// The settings' keys of the folder that holds the files and of the lines that each keeps. With them go orior's folder
// and the lines that apply where the settings name none. How long after the output rests, and after how many edits, the
// lines written over a file go through to it. The bytes of a file's tail read for its empty lines. Last, the key of the
// stored place, and how long after the last change the place goes into the store
#define TERMINAL_HEIGHT 256u
#define TERMINAL_TABS_MAX 32u
#define TERMINAL_CLOSING 16u
#define TERMINAL_END_MS 2000ULL
#define TERMINAL_PASTE_MAX (1024u * 1024u)
#define TERMINAL_KEY_BYTES 32u
#define TERMINAL_KEY_HEAD "terminal:"
#define TERMINAL_FILE_ENDING ".log"
#define TERMINAL_FOLDER_KEY "terminal.folder"
#define TERMINAL_LINES_KEY "terminal.lines"
#define TERMINAL_FOLDER "terminals"
#define TERMINAL_LINES_DEFAULT 10000ULL
#define TERMINAL_WRITE_REST_MS 1000ULL
#define TERMINAL_WRITE_EDITS 2048ULL
#define TERMINAL_TAIL_BYTES 4096ULL
#define TERMINAL_PLACE_KEY "terminal.place"
#define TERMINAL_PLACE_REST_MS 800ULL

// the max words of a program that a tab runs in place of the reader's shell, the program among them. Also the max bytes
// of the words with their ends
#define TERMINAL_RUN_WORDS 32u
#define TERMINAL_RUN_BYTES 4096u

// a tab with a shell, a printed tab whose command runs, and a printed tab whose command ended
#define TERMINAL_SHELL 0u
#define TERMINAL_PRINTING 1u
#define TERMINAL_PRINTED 2u

// One tab: its xterm, which knows where in the text its rows and its history are, and its shell. Also whether the xterm
// has a size yet, and whether its text is in the store with its view open. Also its number, which names its key and its
// file, the key, and the file's path. Then the lines the file keeps, and the clock's reading when the shell last wrote.
// Then the folder that its shell last reported, or the one read back for it, empty for none.
//
// Last, the program and its words that the tab runs in place of the reader's shell. They are the texts, and the words
// that point into them with NULL after the last. The first is NULL where the tab runs the reader's shell. A printed tab
// holds the name of its command there, and its shell never starts. Its mark goes from TERMINAL_PRINTING as its command
// starts to TERMINAL_PRINTED as the command ends
typedef struct
{
    CliTerminalXterm xterm;
    CliTerminalShell shell;
    unsigned int printed;
    int sized;
    int stored;
    unsigned int number;
    char key[TERMINAL_KEY_BYTES];
    char path[CLI_PATH_MAX_LEN];
    unsigned long long retain;
    unsigned long long wrote_ms;
    char folder[CLI_PATH_MAX_LEN];
    char run_text[TERMINAL_RUN_BYTES];
    const char *run[TERMINAL_RUN_WORDS + 1u];
} TerminalTab;

// The terminal: its tabs, TERMINAL_TABS_MAX at max. Each is one of as many fixed places outside the pool, which punch
// no hole in the persistent tier. Also the closed tabs whose shells did not end yet. Then the tab displayed, the one
// beside it, the one the keys go to and the one the pointer chooses in, each -1 for none. Then whether the panel is
// open and whether it takes the keys, and its height. Then the columns and rows that the window last sized its two
// views to, 0 before it sized them.
//
// Also the clock's reading when the terminal stored the place, 0 for none. Also whether the terminal read the place
// back, since nothing goes into the store before that. Last, the tree's top folder that a shell with no folder of its
// own starts in
typedef struct
{
    TerminalTab *tab[TERMINAL_TABS_MAX];
    unsigned int tabs;
    TerminalTab *closing[TERMINAL_CLOSING];
    unsigned int closings;
    int displayed;
    int beside;
    int focused;
    int choosing;
    int open;
    int keys;
    unsigned int height;
    unsigned int columns[2];
    unsigned int rows[2];
    unsigned long long place_ms;
    int restored;
    const char *root;
} TerminalModel;

static TerminalModel s_terminal = {
    .displayed = -1, .beside = -1, .focused = -1, .choosing = -1, .height = TERMINAL_HEIGHT};
static TerminalTab s_tab_places[TERMINAL_TABS_MAX];
static unsigned char s_tab_taken[TERMINAL_TABS_MAX];

// A print on its way: the number of its tab, whether it is the end of the command, with its code, and its text's
// bytes. The text follows the record in the print's movable cell
typedef struct
{
    unsigned int number;
    int ended;
    long long code;
    unsigned long long length;
} TerminalPrint;

// The ring of the prints, its places the printed part of the rings block, positioned as the terminal restores. Its
// turnstiles, zeros at rest, and the next ticket that a thread takes. The next ticket that the window's thread pops,
// which that thread alone touches. The wake that a thread sleeps on while every place is in flight, and the wake of the
// window's thread. Last, 1 once the terminal ended, after which a print goes nowhere
static EmbedTicketRing s_prints = {.mask = (1u << CLI_TERMINAL_PRINTED_SHIFT) - 1u};
static EmbedTurnstiles s_prints_turnstiles;
static embed_atomic_u32 s_prints_ticket;
static embed_u32 s_prints_taken;
static CliWake s_prints_room = CLI_WAKE_INIT;
static void (*s_prints_woken)(void);
static embed_atomic_u32 s_prints_closed;

typedef struct
{
    int at;
    int taken_out;
    unsigned int view;
    TerminalTab *tab;
    const char *bytes;
    unsigned long long size;
    unsigned long long first;
    unsigned int columns;
    unsigned long long row;
    unsigned long long column;
    unsigned int clicks;
    int shift;
    unsigned int pointer;
    int on;
    const char *place;
    VerbaLinea *out;
    unsigned int number;
    unsigned long long *read_at;
    char *folder_out;
    unsigned long long *retain_out;
    const char *path;
    const char *key;
    const TerminalTab *tab_read;
    const TerminalPrint *print;
} TerminalCtx;

// a tab's place made free as the tab goes
static void terminal_tab_freed(const TerminalCtx *args)
{
    s_tab_taken[args->tab_read - s_tab_places] = 0u;
}

// the terminal's place stored TERMINAL_PLACE_REST_MS after this change where no other comes before then
EMBED_INLINE void terminal_dirty(void)
{
    s_terminal.place_ms = cli_clock_milliseconds() + TERMINAL_PLACE_REST_MS;
}

// the tab the view `view` shows, 0 the one displayed and 1 the one beside it: -1 for none
EMBED_INLINE int terminal_viewed(const TerminalCtx *args)
{
    return (args->view == 0u) ? s_terminal.displayed : s_terminal.beside;
}

// the tab the keys go to, else the one displayed, else the first: -1 where there are none
EMBED_INLINE int terminal_target(void)
{
    if (s_terminal.focused >= 0)
    {
        return s_terminal.focused;
    }
    // Each call that adds a tab shows it or picks the tab displayed, and a close picks one too. Thus a terminal with
    // no tab displayed and none with the keys has no tab
    return (s_terminal.displayed >= 0) ? s_terminal.displayed // GCOVR_EXCL_BR_WITHOUT_HIT: 1/2
                                       : ((s_terminal.tabs != 0u) ? 0 : -1);
}

// the last folder of the path `place` put after `out`: 1, or 0 where the path has none
EMBED_INLINE int terminal_folder(const TerminalCtx *args)
{
    const char *const place = args->place;
    const unsigned long long length = cellul.len(&(CatenaFinitaCfg){.src = place, .cap = CLI_PATH_MAX_LEN});
    const unsigned long long end =
        length - cellul.span_last(&(CatenaFinitaCfg){.src = place, .cap = length, .other = "/\\"});
    const unsigned long long start =
        end - cellul.span_not_last(&(CatenaFinitaCfg){.src = place, .cap = end, .other = "/\\"});
    mmgr_line_put_n(args->out, place + start, end - start);
    return end > start;
}

// the folder that the shell of `tab` starts in, put after `out`. It is the tab's folder where it is one, as written.
// Where Git's bash wrote it as /d/rest, it is d:/rest. 1, or 0 where neither is a folder and the shell starts in the
// tree's top
EMBED_INLINE int terminal_start_folder(const TerminalCtx *args)
{
    const char *const folder = args->tab->folder;
    if (folder[0] == '\0')
    {
        return 0;
    }
    if (EMBED_CALL(query_path_seconds_internal.is_folder, QueryPathSecondsCtx, .path = folder))
    {
        mmgr_line_put(args->out, folder);
        return mmgr_line_ok(args->out);
    }
    // Explicit cast reads the byte as its code point
    const int character = ascii.in(&(AsciiCfg){.type = MMGR_ASCII_ALPHA, .byte = (embed_u8)folder[1]});
    if ((folder[0] != '/') || !character || ((folder[2] != '/') && (folder[2] != '\0')))
    {
        return 0;
    }
    const unsigned long long began = args->out->at;
    mmgr_line_ch(args->out, folder[1]);
    mmgr_line_ch(args->out, ':');
    mmgr_line_put(args->out, (folder[2] == '/') ? (folder + 2) : "/");
    const unsigned long long length = args->out->at;
    // The drive's form takes as many bytes as the folder, or three for a drive alone. The line holds a folder's room,
    // and so the form always fits
    const int folder_found =
        mmgr_line_ok(args->out) && (mmgr_line_finish(args->out) != 0ULL) && // GCOVR_EXCL_BR_WITHOUT_HIT: 2/4
        EMBED_CALL(query_path_seconds_internal.is_folder, QueryPathSecondsCtx, .path = args->out->out + began);
    args->out->at = folder_found ? length : began;
    return folder_found;
}

// the tab's view scrolled to the line `first` at its top
EMBED_INLINE void terminal_scroll(const TerminalCtx *args)
{
    const CliViewInput scrolled = {.type = CLI_VIEW_SCROLL, .top = args->first};
    char why[CLI_ERR_MSG_MAX_LEN];
    VerbaLinea err_msg = {why, sizeof(why), 0ULL};
    (void)EMBED_CALL(cli_view_input_table.input, CliViewInputCfg, .key = args->tab->key, .input = &scrolled,
                     .err_msg = &err_msg);
}

// whether the tab's view is on the screen that the xterm draws on and goes with the output. It shows no scroll back
// over the lines above it
EMBED_INLINE int terminal_follows(const TerminalCtx *args)
{
    return args->tab->stored && (cli_view_top(&(CliViewAtCfg){.key = args->tab->key}) >= args->tab->xterm.base);
}

// the folder of the tabs' files, into `folder_out`, and the lines that each keeps, into `retain_out`, as the reader's
// settings name them. Where they name none, they are orior's own folder's TERMINAL_FOLDER and TERMINAL_LINES_DEFAULT.
// The call writes each into the settings. Thus its line is among the preferences. 1, or 0 where the call does not know
// orior's folder
EMBED_INLINE int terminal_settings(const TerminalCtx *args)
{
    char home[CLI_PATH_MAX_LEN];
    if (!EMBED_CALL(cli_folder_internal.home_folder, CliFolderCtx, .folder_out = home))
    {
        return 0;
    }
    CliStateEntries entries =
        cli_state_entries_alloc(&(CliStateEntriesCfg){.folder = home, .owner = g_cli_terminal_owner});
    char why[CLI_ERR_MSG_MAX_LEN];
    VerbaLinea err_msg = {why, sizeof(why), 0ULL};
    const char *const folder = cli_state_entry_value(&(CliStateEntryCfg){
        .entries = &entries, .key = TERMINAL_FOLDER_KEY, .out = args->folder_out, .capacity = CLI_PATH_MAX_LEN});
    if ((folder == NULL) || (folder[0] == '\0'))
    {
        VerbaLinea line = {args->folder_out, CLI_PATH_MAX_LEN, 0ULL};
        mmgr_line_put(&line, home);
        mmgr_line_put(&line, "/" TERMINAL_FOLDER);
        (void)mmgr_line_finish(&line);
        (void)cli_state_value_save(&(CliStateValueCfg){
            .folder = home, .key = TERMINAL_FOLDER_KEY, .value = args->folder_out, .err_msg = &err_msg});
    }
    char lines_text[32];
    const char *const lines = cli_state_entry_value(&(CliStateEntryCfg){
        .entries = &entries, .key = TERMINAL_LINES_KEY, .out = lines_text, .capacity = sizeof(lines_text)});
    unsigned long long retain = 0ULL;
    // Explicit cast reads the byte as its code point
    for (unsigned long long at = 0ULL;
         (lines != NULL) && ascii.in(&(AsciiCfg){.type = MMGR_ASCII_NUM, .byte = (embed_u8)lines[at]}); at += 1ULL)
    {
        // a digit's value is below 10
        retain = (retain * 10ULL) + (unsigned long long)(lines[at] - '0');
    }
    if (retain == 0ULL)
    {
        retain = TERMINAL_LINES_DEFAULT;
        VerbaLinea line = {lines_text, sizeof(lines_text), 0ULL};
        mmgr_line_decimal(&line, retain, 1u);
        (void)mmgr_line_finish(&line);
        err_msg.at = 0ULL;
        (void)cli_state_value_save(
            &(CliStateValueCfg){.folder = home, .key = TERMINAL_LINES_KEY, .value = lines_text, .err_msg = &err_msg});
    }
    *args->retain_out = retain;
    cli_state_entries_release(&(CliStateEntriesCfg){.entries = &entries});
    return 1;
}

// the empty lines at the end of the file at `path`, of `size` bytes, counted off its last TERMINAL_TAIL_BYTES. The
// result is the line ends that end it, one for each empty line, none where it does not end in one
EMBED_INLINE unsigned long long terminal_file_empty_tail(const TerminalCtx *args)
{
    unsigned char tail[TERMINAL_TAIL_BYTES];
    const unsigned long long count = (args->size < sizeof(tail)) ? args->size : sizeof(tail);
    unsigned long long got = 0ULL;
    if ((count == 0ULL) ||
        !EMBED_CALL(cli_path_from_internal.file_read_at, CliPathFromCtx, .path = args->path, .from = args->size - count,
                    .bytes_bytes = tail, .count_u64 = count, .got = &got))
    {
        return 0ULL;
    }
    return memor.run_last(&(MemoriaCfg){.src = tail, .bytes = got, .val = (unsigned char)'\n'});
}

// the paged text under `key`: the call waits on it until its index read its file whole
EMBED_INLINE void terminal_indexed(const TerminalCtx *args)
{
    unsigned long long lines = 0ULL;
    (void)EMBED_CALL(cli_pages.whole, CliPagesCfg, .key = args->key, .lines = &lines);
}

// the tab's file opened as its text, paged, and its view opened on it. The call makes the file where it is not, and
// ends it with a line end. It then ends it with one empty line for each of the xterm's rows, and reads back those it
// ends in as the rows. The lines above the rows are the history. The lines read back are above the rows and not on
// them, because a pseudo-console clears its screen as its shell starts
EMBED_INLINE void terminal_store(const TerminalCtx *args)
{
    TerminalTab *const tab = args->tab;
    char folder[CLI_PATH_MAX_LEN];
    // The fit stores a tab's text only as it first sizes the tab's xterm, and that size always takes. Thus the tab is
    // never stored here yet
    if (tab->stored || // GCOVR_EXCL_BR_WITHOUT_HIT: 1/4
        !EMBED_CALL(terminal_settings, TerminalCtx, .folder_out = folder, .retain_out = &tab->retain))
    {
        return;
    }
    (void)EMBED_CALL(cli_words_err_msg_internal.private_folder_init, CliWordsErrMsgCtx, .folder = folder);
    VerbaLinea path = {tab->path, sizeof(tab->path), 0ULL};
    mmgr_line_put(&path, folder);
    mmgr_line_ch(&path, '/');
    mmgr_line_decimal(&path, tab->number, 1u);
    mmgr_line_put(&path, TERMINAL_FILE_ENDING);
    if (mmgr_line_finish(&path) == 0ULL)
    {
        return;
    }
    unsigned long long size = 0ULL;
    if (!EMBED_CALL(cli_path_size_internal.file_size, CliPathSizeCtx, .path = tab->path, .size_pointer = &size))
    {
        (void)EMBED_CALL(cli_path_bytes_internal.file_append, CliPathBytesCtx, .path = tab->path, .bytes = "",
                         .size = 0ULL, .fresh = 1);
        size = 0ULL;
    }
    unsigned long long empty = EMBED_CALL(terminal_file_empty_tail, TerminalCtx, .path = tab->path, .size = size);
    if ((size != 0ULL) && (empty == 0ULL))
    {
        (void)EMBED_CALL(cli_path_bytes_internal.file_append, CliPathBytesCtx, .path = tab->path, .bytes = "\n",
                         .size = 1ULL, .fresh = 0);
        empty = 1ULL;
    }
    const unsigned int rows = tab->xterm.rows;
    // a file of no bytes is one empty line, a row already
    empty = (size == 0ULL) ? 1ULL : empty;
    char ends[64];
    memor.set(&(MemoriaCfg){.dst = ends, .val = '\n', .bytes = sizeof(ends)});
    for (unsigned long long left = (rows > empty) ? (rows - empty) : 0ULL; left > 0ULL;)
    {
        const unsigned long long run = (left < sizeof(ends)) ? left : sizeof(ends);
        (void)EMBED_CALL(cli_path_bytes_internal.file_append, CliPathBytesCtx, .path = tab->path, .bytes = ends,
                         .size = run, .fresh = 0);
        left -= run;
    }
    VerbaLinea key = {tab->key, sizeof(tab->key), 0ULL};
    mmgr_line_put(&key, TERMINAL_KEY_HEAD);
    mmgr_line_decimal(&key, tab->number, 1u);
    (void)mmgr_line_finish(&key);
    char why[CLI_ERR_MSG_MAX_LEN];
    VerbaLinea err_msg = {why, sizeof(why), 0ULL};
    char shape_text[128];
    VerbaLinea shape = {shape_text, sizeof(shape_text), 0ULL};
    if (!EMBED_CALL(cli_pages_path.open, CliPagesPathCfg, .key = tab->key, .path = tab->path, .out = &shape,
                    .err_msg = &err_msg))
    {
        return;
    }
    EMBED_CALL(terminal_indexed, TerminalCtx, .key = tab->key);
    unsigned long long lines = 0ULL;
    int whole = 0;
    (void)EMBED_CALL(cli_pages.count, CliPagesCfg, .key = tab->key, .lines = &lines, .whole = &whole);
    const int stored =
        EMBED_CALL(cli_document_key_from.page, CliDocumentKeyFromCfg, .key = tab->key, .from = 0ULL, .to = ~0ULL) &&
        EMBED_CALL(cli_view_table.open, CliViewCfg, .key = tab->key, .path = "");
    if (!stored)
    {
        EMBED_CALL(cli_document.release, CliDocumentCfg, .key = tab->key);
        EMBED_CALL(cli_pages.release, CliPagesCfg, .key = tab->key);
        return;
    }
    tab->stored = 1;
    tab->wrote_ms = 0ULL;
    // the xterm's rows are the file's last, the history every line above them
    const unsigned long long history = (lines > rows) ? (lines - rows) : 0ULL;
    (void)EMBED_CALL(cli_terminal_xterm_size.init, CliTerminalXtermSizeCfg, .xterm = &tab->xterm,
                     .columns = tab->xterm.columns, .rows = rows, .key = tab->key, .paged = 1, .history = history,
                     .folder = tab->folder, .folder_size = sizeof(tab->folder));
    err_msg.at = 0ULL;
    // the text colored by the xterm grammar plugin, as a file is by its language's
    char grammar[CLI_NAME_MAX_LEN];
    grammar[0] = '\0';
    if (!EMBED_CALL(cli_plugins_id_key.grammar_store, CliPluginsIdKeyCfg, .id = "xterm", .key = grammar,
                    .err_msg = &err_msg))
    {
        grammar[0] = '\0';
    }
    (void)EMBED_CALL(cli_document_key_grammar.colored_by, CliDocumentKeyGrammarCfg, .key = tab->key,
                     .grammar = grammar);
    const CliViewInput sized = {.type = CLI_VIEW_SIZE, .rows = rows, .columns = tab->xterm.columns};
    err_msg.at = 0ULL;
    (void)EMBED_CALL(cli_view_input_table.input, CliViewInputCfg, .key = tab->key, .input = &sized,
                     .err_msg = &err_msg);
    EMBED_CALL(terminal_scroll, TerminalCtx, .tab = tab, .first = history);
}

// the lines written over the tab's file go through to it. First the call takes out the history beyond the lines the
// file keeps. Then it reads the file afresh whole, and scrolls the view with the screen where it went with it
EMBED_INLINE void terminal_written_through(const TerminalCtx *args)
{
    TerminalTab *const tab = args->tab;
    // An xterm counts its edits only in a text that it writes into, which it has once the store opens its tab. The
    // close checks the store itself. Thus each call finds the tab stored
    // GCOVR_EXCL_START
    if (!tab->stored)
    {
        return;
    }
    // GCOVR_EXCL_STOP
    const int follows = EMBED_CALL(terminal_follows, TerminalCtx, .tab = tab);
    const unsigned long long dropped = EMBED_CALL(cli_terminal_xterm_retain.trim, CliTerminalXtermRetainCfg,
                                                  .xterm = &tab->xterm, .retain = tab->retain);
    if ((dropped != 0ULL) && follows)
    {
        EMBED_CALL(terminal_scroll, TerminalCtx, .tab = tab, .first = tab->xterm.base);
    }
    char why[CLI_ERR_MSG_MAX_LEN];
    VerbaLinea err_msg = {why, sizeof(why), 0ULL};
    char shape_text[128];
    VerbaLinea shape = {shape_text, sizeof(shape_text), 0ULL};
    if (EMBED_CALL(cli_pages_path.save, CliPagesPathCfg, .key = tab->key, .out = &shape, .err_msg = &err_msg))
    {
        EMBED_CALL(terminal_indexed, TerminalCtx, .key = tab->key);
    }
    tab->xterm.edits = 0ULL;
}

// the tab's view closed and its text let go, after its lines go through to it. Where `on` is 1, the call removes its
// file. Where it is 0, the call leaves it for a tab of its number to read back
EMBED_INLINE void terminal_unstore(const TerminalCtx *args)
{
    TerminalTab *const tab = args->tab;
    if (!tab->stored)
    {
        return;
    }
    if (!args->on)
    {
        EMBED_CALL(terminal_written_through, TerminalCtx, .tab = tab);
    }
    EMBED_CALL(cli_view_table.close, CliViewCfg, .key = tab->key);
    EMBED_CALL(cli_document.release, CliDocumentCfg, .key = tab->key);
    EMBED_CALL(cli_pages.release, CliPagesCfg, .key = tab->key);
    tab->stored = 0;
    if (args->on)
    {
        EMBED_CALL(query_path_seconds_internal.remove, QueryPathSecondsCtx, .path = tab->path);
    }
}

// The span of a selection: its first place and the place after its end
typedef struct
{
    CliPosition from;
    CliPosition to;
} TerminalCopied;

// one run of plain text written into the clipboard's units
static void terminal_run_copied(const CliEachTextLengthCfg *args)
{
    (void)cli_clipboard_units_append_text(&(CliSizeTextCtx){.size = args->length, .text = args->text});
}

// the selection's span of the lines the document gives written to the clipboard
static void terminal_copied(const CliEachTextLengthCfg *args)
{
    const TerminalCopied *const span = (const TerminalCopied *)args->context;
    const char *const text = args->text;
    const unsigned long long size = args->length;
    // the bytes from the unit of `from` on its line up to the unit of `to` on its own. The call counts each line's
    // units from its start, and a character past the basic plane counts as two
    unsigned long long start = size;
    unsigned long long end = size;
    unsigned long long line = span->from.line;
    unsigned long long units = 0ULL;
    unsigned long long at = 0ULL;
    // the loop ends at its break alone, since only the break sets the end
    while (end == size) // GCOVR_EXCL_BR_WITHOUT_HIT: 1/2
    {
        start = ((start == size) && (line == span->from.line) && (units == span->from.col)) ? at : start;
        if (((line == span->to.line) && (units >= span->to.col)) || (at >= size))
        {
            end = at;
            break;
        }
        unsigned long long consumed = 0ULL;
        const unsigned int character = (text[at] == '\n')
                                           ? (unsigned int)'\n'
                                           : EMBED_CALL(cli_text_at.character, CliTextAtCfg, .text = text, .size = size,
                                                        .at = at, .length = &consumed);
        units = (character == (unsigned int)'\n') ? 0ULL : (units + ((character >= 0x10000u) ? 2ULL : 1ULL));
        line += (character == (unsigned int)'\n') ? 1ULL : 0ULL;
        at += (consumed != 0ULL) ? consumed : 1ULL;
    }
    // The SGR sequences the text carries for its colors are no characters of the copy. Each run between them goes
    // straight into the clipboard's own units. A byte of UTF-8 makes one unit at most. The span's bytes are thus a
    // bound on the units
    const unsigned long long length = (end > start) ? (end - start) : 0ULL;
    if (!cli_clipboard_units_take(&(CliClipboardUnitsCtx){.count = length, .breaks = 0ULL}))
    {
        return;
    }
    EMBED_CALL(cli_terminal_xterm_plain_each, CliTerminalXtermPlainEachCfg, .text = text + start, .size = length,
               .each = terminal_run_copied, .context = NULL);
    (void)cli_clipboard_units_put(&(CliClipboardUnitsCtx){.count = 0ULL});
}

// the selection of the tab's view written to the clipboard, and the selection let go. 1, or 0 where the selection holds
// no text
EMBED_INLINE int terminal_copy(const TerminalCtx *args)
{
    const TerminalTab *const tab = args->tab;
    CliPosition cursor = {0ULL, 0ULL};
    CliPosition anchor = {0ULL, 0ULL};
    if ((tab == NULL) || !tab->stored ||
        !EMBED_CALL(cli_view_cursor_table.cursor, CliViewCursorCfg, .key = tab->key, .cursor = &cursor,
                    .anchor = &anchor) ||
        ((cursor.line == anchor.line) && (cursor.col == anchor.col)))
    {
        return 0;
    }
    const int forward = (anchor.line < cursor.line) || ((anchor.line == cursor.line) && (anchor.col < cursor.col));
    const CliPosition from = forward ? anchor : cursor;
    const CliPosition to = forward ? cursor : anchor;
    const TerminalCopied span = {from, to};
    char state[8];
    if (!EMBED_CALL(cli_document_key.lines_each, CliDocumentKeyCfg, .key = tab->key, .first = from.line,
                    .last = to.line, .state = state, .capacity = sizeof(state), .each = terminal_copied,
                    .context = (void *)&span))
    {
        return 0;
    }
    const CliViewInput placed = {.type = CLI_VIEW_POSITION, .row = cursor.line, .column = cursor.col};
    char why[CLI_ERR_MSG_MAX_LEN];
    VerbaLinea err_msg = {why, sizeof(why), 0ULL};
    (void)EMBED_CALL(cli_view_input_table.input, CliViewInputCfg, .key = tab->key, .input = &placed,
                     .err_msg = &err_msg);
    terminal_dirty();
    return 1;
}

// the shell of `tab` started in its folder, or the tree's top where it has none. Or why it could not start, printed on
// its xterm
EMBED_INLINE void terminal_start(const TerminalCtx *args)
{
    TerminalTab *const tab = args->tab;
    char folder[CLI_PATH_MAX_LEN];
    VerbaLinea folder_line = {folder, sizeof(folder), 0ULL};
    const int own_folder = EMBED_CALL(terminal_start_folder, TerminalCtx, .tab = tab, .out = &folder_line) &&
                           (mmgr_line_finish(&folder_line) != 0ULL);
    char why[CLI_ERR_MSG_MAX_LEN];
    VerbaLinea err_msg = {why, sizeof(why), 0ULL};
    mmgr_line_put(&err_msg, "\r\n");
    if (!EMBED_CALL(cli_terminal_shell.start, CliTerminalShellCfg, .shell = &tab->shell, .xterm = &tab->xterm,
                    .words = (tab->run[0] != NULL) ? tab->run : NULL, .folder = own_folder ? folder : s_terminal.root,
                    .err_msg = &err_msg))
    {
        mmgr_line_put(&err_msg, "\r\n");
        EMBED_CALL(cli_terminal_xterm_bytes.write, CliTerminalXtermBytesCfg, .xterm = &tab->xterm,
                   .bytes = (const unsigned char *)why, .size = mmgr_line_ok(&err_msg) ? err_msg.at : 0ULL);
    }
    terminal_dirty();
}

// the tab that the view `view` shows, sized as the window said the view is. The call tells its shell, and sizes its
// text's rows and view with it. It stores its text the first time. Where the panel is open, it starts a shell that
// never started
EMBED_INLINE void terminal_fit(const TerminalCtx *args)
{
    const int at = EMBED_CALL(terminal_viewed, TerminalCtx, .view = args->view);
    const unsigned int columns = s_terminal.columns[args->view];
    const unsigned int rows = s_terminal.rows[args->view];
    if ((at < 0) || (columns == 0u) || (rows == 0u))
    {
        return;
    }
    TerminalTab *const tab = s_terminal.tab[at];
    const int follows = EMBED_CALL(terminal_follows, TerminalCtx, .tab = tab);
    if (!tab->sized)
    {
        // the call stores the text that the xterm writes into once it knows its rows, which sets where it writes. A
        // folder that the shell reports goes into the tab's own
        tab->sized = EMBED_CALL(cli_terminal_xterm_size.init, CliTerminalXtermSizeCfg, .xterm = &tab->xterm,
                                .columns = columns, .rows = rows, .key = NULL, .history = 0ULL, .folder = tab->folder,
                                .folder_size = sizeof(tab->folder));
        EMBED_CALL(terminal_store, TerminalCtx, .tab = tab);
    }
    else if (((tab->xterm.columns != columns) || (tab->xterm.rows != rows)) &&
             EMBED_CALL(cli_terminal_xterm_size.resize, CliTerminalXtermSizeCfg, .xterm = &tab->xterm,
                        .columns = columns, .rows = rows))
    {
        EMBED_CALL(cli_terminal_shell.resize, CliTerminalShellCfg, .shell = &tab->shell, .xterm = &tab->xterm);
        const CliViewInput sized = {.type = CLI_VIEW_SIZE, .rows = rows, .columns = columns};
        char why[CLI_ERR_MSG_MAX_LEN];
        VerbaLinea err_msg = {why, sizeof(why), 0ULL};
        (void)EMBED_CALL(cli_view_input_table.input, CliViewInputCfg, .key = tab->key, .input = &sized,
                         .err_msg = &err_msg);
        if (follows)
        {
            EMBED_CALL(terminal_scroll, TerminalCtx, .tab = tab, .first = tab->xterm.base);
        }
    }
    // the xterm's size always takes, and so the tab has its size here
    if (tab->sized && s_terminal.open && (tab->printed == TERMINAL_SHELL) && // GCOVR_EXCL_BR_WITHOUT_HIT: 1/8
        (tab->shell.state == CLI_TERMINAL_SHELL_IDLE))
    {
        EMBED_CALL(terminal_start, TerminalCtx, .tab = tab);
    }
    terminal_dirty();
}

// both views fitted
EMBED_INLINE void terminal_fit_all(void)
{
    EMBED_CALL(terminal_fit, TerminalCtx, .view = 0u);
    EMBED_CALL(terminal_fit, TerminalCtx, .view = 1u);
}

// a tab added after the rest, with its shell not started. Its number is `number`, or where that is 0, the least that no
// other tab has. The call returns its place, or -1 where it could get no cell for it
EMBED_INLINE int terminal_add(const TerminalCtx *args)
{
    // a free place for the tab. The closed places that wait for their shells hold theirs. Thus the places bound the
    // open and closed tabs together
    const unsigned char *const free_place =
        memor.chr(&(MemoriaCfg){.src = s_tab_taken, .bytes = TERMINAL_TABS_MAX, .val = 0u});
    // the place lies in the table, whose places an unsigned int counts
    const unsigned int place =
        (free_place != NULL) ? (unsigned int)(free_place - s_tab_taken) : (unsigned int)TERMINAL_TABS_MAX;
    if ((s_terminal.tabs == TERMINAL_TABS_MAX) || (place == TERMINAL_TABS_MAX))
    {
        return -1;
    }
    s_tab_taken[place] = 1u;
    TerminalTab *const tab = &s_tab_places[place];
    memor.set(&(MemoriaCfg){.dst = tab, .val = 0, .bytes = sizeof(*tab)});
    unsigned int number = 0u;
    int taken = args->number == 0u;
    while (taken)
    {
        number += 1u;
        taken = 0;
        for (unsigned int at = 0u; at < s_terminal.tabs; at += 1u)
        {
            taken = taken || (s_terminal.tab[at]->number == number);
        }
    }
    tab->number = (args->number != 0u) ? args->number : number;
    s_terminal.tab[s_terminal.tabs] = tab;
    s_terminal.tabs += 1u;
    terminal_dirty();
    // the tabs are far fewer than an int counts
    return (int)s_terminal.tabs - 1;
}

// the keys sent to the shell of the tab `at`
EMBED_INLINE void terminal_focus(const TerminalCtx *args)
{
    s_terminal.focused = args->at;
    s_terminal.keys = 1;
    terminal_fit_all();
}

// the panel opened, with a tab where there is none, and its shells started as they show. It takes the keys where `on`
// is 2. Where `on` is 0, the call closes it and lets the keys go
EMBED_INLINE void terminal_toggle(const TerminalCtx *args)
{
    s_terminal.open = args->on != 0;
    terminal_dirty();
    if (!s_terminal.open)
    {
        s_terminal.keys = 0;
        return;
    }
    if (s_terminal.tabs == 0u)
    {
        s_terminal.displayed = EMBED_CALL(terminal_add, TerminalCtx, .number = 0u);
        s_terminal.focused = s_terminal.displayed;
    }
    if (args->on == 2)
    {
        EMBED_CALL(terminal_focus, TerminalCtx, .at = terminal_target());
        return;
    }
    terminal_fit_all();
}

// the tab `at` displayed: in the place of the one the keys go to in a split panel, else alone. The panel is open and
// takes the keys
EMBED_INLINE void terminal_show(const TerminalCtx *args)
{
    if ((args->at != s_terminal.displayed) && (args->at != s_terminal.beside))
    {
        if ((s_terminal.beside >= 0) && (s_terminal.focused == s_terminal.beside))
        {
            s_terminal.beside = args->at;
        }
        else
        {
            s_terminal.displayed = args->at;
        }
    }
    EMBED_CALL(terminal_toggle, TerminalCtx, .on = 1);
    EMBED_CALL(terminal_focus, TerminalCtx, .at = args->at);
}

// a place `at` among the tabs after the call takes out the tab at `taken_out`. It stays the same where it was before
// it, one less after it, and -1 for the tab taken out or none
EMBED_INLINE int terminal_after(const TerminalCtx *args)
{
    const int out = args->taken_out;
    return ((args->at < 0) || (args->at == out)) ? -1 : ((args->at > out) ? (args->at - 1) : args->at);
}

// a tab whose shell got the hang up, drained until the shell ends or the window's end waits no longer. The call lets
// its cell go once it ends
EMBED_INLINE void terminal_wait_free(const TerminalCtx *args)
{
    const unsigned long long last_ms = cli_clock_milliseconds() + TERMINAL_END_MS;
    CliWake pause = CLI_WAKE_INIT;
    while ((args->tab->shell.state == CLI_TERMINAL_SHELL_RUNNING) && (cli_clock_milliseconds() < last_ms))
    {
        (void)EMBED_CALL(cli_terminal_shell.drain, CliTerminalShellCfg, .shell = &args->tab->shell, .xterm = NULL,
                         .now_ms = cli_clock_milliseconds());
        // No system wait reads the pipe of a pseudo-terminal on each system, and so the drain looks again after a
        // pause. While the program runs, the system's wait on it is the pause, and the end of the shell ends it at once
        if (!args->tab->shell.ended && (args->tab->shell.spawned.process != 0ULL))
        {
            (void)platform_program_ended_within(&args->tab->shell.spawned, CLI_TERMINAL_LOOK_MS * 1000ULL);
        }
        else
        {
            (void)EMBED_CALL(cli_wake_internal.wake_wait_for, CliWakeCtx, .wake = &pause,
                             .milliseconds_u64 = CLI_TERMINAL_LOOK_MS);
        }
    }
    if (args->tab->shell.state != CLI_TERMINAL_SHELL_RUNNING)
    {
        EMBED_CALL(terminal_tab_freed, TerminalCtx, .tab_read = args->tab);
    }
}

// the tab `at` closed, its view and text let go, and its history removed where `on` is 1. The call hangs up on its
// shell, and lets its cell go once the shell ends. The last tab closed closes the panel, and a fresh one waits in its
// place
EMBED_INLINE void terminal_close(const TerminalCtx *args)
{
    // the tab is among the tabs
    const unsigned int out = (unsigned int)args->at;
    TerminalTab *const tab = s_terminal.tab[out];
    EMBED_CALL(terminal_unstore, TerminalCtx, .tab = tab, .on = args->on);
    EMBED_CALL(cli_terminal_shell.end, CliTerminalShellCfg, .shell = &tab->shell, .now_ms = cli_clock_milliseconds());
    if (tab->shell.state != CLI_TERMINAL_SHELL_RUNNING)
    {
        EMBED_CALL(terminal_tab_freed, TerminalCtx, .tab_read = tab);
    }
    else if (s_terminal.closings < TERMINAL_CLOSING)
    {
        s_terminal.closing[s_terminal.closings] = tab;
        s_terminal.closings += 1u;
    }
    else
    {
        EMBED_CALL(terminal_wait_free, TerminalCtx, .tab = tab);
    }
    for (unsigned int at = out + 1u; at < s_terminal.tabs; at += 1u)
    {
        s_terminal.tab[at - 1u] = s_terminal.tab[at];
    }
    s_terminal.tabs -= 1u;
    s_terminal.choosing = -1;
    int beside = EMBED_CALL(terminal_after, TerminalCtx, .at = s_terminal.beside, .taken_out = args->at);
    int displayed = EMBED_CALL(terminal_after, TerminalCtx, .at = s_terminal.displayed, .taken_out = args->at);
    const int focused = EMBED_CALL(terminal_after, TerminalCtx, .at = s_terminal.focused, .taken_out = args->at);
    if (displayed < 0)
    {
        // the tabs left are far fewer than an int counts
        displayed = (beside >= 0) ? beside : ((int)s_terminal.tabs - 1);
        beside = (beside == displayed) ? -1 : beside;
    }
    s_terminal.displayed = displayed;
    s_terminal.beside = beside;
    s_terminal.focused = (focused >= 0) ? focused : displayed;
    if (s_terminal.tabs == 0u)
    {
        EMBED_CALL(terminal_toggle, TerminalCtx, .on = 0);
        s_terminal.displayed = EMBED_CALL(terminal_add, TerminalCtx, .number = 0u);
        s_terminal.focused = s_terminal.displayed;
    }
    terminal_fit_all();
}

// Split: a second shell displayed beside the one displayed, a new one where every other is on the screen already.
// Pressed again, it displays one shell
EMBED_INLINE void terminal_split(void)
{
    if (s_terminal.beside >= 0)
    {
        s_terminal.beside = -1;
        s_terminal.focused = s_terminal.displayed;
        terminal_fit_all();
        return;
    }
    EMBED_CALL(terminal_toggle, TerminalCtx, .on = 1);
    int other = -1;
    for (unsigned int at = 0u; (at < s_terminal.tabs) && (other < 0); at += 1u)
    {
        // the tabs are far fewer than an int counts
        other = ((int)at != s_terminal.displayed) ? (int)at : -1;
    }
    other = (other >= 0) ? other : EMBED_CALL(terminal_add, TerminalCtx, .number = 0u);
    if (other >= 0)
    {
        s_terminal.beside = other;
        EMBED_CALL(terminal_focus, TerminalCtx, .at = other);
    }
}

// `size` bytes of `bytes` sent to the shell the keys go to, a shell that ended started again first, its view taken to
// the xterm's rows
EMBED_INLINE void terminal_send(const TerminalCtx *args)
{
    const int at = terminal_target();
    if ((at < 0) || (args->size == 0ULL))
    {
        return;
    }
    TerminalTab *const tab = s_terminal.tab[at];
    // a printed tab has no shell, and the keys go nowhere
    if (tab->printed != TERMINAL_SHELL)
    {
        return;
    }
    if ((tab->shell.state != CLI_TERMINAL_SHELL_RUNNING) && tab->sized)
    {
        EMBED_CALL(terminal_start, TerminalCtx, .tab = tab);
    }
    if (tab->stored && !EMBED_CALL(terminal_follows, TerminalCtx, .tab = tab))
    {
        EMBED_CALL(terminal_scroll, TerminalCtx, .tab = tab, .first = tab->xterm.base);
        terminal_dirty();
    }
    EMBED_CALL(cli_terminal_shell.write, CliTerminalShellCfg, .shell = &tab->shell,
               .bytes = (const unsigned char *)args->bytes, .size = args->size);
}

// a paste sent as a shell takes one: `size` bytes of `bytes`, or the clipboard's text where `bytes` is NULL. The call
// ends each line as Enter ends it. It marks it as a paste where the program in the terminal asked for that
EMBED_INLINE void terminal_paste(const TerminalCtx *args)
{
    const int at = terminal_target();
    char *const text =
        (at >= 0) ? g_platform_guard->temporary_buf_alloc(TERMINAL_PASTE_MAX, g_cli_terminal_owner) : NULL;
    if (text == NULL)
    {
        return;
    }
    VerbaLinea line = {text, TERMINAL_PASTE_MAX, 0ULL};
    const int bracketed = s_terminal.tab[at]->xterm.bracketed_paste;
    mmgr_line_put(&line, bracketed ? "\x1b[200~" : "");
    const unsigned long long from = line.at;
    if (args->bytes != NULL)
    {
        mmgr_line_put_n(&line, args->bytes, args->size);
    }
    else
    {
        (void)EMBED_CALL(cli_internal_table.clipboard_text_read, CliCtx, .text_verba_linea_pointer = &line);
    }
    // a line's end, CR LF or LF alone, read as one CR, the text closing up behind it
    unsigned long long written = from;
    for (unsigned long long read = from; read < line.at; read += 1ULL)
    {
        const int pair = (text[read] == '\r') && ((read + 1ULL) < line.at) && (text[read + 1ULL] == '\n');
        text[written] = (text[read] == '\n') ? '\r' : text[read];
        written += 1ULL;
        read += pair ? 1ULL : 0ULL;
    }
    const int pasted = written > from;
    line.at = written;
    mmgr_line_put(&line, bracketed ? "\x1b[201~" : "");
    if (pasted && mmgr_line_ok(&line))
    {
        EMBED_CALL(terminal_send, TerminalCtx, .bytes = text, .size = line.at);
    }
    g_platform_guard->buf_release(text, g_cli_terminal_owner);
}

int cli_terminal_tabs_run(const CliTerminalTabsCfg *args)
{
    // the words fit the tab's room, the program and its words each with its end, before the call adds the tab
    unsigned long long bytes = 0ULL;
    for (unsigned int at = 0u; at <= args->count; at += 1u)
    {
        const char *const word = (at == 0u) ? args->name : args->words[at - 1u];
        bytes += cellul.len(&(CatenaFinitaCfg){.src = word, .cap = TERMINAL_RUN_BYTES}) + 1ULL;
    }
    if ((args->count >= TERMINAL_RUN_WORDS) || (bytes > TERMINAL_RUN_BYTES))
    {
        return 0;
    }
    const int added = EMBED_CALL(terminal_add, TerminalCtx, .number = 0u);
    if (added < 0)
    {
        return 0;
    }
    TerminalTab *const tab = s_terminal.tab[added];
    unsigned long long used = 0ULL;
    for (unsigned int at = 0u; at <= args->count; at += 1u)
    {
        const char *const word = (at == 0u) ? args->name : args->words[at - 1u];
        const unsigned long long length = cellul.len(&(CatenaFinitaCfg){.src = word, .cap = TERMINAL_RUN_BYTES});
        memor.cpy(&(MemoriaCfg){.dst = tab->run_text + used, .src = word, .bytes = length + 1ULL});
        tab->run[at] = tab->run_text + used;
        used += length + 1ULL;
    }
    tab->run[args->count + 1u] = NULL;
    EMBED_CALL(terminal_show, TerminalCtx, .at = added);
    return 1;
}

int cli_terminal_tabs_printed(const CliTerminalTabsCfg *args)
{
    const unsigned long long length = cellul.len(&(CatenaFinitaCfg){.src = args->name, .cap = TERMINAL_RUN_BYTES});
    const int added = (length < TERMINAL_RUN_BYTES) ? EMBED_CALL(terminal_add, TerminalCtx, .number = 0u) : -1;
    if (added < 0)
    {
        return 0;
    }
    TerminalTab *const tab = s_terminal.tab[added];
    memor.cpy(&(MemoriaCfg){.dst = tab->run_text, .src = args->name, .bytes = length + 1ULL});
    tab->run[0] = tab->run_text;
    tab->run[1] = NULL;
    tab->printed = TERMINAL_PRINTING;
    *args->number_out = tab->number;
    EMBED_CALL(terminal_show, TerminalCtx, .at = added);
    return 1;
}

void cli_terminal_tabs_print(const CliTerminalTabsCfg *args)
{
    const unsigned long long length = args->ended ? 0ULL : args->length;
    const TerminalPrint print = {args->number, args->ended, args->code, length};
    // the print in a movable cell of its own, its text after its record. The call drops a print that the cells cannot
    // meet, and every print after the terminal ended
    const CarcerMovableEntry *const cell =
        ((s_prints.slots != NULL) && (EMBED_ATOMIC_LOAD(&s_prints_closed) == 0u))
            ? g_platform_guard->movable_buf_alloc(sizeof(print) + length, g_cli_terminal_owner)
            : NULL;
    if (cell == NULL)
    {
        return;
    }
    (void)g_platform_guard->movable_buf_write(
        &(CarcerMovableCfg){.cell = cell, .offset = 0ULL, .src = &print, .bytes = sizeof(print)});
    if (length != 0ULL)
    {
        (void)g_platform_guard->movable_buf_write(
            &(CarcerMovableCfg){.cell = cell, .offset = sizeof(print), .src = args->bytes, .bytes = length});
    }
    // a ticket taken, its place waited for where the ring is a lap behind, the cell's token pushed under it. The
    // window's thread pops in ticket order
    const embed_u32 ticket = EMBED_ATOMIC_ADD_32(&s_prints_ticket, 1u);
    for (;;)
    {
        const unsigned int seen = EMBED_CALL(cli_wake_internal.wake_read, CliWakeCtx, .wake = &s_prints_room);
        if (ticket_order_room(&s_prints, ticket))
        {
            break;
        }
        EMBED_CALL(cli_wake_internal.wake_wait_seen, CliWakeCtx, .wake = &s_prints_room, .seen = seen);
    }
    const embed_u64 stamp = EMBED_CALL(embed_ticket_stamp, EmbedTicketStampCfg, ticket_order_epoch(), ticket);
    // Explicit cast carries the cell's token as the pass's entry, and as the word the place holds
    const embed_atomic_uptr_value address = (embed_atomic_uptr_value)(embed_word)cell;
    embed_u64 seen_word = 0u;
    (void)EMBED_CALL(embed_ticket_ring_pass_grant, EmbedTicketRingPassGrantCfg, &s_prints_turnstiles, address,
                     &s_prints, stamp, &seen_word);
    (void)EMBED_CALL(embed_ticket_ring_pass_push, EmbedTicketRingPassPushCfg, &s_prints_turnstiles, address, &s_prints,
                     stamp, (void *)(embed_word)cell, &seen_word);
    if (s_prints_woken != NULL)
    {
        s_prints_woken();
    }
}

// The next print popped off the ring into `print`, its text into a cell of the temporary tier with its end. Returns
// the text's cell, or NULL where no print waits or the cells cannot meet the text. The print's own cell goes back, and
// its place goes free, once the call reads it
static char *terminal_print_popped(TerminalPrint *print)
{
    embed_word stamp = 0u;
    if (!ticket_order_pushed(&s_prints, s_prints_taken, &stamp))
    {
        return NULL;
    }
    // Explicit cast carries the pop's place as the pass's entry
    const embed_atomic_uptr_value address = (embed_atomic_uptr_value)(embed_word)&s_prints_taken;
    void *popped = NULL;
    embed_u64 seen_word = 0u;
    (void)EMBED_CALL(embed_ticket_ring_pass_pop, EmbedTicketRingPassPopCfg, &s_prints_turnstiles, address, &s_prints,
                     stamp, &popped, &seen_word);
    const CarcerMovableEntry *const cell = popped;
    (void)g_platform_guard->movable_buf_read(
        &(CarcerMovableCfg){.cell = cell, .offset = 0ULL, .dst = print, .bytes = sizeof(*print)});
    char *const text = g_platform_guard->temporary_buf_alloc(print->length + 1ULL, g_cli_terminal_owner);
    if (text != NULL)
    {
        if (print->length != 0ULL)
        {
            (void)g_platform_guard->movable_buf_read(
                &(CarcerMovableCfg){.cell = cell, .offset = sizeof(*print), .dst = text, .bytes = print->length});
        }
        text[print->length] = '\0';
    }
    (void)g_platform_guard->movable_buf_release(cell, g_cli_terminal_owner);
    (void)EMBED_CALL(embed_ticket_ring_drain_release, EmbedTicketRingDrainReleaseCfg, &s_prints_turnstiles, &s_prints,
                     stamp, &seen_word);
    s_prints_taken += 1u;
    EMBED_CALL(cli_wake_internal.wake_all, CliWakeCtx, .wake = &s_prints_room);
    return text;
}

// `size` bytes of `bytes` written on the xterm of `tab`, each line's end as a return and a new line, as a terminal
// writes a program's output
EMBED_INLINE void terminal_printed_write(const TerminalCtx *args)
{
    TerminalTab *const tab = args->tab;
    unsigned long long at = 0ULL;
    while (at < args->size)
    {
        const char *const end =
            memor.chr(&(MemoriaCfg){.src = args->bytes + at, .bytes = args->size - at, .val = (int)'\n'});
        // the end lies in the bytes after `at`, which an unsigned long long counts
        const unsigned long long piece =
            (end != NULL) ? (unsigned long long)(end - (args->bytes + at)) : (args->size - at);
        // Explicit cast reads the text's bytes as the xterm's bytes
        EMBED_CALL(cli_terminal_xterm_bytes.write, CliTerminalXtermBytesCfg, .xterm = &tab->xterm,
                   .bytes = (const unsigned char *)(args->bytes + at), .size = piece);
        if (end != NULL)
        {
            EMBED_CALL(cli_terminal_xterm_bytes.write, CliTerminalXtermBytesCfg, .xterm = &tab->xterm,
                       .bytes = (const unsigned char *)"\r\n", .size = 2ULL);
        }
        at += piece + ((end != NULL) ? 1ULL : 0ULL);
    }
}

// The end of the command of `tab` printed on its xterm as a shell's end prints, `[exited CODE]`, with the code of
// `print`
EMBED_INLINE void terminal_printed_ended(const TerminalCtx *args)
{
    char text[48];
    VerbaLinea line = {text, sizeof(text), 0ULL};
    mmgr_line_put(&line, "\r\n[exited ");
    mmgr_line_decimal_signed(&line, args->print->code);
    mmgr_line_put(&line, "]\r\n");
    // The 48 bytes hold the two lines' 13 and a code of 20 characters at most, its sign among them
    EMBED_CALL(cli_terminal_xterm_bytes.write, CliTerminalXtermBytesCfg, // GCOVR_EXCL_BR_WITHOUT_HIT: 1/2
               .xterm = &args->tab->xterm, .bytes = (const unsigned char *)text,
               .size = mmgr_line_ok(&line) ? line.at : 0ULL);
    args->tab->printed = TERMINAL_PRINTED;
}

// Every print that waits, printed on its tab. A print whose tab closed, or became a tab with a shell, goes nowhere. A
// printed tab with no size yet holds every print back, since its xterm has no rows to take them. 1 where a tab printed
static int terminal_prints_drained(void)
{
    for (unsigned int at = 0u; at < s_terminal.tabs; at += 1u)
    {
        if ((s_terminal.tab[at]->printed == TERMINAL_PRINTING) && !s_terminal.tab[at]->sized)
        {
            return 0;
        }
    }
    int printed = 0;
    for (;;)
    {
        TerminalPrint print;
        char *const text = terminal_print_popped(&print);
        if (text == NULL)
        {
            break;
        }
        TerminalTab *tab = NULL;
        for (unsigned int at = 0u; (tab == NULL) && (at < s_terminal.tabs); at += 1u)
        {
            const int own =
                (s_terminal.tab[at]->number == print.number) && (s_terminal.tab[at]->printed == TERMINAL_PRINTING);
            tab = own ? s_terminal.tab[at] : NULL;
        }
        if ((tab != NULL) && print.ended)
        {
            EMBED_CALL(terminal_printed_ended, TerminalCtx, .tab = tab, .print = &print);
        }
        else if (tab != NULL)
        {
            EMBED_CALL(terminal_printed_write, TerminalCtx, .tab = tab, .bytes = text, .size = print.length);
        }
        printed = printed || (tab != NULL);
        g_platform_guard->buf_release(text, g_cli_terminal_owner);
    }
    return printed;
}

int cli_terminal_tabs_command(const CliTerminalTabsCfg *args)
{
    static const char *const s_commands[9] = {"terminal-view", "toggle", "terminal-close", "new",          "split",
                                              "clear",         "kill",   "terminal-paste", "terminal-copy"};
    unsigned int command = 0u;
    while ((command < 9u) &&
           !cellul.eq(&(CatenaFinitaCfg){.src = args->name, .other = s_commands[command], .cap = CLI_LABEL_MAX_LEN}))
    {
        command += 1u;
    }
    const int at = terminal_target();
    switch (command)
    {
    case 0u:
    case 1u:
        EMBED_CALL(terminal_toggle, TerminalCtx, .on = s_terminal.open ? 0 : 2);
        return 1;
    case 2u:
        EMBED_CALL(terminal_toggle, TerminalCtx, .on = 0);
        return 1;
    case 3u: {
        // a new tab's shell starts in the folder its word names, a whole path, else in the tree's top
        const int added = EMBED_CALL(terminal_add, TerminalCtx, .number = 0u);
        if (added >= 0)
        {
            if (args->count != 0u)
            {
                VerbaLinea folder = {s_terminal.tab[added]->folder, sizeof(s_terminal.tab[added]->folder), 0ULL};
                mmgr_line_put(&folder, args->words[0]);
                s_terminal.tab[added]->folder[(mmgr_line_finish(&folder) != 0ULL) ? folder.at : 0ULL] = '\0';
            }
            EMBED_CALL(terminal_show, TerminalCtx, .at = added);
        }
        return 1;
    }
    case 4u:
        terminal_split();
        return 1;
    case 5u:
        if ((at >= 0) && (s_terminal.tab[at]->shell.state == CLI_TERMINAL_SHELL_RUNNING))
        {
            EMBED_CALL(terminal_send, TerminalCtx, .bytes = "\x0c", .size = 1ULL);
        }
        return 1;
    case 6u:
        if (at >= 0)
        {
            EMBED_CALL(terminal_close, TerminalCtx, .at = at, .on = 1);
        }
        return 1;
    case 7u: {
        // the args->words passed to the paste, a space between each, else the clipboard's text
        char text_words[CLI_PATH_MAX_LEN];
        VerbaLinea line = {text_words, sizeof(text_words), 0ULL};
        for (unsigned int word_at = 0u; word_at < args->count; word_at += 1u)
        {
            mmgr_line_put(&line, (word_at != 0u) ? " " : "");
            mmgr_line_put(&line, args->words[word_at]);
        }
        EMBED_CALL(terminal_paste, TerminalCtx, .bytes = (args->count != 0u) ? text_words : NULL,
                   .size = mmgr_line_ok(&line) ? line.at : 0ULL);
        return 1;
    }
    case 8u:
        (void)EMBED_CALL(terminal_copy, TerminalCtx, .tab = (at >= 0) ? s_terminal.tab[at] : NULL);
        return 1;
    default:
        return 0;
    }
}

// The command IDs of the panel's menu: Copy, Paste, a line, Clear, New Terminal, Split Terminal and Close. An empty
// ID is the line. The catalog row of each ID gives its label, keys, needs and checks
static const char *const s_terminal_menu[CLI_TERMINAL_MENU_ROWS] = {
    "terminal-copy", "terminal-paste", "", "clear", "new", "split", "terminal-close"};

// the command ID of Copy, which Ctrl+C runs while the pane holds chosen text
#define TERMINAL_COPY_COMMAND "terminal-copy"

// whether the pane of the tab `tab` holds chosen text: its view's cursor and anchor apart
EMBED_INLINE int terminal_chosen(const TerminalCtx *args)
{
    CliPosition cursor = {0ULL, 0ULL};
    CliPosition anchor = {0ULL, 0ULL};
    return (args->tab != NULL) && args->tab->stored &&
           EMBED_CALL(cli_view_cursor_table.cursor, CliViewCursorCfg, .key = args->tab->key, .cursor = &cursor,
                      .anchor = &anchor) &&
           ((cursor.line != anchor.line) || (cursor.col != anchor.col));
}

int cli_terminal_tabs_checked(const CliTerminalTabsCfg *args)
{
    const int at = terminal_target();
    if (cellul.eq(&(CatenaFinitaCfg){.src = args->name, .other = "terminal-chosen", .cap = CLI_LABEL_MAX_LEN}))
    {
        return EMBED_CALL(terminal_chosen, TerminalCtx, .tab = (at >= 0) ? s_terminal.tab[at] : NULL);
    }
    if (cellul.eq(&(CatenaFinitaCfg){.src = args->name, .other = "terminal-keys", .cap = CLI_LABEL_MAX_LEN}))
    {
        return s_terminal.open && s_terminal.keys;
    }
    return cellul.eq(&(CatenaFinitaCfg){.src = args->name, .other = "terminal-split", .cap = CLI_LABEL_MAX_LEN}) &&
           (s_terminal.beside >= 0);
}

const CliItem *cli_terminal_tabs_menu(void)
{
    // the rows as the menu shows them, each the catalog row of its command. Its label is the text of its message ID in
    // the language of the moment. The reader's own keys of a row come in one buffer that the next read writes over.
    // Each row thus keeps a copy of its keys
    static CliItem s_shown[CLI_TERMINAL_MENU_ROWS];
    static char s_shown_keys[CLI_TERMINAL_MENU_ROWS][CLI_LABEL_MAX_LEN];
    for (unsigned int at = 0u; at < CLI_TERMINAL_MENU_ROWS; at += 1u)
    {
        s_shown[at] =
            (CliItem){.label = "", .command = "", .keys = "", .args = "", .needs = "", .checks = "", .line = 1};
        if ((s_terminal_menu[at][0] != '\0') &&
            cli_menus_named(&(CliMenusCfg){.name = s_terminal_menu[at], .item = &s_shown[at]}))
        {
            s_shown[at].line = 0;
            s_shown[at].label = cli_message(s_shown[at].label);
            VerbaLinea keys = {s_shown_keys[at], sizeof(s_shown_keys[at]), 0ULL};
            mmgr_line_put(&keys, s_shown[at].keys);
            s_shown_keys[at][mmgr_line_finish(&keys) != 0ULL ? keys.at : 0ULL] = '\0';
            s_shown[at].keys = s_shown_keys[at];
        }
    }
    return s_shown;
}

int cli_terminal_tabs_key(const CliTerminalTabsCfg *args)
{
    if (!s_terminal.open || !s_terminal.keys)
    {
        return 0;
    }
    // a key that the catalog gives to a command of the panel's menu runs that command through the window
    for (unsigned int row = 0u; row < CLI_TERMINAL_MENU_ROWS; row += 1u)
    {
        CliItem item;
        if ((s_terminal_menu[row][0] != '\0') &&
            cli_menus_named(&(CliMenusCfg){.name = s_terminal_menu[row], .item = &item}) && (item.keys[0] != '\0') &&
            cli_menus_keys_name(&(CliMenusCfg){.keys = item.keys, .name = args->name}))
        {
            *args->command_out = s_terminal_menu[row];
            return 0;
        }
    }
    const char *name = args->name;
    unsigned int mods = 0u;
    for (unsigned int read = 0u; read < 3u; read += 1u)
    {
        const unsigned int mod =
            cellul.starts(&(CatenaFinitaCfg){.src = name, .other = "Ctrl+", .cap = 64ULL})    ? CLI_TERMINAL_MOD_CONTROL
            : cellul.starts(&(CatenaFinitaCfg){.src = name, .other = "Mod+", .cap = 64ULL})   ? CLI_TERMINAL_MOD_CONTROL
            : cellul.starts(&(CatenaFinitaCfg){.src = name, .other = "Alt+", .cap = 64ULL})   ? CLI_TERMINAL_MOD_ALT
            : cellul.starts(&(CatenaFinitaCfg){.src = name, .other = "Shift+", .cap = 64ULL}) ? CLI_TERMINAL_MOD_SHIFT
                                                                                              : 0u;
        const unsigned int skipped = (mod == CLI_TERMINAL_MOD_SHIFT) ? 6u
                                                                     : ((mod == 0u)        ? 0u
                                                                        : (name[0] == 'C') ? 5u
                                                                                           : 4u);
        mods |= mod;
        name += skipped;
    }
    const int control = (mods & CLI_TERMINAL_MOD_CONTROL) != 0u;
    const int alt = (mods & CLI_TERMINAL_MOD_ALT) != 0u;
    const int shift = (mods & CLI_TERMINAL_MOD_SHIFT) != 0u;
    const int at = terminal_target();
    TerminalTab *const target = (at >= 0) ? s_terminal.tab[at] : NULL;
    // Ctrl+C runs Copy where the view holds chosen text, and else goes on to the shell as the interrupt
    if (control && !shift && !alt && (name[0] == 'C') && (name[1] == '\0') &&
        EMBED_CALL(terminal_chosen, TerminalCtx, .tab = target))
    {
        *args->command_out = TERMINAL_COPY_COMMAND;
        return 0;
    }
    char sent[TERMINAL_KEY_BYTES];
    VerbaLinea out = {sent, sizeof(sent), 0ULL};
    const int application = (target != NULL) && target->sized && target->xterm.application_cursor;
    // A key's bytes are six at most, an escape before a sequence of five, and `sent` holds 32
    if (EMBED_CALL(cli_terminal_key.bytes, CliTerminalKeyCfg, // GCOVR_EXCL_BR_WITHOUT_HIT: 1/2
                   .name = name,
                   // a key's name is far shorter than an unsigned int counts
                   .name_size = (unsigned int)cellul.len(&(CatenaFinitaCfg){.src = name, .cap = 64ULL}), .mods = mods,
                   .application_cursor = application, .out = &out) &&
        mmgr_line_ok(&out))
    {
        EMBED_CALL(terminal_send, TerminalCtx, .bytes = sent, .size = out.at);
        return 1;
    }
    // a key with Control the terminal sends nothing for goes on to the rest of the window; any other comes as text
    return !control || alt;
}

int cli_terminal_tabs_text(const CliTerminalTabsCfg *args)
{
    if (!s_terminal.open || !s_terminal.keys)
    {
        return 0;
    }
    EMBED_CALL(terminal_send, TerminalCtx, .bytes = args->bytes, .size = args->length);
    return 1;
}

// the pointer's event `pointer` at the row `row` and the column `column` passed to the view of the tab `at`
EMBED_INLINE void terminal_point(const TerminalCtx *args)
{
    const TerminalTab *const tab = s_terminal.tab[args->at];
    if (!tab->stored)
    {
        return;
    }
    // the pane's column counts characters alone; the view's counts the line's units, the SGR sequences among them too
    const unsigned long long line = cli_view_top(&(CliViewAtCfg){.key = tab->key}) + args->row;
    unsigned long long count = 0ULL;
    unsigned short *const units = EMBED_CALL(cli_terminal_xterm_line.units_alloc, CliTerminalXtermLineCfg,
                                             .xterm_read = &tab->xterm, .line = line, .count = &count);
    // a pane's column is far inside what an unsigned int counts
    const unsigned long long column =
        (units != NULL) ? EMBED_CALL(cli_terminal_xterm_column_unit, CliTerminalXtermUnitsCfg, .units = units,
                                     .count = count, .column = (unsigned int)args->column)
                        : args->column;
    g_platform_guard->buf_release(units, g_cli_terminal_owner);
    const CliViewInput pointed = {.type = CLI_VIEW_POINTER,
                                  .pointer = args->pointer,
                                  .row = args->row,
                                  .column = column,
                                  .clicks = args->clicks,
                                  .shift = args->shift};
    char why[CLI_ERR_MSG_MAX_LEN];
    VerbaLinea err_msg = {why, sizeof(why), 0ULL};
    (void)EMBED_CALL(cli_view_input_table.input, CliViewInputCfg, .key = tab->key, .input = &pointed,
                     .err_msg = &err_msg);
    terminal_dirty();
}

int cli_terminal_tabs_keys_follow(const CliTerminalTabsPressCfg *args)
{
    const int viewed = (args->hit == CLI_TERMINAL_HIT_PANE)
                           ? EMBED_CALL(terminal_viewed, TerminalCtx, .view = (args->index != 0u) ? 1u : 0u)
                           : -1;
    if (viewed >= 0)
    {
        if (s_terminal.open && s_terminal.keys && (s_terminal.focused == viewed))
        {
            return 0;
        }
        EMBED_CALL(terminal_focus, TerminalCtx, .at = viewed);
        terminal_dirty();
        return 1;
    }
    if (!s_terminal.keys)
    {
        return 0;
    }
    s_terminal.keys = 0;
    terminal_dirty();
    return 1;
}

void cli_terminal_tabs_press(const CliTerminalTabsPressCfg *args)
{
    // a place pressed among the tabs is far inside what an int counts
    const int at = (args->index < s_terminal.tabs) ? (int)args->index : -1;
    switch (args->hit)
    {
    case CLI_TERMINAL_HIT_PANE: {
        const int viewed = EMBED_CALL(terminal_viewed, TerminalCtx, .view = (args->index != 0u) ? 1u : 0u);
        if (viewed >= 0)
        {
            EMBED_CALL(terminal_focus, TerminalCtx, .at = viewed);
            s_terminal.choosing = viewed;
            EMBED_CALL(terminal_point, TerminalCtx, .at = viewed, .row = args->row, .column = args->column,
                       .clicks = args->clicks, .shift = args->shift, .pointer = CLI_VIEW_POINTER_DOWN);
        }
        break;
    }
    case CLI_TERMINAL_HIT_TAB:
        if (at >= 0)
        {
            EMBED_CALL(terminal_show, TerminalCtx, .at = at);
        }
        break;
    case CLI_TERMINAL_HIT_TAB_CLOSE:
        if (at >= 0)
        {
            EMBED_CALL(terminal_close, TerminalCtx, .at = at, .on = 1);
        }
        break;
    case CLI_TERMINAL_HIT_NEW:
        (void)cli_terminal_tabs_command(
            &(CliTerminalTabsCfg){.name = CLI_TERMINAL_NEW_COMMAND, .words = NULL, .count = 0u});
        break;
    case CLI_TERMINAL_HIT_SPLIT:
        (void)cli_terminal_tabs_command(
            &(CliTerminalTabsCfg){.name = CLI_TERMINAL_SPLIT_COMMAND, .words = NULL, .count = 0u});
        break;
    default:
        s_terminal.keys = 0;
        terminal_dirty();
        break;
    }
}

int cli_terminal_tabs_pointer(const CliTerminalTabsPressCfg *args)
{
    // A press sets the tab that the pointer chooses in, one among the tabs, and a close sets none. Thus the tab is
    // never past the tabs
    if ((s_terminal.choosing < 0) || // GCOVR_EXCL_BR_WITHOUT_HIT: 1/4
        (s_terminal.choosing >= (int)s_terminal.tabs))
    {
        return 0;
    }
    EMBED_CALL(terminal_point, TerminalCtx, .at = s_terminal.choosing, .row = args->row, .column = args->column,
               .clicks = args->clicks, .shift = args->shift,
               .pointer = args->up ? CLI_VIEW_POINTER_UP : CLI_VIEW_POINTER_MOVED);
    s_terminal.choosing = args->up ? -1 : s_terminal.choosing;
    return 1;
}

void cli_terminal_tabs_wheel(const CliTerminalTabsCfg *args)
{
    const int at = EMBED_CALL(terminal_viewed, TerminalCtx, .view = (args->view != 0u) ? 1u : 0u);
    if ((at < 0) || !s_terminal.tab[at]->stored)
    {
        return;
    }
    const TerminalTab *const tab = s_terminal.tab[at];
    // the call moves the top of args->view by the wheel's args->notches, down where positive. The top stays between the
    // text's first line and the first line of the screen that the xterm draws on
    const CliViewInput wheeled = {.type = CLI_VIEW_WHEEL, .wheel_rows = args->notches, .top = tab->xterm.base};
    char why[CLI_ERR_MSG_MAX_LEN];
    VerbaLinea err_msg = {why, sizeof(why), 0ULL};
    (void)EMBED_CALL(cli_view_input_table.input, CliViewInputCfg, .key = tab->key, .input = &wheeled,
                     .err_msg = &err_msg);
    terminal_dirty();
}

void cli_terminal_tabs_size(const CliTerminalTabsCfg *args)
{
    const unsigned int at = (args->view != 0u) ? 1u : 0u;
    s_terminal.columns[at] = args->columns;
    s_terminal.rows[at] = args->rows;
    EMBED_CALL(terminal_fit, TerminalCtx, .view = at);
}

void cli_terminal_tabs_height(const CliTerminalTabsCfg *args)
{
    s_terminal.height = args->height;
    terminal_dirty();
}

// the place stored as a value of orior's folder. The first line holds whether the panel is open, the tab displayed and
// the one beside it, and the height. The two tabs are each one past their place, 0 for none. Then each tab's number and
// folder follow, a line each. The call stores nothing before it read the place back, since the store would write over
// it
EMBED_INLINE void terminal_place_save(void)
{
    s_terminal.place_ms = 0ULL;
    if (!s_terminal.restored)
    {
        return;
    }
    const unsigned long long bytes = 64ULL + ((unsigned long long)s_terminal.tabs * (CLI_PATH_MAX_LEN + 16ULL));
    char *const text = g_platform_guard->temporary_buf_alloc(bytes, g_cli_terminal_owner);
    if (text == NULL)
    {
        return;
    }
    VerbaLinea out = {text, bytes, 0ULL};
    mmgr_line_decimal(&out, s_terminal.open ? 1ULL : 0ULL, 1u);
    mmgr_line_ch(&out, ' ');
    // a place among the tabs, or -1 for none, one past it is far inside what an unsigned long long counts
    mmgr_line_decimal(&out, (unsigned long long)(s_terminal.displayed + 1), 1u);
    mmgr_line_ch(&out, ' ');
    mmgr_line_decimal(&out, (unsigned long long)(s_terminal.beside + 1), 1u);
    mmgr_line_ch(&out, ' ');
    mmgr_line_decimal(&out, s_terminal.height, 1u);
    mmgr_line_ch(&out, '\n');
    for (unsigned int at = 0u; at < s_terminal.tabs; at += 1u)
    {
        mmgr_line_decimal(&out, s_terminal.tab[at]->number, 1u);
        mmgr_line_ch(&out, ' ');
        mmgr_line_put(&out, s_terminal.tab[at]->folder);
        mmgr_line_ch(&out, '\n');
    }
    char folder[CLI_PATH_MAX_LEN];
    char why[CLI_ERR_MSG_MAX_LEN];
    VerbaLinea err_msg = {why, sizeof(why), 0ULL};
    // The cell holds 64 bytes for the first line, and for each tab its number, a space, its folder and a line end.
    // Thus the place always fits it
    if (mmgr_line_ok(&out) && (mmgr_line_finish(&out) != 0ULL) && // GCOVR_EXCL_BR_WITHOUT_HIT: 2/6
        EMBED_CALL(cli_folder_internal.home_folder, CliFolderCtx, .folder_out = folder))
    {
        (void)cli_state_value_save(
            &(CliStateValueCfg){.folder = folder, .key = TERMINAL_PLACE_KEY, .value = text, .err_msg = &err_msg});
    }
    g_platform_guard->buf_release(text, g_cli_terminal_owner);
}

int cli_terminal_tabs_step(void)
{
    const unsigned long long now_ms = cli_clock_milliseconds();
    if ((s_terminal.place_ms != 0ULL) && (now_ms >= s_terminal.place_ms))
    {
        terminal_place_save();
    }
    // the prints go on their tabs before the drains, which then scroll them and write them through to the files
    int changed = terminal_prints_drained();
    for (unsigned int at = 0u; at < s_terminal.tabs; at += 1u)
    {
        TerminalTab *const tab = s_terminal.tab[at];
        const int follows = EMBED_CALL(terminal_follows, TerminalCtx, .tab = tab);
        const int drained = EMBED_CALL(cli_terminal_shell.drain, CliTerminalShellCfg, .shell = &tab->shell,
                                       .xterm = tab->sized ? &tab->xterm : NULL, .now_ms = now_ms);
        const int moved = tab->sized && tab->xterm.moved;
        tab->xterm.moved = 0;
        if (moved && follows)
        {
            EMBED_CALL(terminal_scroll, TerminalCtx, .tab = tab, .first = tab->xterm.base);
        }
        // the lines written over the file go through to it as the output rests or as they mount up
        tab->wrote_ms = drained ? now_ms : tab->wrote_ms;
        if ((tab->xterm.edits >= TERMINAL_WRITE_EDITS) ||
            ((tab->xterm.edits != 0ULL) && (now_ms >= (tab->wrote_ms + TERMINAL_WRITE_REST_MS))))
        {
            EMBED_CALL(terminal_written_through, TerminalCtx, .tab = tab);
        }
        // a folder that the shell reported is in the tab's folder already, because the xterm wrote it there
        changed = drained || moved || tab->xterm.folder_reported || changed;
        tab->xterm.folder_reported = 0;
    }
    unsigned int left = 0u;
    for (unsigned int at = 0u; at < s_terminal.closings; at += 1u)
    {
        TerminalTab *const tab = s_terminal.closing[at];
        (void)EMBED_CALL(cli_terminal_shell.drain, CliTerminalShellCfg, .shell = &tab->shell, .xterm = NULL,
                         .now_ms = now_ms);
        if (tab->shell.state == CLI_TERMINAL_SHELL_RUNNING)
        {
            s_terminal.closing[left] = tab;
            left += 1u;
        }
        else
        {
            EMBED_CALL(terminal_tab_freed, TerminalCtx, .tab_read = tab);
        }
    }
    s_terminal.closings = left;
    if (changed)
    {
        terminal_dirty();
    }
    return changed;
}

unsigned long long cli_terminal_tabs_next_ms(void)
{
    const unsigned long long now_ms = cli_clock_milliseconds();
    unsigned long long earliest = s_terminal.place_ms;
    for (unsigned int at = 0u; at < (s_terminal.tabs + s_terminal.closings); at += 1u)
    {
        TerminalTab *const tab = (at < s_terminal.tabs) ? s_terminal.tab[at] : s_terminal.closing[at - s_terminal.tabs];
        const unsigned long long next =
            EMBED_CALL(cli_terminal_shell.next_ms, CliTerminalShellCfg, .shell = &tab->shell, .now_ms = now_ms);
        earliest = ((next != 0ULL) && ((earliest == 0ULL) || (next < earliest))) ? next : earliest;
        // a tab with lines to write through wakes as the output's rest ends
        const unsigned long long write_ms =
            (tab->xterm.edits != 0ULL) ? (tab->wrote_ms + TERMINAL_WRITE_REST_MS) : 0ULL;
        earliest = ((write_ms != 0ULL) && ((earliest == 0ULL) || (write_ms < earliest))) ? write_ms : earliest;
    }
    return earliest;
}

CliTerminalPanel cli_terminal_tabs_panel(void)
{
    const CliTerminalPanel panel = {s_terminal.open,
                                    s_terminal.keys,
                                    s_terminal.height,
                                    s_terminal.tabs,
                                    s_terminal.displayed,
                                    s_terminal.beside,
                                    (s_terminal.beside >= 0) ? 2u : ((s_terminal.displayed >= 0) ? 1u : 0u)};
    return panel;
}

int cli_terminal_tabs_view(const CliTerminalTabsCfg *args)
{
    const int at = EMBED_CALL(terminal_viewed, TerminalCtx, .view = (args->view != 0u) ? 1u : 0u);
    if (at < 0)
    {
        return 0;
    }
    const TerminalTab *const tab = s_terminal.tab[at];
    const CliTerminalXterm *const xterm = &tab->xterm;
    *args->out = (CliTerminalView){.key = tab->stored ? tab->key : NULL,
                                   .xterm_line = xterm->base,
                                   .columns = tab->sized ? xterm->columns : 0u,
                                   .rows = tab->sized ? xterm->rows : 0u,
                                   .cursor_x = xterm->cursor.x,
                                   .cursor_y = xterm->cursor.y,
                                   .cursor_displayed = xterm->cursor_displayed,
                                   .focused = at == s_terminal.focused};
    return 1;
}

int cli_terminal_tabs_label(const CliTerminalTabsCfg *args)
{
    if (args->at >= s_terminal.tabs)
    {
        return 0;
    }
    const TerminalTab *const tab = s_terminal.tab[args->at];
    mmgr_line_decimal(args->label_out, args->at + 1ULL, 1u);
    mmgr_line_ch(args->label_out, ' ');
    if (tab->printed != TERMINAL_SHELL)
    {
        mmgr_line_put(args->label_out, tab->run_text);
        return tab->printed == TERMINAL_PRINTED;
    }
    if (!tab->sized || !tab->xterm.folder_known ||
        !EMBED_CALL(terminal_folder, TerminalCtx, .place = tab->folder, .out = args->label_out))
    {
        mmgr_line_put(args->label_out, "shell");
    }
    return tab->shell.state == CLI_TERMINAL_SHELL_EXITED;
}

// a decimal number read from `size` bytes of `bytes` at `*read_at`, `*read_at` moved past it and one space after it:
// the number, 0 where no digit is there
EMBED_INLINE unsigned long long terminal_number_read(const TerminalCtx *args)
{
    unsigned long long *const at = args->read_at;
    unsigned long long number = 0ULL;
    // Explicit cast reads the byte as its code point
    while ((*at < args->size) && ascii.in(&(AsciiCfg){.type = MMGR_ASCII_NUM, .byte = (embed_u8)args->bytes[*at]}) &&
           (number < 0xFFFFFFFFULL))
    {
        // a digit's value is far inside what an unsigned long long counts
        number = (number * 10ULL) + (unsigned long long)(args->bytes[*at] - '0');
        *at += 1ULL;
    }
    *at += ((*at < args->size) && (args->bytes[*at] == ' ')) ? 1ULL : 0ULL;
    return number;
}

void cli_terminal_tabs_restore(const CliTerminalTabsCfg *args)
{
    s_terminal.restored = 1;
    s_terminal.root = args->root;
    // the prints' ring positioned over its places, the printed part of the rings block, before any thread prints
    s_prints_woken = args->woken;
    s_prints.slots =
        (EmbedTicketRingSlot *)(void *)EMBED_CALL(cli_rings.part, CliRingsPartCfg, .part = CLI_RINGS_TERMINAL_PRINTED);
    EMBED_ATOMIC_STORE(&s_prints_closed, 0u);
    // the place read out of the args->entries' cell into a cell of this call
    const unsigned long long size =
        cli_state_entry_size(&(CliStateEntryCfg){.entries = args->entries, .key = TERMINAL_PLACE_KEY});
    char *const place =
        (size != CLI_STATE_NONE) ? g_platform_guard->temporary_buf_alloc(size + 1ULL, g_cli_terminal_owner) : NULL;
    // The size read just before measures the same text of the same entries, and the cell takes one byte past it.
    // Thus the value always reads
    if ((place == NULL) || // GCOVR_EXCL_BR_WITHOUT_HIT: 1/4
        (cli_state_entry_value(&(CliStateEntryCfg){
             .entries = args->entries, .key = TERMINAL_PLACE_KEY, .out = place, .capacity = size + 1ULL}) == NULL))
    {
        g_platform_guard->buf_release(place, g_cli_terminal_owner);
        return;
    }
    unsigned long long at = 0ULL;
    const unsigned long long open =
        EMBED_CALL(terminal_number_read, TerminalCtx, .bytes = place, .size = size, .read_at = &at);
    const unsigned long long displayed =
        EMBED_CALL(terminal_number_read, TerminalCtx, .bytes = place, .size = size, .read_at = &at);
    const unsigned long long beside =
        EMBED_CALL(terminal_number_read, TerminalCtx, .bytes = place, .size = size, .read_at = &at);
    const unsigned long long height =
        EMBED_CALL(terminal_number_read, TerminalCtx, .bytes = place, .size = size, .read_at = &at);
    // the first line's end and each tab line's end found a word at a time
    at = EMBED_CALL(cli_text_at_size_classes.to_any, CliTextAtSizeClassesCfg, .text = place, .at = at, .size = size,
                    .set = "\n") +
         1ULL;
    while (at < size)
    {
        const unsigned long long number =
            EMBED_CALL(terminal_number_read, TerminalCtx, .bytes = place, .size = size, .read_at = &at);
        const unsigned long long end = EMBED_CALL(cli_text_at_size_classes.to_any, CliTextAtSizeClassesCfg,
                                                  .text = place, .at = at, .size = size, .set = "\n");
        int taken = (number == 0ULL) || (number > 0xFFFFULL);
        for (unsigned int tab = 0u; tab < s_terminal.tabs; tab += 1u)
        {
            taken = taken || (s_terminal.tab[tab]->number == number);
        }
        // a tab's number is far inside what an unsigned int counts
        const int added = taken ? -1 : EMBED_CALL(terminal_add, TerminalCtx, .number = (unsigned int)number);
        if (added >= 0)
        {
            TerminalTab *const tab = s_terminal.tab[added];
            VerbaLinea folder = {tab->folder, sizeof(tab->folder), 0ULL};
            mmgr_line_put_n(&folder, place + at, end - at);
            const int folder_read = mmgr_line_ok(&folder) && (mmgr_line_finish(&folder) != 0ULL);
            tab->folder[0] = folder_read ? tab->folder[0] : '\0';
        }
        at = end + 1ULL;
    }
    // a place among the tabs read back one past it, 0 for none, and the tabs, are far inside what an int counts
    const int tabs = (int)s_terminal.tabs;
    const int first = (tabs != 0) ? 0 : -1;
    s_terminal.displayed =
        ((displayed != 0ULL) && (displayed <= (unsigned long long)tabs)) ? ((int)displayed - 1) : first;
    const int beside_at = ((beside != 0ULL) && (beside <= (unsigned long long)tabs)) ? ((int)beside - 1) : -1;
    s_terminal.beside = (beside_at != s_terminal.displayed) ? beside_at : -1;
    s_terminal.focused = s_terminal.displayed;
    // a height read back is far inside what an unsigned int counts
    s_terminal.height = ((height != 0ULL) && (height <= 0xFFFFULL)) ? (unsigned int)height : TERMINAL_HEIGHT;
    if (open != 0ULL)
    {
        EMBED_CALL(terminal_toggle, TerminalCtx, .on = 1);
    }
    g_platform_guard->buf_release(place, g_cli_terminal_owner);
    terminal_dirty();
}

void cli_terminal_tabs_end(void)
{
    const unsigned long long now_ms = cli_clock_milliseconds();
    // a print from here on goes nowhere, and the prints that wait go back. A thread that waits for a place gets one,
    // and pushes its print for the next restore to drop
    EMBED_ATOMIC_STORE(&s_prints_closed, 1u);
    for (;;)
    {
        TerminalPrint print;
        char *const text = terminal_print_popped(&print);
        if (text == NULL)
        {
            break;
        }
        g_platform_guard->buf_release(text, g_cli_terminal_owner);
    }
    terminal_place_save();
    // the call fits no tab as the tabs close. Thus the fresh tab that the last close leaves reads back no history that
    // its number's file holds. Each tab's lines go through to its file as it closes
    s_terminal.columns[0] = 0u;
    s_terminal.columns[1] = 0u;
    while (s_terminal.tabs != 0u)
    {
        // each history stays for the tab of its number to read back
        EMBED_CALL(terminal_close, TerminalCtx, .at = (int)s_terminal.tabs - 1, .on = 0);
        // the last tab closed leaves a fresh one, whose shell never started
        if ((s_terminal.tabs == 1u) && (s_terminal.tab[0]->shell.state == CLI_TERMINAL_SHELL_IDLE))
        {
            EMBED_CALL(terminal_unstore, TerminalCtx, .tab = s_terminal.tab[0], .on = 0);
            EMBED_CALL(terminal_tab_freed, TerminalCtx, .tab_read = s_terminal.tab[0]);
            s_terminal.tabs = 0u;
        }
    }
    CliWake pause = CLI_WAKE_INIT;
    while ((s_terminal.closings != 0u) && (cli_clock_milliseconds() < (now_ms + TERMINAL_END_MS)))
    {
        (void)cli_terminal_tabs_step();
        (void)EMBED_CALL(cli_wake_internal.wake_wait_for, CliWakeCtx, .wake = &pause,
                         .milliseconds_u64 = CLI_TERMINAL_LOOK_MS);
    }
    s_terminal =
        (TerminalModel){.displayed = -1, .beside = -1, .focused = -1, .choosing = -1, .height = TERMINAL_HEIGHT};
}
