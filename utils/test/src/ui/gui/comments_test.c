// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// comments_test.c: the review comments' check, the CLI's table and the Review pane. Three comments go on two files,
// each with a new id. One resolves, and the pane orders each file's open comments before its resolved ones. A comment
// sits at the nearest line with its text, as a list of lines has it and as the file on disk has it.
//
// The table saves into orior's folder, and a begin reads it back. A delete keeps the other comments whole, and an id
// is never used twice. The draft takes typed text, Enter and Backspace, which takes a whole UTF-8 character. A line's
// text keeps its whole length up to the bound, and the table refuses a comment past its room.
//
// The pane lists a row for each file and one for each comment. A press on a comment's row opens its file at the line
// where it sits, and the file's row draws its count in a pill
#include "../../../../../includes/window/block.h"
#include "../../../../../ui/cli/src/code/review_comments.h"
#include "../../../../../ui/cli/src/messages/messages.h"
#include "../../../../../ui/gui/src/comments.h"
#include "../cli/cli_check.h"

static char s_root[CLI_PATH_MAX_LEN];

// whether `length` bytes of `text` are `required`
static int text_is(const char *text, unsigned long long length, const char *required)
{
    return (length == cellul.len(&(CatenaFinitaCfg){.src = required, .cap = CLI_POOL_BYTES})) &&
           (memor.cmp(&(MemoriaCfg){.src = text, .other = required, .bytes = length}) == 0);
}

// whether the zero-ended `text` is `required`
static int same(const char *text, const char *required)
{
    return text_is(text, cellul.len(&(CatenaFinitaCfg){.src = text, .cap = CLI_POOL_BYTES}), required);
}

// the file `relative` of the tree written with `text`
static void file_written(const char *relative, const char *text)
{
    char path[CLI_PATH_MAX_LEN];
    EMBED_CALL(cli_root_internal.full, CliRootCtx, .root = s_root, .relative = relative, .joined = path);
    cli_check(EMBED_CALL(query_path_bytes_size_internal.file_write, QueryPathBytesSizeCtx, .path = path, .bytes = text,
                         .size = cellul.len(&(CatenaFinitaCfg){.src = text, .cap = CLI_POOL_BYTES})),
              relative);
}

// the comment `body` added on the line `line` of `path`, whose text is `text`: 1, or 0 with why into `err_msg`
static int added(const char *path, unsigned int line, const char *text, const char *body, VerbaLinea *err_msg)
{
    return EMBED_CALL(cli_comments.add, CliCommentsCfg, .path = path, .line = line, .text = text, .body = body,
                      .err_msg = err_msg);
}

// the comment of the id `id` into `comment`: 1, or 0 where none has it
static int comment_of(const char *id, CliComment *comment)
{
    const unsigned int at = EMBED_CALL(cli_comments.find, CliCommentsCfg, .id = id);
    return (at != CLI_COMMENTS_NONE) && EMBED_CALL(cli_comments.at, CliCommentsCfg, .at = at, .comment_out = comment);
}

// the table begun again from what orior's folder saved
static void begun_from_saved(void)
{
    char folder[CLI_PATH_MAX_LEN];
    cli_check(EMBED_CALL(cli_folder_internal.home_folder, CliFolderCtx, .folder_out = folder), "orior has a folder");
    CliStateEntries entries = cli_state_entries_alloc(&(CliStateEntriesCfg){.folder = folder, .owner = g_checks_owner});
    EMBED_CALL(cli_comments.begin, CliCommentsCfg, .root = s_root, .entries = &entries);
    cli_state_entries_release(&(CliStateEntriesCfg){.entries = &entries});
}

// the pane's row `row` as its text, the body of a comment or the path of a file
static int row_text_is(unsigned int row, const char *required)
{
    unsigned long long length = 0ULL;
    const char *const text = gui_comments_table.row_text(&(GuiPaneCfg){.row = row, .length_out = &length});
    return (text != NULL) && text_is(text, length, required);
}

// the CLI's half of the check: ids, resolve, the anchors, the save and the delete
static void table_checked(void)
{
    char why_text[CLI_ERR_MSG_MAX_LEN];
    VerbaLinea why = {why_text, sizeof(why_text), 0ULL};
    const unsigned long long before = EMBED_CALL(cli_comments.changes, CliCommentsCfg, .at = 0u);
    EMBED_CALL(cli_comments.begin, CliCommentsCfg, .root = s_root, .entries = NULL);
    cli_check((EMBED_CALL(cli_comments.count, CliCommentsCfg, .at = 0u) == 0u) &&
                  (EMBED_CALL(cli_comments.changes, CliCommentsCfg, .at = 0u) != before),
              "a tree begins with no comments, and the begin is a change");
    cli_check(added("a.txt", 2u, "two", "first", &why) && added("a.txt", 0u, "one", "second", &why) &&
                  added("b/c.txt", 4u, "x", "third", &why),
              "three comments go on two files");
    CliComment comment;
    cli_check(comment_of("c1", &comment) && same(comment.body, "first") && same(comment.path, "a.txt") &&
                  same(comment.text, "two") && (comment.line == 2u) && !comment.done && comment_of("c3", &comment) &&
                  same(comment.body, "third"),
              "each comment has the next id, with its path, line, line's text and body");
    cli_check(EMBED_CALL(cli_comments.find, CliCommentsCfg, .id = "c9") == CLI_COMMENTS_NONE,
              "an id that no comment has finds none");
    cli_check(EMBED_CALL(cli_comments.resolve, CliCommentsCfg, .id = "c2", .done = 1) && comment_of("c2", &comment) &&
                  comment.done && !EMBED_CALL(cli_comments.resolve, CliCommentsCfg, .id = "c9", .done = 1),
              "a comment resolves by its id, and an unknown id resolves nothing");

    // the anchor among lines: the nearest line with the text, the first of two as near; else its own, within them
    static const char *const s_lines[4] = {"zero", "two", "one", "two"};
    static const unsigned long long s_lengths[4] = {4ULL, 3ULL, 3ULL, 3ULL};
    unsigned int line = 99u;
    cli_check(EMBED_CALL(cli_comments.anchor, CliCommentsCfg, .at = 0u, .lines = s_lines, .lengths = s_lengths,
                         .length = 4u, .line_out = &line) &&
                  (line == 1u),
              "a comment sits at the nearest line with its text");
    cli_check(!EMBED_CALL(cli_comments.anchor, CliCommentsCfg, .at = 2u, .lines = s_lines, .lengths = s_lengths,
                          .length = 4u, .line_out = &line) &&
                  (line == 3u),
              "a comment whose text no line holds sits at its own line, within the lines, and is gone");

    // the anchor on disk: Windows line ends are not part of a line's text
    file_written("a.txt", "zero\r\none\r\nfresh\r\ntwo\n");
    cli_check(EMBED_CALL(cli_comments.anchored, CliCommentsCfg, .root = s_root, .at = 0u, .line_out = &line) &&
                  (line == 3u),
              "a comment sits where its line moved to in the file on disk, its end a CR and a LF");
    cli_check(!EMBED_CALL(cli_comments.anchored, CliCommentsCfg, .root = s_root, .at = 2u, .line_out = &line) &&
                  (line == 4u),
              "a comment on a file that is not on disk stays at its own line");

    // the save and the begin from it, and the ids after a delete
    begun_from_saved();
    cli_check((EMBED_CALL(cli_comments.count, CliCommentsCfg, .at = 0u) == 3u) && comment_of("c2", &comment) &&
                  comment.done && same(comment.body, "second") && comment_of("c3", &comment) &&
                  same(comment.path, "b/c.txt"),
              "the comments read back from orior's folder whole, resolved as they were");
    cli_check(added("b/c.txt", 1u, "y", "fourth", &why) && comment_of("c4", &comment),
              "a comment after the begin takes the id past the greatest");
    cli_check(EMBED_CALL(cli_comments.remove, CliCommentsCfg, .id = "c2") &&
                  (EMBED_CALL(cli_comments.count, CliCommentsCfg, .at = 0u) == 3u) && !comment_of("c2", &comment) &&
                  comment_of("c3", &comment) && same(comment.body, "third") && same(comment.text, "x") &&
                  comment_of("c4", &comment) && same(comment.body, "fourth"),
              "a delete takes the comment and keeps the others whole");
    cli_check(added("a.txt", 1u, "one", "fifth", &why) && comment_of("c5", &comment) && !comment_of("c2", &comment),
              "a deleted comment's id is not used again");
}

// The pane's half: the rows in their order, the press, the row's text and the pill. The table then holds c1 (a.txt,
// open), c3 and c4 (b/c.txt, open), and c5 (a.txt, open)
static void pane_checked(GuiRaster *raster, GuiGlyphs *glyphs, const GuiPalette *palette, const GuiFrame *frame)
{
    const GuiPaneTable *const table = &gui_comments_table;
    cli_check(EMBED_CALL(gui_pane.table_of, GuiPaneCfg, .tool = "review") == table, "the Review tool has the table");
    cli_check((table->rows(&(GuiPaneCfg){.table = table}) == 6u) && row_text_is(0u, "a.txt") &&
                  row_text_is(1u, "fifth") && row_text_is(2u, "first") && row_text_is(3u, "b/c.txt") &&
                  row_text_is(4u, "fourth") && row_text_is(5u, "third"),
              "a row for each file in the order of its path, each file's comments under it by line");
    cli_check(table->head(&(GuiPaneCfg){.table = table}) == 0, "the head says nothing while the tree has comments");
    cli_check(EMBED_CALL(cli_comments.resolve, CliCommentsCfg, .id = "c5", .done = 1) && row_text_is(1u, "first") &&
                  row_text_is(2u, "fifth"),
              "a resolved comment goes after the file's open ones as the table changes");

    GuiPaneOpen opened = {NULL, {0ULL, 0ULL}, 0, 0};
    cli_check(table->press(&(GuiPaneCfg){.table = table, .row = 1u, .root = s_root, .open_out = &opened}) &&
                  same(opened.path, "a.txt") && opened.placed && (opened.place.line == 3ULL),
              "a press on a comment's row opens its file at the line where it sits on disk");
    cli_check(table->press(&(GuiPaneCfg){.table = table, .row = 3u, .root = s_root, .open_out = &opened}) &&
                  same(opened.path, "b/c.txt") && !opened.placed,
              "a press on a file's row opens the file");

    // the pill: the file's row has a count at its right end, drawn over an opaque ground
    const GuiColor ground = 0xFF000000u;
    EMBED_CALL(gui_raster_rect_color.fill, GuiRasterRectColorCfg, .raster = raster, .rect = (GuiRect){0, 0, 1440, 920},
               .color = ground);
    GuiPane pane;
    EMBED_CALL(gui_pane.init, GuiPaneCfg, .pane = &pane);
    EMBED_CALL(gui_pane.draw, GuiPaneCfg, .table = table, .pane_read = &pane, .frame = frame, .raster = raster,
               .glyphs = glyphs, .palette = palette, .title = "Review", .tree = "");
    const GuiRect file_row =
        EMBED_CALL(gui_pane.row_rect, GuiPaneCfg, .table = table, .frame = frame, .pane_read = &pane, .row = 0u);
    // the pill's right end is the pane's padding in from the row's right, and its middle is the row's
    const int pill_x = file_row.x + file_row.width - GUI_PANE_PAD_LEFT - 2;
    const int pill_y = file_row.y + (file_row.height / 2);
    cli_check(raster->pixels[((unsigned int)pill_y * raster->width) + (unsigned int)pill_x] != ground,
              "the file's row draws its count in a pill at its right end");
}

// The draft: typed text, Backspace by whole characters, Enter, and the keep. Then a long line's whole text, and the
// table's room
static void draft_checked(void)
{
    char why_text[CLI_ERR_MSG_MAX_LEN];
    VerbaLinea why = {why_text, sizeof(why_text), 0ULL};
    CliComment comment;
    unsigned long long length = 0ULL;
    EMBED_CALL(cli_comments.draft_begin, CliCommentsCfg, .path = "a.txt", .line = 1u, .text = "one", .length = 3ULL);
    cli_check(EMBED_CALL(cli_comments.draft, CliCommentsCfg, .comment_out = &comment, .length_out = &length) &&
                  (length == 0ULL) && same(comment.path, "a.txt") && (comment.line == 1u),
              "a draft begins empty on its line");
    cli_check(!EMBED_CALL(cli_comments.draft_keep, CliCommentsCfg, .err_msg = &why) &&
                  text_is(why_text, why.at, cli_message("review-comments.empty")),
              "an empty draft is not kept, and the CLI says why");
    EMBED_CALL(cli_comments.draft_type, CliCommentsCfg, .text = "h\xc3\xa9llo", .length = 6ULL);
    for (unsigned int at = 0u; at < 4u; at += 1u)
    {
        (void)EMBED_CALL(cli_comments.draft_key, CliCommentsCfg, .name = "Backspace");
    }
    cli_check(EMBED_CALL(cli_comments.draft, CliCommentsCfg, .comment_out = &comment, .length_out = &length) &&
                  text_is(comment.body, length, "h"),
              "Backspace takes a whole character, the two bytes of an accented letter as one");
    EMBED_CALL(cli_comments.draft_type, CliCommentsCfg, .text = "i", .length = 1ULL);
    cli_check(EMBED_CALL(cli_comments.draft_key, CliCommentsCfg, .name = "Enter") &&
                  !EMBED_CALL(cli_comments.draft_key, CliCommentsCfg, .name = "F5"),
              "Enter goes to the draft, and a key it does not write does not");
    EMBED_CALL(cli_comments.draft_type, CliCommentsCfg, .text = "there", .length = 5ULL);
    const unsigned int before = EMBED_CALL(cli_comments.count, CliCommentsCfg, .at = 0u);
    cli_check(EMBED_CALL(cli_comments.draft_keep, CliCommentsCfg, .err_msg = &why) &&
                  (EMBED_CALL(cli_comments.count, CliCommentsCfg, .at = 0u) == before + 1u) &&
                  EMBED_CALL(cli_comments.at, CliCommentsCfg, .at = before, .comment_out = &comment) &&
                  same(comment.body, "hi\nthere") && same(comment.text, "one") && (comment.line == 1u) &&
                  !EMBED_CALL(cli_comments.draft, CliCommentsCfg, .comment_out = &comment, .length_out = &length),
              "the draft is kept as a comment of its lines, and no draft stays");
    EMBED_CALL(cli_comments.draft_begin, CliCommentsCfg, .path = "a.txt", .line = 0u, .text = "zero", .length = 4ULL);
    EMBED_CALL(cli_comments.draft_drop, CliCommentsCfg, .at = 0u);
    cli_check(!EMBED_CALL(cli_comments.draft, CliCommentsCfg, .comment_out = &comment, .length_out = &length),
              "a dropped draft is gone");

    // a line as long as the bound keeps its whole text, and sits at that line among lines
    static char s_long[CLI_COMMENTS_LINE];
    memor.set(&(MemoriaCfg){.dst = s_long, .val = 'a', .bytes = CLI_COMMENTS_LINE - 1u});
    s_long[CLI_COMMENTS_LINE - 1u] = '\0';
    EMBED_CALL(cli_comments.draft_begin, CliCommentsCfg, .path = "long.txt", .line = 0u, .text = s_long,
               .length = CLI_COMMENTS_LINE - 1u);
    EMBED_CALL(cli_comments.draft_type, CliCommentsCfg, .text = "long", .length = 4ULL);
    const unsigned int long_at = EMBED_CALL(cli_comments.count, CliCommentsCfg, .at = 0u);
    const char *const lines[2] = {"short", s_long};
    const unsigned long long lengths[2] = {5ULL, CLI_COMMENTS_LINE - 1u};
    unsigned int line = 0u;
    cli_check(
        EMBED_CALL(cli_comments.draft_keep, CliCommentsCfg, .err_msg = &why) &&
            EMBED_CALL(cli_comments.at, CliCommentsCfg, .at = long_at, .comment_out = &comment) &&
            (cellul.len(&(CatenaFinitaCfg){.src = comment.text, .cap = CLI_COMMENTS_TEXT}) == CLI_COMMENTS_LINE - 1u) &&
            EMBED_CALL(cli_comments.anchor, CliCommentsCfg, .at = long_at, .lines = lines, .lengths = lengths,
                       .length = 2u, .line_out = &line) &&
            (line == 1u),
        "a line as long as the compare's row keeps its whole text and is found again");

    // the table's room: the comments fill it, and the table refuses one more with why
    int filled = 1;
    for (unsigned int at = EMBED_CALL(cli_comments.count, CliCommentsCfg, .at = 0u); at < CLI_COMMENTS_MAX; at += 1u)
    {
        filled = filled && added("fill.txt", at, "f", "f", &why);
    }
    why.at = 0ULL;
    cli_check(filled && !added("fill.txt", 0u, "f", "f", &why) &&
                  (EMBED_CALL(cli_comments.count, CliCommentsCfg, .at = 0u) == CLI_COMMENTS_MAX) &&
                  text_is(why_text, why.at, cli_message("review-comments.no-room")),
              "the table takes comments up to its bound, and refuses the next with why");
}

int program_main(int word_count, char **words)
{
    (void)word_count;
    (void)words;
    (void)cli_pool_made(CLI_POOL_BYTES);
    cli_check(EMBED_CALL(gui_block_size.init, GuiBlockSizeCfg, .pages = &g_gui_pages, .width = CLI_CHECK_MONITOR_WIDTH,
                         .height = CLI_CHECK_MONITOR_HEIGHT),
              "the block is reserved for the monitor");
    char error_text[1024];
    VerbaLinea why = {error_text, sizeof(error_text), 0ULL};
    GuiGlyphs glyphs;
    if (!EMBED_CALL(gui_glyphs.init, GuiGlyphsCfg, .glyphs = &glyphs, .faces = &g_gui_faces, .err_msg = &why))
    {
        (void)mmgr_line_finish(&why);
        cli_check(0, error_text);
        return cli_on_check();
    }
    const GuiPalette *const palette = EMBED_CALL(gui_palette_scheme.palette, GuiPaletteCfg, .scheme = GUI_SCHEME_DARK);
    GuiFrame frame = {0};
    EMBED_CALL(gui_frame_scale.layout, GuiFrameScaleCfg, .frame = &frame, .width = 1440u, .height = 920u, .scale = 100);
    EMBED_CALL(gui_frame_displayed.side, GuiFrameDisplayedCfg, .frame = &frame, .displayed = 1);
    GuiRaster raster;
    cli_check(EMBED_CALL(gui_block_raster.init, GuiBlockRasterCfg, .raster = &raster, .width = 1440u, .height = 920u),
              "the raster is taken");
    cli_check_folder("comments_tree", s_root);

    table_checked();
    pane_checked(&raster, &glyphs, palette, &frame);
    draft_checked();

    raster.pixels = NULL;
    raster.width = 0u;
    raster.height = 0u;
    EMBED_CALL(gui_glyphs.free, GuiGlyphsCfg, .glyphs = &glyphs);
    EMBED_CALL(gui_block_size.free, GuiBlockSizeCfg);
    return cli_on_check();
}
