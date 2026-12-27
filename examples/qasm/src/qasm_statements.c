// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// qasm_statements.c: definitions, registers, application and measurement
#include "../../../includes/platform/platform.h"
#include "cellularum_laboro/cellularum_laboro.h"
#include "qasm_internal.h"

// ---------------------------------------------------------------------------------------------------------------
// statements

const QasmDefinition *qasm_definition(const QasmParser *parser, const char *name)
{
    for (unsigned int at = 0u; at < parser->definition_count; at += 1u)
    {
        if (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = parser->definitions[at].name,
                       .cap = PLATFORM_TEXT_TO_TERMINATOR, .other = name, .ci = EMBED_FALSE))
        {
            return &parser->definitions[at];
        }
    }
    return EMBED_NULL;
}

const QasmRegister *qasm_register(const QasmRegister *registers, unsigned int count, const char *name)
{
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        if (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = registers[at].name, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                       .other = name, .ci = EMBED_FALSE))
        {
            return &registers[at];
        }
    }
    return EMBED_NULL;
}

// one gate on resolved qubits: a definition's body, or a built-in
static int qasm_apply(QasmParser *parser, const char *name, const QasmToken *token, const QasmAngle *angles,
                      unsigned int angle_count, const unsigned int *qubits, unsigned int qubit_count)
{
    for (unsigned int one = 0u; one < qubit_count; one += 1u)
    {
        if (parser->measured_qubit[qubits[one]] != 0u)
        {
            {
                char formed[QASM_REASON_CAPACITY];
                VerbaLinea formed_line = mmgr_line_over(formed, EMBED_SIZEOF(formed));
                mmgr_line_put(&formed_line, "a gate follows the measure of qubit ");
                mmgr_line_decimal(&formed_line, qubits[one], 1u);
                mmgr_line_put(&formed_line, ": only a final measure is read");
                (void)mmgr_line_finish(&formed_line);
                qasm_error(parser, token, formed);
            }
            return 0;
        }
        for (unsigned int two = one + 1u; two < qubit_count; two += 1u)
        {
            if (qubits[one] == qubits[two])
            {
                {
                    char formed[QASM_REASON_CAPACITY];
                    VerbaLinea formed_line = mmgr_line_over(formed, EMBED_SIZEOF(formed));
                    mmgr_line_put(&formed_line, "the gate '");
                    mmgr_line_put(&formed_line, name);
                    mmgr_line_put(&formed_line, "' names qubit ");
                    mmgr_line_decimal(&formed_line, qubits[one], 1u);
                    mmgr_line_put(&formed_line, " twice");
                    (void)mmgr_line_finish(&formed_line);
                    qasm_error(parser, token, formed);
                }
                return 0;
            }
        }
    }
    const QasmDefinition *const definition = qasm_definition(parser, name);
    if (definition != EMBED_NULL)
    {
        if ((angle_count != definition->params) || (qubit_count != definition->args))
        {
            {
                char formed[QASM_REASON_CAPACITY];
                VerbaLinea formed_line = mmgr_line_over(formed, EMBED_SIZEOF(formed));
                mmgr_line_put(&formed_line, "the gate '");
                mmgr_line_put(&formed_line, name);
                mmgr_line_put(&formed_line, "' takes ");
                mmgr_line_decimal(&formed_line, definition->params, 1u);
                mmgr_line_put(&formed_line, " parameters and ");
                mmgr_line_decimal(&formed_line, definition->args, 1u);
                mmgr_line_put(&formed_line, " qubits");
                (void)mmgr_line_finish(&formed_line);
                qasm_error(parser, token, formed);
            }
            return 0;
        }
        if (parser->depth >= QASM_EXPAND_DEPTH_MAX)
        {
            {
                char formed[QASM_REASON_CAPACITY];
                VerbaLinea formed_line = mmgr_line_over(formed, EMBED_SIZEOF(formed));
                mmgr_line_put(&formed_line, "gate definitions nest past ");
                mmgr_line_decimal(&formed_line, QASM_EXPAND_DEPTH_MAX, 1u);
                (void)mmgr_line_finish(&formed_line);
                qasm_error(parser, token, formed);
            }
            return 0;
        }
        const QasmScope inner = {definition, angles, qubits};
        const unsigned int resume = parser->at;
        parser->at = definition->body_start;
        parser->depth += 1u;
        const int ok = qasm_statements(parser, &inner, definition->body_end);
        parser->depth -= 1u;
        parser->at = resume;
        return ok;
    }
    const QasmBuiltin *const builtin = qasm_builtin(name);
    if (builtin == EMBED_NULL)
    {
        {
            char formed[QASM_REASON_CAPACITY];
            VerbaLinea formed_line = mmgr_line_over(formed, EMBED_SIZEOF(formed));
            mmgr_line_put(&formed_line, "the gate '");
            mmgr_line_put(&formed_line, name);
            mmgr_line_put(&formed_line, "' is not defined");
            (void)mmgr_line_finish(&formed_line);
            qasm_error(parser, token, formed);
        }
        return 0;
    }
    if ((angle_count != builtin->params) || (qubit_count != builtin->qubits))
    {
        {
            char formed[QASM_REASON_CAPACITY];
            VerbaLinea formed_line = mmgr_line_over(formed, EMBED_SIZEOF(formed));
            mmgr_line_put(&formed_line, "the gate '");
            mmgr_line_put(&formed_line, name);
            mmgr_line_put(&formed_line, "' takes ");
            mmgr_line_decimal(&formed_line, builtin->params, 1u);
            mmgr_line_put(&formed_line, " parameters and ");
            mmgr_line_decimal(&formed_line, builtin->qubits, 1u);
            mmgr_line_put(&formed_line, " qubits");
            (void)mmgr_line_finish(&formed_line);
            qasm_error(parser, token, formed);
        }
        return 0;
    }
    return qasm_lower_gate(parser, name, angles, qubits, token);
}

static int qasm_argument(QasmParser *parser, const QasmRegister *registers, unsigned int count, QasmArgument *argument)
{
    char name[QASM_NAME_CAPACITY];
    const QasmToken *const token = qasm_peek(parser);
    if (!qasm_expect_ident(parser, name, EMBED_NULL))
    {
        return 0;
    }
    argument->reg = qasm_register(registers, count, name);
    if (argument->reg == EMBED_NULL)
    {
        {
            char formed[QASM_REASON_CAPACITY];
            VerbaLinea formed_line = mmgr_line_over(formed, EMBED_SIZEOF(formed));
            mmgr_line_put(&formed_line, "'");
            mmgr_line_put(&formed_line, name);
            mmgr_line_put(&formed_line, "' is not a register of this type");
            (void)mmgr_line_finish(&formed_line);
            qasm_error(parser, token, formed);
        }
        return 0;
    }
    argument->index = -1;
    if (qasm_accept(parser, "["))
    {
        unsigned int index = 0u;
        const QasmToken *const at = qasm_peek(parser);
        if (!qasm_expect_count(parser, &index) || !qasm_expect(parser, "]"))
        {
            return 0;
        }
        if (index >= argument->reg->size)
        {
            {
                char formed[QASM_REASON_CAPACITY];
                VerbaLinea formed_line = mmgr_line_over(formed, EMBED_SIZEOF(formed));
                mmgr_line_put(&formed_line, name);
                mmgr_line_put(&formed_line, "[");
                mmgr_line_decimal(&formed_line, index, 1u);
                mmgr_line_put(&formed_line, "] is past the register's ");
                mmgr_line_decimal(&formed_line, argument->reg->size, 1u);
                (void)mmgr_line_finish(&formed_line);
                qasm_error(parser, at, formed);
            }
            return 0;
        }
        argument->index = (long long)index;
    }
    return 1;
}

int qasm_application(QasmParser *parser, const QasmScope *scope)
{
    const QasmToken *const token = qasm_peek(parser);
    char name[QASM_NAME_CAPACITY];
    if (!qasm_expect_ident(parser, name, EMBED_NULL))
    {
        return 0;
    }
    QasmAngle *const angles = (QasmAngle *)platform_cell_taken(QASM_GATE_PARAMS_MAX * EMBED_SIZEOF(QasmAngle),
                                                               platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    if (!QASM_CHECK(angles != EMBED_NULL, parser, parser->error))
    {
        parser->failed = 1;
        return 0;
    }
    unsigned int angle_count = 0u;
    int ok = 1;
    if (qasm_accept(parser, "(") && !qasm_accept(parser, ")"))
    {
        do
        {
            if (angle_count == QASM_GATE_PARAMS_MAX)
            {
                {
                    char formed[QASM_REASON_CAPACITY];
                    VerbaLinea formed_line = mmgr_line_over(formed, EMBED_SIZEOF(formed));
                    mmgr_line_put(&formed_line, "a gate takes at max ");
                    mmgr_line_decimal(&formed_line, QASM_GATE_PARAMS_MAX, 1u);
                    mmgr_line_put(&formed_line, " parameters");
                    (void)mmgr_line_finish(&formed_line);
                    qasm_error(parser, qasm_peek(parser), formed);
                }
                ok = 0;
                break;
            }
            ok = qasm_expression(parser, scope, &angles[angle_count]);
            angle_count += 1u;
        } while (ok && qasm_accept(parser, ","));
        ok = ok && qasm_expect(parser, ")");
    }
    unsigned int qubits[QASM_GATE_ARGS_MAX];
    unsigned int qubit_count = 0u;
    if (ok && (scope != EMBED_NULL) && (scope->definition != EMBED_NULL))
    {
        // inside a definition: plain argument names
        do
        {
            unsigned int at = 0u;
            const QasmToken *const argument = qasm_peek(parser);
            if (!qasm_expect_ident(parser, EMBED_NULL, &at))
            {
                ok = 0;
                continue;
            }
            unsigned int found = QASM_GATE_ARGS_MAX;
            for (unsigned int arg = 0u; arg < scope->definition->args; arg += 1u)
            {
                if (qasm_tokens_equal(parser, argument, &parser->tokens[scope->definition->arg_token[arg]]))
                {
                    found = arg;
                }
            }
            if ((found == QASM_GATE_ARGS_MAX) || (qubit_count == QASM_GATE_ARGS_MAX))
            {
                qasm_error(parser, argument, "not an argument of this gate");
                ok = 0;
                continue;
            }
            qubits[qubit_count] = scope->qubits[found];
            qubit_count += 1u;
        } while (ok && qasm_accept(parser, ","));
        ok =
            ok && qasm_expect(parser, ";") && qasm_apply(parser, name, token, angles, angle_count, qubits, qubit_count);
        platform_cell_released(angles, platform_place_g_program_owner);
        return ok;
    }
    // at the top: register bits, or whole registers broadcast over their common size
    QasmArgument arguments[QASM_GATE_ARGS_MAX];
    unsigned int argument_count = 0u;
    unsigned int broadcast = 0u;
    if (ok)
    {
        do
        {
            if (argument_count == QASM_GATE_ARGS_MAX)
            {
                {
                    char formed[QASM_REASON_CAPACITY];
                    VerbaLinea formed_line = mmgr_line_over(formed, EMBED_SIZEOF(formed));
                    mmgr_line_put(&formed_line, "a gate takes at max ");
                    mmgr_line_decimal(&formed_line, QASM_GATE_ARGS_MAX, 1u);
                    mmgr_line_put(&formed_line, " qubits");
                    (void)mmgr_line_finish(&formed_line);
                    qasm_error(parser, qasm_peek(parser), formed);
                }
                ok = 0;
                continue;
            }
            const QasmToken *const at = qasm_peek(parser);
            if (!qasm_argument(parser, parser->qregs, parser->qreg_count, &arguments[argument_count]))
            {
                ok = 0;
                continue;
            }
            if (arguments[argument_count].index < 0)
            {
                if ((broadcast != 0u) && (broadcast != arguments[argument_count].reg->size))
                {
                    qasm_error(parser, at, "registers of different sizes are applied together");
                    ok = 0;
                    continue;
                }
                broadcast = arguments[argument_count].reg->size;
            }
            argument_count += 1u;
        } while (ok && qasm_accept(parser, ","));
        ok = ok && qasm_expect(parser, ";");
    }
    const unsigned int times = (broadcast != 0u) ? broadcast : 1u;
    for (unsigned int time = 0u; ok && (time < times); time += 1u)
    {
        for (unsigned int argument = 0u; argument < argument_count; argument += 1u)
        {
            const long long index = (arguments[argument].index < 0) ? (long long)time : arguments[argument].index;
            qubits[argument] = arguments[argument].reg->offset + (unsigned int)index;
        }
        ok = qasm_apply(parser, name, token, angles, angle_count, qubits, argument_count);
    }
    platform_cell_released(angles, platform_place_g_program_owner);
    return ok;
}

int qasm_measure(QasmParser *parser)
{
    const QasmToken *const token = qasm_peek(parser);
    QasmArgument from;
    QasmArgument into;
    if (!qasm_argument(parser, parser->qregs, parser->qreg_count, &from) || !qasm_expect(parser, "->") ||
        !qasm_argument(parser, parser->cregs, parser->creg_count, &into) || !qasm_expect(parser, ";"))
    {
        return 0;
    }
    if ((from.index < 0) != (into.index < 0))
    {
        qasm_error(parser, token, "a measure takes a register into a register, or a bit into a bit");
        return 0;
    }
    if ((from.index < 0) && (from.reg->size != into.reg->size))
    {
        qasm_error(parser, token, "a measure takes registers of one size");
        return 0;
    }
    const unsigned int times = (from.index < 0) ? from.reg->size : 1u;
    for (unsigned int time = 0u; time < times; time += 1u)
    {
        const unsigned int qubit = from.reg->offset + ((from.index < 0) ? time : (unsigned int)from.index);
        const unsigned int clbit = into.reg->offset + ((into.index < 0) ? time : (unsigned int)into.index);
        if (parser->measured_qubit[qubit] != 0u)
        {
            {
                char formed[QASM_REASON_CAPACITY];
                VerbaLinea formed_line = mmgr_line_over(formed, EMBED_SIZEOF(formed));
                mmgr_line_put(&formed_line, "qubit ");
                mmgr_line_decimal(&formed_line, qubit, 1u);
                mmgr_line_put(&formed_line, " is measured twice");
                (void)mmgr_line_finish(&formed_line);
                qasm_error(parser, token, formed);
            }
            return 0;
        }
        if (parser->clbit_written[clbit] != 0u)
        {
            {
                char formed[QASM_REASON_CAPACITY];
                VerbaLinea formed_line = mmgr_line_over(formed, EMBED_SIZEOF(formed));
                mmgr_line_put(&formed_line, "clbit ");
                mmgr_line_decimal(&formed_line, clbit, 1u);
                mmgr_line_put(&formed_line, " is written twice");
                (void)mmgr_line_finish(&formed_line);
                qasm_error(parser, token, formed);
            }
            return 0;
        }
        parser->measured_qubit[qubit] = 1u;
        parser->clbit_written[clbit] = 1u;
        parser->circuit->measure[qubit] = clbit + 1u;
        parser->circuit->measured += 1u;
    }
    return 1;
}
