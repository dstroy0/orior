// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
#ifndef CONTACT_SIDE_H
#define CONTACT_SIDE_H

#include "../../engine_config.h"

#ifdef __cplusplus
extern "C"
{
#endif

#define CONTACT_SIDE_ERROR (-1L)

#define CONTACT_SIDE_ONE 0u

#define CONTACT_SIDE_OTHER 1u

#define CONTACT_SIDE_MEMBERS 2u

#define CONTACT_SIDE_DIFFERENCE_STEPS (2u + (7u * ENGINE_AXES))

#define CONTACT_SIDE_DIFFERENCE_OUTPUTS ENGINE_AXES

#define CONTACT_SIDE_BEFORE 0u

#define CONTACT_SIDE_AFTER 1u

#define CONTACT_SIDE_SIGN_STEPS (1u + (3u * ENGINE_AXES) + (ENGINE_AXES - 1u) + 6u)

#define CONTACT_SIDE_DOT 0u

#define CONTACT_SIDE_SAME 1u

#define CONTACT_SIDE_CROSSED 2u

#define CONTACT_SIDE_SIGN_OUTPUTS 3u

    typedef struct
    {
        unsigned int mass_field;
        unsigned int sum_field[ENGINE_AXES];
        unsigned long long voxel_pm[ENGINE_AXES];
    } ContactSideDifferenceRequest;

    typedef struct
    {
        unsigned int difference_field[ENGINE_AXES];
    } ContactSideSignRequest;

    long contact_side_difference_program(const ContactSideDifferenceRequest *request,
                                         EngineRecordStep program[CONTACT_SIDE_DIFFERENCE_STEPS],
                                         unsigned int outputs[CONTACT_SIDE_DIFFERENCE_OUTPUTS]);

    long contact_side_sign_program(const ContactSideSignRequest *request,
                                   EngineRecordStep program[CONTACT_SIDE_SIGN_STEPS],
                                   unsigned int outputs[CONTACT_SIDE_SIGN_OUTPUTS]);

#ifdef __cplusplus
}
#endif

#endif
