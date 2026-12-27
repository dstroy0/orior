// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// stale_texts.c: the texts of a stale question composed from the forms of the part's ruleset
#include "khw_learn_internal.h"

// The forms of a stale question, in the order of its code. R8 is b, the block. R10 holds the address of the shared
// region, the fourth parameter of the launch at 0x160 + 0x18. R14 is the address of word b, and R16 the address of
// word 1 - b. R18 and R19 are the word b + 1 that the store writes.
//
// R20 takes the first read, and R7 the second, which the kernel's store after the probe writes to the record. R21 is
// the register of the delay. No read depends on it
static const KhwComposedForm s_stale_forms[] = {
    {KHW_STALE_HEAD, "block_idx_x", {"R8"}, 1u},
    {KHW_STALE_HEAD, "word_set", {"R9", "0x8"}, 2u},
    {KHW_STALE_HEAD, "parameter_load_wide", {"R10", "0x18"}, 2u},
    {KHW_STALE_HEAD, "word_set", {"R12", "0x1"}, 2u},
    {KHW_STALE_HEAD, "word_sub", {"R13", "R12", "R8"}, 3u},
    {KHW_STALE_HEAD, "wide_mul_word_add", {"R14", "R8", "R9", "R10"}, 4u},
    {KHW_STALE_HEAD, "wide_mul_word_add", {"R16", "R13", "R9", "R10"}, 4u},
    {KHW_STALE_HEAD, "word_add", {"R18", "R8", "R12"}, 3u},
    {KHW_STALE_HEAD, "word_set", {"R19", "0x0"}, 2u},
    {KHW_STALE_HEAD, "global_store_wide", {"R14", "0x0", "R18"}, 3u},
    {KHW_STALE_FIRST, "global_load_word", {"R20", "R16", "0x0"}, 3u},
    {KHW_STALE_SECOND, "global_load_word", {"R7", "R16", "0x0"}, 3u},
    {KHW_STALE_FIRST_CONSTANT, "global_load_constant_word", {"R20", "R16", "0x0"}, 3u},
    {KHW_STALE_SECOND_CONSTANT, "global_load_constant_word", {"R7", "R16", "0x0"}, 3u},
    {KHW_STALE_START, "word_set", {"R21", "0x0"}, 2u},
    {KHW_STALE_LINK, "word_add", {"R21", "R21", "R12"}, 3u},
};

int khw_stale_texts(const char *ruleset, embed_word size, const char *fixed, embed_word fixed_size,
                    char texts[KHW_STALE_TEXTS][KHW_COMPOSED_TEXT_BYTES])
{
    return khw_forms_composed(ruleset, size, fixed, fixed_size, s_stale_forms,
                              (unsigned int)(EMBED_SIZEOF(s_stale_forms) / EMBED_SIZEOF(s_stale_forms[0])), texts,
                              KHW_STALE_TEXTS);
}
