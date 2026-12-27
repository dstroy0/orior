// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// skeleton_number.c: the texts of the number fields of the skeleton editor, and the numbers in them.
//
// A text with math becomes steps for a stack of numbers. The steps go in the order of the work: a `*` before a `+`, and
// the inside of a bracket first. An operator waits on a second stack until the operators before it are at work. Thus
// one read of the text gives the steps, and they run again for each bone of the selection
#include "skeleton_number.h"

#include "../../../includes/base/arith/arith.h"
#include "../../../includes/base/system_calls/system_calls.h"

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

// The acts of the steps. The first ones put a number on the stack: that of the step, that of the field, and those of
// the bone. Then come the operators, the minus before a number, and the functions with the count of their numbers.
//
// The last two are no steps. They stand on the stack of the operators for an open bracket and for a function
#define MATH_NUMBER 0u
#define MATH_VALUE 1u
#define MATH_LENGTH 2u
#define MATH_ROTATION 3u
#define MATH_ADD 4u
#define MATH_TAKE 5u
#define MATH_TIMES 6u
#define MATH_OVER 7u
#define MATH_MINUS 8u
#define MATH_ABS 9u
#define MATH_ROUND 10u
#define MATH_FLOOR 11u
#define MATH_CEIL 12u
#define MATH_MIN 13u
#define MATH_MAX 14u
#define MATH_CLAMP 15u
#define MATH_RANDOM 16u
#define MATH_ACTS 17u
#define MATH_OPEN 17u
#define MATH_LETTERS "abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ"
#define MATH_BLANKS " \t"

// the numbers that each act takes from the stack, and the rank of each operator, where the greater rank works first
static const unsigned int s_math_takes[MATH_ACTS] = {0u, 0u, 0u, 0u, 2u, 2u, 2u, 2u, 1u,
                                                     1u, 1u, 1u, 1u, 2u, 2u, 3u, 2u};
static const unsigned int s_math_ranks[MATH_ACTS + 1u] = {0u, 0u, 0u, 0u, 1u, 1u, 2u, 2u, 3u,
                                                          4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 0u};

// the words of a text with math
static const struct
{
    const char *word;
    unsigned int act;
} s_math_words[] = {
    {"value", MATH_VALUE}, {"v", MATH_VALUE},     {"boneLength", MATH_LENGTH}, {"boneRotation", MATH_ROTATION},
    {"abs", MATH_ABS},     {"round", MATH_ROUND}, {"floor", MATH_FLOOR},       {"ceil", MATH_CEIL},
    {"min", MATH_MIN},     {"max", MATH_MAX},     {"clamp", MATH_CLAMP},       {"random", MATH_RANDOM}};
#define MATH_WORDS ((unsigned int)(EMBED_SIZEOF(s_math_words) / EMBED_SIZEOF(s_math_words[0])))

// The read of a text with math: the text with its length and the place of the next byte. Then come the steps, the
// operators that wait with the commas of each bracket, and the count of them. `base` is the count of those that the
// text does not have, and no bracket of the text ends one of them. Last are the numbers on the stack after the steps,
// and 0 in `whole` after a text that does not read
typedef struct
{
    const char *text;
    unsigned long long length;
    unsigned long long at;
    unsigned int names;
    R2dSkeletonMath *math;
    unsigned int waits[R2D_SKELETON_MATH_STEPS];
    unsigned int commas[R2D_SKELETON_MATH_STEPS];
    unsigned int waiting;
    unsigned int base;
    unsigned int numbers;
    int whole;
} MathRead;

// the step `act` with `number` at the end of the steps
static void math_step_put(MathRead *read, unsigned int act, double number)
{
    const unsigned int takes = s_math_takes[act];
    read->whole = read->whole && (read->numbers >= takes) && (read->math->count < R2D_SKELETON_MATH_STEPS);
    if (read->whole)
    {
        read->math->step[read->math->count] = (R2dSkeletonMathStep){.act = act, .number = number};
        read->math->count += 1u;
        read->numbers = (read->numbers - takes) + 1u;
    }
}

// the operator `act` on the stack of those that wait
static void math_waits_put(MathRead *read, unsigned int act)
{
    read->whole = read->whole && (read->waiting < R2D_SKELETON_MATH_STEPS);
    if (read->whole)
    {
        read->waits[read->waiting] = act;
        read->commas[read->waiting] = 0u;
        read->waiting += 1u;
    }
}

// each operator that waits with the rank `rank` or a greater one put into the steps, up to an open bracket
static void math_waits_ended(MathRead *read, unsigned int rank)
{
    while (read->whole && (read->waiting != 0u) && (read->waits[read->waiting - 1u] != MATH_OPEN) &&
           (s_math_ranks[read->waits[read->waiting - 1u]] >= rank))
    {
        read->waiting -= 1u;
        math_step_put(read, read->waits[read->waiting], 0.0);
    }
}

// 1 where `act` is a function
static int math_called(unsigned int act)
{
    return (act >= MATH_ABS) && (act < MATH_ACTS);
}

// 1 where the text is inside of a function. A comma there never is the point of a number
static int math_inside(const MathRead *read)
{
    int inside = 0;
    for (unsigned int at = 0u; at < read->waiting; at += 1u)
    {
        inside = inside || math_called(read->waits[at]);
    }
    return inside;
}

// 1 where the last open bracket is that of a function, and a comma thus parts its numbers
static int math_comma_parts(const MathRead *read)
{
    unsigned int at = read->waiting;
    while ((at != 0u) && (read->waits[at - 1u] != MATH_OPEN))
    {
        at -= 1u;
    }
    return (at > 1u) && math_called(read->waits[at - 2u]);
}

// The number at the next byte put into the steps. Outside of a function, a comma is a point too. A comma before three
// digits can also part the thousands, and such a number does not read
static void math_number_put(MathRead *read)
{
    const char *const from = read->text + read->at;
    const unsigned long long left = read->length - read->at;
    const unsigned long long whole = digits_from(from, left);
    const int comma = (whole < left) && (from[whole] == ',') && !math_inside(read);
    const int point = comma || ((whole < left) && (from[whole] == '.'));
    const unsigned long long after = whole + (point ? 1ULL : 0ULL);
    const unsigned long long part = digits_from(from + after, left - after);
    // the text is under R2D_SKELETON_MATH_BYTES, and so is a number of it
    char word[R2D_SKELETON_MATH_BYTES];
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = word, .src = from, .bytes = (embed_word)(after + part));
    word[after + part] = '\0';
    word[whole] = point ? '.' : '\0';
    read->whole = read->whole && ((whole + part) != 0ULL) && !(comma && ((part == 3ULL) || (part == 0ULL)));
    math_step_put(read, MATH_NUMBER, EMBED_CALL(cellul.to_double, TransfiguroCfg, .src = word));
    read->at += after + part;
}

// The word at the next byte. A name goes into the steps, and a function waits for its bracket. 1 for a name, and 0 for
// a function
static int math_word_put(MathRead *read)
{
    const char *const from = read->text + read->at;
    const unsigned long long length =
        EMBED_CALL(cellul.span, CatenaFinitaCfg, .src = from, .cap = read->length - read->at, .other = MATH_LETTERS);
    char word[R2D_SKELETON_MATH_BYTES];
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = word, .src = from, .bytes = (embed_word)length);
    word[length] = '\0';
    unsigned int act = MATH_ACTS;
    for (unsigned int at = 0u; at < MATH_WORDS; at += 1u)
    {
        act = EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = word, .other = s_math_words[at].word,
                         .cap = EMBED_SIZEOF(word), .ci = 1)
                  ? s_math_words[at].act
                  : act;
    }
    const unsigned int needs = (act == MATH_LENGTH)     ? R2D_SKELETON_MATH_LENGTH
                               : (act == MATH_ROTATION) ? R2D_SKELETON_MATH_ROTATION
                                                        : 0u;
    read->whole = read->whole && (act != MATH_ACTS) && ((read->names & needs) == needs);
    read->math->names |= needs;
    read->at += length;
    const int name = act <= MATH_ROTATION;
    if (read->whole && name)
    {
        math_step_put(read, act, 0.0);
    }
    else if (read->whole)
    {
        math_waits_put(read, act);
        read->whole = read->whole && (read->at < read->length) && (read->text[read->at] == '(');
    }
    return name;
}

// The end of a bracket. A function that waits for it takes its numbers. `random` takes two numbers, and with one or
// with none it starts at 0 and ends at 1
static void math_bracket_ended(MathRead *read, int empty)
{
    math_waits_ended(read, 0u);
    read->whole = read->whole && (read->waiting > read->base);
    if (!read->whole)
    {
        return;
    }
    read->waiting -= 1u;
    const unsigned int given = empty ? 0u : (read->commas[read->waiting] + 1u);
    const unsigned int act = (read->waiting != 0u) ? read->waits[read->waiting - 1u] : MATH_OPEN;
    const int called = math_called(act);
    const int random = called && (act == MATH_RANDOM);
    read->whole = called ? ((given == s_math_takes[act]) || (random && (given < 2u))) : (given == 1u);
    if (random && (given == 0u))
    {
        math_step_put(read, MATH_NUMBER, 1.0);
    }
    if (random && (given < 2u))
    {
        // the two ends of the range can stand in either order
        math_step_put(read, MATH_NUMBER, 0.0);
    }
    if (called)
    {
        read->waiting -= 1u;
        math_step_put(read, act, 0.0);
    }
}

// The rest of the text of `read` as steps. `valued` is 1 where a number stands before it. 1, or 0 where it does not
// read
static int math_read(MathRead *read, int valued)
{
    static const char s_signs[] = "+-*/";
    // a number stands before the next byte, and the last byte opened a bracket
    int after = valued;
    int opened = 0;
    while (read->whole)
    {
        read->at += EMBED_CALL(cellul.span, CatenaFinitaCfg, .src = read->text + read->at,
                               .cap = read->length - read->at, .other = MATH_BLANKS);
        if (read->at >= read->length)
        {
            break;
        }
        const char byte = read->text[read->at];
        const char *const sign = EMBED_CALL(memor.chr, MemoriaCfg, .src = s_signs, .val = (unsigned char)byte,
                                            .bytes = EMBED_SIZEOF(s_signs) - 1u);
        const int empty = opened && (byte == ')');
        opened = 0;
        if (after && (sign != EMBED_NULL))
        {
            // the signs stand in the order of their acts
            const unsigned int act = MATH_ADD + (unsigned int)(sign - s_signs);
            math_waits_ended(read, s_math_ranks[act]);
            math_waits_put(read, act);
            read->at += 1ULL;
            after = 0;
        }
        else if ((after || empty) && (byte == ')'))
        {
            math_bracket_ended(read, empty);
            read->at += 1ULL;
            after = 1;
        }
        else if (after && (byte == ',') && math_comma_parts(read))
        {
            math_waits_ended(read, 0u);
            read->commas[read->waiting - 1u] += 1u;
            read->at += 1ULL;
            after = 0;
        }
        else if (!after && ((byte == '-') || (byte == '+')))
        {
            // a plus before a number is no step
            if (byte == '-')
            {
                math_waits_put(read, MATH_MINUS);
            }
            read->at += 1ULL;
        }
        else if (!after && (byte == '('))
        {
            math_waits_put(read, MATH_OPEN);
            read->at += 1ULL;
            opened = 1;
        }
        else if (!after && ((byte == '.') || (digits_from(read->text + read->at, 1ULL) != 0ULL)))
        {
            math_number_put(read);
            after = 1;
        }
        else if (!after && (EMBED_CALL(cellul.span, CatenaFinitaCfg, .src = read->text + read->at, .cap = 1u,
                                       .other = MATH_LETTERS) != 0u))
        {
            after = math_word_put(read);
        }
        else
        {
            read->whole = 0;
        }
    }
    return read->whole && after;
}

// a number of the system from 0 up to 1, and 0 where it gives none
static double math_random(void)
{
    embed_u64 bits = 0ULL;
    const int given = EMBED_CALL(size_bytes_internal.random_bytes, SizeBytesCtx, .bytes_out = (unsigned char *)&bits,
                                 .size = EMBED_SIZEOF(bits));
    // a double holds each whole number of 53 bits
    return given ? ((double)(bits >> 11u) / 9007199254740992.0) : 0.0;
}

// the number that the act `act` gives for `one`, `two` and `three`, those that it takes from the stack in their order
static double math_acted(unsigned int act, double one, double two, double three)
{
    switch (act)
    {
    case MATH_ADD:
        return one + two;
    case MATH_TAKE:
        return one - two;
    case MATH_TIMES:
        return one * two;
    case MATH_OVER:
        return (two != 0.0) ? (one / two) : arith_nan();
    case MATH_MINUS:
        return -one;
    case MATH_ABS:
        return arith_abs(one);
    case MATH_ROUND:
        return arith_round(one);
    case MATH_FLOOR:
        return arith_floor(one);
    case MATH_CEIL:
        return arith_ceil(one);
    case MATH_MIN:
        return arith_min(one, two);
    case MATH_MAX:
        return arith_max(one, two);
    case MATH_CLAMP:
        return arith_clamp(one, two, three);
    default:
        return one + ((two - one) * math_random());
    }
}

// the value of the steps `math` for the number `number` of the field, and the length and the rotation of its bone
static double math_valued(const R2dSkeletonMath *math, double number, double length, double rotation)
{
    double stack[R2D_SKELETON_MATH_STEPS + 3u] = {0.0};
    unsigned int count = 0u;
    for (unsigned int at = 0u; at < math->count; at += 1u)
    {
        const R2dSkeletonMathStep step = math->step[at];
        const double pushed[4] = {step.number, number, length, rotation};
        // the read counted the numbers of each act, and thus the stack has them
        count -= s_math_takes[step.act];
        stack[count] = (step.act <= MATH_ROTATION)
                           ? pushed[step.act]
                           : math_acted(step.act, stack[count], stack[count + 1u], stack[count + 2u]);
        count += 1u;
    }
    return stack[0];
}

// 0 where the steps `math` have numbers alone and their value is not finite, as after a division by 0. A text with a
// name can have a value for another bone, and the act judges it
static int math_finite(const R2dSkeletonMath *math)
{
    int named = 0;
    for (unsigned int at = 0u; at < math->count; at += 1u)
    {
        named = named || ((math->step[at].act >= MATH_VALUE) && (math->step[at].act <= MATH_ROTATION));
    }
    return named || (arith_finite(math_valued(math, 0.0, 0.0, 0.0)) != 0);
}

// The text of `args` with several numbers read into its math. The act is `first`, 0 for none, and `from` is the byte
// after it. `assigns` is 1 where a `=` stands after the act. 1, or 0 where the text does not read
static int math_taken(const R2dSkeletonNumberCfg *args, char first, unsigned long long from, int assigns)
{
    args->math_out->count = 0u;
    args->math_out->names = 0u;
    if (args->length >= R2D_SKELETON_MATH_BYTES)
    {
        return 0;
    }
    MathRead read = {.text = args->text,
                     .length = args->length,
                     .at = from,
                     .names = args->names,
                     .math = args->math_out,
                     .whole = 1};
    const int relative = first != '\0';
    if (relative)
    {
        math_step_put(&read, MATH_VALUE, 0.0);
    }
    if (relative && assigns)
    {
        // the operator waits under a bracket round all the rest
        const unsigned int act =
            (first == '+') ? MATH_ADD : ((first == '-') ? MATH_TAKE : ((first == '*') ? MATH_TIMES : MATH_OVER));
        math_waits_put(&read, act);
        math_waits_put(&read, MATH_OPEN);
        read.base = read.waiting;
    }
    // with an act alone, the text goes on from the number of the field with that act
    read.at -= (relative && !assigns) ? 1ULL : 0ULL;
    int whole = math_read(&read, relative && !assigns);
    if (whole && relative && assigns)
    {
        read.base = 0u;
        math_waits_ended(&read, 0u);
        // an open bracket of the text stands over that of the act, and the text is then not whole
        read.whole = read.whole && (read.waiting == 2u);
        math_bracket_ended(&read, 0);
    }
    math_waits_ended(&read, 0u);
    // an open bracket that waits still has no end
    whole = whole && read.whole && (read.waiting == 0u) && (read.numbers == 1u);
    *args->act_out = R2D_SKELETON_NUMBER_MATH;
    *args->number_out = 0.0f;
    return whole && math_finite(args->math_out);
}

int r2d_skeleton_number_read(const R2dSkeletonNumberCfg *args)
{
    const char first = (args->length != 0ULL) ? args->text[0] : '\0';
    const int assigns = (args->length > 1ULL) && (args->text[1] == '=') &&
                        ((first == '+') || (first == '-') || (first == '*') || (first == '/'));
    const int relative = assigns || (first == '+') || (first == '*') || (first == '/');
    const unsigned long long from = (relative ? 1ULL : 0ULL) + (assigns ? 1ULL : 0ULL);
    const char *const text = args->text + from;
    const unsigned long long length = args->length - from;
    const unsigned long long sign = ((length != 0ULL) && (text[0] == '-')) ? 1ULL : 0ULL;
    const unsigned long long whole = digits_from(text + sign, length - sign);
    const unsigned long long point = sign + whole;
    const unsigned long long dot = ((point < length) && (text[point] == '.')) ? 1ULL : 0ULL;
    const unsigned long long after = point + dot;
    const unsigned long long part = digits_from(text + after, length - after);
    if (((after + part) != length) || ((whole + part) == 0ULL))
    {
        return (args->math_out != EMBED_NULL) && math_taken(args, relative ? first : '\0', from, assigns);
    }
    const float number = EMBED_CALL(cellul.to_float, TransfiguroCfg, .src = text);
    // a `-=` adds the number with the other sign
    const int takes = assigns && (first == '-');
    *args->act_out = takes ? '+' : (relative ? first : '=');
    *args->number_out = takes ? -number : number;
    return (first != '/') || (number != 0.0f);
}

double r2d_skeleton_number_valued(const R2dSkeletonNumberCfg *args)
{
    if (args->act == R2D_SKELETON_NUMBER_MATH)
    {
        const double value = math_valued(args->math, args->held, (double)args->length_f32, (double)args->rotation);
        return (arith_finite(value) != 0) ? value : args->held;
    }
    const double operand = (double)args->operand;
    const double sum = (args->act == '+') ? (args->held + operand) : operand;
    const double product = (args->act == '*') ? (args->held * operand) : sum;
    return (args->act == '/') ? (args->held / operand) : product;
}

float r2d_skeleton_number_acted(const R2dSkeletonNumberCfg *args)
{
    R2dSkeletonNumberCfg wide = *args;
    wide.held = (double)args->number;
    const double value = r2d_skeleton_number_valued(&wide);
    // a value past the range of a float leaves the number as it is, and each other one rounds to a float
    return (arith_abs(value) <= (double)ARITH_F32_MAX) ? (float)value : args->number;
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
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = digits, .src = args->text, .bytes = (embed_word)args->length);
    // nine digits fit an unsigned int
    *args->count_out =
        (unsigned int)EMBED_CALL(cellul.to_ulong_in, TransfiguroCfg, .src = digits, .end = EMBED_NULL, .base = 10u);
    return 1;
}
