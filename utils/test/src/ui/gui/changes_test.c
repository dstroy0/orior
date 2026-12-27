// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// changes_test.c: the check of the Changes pane. A repository has two files that git does not track yet. Each is a
// row, and the deeper one has its folder.
//
// The table of the pane draws the rows under the title of the Commit group. The row under the pointer has a ground of
// its own, and a press on a row opens its file. The table reads again as the pane comes on display and at a save, and
// not at a change of the view.
//
// The next commit takes the files whose boxes are lit. The bar pushes, pulls and rolls back against a remote of the
// check. Its tools and the box for all files are under the pointer. With no tree there are no rows
#include "../../../../../includes/program/command_line/commands.h"
#include "../../../../../includes/window/block.h"
#include "../../../../../ui/cli/src/code/git.h"
#include "../../../../../ui/cli/src/command_line/pane_commands.h"
#include "../../../../../ui/gui/src/changes.h"
#include "../cli/cli_check.h"

// The row `at` of the part's own rows, with the three pointers of `item` into `text`. `text` has room for the label,
// the command and the words, LABEL_MAX_LEN, LABEL_MAX_LEN and PATH_MAX_LEN. 1, or 0 past the rows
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

// the row whose name is `name`, into `row`: 1, or 0 where none is
static int row_with_name(const char *name, CliChangedRow *row)
{
    for (unsigned int at = 0u; EMBED_CALL(cli_changes.row, CliGitChangesCfg, .at = at, .row = row); at += 1u)
    {
        if ((row->type == CLI_CHANGES_ROW_FILE) &&
            cellul.eq(&(CatenaFinitaCfg){.src = name, .cap = POOL_BYTES, .other = row->name, .other_cap = POOL_BYTES}))
        {
            return 1;
        }
    }
    return 0;
}

// the row of the file `name`, past the last where none is
static unsigned int row_of(const char *name)
{
    unsigned int at = 0u;
    for (CliChangedRow each;
         EMBED_CALL(cli_changes.row, CliGitChangesCfg, .at = at, .row = &each) &&
         ((each.type != CLI_CHANGES_ROW_FILE) ||
          !cellul.eq(&(CatenaFinitaCfg){.src = each.name, .cap = POOL_BYTES, .other = name, .other_cap = POOL_BYTES}));)
    {
        at += 1u;
    }
    return at;
}

// whether the line row `at` is `gone` and reads `text`
static int line_row_is(unsigned int at, int gone, const char *text)
{
    CliChangedRow row;
    if (!EMBED_CALL(cli_changes.row, CliGitChangesCfg, .at = at, .row = &row) || (row.type != CLI_CHANGES_ROW_LINE) ||
        (row.gone != gone) || (row.count != cellul.len(&(CatenaFinitaCfg){.src = text, .cap = POOL_BYTES})))
    {
        return 0;
    }
    for (unsigned long long unit = 0ULL; unit < row.count; unit += 1ULL)
    {
        if (row.units[unit] != (unsigned short)(unsigned char)text[unit])
        {
            return 0;
        }
    }
    return 1;
}

// the text of `relative` as the last commit has it, into `text`
static void head_read(const char *root, const char *relative, char *text, unsigned long long size)
{
    VerbaLinea out = {text, size, 0ULL};
    (void)EMBED_CALL(cli_git_root_file_stage.head_text, CliGitRootFileStageCfg, .root = root, .file = relative,
                     .out = &out);
    (void)mmgr_line_finish(&out);
}

// git run at `root` with `request`, `count` words: 1, or 0 with why as the check's failure
static int git_ran(const char *root, const char *const *request, unsigned int count, const char *why_not)
{
    char out_text[4096];
    char why[ERR_MSG_MAX_LEN];
    VerbaLinea out = {out_text, EMBED_SIZEOF(out_text), 0ULL};
    VerbaLinea err_msg = {why, EMBED_SIZEOF(why), 0ULL};
    const int ran = EMBED_CALL(cli_git_root_out_count_err_msg.run, CliGitRootOutCountErrMsgCfg, .root = root,
                               .out = &out, .count = count, .err_msg = &err_msg, .request = request);
    cli_check(ran, why_not);
    return ran;
}

// the subject of the last commit of the repository at `root` into `subject`, sized for 256 bytes
static void last_subject(const char *root, char *subject)
{
    char why[ERR_MSG_MAX_LEN];
    VerbaLinea out = {subject, 256ULL, 0ULL};
    VerbaLinea err_msg = {why, EMBED_SIZEOF(why), 0ULL};
    const char *const log[3] = {"log", "-1", "--format=%s"};
    (void)EMBED_CALL(cli_git_root_out_count_err_msg.run, CliGitRootOutCountErrMsgCfg, .root = root, .out = &out,
                     .count = 3u, .err_msg = &err_msg, .request = log);
    (void)mmgr_line_finish(&out);
    const char *const end = cellul.chr(&(CatenaFinitaCfg){.src = subject, .cap = 256ULL, .byte = '\n'});
    if (end != EMBED_NULL)
    {
        subject[end - subject] = '\0';
    }
}

// the command `name` that the pane hands to the window, run by the CLI in the tree at `context`
static int command_ran(void *context, const char *name, const char *const *words, unsigned int count)
{
    int ran = 0;
    return cli_pane_commands_command(
               &(CliViewCommandsCfg){.name = name, .words = words, .count = count, .root = context, .ran_out = &ran}) &&
           ran;
}

// the file `relative` of the tree at `root` written with `text`
static void file_written(const char *root, const char *relative, const char *text)
{
    char path[PATH_MAX_LEN];
    EMBED_CALL(root_internal.full, JupyterRootCtx, .root = root, .relative = relative, .joined = path);
    cli_check(EMBED_CALL(query_path_bytes_size_internal.file_write, QueryPathBytesSizeCtx, .path = path, .bytes = text,
                         .size = cellul.len(&(CatenaFinitaCfg){.src = text, .cap = POOL_BYTES})),
              relative);
}

// the steps of the pane run until one puts a read of a worker in place, for 20 seconds at most
static int step_placed(const char *root)
{
    const unsigned long long until = clock_milliseconds() + 20000ULL;
    int placed = 0;
    while (!placed && (clock_milliseconds() < until))
    {
        placed = EMBED_CALL(cli_changes.step, CliGitChangesCfg, .root = root, .on = 1);
        EMBED_CALL(query_milliseconds_internal.pause, QueryMillisecondsCtx, .milliseconds = 1u);
    }
    return placed;
}

// The act `which` at `now_ms` run to its end, and the changes then read again. 1 where git did it, and 0 where it did
// not begin or git refused it
static int act_done(const char *root, unsigned int which, unsigned long long now_ms)
{
    if (EMBED_CALL(cli_changes.act, CliGitChangesCfg, .root = root, .which = which, .now_ms = now_ms) !=
        CLI_CHANGES_ACT_BEGUN)
    {
        return 0;
    }
    const unsigned long long until = clock_milliseconds() + 20000ULL;
    unsigned int ended = 0u;
    int acted = CLI_CHANGES_ACTED_NONE;
    while ((acted == CLI_CHANGES_ACTED_NONE) && (clock_milliseconds() < until))
    {
        acted = EMBED_CALL(cli_changes.acted, CliGitChangesCfg, .which_out = &ended);
        EMBED_CALL(query_milliseconds_internal.pause, QueryMillisecondsCtx, .milliseconds = 1u);
    }
    EMBED_CALL(cli_changes.read, CliGitChangesCfg, .root = root);
    return (acted == CLI_CHANGES_ACTED_DONE) && (ended == which);
}

// the steps of the commands of the panes run until one tells the end of an act, and the changes then read again
static int act_told(const char *root)
{
    const unsigned long long until = clock_milliseconds() + 20000ULL;
    int told = 0;
    while (!told && (clock_milliseconds() < until))
    {
        told = cli_pane_commands_step();
        EMBED_CALL(query_milliseconds_internal.pause, QueryMillisecondsCtx, .milliseconds = 1u);
    }
    EMBED_CALL(cli_changes.read, CliGitChangesCfg, .root = root);
    return told;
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

    static char s_root[PATH_MAX_LEN];
    cli_check_folder("changes_tree", s_root);
    char out_text[1024];
    VerbaLinea out = {out_text, EMBED_SIZEOF(out_text), 0ULL};
    cli_check(EMBED_CALL(cli_git_out.init, CliGitOutCfg, .folder_read = s_root, .out = &out, .err_msg = &why),
              "a repository is in the check's folder");
    file_written(s_root, "fresh.txt", "one\n");
    char sub[PATH_MAX_LEN];
    EMBED_CALL(root_internal.full, JupyterRootCtx, .root = s_root, .relative = "sub", .joined = sub);
    (void)EMBED_CALL(query_folder_context_internal.folder_init, QueryFolderContextCtx, .folder = sub);
    file_written(s_root, "sub/deep.txt", "two\n");

    const GuiPaneTable *const table = gui_changes_pane_table();
    cli_check(EMBED_CALL(gui_pane.table_of, GuiPaneCfg, .tool = "commit") == table, "the Commit tool has the table");
    EMBED_CALL(gui_pane.read, GuiPaneCfg, .table = table, .event = GUI_PANE_VIEW, .root = s_root);
    cli_check(EMBED_CALL(cli_changes.rows, CliGitChangesCfg, .at = 0u) == 0u, "the view's change reads no changes");
    EMBED_CALL(gui_pane.read, GuiPaneCfg, .table = table, .event = GUI_PANE_DISPLAYED, .root = s_root);
    cli_check(step_placed(s_root), "a worker reads the changes as the pane shows");
    cli_check(EMBED_CALL(cli_changes.rows, CliGitChangesCfg, .at = 0u) == 2u,
              "the pane displayed reads the two files not yet tracked as rows");
    CliChangedRow fresh;
    CliChangedRow deep;
    cli_check(row_with_name("fresh.txt", &fresh) && (fresh.state == 'U') && (fresh.folder_length == 0ULL),
              "the file at the top is not yet tracked and is in no folder");
    cli_check(
        row_with_name("deep.txt", &deep) && (deep.state == 'U') && (deep.folder_length == 3ULL) &&
            cellul.starts(&(CatenaFinitaCfg){.src = deep.path, .cap = PATH_MAX_LEN, .other = "sub", .other_cap = 4u}),
        "the deeper file carries its folder");
    cli_check(!EMBED_CALL(cli_changes.row, CliGitChangesCfg, .at = 2u, .row = &fresh), "no row is past the last");

    const GuiPane *const pane = EMBED_CALL(gui_pane_record.state, GuiPaneCfg, .pane_number = 1u);
    EMBED_CALL(gui_pane.init, GuiPaneCfg, .pane_number = 1u);
    Raster raster;
    cli_check(EMBED_CALL(block_raster.init, BlockRasterCfg, .raster = &raster, .width = 1440u, .height = 920u),
              "the raster is taken");
    const Rect first =
        EMBED_CALL(gui_pane.row_rect, GuiPaneCfg, .table = table, .frame = &frame, .pane_number = 1u, .row = 0u);
    const Rect second =
        EMBED_CALL(gui_pane.row_rect, GuiPaneCfg, .table = table, .frame = &frame, .pane_number = 1u, .row = 1u);
    cli_check(EMBED_CALL(gui_pane.move, GuiPaneCfg, .table = table, .pane_number = 1u, .frame = &frame,
                         .x = first.x + 20, .y = first.y + 3) &&
                  (pane->pointed == 0),
              "the pointer on the first row marks it");
    EMBED_CALL(gui_pane.draw, GuiPaneCfg, .table = table, .pane_number = 1u, .frame = &frame, .raster = &raster,
               .palette = palette, .title = "Commit", .tree = "");
    const Color on_first = raster.pixels[((unsigned int)(first.y + 2) * raster.width) + (unsigned int)first.x + 2u];
    const Color on_second = raster.pixels[((unsigned int)(second.y + 2) * raster.width) + (unsigned int)second.x + 2u];
    cli_check(on_first != on_second, "the row pointed is drawn on a ground of its own");
    unsigned int hit_row = 0u;
    cli_check(EMBED_CALL(gui_pane.hit, GuiPaneCfg, .table = table, .pane_number = 1u, .frame = &frame,
                         .x = second.x + 20, .y = second.y + (second.height / 2), .row_pointer = &hit_row) &&
                  (hit_row == 1u),
              "a press on the second row lands on it");
    cli_check(!EMBED_CALL(gui_pane.hit, GuiPaneCfg, .table = table, .pane_number = 1u, .frame = &frame,
                          .x = second.x + 20, .y = second.y + second.height + 4, .row_pointer = &hit_row),
              "a press under the last row lands on none");
    GuiPaneOpen open = {EMBED_NULL, {0ULL, 0ULL}, 0};
    CliChangedRow pressed;
    cli_check(EMBED_CALL(cli_changes.row, CliGitChangesCfg, .at = 1u, .row = &pressed) &&
                  EMBED_CALL(gui_pane.press, GuiPaneCfg, .table = table, .row = 1u, .open_out = &open) &&
                  cellul.eq(&(CatenaFinitaCfg){
                      .src = open.path, .cap = POOL_BYTES, .other = pressed.path, .other_cap = POOL_BYTES}) &&
                  !open.placed,
              "a row pressed opens its file where the path's own place puts it");
    cli_check(!EMBED_CALL(gui_pane.wheel, GuiPaneCfg, .table = table, .pane_number = 1u, .frame = &frame, .rows = 2),
              "two rows do not scroll");
    // a state's color: changed, added or untracked, and gone each the mark's, any other the quieter text's
    const GuiPaneCfg drawing = {.palette = palette, .raster = &raster, .frame = &frame};
    cli_check(EMBED_CALL(gui_changes_file.state_color, GuiChangesFileCfg, .pane = &drawing, .state = 'M') ==
                  palette->mark[2],
              "a changed file takes the third mark's color");
    cli_check((EMBED_CALL(gui_changes_file.state_color, GuiChangesFileCfg, .pane = &drawing, .state = 'A') ==
               palette->mark[1]) &&
                  (EMBED_CALL(gui_changes_file.state_color, GuiChangesFileCfg, .pane = &drawing, .state = 'U') ==
                   palette->mark[1]),
              "an added or untracked file takes the second mark's color");
    cli_check(EMBED_CALL(gui_changes_file.state_color, GuiChangesFileCfg, .pane = &drawing, .state = 'D') ==
                  palette->mark[0],
              "a file gone takes the first mark's color");
    cli_check(EMBED_CALL(gui_changes_file.state_color, GuiChangesFileCfg, .pane = &drawing, .state = 'R') ==
                  palette->text_2,
              "any other state takes the quieter text's color");
    const float after = EMBED_CALL(gui_changes_file.file_draw, GuiChangesFileCfg, .pane = &drawing, .x = first.x,
                                   .path = "src/a.c", .name = "a.c", .name_length = 3ULL, .folder_length = 3ULL,
                                   .state = 'M', .color = palette->text, .clip = first);
    cli_check(after > (float)first.x, "a changed file drawn in a row runs past where it starts");
    CommandLineItem own_first;
    CommandLineItem own_second;
    CommandLineItem own_third;
    char own_first_text[OWN_ROW_TEXT];
    char own_second_text[OWN_ROW_TEXT];
    char own_third_text[OWN_ROW_TEXT];
    cli_check(EMBED_CALL(gui_pane.menu, GuiPaneCfg, .table = table, .row = 1u, .root = s_root) &&
                  (menus_own_count() == 3u) && own_row(0u, &own_first, own_first_text) &&
                  own_row(1u, &own_second, own_second_text) && own_row(2u, &own_third, own_third_text) &&
                  cellul.eq(&(CatenaFinitaCfg){
                      .src = own_first.label, .cap = POOL_BYTES, .other = "Open File", .other_cap = 10u}) &&
                  (own_first.needs[0] == '\0') &&
                  cellul.eq(&(CatenaFinitaCfg){
                      .src = own_first.args, .cap = POOL_BYTES, .other = pressed.path, .other_cap = POOL_BYTES}) &&
                  own_second.line &&
                  cellul.eq(&(CatenaFinitaCfg){
                      .src = own_third.command, .cap = POOL_BYTES, .other = "file-copy-path", .other_cap = 15u}),
              "a changed file's menu opens it and copies its path");
    cli_check(!EMBED_CALL(gui_pane.menu, GuiPaneCfg, .table = table, .row = 2u, .root = s_root),
              "no menu is past the last row");

    // git refuses the next commit with no message. Then the message has text, and the box of the deeper file leaves it
    // out, and the commit takes the other file
    out.at = 0ULL;
    why.at = 0ULL;
    const char *const name_set[3] = {"config", "user.name", "Check"};
    const char *const email_set[3] = {"config", "user.email", "check@orior.test"};
    cli_check(EMBED_CALL(cli_git_root_out_count_err_msg.run, CliGitRootOutCountErrMsgCfg, .root = s_root, .out = &out,
                         .count = 3u, .err_msg = &why, .request = name_set) &&
                  EMBED_CALL(cli_git_root_out_count_err_msg.run, CliGitRootOutCountErrMsgCfg, .root = s_root,
                             .out = &out, .count = 3u, .err_msg = &why, .request = email_set),
              "the repository has a committer");
    unsigned long long length = 0ULL;
    char refusal[CLI_CHANGES_REFUSAL_MAX];
    cli_check(!act_done(s_root, CLI_CHANGES_COMMIT, 0ULL) &&
                  (EMBED_CALL(cli_changes.refusal, CliGitChangesCfg, .text_out = refusal) != 0ULL) &&
                  cellul.eq(&(CatenaFinitaCfg){
                      .src = refusal, .cap = POOL_BYTES, .other = "The commit message is empty.", .other_cap = 29u}),
              "a commit with no message is refused with why");
    EMBED_CALL(cli_changes.type, CliGitChangesCfg, .text = "first", .size = 5ULL);
    char message[CLI_CHANGES_MESSAGE_MAX];
    length = EMBED_CALL(cli_changes.message, CliGitChangesCfg, .text_out = message);
    cli_check(cellul.eq(&(CatenaFinitaCfg){.src = message, .cap = POOL_BYTES, .other = "first", .other_cap = 6u}) &&
                  (length == 5ULL),
              "the text typed is the message");
    unsigned int deep_row = 0u;
    for (CliChangedRow each;
         EMBED_CALL(cli_changes.row, CliGitChangesCfg, .at = deep_row, .row = &each) &&
         !cellul.eq(&(CatenaFinitaCfg){.src = each.name, .cap = POOL_BYTES, .other = "deep.txt", .other_cap = 9u});)
    {
        deep_row += 1u;
    }
    const Rect deep_rect =
        EMBED_CALL(gui_pane.row_rect, GuiPaneCfg, .table = table, .frame = &frame, .pane_number = 1u, .row = deep_row);
    cli_check(!EMBED_CALL(gui_pane.press, GuiPaneCfg, .table = table, .frame = &frame, .pane_number = 1u,
                          .row = deep_row, .x = deep_rect.x + 10, .open_out = &open) &&
                  row_with_name("deep.txt", &deep) && !deep.taken && row_with_name("fresh.txt", &fresh) && fresh.taken,
              "a press on the deeper file's box leaves it out of the commit, the other file taken");
    // the commit through the message box's key, Ctrl+Enter, which the window names Mod+Enter
    const int keyed = table->key(&(GuiPaneCfg){.table = table,
                                               .pane_number = 1u,
                                               .root = s_root,
                                               .name = "Mod+Enter",
                                               .command_run = command_ran,
                                               .context = s_root});
    const int committed = keyed && act_told(s_root) && (EMBED_CALL(cli_changes.rows, CliGitChangesCfg, .at = 0u) == 1u);
    (void)EMBED_CALL(cli_changes.refusal, CliGitChangesCfg, .text_out = refusal);
    cli_check(committed, committed ? "Ctrl+Enter in the message box commits the file taken" : refusal);
    cli_check((EMBED_CALL(cli_changes.rows, CliGitChangesCfg, .at = 0u) == 1u) && row_with_name("deep.txt", &deep) &&
                  !deep.taken,
              "the file left out is alone in the list, left out still");
    cli_check(EMBED_CALL(cli_changes.message, CliGitChangesCfg, .text_out = message) == 0ULL,
              "the commit clears the message");
    cli_check(EMBED_CALL(cli_changes.refusal, CliGitChangesCfg, .text_out = refusal) == 0ULL,
              "a commit taken leaves no refusal");

    // The branch follows no remote until the check gives it one and pushes to it. A commit with no push is ahead, and
    // Push sends it. Commit and Push leaves nothing ahead. A commit that another clone pushed is behind, and Pull
    // brings it.
    //
    // The files taken roll back on a second press inside the window, and arm again past it. The box for all files
    // leaves out each file or takes each file
    unsigned int ahead = 9u;
    unsigned int behind = 9u;
    cli_check(!EMBED_CALL(cli_changes.sync, CliGitChangesCfg, .ahead = &ahead, .behind = &behind) && (ahead == 0u) &&
                  (behind == 0u),
              "the branch follows no remote before one is set");
    static char s_remote[PATH_MAX_LEN];
    cli_check_folder("changes_remote", s_remote);
    const char *const bare[2] = {"init", "--bare"};
    const char *const origin[4] = {"remote", "add", "origin", s_remote};
    const char *const upstream[5] = {"push", "-q", "-u", "origin", "HEAD"};
    (void)git_ran(s_remote, bare, 2u, "the remote is a bare repository");
    (void)git_ran(s_root, origin, 4u, "the tree adds the remote origin");
    (void)git_ran(s_root, upstream, 5u, "the branch is pushed to the remote and follows it");
    EMBED_CALL(cli_changes.read, CliGitChangesCfg, .root = s_root);
    cli_check(EMBED_CALL(cli_changes.sync, CliGitChangesCfg, .ahead = &ahead, .behind = &behind) && (ahead == 0u) &&
                  (behind == 0u),
              "the branch follows the remote, level with it");
    file_written(s_root, "fresh.txt", "one more\n");
    EMBED_CALL(cli_changes.read, CliGitChangesCfg, .root = s_root);
    EMBED_CALL(cli_changes.type, CliGitChangesCfg, .text = "second", .size = 6ULL);
    cli_check(act_done(s_root, CLI_CHANGES_COMMIT, 0ULL) &&
                  EMBED_CALL(cli_changes.sync, CliGitChangesCfg, .ahead = &ahead, .behind = &behind) && (ahead == 1u),
              "a commit without a push is one ahead of the remote");
    cli_check(act_done(s_root, CLI_CHANGES_PUSH, 0ULL) &&
                  EMBED_CALL(cli_changes.sync, CliGitChangesCfg, .ahead = &ahead, .behind = &behind) && (ahead == 0u),
              "Push sends the commit, the branch level again");
    char subject[256];
    last_subject(s_remote, subject);
    cli_check(cellul.eq(&(CatenaFinitaCfg){.src = subject, .cap = 256u, .other = "second", .other_cap = 7u}),
              "the remote's last commit is the one pushed");
    file_written(s_root, "fresh.txt", "one more again\n");
    EMBED_CALL(cli_changes.read, CliGitChangesCfg, .root = s_root);
    EMBED_CALL(cli_changes.type, CliGitChangesCfg, .text = "third", .size = 5ULL);
    cli_check(act_done(s_root, CLI_CHANGES_COMMIT_PUSH, 0ULL) &&
                  EMBED_CALL(cli_changes.sync, CliGitChangesCfg, .ahead = &ahead, .behind = &behind) && (ahead == 0u),
              "Commit and Push leaves nothing ahead");
    last_subject(s_remote, subject);
    cli_check(cellul.eq(&(CatenaFinitaCfg){.src = subject, .cap = 256u, .other = "third", .other_cap = 6u}),
              "the remote's last commit is the one committed and pushed");
    static char s_other[PATH_MAX_LEN];
    cli_check_folder("changes_other", s_other);
    const char *const cloned[4] = {"clone", "-q", s_remote, "."};
    const char *const added[7] = {"-c", "user.name=Check", "-c", "user.email=check@orior.test", "add", "-A", "."};
    const char *const elsewhere[10] = {
        "-c", "user.name=Check", "-c", "user.email=check@orior.test", "-c", "commit.gpgsign=false", "commit", "-q",
        "-m", "elsewhere"};
    const char *const sent[2] = {"push", "-q"};
    (void)git_ran(s_other, cloned, 4u, "the remote is cloned elsewhere");
    file_written(s_other, "fresh.txt", "from elsewhere\n");
    (void)git_ran(s_other, added, 7u, "the clone's change is added");
    (void)git_ran(s_other, elsewhere, 10u, "the clone commits");
    (void)git_ran(s_other, sent, 2u, "the clone pushes");
    const char *const fetched[2] = {"fetch", "-q"};
    (void)git_ran(s_root, fetched, 2u, "the tree fetches the remote");
    EMBED_CALL(cli_changes.read, CliGitChangesCfg, .root = s_root);
    cli_check(EMBED_CALL(cli_changes.sync, CliGitChangesCfg, .ahead = &ahead, .behind = &behind) && (behind == 1u),
              "the commit from elsewhere is one behind");
    cli_check(act_done(s_root, CLI_CHANGES_PULL, 0ULL) &&
                  EMBED_CALL(cli_changes.sync, CliGitChangesCfg, .ahead = &ahead, .behind = &behind) && (behind == 0u),
              "Pull brings the commit from elsewhere");
    last_subject(s_root, subject);
    cli_check(cellul.eq(&(CatenaFinitaCfg){.src = subject, .cap = 256u, .other = "elsewhere", .other_cap = 10u}),
              "the tree's last commit is the one pulled");

    file_written(s_root, "fresh.txt", "rolled\n");
    EMBED_CALL(cli_changes.read, CliGitChangesCfg, .root = s_root);
    cli_check((EMBED_CALL(cli_changes.rows, CliGitChangesCfg, .at = 0u) == 2u) &&
                  (EMBED_CALL(cli_changes.taken, CliGitChangesCfg, .at = 0u) == 1u),
              "the changed file is taken, the file left out before located left out");
    cli_check(!act_done(s_root, CLI_CHANGES_ROLLBACK, 1000ULL), "the first press arms the roll back");
    cli_check(act_done(s_root, CLI_CHANGES_ROLLBACK, 2000ULL), "the second press inside the window rolls back");
    EMBED_CALL(cli_changes.read, CliGitChangesCfg, .root = s_root);
    cli_check((EMBED_CALL(cli_changes.rows, CliGitChangesCfg, .at = 0u) == 1u) && row_with_name("deep.txt", &deep),
              "the file rolled back is as the last commit left it, the file left out located");
    file_written(s_root, "fresh.txt", "rolled again\n");
    EMBED_CALL(cli_changes.read, CliGitChangesCfg, .root = s_root);
    cli_check(!act_done(s_root, CLI_CHANGES_ROLLBACK, 10000ULL) && !act_done(s_root, CLI_CHANGES_ROLLBACK, 20000ULL),
              "a second press past the window arms again");
    EMBED_CALL(cli_changes.take_all, CliGitChangesCfg, .on = 0);
    cli_check((EMBED_CALL(cli_changes.taken, CliGitChangesCfg, .at = 0u) == 0u) && row_with_name("fresh.txt", &fresh) &&
                  !fresh.taken,
              "the all box off leaves every file out");
    EMBED_CALL(cli_changes.take_all, CliGitChangesCfg, .on = 1);
    cli_check((EMBED_CALL(cli_changes.taken, CliGitChangesCfg, .at = 0u) == 2u) && row_with_name("deep.txt", &deep) &&
                  deep.taken,
              "the all box on takes every file");
    act_done(s_root, CLI_CHANGES_ROLLBACK, 30000ULL);
    cli_check(act_done(s_root, CLI_CHANGES_ROLLBACK, 31000ULL),
              "the roll back of a file the last commit does not contain goes through");
    const unsigned long long refused = EMBED_CALL(cli_changes.refusal, CliGitChangesCfg, .text_out = refusal);
    cli_check((cellul.len(&(CatenaFinitaCfg){.src = refusal, .cap = POOL_BYTES}) == refused) && (refused != 0ULL),
              "the file the last commit does not contain is refused with why");

    // The changes of a file open under its row. A line that changed and a new line are one change of three lines. With
    // the new line left out, the commit takes the file in part and the other file whole, and that change stays alone.
    //
    // A press on the arrow closes the changes. A press on the row of a change opens the file at its first line
    file_written(s_root, "fresh.txt", "changed\nput in\n");
    EMBED_CALL(cli_changes.read, CliGitChangesCfg, .root = s_root);
    const unsigned int fresh_row = row_of("fresh.txt");
    cli_check(row_with_name("fresh.txt", &fresh) && fresh.opens && !fresh.open && row_with_name("deep.txt", &deep) &&
                  deep.opens,
              "a changed file's changes can open, and are not yet");
    cli_check(EMBED_CALL(cli_changes.open, CliGitChangesCfg, .root = s_root, .at = fresh_row) &&
                  (EMBED_CALL(cli_changes.rows, CliGitChangesCfg, .at = 0u) == 6u) &&
                  (EMBED_CALL(cli_changes.files, CliGitChangesCfg, .at = 0u) == 2u) &&
                  row_with_name("fresh.txt", &fresh) && fresh.open,
              "the file's changes open under its row, one change and its three lines");
    CliChangedRow hunk;
    cli_check(EMBED_CALL(cli_changes.row, CliGitChangesCfg, .at = fresh_row + 1u, .row = &hunk) &&
                  (hunk.type == CLI_CHANGES_ROW_HUNK) && (hunk.from == 0u) && (hunk.to == 2u) && hunk.taken &&
                  !hunk.part,
              "the change covers the newer text's first two lines, taken whole");
    cli_check(line_row_is(fresh_row + 2u, 1, "from elsewhere") && line_row_is(fresh_row + 3u, 0, "changed") &&
                  line_row_is(fresh_row + 4u, 0, "put in"),
              "the lines are in order: the line taken out, then the two put in");
    EMBED_CALL(cli_changes.toggle, CliGitChangesCfg, .at = fresh_row + 4u);
    CliChangedRow line;
    cli_check(EMBED_CALL(cli_changes.row, CliGitChangesCfg, .at = fresh_row + 4u, .row = &line) && !line.taken &&
                  EMBED_CALL(cli_changes.row, CliGitChangesCfg, .at = fresh_row + 1u, .row = &hunk) && hunk.taken &&
                  hunk.part && row_with_name("fresh.txt", &fresh) && fresh.taken && fresh.part,
              "a line left out marks its change and its file as taken in part");
    EMBED_CALL(gui_pane.draw, GuiPaneCfg, .table = table, .pane_number = 1u, .frame = &frame, .raster = &raster,
               .palette = palette, .title = "Commit", .tree = s_root);
    EMBED_CALL(cli_changes.type, CliGitChangesCfg, .text = "part", .size = 4ULL);
    const int part_committed = act_done(s_root, CLI_CHANGES_COMMIT, 0ULL);
    (void)EMBED_CALL(cli_changes.refusal, CliGitChangesCfg, .text_out = refusal);
    cli_check(part_committed, part_committed ? "the commit takes the file in part and the other whole" : refusal);
    char head_text[64];
    head_read(s_root, "fresh.txt", head_text, EMBED_SIZEOF(head_text));
    cli_check(cellul.eq(&(CatenaFinitaCfg){
                  .src = head_text, .cap = EMBED_SIZEOF(head_text), .other = "changed\n", .other_cap = 9u}),
              "the last commit has the file with the line left out missing");
    head_read(s_root, "sub/deep.txt", head_text, EMBED_SIZEOF(head_text));
    cli_check(cellul.eq(&(CatenaFinitaCfg){
                  .src = head_text, .cap = EMBED_SIZEOF(head_text), .other = "two\n", .other_cap = 5u}),
              "the last commit has the other file whole");
    cli_check((EMBED_CALL(cli_changes.files, CliGitChangesCfg, .at = 0u) == 1u) &&
                  (EMBED_CALL(cli_changes.rows, CliGitChangesCfg, .at = 0u) == 1u) &&
                  row_with_name("fresh.txt", &fresh) && !fresh.open && (fresh.state == 'M'),
              "the file with the line left out is alone after, its changes closed");
    cli_check(EMBED_CALL(cli_changes.open, CliGitChangesCfg, .root = s_root, .at = 0u) &&
                  (EMBED_CALL(cli_changes.rows, CliGitChangesCfg, .at = 0u) == 3u) &&
                  EMBED_CALL(cli_changes.row, CliGitChangesCfg, .at = 1u, .row = &hunk) && (hunk.from == 1u) &&
                  (hunk.to == 2u) && line_row_is(2u, 0, "put in"),
              "the change left is the line put in");
    const Rect hunk_rect =
        EMBED_CALL(gui_pane.row_rect, GuiPaneCfg, .table = table, .frame = &frame, .pane_number = 1u, .row = 1u);
    cli_check(EMBED_CALL(gui_pane.press, GuiPaneCfg, .table = table, .frame = &frame, .pane_number = 1u, .row = 1u,
                         .x = hunk_rect.x + hunk_rect.width - 20, .open_out = &open) &&
                  cellul.eq(&(CatenaFinitaCfg){
                      .src = open.path, .cap = POOL_BYTES, .other = "fresh.txt", .other_cap = 10u}) &&
                  open.placed && (open.place.line == 1ULL),
              "a change's row pressed opens the file at the change's first line");
    const Rect fresh_rect =
        EMBED_CALL(gui_pane.row_rect, GuiPaneCfg, .table = table, .frame = &frame, .pane_number = 1u, .row = 0u);
    cli_check(!EMBED_CALL(gui_pane.press, GuiPaneCfg, .table = table, .frame = &frame, .pane_number = 1u, .row = 0u,
                          .root = s_root, .x = fresh_rect.x + TREE_ROW_PAD + GUI_CHANGES_BOX + GUI_CHANGES_BOX_GAP + 4,
                          .open_out = &open) &&
                  (EMBED_CALL(cli_changes.rows, CliGitChangesCfg, .at = 0u) == 1u),
              "the arrow pressed closes the file's changes");
    EMBED_CALL(cli_changes.toggle, CliGitChangesCfg, .at = 0u);
    EMBED_CALL(cli_changes.type, CliGitChangesCfg, .text = "left", .size = 4ULL);
    file_written(s_root, "sub/deep.txt", "two\nthree\n");
    EMBED_CALL(cli_changes.read, CliGitChangesCfg, .root = s_root);
    cli_check(act_done(s_root, CLI_CHANGES_COMMIT, 0ULL) &&
                  (EMBED_CALL(cli_changes.files, CliGitChangesCfg, .at = 0u) == 1u) &&
                  row_with_name("fresh.txt", &fresh),
              "the file left out is after the other's commit");
    EMBED_CALL(cli_changes.toggle, CliGitChangesCfg, .at = 0u);

    const int top_menu_y = frame.side.y + GUI_PANE_SIDE_HEAD + GUI_PANE_LINE + GUI_PANE_HEAD + (GUI_PANE_CHOICE / 2);
    const int left = frame.side.x + TREE_ROW_PAD;
    const int right = frame.side.x + frame.side.width - TREE_ROW_PAD;
    cli_check(EMBED_CALL(gui_pane.head_hit, GuiPaneCfg, .table = table, .pane_number = 1u, .frame = &frame,
                         .x = left + (GUI_CHANGES_TOOL / 2), .y = top_menu_y) == CLI_CHANGES_READ,
              "a press on the bar's first tool reads the tree again");
    cli_check(EMBED_CALL(gui_pane.head_hit, GuiPaneCfg, .table = table, .pane_number = 1u, .frame = &frame,
                         .x = left + GUI_CHANGES_TOOL + GUI_CHANGES_TOOL_GAP + (GUI_CHANGES_TOOL / 2),
                         .y = top_menu_y) == CLI_CHANGES_ROLLBACK,
              "a press on the bar's second tool rolls back");
    cli_check(EMBED_CALL(gui_pane.head_hit, GuiPaneCfg, .table = table, .pane_number = 1u, .frame = &frame,
                         .x = right - GUI_CHANGES_COUNT - (GUI_CHANGES_TOOL / 2), .y = top_menu_y) == CLI_CHANGES_PUSH,
              "a press on the bar's last tool pushes");
    cli_check(EMBED_CALL(gui_pane.head_hit, GuiPaneCfg, .table = table, .pane_number = 1u, .frame = &frame,
                         .x = right - GUI_CHANGES_COUNT - GUI_CHANGES_TOOL - GUI_CHANGES_TOOL_GAP - GUI_CHANGES_COUNT -
                              (GUI_CHANGES_TOOL / 2),
                         .y = top_menu_y) == CLI_CHANGES_PULL,
              "a press on the tool before it pulls");
    cli_check(EMBED_CALL(gui_pane.head_hit, GuiPaneCfg, .table = table, .pane_number = 1u, .frame = &frame,
                         .x = left + 4, .y = top_menu_y + GUI_PANE_CHOICE) == CLI_CHANGES_ALL,
              "a press on the taken row takes or leaves every file");
    cli_check(
        EMBED_CALL(gui_pane.head_hit, GuiPaneCfg, .table = table, .pane_number = 1u, .frame = &frame, .x = left + 20,
                   .y = top_menu_y + GUI_PANE_CHOICE + (GUI_PANE_CHOICE / 2) + (GUI_PANE_BOX / 2)) == CLI_CHANGES_FIELD,
        "a press in the message box lands on it");
    const int buttons_y = top_menu_y + GUI_PANE_CHOICE + (GUI_PANE_CHOICE / 2) + GUI_PANE_BOX + (GUI_PANE_CHOICE / 2);
    cli_check(EMBED_CALL(gui_pane.head_hit, GuiPaneCfg, .table = table, .pane_number = 1u, .frame = &frame,
                         .x = left + 20, .y = buttons_y) == CLI_CHANGES_COMMIT,
              "a press in the buttons' left half lands on Commit");
    cli_check(EMBED_CALL(gui_pane.head_hit, GuiPaneCfg, .table = table, .pane_number = 1u, .frame = &frame,
                         .x = right - 20, .y = buttons_y) == CLI_CHANGES_COMMIT_PUSH,
              "a press in the buttons' right half lands on Commit and Push");
    EMBED_CALL(gui_pane.draw, GuiPaneCfg, .table = table, .pane_number = 1u, .frame = &frame, .raster = &raster,
               .palette = palette, .title = "Commit", .tree = s_root);

    EMBED_CALL(gui_pane.read, GuiPaneCfg, .table = table, .event = GUI_PANE_SAVED, .root = EMBED_NULL);
    cli_check(EMBED_CALL(cli_changes.rows, CliGitChangesCfg, .at = 0u) == 0u, "no tree leaves no rows");

    raster.pixels = EMBED_NULL;
    raster.width = 0u;
    raster.height = 0u;
    EMBED_CALL(window_glyphs.free, GlyphsCfg);
    EMBED_CALL(window_block_size.free, BlockSizeCfg);
    return cli_on_check();
}
