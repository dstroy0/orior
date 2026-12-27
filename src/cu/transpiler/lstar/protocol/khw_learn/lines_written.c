// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// lines_written.c: the calls of lines_written.h, with the steps that only they take
#include "lines_written.h"
#include "../../../../../../includes/compute/transpiler/transpiler_frame_relation/transpiler_frame_relation_calls.h"
#include "../../../../../../includes/compute/transpiler/transpiler_ladder/transpiler_ladder_calls.h"
#include "../../../../../../includes/compute/transpiler/transpiler_wide_relation/transpiler_wide_relation_calls.h"
#include "../../../../../../includes/file_defs/kernel_blob/assembled_blob.h"
#include "../../../../../../includes/file_defs/kernel_blob/kernel_blob.h"
#include "../../../../../../includes/file_defs/khw/khw_write/khw_write.h"
#include "../../../../../../includes/file_defs/krf/krf.h"
#include "../../../../../../includes/file_defs/ksc/ksc.h"
#include "../../../../../../includes/file_defs/qry/writer/qry_member.h"
#include "../../../../../../includes/file_defs/vendor_writer_run.h"
#include "../../../../../../includes/platform/platform.h"
#include "../../../../../../includes/text/parsers/line_read.h"
#include "../../../../../../includes/text/parsers/who.h"
#include "../../../vendor_bin_layouts/container_layout.h"
#include "../../../vendor_bin_layouts/nvidia/cubin_safe.h"
#include "../../../vendor_bin_layouts/nvidia/sass_machine.h"
#include "../gate/survivors.h"
#include "../order/scheduler.h"
#include "../query/answer_read.h"
#include "../teacher/run_channel.h"
#include "cellularum_laboro/cellularum_laboro.h"
#include "endian/endian.h"
#include "forms_read.h"
#include "frame_relation.h"
#include "khw_learn_internal.h"
#include "memoria_operor/memoria_operor.h"
#include "verba_scribo/verba_scribo.h"
#include "wide_relation.h"

int khw_seed_table_marked(const char *rest)
{
    const char *cursor = rest;
    char mark[2];
    return line_word(&cursor, mark, EMBED_SIZEOF(mark)) && (mark[0] == 'T');
}

// the line of a round, printed. It has how many questions the round put, and the seconds that its airlock and its
// carrier took. The call reads them from the clocks of the channel against `airlock_before` and `carried_before`,
// which the program read before the round
void khw_round_printed(unsigned int count, const unsigned long long before[4])
{
    unsigned long long now[4] = {0ULL, 0ULL, 0ULL, 0ULL};
    run_channel_clocks(&now[0], &now[1], &now[2], &now[3]);
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "  round: ");
        mmgr_line_decimal(output_line, count, 1u);
        mmgr_line_put(output_line, " question(s), airlock ");
        mmgr_line_fixed(output_line, (double)((double)(now[0] - before[0]) / 1e9), 2u, 0u, EMBED_FALSE);
        mmgr_line_put(output_line, " s (pop ");
        mmgr_line_fixed(output_line, (double)((double)(now[1] - before[1]) / 1e9), 2u, 0u, EMBED_FALSE);
        mmgr_line_put(output_line, " s, cross ");
        mmgr_line_fixed(output_line, (double)((double)(now[2] - before[2]) / 1e9), 2u, 0u, EMBED_FALSE);
        mmgr_line_put(output_line, " s), carrier ");
        mmgr_line_fixed(output_line, (double)((double)(now[3] - before[3]) / 1e9), 2u, 0u, EMBED_FALSE);
        mmgr_line_put(output_line, " s");
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }
    // the line reaches the console as the round ends, not when a pipe's block fills
    platform_line_flushed();
}

// The bits `first` to `last` of `form` as one run at the tuple place `place`, of the type `type`. The runs that the
// turns found inside those bits give way to it, and the runs keep the order of their first bits
void khw_field_placed(KhwAnswered *form, unsigned int first, unsigned int last, unsigned int place, unsigned int type)
{
    KhwAnswered copy = *form;
    copy.runs = 0u;
    int placed = 0;
    for (unsigned int run = 0u; run < form->runs; run += 1u)
    {
        if (!placed && (form->first[run] > first) && (copy.runs < KHW_RUNS))
        {
            copy.first[copy.runs] = first;
            copy.last[copy.runs] = last;
            copy.place[copy.runs] = place;
            copy.type[copy.runs] = type;
            copy.runs += 1u;
            placed = 1;
        }
        if (((form->first[run] >= first) && (form->last[run] <= last)) || (copy.runs == KHW_RUNS))
        {
            continue;
        }
        copy.first[copy.runs] = form->first[run];
        copy.last[copy.runs] = form->last[run];
        copy.place[copy.runs] = form->place[run];
        copy.type[copy.runs] = form->type[run];
        copy.runs += 1u;
    }
    if (!placed && (copy.runs < KHW_RUNS))
    {
        copy.first[copy.runs] = first;
        copy.last[copy.runs] = last;
        copy.place[copy.runs] = place;
        copy.type[copy.runs] = type;
        copy.runs += 1u;
    }
    *form = copy;
}

// The branch word with the distance `distance` in bytes, through `low` and `high`. It is the self branch of the
// `measuring_stick` with its distance set. Its schedule is that of a safe word: the longest stall, no yield, no
// barrier, a wait on every barrier, and no reuse
void khw_branch_word(unsigned long long distance, unsigned long long *low, unsigned long long *high)
{
    const unsigned long long steps =
        (distance / (unsigned long long)SASS_BRANCH_STEP) & ((1ULL << SASS_BRANCH_BITS) - 1ULL);
    const unsigned long long low_bits = ~0ULL << SASS_BRANCH_FIRST;
    const unsigned long long high_bits = (1ULL << (SASS_BRANCH_FIRST + SASS_BRANCH_BITS - 64u)) - 1ULL;
    const unsigned long long schedule = ~0ULL << (SASS_STALL_FIRST - 64u);
    *low = (CUBIN_BRANCH_STICK_LOW & ~low_bits) | (steps << SASS_BRANCH_FIRST);
    *high = (CUBIN_BRANCH_STICK_HIGH & ~(high_bits | schedule)) | (steps >> (64u - SASS_BRANCH_FIRST)) |
            ((unsigned long long)SASS_STALL_MAX_LEN << (SASS_STALL_FIRST - 64u)) |
            ((unsigned long long)SASS_BARRIER_NONE << (SASS_WRITE_BARRIER_FIRST - 64u)) |
            ((unsigned long long)SASS_BARRIER_NONE << (SASS_READ_BARRIER_FIRST - 64u)) |
            ((unsigned long long)SASS_WAIT_EVERY << (SASS_WAIT_FIRST - 64u));
}

// The row `row` put in the .ksc of the part at `path` in place of every row of the question `question`. The rows that
// the call lets go go in the .krf beside it, as khw_late_written records its own
void khw_branch_written(const char *path, const char *question, const char *row)
{
    static KscFile s_file;
    KfileLineTable removed = {0};
    const Who who = WHO_HERE;
    const char *const rows[1] = {row};
    const int written = ksc_read(&s_file, path) &&
                        ksc_rows_replaced_traced_by(&s_file, "run", question, rows, 1u, who, &removed) &&
                        ksc_write_by(&s_file, path, who);
    if (!written)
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
        krf_path_beside(path, krf, EMBED_SIZEOF(krf));
        if (!krf_removed_by(krf, "ksc", "replaced", removed.line, removed.lines, who))
        {
            VerbaLinea *const output_line = platform_line_out();
            mmgr_line_put(output_line, "  khw_write: ");
            mmgr_line_decimal(output_line, removed.lines, 1u);
            mmgr_line_put(output_line, " branch rows let go from ");
            mmgr_line_put(output_line, path);
            mmgr_line_put(output_line, " could not be recorded in ");
            mmgr_line_put(output_line, krf);
            mmgr_line_ch(output_line, '\n');
            platform_line_out_ended();
        }
    }
    kfile_line_table_free(&removed);
    ksc_free(&s_file);
}

// The operand fields of the part, written to the .ksc of the part at `path` as `field <name> <first> <bits>`. The
// register walk and the predicate walk read them there (orior_klq_identity). They are every field row of the layout
// table `fields` of the instruction word (sass_nvidia.tsv, container_layout.h), the places that the assembler fills.
// The call lets go every `field` line that the file had, and keeps the rest. It passes the file whole to the writer
// of the run (ksc.h). A table that does not read leaves the file as it is
void khw_fields_written(const char *path, const char *fields)
{
    static ContainerLayout s_table;
    if (!container_layout_read(&s_table, fields))
    {
        {
            VerbaLinea *const output_line = platform_line_out();
            mmgr_line_put(output_line, "  khw_write: ");
            mmgr_line_put(output_line, fields);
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
        ok = line != EMBED_NULL;
        const int field = ok && EMBED_CALL(cellul.starts, CatenaFinitaCfg, .src = line,
                                           .cap = PLATFORM_TEXT_TO_TERMINATOR, .other = "field ", .ci = EMBED_FALSE);
        run_to = (field && !in_run) ? (back + 1u) : run_to;
        ok = ok && (field || !in_run || kfile_lines_replaced(&s_stored, back + 1u, run_to, EMBED_NULL, 0u));
        in_run = field;
    }
    ok = ok && (!in_run || kfile_lines_replaced(&s_stored, 0u, run_to, EMBED_NULL, 0u));
    kfile_lines_walk_end(&walk);
    for (unsigned int at = 0u; ok && (at < s_table.rows); at += 1u)
    {
        if (s_table.row[at].type != LAYOUT_FIELD)
        {
            continue;
        }
        char line[LAYOUT_NAME_MAX_LEN + 48u];
        {
            VerbaLinea buffer_line = mmgr_line_over(line, EMBED_SIZEOF(line));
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

// The runs at `*cursor` into `memory`. The return is 1, or 0 with `access` '\0' where the line carries none or a run
// lies past the two words
int khw_seed_memory_read(const char **cursor, KhwSeedMemory *memory)
{
    EMBED_CALL(memor.set, MemoriaCfg, .dst = memory, .bytes = EMBED_SIZEOF(*memory), .val = 0);
    char access[2];
    KhwSeedMemory read;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &read, .bytes = EMBED_SIZEOF(read), .val = 0);
    if (!line_word(cursor, access, EMBED_SIZEOF(access)) || ((access[0] != 'L') && (access[0] != 'S')) ||
        !line_unsigned(cursor, &read.address_first) || !line_unsigned(cursor, &read.address_bits) ||
        !line_unsigned(cursor, &read.offset_first) || !line_unsigned(cursor, &read.offset_bits) ||
        !line_number(cursor, 1, &read.named_low) || !line_number(cursor, 1, &read.named_high))
    {
        return 0;
    }
    if ((read.address_bits == 0u) || (read.address_bits > 64u) || (read.address_first > 128u - read.address_bits) ||
        (read.offset_bits > 64u) || (read.offset_first > 128u - read.offset_bits))
    {
        return 0;
    }
    // the qualifier masks are both there or both 0
    if (!line_number(cursor, 1, &read.qualifier_low) || !line_number(cursor, 1, &read.qualifier_high))
    {
        read.qualifier_low = 0ULL;
        read.qualifier_high = 0ULL;
    }
    read.access = access[0];
    *memory = read;
    return 1;
}

// the line of a seed `form` that entered the working set
void khw_seed_entered_printed(const KhwAnswered *form)
{
    char relation[64];
    VerbaLinea *const output_line = platform_line_out();
    mmgr_line_put(output_line, "    seed ");
    mmgr_line_put_columns(output_line, khw_relation_named(form, 1, relation, EMBED_SIZEOF(relation)), 14u);
    mmgr_line_put(output_line, " ");
    mmgr_line_hex(output_line, form->low, 16u);
    mmgr_line_put(output_line, " ");
    mmgr_line_hex(output_line, form->high, 16u);
    mmgr_line_put(output_line, "  discovered, its turns retained for a cross-check");
    mmgr_line_ch(output_line, '\n');
    platform_line_out_ended();
}

// the line of a round of `seeds` seeds, of which `entered` entered the working set
void khw_seeds_printed(unsigned int seeds, unsigned int entered)
{
    VerbaLinea *const output_line = platform_line_out();
    mmgr_line_put(output_line, "  seeds: ");
    mmgr_line_decimal(output_line, seeds, 1u);
    mmgr_line_put(output_line, " queried their relation, ");
    mmgr_line_decimal(output_line, entered, 1u);
    mmgr_line_put(output_line, " answered one and entered the working set");
    mmgr_line_ch(output_line, '\n');
    platform_line_out_ended();
}

// the line of the forms of the working set that gained their address from the listing, `put` of them
void khw_listed_addresses_printed(unsigned int put)
{
    VerbaLinea *const output_line = platform_line_out();
    mmgr_line_put(output_line, "  listed addresses: ");
    mmgr_line_decimal(output_line, put, 1u);
    mmgr_line_put(output_line, " frame loads and stores of the working set took the address run of the listing");
    mmgr_line_ch(output_line, '\n');
    platform_line_out_ended();
}

// The operation of the load text `text`, its first word, into `operation` of `room` bytes. The result is 1, or 0 where
// the text has no word or the word passes the room
int khw_late_operation(const char *text, char *operation, embed_word room)
{
    const embed_word space =
        EMBED_CALL(cellul.span, CatenaFinitaCfg, .src = text, .cap = PLATFORM_TEXT_TO_TERMINATOR, .other = " \t");
    const embed_word word = EMBED_CALL(cellul.span_not, CatenaFinitaCfg, .src = &text[space],
                                       .cap = PLATFORM_TEXT_TO_TERMINATOR, .other = " \t\r\n");
    if ((word == 0u) || (word >= room))
    {
        return 0;
    }
    VerbaLinea operation_line = mmgr_line_over(operation, room);
    mmgr_line_put_max(&operation_line, &text[space], word);
    const int fits = mmgr_line_ok(&operation_line);
    (void)mmgr_line_finish(&operation_line);
    return fits;
}

// 1 where the .ksc at `path` answers `operation` late: a row `run answers <late> late <operation> ...` whose answer is
// not 0
int khw_late_answered(const char *path, const char *operation)
{
    static KscFile s_file;
    static KscRow s_row;
    char question[64];
    VerbaLinea question_line = mmgr_line_over(question, EMBED_SIZEOF(question));
    mmgr_line_put(&question_line, "late ");
    mmgr_line_put(&question_line, operation);
    mmgr_line_ch(&question_line, ' ');
    if (!mmgr_line_ok(&question_line))
    {
        return 0;
    }
    (void)mmgr_line_finish(&question_line);
    int late = 0;
    ksc_read(&s_file, path);
    KfileLinesWalk walk = {0};
    for (unsigned int at = 0u; at < s_file.lines; at += 1u)
    {
        if (ksc_row_read(kfile_lines_line(&s_file, &walk, at), "run", &s_row) &&
            EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = s_row.answer, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                       .other = "answers", .ci = EMBED_FALSE) &&
            EMBED_CALL(cellul.starts, CatenaFinitaCfg, .src = s_row.question, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                       .other = question, .ci = EMBED_FALSE))
        {
            late = (s_row.value != 0ULL) ? 1 : late;
        }
    }
    kfile_lines_walk_end(&walk);
    ksc_free(&s_file);
    return late;
}

// The row `row` put in the .ksc of the part at `path` in place of every row of the question `late <operation>`. The
// rows that the call lets go go in the .krf beside it, as khw_costs_queried records its own
void khw_late_written(const char *path, const char *operation, const char *row)
{
    static KscFile s_file;
    char prefix[64];
    VerbaLinea prefix_line = mmgr_line_over(prefix, EMBED_SIZEOF(prefix));
    mmgr_line_put(&prefix_line, "late ");
    mmgr_line_put(&prefix_line, operation);
    (void)mmgr_line_finish(&prefix_line);
    KfileLineTable removed = {0};
    const Who who = WHO_HERE;
    const char *const rows[1] = {row};
    const int written = ksc_read(&s_file, path) &&
                        ksc_rows_replaced_traced_by(&s_file, "run", prefix, rows, 1u, who, &removed) &&
                        ksc_write_by(&s_file, path, who);
    if (!written)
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
        krf_path_beside(path, krf, EMBED_SIZEOF(krf));
        if (!krf_removed_by(krf, "ksc", "replaced", removed.line, removed.lines, who))
        {
            VerbaLinea *const output_line = platform_line_out();
            mmgr_line_put(output_line, "  khw_write: ");
            mmgr_line_decimal(output_line, removed.lines, 1u);
            mmgr_line_put(output_line, " late rows let go from ");
            mmgr_line_put(output_line, path);
            mmgr_line_put(output_line, " could not be recorded in ");
            mmgr_line_put(output_line, krf);
            mmgr_line_ch(output_line, '\n');
            platform_line_out_ended();
        }
    }
    kfile_line_table_free(&removed);
    ksc_free(&s_file);
}

// The row `row` put in the .ksc of the part at `path` in place of every row of the question `question`. The rows that
// the call lets go go in the .krf beside it, as khw_branch_written records its own
void khw_reach_written(const char *path, const char *question, const char *row)
{
    static KscFile s_file;
    KfileLineTable removed = {0};
    const Who who = WHO_HERE;
    const char *const rows[1] = {row};
    const int written = ksc_read(&s_file, path) &&
                        ksc_rows_replaced_traced_by(&s_file, "run", question, rows, 1u, who, &removed) &&
                        ksc_write_by(&s_file, path, who);
    if (!written)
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
        krf_path_beside(path, krf, EMBED_SIZEOF(krf));
        if (!krf_removed_by(krf, "ksc", "replaced", removed.line, removed.lines, who))
        {
            VerbaLinea *const output_line = platform_line_out();
            mmgr_line_put(output_line, "  khw_write: ");
            mmgr_line_decimal(output_line, removed.lines, 1u);
            mmgr_line_put(output_line, " reach rows let go from ");
            mmgr_line_put(output_line, path);
            mmgr_line_put(output_line, " could not be recorded in ");
            mmgr_line_put(output_line, krf);
            mmgr_line_ch(output_line, '\n');
            platform_line_out_ended();
        }
    }
    kfile_line_table_free(&removed);
    ksc_free(&s_file);
}

// The rows `rows`, `count` of them, put in the .ksc of the part at `path` in place of every stale row that it kept.
// The rows that the call lets go go in the .krf beside it, as khw_costs_queried records its own
void khw_stale_written(const char *path, const char *const *rows, unsigned int count)
{
    static KscFile s_file;
    KfileLineTable removed = {0};
    const Who who = WHO_HERE;
    const int written = (count != 0u) && ksc_read(&s_file, path) &&
                        ksc_rows_replaced_traced_by(&s_file, "run", "stale", rows, count, who, &removed) &&
                        ksc_write_by(&s_file, path, who);
    if ((count != 0u) && !written)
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
        krf_path_beside(path, krf, EMBED_SIZEOF(krf));
        if (!krf_removed_by(krf, "ksc", "replaced", removed.line, removed.lines, who))
        {
            VerbaLinea *const output_line = platform_line_out();
            mmgr_line_put(output_line, "  khw_write: ");
            mmgr_line_decimal(output_line, removed.lines, 1u);
            mmgr_line_put(output_line, " stale rows let go from ");
            mmgr_line_put(output_line, path);
            mmgr_line_put(output_line, " could not be recorded in ");
            mmgr_line_put(output_line, krf);
            mmgr_line_ch(output_line, '\n');
            platform_line_out_ended();
        }
    }
    kfile_line_table_free(&removed);
    ksc_free(&s_file);
}

// The seed `low` and `high` of a guarded read, with the predicates of a form of the machine file. The machine file is
// `size` bytes at `bytes`. The key is the first `key_bits` bits of the instruction, fewer than 64. The form is the
// first with the operation key of the seed whose runs tie a bit to the predicate that it combines. Where no such form
// has the key, the form is the first with the key.
//
// The form writes a predicate at the place of the answer. That place is the last place of its runs. The form also
// combines a predicate that has no place. A tied run is no predicate run.
//
// P0 goes into each predicate run at the place of the answer. The bits of the form go into the combined predicate.
// Where a tied run is the bit past the combined predicate, that bit takes the bit of the form. The call turns it once
// for each other tied run where the seed and the form differ. Thus the combined predicate leaves the comparison as it
// is, under the operation of the seed.
//
// Each other bit stays as the seed has it, because another run can turn the comparison. A predicate run with no place
// that is not the combined predicate is such a run. The place of the not bit goes into `not_place`, or KHW_NOT_NONE
// where the form has none. The result is 1, or 0 where no form has the key, and the seed stays as it was
int khw_predicates_listed(const unsigned char *bytes, unsigned long long size, unsigned int key_bits,
                          unsigned long long *low, unsigned long long *high, unsigned int *not_place)
{
    const unsigned long long key = (1ULL << key_bits) - 1ULL;
    *not_place = KHW_NOT_NONE;
    for (unsigned int pass = 0u; pass < 2u; pass += 1u)
    {
        // the first pass takes only a form with a tied bit, and the second takes any form
        const unsigned int want_tied = 1u - pass;
        unsigned long long at = 0ULL;
        char line[512];
        while (line_read(bytes, size, &at, line, EMBED_SIZEOF(line)))
        {
            char operation[64];
            char types[256];
            char runs[KHW_RUNS * 16u];
            unsigned long long listed_low = 0ULL;
            unsigned long long listed_high = 0ULL;
            const char *opening = line + 5;
            if (!EMBED_CALL(cellul.starts, CatenaFinitaCfg, .src = line, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                            .other = "form ", .ci = EMBED_FALSE) ||
                !khw_form_line_read(&opening, operation, EMBED_SIZEOF(operation), types, EMBED_SIZEOF(types),
                                    &listed_low, &listed_high) ||
                (((listed_low ^ *low) & key) != 0ULL) || !line_word(&opening, runs, EMBED_SIZEOF(runs)))
            {
                continue;
            }
            unsigned int operand[KHW_RUNS];
            unsigned int first[KHW_RUNS];
            unsigned int last[KHW_RUNS];
            unsigned int place[KHW_RUNS];
            unsigned int tied[KHW_RUNS];
            const unsigned int count = khw_forms_runs_read(runs, operand, first, last, place, tied);
            unsigned int answer = 0u;
            for (unsigned int run = 0u; run < count; run += 1u)
            {
                answer = ((place[run] != KHW_PLACE_NONE) && (place[run] > answer)) ? place[run] : answer;
            }
            // The combined predicate is the first predicate run with no place that a tied run follows. That tied run is
            // the not bit. Where no tied run follows such a run, the combined predicate is the first of them
            int written = 0;
            unsigned int combined = count;
            unsigned int not_run = count;
            for (unsigned int run = 0u; run < count; run += 1u)
            {
                const int predicate = khw_forms_operand_predicate(types, operand[run]) && (tied[run] == 0u);
                written = written || (predicate && (place[run] == answer));
                combined = (predicate && (place[run] == KHW_PLACE_NONE) && (combined == count)) ? run : combined;
                for (unsigned int next = 0u;
                     predicate && (place[run] == KHW_PLACE_NONE) && (not_run == count) && (next < count); next += 1u)
                {
                    const int follows = (tied[next] != 0u) && (first[next] == (last[run] + 1u));
                    not_run = follows ? next : not_run;
                    combined = follows ? run : combined;
                }
            }
            if (!written || (combined == count) || ((want_tied != 0u) && (not_run == count)))
            {
                continue;
            }
            // the not bit: the form's, turned once for each other tied bit where the seed and the form differ
            unsigned int not_bit =
                (not_run != count) ? khw_forms_bit_read(listed_low, listed_high, first[not_run]) : 0u;
            for (unsigned int run = 0u; (not_run != count) && (run < count); run += 1u)
            {
                not_bit ^= ((tied[run] != 0u) && (run != not_run))
                               ? (khw_forms_bit_read(*low, *high, first[run]) ^
                                  khw_forms_bit_read(listed_low, listed_high, first[run]))
                               : 0u;
            }
            for (unsigned int run = 0u; run < count; run += 1u)
            {
                const int predicate = khw_forms_operand_predicate(types, operand[run]) && (tied[run] == 0u);
                if (predicate && (place[run] == answer))
                {
                    khw_forms_bits_taken(low, high, 0ULL, 0ULL, first[run], last[run]);
                }
                else if (predicate && (run == combined))
                {
                    khw_forms_bits_taken(low, high, listed_low, listed_high, first[run], last[run]);
                }
            }
            if (not_run != count)
            {
                const unsigned long long set = (not_bit != 0u) ? ~0ULL : 0ULL;
                khw_forms_bits_taken(low, high, set, set, first[not_run], first[not_run]);
                *not_place = first[not_run];
            }
            return 1;
        }
    }
    return 0;
}

// the relation and the encoding of `form`, at the start of a line
static void khw_form_line_begun(VerbaLinea *output_line, const KhwAnswered *form)
{
    char relation[64];
    mmgr_line_put(output_line, "    ");
    mmgr_line_put_columns(output_line, khw_relation_named(form, 1, relation, EMBED_SIZEOF(relation)), 14u);
    mmgr_line_put(output_line, " ");
    mmgr_line_hex(output_line, form->low, 16u);
    mmgr_line_put(output_line, " ");
    mmgr_line_hex(output_line, form->high, 16u);
}

void khw_form_widened_printed(const KhwAnswered *form, int discover)
{
    VerbaLinea *const output_line = platform_line_out();
    khw_form_line_begun(output_line, form);
    if (discover != 0)
    {
        mmgr_line_put(output_line, "  discovered, its turns retained for a cross-check");
    }
    else
    {
        mmgr_line_put(output_line, "  ");
        mmgr_line_decimal(output_line, form->runs, 1u);
        mmgr_line_put(output_line, " runs, ");
        mmgr_line_decimal(output_line, form->survivors, 1u);
        mmgr_line_put(output_line, " surviving");
    }
    mmgr_line_ch(output_line, '\n');
    platform_line_out_ended();
}

void khw_frame_kept_printed(const KhwAnswered *form, unsigned int place, int discover)
{
    VerbaLinea *const output_line = platform_line_out();
    khw_form_line_begun(output_line, form);
    mmgr_line_put(output_line, "  place ");
    mmgr_line_decimal(output_line, place, 1u);
    mmgr_line_put(output_line, ", ");
    mmgr_line_decimal(output_line, form->survivors, 1u);
    mmgr_line_put(output_line, " surviving");
    mmgr_line_put(output_line, (discover != 0) ? ", its turns await a cross-check" : "");
    mmgr_line_ch(output_line, '\n');
    platform_line_out_ended();
}
