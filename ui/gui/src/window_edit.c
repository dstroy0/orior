// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// window_edit.c: the runs of SQL, the actions of the language servers and the steps through the problems. Also the
// macros, the status bar's layout, and the Edit and File menus' commands.
#include "../../cli/src/editor/code_page.h"
#include "../../../includes/messages/messages.h"
#include "window_internal.h"
#include "../../../includes/command_line/cli_internal_calls.h"

// One run of SQL from the editor. It holds the place of the cursor and the anchor, and whether the whole text runs.
// Last, it holds whether the Database pane took the run
typedef struct
{
    CliPosition cursor;
    CliPosition anchor;
    int whole;
    int started;
} WindowSqlRun;

// A place in a text read whole: the text, `length` bytes, and the place
typedef struct
{
    const char *text;
    unsigned long long length;
    CliPosition place;
} WindowSqlByte;

// the byte of `text` where the place `place` falls: its line's start, and the column's byte on it
EMBED_INLINE unsigned long long window_sql_byte(const WindowSqlByte *args)
{
    const char *const text = args->text;
    const unsigned long long length = args->length;
    const CliPosition place = args->place;
    unsigned long long at = 0ULL;
    for (unsigned long long line = 0ULL; (line < place.line) && (at < length); line += 1ULL)
    {
        const char *const end = cellul.chr(&(CatenaFinitaCfg){.src = text + at, .cap = length - at, .byte = '\n'});
        at = (end != NULL) ? (unsigned long long)(end - text) + 1ULL : length;
    }
    const char *const line_end = cellul.chr(&(CatenaFinitaCfg){.src = text + at, .cap = length - at, .byte = '\n'});
    const unsigned long long size = (line_end != NULL) ? (unsigned long long)(line_end - text) - at : length - at;
    // a column is far inside what an unsigned int counts
    return at + EMBED_CALL(cli_edits_line.text_byte_get, CliEditsLineCfg, .line = text + at, .size = size,
                           .col = (unsigned int)place.col);
}

// The view's text read whole, and the SQL that the run takes sent to the Database pane's chosen connection. This SQL
// is the whole text, or the choice where the view has one. Else it is the statement around the cursor, from the `;`
// before it to the `;` after it
static void window_sql_text(const CliEachTextLengthCfg *args)
{
    WindowSqlRun *const run = args->context;
    unsigned long long from = 0ULL;
    unsigned long long to = args->length;
    if (!run->whole)
    {
        const unsigned long long cursor = EMBED_CALL(window_sql_byte, WindowSqlByte, .text = args->text,
                                                     .length = args->length, .place = run->cursor);
        const unsigned long long anchor = EMBED_CALL(window_sql_byte, WindowSqlByte, .text = args->text,
                                                     .length = args->length, .place = run->anchor);
        from = (anchor < cursor) ? anchor : cursor;
        to = (anchor < cursor) ? cursor : anchor;
        if (from == to)
        {
            const char *const before = cellul.chr_last(&(CatenaFinitaCfg){.src = args->text, .cap = from, .byte = ';'});
            const char *const after =
                cellul.chr(&(CatenaFinitaCfg){.src = args->text + from, .cap = args->length - from, .byte = ';'});
            from = (before != NULL) ? (unsigned long long)(before - args->text) + 1ULL : 0ULL;
            to = (after != NULL) ? (unsigned long long)(after - args->text) : args->length;
        }
    }
    // the blanks at either end left out
    from += cellul.span(&(CatenaFinitaCfg){.src = args->text + from, .cap = to - from, .other = CLI_TEXT_WHITE});
    to -=
        (to > from)
            ? cellul.span_last(&(CatenaFinitaCfg){.src = args->text + from, .cap = to - from, .other = CLI_TEXT_WHITE})
            : 0ULL;
    run->started = (to > from) && EMBED_CALL(cli_db_pane.run, CliDbPaneCfg, .statement = args->text + from,
                                             .size = to - from, .answered = 0, .root = cli_command_line_root());
}

// The SQL of the view displayed run on the Database pane's chosen connection. It is the whole file where `on` is 1.
// Else it is the statement at the cursor or the choice. 1, or 0 with a notice
int window_sql_run(const GuiWindowCtx *args)
{
    const char *const key = EMBED_CALL(window_displayed_key, GuiWindowCtx, .at = 0u);
    WindowSqlRun run;
    memor.set(&(MemoriaCfg){.dst = &run, .val = 0, .bytes = sizeof(run)});
    run.whole = args->on;
    if ((key == NULL) ||
        !cli_view_cursor(&(CliViewCursorCfg){.key = key, .cursor = &run.cursor, .anchor = &run.anchor}))
    {
        cli_notice_post(&(CliNoticesCfg){.text = cli_message("sql.no-file"), .failed = 1});
        return 0;
    }
    (void)EMBED_CALL(cli_document_key.text_each, CliDocumentKeyCfg, .key = key, .each = window_sql_text,
                     .context = &run);
    if (!run.started)
    {
        cli_notice_post(&(CliNoticesCfg){.text = cli_message("sql.busy"), .failed = 1});
    }
    return run.started;
}

// The max bytes of the titles of a code action ask, a line each, and of the edits of one action
#define GUI_WINDOW_ACTIONS_BYTES 8192u
#define GUI_WINDOW_ACT_BYTES (1u << 20u)

// The action titled `name` of the last ask carried out. Its edits go into the views of the tree, and a command's edits
// come later from its server. A notice tells what changed or why it failed. 1, or 0 with a notice
int window_act(const GuiWindowCtx *args)
{
    GuiWindow *const window = args->window;
    char why[CLI_ERR_MSG_MAX_LEN];
    VerbaLinea err_msg = {why, sizeof(why), 0ULL};
    PlatformText edits;
    platform_text_begun(&edits, GUI_WINDOW_ACT_BYTES, platform_place_g_cli_view_owner, PLATFORM_TIER_TEMPORARY);
    int done = cli_servers_act(&(CliServersActionsCfg){
        .title = args->name, .root = cli_command_line_root(), .out = &edits.line, .err_msg = &err_msg});
    unsigned int files = 0u;
    if (done && (platform_text_size(&edits) > 0ULL))
    {
        done = cli_servers_edits_write(&(CliServersEditsCfg){.root = cli_command_line_root(),
                                                             .text = edits.cell,
                                                             .size = platform_text_size(&edits),
                                                             .rows = window->rows,
                                                             .columns = window->columns,
                                                             .files_out = &files,
                                                             .err_msg = &err_msg}) >= 0;
    }
    platform_text_ended(&edits);
    if (!done)
    {
        why[(mmgr_line_finish(&err_msg) != 0ULL) ? err_msg.at : 0ULL] = '\0';
        EMBED_CALL(window_failed_notice, GuiWindowCtx, .key = "window-edit.quick-fix-did-not", .name = why);
        return 0;
    }
    EMBED_CALL(window_joined_notice, GuiWindowCtx, .key = "window-edit.applied", .name = args->name, .on = 0);
    EMBED_CALL(window_displayed, GuiWindowCtx, .window = window);
    return 1;
}

// The kind of code action that the command `name` asks for, as its catalog item's `action` names it: NULL where it
// asks for none
const char *window_refactor_kind(const GuiWindowCtx *args)
{
    CliItem item;
    return (cli_menus_named(&(CliMenusCfg){.name = args->name, .item = &item}) && (item.action != NULL) &&
            (item.action[0] != '\0'))
               ? item.action
               : NULL;
}

// The code actions at the cursor of the view displayed, over its choice where it has one. `value` narrows them to a
// kind, NULL for every kind. A lone action of a kind runs at once. More open a menu at the caret, a row for each, which
// runs quick-fix-apply with its title. 1, or 0 with a notice where there is none
int window_actions_open(const GuiWindowCtx *args)
{
    GuiWindow *const window = args->window;
    const char *const key = EMBED_CALL(window_displayed_key, GuiWindowCtx, .at = 0u);
    char path[CLI_PATH_MAX_LEN];
    CliPosition cursor;
    CliPosition anchor;
    // the language servers know a file by the whole path that its view serves
    if ((key == NULL) || !EMBED_CALL(cli_view_full_type.serve, CliViewFullTypeCfg, .key = key, .full_out = path) ||
        !cli_view_cursor(&(CliViewCursorCfg){.key = key, .cursor = &cursor, .anchor = &anchor}))
    {
        cli_notice_post(&(CliNoticesCfg){.text = cli_message("editor.no-file"), .failed = 1});
        return 0;
    }
    const int before = (anchor.line < cursor.line) || ((anchor.line == cursor.line) && (anchor.col < cursor.col));
    const CliPosition from = before ? anchor : cursor;
    const CliPosition to = before ? cursor : anchor;
    char titles[GUI_WINDOW_ACTIONS_BYTES];
    VerbaLinea out = {titles, sizeof(titles), 0ULL};
    char why[CLI_ERR_MSG_MAX_LEN];
    VerbaLinea err_msg = {why, sizeof(why), 0ULL};
    // a place in a file is far inside what an unsigned int counts
    const int count =
        cli_servers_actions(&(CliServersActionsCfg){.path = path,
                                                    .from = {(unsigned int)from.line, (unsigned int)from.col},
                                                    .to = {(unsigned int)to.line, (unsigned int)to.col},
                                                    .only = args->value,
                                                    .out = &out,
                                                    .err_msg = &err_msg});
    if ((count <= 0) || (mmgr_line_finish(&out) == 0ULL))
    {
        why[(mmgr_line_finish(&err_msg) != 0ULL) ? err_msg.at : 0ULL] = '\0';
        cli_notice_post(
            &(CliNoticesCfg){.text = (count < 0) ? why : cli_message("window-notice.no-code-actions"), .failed = 1});
        return 0;
    }
    // each title ended in place at its line end, a row of the menu
    const char *line = titles;
    cli_menus_own_begin();
    for (int at = 0; at < count; at += 1)
    {
        char *const end = (char *)cellul.chr(&(CatenaFinitaCfg){.src = line, .cap = sizeof(titles), .byte = '\n'});
        if (end == NULL)
        {
            break;
        }
        *end = '\0';
        cli_menus_own_row(
            &(CliMenusCfg){.item = &(CliItem){line, "quick-fix-apply", "", line, "", "", 0, 0, 0, 0, 0u}});
        line = end + 1;
    }
    if ((count == 1) && (args->value != NULL))
    {
        return EMBED_CALL(window_act, GuiWindowCtx, .window = window, .name = titles);
    }
    const GuiRect caret =
        EMBED_CALL(gui_editor_position.caret_rect, GuiEditorPositionCfg, .editor_read = &window->editor,
                   .glyphs = &window->glyphs, .place = window->frame.editor, .scale = window->frame.scale);
    cli_menus_own_open(&(CliMenusCfg){.rows = NULL,
                                      .count = cli_menus_own_count(),
                                      .place = CLI_MENU_PLACE_POINT,
                                      .x = caret.x,
                                      .y = caret.y + caret.height});
    EMBED_CALL(window_menus_positioned, GuiWindowCtx, .window = window);
    return 1;
}

// A diagnostic's place among the problems: the number of its file among the file rows from 1, its line and its column,
// and its row. `found` is 0 where no diagnostic took the place yet
typedef struct
{
    unsigned int file;
    unsigned long long line;
    unsigned long long col;
    unsigned int at;
    int found;
} WindowProblemPlace;

// whether the place `one` comes before the place `other`: by file, then by line, then by column
EMBED_INLINE int window_problem_before(const WindowProblemPlace *one, const WindowProblemPlace *other)
{
    return (one->file != other->file)
               ? (one->file < other->file)
               : ((one->line != other->line) ? (one->line < other->line) : (one->col < other->col));
}

// The next diagnostic after the cursor among the problems opened at its place, or where `on` is 0 the one before it.
// The displayed file's diagnostics go by their places. After its last comes the first of the next file in the
// problems' order, and after the last file the first again. The walk goes past the rows of a closed file. 1, or 0
// where the problems hold none
int window_problem_go(const GuiWindowCtx *args)
{
    GuiWindow *const window = args->window;
    const int forward = args->on;
    char path[CLI_PATH_MAX_LEN];
    unsigned long long line = 0ULL;
    const int shown =
        EMBED_CALL(window_displayed_place, GuiWindowCtx, .window_read = window, .value_out = path, .row_out = &line);
    // the cursor's place, in the displayed file's number once the walk finds its row, else in none
    WindowProblemPlace cursor = {0u, line, shown ? window->editor.frame->cursor.col : 0ULL, 0u, 1};
    WindowProblemPlace near = {0u, 0ULL, 0ULL, 0u, 0};
    WindowProblemPlace wrapped = {0u, 0ULL, 0ULL, 0u, 0};
    unsigned int file = 0u;
    CliProblemRow row;
    for (unsigned int at = 0u; cli_servers_problems_row(&(CliServersProblemsCfg){.at = at, .row = &row}); at += 1u)
    {
        if (row.is_file)
        {
            file += 1u;
            cursor.file = (shown && (cursor.file == 0u) &&
                           cellul.eq(&(CatenaFinitaCfg){.src = row.path, .other = path, .cap = CLI_PATH_MAX_LEN}))
                              ? file
                              : cursor.file;
            continue;
        }
        const WindowProblemPlace place = {file, row.line, row.col, at, 1};
        // a place in a file before the displayed one's row stands before the cursor, and the cursor's file number is
        // 0 until its row comes
        const WindowProblemPlace from = {(cursor.file != 0u) ? cursor.file : (shown ? 0xffffffffu : 0u), cursor.line,
                                         cursor.col, 0u, 1};
        const int past = forward ? window_problem_before(&from, &place) : window_problem_before(&place, &from);
        if (past &&
            (!near.found || (forward ? window_problem_before(&place, &near) : window_problem_before(&near, &place))))
        {
            near = place;
        }
        if (!wrapped.found ||
            (forward ? window_problem_before(&place, &wrapped) : window_problem_before(&wrapped, &place)))
        {
            wrapped = place;
        }
    }
    const WindowProblemPlace *const chosen = near.found ? &near : (wrapped.found ? &wrapped : NULL);
    if ((chosen == NULL) || !cli_servers_problems_row(&(CliServersProblemsCfg){.at = chosen->at, .row = &row}))
    {
        cli_notice_post(&(CliNoticesCfg){.text = cli_message("problems.none"), .failed = 0});
        return 0;
    }
    const CliPosition place = {row.line, row.col};
    EMBED_CALL(window_file_open, GuiWindowCtx, .window = window, .name = row.path, .place = &place);
    return 1;
}

// The keys bound to retained macros, each saved as `keys.macro.` and the macro's name. The window reads them at its
// start and keeps them as the reader binds them. A key press reads them here and not from the disk. Each binding is the
// macro's name and its keys, at most GUI_WINDOW_MACRO_BOUND of them
#define GUI_WINDOW_MACRO_KEYS_KEY "keys.macro."
#define GUI_WINDOW_MACRO_BOUND 32u
typedef struct
{
    char name[CLI_NAME_MAX_LEN];
    char keys[CLI_NAME_MAX_LEN];
} GuiMacroBinding;
static GuiMacroBinding s_macro_bound[GUI_WINDOW_MACRO_BOUND];
static unsigned int s_macro_bound_count;

// The macro `name` bound to the keys `value`, or its binding taken out where `value` is NULL or empty. 1, or 0 where
// the bindings are full or a text passes its bound
EMBED_INLINE int window_macro_bind(const GuiWindowCtx *args)
{
    unsigned int at = 0u;
    while ((at < s_macro_bound_count) &&
           !cellul.eq(&(CatenaFinitaCfg){.src = s_macro_bound[at].name, .other = args->name, .cap = CLI_NAME_MAX_LEN}))
    {
        at += 1u;
    }
    if ((args->value == NULL) || (args->value[0] == '\0'))
    {
        if (at < s_macro_bound_count)
        {
            s_macro_bound_count -= 1u;
            s_macro_bound[at] = s_macro_bound[s_macro_bound_count];
        }
        return 1;
    }
    const unsigned long long name_length = cellul.len(&(CatenaFinitaCfg){.src = args->name, .cap = CLI_NAME_MAX_LEN});
    const unsigned long long keys_length = cellul.len(&(CatenaFinitaCfg){.src = args->value, .cap = CLI_NAME_MAX_LEN});
    if ((at == GUI_WINDOW_MACRO_BOUND) || (name_length >= CLI_NAME_MAX_LEN) || (keys_length >= CLI_NAME_MAX_LEN))
    {
        return 0;
    }
    memor.cpy(&(MemoriaCfg){.dst = s_macro_bound[at].name, .src = args->name, .bytes = name_length + 1ULL});
    memor.cpy(&(MemoriaCfg){.dst = s_macro_bound[at].keys, .src = args->value, .bytes = keys_length + 1ULL});
    s_macro_bound_count += (at == s_macro_bound_count) ? 1u : 0u;
    return 1;
}

// the bindings read from the saved `entries`, the ones before forgotten
void window_macro_bindings_read(const GuiWindowCtx *args)
{
    s_macro_bound_count = 0u;
    for (unsigned int at = 0u; at < args->entries->count; at += 1u)
    {
        char key[CLI_PATH_MAX_LEN];
        char value[CLI_NAME_MAX_LEN];
        const char *const read = cli_state_entry_key(
            &(CliStateEntryCfg){.entries = args->entries, .at = at, .out = key, .capacity = sizeof(key)});
        if ((read == NULL) || !cellul.starts(&(CatenaFinitaCfg){
                                  .src = read, .other = GUI_WINDOW_MACRO_KEYS_KEY, .cap = CLI_PATH_MAX_LEN}))
        {
            continue;
        }
        const char *const keys = cli_state_entry_value(
            &(CliStateEntryCfg){.entries = args->entries, .key = read, .out = value, .capacity = sizeof(value)});
        (void)EMBED_CALL(window_macro_bind, GuiWindowCtx, .name = read + sizeof(GUI_WINDOW_MACRO_KEYS_KEY) - 1u,
                         .value = keys);
    }
}

// The status bar's items: their order from the right as names with a space between, and the names of those it hides
#define GUI_WINDOW_STATUS_ORDER_KEY "status.order"
#define GUI_WINDOW_STATUS_HIDDEN_KEY "status.hidden"

// where the status bar's items go, as the reader sets them and the settings keep them
GuiStatusLayout g_window_status_layout = GUI_STATUS_LAYOUT_FIRST;

// the status bar's item named `name`: its number, or GUI_STATUS_ITEMS where it is none of them
EMBED_INLINE unsigned int window_status_item(const GuiWindowCtx *args)
{
    unsigned int item = 0u;
    while ((item < GUI_STATUS_ITEMS) &&
           !EMBED_CALL(window_is, GuiWindowCtx, .name = args->name, .key = g_gui_status_items[item]))
    {
        item += 1u;
    }
    return item;
}

// the status bar's layout saved as its two settings, each taken out where it is as the bar starts
EMBED_INLINE void window_status_saved(void)
{
    char order[GUI_STATUS_ITEMS * 16u];
    char hidden[GUI_STATUS_ITEMS * 16u];
    VerbaLinea order_line = {order, sizeof(order), 0ULL};
    VerbaLinea hidden_line = {hidden, sizeof(hidden), 0ULL};
    int first = 1;
    for (unsigned int at = 0u; at < GUI_STATUS_ITEMS; at += 1u)
    {
        mmgr_line_put(&order_line, (at != 0u) ? " " : "");
        mmgr_line_put(&order_line, g_gui_status_items[g_window_status_layout.order[at]]);
        first = first && (g_window_status_layout.order[at] == at);
        if ((g_window_status_layout.hidden & (1u << at)) != 0u)
        {
            mmgr_line_put(&hidden_line, (hidden_line.at != 0ULL) ? " " : "");
            mmgr_line_put(&hidden_line, g_gui_status_items[at]);
        }
    }
    (void)mmgr_line_finish(&order_line);
    (void)mmgr_line_finish(&hidden_line);
    EMBED_CALL(window_setting_save, GuiWindowCtx, .key = GUI_WINDOW_STATUS_ORDER_KEY, .value = first ? NULL : order);
    EMBED_CALL(window_setting_save, GuiWindowCtx, .key = GUI_WINDOW_STATUS_HIDDEN_KEY,
               .value = (hidden[0] != '\0') ? hidden : NULL);
}

// The status bar's layout read back from `entries`. An order that names items takes the place of the order as the bar
// starts. Its items go first, each once, and the items that it does not name follow in the order of their numbers. Each
// item that the hidden list names hides
void window_status_layout_read(const GuiWindowCtx *args)
{
    char text[GUI_STATUS_ITEMS * 16u];
    char copied[GUI_STATUS_ITEMS * 16u];
    const char *words[GUI_WINDOW_WORDS];
    const char *const order = cli_state_entry_value(&(CliStateEntryCfg){
        .entries = args->entries, .key = GUI_WINDOW_STATUS_ORDER_KEY, .out = text, .capacity = sizeof(text)});
    const unsigned int count = (order != NULL) ? EMBED_CALL(window_words_split, GuiWindowCtx, .name = order,
                                                            .value_out = copied, .words_out = words, .byte = ' ')
                                               : 0u;
    GuiStatusLayout read = {{0u}, 0u};
    unsigned int seen = 0u;
    unsigned int placed = 0u;
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        const unsigned int item = EMBED_CALL(window_status_item, GuiWindowCtx, .name = words[at]);
        if ((item < GUI_STATUS_ITEMS) && ((seen & (1u << item)) == 0u))
        {
            // an item's number is below GUI_STATUS_ITEMS, which an unsigned char holds
            read.order[placed] = (unsigned char)item;
            placed += 1u;
            seen |= 1u << item;
        }
    }
    for (unsigned int item = 0u; (placed != 0u) && (item < GUI_STATUS_ITEMS); item += 1u)
    {
        if ((seen & (1u << item)) == 0u)
        {
            // an item's number is below GUI_STATUS_ITEMS, which an unsigned char holds
            read.order[placed] = (unsigned char)item;
            placed += 1u;
        }
    }
    if (placed == GUI_STATUS_ITEMS)
    {
        memor.cpy(&(MemoriaCfg){.dst = g_window_status_layout.order, .src = read.order, .bytes = sizeof(read.order)});
    }
    const char *const hidden = cli_state_entry_value(&(CliStateEntryCfg){
        .entries = args->entries, .key = GUI_WINDOW_STATUS_HIDDEN_KEY, .out = text, .capacity = sizeof(text)});
    const unsigned int hides = (hidden != NULL) ? EMBED_CALL(window_words_split, GuiWindowCtx, .name = hidden,
                                                             .value_out = copied, .words_out = words, .byte = ' ')
                                                : 0u;
    g_window_status_layout.hidden = 0u;
    for (unsigned int at = 0u; at < hides; at += 1u)
    {
        const unsigned int item = EMBED_CALL(window_status_item, GuiWindowCtx, .name = words[at]);
        g_window_status_layout.hidden |= (item < GUI_STATUS_ITEMS) ? (1u << item) : 0u;
    }
}

// Status bar's commands. One shows or hides an item, by its word or the other of what it is. One moves an item a place
// to the left or the right. One sets the bar back as it starts. Each saves the layout. 1, or 0 with a notice where the
// words name no item or no way
int window_status_run(const GuiWindowCtx *args)
{
    if (EMBED_CALL(window_is, GuiWindowCtx, .name = args->name, .key = "status-reset"))
    {
        const GuiStatusLayout first = GUI_STATUS_LAYOUT_FIRST;
        g_window_status_layout = first;
        window_status_saved();
        return 1;
    }
    const unsigned int item =
        (args->count != 0u) ? EMBED_CALL(window_status_item, GuiWindowCtx, .name = args->words[0]) : GUI_STATUS_ITEMS;
    if (item == GUI_STATUS_ITEMS)
    {
        cli_notice_post(&(CliNoticesCfg){.text = cli_message("status.item-needed"), .failed = 1});
        return 0;
    }
    if (EMBED_CALL(window_is, GuiWindowCtx, .name = args->name, .key = "status-show"))
    {
        const int shown = (g_window_status_layout.hidden & (1u << item)) == 0u;
        const int on = EMBED_CALL(window_switch_next, GuiWindowCtx, .words = args->words + 1, .count = args->count - 1u,
                                  .on = shown);
        g_window_status_layout.hidden =
            on ? (g_window_status_layout.hidden & ~(1u << item)) : (g_window_status_layout.hidden | (1u << item));
        window_status_saved();
        return 1;
    }
    // a move to the left is a place further from the right end
    const int left = (args->count > 1u) && EMBED_CALL(window_is, GuiWindowCtx, .name = args->words[1], .key = "left");
    const int right = (args->count > 1u) && EMBED_CALL(window_is, GuiWindowCtx, .name = args->words[1], .key = "right");
    unsigned int at = 0u;
    while ((at < GUI_STATUS_ITEMS) && (g_window_status_layout.order[at] != item))
    {
        at += 1u;
    }
    const unsigned int to = left ? at + 1u : ((right && (at > 0u)) ? at - 1u : at);
    if (!left && !right)
    {
        cli_notice_post(&(CliNoticesCfg){.text = cli_message("status.side-needed"), .failed = 1});
        return 0;
    }
    if ((to < GUI_STATUS_ITEMS) && (to != at))
    {
        const unsigned char moved = g_window_status_layout.order[to];
        g_window_status_layout.order[to] = g_window_status_layout.order[at];
        g_window_status_layout.order[at] = moved;
        window_status_saved();
    }
    return 1;
}

// the retained macro whose keys are the key `name`, NULL for none
const char *window_macro_keyed(const GuiWindowCtx *args)
{
    for (unsigned int at = 0u; at < s_macro_bound_count; at += 1u)
    {
        if (cli_menus_keys_name(&(CliMenusCfg){.keys = s_macro_bound[at].keys, .name = args->name}))
        {
            return s_macro_bound[at].name;
        }
    }
    return NULL;
}

// the Edit menu's commands run here: whether `name` is one
int window_edit_is(const GuiWindowCtx *args)
{
    static const char *const s_edit_commands[] = {
        "undo-history",       "compare-clipboard",  "macro-record", "macro-play",     "macro-retain",
        "continuation",       "operator-next-line", "doc-margin",   "commit-compare", "commit-file-changes",
        "history-difference", "history-revert",     "macro-forget", "macro-keys",     "commit-open"};
    return EMBED_CALL(window_name_among, GuiWindowCtx, .name = args->name, .words = s_edit_commands,
                      .count = sizeof(s_edit_commands) / sizeof(s_edit_commands[0]));
}

// A key or a text the view takes, put as a line of the macro while a macro records and no record plays. `key` is the
// line's type, `key` or `text`, and `name` its `row` bytes, with a backslash and a line break escaped. A record the
// macro's bytes cannot hold ends the macro
void window_macro_recorded(const GuiWindowCtx *args)
{
    GuiWindow *const window = args->window;
    if (!window->macro_recording || window->macro_playing)
    {
        return;
    }
    VerbaLinea line = {window->macro + window->macro_length, (sizeof(window->macro) - 1u) - window->macro_length, 0ULL};
    mmgr_line_put(&line, args->key);
    mmgr_line_ch(&line, ' ');
    for (unsigned long long at = 0ULL; at < args->row; at += 1ULL)
    {
        const char byte = args->name[at];
        if (byte == '\\')
        {
            mmgr_line_put(&line, "\\\\");
        }
        else if (byte == '\n')
        {
            mmgr_line_put(&line, "\\n");
        }
        else
        {
            mmgr_line_ch(&line, byte);
        }
    }
    mmgr_line_ch(&line, '\n');
    if (!mmgr_line_ok(&line))
    {
        window->macro_recording = 0;
        cli_notice_post(&(CliNoticesCfg){.text = cli_message("macro.full"), .failed = 1});
        window->macro[window->macro_length] = '\0';
        return;
    }
    window->macro_length += line.at;
    window->macro[window->macro_length] = '\0';
}

// the macro `name`, `row` bytes of lines, played once: each `key` line's name sent to the view as a key, each `text`
// line's bytes typed, the escapes undone
EMBED_INLINE void window_macro_played(const GuiWindowCtx *args)
{
    GuiWindow *const window = args->window;
    const char *const text = args->name;
    const unsigned long long size = args->row;
    window->macro_playing = 1;
    unsigned long long at = 0ULL;
    while (at < size)
    {
        const unsigned long long end = at + EMBED_CALL(cli_text_at_size_classes.to_any, CliTextAtSizeClassesCfg,
                                                       .text = text + at, .at = 0ULL, .size = size - at, .set = "\n");
        const int keyed = cellul.starts(&(CatenaFinitaCfg){.src = text + at, .other = "key ", .cap = end - at});
        const int typed = cellul.starts(&(CatenaFinitaCfg){.src = text + at, .other = "text ", .cap = end - at});
        unsigned long long read = at + (keyed ? 4ULL : 5ULL);
        char line[GUI_WINDOW_MACRO_BYTES];
        unsigned long long length = 0ULL;
        // the bytes up to each backslash copied whole, the byte after it its escape: n a line feed, any other itself
        while ((keyed || typed) && (read < end))
        {
            const unsigned long long plain =
                EMBED_CALL(cli_text_at_size_classes.to_any, CliTextAtSizeClassesCfg, .text = text + read, .at = 0ULL,
                           .size = end - read, .set = "\\");
            memor.cpy(&(MemoriaCfg){.dst = line + length, .src = text + read, .bytes = plain});
            length += plain;
            read += plain;
            if (read < end)
            {
                const int escaped = (read + 1ULL < end);
                line[length] = escaped ? ((text[read + 1ULL] == 'n') ? '\n' : text[read + 1ULL]) : text[read];
                length += 1ULL;
                read += escaped ? 2ULL : 1ULL;
            }
        }
        line[length] = '\0';
        if (keyed)
        {
            EMBED_CALL(window_key_take, GuiWindowCtx, .window = window, .name = line, .on = 0);
        }
        else if (typed)
        {
            const CliViewInput input = {.type = CLI_VIEW_TEXT, .text = line, .length = length};
            EMBED_CALL(window_editing, GuiWindowCtx, .window = window, .on = 1);
            EMBED_CALL(window_view_input, GuiWindowCtx, .window = window, .view_input = &input, .edited = 1);
        }
        at = end + 1ULL;
    }
    window->macro_playing = 0;
}

// The file `name` as the commit `value` left it, opened in the editor. The text goes in a cell of the temporary tier
// for this call alone, GUI_WINDOW_CLIPBOARD_BYTES at the most. A text past that refuses with a notice. The file of the
// text is in orior's folder: `commit_`, the commit's id, an underscore, then the path with each slash an underscore.
// 1, or 0 with the reason posted
EMBED_INLINE int window_commit_file_open(const GuiWindowCtx *args)
{
    char why[CLI_ERR_MSG_MAX_LEN];
    VerbaLinea err_msg = {why, sizeof(why), 0ULL};
    char home[CLI_PATH_MAX_LEN];
    char path[CLI_PATH_MAX_LEN];
    VerbaLinea line = {path, sizeof(path), 0ULL};
    if (EMBED_CALL(cli_folder_internal.home_folder, CliFolderCtx, .folder_out = home))
    {
        mmgr_line_put(&line, home);
        mmgr_line_put(&line, "/commit_");
        mmgr_line_put(&line, args->value);
        mmgr_line_ch(&line, '_');
        const char *const name = args->name;
        const unsigned long long length = cellul.len(&(CatenaFinitaCfg){.src = name, .cap = CLI_PATH_MAX_LEN});
        unsigned long long at = 0ULL;
        while (at < length)
        {
            const char *const slash = cellul.chr(&(CatenaFinitaCfg){.src = name + at, .cap = length - at, .byte = '/'});
            // the slash is inside the name, at or after `at`
            const unsigned long long end = (slash != NULL) ? (unsigned long long)(slash - name) : length;
            (void)mmgr_line_put_n(&line, name + at, end - at);
            if (slash != NULL)
            {
                mmgr_line_ch(&line, '_');
            }
            at = end + 1ULL;
        }
    }
    const int named = (line.at != 0ULL) && (mmgr_line_finish(&line) != 0ULL);
    PlatformText text;
    platform_text_begun(&text, GUI_WINDOW_CLIPBOARD_BYTES, platform_place_g_cli_view_owner, PLATFORM_TIER_TEMPORARY);
    const int read = named && (text.cell != NULL) &&
                     EMBED_CALL(cli_git_root_file.text_at, CliGitRootFileCfg, .root = cli_command_line_root(),
                                .file = args->name, .id = args->value, .out = &text.line, .err_msg = &err_msg) &&
                     mmgr_line_ok(&text.line);
    const unsigned long long size = read ? mmgr_line_finish(&text.line) : 0ULL;
    const int written = read && EMBED_CALL(cli_path_bytes_internal.file_append, CliPathBytesCtx, .path = path,
                                           .bytes = (size != 0ULL) ? platform_text_bytes(&text) : "",
                                           .size = size, .fresh = 1);
    platform_text_ended(&text);
    if (written)
    {
        EMBED_CALL(window_own_file_open, GuiWindowCtx, .window = args->window, .name = path);
        return 1;
    }
    cli_notice_post(&(CliNoticesCfg){
        .text = (mmgr_line_finish(&err_msg) != 0ULL) ? why : cli_message("window-notice.cannot-open-file"),
        .failed = 1});
    return 0;
}

// The diff view opened over the editor from `source` for the displayed file, or the file at `name` where it is not
// NULL. It compares with the clipboard's `value` of `row` bytes, or the snapshot at `at_ms`. Returns 1, or 0 with the
// reason posted
EMBED_INLINE int window_diff_opened(const GuiWindowCtx *args)
{
    const GuiWindow *const window = args->window;
    char why[CLI_ERR_MSG_MAX_LEN];
    VerbaLinea err_msg = {why, sizeof(why), 0ULL};
    if (EMBED_CALL(cli_diff_view_source_err_msg.open, CliDiffViewSourceErrMsgCfg, .root = cli_command_line_root(),
                   .source = args->event, .path = args->name, .text = args->value,
                   .size = (args->value != NULL) ? args->row : 0ULL, .at_ms = args->row, .err_msg = &err_msg))
    {
        EMBED_CALL(gui_work.open, GuiWorkCfg, .work = &g_window_work, .table = &gui_diffview_table,
                   .frame = &window->frame);
        return 1;
    }
    if (mmgr_line_finish(&err_msg) != 0ULL)
    {
        cli_notice_post(&(CliNoticesCfg){.text = why, .failed = 1});
    }
    return 0;
}

// The call writes the save of Local History stamped `row` over the view of the file `name`. The write runs from the
// first line to the end of the last, as one step. One undo takes it back. The file opens where no view holds it. The
// save's text is in a cell of the temporary tier for this call alone. 1, or 0 with the reason posted
EMBED_INLINE int window_history_reverted(const GuiWindowCtx *args)
{
    GuiWindow *const window = args->window;
    EMBED_CALL(window_file_open, GuiWindowCtx, .window = window, .name = args->name, .place = NULL);
    EMBED_CALL(window_editor_frame_read, GuiWindowCtx, .window = window);
    const char *const key = EMBED_CALL(window_displayed_key, GuiWindowCtx, .at = 0u);
    const CliViewFrame *const frame = window->editor.frame;
    char why[CLI_ERR_MSG_MAX_LEN];
    VerbaLinea err_msg = {why, sizeof(why), 0ULL};
    PlatformText text;
    platform_text_begun(&text, GUI_WINDOW_CLIPBOARD_BYTES, platform_place_g_cli_view_owner, PLATFORM_TIER_TEMPORARY);
    const int read = (key != NULL) && (frame != NULL) && (text.cell != NULL) &&
                     EMBED_CALL(cli_history.read, CliHistoryCfg, .root = cli_command_line_root(), .path = args->name,
                                .at = args->row, .out = &text.line, .err_msg = &err_msg);
    const unsigned long long length = read ? mmgr_line_finish(&text.line) : 0ULL;
    if (read)
    {
        // the last line of the view and its units, which the replacement runs to
        const unsigned long long last = (frame->lines > 0ULL) ? frame->lines - 1ULL : 0ULL;
        unsigned long long units = 0ULL;
        (void)EMBED_CALL(cli_document_line.line_units, CliDocumentLineUnitsCfg, .key = key, .line = last,
                         .count = &units, .dst = NULL, .capacity = 0ULL, .from = 0ULL);
        EMBED_CALL(window_view_input, GuiWindowCtx, .window = window,
                   .view_input = &(CliViewInput){.type = CLI_VIEW_REPLACE,
                                                 .text = (length != 0ULL) ? platform_text_bytes(&text) : "",
                                                 .length = length,
                                                 .from = (CliPosition){0ULL, 0ULL},
                                                 .to = (CliPosition){last, units}},
                   .edited = 1);
    }
    platform_text_ended(&text);
    if (!read)
    {
        cli_notice_post(&(CliNoticesCfg){
            .text = (mmgr_line_finish(&err_msg) != 0ULL) ? why : cli_message("window-notice.cannot-read-snapshot"),
            .failed = 1});
    }
    return read;
}

// The saves of Local History of the file `name` in a menu at the editor's corner, the newest first. The stamps are
// `stamps`, `count` of them, the oldest first. A row shows the catalog's label of its command, then the save's day and
// second. The rows of Compare with File come first, then a line, then the rows of Restore Contents. Each group holds
// GUI_WINDOW_HISTORY_ROWS rows at most
#define GUI_WINDOW_HISTORY_ROWS 10u
EMBED_INLINE void window_history_menu(const GuiWindowCtx *args)
{
    const char *const commands[2] = {"history-difference", "history-revert"};
    const unsigned int shown = (args->count < GUI_WINDOW_HISTORY_ROWS) ? args->count : GUI_WINDOW_HISTORY_ROWS;
    cli_menus_own_begin();
    for (unsigned int group = 0u; group < 2u; group += 1u)
    {
        CliItem item;
        if (!cli_menus_named(&(CliMenusCfg){.name = commands[group], .item = &item}))
        {
            continue;
        }
        if (group != 0u)
        {
            cli_menus_own_line();
        }
        for (unsigned int at = 0u; at < shown; at += 1u)
        {
            const unsigned long long stamp = args->stamps[args->count - 1u - at];
            CliCivil civil = {1970u, 1u, 1u, 0u, 0u};
            EMBED_CALL(cli_clock_civil, CliClockCivilCtx, .seconds = stamp / 1000ULL, .civil_out = &civil);
            char label[CLI_LABEL_MAX_LEN];
            VerbaLinea line = {label, sizeof(label), 0ULL};
            mmgr_line_put(&line, item.label);
            mmgr_line_put(&line, "  ");
            mmgr_line_decimal(&line, civil.year, 4u);
            mmgr_line_ch(&line, '-');
            mmgr_line_decimal(&line, civil.month, 2u);
            mmgr_line_ch(&line, '-');
            mmgr_line_decimal(&line, civil.day, 2u);
            mmgr_line_ch(&line, ' ');
            mmgr_line_decimal(&line, civil.hour, 2u);
            mmgr_line_ch(&line, ':');
            mmgr_line_decimal(&line, civil.minute, 2u);
            mmgr_line_ch(&line, ':');
            mmgr_line_decimal(&line, (stamp / 1000ULL) % 60ULL, 2u);
            // the row's words: the file's path, a tab, then the save's stamp
            char words[CLI_PATH_MAX_LEN];
            VerbaLinea words_line = {words, sizeof(words), 0ULL};
            mmgr_line_put(&words_line, args->name);
            mmgr_line_ch(&words_line, '\t');
            mmgr_line_decimal(&words_line, stamp, 1u);
            if ((mmgr_line_finish(&line) != 0ULL) && (mmgr_line_finish(&words_line) != 0ULL))
            {
                cli_menus_own_row(
                    &(CliMenusCfg){.item = &(CliItem){label, commands[group], "", words, "", "", 0, 0, 0, 0, 0u}});
            }
        }
    }
    cli_menus_own_open(&(CliMenusCfg){.rows = NULL,
                                      .count = cli_menus_own_count(),
                                      .place = CLI_MENU_PLACE_POINT,
                                      .x = args->window->frame.editor.x,
                                      .y = args->window->frame.editor.y});
    EMBED_CALL(window_menus_positioned, GuiWindowCtx, .window = args->window);
}

// the Edit menu's commands with their `words`, `count` of them: 1 where one ran, 0 where the window refused it with a
// notice
int window_edit_run(const GuiWindowCtx *args)
{
    GuiWindow *const window = args->window;
    const char *const name = args->name;
    const char *const first = (args->count != 0u) ? args->words[0] : NULL;
    // A commit's file against the file as it is or against another commit, and a commit's changes to a file, each in
    // the diff view
    const int compare = EMBED_CALL(window_is, GuiWindowCtx, .name = name, .key = "commit-compare");
    const int changes = EMBED_CALL(window_is, GuiWindowCtx, .name = name, .key = "commit-file-changes");
    if ((compare || changes) && (args->count < 2u))
    {
        return EMBED_CALL(window_words_ask, GuiWindowCtx, .window = window, .name = name);
    }
    if (compare || changes)
    {
        char why[CLI_ERR_MSG_MAX_LEN];
        VerbaLinea err_msg = {why, sizeof(why), 0ULL};
        const unsigned int source =
            changes ? CLI_DIFF_VIEW_PARENT : ((args->count > 2u) ? CLI_DIFF_VIEW_COMMITS : CLI_DIFF_VIEW_COMMIT);
        if (EMBED_CALL(cli_diff_view_source_err_msg.open, CliDiffViewSourceErrMsgCfg, .root = cli_command_line_root(),
                       .source = source, .path = changes ? args->words[1] : args->words[0],
                       .id = changes ? args->words[0] : args->words[1],
                       .other_id = (args->count > 2u) ? args->words[2] : NULL, .err_msg = &err_msg))
        {
            EMBED_CALL(gui_work.open, GuiWorkCfg, .work = &g_window_work, .table = &gui_diffview_table,
                       .frame = &window->frame);
            return 1;
        }
        cli_notice_post(&(CliNoticesCfg){
            .text = (mmgr_line_finish(&err_msg) != 0ULL) ? why : cli_message("window-notice.compare-failed"),
            .failed = 1});
        return 0;
    }
    // A file as a commit left it, the words the file and the commit. Its text goes to a file of its own in orior's
    // folder, and the editor opens that file. An edit of it changes no commit
    if (EMBED_CALL(window_is, GuiWindowCtx, .name = name, .key = "commit-open"))
    {
        if (args->count < 2u)
        {
            return EMBED_CALL(window_words_ask, GuiWindowCtx, .window = window, .name = name);
        }
        return EMBED_CALL(window_commit_file_open, GuiWindowCtx, .window = window, .name = args->words[0],
                          .value = args->words[1]);
    }
    // A file's save in Local History against the file, or written over the file's view as one step
    const int difference = EMBED_CALL(window_is, GuiWindowCtx, .name = name, .key = "history-difference");
    const int revert = EMBED_CALL(window_is, GuiWindowCtx, .name = name, .key = "history-revert");
    if (difference || revert)
    {
        const char *stop = NULL;
        const unsigned long long stamp =
            (args->count >= 2u) ? cellul.to_ulong(&(TransfiguroCfg){.src = args->words[1], .end = &stop}) : 0ULL;
        if ((stop == NULL) || (stop == args->words[1]))
        {
            cli_notice_post(&(CliNoticesCfg){.text = cli_message("history.words-needed"), .failed = 1});
            return 0;
        }
        if (difference)
        {
            return EMBED_CALL(window_diff_opened, GuiWindowCtx, .window = window, .event = CLI_DIFF_VIEW_SNAPSHOT,
                              .name = args->words[0], .row = stamp);
        }
        return EMBED_CALL(window_history_reverted, GuiWindowCtx, .window = window, .name = args->words[0],
                          .row = stamp);
    }
    if (EMBED_CALL(window_is, GuiWindowCtx, .name = name, .key = "undo-history"))
    {
        // Local History: the displayed file against its snapshot, the newest, or the one whose stamp is the word
        const int displayed = cli_view_displayed();
        // a displayed view is at a place the count holds
        char path[CLI_PATH_MAX_LEN];
        if ((displayed < 0) || !cli_view_path_at(&(CliViewAtCfg){.at = (unsigned int)displayed, .path_out = path}))
        {
            cli_notice_post(&(CliNoticesCfg){.text = cli_message("editor.no-file"), .failed = 1});
            return 0;
        }
        unsigned long long stamps[GUI_WINDOW_SNAPSHOTS];
        const unsigned int count =
            EMBED_CALL(cli_history_stamps_table.stamps, CliHistoryStampsCfg, .root = cli_command_line_root(),
                       .path = path, .stamps_out = stamps, .capacity = GUI_WINDOW_SNAPSHOTS);
        if (count == 0u)
        {
            cli_notice_post(&(CliNoticesCfg){.text = cli_message("history.none"), .failed = 1});
            return 0;
        }
        // with no word and more than one save, the saves open in a menu to choose from
        if ((first == NULL) && (count > 1u))
        {
            EMBED_CALL(window_history_menu, GuiWindowCtx, .window = window, .name = path, .stamps = stamps,
                       .count = count);
            return 1;
        }
        unsigned long long at_ms = stamps[count - 1u];
        if (first != NULL)
        {
            const unsigned long long size = cellul.len(&(CatenaFinitaCfg){.src = first, .cap = 32ULL});
            unsigned long long end = 0ULL;
            const unsigned long long stamp = EMBED_CALL(cli_text_at_size.number, CliTextAtSizeCfg, .text = first,
                                                        .at = 0ULL, .size = size, .end = &end);
            at_ms = ((size != 0ULL) && (end == size)) ? stamp : at_ms;
        }
        return EMBED_CALL(window_diff_opened, GuiWindowCtx, .window = window, .event = CLI_DIFF_VIEW_SNAPSHOT,
                          .name = path, .row = at_ms);
    }
    if (EMBED_CALL(window_is, GuiWindowCtx, .name = name, .key = "compare-clipboard"))
    {
        // the clipboard's text against the displayed file; the view copies the text, and the cell goes back at once
        PlatformText text;
        platform_text_begun(&text, GUI_WINDOW_CLIPBOARD_BYTES, platform_place_g_cli_view_owner,
                            PLATFORM_TIER_TEMPORARY);
        if (text.cell == NULL)
        {
            cli_notice_post(&(CliNoticesCfg){.text = cli_message("clipboard.unreadable"), .failed = 1});
            return 0;
        }
        (void)cli_clipboard_text_read(&(CliCtx){.text_verba_linea_pointer = &text.line});
        const unsigned long long length = (mmgr_line_finish(&text.line) != 0ULL) ? platform_text_size(&text) : 0ULL;
        int opened = 0;
        if (length == 0ULL)
        {
            cli_notice_post(&(CliNoticesCfg){.text = cli_message("clipboard.no-text"), .failed = 1});
        }
        else
        {
            opened = EMBED_CALL(window_diff_opened, GuiWindowCtx, .window = window, .event = CLI_DIFF_VIEW_CLIPBOARD,
                                .value = text.cell, .row = length);
        }
        platform_text_ended(&text);
        return opened;
    }
    if (EMBED_CALL(window_is, GuiWindowCtx, .name = name, .key = "macro-record"))
    {
        // the macro starts, and the last macro goes; or the macro ends
        if (window->macro_recording)
        {
            window->macro_recording = 0;
            cli_notice_post(&(CliNoticesCfg){.text = cli_message("macro.recorded"), .failed = 0});
        }
        else
        {
            window->macro_length = 0ULL;
            window->macro[0] = '\0';
            window->macro_recording = 1;
            cli_notice_post(&(CliNoticesCfg){.text = cli_message("macro.recording"), .failed = 0});
        }
        return 1;
    }
    if (EMBED_CALL(window_is, GuiWindowCtx, .name = name, .key = "macro-play"))
    {
        // the words: a number is the times to play, any other word names a retained macro; neither plays the last once
        unsigned long long times = 1ULL;
        const char *retained_name = NULL;
        for (unsigned int at = 0u; at < args->count; at += 1u)
        {
            const char *const given = args->words[at];
            const unsigned long long size = cellul.len(&(CatenaFinitaCfg){.src = given, .cap = CLI_PATH_MAX_LEN});
            unsigned long long end = 0ULL;
            const unsigned long long number = EMBED_CALL(cli_text_at_size.number, CliTextAtSizeCfg, .text = given,
                                                         .at = 0ULL, .size = size, .end = &end);
            if ((size != 0ULL) && (end == size))
            {
                times = number;
            }
            else
            {
                retained_name = given;
            }
        }
        CliStateEntries entries = {NULL, g_cli_view_owner, 0u};
        char retained_text[GUI_WINDOW_MACRO_BYTES];
        const char *text = window->macro;
        unsigned long long size = window->macro_length;
        if (retained_name != NULL)
        {
            char folder[CLI_PATH_MAX_LEN];
            char key[CLI_PATH_MAX_LEN];
            VerbaLinea keyed = {key, sizeof(key), 0ULL};
            mmgr_line_put(&keyed, GUI_WINDOW_MACRO_KEY);
            mmgr_line_put(&keyed, retained_name);
            (void)mmgr_line_finish(&keyed);
            if (EMBED_CALL(cli_folder_internal.home_folder, CliFolderCtx, .folder_out = folder))
            {
                entries = cli_state_entries_alloc(&(CliStateEntriesCfg){.folder = folder, .owner = g_cli_view_owner});
            }
            text = cli_state_entry_value(&(CliStateEntryCfg){
                .entries = &entries, .key = key, .out = retained_text, .capacity = sizeof(retained_text)});
            size = (text != NULL) ? cellul.len(&(CatenaFinitaCfg){.src = text, .cap = GUI_WINDOW_MACRO_BYTES}) : 0ULL;
        }
        if ((text == NULL) || (size == 0ULL))
        {
            cli_notice_post(&(CliNoticesCfg){.text = (retained_name != NULL)
                                                         ? cli_message("window-notice.no-macro-named")
                                                         : cli_message("window-notice.no-macro"),
                                             .failed = 1});
            cli_state_entries_release(&(CliStateEntriesCfg){.entries = &entries});
            return 0;
        }
        for (unsigned long long played = 0ULL; played < times; played += 1ULL)
        {
            EMBED_CALL(window_macro_played, GuiWindowCtx, .window = window, .name = text, .row = size);
        }
        cli_state_entries_release(&(CliStateEntriesCfg){.entries = &entries});
        return 1;
    }
    if (EMBED_CALL(window_is, GuiWindowCtx, .name = name, .key = "macro-retain"))
    {
        if (first == NULL)
        {
            return EMBED_CALL(window_words_ask, GuiWindowCtx, .window = window, .name = name);
        }
        if (window->macro_length == 0ULL)
        {
            cli_notice_post(&(CliNoticesCfg){.text = cli_message("macro.none"), .failed = 1});
            return 0;
        }
        char key[CLI_PATH_MAX_LEN];
        VerbaLinea keyed = {key, sizeof(key), 0ULL};
        mmgr_line_put(&keyed, GUI_WINDOW_MACRO_KEY);
        mmgr_line_put(&keyed, first);
        (void)mmgr_line_finish(&keyed);
        EMBED_CALL(window_setting_save, GuiWindowCtx, .key = key, .value = window->macro);
        return 1;
    }
    if (EMBED_CALL(window_is, GuiWindowCtx, .name = name, .key = "macro-forget"))
    {
        // the macro retained under the name taken out of the settings
        if (first == NULL)
        {
            return EMBED_CALL(window_words_ask, GuiWindowCtx, .window = window, .name = name);
        }
        char key[CLI_PATH_MAX_LEN];
        VerbaLinea keyed = {key, sizeof(key), 0ULL};
        mmgr_line_put(&keyed, GUI_WINDOW_MACRO_KEY);
        mmgr_line_put(&keyed, first);
        (void)mmgr_line_finish(&keyed);
        EMBED_CALL(window_setting_save, GuiWindowCtx, .key = key, .value = NULL);
        // a macro forgotten takes its keys with it
        keyed.at = 0ULL;
        mmgr_line_put(&keyed, GUI_WINDOW_MACRO_KEYS_KEY);
        mmgr_line_put(&keyed, first);
        (void)mmgr_line_finish(&keyed);
        EMBED_CALL(window_setting_save, GuiWindowCtx, .key = key, .value = NULL);
        (void)EMBED_CALL(window_macro_bind, GuiWindowCtx, .name = first, .value = NULL);
        return 1;
    }
    if (EMBED_CALL(window_is, GuiWindowCtx, .name = name, .key = "macro-keys"))
    {
        // the retained macro bound to the keys of the second word, or its keys taken off where it has none
        if (first == NULL)
        {
            return EMBED_CALL(window_words_ask, GuiWindowCtx, .window = window, .name = name);
        }
        const char *const keys = (args->count >= 2u) ? args->words[1] : NULL;
        char key[CLI_PATH_MAX_LEN];
        VerbaLinea keyed = {key, sizeof(key), 0ULL};
        mmgr_line_put(&keyed, GUI_WINDOW_MACRO_KEYS_KEY);
        mmgr_line_put(&keyed, first);
        if ((mmgr_line_finish(&keyed) == 0ULL) ||
            !EMBED_CALL(window_macro_bind, GuiWindowCtx, .name = first, .value = keys))
        {
            cli_notice_post(&(CliNoticesCfg){.text = cli_message("macro.keys-full"), .failed = 1});
            return 0;
        }
        EMBED_CALL(window_setting_save, GuiWindowCtx, .key = key, .value = keys);
        return 1;
    }
    if (EMBED_CALL(window_is, GuiWindowCtx, .name = name, .key = "continuation"))
    {
        // the indents, calls, declarations and others, saved as one setting, the words a space apart
        if (first == NULL)
        {
            return EMBED_CALL(window_words_ask, GuiWindowCtx, .window = window, .name = name);
        }
        char value[CLI_PATH_MAX_LEN];
        VerbaLinea line = {value, sizeof(value), 0ULL};
        for (unsigned int at = 0u; at < args->count; at += 1u)
        {
            mmgr_line_put(&line, (at != 0u) ? " " : "");
            mmgr_line_put(&line, args->words[at]);
        }
        (void)mmgr_line_finish(&line);
        EMBED_CALL(window_setting_save, GuiWindowCtx, .key = GUI_WINDOW_CONTINUATION_KEY, .value = value);
        return 1;
    }
    if (EMBED_CALL(window_is, GuiWindowCtx, .name = name, .key = GUI_WINDOW_OPERATOR_KEY))
    {
        const int on = (first != NULL) && EMBED_CALL(window_setting_on, GuiWindowCtx, .value = first);
        window->operator_next_line = on;
        EMBED_CALL(window_setting_save, GuiWindowCtx, .key = GUI_WINDOW_OPERATOR_KEY, .value = on ? "true" : "false");
        return 1;
    }
    if (EMBED_CALL(window_is, GuiWindowCtx, .name = name, .key = GUI_WINDOW_DOC_MARGIN_KEY))
    {
        if (first == NULL)
        {
            return EMBED_CALL(window_words_ask, GuiWindowCtx, .window = window, .name = name);
        }
        EMBED_CALL(window_setting_apply, GuiWindowCtx, .window = window, .key = name, .value = first);
        EMBED_CALL(window_setting_save, GuiWindowCtx, .key = name, .value = first);
        return 1;
    }
    return 0;
}

// the rest before auto save writes set from the setting's `value`, whole seconds: the default where it reads no number
// or 0
void window_autosave_after_apply(const GuiWindowCtx *args)
{
    const unsigned long long size =
        (args->value != NULL) ? cellul.len(&(CatenaFinitaCfg){.src = args->value, .cap = 32ULL}) : 0ULL;
    unsigned long long end = 0ULL;
    const unsigned long long seconds = (size != 0ULL)
                                           ? EMBED_CALL(cli_text_at_size.number, CliTextAtSizeCfg, .text = args->value,
                                                        .at = 0ULL, .size = size, .end = &end)
                                           : 0ULL;
    const int given = (size != 0ULL) && (end == size) && (seconds != 0ULL) && (seconds < (1ULL << 32u));
    args->window->autosave_ms = given ? seconds * 1000ULL : GUI_WINDOW_AUTOSAVE_DEFAULT_MS;
}

// Every changed tab saved in the order the tabs opened, once the edits rest for the window's auto save rest. This runs
// while auto save is on
void window_autosave_step(const GuiWindowCtx *args)
{
    GuiWindow *const window = args->window;
    if (!window->autosave || (window->edited_ms == 0ULL) ||
        ((cli_clock_milliseconds() - window->edited_ms) < window->autosave_ms))
    {
        return;
    }
    window->edited_ms = 0ULL;
    EMBED_CALL(window_tabs_save, GuiWindowCtx, .window = window, .on = 1);
}

// the File menu's commands with their `words`, `count` of them: 1 where one ran, 0 where the window refused it with a
// notice
int window_file_run(const GuiWindowCtx *args)
{
    GuiWindow *const window = args->window;
    const char *const name = args->name;
    const char *const first = (args->count != 0u) ? args->words[0] : "";
    char path[CLI_PATH_MAX_LEN];
    char why[CLI_ERR_MSG_MAX_LEN];
    VerbaLinea err_msg = {why, sizeof(why), 0ULL};
    if (EMBED_CALL(window_is, GuiWindowCtx, .name = name, .key = "create-file"))
    {
        // an empty file made at the path from the tree's top, with the folders above it, and opened in a tab
        if (first[0] == '\0')
        {
            return EMBED_CALL(window_words_ask, GuiWindowCtx, .window = window, .name = name);
        }
        if (!EMBED_CALL(cli_files_root_err_msg_text.create_file, CliFilesRootErrMsgTextCfg,
                        .root = cli_command_line_root(), .file = first, .err_msg = &err_msg))
        {
            (void)mmgr_line_finish(&err_msg);
            EMBED_CALL(window_failed_notice, GuiWindowCtx, .key = "window-edit.file-could-not-made", .name = why);
            return 0;
        }
        cli_files_explorer_refresh();
        EMBED_CALL(window_file_open, GuiWindowCtx, .window = window, .name = first, .place = NULL);
        return 1;
    }
    if (EMBED_CALL(window_is, GuiWindowCtx, .name = name, .key = "create-folder"))
    {
        if (first[0] == '\0')
        {
            return EMBED_CALL(window_words_ask, GuiWindowCtx, .window = window, .name = name);
        }
        EMBED_CALL(window_path_whole, GuiWindowCtx, .name = first, .value_out = path);
        if (!EMBED_CALL(query_folder_context_internal.folder_init, QueryFolderContextCtx, .folder = path))
        {
            EMBED_CALL(window_failed_notice, GuiWindowCtx, .key = "window-edit.folder-could-not-made", .name = path);
            return 0;
        }
        cli_files_explorer_refresh();
        return 1;
    }
    if (EMBED_CALL(window_is, GuiWindowCtx, .name = name, .key = "create-repository"))
    {
        // the folder named, made where it is not there yet, else the tree's top
        if (first[0] != '\0')
        {
            EMBED_CALL(window_path_whole, GuiWindowCtx, .name = first, .value_out = path);
            (void)EMBED_CALL(query_folder_context_internal.folder_init, QueryFolderContextCtx, .folder = path);
        }
        else
        {
            EMBED_CALL(window_path_whole, GuiWindowCtx, .name = "", .value_out = path);
            path[cellul.len(&(CatenaFinitaCfg){.src = path, .cap = sizeof(path)}) - 1ULL] = '\0';
        }
        char said[CLI_ERR_MSG_MAX_LEN];
        VerbaLinea out = {said, sizeof(said), 0ULL};
        if (!EMBED_CALL(cli_git_out.init, CliGitOutCfg, .folder_read = path, .out = &out, .err_msg = &err_msg))
        {
            (void)mmgr_line_finish(&err_msg);
            EMBED_CALL(window_failed_notice, GuiWindowCtx, .key = "window-edit.no-repository-made", .name = why);
            return 0;
        }
        cli_files_explorer_refresh();
        EMBED_CALL(window_joined_notice, GuiWindowCtx, .key = "window-edit.repository", .name = path, .on = 0);
        return 1;
    }
    if (EMBED_CALL(window_is, GuiWindowCtx, .name = name, .key = "open-file"))
    {
        // The file named opens in a tab. Where the words name none, the system's picker opens, and the file that the
        // user picks opens
        if (first[0] == '\0')
        {
            return EMBED_CALL(window_pick_open, GuiWindowCtx, .name = name, .at = CLI_PICK_FILE);
        }
        EMBED_CALL(window_path_whole, GuiWindowCtx, .name = first, .value_out = path);
        EMBED_CALL(window_file_open, GuiWindowCtx, .window = window, .name = path, .place = NULL);
        return 1;
    }
    if (EMBED_CALL(window_is, GuiWindowCtx, .name = name, .key = "open-remote"))
    {
        // A far tree opens in a window of its own, which the remote mode joins to the far host's imp. With no words the
        // box asks for the far tree, and Enter opens it
        if (args->count == 0u)
        {
            // the box's label and example come from the command's row in the catalog
            CliItem item;
            const int named = cli_menus_named(&(CliMenusCfg){.name = "open-remote", .item = &item});
            EMBED_CALL(gui_rename.open_empty, GuiRenameCfg, .rename = &window->remote,
                       .label = named ? item.input : NULL, .hint = named ? item.hint : NULL);
            window->pending = 1;
            return 1;
        }
        return EMBED_CALL(window_remote_window_open, GuiWindowCtx, .words = args->words, .count = args->count);
    }
    if (EMBED_CALL(window_is, GuiWindowCtx, .name = name, .key = "open-folder") ||
        EMBED_CALL(window_is, GuiWindowCtx, .name = name, .key = "open-folder-window"))
    {
        // a window is on one tree, and a folder opens in a window of its own
        return EMBED_CALL(window_folder_wanted, GuiWindowCtx, .words = args->words, .count = args->count,
                          .value_out = path) &&
               EMBED_CALL(window_folder_window_open, GuiWindowCtx, .name = path);
    }
    if (EMBED_CALL(window_is, GuiWindowCtx, .name = name, .key = "add-file") ||
        EMBED_CALL(window_is, GuiWindowCtx, .name = name, .key = "add-folder"))
    {
        // a file or a folder from another place, named or picked, beside the tree as a mount. A file opens in a tab
        const int file = EMBED_CALL(window_is, GuiWindowCtx, .name = name, .key = "add-file");
        if (first[0] == '\0')
        {
            return EMBED_CALL(window_pick_open, GuiWindowCtx, .name = name,
                              .at = file ? CLI_PICK_FILE : CLI_PICK_FOLDER);
        }
        EMBED_CALL(window_path_whole, GuiWindowCtx, .name = first, .value_out = path);
        char mounted[CLI_NAME_MAX_LEN];
        if (!EMBED_CALL(cli_path_err_msg_name_internal.mount, CliPathErrMsgNameCtx, .path = path, .err_msg = &err_msg,
                        .name_out = mounted))
        {
            (void)mmgr_line_finish(&err_msg);
            EMBED_CALL(window_failed_notice, GuiWindowCtx, .key = "window-edit.window-cannot-add", .name = why);
            return 0;
        }
        cli_files_explorer_refresh();
        if (file)
        {
            EMBED_CALL(window_own_file_open, GuiWindowCtx, .window = window, .name = path);
        }
        return 1;
    }
    if (EMBED_CALL(window_is, GuiWindowCtx, .name = name, .key = "open-workspace"))
    {
        // the workspace file named or picked, opened in a window of its own on its first folder
        if (first[0] == '\0')
        {
            return EMBED_CALL(window_pick_open, GuiWindowCtx, .name = name, .at = CLI_PICK_FILE);
        }
        EMBED_CALL(window_path_whole, GuiWindowCtx, .name = first, .value_out = path);
        char folder[CLI_PATH_MAX_LEN];
        if (!EMBED_CALL(window_workspace_folder, GuiWindowCtx, .name = path, .at = 0u, .value_out = folder))
        {
            EMBED_CALL(window_failed_notice, GuiWindowCtx, .key = "window-edit.workspace-file-names-no", .name = path);
            return 0;
        }
        return EMBED_CALL(window_folder_window_open, GuiWindowCtx, .name = folder, .value = path);
    }
    if (EMBED_CALL(window_is, GuiWindowCtx, .name = name, .key = "file-names"))
    {
        // the zip's names read in the code page that the second word names, or in the zip's own reading without it
        if (first[0] == '\0')
        {
            return EMBED_CALL(window_words_ask, GuiWindowCtx, .window = window, .name = name);
        }
        if (!cli_archive_names_set(&(CliArchiveNamesCfg){.root = cli_command_line_root(),
                                                         .path = first,
                                                         .word = (args->count > 1u) ? args->words[1] : NULL,
                                                         .err_msg = &err_msg}))
        {
            (void)mmgr_line_finish(&err_msg);
            cli_notice_post(&(CliNoticesCfg){.text = why, .failed = 1});
            return 0;
        }
        cli_files_explorer_refresh();
        return 1;
    }
    if (EMBED_CALL(window_is, GuiWindowCtx, .name = name, .key = "file-remove"))
    {
        // the mount of that name, with or without its `@`, taken away from beside the tree
        if (first[0] == '\0')
        {
            return EMBED_CALL(window_words_ask, GuiWindowCtx, .window = window, .name = name);
        }
        const char *const mount_name = first + ((first[0] == '@') ? 1 : 0);
        const unsigned int before = cli_capacity_names_internal.mounts().count;
        EMBED_CALL(cli_err_msg_name_internal.unmount, CliErrMsgNameCtx, .name = mount_name, .err_msg = &err_msg);
        if (cli_capacity_names_internal.mounts().count == before)
        {
            EMBED_CALL(window_failed_notice, GuiWindowCtx, .key = "window-edit.no-file-folder-added", .name = first);
            return 0;
        }
        cli_files_explorer_refresh();
        return 1;
    }
    if (EMBED_CALL(window_is, GuiWindowCtx, .name = name, .key = "open-repository"))
    {
        if (first[0] == '\0')
        {
            return EMBED_CALL(window_words_ask, GuiWindowCtx, .window = window, .name = name);
        }
        return EMBED_CALL(window_clone_open, GuiWindowCtx, .name = first);
    }
    if (EMBED_CALL(window_is, GuiWindowCtx, .name = name, .key = "create-project"))
    {
        // the template, the project's name and the folder for it, the tree's own parent where the words name none
        if (args->count < 2u)
        {
            return EMBED_CALL(window_words_ask, GuiWindowCtx, .window = window, .name = name);
        }
        char parent[CLI_PATH_MAX_LEN];
        if (args->count > 2u)
        {
            EMBED_CALL(window_path_whole, GuiWindowCtx, .name = args->words[2], .value_out = parent);
        }
        else
        {
            const char *const root = cli_command_line_root();
            // the tree's parent is where the words name no folder, and a window with no tree has none
            if (root == NULL)
            {
                cli_notice_post(&(CliNoticesCfg){.text = cli_message("root.no-folder-open"), .failed = 1});
                return 0;
            }
            const unsigned long long cut =
                EMBED_CALL(cli_text_at_size_classes.back_any, CliTextAtSizeClassesCfg, .text = root,
                           .at = cellul.len(&(CatenaFinitaCfg){.src = root, .cap = CLI_PATH_MAX_LEN}), .set = "/\\");
            VerbaLinea line = {parent, sizeof(parent), 0ULL};
            mmgr_line_put_n(&line, root, (cut > 1ULL) ? (cut - 1ULL) : 0ULL);
            (void)mmgr_line_finish(&line);
        }
        if (!EMBED_CALL(cli_templates_template_name.create, CliTemplatesTemplateNameCfg, .template_name = first,
                        .parent = parent, .name = args->words[1], .made = path, .err_msg = &err_msg))
        {
            (void)mmgr_line_finish(&err_msg);
            EMBED_CALL(window_failed_notice, GuiWindowCtx, .key = "window-edit.no-project-made", .name = why);
            return 0;
        }
        return EMBED_CALL(window_folder_window_open, GuiWindowCtx, .name = path);
    }
    if (EMBED_CALL(window_is, GuiWindowCtx, .name = name, .key = "retain-template"))
    {
        // the template's name, the tree's own where the words give none. A window with no tree has none to save
        const char *const root = cli_command_line_root();
        if (root == NULL)
        {
            cli_notice_post(&(CliNoticesCfg){.text = cli_message("root.no-folder-open"), .failed = 1});
            return 0;
        }
        const unsigned long long cut =
            EMBED_CALL(cli_text_at_size_classes.back_any, CliTextAtSizeClassesCfg, .text = root,
                       .at = cellul.len(&(CatenaFinitaCfg){.src = root, .cap = CLI_PATH_MAX_LEN}), .set = "/\\");
        if (!cli_templates_save(&(CliTemplatesNameCfg){
                .name = (first[0] != '\0') ? first : root + cut, .root = root, .made = path, .err_msg = &err_msg}))
        {
            (void)mmgr_line_finish(&err_msg);
            EMBED_CALL(window_failed_notice, GuiWindowCtx, .key = "window-edit.window-cannot-save-project",
                       .name = why);
            return 0;
        }
        EMBED_CALL(window_joined_notice, GuiWindowCtx, .key = "window-edit.window-saved-project-template", .name = path,
                   .on = 0);
        return 1;
    }
    if (EMBED_CALL(window_is, GuiWindowCtx, .name = name, .key = "manage-workspace-trust"))
    {
        // the trust is a tree's, and a window with no tree has none to trust
        if (cli_command_line_root() == NULL)
        {
            cli_notice_post(&(CliNoticesCfg){.text = cli_message("root.no-folder-open"), .failed = 1});
            return 0;
        }
        return EMBED_CALL(window_trust_ask, GuiWindowCtx, .window = window);
    }
    if (EMBED_CALL(window_is, GuiWindowCtx, .name = name, .key = "auto-save"))
    {
        window->autosave = EMBED_CALL(window_switch_next, GuiWindowCtx, .words = args->words, .count = args->count,
                                      .on = window->autosave);
        EMBED_CALL(window_setting_save, GuiWindowCtx, .key = GUI_WINDOW_AUTOSAVE_KEY,
                   .value = window->autosave ? "true" : "false");
        return 1;
    }
    if (EMBED_CALL(window_is, GuiWindowCtx, .name = name, .key = GUI_WINDOW_AUTOSAVE_AFTER_KEY))
    {
        if (first[0] == '\0')
        {
            return EMBED_CALL(window_words_ask, GuiWindowCtx, .window = window, .name = name);
        }
        EMBED_CALL(window_autosave_after_apply, GuiWindowCtx, .window = window, .value = first);
        EMBED_CALL(window_setting_save, GuiWindowCtx, .key = GUI_WINDOW_AUTOSAVE_AFTER_KEY, .value = first);
        return 1;
    }
    if (EMBED_CALL(window_is, GuiWindowCtx, .name = name, .key = GUI_WINDOW_FORMAT_ON_SAVE_KEY))
    {
        window->format_on_save = EMBED_CALL(window_switch_next, GuiWindowCtx, .words = args->words,
                                            .count = args->count, .on = window->format_on_save);
        EMBED_CALL(window_setting_save, GuiWindowCtx, .key = GUI_WINDOW_FORMAT_ON_SAVE_KEY,
                   .value = window->format_on_save ? "true" : "false");
        return 1;
    }
    if (EMBED_CALL(window_is, GuiWindowCtx, .name = name, .key = GUI_WINDOW_TRIM_KEY))
    {
        window->trim = EMBED_CALL(window_switch_next, GuiWindowCtx, .words = args->words, .count = args->count,
                                  .on = window->trim);
        EMBED_CALL(window_setting_save, GuiWindowCtx, .key = GUI_WINDOW_TRIM_KEY,
                   .value = window->trim ? "true" : "false");
        return 1;
    }
    if (EMBED_CALL(window_is, GuiWindowCtx, .name = name, .key = GUI_WINDOW_FINAL_NEWLINE_KEY))
    {
        window->final_newline = EMBED_CALL(window_switch_next, GuiWindowCtx, .words = args->words, .count = args->count,
                                           .on = window->final_newline);
        EMBED_CALL(window_setting_save, GuiWindowCtx, .key = GUI_WINDOW_FINAL_NEWLINE_KEY,
                   .value = window->final_newline ? "true" : "false");
        return 1;
    }
    if (EMBED_CALL(window_is, GuiWindowCtx, .name = name, .key = "reload-plugins"))
    {
        // the window reads the plugins from their folders on each ask: the palette and the view read them anew
        EMBED_CALL(window_palette_rebuild, GuiWindowCtx, .window = window);
        EMBED_CALL(window_pane_read_event, GuiWindowCtx, .window = window, .event = GUI_PANE_VIEW);
        return 1;
    }
    // environment [place|none]: the tree's environment setting
    if (first[0] == '\0')
    {
        return EMBED_CALL(window_words_ask, GuiWindowCtx, .window = window, .name = name);
    }
    EMBED_CALL(window_setting_save, GuiWindowCtx, .key = "environment", .value = first);
    return 1;
}
