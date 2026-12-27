// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// skeleton_size_test.c: the check of the settings that are numbers. Each starts at its first value, and a value past
// an end of its range gives that end
#include "../../../../../ui/r2d/r2d.h"
#include "../../../../../ui/r2d/skeleton/skeleton_size.h"
#include "../cli/cli_check.h"

void r2d_said(const R2dCfg *args)
{
    cli_check(0, args->text);
}

int r2d_refused(const R2dCfg *args)
{
    cli_check(0, args->text);
    return 1;
}

static unsigned int value_after(unsigned int at, unsigned int value)
{
    EMBED_CALL(r2d_skeleton_size.put, R2dSkeletonSizeCfg, .at = at, .value = value);
    return EMBED_CALL(r2d_skeleton_size.value, R2dSkeletonSizeCfg, .at = at);
}

int program_main(int word_count, char **words)
{
    (void)word_count;
    (void)words;
    for (unsigned int at = 0u; at < R2D_SKELETON_SIZES; at += 1u)
    {
        const R2dSkeletonSizeRange range = EMBED_CALL(r2d_skeleton_size.range, R2dSkeletonSizeCfg, .at = at);
        cli_check((range.least <= range.first) && (range.first < range.most) &&
                      (EMBED_CALL(r2d_skeleton_size.value, R2dSkeletonSizeCfg, .at = at) == range.first),
                  "a number starts at its first value, inside its range");
        cli_check((value_after(at, 0u) == range.least) && (value_after(at, 0xffffffffu) == range.most) &&
                      (value_after(at, range.least + 1u) == range.least + 1u),
                  "a value past an end of the range gives that end");
    }
    cli_check((value_after(R2D_SKELETON_SIZES, 5u) == 0u) &&
                  (EMBED_CALL(r2d_skeleton_size.range, R2dSkeletonSizeCfg, .at = R2D_SKELETON_SIZES).most == 0u),
              "a place past the last number has no value and no range");
    return cli_on_check();
}
