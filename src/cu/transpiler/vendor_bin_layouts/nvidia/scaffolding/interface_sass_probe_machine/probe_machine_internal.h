// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// probe_machine_internal.h: what the modules of the probe's machine share. They are its includes, the encodings and
// texts stored, and the bounds of the carriers. Also the functions one module reads from another
// (interface_sass_probe.h).
#ifndef PROBE_MACHINE_INTERNAL_H
#define PROBE_MACHINE_INTERNAL_H

#include "../interface_sass_probe.h"

#include "../../sass_assemble.h"
#include "../../sass_machine.h"

// the carriers that the sweep runs from, at max. Each is a form that the part ran, whose operands have a shape unlike
// those before it. The reason is that an operation that reads an address decodes as nothing from a carrier whose
// operand bits had two registers. More carriers reach more operations, and cost a batch of decodes each
#define SASS_CARRIERS 8u

extern unsigned long long s_low[SASS_ENCODINGS];
extern unsigned long long s_high[SASS_ENCODINGS];
extern char s_texts[SASS_ENCODINGS][SASS_TEXT];

unsigned int sass_operand_changed(const SassInstructionParts *base, const char *text);
unsigned int sass_operand_twin(const SassInstructionParts *base, const char *text, unsigned int operand);
void sass_form_turned(const SassForm *form);
int sass_form_unprinted(SassForm *form, const SassInstructionParts *base, const char *architecture, const char *folder,
                        unsigned int number);

#endif
