// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// forms_chosen.h: the forms of the working set that a pass asks. The working set is the `names` forms at `named`. Each
// call adds the forms of its kind to `forms`, which has room for KHW_FORMS, after its `count`, and returns the count
// with them. No call here keeps state (forms_chosen.c)
#ifndef CU_TRANSPILER_LSTAR_PROTOCOL_KHW_LEARN_FORMS_CHOSEN_H
#define CU_TRANSPILER_LSTAR_PROTOCOL_KHW_LEARN_FORMS_CHOSEN_H
#include "khw_learn_internal.h"

// the forms in `phase`, from the first place of `forms`
unsigned int khw_forms_in_phase(KhwAnswered *named, unsigned int names, unsigned int phase, KhwAnswered **forms);
// the void comparison forms
unsigned int khw_comparisons_void(KhwAnswered *named, unsigned int names, KhwAnswered **forms, unsigned int count);
// the turned forms with no run that the turns read
unsigned int khw_forms_runless(KhwAnswered *named, unsigned int names, KhwAnswered **forms, unsigned int count);
// the classified ladder forms where two runs carry one place of the tuple of the relation
unsigned int khw_forms_placed_twice(KhwAnswered *named, unsigned int names, KhwAnswered **forms, unsigned int count);
// the classified predicate forms with no tied run that `forms` does not hold already
unsigned int khw_forms_untied(KhwAnswered *named, unsigned int names, KhwAnswered **forms, unsigned int count);
// The classified forms that have a register run at a place in part of a register field (khw_register_fields), and that
// `forms` does not hold already
unsigned int khw_forms_parted(KhwAnswered *named, unsigned int names, KhwAnswered **forms, unsigned int count);
// 1 where `low` and `high` is the encoding of one of the forms
int khw_form_among(const KhwAnswered *named, unsigned int names, unsigned long long low, unsigned long long high);
// 1 where `form` has a register run at a place that is not a whole register field. Where `inside` is 1, the run must
// also be in such a field
int khw_form_parted(const KhwAnswered *form, int inside);
// The classified ladder form with operand runs whose encoding is `low` and `high`, the first of the forms. The return
// is EMBED_NULL where there is none
const KhwAnswered *khw_ladder_form_at(const KhwAnswered *named, unsigned int names, unsigned long long low,
                                      unsigned long long high);
// The classified form with operand runs whose encoding is `low` and `high`, the last of the forms, of any relation. The
// return is EMBED_NULL where there is none
const KhwAnswered *khw_classified_form_at(const KhwAnswered *named, unsigned int names, unsigned long long low,
                                          unsigned long long high);
// 1 where `kept`, a form of the machine file, is of a kind that the registers pass asks again (khw_form_kept_asked)
int khw_form_kept_parted(const KhwAnswered *kept);
// `kept` with the encoding and the relation of `asked`, the answer of the part. The runs of `kept` stay
void khw_form_kept_taken(KhwAnswered *kept, const KhwAnswered *asked);

#endif
