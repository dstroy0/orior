// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// qasm_read.c: declarations, statements, the header and the reader
#include "../../../includes/platform/platform.h"
#include "memoria_operor/memoria_operor.h"
#include "qasm_internal.h"

static int qasm_declare(QasmParser *parser, int quantum)
{
    char name[QASM_NAME_CAPACITY];
    const QasmToken *const token = qasm_peek(parser);
    unsigned int size = 0u;
    if (!qasm_expect_ident(parser, name, EMBED_NULL) || !qasm_expect(parser, "[") ||
        !qasm_expect_count(parser, &size) || !qasm_expect(parser, "]") || !qasm_expect(parser, ";"))
    {
        return 0;
    }
    QasmRegister *const registers = (quantum != 0) ? parser->qregs : parser->cregs;
    unsigned int *const count = (quantum != 0) ? &parser->qreg_count : &parser->creg_count;
    unsigned int *const total = (quantum != 0) ? &parser->circuit->qubits : &parser->circuit->clbits;
    const unsigned int max = (quantum != 0) ? QASM_QUBITS_MAX : QASM_CLBITS_MAX;
    if ((qasm_register(parser->qregs, parser->qreg_count, name) != EMBED_NULL) ||
        (qasm_register(parser->cregs, parser->creg_count, name) != EMBED_NULL))
    {
        {
            char formed[QASM_REASON_CAPACITY];
            VerbaLinea formed_line = mmgr_line_over(formed, EMBED_SIZEOF(formed));
            mmgr_line_put(&formed_line, "the register '");
            mmgr_line_put(&formed_line, name);
            mmgr_line_put(&formed_line, "' is declared twice");
            (void)mmgr_line_finish(&formed_line);
            qasm_error(parser, token, formed);
        }
        return 0;
    }
    if ((size == 0u) || (*count == QASM_REGISTERS_MAX) || ((*total + size) > max))
    {
        char formed[QASM_REASON_CAPACITY];
        VerbaLinea formed_line = mmgr_line_over(formed, EMBED_SIZEOF(formed));
        mmgr_line_put(&formed_line, "past ");
        mmgr_line_decimal(&formed_line, max, 1u);
        mmgr_line_put(&formed_line, (quantum != 0) ? " qubits: the index names a record by 32 bits"
                                                   : " clbits: an outcome is one 64-bit word");
        (void)mmgr_line_finish(&formed_line);
        qasm_error(parser, token, formed);
        return 0;
    }
    {
        VerbaLinea buffer_line = mmgr_line_over(registers[*count].name, QASM_NAME_CAPACITY);
        mmgr_line_put(&buffer_line, name);
        (void)mmgr_line_finish(&buffer_line);
    }
    registers[*count].offset = *total;
    registers[*count].size = size;
    *count += 1u;
    *total += size;
    return 1;
}

// The definitions taken in one cell, at the count of the gate tokens. Each definition starts at a gate token. The
// tokens thus bound them. The definitions last past this call until the read gives back the parser: the persistent tier
static int qasm_definitions_taken(QasmParser *parser)
{
    unsigned int gates = 0u;
    for (unsigned int at = 0u; at < parser->token_count; at += 1u)
    {
        gates += ((parser->tokens[at].type == QASM_TOKEN_IDENT) && qasm_token_is(parser, &parser->tokens[at], "gate"))
                     ? 1u
                     : 0u;
    }
    // one definition at least, so that a text of no gate still takes a cell
    parser->definition_capacity = (gates != 0u) ? gates : 1u;
    parser->definitions =
        (QasmDefinition *)platform_cell_taken((embed_word)parser->definition_capacity * EMBED_SIZEOF(QasmDefinition),
                                              platform_place_g_program_owner, PLATFORM_TIER_PERSISTENT);
    if (!QASM_CHECK(parser->definitions != EMBED_NULL, parser, parser->error))
    {
        parser->failed = 1;
        return 0;
    }
    return 1;
}

static int qasm_define(QasmParser *parser)
{
    if (!QASM_CHECK(parser->definition_count < parser->definition_capacity, parser, parser->error))
    {
        parser->failed = 1;
        return 0;
    }
    QasmDefinition *const definition = &parser->definitions[parser->definition_count];
    EMBED_CALL(memor.set, MemoriaCfg, .dst = definition, .bytes = EMBED_SIZEOF(*definition), .val = 0);
    const QasmToken *const token = qasm_peek(parser);
    if (!qasm_expect_ident(parser, definition->name, EMBED_NULL))
    {
        return 0;
    }
    if (qasm_definition(parser, definition->name) != EMBED_NULL)
    {
        {
            char formed[QASM_REASON_CAPACITY];
            VerbaLinea formed_line = mmgr_line_over(formed, EMBED_SIZEOF(formed));
            mmgr_line_put(&formed_line, "the gate '");
            mmgr_line_put(&formed_line, definition->name);
            mmgr_line_put(&formed_line, "' is defined twice");
            (void)mmgr_line_finish(&formed_line);
            qasm_error(parser, token, formed);
        }
        return 0;
    }
    if (qasm_accept(parser, "(") && !qasm_accept(parser, ")"))
    {
        do
        {
            if (definition->params == QASM_GATE_PARAMS_MAX)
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
                return 0;
            }
            if (!qasm_expect_ident(parser, EMBED_NULL, &definition->param_token[definition->params]))
            {
                return 0;
            }
            definition->params += 1u;
        } while (qasm_accept(parser, ","));
        if (!qasm_expect(parser, ")"))
        {
            return 0;
        }
    }
    do
    {
        if (definition->args == QASM_GATE_ARGS_MAX)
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
            return 0;
        }
        if (!qasm_expect_ident(parser, EMBED_NULL, &definition->arg_token[definition->args]))
        {
            return 0;
        }
        definition->args += 1u;
    } while (qasm_accept(parser, ","));
    if (!qasm_expect(parser, "{"))
    {
        return 0;
    }
    definition->body_start = parser->at;
    while ((qasm_peek(parser)->type != QASM_TOKEN_END) && !qasm_token_is(parser, qasm_peek(parser), "}"))
    {
        parser->at += 1u;
    }
    definition->body_end = parser->at;
    if (!qasm_expect(parser, "}"))
    {
        return 0;
    }
    parser->definition_count += 1u;
    return 1;
}

// statements up to the token `end`: inside a definition (scope set) only gates and barriers
int qasm_statements(QasmParser *parser, const QasmScope *scope, unsigned int end)
{
    const int top = (scope == EMBED_NULL) || (scope->definition == EMBED_NULL);
    while ((parser->failed == 0) && (parser->at < end) && (qasm_peek(parser)->type != QASM_TOKEN_END))
    {
        const QasmToken *const token = qasm_peek(parser);
        if (token->type != QASM_TOKEN_IDENT)
        {
            qasm_error(parser, token, "a statement was expected here");
            return 0;
        }
        if (qasm_token_is(parser, token, "barrier"))
        {
            parser->at += 1u;
            while ((qasm_peek(parser)->type != QASM_TOKEN_END) && !qasm_accept(parser, ";"))
            {
                parser->at += 1u;
            }
            continue;
        }
        if (top && qasm_token_is(parser, token, "include"))
        {
            parser->at += 1u;
            const QasmToken *const file = qasm_peek(parser);
            if ((file->type != QASM_TOKEN_STRING) || !qasm_token_is(parser, file, "\"qelib1.inc\""))
            {
                qasm_error(parser, file, "only \"qelib1.inc\" is included: its gates are built in");
                return 0;
            }
            parser->at += 1u;
            if (!qasm_expect(parser, ";"))
            {
                return 0;
            }
            continue;
        }
        if (top && (qasm_token_is(parser, token, "qreg") || qasm_token_is(parser, token, "creg")))
        {
            parser->at += 1u;
            if (!qasm_declare(parser, qasm_token_is(parser, token, "qreg")))
            {
                return 0;
            }
            continue;
        }
        if (top && qasm_token_is(parser, token, "gate"))
        {
            parser->at += 1u;
            if (!qasm_define(parser))
            {
                return 0;
            }
            continue;
        }
        if (top && qasm_token_is(parser, token, "measure"))
        {
            parser->at += 1u;
            if (!qasm_measure(parser))
            {
                return 0;
            }
            continue;
        }
        if (qasm_token_is(parser, token, "opaque") || qasm_token_is(parser, token, "reset") ||
            qasm_token_is(parser, token, "if") || qasm_token_is(parser, token, "measure") ||
            qasm_token_is(parser, token, "OPENQASM") || qasm_token_is(parser, token, "include") ||
            qasm_token_is(parser, token, "gate") || qasm_token_is(parser, token, "qreg") ||
            qasm_token_is(parser, token, "creg"))
        {
            char name[QASM_NAME_CAPACITY];
            qasm_token_name(parser, token, name);
            char formed[QASM_REASON_CAPACITY];
            VerbaLinea formed_line = mmgr_line_over(formed, EMBED_SIZEOF(formed));
            mmgr_line_ch(&formed_line, '\'');
            mmgr_line_put(&formed_line, name);
            mmgr_line_put(&formed_line, top ? "' is not read: only unitary gates and a final measure are"
                                            : "' is not read inside a gate definition");
            (void)mmgr_line_finish(&formed_line);
            qasm_error(parser, token, formed);
            return 0;
        }
        if (!qasm_application(parser, scope))
        {
            return 0;
        }
    }
    return parser->failed == 0;
}

static int qasm_header(QasmParser *parser)
{
    const QasmToken *const token = qasm_peek(parser);
    if (!qasm_token_is(parser, token, "OPENQASM"))
    {
        qasm_error(parser, token, "a program opens with OPENQASM 2.0;");
        return 0;
    }
    parser->at += 1u;
    const QasmToken *const version = qasm_peek(parser);
    if ((version->type != QASM_TOKEN_NUMBER) ||
        !(qasm_token_is(parser, version, "2.0") || qasm_token_is(parser, version, "2")))
    {
        qasm_error(parser, version, "only OpenQASM 2.0 is read");
        return 0;
    }
    parser->at += 1u;
    return qasm_expect(parser, ";");
}

long qasm_read(const QasmReadRequest *request, QasmCircuit *circuit)
{
    if ((request == EMBED_NULL) || (request->error == EMBED_NULL))
    {
        return QASM_ERROR;
    }
    EngineError *const error = request->error;
    if (!QASM_CHECK((circuit != EMBED_NULL) && ((request->text != EMBED_NULL) || (request->path != EMBED_NULL)),
                    request, error))
    {
        return QASM_ERROR;
    }
    EMBED_CALL(memor.set, MemoriaCfg, .dst = circuit, .bytes = EMBED_SIZEOF(*circuit), .val = 0);
    platform_array_begun(&circuit->gates, EMBED_SIZEOF(QasmGate), platform_place_g_program_owner,
                         PLATFORM_TIER_MOVABLE);
    char *owned = EMBED_NULL;
    const char *text = request->text;
    embed_word length = request->length;
    if (text == EMBED_NULL)
    {
        PlatformFile *const file = platform_file_open(request->path, "rb");
        if (!engine_io_check(file != EMBED_NULL, ENGINE_MODULE_QASM, __LINE__, request->path, error))
        {
            if (request->reason != EMBED_NULL)
            {
                VerbaLinea buffer_line = mmgr_line_over(request->reason, request->reason_capacity);
                mmgr_line_put(&buffer_line, request->path);
                mmgr_line_put(&buffer_line, ": could not be opened");
                (void)mmgr_line_finish(&buffer_line);
            }
            return QASM_ERROR;
        }
        // the file's byte count first, then one cell of that count and one byte more, so that an empty file has a cell
        int sized = platform_file_seek(file, 0L, PLATFORM_FILE_FROM_END) == 0;
        const long size = sized ? platform_file_tell(file) : -1L;
        sized = sized && (size >= 0L) && (platform_file_seek(file, 0L, PLATFORM_FILE_FROM_START) == 0);
        // a size checked non-negative above is the file's byte count
        length = sized ? (embed_word)size : 0u;
        owned = sized
                    ? (char *)platform_cell_taken(length + 1u, platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY)
                    : EMBED_NULL;
        if ((owned != EMBED_NULL) && (platform_file_read_items(owned, 1u, length, file) != length))
        {
            platform_cell_released(owned, platform_place_g_program_owner);
            owned = EMBED_NULL;
        }
        platform_file_close(file);
        if (!QASM_CHECK(owned != EMBED_NULL, request, error))
        {
            return QASM_ERROR;
        }
        text = owned;
    }
    QasmParser *const parser = (QasmParser *)platform_cell_cleared(
        1u, EMBED_SIZEOF(QasmParser), platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    if (!QASM_CHECK(parser != EMBED_NULL, request, error))
    {
        platform_cell_released(owned, platform_place_g_program_owner);
        return QASM_ERROR;
    }
    parser->path = (request->path != EMBED_NULL) ? request->path : "<text>";
    parser->text = text;
    parser->length = length;
    parser->circuit = circuit;
    parser->reason = request->reason;
    parser->reason_capacity = request->reason_capacity;
    parser->error = error;
    int ok = qasm_fixed_constants(parser) && qasm_lex(parser) && qasm_definitions_taken(parser) &&
             qasm_header(parser) && qasm_statements(parser, EMBED_NULL, 0xFFFFFFFFu);
    if (ok && (circuit->qubits == 0u))
    {
        qasm_error(parser, qasm_peek(parser), "no qreg is declared");
        ok = 0;
    }
    if (ok && (circuit->measured == 0u))
    {
        // no measure: every qubit is read, qubit i into clbit i
        if (circuit->qubits > QASM_CLBITS_MAX)
        {
            qasm_error(parser, qasm_peek(parser), "no measure, and more qubits than an outcome can represent");
            ok = 0;
        }
        for (unsigned int qubit = 0u; ok && (qubit < circuit->qubits); qubit += 1u)
        {
            circuit->measure[qubit] = qubit + 1u;
        }
        if (ok)
        {
            circuit->measured = circuit->qubits;
            circuit->clbits = (circuit->clbits > circuit->qubits) ? circuit->clbits : circuit->qubits;
            circuit->measured_all_by_default = 1u;
        }
    }
    platform_cell_released(parser->tokens, platform_place_g_program_owner);
    platform_cell_released(parser->definitions, platform_place_g_program_owner);
    platform_cell_released(parser, platform_place_g_program_owner);
    platform_cell_released(owned, platform_place_g_program_owner);
    if (!ok)
    {
        qasm_release(circuit);
        return QASM_ERROR;
    }
    return 0L;
}

void qasm_release(QasmCircuit *circuit)
{
    if (circuit == EMBED_NULL)
    {
        return;
    }
    platform_array_ended(&circuit->gates);
    circuit->gate_count = 0u;
}

void qasm_bitstring(const QasmCircuit *circuit, unsigned long long outcome, char *text, embed_word capacity)
{
    embed_word at = 0u;
    for (unsigned int clbit = circuit->clbits; (clbit > 0u) && ((at + 1u) < capacity); clbit -= 1u)
    {
        text[at] = (((outcome >> (clbit - 1u)) & 1ULL) != 0ULL) ? '1' : '0';
        at += 1u;
    }
    if (capacity != 0u)
    {
        text[at] = '\0';
    }
}

void qasm_units_decimal(const unsigned int units[QASM_WIDE_LIMBS], unsigned int places, char *text, embed_word capacity)
{
    OriorExactInteger value;
    OriorExactInteger scale;
    OriorExactInteger integer_part;
    OriorExactInteger part;
    qasm_wide_to_exact(units, &value);
    qasm_exact_power_of_two(&scale, 2u * QASM_FRACTION_BITS);
    if ((orior_exact_divide(&value, &scale, &integer_part, &part) != ORIOR_EXACT_OK) ||
        (orior_exact_scale_by_ten(&part, places) != ORIOR_EXACT_OK) ||
        (orior_exact_divide(&part, &scale, &part, &value) != ORIOR_EXACT_OK))
    {
        {
            VerbaLinea buffer_line = mmgr_line_over(text, capacity);
            mmgr_line_put(&buffer_line, "?");
            (void)mmgr_line_finish(&buffer_line);
        }
        return;
    }
    char digits[64];
    unsigned long long fraction = qasm_exact_small(&part);
    for (unsigned int at = places; at > 0u; at -= 1u)
    {
        digits[at - 1u] = (char)('0' + (fraction % 10ULL));
        fraction /= 10ULL;
    }
    digits[(places < 63u) ? places : 63u] = '\0';
    {
        VerbaLinea buffer_line = mmgr_line_over(text, capacity);
        mmgr_line_decimal(&buffer_line, qasm_exact_small(&integer_part), 1u);
        mmgr_line_put(&buffer_line, ".");
        mmgr_line_put(&buffer_line, digits);
        (void)mmgr_line_finish(&buffer_line);
    }
}
