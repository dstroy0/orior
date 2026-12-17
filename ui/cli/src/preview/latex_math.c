// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// latex_math.c: a formula set as TeX sets math. The call reads the formula into a tree of nodes, then measures each
// node by the rules of the TeXbook's Appendix G in its style. Those are the space between two atoms by their classes,
// the scripts and the limits, the fraction and the radical, and the delimiters sized to what they hold. Last, it
// places each glyph and rule of the tree.
//
// The nodes are a static table at a bound. A formula that passes it keeps what it read up to there. The node at 0
// holds nothing, and the call gives it where the table is full, and drops what goes into it
#include "latex_internal.h"

#include "../text/text.h"

// the bounds of the tables: the nodes of one formula, its arrays, and the columns of an array
#define MATH_NODES 8192u
#define MATH_ARRAYS 128u
#define MATH_COLUMNS 32u
#define MATH_ROWS 256u

// the kinds of node: a list, a glyph, a rule, a space, a fraction, a radical, a pair of delimiters about a list, an
// accent, an array, a change of style, a line over or under a list, and a list set over or under another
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

// the flags of a node: limits over and under it, no limits, a delimiter sized with its pair, a large operator, a wide
// accent, a stack over its base, a style that the node forces, a name the call does not know, and a node that takes
// its room but draws nothing
#define MATH_LIMITS 1u
#define MATH_NOLIMITS 2u
#define MATH_SCALED 4u
#define MATH_LARGE 8u
#define MATH_WIDE 16u
#define MATH_OVER 32u
#define MATH_FORCED 64u
#define MATH_UNKNOWN 128u
#define MATH_HIDDEN 256u

// TeX's measures of math, in thousandths of the style's em: the axis, the x-height, the shifts of a numerator and a
// denominator in display and in text style, the shifts of the scripts, the drops of the scripts of a box, the space
// after a script, the space of a null delimiter, and the limits' gaps
#define MATH_AXIS 250
#define MATH_X_HEIGHT 430
#define MATH_NUM_DISPLAY 677
#define MATH_NUM_TEXT 394
#define MATH_NUM_ATOP 444
#define MATH_DENOM_DISPLAY 686
#define MATH_DENOM_TEXT 345
#define MATH_SUP_DISPLAY 413
#define MATH_SUP_TEXT 363
#define MATH_SUB_ALONE 150
#define MATH_SUB_BOTH 247
#define MATH_SUP_DROP 386
#define MATH_SUB_DROP 50
#define MATH_SCRIPT_SPACE 50
#define MATH_NULL_DELIMITER 120
#define MATH_LIMIT_GAP_ABOVE 111
#define MATH_LIMIT_GAP_BELOW 167
#define MATH_LIMIT_RISE 200
#define MATH_LIMIT_FALL 600
// a large operator's scale in display style, in thousandths, for a sum and for an integral
#define MATH_LARGE_DISPLAY 1400
#define MATH_INTEGRAL_DISPLAY 1600
// the delimiters' factor and shortfall, as TeX sizes a delimiter to what it holds
#define MATH_DELIMITER_FACTOR 901
#define MATH_DELIMITER_SHORT 500
// a row of an array: its strut above and below the baseline, the gap between two columns, between two pairs, and the
// added gap between two rows of an alignment
#define MATH_STRUT_HEIGHT 840
#define MATH_STRUT_DEPTH 360
#define MATH_COLUMN_GAP 1000
#define MATH_PAIR_GAP 2000
#define MATH_JOT 300

// One node: its kind, its glyph's character, its class, its flags, its glyph's em in pixels and its style. Then its
// children, the first and the last, and the next of its siblings. Then the two parts that its kind names, and its
// scripts. Then the characters of its delimiters, 0 for none, and a value its kind reads. Then its box, its place in
// its parent, and the shift of its own content inside its box. Places are in thousandths of a pixel
typedef struct
{
    unsigned int kind;
    unsigned int code;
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

// One array: its rows and columns, the alignment of each column, the style of its cells, and the gap between its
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

// One command of math: its name, its handler, and a value the handler reads, and a class
typedef struct
{
    const char *name;
    unsigned int handler;
    int value;
    unsigned int kind_class;
} MathCommand;

// the commands of math in the order of their names, for a search by halves
static const MathCommand s_commands[] = {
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
    {"acute", MATH_DO_ACCENT, 0xB4, 0u},
    {"arccos", MATH_DO_FUNCTION, 0, CLI_LATEX_OP},
    {"arcsin", MATH_DO_FUNCTION, 0, CLI_LATEX_OP},
    {"arctan", MATH_DO_FUNCTION, 0, CLI_LATEX_OP},
    {"arg", MATH_DO_FUNCTION, 0, CLI_LATEX_OP},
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
    {"boldsymbol", MATH_DO_ALPHABET, LATEX_BOLD_ITALIC, 0u},
    {"breve", MATH_DO_ACCENT, 0x2D8, 0u},
    {"cfrac", MATH_DO_FRAC, LATEX_DISPLAY, 0u},
    {"check", MATH_DO_ACCENT, 0x2C7, 0u},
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
    {"limits", MATH_DO_LIMITS, MATH_LIMITS, 0u},
    {"limsup", MATH_DO_FUNCTION, 1, CLI_LATEX_OP},
    {"ln", MATH_DO_FUNCTION, 0, CLI_LATEX_OP},
    {"log", MATH_DO_FUNCTION, 0, CLI_LATEX_OP},
    {"lvert", MATH_DO_GLYPH, '|', CLI_LATEX_OPEN},
    {"mathbb", MATH_DO_ALPHABET, LATEX_DOUBLE_STRUCK, 0u},
    {"mathbf", MATH_DO_ALPHABET, LATEX_BOLD, 0u},
    {"mathcal", MATH_DO_ALPHABET, LATEX_SCRIPT_LETTERS, 0u},
    {"mathfrak", MATH_DO_ALPHABET, LATEX_FRAKTUR, 0u},
    {"mathit", MATH_DO_ALPHABET, LATEX_ITALIC, 0u},
    {"mathnormal", MATH_DO_ALPHABET, LATEX_MATH_DEFAULT, 0u},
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
    {"overbrace", MATH_DO_OVERLINE, 0, 0u},
    {"overline", MATH_DO_OVERLINE, 0, 0u},
    {"overset", MATH_DO_STACK, MATH_OVER, CLI_LATEX_ORD},
    {"phantom", MATH_DO_PHANTOM, 0, 0u},
    {"pmb", MATH_DO_ALPHABET, LATEX_BOLD_ITALIC, 0u},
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
    {"underbrace", MATH_DO_UNDERLINE, 0, 0u},
    {"underline", MATH_DO_UNDERLINE, 0, 0u},
    {"underset", MATH_DO_STACK, 0, CLI_LATEX_ORD},
    {"vec", MATH_DO_ACCENT, 0x20D7, 0u},
    {"vert", MATH_DO_GLYPH, '|', CLI_LATEX_ORD},
    {"vphantom", MATH_DO_PHANTOM, 0, 0u},
    {"widehat", MATH_DO_ACCENT, 0x2C6, 1u},
    {"widetilde", MATH_DO_ACCENT, 0x2DC, 1u},
};
#define MATH_COMMANDS (sizeof(s_commands) / sizeof(s_commands[0]))

typedef struct
{
    unsigned int from;
    unsigned int to;
    unsigned int alphabet;
    unsigned int depth;
    unsigned int list;
    unsigned int node;
    unsigned int style;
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

// the command of math named by `name` of `length` bytes, NULL where none is. A search by halves finds it
EMBED_INLINE const MathCommand *math_command(const MathCtx *args)
{
    unsigned int low = 0u;
    unsigned int high = MATH_COMMANDS;
    while (low < high)
    {
        const unsigned int middle = low + ((high - low) / 2u);
        const char *const name = s_commands[middle].name;
        const unsigned int length = (unsigned int)cellul.len(&(CatenaFinitaCfg){.src = name, .cap = LATEX_NAME});
        const unsigned int shorter = (length < args->length) ? length : args->length;
        int order = memor.cmp(&(MemoriaCfg){.src = name, .other = args->name, .bytes = shorter});
        order = (order != 0) ? order : ((length < args->length) ? -1 : ((length > args->length) ? 1 : 0));
        if (order == 0)
        {
            return &s_commands[middle];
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

unsigned int latex_rows(unsigned int from, unsigned int to, unsigned int (*ranges_out)[2], unsigned int capacity,
                        int cells)
{
    const char *const text = g_cli_latex.text;
    unsigned int count = 0u;
    unsigned int start = from;
    unsigned int at = from;
    int braces = 0;
    int environments = 0;
    while ((at < to) && (count + 1u < capacity))
    {
        at = (unsigned int)EMBED_CALL(cli_text_at_size_classes.to_any, CliTextAtSizeClassesCfg, .text = text, .at = at,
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

// the argument from `from`, a group or one token, read as a list in `alphabet`: the list into `node`'s place of
// `*list_out`, and the place past the argument
static unsigned int math_argument(const MathCtx *args, unsigned int *list_out)
{
    const char *const text = g_cli_latex.text;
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
    const char *const text = g_cli_latex.text;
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
    const char *const text = g_cli_latex.text;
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
    if ((command != NULL) && (command->handler == MATH_DO_GLYPH))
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
    const char *const text = g_cli_latex.text;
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
            at = (unsigned int)EMBED_CALL(cli_text_at_size_classes.end_any, CliTextAtSizeClassesCfg, .text = text,
                                          .at = at, .size = args->to, .set = " \n\t~\x1f");
            continue;
        }
        if (byte == '$')
        {
            const unsigned int close =
                (unsigned int)EMBED_CALL(cli_text_at_size_classes.to_any, CliTextAtSizeClassesCfg, .text = text,
                                         .at = at + 1u, .size = args->to, .set = "$");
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

// the environment of math whose \begin's name runs to `from`: an array of its rows and cells with its delimiters.
// The place past its \end
static unsigned int math_environment(const MathCtx *args)
{
    const char *const text = g_cli_latex.text;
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
        if (ended == NULL)
        {
            end = args->to;
            break;
        }
        const char *const begun = cellul.find(&(CatenaFinitaCfg){.src = text + search,
                                                                 .cap = (unsigned int)(ended - text) - search,
                                                                 .other = opening,
                                                                 .other_cap = LATEX_NEEDLE - 8u,
                                                                 .other_len = 8u + length});
        if (begun != NULL)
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
                walk = (unsigned int)EMBED_CALL(cli_text_at_size_classes.to_any, CliTextAtSizeClassesCfg, .text = text,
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
    const char *const text = g_cli_latex.text;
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
    if (command == NULL)
    {
        unsigned int kind = CLI_LATEX_ORD;
        unsigned int code = latex_symbol(text + name, length, &kind);
        if (code == 0u)
        {
            // a name the call does not know shows as it is written, marked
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
        s_nodes[node].value = (command->handler == MATH_DO_FRAC) ? 1 : 0;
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
        while (walk < args->to)
        {
            walk = (unsigned int)EMBED_CALL(cli_text_at_size_classes.to_any, CliTextAtSizeClassesCfg, .text = text,
                                            .at = walk, .size = args->to, .set = "\\");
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
                if (depth == 0u)
                {
                    body_end = walk;
                    break;
                }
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
        // an accent's character is a code point
        s_nodes[node].code = (unsigned int)command->value;
        s_nodes[node].flags |= (command->kind_class != 0u) ? MATH_WIDE : 0u;
        EMBED_CALL(math_append, MathCtx, .list = list, .node = node);
        return at;
    }
    case MATH_DO_OVERLINE:
    case MATH_DO_UNDERLINE: {
        const unsigned int node = EMBED_CALL(
            math_node, MathCtx, .node = (command->handler == MATH_DO_OVERLINE) ? MATH_OVERLINE : MATH_UNDERLINE);
        at = math_argument(&reading, &first);
        s_nodes[node].part_a = first;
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
        const unsigned long long whole = EMBED_CALL(cli_text_at_size.number, CliTextAtSizeCfg, .text = text,
                                                    .at = range[0], .size = range[1], .end = &end);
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
            last->flags = (last->flags & ~(MATH_LIMITS | MATH_NOLIMITS)) | (unsigned int)command->value;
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
        const char *const shown = (value != NULL) ? value : "??";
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
    MathNode *const list = &s_nodes[args->list];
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
    const char *const text = g_cli_latex.text;
    const unsigned int list = EMBED_CALL(math_node, MathCtx, .node = MATH_LIST);
    if (args->depth >= LATEX_DEPTH)
    {
        return list;
    }
    unsigned int at = args->from;
    while (at < args->to)
    {
        at = (unsigned int)EMBED_CALL(cli_text_at_size_classes.end_any, CliTextAtSizeClassesCfg, .text = text, .at = at,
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
            const unsigned int run = (unsigned int)EMBED_CALL(cli_text_at_size_classes.end_any, CliTextAtSizeClassesCfg,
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

// the em of `style` in pixels for a body of `size`: the body's in display and text style, seven tenths of it in
// script style and half of it in scriptscript style
EMBED_INLINE unsigned int math_size(const MathCtx *args)
{
    if (args->style <= LATEX_TEXT)
    {
        return args->size;
    }
    const unsigned int scaled = (args->style == LATEX_SCRIPT) ? (args->size * 7u + 5u) / 10u : (args->size + 1u) / 2u;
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

// the glyph node `node` sized: its em, its advance, and its ink above and below its baseline. A large operator grows in
// display style and centers on the axis. A delimiter sized with its pair takes the size of `value` thousandths of an
// em
static void math_glyph_measure(const MathCtx *args)
{
    MathNode *const node = &s_nodes[args->node];
    const unsigned int size = EMBED_CALL(math_size, MathCtx, .style = args->style, .size = args->size);
    const CliLatexMetric *const metric = latex_metric(node->code);
    const int top = (metric != NULL) ? metric->top : 700;
    const int foot = (metric != NULL) ? metric->foot : 0;
    unsigned int em = (node->size != 0u) ? node->size : size;
    if (((node->flags & MATH_LARGE) != 0u) && (args->style == LATEX_DISPLAY) && (node->size == 0u))
    {
        const unsigned int scale =
            ((node->code >= 0x222Bu) && (node->code <= 0x2233u)) ? MATH_INTEGRAL_DISPLAY : MATH_LARGE_DISPLAY;
        em = (size * scale + 500u) / 1000u;
    }
    if (((node->flags & MATH_SCALED) != 0u) && (node->value > 0) && (node->size == 0u))
    {
        // a size of a few ems
        em = (unsigned int)(((long long)node->value * (long long)size + (long long)(top - foot) / 2LL) /
                            (long long)((top - foot) > 0 ? (top - foot) : 1));
        em = (em > size) ? em : size;
    }
    node->size = em;
    node->width = ((node->flags & MATH_SCALED) != 0u) && (node->value < 0) ? 0 : latex_advance(node->code, em);
    node->ox = 0;
    node->oy = 0;
    const int centered = ((node->flags & (MATH_LARGE | MATH_SCALED)) != 0u) && (node->value >= 0);
    if (centered)
    {
        const int axis = EMBED_CALL(math_em, MathCtx, .x = MATH_AXIS, .size = size);
        node->oy = axis - (int)(((long long)(top + foot) * (long long)em) / 2LL);
    }
    node->height = (top * (int)em) + node->oy;
    node->depth = -((foot * (int)em) + node->oy);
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
    MathNode *const sub = (node->sub != LATEX_NONE) ? &s_nodes[node->sub] : NULL;
    MathNode *const sup = (node->sup != LATEX_NONE) ? &s_nodes[node->sup] : NULL;
    if (sub != NULL)
    {
        math_measure(&(MathCtx){.node = node->sub, .style = script_style, .size = args->size});
    }
    if (sup != NULL)
    {
        math_measure(&(MathCtx){.node = node->sup, .style = script_style, .size = args->size});
    }
    const int limits = (((node->flags & MATH_LIMITS) != 0u) && (style == LATEX_DISPLAY)) ||
                       (((node->flags & MATH_LIMITS) != 0u) && ((node->flags & MATH_NOLIMITS) == 0u) &&
                        (node->kind_class == CLI_LATEX_OP) && (style == LATEX_DISPLAY));
    if (limits)
    {
        int width = node->width;
        width = ((sup != NULL) && (sup->width > width)) ? sup->width : width;
        width = ((sub != NULL) && (sub->width > width)) ? sub->width : width;
        const int shift = (width - node->width) / 2;
        node->ox += shift;
        int height = node->height;
        int depth = node->depth;
        if (sup != NULL)
        {
            const int gap = EMBED_CALL(math_em, MathCtx, .x = MATH_LIMIT_GAP_ABOVE, .size = size);
            const int rise = EMBED_CALL(math_em, MathCtx, .x = MATH_LIMIT_RISE, .size = size) - sup->depth;
            sup->dx = (width - sup->width) / 2;
            sup->dy = node->height + ((gap > rise) ? gap : rise) + sup->depth;
            height = sup->dy + sup->height;
        }
        if (sub != NULL)
        {
            const int gap = EMBED_CALL(math_em, MathCtx, .x = MATH_LIMIT_GAP_BELOW, .size = size);
            const int fall = EMBED_CALL(math_em, MathCtx, .x = MATH_LIMIT_FALL, .size = size) - sub->height;
            sub->dx = (width - sub->width) / 2;
            sub->dy = -(node->depth + ((gap > fall) ? gap : fall) + sub->height);
            depth = -sub->dy + sub->depth;
        }
        node->width = width;
        node->height = height;
        node->depth = depth;
        return;
    }
    const int glyph = node->kind == MATH_GLYPH;
    const int x_height = EMBED_CALL(math_em, MathCtx, .x = MATH_X_HEIGHT, .size = size);
    const int rule = EMBED_CALL(math_em, MathCtx, .x = CLI_LATEX_RULE, .size = size);
    const int sup_drop =
        glyph ? 0 : node->height - EMBED_CALL(math_em, MathCtx, .x = MATH_SUP_DROP, .size = script_size);
    const int sub_drop =
        glyph ? 0 : node->depth + EMBED_CALL(math_em, MathCtx, .x = MATH_SUB_DROP, .size = script_size);
    int up = 0;
    int down = 0;
    if (sup != NULL)
    {
        const int least = EMBED_CALL(math_em, MathCtx, .x = (style == LATEX_DISPLAY) ? MATH_SUP_DISPLAY : MATH_SUP_TEXT,
                                     .size = size);
        up = (sup_drop > least) ? sup_drop : least;
        up = (sup->depth + (x_height / 4) > up) ? sup->depth + (x_height / 4) : up;
    }
    if ((sub != NULL) && (sup == NULL))
    {
        const int least = EMBED_CALL(math_em, MathCtx, .x = MATH_SUB_ALONE, .size = size);
        down = (sub_drop > least) ? sub_drop : least;
        down = (sub->height - ((4 * x_height) / 5) > down) ? sub->height - ((4 * x_height) / 5) : down;
    }
    if ((sub != NULL) && (sup != NULL))
    {
        const int least = EMBED_CALL(math_em, MathCtx, .x = MATH_SUB_BOTH, .size = size);
        down = (sub_drop > least) ? sub_drop : least;
        const int gap = (up - sup->depth) - (sub->height - down);
        if (gap < 4 * rule)
        {
            down += (4 * rule) - gap;
            const int lift = ((4 * x_height) / 5) - (up - sup->depth);
            if (lift > 0)
            {
                up += lift;
                down -= lift;
            }
        }
    }
    // an integral's superscript sits right of its lean, and its subscript under it
    const int lean =
        ((node->flags & MATH_LARGE) != 0u) && (node->code >= 0x222Bu) && (node->code <= 0x2233u) ? node->width / 3 : 0;
    int width = node->width;
    const int space = EMBED_CALL(math_em, MathCtx, .x = MATH_SCRIPT_SPACE, .size = args->size);
    if (sup != NULL)
    {
        sup->dx = node->width + (lean / 2);
        sup->dy = up;
        width = (sup->dx + sup->width + space > width) ? sup->dx + sup->width + space : width;
        node->height = (up + sup->height > node->height) ? up + sup->height : node->height;
    }
    if (sub != NULL)
    {
        sub->dx = node->width - lean;
        sub->dy = -down;
        width = (sub->dx + sub->width + space > width) ? sub->dx + sub->width + space : width;
        node->depth = (down + sub->depth > node->depth) ? down + sub->depth : node->depth;
    }
    node->width = width;
}

// a glyph node of the delimiter `code` sized to cover `height` above and `depth` below the axis of `style`, as TeX
// sizes a delimiter, put after the children of `node` at `x`: its width
static int math_fence_glyph(const MathCtx *args, unsigned int code, int height, int depth, int x)
{
    const unsigned int size = EMBED_CALL(math_size, MathCtx, .style = args->style, .size = args->size);
    if (code == 0u)
    {
        return EMBED_CALL(math_em, MathCtx, .x = MATH_NULL_DELIMITER, .size = size);
    }
    const int axis = EMBED_CALL(math_em, MathCtx, .x = MATH_AXIS, .size = size);
    const int above = height - axis;
    const int below = depth + axis;
    const int half = (above > below) ? above : below;
    const int by_factor = (int)(((long long)2 * half * MATH_DELIMITER_FACTOR) / 1000LL);
    const int by_short = (2 * half) - EMBED_CALL(math_em, MathCtx, .x = MATH_DELIMITER_SHORT, .size = size);
    const int need = (by_factor > by_short) ? by_factor : by_short;
    const CliLatexMetric *const metric = latex_metric(code);
    const int span = ((metric != NULL) && (metric->top > metric->foot)) ? metric->top - metric->foot : 1000;
    // a delimiter's em is a few times the body's
    unsigned int em = (unsigned int)((need + span - 1) / span);
    em = (em > size) ? em : size;
    const unsigned int glyph = EMBED_CALL(math_glyph, MathCtx, .code = code, .kind_class = CLI_LATEX_ORD);
    MathNode *const made = &s_nodes[glyph];
    made->size = em;
    made->width = latex_advance(code, em);
    const int top = (metric != NULL) ? metric->top : 750;
    const int foot = (metric != NULL) ? metric->foot : -250;
    made->oy = axis - (int)(((long long)(top + foot) * (long long)em) / 2LL);
    made->height = (top * (int)em) + made->oy;
    made->depth = -((foot * (int)em) + made->oy);
    made->dx = x;
    made->dy = 0;
    EMBED_CALL(math_append, MathCtx, .list = args->node, .node = glyph);
    return made->width;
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
        math_measure(&(MathCtx){.node = child, .style = style, .size = args->size});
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

// the array `node` measured: its cells in their style, each column as wide as its widest cell, each row as tall as its
// tallest and its strut. It centers on the axis, or its first row's baseline is its own. Its delimiters go about it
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
    const int axis = EMBED_CALL(math_em, MathCtx, .x = MATH_AXIS, .size = size);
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
    const int rule = EMBED_CALL(math_em, MathCtx, .x = CLI_LATEX_RULE, .size = size);
    const int axis = EMBED_CALL(math_em, MathCtx, .x = MATH_AXIS, .size = size);
    const int x_height = EMBED_CALL(math_em, MathCtx, .x = MATH_X_HEIGHT, .size = size);
    node->ox = 0;
    node->oy = 0;
    switch (node->kind)
    {
    case MATH_GLYPH:
        math_glyph_measure(&(MathCtx){.node = args->node, .style = style, .size = args->size});
        break;
    case MATH_LIST:
        math_list_measure(&(MathCtx){.node = args->node, .style = style, .size = args->size});
        break;
    case MATH_FRAC: {
        const unsigned int part_style = EMBED_CALL(math_fraction_style, MathCtx, .style = own);
        const unsigned int own_size = EMBED_CALL(math_size, MathCtx, .style = own, .size = args->size);
        MathNode *const num = &s_nodes[node->part_a];
        MathNode *const den = &s_nodes[node->part_b];
        math_measure(&(MathCtx){.node = node->part_a, .style = part_style, .size = args->size});
        math_measure(&(MathCtx){.node = node->part_b, .style = part_style, .size = args->size});
        const int own_rule =
            (node->value != 0) ? EMBED_CALL(math_em, MathCtx, .x = CLI_LATEX_RULE, .size = own_size) : 0;
        const int own_axis = EMBED_CALL(math_em, MathCtx, .x = MATH_AXIS, .size = own_size);
        const int display = own == LATEX_DISPLAY;
        int up = EMBED_CALL(math_em, MathCtx,
                            .x = display ? MATH_NUM_DISPLAY : ((own_rule != 0) ? MATH_NUM_TEXT : MATH_NUM_ATOP),
                            .size = own_size);
        int down = EMBED_CALL(math_em, MathCtx, .x = display ? MATH_DENOM_DISPLAY : MATH_DENOM_TEXT, .size = own_size);
        const int default_rule = EMBED_CALL(math_em, MathCtx, .x = CLI_LATEX_RULE, .size = own_size);
        if (own_rule != 0)
        {
            const int clear = display ? 3 * own_rule : own_rule;
            const int above = (up - num->depth) - (own_axis + (own_rule / 2));
            up += (above < clear) ? clear - above : 0;
            const int below = (own_axis - (own_rule / 2)) - (den->height - down);
            down += (below < clear) ? clear - below : 0;
        }
        else
        {
            const int clear = display ? 7 * default_rule : 3 * default_rule;
            const int gap = (up - num->depth) - (den->height - down);
            if (gap < clear)
            {
                up += (clear - gap) / 2;
                down += (clear - gap) / 2;
            }
        }
        const int null = EMBED_CALL(math_em, MathCtx, .x = MATH_NULL_DELIMITER, .size = own_size);
        const int inner = (num->width > den->width) ? num->width : den->width;
        int left = null;
        node->first = LATEX_NONE;
        node->last = LATEX_NONE;
        if (node->left != 0u)
        {
            left = math_fence_glyph(&(MathCtx){.node = args->node, .style = own, .size = args->size}, node->left,
                                    up + num->height, down + den->depth, 0);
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
            width += math_fence_glyph(&(MathCtx){.node = args->node, .style = own, .size = args->size}, node->right,
                                      up + num->height, down + den->depth, width);
        }
        else
        {
            width += null;
        }
        node->width = width;
        node->height = up + num->height;
        node->depth = down + den->depth;
        break;
    }
    case MATH_SQRT: {
        MathNode *const body = &s_nodes[node->part_a];
        math_measure(&(MathCtx){.node = node->part_a, .style = style, .size = args->size});
        const int clear = (style == LATEX_DISPLAY) ? rule + (x_height / 4) : rule + (rule / 4);
        const int need = body->height + body->depth + clear + rule;
        const CliLatexMetric *const metric = latex_metric(0x221Au);
        const int top = (metric != NULL) ? metric->top : 820;
        const int foot = (metric != NULL) ? metric->foot : -235;
        // a radical's em is a few times the body's
        unsigned int em = (unsigned int)((need + (top - foot) - 1) / (top - foot));
        em = (em > size) ? em : size;
        const int crown = body->height + clear + rule;
        node->first = LATEX_NONE;
        node->last = LATEX_NONE;
        int shift = 0;
        if (node->part_b != LATEX_NONE)
        {
            MathNode *const index = &s_nodes[node->part_b];
            math_measure(&(MathCtx){.node = node->part_b, .style = LATEX_SCRIPTSCRIPT, .size = args->size});
            const int room = (int)(420 * (int)em);
            shift = (index->width > room) ? index->width - room : 0;
            index->dx = shift + room - index->width;
            index->dy = (crown - ((top - foot) * (int)em)) + (((top - foot) * (int)em * 6) / 10) + index->depth;
            EMBED_CALL(math_append, MathCtx, .list = args->node, .node = node->part_b);
        }
        const unsigned int radical = EMBED_CALL(math_glyph, MathCtx, .code = 0x221Au, .kind_class = CLI_LATEX_ORD);
        MathNode *const sign = &s_nodes[radical];
        sign->size = em;
        sign->width = latex_advance(0x221Au, em);
        sign->dx = shift;
        sign->dy = crown - (top * (int)em);
        sign->height = top * (int)em;
        sign->depth = -foot * (int)em;
        EMBED_CALL(math_append, MathCtx, .list = args->node, .node = radical);
        const int body_x = shift + (800 * (int)em);
        body->dx = body_x;
        body->dy = 0;
        EMBED_CALL(math_append, MathCtx, .list = args->node, .node = node->part_a);
        EMBED_CALL(math_rule, MathCtx, .node = args->node, .x = (body_x + body->width) - (shift + (760 * (int)em)),
                   .size = (unsigned int)rule, .code = (unsigned int)(shift + (760 * (int)em)), .y = crown - rule);
        node->width = body_x + body->width + EMBED_CALL(math_em, MathCtx, .x = MATH_SCRIPT_SPACE, .size = size);
        node->height = crown;
        const int sign_depth = -(sign->dy + (foot * (int)em));
        node->depth = (body->depth > sign_depth) ? body->depth : sign_depth;
        if (node->part_b != LATEX_NONE)
        {
            const MathNode *const index = &s_nodes[node->part_b];
            node->height = (index->dy + index->height > node->height) ? index->dy + index->height : node->height;
        }
        break;
    }
    case MATH_FENCE: {
        MathNode *const body = &s_nodes[node->part_a];
        math_measure(&(MathCtx){.node = node->part_a, .style = style, .size = args->size});
        // the delimiters in the middle take the pair's size, and the body sets again with them
        const int half_above = body->height - axis;
        const int half_below = body->depth + axis;
        const int half = (half_above > half_below) ? half_above : half_below;
        int scaled = 0;
        for (unsigned int child = body->first; child != LATEX_NONE; child = s_nodes[child].next)
        {
            if (((s_nodes[child].flags & MATH_SCALED) != 0u) && (s_nodes[child].value == 0))
            {
                s_nodes[child].value = (2 * half * 1000) / (int)(size > 0u ? size : 1u);
                s_nodes[child].size = 0u;
                scaled = 1;
            }
        }
        if (scaled)
        {
            math_measure(&(MathCtx){.node = node->part_a, .style = style, .size = args->size});
        }
        node->first = LATEX_NONE;
        node->last = LATEX_NONE;
        const int left = math_fence_glyph(&(MathCtx){.node = args->node, .style = style, .size = args->size},
                                          node->left, body->height, body->depth, 0);
        body->dx = left;
        body->dy = 0;
        EMBED_CALL(math_append, MathCtx, .list = args->node, .node = node->part_a);
        s_nodes[node->part_a].next = LATEX_NONE;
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
        MathNode *const base = &s_nodes[node->part_a];
        math_measure(&(MathCtx){.node = node->part_a, .style = style, .size = args->size});
        const CliLatexMetric *const metric = latex_metric(node->code);
        unsigned int em = size;
        if (((node->flags & MATH_WIDE) != 0u) && (metric != NULL) && (metric->advance > 0))
        {
            // a wide accent spans its base, at max three ems
            const int wanted = (base->width * 1000) / (metric->advance * 2);
            em = (wanted > (int)size) ? (unsigned int)wanted / 1000u : size;
            em = (em > size * 3u) ? size * 3u : ((em < size) ? size : em);
        }
        const unsigned int glyph = EMBED_CALL(math_glyph, MathCtx, .code = node->code, .kind_class = CLI_LATEX_ORD);
        MathNode *const mark = &s_nodes[glyph];
        mark->size = em;
        mark->width = latex_advance(node->code, em);
        const int lift = (base->height > x_height) ? base->height - x_height : 0;
        // an italic base's accent leans right with it
        const int skew = (base->kind == MATH_LIST) && (base->first != LATEX_NONE) &&
                                 (s_nodes[base->first].next == LATEX_NONE) && (s_nodes[base->first].code >= 0x1D434u) &&
                                 (s_nodes[base->first].code <= 0x1D4FFu)
                             ? EMBED_CALL(math_em, MathCtx, .x = 60, .size = size)
                             : 0;
        mark->dx = ((base->width - mark->width) / 2) + skew;
        mark->dy = lift;
        mark->height = ((metric != NULL) ? metric->top : 650) * (int)em;
        mark->depth = 0;
        node->first = LATEX_NONE;
        node->last = LATEX_NONE;
        base->dx = 0;
        base->dy = 0;
        EMBED_CALL(math_append, MathCtx, .list = args->node, .node = node->part_a);
        s_nodes[node->part_a].next = LATEX_NONE;
        EMBED_CALL(math_append, MathCtx, .list = args->node, .node = glyph);
        node->width = base->width;
        node->height = (lift + mark->height > base->height) ? lift + mark->height : base->height;
        node->depth = base->depth;
        node->kind_class = base->kind_class;
        break;
    }
    case MATH_OVERLINE:
    case MATH_UNDERLINE: {
        MathNode *const base = &s_nodes[node->part_a];
        math_measure(&(MathCtx){.node = node->part_a, .style = style, .size = args->size});
        node->first = LATEX_NONE;
        node->last = LATEX_NONE;
        base->dx = 0;
        base->dy = 0;
        EMBED_CALL(math_append, MathCtx, .list = args->node, .node = node->part_a);
        s_nodes[node->part_a].next = LATEX_NONE;
        const int over = node->kind == MATH_OVERLINE;
        EMBED_CALL(math_rule, MathCtx, .node = args->node, .x = base->width, .size = (unsigned int)rule, .code = 0u,
                   .y = over ? base->height + (3 * rule) : -(base->depth + (4 * rule)));
        node->width = base->width;
        node->height = over ? base->height + (5 * rule) : base->height;
        node->depth = over ? base->depth : base->depth + (5 * rule);
        break;
    }
    case MATH_STACK: {
        MathNode *const small = &s_nodes[node->part_a];
        MathNode *const base = &s_nodes[node->part_b];
        math_measure(&(MathCtx){.node = node->part_b, .style = style, .size = args->size});
        math_measure(&(MathCtx){
            .node = node->part_a, .style = EMBED_CALL(math_script_style, MathCtx, .style = style), .size = args->size});
        const int width = (small->width > base->width) ? small->width : base->width;
        node->first = LATEX_NONE;
        node->last = LATEX_NONE;
        base->dx = (width - base->width) / 2;
        base->dy = 0;
        small->dx = (width - small->width) / 2;
        const int over = (node->flags & MATH_OVER) != 0u;
        const int gap = 3 * rule;
        small->dy = over ? base->height + gap + small->depth : -(base->depth + gap + small->height);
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
    math_scripts(&(MathCtx){.node = args->node, .style = style, .size = args->size});
}

// the node `node` placed with its box's left at `x` and its baseline at `y`, each of its glyphs and rules put after the
// placed ones in `role`: 1, or 0 where the table fills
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
    if ((node->kind == MATH_GLYPH) && (node->code != 0u))
    {
        kept = latex_placed_put(&(LatexPlaced){.code = node->code,
                                               .size = node->size,
                                               .x = x,
                                               .y = y,
                                               .width = latex_advance(node->code, node->size),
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

int latex_math_set(const LatexMathCfg *args)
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
    if ((args->rows_kind == LATEX_ROWS_NONE) && (args->breaks_out != NULL) && (args->breaks_count_out != NULL))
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
    if ((args->rows_kind != LATEX_ROWS_NONE) && (args->baselines_out != NULL) && (node->kind == MATH_ARRAY))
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
