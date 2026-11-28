// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// unprinted_internal.h: what the modules of the unprinted probe share. They are its includes, and the bounds of a
// container, its code, text and output. Also the fixed operands and the questions, and the machine, runner, folder,
// kernel, pattern and container stored. Last, the functions one module reads from another.
#ifndef UNPRINTED_INTERNAL_H
#define UNPRINTED_INTERNAL_H

#include "../../cubin_write.h"
#include "../../../../../../../includes/platform/platform.h"
#include "../../cubin_safe.h"
#include "../../sass_assemble.h"
#include "../../../../lstar/interface/interface.h"
#include "../../sass_machine.h"

#include <stdio.h>
#include <stdlib.h>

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

extern SassMachine s_machine;
extern const char *s_runner;
extern const char *s_folder;
extern char s_kernel[128];
extern unsigned long long s_pattern_size;
extern unsigned char s_pattern[UNPRINTED_CUBIN_BYTES];
extern unsigned char s_code[UNPRINTED_CODE_BYTES];
extern unsigned char s_turned[UNPRINTED_CODE_BYTES];
extern char s_kernel_text[UNPRINTED_TEXT_BYTES];
extern char s_query_text[UNPRINTED_TEXT_BYTES];

unsigned long long unprinted_file_read(const char *path, unsigned char *bytes, unsigned long long room);
unsigned long long unprinted_bits_read(unsigned long long low, unsigned long long high, unsigned int first,
                                       unsigned int bits);
void unprinted_binary(unsigned long long value, unsigned int bits, char *text);
int unprinted_text(const char *kernel_text, const char *lines, char *text, size_t room);
int unprinted_kernel(const char *kernel_text, char *kernel, size_t room);
unsigned int unprinted_find(const unsigned char *code, unsigned int count, unsigned long long low,
                            unsigned long long high, unsigned int *found, unsigned int room);
void unprinted_place_write(unsigned char *code, unsigned int place, const UnprintedFixed *fixed,
                           unsigned int fixed_count, unsigned int first, unsigned int bits, unsigned long long value);
int unprinted_run(const unsigned char *code, unsigned long long code_size, unsigned int *answered, char *ended,
                  size_t room);
int unprinted_query(const UnprintedQuestion *question, unsigned int number, PlatformFile *record);
void unprinted_forms(PlatformFile *record);

#endif
