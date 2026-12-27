// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// undo_steps.c: the calls of undo_steps.h. Each edit is in one movable cell, and each names the edits before and after
// it in its step
#include "undo_steps.h"
#include "../../platform/platform_pool.h"
#include "memoria_operor/memoria_operor.h"

// the steps that the cell of the steps holds when the first edit takes it. It doubles from there up to UNDO_STEPS_MOST
#define UNDO_STEPS_FIRST 16u

// An edit as its step keeps it, one movable cell with its texts after it. It holds the span it replaced, and where the
// text it put in ends. Then the lengths of that text and of the text it took out, and the step's edits before and
// after it. The text put in follows the record, with its zero, and the text taken out follows that
typedef struct
{
    Position from;
    Position to;
    Position end;
    unsigned long long put_length;
    unsigned long long taken_length;
    const CarcerMovableEntry *before;
    const CarcerMovableEntry *after;
} UndoEdit;

// a record of a step on the stack, with room for the members of the caller
typedef union {
    UndoStep step;
    unsigned long long words[UNDO_RECORD_WORDS];
} UndoRecord;

typedef struct
{
    const UndoSteps *steps;
    const CarcerMovableEntry *entry;
    const UndoEdit *edit;
    int put;
} UndoCtx;

void undo_steps_begin(const UndoStepsCfg *args)
{
    memor.set(&(MemoriaCfg){.dst = args->steps, .val = 0, .bytes = EMBED_SIZEOF(*args->steps)});
    args->steps->record = args->size;
    args->steps->owner = args->owner;
    args->steps->released = args->released;
    args->steps->moved = args->moved;
}

void undo_step_read(const UndoStepsCfg *args)
{
    const unsigned long long bytes = args->steps->record;
    memor.set(&(MemoriaCfg){.dst = args->record, .val = 0, .bytes = bytes});
    (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){
        .cell = args->steps->step, .offset = args->at * bytes, .dst = args->record, .bytes = bytes});
}

void undo_step_write(const UndoStepsCfg *args)
{
    const unsigned long long bytes = args->steps->record;
    (void)g_platform_guard->movable_buf_write(&(CarcerMovableCfg){
        .cell = args->steps->step, .offset = args->at * bytes, .src = args->record_read, .bytes = bytes});
}

// the edit in the cell `entry`, without its texts
static UndoEdit edit_read(const CarcerMovableEntry *entry)
{
    UndoEdit edit = {0};
    (void)g_platform_guard->movable_buf_read(
        &(CarcerMovableCfg){.cell = entry, .offset = 0ULL, .dst = &edit, .bytes = EMBED_SIZEOF(edit)});
    return edit;
}

// the edits of the step at `at` given back, their cells released from the first to the last. A save point among them
// goes, and the caller gives back its own members
static void step_released(const UndoStepsCfg *args)
{
    UndoSteps *const steps = args->steps;
    UndoRecord record;
    EMBED_CALL(undo_steps.read, UndoStepsCfg, .steps = steps, .at = args->at, .record = &record);
    for (const CarcerMovableEntry *entry = record.step.first; entry != EMBED_NULL;)
    {
        const UndoEdit edit = edit_read(entry);
        steps->save_point_lost = steps->save_point_lost || (entry == steps->save_point);
        steps->saving_point_lost = steps->saving_point_lost || (entry == steps->saving_point);
        (void)g_platform_guard->movable_buf_release(entry, steps->owner);
        entry = edit.after;
    }
    if (steps->released != EMBED_NULL)
    {
        steps->released(&record);
    }
}

void undo_steps_cut(const UndoStepsCfg *args)
{
    UndoSteps *const steps = args->steps;
    for (unsigned int at = args->at; at < steps->steps; at += 1u)
    {
        EMBED_CALL(step_released, UndoStepsCfg, .steps = steps, .at = at);
    }
    steps->steps = (args->at < steps->steps) ? args->at : steps->steps;
    steps->done = (steps->done < steps->steps) ? steps->done : steps->steps;
}

void undo_steps_end(const UndoStepsCfg *args)
{
    UndoSteps *const steps = args->steps;
    EMBED_CALL(undo_steps.cut, UndoStepsCfg, .steps = steps, .at = 0u);
    (void)g_platform_guard->movable_buf_release(steps->step, steps->owner);
    steps->step = EMBED_NULL;
    steps->steps_capacity = 0u;
}

// This function makes room in the steps' cell for one more step. It gives 1, or 0 where it cannot take a cell. The cell
// starts at UNDO_STEPS_FIRST steps and doubles when it is full, up to UNDO_STEPS_MOST. A step on the stack carries
// each step to the new cell, and then the old cell goes back. At UNDO_STEPS_MOST, the oldest step goes and the steps
// after it move down. A save point at the text as it opened goes with the oldest step.
static int steps_room(UndoSteps *steps)
{
    UndoRecord record;
    if ((steps->steps == steps->steps_capacity) && (steps->steps_capacity < UNDO_STEPS_MOST))
    {
        const unsigned int doubled = (steps->steps_capacity == 0u) ? UNDO_STEPS_FIRST : (steps->steps_capacity * 2u);
        const unsigned int capacity = (doubled < UNDO_STEPS_MOST) ? doubled : UNDO_STEPS_MOST;
        const unsigned long long bytes = steps->record;
        const CarcerMovableEntry *const grown =
            g_platform_guard->movable_buf_alloc((embed_word)(capacity * bytes), steps->owner);
        if (grown == EMBED_NULL)
        {
            return 0;
        }
        for (unsigned int at = 0u; at < steps->steps; at += 1u)
        {
            EMBED_CALL(undo_steps.read, UndoStepsCfg, .steps = steps, .at = at, .record = &record);
            (void)g_platform_guard->movable_buf_write(
                &(CarcerMovableCfg){.cell = grown, .offset = at * bytes, .src = &record, .bytes = bytes});
        }
        (void)g_platform_guard->movable_buf_release(steps->step, steps->owner);
        steps->step = grown;
        steps->steps_capacity = capacity;
    }
    if (steps->steps < UNDO_STEPS_MOST)
    {
        return 1;
    }
    steps->save_point_lost = steps->save_point_lost || (steps->save_point == EMBED_NULL);
    steps->saving_point_lost = steps->saving_point_lost || (steps->saving_point == EMBED_NULL);
    EMBED_CALL(step_released, UndoStepsCfg, .steps = steps, .at = 0u);
    for (unsigned int at = 1u; at < steps->steps; at += 1u)
    {
        EMBED_CALL(undo_steps.read, UndoStepsCfg, .steps = steps, .at = at, .record = &record);
        EMBED_CALL(undo_steps.write, UndoStepsCfg, .steps = steps, .at = at - 1u, .record_read = &record);
    }
    steps->steps -= 1u;
    steps->done -= 1u;
    return 1;
}

// The edit made, published as its step keeps it. It is a movable cell of the record, the text put in and the text
// taken out, each with its zero. The edit before it is `before`. Returns the cell, or EMBED_NULL where no cell is there
static const CarcerMovableEntry *edit_published(const UndoStepsCfg *args, const CarcerMovableEntry *before)
{
    const UndoEdit edit = {args->from, args->to, args->end, args->put_length, args->taken_length, before, EMBED_NULL};
    const unsigned long long put_at = EMBED_SIZEOF(edit);
    const unsigned long long taken_at = put_at + args->put_length + 1ULL;
    const CarcerMovableEntry *const cell =
        g_platform_guard->movable_buf_alloc((embed_word)(taken_at + args->taken_length + 1ULL), args->steps->owner);
    if (cell == EMBED_NULL)
    {
        return EMBED_NULL;
    }
    (void)g_platform_guard->movable_buf_write(
        &(CarcerMovableCfg){.cell = cell, .offset = 0ULL, .src = &edit, .bytes = EMBED_SIZEOF(edit)});
    (void)g_platform_guard->movable_buf_write(
        &(CarcerMovableCfg){.cell = cell, .offset = put_at, .src = args->put, .bytes = args->put_length + 1ULL});
    (void)g_platform_guard->movable_buf_write(
        &(CarcerMovableCfg){.cell = cell, .offset = taken_at, .src = args->taken, .bytes = args->taken_length + 1ULL});
    return cell;
}

unsigned int undo_edit_added(const UndoStepsCfg *args)
{
    UndoSteps *const steps = args->steps;
    const unsigned int type = args->type;
    UndoStep *const step = args->record;
    if (!args->under)
    {
        EMBED_CALL(undo_steps.cut, UndoStepsCfg, .steps = steps, .at = steps->done);
    }
    memor.set(&(MemoriaCfg){.dst = args->record, .val = 0, .bytes = steps->record});
    if (!args->under && (steps->steps != 0u))
    {
        EMBED_CALL(undo_steps.read, UndoStepsCfg, .steps = steps, .at = steps->steps - 1u, .record = args->record);
    }
    const int dragged = (type == UNDO_DRAGGED) && ((step->type == UNDO_DRAG) || (step->type == UNDO_DRAGGED));
    const int typed = (type != UNDO_ALONE) && (type != UNDO_DRAG) && (step->type == type) &&
                      ((args->now_ms - step->at_ms) <= args->join_ms) && (step->edits < UNDO_STEP_EDITS);
    const int joined = !args->under && (steps->steps != 0u) && (args->joins || dragged || typed);
    *args->joined_out = joined;
    // the oldest of a full table can be an undone step, which must stay
    if ((args->under && (steps->steps == UNDO_STEPS_MOST)) || (!joined && !steps_room(steps)))
    {
        return UNDO_NO_STEP;
    }
    const CarcerMovableEntry *const kept = edit_published(args, joined ? step->last : EMBED_NULL);
    if (kept == EMBED_NULL)
    {
        return UNDO_NO_EDIT;
    }
    if (!joined)
    {
        memor.set(&(MemoriaCfg){.dst = args->record, .val = 0, .bytes = steps->record});
        step->type = type;
        for (unsigned int at = steps->steps; at > steps->done; at -= 1u)
        {
            UndoRecord record;
            EMBED_CALL(undo_steps.read, UndoStepsCfg, .steps = steps, .at = at - 1u, .record = &record);
            EMBED_CALL(undo_steps.write, UndoStepsCfg, .steps = steps, .at = at, .record_read = &record);
        }
        steps->steps += 1u;
        steps->done += 1u;
    }
    if (step->last != EMBED_NULL)
    {
        UndoEdit last = edit_read(step->last);
        last.after = kept;
        (void)g_platform_guard->movable_buf_write(
            &(CarcerMovableCfg){.cell = step->last, .offset = 0ULL, .src = &last, .bytes = EMBED_SIZEOF(last)});
    }
    step->first = (step->first != EMBED_NULL) ? step->first : kept;
    step->last = kept;
    step->edits += 1u;
    step->at_ms = args->now_ms;
    EMBED_CALL(undo_steps.write, UndoStepsCfg, .steps = steps, .at = steps->done - 1u, .record_read = args->record);
    return UNDO_DONE;
}

int undo_steps_moved(const UndoStepsCfg *args)
{
    UndoSteps *const steps = args->steps;
    // the lines of the change, as each edit before leaves them
    unsigned long long from = args->from.line;
    unsigned long long to = args->to.line;
    for (unsigned int at = steps->done; at < steps->steps; at += 1u)
    {
        UndoRecord record;
        EMBED_CALL(undo_steps.read, UndoStepsCfg, .steps = steps, .at = at, .record = &record);
        const unsigned long long before = to;
        for (const CarcerMovableEntry *entry = record.step.first; entry != EMBED_NULL;)
        {
            UndoEdit edit = edit_read(entry);
            const CarcerMovableEntry *const next = edit.after;
            if (edit.to.line < from)
            {
                // the edit is before the change, and it moves the change
                from += edit.end.line - edit.to.line;
                to += edit.end.line - edit.to.line;
            }
            else if (edit.from.line < to)
            {
                return 0;
            }
            else if (args->moves)
            {
                edit.from.line += args->lines;
                edit.to.line += args->lines;
                edit.end.line += args->lines;
                (void)g_platform_guard->movable_buf_write(
                    &(CarcerMovableCfg){.cell = entry, .offset = 0ULL, .src = &edit, .bytes = EMBED_SIZEOF(edit)});
            }
            entry = next;
        }
        if (args->moves && (steps->moved != EMBED_NULL))
        {
            steps->moved(&(UndoMovedCfg){.record = &record, .before = before, .after = to, .lines = args->lines});
            EMBED_CALL(undo_steps.write, UndoStepsCfg, .steps = steps, .at = at, .record_read = &record);
        }
    }
    *args->from_out = from;
    *args->to_out = to;
    return 1;
}

// A kept edit's text put in, where `put` is 1, else the text it took out, copied with its zero into a temporary cell.
// Returns the cell, or EMBED_NULL where no cell is there to take. The caller gives it back
static char *edit_text_copy(const UndoCtx *args)
{
    const unsigned long long length = args->put ? args->edit->put_length : args->edit->taken_length;
    const unsigned long long offset = EMBED_SIZEOF(*args->edit) + (args->put ? 0ULL : (args->edit->put_length + 1ULL));
    char *const copy = g_platform_guard->temporary_buf_alloc((embed_word)length + 1u, args->steps->owner);
    if (copy != EMBED_NULL)
    {
        (void)g_platform_guard->movable_buf_read(
            &(CarcerMovableCfg){.cell = args->entry, .offset = offset, .dst = copy, .bytes = length + 1ULL});
    }
    return copy;
}

// The edits of the step in `record` go to the write. For `redo` they go from the first to the last, each with the text
// put in. Else they go from the last to the first, each with the text taken out
static unsigned int step_walked(const UndoStepsCfg *args, int redo)
{
    const UndoStep *const step = args->record;
    for (const CarcerMovableEntry *entry = redo ? step->first : step->last; entry != EMBED_NULL;)
    {
        const UndoEdit edit = edit_read(entry);
        char *const text =
            EMBED_CALL(edit_text_copy, UndoCtx, .steps = args->steps, .entry = entry, .edit = &edit, .put = redo);
        if (text == EMBED_NULL)
        {
            return UNDO_NO_EDIT;
        }
        const int written = args->write(&(UndoWriteCfg){.from = edit.from,
                                                        .to = redo ? edit.to : edit.end,
                                                        .text = text,
                                                        .length = redo ? edit.put_length : edit.taken_length,
                                                        .context = args->context});
        g_platform_guard->buf_release(text, args->steps->owner);
        if (!written)
        {
            return UNDO_REFUSED;
        }
        entry = redo ? edit.after : edit.before;
    }
    return UNDO_DONE;
}

unsigned int undo_step_undone(const UndoStepsCfg *args)
{
    UndoSteps *const steps = args->steps;
    if (steps->done == 0u)
    {
        return UNDO_NONE;
    }
    EMBED_CALL(undo_steps.read, UndoStepsCfg, .steps = steps, .at = steps->done - 1u, .record = args->record);
    const unsigned int walked = step_walked(args, 0);
    steps->done -= (walked == UNDO_DONE) ? 1u : 0u;
    return walked;
}

unsigned int undo_step_redone(const UndoStepsCfg *args)
{
    UndoSteps *const steps = args->steps;
    if (steps->done >= steps->steps)
    {
        return UNDO_NONE;
    }
    EMBED_CALL(undo_steps.read, UndoStepsCfg, .steps = steps, .at = steps->done, .record = args->record);
    const unsigned int walked = step_walked(args, 1);
    steps->done += (walked == UNDO_DONE) ? 1u : 0u;
    return walked;
}

const CarcerMovableEntry *undo_steps_point(const UndoSteps *steps)
{
    UndoStep step = {0};
    if (steps->done != 0u)
    {
        (void)g_platform_guard->movable_buf_read(
            &(CarcerMovableCfg){.cell = steps->step,
                                .offset = (unsigned long long)(steps->done - 1u) * steps->record,
                                .dst = &step,
                                .bytes = EMBED_SIZEOF(step)});
    }
    return step.last;
}

void undo_steps_saved(const UndoStepsCfg *args)
{
    args->steps->save_point = undo_steps_point(args->steps);
    args->steps->save_point_lost = 0;
}

int undo_steps_changed(const UndoSteps *steps)
{
    return steps->save_point_lost || (undo_steps_point(steps) != steps->save_point);
}
