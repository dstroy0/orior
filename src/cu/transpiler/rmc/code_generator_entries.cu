// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// code_generator_entries.cu: the code generator's entry points, each a call of decide() or lane() with the program's
// schedule model or a given one
#include "code_generator.h"

int CodeGenerator::program(const EngineRecordLayout *layout, const TargetInfo *target, const char *header,
                           PlatformText *text, unsigned int *places, unsigned int *live)
{
    ScheduleReport report{};
    return lane(layout, target, header, text, places, live, program_schedule_model(), &report);
}

const ScheduleModel *CodeGenerator::program_schedule_model(void) const
{
    return clocked_model;
}

unsigned int CodeGenerator::register_file_size(void) const
{
    return register_file;
}

int CodeGenerator::program_unit_written(void) const
{
    return unit_written;
}

int CodeGenerator::program_schedule_costs(ScheduleCosts *costs) const
{
    const ScheduleModel *const model = program_schedule_model();
    if (model == EMBED_NULL)
    {
        return 0;
    }
    *costs = schedule_costs(*model);
    return 1;
}

int CodeGenerator::scheduled(const EngineRecordLayout *layout, const TargetInfo *target, const char *header,
                             PlatformText *text, unsigned int *places, unsigned int *live, const ScheduleModel &model,
                             ScheduleReport *report)
{
    return lane(layout, target, header, text, places, live, &model, report);
}

int CodeGenerator::decided(const EngineRecordLayout *layout, unsigned int *places, PlatformArray *items)
{
    unsigned int live = 0u;
    ScheduleReport report{};
    return decide(layout, program_schedule_model(), &report, places, &live, items);
}

int CodeGenerator::decided(const EngineRecordLayout *layout, const ScheduleModel &model, ScheduleReport *report,
                           unsigned int *places, PlatformArray *items)
{
    unsigned int live = 0u;
    return decide(layout, &model, report, places, &live, items);
}
