// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// mergeview_test.c: the merge view's check. A repository of the check's own merges two branches that change the same
// two lines, and git leaves notes.txt in two conflicts. The view opens on the first file in conflict. Its rows hold
// the shared lines level across the three columns, each conflict's head with git's names, and the lines of each side.
//
// The draw puts stripes in an open result and a tint on each side. A press on a head's button settles its conflict.
// The reader writes the second conflict's result, and Backspace and Enter edit it. Mark Resolved writes the result
// with no marks, git stages the file, and no file stays in conflict
#include "../../../../../includes/window/block.h"
#include "../../../../../ui/cli/src/code/git.h"
#include "../../../../../ui/cli/src/code/merge_view.h"
#include "../../../../../ui/cli/src/command_line/compare_commands.h"
#include "../../../../../ui/cli/src/command_line/view_commands.h"
#include "../../../../../ui/gui/src/changes.h"
#include "../../../../../ui/gui/src/mergeview.h"
#include "../cli/cli_check.h"

// git run at `root` with `request`, `count` words: 1, or 0
static int git_ran(const char *root, const char *const *request, unsigned int count)
{
    char out_text[4096];
    char why[ERR_MSG_MAX_LEN];
    VerbaLinea out = {out_text, EMBED_SIZEOF(out_text), 0ULL};
    VerbaLinea err_msg = {why, EMBED_SIZEOF(why), 0ULL};
    return EMBED_CALL(cli_git_root_out_count_err_msg.run, CliGitRootOutCountErrMsgCfg, .root = root, .out = &out,
                      .count = count, .err_msg = &err_msg, .request = request);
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

// whether the file `relative` of the tree at `root` reads `required` whole
static int file_reads(const char *root, const char *relative, const char *required)
{
    char path[PATH_MAX_LEN];
    EMBED_CALL(root_internal.full, JupyterRootCtx, .root = root, .relative = relative, .joined = path);
    unsigned long long size = 0ULL;
    unsigned char *const bytes = EMBED_CALL(path_internal.file_alloc, CommandLinePathCtx, .path = path,
                                            .size_pointer = &size, .owner = g_checks_owner);
    const int same = (bytes != EMBED_NULL) &&
                     (size == cellul.len(&(CatenaFinitaCfg){.src = required, .cap = POOL_BYTES})) &&
                     (memor.cmp(&(MemoriaCfg){.src = bytes, .other = required, .bytes = size}) == 0);
    g_platform_guard->buf_release(bytes, g_checks_owner);
    return same;
}

// whether `length` bytes of `text` are `required`
static int text_is(const char *text, unsigned long long length, const char *required)
{
    return (length == cellul.len(&(CatenaFinitaCfg){.src = required, .cap = POOL_BYTES})) &&
           (memor.cmp(&(MemoriaCfg){.src = text, .other = required, .bytes = length}) == 0);
}

// The repository at `root`: a file of ten lines committed, and a branch `other` that changes its second and its ninth.
// The first branch changes them in its own way. The merge of `other` leaves the file in two conflicts
static void repository_merged(const char *root)
{
    static const char *const s_name[3] = {"config", "user.name", "check"};
    static const char *const s_mail[3] = {"config", "user.email", "check@example.invalid"};
    static const char *const s_add[3] = {"add", "--", "notes.txt"};
    static const char *const s_base[3] = {"commit", "-qm", "base"};
    static const char *const s_branch[4] = {"checkout", "-q", "-b", "other"};
    static const char *const s_other[4] = {"commit", "-qam", "other"};
    static const char *const s_back[3] = {"checkout", "-q", "-"};
    static const char *const s_first[4] = {"commit", "-qam", "first"};
    static const char *const s_merge[5] = {"-c", "merge.conflictStyle=merge", "merge", "-q", "other"};
    char why[ERR_MSG_MAX_LEN];
    VerbaLinea err_msg = {why, EMBED_SIZEOF(why), 0ULL};
    char out_text[1024];
    VerbaLinea out = {out_text, EMBED_SIZEOF(out_text), 0ULL};
    cli_check(EMBED_CALL(cli_git_out.init, CliGitOutCfg, .folder_read = root, .out = &out, .err_msg = &err_msg),
              "a repository is in the check's folder");
    cli_check(git_ran(root, s_name, 3u) && git_ran(root, s_mail, 3u), "the repository names its committer");
    file_written(root, "notes.txt", "one\ntwo\nthree\nfour\nfive\nsix\nseven\neight\nnine\nten\n");
    cli_check(git_ran(root, s_add, 3u) && git_ran(root, s_base, 3u) && git_ran(root, s_branch, 4u),
              "the base commits, and the branch other begins from it");
    file_written(root, "notes.txt", "one\nTWO\nthree\nfour\nfive\nsix\nseven\neight\nNINE\nten\n");
    cli_check(git_ran(root, s_other, 4u) && git_ran(root, s_back, 3u), "other commits, and the first branch is back");
    file_written(root, "notes.txt", "one\ntwo main\nthree\nfour\nfive\nsix\nseven\neight\nnine main\nten\n");
    cli_check(git_ran(root, s_first, 4u), "the first branch commits");
    cli_check(!git_ran(root, s_merge, 5u), "the merge stops with the file in conflict");
}

// a command of a button, run by the CLI as the window runs it
static int command_ran(void *context, const char *name, const char *const *words, unsigned int count)
{
    (void)context;
    int ran = 0;
    (void)EMBED_CALL(cli_view_commands.command, CliViewCommandsCfg, .name = name, .words = words, .count = count,
                     .root = EMBED_NULL, .ran_out = &ran);
    return ran;
}

// The steps of the window until no git goes on for the merge, for 20 s at most. The answer is how many of them had a
// result to show
static unsigned int merge_waited(const char *root)
{
    const unsigned long long until = clock_milliseconds() + 20000ULL;
    unsigned int results = 0u;
    while (EMBED_CALL(cli_merge.working, CliMergeCfg, .at = 0u) && (clock_milliseconds() < until))
    {
        results += cli_compare_commands_step(root) ? 1u : 0u;
        EMBED_CALL(query_milliseconds_internal.pause, QueryMillisecondsCtx, .milliseconds = 1u);
    }
    return results;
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
    static char s_root[PATH_MAX_LEN];
    cli_check_folder("merge_tree", s_root);
    repository_merged(s_root);

    // the Commit window's row of the file in conflict opens it in the merge's view
    EMBED_CALL(cli_changes.read, CliGitChangesCfg, .root = s_root);
    unsigned int conflicted_row = 0u;
    CliChangedRow changed;
    while (EMBED_CALL(cli_changes.row, CliGitChangesCfg, .at = conflicted_row, .row = &changed) &&
           !cellul.eq(&(CatenaFinitaCfg){.src = changed.path, .other = "notes.txt", .cap = PATH_MAX_LEN}))
    {
        conflicted_row += 1u;
    }
    GuiPaneOpen opened = {EMBED_NULL, {0ULL, 0ULL}, 0, 0};
    cli_check((changed.state == 'C') &&
                  EMBED_CALL(gui_pane.press, GuiPaneCfg, .table = gui_changes_pane_table(), .row = conflicted_row,
                             .frame = EMBED_NULL, .root = s_root, .open_out = &opened) &&
                  opened.conflicted,
              "a press on the Commit window's row of a file in conflict opens it in the merge's view");
    cli_check(!EMBED_CALL(cli_merge.open, CliMergeCfg, .root = s_root, .path = "absent.txt", .err_msg = &why),
              "a file that is not there does not open");
    why.at = 0ULL;
    char path[PATH_MAX_LEN] = "";
    cli_check(EMBED_CALL(cli_merge.open, CliMergeCfg, .root = s_root, .path = EMBED_NULL, .err_msg = &why) &&
                  EMBED_CALL(cli_merge.path, CliMergeCfg, .path_out = path) &&
                  cellul.eq(&(CatenaFinitaCfg){.src = path, .other = "notes.txt", .cap = PATH_MAX_LEN}),
              "with no file named, the view opens on the first file that git holds in conflict");
    EMBED_CALL(cli_merge.close, CliMergeCfg, .at = 0u);
    int open = 1;
    why.at = 0ULL;
    cli_check(EMBED_CALL(cli_merge.begin, CliMergeCfg, .root = s_root, .err_msg = &why, .open_out = &open) && !open &&
                  !EMBED_CALL(cli_merge.path, CliMergeCfg, .path_out = path),
              "a search for the file comes back at once, with no view open");
    cli_check((merge_waited(s_root) == 1u) && (cli_view_commands_over_taken() == CLI_VIEW_OVER_CONFLICTS) &&
                  EMBED_CALL(cli_merge.path, CliMergeCfg, .path_out = path) &&
                  cellul.eq(&(CatenaFinitaCfg){.src = path, .other = "notes.txt", .cap = PATH_MAX_LEN}),
              "the step after the search opens the file over the editor");
    cli_check((EMBED_CALL(cli_merge.conflicts, CliMergeCfg, .at = 0u) == 2u) &&
                  (EMBED_CALL(cli_merge.open_count, CliMergeCfg, .at = 0u) == 2u),
              "the file holds two conflicts, both open");
    CliMergeRow first;
    CliMergeRow head;
    CliMergeRow line;
    cli_check(EMBED_CALL(cli_merge.row, CliMergeCfg, .at = 0u, .row_out = &first) &&
                  (first.kind == CLI_MERGE_ROW_SHARED) && (first.line[0] == 0u) && (first.line[1] == 0u) &&
                  (first.line[2] == 0u) && text_is(first.text[1], first.length[1], "one"),
              "the first line is the three's own, level across them");
    cli_check(EMBED_CALL(cli_merge.row, CliMergeCfg, .at = 1u, .row_out = &head) && (head.kind == CLI_MERGE_ROW_HEAD) &&
                  (head.conflict == 0u) && text_is(head.text[0], head.length[0], "HEAD") &&
                  text_is(head.text[2], head.length[2], "other"),
              "the first conflict's head holds git's name for each side");
    cli_check(EMBED_CALL(cli_merge.row, CliMergeCfg, .at = 2u, .row_out = &line) && (line.kind == CLI_MERGE_ROW_LINE) &&
                  text_is(line.text[0], line.length[0], "two main") && (line.line[1] == CLI_MERGE_NONE) &&
                  text_is(line.text[2], line.length[2], "TWO"),
              "the conflict's line holds Yours and Theirs, and the open result holds none");
    cli_check(EMBED_CALL(cli_merge.head, CliMergeCfg, .at = 1u) > 2u, "the second conflict's head is further down");

    Raster raster;
    cli_check(EMBED_CALL(block_raster.init, BlockRasterCfg, .raster = &raster, .width = 1440u, .height = 920u),
              "the raster is taken");
    Work work = {.open = gui_mergeview_work_table(), .scroll = 0u};
    const Rect rect = {0, 0, 1200, 600};
    const WorkCfg drawn = {
        .work = &work, .work_read = &work, .frame = &frame, .raster = &raster, .palette = palette, .rect = rect};
    gui_mergeview_work_table()->draw(&drawn);
    // the body starts under the bar; each row has its height, and the middle column is the second third
    const int body = GUI_MERGEVIEW_BAR;
    const int middle = 400 + 300;
    const Color stripes_row =
        raster.pixels[((unsigned int)(body + (2 * GUI_MERGEVIEW_ROW) + 6) * raster.width) + (unsigned int)middle];
    const Color shared_row = raster.pixels[((unsigned int)(body + 6) * raster.width) + (unsigned int)middle];
    cli_check(stripes_row != shared_row, "the open result's row is drawn otherwise than a shared row");
    unsigned int index = 0u;
    // the head's buttons sit in the middle column's center; "Both" is the second of four
    const WorkCfg pointed = {.work = &work,
                             .work_read = &work,
                             .frame = &frame,
                             .raster = &raster,
                             .palette = palette,
                             .rect = rect,
                             .x = middle,
                             .y = body + GUI_MERGEVIEW_ROW + (GUI_MERGEVIEW_ROW / 2),
                             .index_out = &index};
    cli_check(gui_mergeview_work_table()->hit(&pointed) && (index >= GUI_MERGEVIEW_TAKES) &&
                  (index < GUI_MERGEVIEW_ROWS) && (((index - GUI_MERGEVIEW_TAKES) / GUI_MERGEVIEW_ACTIONS) == 0u),
              "a point in the middle of the first head is on one of its buttons");
    const WorkCfg pressed = {.work = &work,
                             .work_read = &work,
                             .frame = &frame,
                             .rect = rect,
                             .index = GUI_MERGEVIEW_TAKES + 0u,
                             .command_run = command_ran};
    cli_check((gui_mergeview_work_table()->press(&pressed) == WORK_TAKEN) &&
                  (EMBED_CALL(cli_merge.open_count, CliMergeCfg, .at = 0u) == 1u) &&
                  EMBED_CALL(cli_merge.row, CliMergeCfg, .at = 2u, .row_out = &line) &&
                  text_is(line.text[1], line.length[1], "two main"),
              "Yours settles the first conflict, and its result is the first branch's line");
    const WorkCfg resolve = {.work = &work,
                             .work_read = &work,
                             .frame = &frame,
                             .rect = rect,
                             .index = GUI_MERGEVIEW_RESOLVE,
                             .command_run = command_ran};
    cli_check((gui_mergeview_work_table()->press(&resolve) == WORK_TAKEN) && !cli_compare_commands_resolved_taken(path),
              "Mark Resolved does nothing while a conflict stays open");

    EMBED_CALL(cli_merge.take, CliMergeCfg, .at = 1u, .choice = CLI_MERGE_WRITTEN);
    cli_check(EMBED_CALL(cli_merge.writing, CliMergeCfg, .at = 0u) == 1u,
              "Edit begins the reader's text of the second conflict");
    const WorkCfg backspace = {.work = &work, .work_read = &work, .frame = &frame, .rect = rect, .name = "Backspace"};
    const WorkCfg enter = {.work = &work, .work_read = &work, .frame = &frame, .rect = rect, .name = "Enter"};
    const WorkCfg typed = {
        .work = &work, .work_read = &work, .frame = &frame, .rect = rect, .text = "ine both", .length = 8ULL};
    // The text begins as both sides, "nine main", a line's end and "NINE", 14 bytes. Thirteen Backspaces leave "n",
    // and the typed text then gives "nine both"
    for (unsigned int at = 0u; at < 13u; at += 1u)
    {
        (void)gui_mergeview_work_table()->key(&backspace);
    }
    (void)gui_mergeview_work_table()->text(&typed);
    (void)gui_mergeview_work_table()->key(&enter);
    const WorkCfg typed_more = {
        .work = &work, .work_read = &work, .frame = &frame, .rect = rect, .text = "and more", .length = 8ULL};
    (void)gui_mergeview_work_table()->text(&typed_more);
    const unsigned int second = EMBED_CALL(cli_merge.head, CliMergeCfg, .at = 1u);
    CliMergeRow written;
    CliMergeRow more;
    cli_check(EMBED_CALL(cli_merge.row, CliMergeCfg, .at = second + 1u, .row_out = &written) &&
                  EMBED_CALL(cli_merge.row, CliMergeCfg, .at = second + 2u, .row_out = &more) &&
                  text_is(written.text[1], written.length[1], "nine both") &&
                  text_is(more.text[1], more.length[1], "and more"),
              "Backspace takes characters and the line's end, and typed text and Enter write the result");
    const WorkCfg escape = {.work = &work, .work_read = &work, .frame = &frame, .rect = rect, .name = "Escape"};
    cli_check((gui_mergeview_work_table()->key(&escape) == WORK_TAKEN) &&
                  (EMBED_CALL(cli_merge.writing, CliMergeCfg, .at = 0u) == CLI_MERGE_NONE) &&
                  (EMBED_CALL(cli_merge.open_count, CliMergeCfg, .at = 0u) == 0u),
              "Escape ends the reader's text, which the conflict keeps, and none stays open");
    cli_check((gui_mergeview_work_table()->press(&resolve) == WORK_TAKEN) && !cli_compare_commands_resolved_taken(path),
              "Mark Resolved writes the file, and the view stays while git stages it");
    // the search comes after the stage, and thus it does not find the file that the stage takes
    cli_check(EMBED_CALL(cli_merge.begin, CliMergeCfg, .root = s_root, .err_msg = &why, .open_out = &open) &&
                  (merge_waited(s_root) == 2u) && (cli_view_commands_over_taken() == CLI_VIEW_OVER_NONE),
              "a search right after it finds no file in conflict");
    cli_check(cli_compare_commands_resolved_taken(path) &&
                  cellul.eq(&(CatenaFinitaCfg){.src = path, .other = "notes.txt", .cap = PATH_MAX_LEN}),
              "the file is resolved once git staged it");
    gui_mergeview_work_table()->close(&drawn);
    cli_check(file_reads(s_root, "notes.txt",
                         "one\ntwo main\nthree\nfour\nfive\nsix\nseven\neight\nnine both\nand more\nten\n"),
              "the file holds the result with no marks, and its last line's end");
    cli_check(!EMBED_CALL(cli_merge.open, CliMergeCfg, .root = s_root, .path = EMBED_NULL, .err_msg = &why),
              "git holds no file in conflict after the file is staged");
    return cli_on_check();
}
