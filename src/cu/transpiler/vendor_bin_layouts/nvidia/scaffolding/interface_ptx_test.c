// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// The interface's PTX test (engine_table.md item 11(f) 4). The interface runs interface_ptx_probe, one question a
// process. First come the membership queries: every arithmetic, test and conversion form of ptx.krs checked against the
// host's integers. Then come the illegal operations, each queried from a fresh process, since a fault on the device
// leaves its context unusable. After each, a fresh process whose device answers. The first argument is
// interface_ptx_probe's path, the second a folder for the probes' output.
#include "../../../../../../includes/base/error_frame/error_note.h"
#include "../../../../../../includes/platform/platform.h"
#include "../../../lstar/interface/interface.h"
#include "cellularum_laboro/cellularum_laboro.h"
#include "memoria_operor/memoria_operor.h"

#define INTERFACE_PTX_CAPACITY 65536u
// a question's limit: the membership queries assemble and run a kernel for each question
#define INTERFACE_PTX_LIMIT 600000000ULL

typedef struct
{
    const char *probe;
    const char *folder;
    unsigned int checks;
    unsigned int failed;
} InterfacePtxTest;

static char s_interface_ptx_output[INTERFACE_PTX_CAPACITY];

static void interface_ptx_check(InterfacePtxTest *test, int passed, const char *what)
{
    test->checks += 1u;
    test->failed += passed ? 0u : 1u;
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "  ");
        mmgr_line_put(output_line, passed ? "ok  " : "FAIL");
        mmgr_line_put(output_line, " ");
        mmgr_line_put(output_line, what);
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }
}

// one question queried of the probe in a process of its own, its answer and its output printed whole; 0 where the
// interface itself failed
static int interface_ptx_probe(const InterfacePtxTest *test, const char *question, InterfaceAnswer *answer)
{
    char path[1024];
    {
        VerbaLinea buffer_line = mmgr_line_over(path, EMBED_SIZEOF(path));
        mmgr_line_put(&buffer_line, test->folder);
        mmgr_line_put(&buffer_line, "/");
        mmgr_line_put(&buffer_line, question);
        mmgr_line_put(&buffer_line, ".out");
        (void)mmgr_line_finish(&buffer_line);
    }
    const char *const command[] = {test->probe, question, EMBED_NULL};
    const InterfaceProbe probe = {command, path, INTERFACE_PTX_LIMIT};
    EMBED_CALL(memor.set, MemoriaCfg, .dst = answer, .bytes = EMBED_SIZEOF(*answer), .val = 0);
    answer->output = s_interface_ptx_output;
    answer->output_capacity = EMBED_SIZEOF(s_interface_ptx_output);
    EngineError error;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &error, .bytes = EMBED_SIZEOF(error), .val = 0);
    if (interface_probe_run(&probe, answer, &error) != 0L)
    {
        {
            VerbaLinea *const output_line = platform_line_out();
            mmgr_line_put(output_line, "  ");
            mmgr_line_put(output_line, question);
            mmgr_line_put(output_line, ": the interface failed, module ");
            mmgr_line_decimal_signed(output_line, (int)error.module);
            mmgr_line_put(output_line, " site ");
            mmgr_line_decimal(output_line, error.site, 1u);
            mmgr_line_put(output_line, " status ");
            mmgr_line_decimal_signed(output_line, error.status);
            mmgr_line_ch(output_line, '\n');
            platform_line_out_ended();
        }
        return 0;
    }
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "  ");
        mmgr_line_put(output_line, question);
        mmgr_line_put(output_line, ": ");
        mmgr_line_put(output_line, interface_ending_name(answer->ending));
        mmgr_line_put(output_line, ", code ");
        mmgr_line_decimal(output_line, answer->code, 1u);
        mmgr_line_put(output_line, " (0x");
        mmgr_line_hex(output_line, answer->code, 1u);
        mmgr_line_put(output_line, "), fault ");
        mmgr_line_put(output_line, interface_fault_name(answer->fault));
        mmgr_line_put(output_line, ", ");
        mmgr_line_decimal(output_line, answer->output_bytes, 1u);
        mmgr_line_put(output_line, " bytes of output, ");
        mmgr_line_decimal(output_line, answer->microseconds / 1000000ULL, 1u);
        mmgr_line_put(output_line, ".");
        mmgr_line_decimal(output_line, answer->microseconds % 1000000ULL, 6u);
        mmgr_line_put(output_line, " s");
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, s_interface_ptx_output);
        platform_line_out_ended();
    }
    return 1;
}

// a fresh process whose device answers 6 + 7
static void interface_ptx_alive(InterfacePtxTest *test, const char *after)
{
    InterfaceAnswer answer;
    char what[256];
    const int result = interface_ptx_probe(test, "alive", &answer);
    {
        VerbaLinea buffer_line = mmgr_line_over(what, EMBED_SIZEOF(what));
        mmgr_line_put(&buffer_line, "a fresh probe after ");
        mmgr_line_put(&buffer_line, after);
        mmgr_line_put(&buffer_line, ": the device answers 6 + 7 = 0x0000000d");
        (void)mmgr_line_finish(&buffer_line);
    }
    interface_ptx_check(test,
                        result && (answer.ending == INTERFACE_ENDING_EXITED) && (answer.code == 0ULL) &&
                            (EMBED_CALL(cellul.find, CatenaFinitaCfg, .src = s_interface_ptx_output,
                                        .cap = PLATFORM_TEXT_TO_TERMINATOR, .other = "answered 0000000d",
                                        .other_cap = PLATFORM_TEXT_TO_TERMINATOR, .ci = EMBED_FALSE) != EMBED_NULL),
                        what);
}

// an illegal operation, on which the device gives an error. The probe prints the CUDA error and exits 3. `error` names
// that error, where the caller gives it
static void interface_ptx_error(InterfacePtxTest *test, const char *question, const char *error, const char *what)
{
    InterfaceAnswer answer;
    const int result = interface_ptx_probe(test, question, &answer);
    const int named = (error == EMBED_NULL)
                          ? (EMBED_CALL(cellul.find, CatenaFinitaCfg, .src = s_interface_ptx_output,
                                        .cap = PLATFORM_TEXT_TO_TERMINATOR, .other = "error ",
                                        .other_cap = PLATFORM_TEXT_TO_TERMINATOR, .ci = EMBED_FALSE) != EMBED_NULL)
                          : (EMBED_CALL(cellul.find, CatenaFinitaCfg, .src = s_interface_ptx_output,
                                        .cap = PLATFORM_TEXT_TO_TERMINATOR, .other = error,
                                        .other_cap = PLATFORM_TEXT_TO_TERMINATOR, .ci = EMBED_FALSE) != EMBED_NULL);
    interface_ptx_check(test, result && (answer.ending == INTERFACE_ENDING_EXITED) && (answer.code == 3ULL) && named,
                        what);
}

int program_main(int count, char **arguments)
{
    if (count < 3)
    {
        {
            EngineNote engine_note;
            engine_note_begun(&engine_note);
            mmgr_line_put(&engine_note.line, "  interface_ptx_test: <interface_ptx_probe> <output folder>");
            mmgr_line_ch(&engine_note.line, '\n');
            engine_note_written(&engine_note);
        }
        return 2;
    }
    InterfacePtxTest test = {arguments[1], arguments[2], 0u, 0u};
    InterfaceAnswer answer;

    interface_ptx_alive(&test, "nothing");

    int result = interface_ptx_probe(&test, "membership", &answer);
    interface_ptx_check(
        &test,
        result && (answer.ending == INTERFACE_ENDING_EXITED) && (answer.code == 0ULL) &&
            (EMBED_CALL(cellul.find, CatenaFinitaCfg, .src = s_interface_ptx_output, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                        .other = " questions, 0 with a case that differs", .other_cap = PLATFORM_TEXT_TO_TERMINATOR,
                        .ci = EMBED_FALSE) != EMBED_NULL),
        "membership: every defined answer of every form agrees with the host's integers");

    interface_ptx_error(&test, "address", "error 700 CUDA_ERROR_ILLEGAL_ADDRESS",
                        "a load from address 16 errors as an illegal address (700)");
    interface_ptx_alive(&test, "an illegal address");
    interface_ptx_error(&test, "misaligned", "error 716 CUDA_ERROR_MISALIGNED_ADDRESS",
                        "a 32-bit load one byte in errors as a misaligned address (716)");
    interface_ptx_alive(&test, "a misaligned address");
    interface_ptx_error(&test, "trap", EMBED_NULL, "trap errors with a CUDA error");
    interface_ptx_alive(&test, "a trap");

    result = interface_ptx_probe(&test, "lacking", &answer);
    interface_ptx_check(
        &test,
        result && (answer.ending == INTERFACE_ENDING_EXITED) && (answer.code == 4ULL) &&
            (EMBED_CALL(cellul.find, CatenaFinitaCfg, .src = s_interface_ptx_output, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                        .other = "errored", .other_cap = PLATFORM_TEXT_TO_TERMINATOR, .ci = EMBED_FALSE) != EMBED_NULL),
        "elect.sync, which PTX gives sm_90 and later, errors in the toolchain for this device");
    interface_ptx_alive(&test, "an instruction the part lacks");

    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "  interface ptx test: ");
        mmgr_line_decimal(output_line, test.checks, 1u);
        mmgr_line_put(output_line, " checks, ");
        mmgr_line_decimal(output_line, test.failed, 1u);
        mmgr_line_put(output_line, " failed");
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }
    return (test.failed == 0u) ? 0 : 1;
}
