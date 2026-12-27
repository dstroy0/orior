// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// skeleton_number_test.c: the check of the texts of the number fields, with no editor
#include "../../../../../ui/r2d/r2d.h"
#include "../../../../../ui/r2d/skeleton/skeleton_number.h"
#include "../cli/cli_check.h"

#include "cellularum_laboro/cellularum_laboro.h"
#include "memoria_operor/memoria_operor.h"

void r2d_said(const R2dCfg *args)
{
    cli_check(0, args->text);
}

int r2d_refused(const R2dCfg *args)
{
    cli_check(0, args->text);
    return 1;
}

// 1 where `text` is `other`
static int text_is(const char *text, const char *other)
{
    return EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = text, .other = other, .cap = R2D_SKELETON_FIELD_BYTES) !=
           EMBED_FALSE;
}

// 1 where `text` reads as the act `act` and the number `number`
static int reads(const char *text, char act, float number)
{
    char own = '\0';
    float made = 0.0f;
    const unsigned long long length =
        EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = text, .cap = R2D_SKELETON_FIELD_BYTES);
    return EMBED_CALL(r2d_skeleton_number.read, R2dSkeletonNumberCfg, .text = text, .length = length, .act_out = &own,
                      .number_out = &made) &&
           (own == act) && (made == number);
}

// 1 where `text` is no number
static int refused(const char *text)
{
    char own = '\0';
    float made = 0.0f;
    return !EMBED_CALL(r2d_skeleton_number.read, R2dSkeletonNumberCfg, .text = text,
                       .length = EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = text, .cap = R2D_SKELETON_FIELD_BYTES),
                       .act_out = &own, .number_out = &made);
}

// 1 where the number `number` with `places` has the text `text`
static int texted(float number, double places, const char *text)
{
    char made[R2D_SKELETON_FIELD_BYTES];
    EMBED_CALL(r2d_skeleton_number.put, R2dSkeletonNumberCfg, .number = number, .places = places, .text_out = made);
    return text_is(made, text);
}

static void reads_checked(void)
{
    cli_check(reads("12.5", '=', 12.5f) && reads("-3", '=', -3.0f) && reads(".5", '=', 0.5f), "a number reads");
    cli_check(reads("+4", '+', 4.0f) && reads("*-2", '*', -2.0f) && reads("/8", '/', 8.0f),
              "an act before a number reads with it");
    cli_check(refused("") && refused("-") && refused(".") && refused("1x") && refused("/0") && refused("+"),
              "a text with no number, and a division by 0, do not read");
}

static void acts_checked(void)
{
    static const char s_acts[4] = {'=', '+', '*', '/'};
    static const float s_made[4] = {2.0f, 8.0f, 12.0f, 3.0f};
    int same = 1;
    for (unsigned int at = 0u; at < 4u; at += 1u)
    {
        same = same && (EMBED_CALL(r2d_skeleton_number.acted, R2dSkeletonNumberCfg, .act = s_acts[at], .number = 6.0f,
                                   .operand = 2.0f) == s_made[at]);
    }
    cli_check(same, "each act gives its number");
    cli_check(texted(1.256f, 100.0, "1.26") && texted(-0.001f, 100.0, "0") && texted(40.0f, 1.0, "40"),
              "a text has its places, and a 0 has no sign");
}

// 1 where the math `text` on a field with the number 30, on a bone with the length 8 and the rotation 90, gives `made`
static int gives(const char *text, float made)
{
    R2dSkeletonMath math;
    char act = '\0';
    float operand = 0.0f;
    const int read =
        EMBED_CALL(r2d_skeleton_number.read, R2dSkeletonNumberCfg, .text = text,
                   .length = EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = text, .cap = 2u * R2D_SKELETON_MATH_BYTES),
                   .names = R2D_SKELETON_MATH_LENGTH | R2D_SKELETON_MATH_ROTATION, .math_out = &math, .act_out = &act,
                   .number_out = &operand);
    const float own = read ? EMBED_CALL(r2d_skeleton_number.acted, R2dSkeletonNumberCfg, .act = act, .number = 30.0f,
                                        .operand = operand, .math = &math, .length_f32 = 8.0f, .rotation = 90.0f)
                           : 0.0f;
    cli_check(read && (own == made), text);
    return read && (own == made);
}

// 1 where the math `text` does not read
static int breaks(const char *text)
{
    R2dSkeletonMath math;
    char act = '\0';
    float operand = 0.0f;
    const int read =
        EMBED_CALL(r2d_skeleton_number.read, R2dSkeletonNumberCfg, .text = text,
                   .length = EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = text, .cap = 2u * R2D_SKELETON_MATH_BYTES),
                   .names = R2D_SKELETON_MATH_LENGTH, .math_out = &math, .act_out = &act, .number_out = &operand);
    cli_check(!read, text);
    return !read;
}

// the order of the operations: the ranks, the operators of one rank from the left, the signs and the brackets
static void order_checked(void)
{
    static const struct
    {
        const char *text;
        float made;
    } s_cases[] = {{"2+3*4", 14.0f},
                   {"2*3+4", 10.0f},
                   {"(2+3)*4", 20.0f},
                   {"20-5-3", 12.0f},
                   {"24/4/2", 3.0f},
                   {"24/4*2", 12.0f},
                   {"2+12/4-1", 4.0f},
                   {"-2*3", -6.0f},
                   {"2*-3", -6.0f},
                   {"2--3", 5.0f},
                   {"-(2+3)*2", -10.0f},
                   {"((((7))))", 7.0f},
                   {" 1 + 2 ", 3.0f},
                   {"2*(3+(4-1)*2)", 18.0f},
                   {".5+1.", 1.5f},
                   {"value*2+10", 70.0f},
                   {"10 + v * 8", 250.0f},
                   {"(90-15)/2", 37.5f},
                   {"-v", -30.0f},
                   {"boneLength*2+boneRotation", 106.0f},
                   {"+4*2", 38.0f},
                   {"*2+10", 70.0f},
                   {"/2-1", 14.0f},
                   {"+=4*2", 38.0f},
                   {"-=5", 25.0f},
                   {"-=2+3", 25.0f},
                   {"*=2+1", 90.0f},
                   {"/=2+1", 10.0f},
                   {"max(1, 2+3)", 5.0f},
                   {"min(v,4)*2", 8.0f},
                   {"clamp(v, 0, 10+2)", 12.0f},
                   {"abs(-3)+round(2.6)+floor(2.6)+ceil(2.1)", 11.0f},
                   {"max(min(5,9),-(3))", 5.0f},
                   {"1,5*2", 3.0f}};
    int same = 1;
    for (unsigned int at = 0u; at < (EMBED_SIZEOF(s_cases) / EMBED_SIZEOF(s_cases[0])); at += 1u)
    {
        same = gives(s_cases[at].text, s_cases[at].made) && same;
    }
    cli_check(same, "math goes in the order of its operations");
}

// each text that is not whole math does not read, and no field then changes
static void breaks_checked(void)
{
    static const char *const s_texts[] = {"",
                                          " ",
                                          "-",
                                          "+",
                                          "2+",
                                          "*",
                                          "2 3",
                                          "2(3)",
                                          "(2)(3)",
                                          "(2)3",
                                          "(",
                                          ")",
                                          "()",
                                          "(2",
                                          "2)",
                                          ")2(",
                                          "(2+)",
                                          "2**3",
                                          "2*/3",
                                          "2^3",
                                          "2%3",
                                          "1.2.3",
                                          "1..2",
                                          ".",
                                          "1e5",
                                          "0x10",
                                          "abc",
                                          "vv",
                                          "2v",
                                          "v2",
                                          "value value",
                                          "sin(1)",
                                          "max",
                                          "max 1",
                                          "max(1)",
                                          "max(1,2,3)",
                                          "max()",
                                          "clamp(1,2)",
                                          "abs(1,2)",
                                          "abs()",
                                          "max(1,)",
                                          "max(,1)",
                                          "max(1 2)",
                                          "random(1,2,3)",
                                          "1,000",
                                          "1,",
                                          ",5",
                                          "1,2,3",
                                          "max((1,5),2)",
                                          "+=",
                                          "-=",
                                          "+=4)+(3",
                                          "+=(4",
                                          "*=)2(",
                                          "==5",
                                          "=5",
                                          "5/0",
                                          "5/(2-2)",
                                          "/0",
                                          "/=0",
                                          "boneRotation",
                                          "2;3",
                                          "2\n",
                                          "\xc3\xa9"};
    int same = 1;
    for (unsigned int at = 0u; at < (EMBED_SIZEOF(s_texts) / EMBED_SIZEOF(s_texts[0])); at += 1u)
    {
        same = breaks(s_texts[at]) && same;
    }
    char deep[(2u * R2D_SKELETON_MATH_BYTES) + 1u];
    EMBED_CALL(memor.set, MemoriaCfg, .dst = deep, .val = '(', .bytes = EMBED_SIZEOF(deep) - 1u);
    deep[EMBED_SIZEOF(deep) - 1u] = '\0';
    same = breaks(deep) && same;
    deep[R2D_SKELETON_MATH_BYTES - 1u] = '\0';
    same = breaks(deep) && same;
    cli_check(same, "a text that is not whole math does not read");
    cli_check(refused("2+3") && refused("v"), "a field with no math takes a number alone");
    // a division by a value of 0 leaves the number of the field as it is
    cli_check(gives("1/(v-30)", 30.0f), "a value that is not finite changes nothing");
}

static void random_checked(void)
{
    R2dSkeletonMath math;
    char act = '\0';
    float operand = 0.0f;
    int inside = EMBED_CALL(r2d_skeleton_number.read, R2dSkeletonNumberCfg, .text = "random(5,6)", .length = 11ULL,
                            .math_out = &math, .act_out = &act, .number_out = &operand);
    float least = 6.0f;
    float most = 5.0f;
    for (unsigned int at = 0u; inside && (at < 64u); at += 1u)
    {
        const float own =
            EMBED_CALL(r2d_skeleton_number.acted, R2dSkeletonNumberCfg, .act = act, .number = 0.0f, .math = &math);
        inside = (own >= 5.0f) && (own <= 6.0f);
        least = (own < least) ? own : least;
        most = (own > most) ? own : most;
    }
    cli_check(inside && (least < most), "random gives another number in its range for each bone");
}

static void wholes_checked(void)
{
    double whole = 0.0;
    cli_check(EMBED_CALL(r2d_skeleton_number.whole, R2dSkeletonNumberCfg, .text = "-16777217", .length = 9ULL,
                         .whole_out = &whole) &&
                  (whole == -16777217.0),
              "a whole number past a float reads");
    cli_check(!EMBED_CALL(r2d_skeleton_number.whole, R2dSkeletonNumberCfg, .text = "1.5", .length = 3ULL,
                          .whole_out = &whole) &&
                  !EMBED_CALL(r2d_skeleton_number.whole, R2dSkeletonNumberCfg, .text = "1234567890123456789",
                              .length = 19ULL, .whole_out = &whole),
              "a point and too many digits do not read as a whole number");
    unsigned int count = 0u;
    cli_check(EMBED_CALL(r2d_skeleton_number.counted, R2dSkeletonNumberCfg, .text = "012-40", .length = 3ULL,
                         .count_out = &count) &&
                  (count == 12u) &&
                  !EMBED_CALL(r2d_skeleton_number.counted, R2dSkeletonNumberCfg, .text = "012-40", .length = 4ULL,
                              .count_out = &count),
              "the digits of the length alone give the number");
}

int program_main(int word_count, char **words)
{
    (void)word_count;
    (void)words;
    reads_checked();
    acts_checked();
    order_checked();
    breaks_checked();
    random_checked();
    wholes_checked();
    return cli_on_check();
}
