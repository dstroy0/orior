// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// skeleton_number_test.c: the check of the texts of the number fields, with no editor
#include "../../../../../ui/r2d/r2d.h"
#include "../../../../../ui/r2d/skeleton/skeleton_number.h"
#include "../cli/cli_check.h"

#include "cellularum_laboro/cellularum_laboro.h"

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
    wholes_checked();
    return cli_on_check();
}
