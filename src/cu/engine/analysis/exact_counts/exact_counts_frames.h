// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// exact_counts_frames.h: what the parts of the program of exact_counts on frames share. They are the text that it
// prints, the lattice of a frame, the cells of the two codes, and the call of each mode
#ifndef EXACT_COUNTS_FRAMES_H
#define EXACT_COUNTS_FRAMES_H

#include "base/exact_types/integers/exact_integer.h"
#include "codecs/inflate/inflate.h"
#include "codecs/tower/tower_lifting.h"
#include "../../../../../includes/compute/instrument/noise_detector/noise_detector_static.h"
#include "file_defs/kcr/kcr_codec.h"
#include "formats/dicom/dicom.h"
#include "platform/platform.h"
#include "exact_counts.h"

#define EXACT_FRAMES_PLACE platform_place_g_program_owner

// a text, or a number in decimal, to the terminal
void exact_frames_say(const char *text);
void exact_frames_number(unsigned long long number);

// a decimal argument, digits only: 1, or 0 where it holds anything else or passes 2^64
int exact_frames_read(const char *text, unsigned long long *out);

// A lattice's extent, its strides and the engine's floors of it, which the counts, the lift and the coder read
typedef struct
{
    unsigned long long extent[4];
    unsigned long long stride[4];
    TowerFloors plan;
} ExactTower;

// the strides and the floors of the lattice `extent`
void exact_tower_plan(const unsigned long long extent[4], ExactTower *tower);

// The 5/3 of the engine on the host, `line` the scratch of the tower (tower_host_scratch_ints). The lift returns 1, or
// 0 where a coefficient passes the limit. The lower takes the coefficients back to their samples
int exact_tower_lift(const ExactTower *tower, int *values, int *line);
void exact_tower_lower(const ExactTower *tower, int *values, int *line);

// F2 by decomposition level, as C0 takes it: 1, or 0 where a count does not fit
int exact_frames_tower(ExactCountsCtx *counts, const ExactTower *tower, const int *values, unsigned long long *index,
                       ExactCountsBound *bound);

// the count of the groups of a lifted frame, with their indexes in order and the first of each group
unsigned int exact_frames_groups(const ExactTower *tower, unsigned long long *index, unsigned long long *starts);

// A stream of bits, least bit of each byte first. Its bytes start at 0
typedef struct
{
    unsigned char *bytes;
    unsigned long long capacity;
    unsigned long long at;
} ExactBits;

// The cells of the code of frames
typedef struct
{
    ExactCountsCtx *counts;
    ExactCodeCtx *code;
    unsigned int *symbols;
    unsigned int *decoded;
    unsigned int *rank;
    unsigned long long *histogram;
    unsigned long long pixels;
    unsigned long long header_bits;
    unsigned long long count_bits;
    unsigned long long rank_bits;
} ExactFramesCode;

// one group into the stream, and one group out of it: 1, or 0 where a step does not fit or the stream is wrong
int exact_frames_code_group(ExactFramesCode *work, const int *values, const unsigned long long *index,
                            unsigned long long n, ExactBits *stream);
int exact_frames_decode_group(ExactFramesCode *work, int *values, const unsigned long long *index, unsigned long long n,
                              ExactBits *stream);

// gives back the cells of the code
void exact_frames_code_close(ExactFramesCode *work);

// The cells of the arithmetic code of frames
typedef struct
{
    ExactCountsCtx *counts;
    ExactArithCtx *arith;
    unsigned int *symbols;
    unsigned long long *histogram;
    unsigned long long *decoded;
} ExactFramesArith;

// The room of one frame's code and its sums: its C0 bound by level, its heads' bits, its code's bits and its steps'
// totals
typedef struct
{
    unsigned char *bytes;
    unsigned long long capacity;
    unsigned long long *index;
    int *line;
    ExactCountsBound bound;
    unsigned long long heads;
    unsigned long long bits;
    unsigned long long totals;
} ExactFramesArithFrame;

// one group into the arithmetic stream, and one group out of it: 1, or 0 where a step does not fit
int exact_frames_arith_group(ExactFramesArith *work, const int *values, const unsigned long long *index,
                             unsigned long long n, ExactCountsBound *bound);
int exact_frames_arith_ungroup(ExactFramesArith *work, int *values, const unsigned long long *index,
                               unsigned long long n);

// a lifted frame through one arithmetic stream and back: 0, 1 where it does not read back, or 2 where a step does not
// fit
int exact_frames_arith_frame(ExactFramesArith *work, const ExactTower *tower, int *values, const int *original,
                             ExactFramesArithFrame *frame);

// The modes of the program. Each takes the words of the command line, and returns 0 or the exit code of the failure
int exact_frames_transfer(char **argv);
int exact_frames_code(char **argv);
int exact_frames_arith(char **argv);
int exact_frames_by_level(char **argv);
int exact_frames_fixed(char **argv);
int exact_frames_by_level_code(char **argv);
int exact_frames_dicom(char **argv);

#endif
