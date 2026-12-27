// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// comments.c: the Review pane's rows as the CLI keeps the tree's comments. The files come in the order of their paths,
// and each file's comments come after it. The comments of the branch's pull request come after all of them, in the
// order of their ids (forge_comments.h)
#include "comments.h"

#include "../../../includes/program/command_line/command_line_base.h"
#include "../../../includes/program/command_line/commands.h"
#include "../../../includes/text/messages/messages.h"
#include "../../cli/src/code/forge_comments.h"
#include "../../cli/src/code/review_comments.h"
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
    const embed_iword order =
        memor.cmp(&(MemoriaCfg){.src = at->path,
                                .other = other->path,
                                .bytes = 1ULL + cellul.len(&(CatenaFinitaCfg){.src = at->path, .cap = PATH_MAX_LEN})});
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
    const char *last_path = EMBED_NULL;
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
        if ((last_path == EMBED_NULL) ||
            !cellul.eq(&(CatenaFinitaCfg){.src = last_path, .other = best.path, .cap = PATH_MAX_LEN}))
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

// The comment of the pull request at the row `at` of the pane into `comment`: 1, or 0 where the row is the tree's own
// or past them. The pull request's rows come after the tree's own
static int comments_forge_at(unsigned int at, CliForgeComment *comment)
{
    comments_rows_follow();
    return (at >= s_comments_pane.count) &&
           cli_forge_comments.at(&(CliForgeCommentsCfg){.at = at - s_comments_pane.count, .comment_out = comment});
}

static const char *comments_title(const GuiPaneCfg *args)
{
    (void)args;
    return command_line_message("tool.review");
}

// the tree's own rows, then a row for each comment of the pull request. The first count starts the read of them
static unsigned int comments_rows(const GuiPaneCfg *args)
{
    comments_rows_follow();
    return s_comments_pane.count + cli_forge_comments.count(&(CliForgeCommentsCfg){.root = args->root});
}

// the head's row, where the tree and the pull request have no comments
static int comments_head(const GuiPaneCfg *args)
{
    return ((cli_comments.count(&(CliCommentsCfg){.at = 0u}) == 0u) &&
            (cli_forge_comments.count(&(CliForgeCommentsCfg){.root = args->root}) == 0u))
               ? GUI_COMMENTS_HEAD
               : 0;
}

// how to leave a comment, quiet in the head's row
static void comments_head_draw(const GuiPaneCfg *args)
{
    const char *const said = command_line_message("review-comments.no-comments");
    const int pad = EMBED_CALL(gui_pane_part.scaled, GuiPanePartCfg, .pane = args, .x = TREE_ROW_PAD);
    (void)EMBED_CALL(gui_pane_part.text_draw, GuiPanePartCfg, .pane = args, .clipped = 1, .face = FACE_HEAD,
                     .size = GUI_COMMENTS_HEAD_SIZE, .x_f32 = (float)(args->rect.x + pad), .text = said,
                     .length = cellul.len(&(CatenaFinitaCfg){.src = said, .cap = ERR_MSG_MAX_LEN}),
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
                 cellul.eq(&(CatenaFinitaCfg){.src = one.path, .other = path, .cap = PATH_MAX_LEN}))
                    ? 1u
                    : 0u;
    }
    return open;
}

// A comment's row drawn: its guide, the first line of `body`, and `place` at the right, `length` bytes. The body is
// quieter where `done`
typedef struct
{
    const GuiPaneCfg *pane;
    const char *body;
    const char *place;
    unsigned long long length;
    int done;
} CommentsDrawCtx;
EMBED_INLINE void comments_comment_draw(const CommentsDrawCtx *args)
{
    const GuiPaneCfg *const pane = args->pane;
    const Palette *const palette = pane->palette;
    const Rect rect = pane->rect;
    const int pad = EMBED_CALL(gui_pane_part.scaled, GuiPanePartCfg, .pane = pane, .x = TREE_ROW_PAD);
    // the rows are fewer than an int counts
    const int pointed =
        EMBED_CALL(gui_pane_record.state, GuiPaneCfg, .pane_number = pane->pane_number)->pointed == (int)pane->row;
    const Color text_color = pointed ? palette->text : palette->text_2;
    const int x = EMBED_CALL(gui_pane.guides, GuiPaneCfg, .raster = pane->raster, .palette = palette,
                             .frame = pane->frame, .rect = rect, .clip = pane->clip, .depth = 1u);
    const float place_width = EMBED_CALL(gui_pane_part.text_width, GuiPanePartCfg, .pane = pane, .face = FACE_CODE,
                                         .size = GUI_COMMENTS_PLACE_SIZE, .text = args->place, .length = args->length);
    const float place_x = (float)(rect.x + rect.width - pad) - place_width;
    (void)EMBED_CALL(gui_pane_part.text_draw, GuiPanePartCfg, .pane = pane, .clipped = 1, .face = FACE_CODE,
                     .size = GUI_COMMENTS_PLACE_SIZE, .x_f32 = place_x, .text = args->place, .length = args->length,
                     .color = palette->text_3, .clip = rect);
    // the body's first line, as far as its end
    const unsigned long long body_length = cellul.len(&(CatenaFinitaCfg){.src = args->body, .cap = CLI_COMMENTS_DRAFT});
    const unsigned long long first_line =
        EMBED_CALL(cellul.span_not, CatenaFinitaCfg, .src = args->body, .cap = body_length, .other = "\n");
    (void)EMBED_CALL(gui_pane_part.text_draw, GuiPanePartCfg, .pane = pane, .clipped = 1, .face = FACE_HEAD,
                     .size = GUI_COMMENTS_TEXT_SIZE, .x_f32 = (float)x, .text = args->body, .length = first_line,
                     .color = args->done ? palette->text_3 : text_color,
                     .clip = EMBED_CALL(raster_one.rect_intersect, RasterOneCfg,
                                        .one = (Rect){rect.x, rect.y, (int)place_x - pad - rect.x, rect.height},
                                        .other = pane->clip));
}

// A comment of the pull request drawn, with its file and line at the right
EMBED_INLINE void comments_forge_draw(const GuiPaneCfg *args, const CliForgeComment *comment)
{
    char place_text[PATH_MAX_LEN + 24u];
    VerbaLinea place = {place_text, EMBED_SIZEOF(place_text), 0ULL};
    mmgr_line_put_n(&place, comment->path, comment->path_length);
    if (comment->line != 0ULL)
    {
        mmgr_line_ch(&place, ':');
        mmgr_line_decimal(&place, comment->line, 1u);
    }
    const unsigned long long length = mmgr_line_finish(&place);
    EMBED_CALL(comments_comment_draw, CommentsDrawCtx, .pane = args, .body = comment->text, .place = place_text,
               .length = length, .done = comment->done);
}

// A row drawn. A file's row has its name and folder, and its count of open comments in a pill at the right. A
// comment's row has its guide, its body's first line, and its line's number at the right. A row of the pull request
// has its file and its line at the right
static void comments_row_draw(const GuiPaneCfg *args)
{
    const Palette *const palette = args->palette;
    const Rect rect = args->rect;
    static CliForgeComment s_forge;
    if (comments_forge_at(args->row, &s_forge))
    {
        comments_forge_draw(args, &s_forge);
        return;
    }
    CommentsRow row;
    CliComment comment;
    if (!comments_row_at(args->row, &row) ||
        !cli_comments.at(&(CliCommentsCfg){.at = row.comment, .comment_out = &comment}))
    {
        return;
    }
    const int pad = EMBED_CALL(gui_pane_part.scaled, GuiPanePartCfg, .pane = args, .x = TREE_ROW_PAD);
    // the rows are fewer than an int counts
    const int pointed =
        EMBED_CALL(gui_pane_record.state, GuiPaneCfg, .pane_number = args->pane_number)->pointed == (int)args->row;
    const Color text_color = pointed ? palette->text : palette->text_2;
    if (row.file)
    {
        const int pill_x =
            EMBED_CALL(gui_pane_part.count_draw, GuiPanePartCfg, .pane = args, .x = TREE_ROW_PAD, .clip = rect,
                       .count = comments_open_of(comment.path), .color = pointed ? palette->hover : palette->line);
        // the file's name is the last part of its path, and its folder the rest
        const unsigned long long length = cellul.len(&(CatenaFinitaCfg){.src = comment.path, .cap = PATH_MAX_LEN});
        unsigned long long name_at = length;
        while ((name_at > 0ULL) && (comment.path[name_at - 1ULL] != '/'))
        {
            name_at -= 1ULL;
        }
        const Rect text_clip =
            EMBED_CALL(raster_one.rect_intersect, RasterOneCfg,
                       .one = (Rect){rect.x, rect.y, pill_x - pad - rect.x, rect.height}, .other = args->clip);
        (void)EMBED_CALL(gui_explorer_file.file_draw, GuiExplorerFileCfg, .pane = args, .x = rect.x + pad,
                         .name = comment.path + name_at, .length = length - name_at, .folder = comment.path,
                         .folder_length = (name_at > 0ULL) ? (name_at - 1ULL) : 0ULL, .color = text_color,
                         .clip = text_clip);
        return;
    }
    char place_text[16];
    VerbaLinea place = {place_text, EMBED_SIZEOF(place_text), 0ULL};
    mmgr_line_decimal(&place, comment.line + 1ULL, 1u);
    const unsigned long long length = mmgr_line_finish(&place);
    EMBED_CALL(comments_comment_draw, CommentsDrawCtx, .pane = args, .body = comment.body, .place = place_text,
               .length = length, .done = comment.done);
}

// a comment's row pressed opens its file at the line where it sits, and a file's row opens the file
static int comments_press(const GuiPaneCfg *args)
{
    // the pull request's comment stays in this buffer, which keeps its path past the press
    static CliForgeComment s_pressed;
    if (comments_forge_at(args->row, &s_pressed))
    {
        *args->open_out =
            (GuiPaneOpen){s_pressed.path, {(s_pressed.line != 0ULL) ? s_pressed.line - 1ULL : 0ULL, 0ULL}, 1, 0};
        return 1;
    }
    CommentsRow row;
    CliComment comment;
    if (!comments_row_at(args->row, &row) ||
        !cli_comments.at(&(CliCommentsCfg){.at = row.comment, .comment_out = &comment}))
    {
        return 0;
    }
    unsigned int line = comment.line;
    if (!row.file && (args->root != EMBED_NULL))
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
    // the id, copied into the window thread's own buffer, which stays while the menu does. A pull request's id is
    // the longer of the two
    static char s_menu_id[CLI_FORGE_COMMENT_ID];
    static CliForgeComment s_forge;
    CommentsRow row;
    CliComment comment;
    if (comments_forge_at(args->row, &s_forge))
    {
        (void)cellul.copy(&(CatenaFinitaCfg){.dst = s_menu_id, .src = s_forge.id, .cap = EMBED_SIZEOF(s_menu_id)});
    }
    else if (!comments_row_at(args->row, &row) || row.file ||
             !cli_comments.at(&(CliCommentsCfg){.at = row.comment, .comment_out = &comment}))
    {
        return 0;
    }
    else
    {
        (void)cellul.copy(&(CatenaFinitaCfg){.dst = s_menu_id, .src = comment.id, .cap = EMBED_SIZEOF(s_menu_id)});
    }
    menus_own_begin();
    return menus_popup(&(MenusCfg){.word = "review", .item_args = s_menu_id});
}

// Return the text of the row `row` and put its byte count into `length_out`: a comment's body, or a file's path.
// Return EMBED_NULL if there is no such row
static const char *comments_row_text(const GuiPaneCfg *args)
{
    static CliForgeComment s_forge;
    if (comments_forge_at(args->row, &s_forge))
    {
        *args->length_out = s_forge.text_length;
        return s_forge.text;
    }
    static CliComment s_named;
    CommentsRow row;
    if (!comments_row_at(args->row, &row) ||
        !cli_comments.at(&(CliCommentsCfg){.at = row.comment, .comment_out = &s_named}))
    {
        *args->length_out = 0ULL;
        return EMBED_NULL;
    }
    const char *const text = row.file ? s_named.path : s_named.body;
    *args->length_out = cellul.len(&(CatenaFinitaCfg){.src = text, .cap = CLI_COMMENTS_DRAFT});
    return text;
}

static const GuiPaneTable s_pane_table = {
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

const GuiPaneTable *gui_comments_pane_table(void)
{
    return &s_pane_table;
}
