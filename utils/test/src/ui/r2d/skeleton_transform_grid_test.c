// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// skeleton_transform_grid_test.c: the check of the grid of a transform constraint, with no editor
#include "../../../../../ui/r2d/r2d.h"
#include "../../../../../ui/r2d/skeleton/skeleton_transform_grid.h"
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

static Reddo2dConstraint s_constraint;

// the grid of the constraint of the check
static R2dSkeletonTransformGrid grid_read(void)
{
    return EMBED_CALL(r2d_skeleton_transform_grid.read, R2dSkeletonTransformGridCfg, .constraint_read = &s_constraint);
}

// 1 where the numbers of the line `line` are `numbers`
static int numbers_are(const R2dSkeletonTransformGrid *grid, unsigned int line, const float *numbers)
{
    int same = 1;
    for (unsigned int number = 0u; number < R2D_SKELETON_GRID_NUMBERS; number += 1u)
    {
        same = same && (grid->numbers[line][number] == numbers[number]);
    }
    return same;
}

// 1 where the map from `from` to `to` has the key `key` and the word `word`, and its wire is `wired`
static int worded(const R2dSkeletonTransformGrid *grid, unsigned int from, unsigned int to, const char *key,
                  const char *word, int wired)
{
    char own_key[R2D_SKELETON_GRID_WORD];
    char own_word[R2D_SKELETON_GRID_WORD];
    const int has = EMBED_CALL(r2d_skeleton_transform_grid.worded, R2dSkeletonTransformGridCfg, .grid_read = grid,
                               .from = from, .to = to, .key_out = own_key, .word_out = own_word);
    return (has == wired) &&
           EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = own_key, .other = key, .cap = R2D_SKELETON_GRID_WORD) &&
           EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = own_word, .other = word, .cap = R2D_SKELETON_GRID_WORD);
}

static void plain_checked(void)
{
    s_constraint = (Reddo2dConstraint){.kind = REDDO2D_CONSTRAINT_TRANSFORM};
    s_constraint.value[REDDO2D_TRANSFORM_MIX_ROTATE] = 1.0;
    s_constraint.value[REDDO2D_TRANSFORM_MIX_ROTATE + REDDO2D_PROPERTY_SCALE_Y] = 0.5;
    const R2dSkeletonTransformGrid grid = grid_read();
    cli_check(grid.plain && (grid.wires[REDDO2D_PROPERTY_ROTATE] == (1u << REDDO2D_PROPERTY_ROTATE)) &&
                  (grid.wires[REDDO2D_PROPERTY_SCALE_Y] == (1u << REDDO2D_PROPERTY_SCALE_Y)) &&
                  (grid.wires[REDDO2D_PROPERTY_X] == 0u),
              "with no map a property with a mix goes to itself, and one with no mix has no wire");
    cli_check(worded(&grid, REDDO2D_PROPERTY_ROTATE, REDDO2D_PROPERTY_ROTATE, "rotate.rotate", "\"0 0 360 1\"", 1) &&
                  worded(&grid, REDDO2D_PROPERTY_X, REDDO2D_PROPERTY_Y, "x.y", "\"0 0 100 1\"", 0),
              "a property to one of its own type keeps its amount");
}

static void mapped_checked(void)
{
    s_constraint = (Reddo2dConstraint){.kind = REDDO2D_CONSTRAINT_TRANSFORM, .maps = 3u};
    s_constraint.map[0] = (Reddo2dTransformMap){.from = REDDO2D_PROPERTY_X,
                                                .to = REDDO2D_PROPERTY_ROTATE,
                                                .from_offset = 10.0f,
                                                .offset = 5.0f,
                                                .max = 95.0f,
                                                .scale = 4.5f};
    s_constraint.map[1] = (Reddo2dTransformMap){.from = REDDO2D_PROPERTY_X,
                                                .to = REDDO2D_PROPERTY_SCALE_X,
                                                .from_offset = 10.0f,
                                                .offset = 1.0f,
                                                .max = 2.0f,
                                                .scale = 0.05f};
    s_constraint.map[2] = (Reddo2dTransformMap){.from = REDDO2D_PROPERTY_SHEAR_Y,
                                                .to = REDDO2D_PROPERTY_Y,
                                                .from_offset = 3.0f,
                                                .offset = 7.0f,
                                                .max = 7.0f,
                                                .scale = 0.0f};
    R2dSkeletonTransformGrid grid = grid_read();
    const float across[R2D_SKELETON_GRID_NUMBERS] = {10.0f, 30.0f, 0.0f, 100.0f};
    const float turned[R2D_SKELETON_GRID_NUMBERS] = {0.0f, 360.0f, 5.0f, 95.0f};
    const float sheared[R2D_SKELETON_GRID_NUMBERS] = {3.0f, 363.0f, 0.0f, 360.0f};
    cli_check(!grid.plain && numbers_are(&grid, REDDO2D_PROPERTY_X, across) &&
                  numbers_are(&grid, REDDO2D_PROPERTY_ROTATE, turned),
              "the most of the target comes from the scale of the map");
    cli_check(numbers_are(&grid, REDDO2D_PROPERTY_SHEAR_Y, sheared), "a scale of 0 gives the width of a new wire");
    cli_check(EMBED_CALL(r2d_skeleton_transform_grid.wired, R2dSkeletonTransformGridCfg, .grid_read = &grid,
                         .from = REDDO2D_PROPERTY_X, .number = R2D_SKELETON_GRID_FROM_MAX) &&
                  !EMBED_CALL(r2d_skeleton_transform_grid.wired, R2dSkeletonTransformGridCfg, .grid_read = &grid,
                              .from = REDDO2D_PROPERTY_X, .number = R2D_SKELETON_GRID_TO_MIN) &&
                  EMBED_CALL(r2d_skeleton_transform_grid.wired, R2dSkeletonTransformGridCfg, .grid_read = &grid,
                             .from = REDDO2D_PROPERTY_ROTATE, .number = R2D_SKELETON_GRID_TO_MAX),
              "a number shows on the half of its wire alone");
    cli_check(worded(&grid, REDDO2D_PROPERTY_X, REDDO2D_PROPERTY_ROTATE, "x.rotate", "\"10 5 95 4.5\"", 1) &&
                  worded(&grid, REDDO2D_PROPERTY_SHEAR_Y, REDDO2D_PROPERTY_Y, "shearY.y", "\"3 7 7 0\"", 1),
              "a map that no edit changes has its own numbers again");
    grid.numbers[REDDO2D_PROPERTY_X][R2D_SKELETON_GRID_FROM_MAX] = 10.0f;
    cli_check(worded(&grid, REDDO2D_PROPERTY_X, REDDO2D_PROPERTY_ROTATE, "x.rotate", "\"10 5 95 0\"", 1),
              "a range of the target with no width has a scale of 0");
    EMBED_CALL(r2d_skeleton_transform_grid.turned, R2dSkeletonTransformGridCfg, .grid_out = &grid,
               .from = REDDO2D_PROPERTY_X, .to = REDDO2D_PROPERTY_ROTATE);
    cli_check(grid.wires[REDDO2D_PROPERTY_X] == (1u << REDDO2D_PROPERTY_SCALE_X),
              "a wire that is there goes away, and the other wires stay");
}

int program_main(int word_count, char **words)
{
    (void)word_count;
    (void)words;
    plain_checked();
    mapped_checked();
    return cli_on_check();
}
