// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// preview.h: the live preview of the displayed view, as the window draws it beside the text or alone over it. It holds
// the type of preview that a file's path has, and the mode, chosen once for every file and saved. Also the view that
// the preview is bound to. Then the step that sets the view's text out again as it changes, at max once a look. A
// Markdown text and a LaTeX text go as items (cli_preview.c, preview_markdown.c, preview_latex.c). A PDF file has no
// text, and its pages go as items from the file itself (preview_pdf.c).
//
// The items are in two movable cells with their size: the items with the blocks after them, and the text that the items
// draw. The call reads them out by copy at each site. Each item is a row of the first cell, sorted by its top. It is a
// run of text, a box, a rule, a line segment, or a block's rectangle. The rectangle has an outline while the
// cursor's line is in the block. The item row passed out is a copy, with its text copied beside it, that the next row
// read replaces.
//
// The preview's scroll top is here alone. The wheel moves it and leads the view's top along. The view's top, as the
// editor moves it, moves it in turn and leads nothing back. The source line at a top and the top of a source line
// answer each other between two blocks.
//
// A press on a link answers where it goes: a place in the preview, scrolled to, or a file of the tree to open. Or it is
// an address opened in the reader's browser here.
#ifndef CLI_PREVIEW_H
#define CLI_PREVIEW_H
#include "../../../../includes/base/pool/pool.h"
#include "../../../../includes/program/command_line/command_line_base.h"
#include "../../../../includes/program/machine/state.h"
#include "embed_dispatch_layout.h"

typedef struct CliPreviewCfg CliPreviewCfg;
typedef struct CliPreviewItemCfg CliPreviewItemCfg;
typedef struct CliPreviewScrollCfg CliPreviewScrollCfg;
typedef struct CliPreviewMarkCfg CliPreviewMarkCfg;

// The types of preview a file has by its path's ending: none, Markdown, HTML, CSS, SVG, Mermaid and LaTeX. Then a
// file of requests, and a PDF file
#define CLI_PREVIEW_NONE 0u
#define CLI_PREVIEW_MARKDOWN 1u
#define CLI_PREVIEW_HTML 2u
#define CLI_PREVIEW_CSS 3u
#define CLI_PREVIEW_SVG 4u
#define CLI_PREVIEW_MERMAID 5u
#define CLI_PREVIEW_LATEX 6u
#define CLI_PREVIEW_REQUESTS 7u
#define CLI_PREVIEW_PDF 8u

// The modes: no preview, the preview beside the text, and the preview alone over the editor's rectangle. Also the
// setting in orior's folder that holds the mode, and the setting that holds the preview's share of the editor's width
// beside the text. Last, how often the call looks at the text for a change while the preview shows, in milliseconds
#define CLI_PREVIEW_OFF 0u
#define CLI_PREVIEW_BESIDE 1u
#define CLI_PREVIEW_ALONE 2u
#define CLI_PREVIEW_MODE_KEY "preview.mode"
#define CLI_PREVIEW_SHARE_KEY "preview.share"
#define CLI_PREVIEW_LOOK_MS 200ULL

// The types of item: a run of text, a box, a rule, and a block's rectangle. Also a line segment, from its corner across
// its width and height. The window draws the rectangle only while it has the mark. Last, a picture, whose text is the
// path of its PNG, JPEG or PDF file and which fills its rectangle
#define CLI_PREVIEW_ITEM_TEXT 0u
#define CLI_PREVIEW_ITEM_BOX 1u
#define CLI_PREVIEW_ITEM_RULE 2u
#define CLI_PREVIEW_ITEM_SEGMENT 3u
#define CLI_PREVIEW_ITEM_BLOCK 4u
#define CLI_PREVIEW_ITEM_PICTURE 5u

// The faces that a run uses: the interface's sans, the code face and the math face of the tree. Then the serif of the
// LaTeX preview's roman text, and the symbol face of its characters that no other face holds. A run of the math face
// has its baseline at the foot of its rectangle. Also the flags of an item: bold, italic, struck through, underlined,
// and marked by the cursor's line. A run with the foot flag also has its baseline at the foot of its rectangle
#define CLI_PREVIEW_FACE_SANS 0u
#define CLI_PREVIEW_FACE_CODE 1u
#define CLI_PREVIEW_FACE_MATH 2u
#define CLI_PREVIEW_FACE_SERIF 3u
#define CLI_PREVIEW_FACE_SYMBOL 4u
#define CLI_PREVIEW_BOLD 1u
#define CLI_PREVIEW_ITALIC 2u
#define CLI_PREVIEW_STRIKE 4u
#define CLI_PREVIEW_UNDERLINE 8u
#define CLI_PREVIEW_HERE 16u
#define CLI_PREVIEW_FOOT 64u

// The interface face's advance of each printable ASCII character from the space on, and the code face's advance of
// every character. Both are in thousandths of an em, and a layout measures the runs of those faces with them
#define CLI_PREVIEW_CODE_ADVANCE 600u
// the interface face's advance of each printable ASCII character from the space on, in thousandths of an em
static const unsigned short cli_preview_advance[95] = {
    274u, 270u, 380u, 600u, 560u, 840u, 820u, 220u, 300u, 300u, 440u, 680u, 220u, 400u, 260u, 400u, 560u, 560u, 560u,
    560u, 560u, 560u, 560u, 560u, 560u, 560u, 260u, 260u, 680u, 680u, 680u, 450u, 960u, 660u, 590u, 640u, 740u, 520u,
    500u, 720u, 750u, 280u, 380u, 600u, 480u, 920u, 780u, 790u, 570u, 790u, 610u, 550u, 550u, 730u, 650u, 980u, 620u,
    590u, 590u, 300u, 400u, 300u, 680u, 420u, 280u, 520u, 600u, 470u, 600u, 540u, 320u, 600u, 590u, 250u, 250u, 510u,
    250u, 900u, 590u, 600u, 600u, 600u, 360u, 430u, 350u, 590u, 500u, 760u, 490u, 500u, 450u, 300u, 260u, 300u, 680u};

// the color roles of an item, which the window maps to its palette: the text, and the text quieter and quieter still.
// Also the signal, the hairline, the code's ground, a link, the cursor's mark, none, and the first of the eight slices
#define CLI_PREVIEW_ROLE_TEXT 0u
#define CLI_PREVIEW_ROLE_QUIET 1u
#define CLI_PREVIEW_ROLE_FAINT 2u
#define CLI_PREVIEW_ROLE_SIGNAL 3u
#define CLI_PREVIEW_ROLE_LINE 4u
#define CLI_PREVIEW_ROLE_CODE_GROUND 5u
#define CLI_PREVIEW_ROLE_LINK 6u
#define CLI_PREVIEW_ROLE_HERE 7u
#define CLI_PREVIEW_ROLE_NONE 8u
#define CLI_PREVIEW_ROLE_SLICE 9u
// A role with this bit holds an ink of its own in its low 24 bits, as 0xRRGGBB. The document chose that ink, and the
// window and the PDF draw it as it is
#define CLI_PREVIEW_ROLE_INK 0x1000000u

// what a press answers: nothing, or a file of the tree to open. Also a place in the preview, already scrolled to, or an
// address opened in the reader's browser
#define CLI_PREVIEW_OPEN_NONE 0u
#define CLI_PREVIEW_OPEN_FILE 1u
#define CLI_PREVIEW_OPEN_PLACE 2u
#define CLI_PREVIEW_OPEN_OUT 3u

// One item, a row of the items cell: its type, and its rectangle in unscaled pixels from the preview's top left. A
// segment's rectangle is its run across and down. Also a run's text, `length` bytes from `text` in the text cell, its
// face, and its size in unscaled pixels. Then its color role, a box's stroke role and its corners' radius, and its
// flags.
//
// Then the source line that its block starts on. Then the address that a link goes to, `link_length` bytes from
// `link` in the text cell, none where 0. Last, the page of its file that a picture shows, counted from 0
typedef struct
{
    unsigned int type;
    int x;
    int y;
    int width;
    int height;
    unsigned int text;
    unsigned int length;
    unsigned int face;
    unsigned int size;
    unsigned int role;
    unsigned int stroke;
    unsigned int radius;
    unsigned int flags;
    unsigned int line;
    unsigned int link;
    unsigned int link_length;
    unsigned int page;
} CliPreviewItem;

// One block of the preview, a row after the items in the items cell, in the order of the tops. It holds the line it
// starts on, its top in unscaled pixels, and its block item's row. Also how deep in other blocks it is, and whether it
// is a heading. Its items come after its block item, before the next block's
typedef struct
{
    unsigned int line;
    int top;
    unsigned int item;
    unsigned int depth;
    int heading;
} CliPreviewBlock;

// The items of a preview in their two movable cells: the items' cell and how many items. Also where its first block
// starts and how many blocks. Then the text's cell and its bytes, and the height that every item fills in unscaled
// pixels, counted as the call adds items. A cell is EMBED_NULL where it carries nothing. The item `at_` starts
// CLI_PREVIEW_ITEM_AT(at_) bytes into the items' cell, and the block `at_` CLI_PREVIEW_BLOCK_AT(items_, at_).
//
// A text set on pages also gives the width and the height of a page, and the gap above each page. It gives how many
// pages it fills. Each is in its items' unit. Its pages stand in one column, each a gap below the last. A text with no
// pages has 0 pages, and its items' unit is the unscaled pixel.
//
// Last, where the blocks' numbers start in the items' cell, one word for each block, in the order of their lines. A
// float or a footnote sets a block away from the order of the source. The number at `at_` starts
// CLI_PREVIEW_ORDER_AT(items_, at_) bytes into the items' cell
typedef struct
{
    const CarcerMovableEntry *cell;
    unsigned int items;
    unsigned long long block_at;
    unsigned int blocks;
    const CarcerMovableEntry *text_cell;
    unsigned int text_bytes;
    int height;
    int page_width;
    int page_height;
    int page_gap;
    unsigned int pages;
    unsigned long long order_at;
} CliPreviewItems;
#define CLI_PREVIEW_ITEM_AT(at_) ((unsigned long long)(at_) * EMBED_SIZEOF(CliPreviewItem))
// The page of `items` that a place `y` down their column is on, counted from 0. The gap above a page is of the page
// before it. The layout, the window and the PDF put an item on its page with this call alone (cli_preview.c)
unsigned int cli_preview_page_of(const CliPreviewItems *items, int y);
#define CLI_PREVIEW_BLOCK_AT(items_, at_)                                                                              \
    ((items_)->block_at + ((unsigned long long)(at_) * EMBED_SIZEOF(CliPreviewBlock)))
#define CLI_PREVIEW_ORDER_AT(items_, at_)                                                                              \
    ((items_)->order_at + ((unsigned long long)(at_) * EMBED_SIZEOF(unsigned int)))

// the max bytes of a run's text the item row passes out beside the row, the run's `length` cut to them
#define CLI_PREVIEW_ROW_TEXT 4096u

// Where a press goes: the file's path from the tree's top, and the line to open it at where `placed`. Also the target,
// one of CLI_PREVIEW_OPEN_*, and the preview's top, a place in it scrolled to
typedef struct
{
    char path[PATH_MAX_LEN];
    unsigned long long line;
    int placed;
    unsigned int target;
    int top_px;
} CliPreviewOpen;

// the preview begun with the mode and the share saved among `entries`, off and half where the store holds none
void cli_preview_begin(const CliPreviewCfg *args);
// the type of preview that the file at `path` has, CLI_PREVIEW_NONE for none
unsigned int cli_preview_type(const CliPreviewCfg *args);
// the mode, and CLI_PREVIEW_ALONE while the view of a PDF file is bound, which has no text beside its pages
unsigned int cli_preview_mode_get(const CliPreviewCfg *args);
// the mode set for every file, and saved. It is the mode that `word` reads, off, beside or alone, where `word` is not
// EMBED_NULL. Else it is `mode` where the preview is in another, and off where it is in `mode` already. The pages of a
// PDF file show in any mode, thus a `mode` with no word changes nothing while they show
void cli_preview_mode_set(const CliPreviewCfg *args);
// The preview's share of the editor's width beside the text, in thousandths, 0 for half
unsigned int cli_preview_share_get(const CliPreviewCfg *args);
// The share set to `share`, in thousandths, 0 for half. The call saves it where `save` is 1
void cli_preview_share_set(const CliPreviewCfg *args);
// the view under `key` bound, with its path read from the views. Where the view, its path or its type changed, the call
// lets the items go and puts the top at 0. 1 where it did. EMBED_NULL unbinds
int cli_preview_show(const CliPreviewCfg *args);
// the step at `now_ms` for the view under `key`, shown in a rectangle `width_px` by `height_px` frame pixels at
// `scale`. The view stays bound. The call arranges the text again where it changed since the last look, and a look is
// due or the width moved. The top follows the view's where the editor moved it, and the block of the cursor's line gets
// the mark. 1 where the preview draws anew
//
// A LaTeX text reads its \input and \include files from its folder under `root`, the open tree's top, and none where it
// is EMBED_NULL. The pages of a PDF file go out again when the file changes and reads
int cli_preview_step(const CliPreviewCfg *args);
// when the next look is due, 0 for none
unsigned long long cli_preview_deadline_ms(const CliPreviewCfg *args);
struct CliPreviewCfg
{
    const StateEntries *entries;
    const char *key;
    const char *path;
    const char *root;
    unsigned int mode;
    const char *mode_word;
    unsigned int share;
    int save;
    unsigned long long now_ms;
    int width_px;
    int height_px;
    int scale;
};

typedef struct
{
    void (*begin)(const CliPreviewCfg *args);
    unsigned int (*type)(const CliPreviewCfg *args);
    unsigned int (*mode_get)(const CliPreviewCfg *args);
    void (*mode_set)(const CliPreviewCfg *args);
    unsigned int (*share_get)(const CliPreviewCfg *args);
    void (*share_set)(const CliPreviewCfg *args);
    int (*show)(const CliPreviewCfg *args);
    int (*step)(const CliPreviewCfg *args);
    unsigned long long (*deadline_ms)(const CliPreviewCfg *args);
} CliPreviewNs;
EMBED_TABLE_LAYOUT(CliPreviewNs, begin, type, mode_get, mode_set, share_get, share_set, show, step, deadline_ms);
EMBED_TABLE_STORAGE CliPreviewNs cli_preview EMBED_UNUSED = {
    .begin = cli_preview_begin,
    .type = cli_preview_type,
    .mode_get = cli_preview_mode_get,
    .mode_set = cli_preview_mode_set,
    .share_get = cli_preview_share_get,
    .share_set = cli_preview_share_set,
    .show = cli_preview_show,
    .step = cli_preview_step,
    .deadline_ms = cli_preview_deadline_ms,
};

// how many items the preview has
unsigned int cli_preview_item_count(const CliPreviewItemCfg *args);
// the item `at`, copied out of its cell, with its text copied beside it and its first byte into `text_out` where that
// is not EMBED_NULL. The copy stays until the next read of a row. The item, EMBED_NULL past the last
const CliPreviewItem *cli_preview_item_row(const CliPreviewItemCfg *args);
// The first item that a draw from the top `top_px` starts at: the first item of the outermost block at that top. Items
// on pages start no later than the first item of the page at that top. A binary search finds each
unsigned int cli_preview_item_first(const CliPreviewItemCfg *args);
// The item that a draw down to the place `top_px` ends before. For items on pages, that is the first item of the page
// after the page at that place. For other items it is the count of the items
unsigned int cli_preview_item_end(const CliPreviewItemCfg *args);
// the height that every item fills, in the items' unit
int cli_preview_item_extent(const CliPreviewItemCfg *args);
// The pages of the items into `pages_out`, and the zoom that lays them in the rectangle. Pages fill the rectangle's
// width less a pad on each side. Thus an item's unit is `zoom` unscaled pixels over `unit`. Items with no pages take a
// zoom of 1 over 1 and no pad
void cli_preview_item_pages(const CliPreviewItemCfg *args);
// the ink of the role `role` on white paper, as 0xRRGGBB. The pages draw in it, and a file printed from them prints in
// it
unsigned int cli_preview_item_ink(const CliPreviewItemCfg *args);

// The pages of the items. An item's unit takes `zoom` over `unit` of the rectangle's unscaled pixels. Then the pad left
// of the pages. Then how many pages, and a page's width, its height and the gap above it, in the items' unit
typedef struct
{
    int zoom;
    int unit;
    int pad;
    unsigned int pages;
    int page_width;
    int page_height;
    int page_gap;
} CliPreviewPages;

struct CliPreviewItemCfg
{
    unsigned int at;
    int top_px;
    const char **text_out;
    unsigned int role;
    CliPreviewPages *pages_out;
};

typedef struct
{
    unsigned int (*count)(const CliPreviewItemCfg *args);
    const CliPreviewItem *(*item)(const CliPreviewItemCfg *args);
    unsigned int (*first)(const CliPreviewItemCfg *args);
    unsigned int (*end)(const CliPreviewItemCfg *args);
    int (*extent)(const CliPreviewItemCfg *args);
    void (*pages)(const CliPreviewItemCfg *args);
    unsigned int (*ink)(const CliPreviewItemCfg *args);
} CliPreviewItemNs;
EMBED_TABLE_LAYOUT(CliPreviewItemNs, count, item, first, end, extent, pages, ink);
EMBED_TABLE_STORAGE CliPreviewItemNs cli_preview_item EMBED_UNUSED = {
    .count = cli_preview_item_count,
    .item = cli_preview_item_row,
    .first = cli_preview_item_first,
    .end = cli_preview_item_end,
    .extent = cli_preview_item_extent,
    .pages = cli_preview_item_pages,
    .ink = cli_preview_item_ink,
};

// the top moved by `delta_px` unscaled pixels, no further up than the first item, and no further down than where the
// last fills the rectangle. In the beside mode, the call passes the source line at the new top to the view as its
// scroll. Then it reads the view's top back. Thus the follow leads nothing. 1 where the top moved
int cli_preview_scroll_by(const CliPreviewScrollCfg *args);
// The key `name` given to the pages of a PDF file, which its view has no text to move in. An arrow moves the top by a
// row, and a page key by the rectangle less a row. Home and End go to the first page and the last. 1 where the pages
// took the key, else 0
int cli_preview_scroll_key(const CliPreviewScrollCfg *args);
// the top, in the items' unit
int cli_preview_scroll_top(const CliPreviewScrollCfg *args);
// the source line at the top `top_px`, between the two blocks that it is between. Its fraction of a line, in 65536ths,
// goes into `fraction_out` where that is not EMBED_NULL. A binary search over the blocks finds it
unsigned long long cli_preview_scroll_line_at(const CliPreviewScrollCfg *args);
// the top of the source line `line` and `line_fraction` 65536ths, between the two blocks that it falls between. A
// binary search over the blocks finds it
int cli_preview_scroll_top_of(const CliPreviewScrollCfg *args);
struct CliPreviewScrollCfg
{
    int delta_px;
    int top_px;
    unsigned long long line;
    unsigned int line_fraction;
    unsigned int *fraction_out;
    const char *name;
};

typedef struct
{
    int (*by)(const CliPreviewScrollCfg *args);
    int (*key)(const CliPreviewScrollCfg *args);
    int (*top)(const CliPreviewScrollCfg *args);
    unsigned long long (*line_at)(const CliPreviewScrollCfg *args);
    int (*top_of)(const CliPreviewScrollCfg *args);
} CliPreviewScrollNs;
EMBED_TABLE_LAYOUT(CliPreviewScrollNs, by, key, top, line_at, top_of);
EMBED_TABLE_STORAGE CliPreviewScrollNs cli_preview_scroll EMBED_UNUSED = {
    .by = cli_preview_scroll_by,
    .key = cli_preview_scroll_key,
    .top = cli_preview_scroll_top,
    .line_at = cli_preview_scroll_line_at,
    .top_of = cli_preview_scroll_top_of,
};

// the innermost block at or before the source line `line` marked, with the block marked before let go. 1 where the mark
// moved
int cli_preview_mark_line(const CliPreviewMarkCfg *args);
// a press at `x`, `y` unscaled pixels from the preview's top left, resolved into `open_out`. A link to a place of the
// preview scrolls there, and one to a file of the tree answers the file. The call opens one to an address out of the
// tree in the reader's browser. The target, CLI_PREVIEW_OPEN_NONE where the press is on no link
unsigned int cli_preview_mark_press(const CliPreviewMarkCfg *args);
struct CliPreviewMarkCfg
{
    unsigned long long line;
    int x;
    int y;
    CliPreviewOpen *open_out;
};

typedef struct
{
    int (*mark)(const CliPreviewMarkCfg *args);
    unsigned int (*press)(const CliPreviewMarkCfg *args);
} CliPreviewMarkNs;
EMBED_TABLE_LAYOUT(CliPreviewMarkNs, mark, press);
EMBED_TABLE_STORAGE CliPreviewMarkNs cli_preview_mark EMBED_UNUSED = {
    .mark = cli_preview_mark_line,
    .press = cli_preview_mark_press,
};

#endif
