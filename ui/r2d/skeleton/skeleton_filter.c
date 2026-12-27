// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// skeleton_filter.c: the filters of the Graph and of the Dopesheet, and whether a curve passes them
#include "skeleton_filter.h"

#include "../../../includes/reddo/reddo2d/edit.h"

// the bit of each filter of R2D_SKELETON_FILTER_*
#define FILTER_BIT(filter_) (1u << R2D_SKELETON_FILTER_##filter_)
// the place of the Pose tool after the tools of REDDO2D_TOOL_*
#define FILTER_POSE (REDDO2D_TOOL_SHEAR + 1u)
// the timelines that a curve has, from REDDO2D_TIMELINE_ROTATE to REDDO2D_TIMELINE_FOLDER
#define FILTER_TIMELINES REDDO2D_TIMELINES

_Static_assert(R2D_SKELETON_FILTERS <= 32u, "the bits of the filters must fit in one unsigned int");
_Static_assert((REDDO2D_TOOL_ROTATE == 0u) && (REDDO2D_TOOL_TRANSLATE == 1u) && (REDDO2D_TOOL_SCALE == 2u) &&
                   (REDDO2D_TOOL_SHEAR == 3u) && (REDDO2D_CONSTRAINT_IK == 0u) &&
                   (REDDO2D_CONSTRAINT_TRANSFORM == 1u) && (REDDO2D_CONSTRAINT_PATH == 2u) &&
                   (REDDO2D_CONSTRAINT_PHYSICS == 3u) && (REDDO2D_CONSTRAINT_SLIDER == 4u),
               "the tables of the tools and of the kinds of constraint keep their order");

// The bits of each filter of the menu. Translate, Scale and Shear hold the bits of their X and of their Y
static const unsigned int s_filter_bits[R2D_SKELETON_FILTERS] = {
    FILTER_BIT(ROTATE),
    FILTER_BIT(TRANSLATE_X) | FILTER_BIT(TRANSLATE_Y),
    FILTER_BIT(TRANSLATE_X),
    FILTER_BIT(TRANSLATE_Y),
    FILTER_BIT(SCALE_X) | FILTER_BIT(SCALE_Y),
    FILTER_BIT(SCALE_X),
    FILTER_BIT(SCALE_Y),
    FILTER_BIT(SHEAR_X) | FILTER_BIT(SHEAR_Y),
    FILTER_BIT(SHEAR_X),
    FILTER_BIT(SHEAR_Y),
    FILTER_BIT(TOOL),
    FILTER_BIT(RGBA),
    FILTER_BIT(RGB),
    FILTER_BIT(ALPHA),
    FILTER_BIT(ATTACH),
    FILTER_BIT(DEFORM),
    FILTER_BIT(EVENT),
    FILTER_BIT(DRAWORDER),
    FILTER_BIT(IK),
    FILTER_BIT(TRANSFORM),
    FILTER_BIT(PATH),
    FILTER_BIT(PHYSICS),
    FILTER_BIT(SLIDER),
};

// The bit of the first curve of each timeline and of each curve after it. 0 shows the curve at all times. A mix
// takes the bit of the kind of its constraint
static const unsigned int s_filter_curve[FILTER_TIMELINES][2] = {
    [REDDO2D_TIMELINE_ROTATE] = {FILTER_BIT(ROTATE), FILTER_BIT(ROTATE)},
    [REDDO2D_TIMELINE_TRANSLATE] = {FILTER_BIT(TRANSLATE_X), FILTER_BIT(TRANSLATE_Y)},
    [REDDO2D_TIMELINE_TRANSLATE_X] = {FILTER_BIT(TRANSLATE_X), FILTER_BIT(TRANSLATE_X)},
    [REDDO2D_TIMELINE_TRANSLATE_Y] = {FILTER_BIT(TRANSLATE_Y), FILTER_BIT(TRANSLATE_Y)},
    [REDDO2D_TIMELINE_SCALE] = {FILTER_BIT(SCALE_X), FILTER_BIT(SCALE_Y)},
    [REDDO2D_TIMELINE_SCALE_X] = {FILTER_BIT(SCALE_X), FILTER_BIT(SCALE_X)},
    [REDDO2D_TIMELINE_SCALE_Y] = {FILTER_BIT(SCALE_Y), FILTER_BIT(SCALE_Y)},
    [REDDO2D_TIMELINE_SHEAR] = {FILTER_BIT(SHEAR_X), FILTER_BIT(SHEAR_Y)},
    [REDDO2D_TIMELINE_SHEAR_X] = {FILTER_BIT(SHEAR_X), FILTER_BIT(SHEAR_X)},
    [REDDO2D_TIMELINE_SHEAR_Y] = {FILTER_BIT(SHEAR_Y), FILTER_BIT(SHEAR_Y)},
    [REDDO2D_TIMELINE_ATTACHMENT] = {FILTER_BIT(ATTACH), FILTER_BIT(ATTACH)},
    [REDDO2D_TIMELINE_RGBA] = {FILTER_BIT(RGBA), FILTER_BIT(RGBA)},
    [REDDO2D_TIMELINE_RGB] = {FILTER_BIT(RGB), FILTER_BIT(RGB)},
    [REDDO2D_TIMELINE_ALPHA] = {FILTER_BIT(ALPHA), FILTER_BIT(ALPHA)},
    [REDDO2D_TIMELINE_RGBA2] = {FILTER_BIT(RGBA), FILTER_BIT(RGBA)},
    [REDDO2D_TIMELINE_RGB2] = {FILTER_BIT(RGB), FILTER_BIT(RGB)},
    [REDDO2D_TIMELINE_DRAWORDER] = {FILTER_BIT(DRAWORDER), FILTER_BIT(DRAWORDER)},
    [REDDO2D_TIMELINE_POSITION] = {FILTER_BIT(PATH), FILTER_BIT(PATH)},
    [REDDO2D_TIMELINE_SPACING] = {FILTER_BIT(PATH), FILTER_BIT(PATH)},
    [REDDO2D_TIMELINE_INERTIA] = {FILTER_BIT(PHYSICS), FILTER_BIT(PHYSICS)},
    [REDDO2D_TIMELINE_STRENGTH] = {FILTER_BIT(PHYSICS), FILTER_BIT(PHYSICS)},
    [REDDO2D_TIMELINE_DAMPING] = {FILTER_BIT(PHYSICS), FILTER_BIT(PHYSICS)},
    [REDDO2D_TIMELINE_MASS] = {FILTER_BIT(PHYSICS), FILTER_BIT(PHYSICS)},
    [REDDO2D_TIMELINE_WIND] = {FILTER_BIT(PHYSICS), FILTER_BIT(PHYSICS)},
    [REDDO2D_TIMELINE_GRAVITY] = {FILTER_BIT(PHYSICS), FILTER_BIT(PHYSICS)},
    [REDDO2D_TIMELINE_RESET] = {FILTER_BIT(PHYSICS), FILTER_BIT(PHYSICS)},
    [REDDO2D_TIMELINE_TIME] = {FILTER_BIT(SLIDER), FILTER_BIT(SLIDER)},
    [REDDO2D_TIMELINE_DEFORM] = {FILTER_BIT(DEFORM), FILTER_BIT(DEFORM)},
    [REDDO2D_TIMELINE_SEQUENCE] = {FILTER_BIT(ATTACH), FILTER_BIT(ATTACH)},
    [REDDO2D_TIMELINE_EVENT] = {FILTER_BIT(EVENT), FILTER_BIT(EVENT)},
    [REDDO2D_TIMELINE_FOLDER] = {FILTER_BIT(DRAWORDER), FILTER_BIT(DRAWORDER)},
};

// the bit of a mix for each kind of constraint, in the order of REDDO2D_CONSTRAINT_*
static const unsigned int s_filter_mix[REDDO2D_CONSTRAINT_KINDS] = {
    FILTER_BIT(IK), FILTER_BIT(TRANSFORM), FILTER_BIT(PATH), FILTER_BIT(PHYSICS), FILTER_BIT(SLIDER)};

// The bits of the bone transform of each tool, in the order of REDDO2D_TOOL_*, then the Pose tool. The Pose tool turns
// and translates
static const unsigned int s_filter_tool[FILTER_POSE + 1u] = {
    FILTER_BIT(ROTATE), FILTER_BIT(TRANSLATE_X) | FILTER_BIT(TRANSLATE_Y), FILTER_BIT(SCALE_X) | FILTER_BIT(SCALE_Y),
    FILTER_BIT(SHEAR_X) | FILTER_BIT(SHEAR_Y), FILTER_BIT(ROTATE) | FILTER_BIT(TRANSLATE_X) | FILTER_BIT(TRANSLATE_Y)};

unsigned int r2d_skeleton_filter_row_bits(const R2dSkeletonFilterRowCfg *args)
{
    return (args->at < R2D_SKELETON_FILTERS) ? s_filter_bits[args->at] : 0u;
}

int r2d_skeleton_filter_row_passed(const R2dSkeletonFilterRowCfg *args)
{
    const Reddo2dSkeleton *const skeleton = args->skeleton_read;
    const Reddo2dDopesheetRow *const sheet = args->sheet;
    const unsigned int timeline = (sheet->timeline < FILTER_TIMELINES) ? sheet->timeline : REDDO2D_TIMELINE_INHERIT;
    const unsigned int index = REDDO2D_SKELETON_INDEX(sheet->target);
    const int constraint =
        (REDDO2D_SKELETON_KIND(sheet->target) == REDDO2D_SKELETON_CONSTRAINT) && (index < skeleton->count.constraints);
    // the read gives a kind under REDDO2D_CONSTRAINT_KINDS
    const int every = REDDO2D_SKELETON_KIND(sheet->target) == REDDO2D_SKELETON_EVERY;
    const unsigned int kind = constraint ? skeleton->constraints[index].kind : REDDO2D_CONSTRAINT_PHYSICS;
    const unsigned int mix = (constraint || every) ? s_filter_mix[kind] : 0u;
    const unsigned int bit =
        (timeline == REDDO2D_TIMELINE_MIX) ? mix : s_filter_curve[timeline][(unsigned int)(args->value != 0u)];
    const unsigned int mask = args->filter.mask;
    // a tool past the table takes the bits of the Pose tool
    const unsigned int picked = (args->filter.tool < FILTER_POSE) ? args->filter.tool : FILTER_POSE;
    const unsigned int tool = ((mask & FILTER_BIT(TOOL)) != 0u) ? s_filter_tool[picked] : 0u;
    return !args->filter.on || (bit == 0u) || ((bit & (mask | tool)) != 0u);
}
