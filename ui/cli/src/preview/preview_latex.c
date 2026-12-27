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
// the tree. Each face's own advances measure its glyphs (preview_latex.c).
//
// The layout runs three times. The first pass reads the labels and their numbers, and sorts them once. The second
// counts the items, the blocks and the text's bytes. The third writes them into cells taken at those counts, and once
// into movable cells with the size of what they carry.
//
// Every place is in the layout's unit until an item takes it: a thousandth of a hundredth of a point. An item's places
// and sizes are in hundredths of a point
#include "preview_latex.h"
#include "../../../../includes/base/sort/sort.h"
#include "../../../../includes/graphics/font/font_families.h"
#include "../../../../includes/program/command_line/command_line_base_calls.h"
#include "../../../../includes/program/plugins/plugins.h"
#include "../../../../includes/text/text.h"
#include "../../../../includes/text/utf8/utf8.h"
#include "latex_faces.h"
#include "latex_metrics.h"
#include "latex_pictures.h"
#include "latex_symbols.h"
#include "preview.h"

#include "ascii_persona_bitorum/ascii_persona_bitorum.h"

// the byte that the expansion writes before the newline that a comment ends. The layout counts the line and sets no
// space for it
#define LATEX_JOIN '\x1f'

// An item's places and sizes are in hundredths of a TeX point, the unit of the page. The layout's places are in
// thousandths of that unit. LATEX_BODY is ten points in that unit, the length that the layout reads a point, an inch or
// a millimeter against
#define LATEX_MILLI 1000
#define LATEX_BODY 1000u

// the bounds of the tables: the glyphs and rules placed on a line at once. Then the bytes of a name and of a label's
// number. Then the labels, the macros, how deep an expansion or a formula goes, and the arguments of a macro
#define LATEX_PLACED 8192u
#define LATEX_NAME 48u
#define LATEX_NUMBER 24u
#define LATEX_LABELS 1024u
#define LATEX_MACROS 512u
#define LATEX_DEPTH 32u
#define LATEX_ARGS 9u
// the files that \input, \include and \InputIfFileExists read in one layout, and how deep one file reads another
#define LATEX_INCLUDES 256u
#define LATEX_INCLUDE_DEPTH 8u
// the bytes of a needle of \begin{name} or \end{name}. A search reads its needle a word at a time. The array thus
// holds eight bytes past the bytes it gives the search
#define LATEX_NEEDLE (LATEX_NAME + 24u)
// no place, and no character
#define LATEX_NONE 0xffffffffu

// the styles of math, as TeX names them: display, text, script and scriptscript
#define LATEX_DISPLAY 0u
#define LATEX_TEXT 1u
#define LATEX_SCRIPT 2u
#define LATEX_SCRIPTSCRIPT 3u

// the alphabets, each its row of cli_latex_alphabets
#define LATEX_UPRIGHT 0u
#define LATEX_ITALIC 1u
#define LATEX_BOLD 2u
#define LATEX_BOLD_ITALIC 3u
#define LATEX_SCRIPT_LETTERS 4u
#define LATEX_BOLD_SCRIPT 5u
#define LATEX_FRAKTUR 6u
#define LATEX_BOLD_FRAKTUR 7u
#define LATEX_DOUBLE_STRUCK 8u
#define LATEX_SANS 9u
#define LATEX_SANS_BOLD 10u
#define LATEX_SANS_ITALIC 11u
#define LATEX_SANS_BOLD_ITALIC 12u
#define LATEX_MONOSPACE 13u
// the alphabet that math takes for its letters by default: Latin and small Greek italic, capital Greek upright
#define LATEX_MATH_DEFAULT 14u

// One glyph or rule placed in a box: its character, 0 for a rule, and the glyph's em in pixels. Then its left, and
// the baseline of a glyph or the foot of a rule, from the box's left and baseline, up positive. Then a glyph's advance
// or a rule's width, a rule's height, its color role and the address of the link it is in. Last, the face of the
// window that draws a glyph of the text, LATEX_FACE_SANS, LATEX_FACE_SERIF or LATEX_FACE_CODE, and its
// CLI_PREVIEW_BOLD and CLI_PREVIEW_ITALIC flags. A glyph with face 0 is in the math face, and all places are in
// thousandths of a pixel.
//
// A rule with the flags LATEX_PLACED_PICTURE is a graphic: its link is the path of its file, and its size the page
// there. One with LATEX_PLACED_FRAME is a graphic whose file gives no size, and shows as an empty box
#define LATEX_PLACED_PICTURE 1u
#define LATEX_PLACED_FRAME 2u
typedef struct
{
    unsigned int code;
    unsigned int size;
    int x;
    int y;
    int width;
    int height;
    unsigned int role;
    unsigned int link;
    unsigned int link_length;
    unsigned int face;
    unsigned int flags;
} LatexPlaced;

// the faces of the window that set the text: the interface's text faces, the code faces and the serif faces
#define LATEX_FACE_MATH 0u
#define LATEX_FACE_SANS 1u
#define LATEX_FACE_CODE 2u
#define LATEX_FACE_SERIF 3u
// the symbol face of the system, for a character that neither the face of the text nor the math face holds
#define LATEX_FACE_SYMBOL 4u

// A box: its width, and how far it goes above and below its baseline, in thousandths of a pixel
typedef struct
{
    int width;
    int height;
    int depth;
} LatexBox;

// One label: its key, and the number that a \ref of it sets
typedef struct
{
    char key[LATEX_NAME];
    char value[LATEX_NUMBER];
} LatexLabel;

// The lines that one command of the source adds where it reads a file. First the line of the joined text where the
// file starts, and how many lines it adds. Then the source's line of the command. Then how many lines the commands
// before it added
typedef struct
{
    unsigned int first;
    unsigned int count;
    unsigned int source;
    unsigned int before;
} LatexSpan;

// The run of one layout. It holds the expanded text and its bytes, and the folder of the text's file, EMBED_NULL where
// it has none. Then the id of the language plugin that gives the rules of LaTeX, EMBED_NULL for none. Then the text
// size whose script sizes the math face gives, as unicode-math declares them, 0 where none. Then the spans of the files
// that the source reads, in the order of their lines. Then the lines that the plugin's kernel adds before the source's
// first
typedef struct
{
    const char *text;
    unsigned int length;
    const char *folder;
    const char *plugin;
    unsigned int math_face_size;
    LatexSpan span[LATEX_INCLUDES];
    unsigned int spans;
    unsigned int kernel_lines;
    // the pass: whether it writes, and whether it reads the labels
    int writing;
    int recording;
    // the glyphs and rules placed on the line now, and how many
    LatexPlaced placed[LATEX_PLACED];
    unsigned int placed_count;
    // the labels and how many, sorted once the first pass ends
    LatexLabel label[LATEX_LABELS];
    unsigned int labels;
    // the number that a \label takes now
    char number[LATEX_NUMBER];
} LatexRun;

// The rules of LaTeX from the typeset section of the plugin s_cli_latex.plugin (preview_latex.c). A row of a table
// holds LATEX_ROW_TEXTS texts at most. A string gives its characters and a number its digits. A text that the row lacks
// is empty
#define LATEX_ROW_TEXTS 5u
typedef struct
{
    const char *text[LATEX_ROW_TEXTS];
    unsigned int length[LATEX_ROW_TEXTS];
} LatexRow;

// The table `table` of the section. The call passes each row to `each` with `context`, and the row's texts last no
// longer than the call to `each`
typedef struct
{
    const char *table;
    void (*each)(const LatexRow *row, void *context);
    void *context;
} LatexRowsCfg;

// The text of the member named by `name_length` bytes of `name` in the object `table` of the section. An EMBED_NULL
// name reads the table itself. The lines of the text go into `out`, each with a newline after it, and the bytes they
// take into `bytes_out`. An EMBED_NULL `out` counts them alone, and a text past `capacity` writes nothing
typedef struct
{
    const char *table;
    const char *name;
    unsigned int name_length;
    char *out;
    unsigned long long capacity;
    unsigned long long *bytes_out;
} LatexLinesCfg;

// the rows of a table passed to their call: their count
static unsigned int latex_rows_read(const LatexRowsCfg *args);
// the text of a member read: 1, or 0 where the section has no such text
static int latex_lines_read(const LatexLinesCfg *args);
// the folder of the plugin of the text into `folder_out` of PATH_MAX_LEN: 1, or 0 and empty where the plugin comes
// with orior
static int latex_plugin_folder(char *folder_out);

// The places where TeX hyphenates a word (preview_latex.c). A word holds LATEX_HYPHEN_LETTERS letters at most, as TeX
// hyphenates no letter past them
#define LATEX_HYPHEN_LETTERS 63u
// the patterns and the exceptions read from the plugin
static void latex_hyphens_loaded(void);
// the exceptions that the text gave taken out, for a pass that reads them again
static void latex_hyphens_begun(void);
// the words of \hyphenation in `length` bytes of `text`, each with a - at each place for a hyphen, put to the
// exceptions
static void latex_hyphens_put(const char *text, unsigned int length);
// The places of the `length` small letters `word` that take a hyphen, a bit for each count of letters before it. A
// letter past ASCII comes as the byte LATEX_HYPHEN_OTHER, which no pattern holds
#define LATEX_HYPHEN_OTHER '\x01'
static unsigned long long latex_hyphens_of(const char *word, unsigned int length);

// The reads that a command makes before the definitions read the text. The first is none. Then the read of a file by
// \input, by \include and by \InputIfFileExists. Last, the read of the text of a package and of a class
#define LATEX_READS_NONE 0u
#define LATEX_READS_INPUT 1u
#define LATEX_READS_INCLUDE 2u
#define LATEX_READS_IF_EXISTS 3u
#define LATEX_READS_PACKAGE 4u
#define LATEX_READS_CLASS 5u
// the read of the command named by `length` bytes of `name`, as the plugin's commands give it (preview_latex.c)
static unsigned int latex_command_reads(const char *name, unsigned int length);
// Whether the layout reads the command named by `length` bytes of `name` from its definition, so that a use of it
// stays in the text. A size command is one: the layout reads its size from the text's definition (preview_latex.c)
static int latex_command_kept(const char *name, unsigned int length);

// The reads of the expanded text and the calls the files share (preview_latex.c):
//   - the measures of the character `code`, EMBED_NULL where the face has none. A search by halves finds it.
//   - the advance of `code` at an em of `size` pixels, in thousandths of a pixel. A character the face lacks takes
//     half an em.
//   - the character of the ASCII letter or digit, or the Greek letter, `code` in the alphabet `alphabet`.
//   - the place past a command's name that starts at `at`: past its letters, or past its one other byte. An @ starts a
//     name where a letter or an @ follows it. An @ after a letter is a letter. \makeatletter makes @ a letter in a
//     preamble, a class and a package.
//   - the place of the brace that closes the group whose brace opens at `at`, `to` where none closes it.
//   - the place of the bracket that closes the option whose bracket opens at `at`, `to` where none closes it.
//   - the place past the spaces, tabs, joins and one newline from `at`.
//   - the glyph or rule `placed` put after the placed ones: 1, or 0 where the table is full.
//   - the label `key` of `length` bytes read with the number now, in the first pass alone.
//   - the number of the label `key`, EMBED_NULL where the first pass read none.
//   - the character and the class of the symbol named `name` of `length` bytes, 0 where none is.
//   - the length that the range from `from` to before `to` reads, in the layout's unit. 0 where none reads.
static const CliLatexMetric *latex_metric(unsigned int code);
static int latex_advance(unsigned int code, unsigned int size);
static unsigned int latex_letter_code(unsigned int code, unsigned int alphabet);
static unsigned int latex_name_end(unsigned int at, unsigned int to);
static unsigned int latex_group_end(unsigned int at, unsigned int to);
static unsigned int latex_bracket_end(unsigned int at, unsigned int to);
static unsigned int latex_blank_end(unsigned int at, unsigned int to);
static int latex_placed_put(const LatexPlaced *placed);
static void latex_label_put(const char *key, unsigned int length);
static const char *latex_label_value(const char *key, unsigned int length);
static unsigned int latex_symbol(const char *name, unsigned int length, unsigned int *kind);
static int latex_length_read(unsigned int from, unsigned int to);

// The text of `length` bytes with each text that its commands read, as latex_command_reads names them. A file comes
// from `folder` in the place of its command, and an EMBED_NULL folder reads no file. The plugin's text of a package or
// a class comes after its command, and the plugin's kernel before the text. Each read leaves the span of its lines. The
// return is a temporary cell that the caller releases, with its bytes in `length_out`. It is EMBED_NULL where nothing
// reads or no cell fits, and then `length_out` is `length` (preview_latex.c)
static char *latex_joined(const char *text, unsigned int length, const char *folder, unsigned int *length_out);
// the source's line of the line `line` of the joined text (preview_latex.c)
static unsigned int latex_line_source(unsigned int line);

// The macros of `length` bytes of `text`, each \newcommand, \renewcommand, \providecommand, \def, \let,
// \DeclareMathOperator and \newenvironment read once and sorted by name. Each \DeclareOption keeps the code of an
// option of the marked file, and that code runs, with its definitions, at \ExecuteOptions and \ProcessOptions. Then
// the text with each of those macros expanded into `out`, EMBED_NULL to count alone, and its definitions taken out. A
// use of a command that latex_command_kept names stays. \ifcase takes the branch of its number. Each newline of the
// text stays where it was, and a comment ends in LATEX_JOIN and its newline. Returns the bytes of the expanded text
// (preview_latex.c)
static void latex_definitions_read(const char *text, unsigned int length);
static unsigned long long latex_expanded(const char *text, unsigned int length, char *out);
// The body of the macro named by `length` bytes of `name`, as the source text writes it, with its bytes into
// `length_out`. EMBED_NULL where the text defines no such macro (preview_latex.c)
static const char *latex_macro_body(const char *name, unsigned int length, unsigned int *length_out);

// how a display reads its formula: one formula, or rows split at \\ each centered. Or rows split at \\ with their
// cells split at & and set in pairs, right then left
#define LATEX_ROWS_NONE 0u
#define LATEX_ROWS_GATHER 1u
#define LATEX_ROWS_ALIGN 2u

// A place where a line may break inside a formula, after a relation or a binary atom at its top level. It holds the
// end of the atom, the start of the atom after it, and TeX's penalty for the break. Places are as the placed glyphs
// hold them
typedef struct
{
    int end;
    int next;
    int penalty;
} LatexBreak;

// The formula of the expanded text from `from` to before `to`, set in the style `style` at an em of `size` pixels. It
// reads as `rows_kind` names. Its glyphs and rules go after the placed ones, from `x` on, in the role `role`, and its
// box into `box_out`. For rows, the baseline of each row from the first's goes into `baselines_out`, at max
// `baselines_capacity` of them, and how many into `rows_out`. For one formula, the places where a line may break go
// into `breaks_out`, at max `breaks_capacity` of them, and how many into `breaks_count_out`. 1, or 0 where the placed
// table fills (preview_latex.c)
typedef struct
{
    unsigned int from;
    unsigned int to;
    unsigned int style;
    unsigned int size;
    int x;
    unsigned int role;
    unsigned int rows_kind;
    LatexBox *box_out;
    int *baselines_out;
    unsigned int baselines_capacity;
    unsigned int *rows_out;
    LatexBreak *breaks_out;
    unsigned int breaks_capacity;
    unsigned int *breaks_count_out;
} LatexMathCfg;
static int latex_math_set(const LatexMathCfg *args);

// The rows of the text from `from` to before `to` split at each \\ outside a group and an environment. Where `cells`
// is 1, its cells split at each &. Each range goes into `ranges_out`, at max `capacity` of them. Returns how many
// (preview_latex.c)
static unsigned int latex_rows(unsigned int from, unsigned int to, unsigned int (*ranges_out)[2], unsigned int capacity,
                               int cells);

static LatexRun s_cli_latex;

// The bounds of the tables. They hold the words of a paragraph, the footnotes and the theorem kinds. They also hold the
// columns of a table, the rows of a display and the rules above one row of a table. Then the cells of a table that
// span columns, and the glyphs of a list's label. Last, the lists one inside another, and the places where a line may
// break inside one formula
#define LAY_WORDS 4096u

// The fill of the space of a contents entry, whose room takes leaders. No other space fills so much
#define LAY_LEADERS 1000

// The most pieces of the words of a paragraph that its lines break between, and the most places where one word breaks.
// Then the penalty of a break after a hyphen, as \hyphenpenalty and \exhyphenpenalty give it. Then what two lines
// in a row that end in hyphens add. Last, what a hyphen at the end of the line before the last adds
#define LAY_PIECES (2u * LAY_WORDS)
#define LAY_CUTS 64u
#define LAY_HYPHEN_PENALTY 50
#define LAY_DOUBLE_HYPHEN_DEMERITS 10000LL
#define LAY_FINAL_HYPHEN_DEMERITS 5000LL

// The fitness classes of a line, as TeX counts them: very loose, loose, decent and tight. Two lines next to each
// other whose classes are more than one apart add \adjdemerits, 10000 in LaTeX
#define LAY_VERY_LOOSE 0u
#define LAY_LOOSE 1u
#define LAY_DECENT 2u
#define LAY_TIGHT 3u
#define LAY_FITS 4u
#define LAY_ADJ_DEMERITS 10000LL
#define LAY_NOTES 256u

// The most lines of all the footnotes that the pass that records keeps, and the most boxes of one footnote that a pass
// follows. A footnote past either bound sets whole and does not split. Then the most parts of footnotes that the pages
// of a pass hold. A part past that bound does not set
#define LAY_NOTE_LINES 4096u
#define LAY_NOTE_BOXES 256u
#define LAY_NOTE_PARTS (2u * LAY_NOTES)

// These are the footnotes' values in LaTeX. The first, \interfootnotelinepenalty, is the penalty of a split between two
// lines of a paragraph. The second, \floatingpenalty, is what each footnote that waits for the next page adds. The
// third, \dimen\footins, is the most room for the footnotes of a page, 8in. Last, the stretch and the shrink of
// \skip\footins
#define LAY_NOTE_LINE_PENALTY 100

// The most folders of \graphicspath, and how many bytes of a graphic file the call reads for its size
#define LAY_GRAPHIC_PATHS 8u
#define LAY_GRAPHIC_HEAD 512u
// the kinds of a graphic file that gives a size
#define LAY_GRAPHIC_PNG 1
#define LAY_GRAPHIC_PDF 2
#define LAY_GRAPHIC_JPEG 3

// The bits of a float's placement as LaTeX keeps them: here, the top, the foot and a page of floats. The bit of the
// limits is on where no ! comes, and LaTeX's fractions then hold. The float package's H sets the float where it comes
#define LAY_FLOAT_HERE 1u
#define LAY_FLOAT_TOP 2u
#define LAY_FLOAT_BOTTOM 4u
#define LAY_FLOAT_PAGE 8u
#define LAY_FLOAT_PLACES 15u
#define LAY_FLOAT_LIMITED 16u
#define LAY_FLOAT_EXACT 32u
// the most floats that wait at once, as LaTeX's 18 boxes of floats hold them
#define LAY_FLOATS 18u
// how far the items of a page's first line reach above the top of its text at most
#define LAY_FLOAT_REACH (8 * LAY_PT)
#define LAY_FLOATING_PENALTY 20000
#define LAY_NOTES_MOST (57816 * (LAY_PT / 100))
#define LAY_NOTES_STRETCH (4 * LAY_PT)
#define LAY_NOTES_SHRINK (2 * LAY_PT)
#define LAY_THEOREMS 64u
#define LAY_COLUMNS 32u
#define LAY_ROWS 512u
#define LAY_ROW_RULES 8u
#define LAY_SPANS 64u
#define LAY_LABEL 48u
#define LAY_LISTS 8u

// The depths of a list that a class gives glue of their own, as \@listi to \@listvi do, and the lengths of each
#define LAY_LIST_LEVELS 6u
#define LAY_LIST_LENGTHS 4u
#define LAY_MATH_BREAKS 64u

// An interword space with its stretch and its shrink, in thousandths of an em. The space is the text face's space, and
// the others are a half and a third of it, as Computer Modern sets them
#define LAY_SPACE (s_space)
static int s_space;
#define LAY_STRETCH (LAY_SPACE / 2)
#define LAY_SHRINK (LAY_SPACE / 3)
// a rule's thickness, in thousandths of an em
#define LAY_RULE 40

// a point in the layout's unit, which is a thousandth of a hundredth of a point
#define LAY_PT 100000
// a TeX inch, 72.27 points, in the layout's unit
#define LAY_INCH 7227000
// the gap above each page in the column of pages that the preview shows
#define LAY_PAGE_GAP (12 * LAY_PT)

// a length of \fill: glue that takes all the room there is, as \LTleft holds it by default
#define LAY_FILL 0x3FFFFFFF

// The lengths that the text reads and sets by name, with \setlength, \addtolength or an assignment. Each is in the
// layout's unit
#define LEN_FPSEP 0u
#define LEN_CENTERINGLEFTSKIP 1u
#define LEN_LTLEFT 2u
#define LEN_LTPOST 3u
#define LEN_LTPRE 4u
#define LEN_LTRIGHT 5u
#define LEN_RAGGEDLEFTLEFTSKIP 6u
#define LEN_RAGGEDRIGHTRIGHTSKIP 7u
#define LEN_ABOVECAPTIONSKIP 8u
#define LEN_ABOVEDISPLAYSHORTSKIP 9u
#define LEN_ABOVEDISPLAYSKIP 10u
#define LEN_ABOVERULESEP 11u
#define LEN_ABOVETOPSEP 12u
#define LEN_ARRAYCOLSEP 13u
#define LEN_ARRAYRULEWIDTH 14u
#define LEN_BASELINESKIP 15u
#define LEN_BELOWBOTTOMSEP 16u
#define LEN_BELOWCAPTIONSKIP 17u
#define LEN_BELOWDISPLAYSHORTSKIP 18u
#define LEN_BELOWDISPLAYSKIP 19u
#define LEN_BELOWRULESEP 20u
#define LEN_BIGSKIPAMOUNT 21u
#define LEN_CFTBEFORECHAPSKIP 22u
#define LEN_CFTBEFORESECSKIP 23u
#define LEN_CFTBEFORESUBSECSKIP 24u
#define LEN_CFTBEFORESUBSUBSECSKIP 25u
#define LEN_CMIDRULEWIDTH 26u
#define LEN_COLUMNSEP 27u
#define LEN_DEFAULTADDSPACE 28u
#define LEN_EMERGENCYSTRETCH 29u
#define LEN_EVENSIDEMARGIN 30u
#define LEN_FBOXRULE 31u
#define LEN_FBOXSEP 32u
#define LEN_FLOATSEP 33u
#define LEN_FOOTINS 34u
#define LEN_FOOTNOTESEP 35u
#define LEN_FOOTSKIP 36u
#define LEN_HEADHEIGHT 37u
#define LEN_HEADSEP 38u
#define LEN_HEAVYRULEWIDTH 39u
#define LEN_HOFFSET 40u
#define LEN_INTEXTSEP 41u
#define LEN_ITEMSEP 42u
#define LEN_JOT 43u
#define LEN_LABELSEP 44u
#define LEN_LIGHTRULEWIDTH 45u
#define LEN_LINESKIP 46u
#define LEN_MARGINPARSEP 47u
#define LEN_MARGINPARWIDTH 48u
#define LEN_MEDSKIPAMOUNT 49u
#define LEN_ODDSIDEMARGIN 50u
#define LEN_PAPERHEIGHT 51u
#define LEN_PAPERWIDTH 52u
#define LEN_PARINDENT 53u
#define LEN_PARSEP 54u
#define LEN_PARSKIP 55u
#define LEN_PARTOPSEP 56u
#define LEN_PNUMWIDTH 57u
#define LEN_SMALLSKIPAMOUNT 58u
#define LEN_TABCOLSEP 59u
#define LEN_TEXTFLOATSEP 60u
#define LEN_TEXTHEIGHT 61u
#define LEN_TEXTWIDTH 62u
#define LEN_TITLEUNIT 63u
#define LEN_TOCRMARG 64u
#define LEN_TOPMARGIN 65u
#define LEN_TOPSEP 66u
#define LEN_TOPSKIP 67u
#define LEN_UNITLENGTH 68u
#define LEN_VOFFSET 69u
#define LAY_LENGTHS 70u

// the names of the lengths, in the order of their numbers and of their names, for a search by halves
static const char *const s_length_names[LAY_LENGTHS] = {"@fpsep",
                                                        "CenteringLeftskip",
                                                        "LTleft",
                                                        "LTpost",
                                                        "LTpre",
                                                        "LTright",
                                                        "RaggedLeftLeftskip",
                                                        "RaggedRightRightskip",
                                                        "abovecaptionskip",
                                                        "abovedisplayshortskip",
                                                        "abovedisplayskip",
                                                        "aboverulesep",
                                                        "abovetopsep",
                                                        "arraycolsep",
                                                        "arrayrulewidth",
                                                        "baselineskip",
                                                        "belowbottomsep",
                                                        "belowcaptionskip",
                                                        "belowdisplayshortskip",
                                                        "belowdisplayskip",
                                                        "belowrulesep",
                                                        "bigskipamount",
                                                        "cftbeforechapskip",
                                                        "cftbeforesecskip",
                                                        "cftbeforesubsecskip",
                                                        "cftbeforesubsubsecskip",
                                                        "cmidrulewidth",
                                                        "columnsep",
                                                        "defaultaddspace",
                                                        "emergencystretch",
                                                        "evensidemargin",
                                                        "fboxrule",
                                                        "fboxsep",
                                                        "floatsep",
                                                        "footins",
                                                        "footnotesep",
                                                        "footskip",
                                                        "headheight",
                                                        "headsep",
                                                        "heavyrulewidth",
                                                        "hoffset",
                                                        "intextsep",
                                                        "itemsep",
                                                        "jot",
                                                        "labelsep",
                                                        "lightrulewidth",
                                                        "lineskip",
                                                        "marginparsep",
                                                        "marginparwidth",
                                                        "medskipamount",
                                                        "oddsidemargin",
                                                        "paperheight",
                                                        "paperwidth",
                                                        "parindent",
                                                        "parsep",
                                                        "parskip",
                                                        "partopsep",
                                                        "pnumwidth",
                                                        "smallskipamount",
                                                        "tabcolsep",
                                                        "textfloatsep",
                                                        "textheight",
                                                        "textwidth",
                                                        "titleunit",
                                                        "tocrmarg",
                                                        "topmargin",
                                                        "topsep",
                                                        "topskip",
                                                        "unitlength",
                                                        "voffset"};

// the lengths that set the text block on the paper, which the geometry package sets and \restoregeometry puts back
#define LAY_BLOCK_LENGTHS 7u
static const unsigned int s_block_lengths[LAY_BLOCK_LENGTHS] = {
    LEN_TEXTWIDTH, LEN_TEXTHEIGHT, LEN_HOFFSET, LEN_VOFFSET, LEN_ODDSIDEMARGIN, LEN_EVENSIDEMARGIN, LEN_TOPMARGIN};

// the rise of a superscript and the fall of a subscript in text, and the space before a footnote's text
#define LAY_RISE 420
#define LAY_FALL 200
#define LAY_NOTE_MARK 1800

// the ways a paragraph's lines set out: justified, flush left, centered and flush right
#define LAY_JUSTIFY 0u
#define LAY_LEFT 1u
#define LAY_CENTER 2u
#define LAY_RIGHT 3u

// The characters that can hang into the margins, up to the marks of the general punctuation, and the two sides
#define LAY_HANG_CODES 0x2080u
#define LAY_HANG_LEFT 0u
#define LAY_HANG_RIGHT 1u

// the families and the shapes of the text's type
#define LAY_ROMAN 0u
#define LAY_SANS 1u
#define LAY_MONO 2u
#define LAY_UPRIGHT 0u
#define LAY_ITALIC 1u
#define LAY_CAPS 2u

// the cases that the letters of the text take: as written, capitals, or small letters
#define LAY_AS_WRITTEN 0u
#define LAY_UPPER 1u
#define LAY_LOWER 2u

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

// The penalties of a page break inside a paragraph, in the order of LayState's penalties. The first comes after its
// first line, and the second before its last line. The third comes before its last line ahead of a display. The
// fourth comes after a line that ends inside a word. A penalty of LAY_NO_BREAK forbids the break
#define LAY_CLUB 0u
#define LAY_WIDOW 1u
#define LAY_DISPLAY_WIDOW 2u
#define LAY_BROKEN 3u
#define LAY_PENALTIES 4u
#define LAY_NO_BREAK 10000

// The ten sizes of the type, from \tiny to \Huge, and the baselineskip of each, in hundredths of a point. The plugin's
// commands give each size command its place. The text's definition of each, as \@setfontsize\small{9}{11} in a
// class's size option, sets its size and its baselineskip. Then the place of the body's size
#define LAY_SIZES 10u
static unsigned int s_sizes[LAY_SIZES];
static unsigned int s_skips[LAY_SIZES];
#define LAY_NORMAL 4u

// the margins of a list at each depth, in thousandths of an em
static const int s_list_margins[4] = {2500, 2200, 1870, 1700};

// The type of the text: its family, its weight, its shape, its size in pixels, and its color role. Then the link it
// is in, none where its length is 0, and its rise from the baseline in thousandths of a pixel. Last, the case of its
// letters, and the space after each letter in thousandths of an em, as microtype's letter-spacing puts it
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
    unsigned int letters;
    int tracking;
} LayFont;

// What a group or an environment keeps and gives back at its end. First the type, the way lines set out, and the left
// and the width of the measure. Also whether spaces hold their words together. Then the lengths with the stretch and
// the shrink of each, as glue holds them. Then the size that a set baselineskip holds for, and the stretch of the
// baselines in thousandths, as \linespread sets it.
//
// Last, the stretch of a table's rows in thousandths, as a definition of \arraystretch sets it. Then whether
// `\frenchspacing` holds, which gives a space after a sentence no more width than any other space. Last, the most
// badness of a line in the first pass of a paragraph's breaks and in the second, as \pretolerance and \tolerance set
// them.
//
// The ragged skip is the stretch of each side skip that the commands of ragged2e set. A ragged skip of 0 gives
// the infinite stretch of LaTeX's own commands. Last, whether a page keeps its natural height, as \raggedbottom
// sets it, or stretches to the foot, as \flushbottom does. Then how many lists and quotes hold the text. Last, the
// place of the size of Verbatim plus 1, 0 for the size of the text around it, and whether its long lines break
typedef struct
{
    LayFont font;
    unsigned int align;
    int ragged_skip;
    int left;
    int width;
    int keep;
    int len[LAY_LENGTHS];
    int len_plus[LAY_LENGTHS];
    int len_minus[LAY_LENGTHS];
    unsigned int baseline_size;
    int stretch;
    int array_stretch;
    int french;
    int tolerance[2];
    int ragged_bottom;
    unsigned int list_depth;
    unsigned int fancy_size;
    int fancy_breaks;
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
// whether a line may not break at it, whether a line ends after it, and whether it holds glue. A break of a penalty
// alone is `bare`. Then the penalty of a break after it, as TeX gives one inside a formula.
//
// A piece of a word that a line can end after has `hyphenated` set. A line that ends there is wider by `hyphen`, 0
// where the piece ends in a hyphen of its own. A line that starts at a piece hangs by `hang_left` into the margin, and
// one that ends there by `hang_right`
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
    int bare;
    int penalty;
    int hyphenated;
    int hyphen;
    int hang_left;
    int hang_right;
} LayWord;

// A place inside a word where a line can break: the glyph after it, counted in the word. Where that glyph is a
// ligature, `part` of its characters go before the place. A break there puts a hyphen where `hyphen`
typedef struct
{
    unsigned int glyph;
    unsigned int part;
    int hyphen;
} LayCut;

// a piece of the word `word`, from the place `from` to the place `to`
typedef struct
{
    unsigned int word;
    LayCut from;
    LayCut to;
} LayPiece;

// One kind of theorem: its environment's name, its title, the kind whose counter it shares, and its count. Then the
// level of the heading whose number leads its number, plus one, or 0 for none. Then whether it has a number, and its
// style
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

// One cell of a table: its first column, how many columns it spans, and how it aligns. Then its words, `words` from
// `first`, the width of its widest line, and its ink above the first baseline and below it. Last, the way its lines
// set out with the ragged skip of that way, and the distance between its baselines
typedef struct
{
    unsigned int column;
    unsigned int span;
    char align;
    unsigned int first;
    unsigned int words;
    int width;
    int height;
    int depth;
    unsigned int way;
    int ragged_skip;
    int skip;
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

// the styles of a page: nothing in its head and foot, its number alone in its foot, or a running head
#define LAY_STYLE_EMPTY 0u
#define LAY_STYLE_PLAIN 1u
#define LAY_STYLE_HEADINGS 2u

// the places of a page's number in its foot: none, the inner side, the center, or the outer side
#define LAY_SLOT_NONE 0u
#define LAY_SLOT_INNER 1u
#define LAY_SLOT_CENTER 2u
#define LAY_SLOT_OUTER 3u

// the most \vfill that one page holds
#define LAY_FILLS 32u

// the most spaces that shrink on one page
#define LAY_SHRINKS 128u

// the most glyphs that a running head's mark holds
#define LAY_MARK 96u

// The penalties of a page break that LaTeX puts. \@secpenalty comes above a heading. The negative of \@lowpenalty
// comes above a list, between its items and under it. LaTeX names these \@beginparpenalty, \@itempenalty and
// \@endparpenalty
#define LAY_SECTION_PENALTY (-300)
#define LAY_LIST_PENALTY (-51)

// the cost of a page break whose page needs a badness of 10000, as TeX's page builder counts it
#define LAY_DEPLORABLE 100000LL

// the most entries of the table of contents, and the deepest level that numbers a heading in a book
#define LAY_CONTENTS 512u

// A row of glyphs out of the paragraph, as a running head's mark holds it. Its glyphs as its type sets them, how many,
// how wide, and how high and deep its ink goes. Last, whether the text set it
typedef struct
{
    LatexPlaced glyph[LAY_MARK];
    unsigned int count;
    int width;
    int height;
    int depth;
    int had;
} LayMark;

// The best page break on the page so far, as TeX's page builder keeps it, and its cost. The count of items above it,
// and the baseline and the depth of the last box above it. Then the counts above it of the page's spaces and fills,
// of the blocks and of the entries of the contents. The page's style then. Then the baseline and the height of the
// first box under it, and whether that box is down.
//
// Last, whether a mark comes under it. That mark goes in `first_after`, and the latest mark above the break goes in
// `mark`, with whether the page had a first mark
typedef struct
{
    long long cost;
    unsigned int item;
    long long pen;
    int depth;
    unsigned int shrinks;
    unsigned int fills;
    unsigned int blocks;
    unsigned int contents;
    unsigned int style;
    long long baseline;
    int height;
    int placed;
    int marked;
    int had;
    LayMark mark;
    LayMark first_after;
} LayBreak;

// A heading's title, from `from` to before `to`, or the ASCII title `literal` where that is not EMBED_NULL. The
// contents and the running heads take the short title from `short_from` to before `short_to` where the heading gives
// one
typedef struct
{
    unsigned int from;
    unsigned int to;
    const char *literal;
    unsigned int short_from;
    unsigned int short_to;
} LayTitle;

// One entry of the table of contents: the level of its heading, 0 for a chapter, and its title. Then its number, empty
// for none, and the number of its page
typedef struct
{
    unsigned int level;
    LayTitle title;
    char number[LATEX_NUMBER];
    char page[LATEX_NUMBER];
} LayContent;

// The entries of the table of contents. The first pass records them, and the passes after it set them. Thus the table
// shows the pages of the first pass, as LaTeX shows the pages of the run before
static LayContent s_contents[LAY_CONTENTS];
static unsigned int s_content_count;

// A line of a footnote, down from the footnote's top: its baseline, its height above the baseline and its bottom.
// Then the penalty of a split above it, LAY_NO_BREAK where the footnote cannot split there
typedef struct
{
    int baseline;
    int height;
    int bottom;
    int penalty;
} LayNoteLine;

// The lines of the footnotes as the pass that records sets them, in the order of the footnotes, and how many. For each
// footnote, its first line in the table and its count of lines. A count of 0 marks a footnote with no measure. The
// passes after the first weigh each footnote by its lines
static LayNoteLine s_note_line[LAY_NOTE_LINES];
static unsigned int s_note_lines_kept;
static unsigned int s_note_first[LAY_NOTES];
static unsigned int s_note_lines[LAY_NOTES];

// A box of a footnote as a pass sets it. It holds its baseline, its height, the bottom of what is above it, and the
// count of items before it. Then the penalty of a split above it
typedef struct
{
    long long baseline;
    int height;
    long long above;
    unsigned int item;
    int penalty;
} LayNoteBox;

// A part of a footnote on a page: the footnote, its lines from `from` to before `to`, and the page. LATEX_NONE is the
// page of a part that waits for the next page. Last, how far the page's floats at its foot and the room of a ragged
// page lift it
typedef struct
{
    unsigned int note;
    unsigned int from;
    unsigned int to;
    unsigned int page;
    int lift;
} LayNotePart;

// A float as LaTeX's output routine holds it: its kind, 1 a figure and 2 a table, and its placement's bits. Then its
// height. Then its first item and how many, and its first block and how many. A float that waits has them in the
// cells of floats that wait, and a float on a page in the pass. Last, the top that a page gave it, and where it went
// there, LAY_FLOAT_TOP or LAY_FLOAT_BOTTOM
typedef struct
{
    unsigned int kind;
    unsigned int placement;
    int height;
    unsigned int item_from;
    unsigned int items;
    unsigned int block_from;
    unsigned int blocks;
    long long top;
    unsigned int where;
} LayFloat;

// what a key of a caption's style leaves as the class gives it
#define LAY_KEEP 0xffu
// The text between a caption's label and its text, as the caption package's labelsep names it. It is a colon, a period,
// a space, a quad, a new line, nothing, or an en dash between spaces
#define LAY_SEP_COLON 0u
#define LAY_SEP_PERIOD 1u
#define LAY_SEP_SPACE 2u
#define LAY_SEP_QUAD 3u
#define LAY_SEP_NEWLINE 4u
#define LAY_SEP_NONE 5u
#define LAY_SEP_ENDASH 6u
// Where a caption is to its float's body, as the caption package's position names it. Auto takes a caption with
// nothing above it in its float as one above its body
#define LAY_CAPTION_AUTO 0u
#define LAY_CAPTION_TOP 1u
#define LAY_CAPTION_BOTTOM 2u
// The label of a caption, as the caption package's labelformat names it. It is the name and the number, or nothing.
// Else it is the name and the number in parentheses, the number and a parenthesis, or the name alone
#define LAY_LABEL_SIMPLE 0u
#define LAY_LABEL_EMPTY 1u
#define LAY_LABEL_PARENS 2u
#define LAY_LABEL_BRACE 3u
#define LAY_LABEL_NONUMBER 4u

// A change of the font: its size's place, its family, its series and its shape. LAY_KEEP leaves one as it is
typedef struct
{
    unsigned int size;
    unsigned int family;
    unsigned int bold;
    unsigned int shape;
} LayFontChange;

// A caption's style, as the caption package and the class give it. The change of the font of all of the caption, of
// its label, and of its text. Its form, 1 where the lines after its first hang under its text, LAY_KEEP where the
// class gives it. Its label, the text between its label and its text, and its justification. Whether a caption of one
// line centers. The space between it and its float's body, -1 where \abovecaptionskip gives it, and where it is to
// that body
typedef struct
{
    LayFontChange font;
    LayFontChange label_font;
    LayFontChange text_font;
    unsigned int format;
    unsigned int label_format;
    unsigned int sep;
    unsigned int justification;
    int single_check;
    int skip;
    unsigned int position;
} LayCaption;

// the floats that one paragraph holds at most
#define LAY_PARA_FLOATS 8u

// A float inside a paragraph, which waits for the paragraph's end: its kind, its option's range, its body's range, and
// the depth of its environment
typedef struct
{
    unsigned int kind;
    unsigned int option[2];
    unsigned int body;
    unsigned int end;
    unsigned int depth;
} LayParaFloat;

// The items and the blocks of the floats that wait, in temporary cells that the write pass alone takes. Their sizes are
// the most that the count pass had at once. They are EMBED_NULL in the other passes
static CliPreviewItem *s_float_item;
static CliPreviewBlock *s_float_block;

// The state of one pass. It holds the items it sets out and whether it writes, the source's first line, and the scope
// now. Then the pen, the last line's depth and the space that waits above the next line. Then the page's left and
// measure.
//
// Then the open paragraph: its words, whether a word is open, its indent, its line and block, and how it sets out.
// Then the label of a list's item that waits for its first line. Then the counters, the footnotes, the title's parts,
// the theorem kinds, and the place that the line count last reached.
//
// Last, the page. The class of the size option, the geometry package's options, and the lengths of the text block that
// \restoregeometry puts back. Then the paper's width and height as the document begins. The page now and its top, and
// the text block's top on a page and its height. Whether nothing is on the page yet, the style of each page and of this
// page, and whether the page breaks wait. Then the room that the page's footnotes take at its foot.
//
// For each footnote, the word of the paragraph that holds its mark and the page that its mark is on. Also the count of
// items above its mark. LATEX_NONE is the page of a mark on none. Then how many footnotes came with their marks. For
// each footnote, the bottom of the vertical list as it came. Then the parts of footnotes in the order that they came,
// how many, and how many the pass set.
//
// Then whether a footnote split on the page, and the penalties that the page's footnotes add to each break, as TeX's
// \insertpenalties. Then the stretch and the shrink of \skip\footins on the page. Then whether the pass follows the
// boxes of a footnote, the boxes, and how many. Last, the most items that the pass had at once, as a footnote sets
// whole before the call cuts its part. Then the folders of \graphicspath as ranges of the text, and how many.
//
// Then the floats. The floats that wait, in the order that they came, and how many. The items and the blocks that
// their cells hold, and the most that they had at once. LaTeX's counters topnumber, bottomnumber and totalnumber. Then
// the page's floats as LaTeX's output routine weighs them. The room for the text, and the room left at the top and at
// the foot.
//
// How many more floats the top, the foot and the page take. The height of the floats in the text with their spaces.
// The height of the top's floats with the space under them, and of the foot's floats with the space above them. The
// kinds of the floats at the top, in the text and at the foot.
//
// Then the count of items and of blocks before the page. The floats that went to the page as it began, how many, and
// the count of items after them. Then whether a \clearpage puts each float that waits on a page of floats.
//
// Then the captions. The style of the captions of a figure and of a table, at the places of their kinds. Whether the
// caption package places them. Whether the float that sets now set nothing yet.
//
// Then the hang of the open paragraph's lines after its first, whether its lines are in one box, and whether its line
// holds a \strut. Then the count of words of a heading that runs in, where the open paragraph begins with one. The
// floats inside the open paragraph, and how many. Last, the justification of a caption, and whether it centers where
// it fits on one line.
//
// Then the book. Whether the class has chapters, sets two sides, and opens chapters on the right. Whether classicthesis
// sets the type, and whether a class of KOMA-Script sets the page. Then the binding correction of KOMA-Script, the DIV
// that its options name, and whether its type area holds the head and the foot. Whether chapters take numbers, as the
// main matter gives them. Then the page counter and the style that writes it.
//
// The places of the number in the foot of the plain style and of a heading style. The distance of the head's baseline
// above the text block, and the shift of a verso's block from a recto's. The marks: the chapter's, the latest of a
// section or chapter, the one where the page began, and the first on the page. The count of items before each \vfill
// on the page, and how many, and whether the page ends at a forced break. The count of items before each space that
// stretches or shrinks on the page, its shrink, its stretch, and how many. Then their shrink in all and their stretch
// in all.
//
// Then the shrink and the stretch of the space that waits. Then whether the bibliography goes in the contents. Then the
// deepest level that the contents show, and the deepest that takes a number.
//
// Last, the links. Whether hyperref colors them, and the colors of an internal link, a citation and an address. Then
// whether an entry of the contents links its page number alone, where not the whole entry. Then the scale of each
// family of type in thousandths, as fontspec gives it, and whether the family sets old style figures. Then the ex of
// the text's font in thousandths of its em, as \fontdimen5 of the font sets it. Then whether a heading ends the
// vertical list with nothing after it, as the nobreak switch of LaTeX marks it.
//
// Then the penalties of a page break inside a paragraph, and whether a display follows the paragraph that ends. Then
// how far the last line set reaches from the left of its measure.
//
// Then the characters at the end of the open word that a ligature can still join. Each has the placed glyph that
// holds it, and the kern before that glyph. Then how many there are.
//
// Last, the penalty of the page break above what comes next, and the best page break on the page so far
typedef struct
{
    LayLaid *laid;
    int writing;
    unsigned int first_line;
    LayScope scope;
    long long pen;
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
    int indent_after;
    int continued;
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
    int list_level_set[LAY_LIST_LEVELS];
    int list_glue[LAY_LIST_LEVELS][LAY_LIST_LENGTHS][3];
    unsigned int float_kind;
    unsigned int part_from[3];
    unsigned int part_to[3];
    int part_had[3];
    LayTheorem theorem[LAY_THEOREMS];
    unsigned int theorems;
    unsigned int theorem_style;
    unsigned int line_place;
    unsigned int line_count;
    LayGeometry geometry;
    int block_first[LAY_BLOCK_LENGTHS];
    int paper_width;
    int paper_height;
    unsigned int page;
    long long page_top;
    int text_top;
    int text_height;
    int page_fresh;
    unsigned int page_style;
    unsigned int this_page_style;
    int no_pages;
    int notes_room;
    unsigned int note_word[LAY_NOTES];
    unsigned int note_moved[LAY_NOTES];
    unsigned int note_page[LAY_NOTES];
    unsigned int note_item[LAY_NOTES];
    unsigned int notes_come;
    long long note_pen[LAY_NOTES];
    LayNotePart part[LAY_NOTE_PARTS];
    unsigned int parts;
    unsigned int parts_set;
    int notes_split;
    int insert_penalties;
    int notes_stretch;
    int notes_shrink;
    int notes_setting;
    LayNoteBox note_box[LAY_NOTE_BOXES];
    unsigned int note_boxes;
    unsigned int items_most;
    unsigned int graphic_path[LAY_GRAPHIC_PATHS][2];
    unsigned int graphic_paths;
    LayFloat waiting[LAY_FLOATS];
    unsigned int waits;
    unsigned int float_items;
    unsigned int float_blocks;
    unsigned int float_items_most;
    unsigned int float_blocks_most;
    unsigned int top_number;
    unsigned int bottom_number;
    unsigned int total_number;
    int col_room;
    int top_room;
    int bottom_room;
    unsigned int top_left;
    unsigned int bottom_left;
    unsigned int total_left;
    int text_floats_height;
    int top_floats;
    int bottom_floats;
    unsigned int top_kinds;
    unsigned int mid_kinds;
    unsigned int bottom_kinds;
    unsigned int page_item;
    unsigned int page_block;
    LayFloat started[LAY_FLOATS];
    unsigned int starts;
    unsigned int started_end;
    int floats_clearing;
    LayCaption caption[3];
    int caption_package;
    int float_empty;
    int para_hang;
    int para_boxed;
    int para_strut;
    unsigned int run_in_words;
    LayParaFloat para_float[LAY_PARA_FLOATS];
    unsigned int para_floats;
    unsigned int caption_align;
    int caption_single;
    int book;
    int twoside;
    int openright;
    int thesis;
    int koma;
    int binding;
    unsigned int area_parts;
    int head_included;
    int foot_included;
    int chapters_numbered;
    unsigned int page_number;
    unsigned int page_numbering;
    unsigned int plain_slot;
    unsigned int heading_slot;
    int head_raise;
    int verso_shift;
    LayMark chapter_mark;
    LayMark latest_mark;
    LayMark page_mark;
    LayMark first_mark;
    unsigned int fill_item[LAY_FILLS];
    unsigned int fills;
    int break_forced;
    long long rise_from;
    long long rise_to;
    int rise;
    unsigned int rise_item;
    unsigned int rise_block;
    unsigned int shrink_item[LAY_SHRINKS];
    int shrink_of[LAY_SHRINKS];
    int stretch_of[LAY_SHRINKS];
    unsigned int shrinks;
    int page_shrink;
    int page_stretch;
    int pending_shrink;
    int pending_stretch;
    int bibliography_listed;
    unsigned int toc_depth;
    unsigned int number_depth;
    int links_colored;
    unsigned int link_role;
    unsigned int cite_role;
    unsigned int url_role;
    int toc_page_linked;
    unsigned int family_scale[3];
    int family_oldstyle[3];
    int hangs;
    short hang[LAY_HANG_CODES][2];
    int ex;
    int nobreak;
    int penalties[LAY_PENALTIES];
    int display_next;
    int line_reach;
    unsigned int tail[LATEX_LIGATURE_LONGEST];
    unsigned int tail_glyph[LATEX_LIGATURE_LONGEST];
    int tail_kern[LATEX_LIGATURE_LONGEST];
    unsigned int tails;
    int break_penalty;
    LayBreak best;
} LayState;

static LayState s_lay;
static LayWord s_words[LAY_WORDS];
// The least demerits of the lines up to each word that end in a line of each fitness class. Then for each the start
// of that line times LAY_FITS, with the fitness class of the line before it added. Last, the start of the line that
// ends before each word in the breaks chosen
static long long s_demerits[LAY_PIECES + 1u][LAY_FITS];
static unsigned int s_links[LAY_PIECES + 1u][LAY_FITS];
static unsigned int s_from[LAY_PIECES + 1u];
// the pieces that the passes over a paragraph break between, as words, and the place of each in its word
static LayWord s_unit[LAY_PIECES];
static LayPiece s_piece[LAY_PIECES];
static LayCell s_cells[LAY_COLUMNS];

static void walk(unsigned int from, unsigned int to, unsigned int depth);

// ---- the reads of the text and the tables that the files share ----

static const CliLatexMetric *latex_metric(unsigned int code)
{
    unsigned int low = 0u;
    unsigned int high = CLI_LATEX_METRICS;
    while (low < high)
    {
        const unsigned int middle = low + ((high - low) / 2u);
        const unsigned int found = cli_latex_metrics[middle].code;
        if (found == code)
        {
            return &cli_latex_metrics[middle];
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
    return EMBED_NULL;
}

static int latex_advance(unsigned int code, unsigned int size)
{
    const CliLatexMetric *const metric = latex_metric(code);
    int held = 0;
    if ((metric == EMBED_NULL) && (code >= 0x80u) &&
        latex_file_advance(latex_file_of(CLI_PREVIEW_FACE_SYMBOL, 0u), code, size, &held))
    {
        return held;
    }
    // an advance in thousandths of an em times a size in pixels is thousandths of a pixel, a few dozen thousand
    return ((metric != EMBED_NULL) ? metric->advance : 500) * (int)size;
}

static unsigned int latex_letter_code(unsigned int code, unsigned int alphabet)
{
    if (alphabet >= CLI_LATEX_ALPHABETS)
    {
        return code;
    }
    const CliLatexAlphabet *const row = &cli_latex_alphabets[alphabet];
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
        const unsigned int place = cli_latex_holes[middle].place;
        if (place == mapped)
        {
            return cli_latex_holes[middle].code;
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

static unsigned int latex_name_end(unsigned int at, unsigned int to)
{
    if (at >= to)
    {
        return to;
    }
    // an @ starts a name where a letter or another @ comes after it, as \@ptsize
    const unsigned int first = ((s_cli_latex.text[at] == '@') && (at + 1u < to)) ? at + 1u : at;
    const int named = ascii.in(&(AsciiCfg){.type = MMGR_ASCII_ALPHA, .byte = (embed_u8)s_cli_latex.text[first]}) ||
                      ((first != at) && (s_cli_latex.text[first] == '@'));
    if (!named)
    {
        return at + 1u;
    }
    return (unsigned int)EMBED_CALL(text_at_size_classes.end_class, TextAtSizeClassesCfg, .text = s_cli_latex.text,
                                    .at = at, .size = to, .classes = TEXT_UPPER | TEXT_LOWER, .set = "@");
}

static unsigned int latex_group_end(unsigned int at, unsigned int to)
{
    const char *const text = s_cli_latex.text;
    unsigned int depth = 0u;
    unsigned int walk_at = at;
    while (walk_at < to)
    {
        walk_at = (unsigned int)EMBED_CALL(text_at_size_classes.to_any, TextAtSizeClassesCfg, .text = text,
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

static unsigned int latex_bracket_end(unsigned int at, unsigned int to)
{
    const char *const text = s_cli_latex.text;
    unsigned int depth = 0u;
    unsigned int walk_at = at + 1u;
    while (walk_at < to)
    {
        walk_at = (unsigned int)EMBED_CALL(text_at_size_classes.to_any, TextAtSizeClassesCfg, .text = text,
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

static unsigned int latex_blank_end(unsigned int at, unsigned int to)
{
    const char *const text = s_cli_latex.text;
    unsigned int past = (unsigned int)EMBED_CALL(text_at_size_classes.end_any, TextAtSizeClassesCfg, .text = text,
                                                 .at = at, .size = to, .set = " \t\x1f");
    if ((past < to) && (text[past] == '\n'))
    {
        const unsigned int next = (unsigned int)EMBED_CALL(text_at_size_classes.end_any, TextAtSizeClassesCfg,
                                                           .text = text, .at = past + 1u, .size = to, .set = " \t");
        // a blank line ends a paragraph, and the blanks stop before it
        past = ((next < to) && (text[next] == '\n')) ? past : next;
    }
    return past;
}

static int latex_placed_put(const LatexPlaced *placed)
{
    if (s_cli_latex.placed_count >= LATEX_PLACED)
    {
        return 0;
    }
    s_cli_latex.placed[s_cli_latex.placed_count] = *placed;
    s_cli_latex.placed_count += 1u;
    return 1;
}

static void latex_label_put(const char *key, unsigned int length)
{
    if (!s_cli_latex.recording || (s_cli_latex.labels >= LATEX_LABELS) || (length + 1u >= LATEX_NAME) || (length == 0u))
    {
        return;
    }
    LatexLabel *const label = &s_cli_latex.label[s_cli_latex.labels];
    char keyed[LATEX_NAME] = {0};
    memor.cpy(&(MemoriaCfg){.dst = keyed, .src = key, .bytes = length});
    memor.cpy(&(MemoriaCfg){.dst = label->key, .src = keyed, .bytes = LATEX_NAME});
    memor.cpy(&(MemoriaCfg){.dst = label->value, .src = s_cli_latex.number, .bytes = LATEX_NUMBER});
    s_cli_latex.labels += 1u;
}

// the order of two labels by their keys
static int label_order(const void *one, const void *other)
{
    const LatexLabel *const left = (const LatexLabel *)one;
    const LatexLabel *const right = (const LatexLabel *)other;
    const embed_iword order = memor.cmp(&(MemoriaCfg){.src = left->key, .other = right->key, .bytes = LATEX_NAME});
    return (order > 0) - (order < 0);
}

static const char *latex_label_value(const char *key, unsigned int length)
{
    if (s_cli_latex.recording || (length + 1u >= LATEX_NAME))
    {
        return EMBED_NULL;
    }
    char wanted[LATEX_NAME] = {0};
    memor.cpy(&(MemoriaCfg){.dst = wanted, .src = key, .bytes = length});
    unsigned int low = 0u;
    unsigned int high = s_cli_latex.labels;
    while (low < high)
    {
        const unsigned int middle = low + ((high - low) / 2u);
        const embed_iword order =
            memor.cmp(&(MemoriaCfg){.src = s_cli_latex.label[middle].key, .other = wanted, .bytes = LATEX_NAME});
        if (order == 0)
        {
            return s_cli_latex.label[middle].value;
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
    return EMBED_NULL;
}

static unsigned int latex_symbol(const char *name, unsigned int length, unsigned int *kind)
{
    unsigned int low = 0u;
    unsigned int high = CLI_LATEX_SYMBOLS;
    while (low < high)
    {
        const unsigned int middle = low + ((high - low) / 2u);
        const CliLatexSymbol *const symbol = &cli_latex_symbols[middle];
        const unsigned int own =
            (unsigned int)cellul.len(&(CatenaFinitaCfg){.src = symbol->name, .cap = CLI_LATEX_SYMBOL_NAME});
        const unsigned int shorter = (own < length) ? own : length;
        embed_iword order = memor.cmp(&(MemoriaCfg){.src = symbol->name, .other = name, .bytes = shorter});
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

// Thousandths of a pixel rounded to a whole pixel. A place down the column of pages passes an int in thousandths past
// some 25 pages. Thus the thousandths come in a long long
static int px(long long milli)
{
    const long long whole = (milli >= 0) ? ((milli + 500) / 1000) : -((-milli + 500) / 1000);
    // a column of pages in whole pixels fits an int
    return (int)whole;
}

// `thousandths` of the length `length`. A baselineskip times a few thousand passes an int, and the share does not
static int length_share(int length, int thousandths)
{
    return (int)(((long long)length * (long long)thousandths) / 1000LL);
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
// the start where `at` is before it. A line that a file brings in is the line of the command that read the file
static unsigned int line_at(unsigned int at)
{
    if (at < s_lay.line_place)
    {
        s_lay.line_place = 0u;
        s_lay.line_count = 0u;
    }
    const unsigned int to = (at < s_cli_latex.length) ? at : s_cli_latex.length;
    s_lay.line_count +=
        (unsigned int)EMBED_CALL(text_size_byte.count, TextSizeByteCfg, .text = s_cli_latex.text + s_lay.line_place,
                                 .size = to - s_lay.line_place, .byte = '\n');
    s_lay.line_place = to;
    return s_lay.first_line + latex_line_source(s_lay.line_count);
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

// the preview's face of the layout's face `face`
static unsigned int preview_face(unsigned int face)
{
    static const unsigned int s_faces[5] = {CLI_PREVIEW_FACE_MATH, CLI_PREVIEW_FACE_SANS, CLI_PREVIEW_FACE_CODE,
                                            CLI_PREVIEW_FACE_SERIF, CLI_PREVIEW_FACE_SYMBOL};
    return (face < 5u) ? s_faces[face] : CLI_PREVIEW_FACE_MATH;
}

// The face that draws a placed glyph. A character past ASCII that its own face lacks goes in the symbol face where that
// holds it. Else it goes in the math face where that does. Else it stays in its own face. latex_advance measures a
// character of the symbol face with that face too
static unsigned int placed_face(const LatexPlaced *placed)
{
    int held = 0;
    const int math = latex_metric(placed->code) != EMBED_NULL;
    if ((placed->code < 0x80u) ||
        ((placed->face == LATEX_FACE_MATH)
             ? math
             : latex_file_advance(latex_file_of(preview_face(placed->face), placed->flags), placed->code, 1u, &held)))
    {
        return placed->face;
    }
    if (latex_file_advance(latex_file_of(CLI_PREVIEW_FACE_SYMBOL, 0u), placed->code, 1u, &held))
    {
        return LATEX_FACE_SYMBOL;
    }
    return math ? LATEX_FACE_MATH : placed->face;
}

// the placed glyphs and rules, `count` from `first`, put as items with their left at `x` and their baseline at
// `baseline`. Glyphs of one size, role, link and rise that follow each other with no gap go as one run. A glyph of the
// symbol face is a run of its own, as code gives it the width of its cell
static void glyphs_emit(unsigned int first, unsigned int count, int x, long long baseline, unsigned int line)
{
    if (s_lay.quiet)
    {
        return;
    }
    unsigned int at = first;
    const unsigned int end = first + count;
    while (at < end)
    {
        const LatexPlaced *const start = &s_cli_latex.placed[at];
        if ((start->code == 0u) && (start->flags != 0u))
        {
            const int pictured = start->flags == LATEX_PLACED_PICTURE;
            (void)item_put(&(CliPreviewItem){.type = pictured ? CLI_PREVIEW_ITEM_PICTURE : CLI_PREVIEW_ITEM_BOX,
                                             .x = px(x + start->x),
                                             .y = px(baseline - (start->y + start->height)),
                                             .width = px(start->width),
                                             .height = px(start->height),
                                             .text = start->link,
                                             .length = start->link_length,
                                             .role = pictured ? CLI_PREVIEW_ROLE_LINE : CLI_PREVIEW_ROLE_CODE_GROUND,
                                             .stroke = pictured ? CLI_PREVIEW_ROLE_NONE : CLI_PREVIEW_ROLE_LINE,
                                             .line = line,
                                             .page = start->size});
            at += 1u;
            continue;
        }
        if (start->code == 0u)
        {
            const long long top = baseline - (start->y + start->height);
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
        const unsigned int drawn = placed_face(start);
        int run_end = start->x + start->width;
        unsigned int next = at + 1u;
        while ((next < end) && (drawn != LATEX_FACE_SYMBOL) && (s_cli_latex.placed[next].code != 0u) &&
               (s_cli_latex.placed[next].x == run_end) && (s_cli_latex.placed[next].y == start->y) &&
               (s_cli_latex.placed[next].size == start->size) && (s_cli_latex.placed[next].role == start->role) &&
               (s_cli_latex.placed[next].link == start->link) &&
               (s_cli_latex.placed[next].link_length == start->link_length) &&
               (placed_face(&s_cli_latex.placed[next]) == drawn) && (s_cli_latex.placed[next].flags == start->flags))
        {
            const unsigned int more = utf8_written(s_cli_latex.placed[next].code, bytes);
            (void)text_put(bytes, more);
            length += more;
            run_end += s_cli_latex.placed[next].width;
            next += 1u;
        }
        const int glyph_baseline = px(baseline - start->y);
        const int left = px(x + start->x);
        const int right = (x + run_end + 999) / 1000;
        // A run of the window's text faces has its baseline at its foot, as a run of the math face has. Thus the two
        // share one baseline on a line
        const unsigned int face = preview_face(drawn);
        const unsigned int foot = (drawn != LATEX_FACE_MATH) ? (start->flags | CLI_PREVIEW_FOOT) : 0u;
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
        skip = (s_sizes[at] == size) ? (int)s_skips[at] * LATEX_MILLI : skip;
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

// space put above what comes next, that stretches by up to `stretch` and shrinks by up to `shrink` to fill the page
static void vskip_shrinking(int milli, int stretch, int shrink)
{
    s_lay.pending += milli;
    s_lay.pending_stretch += stretch;
    s_lay.pending_shrink += shrink;
}

// space put above what comes next
static void vskip(int milli)
{
    vskip_shrinking(milli, 0, 0);
}

// Space put above what comes next as \addvspace puts it: the larger of it and the space that waits, and not their sum.
// It stretches by up to `stretch` and shrinks by up to `shrink` where it is the larger
static void vspace_shrinking(int milli, int stretch, int shrink)
{
    if (milli > s_lay.pending)
    {
        s_lay.pending = milli;
        s_lay.pending_stretch = stretch;
        s_lay.pending_shrink = shrink;
    }
}

// The penalty `penalty` put on the page break above what comes next, as \addpenalty puts it. The least of the
// penalties there holds. Under the nobreak switch it goes
static void page_penalty_put(int penalty)
{
    if (!s_lay.nobreak && (penalty < s_lay.break_penalty))
    {
        s_lay.break_penalty = penalty;
    }
}

// space put above what comes next as \addvspace puts it: the larger of it and the space that waits, not their sum
static void vspace_added(int milli)
{
    vspace_shrinking(milli, 0, 0);
}

// the shrink of the glue that the length `length` holds, in the layout's unit
static int length_shrink(unsigned int length)
{
    return s_lay.scope.len_minus[length];
}

// the stretch of the glue that the length `length` holds, in the layout's unit
static int length_stretch(unsigned int length)
{
    return s_lay.scope.len_plus[length];
}

// The partopsep in the layout's unit. Its stretch goes into `stretch_out`, and its shrink into `shrink_out`. A list
// adds it above and below where it begins outside a paragraph
static int partopsep(int *stretch_out, int *shrink_out)
{
    *stretch_out = length_stretch(LEN_PARTOPSEP);
    *shrink_out = length_shrink(LEN_PARTOPSEP);
    return lay_len(LEN_PARTOPSEP);
}

// The topsep put above what comes next as \addvspace puts it. A page break there takes the penalty of a list's edge.
// \trivlist puts both, for a list and for each environment that it makes
static void topsep_put(void)
{
    page_penalty_put(LAY_LIST_PENALTY);
    vspace_shrinking(lay_len(LEN_TOPSEP), length_stretch(LEN_TOPSEP), length_shrink(LEN_TOPSEP));
}

static void page_next(void);
static void page_forced(void);
static void page_turned(unsigned int end);
static void floats_raised(void);
static void page_text_span(int *above_out, int *below_out);
static void page_number_written(char out[LATEX_NUMBER]);
static long long badness(long long natural, long long width, long long stretch, long long shrink);
static long long vertical_bottom(void);
static int text_advance(unsigned int code, unsigned int size, unsigned int face, unsigned int flags);
static void floats_page_begun(unsigned int end);

// The distance from the top of a page to the top of the next in the column of pages. The items give the page's height
// and the gap in whole pixels. Thus the column steps in whole pixels, as each reader of the items steps
static long long page_pitch(void)
{
    return 1000LL * (px(s_lay.paper_height) + px(LAY_PAGE_GAP));
}

// the top of the page `page` in the column of pages, a gap above each
static long long page_top_of(unsigned int page)
{
    return (1000LL * px(LAY_PAGE_GAP)) + ((long long)page * page_pitch());
}

// the foot of the text block on the page now, above the room that its footnotes and its floats at the foot take
static long long text_foot(void)
{
    return s_lay.page_top + s_lay.text_top + s_lay.text_height - s_lay.notes_room - s_lay.bottom_floats;
}

// The depth `depth` of a page's last box that counts against the foot of the text block: the part past \maxdepth.
// The classes set \maxdepth to half the topskip
static int depth_beyond(int depth)
{
    const int most = lay_len(LEN_TOPSKIP) / 2;
    return (depth > most) ? depth - most : 0;
}

// The cost of a page break above what comes next with the penalty `penalty`, as TeX's page builder counts it. The
// page's spaces stretch or shrink to fill the text block, and the badness of that adds to the penalty. A page that
// needs a badness of 10000 costs LAY_DEPLORABLE. A forced break costs its penalty. LAY_INFINITE where the spaces
// cannot shrink so far
static long long page_cost(int penalty)
{
    const long long top = s_lay.page_top + s_lay.text_top;
    const long long total = s_lay.pen + ((s_lay.depth == LAY_IGNORE) ? 0 : depth_beyond(s_lay.depth)) - top;
    const long long goal = text_foot() - top;
    long long bad = badness(total, goal, (long long)s_lay.page_stretch + s_lay.notes_stretch,
                            (long long)s_lay.page_shrink + s_lay.notes_shrink);
    // a \vfill stretches without end. Thus a page that is short has no badness
    bad = ((total < goal) && (s_lay.fills > 0u)) ? 0 : bad;
    // a footnote that waits behind a split makes each break awful
    if ((bad == LAY_INFINITE) || (s_lay.insert_penalties >= LAY_NO_BREAK))
    {
        return LAY_INFINITE;
    }
    if (penalty <= -LAY_NO_BREAK)
    {
        return penalty;
    }
    return (bad < LAY_NO_BREAK) ? bad + penalty + s_lay.insert_penalties : LAY_DEPLORABLE;
}

// The page break above what comes next weighed, as TeX's page builder weighs each break. A break that costs no more
// than the best so far becomes the best. A penalty of LAY_NO_BREAK forbids the break, and so does the nobreak switch.
// The result is 1 where the page breaks at its best break now, as TeX breaks where a footnote that waits makes a
// break awful
static int page_break_weighed(void)
{
    if (s_lay.page_fresh || s_lay.no_pages || s_lay.nobreak || (s_lay.break_penalty >= LAY_NO_BREAK))
    {
        return 0;
    }
    const int fires = s_lay.insert_penalties >= LAY_NO_BREAK;
    const long long cost = page_cost(s_lay.break_penalty);
    LayBreak *const best = &s_lay.best;
    if (cost > best->cost)
    {
        return fires;
    }
    best->cost = cost;
    best->item = s_lay.laid->items;
    best->pen = s_lay.pen;
    best->depth = s_lay.depth;
    best->shrinks = s_lay.shrinks;
    best->fills = s_lay.fills;
    best->blocks = s_lay.laid->blocks;
    best->contents = s_content_count;
    best->style = s_lay.this_page_style;
    best->placed = 0;
    best->marked = 0;
    return fires;
}

// The box with the baseline `baseline` and the height `height` that comes down now. Where it is the first under the
// best page break, the break keeps them. Then the penalty of the next break is 0, and the nobreak switch is off
static void box_placed(long long baseline, int height)
{
    LayBreak *const best = &s_lay.best;
    s_lay.float_empty = 0;
    if (!best->placed && (best->item == s_lay.laid->items))
    {
        best->baseline = baseline;
        best->height = height;
        best->placed = 1;
    }
    // a box of a footnote that the pass follows. A line after the first of a paragraph adds the penalty between lines
    if (s_lay.notes_setting && (s_lay.note_boxes < LAY_NOTE_BOXES))
    {
        const int between = (s_lay.para_lines > 0) ? LAY_NOTE_LINE_PENALTY : 0;
        const int forbidden = s_lay.nobreak || (s_lay.break_penalty >= LAY_NO_BREAK);
        s_lay.note_box[s_lay.note_boxes] =
            (LayNoteBox){.baseline = baseline,
                         .height = height,
                         .above = vertical_bottom(),
                         .item = s_lay.laid->items,
                         .penalty = forbidden ? LAY_NO_BREAK : s_lay.break_penalty + between};
    }
    s_lay.note_boxes += s_lay.notes_setting ? 1u : 0u;
    s_lay.break_penalty = 0;
    s_lay.nobreak = 0;
}

// The height of the lines `from` to before `to` of the footnote `note`. A part that starts past the first line takes
// \splittopskip above its first baseline, and a footnote sets that to \footnotesep. A footnote with no measure takes a
// line of the footnote type for each measure of its bytes. The last line's depth is a strut's, three tenths of the
// baselineskip
static int note_part_height(unsigned int note, unsigned int from, unsigned int to)
{
    const int sep = lay_len(LEN_FOOTNOTESEP);
    if (s_note_lines[note] == 0u)
    {
        const int skip = (int)s_skips[2] * LATEX_MILLI;
        const int width = text_advance('n', s_sizes[2], LATEX_FACE_SERIF, 0u);
        const long long bytes = (long long)(s_lay.note_to[note] - s_lay.note_from[note]);
        const long long measure = (s_lay.page_width > 0) ? s_lay.page_width : 1;
        // a footnote's lines are a few dozen, far inside an int
        const int lines = 1 + (int)((bytes * (long long)width) / measure);
        return sep + ((lines - 1) * skip) + ((3 * skip) / 10);
    }
    const LayNoteLine *const line = &s_note_line[s_note_first[note]];
    if (from == 0u)
    {
        return line[to - 1u].bottom;
    }
    const int above = (line[from].height > sep) ? line[from].height : sep;
    return above + line[to - 1u].bottom - line[from].baseline;
}

// the count of lines of the footnote `note`, 1 for a footnote with no measure
static unsigned int note_line_count(unsigned int note)
{
    return (s_note_lines[note] == 0u) ? 1u : s_note_lines[note];
}

// The room at the foot of the page `page` that the parts of footnotes on it take, with \skip\footins above them. The
// stretch and the shrink of \skip\footins join the page's where a part is on it
static void notes_page_room(unsigned int page)
{
    int room = 0;
    for (unsigned int at = s_lay.parts_set; at < s_lay.parts; at += 1u)
    {
        const LayNotePart *const part = &s_lay.part[at];
        room += (part->page == page) ? note_part_height(part->note, part->from, part->to) : 0;
    }
    const int any = room > 0;
    s_lay.notes_room = any ? room + (lay_len(LEN_FOOTINS)) : 0;
    s_lay.notes_stretch = any ? LAY_NOTES_STRETCH : 0;
    s_lay.notes_shrink = any ? LAY_NOTES_SHRINK : 0;
}

// the lines `from` to before `to` of the footnote `note` put as a part on the page `page`, or LATEX_NONE to wait
static void part_put(unsigned int note, unsigned int from, unsigned int to, unsigned int page)
{
    if (s_lay.parts < LAY_NOTE_PARTS)
    {
        s_lay.part[s_lay.parts] = (LayNotePart){.note = note, .from = from, .to = to, .page = page};
        s_lay.parts += 1u;
    }
}

// The footnote `note` from its line `from` weighed for the page now, as TeX weighs an insertion. The vertical list
// ends at `bottom`, and the page's spaces above it shrink by `shrink`. The first part on a page takes \skip\footins.
//
// A part that fits goes on the page whole. Else it splits at the last break that fits, or at its first break where
// none fits. The rest waits for the next page. After a split, each footnote that comes waits whole and adds
// \floatingpenalty
static void note_weighed(unsigned int note, unsigned int from, long long bottom, int shrink)
{
    const int skip = lay_len(LEN_FOOTINS);
    const unsigned int lines = note_line_count(note);
    if (s_lay.notes_room == 0)
    {
        s_lay.notes_room = skip;
        s_lay.notes_stretch = LAY_NOTES_STRETCH;
        s_lay.notes_shrink = LAY_NOTES_SHRINK;
    }
    if (s_lay.notes_split)
    {
        part_put(note, from, lines, LATEX_NONE);
        s_lay.insert_penalties += LAY_FLOATING_PENALTY;
        return;
    }
    const int held = s_lay.notes_room - skip;
    const int height = note_part_height(note, from, lines);
    const long long room = text_foot() - bottom;
    if ((height <= room + shrink + s_lay.notes_shrink) && (held + height <= LAY_NOTES_MOST))
    {
        part_put(note, from, lines, s_lay.page);
        s_lay.notes_room += height;
        return;
    }
    const long long most = (room < LAY_NOTES_MOST - held) ? room : LAY_NOTES_MOST - held;
    const LayNoteLine *const line = &s_note_line[s_note_first[note]];
    unsigned int split = from;
    unsigned int first_break = lines;
    for (unsigned int at = from + 1u; at < lines; at += 1u)
    {
        if (line[at].penalty >= LAY_NO_BREAK)
        {
            continue;
        }
        first_break = (first_break == lines) ? at : first_break;
        if (note_part_height(note, from, at) > most)
        {
            break;
        }
        split = at;
    }
    split = (split > from) ? split : first_break;
    part_put(note, from, split, s_lay.page);
    s_lay.notes_room += note_part_height(note, from, split);
    if (split < lines)
    {
        part_put(note, split, lines, LATEX_NONE);
        s_lay.notes_split = 1;
        s_lay.insert_penalties += line[split].penalty;
    }
}

// The footnote `note` come with what the vertical list holds now. Its mark is on the page now, and the call weighs
// the footnote for that page
static void note_arrived(unsigned int note)
{
    s_lay.note_page[note] = s_lay.page;
    s_lay.note_item[note] = s_lay.laid->items;
    s_lay.note_pen[note] = vertical_bottom();
    note_weighed(note, 0u, s_lay.note_pen[note], s_lay.page_shrink);
}

// whether a part of a footnote waits for the next page
static int notes_waiting(void)
{
    return (s_lay.parts > s_lay.parts_set) && (s_lay.part[s_lay.parts - 1u].page == LATEX_NONE);
}

// The parts that wait weighed on the page now in their order. TeX puts the insertions that it holds over at the top
// of the next page in the same way
static void notes_waiting_weighed(void)
{
    static LayNotePart s_waiting[LAY_NOTE_PARTS];
    unsigned int first = s_lay.parts;
    while ((first > s_lay.parts_set) && (s_lay.part[first - 1u].page == LATEX_NONE))
    {
        first -= 1u;
    }
    const unsigned int count = s_lay.parts - first;
    if (count == 0u)
    {
        return;
    }
    memor.cpy(&(MemoriaCfg){.dst = s_waiting, .src = &s_lay.part[first], .bytes = count * EMBED_SIZEOF(LayNotePart)});
    s_lay.parts = first;
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        note_weighed(s_waiting[at].note, s_waiting[at].from, vertical_bottom(), 0);
    }
}

// the shrink of the page's spaces above the item `item`
static int shrink_above(unsigned int item)
{
    int shrink = 0;
    for (unsigned int space = 0u; (space < s_lay.shrinks) && (s_lay.shrink_item[space] < item); space += 1u)
    {
        shrink += s_lay.shrink_of[space];
    }
    return shrink;
}

// The page broken at its best break, as TeX's page builder breaks a page that what comes next overfills. Where that
// break is above what is on the page, the items under it move to the next page. The first box under it goes \topskip
// under the top there, as on a fresh page. Their blocks, entries of the contents and marks go with them. Their
// footnotes leave the page, and the call weighs them again on the next. The result is how far they move down, 0
// where nothing moves
static long long page_broken(void)
{
    const LayBreak best = s_lay.best;
    const unsigned int end = s_lay.laid->items;
    if ((best.item >= end) || !best.placed)
    {
        page_next();
        return 0;
    }
    const long long pen = s_lay.pen;
    const int depth = s_lay.depth;
    const int pending = s_lay.pending;
    const int pending_stretch = s_lay.pending_stretch;
    const int pending_shrink = s_lay.pending_shrink;
    const unsigned int style = s_lay.this_page_style;
    const unsigned int page = s_lay.page;
    // the parts go from the first of a footnote that moves, as the footnotes came in the order of their marks
    for (unsigned int at = s_lay.parts_set; at < s_lay.parts; at += 1u)
    {
        const unsigned int note = s_lay.part[at].note;
        if ((s_lay.note_page[note] == page) && (s_lay.note_item[note] >= best.item))
        {
            s_lay.parts = at;
        }
    }
    notes_page_room(page);
    // The text that moves lies under the page's floats at the top and above its floats at the foot. The footnotes of
    // earlier pages and the page's floats stay where they are
    int above = 0;
    int below = 0;
    page_text_span(&above, &below);
    LayLaid *const laid = s_lay.laid;
    const unsigned int blocks = laid->blocks;
    s_lay.pen = best.pen;
    s_lay.depth = best.depth;
    s_lay.this_page_style = best.style;
    s_lay.first_mark.had = best.marked ? best.had : s_lay.first_mark.had;
    page_turned(best.item);
    s_lay.page_block = best.blocks;
    const int topskip = lay_len(LEN_TOPSKIP);
    const long long shift = (s_lay.pen + ((best.height > topskip) ? best.height : topskip)) - best.baseline;
    for (unsigned int item = best.item; s_lay.writing && (item < end); item += 1u)
    {
        const int y = laid->item[item].y;
        laid->item[item].y += ((y >= above) && (y < below)) ? px(shift) : 0;
    }
    for (unsigned int block = best.blocks; s_lay.writing && (block < blocks); block += 1u)
    {
        const int top = laid->block[block].top;
        laid->block[block].top += ((top >= above) && (top < below)) ? px(shift) : 0;
    }
    // the text under the break moves first, as the floats at the foot rise into its place
    floats_raised();
    s_lay.para_top += (s_lay.para_block >= best.item) ? px(shift) : 0;
    for (unsigned int entry = best.contents; entry < s_content_count; entry += 1u)
    {
        page_number_written(s_contents[entry].page);
    }
    if (best.marked)
    {
        s_lay.page_mark = best.mark;
        s_lay.first_mark = best.first_after;
    }
    s_lay.this_page_style = (style != best.style) ? style : s_lay.this_page_style;
    s_lay.pen = pen + shift;
    s_lay.depth = depth;
    s_lay.pending = pending;
    s_lay.pending_stretch = pending_stretch;
    s_lay.pending_shrink = pending_shrink;
    s_lay.page_fresh = 0;
    // each footnote that moves comes again where its mark is now
    for (unsigned int note = 0u; note < s_lay.notes; note += 1u)
    {
        if ((s_lay.note_page[note] == page) && (s_lay.note_item[note] >= best.item))
        {
            s_lay.note_page[note] = s_lay.page;
            s_lay.note_pen[note] += shift;
            note_weighed(note, 0u, s_lay.note_pen[note], shrink_above(s_lay.note_item[note]));
        }
    }
    return shift;
}

// The page broken where what comes next would reach `bottom` past the text block's foot. The page breaks where that
// passes the foot by more than the page's spaces and the space that waits shrink. The call weighs the break above
// what comes next first, and the page breaks at its best break. A page with nothing on it yet takes it all. The space
// that waits above it goes, as TeX discards glue at a break
static void page_fit(long long bottom)
{
    if (s_lay.page_fresh || s_lay.no_pages)
    {
        return;
    }
    const int fires = page_break_weighed();
    const int waiting = (s_lay.pending_shrink < s_lay.pending) ? s_lay.pending_shrink : s_lay.pending;
    if (!fires && (bottom <= text_foot() + s_lay.page_shrink + s_lay.notes_shrink + waiting))
    {
        return;
    }
    const long long shift = page_broken();
    // what moves down with the break can leave no room on the next page for what comes next
    if ((shift != 0) && (bottom + shift > text_foot() + s_lay.page_shrink + s_lay.notes_shrink + waiting))
    {
        page_next();
    }
}

// The baseline of the first box of a fresh page, `height` above it. It is \topskip below the text block's top, or the
// box's height where that is more. The space that waited goes
static long long page_first(int height)
{
    const int topskip = lay_len(LEN_TOPSKIP);
    s_lay.pending = 0;
    s_lay.pending_stretch = 0;
    s_lay.pending_shrink = 0;
    s_lay.page_fresh = 0;
    return s_lay.pen + ((height > topskip) ? height : topskip);
}

// The baseline of a line `height` above its baseline, as TeX puts interline glue. The list above it ends at the
// baseline `pen` with `depth` below it, and `pending` space waits under it
static long long baseline_under(long long pen, int depth, int pending, int height)
{
    if (depth == LAY_IGNORE)
    {
        return pen + pending + height;
    }
    int gap = baseline_skip() - depth - height;
    gap = (gap < 0) ? lay_len(LEN_LINESKIP) : gap;
    return pen + depth + pending + gap + height;
}

// The shrink and the stretch of the space that waits kept at the count of items now, as the place of the items after
// it. Only a page that holds something keeps them, up to LAY_SHRINKS spaces
static void shrink_kept(void)
{
    const int shrink = (s_lay.pending_shrink < s_lay.pending) ? s_lay.pending_shrink : s_lay.pending;
    const int stretch = s_lay.pending_stretch;
    s_lay.pending_shrink = 0;
    s_lay.pending_stretch = 0;
    if (((shrink <= 0) && (stretch <= 0)) || s_lay.page_fresh || s_lay.no_pages || (s_lay.shrinks >= LAY_SHRINKS))
    {
        return;
    }
    s_lay.shrink_item[s_lay.shrinks] = s_lay.laid->items;
    s_lay.shrink_of[s_lay.shrinks] = (shrink > 0) ? shrink : 0;
    s_lay.stretch_of[s_lay.shrinks] = (stretch > 0) ? stretch : 0;
    s_lay.shrinks += 1u;
    s_lay.page_shrink += (shrink > 0) ? shrink : 0;
    s_lay.page_stretch += (stretch > 0) ? stretch : 0;
}

// a line `height` above and `depth` below its baseline put under the last, as TeX puts interline glue: its baseline
static long long vertical_line(int height, int depth)
{
    page_fit(baseline_under(s_lay.pen, s_lay.depth, s_lay.pending, height) + depth_beyond(depth));
    // a break can move what is on the page. Thus the baseline comes after it
    const long long baseline = (s_lay.page_fresh && !s_lay.no_pages)
                                   ? page_first(height)
                                   : baseline_under(s_lay.pen, s_lay.depth, s_lay.pending, height);
    box_placed(baseline, height);
    shrink_kept();
    s_lay.pen = baseline;
    s_lay.depth = depth;
    s_lay.pending = 0;
    return baseline;
}

// a box `height` above and `depth` below its baseline put right under the last, with no interline glue: its baseline
static long long vertical_box(int height, int depth)
{
    page_fit(vertical_bottom() + s_lay.pending + height + depth_beyond(depth));
    // a break can move what is on the page. Thus the baseline comes after it
    const long long baseline =
        (s_lay.page_fresh && !s_lay.no_pages) ? page_first(height) : vertical_bottom() + s_lay.pending + height;
    box_placed(baseline, height);
    shrink_kept();
    s_lay.pen = baseline;
    s_lay.depth = depth;
    s_lay.pending = 0;
    return baseline;
}

// the bottom of what the vertical list holds
static long long vertical_bottom(void)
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
    box_placed(vertical_bottom() + s_lay.pending + thickness, thickness);
    shrink_kept();
    const long long top = vertical_bottom() + s_lay.pending;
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
    // TeX puts \parskip above each paragraph, and the text after a display goes on with the paragraph above it
    if (!s_lay.continued)
    {
        vskip_shrinking(lay_len(LEN_PARSKIP), length_stretch(LEN_PARSKIP), length_shrink(LEN_PARSKIP));
    }
    s_lay.continued = 0;
    s_lay.indent_after = 0;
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
            return EMBED_NULL;
        }
        s_words[s_lay.words] = (LayWord){.first = s_cli_latex.placed_count};
        s_lay.words += 1u;
        s_lay.word_open = 1;
        s_lay.tails = 0u;
    }
    return &s_words[s_lay.words - 1u];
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
    const unsigned int plain = cli_preview_advance[code - 32u];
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
    static const unsigned int s_faces[3] = {LATEX_FACE_SERIF, LATEX_FACE_SANS, LATEX_FACE_CODE};
    return (font->family <= LAY_MONO) ? s_faces[font->family] : LATEX_FACE_SERIF;
}

// the size `size` of the type in the family `family`, scaled as fontspec scales that family
static unsigned int family_size(unsigned int family, unsigned int size)
{
    const unsigned int scale = (family <= LAY_MONO) ? s_lay.family_scale[family] : 1000u;
    return ((size * scale) + 500u) / 1000u;
}

// The height of the letter `letter` in the upright face of the family `family`, in millionths of an em. The result is
// 0 where the system has no file for the face
static int family_letter_height(unsigned int family, unsigned int letter)
{
    const LayFont font = {.family = family};
    int top = 0;
    int foot = 0;
    latex_file_ink(latex_file_of(preview_face(text_face(&font)), 0u), letter, 1000u, &top, &foot);
    return top;
}

// the bold and italic flags of the type now
static unsigned int text_flags(const LayFont *font)
{
    const unsigned int bold = font->bold ? CLI_PREVIEW_BOLD : 0u;
    return (font->shape == LAY_ITALIC) ? (bold | CLI_PREVIEW_ITALIC) : bold;
}

static int glyph_placed(LayWord *word, unsigned int code, unsigned int size, int raise, unsigned int face,
                        unsigned int flags);
static void tail_put(int joins, unsigned int code, int kern);
static int ligature_put(LayWord *word, unsigned int code, unsigned int size, int raise, unsigned int face,
                        unsigned int flags);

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
    if (word == EMBED_NULL)
    {
        return;
    }
    // A character past ASCII that the text face lacks goes in the math face where that holds it. Else it goes in the
    // symbol face where that holds it
    int held = 0;
    const unsigned int file = latex_file_of(preview_face(face), flags);
    if ((face != LATEX_FACE_MATH) && (code >= 0x80u) && !latex_file_advance(file, code, size, &held))
    {
        const int symbol = latex_file_advance(latex_file_of(CLI_PREVIEW_FACE_SYMBOL, 0u), code, size, &held);
        const unsigned int other = symbol ? LATEX_FACE_SYMBOL : face;
        const unsigned int chosen = (latex_metric(code) != EMBED_NULL) ? LATEX_FACE_MATH : other;
        flags = (chosen != face) ? 0u : flags;
        face = chosen;
    }
    // XeTeX applies the liga feature by default, but microtype's letter-spacing turns ligatures off
    const int joins = (face != LATEX_FACE_MATH) && (face != LATEX_FACE_SYMBOL) && (s_lay.scope.font.tracking == 0);
    if (joins && ligature_put(word, code, size, raise, face, flags))
    {
        return;
    }
    const int kern = glyph_placed(word, code, size, raise, face, flags);
    tail_put(joins, code, kern);
}

// The glyph `code` at `size` pixels put at the end of the word `word`, `raise` above its baseline. Its face is `face`
// with the flags `flags`. The result is the kern that moves it from the glyph before it
static int glyph_placed(LayWord *word, unsigned int code, unsigned int size, int raise, unsigned int face,
                        unsigned int flags)
{
    const unsigned int file = latex_file_of(preview_face(face), flags);
    const int advance = (face == LATEX_FACE_MATH) ? latex_advance(code, size) : text_advance(code, size, face, flags);
    // The font's kern feature moves a glyph after another of the same face, size and height in the word. XeTeX
    // applies this feature by default
    int kern = 0;
    if ((face != LATEX_FACE_MATH) && (word->count > 0u))
    {
        const LatexPlaced *const before = &s_cli_latex.placed[s_cli_latex.placed_count - 1u];
        if ((before->code != 0u) && (before->face == face) && (before->flags == flags) && (before->size == size) &&
            (before->y == raise))
        {
            kern = latex_file_kern(file, before->code, code, size);
        }
    }
    word->width += kern;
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
        return kern;
    }
    word->count = s_cli_latex.placed_count - word->first;
    word->width += advance;
    // a text face's ink comes from its own font, and the math face's from its metrics
    const CliLatexMetric *const metric = latex_metric(code);
    int ink_top = ((metric != EMBED_NULL) ? metric->top : 700) * (int)size;
    int ink_foot = ((metric != EMBED_NULL) ? metric->foot : 0) * (int)size;
    if ((face != LATEX_FACE_MATH) && (latex_file_font(file) != EMBED_NULL))
    {
        latex_file_ink(file, code, size, &ink_top, &ink_foot);
    }
    const int top = ink_top + raise;
    const int foot = -(ink_foot + raise);
    word->height = (top > word->height) ? top : word->height;
    word->depth = (foot > word->depth) ? foot : word->depth;
    return kern;
}

// The character `code` put after the characters that a ligature can still join, its glyph the last placed with the
// kern `kern` before it. A glyph that joins none, as `joins` 0 marks it, ends them all. The longest ligature joins
// LATEX_LIGATURE_LONGEST. Thus the first goes where more wait. Each that shares its glyph with it goes too
static void tail_put(int joins, unsigned int code, int kern)
{
    if (!joins)
    {
        s_lay.tails = 0u;
        return;
    }
    while (s_lay.tails >= LATEX_LIGATURE_LONGEST - 1u)
    {
        const unsigned int gone = s_lay.tail_glyph[0];
        while ((s_lay.tails > 0u) && (s_lay.tail_glyph[0] == gone))
        {
            memor.move_down(&(MemoriaCfg){
                .dst = s_lay.tail, .src = s_lay.tail + 1u, .bytes = (s_lay.tails - 1u) * EMBED_SIZEOF(s_lay.tail[0])});
            memor.move_down(&(MemoriaCfg){.dst = s_lay.tail_glyph,
                                          .src = s_lay.tail_glyph + 1u,
                                          .bytes = (s_lay.tails - 1u) * EMBED_SIZEOF(s_lay.tail_glyph[0])});
            memor.move_down(&(MemoriaCfg){.dst = s_lay.tail_kern,
                                          .src = s_lay.tail_kern + 1u,
                                          .bytes = (s_lay.tails - 1u) * EMBED_SIZEOF(s_lay.tail_kern[0])});
            s_lay.tails -= 1u;
        }
    }
    s_lay.tail[s_lay.tails] = code;
    s_lay.tail_glyph[s_lay.tails] = s_cli_latex.placed_count - 1u;
    s_lay.tail_kern[s_lay.tails] = kern;
    s_lay.tails += 1u;
}

// The character `code` joined into a ligature with the characters before it at the end of the word `word`. The liga
// feature of the font gives the joins. The longest join that starts at a glyph wins. Its glyphs go, and the ligature
// takes their place with its own kern. The result is 1 where a ligature takes the character, else 0
static int ligature_put(LayWord *word, unsigned int code, unsigned int size, int raise, unsigned int face,
                        unsigned int flags)
{
    const unsigned int tails = s_lay.tails;
    if ((tails == 0u) || (word->count == 0u) || (s_lay.tail_glyph[tails - 1u] + 1u != s_cli_latex.placed_count))
    {
        return 0;
    }
    const LatexPlaced *const last = &s_cli_latex.placed[s_cli_latex.placed_count - 1u];
    if ((last->face != face) || (last->flags != flags) || (last->size != size) || (last->y != raise))
    {
        return 0;
    }
    unsigned int codes[LATEX_LIGATURE_LONGEST];
    memor.cpy(&(MemoriaCfg){.dst = codes, .src = s_lay.tail, .bytes = tails * EMBED_SIZEOF(codes[0])});
    codes[tails] = code;
    const unsigned int file = latex_file_of(preview_face(face), flags);
    for (unsigned int start = 0u; start < tails; start += 1u)
    {
        // a ligature starts where a glyph starts, and the glyphs that it takes are all in this word
        const unsigned int first = s_lay.tail_glyph[start];
        if (((start > 0u) && (s_lay.tail_glyph[start - 1u] == first)) || (first < word->first))
        {
            continue;
        }
        const unsigned int joined = latex_file_ligature(file, codes + start, (tails + 1u) - start);
        if (joined == 0u)
        {
            continue;
        }
        word->width = s_cli_latex.placed[first].x - s_lay.tail_kern[start];
        s_cli_latex.placed_count = first;
        word->count = first - word->first;
        const int kern = glyph_placed(word, joined, size, raise, face, flags);
        for (unsigned int part = start; part <= tails; part += 1u)
        {
            s_lay.tail[part] = codes[part];
            s_lay.tail_glyph[part] = s_cli_latex.placed_count - 1u;
            s_lay.tail_kern[part] = kern;
        }
        s_lay.tails = tails + 1u;
        // a ligature of the longest kind joins no more
        if (s_lay.tails >= LATEX_LIGATURE_LONGEST)
        {
            s_lay.tails = 0u;
        }
        return 1;
    }
    return 0;
}

// the glyph `code` of the math face at `size` pixels put at the end of the open word, `raise` above its baseline
static void glyph_put(unsigned int code, unsigned int size, int raise, unsigned int at)
{
    glyph_face_put(code, size, raise, at, LATEX_FACE_MATH, 0u);
}

// The character that shows `code` in the face `face` of the family `family` with the flags `flags`. A family that
// fontspec sets with old style figures takes them from the font's onum feature
static unsigned int figure_shown(unsigned int code, unsigned int family, unsigned int face, unsigned int flags)
{
    const int figure = (code >= '0') && (code <= '9') && (family <= LAY_MONO) && s_lay.family_oldstyle[family];
    return figure ? latex_file_oldstyle(latex_file_of(preview_face(face), flags), code) : code;
}

// the character `code` at `size` pixels put at the end of the open word in the window's face of the type now
static void text_glyph_put(unsigned int code, unsigned int size, int raise, unsigned int at)
{
    const LayFont *const font = &s_lay.scope.font;
    const unsigned int shown = figure_shown(code, font->family, text_face(font), text_flags(font));
    glyph_face_put(shown, family_size(font->family, size), raise, at, text_face(font), text_flags(font));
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

// The character `code` of the text put in the window's face of the type now. An ASCII letter first takes the case of
// the type. Small capitals come from the font's smcp feature. In a font that has none, a small letter goes as a capital
// at four fifths of the size. A letterspaced type puts its space after the letter. Under `\frenchspacing` a mark that
// ends a sentence counts as any other character
static void text_char(unsigned int code, unsigned int at)
{
    const LayFont *const font = &s_lay.scope.font;
    unsigned int size = font->size;
    unsigned int cased = code;
    if ((font->letters == LAY_UPPER) && (code >= 'a') && (code <= 'z'))
    {
        cased = code - 32u;
    }
    else if ((font->letters == LAY_LOWER) && (code >= 'A') && (code <= 'Z'))
    {
        cased = code + 32u;
    }
    unsigned int shown = cased;
    if (font->shape == LAY_CAPS)
    {
        shown = latex_file_smallcap(latex_file_of(preview_face(text_face(font)), text_flags(font)), cased);
        if ((shown == cased) && (cased >= 'a') && (cased <= 'z'))
        {
            shown = cased - 32u;
            size = (size * 4u + 2u) / 5u;
        }
    }
    text_glyph_put(shown, size, font->raise, at);
    if ((font->tracking != 0) && (s_lay.words != 0u) && !s_lay.quiet)
    {
        s_words[s_lay.words - 1u].width += font->tracking * (int)font->size;
    }
    int factor = space_factor(cased);
    factor = (s_lay.scope.french && (factor > 1000)) ? 1000 : factor;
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
    if ((s_lay.words == 0u) && (word_open(at) == EMBED_NULL))
    {
        return;
    }
    LayWord *const word = &s_words[s_lay.words - 1u];
    word->glue += glue;
    word->stretch += stretch;
    word->shrink += shrink;
    word->fill += fill;
    word->keep = word->keep || keep;
    word->glued = 1;
    word->bare = 0;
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
    if (s_words[s_lay.words - 1u].glued && !s_words[s_lay.words - 1u].bare && !s_lay.word_open)
    {
        return;
    }
    const int size = (int)family_size(font->family, font->size);
    if (font->family == LAY_MONO)
    {
        glue_put(code_cell((unsigned int)size), 0, 0, 0, 0, at);
        return;
    }
    const int factor = s_lay.sf;
    // The letter-spacing widens the space of the font, and the other parameters of the space are shares of that. The
    // word before the space holds the letter-spacing already
    const int spread = font->tracking * size;
    const int extra = (factor >= 2000) ? ((LAY_SPACE * size) + spread) / 3 : 0;
    // the space factor is 999 or more, and the shrink divides by it
    glue_put((LAY_SPACE * size) + extra, length_share((LAY_STRETCH * size) + (spread / 2), factor),
             (int)((((long long)LAY_SHRINK * size) + (spread / 3)) * 1000LL / factor), 0, 0, at);
}

// The badness of a line `natural` wide in `width` with `stretch` and `shrink`, as the badness function of TeX counts
// it. That is about 100 times the cube of the ratio of the glue's change to its stretch or shrink, and 10000 at most.
// LAY_INFINITE where the line cannot shrink so far
static long long badness(long long natural, long long width, long long stretch, long long shrink)
{
    const int shrinks = natural > width;
    if (shrinks && ((shrink <= 0) || ((natural - width) > shrink)))
    {
        return LAY_INFINITE;
    }
    const long long change = shrinks ? natural - width : width - natural;
    const long long glue = shrinks ? shrink : stretch;
    if (change == 0)
    {
        return 0;
    }
    if (glue <= 0)
    {
        return LAY_NO_BREAK;
    }
    // TeX takes the ratio in units of 1/297, as 297 cubed is near 100 times 2 to the 18th
    const long long ratio = (change * 297LL) / glue;
    return (ratio > 1290LL) ? LAY_NO_BREAK : (((ratio * ratio * ratio) + 0x20000LL) / 0x40000LL);
}

// The demerits of a line of badness `bad` that ends at a break of penalty `penalty`, as TeX counts them with a
// \linepenalty of 10. A penalty above 0 adds its square, and a penalty above -10000 takes its square away. A forced
// break adds nothing
static long long line_demerits(long long bad, long long penalty)
{
    const long long line = 10LL + bad;
    long long demerits = (line >= LAY_NO_BREAK) ? 100000000LL : (line * line);
    if (penalty > 0)
    {
        demerits += penalty * penalty;
    }
    else if (penalty > -LAY_NO_BREAK)
    {
        demerits -= penalty * penalty;
    }
    return demerits;
}

// the label of a list's item set at the baseline `baseline`, right flush to the label's right, where one waits
static void label_emit(long long baseline)
{
    if (!s_lay.label_pending)
    {
        return;
    }
    s_lay.label_pending = 0;
    const unsigned int first = s_cli_latex.placed_count;
    for (unsigned int at = 0u; at < s_lay.label_count; at += 1u)
    {
        (void)latex_placed_put(&s_lay.label[at]);
    }
    const unsigned int count = s_cli_latex.placed_count - first;
    glyphs_emit(first, count, s_lay.label_right - s_lay.label_width, baseline, s_lay.para_line);
    s_cli_latex.placed_count = first;
}

static void row_emit(const LatexPlaced *glyphs, unsigned int count, int x, long long baseline);

// The leaders of a contents entry from `from` to `to` at the baseline `baseline`: a dot in each box of half an em and
// the dot's width. The boxes stand on a pitch from the text block's left, as \leaders sets them
static void leaders_put(long long from, long long to, long long baseline)
{
    const unsigned int size = s_lay.scope.font.size;
    const int dot = text_advance('.', size, LATEX_FACE_SERIF, 0u);
    const int pitch = (500 * (int)size) + dot;
    const LatexPlaced dots = {
        .code = '.', .size = size, .width = dot, .role = CLI_PREVIEW_ROLE_TEXT, .face = LATEX_FACE_SERIF};
    // a place on a line is far inside an int
    const int start = (int)from - s_lay.page_left;
    for (int box = (((start + pitch - 1) / pitch) * pitch) + s_lay.page_left; box + pitch <= (int)to; box += pitch)
    {
        row_emit(&dots, 1u, box + ((pitch - dot) / 2), baseline);
    }
}

static void notes_due(unsigned int from, unsigned int to);
static void notes_flush(int all);
static void float_set(unsigned int kind, const unsigned int option[2], unsigned int body, unsigned int end,
                      unsigned int depth);

// How far the glyph `glyph` hangs into the margin where it is at the side `side` of a line. The state holds the part of
// its width for each character, in thousandths. Math, code and a raised mark do not hang
static int glyph_hang(const LatexPlaced *glyph, unsigned int side)
{
    const int hangs = s_lay.hangs && (glyph->code != 0u) && (glyph->code < LAY_HANG_CODES) && (glyph->y == 0) &&
                      (glyph->face != LATEX_FACE_MATH) && (glyph->face != LATEX_FACE_CODE);
    // the part is a thousand at most, thus the hang is a part of the width
    return hangs ? (int)(((long long)glyph->width * s_lay.hang[glyph->code][side]) / 1000LL) : 0;
}

// how far the word `word` hangs into the margin where a line starts with it, or ends with it, by `side`
static int word_hang(const LayWord *word, unsigned int side)
{
    if (word->count == 0u)
    {
        return 0;
    }
    const unsigned int at = word->first + ((side == LAY_HANG_RIGHT) ? word->count - 1u : 0u);
    return glyph_hang(&s_cli_latex.placed[at], side);
}

// the words from `from` to before `to` set as one line of the open paragraph. The call justifies the line where
// `justify`, takes it as the paragraph's first when `first`, and sets it out by `align`
static void line_set(unsigned int from, unsigned int to, int first, int justify, unsigned int align)
{
    const int indent = first ? s_lay.para_indent : s_lay.para_hang;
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
    // the ends of the line hang into the margins. An indent or a label before the first word keeps its start in place
    const int held = first && ((indent != 0) || s_lay.label_pending);
    const int hang = (held || (from >= to)) ? 0 : word_hang(&s_words[from], LAY_HANG_LEFT);
    // the last line ends in the fill of \parfillskip, and no glyph hangs past a fill
    const int filled = !justify && ((align == LAY_JUSTIFY) || (align == LAY_LEFT));
    natural -= hang + ((filled || (from >= to)) ? 0 : word_hang(&s_words[to - 1u], LAY_HANG_RIGHT));
    // a title that titlesec sets holds a \strut, seven tenths of \baselineskip above its baseline and three below
    if (s_lay.para_strut)
    {
        const int skip = baseline_skip();
        height = (height > (skip * 7) / 10) ? height : (skip * 7) / 10;
        depth = (depth > (skip * 3) / 10) ? depth : (skip * 3) / 10;
    }
    const long long extra = (long long)width - natural;
    int offset = 0;
    // a line wider than the measure sets its side skips at their natural width, 0. Thus it starts at the left
    if ((fills == 0) && (!justify || (align != LAY_JUSTIFY)) && (extra > 0))
    {
        offset = (align == LAY_CENTER) ? (int)(extra / 2) : ((align == LAY_RIGHT) ? (int)extra : 0);
    }
    const long long baseline = vertical_line(height, depth);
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
    long long x = (long long)s_lay.scope.left + indent + offset - hang;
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
        if (word->fill >= LAY_LEADERS)
        {
            leaders_put(x, x + glue, baseline);
        }
        x += glue;
    }
    // a line's reach is inside the measure, far inside an int
    s_lay.line_reach = (int)(x - s_lay.scope.left);
}

static int lines_pass(unsigned int count, int measure, int indent, long long threshold, long long background, int final,
                      unsigned int ragged);

// The glyphs of the word `whole` from the place `from` to the place `to` put as the word `made`, with a hyphen after
// them where `hyphen`. A glyph keeps its distance from the glyph before it. A ligature that a place cuts sets again
// from its characters on the side of the piece
static void piece_put(LayWord *made, const LayWord *whole, const LayPiece *piece, int hyphen)
{
    *made = (LayWord){.first = s_cli_latex.placed_count, .height = whole->height, .depth = whole->depth};
    int copied = 0;
    int shift = 0;
    for (unsigned int at = piece->from.glyph;
         (at < piece->to.glyph) || ((at == piece->to.glyph) && (piece->to.part != 0u)); at += 1u)
    {
        const LatexPlaced one = s_cli_latex.placed[whole->first + at];
        const unsigned int low = (at == piece->from.glyph) ? piece->from.part : 0u;
        const unsigned int high = (at == piece->to.glyph) ? piece->to.part : 0u;
        const unsigned int put = s_cli_latex.placed_count;
        if ((low == 0u) && (high == 0u))
        {
            if (!copied)
            {
                const LatexPlaced *const before =
                    (at > piece->from.glyph) ? &s_cli_latex.placed[whole->first + at - 1u] : EMBED_NULL;
                shift = made->width - ((before != EMBED_NULL) ? before->x + before->width : one.x);
            }
            copied = 1;
            LatexPlaced moved = one;
            moved.x += shift;
            (void)latex_placed_put(&moved);
            made->width = moved.x + moved.width;
            made->count = s_cli_latex.placed_count - made->first;
            continue;
        }
        copied = 0;
        unsigned int codes[LATEX_LIGATURE_LONGEST];
        const unsigned int parts =
            latex_file_ligature_parts(latex_file_of(preview_face(one.face), one.flags), one.code, codes);
        s_lay.tails = 0u;
        for (unsigned int part = low; part < ((high != 0u) ? high : parts); part += 1u)
        {
            if (!ligature_put(made, codes[part], one.size, one.y, one.face, one.flags))
            {
                const int kern = glyph_placed(made, codes[part], one.size, one.y, one.face, one.flags);
                tail_put(1, codes[part], kern);
            }
        }
        s_lay.tails = 0u;
        for (unsigned int glyph = put; glyph < s_cli_latex.placed_count; glyph += 1u)
        {
            s_cli_latex.placed[glyph].role = one.role;
            s_cli_latex.placed[glyph].link = one.link;
            s_cli_latex.placed[glyph].link_length = one.link_length;
        }
    }
    // the last glyph of a word can have space after it, as a letterspaced type puts it
    made->width = (copied && (piece->to.glyph == whole->count)) ? whole->width + shift : made->width;
    if (hyphen && (s_cli_latex.placed_count > made->first))
    {
        LatexPlaced last = s_cli_latex.placed[s_cli_latex.placed_count - 1u];
        last.code = '-';
        last.x = made->width;
        last.width = text_advance('-', last.size, last.face, last.flags);
        (void)latex_placed_put(&last);
        made->width += last.width;
        made->count = s_cli_latex.placed_count - made->first;
    }
}

// Whether a line can break after the glyph `glyph`, as XeTeX lets it break after a hyphen of the text and after a dash.
// The monospaced family has no \hyphenchar, as fontspec sets it
static int glyph_dashes(const LatexPlaced *glyph)
{
    const int hyphen = (glyph->code == '-') && (glyph->face != LATEX_FACE_CODE);
    return (glyph->face != LATEX_FACE_MATH) && (hyphen || (glyph->code == 0x2013u) || (glyph->code == 0x2014u));
}

// the small letter of the character `code` for the patterns, LATEX_HYPHEN_OTHER for a letter past ASCII, or 0
static char hyphen_letter(unsigned int code)
{
    if ((code >= 'A') && (code <= 'Z'))
    {
        // the small letter is 32 past the capital, inside a byte
        return (char)(code + 32u);
    }
    if ((code >= 'a') && (code <= 'z'))
    {
        // an ASCII letter is inside a byte
        return (char)code;
    }
    // Latin with accents, then Greek and Cyrillic
    const int latin = (code >= 0xC0u) && (code < 0x250u) && (code != 0xD7u) && (code != 0xF7u);
    return (latin || ((code >= 0x370u) && (code < 0x530u))) ? LATEX_HYPHEN_OTHER : '\0';
}

// The places where TeX hyphenates the word `word`, put into `cuts` after the `count` there. TeX takes the first letters
// of the word that are of one font, past the marks before them. It hyphenates no word that holds a formula, a hyphen or
// a dash. The result is the new count
static unsigned int letters_cut(const LayWord *word, LayCut *cuts, unsigned int count)
{
    const LatexPlaced *const glyph = &s_cli_latex.placed[word->first];
    char letters[LATEX_HYPHEN_LETTERS];
    LayCut place[LATEX_HYPHEN_LETTERS];
    unsigned int held = 0u;
    int ended = 0;
    unsigned int font = 0u;
    for (unsigned int at = 0u; at < word->count; at += 1u)
    {
        if ((glyph[at].code == 0u) || (glyph[at].face == LATEX_FACE_MATH) || glyph_dashes(&glyph[at]))
        {
            return count;
        }
        const int other =
            (held > 0u) && ((glyph[at].face != glyph[font].face) || (glyph[at].flags != glyph[font].flags) ||
                            (glyph[at].size != glyph[font].size) || (glyph[at].y != glyph[font].y));
        ended = ended || other;
        unsigned int codes[LATEX_LIGATURE_LONGEST] = {glyph[at].code};
        unsigned int parts = 0u;
        if (!ended && (glyph[at].code >= 0x80u))
        {
            parts = latex_file_ligature_parts(latex_file_of(preview_face(glyph[at].face), glyph[at].flags),
                                              glyph[at].code, codes);
            codes[0] = (parts == 0u) ? glyph[at].code : codes[0];
        }
        for (unsigned int part = 0u; !ended && (part < ((parts != 0u) ? parts : 1u)); part += 1u)
        {
            const char letter = hyphen_letter(codes[part]);
            if ((letter == '\0') || (held >= LATEX_HYPHEN_LETTERS))
            {
                ended = held > 0u;
                continue;
            }
            font = (held == 0u) ? at : font;
            letters[held] = letter;
            place[held] = (LayCut){.glyph = at, .part = part, .hyphen = 1};
            held += 1u;
        }
    }
    // a letterspaced word has space after its last glyph, and the monospaced family has no \hyphenchar
    const LatexPlaced *const last = &glyph[word->count - 1u];
    if ((held == 0u) || (glyph[font].face == LATEX_FACE_CODE) || (word->width != last->x + last->width))
    {
        return count;
    }
    const unsigned long long hyphens = latex_hyphens_of(letters, held);
    for (unsigned int before = 1u; (before < held) && (count < LAY_CUTS); before += 1u)
    {
        if (((hyphens >> before) & 1ULL) != 0ULL)
        {
            cuts[count] = place[before];
            count += 1u;
        }
    }
    return count;
}

// The places where a line can break inside the word `at` of those from `first` go into `cuts`. A line can break after
// each hyphen and each dash that ends a run of them. Where `hyphens`, the places of a word that glue comes before
// follow, as TeX hyphenates only such a word. The result is their count
static unsigned int word_cut(unsigned int first, unsigned int at, int hyphens, LayCut *cuts)
{
    const LayWord *const word = &s_words[at];
    // the pieces of the word go after the glyphs while the call measures them
    if ((word->count < 2u) || (s_cli_latex.placed_count + word->count + LATEX_LIGATURE_LONGEST + 1u > LATEX_PLACED))
    {
        return 0u;
    }
    const LatexPlaced *const glyph = &s_cli_latex.placed[word->first];
    unsigned int count = 0u;
    for (unsigned int next = 1u; (next < word->count) && (count < LAY_CUTS); next += 1u)
    {
        if (glyph_dashes(&glyph[next - 1u]) && !glyph_dashes(&glyph[next]))
        {
            cuts[count] = (LayCut){.glyph = next};
            count += 1u;
        }
    }
    const int after_glue = (at > first) && s_words[at - 1u].glued && !s_words[at - 1u].bare;
    return (hyphens && after_glue && (count == 0u)) ? letters_cut(word, cuts, count) : count;
}

// The words from `first` to before `count` put into s_unit as the pieces that lines break between. A `mode` of 0 keeps
// each word whole, 1 breaks it after its hyphens and dashes, and 2 where TeX hyphenates it too. The result is the count
// of the pieces, 0 where they are too many
static unsigned int units_made(unsigned int first, unsigned int count, unsigned int mode)
{
    unsigned int units = 0u;
    for (unsigned int at = first; at < count; at += 1u)
    {
        const LayWord *const word = &s_words[at];
        LayCut cuts[LAY_CUTS];
        const unsigned int inside = (mode != 0u) ? word_cut(first, at, mode == 2u, cuts) : 0u;
        if (units + inside + 1u > LAY_PIECES)
        {
            return 0u;
        }
        LayCut from = {0};
        for (unsigned int cut = 0u; cut <= inside; cut += 1u)
        {
            const int last = cut == inside;
            LayPiece *const piece = &s_piece[units];
            *piece = (LayPiece){.word = at, .from = from, .to = last ? (LayCut){.glyph = word->count} : cuts[cut]};
            LayWord *const unit = &s_unit[units];
            *unit = *word;
            unit->hang_left = word_hang(word, LAY_HANG_LEFT);
            unit->hang_right = word_hang(word, LAY_HANG_RIGHT);
            if (inside != 0u)
            {
                const unsigned int placed = s_cli_latex.placed_count;
                LayWord made;
                piece_put(&made, word, piece, 0);
                LatexPlaced end = s_cli_latex.placed[s_cli_latex.placed_count - 1u];
                const int hang_left = word_hang(&made, LAY_HANG_LEFT);
                s_cli_latex.placed_count = placed;
                unit->width = made.width;
                if (!last)
                {
                    *unit = (LayWord){.width = made.width, .penalty = LAY_HYPHEN_PENALTY, .hyphenated = 1};
                    unit->hyphen = cuts[cut].hyphen ? text_advance('-', end.size, end.face, end.flags) : 0;
                    // the hyphen that the line puts hangs in place of the letter before it
                    end.code = cuts[cut].hyphen ? '-' : end.code;
                    end.width = cuts[cut].hyphen ? unit->hyphen : end.width;
                }
                unit->hang_left = hang_left;
                unit->hang_right = glyph_hang(&end, LAY_HANG_RIGHT);
                from = piece->to;
            }
            units += 1u;
        }
    }
    return units;
}

// The lines that the pass chose over `units` pieces set in the words from `first`. A word that no line breaks stays. A
// word that lines break becomes a word for each line that holds a part of it. Where its line ends in a hyphen, the
// word takes one. The start of the line that ends before each word goes into s_from at that word's place.
//
// A footnote's mark stays at the end of its word. The result is 1, or 0 with nothing changed where the words or their
// glyphs have no room
static int units_set(unsigned int first, unsigned int units)
{
    static LayWord s_set[LAY_WORDS];
    static unsigned int s_line_end[LAY_WORDS];
    static unsigned char s_ends[LAY_PIECES + 1u];
    memor.set(&(MemoriaCfg){.dst = s_ends, .val = 0, .bytes = units + 1u});
    unsigned int broken = 0u;
    unsigned int glyphs = 0u;
    for (unsigned int end = units; end > 0u; end = s_from[end])
    {
        s_ends[end] = 1u;
        if ((end < units) && (s_piece[end].word == s_piece[end - 1u].word))
        {
            broken += 1u;
            glyphs += s_words[s_piece[end].word].count + LATEX_LIGATURE_LONGEST + 1u;
        }
    }
    const unsigned int words = s_lay.words;
    if ((broken != 0u) && ((s_piece[units - 1u].word + 1u != words) || (words + broken > LAY_WORDS) ||
                           (s_cli_latex.placed_count + (2u * glyphs) > LATEX_PLACED)))
    {
        return 0;
    }
    unsigned int out = 0u;
    unsigned int lines = 0u;
    for (unsigned int unit = 0u; unit < units;)
    {
        const unsigned int word = s_piece[unit].word;
        unsigned int last = unit;
        while ((last + 1u < units) && (s_piece[last + 1u].word == word) && (s_ends[last + 1u] == 0u))
        {
            last += 1u;
        }
        const int starts = (unit == 0u) || (s_piece[unit - 1u].word != word);
        const int finishes = (last + 1u == units) || (s_piece[last + 1u].word != word);
        const LayWord whole = s_words[word];
        s_set[out] = whole;
        if (!starts || !finishes)
        {
            const LayPiece piece = {.word = word, .from = s_piece[unit].from, .to = s_piece[last].to};
            LayWord made;
            piece_put(&made, &whole, &piece, !finishes && (s_unit[last].hyphen > 0));
            if (finishes)
            {
                s_set[out].first = made.first;
                s_set[out].count = made.count;
                s_set[out].width = made.width;
            }
            else
            {
                s_set[out] = made;
                s_set[out].hyphenated = 1;
            }
        }
        if (finishes && (broken != 0u) && (first == 0u) && !s_lay.no_pages)
        {
            for (unsigned int note = s_lay.notes_come; note < s_lay.notes; note += 1u)
            {
                const int due = (s_lay.note_page[note] == LATEX_NONE) && (s_lay.note_word[note] == word);
                s_lay.note_moved[note] = due ? first + out : s_lay.note_moved[note];
            }
        }
        out += 1u;
        if (s_ends[last + 1u] != 0u)
        {
            s_line_end[lines] = first + out;
            lines += 1u;
        }
        unit = last + 1u;
    }
    if ((broken != 0u) && (first == 0u) && !s_lay.no_pages)
    {
        for (unsigned int note = s_lay.notes_come; note < s_lay.notes; note += 1u)
        {
            const int due = (s_lay.note_page[note] == LATEX_NONE) && (s_lay.note_word[note] < words);
            s_lay.note_word[note] = due ? s_lay.note_moved[note] : s_lay.note_word[note];
        }
    }
    if (broken != 0u)
    {
        memor.cpy(&(MemoriaCfg){.dst = &s_words[first], .src = s_set, .bytes = out * EMBED_SIZEOF(s_set[0])});
        s_lay.words = first + out;
    }
    for (unsigned int line = 0u; line < lines; line += 1u)
    {
        s_from[s_line_end[line]] = (line == 0u) ? first : s_line_end[line - 1u];
    }
    return 1;
}

// The words from `first` to before `count` broken into lines `measure` wide, the first line `indent` narrower. A
// justified text breaks by the least demerits. So does a text that ragged2e sets out by `align`, where its side skips
// stretch by `ragged`. Any other text fills each line as far as it goes. The start of the line that ends before each
// word goes into s_from at that word's place.
//
// A line that breaks a word leaves a word more for it, and s_lay.words has the new count then
static void lines_broken(unsigned int first, unsigned int count, int measure, int indent, unsigned int align,
                         int ragged)
{
    // a ragged text fills each line as far as it goes, as a margin of infinite stretch sets it
    for (unsigned int start = first; (align != LAY_JUSTIFY) && (ragged == 0) && (start < count);)
    {
        const long long width = (long long)measure - ((start == first) ? indent : s_lay.para_hang);
        const int held = (start == first) && ((indent != 0) || s_lay.label_pending);
        long long natural = s_words[start].width - (held ? 0 : word_hang(&s_words[start], LAY_HANG_LEFT));
        unsigned int end = start + 1u;
        while ((end < count) && !s_words[end - 1u].forced)
        {
            const long long longer = natural + s_words[end - 1u].glue + s_words[end].width;
            const int filled = (align == LAY_LEFT) && ((end + 1u == count) || s_words[end].forced);
            const int hang = filled ? 0 : word_hang(&s_words[end], LAY_HANG_RIGHT);
            if (((longer - hang) > width) && !s_words[end - 1u].keep)
            {
                break;
            }
            natural = longer;
            end += 1u;
        }
        s_from[end] = start;
        start = end;
    }
    if ((align != LAY_JUSTIFY) && (ragged == 0))
    {
        return;
    }
    // TeX makes a first pass at the pretolerance, where that is not negative, then a second at the tolerance. A third
    // adds the emergency stretch to each line where it is above 0. The last pass that TeX makes is its final pass. The
    // side skips of ragged2e stretch each line, and a centered line has one at each side
    const LayScope *const scope = &s_lay.scope;
    const long long emergency = scope->len[LEN_EMERGENCYSTRETCH];
    const unsigned int way = (ragged > 0) ? align : LAY_JUSTIFY;
    const long long sides = (way == LAY_CENTER) ? 2LL * ragged : (long long)ragged;
    // TeX hyphenates the words in the passes after the first. Where the pieces have no room, the words stay whole
    unsigned int units = units_made(first, count, 1u);
    if ((units != 0u) && (scope->tolerance[0] >= 0) &&
        lines_pass(units, measure, indent, scope->tolerance[0], sides, 0, way) && units_set(first, units))
    {
        return;
    }
    for (unsigned int mode = 2u;; mode -= 2u)
    {
        units = units_made(first, count, mode);
        // Where no pass reaches the end, any line that is not too wide sets. TeX sets such a paragraph with an overfull
        // line, and here the lines go short
        const int set =
            (units != 0u) &&
            (lines_pass(units, measure, indent, scope->tolerance[1], sides, emergency <= 0, way) ||
             ((emergency > 0) && lines_pass(units, measure, indent, scope->tolerance[1], sides + emergency, 1, way)) ||
             lines_pass(units, measure, indent, LAY_NO_BREAK, sides + emergency, 1, way) || (mode == 0u));
        if ((set && units_set(first, units)) || (mode == 0u))
        {
            return;
        }
    }
}

// The fitness class of a line of badness `bad`. The line shrinks where `shrinks` is 1, else it stretches. A badness of
// 12 or less is decent
static unsigned int line_fit(long long bad, int shrinks)
{
    if (bad <= 12)
    {
        return LAY_DECENT;
    }
    if (shrinks)
    {
        return LAY_TIGHT;
    }
    return (bad > 99) ? LAY_VERY_LOOSE : LAY_LOOSE;
}

// The line from the word `at` to before the word `end`, with demerits `demerits` and fitness class `fit`. The call
// takes it where it gives less than each line of the same class to `end` before it. Each class of the line before it
// counts
static void line_taken(unsigned int at, unsigned int end, long long demerits, unsigned int fit)
{
    for (unsigned int prior = 0u; prior < LAY_FITS; prior += 1u)
    {
        if (s_demerits[at][prior] == LAY_INFINITE)
        {
            continue;
        }
        const unsigned int apart = (fit > prior) ? fit - prior : prior - fit;
        const long long total = s_demerits[at][prior] + demerits + ((apart > 1u) ? LAY_ADJ_DEMERITS : 0LL);
        if (total < s_demerits[end][fit])
        {
            s_demerits[end][fit] = total;
            s_links[end][fit] = (at * LAY_FITS) + prior;
        }
    }
}

// The breaks of the least demerits to `count` read back to `first` into s_from. Where no line reaches `count`, each
// word ends a line. The result is 1 where a line reaches it
static int lines_chosen(unsigned int first, unsigned int count)
{
    unsigned int fit = LAY_DECENT;
    for (unsigned int class_at = 0u; class_at < LAY_FITS; class_at += 1u)
    {
        fit = (s_demerits[count][class_at] < s_demerits[count][fit]) ? class_at : fit;
    }
    if (s_demerits[count][fit] == LAY_INFINITE)
    {
        for (unsigned int end = first + 1u; end <= count; end += 1u)
        {
            s_from[end] = end - 1u;
        }
        return 0;
    }
    for (unsigned int end = count; end > first;)
    {
        const unsigned int link = s_links[end][fit];
        s_from[end] = link / LAY_FITS;
        fit = link % LAY_FITS;
        end = link / LAY_FITS;
    }
    return 1;
}

// One pass of the least demerits over the `count` pieces of s_unit, as TeX makes it. A line whose
// badness passes `threshold` is no line of the pass. `background` adds to the stretch of each line, as
// \emergencystretch adds it. In the final pass, as `final` marks it, a word too wide for its line makes a line of
// its own.
//
// A text that ragged2e sets out by `ragged` has spaces that neither stretch nor shrink. Under \RaggedRight
// its last line ends in a fill, and under the others it ends with no fill. The breaks go into s_from. The result is 1
// where the pass reaches the paragraph's end
static int lines_pass(unsigned int count, int measure, int indent, long long threshold, long long background, int final,
                      unsigned int ragged)
{
    const int rigid = ragged != LAY_JUSTIFY;
    const int last_fill = (ragged == LAY_JUSTIFY) || (ragged == LAY_LEFT);
    // the paragraph starts as a decent line ends
    const unsigned int first = 0u;
    for (unsigned int fit = 0u; fit < LAY_FITS; fit += 1u)
    {
        s_demerits[first][fit] = (fit == LAY_DECENT) ? 0 : LAY_INFINITE;
    }
    for (unsigned int end = first + 1u; end <= count; end += 1u)
    {
        for (unsigned int fit = 0u; fit < LAY_FITS; fit += 1u)
        {
            s_demerits[end][fit] = LAY_INFINITE;
        }
        const int last_line = (end == count) || s_unit[end - 1u].forced;
        if (!last_line && s_unit[end - 1u].keep)
        {
            continue;
        }
        // a line that ends in a piece of a word holds the hyphen after it
        const LayWord *const ending = &s_unit[end - 1u];
        // the fill that ends the last line keeps its last glyph from a hang
        long long wide = (long long)ending->hyphen - ((last_line && last_fill) ? 0 : ending->hang_right);
        long long stretch = 0;
        long long shrink = 0;
        long long fills = 0;
        // a forced break before the line's end ends the walk
        for (unsigned int start = end; (start > first) && ((start == end) || !s_unit[start - 1u].forced); start -= 1u)
        {
            const unsigned int at = start - 1u;
            const LayWord *const word = &s_unit[at];
            wide += word->width;
            if (at + 1u < end)
            {
                wide += word->glue;
                stretch += rigid ? 0 : word->stretch;
                shrink += rigid ? 0 : word->shrink;
                fills += word->fill;
            }
            const long long width = (long long)measure - ((at == first) ? indent : s_lay.para_hang);
            const int single = at + 1u == end;
            const int held = (at == first) && ((indent != 0) || s_lay.label_pending);
            const long long natural = wide - (held ? 0 : word->hang_left);
            if ((natural - shrink > width) && !single)
            {
                break;
            }
            // The infinite stretch of the last line, or of a \hfill, sets a short line with no badness. A line that
            // shrinks has the badness of its shrink
            long long bad = 0;
            if ((last_line && last_fill) || (fills > 0))
            {
                bad = (natural > width) ? badness(natural, width, stretch, shrink) : 0;
            }
            else
            {
                bad = badness(natural, width, stretch + background, shrink);
            }
            // TeX gives a word too wide for its line artificial demerits of 0 in its final pass, as a tight line
            long long demerits = 0;
            if ((bad == LAY_INFINITE) || (bad > threshold))
            {
                if (!final || !single || (bad != LAY_INFINITE))
                {
                    continue;
                }
            }
            else
            {
                demerits = line_demerits(bad, last_line ? -LAY_NO_BREAK : ending->penalty);
                // two lines in a row that end in hyphens, or a hyphen right above the last line
                const int before = (at > first) && s_unit[at - 1u].hyphenated;
                demerits += (before && ending->hyphenated) ? LAY_DOUBLE_HYPHEN_DEMERITS : 0LL;
                demerits += (before && (end == count)) ? LAY_FINAL_HYPHEN_DEMERITS : 0LL;
            }
            line_taken(at, end, demerits, line_fit(bad, natural > width));
        }
    }
    return lines_chosen(first, count);
}

// the height above the baseline and the depth below it of the words from `from` to before `to`: each the most of a
// word's
static void words_extent(unsigned int from, unsigned int to, int *height_out, int *depth_out)
{
    *height_out = 0;
    *depth_out = 0;
    for (unsigned int at = from; at < to; at += 1u)
    {
        *height_out = (s_words[at].height > *height_out) ? s_words[at].height : *height_out;
        *depth_out = (s_words[at].depth > *depth_out) ? s_words[at].depth : *depth_out;
    }
}

// The penalty of a page break above the line `line` of a paragraph of `lines` lines, counted from 0. TeX adds the
// penalty after the first line, the penalty `widow` before the last, and the one after a line that ends inside a word.
// `breaks` holds the end of each line, the last line's first. The sum is LAY_NO_BREAK at most
static int line_penalty(const unsigned int *breaks, unsigned int line, unsigned int lines, int widow)
{
    if (line == 0u)
    {
        return 0;
    }
    // each penalty is LAY_NO_BREAK at most, and the sum is far inside an int
    int penalty = (line == 1u) ? s_lay.penalties[LAY_CLUB] : 0;
    penalty += (line + 1u == lines) ? widow : 0;
    penalty += s_words[breaks[lines - line] - 1u].hyphenated ? s_lay.penalties[LAY_BROKEN] : 0;
    return (penalty < LAY_NO_BREAK) ? penalty : LAY_NO_BREAK;
}

// The page broken above the line `line` of the open paragraph where the lines that it keeps pass the foot. They run up
// to the next line that the page may break above. `breaks` holds the end of each line, the last line's first
static void lines_kept(const unsigned int *breaks, unsigned int lines, unsigned int line, int widow)
{
    if (s_lay.no_pages || s_lay.page_fresh)
    {
        return;
    }
    long long pen = s_lay.pen;
    int depth = s_lay.depth;
    int pending = s_lay.pending;
    unsigned int at = line;
    do
    {
        int height = 0;
        int below = 0;
        words_extent((at == 0u) ? 0u : breaks[lines - at], breaks[lines - 1u - at], &height, &below);
        pen = baseline_under(pen, depth, pending, height);
        depth = below;
        pending = 0;
        at += 1u;
    } while ((at < lines) && (line_penalty(breaks, at, lines, widow) >= LAY_NO_BREAK));
    if (at > line + 1u)
    {
        page_fit(pen + depth_beyond(depth));
    }
}

// The open paragraph's words broken into lines and set. A justified paragraph breaks by the least demerits. Any other
// paragraph fills each line as far as it goes. Where a page may break above a line, the lines that go with it fit
// first
static void para_end(void)
{
    s_lay.run_in_words = 0u;
    if (!s_lay.para_open)
    {
        s_lay.continued = 0;
        return;
    }
    s_lay.para_open = 0;
    s_lay.word_open = 0;
    unsigned int count = s_lay.words;
    if ((count == 0u) || s_lay.capturing)
    {
        if (!s_lay.capturing)
        {
            s_cli_latex.placed_count = 0u;
            s_lay.words = 0u;
        }
        return;
    }
    unsigned int align = s_lay.para_ragged ? LAY_LEFT : s_lay.scope.align;
    if (s_lay.para_caption)
    {
        // a caption that fits on one line and breaks no line inside centers
        long long natural = 0;
        int broken = 0;
        for (unsigned int at = 0u; at < count; at += 1u)
        {
            natural += s_words[at].width + ((at + 1u < count) ? s_words[at].glue : 0);
            broken = broken || ((at + 1u < count) && s_words[at].forced);
        }
        align = (s_lay.caption_single && !broken && (natural <= s_lay.scope.width)) ? LAY_CENTER : s_lay.caption_align;
    }
    const int ragged = (s_lay.para_ragged || s_lay.para_caption) ? 0 : s_lay.scope.ragged_skip;
    lines_broken(0u, count, s_lay.scope.width, s_lay.para_indent, align, ragged);
    // a word that a line breaks is a word on each of its lines
    count = s_lay.words;
    // the breaks read back from the end, then set from the start
    static unsigned int breaks[LAY_WORDS];
    unsigned int lines = 0u;
    for (unsigned int end = count; (end > 0u) && (lines < LAY_WORDS); end = s_from[end])
    {
        breaks[lines] = end;
        lines += 1u;
    }
    // the penalty before the last line is the display's where a display follows
    const int widow = s_lay.penalties[s_lay.display_next ? LAY_DISPLAY_WIDOW : LAY_WIDOW];
    // A box of more than one line is taller than \baselineskip. Thus TeX puts \lineskip between the list and the box.
    // The box's first line then sits on the bottom of that space
    if (s_lay.para_boxed && (lines > 1u))
    {
        vskip(lay_len(LEN_LINESKIP));
        s_lay.pen = vertical_bottom();
        s_lay.depth = LAY_IGNORE;
    }
    unsigned int start = 0u;
    for (unsigned int line = lines; line > 0u; line -= 1u)
    {
        const unsigned int end = breaks[line - 1u];
        const unsigned int index = lines - line;
        const int penalty = line_penalty(breaks, index, lines, widow);
        // the break above the first line keeps the penalty that the text before it left
        s_lay.break_penalty = (index > 0u) ? penalty : s_lay.break_penalty;
        if (penalty < LAY_NO_BREAK)
        {
            lines_kept(breaks, lines, index, widow);
        }
        const int last_line = (end == count) || s_words[end - 1u].forced;
        line_set(start, end, start == 0u, !last_line, align);
        start = end;
    }
    if ((s_lay.para_lines > 0) && !s_lay.no_pages)
    {
        item_height_put(s_lay.para_block, px(vertical_bottom()) - s_lay.para_top);
    }
    s_cli_latex.placed_count = 0u;
    s_lay.words = 0u;
    s_lay.para_heading = 0;
    s_lay.para_caption = 0;
    s_lay.para_hang = 0;
    s_lay.para_boxed = 0;
    s_lay.para_strut = 0;
    s_lay.para_ragged = 0;
    // the footnotes of each page that ended go to its foot, now that no paragraph holds the words
    notes_flush(0);
    // the floats that the paragraph holds set in their order, now that it ends
    const unsigned int floats = s_lay.para_floats;
    LayParaFloat held[LAY_PARA_FLOATS];
    memor.cpy(&(MemoriaCfg){.dst = held, .src = s_lay.para_float, .bytes = floats * EMBED_SIZEOF(held[0])});
    s_lay.para_floats = 0u;
    for (unsigned int place = 0u; place < floats; place += 1u)
    {
        float_set(held[place].kind, held[place].option, held[place].body, held[place].end, held[place].depth);
    }
}

// A forced end of line after the last word. In a text with a ragged side it ends the paragraph, as \@centercr does.
// The line thus takes the baselineskip of the type there, and the next one starts with no \parskip. A heading, a
// caption and a cell keep their lines in one paragraph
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
    if ((s_lay.scope.align != LAY_JUSTIFY) && !s_lay.capturing && !s_lay.para_heading && !s_lay.para_caption)
    {
        para_end();
        vskip_shrinking(-lay_len(LEN_PARSKIP), -length_stretch(LEN_PARSKIP), -length_shrink(LEN_PARSKIP));
    }
}

// ---- the arguments of a command ----

// the argument at `at`, a group or one token: its range into `range_out`, and the place past it
static unsigned int arg_read(unsigned int at, unsigned int to, unsigned int range_out[2])
{
    const char *const text = s_cli_latex.text;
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
    if ((open >= to) || (s_cli_latex.text[open] != '['))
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
#define T_TEXTBLOCK 52u
#define T_PAGESTYLE 53u
#define T_NEWPAGE 54u
#define T_SKIPAMOUNT 55u
#define T_NEWGEOMETRY 56u
#define T_DEFINE 57u
#define T_ARGUMENT 58u
#define T_ASSIGN 59u
#define T_FRENCH 60u
#define T_CASED 61u
#define T_GROUP 62u
#define T_RULE 63u
#define T_MATTER 64u
#define T_NUMBERING 65u
#define T_FOOT 66u
#define T_PAGEMARK 67u
#define T_COUNTER 68u
#define T_KOMA 69u
#define T_AREASET 70u
#define T_LENGTHARG 71u
#define T_NULL 72u
#define T_CONTENTS 73u
#define T_HYPERSETUP 74u
#define T_FONTSPEC 75u
#define T_PENALTY 76u
#define T_TOLERANCE 77u
#define T_GRAPHICSPATH 78u
#define T_SUPPRESSFLOATS 79u
#define T_FLOATBARRIER 80u
#define T_CAPTIONSETUP 81u
#define T_RAGGED 82u

#define T_INPUT 83u
#define T_FONTDIMEN 84u
#define T_HLINE 85u
#define T_TABLERULE 86u
#define T_COLUMNRULE 87u
#define T_LINESPACE 88u
#define T_PAGEFOOT 89u
#define T_HYPHENATION 90u
#define T_LISTLEVEL 91u
#define T_TODAY 92u
#define T_SWITCH 93u
#define T_PROTRUSION 94u
#define T_MICROTYPE 95u
#define T_FVSET 96u
#define T_FRAME 97u

// The settings that a row of the plugin turns on. They are the box of a caption, the heads of classicthesis, and the
// script sizes of the math face
#define LAY_SWITCH_CAPTIONBOX 1
#define LAY_SWITCH_THESISHEADS 2
#define LAY_SWITCH_MATHFACESIZES 3

// the most commands and environments that the plugin gives
#define LAY_COMMANDS 1024u
#define LAY_ENVIRONMENTS 256u

// One command of the text, as a row of the plugin gives it: its name, its handler, and three values the handler reads
typedef struct
{
    char name[LATEX_NAME];
    unsigned int handler;
    int value;
    int other;
    int third;
} LayCommand;

// the commands that the plugin gives, sorted once by name for a search by halves, and their count
static LayCommand s_commands[LAY_COMMANDS];
static unsigned int s_command_count;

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
#define E_TITLEPAGE 14u
#define E_MINIPAGE 15u
#define E_TIKZ 16u

// One environment, as a row of the plugin gives it: its name, its handler, and two values the handler reads. A
// display's values are how it reads its rows and whether it numbers them. A list's value is its kind, an alignment's
// its way, and a float's its kind. A table's value marks a width before its columns, and its other value a long table
typedef struct
{
    char name[LATEX_NAME];
    unsigned int handler;
    unsigned int value;
    int other;
} LayEnvironment;

// the environments that the plugin gives, sorted once by name for a search by halves, and their count
static LayEnvironment s_environments[LAY_ENVIRONMENTS];
static unsigned int s_environment_count;

// whether the range from `from` to before `to` is the ASCII name `name`
static int range_named(unsigned int from, unsigned int to, const char *name)
{
    const unsigned int length = (unsigned int)cellul.len(&(CatenaFinitaCfg){.src = name, .cap = LATEX_NAME});
    return ((to - from) == length) &&
           (memor.cmp(&(MemoriaCfg){.src = s_cli_latex.text + from, .other = name, .bytes = length}) == 0);
}

// The row named by `length` bytes of `name` in a table of rows sorted by name. A row starts with a pointer to its name
// where `inline_name` is 0, and with the name's bytes where it is 1. The return is its place, or `count` where none is
static unsigned int named_in(const void *rows, unsigned int count, unsigned int size, int inline_name, const char *name,
                             unsigned int length)
{
    unsigned int low = 0u;
    unsigned int high = count;
    while (low < high)
    {
        const unsigned int middle = low + ((high - low) / 2u);
        const unsigned char *const row = (const unsigned char *)rows + (middle * size);
        // a row starts with its name, or with a pointer to its name
        const char *const own = inline_name ? (const char *)row : *(const char *const *)(const void *)row; // NOSONAR
        const unsigned int own_length = (unsigned int)cellul.len(&(CatenaFinitaCfg){.src = own, .cap = LATEX_NAME});
        const unsigned int shorter = (own_length < length) ? own_length : length;
        embed_iword order = memor.cmp(&(MemoriaCfg){.src = own, .other = name, .bytes = shorter});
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

// the row named from `from` to before `to` of the text in a table of rows that start with a pointer to their names
static unsigned int named_found(const void *rows, unsigned int count, unsigned int size, unsigned int from,
                                unsigned int to)
{
    return named_in(rows, count, size, 0, s_cli_latex.text + from, to - from);
}

// the command named from `from` to before `to` of the text: its place, or s_command_count where the plugin gives none
static unsigned int command_found(unsigned int from, unsigned int to)
{
    return named_in(s_commands, s_command_count, EMBED_SIZEOF(s_commands[0]), 1, s_cli_latex.text + from, to - from);
}

// The place of the `ending` that pairs with an `opening` before `from`, from `from` on. Each needle is a string of its
// length and a terminal NUL. The search passes each pair of the two inside. The place of the ending goes into
// `end_out`, and the call returns the place past it
static unsigned int pair_end(const char *opening, unsigned int opening_length, const char *ending,
                             unsigned int ending_length, unsigned int from, unsigned int to, unsigned int *end_out)
{
    const char *const text = s_cli_latex.text;
    *end_out = to;
    unsigned int search = from;
    int open = 1;
    while ((open > 0) && (search < to))
    {
        const char *const ended = cellul.find(&(CatenaFinitaCfg){.src = text + search,
                                                                 .cap = to - search,
                                                                 .other = ending,
                                                                 .other_cap = ending_length + 1u,
                                                                 .other_len = ending_length});
        if (ended == EMBED_NULL)
        {
            return to;
        }
        // a place inside the text is far inside what a word holds
        const unsigned int ended_at = (unsigned int)(ended - text);
        const char *const begun = cellul.find(&(CatenaFinitaCfg){.src = text + search,
                                                                 .cap = ended_at - search,
                                                                 .other = opening,
                                                                 .other_cap = opening_length + 1u,
                                                                 .other_len = opening_length});
        if (begun != EMBED_NULL)
        {
            open += 1;
            search = (unsigned int)(begun - text) + opening_length;
            continue;
        }
        open -= 1;
        search = ended_at + ending_length;
        if (open == 0)
        {
            *end_out = ended_at;
            return search;
        }
    }
    return to;
}

// the place of the \end of the environment named from `name` to before `name_end`, from `from` on. The search passes
// each one of the same name inside it. Its \end's place goes into `end_out`, and the call returns the place past it
static unsigned int env_end(unsigned int name, unsigned int name_end, unsigned int from, unsigned int to,
                            unsigned int *end_out)
{
    const char *const text = s_cli_latex.text;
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
    return pair_end(opening, 8u + length, ending, 6u + length, from, to, end_out);
}

// the number of the length named from `from` to before `to`, LAY_LENGTHS where no length has the name
static unsigned int length_named(unsigned int from, unsigned int to)
{
    return named_found(s_length_names, LAY_LENGTHS, EMBED_SIZEOF(s_length_names[0]), from, to);
}

// The length that the name from `from` to before `to` holds, in the layout's unit. That is one of the lengths, or the
// measure now for \linewidth. The text block's width goes for \columnwidth, and LAY_FILL for \fill. 0 for a name that
// holds none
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
    if (range_named(from, to, "fill"))
    {
        return LAY_FILL;
    }
    const unsigned int length = length_named(from, to);
    return (length < LAY_LENGTHS) ? lay_len(length) : 0;
}

static int length_expression(unsigned int from, unsigned int to);

// the parts of 1 that a length keeps of the number before its unit
#define LAY_DECIMALS 100000LL

// A length read from the range from `from` to before `to`, in the layout's unit. It is a number and a unit, or a share
// of a named length, or an expression of \dimexpr. The units are pt, bp, em, ex, cm, mm, in, pc, dd, cc and sp. The
// call returns 0 where none reads
static int latex_length_read(unsigned int from, unsigned int to)
{
    const char *const text = s_cli_latex.text;
    const unsigned int at = latex_blank_end(from, to);
    if ((at < to) && (text[at] == '\\'))
    {
        const unsigned int name_end = latex_name_end(at + 1u, to);
        if (range_named(at + 1u, name_end, "dimexpr") || range_named(at + 1u, name_end, "glueexpr"))
        {
            return length_expression(name_end, to);
        }
    }
    int sign = 1;
    unsigned int walk_at = at;
    if ((walk_at < to) && (text[walk_at] == '-'))
    {
        sign = -1;
        walk_at += 1u;
    }
    unsigned long long whole_end = walk_at;
    const unsigned long long whole =
        EMBED_CALL(text_at_size.number, TextAtSizeCfg, .text = text, .at = walk_at, .size = to, .end = &whole_end);
    // the number in units of 1 / LAY_DECIMALS: its whole part and up to five digits after its point
    long long value = (long long)whole * LAY_DECIMALS;
    unsigned int place = (unsigned int)whole_end;
    if ((place < to) && (text[place] == '.'))
    {
        long long scale = LAY_DECIMALS / 10LL;
        place += 1u;
        while ((place < to) && (text[place] >= '0') && (text[place] <= '9'))
        {
            value += (long long)(text[place] - '0') * scale;
            scale /= 10LL;
            place += 1u;
        }
    }
    value = ((place == walk_at) || (place == walk_at + 1u && text[walk_at] == '.')) ? LAY_DECIMALS : value;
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
        milli = (value * (long long)s_lay.scope.font.size * (long long)s_lay.ex) / 1000LL;
    }
    else if (range_named(place, unit_end, "cm"))
    {
        milli = (value * (long long)LATEX_BODY * 7227LL) / 2540LL;
    }
    else if (range_named(place, unit_end, "mm"))
    {
        milli = (value * (long long)LATEX_BODY * 7227LL) / 25400LL;
    }
    else if (range_named(place, unit_end, "in"))
    {
        milli = (value * (long long)LATEX_BODY * 7227LL) / 1000LL;
    }
    // a length on the page is far inside what an int holds in the layout's unit
    return sign * (int)(milli / (LAY_DECIMALS / 1000LL));
}

// A number read from `text` between `from` and `to`, in thousandths. It reads the whole part and up to three digits
// after its point. 0 where no number reads
static int thousandths_of(const char *text, unsigned int from, unsigned int to)
{
    const unsigned long long at = EMBED_CALL(text_at_size_classes.end_any, TextAtSizeClassesCfg, .text = text,
                                             .at = from, .size = to, .set = " \t\r\n");
    unsigned long long whole_end = at;
    const unsigned long long whole =
        EMBED_CALL(text_at_size.number, TextAtSizeCfg, .text = text, .at = at, .size = to, .end = &whole_end);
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
    return thousandths_of(s_cli_latex.text, from, to);
}

// The colors that a name gives, sorted by the bytes of their names. They are the base colors of xcolor, and the colors
// that classicthesis defines and takes from dvipsnames, each as 0xRRGGBB
static const struct
{
    const char *name;
    unsigned int ink;
} s_colors[24] = {{"Maroon", 0xad1737u},   {"RoyalBlue", 0x0080ffu}, {"black", 0x000000u},     {"blue", 0x0000ffu},
                  {"brown", 0xbf8040u},    {"cyan", 0x00ffffu},      {"darkgray", 0x404040u},  {"gray", 0x808080u},
                  {"green", 0x00ff00u},    {"halfgray", 0x8c8c8cu},  {"lightgray", 0xbfbfbfu}, {"lime", 0xbfff00u},
                  {"magenta", 0xff00ffu},  {"olive", 0x808000u},     {"orange", 0xff8000u},    {"pink", 0xffbfbfu},
                  {"purple", 0xbf0040u},   {"red", 0xff0000u},       {"teal", 0x008080u},      {"violet", 0x800080u},
                  {"webbrown", 0x990000u}, {"webgreen", 0x008000u},  {"white", 0xffffffu},     {"yellow", 0xffff00u}};

// each part of the ink `one` mixed with the ink `other`, `share` percent of `one`
static unsigned int ink_mixed(unsigned int one, unsigned int other, unsigned int share)
{
    unsigned int mixed = 0u;
    for (unsigned int shift = 0u; shift < 24u; shift += 8u)
    {
        const unsigned int part = (((one >> shift) & 0xffu) * share) + (((other >> shift) & 0xffu) * (100u - share));
        mixed |= ((part + 50u) / 100u) << shift;
    }
    return mixed;
}

// The color that xcolor reads from `from` to before `to`, as a role that holds its ink. A name alone gives its color.
// "name!share" mixes it with white, and "name!share!other" mixes it with the other color. CLI_PREVIEW_ROLE_TEXT where
// the first name is none of s_colors
static unsigned int color_read(unsigned int from, unsigned int to)
{
    const char *const text = s_cli_latex.text;
    const unsigned int start = latex_blank_end(from, to);
    const unsigned int end = (unsigned int)EMBED_CALL(text_at_size_classes.back_end, TextAtSizeClassesCfg, .text = text,
                                                      .at = to, .size = to, .set = " \t\r\n");
    const char *const mark = memor.chr(&(MemoriaCfg){.src = text + start, .val = '!', .bytes = end - start});
    // a place inside the text is far inside what a word holds
    const unsigned int name_end = (mark != EMBED_NULL) ? (unsigned int)(mark - text) : end;
    const unsigned int found = named_found(s_colors, 24u, EMBED_SIZEOF(s_colors[0]), start, name_end);
    if (found == 24u)
    {
        return CLI_PREVIEW_ROLE_TEXT;
    }
    unsigned int ink = s_colors[found].ink;
    if (name_end < end)
    {
        const char *const second =
            memor.chr(&(MemoriaCfg){.src = text + name_end + 1u, .val = '!', .bytes = end - name_end - 1u});
        const unsigned int share_end = (second != EMBED_NULL) ? (unsigned int)(second - text) : end;
        const int share = thousandths_read(name_end + 1u, share_end) / 1000;
        const unsigned int other_role =
            (second != EMBED_NULL) ? color_read(share_end + 1u, end) : CLI_PREVIEW_ROLE_TEXT;
        const unsigned int other = (second != EMBED_NULL) ? (other_role & 0xffffffu) : 0xffffffu;
        ink = ink_mixed(ink, other, (share > 100) ? 100u : (unsigned int)share);
    }
    return CLI_PREVIEW_ROLE_INK | ink;
}

// The expression of \dimexpr from `from` to before `to`, in the layout's unit. It is a sum of terms with + and -.
// Each term is a length, then numbers that multiply it with * or divide it with /. A \relax ends it
static int length_expression(unsigned int from, unsigned int to)
{
    const char *const text = s_cli_latex.text;
    long long total = 0;
    long long sign = 1;
    unsigned int at = latex_blank_end(from, to);
    while (at < to)
    {
        if ((text[at] == '+') || (text[at] == '-'))
        {
            sign = (text[at] == '-') ? -sign : sign;
            at = latex_blank_end(at + 1u, to);
            continue;
        }
        if ((text[at] == '\\') && range_named(at + 1u, latex_name_end(at + 1u, to), "relax"))
        {
            break;
        }
        unsigned int term_end = (unsigned int)EMBED_CALL(text_at_size_classes.to_any, TextAtSizeClassesCfg,
                                                         .text = text, .at = at, .size = to, .set = "+-*/");
        long long value = latex_length_read(at, term_end);
        while ((term_end < to) && ((text[term_end] == '*') || (text[term_end] == '/')))
        {
            const char operation = text[term_end];
            const unsigned int factor_end =
                (unsigned int)EMBED_CALL(text_at_size_classes.to_any, TextAtSizeClassesCfg, .text = text,
                                         .at = term_end + 1u, .size = to, .set = "+-*/");
            const long long factor = thousandths_of(text, term_end + 1u, factor_end);
            value =
                (operation == '*') ? (value * factor) / 1000LL : ((factor != 0) ? (value * 1000LL) / factor : value);
            term_end = factor_end;
        }
        total += sign * value;
        sign = 1;
        at = latex_blank_end(term_end, to);
    }
    // a length on the page is far inside what an int holds in the layout's unit
    return (int)total;
}

// One option of a list of options from `at` to before `to`, split at a comma outside braces. Its key's range goes into
// `key`, and its value's range after an equals sign into `value`, empty where it has none. A value in braces loses
// them. The call returns the place past the comma
static unsigned int option_next(unsigned int at, unsigned int to, unsigned int key[2], unsigned int value[2])
{
    const char *const text = s_cli_latex.text;
    const unsigned int start = latex_blank_end(at, to);
    unsigned int end = start;
    unsigned int equals = LATEX_NONE;
    while (end < to)
    {
        end = (unsigned int)EMBED_CALL(text_at_size_classes.to_any, TextAtSizeClassesCfg, .text = text, .at = end,
                                       .size = to, .set = ",={");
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
    const unsigned int key_trimmed = (unsigned int)EMBED_CALL(
        text_at_size_classes.back_end, TextAtSizeClassesCfg, .text = text, .at = key_end, .size = to, .set = " \t\r\n");
    key[0] = start;
    key[1] = (key_trimmed > start) ? key_trimmed : start;
    value[0] = end;
    value[1] = end;
    if (equals != LATEX_NONE)
    {
        unsigned int value_start = latex_blank_end(equals + 1u, end);
        unsigned int value_end = (unsigned int)EMBED_CALL(text_at_size_classes.back_end, TextAtSizeClassesCfg,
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

// 1 where the value from `from` to before `to` turns a key of hyperref on: no value, or true
static int switch_on(unsigned int from, unsigned int to)
{
    return (to <= from) || range_named(from, to, "true");
}

// The options of hyperref from `from` to before `to` read, as \usepackage and \hypersetup give them. The keys read are
// colorlinks, linkcolor, citecolor, urlcolor and linktocpage
static void links_read(unsigned int from, unsigned int to)
{
    for (unsigned int at = from; at < to;)
    {
        unsigned int key[2];
        unsigned int value[2];
        at = option_next(at, to, key, value);
        s_lay.links_colored =
            range_named(key[0], key[1], "colorlinks") ? switch_on(value[0], value[1]) : s_lay.links_colored;
        s_lay.toc_page_linked =
            range_named(key[0], key[1], "linktocpage") ? switch_on(value[0], value[1]) : s_lay.toc_page_linked;
        const unsigned int color = color_read(value[0], value[1]);
        const int named = color != CLI_PREVIEW_ROLE_TEXT;
        s_lay.link_role = (named && range_named(key[0], key[1], "linkcolor")) ? color : s_lay.link_role;
        s_lay.cite_role = (named && range_named(key[0], key[1], "citecolor")) ? color : s_lay.cite_role;
        s_lay.url_role = (named && range_named(key[0], key[1], "urlcolor")) ? color : s_lay.url_role;
    }
}

// the role of a link of the role `linked` where hyperref colors its links, else the role of the type now
static unsigned int link_role_of(unsigned int linked)
{
    return s_lay.links_colored ? linked : s_lay.scope.font.role;
}

// The scale of the family `family` that the value from `from` to before `to` of fontspec's Scale key gives, in
// thousandths. MatchLowercase gives the family the ex of the font at the declaration, as fontspec reads it from
// \fontdimen5. MatchUppercase gives it the height of the roman's capitals. A number scales the size by that number
static unsigned int family_scale_read(unsigned int family, unsigned int from, unsigned int to)
{
    const int lower = range_named(from, to, "MatchLowercase");
    if (!lower && !range_named(from, to, "MatchUppercase"))
    {
        const int number = thousandths_read(from, to);
        return (number > 0) ? (unsigned int)number : 1000u;
    }
    const unsigned int letter = lower ? 'x' : 'H';
    const int own = family_letter_height(family, letter);
    // the ex is in thousandths of an em, and a letter's height in millionths
    const int roman = lower ? s_lay.ex * 1000 : family_letter_height(LAY_ROMAN, letter);
    // a height is below a million. Thus the quotient is far inside an unsigned int
    return ((own > 0) && (roman > 0)) ? (unsigned int)((((long long)roman * 1000LL) + (own / 2)) / own) : 1000u;
}

// The options of \setmainfont, \setsansfont or \setmonofont read for the family `family`. They stand in brackets
// before the font's name or after it. The keys read are Scale and Numbers. OldStyle and Lowercase both ask for the
// old style figures of onum
static void family_options_read(unsigned int family, unsigned int from, unsigned int to)
{
    for (unsigned int at = from; at < to;)
    {
        unsigned int key[2];
        unsigned int value[2];
        at = option_next(at, to, key, value);
        if (range_named(key[0], key[1], "Scale"))
        {
            s_lay.family_scale[family] = family_scale_read(family, value[0], value[1]);
        }
        else if (range_named(key[0], key[1], "Numbers"))
        {
            s_lay.family_oldstyle[family] =
                range_named(value[0], value[1], "OldStyle") || range_named(value[0], value[1], "Lowercase");
        }
    }
}

// a length truncated to whole points, as LaTeX's \@settopoint truncates it
static int whole_points(int length)
{
    return (length / LAY_PT) * LAY_PT;
}

// The text block of the class on the paper now, as a size option of article.cls sets it for one side. The \textwidth
// that the class's text sets is the widest measure. The block holds the measure, the height in whole baselines and
// the topskip. The margins center the block across and set it down the page
static void class_page(void)
{
    int *const len = s_lay.scope.len;
    const int widest = len[LEN_TEXTWIDTH];
    const int room = len[LEN_PAPERWIDTH] - (2 * LAY_INCH);
    len[LEN_TEXTWIDTH] = whole_points((room > widest) ? widest : room);
    const int skip = (s_skips[LAY_NORMAL] != 0u) ? (int)s_skips[LAY_NORMAL] * LATEX_MILLI : LAY_PT;
    const int tall = len[LEN_PAPERHEIGHT] - (2 * LAY_INCH) - ((3 * LAY_INCH) / 2);
    len[LEN_TEXTHEIGHT] = ((tall > 0) ? (tall / skip) * skip : skip) + len[LEN_TOPSKIP];
    const int across = len[LEN_PAPERWIDTH] - len[LEN_TEXTWIDTH];
    len[LEN_ODDSIDEMARGIN] = whole_points((across / 2) - LAY_INCH);
    len[LEN_EVENSIDEMARGIN] =
        whole_points(len[LEN_PAPERWIDTH] - (2 * LAY_INCH) - len[LEN_TEXTWIDTH] - len[LEN_ODDSIDEMARGIN]);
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
    // each paper's width and height in tenths of a millimeter
    static const struct
    {
        const char *name;
        int width;
        int height;
    } s_papers[6] = {{"a4paper", 2100, 2970},        {"a5paper", 1480, 2100},    {"b5paper", 1760, 2500},
                     {"executivepaper", 1842, 2667}, {"legalpaper", 2159, 3556}, {"letterpaper", 2159, 2794}};
    for (unsigned int at = 0u; at < 6u; at += 1u)
    {
        // KOMA-Script names a paper with no "paper" after it, as paper=a4
        const unsigned int length =
            (unsigned int)cellul.len(&(CatenaFinitaCfg){.src = s_papers[at].name, .cap = LATEX_NAME});
        const int short_named =
            ((to - from) + 5u == length) &&
            (memor.cmp(&(MemoriaCfg){.src = s_cli_latex.text + from, .other = s_papers[at].name, .bytes = to - from}) ==
             0);
        if (range_named(from, to, s_papers[at].name) || short_named)
        {
            // a tenth of a millimeter is a 254th of an inch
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

// The type area of KOMA-Script `width` wide and `height` high on the paper now, as \areaset sets it. The binding
// correction goes at the inner edge. The rest across goes one third inside and two thirds outside, and the rest down
// one third above and two thirds below. A head that the area holds takes 1.25 and 1.5 baselines above the text. A foot
// that the area holds takes the space below the text that the shipped PDFs measure, in thousandths of a baseline
static void area_set(int width, int height)
{
    int *const len = s_lay.scope.len;
    const int skip = (int)s_skips[LAY_NORMAL] * LATEX_MILLI;
    const int across = len[LEN_PAPERWIDTH] - s_lay.binding - width;
    const int inner = s_lay.binding + (across / 3);
    len[LEN_TEXTWIDTH] = width;
    len[LEN_ODDSIDEMARGIN] = inner - LAY_INCH;
    len[LEN_EVENSIDEMARGIN] = (across - (across / 3)) - LAY_INCH;
    len[LEN_HEADHEIGHT] = length_share(skip, 1250);
    len[LEN_HEADSEP] = length_share(skip, 1500);
    len[LEN_FOOTSKIP] = length_share(skip, 3387);
    const int head = s_lay.head_included ? len[LEN_HEADHEIGHT] + len[LEN_HEADSEP] : 0;
    const int foot = s_lay.foot_included ? length_share(skip, 3673) : 0;
    len[LEN_TEXTHEIGHT] = height - head - foot;
    len[LEN_TOPMARGIN] =
        ((len[LEN_PAPERHEIGHT] - height) / 3) + head - LAY_INCH - len[LEN_HEADHEIGHT] - len[LEN_HEADSEP];
    s_lay.head_raise = length_share(skip, 1916);
}

// The options of \documentclass from `from` to before `to` read, for the class named from `name_from` to before
// `name_to`. A book class sets chapters, and book and scrbook set two sides with chapters on the right. A class of
// KOMA-Script reads its keys: paper, BCOR and DIV, and whether its type area holds the head and the foot. The class's
// text after the command sets the size and the lengths, and its \@textblock sets the text block
static void class_read(unsigned int from, unsigned int to, unsigned int name_from, unsigned int name_to)
{
    const int sided = range_named(name_from, name_to, "book") || range_named(name_from, name_to, "scrbook");
    s_lay.book = sided || range_named(name_from, name_to, "report") || range_named(name_from, name_to, "scrreprt");
    s_lay.koma = range_named(name_from, name_to, "scrbook") || range_named(name_from, name_to, "scrreprt") ||
                 range_named(name_from, name_to, "scrartcl");
    s_lay.twoside = sided;
    s_lay.openright = sided;
    s_lay.chapters_numbered = 1;
    // A class of two sides runs heads on its pages. A class of chapters numbers and lists two levels of its headings,
    // and an article numbers and lists three
    s_lay.page_style = sided ? LAY_STYLE_HEADINGS : LAY_STYLE_PLAIN;
    s_lay.number_depth = s_lay.book ? 2u : 3u;
    s_lay.toc_depth = s_lay.book ? 2u : 3u;
    int turned = 0;
    s_lay.area_parts = 0u;
    for (unsigned int at = from; at < to;)
    {
        unsigned int key[2];
        unsigned int value[2];
        value[0] = value[1] = 0u;
        at = option_next(at, to, key, value);
        (void)paper_named(key[0], key[1]);
        if (range_named(key[0], key[1], "paper"))
        {
            (void)paper_named(value[0], value[1]);
        }
        turned = turned || range_named(key[0], key[1], "landscape");
        s_lay.twoside = range_named(key[0], key[1], "twoside") ? 1 : s_lay.twoside;
        s_lay.twoside = range_named(key[0], key[1], "oneside") ? 0 : s_lay.twoside;
        s_lay.openright = range_named(key[0], key[1], "openright") ? 1 : s_lay.openright;
        s_lay.openright = range_named(key[0], key[1], "openany") ? 0 : s_lay.openright;
        s_lay.head_included = s_lay.head_included || range_named(key[0], key[1], "headinclude");
        s_lay.foot_included = s_lay.foot_included || range_named(key[0], key[1], "footinclude");
        s_lay.binding = range_named(key[0], key[1], "BCOR") ? latex_length_read(value[0], value[1]) : s_lay.binding;
        // a DIV is a count of a few parts, far inside a word
        s_lay.area_parts = range_named(key[0], key[1], "DIV")
                               ? (unsigned int)(thousandths_read(value[0], value[1]) / 1000)
                               : s_lay.area_parts;
    }
    // the classes set \raggedbottom for one side, and leave \flushbottom of the kernel for two
    s_lay.scope.ragged_bottom = !s_lay.twoside;
    if (turned)
    {
        paper_turned();
    }
}

// The size option of the class: 0 for 10pt, 1 for 11pt and 2 for 12pt, as the class's text defines \@ptsize
static unsigned int class_size(void)
{
    unsigned int length = 0u;
    const char *const body = latex_macro_body("@ptsize", 7u, &length);
    const int size = (body != EMBED_NULL) ? thousandths_of(body, 0u, length) / 1000 : 0;
    // a size option is 0, 1 or 2
    return ((size > 0) && (size < 3)) ? (unsigned int)size : 0u;
}

// The text block that \@textblock sets, after the class's text sets its size and its lengths. The head sits its
// headsep above the text. A class of KOMA-Script takes its type area: DIV parts of the paper, of which the text takes
// DIV minus 3 each way
static void class_block(void)
{
    class_page();
    s_lay.head_raise = lay_len(LEN_HEADSEP);
    if (s_lay.koma)
    {
        // typearea takes 8, 10 and 12 parts for 10pt, 11pt and 12pt where no DIV names them
        static const unsigned int s_parts[3] = {8u, 10u, 12u};
        const unsigned int parts = s_lay.area_parts;
        const int whole = (int)(((parts > 3u) && (parts < 100u)) ? parts : s_parts[class_size()]);
        const int *const len = s_lay.scope.len;
        area_set(((len[LEN_PAPERWIDTH] - s_lay.binding) / whole) * (whole - 3),
                 (len[LEN_PAPERHEIGHT] / whole) * (whole - 3));
    }
}

// The type area that \areaset gives from `from` to before `to`: a binding correction in an option, then the width and
// the height. The option "current" keeps the correction that the class set. The place past it
static unsigned int area_read(unsigned int at, unsigned int to)
{
    unsigned int option[2];
    unsigned int width[2];
    unsigned int height[2];
    const unsigned int past = arg_read(arg_read(option_read(at, to, option), to, width), to, height);
    if ((option[1] > option[0]) && !range_named(option[0], option[1], "current"))
    {
        s_lay.binding = latex_length_read(option[0], option[1]);
    }
    area_set(latex_length_read(width[0], width[1]), latex_length_read(height[0], height[1]));
    return past;
}

// the baselines stretched by `thousandths`, as \linespread and the setspace package set them
static void stretch_set(int thousandths)
{
    s_lay.scope.stretch = (thousandths > 0) ? thousandths : 1000;
}

// the length `length` set to glue of `value` with no stretch and no shrink. A baselineskip set holds for the type's
// size now
static void length_set(unsigned int length, int value)
{
    s_lay.scope.len[length] = value;
    s_lay.scope.len_plus[length] = 0;
    s_lay.scope.len_minus[length] = 0;
    s_lay.scope.baseline_size = (length == LEN_BASELINESKIP) ? s_lay.scope.font.size : s_lay.scope.baseline_size;
}

// The place past one length that the text writes from `at`. A length is a sign and a number, then a unit of two
// letters or a length's name. The infinite units fil, fill and filll take their added letters
static unsigned int length_unit_end(unsigned int at, unsigned int to)
{
    const char *const text = s_cli_latex.text;
    unsigned int place = (unsigned int)EMBED_CALL(text_at_size_classes.end_any, TextAtSizeClassesCfg, .text = text,
                                                  .at = at, .size = to, .set = "+-.0123456789 \t");
    if ((place < to) && (text[place] == '\\'))
    {
        return latex_name_end(place + 1u, to);
    }
    place = (unsigned int)EMBED_CALL(text_at_size_classes.end_class, TextAtSizeClassesCfg, .text = text, .at = place,
                                     .size = (place + 2u < to) ? place + 2u : to, .classes = TEXT_LOWER, .set = "");
    return (unsigned int)EMBED_CALL(text_at_size_classes.end_any, TextAtSizeClassesCfg, .text = text, .at = place,
                                    .size = to, .set = "l");
}

// The place past the length that the text writes from `at`. Its stretch after "plus" and its shrink after "minus" go
// with it
static unsigned int length_end(unsigned int at, unsigned int to)
{
    const unsigned int place = length_unit_end(at, to);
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

// The stretch or the shrink of glue from `from` to before `to`, in the layout's unit. An infinite unit gives LAY_FILL
static int glue_part_read(unsigned int from, unsigned int to)
{
    const char *const found = cellul.find(
        &(CatenaFinitaCfg){.src = s_cli_latex.text + from, .cap = to - from, .other = "fil", .other_cap = 4u});
    return (found != EMBED_NULL) ? LAY_FILL : latex_length_read(from, to);
}

// The glue that the text writes from `from` to before `to` read into `glue_out`. The glue is its natural length, its
// stretch and its shrink, each in the layout's unit. The name of a length alone gives the glue that the length holds
static void glue_read(unsigned int from, unsigned int to, int glue_out[3])
{
    const unsigned int start = latex_blank_end(from, to);
    unsigned int place = length_unit_end(start, to);
    glue_out[0] = latex_length_read(start, place);
    glue_out[1] = 0;
    glue_out[2] = 0;
    const int below = (start < to) && (s_cli_latex.text[start] == '-');
    const unsigned int name_at = latex_blank_end(start + (below ? 1u : 0u), to);
    if ((name_at < to) && (s_cli_latex.text[name_at] == '\\'))
    {
        const unsigned int named = length_named(name_at + 1u, latex_name_end(name_at + 1u, to));
        const int sign = below ? -1 : 1;
        glue_out[1] = (named < LAY_LENGTHS) ? sign * length_stretch(named) : 0;
        glue_out[2] = (named < LAY_LENGTHS) ? sign * length_shrink(named) : 0;
    }
    for (unsigned int part = 0u; part < 2u; part += 1u)
    {
        const unsigned int next = latex_blank_end(place, to);
        const int plus = (next + 4u <= to) && range_named(next, next + 4u, "plus");
        const int minus = (next + 5u <= to) && range_named(next, next + 5u, "minus");
        if (!plus && !minus)
        {
            break;
        }
        const unsigned int value = next + (plus ? 4u : 5u);
        place = length_unit_end(value, to);
        glue_out[plus ? 1 : 2] = glue_part_read(value, place);
    }
}

// the length `length` set to the glue `glue`: its natural length, its stretch and its shrink
static void glue_set(unsigned int length, const int glue[3])
{
    length_set(length, glue[0]);
    s_lay.scope.len_plus[length] = glue[1];
    s_lay.scope.len_minus[length] = glue[2];
}

// The length `length` set as TeX assigns it, \parindent=0pt or \parindent 0pt, from `at`: the place past its value
static unsigned int length_assigned(unsigned int length, unsigned int at, unsigned int to)
{
    unsigned int start = latex_blank_end(at, to);
    start = ((start < to) && (s_cli_latex.text[start] == '=')) ? latex_blank_end(start + 1u, to) : start;
    const unsigned int end = length_end(start, to);
    int glue[3];
    glue_read(start, end, glue);
    glue_set(length, glue);
    return end;
}

// A parameter of the text's font set as TeX assigns it, \fontdimen5\font=4.3pt, from `at` past \fontdimen. The number
// of the parameter comes first, then the font, then the length. The ex of the font is parameter 5, kept in thousandths
// of the font's em. The call returns the place past the length
static unsigned int fontdimen_assigned(unsigned int at, unsigned int to)
{
    const char *const text = s_cli_latex.text;
    const unsigned int start = latex_blank_end(at, to);
    unsigned long long number_end = start;
    const unsigned long long number =
        EMBED_CALL(text_at_size.number, TextAtSizeCfg, .text = text, .at = start, .size = to, .end = &number_end);
    // the number ends inside the text, and the text's places are words
    unsigned int place = latex_blank_end((unsigned int)number_end, to);
    place = ((place < to) && (text[place] == '\\')) ? latex_name_end(place + 1u, to) : place;
    place = latex_blank_end(place, to);
    place = ((place < to) && (text[place] == '=')) ? latex_blank_end(place + 1u, to) : place;
    const unsigned int end = length_unit_end(place, to);
    const int size = (int)s_lay.scope.font.size;
    s_lay.ex = ((number == 5ULL) && (size > 0)) ? latex_length_read(place, end) / size : s_lay.ex;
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
        const int length = latex_length_read(value[0], value[1]);
        const int one = latex_length_read(first[0], first[1]);
        const int two = latex_length_read(other[0], other[1]);
        if (range_named(key[0], key[1], "landscape"))
        {
            paper_turned();
        }
        else if (range_named(key[0], key[1], "margin"))
        {
            geometry->left = length;
            geometry->right = length;
            geometry->top = length;
            geometry->bottom = length;
            geometry->has_left = 1;
            geometry->has_right = 1;
            geometry->has_top = 1;
            geometry->has_bottom = 1;
        }
        else if (range_named(key[0], key[1], "hmargin"))
        {
            geometry->left = one;
            geometry->right = two;
            geometry->has_left = 1;
            geometry->has_right = 1;
        }
        else if (range_named(key[0], key[1], "vmargin"))
        {
            geometry->top = one;
            geometry->bottom = two;
            geometry->has_top = 1;
            geometry->has_bottom = 1;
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
            geometry->has_width = 1;
            geometry->has_height = 1;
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
                : geometry->has_right ? paper_width - (2 * geometry->right)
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
                 : geometry->has_top                         ? paper_height - geometry->top - ((geometry->top * 3) / 2)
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

// The text block on the page from the lengths: its left, its measure, its top and its height. The block of a verso of
// two sides moves by the even margin less the odd one
static void block_set(void)
{
    const int *const len = s_lay.scope.len;
    s_lay.verso_shift = s_lay.twoside ? len[LEN_EVENSIDEMARGIN] - len[LEN_ODDSIDEMARGIN] : 0;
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
    if ((stretch != EMBED_NULL) && (stretch_length != 0u))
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
    s_lay.this_page_style = s_lay.page_style;
    s_lay.fills = 0u;
    s_lay.best = (LayBreak){.cost = LAY_INFINITE};
    s_lay.break_penalty = 0;
    floats_page_begun(s_lay.laid->items);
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
    memor.cpy(&(MemoriaCfg){.dst = s_cli_latex.number, .src = kept, .bytes = LATEX_NUMBER});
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

// the number of the page now written into `out`, in the style of its counter
static void page_number_written(char out[LATEX_NUMBER])
{
    number_written(s_lay.page_number, s_lay.page_numbering, out);
}

// The cases of the type that \spacedallcaps, \spacedlowsmallcaps and the case commands set. Each holds its case, and
// whether it sets small capitals. Then its letter-spacing in thousandths of an em, as classicthesis sets it in XeTeX
typedef struct
{
    unsigned int letters;
    int small_caps;
    int tracking;
} LayCased;

static const LayCased s_cased[4] = {
    {LAY_UPPER, 0, 180},
    {LAY_LOWER, 1, 140},
    {LAY_UPPER, 0, 0},
    {LAY_LOWER, 0, 0},
};

// the type now set in the case `cased`: its letters, its small capitals and its letter-spacing
static void cased_set(const LayCased *cased)
{
    s_lay.scope.font.letters = cased->letters;
    s_lay.scope.font.tracking = cased->tracking;
    s_lay.scope.font.shape = cased->small_caps ? LAY_CAPS : s_lay.scope.font.shape;
}

// The number of the heading of `level` now, as \thechapter, \thesection and the deeper ones write it. A book's numbers
// start at its chapter, and an article's at its section. An appendix letters its top level in capitals
static void heading_number(unsigned int level, char out[LATEX_NUMBER])
{
    const unsigned int top = s_lay.book ? 0u : 1u;
    number_written(s_lay.section[top], s_lay.appendix ? 3u : 0u, out);
    for (unsigned int part = top + 1u; part <= level; part += 1u)
    {
        char tail[LATEX_NUMBER];
        char joined[LATEX_NUMBER];
        number_written(s_lay.section[part], 0u, tail);
        number_joined(out, ".", joined);
        number_joined(joined, tail, out);
    }
}

// The number of an equation, a figure or a table whose counter is at `count`, into `out`. A book puts its chapter's
// number before it where a chapter began
static void counted_written(unsigned int count, char out[LATEX_NUMBER])
{
    number_written(count, 0u, out);
    if (s_lay.book && (s_lay.section[0] != 0u))
    {
        char head[LATEX_NUMBER];
        char joined[LATEX_NUMBER];
        heading_number(0u, head);
        number_joined(head, ".", joined);
        number_joined(joined, out, out);
    }
}

// The counters that a heading of `level` starts anew: the deeper headings, and the theorems numbered within it. A
// book's chapter starts its equations, figures and tables anew too
static void counters_reset(unsigned int level)
{
    for (unsigned int deeper = level + 1u; deeper < 6u; deeper += 1u)
    {
        s_lay.section[deeper] = 0u;
    }
    for (unsigned int kind = 0u; kind < s_lay.theorems; kind += 1u)
    {
        // a theorem's level is below six
        s_lay.theorem[kind].count = (s_lay.theorem[kind].within == (int)level + 1) ? 0u : s_lay.theorem[kind].count;
    }
    if (s_lay.book && (level == 0u))
    {
        s_lay.equation = 0u;
        s_lay.figure = 0u;
        s_lay.table = 0u;
    }
}

// the title `title` set in the type now: its short title where `shorter` and it has one
static void title_walked(const LayTitle *title, int shorter, unsigned int at)
{
    if (title->literal != EMBED_NULL)
    {
        text_string(title->literal,
                    (unsigned int)cellul.len(&(CatenaFinitaCfg){.src = title->literal, .cap = LATEX_NAME}), at);
        return;
    }
    if (shorter && (title->short_to > title->short_from))
    {
        walk(title->short_from, title->short_to, 1u);
        return;
    }
    walk(title->from, title->to, 1u);
}

// The glyphs of the words from `words` to the paragraph's last, put in a row into `out` up to `capacity`. A word's glue
// goes after it, but not after the last. The return is how wide the row is
static int words_kept(unsigned int words, LatexPlaced *out, unsigned int capacity, unsigned int *count_out)
{
    unsigned int count = 0u;
    int x = 0;
    for (unsigned int at = words; at < s_lay.words; at += 1u)
    {
        const LayWord *const word = &s_words[at];
        for (unsigned int glyph = 0u; (glyph < word->count) && (count < capacity); glyph += 1u)
        {
            LatexPlaced copied = s_cli_latex.placed[word->first + glyph];
            copied.x += x;
            out[count] = copied;
            count += 1u;
        }
        x += word->width + ((at + 1u < s_lay.words) ? word->glue : 0);
    }
    *count_out = count;
    return x;
}

// The row `row` captured in the type `font` and the case `cased`, out of the paragraph. First the ASCII number `number`
// where it is not empty, and a space of `gap` thousandths of an em after it. Then the title `title`, its short title
// where it has one. The paragraph and its glyphs stay as they were
static void row_captured(LayMark *row, const LayFont *font, const LayCased *cased, const char *number, int gap,
                         const LayTitle *title, unsigned int at)
{
    const unsigned int placed = s_cli_latex.placed_count;
    const unsigned int words = s_lay.words;
    const int was_open = s_lay.para_open;
    const int was_word = s_lay.word_open;
    const LayScope saved = scope_saved();
    s_lay.scope.font = *font;
    s_lay.capturing = 1;
    s_lay.para_open = 1;
    s_lay.word_open = 0;
    const unsigned int length = (unsigned int)cellul.len(&(CatenaFinitaCfg){.src = number, .cap = LATEX_NUMBER});
    if (length != 0u)
    {
        text_string(number, length, at);
        glue_put(gap * (int)font->size, 0, 0, 0, 1, at);
    }
    if (cased != EMBED_NULL)
    {
        cased_set(cased);
    }
    title_walked(title, 1, at);
    s_lay.capturing = 0;
    // no letter-spacing stands after the last letter
    row->width = words_kept(words, row->glyph, LAY_MARK, &row->count) -
                 ((cased != EMBED_NULL) ? cased->tracking * (int)font->size : 0);
    row->height = 0;
    row->depth = 0;
    for (unsigned int word = words; word < s_lay.words; word += 1u)
    {
        row->height = (s_words[word].height > row->height) ? s_words[word].height : row->height;
        row->depth = (s_words[word].depth > row->depth) ? s_words[word].depth : row->depth;
    }
    row->had = 1;
    s_cli_latex.placed_count = placed;
    s_lay.words = words;
    s_lay.para_open = was_open;
    s_lay.word_open = was_word;
    scope_restored(&saved);
}

// The mark of a chapter where `chapter`, or of a section, set from its number `number` and its title. The type is the
// head's. Under classicthesis a chapter's mark is its title alone in letterspaced small capitals. A section's mark
// has its number and an en space before that.
//
// Under the standard classes a mark has its number and an em before its
// title, in slanted capitals. A chapter's mark holds on both sides. The first mark on a page stays for its recto's head
static void marks_set(int chapter, const char *number, const LayTitle *title, unsigned int at)
{
    if (s_lay.quiet)
    {
        return;
    }
    const LayFont font = {.family = LAY_ROMAN,
                          .shape = s_lay.thesis ? LAY_UPRIGHT : LAY_ITALIC,
                          .size = (s_lay.thesis || s_lay.koma) ? s_sizes[3] : s_sizes[LAY_NORMAL],
                          .role = CLI_PREVIEW_ROLE_TEXT};
    const char *const shown = (s_lay.thesis && chapter) ? "" : number;
    // the first mark under the best page break keeps the mark in force above the break
    LayBreak *const best = &s_lay.best;
    if (!best->marked)
    {
        best->mark = s_lay.latest_mark;
        best->had = s_lay.first_mark.had;
    }
    LayMark *const mark = chapter ? &s_lay.chapter_mark : &s_lay.latest_mark;
    row_captured(mark, &font, s_lay.thesis ? &s_cased[1] : &s_cased[2], shown, s_lay.thesis ? 500 : 1000, title, at);
    if (chapter)
    {
        s_lay.latest_mark = s_lay.chapter_mark;
    }
    if (!s_lay.first_mark.had)
    {
        s_lay.first_mark = s_lay.latest_mark;
    }
    if (!best->marked)
    {
        best->first_after = s_lay.latest_mark;
        best->marked = 1;
    }
}

// The entry of a heading of `level` with the number `number` and the title `title` put in the table of contents. Only
// the first pass records it, with the page that it is on now
static void content_put(unsigned int level, const char *number, const LayTitle *title)
{
    if (!s_cli_latex.recording || s_lay.quiet || (level > s_lay.toc_depth) || (s_content_count >= LAY_CONTENTS))
    {
        return;
    }
    LayContent *const entry = &s_contents[s_content_count];
    *entry = (LayContent){.level = level, .title = *title};
    const unsigned int length = (unsigned int)cellul.len(&(CatenaFinitaCfg){.src = number, .cap = LATEX_NUMBER - 1u});
    memor.cpy(&(MemoriaCfg){.dst = entry->number, .src = number, .bytes = length});
    page_number_written(entry->page);
    s_content_count += 1u;
}

static void chapter_set(int numbered, int listed, int marked, const LayTitle *title, unsigned int at);

// The spaces of the headings of each level of classicthesis, in thousandths of a baseline, as its `\titlespacing` gives
// them: above each, and below each. A heading of a paragraph runs in, a baseline after its title. The package gives
// no `\titlespacing` for a subsubsection or a subparagraph, and a -1 marks those levels. Under a standard class
// titlesec reads the class's spaces there. A class of KOMA-Script does not define them by \@startsection. Thus titlesec
// puts its own: three of its unit above and two below
static const int s_thesis_before[6] = {0, 1250, 1250, -1, 1000, -1};
static const int s_thesis_after[6] = {0, 1000, 1000, -1, 1000, -1};

// The heading of `level` set, with a number where `numbered` and its level takes one. A star leaves a heading out of
// the number and the contents. The standard classes set the number and the title in bold. Under classicthesis a
// heading is at the body's size: a section's title in letterspaced small capitals, and the deeper ones in italic. A
// book's chapter sets as a chapter. A section sets the mark of the heads, and each heading that the contents reach puts
// its entry there
static void heading_set(unsigned int level, int numbered, const LayTitle *title, unsigned int at)
{
    if (level == 0u)
    {
        if (s_lay.book)
        {
            chapter_set(numbered, numbered, numbered, title, at);
            return;
        }
        level = 1u;
    }
    para_end();
    char number[LATEX_NUMBER] = {0};
    if (numbered && (level <= s_lay.number_depth))
    {
        s_lay.section[level] += 1u;
        counters_reset(level);
        heading_number(level, number);
        number_set(number);
    }
    static const unsigned int s_heading_size[6] = {LAY_NORMAL, 6u, 5u, LAY_NORMAL, LAY_NORMAL, LAY_NORMAL};
    static const int s_before[6] = {0, 1500, 1400, 1400, 1400, 1400};
    static const int s_after[6] = {0, 1000, 650, 650, 0, 0};
    const int thesis = s_lay.thesis;
    // a heading right under another heading takes no space above it, as LaTeX's \@startsection under nobreak
    const int follows = s_lay.nobreak;
    page_penalty_put(LAY_SECTION_PENALTY);
    // A level that classicthesis spaces takes its `\titlespacing`. Any other takes titlesec's own spaces under a class
    // of KOMA-Script, and the standard classes' spaces else
    const int spaced = thesis && (s_thesis_before[level] >= 0);
    // The unit of titlesec is 1ex of the font at its load. The plugin's text of classicthesis sets it, as that
    // package selects a font of its own before it loads titlesec
    const int unit = (thesis && s_lay.koma && !spaced) ? lay_len(LEN_TITLEUNIT) : 0;
    const int before =
        spaced ? length_share(baseline_skip(), s_thesis_before[level]) : ((unit != 0) ? 3 * unit : em(s_before[level]));
    vspace_added(follows ? 0 : before);
    const int body_skip = baseline_skip();
    const int after = spaced ? length_share(baseline_skip(), s_thesis_after[level])
                             : (((unit != 0) && (level <= 3u)) ? 2 * unit : em(s_after[level]));
    const LayScope saved = scope_saved();
    s_lay.scope.font = (LayFont){.family = LAY_ROMAN,
                                 .bold = thesis ? 0u : 1u,
                                 .shape = (thesis && ((level == 2u) || (level == 3u))) ? LAY_ITALIC : LAY_UPRIGHT,
                                 .size = thesis ? s_sizes[LAY_NORMAL] : s_sizes[s_heading_size[level]],
                                 .role = CLI_PREVIEW_ROLE_TEXT};
    // TeX breaks no page between a heading and the second line of the text after it. Where the heading and two lines
    // pass the foot, the page breaks above the heading
    if (level <= 3u)
    {
        page_fit(vertical_bottom() + s_lay.pending + baseline_skip() + after + (2 * body_skip));
    }
    s_lay.no_indent = 1;
    para_open(at);
    s_lay.para_heading = 1;
    s_lay.para_ragged = 1;
    s_lay.para_strut = thesis;
    const unsigned int length = (unsigned int)cellul.len(&(CatenaFinitaCfg){.src = number, .cap = LATEX_NUMBER});
    if (length != 0u)
    {
        text_string(number, length, at);
        glue_put(em(1000), 0, 0, 0, 1, at);
    }
    if (thesis && ((level == 1u) || (level == 4u)))
    {
        cased_set(&s_cased[1]);
    }
    title_walked(title, 0, at);
    if (level <= 3u)
    {
        para_end();
        scope_restored(&saved);
        vskip(after);
        s_lay.no_indent = 1;
        s_lay.nobreak = 1;
        if (level == 1u)
        {
            marks_set(0, number, title, at);
        }
        if (numbered)
        {
            content_put(level, number, title);
        }
        return;
    }
    // a heading of a paragraph runs into the text after it
    glue_put(spaced ? length_share(baseline_skip(), s_thesis_after[level]) : em(1000), 0, 0, 0, 0, at);
    scope_restored(&saved);
    s_lay.run_in_words = s_lay.words;
}

// The text after an environment or a display takes no indent. Where a blank line comes before the text, a paragraph
// starts there, and it takes its indent
static void text_goes_on(void)
{
    s_lay.no_indent = 1;
    s_lay.indent_after = 1;
}

// The end of a paragraph that a blank line or \par writes
static void paragraph_ended(void)
{
    if (s_lay.indent_after)
    {
        s_lay.no_indent = 0;
        s_lay.indent_after = 0;
    }
    para_end();
}

// Whether the open paragraph holds a heading that runs in and nothing after it. LaTeX keeps such a heading for the
// next paragraph. Thus an end of a paragraph here ends nothing
static int run_in_held(void)
{
    return (s_lay.run_in_words != 0u) && (s_lay.words == s_lay.run_in_words);
}

// a display of the formula from `from` to before `to`, read as `rows_kind` names. Each row takes a number where
// `numbered` and its row has no \nonumber or \notag
static void display_set(unsigned int from, unsigned int to, unsigned int rows_kind, int numbered, unsigned int at)
{
    if (s_lay.quiet)
    {
        return;
    }
    // the paragraph above ends with the penalty before its last line that a display sets
    const int after_text = s_lay.para_open && (s_lay.words > 0u);
    // a display outside a paragraph starts one, and \parskip goes above it
    const int starts = !s_lay.para_open && !s_lay.continued;
    s_lay.display_next = 1;
    para_end();
    s_lay.display_next = 0;
    if (starts)
    {
        vskip_shrinking(lay_len(LEN_PARSKIP), length_stretch(LEN_PARSKIP), length_shrink(LEN_PARSKIP));
    }
    s_cli_latex.placed_count = 0u;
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
    // TeX takes the short skips where the formula starts right of the line above by 2em more, as its
    // \predisplaysize gives. A display in vertical mode follows LaTeX's box of 0.6\linewidth. An alignment takes
    // the full skips
    const int above_reach = after_text ? s_lay.line_reach : (s_lay.scope.width * 6) / 10;
    const int short_skips = (rows_kind == LATEX_ROWS_NONE) && (x - s_lay.scope.left > above_reach + (2000 * (int)size));
    const unsigned int above = short_skips ? LEN_ABOVEDISPLAYSHORTSKIP : LEN_ABOVEDISPLAYSKIP;
    const unsigned int below = short_skips ? LEN_BELOWDISPLAYSHORTSKIP : LEN_BELOWDISPLAYSKIP;
    vskip_shrinking(lay_len(above), length_stretch(above), length_shrink(above));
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
        const char *const text = s_cli_latex.text;
        const int unnumbered =
            (cellul.find(&(CatenaFinitaCfg){
                 .src = text + row_from, .cap = row_to - row_from, .other = "\\nonumber", .other_cap = 9u}) !=
             EMBED_NULL) ||
            (cellul.find(&(CatenaFinitaCfg){
                 .src = text + row_from, .cap = row_to - row_from, .other = "\\notag", .other_cap = 6u}) != EMBED_NULL);
        const char *const tagged = cellul.find(
            &(CatenaFinitaCfg){.src = text + row_from, .cap = row_to - row_from, .other = "\\tag{", .other_cap = 5u});
        char number[LATEX_NUMBER] = {0};
        if (tagged != EMBED_NULL)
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
            counted_written(s_lay.equation, number);
        }
        const unsigned int length = (unsigned int)cellul.len(&(CatenaFinitaCfg){.src = number, .cap = LATEX_NUMBER});
        if (length == 0u)
        {
            continue;
        }
        number_set(number);
        const char *const labeled = cellul.find(
            &(CatenaFinitaCfg){.src = text + row_from, .cap = row_to - row_from, .other = "\\label{", .other_cap = 7u});
        if (labeled != EMBED_NULL)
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
            width += text_advance((unsigned char)shown[place], size, LATEX_FACE_SERIF, 0u);
        }
        int pen = (s_lay.scope.left + s_lay.scope.width) - x - width;
        const int rise = baselines[row];
        for (unsigned int place = 0u; place < length + 2u; place += 1u)
        {
            const unsigned int code = (unsigned char)shown[place];
            const int advance = text_advance(code, size, LATEX_FACE_SERIF, 0u);
            (void)latex_placed_put(&(LatexPlaced){.code = code,
                                                  .size = size,
                                                  .x = pen,
                                                  .y = rise,
                                                  .width = advance,
                                                  .role = CLI_PREVIEW_ROLE_TEXT,
                                                  .face = LATEX_FACE_SERIF});
            pen += advance;
        }
    }
    const unsigned int line = line_at(at);
    // \predisplaypenalty is 10000. Thus no page breaks above a display
    s_lay.break_penalty = LAY_NO_BREAK;
    const long long baseline = vertical_line(box.height, box.depth);
    const int top = px(baseline - box.height);
    const unsigned int block = block_put(line, top, 0);
    glyphs_emit(0u, s_cli_latex.placed_count, x, baseline, line);
    item_height_put(block, px(baseline + box.depth) - top);
    s_cli_latex.placed_count = 0u;
    vskip_shrinking(lay_len(below), length_stretch(below), length_shrink(below));
    text_goes_on();
    s_lay.continued = 1;
}

// the formula from `from` to before `to` set in the open word, in text style at the type's size
static void inline_math(unsigned int from, unsigned int to, unsigned int at)
{
    if (s_lay.quiet)
    {
        return;
    }
    LayWord *const word = word_open(at);
    if (word == EMBED_NULL)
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
    const unsigned int end = s_cli_latex.placed_count;
    // The formula splits into a word at each place where a line may break. The space after the atom is the word's
    // glue, and a line that breaks there drops it. Each word after the first starts its glyphs at its own left
    LayWord *piece = word;
    int left = 0;
    unsigned int glyph = word->first;
    for (unsigned int at_break = 0u; (at_break < breaks) && (s_lay.words < LAY_WORDS); at_break += 1u)
    {
        const LatexBreak *const place = &s_breaks[at_break];
        while ((glyph < end) && (s_cli_latex.placed[glyph].x < place->next - left))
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
            s_cli_latex.placed[later].x -= moved;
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
    const unsigned int placed = s_cli_latex.placed_count;
    const unsigned int words = s_lay.words;
    const int was_open = s_lay.para_open;
    const int was_word = s_lay.word_open;
    s_lay.capturing = 1;
    s_lay.para_open = 1;
    s_lay.word_open = 0;
    walk(from, to, 1u);
    s_lay.capturing = 0;
    s_lay.label_width = words_kept(words, s_lay.label, LAY_LABEL, &s_lay.label_count);
    s_cli_latex.placed_count = placed;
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
        const unsigned int face = text_face(font);
        const unsigned int flags = text_flags(font);
        const unsigned int code = figure_shown((unsigned char)bytes[at], font->family, face, flags);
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
        page_penalty_put(LAY_LIST_PENALTY);
        vspace_shrinking(lay_len(LEN_ITEMSEP), length_stretch(LEN_ITEMSEP), length_shrink(LEN_ITEMSEP));
    }
    s_lay.list_count[level] += 1u;
    const unsigned int kind = s_lay.list_kind[level];
    s_lay.label_right = s_lay.scope.left - lay_len(LEN_LABELSEP);
    if (kind == LAY_DESCRIPTION)
    {
        // The term runs in from the list's outer margin, then the text after a label's space. The term is bold, and
        // classicthesis sets it in letterspaced small capitals instead
        s_lay.no_indent = 1;
        para_open(at);
        s_lay.para_indent = -s_lay.list_margin[level];
        const LayFont font = s_lay.scope.font;
        s_lay.scope.font.bold = s_lay.thesis ? 0u : 1u;
        if (s_lay.thesis)
        {
            cased_set(&s_cased[1]);
        }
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

// The lengths that the depth of a list sets, as \@listi to \@listvi set them
static const unsigned int s_list_lengths[LAY_LIST_LENGTHS] = {LEN_TOPSEP, LEN_PARTOPSEP, LEN_ITEMSEP, LEN_PARSEP};

// The lengths of a list `level` lists deep read from the assignments from `from` to before `to`. A length that they do
// not assign keeps the value that it has there
static void list_level_read(unsigned int level, unsigned int from, unsigned int to)
{
    if ((level == 0u) || (level > LAY_LIST_LEVELS))
    {
        return;
    }
    const LayScope saved = scope_saved();
    walk(from, to, 1u);
    for (unsigned int at = 0u; at < LAY_LIST_LENGTHS; at += 1u)
    {
        int *const glue = s_lay.list_glue[level - 1u][at];
        glue[0] = lay_len(s_list_lengths[at]);
        glue[1] = length_stretch(s_list_lengths[at]);
        glue[2] = length_shrink(s_list_lengths[at]);
    }
    s_lay.list_level_set[level - 1u] = 1;
    scope_restored(&saved);
}

// the left margin of a list at the depth now, in the layout's unit
static int list_margin_now(void)
{
    const unsigned int depth = s_lay.scope.list_depth;
    return em(s_list_margins[(depth < 4u) ? depth : 3u]);
}

// The spaces of a list or a quote as it begins, in the scope that it keeps. Its depth sets its lengths. Above it go
// the topsep and the \parskip of the text around it, and also the partopsep where it is `vertical`. Its own \parskip is
// `parsep`, or the parsep where that is EMBED_NULL. A list right under a heading takes no topsep. A list that starts an
// item takes no space at all
static void list_opened(int vertical, const int *parsep)
{
    const int outer[3] = {lay_len(LEN_PARSKIP), length_stretch(LEN_PARSKIP), length_shrink(LEN_PARSKIP)};
    const unsigned int depth = s_lay.scope.list_depth;
    s_lay.scope.list_depth += 1u;
    for (unsigned int at = 0u; (depth < LAY_LIST_LEVELS) && s_lay.list_level_set[depth] && (at < LAY_LIST_LENGTHS);
         at += 1u)
    {
        glue_set(s_list_lengths[at], s_lay.list_glue[depth][at]);
    }
    const int own[3] = {lay_len(LEN_PARSEP), length_stretch(LEN_PARSEP), length_shrink(LEN_PARSEP)};
    glue_set(LEN_PARSKIP, (parsep != EMBED_NULL) ? parsep : own);
    length_set(LEN_PARINDENT, 0);
    if (s_lay.label_pending)
    {
        return;
    }
    if (s_lay.nobreak)
    {
        vskip_shrinking(outer[0], outer[1], outer[2]);
    }
    else
    {
        int part_stretch = 0;
        int part_shrink = 0;
        const int part = partopsep(&part_stretch, &part_shrink);
        page_penalty_put(LAY_LIST_PENALTY);
        vspace_shrinking(lay_len(LEN_TOPSEP) + outer[0] + (vertical ? part : 0),
                         length_stretch(LEN_TOPSEP) + outer[1] + (vertical ? part_stretch : 0),
                         length_shrink(LEN_TOPSEP) + outer[2] + (vertical ? part_shrink : 0));
    }
    // the first paragraph puts the list's own \parskip back
    vskip_shrinking(-lay_len(LEN_PARSKIP), -length_stretch(LEN_PARSKIP), -length_shrink(LEN_PARSKIP));
}

// The space under a list or a quote as it ends, before its scope goes: the topsep, and the partopsep where it is
// `vertical`. The center environment and its kin take the same space above and under them
static void list_closed(int vertical)
{
    int part_stretch = 0;
    int part_shrink = 0;
    const int part = partopsep(&part_stretch, &part_shrink);
    page_penalty_put(LAY_LIST_PENALTY);
    vspace_shrinking(lay_len(LEN_TOPSEP) + (vertical ? part : 0),
                     length_stretch(LEN_TOPSEP) + (vertical ? part_stretch : 0),
                     length_shrink(LEN_TOPSEP) + (vertical ? part_shrink : 0));
}

// A list of `kind` whose body runs from `from` to before `to`, at the left margin `margin`, or at its depth's where
// that is 0
static void list_set(unsigned int kind, unsigned int from, unsigned int to, int margin)
{
    const int vertical = !s_lay.para_open && !s_lay.continued;
    para_end();
    if (s_lay.lists >= LAY_LISTS)
    {
        walk(from, to, 1u);
        return;
    }
    const LayScope saved = scope_saved();
    const unsigned int level = s_lay.lists;
    const int left = (margin > 0) ? margin : list_margin_now();
    list_opened(vertical, EMBED_NULL);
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
    list_closed(vertical);
    scope_restored(&saved);
    text_goes_on();
}

static void size_put(unsigned int place);

// The options of Verbatim from `at` to before `to`, as fancyvrb and fvextra read them. The key fontsize names a size
// command, and the key breaklines says whether a long line breaks. Any other key passes
static void fancy_read(unsigned int at, unsigned int to)
{
    const char *const text = s_cli_latex.text;
    while (at < to)
    {
        unsigned int key[2];
        unsigned int value[2];
        at = option_next(at, to, key, value);
        if (range_named(key[0], key[1], "breaklines"))
        {
            s_lay.scope.fancy_breaks = !range_named(value[0], value[1], "false");
        }
        if (range_named(key[0], key[1], "fontsize") && (value[1] > value[0] + 1u) && (text[value[0]] == '\\'))
        {
            const unsigned int found = command_found(value[0] + 1u, latex_name_end(value[0] + 1u, value[1]));
            // a size's place is below ten
            s_lay.scope.fancy_size = ((found != s_command_count) && (s_commands[found].handler == T_SIZE))
                                         ? (unsigned int)s_commands[found].value + 1u
                                         : 0u;
        }
    }
}

// The end of the part of a line of code that starts at the glyph `first` of the `count` placed ones. The part ends
// before the column `most`, at its last space, or at any glyph where it has no space
static unsigned int code_part_end(unsigned int first, unsigned int count, int most, int cell)
{
    const LatexPlaced *const glyph = s_cli_latex.placed;
    unsigned int end = first + 1u;
    while ((end < count) && (glyph[end].x < (most * cell)))
    {
        end += 1u;
    }
    if (end >= count)
    {
        return count;
    }
    for (unsigned int at = end; at > first + 1u; at -= 1u)
    {
        if (glyph[at].x > (glyph[at - 1u].x + cell))
        {
            return at;
        }
    }
    return end;
}

// The parts of the placed line of code after its first one, which ends before the glyph `at`. Each goes on a line of
// its own, four cells past the start of the text, as fvextra sets them. Its mark is an arrow that ends two cells before
// it
static void code_parts_set(unsigned int at, int measure, int cell, int height, int depth, unsigned int line)
{
    const unsigned int count = s_cli_latex.placed_count;
    const unsigned int tiny = s_sizes[0];
    const LatexPlaced mark = {.code = 0x21AAu,
                              .size = tiny,
                              .width = text_advance(0x21AAu, tiny, LATEX_FACE_MATH, 0u),
                              .role = s_lay.scope.font.role,
                              .face = LATEX_FACE_MATH};
    const int start = s_cli_latex.placed[0].x + (4 * cell);
    // a line takes one glyph at least, in a measure of any width
    const int most = (measure > start) ? (measure - start) / cell : 0;
    while (at < count)
    {
        const int from = s_cli_latex.placed[at].x;
        const unsigned int end = code_part_end(at, count, (from / cell) + most, cell);
        const long long baseline = vertical_line(height, depth);
        glyphs_emit(at, end - at, (s_lay.scope.left + start) - from, baseline, line);
        row_emit(&mark, 1u, ((s_lay.scope.left + start) - (2 * cell)) - mark.width, baseline);
        at = end;
    }
}

// the lines of a verbatim body from `from` to before `to`, each in the monospaced type with its spaces kept
static void verbatim_set(unsigned int from, unsigned int to, unsigned int at, int breaks)
{
    para_end();
    if (s_lay.quiet)
    {
        return;
    }
    topsep_put();
    const char *const text = s_cli_latex.text;
    const unsigned int size = s_lay.scope.font.size;
    const unsigned int code_size = family_size(LAY_MONO, size);
    const int cell = code_cell(code_size);
    // the newline right after \begin starts no line
    unsigned int line_from = from;
    const unsigned int first_end = (unsigned int)EMBED_CALL(text_at_size_classes.end_any, TextAtSizeClassesCfg,
                                                            .text = text, .at = from, .size = to, .set = " \t");
    line_from = ((first_end < to) && (text[first_end] == '\n')) ? first_end + 1u : from;
    const unsigned int line = line_at(at);
    int top = 0;
    unsigned int block = 0u;
    int first = 1;
    while (line_from < to)
    {
        unsigned int line_to = (unsigned int)EMBED_CALL(text_at_size_classes.to_any, TextAtSizeClassesCfg, .text = text,
                                                        .at = line_from, .size = to, .set = "\n");
        const unsigned int after = (line_to < to) ? line_to + 1u : to;
        if ((line_to >= to) && (latex_blank_end(line_from, to) >= to))
        {
            break;
        }
        line_to = ((line_to > line_from) && (text[line_to - 1u] == '\r')) ? line_to - 1u : line_to;
        s_cli_latex.placed_count = 0u;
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
                                                      .size = code_size,
                                                      .x = (int)column * cell,
                                                      .width = cell,
                                                      .role = s_lay.scope.font.role,
                                                      .face = LATEX_FACE_CODE});
            }
            column += 1u;
        }
        const long long baseline = vertical_line(700 * (int)size, 200 * (int)size);
        if (first)
        {
            top = px(baseline - (700 * (int)size));
            block = block_put(line, top, 0);
            first = 0;
        }
        // the lines of code that break are those of Verbatim, at the measure of the text
        const int measure = s_lay.scope.width;
        const unsigned int part = (breaks && (s_cli_latex.placed_count > 0u))
                                      ? code_part_end(0u, s_cli_latex.placed_count, measure / cell, cell)
                                      : s_cli_latex.placed_count;
        glyphs_emit(0u, part, s_lay.scope.left, baseline, line);
        code_parts_set(part, measure, cell, 700 * (int)size, 200 * (int)size, line);
        line_from = after;
    }
    s_cli_latex.placed_count = 0u;
    if (!first)
    {
        item_height_put(block, px(vertical_bottom()) - top);
    }
    topsep_put();
    text_goes_on();
}

// the parts of a long table, each ended by its command: its first head, its head, its foot and its last foot
#define LAY_FIRSTHEAD 0u
#define LAY_HEAD 1u
#define LAY_FOOT 2u
#define LAY_LASTFOOT 3u
#define LAY_PARTS 4u

// the commands that end the parts of a long table, in the order of the parts, and their lengths
static const char *const s_part_ends[LAY_PARTS] = {"\\endfirsthead", "\\endhead", "\\endfoot", "\\endlastfoot"};
static const unsigned int s_part_lengths[LAY_PARTS] = {13u, 8u, 8u, 12u};

// One rule across a table: the space above it, its thickness, and the space below it. Then the columns it spans, from
// `first` to before `last`. A rule of no thickness is space alone
typedef struct
{
    int above;
    int thickness;
    int below;
    unsigned int first;
    unsigned int last;
} LayRule;

// one cell of a table that spans columns, as the pass over the widths finds it: its first column, its span and its
// width
typedef struct
{
    unsigned int column;
    unsigned int span;
    int width;
} LaySpan;

// One table as its column specification and its rows set it. First the count of its columns. Each column has its
// alignment, its fixed width, and the range of the declarations of its >{}. An @{} at a place between columns takes the
// \tabcolsep at both sides of it, and bars stand at each place.
//
// Then each column's width, the left and the right of its
// cell, and the left and the right of its text. A part of a long table has its range, and whether the table has it.
// Then the place where the body starts, the height of the foot, and whether the page now began in the table. Then the
// table's width and its left, and the thickness of a bar. Then the struts of a row, the source's line, and whether the
// table is long. Last, the cells that span columns
typedef struct
{
    unsigned int cols;
    char align[LAY_COLUMNS];
    int fixed[LAY_COLUMNS];
    unsigned int before[LAY_COLUMNS][2];
    int bare[LAY_COLUMNS + 1u];
    unsigned int bars[LAY_COLUMNS + 1u];
    int widths[LAY_COLUMNS];
    int cell_left[LAY_COLUMNS];
    int cell_right[LAY_COLUMNS];
    int text_left[LAY_COLUMNS];
    int text_right[LAY_COLUMNS];
    unsigned int part[LAY_PARTS][2];
    int has_part[LAY_PARTS];
    unsigned int body;
    int foot_height;
    int turned;
    int total;
    int left;
    int rule;
    int strut_height;
    int strut_depth;
    unsigned int line;
    int long_table;
    LaySpan spans[LAY_SPANS];
    unsigned int span_count;
} LayTable;

// the number of the text from `from` to before `to`, 0 where none reads, and the place past it into `end_out`
static unsigned int number_read(unsigned int from, unsigned int to, unsigned int *end_out)
{
    unsigned long long end = from;
    const unsigned long long number = EMBED_CALL(text_at_size.number, TextAtSizeCfg, .text = s_cli_latex.text,
                                                 .at = latex_blank_end(from, to), .size = to, .end = &end);
    // a place inside the text is far inside what a word holds, and a count of columns is small
    *end_out = (unsigned int)end;
    return (number < LAY_COLUMNS * 4ULL) ? (unsigned int)number : LAY_COLUMNS * 4u;
}

// The column specification from `from` to before `to` read into `table`, as the array package reads it. A *{n}{...}
// repeats its columns n times, `depth` deep
static void table_spec_read(LayTable *table, unsigned int from, unsigned int to, unsigned int depth)
{
    const char *const text = s_cli_latex.text;
    unsigned int before[2] = {0u, 0u};
    unsigned int at = from;
    while ((at < to) && (table->cols < LAY_COLUMNS))
    {
        const char byte = text[at];
        unsigned int range[2];
        char letter = '\0';
        int fixed = 0;
        if (byte == '|')
        {
            table->bars[table->cols] += 1u;
            at += 1u;
        }
        else if ((byte == 'l') || (byte == 'c') || (byte == 'r') || (byte == 'X'))
        {
            letter = (byte == 'X') ? 'l' : byte;
            at += 1u;
        }
        else if ((byte == 'p') || (byte == 'm') || (byte == 'b'))
        {
            at = arg_read(at + 1u, to, range);
            letter = 'p';
            fixed = latex_length_read(range[0], range[1]);
        }
        else if ((byte == '@') || (byte == '!'))
        {
            at = arg_read(at + 1u, to, range);
            table->bare[table->cols] = table->bare[table->cols] || (byte == '@');
        }
        else if (byte == '>')
        {
            at = arg_read(at + 1u, to, before);
        }
        else if (byte == '<')
        {
            at = arg_read(at + 1u, to, range);
        }
        else if (byte == '*')
        {
            unsigned int times_range[2];
            unsigned int repeated[2];
            at = arg_read(arg_read(at + 1u, to, times_range), to, repeated);
            unsigned int times_end = times_range[0];
            const unsigned int times = number_read(times_range[0], times_range[1], &times_end);
            for (unsigned int time = 0u; (time < times) && (depth < 4u) && (table->cols < LAY_COLUMNS); time += 1u)
            {
                table_spec_read(table, repeated[0], repeated[1], depth + 1u);
            }
        }
        else
        {
            at += 1u;
        }
        if (letter != '\0')
        {
            const unsigned int column = table->cols;
            table->align[column] = letter;
            table->fixed[column] = fixed;
            table->before[column][0] = before[0];
            table->before[column][1] = before[1];
            table->cols += 1u;
            before[0] = 0u;
            before[1] = 0u;
        }
    }
}

// whether the name from `from` to before `to` is a command that ends a part of a long table
static int part_ended(unsigned int from, unsigned int to)
{
    for (unsigned int part = 0u; part < LAY_PARTS; part += 1u)
    {
        if (range_named(from, to, s_part_ends[part] + 1))
        {
            return 1;
        }
    }
    return 0;
}

// The arguments of a rule across columns from `at`, as \cline and \cmidrule of booktabs take them. The option goes into
// `option`, and the range of the columns into `columns`. A trim in parentheses passes. The call returns the place past
// them
static unsigned int column_rule_read(unsigned int at, unsigned int to, unsigned int option[2], unsigned int columns[2])
{
    const char *const text = s_cli_latex.text;
    unsigned int past = option_read(at, to, option);
    const unsigned int paren = latex_blank_end(past, to);
    past = ((paren < to) && (text[paren] == '('))
               ? (unsigned int)EMBED_CALL(text_at_size_classes.to_any, TextAtSizeClassesCfg, .text = text, .at = paren,
                                          .size = to, .set = ")") +
                     1u
               : past;
    return arg_read(past, to, columns);
}

// the length that the register `length` holds, 0 where a row of the plugin names no register
static int register_len(int length)
{
    return ((unsigned int)length < LAY_LENGTHS) ? lay_len((unsigned int)length) : 0;
}

// The rules that start a row of `table` from `from` to before `to`, read into `rules` with their count into
// `count_out`. A command of a rule is one whose row in the plugin names a rule. Its row names the registers of its
// thickness, of the space above it and of the space below it. An option gives a thickness, or a space for a space. A
// command that ends a part of a long table passes. The call returns the place past them
static unsigned int table_rules(const LayTable *table, unsigned int from, unsigned int to, LayRule *rules,
                                unsigned int *count_out)
{
    const char *const text = s_cli_latex.text;
    unsigned int at = latex_blank_end(from, to);
    unsigned int count = 0u;
    int hlined = 0;
    while ((at < to) && (text[at] == '\\'))
    {
        const unsigned int name = at + 1u;
        const unsigned int name_end = latex_name_end(name, to);
        LayRule rule = {0, 0, 0, 0u, table->cols};
        unsigned int option[2] = {name_end, name_end};
        unsigned int past = name_end;
        const unsigned int found = command_found(name, name_end);
        const LayCommand *const command = (found < s_command_count) ? &s_commands[found] : EMBED_NULL;
        const unsigned int handler = (command != EMBED_NULL) ? command->handler : 0u;
        if (handler == T_HLINE)
        {
            // two \hline in a row stand \doublerulesep apart
            rule.above = hlined ? em(200) : 0;
            rule.thickness = register_len(command->value);
        }
        else if (handler == T_TABLERULE)
        {
            past = option_read(name_end, to, option);
            rule.above = register_len(command->other);
            rule.below = register_len(command->third);
            rule.thickness =
                (option[1] > option[0]) ? latex_length_read(option[0], option[1]) : register_len(command->value);
        }
        else if (handler == T_COLUMNRULE)
        {
            unsigned int columns[2];
            past = column_rule_read(name_end, to, option, columns);
            unsigned int first_end = columns[0];
            const unsigned int first = number_read(columns[0], columns[1], &first_end);
            unsigned int last_end = first_end;
            const unsigned int last = ((first_end < columns[1]) && (text[first_end] == '-'))
                                          ? number_read(first_end + 1u, columns[1], &last_end)
                                          : first;
            rule.first = ((first > 0u) && (first <= table->cols)) ? first - 1u : 0u;
            rule.last = ((last > rule.first) && (last <= table->cols)) ? last : table->cols;
            rule.thickness =
                (option[1] > option[0]) ? latex_length_read(option[0], option[1]) : register_len(command->value);
            rule.above = register_len(command->other);
            rule.below = register_len(command->third);
        }
        else if (handler == T_LINESPACE)
        {
            past = option_read(name_end, to, option);
            rule.above =
                (option[1] > option[0]) ? latex_length_read(option[0], option[1]) : register_len(command->value);
        }
        else if (part_ended(name, name_end))
        {
            at = latex_blank_end(name_end, to);
            hlined = 0;
            continue;
        }
        else
        {
            break;
        }
        hlined = handler == T_HLINE;
        if (count < LAY_ROW_RULES)
        {
            rules[count] = rule;
            count += 1u;
        }
        at = latex_blank_end(past, to);
    }
    *count_out = count;
    return at;
}

// the height that the rules `rules`, `count` of them, take with their spaces
static int rules_height(const LayRule *rules, unsigned int count)
{
    int height = 0;
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        height += rules[at].above + rules[at].thickness + rules[at].below;
    }
    return height;
}

// The tolerance and the stretch of \sloppy at the type's size now. LaTeX sets them in each box of text: a cell of a
// fixed width, a footnote, a float and a minipage
static void sloppy_set(void)
{
    s_lay.scope.tolerance[1] = 9999;
    // three ems of the type's size, far inside an int
    length_set(LEN_EMERGENCYSTRETCH, 3000 * (int)s_lay.scope.font.size);
}

// The words of the cell `made` broken into lines `measure` wide, the end of each line marked as forced. The cell's
// width is that of its widest line. Its height is the ink above its first baseline, and its depth all the ink below
// it. Struts `strut_height` high and `strut_depth` deep stand in its first line and its last, as \@arstrut stands
static void cell_measured(LayCell *made, int measure, int strut_height, int strut_depth)
{
    const unsigned int first = made->first;
    unsigned int end = first + made->words;
    made->width = 0;
    made->height = strut_height;
    made->depth = strut_depth;
    if (end == first)
    {
        return;
    }
    const int paragraph = made->align == 'p';
    lines_broken(first, end, measure, 0, paragraph ? made->way : LAY_LEFT, paragraph ? made->ragged_skip : 0);
    // the cell's words are the last, and a word that a line breaks is a word on each of its lines
    end = s_lay.words;
    made->words = end - first;
    for (unsigned int stop = end; stop > first; stop = s_from[stop])
    {
        s_words[stop - 1u].forced = 1;
    }
    int below = 0;
    for (unsigned int start = first; start < end;)
    {
        unsigned int stop = start;
        long long natural = s_words[start].width;
        int height = s_words[start].height;
        int depth = s_words[start].depth;
        while (!s_words[stop].forced)
        {
            stop += 1u;
            natural += s_words[stop - 1u].glue + s_words[stop].width;
            height = (s_words[stop].height > height) ? s_words[stop].height : height;
            depth = (s_words[stop].depth > depth) ? s_words[stop].depth : depth;
        }
        // a line of a cell is far narrower than what an int holds
        made->width = (natural > made->width) ? (int)natural : made->width;
        if (start == first)
        {
            made->height = (height > strut_height) ? height : strut_height;
        }
        else
        {
            below += made->skip;
        }
        made->depth = below + ((depth > strut_depth) ? depth : strut_depth);
        start = stop + 1u;
    }
}

// The cell from `from` to before `to` in the column `column` of `table` captured into `made`. Its words set at their
// natural widths, then break into lines where its column has a fixed width. The declarations of the column's >{} set
// before them. A \multicolumn gives its own span and alignment. The call returns the count of the columns it spans
static unsigned int cell_captured(const LayTable *table, unsigned int from, unsigned int to, unsigned int column,
                                  LayCell *made)
{
    const char *const text = s_cli_latex.text;
    unsigned int cell_from = from;
    unsigned int cell_to = to;
    unsigned int span = 1u;
    char align = table->align[column];
    int fixed = table->fixed[column];
    unsigned int before[2] = {table->before[column][0], table->before[column][1]};
    const unsigned int lead = latex_blank_end(from, to);
    if ((lead < to) && (text[lead] == '\\') && range_named(lead + 1u, latex_name_end(lead + 1u, to), "multicolumn"))
    {
        unsigned int count_range[2];
        unsigned int spec_range[2];
        unsigned int body_range[2];
        unsigned int past = arg_read(latex_name_end(lead + 1u, to), to, count_range);
        past = arg_read(past, to, spec_range);
        (void)arg_read(past, to, body_range);
        unsigned int count_end = count_range[0];
        const unsigned int spans = number_read(count_range[0], count_range[1], &count_end);
        span = (spans > 0u) ? spans : 1u;
        const unsigned int letter =
            (unsigned int)EMBED_CALL(text_at_size_classes.to_any, TextAtSizeClassesCfg, .text = text,
                                     .at = spec_range[0], .size = spec_range[1], .set = "lcrp");
        align = (letter < spec_range[1]) ? text[letter] : 'c';
        if (align == 'p')
        {
            unsigned int width_range[2];
            (void)arg_read(letter + 1u, spec_range[1], width_range);
            fixed = latex_length_read(width_range[0], width_range[1]);
        }
        before[0] = 0u;
        before[1] = 0u;
        cell_from = body_range[0];
        cell_to = body_range[1];
    }
    *made = (LayCell){.column = column, .span = span, .align = align, .first = s_lay.words};
    const LayScope saved = scope_saved();
    length_set(LEN_PARSKIP, 0);
    if (align == 'p')
    {
        s_lay.scope.left = 0;
        s_lay.scope.width = fixed;
        sloppy_set();
    }
    s_lay.scope.align = (align == 'p') ? LAY_JUSTIFY : LAY_LEFT;
    s_lay.para_open = 1;
    s_lay.word_open = 0;
    s_lay.capturing = 1;
    s_lay.sf = 1000;
    walk(before[0], before[1], 1u);
    walk(cell_from, cell_to, 1u);
    s_lay.capturing = 0;
    s_lay.para_open = 0;
    s_lay.word_open = 0;
    made->way = s_lay.scope.align;
    made->ragged_skip = s_lay.scope.ragged_skip;
    made->skip = baseline_skip();
    made->words = s_lay.words - made->first;
    // the cell's own tolerance and stretch break its lines
    cell_measured(made, (align == 'p') ? fixed : LAY_FILL, table->strut_height, table->strut_depth);
    scope_restored(&saved);
    return span;
}

// The row from `from` to before `to` of `table` read: its rules into `rules` with their count into `rule_count`, and
// its cells captured into s_cells. The row's height and depth go into `height_out` and `depth_out`, the struts of a
// row in them. The call returns the count of its cells, 0 for a row of rules alone
static unsigned int table_row_read(const LayTable *table, unsigned int from, unsigned int to, LayRule *rules,
                                   unsigned int *rule_count, int *height_out, int *depth_out)
{
    s_cli_latex.placed_count = 0u;
    s_lay.words = 0u;
    const unsigned int body = table_rules(table, from, to, rules, rule_count);
    *height_out = table->strut_height;
    *depth_out = table->strut_depth;
    if (latex_blank_end(body, to) >= to)
    {
        return 0u;
    }
    unsigned int cells[LAY_COLUMNS][2];
    const unsigned int count = latex_rows(body, to, cells, LAY_COLUMNS, 1);
    unsigned int column = 0u;
    unsigned int made = 0u;
    for (unsigned int cell = 0u; (cell < count) && (column < table->cols); cell += 1u)
    {
        LayCell *const one = &s_cells[made];
        column += cell_captured(table, cells[cell][0], cells[cell][1], column, one);
        *height_out = (one->height > *height_out) ? one->height : *height_out;
        *depth_out = (one->depth > *depth_out) ? one->depth : *depth_out;
        made += 1u;
    }
    return made;
}

// the first row from `at` to before `to`: its range into `row_out`, and the place of the row after it, `to` where none
// is
static unsigned int table_row_next(unsigned int at, unsigned int to, unsigned int row_out[2])
{
    unsigned int rows[2][2];
    const unsigned int count = latex_rows(at, to, rows, 2u, 0);
    row_out[0] = rows[0][0];
    row_out[1] = rows[0][1];
    return (count > 1u) ? rows[1][0] : to;
}

// the height that the rows from `from` to before `to` of `table` take, with their rules
static int table_range_height(const LayTable *table, unsigned int from, unsigned int to)
{
    int total = 0;
    for (unsigned int at = from; at < to;)
    {
        unsigned int row[2];
        const unsigned int next = table_row_next(at, to, row);
        LayRule rules[LAY_ROW_RULES];
        unsigned int rule_count = 0u;
        int height = 0;
        int depth = 0;
        const unsigned int cells = table_row_read(table, row[0], row[1], rules, &rule_count, &height, &depth);
        total += rules_height(rules, rule_count) + ((cells > 0u) ? height + depth : 0);
        at = next;
    }
    s_cli_latex.placed_count = 0u;
    s_lay.words = 0u;
    return total;
}

// The places of the columns of `table` across it from their widths. They are the left and the right of each cell and
// of its text, and the table's width. A cell's text stands \tabcolsep inside its cell at each side that no @{} takes
static void table_places(LayTable *table)
{
    const int sep = lay_len(LEN_TABCOLSEP);
    int x = 0;
    for (unsigned int column = 0u; column < table->cols; column += 1u)
    {
        x += (int)table->bars[column] * table->rule;
        table->cell_left[column] = x;
        x += table->bare[column] ? 0 : sep;
        table->text_left[column] = x;
        x += table->widths[column];
        table->text_right[column] = x;
        x += table->bare[column + 1u] ? 0 : sep;
        table->cell_right[column] = x;
    }
    table->total = x + ((int)table->bars[table->cols] * table->rule);
}

// The widths of the columns of `table` from the cells of its rows from `from` to before `to`. A column of a fixed width
// keeps it. Any other column takes the width of its widest cell. A cell that spans columns widens the last of them
// where they hold it not
static void table_widths(LayTable *table, unsigned int from, unsigned int to)
{
    for (unsigned int column = 0u; column < table->cols; column += 1u)
    {
        table->widths[column] = (table->align[column] == 'p') ? table->fixed[column] : 0;
    }
    table->span_count = 0u;
    for (unsigned int at = from; at < to;)
    {
        unsigned int row[2];
        const unsigned int next = table_row_next(at, to, row);
        LayRule rules[LAY_ROW_RULES];
        unsigned int rule_count = 0u;
        int height = 0;
        int depth = 0;
        const unsigned int cells = table_row_read(table, row[0], row[1], rules, &rule_count, &height, &depth);
        for (unsigned int cell = 0u; cell < cells; cell += 1u)
        {
            const LayCell *const one = &s_cells[cell];
            if ((one->span == 1u) && (table->align[one->column] != 'p'))
            {
                table->widths[one->column] =
                    (one->width > table->widths[one->column]) ? one->width : table->widths[one->column];
            }
            else if ((one->span > 1u) && (table->span_count < LAY_SPANS))
            {
                table->spans[table->span_count] = (LaySpan){one->column, one->span, one->width};
                table->span_count += 1u;
            }
        }
        at = next;
    }
    s_cli_latex.placed_count = 0u;
    s_lay.words = 0u;
    table_places(table);
    for (unsigned int at = 0u; at < table->span_count; at += 1u)
    {
        const LaySpan *const span = &table->spans[at];
        const unsigned int last =
            (span->column + span->span <= table->cols) ? span->column + span->span - 1u : table->cols - 1u;
        const int room = table->text_right[last] - table->text_left[span->column];
        if (span->width > room)
        {
            table->widths[last] += span->width - room;
            table_places(table);
        }
    }
}

// the cell `cell` of `table` set with its first baseline at `baseline`, each of its lines out by the cell's alignment
static void cell_emit(const LayTable *table, const LayCell *cell, long long baseline)
{
    const unsigned int last =
        (cell->column + cell->span <= table->cols) ? cell->column + cell->span - 1u : table->cols - 1u;
    const long long room = table->text_right[last] - table->text_left[cell->column];
    const unsigned int way = (cell->align == 'p')   ? cell->way
                             : (cell->align == 'r') ? LAY_RIGHT
                             : (cell->align == 'c') ? LAY_CENTER
                                                    : LAY_LEFT;
    const unsigned int end = cell->first + cell->words;
    long long line_baseline = baseline;
    for (unsigned int start = cell->first; start < end;)
    {
        unsigned int stop = start;
        long long natural = s_words[start].width;
        long long stretch = 0;
        while (!s_words[stop].forced)
        {
            natural += s_words[stop].glue + s_words[stop + 1u].width;
            stretch += s_words[stop].stretch;
            stop += 1u;
        }
        // a cell of a fixed width holds a paragraph, whose lines hang. The text of any other cell is a box
        const int hang = (cell->align == 'p') ? word_hang(&s_words[start], LAY_HANG_LEFT) : 0;
        natural -= (cell->align == 'p') ? hang + word_hang(&s_words[stop], LAY_HANG_RIGHT) : 0;
        const long long spare = room - natural;
        const int justify = (way == LAY_JUSTIFY) && (stop + 1u < end) && (spare > 0) && (stretch > 0);
        // a line that passes the cell's measure starts at its left
        const long long out = (spare > 0) ? spare : 0;
        long long x = (long long)table->left + table->text_left[cell->column] - hang +
                      ((way == LAY_RIGHT) ? out : ((way == LAY_CENTER) ? out / 2 : 0));
        for (unsigned int word = start; word <= stop; word += 1u)
        {
            // a place on the page is far inside what an int holds
            glyphs_emit(s_words[word].first, s_words[word].count, (int)x, line_baseline, table->line);
            x += s_words[word].width + s_words[word].glue + (justify ? (spare * s_words[word].stretch) / stretch : 0);
        }
        line_baseline += cell->skip;
        start = stop + 1u;
    }
}

// the rules `rules`, `count` of them, set across `table` under what the vertical list holds, each with its spaces
static void table_rules_set(const LayTable *table, const LayRule *rules, unsigned int count)
{
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        const LayRule *const rule = &rules[at];
        vskip(rule->above);
        if (rule->thickness > 0)
        {
            const unsigned int first = (rule->first < table->cols) ? rule->first : 0u;
            const unsigned int last = ((rule->last > first) && (rule->last <= table->cols)) ? rule->last : table->cols;
            const int x_from = (first == 0u) ? 0 : table->cell_left[first];
            const int x_to = (last == table->cols) ? table->total : table->cell_right[last - 1u];
            vertical_rule(table->left + x_from, x_to - x_from, rule->thickness, table->line);
        }
        vskip(rule->below);
    }
}

static void table_part_set(LayTable *table, unsigned int part);

// The row from `from` to before `to` of `table` set: its rules, then its cells on one baseline, then the bars beside
// it. In a long table a rule stays with the row above it, as longtable and booktabs put \nobreak before a rule. The
// rules `kept` come under the cells. Where the cells and those rules would pass the foot of the page, the page ends
// before the cells. The mark `body` gives a row of the body. The foot then goes under the rows before it, and the head
// over the row on the next page
static void table_row_set(LayTable *table, unsigned int from, unsigned int to, int kept, int body)
{
    LayRule rules[LAY_ROW_RULES];
    unsigned int rule_count = 0u;
    int height = 0;
    int depth = 0;
    unsigned int cells = table_row_read(table, from, to, rules, &rule_count, &height, &depth);
    table_rules_set(table, rules, rule_count);
    if (body && table->long_table && (cells > 0u) && !s_lay.page_fresh && !s_lay.no_pages)
    {
        // The depth of a page's last box can go past the foot by \maxdepth, and a rule under the row ends that.
        // The command \LT@start sets \maxdepth to 0 for a table with a foot. TeX reads that at the start of a page
        const int whole = (kept > 0) || ((table->foot_height > 0) && table->turned);
        const int below = whole ? depth + kept : depth_beyond(depth);
        if (vertical_bottom() + s_lay.pending + height + below + table->foot_height > text_foot())
        {
            table_part_set(table, LAY_FOOT);
            // longtable puts a \vss under the rows of a page
            page_forced();
            table->turned = 1;
            notes_flush(0);
            table_part_set(table, LAY_HEAD);
            cells = table_row_read(table, from, to, rules, &rule_count, &height, &depth);
        }
    }
    if (cells > 0u)
    {
        const long long baseline = vertical_box(height, depth);
        for (unsigned int cell = 0u; cell < cells; cell += 1u)
        {
            cell_emit(table, &s_cells[cell], baseline);
        }
        for (unsigned int column = 0u; column <= table->cols; column += 1u)
        {
            const int edge = (column < table->cols) ? table->cell_left[column] : table->total;
            for (unsigned int bar = 0u; bar < table->bars[column]; bar += 1u)
            {
                const int bar_x = edge - ((int)(table->bars[column] - bar) * table->rule);
                (void)item_put(&(CliPreviewItem){.type = CLI_PREVIEW_ITEM_RULE,
                                                 .x = px(table->left + bar_x),
                                                 .y = px(baseline - height),
                                                 .width = (px(table->rule) > 0) ? px(table->rule) : 1,
                                                 .height = px(height + depth),
                                                 .role = CLI_PREVIEW_ROLE_TEXT,
                                                 .stroke = CLI_PREVIEW_ROLE_NONE,
                                                 .line = table->line});
            }
        }
    }
    s_cli_latex.placed_count = 0u;
    s_lay.words = 0u;
}

// the part `part` of the long table `table` set row by row, where the table has it
static void table_part_set(LayTable *table, unsigned int part)
{
    if (!table->has_part[part])
    {
        return;
    }
    const unsigned int to = table->part[part][1];
    for (unsigned int at = table->part[part][0]; at < to;)
    {
        unsigned int row[2];
        const unsigned int next = table_row_next(at, to, row);
        table_row_set(table, row[0], row[1], 0, 0);
        at = next;
    }
}

// The parts of the long table `table` from `from` to before `to`. Each runs up to the command that ends it, from the
// end of the part before it. The body starts after the last of them
static void table_parts_found(LayTable *table, unsigned int from, unsigned int to)
{
    const char *const text = s_cli_latex.text;
    unsigned int ends[LAY_PARTS];
    for (unsigned int part = 0u; part < LAY_PARTS; part += 1u)
    {
        const char *const found = cellul.find(&(CatenaFinitaCfg){.src = text + from,
                                                                 .cap = to - from,
                                                                 .other = s_part_ends[part],
                                                                 .other_cap = s_part_lengths[part] + 1u,
                                                                 .other_len = s_part_lengths[part]});
        // a place inside the text is far inside what a word holds
        ends[part] = (found != EMBED_NULL) ? (unsigned int)(found - text) : LATEX_NONE;
    }
    table->body = from;
    for (unsigned int part = 0u; part < LAY_PARTS; part += 1u)
    {
        if (ends[part] == LATEX_NONE)
        {
            continue;
        }
        unsigned int start = from;
        for (unsigned int other = 0u; other < LAY_PARTS; other += 1u)
        {
            const unsigned int past = ends[other] + s_part_lengths[other];
            start = ((ends[other] != LATEX_NONE) && (ends[other] < ends[part]) && (past > start)) ? past : start;
        }
        table->part[part][0] = start;
        table->part[part][1] = ends[part];
        table->has_part[part] = 1;
        const unsigned int past = ends[part] + s_part_lengths[part];
        table->body = (past > table->body) ? past : table->body;
    }
}

// A new page started for the long table `table`, as \LT@start of longtable starts one. The rows of the table go up to
// before `to`. The page ends where its rest does not hold the first head, the foot and the first row
static void table_start_fit(const LayTable *table, unsigned int to)
{
    if (s_lay.page_fresh || s_lay.no_pages || (table->body >= to))
    {
        return;
    }
    const unsigned int head = table->has_part[LAY_FIRSTHEAD] ? LAY_FIRSTHEAD : LAY_HEAD;
    const int above = table->has_part[head] ? table_range_height(table, table->part[head][0], table->part[head][1]) : 0;
    unsigned int row[2];
    (void)table_row_next(table->body, to, row);
    const int first = table_range_height(table, row[0], row[1]);
    if (vertical_bottom() + s_lay.pending + above + first + table->foot_height > text_foot())
    {
        page_forced();
        notes_flush(0);
    }
}

// The table of the column specification from `spec_from` to before `spec_to` and the rows from `from` to before `to`.
// The call sets a long table where `long_table`. It breaks across pages, with its head over the rows of each page and
// its foot under them. A table of any other kind moves whole to the next page where the rest of this page holds it not
static void tabular_set(unsigned int spec_from, unsigned int spec_to, unsigned int from, unsigned int to,
                        unsigned int at, int long_table)
{
    para_end();
    if (s_lay.quiet)
    {
        return;
    }
    LayTable table = {0};
    table.long_table = long_table;
    table_spec_read(&table, spec_from, spec_to, 0u);
    if (table.cols == 0u)
    {
        // a table with no columns named is one centered column, as \maketitle sets the authors
        table.cols = 1u;
        table.align[0] = 'c';
    }
    // a rule is a tenth of a point at least
    table.rule = (lay_len(LEN_ARRAYRULEWIDTH) > (LAY_PT / 10)) ? lay_len(LEN_ARRAYRULEWIDTH) : (LAY_PT / 10);
    // A row's strut is 0.7 of a baseline high and 0.3 deep, as \strutbox is, at the spread baselines. Then
    // \arraystretch scales it, as LaTeX's \@arstrut does
    const long long skip = (long long)baseline_skip();
    table.strut_height = (int)((700LL * skip * s_lay.scope.array_stretch) / 1000000LL);
    table.strut_depth = (int)((300LL * skip * s_lay.scope.array_stretch) / 1000000LL);
    table.line = line_at(at);
    table.body = from;
    if (long_table)
    {
        table_parts_found(&table, from, to);
    }
    table_widths(&table, from, to);
    const int room = s_lay.scope.width - table.total;
    int offset = 0;
    if (long_table)
    {
        const int left_fill = lay_len(LEN_LTLEFT) == LAY_FILL;
        const int right_fill = lay_len(LEN_LTRIGHT) == LAY_FILL;
        offset = (left_fill && right_fill) ? room / 2 : left_fill ? room - lay_len(LEN_LTRIGHT) : lay_len(LEN_LTLEFT);
        para_end();
        vskip_shrinking(lay_len(LEN_LTPRE), length_stretch(LEN_LTPRE), length_shrink(LEN_LTPRE));
        table.foot_height =
            table.has_part[LAY_FOOT] ? table_range_height(&table, table.part[LAY_FOOT][0], table.part[LAY_FOOT][1]) : 0;
        table_start_fit(&table, to);
        table.turned = s_lay.page_fresh;
    }
    else
    {
        offset = ((s_lay.scope.align == LAY_CENTER) && (room > 0))
                     ? room / 2
                     : (((s_lay.scope.align == LAY_RIGHT) && (room > 0)) ? room : 0);
        page_fit(vertical_bottom() + s_lay.pending + table_range_height(&table, from, to));
    }
    table.left = s_lay.scope.left + offset;
    const int top = px(vertical_bottom() + s_lay.pending);
    const unsigned int block = block_put(table.line, top, 0);
    // The command \LT@start of longtable puts the first head as one box. The depth of the list after the table is the
    // depth of that box, as the rows and the routine of the output leave it. A head that ends in a rule has a depth of
    // 0. A table with no head keeps the depth before it
    int head_depth = s_lay.depth;
    if (long_table)
    {
        const unsigned int head = table.has_part[LAY_FIRSTHEAD] ? LAY_FIRSTHEAD : LAY_HEAD;
        table_part_set(&table, head);
        head_depth = !table.has_part[head] ? head_depth : ((s_lay.depth == LAY_IGNORE) ? 0 : s_lay.depth);
    }
    for (unsigned int row_at = table.body; row_at < to;)
    {
        unsigned int row[2];
        const unsigned int next = table_row_next(row_at, to, row);
        LayRule after[LAY_ROW_RULES];
        unsigned int after_count = 0u;
        if (next < to)
        {
            unsigned int after_row[2];
            (void)table_row_next(next, to, after_row);
            (void)table_rules(&table, after_row[0], after_row[1], after, &after_count);
        }
        table_row_set(&table, row[0], row[1], rules_height(after, after_count), 1);
        row_at = next;
    }
    if (long_table)
    {
        table_part_set(&table, table.has_part[LAY_LASTFOOT] ? LAY_LASTFOOT : LAY_FOOT);
        // the list's bottom stays where the table ends, and the depth of the head is the depth that the next line sees
        s_lay.pen = vertical_bottom() - ((head_depth == LAY_IGNORE) ? 0 : head_depth);
        s_lay.depth = head_depth;
        vspace_shrinking(lay_len(LEN_LTPOST), length_stretch(LEN_LTPOST), length_shrink(LEN_LTPOST));
    }
    item_height_put(block, px(vertical_bottom()) - top);
    s_cli_latex.placed_count = 0u;
    s_lay.words = 0u;
}

// the number of four bytes at `bytes`, the first the highest, as PNG writes it
static unsigned long long graphic_word(const unsigned char *bytes)
{
    return ((unsigned long long)bytes[0] << 24u) | ((unsigned long long)bytes[1] << 16u) |
           ((unsigned long long)bytes[2] << 8u) | (unsigned long long)bytes[3];
}

// The natural size of the graphic file at `path`, in the layout's unit, into `width_out` and `height_out`. A PNG gives
// its pixels at the resolution of its pHYs chunk, as xdvipdfmx reads it. With no pHYs chunk it gives 72 to the inch.
// A JPEG gives its pixels at the density of its JFIF marker in the same way. A PDF gives the box of its page `page`,
// counted from 0, in big points. The result is LAY_GRAPHIC_PNG, LAY_GRAPHIC_JPEG or LAY_GRAPHIC_PDF, or 0 where the
// file gives no size
static int graphic_file_size(const char *path, unsigned int page, int *width_out, int *height_out)
{
    unsigned char head[LAY_GRAPHIC_HEAD];
    unsigned long long got = 0ULL;
    if (!platform_file_read_at(path, 0ULL, head, EMBED_SIZEOF(head), &got) || (got < 24u))
    {
        return 0;
    }
    if (memor.cmp(&(MemoriaCfg){.src = head, .other = "\x89PNG\r\n\x1a\n", .bytes = 8u}) == 0)
    {
        const unsigned long long pixels_across = graphic_word(head + 16u);
        const unsigned long long pixels_down = graphic_word(head + 20u);
        // the chunks before the image data, each a length, a type, its data and a check
        unsigned long long across = 0ULL;
        unsigned long long down = 0ULL;
        unsigned long long chunk = 8u;
        while ((chunk + 17u <= got) &&
               (memor.cmp(&(MemoriaCfg){.src = head + chunk + 4u, .other = "IDAT", .bytes = 4u}) != 0))
        {
            const int metres = head[chunk + 16u] == 1u;
            if (metres && (memor.cmp(&(MemoriaCfg){.src = head + chunk + 4u, .other = "pHYs", .bytes = 4u}) == 0))
            {
                across = graphic_word(head + chunk + 8u);
                down = graphic_word(head + chunk + 12u);
            }
            chunk += 12u + graphic_word(head + chunk);
        }
        // A pixel is 72.27/72 of a point at 72 to the inch. At its own resolution in pixels to the meter it is
        // 722700/254 of a point over that resolution
        const long long wide = (across > 0u)
                                   ? ((long long)pixels_across * 722700LL * LAY_PT) / ((long long)across * 254LL)
                                   : ((long long)pixels_across * 7227LL * LAY_PT) / 7200LL;
        const long long tall = (down > 0u) ? ((long long)pixels_down * 722700LL * LAY_PT) / ((long long)down * 254LL)
                                           : ((long long)pixels_down * 7227LL * LAY_PT) / 7200LL;
        // a graphic is a page wide at most, far inside an int
        *width_out = (int)wide;
        *height_out = (int)tall;
        return ((wide > 0) && (tall > 0) && (wide < LAY_FILL) && (tall < LAY_FILL)) ? LAY_GRAPHIC_PNG : 0;
    }
    JpegHead jpeg = {0};
    if (latex_picture_jpeg(path, &jpeg))
    {
        // a pixel is 72.27 of a point over the dots to the inch, which are 2.54 times the dots to the centimeter
        const int dense = (jpeg.density_across != 0u) && (jpeg.density_down != 0u) &&
                          ((jpeg.density_unit == JPEG_DENSITY_INCH) || (jpeg.density_unit == JPEG_DENSITY_CENTIMETER));
        const long long unit = (dense && (jpeg.density_unit == JPEG_DENSITY_CENTIMETER)) ? 254LL : 100LL;
        const long long across = dense ? (long long)jpeg.density_across : 72LL;
        const long long down = dense ? (long long)jpeg.density_down : 72LL;
        const long long wide = ((long long)jpeg.width * 7227LL * LAY_PT) / (across * unit);
        const long long tall = ((long long)jpeg.height * 7227LL * LAY_PT) / (down * unit);
        const int fits = (wide > 0) && (tall > 0) && (wide < LAY_FILL) && (tall < LAY_FILL);
        // a graphic is a page wide at most, far inside an int
        *width_out = fits ? (int)wide : 0;
        *height_out = fits ? (int)tall : 0;
        return fits ? LAY_GRAPHIC_JPEG : 0;
    }
    PdfHead sheet = {0};
    if (!latex_picture_page(path, page, &sheet))
    {
        return 0;
    }
    // a big point is 72.27/72 of a point, and the sides of a page are a few thousand of them
    const long long wide = ((long long)((sheet.width * 1000.0f) + 0.5f) * 7227LL * LAY_PT) / 7200000LL;
    const long long tall = ((long long)((sheet.height * 1000.0f) + 0.5f) * 7227LL * LAY_PT) / 7200000LL;
    const int fits = (wide > 0) && (tall > 0) && (wide < LAY_FILL) && (tall < LAY_FILL);
    // the bound keeps each side inside an int
    *width_out = fits ? (int)wide : 0;
    *height_out = fits ? (int)tall : 0;
    return fits ? LAY_GRAPHIC_PDF : 0;
}

// The natural size of the graphic that the name from `from` to before `to` names, into `width_out` and `height_out`.
// The call looks in the folder of the text's file, then in each folder of \graphicspath, as graphicx looks. A name
// with no ending takes .pdf, .png, .jpg and .jpeg in turn. `page` is the page of a PDF. The path of the file goes into
// `path`. The result is the kind of the first file that gives a size, or 0
static int graphic_natural(unsigned int from, unsigned int to, unsigned int page, char path[PATH_MAX_LEN],
                           int *width_out, int *height_out)
{
    static const char *const s_endings[4] = {".pdf", ".png", ".jpg", ".jpeg"};
    const char *const text = s_cli_latex.text;
    const unsigned int length = to - from;
    if ((s_cli_latex.folder == EMBED_NULL) || (length == 0u))
    {
        return 0;
    }
    const char *const slash = cellul.chr_last(&(CatenaFinitaCfg){.src = text + from, .cap = length, .byte = '/'});
    const char *const base = (slash != EMBED_NULL) ? slash + 1 : text + from;
    const int ended =
        cellul.chr(&(CatenaFinitaCfg){.src = base, .cap = (embed_word)((text + to) - base), .byte = '.'}) != EMBED_NULL;
    const unsigned int folders = s_lay.graphic_paths + 1u;
    for (unsigned int folder = 0u; folder < folders; folder += 1u)
    {
        for (unsigned int ending = 0u; ending < (ended ? 1u : 4u); ending += 1u)
        {
            VerbaLinea line = {path, PATH_MAX_LEN, 0ULL};
            mmgr_line_put(&line, s_cli_latex.folder);
            mmgr_line_ch(&line, '/');
            if (folder > 0u)
            {
                const unsigned int *const range = s_lay.graphic_path[folder - 1u];
                (void)mmgr_line_put_n(&line, text + range[0], range[1] - range[0]);
            }
            (void)mmgr_line_put_n(&line, text + from, length);
            mmgr_line_put(&line, ended ? "" : s_endings[ending]);
            const int kind =
                (mmgr_line_finish(&line) != 0ULL) ? graphic_file_size(path, page, width_out, height_out) : 0;
            if (kind != 0)
            {
                return kind;
            }
        }
    }
    return 0;
}

// A graphic put at the end of the open word as one box, of the size that the options from `option_from` to before
// `option_to` give. A file that gives its size goes as a picture. The option page names the page of a PDF. Any other
// file goes as a box with its name in it
static void graphic_set(unsigned int option_from, unsigned int option_to, unsigned int name_from, unsigned int name_to,
                        unsigned int at)
{
    if (s_lay.quiet)
    {
        return;
    }
    const char *const text = s_cli_latex.text;
    int width = s_lay.scope.width / 2;
    int height = 0;
    const char *const widthed = cellul.find(&(CatenaFinitaCfg){
        .src = text + option_from, .cap = option_to - option_from, .other = "width=", .other_cap = 6u});
    const char *const heighted = cellul.find(&(CatenaFinitaCfg){
        .src = text + option_from, .cap = option_to - option_from, .other = "height=", .other_cap = 7u});
    if (widthed != EMBED_NULL)
    {
        // a place inside the text is far inside what a word holds
        const unsigned int value = (unsigned int)(widthed - text) + 6u;
        const unsigned int end = (unsigned int)EMBED_CALL(text_at_size_classes.to_any, TextAtSizeClassesCfg,
                                                          .text = text, .at = value, .size = option_to, .set = ",");
        width = latex_length_read(value, end);
    }
    if (heighted != EMBED_NULL)
    {
        const unsigned int value = (unsigned int)(heighted - text) + 7u;
        const unsigned int end = (unsigned int)EMBED_CALL(text_at_size_classes.to_any, TextAtSizeClassesCfg,
                                                          .text = text, .at = value, .size = option_to, .set = ",");
        height = latex_length_read(value, end);
    }
    // A file's own size gives the side that the options leave out, at the file's proportions, as graphicx scales. The
    // option scale multiplies the file's size where the options give no side
    int natural_width = 0;
    int natural_height = 0;
    char path[PATH_MAX_LEN];
    unsigned int page = 0u;
    const char *const paged = cellul.find(&(CatenaFinitaCfg){
        .src = text + option_from, .cap = option_to - option_from, .other = "page=", .other_cap = 5u});
    if (paged != EMBED_NULL)
    {
        const unsigned long long number =
            EMBED_CALL(text_at_size.number, TextAtSizeCfg, .text = text,
                       .at = (unsigned long long)(paged - text) + 5ULL, .size = option_to, .end = EMBED_NULL);
        // the option counts from 1, and a page past the last has no size
        page = ((number > 0ULL) && (number < 0x7fffffffULL)) ? (unsigned int)(number - 1ULL) : 0u;
    }
    const int kind = graphic_natural(name_from, name_to, page, path, &natural_width, &natural_height);
    if (kind != 0)
    {
        const int wide = (width > 0) && (widthed != EMBED_NULL);
        const int tall = (height > 0) && (heighted != EMBED_NULL);
        const char *const scaled = cellul.find(&(CatenaFinitaCfg){
            .src = text + option_from, .cap = option_to - option_from, .other = "scale=", .other_cap = 6u});
        if (!wide && !tall && (scaled != EMBED_NULL))
        {
            const unsigned int value = (unsigned int)(scaled - text) + 6u;
            const int scale = thousandths_read(value, option_to);
            natural_width = (scale > 0) ? length_share(natural_width, scale) : natural_width;
            natural_height = (scale > 0) ? length_share(natural_height, scale) : natural_height;
        }
        width = wide ? width : (tall ? (int)(((long long)height * natural_width) / natural_height) : natural_width);
        height = tall ? height : (int)(((long long)width * natural_height) / natural_width);
    }
    // a file that gives its size keeps it past the margin, as TeX keeps an overfull box
    const int past = (kind == 0) && (width > s_lay.scope.width);
    width = ((width <= 0) || past) ? s_lay.scope.width / 2 : width;
    height = (height <= 0) ? (width * 3) / 5 : height;
    LayWord *const word = word_open(at);
    if (word == EMBED_NULL)
    {
        return;
    }
    // a path is below PATH_MAX_LEN bytes
    const unsigned int bytes =
        (kind != 0) ? (unsigned int)cellul.len(&(CatenaFinitaCfg){.src = path, .cap = PATH_MAX_LEN}) : 0u;
    if (!latex_placed_put(&(LatexPlaced){.code = 0u,
                                         .size = page,
                                         .x = word->width,
                                         .width = width,
                                         .height = height,
                                         .link = (kind != 0) ? text_put(path, bytes) : 0u,
                                         .link_length = bytes,
                                         .flags = (kind != 0) ? LATEX_PLACED_PICTURE : LATEX_PLACED_FRAME}))
    {
        return;
    }
    // the file's name in the middle of a box, in the small type
    const unsigned int size = s_sizes[3];
    const int advance = code_cell(size);
    const int named = (int)(name_to - name_from) * advance;
    for (unsigned int walk_at = name_from; (kind == 0) && (walk_at < name_to); walk_at += 1u)
    {
        (void)latex_placed_put(
            &(LatexPlaced){.code = (unsigned char)text[walk_at],
                           .size = size,
                           .x = word->width + ((width - named) / 2) + ((int)(walk_at - name_from) * advance),
                           .y = (height / 2) - (300 * (int)size),
                           .width = advance,
                           .role = CLI_PREVIEW_ROLE_FAINT,
                           .face = LATEX_FACE_CODE});
    }
    word->count = s_cli_latex.placed_count - word->first;
    word->width += width;
    word->height = (height > word->height) ? height : word->height;
    s_lay.sf = 1000;
}

// the kind of theorem whose environment has the name from `from` to before `to`, LAY_THEOREMS where none has
static unsigned int theorem_found(unsigned int from, unsigned int to)
{
    const unsigned int length = to - from;
    for (unsigned int at = 0u; at < s_lay.theorems; at += 1u)
    {
        const char *const name = s_lay.theorem[at].name;
        if ((cellul.len(&(CatenaFinitaCfg){.src = name, .cap = LATEX_NAME}) == length) &&
            (memor.cmp(&(MemoriaCfg){.src = name, .other = s_cli_latex.text + from, .bytes = length}) == 0))
        {
            return at;
        }
    }
    return LAY_THEOREMS;
}

// a \newtheorem read from the place after its name, its definition kept: the place past it
static unsigned int theorem_defined(unsigned int at, unsigned int to)
{
    const char *const text = s_cli_latex.text;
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
    // the counter that numbers the kind within: a chapter, a subsection, or a section for any other
    int level = (within[1] > within[0]) ? 2 : 0;
    level = range_named(within[0], within[1], "chapter") ? 1 : level;
    level = range_named(within[0], within[1], "subsection") ? 3 : level;
    LayTheorem *const made = &s_lay.theorem[s_lay.theorems];
    *made = (LayTheorem){.shared = s_lay.theorems, .within = level, .numbered = !starred, .style = s_lay.theorem_style};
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
    topsep_put();
    const LayTheorem *const theorem = &s_lay.theorem[kind];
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
            heading_number((unsigned int)counter->within - 1u, head);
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
    topsep_put();
    text_goes_on();
}

// the mark that ends a proof, right flush on the last line
static void qed_set(unsigned int at)
{
    glue_put(0, 0, 0, 1, 0, at);
    const unsigned int size = s_lay.scope.font.size;
    s_lay.word_open = 0;
    glyph_put(0x25A1u, size, 0, at);
}

static void page_ended(int recto, int floats);

// The date of the local clock put in the open paragraph as \today writes it: the month, the day and the year
static void today_put(unsigned int at)
{
    static const char *const s_months[12] = {"January", "February", "March",     "April",   "May",      "June",
                                             "July",    "August",   "September", "October", "November", "December"};
    PlatformCalendar now = {0};
    if (s_lay.quiet || !platform_calendar_read(&now) || (now.month == 0u) || (now.month > 12u))
    {
        return;
    }
    char day[LATEX_NUMBER];
    char year[LATEX_NUMBER];
    number_written(now.day, 0u, day);
    number_written(now.year, 0u, year);
    const char *const month = s_months[now.month - 1u];
    text_string(month, (unsigned int)cellul.len(&(CatenaFinitaCfg){.src = month, .cap = LATEX_NUMBER}), at);
    text_space(at);
    text_string(day, (unsigned int)cellul.len(&(CatenaFinitaCfg){.src = day, .cap = LATEX_NUMBER}), at);
    text_char(',', at);
    text_space(at);
    text_string(year, (unsigned int)cellul.len(&(CatenaFinitaCfg){.src = year, .cap = LATEX_NUMBER}), at);
}

// the type of a part of the title, at the place `size` of the sizes
static void title_font(unsigned int size)
{
    s_lay.scope.font = (LayFont){.family = LAY_ROMAN, .size = s_sizes[size], .role = CLI_PREVIEW_ROLE_TEXT};
}

// The title, the authors and the date set as the article class's \maketitle sets them, on a page of their own start. An
// empty line comes first, then 2em. The title is at \LARGE, and the authors are the rows of a table at \large, 1.5em
// under it. The date is at \large, 1em under them, and 1.5em ends it. A text with no \date takes the date now
static void title_set(unsigned int at)
{
    para_end();
    if (s_lay.quiet)
    {
        return;
    }
    page_ended(0, 0);
    const LayScope saved = scope_saved();
    s_lay.scope.align = LAY_CENTER;
    length_set(LEN_PARINDENT, 0);
    (void)vertical_line(0, 0);
    vskip(em(2000));
    list_closed(1);
    if (s_lay.part_to[0] > s_lay.part_from[0])
    {
        title_font(7u);
        s_lay.no_indent = 1;
        para_open(at);
        s_lay.para_heading = 1;
        walk(s_lay.part_from[0], s_lay.part_to[0], 1u);
        para_end();
    }
    vskip(em(1500));
    if (s_lay.part_to[1] > s_lay.part_from[1])
    {
        // The table is one box on its first row's baseline, with the glue between lines above it. The \lineskip there
        // is half an em of the type
        title_font(5u);
        const int skip = baseline_skip();
        const int height = (int)((700LL * (long long)skip) / 1000LL);
        const int between = skip - height - ((s_lay.depth > 0) ? s_lay.depth : 0);
        vskip((between >= 0) ? between : (int)s_lay.scope.font.size * 500);
        const long long first = vertical_bottom() + s_lay.pending + height;
        tabular_set(0u, 0u, s_lay.part_from[1], s_lay.part_to[1], at, 0);
        // a table is a few pages high at most, far inside an int
        s_lay.depth = (int)(vertical_bottom() - first);
        s_lay.pen = first;
    }
    vskip(em(1000));
    s_lay.no_indent = 1;
    title_font(5u);
    if (!s_lay.part_had[2])
    {
        today_put(at);
    }
    else
    {
        walk(s_lay.part_from[2], s_lay.part_to[2], 1u);
    }
    // the group of the date ends before its paragraph, whose lines thus take the baselineskip of the text
    title_font(LAY_NORMAL);
    para_end();
    list_closed(1);
    vskip(em(1500));
    scope_restored(&saved);
    s_lay.no_indent = 0;
}

// ---- the pages ----

static void notes_due(unsigned int from, unsigned int to)
{
    // the lines of a footnote and of the preamble hold no marks of the text's footnotes
    if (s_lay.no_pages)
    {
        return;
    }
    for (unsigned int note = s_lay.notes_come; note < s_lay.notes; note += 1u)
    {
        if ((s_lay.note_page[note] == LATEX_NONE) && (s_lay.note_word[note] >= from) && (s_lay.note_word[note] < to))
        {
            note_arrived(note);
        }
    }
    while ((s_lay.notes_come < s_lay.notes) && (s_lay.note_page[s_lay.notes_come] != LATEX_NONE))
    {
        s_lay.notes_come += 1u;
    }
}

// The lines of the footnote `note` kept as the boxes that the call followed set them. Only the pass that records keeps
// them, once for each footnote. Each line's place is down from the footnote's top, \footnotesep above its first
// baseline. The last line's bottom is a strut's depth under its baseline at least
static void note_lines_kept(unsigned int note)
{
    const unsigned int boxes = s_lay.note_boxes;
    if (!s_cli_latex.recording || (boxes == 0u) || (boxes > LAY_NOTE_BOXES) ||
        (s_note_lines_kept + boxes > LAY_NOTE_LINES) || (s_note_lines[note] != 0u))
    {
        return;
    }
    const LayNoteBox *const box = s_lay.note_box;
    const int sep = lay_len(LEN_FOOTNOTESEP);
    const int skip = (int)s_skips[2] * LATEX_MILLI;
    const long long top = box[0].baseline - ((box[0].height > sep) ? box[0].height : sep);
    LayNoteLine *const line = &s_note_line[s_note_lines_kept];
    for (unsigned int at = 0u; at < boxes; at += 1u)
    {
        const long long below = (at + 1u < boxes) ? box[at + 1u].above : vertical_bottom();
        const long long strut = box[at].baseline + ((3 * skip) / 10);
        const long long bottom = ((at + 1u == boxes) && (strut > below)) ? strut : below;
        // a place down one footnote from its top fits an int
        line[at] = (LayNoteLine){.baseline = (int)(box[at].baseline - top),
                                 .height = box[at].height,
                                 .bottom = (int)(bottom - top),
                                 .penalty = box[at].penalty};
    }
    s_note_first[note] = s_note_lines_kept;
    s_note_lines[note] = boxes;
    s_note_lines_kept += boxes;
}

// The part `part` cut from its footnote, which the boxes that the call followed set whole from the item `items` on.
// The items of the lines before the part and after it go. The part's items move up to where the footnote's first
// line was, and the pen and the depth follow its last line
static void note_part_cut(const LayNotePart *part, unsigned int items)
{
    const unsigned int boxes = s_lay.note_boxes;
    const unsigned int lines = s_note_lines[part->note];
    if ((lines == 0u) || (boxes != lines) || ((part->from == 0u) && (part->to >= lines)))
    {
        return;
    }
    const LayNoteBox *const box = s_lay.note_box;
    const int sep = lay_len(LEN_FOOTNOTESEP);
    const int first_gap = (box[0].height > sep) ? box[0].height : sep;
    const int from_gap = (box[part->from].height > sep) ? box[part->from].height : sep;
    const long long lift = (box[part->from].baseline - from_gap) - (box[0].baseline - first_gap);
    const unsigned int last = part->to - 1u;
    const long long bottom = (part->to < boxes) ? box[part->to].above : vertical_bottom();
    const unsigned int head = (part->from > 0u) ? box[part->from].item : items;
    const unsigned int tail = (part->to < boxes) ? box[part->to].item : s_lay.laid->items;
    LayLaid *const laid = s_lay.laid;
    for (unsigned int item = head; s_lay.writing && (item < tail); item += 1u)
    {
        laid->item[item].y -= px(lift);
    }
    if (s_lay.writing && (head > items) && (tail > head))
    {
        memor.move_down(&(MemoriaCfg){.dst = &laid->item[items],
                                      .src = &laid->item[head],
                                      .bytes = (tail - head) * EMBED_SIZEOF(CliPreviewItem)});
    }
    s_lay.items_most = (laid->items > s_lay.items_most) ? laid->items : s_lay.items_most;
    laid->items = items + (tail - head);
    s_lay.pen = box[last].baseline - lift;
    // the depth under one line of a footnote fits an int
    s_lay.depth = (int)(bottom - box[last].baseline);
}

// The parts `first` to before `end` of the page `page` set at the foot of its text block. The call sets them under
// \footnoterule from a top of its own. Then it moves their items down, so that their last baseline is at the foot, as
// \@makecol puts it. The page's floats at the foot stay under them. The pen, the scope and the page stay as they were
static void notes_page_set(unsigned int page, unsigned int first, unsigned int end)
{
    const long long pen = s_lay.pen;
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
    const int skip = (int)s_skips[2] * LATEX_MILLI;
    s_lay.pen = (3 * LAY_PT) + lay_len(LEN_FOOTNOTESEP) - skip;
    s_lay.depth = 0;
    s_lay.scope.left = s_lay.page_left;
    s_lay.scope.width = s_lay.page_width;
    s_lay.scope.align = LAY_JUSTIFY;
    length_set(LEN_PARSKIP, 0);
    for (unsigned int at = first; at < end; at += 1u)
    {
        const LayNotePart part = s_lay.part[at];
        const unsigned int note = part.note;
        const unsigned int items = s_lay.laid->items;
        s_lay.notes_setting = 1;
        s_lay.note_boxes = 0u;
        s_lay.scope.font = (LayFont){.family = LAY_ROMAN, .size = s_sizes[2], .role = CLI_PREVIEW_ROLE_TEXT};
        sloppy_set();
        s_lay.no_indent = 1;
        para_open(s_lay.note_from[note]);
        char number[LATEX_NUMBER];
        number_written(note + 1u, 0u, number);
        const unsigned int length = (unsigned int)cellul.len(&(CatenaFinitaCfg){.src = number, .cap = LATEX_NUMBER});
        const unsigned int mark_size = (s_sizes[2] * 7u + 5u) / 10u;
        int mark = 0;
        for (unsigned int place = 0u; place < length; place += 1u)
        {
            mark += text_advance((unsigned char)number[place], mark_size, LATEX_FACE_SERIF, 0u);
        }
        const int room = em(LAY_NOTE_MARK) - mark;
        if (room > 0)
        {
            glue_put(room, 0, 0, 0, 1, s_lay.note_from[note]);
        }
        for (unsigned int place = 0u; place < length; place += 1u)
        {
            glyph_face_put((unsigned char)number[place], mark_size, LAY_RISE * (int)s_sizes[2], s_lay.note_from[note],
                           LATEX_FACE_SERIF, 0u);
        }
        walk(s_lay.note_from[note], s_lay.note_to[note], 1u);
        para_end();
        s_lay.notes_setting = 0;
        note_lines_kept(note);
        note_part_cut(&part, items);
    }
    const long long shift =
        (page_top_of(page) + s_lay.text_top + s_lay.text_height - s_lay.part[first].lift) - s_lay.pen;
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
    // a footnote whose mark no set line holds comes now
    for (unsigned int note = s_lay.notes_come; note < s_lay.notes; note += 1u)
    {
        if (s_lay.note_page[note] == LATEX_NONE)
        {
            note_arrived(note);
        }
    }
    s_lay.notes_come = s_lay.notes;
    while ((s_lay.parts_set < s_lay.parts) && (s_lay.part[s_lay.parts_set].page != LATEX_NONE))
    {
        const unsigned int page = s_lay.part[s_lay.parts_set].page;
        // the page now can take more footnotes until it ends
        if (!all && (page >= s_lay.page))
        {
            return;
        }
        unsigned int end = s_lay.parts_set;
        while ((end < s_lay.parts) && (s_lay.part[end].page == page))
        {
            end += 1u;
        }
        notes_page_set(page, s_lay.parts_set, end);
        s_lay.parts_set = end;
    }
}

// The ASCII bytes `bytes` as a row of glyphs of the text face at `size` in the role `role`, put into `out` from its
// left. Where `figures`, the roman family's own figures show. The return is how wide the row is
static int ascii_row(const char *bytes, unsigned int size, unsigned int role, int figures,
                     LatexPlaced out[LATEX_NUMBER], unsigned int *count_out)
{
    const unsigned int length = (unsigned int)cellul.len(&(CatenaFinitaCfg){.src = bytes, .cap = LATEX_NUMBER - 1u});
    int width = 0;
    for (unsigned int place = 0u; place < length; place += 1u)
    {
        const unsigned int byte = (unsigned char)bytes[place];
        const unsigned int code = figures ? figure_shown(byte, LAY_ROMAN, LATEX_FACE_SERIF, 0u) : byte;
        const int advance = text_advance(code, size, LATEX_FACE_SERIF, 0u);
        out[place] = (LatexPlaced){
            .code = code, .size = size, .x = width, .width = advance, .role = role, .face = LATEX_FACE_SERIF};
        width += advance;
    }
    *count_out = length;
    return width;
}

// The `count` glyphs of `glyphs` in a row put as items, the row's left at `x` and its baseline at `baseline`. The
// glyphs go after those that the open paragraph holds, and leave them as they were
static void row_emit(const LatexPlaced *glyphs, unsigned int count, int x, long long baseline)
{
    const unsigned int first = s_cli_latex.placed_count;
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        (void)latex_placed_put(&glyphs[at]);
    }
    glyphs_emit(first, s_cli_latex.placed_count - first, x, baseline, s_lay.first_line);
    s_cli_latex.placed_count = first;
}

// The spaces of the page from the item `end` on carried to the next page, and their stretch and shrink. The space
// right above that item goes, as TeX discards glue at a break
static void spaces_carried(unsigned int end)
{
    const unsigned int shrinks = s_lay.shrinks;
    s_lay.shrinks = 0u;
    s_lay.page_shrink = 0;
    s_lay.page_stretch = 0;
    for (unsigned int space = 0u; space < shrinks; space += 1u)
    {
        if (s_lay.shrink_item[space] <= end)
        {
            continue;
        }
        const unsigned int kept = s_lay.shrinks;
        s_lay.shrink_item[kept] = s_lay.shrink_item[space];
        s_lay.shrink_of[kept] = s_lay.shrink_of[space];
        s_lay.stretch_of[kept] = s_lay.stretch_of[space];
        s_lay.page_shrink += s_lay.shrink_of[space];
        s_lay.page_stretch += s_lay.stretch_of[space];
        s_lay.shrinks = kept + 1u;
    }
    const unsigned int fills = s_lay.fills;
    s_lay.fills = 0u;
    for (unsigned int fill = 0u; fill < fills; fill += 1u)
    {
        if (s_lay.fill_item[fill] > end)
        {
            s_lay.fill_item[s_lay.fills] = s_lay.fill_item[fill];
            s_lay.fills += 1u;
        }
    }
}

// The tops between which the text of the page now lies, in the unit of the items. The text is under the floats at the
// top and above the floats at the foot
static void page_text_span(int *above_out, int *below_out)
{
    const long long top = s_lay.page_top + s_lay.text_top;
    *above_out = px((top + s_lay.top_floats) - LAY_FLOAT_REACH);
    *below_out = px((s_lay.bottom_floats > 0) ? (top + s_lay.text_height) - s_lay.bottom_floats
                                              : s_lay.page_top + s_lay.paper_height);
}

// The count of the \vfill glue on the page above the item `end`. A forced break keeps the fills at `end`, as TeX keeps
// the glue before a forced break
static unsigned int page_fills(unsigned int end)
{
    const unsigned int kept = s_lay.break_forced ? 1u : 0u;
    unsigned int fills = 0u;
    while ((fills < s_lay.fills) && (s_lay.fill_item[fills] < end + kept))
    {
        fills += 1u;
    }
    return fills;
}

// Whether the page that closes above the item `end` has glue that fills it. The commands \newpage and \clearpage put a
// \vfil before their break, and a \vfill on the page does the same. Thus its spaces keep their natural height, and its
// footnotes go to the foot
static int page_filled(unsigned int end)
{
    return s_lay.break_forced || (page_fills(end) > 0u);
}

// how far the page's last line passes the foot of the text block, below 0 where the page has room
static long long page_excess(void)
{
    return s_lay.pen + ((s_lay.depth == LAY_IGNORE) ? 0 : depth_beyond(s_lay.depth)) - text_foot();
}

// The page's spaces above the item `end` set so that its last line is at the foot of the text block. They shrink where
// that line passes the foot, no further than they can. They stretch where it falls short, unless \raggedbottom or a
// glue that fills takes the room. Each space takes its share, and each item after a space moves by the share of each
// space before it. The floats at the top and at the foot stay. The pass that counts moves nothing
static void spaces_set(unsigned int end)
{
    unsigned int spaces = 0u;
    // \skip\footins takes its share too, and the footnotes under it stay at the foot
    long long shrink = s_lay.notes_shrink;
    long long stretch = s_lay.notes_stretch;
    while ((spaces < s_lay.shrinks) && (s_lay.shrink_item[spaces] < end))
    {
        shrink += s_lay.shrink_of[spaces];
        stretch += s_lay.stretch_of[spaces];
        spaces += 1u;
    }
    const long long excess = page_excess();
    const int shrinks = excess > 0;
    const long long all = shrinks ? shrink : stretch;
    long long used = shrinks ? ((excess < all) ? excess : all) : -excess;
    used = (!shrinks && (s_lay.scope.ragged_bottom || page_filled(end))) ? 0 : used;
    if ((spaces == 0u) || (used <= 0) || (all <= 0) || !s_lay.writing)
    {
        return;
    }
    const int *const share = shrinks ? s_lay.shrink_of : s_lay.stretch_of;
    int above = 0;
    int below = 0;
    page_text_span(&above, &below);
    long long moved = 0;
    unsigned int passed = 0u;
    for (unsigned int item = s_lay.shrink_item[0]; item < end; item += 1u)
    {
        while ((passed < spaces) && (s_lay.shrink_item[passed] <= item))
        {
            moved += ((long long)share[passed] * used) / all;
            passed += 1u;
        }
        const int y = s_lay.laid->item[item].y;
        s_lay.laid->item[item].y += ((y >= above) && (y < below)) ? px(shrinks ? -moved : moved) : 0;
    }
}

// The room under the page's last line above the item `end` shared among the page's \vfill glue above it. Each item
// after a fill moves down by a share for each fill before it. The pass that counts moves nothing
static void fills_spread(unsigned int end)
{
    const unsigned int fills = page_fills(end);
    const long long room = s_lay.page_top + s_lay.text_top + s_lay.text_height - s_lay.pen;
    if ((fills == 0u) || (room <= 0) || !s_lay.writing)
    {
        return;
    }
    const long long share = room / fills;
    unsigned int passed = 0u;
    for (unsigned int item = s_lay.fill_item[0]; item < end; item += 1u)
    {
        while ((passed < fills) && (s_lay.fill_item[passed] <= item))
        {
            passed += 1u;
        }
        s_lay.laid->item[item].y += px(share * passed);
    }
}

// The running heads of the page now, on its head's baseline. Under classicthesis a verso hangs its number two ems into
// the margin and sets the chapter's mark at the left. A recto sets the section's mark flush right and hangs its number
// two ems past it. Under the standard classes a verso puts its number left and its mark right, and a recto the reverse.
// A recto shows the first mark on the page, or the mark in force where it began
static void heads_set(int verso, const LatexPlaced *number, unsigned int count, int width, unsigned int size)
{
    const long long baseline = s_lay.page_top + s_lay.text_top - s_lay.head_raise;
    const int left = s_lay.page_left;
    const int right = left + s_lay.page_width;
    const LayMark *const mark =
        verso ? &s_lay.chapter_mark : (s_lay.first_mark.had ? &s_lay.first_mark : &s_lay.page_mark);
    if (s_lay.thesis)
    {
        const int kern = 2000 * (int)size;
        row_emit(number, count, verso ? left - kern - width : right + kern, baseline);
        row_emit(mark->glyph, mark->count, verso ? left : right - mark->width, baseline);
        return;
    }
    row_emit(number, count, verso ? left : right - width, baseline);
    row_emit(mark->glyph, mark->count, verso ? right - mark->width : left, baseline);
}

// The page now closed with the items above the item `end`. Its spaces shrink where it is full, and its \vfill glue
// spreads. The spaces and the fills from `end` on go to the next page.
//
// Then its style puts its heads. The number of
// its page goes in the place of its foot that the style gives, \footskip under the text block's foot. The outer side
// of a verso is its left. A page of the empty style takes neither
static void page_close(unsigned int end)
{
    // The page's footnotes go above its floats at the foot. Under \raggedbottom both come right under the text, unless
    // the page fills. The last line of the footnotes then keeps its depth, three tenths of their baselineskip
    const int ragged = s_lay.scope.ragged_bottom && !page_filled(end) && (page_excess() <= 0);
    const long long under = s_lay.pen + ((s_lay.depth > 0) ? s_lay.depth : 0);
    const long long left_over = ragged ? text_foot() - under : 0;
    const long long noted = ragged ? left_over + ((3LL * s_skips[2] * LATEX_MILLI) / 10LL) : 0;
    // the room left on a page is below its height, far inside an int
    const int lift = s_lay.bottom_floats + ((noted > 0) ? (int)noted : 0);
    for (unsigned int at = s_lay.parts_set; at < s_lay.parts; at += 1u)
    {
        s_lay.part[at].lift = (s_lay.part[at].page == s_lay.page) ? lift : s_lay.part[at].lift;
    }
    if ((s_lay.bottom_floats > 0) && (left_over > 0))
    {
        s_lay.rise_to = s_lay.page_top + s_lay.text_top + s_lay.text_height;
        s_lay.rise_from = (s_lay.rise_to - s_lay.bottom_floats) + lay_len(LEN_TEXTFLOATSEP);
        s_lay.rise = (int)left_over;
        s_lay.rise_item = s_lay.page_item;
        s_lay.rise_block = s_lay.page_block;
    }
    spaces_set(end);
    fills_spread(end);
    spaces_carried(end);
    const unsigned int style = s_lay.this_page_style;
    if ((style == LAY_STYLE_EMPTY) || s_lay.quiet)
    {
        return;
    }
    const int verso = s_lay.twoside && ((s_lay.page & 1u) != 0u);
    const unsigned int size = (s_lay.thesis || s_lay.koma) ? s_sizes[3] : s_sizes[LAY_NORMAL];
    char written[LATEX_NUMBER];
    page_number_written(written);
    LatexPlaced number[LATEX_NUMBER];
    unsigned int count = 0u;
    const int width = ascii_row(written, size, CLI_PREVIEW_ROLE_TEXT, 1, number, &count);
    if (style == LAY_STYLE_HEADINGS)
    {
        heads_set(verso, number, count, width, size);
    }
    const unsigned int slot = (style == LAY_STYLE_HEADINGS) ? s_lay.heading_slot : s_lay.plain_slot;
    if (slot == LAY_SLOT_NONE)
    {
        return;
    }
    const int left = s_lay.page_left;
    const int flush = left + s_lay.page_width - width;
    int x = left + ((s_lay.page_width - width) / 2);
    x = (slot == LAY_SLOT_OUTER) ? (verso ? left : flush) : x;
    x = (slot == LAY_SLOT_INNER) ? (verso ? flush : left) : x;
    row_emit(number, count, x, s_lay.page_top + s_lay.text_top + s_lay.text_height + lay_len(LEN_FOOTSKIP));
}

// ---- floats, as LaTeX's output routine places them ----

// LaTeX's fraction under the name `name` of `length` bytes in thousandths, as \renewcommand sets it. It is `otherwise`
// where the text sets none
static int float_fraction(const char *name, unsigned int length, int otherwise)
{
    unsigned int body_length = 0u;
    const char *const body = latex_macro_body(name, length, &body_length);
    return ((body != EMBED_NULL) && (body_length != 0u)) ? thousandths_of(body, 0u, body_length) : otherwise;
}

// `thousandths` of the text block's height
static int float_share(int thousandths)
{
    // a share of the text block's height is less than the height, an int
    return (int)(((long long)s_lay.text_height * thousandths) / 1000LL);
}

// The placement that the letters from `from` to before `to` of `text` give, as LaTeX reads a float's option. A float
// with no letter of a place takes tbp. The letter H gives LAY_FLOAT_EXACT
static unsigned int float_placement(const char *text, unsigned int from, unsigned int to)
{
    unsigned int placement = LAY_FLOAT_LIMITED;
    // each letter is a step of the placement
    for (unsigned int at = from; at < to; at += 1u)
    {
        switch (text[at])
        {
        case 'h':
            placement |= LAY_FLOAT_HERE;
            break;
        case 't':
            placement |= LAY_FLOAT_TOP;
            break;
        case 'b':
            placement |= LAY_FLOAT_BOTTOM;
            break;
        case 'p':
            placement |= LAY_FLOAT_PAGE;
            break;
        case '!':
            placement &= ~LAY_FLOAT_LIMITED;
            break;
        case 'H':
            return LAY_FLOAT_EXACT;
        default:
            break;
        }
    }
    const unsigned int places = LAY_FLOAT_TOP | LAY_FLOAT_BOTTOM | LAY_FLOAT_PAGE;
    return ((placement & LAY_FLOAT_PLACES) == 0u) ? (placement | places) : placement;
}

// the kinds of the floats that wait, a bit for each kind
static unsigned int floats_waiting_kinds(void)
{
    unsigned int kinds = 0u;
    for (unsigned int at = 0u; at < s_lay.waits; at += 1u)
    {
        kinds |= 1u << s_lay.waiting[at].kind;
    }
    return kinds;
}

// \@textmin: the text that a page keeps at least beside its floats. A float with ! keeps none
static int float_text_min(unsigned int placement)
{
    return ((placement & LAY_FLOAT_LIMITED) != 0u) ? float_share(float_fraction("textfraction", 12u, 200)) : 0;
}

// \@flcheckspace: whether the page has room for the float `held` at its top or its foot. `required` is the room that
// the page's text and the float take, and `room` is what the top or the foot left. A first float there takes
// \textfloatsep, and a later one \floatsep. A float with ! can go past the room left there
static int float_space_checked(const LayFloat *held, int required, int room, int first)
{
    const int needed = required + lay_len(first ? LEN_TEXTFLOATSEP : LEN_FLOATSEP);
    return (s_lay.col_room > needed) && ((room > held->height) || ((held->placement & LAY_FLOAT_LIMITED) == 0u));
}

// The items from `item`, `held->items` of them, and the blocks from `block`, `held->blocks` of them, go into the cells
// of floats that wait. They go after what the cells hold. Their tops move up by `top`, so that the float's top is at 0.
// A block's row counts from the float's first item. The float keeps where they went
static void float_kept(LayFloat *held, unsigned int item, unsigned int block, long long top)
{
    const LayLaid *const laid = s_lay.laid;
    const int up = px(top);
    held->item_from = s_lay.float_items;
    held->block_from = s_lay.float_blocks;
    for (unsigned int at = 0u; s_lay.writing && (s_float_item != EMBED_NULL) && (at < held->items); at += 1u)
    {
        CliPreviewItem *const kept = &s_float_item[held->item_from + at];
        *kept = laid->item[item + at];
        kept->y -= up;
    }
    for (unsigned int at = 0u; s_lay.writing && (s_float_block != EMBED_NULL) && (at < held->blocks); at += 1u)
    {
        CliPreviewBlock *const kept = &s_float_block[held->block_from + at];
        *kept = laid->block[block + at];
        kept->top -= up;
        kept->item -= item;
    }
    s_lay.float_items += held->items;
    s_lay.float_blocks += held->blocks;
    s_lay.float_items_most = (s_lay.float_items > s_lay.float_items_most) ? s_lay.float_items : s_lay.float_items_most;
    s_lay.float_blocks_most =
        (s_lay.float_blocks > s_lay.float_blocks_most) ? s_lay.float_blocks : s_lay.float_blocks_most;
}

// The items from `item` and the blocks from `block` to the ends of the pass leave it, as the float `held`. They go into
// the cells of floats that wait. The float set them from a top at 0
static void float_held(LayFloat *held, unsigned int item, unsigned int block)
{
    LayLaid *const laid = s_lay.laid;
    held->items = laid->items - item;
    held->blocks = laid->blocks - block;
    float_kept(held, item, block, 0);
    s_lay.items_most = (laid->items > s_lay.items_most) ? laid->items : s_lay.items_most;
    laid->items = item;
    laid->blocks = block;
}

// The float `held` put back into the pass after its items, with its top at `top`. Its blocks' rows go where its
// items go now
static void float_put(const LayFloat *held, long long top)
{
    LayLaid *const laid = s_lay.laid;
    const unsigned int base = laid->items;
    const int down = px(top);
    // a float can hold items and no block. Thus each cell stands alone
    const int items_kept = s_lay.writing && (s_float_item != EMBED_NULL);
    const int blocks_kept = s_lay.writing && (s_float_block != EMBED_NULL);
    for (unsigned int at = 0u; at < held->blocks; at += 1u)
    {
        if (blocks_kept)
        {
            CliPreviewBlock block = s_float_block[held->block_from + at];
            block.top += down;
            block.item += base;
            laid->block[laid->blocks] = block;
        }
        laid->blocks += 1u;
    }
    for (unsigned int at = 0u; at < held->items; at += 1u)
    {
        CliPreviewItem item = items_kept ? s_float_item[held->item_from + at] : (CliPreviewItem){.y = 0};
        item.y += down;
        (void)item_put(&item);
    }
}

// The cells of floats that wait cut back to the end of the last float that waits, and to nothing where none waits
static void floats_store_trimmed(void)
{
    unsigned int items = 0u;
    unsigned int blocks = 0u;
    for (unsigned int at = 0u; at < s_lay.waits; at += 1u)
    {
        const LayFloat *const one = &s_lay.waiting[at];
        items = (one->item_from + one->items > items) ? one->item_from + one->items : items;
        blocks = (one->block_from + one->blocks > blocks) ? one->block_from + one->blocks : blocks;
    }
    s_lay.float_items = items;
    s_lay.float_blocks = blocks;
}

// The items and the blocks of the page now whose tops are from `from` to before `to` moved down by `down`. The page's
// items and blocks are those after the counts that it began with
static void page_items_moved(long long from, long long to, int down)
{
    LayLaid *const laid = s_lay.laid;
    const int above = px(from);
    const int below = px(to);
    const int moved = px(down);
    for (unsigned int item = s_lay.page_item; s_lay.writing && (item < laid->items); item += 1u)
    {
        const int y = laid->item[item].y;
        laid->item[item].y += ((y >= above) && (y < below)) ? moved : 0;
    }
    for (unsigned int block = s_lay.page_block; s_lay.writing && (block < laid->blocks); block += 1u)
    {
        const int top = laid->block[block].top;
        laid->block[block].top += ((top >= above) && (top < below)) ? moved : 0;
    }
}

// The floats at the foot of the page that closed moved up by the rise that page_close gave them. Then the rise is 0
static void floats_raised(void)
{
    if (s_lay.rise == 0)
    {
        return;
    }
    const unsigned int item = s_lay.page_item;
    const unsigned int block = s_lay.page_block;
    s_lay.page_item = s_lay.rise_item;
    s_lay.page_block = s_lay.rise_block;
    page_items_moved(s_lay.rise_from, s_lay.rise_to, -s_lay.rise);
    s_lay.page_item = item;
    s_lay.page_block = block;
    s_lay.rise = 0;
}

// The float `held` put on the page that holds nothing yet kept for \@doclearpage, at `top`, `where` on the page
static void float_started(const LayFloat *held, unsigned int item, unsigned int block, long long top,
                          unsigned int where)
{
    if (!s_lay.page_fresh || (s_lay.starts >= LAY_FLOATS))
    {
        return;
    }
    LayFloat *const started = &s_lay.started[s_lay.starts];
    *started = *held;
    started->item_from = item;
    started->block_from = block;
    started->top = top;
    started->where = where;
    s_lay.starts += 1u;
    s_lay.started_end = s_lay.laid->items;
}

// The float `held` put at the top of the page, under the floats there, as \@flupdates counts it. The text that the
// page holds moves down under it, with the pen, the best break and the marks of the page's footnotes
static void float_topped(const LayFloat *held)
{
    const int first = s_lay.top_floats == 0;
    const int space = lay_len(first ? LEN_TEXTFLOATSEP : LEN_FLOATSEP);
    const long long text = s_lay.page_top + s_lay.text_top + s_lay.top_floats;
    // a later float goes a \floatsep under the last, in the place of its \textfloatsep
    const long long top = first ? text : (text - lay_len(LEN_TEXTFLOATSEP)) + lay_len(LEN_FLOATSEP);
    const int down = held->height + space;
    const long long foot = s_lay.page_top + s_lay.text_top + s_lay.text_height - s_lay.bottom_floats;
    page_items_moved(text - LAY_FLOAT_REACH, (s_lay.bottom_floats > 0) ? foot : s_lay.page_top + s_lay.paper_height,
                     down);
    s_lay.pen += down;
    s_lay.best.pen += down;
    s_lay.best.baseline += down;
    for (unsigned int note = 0u; note < s_lay.notes; note += 1u)
    {
        s_lay.note_pen[note] += (s_lay.note_page[note] == s_lay.page) ? down : 0;
    }
    const unsigned int item = s_lay.laid->items;
    const unsigned int block = s_lay.laid->blocks;
    float_put(held, top);
    float_started(held, item, block, top, LAY_FLOAT_TOP);
    s_lay.top_floats += down;
    s_lay.top_room -= down;
    s_lay.col_room -= down;
    s_lay.top_left -= 1u;
    s_lay.total_left -= 1u;
    s_lay.top_kinds |= 1u << held->kind;
}

// The float `held` put at the foot of the page, under the floats there, as \@flupdates counts it. Those floats move up
// to make room under them
static void float_bottomed(const LayFloat *held)
{
    const int first = s_lay.bottom_floats == 0;
    const int space = lay_len(first ? LEN_TEXTFLOATSEP : LEN_FLOATSEP);
    const long long foot = s_lay.page_top + s_lay.text_top + s_lay.text_height;
    if (!first)
    {
        page_items_moved((foot - s_lay.bottom_floats) + lay_len(LEN_TEXTFLOATSEP), foot, -(held->height + space));
    }
    const unsigned int item = s_lay.laid->items;
    const unsigned int block = s_lay.laid->blocks;
    float_put(held, foot - held->height);
    float_started(held, item, block, foot - held->height, LAY_FLOAT_BOTTOM);
    s_lay.bottom_floats += held->height + space;
    s_lay.bottom_room -= held->height + space;
    s_lay.col_room -= held->height + space;
    s_lay.bottom_left -= 1u;
    s_lay.total_left -= 1u;
    s_lay.bottom_kinds |= 1u << held->kind;
}

// \@addtobot: the float `held` put at the foot of the page where it lets it go there and the foot has room. The result
// is 1 where it went
static int float_bottom_tried(const LayFloat *held, int required)
{
    if (((held->placement & LAY_FLOAT_BOTTOM) == 0u) || (s_lay.bottom_left == 0u) ||
        !float_space_checked(held, required, s_lay.bottom_room, s_lay.bottom_floats == 0))
    {
        return 0;
    }
    float_bottomed(held);
    return 1;
}

// \@addtotoporbot: the float `held` put at the top of the page where it lets it go there and the top has room. No
// float of its kind may be in the text or at the foot. Else it tries the foot. The result is 1 where it went
static int float_top_tried(const LayFloat *held, int required)
{
    const unsigned int kind = 1u << held->kind;
    if (((held->placement & LAY_FLOAT_TOP) != 0u) && (s_lay.top_left > 0u) &&
        float_space_checked(held, required, s_lay.top_room, s_lay.top_floats == 0) &&
        (((s_lay.mid_kinds | s_lay.bottom_kinds) & kind) == 0u))
    {
        float_topped(held);
        return 1;
    }
    return float_bottom_tried(held, required);
}

// The float `held` set in the text where it comes, as a box between two spaces of \intextsep. The space above it and
// its height count as text for the page
static void float_here(const LayFloat *held)
{
    const int space = lay_len(LEN_INTEXTSEP);
    const int stretch = length_stretch(LEN_INTEXTSEP);
    const int shrink = length_shrink(LEN_INTEXTSEP);
    vskip_shrinking(space, stretch, shrink);
    const long long baseline = vertical_line(held->height, 0);
    float_put(held, baseline - held->height);
    vskip_shrinking(space, stretch, shrink);
    s_lay.text_floats_height += held->height + (2 * space);
    s_lay.total_left -= (s_lay.total_left > 0u) ? 1u : 0u;
    s_lay.mid_kinds |= 1u << held->kind;
}

// \@addtocurcol: the float `held` placed as it comes. The page needs room for it beside its text, and no float of its
// kind may wait. Then it goes in the text, or to the page's top, or to its foot. Else it waits for a later page. A
// float that only here takes then takes the top too, as \@resethfps gives it. Where LaTeX's boxes are all full, it goes
// in the text
static void float_placed(LayFloat *held)
{
    const unsigned int kind = 1u << held->kind;
    int placed = 0;
    if ((held->placement & LAY_FLOAT_PLACES) != LAY_FLOAT_PAGE)
    {
        const long long text_top = s_lay.page_top + s_lay.text_top + s_lay.top_floats;
        // the height of the text on one page fits an int
        const int page_height = s_lay.page_fresh ? 0 : (int)(s_lay.pen - text_top);
        const int text_min = float_text_min(held->placement) + s_lay.text_floats_height;
        const int required = ((text_min > page_height) ? text_min : page_height) + held->height;
        const int room =
            (s_lay.col_room > required) && (s_lay.total_left > 0u) && ((floats_waiting_kinds() & kind) == 0u);
        const int here = room && ((s_lay.bottom_kinds & kind) == 0u) && ((held->placement & LAY_FLOAT_HERE) != 0u) &&
                         (s_lay.col_room > required + lay_len(LEN_INTEXTSEP));
        if (here)
        {
            float_here(held);
        }
        placed = here || (room && ((s_lay.bottom_kinds & kind) != 0u) && float_bottom_tried(held, required)) ||
                 (room && ((s_lay.bottom_kinds & kind) == 0u) && float_top_tried(held, required));
    }
    if (placed)
    {
        return;
    }
    if (s_lay.waits >= LAY_FLOATS)
    {
        float_here(held);
        return;
    }
    if ((held->placement & LAY_FLOAT_PLACES) == LAY_FLOAT_HERE)
    {
        held->placement = LAY_FLOAT_HERE | LAY_FLOAT_TOP | LAY_FLOAT_LIMITED;
    }
    s_lay.waiting[s_lay.waits] = *held;
    s_lay.waits += 1u;
}

// \@floatplacement: the page's floats begun. Its text has the text block's height, and its top and its foot the shares
// that \topfraction and \bottomfraction give. The counters give how many floats each takes. The page's items begin
// after the item `end`
static void floats_page_begun(unsigned int end)
{
    s_lay.col_room = s_lay.text_height;
    s_lay.top_room = float_share(float_fraction("topfraction", 11u, 700));
    s_lay.bottom_room = float_share(float_fraction("bottomfraction", 14u, 300));
    s_lay.top_left = s_lay.top_number;
    s_lay.bottom_left = s_lay.bottom_number;
    s_lay.total_left = s_lay.total_number;
    s_lay.text_floats_height = 0;
    s_lay.top_floats = 0;
    s_lay.bottom_floats = 0;
    s_lay.top_kinds = 0u;
    s_lay.mid_kinds = 0u;
    s_lay.bottom_kinds = 0u;
    s_lay.page_item = end;
    s_lay.page_block = s_lay.laid->blocks;
    s_lay.starts = 0u;
}

// \@startcolumn: each float that waits offered to the page that begins, in order, as \@addtonextcol offers it. A float
// goes to the page's top or its foot where it has room. A float of a kind that still waits waits too
static void floats_started(void)
{
    unsigned int kept = 0u;
    unsigned int kept_kinds = 0u;
    for (unsigned int at = 0u; at < s_lay.waits; at += 1u)
    {
        const LayFloat one = s_lay.waiting[at];
        const unsigned int kind = 1u << one.kind;
        const int required = one.height + float_text_min(one.placement);
        const int offered = ((one.placement & LAY_FLOAT_PLACES) != LAY_FLOAT_PAGE) && (s_lay.col_room > required) &&
                            (s_lay.total_left > 0u) && ((kept_kinds & kind) == 0u);
        if (!offered || !float_top_tried(&one, required))
        {
            s_lay.waiting[kept] = one;
            kept += 1u;
            kept_kinds |= kind;
        }
    }
    s_lay.waits = kept;
}

// The floats that wait and that `chosen` marks set on the page now, `count` of them, `total` high with their gaps.
// The macro \@fptop puts a fil above them, and \@fpbot a fil under them. The macro \@fpsep puts two fils and its space
// in each gap. Those that stay wait on in their order
static void floats_page_set(const unsigned char chosen[LAY_FLOATS], unsigned int count, int total, int gap)
{
    const int free = s_lay.text_height - total;
    const int fil = (free > 0) ? free / (2 * (int)count) : 0;
    long long top = s_lay.page_top + s_lay.text_top + fil;
    unsigned int kept = 0u;
    for (unsigned int at = 0u; at < s_lay.waits; at += 1u)
    {
        const LayFloat one = s_lay.waiting[at];
        if (chosen[at] != 0u)
        {
            float_put(&one, top);
            top += one.height + gap + (2 * fil);
        }
        else
        {
            s_lay.waiting[kept] = one;
            kept += 1u;
        }
    }
    s_lay.waits = kept;
    s_lay.page_fresh = 0;
}

// \@tryfcolumn: a page of floats made of the floats that wait, where they fill more than \floatpagefraction of it.
// The first float that can go on such a page takes each later float that fits under it, with a gap of \@fpsep. A kind
// that failed takes no place after it. On a \clearpage each float that waits can go, and the share is none. Then the
// page turns at the item `end`. The result is 1 where it made a page of floats
static int floats_page_made(unsigned int end)
{
    const int clearing = s_lay.floats_clearing;
    const int least = clearing ? LAY_IGNORE : float_share(float_fraction("floatpagefraction", 17u, 500));
    const int height = s_lay.text_height;
    // the gap between two floats is the natural size of \@fpsep
    const int gap = lay_len(LEN_FPSEP);
    unsigned int failed = 0u;
    for (unsigned int first = 0u; first < s_lay.waits; first += 1u)
    {
        const LayFloat *const anchor = &s_lay.waiting[first];
        const unsigned int kind = 1u << anchor->kind;
        const int paged = clearing || ((anchor->placement & LAY_FLOAT_PAGE) != 0u);
        // a float taller than the page goes alone on a \clearpage, as no page holds it
        if (((failed & kind) != 0u) || !paged || ((anchor->height > height) && !clearing))
        {
            failed |= kind;
            continue;
        }
        unsigned char chosen[LAY_FLOATS] = {0u};
        chosen[first] = 1u;
        unsigned int count = 1u;
        int total = anchor->height;
        unsigned int fail = 0u;
        for (unsigned int other = first + 1u; other < s_lay.waits; other += 1u)
        {
            const LayFloat *const next = &s_lay.waiting[other];
            const unsigned int next_kind = 1u << next->kind;
            const int with = total + gap + next->height;
            const int out = (((failed | fail) & next_kind) != 0u) ||
                            (!clearing && ((next->placement & LAY_FLOAT_PAGE) == 0u)) || (with > height);
            fail |= out ? next_kind : 0u;
            // a mark is 0 or 1, inside a byte
            chosen[other] = out ? (unsigned char)0u : (unsigned char)1u;
            count += out ? 0u : 1u;
            total = out ? total : with;
        }
        if (total > least)
        {
            floats_page_set(chosen, count, total, gap);
            page_turned(end);
            return 1;
        }
        failed |= kind;
    }
    return 0;
}

// \@doclearpage takes the floats at the top and the foot of a page that holds nothing else back to wait. They come
// before the floats that wait, those of the top first. Their items are the last of the pass
static void floats_taken_back(void)
{
    LayLaid *const laid = s_lay.laid;
    if (!s_lay.page_fresh || (s_lay.starts == 0u) || (laid->items != s_lay.started_end) ||
        (s_lay.waits + s_lay.starts > LAY_FLOATS))
    {
        return;
    }
    const unsigned int item = s_lay.started[0].item_from;
    const unsigned int block = s_lay.started[0].block_from;
    LayFloat back[LAY_FLOATS];
    unsigned int count = 0u;
    for (unsigned int where = LAY_FLOAT_TOP; where <= LAY_FLOAT_BOTTOM; where += LAY_FLOAT_TOP)
    {
        for (unsigned int at = 0u; at < s_lay.starts; at += 1u)
        {
            LayFloat one = s_lay.started[at];
            if (one.where == where)
            {
                float_kept(&one, one.item_from, one.block_from, one.top);
                back[count] = one;
                count += 1u;
            }
        }
    }
    for (unsigned int at = s_lay.waits; at > 0u; at -= 1u)
    {
        s_lay.waiting[at - 1u + count] = s_lay.waiting[at - 1u];
    }
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        s_lay.waiting[at] = back[at];
    }
    s_lay.waits += count;
    laid->items = item;
    laid->blocks = block;
    floats_page_begun(s_lay.page_item);
    s_lay.pen = s_lay.page_top + s_lay.text_top;
}

// \clearpage's floats. The floats at the top and the foot of a page that holds nothing else go back to wait. Then each
// float that waits goes on pages of floats, as \@doclearpage puts them
static void floats_cleared(void)
{
    if (s_lay.no_pages)
    {
        return;
    }
    s_lay.floats_clearing = 1;
    floats_taken_back();
    while (s_lay.waits > 0u)
    {
        if (!s_lay.page_fresh || (s_lay.top_floats > 0) || (s_lay.bottom_floats > 0))
        {
            s_lay.page_fresh = 0;
            page_next();
        }
        else if (!floats_page_made(s_lay.laid->items))
        {
            break;
        }
    }
    s_lay.floats_clearing = 0;
    floats_store_trimmed();
}

// A float of `kind`, 1 a figure and 2 a table, its body from `body` to `end`. The option from `option[0]` to
// `option[1]` gives its placement. With no option it takes \fps@figure or \fps@table where the text sets them. The
// float sets in a box of its own off the page, and the output routine places the box. A float with H, or inside a box
// that holds no pages, sets where it comes
static void float_set(unsigned int kind, const unsigned int option[2], unsigned int body, unsigned int end,
                      unsigned int depth)
{
    unsigned int placement = float_placement(s_cli_latex.text, option[0], option[1]);
    unsigned int fps_length = 0u;
    const char *const fps =
        latex_macro_body((kind == 1u) ? "fps@figure" : "fps@table", (kind == 1u) ? 10u : 9u, &fps_length);
    placement = ((option[1] <= option[0]) && (fps != EMBED_NULL) && (fps_length != 0u))
                    ? float_placement(fps, 0u, fps_length)
                    : placement;
    const unsigned int kind_before = s_lay.float_kind;
    const int no_indent = s_lay.no_indent;
    const int indent_after = s_lay.indent_after;
    s_lay.float_kind = kind;
    s_lay.no_indent = 1;
    s_lay.float_empty = 1;
    if ((placement == LAY_FLOAT_EXACT) || s_lay.no_pages)
    {
        vskip(lay_len(LEN_INTEXTSEP));
        walk(body, end, depth + 1u);
        para_end();
        vskip(lay_len(LEN_INTEXTSEP));
        s_lay.float_kind = kind_before;
        s_lay.no_indent = no_indent;
        s_lay.indent_after = indent_after;
        return;
    }
    LayLaid *const laid = s_lay.laid;
    const unsigned int item = laid->items;
    const unsigned int block = laid->blocks;
    const long long pen = s_lay.pen;
    const int depth_above = s_lay.depth;
    const int pending = s_lay.pending;
    const int pending_stretch = s_lay.pending_stretch;
    const int pending_shrink = s_lay.pending_shrink;
    const int fresh = s_lay.page_fresh;
    const int nobreak = s_lay.nobreak;
    const int break_penalty = s_lay.break_penalty;
    const LayBreak best = s_lay.best;
    const LayScope saved = scope_saved();
    s_lay.no_pages = 1;
    s_lay.pen = 0;
    s_lay.depth = LAY_IGNORE;
    s_lay.pending = 0;
    s_lay.pending_stretch = 0;
    s_lay.pending_shrink = 0;
    // the text of a float has no \parskip, as \@parboxrestore sets it
    length_set(LEN_PARSKIP, 0);
    sloppy_set();
    walk(body, end, depth + 1u);
    para_end();
    // A float's box ends with glue. Thus it has no depth, and its height holds its last space. The box starts at 0.
    // Thus its height fits an int
    LayFloat held = {.kind = kind,
                     .placement = placement,
                     .height = (int)(s_lay.pen + ((s_lay.depth > 0) ? s_lay.depth : 0) + s_lay.pending)};
    scope_restored(&saved);
    s_lay.no_pages = 0;
    s_lay.pen = pen;
    s_lay.depth = depth_above;
    s_lay.pending = pending;
    s_lay.pending_stretch = pending_stretch;
    s_lay.pending_shrink = pending_shrink;
    s_lay.page_fresh = fresh;
    s_lay.nobreak = nobreak;
    s_lay.break_penalty = break_penalty;
    s_lay.best = best;
    s_lay.float_kind = kind_before;
    // a float leaves the indent of the paragraph after it as it was
    s_lay.no_indent = no_indent;
    s_lay.indent_after = indent_after;
    float_held(&held, item, block);
    float_placed(&held);
    floats_store_trimmed();
}

// The page closed and the next begun, its counter one more, as page_turned turns it at the end of the items
static void page_next(void)
{
    page_turned(s_lay.laid->items);
}

// the page closed at a break that the text forces, with a \vfil before it, and the next begun
static void page_forced(void)
{
    s_lay.break_forced = 1;
    page_next();
    s_lay.break_forced = 0;
}

// The page closed with the items above the item `end`, and the next begun, its counter one more. The mark in force
// as the page ended holds where the next begins, and the next has no first mark yet. It has no best break yet. Where
// the floats that wait make a page of floats, that page comes first and turns in its place. Else the floats that wait
// go on the page where they can. The parts of footnotes that wait go on it then
static void page_turned(unsigned int end)
{
    page_close(end);
    // a break above the last items moves those first, and page_broken then raises the floats
    if (end == s_lay.laid->items)
    {
        floats_raised();
    }
    s_lay.page += 1u;
    s_lay.page_number += 1u;
    s_lay.page_top = page_top_of(s_lay.page);
    s_lay.pen = s_lay.page_top + s_lay.text_top;
    s_lay.depth = LAY_IGNORE;
    s_lay.pending = 0;
    s_lay.pending_stretch = 0;
    s_lay.pending_shrink = 0;
    s_lay.page_fresh = 1;
    s_lay.notes_room = 0;
    s_lay.notes_stretch = 0;
    s_lay.notes_shrink = 0;
    s_lay.notes_split = 0;
    s_lay.insert_penalties = 0;
    s_lay.this_page_style = s_lay.page_style;
    s_lay.page_mark = s_lay.latest_mark;
    s_lay.first_mark.had = 0;
    s_lay.best = (LayBreak){.cost = LAY_INFINITE};
    floats_page_begun(end);
    if (floats_page_made(end))
    {
        return;
    }
    if (!s_lay.floats_clearing)
    {
        floats_started();
    }
    notes_waiting_weighed();
}

// The page ended where it holds anything, as \newpage ends it. Where `floats`, the floats that wait then go on pages of
// floats, as \clearpage puts them. Where `recto` and the next page is a verso of two sides, an empty page goes before
// it, as \cleardoublepage puts one
static void page_ended(int recto, int floats)
{
    para_end();
    if (s_lay.no_pages)
    {
        return;
    }
    if (!s_lay.page_fresh)
    {
        // a footnote that waits behind a split makes this break awful. Thus the page breaks at its best break
        if (s_lay.insert_penalties >= LAY_NO_BREAK)
        {
            (void)page_broken();
        }
        if (!s_lay.page_fresh)
        {
            page_forced();
        }
        notes_flush(0);
    }
    if (floats)
    {
        floats_cleared();
        notes_flush(0);
    }
    if (recto && s_lay.twoside && ((s_lay.page & 1u) != 0u))
    {
        s_lay.this_page_style = LAY_STYLE_EMPTY;
        page_next();
    }
}

// The page ended as \clearpage ends it, its floats on pages of floats, and a verso of two sides empty where `recto`
static void page_cleared(int recto)
{
    page_ended(recto, 1);
}

// The items of each verso of two sides moved across by the shift of its block. The page of an item is the page whose
// span down the column holds its top. Only the pass that writes moves them
static void versos_moved(void)
{
    if (!s_lay.writing || (s_lay.verso_shift == 0))
    {
        return;
    }
    const int shift = px(s_lay.verso_shift);
    const long long span = (long long)page_pitch();
    for (unsigned int item = 0u; item < s_lay.laid->items; item += 1u)
    {
        CliPreviewItem *const moved = &s_lay.laid->item[item];
        const long long down = ((long long)moved->y * 1000LL) - page_top_of(0u);
        const long long page = (down > 0LL) ? down / span : 0LL;
        moved->x += ((page & 1LL) != 0LL) ? shift : 0;
    }
}

// The slot of the foot that holds the page's number after a foot command for `slot` with the text from `from` to before
// `to`. A text that shows \pagemark or \thepage takes the number to `slot`. One that does not takes it from `slot`,
// where `slot` had it, and leaves `held` as it was where not
static unsigned int foot_slot(unsigned int from, unsigned int to, unsigned int slot, unsigned int held)
{
    const char *const text = s_cli_latex.text + from;
    const int shows =
        (cellul.find(&(CatenaFinitaCfg){.src = text, .cap = to - from, .other = "\\pagemark", .other_cap = 9u}) !=
         EMBED_NULL) ||
        (cellul.find(&(CatenaFinitaCfg){.src = text, .cap = to - from, .other = "\\thepage", .other_cap = 8u}) !=
         EMBED_NULL);
    if (shows)
    {
        return slot;
    }
    return (held == slot) ? LAY_SLOT_NONE : held;
}

// a rule 0.4 points thick and `width` wide from `x`, its middle at `middle` down the column, put as an item
static void rule_drawn(int x, long long middle, int width, unsigned int at)
{
    if (s_lay.quiet)
    {
        return;
    }
    const int thickness = 4 * (LAY_PT / 10);
    const int height = px(thickness);
    (void)item_put(&(CliPreviewItem){.type = CLI_PREVIEW_ITEM_RULE,
                                     .x = px(x),
                                     .y = px(middle - (thickness / 2)),
                                     .width = px(width),
                                     .height = (height > 0) ? height : 1,
                                     .role = CLI_PREVIEW_ROLE_TEXT,
                                     .stroke = CLI_PREVIEW_ROLE_NONE,
                                     .line = line_at(at)});
}

// The thousandths of the class's baseline that the lined chapter heads of classicthesis set, as the shipped PDFs
// measure them. The first rule goes below the text block's top, and a number's room goes above it. The number's
// baseline goes above the rule, and the title's baseline below it. The second rule goes below the title's last
// baseline
#define LAY_LINED_RULE 1871
#define LAY_LINED_NUMBER 5440
#define LAY_LINED_RAISE 1379
#define LAY_LINED_TITLE 1695
#define LAY_LINED_UNDER 1170

// The pen set so that the next line's baseline falls at `baseline`, a baseline's skip under it
static void pen_before(long long baseline)
{
    s_lay.page_fresh = 0;
    s_lay.pending = 0;
    s_lay.depth = 0;
    s_lay.pen = baseline - baseline_skip();
}

// The head of a chapter of classicthesis's lined style, with the number `number` of `length` bytes and the title
// `title`. The number goes large and gray, flush right above the first rule. The title goes between two rules in
// letterspaced capitals, flush left at the body's size
static void chapter_lined(const char *number, unsigned int length, const LayTitle *title, unsigned int at)
{
    const int skip = (int)s_skips[LAY_NORMAL] * LATEX_MILLI;
    const int left = s_lay.page_left;
    long long rule = s_lay.page_top + s_lay.text_top + length_share(skip, LAY_LINED_RULE);
    if (length != 0u)
    {
        rule += length_share(skip, LAY_LINED_NUMBER);
        LatexPlaced glyphs[LATEX_NUMBER];
        unsigned int count = 0u;
        const int width = ascii_row(number, 7u * s_sizes[LAY_NORMAL], CLI_PREVIEW_ROLE_QUIET, 0, glyphs, &count);
        if (!s_lay.quiet)
        {
            row_emit(glyphs, count, left + s_lay.page_width - width, rule - length_share(skip, LAY_LINED_RAISE));
        }
    }
    rule_drawn(left, rule, s_lay.page_width, at);
    pen_before(rule + length_share(skip, LAY_LINED_TITLE));
    const LayScope saved = scope_saved();
    s_lay.scope.font = (LayFont){.family = LAY_ROMAN, .size = s_sizes[LAY_NORMAL], .role = CLI_PREVIEW_ROLE_TEXT};
    s_lay.scope.align = LAY_LEFT;
    cased_set(&s_cased[0]);
    s_lay.no_indent = 1;
    para_open(at);
    s_lay.para_heading = 1;
    s_lay.para_ragged = 1;
    title_walked(title, 0, at);
    para_end();
    scope_restored(&saved);
    const long long under = s_lay.pen + length_share(skip, LAY_LINED_UNDER);
    rule_drawn(left, under, s_lay.page_width, at);
    // the rule leaves no depth. Thus TeX puts no interline glue under it. The next line's top goes the `\titlespacing`
    // after the chapter, 1.2 baselines, under the rule
    s_lay.page_fresh = 0;
    s_lay.pen = under;
    s_lay.depth = LAY_IGNORE;
    s_lay.pending = length_share(baseline_skip(), 1200);
}

// The head of a chapter as book.cls sets it, 50 points under the text block's top. Where it has a number, "Chapter"
// and the number `number` go in bold at \huge, then 20 points. The title goes in bold at \Huge, then 40 points
static void chapter_plain(const char *number, unsigned int length, const LayTitle *title, unsigned int at)
{
    s_lay.page_fresh = 0;
    s_lay.depth = LAY_IGNORE;
    s_lay.pen = s_lay.page_top + s_lay.text_top;
    s_lay.pending = 50 * LAY_PT;
    const LayScope saved = scope_saved();
    s_lay.scope.font = (LayFont){.family = LAY_ROMAN, .bold = 1u, .size = s_sizes[8], .role = CLI_PREVIEW_ROLE_TEXT};
    s_lay.scope.align = LAY_LEFT;
    s_lay.no_indent = 1;
    if (length != 0u)
    {
        para_open(at);
        s_lay.para_heading = 1;
        text_string("Chapter", 7u, at);
        text_space(at);
        text_string(number, length, at);
        para_end();
        vskip(20 * LAY_PT);
        s_lay.no_indent = 1;
    }
    s_lay.scope.font.size = s_sizes[9];
    para_open(at);
    s_lay.para_heading = 1;
    s_lay.para_ragged = 1;
    title_walked(title, 0, at);
    para_end();
    scope_restored(&saved);
    vskip(40 * LAY_PT);
}

// A chapter set on a page of its own, a recto where chapters open right, in the plain style. It takes a number where
// `numbered` and the matter numbers chapters. Its head is classicthesis's lined one or book.cls's. The text after it
// starts with no indent. It sets the marks where `marked`, and puts its entry in the contents where `listed`
static void chapter_set(int numbered, int listed, int marked, const LayTitle *title, unsigned int at)
{
    page_cleared(s_lay.openright);
    s_lay.this_page_style = LAY_STYLE_PLAIN;
    char number[LATEX_NUMBER] = {0};
    if (numbered && s_lay.chapters_numbered)
    {
        s_lay.section[0] += 1u;
        counters_reset(0u);
        heading_number(0u, number);
        number_set(number);
    }
    const unsigned int length = (unsigned int)cellul.len(&(CatenaFinitaCfg){.src = number, .cap = LATEX_NUMBER});
    if (s_lay.thesis)
    {
        chapter_lined(number, length, title, at);
    }
    else
    {
        chapter_plain(number, length, title, at);
    }
    s_lay.no_indent = 1;
    s_lay.nobreak = 1;
    if (marked)
    {
        marks_set(1, number, title, at);
    }
    if (listed)
    {
        content_put(0u, number, title);
    }
}

// The indent and the room for the number of an entry of each level of the contents, as tocloft sets them. Each is
// in thousandths of an em. Then the length that goes above an entry of each level
static const int s_entry_indent[4] = {0, 1500, 3800, 7000};
static const int s_entry_room[4] = {1500, 2300, 3200, 4100};
static const unsigned int s_entry_before[4] = {LEN_CFTBEFORECHAPSKIP, LEN_CFTBEFORESECSKIP, LEN_CFTBEFORESUBSECSKIP,
                                               LEN_CFTBEFORESUBSUBSECSKIP};
// One entry of the contents set as a paragraph, as \@dottedtocline sets it. Its number goes at its level's indent, and
// its title in the room after that. Each line ends \@tocrmarg before the text block's right. The last line takes dots
// to the number of its page, flush right in a box \@pnumwidth wide. No page breaks inside an entry.
//
// Under classicthesis a chapter's title goes in letterspaced small capitals and a page's number in the link's color
static void entry_set(const LayContent *entry, int first, unsigned int at)
{
    if (s_lay.quiet)
    {
        return;
    }
    const unsigned int level = (entry->level < 4u) ? entry->level : 3u;
    if (!first)
    {
        vskip(lay_len(s_entry_before[level]));
    }
    const LayScope saved = scope_saved();
    const int club = s_lay.penalties[LAY_CLUB];
    const int widow = s_lay.penalties[LAY_WIDOW];
    const int broken = s_lay.penalties[LAY_BROKEN];
    s_lay.penalties[LAY_CLUB] = LAY_NO_BREAK;
    s_lay.penalties[LAY_WIDOW] = LAY_NO_BREAK;
    s_lay.penalties[LAY_BROKEN] = LAY_NO_BREAK;
    const unsigned int size = s_sizes[LAY_NORMAL];
    const int left = s_lay.page_left + em(s_entry_indent[level]);
    const int title_left = left + em(s_entry_room[level]);
    s_lay.scope.left = title_left;
    s_lay.scope.width = (s_lay.page_left + s_lay.page_width) - lay_len(LEN_TOCRMARG) - title_left;
    s_lay.scope.align = LAY_JUSTIFY;
    s_lay.scope.ragged_skip = 0;
    length_set(LEN_PARSKIP, 0);
    s_lay.scope.font = (LayFont){.family = LAY_ROMAN, .size = size, .role = CLI_PREVIEW_ROLE_TEXT};
    label_string(entry->number,
                 (unsigned int)cellul.len(&(CatenaFinitaCfg){.src = entry->number, .cap = LATEX_NUMBER}));
    s_lay.label_right = left + s_lay.label_width;
    s_lay.label_pending = 1;
    // where hyperref colors its links, the page number links, and the whole entry where linktocpage is off
    const unsigned int linked = link_role_of(s_lay.link_role);
    const LayFont font = {.family = LAY_ROMAN,
                          .bold = (!s_lay.thesis && (level == 0u)) ? 1u : 0u,
                          .size = size,
                          .role = s_lay.toc_page_linked ? CLI_PREVIEW_ROLE_TEXT : linked};
    s_lay.scope.font = font;
    s_lay.no_indent = 1;
    para_open(at);
    const int cased = s_lay.thesis && (level == 0u);
    if (cased)
    {
        cased_set(&s_cased[1]);
    }
    title_walked(&entry->title, 1, at);
    // no letter-spacing stands after the last letter of the title
    glue_put(cased ? -s_cased[1].tracking * (int)size : 0, 0, 0, LAY_LEADERS, 1, at);
    s_lay.scope.font = (LayFont){.family = LAY_ROMAN, .size = size, .role = linked};
    text_string(entry->page, (unsigned int)cellul.len(&(CatenaFinitaCfg){.src = entry->page, .cap = LATEX_NUMBER}), at);
    if (s_lay.words != 0u)
    {
        LayWord *const box = &s_words[s_lay.words - 1u];
        const int lead = lay_len(LEN_PNUMWIDTH) - box->width;
        for (unsigned int glyph = 0u; (lead > 0) && (glyph < box->count); glyph += 1u)
        {
            s_cli_latex.placed[box->first + glyph].x += lead;
        }
        box->width += (lead > 0) ? lead : 0;
    }
    para_end();
    s_lay.penalties[LAY_CLUB] = club;
    s_lay.penalties[LAY_WIDOW] = widow;
    s_lay.penalties[LAY_BROKEN] = broken;
    scope_restored(&saved);
}

// The table of contents set as a chapter of its own, marked but not listed, then each entry that the first pass
// recorded. Under classicthesis the first entry's baseline stands under the place where a chapter's text begins. The
// space is 0.7em less a quarter of a baseline, as the shipped PDFs measure it. The height of the entry's line does
// not move it
static void contents_set(unsigned int at)
{
    const LayTitle title = {.literal = "Contents"};
    chapter_set(0, 0, 1, &title, at);
    if (s_lay.thesis)
    {
        s_lay.pen += em(700) - length_share((int)s_skips[LAY_NORMAL] * LATEX_MILLI, 255) - baseline_skip();
        s_lay.depth = 0;
    }
    int first = 1;
    for (unsigned int entry = 0u; entry < s_content_count; entry += 1u)
    {
        if (s_contents[entry].level <= s_lay.toc_depth)
        {
            entry_set(&s_contents[entry], first, at);
            first = 0;
        }
    }
    s_lay.no_indent = 1;
}

// ---- the pictures of TikZ ----

// the most styles, nodes and lines of a node's text that a tikzpicture holds, and the deepest that styles nest
#define LAY_TIKZ_STYLES 16u
#define LAY_TIKZ_NODES 32u
#define LAY_TIKZ_LINES 4u
#define LAY_TIKZ_DEPTH 4u

// a place past each point of a picture, in the layout's unit
#define LAY_TIKZ_FAR 0x3fffffff

// the places of a node beside another, or of a label beside its point
#define LAY_TIKZ_HERE 0u
#define LAY_TIKZ_RIGHT 1u
#define LAY_TIKZ_LEFT 2u
#define LAY_TIKZ_BELOW 3u
#define LAY_TIKZ_ABOVE 4u
#define LAY_TIKZ_BELOW_LEFT 5u
#define LAY_TIKZ_BELOW_RIGHT 6u

// A style of a picture: its name before "/.style", and its options
typedef struct
{
    unsigned int name[2];
    unsigned int options[2];
} LayTikzStyle;

// How a node or a path looks, as its options give it. First the size and the role of its text. Then whether it has a
// border, the role of the border, and the role of its fill, none for no fill. Then its inner sep.
//
// Its place is beside the node from `of[0]` to before `of[1]`, down and across from it. Last, whether a path ends in
// an arrow's tip, and whether it starts in one
typedef struct
{
    unsigned int size;
    unsigned int role;
    int drawn;
    unsigned int ink;
    unsigned int fill;
    int sep;
    unsigned int place;
    int down;
    int across;
    unsigned int of[2];
    int arrow;
    int tail;
} LayTikzLook;

// A node of a picture: its name, its look, and its text's lines, each a range and the room added above it. Then its
// middle down and across the picture, and half its width and half its height. Last, the height of its text's first line
// above its baseline, and the distance between its baselines
typedef struct
{
    unsigned int name[2];
    LayTikzLook look;
    unsigned int line[LAY_TIKZ_LINES][2];
    int lift[LAY_TIKZ_LINES];
    unsigned int lines;
    int x;
    int y;
    int half_width;
    int half_height;
    int first_height;
    int skip;
} LayTikzNode;

// A picture: its styles, its nodes, and the distances between nodes down and across. Last, the scale of its
// coordinates in thousandths
typedef struct
{
    LayTikzStyle style[LAY_TIKZ_STYLES];
    unsigned int styles;
    LayTikzNode node[LAY_TIKZ_NODES];
    unsigned int nodes;
    int down;
    int across;
    int scale;
} LayTikz;

// the row that a node's line captures and draws from, one at a time
static LayMark s_tikz_row;

// the style named from `from` to before `to`, or LAY_TIKZ_STYLES where the picture has none of that name
static unsigned int tikz_style_found(const LayTikz *tikz, unsigned int from, unsigned int to)
{
    for (unsigned int at = 0u; at < tikz->styles; at += 1u)
    {
        const unsigned int *const name = tikz->style[at].name;
        if ((name[1] - name[0] == to - from) &&
            (memor.cmp(&(MemoriaCfg){
                 .src = s_cli_latex.text + from, .other = s_cli_latex.text + name[0], .bytes = to - from}) == 0))
        {
            return at;
        }
    }
    return LAY_TIKZ_STYLES;
}

// the node named from `from` to before `to`, or LAY_TIKZ_NODES where the picture has none of that name
static unsigned int tikz_node_found(const LayTikz *tikz, unsigned int from, unsigned int to)
{
    for (unsigned int at = 0u; at < tikz->nodes; at += 1u)
    {
        const unsigned int *const name = tikz->node[at].name;
        if ((name[1] - name[0] == to - from) &&
            (memor.cmp(&(MemoriaCfg){
                 .src = s_cli_latex.text + from, .other = s_cli_latex.text + name[0], .bytes = to - from}) == 0))
        {
            return at;
        }
    }
    return LAY_TIKZ_NODES;
}

// The place `key` from `from` to before `to` gives, as "right=of a" or "below left=11mm and 1mm of a". The lengths
// before "of" are down and across, one length both. With none the picture's node distance holds
static void tikz_place_read(const LayTikz *tikz, unsigned int place, unsigned int from, unsigned int to,
                            LayTikzLook *look)
{
    look->place = place;
    look->down = tikz->down;
    look->across = tikz->across;
    look->of[0] = look->of[1] = from;
    const char *const text = s_cli_latex.text;
    const char *const of =
        cellul.find(&(CatenaFinitaCfg){.src = text + from, .cap = to - from, .other = "of ", .other_cap = 3u});
    if (of == EMBED_NULL)
    {
        return;
    }
    // a place inside the text is far inside what a word holds
    const unsigned int of_at = (unsigned int)(of - text);
    look->of[0] = latex_blank_end(of_at + 3u, to);
    look->of[1] = (unsigned int)EMBED_CALL(text_at_size_classes.back_end, TextAtSizeClassesCfg, .text = text, .at = to,
                                           .size = to, .set = " \t\r\n");
    if (of_at <= from)
    {
        return;
    }
    const char *const and_at =
        cellul.find(&(CatenaFinitaCfg){.src = text + from, .cap = of_at - from, .other = " and ", .other_cap = 5u});
    const unsigned int split = (and_at != EMBED_NULL) ? (unsigned int)(and_at - text) : of_at;
    look->down = latex_length_read(from, split);
    look->across = (and_at != EMBED_NULL) ? latex_length_read(split + 5u, of_at) : look->down;
}

// The options from `from` to before `to` read into `look`. A style's name reads its options in its place, no deeper
// than LAY_TIKZ_DEPTH. The keys read are draw, fill, text, color, font, inner sep, the places, and an arrow's tips. A
// key that is a color alone colors the border and the text
static void tikz_look_read(const LayTikz *tikz, unsigned int from, unsigned int to, LayTikzLook *look,
                           unsigned int depth)
{
    static const struct
    {
        const char *name;
        unsigned int place;
    } s_places[7] = {{"right", LAY_TIKZ_RIGHT},           {"left", LAY_TIKZ_LEFT},
                     {"below", LAY_TIKZ_BELOW},           {"above", LAY_TIKZ_ABOVE},
                     {"below left", LAY_TIKZ_BELOW_LEFT}, {"below right", LAY_TIKZ_BELOW_RIGHT},
                     {"above right", LAY_TIKZ_ABOVE}};
    const char *const text = s_cli_latex.text;
    for (unsigned int at = from; at < to;)
    {
        unsigned int key[2];
        unsigned int value[2];
        at = option_next(at, to, key, value);
        if (key[1] <= key[0])
        {
            continue;
        }
        const unsigned int style = tikz_style_found(tikz, key[0], key[1]);
        if ((style != LAY_TIKZ_STYLES) && (depth < LAY_TIKZ_DEPTH))
        {
            tikz_look_read(tikz, tikz->style[style].options[0], tikz->style[style].options[1], look, depth + 1u);
            continue;
        }
        const int draws = range_named(key[0], key[1], "draw");
        look->drawn = draws ? !range_named(value[0], value[1], "none") : look->drawn;
        // a fill or a text takes the color that xcolor names, and a fill with no color is black
        const unsigned int color = color_read(value[0], value[1]);
        const int named = color != CLI_PREVIEW_ROLE_TEXT;
        const unsigned int fill = (value[1] > value[0]) ? color : (CLI_PREVIEW_ROLE_INK | 0x000000u);
        look->fill = (range_named(key[0], key[1], "fill") && (named || (value[1] <= value[0]))) ? fill : look->fill;
        look->role = (range_named(key[0], key[1], "text") && named) ? color : look->role;
        look->ink = (draws && named) ? color : look->ink;
        const int keyed = range_named(key[0], key[1], "color");
        const unsigned int alone =
            keyed ? color : ((value[1] <= value[0]) ? color_read(key[0], key[1]) : CLI_PREVIEW_ROLE_TEXT);
        look->role = (alone != CLI_PREVIEW_ROLE_TEXT) ? alone : look->role;
        look->ink = (alone != CLI_PREVIEW_ROLE_TEXT) ? alone : look->ink;
        look->sep = range_named(key[0], key[1], "inner sep") ? latex_length_read(value[0], value[1]) : look->sep;
        look->arrow =
            look->arrow ||
            ((text[key[0]] == '-') &&
             ((cellul.find(&(CatenaFinitaCfg){
                   .src = text + key[0], .cap = key[1] - key[0], .other = "atex", .other_cap = 4u}) != EMBED_NULL) ||
              (text[key[1] - 1u] == '>')));
        // "<-" and "<->" start in a tip, and the second ends in one too
        const int tailed = (key[1] >= key[0] + 2u) && (text[key[0]] == '<') && (text[key[0] + 1u] == '-');
        look->tail = look->tail || tailed;
        look->arrow = look->arrow || (tailed && (text[key[1] - 1u] == '>'));
        if (range_named(key[0], key[1], "font") && (value[1] > value[0] + 1u) && (text[value[0]] == '\\'))
        {
            const unsigned int found = command_found(value[0] + 1u, latex_name_end(value[0] + 1u, value[1]));
            // a size's place is below ten
            look->size = ((found != s_command_count) && (s_commands[found].handler == T_SIZE))
                             ? s_sizes[(unsigned int)s_commands[found].value]
                             : look->size;
        }
        for (unsigned int place = 0u; place < 7u; place += 1u)
        {
            if (range_named(key[0], key[1], s_places[place].name))
            {
                tikz_place_read(tikz, s_places[place].place, value[0], value[1], look);
            }
        }
    }
}

// The line from `from` to before `to` captured into s_tikz_row in the type of `look`
static void tikz_row_captured(const LayTikzLook *look, unsigned int from, unsigned int to, unsigned int at)
{
    const LayFont font = {.family = LAY_ROMAN, .size = look->size, .role = look->role};
    const LayTitle title = {.from = from, .to = to};
    row_captured(&s_tikz_row, &font, EMBED_NULL, "", 0, &title, at);
}

// The text of a node from `from` to before `to` split into its lines at each \\. The room in brackets after
// a \\ goes above the line after it. Then the node measured: its lines' widest and their height, with its inner sep
// around them
static void tikz_node_measured(LayTikzNode *node, unsigned int from, unsigned int to, unsigned int at)
{
    const char *const text = s_cli_latex.text;
    node->lines = 0u;
    unsigned int start = from;
    int lift = 0;
    while ((start <= to) && (node->lines < LAY_TIKZ_LINES))
    {
        const char *const broken =
            cellul.find(&(CatenaFinitaCfg){.src = text + start, .cap = to - start, .other = "\\\\", .other_cap = 2u});
        // a place inside the text is far inside what a word holds
        const unsigned int end = (broken != EMBED_NULL) ? (unsigned int)(broken - text) : to;
        node->line[node->lines][0] = start;
        node->line[node->lines][1] = end;
        node->lift[node->lines] = lift;
        node->lines += 1u;
        if (broken == EMBED_NULL)
        {
            break;
        }
        unsigned int room[2];
        const unsigned int past = latex_blank_end(end + 2u, to);
        start = ((past < to) && (text[past] == '[')) ? option_read(past, to, room) : end + 2u;
        lift = ((past < to) && (text[past] == '[')) ? latex_length_read(room[0], room[1]) : 0;
    }
    const LayScope saved = scope_saved();
    s_lay.scope.font.size = node->look.size;
    s_lay.scope.baseline_size = 0u;
    node->skip = baseline_skip();
    scope_restored(&saved);
    int widest = 0;
    int height = 0;
    for (unsigned int line = 0u; line < node->lines; line += 1u)
    {
        tikz_row_captured(&node->look, node->line[line][0], node->line[line][1], at);
        widest = (s_tikz_row.width > widest) ? s_tikz_row.width : widest;
        node->first_height = (line == 0u) ? s_tikz_row.height : node->first_height;
        height += (line == 0u) ? s_tikz_row.height : node->skip + node->lift[line];
        height += (line + 1u == node->lines) ? s_tikz_row.depth : 0;
    }
    node->half_width = (widest / 2) + node->look.sep;
    node->half_height = (height / 2) + node->look.sep;
}

// The node `node` put beside the node `beside` as its look's place gives, its middle set
static void tikz_node_placed(LayTikzNode *node, const LayTikzNode *beside)
{
    const LayTikzLook *const look = &node->look;
    const int right = beside->x + beside->half_width + look->across + node->half_width;
    const int left = beside->x - beside->half_width - look->across - node->half_width;
    const int below = beside->y + beside->half_height + look->down + node->half_height;
    const int above = beside->y - beside->half_height - look->down - node->half_height;
    node->x = beside->x;
    node->y = beside->y;
    node->x = ((look->place == LAY_TIKZ_RIGHT) || (look->place == LAY_TIKZ_BELOW_RIGHT)) ? right : node->x;
    node->x = ((look->place == LAY_TIKZ_LEFT) || (look->place == LAY_TIKZ_BELOW_LEFT)) ? left : node->x;
    node->y = ((look->place == LAY_TIKZ_BELOW) || (look->place == LAY_TIKZ_BELOW_LEFT) ||
               (look->place == LAY_TIKZ_BELOW_RIGHT))
                  ? below
                  : node->y;
    node->y = (look->place == LAY_TIKZ_ABOVE) ? above : node->y;
}

// The label `node` put beside the point at `x` and `y`, as its look's place gives. It is above, below, left, right, or
// at a corner under the point
static void tikz_label_placed(LayTikzNode *node, int x, int y)
{
    const unsigned int place = node->look.place;
    const int below_left = place == LAY_TIKZ_BELOW_LEFT;
    const int below_right = place == LAY_TIKZ_BELOW_RIGHT;
    node->x = x;
    node->y = y;
    node->x = ((place == LAY_TIKZ_LEFT) || below_left) ? x - node->half_width : node->x;
    node->x = ((place == LAY_TIKZ_RIGHT) || below_right) ? x + node->half_width : node->x;
    node->y = (place == LAY_TIKZ_ABOVE) ? y - node->half_height : node->y;
    node->y = ((place == LAY_TIKZ_BELOW) || below_left || below_right) ? y + node->half_height : node->y;
}

// the square root of `value`, rounded down, by Newton's steps from a root at least as large
static long long tikz_root(long long value)
{
    if (value <= 1LL)
    {
        return (value > 0LL) ? 1LL : 0LL;
    }
    long long root = value;
    long long next = (root + 1LL) / 2LL;
    while (next < root)
    {
        root = next;
        next = (root + (value / root)) / 2LL;
    }
    return root;
}

// The point where the line from the middle of `node` toward `x` and `y` leaves its border, into `out`
static void tikz_border(const LayTikzNode *node, int x, int y, int out[2])
{
    const long long across = (long long)x - node->x;
    const long long down = (long long)y - node->y;
    const long long wide = (across < 0LL) ? -across : across;
    const long long deep = (down < 0LL) ? -down : down;
    // the share of the way to the point that the border takes, in millionths, the less of its two sides
    long long share = 1000000LL;
    share = ((wide != 0LL) && ((node->half_width * 1000000LL) / wide < share)) ? (node->half_width * 1000000LL) / wide
                                                                               : share;
    share = ((deep != 0LL) && ((node->half_height * 1000000LL) / deep < share)) ? (node->half_height * 1000000LL) / deep
                                                                                : share;
    // a point inside the picture is far inside what a word holds
    out[0] = node->x + (int)((across * share) / 1000000LL);
    out[1] = node->y + (int)((down * share) / 1000000LL);
}

// A segment from `from` to `to` in the picture, put as an item in the role `role`. The picture's left and
// top are at `left` and `top`
static void tikz_segment(const int from[2], const int to[2], unsigned int role, int left, long long top,
                         unsigned int line)
{
    (void)item_put(&(CliPreviewItem){.type = CLI_PREVIEW_ITEM_SEGMENT,
                                     .x = px(left + from[0]),
                                     .y = px(top + from[1]),
                                     .width = px(left + to[0]) - px(left + from[0]),
                                     .height = px(top + to[1]) - px(top + from[1]),
                                     .role = role,
                                     .stroke = CLI_PREVIEW_ROLE_NONE,
                                     .line = line});
}

// The node `node` drawn with the picture's left and top at `left` and `top`. Its fill and its border go as one box.
// Then each line of its text goes centered on its middle
static void tikz_node_drawn(const LayTikzNode *node, int left, long long top, unsigned int at)
{
    const LayTikzLook *const look = &node->look;
    if (look->drawn || (look->fill != CLI_PREVIEW_ROLE_NONE))
    {
        (void)item_put(&(CliPreviewItem){.type = CLI_PREVIEW_ITEM_BOX,
                                         .x = px(left + node->x - node->half_width),
                                         .y = px(top + node->y - node->half_height),
                                         .width = px(2 * node->half_width),
                                         .height = px(2 * node->half_height),
                                         .role = look->fill,
                                         .stroke = look->drawn ? look->ink : CLI_PREVIEW_ROLE_NONE,
                                         .line = line_at(at)});
    }
    long long baseline = top + node->y - node->half_height + look->sep + node->first_height;
    for (unsigned int line = 0u; line < node->lines; line += 1u)
    {
        baseline += (line == 0u) ? 0 : node->skip + node->lift[line];
        tikz_row_captured(look, node->line[line][0], node->line[line][1], at);
        row_emit(s_tikz_row.glyph, s_tikz_row.count, left + node->x - (s_tikz_row.width / 2), baseline);
    }
}

// The look that a node of the picture starts from, as TikZ sets it. Its text has the size of the type now and the
// text's role, and its inner sep is a third of an em. The style "every node" follows
static LayTikzLook tikz_look_begun(const LayTikz *tikz)
{
    LayTikzLook look = {.size = s_lay.scope.font.size,
                        .role = CLI_PREVIEW_ROLE_TEXT,
                        .ink = CLI_PREVIEW_ROLE_TEXT,
                        .fill = CLI_PREVIEW_ROLE_NONE,
                        .sep = 333 * (int)s_lay.scope.font.size};
    static const char s_every[] = "every node";
    for (unsigned int at = 0u; at < tikz->styles; at += 1u)
    {
        const unsigned int *const name = tikz->style[at].name;
        if ((name[1] - name[0] == EMBED_SIZEOF(s_every) - 1u) &&
            (memor.cmp(&(MemoriaCfg){
                 .src = s_cli_latex.text + name[0], .other = s_every, .bytes = EMBED_SIZEOF(s_every) - 1u}) == 0))
        {
            tikz_look_read(tikz, tikz->style[at].options[0], tikz->style[at].options[1], &look, 0u);
        }
    }
    return look;
}

// The name in parentheses at `at` read into `name`: the place past it, or `at` where no parenthesis opens there
static unsigned int tikz_name_read(unsigned int at, unsigned int to, unsigned int name[2])
{
    const unsigned int open = latex_blank_end(at, to);
    if ((open >= to) || (s_cli_latex.text[open] != '('))
    {
        name[0] = name[1] = at;
        return at;
    }
    const unsigned int close =
        (unsigned int)EMBED_CALL(text_at_size_classes.to_any, TextAtSizeClassesCfg, .text = s_cli_latex.text,
                                 .at = open + 1u, .size = to, .set = ")");
    name[0] = latex_blank_end(open + 1u, close);
    name[1] = (unsigned int)EMBED_CALL(text_at_size_classes.back_end, TextAtSizeClassesCfg, .text = s_cli_latex.text,
                                       .at = close, .size = to, .set = " \t\r\n");
    return (close < to) ? close + 1u : to;
}

// The options of a tikzpicture from `from` to before `to` read: its styles, its node distance and its scale
static void tikz_options_read(LayTikz *tikz, unsigned int from, unsigned int to)
{
    const char *const text = s_cli_latex.text;
    for (unsigned int at = from; at < to;)
    {
        unsigned int key[2];
        unsigned int value[2];
        at = option_next(at, to, key, value);
        const char *const styled = cellul.find(
            &(CatenaFinitaCfg){.src = text + key[0], .cap = key[1] - key[0], .other = "/.style", .other_cap = 7u});
        if ((styled != EMBED_NULL) && (tikz->styles < LAY_TIKZ_STYLES))
        {
            LayTikzStyle *const style = &tikz->style[tikz->styles];
            style->name[0] = key[0];
            // a place inside the text is far inside what a word holds
            style->name[1] = (unsigned int)(styled - text);
            style->options[0] = value[0];
            style->options[1] = value[1];
            tikz->styles += 1u;
            continue;
        }
        if (range_named(key[0], key[1], "scale") && (thousandths_read(value[0], value[1]) > 0))
        {
            tikz->scale = thousandths_read(value[0], value[1]);
        }
        if (range_named(key[0], key[1], "node distance"))
        {
            const char *const and_at = cellul.find(&(CatenaFinitaCfg){
                .src = text + value[0], .cap = value[1] - value[0], .other = " and ", .other_cap = 5u});
            const unsigned int split = (and_at != EMBED_NULL) ? (unsigned int)(and_at - text) : value[1];
            tikz->down = latex_length_read(value[0], split);
            tikz->across = (and_at != EMBED_NULL) ? latex_length_read(split + 5u, value[1]) : tikz->down;
        }
    }
}

// A point of a path: its place down and across the picture, and the node that it is the middle of. The node is
// LAY_TIKZ_NODES where the point is a coordinate. `found` is 0 where no point reads
typedef struct
{
    int at[2];
    unsigned int node;
    int found;
} LayTikzPoint;

// The number of a coordinate from `from` to before `to`, in the layout's unit. A number alone counts centimeters by the
// picture's scale, and one with a unit is a length
static int tikz_number(const LayTikz *tikz, unsigned int from, unsigned int to)
{
    const char *const text = s_cli_latex.text;
    unsigned int at = latex_blank_end(from, to);
    const int minus = (at < to) && (text[at] == '-');
    at += minus ? 1u : 0u;
    const unsigned int unit = (unsigned int)EMBED_CALL(text_at_size_classes.end_any, TextAtSizeClassesCfg, .text = text,
                                                       .at = at, .size = to, .set = "0123456789. \t\r\n");
    // a centimeter is 7227/254 points, and a coordinate is inside the page, far inside what a long long holds
    const long long cm = ((long long)thousandths_read(at, to) * LAY_PT * 7227LL) / 254000LL;
    const int size = (unit < to) ? latex_length_read(at, to) : (int)((cm * tikz->scale) / 1000LL);
    return minus ? -size : size;
}

// The point in parentheses at `at` read into `point`: the place past it, or `at` where none opens there. It is a
// coordinate, a node, or an anchor of a node, as "a.north east". A coordinate after + or ++ counts from `now`
static unsigned int tikz_point_read(const LayTikz *tikz, unsigned int at, unsigned int to, const LayTikzPoint *now,
                                    LayTikzPoint *point)
{
    const char *const text = s_cli_latex.text;
    *point = (LayTikzPoint){.node = LAY_TIKZ_NODES};
    const unsigned int start = latex_blank_end(at, to);
    const unsigned int open = (unsigned int)EMBED_CALL(text_at_size_classes.end_any, TextAtSizeClassesCfg, .text = text,
                                                       .at = start, .size = to, .set = "+");
    unsigned int name[2];
    const unsigned int past = tikz_name_read(open, to, name);
    if ((past == open) || (name[1] <= name[0]))
    {
        return (past == open) ? at : past;
    }
    const unsigned int bytes = name[1] - name[0];
    const char *const comma = memor.chr(&(MemoriaCfg){.src = text + name[0], .val = ',', .bytes = bytes});
    if (comma != EMBED_NULL)
    {
        // a place inside the text is far inside what a word holds
        const unsigned int split = (unsigned int)(comma - text);
        const int counts = open > start;
        // a coordinate counts up, and the picture counts down
        point->at[0] = tikz_number(tikz, name[0], split) + (counts ? now->at[0] : 0);
        point->at[1] = (counts ? now->at[1] : 0) - tikz_number(tikz, split + 1u, name[1]);
        point->found = 1;
        return past;
    }
    const char *const dot = memor.chr(&(MemoriaCfg){.src = text + name[0], .val = '.', .bytes = bytes});
    const unsigned int name_end = (dot != EMBED_NULL) ? (unsigned int)(dot - text) : name[1];
    const unsigned int node = tikz_node_found(tikz, name[0], name_end);
    if (node == LAY_TIKZ_NODES)
    {
        return past;
    }
    const LayTikzNode *const found = &tikz->node[node];
    point->found = 1;
    point->node = (dot == EMBED_NULL) ? node : LAY_TIKZ_NODES;
    point->at[0] = found->x;
    point->at[1] = found->y;
    // the sides that an anchor names, each with its way across and down
    static const struct
    {
        const char *name;
        int across;
        int down;
    } s_sides[4] = {{"north", 0, -1}, {"south", 0, 1}, {"east", 1, 0}, {"west", -1, 0}};
    for (unsigned int side = 0u; (dot != EMBED_NULL) && (side < 4u); side += 1u)
    {
        if (cellul.find(&(CatenaFinitaCfg){
                .src = dot, .cap = name[1] - name_end, .other = s_sides[side].name, .other_cap = 6u}) != EMBED_NULL)
        {
            point->at[0] += s_sides[side].across * found->half_width;
            point->at[1] += s_sides[side].down * found->half_height;
        }
    }
    return past;
}

// the extent `box` of a picture grown to hold the point at `x` and `y` with `half_width` and `half_height` around it
static void tikz_box_grown(int box[4], int x, int y, int half_width, int half_height)
{
    box[0] = (x - half_width < box[0]) ? x - half_width : box[0];
    box[1] = (y - half_height < box[1]) ? y - half_height : box[1];
    box[2] = (x + half_width > box[2]) ? x + half_width : box[2];
    box[3] = (y + half_height > box[3]) ? y + half_height : box[3];
}

// The tip of an arrow at `to` on the segment from `from`: four points back along the line and a point and a half to
// each side
static void tikz_tip(const int from[2], const int to[2], unsigned int role, int left, long long top, unsigned int line)
{
    const long long run_x = (long long)from[0] - to[0];
    const long long run_y = (long long)from[1] - to[1];
    const long long length = tikz_root((run_x * run_x) + (run_y * run_y));
    if (length <= 0LL)
    {
        return;
    }
    const long long back = 4LL * LAY_PT;
    const long long side = (3LL * LAY_PT) / 2LL;
    // a point of the tip is inside the picture, far inside what a word holds
    const int foot_x = to[0] + (int)((run_x * back) / length);
    const int foot_y = to[1] + (int)((run_y * back) / length);
    const int wing_x = (int)((-run_y * side) / length);
    const int wing_y = (int)((run_x * side) / length);
    const int one_wing[2] = {foot_x + wing_x, foot_y + wing_y};
    const int other_wing[2] = {foot_x - wing_x, foot_y - wing_y};
    tikz_segment(to, one_wing, role, left, top, line);
    tikz_segment(to, other_wing, role, left, top, line);
    tikz_segment(one_wing, other_wing, role, left, top, line);
}

// How a path goes to its next point. It moves there, or it draws a line. A line in two parts goes across then down, or
// down then across. A rectangle takes the point as its other corner
#define LAY_TIKZ_MOVE 0u
#define LAY_TIKZ_LINE 1u
#define LAY_TIKZ_ACROSS 2u
#define LAY_TIKZ_DOWN 3u
#define LAY_TIKZ_RECTANGLE 4u

// The way that the text at `at` gives a path, and the place past it into `past_out`. LAY_TIKZ_MOVE where it gives none
static unsigned int tikz_way_read(unsigned int at, unsigned int to, unsigned int *past_out)
{
    static const struct
    {
        const char *name;
        unsigned int bytes;
        unsigned int way;
    } s_ways[4] = {{"--", 2u, LAY_TIKZ_LINE},
                   {"-|", 2u, LAY_TIKZ_ACROSS},
                   {"|-", 2u, LAY_TIKZ_DOWN},
                   {"rectangle", 9u, LAY_TIKZ_RECTANGLE}};
    for (unsigned int way = 0u; way < 4u; way += 1u)
    {
        if ((at + s_ways[way].bytes <= to) && range_named(at, at + s_ways[way].bytes, s_ways[way].name))
        {
            *past_out = at + s_ways[way].bytes;
            return s_ways[way].way;
        }
    }
    *past_out = at;
    return LAY_TIKZ_MOVE;
}

// A label node of a path set at the point `x` and `y`: its options from `options[0]`, its text from `body[0]`. It draws
// where `drawn`, and the extent `box` grows by it
static void tikz_label_set(const LayTikz *tikz, const unsigned int options[2], const unsigned int body[2], int x, int y,
                           int drawn, int left, long long top, int box[4], unsigned int at)
{
    LayTikzNode label = {0};
    label.look = tikz_look_begun(tikz);
    tikz_look_read(tikz, options[0], options[1], &label.look, 0u);
    tikz_node_measured(&label, body[0], body[1], at);
    tikz_label_placed(&label, x, y);
    if (drawn)
    {
        tikz_node_drawn(&label, left, top, at);
    }
    tikz_box_grown(box, label.x, label.y, label.half_width, label.half_height);
}

// The path from `from` to before `to` with the look `path` walked from point to point. A line between two nodes runs
// from border to border. A node on the way is a label. After a point it stands at that point, and before one it stands
// at the middle of the way there. Where `drawn` the lines go out, and the extent `box` grows by each point
static void tikz_path(const LayTikz *tikz, const LayTikzLook *path, unsigned int from, unsigned int to, int drawn,
                      int left, long long top, int box[4], unsigned int at)
{
    const unsigned int line = line_at(at);
    const int stroked = drawn && path->drawn;
    LayTikzPoint now = {.node = LAY_TIKZ_NODES};
    LayTikzPoint begun = now;
    unsigned int way = LAY_TIKZ_MOVE;
    unsigned int label[4] = {0u, 0u, 0u, 0u};
    int labeled = 0;
    // the first segment and the last one, for the tips of an arrow
    int ends[4][2] = {{0, 0}, {0, 0}, {0, 0}, {0, 0}};
    int segments = 0;
    for (unsigned int place = latex_blank_end(from, to); place < to; place = latex_blank_end(place, to))
    {
        const unsigned int word_end = latex_name_end(place, to);
        if (range_named(place, word_end, "node"))
        {
            unsigned int name[2];
            unsigned int past = option_read(word_end, to, label);
            past = option_read(tikz_name_read(past, to, name), to, (label[1] > label[0]) ? name : label);
            place = arg_read(past, to, label + 2);
            labeled = way != LAY_TIKZ_MOVE;
            if (!labeled && now.found)
            {
                tikz_label_set(tikz, label, label + 2, now.at[0], now.at[1], drawn, left, top, box, at);
            }
            continue;
        }
        unsigned int past = place;
        const unsigned int read = tikz_way_read(place, to, &past);
        if (read != LAY_TIKZ_MOVE)
        {
            way = read;
            place = past;
            continue;
        }
        LayTikzPoint next = begun;
        past = range_named(place, word_end, "cycle") ? word_end : tikz_point_read(tikz, place, to, &now, &next);
        if (past == place)
        {
            return;
        }
        place = past;
        if (next.found)
        {
            tikz_box_grown(box, next.at[0], next.at[1], 0, 0);
        }
        const int joined = now.found && next.found;
        int middle[2] = {(now.at[0] + next.at[0]) / 2, (now.at[1] + next.at[1]) / 2};
        if (joined && (way == LAY_TIKZ_RECTANGLE) && drawn)
        {
            const int x = (now.at[0] < next.at[0]) ? now.at[0] : next.at[0];
            const int y = (now.at[1] < next.at[1]) ? now.at[1] : next.at[1];
            (void)item_put(&(CliPreviewItem){.type = CLI_PREVIEW_ITEM_BOX,
                                             .x = px(left + x),
                                             .y = px(top + y),
                                             .width = px(now.at[0] + next.at[0] - (2 * x)),
                                             .height = px(now.at[1] + next.at[1] - (2 * y)),
                                             .role = path->fill,
                                             .stroke = path->drawn ? path->ink : CLI_PREVIEW_ROLE_NONE,
                                             .line = line});
        }
        if (joined && (way != LAY_TIKZ_RECTANGLE) && (way != LAY_TIKZ_MOVE))
        {
            // the corner of a line in two parts, and for one part the point that it goes to
            const int bent = way != LAY_TIKZ_LINE;
            int corner[2] = {next.at[0], next.at[1]};
            corner[0] = (way == LAY_TIKZ_DOWN) ? now.at[0] : corner[0];
            corner[1] = (way == LAY_TIKZ_ACROSS) ? now.at[1] : corner[1];
            const int *const before = bent ? corner : now.at;
            int start[2] = {now.at[0], now.at[1]};
            int stop[2] = {next.at[0], next.at[1]};
            if (now.node != LAY_TIKZ_NODES)
            {
                tikz_border(&tikz->node[now.node], corner[0], corner[1], start);
            }
            if (next.node != LAY_TIKZ_NODES)
            {
                tikz_border(&tikz->node[next.node], before[0], before[1], stop);
            }
            const int *const turn = bent ? corner : stop;
            const int *const last = bent ? corner : start;
            middle[0] = bent ? corner[0] : (start[0] + stop[0]) / 2;
            middle[1] = bent ? corner[1] : (start[1] + stop[1]) / 2;
            if (stroked)
            {
                tikz_segment(start, turn, path->ink, left, top, line);
            }
            if (stroked && bent)
            {
                tikz_segment(corner, stop, path->ink, left, top, line);
            }
            for (unsigned int axis = 0u; axis < 2u; axis += 1u)
            {
                ends[0][axis] = (segments == 0) ? start[axis] : ends[0][axis];
                ends[1][axis] = (segments == 0) ? turn[axis] : ends[1][axis];
                ends[2][axis] = last[axis];
                ends[3][axis] = stop[axis];
            }
            segments += 1;
        }
        if (joined && labeled)
        {
            tikz_label_set(tikz, label, label + 2, middle[0], middle[1], drawn, left, top, box, at);
        }
        begun = (way == LAY_TIKZ_MOVE) ? next : begun;
        now = next;
        way = LAY_TIKZ_MOVE;
        labeled = 0;
    }
    if (stroked && (segments > 0) && path->arrow)
    {
        tikz_tip(ends[2], ends[3], path->ink, left, top, line);
    }
    if (stroked && (segments > 0) && path->tail)
    {
        tikz_tip(ends[1], ends[0], path->ink, left, top, line);
    }
}

// The statements of a tikzpicture's body from `from` to before `to` read, each up to its semicolon. A \node takes its
// options, its name, its point after "at" and its text. With no point it goes beside the node that its place names. A
// \coordinate is a node with no text and no size. A \draw, a \fill, a \filldraw or a \path is a path.
//
// Where `drawn`, each goes out with the picture's left and top at `left` and `top`. Where not, the call measures and
// places each node. The picture's extent grows into `box`: left, top, right and foot
static void tikz_statements(LayTikz *tikz, unsigned int from, unsigned int to, int drawn, int left, long long top,
                            int box[4], unsigned int at)
{
    const char *const text = s_cli_latex.text;
    unsigned int place = from;
    unsigned int node_count = 0u;
    while (place < to)
    {
        const unsigned int command = (unsigned int)EMBED_CALL(text_at_size_classes.to_any, TextAtSizeClassesCfg,
                                                              .text = text, .at = place, .size = to, .set = "\\");
        if (command >= to)
        {
            return;
        }
        const unsigned int name_end = latex_name_end(command + 1u, to);
        const unsigned int end = (unsigned int)EMBED_CALL(text_at_size_classes.to_any, TextAtSizeClassesCfg,
                                                          .text = text, .at = name_end, .size = to, .set = ";");
        place = (end < to) ? end + 1u : to;
        unsigned int options[2];
        unsigned int past = option_read(name_end, end, options);
        const int pointed = range_named(command + 1u, name_end, "coordinate");
        if ((pointed || range_named(command + 1u, name_end, "node")) && (node_count < LAY_TIKZ_NODES))
        {
            LayTikzNode *const node = &tikz->node[node_count];
            node_count += 1u;
            if (!drawn)
            {
                *node = (LayTikzNode){.look = tikz_look_begun(tikz)};
                tikz_look_read(tikz, options[0], options[1], &node->look, 0u);
                past = tikz_name_read(past, end, node->name);
                const unsigned int word = latex_blank_end(past, end);
                LayTikzPoint point = {.node = LAY_TIKZ_NODES};
                if (range_named(word, latex_name_end(word, end), "at"))
                {
                    const LayTikzPoint origin = {.node = LAY_TIKZ_NODES};
                    past = tikz_point_read(tikz, word + 2u, end, &origin, &point);
                }
                if (!pointed)
                {
                    unsigned int body[2];
                    (void)arg_read(past, end, body);
                    tikz_node_measured(node, body[0], body[1], at);
                }
                const unsigned int beside = tikz_node_found(tikz, node->look.of[0], node->look.of[1]);
                if (point.found)
                {
                    tikz_label_placed(node, point.at[0], point.at[1]);
                }
                else if ((beside != LAY_TIKZ_NODES) && (node->look.place != LAY_TIKZ_HERE))
                {
                    tikz_node_placed(node, &tikz->node[beside]);
                }
                tikz->nodes = node_count;
            }
            else if (!pointed)
            {
                tikz_node_drawn(node, left, top, at);
            }
            tikz_box_grown(box, node->x, node->y, node->half_width, node->half_height);
            continue;
        }
        const int filled = range_named(command + 1u, name_end, "fill");
        const int both = range_named(command + 1u, name_end, "filldraw");
        const int lined = range_named(command + 1u, name_end, "draw");
        if (!filled && !both && !lined && !range_named(command + 1u, name_end, "path"))
        {
            continue;
        }
        LayTikzLook path = tikz_look_begun(tikz);
        path.drawn = lined || both;
        path.fill = CLI_PREVIEW_ROLE_NONE;
        tikz_look_read(tikz, options[0], options[1], &path, 0u);
        // a fill with no color of its own takes the color of the path
        path.fill = ((filled || both) && (path.fill == CLI_PREVIEW_ROLE_NONE)) ? path.ink : path.fill;
        tikz_path(tikz, &path, past, end, drawn, left, top, box, at);
    }
}

// A tikzpicture set as a box in the vertical list. Its options run from `options_from` to before `options_to`, and its
// body from `from` to before `to`. The first walk places its nodes and finds its extent. The second draws them, the
// box centered where the scope centers and flush left where not
static void tikz_set(unsigned int options_from, unsigned int options_to, unsigned int from, unsigned int to,
                     unsigned int at)
{
    para_end();
    if (s_lay.quiet)
    {
        return;
    }
    static LayTikz s_tikz;
    s_tikz = (LayTikz){.down = 10 * LAY_PT, .across = 10 * LAY_PT, .scale = 1000};
    tikz_options_read(&s_tikz, options_from, options_to);
    // an extent with its sides past each other holds no point yet
    int box[4] = {LAY_TIKZ_FAR, LAY_TIKZ_FAR, -LAY_TIKZ_FAR, -LAY_TIKZ_FAR};
    tikz_statements(&s_tikz, from, to, 0, 0, 0, box, at);
    if (box[2] < box[0])
    {
        text_goes_on();
        return;
    }
    const int width = box[2] - box[0];
    const long long baseline = vertical_box(box[3] - box[1], 0);
    const int left = s_lay.scope.left + ((s_lay.scope.align == LAY_CENTER) ? (s_lay.scope.width - width) / 2 : 0);
    int drawn_box[4] = {0, 0, 0, 0};
    tikz_statements(&s_tikz, from, to, 1, left - box[0], baseline - box[3], drawn_box, at);
    text_goes_on();
}

// the accent `accent` set over the character or group at `at`: the place past it
static unsigned int accent_set(unsigned int accent, unsigned int at, unsigned int to)
{
    unsigned int range[2];
    const unsigned int past = arg_read(at, to, range);
    const LayWord *const word = word_open(at);
    if ((word == EMBED_NULL) || s_lay.quiet)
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
        after->count = s_cli_latex.placed_count - after->first;
        const int top = ((metric != EMBED_NULL) ? metric->top : 700) * (int)size + lift;
        after->height = (top > after->height) ? top : after->height;
    }
    return past;
}

// the references `keys` from `from` to before `to`, split at commas. Each goes as its number between brackets, with the
// note from `note_from` to before `note_to` after them
static void cite_set(unsigned int from, unsigned int to, unsigned int note_from, unsigned int note_to, unsigned int at)
{
    const char *const text = s_cli_latex.text;
    text_char('[', at);
    unsigned int key = from;
    int first = 1;
    while (key < to)
    {
        const unsigned int start = (unsigned int)EMBED_CALL(text_at_size_classes.end_any, TextAtSizeClassesCfg,
                                                            .text = text, .at = key, .size = to, .set = " \t\n");
        const unsigned int end = (unsigned int)EMBED_CALL(text_at_size_classes.to_any, TextAtSizeClassesCfg,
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
            const char *const shown = (value != EMBED_NULL) ? value : "?";
            // each key links to its entry, and the brackets and commas stand outside the links
            const unsigned int role = s_lay.scope.font.role;
            s_lay.scope.font.role = link_role_of(s_lay.cite_role);
            text_string(shown, (unsigned int)cellul.len(&(CatenaFinitaCfg){.src = shown, .cap = LATEX_NUMBER}), at);
            s_lay.scope.font.role = role;
        }
        key = (unsigned int)EMBED_CALL(text_at_size_classes.to_any, TextAtSizeClassesCfg, .text = text, .at = end,
                                       .size = to, .set = ",");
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
    const LayWord *const word = word_open(at);
    const int left = (word != EMBED_NULL) ? word->width : 0;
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
        after->count = s_cli_latex.placed_count - after->first;
        after->depth = (200 * size > after->depth) ? 200 * size : after->depth;
    }
}

// The words of the paragraph from the word `first` on joined into it. The glue between two of them keeps its natural
// width, as it does inside a box
static void words_joined(unsigned int first)
{
    LayWord *const word = &s_words[first];
    for (unsigned int at = first + 1u; at < s_lay.words; at += 1u)
    {
        const LayWord *const next = &s_words[at];
        const int left = word->width + s_words[at - 1u].glue;
        for (unsigned int glyph = next->first; glyph < next->first + next->count; glyph += 1u)
        {
            s_cli_latex.placed[glyph].x += left;
        }
        word->width = left + next->width;
        word->height = (next->height > word->height) ? next->height : word->height;
        word->depth = (next->depth > word->depth) ? next->depth : word->depth;
    }
    word->count = s_cli_latex.placed_count - word->first;
    s_lay.words = first + 1u;
    s_lay.word_open = 1;
}

// The text from `from` to before `to` set as one box in the line, on the ground of the role `ground` and in a frame of
// the role `frame`. Each is CLI_PREVIEW_ROLE_NONE where the box has none. \fboxsep is the room around the text, and
// \fboxrule the thickness of the frame. A text with an environment in it sets with no frame, as its blocks are not in
// a line
static void framed_set(unsigned int from, unsigned int to, unsigned int frame, unsigned int ground, unsigned int at)
{
    const char *const block = cellul.find(
        &(CatenaFinitaCfg){.src = s_cli_latex.text + from, .cap = to - from, .other = "\\begin", .other_cap = 6u});
    LayWord *const word = (s_lay.quiet || (block != EMBED_NULL)) ? EMBED_NULL : word_open(at);
    if (word == EMBED_NULL)
    {
        kept_set(from, to, 0, at);
        return;
    }
    const unsigned int first = s_lay.words - 1u;
    const int rule = (frame != CLI_PREVIEW_ROLE_NONE) ? lay_len(LEN_FBOXRULE) : 0;
    const int room = lay_len(LEN_FBOXSEP) + rule;
    const int left = word->width;
    const int height_before = word->height;
    const int depth_before = word->depth;
    // the ground goes before the text, thus the text draws over it. Its size comes after the text
    const unsigned int under = s_cli_latex.placed_count;
    if ((ground != CLI_PREVIEW_ROLE_NONE) && !latex_placed_put(&(LatexPlaced){.x = left, .role = ground}))
    {
        return;
    }
    word->width = left + room;
    word->height = 0;
    word->depth = 0;
    kept_set(from, to, 0, at);
    words_joined(first);
    const int width = word->width + room - left;
    const int height = word->height + room;
    const int depth = word->depth + room;
    if (ground != CLI_PREVIEW_ROLE_NONE)
    {
        s_cli_latex.placed[under].y = -depth;
        s_cli_latex.placed[under].width = width;
        s_cli_latex.placed[under].height = height + depth;
    }
    if (rule > 0)
    {
        // the top, the foot, the left and the right of the frame
        const LatexPlaced sides[4] = {
            {.x = left, .y = height - rule, .width = width, .height = rule, .role = frame},
            {.x = left, .y = -depth, .width = width, .height = rule, .role = frame},
            {.x = left, .y = -depth, .width = rule, .height = height + depth, .role = frame},
            {.x = left + width - rule, .y = -depth, .width = rule, .height = height + depth, .role = frame}};
        for (unsigned int side = 0u; side < 4u; side += 1u)
        {
            (void)latex_placed_put(&sides[side]);
        }
    }
    word->count = s_cli_latex.placed_count - word->first;
    word->width = left + width;
    word->height = (height > height_before) ? height : height_before;
    word->depth = (depth > depth_before) ? depth : depth_before;
    s_lay.sf = 1000;
}

// a rule `width` wide and `height` high put at the end of the open word, its foot `raise` above the baseline
static void rule_put(int raise, int width, int height, unsigned int at)
{
    if (s_lay.quiet)
    {
        return;
    }
    LayWord *const word = word_open(at);
    if ((word == EMBED_NULL) ||
        !latex_placed_put(&(LatexPlaced){
            .code = 0u, .x = word->width, .y = raise, .width = width, .height = height, .role = s_lay.scope.font.role}))
    {
        return;
    }
    word->count = s_cli_latex.placed_count - word->first;
    word->width += width;
    word->height = (raise + height > word->height) ? raise + height : word->height;
    word->depth = (-raise > word->depth) ? -raise : word->depth;
}

// the logo `which` of TeX, LaTeX or LaTeX2e, its letters lowered and raised as the logos set them
static void logo_set(int which, unsigned int at)
{
    if (s_lay.quiet || (word_open(at) == EMBED_NULL))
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
    const char *const text = s_cli_latex.text;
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
            vskip(latex_length_read(range[0], range[1]));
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
        const unsigned int end = (closed != EMBED_NULL) ? (unsigned int)(closed - text) : to;
        inline_math(past, end, at);
        return (end < to) ? end + 2u : to;
    }
    case '[': {
        const char *const closed =
            cellul.find(&(CatenaFinitaCfg){.src = text + past, .cap = to - past, .other = "\\]", .other_cap = 2u});
        const unsigned int end = (closed != EMBED_NULL) ? (unsigned int)(closed - text) : to;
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
    switch (s_cli_latex.text[from])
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
    const char *const text = s_cli_latex.text;
    unsigned int name[2];
    const unsigned int after_name = arg_read(latex_name_end(at + 1u, to), to, name);
    unsigned int end = to;
    const unsigned int past = env_end(name[0], name[1], after_name, to, &end);
    const unsigned int found = named_in(s_environments, s_environment_count, EMBED_SIZEOF(s_environments[0]), 1,
                                        text + name[0], name[1] - name[0]);
    if (found == s_environment_count)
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
        // The heading is a center environment at \small that takes back half an em under it. The text is a quotation
        static const int s_parsep[3] = {0, LAY_PT, 0};
        para_end();
        const int margin = list_margin_now();
        s_lay.scope.font.size = s_sizes[3];
        const int size = (int)s_sizes[3];
        list_closed(1);
        s_lay.scope.align = LAY_CENTER;
        s_lay.scope.font.bold = 1u;
        s_lay.no_indent = 1;
        para_open(at);
        s_lay.para_heading = 1;
        text_string("Abstract", 8u, at);
        para_end();
        s_lay.scope.font.bold = 0u;
        s_lay.scope.align = LAY_JUSTIFY;
        list_closed(1);
        list_opened(1, s_parsep);
        vskip(-size * 500);
        s_lay.scope.left += margin;
        s_lay.scope.width -= 2 * margin;
        length_set(LEN_PARINDENT, size * 1500);
        s_lay.no_indent = 0;
        walk(after_name, end, depth + 1u);
        para_end();
        list_closed(1);
        text_goes_on();
        break;
    }
    case E_LIST:
        list_set(environment->value, after_name, end, 0);
        break;
    case E_QUOTE: {
        // a quotation indents each paragraph, and its \parsep is 0pt plus 1pt
        static const int s_parsep[3] = {0, LAY_PT, 0};
        const int indents = environment->value != 0u;
        const int vertical = !s_lay.para_open && !s_lay.continued;
        const int indent = lay_len(LEN_PARINDENT);
        const int margin = list_margin_now();
        para_end();
        list_opened(vertical, indents ? s_parsep : EMBED_NULL);
        s_lay.scope.left += margin;
        s_lay.scope.width -= 2 * margin;
        length_set(LEN_PARINDENT, indents ? indent : 0);
        s_lay.no_indent = !indents;
        walk(after_name, end, depth + 1u);
        para_end();
        list_closed(vertical);
        text_goes_on();
        break;
    }
    case E_ALIGN: {
        const int vertical = !s_lay.para_open && !s_lay.continued;
        para_end();
        list_closed(vertical);
        s_lay.scope.align = environment->value;
        s_lay.scope.ragged_skip = 0;
        length_set(LEN_PARINDENT, 0);
        s_lay.no_indent = 1;
        walk(after_name, end, depth + 1u);
        para_end();
        list_closed(vertical);
        text_goes_on();
        break;
    }
    case E_VERBATIM: {
        s_lay.scope.font.family = LAY_MONO;
        unsigned int body = after_name;
        if (environment->value == 1u)
        {
            unsigned int skipped[2];
            body = arg_read(option_read(body, end, skipped), end, skipped);
        }
        // the environment of fancyvrb takes its size and its breaks from its options, over those of \fvset
        const int fancy = environment->value == 2u;
        unsigned int options[2] = {0u, 0u};
        body = (fancy || (text[name[0]] == 'l')) ? option_read(body, end, options) : body;
        if (fancy)
        {
            fancy_read(options[0], options[1]);
        }
        if (fancy && (s_lay.scope.fancy_size != 0u))
        {
            size_put(s_lay.scope.fancy_size - 1u);
        }
        verbatim_set(body, end, at, fancy && s_lay.scope.fancy_breaks);
        break;
    }
    case E_MINIPAGE: {
        // A minipage sets its text at its width with no indent. A centered scope centers it, and any other puts it at
        // the left. Its options of place and height pass
        unsigned int skipped[2];
        unsigned int body = option_read(option_read(option_read(after_name, end, skipped), end, skipped), end, skipped);
        unsigned int width[2];
        body = arg_read(body, end, width);
        const int wide = latex_length_read(width[0], width[1]);
        para_end();
        if ((wide > 0) && (wide < s_lay.scope.width))
        {
            s_lay.scope.left += (s_lay.scope.align == LAY_CENTER) ? (s_lay.scope.width - wide) / 2 : 0;
            s_lay.scope.width = wide;
        }
        length_set(LEN_PARINDENT, 0);
        length_set(LEN_PARSKIP, 0);
        sloppy_set();
        s_lay.no_indent = 1;
        walk(body, end, depth + 1u);
        para_end();
        break;
    }
    case E_TIKZ: {
        unsigned int options[2];
        const unsigned int body = option_read(after_name, end, options);
        tikz_set(options[0], options[1], body, end, at);
        break;
    }
    case E_TITLEPAGE:
        // a title page is a page of its own in the empty style
        page_cleared(0);
        s_lay.this_page_style = LAY_STYLE_EMPTY;
        walk(after_name, end, depth + 1u);
        page_cleared(0);
        break;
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
        tabular_set(spec[0], spec[1], body, end, at, environment->other != 0);
        break;
    }
    case E_FLOAT: {
        unsigned int placement[2];
        const unsigned int body = option_read(after_name, end, placement);
        // A float inside a paragraph leaves the paragraph open, and the float waits for the paragraph's end. Past
        // LAY_PARA_FLOATS of them, a float ends the paragraph
        if (s_lay.para_open && (s_lay.words != 0u) && !s_lay.capturing && (s_lay.para_floats < LAY_PARA_FLOATS))
        {
            s_lay.para_float[s_lay.para_floats] = (LayParaFloat){.kind = environment->value + 1u,
                                                                 .option = {placement[0], placement[1]},
                                                                 .body = body,
                                                                 .end = end,
                                                                 .depth = depth};
            s_lay.para_floats += 1u;
            break;
        }
        para_end();
        float_set(environment->value + 1u, placement, body, end, depth);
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
        vspace_added((lay_len(LEN_TOPSEP) / 2));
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
        topsep_put();
        text_goes_on();
        break;
    }
    case E_BIBLIOGRAPHY: {
        unsigned int widest[2];
        const unsigned int body = arg_read(after_name, end, widest);
        // a book's bibliography is a chapter with no number, in the contents where the class puts it there
        if (s_lay.book)
        {
            const LayTitle title = {.literal = "Bibliography"};
            chapter_set(0, s_lay.bibliography_listed, 1, &title, at);
        }
        else
        {
            const LayTitle title = {.literal = "References"};
            heading_set(1u, 0, &title, at);
        }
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

// ---- captions ----

// A value of a key, as a name gives it. A table of them keeps the order of the names, for named_found
typedef struct
{
    const char *name;
    unsigned int value;
} LayNamedValue;

// A change of the font, as a name of the caption package's font keys gives it
typedef struct
{
    const char *name;
    LayFontChange change;
} LayNamedFont;

// The names that the caption package's font, labelfont and textfont take, sorted by name. A size is its place in the
// class's sizes
static const LayNamedFont s_caption_fonts[] = {
    {"Huge", {9u, LAY_KEEP, LAY_KEEP, LAY_KEEP}},
    {"LARGE", {7u, LAY_KEEP, LAY_KEEP, LAY_KEEP}},
    {"Large", {6u, LAY_KEEP, LAY_KEEP, LAY_KEEP}},
    {"bf", {LAY_KEEP, LAY_KEEP, 1u, LAY_KEEP}},
    {"footnotesize", {2u, LAY_KEEP, LAY_KEEP, LAY_KEEP}},
    {"huge", {8u, LAY_KEEP, LAY_KEEP, LAY_KEEP}},
    {"it", {LAY_KEEP, LAY_KEEP, LAY_KEEP, LAY_ITALIC}},
    {"large", {5u, LAY_KEEP, LAY_KEEP, LAY_KEEP}},
    {"md", {LAY_KEEP, LAY_KEEP, 0u, LAY_KEEP}},
    {"normalfont", {LAY_KEEP, LAY_ROMAN, 0u, LAY_UPRIGHT}},
    {"normalsize", {LAY_NORMAL, LAY_KEEP, LAY_KEEP, LAY_KEEP}},
    {"rm", {LAY_KEEP, LAY_ROMAN, LAY_KEEP, LAY_KEEP}},
    {"sc", {LAY_KEEP, LAY_KEEP, LAY_KEEP, LAY_CAPS}},
    {"scriptsize", {1u, LAY_KEEP, LAY_KEEP, LAY_KEEP}},
    {"sf", {LAY_KEEP, LAY_SANS, LAY_KEEP, LAY_KEEP}},
    {"sl", {LAY_KEEP, LAY_KEEP, LAY_KEEP, LAY_ITALIC}},
    {"small", {3u, LAY_KEEP, LAY_KEEP, LAY_KEEP}},
    {"tiny", {0u, LAY_KEEP, LAY_KEEP, LAY_KEEP}},
    {"tt", {LAY_KEEP, LAY_MONO, LAY_KEEP, LAY_KEEP}},
    {"up", {LAY_KEEP, LAY_KEEP, LAY_KEEP, LAY_UPRIGHT}},
};
#define LAY_CAPTION_FONTS (EMBED_SIZEOF(s_caption_fonts) / EMBED_SIZEOF(s_caption_fonts[0]))

// the forms of the caption package's format key. The default form is the class's
static const LayNamedValue s_caption_formats[] = {{"default", LAY_KEEP}, {"hang", 1u}, {"plain", 0u}};
// the separators of the caption package's labelsep key
static const LayNamedValue s_caption_seps[] = {
    {"colon", LAY_SEP_COLON},   {"endash", LAY_SEP_ENDASH}, {"newline", LAY_SEP_NEWLINE}, {"none", LAY_SEP_NONE},
    {"period", LAY_SEP_PERIOD}, {"quad", LAY_SEP_QUAD},     {"space", LAY_SEP_SPACE}};
// the labels of the caption package's labelformat key
static const LayNamedValue s_caption_labels[] = {{"brace", LAY_LABEL_BRACE},
                                                 {"empty", LAY_LABEL_EMPTY},
                                                 {"nonumber", LAY_LABEL_NONUMBER},
                                                 {"parens", LAY_LABEL_PARENS},
                                                 {"simple", LAY_LABEL_SIMPLE}};
// the justifications of the caption package's justification key
static const LayNamedValue s_caption_justifications[] = {
    {"Centering", LAY_CENTER},  {"RaggedLeft", LAY_RIGHT}, {"RaggedRight", LAY_LEFT}, {"centering", LAY_CENTER},
    {"justified", LAY_JUSTIFY}, {"raggedleft", LAY_RIGHT}, {"raggedright", LAY_LEFT}};
// the places of the caption package's position key
static const LayNamedValue s_caption_positions[] = {{"above", LAY_CAPTION_TOP},
                                                    {"auto", LAY_CAPTION_AUTO},
                                                    {"below", LAY_CAPTION_BOTTOM},
                                                    {"bottom", LAY_CAPTION_BOTTOM},
                                                    {"top", LAY_CAPTION_TOP}};

// the value that the name from `from` to before `to` has in `rows`, a table of `count` rows. The return is `kept`
// where the table has no such name
static unsigned int named_value(const LayNamedValue *rows, unsigned int count, unsigned int from, unsigned int to,
                                unsigned int kept)
{
    const unsigned int found = named_found(rows, count, EMBED_SIZEOF(rows[0]), from, to);
    return (found == count) ? kept : rows[found].value;
}

// One factor of a pair, from `from` to before `to`: a number of thousandths. It is 0 where the pair gives none
static short factor_read(unsigned int from, unsigned int to)
{
    unsigned long long end = from;
    const unsigned int start = latex_blank_end(from, to);
    const unsigned long long value = (start < to)
                                         ? EMBED_CALL(text_at_size.number, TextAtSizeCfg, .text = s_cli_latex.text,
                                                      .at = start, .size = to, .end = &end)
                                         : 0ULL;
    // a glyph hangs by its whole width at most
    return (short)((value < 1000ULL) ? value : 1000ULL);
}

// The rows of \SetProtrusion from `at` to before `to`. Each gives a character, then the parts of its width that
// hang to the left and to the right. A backslash or a pair of braces can hold the character
static void protrusion_read(unsigned int at, unsigned int to)
{
    const char *const text = s_cli_latex.text;
    while (at < to)
    {
        unsigned int key[2];
        unsigned int value[2];
        at = option_next(at, to, key, value);
        key[0] += ((key[0] + 1u < key[1]) && ((text[key[0]] == '{') || (text[key[0]] == '\\'))) ? 1u : 0u;
        if ((key[0] >= key[1]) || (value[0] >= value[1]))
        {
            continue;
        }
        unsigned long long bytes = 1ULL;
        const unsigned int code =
            EMBED_CALL(utf8_at.character, Utf8AtCfg, .text = text, .at = key[0], .size = key[1], .length = &bytes);
        const unsigned int comma = (unsigned int)EMBED_CALL(text_at_size_classes.to_any, TextAtSizeClassesCfg,
                                                            .text = text, .at = value[0], .size = value[1], .set = ",");
        if ((code < LAY_HANG_CODES) && (comma < value[1]))
        {
            s_lay.hang[code][LAY_HANG_LEFT] = factor_read(value[0], comma);
            s_lay.hang[code][LAY_HANG_RIGHT] = factor_read(comma + 1u, value[1]);
        }
    }
}

// The options of microtype from `at` to before `to`. The keys protrusion and activate say whether the lines hang
static void microtype_read(unsigned int at, unsigned int to)
{
    while (at < to)
    {
        unsigned int key[2];
        unsigned int value[2];
        at = option_next(at, to, key, value);
        if (range_named(key[0], key[1], "protrusion") || range_named(key[0], key[1], "activate"))
        {
            s_lay.hangs = !range_named(value[0], value[1], "false");
        }
    }
}

// the size at place `place` of the class's sizes, and the class's baselineskip for it
static void size_put(unsigned int place)
{
    LayFont *const font = &s_lay.scope.font;
    font->size = s_sizes[place];
    s_lay.scope.len[LEN_BASELINESKIP] = (int)s_skips[place] * LATEX_MILLI;
    s_lay.scope.baseline_size = font->size;
}

// the font of the scope changed by each part of `change` that is not LAY_KEEP
static void font_changed(const LayFontChange *change)
{
    if (change->size != LAY_KEEP)
    {
        size_put(change->size);
    }
    LayFont *const font = &s_lay.scope.font;
    font->family = (change->family != LAY_KEEP) ? change->family : font->family;
    font->bold = (change->bold != LAY_KEEP) ? change->bold : font->bold;
    font->shape = (change->shape != LAY_KEEP) ? change->shape : font->shape;
}

// The names of fonts from `from` to before `to`, a list split at commas, added to `change`. A name that the caption
// package does not know changes nothing
static void caption_font_read(unsigned int from, unsigned int to, LayFontChange *change)
{
    for (unsigned int walk_at = from; walk_at < to;)
    {
        unsigned int key[2];
        unsigned int value[2];
        walk_at = option_next(walk_at, to, key, value);
        const unsigned int found =
            named_found(s_caption_fonts, LAY_CAPTION_FONTS, EMBED_SIZEOF(s_caption_fonts[0]), key[0], key[1]);
        if (found == LAY_CAPTION_FONTS)
        {
            continue;
        }
        const LayFontChange *const given = &s_caption_fonts[found].change;
        change->size = (given->size != LAY_KEEP) ? given->size : change->size;
        change->family = (given->family != LAY_KEEP) ? given->family : change->family;
        change->bold = (given->bold != LAY_KEEP) ? given->bold : change->bold;
        change->shape = (given->shape != LAY_KEEP) ? given->shape : change->shape;
    }
}

// The caption package's keys from `from` to before `to` given to the styles of the kinds from `first` to `last`. A font
// key sets its font anew, and the same key with a plus adds to it
static void caption_read(unsigned int from, unsigned int to, unsigned int first, unsigned int last)
{
    static const LayFontChange s_font_kept = {LAY_KEEP, LAY_KEEP, LAY_KEEP, LAY_KEEP};
    for (unsigned int walk_at = from; walk_at < to;)
    {
        unsigned int key[2];
        unsigned int value[2];
        walk_at = option_next(walk_at, to, key, value);
        const int added = (key[1] > key[0]) && (s_cli_latex.text[key[1] - 1u] == '+');
        const unsigned int key_end = added ? key[1] - 1u : key[1];
        for (unsigned int kind = first; kind <= last; kind += 1u)
        {
            LayCaption *const style = &s_lay.caption[kind];
            LayFontChange *const font =
                range_named(key[0], key_end, "font")
                    ? &style->font
                    : (range_named(key[0], key_end, "labelfont")
                           ? &style->label_font
                           : (range_named(key[0], key_end, "textfont") ? &style->text_font : EMBED_NULL));
            if (font != EMBED_NULL)
            {
                *font = added ? *font : s_font_kept;
                caption_font_read(value[0], value[1], font);
            }
            else if (range_named(key[0], key_end, "format"))
            {
                style->format = named_value(s_caption_formats, 3u, value[0], value[1], style->format);
            }
            else if (range_named(key[0], key_end, "labelformat"))
            {
                style->label_format = named_value(s_caption_labels, 5u, value[0], value[1], style->label_format);
            }
            else if (range_named(key[0], key_end, "labelsep"))
            {
                style->sep = named_value(s_caption_seps, 7u, value[0], value[1], style->sep);
            }
            else if (range_named(key[0], key_end, "justification"))
            {
                style->justification =
                    named_value(s_caption_justifications, 7u, value[0], value[1], style->justification);
            }
            else if (range_named(key[0], key_end, "position"))
            {
                style->position = named_value(s_caption_positions, 5u, value[0], value[1], style->position);
            }
            else if (range_named(key[0], key_end, "singlelinecheck"))
            {
                style->single_check = !range_named(value[0], value[1], "false") &&
                                      !range_named(value[0], value[1], "off") && !range_named(value[0], value[1], "no");
            }
            else if (range_named(key[0], key_end, "skip"))
            {
                style->skip = latex_length_read(value[0], value[1]);
            }
        }
    }
}

// the styles of the captions as the class gives them, before a package or \captionsetup changes them
static void captions_cleared(void)
{
    static const LayCaption s_class_caption = {.font = {LAY_KEEP, LAY_KEEP, LAY_KEEP, LAY_KEEP},
                                               .label_font = {LAY_KEEP, LAY_KEEP, LAY_KEEP, LAY_KEEP},
                                               .text_font = {LAY_KEEP, LAY_KEEP, LAY_KEEP, LAY_KEEP},
                                               .format = LAY_KEEP,
                                               .label_format = LAY_LABEL_SIMPLE,
                                               .sep = LAY_SEP_COLON,
                                               .justification = LAY_JUSTIFY,
                                               .single_check = 1,
                                               .skip = -1,
                                               .position = LAY_CAPTION_AUTO};
    for (unsigned int kind = 0u; kind < 3u; kind += 1u)
    {
        s_lay.caption[kind] = s_class_caption;
    }
}

// The name of a float of kind `kind` written. It is \figurename or \tablename where the text defines it as plain words.
// Else it is the name that LaTeX gives
static void caption_name_put(unsigned int kind, unsigned int at)
{
    const int table = kind == 2u;
    unsigned int length = 0u;
    const char *const body = latex_macro_body(table ? "tablename" : "figurename", table ? 9u : 10u, &length);
    const int plain = (body != EMBED_NULL) && (length != 0u) &&
                      (cellul.chr(&(CatenaFinitaCfg){.src = body, .cap = length, .byte = '\\'}) == EMBED_NULL);
    if (plain)
    {
        text_string(body, length, at);
        return;
    }
    text_string(table ? "Table" : "Figure", table ? 5u : 6u, at);
}

// The label of a caption of kind `kind` and the text between it and the caption's text, in the style `style`. A
// caption that hangs keeps the label and the space after it as one box, as a space that does not stretch
static void caption_label_put(unsigned int kind, const LayCaption *style, int hang, unsigned int at)
{
    unsigned int *const counter = (kind == 2u) ? &s_lay.table : &s_lay.figure;
    *counter += 1u;
    char number[LATEX_NUMBER];
    counted_written(*counter, number);
    number_set(number);
    if (style->label_format == LAY_LABEL_EMPTY)
    {
        return;
    }
    const unsigned int number_length = (unsigned int)cellul.len(&(CatenaFinitaCfg){.src = number, .cap = LATEX_NUMBER});
    if (style->label_format != LAY_LABEL_BRACE)
    {
        caption_name_put(kind, at);
    }
    if ((style->label_format != LAY_LABEL_NONUMBER) && (style->label_format != LAY_LABEL_BRACE))
    {
        glue_put(em(LAY_SPACE), 0, 0, 0, 1, at);
    }
    if (style->label_format == LAY_LABEL_PARENS)
    {
        text_char('(', at);
    }
    if (style->label_format != LAY_LABEL_NONUMBER)
    {
        text_string(number, number_length, at);
    }
    if ((style->label_format == LAY_LABEL_PARENS) || (style->label_format == LAY_LABEL_BRACE))
    {
        text_char(')', at);
    }
    const unsigned int sep = style->sep;
    if ((sep == LAY_SEP_COLON) || (sep == LAY_SEP_PERIOD))
    {
        text_char((sep == LAY_SEP_COLON) ? ':' : '.', at);
    }
    s_lay.sf = 1000;
    if (sep == LAY_SEP_ENDASH)
    {
        text_space(at);
        text_char(0x2013u, at);
    }
    if (sep == LAY_SEP_QUAD)
    {
        glue_put(em(1000), 0, 0, 0, 1, at);
    }
    else if (sep == LAY_SEP_NEWLINE)
    {
        line_break(at);
    }
    else if ((sep != LAY_SEP_NONE) && (s_lay.words != 0u))
    {
        text_space(at);
        // a space in the box of a label that hangs does not stretch, shrink or break
        LayWord *const word = &s_words[s_lay.words - 1u];
        word->stretch = hang ? 0 : word->stretch;
        word->shrink = hang ? 0 : word->shrink;
        word->keep = word->keep || hang;
    }
}

// The caption of a float of kind `kind`, with the text from `from` to before `to`, set in the style of its kind.
// `where` is LAY_CAPTION_AUTO for \caption, LAY_CAPTION_TOP for \captionabove and LAY_CAPTION_BOTTOM for \captionbelow.
// A caption above its body takes \belowcaptionskip above it and its skip below it, and a caption below takes them the
// other way. The standard classes put each caption below. A starred caption has no label
static void caption_put(unsigned int kind, unsigned int where, int starred, const unsigned int range[2],
                        unsigned int at, unsigned int depth)
{
    const LayCaption *const style = &s_lay.caption[(kind == 2u) ? 2u : 1u];
    // KOMA-Script hangs a caption's lines under its text, and the standard classes do not
    const int hang = (style->format == LAY_KEEP) ? s_lay.koma : (style->format == 1u);
    unsigned int position =
        (where != LAY_CAPTION_AUTO) ? where : (s_lay.caption_package ? style->position : LAY_CAPTION_BOTTOM);
    position = (position == LAY_CAPTION_AUTO) ? (s_lay.float_empty ? LAY_CAPTION_TOP : LAY_CAPTION_BOTTOM) : position;
    const int skip = (style->skip >= 0) ? style->skip : lay_len(LEN_ABOVECAPTIONSKIP);
    const int below = lay_len(LEN_BELOWCAPTIONSKIP);
    para_end();
    vskip((position == LAY_CAPTION_TOP) ? below : skip);
    const LayScope saved = scope_saved();
    font_changed(&style->font);
    const LayFont font = s_lay.scope.font;
    s_lay.no_indent = 1;
    para_open(at);
    s_lay.para_caption = 1;
    // the caption package and KOMA-Script set a caption in a box
    s_lay.para_boxed = s_lay.caption_package || s_lay.koma;
    s_lay.caption_align = style->justification;
    s_lay.caption_single = style->single_check;
    if (!starred)
    {
        font_changed(&style->label_font);
        caption_label_put(kind, style, hang, at);
        s_lay.scope.font = font;
    }
    if (hang && (style->sep != LAY_SEP_NEWLINE))
    {
        int width = 0;
        for (unsigned int word = 0u; word < s_lay.words; word += 1u)
        {
            width += s_words[word].width + s_words[word].glue;
        }
        s_lay.para_hang = width;
    }
    font_changed(&style->text_font);
    walk(range[0], range[1], depth + 1u);
    para_end();
    scope_restored(&saved);
    vskip((position == LAY_CAPTION_TOP) ? skip : below);
}

// the command whose backslash is at `at` set: the place past it and its arguments
static unsigned int command_read(unsigned int at, unsigned int to, unsigned int depth)
{
    const char *const text = s_cli_latex.text;
    if (at + 1u >= to)
    {
        return to;
    }
    const unsigned int name = at + 1u;
    const unsigned int name_end = latex_name_end(name, to);
    // a control symbol is one byte that no name of letters follows, as \@ before a period
    if ((name_end == name + 1u) && !ascii.in(&(AsciiCfg){.type = MMGR_ASCII_ALPHA, .byte = (embed_u8)text[name]}))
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
    const unsigned int found = command_found(name, name_end);
    const unsigned int length = (found == s_command_count) ? length_named(name, name_end) : LAY_LENGTHS;
    if (length < LAY_LENGTHS)
    {
        return length_assigned(length, name_end, to);
    }
    if (found == s_command_count)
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
        if (!command->other)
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
        // a size's place is below ten
        size_put((unsigned int)command->value);
        return after;
    case T_SECTION: {
        unsigned int short_title[2];
        const unsigned int past = arg_read(option_read(args_at, to, short_title), to, range);
        const LayTitle title = {range[0], range[1], EMBED_NULL, short_title[0], short_title[1]};
        heading_set((unsigned int)command->value, !starred, &title, at);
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
        if (!run_in_held())
        {
            paragraph_ended();
        }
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
    case T_HSKIP: {
        // \allowbreak is a penalty, and no glue
        const int glued = (s_lay.words != 0u) && !s_lay.word_open && s_words[s_lay.words - 1u].glued;
        glue_put(command->value * (int)font->size, 0, 0, 0, 0, at);
        if ((command->other != 0) && !glued && (s_lay.words != 0u))
        {
            s_words[s_lay.words - 1u].bare = 1;
        }
        return after;
    }
    case T_TODAY:
        today_put(at);
        return after;
    case T_LISTLEVEL: {
        // the depth of a list, then the assignments that a list at that depth makes
        unsigned int level_end = 0u;
        const unsigned int body = arg_read(args_at, to, range);
        const unsigned int level = number_read(range[0], range[1], &level_end);
        const unsigned int past = arg_read(body, to, range);
        list_level_read(level, range[0], range[1]);
        return past;
    }
    case T_HYPHENATION: {
        const unsigned int past = arg_read(args_at, to, range);
        latex_hyphens_put(text + range[0], range[1] - range[0]);
        return past;
    }
    case T_HFILL:
        glue_put(0, 0, 0, 1, 0, at);
        return after;
    case T_HSPACE: {
        const unsigned int past = arg_read(args_at, to, range);
        glue_put(latex_length_read(range[0], range[1]), 0, 0, 0, starred, at);
        return past;
    }
    case T_VSPACE: {
        const unsigned int past = arg_read(args_at, to, range);
        para_end();
        vskip(latex_length_read(range[0], range[1]));
        return past;
    }
    case T_VSKIP:
        // A \vfill keeps the count of items before it, and the page's close spreads its room there. At the top of a
        // page it goes, as TeX discards glue at a break
        para_end();
        if (!s_lay.page_fresh && !s_lay.no_pages && (s_lay.fills < LAY_FILLS))
        {
            s_lay.fill_item[s_lay.fills] = s_lay.laid->items;
            s_lay.fills += 1u;
        }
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
            s_lay.note_page[s_lay.notes] = LATEX_NONE;
            s_lay.notes += 1u;
            // a footnote outside a paragraph comes with what the vertical list holds now
            if (!s_lay.para_open && !s_lay.no_pages)
            {
                note_arrived(s_lay.notes - 1u);
            }
        }
        char number[LATEX_NUMBER];
        number_written(s_lay.notes, 0u, number);
        number_set(number);
        const unsigned int size = (font->size * 7u + 5u) / 10u;
        const unsigned int digits = (unsigned int)cellul.len(&(CatenaFinitaCfg){.src = number, .cap = LATEX_NUMBER});
        for (unsigned int place = 0u; place < digits; place += 1u)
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
        const char *const shown = (value != EMBED_NULL) ? value : "??";
        if (command->value == 1)
        {
            text_char('(', at);
        }
        // the number links to its label, and the parentheses of \eqref stand outside the link
        const unsigned int role = font->role;
        font->role = link_role_of(s_lay.link_role);
        text_string(shown, (unsigned int)cellul.len(&(CatenaFinitaCfg){.src = shown, .cap = LATEX_NUMBER}), at);
        font->role = role;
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
        font->role = s_lay.links_colored ? s_lay.url_role : CLI_PREVIEW_ROLE_LINK;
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
    case T_SKIP:
    case T_INPUT: {
        // a read of a file that the join did not put in place passes its arguments: three for \InputIfFileExists
        const int count =
            (command->handler == T_SKIP) ? command->value : ((command->value == (int)LATEX_READS_IF_EXISTS) ? 3 : 1);
        unsigned int past = option_read(args_at, to, option);
        for (int arg = 0; arg < count; arg += 1)
        {
            past = option_read(arg_read(past, to, range), to, option);
        }
        return past;
    }
    case T_CLASS: {
        const unsigned int past = arg_read(option_read(args_at, to, option), to, range);
        class_read(option[0], option[1], range[0], range[1]);
        return past;
    }
    case T_PACKAGE:
        // the text of each package comes after the command, and reads the options that the command gives it
        return arg_read(option_read(args_at, to, option), to, range);
    case T_SWITCH:
        s_lay.caption_package = (command->value == LAY_SWITCH_CAPTIONBOX) ? 1 : s_lay.caption_package;
        s_lay.thesis = (command->value == LAY_SWITCH_THESISHEADS) ? 1 : s_lay.thesis;
        // the script sizes of the normal size come from the math face
        s_cli_latex.math_face_size =
            (command->value == LAY_SWITCH_MATHFACESIZES) ? s_sizes[LAY_NORMAL] : s_cli_latex.math_face_size;
        return after;
    case T_PROTRUSION: {
        // the fonts that the rows are for come before them
        const unsigned int past = arg_read(arg_read(option_read(args_at, to, option), to, range), to, range);
        protrusion_read(range[0], range[1]);
        return past;
    }
    case T_FVSET: {
        const unsigned int past = arg_read(args_at, to, range);
        fancy_read(range[0], range[1]);
        return past;
    }
    case T_MICROTYPE: {
        const unsigned int past = arg_read(args_at, to, range);
        microtype_read(range[0], range[1]);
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
            page_forced();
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
        // the register is the last name of the argument, as \footins is in \skip\footins
        const char *const last =
            cellul.chr_last(&(CatenaFinitaCfg){.src = text + range[0], .cap = range[1] - range[0], .byte = '\\'});
        // the backslash is inside the argument, whose places are words
        unsigned int name_at =
            (last != EMBED_NULL) ? (unsigned int)(last - text) + 1u : latex_blank_end(range[0], range[1]);
        const unsigned int named = length_named(name_at, latex_name_end(name_at, range[1]));
        if (named < LAY_LENGTHS)
        {
            // \addtolength adds each part of the glue to the glue that the length holds
            int glue[3];
            glue_read(value[0], value[1], glue);
            if (command->value == 1)
            {
                glue[0] += lay_len(named);
                glue[1] += s_lay.scope.len_plus[named];
                glue[2] += s_lay.scope.len_minus[named];
            }
            glue_set(named, glue);
        }
        return past;
    }
    case T_SPREAD: {
        const unsigned int past = arg_read(args_at, to, range);
        stretch_set(thousandths_read(range[0], range[1]));
        return past;
    }
    case T_TEXTBLOCK:
        class_block();
        return after;
    case T_PAGESTYLE: {
        // the styles headings, myheadings and scrheadings run heads, and empty takes nothing. Any other is plain
        const unsigned int past = arg_read(args_at, to, range);
        unsigned int style = range_named(range[0], range[1], "empty") ? LAY_STYLE_EMPTY : LAY_STYLE_PLAIN;
        style = (range_named(range[0], range[1], "headings") || range_named(range[0], range[1], "myheadings") ||
                 range_named(range[0], range[1], "scrheadings"))
                    ? LAY_STYLE_HEADINGS
                    : style;
        s_lay.this_page_style = style;
        s_lay.page_style = (command->value == 0) ? style : s_lay.page_style;
        return past;
    }
    case T_NEWPAGE: {
        // \clearpage puts the floats that wait on pages of floats, and \cleardoublepage then ends on a recto. \newpage
        // and \pagebreak end the page alone
        const unsigned int past = option_read(args_at, to, option);
        page_ended(command->value == 1, command->value < 2);
        return past;
    }
    case T_MATTER:
        // The front matter numbers its pages in small roman and its chapters not. The main matter numbers both anew in
        // arabic, and the back matter numbers its chapters not. Each begins a page, a recto where chapters open right
        page_cleared(s_lay.openright);
        s_lay.chapters_numbered = command->value == 1;
        if (command->value < 2)
        {
            s_lay.page_number = 1u;
            s_lay.page_numbering = (command->value == 0) ? 2u : 0u;
        }
        return after;
    case T_NUMBERING: {
        // arabic, alph, roman and Alph, as number_written writes them. Roman goes in small roman
        const unsigned int past = arg_read(args_at, to, range);
        unsigned int style = range_named(range[0], range[1], "alph") ? 1u : 0u;
        style = (range_named(range[0], range[1], "roman") || range_named(range[0], range[1], "Roman")) ? 2u : style;
        style = range_named(range[0], range[1], "Alph") ? 3u : style;
        s_lay.page_numbering = style;
        s_lay.page_number = 1u;
        return past;
    }
    case T_FOOT: {
        // The foot's slot `value` takes the page's number where its text shows \pagemark or \thepage, and gives it up
        // where its text does not. The text after the option is the heading style's, the option the plain style's, and
        // a star gives the one text to both
        const unsigned int past = arg_read(option_read(args_at, to, option), to, range);
        const unsigned int slot = (unsigned int)command->value;
        s_lay.heading_slot = foot_slot(range[0], range[1], slot, s_lay.heading_slot);
        if (starred)
        {
            s_lay.plain_slot = foot_slot(range[0], range[1], slot, s_lay.plain_slot);
        }
        else if (option[1] > option[0])
        {
            s_lay.plain_slot = foot_slot(option[0], option[1], slot, s_lay.plain_slot);
        }
        return past;
    }
    case T_PAGEMARK: {
        char written[LATEX_NUMBER];
        page_number_written(written);
        text_string(written, (unsigned int)cellul.len(&(CatenaFinitaCfg){.src = written, .cap = LATEX_NUMBER}), at);
        return after;
    }
    case T_COUNTER: {
        // \setcounter of the contents' depth, the numbers' depth, the page, or the floats that a page takes. Any other
        // counter passes
        unsigned int value[2];
        const unsigned int past = arg_read(arg_read(args_at, to, range), to, value);
        // a counter's value is a small count, far inside a word
        const int read = thousandths_read(value[0], value[1]) / 1000;
        const unsigned int count = (read > 0) ? (unsigned int)read : 0u;
        s_lay.toc_depth = range_named(range[0], range[1], "tocdepth") ? count : s_lay.toc_depth;
        s_lay.number_depth = range_named(range[0], range[1], "secnumdepth") ? count : s_lay.number_depth;
        s_lay.page_number = range_named(range[0], range[1], "page") ? count : s_lay.page_number;
        s_lay.top_number = range_named(range[0], range[1], "topnumber") ? count : s_lay.top_number;
        s_lay.bottom_number = range_named(range[0], range[1], "bottomnumber") ? count : s_lay.bottom_number;
        s_lay.total_number = range_named(range[0], range[1], "totalnumber") ? count : s_lay.total_number;
        return past;
    }
    case T_SUPPRESSFLOATS: {
        // \suppressfloats keeps more floats off the page: off its top for t, off its foot for b, and off all of it with
        // no option
        const unsigned int past = option_read(args_at, to, range);
        s_lay.total_left = (range[1] > range[0]) ? s_lay.total_left : 0u;
        // each letter is a step of the option
        for (unsigned int letter = range[0]; letter < range[1]; letter += 1u)
        {
            s_lay.top_left = (s_cli_latex.text[letter] == 't') ? 0u : s_lay.top_left;
            s_lay.bottom_left = (s_cli_latex.text[letter] == 'b') ? 0u : s_lay.bottom_left;
        }
        return past;
    }
    case T_FLOATBARRIER:
        // placeins's \FloatBarrier clears the page where a float waits or a float is at the page's foot
        if ((s_lay.waits > 0u) || (s_lay.bottom_floats > 0))
        {
            page_cleared(0);
        }
        return after;
    case T_KOMA: {
        // the KOMA-Script key bibliography=totoc puts the bibliography in the contents
        const unsigned int past = arg_read(args_at, to, range);
        for (unsigned int walk_at = range[0]; walk_at < range[1];)
        {
            unsigned int key[2];
            unsigned int value[2];
            value[0] = value[1] = 0u;
            walk_at = option_next(walk_at, range[1], key, value);
            if (range_named(key[0], key[1], "bibliography"))
            {
                s_lay.bibliography_listed = range_named(value[0], value[1], "totoc");
            }
        }
        return past;
    }
    case T_AREASET:
        return area_read(args_at, to);
    case T_LENGTHARG: {
        // \cftsetpnumwidth and \cftsetrmarg set the length `value` to their argument
        const unsigned int past = arg_read(args_at, to, range);
        length_set((unsigned int)command->value, latex_length_read(range[0], range[1]));
        return past;
    }
    case T_NULL:
        // an empty box in the vertical list holds the space under it from the page's top
        if (!s_lay.para_open && !s_lay.quiet)
        {
            (void)vertical_box(0, 0);
        }
        return after;
    case T_CONTENTS:
        contents_set(at);
        return after;
    case T_FONTSPEC: {
        // the font's name passes, as face_names_read chose the family's files before the layout
        unsigned int before[2];
        unsigned int font_name[2];
        unsigned int past = option_read(args_at, to, before);
        past = arg_read(past, to, font_name);
        past = option_read(past, to, option);
        // a family's number is below 3. A new font of the family takes none of the features of the one before
        s_lay.family_scale[command->value] = 1000u;
        s_lay.family_oldstyle[command->value] = 0;
        family_options_read((unsigned int)command->value, before[0], before[1]);
        family_options_read((unsigned int)command->value, option[0], option[1]);
        return past;
    }
    case T_HYPERSETUP: {
        const unsigned int past = arg_read(args_at, to, range);
        links_read(range[0], range[1]);
        return past;
    }
    case T_SKIPAMOUNT:
        para_end();
        // a length's number is below LAY_LENGTHS
        vskip_shrinking(lay_len((unsigned int)command->value), length_stretch((unsigned int)command->value),
                        length_shrink((unsigned int)command->value));
        return after;
    case T_APPENDIX:
        // a book's appendix letters its chapters, and an article's its sections
        s_lay.appendix = 1;
        s_lay.section[s_lay.book ? 0u : 1u] = 0u;
        return after;
    case T_ITEM:
    case T_BIBITEM: {
        unsigned int past = option_read(args_at, to, option);
        if (command->handler == T_BIBITEM)
        {
            past = arg_read(past, to, range);
            item_set(option[1] > option[0], option[0], option[1], at);
            char keyed[LATEX_NAME] = {0};
            const unsigned int label_length =
                (range[1] - range[0] + 2u < LATEX_NAME) ? range[1] - range[0] : LATEX_NAME - 2u;
            keyed[0] = '\x01';
            memor.cpy(&(MemoriaCfg){.dst = keyed + 1, .src = text + range[0], .bytes = label_length});
            latex_label_put(keyed, label_length + 1u);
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
            (unsigned int)EMBED_CALL(text_at_size_classes.to_any, TextAtSizeClassesCfg, .text = text,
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
    case T_FRAME: {
        // \framebox passes its width and its place in brackets. \colorbox names its ground, and \fcolorbox its frame
        // before that. Each of those two takes the model of its color in brackets
        unsigned int frame = (command->value == 1) ? CLI_PREVIEW_ROLE_NONE : font->role;
        unsigned int ground = CLI_PREVIEW_ROLE_NONE;
        unsigned int past = option_read(option_read(args_at, to, option), to, option);
        for (int color = 0; color < command->value; color += 1)
        {
            past = arg_read(option_read(past, to, option), to, range);
            const unsigned int role = color_read(range[0], range[1]);
            const int framing = (command->value == 2) && (color == 0);
            const int named = role != CLI_PREVIEW_ROLE_TEXT;
            frame = (framing && named) ? role : frame;
            ground = (!framing && named) ? role : ground;
        }
        past = arg_read(past, to, range);
        framed_set(range[0], range[1], frame, ground, at);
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
        // \captionof names its kind before its caption, and the others take the kind of their float
        unsigned int kind_range[2] = {0u, 0u};
        const unsigned int kind_past = (command->value == 3) ? arg_read(args_at, to, kind_range) : args_at;
        const unsigned int kind =
            (command->value == 3) ? (range_named(kind_range[0], kind_range[1], "table") ? 2u : 1u) : s_lay.float_kind;
        const unsigned int past = arg_read(option_read(kind_past, to, option), to, range);
        const unsigned int where =
            (command->value == 1) ? LAY_CAPTION_TOP : ((command->value == 2) ? LAY_CAPTION_BOTTOM : LAY_CAPTION_AUTO);
        caption_put(kind, where, starred, range, at, depth);
        return past;
    }
    case T_CAPTIONSETUP: {
        // \captionsetup[kind]{keys} sets the style of one kind, and with no kind the style of both
        const unsigned int past = arg_read(option_read(args_at, to, option), to, range);
        const int one = option[1] > option[0];
        const unsigned int kind = (one && range_named(option[0], option[1], "table")) ? 2u : 1u;
        caption_read(range[0], range[1], one ? kind : 1u, one ? kind : 2u);
        return past;
    }
    case T_GRAPHICSPATH: {
        // each folder of \graphicspath is a group inside its argument
        const unsigned int past = arg_read(args_at, to, range);
        s_lay.graphic_paths = 0u;
        unsigned int group = latex_blank_end(range[0], range[1]);
        while ((group < range[1]) && (text[group] == '{') && (s_lay.graphic_paths < LAY_GRAPHIC_PATHS))
        {
            const unsigned int close = latex_group_end(group, range[1]);
            s_lay.graphic_path[s_lay.graphic_paths][0] = group + 1u;
            s_lay.graphic_path[s_lay.graphic_paths][1] = close;
            s_lay.graphic_paths += 1u;
            group = latex_blank_end(close + 1u, range[1]);
        }
        return past;
    }
    case T_GRAPHIC: {
        const unsigned int past = arg_read(option_read(args_at, to, option), to, range);
        graphic_set(option[0], option[1], range[0], range[1], at);
        return past;
    }
    case T_ALIGN:
        s_lay.scope.align = (unsigned int)command->value;
        s_lay.scope.ragged_skip = 0;
        // a text with a ragged side has no indent
        length_set(LEN_PARINDENT, (s_lay.scope.align != LAY_JUSTIFY) ? 0 : lay_len(LEN_PARINDENT));
        return after;
    case T_RAGGED:
        // the ragged skip is the stretch of the side skip that the length `other` holds
        s_lay.scope.align = (unsigned int)command->value;
        s_lay.scope.ragged_skip =
            ((unsigned int)command->other < LAY_LENGTHS) ? s_lay.scope.len_plus[(unsigned int)command->other] : 0;
        length_set(LEN_PARINDENT, (s_lay.scope.align != LAY_JUSTIFY) ? 0 : lay_len(LEN_PARINDENT));
        return after;
    case T_FONTDIMEN:
        return fontdimen_assigned(name_end, to);
    case T_HLINE:
        return after;
    case T_TABLERULE:
    case T_LINESPACE:
        return option_read(args_at, to, option);
    case T_COLUMNRULE:
        return column_rule_read(args_at, to, option, range);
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
        // \textcolor sets its text in the color that xcolor names, and a model in brackets passes
        unsigned int color[2];
        unsigned int past = option_read(args_at, to, option);
        past = arg_read(past, to, color);
        past = arg_read(past, to, range);
        const LayScope saved = scope_saved();
        const unsigned int role = color_read(color[0], color[1]);
        font->role = (role != CLI_PREVIEW_ROLE_TEXT) ? role : font->role;
        walk(range[0], range[1], depth + 1u);
        scope_restored(&saved);
        return past;
    }
    case T_ARGUMENT: {
        // The first argument sets, and the others pass. Thus `\texorpdfstring` sets its TeX, and \hyperref its text
        unsigned int past = arg_read(option_read(args_at, to, option), to, range);
        for (int arg = 1; arg < command->value; arg += 1)
        {
            past = arg_read(past, to, option);
        }
        walk(range[0], range[1], depth + 1u);
        return past;
    }
    case T_ASSIGN: {
        // A primitive's value after its optional equals sign passes, as \hbadness=2000 or \hfuzz=2pt. The value 1
        // marks a length, and 0 a number
        unsigned int start = after;
        start = ((start < to) && (text[start] == '=')) ? latex_blank_end(start + 1u, to) : start;
        if (command->value != 0)
        {
            return length_end(start, to);
        }
        return (unsigned int)EMBED_CALL(text_at_size_classes.end_any, TextAtSizeClassesCfg, .text = text, .at = start,
                                        .size = to, .set = "+-0123456789");
    }
    case T_PENALTY: {
        // a penalty's number after its optional equals sign, with its sign. A penalty's place is below LAY_PENALTIES
        unsigned int start = after;
        start = ((start < to) && (text[start] == '=')) ? latex_blank_end(start + 1u, to) : start;
        const int negative = (start < to) && (text[start] == '-');
        unsigned long long end = start + (negative ? 1u : 0u);
        const unsigned long long number =
            EMBED_CALL(text_at_size.number, TextAtSizeCfg, .text = text, .at = end, .size = to, .end = &end);
        // TeX holds a penalty at 10000 and more as 10000, far inside an int
        const int held = (number > LAY_NO_BREAK) ? LAY_NO_BREAK : (int)number;
        s_lay.penalties[(unsigned int)command->value] = negative ? -held : held;
        // a place inside the text is far inside what a word holds
        return (unsigned int)end;
    }
    case T_TOLERANCE: {
        // A tolerance's number after its optional equals sign, with its sign. A negative pretolerance skips the first
        // pass. A badness is 10000 at most. Thus a tolerance above that holds as 10000
        unsigned int start = after;
        start = ((start < to) && (text[start] == '=')) ? latex_blank_end(start + 1u, to) : start;
        const int negative = (start < to) && (text[start] == '-');
        unsigned long long end = start + (negative ? 1u : 0u);
        const unsigned long long number =
            EMBED_CALL(text_at_size.number, TextAtSizeCfg, .text = text, .at = end, .size = to, .end = &end);
        const int held = (number > LAY_NO_BREAK) ? LAY_NO_BREAK : (int)number;
        // a tolerance's place is 0 or 1
        s_lay.scope.tolerance[(unsigned int)command->value] = negative ? -held : held;
        // a place inside the text is far inside what a word holds
        return (unsigned int)end;
    }
    case T_FRENCH:
        s_lay.scope.french = command->value;
        return after;
    case T_PAGEFOOT:
        // \raggedbottom has the value 1, and \flushbottom 0
        s_lay.scope.ragged_bottom = command->value;
        return after;
    case T_CASED: {
        // a case's place is below four
        const unsigned int past = arg_read(args_at, to, range);
        const LayScope saved = scope_saved();
        cased_set(&s_cased[(unsigned int)command->value]);
        walk(range[0], range[1], depth + 1u);
        scope_restored(&saved);
        return past;
    }
    case T_GROUP: {
        unsigned int end = to;
        const unsigned int past = pair_end("\\begingroup", 11u, "\\endgroup", 9u, name_end, to, &end);
        const LayScope saved = scope_saved();
        walk(name_end, end, depth + 1u);
        scope_restored(&saved);
        return past;
    }
    case T_RULE: {
        unsigned int width[2];
        unsigned int height[2];
        const unsigned int past = arg_read(arg_read(option_read(args_at, to, option), to, width), to, height);
        rule_put(latex_length_read(option[0], option[1]), latex_length_read(width[0], width[1]),
                 latex_length_read(height[0], height[1]), at);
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
    const char *const text = s_cli_latex.text;
    unsigned int at = from;
    while (at < to)
    {
        const unsigned int next =
            (unsigned int)EMBED_CALL(text_at_size_classes.to_any, TextAtSizeClassesCfg, .text = text, .at = at,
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
            at = (unsigned int)EMBED_CALL(text_at_size_classes.end_any, TextAtSizeClassesCfg, .text = text, .at = at,
                                          .size = to, .set = " \t");
            break;
        case '\n':
        case '\x1f': {
            unsigned int after = at + 1u;
            if (byte == '\x1f')
            {
                after = ((after < to) && (text[after] == '\n')) ? after + 1u : after;
            }
            after = (unsigned int)EMBED_CALL(text_at_size_classes.end_any, TextAtSizeClassesCfg, .text = text,
                                             .at = after, .size = to, .set = " \t");
            const int blank = (after < to) && (text[after] == '\n');
            if (blank && run_in_held())
            {
                after = (unsigned int)EMBED_CALL(text_at_size_classes.end_any, TextAtSizeClassesCfg, .text = text,
                                                 .at = after, .size = to, .set = " \t\n");
            }
            else if (blank)
            {
                paragraph_ended();
                after = (unsigned int)EMBED_CALL(text_at_size_classes.end_any, TextAtSizeClassesCfg, .text = text,
                                                 .at = after, .size = to, .set = " \t\n");
            }
            else if (byte == '\n')
            {
                text_space(at);
            }
            at = after;
            break;
        }
        case '%':
            at = (unsigned int)EMBED_CALL(text_at_size_classes.to_any, TextAtSizeClassesCfg, .text = text, .at = at,
                                          .size = to, .set = "\n");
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
                close = (unsigned int)EMBED_CALL(text_at_size_classes.to_any, TextAtSizeClassesCfg, .text = text,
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
            const unsigned int run = (unsigned int)EMBED_CALL(text_at_size_classes.end_any, TextAtSizeClassesCfg,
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

// The hundredths of a point in the number from `from` to before `to` of `body`, rounded
static unsigned int size_hundredths(const char *body, unsigned int from, unsigned int to)
{
    const int thousandths = thousandths_of(body, from, to);
    // a size is a few dozen points, far inside a word
    return (thousandths > 0) ? (unsigned int)((thousandths + 5) / 10) : 0u;
}

// The size and the baselineskip that the body of `length` bytes of a size command's definition gives. They go into
// `size_out` and `skip_out` in hundredths of a point. The body sets them with \@setfontsize\small{9}{11}, or with
// \fontsize{9}{11}. The two groups after the command hold them. Each stays as it is where the body gives neither
static void size_defined(const char *body, unsigned int length, unsigned int *size_out, unsigned int *skip_out)
{
    static const char *const s_setters[2] = {"\\@setfontsize", "\\fontsize"};
    for (unsigned int setter = 0u; setter < 2u; setter += 1u)
    {
        const unsigned long long named = cellul.len(&(CatenaFinitaCfg){.src = s_setters[setter], .cap = LATEX_NAME});
        const char *const found = cellul.find(&(CatenaFinitaCfg){
            .src = body, .cap = length, .other = s_setters[setter], .other_cap = LATEX_NAME, .other_len = named});
        if (found == EMBED_NULL)
        {
            continue;
        }
        // the places are inside the body, whose length is a word
        unsigned int at = (unsigned int)(found - body) + (unsigned int)named;
        unsigned int value[2][2];
        unsigned int got = 0u;
        for (; (got < 2u) && (at < length); got += 1u)
        {
            const char *const open = cellul.chr(&(CatenaFinitaCfg){.src = body + at, .cap = length - at, .byte = '{'});
            const char *const close = (open != EMBED_NULL)
                                          ? cellul.chr(&(CatenaFinitaCfg){
                                                .src = open, .cap = length - (unsigned int)(open - body), .byte = '}'})
                                          : EMBED_NULL;
            if (close == EMBED_NULL)
            {
                break;
            }
            value[got][0] = (unsigned int)(open - body) + 1u;
            value[got][1] = (unsigned int)(close - body);
            at = value[got][1] + 1u;
        }
        if (got == 2u)
        {
            *size_out = size_hundredths(body, value[0][0], value[0][1]);
            *skip_out = size_hundredths(body, value[1][0], value[1][1]);
            return;
        }
    }
}

// The ten sizes and their baselineskips read from the text's definitions of the size commands. The plugin's command
// of each gives its place, and the text's last definition of it gives its values
static void sizes_read(void)
{
    for (unsigned int at = 0u; at < s_command_count; at += 1u)
    {
        const LayCommand *const command = &s_commands[at];
        // a size's place is below ten
        if ((command->handler != T_SIZE) || (command->value < 0) || ((unsigned int)command->value >= LAY_SIZES))
        {
            continue;
        }
        unsigned int length = 0u;
        const char *const body = latex_macro_body(
            command->name, (unsigned int)cellul.len(&(CatenaFinitaCfg){.src = command->name, .cap = LATEX_NAME}),
            &length);
        if (body != EMBED_NULL)
        {
            size_defined(body, length, &s_sizes[command->value], &s_skips[command->value]);
        }
    }
}

// The layout's passes over the expanded text from the start. The sizes come from the text's definitions. The
// plugin's kernel and the class's text set the lengths and the paper, and the preamble reads quietly where the text
// has a document environment. Then the document sets out on its pages, the footnotes go to their pages' feet, and the
// last page closes
static void pass_run(void)
{
    const unsigned int length = s_cli_latex.length;
    // the face's space at a size of a thousand, in thousandths of an em
    s_space = text_advance(' ', 1000u, LATEX_FACE_SERIF, 0u) / 1000;
    // LaTeX sets a pretolerance of 100 and a tolerance of 200
    latex_hyphens_begun();
    s_lay.scope = (LayScope){
        .align = LAY_JUSTIFY, .stretch = 1000, .array_stretch = 1000, .tolerance = {100, 200}, .ragged_bottom = 1};
    sizes_read();
    s_lay.scope.font = (LayFont){.family = LAY_ROMAN, .size = s_sizes[LAY_NORMAL], .role = CLI_PREVIEW_ROLE_TEXT};
    s_lay.scope.baseline_size = s_sizes[LAY_NORMAL];
    s_lay.scope.len[LEN_BASELINESKIP] = (int)s_skips[LAY_NORMAL] * LATEX_MILLI;
    // a page shows its number centered at its foot, and the contents go two levels deep, until the class sets them
    s_lay.page_style = LAY_STYLE_PLAIN;
    s_lay.plain_slot = LAY_SLOT_CENTER;
    s_lay.heading_slot = LAY_SLOT_NONE;
    s_lay.page_number = 1u;
    s_lay.toc_depth = 2u;
    // hyperref colors no link until an option asks for it. Where the text names none, it takes red, green and
    // magenta
    s_lay.links_colored = 0;
    s_lay.link_role = CLI_PREVIEW_ROLE_INK | 0xff0000u;
    s_lay.cite_role = CLI_PREVIEW_ROLE_INK | 0x00ff00u;
    s_lay.url_role = CLI_PREVIEW_ROLE_INK | 0xff00ffu;
    s_lay.toc_page_linked = 0;
    // each family sets at the size of the type until fontspec scales it
    s_lay.family_scale[LAY_ROMAN] = 1000u;
    s_lay.family_scale[LAY_SANS] = 1000u;
    s_lay.family_scale[LAY_MONO] = 1000u;
    s_lay.family_oldstyle[LAY_ROMAN] = 0;
    s_lay.family_oldstyle[LAY_SANS] = 0;
    s_lay.family_oldstyle[LAY_MONO] = 0;
    // the penalties of a page break inside a paragraph, as LaTeX sets them until the text sets its own
    s_lay.penalties[LAY_CLUB] = 150;
    s_lay.penalties[LAY_WIDOW] = 150;
    s_lay.penalties[LAY_DISPLAY_WIDOW] = 50;
    s_lay.penalties[LAY_BROKEN] = 100;
    s_lay.number_depth = 3u;
    s_lay.head_raise = lay_len(LEN_HEADSEP);
    s_cli_latex.placed_count = 0u;
    const char *const begun = cellul.find(&(CatenaFinitaCfg){
        .src = s_cli_latex.text,
        .cap = length,
        .other = "\\begin{document}",
        .other_cap = 16u,
    });
    // A text with no document environment starts its document past the lines of the plugin's kernel. The kernel's
    // lines are the first lines of the expanded text
    unsigned int kernel_end = 0u;
    for (unsigned int line = 0u; (line < s_cli_latex.kernel_lines) && (kernel_end < length); line += 1u)
    {
        const char *const newline = cellul.chr(
            &(CatenaFinitaCfg){.src = s_cli_latex.text + kernel_end, .cap = length - kernel_end, .byte = '\n'});
        // a place inside the text is far inside what a word holds
        kernel_end = (newline != EMBED_NULL) ? (unsigned int)(newline - s_cli_latex.text) + 1u : length;
    }
    // a place inside the text is far inside what a word holds
    const unsigned int start = (begun != EMBED_NULL) ? (unsigned int)(begun - s_cli_latex.text) : kernel_end;
    s_lay.quiet = 1;
    s_lay.no_pages = 1;
    walk(0u, start, 0u);
    para_end();
    s_lay.quiet = 0;
    s_lay.no_pages = 0;
    page_begin();
    // the first paragraph of the document takes its indent, as any paragraph that no heading comes right before
    s_lay.no_indent = 0;
    walk(start, length, 0u);
    para_end();
    // \end{document} clears the page. The floats that wait go on pages of floats. The footnotes that wait go on pages
    // of their own, as \clearpage puts an empty box to hold them
    if (!s_lay.page_fresh && (s_lay.insert_penalties >= LAY_NO_BREAK))
    {
        (void)page_broken();
    }
    if (!s_lay.page_fresh && (s_lay.waits > 0u))
    {
        page_forced();
    }
    floats_cleared();
    const int waited = notes_waiting();
    while (notes_waiting())
    {
        s_lay.page_fresh = 0;
        page_next();
    }
    s_lay.page_fresh = waited ? 0 : s_lay.page_fresh;
    notes_flush(1);
    // TeX ships no page that holds nothing. Thus a fresh page after the first goes. Else the last page closes
    if (s_lay.page_fresh && (s_lay.page > 0u))
    {
        s_lay.page -= 1u;
    }
    else
    {
        s_lay.break_forced = 1;
        page_close(s_lay.laid->items);
        s_lay.break_forced = 0;
    }
    versos_moved();
}

// the pass begun: the state cleared, its items set to `laid`
static void pass_begun(LayLaid *laid, int writing, unsigned int first_line)
{
    // the state is a few kilobytes of counters and tables, cleared by a copy of a zeroed one
    static const LayState s_cleared;
    s_lay = s_cleared;
    s_lay.laid = laid;
    s_lay.writing = writing;
    // LaTeX's counters of the floats that a page takes: at its top, at its foot, and on all of it
    s_lay.top_number = 2u;
    s_lay.bottom_number = 1u;
    s_lay.total_number = 3u;
    captions_cleared();
    s_cli_latex.math_face_size = 0u;
    s_lay.first_line = first_line;
    s_cli_latex.writing = writing;
    memor.cpy(&(MemoriaCfg){.dst = s_cli_latex.number, .src = "", .bytes = 1u});
}

// A block in the order of the tops: its top, the row of its item, and its number before the order
typedef struct
{
    int top;
    unsigned int item;
    unsigned int block;
} LayTopOrder;

// A block in the order of the lines: its line, its top, and its number
typedef struct
{
    unsigned int line;
    int top;
    unsigned int block;
} LayLineOrder;

// two blocks in the order of their tops, and of their items' rows where two tops are the same
static int top_order(const void *one, const void *other)
{
    const LayTopOrder *const first = (const LayTopOrder *)one;
    const LayTopOrder *const second = (const LayTopOrder *)other;
    if (first->top != second->top)
    {
        return (first->top < second->top) ? -1 : 1;
    }
    return (first->item < second->item) ? -1 : ((first->item > second->item) ? 1 : 0);
}

// two blocks in the order of their lines, then of their tops, then of their numbers
static int line_order(const void *one, const void *other)
{
    const LayLineOrder *const first = (const LayLineOrder *)one;
    const LayLineOrder *const second = (const LayLineOrder *)other;
    if (first->line != second->line)
    {
        return (first->line < second->line) ? -1 : 1;
    }
    if (first->top != second->top)
    {
        return (first->top < second->top) ? -1 : 1;
    }
    return (first->block < second->block) ? -1 : ((first->block > second->block) ? 1 : 0);
}

// The items of `laid` put in the order of their pages, each page's items in the order that the pass set them out.
// `pages` gives the size of the pages. A page that closes puts its head and its number after the items that a break
// moves to the next page. Thus the order of the pass is not that of the pages. Each block keeps the row of its item.
// The result is 0 where no temporary cell is there for the order
static int items_ordered(LayLaid *laid, const CliPreviewItems *pages)
{
    unsigned int last = 0u;
    int ordered = 1;
    for (unsigned int item = 0u; ordered && (item < laid->items); item += 1u)
    {
        const unsigned int page = cli_preview_page_of(pages, laid->item[item].y);
        ordered = page >= last;
        last = page;
    }
    if (ordered)
    {
        return 1;
    }
    // the items as they were, then the new row of each, then the row that each page's next item takes
    const unsigned long long item_bytes = (unsigned long long)laid->items * EMBED_SIZEOF(CliPreviewItem);
    const unsigned long long row_bytes = (unsigned long long)laid->items * EMBED_SIZEOF(unsigned int);
    const unsigned long long page_bytes = ((unsigned long long)pages->pages + 1ULL) * EMBED_SIZEOF(unsigned int);
    unsigned char *const room =
        g_platform_guard->temporary_buf_alloc(item_bytes + row_bytes + page_bytes, g_preview_owner);
    if (room == EMBED_NULL)
    {
        return 0;
    }
    CliPreviewItem *const items = (CliPreviewItem *)(void *)room;
    unsigned int *const row = (unsigned int *)(void *)(room + item_bytes);
    unsigned int *const next = (unsigned int *)(void *)(room + item_bytes + row_bytes);
    memor.cpy(&(MemoriaCfg){.dst = items, .src = laid->item, .bytes = item_bytes});
    memor.set(&(MemoriaCfg){.dst = next, .val = 0, .bytes = page_bytes});
    for (unsigned int item = 0u; item < laid->items; item += 1u)
    {
        next[cli_preview_page_of(pages, items[item].y) + 1u] += 1u;
    }
    for (unsigned int page = 0u; page < pages->pages; page += 1u)
    {
        next[page + 1u] += next[page];
    }
    for (unsigned int item = 0u; item < laid->items; item += 1u)
    {
        const unsigned int page = cli_preview_page_of(pages, items[item].y);
        row[item] = next[page];
        next[page] += 1u;
        laid->item[row[item]] = items[item];
    }
    for (unsigned int block = 0u; block < laid->blocks; block += 1u)
    {
        laid->block[block].item = row[laid->block[block].item];
    }
    g_platform_guard->buf_release(room, g_preview_owner);
    return 1;
}

// The items of `laid` put in the order of the pages of `pages`, and its blocks in the order of their tops. The window
// draws the items a page at a time.
//
// A float and a footnote set out of the order of the source. So where a block's top is above the last one's, the call
// puts the order back. Then the blocks' numbers go into `order` in the order of their lines, for the block of a source
// line. The result is 0 where no temporary cell is there for the order
static int layout_ordered(LayLaid *laid, const CliPreviewItems *pages, unsigned int *order)
{
    const unsigned int count = laid->blocks;
    if (!items_ordered(laid, pages))
    {
        return 0;
    }
    int ordered = 1;
    for (unsigned int block = 1u; block < count; block += 1u)
    {
        ordered = ordered && (laid->block[block].top >= laid->block[block - 1u].top);
    }
    if (!ordered)
    {
        const unsigned long long block_bytes = (unsigned long long)count * EMBED_SIZEOF(CliPreviewBlock);
        unsigned char *const room = g_platform_guard->temporary_buf_alloc(
            block_bytes + ((unsigned long long)count * EMBED_SIZEOF(LayTopOrder)), g_preview_owner);
        if (room == EMBED_NULL)
        {
            return 0;
        }
        CliPreviewBlock *const blocks = (CliPreviewBlock *)(void *)room;
        LayTopOrder *const tops = (LayTopOrder *)(void *)(room + block_bytes);
        for (unsigned int block = 0u; block < count; block += 1u)
        {
            tops[block] = (LayTopOrder){laid->block[block].top, laid->block[block].item, block};
        }
        EMBED_CALL(sort_records, SortRecordsCfg, .base = tops, .count = count, .size = EMBED_SIZEOF(LayTopOrder),
                   .order = top_order);
        memor.cpy(&(MemoriaCfg){.dst = blocks, .src = laid->block, .bytes = block_bytes});
        for (unsigned int rank = 0u; rank < count; rank += 1u)
        {
            laid->block[rank] = blocks[tops[rank].block];
        }
        g_platform_guard->buf_release(room, g_preview_owner);
    }
    if (count == 0u)
    {
        return 1;
    }
    LayLineOrder *const lines =
        g_platform_guard->temporary_buf_alloc((unsigned long long)count * EMBED_SIZEOF(LayLineOrder), g_preview_owner);
    if (lines == EMBED_NULL)
    {
        return 0;
    }
    for (unsigned int block = 0u; block < count; block += 1u)
    {
        lines[block] = (LayLineOrder){laid->block[block].line, laid->block[block].top, block};
    }
    EMBED_CALL(sort_records, SortRecordsCfg, .base = lines, .count = count, .size = EMBED_SIZEOF(LayLineOrder),
               .order = line_order);
    for (unsigned int rank = 0u; rank < count; rank += 1u)
    {
        order[rank] = lines[rank].block;
    }
    g_platform_guard->buf_release(lines, g_preview_owner);
    return 1;
}

// ---- the rules of the plugin ----

// The kinds of the values that a row of the plugin writes: a number, or a name from one of the tables below. A name of
// a length gives its register, and LAY_LENGTHS where the row names none
#define V_NUMBER 0u
#define V_WAY 1u
#define V_FAMILY 2u
#define V_SHAPE 3u
#define V_PENALTY 4u
#define V_SLOT 5u
#define V_LENGTH 6u
#define V_ROWS 7u
#define V_LIST 8u
#define V_SWITCH 9u

// the names of the values of each kind, each table in the order of its names for a search by halves
static const LayNamedValue s_way_names[] = {
    {"center", LAY_CENTER}, {"justify", LAY_JUSTIFY}, {"left", LAY_LEFT}, {"right", LAY_RIGHT}};
static const LayNamedValue s_family_names[] = {{"mono", LAY_MONO}, {"roman", LAY_ROMAN}, {"sans", LAY_SANS}};
static const LayNamedValue s_shape_names[] = {{"caps", LAY_CAPS}, {"italic", LAY_ITALIC}, {"upright", LAY_UPRIGHT}};
static const LayNamedValue s_penalty_names[] = {
    {"broken", LAY_BROKEN}, {"club", LAY_CLUB}, {"displaywidow", LAY_DISPLAY_WIDOW}, {"widow", LAY_WIDOW}};
static const LayNamedValue s_slot_names[] = {
    {"center", LAY_SLOT_CENTER}, {"inner", LAY_SLOT_INNER}, {"outer", LAY_SLOT_OUTER}};
static const LayNamedValue s_rows_names[] = {
    {"align", LATEX_ROWS_ALIGN}, {"gather", LATEX_ROWS_GATHER}, {"none", LATEX_ROWS_NONE}};
static const LayNamedValue s_list_names[] = {{"bibliography", LAY_BIBLIOGRAPHY},
                                             {"description", LAY_DESCRIPTION},
                                             {"enumerate", LAY_ENUMERATE},
                                             {"itemize", LAY_ITEMIZE}};
static const LayNamedValue s_switch_names[] = {{"captionbox", LAY_SWITCH_CAPTIONBOX},
                                               {"mathfacesizes", LAY_SWITCH_MATHFACESIZES},
                                               {"thesisheads", LAY_SWITCH_THESISHEADS}};

// One action of the engine that a row of the plugin names. It holds its name, its handler, and the kinds of the three
// values that it reads
typedef struct
{
    const char *name;
    unsigned int handler;
    unsigned int kind[3];
} LayAction;

// the actions of a command, in the order of their names for a search by halves
static const LayAction s_command_actions[] = {
    {"align", T_ALIGN, {V_WAY, V_NUMBER, V_NUMBER}},
    {"and", T_AND, {V_NUMBER, V_NUMBER, V_NUMBER}},
    {"appendix", T_APPENDIX, {V_NUMBER, V_NUMBER, V_NUMBER}},
    {"areaset", T_AREASET, {V_NUMBER, V_NUMBER, V_NUMBER}},
    {"argument", T_ARGUMENT, {V_NUMBER, V_NUMBER, V_NUMBER}},
    {"assign", T_ASSIGN, {V_NUMBER, V_NUMBER, V_NUMBER}},
    {"bibitem", T_BIBITEM, {V_NUMBER, V_NUMBER, V_NUMBER}},
    {"break", T_BREAK, {V_NUMBER, V_NUMBER, V_NUMBER}},
    {"caption", T_CAPTION, {V_NUMBER, V_NUMBER, V_NUMBER}},
    {"captionsetup", T_CAPTIONSETUP, {V_NUMBER, V_NUMBER, V_NUMBER}},
    {"cased", T_CASED, {V_NUMBER, V_NUMBER, V_NUMBER}},
    {"char", T_CHAR, {V_NUMBER, V_NUMBER, V_NUMBER}},
    {"cite", T_CITE, {V_NUMBER, V_NUMBER, V_NUMBER}},
    {"class", T_CLASS, {V_NUMBER, V_NUMBER, V_NUMBER}},
    {"color", T_COLOR, {V_NUMBER, V_NUMBER, V_NUMBER}},
    {"columnrule", T_COLUMNRULE, {V_LENGTH, V_LENGTH, V_LENGTH}},
    {"contents", T_CONTENTS, {V_NUMBER, V_NUMBER, V_NUMBER}},
    {"counter", T_COUNTER, {V_NUMBER, V_NUMBER, V_NUMBER}},
    {"define", T_DEFINE, {V_NUMBER, V_NUMBER, V_NUMBER}},
    {"emph", T_EMPH, {V_NUMBER, V_NUMBER, V_NUMBER}},
    {"ensuremath", T_ENSUREMATH, {V_NUMBER, V_NUMBER, V_NUMBER}},
    {"family", T_FAMILY, {V_FAMILY, V_NUMBER, V_NUMBER}},
    {"floatbarrier", T_FLOATBARRIER, {V_NUMBER, V_NUMBER, V_NUMBER}},
    {"fontdimen", T_FONTDIMEN, {V_NUMBER, V_NUMBER, V_NUMBER}},
    {"fontspec", T_FONTSPEC, {V_FAMILY, V_NUMBER, V_NUMBER}},
    {"foot", T_FOOT, {V_SLOT, V_NUMBER, V_NUMBER}},
    {"footnote", T_FOOTNOTE, {V_NUMBER, V_NUMBER, V_NUMBER}},
    {"frame", T_FRAME, {V_NUMBER, V_NUMBER, V_NUMBER}},
    {"french", T_FRENCH, {V_NUMBER, V_NUMBER, V_NUMBER}},
    {"fvset", T_FVSET, {V_NUMBER, V_NUMBER, V_NUMBER}},
    {"geometry", T_GEOMETRY, {V_NUMBER, V_NUMBER, V_NUMBER}},
    {"graphic", T_GRAPHIC, {V_NUMBER, V_NUMBER, V_NUMBER}},
    {"graphicspath", T_GRAPHICSPATH, {V_NUMBER, V_NUMBER, V_NUMBER}},
    {"group", T_GROUP, {V_NUMBER, V_NUMBER, V_NUMBER}},
    {"hfill", T_HFILL, {V_NUMBER, V_NUMBER, V_NUMBER}},
    {"hline", T_HLINE, {V_LENGTH, V_LENGTH, V_LENGTH}},
    {"href", T_HREF, {V_NUMBER, V_NUMBER, V_NUMBER}},
    {"hskip", T_HSKIP, {V_NUMBER, V_NUMBER, V_NUMBER}},
    {"hspace", T_HSPACE, {V_NUMBER, V_NUMBER, V_NUMBER}},
    {"hypersetup", T_HYPERSETUP, {V_NUMBER, V_NUMBER, V_NUMBER}},
    {"hyphenation", T_HYPHENATION, {V_NUMBER, V_NUMBER, V_NUMBER}},
    {"indent", T_INDENT, {V_NUMBER, V_NUMBER, V_NUMBER}},
    {"input", T_INPUT, {V_NUMBER, V_NUMBER, V_NUMBER}},
    {"item", T_ITEM, {V_NUMBER, V_NUMBER, V_NUMBER}},
    {"koma", T_KOMA, {V_NUMBER, V_NUMBER, V_NUMBER}},
    {"label", T_LABEL, {V_NUMBER, V_NUMBER, V_NUMBER}},
    {"lengtharg", T_LENGTHARG, {V_LENGTH, V_NUMBER, V_NUMBER}},
    {"linespace", T_LINESPACE, {V_LENGTH, V_LENGTH, V_LENGTH}},
    {"listlevel", T_LISTLEVEL, {V_NUMBER, V_NUMBER, V_NUMBER}},
    {"logo", T_LOGO, {V_NUMBER, V_NUMBER, V_NUMBER}},
    {"maketitle", T_MAKETITLE, {V_NUMBER, V_NUMBER, V_NUMBER}},
    {"matter", T_MATTER, {V_NUMBER, V_NUMBER, V_NUMBER}},
    {"mbox", T_MBOX, {V_NUMBER, V_NUMBER, V_NUMBER}},
    {"microtype", T_MICROTYPE, {V_NUMBER, V_NUMBER, V_NUMBER}},
    {"newgeometry", T_NEWGEOMETRY, {V_NUMBER, V_NUMBER, V_NUMBER}},
    {"newpage", T_NEWPAGE, {V_NUMBER, V_NUMBER, V_NUMBER}},
    {"newtheorem", T_NEWTHEOREM, {V_NUMBER, V_NUMBER, V_NUMBER}},
    {"noindent", T_NOINDENT, {V_NUMBER, V_NUMBER, V_NUMBER}},
    {"normal", T_NORMAL, {V_NUMBER, V_NUMBER, V_NUMBER}},
    {"nothing", T_NOTHING, {V_NUMBER, V_NUMBER, V_NUMBER}},
    {"null", T_NULL, {V_NUMBER, V_NUMBER, V_NUMBER}},
    {"numbering", T_NUMBERING, {V_NUMBER, V_NUMBER, V_NUMBER}},
    {"oldfont", T_OLD, {V_NUMBER, V_NUMBER, V_NUMBER}},
    {"package", T_PACKAGE, {V_NUMBER, V_NUMBER, V_NUMBER}},
    {"pagefoot", T_PAGEFOOT, {V_NUMBER, V_NUMBER, V_NUMBER}},
    {"pagemark", T_PAGEMARK, {V_NUMBER, V_NUMBER, V_NUMBER}},
    {"pagestyle", T_PAGESTYLE, {V_NUMBER, V_NUMBER, V_NUMBER}},
    {"par", T_PAR, {V_NUMBER, V_NUMBER, V_NUMBER}},
    {"penalty", T_PENALTY, {V_PENALTY, V_NUMBER, V_NUMBER}},
    {"protrusion", T_PROTRUSION, {V_NUMBER, V_NUMBER, V_NUMBER}},
    {"qed", T_QED, {V_NUMBER, V_NUMBER, V_NUMBER}},
    {"ragged", T_RAGGED, {V_WAY, V_LENGTH, V_NUMBER}},
    {"ref", T_REF, {V_NUMBER, V_NUMBER, V_NUMBER}},
    {"rule", T_RULE, {V_NUMBER, V_NUMBER, V_NUMBER}},
    {"script", T_SCRIPT, {V_NUMBER, V_NUMBER, V_NUMBER}},
    {"section", T_SECTION, {V_NUMBER, V_NUMBER, V_NUMBER}},
    {"series", T_SERIES, {V_NUMBER, V_NUMBER, V_NUMBER}},
    {"setlength", T_SETLENGTH, {V_NUMBER, V_NUMBER, V_NUMBER}},
    {"shape", T_SHAPE, {V_SHAPE, V_NUMBER, V_NUMBER}},
    {"size", T_SIZE, {V_NUMBER, V_NUMBER, V_NUMBER}},
    {"skip", T_SKIP, {V_NUMBER, V_NUMBER, V_NUMBER}},
    {"skipamount", T_SKIPAMOUNT, {V_LENGTH, V_NUMBER, V_NUMBER}},
    {"space", T_SPACE, {V_NUMBER, V_NUMBER, V_NUMBER}},
    {"spread", T_SPREAD, {V_NUMBER, V_NUMBER, V_NUMBER}},
    {"suppressfloats", T_SUPPRESSFLOATS, {V_NUMBER, V_NUMBER, V_NUMBER}},
    {"switch", T_SWITCH, {V_SWITCH, V_NUMBER, V_NUMBER}},
    {"tablerule", T_TABLERULE, {V_LENGTH, V_LENGTH, V_LENGTH}},
    {"textblock", T_TEXTBLOCK, {V_NUMBER, V_NUMBER, V_NUMBER}},
    {"theoremstyle", T_THEOREMSTYLE, {V_NUMBER, V_NUMBER, V_NUMBER}},
    {"title", T_TITLE, {V_NUMBER, V_NUMBER, V_NUMBER}},
    {"today", T_TODAY, {V_NUMBER, V_NUMBER, V_NUMBER}},
    {"tolerance", T_TOLERANCE, {V_NUMBER, V_NUMBER, V_NUMBER}},
    {"underline", T_UNDERLINE, {V_NUMBER, V_NUMBER, V_NUMBER}},
    {"url", T_URL, {V_NUMBER, V_NUMBER, V_NUMBER}},
    {"verb", T_VERB, {V_NUMBER, V_NUMBER, V_NUMBER}},
    {"vskip", T_VSKIP, {V_NUMBER, V_NUMBER, V_NUMBER}},
    {"vspace", T_VSPACE, {V_NUMBER, V_NUMBER, V_NUMBER}},
};
#define LAY_COMMAND_ACTIONS (EMBED_SIZEOF(s_command_actions) / EMBED_SIZEOF(s_command_actions[0]))

// the actions of an environment, in the order of their names for a search by halves
static const LayAction s_environment_actions[] = {
    {"abstract", E_ABSTRACT, {V_NUMBER, V_NUMBER, V_NUMBER}},
    {"align", E_ALIGN, {V_WAY, V_NUMBER, V_NUMBER}},
    {"bibliography", E_BIBLIOGRAPHY, {V_NUMBER, V_NUMBER, V_NUMBER}},
    {"display", E_DISPLAY, {V_ROWS, V_NUMBER, V_NUMBER}},
    {"document", E_DOCUMENT, {V_NUMBER, V_NUMBER, V_NUMBER}},
    {"float", E_FLOAT, {V_NUMBER, V_NUMBER, V_NUMBER}},
    {"list", E_LIST, {V_LIST, V_NUMBER, V_NUMBER}},
    {"math", E_MATH, {V_NUMBER, V_NUMBER, V_NUMBER}},
    {"minipage", E_MINIPAGE, {V_NUMBER, V_NUMBER, V_NUMBER}},
    {"proof", E_PROOF, {V_NUMBER, V_NUMBER, V_NUMBER}},
    {"quote", E_QUOTE, {V_NUMBER, V_NUMBER, V_NUMBER}},
    {"skip", E_SKIP, {V_NUMBER, V_NUMBER, V_NUMBER}},
    {"tabular", E_TABULAR, {V_NUMBER, V_NUMBER, V_NUMBER}},
    {"tikz", E_TIKZ, {V_NUMBER, V_NUMBER, V_NUMBER}},
    {"titlepage", E_TITLEPAGE, {V_NUMBER, V_NUMBER, V_NUMBER}},
    {"verbatim", E_VERBATIM, {V_NUMBER, V_NUMBER, V_NUMBER}},
};
#define LAY_ENVIRONMENT_ACTIONS (EMBED_SIZEOF(s_environment_actions) / EMBED_SIZEOF(s_environment_actions[0]))

// The value of the kind `kind` that `length` bytes of `text` write. A number reads with its sign, and an empty text is
// 0. A name reads from the table of its kind, and a name that the table lacks is 0. A length that the row lacks or that
// no register has is LAY_LENGTHS
static int row_value(unsigned int kind, const char *text, unsigned int length)
{
    if (kind == V_LENGTH)
    {
        return (int)named_in(s_length_names, LAY_LENGTHS, EMBED_SIZEOF(s_length_names[0]), 0, text, length);
    }
    if (kind == V_NUMBER)
    {
        const int negative = (length > 0u) && (text[0] == '-');
        const unsigned int start = negative ? 1u : 0u;
        unsigned long long end = start;
        const unsigned long long number =
            EMBED_CALL(text_at_size.number, TextAtSizeCfg, .text = text, .at = start, .size = length, .end = &end);
        // a value of a row is a count or a character, far inside an int
        return negative ? -(int)number : (int)number;
    }
    static const LayNamedValue *const s_tables[] = {EMBED_NULL,      s_way_names,   s_family_names, s_shape_names,
                                                    s_penalty_names, s_slot_names,  EMBED_NULL,     s_rows_names,
                                                    s_list_names,    s_switch_names};
    static const unsigned int s_counts[] = {0u,
                                            EMBED_SIZEOF(s_way_names) / EMBED_SIZEOF(s_way_names[0]),
                                            EMBED_SIZEOF(s_family_names) / EMBED_SIZEOF(s_family_names[0]),
                                            EMBED_SIZEOF(s_shape_names) / EMBED_SIZEOF(s_shape_names[0]),
                                            EMBED_SIZEOF(s_penalty_names) / EMBED_SIZEOF(s_penalty_names[0]),
                                            EMBED_SIZEOF(s_slot_names) / EMBED_SIZEOF(s_slot_names[0]),
                                            0u,
                                            EMBED_SIZEOF(s_rows_names) / EMBED_SIZEOF(s_rows_names[0]),
                                            EMBED_SIZEOF(s_list_names) / EMBED_SIZEOF(s_list_names[0]),
                                            EMBED_SIZEOF(s_switch_names) / EMBED_SIZEOF(s_switch_names[0])};
    const unsigned int found = named_in(s_tables[kind], s_counts[kind], EMBED_SIZEOF(LayNamedValue), 0, text, length);
    return (found < s_counts[kind]) ? (int)s_tables[kind][found].value : 0;
}

// the action of a row's second text in `actions`, `count` of them, EMBED_NULL where none has that name
static const LayAction *row_action(const LatexRow *row, const LayAction *actions, unsigned int count)
{
    const unsigned int found = named_in(actions, count, EMBED_SIZEOF(actions[0]), 0, row->text[1], row->length[1]);
    return (found < count) ? &actions[found] : EMBED_NULL;
}

// a row of the plugin's commands put after the commands, where its action is one of the engine's and its name fits
static void command_row_put(const LatexRow *row, void *context)
{
    (void)context;
    const LayAction *const action = row_action(row, s_command_actions, LAY_COMMAND_ACTIONS);
    if ((action == EMBED_NULL) || (row->length[0] == 0u) || (row->length[0] >= LATEX_NAME) ||
        (s_command_count >= LAY_COMMANDS))
    {
        return;
    }
    LayCommand *const made = &s_commands[s_command_count];
    memor.set(&(MemoriaCfg){.dst = made, .val = 0, .bytes = EMBED_SIZEOF(*made)});
    memor.cpy(&(MemoriaCfg){.dst = made->name, .src = row->text[0], .bytes = row->length[0]});
    made->handler = action->handler;
    made->value = row_value(action->kind[0], row->text[2], row->length[2]);
    made->other = row_value(action->kind[1], row->text[3], row->length[3]);
    made->third = row_value(action->kind[2], row->text[4], row->length[4]);
    s_command_count += 1u;
}

// a row of the plugin's environments put after the environments, as command_row_put puts a command
static void environment_row_put(const LatexRow *row, void *context)
{
    (void)context;
    const LayAction *const action = row_action(row, s_environment_actions, LAY_ENVIRONMENT_ACTIONS);
    if ((action == EMBED_NULL) || (row->length[0] == 0u) || (row->length[0] >= LATEX_NAME) ||
        (s_environment_count >= LAY_ENVIRONMENTS))
    {
        return;
    }
    LayEnvironment *const made = &s_environments[s_environment_count];
    memor.set(&(MemoriaCfg){.dst = made, .val = 0, .bytes = EMBED_SIZEOF(*made)});
    memor.cpy(&(MemoriaCfg){.dst = made->name, .src = row->text[0], .bytes = row->length[0]});
    made->handler = action->handler;
    made->value = (unsigned int)row_value(action->kind[0], row->text[2], row->length[2]);
    made->other = row_value(action->kind[1], row->text[3], row->length[3]);
    s_environment_count += 1u;
}

// two rows in the order of the bytes of their names, which start each row
static int row_name_order(const void *one, const void *other)
{
    const embed_iword order = memor.cmp(&(MemoriaCfg){.src = one, .other = other, .bytes = LATEX_NAME});
    return (order > 0) - (order < 0);
}

// The commands and the environments read from the plugin, each table whole before the call sorts it once
static void rules_loaded(void)
{
    s_command_count = 0u;
    s_environment_count = 0u;
    (void)latex_rows_read(&(LatexRowsCfg){.table = "commands", .each = command_row_put, .context = EMBED_NULL});
    (void)latex_rows_read(&(LatexRowsCfg){.table = "environments", .each = environment_row_put, .context = EMBED_NULL});
    EMBED_CALL(sort_records, SortRecordsCfg, .base = s_commands, .count = s_command_count,
               .size = EMBED_SIZEOF(s_commands[0]), .order = row_name_order);
    EMBED_CALL(sort_records, SortRecordsCfg, .base = s_environments, .count = s_environment_count,
               .size = EMBED_SIZEOF(s_environments[0]), .order = row_name_order);
}

static unsigned int latex_command_reads(const char *name, unsigned int length)
{
    const unsigned int found = named_in(s_commands, s_command_count, EMBED_SIZEOF(s_commands[0]), 1, name, length);
    if (found >= s_command_count)
    {
        return LATEX_READS_NONE;
    }
    const LayCommand *const command = &s_commands[found];
    if (command->handler == T_INPUT)
    {
        // an input's value is the kind of its read, below LATEX_READS_PACKAGE
        return ((command->value >= (int)LATEX_READS_INPUT) && (command->value <= (int)LATEX_READS_IF_EXISTS))
                   ? (unsigned int)command->value
                   : LATEX_READS_NONE;
    }
    return (command->handler == T_PACKAGE) ? LATEX_READS_PACKAGE
                                           : ((command->handler == T_CLASS) ? LATEX_READS_CLASS : LATEX_READS_NONE);
}

static int latex_command_kept(const char *name, unsigned int length)
{
    const unsigned int found = named_in(s_commands, s_command_count, EMBED_SIZEOF(s_commands[0]), 1, name, length);
    return (found < s_command_count) && (s_commands[found].handler == T_SIZE);
}

// The file of a style into `out` of LATEX_FACE_NAME. That is the pattern `pattern` with the font's name `name` in the
// place of its star, then the ending `ending`. Each is a range of the text. The file is empty where it passes its
// bound
static void face_name_written(char *out, const unsigned int pattern[2], const unsigned int name[2],
                              const unsigned int ending[2])
{
    const char *const text = s_cli_latex.text;
    const unsigned int star = (unsigned int)EMBED_CALL(text_at_size_classes.to_any, TextAtSizeClassesCfg, .text = text,
                                                       .at = pattern[0], .size = pattern[1], .set = "*");
    VerbaLinea line = {.out = out, .capacity = LATEX_FACE_NAME};
    (void)mmgr_line_put_n(&line, text + pattern[0], star - pattern[0]);
    if (star < pattern[1])
    {
        (void)mmgr_line_put_n(&line, text + name[0], name[1] - name[0]);
        (void)mmgr_line_put_n(&line, text + star + 1u, pattern[1] - (star + 1u));
    }
    (void)mmgr_line_put_n(&line, text + ending[0], ending[1] - ending[0]);
    const int whole = mmgr_line_finish(&line) != 0ULL;
    out[0] = whole ? out[0] : '\0';
}

// The files of the family that one \setmainfont, \setsansfont or \setmonofont names, into `files`. Its arguments run
// from `at` to before `to`. The options give an ending and a pattern for each style, as fontspec reads them. The font
// reader takes TrueType outlines alone, thus only the ending .ttf gives files
static void face_family_read(char files[4][LATEX_FACE_NAME], unsigned int at, unsigned int to)
{
    static const char *const s_keys[4] = {"UprightFont", "BoldFont", "ItalicFont", "BoldItalicFont"};
    unsigned int option[2][2];
    unsigned int name[2];
    unsigned int ending[2] = {0u, 0u};
    unsigned int pattern[4][2] = {{0u, 0u}, {0u, 0u}, {0u, 0u}, {0u, 0u}};
    unsigned int past = arg_read(option_read(at, to, option[0]), to, name);
    past = option_read(past, to, option[1]);
    for (unsigned int list = 0u; list < 2u; list += 1u)
    {
        for (unsigned int place = option[list][0]; place < option[list][1];)
        {
            unsigned int key[2];
            unsigned int value[2];
            place = option_next(place, option[list][1], key, value);
            const int ends = range_named(key[0], key[1], "Extension");
            ending[0] = ends ? value[0] : ending[0];
            ending[1] = ends ? value[1] : ending[1];
            for (unsigned int style = 0u; style < 4u; style += 1u)
            {
                const int styled = range_named(key[0], key[1], s_keys[style]);
                pattern[style][0] = styled ? value[0] : pattern[style][0];
                pattern[style][1] = styled ? value[1] : pattern[style][1];
            }
        }
    }
    memor.set(&(MemoriaCfg){.dst = files, .val = 0, .bytes = 4u * LATEX_FACE_NAME});
    // a name with a slash is a path, and a text chooses none
    const unsigned int slash =
        (unsigned int)EMBED_CALL(text_at_size_classes.to_any, TextAtSizeClassesCfg, .text = s_cli_latex.text,
                                 .at = name[0], .size = name[1], .set = "/\\");
    if (!range_named(ending[0], ending[1], ".ttf") || (name[1] <= name[0]) || (slash < name[1]))
    {
        return;
    }
    // with no pattern of its own, the upright font is the name
    face_name_written(files[0], (pattern[0][1] > pattern[0][0]) ? pattern[0] : name, name, ending);
    for (unsigned int style = 1u; style < 4u; style += 1u)
    {
        if (pattern[style][1] > pattern[style][0])
        {
            face_name_written(files[style], pattern[style], name, ending);
        }
    }
}

// The files of the families that the text names with the commands of fontspec, into `named`. The last command of a
// family holds
static void face_names_read(LatexFaceNames *named)
{
    // the kinds of the faces in the order of the families: the serif, the sans and the monospace
    static const unsigned int s_kinds[LATEX_FACE_KINDS] = {2u, 0u, 1u};
    const char *const text = s_cli_latex.text;
    const unsigned int length = s_cli_latex.length;
    for (unsigned int command = 0u; command < s_command_count; command += 1u)
    {
        const LayCommand *const row = &s_commands[command];
        if ((row->handler != T_FONTSPEC) || ((unsigned int)row->value >= LATEX_FACE_KINDS))
        {
            continue;
        }
        const unsigned int bytes = (unsigned int)cellul.len(&(CatenaFinitaCfg){.src = row->name, .cap = LATEX_NAME});
        for (unsigned int at = 0u; at < length;)
        {
            const char *const found = cellul.find(&(CatenaFinitaCfg){
                .src = text + at, .cap = length - at, .other = row->name, .other_cap = LATEX_NAME, .other_len = bytes});
            if (found == EMBED_NULL)
            {
                break;
            }
            // a place inside the text is far inside what a word holds
            const unsigned int place = (unsigned int)(found - text);
            at = place + bytes;
            if ((place > 0u) && (text[place - 1u] == '\\') && (latex_name_end(place, length) == at))
            {
                face_family_read(named->name[s_kinds[row->value]], at, length);
            }
        }
    }
}

// the movable cell `cell` released, none where it is EMBED_NULL
static void cell_released(const CarcerMovableEntry *cell)
{
    if (cell != EMBED_NULL)
    {
        (void)g_platform_guard->movable_buf_release(cell, g_preview_owner);
    }
}

int cli_preview_latex_layout(const CliPreviewLatexCfg *args)
{
    CliPreviewItems *const items = args->items;
    // a text the preview sets out is far shorter than four gigabytes. Thus its places are words
    const unsigned int whole_length = (args->length < 0xfffffff0ULL) ? (unsigned int)args->length : 0xfffffff0u;
    // the rules of LaTeX come from the plugin before the join reads the commands that read files
    s_cli_latex.plugin = args->plugin;
    rules_loaded();
    latex_hyphens_loaded();
    latex_pictures_followed();
    // the files that the text reads go in the places of their commands, before the definitions read it
    unsigned int source_length = whole_length;
    char *const joined = latex_joined(args->text, whole_length, args->folder, &source_length);
    const char *const source = (joined != EMBED_NULL) ? joined : args->text;
    latex_definitions_read(source, source_length);
    // the expansion counted, then written into a temporary cell of its size with an end after it
    const unsigned long long expanded_length = latex_expanded(source, source_length, EMBED_NULL);
    char *const expanded = g_platform_guard->temporary_buf_alloc(expanded_length + 1ULL, g_preview_owner);
    if (expanded == EMBED_NULL)
    {
        g_platform_guard->buf_release(joined, g_preview_owner);
        return 0;
    }
    (void)latex_expanded(source, source_length, expanded);
    expanded[expanded_length] = '\0';
    s_cli_latex.text = expanded;
    // the expansion is no longer than the source's bytes and its macros' bodies, far inside a word
    s_cli_latex.length = (unsigned int)expanded_length;
    s_cli_latex.folder = args->folder;
    LatexFaceNames named = {0};
    face_names_read(&named);
    latex_faces_chosen(&named);
    // the first pass reads the labels, then sorts them once, the first of two with one key kept
    s_cli_latex.recording = 1;
    s_cli_latex.labels = 0u;
    s_content_count = 0u;
    // the pass that records measures each footnote's lines again
    s_note_lines_kept = 0u;
    for (unsigned int note = 0u; note < LAY_NOTES; note += 1u)
    {
        s_note_lines[note] = 0u;
    }
    LayLaid recorded = {EMBED_NULL, items->items,      EMBED_NULL,   items->blocks,
                        EMBED_NULL, items->text_bytes, items->height};
    pass_begun(&recorded, 0, args->first_line);
    pass_run();
    s_cli_latex.recording = 0;
    EMBED_CALL(sort_records, SortRecordsCfg, .base = s_cli_latex.label, .count = s_cli_latex.labels,
               .size = EMBED_SIZEOF(s_cli_latex.label[0]), .order = label_order);
    unsigned int kept = 0u;
    for (unsigned int at = 0u; at < s_cli_latex.labels; at += 1u)
    {
        if ((kept == 0u) || (label_order(&s_cli_latex.label[kept - 1u], &s_cli_latex.label[at]) != 0))
        {
            s_cli_latex.label[kept] = s_cli_latex.label[at];
            kept += 1u;
        }
    }
    s_cli_latex.labels = kept;
    // the count pass over the counts the items have, writing nothing
    LayLaid counted = {EMBED_NULL, items->items,      EMBED_NULL,   items->blocks,
                       EMBED_NULL, items->text_bytes, items->height};
    pass_begun(&counted, 0, args->first_line);
    pass_run();
    // The write pass positions into this call's cells, the items carried before copied out of their cells first. The
    // cell holds the most items that the pass had at once. After the blocks it holds their numbers in the order of
    // their lines. The floats that wait go in temporary cells as large as the most that the count pass had at once
    const unsigned int item_room = (s_lay.items_most > counted.items) ? s_lay.items_most : counted.items;
    const unsigned long long item_bytes = CLI_PREVIEW_ITEM_AT(item_room);
    const unsigned long long order_at =
        item_bytes + ((unsigned long long)counted.blocks * EMBED_SIZEOF(CliPreviewBlock));
    const unsigned long long cell_bytes = order_at + ((unsigned long long)counted.blocks * EMBED_SIZEOF(unsigned int));
    const unsigned long long float_item_bytes =
        (unsigned long long)s_lay.float_items_most * EMBED_SIZEOF(CliPreviewItem);
    const unsigned long long float_block_bytes =
        (unsigned long long)s_lay.float_blocks_most * EMBED_SIZEOF(CliPreviewBlock);
    unsigned char *const positioning =
        (cell_bytes != 0ULL) ? g_platform_guard->temporary_buf_alloc(cell_bytes, g_preview_owner) : EMBED_NULL;
    char *const positioning_text = (counted.text_bytes != 0u)
                                       ? g_platform_guard->temporary_buf_alloc(counted.text_bytes, g_preview_owner)
                                       : EMBED_NULL;
    s_float_item = (float_item_bytes != 0ULL) ? g_platform_guard->temporary_buf_alloc(float_item_bytes, g_preview_owner)
                                              : EMBED_NULL;
    s_float_block = (float_block_bytes != 0ULL)
                        ? g_platform_guard->temporary_buf_alloc(float_block_bytes, g_preview_owner)
                        : EMBED_NULL;
    if (((cell_bytes != 0ULL) && (positioning == EMBED_NULL)) ||
        ((counted.text_bytes != 0u) && (positioning_text == EMBED_NULL)) ||
        ((float_item_bytes != 0ULL) && (s_float_item == EMBED_NULL)) ||
        ((float_block_bytes != 0ULL) && (s_float_block == EMBED_NULL)))
    {
        g_platform_guard->buf_release(positioning, g_preview_owner);
        g_platform_guard->buf_release(positioning_text, g_preview_owner);
        g_platform_guard->buf_release(s_float_item, g_preview_owner);
        g_platform_guard->buf_release(s_float_block, g_preview_owner);
        s_float_item = EMBED_NULL;
        s_float_block = EMBED_NULL;
        g_platform_guard->buf_release(expanded, g_preview_owner);
        g_platform_guard->buf_release(joined, g_preview_owner);
        return 0;
    }
    LayLaid positioned = {(CliPreviewItem *)(void *)positioning,
                          items->items,
                          (positioning != EMBED_NULL) ? (CliPreviewBlock *)(void *)(positioning + item_bytes)
                                                      : EMBED_NULL,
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
        (void)g_platform_guard->movable_buf_read(
            &(CarcerMovableCfg){.cell = items->cell,
                                .offset = items->block_at,
                                .dst = positioned.block,
                                .bytes = items->blocks * EMBED_SIZEOF(CliPreviewBlock)});
    }
    if (items->text_bytes != 0u)
    {
        (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){
            .cell = items->text_cell, .offset = 0u, .dst = positioned.text, .bytes = items->text_bytes});
    }
    pass_begun(&positioned, 1, args->first_line);
    pass_run();
    g_platform_guard->buf_release(s_float_item, g_preview_owner);
    g_platform_guard->buf_release(s_float_block, g_preview_owner);
    s_float_item = EMBED_NULL;
    s_float_block = EMBED_NULL;
    // the items in the order of their pages, and the blocks' numbers in the order of their lines
    const unsigned int pages = s_lay.page + 1u;
    const CliPreviewItems sheets = {
        .page_height = px(s_lay.paper_height), .page_gap = px(LAY_PAGE_GAP), .pages = pages};
    const int ordered =
        layout_ordered(&positioned, &sheets,
                       (positioning != EMBED_NULL) ? (unsigned int *)(void *)(positioning + order_at) : EMBED_NULL);
    // the column of pages ends a gap under the last page
    const int foot = px(page_top_of(pages));
    positioned.height = (foot > positioned.height) ? foot : positioned.height;
    // the cells the items are in, written once, the cells they were in before released
    const CarcerMovableEntry *const cell =
        (cell_bytes != 0ULL) ? g_platform_guard->movable_buf_alloc(cell_bytes, g_preview_owner) : EMBED_NULL;
    const CarcerMovableEntry *const text_cell =
        (counted.text_bytes != 0u) ? g_platform_guard->movable_buf_alloc(counted.text_bytes, g_preview_owner)
                                   : EMBED_NULL;
    const int stored = ordered && ((cell_bytes == 0ULL) || (cell != EMBED_NULL)) &&
                       ((counted.text_bytes == 0u) || (text_cell != EMBED_NULL));
    if (stored)
    {
        if (cell != EMBED_NULL)
        {
            (void)g_platform_guard->movable_buf_write(
                &(CarcerMovableCfg){.cell = cell, .offset = 0u, .src = positioning, .bytes = cell_bytes});
        }
        if (text_cell != EMBED_NULL)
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
                                   .pages = pages,
                                   .order_at = order_at};
    }
    else
    {
        cell_released(cell);
        cell_released(text_cell);
    }
    g_platform_guard->buf_release(positioning, g_preview_owner);
    g_platform_guard->buf_release(positioning_text, g_preview_owner);
    g_platform_guard->buf_release(expanded, g_preview_owner);
    g_platform_guard->buf_release(joined, g_preview_owner);
    return stored;
}

// The rules of LaTeX as the typeset section of the text's language plugin gives them. Its tables
// commands and environments hold rows: a name, the action of the engine that it takes, and the values that the action
// reads. Its kernel is the text that LaTeX reads before a document. Its classes and packages hold the text that each
// class and each package reads where the document loads it, in lines of TeX. Its fonts hold the families of the faces
// that the text sets in (preview_latex.c).
//
// The plugins module keeps the plugin's tree. Each read here walks that tree, and keeps none of it

// The read that one walk of a plugin makes. It names the table, and the member of it that the walk reads, EMBED_NULL
// for the table itself. Then the call for each row and its context, and the count of rows passed. Last, the text of the
// lines read, its capacity, and the bytes that the lines take
typedef struct
{
    const char *table;
    const char *name;
    unsigned int name_length;
    void (*each)(const LatexRow *row, void *context);
    void *context;
    unsigned int rows;
    char *out;
    unsigned long long capacity;
    unsigned long long bytes;
} RulesRead;

// the node of the typeset section of `json` that the table `table` is, JSON_NONE where the section has none
static unsigned int rules_table(const Json *json, unsigned int root, const char *table)
{
    char key[LATEX_NAME];
    VerbaLinea line = {key, EMBED_SIZEOF(key), 0ULL};
    mmgr_line_put(&line, "typeset.");
    mmgr_line_put(&line, table);
    if (mmgr_line_finish(&line) == 0ULL)
    {
        return JSON_NONE;
    }
    return EMBED_CALL(plugins_setting_table.setting, PluginsSettingCfg, .json = json, .node = root, .key = key);
}

// the text of the string or the number `node` into `text_out` and `length_out`, empty for any other node
static void rules_text(const Json *json, unsigned int node, const char **text_out, unsigned int *length_out)
{
    *text_out = "";
    *length_out = 0u;
    if ((node == JSON_NONE) ||
        ((json->node[node].type != CFG_JSON_STRING) && (json->node[node].type != CFG_JSON_NUMBER)))
    {
        return;
    }
    *text_out = json->text + json->node[node].text;
    // a text of a plugin's rule is far shorter than four gigabytes
    *length_out = (unsigned int)json->node[node].length;
}

// The member of the object `object` whose key is the name of the read, JSON_NONE where none is
static unsigned int rules_member(const Json *json, unsigned int object, const RulesRead *read)
{
    if ((object == JSON_NONE) || (json->node[object].type != CFG_JSON_OBJECT))
    {
        return JSON_NONE;
    }
    for (unsigned int member = json->node[object].first; member != JSON_NONE; member = json->node[member].next)
    {
        const char *const key = json->text + json->node[member].key;
        if ((cellul.len(&(CatenaFinitaCfg){.src = key, .cap = LATEX_NAME}) == read->name_length) &&
            (memor.cmp(&(MemoriaCfg){.src = key, .other = read->name, .bytes = read->name_length}) == 0))
        {
            return member;
        }
    }
    return JSON_NONE;
}

// each row of the table of the read passed to its call
static void rules_rows_each(const EachPluginCfg *args)
{
    RulesRead *const read = (RulesRead *)args->context;
    const Json *const json = args->plugin->json;
    if (json == EMBED_NULL)
    {
        return;
    }
    const unsigned int table = rules_table(json, args->plugin->root, read->table);
    if ((table == JSON_NONE) || (json->node[table].type != CFG_JSON_ARRAY))
    {
        return;
    }
    for (unsigned int row = json->node[table].first; row != JSON_NONE; row = json->node[row].next)
    {
        if (json->node[row].type != CFG_JSON_ARRAY)
        {
            continue;
        }
        LatexRow made;
        unsigned int cell = json->node[row].first;
        for (unsigned int at = 0u; at < LATEX_ROW_TEXTS; at += 1u)
        {
            rules_text(json, cell, &made.text[at], &made.length[at]);
            cell = (cell != JSON_NONE) ? json->node[cell].next : JSON_NONE;
        }
        read->each(&made, read->context);
        read->rows += 1u;
    }
}

// the lines of the text that the read names written after each other, each with a newline after it
static void rules_lines_each(const EachPluginCfg *args)
{
    RulesRead *const read = (RulesRead *)args->context;
    const Json *const json = args->plugin->json;
    if (json == EMBED_NULL)
    {
        return;
    }
    const unsigned int table = rules_table(json, args->plugin->root, read->table);
    const unsigned int lines = (read->name == EMBED_NULL) ? table : rules_member(json, table, read);
    if ((lines == JSON_NONE) || (json->node[lines].type != CFG_JSON_ARRAY))
    {
        return;
    }
    // The bytes count from 0. The rows go to 1 where the text is there, so that an empty text is not a text that the
    // plugin lacks
    read->bytes = 0ULL;
    for (unsigned int line = json->node[lines].first; line != JSON_NONE; line = json->node[line].next)
    {
        const char *text = EMBED_NULL;
        unsigned int length = 0u;
        rules_text(json, line, &text, &length);
        if ((read->out != EMBED_NULL) && (read->bytes + length + 1ULL <= read->capacity))
        {
            memor.cpy(&(MemoriaCfg){.dst = read->out + read->bytes, .src = text, .bytes = length});
            read->out[read->bytes + length] = '\n';
        }
        read->bytes += (unsigned long long)length + 1ULL;
    }
    read->rows = 1u;
}

static unsigned int latex_rows_read(const LatexRowsCfg *args)
{
    if (s_cli_latex.plugin == EMBED_NULL)
    {
        return 0u;
    }
    RulesRead read = {.table = args->table, .each = args->each, .context = args->context};
    (void)EMBED_CALL(plugins_settings_of_table.of, PluginsSettingsOfCfg, .id = s_cli_latex.plugin,
                     .each = rules_rows_each, .context = &read);
    return read.rows;
}

static int latex_lines_read(const LatexLinesCfg *args)
{
    *args->bytes_out = 0ULL;
    if (s_cli_latex.plugin == EMBED_NULL)
    {
        return 0;
    }
    RulesRead read = {.table = args->table,
                      .name = args->name,
                      .name_length = args->name_length,
                      .out = args->out,
                      .capacity = args->capacity};
    (void)EMBED_CALL(plugins_settings_of_table.of, PluginsSettingsOfCfg, .id = s_cli_latex.plugin,
                     .each = rules_lines_each, .context = &read);
    *args->bytes_out = read.bytes;
    return read.rows != 0u;
}

// the folder of the plugin passed, copied into the text of the context, where it has one that fits
static void rules_folder_each(const EachPluginCfg *args)
{
    char *const folder = (char *)args->context;
    folder[0] = '\0';
    if (args->plugin->folder == EMBED_NULL)
    {
        return;
    }
    VerbaLinea line = {folder, PATH_MAX_LEN, 0ULL};
    mmgr_line_put(&line, args->plugin->folder);
    if (mmgr_line_finish(&line) == 0ULL)
    {
        folder[0] = '\0';
    }
}

static int latex_plugin_folder(char *folder_out)
{
    folder_out[0] = '\0';
    if (s_cli_latex.plugin != EMBED_NULL)
    {
        (void)EMBED_CALL(plugins_settings_of_table.of, PluginsSettingsOfCfg, .id = s_cli_latex.plugin,
                         .each = rules_folder_each, .context = folder_out);
    }
    return folder_out[0] != '\0';
}

// The LaTeX preview's font files, as the plugin of the text names them, each read whole once.
// cli_raster.c gives the shape of the read. The file's bytes go in a cell of its size and the slack. The ranges of its
// cmap go in a cell of their own. A file past FONT_BYTES goes unread.
//
// The stamp of the plugin's fonts gives the shape of the choice, as the stamp of a grammar gives it in
// plugins_grammar.c. Each layout stamps the rows of the fonts and the folder of the plugin. A stamp that changed finds
// the paths again and lets go of the files read

// One file: whether the call looked for its path, the path, and its bytes and their count. Then the ranges of its
// cmap, and the font read from them. Then the character of each glyph, 0 for a glyph that the cmap does not reach.
// `has` is 1 where the read succeeded
typedef struct
{
    int looked;
    char path[PATH_MAX_LEN];
    const unsigned char *data;
    unsigned long long size;
    unsigned int (*ranges)[3];
    Font font;
    unsigned int *characters;
    int has;
    int read;
} LatexFile;

static LatexFile s_faces_files[LATEX_FILES];

// The kinds of face, each the table of the plugin's fonts that names its families. Their order is that of the files:
// the sans, the monospace, the serif and the math face
static const char *const s_kinds[4] = {"fonts.sans", "fonts.mono", "fonts.serif", "fonts.math"};

// The choice: the stamp of the rows and the folder of its plugin, whether a layout made it, and how many times it
// changed
static unsigned long long s_stamp;
static int s_chosen;
static unsigned int s_changes;

// One walk of the rows of a kind. It holds the folder of the plugin, the first file of the kind and its count of
// styles. Then whether the walk found a family of the kind, and the stamp of the rows so far
typedef struct
{
    const char *folder;
    unsigned int first;
    unsigned int styles;
    int found;
    unsigned long long stamp;
} FacesWalk;

// the stamp of `stamp` carried over `count` bytes of `text`, as plugins_grammar.c stamps a grammar
static unsigned long long faces_stamped(unsigned long long stamp, const char *text, unsigned long long count)
{
    for (unsigned long long at = 0ULL; at < count; at += 1ULL)
    {
        stamp = (stamp ^ (unsigned char)text[at]) * 0x100000001b3ULL;
    }
    return stamp;
}

// each name of the row carried into the stamp of the walk, a zero after each
static void faces_row_stamped(const LatexRow *row, void *context)
{
    FacesWalk *const walk = (FacesWalk *)context;
    for (unsigned int at = 0u; at < LATEX_ROW_TEXTS; at += 1u)
    {
        walk->stamp = faces_stamped(walk->stamp, row->text[at], row->length[at]);
        walk->stamp = faces_stamped(walk->stamp, "", 1ULL);
    }
}

// 1 where `path` names a file
static int faces_file_is(const char *path)
{
    unsigned long long size = 0ULL;
    return (path[0] != '\0') &&
           EMBED_CALL(path_size_internal.file_size, PathSizeCtx, .path = path, .size_pointer = &size);
}

// `name` after `folder` and a slash into `path_out` of PATH_MAX_LEN: 1 where the file is there
static int faces_under(const char *folder, const char *name, char *path_out)
{
    path_out[0] = '\0';
    if ((folder == EMBED_NULL) || (folder[0] == '\0'))
    {
        return 0;
    }
    VerbaLinea line = {path_out, PATH_MAX_LEN, 0ULL};
    mmgr_line_put(&line, folder);
    mmgr_line_ch(&line, '/');
    mmgr_line_put(&line, name);
    if ((mmgr_line_finish(&line) == 0ULL) || !faces_file_is(path_out))
    {
        path_out[0] = '\0';
        return 0;
    }
    return 1;
}

// The path of the file that `length` bytes of `text` name into `path_out` of PATH_MAX_LEN: 1, or 0 and empty where
// no file is there. A name with a slash is a path: whole where it starts at a root or a drive. Else it is from the
// folder of the plugin, then from the tree's top. Any other name is a file in the folder of the plugin, or in the
// system's font folders
static int faces_named(const char *folder, const char *text, unsigned int length, char *path_out)
{
    path_out[0] = '\0';
    char name[PATH_MAX_LEN];
    if ((length == 0u) || (length >= EMBED_SIZEOF(name)))
    {
        return 0;
    }
    memor.cpy(&(MemoriaCfg){.dst = name, .src = text, .bytes = length});
    name[length] = '\0';
    // a name of fewer than PATH_MAX_LEN bytes. Its span is thus inside a word
    const unsigned int slash =
        (unsigned int)cellul.span_not(&(CatenaFinitaCfg){.src = name, .cap = length, .other = "/\\"});
    if (slash >= length)
    {
        if (faces_under(folder, name, path_out))
        {
            return 1;
        }
        const char *const family[1][4] = {{name, "", "", ""}};
        char paths[4][PATH_MAX_LEN];
        EMBED_CALL(font_families.find, FontFamiliesCfg, .families = family, .count = 1u, .paths = paths);
        memor.cpy(&(MemoriaCfg){.dst = path_out, .src = paths[0], .bytes = PATH_MAX_LEN});
        return path_out[0] != '\0';
    }
    if ((slash == 0u) || ((length > 1u) && (name[1] == ':')))
    {
        memor.cpy(&(MemoriaCfg){.dst = path_out, .src = name, .bytes = length + 1u});
    }
    else if (!faces_under(folder, name, path_out))
    {
        char tree[PATH_MAX_LEN];
        char why[ERR_MSG_MAX_LEN];
        VerbaLinea err_msg = {why, EMBED_SIZEOF(why), 0ULL};
        if (EMBED_CALL(tree_internal.tree_find, TreeCtx, .tree = tree))
        {
            EMBED_CALL(root_internal.full, JupyterRootCtx, .root = tree, .err_msg = &err_msg, .relative = name,
                       .joined = path_out);
        }
    }
    if (!faces_file_is(path_out))
    {
        path_out[0] = '\0';
        return 0;
    }
    return 1;
}

// The row's family taken for the kind of the walk, where no family before it was. Its regular file must be there. A
// style whose file is not there keeps an empty path
static void faces_row_found(const LatexRow *row, void *context)
{
    FacesWalk *const walk = (FacesWalk *)context;
    if (walk->found || !faces_named(walk->folder, row->text[0], row->length[0], s_faces_files[walk->first].path))
    {
        return;
    }
    walk->found = 1;
    for (unsigned int style = 1u; style < walk->styles; style += 1u)
    {
        (void)faces_named(walk->folder, row->text[style], row->length[style], s_faces_files[walk->first + style].path);
    }
}

// The paths of each kind found, first among the plugin's families. A kind that the plugin names none of takes the
// system's own. Those are the sans and the monospace that the window finds, and the math face of the tree. A serif
// that no family gives falls back to the sans when a caller asks for the file. A family of `named` comes first. The
// symbol face is the system's, and no plugin names it
static void faces_paths_found(const char *folder, const LatexFaceNames *named)
{
    char symbol[4][PATH_MAX_LEN];
    EMBED_CALL(font_families.symbol, FontFamiliesCfg, .paths = symbol);
    memor.cpy(&(MemoriaCfg){
        .dst = s_faces_files[LATEX_FILE_SYMBOL].path, .src = symbol[0], .bytes = EMBED_SIZEOF(symbol[0])});
    s_faces_files[LATEX_FILE_SYMBOL].looked = 1;
    for (unsigned int kind = 0u; kind < 4u; kind += 1u)
    {
        FacesWalk walk = {folder, kind * 4u, (kind == 3u) ? 1u : 4u, 0, 0ULL};
        for (unsigned int style = 0u; style < walk.styles; style += 1u)
        {
            s_faces_files[walk.first + style].path[0] = '\0';
            s_faces_files[walk.first + style].looked = 1;
        }
        for (unsigned int style = 0u; (named != EMBED_NULL) && (kind < LATEX_FACE_KINDS) && (style < 4u); style += 1u)
        {
            const char *const name = named->name[kind][style];
            const unsigned int length =
                (unsigned int)cellul.len(&(CatenaFinitaCfg){.src = name, .cap = LATEX_FACE_NAME});
            const int there = ((style == 0u) || walk.found) &&
                              faces_named(folder, name, length, s_faces_files[walk.first + style].path);
            walk.found = walk.found || there;
        }
        (void)latex_rows_read(&(LatexRowsCfg){.table = s_kinds[kind], .each = faces_row_found, .context = &walk});
        if (walk.found || (kind == 2u))
        {
            continue;
        }
        char paths[4][PATH_MAX_LEN];
        if (kind == 3u)
        {
            (void)faces_named(EMBED_NULL, LATEX_MATH_FACE_PATH, EMBED_SIZEOF(LATEX_MATH_FACE_PATH) - 1u, paths[0]);
        }
        else if (kind == 0u)
        {
            EMBED_CALL(font_families.sans, FontFamiliesCfg, .paths = paths);
        }
        else
        {
            EMBED_CALL(font_families.monospace, FontFamiliesCfg, .paths = paths);
        }
        for (unsigned int style = 0u; style < walk.styles; style += 1u)
        {
            memor.cpy(&(MemoriaCfg){
                .dst = s_faces_files[walk.first + style].path, .src = paths[style], .bytes = EMBED_SIZEOF(paths[0])});
        }
    }
}

// the paths of the files found, where no layout chose them yet: the system's own
static void faces_paths(unsigned int file)
{
    if (!s_faces_files[file].looked)
    {
        faces_paths_found(EMBED_NULL, EMBED_NULL);
    }
}

// each file read let go, its path and its read forgotten
static void faces_released(void)
{
    for (unsigned int file = 0u; file < LATEX_FILES; file += 1u)
    {
        LatexFile *const one = &s_faces_files[file];
        g_platform_guard->buf_release(one->characters, g_preview_owner);
        g_platform_guard->buf_release(one->ranges, g_preview_owner);
        g_platform_guard->buf_release((void *)one->data, g_preview_owner);
        *one = (LatexFile){0};
    }
}

void latex_faces_chosen(const LatexFaceNames *named)
{
    char folder[PATH_MAX_LEN];
    (void)latex_plugin_folder(folder);
    FacesWalk walk = {folder, 0u, 0u, 0, 0xcbf29ce484222325ULL};
    walk.stamp =
        faces_stamped(walk.stamp, folder, cellul.len(&(CatenaFinitaCfg){.src = folder, .cap = EMBED_SIZEOF(folder)}));
    for (unsigned int kind = 0u; kind < 4u; kind += 1u)
    {
        walk.stamp = faces_stamped(walk.stamp, s_kinds[kind],
                                   1ULL + cellul.len(&(CatenaFinitaCfg){.src = s_kinds[kind], .cap = LATEX_NAME}));
        (void)latex_rows_read(&(LatexRowsCfg){.table = s_kinds[kind], .each = faces_row_stamped, .context = &walk});
    }
    for (unsigned int kind = 0u; kind < LATEX_FACE_KINDS; kind += 1u)
    {
        for (unsigned int style = 0u; style < 4u; style += 1u)
        {
            const char *const name = named->name[kind][style];
            walk.stamp = faces_stamped(walk.stamp, name,
                                       1ULL + cellul.len(&(CatenaFinitaCfg){.src = name, .cap = LATEX_FACE_NAME - 1u}));
        }
    }
    if (s_chosen && (walk.stamp == s_stamp))
    {
        return;
    }
    faces_released();
    faces_paths_found(folder, named);
    s_stamp = walk.stamp;
    s_chosen = 1;
    s_changes += 1u;
}

void latex_faces_of(const char *plugin)
{
    static const LatexFaceNames s_none;
    // the plugin of the last text comes back after the choice
    const char *const before = s_cli_latex.plugin;
    s_cli_latex.plugin = plugin;
    latex_faces_chosen(&s_none);
    s_cli_latex.plugin = before;
}

unsigned int latex_faces_changes(void)
{
    return s_changes;
}

const char *latex_file_path(unsigned int file)
{
    if (file >= LATEX_FILES)
    {
        return "";
    }
    faces_paths(file);
    return s_faces_files[file].path;
}

// The character of each glyph of the file `one`, from the ranges of its cmap, in a cell taken at its count of
// glyphs. A glyph that two characters reach keeps the first. The program keeps it with the file. A ligature and an old
// style figure come back from GSUB as glyphs, and the layout places characters
static void faces_characters(LatexFile *one)
{
    const Font *const font = &one->font;
    if (!one->has || (font->glyphs == 0u))
    {
        return;
    }
    unsigned int *const characters =
        g_platform_guard->persistent_buf_alloc(font->glyphs * EMBED_SIZEOF(unsigned int), g_preview_owner);
    if (characters == EMBED_NULL)
    {
        return;
    }
    memor.set(&(MemoriaCfg){.dst = characters, .val = 0, .bytes = font->glyphs * EMBED_SIZEOF(unsigned int)});
    for (unsigned int range = 0u; range < font->ranges; range += 1u)
    {
        const unsigned int first = font->range[range][0];
        const unsigned int last = font->range[range][1];
        for (unsigned int code = first; (code <= last) && (code >= first); code += 1u)
        {
            const unsigned int glyph = (font->range[range][2] + (code - first)) & 0xffffu;
            if ((glyph < font->glyphs) && (characters[glyph] == 0u))
            {
                characters[glyph] = code;
            }
        }
    }
    one->characters = characters;
}

// The file `file` read whole, where the call did not read it before. The program keeps it on the persistent tier: each
// layout and each PDF of the program reads from it, and no call holds its lifetime
static void faces_read(unsigned int file)
{
    LatexFile *const one = &s_faces_files[file];
    if (one->read)
    {
        return;
    }
    one->read = 1;
    faces_paths(file);
    unsigned long long size = 0ULL;
    unsigned char *data =
        ((one->path[0] != '\0') &&
         EMBED_CALL(path_size_internal.file_size, PathSizeCtx, .path = one->path, .size_pointer = &size) &&
         (size <= FONT_BYTES))
            ? g_platform_guard->persistent_buf_alloc(size + FILE_SLACK, g_preview_owner)
            : EMBED_NULL;
    if ((data == EMBED_NULL) || !EMBED_CALL(path_from_internal.file_read_at, PathFromCtx, .path = one->path,
                                            .from = 0ULL, .bytes_bytes = data, .count_u64 = size, .got = &size))
    {
        g_platform_guard->buf_release(data, g_preview_owner);
        return;
    }
    memor.set(&(MemoriaCfg){.dst = data + size, .val = 0, .bytes = FILE_SLACK});
    unsigned int (*const ranges)[3] =
        g_platform_guard->persistent_buf_alloc(FONT_RANGES * EMBED_SIZEOF(unsigned int[3]), g_preview_owner);
    if (ranges == EMBED_NULL)
    {
        g_platform_guard->buf_release(data, g_preview_owner);
        return;
    }
    one->data = data;
    one->size = size;
    one->ranges = ranges;
    one->has =
        EMBED_CALL(font_data.read, FontDataCfg, .font_out = &one->font, .data = data, .size = size, .ranges = ranges);
    faces_characters(one);
}

// 1 where the file `file` holds a font
static int faces_has(unsigned int file)
{
    if (file >= LATEX_FILES)
    {
        return 0;
    }
    faces_read(file);
    return s_faces_files[file].has;
}

unsigned int latex_file_of(unsigned int face, unsigned int flags)
{
    if (face == CLI_PREVIEW_FACE_MATH)
    {
        return faces_has(LATEX_FILE_MATH) ? LATEX_FILE_MATH : LATEX_FILES;
    }
    if (face == CLI_PREVIEW_FACE_SYMBOL)
    {
        return faces_has(LATEX_FILE_SYMBOL) ? LATEX_FILE_SYMBOL : LATEX_FILES;
    }
    const unsigned int first = (face == CLI_PREVIEW_FACE_CODE)    ? LATEX_FILE_CODE
                               : (face == CLI_PREVIEW_FACE_SERIF) ? LATEX_FILE_SERIF
                                                                  : LATEX_FILE_SANS;
    const unsigned int style =
        (((flags & CLI_PREVIEW_BOLD) != 0u) ? 1u : 0u) + (((flags & CLI_PREVIEW_ITALIC) != 0u) ? 2u : 0u);
    if (faces_has(first + style))
    {
        return first + style;
    }
    // the window's faces fall back so: bold italic to bold, and every style to the regular
    if ((style == 3u) && faces_has(first + 1u))
    {
        return first + 1u;
    }
    if (faces_has(first))
    {
        return first;
    }
    // where the system holds no serif, the window draws the serif's runs in the sans, and the layout measures them so
    return (face == CLI_PREVIEW_FACE_SERIF) ? latex_file_of(CLI_PREVIEW_FACE_SANS, flags) : LATEX_FILES;
}

const Font *latex_file_font(unsigned int file)
{
    return faces_has(file) ? &s_faces_files[file].font : EMBED_NULL;
}

const unsigned char *latex_file_bytes(unsigned int file, unsigned long long *size_out)
{
    *size_out = faces_has(file) ? s_faces_files[file].size : 0ULL;
    return faces_has(file) ? s_faces_files[file].data : EMBED_NULL;
}

int latex_file_advance(unsigned int file, unsigned int code, unsigned int size, int *advance_out)
{
    const Font *const font = latex_file_font(file);
    if (font == EMBED_NULL)
    {
        return 0;
    }
    const unsigned int glyph = EMBED_CALL(font_character.glyph, FontCfg, .font = font, .character = code);
    if ((glyph == 0u) && (code != 0u))
    {
        return 0;
    }
    // an advance in font units is below 65536, and a size is a few hundred, far inside a long long
    const float advance = EMBED_CALL(font_glyph_table.advance, FontGlyphCfg, .font = font, .glyph = glyph);
    const long long units = (font->units > 0.0f) ? (long long)font->units : 1000LL;
    const long long thousandths = ((long long)advance * 1000LL * (long long)size) + (units / 2LL);
    // the advance of one glyph is far inside an int
    *advance_out = (int)(thousandths / units);
    return 1;
}

int latex_file_kern(unsigned int file, unsigned int left, unsigned int right, unsigned int size)
{
    const Font *const font = latex_file_font(file);
    if ((font == EMBED_NULL) || (font->kern.count == 0u))
    {
        return 0;
    }
    const unsigned int first = EMBED_CALL(font_character.glyph, FontCfg, .font = font, .character = left);
    const unsigned int second = EMBED_CALL(font_character.glyph, FontCfg, .font = font, .character = right);
    if ((first == 0u) || (second == 0u))
    {
        return 0;
    }
    const int kern = EMBED_CALL(font_pair.kern, FontPairCfg, .font = font, .left = first, .right = second);
    const long long units = (font->units > 0.0f) ? (long long)font->units : 1000LL;
    // a kern in font units is a 16 bit number, and a size is a few hundred, far inside a long long
    const long long thousandths = (long long)kern * 1000LL * (long long)size;
    const long long half = (thousandths < 0LL) ? -(units / 2LL) : (units / 2LL);
    // the kern of one pair is far inside an int
    return (int)((thousandths + half) / units);
}

unsigned int latex_file_ligature(unsigned int file, const unsigned int *codes, unsigned int count)
{
    const Font *const font = latex_file_font(file);
    if ((font == EMBED_NULL) || (font->ligature.count == 0u) || (s_faces_files[file].characters == EMBED_NULL) ||
        (count > LATEX_LIGATURE_LONGEST))
    {
        return 0u;
    }
    unsigned int glyphs[LATEX_LIGATURE_LONGEST];
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        glyphs[at] = EMBED_CALL(font_character.glyph, FontCfg, .font = font, .character = codes[at]);
        if (glyphs[at] == 0u)
        {
            return 0u;
        }
    }
    const unsigned int joined =
        EMBED_CALL(font_join.ligature, FontLigatureCfg, .font = font, .glyphs = glyphs, .count = count);
    return ((joined != 0u) && (joined < font->glyphs)) ? s_faces_files[file].characters[joined] : 0u;
}

unsigned int latex_file_ligature_parts(unsigned int file, unsigned int code, unsigned int *codes_out)
{
    const Font *const font = latex_file_font(file);
    if ((font == EMBED_NULL) || (font->ligature.count == 0u) || (s_faces_files[file].characters == EMBED_NULL))
    {
        return 0u;
    }
    const unsigned int glyph = EMBED_CALL(font_character.glyph, FontCfg, .font = font, .character = code);
    unsigned int parts[LATEX_LIGATURE_LONGEST];
    const unsigned int count = (glyph != 0u) ? EMBED_CALL(font_join.parts, FontPartsCfg, .font = font, .glyph = glyph,
                                                          .parts_out = parts, .capacity = LATEX_LIGATURE_LONGEST)
                                             : 0u;
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        codes_out[at] = (parts[at] < font->glyphs) ? s_faces_files[file].characters[parts[at]] : 0u;
        if (codes_out[at] == 0u)
        {
            return 0u;
        }
    }
    return count;
}

// The character of the glyph `changed` that a feature gives for the glyph `glyph` of the character `code` in the file
// `file`. Where the feature changes nothing, or where no character reaches the glyph, `code` stays
static unsigned int file_changed(unsigned int file, unsigned int code, unsigned int glyph, unsigned int changed)
{
    const unsigned int shown = (changed < latex_file_font(file)->glyphs) ? s_faces_files[file].characters[changed] : 0u;
    return ((glyph != 0u) && (changed != glyph) && (shown != 0u)) ? shown : code;
}

unsigned int latex_file_oldstyle(unsigned int file, unsigned int code)
{
    const Font *const font = latex_file_font(file);
    if ((font == EMBED_NULL) || (font->oldstyle.count == 0u) || (s_faces_files[file].characters == EMBED_NULL))
    {
        return code;
    }
    const unsigned int glyph = EMBED_CALL(font_character.glyph, FontCfg, .font = font, .character = code);
    return file_changed(file, code, glyph,
                        EMBED_CALL(font_figure.oldstyle, FontGlyphCfg, .font = font, .glyph = glyph));
}

unsigned int latex_file_smallcap(unsigned int file, unsigned int code)
{
    const Font *const font = latex_file_font(file);
    if ((font == EMBED_NULL) || (font->smallcaps.count == 0u) || (s_faces_files[file].characters == EMBED_NULL))
    {
        return code;
    }
    const unsigned int glyph = EMBED_CALL(font_character.glyph, FontCfg, .font = font, .character = code);
    return file_changed(file, code, glyph,
                        EMBED_CALL(font_figure.smallcap, FontGlyphCfg, .font = font, .glyph = glyph));
}

unsigned int latex_file_plain(unsigned int file, unsigned int code)
{
    // the features change characters below U+0250, the end of the Latin letters, into characters of private use
    if ((code < 0xe000u) || (code > 0xf8ffu))
    {
        return code;
    }
    for (unsigned int plain = 0x21u; plain < 0x250u; plain += 1u)
    {
        if ((latex_file_oldstyle(file, plain) == code) || (latex_file_smallcap(file, plain) == code))
        {
            return plain;
        }
    }
    return code;
}

void latex_file_ink(unsigned int file, unsigned int code, unsigned int size, int *top_out, int *foot_out)
{
    *top_out = 0;
    *foot_out = 0;
    const Font *const font = latex_file_font(file);
    if (font == EMBED_NULL)
    {
        return;
    }
    const unsigned int glyph = EMBED_CALL(font_character.glyph, FontCfg, .font = font, .character = code);
    unsigned long long from = 0ULL;
    unsigned long long to = 0ULL;
    if (!EMBED_CALL(font_glyph_table.glyph_range, FontGlyphCfg, .font = font, .glyph = glyph, .from = &from,
                    .to = &to) ||
        (to <= from + 10ULL))
    {
        return;
    }
    // a glyph's header holds its contours, then its least x and y, then its most x and y
    const int least_y = EMBED_CALL(font_at.i16, FontAtCfg, .font = font, .at = from + 4ULL);
    const int most_y = EMBED_CALL(font_at.i16, FontAtCfg, .font = font, .at = from + 8ULL);
    const long long units = (font->units > 0.0f) ? (long long)font->units : 1000LL;
    // a coordinate in font units is a 16 bit number, and a size is a few hundred, far inside a long long
    *top_out = (int)(((long long)most_y * 1000LL * (long long)size) / units);
    *foot_out = (int)(((long long)least_y * 1000LL * (long long)size) / units);
}

// The places where TeX hyphenates a word, by the method of F. M. Liang. The language plugin gives the
// patterns and the exceptions in the table hyphenation of its typeset section.
//
// A pattern is a run of letters with a level at each place between them. A period stands for an end of the word. Each
// pattern that a word holds gives its levels to the word's places, and the highest level at a place stays. An odd level
// lets a hyphen go there, and an even one forbids it. A word of the exceptions takes its own hyphens instead

// The bounds of the tables: the patterns, the letters of one with its periods, and the exceptions. A pattern past them
// does not go in
#define HYPHEN_PATTERNS 5120u
#define HYPHEN_PATTERN_LETTERS 16u
#define HYPHEN_EXCEPTIONS 512u

// The fewest letters before a hyphen and after it, as \lefthyphenmin and \righthyphenmin set them for English
#define HYPHEN_LEFT 2u
#define HYPHEN_RIGHT 3u

// one pattern: its letters with zeros after them, and the level before each letter and after the last
typedef struct
{
    char letters[HYPHEN_PATTERN_LETTERS];
    unsigned char level[HYPHEN_PATTERN_LETTERS + 1u];
} HyphenPattern;

// one word of the exceptions: its letters with zeros after them, and a bit for each count of letters before a hyphen
typedef struct
{
    char letters[LATEX_HYPHEN_LETTERS + 1u];
    unsigned long long hyphens;
} HyphenException;

// The patterns in the order of their letters. Then the exceptions, how many of them come from the plugin, and whether
// they are in the order of their letters
static HyphenPattern s_patterns[HYPHEN_PATTERNS];
static unsigned int s_pattern_count;
static HyphenException s_exceptions[HYPHEN_EXCEPTIONS];
static unsigned int s_exception_count;
static unsigned int s_exceptions_loaded;
static int s_exceptions_sorted;

// two patterns in the order of the bytes of their letters
static int pattern_order(const void *one, const void *other)
{
    const embed_iword order = memor.cmp(&(MemoriaCfg){.src = one, .other = other, .bytes = HYPHEN_PATTERN_LETTERS});
    return (order > 0) - (order < 0);
}

// two exceptions in the order of the bytes of their letters
static int exception_order(const void *one, const void *other)
{
    const embed_iword order = memor.cmp(&(MemoriaCfg){.src = one, .other = other, .bytes = LATEX_HYPHEN_LETTERS + 1u});
    return (order > 0) - (order < 0);
}

// the pattern in the `length` bytes `text` put after the patterns, a digit the level of the place before its next
// letter
static void pattern_put(const char *text, unsigned int length)
{
    HyphenPattern made = {{0}, {0u}};
    unsigned int letters = 0u;
    for (unsigned int at = 0u; at < length; at += 1u)
    {
        if ((text[at] >= '0') && (text[at] <= '9'))
        {
            // a level is one digit
            made.level[letters] = (unsigned char)(text[at] - '0');
            continue;
        }
        if (letters >= HYPHEN_PATTERN_LETTERS)
        {
            return;
        }
        made.letters[letters] = text[at];
        letters += 1u;
    }
    if ((letters == 0u) || (s_pattern_count >= HYPHEN_PATTERNS))
    {
        return;
    }
    s_patterns[s_pattern_count] = made;
    s_pattern_count += 1u;
}

// the word in the `length` bytes `text` put after the exceptions, each - in it a place for a hyphen
static void exception_put(const char *text, unsigned int length)
{
    HyphenException made = {{0}, 0ULL};
    unsigned int letters = 0u;
    for (unsigned int at = 0u; at < length; at += 1u)
    {
        if (text[at] == '-')
        {
            made.hyphens |= 1ULL << letters;
            continue;
        }
        if (letters >= LATEX_HYPHEN_LETTERS)
        {
            return;
        }
        const int capital = (text[at] >= 'A') && (text[at] <= 'Z');
        // the small letter is 32 past the capital, inside a byte
        made.letters[letters] = capital ? (char)(text[at] + 32) : text[at];
        letters += 1u;
    }
    if ((letters == 0u) || (s_exception_count >= HYPHEN_EXCEPTIONS))
    {
        return;
    }
    s_exceptions[s_exception_count] = made;
    s_exception_count += 1u;
    s_exceptions_sorted = 0;
}

// each run of `length` bytes of `text` between blanks given to `put`
static void words_put(const char *text, unsigned long long length, void (*put)(const char *text, unsigned int length))
{
    static const char s_blanks[] = " \t\n";
    for (unsigned long long at = 0ULL; at < length;)
    {
        const unsigned long long start =
            at + cellul.span(&(CatenaFinitaCfg){.src = text + at, .cap = length - at, .other = s_blanks});
        const unsigned long long end =
            start + cellul.span_not(&(CatenaFinitaCfg){.src = text + start, .cap = length - start, .other = s_blanks});
        if (end > start)
        {
            // a run of the text is far inside a word
            put(text + start, (unsigned int)(end - start));
        }
        at = end;
    }
}

// the member `name` of the plugin's table hyphenation, each run between its blanks given to `put`
static void member_loaded(const char *name, unsigned int name_length,
                          void (*put)(const char *text, unsigned int length))
{
    unsigned long long bytes = 0ULL;
    LatexLinesCfg read = {
        .table = "hyphenation", .name = name, .name_length = name_length, .out = EMBED_NULL, .bytes_out = &bytes};
    if (!latex_lines_read(&read) || (bytes == 0ULL))
    {
        return;
    }
    char *const text = g_platform_guard->temporary_buf_alloc(bytes, g_preview_owner);
    if (text == EMBED_NULL)
    {
        return;
    }
    read.out = text;
    read.capacity = bytes;
    if (latex_lines_read(&read))
    {
        words_put(text, bytes, put);
    }
    g_platform_guard->buf_release(text, g_preview_owner);
}

static void latex_hyphens_loaded(void)
{
    s_pattern_count = 0u;
    s_exception_count = 0u;
    member_loaded("patterns", 8u, pattern_put);
    member_loaded("exceptions", 10u, exception_put);
    s_exceptions_loaded = s_exception_count;
    s_exceptions_sorted = 0;
    int sorted = 1;
    for (unsigned int at = 1u; sorted && (at < s_pattern_count); at += 1u)
    {
        sorted = pattern_order(&s_patterns[at - 1u], &s_patterns[at]) <= 0;
    }
    if (!sorted)
    {
        EMBED_CALL(sort_records, SortRecordsCfg, .base = s_patterns, .count = s_pattern_count,
                   .size = EMBED_SIZEOF(s_patterns[0]), .order = pattern_order);
    }
}

static void latex_hyphens_begun(void)
{
    // the exceptions of the text go. Where a search sorted them among the plugin's, the plugin gives its own again
    if (s_exception_count == s_exceptions_loaded)
    {
        return;
    }
    s_exception_count = 0u;
    member_loaded("exceptions", 10u, exception_put);
    s_exceptions_loaded = s_exception_count;
    s_exceptions_sorted = 0;
}

static void latex_hyphens_put(const char *text, unsigned int length)
{
    words_put(text, length, exception_put);
}

// The first pattern from `low` to before `high` whose letter `place` is `letter` or past it. The patterns there share
// the letters before that place, and are in the order of the letter there
static unsigned int pattern_from(unsigned int low, unsigned int high, unsigned int place, unsigned int letter)
{
    while (low < high)
    {
        const unsigned int middle = low + ((high - low) / 2u);
        if ((unsigned char)s_patterns[middle].letters[place] < letter)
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

// the exception of the `length` letters `word`, or EMBED_NULL
static const HyphenException *exception_of(const char *word, unsigned int length)
{
    if (!s_exceptions_sorted)
    {
        EMBED_CALL(sort_records, SortRecordsCfg, .base = s_exceptions, .count = s_exception_count,
                   .size = EMBED_SIZEOF(s_exceptions[0]), .order = exception_order);
        s_exceptions_sorted = 1;
    }
    HyphenException asked = {{0}, 0ULL};
    memor.cpy(&(MemoriaCfg){.dst = asked.letters, .src = word, .bytes = length});
    unsigned int low = 0u;
    unsigned int high = s_exception_count;
    while (low < high)
    {
        const unsigned int middle = low + ((high - low) / 2u);
        const int order = exception_order(&s_exceptions[middle], &asked);
        if (order == 0)
        {
            return &s_exceptions[middle];
        }
        low = (order < 0) ? middle + 1u : low;
        high = (order < 0) ? high : middle;
    }
    return EMBED_NULL;
}

static unsigned long long latex_hyphens_of(const char *word, unsigned int length)
{
    if ((length < HYPHEN_LEFT + HYPHEN_RIGHT) || (length > LATEX_HYPHEN_LETTERS))
    {
        return 0ULL;
    }
    // the places with HYPHEN_LEFT letters before them and HYPHEN_RIGHT after them
    const unsigned long long inside = ((1ULL << (length - HYPHEN_RIGHT + 1u)) - 1ULL) & ~((1ULL << HYPHEN_LEFT) - 1ULL);
    const HyphenException *const exception = exception_of(word, length);
    if (exception != EMBED_NULL)
    {
        return exception->hyphens & inside;
    }
    // the word between two periods, and the level before each byte of it
    char dotted[LATEX_HYPHEN_LETTERS + 2u];
    unsigned char level[LATEX_HYPHEN_LETTERS + 3u] = {0u};
    dotted[0] = '.';
    memor.cpy(&(MemoriaCfg){.dst = dotted + 1u, .src = word, .bytes = length});
    dotted[length + 1u] = '.';
    const unsigned int whole = length + 2u;
    for (unsigned int start = 0u; start < whole; start += 1u)
    {
        // each letter narrows the patterns to those that hold it. The shortest of them comes first
        unsigned int low = 0u;
        unsigned int high = s_pattern_count;
        for (unsigned int place = 0u; (place < HYPHEN_PATTERN_LETTERS) && (start + place < whole); place += 1u)
        {
            const unsigned int letter = (unsigned char)dotted[start + place];
            low = pattern_from(low, high, place, letter);
            high = pattern_from(low, high, place, letter + 1u);
            if (low == high)
            {
                break;
            }
            const HyphenPattern *const held = &s_patterns[low];
            if ((place + 1u < HYPHEN_PATTERN_LETTERS) && (held->letters[place + 1u] != '\0'))
            {
                continue;
            }
            for (unsigned int at = 0u; at <= place + 1u; at += 1u)
            {
                level[start + at] = (held->level[at] > level[start + at]) ? held->level[at] : level[start + at];
            }
        }
    }
    unsigned long long hyphens = 0ULL;
    for (unsigned int letters = HYPHEN_LEFT; letters + HYPHEN_RIGHT <= length; letters += 1u)
    {
        // the period moves each place of the word one past its count of letters
        hyphens |= ((level[letters + 1u] & 1u) != 0u) ? (1ULL << letters) : 0ULL;
    }
    return hyphens & inside;
}

// A LaTeX text with its own macros expanded, before the layout reads it. A first walk reads each
// definition of the text into a table, sorted once by name. The later of two definitions of a name wins. A second walk
// writes the text with each use of a macro in its place, its arguments in the places of its parameters.
//
// The options of a class and of a package work as LaTeX's do. The join marks the text of each class and package with
// its name and the options of its command. `\DeclareOption` keeps the code of an option of the file that the walk is
// in. `\ExecuteOptions` runs the code of each option that it names. `\ProcessOptions` runs the code of each option that
// the file declares and takes, in the order of the declarations. A file takes its own options, the options of the
// class, and the options that `\PassOptionsToPackage` and `\PassOptionsToClass` pass to it.
//
// `\@curroptions` in the text of a file writes the options passed to that file, then its own.
// `\@ifclassloaded` runs its second argument where the text loads the class of its first, else its third.
//
// In the first walk the definitions in that code count where it runs. In the second walk the code goes out in the
// place of the command.
//
// The expansion keeps each newline of the text. A use of a macro whose arguments run over lines writes its newlines
// after its expansion. A newline inside a macro's body is a space. Thus a line of the expanded text is the line of the
// source. A comment goes, and its newline stays after LATEX_JOIN. The bodies of verbatim environments and of \verb stay
// as they are, and a comment environment keeps its newlines alone

// the kinds of macro: a body that takes arguments, an operator's name, and an operator's name with limits. Then an
// environment with the code of its start and of its end, and the code of an option of a class or a package
#define EXPAND_BODY 0u
#define EXPAND_OPERATOR 1u
#define EXPAND_OPERATOR_LIMITS 2u
#define EXPAND_ENVIRONMENT 3u
#define EXPAND_OPTION 4u

// The name of an option is a bracket, the name of its file, a slash and its own name, as [article/11pt. No command's
// name holds a bracket. The most options that one \ProcessOptions runs
#define EXPAND_OPTIONS 64u
// the most option lists that \PassOptionsToPackage and \PassOptionsToClass keep for the files that load later
#define EXPAND_PASSED 32u

// One file whose text the walk is in, as the join marks it: the range of its name and of its options
typedef struct
{
    unsigned int name[2];
    unsigned int options[2];
} ExpandFile;

// The options of one walk. They are the files that it is in, how deep, and the options of the class. Then the names of
// the classes that the text loads, and their count. Then the option lists passed to files that load later, and their
// count. Each range is of the text of the walk
static ExpandFile s_expand_files[LATEX_INCLUDE_DEPTH];
static unsigned int s_file_depth;
static unsigned int s_class_options[2];
static unsigned int s_classes[LATEX_INCLUDE_DEPTH][2];
static unsigned int s_class_count;
static ExpandFile s_passed[EXPAND_PASSED];
static unsigned int s_passed_count;
// whether the sort put the table of macros in order, so that a search goes by halves. Then how many option codes deep
// the first walk is
static int s_sorted;
static unsigned int s_walk_depth;

// One macro of the text: its name, and its bytes. An environment's name starts with a brace, which no command's name
// holds. Then its kind, its arguments, whether the first is optional, and the text of that one's default. Then its
// body, an environment's end code, and its place among the definitions. Each range is of the source's bytes
typedef struct
{
    char name[LATEX_NAME];
    unsigned int length;
    unsigned int kind;
    unsigned int args;
    int optional;
    unsigned int default_from;
    unsigned int default_to;
    unsigned int body_from;
    unsigned int body_to;
    unsigned int end_from;
    unsigned int end_to;
    unsigned int place;
} ExpandMacro;

static ExpandMacro s_macros[LATEX_MACROS];
static unsigned int s_macro_count;
// the source text that the first walk reads the definitions from, which the caller holds for the whole layout
static const char *s_source;

// The arguments of one use of a macro: each one's bytes, and how many. Also the arguments in force where the walk
// reads them, which the parameters in them name
typedef struct ExpandArgs ExpandArgs;
struct ExpandArgs
{
    unsigned int from[LATEX_ARGS];
    unsigned int to[LATEX_ARGS];
    unsigned int count;
    const ExpandArgs *outer;
};

// the environments whose bodies the expansion keeps as they are, and the one whose body goes
static const char *const s_verbatims[6] = {"verbatim", "verbatim*", "lstlisting", "minted", "Verbatim", "comment"};

typedef struct
{
    char *out;
    unsigned long long *at;
    unsigned int from;
    unsigned int to;
    unsigned int name;
    unsigned int name_end;
    const ExpandArgs *outer;
    unsigned int depth;
    const char *bytes;
    unsigned long long length;
    int record;
    const ExpandMacro *macro;
    unsigned int *named_out;
} ExpandCtx;

// `length` bytes of `bytes` put after the expanded text, counted alone where `out` is EMBED_NULL
EMBED_INLINE void expand_put(const ExpandCtx *args)
{
    if ((args->out != EMBED_NULL) && (args->length != 0ULL))
    {
        memor.cpy(&(MemoriaCfg){.dst = args->out + *args->at, .src = args->bytes, .bytes = (embed_word)args->length});
    }
    *args->at += args->length;
}

// the newlines of the source from `from` to before `to` put after the expanded text, at the top level alone
EMBED_INLINE void expand_newlines(const ExpandCtx *args)
{
    if (args->depth != 0u)
    {
        return;
    }
    const unsigned long long count =
        EMBED_CALL(text_size_byte.count, TextSizeByteCfg, .text = s_cli_latex.text + args->from,
                   .size = args->to - args->from, .byte = '\n');
    for (unsigned long long at = 0ULL; at < count; at += 1ULL)
    {
        EMBED_CALL(expand_put, ExpandCtx, .out = args->out, .at = args->at, .bytes = "\n", .length = 1ULL);
    }
}

// whether the name from `name` to before `name_end` is `bytes`
EMBED_INLINE int expand_named(const ExpandCtx *args)
{
    const unsigned long long length = cellul.len(&(CatenaFinitaCfg){.src = args->bytes, .cap = LATEX_NAME});
    return ((args->name_end - args->name) == length) &&
           (memor.cmp(&(MemoriaCfg){
                .src = s_cli_latex.text + args->name, .other = args->bytes, .bytes = (embed_word)length}) == 0);
}

// the order of two macros: by name, then by place
static int expand_macro_order(const void *one, const void *other)
{
    const ExpandMacro *const left = (const ExpandMacro *)one;
    const ExpandMacro *const right = (const ExpandMacro *)other;
    const unsigned int shorter = (left->length < right->length) ? left->length : right->length;
    const embed_iword bytes = memor.cmp(&(MemoriaCfg){.src = left->name, .other = right->name, .bytes = shorter});
    if (bytes != 0)
    {
        return (bytes > 0) ? 1 : -1;
    }
    if (left->length != right->length)
    {
        return (left->length < right->length) ? -1 : 1;
    }
    return (left->place < right->place) ? -1 : ((left->place > right->place) ? 1 : 0);
}

// the macro named by `bytes` of `length` bytes, EMBED_NULL where the text defines none. A search by halves finds it
EMBED_INLINE const ExpandMacro *expand_macro_found(const ExpandCtx *args)
{
    unsigned int low = 0u;
    unsigned int high = s_macro_count;
    while (low < high)
    {
        const unsigned int middle = low + ((high - low) / 2u);
        const ExpandMacro *const macro = &s_macros[middle];
        const unsigned int shorter = (macro->length < args->length) ? macro->length : (unsigned int)args->length;
        embed_iword order = memor.cmp(&(MemoriaCfg){.src = macro->name, .other = args->bytes, .bytes = shorter});
        order = (order != 0) ? order : ((macro->length < args->length) ? -1 : ((macro->length > args->length) ? 1 : 0));
        if (order == 0)
        {
            return macro;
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
    return EMBED_NULL;
}

// the macro `macro` kept where the walk records and the table has room. Its name is `length` bytes of `bytes`, behind
// `name_end` bytes of a prefix of a brace for an environment
EMBED_INLINE void expand_recorded(const ExpandCtx *args)
{
    if (!args->record || (s_macro_count >= LATEX_MACROS) || (args->length + 1ULL >= LATEX_NAME))
    {
        return;
    }
    ExpandMacro *const kept = &s_macros[s_macro_count];
    *kept = *args->macro;
    const unsigned int prefix = (args->macro->kind == EXPAND_ENVIRONMENT) ? 1u : 0u;
    kept->name[0] = '{';
    memor.cpy(&(MemoriaCfg){.dst = kept->name + prefix, .src = args->bytes, .bytes = (embed_word)args->length});
    kept->length = prefix + (unsigned int)args->length;
    kept->place = s_macro_count;
    s_macro_count += 1u;
}

// the argument of one token or one group at `from`, its range into `range_out`: the place past it
static unsigned int expand_token(unsigned int from, unsigned int to, unsigned int range_out[2])
{
    const char *const text = s_cli_latex.text;
    const unsigned int at = latex_blank_end(from, to);
    if (at >= to)
    {
        range_out[0] = to;
        range_out[1] = to;
        return to;
    }
    if (text[at] == '{')
    {
        const unsigned int close = latex_group_end(at, to);
        range_out[0] = at + 1u;
        range_out[1] = close;
        return (close < to) ? close + 1u : to;
    }
    if (text[at] == '\\')
    {
        const unsigned int end = latex_name_end(at + 1u, to);
        range_out[0] = at;
        range_out[1] = end;
        return end;
    }
    unsigned long long bytes = 1ULL;
    (void)EMBED_CALL(utf8_at.character, Utf8AtCfg, .text = text, .at = at, .size = to, .length = &bytes);
    range_out[0] = at;
    // a character is at max four bytes
    range_out[1] = at + (unsigned int)bytes;
    return range_out[1];
}

// the macro named by `length` bytes of `bytes`, EMBED_NULL where none is. Before the sort, the search finds the later
// of two definitions of the name
static const ExpandMacro *expand_macro_any(const char *bytes, unsigned int length)
{
    if (s_sorted)
    {
        return EMBED_CALL(expand_macro_found, ExpandCtx, .bytes = bytes, .length = length);
    }
    for (unsigned int at = s_macro_count; at != 0u; at -= 1u)
    {
        const ExpandMacro *const macro = &s_macros[at - 1u];
        if ((macro->length == length) &&
            (memor.cmp(&(MemoriaCfg){.src = macro->name, .other = bytes, .bytes = length}) == 0))
        {
            return macro;
        }
    }
    return EMBED_NULL;
}

// The next name of the list from `at` to before `to` of the text, split at its commas. Its range without the blanks
// about it goes into `item_out`. The return is the place past its comma
static unsigned int expand_list_next(unsigned int at, unsigned int to, unsigned int item_out[2])
{
    const char *const text = s_cli_latex.text;
    const unsigned int start = (unsigned int)EMBED_CALL(text_at_size_classes.end_any, TextAtSizeClassesCfg,
                                                        .text = text, .at = at, .size = to, .set = " \t\n");
    const unsigned int comma = (unsigned int)EMBED_CALL(text_at_size_classes.to_any, TextAtSizeClassesCfg, .text = text,
                                                        .at = start, .size = to, .set = ", \t\n");
    item_out[0] = start;
    item_out[1] = comma;
    const unsigned int after = (unsigned int)EMBED_CALL(text_at_size_classes.to_any, TextAtSizeClassesCfg, .text = text,
                                                        .at = comma, .size = to, .set = ",");
    return (after < to) ? after + 1u : to;
}

// whether the list `list` of the text names `length` bytes of `bytes`
static int expand_listed(const unsigned int list[2], const char *bytes, unsigned int length)
{
    for (unsigned int at = list[0]; at < list[1];)
    {
        unsigned int item[2];
        at = expand_list_next(at, list[1], item);
        if (((item[1] - item[0]) == length) &&
            (memor.cmp(&(MemoriaCfg){.src = s_cli_latex.text + item[0], .other = bytes, .bytes = length}) == 0))
        {
            return 1;
        }
    }
    return 0;
}

// The name of the option named by `length` bytes of `bytes` of the file that the walk is in, into `key_out` of
// LATEX_NAME. The result is its length, 0 where it passes the bound of a name
static unsigned int expand_option_key(const char *bytes, unsigned int length, char *key_out)
{
    const ExpandFile *const file = (s_file_depth != 0u) ? &s_expand_files[s_file_depth - 1u] : EMBED_NULL;
    const unsigned int file_length = (file != EMBED_NULL) ? file->name[1] - file->name[0] : 0u;
    if (2u + file_length + length >= LATEX_NAME)
    {
        return 0u;
    }
    key_out[0] = '[';
    if (file != EMBED_NULL)
    {
        memor.cpy(&(MemoriaCfg){.dst = key_out + 1, .src = s_cli_latex.text + file->name[0], .bytes = file_length});
    }
    key_out[1u + file_length] = '/';
    memor.cpy(&(MemoriaCfg){.dst = key_out + 2u + file_length, .src = bytes, .bytes = length});
    return 2u + file_length + length;
}

// The group or the bracket at `from` read into `range_out`, where the byte there is `open`. The return is the place
// past it, or `from` with an empty range where none is there
static unsigned int expand_delimited(unsigned int from, unsigned int to, char open, unsigned int range_out[2])
{
    const unsigned int at = latex_blank_end(from, to);
    range_out[0] = from;
    range_out[1] = from;
    if ((at >= to) || (s_cli_latex.text[at] != open))
    {
        return from;
    }
    const unsigned int close = (open == '[') ? latex_bracket_end(at, to) : latex_group_end(at, to);
    range_out[0] = at + 1u;
    range_out[1] = close;
    return (close < to) ? close + 1u : to;
}

// The call reads the command from `name` to before `name_end` as a mark of the join, where it is one. The mark
// \@pushfilename[options]{name} starts the text of a file, and \@popfilename ends it. The return is the place past
// it, LATEX_NONE where the command is no mark
static unsigned int expand_mark(unsigned int name, unsigned int name_end, unsigned int to)
{
    if (EMBED_CALL(expand_named, ExpandCtx, .name = name, .name_end = name_end, .bytes = "@popfilename"))
    {
        s_file_depth -= (s_file_depth != 0u) ? 1u : 0u;
        return name_end;
    }
    if (!EMBED_CALL(expand_named, ExpandCtx, .name = name, .name_end = name_end, .bytes = "@pushfilename"))
    {
        return LATEX_NONE;
    }
    ExpandFile file;
    unsigned int at = expand_delimited(name_end, to, '[', file.options);
    at = expand_delimited(at, to, '{', file.name);
    if (s_file_depth < LATEX_INCLUDE_DEPTH)
    {
        s_expand_files[s_file_depth] = file;
        s_file_depth += 1u;
    }
    return at;
}

// The options that the command from `name` to before `name_end` passes on or takes, read, where it does. A class
// that the text loads keeps its options for every file. \PassOptionsToPackage and \PassOptionsToClass keep theirs
// for each file that they name. The return is the place past a command that passes, `name_end` for a class, and
// LATEX_NONE for any other
static unsigned int expand_options_kept(unsigned int name, unsigned int name_end, unsigned int to)
{
    if (latex_command_reads(s_cli_latex.text + name, name_end - name) == LATEX_READS_CLASS)
    {
        unsigned int class_name[2];
        (void)expand_delimited(expand_delimited(name_end, to, '[', s_class_options), to, '{', class_name);
        if (s_class_count < LATEX_INCLUDE_DEPTH)
        {
            s_classes[s_class_count][0] = class_name[0];
            s_classes[s_class_count][1] = class_name[1];
            s_class_count += 1u;
        }
        return name_end;
    }
    if (!EMBED_CALL(expand_named, ExpandCtx, .name = name, .name_end = name_end, .bytes = "PassOptionsToPackage") &&
        !EMBED_CALL(expand_named, ExpandCtx, .name = name, .name_end = name_end, .bytes = "PassOptionsToClass"))
    {
        return LATEX_NONE;
    }
    unsigned int options[2];
    unsigned int names[2];
    const unsigned int past = expand_delimited(expand_delimited(name_end, to, '{', options), to, '{', names);
    for (unsigned int at = names[0]; (at < names[1]) && (s_passed_count < EXPAND_PASSED);)
    {
        unsigned int item[2];
        at = expand_list_next(at, names[1], item);
        if (item[1] > item[0])
        {
            s_passed[s_passed_count] = (ExpandFile){.name = {item[0], item[1]}, .options = {options[0], options[1]}};
            s_passed_count += 1u;
        }
    }
    return past;
}

// whether the two ranges `one` and `other` of the text of the walk hold the same bytes
static int expand_ranges_same(const unsigned int one[2], const unsigned int other[2])
{
    const unsigned int length = one[1] - one[0];
    return ((other[1] - other[0]) == length) &&
           (memor.cmp(&(MemoriaCfg){
                .src = s_cli_latex.text + one[0], .other = s_cli_latex.text + other[0], .bytes = length}) == 0);
}

// whether the file that the walk is in takes the option named by `length` bytes of `bytes`. It takes its own options,
// the options passed to it and the options of the class
static int expand_option_taken(const char *bytes, unsigned int length)
{
    const ExpandFile *const file = (s_file_depth != 0u) ? &s_expand_files[s_file_depth - 1u] : EMBED_NULL;
    int taken = expand_listed(s_class_options, bytes, length) ||
                ((file != EMBED_NULL) && expand_listed(file->options, bytes, length));
    for (unsigned int at = 0u; !taken && (file != EMBED_NULL) && (at < s_passed_count); at += 1u)
    {
        taken = expand_ranges_same(s_passed[at].name, file->name) && expand_listed(s_passed[at].options, bytes, length);
    }
    return taken;
}

// the order of two options by their places among the definitions
static int expand_option_order(const void *one, const void *other)
{
    const ExpandMacro *const left = *(const ExpandMacro *const *)one;
    const ExpandMacro *const right = *(const ExpandMacro *const *)other;
    return (left->place < right->place) ? -1 : ((left->place > right->place) ? 1 : 0);
}

// is the place past it, LATEX_NONE where the command defines nothing. The name that it defines goes into `named_out`
// where that is not EMBED_NULL
static unsigned int expand_definition(const ExpandCtx *args)
{
    const char *const text = s_cli_latex.text;
    const unsigned int to = args->to;
    unsigned int at = args->name_end;
    ExpandMacro macro = {.kind = EXPAND_BODY};
    unsigned int named[2] = {0u, 0u};
    if (EMBED_CALL(expand_named, ExpandCtx, .name = args->name, .name_end = args->name_end, .bytes = "newcommand") ||
        EMBED_CALL(expand_named, ExpandCtx, .name = args->name, .name_end = args->name_end, .bytes = "renewcommand") ||
        EMBED_CALL(expand_named, ExpandCtx, .name = args->name, .name_end = args->name_end,
                   .bytes = "providecommand") ||
        EMBED_CALL(expand_named, ExpandCtx, .name = args->name, .name_end = args->name_end,
                   .bytes = "DeclareRobustCommand"))
    {
        at = ((at < to) && (text[at] == '*')) ? at + 1u : at;
        unsigned int token[2] = {0u, 0u};
        at = expand_token(at, to, token);
        const unsigned int name_at = (text[token[0]] == '\\') ? token[0] : latex_blank_end(token[0], to);
        if ((name_at >= to) || (text[name_at] != '\\'))
        {
            return LATEX_NONE;
        }
        named[0] = name_at + 1u;
        named[1] = latex_name_end(named[0], to);
        unsigned int after = latex_blank_end(at, to);
        if ((after < to) && (text[after] == '['))
        {
            const unsigned int close = latex_bracket_end(after, to);
            const unsigned long long count = EMBED_CALL(text_at_size.number, TextAtSizeCfg, .text = text,
                                                        .at = latex_blank_end(after + 1u, close), .size = close);
            macro.args = (count < LATEX_ARGS) ? (unsigned int)count : LATEX_ARGS;
            at = (close < to) ? close + 1u : to;
            after = latex_blank_end(at, to);
            if ((after < to) && (text[after] == '['))
            {
                const unsigned int last = latex_bracket_end(after, to);
                macro.optional = 1;
                macro.default_from = after + 1u;
                macro.default_to = last;
                at = (last < to) ? last + 1u : to;
            }
        }
        unsigned int body[2] = {0u, 0u};
        at = expand_token(at, to, body);
        macro.body_from = body[0];
        macro.body_to = body[1];
    }
    else if (EMBED_CALL(expand_named, ExpandCtx, .name = args->name, .name_end = args->name_end, .bytes = "def") ||
             EMBED_CALL(expand_named, ExpandCtx, .name = args->name, .name_end = args->name_end, .bytes = "gdef") ||
             EMBED_CALL(expand_named, ExpandCtx, .name = args->name, .name_end = args->name_end, .bytes = "edef"))
    {
        at = latex_blank_end(at, to);
        if ((at >= to) || (text[at] != '\\'))
        {
            return LATEX_NONE;
        }
        named[0] = at + 1u;
        named[1] = latex_name_end(named[0], to);
        const unsigned int brace = (unsigned int)EMBED_CALL(text_at_size_classes.to_any, TextAtSizeClassesCfg,
                                                            .text = text, .at = named[1], .size = to, .set = "{");
        const unsigned long long count = EMBED_CALL(text_size_byte.count, TextSizeByteCfg, .text = text + named[1],
                                                    .size = brace - named[1], .byte = '#');
        macro.args = (count < LATEX_ARGS) ? (unsigned int)count : LATEX_ARGS;
        const unsigned int close = latex_group_end(brace, to);
        macro.body_from = (brace < to) ? brace + 1u : to;
        macro.body_to = close;
        at = (close < to) ? close + 1u : to;
    }
    else if (EMBED_CALL(expand_named, ExpandCtx, .name = args->name, .name_end = args->name_end, .bytes = "let"))
    {
        at = latex_blank_end(at, to);
        if ((at >= to) || (text[at] != '\\'))
        {
            return LATEX_NONE;
        }
        named[0] = at + 1u;
        named[1] = latex_name_end(named[0], to);
        at = latex_blank_end(named[1], to);
        at = ((at < to) && (text[at] == '=')) ? at + 1u : at;
        unsigned int body[2] = {0u, 0u};
        at = expand_token(at, to, body);
        macro.body_from = body[0];
        macro.body_to = body[1];
    }
    else if (EMBED_CALL(expand_named, ExpandCtx, .name = args->name, .name_end = args->name_end,
                        .bytes = "DeclareMathOperator"))
    {
        macro.kind = ((at < to) && (text[at] == '*')) ? EXPAND_OPERATOR_LIMITS : EXPAND_OPERATOR;
        at = (macro.kind == EXPAND_OPERATOR_LIMITS) ? at + 1u : at;
        unsigned int token[2] = {0u, 0u};
        at = expand_token(at, to, token);
        const unsigned int name_at = (text[token[0]] == '\\') ? token[0] : latex_blank_end(token[0], to);
        if ((name_at >= to) || (text[name_at] != '\\'))
        {
            return LATEX_NONE;
        }
        named[0] = name_at + 1u;
        named[1] = latex_name_end(named[0], to);
        unsigned int body[2] = {0u, 0u};
        at = expand_token(at, to, body);
        macro.body_from = body[0];
        macro.body_to = body[1];
    }
    else if (EMBED_CALL(expand_named, ExpandCtx, .name = args->name, .name_end = args->name_end,
                        .bytes = "newenvironment") ||
             EMBED_CALL(expand_named, ExpandCtx, .name = args->name, .name_end = args->name_end,
                        .bytes = "renewenvironment"))
    {
        macro.kind = EXPAND_ENVIRONMENT;
        at = ((at < to) && (text[at] == '*')) ? at + 1u : at;
        at = expand_token(at, to, named);
        unsigned int after = latex_blank_end(at, to);
        if ((after < to) && (text[after] == '['))
        {
            const unsigned int close = latex_bracket_end(after, to);
            const unsigned long long count = EMBED_CALL(text_at_size.number, TextAtSizeCfg, .text = text,
                                                        .at = latex_blank_end(after + 1u, close), .size = close);
            macro.args = (count < LATEX_ARGS) ? (unsigned int)count : LATEX_ARGS;
            at = (close < to) ? close + 1u : to;
            after = latex_blank_end(at, to);
            if ((after < to) && (text[after] == '['))
            {
                const unsigned int last = latex_bracket_end(after, to);
                macro.optional = 1;
                macro.default_from = after + 1u;
                macro.default_to = last;
                at = (last < to) ? last + 1u : to;
            }
        }
        unsigned int body[2] = {0u, 0u};
        at = expand_token(at, to, body);
        macro.body_from = body[0];
        macro.body_to = body[1];
        unsigned int end[2] = {0u, 0u};
        at = expand_token(at, to, end);
        macro.end_from = end[0];
        macro.end_to = end[1];
    }
    else if (EMBED_CALL(expand_named, ExpandCtx, .name = args->name, .name_end = args->name_end,
                        .bytes = "DeclareOption"))
    {
        // the option of the file that the walk is in, or with a star the code of each option that it does not declare
        macro.kind = EXPAND_OPTION;
        unsigned int option[2] = {at, at};
        if ((at < to) && (text[at] == '*'))
        {
            option[1] = at + 1u;
            at += 1u;
        }
        else
        {
            at = expand_token(at, to, option);
        }
        unsigned int body[2] = {0u, 0u};
        at = expand_token(at, to, body);
        macro.body_from = body[0];
        macro.body_to = body[1];
        char key[LATEX_NAME];
        const unsigned int key_length = expand_option_key(text + option[0], option[1] - option[0], key);
        if (key_length != 0u)
        {
            EMBED_CALL(expand_recorded, ExpandCtx, .record = args->record, .macro = &macro, .bytes = key,
                       .length = key_length);
        }
        if (args->named_out != EMBED_NULL)
        {
            args->named_out[0] = option[0];
            args->named_out[1] = option[0];
        }
        return at;
    }
    else
    {
        return LATEX_NONE;
    }
    EMBED_CALL(expand_recorded, ExpandCtx, .record = args->record, .macro = &macro, .bytes = text + named[0],
               .length = named[1] - named[0]);
    if (args->named_out != EMBED_NULL)
    {
        args->named_out[0] = named[0];
        args->named_out[1] = named[1];
    }
    return at;
}

// the place past the verbatim environment `bytes` whose \begin starts at `from`. Its body goes out where `length` is 1,
// or its newlines alone where it is 0. LATEX_NONE where the environment is no verbatim one
static unsigned int expand_verbatim(const ExpandCtx *args)
{
    const char *const text = s_cli_latex.text;
    unsigned int at = latex_blank_end(args->name_end, args->to);
    if ((at >= args->to) || (text[at] != '{'))
    {
        return LATEX_NONE;
    }
    const unsigned int close = latex_group_end(at, args->to);
    const unsigned int env = at + 1u;
    for (unsigned int kind = 0u; kind < EMBED_SIZEOF(s_verbatims) / EMBED_SIZEOF(s_verbatims[0]); kind += 1u)
    {
        if (!EMBED_CALL(expand_named, ExpandCtx, .name = env, .name_end = close, .bytes = s_verbatims[kind]))
        {
            continue;
        }
        char ending[LATEX_NEEDLE];
        const unsigned int length = close - env;
        memor.cpy(&(MemoriaCfg){.dst = ending, .src = "\\end{", .bytes = 5u});
        memor.cpy(&(MemoriaCfg){.dst = ending + 5u, .src = text + env, .bytes = length});
        ending[5u + length] = '}';
        ending[6u + length] = '\0';
        const char *const found = cellul.find(&(CatenaFinitaCfg){.src = text + close,
                                                                 .cap = args->to - close,
                                                                 .other = ending,
                                                                 .other_cap = LATEX_NEEDLE - 8u,
                                                                 .other_len = 6u + length});
        // a place inside the text is far inside what a word holds
        const unsigned int end = (found != EMBED_NULL) ? (unsigned int)(found - text) + length + 6u : args->to;
        if (kind == 5u)
        {
            EMBED_CALL(expand_newlines, ExpandCtx, .out = args->out, .at = args->at, .from = args->from, .to = end,
                       .depth = args->depth);
        }
        else
        {
            EMBED_CALL(expand_put, ExpandCtx, .out = args->out, .at = args->at, .bytes = text + args->from,
                       .length = end - args->from);
        }
        return end;
    }
    return LATEX_NONE;
}

static void expand_range(const ExpandCtx *args);

// the arguments of a use of `macro` read from `from`, into `margs_out`: the place past them
static unsigned int expand_arguments(const ExpandCtx *args, ExpandArgs *margs_out)
{
    const char *const text = s_cli_latex.text;
    const ExpandMacro *const macro = args->macro;
    unsigned int at = args->from;
    unsigned int arg = 0u;
    margs_out->count = macro->args;
    margs_out->outer = args->outer;
    if (macro->optional && (macro->args != 0u))
    {
        const unsigned int after = latex_blank_end(at, args->to);
        if ((after < args->to) && (text[after] == '['))
        {
            const unsigned int close = latex_bracket_end(after, args->to);
            margs_out->from[0] = after + 1u;
            margs_out->to[0] = close;
            at = (close < args->to) ? close + 1u : args->to;
        }
        else
        {
            margs_out->from[0] = macro->default_from;
            margs_out->to[0] = macro->default_to;
        }
        arg = 1u;
    }
    for (; arg < macro->args; arg += 1u)
    {
        unsigned int range[2] = {0u, 0u};
        at = expand_token(at, args->to, range);
        margs_out->from[arg] = range[0];
        margs_out->to[arg] = range[1];
    }
    return at;
}

static void definitions_walked(unsigned int from, unsigned int to);

// The code from `from` to before `to` run. The first walk reads its definitions, and the second writes it out
static void expand_code_run(const ExpandCtx *args, unsigned int from, unsigned int to)
{
    if (args->record)
    {
        definitions_walked(from, to);
        return;
    }
    if (args->depth < LATEX_DEPTH)
    {
        expand_range(&(ExpandCtx){
            .out = args->out, .at = args->at, .from = from, .to = to, .outer = EMBED_NULL, .depth = args->depth + 1u});
    }
}

// The code of the option `option` run
static void expand_option_run(const ExpandCtx *args, const ExpandMacro *option)
{
    expand_code_run(args, option->body_from, option->body_to);
}

// The options of the file that the walk is in written out, with a comma between two lists. The options passed to the
// file go first, and its own go last, as the later of two options wins
static void expand_options_written(const ExpandCtx *args)
{
    if (args->record || (s_file_depth == 0u))
    {
        return;
    }
    const ExpandFile *const file = &s_expand_files[s_file_depth - 1u];
    for (unsigned int at = 0u; at < s_passed_count; at += 1u)
    {
        if (expand_ranges_same(s_passed[at].name, file->name))
        {
            expand_code_run(args, s_passed[at].options[0], s_passed[at].options[1]);
            EMBED_CALL(expand_put, ExpandCtx, .out = args->out, .at = args->at, .bytes = ",", .length = 1ULL);
        }
    }
    expand_code_run(args, file->options[0], file->options[1]);
}

// \@ifclassloaded from `name_end`, with the name of a class and two codes. The first code runs where the text loads
// that class, and the second runs where it does not. The return is the place past them
static unsigned int expand_ifclassloaded(const ExpandCtx *args, unsigned int name_end)
{
    unsigned int class_name[2];
    unsigned int code[2][2];
    unsigned int past = expand_delimited(name_end, args->to, '{', class_name);
    past = expand_delimited(past, args->to, '{', code[0]);
    past = expand_delimited(past, args->to, '{', code[1]);
    int loaded = 0;
    for (unsigned int at = 0u; !loaded && (at < s_class_count); at += 1u)
    {
        loaded = expand_ranges_same(s_classes[at], class_name);
    }
    const unsigned int *const run = loaded ? code[0] : code[1];
    expand_code_run(args, run[0], run[1]);
    return past;
}

// The code of each option of the list `list` of the file that the walk is in run, in the order of the list. The name
// of a macro in the list stands for the list that its body holds, where `macros` is 1
static void expand_list_run(const ExpandCtx *args, const unsigned int list[2], int macros)
{
    const char *const text = s_cli_latex.text;
    for (unsigned int at = list[0]; at < list[1];)
    {
        unsigned int item[2];
        at = expand_list_next(at, list[1], item);
        if (item[1] <= item[0])
        {
            continue;
        }
        if (text[item[0]] == '\\')
        {
            const ExpandMacro *const macro =
                macros ? expand_macro_any(text + item[0] + 1u, item[1] - item[0] - 1u) : EMBED_NULL;
            if ((macro != EMBED_NULL) && (macro->kind == EXPAND_BODY))
            {
                const unsigned int body[2] = {macro->body_from, macro->body_to};
                expand_list_run(args, body, 0);
            }
            continue;
        }
        char key[LATEX_NAME];
        const unsigned int key_length = expand_option_key(text + item[0], item[1] - item[0], key);
        const ExpandMacro *const option = (key_length != 0u) ? expand_macro_any(key, key_length) : EMBED_NULL;
        if ((option != EMBED_NULL) && (option->kind == EXPAND_OPTION))
        {
            expand_option_run(args, option);
        }
    }
}

// whether the name of the macro `macro` starts with the `length` bytes of `prefix`
static int expand_prefixed(const ExpandMacro *macro, const char *prefix, unsigned int length)
{
    return (macro->length >= length) &&
           (memor.cmp(&(MemoriaCfg){.src = macro->name, .other = prefix, .bytes = length}) == 0);
}

// \ProcessOptions, or \ProcessOptions* with a star, from `name_end`. The code of each option that the file that the
// walk is in declares and takes runs, in the order of the declarations. A \relax after the command goes with it. The
// return is the place past it
static unsigned int expand_process(const ExpandCtx *args, unsigned int name_end)
{
    const char *const text = s_cli_latex.text;
    unsigned int past = ((name_end < args->to) && (text[name_end] == '*')) ? name_end + 1u : name_end;
    const unsigned int relax = latex_blank_end(past, args->to);
    if ((relax < args->to) && (text[relax] == '\\') &&
        EMBED_CALL(expand_named, ExpandCtx, .name = relax + 1u, .name_end = latex_name_end(relax + 1u, args->to),
                   .bytes = "relax"))
    {
        past = latex_name_end(relax + 1u, args->to);
    }
    char prefix[LATEX_NAME];
    const unsigned int prefix_length = expand_option_key("", 0u, prefix);
    if (prefix_length == 0u)
    {
        return past;
    }
    // The declared options of the file. In the sorted table they follow each other from the first name not below the
    // prefix. A search by halves finds that name
    const ExpandMacro *found[EXPAND_OPTIONS];
    unsigned int count = 0u;
    unsigned int at = 0u;
    if (s_sorted)
    {
        unsigned int high = s_macro_count;
        while (at < high)
        {
            const unsigned int middle = at + ((high - at) / 2u);
            const ExpandMacro *const macro = &s_macros[middle];
            const unsigned int shorter = (macro->length < prefix_length) ? macro->length : prefix_length;
            const embed_iword order = memor.cmp(&(MemoriaCfg){.src = macro->name, .other = prefix, .bytes = shorter});
            if ((order < 0) || ((order == 0) && (macro->length < prefix_length)))
            {
                at = middle + 1u;
            }
            else
            {
                high = middle;
            }
        }
    }
    for (; (at < s_macro_count) && (count < EXPAND_OPTIONS); at += 1u)
    {
        const int prefixed = expand_prefixed(&s_macros[at], prefix, prefix_length);
        if (s_sorted && !prefixed)
        {
            break;
        }
        if (prefixed && (s_macros[at].kind == EXPAND_OPTION))
        {
            found[count] = &s_macros[at];
            count += 1u;
        }
    }
    EMBED_CALL(sort_records, SortRecordsCfg, .base = found, .count = count, .size = EMBED_SIZEOF(found[0]),
               .order = expand_option_order);
    for (unsigned int option = 0u; option < count; option += 1u)
    {
        const char *const name = found[option]->name + prefix_length;
        const unsigned int length = found[option]->length - prefix_length;
        if (((length != 1u) || (name[0] != '*')) && expand_option_taken(name, length))
        {
            expand_option_run(args, found[option]);
        }
    }
    return past;
}

// \ifcase from `name_end`, with its number, its branches split by \or, an \else and the \fi that ends it. A macro
// stands for the number that its body holds, and a \relax after the number goes. The branch of the number goes out,
// else the branch after \else, and the rest gives its newlines alone. Each \if inside a branch ends at its own \fi.
// The return is the place past the \fi
static unsigned int expand_ifcase(const ExpandCtx *args, unsigned int name_end)
{
    const char *const text = s_cli_latex.text;
    const unsigned int to = args->to;
    unsigned int at = latex_blank_end(name_end, to);
    unsigned int number_at = at;
    if ((at < to) && (text[at] == '\\'))
    {
        const unsigned int macro_end = latex_name_end(at + 1u, to);
        const ExpandMacro *const macro = expand_macro_any(text + at + 1u, macro_end - at - 1u);
        number_at = (macro != EMBED_NULL) ? latex_blank_end(macro->body_from, macro->body_to) : at;
        at = macro_end;
    }
    else
    {
        at = (unsigned int)EMBED_CALL(text_at_size_classes.end_any, TextAtSizeClassesCfg, .text = text, .at = at,
                                      .size = to, .set = "0123456789");
    }
    const unsigned int relax = latex_blank_end(at, to);
    if ((relax < to) && (text[relax] == '\\') &&
        EMBED_CALL(expand_named, ExpandCtx, .name = relax + 1u, .name_end = latex_name_end(relax + 1u, to),
                   .bytes = "relax"))
    {
        at = latex_name_end(relax + 1u, to);
    }
    const unsigned long long number =
        (number_at < to) && (text[number_at] >= '0') && (text[number_at] <= '9')
            ? EMBED_CALL(text_at_size.number, TextAtSizeCfg, .text = text, .at = number_at, .size = to)
            : 0ULL;
    unsigned int chosen[2] = {at, at};
    int selected = 0;
    int otherwise = 0;
    unsigned long long branch = 0ULL;
    unsigned int start = at;
    unsigned int depth = 0u;
    unsigned int past = to;
    unsigned int walk = at;
    while (walk < to)
    {
        walk = (unsigned int)EMBED_CALL(text_at_size_classes.to_any, TextAtSizeClassesCfg, .text = text, .at = walk,
                                        .size = to, .set = "\\");
        if (walk >= to)
        {
            break;
        }
        const unsigned int name = walk + 1u;
        const unsigned int end = latex_name_end(name, to);
        const int fi = EMBED_CALL(expand_named, ExpandCtx, .name = name, .name_end = end, .bytes = "fi");
        const int other = EMBED_CALL(expand_named, ExpandCtx, .name = name, .name_end = end, .bytes = "else");
        const int split =
            (depth == 0u) &&
            (fi || other || EMBED_CALL(expand_named, ExpandCtx, .name = name, .name_end = end, .bytes = "or"));
        if (split)
        {
            // the branch that ends here is that of the number, or the branch after \else where none was
            if (!selected && (otherwise || (branch == number)))
            {
                chosen[0] = start;
                chosen[1] = walk;
                selected = 1;
            }
            otherwise = other;
            branch += 1ULL;
            start = end;
            if (fi)
            {
                past = end;
                break;
            }
        }
        else if (fi)
        {
            depth -= 1u;
        }
        else if ((end >= name + 2u) && (text[name] == 'i') && (text[name + 1u] == 'f'))
        {
            depth += 1u;
        }
        walk = end;
    }
    EMBED_CALL(expand_newlines, ExpandCtx, .out = args->out, .at = args->at, .from = args->from, .to = chosen[0],
               .depth = args->depth);
    expand_range(&(ExpandCtx){.out = args->out,
                              .at = args->at,
                              .from = chosen[0],
                              .to = chosen[1],
                              .outer = args->outer,
                              .depth = args->depth});
    EMBED_CALL(expand_newlines, ExpandCtx, .out = args->out, .at = args->at, .from = chosen[1], .to = past,
               .depth = args->depth);
    return past;
}

// The commands of the options read, where the command from `name` to before `name_end` is one. Those are the marks of
// the join, and the commands that pass options or load a class. \ExecuteOptions, \ProcessOptions, \@curroptions and
// \@ifclassloaded are the others. The first walk reads the definitions of each option that runs, and the second writes
// its code out. The return is the place past the command. It is LATEX_NONE where the command is none of them or where
// it loads a class
static unsigned int expand_options_read(const ExpandCtx *args, unsigned int name, unsigned int name_end)
{
    const unsigned int marked = expand_mark(name, name_end, args->to);
    if (marked != LATEX_NONE)
    {
        return marked;
    }
    const unsigned int kept = expand_options_kept(name, name_end, args->to);
    if ((kept != LATEX_NONE) && (kept != name_end))
    {
        return kept;
    }
    if (EMBED_CALL(expand_named, ExpandCtx, .name = name, .name_end = name_end, .bytes = "ExecuteOptions"))
    {
        unsigned int list[2];
        const unsigned int past = expand_delimited(name_end, args->to, '{', list);
        expand_list_run(args, list, 1);
        return past;
    }
    if (EMBED_CALL(expand_named, ExpandCtx, .name = name, .name_end = name_end, .bytes = "ProcessOptions"))
    {
        return expand_process(args, name_end);
    }
    if (EMBED_CALL(expand_named, ExpandCtx, .name = name, .name_end = name_end, .bytes = "@curroptions"))
    {
        expand_options_written(args);
        return name_end;
    }
    if (EMBED_CALL(expand_named, ExpandCtx, .name = name, .name_end = name_end, .bytes = "@ifclassloaded"))
    {
        return expand_ifclassloaded(args, name_end);
    }
    return LATEX_NONE;
}

// the command whose backslash is at `from` written out: a macro expanded, a definition taken out, a verbatim body
// kept. The place past it
static unsigned int expand_command(const ExpandCtx *args)
{
    const char *const text = s_cli_latex.text;
    const unsigned int name = args->from + 1u;
    const unsigned int name_end = latex_name_end(name, args->to);
    // a name of letters, or of an @ and letters, is a word. One other byte is a symbol
    const int word =
        (name_end > name + 1u) ||
        ((name_end > name) && ascii.in(&(AsciiCfg){.type = MMGR_ASCII_ALPHA, .byte = (embed_u8)text[name]}));
    if (!word)
    {
        EMBED_CALL(expand_put, ExpandCtx, .out = args->out, .at = args->at, .bytes = text + args->from,
                   .length = name_end - args->from);
        return name_end;
    }
    const int begin = EMBED_CALL(expand_named, ExpandCtx, .name = name, .name_end = name_end, .bytes = "begin");
    const int end = EMBED_CALL(expand_named, ExpandCtx, .name = name, .name_end = name_end, .bytes = "end");
    if (begin)
    {
        const unsigned int verbatim = expand_verbatim(&(ExpandCtx){.out = args->out,
                                                                   .at = args->at,
                                                                   .from = args->from,
                                                                   .to = args->to,
                                                                   .name_end = name_end,
                                                                   .depth = args->depth});
        if (verbatim != LATEX_NONE)
        {
            return verbatim;
        }
    }
    if (EMBED_CALL(expand_named, ExpandCtx, .name = name, .name_end = name_end, .bytes = "verb"))
    {
        const unsigned int open = ((name_end < args->to) && (text[name_end] == '*')) ? name_end + 1u : name_end;
        if (open < args->to)
        {
            const char delimiter[2] = {text[open], '\0'};
            const unsigned int close =
                (unsigned int)EMBED_CALL(text_at_size_classes.to_any, TextAtSizeClassesCfg, .text = text,
                                         .at = open + 1u, .size = args->to, .set = delimiter);
            const unsigned int past = (close < args->to) ? close + 1u : args->to;
            EMBED_CALL(expand_put, ExpandCtx, .out = args->out, .at = args->at, .bytes = text + args->from,
                       .length = past - args->from);
            return past;
        }
    }
    const unsigned int optioned = expand_options_read(args, name, name_end);
    const unsigned int conditioned = (optioned == LATEX_NONE) && EMBED_CALL(expand_named, ExpandCtx, .name = name,
                                                                            .name_end = name_end, .bytes = "ifcase")
                                         ? expand_ifcase(args, name_end)
                                         : LATEX_NONE;
    if ((optioned != LATEX_NONE) || (conditioned != LATEX_NONE))
    {
        const unsigned int past = (optioned != LATEX_NONE) ? optioned : conditioned;
        if (optioned != LATEX_NONE)
        {
            EMBED_CALL(expand_newlines, ExpandCtx, .out = args->out, .at = args->at, .from = args->from, .to = past,
                       .depth = args->depth);
        }
        return past;
    }
    unsigned int named[2] = {0u, 0u};
    const unsigned int defined = expand_definition(
        &(ExpandCtx){.to = args->to, .name = name, .name_end = name_end, .record = 0, .named_out = named});
    if (defined != LATEX_NONE)
    {
        // A definition of \arraystretch stays in the text. The layout reads it where it stands, and the end of its
        // group takes it back. Every other definition leaves its newlines alone
        if (EMBED_CALL(expand_named, ExpandCtx, .name = named[0], .name_end = named[1], .bytes = "arraystretch"))
        {
            EMBED_CALL(expand_put, ExpandCtx, .out = args->out, .at = args->at, .bytes = text + args->from,
                       .length = defined - args->from);
        }
        else
        {
            EMBED_CALL(expand_newlines, ExpandCtx, .out = args->out, .at = args->at, .from = args->from, .to = defined,
                       .depth = args->depth);
        }
        return defined;
    }
    // an environment of the text's own: its name read from its braces, the macro found under the brace's prefix
    char key[LATEX_NAME];
    if ((begin || end) && (args->depth < LATEX_DEPTH))
    {
        unsigned int env[2] = {0u, 0u};
        const unsigned int past = expand_token(name_end, args->to, env);
        if ((env[1] > env[0]) && ((env[1] - env[0]) + 1u < LATEX_NAME))
        {
            key[0] = '{';
            memor.cpy(&(MemoriaCfg){.dst = key + 1, .src = text + env[0], .bytes = env[1] - env[0]});
            const unsigned int key_length = (env[1] - env[0]) + 1u;
            const ExpandMacro *const macro =
                EMBED_CALL(expand_macro_found, ExpandCtx, .bytes = key, .length = key_length);
            if (macro != EMBED_NULL)
            {
                ExpandArgs margs = {.count = 0u};
                const unsigned int after =
                    begin
                        ? expand_arguments(
                              &(ExpandCtx){.from = past, .to = args->to, .macro = macro, .outer = args->outer}, &margs)
                        : past;
                expand_range(&(ExpandCtx){.out = args->out,
                                          .at = args->at,
                                          .from = begin ? macro->body_from : macro->end_from,
                                          .to = begin ? macro->body_to : macro->end_to,
                                          .outer = &margs,
                                          .depth = args->depth + 1u});
                EMBED_CALL(expand_newlines, ExpandCtx, .out = args->out, .at = args->at, .from = args->from,
                           .to = after, .depth = args->depth);
                return after;
            }
        }
    }
    const ExpandMacro *const macro =
        (args->depth < LATEX_DEPTH)
            ? EMBED_CALL(expand_macro_found, ExpandCtx, .bytes = text + name, .length = name_end - name)
            : EMBED_NULL;
    if ((macro == EMBED_NULL) || (macro->kind == EXPAND_ENVIRONMENT) || (macro->kind == EXPAND_OPTION) ||
        latex_command_kept(text + name, name_end - name))
    {
        EMBED_CALL(expand_put, ExpandCtx, .out = args->out, .at = args->at, .bytes = text + args->from,
                   .length = name_end - args->from);
        return name_end;
    }
    ExpandArgs margs = {.count = 0u};
    unsigned int after =
        expand_arguments(&(ExpandCtx){.from = name_end, .to = args->to, .macro = macro, .outer = args->outer}, &margs);
    if (macro->kind == EXPAND_BODY)
    {
        expand_range(&(ExpandCtx){.out = args->out,
                                  .at = args->at,
                                  .from = macro->body_from,
                                  .to = macro->body_to,
                                  .outer = &margs,
                                  .depth = args->depth + 1u});
    }
    else
    {
        const char *const opened = (macro->kind == EXPAND_OPERATOR_LIMITS) ? "\\operatorname*{" : "\\operatorname{";
        EMBED_CALL(expand_put, ExpandCtx, .out = args->out, .at = args->at, .bytes = opened,
                   .length = cellul.len(&(CatenaFinitaCfg){.src = opened, .cap = LATEX_NAME}));
        EMBED_CALL(expand_put, ExpandCtx, .out = args->out, .at = args->at, .bytes = text + macro->body_from,
                   .length = macro->body_to - macro->body_from);
        EMBED_CALL(expand_put, ExpandCtx, .out = args->out, .at = args->at, .bytes = "}", .length = 1ULL);
    }
    // a control word eats the spaces after it, where it takes no argument
    if (macro->args == 0u)
    {
        after = (unsigned int)EMBED_CALL(text_at_size_classes.end_any, TextAtSizeClassesCfg, .text = text, .at = after,
                                         .size = args->to, .set = " \t");
    }
    EMBED_CALL(expand_newlines, ExpandCtx, .out = args->out, .at = args->at, .from = args->from, .to = after,
               .depth = args->depth);
    return after;
}

// the text from `from` to before `to` written out, `depth` macros deep, with the arguments `outer` in the places of
// its parameters
static void expand_range(const ExpandCtx *args)
{
    const char *const text = s_cli_latex.text;
    const char *const set = (args->depth == 0u) ? "\\%" : "\\%#\n";
    unsigned int at = args->from;
    while (at < args->to)
    {
        const unsigned int next = (unsigned int)EMBED_CALL(text_at_size_classes.to_any, TextAtSizeClassesCfg,
                                                           .text = text, .at = at, .size = args->to, .set = set);
        EMBED_CALL(expand_put, ExpandCtx, .out = args->out, .at = args->at, .bytes = text + at, .length = next - at);
        if (next >= args->to)
        {
            return;
        }
        const char byte = text[next];
        if (byte == '%')
        {
            const unsigned int line_end =
                (unsigned int)EMBED_CALL(text_at_size_classes.to_any, TextAtSizeClassesCfg, .text = text, .at = next,
                                         .size = args->to, .set = "\n");
            if ((line_end < args->to) && (args->depth == 0u))
            {
                EMBED_CALL(expand_put, ExpandCtx, .out = args->out, .at = args->at, .bytes = "\x1f\n", .length = 2ULL);
            }
            at = (line_end < args->to) ? line_end + 1u : args->to;
            at = (unsigned int)EMBED_CALL(text_at_size_classes.end_any, TextAtSizeClassesCfg, .text = text, .at = at,
                                          .size = args->to, .set = " \t");
        }
        else if (byte == '\n')
        {
            const unsigned int after =
                (unsigned int)EMBED_CALL(text_at_size_classes.end_any, TextAtSizeClassesCfg, .text = text,
                                         .at = next + 1u, .size = args->to, .set = " \t");
            const int blank = (after < args->to) && (text[after] == '\n');
            EMBED_CALL(expand_put, ExpandCtx, .out = args->out, .at = args->at, .bytes = blank ? " \\par " : " ",
                       .length = blank ? 6ULL : 1ULL);
            at = blank ? (unsigned int)EMBED_CALL(text_at_size_classes.end_any, TextAtSizeClassesCfg, .text = text,
                                                  .at = after, .size = args->to, .set = " \t\n")
                       : next + 1u;
        }
        else if (byte == '#')
        {
            const char digit = (next + 1u < args->to) ? text[next + 1u] : '\0';
            const ExpandArgs *const outer = args->outer;
            if ((outer != EMBED_NULL) && (digit >= '1') && (digit <= '9') &&
                ((unsigned int)(digit - '1') < outer->count))
            {
                // a digit's value is below nine
                const unsigned int index = (unsigned int)(digit - '1');
                expand_range(&(ExpandCtx){.out = args->out,
                                          .at = args->at,
                                          .from = outer->from[index],
                                          .to = outer->to[index],
                                          .outer = outer->outer,
                                          .depth = args->depth + 1u});
                at = next + 2u;
            }
            else
            {
                EMBED_CALL(expand_put, ExpandCtx, .out = args->out, .at = args->at, .bytes = "#", .length = 1ULL);
                at = (digit == '#') ? next + 2u : next + 1u;
            }
        }
        else
        {
            at = expand_command(&(ExpandCtx){.out = args->out,
                                             .at = args->at,
                                             .from = next,
                                             .to = args->to,
                                             .outer = args->outer,
                                             .depth = args->depth});
        }
    }
}

// The definitions of the text from `from` to before `to` read into the table, in the order of the text. The walk reads
// the code of each option that runs in its turn. A walk goes no deeper than LATEX_DEPTH options
static void definitions_walked(unsigned int from, unsigned int to)
{
    if (s_walk_depth >= LATEX_DEPTH)
    {
        return;
    }
    s_walk_depth += 1u;
    const char *const text = s_cli_latex.text;
    unsigned int at = from;
    while (at < to)
    {
        at = (unsigned int)EMBED_CALL(text_at_size_classes.to_any, TextAtSizeClassesCfg, .text = text, .at = at,
                                      .size = to, .set = "\\%");
        if (at >= to)
        {
            break;
        }
        if (text[at] == '%')
        {
            at = (unsigned int)EMBED_CALL(text_at_size_classes.to_any, TextAtSizeClassesCfg, .text = text, .at = at,
                                          .size = to, .set = "\n");
            continue;
        }
        const unsigned int name = at + 1u;
        const unsigned int name_end = latex_name_end(name, to);
        if (EMBED_CALL(expand_named, ExpandCtx, .name = name, .name_end = name_end, .bytes = "begin"))
        {
            unsigned long long skipped = 0ULL;
            const unsigned int verbatim =
                expand_verbatim(&(ExpandCtx){.at = &skipped, .from = at, .to = to, .name_end = name_end, .depth = 1u});
            if (verbatim != LATEX_NONE)
            {
                at = verbatim;
                continue;
            }
        }
        const unsigned int optioned =
            expand_options_read(&(ExpandCtx){.to = to, .depth = 1u, .record = 1}, name, name_end);
        if (optioned != LATEX_NONE)
        {
            at = optioned;
            continue;
        }
        const unsigned int defined =
            expand_definition(&(ExpandCtx){.to = to, .name = name, .name_end = name_end, .record = 1});
        at = (defined != LATEX_NONE) ? defined : name_end;
    }
    s_walk_depth -= 1u;
}

// the options of a walk cleared before it begins
static void expand_options_cleared(void)
{
    s_file_depth = 0u;
    s_class_options[0] = 0u;
    s_class_options[1] = 0u;
    s_class_count = 0u;
    s_passed_count = 0u;
}

static void latex_definitions_read(const char *text, unsigned int length)
{
    s_cli_latex.text = text;
    s_cli_latex.length = length;
    s_macro_count = 0u;
    s_sorted = 0;
    expand_options_cleared();
    definitions_walked(0u, length);
    EMBED_CALL(sort_records, SortRecordsCfg, .base = s_macros, .count = s_macro_count,
               .size = EMBED_SIZEOF(s_macros[0]), .order = expand_macro_order);
    s_sorted = 1;
    // of two definitions of a name, the later stays
    unsigned int kept = 0u;
    for (unsigned int place = 0u; place < s_macro_count; place += 1u)
    {
        const int later = (place + 1u < s_macro_count) && (s_macros[place].length == s_macros[place + 1u].length) &&
                          (memor.cmp(&(MemoriaCfg){.src = s_macros[place].name,
                                                   .other = s_macros[place + 1u].name,
                                                   .bytes = s_macros[place].length}) == 0);
        if (!later)
        {
            s_macros[kept] = s_macros[place];
            kept += 1u;
        }
    }
    s_macro_count = kept;
    s_source = text;
}

static const char *latex_macro_body(const char *name, unsigned int length, unsigned int *length_out)
{
    const ExpandMacro *const macro = EMBED_CALL(expand_macro_found, ExpandCtx, .bytes = name, .length = length);
    if ((macro == EMBED_NULL) || (s_source == EMBED_NULL) || (macro->body_to < macro->body_from))
    {
        *length_out = 0u;
        return EMBED_NULL;
    }
    *length_out = macro->body_to - macro->body_from;
    return s_source + macro->body_from;
}

static unsigned long long latex_expanded(const char *text, unsigned int length, char *out)
{
    s_cli_latex.text = text;
    s_cli_latex.length = length;
    expand_options_cleared();
    unsigned long long at = 0ULL;
    expand_range(&(ExpandCtx){.out = out, .at = &at, .from = 0u, .to = length, .outer = EMBED_NULL, .depth = 0u});
    return at;
}

// A LaTeX text with the texts that it reads put in the places of the commands that read them. This
// comes before the definitions and the expansion read it. The plugin's commands name the commands that read, as
// latex_command_reads gives them.
//
// A command that reads a file, as \input, \include and \InputIfFileExists, gives way to the file. A name with no file
// of its own takes the ending .tex first, as TeX takes it. Each name reads from the folder of the text's own file. A
// name that the folder does not hold reads the plugin's file of that name, as size10.clo.
//
// A command that loads a package or a class stays. The plugin's text for each package or class that it names comes
// after it. LaTeX reads a .sty or a .cls file there. A package that loads once does not load again. Marks of the join
// go about each such text, with the name and the options of its command. The plugin's kernel comes before the text, as
// LaTeX reads its kernel before a document.
//
// A first walk reads each text once into a temporary cell at its size, in the order of the commands. The texts that a
// text reads come in their turn after it. A second walk counts the joined text. Then the call takes one temporary cell
// at that count, and a third walk fills it. The texts go once the joined text holds them.
//
// The lines that a text brings in are lines of the joined text and of no line of the source. Each command that reads a
// text leaves a span, and the kernel leaves one before the first line. The span holds its first line of the joined text
// that the text adds, and how many it adds. Then the source's line of the command. The layout reads a line of the
// joined text back to the source's line through the spans

// One text that a command reads: its bytes in a temporary cell and their count. EMBED_NULL bytes where no text is there
typedef struct
{
    char *bytes;
    unsigned int length;
} IncludeFile;

static IncludeFile s_include_files[LATEX_INCLUDES];
static unsigned int s_file_count;
// the plugin's kernel, EMBED_NULL bytes where the plugin has none
static IncludeFile s_kernel;
// the names of the packages and the classes that the first walk loaded, and how many
static char s_loaded[LATEX_INCLUDES][LATEX_NAME];
static unsigned int s_loaded_count;

// One command that reads: its kind, and the range of the name that it reads, or of the names of the packages that it
// loads. Then the range of the options of a package or a class. For \InputIfFileExists, the ranges of the text that it
// sets where the file is there and where it is not. Then the place past the command
typedef struct
{
    unsigned int kind;
    unsigned int name[2];
    unsigned int options[2];
    unsigned int then[2];
    unsigned int other[2];
    unsigned int past;
} IncludeCommand;

typedef struct
{
    const char *text;
    unsigned int length;
    unsigned int depth;
    const char *folder;
    char *out;
    unsigned long long *at;
    unsigned int *lines;
    unsigned int *next;
    unsigned int *added;
    const char *bytes;
    unsigned long long count;
    const IncludeCommand *command;
} IncludeCtx;

// `count` bytes of `bytes` put after the joined text, counted alone where `out` is EMBED_NULL. Their newlines go into
// `lines`
EMBED_INLINE void include_put(const IncludeCtx *args)
{
    if (args->count == 0ULL)
    {
        return;
    }
    if (args->out != EMBED_NULL)
    {
        memor.cpy(&(MemoriaCfg){.dst = args->out + *args->at, .src = args->bytes, .bytes = (embed_word)args->count});
    }
    *args->at += args->count;
    // a text that the preview sets out is far shorter than four gigabytes, and so is its count of lines
    *args->lines += (unsigned int)EMBED_CALL(text_size_byte.count, TextSizeByteCfg, .text = args->bytes,
                                             .size = args->count, .byte = '\n');
}

// The argument of one group at `from` of the text now, or for \input a name that runs to a blank. Its range goes into
// `range_out`. The return is the place past it
static unsigned int include_argument(unsigned int from, unsigned int to, int bare, unsigned int range_out[2])
{
    const char *const text = s_cli_latex.text;
    const unsigned int at = latex_blank_end(from, to);
    if ((at < to) && (text[at] == '{'))
    {
        const unsigned int close = latex_group_end(at, to);
        range_out[0] = at + 1u;
        range_out[1] = close;
        return (close < to) ? close + 1u : to;
    }
    if (!bare || (at >= to) || (text[at] == '\\'))
    {
        range_out[0] = at;
        range_out[1] = at;
        return at;
    }
    const unsigned int end = (unsigned int)EMBED_CALL(text_at_size_classes.to_any, TextAtSizeClassesCfg, .text = text,
                                                      .at = at, .size = to, .set = " \t\n%{}\\");
    range_out[0] = at;
    range_out[1] = end;
    return end;
}

// the command whose backslash is at `at` of the text now read into `command_out`, its kind LATEX_READS_NONE where it
// reads nothing. The return is the place past its name, or past the whole command where it reads
static unsigned int include_command(unsigned int at, unsigned int to, IncludeCommand *command_out)
{
    const char *const text = s_cli_latex.text;
    const unsigned int name = at + 1u;
    const unsigned int name_end = latex_name_end(name, to);
    *command_out = (IncludeCommand){.kind = LATEX_READS_NONE, .past = name_end};
    const unsigned int kind = latex_command_reads(text + name, name_end - name);
    if (kind == LATEX_READS_NONE)
    {
        return name_end;
    }
    unsigned int from = name_end;
    if ((kind == LATEX_READS_PACKAGE) || (kind == LATEX_READS_CLASS))
    {
        // the options of a package or a class go to its text through the mark of the join
        const unsigned int open = latex_blank_end(from, to);
        if ((open < to) && (text[open] == '['))
        {
            const unsigned int close = latex_bracket_end(open, to);
            command_out->options[0] = open + 1u;
            command_out->options[1] = close;
            from = (close < to) ? close + 1u : to;
        }
    }
    unsigned int past = include_argument(from, to, kind == LATEX_READS_INPUT, command_out->name);
    if (command_out->name[1] <= command_out->name[0])
    {
        return name_end;
    }
    if (kind == LATEX_READS_IF_EXISTS)
    {
        past = include_argument(past, to, 0, command_out->then);
        past = include_argument(past, to, 0, command_out->other);
    }
    command_out->kind = kind;
    command_out->past = past;
    return past;
}

// The next name of a list of names split at its commas, from `at` to before `to` of the text now. The name's range
// without the blanks about it goes into `name_out`. The return is the place past its comma
static unsigned int include_list_next(unsigned int at, unsigned int to, unsigned int name_out[2])
{
    const char *const text = s_cli_latex.text;
    const unsigned int start = (unsigned int)EMBED_CALL(text_at_size_classes.end_any, TextAtSizeClassesCfg,
                                                        .text = text, .at = at, .size = to, .set = " \t\n");
    const unsigned int comma = (unsigned int)EMBED_CALL(text_at_size_classes.to_any, TextAtSizeClassesCfg, .text = text,
                                                        .at = start, .size = to, .set = ", \t\n");
    name_out[0] = start;
    name_out[1] = comma;
    const unsigned int after = (unsigned int)EMBED_CALL(text_at_size_classes.to_any, TextAtSizeClassesCfg, .text = text,
                                                        .at = comma, .size = to, .set = ",");
    return (after < to) ? after + 1u : to;
}

// The text of `length` bytes that the plugin holds under `name` of `table` read into a temporary cell at its size. A
// name of EMBED_NULL reads the table itself. EMBED_NULL bytes where the plugin has no such text
static IncludeFile include_lines_read(const char *table, const char *name, unsigned int length)
{
    unsigned long long size = 0ULL;
    if (!latex_lines_read(&(LatexLinesCfg){.table = table, .name = name, .name_length = length, .bytes_out = &size}) ||
        (size == 0ULL) || (size >= 0x10000000ULL))
    {
        return (IncludeFile){EMBED_NULL, 0u};
    }
    char *const bytes = g_platform_guard->temporary_buf_alloc(size + 1ULL, g_preview_owner);
    unsigned long long got = 0ULL;
    if ((bytes == EMBED_NULL) ||
        !latex_lines_read(&(LatexLinesCfg){.table = table,
                                           .name = name,
                                           .name_length = length,
                                           .out = bytes,
                                           .capacity = size + 1ULL,
                                           .bytes_out = &got}) ||
        (got != size))
    {
        g_platform_guard->buf_release(bytes, g_preview_owner);
        return (IncludeFile){EMBED_NULL, 0u};
    }
    // the size is under the bound above, inside a word
    return (IncludeFile){bytes, (unsigned int)size};
}

static void include_folder_read(const IncludeCtx *args, IncludeFile *file);

// The file that the name of `command` names, read from the folder into a temporary cell at its size and kept after the
// files read. It takes the ending .tex first, then the name as it stands. The plugin's file of the name comes where
// the folder holds none, as TeX finds the files of its distribution. A file that neither holds keeps EMBED_NULL bytes
static void include_file_read(const IncludeCtx *args)
{
    IncludeFile *const file = &s_include_files[s_file_count];
    s_file_count += 1u;
    *file = (IncludeFile){EMBED_NULL, 0u};
    const unsigned int name_length = args->command->name[1] - args->command->name[0];
    include_folder_read(args, file);
    if (file->bytes == EMBED_NULL)
    {
        *file = include_lines_read("files", s_cli_latex.text + args->command->name[0], name_length);
    }
}

// The file that the name of `command` names, read from the folder into `file`, where the folder holds it
static void include_folder_read(const IncludeCtx *args, IncludeFile *file)
{
    const unsigned int name_length = args->command->name[1] - args->command->name[0];
    if ((args->folder == EMBED_NULL) || (name_length + 6u >= PATH_MAX_LEN))
    {
        return;
    }
    char path[PATH_MAX_LEN];
    for (unsigned int ending = 0u; (ending < 2u) && (file->bytes == EMBED_NULL); ending += 1u)
    {
        VerbaLinea line = {path, EMBED_SIZEOF(path), 0ULL};
        mmgr_line_put(&line, args->folder);
        mmgr_line_ch(&line, '/');
        (void)mmgr_line_put_n(&line, s_cli_latex.text + args->command->name[0], name_length);
        mmgr_line_put(&line, (ending == 0u) ? ".tex" : "");
        unsigned long long size = 0ULL;
        if ((mmgr_line_finish(&line) == 0ULL) || !platform_file_size(path, &size) || (size >= 0x10000000ULL))
        {
            continue;
        }
        char *const bytes = g_platform_guard->temporary_buf_alloc(size + 1ULL, g_preview_owner);
        unsigned long long got = 0ULL;
        if ((bytes != EMBED_NULL) && platform_file_read(path, bytes, size + 1ULL, &got))
        {
            // the size is under the bound above, inside a word
            *file = (IncludeFile){bytes, (unsigned int)got};
        }
        else
        {
            g_platform_guard->buf_release(bytes, g_preview_owner);
        }
    }
}

// Whether the package or class named from `from` to before `to` of the text now loaded before. Where it did not, the
// call keeps the name as loaded. A name past the bound of a name, or past the bound of the table, counts as loaded
static int include_loaded(unsigned int from, unsigned int to)
{
    const unsigned int length = to - from;
    if ((length + 1u >= LATEX_NAME) || (s_loaded_count >= LATEX_INCLUDES))
    {
        return 1;
    }
    for (unsigned int at = 0u; at < s_loaded_count; at += 1u)
    {
        if ((cellul.len(&(CatenaFinitaCfg){.src = s_loaded[at], .cap = LATEX_NAME}) == length) &&
            (memor.cmp(&(MemoriaCfg){.src = s_loaded[at], .other = s_cli_latex.text + from, .bytes = length}) == 0))
        {
            return 1;
        }
    }
    memor.cpy(&(MemoriaCfg){.dst = s_loaded[s_loaded_count], .src = s_cli_latex.text + from, .bytes = length});
    s_loaded[s_loaded_count][length] = '\0';
    s_loaded_count += 1u;
    return 0;
}

static void include_read(const IncludeCtx *args);

// The text that the slot `read` holds walked in its turn, where it is there and the walk is not too deep. The text now
// is `args`'s own again after it
static void include_slot_walked(const IncludeCtx *args, unsigned int read)
{
    if ((s_include_files[read].bytes != EMBED_NULL) && (args->depth + 1u < LATEX_INCLUDE_DEPTH))
    {
        include_read(&(IncludeCtx){.text = s_include_files[read].bytes,
                                   .length = s_include_files[read].length,
                                   .depth = args->depth + 1u,
                                   .folder = args->folder});
    }
}

// The texts of the packages or the class that `command` names read into the table, each in its slot, and each walked
// in its turn. A package that loaded before takes a slot with no text
static void include_packages_read(const IncludeCtx *args, const IncludeCommand *command)
{
    const char *const table = (command->kind == LATEX_READS_CLASS) ? "classes" : "packages";
    for (unsigned int at = command->name[0]; (at < command->name[1]) && (s_file_count < LATEX_INCLUDES);)
    {
        unsigned int name[2];
        at = include_list_next(at, command->name[1], name);
        if (name[1] <= name[0])
        {
            continue;
        }
        const unsigned int read = s_file_count;
        s_include_files[read] = include_loaded(name[0], name[1])
                                    ? (IncludeFile){EMBED_NULL, 0u}
                                    : include_lines_read(table, args->text + name[0], name[1] - name[0]);
        s_file_count += 1u;
        include_slot_walked(args, read);
        s_cli_latex.text = args->text;
        s_cli_latex.length = args->length;
    }
}

// The text of `args` walked once: each command that reads reads its texts into the table and walks each in its turn. A
// comment reads nothing. The walk stops where the table fills, and goes no deeper than LATEX_INCLUDE_DEPTH texts
static void include_read(const IncludeCtx *args)
{
    const char *const text = args->text;
    unsigned int at = 0u;
    while (at < args->length)
    {
        s_cli_latex.text = text;
        s_cli_latex.length = args->length;
        at = (unsigned int)EMBED_CALL(text_at_size_classes.to_any, TextAtSizeClassesCfg, .text = text, .at = at,
                                      .size = args->length, .set = "\\%");
        if (at >= args->length)
        {
            return;
        }
        if (text[at] == '%')
        {
            at = (unsigned int)EMBED_CALL(text_at_size_classes.to_any, TextAtSizeClassesCfg, .text = text, .at = at,
                                          .size = args->length, .set = "\n");
            continue;
        }
        IncludeCommand command;
        at = include_command(at, args->length, &command);
        if ((command.kind == LATEX_READS_NONE) || (s_file_count >= LATEX_INCLUDES))
        {
            continue;
        }
        if ((command.kind == LATEX_READS_PACKAGE) || (command.kind == LATEX_READS_CLASS))
        {
            include_packages_read(args, &command);
            continue;
        }
        const unsigned int read = s_file_count;
        include_file_read(&(IncludeCtx){.folder = args->folder, .command = &command});
        include_slot_walked(args, read);
    }
}

static void include_join(const IncludeCtx *args);
static void include_slot_joined(const IncludeCtx *args);

// The text of the slot `*args->next` for the package or the class named from `name[0]` to before `name[1]` written
// out, and the slot passed. Marks of the join go about a text that is there:
// \@pushfilename[options]{name} before it and \@popfilename after it. The expansion reads the options of the
// command that loads it from them. No mark holds a newline, and so the lines stay as they are
static void include_marked_joined(const IncludeCtx *args, const unsigned int name[2])
{
    const IncludeFile *const file = &s_include_files[*args->next];
    const int marked = (file->bytes != EMBED_NULL) && (args->depth + 1u < LATEX_INCLUDE_DEPTH);
    const char *const text = args->text;
    const unsigned int *const options = args->command->options;
    if (marked)
    {
        EMBED_CALL(include_put, IncludeCtx, .out = args->out, .at = args->at, .lines = args->lines,
                   .bytes = "\\@pushfilename[", .count = 15ULL);
        EMBED_CALL(include_put, IncludeCtx, .out = args->out, .at = args->at, .lines = args->lines,
                   .bytes = text + options[0], .count = options[1] - options[0]);
        EMBED_CALL(include_put, IncludeCtx, .out = args->out, .at = args->at, .lines = args->lines, .bytes = "]{",
                   .count = 2ULL);
        EMBED_CALL(include_put, IncludeCtx, .out = args->out, .at = args->at, .lines = args->lines,
                   .bytes = text + name[0], .count = name[1] - name[0]);
        EMBED_CALL(include_put, IncludeCtx, .out = args->out, .at = args->at, .lines = args->lines, .bytes = "}",
                   .count = 1ULL);
    }
    include_slot_joined(args);
    if (marked)
    {
        EMBED_CALL(include_put, IncludeCtx, .out = args->out, .at = args->at, .lines = args->lines,
                   .bytes = "\\@popfilename ", .count = 14ULL);
    }
}

// The text of the slot `*args->next` written out where it is there and the walk is not too deep, and the slot passed.
// The text now is `args`'s own again after it
static void include_slot_joined(const IncludeCtx *args)
{
    const IncludeFile *const file = &s_include_files[*args->next];
    *args->next += 1u;
    if ((file->bytes != EMBED_NULL) && (args->depth + 1u < LATEX_INCLUDE_DEPTH))
    {
        include_join(&(IncludeCtx){.text = file->bytes,
                                   .length = file->length,
                                   .depth = args->depth + 1u,
                                   .out = args->out,
                                   .at = args->at,
                                   .lines = args->lines,
                                   .next = args->next,
                                   .added = args->added});
        s_cli_latex.text = args->text;
        s_cli_latex.length = args->length;
    }
}

// The text of `args` written out with each text that a command reads in its place, in the order of the first walk. A
// command that loads packages stays, and their texts come after it. A command at the top level leaves a span of the
// lines that its texts add
static void include_join(const IncludeCtx *args)
{
    const char *const text = args->text;
    unsigned int at = 0u;
    while (at < args->length)
    {
        s_cli_latex.text = text;
        s_cli_latex.length = args->length;
        unsigned int next = (unsigned int)EMBED_CALL(text_at_size_classes.to_any, TextAtSizeClassesCfg, .text = text,
                                                     .at = at, .size = args->length, .set = "\\%");
        if ((next < args->length) && (text[next] == '%'))
        {
            next = (unsigned int)EMBED_CALL(text_at_size_classes.to_any, TextAtSizeClassesCfg, .text = text, .at = next,
                                            .size = args->length, .set = "\n");
            EMBED_CALL(include_put, IncludeCtx, .out = args->out, .at = args->at, .lines = args->lines,
                       .bytes = text + at, .count = next - at);
            at = next;
            continue;
        }
        EMBED_CALL(include_put, IncludeCtx, .out = args->out, .at = args->at, .lines = args->lines, .bytes = text + at,
                   .count = next - at);
        if (next >= args->length)
        {
            return;
        }
        IncludeCommand command;
        const unsigned int past = include_command(next, args->length, &command);
        if ((command.kind == LATEX_READS_NONE) || (*args->next >= s_file_count))
        {
            EMBED_CALL(include_put, IncludeCtx, .out = args->out, .at = args->at, .lines = args->lines,
                       .bytes = text + next, .count = past - next);
            at = past;
            continue;
        }
        const int loads = (command.kind == LATEX_READS_PACKAGE) || (command.kind == LATEX_READS_CLASS);
        if (loads)
        {
            EMBED_CALL(include_put, IncludeCtx, .out = args->out, .at = args->at, .lines = args->lines,
                       .bytes = text + next, .count = past - next);
        }
        const unsigned int line = *args->lines;
        if (loads)
        {
            IncludeCtx marking = *args;
            marking.command = &command;
            for (unsigned int name_at = command.name[0]; (name_at < command.name[1]) && (*args->next < s_file_count);)
            {
                unsigned int name[2];
                name_at = include_list_next(name_at, command.name[1], name);
                if (name[1] > name[0])
                {
                    include_marked_joined(&marking, name);
                }
            }
        }
        else
        {
            const IncludeFile *const file = &s_include_files[*args->next];
            if (command.kind == LATEX_READS_IF_EXISTS)
            {
                const unsigned int *const kept = (file->bytes != EMBED_NULL) ? command.then : command.other;
                EMBED_CALL(include_put, IncludeCtx, .out = args->out, .at = args->at, .lines = args->lines,
                           .bytes = text + kept[0], .count = kept[1] - kept[0]);
            }
            // \include starts its file on a page of its own, and ends that page after it
            const char *const clear = (command.kind == LATEX_READS_INCLUDE) ? "\\clearpage " : "";
            const unsigned long long clear_bytes = (command.kind == LATEX_READS_INCLUDE) ? 11ULL : 0ULL;
            EMBED_CALL(include_put, IncludeCtx, .out = args->out, .at = args->at, .lines = args->lines, .bytes = clear,
                       .count = clear_bytes);
            include_slot_joined(args);
            EMBED_CALL(include_put, IncludeCtx, .out = args->out, .at = args->at, .lines = args->lines, .bytes = clear,
                       .count = clear_bytes);
        }
        if ((args->depth == 0u) && (args->out != EMBED_NULL) && (*args->lines != line) &&
            (s_cli_latex.spans < LATEX_INCLUDES))
        {
            s_cli_latex.span[s_cli_latex.spans] = (LatexSpan){.first = line + 1u,
                                                              .count = *args->lines - line,
                                                              .source = line - *args->added,
                                                              .before = *args->added};
            s_cli_latex.spans += 1u;
        }
        *args->added += (args->depth == 0u) ? (*args->lines - line) : 0u;
        at = command.past;
    }
}

// the texts read released, newest first, and the kernel after them
static void include_files_released(void)
{
    while (s_file_count != 0u)
    {
        s_file_count -= 1u;
        g_platform_guard->buf_release(s_include_files[s_file_count].bytes, g_preview_owner);
        s_include_files[s_file_count] = (IncludeFile){EMBED_NULL, 0u};
    }
    g_platform_guard->buf_release(s_kernel.bytes, g_preview_owner);
    s_kernel = (IncludeFile){EMBED_NULL, 0u};
}

// The kernel and the text joined into `out`, EMBED_NULL to count alone, at `at_out` bytes and `lines_out` lines. The
// kernel walks one deep, so that its commands leave no span of their own, and leaves one span of its lines
static void include_whole_joined(const char *text, unsigned int length, char *out, unsigned long long *at_out)
{
    unsigned int lines = 0u;
    unsigned int next = 0u;
    unsigned int added = 0u;
    if (s_kernel.bytes != EMBED_NULL)
    {
        include_join(&(IncludeCtx){.text = s_kernel.bytes,
                                   .length = s_kernel.length,
                                   .depth = 1u,
                                   .out = out,
                                   .at = at_out,
                                   .lines = &lines,
                                   .next = &next,
                                   .added = &added});
        if ((out != EMBED_NULL) && (lines != 0u))
        {
            s_cli_latex.span[0] = (LatexSpan){.first = 1u, .count = lines, .source = 0u, .before = 0u};
            s_cli_latex.spans = 1u;
        }
        added = lines;
        s_cli_latex.kernel_lines = lines;
    }
    include_join(&(IncludeCtx){
        .text = text, .length = length, .out = out, .at = at_out, .lines = &lines, .next = &next, .added = &added});
}

static char *latex_joined(const char *text, unsigned int length, const char *folder, unsigned int *length_out)
{
    *length_out = length;
    s_cli_latex.spans = 0u;
    s_cli_latex.kernel_lines = 0u;
    s_file_count = 0u;
    s_loaded_count = 0u;
    s_kernel = include_lines_read("kernel", EMBED_NULL, 0u);
    if (s_kernel.bytes != EMBED_NULL)
    {
        include_read(&(IncludeCtx){.text = s_kernel.bytes, .length = s_kernel.length, .depth = 1u, .folder = folder});
    }
    include_read(&(IncludeCtx){.text = text, .length = length, .depth = 0u, .folder = folder});
    if ((s_file_count == 0u) && (s_kernel.bytes == EMBED_NULL))
    {
        return EMBED_NULL;
    }
    unsigned long long counted = 0ULL;
    include_whole_joined(text, length, EMBED_NULL, &counted);
    char *const joined =
        (counted < 0xfffffff0ULL) ? g_platform_guard->temporary_buf_alloc(counted + 1ULL, g_preview_owner) : EMBED_NULL;
    if (joined == EMBED_NULL)
    {
        include_files_released();
        return EMBED_NULL;
    }
    unsigned long long written = 0ULL;
    s_cli_latex.spans = 0u;
    include_whole_joined(text, length, joined, &written);
    joined[written] = '\0';
    include_files_released();
    // the count is under the bound above, inside a word
    *length_out = (unsigned int)written;
    return joined;
}

static unsigned int latex_line_source(unsigned int line)
{
    unsigned int low = 0u;
    unsigned int high = s_cli_latex.spans;
    while (low < high)
    {
        const unsigned int middle = low + ((high - low) / 2u);
        if (s_cli_latex.span[middle].first <= line)
        {
            low = middle + 1u;
        }
        else
        {
            high = middle;
        }
    }
    if (low == 0u)
    {
        return line;
    }
    const LatexSpan *const span = &s_cli_latex.span[low - 1u];
    return (line < span->first + span->count) ? span->source : line - (span->before + span->count);
}

// A formula set as TeX sets math. The call reads the formula into a tree of nodes, then measures each
// node by the rules of the TeXbook's Appendix G in its style. Those are the space between two atoms by their classes,
// the scripts and the limits, and the fraction and the radical. Then the delimiters sized to what they hold. Last, it
// places each glyph and rule of the tree.
//
// The nodes are a static table at a bound. A formula that passes it keeps what it read up to there. The node at 0
// holds nothing, and the call gives it where the table is full, and drops what goes into it

// the bounds of the tables: the nodes of one formula, its arrays, and the columns of an array
#define MATH_NODES 8192u
#define MATH_ARRAYS 128u
#define MATH_COLUMNS 32u
#define MATH_ROWS 256u

// the kinds of node: a list, a glyph, a rule, a space, a fraction, a radical, and a pair of delimiters about a list.
// Then an accent, an array, a change of style, a line over or under a list, and a list set over or under another
#define MATH_LIST 0u
#define MATH_GLYPH 1u
#define MATH_RULE 2u
#define MATH_SPACE 3u
#define MATH_FRAC 4u
#define MATH_SQRT 5u
#define MATH_FENCE 6u
#define MATH_ACCENT 7u
#define MATH_ARRAY 8u
#define MATH_STYLE 9u
#define MATH_OVERLINE 10u
#define MATH_UNDERLINE 11u
#define MATH_STACK 12u

// the class of an inner atom, which a pair of delimiters makes, after the seven of latex_symbols.h
#define MATH_INNER 7u

// the flags of a node: limits over and under it in display style, no limits, a delimiter sized with its pair, and a
// large operator. Then a wide accent, a stack over its base, a style that the node forces, and a name the call does
// not know. Then a node that takes its room but draws nothing. Then limits over and under it in every style, a symbol
// that grows across to cover its base, and an accent under its base
#define MATH_LIMITS 1u
#define MATH_NOLIMITS 2u
#define MATH_SCALED 4u
#define MATH_LARGE 8u
#define MATH_WIDE 16u
#define MATH_OVER 32u
#define MATH_FORCED 64u
#define MATH_UNKNOWN 128u
#define MATH_HIDDEN 256u
#define MATH_ALWAYS 512u
#define MATH_STRETCH 1024u
#define MATH_UNDER 2048u

// The measures of math come from the MATH table of the math face (latex_metrics.h), in its units. LaTeX keeps three
// of TeX's own. The first is the space of a null delimiter, in thousandths of the style's em. The others are the
// factor and the shortfall that TeX sizes a delimiter by
#define MATH_NULL_DELIMITER 120
#define MATH_DELIMITER_FACTOR 901
#define MATH_DELIMITER_SHORT 500
// A fraction's value is the thickness of its rule in thousandths of a pixel, 0 where it has none. MATH_RULE_FACE
// gives it the face's thickness
#define MATH_RULE_FACE (-1)
// The size of the delimiters of a fraction in text style and in display style, in thousandths of the style's em. They
// are TeX's \delim2 and \delim1 of the ten point face
#define MATH_FRACTION_DELIMITER 1010
#define MATH_FRACTION_DELIMITER_DISPLAY 2390
// how a symbol grows: to its first size that covers the need, else of its pieces. Or to its first size that covers the
// need, else its largest. Or to its largest size within the need, at least its own
#define MATH_GROW_COVER 0u
#define MATH_GROW_SIZES 1u
#define MATH_GROW_WITHIN 2u
// the most pieces that one built symbol takes
#define MATH_PIECES 64u
// a row of an array: its strut above and below the baseline, and the gap between two columns and between two pairs.
// Then the added gap between two rows of an alignment
#define MATH_STRUT_HEIGHT 840
#define MATH_STRUT_DEPTH 360
#define MATH_COLUMN_GAP 1000
#define MATH_PAIR_GAP 2000
#define MATH_JOT 300

// One node: its kind, its glyph's character, and the character that draws it. That is a size of the glyph that grew,
// 0 for the glyph's own, or LATEX_NONE where its pieces are its children. Then its class, its flags, its glyph's em in
// pixels and its style. Then its children, the first and the last, and the next of its siblings.
//
// Then the two parts that its kind names, and its scripts. Then the characters of its delimiters, 0 for none, and a
// value its kind reads. Then its box, its place in its parent, and the shift of its own content inside its box. Places
// are in thousandths of a pixel
typedef struct
{
    unsigned int kind;
    unsigned int code;
    unsigned int drawn;
    unsigned int kind_class;
    unsigned int flags;
    unsigned int size;
    unsigned int style;
    unsigned int first;
    unsigned int last;
    unsigned int next;
    unsigned int part_a;
    unsigned int part_b;
    unsigned int sub;
    unsigned int sup;
    unsigned int left;
    unsigned int right;
    int value;
    int width;
    int height;
    int depth;
    int dx;
    int dy;
    int ox;
    int oy;
} MathNode;

// One array: its rows and columns, the alignment of each column, and the style of its cells. Then the gap between its
// columns and between its pairs of columns. Also whether its first row's baseline is the array's
typedef struct
{
    unsigned int rows;
    unsigned int cols;
    char align[MATH_COLUMNS];
    unsigned int cell_style;
    int gap;
    int pairs;
    int top;
} MathArray;

static MathNode s_nodes[MATH_NODES];
static unsigned int s_node_count;
static MathArray s_arrays[MATH_ARRAYS];
static unsigned int s_array_count;

// the space between two atoms by their classes, as TeX sets it: 0 none, 1 thin, 2 medium and 3 thick. A value past 4
// is that space less 4, in display and text style alone
static const unsigned char s_spacing[8][8] = {{0u, 1u, 6u, 7u, 0u, 0u, 0u, 5u}, {1u, 1u, 0u, 7u, 0u, 0u, 0u, 5u},
                                              {6u, 6u, 0u, 0u, 6u, 0u, 0u, 6u}, {7u, 7u, 0u, 0u, 7u, 0u, 0u, 7u},
                                              {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, {0u, 1u, 6u, 7u, 0u, 0u, 0u, 5u},
                                              {5u, 5u, 0u, 5u, 5u, 5u, 5u, 5u}, {5u, 1u, 6u, 7u, 5u, 0u, 5u, 5u}};

// the handlers of the commands of math, by name
#define MATH_DO_FRAC 1u
#define MATH_DO_BINOM 2u
#define MATH_DO_SQRT 3u
#define MATH_DO_LEFT 4u
#define MATH_DO_RIGHT 5u
#define MATH_DO_MIDDLE 6u
#define MATH_DO_BIG 7u
#define MATH_DO_ALPHABET 8u
#define MATH_DO_TEXT 9u
#define MATH_DO_OPERATOR 10u
#define MATH_DO_FUNCTION 11u
#define MATH_DO_ACCENT 12u
#define MATH_DO_OVERLINE 13u
#define MATH_DO_UNDERLINE 14u
#define MATH_DO_STACK 15u
#define MATH_DO_SPACE 16u
#define MATH_DO_LIMITS 17u
#define MATH_DO_STYLE 18u
#define MATH_DO_SKIP 19u
#define MATH_DO_NOTHING 20u
#define MATH_DO_PHANTOM 21u
#define MATH_DO_NOT 22u
#define MATH_DO_BEGIN 23u
#define MATH_DO_GLYPH 24u
#define MATH_DO_HSPACE 25u
#define MATH_DO_REF 26u
#define MATH_DO_COLOR 27u
#define MATH_DO_SPACED 28u
#define MATH_DO_COLON 29u
#define MATH_DO_CLASS 30u
#define MATH_DO_MOD 31u
#define MATH_DO_XARROW 32u
#define MATH_DO_INFIX 33u
#define MATH_DO_GENFRAC 34u

// One command of math: its name, its handler, and a value the handler reads, and a class
typedef struct
{
    const char *name;
    unsigned int handler;
    int value;
    unsigned int kind_class;
} MathCommand;

// the commands of math in the order of their names, for a search by halves
static const MathCommand s_math_commands[] = {
    {"Big", MATH_DO_BIG, 1800, CLI_LATEX_ORD},
    {"Bigg", MATH_DO_BIG, 3000, CLI_LATEX_ORD},
    {"Biggl", MATH_DO_BIG, 3000, CLI_LATEX_OPEN},
    {"Biggm", MATH_DO_BIG, 3000, CLI_LATEX_REL},
    {"Biggr", MATH_DO_BIG, 3000, CLI_LATEX_CLOSE},
    {"Bigl", MATH_DO_BIG, 1800, CLI_LATEX_OPEN},
    {"Bigm", MATH_DO_BIG, 1800, CLI_LATEX_REL},
    {"Bigr", MATH_DO_BIG, 1800, CLI_LATEX_CLOSE},
    {"Pr", MATH_DO_FUNCTION, 1, CLI_LATEX_OP},
    {"Vert", MATH_DO_GLYPH, 0x2016, CLI_LATEX_ORD},
    {"above", MATH_DO_INFIX, 1, 0u},
    {"abovewithdelims", MATH_DO_INFIX, 1, 1u},
    {"acute", MATH_DO_ACCENT, 0xB4, 0u},
    {"arccos", MATH_DO_FUNCTION, 0, CLI_LATEX_OP},
    {"arcsin", MATH_DO_FUNCTION, 0, CLI_LATEX_OP},
    {"arctan", MATH_DO_FUNCTION, 0, CLI_LATEX_OP},
    {"arg", MATH_DO_FUNCTION, 0, CLI_LATEX_OP},
    {"atop", MATH_DO_INFIX, 0, 0u},
    {"atopwithdelims", MATH_DO_INFIX, 0, 1u},
    {"bar", MATH_DO_ACCENT, 0xAF, 0u},
    {"begin", MATH_DO_BEGIN, 0, 0u},
    {"big", MATH_DO_BIG, 1200, CLI_LATEX_ORD},
    {"bigg", MATH_DO_BIG, 2400, CLI_LATEX_ORD},
    {"biggl", MATH_DO_BIG, 2400, CLI_LATEX_OPEN},
    {"biggm", MATH_DO_BIG, 2400, CLI_LATEX_REL},
    {"biggr", MATH_DO_BIG, 2400, CLI_LATEX_CLOSE},
    {"bigl", MATH_DO_BIG, 1200, CLI_LATEX_OPEN},
    {"bigm", MATH_DO_BIG, 1200, CLI_LATEX_REL},
    {"bigr", MATH_DO_BIG, 1200, CLI_LATEX_CLOSE},
    {"binom", MATH_DO_BINOM, -1, 0u},
    {"bm", MATH_DO_ALPHABET, LATEX_BOLD_ITALIC, 0u},
    {"bmod", MATH_DO_MOD, 0, CLI_LATEX_BIN},
    {"boldsymbol", MATH_DO_ALPHABET, LATEX_BOLD_ITALIC, 0u},
    {"brace", MATH_DO_INFIX, 0, 4u},
    {"brack", MATH_DO_INFIX, 0, 3u},
    {"breve", MATH_DO_ACCENT, 0x2D8, 0u},
    {"cfrac", MATH_DO_FRAC, LATEX_DISPLAY, 0u},
    {"check", MATH_DO_ACCENT, 0x2C7, 0u},
    {"choose", MATH_DO_INFIX, 0, 2u},
    {"colon", MATH_DO_COLON, ':', CLI_LATEX_ORD},
    {"color", MATH_DO_SKIP, 0, 0u},
    {"cos", MATH_DO_FUNCTION, 0, CLI_LATEX_OP},
    {"cosh", MATH_DO_FUNCTION, 0, CLI_LATEX_OP},
    {"cot", MATH_DO_FUNCTION, 0, CLI_LATEX_OP},
    {"coth", MATH_DO_FUNCTION, 0, CLI_LATEX_OP},
    {"csc", MATH_DO_FUNCTION, 0, CLI_LATEX_OP},
    {"dbinom", MATH_DO_BINOM, LATEX_DISPLAY, 0u},
    {"ddot", MATH_DO_ACCENT, 0xA8, 0u},
    {"deg", MATH_DO_FUNCTION, 0, CLI_LATEX_OP},
    {"det", MATH_DO_FUNCTION, 1, CLI_LATEX_OP},
    {"dfrac", MATH_DO_FRAC, LATEX_DISPLAY, 0u},
    {"dim", MATH_DO_FUNCTION, 0, CLI_LATEX_OP},
    {"displaystyle", MATH_DO_STYLE, LATEX_DISPLAY, 0u},
    {"dot", MATH_DO_ACCENT, 0x2D9, 0u},
    {"dots", MATH_DO_GLYPH, 0x2026, MATH_INNER},
    {"enspace", MATH_DO_SPACE, 9000, 0u},
    {"eqref", MATH_DO_REF, 1, 0u},
    {"exp", MATH_DO_FUNCTION, 0, CLI_LATEX_OP},
    {"frac", MATH_DO_FRAC, -1, 0u},
    {"gcd", MATH_DO_FUNCTION, 1, CLI_LATEX_OP},
    {"genfrac", MATH_DO_GENFRAC, 0, 0u},
    {"grave", MATH_DO_ACCENT, 0x2CB, 0u},
    {"hat", MATH_DO_ACCENT, 0x2C6, 0u},
    {"hbox", MATH_DO_TEXT, LATEX_UPRIGHT, 0u},
    {"hom", MATH_DO_FUNCTION, 0, CLI_LATEX_OP},
    {"hphantom", MATH_DO_PHANTOM, 0, 0u},
    {"hspace", MATH_DO_HSPACE, 0, 0u},
    {"iff", MATH_DO_SPACED, 0x27FA, CLI_LATEX_REL},
    {"impliedby", MATH_DO_SPACED, 0x27F8, CLI_LATEX_REL},
    {"implies", MATH_DO_SPACED, 0x27F9, CLI_LATEX_REL},
    {"inf", MATH_DO_FUNCTION, 1, CLI_LATEX_OP},
    {"ker", MATH_DO_FUNCTION, 0, CLI_LATEX_OP},
    {"lVert", MATH_DO_GLYPH, 0x2016, CLI_LATEX_OPEN},
    {"label", MATH_DO_SKIP, 0, 0u},
    {"left", MATH_DO_LEFT, 0, 0u},
    {"lg", MATH_DO_FUNCTION, 0, CLI_LATEX_OP},
    {"lim", MATH_DO_FUNCTION, 1, CLI_LATEX_OP},
    {"liminf", MATH_DO_FUNCTION, 1, CLI_LATEX_OP},
    {"limits", MATH_DO_LIMITS, MATH_ALWAYS, 0u},
    {"limsup", MATH_DO_FUNCTION, 1, CLI_LATEX_OP},
    {"ln", MATH_DO_FUNCTION, 0, CLI_LATEX_OP},
    {"log", MATH_DO_FUNCTION, 0, CLI_LATEX_OP},
    {"lvert", MATH_DO_GLYPH, '|', CLI_LATEX_OPEN},
    {"mathbb", MATH_DO_ALPHABET, LATEX_DOUBLE_STRUCK, 0u},
    {"mathbf", MATH_DO_ALPHABET, LATEX_BOLD, 0u},
    {"mathbin", MATH_DO_CLASS, 0, CLI_LATEX_BIN},
    {"mathcal", MATH_DO_ALPHABET, LATEX_SCRIPT_LETTERS, 0u},
    {"mathclose", MATH_DO_CLASS, 0, CLI_LATEX_CLOSE},
    {"mathfrak", MATH_DO_ALPHABET, LATEX_FRAKTUR, 0u},
    {"mathit", MATH_DO_ALPHABET, LATEX_ITALIC, 0u},
    {"mathnormal", MATH_DO_ALPHABET, LATEX_MATH_DEFAULT, 0u},
    {"mathop", MATH_DO_CLASS, 0, CLI_LATEX_OP},
    {"mathopen", MATH_DO_CLASS, 0, CLI_LATEX_OPEN},
    {"mathord", MATH_DO_CLASS, 0, CLI_LATEX_ORD},
    {"mathpunct", MATH_DO_CLASS, 0, CLI_LATEX_PUNCT},
    {"mathrel", MATH_DO_CLASS, 0, CLI_LATEX_REL},
    {"mathrm", MATH_DO_ALPHABET, LATEX_UPRIGHT, 0u},
    {"mathscr", MATH_DO_ALPHABET, LATEX_SCRIPT_LETTERS, 0u},
    {"mathsf", MATH_DO_ALPHABET, LATEX_SANS, 0u},
    {"mathtt", MATH_DO_ALPHABET, LATEX_MONOSPACE, 0u},
    {"max", MATH_DO_FUNCTION, 1, CLI_LATEX_OP},
    {"mbox", MATH_DO_TEXT, LATEX_UPRIGHT, 0u},
    {"medspace", MATH_DO_SPACE, 4000, 0u},
    {"middle", MATH_DO_MIDDLE, 0, 0u},
    {"min", MATH_DO_FUNCTION, 1, CLI_LATEX_OP},
    {"negthinspace", MATH_DO_SPACE, -3000, 0u},
    {"nolimits", MATH_DO_LIMITS, MATH_NOLIMITS, 0u},
    {"nonumber", MATH_DO_NOTHING, 0, 0u},
    {"not", MATH_DO_NOT, 0, 0u},
    {"notag", MATH_DO_NOTHING, 0, 0u},
    {"operatorname", MATH_DO_OPERATOR, 0, CLI_LATEX_OP},
    {"over", MATH_DO_INFIX, MATH_RULE_FACE, 0u},
    {"overbrace", MATH_DO_OVERLINE, 0x23DE, 0u},
    {"overleftarrow", MATH_DO_ACCENT, 0x2190, 2u},
    {"overleftrightarrow", MATH_DO_ACCENT, 0x2194, 2u},
    {"overline", MATH_DO_OVERLINE, 0, 0u},
    {"overrightarrow", MATH_DO_ACCENT, 0x2192, 2u},
    {"overset", MATH_DO_STACK, MATH_OVER, CLI_LATEX_ORD},
    {"overwithdelims", MATH_DO_INFIX, MATH_RULE_FACE, 1u},
    {"phantom", MATH_DO_PHANTOM, 0, 0u},
    {"pmb", MATH_DO_ALPHABET, LATEX_BOLD_ITALIC, 0u},
    {"pmod", MATH_DO_MOD, 1, CLI_LATEX_ORD},
    {"qquad", MATH_DO_SPACE, 36000, 0u},
    {"quad", MATH_DO_SPACE, 18000, 0u},
    {"rVert", MATH_DO_GLYPH, 0x2016, CLI_LATEX_CLOSE},
    {"ref", MATH_DO_REF, 0, 0u},
    {"right", MATH_DO_RIGHT, 0, 0u},
    {"rvert", MATH_DO_GLYPH, '|', CLI_LATEX_CLOSE},
    {"scriptscriptstyle", MATH_DO_STYLE, LATEX_SCRIPTSCRIPT, 0u},
    {"scriptstyle", MATH_DO_STYLE, LATEX_SCRIPT, 0u},
    {"sec", MATH_DO_FUNCTION, 0, CLI_LATEX_OP},
    {"sin", MATH_DO_FUNCTION, 0, CLI_LATEX_OP},
    {"sinh", MATH_DO_FUNCTION, 0, CLI_LATEX_OP},
    {"smash", MATH_DO_NOTHING, 0, 0u},
    {"sqrt", MATH_DO_SQRT, 0, 0u},
    {"stackrel", MATH_DO_STACK, MATH_OVER, CLI_LATEX_REL},
    {"sup", MATH_DO_FUNCTION, 1, CLI_LATEX_OP},
    {"tag", MATH_DO_SKIP, 0, 0u},
    {"tan", MATH_DO_FUNCTION, 0, CLI_LATEX_OP},
    {"tanh", MATH_DO_FUNCTION, 0, CLI_LATEX_OP},
    {"tbinom", MATH_DO_BINOM, LATEX_TEXT, 0u},
    {"text", MATH_DO_TEXT, LATEX_UPRIGHT, 0u},
    {"textbf", MATH_DO_TEXT, LATEX_BOLD, 0u},
    {"textcolor", MATH_DO_COLOR, 0, 0u},
    {"textit", MATH_DO_TEXT, LATEX_ITALIC, 0u},
    {"textnormal", MATH_DO_TEXT, LATEX_UPRIGHT, 0u},
    {"textrm", MATH_DO_TEXT, LATEX_UPRIGHT, 0u},
    {"textsf", MATH_DO_TEXT, LATEX_SANS, 0u},
    {"textstyle", MATH_DO_STYLE, LATEX_TEXT, 0u},
    {"texttt", MATH_DO_TEXT, LATEX_MONOSPACE, 0u},
    {"textup", MATH_DO_TEXT, LATEX_UPRIGHT, 0u},
    {"tfrac", MATH_DO_FRAC, LATEX_TEXT, 0u},
    {"thickspace", MATH_DO_SPACE, 5000, 0u},
    {"thinspace", MATH_DO_SPACE, 3000, 0u},
    {"tilde", MATH_DO_ACCENT, 0x2DC, 0u},
    {"underbrace", MATH_DO_UNDERLINE, 0x23DF, 0u},
    {"underleftarrow", MATH_DO_ACCENT, 0x2190, 3u},
    {"underleftrightarrow", MATH_DO_ACCENT, 0x2194, 3u},
    {"underline", MATH_DO_UNDERLINE, 0, 0u},
    {"underrightarrow", MATH_DO_ACCENT, 0x2192, 3u},
    {"underset", MATH_DO_STACK, 0, CLI_LATEX_ORD},
    {"vec", MATH_DO_ACCENT, 0x20D7, 0u},
    {"vert", MATH_DO_GLYPH, '|', CLI_LATEX_ORD},
    {"vphantom", MATH_DO_PHANTOM, 0, 0u},
    {"widehat", MATH_DO_ACCENT, 0x2C6, 1u},
    {"widetilde", MATH_DO_ACCENT, 0x2DC, 1u},
    {"xLeftarrow", MATH_DO_XARROW, 0x21D0, CLI_LATEX_REL},
    {"xLeftrightarrow", MATH_DO_XARROW, 0x21D4, CLI_LATEX_REL},
    {"xRightarrow", MATH_DO_XARROW, 0x21D2, CLI_LATEX_REL},
    {"xleftarrow", MATH_DO_XARROW, 0x2190, CLI_LATEX_REL},
    {"xleftrightarrow", MATH_DO_XARROW, 0x2194, CLI_LATEX_REL},
    {"xrightarrow", MATH_DO_XARROW, 0x2192, CLI_LATEX_REL},
};
#define MATH_COMMANDS (EMBED_SIZEOF(s_math_commands) / EMBED_SIZEOF(s_math_commands[0]))

// The arguments of the calls of this file. Where a call reads `cramped`, 1 sets its node in the cramped form of its
// style. TeX sets a denominator, a subscript, a radicand and the base of an accent in that form
typedef struct
{
    unsigned int from;
    unsigned int to;
    unsigned int alphabet;
    unsigned int depth;
    unsigned int list;
    unsigned int node;
    unsigned int style;
    unsigned int cramped;
    unsigned int size;
    int x;
    int y;
    unsigned int role;
    unsigned int code;
    unsigned int kind_class;
    const char *name;
    unsigned int length;
} MathCtx;

// a new node of the kind `kind`, empty, its parts none: its place, 0 where the table is full
EMBED_INLINE unsigned int math_node(const MathCtx *args)
{
    if (s_node_count >= MATH_NODES)
    {
        return 0u;
    }
    const unsigned int at = s_node_count;
    s_node_count += 1u;
    s_nodes[at] = (MathNode){.kind = args->node,
                             .kind_class = CLI_LATEX_ORD,
                             .first = LATEX_NONE,
                             .last = LATEX_NONE,
                             .next = LATEX_NONE,
                             .part_a = LATEX_NONE,
                             .part_b = LATEX_NONE,
                             .sub = LATEX_NONE,
                             .sup = LATEX_NONE};
    return at;
}

// the node `node` put after the children of `list`, dropped where either is the node at 0
EMBED_INLINE void math_append(const MathCtx *args)
{
    if ((args->list == 0u) || (args->node == 0u) || (args->list == LATEX_NONE) || (args->node == LATEX_NONE))
    {
        return;
    }
    MathNode *const list = &s_nodes[args->list];
    if (list->first == LATEX_NONE)
    {
        list->first = args->node;
    }
    else
    {
        s_nodes[list->last].next = args->node;
    }
    list->last = args->node;
}

// a glyph node of `code` in the class `kind_class`
EMBED_INLINE unsigned int math_glyph(const MathCtx *args)
{
    const unsigned int node = EMBED_CALL(math_node, MathCtx, .node = MATH_GLYPH);
    s_nodes[node].code = args->code;
    s_nodes[node].kind_class = args->kind_class;
    return node;
}

// whether `code` is a Greek letter, small or capital, or one of the symbols of the small letters
EMBED_INLINE int math_greek_small(const MathCtx *args)
{
    const unsigned int code = args->code;
    return ((code >= 0x3B1u) && (code <= 0x3C9u)) || (code == 0x3D1u) || (code == 0x3D5u) || (code == 0x3D6u) ||
           (code == 0x3F0u) || (code == 0x3F1u) || (code == 0x3F5u);
}

// the node of the character `code` in the alphabet `alphabet`, with its class as TeX gives a typed character
EMBED_INLINE unsigned int math_character(const MathCtx *args)
{
    unsigned int code = args->code;
    unsigned int kind_class = CLI_LATEX_ORD;
    const int letter = ((code >= 'A') && (code <= 'Z')) || ((code >= 'a') && (code <= 'z'));
    const int digit = (code >= '0') && (code <= '9');
    const int capital_greek = (code >= 0x391u) && (code <= 0x3A9u);
    const int small_greek = EMBED_CALL(math_greek_small, MathCtx, .code = code);
    if (letter || small_greek)
    {
        code = latex_letter_code(code, (args->alphabet == LATEX_MATH_DEFAULT) ? LATEX_ITALIC : args->alphabet);
    }
    else if (digit || capital_greek)
    {
        code = latex_letter_code(code, (args->alphabet == LATEX_MATH_DEFAULT) ? LATEX_UPRIGHT : args->alphabet);
    }
    else
    {
        switch (code)
        {
        case '+':
            kind_class = CLI_LATEX_BIN;
            break;
        case '-':
            code = 0x2212u;
            kind_class = CLI_LATEX_BIN;
            break;
        case '*':
            code = 0x2217u;
            kind_class = CLI_LATEX_BIN;
            break;
        case '=':
        case '<':
        case '>':
        case ':':
            kind_class = CLI_LATEX_REL;
            break;
        case ',':
        case ';':
            kind_class = CLI_LATEX_PUNCT;
            break;
        case '(':
        case '[':
            kind_class = CLI_LATEX_OPEN;
            break;
        case ')':
        case ']':
        case '!':
        case '?':
            kind_class = CLI_LATEX_CLOSE;
            break;
        default:
            break;
        }
    }
    return EMBED_CALL(math_glyph, MathCtx, .code = code, .kind_class = kind_class);
}

// the command of math named by `name` of `length` bytes, EMBED_NULL where none is. A search by halves finds it
EMBED_INLINE const MathCommand *math_command(const MathCtx *args)
{
    unsigned int low = 0u;
    unsigned int high = MATH_COMMANDS;
    while (low < high)
    {
        const unsigned int middle = low + ((high - low) / 2u);
        const char *const name = s_math_commands[middle].name;
        const unsigned int length = (unsigned int)cellul.len(&(CatenaFinitaCfg){.src = name, .cap = LATEX_NAME});
        const unsigned int shorter = (length < args->length) ? length : args->length;
        embed_iword order = memor.cmp(&(MemoriaCfg){.src = name, .other = args->name, .bytes = shorter});
        order = (order != 0) ? order : ((length < args->length) ? -1 : ((length > args->length) ? 1 : 0));
        if (order == 0)
        {
            return &s_math_commands[middle];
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
    return EMBED_NULL;
}

static unsigned int latex_rows(unsigned int from, unsigned int to, unsigned int (*ranges_out)[2], unsigned int capacity,
                               int cells)
{
    const char *const text = s_cli_latex.text;
    unsigned int count = 0u;
    unsigned int start = from;
    unsigned int at = from;
    int braces = 0;
    int environments = 0;
    while ((at < to) && (count + 1u < capacity))
    {
        at = (unsigned int)EMBED_CALL(text_at_size_classes.to_any, TextAtSizeClassesCfg, .text = text, .at = at,
                                      .size = to, .set = cells ? "{}\\&" : "{}\\");
        if (at >= to)
        {
            break;
        }
        const char byte = text[at];
        if (byte == '{')
        {
            braces += 1;
            at += 1u;
            continue;
        }
        if (byte == '}')
        {
            braces -= 1;
            at += 1u;
            continue;
        }
        if (byte == '&')
        {
            if ((braces == 0) && (environments == 0))
            {
                ranges_out[count][0] = start;
                ranges_out[count][1] = at;
                count += 1u;
                start = at + 1u;
            }
            at += 1u;
            continue;
        }
        const unsigned int name_end = latex_name_end(at + 1u, to);
        const unsigned int length = name_end - (at + 1u);
        if ((length == 5u) && (memor.cmp(&(MemoriaCfg){.src = text + at + 1u, .other = "begin", .bytes = 5u}) == 0))
        {
            environments += 1;
        }
        else if ((length == 3u) && (memor.cmp(&(MemoriaCfg){.src = text + at + 1u, .other = "end", .bytes = 3u}) == 0))
        {
            environments -= 1;
        }
        else if (!cells && (length == 1u) && (text[at + 1u] == '\\') && (braces == 0) && (environments == 0))
        {
            ranges_out[count][0] = start;
            ranges_out[count][1] = at;
            count += 1u;
            unsigned int after = latex_blank_end(name_end, to);
            after = ((after < to) && (text[after] == '[')) ? latex_bracket_end(after, to) + 1u : name_end;
            start = (after < to) ? after : to;
        }
        at = name_end;
    }
    // the last row, where it holds more than blanks
    const unsigned int rest = latex_blank_end(start, to);
    if ((rest < to) || (count == 0u) || cells)
    {
        ranges_out[count][0] = start;
        ranges_out[count][1] = to;
        count += 1u;
    }
    return count;
}

static unsigned int math_list(const MathCtx *args);

// the argument from `from`, a group or one token, read as a list in `alphabet`. The list goes into `node`'s place of
// `*list_out`. Gives the place past the argument
static unsigned int math_argument(const MathCtx *args, unsigned int *list_out)
{
    const char *const text = s_cli_latex.text;
    const unsigned int at = latex_blank_end(args->from, args->to);
    unsigned int range[2] = {at, at};
    unsigned int past = at;
    if (at >= args->to)
    {
        range[1] = at;
    }
    else if (text[at] == '{')
    {
        const unsigned int close = latex_group_end(at, args->to);
        range[0] = at + 1u;
        range[1] = close;
        past = (close < args->to) ? close + 1u : args->to;
    }
    else if (text[at] == '\\')
    {
        range[1] = latex_name_end(at + 1u, args->to);
        past = range[1];
    }
    else
    {
        unsigned long long bytes = 1ULL;
        (void)EMBED_CALL(utf8_at.character, Utf8AtCfg, .text = text, .at = at, .size = args->to, .length = &bytes);
        // a character is at max four bytes
        range[1] = at + (unsigned int)bytes;
        past = range[1];
    }
    *list_out =
        math_list(&(MathCtx){.from = range[0], .to = range[1], .alphabet = args->alphabet, .depth = args->depth + 1u});
    return past;
}

// the option in brackets at `from` read as a list, into `*list_out`, LATEX_NONE where none is: the place past it
static unsigned int math_option(const MathCtx *args, unsigned int *list_out)
{
    const char *const text = s_cli_latex.text;
    const unsigned int at = latex_blank_end(args->from, args->to);
    *list_out = LATEX_NONE;
    if ((at >= args->to) || (text[at] != '['))
    {
        return args->from;
    }
    const unsigned int close = latex_bracket_end(at, args->to);
    *list_out =
        math_list(&(MathCtx){.from = at + 1u, .to = close, .alphabet = args->alphabet, .depth = args->depth + 1u});
    return (close < args->to) ? close + 1u : args->to;
}

// the delimiter after \left, \right, \middle or \big at `from`: its character into `*code_out`, 0 for the null one.
// The place past it
static unsigned int math_delimiter(const MathCtx *args, unsigned int *code_out)
{
    const char *const text = s_cli_latex.text;
    const unsigned int at = latex_blank_end(args->from, args->to);
    *code_out = 0u;
    if (at >= args->to)
    {
        return at;
    }
    if (text[at] != '\\')
    {
        *code_out = (text[at] == '.') ? 0u : (unsigned char)text[at];
        return at + 1u;
    }
    const unsigned int name = at + 1u;
    const unsigned int name_end = latex_name_end(name, args->to);
    const unsigned int length = name_end - name;
    if (length == 1u)
    {
        const char byte = text[name];
        *code_out = (byte == '|') ? 0x2016u : (unsigned char)byte;
        return name_end;
    }
    const MathCommand *const command = EMBED_CALL(math_command, MathCtx, .name = text + name, .length = length);
    if ((command != EMBED_NULL) && (command->handler == MATH_DO_GLYPH))
    {
        *code_out = (unsigned int)command->value;
        return name_end;
    }
    unsigned int kind = 0u;
    *code_out = latex_symbol(text + name, length, &kind);
    return name_end;
}

// the text of a \text from `from` to before `to` as a list of glyphs in `alphabet`, a space a space's width. A
// formula inside it reads as math
static unsigned int math_text(const MathCtx *args)
{
    const char *const text = s_cli_latex.text;
    const unsigned int list = EMBED_CALL(math_node, MathCtx, .node = MATH_LIST);
    unsigned int at = args->from;
    while (at < args->to)
    {
        const char byte = text[at];
        if ((byte == ' ') || (byte == '\n') || (byte == '\t') || (byte == '~'))
        {
            const unsigned int space = EMBED_CALL(math_node, MathCtx, .node = MATH_SPACE);
            s_nodes[space].value = 6000;
            EMBED_CALL(math_append, MathCtx, .list = list, .node = space);
            at = (unsigned int)EMBED_CALL(text_at_size_classes.end_any, TextAtSizeClassesCfg, .text = text, .at = at,
                                          .size = args->to, .set = " \n\t~\x1f");
            continue;
        }
        if (byte == '$')
        {
            const unsigned int close =
                (unsigned int)EMBED_CALL(text_at_size_classes.to_any, TextAtSizeClassesCfg, .text = text, .at = at + 1u,
                                         .size = args->to, .set = "$");
            EMBED_CALL(math_append, MathCtx, .list = list,
                       .node = math_list(&(MathCtx){
                           .from = at + 1u, .to = close, .alphabet = LATEX_MATH_DEFAULT, .depth = args->depth + 1u}));
            at = (close < args->to) ? close + 1u : args->to;
            continue;
        }
        if ((byte == '{') || (byte == '}') || (byte == '\x1f'))
        {
            at += 1u;
            continue;
        }
        if ((byte == '\\') && (at + 1u < args->to))
        {
            const unsigned int name_end = latex_name_end(at + 1u, args->to);
            if (name_end == at + 2u)
            {
                EMBED_CALL(math_append, MathCtx, .list = list,
                           .node = EMBED_CALL(math_glyph, MathCtx, .code = (unsigned char)text[at + 1u],
                                              .kind_class = CLI_LATEX_ORD));
            }
            at = name_end;
            continue;
        }
        unsigned long long bytes = 1ULL;
        const unsigned int code =
            EMBED_CALL(utf8_at.character, Utf8AtCfg, .text = text, .at = at, .size = args->to, .length = &bytes);
        EMBED_CALL(math_append, MathCtx, .list = list,
                   .node = EMBED_CALL(math_glyph, MathCtx, .code = latex_letter_code(code, args->alphabet),
                                      .kind_class = CLI_LATEX_ORD));
        // a character is at max four bytes
        at += (unsigned int)bytes;
    }
    return list;
}

// the name of an operator from `from` to before `to` as a list of upright glyphs in the class of an operator
static unsigned int math_operator(const MathCtx *args)
{
    const unsigned int list =
        math_text(&(MathCtx){.from = args->from, .to = args->to, .alphabet = LATEX_UPRIGHT, .depth = args->depth});
    s_nodes[list].kind_class = CLI_LATEX_OP;
    return list;
}

// the environment of math whose \begin's name runs to `from`: its rows and cells with its delimiters.
// The place past its \end
static unsigned int math_environment(const MathCtx *args)
{
    const char *const text = s_cli_latex.text;
    unsigned int env[2] = {0u, 0u};
    unsigned int at = latex_blank_end(args->from, args->to);
    if ((at >= args->to) || (text[at] != '{'))
    {
        return at;
    }
    const unsigned int close = latex_group_end(at, args->to);
    env[0] = at + 1u;
    env[1] = close;
    at = (close < args->to) ? close + 1u : args->to;
    const unsigned int length = env[1] - env[0];
    char ending[LATEX_NEEDLE];
    if (length + 10u >= LATEX_NEEDLE - 8u)
    {
        return at;
    }
    memor.cpy(&(MemoriaCfg){.dst = ending, .src = "\\end{", .bytes = 5u});
    memor.cpy(&(MemoriaCfg){.dst = ending + 5u, .src = text + env[0], .bytes = length});
    ending[5u + length] = '}';
    ending[6u + length] = '\0';
    // the \end of this environment, past each one of the same name inside it
    char opening[LATEX_NEEDLE];
    memor.cpy(&(MemoriaCfg){.dst = opening, .src = "\\begin{", .bytes = 7u});
    memor.cpy(&(MemoriaCfg){.dst = opening + 7u, .src = text + env[0], .bytes = length});
    opening[7u + length] = '}';
    opening[8u + length] = '\0';
    unsigned int search = at;
    unsigned int end = args->to;
    int open = 1;
    while (open > 0)
    {
        const char *const ended = cellul.find(&(CatenaFinitaCfg){.src = text + search,
                                                                 .cap = args->to - search,
                                                                 .other = ending,
                                                                 .other_cap = LATEX_NEEDLE - 8u,
                                                                 .other_len = 6u + length});
        if (ended == EMBED_NULL)
        {
            end = args->to;
            break;
        }
        const char *const begun = cellul.find(&(CatenaFinitaCfg){.src = text + search,
                                                                 .cap = (unsigned int)(ended - text) - search,
                                                                 .other = opening,
                                                                 .other_cap = LATEX_NEEDLE - 8u,
                                                                 .other_len = 8u + length});
        if (begun != EMBED_NULL)
        {
            open += 1;
            // a place inside the text is far inside what a word holds
            search = (unsigned int)(begun - text) + 8u + length;
            continue;
        }
        open -= 1;
        end = (unsigned int)(ended - text);
        search = end + 6u + length;
    }
    const unsigned int body = at;
    const unsigned int past = (end < args->to) ? end + 6u + length : args->to;
    if (s_array_count >= MATH_ARRAYS)
    {
        return past;
    }
    MathArray *const array = &s_arrays[s_array_count];
    *array = (MathArray){.cell_style = LATEX_TEXT, .gap = MATH_COLUMN_GAP};
    const unsigned int node = EMBED_CALL(math_node, MathCtx, .node = MATH_ARRAY);
    s_nodes[node].value = (int)s_array_count;
    s_array_count += 1u;
    const char *const name = text + env[0];
    char fill = 'c';
    unsigned int cell_from = body;
    if ((length == 5u) && (memor.cmp(&(MemoriaCfg){.src = name, .other = "cases", .bytes = 5u}) == 0))
    {
        s_nodes[node].left = '{';
        fill = 'l';
    }
    else if ((length == 6u) && (memor.cmp(&(MemoriaCfg){.src = name, .other = "dcases", .bytes = 6u}) == 0))
    {
        s_nodes[node].left = '{';
        array->cell_style = LATEX_DISPLAY;
        fill = 'l';
    }
    else if ((length == 7u) && (memor.cmp(&(MemoriaCfg){.src = name, .other = "pmatrix", .bytes = 7u}) == 0))
    {
        s_nodes[node].left = '(';
        s_nodes[node].right = ')';
    }
    else if ((length == 7u) && (memor.cmp(&(MemoriaCfg){.src = name, .other = "bmatrix", .bytes = 7u}) == 0))
    {
        s_nodes[node].left = '[';
        s_nodes[node].right = ']';
    }
    else if ((length == 7u) && (memor.cmp(&(MemoriaCfg){.src = name, .other = "Bmatrix", .bytes = 7u}) == 0))
    {
        s_nodes[node].left = '{';
        s_nodes[node].right = '}';
    }
    else if ((length == 7u) && (memor.cmp(&(MemoriaCfg){.src = name, .other = "vmatrix", .bytes = 7u}) == 0))
    {
        s_nodes[node].left = '|';
        s_nodes[node].right = '|';
    }
    else if ((length == 7u) && (memor.cmp(&(MemoriaCfg){.src = name, .other = "Vmatrix", .bytes = 7u}) == 0))
    {
        s_nodes[node].left = 0x2016u;
        s_nodes[node].right = 0x2016u;
    }
    else if ((length == 11u) && (memor.cmp(&(MemoriaCfg){.src = name, .other = "smallmatrix", .bytes = 11u}) == 0))
    {
        array->cell_style = LATEX_SCRIPT;
        array->gap = MATH_COLUMN_GAP / 2;
    }
    else if (((length == 7u) && (memor.cmp(&(MemoriaCfg){.src = name, .other = "aligned", .bytes = 7u}) == 0)) ||
             ((length == 5u) && (memor.cmp(&(MemoriaCfg){.src = name, .other = "split", .bytes = 5u}) == 0)) ||
             ((length == 9u) && (memor.cmp(&(MemoriaCfg){.src = name, .other = "alignedat", .bytes = 9u}) == 0)))
    {
        array->cell_style = LATEX_DISPLAY;
        array->pairs = 1;
        array->gap = 0;
        if (length == 9u)
        {
            unsigned int skipped[2] = {0u, 0u};
            const unsigned int arg = latex_blank_end(cell_from, end);
            if ((arg < end) && (text[arg] == '{'))
            {
                skipped[1] = latex_group_end(arg, end);
                cell_from = (skipped[1] < end) ? skipped[1] + 1u : end;
            }
        }
    }
    else if ((length == 8u) && (memor.cmp(&(MemoriaCfg){.src = name, .other = "gathered", .bytes = 8u}) == 0))
    {
        array->cell_style = LATEX_DISPLAY;
    }
    else if ((length == 5u) && (memor.cmp(&(MemoriaCfg){.src = name, .other = "array", .bytes = 5u}) == 0))
    {
        // the column specification: l, c and r, and every other byte passed over
        const unsigned int spec = latex_blank_end(cell_from, end);
        if ((spec < end) && (text[spec] == '{'))
        {
            const unsigned int spec_end = latex_group_end(spec, end);
            unsigned int column = 0u;
            unsigned int walk = spec + 1u;
            while ((walk < spec_end) && (column < MATH_COLUMNS))
            {
                walk = (unsigned int)EMBED_CALL(text_at_size_classes.to_any, TextAtSizeClassesCfg, .text = text,
                                                .at = walk, .size = spec_end, .set = "lcr");
                if (walk < spec_end)
                {
                    array->align[column] = text[walk];
                    column += 1u;
                    walk += 1u;
                }
            }
            cell_from = (spec_end < end) ? spec_end + 1u : end;
        }
    }
    unsigned int rows[MATH_ROWS][2];
    const unsigned int row_count = latex_rows(cell_from, end, rows, MATH_ROWS, 0);
    unsigned int cols = 0u;
    for (unsigned int row = 0u; row < row_count; row += 1u)
    {
        unsigned int cells[MATH_COLUMNS][2];
        const unsigned int cell_count = latex_rows(rows[row][0], rows[row][1], cells, MATH_COLUMNS, 1);
        cols = (cell_count > cols) ? cell_count : cols;
    }
    array->rows = row_count;
    array->cols = cols;
    for (unsigned int column = 0u; column < cols; column += 1u)
    {
        if (array->align[column] == '\0')
        {
            array->align[column] = array->pairs ? (((column % 2u) == 0u) ? 'r' : 'l') : fill;
        }
    }
    for (unsigned int row = 0u; row < row_count; row += 1u)
    {
        unsigned int cells[MATH_COLUMNS][2];
        const unsigned int cell_count = latex_rows(rows[row][0], rows[row][1], cells, MATH_COLUMNS, 1);
        for (unsigned int column = 0u; column < cols; column += 1u)
        {
            const unsigned int cell = (column < cell_count) ? math_list(&(MathCtx){.from = cells[column][0],
                                                                                   .to = cells[column][1],
                                                                                   .alphabet = LATEX_MATH_DEFAULT,
                                                                                   .depth = args->depth + 1u})
                                                            : EMBED_CALL(math_node, MathCtx, .node = MATH_LIST);
            // the left of the second column of a pair starts a relation, as an empty atom before it sets
            if (array->pairs && ((column % 2u) == 1u))
            {
                const unsigned int empty = EMBED_CALL(math_node, MathCtx, .node = MATH_LIST);
                const unsigned int wrapped = EMBED_CALL(math_node, MathCtx, .node = MATH_LIST);
                EMBED_CALL(math_append, MathCtx, .list = wrapped, .node = empty);
                s_nodes[cell].kind_class = CLI_LATEX_ORD;
                EMBED_CALL(math_append, MathCtx, .list = wrapped, .node = cell);
                EMBED_CALL(math_append, MathCtx, .list = node, .node = wrapped);
                continue;
            }
            EMBED_CALL(math_append, MathCtx, .list = node, .node = cell);
        }
    }
    EMBED_CALL(math_append, MathCtx, .list = args->list, .node = node);
    return past;
}

// the command whose backslash is at `from` read into the list `list`: the place past it and its arguments
static unsigned int math_command_read(const MathCtx *args)
{
    const char *const text = s_cli_latex.text;
    const unsigned int name = args->from + 1u;
    const unsigned int name_end = latex_name_end(name, args->to);
    const unsigned int length = name_end - name;
    const unsigned int list = args->list;
    if (length == 0u)
    {
        return name_end;
    }
    if (!ascii.in(&(AsciiCfg){.type = MMGR_ASCII_ALPHA, .byte = (embed_u8)text[name]}))
    {
        const char byte = text[name];
        int space = 0;
        unsigned int code = (unsigned char)byte;
        unsigned int kind_class = CLI_LATEX_ORD;
        switch (byte)
        {
        case ',':
            space = 3000;
            break;
        case ':':
        case '>':
            space = 4000;
            break;
        case ';':
            space = 5000;
            break;
        case '!':
            space = -3000;
            break;
        case ' ':
            space = 6000;
            break;
        case '{':
            kind_class = CLI_LATEX_OPEN;
            break;
        case '}':
            kind_class = CLI_LATEX_CLOSE;
            break;
        case '|':
            code = 0x2016u;
            break;
        case '\\':
            return name_end;
        default:
            break;
        }
        const unsigned int node = (space != 0)
                                      ? EMBED_CALL(math_node, MathCtx, .node = MATH_SPACE)
                                      : EMBED_CALL(math_glyph, MathCtx, .code = code, .kind_class = kind_class);
        s_nodes[node].value = space;
        EMBED_CALL(math_append, MathCtx, .list = list, .node = node);
        return name_end;
    }
    const MathCommand *const command = EMBED_CALL(math_command, MathCtx, .name = text + name, .length = length);
    const int starred = (name_end < args->to) && (text[name_end] == '*');
    unsigned int at = starred ? name_end + 1u : name_end;
    const MathCtx reading = {.from = at, .to = args->to, .alphabet = args->alphabet, .depth = args->depth};
    if (command == EMBED_NULL)
    {
        unsigned int kind = CLI_LATEX_ORD;
        unsigned int code = latex_symbol(text + name, length, &kind);
        if (code == 0u)
        {
            // a name that the call does not know shows as its text, with a mark
            const unsigned int shown = math_text(
                &(MathCtx){.from = args->from, .to = name_end, .alphabet = LATEX_UPRIGHT, .depth = args->depth});
            s_nodes[shown].flags |= MATH_UNKNOWN;
            EMBED_CALL(math_append, MathCtx, .list = list, .node = shown);
            return name_end;
        }
        if (EMBED_CALL(math_greek_small, MathCtx, .code = code) || ((code >= 0x391u) && (code <= 0x3A9u)) ||
            (code == 0x2202u))
        {
            code = latex_letter_code(code, (args->alphabet == LATEX_MATH_DEFAULT)
                                               ? (((code >= 0x391u) && (code <= 0x3A9u)) ? LATEX_UPRIGHT : LATEX_ITALIC)
                                               : args->alphabet);
        }
        const unsigned int node = EMBED_CALL(math_glyph, MathCtx, .code = code, .kind_class = kind);
        if (kind == CLI_LATEX_OP)
        {
            // the integrals take their scripts beside them, and every other large operator over and under
            const int integral = (code >= 0x222Bu) && (code <= 0x2233u);
            s_nodes[node].flags |= MATH_LARGE | (integral ? MATH_NOLIMITS : MATH_LIMITS);
        }
        EMBED_CALL(math_append, MathCtx, .list = list, .node = node);
        return name_end;
    }
    unsigned int first = LATEX_NONE;
    unsigned int second = LATEX_NONE;
    switch (command->handler)
    {
    case MATH_DO_FRAC:
    case MATH_DO_BINOM: {
        const unsigned int node = EMBED_CALL(math_node, MathCtx, .node = MATH_FRAC);
        at = math_argument(&reading, &first);
        at = math_argument(&(MathCtx){.from = at, .to = args->to, .alphabet = args->alphabet, .depth = args->depth},
                           &second);
        s_nodes[node].part_a = first;
        s_nodes[node].part_b = second;
        s_nodes[node].value = (command->handler == MATH_DO_FRAC) ? MATH_RULE_FACE : 0;
        if (command->handler == MATH_DO_BINOM)
        {
            s_nodes[node].left = '(';
            s_nodes[node].right = ')';
        }
        if (command->value >= 0)
        {
            s_nodes[node].flags |= MATH_FORCED;
            // a style is one of four
            s_nodes[node].style = (unsigned int)command->value;
        }
        s_nodes[node].kind_class = (command->handler == MATH_DO_BINOM) ? MATH_INNER : CLI_LATEX_ORD;
        EMBED_CALL(math_append, MathCtx, .list = list, .node = node);
        return at;
    }
    case MATH_DO_INFIX: {
        // TeX's generalized fraction. The list read so far is its numerator, and the rest of the group is its
        // denominator. Its value gives its rule: none, the face's, or 1 for a length that follows. Its class gives its
        // delimiters: none, two that follow, or the pair of \choose, \brack or \brace
        static const unsigned int s_pairs[5][2] = {{0u, 0u}, {0u, 0u}, {'(', ')'}, {'[', ']'}, {'{', '}'}};
        unsigned int left = s_pairs[command->kind_class % 5u][0];
        unsigned int right = s_pairs[command->kind_class % 5u][1];
        if (command->kind_class == 1u)
        {
            at = math_delimiter(&reading, &left);
            at = math_delimiter(
                &(MathCtx){.from = at, .to = args->to, .alphabet = args->alphabet, .depth = args->depth}, &right);
        }
        int rule = command->value;
        if (rule == 1)
        {
            // a length is a number, then a unit of two letters or a named length
            const unsigned int start = latex_blank_end(at, args->to);
            const unsigned int digits =
                (unsigned int)EMBED_CALL(text_at_size_classes.end_any, TextAtSizeClassesCfg, .text = text, .at = start,
                                         .size = args->to, .set = "+-0123456789.,");
            const unsigned int unit = latex_blank_end(digits, args->to);
            const unsigned int unit_end = ((unit < args->to) && (text[unit] == '\\'))
                                              ? latex_name_end(unit + 1u, args->to)
                                              : (((unit + 2u) <= args->to) ? unit + 2u : args->to);
            rule = latex_length_read(start, unit_end);
            rule = (rule > 0) ? rule : 0;
            at = unit_end;
        }
        const unsigned int node = EMBED_CALL(math_node, MathCtx, .node = MATH_FRAC);
        const unsigned int numerator = EMBED_CALL(math_node, MathCtx, .node = MATH_LIST);
        if ((node == 0u) || (numerator == 0u))
        {
            return args->to;
        }
        s_nodes[numerator].first = s_nodes[list].first;
        s_nodes[numerator].last = s_nodes[list].last;
        s_nodes[list].first = LATEX_NONE;
        s_nodes[list].last = LATEX_NONE;
        s_nodes[node].part_a = numerator;
        s_nodes[node].part_b =
            math_list(&(MathCtx){.from = at, .to = args->to, .alphabet = args->alphabet, .depth = args->depth + 1u});
        s_nodes[node].value = rule;
        s_nodes[node].left = left;
        s_nodes[node].right = right;
        s_nodes[node].kind_class = ((left != 0u) || (right != 0u)) ? MATH_INNER : CLI_LATEX_ORD;
        EMBED_CALL(math_append, MathCtx, .list = list, .node = node);
        return args->to;
    }
    case MATH_DO_GENFRAC: {
        // amsmath's \genfrac: its two delimiters, its rule's thickness, its style, then its two parts. An empty
        // thickness takes the face's, and an empty style keeps the style of the place
        unsigned int groups[4][2] = {{0u, 0u}, {0u, 0u}, {0u, 0u}, {0u, 0u}};
        for (unsigned int group = 0u; group < 4u; group += 1u)
        {
            const unsigned int open = latex_blank_end(at, args->to);
            if ((open >= args->to) || (text[open] != '{'))
            {
                break;
            }
            const unsigned int close = latex_group_end(open, args->to);
            groups[group][0] = latex_blank_end(open + 1u, close);
            groups[group][1] = close;
            at = (close < args->to) ? close + 1u : args->to;
        }
        unsigned int left = 0u;
        unsigned int right = 0u;
        (void)math_delimiter(&(MathCtx){.from = groups[0][0], .to = groups[0][1]}, &left);
        (void)math_delimiter(&(MathCtx){.from = groups[1][0], .to = groups[1][1]}, &right);
        int rule = MATH_RULE_FACE;
        if (groups[2][0] < groups[2][1])
        {
            rule = latex_length_read(groups[2][0], groups[2][1]);
            rule = (rule > 0) ? rule : 0;
        }
        const unsigned int node = EMBED_CALL(math_node, MathCtx, .node = MATH_FRAC);
        if (groups[3][0] < groups[3][1])
        {
            unsigned long long end = groups[3][0];
            const unsigned long long style = EMBED_CALL(text_at_size.number, TextAtSizeCfg, .text = text,
                                                        .at = groups[3][0], .size = groups[3][1], .end = &end);
            s_nodes[node].flags |= MATH_FORCED;
            // a style is one of four
            s_nodes[node].style = (style <= LATEX_SCRIPTSCRIPT) ? (unsigned int)style : LATEX_SCRIPTSCRIPT;
        }
        at = math_argument(&(MathCtx){.from = at, .to = args->to, .alphabet = args->alphabet, .depth = args->depth},
                           &first);
        at = math_argument(&(MathCtx){.from = at, .to = args->to, .alphabet = args->alphabet, .depth = args->depth},
                           &second);
        s_nodes[node].part_a = first;
        s_nodes[node].part_b = second;
        s_nodes[node].value = rule;
        s_nodes[node].left = left;
        s_nodes[node].right = right;
        s_nodes[node].kind_class = ((left != 0u) || (right != 0u)) ? MATH_INNER : CLI_LATEX_ORD;
        EMBED_CALL(math_append, MathCtx, .list = list, .node = node);
        return at;
    }
    case MATH_DO_SQRT: {
        const unsigned int node = EMBED_CALL(math_node, MathCtx, .node = MATH_SQRT);
        at = math_option(&reading, &second);
        at = math_argument(&(MathCtx){.from = at, .to = args->to, .alphabet = args->alphabet, .depth = args->depth},
                           &first);
        s_nodes[node].part_a = first;
        s_nodes[node].part_b = second;
        EMBED_CALL(math_append, MathCtx, .list = list, .node = node);
        return at;
    }
    case MATH_DO_LEFT: {
        unsigned int left = 0u;
        at = math_delimiter(&reading, &left);
        // the body runs to the \right that pairs with this \left
        unsigned int depth = 1u;
        unsigned int walk = at;
        unsigned int body_end = args->to;
        // the walk ends at the end of the text, or where the depth comes to 0
        while ((walk < args->to) && (depth != 0u))
        {
            walk = (unsigned int)EMBED_CALL(text_at_size_classes.to_any, TextAtSizeClassesCfg, .text = text, .at = walk,
                                            .size = args->to, .set = "\\");
            if (walk >= args->to)
            {
                break;
            }
            const unsigned int word_end = latex_name_end(walk + 1u, args->to);
            const unsigned int word = word_end - (walk + 1u);
            if ((word == 4u) && (memor.cmp(&(MemoriaCfg){.src = text + walk + 1u, .other = "left", .bytes = 4u}) == 0))
            {
                depth += 1u;
            }
            else if ((word == 5u) &&
                     (memor.cmp(&(MemoriaCfg){.src = text + walk + 1u, .other = "right", .bytes = 5u}) == 0))
            {
                depth -= 1u;
                body_end = (depth == 0u) ? walk : body_end;
            }
            walk = word_end;
        }
        const unsigned int node = EMBED_CALL(math_node, MathCtx, .node = MATH_FENCE);
        s_nodes[node].part_a =
            math_list(&(MathCtx){.from = at, .to = body_end, .alphabet = args->alphabet, .depth = args->depth + 1u});
        s_nodes[node].left = left;
        s_nodes[node].kind_class = MATH_INNER;
        unsigned int right = 0u;
        at = (body_end < args->to)
                 ? math_delimiter(&(MathCtx){.from = latex_name_end(body_end + 1u, args->to), .to = args->to}, &right)
                 : args->to;
        s_nodes[node].right = right;
        EMBED_CALL(math_append, MathCtx, .list = list, .node = node);
        return at;
    }
    case MATH_DO_RIGHT: {
        unsigned int skipped = 0u;
        return math_delimiter(&reading, &skipped);
    }
    case MATH_DO_MIDDLE: {
        unsigned int code = 0u;
        at = math_delimiter(&reading, &code);
        const unsigned int node = EMBED_CALL(math_glyph, MathCtx, .code = code, .kind_class = CLI_LATEX_REL);
        s_nodes[node].flags |= MATH_SCALED;
        EMBED_CALL(math_append, MathCtx, .list = list, .node = node);
        return at;
    }
    case MATH_DO_BIG: {
        unsigned int code = 0u;
        at = math_delimiter(&reading, &code);
        const unsigned int node = EMBED_CALL(math_glyph, MathCtx, .code = code, .kind_class = command->kind_class);
        s_nodes[node].flags |= MATH_SCALED;
        s_nodes[node].value = command->value;
        EMBED_CALL(math_append, MathCtx, .list = list, .node = node);
        return at;
    }
    case MATH_DO_ALPHABET:
        // an alphabet is one of fifteen
        at = math_argument(
            &(MathCtx){.from = at, .to = args->to, .alphabet = (unsigned int)command->value, .depth = args->depth},
            &first);
        EMBED_CALL(math_append, MathCtx, .list = list, .node = first);
        return at;
    case MATH_DO_TEXT:
    case MATH_DO_OPERATOR: {
        unsigned int range[2] = {at, at};
        const unsigned int open = latex_blank_end(at, args->to);
        if ((open < args->to) && (text[open] == '{'))
        {
            range[0] = open + 1u;
            range[1] = latex_group_end(open, args->to);
            at = (range[1] < args->to) ? range[1] + 1u : args->to;
        }
        const unsigned int node =
            (command->handler == MATH_DO_TEXT)
                ? math_text(&(MathCtx){
                      .from = range[0], .to = range[1], .alphabet = (unsigned int)command->value, .depth = args->depth})
                : math_operator(&(MathCtx){.from = range[0], .to = range[1], .depth = args->depth});
        if ((command->handler == MATH_DO_OPERATOR) && starred)
        {
            s_nodes[node].flags |= MATH_LIMITS;
        }
        EMBED_CALL(math_append, MathCtx, .list = list, .node = node);
        return at;
    }
    case MATH_DO_FUNCTION: {
        const unsigned int node = math_operator(&(MathCtx){.from = name, .to = name_end, .depth = args->depth});
        s_nodes[node].flags |= (command->value != 0) ? MATH_LIMITS : 0u;
        EMBED_CALL(math_append, MathCtx, .list = list, .node = node);
        return name_end;
    }
    case MATH_DO_ACCENT: {
        const unsigned int node = EMBED_CALL(math_node, MathCtx, .node = MATH_ACCENT);
        at = math_argument(&reading, &first);
        s_nodes[node].part_a = first;
        // An accent's character is a code point. The class of its command is 1 for a wide accent. It is 2 for an
        // arrow that grows across over its base, and 3 for one under its base
        s_nodes[node].code = (unsigned int)command->value;
        static const unsigned int s_accent_flags[4] = {0u, MATH_WIDE, MATH_STRETCH, MATH_STRETCH | MATH_UNDER};
        s_nodes[node].flags |= s_accent_flags[command->kind_class & 3u];
        EMBED_CALL(math_append, MathCtx, .list = list, .node = node);
        return at;
    }
    case MATH_DO_OVERLINE:
    case MATH_DO_UNDERLINE: {
        const unsigned int node = EMBED_CALL(
            math_node, MathCtx, .node = (command->handler == MATH_DO_OVERLINE) ? MATH_OVERLINE : MATH_UNDERLINE);
        at = math_argument(&reading, &first);
        s_nodes[node].part_a = first;
        // A brace over or under its base is a large operator. Its scripts go over or under it in every style, as
        // \overbrace and \underbrace set them
        if (command->value != 0)
        {
            // a brace's character is a code point
            s_nodes[node].code = (unsigned int)command->value;
            s_nodes[node].kind_class = CLI_LATEX_OP;
            s_nodes[node].flags |= MATH_ALWAYS;
        }
        EMBED_CALL(math_append, MathCtx, .list = list, .node = node);
        return at;
    }
    case MATH_DO_XARROW: {
        // An arrow of amsmath that grows across to hold its text over it and its optional text under it. It is a
        // relation, and its texts go over and under it in every style
        at = math_option(&reading, &second);
        at = math_argument(&(MathCtx){.from = at, .to = args->to, .alphabet = args->alphabet, .depth = args->depth},
                           &first);
        const unsigned int node =
            EMBED_CALL(math_glyph, MathCtx, .code = (unsigned int)command->value, .kind_class = command->kind_class);
        s_nodes[node].flags |= MATH_STRETCH | MATH_ALWAYS;
        s_nodes[node].sup = ((first != LATEX_NONE) && (s_nodes[first].first != LATEX_NONE)) ? first : LATEX_NONE;
        s_nodes[node].sub = ((second != LATEX_NONE) && (s_nodes[second].first != LATEX_NONE)) ? second : LATEX_NONE;
        EMBED_CALL(math_append, MathCtx, .list = list, .node = node);
        return at;
    }
    case MATH_DO_STACK: {
        const unsigned int node = EMBED_CALL(math_node, MathCtx, .node = MATH_STACK);
        at = math_argument(&reading, &first);
        at = math_argument(&(MathCtx){.from = at, .to = args->to, .alphabet = args->alphabet, .depth = args->depth},
                           &second);
        s_nodes[node].part_a = first;
        s_nodes[node].part_b = second;
        // the flags of a stack are one bit
        s_nodes[node].flags |= (unsigned int)command->value;
        s_nodes[node].kind_class = command->kind_class;
        EMBED_CALL(math_append, MathCtx, .list = list, .node = node);
        return at;
    }
    case MATH_DO_SPACE: {
        const unsigned int node = EMBED_CALL(math_node, MathCtx, .node = MATH_SPACE);
        s_nodes[node].value = command->value;
        EMBED_CALL(math_append, MathCtx, .list = list, .node = node);
        return name_end;
    }
    case MATH_DO_HSPACE: {
        unsigned int range[2] = {at, at};
        const unsigned int open = latex_blank_end(at, args->to);
        if ((open < args->to) && (text[open] == '{'))
        {
            range[0] = open + 1u;
            range[1] = latex_group_end(open, args->to);
            at = (range[1] < args->to) ? range[1] + 1u : args->to;
        }
        unsigned long long end = range[0];
        const unsigned long long whole =
            EMBED_CALL(text_at_size.number, TextAtSizeCfg, .text = text, .at = range[0], .size = range[1], .end = &end);
        // a space's measure is a few ems, in eighteenths
        const unsigned int node = EMBED_CALL(math_node, MathCtx, .node = MATH_SPACE);
        s_nodes[node].value = (int)(whole * 18000ULL);
        EMBED_CALL(math_append, MathCtx, .list = list, .node = node);
        return at;
    }
    case MATH_DO_LIMITS:
        if (s_nodes[list].last != LATEX_NONE)
        {
            MathNode *const last = &s_nodes[s_nodes[list].last];
            last->flags = (last->flags & ~(MATH_LIMITS | MATH_NOLIMITS | MATH_ALWAYS)) | (unsigned int)command->value;
        }
        return name_end;
    case MATH_DO_STYLE: {
        const unsigned int node = EMBED_CALL(math_node, MathCtx, .node = MATH_STYLE);
        // a style is one of four
        s_nodes[node].style = (unsigned int)command->value;
        EMBED_CALL(math_append, MathCtx, .list = list, .node = node);
        return name_end;
    }
    case MATH_DO_SKIP: {
        unsigned int skipped = LATEX_NONE;
        const unsigned int open = latex_blank_end(at, args->to);
        if ((open < args->to) && (text[open] == '{'))
        {
            const unsigned int close = latex_group_end(open, args->to);
            return (close < args->to) ? close + 1u : args->to;
        }
        (void)skipped;
        return at;
    }
    case MATH_DO_COLOR: {
        const unsigned int open = latex_blank_end(at, args->to);
        if ((open < args->to) && (text[open] == '{'))
        {
            const unsigned int close = latex_group_end(open, args->to);
            at = (close < args->to) ? close + 1u : args->to;
        }
        at = math_argument(&(MathCtx){.from = at, .to = args->to, .alphabet = args->alphabet, .depth = args->depth},
                           &first);
        EMBED_CALL(math_append, MathCtx, .list = list, .node = first);
        return at;
    }
    case MATH_DO_CLASS:
        // \mathbin, \mathrel and the others set their argument as one atom of their class
        at = math_argument(&reading, &first);
        s_nodes[first].kind_class = command->kind_class;
        EMBED_CALL(math_append, MathCtx, .list = list, .node = first);
        return at;
    case MATH_DO_MOD: {
        // The word mod is the name less its first letter. The command \bmod sets it as a binary operator. The command
        // \pmod sets a quad, then the word and its argument in parentheses
        const unsigned int word = math_operator(&(MathCtx){.from = name + 1u, .to = name_end, .depth = args->depth});
        if (command->value == 0)
        {
            s_nodes[word].kind_class = CLI_LATEX_BIN;
            EMBED_CALL(math_append, MathCtx, .list = list, .node = word);
            return name_end;
        }
        at = math_argument(&reading, &first);
        const unsigned int quad = EMBED_CALL(math_node, MathCtx, .node = MATH_SPACE);
        s_nodes[quad].value = 18000;
        EMBED_CALL(math_append, MathCtx, .list = list, .node = quad);
        EMBED_CALL(math_append, MathCtx, .list = list,
                   .node = EMBED_CALL(math_glyph, MathCtx, .code = '(', .kind_class = CLI_LATEX_OPEN));
        EMBED_CALL(math_append, MathCtx, .list = list, .node = word);
        const unsigned int gap = EMBED_CALL(math_node, MathCtx, .node = MATH_SPACE);
        s_nodes[gap].value = 6000;
        EMBED_CALL(math_append, MathCtx, .list = list, .node = gap);
        EMBED_CALL(math_append, MathCtx, .list = list, .node = first);
        EMBED_CALL(math_append, MathCtx, .list = list,
                   .node = EMBED_CALL(math_glyph, MathCtx, .code = ')', .kind_class = CLI_LATEX_CLOSE));
        return at;
    }
    case MATH_DO_PHANTOM:
        at = math_argument(&reading, &first);
        s_nodes[first].flags |= MATH_HIDDEN;
        EMBED_CALL(math_append, MathCtx, .list = list, .node = first);
        return at;
    case MATH_DO_NOT: {
        const unsigned int slash = EMBED_CALL(math_glyph, MathCtx, .code = '/', .kind_class = CLI_LATEX_REL);
        s_nodes[slash].flags |= MATH_SCALED;
        s_nodes[slash].value = -1;
        EMBED_CALL(math_append, MathCtx, .list = list, .node = slash);
        return name_end;
    }
    case MATH_DO_BEGIN:
        return math_environment(&(MathCtx){.from = at, .to = args->to, .list = list, .depth = args->depth});
    case MATH_DO_GLYPH:
        // a glyph's character is a code point
        EMBED_CALL(math_append, MathCtx, .list = list,
                   .node = EMBED_CALL(math_glyph, MathCtx, .code = (unsigned int)command->value,
                                      .kind_class = command->kind_class));
        return name_end;
    case MATH_DO_SPACED:
    case MATH_DO_COLON: {
        // amsmath sets an arrow of \implies between two thick spaces, as \; X \;. It sets \colon as an ordinary
        // colon with 2mu before it and 6mu after it
        const int colon = command->handler == MATH_DO_COLON;
        const int spaces[3] = {colon ? 2000 : 5000, 0, colon ? 6000 : 5000};
        for (unsigned int part = 0u; part < 3u; part += 1u)
        {
            const unsigned int node = (part == 1u)
                                          ? EMBED_CALL(math_glyph, MathCtx, .code = (unsigned int)command->value,
                                                       .kind_class = command->kind_class)
                                          : EMBED_CALL(math_node, MathCtx, .node = MATH_SPACE);
            if ((part != 1u) && (node != 0u))
            {
                s_nodes[node].value = spaces[part];
            }
            EMBED_CALL(math_append, MathCtx, .list = list, .node = node);
        }
        return name_end;
    }
    case MATH_DO_REF: {
        unsigned int range[2] = {at, at};
        const unsigned int open = latex_blank_end(at, args->to);
        if ((open < args->to) && (text[open] == '{'))
        {
            range[0] = open + 1u;
            range[1] = latex_group_end(open, args->to);
            at = (range[1] < args->to) ? range[1] + 1u : args->to;
        }
        const char *const value = latex_label_value(text + range[0], range[1] - range[0]);
        const char *const shown = (value != EMBED_NULL) ? value : "??";
        const unsigned int node = EMBED_CALL(math_node, MathCtx, .node = MATH_LIST);
        if (command->value != 0)
        {
            EMBED_CALL(math_append, MathCtx, .list = node,
                       .node = EMBED_CALL(math_glyph, MathCtx, .code = '(', .kind_class = CLI_LATEX_ORD));
        }
        for (unsigned int walk = 0u; (walk < LATEX_NUMBER) && (shown[walk] != '\0'); walk += 1u)
        {
            EMBED_CALL(math_append, MathCtx, .list = node,
                       .node = EMBED_CALL(math_glyph, MathCtx, .code = (unsigned char)shown[walk],
                                          .kind_class = CLI_LATEX_ORD));
        }
        if (command->value != 0)
        {
            EMBED_CALL(math_append, MathCtx, .list = node,
                       .node = EMBED_CALL(math_glyph, MathCtx, .code = ')', .kind_class = CLI_LATEX_ORD));
        }
        EMBED_CALL(math_append, MathCtx, .list = list, .node = node);
        return at;
    }
    default:
        return name_end;
    }
}

// the scripts of the last node of `list` read from `from`, a superscript where `code` is '^': the place past it
static unsigned int math_script(const MathCtx *args)
{
    const MathNode *const list = &s_nodes[args->list];
    unsigned int target = list->last;
    if ((target == LATEX_NONE) || (s_nodes[target].kind == MATH_STYLE) || (s_nodes[target].kind == MATH_SPACE))
    {
        target = EMBED_CALL(math_node, MathCtx, .node = MATH_LIST);
        EMBED_CALL(math_append, MathCtx, .list = args->list, .node = target);
    }
    unsigned int script = LATEX_NONE;
    const unsigned int at = math_argument(
        &(MathCtx){.from = args->from, .to = args->to, .alphabet = args->alphabet, .depth = args->depth}, &script);
    if (target == 0u)
    {
        return at;
    }
    if (args->code == '^')
    {
        if (s_nodes[target].sup == LATEX_NONE)
        {
            s_nodes[target].sup = script;
        }
        else
        {
            EMBED_CALL(math_append, MathCtx, .list = s_nodes[target].sup, .node = script);
        }
    }
    else if (s_nodes[target].sub == LATEX_NONE)
    {
        s_nodes[target].sub = script;
    }
    return at;
}

// the formula from `from` to before `to` read as a list in `alphabet`, `depth` lists deep: the list
static unsigned int math_list(const MathCtx *args)
{
    const char *const text = s_cli_latex.text;
    const unsigned int list = EMBED_CALL(math_node, MathCtx, .node = MATH_LIST);
    if (args->depth >= LATEX_DEPTH)
    {
        return list;
    }
    unsigned int at = args->from;
    while (at < args->to)
    {
        at = (unsigned int)EMBED_CALL(text_at_size_classes.end_any, TextAtSizeClassesCfg, .text = text, .at = at,
                                      .size = args->to, .set = " \t\n\x1f");
        if (at >= args->to)
        {
            break;
        }
        const char byte = text[at];
        if (byte == '{')
        {
            const unsigned int close = latex_group_end(at, args->to);
            EMBED_CALL(math_append, MathCtx, .list = list,
                       .node = math_list(&(MathCtx){
                           .from = at + 1u, .to = close, .alphabet = args->alphabet, .depth = args->depth + 1u}));
            at = (close < args->to) ? close + 1u : args->to;
        }
        else if ((byte == '}') || (byte == '&') || (byte == '$'))
        {
            at += 1u;
        }
        else if ((byte == '^') || (byte == '_'))
        {
            at = math_script(&(MathCtx){.from = at + 1u,
                                        .to = args->to,
                                        .alphabet = args->alphabet,
                                        .depth = args->depth,
                                        .list = list,
                                        .code = (unsigned char)byte});
        }
        else if (byte == '\'')
        {
            const unsigned int run = (unsigned int)EMBED_CALL(text_at_size_classes.end_any, TextAtSizeClassesCfg,
                                                              .text = text, .at = at, .size = args->to, .set = "'");
            unsigned int target = s_nodes[list].last;
            if (target == LATEX_NONE)
            {
                target = EMBED_CALL(math_node, MathCtx, .node = MATH_LIST);
                EMBED_CALL(math_append, MathCtx, .list = list, .node = target);
            }
            if ((target != 0u) && (s_nodes[target].sup == LATEX_NONE))
            {
                s_nodes[target].sup = EMBED_CALL(math_node, MathCtx, .node = MATH_LIST);
            }
            for (unsigned int prime = at; prime < run; prime += 1u)
            {
                EMBED_CALL(math_append, MathCtx, .list = (target != 0u) ? s_nodes[target].sup : 0u,
                           .node = EMBED_CALL(math_glyph, MathCtx, .code = 0x2032u, .kind_class = CLI_LATEX_ORD));
            }
            at = run;
        }
        else if (byte == '~')
        {
            const unsigned int space = EMBED_CALL(math_node, MathCtx, .node = MATH_SPACE);
            s_nodes[space].value = 6000;
            EMBED_CALL(math_append, MathCtx, .list = list, .node = space);
            at += 1u;
        }
        else if (byte == '\\')
        {
            at = math_command_read(
                &(MathCtx){.from = at, .to = args->to, .alphabet = args->alphabet, .depth = args->depth, .list = list});
        }
        else
        {
            unsigned long long bytes = 1ULL;
            const unsigned int code =
                EMBED_CALL(utf8_at.character, Utf8AtCfg, .text = text, .at = at, .size = args->to, .length = &bytes);
            EMBED_CALL(math_append, MathCtx, .list = list,
                       .node = EMBED_CALL(math_character, MathCtx, .code = code, .alphabet = args->alphabet));
            // a character is at max four bytes
            at += (unsigned int)bytes;
        }
    }
    return list;
}

// LaTeX's math sizes, as \DeclareMathSizes gives them for the sizes of the classes, in hundredths of a point. A row
// holds a text size, then its script size and its scriptscript size. The rows go in the order of their text sizes
static const unsigned int s_math_sizes[12][3] = {{500u, 500u, 500u},    {600u, 500u, 500u},    {700u, 500u, 500u},
                                                 {800u, 600u, 500u},    {900u, 600u, 500u},    {1000u, 700u, 500u},
                                                 {1095u, 800u, 600u},   {1200u, 800u, 600u},   {1440u, 1000u, 700u},
                                                 {1728u, 1200u, 1000u}, {2074u, 1440u, 1200u}, {2488u, 2074u, 1440u}};

// The em of `style` in pixels for a body of `size`. It is the body's in display and text style. Under unicode-math the
// math face gives the script sizes of the size that it declared. Else LaTeX's table gives them. A size that the table
// does not hold takes seven tenths of it and half of it, as \defaultscriptratio and \defaultscriptscriptratio give them
EMBED_INLINE unsigned int math_size(const MathCtx *args)
{
    if (args->style <= LATEX_TEXT)
    {
        return args->size;
    }
    const int script = args->style == LATEX_SCRIPT;
    if ((s_cli_latex.math_face_size != 0u) && (args->size == s_cli_latex.math_face_size))
    {
        const unsigned int percent =
            (unsigned int)(script ? CLI_LATEX_SCRIPT_PERCENT_SCALE_DOWN : CLI_LATEX_SCRIPT_SCRIPT_PERCENT_SCALE_DOWN);
        const unsigned int scaled = ((args->size * percent) + 50u) / 100u;
        return (scaled > 0u) ? scaled : 1u;
    }
    unsigned int low = 0u;
    unsigned int high = 12u;
    while (low < high)
    {
        const unsigned int middle = low + ((high - low) / 2u);
        if (s_math_sizes[middle][0] == args->size)
        {
            return s_math_sizes[middle][script ? 1u : 2u];
        }
        low = (s_math_sizes[middle][0] < args->size) ? middle + 1u : low;
        high = (s_math_sizes[middle][0] > args->size) ? middle : high;
    }
    const unsigned int scaled = script ? (args->size * 7u + 5u) / 10u : (args->size + 1u) / 2u;
    return (scaled > 0u) ? scaled : 1u;
}

// `thousandths` of the em of a size of `size` pixels, in thousandths of a pixel
EMBED_INLINE int math_em(const MathCtx *args)
{
    return (int)((long long)args->x * (long long)args->size);
}

// the style of the scripts of a node in `style`, and of a fraction's parts
EMBED_INLINE unsigned int math_script_style(const MathCtx *args)
{
    return (args->style <= LATEX_TEXT) ? LATEX_SCRIPT : LATEX_SCRIPTSCRIPT;
}

EMBED_INLINE unsigned int math_fraction_style(const MathCtx *args)
{
    return (args->style == LATEX_DISPLAY) ? LATEX_TEXT
                                          : ((args->style == LATEX_TEXT) ? LATEX_SCRIPT : LATEX_SCRIPTSCRIPT);
}

static void math_measure(const MathCtx *args);

// The kerns of the character `code`, EMBED_NULL where it has none. A search by halves finds them
static const CliLatexKern *math_kern_row(unsigned int code)
{
    unsigned int low = 0u;
    unsigned int high = CLI_LATEX_KERNS;
    while (low < high)
    {
        const unsigned int middle = low + ((high - low) / 2u);
        const unsigned int found = cli_latex_kerns[middle].code;
        if (found == code)
        {
            return &cli_latex_kerns[middle];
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
    return EMBED_NULL;
}

// The construction of the character `code` that grows up where `vertical` is 1, and across where it is 0. EMBED_NULL
// where it has none. A search by halves finds it
static const CliLatexConstruction *math_construction(unsigned int code, unsigned int vertical)
{
    unsigned int low = 0u;
    unsigned int high = CLI_LATEX_CONSTRUCTIONS;
    while (low < high)
    {
        const unsigned int middle = low + ((high - low) / 2u);
        const unsigned int found = cli_latex_constructions[middle].code;
        if (found == code)
        {
            const CliLatexConstruction *const row = &cli_latex_constructions[middle];
            return (row->vertical == vertical) ? row : EMBED_NULL;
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
    return EMBED_NULL;
}

// The kern of the character `code` at its corner `corner`, at an em of `size` pixels. A script's edge `height`
// thousandths of a pixel above the glyph's baseline takes the kern of its band. A character with no kerns takes 0
static int math_kern(unsigned int code, unsigned int corner, int height, unsigned int size)
{
    const CliLatexKern *const row = math_kern_row(code);
    if (row == EMBED_NULL)
    {
        return 0;
    }
    const int *const heights = row->height[corner];
    const unsigned int band = (height < heights[0] * (int)size) ? 0u : ((height < heights[1] * (int)size) ? 1u : 2u);
    return row->kern[corner][band] * (int)size;
}

// the character that draws the glyph node `node`: the size that it grew to, its own, or 0 where its pieces draw it
static unsigned int math_drawn(const MathNode *node)
{
    if (node->drawn == LATEX_NONE)
    {
        return 0u;
    }
    return (node->drawn != 0u) ? node->drawn : node->code;
}

// the italic correction of the glyph node `node` in thousandths of a pixel, 0 where its pieces draw it
static int math_italic(const MathNode *node)
{
    const CliLatexMetric *const metric = latex_metric(math_drawn(node));
    return (metric != EMBED_NULL) ? metric->italic * (int)node->size : 0;
}

// The glyph of the script `node` where the script is only one glyph, at its em in `size_out`. 0 where it is
// not
static unsigned int math_script_glyph(const MathNode *node, unsigned int *size_out)
{
    const MathNode *one = node;
    if ((node->kind == MATH_LIST) && (node->first != LATEX_NONE) && (s_nodes[node->first].next == LATEX_NONE))
    {
        one = &s_nodes[node->first];
    }
    if ((one->kind != MATH_GLYPH) || (one->sub != LATEX_NONE) || (one->sup != LATEX_NONE))
    {
        return 0u;
    }
    *size_out = one->size;
    return math_drawn(one);
}

// The height of a delimiter that covers `half` thousandths of a pixel above and below the axis. Its em is `size`
// pixels. TeX's \delimiterfactor and \delimitershortfall ask it
static int math_delimiter_need(int half, unsigned int size)
{
    const int by_factor = (int)(((long long)2 * half * MATH_DELIMITER_FACTOR) / 1000LL);
    const int by_short = (2 * half) - EMBED_CALL(math_em, MathCtx, .x = MATH_DELIMITER_SHORT, .size = size);
    return (by_factor > by_short) ? by_factor : by_short;
}

// The glyph node `node` built of the pieces of `row` to cover `need` thousandths of a pixel, at an em of `size`
// pixels. Each extender repeats as few times as the need asks. Two pieces overlap by the same length: at least the
// face's least overlap, and at most the shorter of the two connectors. The pieces go from 0 up, or from 0 across, as
// the node's children
static void math_assembled(unsigned int node_at, const CliLatexConstruction *row, unsigned int size, int need,
                           unsigned int vertical)
{
    const CliLatexPart *const parts = &cli_latex_parts[row->part];
    const int least = CLI_LATEX_MIN_CONNECTOR_OVERLAP * (int)size;
    long long fixed_length = 0LL;
    long long extender_length = 0LL;
    unsigned int fixed = 0u;
    unsigned int extenders = 0u;
    for (unsigned int at = 0u; at < row->parts; at += 1u)
    {
        const long long full = (long long)parts[at].full * (long long)size;
        fixed_length += (parts[at].extender != 0u) ? 0LL : full;
        extender_length += (parts[at].extender != 0u) ? full : 0LL;
        fixed += (parts[at].extender != 0u) ? 0u : 1u;
        extenders += (parts[at].extender != 0u) ? 1u : 0u;
    }
    // the fewest repeats of each extender whose pieces at the least overlap cover the need
    unsigned int repeats = (fixed == 0u) ? 1u : 0u;
    while ((extenders != 0u) && (fixed + (extenders * (repeats + 1u)) <= MATH_PIECES))
    {
        const unsigned int count = fixed + (extenders * repeats);
        const long long length =
            fixed_length + (extender_length * repeats) - ((long long)least * (long long)(count - 1u));
        if (length >= need)
        {
            break;
        }
        repeats += 1u;
    }
    const unsigned int count = fixed + (extenders * repeats);
    // the most that a joint overlaps is the shortest connector at any joint
    long long most = 0x7fffffffLL;
    int last_end = -1;
    for (unsigned int at = 0u; at < row->parts; at += 1u)
    {
        const unsigned int times = (parts[at].extender != 0u) ? repeats : 1u;
        for (unsigned int time = 0u; time < times; time += 1u)
        {
            if (last_end >= 0)
            {
                const int joint = (last_end < parts[at].start) ? last_end : parts[at].start;
                most = ((long long)joint * (long long)size < most) ? (long long)joint * (long long)size : most;
            }
            last_end = parts[at].end;
        }
    }
    const long long whole = fixed_length + (extender_length * repeats);
    long long overlap = (count > 1u) ? (whole - need) / (long long)(count - 1u) : 0LL;
    overlap = (overlap > most) ? most : overlap;
    overlap = (overlap < least) ? least : overlap;
    MathNode *const node = &s_nodes[node_at];
    node->drawn = LATEX_NONE;
    long long place = 0LL;
    int across = 0;
    int top = 0;
    int foot = 0;
    for (unsigned int at = 0u; at < row->parts; at += 1u)
    {
        const unsigned int times = (parts[at].extender != 0u) ? repeats : 1u;
        const CliLatexMetric *const metric = latex_metric(parts[at].code);
        const int piece_top = (metric != EMBED_NULL) ? metric->top : 0;
        const int piece_foot = (metric != EMBED_NULL) ? metric->foot : 0;
        for (unsigned int time = 0u; time < times; time += 1u)
        {
            const unsigned int piece =
                EMBED_CALL(math_glyph, MathCtx, .code = parts[at].code, .kind_class = CLI_LATEX_ORD);
            if (piece == 0u)
            {
                break;
            }
            MathNode *const made = &s_nodes[piece];
            made->size = size;
            made->width = latex_advance(parts[at].code, size);
            // a place along the symbol is below its need, a few thousand pixels at most
            made->dx = (vertical != 0u) ? 0 : (int)place;
            made->dy = (vertical != 0u) ? (int)place - (piece_foot * (int)size) : 0;
            across = (made->width > across) ? made->width : across;
            top = (piece_top > top) ? piece_top : top;
            foot = (piece_foot < foot) ? piece_foot : foot;
            EMBED_CALL(math_append, MathCtx, .list = node_at, .node = piece);
            place += ((long long)parts[at].full * (long long)size) - overlap;
        }
    }
    // the length of the pieces is the place past the last, with its overlap given back
    const int length = (int)(place + overlap);
    node->width = (vertical != 0u) ? across : length;
    node->height = (vertical != 0u) ? length : top * (int)size;
    node->depth = (vertical != 0u) ? 0 : -foot * (int)size;
}

// The glyph node `node` grown to cover `need` thousandths of a pixel at an em of `size` pixels, as `grow` names. It
// grows up where `vertical` is 1 and across where it is 0. A symbol with no construction keeps its own glyph. The
// node's box is that of the glyph that draws it, or that of its pieces
static void math_grow(unsigned int node_at, unsigned int size, int need, unsigned int vertical, unsigned int grow)
{
    // node 0 is the root list, and a full table gives it in place of a new node
    if (node_at == 0u)
    {
        return;
    }
    MathNode *const node = &s_nodes[node_at];
    node->size = size;
    node->first = LATEX_NONE;
    node->last = LATEX_NONE;
    node->ox = 0;
    node->oy = 0;
    const CliLatexConstruction *const row = math_construction(node->code, vertical);
    unsigned int chosen = node->code;
    if (row != EMBED_NULL)
    {
        const CliLatexVariant *const sizes = &cli_latex_variants[row->variant];
        unsigned int at = 0u;
        if (grow == MATH_GROW_WITHIN)
        {
            // the sizes go from the smallest. Thus the last within the need is the largest
            while ((at + 1u < row->variants) && (sizes[at + 1u].measure * (int)size <= need))
            {
                at += 1u;
            }
        }
        else
        {
            while ((at + 1u < row->variants) && (sizes[at].measure * (int)size < need))
            {
                at += 1u;
            }
        }
        if ((grow == MATH_GROW_COVER) && (row->parts != 0u) && (sizes[at].measure * (int)size < need))
        {
            math_assembled(node_at, row, size, need, vertical);
            return;
        }
        chosen = sizes[at].code;
    }
    const CliLatexMetric *const metric = latex_metric(chosen);
    node->drawn = chosen;
    node->width = latex_advance(chosen, size);
    node->height = ((metric != EMBED_NULL) ? metric->top : 700) * (int)size;
    node->depth = -((metric != EMBED_NULL) ? metric->foot : 0) * (int)size;
}

// The glyph node `node` moved up or down so that its box centers on the axis, at an em of `size` pixels
static void math_centered(MathNode *node, unsigned int size)
{
    const int axis = EMBED_CALL(math_em, MathCtx, .x = CLI_LATEX_AXIS_HEIGHT, .size = size);
    const int shift = axis - ((node->height - node->depth) / 2);
    node->oy += shift;
    node->height += shift;
    node->depth -= shift;
}

// The glyph node `node` sized: its em, its advance, and its ink above and below its baseline. A large operator takes
// its first size as tall as the face's DisplayOperatorMinHeight in display style. A delimiter of \big and its kin
// covers `value` thousandths of an em, as TeX's delimiter rule asks. One that \middle sets covers what its pair holds,
// and the slash of \not takes no room. A large operator and a sized delimiter center on the axis
static void math_glyph_measure(const MathCtx *args)
{
    MathNode *const node = &s_nodes[args->node];
    const unsigned int size = EMBED_CALL(math_size, MathCtx, .style = args->style, .size = args->size);
    const int large = (node->flags & MATH_LARGE) != 0u;
    const int scaled = (node->flags & MATH_SCALED) != 0u;
    if (large && (args->style == LATEX_DISPLAY))
    {
        math_grow(args->node, size, CLI_LATEX_DISPLAY_OPERATOR_MIN_HEIGHT * (int)size, 1u, MATH_GROW_SIZES);
    }
    else if (scaled && (node->value > 0))
    {
        // a delimiter's height is a few ems, in thousandths
        const int asked = node->value * (int)size;
        math_grow(args->node, size, math_delimiter_need(asked / 2, size), 1u, MATH_GROW_COVER);
    }
    else
    {
        math_grow(args->node, size, 0, 1u, MATH_GROW_SIZES);
    }
    node->width = (scaled && (node->value < 0)) ? 0 : node->width;
    if ((large || scaled) && (node->value >= 0))
    {
        math_centered(node, size);
    }
}

// the scripts of `node` in `style` put beside it, or over and under it where it takes limits
static void math_scripts(const MathCtx *args)
{
    MathNode *const node = &s_nodes[args->node];
    if ((node->sub == LATEX_NONE) && (node->sup == LATEX_NONE))
    {
        return;
    }
    const unsigned int style = args->style;
    const unsigned int size = EMBED_CALL(math_size, MathCtx, .style = style, .size = args->size);
    const unsigned int script_style = EMBED_CALL(math_script_style, MathCtx, .style = style);
    const unsigned int script_size = EMBED_CALL(math_size, MathCtx, .style = script_style, .size = args->size);
    MathNode *const sub = (node->sub != LATEX_NONE) ? &s_nodes[node->sub] : EMBED_NULL;
    MathNode *const sup = (node->sup != LATEX_NONE) ? &s_nodes[node->sup] : EMBED_NULL;
    if (sub != EMBED_NULL)
    {
        math_measure(&(MathCtx){.node = node->sub, .style = script_style, .cramped = 1u, .size = args->size});
    }
    if (sup != EMBED_NULL)
    {
        math_measure(
            &(MathCtx){.node = node->sup, .style = script_style, .cramped = args->cramped, .size = args->size});
    }
    const int glyph = node->kind == MATH_GLYPH;
    const int italic = glyph ? math_italic(node) : 0;
    const int limits =
        ((node->flags & MATH_ALWAYS) != 0u) ||
        (((node->flags & MATH_LIMITS) != 0u) && ((node->flags & MATH_NOLIMITS) == 0u) && (style == LATEX_DISPLAY));
    if (limits)
    {
        // An arrow of amsmath grows across to hold its widest text and 14mu of the script style, and its texts take
        // 3mu after them
        const int mu = (int)((script_size * 1000u) / 18u);
        const int arrow = glyph && ((node->flags & MATH_STRETCH) != 0u);
        const int padding = arrow ? 3 * mu : 0;
        if (arrow)
        {
            int widest = (sup != EMBED_NULL) ? sup->width : 0;
            widest = ((sub != EMBED_NULL) && (sub->width > widest)) ? sub->width : widest;
            math_grow(args->node, size, widest + (14 * mu), 0u, MATH_GROW_COVER);
        }
        int width = node->width;
        width = ((sup != EMBED_NULL) && (sup->width + padding > width)) ? sup->width + padding : width;
        width = ((sub != EMBED_NULL) && (sub->width + padding > width)) ? sub->width + padding : width;
        const int shift = (width - node->width) / 2;
        node->ox += shift;
        // A large operator sets its limits by the face's limit gaps from its ink. Half its italic correction moves
        // the upper limit right and the lower limit left. A brace over or under its base and an arrow of amsmath set
        // their texts as stretched stacks. Such a text clears the ink by the face's stack gap. Its baseline is at
        // least the face's stack shift from the baseline of the node
        const int stack = arrow || (node->kind == MATH_OVERLINE) || (node->kind == MATH_UNDERLINE);
        int height = node->height;
        int depth = node->depth;
        if (sup != EMBED_NULL)
        {
            const int gap =
                EMBED_CALL(math_em, MathCtx,
                           .x = stack ? CLI_LATEX_STRETCH_STACK_GAP_ABOVE_MIN : CLI_LATEX_UPPER_LIMIT_GAP_MIN,
                           .size = size) +
                sup->depth;
            const int rise =
                stack ? EMBED_CALL(math_em, MathCtx, .x = CLI_LATEX_STRETCH_STACK_TOP_SHIFT_UP, .size = size)
                      : node->height +
                            EMBED_CALL(math_em, MathCtx, .x = CLI_LATEX_UPPER_LIMIT_BASELINE_RISE_MIN, .size = size);
            sup->dx = ((width - (sup->width + padding)) / 2) + (italic / 2);
            sup->dy = (node->height + gap > rise) ? node->height + gap : rise;
            height = sup->dy + sup->height;
        }
        if (sub != EMBED_NULL)
        {
            const int gap =
                EMBED_CALL(math_em, MathCtx,
                           .x = stack ? CLI_LATEX_STRETCH_STACK_GAP_BELOW_MIN : CLI_LATEX_LOWER_LIMIT_GAP_MIN,
                           .size = size) +
                sub->height;
            const int drop =
                stack ? EMBED_CALL(math_em, MathCtx, .x = CLI_LATEX_STRETCH_STACK_BOTTOM_SHIFT_DOWN, .size = size)
                      : node->depth +
                            EMBED_CALL(math_em, MathCtx, .x = CLI_LATEX_LOWER_LIMIT_BASELINE_DROP_MIN, .size = size);
            sub->dx = ((width - (sub->width + padding)) / 2) - (italic / 2);
            sub->dy = -((node->depth + gap > drop) ? node->depth + gap : drop);
            depth = -sub->dy + sub->depth;
        }
        node->width = width;
        node->height = height;
        node->depth = depth;
        return;
    }
    // A box that is not one glyph drops its scripts from its top and its foot. A cramped style lowers a superscript
    const int sup_drop =
        glyph ? 0
              : node->height - EMBED_CALL(math_em, MathCtx, .x = CLI_LATEX_SUPERSCRIPT_BASELINE_DROP_MAX, .size = size);
    const int sub_drop =
        glyph ? 0
              : node->depth + EMBED_CALL(math_em, MathCtx, .x = CLI_LATEX_SUBSCRIPT_BASELINE_DROP_MIN, .size = size);
    int up = 0;
    int down = 0;
    if (sup != EMBED_NULL)
    {
        const int least = EMBED_CALL(math_em, MathCtx,
                                     .x = (args->cramped != 0u) ? CLI_LATEX_SUPERSCRIPT_SHIFT_UP_CRAMPED
                                                                : CLI_LATEX_SUPERSCRIPT_SHIFT_UP,
                                     .size = size);
        const int bottom =
            sup->depth + EMBED_CALL(math_em, MathCtx, .x = CLI_LATEX_SUPERSCRIPT_BOTTOM_MIN, .size = size);
        up = (sup_drop > least) ? sup_drop : least;
        up = (bottom > up) ? bottom : up;
    }
    if (sub != EMBED_NULL)
    {
        const int least = EMBED_CALL(math_em, MathCtx, .x = CLI_LATEX_SUBSCRIPT_SHIFT_DOWN, .size = size);
        down = (sub_drop > least) ? sub_drop : least;
    }
    if ((sub != EMBED_NULL) && (sup == EMBED_NULL))
    {
        const int top = sub->height - EMBED_CALL(math_em, MathCtx, .x = CLI_LATEX_SUBSCRIPT_TOP_MAX, .size = size);
        down = (top > down) ? top : down;
    }
    if ((sub != EMBED_NULL) && (sup != EMBED_NULL))
    {
        // the two scripts part by the face's least gap, and the superscript's foot rises to its height
        const int least = EMBED_CALL(math_em, MathCtx, .x = CLI_LATEX_SUB_SUPERSCRIPT_GAP_MIN, .size = size);
        const int gap = (up - sup->depth) - (sub->height - down);
        if (gap < least)
        {
            down += least - gap;
            const int lift =
                EMBED_CALL(math_em, MathCtx, .x = CLI_LATEX_SUPERSCRIPT_BOTTOM_MAX_WITH_SUBSCRIPT, .size = size) -
                (up - sup->depth);
            if (lift > 0)
            {
                up += lift;
                down -= lift;
            }
        }
    }
    // A superscript goes past the italic correction of a glyph. A script beside one glyph moves in by two kerns:
    // that of the glyph's corner and that of its own corner. Each kern is at the height of the other's edge
    const unsigned int base = glyph ? math_drawn(node) : 0u;
    int width = node->width;
    const int space = EMBED_CALL(math_em, MathCtx, .x = CLI_LATEX_SPACE_AFTER_SCRIPT, .size = args->size);
    if (sup != EMBED_NULL)
    {
        unsigned int script_em = 0u;
        const unsigned int script = math_script_glyph(sup, &script_em);
        const int kern =
            (base != 0u)
                ? math_kern(base, CLI_LATEX_TOP_RIGHT, up - sup->depth - node->oy, node->size) +
                      ((script != 0u) ? math_kern(script, CLI_LATEX_BOTTOM_LEFT, node->height - up, script_em) : 0)
                : 0;
        sup->dx = node->width + italic + kern;
        sup->dy = up;
        width = (sup->dx + sup->width + space > width) ? sup->dx + sup->width + space : width;
        node->height = (up + sup->height > node->height) ? up + sup->height : node->height;
    }
    if (sub != EMBED_NULL)
    {
        unsigned int script_em = 0u;
        const unsigned int script = math_script_glyph(sub, &script_em);
        const int kern =
            (base != 0u)
                ? math_kern(base, CLI_LATEX_BOTTOM_RIGHT, sub->height - down - node->oy, node->size) +
                      ((script != 0u) ? math_kern(script, CLI_LATEX_TOP_LEFT, down - node->depth, script_em) : 0)
                : 0;
        sub->dx = node->width + kern;
        sub->dy = -down;
        width = (sub->dx + sub->width + space > width) ? sub->dx + sub->width + space : width;
        node->depth = (down + sub->depth > node->depth) ? down + sub->depth : node->depth;
    }
    node->width = width;
}

// A glyph node of the delimiter `code`, put after the children of `node` at `x`. It takes the first size of the
// delimiter that covers `need` thousandths of a pixel, else its pieces make it. It centers on the axis of
// `style`. Gives its width
static int math_delimiter_put(const MathCtx *args, unsigned int code, int need, int x)
{
    const unsigned int size = EMBED_CALL(math_size, MathCtx, .style = args->style, .size = args->size);
    if (code == 0u)
    {
        return EMBED_CALL(math_em, MathCtx, .x = MATH_NULL_DELIMITER, .size = size);
    }
    const unsigned int glyph = EMBED_CALL(math_glyph, MathCtx, .code = code, .kind_class = CLI_LATEX_ORD);
    math_grow(glyph, size, need, 1u, MATH_GROW_COVER);
    MathNode *const made = &s_nodes[glyph];
    math_centered(made, size);
    made->dx = x;
    made->dy = 0;
    EMBED_CALL(math_append, MathCtx, .list = args->node, .node = glyph);
    return made->width;
}

// A glyph node of the delimiter `code`, put after the children of `node` at `x`. TeX's rule asks it to cover `height`
// above and `depth` below the axis of `style`. Gives its width
static int math_fence_glyph(const MathCtx *args, unsigned int code, int height, int depth, int x)
{
    const unsigned int size = EMBED_CALL(math_size, MathCtx, .style = args->style, .size = args->size);
    const int axis = EMBED_CALL(math_em, MathCtx, .x = CLI_LATEX_AXIS_HEIGHT, .size = size);
    const int above = height - axis;
    const int below = depth + axis;
    const int half = (above > below) ? above : below;
    return math_delimiter_put(args, code, math_delimiter_need(half, size), x);
}

// a rule node `width` wide from `foot` up `height`, put after the children of `node` at `x`
EMBED_INLINE void math_rule(const MathCtx *args)
{
    const unsigned int rule = EMBED_CALL(math_node, MathCtx, .node = MATH_RULE);
    s_nodes[rule].width = args->x;
    s_nodes[rule].height = (int)args->size;
    s_nodes[rule].dx = (int)args->code;
    s_nodes[rule].dy = args->y;
    EMBED_CALL(math_append, MathCtx, .list = args->node, .node = rule);
}

// the children of the list `node` set in a row in `style`, each class's space between two of them
static void math_list_measure(const MathCtx *args)
{
    MathNode *const node = &s_nodes[args->node];
    unsigned int style = args->style;
    unsigned int cramped = args->cramped;
    // the classes as TeX reads them: a binary atom with no operand before or after it is ordinary
    unsigned int before = LATEX_NONE;
    for (unsigned int child = node->first; child != LATEX_NONE; child = s_nodes[child].next)
    {
        MathNode *const one = &s_nodes[child];
        if ((one->kind == MATH_STYLE) || (one->kind == MATH_SPACE))
        {
            continue;
        }
        const unsigned int last = (before != LATEX_NONE) ? s_nodes[before].kind_class : LATEX_NONE;
        if ((one->kind_class == CLI_LATEX_BIN) &&
            ((last == LATEX_NONE) || (last == CLI_LATEX_BIN) || (last == CLI_LATEX_OP) || (last == CLI_LATEX_REL) ||
             (last == CLI_LATEX_OPEN) || (last == CLI_LATEX_PUNCT)))
        {
            one->kind_class = CLI_LATEX_ORD;
        }
        if ((last == CLI_LATEX_BIN) && ((one->kind_class == CLI_LATEX_REL) || (one->kind_class == CLI_LATEX_CLOSE) ||
                                        (one->kind_class == CLI_LATEX_PUNCT)))
        {
            s_nodes[before].kind_class = CLI_LATEX_ORD;
        }
        before = child;
    }
    if ((before != LATEX_NONE) && (s_nodes[before].kind_class == CLI_LATEX_BIN))
    {
        s_nodes[before].kind_class = CLI_LATEX_ORD;
    }
    int x = 0;
    int height = 0;
    int depth = 0;
    unsigned int previous = LATEX_NONE;
    for (unsigned int child = node->first; child != LATEX_NONE; child = s_nodes[child].next)
    {
        MathNode *const one = &s_nodes[child];
        if (one->kind == MATH_STYLE)
        {
            style = one->style;
            cramped = 0u;
            continue;
        }
        const unsigned int size = EMBED_CALL(math_size, MathCtx, .style = style, .size = args->size);
        if (one->kind == MATH_SPACE)
        {
            one->width = (int)(((long long)one->value * (long long)size) / 18LL);
            one->dx = x;
            x += one->width;
            continue;
        }
        math_measure(&(MathCtx){.node = child, .style = style, .cramped = cramped, .size = args->size});
        if (previous != LATEX_NONE)
        {
            const unsigned int left = s_nodes[previous].kind_class;
            const unsigned int right = one->kind_class;
            const unsigned int space = ((left < 8u) && (right < 8u)) ? s_spacing[left][right] : 0u;
            const unsigned int kind = (space >= 4u) ? space - 4u : space;
            const int counted = (space < 4u) || (style <= LATEX_TEXT);
            static const int s_mu[4] = {0, 3, 4, 5};
            x += counted ? (int)(((long long)s_mu[kind] * 1000LL * (long long)size) / 18LL) : 0;
        }
        one->dx = x;
        one->dy = 0;
        x += one->width;
        height = (one->height > height) ? one->height : height;
        depth = (one->depth > depth) ? one->depth : depth;
        previous = child;
    }
    node->width = x;
    node->height = height;
    node->depth = depth;
    node->kind_class =
        ((node->kind_class == CLI_LATEX_OP) || (node->first == LATEX_NONE) || (s_nodes[node->first].next != LATEX_NONE))
            ? node->kind_class
            : s_nodes[node->first].kind_class;
}

// the array `node` measured: its cells in their style, and each column as wide as its widest cell. Each row is as tall
// as its tallest cell and its strut. It centers on the axis, or its first row's baseline is its own. Its delimiters go
// about it
static void math_array_measure(const MathCtx *args)
{
    MathNode *const node = &s_nodes[args->node];
    // an array's place is below MATH_ARRAYS
    const MathArray *const array = &s_arrays[(unsigned int)node->value];
    const unsigned int size = EMBED_CALL(math_size, MathCtx, .style = args->style, .size = args->size);
    const unsigned int cell_style = (args->style >= LATEX_SCRIPT) ? args->style : array->cell_style;
    int column_width[MATH_COLUMNS] = {0};
    int row_height[MATH_ROWS] = {0};
    int row_depth[MATH_ROWS] = {0};
    const int strut_height = EMBED_CALL(math_em, MathCtx, .x = MATH_STRUT_HEIGHT, .size = size);
    const int strut_depth = EMBED_CALL(math_em, MathCtx, .x = MATH_STRUT_DEPTH, .size = size);
    unsigned int cell = node->first;
    for (unsigned int row = 0u; (row < array->rows) && (row < MATH_ROWS); row += 1u)
    {
        row_height[row] = strut_height;
        row_depth[row] = strut_depth;
        for (unsigned int column = 0u; (column < array->cols) && (cell != LATEX_NONE); column += 1u)
        {
            math_measure(&(MathCtx){.node = cell, .style = cell_style, .size = args->size});
            const MathNode *const one = &s_nodes[cell];
            column_width[column] = (one->width > column_width[column]) ? one->width : column_width[column];
            row_height[row] = (one->height > row_height[row]) ? one->height : row_height[row];
            row_depth[row] = (one->depth > row_depth[row]) ? one->depth : row_depth[row];
            cell = one->next;
        }
    }
    const int gap = EMBED_CALL(math_em, MathCtx, .x = array->gap, .size = size);
    const int pair_gap = EMBED_CALL(math_em, MathCtx, .x = MATH_PAIR_GAP, .size = size);
    const int jot = array->pairs || (array->cell_style == LATEX_DISPLAY)
                        ? EMBED_CALL(math_em, MathCtx, .x = MATH_JOT, .size = size)
                        : 0;
    int column_x[MATH_COLUMNS] = {0};
    int x = 0;
    for (unsigned int column = 0u; column < array->cols; column += 1u)
    {
        column_x[column] = x;
        x += column_width[column];
        if (column + 1u < array->cols)
        {
            x += array->pairs ? (((column % 2u) == 1u) ? pair_gap : 0) : gap;
        }
    }
    int total = 0;
    for (unsigned int row = 0u; (row < array->rows) && (row < MATH_ROWS); row += 1u)
    {
        total += row_height[row] + row_depth[row] + ((row + 1u < array->rows) ? jot : 0);
    }
    const int axis = EMBED_CALL(math_em, MathCtx, .x = CLI_LATEX_AXIS_HEIGHT, .size = size);
    int baseline = (array->top) ? 0 : (total / 2) + axis - row_height[0];
    const int left_width =
        (node->left != 0u) ? math_fence_glyph(&(MathCtx){.node = args->node, .style = args->style, .size = args->size},
                                              node->left, (total / 2) + axis, (total / 2) - axis, 0)
                           : 0;
    cell = node->first;
    for (unsigned int row = 0u; (row < array->rows) && (row < MATH_ROWS); row += 1u)
    {
        for (unsigned int column = 0u; (column < array->cols) && (cell != LATEX_NONE); column += 1u)
        {
            MathNode *const one = &s_nodes[cell];
            const char align = array->align[column];
            const int spare = column_width[column] - one->width;
            one->dx = left_width + column_x[column] + ((align == 'r') ? spare : ((align == 'c') ? spare / 2 : 0));
            one->dy = baseline;
            cell = one->next;
        }
        if (row + 1u < array->rows)
        {
            baseline -= row_depth[row] + jot + row_height[row + 1u];
        }
    }
    const int top = (array->top) ? row_height[0] : (total / 2) + axis;
    const int bottom = (array->top) ? total - row_height[0] : (total / 2) - axis;
    int width = left_width + x;
    if (node->right != 0u)
    {
        width += math_fence_glyph(&(MathCtx){.node = args->node, .style = args->style, .size = args->size}, node->right,
                                  top, bottom, width);
    }
    node->width = width;
    node->height = top;
    node->depth = bottom;
    node->kind_class = (node->left != 0u) ? MATH_INNER : CLI_LATEX_ORD;
}

// the node `node` measured in `style` for a body of `size` pixels: its box, the places of its parts, and its scripts
static void math_measure(const MathCtx *args)
{
    MathNode *const node = &s_nodes[args->node];
    const unsigned int style = args->style;
    const unsigned int size = EMBED_CALL(math_size, MathCtx, .style = style, .size = args->size);
    node->style = ((node->flags & MATH_FORCED) != 0u) ? node->style : style;
    const unsigned int own = node->style;
    // \displaystyle and its kin force a style with no cramp
    const unsigned int cramped = ((node->flags & MATH_FORCED) != 0u) ? 0u : args->cramped;
    const int axis = EMBED_CALL(math_em, MathCtx, .x = CLI_LATEX_AXIS_HEIGHT, .size = size);
    node->ox = 0;
    node->oy = 0;
    switch (node->kind)
    {
    case MATH_GLYPH:
        math_glyph_measure(&(MathCtx){.node = args->node, .style = style, .size = args->size});
        break;
    case MATH_LIST:
        math_list_measure(&(MathCtx){.node = args->node, .style = style, .cramped = cramped, .size = args->size});
        break;
    case MATH_FRAC: {
        // The numerator keeps the cramp of the style, and the denominator takes the cramped style. A fraction
        // with a rule clears the rule by the face's fraction gaps. One with no rule clears its two parts by the
        // face's stack gap
        const unsigned int part_style = EMBED_CALL(math_fraction_style, MathCtx, .style = own);
        const unsigned int own_size = EMBED_CALL(math_size, MathCtx, .style = own, .size = args->size);
        MathNode *const num = &s_nodes[node->part_a];
        MathNode *const den = &s_nodes[node->part_b];
        math_measure(&(MathCtx){.node = node->part_a, .style = part_style, .cramped = cramped, .size = args->size});
        math_measure(&(MathCtx){.node = node->part_b, .style = part_style, .cramped = 1u, .size = args->size});
        const int own_rule =
            (node->value == MATH_RULE_FACE)
                ? EMBED_CALL(math_em, MathCtx, .x = CLI_LATEX_FRACTION_RULE_THICKNESS, .size = own_size)
                : node->value;
        const int own_axis = EMBED_CALL(math_em, MathCtx, .x = CLI_LATEX_AXIS_HEIGHT, .size = own_size);
        const int display = own == LATEX_DISPLAY;
        int up = 0;
        int down = 0;
        if (own_rule != 0)
        {
            up = EMBED_CALL(math_em, MathCtx,
                            .x = display ? CLI_LATEX_FRACTION_NUMERATOR_DISPLAY_STYLE_SHIFT_UP
                                         : CLI_LATEX_FRACTION_NUMERATOR_SHIFT_UP,
                            .size = own_size);
            down = EMBED_CALL(math_em, MathCtx,
                              .x = display ? CLI_LATEX_FRACTION_DENOMINATOR_DISPLAY_STYLE_SHIFT_DOWN
                                           : CLI_LATEX_FRACTION_DENOMINATOR_SHIFT_DOWN,
                              .size = own_size);
            const int clear_num = EMBED_CALL(math_em, MathCtx,
                                             .x = display ? CLI_LATEX_FRACTION_NUM_DISPLAY_STYLE_GAP_MIN
                                                          : CLI_LATEX_FRACTION_NUMERATOR_GAP_MIN,
                                             .size = own_size);
            const int clear_den = EMBED_CALL(math_em, MathCtx,
                                             .x = display ? CLI_LATEX_FRACTION_DENOM_DISPLAY_STYLE_GAP_MIN
                                                          : CLI_LATEX_FRACTION_DENOMINATOR_GAP_MIN,
                                             .size = own_size);
            const int above = (up - num->depth) - (own_axis + (own_rule / 2));
            up += (above < clear_num) ? clear_num - above : 0;
            const int below = (own_axis - (own_rule / 2)) - (den->height - down);
            down += (below < clear_den) ? clear_den - below : 0;
        }
        else
        {
            up = EMBED_CALL(math_em, MathCtx,
                            .x = display ? CLI_LATEX_STACK_TOP_DISPLAY_STYLE_SHIFT_UP : CLI_LATEX_STACK_TOP_SHIFT_UP,
                            .size = own_size);
            down = EMBED_CALL(math_em, MathCtx,
                              .x = display ? CLI_LATEX_STACK_BOTTOM_DISPLAY_STYLE_SHIFT_DOWN
                                           : CLI_LATEX_STACK_BOTTOM_SHIFT_DOWN,
                              .size = own_size);
            const int clear = EMBED_CALL(math_em, MathCtx,
                                         .x = display ? CLI_LATEX_STACK_DISPLAY_STYLE_GAP_MIN : CLI_LATEX_STACK_GAP_MIN,
                                         .size = own_size);
            const int gap = (up - num->depth) - (den->height - down);
            if (gap < clear)
            {
                up += (clear - gap) / 2;
                down += (clear - gap) / 2;
            }
        }
        const int null = EMBED_CALL(math_em, MathCtx, .x = MATH_NULL_DELIMITER, .size = own_size);
        const int inner = (num->width > den->width) ? num->width : den->width;
        // the delimiters of a fraction take TeX's fixed size of its style, as \delim1 and \delim2 give it
        const int delimited =
            EMBED_CALL(math_em, MathCtx, .x = display ? MATH_FRACTION_DELIMITER_DISPLAY : MATH_FRACTION_DELIMITER,
                       .size = own_size);
        int left = null;
        node->first = LATEX_NONE;
        node->last = LATEX_NONE;
        if (node->left != 0u)
        {
            left = math_delimiter_put(&(MathCtx){.node = args->node, .style = own, .size = args->size}, node->left,
                                      delimited, 0);
        }
        num->dx = left + ((inner - num->width) / 2);
        num->dy = up;
        den->dx = left + ((inner - den->width) / 2);
        den->dy = -down;
        EMBED_CALL(math_append, MathCtx, .list = args->node, .node = node->part_a);
        EMBED_CALL(math_append, MathCtx, .list = args->node, .node = node->part_b);
        s_nodes[node->part_a].next = node->part_b;
        s_nodes[node->part_b].next = LATEX_NONE;
        node->last = node->part_b;
        if (own_rule != 0)
        {
            EMBED_CALL(math_rule, MathCtx, .node = args->node, .x = inner, .size = (unsigned int)own_rule,
                       .code = (unsigned int)left, .y = own_axis - (own_rule / 2));
        }
        int width = left + inner;
        if (node->right != 0u)
        {
            width += math_delimiter_put(&(MathCtx){.node = args->node, .style = own, .size = args->size}, node->right,
                                        delimited, width);
        }
        else
        {
            width += null;
        }
        node->width = width;
        node->height = up + num->height;
        node->depth = down + den->depth;
        for (unsigned int child = node->first; child != LATEX_NONE; child = s_nodes[child].next)
        {
            node->height = (s_nodes[child].height > node->height) ? s_nodes[child].height : node->height;
            node->depth = (s_nodes[child].depth > node->depth) ? s_nodes[child].depth : node->depth;
        }
        break;
    }
    case MATH_SQRT: {
        // The radical grows to cover its cramped body, the face's gap and its rule. Where it grows past that, half of
        // the excess goes into the gap. Its glyph's top meets the top of the rule, and the face's ascender goes above
        // it. A degree takes scriptscript style, with the face's kerns before and after it. Its foot rises a
        // percent of the radical's height above the foot of the radical
        MathNode *const body = &s_nodes[node->part_a];
        math_measure(&(MathCtx){.node = node->part_a, .style = style, .cramped = 1u, .size = args->size});
        const int rule = EMBED_CALL(math_em, MathCtx, .x = CLI_LATEX_RADICAL_RULE_THICKNESS, .size = size);
        int gap = EMBED_CALL(math_em, MathCtx,
                             .x = (style == LATEX_DISPLAY) ? CLI_LATEX_RADICAL_DISPLAY_STYLE_VERTICAL_GAP
                                                           : CLI_LATEX_RADICAL_VERTICAL_GAP,
                             .size = size);
        const int need = body->height + body->depth + gap + rule;
        node->first = LATEX_NONE;
        node->last = LATEX_NONE;
        const unsigned int radical = EMBED_CALL(math_glyph, MathCtx, .code = 0x221Au, .kind_class = CLI_LATEX_ORD);
        math_grow(radical, size, need, 1u, MATH_GROW_COVER);
        MathNode *const sign = &s_nodes[radical];
        const int tall = sign->height + sign->depth;
        gap += (tall > need) ? (tall - need) / 2 : 0;
        const int crown = body->height + gap + rule;
        sign->dy = crown - sign->height;
        int sign_x = 0;
        if (node->part_b != LATEX_NONE)
        {
            MathNode *const degree = &s_nodes[node->part_b];
            math_measure(&(MathCtx){.node = node->part_b, .style = LATEX_SCRIPTSCRIPT, .size = args->size});
            const int before = EMBED_CALL(math_em, MathCtx, .x = CLI_LATEX_RADICAL_KERN_BEFORE_DEGREE, .size = size);
            const int after = EMBED_CALL(math_em, MathCtx, .x = CLI_LATEX_RADICAL_KERN_AFTER_DEGREE, .size = size);
            const int reach = before + degree->width + after;
            sign_x = (reach > 0) ? reach : 0;
            degree->dx = (reach > 0) ? before : before - reach;
            const int sign_foot = sign->dy - sign->depth;
            degree->dy = sign_foot + ((tall * CLI_LATEX_RADICAL_DEGREE_BOTTOM_RAISE_PERCENT) / 100) + degree->depth;
            EMBED_CALL(math_append, MathCtx, .list = args->node, .node = node->part_b);
        }
        sign->dx = sign_x;
        EMBED_CALL(math_append, MathCtx, .list = args->node, .node = radical);
        const int body_x = sign_x + sign->width;
        body->dx = body_x;
        body->dy = 0;
        EMBED_CALL(math_append, MathCtx, .list = args->node, .node = node->part_a);
        EMBED_CALL(math_rule, MathCtx, .node = args->node, .x = body->width, .size = (unsigned int)rule,
                   .code = (unsigned int)body_x, .y = crown - rule);
        node->width = body_x + body->width;
        node->height = crown + EMBED_CALL(math_em, MathCtx, .x = CLI_LATEX_RADICAL_EXTRA_ASCENDER, .size = size);
        const int sign_depth = sign->depth - sign->dy;
        node->depth = (body->depth > sign_depth) ? body->depth : sign_depth;
        if (node->part_b != LATEX_NONE)
        {
            const MathNode *const degree = &s_nodes[node->part_b];
            node->height = (degree->dy + degree->height > node->height) ? degree->dy + degree->height : node->height;
        }
        break;
    }
    case MATH_FENCE: {
        MathNode *const body = &s_nodes[node->part_a];
        math_measure(&(MathCtx){.node = node->part_a, .style = style, .cramped = cramped, .size = args->size});
        // the delimiters in the middle take the pair's size, and the body sets again with them
        const int half_above = body->height - axis;
        const int half_below = body->depth + axis;
        const int half = (half_above > half_below) ? half_above : half_below;
        int scaled = 0;
        for (unsigned int child = body->first; child != LATEX_NONE; child = s_nodes[child].next)
        {
            if (((s_nodes[child].flags & MATH_SCALED) != 0u) && (s_nodes[child].value == 0))
            {
                s_nodes[child].value = (int)((2000LL * half) / (long long)(size > 0u ? size : 1u));
                scaled = 1;
            }
        }
        if (scaled)
        {
            math_measure(&(MathCtx){.node = node->part_a, .style = style, .cramped = cramped, .size = args->size});
        }
        node->first = LATEX_NONE;
        node->last = LATEX_NONE;
        const int left = math_fence_glyph(&(MathCtx){.node = args->node, .style = style, .size = args->size},
                                          node->left, body->height, body->depth, 0);
        body->dx = left;
        body->dy = 0;
        EMBED_CALL(math_append, MathCtx, .list = args->node, .node = node->part_a);
        s_nodes[node->part_a].next = LATEX_NONE; // NOSONAR
        const int right = math_fence_glyph(&(MathCtx){.node = args->node, .style = style, .size = args->size},
                                           node->right, body->height, body->depth, left + body->width);
        node->width = left + body->width + right;
        node->height = body->height;
        node->depth = body->depth;
        for (unsigned int child = node->first; child != LATEX_NONE; child = s_nodes[child].next)
        {
            node->height = (s_nodes[child].height > node->height) ? s_nodes[child].height : node->height;
            node->depth = (s_nodes[child].depth > node->depth) ? s_nodes[child].depth : node->depth;
        }
        break;
    }
    case MATH_ACCENT: {
        // The base takes the cramped style. A wide accent takes its largest size that fits the width of the base,
        // and an arrow grows across to cover it. An accent sits above the face's accent base height of its base. Its
        // attachment point meets the attachment point of a base of one glyph, or the middle of a wider base. An arrow
        // clears the ink of its base by the face's stack gaps, above it or under it
        MathNode *const base = &s_nodes[node->part_a];
        math_measure(&(MathCtx){.node = node->part_a, .style = style, .cramped = 1u, .size = args->size});
        const unsigned int glyph = EMBED_CALL(math_glyph, MathCtx, .code = node->code, .kind_class = CLI_LATEX_ORD);
        MathNode *const mark = &s_nodes[glyph];
        const int stretch = (node->flags & MATH_STRETCH) != 0u;
        const unsigned int grow =
            stretch ? MATH_GROW_COVER : (((node->flags & MATH_WIDE) != 0u) ? MATH_GROW_WITHIN : MATH_GROW_SIZES);
        math_grow(glyph, size, ((node->flags & (MATH_WIDE | MATH_STRETCH)) != 0u) ? base->width : 0, 0u, grow);
        unsigned int base_em = 0u;
        const unsigned int base_code = math_script_glyph(base, &base_em);
        const CliLatexMetric *const base_metric = (base_code != 0u) ? latex_metric(base_code) : EMBED_NULL;
        const int base_attach = (base_metric != EMBED_NULL) ? base_metric->accent * (int)base_em : base->width / 2;
        const CliLatexMetric *const mark_metric = latex_metric(math_drawn(mark));
        const int mark_attach =
            ((mark_metric != EMBED_NULL) && !stretch) ? mark_metric->accent * (int)size : mark->width / 2;
        mark->dx = base_attach - mark_attach;
        if (stretch && ((node->flags & MATH_UNDER) != 0u))
        {
            const int clear = EMBED_CALL(math_em, MathCtx, .x = CLI_LATEX_STRETCH_STACK_GAP_ABOVE_MIN, .size = size);
            mark->dy = -(base->depth + clear + mark->height);
        }
        else if (stretch)
        {
            const int clear = EMBED_CALL(math_em, MathCtx, .x = CLI_LATEX_STRETCH_STACK_GAP_BELOW_MIN, .size = size);
            mark->dy = base->height + clear + mark->depth;
        }
        else
        {
            const int accent_base = EMBED_CALL(math_em, MathCtx, .x = CLI_LATEX_ACCENT_BASE_HEIGHT, .size = size);
            mark->dy = (base->height > accent_base) ? base->height - accent_base : 0;
        }
        node->first = LATEX_NONE;
        node->last = LATEX_NONE;
        const int left = (mark->dx < 0) ? -mark->dx : 0;
        base->dx = left;
        base->dy = 0;
        mark->dx += left;
        EMBED_CALL(math_append, MathCtx, .list = args->node, .node = node->part_a);
        s_nodes[node->part_a].next = LATEX_NONE;
        EMBED_CALL(math_append, MathCtx, .list = args->node, .node = glyph);
        node->width = (mark->dx + mark->width > left + base->width) ? mark->dx + mark->width : left + base->width;
        node->height = (mark->dy + mark->height > base->height) ? mark->dy + mark->height : base->height;
        node->depth = (mark->dy - mark->depth < -base->depth) ? mark->depth - mark->dy : base->depth;
        node->kind_class = base->kind_class;
        break;
    }
    case MATH_OVERLINE:
    case MATH_UNDERLINE: {
        // A bar clears its base by the face's bar gap, and the face's extra room goes past it. The base of an
        // overline takes the cramped style. A brace grows across to cover its base, and it clears the ink of the
        // base by the face's stack gaps
        const int over = node->kind == MATH_OVERLINE;
        MathNode *const base = &s_nodes[node->part_a];
        math_measure(&(MathCtx){.node = node->part_a,
                                .style = style,
                                .cramped = (over && (node->code == 0u)) ? 1u : cramped,
                                .size = args->size});
        node->first = LATEX_NONE;
        node->last = LATEX_NONE;
        base->dx = 0;
        base->dy = 0;
        EMBED_CALL(math_append, MathCtx, .list = args->node, .node = node->part_a);
        s_nodes[node->part_a].next = LATEX_NONE;
        if (node->code != 0u)
        {
            const unsigned int glyph = EMBED_CALL(math_glyph, MathCtx, .code = node->code, .kind_class = CLI_LATEX_ORD);
            math_grow(glyph, size, base->width, 0u, MATH_GROW_COVER);
            MathNode *const brace = &s_nodes[glyph];
            const int width = (brace->width > base->width) ? brace->width : base->width;
            base->dx = (width - base->width) / 2;
            brace->dx = (width - brace->width) / 2;
            const int clear =
                EMBED_CALL(math_em, MathCtx,
                           .x = over ? CLI_LATEX_STRETCH_STACK_GAP_BELOW_MIN : CLI_LATEX_STRETCH_STACK_GAP_ABOVE_MIN,
                           .size = size);
            brace->dy = over ? base->height + clear + brace->depth : -(base->depth + clear + brace->height);
            EMBED_CALL(math_append, MathCtx, .list = args->node, .node = glyph);
            node->width = width;
            node->height = over ? brace->dy + brace->height : base->height;
            node->depth = over ? base->depth : brace->depth - brace->dy;
            break;
        }
        const int rule =
            EMBED_CALL(math_em, MathCtx,
                       .x = over ? CLI_LATEX_OVERBAR_RULE_THICKNESS : CLI_LATEX_UNDERBAR_RULE_THICKNESS, .size = size);
        const int clear =
            EMBED_CALL(math_em, MathCtx, .x = over ? CLI_LATEX_OVERBAR_VERTICAL_GAP : CLI_LATEX_UNDERBAR_VERTICAL_GAP,
                       .size = size);
        const int extra =
            EMBED_CALL(math_em, MathCtx,
                       .x = over ? CLI_LATEX_OVERBAR_EXTRA_ASCENDER : CLI_LATEX_UNDERBAR_EXTRA_DESCENDER, .size = size);
        EMBED_CALL(math_rule, MathCtx, .node = args->node, .x = base->width, .size = (unsigned int)rule, .code = 0u,
                   .y = over ? base->height + clear : -(base->depth + clear + rule));
        node->width = base->width;
        node->height = over ? base->height + clear + rule + extra : base->height;
        node->depth = over ? base->depth : base->depth + clear + rule + extra;
        break;
    }
    case MATH_STACK: {
        // \overset, \underset and \stackrel set their small text as a limit of their base, by the face's limit gaps.
        // A text under its base takes the cramped style
        MathNode *const small = &s_nodes[node->part_a];
        MathNode *const base = &s_nodes[node->part_b];
        const int over = (node->flags & MATH_OVER) != 0u;
        math_measure(&(MathCtx){.node = node->part_b, .style = style, .cramped = cramped, .size = args->size});
        math_measure(&(MathCtx){.node = node->part_a,
                                .style = EMBED_CALL(math_script_style, MathCtx, .style = style),
                                .cramped = over ? cramped : 1u,
                                .size = args->size});
        const int width = (small->width > base->width) ? small->width : base->width;
        node->first = LATEX_NONE;
        node->last = LATEX_NONE;
        base->dx = (width - base->width) / 2;
        base->dy = 0;
        small->dx = (width - small->width) / 2;
        if (over)
        {
            const int gap =
                EMBED_CALL(math_em, MathCtx, .x = CLI_LATEX_UPPER_LIMIT_GAP_MIN, .size = size) + small->depth;
            const int rise = EMBED_CALL(math_em, MathCtx, .x = CLI_LATEX_UPPER_LIMIT_BASELINE_RISE_MIN, .size = size);
            small->dy = base->height + ((gap > rise) ? gap : rise);
        }
        else
        {
            const int gap =
                EMBED_CALL(math_em, MathCtx, .x = CLI_LATEX_LOWER_LIMIT_GAP_MIN, .size = size) + small->height;
            const int drop = EMBED_CALL(math_em, MathCtx, .x = CLI_LATEX_LOWER_LIMIT_BASELINE_DROP_MIN, .size = size);
            small->dy = -(base->depth + ((gap > drop) ? gap : drop));
        }
        EMBED_CALL(math_append, MathCtx, .list = args->node, .node = node->part_b);
        s_nodes[node->part_b].next = LATEX_NONE;
        EMBED_CALL(math_append, MathCtx, .list = args->node, .node = node->part_a);
        s_nodes[node->part_a].next = LATEX_NONE;
        node->width = width;
        node->height = over ? small->dy + small->height : base->height;
        node->depth = over ? base->depth : -small->dy + small->depth;
        break;
    }
    case MATH_ARRAY:
        math_array_measure(&(MathCtx){.node = args->node, .style = style, .size = args->size});
        break;
    case MATH_SPACE:
        node->width = (int)(((long long)node->value * (long long)size) / 18LL);
        node->height = 0;
        node->depth = 0;
        break;
    default:
        node->width = 0;
        node->height = 0;
        node->depth = 0;
        break;
    }
    math_scripts(&(MathCtx){.node = args->node, .style = style, .cramped = cramped, .size = args->size});
}

// the node `node` placed with its box's left at `x` and its baseline at `y`. Each of its glyphs and rules goes after
// the placed ones in `role`. Gives 1, or 0 where the table fills
static int math_place(const MathCtx *args)
{
    const MathNode *const node = &s_nodes[args->node];
    if ((node->flags & MATH_HIDDEN) != 0u)
    {
        return 1;
    }
    const unsigned int role = ((node->flags & MATH_UNKNOWN) != 0u) ? CLI_PREVIEW_ROLE_SIGNAL : args->role;
    const int x = args->x + node->ox;
    const int y = args->y + node->oy;
    int kept = 1;
    // a glyph that grew draws its size, and one built of pieces draws only its pieces
    const unsigned int drawn = (node->kind == MATH_GLYPH) ? math_drawn(node) : 0u;
    if (drawn != 0u)
    {
        kept = latex_placed_put(&(LatexPlaced){.code = drawn,
                                               .size = node->size,
                                               .x = x,
                                               .y = y,
                                               .width = latex_advance(drawn, node->size),
                                               .role = role});
    }
    else if (node->kind == MATH_RULE)
    {
        // a rule's height is its thickness, kept in its size
        kept = latex_placed_put(&(LatexPlaced){
            .code = 0u, .x = args->x, .y = args->y, .width = node->width, .height = node->height, .role = role});
    }
    for (unsigned int child = node->first; kept && (child != LATEX_NONE); child = s_nodes[child].next)
    {
        if (s_nodes[child].kind == MATH_STYLE)
        {
            continue;
        }
        kept =
            math_place(&(MathCtx){.node = child, .x = x + s_nodes[child].dx, .y = y + s_nodes[child].dy, .role = role});
    }
    if (kept && (node->sub != LATEX_NONE))
    {
        kept = math_place(&(MathCtx){.node = node->sub,
                                     .x = args->x + s_nodes[node->sub].dx,
                                     .y = args->y + s_nodes[node->sub].dy,
                                     .role = role});
    }
    if (kept && (node->sup != LATEX_NONE))
    {
        kept = math_place(&(MathCtx){.node = node->sup,
                                     .x = args->x + s_nodes[node->sup].dx,
                                     .y = args->y + s_nodes[node->sup].dy,
                                     .role = role});
    }
    return kept;
}

static int latex_math_set(const LatexMathCfg *args)
{
    s_node_count = 1u;
    s_array_count = 0u;
    s_nodes[0] = (MathNode){.kind = MATH_LIST,
                            .first = LATEX_NONE,
                            .last = LATEX_NONE,
                            .next = LATEX_NONE,
                            .part_a = LATEX_NONE,
                            .part_b = LATEX_NONE,
                            .sub = LATEX_NONE,
                            .sup = LATEX_NONE};
    unsigned int root = 0u;
    if (args->rows_kind == LATEX_ROWS_NONE)
    {
        root = math_list(&(MathCtx){.from = args->from, .to = args->to, .alphabet = LATEX_MATH_DEFAULT, .depth = 0u});
    }
    else if (s_array_count < MATH_ARRAYS)
    {
        // the rows of a display environment: an array whose first row's baseline is its own
        root = EMBED_CALL(math_node, MathCtx, .node = MATH_ARRAY);
        MathArray *const array = &s_arrays[s_array_count];
        *array = (MathArray){.cell_style = LATEX_DISPLAY, .top = 1};
        s_nodes[root].value = (int)s_array_count;
        s_array_count += 1u;
        unsigned int rows[MATH_ROWS][2];
        const unsigned int row_count = latex_rows(args->from, args->to, rows, MATH_ROWS, 0);
        unsigned int cols = 1u;
        if (args->rows_kind == LATEX_ROWS_ALIGN)
        {
            for (unsigned int row = 0u; row < row_count; row += 1u)
            {
                unsigned int cells[MATH_COLUMNS][2];
                const unsigned int count = latex_rows(rows[row][0], rows[row][1], cells, MATH_COLUMNS, 1);
                cols = (count > cols) ? count : cols;
            }
            array->pairs = 1;
        }
        array->rows = row_count;
        array->cols = cols;
        for (unsigned int column = 0u; column < cols; column += 1u)
        {
            array->align[column] = (args->rows_kind == LATEX_ROWS_ALIGN) ? (((column % 2u) == 0u) ? 'r' : 'l') : 'c';
        }
        for (unsigned int row = 0u; row < row_count; row += 1u)
        {
            unsigned int cells[MATH_COLUMNS][2];
            const unsigned int count = (args->rows_kind == LATEX_ROWS_ALIGN)
                                           ? latex_rows(rows[row][0], rows[row][1], cells, MATH_COLUMNS, 1)
                                           : 1u;
            if (args->rows_kind != LATEX_ROWS_ALIGN)
            {
                cells[0][0] = rows[row][0];
                cells[0][1] = rows[row][1];
            }
            for (unsigned int column = 0u; column < cols; column += 1u)
            {
                unsigned int cell = (column < count) ? math_list(&(MathCtx){.from = cells[column][0],
                                                                            .to = cells[column][1],
                                                                            .alphabet = LATEX_MATH_DEFAULT,
                                                                            .depth = 1u})
                                                     : EMBED_CALL(math_node, MathCtx, .node = MATH_LIST);
                // The right cell of a pair starts with an empty ordinary atom in its own list, as amsmath puts {}
                // there. A relation at the start of the cell then takes its thick space on the left
                const unsigned int empty = (array->pairs && ((column % 2u) == 1u) && (cell != 0u))
                                               ? EMBED_CALL(math_node, MathCtx, .node = MATH_LIST)
                                               : 0u;
                if (empty != 0u)
                {
                    s_nodes[empty].next = s_nodes[cell].first;
                    s_nodes[cell].first = empty;
                    s_nodes[cell].last = (s_nodes[cell].last == LATEX_NONE) ? empty : s_nodes[cell].last;
                }
                EMBED_CALL(math_append, MathCtx, .list = root, .node = cell);
            }
        }
    }
    math_measure(&(MathCtx){.node = root, .style = args->style, .size = args->size});
    const MathNode *const node = &s_nodes[root];
    *args->box_out = (LatexBox){node->width, node->height, node->depth};
    // A line may break after a relation or a binary atom at the formula's top level. TeX puts no break before a
    // second relation, nor at the formula's end. A break takes the penalty TeX gives it: 500 after a relation, 700
    // after a binary atom
    if ((args->rows_kind == LATEX_ROWS_NONE) && (args->breaks_out != EMBED_NULL) &&
        (args->breaks_count_out != EMBED_NULL))
    {
        unsigned int count = 0u;
        for (unsigned int child = node->first; (child != LATEX_NONE) && (count < args->breaks_capacity);
             child = s_nodes[child].next)
        {
            const MathNode *const one = &s_nodes[child];
            const int atom = (one->kind != MATH_SPACE) && (one->kind != MATH_STYLE);
            if (!atom || ((one->kind_class != CLI_LATEX_REL) && (one->kind_class != CLI_LATEX_BIN)))
            {
                continue;
            }
            unsigned int after = one->next;
            while ((after != LATEX_NONE) &&
                   ((s_nodes[after].kind == MATH_SPACE) || (s_nodes[after].kind == MATH_STYLE)))
            {
                after = s_nodes[after].next;
            }
            if ((after == LATEX_NONE) || (s_nodes[after].kind_class == CLI_LATEX_REL))
            {
                continue;
            }
            args->breaks_out[count] = (LatexBreak){.end = args->x + one->dx + one->width,
                                                   .next = args->x + s_nodes[after].dx,
                                                   .penalty = (one->kind_class == CLI_LATEX_REL) ? 500 : 700};
            count += 1u;
        }
        *args->breaks_count_out = count;
    }
    // the baselines of the rows of a display environment, from the first's
    if ((args->rows_kind != LATEX_ROWS_NONE) && (args->baselines_out != EMBED_NULL) && (node->kind == MATH_ARRAY))
    {
        // an array's place is below MATH_ARRAYS
        const MathArray *const array = &s_arrays[(unsigned int)node->value];
        unsigned int cell = node->first;
        unsigned int rows = 0u;
        for (unsigned int row = 0u; (row < array->rows) && (row < args->baselines_capacity); row += 1u)
        {
            args->baselines_out[row] = (cell != LATEX_NONE) ? s_nodes[cell].dy : 0;
            for (unsigned int column = 0u; (column < array->cols) && (cell != LATEX_NONE); column += 1u)
            {
                cell = s_nodes[cell].next;
            }
            rows += 1u;
        }
        *args->rows_out = rows;
    }
    return math_place(&(MathCtx){.node = root, .x = args->x, .y = 0, .role = args->role});
}
