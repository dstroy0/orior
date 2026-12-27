// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
#include "vhdl_target.h"

// With no construction set every form costs nothing, and nothing but the write port bounds a state. A lane of
// VHDL always splits by this clocked model with no bound
static const ScheduleModel s_unbounded = {EMBED_NULL, 0u, 0u, SCHEDULE_UNBOUNDED, SCHEDULE_UNBOUNDED};

// the lane as VHDL: vhdl.krs, which GHDL analyzes, its opening lines the ruleset's own lane_open; its memory has one
// write port
VhdlTarget::VhdlTarget(void) : CodeGenerator("vhdl.krs")
{
    clocked_model = &s_unbounded;
}

// the VHDL code generator that the process keeps, which its maker publishes here
static embed_atomic_word s_vhdl_target;

static void *vhdl_target_made(void *cell)
{
    return new (cell) VhdlTarget();
}

static void vhdl_target_given(void *made)
{
    // Explicit cast reads the cell as the VHDL code generator that it holds
    VhdlTarget *const generator = (VhdlTarget *)made;
    generator->~VhdlTarget();
    platform_cell_released(made, platform_place_g_program_owner);
}

VhdlTarget *vhdl_target(void)
{
    // Explicit cast reads the kept cell as the VHDL code generator
    return (VhdlTarget *)target_language_once(&s_vhdl_target, EMBED_SIZEOF(VhdlTarget), vhdl_target_made,
                                              vhdl_target_given);
}
