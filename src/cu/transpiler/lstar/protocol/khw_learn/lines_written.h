// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// lines_written.h: the calls of khw_learn.c that keep no state. Each call reads its values from its arguments
// alone. The state machine is in khw_learn.c.
#ifndef CU_TRANSPILER_LSTAR_PROTOCOL_KHW_LEARN_LINES_WRITTEN_H
#define CU_TRANSPILER_LSTAR_PROTOCOL_KHW_LEARN_LINES_WRITTEN_H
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
#include "memoria_operor/memoria_operor.h"
#include "verba_scribo/verba_scribo.h"
#include "wide_relation.h"

// The runs of a memory seed. The reader of the listing (orior_sass_listing_seeds) writes them after the two words of
// the seed: `<L|S> <address first> <address bits> <offset first> <offset bits> <named low> <named high>`. The reader
// learned them from the text of the compiler's listing against its encodings. An offset of 0 bits is no run. `access`
// is '\0' where the line carries none.
//
// The two qualifier masks `<qualifier low> <qualifier high>` can come after. They hold the bits that tell apart the
// operations that the listing names under the key of the seed. Each is 0 where the line carries none
typedef struct
{
    char access;
    unsigned int address_first;
    unsigned int address_bits;
    unsigned int offset_first;
    unsigned int offset_bits;
    unsigned long long named_low;
    unsigned long long named_high;
    unsigned long long qualifier_low;
    unsigned long long qualifier_high;
} KhwSeedMemory;

// the round's line on the console: its count of questions and the clocks the channel spent on it since `before`
void khw_round_printed(unsigned int count, const unsigned long long before[4]);

// The bits `first` to `last` of `form` as one run at the tuple place `place`, of the type `type`. The runs that the
// turns found inside those bits give way to it, and the runs keep the order of their first bits
void khw_field_placed(KhwAnswered *form, unsigned int first, unsigned int last, unsigned int place, unsigned int type);

// The branch word with the distance `distance` in bytes, through `low` and `high`. It is the self branch of the
// `measuring_stick` with its distance set. Its schedule is that of a safe word: the longest stall, no yield, no
// barrier, a wait on every barrier, and no reuse
void khw_branch_word(unsigned long long distance, unsigned long long *low, unsigned long long *high);

// The row `row` put in the .ksc of the part at `path` in place of every row of the question `question`. The rows that
// the call lets go go in the .krf beside it, as khw_late_written records its own
void khw_branch_written(const char *path, const char *question, const char *row);

void khw_fields_written(const char *path, const char *fields);

// The runs at `*cursor` into `memory`. The return is 1, or 0 with `access` '\0' where the line carries none or a run
// lies past the two words
int khw_seed_memory_read(const char **cursor, KhwSeedMemory *memory);

// the line of a seed `form` that entered the working set
void khw_seed_entered_printed(const KhwAnswered *form);

// the line of a round of `seeds` seeds, of which `entered` entered the working set
void khw_seeds_printed(unsigned int seeds, unsigned int entered);

// the line of the forms of the working set that gained their address from the listing, `put` of them
void khw_listed_addresses_printed(unsigned int put);

// The operation of the load text `text`, its first word, into `operation` of `room` bytes. The result is 1, or 0 where
// the text has no word or the word passes the room
int khw_late_operation(const char *text, char *operation, embed_word room);

// 1 where the .ksc at `path` answers `operation` late: a row `run answers <late> late <operation> ...` whose answer is
// not 0
int khw_late_answered(const char *path, const char *operation);

// The row `row` put in the .ksc of the part at `path` in place of every row of the question `late <operation>`. The
// rows that the call lets go go in the .krf beside it, as khw_costs_queried records its own
void khw_late_written(const char *path, const char *operation, const char *row);

// The row `row` put in the .ksc of the part at `path` in place of every row of the question `question`. The rows that
// the call lets go go in the .krf beside it, as khw_branch_written records its own
void khw_reach_written(const char *path, const char *question, const char *row);

// The rows `rows`, `count` of them, put in the .ksc of the part at `path` in place of every stale row that it kept.
// The rows that the call lets go go in the .krf beside it, as khw_costs_queried records its own
void khw_stale_written(const char *path, const char *const *rows, unsigned int count);

// the line of a form that a widen step found. Where `discover` is not 0, its turns wait for a cross
void khw_form_widened_printed(const KhwAnswered *form, int discover);

// the line of a form that the frame round kept, from the place `place`
void khw_frame_kept_printed(const KhwAnswered *form, unsigned int place, int discover);

#endif
