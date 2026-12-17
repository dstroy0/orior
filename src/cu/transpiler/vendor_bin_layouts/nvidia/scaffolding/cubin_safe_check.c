// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// cubin_safe_check.c: cubin_safe, checked against one case for each rule, each made from the own forms of the machine
// file. The check writes the constants of the assembler against them. Then the program reads every named cubin on
// the host, and prints its verdict. Nothing here touches a device.
//
//     cubin_safe_check <machine file> [<cubin>...]
//
// One line for each case and cubin, and a last line with the checks. Exit 0 where every case gives the verdict of its
// rule, 1 where one does not, and 2 where the machine file did not read. The program reports the verdict of a cubin,
// and it is no check. A cubin blocked from the part is the gate at its work.
#include "../../../../../../includes/platform/platform.h"
#include "../../../../engine/engine_note.h"
#include "../cubin_safe.h"
#include "../sass_assemble.h"
#include "cellularum_laboro/cellularum_laboro.h"
#include "memoria_operor/memoria_operor.h"

#define CHECK_CUBIN_BYTES 1048576u
#define CHECK_CODE_INSTRUCTIONS 4u

static SassMachine s_machine;
static unsigned char s_image[CHECK_CUBIN_BYTES];
static unsigned char s_code[16u * CHECK_CODE_INSTRUCTIONS];
static unsigned int s_checks;
static unsigned int s_failed;

static void check_put(unsigned char *bytes, unsigned long long value)
{
    for (unsigned int byte = 0u; byte < 8u; byte += 1u)
    {
        bytes[byte] = (unsigned char)((value >> (8u * byte)) & 0xffu);
    }
}

// `high` with its scheduler's bits set to the safe word's stall and wait, its barriers set to none
static unsigned long long check_safe_high(unsigned long long high)
{
    const unsigned long long scheduler = ~0ULL << (SASS_STALL_FIRST - 64u);
    high &= ~scheduler;
    high |= (unsigned long long)SASS_STALL_MAX_LEN << (SASS_STALL_FIRST - 64u);
    high |= (unsigned long long)SASS_BARRIER_NONE << (SASS_WRITE_BARRIER_FIRST - 64u);
    high |= (unsigned long long)SASS_BARRIER_NONE << (SASS_READ_BARRIER_FIRST - 64u);
    high |= (unsigned long long)SASS_WAIT_EVERY << (SASS_WAIT_FIRST - 64u);
    return high;
}

// `high`, which already holds the safe word, with its stall set to `stall`
static unsigned long long check_stalled(unsigned long long high, unsigned int stall)
{
    high &= ~(0xfULL << (SASS_STALL_FIRST - 64u));
    return high | ((unsigned long long)stall << (SASS_STALL_FIRST - 64u));
}

// the instruction at `place` of s_code set to `low` and `high`
static void check_instruction(unsigned int place, unsigned long long low, unsigned long long high)
{
    check_put(&s_code[16u * place], low);
    check_put(&s_code[(16u * place) + 8u], high);
}

// a case checked against cubin_safe for a kernel of `registers` registers, 0 where the kernel declares none (rule 6)
static void check_verdict_allot(const char *name, unsigned int instructions, unsigned int registers,
                                unsigned int wanted)
{
    unsigned long long at = 0ULL;
    const unsigned int verdict = cubin_safe(&s_machine, s_code, 16ULL * instructions, registers, &at);
    s_checks += 1u;
    if (verdict != wanted)
    {
        s_failed += 1u;
    }
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "  ");
        mmgr_line_put(output_line, (verdict == wanted) ? "passed" : "FAILED");
        mmgr_line_put(output_line, " ");
        mmgr_line_put(output_line, name);
        mmgr_line_put(output_line, ": ");
        mmgr_line_put(output_line, cubin_safe_name(verdict));
        mmgr_line_put(output_line, " at ");
        mmgr_line_decimal(output_line, at, 1u);
        mmgr_line_put(output_line, ", where ");
        mmgr_line_put(output_line, cubin_safe_name(wanted));
        mmgr_line_put(output_line, " was wanted");
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }
}

static void check_verdict(const char *name, unsigned int instructions, unsigned int wanted)
{
    check_verdict_allot(name, instructions, 0u, wanted);
}

// the first form of the machine whose operation is `operation`, or NULL
static const SassForm *check_form(const char *operation)
{
    for (unsigned int at = 0u; at < s_machine.forms; at += 1u)
    {
        if (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = s_machine.form[at].operation,
                       .cap = PLATFORM_TEXT_TO_TERMINATOR, .other = operation, .ci = EMBED_FALSE))
        {
            return &s_machine.form[at];
        }
    }
    return NULL;
}

// the first form of the machine whose relation, as the part answered it, is `relation`, or NULL
static const SassForm *check_form_related(const char *relation)
{
    for (unsigned int at = 0u; at < s_machine.forms; at += 1u)
    {
        if (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = s_machine.form[at].relation,
                       .cap = PLATFORM_TEXT_TO_TERMINATOR, .other = relation, .ci = EMBED_FALSE))
        {
            return &s_machine.form[at];
        }
    }
    return NULL;
}

// the form of the machine seen as the instruction `text`, or NULL
static const SassForm *check_form_seen(const char *text)
{
    for (unsigned int at = 0u; at < s_machine.forms; at += 1u)
    {
        if (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = s_machine.form[at].text, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                       .other = text, .ci = EMBED_FALSE))
        {
            return &s_machine.form[at];
        }
    }
    return NULL;
}

// `low` with its guard set to PT, the predicate always true: three bits of its number at 12 and the negation at 15
static unsigned long long check_unguarded(unsigned long long low)
{
    return (low & ~0xf000ULL) | 0x7000ULL;
}

// 1 where some form of the machine sits under the operation key `key`
static int check_key_known(unsigned long long key)
{
    for (unsigned int at = 0u; at < s_machine.forms; at += 1u)
    {
        if ((s_machine.form[at].low & SASS_OPERATION_MASK) == key)
        {
            return 1;
        }
    }
    return 0;
}

// an encoding of `form` with one operation bit past the key turned, which no form matches, through `low`. The return is
// 1, or 0 where some form matches every such turn
static int check_ungated(const SassForm *form, unsigned long long *low)
{
    char text[256];
    for (unsigned int bit = 12u; bit < 64u; bit += 1u)
    {
        const unsigned long long turned = form->low ^ (1ULL << bit);
        if (!sass_encoding_read(&s_machine, turned, check_safe_high(form->high), 0ULL, text, sizeof(text)))
        {
            *low = turned;
            return 1;
        }
    }
    return 0;
}

static void check_cases(void)
{
    const SassForm *const exit = check_form("EXIT");
    const SassForm *const branch = check_form("BRA");
    // the add that the part answered, a result of fixed time
    const SassForm *const straight = check_form_related("ladder.add");
    if ((exit == NULL) || (branch == NULL) || (straight == NULL))
    {
        s_checks += 1u;
        s_failed += 1u;
        {
            VerbaLinea *const output_line = platform_line_out();
            mmgr_line_put(output_line,
                          "  FAILED: the machine file contains no EXIT, BRA or IADD3 to make the cases from");
            mmgr_line_ch(output_line, '\n');
            platform_line_out_ended();
        }
        return;
    }
    // the machine file saw EXIT under a guard. The EXIT of every case gets PT, which every thread takes
    const unsigned long long exit_low = check_unguarded(exit->low);
    const unsigned long long exit_high = check_safe_high(exit->high);
    check_instruction(0u, exit_low, exit_high);
    check_verdict("an EXIT alone", 1u, CUBIN_SAFE);
    check_verdict("no instruction", 0u, CUBIN_SAFE_SIZE);
    check_instruction(0u, exit->low, exit_high);
    check_verdict("an EXIT under @P0 and nothing after it", 1u, CUBIN_SAFE_EXIT);
    const SassForm *const never = check_form_seen("@P0 EXIT !PT");
    if (never != NULL)
    {
        check_instruction(0u, check_unguarded(never->low), check_safe_high(never->high));
        check_verdict("EXIT !PT, which no thread takes", 1u, CUBIN_SAFE_EXIT);
    }
    check_instruction(0u, exit_low, exit_high & ~(0xfULL << (SASS_STALL_FIRST - 64u)));
    check_verdict("an EXIT with no stall", 1u, CUBIN_SAFE);
    check_instruction(0u, exit_low, exit_high & ~(0x3fULL << (SASS_WAIT_FIRST - 64u)));
    check_verdict("an EXIT waiting on nothing", 1u, CUBIN_SAFE_WAIT);
    check_instruction(0u, branch->low, check_safe_high(branch->high));
    check_instruction(1u, exit_low, exit_high);
    check_verdict("a branch before the EXIT", 2u, CUBIN_SAFE_CONTROL);
    check_instruction(0u, straight->low, check_safe_high(straight->high));
    check_verdict("an IADD3 with no EXIT after it", 1u, CUBIN_SAFE_EXIT);
    check_instruction(1u, exit_low, exit_high);
    check_verdict("an IADD3 then an EXIT", 2u, CUBIN_SAFE);
    // a stall short of the soonest read of a result gives a wrong answer, and never a kernel that does not return. The
    // run channel queries below it
    check_instruction(0u, straight->low, check_stalled(check_safe_high(straight->high), 1u));
    check_verdict("an IADD3 stalled one cycle, then an EXIT", 2u, CUBIN_SAFE);
    // a fixed result's barrier is never released
    check_instruction(0u, straight->low, check_safe_high(straight->high) & ~(7ULL << (SASS_WRITE_BARRIER_FIRST - 64u)));
    check_verdict("an IADD3 setting write barrier 0", 2u, CUBIN_SAFE_BARRIER);
    // no thread reaches the self branch past the last exit, and the gate does not read it
    check_instruction(0u, exit_low, exit_high);
    check_instruction(1u, branch->low, branch->high);
    check_verdict("an EXIT then the self branch", 2u, CUBIN_SAFE);
    unsigned long long ungated = 0ULL;
    if (check_ungated(straight, &ungated))
    {
        check_instruction(0u, ungated, check_safe_high(straight->high));
        check_instruction(1u, exit_low, exit_high);
        check_verdict("one instruction no form matches, then an EXIT", 2u, CUBIN_SAFE);
        check_instruction(1u, ungated, check_safe_high(straight->high));
        check_instruction(2u, exit_low, exit_high);
        check_verdict("two instructions no form matches", 3u, CUBIN_SAFE_UNGATED);
    }
    for (unsigned long long key = 0ULL; key <= SASS_OPERATION_MASK; key += 1ULL)
    {
        if (!check_key_known(key))
        {
            check_instruction(0u, (straight->low & ~SASS_OPERATION_MASK) | key, check_safe_high(straight->high));
            check_instruction(1u, exit_low, exit_high);
            check_verdict("an operation key no form sits under", 2u, CUBIN_SAFE_KEY);
            break;
        }
    }
}

// rule 7 checked against what it reports of one launch: the driver's status on the stop event and the nanoseconds the
// host read it
static void check_launch(const char *name, int status, unsigned long long waited, unsigned int wanted)
{
    const unsigned int verdict = cubin_safe_launch(status, waited);
    s_checks += 1u;
    if (verdict != wanted)
    {
        s_failed += 1u;
        {
            VerbaLinea *const output_line = platform_line_out();
            mmgr_line_put(output_line, "  FAILED: ");
            mmgr_line_put(output_line, name);
            mmgr_line_put(output_line, ": ");
            mmgr_line_put(output_line, cubin_safe_name(verdict));
            mmgr_line_put(output_line, ", where ");
            mmgr_line_put(output_line, cubin_safe_name(wanted));
            mmgr_line_ch(output_line, '\n');
            platform_line_out_ended();
        }
        return;
    }
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "  ");
        mmgr_line_put(output_line, name);
        mmgr_line_put(output_line, ": ");
        mmgr_line_put(output_line, cubin_safe_name(verdict));
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }
}

// rule 8 checked against what it reports of one launch: the part's fault stamp and the driver's status on the stop
// event
static void check_fault(const char *name, int part_faulted, int status, unsigned int wanted)
{
    const unsigned int verdict = cubin_safe_fault(part_faulted, status);
    s_checks += 1u;
    if (verdict != wanted)
    {
        s_failed += 1u;
        {
            VerbaLinea *const output_line = platform_line_out();
            mmgr_line_put(output_line, "  FAILED: ");
            mmgr_line_put(output_line, name);
            mmgr_line_put(output_line, ": ");
            mmgr_line_put(output_line, cubin_safe_name(verdict));
            mmgr_line_put(output_line, ", where ");
            mmgr_line_put(output_line, cubin_safe_name(wanted));
            mmgr_line_ch(output_line, '\n');
            platform_line_out_ended();
        }
        return;
    }
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "  ");
        mmgr_line_put(output_line, name);
        mmgr_line_put(output_line, ": ");
        mmgr_line_put(output_line, cubin_safe_name(verdict));
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }
}

// the launch cases, which need no machine file
static void check_launches(void)
{
    check_launch("a launch reached inside the bound", 0, 1000ULL, CUBIN_SAFE);
    check_launch("a launch the driver timed out", CUBIN_SAFE_STATUS_LAUNCH_TIMEOUT, 0ULL, CUBIN_SAFE_LAUNCH_TIMEOUT);
    check_launch("a launch not reached yet, inside the bound", CUBIN_SAFE_STATUS_NOT_READY, CUBIN_SAFE_LAUNCH_BOUND,
                 CUBIN_SAFE);
    check_launch("a launch not reached past the bound", CUBIN_SAFE_STATUS_NOT_READY, CUBIN_SAFE_LAUNCH_BOUND + 1ULL,
                 CUBIN_SAFE_LAUNCH_TIMEOUT);
    check_launch("a launch the part refused", 700, 0ULL, CUBIN_SAFE);
    check_fault("a launch the part did not fault", 0, 0, CUBIN_SAFE);
    check_fault("a launch the part stamped a critical error", 1, 0, CUBIN_SAFE_LAUNCH_FAULT);
    check_fault("a launch the driver named an illegal address", 0, CUBIN_SAFE_STATUS_ILLEGAL_ADDRESS,
                CUBIN_SAFE_LAUNCH_FAULT);
    check_fault("a launch the driver named an illegal instruction", 0, CUBIN_SAFE_STATUS_ILLEGAL_INSTRUCTION,
                CUBIN_SAFE_LAUNCH_FAULT);
    check_fault("a launch the driver failed outright", 0, CUBIN_SAFE_STATUS_LAUNCH_FAILED, CUBIN_SAFE_LAUNCH_FAULT);
    check_fault("a launch timed out is no fault", 0, CUBIN_SAFE_STATUS_LAUNCH_TIMEOUT, CUBIN_SAFE);
}

// rule 6 against a real form of the machine. The gate blocks from the part a register operand set past what a small
// kernel allots. It reads the whole fixed register field (16, 24, 32 in the low word, 64 in the high), however much of
// it the run of the operand covered. One instruction is enough, as the verdict comes before the search for an EXIT
static void check_registers(void)
{
    static const unsigned int fields[4] = {16u, 24u, 32u, 64u};
    const SassForm *form = NULL;
    unsigned int field = 0u;
    for (unsigned int at = 0u; (form == NULL) && (at < s_machine.forms); at += 1u)
    {
        for (unsigned int run = 0u; (form == NULL) && (run < s_machine.form[at].runs); run += 1u)
        {
            const unsigned int operand = s_machine.form[at].run[run].operand;
            const unsigned int first = s_machine.form[at].run[run].first;
            if ((operand >= s_machine.form[at].operands) || (s_machine.form[at].type[operand] != SASS_OPERAND_REGISTER))
            {
                continue;
            }
            for (unsigned int which = 0u; which < 4u; which += 1u)
            {
                if ((first >= fields[which]) && (first < (fields[which] + 8u)))
                {
                    form = &s_machine.form[at];
                    field = fields[which];
                }
            }
        }
    }
    if (form == NULL)
    {
        s_checks += 1u;
        {
            VerbaLinea *const output_line = platform_line_out();
            mmgr_line_put(output_line,
                          "  the machine contains no register operand in a known field: rule 6 unread here");
            mmgr_line_ch(output_line, '\n');
            platform_line_out_ended();
        }
        return;
    }
    unsigned long long low = form->low;
    unsigned long long high = check_safe_high(form->high);
    // R40 in that field, a register an eight-register kernel never allotted
    if (field < 64u)
    {
        low = (low & ~(0xffULL << field)) | (40ULL << field);
    }
    else
    {
        high = (high & ~(0xffULL << (field - 64u))) | (40ULL << (field - 64u));
    }
    check_instruction(0u, low, high);
    check_verdict_allot("a form naming a register an 8-register kernel lacks", 1u, 8u, CUBIN_SAFE_REGISTER);
}

// `text` assembled against the machine's own forms: where `wanted`, assembled with `words` in the constant's offset
// field, the vendor's 14 bits from bit 40; else refused
static void check_constant(const char *text, int wanted, unsigned long long words)
{
    unsigned long long low = 0ULL;
    unsigned long long high = 0ULL;
    const int assembled = sass_assemble(&s_machine, text, 0ULL, 0ULL, SASS_CONTROL_SAFE, &low, &high);
    const unsigned long long written = (low >> 40u) & 0x3fffULL;
    const int right = wanted ? (assembled && (written == words)) : !assembled;
    s_checks += 1u;
    s_failed += right ? 0u : 1u;
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "  ");
        mmgr_line_put(output_line, right ? "passed" : "FAILED");
        mmgr_line_put(output_line, " ");
        mmgr_line_put(output_line, text);
        mmgr_line_put(output_line, ": ");
        mmgr_line_put(output_line, assembled ? "assembled" : "refused");
        mmgr_line_put(output_line, ", offset field 0x");
        mmgr_line_hex(output_line, written, 1u);
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }
}

// The assembler writes the offset of a constant whole, base plus place, in its field. It does so whatever bits of it
// the run of the form saw change. The run of the parameter form is the bits that the place of the parameter moved, 42
// to 44. The assembler refuses an offset that the field cannot hold, part of a word or past the bank, and does not cut
// it
static void check_constants(void)
{
    check_constant("MOV R1, c[0x0][0x160+0x10]", 1, 0x5cULL);
    check_constant("MOV R1, c[0x0][0x160+0x18]", 1, 0x5eULL);
    check_constant("MOV R1, c[0x0][0x28]", 1, 0xaULL);
    check_constant("MOV R1, c[0x0][0x200]", 1, 0x80ULL);
    check_constant("MOV R1, c[0x0][0x162]", 0, 0ULL);
    check_constant("MOV R1, c[0x0][0x10000]", 0, 0ULL);
}

// rule 5 on a late result: the LD.64 of the machine file, before the part answers it late and after. The machine then
// holds it among its late operations, and the call takes it out again at its end
static void check_lates(void)
{
    const SassForm *const exit = check_form("EXIT");
    const SassForm *const load = check_form("LD.64");
    if ((exit == NULL) || (load == NULL))
    {
        return;
    }
    const unsigned long long exit_low = check_unguarded(exit->low);
    const unsigned long long exit_high = check_safe_high(exit->high);
    const unsigned long long unbarred = check_safe_high(load->high);
    const unsigned long long barred = unbarred & ~(7ULL << (SASS_WRITE_BARRIER_FIRST - 64u));
    // The cases set the late answers of their own. The answers that the machine file gives go back after them
    const unsigned int lates = s_machine.lates;
    char first[SASS_MACHINE_TOKEN];
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = first, .src = s_machine.late[0], .bytes = sizeof(first));
    s_machine.lates = 0u;
    check_instruction(0u, load->low, unbarred);
    check_instruction(1u, exit_low, exit_high);
    check_verdict("an LD.64 with no write barrier, not answered late", 2u, CUBIN_SAFE);
    VerbaLinea late_line = mmgr_line_over(s_machine.late[0], SASS_MACHINE_TOKEN);
    mmgr_line_put(&late_line, load->operation);
    (void)mmgr_line_finish(&late_line);
    s_machine.lates = 1u;
    check_verdict("an LD.64 with no write barrier, answered late", 2u, CUBIN_SAFE_LATE);
    check_instruction(0u, load->low, barred);
    check_verdict("an LD.64 setting write barrier 0, answered late", 2u, CUBIN_SAFE);
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = s_machine.late[0], .src = first, .bytes = sizeof(first));
    s_machine.lates = lates;
}

int program_main(int count, char **words)
{
    if ((count < 2) || !sass_machine_read(&s_machine, words[1]))
    {
        {
            EngineNote engine_note;
            engine_note_begun(&engine_note);
            mmgr_line_put(&engine_note.line, "cubin_safe_check <machine file> [<cubin>...]");
            mmgr_line_ch(&engine_note.line, '\n');
            engine_note_written(&engine_note);
        }
        return 2;
    }
    check_launches();
    check_registers();
    check_constants();
    check_lates();
    check_cases();
    unsigned int safe = 0u;
    for (int at = 2; at < count; at += 1)
    {
        PlatformFile *const file = platform_file_open(words[at], "rb");
        const size_t size = (file != NULL) ? platform_file_read_items(s_image, 1u, sizeof(s_image), file) : 0u;
        if (file != NULL)
        {
            platform_file_close(file);
        }
        unsigned long long where = 0ULL;
        const unsigned int verdict = cubin_safe_image(&s_machine, s_image, size, 0u, &where);
        safe += (verdict == CUBIN_SAFE) ? 1u : 0u;
        {
            VerbaLinea *const output_line = platform_line_out();
            mmgr_line_put(output_line, "  ");
            mmgr_line_put(output_line, words[at]);
            mmgr_line_put(output_line, ": ");
            mmgr_line_put(output_line, cubin_safe_name(verdict));
            mmgr_line_put(output_line, " at byte ");
            mmgr_line_decimal(output_line, where, 1u);
            mmgr_line_ch(output_line, '\n');
            platform_line_out_ended();
        }
    }
    if (count > 2)
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "  ");
        mmgr_line_decimal(output_line, safe, 1u);
        mmgr_line_put(output_line, " of ");
        mmgr_line_decimal_signed(output_line, count - 2);
        mmgr_line_put(output_line, " cubins safe to put to the part");
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "cubin safe check: ");
        mmgr_line_decimal(output_line, s_checks, 1u);
        mmgr_line_put(output_line, " checks, ");
        mmgr_line_decimal(output_line, s_failed, 1u);
        mmgr_line_put(output_line, " failed");
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }
    return (s_failed == 0u) ? 0 : 1;
}
