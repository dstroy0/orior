// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// costs.c: the costs and the fields written, and the pass enumerated
#include "../../../../../../includes/parsers/who.h"
#include "../../../../../../includes/platform/platform.h"
#include "cellularum_laboro/cellularum_laboro.h"
#include "khw_learn_internal.h"
#include "memoria_operor/memoria_operor.h"

// the code of a costs question. It has the kernel places before the position, then `copies` of the form `low` and
// `high` from the position on. Then come the kernel places after the position. Where `copies` is 0, it is the kernel as
// the part accepted it
static unsigned char s_cost_code[(KHW_PLACES + KHW_COST_COPIES) * KHW_INSTRUCTION];

// A form timed on the timer register. The call puts the costs question of `copies` copies over `count` cases from
// `word` at the position, for KHW_LAUNCHES launches. The advance of the clock in the least launch and in the max launch
// goes into `least` and `max`. `clock_address` is the address of the timer register where the call timed the launches
// on it. It is 0 where the call used the event timer of the driver.
//
// The return is 1 where the part answered. It is 0 where the part refused, the gate stopped it, or nothing carried it
static int khw_cost_timed(unsigned int copies, unsigned long long low, unsigned long long high,
                          const unsigned int word[][2], unsigned int count, unsigned long long *least,
                          unsigned long long *max, unsigned int *clock_address)
{
    static RunQuestion s_cost_question;
    static RunRows s_cost_rows;
    const unsigned int after = s_kernel_places - s_probe_place - 1u;
    unsigned int places = s_kernel_places;
    khw_kernel_put(s_cost_code);
    if (copies != 0u)
    {
        for (unsigned int copy = 0u; copy < copies; copy += 1u)
        {
            (void)EMBED_CALL(parva_extremitas.wr, EndianCfg,
                             .dst = &s_cost_code[(s_probe_place + copy) * KHW_INSTRUCTION], .val = low,
                             .width = MMGR_ENDIAN_64);
            (void)EMBED_CALL(parva_extremitas.wr, EndianCfg,
                             .dst = &s_cost_code[(s_probe_place + copy) * KHW_INSTRUCTION] + 8u, .val = high,
                             .width = MMGR_ENDIAN_64);
        }
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = &s_cost_code[(s_probe_place + copies) * KHW_INSTRUCTION],
                   .src = &s_kernel_text[(s_probe_place + 1u) * KHW_INSTRUCTION],
                   .bytes = (size_t)after * KHW_INSTRUCTION);
        places = s_probe_place + copies + after;
    }
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &s_cost_question, .bytes = sizeof(s_cost_question), .val = 0);
    s_cost_question.word = s_cost_rows.word;
    s_cost_question.answered = s_cost_rows.answered;
    s_cost_question.code = s_cost_code;
    s_cost_question.code_size = (unsigned long long)places * KHW_INSTRUCTION;
    s_cost_question.registers = s_registers;
    s_cost_question.cases = count;
    s_cost_question.place = s_probe_place;
    s_cost_question.launches = KHW_LAUNCHES;
    for (unsigned int place = 0u; place < count; place += 1u)
    {
        s_cost_question.word[place][0] = word[place][0];
        s_cost_question.word[place][1] = word[place][1];
    }
    s_query_count += 1ULL;
    unsigned long long before[4] = {0ULL, 0ULL, 0ULL, 0ULL};
    run_channel_clocks(&before[0], &before[1], &before[2], &before[3]);
    const int answered = run_channel_put(&s_cost_question);
    khw_round_printed(1u, before);
    *least = s_cost_question.least;
    *max = s_cost_question.max;
    *clock_address = s_cost_question.clock_address;
    return answered && (s_cost_question.max != 0ULL);
}

// The cost of every form that the machine file names, queried (P6). The call takes each classified form whose runs
// carry every place of its relation, and which the carried-in machine file names. It takes one form for each operation
// and operand shape. It writes the form KHW_COST_COPIES times from the position on, in a question of its own, over the
// cases of its relation. It times the question over KHW_LAUNCHES launches on the timer register, read through the BAR0
// driver around each launch (cubin_run_clock.c of the carrier).
//
// The call first times the kernel alone in the same way, the reference that it reads every form against. The cost of a
// form is the advance of its least launch less that of the kernel, in clock counts over the copies. Its spread is the
// advance of the max launch less that of the least.
//
// Each is a row of the .ksc of the part at `path`. The call lets go every cost row that the file kept before to the
// .krf beside it, because one reading is for every form. Where the call timed the launches on the clock of the
// driver, because the part named no clock, it stores nothing. The program queries the clock first (learn clock). The
// return is the count timed
unsigned int khw_costs_queried(const char *path)
{
    static unsigned long long s_low[KHW_FORMS];
    static unsigned long long s_high[KHW_FORMS];
    static unsigned long long s_least[KHW_FORMS];
    static unsigned long long s_spread[KHW_FORMS];
    static unsigned int s_word[RUN_CASES_MAX][2];
    static unsigned int s_plain[RUN_CASES_MAX];
    static unsigned int s_signed[RUN_CASES_MAX];
    static unsigned int s_to_time[KHW_FORMS];
    unsigned int timed = 0u;
    // the machine file as the run carried it in, the first blob of its name. The gate uses the file as the run stores
    // it now for the costs questions. In it, the kernel places are forms before the forms that the part answered for.
    // The forms that write a word come from the carried-in file alone
    const unsigned char *machine = NULL;
    unsigned long long machine_size = 0ULL;
    char machine_name[QRY_NAME_MAX_LEN + 1u];
    const size_t named =
        qry_member_file_name(s_path, machine_name, sizeof(machine_name))
            ? EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = machine_name, .cap = PLATFORM_TEXT_TO_TERMINATOR)
            : 0u;
    unsigned long long read_at = 0ULL;
    const QryRecord *record = NULL;
    while ((named != 0u) && (machine == NULL) && qry_member_read(&read_at, &record))
    {
        if ((record->name_length == named) && (EMBED_CALL(memor.cmp, MemoriaCfg, .src = QRY_RECORD_NAME(record),
                                                          .other = machine_name, .bytes = named) == 0))
        {
            machine = QRY_RECORD_BLOB(record);
            machine_size = record->blob_length;
        }
    }
    if (machine == NULL)
    {
        {
            VerbaLinea *const output_line = platform_line_out();
            mmgr_line_put(output_line, "  khw_write: the run carried no ");
            mmgr_line_put(output_line, s_path);
            mmgr_line_put(output_line, " in, and no form is timed");
            mmgr_line_ch(output_line, '\n');
            platform_line_out_ended();
        }
        machine_size = 0ULL;
    }
    unsigned int to_time = 0u;
    for (unsigned int at = 0u; at < s_names; at += 1u)
    {
        const KhwAnswered *const form = &s_named[at];
        const int fragment = (form->frame == (unsigned int)FRAME_RELATION_COUNT) &&
                             !khw_places_whole(form->place, form->runs, s_ladder_words[form->anchor]);
        if ((form->phase == KHW_PHASE_CLASSIFIED) && !fragment &&
            khw_form_listed(machine, machine_size, form->low, form->high))
        {
            s_to_time[to_time] = at;
            to_time += 1u;
        }
    }
    khw_plan_passed("costs", (unsigned long long)to_time + 1ULL);
    // the kernel alone, the reference, over the kernel's own relation's cases
    const unsigned int kernel_count =
        (s_names != 0u)
            ? khw_anchor_cases(s_named[s_to_time[0]].anchor, s_named[s_to_time[0]].swapped, s_word, s_plain, s_signed)
            : 0u;
    unsigned long long kernel_least = 0ULL;
    unsigned long long kernel_max = 0ULL;
    unsigned int clock_address = 0u;
    if ((to_time == 0u) ||
        !khw_cost_timed(0u, 0ULL, 0ULL, s_word, kernel_count, &kernel_least, &kernel_max, &clock_address))
    {
        {
            VerbaLinea *const output_line = platform_line_out();
            mmgr_line_put(output_line, "  costs: the kernel alone could not be timed, and no form is");
            mmgr_line_ch(output_line, '\n');
            platform_line_out_ended();
        }
        return 0u;
    }
    if (clock_address == 0u)
    {
        {
            VerbaLinea *const output_line = platform_line_out();
            mmgr_line_put(output_line, "  costs: the launches were timed on the driver's clock, the part having named "
                                       "none; query the clock first (learn clock), and no cost is stored");
            mmgr_line_ch(output_line, '\n');
            platform_line_out_ended();
        }
        return 0u;
    }
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "  costs: the kernel alone, the least launch ");
        mmgr_line_decimal(output_line, kernel_least, 1u);
        mmgr_line_put(output_line, " and the max ");
        mmgr_line_decimal(output_line, kernel_max, 1u);
        mmgr_line_put(output_line, " on the timer register");
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }
    for (unsigned int each = 0u; each < to_time; each += 1u)
    {
        const KhwAnswered *const form = &s_named[s_to_time[each]];
        if (form->frame != (unsigned int)FRAME_RELATION_COUNT)
        {
            continue;
        }
        const unsigned int count = khw_anchor_cases(form->anchor, form->swapped, s_word, s_plain, s_signed);
        unsigned long long least = 0ULL;
        unsigned long long max = 0ULL;
        if (!khw_cost_timed(KHW_COST_COPIES, form->low, form->high, s_word, count, &least, &max, &clock_address) ||
            (clock_address == 0u))
        {
            continue;
        }
        s_low[timed] = form->low;
        s_high[timed] = form->high;
        s_least[timed] = (least > kernel_least) ? (least - kernel_least) : 0ULL;
        s_spread[timed] = max - least;
        {
            VerbaLinea *const output_line = platform_line_out();
            mmgr_line_put(output_line, "  cost: ");
            mmgr_line_hex(output_line, form->low, 16u);
            mmgr_line_put(output_line, " ");
            mmgr_line_hex(output_line, form->high, 16u);
            mmgr_line_put(output_line, ", ");
            mmgr_line_decimal(output_line, s_least[timed], 1u);
            mmgr_line_put(output_line, " over ");
            mmgr_line_decimal(output_line, KHW_COST_COPIES, 1u);
            mmgr_line_put(output_line, " copies above the kernel alone, the spread ");
            mmgr_line_decimal(output_line, s_spread[timed], 1u);
            mmgr_line_ch(output_line, '\n');
            platform_line_out_ended();
        }
        timed += 1u;
    }
    // the .ksc as the run stores it, with every earlier cost row let go and the rows timed now put in. The call passes
    // it whole to the writer of the run (ksc.h). It records the rows that it let go in the .krf of the part beside it
    // (krf.h)
    static KscFile s_file;
    KfileLineTable removed = {0};
    static char s_rows[KHW_FORMS][128];
    static const char *s_row[KHW_FORMS];
    const Who who = WHO_HERE;
    for (unsigned int at = 0u; at < timed; at += 1u)
    {
        // The part's .ksc keeps the cost of a form under the row `run answers <least> cost <low> <high> <spread>`.
        // Each number is in hex, as every run row writes it. The word is the least launch's advance of the clock that
        // the part names over the copies, less the kernel's alone. The question is the form and the spread of the
        // launches.
        VerbaLinea row = mmgr_line_over(s_rows[at], sizeof(s_rows[at]));
        mmgr_line_put(&row, "run answers ");
        mmgr_line_hex(&row, s_least[at], 16u);
        mmgr_line_put(&row, " cost ");
        mmgr_line_hex(&row, s_low[at], 16u);
        mmgr_line_ch(&row, ' ');
        mmgr_line_hex(&row, s_high[at], 16u);
        mmgr_line_ch(&row, ' ');
        mmgr_line_hex(&row, s_spread[at], 16u);
        (void)mmgr_line_finish(&row);
        s_row[at] = s_rows[at];
    }
    const int written = (timed != 0u) && ksc_read(&s_file, path) &&
                        ksc_rows_replaced_traced_by(&s_file, "run", "cost", s_row, timed, who, &removed) &&
                        ksc_write_by(&s_file, path, who);
    if ((timed != 0u) && !written)
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "  khw_write: ");
        mmgr_line_put(output_line, path);
        mmgr_line_put(output_line, " could not be written through the run's writer");
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }
    else if (removed.lines != 0u)
    {
        char krf[1200];
        krf_path_beside(path, krf, sizeof(krf));
        if (!krf_removed_by(krf, "ksc", "replaced", removed.line, removed.lines, who))
        {
            VerbaLinea *const output_line = platform_line_out();
            mmgr_line_put(output_line, "  khw_write: ");
            mmgr_line_decimal(output_line, removed.lines, 1u);
            mmgr_line_put(output_line, " cost rows let go from ");
            mmgr_line_put(output_line, path);
            mmgr_line_put(output_line, " could not be recorded in ");
            mmgr_line_put(output_line, krf);
            mmgr_line_ch(output_line, '\n');
            platform_line_out_ended();
        }
    }
    kfile_line_table_free(&removed);
    ksc_free(&s_file);
    return timed;
}

// The operand fields of the part, written to the .ksc of the part at `path` as `field <name> <first> <bits>`. The
// register walk and the predicate walk read them there (orior_klq_identity). They are every field row of the layout
// table `s_fields` of the instruction word (sass_nvidia.tsv, container_layout.h), the places that the assembler fills.
// The call lets go every `field` line that the file had, and keeps the rest. It passes the file whole to the writer
// of the run (ksc.h). A table that does not read leaves the file as it is
void khw_fields_written(const char *path)
{
    static ContainerLayout s_table;
    if (!container_layout_read(&s_table, s_fields))
    {
        {
            VerbaLinea *const output_line = platform_line_out();
            mmgr_line_put(output_line, "  khw_write: ");
            mmgr_line_put(output_line, s_fields);
            mmgr_line_put(output_line, " gives no fields, and ");
            mmgr_line_put(output_line, path);
            mmgr_line_put(output_line, " retains those it contains");
            mmgr_line_ch(output_line, '\n');
            platform_line_out_ended();
        }
        return;
    }
    static KscFile s_stored;
    const Who who = WHO_HERE;
    int ok = ksc_read(&s_stored, path);
    // Every `field` line let go. A run of such lines goes in one put, from the line after `back` to before `run_to`
    KfileLinesWalk walk = {0};
    unsigned int back = s_stored.lines;
    unsigned int run_to = 0u;
    int in_run = 0;
    while (ok && (back != 0u))
    {
        back -= 1u;
        const char *const line = kfile_lines_line(&s_stored, &walk, back);
        ok = line != NULL;
        const int field = ok && EMBED_CALL(cellul.starts, CatenaFinitaCfg, .src = line,
                                           .cap = PLATFORM_TEXT_TO_TERMINATOR, .other = "field ", .ci = EMBED_FALSE);
        run_to = (field && !in_run) ? (back + 1u) : run_to;
        ok = ok && (field || !in_run || kfile_lines_replaced(&s_stored, back + 1u, run_to, NULL, 0u));
        in_run = field;
    }
    ok = ok && (!in_run || kfile_lines_replaced(&s_stored, 0u, run_to, NULL, 0u));
    kfile_lines_walk_end(&walk);
    for (unsigned int at = 0u; ok && (at < s_table.rows); at += 1u)
    {
        if (s_table.row[at].type != LAYOUT_FIELD)
        {
            continue;
        }
        char line[LAYOUT_NAME_MAX_LEN + 48u];
        {
            VerbaLinea buffer_line = mmgr_line_over(line, sizeof(line));
            mmgr_line_put(&buffer_line, "field ");
            mmgr_line_put(&buffer_line, s_table.row[at].name);
            mmgr_line_put(&buffer_line, " ");
            mmgr_line_decimal(&buffer_line, s_table.row[at].offset, 1u);
            mmgr_line_put(&buffer_line, " ");
            mmgr_line_decimal(&buffer_line, s_table.row[at].width, 1u);
            (void)mmgr_line_finish(&buffer_line);
        }
        ok = ksc_line_add(&s_stored, line);
    }
    if (!ok || !ksc_write_by(&s_stored, path, who))
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "  khw_write: the fields could not be written to ");
        mmgr_line_put(output_line, path);
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }
    ksc_free(&s_stored);
}

// The register-run probes of `form`, emitted. Each run goes to the number of each of the two registers that the kernel
// left a case word in. That is a question of the position, and the round goes to the carrier. These are the questions
// that khw_fields_queried puts after its turns, which the turn of a single bit never makes. The disassembler of the
// vendor reads them before the part does
static void khw_enumerate_runs(const KhwAnswered *form, const unsigned int word[1][2])
{
    if (form->runs == 0u)
    {
        return;
    }
    khw_round_emptied();
    for (unsigned int run = 0u; run < form->runs; run += 1u)
    {
        unsigned long long low = form->low;
        unsigned long long high = form->high;
        khw_run_write(&low, &high, form->first[run], form->last[run], KHW_FIRST_REGISTER);
        khw_pooled(s_probe_place, low, high, word, 1u);
        low = form->low;
        high = form->high;
        khw_run_write(&low, &high, form->first[run], form->last[run], KHW_SECOND_REGISTER);
        khw_pooled(s_probe_place, low, high, word, 1u);
    }
    khw_round_carried();
}

// The questions of the position, emitted with no part, for the disassembler of the vendor to read back. They are the
// fields and register-runs of each known form, and the call carries none. A dry run gives them to the run (`orior
// protocol cross`).
//
// Where `forms` names a blob of the run that holds forms that an earlier run learned, the call reads every form in it.
// It turns the bits of each one at a time: its fields, and with them every bit that a widen step would turn. It sets
// its runs to the two registers. Where `forms` names none, the call turns the bits of the own position form of the
// kernel alone.
//
// The position and the forms belong to the protocol, read from a part before. The vendor names none of the questions,
// and no byte of its knowledge enters a form. This is how the program tunes the process against questions that the
// part did not answer yet, with no part
void khw_enumerate(unsigned int place, const char *forms)
{
    s_probe_place = place;
    const unsigned int word[1][2] = {{3u, 5u}};
    const unsigned int known = (forms != NULL) ? khw_forms_read(forms) : 0u;
    if (known == 0u)
    {
        KhwAnswered form;
        EMBED_CALL(memor.set, MemoriaCfg, .dst = &form, .bytes = sizeof(form), .val = 0);
        form.low = EMBED_CALL(parva_extremitas.rd, EndianCfg, .src = &s_kernel_text[place * KHW_INSTRUCTION],
                              .width = MMGR_ENDIAN_64);
        form.high = EMBED_CALL(parva_extremitas.rd, EndianCfg, .src = &s_kernel_text[place * KHW_INSTRUCTION] + 8u,
                               .width = MMGR_ENDIAN_64);
        khw_turns_queried(&form, word);
        return;
    }
    for (unsigned int at = 0u; at < known; at += 1u)
    {
        khw_turns_queried(&s_named[at], word);
        khw_enumerate_runs(&s_named[at], word);
    }
}
