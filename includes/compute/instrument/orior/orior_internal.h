// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// What the orior_*.c pieces share: its includes, types and the functions one piece calls in another
#ifndef ORIOR_INTERNAL_H
#define ORIOR_INTERNAL_H

/*
 *
 * Every use falls under AGPL-3.0-or-later unless you have explicit permission. That permission is either a
 * negotiated commercial licensing contract or an educator's license issued to you personally.
 */
/**
 * @file orior_internal.h
 * @brief The engine: search, steering and scan, with no clock and no output in any of them.
 * @author dstroy0 (Douglas Quigg) <dquigg123@gmail.com>
 *
 * @note Every engine is sound: a subset of a pattern's points is a necessary condition. None of them
 *       can lose a true occurrence. What differs between them is how much they read and how much of
 *       that reading the machine can overlap.
 */

#include "../../../base/exact_types/integers/exact_integer.h"
#include "embed_types.h"
#include "orior.h"

/* The dispatch rule in orior_steer_prefers_free compares `100 * total^2` against
 * `85 * distinct * sum(count^2)`, for a census whose total is a 64 bit count. The right side is
 * below `2^7 * 2^8 * 2^128 = 2^143`. 85 is below `2^7`, at max 256 symbols are distinct, and a sum
 * of squared counts is at max `total^2`. The narrowest power of two width that holds 143 bits is
 * 256, which is 8 limbs.
 *
 * Narrower, the rule gives an error on a large enough corpus, and the engine that a corpus gets would
 * change with the width. Thus the engine gives an error on the width here. The exact integer on its own
 * builds and grades down to 1 limb. The check has the three forms that exact_integer.h uses for its
 * asserts. They are static_assert for C++, _Static_assert for C11, and a negative array size before
 * C11. */
#if defined(__cplusplus)
static_assert(ORIOR_EXACT_BITS >= 256u, "the steering rule needs 143 bits; build the engine at 8 exact limbs or more");
#elif defined(__STDC_VERSION__) && (__STDC_VERSION__ >= 201112L)
_Static_assert(ORIOR_EXACT_BITS >= 256u, "the steering rule needs 143 bits; build the engine at 8 exact limbs or more");
#else
typedef char orior_steering_rule_fits_the_width[(ORIOR_EXACT_BITS >= 256u) ? 1 : -1];
#endif

void choose_offsets(embed_word *offsets, embed_word wanted, embed_word needle_len);

void orior_field_census(const embed_u8 *corpus, embed_word corpus_len, OriorFieldCensus *census);

void orior_steer_probe_order(embed_word *offsets, embed_word count, const OriorFieldCensus *census,
                             const embed_u8 *needle, embed_word needle_len);

int orior_steer_prefers_free(const OriorFieldCensus *census);

embed_word steer_truthy_after(const embed_u8 *corpus, embed_word corpus_len, const embed_u8 *needle,
                              embed_word needle_len, const embed_u8 *alive, embed_word offset, embed_word stride,
                              const OriorField *any, unsigned int place);

embed_word steer_truthy_total(const embed_u8 *alive, embed_word alignments, embed_word stride);

void steer_make_falsy(const embed_u8 *corpus, embed_word corpus_len, const embed_u8 *needle, embed_word needle_len,
                      embed_u8 *alive, embed_word offset, const OriorField *any);

int orior_steer_probe_fits(const OriorProbe *probe, embed_word needle_len);

embed_word steer_truthy_after_probe(const embed_u8 *corpus, embed_word corpus_len, const embed_u8 *needle,
                                    embed_word needle_len, const embed_u8 *alive, const OriorProbe *probe,
                                    embed_word stride);

void steer_make_falsy_probe(const embed_u8 *corpus, embed_word corpus_len, const embed_u8 *needle,
                            embed_word needle_len, embed_u8 *alive, const OriorProbe *probe);

const OriorSteerEngine *orior_steer_best_engine(void);

#endif
