// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// window_tabs.c: the panels, the views' input, the tabs and their saves, and the places that Back and Forward go
// to. Also the file that opens, the tools that show, and the menus' items.
#include "../../../includes/command_line/command_line_base_calls.h"
#include "../../../includes/messages/messages.h"
#include "../../cli/src/editor/document_changes.h"
#include "window_internal.h"

// The panels read again from the servers' panels: the hover, the completion and the signature. A panel that came or
// went owes a frame. A caller that changed a panel displayed owes the frame itself.
void window_panels_take(const GuiWindowCtx *args)
{
    WindowWindow *const window = args->window;
    const int hovered = window->hover.panel != NULL;
    const int suggested = window->suggest.panel != NULL;
    const int signature_displayed = window->signature.panel != NULL;
    window->hover.panel =
        servers_panels_hover(&(ServersPanelsCfg){.hover_out = &window->hover_panel}) ? &window->hover_panel : NULL;
    window->suggest.panel = servers_panels_completion(&(ServersPanelsCfg){.panel = &window->completion_panel})
                                ? &window->completion_panel
                                : NULL;
    window->signature.panel = servers_panels_signature();
    window->pending = ((window->hover.panel != NULL) != hovered) || ((window->suggest.panel != NULL) != suggested) ||
                      ((window->signature.panel != NULL) != signature_displayed) || window->pending;
}

// Every panel over the editor hidden. Where no panel shows, nothing changes and the window owes no frame
void window_panels_hide(const GuiWindowCtx *args)
{
    const WindowWindow *const window = args->window;
    if ((window->hover.panel == NULL) && (window->suggest.panel == NULL) && (window->signature.panel == NULL))
    {
        servers_panels_hide();
        return;
    }
    servers_panels_hide();
    EMBED_CALL(window_panels_take, GuiWindowCtx, .window = args->window);
}

// Whether the editor takes the keys, set as `on` asks, and never while no view is on display. The claim comes or goes
// with it. The pages of a PDF file have no text to write, thus the chrome stays around them
void window_editing(const GuiWindowCtx *args)
{
    const int displayed = editor_view_displayed();
    char path[PATH_MAX_LEN];
    args->window->editing = args->on && (displayed >= 0);
    // a view on display has a place that is not below 0
    const int pages = args->window->editing &&
                      view_path_at(&(ViewAtCfg){.at = (unsigned int)displayed, .path_out = path}) &&
                      (EMBED_CALL(cli_preview.type, CliPreviewCfg, .path = path) == CLI_PREVIEW_PDF);
    EMBED_CALL(window_autohide, GuiWindowCtx, .window = args->window, .on = args->window->editing && !pages);
    args->window->pending = 1;
}

// the menus open positioned again where they now are, a frame owed
void window_menus_positioned(const GuiWindowCtx *args)
{
    EMBED_CALL(gui_menubar_bar.menus_layout, GuiMenubarBarCfg, .menubar = &args->window->menubar,
               .glyphs = &args->window->glyphs, .frame = &args->window->frame);
    args->window->pending = 1;
}

// the session of the views saved in orior's folder, and the side_menu's group where the tool displayed has the side
EMBED_INLINE void window_session_save(const GuiWindowCtx *args)
{
    view_session_save(&(ViewAtCfg){.root = command_line_root()});
    const int tool = args->window->chrome.side_menu.displayed;
    // the tool displayed is among the tools
    if ((tool >= 0) &&
        (EMBED_CALL(window_side_menu.dock, SideMenuCfg, .side_menu_read = &args->window->chrome.side_menu,
                    .at = (unsigned int)tool) == TOOL_DOCK_LEFT))
    {
        EMBED_CALL(window_setting_save, GuiWindowCtx, .key = GUI_WINDOW_GROUP_KEY, .value = g_tools[tool].name);
    }
}

// another view displayed, or none: the panels hidden, its frame built, the editor let go of the keys where none is, the
// session saved
void window_displayed(const GuiWindowCtx *args)
{
    EMBED_CALL(window_panels_hide, GuiWindowCtx, .window = args->window);
    EMBED_CALL(window_view_take, GuiWindowCtx, .window = args->window, .edited = 1);
    if (editor_view_displayed() < 0)
    {
        EMBED_CALL(window_editing, GuiWindowCtx, .window = args->window, .on = 0);
    }
    EMBED_CALL(window_session_save, GuiWindowCtx, .window = args->window);
}

// The frame's telemetry line to the error stream: `frame <key> <view> line <cursor line> runs <count>`. Then up to
// eight of the cursor's row's runs as column:name, where `key` names what moved the frame. The harness reads it as it
// drives the window
void window_frame_telemetry(const GuiWindowCtx *args)
{
    const ViewFrame *const frame = args->window->editor.frame;
    const char *const view = EMBED_CALL(window_displayed_key, GuiWindowCtx, .at = 0u);
    if (!args->window->telemetry || (frame == NULL) || (view == NULL))
    {
        return;
    }
    const int on_frame = (frame->cursor.line >= frame->from) && ((frame->cursor.line - frame->from) < frame->count);
    // a row of the frame is far fewer than an int counts
    const unsigned int row = on_frame ? (unsigned int)(frame->cursor.line - frame->from) : 0u;
    // the cursor's row's runs read from the document by the row's line
    const unsigned long long row_line = on_frame ? frame->row[row].number : 0ULL;
    const unsigned int runs = on_frame ? EMBED_CALL(document_line_run_table.count, DocumentLineRunCfg,
                                                    .key = frame->key, .line = row_line, .mirrored = 1)
                                       : 0u;
    char text[ERR_MSG_MAX_LEN];
    VerbaLinea line = {text, sizeof(text), 0ULL};
    mmgr_line_put(&line, "frame ");
    mmgr_line_put(&line, args->key);
    mmgr_line_ch(&line, ' ');
    mmgr_line_put(&line, view);
    mmgr_line_put(&line, " line ");
    mmgr_line_decimal(&line, frame->cursor.line, 1u);
    mmgr_line_put(&line, " runs ");
    mmgr_line_decimal(&line, runs, 1u);
    for (unsigned int at = 0u; (at < runs) && (at < 8u); at += 1u)
    {
        unsigned int column = 0u;
        unsigned int name = 0u;
        (void)EMBED_CALL(document_line_run_table.read, DocumentLineRunCfg, .key = frame->key, .line = row_line,
                         .mirrored = 1, .run = at, .column = &column, .name = &name);
        mmgr_line_ch(&line, ' ');
        mmgr_line_decimal(&line, column, 1u);
        mmgr_line_ch(&line, ':');
        mmgr_line_decimal(&line, name, 1u);
    }
    mmgr_line_ch(&line, '\n');
    EMBED_CALL(query_errors_internal.terminal_write, QueryErrorsCtx, .errors = 1, .text = text,
               .length = mmgr_line_finish(&line));
}

// the UTF-16 units of `length` bytes of `text`, a character past the basic plane two of them
EMBED_INLINE unsigned long long window_units(const GuiWindowCtx *args)
{
    unsigned long long units = 0ULL;
    for (unsigned long long at = 0ULL; at < args->row;)
    {
        unsigned long long step = 0ULL;
        const unsigned int character = EMBED_CALL(platform_text_at.character, TextAtCfg, .text = args->name, .at = at,
                                                  .size = args->row, .length = &step);
        units += (character >= 0x10000u) ? 2ULL : 1ULL;
        at += (step != 0ULL) ? step : 1ULL;
    }
    return units;
}

// The block of Column Selection Mode set. The cursor goes at `place`. The anchor goes at the unit of `place` on the
// line `row`, and the selection runs between
EMBED_INLINE void window_block_set(const GuiWindowCtx *args)
{
    const char *const key = EMBED_CALL(window_displayed_key, GuiWindowCtx, .at = 0u);
    char why[ERR_MSG_MAX_LEN];
    VerbaLinea err_msg = {why, sizeof(why), 0ULL};
    (void)EMBED_CALL(view_input_table.input, ViewInputCfg, .key = key,
                     .input = &(ViewInput){.type = VIEW_POSITION, .row = args->row, .column = args->place->col},
                     .err_msg = &err_msg);
    (void)EMBED_CALL(
        view_input_table.input, ViewInputCfg, .key = key,
        .input = &(ViewInput){.type = VIEW_POSITION, .row = args->place->line, .column = args->place->col, .shift = 1},
        .err_msg = &err_msg);
}

// A block's copy into the clipboard: each line's span of the block as UTF-8, the lines joined by a line end. Where
// `on`, the block's spans then go, as Cut takes them. The text is in a cell of the temporary tier for this call alone
EMBED_INLINE void window_block_copied(const GuiWindowCtx *args)
{
    const ViewFrame *const frame = args->window_read->editor.frame;
    const char *const key = EMBED_CALL(window_displayed_key, GuiWindowCtx, .at = 0u);
    const unsigned long long first =
        (frame->anchor.line < frame->cursor.line) ? frame->anchor.line : frame->cursor.line;
    const unsigned long long last = (frame->anchor.line < frame->cursor.line) ? frame->cursor.line : frame->anchor.line;
    const unsigned long long low = (frame->anchor.col < frame->cursor.col) ? frame->anchor.col : frame->cursor.col;
    const unsigned long long high = (frame->anchor.col < frame->cursor.col) ? frame->cursor.col : frame->anchor.col;
    // a unit takes 3 bytes of UTF-8 at most, and each line its end
    const unsigned long long bytes = ((last - first + 1ULL) * (((high - low) * 3ULL) + 1ULL)) + 1ULL;
    char *const text = g_platform_guard->temporary_buf_alloc(bytes, g_view_owner);
    unsigned short *const units =
        g_platform_guard->temporary_buf_alloc(((high - low) + 1ULL) * sizeof(unsigned short), g_view_owner);
    if ((text != NULL) && (units != NULL))
    {
        VerbaLinea out = {text, bytes, 0ULL};
        for (unsigned long long line = first; line <= last; line += 1ULL)
        {
            unsigned long long count = 0ULL;
            (void)EMBED_CALL(document_line.line_units, DocumentLineUnitsCfg, .key = key, .line = line, .count = &count,
                             .dst = units, .capacity = high - low, .from = low);
            const unsigned long long taken =
                (count > low) ? (((count - low) < (high - low)) ? (count - low) : (high - low)) : 0ULL;
            EMBED_CALL(document_units_count.units_utf8, DocumentUnitsCountCfg, .units = units, .count = taken,
                       .out = &out);
            mmgr_line_put(&out, (line < last) ? "\n" : "");
        }
        EMBED_CALL(window_clipboard_put, GuiWindowCtx, .name = (mmgr_line_finish(&out) != 0ULL) ? text : "");
    }
    g_platform_guard->buf_release(units, g_view_owner);
    g_platform_guard->buf_release(text, g_view_owner);
}

// The input `view_input` taken by the block of Column Selection Mode, a selection across lines while the mode is on.
// Text typed goes over each line's span, with spaces before it on a line shorter than the block's left. Backspace and
// Delete take a block's spans, or one unit before or after a block of no width. Copy and Cut take the block's spans
// into the clipboard. The edits go in as one step, and the block then stands after the text typed. 1 where the block
// took the input
EMBED_INLINE int window_column_input(const GuiWindowCtx *args)
{
    const ViewInput *const input = args->view_input;
    const ViewFrame *const frame = args->window_read->editor.frame;
    if (!g_window_column_mode || (frame == NULL) || (frame->anchor.line == frame->cursor.line))
    {
        return 0;
    }
    const int typed = input->type == VIEW_TEXT;
    const int keyed = input->type == EDITOR_VIEW_KEY;
    const int back = keyed && EMBED_CALL(window_is, GuiWindowCtx, .name = input->name, .key = "Backspace");
    const int forward = keyed && EMBED_CALL(window_is, GuiWindowCtx, .name = input->name, .key = "Delete");
    const int copy = keyed && EMBED_CALL(window_is, GuiWindowCtx, .name = input->name, .key = "Mod+C");
    const int cut = keyed && EMBED_CALL(window_is, GuiWindowCtx, .name = input->name, .key = "Mod+X");
    if (!typed && !back && !forward && !copy && !cut)
    {
        return 0;
    }
    if (copy || cut)
    {
        EMBED_CALL(window_block_copied, GuiWindowCtx, .window_read = args->window_read);
        if (copy)
        {
            return 1;
        }
    }
    const char *const key = EMBED_CALL(window_displayed_key, GuiWindowCtx, .at = 0u);
    const unsigned long long first =
        (frame->anchor.line < frame->cursor.line) ? frame->anchor.line : frame->cursor.line;
    const unsigned long long last = (frame->anchor.line < frame->cursor.line) ? frame->cursor.line : frame->anchor.line;
    const unsigned long long low = (frame->anchor.col < frame->cursor.col) ? frame->anchor.col : frame->cursor.col;
    const unsigned long long high = (frame->anchor.col < frame->cursor.col) ? frame->cursor.col : frame->anchor.col;
    const unsigned long long length = typed ? input->length : 0ULL;
    // the edits and each line's text, spaces then what the reader typed, in one cell of the temporary tier
    const unsigned long long lines = last - first + 1ULL;
    const unsigned long long text_bytes = typed ? (lines * (low + length + 1ULL)) : 1ULL;
    Edit *const edits = g_platform_guard->temporary_buf_alloc((lines * sizeof(Edit)) + text_bytes, g_view_owner);
    if (edits == NULL)
    {
        return 1;
    }
    char *const texts = (char *)(edits + lines);
    unsigned long long used = 0ULL;
    unsigned int count = 0u;
    for (unsigned long long line = first; line <= last; line += 1ULL)
    {
        unsigned long long size = 0ULL;
        (void)EMBED_CALL(document_line.line_units, DocumentLineUnitsCfg, .key = key, .line = line, .count = &size,
                         .dst = NULL, .capacity = 0ULL, .from = 0ULL);
        unsigned long long from = (low < size) ? low : size;
        unsigned long long to = (high < size) ? high : size;
        // a block of no width takes one unit before it or after it, where the line has one there
        if ((low == high) && back)
        {
            from = ((low > 0ULL) && (low <= size)) ? low - 1ULL : from;
        }
        if ((low == high) && forward)
        {
            to = (low < size) ? low + 1ULL : to;
        }
        if (!typed && (from == to))
        {
            continue;
        }
        const unsigned long long pad = (typed && (size < low)) ? (low - size) : 0ULL;
        char *const text = texts + used;
        memor.set(&(MemoriaCfg){.dst = text, .val = ' ', .bytes = pad});
        memor.cpy(&(MemoriaCfg){.dst = text + pad, .src = typed ? input->text : "", .bytes = length});
        used += pad + length;
        // the lines are no more than the view holds, which an unsigned int counts
        edits[count] = (Edit){(Position){line, from}, (Position){line, to}, text, pad + length};
        count += 1u;
    }
    char why[ERR_MSG_MAX_LEN];
    VerbaLinea err_msg = {why, sizeof(why), 0ULL};
    const int applied = (count == 0u) || EMBED_CALL(cli_view_edits.apply, CliViewEditsCfg, .key = key, .edit = edits,
                                                    .count = count, .err_msg = &err_msg);
    g_platform_guard->buf_release(edits, g_view_owner);
    if (!applied)
    {
        notice_post(&(NoticesCfg){
            .text = (mmgr_line_finish(&err_msg) != 0ULL) ? why : command_line_message("window-notice.cannot-edit"),
            .failed = 1});
        return 1;
    }
    // the block stands after the text typed, or where its spans went
    const unsigned long long at = typed
                                      ? low + EMBED_CALL(window_units, GuiWindowCtx, .name = input->text, .row = length)
                                      : (((low == high) && back && (low > 0ULL)) ? low - 1ULL : low);
    const Position end = {last, at};
    EMBED_CALL(window_block_set, GuiWindowCtx, .row = first, .place = &end);
    return 1;
}

// `view_input` passed to the view displayed, its frame built anew; `edited` where it can edit the text
void window_view_input(const GuiWindowCtx *args)
{
    const char *const key = EMBED_CALL(window_displayed_key, GuiWindowCtx, .at = 0u);
    if (key == NULL)
    {
        return;
    }
    char why[ERR_MSG_MAX_LEN];
    VerbaLinea err_msg = {why, sizeof(why), 0ULL};
    if (!EMBED_CALL(window_column_input, GuiWindowCtx, .window_read = args->window, .view_input = args->view_input))
    {
        (void)EMBED_CALL(view_input_table.input, ViewInputCfg, .key = key, .input = args->view_input,
                         .err_msg = &err_msg);
    }
    EMBED_CALL(window_view_take, GuiWindowCtx, .window = args->window, .edited = args->edited);
    if (args->edited)
    {
        EMBED_CALL(window_frame_telemetry, GuiWindowCtx, .window = args->window, .key = "edit");
    }
}

// the view at `at` displayed, the one displayed before it saved
void window_tab_show(const GuiWindowCtx *args)
{
    if (args->at < editor_view_count())
    {
        view_show(&(ViewAtCfg){.at = args->at});
        EMBED_CALL(window_displayed, GuiWindowCtx, .window = args->window);
    }
}

// The view at `at` closed and its text let go, as tabs.js closes one. A view with changes not saved closes on a second
// close. The view after it comes on display where it was the one on display
void window_tab_close(const GuiWindowCtx *args)
{
    char key[NAME_MAX_LEN];
    if (!editor_view_key(&(ViewAtCfg){.at = args->at, .key_out = key}))
    {
        return;
    }
    if (EMBED_CALL(window_tab_changed, GuiWindowCtx, .key = key) && !view_closing(&(ViewAtCfg){.at = args->at}))
    {
        view_closing_set(&(ViewAtCfg){.at = args->at, .closing = 1});
        args->window->pending = 1;
        return;
    }
    EMBED_CALL(window_notebook_closed, GuiWindowCtx, .window = args->window, .key = key);
    view_file_close(&(ViewAtCfg){.at = args->at});
    EMBED_CALL(window_displayed, GuiWindowCtx, .window = args->window);
}

// Every view closed once, the last first, and those before it stay where they were. A changed one stays, and its close
// waits on a second
void window_tabs_close(const GuiWindowCtx *args)
{
    for (unsigned int at = editor_view_count(); at > 0u; at -= 1u)
    {
        EMBED_CALL(window_tab_close, GuiWindowCtx, .window = args->window, .at = at - 1u);
    }
}

// The view under `key`, the file at the whole path `value`, made ready for its file as the settings ask. It gets a
// format where Format On Save is on and a formatter formats its language. The blanks at its lines' ends go where the
// setting for them is on and the file is not Markdown. In Markdown, two spaces at a line's end break the line. A line
// end goes after its last line where Insert Final Newline is on. A failure goes out as a notice, and the save goes on
EMBED_INLINE void window_save_tidy(const GuiWindowCtx *args)
{
    const WindowWindow *const window = args->window;
    char language[NAME_MAX_LEN];
    char program[NAME_MAX_LEN];
    char why[ERR_MSG_MAX_LEN];
    VerbaLinea err_msg = {why, sizeof(why), 0ULL};
    const int known = EMBED_CALL(cli_format_table.language_get, CliFormatCfg, .path = args->value, .id = language);
    if (window->format_on_save && known &&
        EMBED_CALL(cli_format_language.program_get, CliFormatLanguageCfg, .language = language, .program = program) &&
        !EMBED_CALL(cli_view_format_table.format, CliViewFormatCfg, .key = args->key, .full = args->value,
                    .language = language, .err_msg = &err_msg))
    {
        notice_post(&(NoticesCfg){
            .text = (mmgr_line_finish(&err_msg) != 0ULL) ? why : command_line_message("window-notice.cannot-format"),
            .failed = 1});
        err_msg.at = 0ULL;
    }
    const int markdown = known && EMBED_CALL(window_is, GuiWindowCtx, .name = language, .key = "markdown");
    if ((window->trim || window->final_newline) &&
        !EMBED_CALL(cli_view_tidy_table.tidy, CliViewTidyCfg, .key = args->key, .trim = window->trim && !markdown,
                    .final_newline = window->final_newline, .err_msg = &err_msg))
    {
        notice_post(&(NoticesCfg){
            .text = (mmgr_line_finish(&err_msg) != 0ULL) ? why : command_line_message("window-notice.cannot-clean-up"),
            .failed = 1});
    }
}

// The view at `at` saved to its file as the tree writes every file, and its close waits no more. The save is a break
// for the notices in the queue, or a failed write goes out as a failure's notice. `on` 1 is auto save's write, which
// writes the text as it is. A save of the reader's own makes the text ready for its file first, as the settings ask
void window_tab_save(const GuiWindowCtx *args)
{
    char key[NAME_MAX_LEN];
    char relative[PATH_MAX_LEN];
    const char *const root = command_line_root();
    if (!editor_view_key(&(ViewAtCfg){.at = args->at, .key_out = key}) ||
        !view_path_at(&(ViewAtCfg){.at = args->at, .path_out = relative}) || (root == NULL) ||
        (EMBED_CALL(cli_preview.type, CliPreviewCfg, .path = relative) == CLI_PREVIEW_PDF))
    {
        // a PDF file shows its pages, and its view has no text to save
        return;
    }
    // Git Blame reads the saved file again at the next step
    g_window_line_history_key[0] = '\0';
    char full[PATH_MAX_LEN];
    EMBED_CALL(root_internal.full, JupyterRootCtx, .root = root, .relative = relative, .joined = full);
    char why[ERR_MSG_MAX_LEN];
    VerbaLinea err_msg = {why, sizeof(why), 0ULL};
    view_closing_set(&(ViewAtCfg){.at = args->at, .closing = 0});
    // a notebook open under the key gives the view its text first, and a text that cannot go stops the save
    if (!EMBED_CALL(window_notebook_put, GuiWindowCtx, .key = key))
    {
        return;
    }
    if (!args->on)
    {
        EMBED_CALL(window_save_tidy, GuiWindowCtx, .window = args->window, .key = key, .value = full);
    }
    // Local History: the file as it is before the write, and as written, stored as its snapshots after the save
    unsigned long long before_size = 0ULL;
    const unsigned char *const before = EMBED_CALL(path_internal.file_alloc, CommandLinePathCtx, .path = full,
                                                   .size_pointer = &before_size, .owner = g_view_owner);
    if (EMBED_CALL(view_save_table.save, ViewSaveCfg, .key = key, .full = full, .err_msg = &err_msg))
    {
        command_line_notices_break();
        EMBED_CALL(window_pane_read_event, GuiWindowCtx, .window = args->window, .event = GUI_PANE_SAVED);
        unsigned long long size = 0ULL;
        const unsigned char *const written = EMBED_CALL(path_internal.file_alloc, CommandLinePathCtx, .path = full,
                                                        .size_pointer = &size, .owner = g_view_owner);
        if (written != NULL)
        {
            char history_why[ERR_MSG_MAX_LEN];
            VerbaLinea history_msg = {history_why, sizeof(history_why), 0ULL};
            (void)EMBED_CALL(cli_history_before.save, CliHistoryBeforeCfg, .root = root, .path = relative,
                             .before = (const char *)before, .before_size = before_size, .text = (const char *)written,
                             .size = size, .err_msg = &history_msg);
        }
        g_platform_guard->buf_release((void *)(embed_word)written, g_view_owner);
    }
    else
    {
        notice_post(&(NoticesCfg){
            .text = (mmgr_line_finish(&err_msg) != 0ULL) ? why : command_line_message("window-notice.cannot-save-file"),
            .failed = 1});
    }
    g_platform_guard->buf_release((void *)(embed_word)before, g_view_owner);
    args->window->pending = 1;
}

// every view with changes not saved saved, `on` 1 for auto save's writes
void window_tabs_save(const GuiWindowCtx *args)
{
    const unsigned int count = editor_view_count();
    char key[NAME_MAX_LEN];
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        if (editor_view_key(&(ViewAtCfg){.at = at, .key_out = key}) &&
            EMBED_CALL(window_tab_changed, GuiWindowCtx, .key = key))
        {
            EMBED_CALL(window_tab_save, GuiWindowCtx, .window = args->window, .at = at, .on = args->on);
        }
    }
}

void window_save_all(void *context)
{
    EMBED_CALL(window_tabs_save, GuiWindowCtx, .window = (WindowWindow *)context);
}

int window_pane_command(void *context, const char *name, const char *const *words, unsigned int count)
{
    return EMBED_CALL(window_command_run, GuiWindowCtx, .window = (WindowWindow *)context, .name = name, .words = words,
                      .count = count) == 1;
}

// The view open on the file at `path` closed and the file opened again, its cursor where it was. The view reads the
// file as the disk now has it, and the view on display before stays on display
void window_file_reread(void *context, const char *path)
{
    WindowWindow *const window = (WindowWindow *)context;
    const unsigned int count = editor_view_count();
    char open[PATH_MAX_LEN];
    char key[NAME_MAX_LEN];
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        if (!view_path_at(&(ViewAtCfg){.at = at, .path_out = open}) ||
            !editor_view_key(&(ViewAtCfg){.at = at, .key_out = key}) ||
            !cellul.eq(&(CatenaFinitaCfg){.src = open, .other = path, .cap = PATH_MAX_LEN}))
        {
            continue;
        }
        const int displayed = editor_view_displayed();
        Position cursor = {0ULL, 0ULL};
        Position anchor = {0ULL, 0ULL};
        (void)view_cursor(&(ViewCursorCfg){.key = key, .cursor = &cursor, .anchor = &anchor});
        view_file_close(&(ViewAtCfg){.at = at});
        char why[ERR_MSG_MAX_LEN];
        VerbaLinea err_msg = {why, sizeof(why), 0ULL};
        (void)view_file_open(command_line_root(), path, window->rows, window->columns, &cursor, &err_msg);
        // The view opened again is last. Where the one on display before was another and lay past the view closed, it
        // is one place nearer the front
        if ((displayed >= 0) && ((unsigned int)displayed != at))
        {
            view_show(
                &(ViewAtCfg){.at = (displayed > (int)at) ? (unsigned int)(displayed - 1) : (unsigned int)displayed});
        }
        EMBED_CALL(window_displayed, GuiWindowCtx, .window = window);
        return;
    }
}

// the places that Back and Forward go to, at most, the oldest let go past them
#define GUI_WINDOW_PLACES 32u

// One place that Back and Forward go to: a file of the tree and the cursor's place in it
typedef struct
{
    char path[PATH_MAX_LEN];
    Position place;
} WindowPlace;

// The places in a ring: the place in the ring of the oldest, how many there are, and the place that the window is at.
// Back and Forward open their place with `going` set, and an open with it set records nothing
static WindowPlace s_places[GUI_WINDOW_PLACES];
static unsigned int s_places_first;
static unsigned int s_places_count;
static unsigned int s_places_at;
static int s_places_going;

// the place `at` among the places, as its record in the ring
EMBED_INLINE WindowPlace *window_place_slot(const GuiWindowCtx *args)
{
    return &s_places[(s_places_first + args->at) % GUI_WINDOW_PLACES];
}

// the view displayed's file and cursor written into the place `at` among the places, where the window shows a file
EMBED_INLINE void window_place_write(const GuiWindowCtx *args)
{
    WindowPlace *const slot = EMBED_CALL(window_place_slot, GuiWindowCtx, .at = args->at);
    unsigned long long line = 0ULL;
    if (EMBED_CALL(window_displayed_place, GuiWindowCtx, .window_read = args->window_read, .value_out = slot->path,
                   .row_out = &line))
    {
        slot->place = (Position){line, args->window_read->editor.frame->cursor.col};
    }
}

// A jump from the place the window was at to the place it now is. The call records it after the place before. The
// places after it go, as a browser's history lets them go, and the oldest goes where the ring is full
EMBED_INLINE void window_place_jumped(const GuiWindowCtx *args)
{
    if (s_places_count == 0u)
    {
        s_places_count = 1u;
        s_places_at = 0u;
    }
    s_places_count = s_places_at + 1u;
    if (s_places_count == GUI_WINDOW_PLACES)
    {
        s_places_first = (s_places_first + 1u) % GUI_WINDOW_PLACES;
        s_places_count -= 1u;
    }
    s_places_at = s_places_count;
    s_places_count += 1u;
    EMBED_CALL(window_place_write, GuiWindowCtx, .window_read = args->window_read, .at = s_places_at);
}

// The window gone to the place before the one it is at, or where `on` is 1 the one after. The place it leaves keeps
// its cursor as it is now. 1, or 0 where there is none that way
int window_place_go(const GuiWindowCtx *args)
{
    if (s_places_count == 0u)
    {
        return 0;
    }
    const unsigned int to = args->on ? (s_places_at + 1u) : ((s_places_at > 0u) ? (s_places_at - 1u) : s_places_count);
    // a place where the window showed no file is none to go to
    const WindowPlace *const slot =
        (to < s_places_count) ? EMBED_CALL(window_place_slot, GuiWindowCtx, .at = to) : NULL;
    if ((slot == NULL) || (slot->path[0] == '\0'))
    {
        return 0;
    }
    EMBED_CALL(window_place_write, GuiWindowCtx, .window_read = args->window, .at = s_places_at);
    s_places_at = to;
    const Position place = slot->place;
    s_places_going = 1;
    EMBED_CALL(window_file_open, GuiWindowCtx, .window = args->window, .name = slot->path, .place = &place);
    s_places_going = 0;
    return 1;
}

// The file at `name` opened as a view and on display, its cursor at `place` where it is not NULL. Else the cursor goes
// where the path's line and column put it. A file refused goes out as a failure's notice. The open records the place
// it left and the place it came to, for Back and Forward, but where they open it
void window_file_open(const GuiWindowCtx *args)
{
    WindowWindow *const window = args->window;
    if (!s_places_going)
    {
        // the place the window leaves, kept where the window is at among the places
        if (s_places_count == 0u)
        {
            s_places_count = 1u;
            s_places_at = 0u;
            s_places[s_places_first].path[0] = '\0';
        }
        EMBED_CALL(window_place_write, GuiWindowCtx, .window_read = window, .at = s_places_at);
    }
    char why[ERR_MSG_MAX_LEN];
    VerbaLinea err_msg = {why, sizeof(why), 0ULL};
    const int opened =
        view_file_open(command_line_root(), args->name, window->rows, window->columns, args->place, &err_msg);
    // The far imp sends the file's text, and the window opens the file again as the text comes
    if (opened == VIEW_FILE_WAITS)
    {
        (void)cellul.copy(&(CatenaFinitaCfg){
            .dst = window->remote_opening, .src = args->name, .cap = sizeof(window->remote_opening)});
        return;
    }
    if (opened < 0)
    {
        notice_post(&(NoticesCfg){
            .text = (mmgr_line_finish(&err_msg) != 0ULL) ? why : command_line_message("window-notice.cannot-open-file"),
            .failed = 1});
        return;
    }
    EMBED_CALL(window_displayed, GuiWindowCtx, .window = window);
    if (!s_places_going)
    {
        EMBED_CALL(window_place_jumped, GuiWindowCtx, .window_read = window);
    }
}

// What a pane's row opens. A file that git holds in conflict opens in the merge's view, as Git's Conflicts opens it.
// Any other file opens in a tab at the row's place where it has one
void window_pane_opened(const GuiWindowCtx *args)
{
    const GuiPaneOpen *const open = args->open;
    if (open->conflicted)
    {
        const char *const words[1] = {open->path};
        (void)EMBED_CALL(window_command_run, GuiWindowCtx, .window = args->window, .name = "conflicts", .words = words,
                         .count = 1u);
        return;
    }
    EMBED_CALL(window_file_open, GuiWindowCtx, .window = args->window, .name = open->path,
               .place = open->placed ? &open->place : NULL);
}

// A settings file opened, each made an empty object where it is not there yet. Where `on` is 1, it is the tree's
// `.orior/settings.json` in the editor. Else it is the reader's own in orior's folder, outside every tree, as the
// system opens it
void window_settings_file_open(const GuiWindowCtx *args)
{
    char path[PATH_MAX_LEN];
    char why[ERR_MSG_MAX_LEN];
    VerbaLinea err_msg = {why, sizeof(why), 0ULL};
    VerbaLinea line = {path, sizeof(path), 0ULL};
    const char *const root = command_line_root();
    if (args->on && (root != NULL))
    {
        mmgr_line_put(&line, root);
        mmgr_line_ch(&line, '/');
        mmgr_line_put(&line, SETTINGS_TREE);
    }
    else if (!args->on && EMBED_CALL(folder_internal.home_folder, FolderCtx, .folder_out = path))
    {
        line.at = cellul.len(&(CatenaFinitaCfg){.src = path, .cap = sizeof(path)});
        mmgr_line_put(&line, "/settings.json");
    }
    if ((mmgr_line_finish(&line) == 0ULL) || !EMBED_CALL(path_err_msg_type_internal.settings_ensure, PathErrMsgTypeCtx,
                                                         .path_out = path, .err_msg = &err_msg))
    {
        notice_post(&(NoticesCfg){.text = (mmgr_line_finish(&err_msg) != 0ULL)
                                              ? why
                                              : command_line_message("window-notice.cannot-open-settings"),
                                  .failed = 1});
        return;
    }
    if (args->on)
    {
        EMBED_CALL(window_file_open, GuiWindowCtx, .window = args->window, .name = path, .place = NULL);
        return;
    }
    if (!EMBED_CALL(path_err_msg_name_internal.home_reveal, PathErrMsgNameCtx, .path = path, .err_msg = &err_msg))
    {
        notice_post(&(NoticesCfg){.text = (mmgr_line_finish(&err_msg) != 0ULL)
                                              ? why
                                              : command_line_message("window-notice.cannot-open-settings"),
                                  .failed = 1});
    }
}

// The tool `at` of the side_menu on display, or hidden where it shows. Then the terminal's panel opened or closed
// beside the side tool that shows, and the footer tool's pane in it goes. Then a footer tool's pane on display in the
// panel at the foot, the terminal closed where it was open, or hidden where it shows. Last, the explorer listed as it
// shows
void window_tool_toggle(const GuiWindowCtx *args)
{
    WindowWindow *const window = args->window;
    if ((args->at >= g_tools_count) || g_tools[args->at].menu)
    {
        return;
    }
    if (cellul.eq(&(CatenaFinitaCfg){.src = g_tools[args->at].name, .other = "terminal", .cap = 16ULL}))
    {
        window->chrome.side_menu.foot = SIDE_MENU_NONE;
        (void)terminal_tabs_command(&(TerminalTabsCfg){.name = "toggle", .words = NULL, .count = 0u});
        EMBED_CALL(window_terminal, GuiWindowCtx, .window = window);
        return;
    }
    const GuiPaneTable *const table = EMBED_CALL(gui_pane.table_of, GuiPaneCfg, .tool = g_tools[args->at].name);
    const unsigned int dock =
        EMBED_CALL(window_side_menu.dock, SideMenuCfg, .side_menu_read = &window->chrome.side_menu, .at = args->at);
    if ((table != NULL) && (dock == TOOL_DOCK_RIGHT))
    {
        // the tool's pane in the side at the right, or gone where it shows there; the tools are fewer than an int
        // counts
        window->chrome.side_menu.right =
            (window->chrome.side_menu.right == (int)args->at) ? SIDE_MENU_NONE : (int)args->at;
        EMBED_CALL(frame_displayed.right, FrameDisplayedCfg, .frame = &window->frame,
                   .displayed = window->chrome.side_menu.right >= 0);
        // a slide under way takes stages made from the frame as it is now
        window->chrome.stages_stale = 1;
        EMBED_CALL(window_editing, GuiWindowCtx, .window = window, .on = 0);
        EMBED_CALL(window_pane_read_event, GuiWindowCtx, .window = window, .event = GUI_PANE_DISPLAYED);
        EMBED_CALL(window_side, GuiWindowCtx, .window = window);
        return;
    }
    if ((table != NULL) && (dock == TOOL_DOCK_BOTTOM))
    {
        // the tools are fewer than an int counts
        window->chrome.side_menu.foot =
            (window->chrome.side_menu.foot == (int)args->at) ? SIDE_MENU_NONE : (int)args->at;
        if (window->terminal.panel.open && (window->chrome.side_menu.foot >= 0))
        {
            (void)terminal_tabs_command(&(TerminalTabsCfg){.name = "toggle", .words = NULL, .count = 0u});
        }
        EMBED_CALL(window_editing, GuiWindowCtx, .window = window, .on = 0);
        EMBED_CALL(window_panels_hide, GuiWindowCtx, .window = window);
        EMBED_CALL(window_pane_read_event, GuiWindowCtx, .window = window, .event = GUI_PANE_DISPLAYED);
        EMBED_CALL(window_terminal, GuiWindowCtx, .window = window);
        return;
    }
    // a side tool's pane displayed, or collapsed where it shows; another tool's window displayed or hidden; the tools
    // are fewer than an int counts
    if (dock == TOOL_DOCK_LEFT)
    {
        EMBED_CALL(window_sides.toggle, SidesCfg, .sides = &window->chrome.sides,
                   .side_menu = &window->chrome.side_menu, .at = args->at, .still = window->chrome.motion_still,
                   .time_ms = clock_milliseconds());
    }
    else
    {
        window->chrome.side_menu.displayed = (window->chrome.side_menu.displayed == (int)args->at) ? -1 : (int)args->at;
        window->chrome.side_menu.collapsed = 0;
    }
    EMBED_CALL(window_editing, GuiWindowCtx, .window = window, .on = 0);
    EMBED_CALL(window_panels_hide, GuiWindowCtx, .window = window);
    EMBED_CALL(window_pane_read_event, GuiWindowCtx, .window = window, .event = GUI_PANE_DISPLAYED);
    EMBED_CALL(window_session_save, GuiWindowCtx, .window = window);
    EMBED_CALL(window_side, GuiWindowCtx, .window = window);
}

// whether the tool `at` of the side_menu shows: the terminal's panel open, or the tool's pane or window on display
int window_tool_shown(const GuiWindowCtx *args)
{
    const WindowWindow *const window = args->window_read;
    if (args->at >= g_tools_count)
    {
        return 0;
    }
    if (cellul.eq(&(CatenaFinitaCfg){.src = g_tools[args->at].name, .other = "terminal", .cap = 16ULL}))
    {
        return window->terminal.panel.open;
    }
    // A side tool shows while its pane is in the work, and a side tool marked on display with its pane collapsed does
    // not. The tools are fewer than an int counts
    const int displayed = window->chrome.side_menu.displayed == (int)args->at;
    const int left = EMBED_CALL(window_side_menu.dock, SideMenuCfg, .side_menu_read = &window->chrome.side_menu,
                                .at = args->at) == TOOL_DOCK_LEFT;
    return (window->chrome.side_menu.foot == (int)args->at) || (window->chrome.side_menu.right == (int)args->at) ||
           (displayed && (!left || EMBED_CALL(window_side_show, GuiWindowCtx, .window_read = window)));
}

// The menus' rows for a list's `fill` row, built as the part's own rows. The retained macros' rows play each by its
// name, then after a line forget each, at GUI_WINDOW_FILL_MACROS of each at max. The tool windows' rows open each tool
// that has a window, with its mark where it shows. Each row has the label of its command, or the tool's own label
#define GUI_WINDOW_FILL_MACROS 11u
void window_menus_fill(const char *name)
{
    if (cellul.eq(&(CatenaFinitaCfg){.src = name, .other = "tool-windows", .cap = 32ULL}))
    {
        for (unsigned int at = 0u; at < g_tools_count; at += 1u)
        {
            if (!g_tools[at].menu)
            {
                menus_own_row(
                    &(MenusCfg){.item = &(CommandLineItem){
                                    .label = command_line_message(g_tools[at].label),
                                    .command = "pane-open",
                                    .keys = EMBED_CALL(window_command_keys, GuiWindowCtx, .name = g_tools[at].command),
                                    .args = g_tools[at].name,
                                    .needs = "",
                                    .checks = "tool-shown"}});
            }
        }
        return;
    }
    if (!cellul.eq(&(CatenaFinitaCfg){.src = name, .other = "macros", .cap = 32ULL}))
    {
        return;
    }
    char folder[PATH_MAX_LEN];
    if (!EMBED_CALL(folder_internal.home_folder, FolderCtx, .folder_out = folder))
    {
        return;
    }
    StateEntries entries = state_entries_alloc(&(StateEntriesCfg){.folder = folder, .owner = g_view_owner});
    CommandLineItem forget;
    const int forgets = menus_named(&(MenusCfg){.name = "macro-forget", .item = &forget});
    for (unsigned int pass = 0u; pass < (forgets ? 2u : 1u); pass += 1u)
    {
        unsigned int rows = 0u;
        for (unsigned int at = 0u; (at < entries.count) && (rows < GUI_WINDOW_FILL_MACROS); at += 1u)
        {
            char key[PATH_MAX_LEN];
            const char *const read =
                state_entry_key(&(StateEntryCfg){.entries = &entries, .at = at, .out = key, .capacity = sizeof(key)});
            if ((read == NULL) ||
                !cellul.starts(&(CatenaFinitaCfg){.src = read, .other = GUI_WINDOW_MACRO_KEY, .cap = PATH_MAX_LEN}))
            {
                continue;
            }
            const char *const macro = read + sizeof(GUI_WINDOW_MACRO_KEY) - 1u;
            if ((pass == 1u) && (rows == 0u))
            {
                menus_own_line();
            }
            // a Forget row shows the catalog's label, then the macro's name
            char label[LABEL_MAX_LEN];
            VerbaLinea line = {label, sizeof(label), 0ULL};
            mmgr_line_put(&line, (pass == 1u) ? forget.label : "");
            mmgr_line_put(&line, (pass == 1u) ? "  " : "");
            mmgr_line_put(&line, macro);
            if (mmgr_line_finish(&line) != 0ULL)
            {
                menus_own_row(
                    &(MenusCfg){.item = &(CommandLineItem){.label = label,
                                                           .command = (pass == 1u) ? "macro-forget" : "macro-play",
                                                           .keys = "",
                                                           .args = macro,
                                                           .needs = "",
                                                           .checks = ""}});
                rows += 1u;
            }
        }
    }
    state_entries_release(&(StateEntriesCfg){.entries = &entries});
}

// whether `name` is among `count` names
int window_name_among(const GuiWindowCtx *args)
{
    for (unsigned int at = 0u; at < args->count; at += 1u)
    {
        if (cellul.eq(&(CatenaFinitaCfg){.src = args->name, .other = args->words[at], .cap = LABEL_MAX_LEN}))
        {
            return 1;
        }
    }
    return 0;
}

// whether the file on display opens as the language `name`, by the table of the plugins
EMBED_INLINE int window_displayed_language(const GuiWindowCtx *args)
{
    char path[PATH_MAX_LEN];
    char language[NAME_MAX_LEN];
    unsigned long long row = 0ULL;
    return (g_window != NULL) &&
           EMBED_CALL(window_displayed_place, GuiWindowCtx, .window_read = g_window, .value_out = path,
                      .row_out = &row) &&
           EMBED_CALL(plugins_languages_path.language_for, PluginsLanguagesPathCfg, .path = path, .id_out = language) &&
           cellul.eq(&(CatenaFinitaCfg){.src = language, .other = args->name, .cap = NAME_MAX_LEN});
}

// whether the window shows the view of a file, as Go to Symbol in File reads its outline
EMBED_INLINE int window_displayed_file(const GuiWindowCtx *args)
{
    (void)args;
    char path[PATH_MAX_LEN];
    unsigned long long row = 0ULL;
    return (g_window != NULL) && EMBED_CALL(window_displayed_place, GuiWindowCtx, .window_read = g_window,
                                            .value_out = path, .row_out = &row);
}

// whether the view on display has changes against its file as the last commit has it
EMBED_INLINE int window_displayed_changes(const GuiWindowCtx *args)
{
    (void)args;
    const char *const displayed = EMBED_CALL(window_displayed_key, GuiWindowCtx, .at = 0u);
    unsigned int count = 0u;
    if (displayed != NULL)
    {
        (void)EMBED_CALL(cli_document_change.find, CliChangeCfg, .key = displayed, .at = 0u, .count_out = &count);
    }
    return count != 0u;
}

int window_work_compares(const GuiWindowCtx *args)
{
    (void)args;
    return (g_window_work.open == &gui_diffview_table) || (g_window_work.open == &gui_mergeview_table);
}

// The reader's menus.json read again, as the window starts and as it comes back to the front. Where the reader's menus
// changed, the bar sets its titles out again. A file that is no JSON says why on the status bar, and orior's menus stay
void window_reader_menus_read(const GuiWindowCtx *args)
{
    WindowWindow *const window = args->window;
    char why[ERR_MSG_MAX_LEN];
    VerbaLinea err_msg = {why, sizeof(why), 0ULL};
    int changed = 0;
    if (!EMBED_CALL(reader_menus.read, ReaderMenusCfg, .changed_out = &changed, .err_msg = &err_msg) &&
        (mmgr_line_finish(&err_msg) != 0ULL))
    {
        notice_post(&(NoticesCfg){.text = why, .failed = 1});
    }
    if (changed && (window->frame.width != 0u))
    {
        EMBED_CALL(gui_menubar_bar.titles_layout, GuiMenubarBarCfg, .menubar = &window->menubar,
                   .glyphs = &window->glyphs, .frame = &window->frame);
        window->pending = 1;
    }
    EMBED_CALL(window_reader_bar_follow, GuiWindowCtx, .window = window);
}

// The reader's toolbar row shown where menus.json gives the toolbar items and View's Toolbar is on, else taken away.
// The editor and the screens follow the row where it changed
void window_reader_bar_follow(const GuiWindowCtx *args)
{
    WindowWindow *const window = args->window;
    const int shown =
        (EMBED_CALL(reader_menus.toolbar_count, ReaderMenusCfg, .at = 0u) != 0u) && !window->frame.toolbar_hidden;
    if (shown == window->frame.reader_bar_shown)
    {
        return;
    }
    EMBED_CALL(frame_displayed.reader_bar, FrameDisplayedCfg, .frame = &window->frame, .displayed = shown);
    window->reader_bar_pointed = -1;
    // a slide under way takes stages made from the frame as it is now
    window->chrome.stages_stale = 1;
    if (window->frame.width != 0u)
    {
        EMBED_CALL(window_terminal, GuiWindowCtx, .window = window);
    }
    window->pending = 1;
}

// The menus' answer to whether an item is off. It is off where it needs a file open and none is, or text chosen in the
// terminal and none is. It is off where it needs the view on display changed and it is not, or any view changed and
// none is. It is off where it needs a file of SQL, of requests or of TeX on display and the file is not of it.
//
// It is off where it needs a file's view on display and none is. It is off where it needs changes, the view on display
// has none, and no diff view or merge view is over the editor. It is off where it needs a compare and no diff view or
// merge view is over the editor.
//
// Play and Retain are off with no macro recorded. A step of the Debug pane's bar is off where the bar has it off. Start
// of the Run menu is off with no job chosen, and its Stop with no displayed run that goes on. Else it is off where the
// reader can never choose it
int window_item_disabled(const CommandLineItem *item)
{
    const char *const needs = item->needs;
    const int needs_language = EMBED_CALL(window_is, GuiWindowCtx, .name = needs, .key = "sql") ||
                               EMBED_CALL(window_is, GuiWindowCtx, .name = needs, .key = "tex") ||
                               EMBED_CALL(window_is, GuiWindowCtx, .name = needs, .key = "http");
    const int needs_editor = EMBED_CALL(window_is, GuiWindowCtx, .name = needs, .key = "editor") ||
                             EMBED_CALL(window_is, GuiWindowCtx, .name = needs, .key = "tab");
    const int needs_chosen = EMBED_CALL(window_is, GuiWindowCtx, .name = needs, .key = "terminal-chosen");
    const int needs_displayed_changed = EMBED_CALL(window_is, GuiWindowCtx, .name = needs, .key = "changed-active");
    const int needs_changed = EMBED_CALL(window_is, GuiWindowCtx, .name = needs, .key = "changed");
    const int never = EMBED_CALL(window_is, GuiWindowCtx, .name = needs, .key = "never");
    const int needs_tabs = EMBED_CALL(window_is, GuiWindowCtx, .name = needs, .key = "tabs");
    const int needs_others = EMBED_CALL(window_is, GuiWindowCtx, .name = needs, .key = "others");
    int changed = 0;
    const unsigned int count = editor_view_count();
    char key[NAME_MAX_LEN];
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        changed = changed || (editor_view_key(&(ViewAtCfg){.at = at, .key_out = key}) &&
                              EMBED_CALL(window_tab_changed, GuiWindowCtx, .key = key));
    }
    const char *const displayed = EMBED_CALL(window_displayed_key, GuiWindowCtx, .at = 0u);
    const int displayed_changed = (displayed != NULL) && EMBED_CALL(window_tab_changed, GuiWindowCtx, .key = displayed);
    // a step of the Debug pane's bar is off where the bar has it off
    DebugBarItem step;
    const unsigned int step_at = EMBED_CALL(debug_pane_bar.named, DebugPaneBarCfg, .name = item->command);
    const int step_off = (step_at < DEBUG_STEPS) &&
                         EMBED_CALL(debug_pane_bar.item, DebugPaneBarCfg, .at = step_at, .item = &step) &&
                         !step.enabled;
    // the Run menu's Start needs a chosen job, and its Stop a displayed run that goes on
    const int needs_job = EMBED_CALL(window_is, GuiWindowCtx, .name = needs, .key = "job");
    const int needs_live = EMBED_CALL(window_is, GuiWindowCtx, .name = needs, .key = "live");
    const int job_off =
        needs_job && (EMBED_CALL(job_runs_run.chosen, JobRunsRunCfg, .root = command_line_root())[0] == '\0');
    const int live_off = needs_live && !EMBED_CALL(job_runs_run.live, JobRunsRunCfg, .root = command_line_root());
    const int needs_file = EMBED_CALL(window_is, GuiWindowCtx, .name = needs, .key = "text");
    const int needs_changes = EMBED_CALL(window_is, GuiWindowCtx, .name = needs, .key = "changes");
    const int needs_compares = EMBED_CALL(window_is, GuiWindowCtx, .name = needs, .key = "compares");
    const int needs_macro = EMBED_CALL(window_is, GuiWindowCtx, .name = needs, .key = "macro");
    const int macro_off = needs_macro && ((g_window == NULL) || (g_window->macro_length == 0ULL));
    return never || step_off || job_off || live_off || macro_off || (needs_editor && (count == 0u)) ||
           (needs_file && !EMBED_CALL(window_displayed_file, GuiWindowCtx, .at = 0u)) ||
           (needs_changes && !EMBED_CALL(window_displayed_changes, GuiWindowCtx, .at = 0u) &&
            !EMBED_CALL(window_work_compares, GuiWindowCtx, .at = 0u)) ||
           (needs_compares && !EMBED_CALL(window_work_compares, GuiWindowCtx, .at = 0u)) ||
           (needs_tabs && (count == 0u)) || (needs_others && (count < 2u)) ||
           (needs_chosen && !terminal_tabs_checked(&(TerminalTabsCfg){.name = needs})) ||
           (needs_displayed_changed && !displayed_changed) || (needs_changed && !changed) ||
           (needs_language && !EMBED_CALL(window_displayed_language, GuiWindowCtx, .name = needs));
}

// The menus' answer to the state an item shows. Reduce Motion shows the saved setting or the system's wish, and Do Not
// Disturb shows while it stops the notices. Then the terminal's own
int window_item_checked(const CommandLineItem *item)
{
    const char *const checks = item->checks;
    if (EMBED_CALL(window_is, GuiWindowCtx, .name = checks, .key = GUI_PREFERENCES_REDUCE_KEY))
    {
        return (g_window != NULL) && (g_window->chrome.motion_saved || g_window->chrome.motion_system);
    }
    if (EMBED_CALL(window_is, GuiWindowCtx, .name = checks, .key = "do-not-disturb"))
    {
        return notices_focused();
    }
    if (EMBED_CALL(window_is, GuiWindowCtx, .name = checks, .key = GUI_WINDOW_AUTHORS_KEY))
    {
        return EMBED_CALL(cli_git_log.authors, CliGitLogCfg, .at = 0u);
    }
    if (EMBED_CALL(window_is, GuiWindowCtx, .name = checks, .key = CLI_CRUMBS_KEY))
    {
        return EMBED_CALL(cli_crumbs.displayed, CliCrumbsCfg, .at = 0u);
    }
    if (EMBED_CALL(window_is, GuiWindowCtx, .name = checks, .key = "sticky-scroll"))
    {
        return view_sticky();
    }
    if (EMBED_CALL(window_is, GuiWindowCtx, .name = checks, .key = GUI_WINDOW_FUZZY_KEY))
    {
        return cli_quick_fuzzy();
    }
    if (EMBED_CALL(window_is, GuiWindowCtx, .name = checks, .key = GUI_WINDOW_COLUMN_KEY))
    {
        return g_window_column_mode;
    }
    if (EMBED_CALL(window_is, GuiWindowCtx, .name = checks, .key = "git-blame"))
    {
        return g_window_line_history != NULL;
    }
    if (EMBED_CALL(window_is, GuiWindowCtx, .name = checks, .key = GUI_WINDOW_TOOLBAR_KEY))
    {
        return (g_window != NULL) && !g_window->frame.toolbar_hidden;
    }
    if (EMBED_CALL(window_is, GuiWindowCtx, .name = checks, .key = GUI_WINDOW_STRIP_EDGE_KEY))
    {
        return (g_window != NULL) && g_window->chrome.strip_edge;
    }
    if (EMBED_CALL(window_is, GuiWindowCtx, .name = checks, .key = GUI_WINDOW_SYSTEM_TITLE_KEY))
    {
        return (g_window != NULL) && g_window->chrome.system_title;
    }
    if (EMBED_CALL(window_is, GuiWindowCtx, .name = checks, .key = GUI_WINDOW_SIDE_TABS_KEY))
    {
        return (g_window != NULL) && g_window->frame.tabs_down;
    }
    if (EMBED_CALL(window_is, GuiWindowCtx, .name = checks, .key = GUI_WINDOW_SCHEME_SYSTEM_KEY))
    {
        return (g_window != NULL) && g_window->scheme_follows;
    }
    if (EMBED_CALL(window_is, GuiWindowCtx, .name = checks, .key = "smooth-scroll"))
    {
        return (g_window != NULL) && g_window->scroll_smooth;
    }
    if (EMBED_CALL(window_is, GuiWindowCtx, .name = checks, .key = "past-ends"))
    {
        return view_past_ends();
    }
    if (EMBED_CALL(window_is, GuiWindowCtx, .name = checks, .key = GUI_WINDOW_HIDE_COMMENTS_KEY))
    {
        return view_comments_hidden();
    }
    if (EMBED_CALL(window_is, GuiWindowCtx, .name = checks, .key = GUI_WINDOW_WORD_WRAP_KEY))
    {
        return view_word_wrap();
    }
    if (EMBED_CALL(window_is, GuiWindowCtx, .name = checks, .key = "split"))
    {
        return view_beside() >= 0;
    }
    if (EMBED_CALL(window_is, GuiWindowCtx, .name = checks, .key = "bracket-pairs"))
    {
        return (g_window != NULL) && g_window->editor.pairs;
    }
    if (EMBED_CALL(window_is, GuiWindowCtx, .name = checks, .key = "flick-scroll"))
    {
        return (g_window != NULL) && g_window->flick_scroll;
    }
    if (EMBED_CALL(window_is, GuiWindowCtx, .name = checks, .key = "focus-follows"))
    {
        return (g_window != NULL) && g_window->focus_follows;
    }
    if (EMBED_CALL(window_is, GuiWindowCtx, .name = checks, .key = "render-whitespace"))
    {
        return (g_window != NULL) && g_window->editor.whitespace;
    }
    if (EMBED_CALL(window_is, GuiWindowCtx, .name = checks, .key = GUI_WINDOW_TYPE_HINTS_KEY))
    {
        return (g_window != NULL) && g_window->type_hints;
    }
    if (EMBED_CALL(window_is, GuiWindowCtx, .name = checks, .key = GUI_WINDOW_PARAMETER_HINTS_KEY))
    {
        return (g_window != NULL) && g_window->parameter_hints;
    }
    if (EMBED_CALL(window_is, GuiWindowCtx, .name = checks, .key = "tool-shown"))
    {
        // a tool window's row carries the tool's name as its word
        return (g_window != NULL) && EMBED_CALL(window_tool_shown, GuiWindowCtx, .window_read = g_window,
                                                .at = EMBED_CALL(window_tool_named, GuiWindowCtx, .name = item->args));
    }
    if (EMBED_CALL(window_is, GuiWindowCtx, .name = checks, .key = "rulers"))
    {
        return (g_window != NULL) && g_window->editor.margin_line;
    }
    if (EMBED_CALL(window_is, GuiWindowCtx, .name = checks, .key = "parallel-tests"))
    {
        return EMBED_CALL(cli_tests_pane.parallel, CliTestsPaneCfg, .at = 0u);
    }
    if (EMBED_CALL(window_is, GuiWindowCtx, .name = checks, .key = "auto-collapse"))
    {
        return (g_window != NULL) && g_window->chrome.autohide_wanted;
    }
    if (EMBED_CALL(window_is, GuiWindowCtx, .name = checks, .key = "auto-save"))
    {
        return (g_window != NULL) && g_window->autosave;
    }
    if (EMBED_CALL(window_is, GuiWindowCtx, .name = checks, .key = GUI_WINDOW_FORMAT_ON_SAVE_KEY))
    {
        return (g_window != NULL) && g_window->format_on_save;
    }
    if (EMBED_CALL(window_is, GuiWindowCtx, .name = checks, .key = GUI_WINDOW_TRIM_KEY))
    {
        return (g_window != NULL) && g_window->trim;
    }
    if (EMBED_CALL(window_is, GuiWindowCtx, .name = checks, .key = GUI_WINDOW_FINAL_NEWLINE_KEY))
    {
        return (g_window != NULL) && g_window->final_newline;
    }
    if (EMBED_CALL(window_is, GuiWindowCtx, .name = checks, .key = "macro-recording"))
    {
        return (g_window != NULL) && g_window->macro_recording;
    }
    if (EMBED_CALL(window_is, GuiWindowCtx, .name = checks, .key = GUI_WINDOW_OPERATOR_KEY))
    {
        return (g_window != NULL) && g_window->operator_next_line;
    }
    return terminal_tabs_checked(&(TerminalTabsCfg){.name = checks});
}

// the view whose key is `name`: its place, or the views' count where none is
unsigned int window_tab_at(const GuiWindowCtx *args)
{
    const unsigned int count = editor_view_count();
    char key[NAME_MAX_LEN];
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        if (editor_view_key(&(ViewAtCfg){.at = at, .key_out = key}) &&
            cellul.eq(&(CatenaFinitaCfg){.src = key, .other = args->name, .cap = NAME_MAX_LEN}))
        {
            return at;
        }
    }
    return count;
}

// `text` put on the system's clipboard
void window_clipboard_put(const GuiWindowCtx *args)
{
    (void)command_line_clipboard_text_write(&(SizeTextCtx){
        .size = cellul.len(&(CatenaFinitaCfg){.src = args->name, .cap = POOL_BYTES}), .text = args->name});
}

// The folder under the tree of the row `name`, into `value_out`, sized for PATH_MAX_LEN. That is the row itself
// where it is a folder. A file's folder is its path up to its last slash, and the tree's top where it has none. 1, or 0
// where no tree is open
int window_row_folder(const GuiWindowCtx *args)
{
    const char *const root = command_line_root();
    if (root == NULL)
    {
        return 0;
    }
    char full[PATH_MAX_LEN];
    EMBED_CALL(root_internal.full, JupyterRootCtx, .root = root, .relative = args->name, .joined = full);
    VerbaLinea folder = {args->value_out, PATH_MAX_LEN, 0ULL};
    const int is_folder = EMBED_CALL(query_path_seconds_internal.is_folder, QueryPathSecondsCtx, .path = full);
    const unsigned long long length = cellul.len(&(CatenaFinitaCfg){.src = args->name, .cap = PATH_MAX_LEN});
    const char *const slash = cellul.chr_last(&(CatenaFinitaCfg){.src = args->name, .cap = length, .byte = '/'});
    // the slash lies in the name
    mmgr_line_put_n(&folder, args->name,
                    is_folder ? length : ((slash != NULL) ? (unsigned long long)(slash - args->name) : 0ULL));
    (void)mmgr_line_finish(&folder);
    return mmgr_line_ok(&folder);
}

// The path under the tree that Cut or Copy kept, empty for none, and whether a paste moves it
char g_window_files_clipboard[PATH_MAX_LEN];
int g_window_files_clipboard_moves;

// The kept path pasted into the folder `name` of the tree, or into the folder of the file `name`. A path that moves
// is kept no more once it moves. The explorer lists again, and a notice tells why a paste failed
void window_files_pasted(const GuiWindowCtx *args)
{
    if (g_window_files_clipboard[0] == '\0')
    {
        notice_post(&(NoticesCfg){.text = command_line_message("explorer.nothing-to-paste"), .failed = 1});
        return;
    }
    const char *const root = command_line_root();
    char into[PATH_MAX_LEN];
    if (!EMBED_CALL(window_row_folder, GuiWindowCtx, .name = args->name, .value_out = into))
    {
        return;
    }
    const char *const from[1] = {g_window_files_clipboard};
    char pairs[(2u * PATH_MAX_LEN) + 64u];
    VerbaLinea out = {pairs, sizeof(pairs), 0ULL};
    char why[ERR_MSG_MAX_LEN];
    VerbaLinea err_msg = {why, sizeof(why), 0ULL};
    if (!EMBED_CALL(files_paste, FilesPasteCfg, .root = root, .into = into, .from = from, .count = 1u,
                    .moving = g_window_files_clipboard_moves, .out = &out, .err_msg = &err_msg))
    {
        notice_post(&(NoticesCfg){
            .text = (mmgr_line_finish(&err_msg) != 0ULL) ? why : command_line_message("window-notice.paste-failed"),
            .failed = 1});
        return;
    }
    g_window_files_clipboard[0] = g_window_files_clipboard_moves ? '\0' : g_window_files_clipboard[0];
    cli_files_explorer_refresh();
    args->window->pending = 1;
}

// the file under the tree that Select for Compare kept, empty for none
char g_window_files_compared[PATH_MAX_LEN];

// The diff view opened over the editor with the file `value` on the left and the file `name` on the right, both under
// the tree. A notice tells why it did not open
void window_files_compared(const GuiWindowCtx *args)
{
    if ((args->value == NULL) || (args->value[0] == '\0'))
    {
        notice_post(&(NoticesCfg){.text = command_line_message("explorer.compare-not-selected"), .failed = 1});
        return;
    }
    char why[ERR_MSG_MAX_LEN];
    VerbaLinea err_msg = {why, sizeof(why), 0ULL};
    if (EMBED_CALL(cli_diff_view_source_err_msg.open, CliDiffViewSourceErrMsgCfg, .root = command_line_root(),
                   .source = CLI_DIFF_VIEW_FILES, .path = args->value, .other_path = args->name, .err_msg = &err_msg))
    {
        EMBED_CALL(window_work.open, WorkCfg, .work = &g_window_work, .table = &gui_diffview_table,
                   .frame = &args->window->frame);
        args->window->pending = 1;
        return;
    }
    notice_post(&(NoticesCfg){
        .text = (mmgr_line_finish(&err_msg) != 0ULL) ? why : command_line_message("window-notice.compare-failed"),
        .failed = 1});
}
