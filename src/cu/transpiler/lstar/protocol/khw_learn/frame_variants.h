// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// frame_variants.h: the variants of the places of a kernel that a frame round puts, and the read of what they
// answered. No call here asks a question or keeps state (frame_variants.c)
#ifndef CU_TRANSPILER_LSTAR_PROTOCOL_KHW_LEARN_FRAME_VARIANTS_H
#define CU_TRANSPILER_LSTAR_PROTOCOL_KHW_LEARN_FRAME_VARIANTS_H
#include "khw_learn_internal.h"
#include "forms_read.h"

// the max immediates that the kept places hold, to put an opening place with, each one apart
#define KHW_FRAME_IMMEDIATES 8u

// the max variants that the call puts a place in: as it is, each operand run of the probe-place form, and the guard.
// Then each of those with the first word of the constant bank, and with each immediate that a kept place holds
#define KHW_VARIANTS_A_PLACE ((2u + KHW_FRAME_IMMEDIATES) * (KHW_RUNS + 2u))

// the max questions of a frame round. Each takes the rows of FRAME_CASES cases
#define KHW_FRAME_ROUND_QUESTIONS (KHW_ROUND_ROWS / FRAME_CASES)

// one variant that answered a frame relation in the carried round: the form that it answered, and its place in the
// variants
typedef struct
{
    KhwAnswered form;
    unsigned int variant;
} KhwFrameRead;

typedef struct KhwFrameVariantsCfg KhwFrameVariantsCfg;

// The variants of each place of the kernel and of its opening, into `variants`, room for KHW_VARIANTS_A_PLACE of each
// place. The probe place and the unreached places have none. The return is their count
unsigned int khw_frame_variants_listed(const KhwFrameVariantsCfg *args, KhwVariant *variants);
// The variants from `first` to `last` that answered a frame relation in the carried round `pool`, into `read`. The
// return is their count
unsigned int khw_frame_variants_read(const KhwFrameVariantsCfg *args, const RunQuestion *pool, unsigned int first,
                                     unsigned int last, const KhwVariant *variants, const unsigned int *pooled_at,
                                     unsigned int retained_place, KhwFrameRead *read);

// What a call reads of the learner. They are the classified form of the probe place, and the kernel with its opening.
// Then come the encoding of the unreached places and the working set, the `names` forms at `named_read`
struct KhwFrameVariantsCfg
{
    const KhwAnswered *probed_read;
    const unsigned char *kernel_text;
    unsigned int kernel_places;
    const unsigned char *opening_text;
    unsigned int opening_places;
    unsigned int probe_place;
    unsigned long long unreached_low;
    unsigned long long unreached_high;
    const KhwAnswered *named_read;
    unsigned int names;
};

#endif
