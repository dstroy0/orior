// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// cli_preview.c: the preview's state, one for the window. It holds the mode, and the view that it is bound to with its
// path, in a cell with the size of the two. Also the text last arranged, in a cell of its own, the items set out from
// it, the width they had, and the rectangle's height. Then the scroll top, and when the call last looked at the text.
// Last, the view's top and the cursor's line last seen, and the marked block.
//
// A look reads the view's text through the document store, and sets it out again only where it differs from the last
// text set out. A binary search over the blocks' starts finds a block. They are in order by top and by line, as the
// layout sets them out in the source's order.
#include "embed_types.h"
#include "preview.h"

#include "../../../../includes/develop/editor/document.h"
#include "../../../../includes/develop/editor/view.h"
#include "../../../../includes/program/command_line/command_line.h"
#include "../../../../includes/program/machine/report.h"
#include "../../../../includes/program/plugins/plugins.h"
#include "../../../../includes/text/text.h"
#include "ascii_persona_bitorum/ascii_persona_bitorum.h"
#include "latex_faces.h"
#include "latex_pictures.h"
#include "preview_latex.h"
#include "preview_markdown.h"
#include "preview_pdf.h"

// a scale's whole, in percent; a line's fraction's whole; and no block
#define PREVIEW_SCALE_ONE 100
#define PREVIEW_FRACTION 65536ULL
#define PREVIEW_NONE_AT 0xffffffffu
// the unscaled pixels that an arrow key moves the pages of a PDF file by
#define PREVIEW_ROW 60

// A path's ending and the type of preview it has
typedef struct
{
    const char *ending;
    unsigned int type;
} PreviewEnding;

// the endings of preview.js TYPES, in its order
static const PreviewEnding s_endings[] = {
    {"md", CLI_PREVIEW_MARKDOWN},   {"markdown", CLI_PREVIEW_MARKDOWN}, {"mdown", CLI_PREVIEW_MARKDOWN},
    {"mkd", CLI_PREVIEW_MARKDOWN},  {"mdx", CLI_PREVIEW_MARKDOWN},      {"html", CLI_PREVIEW_HTML},
    {"htm", CLI_PREVIEW_HTML},      {"xhtml", CLI_PREVIEW_HTML},        {"css", CLI_PREVIEW_CSS},
    {"svg", CLI_PREVIEW_SVG},       {"mmd", CLI_PREVIEW_MERMAID},       {"mermaid", CLI_PREVIEW_MERMAID},
    {"tex", CLI_PREVIEW_LATEX},     {"latex", CLI_PREVIEW_LATEX},       {"ltx", CLI_PREVIEW_LATEX},
    {"http", CLI_PREVIEW_REQUESTS}, {"rest", CLI_PREVIEW_REQUESTS},     {"pdf", CLI_PREVIEW_PDF},
};

// the modes' words, as the setting saves them and the command reads them, in the modes' order
static const char *const s_mode_words[3] = {"off", "beside", "alone"};

// The preview: its mode, and its share of the editor's width beside the text in thousandths, with 0 for half. Then the
// type of the bound view, and whether it has a view, with its key and its path. Also the text last set out with its
// bytes, in a movable cell of its own, EMBED_NULL where it has no bytes. Then the items set out from it, and whether
// they are for it.
//
// Then the last write and the size of the PDF file that the preview last looked at.
//
// Then the width they had and the rectangle's height, in unscaled pixels, and the frame's scale in percent. Then the
// scroll top in the items' unit, the millisecond of the last look at the text, and the view's top last seen. Last,
// whether the cursor's line showed and which it was, and the marked block, PREVIEW_NONE_AT for none. The count of the
// changes of the LaTeX faces at the layout follows them
typedef struct
{
    unsigned int mode;
    unsigned int share;
    unsigned int type;
    int bound;
    char key[PATH_MAX_LEN];
    char path[PATH_MAX_LEN];
    const CarcerMovableEntry *source_cell;
    unsigned long long source_length;
    CliPreviewItems items;
    int positioned;
    unsigned long long file_modified;
    unsigned long long file_size;
    int width_px;
    int height_px;
    int top_px;
    unsigned long long looked_ms;
    unsigned long long editor_top;
    int cursor_seen;
    unsigned long long cursor_line;
    unsigned int marked;
    unsigned int face_changes;
} Preview;

static Preview s_preview = {.marked = PREVIEW_NONE_AT};

typedef struct
{
    const char *key;
    const char *path;
    int top_px;
    unsigned long long line;
    unsigned int mode;
    const char *text;
    unsigned int length;
    CliPreviewOpen *open_out;
    char *folder_out;
    unsigned int at;
    const CarcerMovableEntry *cell;
    const CliPreviewItem *item;
    int here;
    int pixels;
} PreviewCtx;

// whether the bound view is of a PDF file, which shows its pages alone
static int preview_sheets(void)
{
    return s_preview.bound && (s_preview.type == CLI_PREVIEW_PDF);
}

// the mode that the bound view shows in
static unsigned int preview_mode_shown(void)
{
    return preview_sheets() ? CLI_PREVIEW_ALONE : s_preview.mode;
}

// the unscaled pixels that the pages fill across: the rectangle's width less a pad on each side, at least one
EMBED_INLINE int pages_wide(const PreviewCtx *args)
{
    (void)args;
    const int wide = s_preview.width_px - (2 * CLI_PREVIEW_PAD);
    return (wide > 0) ? wide : 1;
}

// `pixels` unscaled pixels of the rectangle in the items' unit. Items with no pages take a pixel as their unit
EMBED_INLINE int pixels_units(const PreviewCtx *args)
{
    if (s_preview.items.pages == 0u)
    {
        return args->pixels;
    }
    // a rectangle's pixels times a page's width in hundredths of a point is far inside a long long
    return (int)(((long long)args->pixels * (long long)s_preview.items.page_width) /
                 (long long)EMBED_CALL(pages_wide, PreviewCtx, .pixels = 0));
}

// the movable cell `cell` released, none where it is EMBED_NULL
EMBED_INLINE void cell_released(const PreviewCtx *args)
{
    if (args->cell != EMBED_NULL)
    {
        (void)g_platform_guard->movable_buf_release(args->cell, g_preview_owner);
    }
}

// the items let go with the text they came from, with none set out and none marked
EMBED_INLINE void items_released(const PreviewCtx *args)
{
    (void)args;
    EMBED_CALL(cell_released, PreviewCtx, .cell = s_preview.items.cell);
    EMBED_CALL(cell_released, PreviewCtx, .cell = s_preview.items.text_cell);
    s_preview.items = (CliPreviewItems){0};
    EMBED_CALL(cell_released, PreviewCtx, .cell = s_preview.source_cell);
    s_preview.source_cell = EMBED_NULL;
    s_preview.source_length = 0ULL;
    s_preview.positioned = 0;
    s_preview.marked = PREVIEW_NONE_AT;
}

// `top_px` no higher than the first item and no lower than the last fills the rectangle
EMBED_INLINE int top_clamped(const PreviewCtx *args)
{
    const int max = s_preview.items.height - EMBED_CALL(pixels_units, PreviewCtx, .pixels = s_preview.height_px);
    const int lowest = (max > 0) ? max : 0;
    if (args->top_px < 0)
    {
        return 0;
    }
    return (args->top_px > lowest) ? lowest : args->top_px;
}

// the last block whose top is at max `top_px`, PREVIEW_NONE_AT where none is
EMBED_INLINE unsigned int block_by_top(const PreviewCtx *args)
{
    const unsigned int count = s_preview.items.blocks;
    CliPreviewBlock first = {0};
    (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){.cell = s_preview.items.cell,
                                                                 .offset = CLI_PREVIEW_BLOCK_AT(&s_preview.items, 0u),
                                                                 .dst = &first,
                                                                 .bytes = EMBED_SIZEOF(first)});
    if ((count == 0u) || (first.top > args->top_px))
    {
        return PREVIEW_NONE_AT;
    }
    unsigned int low = 0u;
    unsigned int high = count;
    while ((high - low) > 1u)
    {
        const unsigned int middle = low + ((high - low) / 2u);
        CliPreviewBlock probed = {0};
        (void)g_platform_guard->movable_buf_read(
            &(CarcerMovableCfg){.cell = s_preview.items.cell,
                                .offset = CLI_PREVIEW_BLOCK_AT(&s_preview.items, middle),
                                .dst = &probed,
                                .bytes = EMBED_SIZEOF(probed)});
        if (probed.top <= args->top_px)
        {
            low = middle;
        }
        else
        {
            high = middle;
        }
    }
    return low;
}

// the number of the block at the place `at` in the order of the blocks' lines
EMBED_INLINE unsigned int block_of_rank(const PreviewCtx *args)
{
    unsigned int block = 0u;
    (void)g_platform_guard->movable_buf_read(
        &(CarcerMovableCfg){.cell = s_preview.items.cell,
                            .offset = CLI_PREVIEW_ORDER_AT(&s_preview.items, args->at),
                            .dst = &block,
                            .bytes = EMBED_SIZEOF(block)});
    return block;
}

// the line of the block at the place `at` in the order of the blocks' lines
EMBED_INLINE unsigned int line_of_rank(const PreviewCtx *args)
{
    CliPreviewBlock ranked = {0};
    (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){
        .cell = s_preview.items.cell,
        .offset = CLI_PREVIEW_BLOCK_AT(&s_preview.items, EMBED_CALL(block_of_rank, PreviewCtx, .at = args->at)),
        .dst = &ranked,
        .bytes = EMBED_SIZEOF(ranked)});
    return ranked.line;
}

// The place in the order of the blocks' lines of the last block whose line is at max `line`. It is PREVIEW_NONE_AT
// where none is
EMBED_INLINE unsigned int block_by_line(const PreviewCtx *args)
{
    const unsigned int count = s_preview.items.blocks;
    if ((count == 0u) || (EMBED_CALL(line_of_rank, PreviewCtx, .at = 0u) > args->line))
    {
        return PREVIEW_NONE_AT;
    }
    unsigned int low = 0u;
    unsigned int high = count;
    while ((high - low) > 1u)
    {
        const unsigned int middle = low + ((high - low) / 2u);
        if (EMBED_CALL(line_of_rank, PreviewCtx, .at = middle) <= args->line)
        {
            low = middle;
        }
        else
        {
            high = middle;
        }
    }
    return low;
}

// the top put at `top_px`, bounded. In the beside mode, the call passes the source line at it to the bound view as its
// scroll. It reads the view's top back. Thus the follow leads nothing
EMBED_INLINE void top_led(const PreviewCtx *args)
{
    s_preview.top_px = EMBED_CALL(top_clamped, PreviewCtx, .top_px = args->top_px);
    // items with no blocks have no source line to lead the view to
    if ((preview_mode_shown() != CLI_PREVIEW_BESIDE) || !s_preview.bound || (s_preview.items.blocks == 0u))
    {
        return;
    }
    const ViewInput scrolled = {
        .type = VIEW_SCROLL,
        .top = EMBED_CALL(cli_preview_scroll.line_at, CliPreviewScrollCfg, .top_px = s_preview.top_px)};
    char why[ERR_MSG_MAX_LEN];
    VerbaLinea err_msg = {why, EMBED_SIZEOF(why), 0ULL};
    (void)EMBED_CALL(view_input_table.input, ViewInputCfg, .key = s_preview.key, .input = &scrolled,
                     .err_msg = &err_msg);
    s_preview.editor_top = editor_view_top(&(ViewAtCfg){.key = s_preview.key});
}

// the slug of the character `at` of a heading's text, as GitHub writes an anchor. A character or digit goes to lower
// case, a space to a dash, and a dash or an underscore stays as it is. The slug's character, 0 where it has none
EMBED_INLINE unsigned char slug_character(const PreviewCtx *args)
{
    const unsigned char one = (unsigned char)args->text[args->at];
    // Explicit cast reads the byte as its code point
    if (ascii.in(&(AsciiCfg){.type = MMGR_ASCII_UPPER, .byte = (embed_u8)one}))
    {
        // a capital lowered stays a byte
        return (unsigned char)(one + 32u);
    }
    // Explicit cast reads the byte as its code point
    if ((ascii.in(&(AsciiCfg){.type = MMGR_ASCII_LOWER, .byte = (embed_u8)one})) ||
        (ascii.in(&(AsciiCfg){.type = MMGR_ASCII_NUM, .byte = (embed_u8)one})) || (one == '-') || (one == '_') ||
        (one >= 0x80u))
    {
        return one;
    }
    return (one == ' ') ? (unsigned char)'-' : 0u;
}

// the heading block whose text's slug is the `length` bytes of `text`: the block, PREVIEW_NONE_AT where none is. The
// call reads the items' text into a cell of this call once
EMBED_INLINE unsigned int heading_of(const PreviewCtx *args)
{
    const CliPreviewItems *const items = &s_preview.items;
    if (items->text_bytes == 0u)
    {
        return PREVIEW_NONE_AT;
    }
    char *const text = g_platform_guard->temporary_buf_alloc(items->text_bytes, g_preview_owner);
    if (text == EMBED_NULL)
    {
        return PREVIEW_NONE_AT;
    }
    (void)g_platform_guard->movable_buf_read(
        &(CarcerMovableCfg){.cell = items->text_cell, .offset = 0u, .dst = text, .bytes = items->text_bytes});
    unsigned int found = PREVIEW_NONE_AT;
    for (unsigned int block = 0u; (found == PREVIEW_NONE_AT) && (block < items->blocks); block += 1u)
    {
        CliPreviewBlock here = {0};
        (void)g_platform_guard->movable_buf_read(
            &(CarcerMovableCfg){.cell = s_preview.items.cell,
                                .offset = CLI_PREVIEW_BLOCK_AT(&s_preview.items, block),
                                .dst = &here,
                                .bytes = EMBED_SIZEOF(here)});
        if (!here.heading)
        {
            continue;
        }
        // the items of the heading end at the item of the next block
        unsigned int matched = 0u;
        int same = 1;
        int own = 1;
        for (unsigned int at = here.item + 1u; same && own && (at < items->items); at += 1u)
        {
            CliPreviewItem item = {0};
            (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){.cell = s_preview.items.cell,
                                                                         .offset = CLI_PREVIEW_ITEM_AT(at),
                                                                         .dst = &item,
                                                                         .bytes = EMBED_SIZEOF(item)});
            own = item.type != CLI_PREVIEW_ITEM_BLOCK;
            for (unsigned int character = 0u; same && (item.type == CLI_PREVIEW_ITEM_TEXT) && (character < item.length);
                 character += 1u)
            {
                const unsigned char slug =
                    EMBED_CALL(slug_character, PreviewCtx, .text = text + item.text, .at = character);
                if (slug == 0u)
                {
                    continue;
                }
                same = (matched < args->length) && ((unsigned char)args->text[matched] == slug);
                matched += 1u;
            }
        }
        found = (same && (matched == args->length)) ? block : PREVIEW_NONE_AT;
    }
    g_platform_guard->buf_release(text, g_preview_owner);
    return found;
}

// whether the address `text`, `length` bytes, leaves the tree: a scheme, characters then a colon, or `//` at its start
EMBED_INLINE int address_out(const PreviewCtx *args)
{
    if ((args->length >= 2u) && (args->text[0] == '/') && (args->text[1] == '/'))
    {
        return 1;
    }
    for (unsigned int at = 0u; at < args->length; at += 1u)
    {
        const unsigned char one = (unsigned char)args->text[at];
        if (one == ':')
        {
            return at != 0u;
        }
        // Explicit cast reads the byte as its code point
        const int scheme = ascii.in(&(AsciiCfg){.type = MMGR_ASCII_ALPHA, .byte = (embed_u8)one}) ||
                           ((at != 0u) && ((ascii.in(&(AsciiCfg){.type = MMGR_ASCII_NUM, .byte = (embed_u8)one})) ||
                                           (one == '+') || (one == '.') || (one == '-')));
        if (!scheme)
        {
            return 0;
        }
    }
    return 0;
}

// the address `text`, `length` bytes, of a file of the tree, read against the bound file's folder. Its `#` part stays
// off, and the call walks its `.` and `..` parts. It goes into `open_out`'s path. 1, or 0 where it does not fit
EMBED_INLINE int path_resolved(const PreviewCtx *args)
{
    char *const path = args->open_out->path;
    unsigned int used = 0u;
    const char *const bound = s_preview.bound ? s_preview.path : "";
    const unsigned long long bound_length = cellul.len(&(CatenaFinitaCfg){.src = bound, .cap = PATH_MAX_LEN});
    // the bound's last slash, 0 where it has none. That is the place past it, less one where there is one. A path is
    // far shorter than an unsigned int counts
    const unsigned long long past_slash =
        EMBED_CALL(text_at_size_classes.back_any, TextAtSizeClassesCfg, .text = bound, .at = bound_length, .set = "/");
    const unsigned int folder = (past_slash != 0ULL) ? (unsigned int)(past_slash - 1ULL) : 0u;
    const int rooted = (args->length != 0u) && (args->text[0] == '/');
    // the folder and the address are both read part by part, `/` between, the folder's parts first
    for (unsigned int side = rooted ? 1u : 0u; side < 2u; side += 1u)
    {
        const char *const from = (side == 0u) ? bound : args->text;
        unsigned int end = args->length;
        if (side == 0u)
        {
            end = (folder != 0u) ? folder : 0u;
        }
        // the address ends at its fragment mark, found a word at a time; the text is far shorter than an unsigned int
        // counts
        end = (side == 1u) ? (unsigned int)EMBED_CALL(text_at_size_classes.to_any, TextAtSizeClassesCfg, .text = from,
                                                      .at = 0ULL, .size = end, .set = "#")
                           : end;
        unsigned int part = 0u;
        for (unsigned int at = 0u; at <= end; at += 1u)
        {
            if ((at < end) && (from[at] != '/'))
            {
                continue;
            }
            const unsigned int length = at - part;
            const int dot = (length == 1u) && (from[part] == '.');
            const int up = (length == 2u) && (from[part] == '.') && (from[part + 1u] == '.');
            if (up)
            {
                // the place past the last slash; the path is far shorter than an unsigned int counts
                used -= (unsigned int)cellul.span_not_last(&(CatenaFinitaCfg){.src = path, .cap = used, .other = "/"});
                used -= (used > 0u) ? 1u : 0u;
            }
            else if ((length != 0u) && !dot)
            {
                if (used + length + 2u > PATH_MAX_LEN)
                {
                    return 0;
                }
                if (used != 0u)
                {
                    path[used] = '/';
                    used += 1u;
                }
                memor.cpy(&(MemoriaCfg){.dst = path + used, .src = from + part, .bytes = length});
                used += length;
            }
            part = at + 1u;
        }
    }
    path[used] = '\0';
    return used != 0u;
}

// the address `text`, `length` bytes, of a pressed link, resolved into `open_out`. It is a place of the preview to
// scroll to, or an address out of the tree to open in the reader's browser. Or it is a file of the tree. The call
// returns the target
EMBED_INLINE unsigned int address_followed(const PreviewCtx *args)
{
    CliPreviewOpen *const open = args->open_out;
    if (args->text[0] == '#')
    {
        const unsigned int block =
            EMBED_CALL(heading_of, PreviewCtx, .text = args->text + 1, .length = args->length - 1u);
        if (block == PREVIEW_NONE_AT)
        {
            return CLI_PREVIEW_OPEN_NONE;
        }
        CliPreviewBlock here = {0};
        (void)g_platform_guard->movable_buf_read(
            &(CarcerMovableCfg){.cell = s_preview.items.cell,
                                .offset = CLI_PREVIEW_BLOCK_AT(&s_preview.items, block),
                                .dst = &here,
                                .bytes = EMBED_SIZEOF(here)});
        EMBED_CALL(top_led, PreviewCtx, .top_px = here.top);
        open->top_px = s_preview.top_px;
        open->target = CLI_PREVIEW_OPEN_PLACE;
        return open->target;
    }
    if (EMBED_CALL(address_out, PreviewCtx, .text = args->text, .length = args->length))
    {
        // the address with its end, in a cell for the opening alone
        char *const address = g_platform_guard->temporary_buf_alloc(args->length + 1ULL, g_preview_owner);
        if (address == EMBED_NULL)
        {
            return CLI_PREVIEW_OPEN_NONE;
        }
        memor.cpy(&(MemoriaCfg){.dst = address, .src = args->text, .bytes = args->length});
        address[args->length] = '\0';
        char why[ERR_MSG_MAX_LEN];
        VerbaLinea err_msg = {why, EMBED_SIZEOF(why), 0ULL};
        const int opened = EMBED_CALL(report_err_msg.open_url, ReportErrMsgCfg, .url = address, .err_msg = &err_msg);
        g_platform_guard->buf_release(address, g_preview_owner);
        open->target = opened ? CLI_PREVIEW_OPEN_OUT : CLI_PREVIEW_OPEN_NONE;
        return open->target;
    }
    open->target = EMBED_CALL(path_resolved, PreviewCtx, .text = args->text, .length = args->length, .open_out = open)
                       ? CLI_PREVIEW_OPEN_FILE
                       : CLI_PREVIEW_OPEN_NONE;
    return open->target;
}

void cli_preview_begin(const CliPreviewCfg *args)
{
    char saved_text[32];
    const char *const saved = state_entry_value(&(StateEntryCfg){.entries = args->entries,
                                                                 .key = CLI_PREVIEW_MODE_KEY,
                                                                 .out = saved_text,
                                                                 .capacity = EMBED_SIZEOF(saved_text)});
    s_preview.mode = CLI_PREVIEW_OFF;
    for (unsigned int mode = 0u; (saved != EMBED_NULL) && (mode < 3u); mode += 1u)
    {
        s_preview.mode = cellul.eq(&(CatenaFinitaCfg){.src = saved, .other = s_mode_words[mode], .cap = 16ULL})
                             ? mode
                             : s_preview.mode;
    }
    // a share past a whole is half
    char share_text[16];
    const char *const share = state_entry_value(&(StateEntryCfg){.entries = args->entries,
                                                                 .key = CLI_PREVIEW_SHARE_KEY,
                                                                 .out = share_text,
                                                                 .capacity = EMBED_SIZEOF(share_text)});
    const unsigned long long thousandths =
        (share == EMBED_NULL)
            ? 0ULL
            : EMBED_CALL(text_at_size.number, TextAtSizeCfg, .text = share, .at = 0ULL,
                         .size = cellul.len(&(CatenaFinitaCfg){.src = share, .cap = EMBED_SIZEOF(share_text)}),
                         .end = EMBED_NULL);
    // the share is below a thousand, which an unsigned int holds
    s_preview.share = (thousandths < 1000ULL) ? (unsigned int)thousandths : 0u;
}

unsigned int cli_preview_type(const CliPreviewCfg *args)
{
    const char *const path = (args->path != EMBED_NULL) ? args->path : "";
    const unsigned long long length = cellul.len(&(CatenaFinitaCfg){.src = path, .cap = PATH_MAX_LEN});
    // the last dot of the name after the last slash, `length` where the name has none, each found a word at a time
    const unsigned long long name =
        EMBED_CALL(text_at_size_classes.back_any, TextAtSizeClassesCfg, .text = path, .at = length, .set = "/");
    const unsigned long long past_dot = EMBED_CALL(text_at_size_classes.back_any, TextAtSizeClassesCfg,
                                                   .text = path + name, .at = length - name, .set = ".");
    const unsigned long long dot = (past_dot != 0ULL) ? (name + past_dot - 1ULL) : length;
    char ending[16];
    unsigned int ending_length = 0u;
    for (unsigned long long at = dot + 1ULL; (at < length) && (ending_length + 1u < EMBED_SIZEOF(ending)); at += 1ULL)
    {
        const char one = path[at];
        // a capital lowered stays a byte
        // Explicit cast reads the byte as its code point
        ending[ending_length] = (char)ascii.lower(&(AsciiCfg){.byte = (embed_u8)one});
        ending_length += 1u;
    }
    ending[ending_length] = '\0';
    if ((dot >= length) || (ending_length == 0u))
    {
        return CLI_PREVIEW_NONE;
    }
    for (unsigned int at = 0u; at < EMBED_SIZEOF(s_endings) / EMBED_SIZEOF(s_endings[0]); at += 1u)
    {
        if (cellul.eq(&(CatenaFinitaCfg){.src = ending, .other = s_endings[at].ending, .cap = EMBED_SIZEOF(ending)}))
        {
            return s_endings[at].type;
        }
    }
    return CLI_PREVIEW_NONE;
}

unsigned int cli_preview_mode_get(const CliPreviewCfg *args)
{
    (void)args;
    return preview_mode_shown();
}

void cli_preview_mode_set(const CliPreviewCfg *args)
{
    if ((args->mode_word == EMBED_NULL) && preview_sheets())
    {
        return;
    }
    unsigned int mode = (s_preview.mode == args->mode) ? CLI_PREVIEW_OFF : args->mode;
    for (unsigned int each = 0u; (args->mode_word != EMBED_NULL) && (each < 3u); each += 1u)
    {
        mode = cellul.eq(&(CatenaFinitaCfg){.src = args->mode_word, .other = s_mode_words[each], .cap = 16ULL}) ? each
                                                                                                                : mode;
    }
    s_preview.mode = (mode < 3u) ? mode : CLI_PREVIEW_OFF;
    // the folder that the save goes in and the error line, for the save alone
    char *const folder = g_platform_guard->temporary_buf_alloc(PATH_MAX_LEN + ERR_MSG_MAX_LEN, g_preview_owner);
    if (folder == EMBED_NULL)
    {
        return;
    }
    VerbaLinea err_msg = {folder + PATH_MAX_LEN, ERR_MSG_MAX_LEN, 0ULL};
    if (EMBED_CALL(folder_internal.home_folder, FolderCtx, .folder_out = folder))
    {
        (void)state_value_save(&(StateValueCfg){
            .folder = folder, .key = CLI_PREVIEW_MODE_KEY, .value = s_mode_words[s_preview.mode], .err_msg = &err_msg});
    }
    g_platform_guard->buf_release(folder, g_preview_owner);
}

unsigned int cli_preview_share_get(const CliPreviewCfg *args)
{
    (void)args;
    return s_preview.share;
}

void cli_preview_share_set(const CliPreviewCfg *args)
{
    s_preview.share = (args->share < 1000u) ? args->share : 0u;
    if (!args->save)
    {
        return;
    }
    // the folder that the save goes in, the share's digits and the error line, for the save alone
    char *const folder = g_platform_guard->temporary_buf_alloc(PATH_MAX_LEN + 16ULL + ERR_MSG_MAX_LEN, g_preview_owner);
    if (folder == EMBED_NULL)
    {
        return;
    }
    VerbaLinea digits = {folder + PATH_MAX_LEN, 16ULL, 0ULL};
    mmgr_line_decimal(&digits, s_preview.share, 1u);
    digits.out[digits.at] = '\0';
    VerbaLinea err_msg = {folder + PATH_MAX_LEN + 16ULL, ERR_MSG_MAX_LEN, 0ULL};
    if (EMBED_CALL(folder_internal.home_folder, FolderCtx, .folder_out = folder))
    {
        (void)state_value_save(
            &(StateValueCfg){.folder = folder, .key = CLI_PREVIEW_SHARE_KEY, .value = digits.out, .err_msg = &err_msg});
    }
    g_platform_guard->buf_release(folder, g_preview_owner);
}

int cli_preview_show(const CliPreviewCfg *args)
{
    char path[PATH_MAX_LEN];
    const int viewed = (args->key != EMBED_NULL) &&
                       EMBED_CALL(view_path_type.path, ViewPathTypeCfg, .key = args->key, .path_out = path);
    if (!viewed)
    {
        const int was = s_preview.bound;
        EMBED_CALL(items_released, PreviewCtx, .key = EMBED_NULL);
        s_preview.bound = 0;
        s_preview.key[0] = '\0';
        s_preview.path[0] = '\0';
        s_preview.type = CLI_PREVIEW_NONE;
        s_preview.top_px = 0;
        return was;
    }
    if (s_preview.bound &&
        cellul.eq(&(CatenaFinitaCfg){.src = s_preview.key, .other = args->key, .cap = PATH_MAX_LEN}) &&
        cellul.eq(&(CatenaFinitaCfg){.src = s_preview.path, .other = path, .cap = PATH_MAX_LEN}))
    {
        return 0;
    }
    const unsigned long long key_bytes = cellul.len(&(CatenaFinitaCfg){.src = args->key, .cap = PATH_MAX_LEN}) + 1ULL;
    const unsigned long long path_bytes = cellul.len(&(CatenaFinitaCfg){.src = path, .cap = PATH_MAX_LEN}) + 1ULL;
    if ((key_bytes > EMBED_SIZEOF(s_preview.key)) || (path_bytes > EMBED_SIZEOF(s_preview.path)))
    {
        return 0;
    }
    EMBED_CALL(items_released, PreviewCtx, .key = EMBED_NULL);
    memor.cpy(&(MemoriaCfg){.dst = s_preview.key, .src = args->key, .bytes = key_bytes});
    memor.cpy(&(MemoriaCfg){.dst = s_preview.path, .src = path, .bytes = path_bytes});
    s_preview.bound = 1;
    s_preview.type = EMBED_CALL(cli_preview.type, CliPreviewCfg, .path = s_preview.path);
    s_preview.top_px = 0;
    s_preview.looked_ms = 0ULL;
    s_preview.file_modified = 0ULL;
    s_preview.file_size = 0ULL;
    s_preview.editor_top = editor_view_top(&(ViewAtCfg){.key = s_preview.key});
    s_preview.cursor_seen = 0;
    return 1;
}

// A look at the previewed text: the width the items take, the line of the cursor, and whether the look laid them out
// again. Then the folder of the bound file that a LaTeX text reads its files from, EMBED_NULL for none. Last, the id of
// the language plugin of the bound file, which gives the rules of LaTeX, EMBED_NULL for none
typedef struct
{
    int width;
    unsigned long long line;
    int redrawn;
    const char *folder;
    const char *plugin;
} PreviewLooked;

// The `size` bytes of `text` laid out by the type of the bound view into `fresh`. `looked` gives the width in unscaled
// pixels and the line of the cursor, and the folder and the plugin of a LaTeX text. 1, or 0 where the layout took no
// cell
static int preview_laid(const char *text, unsigned long long size, const PreviewLooked *looked, CliPreviewItems *fresh)
{
    switch (s_preview.type)
    {
    case CLI_PREVIEW_LATEX:
        return EMBED_CALL(cli_preview_latex.layout, CliPreviewLatexCfg, .text = text, .length = size,
                          .folder = looked->folder, .plugin = looked->plugin, .first_line = 0u, .items = fresh);
    default:
        return EMBED_CALL(cli_preview_markdown.layout, CliPreviewMarkdownCfg, .text = text, .length = size,
                          .first_line = 0u, .width_px = looked->width, .items = fresh);
    }
}

// The folder of the bound file under `root`, the tree's top, into `folder_out`, sized for PATH_MAX_LEN. A path
// that starts at a drive or at a slash stands alone. 1, or 0 where `root` is EMBED_NULL or the folder does not fit
EMBED_INLINE int folder_found(const PreviewCtx *args)
{
    const char *const path = s_preview.path;
    const int whole = (path[0] == '/') || ((path[0] != '\0') && (path[1] == ':'));
    if ((args->text == EMBED_NULL) && !whole)
    {
        return 0;
    }
    const unsigned long long length = cellul.len(&(CatenaFinitaCfg){.src = path, .cap = PATH_MAX_LEN});
    // the place past the path's last slash, 0 where it has none
    const unsigned long long past_slash =
        EMBED_CALL(text_at_size_classes.back_any, TextAtSizeClassesCfg, .text = path, .at = length, .set = "/");
    VerbaLinea line = {args->folder_out, PATH_MAX_LEN, 0ULL};
    if (!whole)
    {
        mmgr_line_put(&line, args->text);
    }
    if (past_slash > 1ULL)
    {
        mmgr_line_put(&line, whole ? "" : "/");
        (void)mmgr_line_put_n(&line, path, past_slash - 1ULL);
    }
    return mmgr_line_finish(&line) != 0ULL;
}

// the text the document gives compared with the text the preview laid out last, and laid out again where it changed
static void preview_text_looked(const EachTextLengthCfg *args)
{
    PreviewLooked *const looked = (PreviewLooked *)args->context;
    const char *const text = args->text;
    const unsigned long long size = args->length;
    const int same = s_preview.positioned && (size == s_preview.source_length) &&
                     ((size == 0ULL) || (g_platform_guard->movable_buf_compare(&(CarcerMovableCfg){
                                             .cell = s_preview.source_cell, .src = text, .bytes = size}) == 0));
    // the text retained in a movable cell of its own for the next look's compare, the positioned items in theirs
    const CarcerMovableEntry *const source =
        (!same && (size != 0ULL)) ? g_platform_guard->movable_buf_alloc(size, g_preview_owner) : EMBED_NULL;
    CliPreviewItems fresh = {0};
    if (!same && ((size == 0ULL) || (source != EMBED_NULL)) && preview_laid(text, size, looked, &fresh))
    {
        EMBED_CALL(items_released, PreviewCtx, .key = EMBED_NULL);
        if (source != EMBED_NULL)
        {
            (void)g_platform_guard->movable_buf_write(
                &(CarcerMovableCfg){.cell = source, .offset = 0u, .src = text, .bytes = size});
        }
        s_preview.items = fresh;
        s_preview.source_cell = source;
        s_preview.source_length = size;
        s_preview.positioned = 1;
        s_preview.face_changes = latex_faces_changes();
        s_preview.cursor_seen = 0;
        s_preview.top_px = EMBED_CALL(top_clamped, PreviewCtx, .top_px = s_preview.top_px);
        looked->redrawn = 1;
    }
    else
    {
        EMBED_CALL(cell_released, PreviewCtx, .cell = source);
    }
}

// whether the bound view's type has items: Markdown, LaTeX and the pages of a PDF file
static int preview_laid_out(void)
{
    return (s_preview.type == CLI_PREVIEW_MARKDOWN) || (s_preview.type == CLI_PREVIEW_LATEX) || preview_sheets();
}

// The bound PDF file under `root`, the tree's top, looked at, and its pages laid out where the file changed. A file
// that does not read, as one that a program still writes, leaves the pages as they are until its next change. 1 where
// the pages went out again
static int preview_file_looked(const char *root)
{
    char folder[PATH_MAX_LEN];
    char path[PATH_MAX_LEN];
    const unsigned long long length = cellul.len(&(CatenaFinitaCfg){.src = s_preview.path, .cap = PATH_MAX_LEN});
    const unsigned long long name = EMBED_CALL(text_at_size_classes.back_any, TextAtSizeClassesCfg,
                                               .text = s_preview.path, .at = length, .set = "/");
    VerbaLinea line = {path, EMBED_SIZEOF(path), 0ULL};
    if (!EMBED_CALL(folder_found, PreviewCtx, .text = root, .folder_out = folder))
    {
        return 0;
    }
    mmgr_line_put(&line, folder);
    mmgr_line_ch(&line, '/');
    mmgr_line_put(&line, s_preview.path + name);
    unsigned long long modified = 0ULL;
    unsigned long long size = 0ULL;
    if ((mmgr_line_finish(&line) == 0ULL) || !platform_file_modified(path, &modified) ||
        !platform_file_size(path, &size) || ((modified == s_preview.file_modified) && (size == s_preview.file_size)))
    {
        return 0;
    }
    s_preview.file_modified = modified;
    s_preview.file_size = size;
    CliPreviewItems fresh = {0};
    if (!EMBED_CALL(cli_preview_pdf.layout, CliPreviewPdfCfg, .path = path, .items = &fresh))
    {
        return 0;
    }
    char plugin[NAME_MAX_LEN];
    const int named =
        EMBED_CALL(plugins_languages_path.language_for, PluginsLanguagesPathCfg, .path = "a.tex", .id_out = plugin);
    latex_faces_of(named ? plugin : EMBED_NULL);
    EMBED_CALL(items_released, PreviewCtx, .key = EMBED_NULL);
    latex_pictures_followed();
    s_preview.items = fresh;
    s_preview.positioned = 1;
    s_preview.top_px = EMBED_CALL(top_clamped, PreviewCtx, .top_px = s_preview.top_px);
    return 1;
}

int cli_preview_step(const CliPreviewCfg *args)
{
    int redrawn = EMBED_CALL(cli_preview.show, CliPreviewCfg, .key = args->key);
    if ((preview_mode_shown() == CLI_PREVIEW_OFF) || !preview_laid_out() || !s_preview.bound)
    {
        return redrawn;
    }
    const int scale = (args->scale > 0) ? args->scale : PREVIEW_SCALE_ONE;
    // a rectangle's sides in the page's pixels are smaller than in the frame's at any scale past a whole
    const int width = (int)(((long long)args->width_px * PREVIEW_SCALE_ONE) / scale);
    s_preview.height_px = (int)(((long long)args->height_px * PREVIEW_SCALE_ONE) / scale);
    if (width != s_preview.width_px)
    {
        // a text set on pages keeps its layout at any width, and only its zoom moves
        s_preview.width_px = width;
        s_preview.positioned = s_preview.positioned && (s_preview.items.pages != 0u);
        s_preview.top_px = EMBED_CALL(top_clamped, PreviewCtx, .top_px = s_preview.top_px);
        redrawn = 1;
    }
    if (width <= 0)
    {
        return redrawn;
    }
    if (preview_sheets())
    {
        if (!s_preview.positioned || (args->now_ms >= s_preview.looked_ms + CLI_PREVIEW_LOOK_MS))
        {
            s_preview.looked_ms = args->now_ms;
            redrawn = preview_file_looked(args->root) || redrawn;
        }
        return redrawn;
    }
    // an export of another file can choose other faces, and the pages then lay out again with their own
    s_preview.positioned = s_preview.positioned &&
                           ((s_preview.type != CLI_PREVIEW_LATEX) || (s_preview.face_changes == latex_faces_changes()));
    Position cursor = {0ULL, 0ULL};
    const int cursor_read =
        EMBED_CALL(view_cursor_table.cursor, ViewCursorCfg, .key = s_preview.key, .cursor = &cursor);
    if (!s_preview.positioned || (args->now_ms >= s_preview.looked_ms + CLI_PREVIEW_LOOK_MS))
    {
        s_preview.looked_ms = args->now_ms;
        char folder[PATH_MAX_LEN];
        const int found = EMBED_CALL(folder_found, PreviewCtx, .text = args->root, .folder_out = folder);
        char plugin[NAME_MAX_LEN];
        const int named = EMBED_CALL(plugins_languages_path.language_for, PluginsLanguagesPathCfg,
                                     .path = s_preview.path, .id_out = plugin);
        PreviewLooked looked = {width, cursor.line, 0, found ? folder : EMBED_NULL, named ? plugin : EMBED_NULL};
        (void)EMBED_CALL(document_key.text_each, DocumentKeyCfg, .key = s_preview.key, .each = preview_text_looked,
                         .context = &looked);
        redrawn = looked.redrawn || redrawn;
    }
    // the editor's top moved by the editor: the preview follows it to the same place between two blocks
    const unsigned long long editor_top = editor_view_top(&(ViewAtCfg){.key = s_preview.key});
    if (editor_top != s_preview.editor_top)
    {
        s_preview.editor_top = editor_top;
        s_preview.top_px =
            EMBED_CALL(top_clamped, PreviewCtx,
                       .top_px = EMBED_CALL(cli_preview_scroll.top_of, CliPreviewScrollCfg, .line = editor_top));
        redrawn = 1;
    }
    if (cursor_read && (!s_preview.cursor_seen || (cursor.line != s_preview.cursor_line)))
    {
        s_preview.cursor_seen = 1;
        s_preview.cursor_line = cursor.line;
        redrawn = EMBED_CALL(cli_preview_mark.mark, CliPreviewMarkCfg, .line = cursor.line) || redrawn;
    }
    return redrawn;
}

unsigned long long cli_preview_deadline_ms(const CliPreviewCfg *args)
{
    (void)args;
    if ((preview_mode_shown() == CLI_PREVIEW_OFF) || !preview_laid_out() || !s_preview.bound)
    {
        return 0ULL;
    }
    return s_preview.looked_ms + CLI_PREVIEW_LOOK_MS;
}

unsigned int cli_preview_item_count(const CliPreviewItemCfg *args)
{
    (void)args;
    return s_preview.items.items;
}

const CliPreviewItem *cli_preview_item_row(const CliPreviewItemCfg *args)
{
    // the row passed out and its text, copied out of the cells, the text cut to the row's bytes
    static CliPreviewItem s_row;
    static char s_row_text[CLI_PREVIEW_ROW_TEXT];
    if (args->at >= s_preview.items.items)
    {
        return EMBED_NULL;
    }
    s_row = (CliPreviewItem){0};
    (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){.cell = s_preview.items.cell,
                                                                 .offset = CLI_PREVIEW_ITEM_AT(args->at),
                                                                 .dst = &s_row,
                                                                 .bytes = EMBED_SIZEOF(s_row)});
    if ((s_row.type == CLI_PREVIEW_ITEM_TEXT) || (s_row.type == CLI_PREVIEW_ITEM_PICTURE))
    {
        s_row.length = (s_row.length < CLI_PREVIEW_ROW_TEXT) ? s_row.length : CLI_PREVIEW_ROW_TEXT;
        if (s_row.length != 0u)
        {
            (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){
                .cell = s_preview.items.text_cell, .offset = s_row.text, .dst = s_row_text, .bytes = s_row.length});
        }
    }
    if (args->text_out != EMBED_NULL)
    {
        *args->text_out = s_row_text;
    }
    return &s_row;
}

unsigned int cli_preview_page_of(const CliPreviewItems *items, int y)
{
    const int pitch = items->page_height + items->page_gap;
    const int from = y - items->page_gap;
    // a place below the first page's top is a whole count of pitches down
    const unsigned int page = ((from <= 0) || (pitch <= 0)) ? 0u : (unsigned int)(from / pitch);
    return (page < items->pages) ? page : (items->pages - 1u);
}

// the first item on the page `page` or on a page after it, the count of the items where none is. The items are in the
// order of their pages, thus a binary search finds it
static unsigned int item_of_page(unsigned int page)
{
    unsigned int low = 0u;
    unsigned int high = s_preview.items.items;
    while (low < high)
    {
        const unsigned int middle = low + ((high - low) / 2u);
        CliPreviewItem probed = {0};
        (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){.cell = s_preview.items.cell,
                                                                     .offset = CLI_PREVIEW_ITEM_AT(middle),
                                                                     .dst = &probed,
                                                                     .bytes = EMBED_SIZEOF(probed)});
        if (cli_preview_page_of(&s_preview.items, probed.y) < page)
        {
            low = middle + 1u;
        }
        else
        {
            high = middle;
        }
    }
    return low;
}

unsigned int cli_preview_item_end(const CliPreviewItemCfg *args)
{
    return (s_preview.items.pages != 0u) ? item_of_page(cli_preview_page_of(&s_preview.items, args->top_px) + 1u)
                                         : s_preview.items.items;
}

unsigned int cli_preview_item_first(const CliPreviewItemCfg *args)
{
    unsigned int block = EMBED_CALL(block_by_top, PreviewCtx, .top_px = args->top_px);
    if (block == PREVIEW_NONE_AT)
    {
        return 0u;
    }
    CliPreviewBlock here = {0};
    (void)g_platform_guard->movable_buf_read(
        &(CarcerMovableCfg){.cell = s_preview.items.cell,
                            .offset = CLI_PREVIEW_BLOCK_AT(&s_preview.items, block),
                            .dst = &here,
                            .bytes = EMBED_SIZEOF(here)});
    while ((block > 0u) && (here.depth > 0u))
    {
        block -= 1u;
        (void)g_platform_guard->movable_buf_read(
            &(CarcerMovableCfg){.cell = s_preview.items.cell,
                                .offset = CLI_PREVIEW_BLOCK_AT(&s_preview.items, block),
                                .dst = &here,
                                .bytes = EMBED_SIZEOF(here)});
    }
    const unsigned int paged =
        (s_preview.items.pages != 0u) ? item_of_page(cli_preview_page_of(&s_preview.items, args->top_px)) : here.item;
    return (paged < here.item) ? paged : here.item;
}

int cli_preview_item_extent(const CliPreviewItemCfg *args)
{
    (void)args;
    return s_preview.items.height;
}

void cli_preview_item_pages(const CliPreviewItemCfg *args)
{
    const CliPreviewItems *const items = &s_preview.items;
    const int paged = items->pages != 0u;
    *args->pages_out = (CliPreviewPages){.zoom = paged ? EMBED_CALL(pages_wide, PreviewCtx, .pixels = 0) : 1,
                                         .unit = paged ? items->page_width : 1,
                                         .pad = paged ? CLI_PREVIEW_PAD : 0,
                                         .pages = items->pages,
                                         .page_width = items->page_width,
                                         .page_height = items->page_height,
                                         .page_gap = items->page_gap};
}

unsigned int cli_preview_item_ink(const CliPreviewItemCfg *args)
{
    // The ink of each role, in the roles' order. The roles are the text, the quiet and the faint text, and the signal.
    // Then they are a line, the ground of code, a link, the mark of the cursor's block, and none. A link prints as its
    // text, and a slice as the text
    static const unsigned int s_inks[CLI_PREVIEW_ROLE_SLICE] = {0x000000u, 0x404040u, 0x808080u, 0xc00000u, 0x000000u,
                                                                0xf2f2f2u, 0x000000u, 0xc00000u, 0xffffffu};
    if ((args->role & CLI_PREVIEW_ROLE_INK) != 0u)
    {
        return args->role & 0xffffffu;
    }
    return (args->role < CLI_PREVIEW_ROLE_SLICE) ? s_inks[args->role] : 0x000000u;
}

int cli_preview_scroll_by(const CliPreviewScrollCfg *args)
{
    const int top =
        EMBED_CALL(top_clamped, PreviewCtx,
                   .top_px = s_preview.top_px + EMBED_CALL(pixels_units, PreviewCtx, .pixels = args->delta_px));
    if (top == s_preview.top_px)
    {
        return 0;
    }
    EMBED_CALL(top_led, PreviewCtx, .top_px = top);
    return 1;
}

int cli_preview_scroll_key(const CliPreviewScrollCfg *args)
{
    // each key with the rows and the rectangles that it moves the top by, and an end that it goes to
    static const struct
    {
        const char *name;
        int rows;
        int rectangles;
        int end;
    } s_keys[8] = {{"Down", 1, 0, 0},  {"Up", -1, 0, 0},       {"PageDown", -1, 1, 0}, {"PageUp", 1, -1, 0},
                   {"Home", 0, 0, -1}, {"Mod+Home", 0, 0, -1}, {"End", 0, 0, 1},       {"Mod+End", 0, 0, 1}};
    for (unsigned int at = 0u; preview_sheets() && (args->name != EMBED_NULL) && (at < 8u); at += 1u)
    {
        if (!cellul.eq(&(CatenaFinitaCfg){.src = args->name, .other = s_keys[at].name, .cap = 16ULL}))
        {
            continue;
        }
        const int moved = (s_keys[at].rows * PREVIEW_ROW) + (s_keys[at].rectangles * s_preview.height_px);
        const int top = s_preview.top_px + EMBED_CALL(pixels_units, PreviewCtx, .pixels = moved);
        EMBED_CALL(top_led, PreviewCtx,
                   .top_px = (s_keys[at].end == 0) ? top : ((s_keys[at].end > 0) ? s_preview.items.height : 0));
        return 1;
    }
    return 0;
}

int cli_preview_scroll_top(const CliPreviewScrollCfg *args)
{
    (void)args;
    return s_preview.top_px;
}

unsigned long long cli_preview_scroll_line_at(const CliPreviewScrollCfg *args)
{
    if (args->fraction_out != EMBED_NULL)
    {
        *args->fraction_out = 0u;
    }
    const unsigned int at = EMBED_CALL(block_by_top, PreviewCtx, .top_px = args->top_px);
    if (at == PREVIEW_NONE_AT)
    {
        CliPreviewBlock first = {0};
        (void)g_platform_guard->movable_buf_read(
            &(CarcerMovableCfg){.cell = s_preview.items.cell,
                                .offset = CLI_PREVIEW_BLOCK_AT(&s_preview.items, 0u),
                                .dst = &first,
                                .bytes = EMBED_SIZEOF(first)});
        return first.line;
    }
    CliPreviewBlock here = {0};
    (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){.cell = s_preview.items.cell,
                                                                 .offset = CLI_PREVIEW_BLOCK_AT(&s_preview.items, at),
                                                                 .dst = &here,
                                                                 .bytes = EMBED_SIZEOF(here)});
    CliPreviewBlock after = {0};
    (void)g_platform_guard->movable_buf_read(
        &(CarcerMovableCfg){.cell = s_preview.items.cell,
                            .offset = CLI_PREVIEW_BLOCK_AT(&s_preview.items, at + 1u),
                            .dst = &after,
                            .bytes = EMBED_SIZEOF(after)});
    const CliPreviewBlock next = (at + 1u < s_preview.items.blocks) ? after : here;
    // a float's block can come above the line before it, and then the block's own line holds
    if ((next.top <= here.top) || (next.line < here.line))
    {
        return here.line;
    }
    // the pixels past the block's top are fewer than to the next block's, and the lines between the two a text's
    const unsigned long long share = ((unsigned long long)(args->top_px - here.top) *
                                      (unsigned long long)(next.line - here.line) * PREVIEW_FRACTION) /
                                     (unsigned long long)(next.top - here.top);
    if (args->fraction_out != EMBED_NULL)
    {
        // a fraction is less than the whole, below 65536
        *args->fraction_out = (unsigned int)(share % PREVIEW_FRACTION);
    }
    return here.line + (share / PREVIEW_FRACTION);
}

int cli_preview_scroll_top_of(const CliPreviewScrollCfg *args)
{
    const unsigned int rank = EMBED_CALL(block_by_line, PreviewCtx, .line = args->line);
    if (rank == PREVIEW_NONE_AT)
    {
        return 0;
    }
    const unsigned int at = EMBED_CALL(block_of_rank, PreviewCtx, .at = rank);
    const unsigned int later =
        (rank + 1u < s_preview.items.blocks) ? EMBED_CALL(block_of_rank, PreviewCtx, .at = rank + 1u) : at;
    CliPreviewBlock here = {0};
    (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){.cell = s_preview.items.cell,
                                                                 .offset = CLI_PREVIEW_BLOCK_AT(&s_preview.items, at),
                                                                 .dst = &here,
                                                                 .bytes = EMBED_SIZEOF(here)});
    CliPreviewBlock next = {0};
    (void)g_platform_guard->movable_buf_read(
        &(CarcerMovableCfg){.cell = s_preview.items.cell,
                            .offset = CLI_PREVIEW_BLOCK_AT(&s_preview.items, later),
                            .dst = &next,
                            .bytes = EMBED_SIZEOF(next)});
    // a float's block can come above the line before it, and then the block's own top holds
    if ((next.line <= here.line) || (next.top <= here.top))
    {
        return here.top;
    }
    const unsigned long long past = ((args->line - here.line) * PREVIEW_FRACTION) + args->line_fraction;
    const unsigned long long span = (unsigned long long)(next.line - here.line) * PREVIEW_FRACTION;
    // the share of the pixels between the two blocks is no more than they are, an int
    return here.top + (int)((past * (unsigned long long)(next.top - here.top)) / span);
}

// the block item of the block `at` read, its mark flag put where `here` and taken off where not, and written back
EMBED_INLINE void block_marked(const PreviewCtx *args)
{
    CliPreviewBlock marked = {0};
    (void)g_platform_guard->movable_buf_read(
        &(CarcerMovableCfg){.cell = s_preview.items.cell,
                            .offset = CLI_PREVIEW_BLOCK_AT(&s_preview.items, args->at),
                            .dst = &marked,
                            .bytes = EMBED_SIZEOF(marked)});
    const unsigned int at = marked.item;
    CliPreviewItem item = {0};
    (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){
        .cell = s_preview.items.cell, .offset = CLI_PREVIEW_ITEM_AT(at), .dst = &item, .bytes = EMBED_SIZEOF(item)});
    item.flags = args->here ? (item.flags | CLI_PREVIEW_HERE) : (item.flags & ~CLI_PREVIEW_HERE);
    (void)g_platform_guard->movable_buf_write(&(CarcerMovableCfg){.cell = s_preview.items.cell,
                                                                  .offset = CLI_PREVIEW_ITEM_AT(at),
                                                                  .src = &item,
                                                                  .bytes = EMBED_SIZEOF(CliPreviewItem)});
}

int cli_preview_mark_line(const CliPreviewMarkCfg *args)
{
    const unsigned int rank = EMBED_CALL(block_by_line, PreviewCtx, .line = args->line);
    const unsigned int block =
        (rank == PREVIEW_NONE_AT) ? PREVIEW_NONE_AT : EMBED_CALL(block_of_rank, PreviewCtx, .at = rank);
    if (block == s_preview.marked)
    {
        return 0;
    }
    if (s_preview.marked < s_preview.items.blocks)
    {
        EMBED_CALL(block_marked, PreviewCtx, .at = s_preview.marked, .here = 0);
    }
    if (block != PREVIEW_NONE_AT)
    {
        EMBED_CALL(block_marked, PreviewCtx, .at = block, .here = 1);
    }
    s_preview.marked = block;
    return 1;
}

unsigned int cli_preview_mark_press(const CliPreviewMarkCfg *args)
{
    CliPreviewOpen *const open = args->open_out;
    open->path[0] = '\0';
    open->line = 0ULL;
    open->placed = 0;
    open->target = CLI_PREVIEW_OPEN_NONE;
    open->top_px = s_preview.top_px;
    const CliPreviewItems *const items = &s_preview.items;
    // the press in the items' unit, the pad left of the pages taken off
    const int pad = (items->pages != 0u) ? CLI_PREVIEW_PAD : 0;
    const int x = EMBED_CALL(pixels_units, PreviewCtx, .pixels = args->x - pad);
    const int y = EMBED_CALL(pixels_units, PreviewCtx, .pixels = args->y) + s_preview.top_px;
    const unsigned int end = EMBED_CALL(cli_preview_item.end, CliPreviewItemCfg, .top_px = y);
    for (unsigned int at = EMBED_CALL(cli_preview_item.first, CliPreviewItemCfg, .top_px = y); at < end; at += 1u)
    {
        CliPreviewItem item = {0};
        (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){.cell = s_preview.items.cell,
                                                                     .offset = CLI_PREVIEW_ITEM_AT(at),
                                                                     .dst = &item,
                                                                     .bytes = EMBED_SIZEOF(item)});
        if ((items->pages == 0u) && (item.type == CLI_PREVIEW_ITEM_BLOCK) && (item.y > y))
        {
            break;
        }
        const int inside = (x >= item.x) && (x < item.x + item.width) && (y >= item.y) && (y < item.y + item.height);
        if (inside && (item.type == CLI_PREVIEW_ITEM_TEXT) && (item.link_length != 0u))
        {
            // the link's address read into a cell of this call for the follow
            char *const address = g_platform_guard->temporary_buf_alloc(item.link_length, g_preview_owner);
            if (address == EMBED_NULL)
            {
                return CLI_PREVIEW_OPEN_NONE;
            }
            (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){
                .cell = items->text_cell, .offset = item.link, .dst = address, .bytes = item.link_length});
            const unsigned int target =
                EMBED_CALL(address_followed, PreviewCtx, .text = address, .length = item.link_length, .open_out = open);
            g_platform_guard->buf_release(address, g_preview_owner);
            return target;
        }
    }
    return CLI_PREVIEW_OPEN_NONE;
}
