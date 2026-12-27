// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// json_minimal.c: the walk that makes JSON of the forms of libGDX. It goes from one mark to the next. A mark is a
// bracket, a `:`, a `,`, a quote, a comment or a line end. A bit for each open bracket says whether it is an object,
// and another bit says whether it has a member.
//
// The `,` of the text goes nowhere. Each member after the first of its bracket puts a `,` before itself. Thus a line
// end is as good as a `,`
#include "json_minimal.h"
#include "cellularum_laboro/cellularum_laboro.h"
#include "memoria_operor/memoria_operor.h"

// the levels of the open brackets, one bit of a word for each
#define MINIMAL_LEVELS 64u

// A walk: the text, its length and the place in it, and the line of the JSON. `level` is the count of the open
// brackets. `objects` and `filled` have a bit for each of them. `valued` is 1 where the `:` of a name went by, and
// `named` where a name has no value yet
typedef struct
{
    const char *text;
    embed_word length;
    embed_word at;
    VerbaLinea *out;
    unsigned int level;
    unsigned long long objects;
    unsigned long long filled;
    int named;
    int valued;
} MinimalWalk;

// the bytes from the place of the walk that are in `set`, and those that are not in it
static embed_word minimal_span(const MinimalWalk *walk, embed_word at, const char *set)
{
    return EMBED_CALL(cellul.span, CatenaFinitaCfg, .src = walk->text + at, .cap = walk->length - at, .other = set);
}
static embed_word minimal_until(const MinimalWalk *walk, embed_word at, const char *set)
{
    return EMBED_CALL(cellul.span_not, CatenaFinitaCfg, .src = walk->text + at, .cap = walk->length - at, .other = set);
}

// 1 where a comment begins at the place `at`
static int minimal_comment_is(const MinimalWalk *walk, embed_word at)
{
    return ((at + 1u) < walk->length) && (walk->text[at] == '/') &&
           ((walk->text[at + 1u] == '/') || (walk->text[at + 1u] == '*'));
}

// The comment at the place of the walk passed, with its line ends put. 1, or 0 for a comment with no end
static int minimal_comment(MinimalWalk *walk)
{
    if (walk->text[walk->at + 1u] == '/')
    {
        walk->at += minimal_until(walk, walk->at, "\n");
        return 1;
    }
    walk->at += 2u;
    while (walk->at < walk->length)
    {
        walk->at += minimal_until(walk, walk->at, "*\n");
        if (walk->at >= walk->length)
        {
            return 0;
        }
        if (walk->text[walk->at] == '\n')
        {
            mmgr_line_ch(walk->out, '\n');
        }
        else if (((walk->at + 1u) < walk->length) && (walk->text[walk->at + 1u] == '/'))
        {
            walk->at += 2u;
            return 1;
        }
        walk->at += 1u;
    }
    return 0;
}

// the bit of the open bracket on top, 0 where none is open
static unsigned long long minimal_top(const MinimalWalk *walk)
{
    return (walk->level != 0u) ? (1ULL << (walk->level - 1u)) : 0ULL;
}

// 1 where the bracket on top is an object
static int minimal_in_object(const MinimalWalk *walk)
{
    return (walk->objects & minimal_top(walk)) != 0ULL;
}

// A name with no value given `null`
static void minimal_name_ended(MinimalWalk *walk)
{
    mmgr_line_put(walk->out, walk->named ? (walk->valued ? "null" : ":null") : "");
    walk->named = 0;
    walk->valued = 0;
}

// The start of a member or of the value of a name. 1 where a name comes, 0 where a value does. The `,` goes before a
// member after the first
static int minimal_member(MinimalWalk *walk)
{
    if (walk->named && walk->valued)
    {
        walk->named = 0;
        walk->valued = 0;
        return 0;
    }
    minimal_name_ended(walk);
    mmgr_line_put(walk->out, ((walk->filled & minimal_top(walk)) != 0ULL) ? "," : "");
    walk->filled |= minimal_top(walk);
    walk->named = minimal_in_object(walk);
    return walk->named;
}

// The string in quotes at the place of the walk copied whole. 1, or 0 for a string with no end
static int minimal_quoted(MinimalWalk *walk)
{
    const embed_word from = walk->at;
    walk->at += 1u;
    while (walk->at < walk->length)
    {
        walk->at += minimal_until(walk, walk->at, "\"\\\n");
        const char mark = (walk->at < walk->length) ? walk->text[walk->at] : '\n';
        if (mark == '\n')
        {
            return 0;
        }
        // a back slash takes the byte after it
        walk->at += (mark == '\\') ? 2u : 1u;
        if (mark == '"')
        {
            mmgr_line_put_n(walk->out, walk->text + from, walk->at - from);
            return 1;
        }
    }
    return 0;
}

// 1 where the `length` bytes at `word` are a number of JSON
static int minimal_number_is(const char *word, embed_word length)
{
    static const char s_digits[] = "0123456789";
    embed_word at = (word[0] == '-') ? 1u : 0u;
    const embed_word whole =
        EMBED_CALL(cellul.span, CatenaFinitaCfg, .src = word + at, .cap = length - at, .other = s_digits);
    // a number with a 0 before its other digits is a string
    int right = (whole == 1u) || ((whole > 1u) && (word[at] != '0'));
    at += whole;
    if (right && (at < length) && (word[at] == '.'))
    {
        const embed_word part =
            EMBED_CALL(cellul.span, CatenaFinitaCfg, .src = word + at + 1u, .cap = length - at - 1u, .other = s_digits);
        right = part != 0u;
        at += part + 1u;
    }
    if (right && (at < length) && ((word[at] == 'e') || (word[at] == 'E')))
    {
        at += 1u;
        at += ((at < length) && ((word[at] == '-') || (word[at] == '+'))) ? 1u : 0u;
        const embed_word part =
            EMBED_CALL(cellul.span, CatenaFinitaCfg, .src = word + at, .cap = length - at, .other = s_digits);
        right = part != 0u;
        at += part;
    }
    return right && (at == length);
}

// 1 where the `length` bytes at `word` are `literal`
static int minimal_word_is(const char *word, embed_word length, const char *literal)
{
    return (EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = literal, .cap = 8u) == length) &&
           EMBED_CALL(cellul.starts, CatenaFinitaCfg, .src = word, .cap = length, .other = literal);
}

// the `length` bytes at `word` put in quotes, with a back slash before each quote, and `\t` for each tab
static void minimal_string_put(MinimalWalk *walk, const char *word, embed_word length)
{
    embed_word at = 0u;
    mmgr_line_ch(walk->out, '"');
    while (at < length)
    {
        const embed_word run =
            EMBED_CALL(cellul.span_not, CatenaFinitaCfg, .src = word + at, .cap = length - at, .other = "\"\t");
        mmgr_line_put_n(walk->out, word + at, run);
        at += run;
        if (at < length)
        {
            mmgr_line_put(walk->out, (word[at] == '\t') ? "\\t" : "\\\"");
            at += 1u;
        }
    }
    mmgr_line_ch(walk->out, '"');
}

// The word with no quotes at the place of the walk put as a name or a value. A name goes to its `:`, and a value to a
// `,`, a bracket that closes, a comment or the line end. The blanks at its end stay out
static void minimal_bare(MinimalWalk *walk, int name)
{
    const char *const stops = name ? ":\r\n \t" : ",}]\r\n/ \t";
    const embed_word from = walk->at;
    embed_word end = from;
    int open = 1;
    while (open)
    {
        walk->at += minimal_until(walk, walk->at, stops);
        end = walk->at;
        const embed_word blanks = minimal_span(walk, walk->at, " \t");
        const embed_word next = walk->at + blanks;
        const char mark = (next < walk->length) ? walk->text[next] : '\n';
        const int ends = (mark == '\r') || (mark == '\n') || (name && (mark == ':')) ||
                         (!name && ((mark == ',') || (mark == '}') || (mark == ']') || minimal_comment_is(walk, next)));
        // the word goes on over blanks, and over a slash that begins no comment
        open = !ends;
        walk->at = open ? (next + ((!name && (mark == '/')) ? 1u : 0u)) : walk->at;
    }
    const char *const word = walk->text + from;
    const embed_word length = end - from;
    const int literal = !name && (minimal_number_is(word, length) || minimal_word_is(word, length, "true") ||
                                  minimal_word_is(word, length, "false") || minimal_word_is(word, length, "null"));
    if (literal)
    {
        mmgr_line_put_n(walk->out, word, length);
        return;
    }
    minimal_string_put(walk, word, length);
}

// The bracket `mark` at the place of the walk opened or closed. The answer is REDDO2D_READ or a refusal
static unsigned int minimal_bracket(MinimalWalk *walk, char mark)
{
    walk->at += 1u;
    if ((mark == '{') || (mark == '['))
    {
        if (minimal_member(walk))
        {
            return REDDO2D_MARKUP;
        }
        if (walk->level >= MINIMAL_LEVELS)
        {
            return REDDO2D_RANGE;
        }
        walk->level += 1u;
        const unsigned long long top = minimal_top(walk);
        walk->objects = (mark == '{') ? (walk->objects | top) : (walk->objects & ~top);
        walk->filled &= ~top;
        mmgr_line_ch(walk->out, mark);
        return REDDO2D_READ;
    }
    if ((walk->level == 0u) || (minimal_in_object(walk) != (mark == '}')))
    {
        return REDDO2D_MARKUP;
    }
    minimal_name_ended(walk);
    mmgr_line_ch(walk->out, mark);
    walk->level -= 1u;
    return REDDO2D_READ;
}

// One step of the walk: the mark at its place, a string or a word. The answer is REDDO2D_READ or a refusal
static unsigned int minimal_stepped(MinimalWalk *walk)
{
    const char mark = walk->text[walk->at];
    switch (mark)
    {
    case '\n':
        mmgr_line_ch(walk->out, '\n');
        walk->at += 1u;
        return REDDO2D_READ;
    case ',':
        minimal_name_ended(walk);
        walk->at += 1u;
        return REDDO2D_READ;
    case ':':
        if (!walk->named || walk->valued)
        {
            return REDDO2D_MARKUP;
        }
        mmgr_line_ch(walk->out, ':');
        walk->valued = 1;
        walk->at += 1u;
        return REDDO2D_READ;
    case '{':
    case '[':
    case '}':
    case ']':
        return minimal_bracket(walk, mark);
    case '"':
        (void)minimal_member(walk);
        return minimal_quoted(walk) ? REDDO2D_READ : REDDO2D_MARKUP;
    default:
        if (minimal_comment_is(walk, walk->at))
        {
            return minimal_comment(walk) ? REDDO2D_READ : REDDO2D_MARKUP;
        }
        minimal_bare(walk, minimal_member(walk));
        return REDDO2D_READ;
    }
}

unsigned int reddo2d_json_minimal_put(const Reddo2dJsonMinimalCfg *args)
{
    // The walk ends at a 0 byte, which no text has. Thus each search below stays inside the text
    const char *const nul = (args->length != 0u)
                                ? EMBED_CALL(memor.chr, MemoriaCfg, .src = args->text, .val = 0, .bytes = args->length)
                                : EMBED_NULL;
    const embed_word length = (nul != EMBED_NULL) ? (embed_word)(nul - args->text) : args->length;
    MinimalWalk walk = {.text = args->text, .length = length, .out = &args->text_out->line};
    unsigned int answer = REDDO2D_READ;
    walk.at = minimal_span(&walk, 0u, " \t\r");
    while ((answer == REDDO2D_READ) && (walk.at < walk.length))
    {
        answer = minimal_stepped(&walk);
        walk.at += (answer == REDDO2D_READ) ? minimal_span(&walk, walk.at, " \t\r") : 0u;
    }
    answer = ((answer == REDDO2D_READ) && ((walk.level != 0u) || (nul != EMBED_NULL))) ? REDDO2D_MARKUP : answer;
    answer = ((answer == REDDO2D_READ) && !mmgr_line_ok(walk.out)) ? REDDO2D_TOO_LARGE : answer;
    const embed_word passed = (walk.at < walk.length) ? walk.at : walk.length;
    unsigned int line = 1u;
    embed_word at = minimal_until(&walk, 0u, "\n");
    while (at < passed)
    {
        line += 1u;
        at += 1u;
        at += minimal_until(&walk, at, "\n");
    }
    *args->line_out = (answer == REDDO2D_READ) ? 0u : line;
    return answer;
}
