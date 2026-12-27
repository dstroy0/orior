// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// unity_yaml_scalar.c: the values of the scalars of a text file of Unity. A scalar is a number, a whole number, or a
// text. The text of a scalar goes run by run onto a line. A run ends at each byte that stands for another one. Such a
// byte is a line end, one of two single quotes, or the start of an escape in double quotes
#include "unity_yaml_internal.h"

// the blanks of a line, and the blanks with the line ends
static const char s_blanks[] = " \t\r";
static const char s_whites[] = " \t\r\n";

// the digits, the bytes of a decimal, and the hex digits
static const char s_digits[] = "0123456789";
static const char s_decimal[] = "+-.0123456789eE";
static const char s_hex[] = "0123456789abcdefABCDEF";

// the bytes of the longest decimal: a float of 39 digits with its sign and 6 digits after the point is 47
#define YAML_NUMBER_BYTES 64u
// the digits of the longest whole number of 64 bits with a sign
#define YAML_WHOLE_DIGITS 19u

unsigned int yaml_whole_read(StatementWord word, embed_i64 *value)
{
    const unsigned int sign = ((word.length != 0u) && (word.text[0] == '-')) ? 1u : 0u;
    const char *const digits = word.text + sign;
    const unsigned int count = word.length - sign;
    const unsigned int zeros = yaml_spanned(digits, 0u, count, "0");
    if ((count == 0u) || (yaml_spanned(digits, 0u, count, s_digits) != count) || ((count - zeros) > YAML_WHOLE_DIGITS))
    {
        return REDDO2D_NUMBER;
    }
    char decimal[YAML_WHOLE_DIGITS + 1u];
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = decimal, .src = digits + zeros, .bytes = count - zeros);
    decimal[count - zeros] = '\0';
    // 19 digits are below 2 to the power 64
    const unsigned long long size = (unsigned long long)EMBED_CALL(cellul.to_ulong, TransfiguroCfg, .src = decimal);
    if (size > ((unsigned long long)0x7fffffffffffffffLL + sign))
    {
        return REDDO2D_NUMBER;
    }
    // the size less 1 lies inside the numbers of 64 bits with a sign
    *value = ((sign != 0u) && (size != 0ULL)) ? (-(embed_i64)(size - 1ULL) - 1) : (embed_i64)size;
    return REDDO2D_READ;
}

// The bytes of the scalar `node` into `word`: 1, or 0 for a node that is no scalar
static int yaml_scalar_found(const UnityYaml *yaml, unsigned int node, StatementWord *word)
{
    if ((node == REDDO2D_NONE) || (yaml->nodes[node].type != UNITY_YAML_SCALAR))
    {
        return 0;
    }
    *word = (StatementWord){.text = yaml->text + yaml->nodes[node].at, .length = yaml->nodes[node].length};
    return 1;
}

// The `digits` hex digits at `text`, 8 or 16 of them, as the bits of a float or of a double
static double yaml_bits_read(const char *text, unsigned int digits)
{
    char hex[17];
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = hex, .src = text, .bytes = digits);
    hex[digits] = '\0';
    // 16 hex digits are 64 bits, and 8 are 32
    const embed_u64 wide = (embed_u64)EMBED_CALL(cellul.to_ulong_in, TransfiguroCfg, .src = hex, .base = 16u);
    const embed_u32 narrow = (embed_u32)wide;
    float single = 0.0f;
    double whole = 0.0;
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = &single, .src = &narrow, .bytes = EMBED_SIZEOF(single));
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = &whole, .src = &wide, .bytes = EMBED_SIZEOF(whole));
    return (digits == 8u) ? (double)single : whole;
}

unsigned int unity_yaml_number(const UnityYamlCfg *args)
{
    StatementWord word = {0};
    if (!yaml_scalar_found(args->yaml_read, args->node, &word))
    {
        return REDDO2D_NAME_UNKNOWN;
    }
    double value = 0.0;
    int read = 0;
    if (yaml_begins(word.text, 0u, word.length, "0x", 2u))
    {
        const unsigned int digits = yaml_spanned(word.text, 2u, word.length, s_hex);
        const unsigned int past = 2u + digits;
        const int alone = (past == word.length) || ((word.text[past] == '(') && (word.text[word.length - 1u] == ')'));
        read = alone && ((digits == 8u) || (digits == 16u));
        value = read ? yaml_bits_read(word.text + 2u, digits) : 0.0;
    }
    else if ((word.length != 0u) && (word.length < YAML_NUMBER_BYTES) &&
             (yaml_spanned(word.text, 0u, word.length, s_decimal) == word.length))
    {
        char decimal[YAML_NUMBER_BYTES];
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = decimal, .src = word.text, .bytes = word.length);
        decimal[word.length] = '\0';
        const char *end = EMBED_NULL;
        value = EMBED_CALL(cellul.to_double, TransfiguroCfg, .src = decimal, .end = &end);
        read = (end == (decimal + word.length));
    }
    // an infinity and a NaN less themselves are not 0
    if (!read || !((value - value) == 0.0))
    {
        return REDDO2D_NUMBER;
    }
    *args->number_out = value;
    return REDDO2D_READ;
}

unsigned int unity_yaml_whole(const UnityYamlCfg *args)
{
    StatementWord word = {0};
    return yaml_scalar_found(args->yaml_read, args->node, &word) ? yaml_whole_read(word, args->whole_out)
                                                                 : REDDO2D_NAME_UNKNOWN;
}

// the code point `point` onto the line `line` in UTF-8
static void yaml_point_put(VerbaLinea *line, unsigned int point)
{
    static const unsigned char s_lead[5] = {0x00u, 0x00u, 0xc0u, 0xe0u, 0xf0u};
    const unsigned int bytes = (point < 0x80u) ? 1u : ((point < 0x800u) ? 2u : ((point < 0x10000u) ? 3u : 4u));
    char out[4];
    unsigned int left = point;
    for (unsigned int at = bytes - 1u; at > 0u; at -= 1u)
    {
        // each byte after the lead carries six bits of the point
        out[at] = (char)(0x80u | (left & 0x3fu));
        left >>= 6u;
    }
    out[0] = (char)((bytes == 1u) ? left : (s_lead[bytes] | left));
    (void)mmgr_line_put_n(line, out, bytes);
}

// The `digits` hex digits at `at` of the word `word` as a code point into `point`: 1, or 0 where they are not there
static int yaml_point_read(StatementWord word, unsigned int at, unsigned int digits, unsigned int *point)
{
    if ((at > word.length) || ((word.length - at) < digits) ||
        (yaml_spanned(word.text, at, at + digits, s_hex) != digits))
    {
        return 0;
    }
    char hex[9];
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = hex, .src = word.text + at, .bytes = digits);
    hex[digits] = '\0';
    // 8 hex digits are 32 bits at the most
    *point = (unsigned int)EMBED_CALL(cellul.to_ulong_in, TransfiguroCfg, .src = hex, .base = 16u);
    return 1;
}

// The escape at the `\` at `at` of the word `word` put onto the line `line`, and its bytes into `taken`. Two escapes of
// 4 digits can be the two halves of one code point. The answer is REDDO2D_READ, REDDO2D_MARKUP or REDDO2D_NOT_TEXT
static unsigned int yaml_escape_put(VerbaLinea *line, StatementWord word, unsigned int at, unsigned int *taken)
{
    static const char s_escapes[] = "0abt\tnvfre \"/\\N_LP";
    static const unsigned short s_points[] = {0x00u, 0x07u, 0x08u, 0x09u, 0x09u, 0x0au, 0x0bu, 0x0cu,   0x0du,
                                              0x1bu, 0x20u, 0x22u, 0x2fu, 0x5cu, 0x85u, 0xa0u, 0x2028u, 0x2029u};
    const char byte = word.text[at + 1u];
    const unsigned int digits = (byte == 'x') ? 2u : ((byte == 'u') ? 4u : ((byte == 'U') ? 8u : 0u));
    unsigned int point = 0u;
    *taken = 2u + digits;
    if (digits == 0u)
    {
        const char *const escape = EMBED_CALL(cellul.chr, CatenaFinitaCfg, .src = s_escapes,
                                              .cap = EMBED_SIZEOF(s_escapes) - 1u, .byte = (embed_u8)byte);
        if (escape == EMBED_NULL)
        {
            return REDDO2D_MARKUP;
        }
        point = s_points[escape - s_escapes];
    }
    else if (!yaml_point_read(word, at + 2u, digits, &point))
    {
        return REDDO2D_MARKUP;
    }
    unsigned int low = 0u;
    if ((digits == 4u) && ((point & 0xfffffc00u) == 0xd800u) &&
        yaml_begins(word.text, at + 6u, word.length, "\\u", 2u) && yaml_point_read(word, at + 8u, 4u, &low) &&
        ((low & 0xfffffc00u) == 0xdc00u))
    {
        point = 0x10000u + ((point & 0x3ffu) << 10u) + (low & 0x3ffu);
        *taken = 12u;
    }
    if (point == 0u)
    {
        return REDDO2D_NOT_TEXT;
    }
    if ((point > 0x10ffffu) || ((point & 0xfffff800u) == 0xd800u))
    {
        return REDDO2D_MARKUP;
    }
    yaml_point_put(line, point);
    return REDDO2D_READ;
}

// The line ends of a scalar at `at` of the word `word`, with the blanks beside them, put onto the line `line`. One line
// end is a blank, or nothing where `joined` is 1, and each empty line after it is a line end. The answer is their bytes
static unsigned int yaml_line_ends_put(VerbaLinea *line, StatementWord word, unsigned int at, int joined)
{
    const unsigned int bytes = yaml_spanned(word.text, at, word.length, s_whites);
    const unsigned int count = yaml_bytes_counted(word.text + at, bytes, '\n');
    (void)mmgr_line_put_n(line, " ", ((count == 1u) && !joined) ? 1u : 0u);
    for (unsigned int put = 1u; put < count; put += 1u)
    {
        mmgr_line_ch(line, '\n');
    }
    return bytes;
}

// The scalar `word` with the quote `quote`, 0 for a plain one, put onto the line `line`. The answer is REDDO2D_READ,
// REDDO2D_MARKUP or REDDO2D_NOT_TEXT
static unsigned int yaml_scalar_put(VerbaLinea *line, StatementWord word, char quote)
{
    const char *const stops = (quote == '\'') ? "\n'" : ((quote == '"') ? "\n\\" : "\n");
    unsigned int answer = REDDO2D_READ;
    unsigned int at = 0u;
    while ((answer == REDDO2D_READ) && (at < word.length))
    {
        // a span lies inside the word
        const unsigned int run = (unsigned int)EMBED_CALL(cellul.span_not, CatenaFinitaCfg, .src = word.text + at,
                                                          .cap = word.length - at, .other = stops);
        const unsigned int stop = at + run;
        const char byte = (stop < word.length) ? word.text[stop] : '\0';
        // the blanks before a line end are not of the scalar
        const unsigned int tail = ((byte == '\n') && (run != 0u))
                                      ? (unsigned int)EMBED_CALL(cellul.span_last, CatenaFinitaCfg,
                                                                 .src = word.text + at, .cap = run, .other = s_blanks)
                                      : 0u;
        (void)mmgr_line_put_n(line, word.text + at, run - tail);
        at = stop;
        if (byte == '\n')
        {
            at += yaml_line_ends_put(line, word, at, 0);
        }
        else if (byte == '\'')
        {
            mmgr_line_ch(line, '\'');
            at += 2u;
        }
        else if (byte == '\\')
        {
            const int joined = (word.text[at + 1u] == '\n') || yaml_begins(word.text, at + 1u, word.length, "\r\n", 2u);
            unsigned int taken = 0u;
            answer = joined ? REDDO2D_READ : yaml_escape_put(line, word, at, &taken);
            at += joined ? (1u + yaml_line_ends_put(line, word, at + 1u, 1)) : taken;
        }
    }
    return answer;
}

unsigned int unity_yaml_text_put(const UnityYamlCfg *args)
{
    const UnityYaml *const yaml = args->yaml_read;
    StatementWord word = {0};
    if (!yaml_scalar_found(yaml, args->node, &word))
    {
        return REDDO2D_NAME_UNKNOWN;
    }
    // the byte before a scalar in quotes is its quote, and no quote stands right before a plain one
    const char before = (yaml->nodes[args->node].at != 0u) ? word.text[-1] : '\0';
    return yaml_scalar_put(args->line, word, ((before == '\'') || (before == '"')) ? before : '\0');
}

unsigned int unity_yaml_text(const UnityYamlCfg *args)
{
    VerbaLinea line = mmgr_line_over(args->out, args->room);
    const unsigned int answer =
        EMBED_CALL(unity_yaml_text_put, UnityYamlCfg, .yaml_read = args->yaml_read, .node = args->node, .line = &line);
    (void)mmgr_line_finish(&line);
    return ((answer == REDDO2D_READ) && !mmgr_line_ok(&line)) ? REDDO2D_TEXT_LONG : answer;
}
