// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// miner_version.cpp: the roll of the header version (BIP310, BIP320), and its checks
#include "miner_internal.h"

/**
 * @brief Counts the one bits of a word. The version space is 2 to that count.
 *
 * @param[in] value The word to count.
 * @return          How many bits are one.
 */
static embed_u32 set_bit_count(embed_u32 value)
{
    embed_u32 count = 0u;
    while (value != 0u)
    {
        value &= value - 1u;
        count += 1u;
    }
    return count;
}

embed_u64 miner_version_space(embed_u32 rolling_mask)
{
    return 1ULL << set_bit_count(rolling_mask);
}

/**
 * @brief Deposits the low bits of an index into the set-bit positions of the mask, low to high.
 *
 * @param[in] index        Which rolled version to build, below miner_version_space(rolling_mask).
 * @param[in] rolling_mask The negotiated `version-rolling` mask.
 * @return                 The mask bits set as `index` selects them, other bits zero.
 * @note This is the portable form of a bit deposit. The first one bit of the mask carries index
 *       bit zero, the second carries index bit one, and so on. Thus consecutive indices walk
 *       distinct versions, and do not skip or repeat one.
 */
static embed_u32 deposit_into_mask(embed_u64 index, embed_u32 rolling_mask)
{
    embed_u32 result = 0u;
    embed_u32 source_bit = 1u;
    for (embed_u32 position = 0u; position < 32u; position += 1u)
    {
        const embed_u32 mask_bit = 1u << position;
        if ((rolling_mask & mask_bit) != 0u)
        {
            if ((index & (embed_u64)source_bit) != 0u)
            {
                result |= mask_bit;
            }
            source_bit <<= 1;
        }
    }
    return result;
}

embed_u32 miner_version_from_index(embed_u32 base_version, embed_u32 rolling_mask, embed_u64 index)
{
    return (base_version & ~rolling_mask) | deposit_into_mask(index, rolling_mask);
}

/**
 * @brief Gathers the masked bits of a version back into the roll index, the inverse of the deposit.
 *
 * @param[in] value        The version whose masked bits to read.
 * @param[in] rolling_mask The negotiated `version-rolling` mask.
 * @return                 The index that deposit_into_mask would turn back into those bits.
 * @note Only the self-check needs the inverse. Where deposit then gather is the identity, the roll
 *       walks distinct versions. Thus the check runs the real function against its inverse.
 */
static embed_u64 gather_from_mask(embed_u32 value, embed_u32 rolling_mask)
{
    embed_u64 result = 0u;
    embed_u32 source_bit = 1u;
    for (embed_u32 position = 0u; position < 32u; position += 1u)
    {
        const embed_u32 mask_bit = 1u << position;
        if ((rolling_mask & mask_bit) != 0u)
        {
            if ((value & mask_bit) != 0u)
            {
                result |= (embed_u64)source_bit;
            }
            source_bit <<= 1;
        }
    }
    return result;
}

/** @brief One check of the roll. Zero where it passed, else one, with a line that tells of it. */
static int version_failed(bool passed, const char *what)
{
    if (!passed)
    {
        miner_said_pair("  [FAIL] ", what);
    }
    return passed ? 0 : 1;
}

int miner_version_checked(void)
{
    const embed_u32 rolling_mask = MINER_VERSION_ROLLING_MASK;
    const embed_u32 base = 0x20000000u;
    int failed = version_failed(set_bit_count(rolling_mask) == 16u, "the BIP320 mask does not have sixteen bits");
    failed += version_failed(miner_version_space(0u) == 1ULL, "a zero mask does not give one version");
    failed += version_failed(miner_version_space(rolling_mask) == 65536ULL, "the mask does not span 65536 versions");
    failed += version_failed(miner_version_from_index(base, 0u, 0u) == base,
                             "with no mask the version is not the job version");
    failed += version_failed(miner_version_from_index(base, rolling_mask, 1u) == (base | 0x00002000u),
                             "roll index one does not set the lowest granted bit");
    failed += version_failed(deposit_into_mask(miner_version_space(rolling_mask) - 1ULL, rolling_mask) == rolling_mask,
                             "the last index does not fill the whole mask");

    // The whole version space. Every roll must touch only masked bits, and the gather must give back the index of the
    // deposit. Thus no two rolls are the same. The base here has bits inside the mask, which the roll replaces
    const embed_u32 dirty_base = 0x2000e000u;
    bool bits_ok = true;
    bool distinct = true;
    for (embed_u64 index = 0u; index < miner_version_space(rolling_mask); index += 1u)
    {
        const embed_u32 rolled = miner_version_from_index(dirty_base, rolling_mask, index);
        bits_ok = bits_ok && (((rolled ^ dirty_base) & ~rolling_mask) == 0u);
        distinct = distinct && (gather_from_mask(rolled, rolling_mask) == index);
    }
    failed += version_failed(bits_ok, "a rolled version changed a bit outside the mask");
    failed += version_failed(distinct, "the roll repeats or skips a version over the space of the mask");

    VerbaLinea *const output_line = platform_line_out();
    mmgr_line_put(output_line, "  version-rolling self-check: ");
    mmgr_line_put(output_line, (failed == 0) ? "every check held" : "CHECKS FAILED");
    mmgr_line_put(output_line, " (");
    // Explicit cast gives the count its type of the line
    mmgr_line_decimal(output_line, (unsigned long long)miner_version_space(rolling_mask), 1u);
    mmgr_line_put(output_line, " versions per extranonce2)\n");
    platform_line_out_ended();
    return failed;
}
