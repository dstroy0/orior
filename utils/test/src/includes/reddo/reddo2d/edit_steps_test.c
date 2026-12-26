// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// edit_steps_test.c: the check of the steps of undo and redo (includes/base/edit_steps). The edits of the check are
// writes of one number in a row of numbers. No text is in them. A step takes back each write of its own, a drag is
// one step, and an edit after an undo drops the steps undone. The save point goes with the step that holds it
#include "../../../../../../includes/base/edit_steps/edit_steps.c"
#include "../../../../../../includes/platform/platform.h"
#include "../../../ui/cli/cli_check.h"

// the numbers that the edits write, and the type of the caller for an edit that joins by its time
#define CHECK_NUMBERS 4u
#define CHECK_TYPED 1u
#define CHECK_JOIN_MS 1000ULL

static double s_numbers[CHECK_NUMBERS];
static EditSteps s_steps;
static unsigned long long s_now;
// the write that the check refuses, counted down, and 0 for none
static unsigned int s_refuse;

// a write of an undo or a redo: the number at the place of the head takes the bytes
static int number_write(const EditStepsWriteCfg *args)
{
    if (s_refuse != 0u)
    {
        s_refuse -= 1u;
        if (s_refuse == 0u)
        {
            return 0;
        }
    }
    unsigned int at = 0u;
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = &at, .src = args->head, .bytes = sizeof(at));
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = &s_numbers[at], .src = args->bytes, .bytes = sizeof(double));
    return args->size == sizeof(double);
}

// the number at `at` set to `number` as an edit of `type`: the answer of the steps
static unsigned int number_set(unsigned int at, double number, unsigned int type)
{
    const double had = s_numbers[at];
    const unsigned long long state[EDIT_STEPS_STATE] = {at, 0ULL, 0ULL, 0ULL};
    s_numbers[at] = number;
    // the bytes of a number go in as they are
    return EMBED_CALL(edit_steps.added, EditStepsCfg, .steps = &s_steps, .owner = g_view_owner, .type = type,
                      .now_ms = s_now, .join_ms = CHECK_JOIN_MS, .head = &at, .head_size = sizeof(at),
                      .put = (const char *)&number, .put_size = sizeof(number), .taken = (const char *)&had,
                      .taken_size = sizeof(had), .state = state);
}

static int stepped(int redone, EditStep *step, int *refused)
{
    const EditStepsCfg args = {
        .steps = &s_steps, .owner = g_view_owner, .write = number_write, .step_out = step, .refused_out = refused};
    return redone ? edit_steps.redone(&args) : edit_steps.undone(&args);
}

static int undone(void)
{
    EditStep step;
    int refused = 0;
    return stepped(0, &step, &refused);
}

static int redone(void)
{
    EditStep step;
    int refused = 0;
    return stepped(1, &step, &refused);
}

static int changed(void)
{
    return EMBED_CALL(edit_steps.changed, EditStepsCfg, .steps_read = &s_steps);
}

static void saved(void)
{
    EMBED_CALL(edit_steps.saved, EditStepsCfg, .steps = &s_steps);
}

// the steps and the numbers as a file that just opened has them
static void opened(void)
{
    EMBED_CALL(edit_steps.released, EditStepsCfg, .steps = &s_steps, .owner = g_view_owner);
    EMBED_CALL(memor.set, MemoriaCfg, .dst = s_numbers, .val = 0, .bytes = sizeof(s_numbers));
}

static void steps_checked(void)
{
    opened();
    cli_check(!undone() && !redone() && !changed(), "a file that just opened has no step");
    (void)number_set(0u, 1.0, EDIT_STEPS_ALONE);
    (void)number_set(1u, 2.0, EDIT_STEPS_ALONE);
    cli_check(undone() && (s_numbers[0] == 1.0) && (s_numbers[1] == 0.0), "an undo takes back the last step alone");
    cli_check(redone() && (s_numbers[1] == 2.0) && !redone(), "a redo does it again");
    (void)undone();
    (void)undone();
    (void)number_set(2u, 3.0, EDIT_STEPS_ALONE);
    cli_check((s_steps.steps == 1u) && !redone() && undone() && (s_numbers[2] == 0.0),
              "an edit after an undo drops the steps undone");
    EditStep step;
    int refused = 0;
    (void)number_set(3u, 4.0, EDIT_STEPS_ALONE);
    cli_check(stepped(0, &step, &refused) && (step.before[0] == 3ULL) && !refused,
              "a step gives back the state of its caller");
}

static void joins_checked(void)
{
    opened();
    (void)number_set(0u, 1.0, EDIT_STEPS_DRAG);
    for (unsigned int move = 0u; move < (2u * EDIT_STEPS_EDITS); move += 1u)
    {
        s_now += 2ULL * CHECK_JOIN_MS;
        (void)number_set(0u, 2.0 + (double)move, EDIT_STEPS_DRAGGED);
    }
    cli_check((s_steps.steps == 1u) && undone() && (s_numbers[0] == 0.0), "a drag of any length is one step");
    cli_check(redone() && (s_numbers[0] == (1.0 + (2.0 * EDIT_STEPS_EDITS))), "a redo ends where the drag ended");
    (void)number_set(0u, 1.0, EDIT_STEPS_DRAG);
    cli_check(s_steps.steps == 2u, "a new drag begins a step");
    opened();
    (void)number_set(0u, 1.0, CHECK_TYPED);
    s_now += CHECK_JOIN_MS;
    (void)number_set(1u, 1.0, CHECK_TYPED);
    cli_check(s_steps.steps == 1u, "two edits of one type join inside their time");
    s_now += CHECK_JOIN_MS + 1ULL;
    (void)number_set(2u, 1.0, CHECK_TYPED);
    (void)number_set(3u, 1.0, CHECK_TYPED + 1u);
    cli_check(s_steps.steps == 3u, "a later edit and an edit of another type begin a step");
    cli_check(undone() && undone() && undone() && (s_numbers[0] == 0.0) && (s_numbers[1] == 0.0),
              "an undo takes back each edit of a step");
}

static void saves_checked(void)
{
    opened();
    (void)number_set(0u, 1.0, EDIT_STEPS_ALONE);
    cli_check(changed(), "an edit changes the file");
    saved();
    cli_check(!changed() && undone() && changed() && redone() && !changed(),
              "the file is as saved again where a redo comes back to the save");
    (void)undone();
    (void)number_set(0u, 1.0, EDIT_STEPS_ALONE);
    (void)undone();
    cli_check(changed(), "a save point in a step that goes is lost");
    saved();
    cli_check(!changed(), "a save puts the point again");
    EMBED_CALL(edit_steps.saving, EditStepsCfg, .steps = &s_steps);
    (void)number_set(0u, 5.0, EDIT_STEPS_ALONE);
    EMBED_CALL(edit_steps.saving_ended, EditStepsCfg, .steps = &s_steps);
    cli_check(changed() && undone() && !changed(), "a save that goes on keeps the point where it began");
}

static void bounds_checked(void)
{
    opened();
    int whole = 1;
    for (unsigned int edit = 0u; edit <= EDIT_STEPS_MOST; edit += 1u)
    {
        whole = whole && (number_set(0u, 1.0 + (double)edit, EDIT_STEPS_ALONE) == EDIT_STEPS_ADDED);
    }
    cli_check(whole && (s_steps.steps == EDIT_STEPS_MOST), "the steps stay at their max");
    unsigned int back = 0u;
    while (undone())
    {
        back += 1u;
    }
    cli_check((back == EDIT_STEPS_MOST) && (s_numbers[0] == 1.0) && changed(),
              "the oldest step goes, and the file as it opened with it");
}

static void states_checked(void)
{
    static const char s_first[] = "first";
    static const char s_second[] = "the second state";
    char read[sizeof(s_second)] = {0};
    EditStep step;
    int refused = 0;
    opened();
    (void)number_set(0u, 1.0, EDIT_STEPS_DRAG);
    const int first = EMBED_CALL(edit_steps.more_put, EditStepsCfg, .steps = &s_steps, .put = s_first,
                                 .put_size = sizeof(s_first), .more_before = 1u, .more_after = 2u);
    (void)number_set(0u, 2.0, EDIT_STEPS_DRAGGED);
    const int second = EMBED_CALL(edit_steps.more_put, EditStepsCfg, .steps = &s_steps, .put = s_second,
                                  .put_size = sizeof(s_second), .more_before = 3u, .more_after = 4u);
    cli_check(first && second && stepped(0, &step, &refused) && (s_numbers[0] == 0.0),
              "an undo passes over the more states between the edits");
    cli_check((step.more_before == 3u) && (step.more_after == 4u) &&
                  EMBED_CALL(edit_steps.more_read, EditStepsCfg, .steps_read = &s_steps, .step = &step,
                             .taken_size = sizeof(s_second), .more_out = read) &&
                  EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = read, .other = s_second, .cap = sizeof(read)),
              "a step gives back its last more state");
    cli_check(redone() && (s_numbers[0] == 2.0), "a redo passes over them too");
    cli_check(!EMBED_CALL(edit_steps.more_read, EditStepsCfg, .steps_read = &s_steps, .step = &step, .more_from = 1ULL,
                          .taken_size = sizeof(s_second), .more_out = read),
              "a read past the more state is a refusal");
}

static void refusals_checked(void)
{
    opened();
    (void)number_set(0u, 1.0, EDIT_STEPS_ALONE);
    EditStep step;
    int refused = 0;
    s_refuse = 1u;
    cli_check(!stepped(0, &step, &refused) && refused && (s_steps.done == 1u), "a write that refuses leaves its step");
    cli_check(undone() && (s_numbers[0] == 0.0), "the step goes back once the write goes");
    opened();
    cli_check(!s_steps.begun && (s_steps.list.movable == NULL) && (s_steps.steps == 0u), "a release leaves no step");
}

int program_main(int word_count, char **words)
{
    (void)word_count;
    (void)words;
    (void)pool_made(POOL_BYTES);
    steps_checked();
    joins_checked();
    saves_checked();
    bounds_checked();
    states_checked();
    refusals_checked();
    return cli_on_check();
}
