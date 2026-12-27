// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
#include "cfg_json.h"
#include "../../platform/platform.h"
#include "ascii_persona_bitorum/ascii_persona_bitorum.h"
#include "cellularum_laboro/cellularum_laboro.h"
#include "embed_types.h"
#include "memoria_operor/memoria_operor.h"

// no token: where no object and no array is open
#define CFG_JSON_NO_TOKEN 0xffffffffu

// The walk of a text. `open_last` is the token of the last object or array that is open, CFG_JSON_NO_TOKEN for none.
// The `next` of an open token is the token that was open before it, and the close sets it to the token after. Thus the
// tokens keep the open ones, and the walk needs no table for them. `depth` is their count, and `depth_most` its bound
typedef struct
{
    const char *text;
    embed_word length;
    embed_word at;
    CfgJsonToken *tokens;
    unsigned int capacity;
    unsigned int count;
    const char *reason;
    int fractions;
    unsigned int open_last;
    unsigned int depth;
    unsigned int depth_most;
    int expect_key;
    int done;
    // 1 after a comma or the colon of a name, where a value or a name must come before a close
    int awaits;
} CfgJsonWalk;

static void cfg_json_space(CfgJsonWalk *walk)
{
    while ((walk->at < walk->length) && ((walk->text[walk->at] == ' ') || (walk->text[walk->at] == '\t') ||
                                         (walk->text[walk->at] == '\n') || (walk->text[walk->at] == '\r')))
    {
        walk->at += 1u;
    }
}

static unsigned int cfg_json_token(CfgJsonWalk *walk, CfgJsonType type, embed_word start, embed_word end)
{
    if ((walk->count == walk->capacity) || (walk->tokens == EMBED_NULL))
    {
        walk->reason = "more tokens than the reader supports";
        return 0u;
    }
    const unsigned int at = walk->count;
    walk->tokens[at].type = type;
    walk->tokens[at].start = start;
    walk->tokens[at].end = end;
    walk->tokens[at].count = 0u;
    walk->tokens[at].next = at + 1u;
    walk->count += 1u;
    return at + 1u;
}

static int cfg_json_literal(CfgJsonWalk *walk, const char *defined, CfgJsonType type)
{
    const embed_word size = EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = defined, .cap = PLATFORM_TEXT_TO_TERMINATOR);
    const int matches =
        ((walk->length - walk->at) >= size) &&
        (EMBED_CALL(memor.cmp, MemoriaCfg, .src = &walk->text[walk->at], .other = defined, .bytes = size) == 0);
    walk->reason = matches ? walk->reason : "a value the scheme does not know";
    const unsigned int made = matches ? cfg_json_token(walk, type, walk->at, walk->at + size) : 0u;
    walk->at += matches ? size : 0u;
    return made != 0u;
}

static int cfg_json_quoted(CfgJsonWalk *walk)
{
    walk->at += 1u;
    const embed_word start = walk->at;
    while ((walk->at < walk->length) && (walk->text[walk->at] != '"'))
    {
        const unsigned char byte = (unsigned char)walk->text[walk->at];
        if (byte < 0x20u)
        {
            walk->reason = "a control character inside a string";
            return 0;
        }
        walk->at += (byte == '\\') ? 2u : 1u;
    }
    if (walk->at >= walk->length)
    {
        walk->reason = "a string that never closes";
        return 0;
    }
    const unsigned int made = cfg_json_token(walk, CFG_JSON_STRING, start, walk->at);
    walk->at += 1u;
    return made != 0u;
}

// the digits at the walk's place passed over: how many
static embed_word cfg_json_digits(CfgJsonWalk *walk)
{
    const embed_word digits = (walk->at < walk->length)
                                  ? EMBED_CALL(cellul.span, CatenaFinitaCfg, .src = &walk->text[walk->at],
                                               .cap = walk->length - walk->at, .other = "0123456789")
                                  : 0u;
    walk->at += digits;
    return digits;
}

// a number as RFC 8259 writes one (section 6): a minus, then 0 or digits that do not open with 0. Where the read takes
// fractions, a fraction and an exponent can come after them, each of one digit or more. Else the number is an
// integer alone
static int cfg_json_number(CfgJsonWalk *walk)
{
    const embed_word start = walk->at;
    walk->at += (walk->text[walk->at] == '-') ? 1u : 0u;
    const embed_word integer = walk->at;
    const embed_word digits = cfg_json_digits(walk);
    if (digits == 0u)
    {
        walk->reason = "a number with no digits";
        return 0;
    }
    if ((walk->fractions != 0) && (digits > 1u) && (walk->text[integer] == '0'))
    {
        walk->reason = "a number whose digits open with 0";
        return 0;
    }
    const int fraction = (walk->at < walk->length) && (walk->text[walk->at] == '.');
    if (fraction && (walk->fractions != 0))
    {
        walk->at += 1u;
        if (cfg_json_digits(walk) == 0u)
        {
            walk->reason = "a fraction with no digits";
            return 0;
        }
    }
    const int exponent = (walk->at < walk->length) && ((walk->text[walk->at] == 'e') || (walk->text[walk->at] == 'E'));
    if (exponent && (walk->fractions != 0))
    {
        walk->at += 1u;
        walk->at +=
            ((walk->at < walk->length) && ((walk->text[walk->at] == '+') || (walk->text[walk->at] == '-'))) ? 1u : 0u;
        if (cfg_json_digits(walk) == 0u)
        {
            walk->reason = "an exponent with no digits";
            return 0;
        }
    }
    if ((walk->fractions == 0) && (fraction || exponent))
    {
        walk->reason = "a number that is not an integer; a .cfg takes integers only";
        return 0;
    }
    return cfg_json_token(walk, CFG_JSON_NUMBER, start, walk->at) != 0u;
}

// the walk past a value or a close. The walk ends where nothing stays open. Else it goes past a comma, with a key next
// inside an object, or it stops before a close. Anything else is a value with no comma or close after it
static void cfg_json_after(CfgJsonWalk *walk)
{
    walk->done = (walk->open_last == CFG_JSON_NO_TOKEN);
    cfg_json_space(walk);
    if (walk->done || (walk->at >= walk->length))
    {
        return;
    }
    if (walk->text[walk->at] == ',')
    {
        walk->at += 1u;
        walk->awaits = 1;
        walk->expect_key = (walk->tokens[walk->open_last].type == CFG_JSON_OBJECT);
    }
    else if ((walk->text[walk->at] != '}') && (walk->text[walk->at] != ']'))
    {
        walk->reason = "a value with no comma or close after it";
    }
}

// The last object or array that is open closed at the walk's place, with the walk past it. The one before it is then
// the last that is open. The close sets the end of the token and the token after it
static void cfg_json_closed(CfgJsonWalk *walk)
{
    const unsigned int closed = walk->open_last;
    walk->open_last = walk->tokens[closed].next;
    walk->depth -= 1u;
    walk->tokens[closed].end = walk->at + 1u;
    walk->tokens[closed].next = walk->count;
    walk->at += 1u;
    walk->expect_key = 0;
    cfg_json_after(walk);
}

// a member's name read at the walk's place, `byte` there, counted in its object, and its colon passed; why it fails
// into `reason`
static void cfg_json_named(CfgJsonWalk *walk, char byte)
{
    if (byte != '"')
    {
        walk->reason = "a member with no quoted name";
        return;
    }
    if (!cfg_json_quoted(walk))
    {
        return;
    }
    walk->tokens[walk->open_last].count += 1u;
    cfg_json_space(walk);
    if ((walk->at >= walk->length) || (walk->text[walk->at] != ':'))
    {
        walk->reason = "a name with no colon after it";
        return;
    }
    walk->at += 1u;
    walk->awaits = 1;
    walk->expect_key = 0;
}

// an object or an array opened at the walk's place, `byte` there; why it fails into `reason`
static void cfg_json_opened(CfgJsonWalk *walk, char byte)
{
    if (walk->depth == walk->depth_most)
    {
        walk->reason = "nesting deeper than a .cfg may go";
        return;
    }
    const unsigned int made =
        cfg_json_token(walk, (byte == '{') ? CFG_JSON_OBJECT : CFG_JSON_ARRAY, walk->at, walk->at);
    if (made == 0u)
    {
        return;
    }
    walk->tokens[made - 1u].next = walk->open_last;
    walk->open_last = made - 1u;
    walk->depth += 1u;
    walk->at += 1u;
    walk->expect_key = 0;
}

// a value that opens no object or array, read at the place of the walk, with `byte` there: a string, a number or a
// literal. The return is 1, or 0 with the reason for the failure in `reason`
static int cfg_json_value(CfgJsonWalk *walk, char byte)
{
    if (byte == '"')
    {
        return cfg_json_quoted(walk);
    }
    // Explicit cast reads the byte as its code point
    if ((byte == '-') || EMBED_CALL(ascii.in, AsciiCfg, .type = MMGR_ASCII_NUM, .byte = (embed_u8)byte))
    {
        return cfg_json_number(walk);
    }
    if (byte == 't')
    {
        return cfg_json_literal(walk, "true", CFG_JSON_TRUE);
    }
    if (byte == 'f')
    {
        return cfg_json_literal(walk, "false", CFG_JSON_FALSE);
    }
    if (byte == 'n')
    {
        return cfg_json_literal(walk, "null", CFG_JSON_NULL);
    }
    walk->reason = "a value the scheme does not know";
    return 0;
}

// one step of the walk at its place, which holds a byte. The step reads the close of what is open, the name of a
// member, an opening or a value. The reason for a failure goes into `reason`
static void cfg_json_step(CfgJsonWalk *walk)
{
    const char byte = walk->text[walk->at];
    const CfgJsonToken *const parent =
        (walk->open_last != CFG_JSON_NO_TOKEN) ? &walk->tokens[walk->open_last] : EMBED_NULL;
    const int closes = (parent != EMBED_NULL) && (((byte == '}') && (parent->type == CFG_JSON_OBJECT)) ||
                                                  ((byte == ']') && (parent->type == CFG_JSON_ARRAY)));
    if (closes && walk->awaits)
    {
        walk->reason = "a close where a value or a name must come";
        return;
    }
    if (closes)
    {
        cfg_json_closed(walk);
        return;
    }
    walk->awaits = 0;
    if (walk->expect_key ||
        ((parent != EMBED_NULL) && (parent->type == CFG_JSON_OBJECT) && (walk->count == (walk->open_last + 1u))))
    {
        cfg_json_named(walk, byte);
        return;
    }
    if ((parent != EMBED_NULL) && (parent->type == CFG_JSON_ARRAY))
    {
        walk->tokens[walk->open_last].count += 1u;
    }
    if ((byte == '{') || (byte == '['))
    {
        cfg_json_opened(walk, byte);
        return;
    }
    if (cfg_json_value(walk, byte))
    {
        cfg_json_after(walk);
    }
}

// The text walked into `tokens`, with a fraction and an exponent where `fractions` is 1, and `depth_most` levels at
// most
static int cfg_json_walk(const char *text, embed_word length, CfgJsonToken *tokens, unsigned int capacity,
                         CfgJsonParse *parse, int fractions, unsigned int depth_most)
{
    CfgJsonWalk walk = {text, length,     0u, tokens, capacity, 0u, EMBED_NULL, fractions, CFG_JSON_NO_TOKEN,
                        0u,   depth_most, 0,  0,      0};
    cfg_json_space(&walk);
    while ((walk.reason == EMBED_NULL) && !walk.done)
    {
        cfg_json_space(&walk);
        if (walk.at >= walk.length)
        {
            walk.reason = "the text ends inside a value";
        }
        else
        {
            cfg_json_step(&walk);
        }
    }
    cfg_json_space(&walk);
    if ((walk.reason == EMBED_NULL) && (walk.at != walk.length))
    {
        walk.reason = "text after the value";
    }
    embed_word line = 1u;
    embed_word column = 1u;
    for (embed_word byte = 0u; (walk.reason != EMBED_NULL) && (byte < walk.at) && (byte < walk.length); byte += 1u)
    {
        const int newline = (walk.text[byte] == '\n');
        line += (embed_word)newline;
        column = newline ? 1u : (column + 1u);
    }
    parse->tokens = walk.count;
    parse->reason = walk.reason;
    parse->line = (walk.reason != EMBED_NULL) ? line : 0u;
    parse->column = (walk.reason != EMBED_NULL) ? column : 0u;
    return walk.reason == EMBED_NULL;
}

// the bytes that a number or a literal holds: the digits, the letters, and a point, a sign or an exponent's sign
#define CFG_JSON_WORD_BYTES "0123456789abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ.+-"

unsigned int cfg_json_tokens_counted(const char *text, embed_word length)
{
    unsigned int count = 0u;
    embed_word at = 0u;
    while (at < length)
    {
        const char character = text[at];
        if (character == '"')
        {
            // a string runs to its close quote, and each backslash takes the byte after it with it
            at += 1u;
            at += EMBED_CALL(cellul.span_not, CatenaFinitaCfg, .src = &text[at], .other = "\"\\", .cap = length - at);
            while ((at < length) && (text[at] == '\\'))
            {
                at = ((at + 2u) < length) ? (at + 2u) : length;
                at +=
                    EMBED_CALL(cellul.span_not, CatenaFinitaCfg, .src = &text[at], .other = "\"\\", .cap = length - at);
            }
            at += 1u;
            count += 1u;
        }
        else if ((character == '{') || (character == '['))
        {
            at += 1u;
            count += 1u;
        }
        else if (EMBED_CALL(cellul.span, CatenaFinitaCfg, .src = &text[at], .other = CFG_JSON_WORD_BYTES, .cap = 1u) !=
                 0u)
        {
            at += EMBED_CALL(cellul.span, CatenaFinitaCfg, .src = &text[at], .other = CFG_JSON_WORD_BYTES,
                             .cap = length - at);
            count += 1u;
        }
        else
        {
            at += 1u;
        }
    }
    return count;
}

int cfg_json_parse(const char *text, embed_word length, CfgJsonToken *tokens, unsigned int capacity,
                   CfgJsonParse *parse)
{
    return cfg_json_walk(text, length, tokens, capacity, parse, 0, CFG_JSON_DEPTH);
}

int cfg_json_parse_metadata(const char *text, embed_word length, CfgJsonToken *tokens, unsigned int capacity,
                            CfgJsonParse *parse)
{
    return cfg_json_walk(text, length, tokens, capacity, parse, 1, CFG_JSON_DEPTH);
}

int cfg_json_parse_nested(const char *text, embed_word length, CfgJsonToken *tokens, unsigned int capacity,
                          CfgJsonParse *parse)
{
    // each level has a token, and thus the levels never pass the capacity of the table
    return cfg_json_walk(text, length, tokens, capacity, parse, 1, capacity);
}

int cfg_json_names(const char *text, const CfgJsonToken *token, const char *name)
{
    const embed_word size = EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = name, .cap = PLATFORM_TEXT_TO_TERMINATOR);
    return (token->type == CFG_JSON_STRING) && ((token->end - token->start) == size) &&
           (EMBED_CALL(memor.cmp, MemoriaCfg, .src = &text[token->start], .other = name, .bytes = size) == 0);
}

int cfg_json_unsigned(const char *text, const CfgJsonToken *token, unsigned long long *value)
{
    unsigned long long total = 0ULL;
    int fits = (token->type == CFG_JSON_NUMBER) && (text[token->start] != '-');
    for (embed_word at = token->start; fits && (at < token->end); at += 1u)
    {
        const unsigned long long digit = (unsigned long long)(text[at] - '0');
        fits = (total <= ((~0ULL - digit) / 10ULL));
        total = (total * 10ULL) + digit;
    }
    *value = total;
    return fits;
}

// the four hex digits at `at` before `end`: their value, or CFG_JSON_NO_CHARACTER where they are not four hex digits
#define CFG_JSON_NO_CHARACTER 0x110000u

// a hex digit's value; 16 where `digit` is none
static unsigned int cfg_json_nibble(char digit)
{
    // Explicit casts read the byte as its code point, and the folded letter as a count from 'a'
    const embed_u8 code = (embed_u8)digit;
    if (!EMBED_CALL(ascii.in, AsciiCfg, .type = MMGR_ASCII_HEX, .byte = code))
    {
        return 16u;
    }
    return EMBED_CALL(ascii.in, AsciiCfg, .type = MMGR_ASCII_NUM, .byte = code)
               ? (unsigned int)(code - '0')
               : (unsigned int)(EMBED_CALL(ascii.lower, AsciiCfg, .byte = code) - 'a') + 10u;
}

static unsigned int cfg_json_hex4(const char *text, embed_word at, embed_word end)
{
    unsigned int value = 0u;
    for (embed_word step = 0u; step < 4u; step += 1u)
    {
        const char digit = (at + step < end) ? text[at + step] : '\0';
        const unsigned int nibble = cfg_json_nibble(digit);
        if (nibble == 16u)
        {
            return CFG_JSON_NO_CHARACTER;
        }
        value = (value << 4u) | nibble;
    }
    return value;
}

// the escape at `at`, its backslash first: the character it writes, and its length into `step`; CFG_JSON_NO_CHARACTER
// where it is not one JSON writes. A high surrogate followed by an escaped low one is the single character the two
// write
static unsigned int cfg_json_escape(const char *text, embed_word at, embed_word end, embed_word *step)
{
    const char next = (at + 1u < end) ? text[at + 1u] : '\0';
    *step = 2u;
    switch (next)
    {
    case 'n':
        return '\n';
    case 't':
        return '\t';
    case 'r':
        return '\r';
    case 'b':
        return 0x08u;
    case 'f':
        return 0x0cu;
    case '"':
    case '\\':
    case '/':
        return (unsigned char)next;
    case 'u': {
        *step = 6u;
        const unsigned int first = cfg_json_hex4(text, at + 2u, end);
        if ((first < 0xd800u) || (first > 0xdfffu) || (first == CFG_JSON_NO_CHARACTER))
        {
            return first;
        }
        const unsigned int second =
            ((first <= 0xdbffu) && (at + 7u < end) && (text[at + 6u] == '\\') && (text[at + 7u] == 'u'))
                ? cfg_json_hex4(text, at + 8u, end)
                : CFG_JSON_NO_CHARACTER;
        if ((second < 0xdc00u) || (second > 0xdfffu))
        {
            return CFG_JSON_NO_CHARACTER;
        }
        *step = 12u;
        return 0x10000u + ((first - 0xd800u) << 10u) + (second - 0xdc00u);
    }
    default:
        return CFG_JSON_NO_CHARACTER;
    }
}

// the bytes a character takes in UTF-8: one below 0x80, two below 0x800, three below 0x10000, four past
static embed_word cfg_json_utf8_bytes(unsigned int character)
{
    if (character < 0x80u)
    {
        return 1u;
    }
    if (character < 0x800u)
    {
        return 2u;
    }
    return (character < 0x10000u) ? 3u : 4u;
}

int cfg_json_string(const char *text, const CfgJsonToken *token, char *out, embed_word capacity)
{
    embed_word written = 0u;
    int ok = (token->type == CFG_JSON_STRING) && (capacity > 0u);
    embed_word at = token->start;
    while (ok && (at < token->end))
    {
        if (text[at] != '\\')
        {
            ok = (written + 1u < capacity);
            out[written] = ok ? text[at] : out[written];
            written += (embed_word)ok;
            at += 1u;
            continue;
        }
        embed_word step = 0u;
        const unsigned int character = cfg_json_escape(text, at, token->end, &step);
        const embed_word bytes = cfg_json_utf8_bytes(character);
        ok = (character != 0u) && (character != CFG_JSON_NO_CHARACTER) && (written + bytes < capacity);
        if (ok)
        {
            // each byte is the character's bits in turn under its UTF-8 mark, which a char represents
            static const unsigned int s_marks[5] = {0x00u, 0x00u, 0xc0u, 0xe0u, 0xf0u};
            for (embed_word place = bytes; place > 1u; place -= 1u)
            {
                out[written + place - 1u] = (char)(0x80u | ((character >> (6u * (bytes - place))) & 0x3fu));
            }
            out[written] = (char)(s_marks[bytes] | (character >> (6u * (bytes - 1u))));
            written += bytes;
        }
        at += step;
    }
    out[(written < capacity) ? written : 0u] = '\0';
    return ok;
}

unsigned int cfg_json_member(const char *text, const CfgJsonToken *tokens, unsigned int object, const char *name)
{
    unsigned int found = 0u;
    unsigned int key = object + 1u;
    for (unsigned int member = 0u; (tokens[object].type == CFG_JSON_OBJECT) && (member < tokens[object].count);
         member += 1u)
    {
        const unsigned int value = key + 1u;
        found = cfg_json_names(text, &tokens[key], name) ? value : found;
        key = tokens[value].next;
    }
    return found;
}
