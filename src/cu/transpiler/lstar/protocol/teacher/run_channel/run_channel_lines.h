// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// run_channel_lines.h: the calls of run_channel.c that keep no state. Each call reads its values from its arguments
// alone. The state machine is in run_channel.c.
#ifndef CU_TRANSPILER_LSTAR_PROTOCOL_TEACHER_RUN_CHANNEL_RUN_CHANNEL_LINES_H
#define CU_TRANSPILER_LSTAR_PROTOCOL_TEACHER_RUN_CHANNEL_RUN_CHANNEL_LINES_H
#include "../../../../../../../includes/file_defs/kqr/kqr_record.h"
#include "../../../../../../../includes/file_defs/ksc/ksc.h"
#include "../../../../../../../includes/file_defs/qry/writer/qry_member.h"
#include "../../../../../../../includes/platform/platform.h"
#include "../../../../../../../includes/text/parsers/line_read.h"
#include "../../../../vendor_bin_layouts/nvidia/cubin_safe.h"
#include "../../../../vendor_bin_layouts/nvidia/sass_machine.h"
#include "../../../interface/interface.h"
#include "../../overseer/overseer.h"
#include "../run_channel.h"
#include "cellularum_laboro/cellularum_laboro.h"
#include "memoria_operor/memoria_operor.h"
#include "run_channel_internal.h"
#include "verba_scribo/verba_linea.h"

// the host's clock in nanoseconds, read only against itself
unsigned long long run_channel_now(void);

// 1 where the name of `record` is `name`
int run_channel_record_named(const QryRecord *record, const char *name);

void run_channel_trace_line(const char *message);

void run_channel_refused(RunQuestion *question, const char *message);

void run_channel_ending_refused(RunQuestion *question, const InterfaceAnswer *answer);

void run_channel_counted(char *text, embed_word room, unsigned long long count);

void run_channel_conference_called(const RunQuestion *question, const char *how, const unsigned char *output,
                                   unsigned long long output_size);

void run_channel_named(unsigned int at, int alone, char *code_name, char *cases_name, char *answers_name);

#endif
