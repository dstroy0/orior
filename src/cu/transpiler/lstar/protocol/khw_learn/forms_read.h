// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// forms_read.h: the calls of khw_learn.c that keep no state. Each call reads its values from its arguments
// alone. The state machine is in khw_learn.c.
#ifndef CU_TRANSPILER_LSTAR_PROTOCOL_KHW_LEARN_FORMS_READ_H
#define CU_TRANSPILER_LSTAR_PROTOCOL_KHW_LEARN_FORMS_READ_H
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
#include "frame_relation.h"
#include "khw_learn_internal.h"
#include "memoria_operor/memoria_operor.h"
#include "verba_scribo/verba_scribo.h"
#include "wide_relation.h"

// one variant of a place: the encoding and the place it came from
typedef struct
{
    unsigned long long low;
    unsigned long long high;
    unsigned int place;
} KhwVariant;

// 1 where the instruction `low` and `high` holds `value` in some run of its bits, with `value` not 0. A number that a
// form writes is in the instruction, and a constant that it computes is not
int khw_encoding_matches(unsigned long long low, unsigned long long high, unsigned long long value);

// the line of `kept` that leaves the machine file, printed with the answer of the part. Where `answered` is 0, that is
// no relation. Else it is the relation and the encoding of `asked`
void khw_kept_left_printed(const KhwAnswered *kept, int answered, const KhwAnswered *asked);

void khw_variant_added(KhwVariant *variants, unsigned int *count, unsigned long long low, unsigned long long high,
                       unsigned int place);

// the opening of a form line at `*at`, `<operation> <types> 0x<low> 0x<high>`, into its parts, each into its room.
// `*at` moves past it. The result is 1, or 0 where the text does not open so
int khw_form_line_read(const char **at, char *operation, embed_word operation_room, char *types, embed_word types_room,
                       unsigned long long *low, unsigned long long *high);

int khw_form_listed(const unsigned char *bytes, unsigned long long size, unsigned long long low,
                    unsigned long long high);

// the text of the form `low` and `high` that the machine file, `size` bytes at `bytes`, names, into `text` of `room`
// bytes. The result is 1, or 0 where the file names no such form or the text does not fit
int khw_form_listed_text(const unsigned char *bytes, unsigned long long size, unsigned long long low,
                         unsigned long long high, char *text, embed_word room);

// 1 where the printed operand at place `operand` of the types at `types` is a predicate
int khw_forms_operand_predicate(const char *types, unsigned int operand);

// The runs `<operand>:<first>-<last>:<place>;...` at `text`, each into `operand`, `first`, `last`, `place` and `tied`.
// Each has room for KHW_RUNS. The place - is KHW_PLACE_NONE. The place ! is a tied run, with KHW_PLACE_NONE and
// `tied` 1. The return is the count, or 0 where a run does not read
unsigned int khw_forms_runs_read(const char *text, unsigned int *operand, unsigned int *first, unsigned int *last,
                                 unsigned int *place, unsigned int *tied);

// The bits `first` to `last` of the instruction, `low` and then `high`, take the same bits of `from_low` and
// `from_high`. Each bit is a step of the copy, because a run can go from the low word into the high word
void khw_forms_bits_taken(unsigned long long *low, unsigned long long *high, unsigned long long from_low,
                          unsigned long long from_high, unsigned int first, unsigned int last);

// the bit `bit` of the instruction `low` and then `high`
unsigned int khw_forms_bit_read(unsigned long long low, unsigned long long high, unsigned int bit);

// The runs of the next form of the machine file from `at` whose relation is `relation`, with its encoding into `low`
// and `high`. Each untied run goes into `first`, `last`, `place` and `type`, at max KHW_RUNS of them, and their count
// into `count`. The type is KHW_TYPE_ADDRESS for a run of an address operand, and KHW_TYPE_REGISTER for any other.
// `at` moves past the line of that form. The return is 1, or 0 where no form from `at` has that relation
int khw_forms_frame_runs(const unsigned char *bytes, unsigned long long size, unsigned long long *at,
                         const char *relation, unsigned long long *low, unsigned long long *high, unsigned int *first,
                         unsigned int *last, unsigned int *place, unsigned int *type, unsigned int *count);

// the order of the texts `left` and `right`, each read to its terminator or to `cap`: below 0 where `left`
// comes first, 0 where they are the same, above 0 where `right` does
int khw_written_text_order(const char *left, const char *right, embed_word cap);

// The forms read from the latest blob of `name` in the run into `forms`, room for KHW_FORMS. It is one of two:
//   - the working set that the passes of the split keep. Each line is a form, with its phase and the read order of its
//     words ahead of the relation.
//   - the forms that the part answered for, a line without those. Each form of it has its class, and reads in order.
//
// The read takes the encoding of each form and the runs that its operands sit in. It reads past the relation and the
// signedness. The result is the count read, 0 where the run holds none
unsigned int khw_forms_read(const char *name, KhwAnswered *forms);

#endif
