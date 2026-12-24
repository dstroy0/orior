// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// runs_cases.h: the calls of khw_learn.c that keep no state. Each call reads its values from its arguments
// alone. The state machine is in khw_learn.c.
#ifndef CU_TRANSPILER_LSTAR_PROTOCOL_KHW_LEARN_RUNS_CASES_H
#define CU_TRANSPILER_LSTAR_PROTOCOL_KHW_LEARN_RUNS_CASES_H
#include "../../../../../../includes/file_defs/kernel_blob/assembled_blob.h"
#include "../../../../../../includes/file_defs/kernel_blob/kernel_blob.h"
#include "../../../../../../includes/file_defs/khw/khw_write/khw_write.h"
#include "../../../../../../includes/file_defs/krf/krf.h"
#include "../../../../../../includes/file_defs/ksc/ksc.h"
#include "../../../../../../includes/file_defs/qry/writer/qry_member.h"
#include "../../../../../../includes/file_defs/vendor_writer_run.h"
#include "../../../../../../includes/parsers/line_read.h"
#include "../../../../../../includes/parsers/who.h"
#include "../../../../../../includes/platform/platform.h"
#include "../../../../../../includes/transpiler/transpiler_frame_relation/transpiler_frame_relation_calls.h"
#include "../../../../../../includes/transpiler/transpiler_ladder/transpiler_ladder_calls.h"
#include "../../../../../../includes/transpiler/transpiler_wide_relation/transpiler_wide_relation_calls.h"
#include "../../../vendor_bin_layouts/container_layout.h"
#include "../../../vendor_bin_layouts/nvidia/cubin_safe.h"
#include "../../../vendor_bin_layouts/nvidia/sass_machine.h"
#include "../gate/survivors.h"
#include "../order/scheduler.h"
#include "../query/answer_read.h"
#include "../teacher/run_channel.h"
#include "cellularum_laboro/cellularum_laboro.h"
#include "endian/endian.h"
#include "forms_read.h"
#include "frame_relation.h"
#include "khw_learn_internal.h"
#include "lines_written.h"
#include "memoria_operor/memoria_operor.h"
#include "verba_scribo/verba_scribo.h"
#include "wide_relation.h"

// the path that the program writes the file to, and the part named in it. Then the container layout and the table of
// the vendor that the writer of the vendor gets, and the writer of the vendor itself
static const char *s_path;

static const char *s_part;

static const char *s_layout;

static const char *s_mnemonics;

static const char *s_machine_writer;

void khw_run_write(unsigned long long *low, unsigned long long *high, unsigned int first, unsigned int last,
                   unsigned long long value);

void khw_plan_passed(const char *pass, unsigned long long questions);

unsigned int khw_anchor_cases(unsigned int anchor, int swapped, unsigned int word[][2], unsigned int *plain,
                              unsigned int *signed_read);

// The first true case and the first false case of the predicate form `form` (khw_predicate_case), into `on_true` and
// `on_false`, with what the true case writes in `written`. The return is 1, or 0 where the form has no case of either
int khw_tie_cases(const KhwAnswered *form, unsigned int on_true[1][2], unsigned int on_false[1][2],
                  unsigned long long *written);

// the turn cases that the program turns `form` over: one, or for a predicate form each of khw_predicate_case
unsigned int khw_turning_cases(const KhwAnswered *form);

// The value of the last row `run answers <value> <question>` of the .ksc at `ksc`, with the question that starts with
// `question`, put in `*value`. The return is 1, or 0 where the part did not answer the question
int khw_run_answer(const char *ksc, const char *question, unsigned long long *value);

#endif
