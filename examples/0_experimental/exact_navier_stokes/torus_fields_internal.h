// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
/**
 * @file torus_fields_internal.h
 * @brief What the files of the ring share: the calls that one file makes into another (torus_fields.c).
 */
#ifndef TORUS_FIELDS_INTERNAL_H
#define TORUS_FIELDS_INTERNAL_H
#include "../../../includes/base/error_frame/error_note.h"
#include "../../../includes/platform/platform.h"
#include "embed_types.h"
#include "torus_fields.h"

#include "memoria_operor/memoria_operor.h"

// The calls that one of the torus_fields files makes into another. The file that defines each one describes it
void *ring_memory(void *block);
void big_mul(const OriorExactInteger *left, const OriorExactInteger *right, OriorExactInteger *result);
void big_div_exact(const OriorExactInteger *numerator, const OriorExactInteger *divisor, OriorExactInteger *quotient);
void big_lcm(const OriorExactInteger *left, const OriorExactInteger *right, OriorExactInteger *result);
void big_mul_small(const OriorExactInteger *value, embed_i64 factor, OriorExactInteger *result);
void poly_empty(PiPoly *poly);
void poly_add(const PiPoly *left, const PiPoly *right, PiPoly *sum);
void poly_scale_big(const PiPoly *poly, const OriorExactInteger *factor, PiPoly *result);
void poly_scale(const PiPoly *poly, embed_i64 factor, PiPoly *result);
void poly_negate(PiPoly *poly);
void poly_conj(const PiPoly *poly, PiPoly *result);
void ratio_real_part(const RingRatio *ratio, RingRatio *result);
int mode_compare(const embed_i32 left[TORUS_AXES], const embed_i32 right[TORUS_AXES]);
void scalar_reserve(TorusScalar *scalar, embed_word count);
void scalar_push(TorusScalar *scalar, const embed_i32 mode[TORUS_AXES], PiPoly *poly);
void scalar_begin(TorusScalar *scalar);
void scalar_finish(TorusScalar *scalar, const OriorExactInteger *denominator);
const ModeEntry *scalar_find(const TorusScalar *scalar, const embed_i32 mode[TORUS_AXES]);
void scalar_sub(const TorusScalar *left, const TorusScalar *right, TorusScalar *difference);
void scalar_mul(const TorusScalar *left, const TorusScalar *right, TorusScalar *product);
void scalar_laplacian(const TorusScalar *scalar, TorusScalar *result);
void scalar_filter(const TorusScalar *scalar,
                   int (*retain)(const embed_i32 mode[TORUS_AXES], embed_i64 shell, const embed_i32 *other),
                   embed_i64 shell, const embed_i32 *other, TorusScalar *result);

#endif
