// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// codegen_output.cu: the assembly text written on the device, the step layout, and the entry points
#include "../../../../includes/platform/platform_device.h"
#include "codegen_device_internal.h"
#include "memoria_operor/memoria_operor.h"

#include "../../../../includes/platform/platform.h"

#if !defined(PLATFORM_DEVICE_ABSENT)

// The lane written on the device, in `device_arena`, which the caller frees. It comes from the step table at
// `device_steps`, in device memory, and the rest of the sizes of `layout`. The device decides its forms
// (codegen_device_decide), and splits them by `costs` where the caller gives it. It arranges them as the records of the
// assembly printer, writes them one lane to a byte, and gathers them. The records and the lanes come back to the host
// after the device arranges them. The length of the text comes back after it gathers its bytes
static int codegen_device_written(DeviceArena *device_arena, const EngineRecordLayout *layout,
                                  const DeviceRecordStep *device_steps, const AsmPrinterRuleset *text_rules,
                                  unsigned int places, const ScheduleCosts *costs, PlatformText *text,
                                  VerbaLinea *error_message)
{
    DeviceArena &memory = *device_arena;
    MachineInstr *items = EMBED_NULL;
    unsigned long long item_count = 0ULL;
    ScheduleReport report{};
    if (codegen_device_decide(device_arena, layout, device_steps, text_rules->scratch.words, text_rules->scratch.count,
                              text_rules->scalars, places, costs, &report, &items, &item_count, error_message) == 0)
    {
        return 0;
    }
    // a form given other arguments than it takes breaks the lane, counted here from none
    unsigned int summary[CODEGEN_SUMMARY] = {0u};
    unsigned int *const device_summary = codegen_device_copy(&memory, summary, CODEGEN_SUMMARY);
    // the ruleset's written forms with their lists in device memory, and the records each item takes
    AsmPrinterLists forms = asm_printer_lists(text_rules);
    forms.word_lengths = codegen_device_copy(&memory, text_rules->word_lengths.words, text_rules->word_lengths.count);
    forms.part_lanes = codegen_device_copy(&memory, text_rules->part_lanes.words, text_rules->part_lanes.count);
    forms.form_part_first =
        codegen_device_copy(&memory, text_rules->form_part_first.words, text_rules->form_part_first.count);
    forms.form_parts = codegen_device_copy(&memory, text_rules->form_parts.words, text_rules->form_parts.count);
    forms.form_placeholder_first = codegen_device_copy(&memory, text_rules->form_placeholder_first.words,
                                                       text_rules->form_placeholder_first.count);
    forms.placeholder_parameters = codegen_device_copy(&memory, text_rules->placeholder_parameters.words,
                                                       text_rules->placeholder_parameters.count);
    unsigned long long *const record_counts = codegen_device_take<unsigned long long>(&memory, item_count);
    unsigned long long *const record_first = codegen_device_take<unsigned long long>(&memory, item_count);
    if (memory.ok != 0)
    {
        PLATFORM_DEVICE_LAUNCH(codegen_device_record_counts, codegen_device_blocks(item_count), CODEGEN_THREADS, 0u,
                               forms, items, item_count, record_counts, device_summary);
        codegen_device_launched(&memory);
    }
    const unsigned long long record_count = codegen_device_scan(&memory, record_counts, record_first, item_count);
    codegen_device_read(&memory, summary, device_summary, CODEGEN_SUMMARY);
    if ((memory.ok != 0) && ((summary[CODEGEN_BROKEN] != 0u) || (record_count >= ASM_PRINTER_LANES_MAX)))
    {
        mmgr_line_put(error_message, (summary[CODEGEN_BROKEN] != 0u)
                                         ? "a form breaks the lane"
                                         : "the text contains more records than the assembly printer supports");
        return 0;
    }
    unsigned int *const records = codegen_device_take<unsigned int>(&memory, record_count * ASM_PRINTER_RECORD_LIMBS);
    unsigned long long *const record_lanes = codegen_device_take<unsigned long long>(&memory, record_count);
    unsigned long long *const lane_first = codegen_device_take<unsigned long long>(&memory, record_count);
    const embed_word record_bytes = EMBED_SIZEOF(unsigned int) * ASM_PRINTER_RECORD_LIMBS * (embed_word)record_count;
    memory.ok = (memory.ok != 0) && tessera_job_cleared(records, record_bytes);
    if (memory.ok != 0)
    {
        PLATFORM_DEVICE_LAUNCH(codegen_device_records, codegen_device_blocks(item_count), CODEGEN_THREADS, 0u, forms,
                               items, item_count, record_first, records, record_lanes);
        codegen_device_launched(&memory);
    }
    const unsigned long long lanes = codegen_device_scan(&memory, record_lanes, lane_first, record_count);
    if ((memory.ok != 0) && ((lanes >= ASM_PRINTER_LANES_MAX) || (lanes == 0ULL)))
    {
        mmgr_line_put(error_message, "the text contains more lanes than the assembly printer supports");
        return 0;
    }
    unsigned int *const index = codegen_device_take<unsigned int>(&memory, lanes);
    if (memory.ok != 0)
    {
        PLATFORM_DEVICE_LAUNCH(codegen_device_index, codegen_device_blocks(record_count), CODEGEN_THREADS, 0u, records,
                               record_count, lane_first, record_lanes, index);
        codegen_device_launched(&memory);
    }
    if (memory.ok == 0)
    {
        mmgr_line_put(error_message, "the device errored on a call");
        return 0;
    }
    // the assembly printer, arranged by the device and checked against that of the host word for word. Then the record
    // machine runs it, one lane to a byte. The call reads the offset of its output before it gives back the layout,
    // because the record stores its own copy of the offset
    EngineRecordLayout text_layout{};
    if (asm_printer_program_placed(text_rules, &text_layout, error_message) == 0)
    {
        return 0;
    }
    const unsigned int output_offset = text_layout.step_table[text_rules->program.output].out_offset;
    CycleRecord *record = EMBED_NULL;
    EngineError error{};
    const long loaded = cycle_record_load(&text_layout, &record, &error);
    key_schedule_record_release(&text_layout);
    if (loaded == CYCLE_ERROR)
    {
        mmgr_line_put(error_message, "the record machine did not load the assembly printer");
        return 0;
    }
    const unsigned int out_limbs = cycle_record_out_limbs(record);
    unsigned int *const out = codegen_device_take<unsigned int>(&memory, lanes * out_limbs);
    if (memory.ok != 0)
    {
        CycleRecordRunRequest request{};
        request.record = record;
        request.device_in[0] = records;
        request.bodies[0] = record_count;
        request.device_index = index;
        request.count = lanes;
        request.device_out = out;
        request.error = &error;
        memory.ok = cycle_record_run(&request) != CYCLE_ERROR;
    }
    cycle_record_release(record);
    // the device gathers the bytes that are not 0, in lane order
    unsigned char *const bytes = codegen_device_take<unsigned char>(&memory, lanes);
    unsigned char *const gathered = codegen_device_take<unsigned char>(&memory, lanes);

    if (memory.ok != 0)
    {
        PLATFORM_DEVICE_LAUNCH(codegen_device_bytes, codegen_device_blocks(lanes), CODEGEN_THREADS, 0u, out, lanes,
                               out_limbs, output_offset, bytes);
        codegen_device_launched(&memory);
    }
    unsigned long long written = 0ULL;
    memory.ok = (memory.ok != 0) && platform_device_bytes_selected(bytes, gathered, lanes, &written);
    char *const host_bytes =
        (char *)platform_cell_taken(written + 1ULL, platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    memory.ok = (memory.ok != 0) && (host_bytes != EMBED_NULL);
    codegen_device_read(&memory, host_bytes, (const char *)gathered, written);
    if (memory.ok == 0)
    {
        platform_cell_released(host_bytes, platform_place_g_program_owner);
        mmgr_line_put(error_message, "the device errored on a call, or the assembly printer did not run");
        return 0;
    }
    platform_text_reset(text);
    (void)mmgr_line_put_n(&text->line, host_bytes, (embed_word)written);
    platform_cell_released(host_bytes, platform_place_g_program_owner);
    return 1;
}

// why keymath's encoding, where `keymath` is 1, or key_schedule's layout errored on the program, from where it ended,
// onto `error`
static void layout_error(int keymath, const LayoutEnd *ended, VerbaLinea *error)
{
    if ((keymath != 0) && (ended->end == KEYMATH_CORE_OUTPUT))
    {
        mmgr_line_put(error, "keymath errored output ");
        mmgr_line_decimal(error, ended->at, 1u);
        return;
    }
    if (keymath != 0)
    {
        mmgr_line_put(error, "keymath errored step ");
        mmgr_line_decimal(error, ended->at, 1u);
        mmgr_line_put(error, (ended->end == KEYMATH_CORE_TABLE) ? "'s table" : "");
        return;
    }
    if (ended->end == KEY_SCHEDULE_CORE_STEP)
    {
        mmgr_line_put(error, "key_schedule errored step ");
        mmgr_line_decimal(error, ended->at, 1u);
        return;
    }
    mmgr_line_put(error, (ended->end == KEY_SCHEDULE_CORE_FILE)
                             ? "the program's registers are more limbs than the file contains"
                             : "the program's outputs are more bits than a record counts");
}

// The program of `request`, arranged on the device in `memory`, which the caller frees. The device runs the encoding of
// keymath in one thread, again with an arena twice the size while it fills the one that it has. Then it runs the
// layout of key_schedule in one thread.
//
// The step table stays in device memory at `*device_steps`. The values of the tables, one after another as keymath
// arranges those of the key, go at `*device_values`, `*value_count` words. The rest of the sizes of the program go in
// `layout`, but not its step table and the values of its tables. The host checks the request as keymath_record_encode
// and key_schedule_record_layout do before their cores run. It reads back only how each core ended, the limbs of the
// file and the bits of the record
static int layout_steps(DeviceArena *memory, const LayoutRequest *request, EngineRecordLayout *layout,
                        DeviceRecordStep **device_steps, unsigned int **device_values, unsigned long long *value_count,
                        VerbaLinea *error)
{
    int valid = (request->steps != EMBED_NULL) && (request->count != 0u) && (request->outputs != EMBED_NULL) &&
                (request->output_count != 0u) && (request->output_count <= request->count) &&
                (request->members != 0u) && (request->members <= ENGINE_RECORD_MEMBERS_MAX) &&
                (request->in_limbs != EMBED_NULL) && ((request->tables != EMBED_NULL) || (request->table_count == 0u));
    for (unsigned int member = 0u; (valid != 0) && (member < request->members); member += 1u)
    {
        valid = request->in_limbs[member] != 0u;
    }
    if (valid == 0)
    {
        mmgr_line_put(error, "the request is not a program keymath and key_schedule take");
        return 0;
    }
    if (request->count >= CODEGEN_COUNT_MAX)
    {
        mmgr_line_put(error, "the program has more steps than a scan counts");
        return 0;
    }
    const unsigned int count = request->count;
    // the values of each table in device memory, one after another, with its descriptor as a pointer to them there. A
    // table indexed by more bits than a table supports, or with no values, gives an error on the whole. That matches
    // keymath, which could not arrange the values of the key either
    unsigned long long words = 0ULL;
    for (unsigned int table = 0u; table < request->table_count; table += 1u)
    {
        const EngineRecordTable *const given = &request->tables[table];
        if ((given->index_bits > ENGINE_RECORD_TABLE_INDEX_BITS_MAX) || (given->values == EMBED_NULL))
        {
            mmgr_line_put(error, "table ");
            mmgr_line_decimal(error, table, 1u);
            mmgr_line_put(error, " is indexed by more bits than a table supports, or has no values");
            return 0;
        }
        // index_bits is at max 32, and the entry count at max 2^32
        words += (1ULL << given->index_bits) * (unsigned long long)((given->out_bits + 31u) / 32u);
    }
    unsigned int *const values = codegen_device_take<unsigned int>(memory, words);
    EngineRecordTable *const device_tables = (request->tables != EMBED_NULL)
                                                 ? codegen_device_take<EngineRecordTable>(memory, request->table_count)
                                                 : EMBED_NULL;
    unsigned long long table_first = 0ULL;
    for (unsigned int table = 0u; (memory->ok != 0) && (table < request->table_count); table += 1u)
    {
        // each table's descriptor goes to the device alone, and points at its values there
        EngineRecordTable placed = request->tables[table];
        const unsigned long long table_words =
            (1ULL << placed.index_bits) * (unsigned long long)((placed.out_bits + 31u) / 32u);
        placed.values = &values[table_first];
        memory->ok = (memory->ok != 0) && tessera_job_crossed_into(&values[table_first], request->tables[table].values,
                                                                   table_words * EMBED_SIZEOF(unsigned int));
        memory->ok =
            (memory->ok != 0) && tessera_job_crossed_into(&device_tables[table], &placed, EMBED_SIZEOF(placed));
        table_first += table_words;
    }
    // the program keymath and key_schedule read, in device memory
    const EngineRecordStep *const steps = codegen_device_copy(memory, request->steps, count);
    const unsigned int *const field_bits = (request->field_bits != EMBED_NULL)
                                               ? codegen_device_copy(memory, request->field_bits, request->fields)
                                               : EMBED_NULL;
    const unsigned int *const field_offset = (request->field_offset != EMBED_NULL)
                                                 ? codegen_device_copy(memory, request->field_offset, request->fields)
                                                 : EMBED_NULL;
    const unsigned int *const in_limbs = codegen_device_copy(memory, request->in_limbs, request->members);
    const unsigned int *const outputs = codegen_device_copy(memory, request->outputs, request->output_count);
    LayoutEnd *const device_ended = codegen_device_take<LayoutEnd>(memory, 1ULL);
    LayoutEnd ended{};
    // the encoding of keymath: the term, never-negative mark and form of each step. An arena that filled stays taken
    // until the call frees the memory, and the arenas taken are under twice the last
    EngineRecordTerm *const terms = codegen_device_take<EngineRecordTerm>(memory, count);
    unsigned char *const never_negative = codegen_device_take<unsigned char>(memory, count);
    memory->ok = (memory->ok != 0) && tessera_job_cleared(never_negative, count);
    KeymathCoreEncode encoding{};
    encoding.steps = steps;
    encoding.count = count;
    encoding.field_bits = field_bits;
    encoding.fields = request->fields;
    encoding.members = request->members;
    encoding.outputs = outputs;
    encoding.output_count = request->output_count;
    encoding.tables = device_tables;
    encoding.table_count = request->table_count;
    encoding.terms = terms;
    encoding.never_negative = never_negative;
    encoding.forms = codegen_device_take<KeymathCoreAffine>(memory, count);
    encoding.bound = codegen_device_take<unsigned int>(memory, KEYMATH_BOUND_LIMBS);
    unsigned long long capacity = (unsigned long long)count * KEYMATH_ARENA_PER_STEP;
    do
    {
        encoding.arena.terms = codegen_device_take<KeymathCoreTerm>(memory, capacity);
        encoding.arena.capacity = capacity;
        if (memory->ok != 0)
        {
            PLATFORM_DEVICE_LAUNCH(codegen_device_encode, 1u, 1u, 0u, encoding, device_ended);
            codegen_device_launched(memory);
        }
        codegen_device_read(memory, &ended, device_ended, 1ULL);
        capacity *= 2ULL;
    } while ((memory->ok != 0) && (ended.ok == 0) && (ended.end == KEYMATH_CORE_FULL));
    if ((memory->ok != 0) && (ended.ok == 0))
    {
        layout_error(1, &ended, error);
        return 0;
    }
    // key_schedule's layout: each step arranged for the device and placed, and each output placed in the record
    DeviceRecordStep *const record_steps = codegen_device_take<DeviceRecordStep>(memory, count);
    KeyScheduleCoreLayout core_layout{};
    core_layout.terms = terms;
    core_layout.step_count = count;
    core_layout.outputs = outputs;
    core_layout.output_count = request->output_count;
    core_layout.tables = device_tables;
    core_layout.table_count = request->table_count;
    core_layout.field_offset = field_offset;
    core_layout.fields = request->fields;
    core_layout.in_limbs = in_limbs;
    core_layout.reuse = request->reuse;
    core_layout.steps = record_steps;
    core_layout.last_use = codegen_device_take<unsigned int>(memory, count);
    core_layout.ending_first = codegen_device_take<unsigned int>(memory, (unsigned long long)count + 1ULL);
    core_layout.ending = codegen_device_take<unsigned int>(memory, count);
    core_layout.freed = codegen_device_take<KeyScheduleBlock>(memory, (unsigned long long)count + 1ULL);
    core_layout.table_offset =
        codegen_device_take<unsigned long long>(memory, (unsigned long long)request->table_count + 1ULL);
    ended = LayoutEnd{};
    if (memory->ok != 0)
    {
        PLATFORM_DEVICE_LAUNCH(codegen_layout, 1u, 1u, 0u, core_layout, device_ended);
        codegen_device_launched(memory);
    }
    codegen_device_read(memory, &ended, device_ended, 1ULL);
    if (memory->ok == 0)
    {
        mmgr_line_put(error, "the device errored on a call");
        return 0;
    }
    if (ended.ok == 0)
    {
        layout_error(0, &ended, error);
        return 0;
    }
    // the sizes as key_schedule_record_layout positions it out; the layout limited the file to ENGINE_RECORD_LIMBS_MAX
    // limbs and the record's bits to a 31-bit count
    EMBED_CALL(memor.set, MemoriaCfg, .dst = layout, .bytes = EMBED_SIZEOF(*layout), .val = 0);
    layout->steps = count;
    layout->members = request->members;
    layout->file_limbs = (unsigned int)ended.file_limbs;
    for (unsigned int member = 0u; member < request->members; member += 1u)
    {
        layout->in_limbs[member] = request->in_limbs[member];
    }
    layout->out_bits = (unsigned int)ended.out_bits;
    layout->out_limbs = (unsigned int)((ended.out_bits + 31ULL) / 32ULL);
    *device_steps = record_steps;
    *device_values = values;
    *value_count = words;
    return 1;
}

int codegen_device(const EngineRecordLayout *layout, const AsmPrinterRuleset *text_rules, unsigned int places,
                   const ScheduleCosts *costs, PlatformText *text, VerbaLinea *error)
{
    DeviceArena memory{};
    memory.ok = 1;
    const DeviceRecordStep *const device_steps = codegen_device_copy(&memory, layout->step_table, layout->steps);
    const int written = codegen_device_written(&memory, layout, device_steps, text_rules, places, costs, text, error);
    codegen_device_release(&memory);
    return written;
}

// the forms of the text that codegen_device_decide gives: the head, the body or its states, and the last forms
static unsigned long long codegen_device_decided_total(const CodegenCounts *counts, int scheduled)
{
    return counts->head + counts->last + ((scheduled != 0) ? counts->scheduled : counts->body);
}

// The cells that the copy of the step table and codegen_device_decide hold when the decide ends, for the lane of
// `layout`. The scans that the decide runs go on `peak`
static unsigned long long codegen_device_decided_held(const EngineRecordLayout *layout,
                                                      unsigned long long scratch_count, const CodegenCounts *counts,
                                                      int scheduled, unsigned long long *peak)
{
    const unsigned long long steps = layout->steps;
    unsigned long long atoms = 0ULL;
    for (unsigned int member = 0u; member < layout->members; member += 1u)
    {
        atoms += layout->in_limbs[member];
    }
    unsigned long long held = codegen_device_take_bytes<DeviceRecordStep>(steps);
    held += codegen_device_take_bytes<unsigned int>(scratch_count);
    held += (2ULL * codegen_device_take_bytes<unsigned int>(layout->out_limbs)) +
            codegen_device_take_bytes<unsigned int>(atoms) + (2ULL * codegen_device_take_bytes<unsigned int>(steps)) +
            (2ULL * codegen_device_take_bytes<unsigned long long>(steps)) +
            codegen_device_take_bytes<unsigned int>(steps);
    held += codegen_device_take_bytes<unsigned int>(CODEGEN_SUMMARY) + codegen_device_take_bytes<CodegenParts>(1ULL) +
            codegen_device_take_bytes<MachineFunction>(1ULL);
    codegen_device_peak(peak, held + platform_device_scanned_bytes(steps, EMBED_SIZEOF(unsigned int)));
    codegen_device_peak(peak, held + platform_device_scanned_bytes(steps, EMBED_SIZEOF(unsigned long long)));
    held += codegen_device_take_bytes<MachineInstr>(counts->head + counts->body);
    if (scheduled != 0)
    {
        held += codegen_device_take_bytes<unsigned int>(OPCODE_COUNT) +
                codegen_device_take_bytes<MachineOperand>(steps + 1ULL) +
                codegen_device_take_bytes<unsigned int>(steps + 1ULL) +
                codegen_device_take_bytes<unsigned int>((unsigned long long)counts->loops + 1ULL) +
                codegen_device_take_bytes<ScheduleEnd>(1ULL) +
                codegen_device_take_bytes<MachineInstr>(counts->scheduled);
    }
    held += codegen_device_take_bytes<MachineInstr>(counts->last);
    held += codegen_device_take_bytes<MachineInstr>(codegen_device_decided_total(counts, scheduled));
    return held;
}

unsigned long long codegen_device_lane_bytes(const EngineRecordLayout *layout, const AsmPrinterRuleset *text_rules,
                                             const CodegenCounts *counts, int scheduled, unsigned long long records,
                                             unsigned long long lanes, unsigned long long printer_load,
                                             unsigned long long printer_run)
{
    // The takes of codegen_device, in its order, each one kept until the call gives the memory back. A scan, the
    // arrangement of the assembly printer, its record and the gather of its bytes each take cells of their own while
    // they run
    unsigned long long peak = 0ULL;
    unsigned long long held = codegen_device_decided_held(layout, text_rules->scratch.count, counts, scheduled, &peak);
    const unsigned long long total = codegen_device_decided_total(counts, scheduled);
    // the takes of codegen_device_written
    held += codegen_device_take_bytes<unsigned int>(CODEGEN_SUMMARY);
    held += codegen_device_take_bytes<unsigned int>(text_rules->word_lengths.count) +
            codegen_device_take_bytes<unsigned int>(text_rules->part_lanes.count) +
            codegen_device_take_bytes<unsigned int>(text_rules->form_part_first.count) +
            codegen_device_take_bytes<unsigned int>(text_rules->form_parts.count) +
            codegen_device_take_bytes<unsigned int>(text_rules->form_placeholder_first.count) +
            codegen_device_take_bytes<unsigned int>(text_rules->placeholder_parameters.count);
    held += 2ULL * codegen_device_take_bytes<unsigned long long>(total);
    codegen_device_peak(&peak, held + platform_device_scanned_bytes(total, EMBED_SIZEOF(unsigned long long)));
    held += codegen_device_take_bytes<unsigned int>(records * ASM_PRINTER_RECORD_LIMBS) +
            (2ULL * codegen_device_take_bytes<unsigned long long>(records));
    codegen_device_peak(&peak, held + platform_device_scanned_bytes(records, EMBED_SIZEOF(unsigned long long)));
    held += codegen_device_take_bytes<unsigned int>(lanes);
    codegen_device_peak(&peak, held + asm_printer_program_bytes(&text_rules->program));
    // the load of the record of the assembly printer, then its run with its records. The record stays from its load to
    // its release
    codegen_device_peak(&peak, held + printer_load);
    held += codegen_device_take_bytes<unsigned int>(lanes * text_rules->program.layout.out_limbs);
    codegen_device_peak(&peak, held + cycle_record_bytes(&text_rules->program.layout) + printer_run);
    held += 2ULL * codegen_device_take_bytes<unsigned char>(lanes);
    codegen_device_peak(&peak, held + platform_device_selected_bytes(lanes));
    return peak;
}

int layout_device(const LayoutRequest *request, EngineRecordLayout *layout, VerbaLinea *error)
{
    DeviceArena memory{};
    memory.ok = 1;
    DeviceRecordStep *device_steps = EMBED_NULL;
    unsigned int *device_values = EMBED_NULL;
    unsigned long long value_count = 0ULL;
    EngineRecordLayout device_layout{};
    int ok = layout_steps(&memory, request, &device_layout, &device_steps, &device_values, &value_count, error);
    // the step table and the tables' values read back, arranged as key_schedule_record_layout positions them out
    if (ok != 0)
    {
        // The tables are resources of the layout, which key_schedule_record_release gives back to the pool. They last
        // past this call, and no call below the caller holds that life: the persistent tier
        device_layout.step_table = (DeviceRecordStep *)platform_cell_taken(
            (unsigned long long)device_layout.steps * EMBED_SIZEOF(DeviceRecordStep),
            (unsigned int)platform_place_g_engine_owner, PLATFORM_TIER_PERSISTENT);
        device_layout.table_values = (value_count != 0ULL)
                                         ? (unsigned int *)platform_cell_taken(
                                               (value_count + 1ULL) * EMBED_SIZEOF(unsigned int),
                                               (unsigned int)platform_place_g_engine_owner, PLATFORM_TIER_PERSISTENT)
                                         : EMBED_NULL;
        device_layout.table_word_count = value_count;
        ok = (device_layout.step_table != EMBED_NULL) &&
             ((value_count == 0ULL) || (device_layout.table_values != EMBED_NULL));
        if (ok != 0)
        {
            codegen_device_read(&memory, device_layout.step_table, device_steps, device_layout.steps);
            codegen_device_read(&memory, device_layout.table_values, device_values, value_count);
            ok = memory.ok != 0;
        }
        if (ok == 0)
        {
            mmgr_line_put(error, (memory.ok != 0) ? "the host could not store the layout read back"
                                                  : "the device errored on a call");
            key_schedule_record_release(&device_layout);
        }
    }
    codegen_device_release(&memory);
    *layout = device_layout;
    return ok;
}

unsigned long long layout_device_bytes(const LayoutRequest *request, unsigned long long arena_capacity)
{
    // the takes of layout_steps, in its order, each one kept until layout_device gives the memory back
    const unsigned long long count = request->count;
    unsigned long long words = 0ULL;
    for (unsigned int table = 0u; table < request->table_count; table += 1u)
    {
        const EngineRecordTable *const given = &request->tables[table];
        words += (1ULL << given->index_bits) * (unsigned long long)((given->out_bits + 31u) / 32u);
    }
    unsigned long long bytes = codegen_device_take_bytes<unsigned int>(words);
    bytes +=
        (request->tables != EMBED_NULL) ? codegen_device_take_bytes<EngineRecordTable>(request->table_count) : 0ULL;
    bytes += codegen_device_take_bytes<EngineRecordStep>(count);
    bytes += (request->field_bits != EMBED_NULL) ? codegen_device_take_bytes<unsigned int>(request->fields) : 0ULL;
    bytes += (request->field_offset != EMBED_NULL) ? codegen_device_take_bytes<unsigned int>(request->fields) : 0ULL;
    bytes += codegen_device_take_bytes<unsigned int>(request->members);
    bytes += codegen_device_take_bytes<unsigned int>(request->output_count);
    bytes += codegen_device_take_bytes<LayoutEnd>(1ULL);
    bytes += codegen_device_take_bytes<EngineRecordTerm>(count) + codegen_device_take_bytes<unsigned char>(count) +
             codegen_device_take_bytes<KeymathCoreAffine>(count) +
             codegen_device_take_bytes<unsigned int>(KEYMATH_BOUND_LIMBS);
    // each arena of the encode, from the first to the one that met the program, which each doubles
    unsigned long long capacity = count * KEYMATH_ARENA_PER_STEP;
    bytes += codegen_device_take_bytes<KeymathCoreTerm>(capacity);
    while (capacity < arena_capacity)
    {
        capacity *= 2ULL;
        bytes += codegen_device_take_bytes<KeymathCoreTerm>(capacity);
    }
    bytes += codegen_device_take_bytes<DeviceRecordStep>(count) + codegen_device_take_bytes<unsigned int>(count) +
             codegen_device_take_bytes<unsigned int>(count + 1ULL) + codegen_device_take_bytes<unsigned int>(count) +
             codegen_device_take_bytes<KeyScheduleBlock>(count + 1ULL) +
             codegen_device_take_bytes<unsigned long long>((unsigned long long)request->table_count + 1ULL);
    return bytes;
}

unsigned long long codegen_device_steps_bytes(const LayoutRequest *request, unsigned long long arena_capacity,
                                              unsigned long long lane_bytes)
{
    // the takes of layout_steps stay while the call writes the lane from the step table that they arranged. The lane
    // thus takes no copy of the step table
    const unsigned long long copy = codegen_device_take_bytes<DeviceRecordStep>(request->count);
    return (lane_bytes > copy) ? (layout_device_bytes(request, arena_capacity) + lane_bytes - copy) : 0ULL;
}

unsigned long long codegen_device_instrs_bytes(const EngineRecordLayout *layout, unsigned long long scratch_count,
                                               const CodegenCounts *counts, int scheduled)
{
    unsigned long long peak = 0ULL;
    const unsigned long long held = codegen_device_decided_held(layout, scratch_count, counts, scheduled, &peak);
    codegen_device_peak(&peak, held);
    return peak;
}

int codegen_device_steps(const LayoutRequest *request, const AsmPrinterRuleset *text_rules, unsigned int places,
                         const ScheduleCosts *costs, PlatformText *text, VerbaLinea *error)
{
    DeviceArena memory{};
    memory.ok = 1;
    DeviceRecordStep *device_steps = EMBED_NULL;
    unsigned int *device_values = EMBED_NULL;
    unsigned long long value_count = 0ULL;
    EngineRecordLayout device_layout{};
    const int written =
        (layout_steps(&memory, request, &device_layout, &device_steps, &device_values, &value_count, error) != 0) &&
        (codegen_device_written(&memory, &device_layout, device_steps, text_rules, places, costs, text, error) != 0);
    codegen_device_release(&memory);
    return written;
}

int codegen_device_instrs(const EngineRecordLayout *layout, const unsigned int *scratch,
                          unsigned long long scratch_count, unsigned int scalars, unsigned int places,
                          const ScheduleCosts *costs, ScheduleReport *report, PlatformArray *items, VerbaLinea *error)
{
    DeviceArena memory{};
    memory.ok = 1;
    const DeviceRecordStep *const device_steps = codegen_device_copy(&memory, layout->step_table, layout->steps);
    MachineInstr *decided = EMBED_NULL;
    unsigned long long item_count = 0ULL;
    int ok = codegen_device_decide(&memory, layout, device_steps, scratch, scratch_count, scalars, places, costs,
                                   report, &decided, &item_count, error);
    if (ok != 0)
    {
        memory.ok = platform_array_counted(items, 0ULL) && platform_array_counted(items, item_count);
        codegen_device_read(&memory, (MachineInstr *)items->cell, decided, item_count);
        ok = memory.ok != 0;
        if (ok == 0)
        {
            mmgr_line_put(error, "the device errored on a call");
        }
    }
    codegen_device_release(&memory);
    return ok;
}
#else
int codegen_device(const EngineRecordLayout *layout, const AsmPrinterRuleset *text_rules, unsigned int places,
                   const ScheduleCosts *costs, PlatformText *text, VerbaLinea *error)
{
    (void)layout;
    (void)text_rules;
    (void)places;
    (void)costs;
    (void)text;
    mmgr_line_put(error, "the build has no device");
    return 0;
}

int layout_device(const LayoutRequest *request, EngineRecordLayout *layout, VerbaLinea *error)
{
    (void)request;
    (void)layout;
    mmgr_line_put(error, "the build has no device");
    return 0;
}

unsigned long long layout_device_bytes(const LayoutRequest *request, unsigned long long arena_capacity)
{
    (void)request;
    (void)arena_capacity;
    return 0ULL;
}

unsigned long long codegen_device_lane_bytes(const EngineRecordLayout *layout, const AsmPrinterRuleset *text_rules,
                                             const CodegenCounts *counts, int scheduled, unsigned long long records,
                                             unsigned long long lanes, unsigned long long printer_load,
                                             unsigned long long printer_run)
{
    (void)layout;
    (void)text_rules;
    (void)counts;
    (void)scheduled;
    (void)records;
    (void)lanes;
    (void)printer_load;
    (void)printer_run;
    return 0ULL;
}

unsigned long long codegen_device_steps_bytes(const LayoutRequest *request, unsigned long long arena_capacity,
                                              unsigned long long lane_bytes)
{
    (void)request;
    (void)arena_capacity;
    (void)lane_bytes;
    return 0ULL;
}

unsigned long long codegen_device_instrs_bytes(const EngineRecordLayout *layout, unsigned long long scratch_count,
                                               const CodegenCounts *counts, int scheduled)
{
    (void)layout;
    (void)scratch_count;
    (void)counts;
    (void)scheduled;
    return 0ULL;
}

int codegen_device_steps(const LayoutRequest *request, const AsmPrinterRuleset *text_rules, unsigned int places,
                         const ScheduleCosts *costs, PlatformText *text, VerbaLinea *error)
{
    (void)request;
    (void)text_rules;
    (void)places;
    (void)costs;
    (void)text;
    mmgr_line_put(error, "the build has no device");
    return 0;
}

int codegen_device_instrs(const EngineRecordLayout *layout, const unsigned int *scratch,
                          unsigned long long scratch_count, unsigned int scalars, unsigned int places,
                          const ScheduleCosts *costs, ScheduleReport *report, PlatformArray *items, VerbaLinea *error)
{
    (void)layout;
    (void)scratch;
    (void)scratch_count;
    (void)scalars;
    (void)places;
    (void)costs;
    (void)report;
    (void)items;
    mmgr_line_put(error, "the build has no device");
    return 0;
}
#endif
