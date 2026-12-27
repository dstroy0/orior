// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// test_undo_steps.c: the cases of one source, named below.
// Each function of the source gets a case that shows what it does. The source:
// includes/develop/editor/undo_steps.c
//
// The caller here has no view. Its edits are lines, and its write puts what an undo or a redo gives on a line of text
#include "includes/develop/editor/undo_steps.h"
#include "includes/platform/owners.h"
#include "memoria_operor/memoria_operor.h"
#include "utils/test/src/ui/cli/unit/support/cli_unity.h"

// a record with a member of the caller after the step
typedef struct
{
    UndoStep step;
    unsigned long long mark;
} CheckRecord;

static UndoSteps s_steps;

static CheckRecord s_record;

// the writes of the last undo or redo, each as `line-line:text;`, and the marks of the steps that went
static char s_written[256];

static VerbaLinea s_line;

static unsigned long long s_released;

static int s_refuses;

static void record_released(const void *record)
{
    const CheckRecord *const released = record;
    s_released += released->mark;
}

void setUp(void)
{
    cli_unity_begun();
    s_released = 0ULL;
    s_refuses = 0;
    EMBED_CALL(undo_steps.begin, UndoStepsCfg, .steps = &s_steps, .size = EMBED_SIZEOF(CheckRecord),
               .owner = g_checks_owner, .released = record_released);
}

void tearDown(void)
{
    EMBED_CALL(undo_steps.end, UndoStepsCfg, .steps = &s_steps);
}

static int write_taken(const UndoWriteCfg *args)
{
    VerbaLinea *const line = args->context;
    mmgr_line_decimal(line, args->from.line, 1u);
    mmgr_line_ch(line, '-');
    mmgr_line_decimal(line, args->to.line, 1u);
    mmgr_line_ch(line, ':');
    mmgr_line_put_n(line, args->text, args->length);
    mmgr_line_ch(line, ';');
    return !s_refuses;
}

// The line `line` changed from `taken` to `put` at the time `now_ms`, as an edit of `type`: whether it joined
static int edited(unsigned long long line, const char *taken, const char *put, unsigned int type,
                  unsigned long long now_ms, int joins)
{
    int joined = 0;
    TEST_ASSERT_EQUAL_UINT(
        UNDO_DONE, EMBED_CALL(undo_steps.added, UndoStepsCfg, .steps = &s_steps, .record = &s_record,
                              .from = {line, 0ULL}, .to = {line + 1ULL, 0ULL}, .end = {line + 1ULL, 0ULL}, .put = put,
                              .put_length = cellul.len(&(CatenaFinitaCfg){.src = put, .cap = 64u}), .taken = taken,
                              .taken_length = cellul.len(&(CatenaFinitaCfg){.src = taken, .cap = 64u}), .type = type,
                              .joins = joins, .now_ms = now_ms, .join_ms = 1000ULL, .joined_out = &joined));
    return joined;
}

// the last step undone, or the next one redone, gives the answer `wanted` and the writes `writes`
static void assert_stepped(int redo, unsigned int wanted, const char *writes)
{
    s_line = (VerbaLinea){s_written, EMBED_SIZEOF(s_written), 0ULL};
    s_written[0] = '\0';
    const UndoStepsCfg args = {.steps = &s_steps, .record = &s_record, .write = write_taken, .context = &s_line};
    TEST_ASSERT_EQUAL_UINT(wanted, redo ? undo_step_redone(&args) : undo_step_undone(&args));
    (void)mmgr_line_finish(&s_line);
    TEST_ASSERT_EQUAL_STRING(writes, s_written);
}

void test_an_undo_gives_what_went_out_and_a_redo_what_came_in(void)
{
    TEST_ASSERT_FALSE(edited(3ULL, "old", "new", UNDO_ALONE, 0ULL, 0));
    assert_stepped(0, UNDO_DONE, "3-4:old;");
    assert_stepped(0, UNDO_NONE, "");
    assert_stepped(1, UNDO_DONE, "3-4:new;");
    assert_stepped(1, UNDO_NONE, "");
}

void test_one_step_goes_back_from_its_last_edit_and_forward_from_its_first(void)
{
    // a key that moves in time goes out of one line and into another
    TEST_ASSERT_FALSE(edited(5ULL, "key", "", UNDO_ALONE, 0ULL, 0));
    TEST_ASSERT_TRUE(edited(2ULL, "", "key", UNDO_ALONE, 0ULL, 1));
    TEST_ASSERT_EQUAL_UINT(1u, s_steps.steps);
    assert_stepped(0, UNDO_DONE, "2-3:;5-6:key;");
    assert_stepped(1, UNDO_DONE, "5-6:;2-3:key;");
}

void test_a_drag_is_one_step_with_no_bound_of_time(void)
{
    TEST_ASSERT_FALSE(edited(1ULL, "0", "1", UNDO_DRAG, 0ULL, 0));
    for (unsigned int at = 1u; at <= UNDO_STEP_EDITS; at += 1u)
    {
        TEST_ASSERT_TRUE(edited(1ULL, "1", "2", UNDO_DRAGGED, at * 5000ULL, 0));
    }
    TEST_ASSERT_EQUAL_UINT(1u, s_steps.steps);
    TEST_ASSERT_FALSE(edited(1ULL, "2", "3", UNDO_DRAG, 0ULL, 0));
    TEST_ASSERT_EQUAL_UINT(2u, s_steps.steps);
}

void test_edits_of_one_type_join_by_time(void)
{
    TEST_ASSERT_FALSE(edited(1ULL, "a", "b", 1u, 100ULL, 0));
    TEST_ASSERT_TRUE(edited(1ULL, "b", "c", 1u, 1100ULL, 0));
    TEST_ASSERT_FALSE(edited(1ULL, "c", "d", 1u, 2101ULL, 0));
    TEST_ASSERT_FALSE(edited(1ULL, "d", "e", 2u, 2102ULL, 0));
    TEST_ASSERT_FALSE(edited(1ULL, "e", "f", UNDO_ALONE, 2103ULL, 0));
    TEST_ASSERT_FALSE(edited(1ULL, "f", "g", UNDO_ALONE, 2104ULL, 0));
}

void test_a_refused_write_leaves_the_step(void)
{
    (void)edited(1ULL, "a", "b", UNDO_ALONE, 0ULL, 0);
    s_refuses = 1;
    assert_stepped(0, UNDO_REFUSED, "1-2:a;");
    s_refuses = 0;
    assert_stepped(0, UNDO_DONE, "1-2:a;");
}

void test_the_text_is_as_saved_only_at_the_step_of_its_save(void)
{
    TEST_ASSERT_FALSE(undo_steps_changed(&s_steps));
    (void)edited(1ULL, "a", "b", UNDO_ALONE, 0ULL, 0);
    TEST_ASSERT_TRUE(undo_steps_changed(&s_steps));
    assert_stepped(0, UNDO_DONE, "1-2:a;");
    TEST_ASSERT_FALSE(undo_steps_changed(&s_steps));
    assert_stepped(1, UNDO_DONE, "1-2:b;");
    EMBED_CALL(undo_steps.saved, UndoStepsCfg, .steps = &s_steps);
    TEST_ASSERT_FALSE(undo_steps_changed(&s_steps));
    // the step of the save goes as a new edit takes its place, and no undo comes back to it
    assert_stepped(0, UNDO_DONE, "1-2:a;");
    (void)edited(1ULL, "a", "c", UNDO_ALONE, 0ULL, 0);
    assert_stepped(0, UNDO_DONE, "1-2:a;");
    TEST_ASSERT_TRUE(undo_steps_changed(&s_steps));
}

void test_the_members_of_the_caller_stay_with_their_step(void)
{
    for (unsigned int at = 0u; at < 40u; at += 1u)
    {
        (void)edited(at, "a", "b", UNDO_ALONE, 0ULL, 0);
        TEST_ASSERT_EQUAL_UINT64(0ULL, s_record.mark);
        s_record.mark = 100ULL + at;
        EMBED_CALL(undo_steps.write, UndoStepsCfg, .steps = &s_steps, .at = at, .record_read = &s_record);
    }
    assert_stepped(0, UNDO_DONE, "39-40:a;");
    TEST_ASSERT_EQUAL_UINT64(139ULL, s_record.mark);
    EMBED_CALL(undo_steps.read, UndoStepsCfg, .steps = &s_steps, .at = 0u, .record = &s_record);
    TEST_ASSERT_EQUAL_UINT64(100ULL, s_record.mark);
    EMBED_CALL(undo_steps.cut, UndoStepsCfg, .steps = &s_steps, .at = 38u);
    TEST_ASSERT_EQUAL_UINT64(138ULL + 139ULL, s_released);
    TEST_ASSERT_EQUAL_UINT(38u, s_steps.done);
}

// the lines from `from` to before `to` changed under the undone steps, each line after them moved by `lines`
static int moved(unsigned long long from, unsigned long long to, unsigned long long lines, int moves)
{
    unsigned long long after[2] = {0ULL, 0ULL};
    return EMBED_CALL(undo_steps.moved, UndoStepsCfg, .steps = &s_steps, .from = {from, 0ULL}, .to = {to, 0ULL},
                      .lines = lines, .moves = moves, .from_out = &after[0], .to_out = &after[1]);
}

void test_a_step_goes_under_the_undone_steps(void)
{
    (void)edited(9ULL, "saved", "first", UNDO_ALONE, 0ULL, 0);
    EMBED_CALL(undo_steps.saved, UndoStepsCfg, .steps = &s_steps);
    (void)edited(1ULL, "a", "b", UNDO_ALONE, 0ULL, 0);
    (void)edited(8ULL, "c", "d", UNDO_ALONE, 0ULL, 0);
    assert_stepped(0, UNDO_DONE, "8-9:c;");
    assert_stepped(0, UNDO_DONE, "1-2:a;");
    // two lines go in at the line 4, between the lines of the two undone steps
    TEST_ASSERT_TRUE(moved(4ULL, 4ULL, 2ULL, 0));
    int joined = 0;
    TEST_ASSERT_EQUAL_UINT(UNDO_DONE, EMBED_CALL(undo_steps.added, UndoStepsCfg, .steps = &s_steps, .record = &s_record,
                                                 .from = {4ULL, 0ULL}, .to = {4ULL, 0ULL}, .end = {6ULL, 0ULL},
                                                 .put = "x", .put_length = 1ULL, .taken = "", .taken_length = 0ULL,
                                                 .type = UNDO_ALONE, .under = 1, .joined_out = &joined));
    TEST_ASSERT_TRUE(moved(4ULL, 4ULL, 2ULL, 1));
    EMBED_CALL(undo_steps.saved, UndoStepsCfg, .steps = &s_steps);
    TEST_ASSERT_EQUAL_UINT(4u, s_steps.steps);
    assert_stepped(1, UNDO_DONE, "1-2:b;");
    assert_stepped(1, UNDO_DONE, "10-11:d;");
    assert_stepped(1, UNDO_NONE, "");
    assert_stepped(0, UNDO_DONE, "10-11:c;");
    assert_stepped(0, UNDO_DONE, "1-2:a;");
    TEST_ASSERT_FALSE(undo_steps_changed(&s_steps));
    assert_stepped(0, UNDO_DONE, "4-6:;");
    assert_stepped(0, UNDO_DONE, "9-10:saved;");
}

void test_an_undone_edit_in_the_lines_of_the_change_stays(void)
{
    (void)edited(3ULL, "a", "b", UNDO_ALONE, 0ULL, 0);
    assert_stepped(0, UNDO_DONE, "3-4:a;");
    TEST_ASSERT_FALSE(moved(3ULL, 5ULL, 1ULL, 1));
    TEST_ASSERT_FALSE(moved(4ULL, 5ULL, 1ULL, 1));
    TEST_ASSERT_TRUE(moved(5ULL, 6ULL, 1ULL, 1));
    TEST_ASSERT_TRUE(moved(0ULL, 1ULL, 0ULL - 1ULL, 1));
    assert_stepped(1, UNDO_DONE, "2-3:b;");
}

void test_past_the_most_steps_the_oldest_goes(void)
{
    for (unsigned int at = 0u; at <= UNDO_STEPS_MOST; at += 1u)
    {
        (void)edited(at, "a", "b", UNDO_ALONE, 0ULL, 0);
    }
    TEST_ASSERT_EQUAL_UINT(UNDO_STEPS_MOST, s_steps.steps);
    TEST_ASSERT_TRUE(s_steps.save_point_lost);
    assert_stepped(0, UNDO_DONE, "4096-4097:a;");
}
