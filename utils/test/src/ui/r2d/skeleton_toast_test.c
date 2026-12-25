// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// skeleton_toast_test.c: the check of the text and the time of a toast, with no editor
#include "../../../../../ui/r2d/r2d.h"
#include "../../../../../ui/r2d/skeleton/skeleton_toast.h"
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

static R2dSkeletonToastShown s_shown;

// 1 where the toast of the counts `first` and `second` has the text `text`
static int says(unsigned int first, unsigned int second, const char *text)
{
    const R2dSkeletonToast toast = {.action = "Copy", .things = {"Bones", "Attachments"}, .counts = {first, second}};
    EMBED_CALL(r2d_skeleton_toast.put, R2dSkeletonToastCfg, .toast = &toast, .shown = &s_shown);
    return EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = s_shown.text, .other = text, .cap = R2D_SKELETON_TOAST_BYTES);
}

static int faded(unsigned long long now_ms)
{
    return EMBED_CALL(r2d_skeleton_toast.faded, R2dSkeletonToastCfg, .shown = &s_shown, .now_ms = now_ms);
}

static unsigned long long deadline(void)
{
    return EMBED_CALL(r2d_skeleton_toast.deadline, R2dSkeletonToastCfg, .shown_read = &s_shown);
}

int program_main(int word_count, char **words)
{
    (void)word_count;
    (void)words;
    cli_check((deadline() == 0ULL) && !faded(500ULL), "no toast has no time");
    cli_check(says(3u, 2u, "Copy: Bones 3 Attachments 2"), "a toast has both kinds of things");
    cli_check(says(0u, 2u, "Copy: Attachments 2"), "a kind with no things does not show");
    cli_check(says(0u, 0u, "Copy: Bones 0"), "the first kind shows with the count 0");
    cli_check(says(3u, 0u, "Copy: Bones 3") && (deadline() == 1ULL), "a new toast asks for a step");
    cli_check(faded(1000ULL) && (deadline() == 3000ULL), "the step begins its time");
    cli_check(!faded(2999ULL) && (s_shown.text[0] != '\0'), "it stays until its end");
    cli_check(faded(3000ULL) && (s_shown.text[0] == '\0') && (deadline() == 0ULL), "it goes at its end");
    return cli_on_check();
}
