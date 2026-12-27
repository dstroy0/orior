// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
#ifndef PRECEPT_VALUE_H
#define PRECEPT_VALUE_H

// A tree over the alphabet, applied to words. This is a tree that tells what a target must answer.
//
// Nothing here knows a language. A word of the web is a tree of precepts (word_web.h). A precept is a gate, a wire or a
// shift that means the same everywhere. A walk of the tree over a case of operands gives the word that the target must
// make, if it supports that word at all. The program then queries the target and compares the two: where they agree,
// the target has a word for that tree. Where they differ, it has none, and no person states the answer.
//
// This is the half of the derivation that needs no target. A form carries the name of an operation and the type of each
// operand, and states nothing about what the operation means. Thus a name cannot match a word, but a run can. Where an
// operand of a form is a truth table of eight bits, sweep its 256 values. Keep the one that answers as the tree does.
// That finds the word of the target for that tree, with nobody who names the value.

#include "../../../../includes/compute/transpiler/transpiler_precept_value/transpiler_precept_value_calls.h"
#include "precepts.h"

#endif
