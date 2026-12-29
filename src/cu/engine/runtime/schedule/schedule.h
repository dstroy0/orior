// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
#ifndef SCHEDULE_H
#define SCHEDULE_H

#include "../../engine_config.h"

#define SCHEDULE_ERROR (-1L)

// What a schedule takes from its caller. The stages of the `count` samples at `names` of the set `set` go to the file
// `path` as JSON. `scheme` is the name that the file gives to its form. `budget` is the bytes of the device that one
// stage can take, and the engine chooses no share of the device
typedef struct
{
    const char *path;
    const char *set;
    char *const *names;
    unsigned int count;
    const char *scheme;
    unsigned long long budget;
    EngineError *error;
} ScheduleRequest;

// The count of the stages written, or SCHEDULE_ERROR with the reason in the error of the request. A budget below two
// frames of a sample is a request error, as a pair of frames is the least that a stage can link
long schedule_program(const ScheduleRequest *request);

#endif
