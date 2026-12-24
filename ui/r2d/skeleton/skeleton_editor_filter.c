// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// skeleton_editor_filter.c: the filters of the Graph and of the Dopesheet, as Spine has them. Each view at the foot
// has its own mask, and the menu and the buttons act on the view on show. Each curve has the bit of its filter, or no
// bit, and then it shows at all times. While the filters are on, the Graph shows a curve only where the mask holds its
// bit. The Dopesheet shows the keys of a timeline where the mask holds the bit of one of its curves.
//
// Current tool adds the bits of the bone transform of the tool of the main toolbar. A press on a filter picks it
// alone, and with Ctrl or Shift it turns the filter in the mask. Reset puts each filter in the mask.
//
// The editor keeps the bits that the mask leaves out, so that the mask of a new editor holds each filter
#include "skeleton_editor_internal.h"

#include "../../../includes/reddo/reddo2d/edit.h"

// the bit of each filter of R2D_SKELETON_FILTER_*
#define FILTER_BIT(filter_) (1u << R2D_SKELETON_FILTER_##filter_)
// the timelines that a curve has, from REDDO2D_TIMELINE_ROTATE to REDDO2D_TIMELINE_EVENT
#define FILTER_TIMELINES (REDDO2D_TIMELINE_EVENT + 1u)

_Static_assert(R2D_SKELETON_FILTERS <= 32u, "the bits of the filters must fit in one unsigned int");
_Static_assert((REDDO2D_TOOL_ROTATE == 0u) && (REDDO2D_TOOL_TRANSLATE == 1u) && (REDDO2D_TOOL_SCALE == 2u) &&
                   (REDDO2D_TOOL_SHEAR == 3u) && (REDDO2D_CONSTRAINT_IK == 0u) &&
                   (REDDO2D_CONSTRAINT_TRANSFORM == 1u) && (REDDO2D_CONSTRAINT_PATH == 2u) &&
                   (REDDO2D_CONSTRAINT_PHYSICS == 3u),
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
    [REDDO2D_TIMELINE_DEFORM] = {FILTER_BIT(DEFORM), FILTER_BIT(DEFORM)},
    [REDDO2D_TIMELINE_SEQUENCE] = {FILTER_BIT(ATTACH), FILTER_BIT(ATTACH)},
    [REDDO2D_TIMELINE_EVENT] = {FILTER_BIT(EVENT), FILTER_BIT(EVENT)},
};

// the bit of a mix for each kind of constraint, in the order of REDDO2D_CONSTRAINT_*
static const unsigned int s_filter_mix[4] = {FILTER_BIT(IK), FILTER_BIT(TRANSFORM), FILTER_BIT(PATH),
                                             FILTER_BIT(PHYSICS)};

// The bits of the bone transform of each tool, in the order of REDDO2D_TOOL_*, then the Pose tool. The Pose tool turns
// and translates
static const unsigned int s_filter_tool[R2D_SKELETON_TOOL_POSE + 1u] = {
    FILTER_BIT(ROTATE), FILTER_BIT(TRANSLATE_X) | FILTER_BIT(TRANSLATE_Y), FILTER_BIT(SCALE_X) | FILTER_BIT(SCALE_Y),
    FILTER_BIT(SHEAR_X) | FILTER_BIT(SHEAR_Y), FILTER_BIT(ROTATE) | FILTER_BIT(TRANSLATE_X) | FILTER_BIT(TRANSLATE_Y)};

unsigned int skeleton_editor_filter_mask(unsigned int foot)
{
    // the view at the foot is 0 or 1, and the mask keeps it inside the table
    return R2D_SKELETON_FILTER_ALL & ~g_skeleton_editor.filter_out[foot & 1u];
}

unsigned int r2d_skeleton_filter_bits(const R2dSkeletonEditorCfg *args)
{
    return (args->at < R2D_SKELETON_FILTERS) ? s_filter_bits[args->at] : 0u;
}

int skeleton_editor_filter_passed(const Reddo2dSkeleton *skeleton, const Reddo2dDopesheetRow *sheet, unsigned int value,
                                  unsigned int foot)
{
    const SkeletonEditor *const editor = &g_skeleton_editor;
    const unsigned int timeline = (sheet->timeline < FILTER_TIMELINES) ? sheet->timeline : REDDO2D_TIMELINE_INHERIT;
    const unsigned int index = REDDO2D_SKELETON_INDEX(sheet->target);
    const int constraint =
        (REDDO2D_SKELETON_KIND(sheet->target) == REDDO2D_SKELETON_CONSTRAINT) && (index < skeleton->count.constraints);
    // a kind of constraint is less than 4, and the mask keeps it inside the table
    const unsigned int mix = constraint ? s_filter_mix[skeleton->constraints[index].kind & 3u] : 0u;
    const unsigned int bit =
        (timeline == REDDO2D_TIMELINE_MIX) ? mix : s_filter_curve[timeline][(unsigned int)(value != 0u)];
    const unsigned int mask = skeleton_editor_filter_mask(foot);
    // a tool past the table takes the bits of the Pose tool
    const unsigned int picked = (editor->tool < R2D_SKELETON_TOOL_POSE) ? editor->tool : R2D_SKELETON_TOOL_POSE;
    const unsigned int tool = ((mask & FILTER_BIT(TOOL)) != 0u) ? s_filter_tool[picked] : 0u;
    return !editor->filtering[foot & 1u] || (bit == 0u) || ((bit & (mask | tool)) != 0u);
}

void r2d_skeleton_filter_opened(const R2dSkeletonEditorCfg *args)
{
    (void)args;
    g_skeleton_editor.filter_open = !g_skeleton_editor.filter_open;
}

void r2d_skeleton_filter_closed(const R2dSkeletonEditorCfg *args)
{
    (void)args;
    g_skeleton_editor.filter_open = 0;
}

void r2d_skeleton_filter_picked(const R2dSkeletonEditorCfg *args)
{
    SkeletonEditor *const editor = &g_skeleton_editor;
    const unsigned int bits = EMBED_CALL(r2d_skeleton_filter_bits, R2dSkeletonEditorCfg, .at = args->at);
    if (bits == 0u)
    {
        return;
    }
    // Ctrl or Shift turns the filter: it leaves where the mask holds each of its bits, and else it joins
    const unsigned int foot = skeleton_editor_foot();
    const unsigned int mask = skeleton_editor_filter_mask(foot);
    const unsigned int whole = ((mask & bits) == bits) ? (mask & ~bits) : (mask | bits);
    editor->filter_out[foot] = R2D_SKELETON_FILTER_ALL & ~(args->adds ? whole : bits);
    editor->filtering[foot] = 1;
    skeleton_editor_foot_read();
}

void r2d_skeleton_filter_turned(const R2dSkeletonEditorCfg *args)
{
    (void)args;
    const unsigned int foot = skeleton_editor_foot();
    g_skeleton_editor.filtering[foot] = !g_skeleton_editor.filtering[foot];
    skeleton_editor_foot_read();
}

void r2d_skeleton_filter_reset(const R2dSkeletonEditorCfg *args)
{
    (void)args;
    g_skeleton_editor.filter_out[skeleton_editor_foot()] = 0u;
    skeleton_editor_foot_read();
}
