// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// reviewview_test.c: the review by structure over the editor, on a repository that the check makes. A function of a
// file changes, and a file that no grammar reads changes too. The review of the tree against its last commit opens
// with the rows of the CLI.
//
// A head row has a stripe at its left in the color of how the change touched its piece. A line put in has a tint, and a
// line that both texts share has none. A gap row holds a line across its middle.
//
// The close tool is at the bar's right. A press on a line put in closes the view and keeps its file and line for the
// window, once. The wheel scrolls no further than the rows fill the body. The view takes the keys that edit, and typed
// text. Escape closes the view and the CLI's review.
//
// The review of the last commit shows the same rows, and a commit that no repository holds refuses with a reason. A
// tree with no change shows the CLI's sentence and no row
#include "../../../../../includes/window/block.h"
#include "../../../../../ui/cli/src/code/git.h"
#include "../../../../../ui/cli/src/code/review.h"
#include "../../../../../ui/gui/src/gui_icons.h"
#include "../../../../../ui/gui/src/reviewview.h"
#include "../cli/cli_check.h"

static char s_root[PATH_MAX_LEN];

// git run at the root with `request`, `count` words, what it writes into `out`: 1, or 0 with why as the check's
// failure
static int git_written(const char *const *request, unsigned int count, VerbaLinea *out, const char *why_not)
{
    char why[ERR_MSG_MAX_LEN];
    VerbaLinea err_msg = {why, EMBED_SIZEOF(why), 0ULL};
    const int ran = EMBED_CALL(cli_git_root_out_count_err_msg.run, CliGitRootOutCountErrMsgCfg, .root = s_root,
                               .out = out, .count = count, .err_msg = &err_msg, .request = request);
    cli_check(ran, why_not);
    return ran;
}

// git run at the root with `request`, `count` words: 1, or 0 with why as the check's failure
static int git_ran(const char *const *request, unsigned int count, const char *why_not)
{
    char out_text[4096];
    VerbaLinea out = {out_text, EMBED_SIZEOF(out_text), 0ULL};
    return git_written(request, count, &out, why_not);
}

// the file `relative` of the tree written with `text`
static void file_written(const char *relative, const char *text)
{
    char path[PATH_MAX_LEN];
    EMBED_CALL(root_internal.full, JupyterRootCtx, .root = s_root, .relative = relative, .joined = path);
    cli_check(EMBED_CALL(query_path_bytes_size_internal.file_write, QueryPathBytesSizeCtx, .path = path, .bytes = text,
                         .size = cellul.len(&(CatenaFinitaCfg){.src = text, .cap = 4096ULL})),
              relative);
}

// the pixel at x, y of the raster
static Color pixel(const Raster *raster, int x, int y)
{
    // the pixel is inside the raster
    return raster->pixels[((unsigned int)y * raster->width) + (unsigned int)x];
}

// the raster positioned with `ground` and the view drawn over it
static void drawn(Raster *raster, const Work *work, const WindowFrame *frame, const Palette *palette, Color ground)
{
    EMBED_CALL(raster_rect_color.fill, RasterRectColorCfg, .raster = raster, .rect = (Rect){0, 0, 1440, 920},
               .color = ground);
    EMBED_CALL(window_work.draw, WorkCfg, .work_read = work, .frame = frame, .raster = raster, .palette = palette);
}

// each row's type as one letter, P, S, A, R, O or G, joined into `out`: whether that is `required`
static int types_are(const char *required)
{
    char out[64];
    VerbaLinea line = {out, EMBED_SIZEOF(out), 0ULL};
    const unsigned int rows = EMBED_CALL(cli_review_row_table.rows, CliReviewRowCfg, .at = 0u);
    for (unsigned int at = 0u; at < rows; at += 1u)
    {
        CliReviewRow row;
        if (EMBED_CALL(cli_review_row_table.row, CliReviewRowCfg, .at = at, .row_out = &row))
        {
            mmgr_line_ch(&line, "PSAROG"[row.type]);
        }
    }
    (void)mmgr_line_finish(&line);
    return cellul.eq(&(CatenaFinitaCfg){.src = out, .other = required, .cap = EMBED_SIZEOF(out)});
}

// the review of `commit`, EMBED_NULL for the tree, asked for and read to its end. 1 where it is open, or 0 with why
static int review_read_whole(const char *commit, VerbaLinea *err_msg)
{
    int open = 0;
    const unsigned long long until = clock_milliseconds() + 20000ULL;
    int ended =
        !EMBED_CALL(cli_review_opening.begin, CliReviewOpenCfg, .root = s_root, .commit = commit, .err_msg = err_msg);
    while (!ended && (clock_milliseconds() < until))
    {
        ended = EMBED_CALL(cli_review_opening.ended, CliReviewOpenCfg, .root = s_root, .err_msg = err_msg,
                           .open_out = &open);
        EMBED_CALL(query_milliseconds_internal.pause, QueryMillisecondsCtx, .milliseconds = 1u);
    }
    return open;
}

// the review opened over the editor for `commit`, EMBED_NULL for the tree: 1 where the CLI opened it
static int review_opened(Work *work, const WindowFrame *frame, const char *commit)
{
    char why[ERR_MSG_MAX_LEN];
    VerbaLinea err_msg = {why, EMBED_SIZEOF(why), 0ULL};
    const int opened = review_read_whole(commit, &err_msg);
    if (opened)
    {
        EMBED_CALL(window_work.open, WorkCfg, .work = work, .table = gui_reviewview_work_table(), .frame = frame);
    }
    return opened;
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
    EMBED_CALL(window_icons.init, IconsCfg, .shapes = gui_icons, .shapes_count = GUI_ICONS_COUNT);
    Raster raster;
    cli_check(EMBED_CALL(block_raster.init, BlockRasterCfg, .raster = &raster, .width = 1440u, .height = 920u),
              "the raster is taken");
    const Color ground = 0xFF102030u;

    // the repository: two functions and a note committed, then a line of the first function and the note changed
    cli_check_folder("reviewview_tree", s_root);
    char out_text[1024];
    VerbaLinea out = {out_text, EMBED_SIZEOF(out_text), 0ULL};
    cli_check(EMBED_CALL(cli_git_out.init, CliGitOutCfg, .folder_read = s_root, .out = &out, .err_msg = &why),
              "a repository is in the check's folder");
    const char *const name_set[3] = {"config", "user.name", "Check"};
    const char *const email_set[3] = {"config", "user.email", "check@orior.test"};
    const char *const added[3] = {"add", "-A", "."};
    const char *const committed[6] = {"-c", "commit.gpgsign=false", "commit", "-q", "-m", "first"};
    const char *const second[6] = {"-c", "commit.gpgsign=false", "commit", "-q", "-m", "second"};
    file_written("a.py", "def one():\n    return 1\n\n\ndef two():\n    return 3\n");
    file_written("notes.zzz", "one\n");
    (void)git_ran(name_set, 3u, "the repository has a committer's name");
    (void)git_ran(email_set, 3u, "and address");
    (void)git_ran(added, 3u, "the files are added");
    (void)git_ran(committed, 6u, "and committed");
    file_written("a.py", "def one():\n    return 2\n\n\ndef two():\n    return 3\n");
    file_written("notes.zzz", "two\n");

    Work work;
    EMBED_CALL(window_work.init, WorkCfg, .work = &work);
    cli_check(review_opened(&work, &frame, EMBED_NULL), "the tree's change opens against the last commit");
    cli_check(types_are("PSRAGO") && (work.scroll == 0u),
              "the view opens on the CLI's rows: the changed function's head and lines, a gap, the file named apart");
    char sides[256];
    VerbaLinea sides_line = {sides, EMBED_SIZEOF(sides), 0ULL};
    EMBED_CALL(cli_review_row_table.sentence, CliReviewRowCfg, .part = CLI_REVIEW_SENTENCE_SIDES, .out = &sides_line);
    (void)mmgr_line_finish(&sides_line);
    cli_check(cellul.eq(&(CatenaFinitaCfg){.src = sides, .other = "last commit, then working copy", .cap = 256ULL}),
              "the sides sentence is the CLI's");

    // the rows as the frame shows them: the bar over the body, a row each 20 pixels at the scale of the frame
    drawn(&raster, &work, &frame, palette, ground);
    const int body_y = frame.editor.y + GUI_REVIEWVIEW_BAR;
    const int right_end = frame.editor.x + frame.editor.width - 4;
    const int head_y = body_y + (GUI_REVIEWVIEW_ROW / 2);
    const int same_y = body_y + GUI_REVIEWVIEW_ROW + (GUI_REVIEWVIEW_ROW / 2);
    const int added_y = body_y + (3 * GUI_REVIEWVIEW_ROW) + (GUI_REVIEWVIEW_ROW / 2);
    const int gap_y = body_y + (4 * GUI_REVIEWVIEW_ROW) + (GUI_REVIEWVIEW_ROW / 2);
    cli_check((pixel(&raster, frame.editor.x + 1, head_y) != pixel(&raster, frame.editor.x + 5, head_y)) &&
                  (pixel(&raster, right_end, head_y) != ground),
              "a head row has a stripe at its left over a band across the view");
    cli_check(pixel(&raster, right_end, added_y) != ground, "a line put in is tinted");
    cli_check(pixel(&raster, right_end, same_y) == ground, "a line both texts share has no tint");
    cli_check((pixel(&raster, frame.editor.x + (frame.editor.width / 2), gap_y) != ground) &&
                  (pixel(&raster, frame.editor.x + (frame.editor.width / 2), gap_y - 4) == ground),
              "a gap row holds a line across its middle");

    // the close tool and the rows are where a press finds them
    const int tools_y = frame.editor.y + (GUI_REVIEWVIEW_BAR / 2);
    const int right = frame.editor.x + frame.editor.width - GUI_REVIEWVIEW_PAD;
    const unsigned int close = EMBED_CALL(window_work.hit, WorkCfg, .work_read = &work, .frame = &frame,
                                          .x = right - GUI_REVIEWVIEW_TOOL + 4, .y = tools_y);
    const unsigned int added_row = EMBED_CALL(window_work.hit, WorkCfg, .work_read = &work, .frame = &frame,
                                              .x = frame.editor.x + 200, .y = added_y);
    cli_check((close == GUI_REVIEWVIEW_CLOSE) && (added_row == GUI_REVIEWVIEW_ROWS + 3u),
              "the close tool is at the bar's right, and a row is under its band");

    // the wheel and the keys: no further than the rows fill the body, which holds them all
    cli_check(EMBED_CALL(window_work.wheel, WorkCfg, .work = &work, .frame = &frame, .x = frame.editor.x + 40,
                         .y = body_y + 40, .rows = 1000) &&
                  (work.scroll == 0u),
              "the wheel scrolls no further than the rows fill the body");
    cli_check(EMBED_CALL(window_work.key, WorkCfg, .work = &work, .frame = &frame, .name = "Down") &&
                  (work.scroll == 0u),
              "an arrow scrolls no further than the rows fill the body");
    cli_check(EMBED_CALL(window_work.key, WorkCfg, .work = &work, .frame = &frame, .name = "Backspace") &&
                  EMBED_CALL(window_work.text, WorkCfg, .work = &work, .frame = &frame, .text = "x", .length = 1ULL),
              "a key that edits and text typed are taken, the editor under the view left as it is");

    // a press on a row with no place does nothing, and a press on a line put in goes to its place
    char went[PATH_MAX_LEN];
    unsigned int line = 0u;
    (void)EMBED_CALL(window_work.press, WorkCfg, .work = &work, .frame = &frame, .index = GUI_REVIEWVIEW_ROWS + 4u);
    cli_check(EMBED_CALL(window_work.is_open, WorkCfg, .work_read = &work) && !gui_reviewview_went(went, &line),
              "a press on the gap leaves the view open and goes nowhere");
    (void)EMBED_CALL(window_work.press, WorkCfg, .work = &work, .frame = &frame, .index = added_row);
    cli_check(!EMBED_CALL(window_work.is_open, WorkCfg, .work_read = &work) &&
                  (EMBED_CALL(cli_review_row_table.rows, CliReviewRowCfg, .at = 0u) == 0u),
              "a press on a line put in closes the view and the CLI's review");
    cli_check(gui_reviewview_went(went, &line) &&
                  cellul.eq(&(CatenaFinitaCfg){.src = went, .other = "a.py", .cap = PATH_MAX_LEN}) && (line == 1u),
              "the window gets the line's file and its line from 0");
    cli_check(!gui_reviewview_went(went, &line), "and gets them once");

    // Escape closes the view through the host
    cli_check(review_opened(&work, &frame, EMBED_NULL), "the review opens again");
    cli_check(EMBED_CALL(window_work.key, WorkCfg, .work = &work, .frame = &frame, .name = "Escape") &&
                  !EMBED_CALL(window_work.is_open, WorkCfg, .work_read = &work) &&
                  !EMBED_CALL(cli_review_opening.is_open, CliReviewOpenCfg, .root = EMBED_NULL),
              "Escape closes the view and the CLI's review");

    // the last commit: the same rows. A commit that no repository holds refuses with a reason
    (void)git_ran(added, 3u, "the change is added");
    (void)git_ran(second, 6u, "and committed");
    const char *const head[2] = {"rev-parse", "HEAD"};
    char id[64];
    VerbaLinea id_line = {id, EMBED_SIZEOF(id), 0ULL};
    (void)git_written(head, 2u, &id_line, "the last commit's id is read");
    (void)mmgr_line_finish(&id_line);
    id[cellul.span_not(&(CatenaFinitaCfg){.src = id, .cap = id_line.at, .other = "\r\n"})] = '\0';
    cli_check(review_opened(&work, &frame, id), "the last commit's change opens");
    cli_check(types_are("PSRAGO"), "and shows the same rows");
    EMBED_CALL(window_work.close, WorkCfg, .work = &work);
    char refused[ERR_MSG_MAX_LEN];
    VerbaLinea refused_line = {refused, EMBED_SIZEOF(refused), 0ULL};
    cli_check(!review_read_whole("0123456789abcdef", &refused_line) && (refused_line.at != 0ULL),
              "a commit that no repository holds refuses with a reason");

    // a tree with no change: the CLI's sentence and no row
    cli_check(review_opened(&work, &frame, EMBED_NULL) &&
                  (EMBED_CALL(cli_review_row_table.rows, CliReviewRowCfg, .at = 0u) == 0u),
              "a tree with no change opens with no row");
    drawn(&raster, &work, &frame, palette, ground);
    int sentence_drawn = 0;
    for (int x = frame.editor.x; x < frame.editor.x + 300; x += 1)
    {
        for (int y = body_y + GUI_REVIEWVIEW_PAD; y < body_y + GUI_REVIEWVIEW_PAD + GUI_REVIEWVIEW_ROW; y += 1)
        {
            sentence_drawn = sentence_drawn || (pixel(&raster, x, y) != ground);
        }
    }
    cli_check(sentence_drawn && (pixel(&raster, right_end, body_y + (3 * GUI_REVIEWVIEW_ROW)) == ground),
              "the CLI's sentence is drawn in place of rows");
    EMBED_CALL(window_work.close, WorkCfg, .work = &work);

    raster.pixels = EMBED_NULL;
    raster.width = 0u;
    raster.height = 0u;
    EMBED_CALL(window_glyphs.free, GlyphsCfg);
    EMBED_CALL(window_block_size.free, BlockSizeCfg);
    return cli_on_check();
}
