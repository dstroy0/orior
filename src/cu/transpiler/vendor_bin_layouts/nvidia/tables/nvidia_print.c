// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// nvidia_print.c: an encoding printed as the vendor's disassembler prints it, read off the FORMAT of its class. Also
// the encodings of the known-answer check, which the tables of each class build
#include "../../../../../../includes/platform/platform.h"
#include "ascii_persona_bitorum/ascii_persona_bitorum.h"
#include "cellularum_laboro/cellularum_laboro.h"
#include "embed_types.h"
#include "memoria_operor/memoria_operor.h"
#include "read.h"

// the characters of a name of a FORMAT: a list or an operand
#define TABLES_PRINT_NAME "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789_"

// the characters of the name of an operand, which can hold a dot, `dstfmt.srcfmt`
#define TABLES_PRINT_DOTTED "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789_."

// the room of the text of one operand or one bracket, with its terminator
#define TABLES_PRINT_PART 192u

// the marks that a FORMAT puts before an operand, `[-]`, `[||]`, `[!]` and `[~]`, one bit each
#define TABLES_MARK_NEGATE 0x1u
#define TABLES_MARK_ABSOLUTE 0x2u
#define TABLES_MARK_NOT 0x4u
#define TABLES_MARK_INVERT 0x8u

// the encoding that a print reads, and the class that reads it
typedef struct
{
    const TablesSet *set;
    const TablesClass *class_;
    unsigned long long low;
    unsigned long long high;
} TablesPrinting;

// One operand of a FORMAT, `Register("RZ")*:Rb`: its list, the text inside its parentheses and its name. `end` is the
// place past it in the FORMAT
typedef struct
{
    char list[TABLES_LIST_NAME];
    char inside[TABLES_NAME];
    char operand[TABLES_NAME];
    const char *end;
} TablesSpec;

static const char *tables_print_spaces(const char *at)
{
    return at + EMBED_CALL(cellul.span, CatenaFinitaCfg, .src = at, .cap = PLATFORM_TEXT_TO_TERMINATOR, .other = " \t");
}

// The operand of the FORMAT at `at` into `spec`. The return is 1. It is 0 where `at` holds no list and name joined by a
// colon, or a part of them passes its room
static int tables_spec_read(const char *at, TablesSpec *spec)
{
    spec->list[0] = '\0';
    spec->inside[0] = '\0';
    spec->operand[0] = '\0';
    spec->end = at;
    const embed_word list = EMBED_CALL(cellul.span, CatenaFinitaCfg, .src = at, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                                       .other = TABLES_PRINT_NAME);
    if ((list == 0u) || (list >= TABLES_LIST_NAME))
    {
        return 0;
    }
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = spec->list, .src = at, .bytes = list);
    spec->list[list] = '\0';
    const char *after = at + list;
    if (*after == '(')
    {
        const char *const close =
            EMBED_CALL(cellul.chr, CatenaFinitaCfg, .src = after, .cap = PLATFORM_TEXT_TO_TERMINATOR, .byte = ')');
        // the parenthesis that closes lies past the one that opens
        const embed_word inside = (close != EMBED_NULL) ? (embed_word)(close - (after + 1)) : TABLES_NAME;
        if (inside >= TABLES_NAME)
        {
            return 0;
        }
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = spec->inside, .src = after + 1, .bytes = inside);
        spec->inside[inside] = '\0';
        after = close + 1;
    }
    after += (*after == '*') ? 1 : 0;
    if (*after != ':')
    {
        return 0;
    }
    after += 1;
    const embed_word operand = EMBED_CALL(cellul.span, CatenaFinitaCfg, .src = after,
                                          .cap = PLATFORM_TEXT_TO_TERMINATOR, .other = TABLES_PRINT_DOTTED);
    if ((operand == 0u) || (operand >= TABLES_NAME))
    {
        return 0;
    }
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = spec->operand, .src = after, .bytes = operand);
    spec->operand[operand] = '\0';
    spec->end = after + operand;
    return 1;
}

// The default of `spec` through `value`. It is the text after the slash, `(24/0)`, a quoted name, `("PT")`, or a bare
// name, `(PT)`. A name is a choice of the list of the operand. 1, or 0 where the parentheses give a width alone, or
// nothing
static int tables_spec_default(const TablesPrinting *printing, const TablesSpec *spec, unsigned long long *value)
{
    const char *text = spec->inside;
    const char *const slash =
        EMBED_CALL(cellul.chr, CatenaFinitaCfg, .src = text, .cap = PLATFORM_TEXT_TO_TERMINATOR, .byte = '/');
    // Explicit cast reads the byte as its code point
    if (slash != EMBED_NULL)
    {
        text = slash + 1;
    }
    else if ((text[0] != '"') && !EMBED_CALL(ascii.in, AsciiCfg, .type = MMGR_ASCII_ALPHA, .byte = (embed_u8)text[0]))
    {
        return 0;
    }
    // Explicit cast reads the byte as its code point
    if (EMBED_CALL(ascii.in, AsciiCfg, .type = MMGR_ASCII_NUM, .byte = (embed_u8)text[0]))
    {
        *value = EMBED_CALL(cellul.to_ulong_in, TransfiguroCfg, .src = text, .end = EMBED_NULL, .base = 0);
        return 1;
    }
    const char *const name = text + ((text[0] == '"') ? 1 : 0);
    const embed_word length =
        EMBED_CALL(cellul.span_not, CatenaFinitaCfg, .src = name, .cap = PLATFORM_TEXT_TO_TERMINATOR, .other = "\"*");
    return (length != 0u) && tables_choice_valued(printing->set, spec->list, name, length, value);
}

// the width in bits that the parentheses of `spec` give, `SImm(24/0)`, or 0 where they give none
static unsigned int tables_spec_width(const TablesSpec *spec)
{
    // Explicit cast reads the byte as its code point
    if (!EMBED_CALL(ascii.in, AsciiCfg, .type = MMGR_ASCII_NUM, .byte = (embed_u8)spec->inside[0]))
    {
        return 0u;
    }
    // a width is a small number, which an unsigned int holds
    return (unsigned int)EMBED_CALL(cellul.to_ulong_in, TransfiguroCfg, .src = spec->inside, .end = EMBED_NULL,
                                    .base = 10);
}

// `value` of the operand `spec` put on `line`. A list with choices puts the name of the value, or `???` and the value
// where the list names none. A signed immediate with its sign bit on puts `-0x` and its magnitude. Any other
// value puts `0x` and the value
static void tables_value_put(VerbaLinea *line, const TablesPrinting *printing, const TablesSpec *spec,
                             unsigned long long value)
{
    const TablesChoice *first = EMBED_NULL;
    if (tables_choices_of(printing->set, spec->list, &first) != 0u)
    {
        const char *const name = tables_choice_name(printing->set, spec->list, value);
        if (name != EMBED_NULL)
        {
            mmgr_line_put(line, name);
        }
        else
        {
            mmgr_line_put(line, "???");
            mmgr_line_decimal(line, value, 1u);
        }
        return;
    }
    const unsigned int width = tables_spec_width(spec);
    const int sign = (EMBED_CALL(cellul.starts, CatenaFinitaCfg, .src = spec->list, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                                 .other = "SImm", .ci = EMBED_FALSE)) ||
                     (EMBED_CALL(cellul.starts, CatenaFinitaCfg, .src = spec->list, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                                 .other = "RSImm", .ci = EMBED_FALSE));
    if (sign && (width != 0u) && (width < 64u) && (((value >> (width - 1u)) & 1ULL) != 0ULL))
    {
        const unsigned long long width_mask = (1ULL << width) - 1ULL;
        mmgr_line_put(line, "-0x");
        mmgr_line_hex(line, (~value + 1ULL) & width_mask, 1u);
        return;
    }
    mmgr_line_put(line, "0x");
    mmgr_line_hex(line, value, 1u);
}

// the value of the modifier `modifier` of the operand `operand`, `Ra@negate`, or 0 where no field gives it
static unsigned long long tables_modifier_read(const TablesPrinting *printing, const char *operand,
                                               const char *modifier)
{
    char name[TABLES_NAME + 16u];
    VerbaLinea named = mmgr_line_over(name, EMBED_SIZEOF(name));
    mmgr_line_put(&named, operand);
    mmgr_line_put(&named, modifier);
    (void)mmgr_line_finish(&named);
    unsigned long long value = 0ULL;
    return tables_operand_read(printing->set, printing->class_, name, printing->low, printing->high, &value) ? value
                                                                                                             : 0ULL;
}

// The operand `spec`, with the marks `marks` before it, put on `line`. The marks that its fields set go around its
// value: `-`, `!`, `~`, and `|` on each side. The return is 1, or 0 where the call puts nothing. That is where the
// operand has a default, holds it, and its fields set no mark
static int tables_operand_put(VerbaLinea *line, const TablesPrinting *printing, const TablesSpec *spec,
                              unsigned int marks)
{
    unsigned long long standing = 0ULL;
    const int defaulted = tables_spec_default(printing, spec, &standing);
    unsigned long long value = 0ULL;
    if (!tables_operand_read(printing->set, printing->class_, spec->operand, printing->low, printing->high, &value))
    {
        value = defaulted ? standing : 0ULL;
    }
    const int negate =
        ((marks & TABLES_MARK_NEGATE) != 0u) && (tables_modifier_read(printing, spec->operand, "@negate") != 0ULL);
    const int absolute =
        ((marks & TABLES_MARK_ABSOLUTE) != 0u) && (tables_modifier_read(printing, spec->operand, "@absolute") != 0ULL);
    const int not_set =
        ((marks & TABLES_MARK_NOT) != 0u) && (tables_modifier_read(printing, spec->operand, "@not") != 0ULL);
    const int invert =
        ((marks & TABLES_MARK_INVERT) != 0u) && (tables_modifier_read(printing, spec->operand, "@invert") != 0ULL);
    if (defaulted && (value == standing) && !negate && !absolute && !not_set && !invert)
    {
        return 0;
    }
    if (negate)
    {
        mmgr_line_ch(line, '-');
    }
    if (not_set)
    {
        mmgr_line_ch(line, '!');
    }
    if (invert)
    {
        mmgr_line_ch(line, '~');
    }
    if (absolute)
    {
        mmgr_line_ch(line, '|');
    }
    tables_value_put(line, printing, spec, value);
    if (absolute)
    {
        mmgr_line_ch(line, '|');
    }
    return 1;
}

// The name of the slash operand `spec` in the encoding, as tables_class_qualified names it, or EMBED_NULL
static const char *tables_slash_named(const TablesPrinting *printing, const TablesSpec *spec)
{
    TablesQualifier qualifier;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &qualifier, .bytes = EMBED_SIZEOF(qualifier), .val = 0);
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = qualifier.list, .src = spec->list, .bytes = EMBED_SIZEOF(qualifier.list));
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = qualifier.operand, .src = spec->operand,
               .bytes = EMBED_SIZEOF(qualifier.operand));
    // the default of a slash operand is the quoted name in its parentheses, without its quotes
    const char *const name = spec->inside + ((spec->inside[0] == '"') ? 1 : 0);
    const embed_word length =
        EMBED_CALL(cellul.span_not, CatenaFinitaCfg, .src = name, .cap = PLATFORM_TEXT_TO_TERMINATOR, .other = "\"");
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = qualifier.standing, .src = name,
               .bytes = (length < EMBED_SIZEOF(qualifier.standing)) ? length : 0u);
    return tables_qualifier_named(printing->set, printing->class_, &qualifier, printing->low, printing->high);
}

// The marks of a FORMAT bracket that holds marks alone, `[-]`, `[||]`, `[!]` or `[~]`, the `length` bytes at `text`.
// 0 where the bracket holds anything else
static unsigned int tables_marks_of(const char *text, embed_word length)
{
    if (EMBED_CALL(cellul.span, CatenaFinitaCfg, .src = text, .cap = length, .other = "-|!~") != length)
    {
        return 0u;
    }
    return ((EMBED_CALL(cellul.chr, CatenaFinitaCfg, .src = text, .cap = length, .byte = '-') != EMBED_NULL)
                ? TABLES_MARK_NEGATE
                : 0u) |
           ((EMBED_CALL(cellul.chr, CatenaFinitaCfg, .src = text, .cap = length, .byte = '|') != EMBED_NULL)
                ? TABLES_MARK_ABSOLUTE
                : 0u) |
           ((EMBED_CALL(cellul.chr, CatenaFinitaCfg, .src = text, .cap = length, .byte = '!') != EMBED_NULL)
                ? TABLES_MARK_NOT
                : 0u) |
           ((EMBED_CALL(cellul.chr, CatenaFinitaCfg, .src = text, .cap = length, .byte = '~') != EMBED_NULL)
                ? TABLES_MARK_INVERT
                : 0u);
}

// The operands of one bracket of the FORMAT, the text from `at` to `end`, joined by `+` and put on `line`. An operand
// at its default stays out. Where every one does, the first stands alone. A slash operand puts its choice after the
// operand before it, `R2.64`
static void tables_bracket_put(VerbaLinea *line, const TablesPrinting *printing, const char *at, const char *end)
{
    char joined[TABLES_PRINT_PART];
    char first[TABLES_PRINT_PART];
    VerbaLinea joined_line = mmgr_line_over(joined, EMBED_SIZEOF(joined));
    VerbaLinea first_line = mmgr_line_over(first, EMBED_SIZEOF(first));
    int any = 0;
    int items = 0;
    int last_put = 0;
    unsigned int marks = 0u;
    while (at < end)
    {
        at = tables_print_spaces(at);
        if ((at >= end) || (*at == '+'))
        {
            at += (at < end) ? 1 : 0;
            continue;
        }
        if (*at == '[')
        {
            const char *const close =
                EMBED_CALL(cellul.chr, CatenaFinitaCfg, .src = at, .cap = PLATFORM_TEXT_TO_TERMINATOR, .byte = ']');
            // the bracket that closes lies past the one that opens
            marks |= (close != EMBED_NULL) ? tables_marks_of(at + 1, (embed_word)(close - (at + 1))) : 0u;
            at = (close != EMBED_NULL) ? (close + 1) : end;
            continue;
        }
        TablesSpec spec;
        const int slash = (*at == '/');
        if (!tables_spec_read(at + (slash ? 1 : 0), &spec))
        {
            at += 1 + EMBED_CALL(cellul.span_not, CatenaFinitaCfg, .src = at + 1, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                                 .other = " +[/");
            continue;
        }
        at = spec.end;
        if (slash)
        {
            const char *const name = tables_slash_named(printing, &spec);
            if ((name != EMBED_NULL) && last_put)
            {
                mmgr_line_ch(&joined_line, '.');
                mmgr_line_put(&joined_line, name);
            }
            if ((name != EMBED_NULL) && (items == 1))
            {
                mmgr_line_ch(&first_line, '.');
                mmgr_line_put(&first_line, name);
            }
            continue;
        }
        char item[TABLES_PRINT_PART];
        VerbaLinea item_line = mmgr_line_over(item, EMBED_SIZEOF(item));
        const int put = tables_operand_put(&item_line, printing, &spec, marks);
        marks = 0u;
        (void)mmgr_line_finish(&item_line);
        if (items == 0)
        {
            if (!put)
            {
                // the first operand at its default, put as it stands
                unsigned long long value = 0ULL;
                if (!tables_operand_read(printing->set, printing->class_, spec.operand, printing->low, printing->high,
                                         &value))
                {
                    (void)tables_spec_default(printing, &spec, &value);
                }
                tables_value_put(&first_line, printing, &spec, value);
            }
            else
            {
                mmgr_line_put(&first_line, item);
            }
        }
        items += 1;
        last_put = put;
        if (put)
        {
            if (any)
            {
                mmgr_line_ch(&joined_line, '+');
            }
            mmgr_line_put(&joined_line, item);
            any = 1;
        }
    }
    (void)mmgr_line_finish(&joined_line);
    (void)mmgr_line_finish(&first_line);
    mmgr_line_put(line, any ? joined : first);
}

// The operand of the FORMAT at `spec` that brackets follow, `C:Sb[UImm(5/0*):Sb_bank]* [SImm(17)*:Sb_addr]`, put on
// `line`. Its list put in lower case opens it, `c`, and each bracket follows. A memory descriptor, `DESC`, puts its
// first bracket and its name where `described` is 1. Else it puts its last bracket alone. The return is the place
// past the last bracket
static const char *tables_bracketed_put(VerbaLinea *line, const TablesPrinting *printing, const TablesSpec *spec,
                                        int described)
{
    const int descriptor = EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = spec->list, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                                      .other = "DESC", .ci = EMBED_FALSE);
    if (!descriptor || described)
    {
        const embed_word length = EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = spec->list, .cap = TABLES_LIST_NAME);
        // each byte of the list is a step of the fold to lower case
        for (embed_word at = 0u; at < length; at += 1u)
        {
            // Explicit cast reads the byte as its code point, and the fold gives a byte back
            mmgr_line_ch(line, (char)EMBED_CALL(ascii.lower, AsciiCfg, .byte = (embed_u8)spec->list[at]));
        }
    }
    // The vendor puts a space between the brackets where a slash operand follows them, `c[0x0] [0x0]`
    const char *past = spec->end;
    for (;;)
    {
        past = tables_print_spaces(past);
        past += (*past == '*') ? 1 : 0;
        past = tables_print_spaces(past);
        const char *const close = (*past == '[') ? EMBED_CALL(cellul.chr, CatenaFinitaCfg, .src = past,
                                                              .cap = PLATFORM_TEXT_TO_TERMINATOR, .byte = ']')
                                                 : EMBED_NULL;
        if (close == EMBED_NULL)
        {
            break;
        }
        past = close + 1;
    }
    const int spaced = (*tables_print_spaces(past) == '/');
    const char *at = spec->end;
    int bracket = 0;
    int shown = 0;
    for (;;)
    {
        at = tables_print_spaces(at);
        at += (*at == '*') ? 1 : 0;
        at = tables_print_spaces(at);
        if (*at != '[')
        {
            return at;
        }
        const char *const close =
            EMBED_CALL(cellul.chr, CatenaFinitaCfg, .src = at, .cap = PLATFORM_TEXT_TO_TERMINATOR, .byte = ']');
        if (close == EMBED_NULL)
        {
            return at + 1;
        }
        if (!descriptor || described || (bracket != 0))
        {
            if (spaced && shown)
            {
                mmgr_line_ch(line, ' ');
            }
            mmgr_line_ch(line, '[');
            tables_bracket_put(line, printing, at + 1, close);
            mmgr_line_ch(line, ']');
            shown = 1;
        }
        bracket += 1;
        at = close + 1;
    }
}

// The operation of the class of `printing` put on `line`: the mnemonic of the class, `UIADD3.64`, or the head of its
// SIDL name before its first `_`. The head goes where the SIDL name does not start with the mnemonic's word before its
// first `.`. Then its qualifiers
static void tables_operation_put(VerbaLinea *line, const TablesPrinting *printing)
{
    const TablesClass *const class_ = printing->class_;
    const embed_word word = EMBED_CALL(cellul.span_not, CatenaFinitaCfg, .src = class_->mnemonic,
                                       .cap = PLATFORM_TEXT_TO_TERMINATOR, .other = ".");
    const embed_word sidl = EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = class_->sidl, .cap = TABLES_NAME);
    if ((sidl != 0u) && ((sidl < word) || (EMBED_CALL(memor.cmp, MemoriaCfg, .src = class_->sidl,
                                                      .other = class_->mnemonic, .bytes = word) != 0)))
    {
        (void)mmgr_line_put_n(line, class_->sidl,
                              EMBED_CALL(cellul.span_not, CatenaFinitaCfg, .src = class_->sidl,
                                         .cap = PLATFORM_TEXT_TO_TERMINATOR, .other = "_"));
    }
    else
    {
        mmgr_line_put(line, class_->mnemonic);
    }
    char qualified[TABLES_PRINT_PART];
    (void)tables_class_qualified(printing->set, class_, printing->low, printing->high, qualified,
                                 EMBED_SIZEOF(qualified));
    mmgr_line_put(line, qualified);
}

// The guard of the FORMAT, `@[!]Predicate(PT):Pg` at `at`, put on `line` with a space after it. The guard stays out
// where it holds its default and no `!`. The return is the place past it
static const char *tables_guard_put(VerbaLinea *line, const TablesPrinting *printing, const char *at)
{
    at = tables_print_spaces(at);
    if (*at != '@')
    {
        return at;
    }
    at += 1;
    unsigned int marks = 0u;
    if (*at == '[')
    {
        const char *const close =
            EMBED_CALL(cellul.chr, CatenaFinitaCfg, .src = at, .cap = PLATFORM_TEXT_TO_TERMINATOR, .byte = ']');
        if (close == EMBED_NULL)
        {
            return at;
        }
        // the bracket that closes lies past the one that opens
        marks = tables_marks_of(at + 1, (embed_word)(close - (at + 1)));
        at = close + 1;
    }
    TablesSpec spec;
    if (!tables_spec_read(at, &spec))
    {
        return at;
    }
    char guard[TABLES_PRINT_PART];
    VerbaLinea guard_line = mmgr_line_over(guard, EMBED_SIZEOF(guard));
    if (tables_operand_put(&guard_line, printing, &spec, marks))
    {
        (void)mmgr_line_finish(&guard_line);
        mmgr_line_ch(line, '@');
        mmgr_line_put(line, guard);
        mmgr_line_ch(line, ' ');
    }
    return spec.end;
}

// The operand that the walk of the FORMAT builds, between two of its `','`: its text, and whether an operand of it
// puts text. One operand can hold several, `R6 -0x3ffc`, with a space between them
typedef struct
{
    char text[TABLES_PRINT_PART];
    VerbaLinea line;
    int shown;
} TablesPart;

static void tables_part_begun(TablesPart *part)
{
    part->line = mmgr_line_over(part->text, EMBED_SIZEOF(part->text));
    part->shown = 0;
}

// a space on the line of `part` where an operand of it put text before the next one
static void tables_part_spaced(TablesPart *part)
{
    if (part->shown)
    {
        mmgr_line_ch(&part->line, ' ');
    }
}

// The operand of `part` put on `line` after the operands before it, `printed` of them, and the part begun again. The
// first goes after a space, and each after it after `, `. An operand that holds its default puts nothing
static void tables_part_put(VerbaLinea *line, TablesPart *part, unsigned int *printed)
{
    (void)mmgr_line_finish(&part->line);
    if (part->shown && (part->text[0] != '\0'))
    {
        mmgr_line_put(line, (*printed == 0u) ? " " : ", ");
        mmgr_line_put(line, part->text);
        *printed += 1u;
    }
    tables_part_begun(part);
}

// The FORMAT of the class of `printing` walked from its operation, its operands put on `line`
static void tables_operands_put(VerbaLinea *line, const TablesPrinting *printing, const char *at)
{
    TablesPart part;
    tables_part_begun(&part);
    unsigned int printed = 0u;
    unsigned int operands = 0u;
    unsigned int marks = 0u;
    int described = 0;
    // whether the last operand put text, which a slash operand after it qualifies, `R2.64`
    int last_shown = 0;
    for (;;)
    {
        at = tables_print_spaces(at);
        if ((*at == '\0') || (*at == ';'))
        {
            break;
        }
        if ((*at == '{') || (*at == '}'))
        {
            at += 1;
            continue;
        }
        if (*at == '\'')
        {
            const char *const close = EMBED_CALL(cellul.chr, CatenaFinitaCfg, .src = at + 1,
                                                 .cap = PLATFORM_TEXT_TO_TERMINATOR, .byte = '\'');
            if ((close != EMBED_NULL) && (close == (at + 2)) && (at[1] == ','))
            {
                tables_part_put(line, &part, &printed);
                last_shown = 0;
            }
            // A quote that does not close moves `at` to the end of the text. Thus the next step ends the walk
            at = (close != EMBED_NULL)
                     ? (close + 1)
                     : (at + EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = at, .cap = PLATFORM_TEXT_TO_TERMINATOR));
            continue;
        }
        if (*at == '[')
        {
            const char *const close =
                EMBED_CALL(cellul.chr, CatenaFinitaCfg, .src = at, .cap = PLATFORM_TEXT_TO_TERMINATOR, .byte = ']');
            if (close == EMBED_NULL)
            {
                // a bracket that does not close moves `at` to the end of the text, and the next step ends the walk
                at += EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = at, .cap = PLATFORM_TEXT_TO_TERMINATOR);
                continue;
            }
            // the bracket that closes lies past the one that opens
            const unsigned int marked = tables_marks_of(at + 1, (embed_word)(close - (at + 1)));
            if (marked != 0u)
            {
                marks |= marked;
                at = close + 1;
                continue;
            }
            // a bracket of memory, `[ NonZeroRegister:Ra + SImm(24/0)*:Ra_offset ]`
            tables_part_spaced(&part);
            mmgr_line_ch(&part.line, '[');
            tables_bracket_put(&part.line, printing, at + 1, close);
            mmgr_line_ch(&part.line, ']');
            part.shown = 1;
            last_shown = 1;
            operands += 1u;
            at = close + 1;
            continue;
        }
        const int slash = (*at == '/');
        TablesSpec spec;
        if (!tables_spec_read(at + (slash ? 1 : 0), &spec))
        {
            at += 1 + EMBED_CALL(cellul.span_not, CatenaFinitaCfg, .src = at + 1, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                                 .other = " '[{}/;");
            continue;
        }
        at = spec.end;
        if (slash)
        {
            // The slash operands before the first operand are the qualifiers of the operation. EXP_DESC is an
            // exception: it says whether the memory descriptor that follows shows
            if (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = spec.list, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                           .other = "EXP_DESC", .ci = EMBED_FALSE))
            {
                described = (tables_slash_named(printing, &spec) != EMBED_NULL);
                continue;
            }
            const char *const name = (operands != 0u) ? tables_slash_named(printing, &spec) : EMBED_NULL;
            if ((name != EMBED_NULL) && last_shown)
            {
                mmgr_line_ch(&part.line, '.');
                mmgr_line_put(&part.line, name);
            }
            continue;
        }
        operands += 1u;
        if (*tables_print_spaces(at) == '[')
        {
            tables_part_spaced(&part);
            at = tables_bracketed_put(&part.line, printing, &spec, described);
            part.shown = 1;
            last_shown = 1;
            continue;
        }
        char item[TABLES_PRINT_PART];
        VerbaLinea item_line = mmgr_line_over(item, EMBED_SIZEOF(item));
        last_shown = tables_operand_put(&item_line, printing, &spec, marks);
        marks = 0u;
        (void)mmgr_line_finish(&item_line);
        if (last_shown)
        {
            tables_part_spaced(&part);
            mmgr_line_put(&part.line, item);
            part.shown = 1;
        }
    }
    tables_part_put(line, &part, &printed);
}

TablesPrinted tables_encoding_printed(const TablesSet *set, unsigned long long low, unsigned long long high, char *text,
                                      embed_word room)
{
    text[0] = '\0';
    TablesJudgment judgment;
    tables_encoding_judged(set, low, high, TABLES_PRINT_RULES, &judgment);
    if ((judgment.class_ == EMBED_NULL) || ((judgment.broken & TABLES_PRINT_RULES) != 0u))
    {
        return TABLES_PRINTED_ILLEGAL;
    }
    if (tables_class_masked(set, judgment.class_, low, high))
    {
        return TABLES_PRINTED_SILENT;
    }
    const TablesPrinting printing = {set, judgment.class_, low, high};
    VerbaLinea line = mmgr_line_over(text, room);
    const char *at = tables_print_spaces(judgment.class_->format);
    if (EMBED_CALL(cellul.starts, CatenaFinitaCfg, .src = at, .cap = PLATFORM_TEXT_TO_TERMINATOR, .other = "PREDICATE",
                   .ci = EMBED_FALSE))
    {
        at = tables_guard_put(&line, &printing, at + 9);
    }
    at = tables_print_spaces(at);
    if (EMBED_CALL(cellul.starts, CatenaFinitaCfg, .src = at, .cap = PLATFORM_TEXT_TO_TERMINATOR, .other = "Opcode",
                   .ci = EMBED_FALSE))
    {
        at += 6;
    }
    tables_operation_put(&line, &printing);
    tables_operands_put(&line, &printing, at);
    // a line is never empty, as it holds its operation. Thus a finish of 0 is a line past its room
    return (mmgr_line_finish(&line) != 0u) ? TABLES_PRINTED_TEXT : TABLES_PRINTED_PAST;
}

// the next word of the walk `state`, the splitmix64 step
static unsigned long long tables_mixed(unsigned long long *state)
{
    *state += 0x9e3779b97f4a7c15ULL;
    unsigned long long mixed = *state;
    mixed = (mixed ^ (mixed >> 30u)) * 0xbf58476d1ce4e5b9ULL;
    mixed = (mixed ^ (mixed >> 27u)) * 0x94d049bb133111ebULL;
    return mixed ^ (mixed >> 31u);
}

// the list that the FORMAT of `class_` names for the operand `operand`, or EMBED_NULL
static const char *tables_known_list(const TablesClass *class_, const char *operand)
{
    for (unsigned int each = 0u; each < class_->format_operands; each += 1u)
    {
        if (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = class_->format_operand[each].operand,
                       .cap = PLATFORM_TEXT_TO_TERMINATOR, .other = operand, .ci = EMBED_FALSE))
        {
            return class_->format_operand[each].list;
        }
    }
    for (unsigned int each = 0u; each < class_->qualifiers; each += 1u)
    {
        if (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = class_->qualifier[each].operand,
                       .cap = PLATFORM_TEXT_TO_TERMINATOR, .other = operand, .ci = EMBED_FALSE))
        {
            return class_->qualifier[each].list;
        }
    }
    return EMBED_NULL;
}

// The value of a field of an operand for the known-answer check, `width` bits, from the walk `state`. A quarter of
// the values are 0 and a quarter are every bit set: RZ, PT and the widest immediate. Of the rest, half are a choice of
// the list of the operand where the list has choices
static unsigned long long tables_known_value(const TablesSet *set, const TablesClass *class_, const char *operand,
                                             unsigned int width, unsigned long long *state)
{
    const unsigned long long width_mask = (width >= 64u) ? ~0ULL : ((1ULL << width) - 1ULL);
    const unsigned long long draw = tables_mixed(state);
    if ((draw & 3ULL) == 0ULL)
    {
        return 0ULL;
    }
    if ((draw & 3ULL) == 1ULL)
    {
        return width_mask;
    }
    const char *const list = tables_known_list(class_, operand);
    const TablesChoice *first = EMBED_NULL;
    const unsigned int choices = (list != EMBED_NULL) ? tables_choices_of(set, list, &first) : 0u;
    if ((choices != 0u) && (((draw >> 2u) & 1ULL) != 0ULL))
    {
        // a count of choices is small, which the remainder keeps
        return first[(unsigned int)(tables_mixed(state) % choices)].value & width_mask;
    }
    return tables_mixed(state) & width_mask;
}

int tables_known_answer_encoded(const TablesSet *set, unsigned int place, unsigned int variant, unsigned long long *low,
                                unsigned long long *high)
{
    if ((place >= set->count) || (tables_field_named(&set->class_[place], "opcode") == EMBED_NULL))
    {
        return 0;
    }
    const TablesClass *const class_ = &set->class_[place];
    unsigned long long state = (((unsigned long long)place) << 32u) ^ (unsigned long long)variant;
    unsigned long long built_low = 0ULL;
    unsigned long long built_high = 0ULL;
    for (unsigned int at = 0u; at < class_->fields; at += 1u)
    {
        const TablesField *const field = &class_->field[at];
        const char *const operand = field->operand;
        unsigned long long value = 0ULL;
        // Explicit cast reads the byte as its code point
        if (EMBED_CALL(ascii.in, AsciiCfg, .type = MMGR_ASCII_NUM, .byte = (embed_u8)operand[0]))
        {
            value = EMBED_CALL(cellul.to_ulong_in, TransfiguroCfg, .src = operand, .end = EMBED_NULL, .base = 0);
        }
        else if (field->fixed)
        {
            // a field fixed at an operand takes its value in the second walk
            value = field->value;
        }
        else if (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = operand, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                            .other = "Opcode", .ci = EMBED_FALSE))
        {
            value = class_->opcode;
        }
        else if (EMBED_CALL(cellul.starts, CatenaFinitaCfg, .src = operand, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                            .other = "TABLES_", .ci = EMBED_FALSE))
        {
            const TablesRow *row = EMBED_NULL;
            const unsigned int rows = tables_rows_of(set, operand,
                                                     EMBED_CALL(cellul.span_not, CatenaFinitaCfg, .src = operand,
                                                                .cap = PLATFORM_TEXT_TO_TERMINATOR, .other = "("),
                                                     &row);
            // a count of rows is small, which the remainder keeps
            value = (rows != 0u) ? row[(unsigned int)(tables_mixed(&state) % rows)].result : 0ULL;
        }
        else
        {
            value = tables_known_value(set, class_, operand, field->width, &state);
        }
        const unsigned long long width_mask = (field->width >= 64u) ? ~0ULL : ((1ULL << field->width) - 1ULL);
        tables_field_write(field, &built_low, &built_high, value & width_mask);
    }
    // each field fixed at an operand, `*Ra`, takes the value of the field of that operand
    for (unsigned int at = 0u; at < class_->fields; at += 1u)
    {
        const TablesField *const field = &class_->field[at];
        const char *const starred = tables_print_spaces(field->operand + 1);
        // Explicit cast reads the byte as its code point
        if (!field->fixed || EMBED_CALL(ascii.in, AsciiCfg, .type = MMGR_ASCII_NUM, .byte = (embed_u8)starred[0]))
        {
            continue;
        }
        unsigned long long value = 0ULL;
        if (tables_operand_read(set, class_, starred, built_low, built_high, &value))
        {
            const unsigned long long width_mask = (field->width >= 64u) ? ~0ULL : ((1ULL << field->width) - 1ULL);
            tables_field_write(field, &built_low, &built_high, value & width_mask);
        }
    }
    TablesJudgment judgment;
    tables_encoding_judged(set, built_low, built_high, TABLES_PRINT_RULES, &judgment);
    *low = built_low;
    *high = built_high;
    return ((judgment.class_ == EMBED_NULL) || ((judgment.broken & TABLES_PRINT_RULES) != 0u)) ? 2 : 1;
}
