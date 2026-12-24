// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// skeleton_run_test.c: the check of a change of the text of a skeleton as one run, and of the read of the skeleton,
// with no editor
#include "../../../../../includes/platform/platform.h"
#include "../../../../../ui/r2d/r2d.h"
#include "../../../../../ui/r2d/skeleton/skeleton_run.h"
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

static const char s_text[] = "skeleton o\nbone root\nbone root.arm\n";

// the count of the characters of `text`
static unsigned long long text_length(const char *text)
{
    return EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = text, .cap = 1024ULL);
}

// the count of the bones of `skeleton` into `context`
static void bones_counted(const Reddo2dSkeleton *skeleton, void *context)
{
    *(unsigned int *)context = skeleton->count.bones;
}

// 1 where the end of `text` is the line `line` and the column `col`
static int ends_at(const char *text, unsigned long long line, unsigned long long col)
{
    unsigned long long units = 99ULL;
    const unsigned long long breaks = EMBED_CALL(r2d_skeleton_run.end, R2dSkeletonRunCfg, .text = text,
                                                 .length = text_length(text), .units_out = &units);
    return (breaks == line) && (units == col);
}

static void reads_checked(void)
{
    unsigned int bones = 0u;
    const int reads =
        EMBED_CALL(r2d_skeleton_run.read, R2dSkeletonRunCfg, .text = s_text, .length = text_length(s_text),
                   .use = bones_counted, .context = &bones, .owner = g_view_owner);
    cli_check(reads && (bones == 2u), "the skeleton of a text goes to its use");
    bones = 7u;
    const int refused = EMBED_CALL(r2d_skeleton_run.read, R2dSkeletonRunCfg, .text = "bone", .length = 4ULL,
                                   .use = bones_counted, .context = &bones, .owner = g_view_owner);
    cli_check(!refused && (bones == 7u), "a text that does not read has no use");
    R2dSkeletonRun run = {.line = 3u};
    R2dSkeletonRunUse used = {.use = bones_counted, .context = &bones, .run = &run, .owner = g_view_owner};
    r2d_skeleton_run_used(&(EachTextLengthCfg){.text = s_text, .length = text_length(s_text), .context = &used});
    cli_check(used.read && (bones == 2u) && (run.text == s_text) && (run.length == text_length(s_text)),
              "a text of the document goes into the run and to the use");
    used.run = NULL;
    used.read = 0;
    r2d_skeleton_run_used(&(EachTextLengthCfg){.text = s_text, .length = text_length(s_text), .context = &used});
    cli_check(used.read, "a use with no run reads the text");
}

static void ends_checked(void)
{
    cli_check(ends_at("", 0ULL, 0ULL) && ends_at("ab", 0ULL, 2ULL), "a text of one line ends on it");
    cli_check(ends_at("ab\n", 1ULL, 0ULL) && ends_at("ab\n\ncde", 2ULL, 3ULL),
              "a text ends on the line after its last line break");
    // two bytes of one character, and then four bytes of two units
    cli_check(ends_at("a\n\xc3\xa9\xf0\x9f\x98\x80", 1ULL, 3ULL), "a column counts the units of its line");
}

static void runs_checked(void)
{
    R2dSkeletonRun run = {.text = s_text, .length = text_length(s_text)};
    const unsigned int places[2] = {2u, 3u};
    EMBED_CALL(r2d_skeleton_run.made, R2dSkeletonRunCfg, .run = &run, .places_read = places, .bytes = 5u, .line = 2u);
    cli_check((run.ends[0].line == 1ULL) && (run.ends[0].col == 0ULL) && (run.ends[1].line == 2ULL) &&
                  (run.bytes == 5u) && (run.line == 2u),
              "a run goes between the starts of its two lines");
    const unsigned int last[2] = {3u, 0u};
    EMBED_CALL(r2d_skeleton_run.made, R2dSkeletonRunCfg, .run = &run, .places_read = last);
    cli_check((run.ends[0].line == 2ULL) && (run.ends[1].line == 3ULL) && (run.ends[1].col == 0ULL),
              "the line 0 is the end of the text");
    cli_check((EMBED_CALL(r2d_skeleton_run.names, R2dSkeletonRunCfg, .run = &run, .name = "root") == 2u) &&
                  (EMBED_CALL(r2d_skeleton_run.names, R2dSkeletonRunCfg, .run = &run, .name = "leg") == 0u) &&
                  (EMBED_CALL(r2d_skeleton_run.names, R2dSkeletonRunCfg, .run = &run, .name = "") == 0u),
              "a name has the count of its places in the text, and an empty name has none");
}

// 1 where the run `said` between the lines `first` and `last` from 1 makes the text `whole`
static int splices(const char *said, unsigned int first, unsigned int last, const char *whole)
{
    static char s_cell[16];
    const size_t bytes = (size_t)text_length(said);
    EMBED_CALL(cellul.copy, CatenaFinitaCfg, .dst = s_cell, .src = said, .cap = sizeof(s_cell));
    R2dSkeletonRun run = {.text = s_text, .length = text_length(s_text), .cell = s_cell};
    const unsigned int places[2] = {first, last};
    unsigned long long length = 0ULL;
    EMBED_CALL(r2d_skeleton_run.made, R2dSkeletonRunCfg, .run = &run, .places_read = places, .bytes = bytes,
               .line = 1u);
    char *const made = EMBED_CALL(r2d_skeleton_run.spliced, R2dSkeletonRunCfg, .run = &run, .owner = g_view_owner,
                                  .length_out = &length);
    if (made == NULL)
    {
        return 0;
    }
    const int same =
        (length == text_length(whole)) && EMBED_CALL(cellul.starts, CatenaFinitaCfg, .src = made, .cap = (size_t)length,
                                                     .other = whole, .other_len = (size_t)length);
    g_platform_guard->buf_release(made, g_view_owner);
    return same;
}

static void splices_checked(void)
{
    cli_check(splices("bone hip\n", 2u, 3u, "skeleton o\nbone hip\nbone root.arm\n"),
              "a run takes the place of its lines in the text");
    cli_check(splices("fps 9\n", 2u, 2u, "skeleton o\nfps 9\nbone root\nbone root.arm\n"),
              "a run with no lines goes in before its line");
    cli_check(splices("bone hip\n", 3u, 0u, "skeleton o\nbone root\nbone hip\n") && splices("", 2u, 0u, "skeleton o\n"),
              "a run goes to the end of the text");
}

int program_main(int word_count, char **words)
{
    (void)word_count;
    (void)words;
    (void)pool_made(1u << 26u);
    reads_checked();
    ends_checked();
    runs_checked();
    splices_checked();
    return cli_on_check();
}
