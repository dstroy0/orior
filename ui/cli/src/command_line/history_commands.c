// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// history_commands.c: the commands on the past of a file, each a row of one table with its function. A comparison goes
// to the diff view, which the window then opens over the editor
#include "history_commands.h"

#include "place_commands.h"
#include "view_opens.h"

#include "../code/diff_view.h"
#include "../code/git.h"
#include "../code/git_work.h"
#include "../editor/history.h"

#include "../../../../includes/base/system_calls/system_calls.h"
#include "../../../../includes/develop/editor/document.h"
#include "../../../../includes/develop/editor/view.h"
#include "../../../../includes/program/command_line/command_line.h"
#include "../../../../includes/program/command_line/command_line_base.h"
#include "../../../../includes/text/messages/messages.h"
#include "../../../../includes/text/text.h"

// the max bytes of a text that a command reads whole: the clipboard, a save, or a file of a commit
#define HISTORY_TEXT_BYTES (1u << 20u)
// the max saves of a file that a command reads, past the count that Local History retains
#define HISTORY_SAVES 128u
// the max rows of each group of the menu of the saves
#define HISTORY_ROWS 10u

static unsigned int s_wish;

// A file of a commit that a command asks for: the tree, the file and the commit. The file in orior's folder at `path`
// takes the text
typedef struct
{
    char root[PATH_MAX_LEN];
    char file[PATH_MAX_LEN];
    char id[NAME_MAX_LEN];
    char path[PATH_MAX_LEN];
} HistoryFileAsk;

// The read of such a file. While `work` goes on, the worker alone uses `ask`, `written`, `why` and `why_length`. The
// window's thread alone uses the rest: the ask that takes the place of the one that goes on, and whether one waits.
// `here` is 1 where the window's thread did the read, because no worker runs
typedef struct
{
    CliGitWork work;
    HistoryFileAsk ask;
    int written;
    char why[ERR_MSG_MAX_LEN];
    unsigned long long why_length;
    HistoryFileAsk next;
    int waits;
    int here;
} HistoryFile;

static HistoryFile s_file;

static int history_is(const char *one, const char *other)
{
    return cellul.eq(&(CatenaFinitaCfg){.src = one, .other = other, .cap = LABEL_MAX_LEN});
}

// the message `id` as the notice of a refusal. Always 0
static int history_refused(const char *id)
{
    notice_post(&(NoticesCfg){.text = command_line_message(id), .failed = 1});
    return 0;
}

// the text of `err_msg` as the notice of a refusal, or the message `id` where it is empty. Always 0
static int history_refused_why(VerbaLinea *err_msg, const char *why, const char *id)
{
    const int known = mmgr_line_finish(err_msg) != 0ULL;
    notice_post(&(NoticesCfg){.text = known ? why : command_line_message(id), .failed = 1});
    return 0;
}

// The comparison of `args` in the diff view, which the window opens over the editor. Where a worker reads git for it,
// cli_view_commands_step opens it. 1, or 0 with a notice
static int history_compared(const CliDiffViewSourceErrMsgCfg *args)
{
    char why[ERR_MSG_MAX_LEN];
    VerbaLinea err_msg = {why, EMBED_SIZEOF(why), 0ULL};
    CliDiffViewSourceErrMsgCfg source = *args;
    source.root = command_line_root();
    source.err_msg = &err_msg;
    int open = 0;
    source.open_out = &open;
    if (!cli_diff_view_source_err_msg.begin(&source))
    {
        return history_refused_why(&err_msg, why, "window-notice.compare-failed");
    }
    if (open)
    {
        cli_view_commands_over_set(CLI_VIEW_OVER_CHANGES);
    }
    return 1;
}

// the stamp of a save that `word` writes, into `stamp`. 1, or 0 where the word is no whole number
static int history_stamp(const char *word, unsigned long long *stamp)
{
    const unsigned long long size = cellul.len(&(CatenaFinitaCfg){.src = word, .cap = 32ULL});
    unsigned long long end = 0ULL;
    *stamp = EMBED_CALL(text_at_size.number, TextAtSizeCfg, .text = word, .at = 0ULL, .size = size, .end = &end);
    return (size != 0ULL) && (end == size);
}

// ---- the commits ----

// a file as a commit left it against the file as it is, or against a second commit
static int history_commit(const CliViewCommandsCfg *args)
{
    const int second = args->count > 2u;
    return history_compared(
        &(CliDiffViewSourceErrMsgCfg){.source = second ? CLI_DIFF_VIEW_COMMITS : CLI_DIFF_VIEW_COMMIT,
                                      .path = args->words[0],
                                      .id = args->words[1],
                                      .other_id = second ? args->words[2] : EMBED_NULL});
}

// the changes that the commit of the first word made to the file of the second
static int history_commit_changes(const CliViewCommandsCfg *args)
{
    return history_compared(
        &(CliDiffViewSourceErrMsgCfg){.source = CLI_DIFF_VIEW_PARENT, .path = args->words[1], .id = args->words[0]});
}

// `text` on `line` with an underscore for each slash, so that the text names one file
static void history_name_put(VerbaLinea *line, const char *text)
{
    const unsigned long long length = cellul.len(&(CatenaFinitaCfg){.src = text, .cap = PATH_MAX_LEN});
    unsigned long long at = 0ULL;
    while (at < length)
    {
        const char *const slash = cellul.chr(&(CatenaFinitaCfg){.src = text + at, .cap = length - at, .byte = '/'});
        // the slash is inside the text, at or after `at`
        const unsigned long long end = (slash != EMBED_NULL) ? (unsigned long long)(slash - text) : length;
        (void)mmgr_line_put_n(line, text + at, end - at);
        if (slash != EMBED_NULL)
        {
            mmgr_line_ch(line, '_');
        }
        at = end + 1ULL;
    }
}

// the file as the commit left it, read from git and written to its own file, by the thread that has the work
static void history_file_read(void *context)
{
    // Explicit cast reads the context as the file that the work names
    HistoryFile *const file = (HistoryFile *)context;
    VerbaLinea err_msg = {file->why, EMBED_SIZEOF(file->why), 0ULL};
    PlatformText text;
    platform_text_begun(&text, HISTORY_TEXT_BYTES, platform_place_g_view_owner, PLATFORM_TIER_TEMPORARY);
    const int read = (text.cell != EMBED_NULL) &&
                     EMBED_CALL(cli_git_root_file.text_at, CliGitRootFileCfg, .root = file->ask.root,
                                .file = file->ask.file, .id = file->ask.id, .out = &text.line, .err_msg = &err_msg) &&
                     mmgr_line_ok(&text.line);
    const unsigned long long size = read ? mmgr_line_finish(&text.line) : 0ULL;
    file->written =
        read && EMBED_CALL(path_bytes_internal.file_append, PathBytesCtx, .path = file->ask.path,
                           .bytes = (size != 0ULL) ? platform_text_bytes(&text) : "", .size = size, .fresh = 1);
    platform_text_ended(&text);
    file->why_length = mmgr_line_finish(&err_msg);
}

// The file of the commit that waits given to a worker. Where no worker runs, this thread reads it
static void history_file_begun(void)
{
    s_file.waits = 0;
    s_file.ask = s_file.next;
    s_file.work.run = history_file_read;
    s_file.work.context = &s_file;
    if (!cli_git_work_begin(&s_file.work))
    {
        history_file_read(&s_file);
        s_file.here = 1;
    }
}

int cli_history_commands_waits(void)
{
    return s_file.work.going || s_file.here;
}

int cli_history_commands_step(void)
{
    if (!s_file.here && !cli_git_work_ended(&s_file.work))
    {
        return 0;
    }
    s_file.here = 0;
    if (s_file.waits)
    {
        // a later file took the place of this one
        history_file_begun();
        return 0;
    }
    if (s_file.written)
    {
        (void)cli_view_opens_own(s_file.ask.path);
        return 1;
    }
    notice_post(&(NoticesCfg){
        .text = (s_file.why_length != 0ULL) ? s_file.why : command_line_message("window-notice.cannot-open-file"),
        .failed = 1});
    return 1;
}

// The file of the first word as the commit of the second left it, in a file of its own in orior's folder. The editor
// opens that file, and an edit of it changes no commit. The name of the file has the commit, then the path. A worker
// reads the commit, and cli_history_commands_step opens the file
static int history_commit_file(const CliViewCommandsCfg *args)
{
    char home[PATH_MAX_LEN];
    HistoryFileAsk *const next = &s_file.next;
    if (!EMBED_CALL(folder_internal.home_folder, FolderCtx, .folder_out = home))
    {
        return history_refused("history.no-home-folder");
    }
    VerbaLinea line = {next->path, EMBED_SIZEOF(next->path), 0ULL};
    mmgr_line_put(&line, home);
    mmgr_line_put(&line, "/commit_");
    history_name_put(&line, args->words[1]);
    mmgr_line_ch(&line, '_');
    history_name_put(&line, args->words[0]);
    VerbaLinea root = {next->root, EMBED_SIZEOF(next->root), 0ULL};
    VerbaLinea file = {next->file, EMBED_SIZEOF(next->file), 0ULL};
    VerbaLinea id = {next->id, EMBED_SIZEOF(next->id), 0ULL};
    mmgr_line_put(&root, command_line_root());
    mmgr_line_put(&file, args->words[0]);
    mmgr_line_put(&id, args->words[1]);
    const int fits = (mmgr_line_finish(&line) != 0ULL) && (mmgr_line_finish(&root) != 0ULL) &&
                     (mmgr_line_finish(&file) != 0ULL) && (mmgr_line_finish(&id) != 0ULL);
    if (!fits)
    {
        return history_refused("window-notice.cannot-open-file");
    }
    s_file.waits = 1;
    if (!cli_history_commands_waits())
    {
        history_file_begun();
    }
    return 1;
}

// ---- Local History ----

static int history_difference(const CliViewCommandsCfg *args)
{
    unsigned long long stamp = 0ULL;
    if ((args->count < 2u) || !history_stamp(args->words[1], &stamp))
    {
        return history_refused("history.words-needed");
    }
    return history_compared(
        &(CliDiffViewSourceErrMsgCfg){.source = CLI_DIFF_VIEW_SNAPSHOT, .path = args->words[0], .at_ms = stamp});
}

// The save of the second word written over the view of the file of the first, which opens where no view holds it. The
// text goes from the first line to the end of the last as one step, and one undo takes it back
static int history_revert(const CliViewCommandsCfg *args)
{
    unsigned long long stamp = 0ULL;
    if ((args->count < 2u) || !history_stamp(args->words[1], &stamp))
    {
        return history_refused("history.words-needed");
    }
    char why[ERR_MSG_MAX_LEN];
    VerbaLinea err_msg = {why, EMBED_SIZEOF(why), 0ULL};
    PlatformText text;
    platform_text_begun(&text, HISTORY_TEXT_BYTES, platform_place_g_view_owner, PLATFORM_TIER_TEMPORARY);
    const int read = (text.cell != EMBED_NULL) &&
                     EMBED_CALL(cli_history.read, CliHistoryCfg, .root = command_line_root(), .path = args->words[0],
                                .at = stamp, .out = &text.line, .err_msg = &err_msg) &&
                     mmgr_line_ok(&text.line);
    const unsigned long long length = read ? mmgr_line_finish(&text.line) : 0ULL;
    if (!read)
    {
        platform_text_ended(&text);
        return history_refused_why(&err_msg, why, "window-notice.cannot-read-snapshot");
    }
    cli_place_commands_left();
    const int opened = view_file_open(command_line_root(), args->words[0], CLI_VIEW_OPENS_ROWS, CLI_VIEW_OPENS_COLUMNS,
                                      EMBED_NULL, &err_msg);
    char key[NAME_MAX_LEN];
    DocumentMarks marks;
    int written = 0;
    // the view that opened is among the views where its place is not negative
    if ((opened >= 0) && editor_view_key(&(ViewAtCfg){.at = (unsigned int)opened, .key_out = key}) &&
        document_marks(key, &marks))
    {
        cli_place_commands_came();
        s_wish |= CLI_HISTORY_WISH_SHOWN;
        const unsigned long long last = (marks.lines > 0ULL) ? marks.lines - 1ULL : 0ULL;
        unsigned long long units = 0ULL;
        (void)EMBED_CALL(document_line.line_units, DocumentLineUnitsCfg, .key = key, .line = last, .count = &units,
                         .dst = EMBED_NULL, .capacity = 0ULL, .from = 0ULL);
        (void)EMBED_CALL(view_input_table.input, ViewInputCfg, .key = key,
                         .input = &(ViewInput){.type = VIEW_REPLACE,
                                               .text = (length != 0ULL) ? platform_text_bytes(&text) : "",
                                               .length = length,
                                               .from = (Position){0ULL, 0ULL},
                                               .to = (Position){last, units}},
                         .err_msg = &err_msg);
        written = 1;
    }
    platform_text_ended(&text);
    return written ? 1 : history_refused_why(&err_msg, why, "window-notice.cannot-open-file");
}

// `count` numbers of the date on `line`, each `width` digits or more, with `between` before each but the first
static void history_digits_put(VerbaLinea *line, const unsigned long long *numbers, unsigned int count, char between)
{
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        if (at != 0u)
        {
            mmgr_line_ch(line, between);
        }
        mmgr_line_decimal(line, numbers[at], 2u);
    }
}

// The row of the save `stamp` of the file `path` in the menu, which runs the command `name`. The row shows the label of
// the command, then the day and the second of the save
static void history_row(const char *name, const char *command_label, const char *path, unsigned long long stamp)
{
    Civil civil = {1970u, 1u, 1u, 0u, 0u};
    EMBED_CALL(clock_civil, ClockCivilCtx, .seconds = stamp / 1000ULL, .civil_out = &civil);
    char label[LABEL_MAX_LEN];
    VerbaLinea line = {label, EMBED_SIZEOF(label), 0ULL};
    mmgr_line_put(&line, command_label);
    mmgr_line_put(&line, "  ");
    history_digits_put(&line, (const unsigned long long[]){civil.year, civil.month, civil.day}, 3u, '-');
    mmgr_line_ch(&line, ' ');
    history_digits_put(&line, (const unsigned long long[]){civil.hour, civil.minute, (stamp / 1000ULL) % 60ULL}, 3u,
                       ':');
    // the words of the row: the path of the file, a tab, then the stamp of the save
    char words[PATH_MAX_LEN];
    VerbaLinea words_line = {words, EMBED_SIZEOF(words), 0ULL};
    mmgr_line_put(&words_line, path);
    mmgr_line_ch(&words_line, '\t');
    mmgr_line_decimal(&words_line, stamp, 1u);
    if ((mmgr_line_finish(&line) != 0ULL) && (mmgr_line_finish(&words_line) != 0ULL))
    {
        menus_own_row(&(MenusCfg){.item = &(CommandLineItem){label, name, "", words, "", "", 0, 0, 0, 0, 0u}});
    }
}

// The `count` saves `stamps` of the file `path` in a menu, the newest first. The rows that compare come first, then a
// line, then the rows that write a save back
static void history_menu(const char *path, const unsigned long long *stamps, unsigned int count)
{
    static const char *const s_names[2] = {"history-difference", "history-revert"};
    const unsigned int shown = (count < HISTORY_ROWS) ? count : HISTORY_ROWS;
    menus_own_begin();
    for (unsigned int group = 0u; group < 2u; group += 1u)
    {
        CommandLineItem item;
        if (!menus_named(&(MenusCfg){.name = s_names[group], .item = &item}))
        {
            continue;
        }
        if (group != 0u)
        {
            menus_own_line();
        }
        for (unsigned int at = 0u; at < shown; at += 1u)
        {
            history_row(s_names[group], item.label, path, stamps[count - 1u - at]);
        }
    }
    s_wish |= CLI_HISTORY_WISH_MENU;
}

// The file on display against its newest save, or against the save that the word names. With no word and more than one
// save, the saves go in a menu
static int history_undo(const CliViewCommandsCfg *args)
{
    const int displayed = editor_view_displayed();
    char path[PATH_MAX_LEN];
    // the view on display is among the views where it is not negative
    if ((displayed < 0) || !view_path_at(&(ViewAtCfg){.at = (unsigned int)displayed, .path_out = path}))
    {
        return history_refused("editor.no-file");
    }
    unsigned long long stamps[HISTORY_SAVES];
    const unsigned int count =
        EMBED_CALL(cli_history_stamps_table.stamps, CliHistoryStampsCfg, .root = command_line_root(), .path = path,
                   .stamps_out = stamps, .capacity = HISTORY_SAVES);
    if (count == 0u)
    {
        return history_refused("history.none");
    }
    if ((args->count == 0u) && (count > 1u))
    {
        history_menu(path, stamps, count);
        return 1;
    }
    unsigned long long stamp = 0ULL;
    const int named = (args->count != 0u) && history_stamp(args->words[0], &stamp);
    return history_compared(&(CliDiffViewSourceErrMsgCfg){
        .source = CLI_DIFF_VIEW_SNAPSHOT, .path = path, .at_ms = named ? stamp : stamps[count - 1u]});
}

// the text of the clipboard against the file on display. The diff view has a copy of the text
static int history_clipboard(const CliViewCommandsCfg *args)
{
    (void)args;
    PlatformText text;
    platform_text_begun(&text, HISTORY_TEXT_BYTES, platform_place_g_view_owner, PLATFORM_TIER_TEMPORARY);
    if (text.cell != EMBED_NULL)
    {
        (void)command_line_clipboard_text_read(&(Ctx){.text_verba_linea_pointer = &text.line});
    }
    const int whole = (text.cell != EMBED_NULL) && mmgr_line_ok(&text.line);
    const unsigned long long length = whole ? mmgr_line_finish(&text.line) : 0ULL;
    int compared = 0;
    if (length != 0ULL)
    {
        compared = history_compared(&(CliDiffViewSourceErrMsgCfg){
            .source = CLI_DIFF_VIEW_CLIPBOARD, .text = platform_text_bytes(&text), .size = length});
    }
    else
    {
        (void)history_refused(whole ? "clipboard.no-text" : "clipboard.unreadable");
    }
    platform_text_ended(&text);
    return compared;
}

// ---- the table ----

unsigned int cli_history_commands_wish_taken(void)
{
    const unsigned int wish = s_wish;
    s_wish = 0u;
    return wish;
}

int cli_history_commands_command(const CliViewCommandsCfg *args)
{
    // `least` is the count of the words that the command needs
    static const struct
    {
        const char *name;
        unsigned int least;
        int (*run)(const CliViewCommandsCfg *args);
    } s_commands[] = {
        {"commit-compare", 2u, history_commit},
        {"commit-file-changes", 2u, history_commit_changes},
        {"commit-open", 2u, history_commit_file},
        {"compare-clipboard", 0u, history_clipboard},
        {"history-difference", 0u, history_difference},
        {"history-revert", 0u, history_revert},
        {"undo-history", 0u, history_undo},
    };
    for (unsigned int at = 0u; at < EMBED_SIZEOF(s_commands) / EMBED_SIZEOF(s_commands[0]); at += 1u)
    {
        if (history_is(args->name, s_commands[at].name))
        {
            *args->ran_out = (args->count < s_commands[at].least)
                                 ? EMBED_CALL(cli_view_commands.ask, CliViewCommandsCfg, .name = args->name)
                                 : s_commands[at].run(args);
            return 1;
        }
    }
    return 0;
}
