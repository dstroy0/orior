// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// diffview_test.c: the compare view over the editor, on a repository that the check makes. A file with two changes
// opens against the last commit, with the sentences of the CLI and its first change in sight.
// A changed row has a tint on both halves. An added line has a gap on the left and a tint on the right half. A row
// that both sides share has no tint.
//
// The wheel scrolls no further than the rows of the CLI fill the body. The next and previous tools, F7 and Shift+F7
// step through the changes as the CLI gives them, and wrap. The where sentence changes with each step.
//
// The white space box sets white space aside through the CLI, and the view reads the rows again. The structure box
// does nothing, as the CLI tells that it is not available.
//
// A review comment begins on a right line's number and goes in a box under its row, with its buttons. Its edge has
// dashes once no line holds its text. A compare of two files takes no comment.
//
// A file with no change shows the sentence of the CLI and no row. Escape closes the view through the host. The CLI
// gives each sentence
#include "../../../../../includes/window/block.h"
#include "../../../../../ui/cli/src/code/diff_view.h"
#include "../../../../../ui/cli/src/code/git.h"
#include "../../../../../ui/cli/src/code/review_comments.h"
#include "../../../../../ui/cli/src/command_line/view_commands.h"
#include "../../../../../ui/gui/src/diffview.h"
#include "../cli/cli_check.h"

// the lines of the check's file, and the bytes they take with their ends at max
#define DIFFVIEW_LINES 40u
#define DIFFVIEW_TEXT 512u

static char s_root[PATH_MAX_LEN];

// git run at the root with `request`, `count` words: 1, or 0 with why as the check's failure
static int git_ran(const char *const *request, unsigned int count, const char *why_not)
{
    char out_text[4096];
    char why[ERR_MSG_MAX_LEN];
    VerbaLinea out = {out_text, sizeof(out_text), 0ULL};
    VerbaLinea err_msg = {why, sizeof(why), 0ULL};
    const int ran = EMBED_CALL(cli_git_root_out_count_err_msg.run, CliGitRootOutCountErrMsgCfg, .root = s_root,
                               .out = &out, .count = count, .err_msg = &err_msg, .request = request);
    cli_check(ran, why_not);
    return ran;
}

// the file `relative` of the tree written with `size` bytes of `text`
static void file_written(const char *relative, const char *text, unsigned long long size)
{
    char path[PATH_MAX_LEN];
    EMBED_CALL(root_internal.full, JupyterRootCtx, .root = s_root, .relative = relative, .joined = path);
    cli_check(EMBED_CALL(query_path_bytes_size_internal.file_write, QueryPathBytesSizeCtx, .path = path, .bytes = text,
                         .size = size),
              relative);
}

// the check's file's text into `text`: a line `line N` each, the second written `second` and `added` put after the
// last where not NULL: its bytes
static unsigned long long lines_written(char *text, const char *second, const char *added)
{
    VerbaLinea line = {text, DIFFVIEW_TEXT, 0ULL};
    for (unsigned int at = 0u; at < DIFFVIEW_LINES; at += 1u)
    {
        if ((at == 1u) && (second != NULL))
        {
            mmgr_line_put(&line, second);
        }
        else
        {
            mmgr_line_put(&line, "line ");
            mmgr_line_decimal(&line, at, 1u);
        }
        mmgr_line_ch(&line, '\n');
    }
    if (added != NULL)
    {
        mmgr_line_put(&line, added);
        mmgr_line_ch(&line, '\n');
    }
    return line.at;
}

// whether the CLI's sentence read by `read` with its bytes is `text`
static int sentence_is(const char *read, unsigned long long length, const char *text)
{
    return (length == cellul.len(&(CatenaFinitaCfg){.src = text, .cap = 256ULL})) &&
           ((length == 0ULL) || (memor.cmp(&(MemoriaCfg){.src = read, .other = text, .bytes = length}) == 0));
}

static int where_is(const char *text)
{
    unsigned long long length = 0ULL;
    char copied[CLI_DIFF_VIEW_TEXT_MAX];
    const char *const read = EMBED_CALL(cli_diff_view_at_row_length.where, CliDiffViewAtRowLengthCfg,
                                        .length_out = &length, .text_out = copied);
    return sentence_is(read, length, text);
}

// the pixel at x, y of the raster
static Color pixel(const Raster *raster, int x, int y)
{
    // the pixel is inside the raster
    return raster->pixels[((unsigned int)y * raster->width) + (unsigned int)x];
}

// the raster positioned with `ground` and the view drawn over it
static void drawn(Raster *raster, const Work *work, const WindowFrame *frame, Glyphs *glyphs, Icons *icons,
                  const Palette *palette, Color ground)
{
    EMBED_CALL(raster_rect_color.fill, RasterRectColorCfg, .raster = raster, .rect = (Rect){0, 0, 1440, 920},
               .color = ground);
    EMBED_CALL(window_work.draw, WorkCfg, .work_read = work, .frame = frame, .raster = raster, .glyphs = glyphs,
               .icons = icons, .palette = palette);
}

// whether the comment `at` of the CLI's table has the body `body`, resolved where `done`
static int comment_is(unsigned int at, const char *body, int done)
{
    CliComment comment;
    return EMBED_CALL(cli_comments.at, CliCommentsCfg, .at = at, .comment_out = &comment) &&
           sentence_is(comment.body, cellul.len(&(CatenaFinitaCfg){.src = comment.body, .cap = 256ULL}), body) &&
           (comment.done == done);
}

// the a.txt of the check written with its second line `second` and opened against the last commit in `work`
static void reopened(Work *work, const WindowFrame *frame, Glyphs *glyphs, const char *second)
{
    char text[DIFFVIEW_TEXT];
    file_written("a.txt", text, lines_written(text, second, "put in"));
    char why[ERR_MSG_MAX_LEN];
    VerbaLinea err_msg = {why, sizeof(why), 0ULL};
    cli_check(EMBED_CALL(cli_diff_view_source_err_msg.open, CliDiffViewSourceErrMsgCfg, .root = s_root,
                         .source = CLI_DIFF_VIEW_HEAD, .path = "a.txt", .err_msg = &err_msg),
              "the file opens against the last commit again");
    EMBED_CALL(window_work.open, WorkCfg, .work = work, .table = gui_diffview_work_table(), .frame = frame, .glyphs = glyphs);
}

// a command of a button, run by the CLI as the window runs it
static int command_ran(void *context, const char *name, const char *const *words, unsigned int count)
{
    (void)context;
    int ran = 0;
    (void)EMBED_CALL(cli_view_commands.command, CliViewCommandsCfg, .name = name, .words = words, .count = count,
                     .root = s_root, .ran_out = &ran);
    return ran;
}

// The review comments in the view of a.txt's changes, its first row in sight. A press on a right line's number begins
// a draft under its row, and typed text, Backspace and Ctrl+Enter write and keep it. The kept comment's box moves the
// rows under it down, on the right half alone. Its buttons resolve it, open it again and delete it.
//
// Its edge is solid while its line holds its text, with dashes once no line does. Escape drops a draft and leaves the
// view open. A compare of two files takes no comment
static void comments_checked(Work *work, const WindowFrame *frame, Glyphs *glyphs, Icons *icons,
                             const Palette *palette, Raster *raster, Color ground)
{
    EMBED_CALL(cli_comments.begin, CliCommentsCfg, .root = s_root, .entries = NULL);
    (void)EMBED_CALL(window_work.key, WorkCfg, .work = work, .frame = frame, .glyphs = glyphs, .name = "Home");
    const int body_y = frame->editor.y + GUI_DIFFVIEW_BAR;
    const int middle = frame->editor.x + (frame->editor.width / 2);
    const int left_end = middle - 4;
    const int right_end = frame->editor.x + frame->editor.width - 4;
    // the middle of the row `n` places down the body
    const int row_y[5] = {body_y + (GUI_DIFFVIEW_ROW / 2), body_y + GUI_DIFFVIEW_ROW + (GUI_DIFFVIEW_ROW / 2),
                          body_y + (2 * GUI_DIFFVIEW_ROW) + (GUI_DIFFVIEW_ROW / 2),
                          body_y + (3 * GUI_DIFFVIEW_ROW) + (GUI_DIFFVIEW_ROW / 2),
                          body_y + (4 * GUI_DIFFVIEW_ROW) + (GUI_DIFFVIEW_ROW / 2)};
    const unsigned int number = EMBED_CALL(window_work.hit, WorkCfg, .work_read = work, .frame = frame,
                                           .glyphs = glyphs, .x = middle + 4, .y = row_y[1]);
    const unsigned int line_text = EMBED_CALL(window_work.hit, WorkCfg, .work_read = work, .frame = frame,
                                              .glyphs = glyphs, .x = middle + GUI_DIFFVIEW_NUMBER + 20, .y = row_y[1]);
    cli_check((work->scroll == 0u) && (number == GUI_DIFFVIEW_NUMBERS + 1u) && (line_text == GUI_DIFFVIEW_ROWS + 1u),
              "the right line's number is a place of its own, and its text is the row's");
    (void)EMBED_CALL(window_work.press, WorkCfg, .command_run = command_ran, .work = work, .frame = frame, .glyphs = glyphs, .index = number);
    CliComment draft;
    unsigned long long length = 0ULL;
    cli_check(
        EMBED_CALL(cli_comments.draft, CliCommentsCfg, .comment_out = &draft, .length_out = &length) &&
            sentence_is(draft.path, cellul.len(&(CatenaFinitaCfg){.src = draft.path, .cap = 256ULL}), "a.txt") &&
            (draft.line == 1u) &&
            sentence_is(draft.text, cellul.len(&(CatenaFinitaCfg){.src = draft.text, .cap = 256ULL}), "    line 1"),
        "a press on the number begins a draft on that line, with the line's text");
    (void)EMBED_CALL(window_work.text, WorkCfg, .work = work, .frame = frame, .text = "ok", .length = 2ULL);
    (void)EMBED_CALL(window_work.key, WorkCfg, .work = work, .frame = frame, .glyphs = glyphs, .name = "Backspace");
    cli_check(
        EMBED_CALL(window_work.key, WorkCfg, .work = work, .frame = frame, .glyphs = glyphs, .name = "Mod+Enter") &&
            (EMBED_CALL(cli_comments.count, CliCommentsCfg, .at = 0u) == 1u) && comment_is(0u, "o", 0) &&
            !EMBED_CALL(cli_comments.draft, CliCommentsCfg, .comment_out = &draft, .length_out = &length),
        "typed text and Backspace write the draft, and Ctrl+Enter keeps it");

    // the box: two rows under the line's row, its text and its buttons, on the right half alone
    drawn(raster, work, frame, glyphs, icons, palette, ground);
    cli_check((pixel(raster, right_end, row_y[2]) != ground) && (pixel(raster, left_end, row_y[2]) == ground) &&
                  (pixel(raster, right_end, row_y[4]) == ground),
              "the comment's box goes under its row on the right, and the rows under it move down");
    const int box_top = body_y + (2 * GUI_DIFFVIEW_ROW);
    cli_check(pixel(raster, middle + 1, box_top) == pixel(raster, middle + GUI_DIFFVIEW_DASH + 1, box_top),
              "the box of a comment on its line has a solid edge");
    const int last_button = frame->editor.x + frame->editor.width - GUI_DIFFVIEW_PAD - 3;
    unsigned int resolve = 0u;
    for (int x = last_button; (x > middle) && (resolve != GUI_DIFFVIEW_NOTES); x -= 1)
    {
        resolve = EMBED_CALL(window_work.hit, WorkCfg, .work_read = work, .frame = frame, .glyphs = glyphs, .x = x,
                             .y = row_y[3]);
    }
    const unsigned int remove = EMBED_CALL(window_work.hit, WorkCfg, .work_read = work, .frame = frame,
                                           .glyphs = glyphs, .x = last_button, .y = row_y[3]);
    cli_check((resolve == GUI_DIFFVIEW_NOTES) && (remove == GUI_DIFFVIEW_NOTES + 1u),
              "the box's buttons are Resolve and Delete, at the right of its last row");
    (void)EMBED_CALL(window_work.press, WorkCfg, .command_run = command_ran, .work = work, .frame = frame, .glyphs = glyphs, .index = resolve);
    cli_check(comment_is(0u, "o", 1), "Resolve resolves the comment");
    (void)EMBED_CALL(window_work.press, WorkCfg, .command_run = command_ran, .work = work, .frame = frame, .glyphs = glyphs, .index = resolve);
    cli_check(comment_is(0u, "o", 0), "the same button, Reopen, opens it again");

    // the line's text gone from the file: the box stays at the comment's own line with a dashed edge
    reopened(work, frame, glyphs, "    line 1 moved");
    drawn(raster, work, frame, glyphs, icons, palette, ground);
    cli_check((pixel(raster, right_end, row_y[2]) != ground) &&
                  (pixel(raster, middle + 1, box_top) != pixel(raster, middle + GUI_DIFFVIEW_DASH + 1, box_top)),
              "the box of a comment gone from its line stays at its line, its edge dashed");
    reopened(work, frame, glyphs, "    line 1");
    (void)EMBED_CALL(window_work.press, WorkCfg, .command_run = command_ran, .work = work, .frame = frame, .glyphs = glyphs, .index = remove);
    cli_check(EMBED_CALL(cli_comments.count, CliCommentsCfg, .at = 0u) == 0u, "Delete deletes the comment");

    // Escape drops a draft, with the view kept open
    (void)EMBED_CALL(window_work.press, WorkCfg, .command_run = command_ran, .work = work, .frame = frame, .glyphs = glyphs, .index = number);
    cli_check(EMBED_CALL(window_work.key, WorkCfg, .work = work, .frame = frame, .glyphs = glyphs, .name = "Escape") &&
                  !EMBED_CALL(cli_comments.draft, CliCommentsCfg, .comment_out = &draft, .length_out = &length) &&
                  EMBED_CALL(window_work.is_open, WorkCfg, .work_read = work),
              "Escape drops the draft and leaves the view open");

    // a compare of two files has no file whose changes it shows, and its numbers take no comment
    char why[ERR_MSG_MAX_LEN];
    VerbaLinea err_msg = {why, sizeof(why), 0ULL};
    cli_check(EMBED_CALL(cli_diff_view_source_err_msg.open, CliDiffViewSourceErrMsgCfg, .root = s_root,
                         .source = CLI_DIFF_VIEW_FILES, .path = "a.txt", .other_path = "same.txt", .err_msg = &err_msg),
              "two files open side by side");
    EMBED_CALL(window_work.open, WorkCfg, .work = work, .table = gui_diffview_work_table(), .frame = frame, .glyphs = glyphs);
    cli_check(EMBED_CALL(window_work.hit, WorkCfg, .work_read = work, .frame = frame, .glyphs = glyphs, .x = middle + 4,
                         .y = row_y[0]) == GUI_DIFFVIEW_ROWS + 0u,
              "a compare of two files takes no comment on its numbers");
    reopened(work, frame, glyphs, "    line 1");
}

int program_main(int word_count, char **words)
{
    (void)word_count;
    (void)words;
    (void)pool_made(POOL_BYTES);
    cli_check(EMBED_CALL(window_block_size.init, BlockSizeCfg, .pages = gui_block_pages(), .width = CLI_CHECK_MONITOR_WIDTH,
                         .height = CLI_CHECK_MONITOR_HEIGHT),
              "the block is reserved for the monitor");
    char error_text[1024];
    VerbaLinea why = {error_text, sizeof(error_text), 0ULL};
    Glyphs glyphs;
    if (!EMBED_CALL(window_glyphs.init, GlyphsCfg, .glyphs = &glyphs, .faces = gui_glyph_faces(), .err_msg = &why))
    {
        (void)mmgr_line_finish(&why);
        cli_check(0, error_text);
        return cli_on_check();
    }
    const Palette *const palette = EMBED_CALL(palette_scheme.palette, PaletteCfg, .scheme = SCHEME_DARK);
    WindowFrame frame = {0};
    EMBED_CALL(frame_scale.layout, FrameScaleCfg, .frame = &frame, .width = 1440u, .height = 920u, .scale = 100);
    Icons icons;
    EMBED_CALL(window_icons.init, IconsCfg, .icons = &icons);
    Raster raster;
    cli_check(EMBED_CALL(block_raster.init, BlockRasterCfg, .raster = &raster, .width = 1440u, .height = 920u),
              "the raster is taken");
    const Color ground = 0xFF102030u;

    // the repository: the file committed, then its second line indented and a line put after its last
    cli_check_folder("diffview_tree", s_root);
    char out_text[1024];
    VerbaLinea out = {out_text, sizeof(out_text), 0ULL};
    cli_check(EMBED_CALL(cli_git_out.init, CliGitOutCfg, .folder_read = s_root, .out = &out, .err_msg = &why),
              "a repository is in the check's folder");
    const char *const name_set[3] = {"config", "user.name", "Check"};
    const char *const email_set[3] = {"config", "user.email", "check@orior.test"};
    const char *const added[3] = {"add", "-A", "."};
    const char *const committed[6] = {"-c", "commit.gpgsign=false", "commit", "-q", "-m", "first"};
    char text[DIFFVIEW_TEXT];
    file_written("a.txt", text, lines_written(text, NULL, NULL));
    file_written("same.txt", "one\n", 4ULL);
    (void)git_ran(name_set, 3u, "the repository has a committer's name");
    (void)git_ran(email_set, 3u, "and address");
    (void)git_ran(added, 3u, "the files are added");
    (void)git_ran(committed, 6u, "and committed");
    file_written("a.txt", text, lines_written(text, "    line 1", "put in"));

    char open_why[ERR_MSG_MAX_LEN];
    VerbaLinea open_err = {open_why, sizeof(open_why), 0ULL};
    cli_check(EMBED_CALL(cli_diff_view_source_err_msg.open, CliDiffViewSourceErrMsgCfg, .root = s_root,
                         .source = CLI_DIFF_VIEW_HEAD, .path = "a.txt", .err_msg = &open_err),
              "the file opens against the last commit");
    Work work;
    EMBED_CALL(window_work.init, WorkCfg, .work = &work);
    EMBED_CALL(window_work.open, WorkCfg, .work = &work, .table = gui_diffview_work_table(), .frame = &frame,
               .glyphs = &glyphs);
    const unsigned int rows = EMBED_CALL(cli_diff_view_at_row_length.rows, CliDiffViewAtRowLengthCfg, .at = 0u);
    cli_check((rows == DIFFVIEW_LINES + 2u) && (work.scroll == 0u) && where_is("change 1 of 2"),
              "the view opens on the CLI's rows, its first change in sight, the where sentence the CLI's");
    unsigned long long length = 0ULL;
    char label_text[CLI_DIFF_VIEW_TEXT_MAX];
    const char *const label =
        EMBED_CALL(cli_diff_view_at_row_length.bar, CliDiffViewAtRowLengthCfg, .part = CLI_DIFF_VIEW_BAR_LABEL,
                   .length_out = &length, .text_out = label_text);
    cli_check(sentence_is(label, length, "a.txt"), "the bar's label is the CLI's");
    char sides_text[CLI_DIFF_VIEW_TEXT_MAX];
    const char *const sides =
        EMBED_CALL(cli_diff_view_at_row_length.bar, CliDiffViewAtRowLengthCfg, .part = CLI_DIFF_VIEW_BAR_SIDES,
                   .length_out = &length, .text_out = sides_text);
    cli_check(sentence_is(sides, length, "last commit, then working copy"), "the sides sentence is the CLI's");

    // the rows as the frame shows them: the bar over the body, a row each 20 pixels at the scale of the frame
    drawn(&raster, &work, &frame, &glyphs, &icons, palette, ground);
    const int body_y = frame.editor.y + GUI_DIFFVIEW_BAR;
    const int left_end = frame.editor.x + (frame.editor.width / 2) - 4;
    const int right_end = frame.editor.x + frame.editor.width - 4;
    const int changed_y = body_y + (1 * GUI_DIFFVIEW_ROW) + (GUI_DIFFVIEW_ROW / 2);
    const int same_y = body_y + (2 * GUI_DIFFVIEW_ROW) + (GUI_DIFFVIEW_ROW / 2);
    cli_check((pixel(&raster, left_end, changed_y) != ground) && (pixel(&raster, right_end, changed_y) != ground),
              "a changed row is tinted on both halves");
    cli_check((pixel(&raster, left_end, same_y) == ground) && (pixel(&raster, right_end, same_y) == ground),
              "a row both share is tinted on neither");
    // the bar has no fill of its own: its label is in its middle and a line runs along its foot, over the body
    cli_check((pixel(&raster, frame.editor.x + 9, body_y - 15) != ground) &&
                  (pixel(&raster, frame.editor.x + (frame.editor.width / 2), body_y - 1) != ground),
              "the bar is drawn over the body");

    // the wheel: no further than the last row fills the body
    const int displayed = (frame.editor.y + frame.editor.height - body_y) / GUI_DIFFVIEW_ROW;
    const unsigned int max = rows - (unsigned int)displayed;
    cli_check(EMBED_CALL(window_work.wheel, WorkCfg, .work = &work, .frame = &frame, .glyphs = &glyphs,
                         .x = frame.editor.x + 40, .y = body_y + 40, .rows = 1000) &&
                  (work.scroll == max),
              "the wheel scrolls no further than the CLI's last row fills the body");
    drawn(&raster, &work, &frame, &glyphs, &icons, palette, ground);
    const int added_y = body_y + (int)((rows - 2u - max) * GUI_DIFFVIEW_ROW) + (GUI_DIFFVIEW_ROW / 2);
    cli_check((pixel(&raster, left_end, added_y) != ground) && (pixel(&raster, right_end, added_y) != ground) &&
                  (pixel(&raster, left_end, added_y) != pixel(&raster, right_end, added_y)),
              "a line put in has a gap on the left and a tinted right half, drawn in the rows scrolled to");
    cli_check(where_is("change 2 of 2"), "the where sentence follows the rows in view");

    // the tools and the keys step through the changes, wrapping
    const int tools_y = frame.editor.y + (GUI_DIFFVIEW_BAR / 2);
    const int right = frame.editor.x + frame.editor.width - GUI_DIFFVIEW_PAD;
    const unsigned int next = EMBED_CALL(window_work.hit, WorkCfg, .work_read = &work, .frame = &frame,
                                         .x = right - (3 * GUI_DIFFVIEW_TOOL) + 4, .y = tools_y);
    const unsigned int previous = EMBED_CALL(window_work.hit, WorkCfg, .work_read = &work, .frame = &frame,
                                             .x = right - (2 * GUI_DIFFVIEW_TOOL) + 4, .y = tools_y);
    const unsigned int close = EMBED_CALL(window_work.hit, WorkCfg, .work_read = &work, .frame = &frame,
                                          .x = right - GUI_DIFFVIEW_TOOL + 4, .y = tools_y);
    cli_check((next == GUI_DIFFVIEW_NEXT) && (previous == GUI_DIFFVIEW_PREVIOUS) && (close == GUI_DIFFVIEW_CLOSE),
              "the tools are at the bar's right");
    (void)EMBED_CALL(window_work.press, WorkCfg, .command_run = command_ran, .work = &work, .frame = &frame, .glyphs = &glyphs, .index = next);
    cli_check(where_is("change 1 of 2") && (work.scroll == 0u), "the next tool wraps to the first change");
    (void)EMBED_CALL(window_work.press, WorkCfg, .command_run = command_ran, .work = &work, .frame = &frame, .glyphs = &glyphs, .index = previous);
    cli_check(where_is("change 2 of 2") && (work.scroll == max), "the previous tool wraps to the last change");
    (void)EMBED_CALL(window_work.key, WorkCfg, .work = &work, .frame = &frame, .glyphs = &glyphs,
                     .name = "next-change");
    cli_check(where_is("change 1 of 2"), "next-change steps to the next change");
    (void)EMBED_CALL(window_work.key, WorkCfg, .work = &work, .frame = &frame, .glyphs = &glyphs,
                     .name = "previous-change");
    cli_check(where_is("change 2 of 2"), "previous-change steps to the change before");
    cli_check(!EMBED_CALL(window_work.key, WorkCfg, .work = &work, .frame = &frame, .glyphs = &glyphs, .name = "F7"),
              "F7 passes to the catalog, which gives the view the id");
    cli_check(
        EMBED_CALL(window_work.key, WorkCfg, .work = &work, .frame = &frame, .glyphs = &glyphs, .name = "Backspace") &&
            EMBED_CALL(window_work.text, WorkCfg, .work = &work, .frame = &frame, .text = "x", .length = 1ULL),
        "a key that edits and text typed are taken, the editor under the view left as it is");

    // the boxes: white space set aside through the CLI, and the rows read again. The structure box does nothing
    const unsigned int space = EMBED_CALL(
        window_work.hit, WorkCfg, .work_read = &work, .frame = &frame,
        .x = right - (3 * GUI_DIFFVIEW_TOOL) - GUI_DIFFVIEW_PAD - (2 * GUI_DIFFVIEW_BOX_WIDTH) + 4, .y = tools_y);
    const unsigned int structure =
        EMBED_CALL(window_work.hit, WorkCfg, .work_read = &work, .frame = &frame,
                   .x = right - (3 * GUI_DIFFVIEW_TOOL) - GUI_DIFFVIEW_PAD - GUI_DIFFVIEW_BOX_WIDTH + 4, .y = tools_y);
    cli_check((space == GUI_DIFFVIEW_SPACE) && (structure == GUI_DIFFVIEW_STRUCTURE), "the boxes are before the tools");
    (void)EMBED_CALL(window_work.press, WorkCfg, .command_run = command_ran, .work = &work, .frame = &frame, .glyphs = &glyphs, .index = space);
    int on = 0;
    int enabled = 0;
    EMBED_CALL(cli_diff_view_option_on.option_get, CliDiffViewOptionOnCfg, .option = CLI_DIFF_VIEW_SPACE, .on_out = &on,
               .enabled_out = &enabled);
    cli_check(on && enabled && where_is("change 1 of 1"),
              "the white space box sets white space aside, the indented line no change");
    (void)EMBED_CALL(window_work.press, WorkCfg, .command_run = command_ran, .work = &work, .frame = &frame, .glyphs = &glyphs, .index = structure);
    EMBED_CALL(cli_diff_view_option_on.option_get, CliDiffViewOptionOnCfg, .option = CLI_DIFF_VIEW_STRUCTURE,
               .on_out = &on, .enabled_out = &enabled);
    cli_check(!on && !enabled, "the structure box, which the CLI answers cannot be pressed, turns nothing");
    (void)EMBED_CALL(window_work.press, WorkCfg, .command_run = command_ran, .work = &work, .frame = &frame, .glyphs = &glyphs, .index = space);
    cli_check(where_is("change 1 of 2"), "the white space box pressed again shows the indented line changed");

    comments_checked(&work, &frame, &glyphs, &icons, palette, &raster, ground);

    // a file that does not differ: the CLI's sentence and no row
    open_err.at = 0ULL;
    cli_check(EMBED_CALL(cli_diff_view_source_err_msg.open, CliDiffViewSourceErrMsgCfg, .root = s_root,
                         .source = CLI_DIFF_VIEW_HEAD, .path = "same.txt", .err_msg = &open_err),
              "a file that does not differ opens");
    EMBED_CALL(window_work.open, WorkCfg, .work = &work, .table = gui_diffview_work_table(), .frame = &frame,
               .glyphs = &glyphs);
    drawn(&raster, &work, &frame, &glyphs, &icons, palette, ground);
    char empty_text[CLI_DIFF_VIEW_TEXT_MAX];
    const char *const empty = EMBED_CALL(cli_diff_view_at_row_length.empty, CliDiffViewAtRowLengthCfg,
                                         .length_out = &length, .text_out = empty_text);
    int sentence_drawn = 0;
    for (int x = frame.editor.x; x < frame.editor.x + 300; x += 1)
    {
        for (int y = body_y + GUI_DIFFVIEW_PAD; y < body_y + GUI_DIFFVIEW_PAD + GUI_DIFFVIEW_ROW; y += 1)
        {
            sentence_drawn = sentence_drawn || (pixel(&raster, x, y) != ground);
        }
    }
    cli_check(sentence_is(empty, length, "No changes since the last commit.") && sentence_drawn &&
                  (pixel(&raster, right_end, body_y + (3 * GUI_DIFFVIEW_ROW)) == ground),
              "the CLI's sentence is drawn in place of rows");

    // Escape closes the view through the host
    cli_check(
        EMBED_CALL(window_work.key, WorkCfg, .work = &work, .frame = &frame, .glyphs = &glyphs, .name = "Escape") &&
            !EMBED_CALL(window_work.is_open, WorkCfg, .work_read = &work) &&
            (EMBED_CALL(cli_diff_view_at_row_length.rows, CliDiffViewAtRowLengthCfg, .at = 0u) == 0u),
        "Escape closes the view and the CLI's compare");
    cli_check(EMBED_CALL(window_work.hit, WorkCfg, .work_read = &work, .frame = &frame, .x = right - 4, .y = tools_y) ==
                  WORK_OUTSIDE,
              "the editor is the editor's again");

    raster.pixels = NULL;
    raster.width = 0u;
    raster.height = 0u;
    EMBED_CALL(window_glyphs.free, GlyphsCfg, .glyphs = &glyphs);
    EMBED_CALL(window_block_size.free, BlockSizeCfg);
    return cli_on_check();
}
