// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// codegen_lowering.cu: device memory, and the lowering of a program's steps to machine instructions on the
// device
#include "../../../../includes/file_defs/krs/ruleset_reader.h"
#include "../../../../includes/platform/platform_device.h"
#include "codegen_device_internal.h"

#if !defined(PLATFORM_DEVICE_ABSENT)

// key_schedule's layout of the encoded program, in one thread (key_schedule_core_record_layout)
PLATFORM_DEVICE_KERNEL(codegen_layout, KeyScheduleCoreLayout layout, LayoutEnd *ended)
#if defined(__CUDACC__)
{
    if (codegen_device_thread() != 0ULL)
    {
        return;
    }
    ended->ok = key_schedule_core_record_layout(&layout);
    ended->end = layout.end;
    ended->at = layout.at;
    ended->file_limbs = layout.file_limbs;
    ended->out_bits = layout.out_bits;
}
#endif

void codegen_device_release(DeviceArena *memory)
{
    // the cells go back the newest first
    for (unsigned long long at = memory->allocations.count; at > 0ULL; at -= 1ULL)
    {
        tessera_job_given(*(void **)platform_array_at(&memory->allocations, at - 1ULL), CODEGEN_DEVICE_PLACE);
    }
    platform_array_ended(&memory->allocations);
}

// the blocks a kernel over `count` threads takes; 0 where the count is past a grid, which the callers bound below
unsigned int codegen_device_blocks(unsigned long long count)
{
    return (unsigned int)((count + CODEGEN_THREADS - 1u) / CODEGEN_THREADS);
}

// a kernel's launch taken; the memory unusable where the device errored on it
void codegen_device_launched(DeviceArena *memory)
{
    memory->ok = (memory->ok != 0) && (platform_device_waited());
}

// the limbs of the one member of the assembly printer, a record
static const unsigned int s_asm_printer_in_limbs[ENGINE_RECORD_MEMBERS_MAX] = {ASM_PRINTER_RECORD_LIMBS, 0u, 0u};

// the program of the assembly printer, as a build kept it, as the request that the device arranges
static LayoutRequest asm_printer_program_request(const AsmPrinterProgram *program)
{
    LayoutRequest request{};
    request.steps = program->steps;
    // the assembly printer's steps are a few hundred, and its fields and tables a handful
    request.count = program->step_count;
    request.field_bits = program->field_bits;
    request.field_offset = program->field_offset;
    request.fields = ASM_PRINTER_FIELDS;
    request.members = 1u;
    request.in_limbs = s_asm_printer_in_limbs;
    request.outputs = &program->output;
    request.output_count = 1u;
    request.tables = program->tables;
    request.table_count = ASM_PRINTER_PROGRAM_TABLES;
    request.reuse = 1;
    return request;
}

unsigned long long asm_printer_program_bytes(const AsmPrinterProgram *program)
{
    const LayoutRequest request = asm_printer_program_request(program);
    return layout_device_bytes(&request, program->key.arena_capacity);
}

// the assembly printer, arranged by the device from what a build kept of it, into `text_layout`. The caller gives it
// back by key_schedule_record_release. The return is 1 where the device arranged it, else 0 and the reason
int asm_printer_program_device(const AsmPrinterProgram *program, EngineRecordLayout *text_layout, VerbaLinea *error)
{
    const LayoutRequest request = asm_printer_program_request(program);
    char why_text[RULESET_ERROR_BYTES];
    VerbaLinea why = mmgr_line_over(why_text, EMBED_SIZEOF(why_text));
    if (layout_device(&request, text_layout, &why) == 0)
    {
        (void)mmgr_line_finish(&why);
        mmgr_line_put(error, "the device did not arrange the assembly printer (");
        mmgr_line_put(error, why_text);
        mmgr_line_put(error, ")");
        return 0;
    }
    return 1;
}

// the assembly printer, arranged by the device from what asm_printer_ruleset_build kept of it, into `text_layout`. The
// caller gives it back by key_schedule_record_release. The return is 1 where the device arranged it and it matches
// that of the host word for word, else 0 and the reason
int asm_printer_program_placed(const AsmPrinterRuleset *text_rules, EngineRecordLayout *text_layout, VerbaLinea *error)
{
    if (asm_printer_program_device(&text_rules->program, text_layout, error) == 0)
    {
        return 0;
    }
    if (layout_same(text_layout, &text_rules->program.layout) == 0)
    {
        key_schedule_record_release(text_layout);
        mmgr_line_put(error, "the device arranged the assembly printer apart from the host's");
        return 0;
    }
    return 1;
}

// `count` items moved from `from` to `to`, both in device memory, apart from each other
static void codegen_device_move(DeviceArena *memory, MachineInstr *to, const MachineInstr *from,
                                unsigned long long count)
{
    if ((memory->ok != 0) && (count != 0ULL))
    {
        memory->ok = tessera_job_copied(to, from, count * EMBED_SIZEOF(MachineInstr));
    }
}

// The forms of the lane, decided on the device in `device_arena`, which the caller frees. They come from the step table
// at `device_steps`, in device memory, and the rest of the sizes of `layout`. The call does not read the own step table
// of `layout`. The construct of each form takes its scratch from `scratch`, `scratch_count` words (ruleset_scratch).
// `scalars` is the ruleset_scalars of the ruleset.
//
// The forms are in the order of the text at `*text_items`, `*item_count` of them. Where the caller gives `costs`, the
// call splits the body into states by it, and tells `report` how, as CodeGenerator::decided splits it.
//
// The call decides the forms in three phases. It counts each, then writes it, and the lane goes on from one to the
// next in device memory. The phases are these:
//
// - the forms of the steps, and the own forms of the lane through its close
// - the schedule
// - the opening of the body, and the end
//
// Every count that sizes the memory of the device comes back to the host once. They are the total of the step forms
// and the summary after the call counts the steps. Then the parts of each phase after the call counts them, and the
// forms of the schedule
int codegen_device_decide(DeviceArena *device_arena, const EngineRecordLayout *layout,
                          const DeviceRecordStep *device_steps, const unsigned int *scratch,
                          unsigned long long scratch_count, unsigned int scalars, unsigned int places,
                          const ScheduleCosts *costs, ScheduleReport *report, MachineInstr **text_items,
                          unsigned long long *item_count, VerbaLinea *error)
{
    DeviceArena &memory = *device_arena;
    const unsigned int steps = layout->steps;
    if (steps >= CODEGEN_COUNT_MAX)
    {
        mmgr_line_put(error, "the program has more steps than a scan counts");
        return 0;
    }
    // the program as every step reads it, in device memory
    IrProgram program{};
    program.step_count = steps;
    program.members = layout->members;
    program.file_limbs = layout->file_limbs;
    program.out_limbs = layout->out_limbs;
    unsigned int atoms = 0u;
    for (unsigned int member = 0u; member < ENGINE_RECORD_MEMBERS_MAX; member += 1u)
    {
        program.in_limbs[member] = layout->in_limbs[member];
        program.atom_first[member] = atoms;
        atoms += (member < layout->members) ? layout->in_limbs[member] : 0u;
    }
    program.steps = device_steps;
    program.scratch = codegen_device_copy(&memory, scratch, scratch_count);
    program.scalars = scalars;
    unsigned int *const put_first = codegen_device_take<unsigned int>(&memory, layout->out_limbs);
    unsigned int *const put_last = codegen_device_take<unsigned int>(&memory, layout->out_limbs);
    unsigned int *const atom_reader = codegen_device_take<unsigned int>(&memory, atoms);
    unsigned int *const loops = codegen_device_take<unsigned int>(&memory, steps);
    unsigned int *const loop_first = codegen_device_take<unsigned int>(&memory, steps);
    unsigned long long *const counts = codegen_device_take<unsigned long long>(&memory, steps);
    unsigned long long *const item_first = codegen_device_take<unsigned long long>(&memory, steps);
    unsigned int *const errors = codegen_device_take<unsigned int>(&memory, steps);
    unsigned int summary[CODEGEN_SUMMARY] = {0u};
    // the lane's opening takes %t0 and %w0 before any step does
    summary[CODEGEN_TEMPS_MAX] = 1u;
    summary[CODEGEN_WIDES_MAX] = 1u;
    unsigned int *const device_summary = codegen_device_copy(&memory, summary, CODEGEN_SUMMARY);
    CodegenParts parts{};
    CodegenParts *const device_parts = codegen_device_copy(&memory, &parts, 1ULL);
    MachineFunction *const lane_out = codegen_device_take<MachineFunction>(&memory, 1ULL);
    // every word of the first puts starts at 0xFFFFFFFF, and every word of the last puts starts at 0, as the take left
    // it
    if ((memory.ok != 0) && (layout->out_limbs != 0u))
    {
        PLATFORM_DEVICE_LAUNCH(codegen_device_fill, codegen_device_blocks(layout->out_limbs), CODEGEN_THREADS, 0u,
                               put_first, layout->out_limbs, 0xFFFFFFFFu);
        codegen_device_launched(&memory);
    }
    if ((memory.ok != 0) && (atoms != 0u))
    {
        PLATFORM_DEVICE_LAUNCH(codegen_device_fill, codegen_device_blocks(atoms), CODEGEN_THREADS, 0u, atom_reader,
                               atoms, steps);
        codegen_device_launched(&memory);
    }
    program.put_first = put_first;
    program.put_last = put_last;
    program.atom_reader = atom_reader;
    if ((memory.ok != 0) && (steps != 0u))
    {
        PLATFORM_DEVICE_LAUNCH(codegen_device_facts, codegen_device_blocks(steps), CODEGEN_THREADS, 0u, program,
                               put_first, put_last, atom_reader, loops);
        codegen_device_launched(&memory);
    }
    if ((memory.ok != 0) && (layout->out_limbs != 0u))
    {
        PLATFORM_DEVICE_LAUNCH(codegen_device_unlaid, codegen_device_blocks(layout->out_limbs), CODEGEN_THREADS, 0u,
                               put_first, put_last, layout->out_limbs);
        codegen_device_launched(&memory);
    }
    // the loops every step writes, a loop number each, as the host's lane numbers them in a 32-bit count
    const unsigned int loop_count = (unsigned int)codegen_device_scan(&memory, loops, loop_first, steps);
    // each step's forms counted, and where each step's begin
    if ((memory.ok != 0) && (steps != 0u))
    {
        PLATFORM_DEVICE_LAUNCH(codegen_device_count, codegen_device_blocks(steps), CODEGEN_THREADS, 0u, program,
                               loop_first, counts, errors, device_summary);
        codegen_device_launched(&memory);
    }
    const unsigned long long stepped = codegen_device_scan(&memory, counts, item_first, steps);
    codegen_device_read(&memory, summary, device_summary, CODEGEN_SUMMARY);
    if ((memory.ok != 0) && (summary[CODEGEN_STEP_FAILED] != 0u))
    {
        mmgr_line_put(error, "a step is one the lane does not support");
        return 0;
    }
    if (memory.ok != 0)
    {
        PLATFORM_DEVICE_LAUNCH(codegen_device_left, 1u, 1u, 0u, device_summary, loop_count, lane_out);
        codegen_device_launched(&memory);
    }
    // phase one. The call counts the own forms of the lane through its close. It then arranges them with the item of
    // the header and the step forms, in the order that it decides them. That order is the note, the header, the first
    // form of the lane and the declarations. Then comes the body as it runs: its opening, the steps and its close
    if (memory.ok != 0)
    {
        PLATFORM_DEVICE_LAUNCH(codegen_prologue_epilogue, 1u, 1u, 0u, program, errors, device_summary, lane_out, atoms,
                               places, 0u, 5u, 0, 0u, device_parts, EMBED_NULL);
        codegen_device_launched(&memory);
    }
    codegen_device_read(&memory, &parts, device_parts, 1ULL);
    parts.count[CODEGEN_HEADER] = 1ULL;
    parts.count[CODEGEN_STEPPED] = stepped;
    const unsigned int first_parts[7] = {CODEGEN_NOTE,   CODEGEN_HEADER,  CODEGEN_LANE_OPEN, CODEGEN_DECLARATIONS,
                                         CODEGEN_OPENED, CODEGEN_STEPPED, CODEGEN_CLOSED};
    unsigned long long first_count = 0ULL;
    for (const unsigned int part : first_parts)
    {
        parts.at[part] = first_count;
        first_count += parts.count[part];
    }
    if ((memory.ok != 0) && (first_count >= CODEGEN_COUNT_MAX))
    {
        mmgr_line_put(error, "the lane contains more forms than a scan counts");
        return 0;
    }
    memory.ok = (memory.ok != 0) && tessera_job_crossed_into(device_parts, &parts, EMBED_SIZEOF(parts));
    MachineInstr *const decided = codegen_device_take<MachineInstr>(&memory, first_count);
    if ((memory.ok != 0) && (steps != 0u))
    {
        PLATFORM_DEVICE_LAUNCH(codegen_device_write, codegen_device_blocks(steps), CODEGEN_THREADS, 0u, program,
                               loop_first, counts, item_first, &decided[parts.at[CODEGEN_STEPPED]]);
        codegen_device_launched(&memory);
    }
    if (memory.ok != 0)
    {
        PLATFORM_DEVICE_LAUNCH(codegen_prologue_epilogue, 1u, 1u, 0u, program, errors, device_summary, lane_out, atoms,
                               places, 0u, 5u, 0, 0u, device_parts, decided);
        codegen_device_launched(&memory);
    }
    // the body as it runs, the opening, the steps and the close, one after another
    const MachineInstr *const body = &decided[parts.at[CODEGEN_OPENED]];
    const unsigned long long body_count =
        parts.count[CODEGEN_OPENED] + parts.count[CODEGEN_STEPPED] + parts.count[CODEGEN_CLOSED];
    // phase two: the body split into states, counted, then written. An error's label for the opening and one for each
    // step at max, and each loop the steps wrote
    MachineInstr *scheduled_instrs = EMBED_NULL;
    unsigned long long scheduled_count = 0ULL;
    unsigned int states = 0u;
    if (costs != EMBED_NULL)
    {
        Schedule device_schedule{};
        device_schedule.cost = codegen_device_copy(&memory, costs->cost, OPCODE_COUNT);
        device_schedule.budget = costs->budget;
        device_schedule.dispatch_error = codegen_device_take<MachineOperand>(&memory, (unsigned long long)steps + 1ULL);
        device_schedule.dispatch_state = codegen_device_take<unsigned int>(&memory, (unsigned long long)steps + 1ULL);
        device_schedule.dispatch_max = steps + 1u;
        device_schedule.loop_state = codegen_device_take<unsigned int>(&memory, (unsigned long long)loop_count + 1ULL);
        device_schedule.loop_count = loop_count;
        ScheduleEnd *const device_schedule_end = codegen_device_take<ScheduleEnd>(&memory, 1ULL);
        ScheduleEnd schedule_end{};
        if (memory.ok != 0)
        {
            PLATFORM_DEVICE_LAUNCH(codegen_schedule, 1u, 1u, 0u, program, device_summary, lane_out, device_schedule,
                                   costs->writes, costs->ports, body, body_count, 0ULL, EMBED_NULL,
                                   device_schedule_end);
            codegen_device_launched(&memory);
        }
        codegen_device_read(&memory, &schedule_end, device_schedule_end, 1ULL);
        scheduled_count = schedule_end.count;
        if ((memory.ok != 0) && (scheduled_count >= CODEGEN_COUNT_MAX))
        {
            mmgr_line_put(error, "the split lane contains more forms than a scan counts");
            return 0;
        }
        scheduled_instrs = codegen_device_take<MachineInstr>(&memory, scheduled_count);
        if (memory.ok != 0)
        {
            PLATFORM_DEVICE_LAUNCH(codegen_schedule, 1u, 1u, 0u, program, device_summary, lane_out, device_schedule,
                                   costs->writes, costs->ports, body, body_count, scheduled_count, scheduled_instrs,
                                   device_schedule_end);
            codegen_device_launched(&memory);
        }
        codegen_device_read(&memory, &schedule_end, device_schedule_end, 1ULL);
        states = schedule_end.states;
        report->states = schedule_end.states;
        report->max = schedule_end.max;
        report->over = schedule_end.over;
    }
    // phase three: the body's opening and the lane's end, counted, then written
    const int is_scheduled = (costs != EMBED_NULL) ? 1 : 0;
    if (memory.ok != 0)
    {
        PLATFORM_DEVICE_LAUNCH(codegen_prologue_epilogue, 1u, 1u, 0u, program, errors, device_summary, lane_out, atoms,
                               places, 5u, 7u, is_scheduled, states, device_parts, EMBED_NULL);
        codegen_device_launched(&memory);
    }
    codegen_device_read(&memory, &parts, device_parts, 1ULL);
    parts.at[CODEGEN_BODY_OPEN] = 0ULL;
    parts.at[CODEGEN_ENDING] = parts.count[CODEGEN_BODY_OPEN];
    const unsigned long long last_count = parts.count[CODEGEN_BODY_OPEN] + parts.count[CODEGEN_ENDING];
    memory.ok = (memory.ok != 0) && tessera_job_crossed_into(device_parts, &parts, EMBED_SIZEOF(parts));
    MachineInstr *const closing = codegen_device_take<MachineInstr>(&memory, last_count);
    if (memory.ok != 0)
    {
        PLATFORM_DEVICE_LAUNCH(codegen_prologue_epilogue, 1u, 1u, 0u, program, errors, device_summary, lane_out, atoms,
                               places, 5u, 7u, is_scheduled, states, device_parts, closing);
        codegen_device_launched(&memory);
    }
    // the order of the text: the note, the header, the first form of the lane and the declarations. Then the opening of
    // the body, the body, split or as it runs, and the end
    const unsigned long long head = parts.count[CODEGEN_NOTE] + parts.count[CODEGEN_HEADER] +
                                    parts.count[CODEGEN_LANE_OPEN] + parts.count[CODEGEN_DECLARATIONS];
    const unsigned long long body_written = (costs != EMBED_NULL) ? scheduled_count : body_count;
    const unsigned long long total = head + last_count + body_written;
    if ((memory.ok != 0) && (total >= CODEGEN_COUNT_MAX))
    {
        mmgr_line_put(error, "the lane contains more forms than a scan counts");
        return 0;
    }
    MachineInstr *const text = codegen_device_take<MachineInstr>(&memory, total);
    codegen_device_move(&memory, text, decided, head);
    codegen_device_move(&memory, &text[head], closing, parts.count[CODEGEN_BODY_OPEN]);
    codegen_device_move(&memory, &text[head + parts.count[CODEGEN_BODY_OPEN]],
                        (costs != EMBED_NULL) ? scheduled_instrs : body, body_written);
    codegen_device_move(&memory, &text[head + parts.count[CODEGEN_BODY_OPEN] + body_written],
                        &closing[parts.at[CODEGEN_ENDING]], parts.count[CODEGEN_ENDING]);
    codegen_device_read(&memory, summary, device_summary, CODEGEN_SUMMARY);
    if (memory.ok == 0)
    {
        mmgr_line_put(error, "the device errored on a call");
        return 0;
    }
    if (summary[CODEGEN_BROKEN] != 0u)
    {
        mmgr_line_put(error, "a form breaks the lane");
        return 0;
    }
    *text_items = text;
    *item_count = total;
    return 1;
}
#endif
