// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// writings.c: the forms of the machine file that write a register from registers, predicates and numbers alone. Each
// goes to the protocol with its result, its register sources and its truth table as places
#include "../../../platform/platform.h"
#include "cellularum_laboro/cellularum_laboro.h"
#include "khw_machine_write_internal.h"
#include "memoria_operor/memoria_operor.h"

// the sign an operand carries back as its text, since the reader of the parts cuts it off
static const char *writings_mark(unsigned int mark)
{
    return (mark == SASS_MARK_NEGATE) ? "-" : (mark == SASS_MARK_INVERT) ? "~" : (mark == SASS_MARK_NOT) ? "!" : "";
}

// 1 where the protocol puts `form` in its search. The form writes its first operand, a register, and it neither
// transfers control nor waits. Every operand is a register, a predicate or a number, which reach no memory and no own
// state of the part. At least one operand past the first is a register, and at max WRITINGS_BLOB_SOURCES are
static int writings_form_fits(const SassForm *form)
{
    if ((form->operands < 2u) || (form->type[0] != SASS_OPERAND_REGISTER) ||
        sass_operation_control_or_wait(form->operation) ||
        EMBED_CALL(cellul.starts, CatenaFinitaCfg, .src = form->operation, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                   .other = "NOP", .ci = EMBED_FALSE))
    {
        return 0;
    }
    unsigned int sources = 0u;
    for (unsigned int at = 0u; at < form->operands; at += 1u)
    {
        const unsigned int type = form->type[at];
        if ((type != SASS_OPERAND_REGISTER) && (type != SASS_OPERAND_PREDICATE) && (type != SASS_OPERAND_IMMEDIATE))
        {
            return 0;
        }
        sources += ((at != 0u) && (type == SASS_OPERAND_REGISTER)) ? 1u : 0u;
    }
    return (sources != 0u) && (sources <= WRITINGS_BLOB_SOURCES);
}

// the operand of `form` that is a number whose field is eight bits wide, a truth table of three inputs. It is the
// count of operands where none is
static unsigned int writings_table(const SassForm *form)
{
    for (unsigned int operand = 1u; operand < form->operands; operand += 1u)
    {
        unsigned int width = 0u;
        for (unsigned int at = 0u; at < form->runs; at += 1u)
        {
            width += (form->run[at].operand == operand) ? (form->run[at].last - form->run[at].first + 1u) : 0u;
        }
        if ((form->type[operand] == SASS_OPERAND_IMMEDIATE) && (width == 8u))
        {
            return operand;
        }
    }
    return form->operands;
}

// `operand`, which begins with a register token, onto `line` with that token as the place `place`. The call drops a
// .hi, and keeps every other suffix
static void writings_placed(const char *operand, char place, VerbaLinea *line)
{
    size_t length = 0u;
    if (operand[0] == 'R')
    {
        length = (operand[1] == 'Z') ? 2u
                                     : (1u + EMBED_CALL(cellul.span, CatenaFinitaCfg, .src = operand + 1,
                                                        .cap = PLATFORM_TEXT_TO_TERMINATOR, .other = "0123456789"));
    }
    const char *const rest = operand + length;
    const size_t rest_length =
        EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = rest, .cap = PLATFORM_TEXT_TO_TERMINATOR) -
        (sass_high_half(operand) ? 3u : 0u);
    mmgr_line_ch(line, '{');
    mmgr_line_ch(line, place);
    mmgr_line_ch(line, '}');
    (void)mmgr_line_put_n(line, rest, rest_length);
}

// `form` as a row of the blob into `row`: its count of register sources and whether it holds a truth table. Then its
// text with each as a place. 1, or 0 where the form's text does not read as its operands or does not fit the row
static int writings_row(const SassForm *form, WritingsBlobRow *row)
{
    EMBED_CALL(memor.set, MemoriaCfg, .dst = row, .bytes = sizeof(*row), .val = 0);
    SassInstructionParts parts;
    sass_instruction_read(form->text, &parts);
    if (parts.operands != form->operands)
    {
        return 0;
    }
    const unsigned int table = writings_table(form);
    VerbaLinea line = mmgr_line_over(row->text, sizeof(row->text));
    mmgr_line_put(&line, parts.operation);
    unsigned int sources = 0u;
    for (unsigned int operand = 0u; operand < parts.operands; operand += 1u)
    {
        mmgr_line_put(&line, (operand == 0u) ? " " : ", ");
        mmgr_line_put(&line, writings_mark(parts.mark[operand]));
        if (parts.type[operand] == SASS_OPERAND_REGISTER)
        {
            // a place is one character, and the sources are at max WRITINGS_BLOB_SOURCES
            const char place = (operand == 0u) ? WRITINGS_BLOB_RESULT : (char)(WRITINGS_BLOB_SOURCE + sources);
            sources += (operand != 0u) ? 1u : 0u;
            writings_placed(parts.operand[operand], place, &line);
        }
        else if (operand == table)
        {
            mmgr_line_ch(&line, '{');
            mmgr_line_ch(&line, WRITINGS_BLOB_TABLE);
            mmgr_line_ch(&line, '}');
        }
        else
        {
            mmgr_line_put(&line, parts.operand[operand]);
        }
    }
    const int fits = mmgr_line_ok(&line) != 0;
    (void)mmgr_line_finish(&line);
    row->sources = sources;
    row->table = (table < form->operands) ? 1u : 0u;
    return fits;
}

int khw_writings_appended(const char *path, const char *answers)
{
    if (!sass_machine_read(&s_machine, path))
    {
        return 0;
    }
    static WritingsBlobRow s_rows[SASS_MACHINE_FORMS];
    unsigned int written = 0u;
    for (unsigned int at = 0u; at < s_machine.forms; at += 1u)
    {
        const SassForm *const form = &s_machine.form[at];
        if (writings_form_fits(form) && writings_row(form, &s_rows[written]))
        {
            written += 1u;
        }
    }
    const unsigned long long bytes = (unsigned long long)written * sizeof(WritingsBlobRow);
    const QryShared *const run = qry_member_run();
    const int appended = (run != NULL) && (qry_member_append(answers, s_rows, bytes, QRY_ORDINARY) != 0);
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "  orior_khw_machine_write: ");
        mmgr_line_decimal(output_line, written, 1u);
        mmgr_line_put(output_line, " of the ");
        mmgr_line_decimal(output_line, s_machine.forms, 1u);
        mmgr_line_put(output_line, " forms write a register from registers, predicates and numbers alone");
        mmgr_line_put(output_line, appended ? ", appended as " : ", not appended as ");
        mmgr_line_put(output_line, answers);
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }
    return appended;
}
