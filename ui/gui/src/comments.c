// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// comments.c: the Review pane's rows as the CLI keeps the tree's comments. The files come in the order of their paths,
// and each file's comments come after it
#include "comments.h"

#include "../../cli/src/code/review_comments.h"
#include "../../cli/src/command_line/cli_internal.h"
#include "../../cli/src/command_line/commands.h"
#include "../../cli/src/messages/messages.h"
#include "explorer.h"

// A row of the pane: a file's, which names its first comment, or a comment's
typedef struct
{
    int file;
    unsigned int comment;
} CommentsRow;

// whether the comment `at` comes before the comment `other` in the pane: by its path, then open before resolved,
// then by its line
static int comments_before(const CliComment *at, const CliComment *other)
{
    const embed_iword order = memor.cmp(
        &(MemoriaCfg){.src = at->path,
                      .other = other->path,
                      .bytes = 1ULL + cellul.len(&(CatenaFinitaCfg){.src = at->path, .cap = CLI_PATH_MAX_LEN})});
    if (order != 0)
    {
        return order < 0;
    }
    if (at->done != other->done)
    {
        return !at->done;
    }
    return at->line < other->line;
}

// The pane's rows in their order into `rows`, room for twice CLI_COMMENTS_MAX: their count. Each comment goes after
// those before it, and a file's row goes before the first of its comments
static unsigned int comments_rows_built(CommentsRow *rows)
{
    const unsigned int count = cli_comments.count(&(CliCommentsCfg){.at = 0u});
    int placed[CLI_COMMENTS_MAX] = {0};
    unsigned int made = 0u;
    const char *last_path = NULL;
    for (unsigned int round = 0u; round < count; round += 1u)
    {
        unsigned int first = CLI_COMMENTS_NONE;
        CliComment best;
        for (unsigned int at = 0u; at < count; at += 1u)
        {
            CliComment one;
            if (!placed[at] && cli_comments.at(&(CliCommentsCfg){.at = at, .comment_out = &one}) &&
                ((first == CLI_COMMENTS_NONE) || comments_before(&one, &best)))
            {
                first = at;
                best = one;
            }
        }
        if (first == CLI_COMMENTS_NONE)
        {
            break;
        }
        placed[first] = 1;
        if ((last_path == NULL) ||
            !cellul.eq(&(CatenaFinitaCfg){.src = last_path, .other = best.path, .cap = CLI_PATH_MAX_LEN}))
        {
            rows[made] = (CommentsRow){1, first};
            made += 1u;
        }
        last_path = best.path;
        rows[made] = (CommentsRow){0, first};
        made += 1u;
    }
    return made;
}

// The pane's rows in their order, how many, and the CLI's count of changes that they follow. Each row's draw, press and
// menu reads the order. Thus the pane builds it again only where the count moved. An empty table and no change match
// the rows as they begin
static struct
{
    CommentsRow rows[2u * CLI_COMMENTS_MAX];
    unsigned int count;
    unsigned long long changes;
} s_comments_pane;

// the pane's rows, ordered again where the CLI's comments changed since the last order
static void comments_rows_follow(void)
{
    const unsigned long long changes = cli_comments.changes(&(CliCommentsCfg){.at = 0u});
    if (changes != s_comments_pane.changes)
    {
        s_comments_pane.count = comments_rows_built(s_comments_pane.rows);
        s_comments_pane.changes = changes;
    }
}

// the row `at` of the pane into `row`: 1, or 0 past them
static int comments_row_at(unsigned int at, CommentsRow *row)
{
    comments_rows_follow();
    if (at >= s_comments_pane.count)
    {
        return 0;
    }
    *row = s_comments_pane.rows[at];
    return 1;
}

static const char *comments_title(const GuiPaneCfg *args)
{
    (void)args;
    return cli_message("tool.review");
}

static unsigned int comments_rows(const GuiPaneCfg *args)
{
    (void)args;
    comments_rows_follow();
    return s_comments_pane.count;
}

// the head's row, where the tree has no comments
static int comments_head(const GuiPaneCfg *args)
{
    (void)args;
    return (cli_comments.count(&(CliCommentsCfg){.at = 0u}) == 0u) ? GUI_COMMENTS_HEAD : 0;
}

// how to leave a comment, quiet in the head's row
static void comments_head_draw(const GuiPaneCfg *args)
{
    const char *const said = cli_message("review-comments.no-comments");
    const int pad = EMBED_CALL(gui_pane_part.scaled, GuiPanePartCfg, .pane = args, .x = GUI_PANE_PAD_LEFT);
    (void)EMBED_CALL(gui_pane_part.text_draw, GuiPanePartCfg, .pane = args, .clipped = 1, .face = GUI_FACE_HEAD,
                     .size = GUI_COMMENTS_HEAD_SIZE, .x_f32 = (float)(args->rect.x + pad), .text = said,
                     .length = cellul.len(&(CatenaFinitaCfg){.src = said, .cap = CLI_ERR_MSG_MAX_LEN}),
                     .color = args->palette->text_3, .clip = args->rect);
}

// how many of the comments of the file `path` stay open
static unsigned int comments_open_of(const char *path)
{
    const unsigned int count = cli_comments.count(&(CliCommentsCfg){.at = 0u});
    unsigned int open = 0u;
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        CliComment one;
        open += (cli_comments.at(&(CliCommentsCfg){.at = at, .comment_out = &one}) && !one.done &&
                 cellul.eq(&(CatenaFinitaCfg){.src = one.path, .other = path, .cap = CLI_PATH_MAX_LEN}))
                    ? 1u
                    : 0u;
    }
    return open;
}

// A row drawn. A file's row has its name and folder, and its count of open comments in a pill at the right. A
// comment's row has its guide, its body's first line, and its line's number at the right
static void comments_row_draw(const GuiPaneCfg *args)
{
    GuiRaster *raster = args->raster;
    const GuiFrame *const frame = args->frame;
    const GuiPalette *const palette = args->palette;
    const GuiRect rect = args->rect;
    CommentsRow row;
    CliComment comment;
    if (!comments_row_at(args->row, &row) ||
        !cli_comments.at(&(CliCommentsCfg){.at = row.comment, .comment_out = &comment}))
    {
        return;
    }
    const int pad = EMBED_CALL(gui_pane_part.scaled, GuiPanePartCfg, .pane = args, .x = GUI_PANE_PAD_LEFT);
    // the rows are fewer than an int counts
    const int pointed = args->pane_read->pointed == (int)args->row;
    const GuiColor text_color = pointed ? palette->text : palette->text_2;
    if (row.file)
    {
        const int pill_x =
            EMBED_CALL(gui_pane_part.count_draw, GuiPanePartCfg, .pane = args, .x = GUI_PANE_PAD_LEFT, .clip = rect,
                       .count = comments_open_of(comment.path), .color = pointed ? palette->hover : palette->line);
        // the file's name is the last part of its path, and its folder the rest
        const unsigned long long length = cellul.len(&(CatenaFinitaCfg){.src = comment.path, .cap = CLI_PATH_MAX_LEN});
        unsigned long long name_at = length;
        while ((name_at > 0ULL) && (comment.path[name_at - 1ULL] != '/'))
        {
            name_at -= 1ULL;
        }
        const GuiRect text_clip =
            EMBED_CALL(gui_raster_one.rect_intersect, GuiRasterOneCfg,
                       .one = (GuiRect){rect.x, rect.y, pill_x - pad - rect.x, rect.height}, .other = args->clip);
        (void)EMBED_CALL(gui_explorer_file.file_draw, GuiExplorerFileCfg, .pane = args, .x = rect.x + pad,
                         .name = comment.path + name_at, .length = length - name_at, .folder = comment.path,
                         .folder_length = (name_at > 0ULL) ? (name_at - 1ULL) : 0ULL, .color = text_color,
                         .clip = text_clip);
        return;
    }
    const int x = EMBED_CALL(gui_pane.guides, GuiPaneCfg, .raster = raster, .palette = palette, .frame = frame,
                             .rect = rect, .clip = args->clip, .depth = 1u);
    char place_text[16];
    VerbaLinea place = {place_text, sizeof(place_text), 0ULL};
    mmgr_line_decimal(&place, comment.line + 1ULL, 1u);
    const float place_width = EMBED_CALL(gui_pane_part.text_width, GuiPanePartCfg, .pane = args, .face = GUI_FACE_CODE,
                                         .size = GUI_COMMENTS_PLACE_SIZE, .text = place_text, .length = place.at);
    const float place_x = (float)(rect.x + rect.width - pad) - place_width;
    (void)EMBED_CALL(gui_pane_part.text_draw, GuiPanePartCfg, .pane = args, .clipped = 1, .face = GUI_FACE_CODE,
                     .size = GUI_COMMENTS_PLACE_SIZE, .x_f32 = place_x, .text = place_text, .length = place.at,
                     .color = palette->text_3, .clip = rect);
    // the body's first line, quieter for a resolved comment
    unsigned long long first_line = 0ULL;
    while ((comment.body[first_line] != '\0') && (comment.body[first_line] != '\n'))
    {
        first_line += 1ULL;
    }
    (void)EMBED_CALL(gui_pane_part.text_draw, GuiPanePartCfg, .pane = args, .clipped = 1, .face = GUI_FACE_HEAD,
                     .size = GUI_COMMENTS_TEXT_SIZE, .x_f32 = (float)x, .text = comment.body, .length = first_line,
                     .color = comment.done ? palette->text_3 : text_color,
                     .clip = EMBED_CALL(gui_raster_one.rect_intersect, GuiRasterOneCfg,
                                        .one = (GuiRect){rect.x, rect.y, (int)place_x - pad - rect.x, rect.height},
                                        .other = args->clip));
}

// a comment's row pressed opens its file at the line where it sits, and a file's row opens the file
static int comments_press(const GuiPaneCfg *args)
{
    CommentsRow row;
    CliComment comment;
    if (!comments_row_at(args->row, &row) ||
        !cli_comments.at(&(CliCommentsCfg){.at = row.comment, .comment_out = &comment}))
    {
        return 0;
    }
    unsigned int line = comment.line;
    if (!row.file && (args->root != NULL))
    {
        (void)cli_comments.anchored(&(CliCommentsCfg){.root = args->root, .at = row.comment, .line_out = &line});
    }
    // the path lies in the CLI's table, which keeps it past the press
    *args->open_out = (GuiPaneOpen){comment.path, {row.file ? 0ULL : line, 0ULL}, !row.file, 0};
    return 1;
}

// A comment's menu: the Review popup of the catalog, each row run with the comment's id. A file's row has none
static int comments_menu(const GuiPaneCfg *args)
{
    // the id, copied into the window thread's own buffer, which stays while the menu does
    static char s_menu_id[CLI_COMMENT_ID];
    CommentsRow row;
    CliComment comment;
    if (!comments_row_at(args->row, &row) || row.file ||
        !cli_comments.at(&(CliCommentsCfg){.at = row.comment, .comment_out = &comment}))
    {
        return 0;
    }
    (void)cellul.copy(&(CatenaFinitaCfg){.dst = s_menu_id, .src = comment.id, .cap = sizeof(s_menu_id)});
    cli_menus_own_begin();
    return cli_menus_popup(&(CliMenusCfg){.word = "review", .item_args = s_menu_id});
}

// Return the text of the row `row` and put its byte count into `length_out`: a comment's body, or a file's path.
// Return NULL if there is no such row
static const char *comments_row_text(const GuiPaneCfg *args)
{
    static CliComment s_named;
    CommentsRow row;
    if (!comments_row_at(args->row, &row) ||
        !cli_comments.at(&(CliCommentsCfg){.at = row.comment, .comment_out = &s_named}))
    {
        *args->length_out = 0ULL;
        return NULL;
    }
    const char *const text = row.file ? s_named.path : s_named.body;
    *args->length_out = cellul.len(&(CatenaFinitaCfg){.src = text, .cap = CLI_COMMENTS_DRAFT});
    return text;
}

const GuiPaneTable gui_comments_table = {
    .row_text = comments_row_text,
    .tool = "review",
    .title = comments_title,
    .rows = comments_rows,
    .head = comments_head,
    .head_draw = comments_head_draw,
    .row_draw = comments_row_draw,
    .press = comments_press,
    .menu = comments_menu,
};
