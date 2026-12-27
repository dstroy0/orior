// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// skeleton_run_test.c: the check of a change of the text of a skeleton as one run, and of the read of the skeleton,
// with no editor
#include "../../../../../includes/platform/platform.h"
#include "../../../../../includes/reddo/reddo2d/edit_tree.h"
#include "../../../../../ui/r2d/r2d.h"
#include "../../../../../ui/r2d/skeleton/skeleton_run.h"
#include "../cli/cli_check.h"
#include "skeleton_lines_check.h"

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
    used.run = EMBED_NULL;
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
}

// 1 where the run `said` between the lines `first` and `last` from 1 makes the text `whole`
static int splices(const char *said, unsigned int first, unsigned int last, const char *whole)
{
    static char s_cell[16];
    const embed_word bytes = (embed_word)text_length(said);
    EMBED_CALL(cellul.copy, CatenaFinitaCfg, .dst = s_cell, .src = said, .cap = EMBED_SIZEOF(s_cell));
    R2dSkeletonRun run = {.text = s_text, .length = text_length(s_text), .cell = s_cell};
    const unsigned int places[2] = {first, last};
    unsigned long long length = 0ULL;
    EMBED_CALL(r2d_skeleton_run.made, R2dSkeletonRunCfg, .run = &run, .places_read = places, .bytes = bytes,
               .line = 1u);
    char *const made = EMBED_CALL(r2d_skeleton_run.spliced, R2dSkeletonRunCfg, .run = &run, .owner = g_view_owner,
                                  .length_out = &length);
    if (made == EMBED_NULL)
    {
        return 0;
    }
    const int same = (length == text_length(whole)) &&
                     EMBED_CALL(cellul.starts, CatenaFinitaCfg, .src = made, .cap = (embed_word)length, .other = whole,
                                .other_len = (embed_word)length);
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

// the bones under the arm of the long skeleton, and the bytes of its text
#define LONG_BONES 100u
#define LONG_TEXT 8192u

// the long skeleton into `text` with the name `arm` of its arm. The names and the keys of the hands go on from the arm
static void long_made(char *text, const char *arm)
{
    VerbaLinea out = mmgr_line_over(text, LONG_TEXT);
    mmgr_line_put(&out, "skeleton l\nbone root\nbone root.");
    mmgr_line_put(&out, arm);
    for (unsigned int at = 0u; at < LONG_BONES; at += 1u)
    {
        mmgr_line_put(&out, "\nbone root.");
        mmgr_line_put(&out, arm);
        mmgr_line_put(&out, ".hand");
        mmgr_line_decimal(&out, at, 3u);
        mmgr_line_put(&out, ((at % 3u) == 0u) ? " x 1\nevent step" : " x 2");
        mmgr_line_decimal(&out, at, 3u);
    }
    mmgr_line_ch(&out, '\n');
    (void)mmgr_line_finish(&out);
}

// Rename of the arm of the skeleton of the text at `context`: the new text goes there
static void long_renamed(const Reddo2dSkeleton *skeleton, void *context)
{
    char *const text = (char *)context;
    static char s_put[LONG_TEXT];
    static const char *const s_names[1] = {"wing"};
    const unsigned int nodes[1] = {REDDO2D_SKELETON_PLACE(REDDO2D_SKELETON_BONE, 1u)};
    R2dSkeletonRun run = {.key = text, .lines = text_lines, .owner = g_view_owner};
    VerbaLinea out = mmgr_line_over(s_put, EMBED_SIZEOF(s_put));
    if (EMBED_CALL(r2d_skeleton_run.renamed, R2dSkeletonRunCfg, .run = &run, .skeleton_read = skeleton,
                   .nodes_read = nodes, .names_read = s_names, .nodes = 1u))
    {
        lines_pieces_put(&run, text, &out);
        (void)mmgr_line_finish(&out);
        EMBED_CALL(cellul.copy, CatenaFinitaCfg, .dst = text, .src = s_put, .cap = LONG_TEXT);
    }
    EMBED_CALL(r2d_skeleton_run.ended, R2dSkeletonRunCfg, .run = &run);
    if (run.cell != EMBED_NULL)
    {
        g_platform_guard->buf_release(run.cell, g_view_owner);
    }
}

// a run whose lines take more bytes than the line of a text that grows holds before its flush
static void long_checked(void)
{
    static char s_long[LONG_TEXT];
    static char s_wanted[LONG_TEXT];
    long_made(s_long, "arm");
    long_made(s_wanted, "wing");
    const embed_word length = EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = s_long, .cap = LONG_TEXT);
    const int read = EMBED_CALL(r2d_skeleton_run.read, R2dSkeletonRunCfg, .text = s_long, .length = length,
                                .use = long_renamed, .context = s_long, .owner = g_view_owner);
    cli_check(read && EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = s_long, .other = s_wanted, .cap = LONG_TEXT),
              "a rename of many lines gives each of them its new name");
}

int program_main(int word_count, char **words)
{
    (void)word_count;
    (void)words;
    (void)pool_made(1u << 26u);
    reads_checked();
    long_checked();
    ends_checked();
    runs_checked();
    splices_checked();
    return cli_on_check();
}
