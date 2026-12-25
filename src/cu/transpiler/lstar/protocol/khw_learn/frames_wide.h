// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// frames_wide.h: the calls of khw_learn.c that keep no state. Each call reads its values from its arguments
// alone. The state machine is in khw_learn.c.
#ifndef CU_TRANSPILER_LSTAR_PROTOCOL_KHW_LEARN_FRAMES_WIDE_H
#define CU_TRANSPILER_LSTAR_PROTOCOL_KHW_LEARN_FRAMES_WIDE_H
#include "../../../../../../includes/compute/transpiler/transpiler_frame_relation/transpiler_frame_relation_calls.h"
#include "../../../../../../includes/compute/transpiler/transpiler_ladder/transpiler_ladder_calls.h"
#include "../../../../../../includes/compute/transpiler/transpiler_wide_relation/transpiler_wide_relation_calls.h"
#include "../../../../../../includes/file_defs/kernel_blob/assembled_blob.h"
#include "../../../../../../includes/file_defs/kernel_blob/kernel_blob.h"
#include "../../../../../../includes/file_defs/khw/khw_write/khw_write.h"
#include "../../../../../../includes/file_defs/krf/krf.h"
#include "../../../../../../includes/file_defs/ksc/ksc.h"
#include "../../../../../../includes/file_defs/qry/writer/qry_member.h"
#include "../../../../../../includes/file_defs/vendor_writer_run.h"
#include "../../../../../../includes/platform/platform.h"
#include "../../../../../../includes/text/parsers/line_read.h"
#include "../../../../../../includes/text/parsers/who.h"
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
#include "runs_cases.h"
#include "verba_scribo/verba_scribo.h"
#include "wide_relation.h"

// The runs of the frame form that the pass keeps for the wide frame relation `relation` (khw_frame_runs_kept). That
// form is the load for the wide load, and the store for the wide store. The return is the count of runs, or 0 where
// the relation is neither of the two or the pass keeps no such form
unsigned int khw_wide_frame_kept(unsigned int relation, unsigned long long *low, unsigned long long *high,
                                 unsigned int *first, unsigned int *last, unsigned int *place, unsigned int *type);

// The listing seed `low` and `high` as a seed of the listed frame round. Its key is that of the kept frame load or
// store, and its qualifier masks `qualifier_low` and `qualifier_high` hold a bit. The seed is the kept form with the
// bits of the masks from the listing. The return is 1, or 0 with the seed as it was where no kept form has the key or
// the seed is the kept form
int khw_frame_qualified_seeded(unsigned long long *low, unsigned long long *high, unsigned long long qualifier_low,
                               unsigned long long qualifier_high);

// the thread of the frame cases that the gate reads as its case `read`. The first half of the gate cases come from the
// first block, and the second half from the second. Thus the gate reads both blocks within its room
unsigned int khw_frame_thread(unsigned int read);

// 1 where a run of `form` is at every place of the tuple of its relation, except the guard of exit. An exit with no
// guard holds no run. A frame form with no run at a place answered no relation that it holds a field of
int khw_frame_whole(const KhwAnswered *form);

// 1 where a run of the wide frame form `form` is at every place of the tuple of its relation. The places are the
// address, the offset, the destination and the register, each where the relation has it
int khw_wide_frame_whole(const KhwAnswered *form);

// the bits of a register's number, from the `register last` row of the .ksc at `ksc`, or 0 where it has none
unsigned int khw_register_bits(const char *ksc);

#endif
