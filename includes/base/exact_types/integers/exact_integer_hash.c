
// exact_integer_hash.c: the hash and the agreement
#include "embed_types.h"
#include "exact_integer_internal.h"

embed_u64 orior_exact_hash(const OriorExactInteger *value)
{
    // FNV-1a over the limbs, with the sign folded in last so two magnitudes that differ only in
    // sign do not take one hash.
    embed_u64 hash = 0xCBF29CE484222325u;
    for (embed_word at = 0u; at < (embed_word)ORIOR_EXACT_LIMBS; at++)
    {
        hash ^= (embed_u64)value->limb[at];
        hash *= 0x100000001B3u;
    }
    hash ^= (embed_u64)(embed_u32)value->sign;
    hash *= 0x100000001B3u;
    return hash;
}

/**
 * @brief The agreement count without an order, for when the allocation of the order fails.
 *
 * @param[in] equal     Whether two integers have the same value [BORROWS].
 * @param[in] positions Positions that carry values, in any order [BORROWS].
 * @param[in] values    The value located at each position [BORROWS].
 * @param[in] count     How many positions.
 * @param[in] lag       The offset to test [BORROWS].
 * @return              The count orior_exact_agreement_using returns with an order.
 * @note Quadratic in `count` and needs no memory. The count takes a position at its last entry only.
 *       It matches a displaced position to the last entry equal to it, which keeps the last value at a
 *       repeated position.
 */
static embed_word agreement_without_order(int (*equal)(const OriorExactInteger *left, const OriorExactInteger *right),
                                          const OriorExactInteger *positions, const embed_u64 *values, embed_word count,
                                          const OriorExactInteger *lag)
{
    EXACT_VALUE(moved);
    if (!EXACT_SCRATCH_VALID(moved))
    {
        return 0u;
    }
    embed_word agreed = 0u;
    for (embed_word at = 0u; at < count; at++)
    {
        int repeated_later = 0;
        for (embed_word later = at + 1u; later < count; later++)
        {
            if (equal(&positions[later], &positions[at]) != 0)
            {
                repeated_later = 1;
                break;
            }
        }
        if (repeated_later != 0)
        {
            continue;
        }

        if (orior_exact_add(&positions[at], lag, moved) != ORIOR_EXACT_OK)
        {
            continue;
        }
        embed_word found = count;
        for (embed_word other = 0u; other < count; other++)
        {
            if (equal(&positions[other], moved) != 0)
            {
                found = other;
            }
        }
        if ((found < count) && (values[found] == values[at]))
        {
            agreed++;
        }
    }
    EXACT_VALUE_RELEASE(moved);
    return agreed;
}

/** @brief A place of the order: the hash of a position, and its entry, the count where a later entry repeats it. */
typedef struct
{
    embed_u64 hash;
    embed_word at;
} ExactPlace;

/**
 * @brief The order of two places, by their hash.
 *
 * @param[in] left  A place [BORROWS].
 * @param[in] right A place [BORROWS].
 * @return          Below 0, 0 or above 0.
 */
static int exact_place_order(const void *left, const void *right)
{
    const ExactPlace *const one = (const ExactPlace *)left;
    const ExactPlace *const other = (const ExactPlace *)right;
    return (one->hash < other->hash) ? -1 : ((one->hash > other->hash) ? 1 : 0);
}

/**
 * @brief The first place of the order whose hash is not below `hash`, which a binary search finds.
 *
 * @param[in] order The places, sorted by their hash [BORROWS].
 * @param[in] count How many places.
 * @param[in] hash  The hash to find.
 * @return          The place, `count` where every hash is below `hash`.
 */
static embed_word exact_place_first(const ExactPlace *order, embed_word count, embed_u64 hash)
{
    embed_word low = 0u;
    embed_word high = count;
    while (low < high)
    {
        const embed_word middle = low + ((high - low) / 2u);
        if (order[middle].hash < hash)
        {
            low = middle + 1u;
        }
        else
        {
            high = middle;
        }
    }
    return low;
}

embed_word orior_exact_agreement(const OriorExactInteger *positions, const embed_u64 *values, embed_word count,
                                 const OriorExactInteger *lag)
{
    return orior_exact_agreement_using(orior_exact_equal, positions, values, count, lag);
}

embed_word orior_exact_agreement_using(int (*equal)(const OriorExactInteger *left, const OriorExactInteger *right),
                                       const OriorExactInteger *positions, const embed_u64 *values, embed_word count,
                                       const OriorExactInteger *lag)
{
    // What the measure requires of the set is membership: is there a point exactly one lag away, and
    // does it carry the same value. The order is of the positions' hashes and not of the positions. Thus
    // it puts no order on the domain. A binary search of a hash finds the places of that hash.
    //
    // The code does not trust the hash on its own. A full comparison confirms a hit. Two different
    // coordinates that read as equal are the error that this whole path prevents.
    //
    // The Python side keeps its `placed` as a dict that each write replaces at its key. It keeps the
    // last value at a repeated position, and stores each position once. The order marks each entry
    // that a later entry repeats. The count walks the entries that stay, which gives the same count.
    if (count == 0u)
    {
        return 0u;
    }

    // The order and the room its sort writes are two places an entry. Past this bound their size in
    // bytes wraps embed_word, and the scan below needs no allocation to answer.
    const embed_word widest = (~(embed_word)0) / (2u * EMBED_SIZEOF(ExactPlace));
    if (count > widest)
    {
        return agreement_without_order(equal, positions, values, count, lag);
    }

    // Explicit cast takes the cell of the pool as the places that it holds, the order first and the room after it
    ExactPlace *const order =
        (ExactPlace *)g_exact_guard->temporary_buf_alloc(2u * count * EMBED_SIZEOF(ExactPlace), g_exact_owner);
    if (order == EMBED_NULL)
    {
        // No order. The scan answers instead. Slower and correct beats absent.
        return agreement_without_order(equal, positions, values, count, lag);
    }

    // The first pass: each entry's place, the places sorted once by their hash. The sort is stable. Thus
    // the entries of one hash keep the order they came in. An entry that a later entry of its hash
    // repeats gets the mark `count`, and each position keeps its last entry.
    for (embed_word at = 0u; at < count; at++)
    {
        order[at].hash = orior_exact_hash(&positions[at]);
        order[at].at = at;
    }
    (void)memor.sort(&(MemoriaCfg){.dst = order,
                                   .scratch = order + count,
                                   .count = count,
                                   .bytes = EMBED_SIZEOF(ExactPlace),
                                   .order = exact_place_order});
    embed_word first = 0u;
    while (first < count)
    {
        embed_word end = first + 1u;
        while ((end < count) && (order[end].hash == order[first].hash))
        {
            end++;
        }
        for (embed_word earlier = first; earlier < end; earlier++)
        {
            for (embed_word later = earlier + 1u; later < end; later++)
            {
                if (equal(&positions[order[later].at], &positions[order[earlier].at]) != 0)
                {
                    order[earlier].at = count;
                    break;
                }
            }
        }
        first = end;
    }

    EXACT_VALUE(moved);
    if (!EXACT_SCRATCH_VALID(moved))
    {
        g_exact_guard->buf_release(order, g_exact_owner);
        return agreement_without_order(equal, positions, values, count, lag);
    }
    // The second pass: each position that stays moved one lag, and found by its hash
    embed_word agreed = 0u;
    for (embed_word place = 0u; place < count; place++)
    {
        const embed_word at = order[place].at;
        if (at == count)
        {
            continue;
        }
        if (orior_exact_add(&positions[at], lag, moved) != ORIOR_EXACT_OK)
        {
            continue;
        }
        const embed_u64 hash = orior_exact_hash(moved);
        for (embed_word found = exact_place_first(order, count, hash); (found < count) && (order[found].hash == hash);
             found++)
        {
            if ((order[found].at != count) && (equal(&positions[order[found].at], moved) != 0))
            {
                if (values[order[found].at] == values[at])
                {
                    agreed++;
                }
                break;
            }
        }
    }

    EXACT_VALUE_RELEASE(moved);
    g_exact_guard->buf_release(order, g_exact_owner);
    return agreed;
}
