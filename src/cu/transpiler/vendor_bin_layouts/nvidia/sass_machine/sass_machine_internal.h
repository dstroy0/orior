// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// sass_machine_internal.h: what the modules of the machine file's reader and writer share. They are its includes, the
// line ending, and the names of the operand types and marks. Also the functions one module reads from another
// (sass_machine.h).
#ifndef SASS_MACHINE_INTERNAL_H
#define SASS_MACHINE_INTERNAL_H

#include "../sass_machine.h"

#include "../../../../../../includes/file_defs/ksc/ksc.h"
#include "../../../../../../includes/file_defs/qry/writer/qry_member.h"

// the end of a line of a machine file, as the system writes that of a text file. The code passes the file to the
// writer of the run as bytes, which it writes as they are
#if defined(_WIN32)

#define SASS_LINE_END "\r\n"

#else

#define SASS_LINE_END "\n"

#endif

// a type as a machine file writes it, by its place in SassOperandType, and a mark by its place in SassOperandMark
static const char *const s_type_names[] = {"unknown", "register", "predicate", "immediate", "constant",
                                           "address", "label",    "uniform",   "system"};

static const char *const s_mark_names[] = {"", "-", "~", "!"};

#define SASS_TYPE_COUNT (EMBED_SIZEOF(s_type_names) / EMBED_SIZEOF(s_type_names[0]))

#define SASS_MARK_COUNT (EMBED_SIZEOF(s_mark_names) / EMBED_SIZEOF(s_mark_names[0]))

// 1 where `character` is between one token of an instruction and the next. A listing arranges its instructions with
// spaces, and a ruleset with tabs, and the two say the same thing. sass.krs writes `"\tIADD3 \t{to}, {left}, ..."`, and
// nvdisasm prints `"        IADD3 R8, R0, R1, RZ ;"`. This reader takes both
#define SASS_SPACES " \t"

int sass_form_same(const SassForm *form, const SassInstructionParts *parts);

// The row of the .ksc whose question is `question` and whose answer is `answered`, kept in `machine` where it is a late
// row: `late <operation> <reads>`. An answer that is not 0 puts the operation in machine->late. The result is 1 where
// the row is a late row, and 0 where it is another
int sass_late_answer_read(SassMachine *machine, const char *question, unsigned int answered);

#endif
