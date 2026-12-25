// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// skeleton_number.c: the texts of the number fields of the skeleton editor, and the numbers in them
#include "skeleton_number.h"

#include "../../../includes/base/arith/arith.h"

#include "cellularum_laboro/cellularum_laboro.h"
#include "memoria_operor/memoria_operor.h"
#include "verba_scribo/verba_linea.h"

#define NUMBER_DIGITS "0123456789"
// the digits that a whole number of 64 bits holds for each value, and those that an unsigned int holds
#define NUMBER_WHOLE 18u
#define NUMBER_COUNT 9u

// the count of the digits at `text`, `length` at most
static unsigned long long digits_from(const char *text, unsigned long long length)
{
    return EMBED_CALL(cellul.span, CatenaFinitaCfg, .src = text, .cap = length, .other = NUMBER_DIGITS);
}

int r2d_skeleton_number_read(const R2dSkeletonNumberCfg *args)
{
    const char first = (args->length != 0ULL) ? args->text[0] : '\0';
    const int relative = (first == '+') || (first == '*') || (first == '/');
    const unsigned long long from = relative ? 1ULL : 0ULL;
    const char *const text = args->text + from;
    const unsigned long long length = args->length - from;
    const unsigned long long sign = ((length != 0ULL) && (text[0] == '-')) ? 1ULL : 0ULL;
    const unsigned long long whole = digits_from(text + sign, length - sign);
    const unsigned long long point = sign + whole;
    const unsigned long long dot = ((point < length) && (text[point] == '.')) ? 1ULL : 0ULL;
    const unsigned long long after = point + dot;
    const unsigned long long part = digits_from(text + after, length - after);
    *args->act_out = relative ? first : '=';
    *args->number_out = EMBED_CALL(cellul.to_float, TransfiguroCfg, .src = text);
    return ((after + part) == length) && ((whole + part) != 0ULL) && ((first != '/') || (*args->number_out != 0.0f));
}

float r2d_skeleton_number_acted(const R2dSkeletonNumberCfg *args)
{
    const float sum = (args->act == '+') ? (args->number + args->operand) : args->operand;
    const float product = (args->act == '*') ? (args->number * args->operand) : sum;
    return (args->act == '/') ? (args->number / args->operand) : product;
}

void r2d_skeleton_number_put(const R2dSkeletonNumberCfg *args)
{
    // The product of a double goes into a float for the round. A rounded 0 below 0 adds 0 and loses its sign
    const double rounded = ((double)arith_round_f32((float)((double)args->number * args->places)) / args->places) + 0.0;
    VerbaLinea line = mmgr_line_over(args->text_out, R2D_SKELETON_FIELD_BYTES);
    mmgr_line_general(&line, rounded, 9u, 0u, EMBED_FALSE);
    (void)mmgr_line_finish(&line);
}

int r2d_skeleton_number_whole(const R2dSkeletonNumberCfg *args)
{
    const char *const text = args->text;
    const unsigned long long sign = ((args->length != 0ULL) && ((text[0] == '-') || (text[0] == '+'))) ? 1ULL : 0ULL;
    const unsigned long long digits = args->length - sign;
    if ((digits == 0ULL) || (digits > NUMBER_WHOLE) || (digits_from(text + sign, digits) != digits))
    {
        return 0;
    }
    // 18 digits fit 64 bits. The bounds of the caller come after the cast to a double
    const double whole = (double)cellul.to_ulong(&(TransfiguroCfg){.src = text + sign});
    *args->whole_out = (text[0] == '-') ? -whole : whole;
    return 1;
}

int r2d_skeleton_number_counted(const R2dSkeletonNumberCfg *args)
{
    if ((args->length == 0ULL) || (args->length > NUMBER_COUNT) ||
        (digits_from(args->text, args->length) != args->length))
    {
        return 0;
    }
    char digits[NUMBER_COUNT + 1u] = {0};
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = digits, .src = args->text, .bytes = (size_t)args->length);
    // nine digits fit an unsigned int
    *args->count_out =
        (unsigned int)EMBED_CALL(cellul.to_ulong_in, TransfiguroCfg, .src = digits, .end = NULL, .base = 10u);
    return 1;
}
