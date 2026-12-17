// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// preview_latex.c: a LaTeX text as the preview's items, set as LaTeX sets an article on its pages. The text's own
// macros expand first. Then a walk of the expanded text reads its commands and environments, and puts each character
// into a word of the open paragraph. A paragraph's lines break as TeX breaks them, by the least sum of demerits over
// the paragraph. TeX justifies each line but the last. A display, a table, a list's label and a heading set out as the
// article class sets them.
//
// The class's size option and paper give the page and its text block, as article.cls and its .clo files give them.
// The geometry package, the setspace package and the lengths that the text sets change them as those packages do. A
// line that passes the text block's foot goes to the next page. Each footnote sets at the foot of the page that holds
// its mark, and the page's number sets under the text block.
//
// The text sets in the window's text and code faces, the faces that the reader chose. The math sets in the math face of
// the tree. Each face's own advances measure its glyphs (latex_faces.c).
//
// The layout runs three times. The first pass reads the labels and their numbers, and sorts them once. The second
// counts the items, the blocks and the text's bytes. The third writes them into cells taken at those counts, and once
// into movable cells with the size of what they carry.
//
// Every place is in the layout's unit until an item takes it: a thousandth of a tenth of a point. An item's places and
// sizes are in tenths of a point
#include "latex_internal.h"

#include "../text/sort.h"
#include "../text/text.h"

// the bounds of the tables. They hold the words of a paragraph, the footnotes, the theorem kinds and the cells of a
// table. They also hold the columns and rows of a table and the glyphs of a list's label. Then the lines of a cell of a
// fixed width. Last, the lists one inside another, and the places where a line may break inside one formula
#define LAY_WORDS 4096u
#define LAY_NOTES 256u
#define LAY_THEOREMS 64u
#define LAY_CELLS 2048u
#define LAY_COLUMNS 32u
#define LAY_ROWS 512u
#define LAY_LABEL 48u
#define LAY_LISTS 8u
#define LAY_MATH_BREAKS 64u

// An interword space with its stretch, its shrink and its added space after a sentence, in thousandths of an em. The
// space is the text face's space, and the others are a half and thirds of it, as Computer Modern sets them
#define LAY_SPACE (s_space)
static int s_space;
#define LAY_STRETCH (LAY_SPACE / 2)
#define LAY_SHRINK (LAY_SPACE / 3)
#define LAY_EXTRA (LAY_SPACE / 3)
// the margins of a quote and a rule's thickness, in thousandths of an em
#define LAY_QUOTE 2500
#define LAY_RULE 40

// a point in the layout's unit: ten thousandths of a tenth of a point
#define LAY_PT 10000
// a TeX inch, 72.27 points, in the layout's unit
#define LAY_INCH 722700
// the gap above each page in the column of pages that the preview shows
#define LAY_PAGE_GAP (12 * LAY_PT)

// The lengths that the text reads and sets by name, with \setlength, \addtolength or an assignment. Each is in the
// layout's unit
#define LEN_ABOVEDISPLAYSKIP 0u
#define LEN_ARRAYCOLSEP 1u
#define LEN_ARRAYRULEWIDTH 2u
#define LEN_BASELINESKIP 3u
#define LEN_BELOWDISPLAYSKIP 4u
#define LEN_BIGSKIPAMOUNT 5u
#define LEN_COLUMNSEP 6u
#define LEN_EVENSIDEMARGIN 7u
#define LEN_FBOXRULE 8u
#define LEN_FBOXSEP 9u
#define LEN_FOOTNOTESEP 10u
#define LEN_FOOTSKIP 11u
#define LEN_HEADHEIGHT 12u
#define LEN_HEADSEP 13u
#define LEN_HOFFSET 14u
#define LEN_INTEXTSEP 15u
#define LEN_ITEMSEP 16u
#define LEN_JOT 17u
#define LEN_LABELSEP 18u
#define LEN_LINESKIP 19u
#define LEN_MARGINPARSEP 20u
#define LEN_MARGINPARWIDTH 21u
#define LEN_MEDSKIPAMOUNT 22u
#define LEN_ODDSIDEMARGIN 23u
#define LEN_PAPERHEIGHT 24u
#define LEN_PAPERWIDTH 25u
#define LEN_PARINDENT 26u
#define LEN_PARSEP 27u
#define LEN_PARSKIP 28u
#define LEN_SMALLSKIPAMOUNT 29u
#define LEN_TABCOLSEP 30u
#define LEN_TEXTFLOATSEP 31u
#define LEN_TEXTHEIGHT 32u
#define LEN_TEXTWIDTH 33u
#define LEN_TOPMARGIN 34u
#define LEN_TOPSEP 35u
#define LEN_TOPSKIP 36u
#define LEN_UNITLENGTH 37u
#define LEN_VOFFSET 38u
#define LAY_LENGTHS 39u

// the names of the lengths, in the order of their numbers, which is the order of their names for a search by halves
static const char *const s_length_names[LAY_LENGTHS] = {
    "abovedisplayskip", "arraycolsep",   "arrayrulewidth",  "baselineskip",    "belowdisplayskip", "bigskipamount",
    "columnsep",        "evensidemargin", "fboxrule",       "fboxsep",         "footnotesep",      "footskip",
    "headheight",       "headsep",       "hoffset",         "intextsep",       "itemsep",          "jot",
    "labelsep",         "lineskip",      "marginparsep",    "marginparwidth",  "medskipamount",    "oddsidemargin",
    "paperheight",      "paperwidth",    "parindent",       "parsep",          "parskip",          "smallskipamount",
    "tabcolsep",        "textfloatsep",  "textheight",      "textwidth",       "topmargin",        "topsep",
    "topskip",          "unitlength",    "voffset"};

// the lengths that set the text block on the paper, which the geometry package sets and \restoregeometry puts back
#define LAY_BLOCK_LENGTHS 7u
static const unsigned int s_block_lengths[LAY_BLOCK_LENGTHS] = {
    LEN_TEXTWIDTH, LEN_TEXTHEIGHT, LEN_HOFFSET, LEN_VOFFSET, LEN_ODDSIDEMARGIN, LEN_EVENSIDEMARGIN, LEN_TOPMARGIN};

// The class's size options, 10pt, 11pt and 12pt, as LaTeX's size10.clo, size11.clo and size12.clo set them. For each:
// the ten sizes from \tiny to \Huge and the baselineskip of each, in tenths of a point. Then, in hundredths of a point,
// the indent of a paragraph, the widest measure, the topskip and the space about a display. Then the space between
// footnotes, the space above the footnotes, and a list's topsep, itemsep and parsep. Last, the setspace package's
// stretches for one and a half and for double spacing, in thousandths
typedef struct
{
    unsigned int sizes[10];
    unsigned int skips[10];
    int parindent;
    int textwidth;
    int topskip;
    int display;
    int footnotesep;
    int footins;
    int topsep;
    int itemsep;
    int parsep;
    int onehalf;
    int doubled;
} LayClass;

static const LayClass s_classes[3] = {
    {{50u, 70u, 80u, 90u, 100u, 120u, 144u, 173u, 207u, 249u},
     {60u, 80u, 95u, 110u, 120u, 140u, 180u, 220u, 250u, 300u},
     1500,
     34500,
     1000,
     1000,
     665,
     900,
     800,
     400,
     400,
     1250,
     1667},
    {{60u, 80u, 90u, 100u, 110u, 120u, 144u, 173u, 207u, 249u},
     {70u, 95u, 110u, 120u, 136u, 140u, 180u, 220u, 250u, 300u},
     1700,
     36000,
     1100,
     1100,
     770,
     1000,
     900,
     450,
     450,
     1213,
     1618},
    {{60u, 80u, 100u, 110u, 120u, 144u, 173u, 207u, 249u, 249u},
     {70u, 95u, 120u, 136u, 145u, 180u, 220u, 250u, 300u, 300u},
     1800,
     39000,
     1200,
     1200,
     840,
     1080,
     1000,
     500,
     500,
     1241,
     1655}};
// the rise of a superscript and the fall of a subscript in text, and the space before a footnote's text
#define LAY_RISE 420
#define LAY_FALL 200
#define LAY_NOTE_MARK 1800

// the ways a paragraph's lines set out: justified, flush left, centered and flush right
#define LAY_JUSTIFY 0u
#define LAY_LEFT 1u
#define LAY_CENTER 2u
#define LAY_RIGHT 3u

// the families and the shapes of the text's type
#define LAY_ROMAN 0u
#define LAY_SANS 1u
#define LAY_MONO 2u
#define LAY_UPRIGHT 0u
#define LAY_ITALIC 1u
#define LAY_CAPS 2u

// the kinds of list, and the styles of a theorem
#define LAY_ITEMIZE 0u
#define LAY_ENUMERATE 1u
#define LAY_DESCRIPTION 2u
#define LAY_BIBLIOGRAPHY 3u
#define LAY_PLAIN 0u
#define LAY_DEFINITION 1u
#define LAY_REMARK 2u

// a prevdepth that sets no space between two lines: the pen is then the top of what comes next
#define LAY_IGNORE (-0x40000000)
#define LAY_INFINITE 0x7fffffffffffffffLL

// the sizes of the type in tenths of a point, from \tiny to \Huge, as the class's size option sets them. Then the index
// of the body's
static const unsigned int *s_sizes = s_classes[0].sizes;
#define LAY_NORMAL 4u

// the margins of a list at each depth, in thousandths of an em
static const int s_list_margins[4] = {2500, 2200, 1870, 1700};

LatexRun g_cli_latex;

// The type of the text: its family, its weight, its shape, its size in pixels, and its color role. Then the link it
// is in, none where its length is 0, and its rise from the baseline in thousandths of a pixel
typedef struct
{
    unsigned int family;
    unsigned int bold;
    unsigned int shape;
    unsigned int size;
    unsigned int role;
    unsigned int link;
    unsigned int link_length;
    int raise;
} LayFont;

// What a group or an environment keeps and gives back at its end. First the type, the way lines set out, and the left
// and the width of the measure. Also whether spaces hold their words together. Then the lengths, the size that a set
// baselineskip holds for, and the stretch of the baselines in thousandths, as \linespread sets it. Last, the stretch of
// a table's rows in thousandths, as a definition of \arraystretch sets it
typedef struct
{
    LayFont font;
    unsigned int align;
    int left;
    int width;
    int keep;
    int len[LAY_LENGTHS];
    unsigned int baseline_size;
    int stretch;
    int array_stretch;
} LayScope;

// The geometry package's options: each dimension given, with whether it was, and the scales of the text block. Then
// whether the head and the foot count in the block's height
typedef struct
{
    int left;
    int right;
    int top;
    int bottom;
    int width;
    int height;
    int has_left;
    int has_right;
    int has_top;
    int has_bottom;
    int has_width;
    int has_height;
    int hscale;
    int vscale;
    int include_head;
    int include_foot;
    int loaded;
} LayGeometry;

// One word of a paragraph: its glyphs, `count` from `first` in the placed table, its width, and its ink above and
// below the baseline. Then the glue after it: its width, its stretch, its shrink, and whether it fills a line. Last,
// whether a line may not break at it, whether a line ends after it, and whether it holds glue. Then the penalty of a
// break after it, as TeX gives one inside a formula
typedef struct
{
    unsigned int first;
    unsigned int count;
    int width;
    int height;
    int depth;
    int glue;
    int stretch;
    int shrink;
    int fill;
    int keep;
    int forced;
    int glued;
    int penalty;
} LayWord;

// One kind of theorem: its environment's name, its title, the kind whose counter it shares, and its count. Then whether
// a section's number leads its number, whether it has a number, and its style
typedef struct
{
    char name[LATEX_NAME];
    char title[LATEX_NAME];
    unsigned int shared;
    unsigned int count;
    int within;
    int numbered;
    unsigned int style;
} LayTheorem;

// One cell of a table: its row and first column, how many columns it spans, and how it aligns. Then its words, `words`
// from `first`, its width, its ink, and how many lines it takes in a column of a fixed width
typedef struct
{
    unsigned int row;
    unsigned int column;
    unsigned int span;
    char align;
    unsigned int first;
    unsigned int words;
    int width;
    int height;
    int depth;
} LayCell;

// The items as a pass sets them out, in this call's cells, as preview_markdown.c's MarkdownLaid holds them
typedef struct
{
    CliPreviewItem *item;
    unsigned int items;
    CliPreviewBlock *block;
    unsigned int blocks;
    char *text;
    unsigned int text_bytes;
    int height;
} LayLaid;

// The state of one pass. It holds the items it sets out and whether it writes, the source's first line, and the scope
// now. Then the pen, the last line's depth and the space that waits above the next line. Then the page's left and
// measure. Then the open paragraph: its words, whether a word is open, its indent, its line and block, and how it sets
// out. Then the label of a list's item that waits for its first line. Then the counters, the footnotes, the title's
// parts, the theorem kinds, and the place that the line count last reached.
//
// Last, the page. The class of the size option, the geometry package's options, and the lengths of the text block that
// \restoregeometry puts back. Then the paper's width and height as the document begins. The page now and its top, and
// the text block's top on a page and its height. Whether nothing is on the page yet, whether each page and this page
// show their numbers, and whether the page breaks wait. Then the room that the page's footnotes take at its foot. For
// each footnote, the word of the paragraph that holds its mark and the page that its mark is on. LATEX_NONE is the page
// of a mark on none. Last, how many footnotes the pass sets at their pages' feet
typedef struct
{
    LayLaid *laid;
    int writing;
    unsigned int first_line;
    LayScope scope;
    int pen;
    int depth;
    int pending;
    int page_left;
    int page_width;
    unsigned int words;
    int word_open;
    int para_open;
    int para_indent;
    unsigned int para_line;
    unsigned int para_block;
    int para_top;
    int para_lines;
    int para_heading;
    int para_caption;
    int para_ragged;
    int no_indent;
    int quiet;
    int capturing;
    int sf;
    LatexPlaced label[LAY_LABEL];
    unsigned int label_count;
    int label_width;
    int label_right;
    int label_pending;
    unsigned int section[6];
    int appendix;
    unsigned int equation;
    unsigned int figure;
    unsigned int table;
    unsigned int notes;
    unsigned int note_from[LAY_NOTES];
    unsigned int note_to[LAY_NOTES];
    unsigned int bib;
    unsigned int lists;
    unsigned int list_kind[LAY_LISTS];
    unsigned int list_count[LAY_LISTS];
    int list_margin[LAY_LISTS];
    unsigned int float_kind;
    unsigned int part_from[3];
    unsigned int part_to[3];
    int part_had[3];
    LayTheorem theorem[LAY_THEOREMS];
    unsigned int theorems;
    unsigned int theorem_style;
    unsigned int line_place;
    unsigned int line_count;
    const LayClass *class_of;
    LayGeometry geometry;
    int block_first[LAY_BLOCK_LENGTHS];
    int paper_width;
    int paper_height;
    unsigned int page;
    int page_top;
    int text_top;
    int text_height;
    int page_fresh;
    int page_numbered;
    int this_page_numbered;
    int no_pages;
    int notes_room;
    unsigned int note_word[LAY_NOTES];
    unsigned int note_page[LAY_NOTES];
    unsigned int notes_set;
} LayState;

static LayState s_lay;
static LayWord s_words[LAY_WORDS];
static long long s_demerits[LAY_WORDS + 1u];
static unsigned int s_from[LAY_WORDS + 1u];
static LayCell s_cells[LAY_CELLS];

static void walk(unsigned int from, unsigned int to, unsigned int depth);

// ---- the reads of the text and the tables that the files share ----

const CliLatexMetric *latex_metric(unsigned int code)
{
    unsigned int low = 0u;
    unsigned int high = CLI_LATEX_METRICS;
    while (low < high)
    {
        const unsigned int middle = low + ((high - low) / 2u);
        const unsigned int found = g_cli_latex_metrics[middle].code;
        if (found == code)
        {
            return &g_cli_latex_metrics[middle];
        }
        if (found < code)
        {
            low = middle + 1u;
        }
        else
        {
            high = middle;
        }
    }
    return NULL;
}

int latex_advance(unsigned int code, unsigned int size)
{
    const CliLatexMetric *const metric = latex_metric(code);
    // an advance in thousandths of an em times a size in pixels is thousandths of a pixel, a few dozen thousand
    return ((metric != NULL) ? metric->advance : 500) * (int)size;
}

unsigned int latex_letter_code(unsigned int code, unsigned int alphabet)
{
    if (alphabet >= CLI_LATEX_ALPHABETS)
    {
        return code;
    }
    const CliLatexAlphabet *const row = &g_cli_latex_alphabets[alphabet];
    unsigned int mapped = code;
    if ((code >= 'A') && (code <= 'Z') && (row->latin != 'A'))
    {
        mapped = row->latin + (code - 'A');
    }
    else if ((code >= 'a') && (code <= 'z') && (row->latin != 'A'))
    {
        mapped = row->latin + 26u + (code - 'a');
    }
    else if ((code >= '0') && (code <= '9') && (row->digit != 0u) && (row->digit != '0'))
    {
        mapped = row->digit + (code - '0');
    }
    else if ((row->greek != 0u) && (row->greek != 0x391u))
    {
        if ((code >= 0x391u) && (code <= 0x3A9u))
        {
            mapped = row->greek + (code - 0x391u);
        }
        else if ((code >= 0x3B1u) && (code <= 0x3C9u))
        {
            mapped = row->greek + 26u + (code - 0x3B1u);
        }
        else
        {
            // the symbols after the small Greek run, in the order Unicode keeps them
            static const unsigned int s_after[7] = {0x2202u, 0x3F5u, 0x3D1u, 0x3F0u, 0x3D5u, 0x3F1u, 0x3D6u};
            for (unsigned int at = 0u; at < 7u; at += 1u)
            {
                mapped = (code == s_after[at]) ? row->greek + 51u + at : mapped;
            }
            mapped = (code == 0x2207u) ? row->greek + 25u : mapped;
        }
    }
    // a character that Unicode keeps out of the run takes the one that stands in for it
    unsigned int low = 0u;
    unsigned int high = CLI_LATEX_HOLES;
    while (low < high)
    {
        const unsigned int middle = low + ((high - low) / 2u);
        const unsigned int place = g_cli_latex_holes[middle].place;
        if (place == mapped)
        {
            return g_cli_latex_holes[middle].code;
        }
        if (place < mapped)
        {
            low = middle + 1u;
        }
        else
        {
            high = middle;
        }
    }
    return mapped;
}

unsigned int latex_name_end(unsigned int at, unsigned int to)
{
    if (at >= to)
    {
        return to;
    }
    if (!ascii.in(&(AsciiCfg){.type = MMGR_ASCII_ALPHA, .byte = (embed_u8)g_cli_latex.text[at]}))
    {
        return at + 1u;
    }
    return (unsigned int)EMBED_CALL(cli_text_at_size_classes.end_class, CliTextAtSizeClassesCfg,
                                    .text = g_cli_latex.text, .at = at, .size = to,
                                    .classes = CLI_TEXT_UPPER | CLI_TEXT_LOWER, .set = "");
}

unsigned int latex_group_end(unsigned int at, unsigned int to)
{
    const char *const text = g_cli_latex.text;
    unsigned int depth = 0u;
    unsigned int walk_at = at;
    while (walk_at < to)
    {
        walk_at = (unsigned int)EMBED_CALL(cli_text_at_size_classes.to_any, CliTextAtSizeClassesCfg, .text = text,
                                           .at = walk_at, .size = to, .set = "{}\\");
        if (walk_at >= to)
        {
            return to;
        }
        const char byte = text[walk_at];
        if (byte == '\\')
        {
            walk_at += 2u;
            continue;
        }
        if (byte == '{')
        {
            depth += 1u;
        }
        else
        {
            depth -= 1u;
            if (depth == 0u)
            {
                return walk_at;
            }
        }
        walk_at += 1u;
    }
    return to;
}

unsigned int latex_bracket_end(unsigned int at, unsigned int to)
{
    const char *const text = g_cli_latex.text;
    unsigned int depth = 0u;
    unsigned int walk_at = at + 1u;
    while (walk_at < to)
    {
        walk_at = (unsigned int)EMBED_CALL(cli_text_at_size_classes.to_any, CliTextAtSizeClassesCfg, .text = text,
                                           .at = walk_at, .size = to, .set = "{}]\\");
        if (walk_at >= to)
        {
            return to;
        }
        const char byte = text[walk_at];
        if (byte == '\\')
        {
            walk_at += 2u;
            continue;
        }
        if (byte == '{')
        {
            depth += 1u;
        }
        else if (byte == '}')
        {
            depth = (depth > 0u) ? depth - 1u : 0u;
        }
        else if (depth == 0u)
        {
            return walk_at;
        }
        walk_at += 1u;
    }
    return to;
}

unsigned int latex_blank_end(unsigned int at, unsigned int to)
{
    const char *const text = g_cli_latex.text;
    unsigned int past = (unsigned int)EMBED_CALL(cli_text_at_size_classes.end_any, CliTextAtSizeClassesCfg,
                                                 .text = text, .at = at, .size = to, .set = " \t\x1f");
    if ((past < to) && (text[past] == '\n'))
    {
        const unsigned int next = (unsigned int)EMBED_CALL(cli_text_at_size_classes.end_any, CliTextAtSizeClassesCfg,
                                                           .text = text, .at = past + 1u, .size = to, .set = " \t");
        // a blank line ends a paragraph, and the blanks stop before it
        past = ((next < to) && (text[next] == '\n')) ? past : next;
    }
    return past;
}

int latex_placed_put(const LatexPlaced *placed)
{
    if (g_cli_latex.placed_count >= LATEX_PLACED)
    {
        return 0;
    }
    g_cli_latex.placed[g_cli_latex.placed_count] = *placed;
    g_cli_latex.placed_count += 1u;
    return 1;
}

void latex_label_put(const char *key, unsigned int length)
{
    if (!g_cli_latex.recording || (g_cli_latex.labels >= LATEX_LABELS) || (length + 1u >= LATEX_NAME) || (length == 0u))
    {
        return;
    }
    LatexLabel *const label = &g_cli_latex.label[g_cli_latex.labels];
    char keyed[LATEX_NAME] = {0};
    memor.cpy(&(MemoriaCfg){.dst = keyed, .src = key, .bytes = length});
    memor.cpy(&(MemoriaCfg){.dst = label->key, .src = keyed, .bytes = LATEX_NAME});
    memor.cpy(&(MemoriaCfg){.dst = label->value, .src = g_cli_latex.number, .bytes = LATEX_NUMBER});
    g_cli_latex.labels += 1u;
}

// the order of two labels by their keys
static int label_order(const void *one, const void *other)
{
    const LatexLabel *const left = (const LatexLabel *)one;
    const LatexLabel *const right = (const LatexLabel *)other;
    return memor.cmp(&(MemoriaCfg){.src = left->key, .other = right->key, .bytes = LATEX_NAME});
}

const char *latex_label_value(const char *key, unsigned int length)
{
    if (g_cli_latex.recording || (length + 1u >= LATEX_NAME))
    {
        return NULL;
    }
    char wanted[LATEX_NAME] = {0};
    memor.cpy(&(MemoriaCfg){.dst = wanted, .src = key, .bytes = length});
    unsigned int low = 0u;
    unsigned int high = g_cli_latex.labels;
    while (low < high)
    {
        const unsigned int middle = low + ((high - low) / 2u);
        const int order =
            memor.cmp(&(MemoriaCfg){.src = g_cli_latex.label[middle].key, .other = wanted, .bytes = LATEX_NAME});
        if (order == 0)
        {
            return g_cli_latex.label[middle].value;
        }
        if (order < 0)
        {
            low = middle + 1u;
        }
        else
        {
            high = middle;
        }
    }
    return NULL;
}

unsigned int latex_symbol(const char *name, unsigned int length, unsigned int *kind)
{
    unsigned int low = 0u;
    unsigned int high = CLI_LATEX_SYMBOLS;
    while (low < high)
    {
        const unsigned int middle = low + ((high - low) / 2u);
        const CliLatexSymbol *const symbol = &g_cli_latex_symbols[middle];
        const unsigned int own =
            (unsigned int)cellul.len(&(CatenaFinitaCfg){.src = symbol->name, .cap = CLI_LATEX_SYMBOL_NAME});
        const unsigned int shorter = (own < length) ? own : length;
        int order = memor.cmp(&(MemoriaCfg){.src = symbol->name, .other = name, .bytes = shorter});
        order = (order != 0) ? order : ((own < length) ? -1 : ((own > length) ? 1 : 0));
        if (order == 0)
        {
            *kind = symbol->kind;
            return symbol->code;
        }
        if (order < 0)
        {
            low = middle + 1u;
        }
        else
        {
            high = middle;
        }
    }
    return 0u;
}

// ---- the items, as preview_markdown.c puts them ----

// thousandths of a pixel rounded to a whole pixel
static int px(int milli)
{
    return (milli >= 0) ? ((milli + 500) / 1000) : -((-milli + 500) / 1000);
}

// the item `item` put after the items, the height that every item fills grown to its foot: its row
static unsigned int item_put(const CliPreviewItem *item)
{
    LayLaid *const laid = s_lay.laid;
    const unsigned int at = laid->items;
    if (s_lay.writing)
    {
        laid->item[at] = *item;
    }
    laid->items += 1u;
    const int foot = item->y + item->height;
    laid->height = (foot > laid->height) ? foot : laid->height;
    return at;
}

// the item at the row `at` stretched to `height`, its foot the new height that every item fills
static void item_height_put(unsigned int at, int height)
{
    LayLaid *const laid = s_lay.laid;
    if (s_lay.writing)
    {
        laid->item[at].height = height;
        const int foot = laid->item[at].y + height;
        laid->height = (foot > laid->height) ? foot : laid->height;
    }
}

// `length` bytes of `bytes` put after the text: where they start in the text cell
static unsigned int text_put(const char *bytes, unsigned int length)
{
    LayLaid *const laid = s_lay.laid;
    const unsigned int at = laid->text_bytes;
    if (s_lay.writing && (length != 0u))
    {
        memor.cpy(&(MemoriaCfg){.dst = laid->text + at, .src = bytes, .bytes = length});
    }
    laid->text_bytes += length;
    return at;
}

// a block that starts on the source line `line` at the top `top` in pixels, a heading where `heading`: its rectangle's
// item's row
static unsigned int block_put(unsigned int line, int top, int heading)
{
    LayLaid *const laid = s_lay.laid;
    if (s_lay.writing)
    {
        laid->block[laid->blocks] = (CliPreviewBlock){line, top, laid->items, 0u, heading};
    }
    laid->blocks += 1u;
    return item_put(&(CliPreviewItem){.type = CLI_PREVIEW_ITEM_BLOCK,
                                      .x = px(s_lay.page_left),
                                      .y = top,
                                      .width = px(s_lay.page_width),
                                      .role = CLI_PREVIEW_ROLE_HERE,
                                      .stroke = CLI_PREVIEW_ROLE_NONE,
                                      .line = line});
}

// the source line of the place `at` of the expanded text. The count runs on from the place it last reached, and from
// the start where `at` is before it
static unsigned int line_at(unsigned int at)
{
    if (at < s_lay.line_place)
    {
        s_lay.line_place = 0u;
        s_lay.line_count = 0u;
    }
    const unsigned int to = (at < g_cli_latex.length) ? at : g_cli_latex.length;
    s_lay.line_count += (unsigned int)EMBED_CALL(cli_text_size_byte.count, CliTextSizeByteCfg,
                                                 .text = g_cli_latex.text + s_lay.line_place,
                                                 .size = to - s_lay.line_place, .byte = '\n');
    s_lay.line_place = to;
    return s_lay.first_line + s_lay.line_count;
}

// the character `code` written as UTF-8 into `bytes_out`: how many bytes
static unsigned int utf8_written(unsigned int code, char bytes_out[4])
{
    // each byte written is a code point's bits under its marks, which a byte carries
    if (code < 0x80u)
    {
        bytes_out[0] = (char)code;
        return 1u;
    }
    if (code < 0x800u)
    {
        bytes_out[0] = (char)(0xc0u | (code >> 6u));
        bytes_out[1] = (char)(0x80u | (code & 0x3fu));
        return 2u;
    }
    if (code < 0x10000u)
    {
        bytes_out[0] = (char)(0xe0u | (code >> 12u));
        bytes_out[1] = (char)(0x80u | ((code >> 6u) & 0x3fu));
        bytes_out[2] = (char)(0x80u | (code & 0x3fu));
        return 3u;
    }
    bytes_out[0] = (char)(0xf0u | (code >> 18u));
    bytes_out[1] = (char)(0x80u | ((code >> 12u) & 0x3fu));
    bytes_out[2] = (char)(0x80u | ((code >> 6u) & 0x3fu));
    bytes_out[3] = (char)(0x80u | (code & 0x3fu));
    return 4u;
}

// the placed glyphs and rules, `count` from `first`, put as items with their left at `x` and their baseline at
// `baseline`. Glyphs of one size, role, link and rise that follow each other with no gap go as one run
static void glyphs_emit(unsigned int first, unsigned int count, int x, int baseline, unsigned int line)
{
    if (s_lay.quiet)
    {
        return;
    }
    unsigned int at = first;
    const unsigned int end = first + count;
    while (at < end)
    {
        const LatexPlaced *const start = &g_cli_latex.placed[at];
        if (start->code == 0u)
        {
            const int top = baseline - (start->y + start->height);
            const int height = px(start->height);
            (void)item_put(&(CliPreviewItem){.type = CLI_PREVIEW_ITEM_RULE,
                                             .x = px(x + start->x),
                                             .y = px(top),
                                             .width = (px(start->width) > 0) ? px(start->width) : 1,
                                             .height = (height > 0) ? height : 1,
                                             .role = start->role,
                                             .stroke = CLI_PREVIEW_ROLE_NONE,
                                             .line = line});
            at += 1u;
            continue;
        }
        char bytes[4];
        unsigned int length = utf8_written(start->code, bytes);
        const unsigned int text = text_put(bytes, length);
        int run_end = start->x + start->width;
        unsigned int next = at + 1u;
        while ((next < end) && (g_cli_latex.placed[next].code != 0u) && (g_cli_latex.placed[next].x == run_end) &&
               (g_cli_latex.placed[next].y == start->y) && (g_cli_latex.placed[next].size == start->size) &&
               (g_cli_latex.placed[next].role == start->role) && (g_cli_latex.placed[next].link == start->link) &&
               (g_cli_latex.placed[next].link_length == start->link_length) &&
               (g_cli_latex.placed[next].face == start->face) && (g_cli_latex.placed[next].flags == start->flags))
        {
            const unsigned int more = utf8_written(g_cli_latex.placed[next].code, bytes);
            (void)text_put(bytes, more);
            length += more;
            run_end += g_cli_latex.placed[next].width;
            next += 1u;
        }
        const int glyph_baseline = px(baseline - start->y);
        const int left = px(x + start->x);
        const int right = (x + run_end + 999) / 1000;
        // A run of the window's text faces has its baseline at its foot, as a run of the math face has. Thus the two
        // share one baseline on a line
        const unsigned int face = (start->face == LATEX_FACE_CODE)   ? CLI_PREVIEW_FACE_CODE
                                  : (start->face == LATEX_FACE_SANS) ? CLI_PREVIEW_FACE_SANS
                                                                     : CLI_PREVIEW_FACE_MATH;
        const unsigned int foot = (start->face != LATEX_FACE_MATH) ? (start->flags | CLI_PREVIEW_FOOT) : 0u;
        (void)item_put(&(CliPreviewItem){.type = CLI_PREVIEW_ITEM_TEXT,
                                         .x = left,
                                         .y = glyph_baseline - (int)start->size,
                                         .width = (right > left) ? right - left : 1,
                                         .height = (int)start->size,
                                         .text = text,
                                         .length = length,
                                         .face = face,
                                         .size = start->size,
                                         .role = start->role,
                                         .stroke = CLI_PREVIEW_ROLE_NONE,
                                         .flags = foot,
                                         .line = line,
                                         .link = start->link,
                                         .link_length = start->link_length});
        at = next;
    }
}

// ---- the vertical list ----

// the length `length` of the scope now, in the layout's unit
static int lay_len(unsigned int length)
{
    return s_lay.scope.len[length];
}

// The distance between two baselines at the type's size now. A size command sets the class's baselineskip of its
// size, and a set baselineskip holds until the size moves. \linespread stretches each
static int baseline_skip(void)
{
    const unsigned int size = s_lay.scope.font.size;
    // a size not in the class's table takes a fifth more than itself, as the class's sizes about do
    int skip = (int)size * 1200;
    for (unsigned int at = 0u; at < 10u; at += 1u)
    {
        skip = (s_sizes[at] == size) ? (int)s_lay.class_of->skips[at] * LATEX_MILLI : skip;
    }
    skip = (s_lay.scope.baseline_size == size) ? lay_len(LEN_BASELINESKIP) : skip;
    // a baselineskip is a few dozen points, and a stretch a few thousandths, far inside a long long
    return (int)(((long long)skip * (long long)s_lay.scope.stretch) / 1000LL);
}

// `thousandths` of an em of the body, in the layout's unit
static int em(int thousandths)
{
    return thousandths * (int)s_sizes[LAY_NORMAL];
}

// space put above what comes next
static void vskip(int milli)
{
    s_lay.pending += milli;
}

static void page_next(void);

// the top of the page `page` in the column of pages, a gap above each
static int page_top_of(unsigned int page)
{
    return LAY_PAGE_GAP + ((int)page * (s_lay.paper_height + LAY_PAGE_GAP));
}

// the foot of the text block on the page now, above the room that its footnotes take
static int text_foot(void)
{
    return s_lay.page_top + s_lay.text_top + s_lay.text_height - s_lay.notes_room;
}

// The page broken where what comes next would reach `bottom` past the text block's foot. A page with nothing on it
// yet takes it all. The space that waits above it goes, as TeX discards glue at a break
static void page_fit(int bottom)
{
    if (!s_lay.page_fresh && !s_lay.no_pages && (bottom > text_foot()))
    {
        page_next();
    }
}

// The baseline of the first box of a fresh page, `height` above it. It is \topskip below the text block's top, or the
// box's height where that is more. The space that waited goes
static int page_first(int height)
{
    const int topskip = lay_len(LEN_TOPSKIP);
    s_lay.pending = 0;
    s_lay.page_fresh = 0;
    return s_lay.pen + ((height > topskip) ? height : topskip);
}

// a line `height` above and `depth` below its baseline put under the last, as TeX puts interline glue: its baseline
static int vertical_line(int height, int depth)
{
    int baseline = 0;
    if (s_lay.depth == LAY_IGNORE)
    {
        baseline = s_lay.pen + s_lay.pending + height;
    }
    else
    {
        int gap = baseline_skip() - s_lay.depth - height;
        gap = (gap < 0) ? lay_len(LEN_LINESKIP) : gap;
        baseline = s_lay.pen + s_lay.depth + s_lay.pending + gap + height;
    }
    page_fit(baseline + depth);
    baseline = s_lay.page_fresh && !s_lay.no_pages ? page_first(height) : baseline;
    s_lay.pen = baseline;
    s_lay.depth = depth;
    s_lay.pending = 0;
    return baseline;
}

// a box `height` above and `depth` below its baseline put right under the last, with no interline glue: its baseline
static int vertical_box(int height, int depth)
{
    const int bottom = (s_lay.depth == LAY_IGNORE) ? s_lay.pen : s_lay.pen + s_lay.depth;
    int baseline = bottom + s_lay.pending + height;
    page_fit(baseline + depth);
    baseline = s_lay.page_fresh && !s_lay.no_pages ? page_first(height) : baseline;
    s_lay.pen = baseline;
    s_lay.depth = depth;
    s_lay.pending = 0;
    return baseline;
}

// the bottom of what the vertical list holds
static int vertical_bottom(void)
{
    return (s_lay.depth == LAY_IGNORE) ? s_lay.pen : s_lay.pen + s_lay.depth;
}

// a rule `width` wide from `x`, `thickness` high, put right under the last
static void vertical_rule(int x, int width, int thickness, unsigned int line)
{
    page_fit(vertical_bottom() + s_lay.pending + thickness);
    if (s_lay.page_fresh && !s_lay.no_pages)
    {
        s_lay.pending = 0;
        s_lay.page_fresh = 0;
    }
    const int top = vertical_bottom() + s_lay.pending;
    if (!s_lay.quiet)
    {
        const int height = px(thickness);
        (void)item_put(&(CliPreviewItem){.type = CLI_PREVIEW_ITEM_RULE,
                                         .x = px(x),
                                         .y = px(top),
                                         .width = px(width),
                                         .height = (height > 0) ? height : 1,
                                         .role = CLI_PREVIEW_ROLE_TEXT,
                                         .stroke = CLI_PREVIEW_ROLE_NONE,
                                         .line = line});
    }
    s_lay.pen = top + thickness;
    s_lay.depth = LAY_IGNORE;
    s_lay.pending = 0;
}

// ---- the paragraph ----

// a paragraph opened at the place `at`, where none is open
static void para_open(unsigned int at)
{
    if (s_lay.para_open)
    {
        return;
    }
    s_lay.para_open = 1;
    s_lay.words = 0u;
    s_lay.word_open = 0;
    // TeX puts \parskip above each paragraph
    vskip(lay_len(LEN_PARSKIP));
    s_lay.para_indent = s_lay.no_indent ? 0 : lay_len(LEN_PARINDENT);
    s_lay.no_indent = 0;
    s_lay.para_line = line_at(at);
    s_lay.para_lines = 0;
    s_lay.sf = 1000;
}

// a word opened at the end of the paragraph, where none is open: the word
static LayWord *word_open(unsigned int at)
{
    para_open(at);
    if (!s_lay.word_open || (s_lay.words == 0u))
    {
        if (s_lay.words >= LAY_WORDS)
        {
            return NULL;
        }
        s_words[s_lay.words] = (LayWord){.first = g_cli_latex.placed_count};
        s_lay.words += 1u;
        s_lay.word_open = 1;
    }
    return &s_words[s_lay.words - 1u];
}

// the preview's face of the layout's face `face`
static unsigned int preview_face(unsigned int face)
{
    return (face == LATEX_FACE_CODE) ? CLI_PREVIEW_FACE_CODE
                                     : ((face == LATEX_FACE_SANS) ? CLI_PREVIEW_FACE_SANS : CLI_PREVIEW_FACE_MATH);
}

// The advance of the character `code` at an em of `size` in the layout's face `face` with the flags `flags`. The unit
// is thousandths of the em's unit. The font file that the window draws the face with gives it. Where the system holds
// no such file, preview_markdown.c's advance_of gives the shape. A code character takes the code face's, and a
// character past ASCII takes a wide character's. A bold one is wider and an italic one narrower
static int text_advance(unsigned int code, unsigned int size, unsigned int face, unsigned int flags)
{
    int advance = 0;
    if (latex_file_advance(latex_file_of(preview_face(face), flags), code, size, &advance))
    {
        return advance;
    }
    if ((face == LATEX_FACE_CODE) || (code >= 0x80u))
    {
        return (int)(CLI_PREVIEW_CODE_ADVANCE * size);
    }
    if (code < 32u)
    {
        return 0;
    }
    const unsigned int plain = g_cli_preview_advance[code - 32u];
    if ((flags & CLI_PREVIEW_BOLD) != 0u)
    {
        return (int)(((plain * 106u) / 100u) * size);
    }
    return (int)((((flags & CLI_PREVIEW_ITALIC) != 0u) ? (plain * 98u) / 100u : plain) * size);
}

// the width of a cell of the code face at an em of `size`, in thousandths of the em's unit: its space's advance
static int code_cell(unsigned int size)
{
    return text_advance(' ', size, LATEX_FACE_CODE, 0u);
}
static unsigned int text_face(const LayFont *font)
{
    return (font->family == LAY_MONO) ? LATEX_FACE_CODE : LATEX_FACE_SANS;
}

// the bold and italic flags of the type now
static unsigned int text_flags(const LayFont *font)
{
    const unsigned int bold = font->bold ? CLI_PREVIEW_BOLD : 0u;
    return (font->shape == LAY_ITALIC) ? (bold | CLI_PREVIEW_ITALIC) : bold;
}

// The glyph `code` at `size` pixels put at the end of the open word, `raise` above its baseline. The face is `face`,
// LATEX_FACE_MATH for the math face, with the flags `flags`
static void glyph_face_put(unsigned int code, unsigned int size, int raise, unsigned int at, unsigned int face,
                           unsigned int flags)
{
    if (s_lay.quiet)
    {
        return;
    }
    LayWord *const word = word_open(at);
    if (word == NULL)
    {
        return;
    }
    // a character past ASCII that the text face lacks and the math face holds goes in the math face
    int held = 0;
    const unsigned int file = latex_file_of(preview_face(face), flags);
    if ((face != LATEX_FACE_MATH) && (code >= 0x80u) && !latex_file_advance(file, code, size, &held) &&
        (latex_metric(code) != NULL))
    {
        face = LATEX_FACE_MATH;
        flags = 0u;
    }
    const int advance = (face == LATEX_FACE_MATH) ? latex_advance(code, size) : text_advance(code, size, face, flags);
    const LayFont *const font = &s_lay.scope.font;
    if (!latex_placed_put(&(LatexPlaced){.code = code,
                                         .size = size,
                                         .x = word->width,
                                         .y = raise,
                                         .width = advance,
                                         .role = font->role,
                                         .link = font->link,
                                         .link_length = font->link_length,
                                         .face = face,
                                         .flags = flags}))
    {
        return;
    }
    word->count = g_cli_latex.placed_count - word->first;
    word->width += advance;
    // a text face's ink comes from its own font, and the math face's from its metrics
    const CliLatexMetric *const metric = latex_metric(code);
    int ink_top = ((metric != NULL) ? metric->top : 700) * (int)size;
    int ink_foot = ((metric != NULL) ? metric->foot : 0) * (int)size;
    if ((face != LATEX_FACE_MATH) && (latex_file_font(file) != NULL))
    {
        latex_file_ink(file, code, size, &ink_top, &ink_foot);
    }
    const int top = ink_top + raise;
    const int foot = -(ink_foot + raise);
    word->height = (top > word->height) ? top : word->height;
    word->depth = (foot > word->depth) ? foot : word->depth;
}

// the glyph `code` of the math face at `size` pixels put at the end of the open word, `raise` above its baseline
static void glyph_put(unsigned int code, unsigned int size, int raise, unsigned int at)
{
    glyph_face_put(code, size, raise, at, LATEX_FACE_MATH, 0u);
}

// the character `code` at `size` pixels put at the end of the open word in the window's face of the type now
static void text_glyph_put(unsigned int code, unsigned int size, int raise, unsigned int at)
{
    const LayFont *const font = &s_lay.scope.font;
    glyph_face_put(code, size, raise, at, text_face(font), text_flags(font));
}

// the space factor of the character `code`, as TeX's plain format sets it: 0 for one that leaves it as it is
static int space_factor(unsigned int code)
{
    if ((code >= 'A') && (code <= 'Z'))
    {
        return 999;
    }
    switch (code)
    {
    case '.':
    case '?':
    case '!':
        return 3000;
    case ':':
        return 2000;
    case ';':
        return 1500;
    case ',':
        return 1250;
    case ')':
    case ']':
    case '\'':
    case 0x2019u:
    case 0x201Du:
        return 0;
    default:
        return 1000;
    }
}

// the character `code` of the text put in the window's face of the type now. A small letter of small capitals goes as a
// capital at four fifths of the size
static void text_char(unsigned int code, unsigned int at)
{
    const LayFont *const font = &s_lay.scope.font;
    unsigned int size = font->size;
    unsigned int shown = code;
    if ((font->shape == LAY_CAPS) && (code >= 'a') && (code <= 'z'))
    {
        shown = code - 32u;
        size = (size * 4u + 2u) / 5u;
    }
    text_glyph_put(shown, size, font->raise, at);
    const int factor = space_factor(code);
    if (factor != 0)
    {
        s_lay.sf = ((factor > 1000) && (s_lay.sf < 1000)) ? 1000 : factor;
    }
}

// `length` ASCII bytes of `bytes` put in the type now
static void text_string(const char *bytes, unsigned int length, unsigned int at)
{
    for (unsigned int place = 0u; place < length; place += 1u)
    {
        text_char((unsigned char)bytes[place], at);
    }
}

// the glue after the last word set to `glue` with its stretch and shrink, added to what it holds. A word with no glyph
// opens where the paragraph has none
static void glue_put(int glue, int stretch, int shrink, int fill, int keep, unsigned int at)
{
    if (s_lay.quiet)
    {
        return;
    }
    if (s_lay.words == 0u)
    {
        if (word_open(at) == NULL)
        {
            return;
        }
    }
    LayWord *const word = &s_words[s_lay.words - 1u];
    word->glue += glue;
    word->stretch += stretch;
    word->shrink += shrink;
    word->fill += fill;
    word->keep = word->keep || keep;
    word->glued = 1;
    s_lay.word_open = 0;
}

// an interword space after the last word, sized by the space factor, none where the last word has glue already. In
// a scope that holds words together it is a space glyph inside the word
static void text_space(unsigned int at)
{
    if (!s_lay.para_open || (s_lay.words == 0u) || s_lay.quiet)
    {
        return;
    }
    const LayFont *const font = &s_lay.scope.font;
    if (s_lay.scope.keep)
    {
        text_glyph_put(' ', font->size, font->raise, at);
        return;
    }
    if (s_words[s_lay.words - 1u].glued && !s_lay.word_open)
    {
        return;
    }
    const int size = (int)font->size;
    if (font->family == LAY_MONO)
    {
        glue_put(code_cell((unsigned int)size), 0, 0, 0, 0, at);
        return;
    }
    const int factor = s_lay.sf;
    const int extra = (factor >= 2000) ? LAY_EXTRA * size : 0;
    glue_put((LAY_SPACE * size) + extra, (LAY_STRETCH * size * factor) / 1000, (LAY_SHRINK * size * 1000) / factor, 0,
             0, at);
}

// the badness of a line `natural` wide in `width` with `stretch` and `shrink`, as TeX counts it. LAY_INFINITE where
// it cannot shrink so far
static long long badness(long long natural, long long width, long long stretch, long long shrink)
{
    if (natural == width)
    {
        return 0;
    }
    if (natural < width)
    {
        if (stretch <= 0)
        {
            return 10000;
        }
        const long long ratio = ((width - natural) * 1000LL) / stretch;
        return (ratio >= 4642LL) ? 10000 : (100LL * ratio * ratio * ratio) / 1000000000LL;
    }
    if ((shrink <= 0) || ((natural - width) > shrink))
    {
        return LAY_INFINITE;
    }
    const long long ratio = ((natural - width) * 1000LL) / shrink;
    return (100LL * ratio * ratio * ratio) / 1000000000LL;
}

// the label of a list's item set at the baseline `baseline`, right flush to the label's right, where one waits
static void label_emit(int baseline)
{
    if (!s_lay.label_pending)
    {
        return;
    }
    s_lay.label_pending = 0;
    const unsigned int first = g_cli_latex.placed_count;
    for (unsigned int at = 0u; at < s_lay.label_count; at += 1u)
    {
        (void)latex_placed_put(&s_lay.label[at]);
    }
    const unsigned int count = g_cli_latex.placed_count - first;
    glyphs_emit(first, count, s_lay.label_right - s_lay.label_width, baseline, s_lay.para_line);
    g_cli_latex.placed_count = first;
}

static void notes_due(unsigned int from, unsigned int to);
static void notes_flush(int all);

// the words from `from` to before `to` set as one line of the open paragraph. The call justifies the line where
// `justify`, takes it as the paragraph's first when `first`, and sets it out by `align`
static void line_set(unsigned int from, unsigned int to, int first, int justify, unsigned int align)
{
    const int indent = first ? s_lay.para_indent : 0;
    const int width = s_lay.scope.width - indent;
    long long natural = 0;
    long long stretch = 0;
    long long shrink = 0;
    int fills = 0;
    int height = 0;
    int depth = 0;
    for (unsigned int at = from; at < to; at += 1u)
    {
        const LayWord *const word = &s_words[at];
        natural += word->width;
        if (at + 1u < to)
        {
            natural += word->glue;
            stretch += word->stretch;
            shrink += word->shrink;
            fills += word->fill;
        }
        height = (word->height > height) ? word->height : height;
        depth = (word->depth > depth) ? word->depth : depth;
    }
    const long long extra = (long long)width - natural;
    int offset = 0;
    if ((fills == 0) && (!justify || (align != LAY_JUSTIFY)))
    {
        offset = (align == LAY_CENTER) ? (int)(extra / 2) : ((align == LAY_RIGHT) ? (int)extra : 0);
    }
    const int baseline = vertical_line(height, depth);
    const int top_px = px(baseline - height);
    // a footnote set at a page's foot makes no block, as its items follow the paragraph that ends that page
    if ((s_lay.para_lines == 0) && !s_lay.no_pages)
    {
        s_lay.para_block = block_put(s_lay.para_line, top_px, s_lay.para_heading);
        s_lay.para_top = top_px;
    }
    s_lay.para_lines += 1;
    notes_due(from, to);
    if (first)
    {
        label_emit(baseline);
    }
    long long x = (long long)s_lay.scope.left + indent + offset;
    for (unsigned int at = from; at < to; at += 1u)
    {
        const LayWord *const word = &s_words[at];
        glyphs_emit(word->first, word->count, (int)x, baseline, s_lay.para_line);
        x += word->width;
        if (at + 1u >= to)
        {
            break;
        }
        long long glue = word->glue;
        if ((fills > 0) && (extra > 0))
        {
            glue += (word->fill > 0) ? (extra * word->fill) / fills : 0;
        }
        else if (justify && (align == LAY_JUSTIFY) && (extra > 0) && (stretch > 0))
        {
            glue += (extra * word->stretch) / stretch;
        }
        else if ((align == LAY_JUSTIFY) && (extra < 0) && (shrink > 0))
        {
            const long long cut = (-extra < shrink) ? -extra : shrink;
            glue -= (cut * word->shrink) / shrink;
        }
        x += glue;
    }
}

// the open paragraph's words broken into lines and set. A justified paragraph breaks by the least demerits. Any other
// paragraph fills each line as far as it goes
static void para_end(void)
{
    if (!s_lay.para_open)
    {
        return;
    }
    s_lay.para_open = 0;
    s_lay.word_open = 0;
    const unsigned int count = s_lay.words;
    if ((count == 0u) || s_lay.capturing)
    {
        if (!s_lay.capturing)
        {
            g_cli_latex.placed_count = 0u;
            s_lay.words = 0u;
        }
        return;
    }
    unsigned int align = s_lay.para_ragged ? LAY_LEFT : s_lay.scope.align;
    if (s_lay.para_caption)
    {
        long long natural = 0;
        for (unsigned int at = 0u; at < count; at += 1u)
        {
            natural += s_words[at].width + ((at + 1u < count) ? s_words[at].glue : 0);
        }
        align = (natural <= s_lay.scope.width) ? LAY_CENTER : LAY_JUSTIFY;
    }
    // a ragged paragraph fills each line as far as it goes, as a margin of infinite stretch sets it
    for (unsigned int start = 0u; (align != LAY_JUSTIFY) && (start < count);)
    {
        const long long width = (long long)s_lay.scope.width - ((start == 0u) ? s_lay.para_indent : 0);
        long long natural = s_words[start].width;
        unsigned int end = start + 1u;
        while ((end < count) && !s_words[end - 1u].forced)
        {
            const long long longer = natural + s_words[end - 1u].glue + s_words[end].width;
            if ((longer > width) && !s_words[end - 1u].keep)
            {
                break;
            }
            natural = longer;
            end += 1u;
        }
        s_from[end] = start;
        start = end;
    }
    s_demerits[0] = 0;
    for (unsigned int end = 1u; (align == LAY_JUSTIFY) && (end <= count); end += 1u)
    {
        s_demerits[end] = LAY_INFINITE;
        s_from[end] = end - 1u;
        const int last_line = (end == count) || s_words[end - 1u].forced;
        if (!last_line && s_words[end - 1u].keep)
        {
            continue;
        }
        long long natural = 0;
        long long stretch = 0;
        long long shrink = 0;
        long long fills = 0;
        for (unsigned int start = end; start > 0u; start -= 1u)
        {
            const unsigned int at = start - 1u;
            const LayWord *const word = &s_words[at];
            if ((at + 1u < end) && word->forced)
            {
                break;
            }
            natural += word->width;
            if (at + 1u < end)
            {
                natural += word->glue;
                stretch += word->stretch;
                shrink += word->shrink;
                fills += word->fill;
            }
            const long long width = (long long)s_lay.scope.width - ((at == 0u) ? s_lay.para_indent : 0);
            const int single = at + 1u == end;
            if ((natural - shrink > width) && !single)
            {
                break;
            }
            if (s_demerits[at] == LAY_INFINITE)
            {
                continue;
            }
            long long bad = 0;
            if (align != LAY_JUSTIFY)
            {
                bad = (natural > width) ? (single ? 10000 : LAY_INFINITE) : 0;
            }
            else if (last_line || (fills > 0))
            {
                bad = (natural - shrink > width) ? (single ? 10000 : LAY_INFINITE) : 0;
            }
            else
            {
                bad = badness(natural, width, stretch, shrink);
                bad = ((bad == LAY_INFINITE) && single) ? 10000 : bad;
            }
            if (bad == LAY_INFINITE)
            {
                continue;
            }
            // A ragged line's demerits favor the fewest lines, as an infinitely stretched margin does. A break inside a
            // formula adds the square of its penalty, as TeX adds it
            const long long line = 10LL + bad;
            const long long penalty = last_line ? 0LL : (long long)s_words[end - 1u].penalty;
            const long long total = s_demerits[at] + (line * line) + (penalty * penalty);
            if (total < s_demerits[end])
            {
                s_demerits[end] = total;
                s_from[end] = at;
            }
        }
    }
    // the breaks read back from the end, then set from the start
    static unsigned int breaks[LAY_WORDS];
    unsigned int lines = 0u;
    for (unsigned int end = count; (end > 0u) && (lines < LAY_WORDS); end = s_from[end])
    {
        breaks[lines] = end;
        lines += 1u;
    }
    unsigned int start = 0u;
    for (unsigned int line = lines; line > 0u; line -= 1u)
    {
        const unsigned int end = breaks[line - 1u];
        const int last_line = (end == count) || s_words[end - 1u].forced;
        line_set(start, end, start == 0u, !last_line, align);
        start = end;
    }
    if ((s_lay.para_lines > 0) && !s_lay.no_pages)
    {
        item_height_put(s_lay.para_block, px(vertical_bottom()) - s_lay.para_top);
    }
    g_cli_latex.placed_count = 0u;
    s_lay.words = 0u;
    s_lay.para_heading = 0;
    s_lay.para_caption = 0;
    s_lay.para_ragged = 0;
    // the footnotes of each page that ended go to its foot, now that no paragraph holds the words
    notes_flush(0);
}

// a forced end of line after the last word
static void line_break(unsigned int at)
{
    if (!s_lay.para_open || s_lay.quiet)
    {
        return;
    }
    if (s_lay.words == 0u)
    {
        (void)word_open(at);
    }
    if (s_lay.words != 0u)
    {
        s_words[s_lay.words - 1u].forced = 1;
        s_lay.word_open = 0;
    }
}

// ---- the arguments of a command ----

// the argument at `at`, a group or one token: its range into `range_out`, and the place past it
static unsigned int arg_read(unsigned int at, unsigned int to, unsigned int range_out[2])
{
    const char *const text = g_cli_latex.text;
    const unsigned int open = latex_blank_end(at, to);
    if (open >= to)
    {
        range_out[0] = to;
        range_out[1] = to;
        return to;
    }
    if (text[open] == '{')
    {
        const unsigned int close = latex_group_end(open, to);
        range_out[0] = open + 1u;
        range_out[1] = close;
        return (close < to) ? close + 1u : to;
    }
    if (text[open] == '\\')
    {
        range_out[0] = open;
        range_out[1] = latex_name_end(open + 1u, to);
        return range_out[1];
    }
    unsigned long long bytes = 1ULL;
    (void)EMBED_CALL(utf8_at.character, Utf8AtCfg, .text = text, .at = open, .size = to, .length = &bytes);
    range_out[0] = open;
    // a character is at max four bytes
    range_out[1] = open + (unsigned int)bytes;
    return range_out[1];
}

// the option in brackets at `at`: its range into `range_out`, empty where none is, and the place past it
static unsigned int option_read(unsigned int at, unsigned int to, unsigned int range_out[2])
{
    const unsigned int open = latex_blank_end(at, to);
    if ((open >= to) || (g_cli_latex.text[open] != '['))
    {
        range_out[0] = at;
        range_out[1] = at;
        return at;
    }
    const unsigned int close = latex_bracket_end(open, to);
    range_out[0] = open + 1u;
    range_out[1] = close;
    return (close < to) ? close + 1u : to;
}

// whether the range from `from` to before `to` is the ASCII name `name`
static int range_named(unsigned int from, unsigned int to, const char *name)
{
    const unsigned int length = (unsigned int)cellul.len(&(CatenaFinitaCfg){.src = name, .cap = LATEX_NAME});
    return ((to - from) == length) &&
           (memor.cmp(&(MemoriaCfg){.src = g_cli_latex.text + from, .other = name, .bytes = length}) == 0);
}

// the row named from `from` to before `to` in a table of rows sorted by a name that each row starts with. The return is
// its place, or `count` where none is
static unsigned int named_found(const void *rows, unsigned int count, unsigned int size, unsigned int from,
                                unsigned int to)
{
    const unsigned int length = to - from;
    const char *const name = g_cli_latex.text + from;
    unsigned int low = 0u;
    unsigned int high = count;
    while (low < high)
    {
        const unsigned int middle = low + ((high - low) / 2u);
        // each row starts with a pointer to its name
        const char *const own = *(const char *const *)(const void *)((const unsigned char *)rows + (middle * size));
        const unsigned int own_length = (unsigned int)cellul.len(&(CatenaFinitaCfg){.src = own, .cap = LATEX_NAME});
        const unsigned int shorter = (own_length < length) ? own_length : length;
        int order = memor.cmp(&(MemoriaCfg){.src = own, .other = name, .bytes = shorter});
        order = (order != 0) ? order : ((own_length < length) ? -1 : ((own_length > length) ? 1 : 0));
        if (order == 0)
        {
            return middle;
        }
        if (order < 0)
        {
            low = middle + 1u;
        }
        else
        {
            high = middle;
        }
    }
    return count;
}

// the place of the \end of the environment named from `name` to before `name_end`, from `from` on. The search passes
// each one of the same name inside it. Its \end's place goes into `end_out`, and the call returns the place past it
static unsigned int env_end(unsigned int name, unsigned int name_end, unsigned int from, unsigned int to,
                            unsigned int *end_out)
{
    const char *const text = g_cli_latex.text;
    const unsigned int length = name_end - name;
    *end_out = to;
    if (length + 10u >= LATEX_NEEDLE - 8u)
    {
        return to;
    }
    char ending[LATEX_NEEDLE];
    char opening[LATEX_NEEDLE];
    memor.cpy(&(MemoriaCfg){.dst = ending, .src = "\\end{", .bytes = 5u});
    memor.cpy(&(MemoriaCfg){.dst = ending + 5u, .src = text + name, .bytes = length});
    ending[5u + length] = '}';
    ending[6u + length] = '\0';
    memor.cpy(&(MemoriaCfg){.dst = opening, .src = "\\begin{", .bytes = 7u});
    memor.cpy(&(MemoriaCfg){.dst = opening + 7u, .src = text + name, .bytes = length});
    opening[7u + length] = '}';
    opening[8u + length] = '\0';
    unsigned int search = from;
    int open = 1;
    while ((open > 0) && (search < to))
    {
        const char *const ended = cellul.find(&(CatenaFinitaCfg){.src = text + search,
                                                                 .cap = to - search,
                                                                 .other = ending,
                                                                 .other_cap = LATEX_NEEDLE - 8u,
                                                                 .other_len = 6u + length});
        if (ended == NULL)
        {
            return to;
        }
        // a place inside the text is far inside what a word holds
        const unsigned int ended_at = (unsigned int)(ended - text);
        const char *const begun = cellul.find(&(CatenaFinitaCfg){.src = text + search,
                                                                 .cap = ended_at - search,
                                                                 .other = opening,
                                                                 .other_cap = LATEX_NEEDLE - 8u,
                                                                 .other_len = 8u + length});
        if (begun != NULL)
        {
            open += 1;
            search = (unsigned int)(begun - text) + 8u + length;
            continue;
        }
        open -= 1;
        search = ended_at + 6u + length;
        if (open == 0)
        {
            *end_out = ended_at;
            return search;
        }
    }
    return to;
}

// the number of the length named from `from` to before `to`, LAY_LENGTHS where no length has the name
static unsigned int length_named(unsigned int from, unsigned int to)
{
    return named_found(s_length_names, LAY_LENGTHS, sizeof(s_length_names[0]), from, to);
}

// The length that the name from `from` to before `to` holds, in the layout's unit. That is one of the lengths, the
// measure now for \linewidth, or the text block's width for \columnwidth. 0 for a name that holds none
static int length_of_name(unsigned int from, unsigned int to)
{
    if (range_named(from, to, "linewidth"))
    {
        return s_lay.scope.width;
    }
    if (range_named(from, to, "columnwidth"))
    {
        return lay_len(LEN_TEXTWIDTH);
    }
    const unsigned int length = length_named(from, to);
    return (length < LAY_LENGTHS) ? lay_len(length) : 0;
}

// a length read from the range from `from` to before `to`, in the layout's unit. It is a number and a unit, or a share
// of a named length. The units are pt, bp, em, ex, cm, mm, in, pc, dd, cc and sp. The call returns 0 where none reads
static int length_read(unsigned int from, unsigned int to)
{
    const char *const text = g_cli_latex.text;
    const unsigned int at = latex_blank_end(from, to);
    int sign = 1;
    unsigned int walk_at = at;
    if ((walk_at < to) && (text[walk_at] == '-'))
    {
        sign = -1;
        walk_at += 1u;
    }
    unsigned long long whole_end = walk_at;
    const unsigned long long whole = EMBED_CALL(cli_text_at_size.number, CliTextAtSizeCfg, .text = text, .at = walk_at,
                                                .size = to, .end = &whole_end);
    // the thousandths of the number: its whole part and up to three digits after its point
    long long value = (long long)whole * 1000LL;
    unsigned int place = (unsigned int)whole_end;
    if ((place < to) && (text[place] == '.'))
    {
        long long scale = 100LL;
        place += 1u;
        while ((place < to) && (text[place] >= '0') && (text[place] <= '9'))
        {
            value += (long long)(text[place] - '0') * scale;
            scale /= 10LL;
            place += 1u;
        }
    }
    value = ((place == walk_at) || (place == walk_at + 1u && text[walk_at] == '.')) ? 1000LL : value;
    place = latex_blank_end(place, to);
    const unsigned int unit_end =
        (place < to) && (text[place] == '\\') ? latex_name_end(place + 1u, to) : place + ((place + 2u <= to) ? 2u : 0u);
    long long milli = 0;
    if ((place < to) && (text[place] == '\\'))
    {
        milli = (value * (long long)length_of_name(place + 1u, unit_end)) / 1000LL;
    }
    else if (range_named(place, unit_end, "pt"))
    {
        milli = (value * (long long)LATEX_BODY) / 10LL;
    }
    else if (range_named(place, unit_end, "bp"))
    {
        milli = (value * (long long)LATEX_BODY * 7227LL) / 72000LL;
    }
    else if (range_named(place, unit_end, "pc"))
    {
        milli = (value * (long long)LATEX_BODY * 12LL) / 10LL;
    }
    else if (range_named(place, unit_end, "dd"))
    {
        milli = (value * (long long)LATEX_BODY * 1238LL) / 11570LL;
    }
    else if (range_named(place, unit_end, "cc"))
    {
        milli = (value * (long long)LATEX_BODY * 14856LL) / 11570LL;
    }
    else if (range_named(place, unit_end, "sp"))
    {
        milli = (value * (long long)LATEX_BODY) / 655360LL;
    }
    else if (range_named(place, unit_end, "em"))
    {
        milli = value * (long long)s_lay.scope.font.size;
    }
    else if (range_named(place, unit_end, "ex"))
    {
        milli = (value * (long long)s_lay.scope.font.size * 43LL) / 100LL;
    }
    else if (range_named(place, unit_end, "cm"))
    {
        milli = (value * (long long)LATEX_BODY * 2845LL) / 1000LL;
    }
    else if (range_named(place, unit_end, "mm"))
    {
        milli = (value * (long long)LATEX_BODY * 2845LL) / 10000LL;
    }
    else if (range_named(place, unit_end, "in"))
    {
        milli = (value * (long long)LATEX_BODY * 7227LL) / 1000LL;
    }
    // a length on the page is far inside what an int holds in the layout's unit
    return sign * (int)milli;
}

// A number read from `text` between `from` and `to`, in thousandths. It reads the whole part and up to three digits
// after its point. 0 where no number reads
static int thousandths_of(const char *text, unsigned int from, unsigned int to)
{
    const unsigned long long at = EMBED_CALL(cli_text_at_size_classes.end_any, CliTextAtSizeClassesCfg, .text = text,
                                             .at = from, .size = to, .set = " \t\r\n");
    unsigned long long whole_end = at;
    const unsigned long long whole =
        EMBED_CALL(cli_text_at_size.number, CliTextAtSizeCfg, .text = text, .at = at, .size = to, .end = &whole_end);
    // a stretch or a scale is a few thousand, far inside an int
    int value = (int)whole * 1000;
    if ((whole_end < to) && (text[whole_end] == '.'))
    {
        // the first three digits after the point, each a tenth of the last
        static const int s_places[3] = {100, 10, 1};
        unsigned long long place = whole_end + 1ULL;
        for (unsigned int digit = 0u; (digit < 3u) && (place < to) && (text[place] >= '0') && (text[place] <= '9');
             digit += 1u)
        {
            value += (text[place] - '0') * s_places[digit];
            place += 1ULL;
        }
    }
    return value;
}

// a number of the text read from `from` to before `to`, in thousandths
static int thousandths_read(unsigned int from, unsigned int to)
{
    return thousandths_of(g_cli_latex.text, from, to);
}

// One option of a list of options from `at` to before `to`, split at a comma outside braces. Its key's range goes into
// `key`, and its value's range after an equals sign into `value`, empty where it has none. A value in braces loses
// them. The call returns the place past the comma
static unsigned int option_next(unsigned int at, unsigned int to, unsigned int key[2], unsigned int value[2])
{
    const char *const text = g_cli_latex.text;
    const unsigned int start = latex_blank_end(at, to);
    unsigned int end = start;
    unsigned int equals = LATEX_NONE;
    while (end < to)
    {
        end = (unsigned int)EMBED_CALL(cli_text_at_size_classes.to_any, CliTextAtSizeClassesCfg, .text = text,
                                       .at = end, .size = to, .set = ",={");
        if ((end >= to) || (text[end] == ','))
        {
            break;
        }
        if (text[end] == '{')
        {
            const unsigned int close = latex_group_end(end, to);
            end = (close < to) ? close + 1u : to;
            continue;
        }
        equals = (equals == LATEX_NONE) ? end : equals;
        end += 1u;
    }
    const unsigned int key_end = (equals != LATEX_NONE) ? equals : end;
    const unsigned int key_trimmed = (unsigned int)EMBED_CALL(cli_text_at_size_classes.back_end,
                                                              CliTextAtSizeClassesCfg, .text = text, .at = key_end,
                                                              .size = to, .set = " \t\r\n");
    key[0] = start;
    key[1] = (key_trimmed > start) ? key_trimmed : start;
    value[0] = end;
    value[1] = end;
    if (equals != LATEX_NONE)
    {
        unsigned int value_start = latex_blank_end(equals + 1u, end);
        unsigned int value_end = (unsigned int)EMBED_CALL(cli_text_at_size_classes.back_end, CliTextAtSizeClassesCfg,
                                                          .text = text, .at = end, .size = to, .set = " \t\r\n");
        value_end = (value_end > value_start) ? value_end : value_start;
        if ((value_start < value_end) && (text[value_start] == '{') && (text[value_end - 1u] == '}'))
        {
            value_start += 1u;
            value_end -= 1u;
        }
        value[0] = value_start;
        value[1] = value_end;
    }
    return (end < to) ? end + 1u : to;
}

// the class's lengths for its size option `size`, 0 for 10pt, 1 for 11pt and 2 for 12pt, as its .clo file sets them
static void class_lengths(unsigned int size)
{
    const LayClass *const class_of = &s_classes[(size < 3u) ? size : 0u];
    int *const len = s_lay.scope.len;
    s_lay.class_of = class_of;
    s_sizes = class_of->sizes;
    // a length of the class table is in hundredths of a point, a hundredth of the layout's point
    len[LEN_PARINDENT] = class_of->parindent * (LAY_PT / 100);
    len[LEN_TEXTWIDTH] = class_of->textwidth * (LAY_PT / 100);
    len[LEN_TOPSKIP] = class_of->topskip * (LAY_PT / 100);
    len[LEN_ABOVEDISPLAYSKIP] = class_of->display * (LAY_PT / 100);
    len[LEN_BELOWDISPLAYSKIP] = class_of->display * (LAY_PT / 100);
    len[LEN_FOOTNOTESEP] = class_of->footnotesep * (LAY_PT / 100);
    len[LEN_TOPSEP] = class_of->topsep * (LAY_PT / 100);
    len[LEN_ITEMSEP] = class_of->itemsep * (LAY_PT / 100);
    len[LEN_PARSEP] = class_of->parsep * (LAY_PT / 100);
    len[LEN_BASELINESKIP] = (int)class_of->skips[LAY_NORMAL] * LATEX_MILLI;
    len[LEN_PARSKIP] = 0;
    len[LEN_LINESKIP] = LAY_PT;
    len[LEN_HEADHEIGHT] = 12 * LAY_PT;
    len[LEN_HEADSEP] = 25 * LAY_PT;
    len[LEN_FOOTSKIP] = 30 * LAY_PT;
    len[LEN_LABELSEP] = 500 * (int)class_of->sizes[LAY_NORMAL];
    len[LEN_TABCOLSEP] = 6 * LAY_PT;
    len[LEN_ARRAYCOLSEP] = 5 * LAY_PT;
    len[LEN_ARRAYRULEWIDTH] = 4 * (LAY_PT / 10);
    len[LEN_FBOXSEP] = 3 * LAY_PT;
    len[LEN_FBOXRULE] = 4 * (LAY_PT / 10);
    len[LEN_INTEXTSEP] = 12 * LAY_PT;
    len[LEN_TEXTFLOATSEP] = 20 * LAY_PT;
    len[LEN_SMALLSKIPAMOUNT] = 3 * LAY_PT;
    len[LEN_MEDSKIPAMOUNT] = 6 * LAY_PT;
    len[LEN_BIGSKIPAMOUNT] = 12 * LAY_PT;
    len[LEN_JOT] = 3 * LAY_PT;
    len[LEN_UNITLENGTH] = LAY_PT;
    len[LEN_COLUMNSEP] = 10 * LAY_PT;
    len[LEN_MARGINPARSEP] = ((size == 0u) ? 11 : 10) * LAY_PT;
    len[LEN_HOFFSET] = 0;
    len[LEN_VOFFSET] = 0;
    // the class sets its \normalsize
    s_lay.scope.font.size = class_of->sizes[LAY_NORMAL];
    s_lay.scope.baseline_size = class_of->sizes[LAY_NORMAL];
}

// a length truncated to whole points, as LaTeX's \@settopoint truncates it
static int whole_points(int length)
{
    return (length / LAY_PT) * LAY_PT;
}

// The text block of the class on the paper now, as article.cls sets it for one side. It holds the measure, the height
// in whole baselines and the topskip. The margins center the block across and set it down the page
static void class_page(void)
{
    int *const len = s_lay.scope.len;
    const int widest = s_lay.class_of->textwidth * (LAY_PT / 100);
    const int room = len[LEN_PAPERWIDTH] - (2 * LAY_INCH);
    len[LEN_TEXTWIDTH] = whole_points((room > widest) ? widest : room);
    const int skip = (int)s_lay.class_of->skips[LAY_NORMAL] * LATEX_MILLI;
    const int tall = len[LEN_PAPERHEIGHT] - (2 * LAY_INCH) - ((3 * LAY_INCH) / 2);
    len[LEN_TEXTHEIGHT] = ((tall > 0) ? (tall / skip) * skip : skip) + len[LEN_TOPSKIP];
    const int across = len[LEN_PAPERWIDTH] - len[LEN_TEXTWIDTH];
    len[LEN_ODDSIDEMARGIN] = whole_points((across / 2) - LAY_INCH);
    len[LEN_EVENSIDEMARGIN] = whole_points(len[LEN_PAPERWIDTH] - (2 * LAY_INCH) - len[LEN_TEXTWIDTH] -
                                           len[LEN_ODDSIDEMARGIN]);
    const int margin = (across / 2) - len[LEN_MARGINPARSEP] - ((8 * LAY_INCH) / 10);
    len[LEN_MARGINPARWIDTH] = whole_points((margin < 2 * LAY_INCH) ? margin : 2 * LAY_INCH);
    int top = len[LEN_PAPERHEIGHT] - (2 * LAY_INCH) - len[LEN_HEADHEIGHT] - len[LEN_HEADSEP] - len[LEN_TEXTHEIGHT] -
              len[LEN_FOOTSKIP];
    top -= top / 2;
    len[LEN_TOPMARGIN] = whole_points(top);
}

// The paper named by the option from `from` to before `to`, its width and height set: 1 where the name is a paper
static int paper_named(unsigned int from, unsigned int to)
{
    // each paper's width and height in tenths of a millimetre
    static const struct
    {
        const char *name;
        int width;
        int height;
    } s_papers[6] = {{"a4paper", 2100, 2970},       {"a5paper", 1480, 2100},   {"b5paper", 1760, 2500},
                     {"executivepaper", 1842, 2667}, {"legalpaper", 2159, 3556}, {"letterpaper", 2159, 2794}};
    for (unsigned int at = 0u; at < 6u; at += 1u)
    {
        if (range_named(from, to, s_papers[at].name))
        {
            // a tenth of a millimetre is a 254th of an inch
            s_lay.scope.len[LEN_PAPERWIDTH] = (int)(((long long)s_papers[at].width * LAY_INCH) / 254LL);
            s_lay.scope.len[LEN_PAPERHEIGHT] = (int)(((long long)s_papers[at].height * LAY_INCH) / 254LL);
            return 1;
        }
    }
    return 0;
}

// the paper turned on its side
static void paper_turned(void)
{
    const int width = s_lay.scope.len[LEN_PAPERWIDTH];
    s_lay.scope.len[LEN_PAPERWIDTH] = s_lay.scope.len[LEN_PAPERHEIGHT];
    s_lay.scope.len[LEN_PAPERHEIGHT] = width;
}

// The options of \documentclass from `from` to before `to` read. First the size option and the paper, then the class's
// lengths and its text block for them
static void class_read(unsigned int from, unsigned int to)
{
    unsigned int size = 0u;
    int turned = 0;
    for (unsigned int at = from; at < to;)
    {
        unsigned int key[2];
        unsigned int value[2];
        at = option_next(at, to, key, value);
        size = range_named(key[0], key[1], "11pt") ? 1u : (range_named(key[0], key[1], "12pt") ? 2u : size);
        size = range_named(key[0], key[1], "10pt") ? 0u : size;
        (void)paper_named(key[0], key[1]);
        turned = turned || range_named(key[0], key[1], "landscape");
    }
    if (turned)
    {
        paper_turned();
    }
    class_lengths(size);
    class_page();
}

// the baselines stretched by `thousandths`, as \linespread and the setspace package set them
static void stretch_set(int thousandths)
{
    s_lay.scope.stretch = (thousandths > 0) ? thousandths : 1000;
}

// the setspace package's options from `from` to before `to`: single, one and a half, or double spacing
static void spacing_read(unsigned int from, unsigned int to)
{
    for (unsigned int at = from; at < to;)
    {
        unsigned int key[2];
        unsigned int value[2];
        at = option_next(at, to, key, value);
        if (range_named(key[0], key[1], "singlespacing"))
        {
            stretch_set(1000);
        }
        else if (range_named(key[0], key[1], "onehalfspacing"))
        {
            stretch_set(s_lay.class_of->onehalf);
        }
        else if (range_named(key[0], key[1], "doublespacing"))
        {
            stretch_set(s_lay.class_of->doubled);
        }
    }
}

// the length `length` set to `value`. A baselineskip set holds for the type's size now
static void length_set(unsigned int length, int value)
{
    s_lay.scope.len[length] = value;
    s_lay.scope.baseline_size = (length == LEN_BASELINESKIP) ? s_lay.scope.font.size : s_lay.scope.baseline_size;
}

// The place past the length that the text writes from `at`. The length is a sign and a number, then a unit of two
// letters or a length's name. Its stretch after "plus" and its shrink after "minus" go with it
static unsigned int length_end(unsigned int at, unsigned int to)
{
    const char *const text = g_cli_latex.text;
    unsigned int place = (unsigned int)EMBED_CALL(cli_text_at_size_classes.end_any, CliTextAtSizeClassesCfg,
                                                  .text = text, .at = at, .size = to, .set = "+-.0123456789 \t");
    if ((place < to) && (text[place] == '\\'))
    {
        place = latex_name_end(place + 1u, to);
    }
    else
    {
        place = (unsigned int)EMBED_CALL(cli_text_at_size_classes.end_class, CliTextAtSizeClassesCfg, .text = text,
                                         .at = place, .size = (place + 2u < to) ? place + 2u : to,
                                         .classes = CLI_TEXT_LOWER, .set = "");
        // the infinite units fil, fill and filll take their added letters
        place = (unsigned int)EMBED_CALL(cli_text_at_size_classes.end_any, CliTextAtSizeClassesCfg, .text = text,
                                         .at = place, .size = to, .set = "l");
    }
    const unsigned int next = latex_blank_end(place, to);
    if ((next + 4u <= to) && range_named(next, next + 4u, "plus"))
    {
        return length_end(next + 4u, to);
    }
    if ((next + 5u <= to) && range_named(next, next + 5u, "minus"))
    {
        return length_end(next + 5u, to);
    }
    return place;
}

// The length `length` set as TeX assigns it, \parindent=0pt or \parindent 0pt, from `at`: the place past its value
static unsigned int length_assigned(unsigned int length, unsigned int at, unsigned int to)
{
    unsigned int start = latex_blank_end(at, to);
    start = ((start < to) && (g_cli_latex.text[start] == '=')) ? latex_blank_end(start + 1u, to) : start;
    const unsigned int end = length_end(start, to);
    length_set(length, length_read(start, end));
    return end;
}

// The geometry package's options from `from` to before `to` read into its state, and its papers set at once
static void geometry_read(unsigned int from, unsigned int to)
{
    LayGeometry *const geometry = &s_lay.geometry;
    geometry->loaded = 1;
    for (unsigned int at = from; at < to;)
    {
        unsigned int key[2];
        unsigned int value[2];
        at = option_next(at, to, key, value);
        if (paper_named(key[0], key[1]))
        {
            continue;
        }
        // a pair of values, as hmargin and papersize take them, split at its comma
        unsigned int first[2];
        unsigned int second[2];
        const unsigned int past = option_next(value[0], value[1], first, second);
        unsigned int other[2] = {past, value[1]};
        if (past >= value[1])
        {
            other[0] = first[0];
            other[1] = first[1];
        }
        const int length = length_read(value[0], value[1]);
        const int one = length_read(first[0], first[1]);
        const int two = length_read(other[0], other[1]);
        if (range_named(key[0], key[1], "landscape"))
        {
            paper_turned();
        }
        else if (range_named(key[0], key[1], "margin"))
        {
            geometry->left = geometry->right = geometry->top = geometry->bottom = length;
            geometry->has_left = geometry->has_right = geometry->has_top = geometry->has_bottom = 1;
        }
        else if (range_named(key[0], key[1], "hmargin"))
        {
            geometry->left = one;
            geometry->right = two;
            geometry->has_left = geometry->has_right = 1;
        }
        else if (range_named(key[0], key[1], "vmargin"))
        {
            geometry->top = one;
            geometry->bottom = two;
            geometry->has_top = geometry->has_bottom = 1;
        }
        else if (range_named(key[0], key[1], "left") || range_named(key[0], key[1], "lmargin") ||
                 range_named(key[0], key[1], "inner"))
        {
            geometry->left = length;
            geometry->has_left = 1;
        }
        else if (range_named(key[0], key[1], "right") || range_named(key[0], key[1], "rmargin") ||
                 range_named(key[0], key[1], "outer"))
        {
            geometry->right = length;
            geometry->has_right = 1;
        }
        else if (range_named(key[0], key[1], "top") || range_named(key[0], key[1], "tmargin"))
        {
            geometry->top = length;
            geometry->has_top = 1;
        }
        else if (range_named(key[0], key[1], "bottom") || range_named(key[0], key[1], "bmargin"))
        {
            geometry->bottom = length;
            geometry->has_bottom = 1;
        }
        else if (range_named(key[0], key[1], "textwidth") || range_named(key[0], key[1], "width"))
        {
            geometry->width = length;
            geometry->has_width = 1;
        }
        else if (range_named(key[0], key[1], "textheight") || range_named(key[0], key[1], "height"))
        {
            geometry->height = length;
            geometry->has_height = 1;
        }
        else if (range_named(key[0], key[1], "total") || range_named(key[0], key[1], "body"))
        {
            geometry->width = one;
            geometry->height = two;
            geometry->has_width = geometry->has_height = 1;
        }
        else if (range_named(key[0], key[1], "paperwidth"))
        {
            s_lay.scope.len[LEN_PAPERWIDTH] = length;
        }
        else if (range_named(key[0], key[1], "paperheight"))
        {
            s_lay.scope.len[LEN_PAPERHEIGHT] = length;
        }
        else if (range_named(key[0], key[1], "papersize"))
        {
            s_lay.scope.len[LEN_PAPERWIDTH] = one;
            s_lay.scope.len[LEN_PAPERHEIGHT] = two;
        }
        else if (range_named(key[0], key[1], "scale"))
        {
            geometry->hscale = thousandths_read(value[0], value[1]);
            geometry->vscale = geometry->hscale;
        }
        else if (range_named(key[0], key[1], "hscale"))
        {
            geometry->hscale = thousandths_read(value[0], value[1]);
        }
        else if (range_named(key[0], key[1], "vscale"))
        {
            geometry->vscale = thousandths_read(value[0], value[1]);
        }
        else if (range_named(key[0], key[1], "includehead"))
        {
            geometry->include_head = 1;
        }
        else if (range_named(key[0], key[1], "includefoot"))
        {
            geometry->include_foot = 1;
        }
        else if (range_named(key[0], key[1], "includeheadfoot") || range_named(key[0], key[1], "includeall"))
        {
            geometry->include_head = 1;
            geometry->include_foot = 1;
        }
        else
        {
            const unsigned int named = length_named(key[0], key[1]);
            if ((named == LEN_HEADHEIGHT) || (named == LEN_HEADSEP) || (named == LEN_FOOTSKIP) ||
                (named == LEN_MARGINPARWIDTH) || (named == LEN_MARGINPARSEP))
            {
                s_lay.scope.len[named] = length;
            }
        }
    }
}

// The geometry package's options laid on the paper, as it lays them where the document begins. A margin that it lacks
// comes from the other in its ratio, 1:1 across and 2:3 down. Where it lacks every one across or down, the block takes
// its scale of the paper: 0.7, or the scale that it gives. The margins share the rest in that ratio
static void geometry_apply(void)
{
    const LayGeometry *const geometry = &s_lay.geometry;
    int *const len = s_lay.scope.len;
    const int paper_width = len[LEN_PAPERWIDTH];
    const int paper_height = len[LEN_PAPERHEIGHT];
    const int hscale = (geometry->hscale > 0) ? geometry->hscale : 700;
    const int vscale = (geometry->vscale > 0) ? geometry->vscale : 700;
    int width = geometry->width;
    int left = geometry->left;
    if (!geometry->has_width)
    {
        width = (geometry->has_left && geometry->has_right) ? paper_width - geometry->left - geometry->right
                : geometry->has_left                        ? paper_width - (2 * geometry->left)
                : geometry->has_right                       ? paper_width - (2 * geometry->right)
                                     : (int)(((long long)paper_width * (long long)hscale) / 1000LL);
    }
    if (!geometry->has_left)
    {
        left = geometry->has_right ? paper_width - geometry->right - width : (paper_width - width) / 2;
    }
    int height = geometry->height;
    int top = geometry->top;
    if (!geometry->has_height)
    {
        height = (geometry->has_top && geometry->has_bottom) ? paper_height - geometry->top - geometry->bottom
                 : geometry->has_top    ? paper_height - geometry->top - ((geometry->top * 3) / 2)
                 : geometry->has_bottom ? paper_height - geometry->bottom - ((geometry->bottom * 2) / 3)
                                        : (int)(((long long)paper_height * (long long)vscale) / 1000LL);
    }
    if (!geometry->has_top)
    {
        top = geometry->has_bottom ? paper_height - geometry->bottom - height : ((paper_height - height) * 2) / 5;
    }
    // a head or a foot that counts in the block takes its height from the text's
    const int head = len[LEN_HEADHEIGHT] + len[LEN_HEADSEP];
    if (geometry->include_head)
    {
        top += head;
        height -= head;
    }
    height -= geometry->include_foot ? len[LEN_FOOTSKIP] : 0;
    len[LEN_TEXTWIDTH] = width;
    len[LEN_TEXTHEIGHT] = height;
    len[LEN_HOFFSET] = 0;
    len[LEN_VOFFSET] = 0;
    len[LEN_ODDSIDEMARGIN] = left - LAY_INCH;
    len[LEN_EVENSIDEMARGIN] = left - LAY_INCH;
    len[LEN_TOPMARGIN] = top - LAY_INCH - head;
}

// the text block on the page from the lengths: its left, its measure, its top and its height
static void block_set(void)
{
    const int *const len = s_lay.scope.len;
    s_lay.page_left = LAY_INCH + len[LEN_HOFFSET] + len[LEN_ODDSIDEMARGIN];
    s_lay.page_width = len[LEN_TEXTWIDTH];
    s_lay.text_top = LAY_INCH + len[LEN_VOFFSET] + len[LEN_TOPMARGIN] + len[LEN_HEADHEIGHT] + len[LEN_HEADSEP];
    s_lay.text_height = len[LEN_TEXTHEIGHT];
    s_lay.scope.left = s_lay.page_left;
    s_lay.scope.width = s_lay.page_width;
}

// The page that the document begins on, after its preamble. The call lays the geometry package's options on the paper
// and sets the baselines' stretch that \baselinestretch gives. Then the text block starts on the first page with
// nothing on it yet. The lengths of the block stay for \restoregeometry
static void page_begin(void)
{
    if (s_lay.geometry.loaded)
    {
        geometry_apply();
    }
    unsigned int stretch_length = 0u;
    const char *const stretch = latex_macro_body("baselinestretch", 15u, &stretch_length);
    if ((stretch != NULL) && (stretch_length != 0u))
    {
        stretch_set(thousandths_of(stretch, 0u, stretch_length));
    }
    const int *const len = s_lay.scope.len;
    s_lay.paper_width = len[LEN_PAPERWIDTH];
    s_lay.paper_height = len[LEN_PAPERHEIGHT];
    for (unsigned int at = 0u; at < LAY_BLOCK_LENGTHS; at += 1u)
    {
        s_lay.block_first[at] = len[s_block_lengths[at]];
    }
    block_set();
    s_lay.page = 0u;
    s_lay.page_top = page_top_of(0u);
    s_lay.pen = s_lay.page_top + s_lay.text_top;
    s_lay.depth = LAY_IGNORE;
    s_lay.pending = 0;
    s_lay.page_fresh = 1;
    s_lay.notes_room = 0;
    s_lay.this_page_numbered = s_lay.page_numbered;
}

// ---- the parts of the text that set out on their own ----

// the scope saved, as a group or an environment keeps it
static LayScope scope_saved(void)
{
    return s_lay.scope;
}

static void scope_restored(const LayScope *scope)
{
    s_lay.scope = *scope;
}

// the number of `count` written into `out` in the style `style`: 0 arabic, 1 small letters, 2 small roman, 3 capitals
static void number_written(unsigned int count, unsigned int style, char out[LATEX_NUMBER])
{
    char bytes[LATEX_NUMBER] = {0};
    unsigned int length = 0u;
    if ((style == 1u) || (style == 3u))
    {
        const char base = (style == 1u) ? 'a' : 'A';
        bytes[0] = (char)(base + (char)((count + 25u) % 26u));
        length = 1u;
    }
    else if (style == 2u)
    {
        static const char *const s_roman[10] = {"", "i", "ii", "iii", "iv", "v", "vi", "vii", "viii", "ix"};
        static const char *const s_tens[4] = {"", "x", "xx", "xxx"};
        const char *const tens = s_tens[(count / 10u) % 4u];
        const char *const ones = s_roman[count % 10u];
        const unsigned int tens_length = (unsigned int)cellul.len(&(CatenaFinitaCfg){.src = tens, .cap = 8u});
        const unsigned int ones_length = (unsigned int)cellul.len(&(CatenaFinitaCfg){.src = ones, .cap = 8u});
        memor.cpy(&(MemoriaCfg){.dst = bytes, .src = tens, .bytes = tens_length});
        memor.cpy(&(MemoriaCfg){.dst = bytes + tens_length, .src = ones, .bytes = ones_length});
        length = tens_length + ones_length;
    }
    else
    {
        char reversed[12];
        unsigned int digits = 0u;
        unsigned int rest = count;
        do
        {
            reversed[digits] = (char)('0' + (char)(rest % 10u));
            digits += 1u;
            rest /= 10u;
        } while ((rest != 0u) && (digits < 12u));
        for (unsigned int at = 0u; at < digits; at += 1u)
        {
            bytes[at] = reversed[digits - 1u - at];
        }
        length = digits;
    }
    bytes[length] = '\0';
    memor.cpy(&(MemoriaCfg){.dst = out, .src = bytes, .bytes = LATEX_NUMBER});
}

// the number that a \label takes now set to `bytes`
static void number_set(const char *bytes)
{
    char kept[LATEX_NUMBER] = {0};
    const unsigned int length = (unsigned int)cellul.len(&(CatenaFinitaCfg){.src = bytes, .cap = LATEX_NUMBER - 1u});
    memor.cpy(&(MemoriaCfg){.dst = kept, .src = bytes, .bytes = length});
    memor.cpy(&(MemoriaCfg){.dst = g_cli_latex.number, .src = kept, .bytes = LATEX_NUMBER});
}

// the bytes `tail` put after the bytes of `head`, both ended, into `out`, cut to its bound
static void number_joined(const char *head, const char *tail, char out[LATEX_NUMBER])
{
    char bytes[LATEX_NUMBER * 2u] = {0};
    const unsigned int head_length = (unsigned int)cellul.len(&(CatenaFinitaCfg){.src = head, .cap = LATEX_NUMBER});
    const unsigned int tail_length = (unsigned int)cellul.len(&(CatenaFinitaCfg){.src = tail, .cap = LATEX_NUMBER});
    memor.cpy(&(MemoriaCfg){.dst = bytes, .src = head, .bytes = head_length});
    memor.cpy(&(MemoriaCfg){.dst = bytes + head_length, .src = tail, .bytes = tail_length});
    bytes[LATEX_NUMBER - 1u] = '\0';
    memor.cpy(&(MemoriaCfg){.dst = out, .src = bytes, .bytes = LATEX_NUMBER});
}

// the number of the section now, as \thesection writes it
static void section_number(char out[LATEX_NUMBER])
{
    number_written(s_lay.section[1], s_lay.appendix ? 3u : 0u, out);
}

// the text of a heading of `level` set. First its number where it has one. Then its title from `from` to before `to`,
// or the ASCII title `literal` where that is not NULL
static void heading_set(unsigned int level, int numbered, unsigned int from, unsigned int to, const char *literal,
                        unsigned int at)
{
    para_end();
    char number[LATEX_NUMBER] = {0};
    if (numbered && (level <= 3u))
    {
        s_lay.section[level] += 1u;
        for (unsigned int deeper = level + 1u; deeper < 6u; deeper += 1u)
        {
            s_lay.section[deeper] = 0u;
        }
        section_number(number);
        for (unsigned int part = 2u; part <= level; part += 1u)
        {
            char tail[LATEX_NUMBER];
            char joined[LATEX_NUMBER];
            number_written(s_lay.section[part], 0u, tail);
            number_joined(number, ".", joined);
            number_joined(joined, tail, number);
        }
        number_set(number);
    }
    static const unsigned int s_heading_size[6] = {LAY_NORMAL, 6u, 5u, LAY_NORMAL, LAY_NORMAL, LAY_NORMAL};
    static const int s_before[6] = {0, 1500, 1400, 1400, 1400, 1400};
    static const int s_after[6] = {0, 1000, 650, 650, 0, 0};
    vskip(em(s_before[level]));
    const LayScope saved = scope_saved();
    s_lay.scope.font = (LayFont){.family = LAY_ROMAN,
                                 .bold = 1u,
                                 .shape = LAY_UPRIGHT,
                                 .size = s_sizes[s_heading_size[level]],
                                 .role = CLI_PREVIEW_ROLE_TEXT};
    s_lay.no_indent = 1;
    para_open(at);
    s_lay.para_heading = 1;
    s_lay.para_ragged = 1;
    const unsigned int length = (unsigned int)cellul.len(&(CatenaFinitaCfg){.src = number, .cap = LATEX_NUMBER});
    if (length != 0u)
    {
        text_string(number, length, at);
        glue_put(em(1000), 0, 0, 0, 1, at);
    }
    if (literal != NULL)
    {
        text_string(literal, (unsigned int)cellul.len(&(CatenaFinitaCfg){.src = literal, .cap = LATEX_NAME}), at);
    }
    else
    {
        walk(from, to, 1u);
    }
    if (level <= 3u)
    {
        para_end();
        scope_restored(&saved);
        vskip(em(s_after[level]));
        s_lay.no_indent = 1;
        return;
    }
    // a heading of a paragraph runs into the text after it
    glue_put(em(1000), 0, 0, 0, 0, at);
    scope_restored(&saved);
}

// a display of the formula from `from` to before `to`, read as `rows_kind` names. Each row takes a number where
// `numbered` and its row has no \nonumber or \notag
static void display_set(unsigned int from, unsigned int to, unsigned int rows_kind, int numbered, unsigned int at)
{
    if (s_lay.quiet)
    {
        return;
    }
    para_end();
    vskip(lay_len(LEN_ABOVEDISPLAYSKIP));
    g_cli_latex.placed_count = 0u;
    const unsigned int size = s_lay.scope.font.size;
    LatexBox box = {0, 0, 0};
    int baselines[LAY_ROWS];
    unsigned int rows = 1u;
    baselines[0] = 0;
    (void)latex_math_set(&(LatexMathCfg){.from = from,
                                         .to = to,
                                         .style = LATEX_DISPLAY,
                                         .size = size,
                                         .x = 0,
                                         .role = CLI_PREVIEW_ROLE_TEXT,
                                         .rows_kind = rows_kind,
                                         .box_out = &box,
                                         .baselines_out = baselines,
                                         .baselines_capacity = LAY_ROWS,
                                         .rows_out = &rows});
    const int x = s_lay.scope.left + ((box.width < s_lay.scope.width) ? (s_lay.scope.width - box.width) / 2 : 0);
    // the number of each row, right flush to the measure's right on the row's baseline
    unsigned int ranges[LAY_ROWS][2];
    const unsigned int row_count = (rows_kind == LATEX_ROWS_NONE) ? 1u : latex_rows(from, to, ranges, LAY_ROWS, 0);
    if (rows_kind == LATEX_ROWS_NONE)
    {
        ranges[0][0] = from;
        ranges[0][1] = to;
    }
    for (unsigned int row = 0u; (row < row_count) && (row < rows); row += 1u)
    {
        const unsigned int row_from = ranges[row][0];
        const unsigned int row_to = ranges[row][1];
        const char *const text = g_cli_latex.text;
        const int unnumbered =
            (cellul.find(&(CatenaFinitaCfg){
                 .src = text + row_from, .cap = row_to - row_from, .other = "\\nonumber", .other_cap = 9u}) != NULL) ||
            (cellul.find(&(CatenaFinitaCfg){
                 .src = text + row_from, .cap = row_to - row_from, .other = "\\notag", .other_cap = 6u}) != NULL);
        const char *const tagged = cellul.find(
            &(CatenaFinitaCfg){.src = text + row_from, .cap = row_to - row_from, .other = "\\tag{", .other_cap = 5u});
        char number[LATEX_NUMBER] = {0};
        if (tagged != NULL)
        {
            // a place inside the text is far inside what a word holds
            const unsigned int open = (unsigned int)(tagged - text) + 4u;
            const unsigned int close = latex_group_end(open, row_to);
            const unsigned int length = close - (open + 1u);
            if (length + 1u < LATEX_NUMBER)
            {
                memor.cpy(&(MemoriaCfg){.dst = number, .src = text + open + 1u, .bytes = length});
            }
        }
        else if (numbered && !unnumbered)
        {
            s_lay.equation += 1u;
            number_written(s_lay.equation, 0u, number);
        }
        const unsigned int length = (unsigned int)cellul.len(&(CatenaFinitaCfg){.src = number, .cap = LATEX_NUMBER});
        if (length == 0u)
        {
            continue;
        }
        number_set(number);
        const char *const labeled = cellul.find(
            &(CatenaFinitaCfg){.src = text + row_from, .cap = row_to - row_from, .other = "\\label{", .other_cap = 7u});
        if (labeled != NULL)
        {
            const unsigned int open = (unsigned int)(labeled - text) + 6u;
            const unsigned int close = latex_group_end(open, row_to);
            latex_label_put(text + open + 1u, close - (open + 1u));
        }
        // the number between its parentheses after the formula's glyphs, in the body's text face
        char shown[LATEX_NUMBER + 2u];
        shown[0] = '(';
        memor.cpy(&(MemoriaCfg){.dst = shown + 1u, .src = number, .bytes = length});
        shown[length + 1u] = ')';
        int width = 0;
        for (unsigned int place = 0u; place < length + 2u; place += 1u)
        {
            width += text_advance((unsigned char)shown[place], size, LATEX_FACE_SANS, 0u);
        }
        int pen = (s_lay.scope.left + s_lay.scope.width) - x - width;
        const int rise = baselines[row];
        for (unsigned int place = 0u; place < length + 2u; place += 1u)
        {
            const unsigned int code = (unsigned char)shown[place];
            const int advance = text_advance(code, size, LATEX_FACE_SANS, 0u);
            (void)latex_placed_put(&(LatexPlaced){.code = code,
                                                  .size = size,
                                                  .x = pen,
                                                  .y = rise,
                                                  .width = advance,
                                                  .role = CLI_PREVIEW_ROLE_TEXT,
                                                  .face = LATEX_FACE_SANS});
            pen += advance;
        }
    }
    const unsigned int line = line_at(at);
    const int baseline = vertical_line(box.height, box.depth);
    const int top = px(baseline - box.height);
    const unsigned int block = block_put(line, top, 0);
    glyphs_emit(0u, g_cli_latex.placed_count, x, baseline, line);
    item_height_put(block, px(baseline + box.depth) - top);
    g_cli_latex.placed_count = 0u;
    vskip(lay_len(LEN_BELOWDISPLAYSKIP));
    s_lay.no_indent = 1;
}

// the formula from `from` to before `to` set in the open word, in text style at the type's size
static void inline_math(unsigned int from, unsigned int to, unsigned int at)
{
    if (s_lay.quiet)
    {
        return;
    }
    LayWord *const word = word_open(at);
    if (word == NULL)
    {
        return;
    }
    LatexBox box = {0, 0, 0};
    static LatexBreak s_breaks[LAY_MATH_BREAKS];
    unsigned int breaks = 0u;
    const LayFont *const font = &s_lay.scope.font;
    const int start = word->width;
    (void)latex_math_set(&(LatexMathCfg){.from = from,
                                         .to = to,
                                         .style = LATEX_TEXT,
                                         .size = font->size,
                                         .x = start,
                                         .role = font->role,
                                         .rows_kind = LATEX_ROWS_NONE,
                                         .box_out = &box,
                                         .breaks_out = s_breaks,
                                         .breaks_capacity = s_lay.scope.keep ? 0u : LAY_MATH_BREAKS,
                                         .breaks_count_out = &breaks});
    const unsigned int end = g_cli_latex.placed_count;
    // The formula splits into a word at each place where a line may break. The space after the atom is the word's
    // glue, and a line that breaks there drops it. Each word after the first starts its glyphs at its own left
    LayWord *piece = word;
    int left = 0;
    unsigned int glyph = word->first;
    for (unsigned int at_break = 0u; (at_break < breaks) && (s_lay.words < LAY_WORDS); at_break += 1u)
    {
        const LatexBreak *const place = &s_breaks[at_break];
        while ((glyph < end) && (g_cli_latex.placed[glyph].x < place->next - left))
        {
            glyph += 1u;
        }
        const int gap = place->next - place->end;
        piece->count = glyph - piece->first;
        piece->width = place->end - left;
        piece->height = (box.height > piece->height) ? box.height : piece->height;
        piece->depth = (box.depth > piece->depth) ? box.depth : piece->depth;
        // a relation's thick space stretches to twice its width, and a binary atom's medium space by half and shrinks
        piece->glue = gap;
        piece->stretch = (place->penalty == 500) ? gap : gap / 2;
        piece->shrink = (place->penalty == 500) ? 0 : gap;
        piece->glued = 1;
        piece->penalty = place->penalty;
        s_words[s_lay.words] = (LayWord){.first = glyph};
        s_lay.words += 1u;
        piece = &s_words[s_lay.words - 1u];
        const int moved = place->next - left;
        for (unsigned int later = glyph; later < end; later += 1u)
        {
            g_cli_latex.placed[later].x -= moved;
        }
        left = place->next;
    }
    s_lay.word_open = 1;
    piece->count = end - piece->first;
    piece->width = (start + box.width) - left;
    piece->height = (box.height > piece->height) ? box.height : piece->height;
    piece->depth = (box.depth > piece->depth) ? box.depth : piece->depth;
    s_lay.sf = 1000;
}

// the words that a walk of `from` to before `to` sets, taken out of the paragraph as a label's glyphs in a row
static void label_captured(unsigned int from, unsigned int to)
{
    const unsigned int placed = g_cli_latex.placed_count;
    const unsigned int words = s_lay.words;
    const int was_open = s_lay.para_open;
    const int was_word = s_lay.word_open;
    s_lay.capturing = 1;
    s_lay.para_open = 1;
    s_lay.word_open = 0;
    walk(from, to, 1u);
    s_lay.capturing = 0;
    s_lay.label_count = 0u;
    int x = 0;
    for (unsigned int at = words; at < s_lay.words; at += 1u)
    {
        const LayWord *const word = &s_words[at];
        for (unsigned int glyph = 0u; (glyph < word->count) && (s_lay.label_count < LAY_LABEL); glyph += 1u)
        {
            LatexPlaced copied = g_cli_latex.placed[word->first + glyph];
            copied.x += x;
            s_lay.label[s_lay.label_count] = copied;
            s_lay.label_count += 1u;
        }
        x += word->width + ((at + 1u < s_lay.words) ? word->glue : 0);
    }
    s_lay.label_width = x;
    g_cli_latex.placed_count = placed;
    s_lay.words = words;
    s_lay.para_open = was_open;
    s_lay.word_open = was_word;
}

// the label `bytes` of `length` bytes taken as a label's glyphs, in the type now
static void label_string(const char *bytes, unsigned int length)
{
    s_lay.label_count = 0u;
    int x = 0;
    const LayFont *const font = &s_lay.scope.font;
    for (unsigned int at = 0u; (at < length) && (s_lay.label_count < LAY_LABEL); at += 1u)
    {
        const unsigned int code = (unsigned char)bytes[at];
        const unsigned int face = text_face(font);
        const unsigned int flags = text_flags(font);
        const int advance = text_advance(code, font->size, face, flags);
        s_lay.label[s_lay.label_count] = (LatexPlaced){.code = code,
                                                       .size = font->size,
                                                       .x = x,
                                                       .width = advance,
                                                       .role = font->role,
                                                       .face = face,
                                                       .flags = flags};
        s_lay.label_count += 1u;
        x += advance;
    }
    s_lay.label_width = x;
}

// an \item of the list now, its label from `label_from` to before `label_to` where it has one
static void item_set(int labeled, unsigned int label_from, unsigned int label_to, unsigned int at)
{
    if (s_lay.lists == 0u)
    {
        return;
    }
    para_end();
    const unsigned int level = s_lay.lists - 1u;
    if (s_lay.list_count[level] != 0u)
    {
        vskip(lay_len(LEN_ITEMSEP) + lay_len(LEN_PARSEP));
    }
    s_lay.list_count[level] += 1u;
    const unsigned int kind = s_lay.list_kind[level];
    s_lay.label_right = s_lay.scope.left - lay_len(LEN_LABELSEP);
    if (kind == LAY_DESCRIPTION)
    {
        // the term runs in from the list's outer margin, then the text after a label's space
        s_lay.no_indent = 1;
        para_open(at);
        s_lay.para_indent = -s_lay.list_margin[level];
        const LayFont font = s_lay.scope.font;
        s_lay.scope.font.bold = 1u;
        if (labeled)
        {
            walk(label_from, label_to, 1u);
        }
        s_lay.scope.font = font;
        glue_put(lay_len(LEN_LABELSEP), 0, 0, 0, 0, at);
        return;
    }
    if (labeled)
    {
        label_captured(label_from, label_to);
    }
    else if (kind == LAY_ENUMERATE)
    {
        // the depth among the enumerations alone sets the style: 1. (a) i. A.
        unsigned int depth = 0u;
        for (unsigned int outer = 0u; outer < level; outer += 1u)
        {
            depth += (s_lay.list_kind[outer] == LAY_ENUMERATE) ? 1u : 0u;
        }
        static const unsigned int s_styles[4] = {0u, 1u, 2u, 3u};
        char number[LATEX_NUMBER];
        number_written(s_lay.list_count[level], s_styles[depth % 4u], number);
        char shown[LATEX_NUMBER];
        if (depth % 4u == 1u)
        {
            char opened[LATEX_NUMBER];
            number_joined("(", number, opened);
            number_joined(opened, ")", shown);
        }
        else
        {
            number_joined(number, ".", shown);
        }
        number_set(number);
        label_string(shown, (unsigned int)cellul.len(&(CatenaFinitaCfg){.src = shown, .cap = LATEX_NUMBER}));
    }
    else if (kind == LAY_BIBLIOGRAPHY)
    {
        char number[LATEX_NUMBER];
        char opened[LATEX_NUMBER];
        char shown[LATEX_NUMBER];
        s_lay.bib += 1u;
        number_written(s_lay.bib, 0u, number);
        number_joined("[", number, opened);
        number_joined(opened, "]", shown);
        number_set(number);
        label_string(shown, (unsigned int)cellul.len(&(CatenaFinitaCfg){.src = shown, .cap = LATEX_NUMBER}));
    }
    else
    {
        // the marks of an itemization at each depth: a bullet, a bold dash, an asterisk and a centered dot
        static const unsigned int s_marks[4] = {0x2022u, 0x2013u, 0x2217u, 0x22C5u};
        unsigned int depth = 0u;
        for (unsigned int outer = 0u; outer < level; outer += 1u)
        {
            depth += (s_lay.list_kind[outer] == LAY_ITEMIZE) ? 1u : 0u;
        }
        const unsigned int code = s_marks[depth % 4u];
        const unsigned int size = s_lay.scope.font.size;
        s_lay.label[0] = (LatexPlaced){
            .code = code, .size = size, .x = 0, .width = latex_advance(code, size), .role = s_lay.scope.font.role};
        s_lay.label_count = 1u;
        s_lay.label_width = s_lay.label[0].width;
    }
    s_lay.label_pending = 1;
    s_lay.no_indent = 1;
}

// a list of `kind` whose body runs from `from` to before `to`
static void list_set(unsigned int kind, unsigned int from, unsigned int to, int margin)
{
    para_end();
    if (s_lay.lists >= LAY_LISTS)
    {
        walk(from, to, 1u);
        return;
    }
    vskip(((s_lay.lists == 0u) ? lay_len(LEN_TOPSEP) : lay_len(LEN_ITEMSEP)));
    const LayScope saved = scope_saved();
    const unsigned int level = s_lay.lists;
    const int left = (margin > 0) ? margin : em(s_list_margins[(level < 4u) ? level : 3u]);
    s_lay.list_kind[level] = kind;
    s_lay.list_count[level] = 0u;
    s_lay.list_margin[level] = left;
    s_lay.lists += 1u;
    s_lay.scope.left += left;
    s_lay.scope.width -= left;
    walk(from, to, 1u);
    para_end();
    s_lay.label_pending = 0;
    s_lay.lists -= 1u;
    scope_restored(&saved);
    vskip(((s_lay.lists == 0u) ? lay_len(LEN_TOPSEP) : lay_len(LEN_ITEMSEP)));
    s_lay.no_indent = 1;
}

// the lines of a verbatim body from `from` to before `to`, each in the monospaced type with its spaces kept
static void verbatim_set(unsigned int from, unsigned int to, unsigned int at)
{
    para_end();
    if (s_lay.quiet)
    {
        return;
    }
    vskip(lay_len(LEN_TOPSEP));
    const char *const text = g_cli_latex.text;
    const unsigned int size = s_lay.scope.font.size;
    const int cell = code_cell(size);
    // the newline right after \begin starts no line
    unsigned int line_from = from;
    const unsigned int first_end = (unsigned int)EMBED_CALL(cli_text_at_size_classes.end_any, CliTextAtSizeClassesCfg,
                                                            .text = text, .at = from, .size = to, .set = " \t");
    line_from = ((first_end < to) && (text[first_end] == '\n')) ? first_end + 1u : from;
    const unsigned int line = line_at(at);
    int top = 0;
    unsigned int block = 0u;
    int first = 1;
    while (line_from < to)
    {
        unsigned int line_to = (unsigned int)EMBED_CALL(cli_text_at_size_classes.to_any, CliTextAtSizeClassesCfg,
                                                        .text = text, .at = line_from, .size = to, .set = "\n");
        const unsigned int after = (line_to < to) ? line_to + 1u : to;
        if ((line_to >= to) && (latex_blank_end(line_from, to) >= to))
        {
            break;
        }
        line_to = ((line_to > line_from) && (text[line_to - 1u] == '\r')) ? line_to - 1u : line_to;
        g_cli_latex.placed_count = 0u;
        unsigned int column = 0u;
        unsigned int walk_at = line_from;
        while (walk_at < line_to)
        {
            unsigned long long bytes = 1ULL;
            const unsigned int code = EMBED_CALL(utf8_at.character, Utf8AtCfg, .text = text, .at = walk_at,
                                                 .size = line_to, .length = &bytes);
            // a character is at max four bytes
            walk_at += (unsigned int)bytes;
            if (code == '\t')
            {
                column = (column + 8u) & ~7u;
                continue;
            }
            if (code != ' ')
            {
                (void)latex_placed_put(&(LatexPlaced){.code = code,
                                                      .size = size,
                                                      .x = (int)column * cell,
                                                      .width = cell,
                                                      .role = s_lay.scope.font.role,
                                                      .face = LATEX_FACE_CODE});
            }
            column += 1u;
        }
        const int baseline = vertical_line(700 * (int)size, 200 * (int)size);
        if (first)
        {
            top = px(baseline - (700 * (int)size));
            block = block_put(line, top, 0);
            first = 0;
        }
        glyphs_emit(0u, g_cli_latex.placed_count, s_lay.scope.left, baseline, line);
        line_from = after;
    }
    g_cli_latex.placed_count = 0u;
    if (!first)
    {
        item_height_put(block, px(vertical_bottom()) - top);
    }
    vskip(lay_len(LEN_TOPSEP));
    s_lay.no_indent = 1;
}

// the rules that start a row of a table from `from`: how many \hline into `lines_out`, and the place past them
static unsigned int table_rules(unsigned int from, unsigned int to, unsigned int *lines_out)
{
    const char *const text = g_cli_latex.text;
    unsigned int at = latex_blank_end(from, to);
    *lines_out = 0u;
    while ((at < to) && (text[at] == '\\'))
    {
        const unsigned int name_end = latex_name_end(at + 1u, to);
        if (range_named(at + 1u, name_end, "hline") || range_named(at + 1u, name_end, "toprule") ||
            range_named(at + 1u, name_end, "midrule") || range_named(at + 1u, name_end, "bottomrule"))
        {
            *lines_out += 1u;
            at = latex_blank_end(name_end, to);
            continue;
        }
        if (range_named(at + 1u, name_end, "cline") || range_named(at + 1u, name_end, "cmidrule"))
        {
            unsigned int skipped[2];
            at = option_read(name_end, to, skipped);
            const unsigned int paren = latex_blank_end(at, to);
            at = ((paren < to) && (text[paren] == '('))
                     ? (unsigned int)EMBED_CALL(cli_text_at_size_classes.to_any, CliTextAtSizeClassesCfg, .text = text,
                                                .at = paren, .size = to, .set = ")") +
                           1u
                     : at;
            at = latex_blank_end(arg_read(at, to, skipped), to);
            continue;
        }
        break;
    }
    return at;
}

// a table of the column specification from `spec_from` to before `spec_to` and the rows from `from` to before `to`
static void tabular_set(unsigned int spec_from, unsigned int spec_to, unsigned int from, unsigned int to,
                        unsigned int at)
{
    para_end();
    if (s_lay.quiet)
    {
        return;
    }
    const char *const text = g_cli_latex.text;
    char align[LAY_COLUMNS];
    int fixed[LAY_COLUMNS];
    unsigned int bars[LAY_COLUMNS + 1u];
    unsigned int cols = 0u;
    for (unsigned int column = 0u; column <= LAY_COLUMNS; column += 1u)
    {
        bars[column] = 0u;
    }
    unsigned int walk_at = spec_from;
    while ((walk_at < spec_to) && (cols < LAY_COLUMNS))
    {
        const char byte = text[walk_at];
        if (byte == '|')
        {
            bars[cols] += 1u;
            walk_at += 1u;
        }
        else if ((byte == 'l') || (byte == 'c') || (byte == 'r') || (byte == 'X'))
        {
            align[cols] = (byte == 'X') ? 'l' : byte;
            fixed[cols] = 0;
            cols += 1u;
            walk_at += 1u;
        }
        else if ((byte == 'p') || (byte == 'm') || (byte == 'b'))
        {
            unsigned int range[2];
            walk_at = arg_read(walk_at + 1u, spec_to, range);
            align[cols] = 'p';
            fixed[cols] = length_read(range[0], range[1]);
            cols += 1u;
        }
        else if ((byte == '@') || (byte == '>') || (byte == '<'))
        {
            unsigned int range[2];
            walk_at = arg_read(walk_at + 1u, spec_to, range);
        }
        else
        {
            walk_at += 1u;
        }
    }
    cols = (cols == 0u) ? 1u : cols;
    // every cell set into words once, at its natural width
    unsigned int rows[LAY_ROWS][2];
    const unsigned int row_count = latex_rows(from, to, rows, LAY_ROWS, 0);
    unsigned int lines_above[LAY_ROWS + 1u] = {0u};
    unsigned int cell_count = 0u;
    unsigned int row_total = 0u;
    g_cli_latex.placed_count = 0u;
    s_lay.words = 0u;
    for (unsigned int row = 0u; row < row_count; row += 1u)
    {
        unsigned int lines = 0u;
        const unsigned int body = table_rules(rows[row][0], rows[row][1], &lines);
        lines_above[row_total] += lines;
        if (latex_blank_end(body, rows[row][1]) >= rows[row][1])
        {
            // a row of rules alone puts its rules under the rows before it
            continue;
        }
        unsigned int cells[LAY_COLUMNS][2];
        const unsigned int count = latex_rows(body, rows[row][1], cells, LAY_COLUMNS, 1);
        unsigned int column = 0u;
        for (unsigned int cell = 0u; (cell < count) && (column < cols) && (cell_count < LAY_CELLS); cell += 1u)
        {
            unsigned int cell_from = cells[cell][0];
            unsigned int cell_to = cells[cell][1];
            unsigned int span = 1u;
            char cell_align = align[column];
            const unsigned int lead = latex_blank_end(cell_from, cell_to);
            if ((lead < cell_to) && (text[lead] == '\\') &&
                range_named(lead + 1u, latex_name_end(lead + 1u, cell_to), "multicolumn"))
            {
                unsigned int count_range[2];
                unsigned int spec_range[2];
                unsigned int body_range[2];
                unsigned int past = arg_read(latex_name_end(lead + 1u, cell_to), cell_to, count_range);
                past = arg_read(past, cell_to, spec_range);
                (void)arg_read(past, cell_to, body_range);
                const unsigned long long spans = EMBED_CALL(cli_text_at_size.number, CliTextAtSizeCfg, .text = text,
                                                            .at = count_range[0], .size = count_range[1]);
                // a span is a few columns
                span = (spans > 0ULL) ? (unsigned int)spans : 1u;
                const unsigned int letter =
                    (unsigned int)EMBED_CALL(cli_text_at_size_classes.to_any, CliTextAtSizeClassesCfg, .text = text,
                                             .at = spec_range[0], .size = spec_range[1], .set = "lcrp");
                cell_align = (letter < spec_range[1]) ? text[letter] : 'c';
                cell_from = body_range[0];
                cell_to = body_range[1];
            }
            LayCell *const made = &s_cells[cell_count];
            *made = (LayCell){.row = row_total, .column = column, .span = span, .align = cell_align};
            made->first = s_lay.words;
            s_lay.para_open = 1;
            s_lay.word_open = 0;
            s_lay.capturing = 1;
            s_lay.sf = 1000;
            walk(cell_from, cell_to, 1u);
            s_lay.capturing = 0;
            made->words = s_lay.words - made->first;
            for (unsigned int word = made->first; word < s_lay.words; word += 1u)
            {
                made->width += s_words[word].width + ((word + 1u < s_lay.words) ? s_words[word].glue : 0);
                made->height = (s_words[word].height > made->height) ? s_words[word].height : made->height;
                made->depth = (s_words[word].depth > made->depth) ? s_words[word].depth : made->depth;
            }
            cell_count += 1u;
            column += span;
        }
        row_total += 1u;
        if (row_total >= LAY_ROWS)
        {
            break;
        }
    }
    s_lay.para_open = 0;
    // the widths of the columns: the widest cell of one column, or the fixed width
    int widths[LAY_COLUMNS];
    for (unsigned int column = 0u; column < cols; column += 1u)
    {
        widths[column] = (align[column] == 'p') ? fixed[column] : 0;
    }
    for (unsigned int cell = 0u; cell < cell_count; cell += 1u)
    {
        const LayCell *const one = &s_cells[cell];
        if ((one->span == 1u) && (align[one->column] != 'p'))
        {
            widths[one->column] = (one->width > widths[one->column]) ? one->width : widths[one->column];
        }
    }
    const int sep = lay_len(LEN_TABCOLSEP);
    const int rule = (em(LAY_RULE) > 1000) ? em(LAY_RULE) : 1000;
    for (unsigned int cell = 0u; cell < cell_count; cell += 1u)
    {
        const LayCell *const one = &s_cells[cell];
        if (one->span > 1u)
        {
            const unsigned int last = (one->column + one->span <= cols) ? one->column + one->span - 1u : cols - 1u;
            int room = 0;
            for (unsigned int column = one->column; column <= last; column += 1u)
            {
                room += widths[column] + ((column < last) ? 2 * sep : 0);
            }
            widths[last] += (one->width > room) ? one->width - room : 0;
        }
    }
    int column_x[LAY_COLUMNS + 1u];
    int total = 0;
    for (unsigned int column = 0u; column < cols; column += 1u)
    {
        total += (int)bars[column] * rule;
        column_x[column] = total + sep;
        total += widths[column] + (2 * sep);
    }
    total += (int)bars[cols] * rule;
    column_x[cols] = total;
    const int left =
        s_lay.scope.left +
        ((s_lay.scope.align == LAY_CENTER) && (total < s_lay.scope.width)
             ? (s_lay.scope.width - total) / 2
             : ((s_lay.scope.align == LAY_RIGHT) && (total < s_lay.scope.width) ? s_lay.scope.width - total : 0));
    // the rows set: the rules above each, then its cells on one baseline, then the bars beside it
    const unsigned int line = line_at(at);
    const int size = (int)s_lay.scope.font.size;
    // \arraystretch scales the strut of each row, as LaTeX's \@arstrut does
    const int stretched = s_lay.scope.array_stretch;
    const int strut_height = (int)(((long long)840 * size * stretched) / 1000LL);
    const int strut_depth = (int)(((long long)360 * size * stretched) / 1000LL);
    const int top = px(vertical_bottom() + s_lay.pending);
    const unsigned int block = block_put(line, top, 0);
    unsigned int cell = 0u;
    for (unsigned int row = 0u; row <= row_total; row += 1u)
    {
        for (unsigned int ruled = 0u; ruled < lines_above[row]; ruled += 1u)
        {
            vertical_rule(left, total, rule, line);
            if (ruled + 1u < lines_above[row])
            {
                vskip(em(200));
            }
        }
        if (row == row_total)
        {
            break;
        }
        int height = strut_height;
        int depth = strut_depth;
        for (unsigned int scan = cell; (scan < cell_count) && (s_cells[scan].row == row); scan += 1u)
        {
            height = (s_cells[scan].height > height) ? s_cells[scan].height : height;
            depth = (s_cells[scan].depth > depth) ? s_cells[scan].depth : depth;
        }
        const int baseline = vertical_box(height, depth);
        for (; (cell < cell_count) && (s_cells[cell].row == row); cell += 1u)
        {
            const LayCell *const one = &s_cells[cell];
            const unsigned int last = (one->column + one->span <= cols) ? one->column + one->span : cols;
            const int room = (column_x[last] - (int)bars[last] * rule - sep) - column_x[one->column];
            const int spare = room - one->width;
            int x =
                left + column_x[one->column] + ((one->align == 'r') ? spare : ((one->align == 'c') ? spare / 2 : 0));
            for (unsigned int word = one->first; word < one->first + one->words; word += 1u)
            {
                glyphs_emit(s_words[word].first, s_words[word].count, x, baseline, line);
                x += s_words[word].width + s_words[word].glue;
            }
        }
        for (unsigned int column = 0u; column <= cols; column += 1u)
        {
            for (unsigned int bar = 0u; bar < bars[column]; bar += 1u)
            {
                const int bar_x =
                    ((column < cols) ? column_x[column] - sep : column_x[cols]) - ((int)(bars[column] - bar) * rule);
                (void)item_put(&(CliPreviewItem){.type = CLI_PREVIEW_ITEM_RULE,
                                                 .x = px(left + bar_x),
                                                 .y = px(baseline - height),
                                                 .width = (px(rule) > 0) ? px(rule) : 1,
                                                 .height = px(height + depth),
                                                 .role = CLI_PREVIEW_ROLE_TEXT,
                                                 .stroke = CLI_PREVIEW_ROLE_NONE,
                                                 .line = line});
            }
        }
    }
    item_height_put(block, px(vertical_bottom()) - top);
    g_cli_latex.placed_count = 0u;
    s_lay.words = 0u;
    s_lay.depth = (s_lay.depth == LAY_IGNORE) ? LAY_IGNORE : s_lay.depth;
}

// a graphic's place, a box with its file's name in it, of the size that the options from `from` to before `to` give
static void graphic_set(unsigned int option_from, unsigned int option_to, unsigned int name_from, unsigned int name_to,
                        unsigned int at)
{
    para_end();
    if (s_lay.quiet)
    {
        return;
    }
    const char *const text = g_cli_latex.text;
    int width = s_lay.scope.width / 2;
    int height = 0;
    const char *const widthed = cellul.find(&(CatenaFinitaCfg){
        .src = text + option_from, .cap = option_to - option_from, .other = "width=", .other_cap = 6u});
    const char *const heighted = cellul.find(&(CatenaFinitaCfg){
        .src = text + option_from, .cap = option_to - option_from, .other = "height=", .other_cap = 7u});
    if (widthed != NULL)
    {
        // a place inside the text is far inside what a word holds
        const unsigned int value = (unsigned int)(widthed - text) + 6u;
        const unsigned int end = (unsigned int)EMBED_CALL(cli_text_at_size_classes.to_any, CliTextAtSizeClassesCfg,
                                                          .text = text, .at = value, .size = option_to, .set = ",");
        width = length_read(value, end);
    }
    if (heighted != NULL)
    {
        const unsigned int value = (unsigned int)(heighted - text) + 7u;
        const unsigned int end = (unsigned int)EMBED_CALL(cli_text_at_size_classes.to_any, CliTextAtSizeClassesCfg,
                                                          .text = text, .at = value, .size = option_to, .set = ",");
        height = length_read(value, end);
    }
    width = ((width <= 0) || (width > s_lay.scope.width)) ? s_lay.scope.width / 2 : width;
    height = (height <= 0) ? (width * 3) / 5 : height;
    const int left = s_lay.scope.left + ((s_lay.scope.align == LAY_CENTER) ? (s_lay.scope.width - width) / 2 : 0);
    const unsigned int line = line_at(at);
    const int baseline = vertical_line(height, 0);
    const int top = px(baseline - height);
    const unsigned int block = block_put(line, top, 0);
    (void)item_put(&(CliPreviewItem){.type = CLI_PREVIEW_ITEM_BOX,
                                     .x = px(left),
                                     .y = top,
                                     .width = px(width),
                                     .height = px(height),
                                     .role = CLI_PREVIEW_ROLE_CODE_GROUND,
                                     .stroke = CLI_PREVIEW_ROLE_LINE,
                                     .radius = 0u,
                                     .line = line});
    // the file's name in the box's middle, in the small type
    g_cli_latex.placed_count = 0u;
    const unsigned int size = s_sizes[3];
    int pen = 0;
    for (unsigned int walk_at = name_from; walk_at < name_to; walk_at += 1u)
    {
        const unsigned int code = (unsigned char)text[walk_at];
        const int advance = code_cell(size);
        (void)latex_placed_put(&(LatexPlaced){.code = code,
                                              .size = size,
                                              .x = pen,
                                              .width = advance,
                                              .role = CLI_PREVIEW_ROLE_FAINT,
                                              .face = LATEX_FACE_CODE});
        pen += advance;
    }
    glyphs_emit(0u, g_cli_latex.placed_count, left + ((width - pen) / 2), baseline - (height / 2) + (300 * (int)size),
                line);
    g_cli_latex.placed_count = 0u;
    item_height_put(block, px(height));
}

// the kind of theorem whose environment has the name from `from` to before `to`, LAY_THEOREMS where none has
static unsigned int theorem_found(unsigned int from, unsigned int to)
{
    const unsigned int length = to - from;
    for (unsigned int at = 0u; at < s_lay.theorems; at += 1u)
    {
        const char *const name = s_lay.theorem[at].name;
        if ((cellul.len(&(CatenaFinitaCfg){.src = name, .cap = LATEX_NAME}) == length) &&
            (memor.cmp(&(MemoriaCfg){.src = name, .other = g_cli_latex.text + from, .bytes = length}) == 0))
        {
            return at;
        }
    }
    return LAY_THEOREMS;
}

// a \newtheorem read from the place after its name, its definition kept: the place past it
static unsigned int theorem_defined(unsigned int at, unsigned int to)
{
    const char *const text = g_cli_latex.text;
    const int starred = (at < to) && (text[at] == '*');
    unsigned int name[2];
    unsigned int shared[2];
    unsigned int title[2];
    unsigned int within[2];
    unsigned int past = arg_read(starred ? at + 1u : at, to, name);
    past = option_read(past, to, shared);
    past = arg_read(past, to, title);
    past = option_read(past, to, within);
    if ((s_lay.theorems >= LAY_THEOREMS) || (name[1] - name[0] + 1u >= LATEX_NAME) ||
        (title[1] - title[0] + 1u >= LATEX_NAME) || (theorem_found(name[0], name[1]) != LAY_THEOREMS))
    {
        return past;
    }
    LayTheorem *const made = &s_lay.theorem[s_lay.theorems];
    *made = (LayTheorem){
        .shared = s_lay.theorems, .within = within[1] > within[0], .numbered = !starred, .style = s_lay.theorem_style};
    memor.cpy(&(MemoriaCfg){.dst = made->name, .src = text + name[0], .bytes = name[1] - name[0]});
    memor.cpy(&(MemoriaCfg){.dst = made->title, .src = text + title[0], .bytes = title[1] - title[0]});
    if (shared[1] > shared[0])
    {
        const unsigned int found = theorem_found(shared[0], shared[1]);
        made->shared = (found != LAY_THEOREMS) ? found : s_lay.theorems;
        made->within = (found != LAY_THEOREMS) ? s_lay.theorem[found].within : made->within;
    }
    s_lay.theorems += 1u;
    return past;
}

// a theorem of the kind `kind` whose body runs from `from` to before `to`
static void theorem_set(unsigned int kind, unsigned int from, unsigned int to, unsigned int at)
{
    para_end();
    vskip(lay_len(LEN_TOPSEP));
    LayTheorem *const theorem = &s_lay.theorem[kind];
    unsigned int note[2];
    const unsigned int body = option_read(from, to, note);
    const LayScope saved = scope_saved();
    s_lay.no_indent = 1;
    para_open(at);
    s_lay.scope.font.bold = (theorem->style != LAY_REMARK) ? 1u : 0u;
    s_lay.scope.font.shape = (theorem->style == LAY_REMARK) ? LAY_ITALIC : LAY_UPRIGHT;
    text_string(theorem->title, (unsigned int)cellul.len(&(CatenaFinitaCfg){.src = theorem->title, .cap = LATEX_NAME}),
                at);
    if (theorem->numbered)
    {
        LayTheorem *const counter = &s_lay.theorem[theorem->shared];
        counter->count += 1u;
        char number[LATEX_NUMBER];
        number_written(counter->count, 0u, number);
        if (counter->within)
        {
            char head[LATEX_NUMBER];
            char joined[LATEX_NUMBER];
            section_number(head);
            number_joined(head, ".", joined);
            number_joined(joined, number, number);
        }
        number_set(number);
        glue_put(em(LAY_SPACE), 0, 0, 0, 1, at);
        text_string(number, (unsigned int)cellul.len(&(CatenaFinitaCfg){.src = number, .cap = LATEX_NUMBER}), at);
    }
    if (note[1] > note[0])
    {
        glue_put(em(LAY_SPACE), 0, 0, 0, 1, at);
        s_lay.scope.font.bold = 0u;
        text_char('(', at);
        walk(note[0], note[1], 1u);
        text_char(')', at);
        s_lay.scope.font.bold = (theorem->style != LAY_REMARK) ? 1u : 0u;
    }
    text_char('.', at);
    s_lay.sf = 1000;
    text_space(at);
    s_lay.scope.font.bold = 0u;
    s_lay.scope.font.shape = (theorem->style == LAY_PLAIN) ? LAY_ITALIC : LAY_UPRIGHT;
    walk(body, to, 1u);
    para_end();
    scope_restored(&saved);
    vskip(lay_len(LEN_TOPSEP));
    s_lay.no_indent = 1;
}

// the mark that ends a proof, right flush on the last line
static void qed_set(unsigned int at)
{
    glue_put(0, 0, 0, 1, 0, at);
    const unsigned int size = s_lay.scope.font.size;
    s_lay.word_open = 0;
    glyph_put(0x25A1u, size, 0, at);
}

// the title, the authors and the date set as \maketitle sets them
static void title_set(unsigned int at)
{
    para_end();
    const LayScope saved = scope_saved();
    static const unsigned int s_part_sizes[3] = {7u, 5u, 5u};
    static const int s_after[3] = {1500, 1000, 1500};
    vskip(em(2000));
    s_lay.scope.align = LAY_CENTER;
    for (unsigned int part = 0u; part < 3u; part += 1u)
    {
        if (!s_lay.part_had[part] || (s_lay.part_to[part] <= s_lay.part_from[part]))
        {
            continue;
        }
        s_lay.scope.font =
            (LayFont){.family = LAY_ROMAN, .size = s_sizes[s_part_sizes[part]], .role = CLI_PREVIEW_ROLE_TEXT};
        s_lay.no_indent = 1;
        para_open(at);
        s_lay.para_heading = part == 0u;
        walk(s_lay.part_from[part], s_lay.part_to[part], 1u);
        para_end();
        vskip(em(s_after[part]));
    }
    scope_restored(&saved);
}

// ---- the pages ----

// The room that the footnote `note` takes at its page's foot. Its bytes fill lines of the footnote type across the
// measure, and each line takes a baselineskip of that type. The first footnote of a page also takes \skip\footins above
// the footnotes. Its first line takes \footnotesep above its baseline in place of a baselineskip, and its last line's
// depth below
static int note_room(unsigned int note, int first)
{
    const unsigned int size = s_sizes[2];
    const int skip = (int)s_lay.class_of->skips[2] * LATEX_MILLI;
    const int width = text_advance('n', size, LATEX_FACE_SANS, 0u);
    const long long bytes = (long long)(s_lay.note_to[note] - s_lay.note_from[note]);
    const long long measure = (s_lay.page_width > 0) ? s_lay.page_width : 1;
    // a footnote's lines are a few dozen, far inside an int
    const int lines = 1 + (int)((bytes * (long long)width) / measure);
    // the depth of the last line is about the baselineskip less the type's size
    const int depth = skip - ((int)size * LATEX_MILLI);
    const int above = first ? (s_lay.class_of->footins * (LAY_PT / 100)) + lay_len(LEN_FOOTNOTESEP) - skip + depth : 0;
    return above + (lines * skip);
}

static void notes_due(unsigned int from, unsigned int to)
{
    // the lines of a footnote and of the preamble hold no marks of the text's footnotes
    if (s_lay.no_pages)
    {
        return;
    }
    for (unsigned int note = s_lay.notes_set; note < s_lay.notes; note += 1u)
    {
        if ((s_lay.note_page[note] == LATEX_NONE) && (s_lay.note_word[note] >= from) && (s_lay.note_word[note] < to))
        {
            const int first = (note == 0u) || (s_lay.note_page[note - 1u] != s_lay.page);
            s_lay.note_page[note] = s_lay.page;
            s_lay.notes_room += note_room(note, first);
        }
    }
}

// The footnotes `first` to before `end`, whose marks are on the page `page`, set at the foot of its text block. The
// call sets them under \footnoterule from a top of its own. Then it moves their items down, so that their last line
// ends at the foot. The pen, the scope and the page stay as they were
static void notes_page_set(unsigned int page, unsigned int first, unsigned int end)
{
    const int pen = s_lay.pen;
    const int depth = s_lay.depth;
    const int pending = s_lay.pending;
    const int fresh = s_lay.page_fresh;
    const LayScope saved = scope_saved();
    const unsigned int first_item = s_lay.laid->items;
    s_lay.no_pages = 1;
    s_lay.pen = 0;
    s_lay.depth = LAY_IGNORE;
    s_lay.pending = 0;
    // \footnoterule: a rule of 0.4pt, two fifths of the column wide, 3pt above the footnotes' top
    vertical_rule(s_lay.page_left, (s_lay.page_width * 2) / 5, 4 * (LAY_PT / 10), s_lay.first_line);
    // each footnote's first line has a strut of \footnotesep above its baseline
    const int skip = (int)s_lay.class_of->skips[2] * LATEX_MILLI;
    s_lay.pen = (3 * LAY_PT) + lay_len(LEN_FOOTNOTESEP) - skip;
    s_lay.depth = 0;
    s_lay.scope.left = s_lay.page_left;
    s_lay.scope.width = s_lay.page_width;
    s_lay.scope.align = LAY_JUSTIFY;
    for (unsigned int note = first; note < end; note += 1u)
    {
        s_lay.scope.font = (LayFont){.family = LAY_ROMAN, .size = s_sizes[2], .role = CLI_PREVIEW_ROLE_TEXT};
        s_lay.no_indent = 1;
        para_open(s_lay.note_from[note]);
        char number[LATEX_NUMBER];
        number_written(note + 1u, 0u, number);
        const unsigned int length = (unsigned int)cellul.len(&(CatenaFinitaCfg){.src = number, .cap = LATEX_NUMBER});
        const unsigned int mark_size = (s_sizes[2] * 7u + 5u) / 10u;
        int mark = 0;
        for (unsigned int place = 0u; place < length; place += 1u)
        {
            mark += text_advance((unsigned char)number[place], mark_size, LATEX_FACE_SANS, 0u);
        }
        const int room = em(LAY_NOTE_MARK) - mark;
        if (room > 0)
        {
            glue_put(room, 0, 0, 0, 1, s_lay.note_from[note]);
        }
        for (unsigned int place = 0u; place < length; place += 1u)
        {
            glyph_face_put((unsigned char)number[place], mark_size, LAY_RISE * (int)s_sizes[2], s_lay.note_from[note],
                           LATEX_FACE_SANS, 0u);
        }
        walk(s_lay.note_from[note], s_lay.note_to[note], 1u);
        para_end();
    }
    const int shift = (page_top_of(page) + s_lay.text_top + s_lay.text_height) - vertical_bottom();
    for (unsigned int item = first_item; s_lay.writing && (item < s_lay.laid->items); item += 1u)
    {
        s_lay.laid->item[item].y += px(shift);
    }
    scope_restored(&saved);
    s_lay.no_pages = 0;
    s_lay.pen = pen;
    s_lay.depth = depth;
    s_lay.pending = pending;
    s_lay.page_fresh = fresh;
}

static void notes_flush(int all)
{
    if (s_lay.no_pages || s_lay.para_open)
    {
        return;
    }
    // a footnote whose mark no set line holds is on the page now
    for (unsigned int note = s_lay.notes_set; note < s_lay.notes; note += 1u)
    {
        if (s_lay.note_page[note] == LATEX_NONE)
        {
            const int first = (note == 0u) || (s_lay.note_page[note - 1u] != s_lay.page);
            s_lay.note_page[note] = s_lay.page;
            s_lay.notes_room += note_room(note, first);
        }
    }
    while (s_lay.notes_set < s_lay.notes)
    {
        const unsigned int page = s_lay.note_page[s_lay.notes_set];
        // the page now can take more footnotes until it ends
        if (!all && (page >= s_lay.page))
        {
            return;
        }
        unsigned int end = s_lay.notes_set;
        while ((end < s_lay.notes) && (s_lay.note_page[end] == page))
        {
            end += 1u;
        }
        notes_page_set(page, s_lay.notes_set, end);
        s_lay.notes_set = end;
    }
}

// The number of the page now put at its foot, as the plain page style puts it. It goes \footskip under the text block's
// foot, centered on the measure. A page that shows no number takes none
static void page_close(void)
{
    if (!s_lay.this_page_numbered || s_lay.quiet)
    {
        return;
    }
    char number[LATEX_NUMBER];
    number_written(s_lay.page + 1u, 0u, number);
    const unsigned int size = s_sizes[LAY_NORMAL];
    const unsigned int length = (unsigned int)cellul.len(&(CatenaFinitaCfg){.src = number, .cap = LATEX_NUMBER});
    const unsigned int first = g_cli_latex.placed_count;
    int width = 0;
    for (unsigned int place = 0u; place < length; place += 1u)
    {
        const unsigned int code = (unsigned char)number[place];
        const int advance = text_advance(code, size, LATEX_FACE_SANS, 0u);
        (void)latex_placed_put(&(LatexPlaced){.code = code,
                                              .size = size,
                                              .x = width,
                                              .y = 0,
                                              .width = advance,
                                              .role = CLI_PREVIEW_ROLE_TEXT,
                                              .face = LATEX_FACE_SANS,
                                              .flags = 0u});
        width += advance;
    }
    const int baseline = s_lay.page_top + s_lay.text_top + s_lay.text_height + lay_len(LEN_FOOTSKIP);
    glyphs_emit(first, g_cli_latex.placed_count - first, s_lay.page_left + ((s_lay.page_width - width) / 2), baseline,
                s_lay.first_line);
    g_cli_latex.placed_count = first;
}

static void page_next(void)
{
    page_close();
    s_lay.page += 1u;
    s_lay.page_top = page_top_of(s_lay.page);
    s_lay.pen = s_lay.page_top + s_lay.text_top;
    s_lay.depth = LAY_IGNORE;
    s_lay.pending = 0;
    s_lay.page_fresh = 1;
    s_lay.notes_room = 0;
    s_lay.this_page_numbered = s_lay.page_numbered;
}

// ---- the commands and environments of the text ----

// the handlers of the text's commands
#define T_FAMILY 1u
#define T_SERIES 2u
#define T_SHAPE 3u
#define T_EMPH 4u
#define T_NORMAL 5u
#define T_SIZE 6u
#define T_SECTION 7u
#define T_TITLE 8u
#define T_MAKETITLE 9u
#define T_PAR 10u
#define T_NOINDENT 11u
#define T_INDENT 12u
#define T_BREAK 13u
#define T_HSKIP 14u
#define T_HFILL 15u
#define T_HSPACE 16u
#define T_VSPACE 17u
#define T_VSKIP 18u
#define T_CHAR 19u
#define T_LOGO 20u
#define T_FOOTNOTE 21u
#define T_LABEL 22u
#define T_REF 23u
#define T_CITE 24u
#define T_URL 25u
#define T_HREF 26u
#define T_SKIP 27u
#define T_APPENDIX 28u
#define T_ITEM 29u
#define T_BIBITEM 30u
#define T_VERB 31u
#define T_SCRIPT 32u
#define T_MBOX 33u
#define T_NEWTHEOREM 34u
#define T_THEOREMSTYLE 35u
#define T_CAPTION 36u
#define T_GRAPHIC 37u
#define T_ALIGN 38u
#define T_ENSUREMATH 39u
#define T_UNDERLINE 40u
#define T_AND 41u
#define T_QED 42u
#define T_NOTHING 43u
#define T_COLOR 44u
#define T_OLD 45u
#define T_SPACE 46u
#define T_CLASS 47u
#define T_PACKAGE 48u
#define T_GEOMETRY 49u
#define T_SETLENGTH 50u
#define T_SPREAD 51u
#define T_SPACING 52u
#define T_PAGESTYLE 53u
#define T_NEWPAGE 54u
#define T_SKIPAMOUNT 55u
#define T_NEWGEOMETRY 56u
#define T_DEFINE 57u

// One command of the text: its name, its handler, a value the handler reads, and whether it takes an argument
typedef struct
{
    const char *name;
    unsigned int handler;
    int value;
    int arg;
} LayCommand;

// the commands of the text in the order of their names, for a search by halves
static const LayCommand s_commands[] = {
    {"Huge", T_SIZE, 9, 0},
    {"LARGE", T_SIZE, 7, 0},
    {"LaTeX", T_LOGO, 1, 0},
    {"LaTeXe", T_LOGO, 2, 0},
    {"Large", T_SIZE, 6, 0},
    {"P", T_CHAR, 0xB6, 0},
    {"S", T_CHAR, 0xA7, 0},
    {"TeX", T_LOGO, 0, 0},
    {"addtolength", T_SETLENGTH, 1, 0},
    {"and", T_AND, 0, 0},
    {"appendix", T_APPENDIX, 0, 0},
    {"author", T_TITLE, 1, 0},
    {"bf", T_OLD, 1, 0},
    {"bfseries", T_SERIES, 1, 0},
    {"bibitem", T_BIBITEM, 0, 0},
    {"bibliography", T_SKIP, 1, 0},
    {"bibliographystyle", T_SKIP, 1, 0},
    {"bigskip", T_SKIPAMOUNT, (int)LEN_BIGSKIPAMOUNT, 0},
    {"caption", T_CAPTION, 0, 0},
    {"centering", T_ALIGN, (int)LAY_CENTER, 0},
    {"cite", T_CITE, 0, 0},
    {"citep", T_CITE, 0, 0},
    {"citet", T_CITE, 0, 0},
    {"cleardoublepage", T_NEWPAGE, 0, 0},
    {"clearpage", T_NEWPAGE, 0, 0},
    {"cline", T_SKIP, 1, 0},
    {"dag", T_CHAR, 0x2020, 0},
    {"date", T_TITLE, 2, 0},
    {"ddag", T_CHAR, 0x2021, 0},
    {"def", T_DEFINE, 0, 0},
    {"documentclass", T_CLASS, 0, 0},
    {"dots", T_CHAR, 0x2026, 0},
    {"doublespacing", T_SPACING, 2, 0},
    {"em", T_EMPH, 0, 0},
    {"emph", T_EMPH, 0, 1},
    {"enskip", T_HSKIP, 500, 0},
    {"enspace", T_HSKIP, 500, 0},
    {"ensuremath", T_ENSUREMATH, 0, 0},
    {"eqref", T_REF, 1, 0},
    {"fbox", T_MBOX, 1, 0},
    {"footnote", T_FOOTNOTE, 0, 0},
    {"footnotemark", T_NOTHING, 0, 0},
    {"footnotesize", T_SIZE, 2, 0},
    {"footnotetext", T_SKIP, 1, 0},
    {"geometry", T_GEOMETRY, 0, 0},
    {"graphicspath", T_SKIP, 1, 0},
    {"hbox", T_MBOX, 0, 0},
    {"hfill", T_HFILL, 0, 0},
    {"hline", T_NOTHING, 0, 0},
    {"href", T_HREF, 0, 0},
    {"hspace", T_HSPACE, 0, 0},
    {"huge", T_SIZE, 8, 0},
    {"hypersetup", T_SKIP, 1, 0},
    {"hyphenation", T_SKIP, 1, 0},
    {"include", T_SKIP, 1, 0},
    {"includegraphics", T_GRAPHIC, 0, 0},
    {"indent", T_INDENT, 0, 0},
    {"input", T_SKIP, 1, 0},
    {"it", T_OLD, 2, 0},
    {"item", T_ITEM, 0, 0},
    {"itshape", T_SHAPE, (int)LAY_ITALIC, 0},
    {"label", T_LABEL, 0, 0},
    {"large", T_SIZE, 5, 0},
    {"ldots", T_CHAR, 0x2026, 0},
    {"linebreak", T_BREAK, 0, 0},
    {"linespread", T_SPREAD, 0, 0},
    {"makeatletter", T_NOTHING, 0, 0},
    {"makeatother", T_NOTHING, 0, 0},
    {"makebox", T_MBOX, 0, 0},
    {"maketitle", T_MAKETITLE, 0, 0},
    {"mbox", T_MBOX, 0, 0},
    {"mdseries", T_SERIES, 0, 0},
    {"medskip", T_SKIPAMOUNT, (int)LEN_MEDSKIPAMOUNT, 0},
    {"newblock", T_SPACE, 0, 0},
    {"newcommand", T_DEFINE, 0, 0},
    {"newgeometry", T_NEWGEOMETRY, 0, 0},
    {"newline", T_BREAK, 0, 0},
    {"newpage", T_NEWPAGE, 0, 0},
    {"newtheorem", T_NEWTHEOREM, 0, 0},
    {"nobreak", T_NOTHING, 0, 0},
    {"nocite", T_SKIP, 1, 0},
    {"noindent", T_NOINDENT, 0, 0},
    {"normalfont", T_NORMAL, 0, 0},
    {"normalsize", T_SIZE, (int)LAY_NORMAL, 0},
    {"numberwithin", T_SKIP, 2, 0},
    {"onehalfspacing", T_SPACING, 1, 0},
    {"pagebreak", T_NEWPAGE, 0, 0},
    {"pageref", T_REF, 2, 0},
    {"pagestyle", T_PAGESTYLE, 0, 0},
    {"par", T_PAR, 0, 0},
    {"paragraph", T_SECTION, 4, 0},
    {"protect", T_NOTHING, 0, 0},
    {"providecommand", T_DEFINE, 0, 0},
    {"qed", T_QED, 0, 0},
    {"qquad", T_HSKIP, 2000, 0},
    {"quad", T_HSKIP, 1000, 0},
    {"raggedleft", T_ALIGN, (int)LAY_RIGHT, 0},
    {"raggedright", T_ALIGN, (int)LAY_LEFT, 0},
    {"ref", T_REF, 0, 0},
    {"relax", T_NOTHING, 0, 0},
    {"renewcommand", T_DEFINE, 0, 0},
    {"restoregeometry", T_NEWGEOMETRY, 1, 0},
    {"rm", T_OLD, 0, 0},
    {"rmfamily", T_FAMILY, (int)LAY_ROMAN, 0},
    {"sc", T_OLD, 6, 0},
    {"scriptsize", T_SIZE, 1, 0},
    {"scshape", T_SHAPE, (int)LAY_CAPS, 0},
    {"section", T_SECTION, 1, 0},
    {"setcounter", T_SKIP, 2, 0},
    {"setlength", T_SETLENGTH, 0, 0},
    {"setstretch", T_SPREAD, 0, 0},
    {"sf", T_OLD, 4, 0},
    {"sffamily", T_FAMILY, (int)LAY_SANS, 0},
    {"singlespacing", T_SPACING, 0, 0},
    {"sl", T_OLD, 3, 0},
    {"slshape", T_SHAPE, (int)LAY_ITALIC, 0},
    {"small", T_SIZE, 3, 0},
    {"smallskip", T_SKIPAMOUNT, (int)LEN_SMALLSKIPAMOUNT, 0},
    {"subparagraph", T_SECTION, 5, 0},
    {"subsection", T_SECTION, 2, 0},
    {"subsubsection", T_SECTION, 3, 0},
    {"tableofcontents", T_NOTHING, 0, 0},
    {"textasciicircum", T_CHAR, '^', 0},
    {"textasciitilde", T_CHAR, '~', 0},
    {"textbackslash", T_CHAR, '\\', 0},
    {"textbar", T_CHAR, '|', 0},
    {"textbf", T_SERIES, 1, 1},
    {"textbullet", T_CHAR, 0x2022, 0},
    {"textcolor", T_COLOR, 0, 0},
    {"textemdash", T_CHAR, 0x2014, 0},
    {"textendash", T_CHAR, 0x2013, 0},
    {"textgreater", T_CHAR, '>', 0},
    {"textit", T_SHAPE, (int)LAY_ITALIC, 1},
    {"textless", T_CHAR, '<', 0},
    {"textmd", T_SERIES, 0, 1},
    {"textnormal", T_NORMAL, 0, 1},
    {"textrm", T_FAMILY, (int)LAY_ROMAN, 1},
    {"textsc", T_SHAPE, (int)LAY_CAPS, 1},
    {"textsf", T_FAMILY, (int)LAY_SANS, 1},
    {"textsl", T_SHAPE, (int)LAY_ITALIC, 1},
    {"textsubscript", T_SCRIPT, -1, 0},
    {"textsuperscript", T_SCRIPT, 1, 0},
    {"texttt", T_FAMILY, (int)LAY_MONO, 1},
    {"textup", T_SHAPE, (int)LAY_UPRIGHT, 1},
    {"thanks", T_SKIP, 1, 0},
    {"theoremstyle", T_THEOREMSTYLE, 0, 0},
    {"thispagestyle", T_PAGESTYLE, 1, 0},
    {"tiny", T_SIZE, 0, 0},
    {"title", T_TITLE, 0, 0},
    {"today", T_NOTHING, 0, 0},
    {"tt", T_OLD, 5, 0},
    {"ttfamily", T_FAMILY, (int)LAY_MONO, 0},
    {"underline", T_UNDERLINE, 0, 0},
    {"upshape", T_SHAPE, (int)LAY_UPRIGHT, 0},
    {"url", T_URL, 0, 0},
    {"usepackage", T_PACKAGE, 0, 0},
    {"verb", T_VERB, 0, 0},
    {"vfill", T_VSKIP, 1000, 0},
    {"vspace", T_VSPACE, 0, 0},
};
#define LAY_COMMANDS (sizeof(s_commands) / sizeof(s_commands[0]))

// the handlers of the environments
#define E_DOCUMENT 1u
#define E_ABSTRACT 2u
#define E_LIST 3u
#define E_QUOTE 4u
#define E_ALIGN 5u
#define E_VERBATIM 6u
#define E_SKIP 7u
#define E_TABULAR 8u
#define E_FLOAT 9u
#define E_DISPLAY 10u
#define E_MATH 11u
#define E_PROOF 12u
#define E_BIBLIOGRAPHY 13u
#define E_WALK 14u

// One environment: its name, its handler, and two values the handler reads
typedef struct
{
    const char *name;
    unsigned int handler;
    unsigned int value;
    int other;
} LayEnvironment;

// the environments in the order of their names, for a search by halves. A display's values are how it reads its rows
// and whether it numbers them. A list's value is its kind, an alignment's its way, and a float's its kind
static const LayEnvironment s_environments[] = {
    {"Verbatim", E_VERBATIM, 0u, 0},
    {"abstract", E_ABSTRACT, 0u, 0},
    {"align", E_DISPLAY, LATEX_ROWS_ALIGN, 1},
    {"align*", E_DISPLAY, LATEX_ROWS_ALIGN, 0},
    {"alignat", E_DISPLAY, LATEX_ROWS_ALIGN, 3},
    {"alignat*", E_DISPLAY, LATEX_ROWS_ALIGN, 2},
    {"center", E_ALIGN, LAY_CENTER, 0},
    {"comment", E_SKIP, 0u, 0},
    {"description", E_LIST, LAY_DESCRIPTION, 0},
    {"displaymath", E_DISPLAY, LATEX_ROWS_NONE, 0},
    {"document", E_DOCUMENT, 0u, 0},
    {"enumerate", E_LIST, LAY_ENUMERATE, 0},
    {"eqnarray", E_DISPLAY, LATEX_ROWS_ALIGN, 1},
    {"eqnarray*", E_DISPLAY, LATEX_ROWS_ALIGN, 0},
    {"equation", E_DISPLAY, LATEX_ROWS_NONE, 1},
    {"equation*", E_DISPLAY, LATEX_ROWS_NONE, 0},
    {"figure", E_FLOAT, 0u, 0},
    {"figure*", E_FLOAT, 0u, 0},
    {"flalign", E_DISPLAY, LATEX_ROWS_ALIGN, 1},
    {"flalign*", E_DISPLAY, LATEX_ROWS_ALIGN, 0},
    {"flushleft", E_ALIGN, LAY_LEFT, 0},
    {"flushright", E_ALIGN, LAY_RIGHT, 0},
    {"gather", E_DISPLAY, LATEX_ROWS_GATHER, 1},
    {"gather*", E_DISPLAY, LATEX_ROWS_GATHER, 0},
    {"itemize", E_LIST, LAY_ITEMIZE, 0},
    {"lstlisting", E_VERBATIM, 0u, 0},
    {"math", E_MATH, 0u, 0},
    {"minipage", E_WALK, 1u, 0},
    {"minted", E_VERBATIM, 1u, 0},
    {"multline", E_DISPLAY, LATEX_ROWS_GATHER, 1},
    {"multline*", E_DISPLAY, LATEX_ROWS_GATHER, 0},
    {"proof", E_PROOF, 0u, 0},
    {"quotation", E_QUOTE, 1u, 0},
    {"quote", E_QUOTE, 0u, 0},
    {"table", E_FLOAT, 1u, 0},
    {"table*", E_FLOAT, 1u, 0},
    {"tabular", E_TABULAR, 0u, 0},
    {"tabular*", E_TABULAR, 1u, 0},
    {"tabularx", E_TABULAR, 1u, 0},
    {"thebibliography", E_BIBLIOGRAPHY, 0u, 0},
    {"titlepage", E_WALK, 0u, 0},
    {"verbatim", E_VERBATIM, 0u, 0},
    {"verbatim*", E_VERBATIM, 0u, 0},
    {"verse", E_QUOTE, 0u, 0},
};
#define LAY_ENVIRONMENTS (sizeof(s_environments) / sizeof(s_environments[0]))

// the accent `accent` set over the character or group at `at`: the place past it
static unsigned int accent_set(unsigned int accent, unsigned int at, unsigned int to)
{
    unsigned int range[2];
    const unsigned int past = arg_read(at, to, range);
    LayWord *const word = word_open(at);
    if ((word == NULL) || s_lay.quiet)
    {
        return past;
    }
    const int left = word->width;
    walk(range[0], range[1], 1u);
    LayWord *const after = &s_words[s_lay.words - 1u];
    const int base = after->width - left;
    const unsigned int size = s_lay.scope.font.size;
    const CliLatexMetric *const metric = latex_metric(accent);
    const int advance = latex_advance(accent, size);
    // a capital lifts the accent over its height, and an italic base leans it right
    const int lift = (after->height > 430 * (int)size) ? after->height - (430 * (int)size) : 0;
    const int lean = (s_lay.scope.font.shape == LAY_ITALIC) ? 60 * (int)size : 0;
    if (latex_placed_put(&(LatexPlaced){.code = accent,
                                        .size = size,
                                        .x = left + ((base - advance) / 2) + lean,
                                        .y = lift + s_lay.scope.font.raise,
                                        .width = advance,
                                        .role = s_lay.scope.font.role}))
    {
        after->count = g_cli_latex.placed_count - after->first;
        const int top = ((metric != NULL) ? metric->top : 700) * (int)size + lift;
        after->height = (top > after->height) ? top : after->height;
    }
    return past;
}

// the references `keys` from `from` to before `to`, split at commas. Each goes as its number between brackets, with the
// note from `note_from` to before `note_to` after them
static void cite_set(unsigned int from, unsigned int to, unsigned int note_from, unsigned int note_to, unsigned int at)
{
    const char *const text = g_cli_latex.text;
    text_char('[', at);
    unsigned int key = from;
    int first = 1;
    while (key < to)
    {
        const unsigned int start = (unsigned int)EMBED_CALL(cli_text_at_size_classes.end_any, CliTextAtSizeClassesCfg,
                                                            .text = text, .at = key, .size = to, .set = " \t\n");
        const unsigned int end = (unsigned int)EMBED_CALL(cli_text_at_size_classes.to_any, CliTextAtSizeClassesCfg,
                                                          .text = text, .at = start, .size = to, .set = ", \t\n");
        if (end > start)
        {
            if (!first)
            {
                text_char(',', at);
                glue_put(em(LAY_SPACE), em(LAY_STRETCH), em(LAY_SHRINK), 0, 0, at);
            }
            first = 0;
            char keyed[LATEX_NAME] = {0};
            const unsigned int length = (end - start + 2u < LATEX_NAME) ? end - start : LATEX_NAME - 2u;
            keyed[0] = '\x01';
            memor.cpy(&(MemoriaCfg){.dst = keyed + 1, .src = text + start, .bytes = length});
            const char *const value = latex_label_value(keyed, length + 1u);
            const char *const shown = (value != NULL) ? value : "?";
            text_string(shown, (unsigned int)cellul.len(&(CatenaFinitaCfg){.src = shown, .cap = LATEX_NUMBER}), at);
        }
        key = (unsigned int)EMBED_CALL(cli_text_at_size_classes.to_any, CliTextAtSizeClassesCfg, .text = text,
                                       .at = end, .size = to, .set = ",");
        key = (key < to) ? key + 1u : to;
    }
    if (note_to > note_from)
    {
        text_char(',', at);
        glue_put(em(LAY_SPACE), em(LAY_STRETCH), em(LAY_SHRINK), 0, 0, at);
        walk(note_from, note_to, 1u);
    }
    text_char(']', at);
}

// the text from `from` to before `to` set in a scope whose spaces hold its words together, underlined where
// `underlined`
static void kept_set(unsigned int from, unsigned int to, int underlined, unsigned int at)
{
    const LayScope saved = scope_saved();
    s_lay.scope.keep = 1;
    LayWord *const word = word_open(at);
    const int left = (word != NULL) ? word->width : 0;
    walk(from, to, 1u);
    scope_restored(&saved);
    if (!underlined || (s_lay.words == 0u) || s_lay.quiet)
    {
        return;
    }
    LayWord *const after = &s_words[s_lay.words - 1u];
    const int size = (int)s_lay.scope.font.size;
    if (latex_placed_put(&(LatexPlaced){.code = 0u,
                                        .x = left,
                                        .y = -(200 * size),
                                        .width = after->width - left,
                                        .height = LAY_RULE * size,
                                        .role = s_lay.scope.font.role}))
    {
        after->count = g_cli_latex.placed_count - after->first;
        after->depth = (200 * size > after->depth) ? 200 * size : after->depth;
    }
}

// the logo `which` of TeX, LaTeX or LaTeX2e, its letters lowered and raised as the logos set them
static void logo_set(int which, unsigned int at)
{
    if (s_lay.quiet || (word_open(at) == NULL))
    {
        return;
    }
    const LayFont *const font = &s_lay.scope.font;
    const unsigned int size = font->size;
    if (which != 0)
    {
        text_glyph_put('L', size, font->raise, at);
        LayWord *const word = &s_words[s_lay.words - 1u];
        word->width -= 360 * (int)size;
        text_glyph_put('A', (size * 7u + 5u) / 10u, font->raise + (200 * (int)size), at);
        word->width -= 150 * (int)size;
    }
    text_glyph_put('T', size, font->raise, at);
    LayWord *const word = &s_words[s_lay.words - 1u];
    word->width -= 167 * (int)size;
    text_glyph_put('E', size, font->raise - (215 * (int)size), at);
    word->width -= 125 * (int)size;
    text_glyph_put('X', size, font->raise, at);
    if (which == 2)
    {
        text_glyph_put('2', size, font->raise, at);
        glyph_face_put('e', (size * 7u + 5u) / 10u, font->raise - (150 * (int)size), at, text_face(font),
                       text_flags(font) | CLI_PREVIEW_ITALIC);
    }
    s_lay.sf = 1000;
}

// the control symbol whose backslash is at `at`, the byte after it `byte`: the place past it
static unsigned int symbol_read(char byte, unsigned int at, unsigned int to)
{
    const char *const text = g_cli_latex.text;
    const unsigned int past = at + 2u;
    switch (byte)
    {
    case '\\': {
        unsigned int after = ((past < to) && (text[past] == '*')) ? past + 1u : past;
        const unsigned int open = latex_blank_end(after, to);
        if ((open < to) && (text[open] == '['))
        {
            unsigned int range[2];
            after = option_read(after, to, range);
            line_break(at);
            vskip(length_read(range[0], range[1]));
            return after;
        }
        line_break(at);
        return after;
    }
    case ',':
        glue_put(em(167), 0, 0, 0, 1, at);
        return past;
    case ';':
        glue_put(em(278), 0, 0, 0, 1, at);
        return past;
    case ':':
    case '>':
        glue_put(em(222), 0, 0, 0, 1, at);
        return past;
    case '!':
        glue_put(-em(167), 0, 0, 0, 1, at);
        return past;
    case ' ':
    case '\n':
    case '\t':
        s_lay.sf = 1000;
        text_space(at);
        return past;
    case '-':
    case '@':
    case '/':
        return past;
    case '(': {
        const char *const closed =
            cellul.find(&(CatenaFinitaCfg){.src = text + past, .cap = to - past, .other = "\\)", .other_cap = 2u});
        // a place inside the text is far inside what a word holds
        const unsigned int end = (closed != NULL) ? (unsigned int)(closed - text) : to;
        inline_math(past, end, at);
        return (end < to) ? end + 2u : to;
    }
    case '[': {
        const char *const closed =
            cellul.find(&(CatenaFinitaCfg){.src = text + past, .cap = to - past, .other = "\\]", .other_cap = 2u});
        const unsigned int end = (closed != NULL) ? (unsigned int)(closed - text) : to;
        display_set(past, end, LATEX_ROWS_NONE, 0, at);
        return (end < to) ? end + 2u : to;
    }
    case '\'':
        return accent_set(0xB4u, past, to);
    case '`':
        return accent_set(0x2CBu, past, to);
    case '^':
        return accent_set(0x2C6u, past, to);
    case '"':
        return accent_set(0xA8u, past, to);
    case '~':
        return accent_set(0x2DCu, past, to);
    case '=':
        return accent_set(0xAFu, past, to);
    case '.':
        return accent_set(0x2D9u, past, to);
    default:
        text_char((unsigned char)byte, at);
        return past;
    }
}

// the accent of a command of one letter, u, v, H, c, r, b, d and t, 0 where the name is none of them
static unsigned int letter_accent(unsigned int from, unsigned int to)
{
    if (to != from + 1u)
    {
        return 0u;
    }
    switch (g_cli_latex.text[from])
    {
    case 'u':
        return 0x2D8u;
    case 'v':
        return 0x2C7u;
    case 'H':
        return 0xB4u;
    case 'b':
        return 0xAFu;
    default:
        return 0u;
    }
}

// the environment whose \begin starts at `at` set: the place past its \end
static unsigned int environment_read(unsigned int at, unsigned int to, unsigned int depth)
{
    const char *const text = g_cli_latex.text;
    unsigned int name[2];
    const unsigned int after_name = arg_read(latex_name_end(at + 1u, to), to, name);
    unsigned int end = to;
    const unsigned int past = env_end(name[0], name[1], after_name, to, &end);
    const unsigned int found =
        named_found(s_environments, LAY_ENVIRONMENTS, sizeof(s_environments[0]), name[0], name[1]);
    if (found == LAY_ENVIRONMENTS)
    {
        const unsigned int theorem = theorem_found(name[0], name[1]);
        if (theorem != LAY_THEOREMS)
        {
            theorem_set(theorem, after_name, end, at);
            return past;
        }
        const LayScope saved = scope_saved();
        walk(after_name, end, depth + 1u);
        scope_restored(&saved);
        return past;
    }
    const LayEnvironment *const environment = &s_environments[found];
    const LayScope saved = scope_saved();
    switch (environment->handler)
    {
    case E_DOCUMENT:
        s_lay.quiet = 0;
        walk(after_name, end, depth + 1u);
        break;
    case E_ABSTRACT: {
        para_end();
        s_lay.scope.font.size = s_sizes[3];
        s_lay.scope.align = LAY_CENTER;
        s_lay.scope.font.bold = 1u;
        s_lay.no_indent = 1;
        para_open(at);
        s_lay.para_heading = 1;
        text_string("Abstract", 8u, at);
        para_end();
        vskip(em(500));
        s_lay.scope.font.bold = 0u;
        s_lay.scope.align = LAY_JUSTIFY;
        s_lay.scope.left += em(LAY_QUOTE);
        s_lay.scope.width -= 2 * em(LAY_QUOTE);
        walk(after_name, end, depth + 1u);
        para_end();
        vskip(lay_len(LEN_TOPSEP));
        break;
    }
    case E_LIST:
        list_set(environment->value, after_name, end, 0);
        break;
    case E_QUOTE:
        para_end();
        vskip(lay_len(LEN_TOPSEP));
        s_lay.scope.left += em(LAY_QUOTE);
        s_lay.scope.width -= 2 * em(LAY_QUOTE);
        s_lay.no_indent = environment->value == 0u;
        walk(after_name, end, depth + 1u);
        para_end();
        vskip(lay_len(LEN_TOPSEP));
        s_lay.no_indent = 1;
        break;
    case E_ALIGN:
        para_end();
        vskip(lay_len(LEN_TOPSEP));
        s_lay.scope.align = environment->value;
        s_lay.no_indent = 1;
        walk(after_name, end, depth + 1u);
        para_end();
        vskip(lay_len(LEN_TOPSEP));
        s_lay.no_indent = 1;
        break;
    case E_VERBATIM: {
        s_lay.scope.font.family = LAY_MONO;
        unsigned int body = after_name;
        if (environment->value != 0u)
        {
            unsigned int skipped[2];
            body = arg_read(option_read(body, end, skipped), end, skipped);
        }
        unsigned int skipped[2];
        body = (text[name[0]] == 'l') ? option_read(body, end, skipped) : body;
        verbatim_set(body, end, at);
        break;
    }
    case E_SKIP:
        break;
    case E_TABULAR: {
        unsigned int skipped[2];
        unsigned int body = after_name;
        if (environment->value != 0u)
        {
            body = arg_read(body, end, skipped);
        }
        body = option_read(body, end, skipped);
        unsigned int spec[2];
        body = arg_read(body, end, spec);
        tabular_set(spec[0], spec[1], body, end, at);
        break;
    }
    case E_FLOAT: {
        para_end();
        unsigned int skipped[2];
        const unsigned int body = option_read(after_name, end, skipped);
        vskip(lay_len(LEN_INTEXTSEP));
        const unsigned int kind = s_lay.float_kind;
        s_lay.float_kind = environment->value + 1u;
        s_lay.no_indent = 1;
        walk(body, end, depth + 1u);
        para_end();
        s_lay.float_kind = kind;
        vskip(lay_len(LEN_INTEXTSEP));
        s_lay.no_indent = 1;
        break;
    }
    case E_DISPLAY: {
        unsigned int body = after_name;
        if (environment->other >= 2)
        {
            unsigned int skipped[2];
            body = arg_read(body, end, skipped);
        }
        display_set(body, end, environment->value, (environment->other & 1) != 0, at);
        break;
    }
    case E_MATH:
        inline_math(after_name, end, at);
        break;
    case E_PROOF: {
        para_end();
        vskip((lay_len(LEN_TOPSEP) / 2));
        unsigned int note[2];
        const unsigned int body = option_read(after_name, end, note);
        para_open(at);
        s_lay.scope.font.shape = LAY_ITALIC;
        if (note[1] > note[0])
        {
            walk(note[0], note[1], depth + 1u);
        }
        else
        {
            text_string("Proof", 5u, at);
        }
        text_char('.', at);
        s_lay.scope.font.shape = LAY_UPRIGHT;
        s_lay.sf = 1000;
        glue_put(em(LAY_SPACE * 2), 0, 0, 0, 0, at);
        walk(body, end, depth + 1u);
        qed_set(at);
        para_end();
        vskip(lay_len(LEN_TOPSEP));
        s_lay.no_indent = 1;
        break;
    }
    case E_BIBLIOGRAPHY: {
        unsigned int widest[2];
        const unsigned int body = arg_read(after_name, end, widest);
        heading_set(1u, 0, 0u, 0u, "References", at);
        // the margin fits the widest label between its brackets, and a label's space
        int margin = latex_advance('[', s_lay.scope.font.size) + latex_advance(']', s_lay.scope.font.size);
        for (unsigned int walk_at = widest[0]; walk_at < widest[1]; walk_at += 1u)
        {
            margin += latex_advance((unsigned char)text[walk_at], s_lay.scope.font.size);
        }
        list_set(LAY_BIBLIOGRAPHY, body, end, margin + lay_len(LEN_LABELSEP));
        break;
    }
    default: {
        unsigned int skipped[2];
        unsigned int body = option_read(after_name, end, skipped);
        body = (environment->value != 0u) ? arg_read(body, end, skipped) : body;
        walk(body, end, depth + 1u);
        break;
    }
    }
    scope_restored(&saved);
    return past;
}

// the command whose backslash is at `at` set: the place past it and its arguments
static unsigned int command_read(unsigned int at, unsigned int to, unsigned int depth)
{
    const char *const text = g_cli_latex.text;
    if (at + 1u >= to)
    {
        return to;
    }
    const unsigned int name = at + 1u;
    const unsigned int name_end = latex_name_end(name, to);
    if (!ascii.in(&(AsciiCfg){.type = MMGR_ASCII_ALPHA, .byte = (embed_u8)text[name]}))
    {
        return symbol_read(text[name], at, to);
    }
    // the spaces after a control word go
    const unsigned int after = latex_blank_end(name_end, to);
    if (range_named(name, name_end, "begin"))
    {
        return environment_read(at, to, depth);
    }
    if (range_named(name, name_end, "end"))
    {
        unsigned int skipped[2];
        return arg_read(name_end, to, skipped);
    }
    const unsigned int accent = letter_accent(name, name_end);
    if (accent != 0u)
    {
        return accent_set(accent, name_end, to);
    }
    const unsigned int found = named_found(s_commands, LAY_COMMANDS, sizeof(s_commands[0]), name, name_end);
    const unsigned int length = (found == LAY_COMMANDS) ? length_named(name, name_end) : LAY_LENGTHS;
    if (length < LAY_LENGTHS)
    {
        return length_assigned(length, name_end, to);
    }
    if (found == LAY_COMMANDS)
    {
        unsigned int kind = 0u;
        const unsigned int code = latex_symbol(text + name, name_end - name, &kind);
        if ((code != 0u) && !s_lay.quiet)
        {
            // a symbol of math in the text sets as a formula of its own
            inline_math(at, name_end, at);
            return after;
        }
        if (!s_lay.quiet)
        {
            // a name the layout does not know shows as the text writes it, in the signal's color
            const LayScope saved = scope_saved();
            s_lay.scope.font.role = CLI_PREVIEW_ROLE_SIGNAL;
            s_lay.scope.font.family = LAY_MONO;
            text_char('\\', at);
            for (unsigned int walk_at = name; walk_at < name_end; walk_at += 1u)
            {
                text_char((unsigned char)text[walk_at], at);
            }
            scope_restored(&saved);
        }
        return after;
    }
    const LayCommand *const command = &s_commands[found];
    const int starred = (name_end < to) && (text[name_end] == '*');
    const unsigned int args_at = starred ? name_end + 1u : name_end;
    unsigned int range[2];
    unsigned int option[2];
    LayFont *const font = &s_lay.scope.font;
    switch (command->handler)
    {
    case T_FAMILY:
    case T_SERIES:
    case T_SHAPE:
    case T_NORMAL:
    case T_EMPH: {
        LayFont changed = *font;
        if (command->handler == T_FAMILY)
        {
            changed.family = (unsigned int)command->value;
        }
        else if (command->handler == T_SERIES)
        {
            changed.bold = (unsigned int)command->value;
        }
        else if (command->handler == T_SHAPE)
        {
            changed.shape = (unsigned int)command->value;
        }
        else if (command->handler == T_EMPH)
        {
            changed.shape = (changed.shape == LAY_ITALIC) ? LAY_UPRIGHT : LAY_ITALIC;
        }
        else
        {
            changed.family = LAY_ROMAN;
            changed.bold = 0u;
            changed.shape = LAY_UPRIGHT;
        }
        if (!command->arg)
        {
            *font = changed;
            return after;
        }
        const unsigned int past = arg_read(args_at, to, range);
        const LayScope saved = scope_saved();
        *font = changed;
        walk(range[0], range[1], depth + 1u);
        scope_restored(&saved);
        return past;
    }
    case T_OLD:
        font->family = (command->value == 4) ? LAY_SANS : ((command->value == 5) ? LAY_MONO : LAY_ROMAN);
        font->bold = (command->value == 1) ? 1u : 0u;
        font->shape = ((command->value == 2) || (command->value == 3))
                          ? LAY_ITALIC
                          : ((command->value == 6) ? LAY_CAPS : LAY_UPRIGHT);
        return after;
    case T_SIZE:
        // a size's place is below ten, and a size command sets the class's baselineskip for it
        font->size = s_sizes[(unsigned int)command->value];
        s_lay.scope.len[LEN_BASELINESKIP] = (int)s_lay.class_of->skips[(unsigned int)command->value] * LATEX_MILLI;
        s_lay.scope.baseline_size = font->size;
        return after;
    case T_SECTION: {
        unsigned int short_title[2];
        const unsigned int past = arg_read(option_read(args_at, to, short_title), to, range);
        heading_set((unsigned int)command->value, !starred, range[0], range[1], NULL, at);
        return past;
    }
    case T_TITLE: {
        unsigned int short_title[2];
        const unsigned int past = arg_read(option_read(args_at, to, short_title), to, range);
        // a part is one of three
        const unsigned int part = (unsigned int)command->value;
        s_lay.part_from[part] = range[0];
        s_lay.part_to[part] = range[1];
        s_lay.part_had[part] = 1;
        return past;
    }
    case T_MAKETITLE:
        title_set(at);
        return after;
    case T_PAR:
        para_end();
        return after;
    case T_NOINDENT:
        para_end();
        s_lay.no_indent = 1;
        return after;
    case T_INDENT:
        glue_put(lay_len(LEN_PARINDENT), 0, 0, 0, 1, at);
        return after;
    case T_BREAK:
        line_break(at);
        return after;
    case T_HSKIP:
        glue_put(command->value * (int)font->size, 0, 0, 0, 0, at);
        return after;
    case T_HFILL:
        glue_put(0, 0, 0, 1, 0, at);
        return after;
    case T_HSPACE: {
        const unsigned int past = arg_read(args_at, to, range);
        glue_put(length_read(range[0], range[1]), 0, 0, 0, starred, at);
        return past;
    }
    case T_VSPACE: {
        const unsigned int past = arg_read(args_at, to, range);
        para_end();
        vskip(length_read(range[0], range[1]));
        return past;
    }
    case T_VSKIP:
        para_end();
        vskip(em(command->value));
        return after;
    case T_CHAR:
        // a character's code is a code point
        text_char((unsigned int)command->value, at);
        return after;
    case T_SPACE:
        text_space(at);
        return after;
    case T_LOGO:
        logo_set(command->value, at);
        return after;
    case T_FOOTNOTE: {
        unsigned int marked[2];
        const unsigned int past = arg_read(option_read(args_at, to, marked), to, range);
        if (s_lay.notes < LAY_NOTES)
        {
            s_lay.note_from[s_lay.notes] = range[0];
            s_lay.note_to[s_lay.notes] = range[1];
            // the mark goes in the open word, or in the word that it opens
            s_lay.note_word[s_lay.notes] =
                s_lay.para_open ? (s_lay.word_open ? s_lay.words - 1u : s_lay.words) : LATEX_NONE;
            s_lay.note_page[s_lay.notes] = s_lay.para_open ? LATEX_NONE : s_lay.page;
            s_lay.notes += 1u;
        }
        char number[LATEX_NUMBER];
        number_written(s_lay.notes, 0u, number);
        number_set(number);
        const unsigned int size = (font->size * 7u + 5u) / 10u;
        const unsigned int length = (unsigned int)cellul.len(&(CatenaFinitaCfg){.src = number, .cap = LATEX_NUMBER});
        for (unsigned int place = 0u; place < length; place += 1u)
        {
            text_glyph_put((unsigned char)number[place], size, font->raise + (LAY_RISE * (int)font->size), at);
        }
        return past;
    }
    case T_LABEL: {
        const unsigned int past = arg_read(args_at, to, range);
        latex_label_put(text + range[0], range[1] - range[0]);
        return past;
    }
    case T_REF: {
        const unsigned int past = arg_read(args_at, to, range);
        const char *const value = (command->value == 2) ? "1" : latex_label_value(text + range[0], range[1] - range[0]);
        const char *const shown = (value != NULL) ? value : "??";
        if (command->value == 1)
        {
            text_char('(', at);
        }
        text_string(shown, (unsigned int)cellul.len(&(CatenaFinitaCfg){.src = shown, .cap = LATEX_NUMBER}), at);
        if (command->value == 1)
        {
            text_char(')', at);
        }
        return past;
    }
    case T_CITE: {
        const unsigned int past = arg_read(option_read(args_at, to, option), to, range);
        cite_set(range[0], range[1], option[0], option[1], at);
        return past;
    }
    case T_URL:
    case T_HREF: {
        unsigned int address[2];
        unsigned int past = arg_read(args_at, to, address);
        if (command->handler == T_HREF)
        {
            past = arg_read(past, to, range);
        }
        const LayScope saved = scope_saved();
        font->link = text_put(text + address[0], address[1] - address[0]);
        font->link_length = address[1] - address[0];
        font->role = CLI_PREVIEW_ROLE_LINK;
        if (command->handler == T_HREF)
        {
            walk(range[0], range[1], depth + 1u);
        }
        else
        {
            font->family = LAY_MONO;
            for (unsigned int walk_at = address[0]; walk_at < address[1]; walk_at += 1u)
            {
                text_char((unsigned char)text[walk_at], at);
            }
        }
        scope_restored(&saved);
        return past;
    }
    case T_SKIP: {
        unsigned int past = option_read(args_at, to, option);
        for (int arg = 0; arg < command->value; arg += 1)
        {
            past = option_read(arg_read(past, to, range), to, option);
        }
        return past;
    }
    case T_CLASS: {
        const unsigned int past = arg_read(option_read(args_at, to, option), to, range);
        class_read(option[0], option[1]);
        return past;
    }
    case T_PACKAGE: {
        const unsigned int past = arg_read(option_read(args_at, to, option), to, range);
        for (unsigned int walk_at = range[0]; walk_at < range[1];)
        {
            unsigned int key[2];
            unsigned int value[2];
            walk_at = option_next(walk_at, range[1], key, value);
            if (range_named(key[0], key[1], "geometry"))
            {
                geometry_read(option[0], option[1]);
            }
            else if (range_named(key[0], key[1], "setspace"))
            {
                spacing_read(option[0], option[1]);
            }
        }
        return past;
    }
    case T_GEOMETRY: {
        const unsigned int past = arg_read(args_at, to, range);
        geometry_read(range[0], range[1]);
        return past;
    }
    case T_DEFINE: {
        // The expansion keeps a definition of \arraystretch alone in the text. Its body sets the stretch of the
        // rows in the scope now, and the end of the group gives the stretch before it back
        unsigned int value[2];
        const unsigned int past = arg_read(arg_read(args_at, to, range), to, value);
        const int thousandths = thousandths_of(text, value[0], value[1]);
        s_lay.scope.array_stretch = (thousandths > 0) ? thousandths : 1000;
        return past;
    }
    case T_NEWGEOMETRY: {
        // \newgeometry and \restoregeometry end the page, as the geometry package ends it. A page with nothing on it
        // takes the new block at once. The command \newgeometry keeps the paper and reads its options anew. The command
        // \restoregeometry puts back the block that the document began with
        const unsigned int past = (command->value == 0) ? arg_read(args_at, to, range) : after;
        para_end();
        if (!s_lay.page_fresh && !s_lay.no_pages)
        {
            page_next();
            notes_flush(0);
        }
        int *const len = s_lay.scope.len;
        if (command->value == 0)
        {
            const int paper_width = len[LEN_PAPERWIDTH];
            const int paper_height = len[LEN_PAPERHEIGHT];
            s_lay.geometry = (LayGeometry){0};
            geometry_read(range[0], range[1]);
            len[LEN_PAPERWIDTH] = paper_width;
            len[LEN_PAPERHEIGHT] = paper_height;
            geometry_apply();
        }
        else
        {
            for (unsigned int at_length = 0u; at_length < LAY_BLOCK_LENGTHS; at_length += 1u)
            {
                len[s_block_lengths[at_length]] = s_lay.block_first[at_length];
            }
        }
        block_set();
        s_lay.pen = s_lay.page_top + s_lay.text_top;
        return past;
    }
    case T_SETLENGTH: {
        unsigned int value[2];
        const unsigned int past = arg_read(arg_read(args_at, to, range), to, value);
        unsigned int name_at = latex_blank_end(range[0], range[1]);
        name_at = ((name_at < range[1]) && (text[name_at] == '\\')) ? name_at + 1u : name_at;
        const unsigned int named = length_named(name_at, latex_name_end(name_at, range[1]));
        if (named < LAY_LENGTHS)
        {
            const int length = length_read(value[0], value[1]);
            length_set(named, (command->value == 1) ? lay_len(named) + length : length);
        }
        return past;
    }
    case T_SPREAD: {
        const unsigned int past = arg_read(args_at, to, range);
        stretch_set(thousandths_read(range[0], range[1]));
        return past;
    }
    case T_SPACING:
        stretch_set((command->value == 2) ? s_lay.class_of->doubled
                                          : ((command->value == 1) ? s_lay.class_of->onehalf : 1000));
        return after;
    case T_PAGESTYLE: {
        const unsigned int past = arg_read(args_at, to, range);
        const int numbered = !range_named(range[0], range[1], "empty");
        s_lay.this_page_numbered = numbered;
        s_lay.page_numbered = (command->value == 0) ? numbered : s_lay.page_numbered;
        return past;
    }
    case T_NEWPAGE: {
        const unsigned int past = option_read(args_at, to, option);
        para_end();
        if (!s_lay.page_fresh && !s_lay.no_pages)
        {
            page_next();
            notes_flush(0);
        }
        return past;
    }
    case T_SKIPAMOUNT:
        para_end();
        // a length's number is below LAY_LENGTHS
        vskip(lay_len((unsigned int)command->value));
        return after;
    case T_APPENDIX:
        s_lay.appendix = 1;
        s_lay.section[1] = 0u;
        return after;
    case T_ITEM:
    case T_BIBITEM: {
        unsigned int past = option_read(args_at, to, option);
        if (command->handler == T_BIBITEM)
        {
            past = arg_read(past, to, range);
            item_set(option[1] > option[0], option[0], option[1], at);
            char keyed[LATEX_NAME] = {0};
            const unsigned int length = (range[1] - range[0] + 2u < LATEX_NAME) ? range[1] - range[0] : LATEX_NAME - 2u;
            keyed[0] = '\x01';
            memor.cpy(&(MemoriaCfg){.dst = keyed + 1, .src = text + range[0], .bytes = length});
            latex_label_put(keyed, length + 1u);
            return latex_blank_end(past, to);
        }
        item_set(option[1] > option[0], option[0], option[1], at);
        return latex_blank_end(past, to);
    }
    case T_VERB: {
        if (args_at >= to)
        {
            return to;
        }
        const char delimiter[2] = {text[args_at], '\0'};
        const unsigned int close =
            (unsigned int)EMBED_CALL(cli_text_at_size_classes.to_any, CliTextAtSizeClassesCfg, .text = text,
                                     .at = args_at + 1u, .size = to, .set = delimiter);
        const LayScope saved = scope_saved();
        font->family = LAY_MONO;
        font->bold = 0u;
        font->shape = LAY_UPRIGHT;
        for (unsigned int walk_at = args_at + 1u; walk_at < close; walk_at += 1u)
        {
            text_char((unsigned char)text[walk_at], at);
        }
        scope_restored(&saved);
        return (close < to) ? close + 1u : to;
    }
    case T_SCRIPT: {
        const unsigned int past = arg_read(args_at, to, range);
        const LayScope saved = scope_saved();
        const int base = (int)font->size;
        font->size = (font->size * 7u + 5u) / 10u;
        font->raise += (command->value > 0) ? LAY_RISE * base : -(LAY_FALL * base);
        walk(range[0], range[1], depth + 1u);
        scope_restored(&saved);
        return past;
    }
    case T_MBOX: {
        unsigned int past = option_read(args_at, to, option);
        past = option_read(past, to, option);
        past = arg_read(past, to, range);
        kept_set(range[0], range[1], 0, at);
        return past;
    }
    case T_UNDERLINE: {
        const unsigned int past = arg_read(args_at, to, range);
        kept_set(range[0], range[1], 1, at);
        return past;
    }
    case T_NEWTHEOREM:
        return theorem_defined(name_end, to);
    case T_THEOREMSTYLE: {
        const unsigned int past = arg_read(args_at, to, range);
        s_lay.theorem_style = range_named(range[0], range[1], "definition")
                                  ? LAY_DEFINITION
                                  : (range_named(range[0], range[1], "remark") ? LAY_REMARK : LAY_PLAIN);
        return past;
    }
    case T_CAPTION: {
        const unsigned int past = arg_read(option_read(args_at, to, option), to, range);
        para_end();
        vskip(em(1000));
        const int table = s_lay.float_kind == 2u;
        unsigned int *const counter = table ? &s_lay.table : &s_lay.figure;
        *counter += 1u;
        char number[LATEX_NUMBER];
        number_written(*counter, 0u, number);
        number_set(number);
        s_lay.no_indent = 1;
        para_open(at);
        s_lay.para_caption = 1;
        text_string(table ? "Table" : "Figure", table ? 5u : 6u, at);
        glue_put(em(LAY_SPACE), 0, 0, 0, 1, at);
        text_string(number, (unsigned int)cellul.len(&(CatenaFinitaCfg){.src = number, .cap = LATEX_NUMBER}), at);
        text_char(':', at);
        s_lay.sf = 1000;
        text_space(at);
        walk(range[0], range[1], depth + 1u);
        para_end();
        vskip(em(500));
        return past;
    }
    case T_GRAPHIC: {
        const unsigned int past = arg_read(option_read(args_at, to, option), to, range);
        graphic_set(option[0], option[1], range[0], range[1], at);
        return past;
    }
    case T_ALIGN:
        s_lay.scope.align = (unsigned int)command->value;
        return after;
    case T_ENSUREMATH: {
        const unsigned int past = arg_read(args_at, to, range);
        inline_math(range[0], range[1], at);
        return past;
    }
    case T_AND:
        glue_put(em(4000), 0, 0, 0, 0, at);
        return after;
    case T_QED:
        qed_set(at);
        return after;
    case T_COLOR: {
        unsigned int color[2];
        unsigned int past = option_read(args_at, to, option);
        past = arg_read(past, to, color);
        past = arg_read(past, to, range);
        walk(range[0], range[1], depth + 1u);
        return past;
    }
    default:
        return after;
    }
}

// the text from `from` to before `to` set, `depth` groups deep
static void walk(unsigned int from, unsigned int to, unsigned int depth)
{
    if (depth >= LATEX_DEPTH)
    {
        return;
    }
    const char *const text = g_cli_latex.text;
    unsigned int at = from;
    while (at < to)
    {
        const unsigned int next =
            (unsigned int)EMBED_CALL(cli_text_at_size_classes.to_any, CliTextAtSizeClassesCfg, .text = text, .at = at,
                                     .size = to, .set = "\\{}$%~ \t\n\x1f-`'\"");
        while (at < next)
        {
            unsigned long long bytes = 1ULL;
            const unsigned int code =
                EMBED_CALL(utf8_at.character, Utf8AtCfg, .text = text, .at = at, .size = next, .length = &bytes);
            if (!s_lay.quiet)
            {
                text_char(code, at);
            }
            // a character is at max four bytes
            at += (unsigned int)bytes;
        }
        if (at >= to)
        {
            return;
        }
        const char byte = text[at];
        switch (byte)
        {
        case ' ':
        case '\t':
            text_space(at);
            at = (unsigned int)EMBED_CALL(cli_text_at_size_classes.end_any, CliTextAtSizeClassesCfg, .text = text,
                                          .at = at, .size = to, .set = " \t");
            break;
        case '\n':
        case '\x1f': {
            unsigned int after = at + 1u;
            if (byte == '\x1f')
            {
                after = ((after < to) && (text[after] == '\n')) ? after + 1u : after;
            }
            after = (unsigned int)EMBED_CALL(cli_text_at_size_classes.end_any, CliTextAtSizeClassesCfg, .text = text,
                                             .at = after, .size = to, .set = " \t");
            const int blank = (after < to) && (text[after] == '\n');
            if (blank)
            {
                para_end();
                after = (unsigned int)EMBED_CALL(cli_text_at_size_classes.end_any, CliTextAtSizeClassesCfg,
                                                 .text = text, .at = after, .size = to, .set = " \t\n");
            }
            else if (byte == '\n')
            {
                text_space(at);
            }
            at = after;
            break;
        }
        case '%':
            at = (unsigned int)EMBED_CALL(cli_text_at_size_classes.to_any, CliTextAtSizeClassesCfg, .text = text,
                                          .at = at, .size = to, .set = "\n");
            at = (at < to) ? at + 1u : to;
            break;
        case '{': {
            const unsigned int close = latex_group_end(at, to);
            const LayScope saved = scope_saved();
            walk(at + 1u, close, depth + 1u);
            scope_restored(&saved);
            at = (close < to) ? close + 1u : to;
            break;
        }
        case '}':
            at += 1u;
            break;
        case '$': {
            const int display = (at + 1u < to) && (text[at + 1u] == '$');
            const unsigned int open = display ? at + 2u : at + 1u;
            unsigned int close = open;
            for (;;)
            {
                close = (unsigned int)EMBED_CALL(cli_text_at_size_classes.to_any, CliTextAtSizeClassesCfg, .text = text,
                                                 .at = close, .size = to, .set = "$\\");
                if ((close >= to) || (text[close] == '$'))
                {
                    break;
                }
                close += 2u;
            }
            if (display)
            {
                display_set(open, close, LATEX_ROWS_NONE, 0, at);
                at = (close + 2u <= to) ? close + 2u : to;
            }
            else
            {
                inline_math(open, close, at);
                at = (close < to) ? close + 1u : to;
            }
            break;
        }
        case '~':
            glue_put(em(LAY_SPACE), em(LAY_STRETCH), em(LAY_SHRINK), 0, 1, at);
            at += 1u;
            break;
        case '-': {
            const unsigned int run = (unsigned int)EMBED_CALL(cli_text_at_size_classes.end_any, CliTextAtSizeClassesCfg,
                                                              .text = text, .at = at, .size = to, .set = "-");
            const unsigned int count = run - at;
            const unsigned int taken = (count >= 3u) ? 3u : count;
            text_char((taken == 3u) ? 0x2014u : ((taken == 2u) ? 0x2013u : '-'), at);
            at += taken;
            break;
        }
        case '`': {
            const int twice = (at + 1u < to) && (text[at + 1u] == '`');
            text_char(twice ? 0x201Cu : 0x2018u, at);
            at += twice ? 2u : 1u;
            break;
        }
        case '\'': {
            const int twice = (at + 1u < to) && (text[at + 1u] == '\'');
            text_char(twice ? 0x201Du : 0x2019u, at);
            at += twice ? 2u : 1u;
            break;
        }
        case '"':
            text_char(0x201Du, at);
            at += 1u;
            break;
        default:
            at = command_read(at, to, depth);
            break;
        }
    }
}

// The layout's passes over the expanded text from the start. The article class sets its lengths on letter paper, and
// the preamble reads quietly where the text has a document environment. Then the document sets out on its pages, the
// footnotes go to their pages' feet, and the last page closes
static void pass_run(void)
{
    const unsigned int length = g_cli_latex.length;
    // the face's space at a size of a thousand, in thousandths of an em
    s_space = text_advance(' ', 1000u, LATEX_FACE_SANS, 0u) / 1000;
    s_lay.scope = (LayScope){.align = LAY_JUSTIFY, .stretch = 1000, .array_stretch = 1000};
    s_lay.scope.len[LEN_PAPERWIDTH] = (85 * LAY_INCH) / 10;
    s_lay.scope.len[LEN_PAPERHEIGHT] = 11 * LAY_INCH;
    class_lengths(0u);
    class_page();
    s_lay.scope.font = (LayFont){.family = LAY_ROMAN, .size = s_sizes[LAY_NORMAL], .role = CLI_PREVIEW_ROLE_TEXT};
    s_lay.page_numbered = 1;
    g_cli_latex.placed_count = 0u;
    const char *const begun = cellul.find(&(CatenaFinitaCfg){
        .src = g_cli_latex.text,
        .cap = length,
        .other = "\\begin{document}",
        .other_cap = 16u,
    });
    // a place inside the text is far inside what a word holds
    const unsigned int start = (begun != NULL) ? (unsigned int)(begun - g_cli_latex.text) : 0u;
    s_lay.quiet = 1;
    s_lay.no_pages = 1;
    walk(0u, start, 0u);
    para_end();
    s_lay.quiet = 0;
    s_lay.no_pages = 0;
    page_begin();
    s_lay.no_indent = 1;
    walk(start, length, 0u);
    para_end();
    notes_flush(1);
    page_close();
}

// the pass begun: the state cleared, its items set to `laid`
static void pass_begun(LayLaid *laid, int writing, unsigned int first_line)
{
    // the state is a few kilobytes of counters and tables, cleared by a copy of a zeroed one
    static const LayState s_cleared;
    s_lay = s_cleared;
    s_lay.laid = laid;
    s_lay.writing = writing;
    s_lay.first_line = first_line;
    g_cli_latex.writing = writing;
    memor.cpy(&(MemoriaCfg){.dst = g_cli_latex.number, .src = "", .bytes = 1u});
}

// the movable cell `cell` released, none where it is NULL
static void cell_released(const CarcerMovableEntry *cell)
{
    if (cell != NULL)
    {
        (void)g_platform_guard->movable_buf_release(cell, g_cli_preview_owner);
    }
}

int cli_preview_latex_layout(const CliPreviewLatexCfg *args)
{
    CliPreviewItems *const items = args->items;
    // a text the preview sets out is far shorter than four gigabytes. Thus its places are words
    const unsigned int source_length = (args->length < 0xfffffff0ULL) ? (unsigned int)args->length : 0xfffffff0u;
    latex_definitions_read(args->text, source_length);
    // the expansion counted, then written into a temporary cell of its size with an end after it
    const unsigned long long expanded_length = latex_expanded(args->text, source_length, NULL);
    char *const expanded = g_platform_guard->temporary_buf_alloc(expanded_length + 1ULL, g_cli_preview_owner);
    if (expanded == NULL)
    {
        return 0;
    }
    (void)latex_expanded(args->text, source_length, expanded);
    expanded[expanded_length] = '\0';
    g_cli_latex.text = expanded;
    // the expansion is no longer than the source's bytes and its macros' bodies, far inside a word
    g_cli_latex.length = (unsigned int)expanded_length;
    // the first pass reads the labels, then sorts them once, the first of two with one key kept
    g_cli_latex.recording = 1;
    g_cli_latex.labels = 0u;
    LayLaid recorded = {NULL, items->items, NULL, items->blocks, NULL, items->text_bytes, items->height};
    pass_begun(&recorded, 0, args->first_line);
    pass_run();
    g_cli_latex.recording = 0;
    EMBED_CALL(cli_sort, CliSortCfg, .base = g_cli_latex.label, .count = g_cli_latex.labels,
               .size = sizeof(g_cli_latex.label[0]), .order = label_order);
    unsigned int kept = 0u;
    for (unsigned int at = 0u; at < g_cli_latex.labels; at += 1u)
    {
        if ((kept == 0u) || (label_order(&g_cli_latex.label[kept - 1u], &g_cli_latex.label[at]) != 0))
        {
            g_cli_latex.label[kept] = g_cli_latex.label[at];
            kept += 1u;
        }
    }
    g_cli_latex.labels = kept;
    // the count pass over the counts the items have, writing nothing
    LayLaid counted = {NULL, items->items, NULL, items->blocks, NULL, items->text_bytes, items->height};
    pass_begun(&counted, 0, args->first_line);
    pass_run();
    // the write pass positions into this call's cells, the items carried before copied out of their cells first
    const unsigned long long item_bytes = CLI_PREVIEW_ITEM_AT(counted.items);
    const unsigned long long cell_bytes = item_bytes + ((unsigned long long)counted.blocks * sizeof(CliPreviewBlock));
    unsigned char *const positioning =
        (cell_bytes != 0ULL) ? g_platform_guard->temporary_buf_alloc(cell_bytes, g_cli_preview_owner) : NULL;
    char *const positioning_text = (counted.text_bytes != 0u)
                                       ? g_platform_guard->temporary_buf_alloc(counted.text_bytes, g_cli_preview_owner)
                                       : NULL;
    if (((cell_bytes != 0ULL) && (positioning == NULL)) || ((counted.text_bytes != 0u) && (positioning_text == NULL)))
    {
        g_platform_guard->buf_release(positioning, g_cli_preview_owner);
        g_platform_guard->buf_release(positioning_text, g_cli_preview_owner);
        g_platform_guard->buf_release(expanded, g_cli_preview_owner);
        return 0;
    }
    LayLaid positioned = {(CliPreviewItem *)(void *)positioning,
                          items->items,
                          (positioning != NULL) ? (CliPreviewBlock *)(void *)(positioning + item_bytes) : NULL,
                          items->blocks,
                          positioning_text,
                          items->text_bytes,
                          items->height};
    if (items->items != 0u)
    {
        (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){
            .cell = items->cell, .offset = 0u, .dst = positioned.item, .bytes = CLI_PREVIEW_ITEM_AT(items->items)});
    }
    if (items->blocks != 0u)
    {
        (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){.cell = items->cell,
                                                                     .offset = items->block_at,
                                                                     .dst = positioned.block,
                                                                     .bytes = items->blocks * sizeof(CliPreviewBlock)});
    }
    if (items->text_bytes != 0u)
    {
        (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){
            .cell = items->text_cell, .offset = 0u, .dst = positioned.text, .bytes = items->text_bytes});
    }
    pass_begun(&positioned, 1, args->first_line);
    pass_run();
    // the column of pages ends a gap under the last page
    const unsigned int pages = s_lay.page + 1u;
    const int foot = px(page_top_of(pages));
    positioned.height = (foot > positioned.height) ? foot : positioned.height;
    // the cells the items are in, written once, the cells they were in before released
    const CarcerMovableEntry *const cell =
        (cell_bytes != 0ULL) ? g_platform_guard->movable_buf_alloc(cell_bytes, g_cli_preview_owner) : NULL;
    const CarcerMovableEntry *const text_cell =
        (counted.text_bytes != 0u) ? g_platform_guard->movable_buf_alloc(counted.text_bytes, g_cli_preview_owner)
                                   : NULL;
    const int stored = ((cell_bytes == 0ULL) || (cell != NULL)) && ((counted.text_bytes == 0u) || (text_cell != NULL));
    if (stored)
    {
        if (cell != NULL)
        {
            (void)g_platform_guard->movable_buf_write(
                &(CarcerMovableCfg){.cell = cell, .offset = 0u, .src = positioning, .bytes = cell_bytes});
        }
        if (text_cell != NULL)
        {
            (void)g_platform_guard->movable_buf_write(&(CarcerMovableCfg){
                .cell = text_cell, .offset = 0u, .src = positioning_text, .bytes = counted.text_bytes});
        }
        cell_released(items->cell);
        cell_released(items->text_cell);
        *items = (CliPreviewItems){.cell = cell,
                                   .items = positioned.items,
                                   .block_at = item_bytes,
                                   .blocks = positioned.blocks,
                                   .text_cell = text_cell,
                                   .text_bytes = positioned.text_bytes,
                                   .height = positioned.height,
                                   .page_width = px(s_lay.paper_width),
                                   .page_height = px(s_lay.paper_height),
                                   .page_gap = px(LAY_PAGE_GAP),
                                   .pages = pages};
    }
    else
    {
        cell_released(cell);
        cell_released(text_cell);
    }
    g_platform_guard->buf_release(positioning, g_cli_preview_owner);
    g_platform_guard->buf_release(positioning_text, g_cli_preview_owner);
    g_platform_guard->buf_release(expanded, g_cli_preview_owner);
    return stored;
}
