// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// The interface test (engine_table.md item 11(f) 3). The interface runs interface_probe, one question a process, and
// each check compares how the probe ended against what the host's rules require: an exit and its status, the output it
// wrote, a fault and the rule it names, a probe past its limit, and a program that never started. After every death the
// interface retries from a fresh process. The first argument is interface_probe's path, the second a folder for the
// probes' output
#include "../../../../../../../includes/base/error_frame/error_note.h"
#include "../../../../../../../includes/platform/platform.h"
#include "../../../../../../../src/cu/transpiler/lstar/interface/interface.h"

#include "cellularum_laboro/cellularum_laboro.h"
#include "memoria_operor/memoria_operor.h"

// a POSIX signal's number, which a Windows build never reads (it has no trap, and its abort is 22)
#if defined(_WIN32)
#define INTERFACE_TEST_WINDOWS 1
#define INTERFACE_TEST_SIGNAL(posix_) 0
#else
#define INTERFACE_TEST_WINDOWS 0
#define INTERFACE_TEST_SIGNAL(posix_) (posix_)
#endif

// how the part answers an integer division by zero and INT_MIN / -1: x86 faults on both (#DE); AArch64 returns a
// quotient of 0 for a zero divisor and INT_MIN for the overflow; RISC-V returns all ones (-1) and INT_MIN. Each
// answered quotient is the probe's printed line
#if defined(__x86_64__) || defined(_M_X64) || defined(__i386__) || defined(_M_IX86)
#define INTERFACE_TEST_DIVISION_FAULTS 1
#define INTERFACE_TEST_ZERO_QUOTIENT ""
#elif defined(__aarch64__) || defined(_M_ARM64)
#define INTERFACE_TEST_DIVISION_FAULTS 0
#define INTERFACE_TEST_ZERO_QUOTIENT "0\n"
#elif defined(__riscv)
#define INTERFACE_TEST_DIVISION_FAULTS 0
#define INTERFACE_TEST_ZERO_QUOTIENT "-1\n"
#else
#error "the interface test knows how x86, AArch64 and RISC-V answer a division; add this part's answer"
#endif

#define INTERFACE_TEST_CAPACITY 256u
// a question's limit, and the shorter one the probe that hangs is given
#define INTERFACE_TEST_LIMIT 30000000ULL
#define INTERFACE_TEST_HANG_LIMIT 500000ULL
// the max past its limit a probe that hangs may take to be ended and reaped
#define INTERFACE_TEST_HANG_SLACK 5000000ULL

// the bytes the flood question writes, more than a pipe buffers on any host
#define INTERFACE_TEST_FLOOD 1048576ULL

// the probe, the folder its output files go in, the checks, and 1 in `piped` where a probe's output comes back
// through a pipe and no file is made
typedef struct
{
    const char *probe;
    const char *folder;
    unsigned int checks;
    unsigned int failed;
    int piped;
} InterfaceTest;

static void interface_test_check(InterfaceTest *test, int passed, const char *what)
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

// one probe run to its end, its answer printed whole; 0 where the interface itself failed
static int interface_test_probe(InterfaceTest *test, const char *name, const char *const *command,
                                unsigned long long limit, InterfaceAnswer *answer, char *output,
                                unsigned long long capacity)
{
    char path[1024];
    {
        VerbaLinea buffer_line = mmgr_line_over(path, EMBED_SIZEOF(path));
        mmgr_line_put(&buffer_line, test->folder);
        mmgr_line_put(&buffer_line, "/");
        mmgr_line_put(&buffer_line, name);
        mmgr_line_put(&buffer_line, ".out");
        (void)mmgr_line_finish(&buffer_line);
    }
    const InterfaceProbe probe = {command, test->piped ? EMBED_NULL : path, limit};
    EMBED_CALL(memor.set, MemoriaCfg, .dst = answer, .bytes = EMBED_SIZEOF(*answer), .val = 0);
    answer->output = output;
    answer->output_capacity = capacity;
    EngineError error;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &error, .bytes = EMBED_SIZEOF(error), .val = 0);
    const long result = interface_probe_run(&probe, answer, &error);
    if (result != 0L)
    {
        {
            VerbaLinea *const output_line = platform_line_out();
            mmgr_line_put(output_line, "  ");
            mmgr_line_put(output_line, name);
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
        mmgr_line_put(output_line, name);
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
    return 1;
}

// a question whose answer is a fault: on Windows the NTSTATUS given, on POSIX the signal given, and the rule both name
static void interface_test_fault(InterfaceTest *test, const char *question, unsigned long long windows_code,
                                 int posix_signal, InterfaceFault fault)
{
    const char *const command[] = {test->probe, question, EMBED_NULL};
    InterfaceAnswer answer;
    char output[INTERFACE_TEST_CAPACITY];
    char what[256];
    const int result =
        interface_test_probe(test, question, command, INTERFACE_TEST_LIMIT, &answer, output, EMBED_SIZEOF(output));
#if INTERFACE_TEST_WINDOWS
    (void)posix_signal;
    {
        VerbaLinea buffer_line = mmgr_line_over(what, EMBED_SIZEOF(what));
        mmgr_line_put(&buffer_line, question);
        mmgr_line_put(&buffer_line, " faults with 0x");
        mmgr_line_hex(&buffer_line, windows_code, 1u);
        mmgr_line_put(&buffer_line, ", the rule ");
        mmgr_line_put(&buffer_line, interface_fault_name(fault));
        (void)mmgr_line_finish(&buffer_line);
    }
    interface_test_check(test,
                         result && (answer.ending == INTERFACE_ENDING_FAULTED) && (answer.code == windows_code) &&
                             (answer.fault == fault),
                         what);
#else
    (void)windows_code;
    {
        VerbaLinea buffer_line = mmgr_line_over(what, EMBED_SIZEOF(what));
        mmgr_line_put(&buffer_line, question);
        mmgr_line_put(&buffer_line, " is ended by signal ");
        mmgr_line_decimal_signed(&buffer_line, posix_signal);
        mmgr_line_put(&buffer_line, ", the rule ");
        mmgr_line_put(&buffer_line, interface_fault_name(fault));
        (void)mmgr_line_finish(&buffer_line);
    }
    // a signal's number is positive
    interface_test_check(test,
                         result && (answer.ending == INTERFACE_ENDING_SIGNALED) &&
                             (answer.code == (unsigned long long)posix_signal) && (answer.fault == fault),
                         what);
#endif
}

// a question the part answers where another faults: the probe exits 0, having printed exactly `printed`
static void interface_test_answered(InterfaceTest *test, const char *question, const char *printed)
{
    const char *const command[] = {test->probe, question, EMBED_NULL};
    InterfaceAnswer answer;
    char output[INTERFACE_TEST_CAPACITY];
    char what[256];
    const int result =
        interface_test_probe(test, question, command, INTERFACE_TEST_LIMIT, &answer, output, EMBED_SIZEOF(output));
    {
        VerbaLinea buffer_line = mmgr_line_over(what, EMBED_SIZEOF(what));
        mmgr_line_put(&buffer_line, question);
        mmgr_line_put(&buffer_line, " is answered, not faulted: the quotient ");
        mmgr_line_put_max(&buffer_line, printed,
                          (embed_word)((int)(EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = printed,
                                                        .cap = PLATFORM_TEXT_TO_TERMINATOR) -
                                             1u)));
        (void)mmgr_line_finish(&buffer_line);
    }
    interface_test_check(test,
                         result && (answer.ending == INTERFACE_ENDING_EXITED) && (answer.code == 0ULL) &&
                             (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = output, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                                         .other = printed, .ci = EMBED_FALSE)),
                         what);
}

// the interface retries from a fresh process, and the answer is the plain exit
static void interface_test_fresh(InterfaceTest *test, const char *after)
{
    const char *const command[] = {test->probe, "exit", "0", EMBED_NULL};
    InterfaceAnswer answer;
    char what[256];
    const int result = interface_test_probe(test, "fresh", command, INTERFACE_TEST_LIMIT, &answer, EMBED_NULL, 0ULL);
    {
        VerbaLinea buffer_line = mmgr_line_over(what, EMBED_SIZEOF(what));
        mmgr_line_put(&buffer_line, "a fresh probe after ");
        mmgr_line_put(&buffer_line, after);
        mmgr_line_put(&buffer_line, " exits 0");
        (void)mmgr_line_finish(&buffer_line);
    }
    interface_test_check(test, result && (answer.ending == INTERFACE_ENDING_EXITED) && (answer.code == 0ULL), what);
}

int program_main(int count, char **arguments)
{
    if (count < 3)
    {
        {
            EngineNote engine_note;
            engine_note_begun(&engine_note);
            mmgr_line_put(&engine_note.line, "  interface_test: <interface_probe> <output folder>");
            mmgr_line_ch(&engine_note.line, '\n');
            engine_note_written(&engine_note);
        }
        return 2;
    }
    InterfaceTest test = {arguments[1], arguments[2], 0u, 0u, 0};
    InterfaceAnswer answer;
    char output[INTERFACE_TEST_CAPACITY];

    const char *const exit_zero[] = {test.probe, "exit", "0", EMBED_NULL};
    int result =
        interface_test_probe(&test, "exit_0", exit_zero, INTERFACE_TEST_LIMIT, &answer, output, EMBED_SIZEOF(output));
    interface_test_check(&test,
                         result && (answer.ending == INTERFACE_ENDING_EXITED) && (answer.code == 0ULL) &&
                             (answer.fault == INTERFACE_FAULT_NONE) && (answer.output_bytes == 0ULL),
                         "exit 0 exits 0 with no output");

    const char *const exit_three[] = {test.probe, "exit", "3", EMBED_NULL};
    result =
        interface_test_probe(&test, "exit_3", exit_three, INTERFACE_TEST_LIMIT, &answer, output, EMBED_SIZEOF(output));
    interface_test_check(&test, result && (answer.ending == INTERFACE_ENDING_EXITED) && (answer.code == 3ULL),
                         "exit 3 exits 3");

    // the output and the errors land in one file, in the order written
    const char *const write_words[] = {test.probe, "write", "a word with spaces", EMBED_NULL};
    const char written[] = "out: a word with spaces\nerr: a word with spaces\n";
    result =
        interface_test_probe(&test, "write", write_words, INTERFACE_TEST_LIMIT, &answer, output, EMBED_SIZEOF(output));
    const embed_word written_length =
        EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = written, .cap = PLATFORM_TEXT_TO_TERMINATOR);
    // on Windows the C runtime writes a line's end as two bytes
    const embed_word written_windows = written_length + 2u;
    const int length_ok =
        (answer.output_bytes == written_length) || (INTERFACE_TEST_WINDOWS && (answer.output_bytes == written_windows));
    const int text_ok = (EMBED_CALL(cellul.find, CatenaFinitaCfg, .src = output, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                                    .other = "out: a word with spaces", .other_cap = PLATFORM_TEXT_TO_TERMINATOR,
                                    .ci = EMBED_FALSE) == output) &&
                        (EMBED_CALL(cellul.find, CatenaFinitaCfg, .src = output, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                                    .other = "err: a word with spaces", .other_cap = PLATFORM_TEXT_TO_TERMINATOR,
                                    .ci = EMBED_FALSE) != EMBED_NULL);
    interface_test_check(
        &test, result && (answer.ending == INTERFACE_ENDING_EXITED) && (answer.code == 0ULL) && length_ok && text_ok,
        "write gives its output then its errors, one word with spaces preserved whole");

    // a capacity smaller than the output retains what fits and counts it all
    char small[8];
    result = interface_test_probe(&test, "write_small", write_words, INTERFACE_TEST_LIMIT, &answer, small,
                                  EMBED_SIZEOF(small));
    interface_test_check(&test,
                         result &&
                             (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = small, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                                         .other = "out: a ", .ci = EMBED_FALSE)) &&
                             length_ok,
                         "a capacity of 8 retains 7 bytes and a zero, and counts the whole output");

#if INTERFACE_TEST_DIVISION_FAULTS
    interface_test_fault(&test, "divide_by_zero", 0xC0000094ULL, INTERFACE_TEST_SIGNAL(PLATFORM_SIGNAL_ARITHMETIC),
                         INTERFACE_FAULT_ARITHMETIC);
    interface_test_fresh(&test, "a division by zero");
    interface_test_fault(&test, "divide_overflow", 0xC0000095ULL, INTERFACE_TEST_SIGNAL(PLATFORM_SIGNAL_ARITHMETIC),
                         INTERFACE_FAULT_ARITHMETIC);
#else
    interface_test_answered(&test, "divide_by_zero", INTERFACE_TEST_ZERO_QUOTIENT);
    interface_test_fresh(&test, "a division by zero");
    interface_test_answered(&test, "divide_overflow", "-2147483648\n");
#endif
    interface_test_fault(&test, "read_address", 0xC0000005ULL, INTERFACE_TEST_SIGNAL(PLATFORM_SIGNAL_ADDRESS),
                         INTERFACE_FAULT_ADDRESS);
    interface_test_fresh(&test, "a read of an address out of range");
    interface_test_fault(&test, "illegal_instruction", 0xC000001DULL,
                         INTERFACE_TEST_SIGNAL(PLATFORM_SIGNAL_INSTRUCTION), INTERFACE_FAULT_INSTRUCTION);
    interface_test_fault(&test, "breakpoint", 0x80000003ULL, INTERFACE_TEST_SIGNAL(PLATFORM_SIGNAL_TRAP),
                         INTERFACE_FAULT_TRAP);
    // Windows distinguishes a stack run past its end; POSIX delivers it as SIGSEGV, an address
    interface_test_fault(&test, "stack", 0xC00000FDULL, INTERFACE_TEST_SIGNAL(PLATFORM_SIGNAL_ADDRESS),
                         INTERFACE_TEST_WINDOWS ? INTERFACE_FAULT_STACK : INTERFACE_FAULT_ADDRESS);
    interface_test_fault(&test, "abort", 0xC0000409ULL, INTERFACE_TEST_SIGNAL(PLATFORM_SIGNAL_ABORT),
                         INTERFACE_FAULT_ABORT);
    interface_test_fresh(&test, "an abort");

    const char *const hang[] = {test.probe, "hang", EMBED_NULL};
    result =
        interface_test_probe(&test, "hang", hang, INTERFACE_TEST_HANG_LIMIT, &answer, output, EMBED_SIZEOF(output));
    interface_test_check(&test,
                         result && (answer.ending == INTERFACE_ENDING_OUT_OF_TIME) &&
                             (answer.microseconds >= INTERFACE_TEST_HANG_LIMIT) &&
                             (answer.microseconds < (INTERFACE_TEST_HANG_LIMIT + INTERFACE_TEST_HANG_SLACK)),
                         "a probe that hangs is ended once its 0.5 s limit runs out, and reaped within 5 s of it");
    interface_test_fresh(&test, "a probe ended for its time");

    const char *const absent[] = {"interface_probe_no_such_program", EMBED_NULL};
    result = interface_test_probe(&test, "absent", absent, INTERFACE_TEST_LIMIT, &answer, output, EMBED_SIZEOF(output));
    interface_test_check(&test, result && (answer.ending == INTERFACE_ENDING_NOT_STARTED),
                         "a program that is not there is not started");

    // the same questions with the output coming back through a pipe and no file made: stored and counted as a file's
    // is, and read as it is written; a probe that writes more than a pipe buffers is never blocked by it
    test.piped = 1;
    result = interface_test_probe(&test, "write_piped", write_words, INTERFACE_TEST_LIMIT, &answer, output,
                                  EMBED_SIZEOF(output));
    const int piped_length_ok =
        (answer.output_bytes == written_length) || (INTERFACE_TEST_WINDOWS && (answer.output_bytes == written_windows));
    const int piped_text_ok = (EMBED_CALL(cellul.find, CatenaFinitaCfg, .src = output,
                                          .cap = PLATFORM_TEXT_TO_TERMINATOR, .other = "out: a word with spaces",
                                          .other_cap = PLATFORM_TEXT_TO_TERMINATOR, .ci = EMBED_FALSE) == output) &&
                              (EMBED_CALL(cellul.find, CatenaFinitaCfg, .src = output,
                                          .cap = PLATFORM_TEXT_TO_TERMINATOR, .other = "err: a word with spaces",
                                          .other_cap = PLATFORM_TEXT_TO_TERMINATOR, .ci = EMBED_FALSE) != EMBED_NULL);
    interface_test_check(
        &test,
        result && (answer.ending == INTERFACE_ENDING_EXITED) && (answer.code == 0ULL) && piped_length_ok &&
            piped_text_ok,
        "through a pipe, write gives its output then its errors, one word with spaces preserved whole");

    result = interface_test_probe(&test, "write_small_piped", write_words, INTERFACE_TEST_LIMIT, &answer, small,
                                  EMBED_SIZEOF(small));
    interface_test_check(&test,
                         result &&
                             (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = small, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                                         .other = "out: a ", .ci = EMBED_FALSE)) &&
                             piped_length_ok,
                         "through a pipe, a capacity of 8 retains 7 bytes and a zero, and counts the whole output");

    char flood_bytes[32];
    {
        VerbaLinea buffer_line = mmgr_line_over(flood_bytes, EMBED_SIZEOF(flood_bytes));
        mmgr_line_decimal(&buffer_line, INTERFACE_TEST_FLOOD, 1u);
        (void)mmgr_line_finish(&buffer_line);
    }
    const char *const flood[] = {test.probe, "flood", flood_bytes, EMBED_NULL};
    result =
        interface_test_probe(&test, "flood_piped", flood, INTERFACE_TEST_LIMIT, &answer, output, EMBED_SIZEOF(output));
    interface_test_check(
        &test,
        result && (answer.ending == INTERFACE_ENDING_EXITED) && (answer.code == 0ULL) &&
            (answer.output_bytes == INTERFACE_TEST_FLOOD) && (output[0] == 'x'),
        "through a pipe, 1 MiB of output, more than a pipe buffers, is read whole and the probe exits 0");

    result = interface_test_probe(&test, "hang_piped", hang, INTERFACE_TEST_HANG_LIMIT, &answer, output,
                                  EMBED_SIZEOF(output));
    interface_test_check(
        &test,
        result && (answer.ending == INTERFACE_ENDING_OUT_OF_TIME) &&
            (answer.microseconds >= INTERFACE_TEST_HANG_LIMIT) &&
            (answer.microseconds < (INTERFACE_TEST_HANG_LIMIT + INTERFACE_TEST_HANG_SLACK)),
        "through a pipe, a probe that hangs is ended once its limit runs out, and reaped within 5 s of it");

    result = interface_test_probe(&test, "absent_piped", absent, INTERFACE_TEST_LIMIT, &answer, output,
                                  EMBED_SIZEOF(output));
    interface_test_check(&test, result && (answer.ending == INTERFACE_ENDING_NOT_STARTED),
                         "through a pipe, a program that is not there is not started");

    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "  interface test: ");
        mmgr_line_decimal(output_line, test.checks, 1u);
        mmgr_line_put(output_line, " checks, ");
        mmgr_line_decimal(output_line, test.failed, 1u);
        mmgr_line_put(output_line, " failed");
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }
    return (test.failed == 0u) ? 0 : 1;
}
