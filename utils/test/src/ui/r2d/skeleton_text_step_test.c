// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// skeleton_text_step_test.c: the check of undo and redo in the skeleton that r2d keeps. After each step, that skeleton
// has the records that a read of the whole text gives. A step of a few lines goes into it with no such read
#include "../../../../../ui/r2d/r2d.h"
#include "../../../../../ui/r2d/skeleton/skeleton_run.h"
#include "../../../../../ui/r2d/skeleton/skeleton_text.h"
#include "../../includes/reddo/reddo2d/skeleton_same_check.h"
#include "../cli/cli_check.h"
#include "text_file_check.h"

// the check has no window that says a reason
void r2d_said(const R2dCfg *args)
{
    (void)args;
}

int r2d_refused(const R2dCfg *args)
{
    (void)args;
    return 1;
}

static char s_root[PATH_MAX_LEN];
static char s_key[NAME_MAX_LEN];

// the text of the check, with the number of each line from 0 before a part of it
static const char s_start[] = "skeleton a\n"
                              "bone b x 1\n"
                              "bone b.c x 2\n"
                              "slot b.s\n"
                              "event hit int 1\n"
                              "animation walk\n" // 5
                              "time 0\n"
                              "b.rotate(deg 10)\n"
                              "b.c.translate(px 1 2)\n"
                              "time 1\n"
                              "b.rotate(deg 20)\n" // 10
                              "time 2\n"
                              "b.rotate(deg 30)\n"
                              "end\n"
                              "animation run\n"
                              "time 0\n" // 15
                              "b.c.rotate(deg 5)\n"
                              "end\n";

// an edit of whole lines: the lines from `from` to before `to` go out, and `put` comes in. `kept` is 1 where its undo
// and its redo need no read of the text
typedef struct
{
    unsigned long long from;
    unsigned long long to;
    const char *put;
    int kept;
    const char *what;
} CheckEdit;

// whether the skeleton that r2d keeps has the records of the read
typedef struct
{
    const Reddo2dSkeleton *kept;
    int same;
} CheckSame;

static void same_read(const Reddo2dSkeleton *fresh, void *context)
{
    CheckSame *const check = (CheckSame *)context;
    check->same = skeleton_same(check->kept, fresh);
}

static void whole_read(const EachTextLengthCfg *args)
{
    (void)EMBED_CALL(r2d_skeleton_run.read, R2dSkeletonRunCfg, .text = args->text, .length = args->length,
                     .use = same_read, .context = args->context, .owner = g_skeleton_owner);
}

static void only_used(const Reddo2dSkeleton *skeleton, void *context)
{
    (void)skeleton;
    (void)context;
}

// 1 where the skeleton that r2d has for the text is that of a read of the whole text
static int skeleton_whole(void)
{
    skeleton_text_used(&(SkeletonTextCfg){.key = s_key, .use = only_used});
    CheckSame check = {.kept = skeleton_text_kept(s_key)};
    if (check.kept != EMBED_NULL)
    {
        (void)EMBED_CALL(r2d_text.whole, R2dTextCfg, .key = s_key, .each = whole_read, .context = &check);
    }
    return check.same;
}

// A step by the name `name`. The answer is 1 where the skeleton takes it with no read, or -1 where the text refuses it
static int stepped(const char *name)
{
    char why[ERR_MSG_MAX_LEN];
    VerbaLinea err_msg = mmgr_line_over(why, EMBED_SIZEOF(why));
    if (!EMBED_CALL(skeleton_text_stepped, R2dTextCfg, .key = s_key, .name = name, .err_msg = &err_msg))
    {
        return -1;
    }
    return skeleton_text_kept(s_key) != EMBED_NULL;
}

static void edits_checked(void)
{
    static const CheckEdit s_edits[] = {
        {1ULL, 2ULL, "bone b x 7\n", 1, "a value of a bone"},
        {10ULL, 11ULL, "b.rotate(deg 25)\n", 1, "a value of a key"},
        {9ULL, 11ULL, "", 1, "a key that goes out with its time"},
        {11ULL, 11ULL, "time 1.5\nb.c.translate(px 3 4)\n", 1, "a key that comes in with its time"},
        {3ULL, 3ULL, "bone b.d x 4\n", 1, "a bone that comes in"},
        {5ULL, 5ULL, "event step\n", 1, "an event that comes in"},
        {4ULL, 5ULL, "", 1, "an event that goes out"},
        {18ULL, 18ULL, "animation jump\nend\n", 1, "an animation that comes in"},
        {14ULL, 18ULL, "", 1, "an animation that goes out"},
        {8ULL, 9ULL, "b.c.translate(px 5 6)\ntime 0.5 curve stepped\nb.rotate(deg 1)\n", 1,
         "a time that comes between keys"},
        {9ULL, 10ULL, "time 1.25 curve bezier 0.25 0 0.75 1\n", 1, "a time and a curve of the keys after it"},
        {6ULL, 13ULL, "", 1, "each key of an animation"},
        {17ULL, 17ULL, "time 0.25\n", 0, "a time with no key"},
        {11ULL, 12ULL, "event hit int 4 string left\ntime 2\n", 1, "a key of an event with a string"},
        {0ULL, 0ULL, "; a line\n\n", 0, "lines with no statement"}};
    for (unsigned int at = 0u; at < (EMBED_SIZEOF(s_edits) / EMBED_SIZEOF(s_edits[0])); at += 1u)
    {
        const CheckEdit *const edit = &s_edits[at];
        cli_check(skeleton_whole(), "the skeleton before the edit is whole");
        const int taken = EMBED_CALL(skeleton_text_replaced, R2dTextCfg, .key = s_key, .from = {edit->from, 0ULL},
                                     .to = {edit->to, 0ULL}, .text = edit->put, .length = text_file_length(edit->put));
        cli_check(taken && skeleton_whole(), edit->what);
        const int undone = stepped("undo");
        cli_check((undone >= edit->kept) && skeleton_whole(), "its undo gives the skeleton before it");
        const int redone = stepped("redo");
        cli_check((redone >= edit->kept) && skeleton_whole(), "its redo gives the skeleton after it");
        cli_check((stepped("undo") >= edit->kept) && skeleton_whole(), "a second undo gives the first skeleton again");
    }
}

// a drag that writes one key `moves` times is one step
static int dragged(unsigned int moves)
{
    int whole = 1;
    for (unsigned int move = 0u; move < moves; move += 1u)
    {
        char text[64];
        VerbaLinea line = mmgr_line_over(text, EMBED_SIZEOF(text));
        mmgr_line_put(&line, "b.rotate(deg ");
        mmgr_line_decimal(&line, move, 1u);
        mmgr_line_put(&line, ")\n");
        whole = whole && EMBED_CALL(skeleton_text_replaced, R2dTextCfg, .key = s_key, .from = {7ULL, 0ULL},
                                    .to = {8ULL, 0ULL}, .text = text, .length = mmgr_line_finish(&line),
                                    .drag = (move == 0u) ? R2D_TEXT_BEGUN : R2D_TEXT_JOINED);
    }
    return whole;
}

static void drags_checked(void)
{
    cli_check(skeleton_whole() && dragged(20u) && skeleton_whole(), "a short drag goes in");
    cli_check((stepped("undo") == 1) && skeleton_whole(), "one undo of a short drag needs no read");
    cli_check((stepped("redo") == 1) && skeleton_whole(), "its redo needs no read");
    cli_check((stepped("undo") == 1) && dragged(200u) && skeleton_whole(), "a long drag goes in");
    cli_check((stepped("undo") == 0) && skeleton_whole(), "one undo of a long drag reads the text again");
    cli_check((stepped("undo") == 1) && skeleton_whole(), "an undo with no step before it leaves the skeleton");
}

int program_main(int word_count, char **words)
{
    (void)word_count;
    (void)words;
    (void)pool_made(POOL_BYTES);
    cli_check_folder("skeleton_text_step_tree", s_root);
    text_file_opened(s_root, "steps.skeleton", s_start, s_key);
    edits_checked();
    drags_checked();
    EMBED_CALL(r2d_text.closed, R2dTextCfg, .key = s_key);
    return cli_on_check();
}
