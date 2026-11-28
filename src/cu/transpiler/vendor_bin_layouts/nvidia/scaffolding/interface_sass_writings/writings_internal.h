// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// writings_internal.h: what the modules of the writings probe share. That is its includes, the bounds of a container,
// and its code and text. Then the registers that the probe writes the cases in, the texts of the anchors and precepts,
// and the machine, pattern, container and kernel stored. Last are the functions that one module reads from another
#ifndef WRITINGS_INTERNAL_H
#define WRITINGS_INTERNAL_H

#include "../../../../../engine/rmc/word_web.h"
#include "../../../../../../../includes/platform/platform.h"
#include "../../../../../../../includes/file_defs/kdm/kdm.h"
#include "../../../../../../../includes/file_defs/qry/writer/qry_member.h"
#include "../../../../lstar/protocol/counterexample/ladder.h"
#include "../../cubin_safe.h"
#include "../../cubin_write.h"
#include "../../sass_assemble.h"
#include "../../sass_machine.h"

#include <stdio.h>
#include <stdlib.h>

// the max bytes a cubin, its code and a text take, the max exits a code contains, and the registers every cubin
// declares a thread
#define WRITINGS_CUBIN_BYTES 262144u

#define WRITINGS_CODE_BYTES 65536u

#define WRITINGS_TEXT_BYTES 65536u

#define WRITINGS_EXITS 256u

#define WRITINGS_REGISTERS 255u

// the registers that the two words of the case move onto, each with a zero beside it for a form that reads a pair.
// Then the register that the result of the form moves to, which the kernel then stores as the answer
#define WRITINGS_LEFT "R10"

#define WRITINGS_RIGHT "R12"

#define WRITINGS_RESULT "R8"

// the max cases put at once, one thread each, and the max relations that the program reads a form against. Then the
// longest line read back
#define WRITINGS_CASES 256u

#define WRITINGS_RELATIONS 64u

#define WRITINGS_LINE 4096u

// the lines that a form runs between. The words of the case, which the kernel leaves in R0 and R7, move onto the
// sources. The register of the result goes to zero, and every predicate that the form can read goes to false. After
// the form, its result moves to R7, which the own store of the kernel writes as the first word of the answer
#define WRITINGS_HEAD                                                                                                  \
    "IMAD.MOV.U32 R10, RZ, RZ, R0\nMOV R11, RZ\nIMAD.MOV.U32 R12, RZ, RZ, R7\nMOV R13, RZ\nMOV R8, RZ\nMOV R9, RZ\n"   \
    "ISETP.NE.AND P0, PT, RZ, RZ, PT\nISETP.NE.AND P1, PT, RZ, RZ, PT\nISETP.NE.AND P2, PT, RZ, RZ, PT\n"              \
    "ISETP.NE.AND P3, PT, RZ, RZ, PT\nISETP.NE.AND P4, PT, RZ, RZ, PT\nISETP.NE.AND P5, PT, RZ, RZ, PT\n"              \
    "ISETP.NE.AND P6, PT, RZ, RZ, PT\n"
#define WRITINGS_TAIL "\nIMAD.MOV.U32 R7, RZ, RZ, R8"

#define LADDER_TEXT(name_, text_, words_, measured_) text_,

static const char *const s_anchor_text[] = {LADDER_ANCHORS(LADDER_TEXT)};

#undef LADDER_TEXT

#define PRECEPT_TEXT(name_, text_, arity_) text_,

static const char *const s_precept_text[] = {PRECEPTS(PRECEPT_TEXT)};

#undef PRECEPT_TEXT

// what the program reads a form against: a relation of the ladder, which ladder_answer answers, or a precept of the
// alphabet, which precept_applied answers
typedef struct
{
    const char *name;
    int precept;
    unsigned int which;
} WritingsRelation;

// the forms a search wrote, the answers the part gave them, and which relations each form satisfies
#define WRITINGS_FORMS_MAX 16384u

// the register that each node of a chain writes its word to, with WRITINGS_RESULT for the root. Then the register that
// holds a word of ones, for a chain that reads one
#define WRITINGS_NODE_FIRST 16u

#define WRITINGS_ONES "R24"

#define WRITINGS_CHAIN_HEAD "IMAD.MOV.U32 R24, RZ, RZ, 4294967295\n"

// the max nodes that the program writes a chain with, and the max chains of a .kdm that it writes
#define WRITINGS_CHAIN_NODES 8u

#define WRITINGS_CHAINS_MAX 8192u

extern SassMachine s_machine;
extern unsigned char s_pattern[WRITINGS_CUBIN_BYTES];
extern unsigned char s_code[WRITINGS_CODE_BYTES];
extern char s_kernel_text[WRITINGS_TEXT_BYTES];
extern char s_query_text[WRITINGS_TEXT_BYTES];
extern char s_kernel[128];
extern unsigned long long s_pattern_size;
extern unsigned int s_case[WRITINGS_CASES][2];
extern unsigned int s_cases;
extern WritingsRelation s_relation[WRITINGS_RELATIONS];
extern unsigned int s_relations;
extern char s_forms[WRITINGS_FORMS_MAX][256];
extern unsigned int s_form_count;
extern unsigned char s_ran[WRITINGS_FORMS_MAX];
extern unsigned char s_relation_agreed[WRITINGS_FORMS_MAX][WRITINGS_RELATIONS];

unsigned long long writings_file_read(const char *path, unsigned char *bytes, unsigned long long room);
void writings_relations(void);
unsigned int writings_expected(const WritingsRelation *relation, const unsigned int *word);
void writings_cases(void);
int writings_kernel(const char *kernel_text, char *kernel, size_t room);
int writings_splice(const char *kernel_text, const char *lines, char *text, size_t room);
int writings_form_fits(const SassForm *form);
unsigned int writings_table(const SassForm *form);
unsigned int writings_sources(const SassForm *form);
unsigned int writings_digit(unsigned int assignment, unsigned int source);
unsigned int writings_in_order(unsigned int sources);
int writings_instruction(const SassForm *form, unsigned int table, unsigned int value, unsigned int assignment,
                         char *out, size_t room);
int writings_cubin(unsigned int count, const char *path);
int writings_write(const char *pattern, const char *kernel_text, const char *machine, const char *folder);
void writings_answers_read(PlatformFile *answers, unsigned int count, unsigned int (*answered)[WRITINGS_CASES],
                           unsigned char *ran_one, unsigned int *ran, unsigned int *refused);
int writings_load(const char *folder);
int writings_read(const char *folder, const char *record);
int writings_chains_write(const char *pattern, const char *kernel_text, const char *machine, const char *folder,
                          const char *kdm, const char *into);
int writings_chains_read(const char *folder, const char *record);
int writings_descent_read(const char *record, unsigned int pairs, char **folders);
int writings_krs_read(const char *folder, const char *ruleset, const char *record);

#endif
