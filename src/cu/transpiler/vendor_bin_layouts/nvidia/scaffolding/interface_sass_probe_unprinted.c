// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// interface_sass_probe_unprinted.c: bits that the disassembler does not print, probed on the part. A question is a few
// instructions put in place of the IADD3 of the kernel, one of them the instruction whose bits the probe turns. The
// probe assembles that instruction through the machine file, and writes every value of the field into its encoding in
// turn. It runs each encoding on the part over one case.
//
// The probe records what the part answers for each value, against the answer that the printed text gives. A value that
// answers as printed leaves the field with no effect on this question. A value that answers in another way, or does
// not run, shows that the part reads the field.
//
// The probe calls no disassembler. The pattern cubin, the text of the kernel and the runner come from an earlier run.
// The runner loads a cubin, and runs its kernel over one case of eight words.
//
//     interface_sass_probe_unprinted <runner> <pattern cubin> <kernel text> <machine file> <folder> <record>
//
// The text of the kernel opens with the label of its section, `.text.<kernel>:`, which names the kernel that the probe
// writes the cubin into. The kernel loads the first two words of the case into R0 and R7. It stores R7 as the first
// word of the answer.
#include "../../../../../../includes/base/error_frame/error_note.h"
#include "../../../../../../includes/file_defs/qry/writer/qry_member.h"
#include "../../../../../../includes/platform/platform.h"
#include "../../../lstar/interface/interface.h"
#include "../cubin_safe.h"
#include "../cubin_write.h"
#include "../sass_assemble.h"
#include "../sass_machine.h"

#include "cellularum_laboro/cellularum_laboro.h"
#include "endian/endian.h"
#include "memoria_operor/memoria_operor.h"

// the max bytes a cubin, its code, a text and a run's output take
#define UNPRINTED_CUBIN_BYTES 262144u

#define UNPRINTED_CODE_BYTES 65536u

#define UNPRINTED_TEXT_BYTES 65536u

#define UNPRINTED_OUTPUT_BYTES 65536u

#define UNPRINTED_EXITS 256u

// the limit of a run: one load and one launch, far under a second. The call ends a turned encoding here that leaves
// the part in a wait, and reads it as not run
#define UNPRINTED_LIMIT 10000000ULL

// the widest field turned through every value, and the max bits a question fixes beside it
#define UNPRINTED_FIELD_MAX 6u

#define UNPRINTED_FIXED 2u

// the words that a run answers. The kernel stores R7 as the first and zero as the other three, and a question can
// store over those three
#define UNPRINTED_COPIES 4u

// the registers that a thread of every written cubin declares, the max that a cubin declares. A kernel refuses a
// register number past the count that it declares as an illegal instruction, and the pattern declares 10. Thus the
// call probes a register field under a count that covers every number
#define UNPRINTED_REGISTERS 255u

// the bits of the high word that are the operation's, 64 to 104, and not the scheduler's
#define UNPRINTED_OPERATION_HIGH 0x1ffffffffffULL

// bits that a question fixes at one value while the call turns the field
typedef struct
{
    unsigned int first;
    unsigned int bits;
    unsigned long long value;
} UnprintedFixed;

// one question: the lines put in place of the IADD3 of the kernel, and the one among them whose bits the call turns.
// Then the field turned, the bits fixed beside it, and the word that, as the printed text tells, the part answers
typedef struct
{
    const char *lines;
    const char *turned;
    unsigned int first;
    unsigned int bits;
    UnprintedFixed fixed[UNPRINTED_FIXED];
    unsigned int answer;
} UnprintedQuestion;

// the code sets P1 true and P2 false before every question that reads a predicate. Thus a field that names one reads a
// value known on each side
#define UNPRINTED_PREDICATES "ISETP.NE.U32.AND P1, PT, R0, RZ, PT\nISETP.NE.U32.AND P2, PT, RZ, RZ, PT\n"

// the load of the case's first word and the store of R0 into the answer's third word, each through the descriptor
// register the kernel loaded
#define UNPRINTED_LOAD "LDG.E.CONSTANT R7, term[UR4][R2.64]"

#define UNPRINTED_STORE "STG.E term[UR4][R4.64+0x8], R0"

#define UNPRINTED_ATOMIC "ATOMG.E.ADD.64.STRONG.GPU PT, R8, term[UR4][R4.64+0x8], R0"

// the word an atomic found stored as the answer's second word, and the third word it wrote loaded into R7
#define UNPRINTED_ATOMIC_READ "\nSTG.E term[UR4][R4.64+0x4], R8\nLDG.E.CONSTANT R7, term[UR4][R4.64+0x8]"

// every predicate from P0 to P6 set false, and every one set true
#define UNPRINTED_FALSE                                                                                                \
    "ISETP.NE.U32.AND P0, PT, RZ, RZ, PT\nISETP.NE.U32.AND P1, PT, RZ, RZ, PT\nISETP.NE.U32.AND P2, PT, RZ, RZ, PT\n"  \
    "ISETP.NE.U32.AND P3, PT, RZ, RZ, PT\nISETP.NE.U32.AND P4, PT, RZ, RZ, PT\nISETP.NE.U32.AND P5, PT, RZ, RZ, PT\n"  \
    "ISETP.NE.U32.AND P6, PT, RZ, RZ, PT\n"
#define UNPRINTED_TRUE                                                                                                 \
    "ISETP.NE.U32.AND P0, PT, R0, RZ, PT\nISETP.NE.U32.AND P1, PT, R0, RZ, PT\nISETP.NE.U32.AND P2, PT, R0, RZ, PT\n"  \
    "ISETP.NE.U32.AND P3, PT, R0, RZ, PT\nISETP.NE.U32.AND P4, PT, R0, RZ, PT\nISETP.NE.U32.AND P5, PT, R0, RZ, PT\n"  \
    "ISETP.NE.U32.AND P6, PT, R0, RZ, PT\n"

// The questions of the open item of the machine file. The case is 0xb and 0x7. R2 holds the address of the case, R4
// that of the answer, and UR4 the memory descriptor that the kernel loaded from `c[0x0][0x118]`.
static const UnprintedQuestion s_questions[] = {
    // IMAD's carry-in predicate, which IMAD reads as IMAD.X and prints nowhere else
    {UNPRINTED_PREDICATES "IMAD.IADD R7, R0, 0x1, R7",
     "IMAD.IADD R7, R0, 0x1, R7",
     87u,
     4u,
     {{0u, 0u, 0ULL}},
     0x00000012u},
    {UNPRINTED_PREDICATES "IMAD.IADD R7, R0, 0x1, -R7",
     "IMAD.IADD R7, R0, 0x1, -R7",
     87u,
     4u,
     {{0u, 0u, 0ULL}},
     0x00000004u},
    // ISETP's predicate beside its printed ones, which ISETP reads as .EX, probed where the comparison is true and
    // where
    // it does not
    {UNPRINTED_PREDICATES "ISETP.GE.U32.AND P0, PT, R0, R7, PT\nSEL R7, R0, RZ, P0",
     "ISETP.GE.U32.AND P0, PT, R0, R7, PT",
     68u,
     4u,
     {{0u, 0u, 0ULL}},
     0x0000000bu},
    {UNPRINTED_PREDICATES "ISETP.GE.U32.AND P0, PT, R7, R0, PT\nSEL R7, R0, RZ, P0",
     "ISETP.GE.U32.AND P0, PT, R7, R0, PT",
     68u,
     4u,
     {{0u, 0u, 0ULL}},
     0x00000000u},
    // the predicate of the load at 64 to 67, with its number inverted at 64 to 66, and bit 67 that negates it. The call
    // probes it with every predicate false, and then with every predicate true
    {UNPRINTED_FALSE UNPRINTED_LOAD, UNPRINTED_LOAD, 64u, 4u, {{0u, 0u, 0ULL}}, 0x0000000bu},
    {UNPRINTED_TRUE UNPRINTED_LOAD, UNPRINTED_LOAD, 64u, 4u, {{0u, 0u, 0ULL}}, 0x0000000bu},
    // the load's predicate printed, each assembled into the field at 64 and run as written: P1 is true and P2 false
    {UNPRINTED_PREDICATES UNPRINTED_LOAD ", P1", UNPRINTED_LOAD ", P1", 0u, 0u, {{0u, 0u, 0ULL}}, 0x0000000bu},
    {UNPRINTED_PREDICATES UNPRINTED_LOAD ", P2", UNPRINTED_LOAD ", P2", 0u, 0u, {{0u, 0u, 0ULL}}, 0x00000000u},
    {UNPRINTED_PREDICATES UNPRINTED_LOAD ", !P1", UNPRINTED_LOAD ", !P1", 0u, 0u, {{0u, 0u, 0ULL}}, 0x00000000u},
    {UNPRINTED_PREDICATES UNPRINTED_LOAD ", !P2", UNPRINTED_LOAD ", !P2", 0u, 0u, {{0u, 0u, 0ULL}}, 0x0000000bu},
    {UNPRINTED_PREDICATES UNPRINTED_LOAD ", !PT", UNPRINTED_LOAD ", !PT", 0u, 0u, {{0u, 0u, 0ULL}}, 0x00000000u},
    // the load's descriptor register, with bit 101 clear and with it set
    {UNPRINTED_LOAD, UNPRINTED_LOAD, 32u, 6u, {{101u, 1u, 0ULL}}, 0x0000000bu},
    {UNPRINTED_LOAD, UNPRINTED_LOAD, 32u, 6u, {{101u, 1u, 1ULL}}, 0x0000000bu},
    // the two bits past the load's descriptor register
    {UNPRINTED_LOAD, UNPRINTED_LOAD, 38u, 2u, {{0u, 0u, 0ULL}}, 0x0000000bu},
    // the 64-bit atomic add of NVIDIA, which the resident runs, at every value of bits 64 to 71. There its compare and
    // swap encodes the second register that it reads, and its descriptor register sits. R0 and R1 go added to the third
    // and fourth words of the answer. The word that it found goes stored as the second, and the call reads the third
    // back
    {UNPRINTED_ATOMIC UNPRINTED_ATOMIC_READ, UNPRINTED_ATOMIC, 64u, 8u, {{0u, 0u, 0ULL}}, 0x0000000bu},
    // the same with 64 to 71 fixed at 100, and R100 and R101 set to known words first: 0 and 0, 4 and 0, 0 and 1. Where
    // the address read the pair, 4 would move the add to the fourth word. A 1 in the high word would move it past every
    // word that the question allocates
    {"IMAD.MOV.U32 R100, RZ, RZ, 0x0\nIMAD.MOV.U32 R101, RZ, RZ, 0x0\n" UNPRINTED_ATOMIC UNPRINTED_ATOMIC_READ,
     UNPRINTED_ATOMIC,
     64u,
     0u,
     {{64u, 8u, 100ULL}},
     0x0000000bu},
    {"IMAD.MOV.U32 R100, RZ, RZ, 0x4\nIMAD.MOV.U32 R101, RZ, RZ, 0x0\n" UNPRINTED_ATOMIC UNPRINTED_ATOMIC_READ,
     UNPRINTED_ATOMIC,
     64u,
     0u,
     {{64u, 8u, 100ULL}},
     0x0000000bu},
    {"IMAD.MOV.U32 R100, RZ, RZ, 0x0\nIMAD.MOV.U32 R101, RZ, RZ, 0x1\n" UNPRINTED_ATOMIC UNPRINTED_ATOMIC_READ,
     UNPRINTED_ATOMIC,
     64u,
     0u,
     {{64u, 8u, 100ULL}},
     0x0000000bu},
    // the store's descriptor register with bit 101 clear, and the two bits past it, read back through a load
    {UNPRINTED_STORE "\nLDG.E.CONSTANT R7, term[UR4][R4.64+0x8]",
     UNPRINTED_STORE,
     64u,
     6u,
     {{101u, 1u, 0ULL}},
     0x0000000bu},
    {UNPRINTED_STORE "\nLDG.E.CONSTANT R7, term[UR4][R4.64+0x8]",
     UNPRINTED_STORE,
     70u,
     2u,
     {{0u, 0u, 0ULL}},
     0x0000000bu},
};

static unsigned long long unprinted_file_read(const char *path, unsigned char *bytes, unsigned long long room);
static unsigned long long unprinted_bits_read(unsigned long long low, unsigned long long high, unsigned int first,
                                              unsigned int bits);
static void unprinted_binary(unsigned long long value, unsigned int bits, char *text);
static int unprinted_text(const char *kernel_text, const char *lines, char *text, embed_word room);
static int unprinted_kernel(const char *kernel_text, char *kernel, embed_word room);
static unsigned int unprinted_find(const unsigned char *code, unsigned int count, unsigned long long low,
                                   unsigned long long high, unsigned int *found, unsigned int room);
static void unprinted_place_write(unsigned char *code, unsigned int place, const UnprintedFixed *fixed,
                                  unsigned int fixed_count, unsigned int first, unsigned int bits,
                                  unsigned long long value);
static int unprinted_run(const unsigned char *code, unsigned long long code_size, unsigned int *answered, char *ended,
                         embed_word room);
static int unprinted_query(const UnprintedQuestion *question, unsigned int number, VerbaLinea *record);
static void unprinted_forms(VerbaLinea *record);

static SassMachine s_machine;

// the runner, the folder that the probe writes a cubin into, the kernel and the size of the pattern cubin, as main got
// them
static const char *s_runner;

static const char *s_folder;

static char s_kernel[128];

static unsigned long long s_pattern_size;

static unsigned char s_pattern[UNPRINTED_CUBIN_BYTES];

static unsigned char s_code[UNPRINTED_CODE_BYTES];

static unsigned char s_turned[UNPRINTED_CODE_BYTES];

static char s_kernel_text[UNPRINTED_TEXT_BYTES];

static char s_query_text[UNPRINTED_TEXT_BYTES];

// the bytes of the record at max
#define UNPRINTED_RECORD_BYTES (1ULL << 26u)

// the record of the probe, a movable text that grows over every question
static PlatformText s_record;

// The record written as the file at `path` through the run's writer, and its text then let go. The result is 1, or 0
// with the reason noted
static int unprinted_record_filed(const char *path)
{
    const char *const bytes = platform_text_bytes(&s_record);
    const int filed = mmgr_line_ok(&s_record.line) && (bytes != EMBED_NULL) &&
                      (qry_member_written(path, bytes, platform_text_size(&s_record)) != 0ULL);
    platform_text_ended(&s_record);
    if (!filed)
    {
        EngineNote engine_note;
        engine_note_begun(&engine_note);
        mmgr_line_put(&engine_note.line, "the record ");
        mmgr_line_put(&engine_note.line, path);
        mmgr_line_put(&engine_note.line, " could not be written");
        mmgr_line_ch(&engine_note.line, '\n');
        engine_note_written(&engine_note);
    }
    return filed;
}

int program_main(int count, char **words)
{
    const int forms =
        (count == 8) && (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = words[7], .cap = PLATFORM_TEXT_TO_TERMINATOR,
                                    .other = "forms", .ci = EMBED_FALSE));
    if ((count != 7) && !forms)
    {
        {
            EngineNote engine_note;
            engine_note_begun(&engine_note);
            mmgr_line_put(&engine_note.line, "interface_sass_probe_unprinted <runner> <pattern cubin> <kernel text> "
                                             "<machine file> <folder> <record> [forms]");
            mmgr_line_ch(&engine_note.line, '\n');
            engine_note_written(&engine_note);
        }
        return 2;
    }
    s_runner = words[1];
    s_folder = words[5];
    s_pattern_size = unprinted_file_read(words[2], s_pattern, EMBED_SIZEOF(s_pattern));
    const unsigned long long kernel_text_size =
        unprinted_file_read(words[3], (unsigned char *)s_kernel_text, EMBED_SIZEOF(s_kernel_text) - 1u);
    s_kernel_text[kernel_text_size] = '\0';
    if ((s_pattern_size == 0ULL) || (kernel_text_size == 0ULL) ||
        !unprinted_kernel(s_kernel_text, s_kernel, EMBED_SIZEOF(s_kernel)))
    {
        {
            EngineNote engine_note;
            engine_note_begun(&engine_note);
            mmgr_line_put(&engine_note.line, "the pattern cubin ");
            mmgr_line_put(&engine_note.line, words[2]);
            mmgr_line_put(&engine_note.line, " or the kernel ");
            mmgr_line_put(&engine_note.line, words[3]);
            mmgr_line_put(&engine_note.line, " did not read");
            mmgr_line_ch(&engine_note.line, '\n');
            engine_note_written(&engine_note);
        }
        return 2;
    }
    if (!sass_machine_read(&s_machine, words[4]))
    {
        {
            EngineNote engine_note;
            engine_note_begun(&engine_note);
            mmgr_line_put(&engine_note.line, "the machine file ");
            mmgr_line_put(&engine_note.line, words[4]);
            mmgr_line_put(&engine_note.line, " did not read");
            mmgr_line_ch(&engine_note.line, '\n');
            engine_note_written(&engine_note);
        }
        return 2;
    }
    // the record grows over every question and goes whole to the run's writer at the end
    platform_text_begun(&s_record, UNPRINTED_RECORD_BYTES, platform_place_g_program_owner, PLATFORM_TIER_MOVABLE);
    VerbaLinea *const record = &s_record.line;
    if (forms)
    {
        unprinted_forms(record);
        return unprinted_record_filed(words[6]) ? 0 : 2;
    }
    const unsigned int questions = (unsigned int)(EMBED_SIZEOF(s_questions) / EMBED_SIZEOF(s_questions[0]));
    {
        mmgr_line_put(record,
                      "# Bits the disassembler does not print, probed on the part\n\nWritten by "
                      "`interface_sass_probe_unprinted` (`interface_sass_unprinted.sh`) whole on every run. Each row "
                      "is one value of the field written into the question's instruction and run on the part over the "
                      "case 0xb, 0x7. A value that answers as printed leaves the field without effect on that "
                      "question.\n\nEach question's lines, put in place of the kernel's `IADD3`:\n\n");
    }
    for (unsigned int number = 0u; number < questions; number += 1u)
    {
        {
            mmgr_line_decimal(record, number + 1u, 1u);
            mmgr_line_put(record, ". `");
        }
        // each line as it is, and "`; `" in place of each line end
        for (const char *walk = s_questions[number].lines; *walk != '\0';)
        {
            const embed_word run = EMBED_CALL(cellul.span_not, CatenaFinitaCfg, .src = walk,
                                              .cap = PLATFORM_TEXT_TO_TERMINATOR, .other = "\n");
            (void)mmgr_line_put_n(record, walk, run);
            walk += run;
            if (*walk == '\n')
            {
                mmgr_line_put(record, "`; `");
                walk += 1;
            }
        }
        {
            mmgr_line_put(record, "`\n");
        }
    }
    {
        mmgr_line_put(
            record,
            "\n| question | instruction | bits | the form contains | value | answer |\n|---|---|---|---|---|---|\n");
    }
    unsigned int put = 0u;
    for (unsigned int number = 0u; number < questions; number += 1u)
    {
        put += (unprinted_query(&s_questions[number], number + 1u, record) >= 0) ? 1u : 0u;
    }
    if (!unprinted_record_filed(words[6]))
    {
        return 2;
    }
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "interface sass unprinted: ");
        mmgr_line_decimal(output_line, put, 1u);
        mmgr_line_put(output_line, " of ");
        mmgr_line_decimal(output_line, questions, 1u);
        mmgr_line_put(output_line, " questions put, the record written to ");
        mmgr_line_put(output_line, words[6]);
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }
    return (put == questions) ? 0 : 1;
}

// The probe. It holds a file read and written, bits and words read and written, the binary and the text, and
// the kernel. Also a place found and written, and one question run on the part.

static unsigned char s_cubin[UNPRINTED_CUBIN_BYTES];

static char s_output[UNPRINTED_OUTPUT_BYTES];
static unsigned int s_exits[UNPRINTED_EXITS];

// `path` read whole into `bytes`, sized for `room` of them. The return is how many the call read, 0 where the read
// failed
static unsigned long long unprinted_file_read(const char *path, unsigned char *bytes, unsigned long long room)
{
    PlatformFile *const file = platform_file_open(path, "rb");
    if (file == EMBED_NULL)
    {
        return 0ULL;
    }
    const unsigned long long read = (unsigned long long)platform_file_read_items(bytes, 1u, (embed_word)room, file);
    platform_file_close(file);
    return read;
}

// `size` bytes at `bytes`, written as the file at `path` that the runner reads: a stream in a run, the disk's file with
// no run (qry_member_tool_written). The path that the runner reads goes into `read`, which has room for `room`. The
// return is 1, or 0 where the write failed
static int unprinted_file_write(const char *path, const unsigned char *bytes, unsigned long long size, char *read,
                                embed_word room)
{
    return qry_member_tool_written(path, bytes, size, read, room) != 0ULL;
}

// `bits` bits of `value` written into the encoding at `first`, the two words taken as one of 128 bits
static void unprinted_bits_write(unsigned long long *low, unsigned long long *high, unsigned int first,
                                 unsigned int bits, unsigned long long value)
{
    for (unsigned int bit = 0u; bit < bits; bit += 1u)
    {
        const unsigned int at = first + bit;
        unsigned long long *const word = (at < 64u) ? low : high;
        const unsigned long long bit_place = 1ULL << (at % 64u);
        *word = ((value >> bit) & 1ULL) ? (*word | bit_place) : (*word & ~bit_place);
    }
}

// `bits` bits of the encoding read from `first`
static unsigned long long unprinted_bits_read(unsigned long long low, unsigned long long high, unsigned int first,
                                              unsigned int bits)
{
    unsigned long long value = 0ULL;
    for (unsigned int bit = 0u; bit < bits; bit += 1u)
    {
        const unsigned int at = first + bit;
        const unsigned long long word = (at < 64u) ? low : high;
        value |= ((word >> (at % 64u)) & 1ULL) << bit;
    }
    return value;
}

// `value` written as `bits` binary digits, the highest first, into `text`
static void unprinted_binary(unsigned long long value, unsigned int bits, char *text)
{
    for (unsigned int bit = 0u; bit < bits; bit += 1u)
    {
        text[bit] = ((value >> (bits - 1u - bit)) & 1ULL) ? '1' : '0';
    }
    text[bits] = '\0';
}

// the kernel's text with its line that begins `IADD3 ` replaced by `lines`, into `text`: 1, or 0 where the kernel
// contains no such line or `text` will not fit the whole
static int unprinted_text(const char *kernel_text, const char *lines, char *text, embed_word room)
{
    const char *const line =
        EMBED_CALL(cellul.find, CatenaFinitaCfg, .src = kernel_text, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                   .other = "\nIADD3 ", .other_cap = PLATFORM_TEXT_TO_TERMINATOR, .ci = EMBED_FALSE);
    if (line == EMBED_NULL)
    {
        return 0;
    }
    const char *const after =
        EMBED_CALL(cellul.chr, CatenaFinitaCfg, .src = line + 1, .cap = PLATFORM_TEXT_TO_TERMINATOR, .byte = '\n');
    const embed_word before = (embed_word)(line - kernel_text) + 1u;
    VerbaLinea formed_line_1 = mmgr_line_over(text, room);
    mmgr_line_put_max(&formed_line_1, kernel_text, (embed_word)((int)before));
    mmgr_line_put(&formed_line_1, lines);
    mmgr_line_put(&formed_line_1, (after != EMBED_NULL) ? after : "");
    (void)mmgr_line_finish(&formed_line_1);
    return (int)formed_line_1.at < (int)room;
}

// the kernel the kernel's text opens with, `.text.<kernel>:`, into `kernel`: 1, or 0 where it opens otherwise
static int unprinted_kernel(const char *kernel_text, char *kernel, embed_word room)
{
    if (!EMBED_CALL(cellul.starts, CatenaFinitaCfg, .src = kernel_text, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                    .other = ".text.", .ci = EMBED_FALSE))
    {
        return 0;
    }
    const embed_word length = EMBED_CALL(cellul.span_not, CatenaFinitaCfg, .src = kernel_text + 6,
                                         .cap = PLATFORM_TEXT_TO_TERMINATOR, .other = ":\r\n");
    if (kernel_text[6u + length] != ':')
    {
        return 0;
    }
    VerbaLinea formed_line_7 = mmgr_line_over(kernel, room);
    mmgr_line_put_max(&formed_line_7, kernel_text + 6, (embed_word)((int)length));
    (void)mmgr_line_finish(&formed_line_7);
    return (int)formed_line_7.at < (int)room;
}

// every instruction of `code`, `count` of them, whose operation bits are `low` and `high`'s, their numbers in order
// into `found`, sized for `room`: how many there are
static unsigned int unprinted_find(const unsigned char *code, unsigned int count, unsigned long long low,
                                   unsigned long long high, unsigned int *found, unsigned int room)
{
    unsigned int matches = 0u;
    for (unsigned int number = 0u; number < count; number += 1u)
    {
        const unsigned long long one =
            EMBED_CALL(parva_extremitas.rd, EndianCfg, .src = &code[16u * number], .width = MMGR_ENDIAN_64);
        const unsigned long long other =
            EMBED_CALL(parva_extremitas.rd, EndianCfg, .src = &code[(16u * number) + 8u], .width = MMGR_ENDIAN_64);
        if ((one == low) && ((other & UNPRINTED_OPERATION_HIGH) == (high & UNPRINTED_OPERATION_HIGH)))
        {
            if (matches < room)
            {
                found[matches] = number;
            }
            matches += 1u;
        }
    }
    return matches;
}

// the encoding at place `place` of `code` with `bits` bits from `first` set to `value`, and the bits each question
// fixes beside it
static void unprinted_place_write(unsigned char *code, unsigned int place, const UnprintedFixed *fixed,
                                  unsigned int fixed_count, unsigned int first, unsigned int bits,
                                  unsigned long long value)
{
    unsigned long long low =
        EMBED_CALL(parva_extremitas.rd, EndianCfg, .src = &code[16u * place], .width = MMGR_ENDIAN_64);
    unsigned long long high =
        EMBED_CALL(parva_extremitas.rd, EndianCfg, .src = &code[(16u * place) + 8u], .width = MMGR_ENDIAN_64);
    for (unsigned int number = 0u; number < fixed_count; number += 1u)
    {
        unprinted_bits_write(&low, &high, fixed[number].first, fixed[number].bits, fixed[number].value);
    }
    unprinted_bits_write(&low, &high, first, bits, value);
    (void)EMBED_CALL(parva_extremitas.wr, EndianCfg, .dst = &code[16u * place], .val = low, .width = MMGR_ENDIAN_64);
    (void)EMBED_CALL(parva_extremitas.wr, EndianCfg, .dst = &code[(16u * place) + 8u], .val = high,
                     .width = MMGR_ENDIAN_64);
}

// the cubin of `code`, run on the part over the case. The return is 1 with the four words that it answered in
// `answered`. It is 0 where the write or the run of the cubin failed, with how it ended in `ended`
static int unprinted_run(const unsigned char *code, unsigned long long code_size, unsigned int *answered, char *ended,
                         embed_word room)
{
    CubinWrite written;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &written, .bytes = EMBED_SIZEOF(written), .val = 0);
    written.pattern = s_pattern;
    written.pattern_size = s_pattern_size;
    written.kernel = s_kernel;
    written.code = code;
    written.code_size = code_size;
    written.registers = UNPRINTED_REGISTERS;
    written.exit_count = cubin_exits_find(code, code_size, sass_exit_encoding(&s_machine), s_exits, UNPRINTED_EXITS);
    written.exits = s_exits;
    unsigned long long size = 0ULL;
    char cubin[1024];
    {
        VerbaLinea buffer_line = mmgr_line_over(cubin, EMBED_SIZEOF(cubin));
        mmgr_line_put(&buffer_line, s_folder);
        mmgr_line_put(&buffer_line, "/unprinted.cubin");
        (void)mmgr_line_finish(&buffer_line);
    }
    char read[1024];
    if (!cubin_write(&written, s_cubin, EMBED_SIZEOF(s_cubin), &size) ||
        !unprinted_file_write(cubin, s_cubin, size, read, EMBED_SIZEOF(read)))
    {
        {
            VerbaLinea buffer_line = mmgr_line_over(ended, room);
            mmgr_line_put(&buffer_line, "not written");
            (void)mmgr_line_finish(&buffer_line);
        }
        return 0;
    }
    // the gate that the carrier and the rest of the scaffolding share. A turned bit whose operation key transfers
    // control or waits would loop or stall the part, and take the display down with it. The gate blocks it from the
    // part here, and never passes it to the driver. The register count stays open (UNPRINTED_REGISTERS), because the
    // registers that the part allots are one of the things that this probe reads
    unsigned long long value_at = 0ULL;
    if (cubin_safe_image(&s_machine, s_cubin, size, written.registers, &value_at) != CUBIN_SAFE)
    {
        {
            VerbaLinea buffer_line = mmgr_line_over(ended, room);
            mmgr_line_put(&buffer_line, "blocked from the part by cubin_safe at byte ");
            mmgr_line_decimal(&buffer_line, value_at, 1u);
            (void)mmgr_line_finish(&buffer_line);
        }
        return 0;
    }
    char output[1024];
    {
        VerbaLinea buffer_line = mmgr_line_over(output, EMBED_SIZEOF(output));
        mmgr_line_put(&buffer_line, s_folder);
        mmgr_line_put(&buffer_line, "/unprinted.out");
        (void)mmgr_line_finish(&buffer_line);
    }
    // one case of eight words, none of the other seven zero, the case that every question of the probe tests over
    const char *const command[] = {s_runner,   "run",      read,       "0000000b", "00000007", "00000003",
                                   "00000005", "00000002", "00000009", "00000001", "00000004", EMBED_NULL};
    // the output joins in s_output, and goes to `output` as a file through the run once the runner ends
    const InterfaceProbe probe = {command, EMBED_NULL, UNPRINTED_LIMIT};
    InterfaceAnswer answer;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &answer, .bytes = EMBED_SIZEOF(answer), .val = 0);
    answer.output = s_output;
    answer.output_capacity = EMBED_SIZEOF(s_output);
    EngineError error;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &error, .bytes = EMBED_SIZEOF(error), .val = 0);
    if (interface_probe_run(&probe, &answer, &error) != 0L)
    {
        {
            VerbaLinea buffer_line = mmgr_line_over(ended, room);
            mmgr_line_put(&buffer_line, "the interface failed");
            (void)mmgr_line_finish(&buffer_line);
        }
        return 0;
    }
    char output_read[1024];
    (void)qry_member_tool_written(output, s_output, answer.output_bytes, output_read, EMBED_SIZEOF(output_read));
    const char *const line =
        EMBED_CALL(cellul.find, CatenaFinitaCfg, .src = s_output, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                   .other = "answered ", .other_cap = PLATFORM_TEXT_TO_TERMINATOR, .ci = EMBED_FALSE);
    if ((answer.ending != INTERFACE_ENDING_EXITED) || (answer.code != 0ULL) || (line == EMBED_NULL))
    {
        // the runner names the error the part raised on a line of its own, "error <number> <name>"
        const char *const raised =
            EMBED_CALL(cellul.find, CatenaFinitaCfg, .src = s_output, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                       .other = "error ", .other_cap = PLATFORM_TEXT_TO_TERMINATOR, .ci = EMBED_FALSE);
        const char *const name = (raised != EMBED_NULL) ? EMBED_CALL(cellul.chr, CatenaFinitaCfg, .src = raised + 6,
                                                                     .cap = PLATFORM_TEXT_TO_TERMINATOR, .byte = ' ')
                                                        : EMBED_NULL;
        {
            VerbaLinea buffer_line = mmgr_line_over(ended, room);
            mmgr_line_put(&buffer_line, interface_ending_name(answer.ending));
            mmgr_line_put(&buffer_line, ", code ");
            mmgr_line_decimal(&buffer_line, answer.code, 1u);
            mmgr_line_put(&buffer_line, (name != EMBED_NULL) ? ", " : "");
            mmgr_line_put_max(&buffer_line, (name != EMBED_NULL) ? name + 1 : "",
                              (embed_word)((name != EMBED_NULL)
                                               ? (int)EMBED_CALL(cellul.span_not, CatenaFinitaCfg, .src = name + 1,
                                                                 .cap = PLATFORM_TEXT_TO_TERMINATOR, .other = "\r\n")
                                               : 0));
            (void)mmgr_line_finish(&buffer_line);
        }
        return 0;
    }
    // the runner prints each answered word as eight hexadecimal digits, which an unsigned int stores
    const char *walk = line + 9;
    for (unsigned int word = 0u; word < UNPRINTED_COPIES; word += 1u)
    {
        const char *after = EMBED_NULL;
        answered[word] =
            (unsigned int)EMBED_CALL(cellul.to_ulong_in, TransfiguroCfg, .src = walk, .end = &after, .base = 16);
        walk = after;
    }
    return 1;
}

// The forms. They are a question probed, an operand, a form's text, lines and
// addresses, and a memory form's text and lines. Also the tally and the value, a form run and every form probed.

// how a form's unprinted run answered, value by value
typedef struct
{
    unsigned int alike;
    unsigned int queried;
    char otherwise[512];
} UnprintedTally;

// question `number`, probed at every value of its field. The call prints the answer of each value and writes it into
// `record`. The return is how many values answered as printed, or -1 where the call did not put the question
static int unprinted_query(const UnprintedQuestion *question, unsigned int number, VerbaLinea *record)
{
    // the field's bits as the record names them, none where the question turns no bit and runs its instruction as
    // the assembler wrote it
    char span[32];
    if (question->bits == 0u)
    {
        VerbaLinea buffer_line = mmgr_line_over(span, EMBED_SIZEOF(span));
        mmgr_line_put(&buffer_line, "none");
        (void)mmgr_line_finish(&buffer_line);
    }
    else
    {
        VerbaLinea buffer_line = mmgr_line_over(span, EMBED_SIZEOF(span));
        mmgr_line_decimal(&buffer_line, question->first, 1u);
        mmgr_line_put(&buffer_line, "-");
        mmgr_line_decimal(&buffer_line, (question->first + question->bits) - 1u, 1u);
        (void)mmgr_line_finish(&buffer_line);
    }
    unsigned long long low = 0ULL;
    unsigned long long high = 0ULL;
    const unsigned int count =
        unprinted_text(s_kernel_text, question->lines, s_query_text, EMBED_SIZEOF(s_query_text))
            ? sass_assemble_lines(&s_machine, s_query_text, SASS_CONTROL_SAFE, s_code, EMBED_SIZEOF(s_code))
            : 0u;
    const int alone =
        (count != 0u) && sass_assemble(&s_machine, question->turned, 0ULL, 0ULL, SASS_CONTROL_SAFE, &low, &high);
    unsigned int place = 0u;
    if (!alone || (unprinted_find(s_code, count, low, high, &place, 1u) != 1u))
    {
        {
            VerbaLinea *const output_line = platform_line_out();
            mmgr_line_put(output_line, "  ");
            mmgr_line_put(output_line, question->turned);
            mmgr_line_put(output_line,
                          ": not put, the question did not assemble or its instruction was not found once");
            mmgr_line_ch(output_line, '\n');
            platform_line_out_ended();
        }
        {
            mmgr_line_put(record, "| ");
            mmgr_line_decimal(record, number, 1u);
            mmgr_line_put(record, " | `");
            mmgr_line_put(record, question->turned);
            mmgr_line_put(record, "` | ");
            mmgr_line_put(record, span);
            mmgr_line_put(record, " | not put | | |\n");
        }
        return -1;
    }
    // the instruction read back through the machine file, which gives its text where the reader defines its field
    char read[SASS_MACHINE_TEXT];
    if (!sass_encoding_read(&s_machine, low, high, 0ULL, read, EMBED_SIZEOF(read)) ||
        (!EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = read, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                     .other = question->turned, .ci = EMBED_FALSE)))
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "  ");
        mmgr_line_put(output_line, question->turned);
        mmgr_line_put(output_line, " reads back as ");
        mmgr_line_put(output_line, read);
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }
    const unsigned long long code_size = 16ULL * count;
    char value_text[64];
    unprinted_binary(unprinted_bits_read(low, high, question->first, question->bits), question->bits, value_text);
    char fixed[64] = "";
    for (unsigned int at = 0u; at < UNPRINTED_FIXED; at += 1u)
    {
        const UnprintedFixed *const one = &question->fixed[at];
        if (one->bits != 0u)
        {
            const embed_word written =
                EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = fixed, .cap = PLATFORM_TEXT_TO_TERMINATOR);
            {
                VerbaLinea buffer_line = mmgr_line_over(&fixed[written], EMBED_SIZEOF(fixed) - written);
                mmgr_line_put(&buffer_line, ", bit ");
                mmgr_line_decimal(&buffer_line, one->first, 1u);
                mmgr_line_put(&buffer_line, " fixed at ");
                mmgr_line_decimal(&buffer_line, one->value, 1u);
                (void)mmgr_line_finish(&buffer_line);
            }
        }
    }
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "  ");
        mmgr_line_put(output_line, question->turned);
        mmgr_line_put(output_line, ", bits ");
        mmgr_line_put(output_line, span);
        mmgr_line_put(output_line, fixed);
        mmgr_line_put(output_line, ", the form contains ");
        mmgr_line_put(output_line, value_text);
        mmgr_line_put(output_line, ", as printed ");
        mmgr_line_hex(output_line, question->answer, 8u);
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }
    int printed = 0;
    const unsigned long long values = 1ULL << question->bits;
    for (unsigned long long value = 0ULL; value < values; value += 1ULL)
    {
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = s_turned, .src = s_code, .bytes = (embed_word)code_size);
        unprinted_place_write(s_turned, place, question->fixed, UNPRINTED_FIXED, question->first, question->bits,
                              value);
        unsigned int answered[UNPRINTED_COPIES] = {0u, 0u, 0u, 0u};
        char ended[96] = "";
        const int ran = unprinted_run(s_turned, code_size, answered, ended, EMBED_SIZEOF(ended));
        char digits[64];
        unprinted_binary(value, question->bits, digits);
        const int same = ran && (answered[0] == question->answer);
        printed += same;
        char reading[128];
        if (ran)
        {
            VerbaLinea buffer_line = mmgr_line_over(reading, EMBED_SIZEOF(reading));
            mmgr_line_hex(&buffer_line, answered[0], 8u);
            mmgr_line_put(&buffer_line, same ? ", as printed" : "");
            (void)mmgr_line_finish(&buffer_line);
        }
        else
        {
            VerbaLinea buffer_line = mmgr_line_over(reading, EMBED_SIZEOF(reading));
            mmgr_line_put(&buffer_line, "did not run: ");
            mmgr_line_put(&buffer_line, ended);
            (void)mmgr_line_finish(&buffer_line);
        }
        {
            VerbaLinea *const output_line = platform_line_out();
            mmgr_line_put(output_line, "    ");
            mmgr_line_put(output_line, digits);
            mmgr_line_put(output_line, " ");
            mmgr_line_put(output_line, reading);
            mmgr_line_ch(output_line, '\n');
            platform_line_out_ended();
        }
        {
            mmgr_line_put(record, "| ");
            mmgr_line_decimal(record, number, 1u);
            mmgr_line_put(record, " | `");
            mmgr_line_put(record, question->turned);
            mmgr_line_put(record, "` | ");
            mmgr_line_put(record, span);
            mmgr_line_put(record, fixed);
            mmgr_line_put(record, " | ");
            mmgr_line_put(record, value_text);
            mmgr_line_put(record, " | ");
            mmgr_line_put(record, digits);
            mmgr_line_put(record, " | ");
            mmgr_line_put(record, reading);
            mmgr_line_put(record, " |\n");
        }
    }
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "    ");
        mmgr_line_decimal_signed(output_line, printed);
        mmgr_line_put(output_line, " of ");
        mmgr_line_decimal(output_line, values, 1u);
        mmgr_line_put(output_line, " values answer as printed");
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }
    return printed;
}

// One operand of a form, filled for the forms question from the own operand `base` of its form, of `type` at `place`,
// into `operand`. The first operand is the result: R8, P0 or UR6. A register read is R0 and R6 in turn, which hold 0xb
// and 0x7. A predicate read is P1, which is true. A uniform register read is UR4, which holds the memory descriptor.
//
// The call keeps RZ, PT, URZ, a number and a constant past bank 0. A constant in bank 0 reads `c[0x0][0x0]`, which
// every run holds alike. A register keeps what follows its name, a half or a width. The return is 1, or 0 where the
// type is one that this question does not fill
static int unprinted_operand(const char *base, unsigned int type, unsigned int mark, unsigned int place,
                             unsigned int *reads, char *operand, embed_word room)
{
    static const char *const s_marks[] = {"", "-", "~", "!"};
    const char *const displayed = (mark < (EMBED_SIZEOF(s_marks) / EMBED_SIZEOF(s_marks[0]))) ? s_marks[mark] : "";
    const char *const dot =
        EMBED_CALL(cellul.chr, CatenaFinitaCfg, .src = base, .cap = PLATFORM_TEXT_TO_TERMINATOR, .byte = '.');
    const char *const after = (dot != EMBED_NULL) ? dot : "";
    switch (type)
    {
    case SASS_OPERAND_REGISTER:
        if ((place != 0u) && (EMBED_CALL(cellul.starts, CatenaFinitaCfg, .src = base,
                                         .cap = PLATFORM_TEXT_TO_TERMINATOR, .other = "RZ", .ci = EMBED_FALSE)))
        {
            VerbaLinea formed_line_1 = mmgr_line_over(operand, room);
            mmgr_line_put(&formed_line_1, displayed);
            mmgr_line_put(&formed_line_1, base);
            (void)mmgr_line_finish(&formed_line_1);
            return (int)formed_line_1.at < (int)room;
        }
        *reads += (place != 0u) ? 1u : 0u;
        VerbaLinea formed_line_2 = mmgr_line_over(operand, room);
        mmgr_line_put(&formed_line_2, displayed);
        mmgr_line_put(&formed_line_2, (place == 0u) ? "R8" : (((*reads % 2u) == 1u) ? "R0" : "R6"));
        mmgr_line_put(&formed_line_2, after);
        (void)mmgr_line_finish(&formed_line_2);
        return (int)formed_line_2.at < (int)room;
    case SASS_OPERAND_PREDICATE: {
        VerbaLinea formed_line_43 = mmgr_line_over(operand, room);
        mmgr_line_put(&formed_line_43, displayed);
        mmgr_line_put(&formed_line_43,
                      (place == 0u)
                          ? "P0"
                          : ((EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = base, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                                         .other = "PT", .ci = EMBED_FALSE))
                                 ? "PT"
                                 : "P1"));
        (void)mmgr_line_finish(&formed_line_43);
        return (int)formed_line_43.at < (int)room;
    }
    case SASS_OPERAND_UNIFORM: {
        VerbaLinea formed_line_44 = mmgr_line_over(operand, room);
        mmgr_line_put(&formed_line_44, displayed);
        mmgr_line_put(&formed_line_44,
                      (place == 0u)
                          ? "UR6"
                          : ((EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = base, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                                         .other = "URZ", .ci = EMBED_FALSE))
                                 ? "URZ"
                                 : "UR4"));
        (void)mmgr_line_finish(&formed_line_44);
        return (int)formed_line_44.at < (int)room;
    }
    case SASS_OPERAND_IMMEDIATE: {
        if (place == 0u)
        {
            return 0;
        }
        VerbaLinea formed_line_63 = mmgr_line_over(operand, room);
        mmgr_line_put(&formed_line_63, displayed);
        mmgr_line_put(&formed_line_63, base);
        (void)mmgr_line_finish(&formed_line_63);
        return (int)formed_line_63.at < (int)room;
    }
    case SASS_OPERAND_CONSTANT: {
        if (place == 0u)
        {
            return 0;
        }
        VerbaLinea formed_line_64 = mmgr_line_over(operand, room);
        mmgr_line_put(&formed_line_64, displayed);
        mmgr_line_put(&formed_line_64,
                      (EMBED_CALL(cellul.starts, CatenaFinitaCfg, .src = base, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                                  .other = "c[0x0]", .ci = EMBED_FALSE))
                          ? "c[0x0][0x0]"
                          : base);
        (void)mmgr_line_finish(&formed_line_64);
        return (int)formed_line_64.at < (int)room;
    }
    default:
        return 0;
    }
}

// `form`, written with its operands filled (unprinted_operand) into `text`. The return is 1, or 0 with the reason in
// `why` where its result is no register, predicate or uniform register. The same is true where an operand is a type
// that the question does not fill
static int unprinted_form_text(const SassForm *form, char *text, embed_word room, const char **why)
{
    const int result = (form->operands != 0u) &&
                       ((form->type[0] == SASS_OPERAND_REGISTER) || (form->type[0] == SASS_OPERAND_PREDICATE) ||
                        (form->type[0] == SASS_OPERAND_UNIFORM));
    if (!result)
    {
        *why = "its first operand is no register, predicate or uniform register to read an answer from";
        return 0;
    }
    SassInstructionParts base;
    sass_instruction_read(form->text, &base);
    VerbaLinea formed_line_3 = mmgr_line_over(text, room);
    mmgr_line_put(&formed_line_3, form->operation);
    (void)mmgr_line_finish(&formed_line_3);
    embed_word at = (embed_word)(int)formed_line_3.at;
    unsigned int reads = 0u;
    for (unsigned int place = 0u; place < form->operands; place += 1u)
    {
        char operand[SASS_MACHINE_TOKEN + 8u];
        if (!unprinted_operand(base.operand[place], form->type[place], form->mark[place], place, &reads, operand,
                               EMBED_SIZEOF(operand)))
        {
            *why = "an operand is an address, a label or a type the question does not fill";
            return 0;
        }
        VerbaLinea formed_line_4 = mmgr_line_over(text + at, (at < room) ? (room - at) : 0u);
        mmgr_line_put(&formed_line_4, (place == 0u) ? " " : ", ");
        mmgr_line_put(&formed_line_4, operand);
        (void)mmgr_line_finish(&formed_line_4);
        at += (embed_word)(int)formed_line_4.at;
    }
    return at < room;
}

// The lines of the forms question: UNPRINTED_COPIES copies of `instruction`, each after the code sets P1 and P2 again.
// Each copy moves its result into R8, where the result is a predicate or a uniform register. The code moves the R8 of
// the first copy into R7, which the kernel stores as the first word. Each copy past it stores its R8 as a word of its
// own
static int unprinted_form_lines(const char *instruction, unsigned int result, char *lines, embed_word room)
{
    VerbaLinea formed_line_5 = mmgr_line_over(lines, room);
    mmgr_line_put(&formed_line_5, "IMAD.MOV.U32 R6, RZ, RZ, R7\n");
    (void)mmgr_line_finish(&formed_line_5);
    embed_word at = (embed_word)(int)formed_line_5.at;
    for (unsigned int copy = 0u; (copy < UNPRINTED_COPIES) && (at < room); copy += 1u)
    {
        const char *const moved = (result == SASS_OPERAND_PREDICATE) ? "SEL R8, R0, RZ, P0\n"
                                  : (result == SASS_OPERAND_UNIFORM) ? "MOV R8, UR6\n"
                                                                     : "";
        char field_text[64];
        if (copy == 0u)
        {
            VerbaLinea buffer_line = mmgr_line_over(field_text, EMBED_SIZEOF(field_text));
            mmgr_line_put(&buffer_line, "IMAD.MOV.U32 R7, RZ, RZ, R8");
            (void)mmgr_line_finish(&buffer_line);
        }
        else
        {
            VerbaLinea buffer_line = mmgr_line_over(field_text, EMBED_SIZEOF(field_text));
            mmgr_line_put(&buffer_line, "STG.E term[UR4][R4.64+0x");
            mmgr_line_hex(&buffer_line, 4u * copy, 1u);
            mmgr_line_put(&buffer_line, "], R8");
            (void)mmgr_line_finish(&buffer_line);
        }
        VerbaLinea formed_line_6 = mmgr_line_over(lines + at, room - at);
        mmgr_line_put(&formed_line_6, UNPRINTED_PREDICATES);
        mmgr_line_put(&formed_line_6, instruction);
        mmgr_line_put(&formed_line_6, "\n");
        mmgr_line_put(&formed_line_6, moved);
        mmgr_line_put(&formed_line_6, field_text);
        mmgr_line_put(&formed_line_6, (copy + 1u < UNPRINTED_COPIES) ? "\n" : "");
        (void)mmgr_line_finish(&formed_line_6);
        at += (embed_word)(int)formed_line_6.at;
    }
    return at < room;
}

// 1 where `form` takes an address
static int unprinted_form_addresses(const SassForm *form)
{
    int addresses = 0;
    for (unsigned int place = 0u; place < form->operands; place += 1u)
    {
        addresses = addresses || (form->type[place] == SASS_OPERAND_ADDRESS);
    }
    return addresses;
}

// `form`, which takes an address, written for the memory question into `text`:
//
// - a predicate P0, or PT where it holds PT
// - a register before the address R10, the one that an atomic writes the word that it found into
// - the address, the third word of the answer, R4 with 0x8 added, 64 bits wide where the own address of the form is
// - a register after it, R0 and R6 in turn, which hold 0xb and 0x7
//
// The return is 1, or 0 with the reason in `why` where an operand is a type that the question does not fill
static int unprinted_memory_text(const SassForm *form, char *text, embed_word room, const char **why)
{
    SassInstructionParts base;
    sass_instruction_read(form->text, &base);
    VerbaLinea formed_line_7 = mmgr_line_over(text, room);
    mmgr_line_put(&formed_line_7, form->operation);
    (void)mmgr_line_finish(&formed_line_7);
    embed_word at = (embed_word)(int)formed_line_7.at;
    int after = 0;
    unsigned int reads = 0u;
    for (unsigned int place = 0u; place < form->operands; place += 1u)
    {
        char operand[SASS_MACHINE_TOKEN + 8u];
        switch (form->type[place])
        {
        case SASS_OPERAND_PREDICATE: {
            VerbaLinea formed_line_45 = mmgr_line_over(operand, EMBED_SIZEOF(operand));
            mmgr_line_put(&formed_line_45,
                          (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = base.operand[place],
                                      .cap = PLATFORM_TEXT_TO_TERMINATOR, .other = "PT", .ci = EMBED_FALSE))
                              ? "PT"
                              : "P0");
            (void)mmgr_line_finish(&formed_line_45);
            (void)formed_line_45.at;
        }
        break;
        case SASS_OPERAND_ADDRESS: {
            VerbaLinea formed_line_46 = mmgr_line_over(operand, EMBED_SIZEOF(operand));
            mmgr_line_put(&formed_line_46, "[R4");
            mmgr_line_put(&formed_line_46,
                          (EMBED_CALL(cellul.find, CatenaFinitaCfg, .src = base.operand[place],
                                      .cap = PLATFORM_TEXT_TO_TERMINATOR, .other = ".64",
                                      .other_cap = PLATFORM_TEXT_TO_TERMINATOR, .ci = EMBED_FALSE) != EMBED_NULL)
                              ? ".64"
                              : "");
            mmgr_line_put(&formed_line_46, "+0x8]");
            (void)mmgr_line_finish(&formed_line_46);
            (void)formed_line_46.at;
        }
            after = 1;
            break;
        case SASS_OPERAND_REGISTER:
            reads += after ? 1u : 0u;
            {
                VerbaLinea buffer_line = mmgr_line_over(operand, EMBED_SIZEOF(operand));
                mmgr_line_put(&buffer_line, !after ? "R10" : (((reads % 2u) == 1u) ? "R0" : "R6"));
                (void)mmgr_line_finish(&buffer_line);
            }
            break;
        default:
            *why = "an operand beside its address is a type the memory question does not fill";
            return 0;
        }
        VerbaLinea formed_line_8 = mmgr_line_over(text + at, (at < room) ? (room - at) : 0u);
        mmgr_line_put(&formed_line_8, (place == 0u) ? " " : ", ");
        mmgr_line_put(&formed_line_8, operand);
        (void)mmgr_line_finish(&formed_line_8);
        at += (embed_word)(int)formed_line_8.at;
    }
    return at < room;
}

// The lines of the memory question: `instruction` once, and the word that it found, stored as the second word of the
// answer. Then the third word of the answer, which the instruction wrote, loaded into R7, which the kernel stores as
// the first word
static int unprinted_memory_lines(const char *instruction, char *lines, embed_word room)
{
    VerbaLinea formed_line = mmgr_line_over(lines, room);
    mmgr_line_put(&formed_line, "IMAD.MOV.U32 R6, RZ, RZ, R7\n" UNPRINTED_PREDICATES);
    mmgr_line_put(&formed_line, instruction);
    mmgr_line_put(&formed_line, "\nSTG.E term[UR4][R4.64+0x4], R10\nLDG.E.CONSTANT R7, term[UR4][R4.64+0x8]");
    (void)mmgr_line_finish(&formed_line);
    return (int)formed_line.at < (int)room;
}

// `value` written as `bits` binary digits, and what it answered, added to the list of the tally. That list holds the
// values that answer otherwise than the own bits of the form
static void unprinted_tally_otherwise(UnprintedTally *tally, unsigned long long value, unsigned int bits,
                                      const char *reading)
{
    char digits[64];
    unprinted_binary(value, (bits < 63u) ? bits : 63u, digits);
    const embed_word at =
        EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = tally->otherwise, .cap = PLATFORM_TEXT_TO_TERMINATOR);
    {
        VerbaLinea buffer_line = mmgr_line_over(&tally->otherwise[at], EMBED_SIZEOF(tally->otherwise) - at);
        mmgr_line_put(&buffer_line, (at == 0u) ? "" : "; ");
        mmgr_line_put(&buffer_line, digits);
        mmgr_line_put(&buffer_line, " ");
        mmgr_line_put(&buffer_line, reading);
        (void)mmgr_line_finish(&buffer_line);
    }
}

// The values probed in one run: every one where the run is UNPRINTED_FIELD_MAX bits or fewer. Else they are the own
// value of the form with each bit turned in turn. The return is value `index` of them, or the count where `index` is
// past them
static unsigned long long unprinted_value(unsigned int bits, unsigned long long own, unsigned long long index,
                                          unsigned long long *count)
{
    *count = (bits <= UNPRINTED_FIELD_MAX) ? (1ULL << bits) : (unsigned long long)bits;
    return (bits <= UNPRINTED_FIELD_MAX) ? index : (own ^ (1ULL << index));
}

// One unprinted run of a form, probed at its values, `copies` at a run, against `own`, what the own bits of the form
// answered. With several copies, each answers one word, and the call compares it against `own[0]`. With one copy, all
// four words are its own, and the call compares them against the four of `own`. A run that did not run probes each of
// its values again alone, with the other copies at the own bits of the form
static void unprinted_form_run(const unsigned int *places, unsigned int copies, unsigned long long code_size,
                               const SassRun *run, unsigned long long field_value, const unsigned int *own,
                               UnprintedTally *tally)
{
    const unsigned int bits = (run->last - run->first) + 1u;
    unsigned long long count = 0ULL;
    unprinted_value(bits, field_value, 0ULL, &count);
    for (unsigned long long start = 0ULL; start < count; start += copies)
    {
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = s_turned, .src = s_code, .bytes = (embed_word)code_size);
        for (unsigned int copy = 0u; (copy < copies) && ((start + copy) < count); copy += 1u)
        {
            unprinted_place_write(s_turned, places[copy], EMBED_NULL, 0u, run->first, bits,
                                  unprinted_value(bits, field_value, start + copy, &count));
        }
        unsigned int answered[UNPRINTED_COPIES] = {0u, 0u, 0u, 0u};
        char ended[96] = "";
        const int ran = unprinted_run(s_turned, code_size, answered, ended, EMBED_SIZEOF(ended));
        for (unsigned int copy = 0u; (copy < copies) && ((start + copy) < count); copy += 1u)
        {
            const unsigned long long value = unprinted_value(bits, field_value, start + copy, &count);
            unsigned int word = answered[copy];
            int alone = ran;
            if (!ran && (copies > 1u))
            {
                EMBED_CALL(memor.cpy, MemoriaCfg, .dst = s_turned, .src = s_code, .bytes = (embed_word)code_size);
                unprinted_place_write(s_turned, places[0], EMBED_NULL, 0u, run->first, bits, value);
                alone = unprinted_run(s_turned, code_size, answered, ended, EMBED_SIZEOF(ended));
                word = answered[0];
            }
            tally->queried += 1u;
            char reading[128];
            if (!alone)
            {
                VerbaLinea buffer_line = mmgr_line_over(reading, EMBED_SIZEOF(reading));
                mmgr_line_put(&buffer_line, "did not run: ");
                mmgr_line_put(&buffer_line, ended);
                (void)mmgr_line_finish(&buffer_line);
            }
            else if (copies > 1u)
            {
                VerbaLinea buffer_line = mmgr_line_over(reading, EMBED_SIZEOF(reading));
                mmgr_line_hex(&buffer_line, word, 8u);
                (void)mmgr_line_finish(&buffer_line);
            }
            else
            {
                VerbaLinea buffer_line = mmgr_line_over(reading, EMBED_SIZEOF(reading));
                mmgr_line_hex(&buffer_line, answered[0], 8u);
                mmgr_line_put(&buffer_line, " ");
                mmgr_line_hex(&buffer_line, answered[1], 8u);
                mmgr_line_put(&buffer_line, " ");
                mmgr_line_hex(&buffer_line, answered[2], 8u);
                mmgr_line_put(&buffer_line, " ");
                mmgr_line_hex(&buffer_line, answered[3], 8u);
                (void)mmgr_line_finish(&buffer_line);
            }
            const int alike = (copies > 1u) ? (word == own[0])
                                            : ((answered[0] == own[0]) && (answered[1] == own[1]) &&
                                               (answered[2] == own[2]) && (answered[3] == own[3]));
            if (alone && alike)
            {
                tally->alike += 1u;
                continue;
            }
            unprinted_tally_otherwise(tally, value, bits, reading);
        }
    }
}

// Every form that the machine file holds with an operand that it does not print. The call writes each with its
// operands filled (unprinted_form_text), UNPRINTED_COPIES copies to a cubin. It probes each unprinted run at its values
// against what the own bits of the form answer. There is a row of `record` for each run probed, and for each form not
// probed
static void unprinted_forms(VerbaLinea *record)
{
    {
        mmgr_line_put(
            record,
            "# Every form's unprinted operands, probed on the part\n\nWritten by `interface_sass_probe_unprinted` "
            "(`interface_sass_unprinted.sh --forms`) whole on every run. Each form containing a run of an operand it "
            "does not print is written with its operands filled: its result R8, P0 or UR6, registers it reads R0 and "
            "R6 (0xb and 0x7), predicates it reads P1 (true), uniform registers UR4, a constant in bank 0 c[0x0][0x0], "
            "four copies to a run, each answering one word. A form that takes an address is written once a run with "
            "its address the answer's third word, R4 with 0x8 added, a register before the address R10 and one after "
            "it R0 and R6, and answers four words: the third word loaded back, the word it found, the third word, and "
            "0. Every cubin declares ");
        mmgr_line_decimal(record, UNPRINTED_REGISTERS, 1u);
        mmgr_line_put(record, " registers a thread. Each run is probed at every value where it is ");
        mmgr_line_decimal(record, UNPRINTED_FIELD_MAX, 1u);
        mmgr_line_put(record,
                      " bits or fewer, else at the form's own value with each bit turned, against what the form's own "
                      "bits answer. A run every value of which answers alike is one the part does not read on that "
                      "question.\n\n| form | probed as | bits | the form contains | its own bits answer | values alike "
                      "| values otherwise |\n|---|---|---|---|---|---|---|\n");
    }
    unsigned int forms = 0u;
    unsigned int queried = 0u;
    unsigned int unread = 0u;
    for (unsigned int number = 0u; number < s_machine.forms; number += 1u)
    {
        const SassForm *const form = &s_machine.form[number];
        int matches = 0;
        for (unsigned int at = 0u; at < form->runs; at += 1u)
        {
            matches = matches || (form->run[at].operand >= form->operands);
        }
        if (!matches)
        {
            continue;
        }
        forms += 1u;
        char instruction[SASS_MACHINE_TEXT];
        static char s_lines[4096];
        const char *why = "";
        unsigned long long low = 0ULL;
        unsigned long long high = 0ULL;
        unsigned int places[UNPRINTED_COPIES] = {0u, 0u, 0u, 0u};
        // the call probes a form that takes an address once for each run, through the word that it writes. It probes
        // every other form through the copies of its result
        const int memory = unprinted_form_addresses(form);
        const unsigned int copies = memory ? 1u : UNPRINTED_COPIES;
        const int written = memory ? unprinted_memory_text(form, instruction, EMBED_SIZEOF(instruction), &why)
                                   : unprinted_form_text(form, instruction, EMBED_SIZEOF(instruction), &why);
        const int lined =
            written && (memory ? unprinted_memory_lines(instruction, s_lines, EMBED_SIZEOF(s_lines))
                               : unprinted_form_lines(instruction, form->type[0], s_lines, EMBED_SIZEOF(s_lines)));
        const unsigned int count =
            (lined && unprinted_text(s_kernel_text, s_lines, s_query_text, EMBED_SIZEOF(s_query_text)))
                ? sass_assemble_lines(&s_machine, s_query_text, SASS_CONTROL_SAFE, s_code, EMBED_SIZEOF(s_code))
                : 0u;
        const int alone =
            (count != 0u) && sass_assemble(&s_machine, instruction, 0ULL, 0ULL, SASS_CONTROL_SAFE, &low, &high);
        const int found = alone && (unprinted_find(s_code, count, low, high, places, UNPRINTED_COPIES) == copies);
        why = (!written) ? why : (!found ? "the question did not assemble, or its copies were not found" : why);
        unsigned int own[UNPRINTED_COPIES] = {0u, 0u, 0u, 0u};
        char ended[96] = "";
        const int ran = found && unprinted_run(s_code, 16ULL * count, own, ended, EMBED_SIZEOF(ended));
        const int steady = ran && (memory || ((own[1] == own[0]) && (own[2] == own[0]) && (own[3] == own[0])));
        if (found && !ran)
        {
            why = "its own bits did not run";
        }
        if (ran && !steady)
        {
            why = "its copies answered unlike one another at its own bits";
        }
        if (!steady)
        {
            {
                VerbaLinea *const output_line = platform_line_out();
                mmgr_line_put(output_line, "  ");
                mmgr_line_put(output_line, form->text);
                mmgr_line_put(output_line, ": not probed, ");
                mmgr_line_put(output_line, why);
                mmgr_line_put(output_line, (found && !ran) ? ": " : "");
                mmgr_line_put(output_line, (found && !ran) ? ended : "");
                mmgr_line_ch(output_line, '\n');
                platform_line_out_ended();
            }
            {
                mmgr_line_put(record, "| `");
                mmgr_line_put(record, form->text);
                mmgr_line_put(record, "` | ");
                mmgr_line_put(record, written ? instruction : "");
                mmgr_line_put(record, " | | | not probed: ");
                mmgr_line_put(record, why);
                mmgr_line_put(record, " | | |\n");
            }
            continue;
        }
        queried += 1u;
        for (unsigned int at = 0u; at < form->runs; at += 1u)
        {
            const SassRun *const run = &form->run[at];
            if (run->operand < form->operands)
            {
                continue;
            }
            const unsigned int bits = (run->last - run->first) + 1u;
            const unsigned long long field_value = unprinted_bits_read(low, high, run->first, bits);
            UnprintedTally tally;
            EMBED_CALL(memor.set, MemoriaCfg, .dst = &tally, .bytes = EMBED_SIZEOF(tally), .val = 0);
            unprinted_form_run(places, copies, 16ULL * count, run, field_value, own, &tally);
            unread += (tally.alike == tally.queried) ? 1u : 0u;
            char digits[64];
            unprinted_binary(field_value, (bits < 63u) ? bits : 63u, digits);
            {
                VerbaLinea *const output_line = platform_line_out();
                mmgr_line_put(output_line, "  ");
                mmgr_line_put(output_line, instruction);
                mmgr_line_put(output_line, ", bits ");
                mmgr_line_decimal(output_line, run->first, 1u);
                mmgr_line_put(output_line, "-");
                mmgr_line_decimal(output_line, run->last, 1u);
                mmgr_line_put(output_line, ", ");
                mmgr_line_decimal(output_line, tally.alike, 1u);
                mmgr_line_put(output_line, " of ");
                mmgr_line_decimal(output_line, tally.queried, 1u);
                mmgr_line_put(output_line, " values alike");
                mmgr_line_put(output_line, (tally.otherwise[0] != '\0') ? ": " : "");
                mmgr_line_put(output_line, tally.otherwise);
                mmgr_line_ch(output_line, '\n');
                platform_line_out_ended();
            }
            {
                mmgr_line_put(record, "| `");
                mmgr_line_put(record, form->text);
                mmgr_line_put(record, "` | `");
                mmgr_line_put(record, instruction);
                mmgr_line_put(record, "` | ");
                mmgr_line_decimal(record, run->first, 1u);
                mmgr_line_put(record, "-");
                mmgr_line_decimal(record, run->last, 1u);
                mmgr_line_put(record, " | ");
                mmgr_line_put(record, digits);
                mmgr_line_put(record, " | ");
                mmgr_line_hex(record, own[0], 8u);
                mmgr_line_put(record, " | ");
                mmgr_line_decimal(record, tally.alike, 1u);
                mmgr_line_put(record, " of ");
                mmgr_line_decimal(record, tally.queried, 1u);
                mmgr_line_put(record, " | ");
                mmgr_line_put(record, tally.otherwise);
                mmgr_line_put(record, " |\n");
            }
        }
    }
    {
        mmgr_line_put(record, "\n");
        mmgr_line_decimal(record, forms, 1u);
        mmgr_line_put(record, " forms contain an unprinted run, ");
        mmgr_line_decimal(record, queried, 1u);
        mmgr_line_put(record, " probed, ");
        mmgr_line_decimal(record, unread, 1u);
        mmgr_line_put(record, " runs answering alike at every value probed.\n");
    }
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "interface sass unprinted: ");
        mmgr_line_decimal(output_line, forms, 1u);
        mmgr_line_put(output_line, " forms contain an unprinted run, ");
        mmgr_line_decimal(output_line, queried, 1u);
        mmgr_line_put(output_line, " probed, ");
        mmgr_line_decimal(output_line, unread, 1u);
        mmgr_line_put(output_line, " runs answering alike");
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }
}
