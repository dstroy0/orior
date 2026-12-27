// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// skeleton_step_grid.c: the changes of the grid of a transform constraint (skeleton_transform_grid.h). A map is a key
// of the statement of the constraint, and a change of the grid writes the maps that it changes alone. The first change
// of a constraint with no map writes a map for each wire
#include "skeleton_step.h"

// the bits of the properties of the bones that a wire of `grid` goes to
static unsigned int grid_reached(const R2dSkeletonTransformGrid *grid)
{
    unsigned int reached = 0u;
    for (unsigned int from = 0u; from < REDDO2D_PROPERTIES; from += 1u)
    {
        reached |= grid->wires[from];
    }
    return reached;
}

// The mixes of the picked constraint for the wires of `now` in place of those of `before`. A property with a new wire
// and a mix of 0 gets 1, and with no wire left each one gets 0. The mix of y that follows that of x goes out too. 1
// where the text changed
static int grid_mixes_put(const SkeletonStepCfg *args, const R2dSkeletonTransformGrid *before,
                          const R2dSkeletonTransformGrid *now, int written)
{
    const R2dSkeletonConstraintRead read = args->owns->constraint->read;
    const unsigned int reached = grid_reached(now);
    const unsigned int fresh = reached & ~grid_reached(before);
    const R2dSkeletonConstraintRule *rows[R2D_SKELETON_CONSTRAINT_ROWS];
    const unsigned int count = args->owns->constraint->row_count;
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = rows, .src = args->owns->constraint->rows, .bytes = EMBED_SIZEOF(rows));
    int now_written = written;
    int led = 0;
    for (unsigned int row = 0u; row < count; row += 1u)
    {
        const R2dSkeletonConstraintRule *const rule = rows[row];
        const unsigned int property = rule->value - REDDO2D_TRANSFORM_MIX_ROTATE;
        if ((rule->type != R2D_SKELETON_CONSTRAINT_NUMBER) || (property >= REDDO2D_PROPERTIES))
        {
            continue;
        }
        const double held = read.values[rule->value];
        const int gains = (((fresh >> property) & 1u) != 0u) && (held == 0.0);
        const double value = (reached == 0u) ? 0.0 : (gains ? 1.0 : held);
        const int differs = value != held;
        if (differs || led)
        {
            now_written |= skeleton_step_constraint_written(
                &(SkeletonStepCfg){.state = args->state,
                                   .owns = args->owns,
                                   .rule = rule,
                                   .value = value,
                                   .drag = now_written ? R2D_TEXT_JOINED : args->drag});
        }
        led = differs && ((rule->flags & R2D_CONSTRAINT_LEADS) != 0u);
    }
    return now_written;
}

int skeleton_step_grid_put(const SkeletonStepCfg *args)
{
    const R2dSkeletonTransformGrid before = args->owns->constraint->read.grid;
    const R2dSkeletonTransformGrid now = *args->grid_read;
    const unsigned int statement = args->owns->constraint->read.line;
    int written = 0;
    for (unsigned int at = 0u; at < (REDDO2D_PROPERTIES * REDDO2D_PROPERTIES); at += 1u)
    {
        char key[R2D_SKELETON_GRID_WORD];
        char old[R2D_SKELETON_GRID_WORD];
        char word[R2D_SKELETON_GRID_WORD];
        R2dSkeletonTransformGridCfg map = {.grid_read = &before,
                                           .from = at / REDDO2D_PROPERTIES,
                                           .to = at % REDDO2D_PROPERTIES,
                                           .key_out = key,
                                           .word_out = old};
        const int had = r2d_skeleton_transform_grid.worded(&map) && !before.plain;
        map.grid_read = &now;
        map.word_out = word;
        const int has = r2d_skeleton_transform_grid.worded(&map) && !now.plain;
        const int same =
            EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = old, .other = word, .cap = EMBED_SIZEOF(old)) != EMBED_FALSE;
        if ((has != had) || (has && !same))
        {
            written |= skeleton_step_line_word_put(&(SkeletonStepCfg){.state = args->state,
                                                                      .owns = args->owns,
                                                                      .key = args->state->editor->key,
                                                                      .line = statement,
                                                                      .key_word = key,
                                                                      .word = has ? word : EMBED_NULL,
                                                                      .drag = written ? R2D_TEXT_JOINED : args->drag});
        }
    }
    return now.plain ? written : grid_mixes_put(args, &before, &now, written);
}

// the picked constraint read again: 1 where it is a transform that takes a change of its grid
static int grid_taken(const SkeletonStepCfg *args)
{
    skeleton_call_constraint_followed(&(SkeletonCallCfg){.state = args->state, .owns = args->owns});
    const R2dSkeletonConstraintRead *const read = &args->owns->constraint->read;
    return read->found && (read->kind == REDDO2D_CONSTRAINT_TRANSFORM) &&
           (args->state->editor->mode == R2D_SKELETON_EDITOR_SETUP);
}

// the number `at` of the grid made `number`: 1 where the text changed
static int grid_numbered(const SkeletonStepCfg *args, unsigned int at, float number)
{
    R2dSkeletonTransformGrid grid = args->owns->constraint->read.grid;
    float *const held = &grid.numbers[at / R2D_SKELETON_GRID_NUMBERS][at % R2D_SKELETON_GRID_NUMBERS];
    if (*held == number)
    {
        return 0;
    }
    *held = number;
    grid.plain = 0;
    return skeleton_step_grid_put(
        &(SkeletonStepCfg){.state = args->state, .owns = args->owns, .grid_read = &grid, .drag = R2D_TEXT_BEGUN});
}

int skeleton_step_grid_typed(const SkeletonStepCfg *args)
{
    char act = '=';
    float operand = 0.0f;
    R2dSkeletonMath math;
    if (!grid_taken(args) ||
        (skeleton_call_grid_text(&(SkeletonCallCfg){.state = args->state, .owns = args->owns, .at = args->at}) ==
         EMBED_NULL) ||
        !EMBED_CALL(r2d_skeleton_number.read, R2dSkeletonNumberCfg, .text = args->text, .length = args->length,
                    .math_out = &math, .act_out = &act, .number_out = &operand))
    {
        return 0;
    }
    const float held = args->owns->constraint->read.grid
                           .numbers[args->at / R2D_SKELETON_GRID_NUMBERS][args->at % R2D_SKELETON_GRID_NUMBERS];
    return grid_numbered(args, args->at,
                         EMBED_CALL(r2d_skeleton_number.acted, R2dSkeletonNumberCfg, .act = act, .number = held,
                                    .operand = operand, .math = &math));
}

int skeleton_step_grid_stepped(const SkeletonStepCfg *args)
{
    if (!grid_taken(args) || (skeleton_call_grid_text(&(SkeletonCallCfg){
                                  .state = args->state, .owns = args->owns, .at = args->at}) == EMBED_NULL))
    {
        return 0;
    }
    const unsigned int line = args->at / R2D_SKELETON_GRID_NUMBERS;
    // a scale goes by tenths, as its offset does
    const int scales = (line == REDDO2D_PROPERTY_SCALE_X) || (line == REDDO2D_PROPERTY_SCALE_Y);
    const float held = args->owns->constraint->read.grid.numbers[line][args->at % R2D_SKELETON_GRID_NUMBERS];
    return grid_numbered(args, args->at, held + (args->steps * (scales ? 0.1f : 1.0f)));
}

int skeleton_step_constraint_mapped_called(const SkeletonStepCfg *args)
{
    if (!grid_taken(args) || (args->args->at >= REDDO2D_PROPERTIES) || (args->args->to >= REDDO2D_PROPERTIES))
    {
        return 0;
    }
    R2dSkeletonTransformGrid grid = args->owns->constraint->read.grid;
    EMBED_CALL(r2d_skeleton_transform_grid.turned, R2dSkeletonTransformGridCfg, .grid_out = &grid,
               .from = args->args->at, .to = args->args->to);
    grid.plain = 0;
    return skeleton_step_grid_put(
        &(SkeletonStepCfg){.state = args->state, .owns = args->owns, .grid_read = &grid, .drag = R2D_TEXT_BEGUN});
}
