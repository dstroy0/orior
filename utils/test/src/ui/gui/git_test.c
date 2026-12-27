// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// git_test.c: the check of the Git pane on a repository with two commits.
//
// The pane lists the branch's row with a count of the commits, then a row for each commit, the newest first. Each
// commit row shows its subject, its day, the name of the branch at HEAD and its strokes. A press on a commit row opens
// the files that the commit changed, with their states and folders, and a second press closes them. Typed text waits,
// then the pane searches the history and lists what the query finds. The authors setting shows the author of each
// commit, and the search finds commits by author.
//
// The table of the pane is the field under the head. A press on the field takes the keys, typed text then goes to the
// field, and Escape lets the keys go. The branch's row is taller than a commit row. A press on a file row opens the
// file.
#include "../../../../../includes/program/command_line/commands.h"
#include "../../../../../includes/text/text.h"
#include "../../../../../includes/window/block.h"
#include "../../../../../ui/cli/src/code/git.h"
#include "../../../../../ui/cli/src/command_line/pane_commands.h"
#include "../../../../../ui/gui/src/git.h"
#include "../cli/cli_check.h"

// the command `name` that the pane hands to the window, run by the CLI in the tree at `context`
static int command_ran(void *context, const char *name, const char *const *words, unsigned int count)
{
    int ran = 0;
    return cli_pane_commands_command(
               &(CliViewCommandsCfg){.name = name, .words = words, .count = count, .root = context, .ran_out = &ran}) &&
           ran;
}

// The call reads the row `at` of the part's own rows. It copies the label, the command and the args into `text`, at
// LABEL_MAX_LEN, LABEL_MAX_LEN and PATH_MAX_LEN, and points the three into it. It gives 1, or 0 past the
// rows
static int own_row(unsigned int at, CommandLineItem *item, char *text)
{
    if (!menus_own_read(&(MenusCfg){.at = at, .item = item}))
    {
        return 0;
    }
    char *const label = text;
    char *const command = text + LABEL_MAX_LEN;
    char *const args = command + LABEL_MAX_LEN;
    VerbaLinea label_line = {label, LABEL_MAX_LEN, 0ULL};
    mmgr_line_put(&label_line, (item->label != EMBED_NULL) ? item->label : "");
    (void)mmgr_line_finish(&label_line);
    VerbaLinea command_line = {command, LABEL_MAX_LEN, 0ULL};
    mmgr_line_put(&command_line, (item->command != EMBED_NULL) ? item->command : "");
    (void)mmgr_line_finish(&command_line);
    VerbaLinea args_line = {args, PATH_MAX_LEN, 0ULL};
    mmgr_line_put(&args_line, (item->args != EMBED_NULL) ? item->args : "");
    (void)mmgr_line_finish(&args_line);
    item->label = label;
    item->command = command;
    item->args = args;
    return 1;
}
#define OWN_ROW_TEXT (2u * LABEL_MAX_LEN + PATH_MAX_LEN)

static char s_root[PATH_MAX_LEN];

// the file `relative` of the tree written with `text`, its folder put in place first
static void file_written(const char *relative, const char *text)
{
    char path[PATH_MAX_LEN];
    EMBED_CALL(root_internal.full, JupyterRootCtx, .root = s_root, .relative = relative, .joined = path);
    // the place past the path's last slash, 0 where it has none
    const unsigned long long past_slash =
        EMBED_CALL(text_at_size_classes.back_any, TextAtSizeClassesCfg, .text = path,
                   .at = cellul.len(&(CatenaFinitaCfg){.src = path, .cap = EMBED_SIZEOF(path)}), .set = "/");
    if (past_slash != 0ULL)
    {
        path[past_slash - 1ULL] = '\0';
        (void)EMBED_CALL(query_folder_context_internal.folder_init, QueryFolderContextCtx, .folder = path);
        path[past_slash - 1ULL] = '/';
    }
    cli_check(EMBED_CALL(query_path_bytes_size_internal.file_write, QueryPathBytesSizeCtx, .path = path, .bytes = text,
                         .size = cellul.len(&(CatenaFinitaCfg){.src = text, .cap = POOL_BYTES})),
              relative);
}

// every file of the tree committed as `message`, the committer set to the check's own and the commit unsigned
static void committed(const char *message)
{
    char out_text[4096];
    char why[ERR_MSG_MAX_LEN];
    VerbaLinea out = {out_text, EMBED_SIZEOF(out_text), 0ULL};
    VerbaLinea err_msg = {why, EMBED_SIZEOF(why), 0ULL};
    const char *const added[7] = {"-c", "user.name=Check", "-c", "user.email=check@orior.test", "add", "-A", "."};
    cli_check(EMBED_CALL(cli_git_root_out_count_err_msg.run, CliGitRootOutCountErrMsgCfg, .root = s_root, .out = &out,
                         .count = 7u, .err_msg = &err_msg, .request = added),
              "the files are added");
    out.at = 0ULL;
    const char *const commit[10] = {"-c",     "user.name=Check",
                                    "-c",     "user.email=check@orior.test",
                                    "-c",     "commit.gpgsign=false",
                                    "commit", "-q",
                                    "-m",     message};
    cli_check(EMBED_CALL(cli_git_root_out_count_err_msg.run, CliGitRootOutCountErrMsgCfg, .root = s_root, .out = &out,
                         .count = 10u, .err_msg = &err_msg, .request = commit),
              message);
}

// the row `at`, into `row`: whether it is of `type` with the text `text`
static int row_is(unsigned int at, unsigned int type, const char *text, CliGitLogRow *row)
{
    if (!EMBED_CALL(cli_git_log.row, CliGitLogCfg, .at = at, .row = row) || (row->type != type))
    {
        return 0;
    }
    return (row->text_length == cellul.len(&(CatenaFinitaCfg){.src = text, .cap = POOL_BYTES})) &&
           (memor.cmp(&(MemoriaCfg){.src = row->text, .other = text, .bytes = row->text_length}) == 0);
}

// whether the row's second text reads `text`
static int second_is(const CliGitLogRow *row, const char *text)
{
    return (row->second_length == cellul.len(&(CatenaFinitaCfg){.src = text, .cap = POOL_BYTES})) &&
           (memor.cmp(&(MemoriaCfg){.src = row->second, .other = text, .bytes = row->second_length}) == 0);
}

// the steps of the pane at `now_ms` run until one puts a read of a worker in place, for 20 seconds at most
static int step_placed(const char *root, unsigned long long now_ms)
{
    const unsigned long long until = clock_milliseconds() + 20000ULL;
    int placed = 0;
    while (!placed && (clock_milliseconds() < until))
    {
        placed = EMBED_CALL(cli_git_log.step, CliGitLogCfg, .root = root, .now_ms = now_ms, .on = 1);
        EMBED_CALL(query_milliseconds_internal.pause, QueryMillisecondsCtx, .milliseconds = 1u);
    }
    return placed;
}

int program_main(int word_count, char **words)
{
    (void)word_count;
    (void)words;
    (void)pool_made(POOL_BYTES);
    cli_check(EMBED_CALL(window_block_size.init, BlockSizeCfg, .pages = window_block_pages(),
                         .width = CLI_CHECK_MONITOR_WIDTH, .height = CLI_CHECK_MONITOR_HEIGHT),
              "the block is reserved for the monitor");
    char error_text[1024];
    VerbaLinea why = {error_text, EMBED_SIZEOF(error_text), 0ULL};
    if (!EMBED_CALL(window_glyphs.init, GlyphsCfg, .faces = window_glyph_faces(), .err_msg = &why))
    {
        (void)mmgr_line_finish(&why);
        cli_check(0, error_text);
        return cli_on_check();
    }
    const Palette *const palette = EMBED_CALL(palette_scheme.palette, PaletteCfg, .scheme = SCHEME_DARK);
    WindowFrame frame = {0};
    EMBED_CALL(frame_scale.layout, FrameScaleCfg, .frame = &frame, .width = 1440u, .height = 920u, .scale = 100);
    EMBED_CALL(frame_displayed.side, FrameDisplayedCfg, .frame = &frame, .displayed = 1);

    cli_check_folder("git_tree", s_root);
    char out_text[4096];
    VerbaLinea out = {out_text, EMBED_SIZEOF(out_text), 0ULL};
    cli_check(EMBED_CALL(cli_git_out.init, CliGitOutCfg, .folder_read = s_root, .out = &out, .err_msg = &why),
              "the tree is a repository");
    file_written("a.txt", "one\n");
    file_written("sub/b.txt", "two\n");
    committed("first commit");
    file_written("a.txt", "one two\n");
    committed("second commit");
    char branch[NAME_MAX_LEN];
    cli_check(EMBED_CALL(cli_git_table.branch, CliGitCfg, .root = s_root, .name = branch), "the tree is on a branch");

    const GuiPaneTable *const table = gui_git_pane_table();
    cli_check(EMBED_CALL(gui_pane.table_of, GuiPaneCfg, .tool = "git") == table, "the Git tool has the table");
    EMBED_CALL(cli_git_log.begin, CliGitLogCfg, .woken = EMBED_NULL, .entries = EMBED_NULL);
    cli_check(EMBED_CALL(cli_git_log.rows, CliGitLogCfg, .at = 0u) == 0u, "nothing is listed before the pane shows");
    cli_check(!EMBED_CALL(cli_git_log.authors, CliGitLogCfg, .at = 0u), "authors are off until turned on");
    EMBED_CALL(gui_pane.read, GuiPaneCfg, .table = table, .event = GUI_PANE_DISPLAYED, .root = s_root);
    cli_check(step_placed(s_root, 1ULL), "a worker reads the graph as the pane shows");
    cli_check(EMBED_CALL(cli_git_log.rows, CliGitLogCfg, .at = 0u) == 3u,
              "the pane displayed lists the branch's row and a row a commit");
    CliGitLogRow row;
    cli_check(row_is(0u, CLI_GIT_LOG_ROW_BRANCH, branch, &row) && second_is(&row, "2 commits displayed"),
              "the branch's row carries the branch's name and the commits counted");
    cli_check(row_is(1u, CLI_GIT_LOG_ROW_COMMIT, "second commit", &row) && !row.open && !row.merge &&
                  (row.lane_at == 0u) && (row.across == 1u) && (row.second_length == 0ULL) && (row.refs >= 1u),
              "the newest commit is first in the first column, closed, with no author displayed and a name at it");
    cli_check((cellul.len(&(CatenaFinitaCfg){.src = row.day, .cap = CLI_GIT_LOG_DAY}) == CLI_GIT_LOG_DAY - 1u) &&
                  (row.day[4] == '-') && (row.day[7] == '-') && (row.day[0] == '2'),
              "the commit's day reads as a year, a month and a day");
    cli_check((row.strokes == 1u) && (row.stroke[0][0] == 0u) && (row.stroke[0][1] == 0u) && (row.stroke[0][2] == 1u),
              "the newest commit's one stroke runs down its column from the middle to its parent");
    CliGitLogRef ref;
    cli_check(EMBED_CALL(cli_git_log.ref, CliGitLogCfg, .at = 1u, .which = 0u, .ref = &ref) && ref.head && !ref.tag &&
                  (ref.length == cellul.len(&(CatenaFinitaCfg){.src = branch, .cap = EMBED_SIZEOF(branch)})) &&
                  (memor.cmp(&(MemoriaCfg){.src = ref.name, .other = branch, .bytes = ref.length}) == 0),
              "the branch's name is at the newest commit with HEAD");
    cli_check(!EMBED_CALL(cli_git_log.ref, CliGitLogCfg, .at = 1u, .which = row.refs, .ref = &ref),
              "no name is past the commit's last");
    cli_check(row_is(2u, CLI_GIT_LOG_ROW_COMMIT, "first commit", &row) && (row.refs == 0u) && (row.strokes == 1u) &&
                  (row.stroke[0][2] == 0u),
              "the first commit is last, with no name and the stroke from its child ending at its dot");
    cli_check(!EMBED_CALL(cli_git_log.row, CliGitLogCfg, .at = 3u, .row = &row), "no row is past the last");

    EMBED_CALL(cli_git_log.toggle, CliGitLogCfg, .at = 1u, .root = s_root);
    cli_check((EMBED_CALL(cli_git_log.rows, CliGitLogCfg, .at = 0u) == 4u) &&
                  row_is(1u, CLI_GIT_LOG_ROW_COMMIT, "second commit", &row) && row.open,
              "the newest commit opened lists the one file it changed under it");
    cli_check(row_is(2u, CLI_GIT_LOG_ROW_FILE, "a.txt", &row) && (row.state == 'M') && (row.second_length == 0ULL) &&
                  cellul.eq(&(CatenaFinitaCfg){.src = row.path, .cap = POOL_BYTES, .other = "a.txt", .other_cap = 6u}),
              "the file changed carries its name, state and path, in no folder");
    EMBED_CALL(cli_git_log.toggle, CliGitLogCfg, .at = 3u, .root = s_root);
    cli_check(EMBED_CALL(cli_git_log.rows, CliGitLogCfg, .at = 0u) == 6u,
              "the first commit opened lists the two files it added");
    cli_check(row_is(4u, CLI_GIT_LOG_ROW_FILE, "a.txt", &row) && (row.state == 'A'),
              "the first file added carries its state");
    cli_check(
        row_is(5u, CLI_GIT_LOG_ROW_FILE, "b.txt", &row) && (row.state == 'A') && (row.second_length == 3ULL) &&
            cellul.eq(&(CatenaFinitaCfg){.src = row.path, .cap = POOL_BYTES, .other = "sub/b.txt", .other_cap = 10u}),
        "the deeper file added carries its folder");
    EMBED_CALL(cli_git_log.toggle, CliGitLogCfg, .at = 1u, .root = s_root);
    cli_check((EMBED_CALL(cli_git_log.rows, CliGitLogCfg, .at = 0u) == 5u) &&
                  row_is(2u, CLI_GIT_LOG_ROW_COMMIT, "first commit", &row) && row.open,
              "the newest commit closed hides its file, the first commit's files located");

    cli_check(EMBED_CALL(cli_git_log.deadline_ms, CliGitLogCfg, .at = 0u) == 0ULL, "no change waits before typing");
    EMBED_CALL(cli_git_log.type, CliGitLogCfg, .text = "second", .size = 6ULL, .now_ms = 1000ULL);
    char query[CLI_GIT_LOG_QUERY_MAX];
    const unsigned long long length = EMBED_CALL(cli_git_log.query, CliGitLogCfg, .text_out = query);
    cli_check(cellul.eq(&(CatenaFinitaCfg){.src = query, .cap = POOL_BYTES, .other = "second", .other_cap = 7u}) &&
                  (length == 6ULL),
              "the text typed is the query");
    cli_check(EMBED_CALL(cli_git_log.deadline_ms, CliGitLogCfg, .at = 0u) == 1000ULL + CLI_GIT_LOG_REST_MS,
              "the search waits the rest after the typing");
    cli_check(!EMBED_CALL(cli_git_log.step, CliGitLogCfg, .root = s_root, .now_ms = 1100ULL, .on = 1),
              "a step inside the rest reads nothing");
    cli_check(!EMBED_CALL(cli_git_log.step, CliGitLogCfg, .root = s_root, .now_ms = 1300ULL, .on = 0),
              "a step while the pane is out of sight reads nothing");
    cli_check(step_placed(s_root, 1300ULL), "the step at the rest's end searches the history");
    cli_check((EMBED_CALL(cli_git_log.rows, CliGitLogCfg, .at = 0u) == 2u) &&
                  row_is(0u, CLI_GIT_LOG_ROW_BRANCH, branch, &row) && second_is(&row, "1 commit found") &&
                  row_is(1u, CLI_GIT_LOG_ROW_COMMIT, "second commit", &row),
              "the query finds the one commit whose subject contains it, counted as found");
    for (unsigned int erased = 0u; erased < 6u; erased += 1u)
    {
        cli_check(EMBED_CALL(cli_git_log.key, CliGitLogCfg, .name = "Backspace", .now_ms = 2000ULL),
                  "Backspace erases a character");
    }
    cli_check(EMBED_CALL(cli_git_log.key, CliGitLogCfg, .name = "Enter", .now_ms = 2000ULL) &&
                  step_placed(s_root, 2000ULL) && (EMBED_CALL(cli_git_log.rows, CliGitLogCfg, .at = 0u) == 5u),
              "the query erased and Enter pressed lists the graph again without the rest, the first commit's files "
              "located");
    cli_check(!EMBED_CALL(cli_git_log.key, CliGitLogCfg, .name = "Tab", .now_ms = 2000ULL),
              "another key goes elsewhere");

    EMBED_CALL(cli_git_log.authors_set, CliGitLogCfg, .on = 1, .now_ms = 3000ULL);
    cli_check(EMBED_CALL(cli_git_log.authors, CliGitLogCfg, .at = 0u) && step_placed(s_root, 3000ULL) &&
                  row_is(1u, CLI_GIT_LOG_ROW_COMMIT, "second commit", &row) && second_is(&row, "Check"),
              "authors turned on reads the graph again and shows each commit's author");
    EMBED_CALL(cli_git_log.type, CliGitLogCfg, .text = "check", .size = 5ULL, .now_ms = 4000ULL);
    cli_check(step_placed(s_root, 4000ULL + CLI_GIT_LOG_REST_MS) &&
                  (EMBED_CALL(cli_git_log.rows, CliGitLogCfg, .at = 0u) == 5u) &&
                  row_is(0u, CLI_GIT_LOG_ROW_BRANCH, branch, &row) && second_is(&row, "2 commits found"),
              "a query searches the authors while they show");
    EMBED_CALL(cli_git_log.key, CliGitLogCfg, .name = "Backspace", .now_ms = 5000ULL);
    for (unsigned int erased = 0u; erased < 4u; erased += 1u)
    {
        EMBED_CALL(cli_git_log.key, CliGitLogCfg, .name = "Backspace", .now_ms = 5000ULL);
    }
    EMBED_CALL(cli_git_log.authors_set, CliGitLogCfg, .on = 0, .now_ms = 5000ULL);
    cli_check(step_placed(s_root, 5000ULL) && row_is(1u, CLI_GIT_LOG_ROW_COMMIT, "second commit", &row) &&
                  (row.second_length == 0ULL),
              "authors turned off hides the authors");
    EMBED_CALL(cli_git_log.stale, CliGitLogCfg, .at = 0u);
    cli_check(step_placed(s_root, 5001ULL) &&
                  !EMBED_CALL(cli_git_log.step, CliGitLogCfg, .root = s_root, .now_ms = 5002ULL, .on = 1),
              "the graph marked stale is read again once");
    unsigned int repos = 0u;
    cli_check((EMBED_CALL(cli_git_log.repo, CliGitLogCfg, .count_out = &repos) != EMBED_NULL) && (repos == 1u),
              "the tree has one repository");

    const GuiPane *const pane = EMBED_CALL(gui_pane_record.state, GuiPaneCfg, .pane_number = 1u);
    EMBED_CALL(gui_pane.init, GuiPaneCfg, .pane_number = 1u);
    Raster raster;
    cli_check(EMBED_CALL(block_raster.init, BlockRasterCfg, .raster = &raster, .width = 1440u, .height = 920u),
              "the raster is taken");
    const int rows_top = EMBED_CALL(gui_pane.rows_top, GuiPaneCfg, .table = table, .frame = &frame);
    cli_check(rows_top == frame.side.y + GUI_PANE_SIDE_HEAD + GUI_PANE_LINE + GUI_PANE_HEAD + GUI_PANE_BOX,
              "the rows are under the pane's head and the field, no repository choice for one repository");
    const int field_y = frame.side.y + GUI_PANE_SIDE_HEAD + GUI_PANE_LINE + GUI_PANE_HEAD + (GUI_PANE_BOX / 2);
    cli_check(EMBED_CALL(gui_pane.head_hit, GuiPaneCfg, .table = table, .pane_number = 1u, .frame = &frame,
                         .x = frame.side.x + TREE_ROW_PAD + 20, .y = field_y) == CLI_GIT_LOG_FIELD,
              "a press in the field lands on it");
    EMBED_CALL(gui_pane.action, GuiPaneCfg, .table = table, .pane_number = 1u, .which = CLI_GIT_LOG_FIELD,
               .root = s_root);
    cli_check(pane->keys, "the field pressed takes the keys");
    cli_check(command_ran(s_root, "repository-picker", EMBED_NULL, 0u) &&
                  (EMBED_CALL(cli_git_log.repo, CliGitLogCfg, .count_out = &repos) != EMBED_NULL) && (repos == 1u) &&
                  !command_ran(s_root, "save", EMBED_NULL, 0u),
              "Repository Picker runs by its ID and keeps the one repository, and no other ID is a command of a pane");
    cli_check(EMBED_CALL(gui_pane.text, GuiPaneCfg, .table = table, .pane_number = 1u, .text = "first", .length = 5ULL,
                         .root = s_root) &&
                  (EMBED_CALL(cli_git_log.query, CliGitLogCfg, .text_out = query) == 5ULL) &&
                  cellul.eq(&(CatenaFinitaCfg){.src = query, .cap = POOL_BYTES, .other = "first", .other_cap = 6u}),
              "text typed while the field has the keys reaches the query");
    cli_check(
        EMBED_CALL(gui_pane.key, GuiPaneCfg, .table = table, .pane_number = 1u, .name = "Escape", .root = s_root) &&
            !pane->keys,
        "Escape lets the keys go");
    cli_check(!EMBED_CALL(gui_pane.text, GuiPaneCfg, .table = table, .pane_number = 1u, .text = "x", .length = 1ULL,
                          .root = s_root),
              "text typed without the keys goes elsewhere");
    // the menus: a commit's rows open or close its files and copy its id and message, a file's row copies its path
    cli_check(row_is(1u, CLI_GIT_LOG_ROW_COMMIT, "second commit", &row) && !row.open, "the newest commit is closed");
    char id[NAME_MAX_LEN];
    VerbaLinea id_line = {id, EMBED_SIZEOF(id), 0ULL};
    mmgr_line_put(&id_line, row.id);
    (void)mmgr_line_finish(&id_line);
    CommandLineItem own_first;
    CommandLineItem own_second;
    CommandLineItem own_third;
    CommandLineItem own_fourth;
    char own_first_text[OWN_ROW_TEXT];
    char own_second_text[OWN_ROW_TEXT];
    char own_third_text[OWN_ROW_TEXT];
    char own_fourth_text[OWN_ROW_TEXT];
    cli_check(
        EMBED_CALL(gui_pane.menu, GuiPaneCfg, .table = table, .row = 1u, .root = s_root) && (menus_own_count() == 4u) &&
            own_row(0u, &own_first, own_first_text) && own_row(1u, &own_second, own_second_text) &&
            cellul.eq(&(CatenaFinitaCfg){
                .src = own_first.label, .cap = POOL_BYTES, .other = "Show Files", .other_cap = 11u}) &&
            cellul.eq(&(CatenaFinitaCfg){
                .src = own_first.command, .cap = POOL_BYTES, .other = "commit-files", .other_cap = 13u}) &&
            cellul.eq(&(CatenaFinitaCfg){
                .src = own_first.args, .cap = POOL_BYTES, .other = id, .other_cap = EMBED_SIZEOF(id)}) &&
            own_second.line && own_row(2u, &own_third, own_third_text) && own_row(3u, &own_fourth, own_fourth_text) &&
            cellul.eq(&(CatenaFinitaCfg){
                .src = own_third.command, .cap = POOL_BYTES, .other = "commit-copy-id", .other_cap = 15u}) &&
            cellul.eq(&(CatenaFinitaCfg){
                .src = own_fourth.command, .cap = POOL_BYTES, .other = "commit-copy-message", .other_cap = 20u}),
        "a closed commit's menu opens its files and copies its id and message");
    cli_check(EMBED_CALL(cli_git_log.toggle_id, CliGitLogCfg, .name = id, .root = s_root) &&
                  row_is(1u, CLI_GIT_LOG_ROW_COMMIT, "second commit", &row) && row.open &&
                  EMBED_CALL(gui_pane.menu, GuiPaneCfg, .table = table, .row = 1u, .root = s_root) &&
                  own_row(0u, &own_first, own_first_text) &&
                  cellul.eq(&(CatenaFinitaCfg){
                      .src = own_first.label, .cap = POOL_BYTES, .other = "Hide Files", .other_cap = 11u}),
              "the commit opened by its id has its menu close its files");
    cli_check(!EMBED_CALL(cli_git_log.toggle_id, CliGitLogCfg, .name = "0000000", .root = s_root),
              "an id the graph has not opens nothing");
    // the file's menu ends with Copy Path; with the catalog read, Compare with Current and Show Changes and a line come
    // before it
    cli_check(
        EMBED_CALL(gui_pane.menu, GuiPaneCfg, .table = table, .row = 2u, .root = s_root) &&
            ((menus_own_count() == 1u) || (menus_own_count() == 4u)) &&
            own_row(menus_own_count() - 1u, &own_first, own_first_text) &&
            cellul.eq(&(CatenaFinitaCfg){
                .src = own_first.command, .cap = POOL_BYTES, .other = "file-copy-path", .other_cap = 15u}) &&
            cellul.eq(&(CatenaFinitaCfg){.src = own_first.args, .cap = POOL_BYTES, .other = "a.txt", .other_cap = 6u}),
        "a file's menu copies its path");
    cli_check((menus_own_count() == 1u) ||
                  (own_row(0u, &own_first, own_first_text) &&
                   cellul.eq(&(CatenaFinitaCfg){
                       .src = own_first.command, .cap = POOL_BYTES, .other = "commit-compare", .other_cap = 15u})),
              "a file's menu compares the file in its commit with the file as it is");
    cli_check(!EMBED_CALL(gui_pane.menu, GuiPaneCfg, .table = table, .row = 0u, .root = s_root),
              "the branch's row has no menu");
    char message_text[1024];
    VerbaLinea message = {message_text, EMBED_SIZEOF(message_text), 0ULL};
    cli_check(
        EMBED_CALL(cli_git_log.message, CliGitLogCfg, .name = id, .out = &message, .root = s_root) &&
            mmgr_line_finish(&message) &&
            cellul.starts(&(CatenaFinitaCfg){
                .src = message_text, .cap = EMBED_SIZEOF(message_text), .other = "second commit", .other_cap = 14u}),
        "the commit's message is read by its id");
    EMBED_CALL(cli_git_log.toggle, CliGitLogCfg, .at = 1u, .root = s_root);
    const Rect first =
        EMBED_CALL(gui_pane.row_rect, GuiPaneCfg, .table = table, .frame = &frame, .pane_number = 1u, .row = 0u);
    const Rect second =
        EMBED_CALL(gui_pane.row_rect, GuiPaneCfg, .table = table, .frame = &frame, .pane_number = 1u, .row = 1u);
    cli_check((first.height == GUI_GIT_BRANCH_ROW) && (second.height == TREE_ROW_HEIGHT) &&
                  (second.y == first.y + first.height),
              "the branch's row is taller than a commit's, which is under it");
    cli_check(EMBED_CALL(gui_pane.move, GuiPaneCfg, .table = table, .pane_number = 1u, .frame = &frame,
                         .x = second.x + 20, .y = second.y + 3) &&
                  (pane->pointed == 1),
              "the pointer on the commit's row marks it");
    EMBED_CALL(gui_pane.draw, GuiPaneCfg, .table = table, .pane_number = 1u, .frame = &frame, .raster = &raster,
               .palette = palette, .title = "Git", .tree = "");
    const Color on_first = raster.pixels[((unsigned int)(first.y + 2) * raster.width) + (unsigned int)first.x + 2u];
    const Color on_second = raster.pixels[((unsigned int)(second.y + 2) * raster.width) + (unsigned int)second.x + 2u];
    cli_check(on_first != on_second, "the row pointed is drawn on a ground of its own");
    GuiPaneOpen open = {EMBED_NULL, {0ULL, 0ULL}, 0};
    cli_check(!EMBED_CALL(gui_pane.press, GuiPaneCfg, .table = table, .row = 2u, .open_out = &open, .root = s_root) &&
                  (EMBED_CALL(cli_git_log.rows, CliGitLogCfg, .at = 0u) == 3u),
              "the first commit's row pressed closes its files and opens no file");
    cli_check(
        !EMBED_CALL(gui_pane.press, GuiPaneCfg, .table = table, .row = 1u, .open_out = &open, .root = s_root) &&
            EMBED_CALL(gui_pane.press, GuiPaneCfg, .table = table, .row = 2u, .open_out = &open, .root = s_root) &&
            cellul.eq(&(CatenaFinitaCfg){.src = open.path, .cap = POOL_BYTES, .other = "a.txt", .other_cap = 6u}) &&
            !open.placed,
        "the newest commit's row pressed opens its file's row, which pressed opens the file");
    cli_check(!EMBED_CALL(gui_pane.press, GuiPaneCfg, .table = table, .row = 0u, .open_out = &open, .root = s_root),
              "the branch's row pressed opens nothing");

    EMBED_CALL(gui_pane.read, GuiPaneCfg, .table = table, .event = GUI_PANE_DISPLAYED, .root = EMBED_NULL);
    cli_check(EMBED_CALL(cli_git_log.rows, CliGitLogCfg, .at = 0u) == 0u, "no tree leaves no rows");

    raster.pixels = EMBED_NULL;
    raster.width = 0u;
    raster.height = 0u;
    EMBED_CALL(window_glyphs.free, GlyphsCfg);
    EMBED_CALL(window_block_size.free, BlockSizeCfg);
    return cli_on_check();
}
