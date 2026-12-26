// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// edit_steps.c: the steps that undo and redo go back and forth through (edit_steps.h). The steps and the bytes of their
// edits grow and last longer than a call. Thus each is on the movable tier, a table beside a text, as the written
// records of a .krep file are (krep_records/rows.c). An undo and a redo read the bytes of one step into one cell of the
// temporary tier, and give it back before they return.
//
// The bytes of an edit are its record, its head, what it put in and what it took out, and last their count again. Thus
// a walk goes both ways. Each part ends at 8 bytes, and a 0 byte follows what the edit put in and what it took out.
//
// The more state of a step is a record among its edits, with STEPS_MORE in place of the size of a head. A walk passes
// over it, and a later record takes its place
#include "edit_steps.h"

#include "memoria_operor/memoria_operor.h"

// the most bytes of the edits of one text or one file
#define STEPS_BYTES (1ULL << 30u)
// the size of the head in the record of a more state, which no edit has
#define STEPS_MORE (~0ULL)

// the record of an edit: the bytes of its head, of what it put in, of what it took out, and of the whole edit
typedef struct
{
    unsigned long long head;
    unsigned long long put;
    unsigned long long taken;
    unsigned long long whole;
} EditStepsEdit;

// the bytes of a part of `size` bytes, up to 8
static unsigned long long part_bytes(unsigned long long size)
{
    return (size + 7ULL) & ~7ULL;
}

// The place of the step `at` in the table. The places go round once the table is at its max
static unsigned long long step_place(const EditSteps *steps, unsigned int at)
{
    return ((unsigned long long)steps->front + at) % EDIT_STEPS_MOST;
}

// the step at `at`, which is zeros where the table does not read
static EditStep step_read(const EditSteps *steps, unsigned int at)
{
    EditStep step;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &step, .val = 0, .bytes = sizeof(step));
    (void)platform_array_read(&steps->list, step_place(steps, at), &step);
    return step;
}

// a save point in the step `step` lost as the step goes
static void step_released(EditSteps *steps, const EditStep *step)
{
    const int saved = (steps->save_point >= step->first) && (steps->save_point <= step->last);
    const int saving = (steps->saving_point >= step->first) && (steps->saving_point <= step->last);
    steps->save_point_lost = steps->save_point_lost || saved;
    steps->saving_point_lost = steps->saving_point_lost || saving;
}

void edit_steps_cut(const EditStepsCfg *args)
{
    EditSteps *const steps = args->steps;
    if (args->from >= steps->steps)
    {
        return;
    }
    const EditStep first = step_read(steps, args->from);
    for (unsigned int at = args->from; at < steps->steps; at += 1u)
    {
        const EditStep step = step_read(steps, at);
        step_released(steps, &step);
    }
    platform_text_cut(&steps->bytes, first.from - steps->base);
    steps->steps = args->from;
    steps->done = (steps->done < steps->steps) ? steps->done : steps->steps;
}

void edit_steps_released(const EditStepsCfg *args)
{
    EditSteps *const steps = args->steps;
    EMBED_CALL(edit_steps_cut, EditStepsCfg, .steps = steps, .owner = args->owner, .from = 0u);
    if (steps->begun)
    {
        platform_array_ended(&steps->list);
        platform_text_ended(&steps->bytes);
    }
    EMBED_CALL(memor.set, MemoriaCfg, .dst = steps, .val = 0, .bytes = sizeof(*steps));
}

// The bytes before the oldest step taken out, once they are over half of the text. The bytes that stay go through one
// cell of the temporary tier. With no cell they wait for the next step
static void steps_front_cut(EditSteps *steps, const CellOwner *owner)
{
    const unsigned long long size = platform_text_size(&steps->bytes);
    const unsigned long long dead = step_read(steps, 0u).from - steps->base;
    if ((2ULL * dead) <= size)
    {
        return;
    }
    const unsigned long long held = size - dead;
    // the text is at most STEPS_BYTES, which a size holds
    char *const cell = (char *)g_platform_guard->temporary_buf_alloc((size_t)held + 1u, owner);
    if (cell == NULL)
    {
        return;
    }
    if (platform_text_read(&steps->bytes, dead, cell, held))
    {
        platform_text_reset(&steps->bytes);
        (void)mmgr_line_put_n(&steps->bytes.line, cell, (size_t)held);
        steps->base += dead;
    }
    g_platform_guard->buf_release(cell, owner);
}

// Room for one more step: the oldest step goes where the table is at its max. A save point at the file as it opened
// goes with it. 1, or 0 where the table cannot grow
static int steps_room(EditSteps *steps, const CellOwner *owner)
{
    if (steps->steps == EDIT_STEPS_MOST)
    {
        const EditStep oldest = step_read(steps, 0u);
        step_released(steps, &oldest);
        steps->save_point_lost = steps->save_point_lost || (steps->save_point == 0ULL);
        steps->saving_point_lost = steps->saving_point_lost || (steps->saving_point == 0ULL);
        steps->front = (steps->front + 1u) % EDIT_STEPS_MOST;
        steps->steps -= 1u;
        steps->done -= 1u;
        steps_front_cut(steps, owner);
    }
    const unsigned long long place = step_place(steps, steps->steps);
    return (place < steps->list.count) || platform_array_counted(&steps->list, place + 1ULL);
}

// a part of `size` bytes at `bytes` on the line, with 0 bytes after it up to `whole` bytes
static void part_put(VerbaLinea *line, const void *bytes, unsigned long long size, unsigned long long whole)
{
    static const char s_zeros[8] = {0};
    if (size != 0ULL)
    {
        (void)mmgr_line_put_n(line, (const char *)bytes, (size_t)size);
    }
    // a part has 8 bytes of zeros after it at most
    (void)mmgr_line_put_n(line, s_zeros, (size_t)(whole - size));
}

// The edit of `args` put after the edits before it. The answer is its bytes, or 0 where the text has no room. The text
// is then as it was
static unsigned long long edit_put(const EditStepsCfg *args)
{
    PlatformText *const text = &args->steps->bytes;
    const unsigned long long before = platform_text_size(text);
    const unsigned long long head = part_bytes(args->head_size);
    const unsigned long long put = part_bytes(args->put_size + 1ULL);
    const unsigned long long taken = part_bytes(args->taken_size + 1ULL);
    const EditStepsEdit edit = {args->head_size, args->put_size, args->taken_size,
                                sizeof(EditStepsEdit) + head + put + taken + sizeof(unsigned long long)};
    part_put(&text->line, &edit, sizeof(edit), sizeof(edit));
    part_put(&text->line, args->head, args->head_size, head);
    part_put(&text->line, args->put, args->put_size, put);
    part_put(&text->line, args->taken, args->taken_size, taken);
    part_put(&text->line, &edit.whole, sizeof(edit.whole), sizeof(edit.whole));
    if (mmgr_line_ok(&text->line) && (platform_text_size(text) == (before + edit.whole)))
    {
        return edit.whole;
    }
    platform_text_cut(text, before);
    return 0ULL;
}

unsigned int edit_steps_added(const EditStepsCfg *args)
{
    EditSteps *const steps = args->steps;
    if (!steps->begun)
    {
        const unsigned int place = platform_owner_place(args->owner);
        platform_array_begun(&steps->list, sizeof(EditStep), place, PLATFORM_TIER_MOVABLE);
        platform_text_begun(&steps->bytes, STEPS_BYTES, place, PLATFORM_TIER_MOVABLE);
        steps->begun = 1;
    }
    EMBED_CALL(edit_steps_cut, EditStepsCfg, .steps = steps, .owner = args->owner, .from = steps->done);
    EditStep step;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &step, .val = 0, .bytes = sizeof(step));
    if (steps->steps != 0u)
    {
        step = step_read(steps, steps->steps - 1u);
    }
    const unsigned int type = args->type;
    const int dragged =
        (type == EDIT_STEPS_DRAGGED) && ((step.type == EDIT_STEPS_DRAG) || (step.type == EDIT_STEPS_DRAGGED));
    const int typed = (type != EDIT_STEPS_ALONE) && (type != EDIT_STEPS_DRAG) && (step.type == type) &&
                      ((args->now_ms - step.at_ms) <= args->join_ms) && (step.edits < EDIT_STEPS_EDITS);
    const int joined = (steps->steps != 0u) && (args->joins || dragged || typed);
    if (args->joined_out != NULL)
    {
        *args->joined_out = joined;
    }
    if (!joined && !steps_room(steps, args->owner))
    {
        return EDIT_STEPS_NO_STEP;
    }
    const unsigned long long from = steps->base + platform_text_size(&steps->bytes);
    const unsigned long long whole = edit_put(args);
    if (whole == 0ULL)
    {
        return EDIT_STEPS_NO_EDIT;
    }
    steps->numbers += 1ULL;
    if (!joined)
    {
        EMBED_CALL(memor.set, MemoriaCfg, .dst = &step, .val = 0, .bytes = sizeof(step));
        step.type = type;
        step.from = from;
        step.first = steps->numbers;
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = step.before, .src = args->state, .bytes = sizeof(step.before));
        steps->steps += 1u;
    }
    step.size += whole;
    step.last = steps->numbers;
    step.edits += 1u;
    step.at_ms = args->now_ms;
    steps->done = steps->steps;
    (void)platform_array_written(&steps->list, step_place(steps, steps->steps - 1u), &step);
    return EDIT_STEPS_ADDED;
}

// The edits of `step` in the cell `cell` given to the write of `args`. Where `redone` is 1 they go from the first on,
// with what each put in. Else they go from the last back, with what each took out. 1, or 0 where a write refuses
static int step_walked(const EditStepsCfg *args, const EditStep *step, const char *cell, int redone)
{
    unsigned long long at = redone ? 0ULL : step->size;
    int written = 1;
    while (written && (redone ? (at < step->size) : (at > 0ULL)))
    {
        EditStepsEdit edit;
        if (!redone)
        {
            unsigned long long whole = 0ULL;
            EMBED_CALL(memor.cpy, MemoriaCfg, .dst = &whole, .src = cell + at - sizeof(whole), .bytes = sizeof(whole));
            at -= whole;
        }
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = &edit, .src = cell + at, .bytes = sizeof(edit));
        if (edit.head == STEPS_MORE)
        {
            at += redone ? edit.whole : 0ULL;
            continue;
        }
        const char *const head = cell + at + sizeof(edit);
        const char *const put = head + part_bytes(edit.head);
        const char *const taken = put + part_bytes(edit.put + 1ULL);
        written = args->write(&(EditStepsWriteCfg){.head = head,
                                                   .bytes = redone ? put : taken,
                                                   .size = redone ? edit.put : edit.taken,
                                                   .redone = redone,
                                                   .context = args->context});
        at += redone ? edit.whole : 0ULL;
    }
    return written;
}

// The step at `at` read whole into one cell and walked. The step goes into `step_out`. 1, or 0 with `refused_out` 1
// where no cell is there or a write refuses
static int step_written(const EditStepsCfg *args, unsigned int at, int redone)
{
    const EditSteps *const steps = args->steps;
    const EditStep step = step_read(steps, at);
    // a step is a part of a text of STEPS_BYTES at most, which a size holds
    char *const cell = (char *)g_platform_guard->temporary_buf_alloc((size_t)step.size + 1u, args->owner);
    const int written = (cell != NULL) && platform_text_read(&steps->bytes, step.from - steps->base, cell, step.size) &&
                        step_walked(args, &step, cell, redone);
    if (cell != NULL)
    {
        g_platform_guard->buf_release(cell, args->owner);
    }
    *args->step_out = step;
    *args->refused_out = !written;
    return written;
}

int edit_steps_undone(const EditStepsCfg *args)
{
    *args->refused_out = 0;
    if ((args->steps->done == 0u) || !step_written(args, args->steps->done - 1u, 0))
    {
        return 0;
    }
    args->steps->done -= 1u;
    return 1;
}

int edit_steps_redone(const EditStepsCfg *args)
{
    *args->refused_out = 0;
    if ((args->steps->done >= args->steps->steps) || !step_written(args, args->steps->done, 1))
    {
        return 0;
    }
    args->steps->done += 1u;
    return 1;
}

int edit_steps_last(const EditStepsCfg *args)
{
    if (args->steps_read->done == 0u)
    {
        return 0;
    }
    *args->step_out = step_read(args->steps_read, args->steps_read->done - 1u);
    return 1;
}

int edit_steps_last_put(const EditStepsCfg *args)
{
    EditSteps *const steps = args->steps;
    return (steps->done != 0u) && platform_array_written(&steps->list, step_place(steps, steps->done - 1u), args->step);
}

int edit_steps_more_put(const EditStepsCfg *args)
{
    EditSteps *const steps = args->steps;
    if ((steps->done == 0u) || (steps->done != steps->steps))
    {
        return 0;
    }
    EditStep step = step_read(steps, steps->done - 1u);
    step.more_size = 0ULL;
    step.more_before = 0u;
    step.more_after = 0u;
    int kept = 1;
    if (args->put_size != 0ULL)
    {
        PlatformText *const text = &steps->bytes;
        const unsigned long long before = platform_text_size(text);
        const unsigned long long part = part_bytes(args->put_size);
        const EditStepsEdit record = {STEPS_MORE, args->put_size, 0ULL,
                                      sizeof(EditStepsEdit) + part + sizeof(unsigned long long)};
        part_put(&text->line, &record, sizeof(record), sizeof(record));
        part_put(&text->line, args->put, args->put_size, part);
        part_put(&text->line, &record.whole, sizeof(record.whole), sizeof(record.whole));
        kept = mmgr_line_ok(&text->line) && (platform_text_size(text) == (before + record.whole));
        if (kept)
        {
            step.more_at = steps->base + before + sizeof(record);
            step.more_size = args->put_size;
            step.more_before = args->more_before;
            step.more_after = args->more_after;
            step.size += record.whole;
        }
        else
        {
            platform_text_cut(text, before);
        }
    }
    return platform_array_written(&steps->list, step_place(steps, steps->done - 1u), &step) && kept;
}

int edit_steps_more_read(const EditStepsCfg *args)
{
    const EditStep *const step = args->step;
    const int inside =
        (args->taken_size <= step->more_size) && (args->more_from <= (step->more_size - args->taken_size));
    return inside &&
           platform_text_read(&args->steps_read->bytes, step->more_at - args->steps_read->base + args->more_from,
                              args->more_out, args->taken_size);
}

// the number of the last edit of the last step done, 0 for the file as it opened
static unsigned long long steps_point(const EditSteps *steps)
{
    return (steps->done != 0u) ? step_read(steps, steps->done - 1u).last : 0ULL;
}

int edit_steps_changed(const EditStepsCfg *args)
{
    return args->steps_read->save_point_lost || (steps_point(args->steps_read) != args->steps_read->save_point);
}

void edit_steps_saved(const EditStepsCfg *args)
{
    args->steps->save_point = args->lost ? args->steps->save_point : steps_point(args->steps);
    args->steps->save_point_lost = args->lost ? 1 : 0;
}

void edit_steps_saving(const EditStepsCfg *args)
{
    args->steps->saving_point = steps_point(args->steps);
    args->steps->saving_point_lost = 0;
}

void edit_steps_saving_ended(const EditStepsCfg *args)
{
    args->steps->save_point = args->steps->saving_point;
    args->steps->save_point_lost = args->steps->saving_point_lost;
}
