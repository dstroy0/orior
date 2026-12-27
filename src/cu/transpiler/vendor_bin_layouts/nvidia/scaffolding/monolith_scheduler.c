// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// monolith_scheduler.c: the scheduler bits that the compiler of NVIDIA writes, read from its cubins and gathered by
// operation. The program reads no listing and runs no disassembler. It reads the code sections of each cubin from the
// ELF, and our reader names each instruction through the machine file. The program reads its bits 105 to 127 through
// the fields that the machine file names (sass_machine.h).
//
//     monolith_scheduler <machine file> <record> <cubin>...
//
// For each operation, the record holds how often NVIDIA wrote it and the stalls that it gave it. It holds how often it
// set a write or a read barrier, and how often it waited. It also holds two readings of what the scheduler bits are
// for:
//
// - where the operation sets no write barrier, the fewest cycles that NVIDIA leaves between it and the first reader of
//   its register. That is the sum of the stalls between them. That count is the soonest that NVIDIA lets a reader read
//   the result. It applies to the operation wherever the compiler writes it.
// - where the operation sets a write barrier, how often a wait on that barrier is between it and the first reader of
//   its register. The record puts that against how often none is. A barrier counts its producers, and a wait on it
//   blocks until every one of them is back. The wait can be at the reader, or at any instruction before it.
// - where the operation sets none, and a later instruction of the same operation sets one, waited on before the read.
//   Then the barrier of the later one blocks the earlier result, and the two come back in the order that they went.
// - where the operation sets none, no later one blocks it, and an earlier instruction of the same operation sets one,
//   waited on before the read. Then the result follows that of the earlier one out of the same unit. The record holds
//   the fewest cycles that NVIDIA leaves between that wait and the read.
//
// and whether the form of the machine file for the operation records the barrier that NVIDIA writes.
#include "../../../../../../includes/base/error_frame/error_note.h"
#include "../../../../../../includes/file_defs/qry/writer/qry_member.h"
#include "../../../../../../includes/platform/platform.h"
#include "../sass_assemble.h"

#include "ascii_persona_bitorum/ascii_persona_bitorum.h"
#include "cellularum_laboro/cellularum_laboro.h"
#include "embed_types.h"
#include "endian/endian.h"
#include "memoria_operor/memoria_operor.h"

// the max bytes that a cubin takes, the max instructions that a section holds, and the max operations tracked apart.
// Then the max registers that an instruction reads, and the farthest that the scheduler looks for a reader past the
// instruction that it reads from
#define SCHEDULER_CUBIN_BYTES 4194304u

#define SCHEDULER_SECTION_INSTRUCTIONS 65536u

#define SCHEDULER_OPERATIONS 2048u
// the bytes of the record at max: a row of at most 1024 bytes for each operation, and its head
#define SCHEDULER_RECORD_BYTES ((SCHEDULER_OPERATIONS + 64ULL) * 1024ULL)

#define SCHEDULER_READS 16u

#define SCHEDULER_REACH 32u

// a register number no instruction names, for an instruction that writes none
#define SCHEDULER_NO_REGISTER 0xffffffffu

// one instruction of a section, its scheduler's fields read apart and the registers it writes and reads
typedef struct
{
    unsigned int operation;
    unsigned int stall;
    unsigned int write_barrier;
    unsigned int read_barrier;
    unsigned int wait;
    unsigned int control;
    unsigned int writes;
    unsigned int reads;
    unsigned int read[SCHEDULER_READS];
} SchedulerInstruction;

// one operation as NVIDIA wrote it, with everything gathered over every place where NVIDIA wrote it
typedef struct
{
    char name[SASS_MACHINE_TOKEN];
    unsigned long long count;
    unsigned long long stalls[16];
    unsigned long long yields;
    unsigned long long write_barriers;
    unsigned long long read_barriers;
    unsigned long long waits;
    unsigned int soonest_read;
    unsigned long long timed_reads;
    unsigned long long readers_waiting;
    unsigned long long readers_not_waiting;
    unsigned long long readers_behind_later;
    unsigned long long readers_behind_earlier;
    unsigned int soonest_after_earlier;
    unsigned long long machine_barriers;
    unsigned long long machine_read_barriers;
    unsigned long long machine_formed;
} SchedulerOperation;

static int scheduler_reads_register(const SchedulerInstruction *instruction, unsigned int number);
static void scheduler_instruction(const unsigned char *bytes, unsigned long long address,
                                  SchedulerInstruction *instruction);
static int scheduler_cubin(unsigned long long size);
static int scheduler_record(const char *path);

static SassMachine s_machine;

static unsigned char s_cubin[SCHEDULER_CUBIN_BYTES];

static SchedulerInstruction s_section[SCHEDULER_SECTION_INSTRUCTIONS];

static SchedulerOperation s_operation[SCHEDULER_OPERATIONS];

static unsigned int s_operations;

static unsigned long long s_instructions;

static unsigned long long s_unread;

static unsigned int s_cubins;

int program_main(int count, char **words)
{
    if ((count < 4) || !sass_machine_read(&s_machine, words[1]))
    {
        {
            EngineNote engine_note;
            engine_note_begun(&engine_note);
            mmgr_line_put(&engine_note.line, "monolith_scheduler <machine file> <record> <cubin>...");
            mmgr_line_ch(&engine_note.line, '\n');
            engine_note_written(&engine_note);
        }
        return 2;
    }
    for (int at = 3; at < count; at += 1)
    {
        PlatformFile *const file = platform_file_open(words[at], "rb");
        if (file == EMBED_NULL)
        {
            continue;
        }
        const embed_word size = platform_file_read_items(s_cubin, 1u, EMBED_SIZEOF(s_cubin), file);
        platform_file_close(file);
        s_cubins += ((size < EMBED_SIZEOF(s_cubin)) && scheduler_cubin(size)) ? 1u : 0u;
    }
    if (!scheduler_record(words[2]))
    {
        {
            EngineNote engine_note;
            engine_note_begun(&engine_note);
            mmgr_line_put(&engine_note.line, "the record ");
            mmgr_line_put(&engine_note.line, words[2]);
            mmgr_line_put(&engine_note.line, " was not written");
            mmgr_line_ch(&engine_note.line, '\n');
            engine_note_written(&engine_note);
        }
        return 2;
    }
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "monolith scheduler: ");
        mmgr_line_decimal(output_line, s_cubins, 1u);
        mmgr_line_put(output_line, " cubins, ");
        mmgr_line_decimal(output_line, s_instructions, 1u);
        mmgr_line_put(output_line, " instructions, ");
        mmgr_line_decimal(output_line, s_unread, 1u);
        mmgr_line_put(output_line, " no form reads, ");
        mmgr_line_decimal(output_line, s_operations, 1u);
        mmgr_line_put(output_line, " operations");
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }
    return 0;
}

// The instructions: a word and a field, an operation, predicates alone, and control. Also what an
// instruction reads and whether a register, and an instruction read whole.

// the order of the texts `left` and `right`, each read to its terminator or to `cap`: below 0 where `left`
// comes first, 0 where they are the same, above 0 where `right` does
static inline int instructions_text_order(const char *left, const char *right, embed_word cap)
{
    const embed_word left_length = EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = left, .cap = cap);
    const embed_word right_length = EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = right, .cap = cap);
    const embed_word shorter = (left_length < right_length) ? left_length : right_length;
    const embed_word reach = (shorter < cap) ? (shorter + 1u) : cap;
    const embed_word differs =
        EMBED_CALL(cellul.diff, CatenaFinitaCfg, .src = left, .cap = reach, .other = right, .ci = EMBED_FALSE);
    if (differs >= reach)
    {
        return 0;
    }
    // a byte of a text read as unsigned, and its order as a signed count
    return (int)(unsigned char)left[differs] - (int)(unsigned char)right[differs];
}

// the field of the scheduler that starts at `first`, `bits` wide, of the high word `high`
static unsigned int scheduler_field(unsigned long long high, unsigned int first, unsigned int bits)
{
    return (unsigned int)((high >> (first - 64u)) & ((1ULL << bits) - 1ULL));
}

// the operation named `name`, stored in s_operation where it is not yet: its number, or SCHEDULER_OPERATIONS where the
// table is full
static unsigned int scheduler_operation(const char *name)
{
    for (unsigned int at = 0u; at < s_operations; at += 1u)
    {
        if (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = s_operation[at].name, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                       .other = name, .ci = EMBED_FALSE))
        {
            return at;
        }
    }
    if (s_operations == SCHEDULER_OPERATIONS)
    {
        return SCHEDULER_OPERATIONS;
    }
    SchedulerOperation *const made = &s_operation[s_operations];
    EMBED_CALL(memor.set, MemoriaCfg, .dst = made, .bytes = EMBED_SIZEOF(*made), .val = 0);
    {
        VerbaLinea buffer_line = mmgr_line_over(made->name, EMBED_SIZEOF(made->name));
        mmgr_line_put(&buffer_line, name);
        (void)mmgr_line_finish(&buffer_line);
    }
    made->soonest_read = 0xFFFFFFFFu;
    made->soonest_after_earlier = 0xFFFFFFFFu;
    s_operations += 1u;
    return s_operations - 1u;
}

// 1 where the operation writes predicates alone: a compare that sets them and the logic over them, whose register
// operands are each read
static int scheduler_predicates_only(const char *operation)
{
    static const char *const setters[] = {"ISETP", "FSETP", "DSETP", "HSETP2", "PSETP", "PLOP3", "UISETP", "UPLOP3"};
    for (unsigned int at = 0u; at < (EMBED_SIZEOF(setters) / EMBED_SIZEOF(setters[0])); at += 1u)
    {
        if (instructions_text_order(operation, setters[at],
                                    (embed_word)(EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = setters[at],
                                                            .cap = PLATFORM_TEXT_TO_TERMINATOR))) == 0)
        {
            return 1;
        }
    }
    return 0;
}

// 1 where the operation leaves the straight line: a branch, a call, a return, an exit or a wait on other lanes. The
// call does not look for a reader past it
static int scheduler_control(const char *operation)
{
    static const char *const leaves[] = {"BRA",   "BRX",   "JMP",      "JMX", "CALL", "RET", "EXIT",  "BSSY",
                                         "BSYNC", "BREAK", "WARPSYNC", "BAR", "KILL", "BPT", "YIELD", "NANOSLEEP"};
    for (unsigned int at = 0u; at < (EMBED_SIZEOF(leaves) / EMBED_SIZEOF(leaves[0])); at += 1u)
    {
        if (instructions_text_order(operation, leaves[at],
                                    (embed_word)(EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = leaves[at],
                                                            .cap = PLATFORM_TEXT_TO_TERMINATOR))) == 0)
        {
            return 1;
        }
    }
    return 0;
}

// every register that `text` names, R then digits, added to the reads of the instruction. A register named with
// `.64` also adds the one after it, the second of its pair
static void scheduler_reads(const char *text, SchedulerInstruction *instruction)
{
    // each R, reached from the one before it
    for (const char *walk = text + EMBED_CALL(cellul.span_not, CatenaFinitaCfg, .src = text,
                                              .cap = PLATFORM_TEXT_TO_TERMINATOR, .other = "R");
         *walk != '\0'; walk += 1 + EMBED_CALL(cellul.span_not, CatenaFinitaCfg, .src = walk + 1,
                                               .cap = PLATFORM_TEXT_TO_TERMINATOR, .other = "R"))
    {
        // Explicit cast reads the byte as its code point
        const int starts = EMBED_CALL(ascii.in, AsciiCfg, .type = MMGR_ASCII_NUM, .byte = (embed_u8)walk[1]) &&
                           ((walk == text) || ((walk[-1] != 'U') && (walk[-1] != 'S')));
        if (!starts)
        {
            continue;
        }
        const char *after = EMBED_NULL;
        const unsigned long number =
            EMBED_CALL(cellul.to_ulong_in, TransfiguroCfg, .src = walk + 1, .end = &after, .base = 10);
        const unsigned int pair = (EMBED_CALL(cellul.starts, CatenaFinitaCfg, .src = after,
                                              .cap = PLATFORM_TEXT_TO_TERMINATOR, .other = ".64", .ci = EMBED_FALSE))
                                      ? 2u
                                      : 1u;
        for (unsigned int add = 0u; (add < pair) && (instruction->reads < SCHEDULER_READS); add += 1u)
        {
            instruction->read[instruction->reads] = (unsigned int)number + add;
            instruction->reads += 1u;
        }
    }
}

// 1 where `instruction` reads register `number`
static int scheduler_reads_register(const SchedulerInstruction *instruction, unsigned int number)
{
    for (unsigned int at = 0u; at < instruction->reads; at += 1u)
    {
        if (instruction->read[at] == number)
        {
            return 1;
        }
    }
    return 0;
}

// the instruction at `bytes` read into `instruction` and counted against its operation
static void scheduler_instruction(const unsigned char *bytes, unsigned long long address,
                                  SchedulerInstruction *instruction)
{
    const unsigned long long low = EMBED_CALL(parva_extremitas.rd, EndianCfg, .src = bytes, .width = MMGR_ENDIAN_64);
    const unsigned long long high =
        EMBED_CALL(parva_extremitas.rd, EndianCfg, .src = &bytes[8], .width = MMGR_ENDIAN_64);
    EMBED_CALL(memor.set, MemoriaCfg, .dst = instruction, .bytes = EMBED_SIZEOF(*instruction), .val = 0);
    instruction->stall = scheduler_field(high, SASS_STALL_FIRST, 4u);
    instruction->write_barrier = scheduler_field(high, SASS_WRITE_BARRIER_FIRST, 3u);
    instruction->read_barrier = scheduler_field(high, SASS_READ_BARRIER_FIRST, 3u);
    instruction->wait = scheduler_field(high, SASS_WAIT_FIRST, 6u);
    instruction->writes = SCHEDULER_NO_REGISTER;
    instruction->control = 1u;
    char text[256];
    char name[SASS_MACHINE_TOKEN];
    SassInstructionParts parts;
    const int read = sass_encoding_read(&s_machine, low, high, address, text, EMBED_SIZEOF(text));
    if (read)
    {
        sass_instruction_read(text, &parts);
        {
            VerbaLinea buffer_line = mmgr_line_over(name, EMBED_SIZEOF(name));
            mmgr_line_put(&buffer_line, parts.operation);
            (void)mmgr_line_finish(&buffer_line);
        }
    }
    else
    {
        {
            VerbaLinea buffer_line = mmgr_line_over(name, EMBED_SIZEOF(name));
            mmgr_line_put(&buffer_line, "no form, key 0x");
            mmgr_line_hex(&buffer_line, low & 0xfffULL, 3u);
            (void)mmgr_line_finish(&buffer_line);
        }
        s_unread += 1ULL;
    }
    s_instructions += 1ULL;
    instruction->operation = scheduler_operation(name);
    if (instruction->operation == SCHEDULER_OPERATIONS)
    {
        return;
    }
    SchedulerOperation *const operation = &s_operation[instruction->operation];
    operation->count += 1ULL;
    operation->stalls[instruction->stall] += 1ULL;
    operation->yields += (unsigned long long)scheduler_field(high, SASS_YIELD_FIRST, 1u);
    operation->write_barriers += (instruction->write_barrier != SASS_BARRIER_NONE) ? 1ULL : 0ULL;
    operation->read_barriers += (instruction->read_barrier != SASS_BARRIER_NONE) ? 1ULL : 0ULL;
    operation->waits += (instruction->wait != 0u) ? 1ULL : 0ULL;
    if (!read)
    {
        return;
    }
    const SassForm *const form = sass_machine_form(&s_machine, &parts);
    if (form != EMBED_NULL)
    {
        operation->machine_formed += 1ULL;
        operation->machine_barriers += sass_barrier_set(form->high, SASS_WRITE_BARRIER_FIRST) ? 1ULL : 0ULL;
        operation->machine_read_barriers += sass_barrier_set(form->high, SASS_READ_BARRIER_FIRST) ? 1ULL : 0ULL;
    }
    instruction->control = (unsigned int)scheduler_control(parts.operation);
    // the outputs lead: any predicates first, then the register written, where the operation writes one. A compare or
    // a logic over predicates writes predicates alone, and an operation that leaves the straight line reads its
    // register
    unsigned int written = 0u;
    while ((written < parts.operands) && (parts.type[written] == SASS_OPERAND_PREDICATE))
    {
        written += 1u;
    }
    const int writes_register = (written < parts.operands) && (parts.type[written] == SASS_OPERAND_REGISTER) &&
                                !instruction->control && !scheduler_predicates_only(parts.operation);
    if (writes_register && (!EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = parts.operand[written],
                                        .cap = PLATFORM_TEXT_TO_TERMINATOR, .other = "RZ", .ci = EMBED_FALSE)))
    {
        instruction->writes = (unsigned int)EMBED_CALL(
            cellul.to_ulong_in, TransfiguroCfg, .src = parts.operand[written] + 1, .end = EMBED_NULL, .base = 10);
    }
    for (unsigned int at = writes_register ? (written + 1u) : 0u; at < parts.operands; at += 1u)
    {
        scheduler_reads(parts.operand[at], instruction);
    }
}

// The schedule. That is the wait of an instruction, the same operation, what is behind later or earlier,
// an instruction followed, and the container read. Then the stalls, the operations by count, and the record written

// the order of the texts `left` and `right`, each read to its terminator or to `cap`: below 0 where `left`
// comes first, 0 where they are the same, above 0 where `right` does
static inline int schedule_text_order(const char *left, const char *right, embed_word cap)
{
    const embed_word left_length = EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = left, .cap = cap);
    const embed_word right_length = EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = right, .cap = cap);
    const embed_word shorter = (left_length < right_length) ? left_length : right_length;
    const embed_word reach = (shorter < cap) ? (shorter + 1u) : cap;
    const embed_word differs =
        EMBED_CALL(cellul.diff, CatenaFinitaCfg, .src = left, .cap = reach, .other = right, .ci = EMBED_FALSE);
    if (differs >= reach)
    {
        return 0;
    }
    // a byte of a text read as unsigned, and its order as a signed count
    return (int)(unsigned char)left[differs] - (int)(unsigned char)right[differs];
}

// 1 where an instruction of the section from `first` to `last` waits on barrier `barrier`
static int scheduler_waited(unsigned int barrier, unsigned int first, unsigned int last)
{
    for (unsigned int at = first; at <= last; at += 1u)
    {
        if ((s_section[at].wait >> barrier) & 1u)
        {
            return 1;
        }
    }
    return 0;
}

// 1 where operations `one` and `two` share their names before the first dot
static int scheduler_same_operation(unsigned int one, unsigned int two)
{
    const char *const left = s_operation[one].name;
    const char *const right = s_operation[two].name;
    const embed_word length =
        EMBED_CALL(cellul.span_not, CatenaFinitaCfg, .src = left, .cap = PLATFORM_TEXT_TO_TERMINATOR, .other = ".");
    return (length == EMBED_CALL(cellul.span_not, CatenaFinitaCfg, .src = right, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                                 .other = ".")) &&
           (schedule_text_order(left, right, (embed_word)(length)) == 0);
}

// 1 where an instruction after `writer` and before `reader`, of the operation of the writer, sets a write barrier. An
// instruction after it, and no later than the reader, waits on that barrier
static int scheduler_behind_later(unsigned int writer, unsigned int reader)
{
    for (unsigned int at = writer + 1u; at < reader; at += 1u)
    {
        const SchedulerInstruction *const later = &s_section[at];
        if ((later->operation != SCHEDULER_OPERATIONS) && (later->write_barrier != SASS_BARRIER_NONE) &&
            scheduler_same_operation(s_section[writer].operation, later->operation) &&
            scheduler_waited(later->write_barrier, at + 1u, reader))
        {
            return 1;
        }
    }
    return 0;
}

// where an instruction before `writer`, of the operation of the writer and no farther back than SCHEDULER_REACH, sets
// a write barrier. An instruction after the writer, and no later than `reader`, waits on it. The return is the cycles
// between the first such wait and the reader, or UINT_MAX where there is none
static unsigned int scheduler_behind_earlier(unsigned int writer, unsigned int reader)
{
    const unsigned int reach = (writer > SCHEDULER_REACH) ? (writer - SCHEDULER_REACH) : 0u;
    for (unsigned int back = writer; back > reach; back -= 1u)
    {
        const SchedulerInstruction *const earlier = &s_section[back - 1u];
        if ((earlier->operation == SCHEDULER_OPERATIONS) || (earlier->write_barrier == SASS_BARRIER_NONE) ||
            !scheduler_same_operation(s_section[writer].operation, earlier->operation))
        {
            continue;
        }
        for (unsigned int at = writer + 1u; at <= reader; at += 1u)
        {
            if ((s_section[at].wait >> earlier->write_barrier) & 1u)
            {
                unsigned int cycles = 0u;
                for (unsigned int step = at; step < reader; step += 1u)
                {
                    cycles += s_section[step].stall;
                }
                return cycles;
            }
        }
    }
    return 0xFFFFFFFFu;
}

// each instruction of a section that writes a register, followed to the first instruction that reads it. Where the
// writer sets a write barrier, the call records whether a wait on it is between them. Where it sets none, the call
// records whether the barrier of a later one blocks it, and else the cycles between them. The look stops at an
// instruction that leaves the straight line, at one that writes the register again, and past SCHEDULER_REACH
// instructions
static void scheduler_follow(unsigned int count)
{
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        const SchedulerInstruction *const writer = &s_section[at];
        if ((writer->writes == SCHEDULER_NO_REGISTER) || (writer->operation == SCHEDULER_OPERATIONS))
        {
            continue;
        }
        SchedulerOperation *const operation = &s_operation[writer->operation];
        unsigned int cycles = 0u;
        // The loop ends on its condition, and each early end clears its flag.
        int going = 1;
        for (unsigned int next = at + 1u; going && ((next < count) && (next <= at + SCHEDULER_REACH)); next += 1u)
        {
            cycles += s_section[next - 1u].stall;
            const SchedulerInstruction *const reader = &s_section[next];
            if (scheduler_reads_register(reader, writer->writes))
            {
                if (writer->write_barrier != SASS_BARRIER_NONE)
                {
                    const int waited = scheduler_waited(writer->write_barrier, at + 1u, next);
                    operation->readers_waiting += waited ? 1ULL : 0ULL;
                    operation->readers_not_waiting += waited ? 0ULL : 1ULL;
                }
                else if (scheduler_behind_later(at, next))
                {
                    operation->readers_behind_later += 1ULL;
                }
                else if (scheduler_behind_earlier(at, next) != 0xFFFFFFFFu)
                {
                    const unsigned int after = scheduler_behind_earlier(at, next);
                    operation->readers_behind_earlier += 1ULL;
                    operation->soonest_after_earlier =
                        (after < operation->soonest_after_earlier) ? after : operation->soonest_after_earlier;
                }
                else
                {
                    operation->timed_reads += 1ULL;
                    operation->soonest_read = (cycles < operation->soonest_read) ? cycles : operation->soonest_read;
                }
                going = 0;
                continue;
            }
            if (reader->control || (reader->writes == writer->writes))
            {
                going = 0;
                continue;
            }
        }
    }
}

// every code section of the ELF in s_cubin, `size` bytes, read and followed. 1, or 0 where it is not an ELF this
// reads
static int scheduler_cubin(unsigned long long size)
{
    if ((size < 0x40ULL) || (EMBED_CALL(memor.cmp, MemoriaCfg, .src = s_cubin,
                                        .other = "\x7f"
                                                 "ELF",
                                        .bytes = 4u) != 0))
    {
        return 0;
    }
    const unsigned long long table =
        EMBED_CALL(parva_extremitas.rd, EndianCfg, .src = &s_cubin[0x28], .width = MMGR_ENDIAN_64);
    const unsigned int entry =
        (unsigned int)EMBED_CALL(parva_extremitas.rd, EndianCfg, .src = &s_cubin[0x3a], .width = MMGR_ENDIAN_16);
    const unsigned int count =
        (unsigned int)EMBED_CALL(parva_extremitas.rd, EndianCfg, .src = &s_cubin[0x3c], .width = MMGR_ENDIAN_16);
    const unsigned int names =
        (unsigned int)EMBED_CALL(parva_extremitas.rd, EndianCfg, .src = &s_cubin[0x3e], .width = MMGR_ENDIAN_16);
    if ((names >= count) || ((table + ((unsigned long long)entry * count)) > size))
    {
        return 0;
    }
    const unsigned long long strings =
        EMBED_CALL(parva_extremitas.rd, EndianCfg, .src = &s_cubin[table + ((unsigned long long)entry * names) + 0x18],
                   .width = MMGR_ENDIAN_64);
    for (unsigned int section = 0u; section < count; section += 1u)
    {
        const unsigned char *const header = &s_cubin[table + ((unsigned long long)entry * section)];
        const unsigned long long label =
            strings + EMBED_CALL(parva_extremitas.rd, EndianCfg, .src = header, .width = MMGR_ENDIAN_32);
        const unsigned long long offset =
            EMBED_CALL(parva_extremitas.rd, EndianCfg, .src = &header[0x18], .width = MMGR_ENDIAN_64);
        const unsigned long long length =
            EMBED_CALL(parva_extremitas.rd, EndianCfg, .src = &header[0x20], .width = MMGR_ENDIAN_64);
        if ((label >= size) ||
            (!EMBED_CALL(cellul.starts, CatenaFinitaCfg, .src = (const char *)&s_cubin[label],
                         .cap = PLATFORM_TEXT_TO_TERMINATOR, .other = ".text.", .ci = EMBED_FALSE)) ||
            ((offset + length) > size))
        {
            continue;
        }
        const unsigned int instructions = (unsigned int)(length / 16ULL);
        const unsigned int retained =
            (instructions < SCHEDULER_SECTION_INSTRUCTIONS) ? instructions : SCHEDULER_SECTION_INSTRUCTIONS;
        for (unsigned int at = 0u; at < retained; at += 1u)
        {
            scheduler_instruction(&s_cubin[offset + (16ULL * at)], 16ULL * at, &s_section[at]);
        }
        scheduler_follow(retained);
    }
    return 1;
}

// the stalls that an operation got, as the least, the max, and the one given most often
static void scheduler_stalls(const SchedulerOperation *operation, char *text, embed_word room)
{
    unsigned int least = 16u;
    unsigned int max = 0u;
    unsigned int often = 0u;
    for (unsigned int stall = 0u; stall < 16u; stall += 1u)
    {
        if (operation->stalls[stall] == 0ULL)
        {
            continue;
        }
        least = (stall < least) ? stall : least;
        max = stall;
        often = (operation->stalls[stall] > operation->stalls[often]) ? stall : often;
    }
    {
        VerbaLinea buffer_line = mmgr_line_over(text, room);
        mmgr_line_decimal(&buffer_line, least, 1u);
        mmgr_line_put(&buffer_line, " to ");
        mmgr_line_decimal(&buffer_line, max, 1u);
        mmgr_line_put(&buffer_line, ", usually ");
        mmgr_line_decimal(&buffer_line, often, 1u);
        (void)mmgr_line_finish(&buffer_line);
    }
}

static int scheduler_by_count(const void *left, const void *right)
{
    const SchedulerOperation *const one = (const SchedulerOperation *)left;
    const SchedulerOperation *const two = (const SchedulerOperation *)right;
    return (one->count < two->count)
               ? 1
               : ((one->count > two->count) ? -1
                                            : schedule_text_order(one->name, two->name, PLATFORM_TEXT_TO_TERMINATOR));
}

// the record: every operation by how often NVIDIA wrote it, and the readings gathered from them
static int scheduler_record(const char *path)
{
    // The record grows over every operation, thus it is on the movable tier. It goes whole to the run's writer at the
    // end
    PlatformText record;
    platform_text_begun(&record, SCHEDULER_RECORD_BYTES, platform_place_g_program_owner, PLATFORM_TIER_MOVABLE);
    VerbaLinea *const out = &record.line;
    {
        // the room of the sort, on the temporary tier, which goes back as the sort ends
        void *const sort_room =
            platform_cell_taken((unsigned long long)(s_operations) * (unsigned long long)(EMBED_SIZEOF(s_operation[0])),
                                platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
        (void)EMBED_CALL(memor.sort, MemoriaCfg, .dst = s_operation, .bytes = EMBED_SIZEOF(s_operation[0]),
                         .scratch = sort_room, .count = s_operations, .order = scheduler_by_count);
        platform_cell_released(sort_room, platform_place_g_program_owner);
    }
    {
        mmgr_line_put(out, "# The scheduler's bits NVIDIA's compiler writes\n\n");
    }
    {
        mmgr_line_put(out,
                      "Written by `monolith_scheduler.sh` whole on every run. Every CUDA source of the tree is built "
                      "by NVIDIA's compiler for one part, each cubin's code sections are read from the ELF, each "
                      "instruction is named by our reader through the machine file and its bits 105 to 127 read "
                      "through the fields the machine file names. No listing is read and no disassembler is run.\n\n");
    }
    {
        mmgr_line_decimal(out, s_cubins, 1u);
        mmgr_line_put(out, " cubins, ");
        mmgr_line_decimal(out, s_instructions, 1u);
        mmgr_line_put(out, " instructions, ");
        mmgr_line_decimal(out, s_unread, 1u);
        mmgr_line_put(out, " no form reads, ");
        mmgr_line_decimal(out, s_operations, 1u);
        mmgr_line_put(out, " operations.\n\n");
    }
    {
        mmgr_line_put(
            out,
            "An operation's soonest read is the fewest cycles, its stalls summed, between it and the first instruction "
            "that reads the register it writes, over every place it sets no write barrier and no later one blocks it. "
            "Readers waiting count the first readers of a register it writes with a write barrier where a wait on that "
            "barrier is between the two, at the reader or before it, against those where none does. A barrier counts "
            "its producers, and a wait on it blocks until all of them are back. Behind a later one counts the first "
            "readers of a register it writes with no barrier where a later instruction of the same operation sets one, "
            "waited on before the read. Behind an earlier one counts those where no later one does and an earlier "
            "instruction of the same operation sets one, waited on before the read, with the fewest cycles between "
            "that wait and the read. The machine file columns count the places whose form records a write barrier, and "
            "a read barrier, against the places a form was found.\n\n");
    }
    {
        mmgr_line_put(out,
                      "| operation | written | stalls | write barrier | read barrier | waits | soonest read | readers "
                      "waiting | behind a later one | behind an earlier one | machine file write | machine file read "
                      "|\n|---|---|---|---|---|---|---|---|---|---|---|---|\n");
    }
    for (unsigned int at = 0u; at < s_operations; at += 1u)
    {
        const SchedulerOperation *const operation = &s_operation[at];
        char stalls[64];
        char soonest[64];
        scheduler_stalls(operation, stalls, EMBED_SIZEOF(stalls));
        if (operation->timed_reads == 0ULL)
        {
            VerbaLinea buffer_line = mmgr_line_over(soonest, EMBED_SIZEOF(soonest));
            mmgr_line_put(&buffer_line, "-");
            (void)mmgr_line_finish(&buffer_line);
        }
        else
        {
            VerbaLinea buffer_line = mmgr_line_over(soonest, EMBED_SIZEOF(soonest));
            mmgr_line_decimal(&buffer_line, operation->soonest_read, 1u);
            mmgr_line_put(&buffer_line, " over ");
            mmgr_line_decimal(&buffer_line, operation->timed_reads, 1u);
            (void)mmgr_line_finish(&buffer_line);
        }
        char earlier[64];
        if (operation->readers_behind_earlier == 0ULL)
        {
            VerbaLinea buffer_line = mmgr_line_over(earlier, EMBED_SIZEOF(earlier));
            mmgr_line_put(&buffer_line, "0");
            (void)mmgr_line_finish(&buffer_line);
        }
        else
        {
            VerbaLinea buffer_line = mmgr_line_over(earlier, EMBED_SIZEOF(earlier));
            mmgr_line_decimal(&buffer_line, operation->readers_behind_earlier, 1u);
            mmgr_line_put(&buffer_line, ", ");
            mmgr_line_decimal(&buffer_line, operation->soonest_after_earlier, 1u);
            mmgr_line_put(&buffer_line, " after the wait");
            (void)mmgr_line_finish(&buffer_line);
        }
        {
            mmgr_line_put(out, "| `");
            mmgr_line_put(out, operation->name);
            mmgr_line_put(out, "` | ");
            mmgr_line_decimal(out, operation->count, 1u);
            mmgr_line_put(out, " | ");
            mmgr_line_put(out, stalls);
            mmgr_line_put(out, " | ");
            mmgr_line_decimal(out, operation->write_barriers, 1u);
            mmgr_line_put(out, " | ");
            mmgr_line_decimal(out, operation->read_barriers, 1u);
            mmgr_line_put(out, " | ");
            mmgr_line_decimal(out, operation->waits, 1u);
            mmgr_line_put(out, " | ");
            mmgr_line_put(out, soonest);
            mmgr_line_put(out, " | ");
            mmgr_line_decimal(out, operation->readers_waiting, 1u);
            mmgr_line_put(out, " of ");
            mmgr_line_decimal(out, operation->readers_waiting + operation->readers_not_waiting, 1u);
            mmgr_line_put(out, " | ");
            mmgr_line_decimal(out, operation->readers_behind_later, 1u);
            mmgr_line_put(out, " | ");
            mmgr_line_put(out, earlier);
            mmgr_line_put(out, " | ");
            mmgr_line_decimal(out, operation->machine_barriers, 1u);
            mmgr_line_put(out, " of ");
            mmgr_line_decimal(out, operation->machine_formed, 1u);
            mmgr_line_put(out, " | ");
            mmgr_line_decimal(out, operation->machine_read_barriers, 1u);
            mmgr_line_put(out, " of ");
            mmgr_line_decimal(out, operation->machine_formed, 1u);
            mmgr_line_put(out, " |\n");
        }
    }
    const char *const bytes = platform_text_bytes(&record);
    const int filed = mmgr_line_ok(out) && (bytes != EMBED_NULL) &&
                      (qry_member_written(path, bytes, platform_text_size(&record)) != 0ULL);
    platform_text_ended(&record);
    return filed;
}
