
// exact_integer_multiply.c: the Fermat transform and exact multiplication
#include "embed_types.h"
#include "exact_integer_internal.h"

static int fermat_multiply(embed_u32 *result, const embed_u32 *left, const embed_u32 *right, embed_word limbs);

// the cyclic transform of count = 2^depth ring elements in place, root 2^root_bits. First comes bit-reversed order,
// then butterflies (u, v) -> (u + w v, u - w v) with w a power of the root. Each product by w is a shift
static void fermat_fourier(embed_u32 *elements, embed_word count, unsigned int depth, embed_word limbs,
                           embed_word root_bits, embed_u32 *scratch, embed_u32 *turned)
{
    const embed_word width = limbs + 1u;
    const embed_word cycle = 2u * limbs * LIMB_BITS;
    for (embed_word at = 0u; at < count; at++)
    {
        embed_word reversed = 0u;
        for (unsigned int bit = 0u; bit < depth; bit++)
        {
            reversed |= ((at >> bit) & 1u) << (depth - 1u - bit);
        }
        if (reversed > at)
        {
            memor.cpy(
                &(MemoriaCfg){.dst = turned, .src = &elements[at * width], .bytes = width * EMBED_SIZEOF(embed_u32)});
            memor.cpy(&(MemoriaCfg){.dst = &elements[at * width],
                                    .src = &elements[reversed * width],
                                    .bytes = width * EMBED_SIZEOF(embed_u32)});
            memor.cpy(&(MemoriaCfg){
                .dst = &elements[reversed * width], .src = turned, .bytes = width * EMBED_SIZEOF(embed_u32)});
        }
    }
    for (embed_word span = 2u; span <= count; span <<= 1u)
    {
        const embed_word half = span / 2u;
        const embed_word stage_bits = (root_bits * (count / span)) % cycle;
        for (embed_word start = 0u; start < count; start += span)
        {
            for (embed_word step = 0u; step < half; step++)
            {
                embed_u32 *const upper = &elements[(start + step) * width];
                embed_u32 *const lower = &elements[(start + step + half) * width];
                fermat_shift(turned, lower, (step * stage_bits) % cycle, limbs, scratch);
                fermat_subtract(lower, upper, turned, limbs);
                fermat_add(upper, upper, turned, limbs);
            }
        }
    }
}

// the inner ring for pieces of piece_bits in 2^depth parts: at least 2 piece_bits + depth + 2 bits. It is a
// multiple of the part count and of a limb, and a signed coefficient of the negacyclic product fits. A ring past the
// base case also leaves room to split in turn
static embed_word fermat_inner_bits(embed_word piece_bits, unsigned int depth)
{
    const embed_word least = (2u * piece_bits) + depth + 2u;
    const embed_word parts = (embed_word)1u << depth;
    const embed_word tight_step = (parts > (embed_word)LIMB_BITS) ? parts : (embed_word)LIMB_BITS;
    const embed_word tight = ((least + tight_step - 1u) / tight_step) * tight_step;
    if ((tight / LIMB_BITS) <= (embed_word)TRANSFORM_BASE_LIMBS)
    {
        return tight;
    }
    embed_word step = (embed_word)LIMB_BITS << ((bits_ceiling_log(least) + 1u) / 2u);
    step = (step < parts) ? parts : step;
    return ((least + step - 1u) / step) * step;
}

// the modeled word operations of a product on the ladder below the transform: long multiplication's square, and
// Karatsuba's three half products and linear passes
static unsigned long long fermat_ladder_cost(embed_word limbs)
{
    if (limbs < (embed_word)ORIOR_EXACT_KARATSUBA_LIMBS)
    {
        return (unsigned long long)limbs * limbs;
    }
    return (3ULL * fermat_ladder_cost((limbs + 1u) / 2u)) + (8ULL * limbs);
}

static unsigned long long fermat_cost(embed_word limbs, unsigned int *depth);

// the modeled word operations of the transform at a depth. That is three transforms of 2^depth depth / 2 butterflies
// over the words of the inner ring, a few passes each. Then the pointwise products, each at its own best. The code
// never takes a split whose inner ring is no smaller than the ring
static unsigned long long fermat_cost_at(embed_word limbs, unsigned int depth)
{
    const embed_word parts = (embed_word)1u << depth;
    const embed_word inner = fermat_inner_bits((limbs / parts) * LIMB_BITS, depth) / LIMB_BITS;
    if (inner >= limbs)
    {
        return ~0ULL;
    }
    unsigned int inner_depth = 0u;
    const unsigned long long point = fermat_cost(inner, &inner_depth);
    return (6ULL * parts * depth * (inner + 1u)) + (4ULL * parts * (inner + 1u)) + (parts * point);
}

// the cheapest way to multiply in the ring of the given limbs: the depth of the transform, or 0 for the ladder below.
// The code tries depths near the balanced split of sqrt(n) pieces, where the inner ring is near sqrt(n) bits. The own
// recursion of the model is thus a few levels deep
static unsigned long long fermat_cost(embed_word limbs, unsigned int *depth)
{
    unsigned long long best = fermat_ladder_cost(limbs) + (2ULL * limbs);
    *depth = 0u;
    if (limbs <= (embed_word)TRANSFORM_BASE_LIMBS)
    {
        return best;
    }
    const unsigned int balanced = (bits_ceiling_log(limbs * LIMB_BITS) + 1u) / 2u;
    const unsigned int lowest = (balanced > 4u) ? (balanced - 2u) : 2u;
    for (unsigned int trial = lowest; (trial <= (balanced + 1u)) && (((limbs >> trial) << trial) == limbs); trial++)
    {
        const unsigned long long cost = fermat_cost_at(limbs, trial);
        if (cost < best)
        {
            best = cost;
            *depth = trial;
        }
    }
    return best;
}

// the number of pieces that a ring of the given limbs splits into, 2^depth pieces of whole limbs. The cost model
// chooses it. 0 is the ladder below the transform
static unsigned int fermat_depth(embed_word limbs)
{
    unsigned int depth = 0u;
    (void)fermat_cost(limbs, &depth);
    return depth;
}

// Schonhage-Strassen modulo 2^n + 1. The code cuts the value into 2^depth pieces. Powers of psi = 2^(n' / 2^depth)
// weight the pieces. The 2^depth-th power of psi is -1 in the inner ring 2^n' + 1. That turns the cyclic transform into
// the negacyclic product that the outer ring needs.
//
// The transforms multiply point by point, by recursion. The inverse transform, the division by 2^depth and the removal
// of the weights are shifts
static int fermat_transform(embed_u32 *result, const embed_u32 *left, const embed_u32 *right, embed_word limbs,
                            unsigned int depth)
{
    const embed_word count = (embed_word)1u << depth;
    const embed_word piece = limbs / count;
    const embed_word inner_bits = fermat_inner_bits(piece * LIMB_BITS, depth);
    const embed_word inner = inner_bits / LIMB_BITS;
    const embed_word width = inner + 1u;
    const embed_word cycle = 2u * inner_bits;
    const embed_word total = limbs + width + 1u;
    embed_u32 *const workspace = exact_work_taken((2u * count * width) + (4u * width) + (2u * total) + 2u, 1);
    if (workspace == EMBED_NULL)
    {
        return 0;
    }
    embed_u32 *const first = workspace;
    embed_u32 *const second = &workspace[count * width];
    embed_u32 *const scratch = &workspace[2u * count * width];
    embed_u32 *const turned = &scratch[(2u * inner) + 2u];
    embed_u32 *const product = &turned[width];
    embed_u32 *const positive = &product[width];
    embed_u32 *const negative = &positive[total];
    for (embed_word at = 0u; at < count; at++)
    {
        memor.cpy(&(MemoriaCfg){
            .dst = &first[at * width], .src = &left[at * piece], .bytes = piece * EMBED_SIZEOF(embed_u32)});
        memor.cpy(&(MemoriaCfg){
            .dst = &second[at * width], .src = &right[at * piece], .bytes = piece * EMBED_SIZEOF(embed_u32)});
        fermat_shift(&first[at * width], &first[at * width], at * (inner_bits / count), inner, scratch);
        fermat_shift(&second[at * width], &second[at * width], at * (inner_bits / count), inner, scratch);
    }
    fermat_fourier(first, count, depth, inner, (2u * inner_bits) / count, scratch, turned);
    fermat_fourier(second, count, depth, inner, (2u * inner_bits) / count, scratch, turned);
    for (embed_word at = 0u; at < count; at++)
    {
        if (fermat_multiply(product, &first[at * width], &second[at * width], inner) == 0)
        {
            exact_work_released(workspace);
            return 0;
        }
        memor.cpy(&(MemoriaCfg){.dst = &first[at * width], .src = product, .bytes = width * EMBED_SIZEOF(embed_u32)});
    }
    fermat_fourier(first, count, depth, inner, cycle - ((2u * inner_bits) / count), scratch, turned);
    for (embed_word at = 0u; at < count; at++)
    {
        embed_u32 *const coefficient = &first[at * width];
        // divide by 2^depth and unweight by psi^-at in one shift
        const embed_word back = ((2u * cycle) - depth - (at * (inner_bits / count))) % cycle;
        fermat_shift(coefficient, coefficient, back, inner, scratch);
        // above half the ring is a negative coefficient
        const int below_zero = (coefficient[inner] != 0u) || ((coefficient[inner - 1u] >> (LIMB_BITS - 1u)) != 0u);
        if (below_zero)
        {
            fermat_negate(coefficient, inner);
        }
        (void)limbs_accumulate(&(below_zero ? negative : positive)[at * piece], total - (at * piece), coefficient,
                               width);
    }
    // each sum folds into the ring, n bits at a time with signs in turn, because 2^n is -1
    memor.set(&(MemoriaCfg){.dst = result, .bytes = (limbs + 1u) * EMBED_SIZEOF(embed_u32), .val = 0u});
    embed_u32 *const chunk = exact_work_taken(limbs + 1u, 1);
    if (chunk == EMBED_NULL)
    {
        exact_work_released(workspace);
        return 0;
    }
    for (unsigned int sign = 0u; sign < 2u; sign++)
    {
        const embed_u32 *const sum = (sign == 0u) ? positive : negative;
        embed_u32 *const into = exact_work_taken(limbs + 1u, 1);
        if (into == EMBED_NULL)
        {
            exact_work_released(chunk);
            exact_work_released(workspace);
            return 0;
        }
        for (embed_word start = 0u, index = 0u; start < total; start += limbs, index++)
        {
            const embed_word taken = ((total - start) < limbs) ? (total - start) : limbs;
            memor.set(&(MemoriaCfg){.dst = chunk, .bytes = (limbs + 1u) * EMBED_SIZEOF(embed_u32), .val = 0u});
            memor.cpy(&(MemoriaCfg){.dst = chunk, .src = &sum[start], .bytes = taken * EMBED_SIZEOF(embed_u32)});
            if ((index & 1u) == 0u)
            {
                fermat_add(into, into, chunk, limbs);
            }
            else
            {
                fermat_subtract(into, into, chunk, limbs);
            }
        }
        if (sign == 0u)
        {
            memor.cpy(&(MemoriaCfg){.dst = result, .src = into, .bytes = (limbs + 1u) * EMBED_SIZEOF(embed_u32)});
        }
        else
        {
            fermat_subtract(result, result, into, limbs);
        }
        exact_work_released(into);
    }
    exact_work_released(chunk);
    exact_work_released(workspace);
    return 1;
}

// result = left . right modulo 2^n + 1; result is distinct from both
static int fermat_multiply(embed_u32 *result, const embed_u32 *left, const embed_u32 *right, embed_word limbs)
{
    if ((left[limbs] != 0u) || (right[limbs] != 0u))
    {
        // 2^n is -1
        memor.cpy(&(MemoriaCfg){
            .dst = result, .src = (left[limbs] != 0u) ? right : left, .bytes = (limbs + 1u) * EMBED_SIZEOF(embed_u32)});
        if ((left[limbs] != 0u) && (right[limbs] != 0u))
        {
            memor.set(&(MemoriaCfg){.dst = result, .bytes = (limbs + 1u) * EMBED_SIZEOF(embed_u32), .val = 0u});
            result[0] = 1u;
            return 1;
        }
        fermat_negate(result, limbs);
        return 1;
    }
    const unsigned int depth = fermat_depth(limbs);
    if (depth < 2u)
    {
        embed_u32 *const product = exact_work_taken((2u * limbs) + 1u, 1);
        if ((product == EMBED_NULL) || (limbs_product(product, left, limbs, right, limbs) == 0))
        {
            exact_work_released(product);
            return 0;
        }
        memor.cpy(&(MemoriaCfg){.dst = result, .src = product, .bytes = limbs * EMBED_SIZEOF(embed_u32)});
        result[limbs] = 0u;
        fermat_subtract(result, result, &product[limbs], limbs);
        exact_work_released(product);
        return 1;
    }
    return fermat_transform(result, left, right, limbs, depth);
}

// the product of used limbs by the transform, into wide (left_used + right_used limbs). 0 when the allocation of the
// workspace fails
int transform_product(embed_u32 *wide, const embed_u32 *left, embed_word left_used, const embed_u32 *right,
                      embed_word right_used)
{
    const embed_word bits = (left_used + right_used) * LIMB_BITS;
    const embed_word step = (embed_word)LIMB_BITS << ((bits_ceiling_log(bits) + 1u) / 2u);
    const embed_word limbs = (((bits + step - 1u) / step) * step) / LIMB_BITS;
    embed_u32 *const workspace = exact_work_taken(3u * (limbs + 1u), 1);
    if (workspace == EMBED_NULL)
    {
        return 0;
    }
    embed_u32 *const first = workspace;
    embed_u32 *const second = &workspace[limbs + 1u];
    embed_u32 *const product = &workspace[2u * (limbs + 1u)];
    memor.cpy(&(MemoriaCfg){.dst = first, .src = left, .bytes = left_used * EMBED_SIZEOF(embed_u32)});
    memor.cpy(&(MemoriaCfg){.dst = second, .src = right, .bytes = right_used * EMBED_SIZEOF(embed_u32)});
    // the product is below 2^bits <= 2^n. The ring leaves it whole
    const int product_ok = fermat_multiply(product, first, second, limbs);
    if (product_ok != 0)
    {
        memor.cpy(
            &(MemoriaCfg){.dst = wide, .src = product, .bytes = (left_used + right_used) * EMBED_SIZEOF(embed_u32)});
    }
    exact_work_released(workspace);
    return product_ok;
}

// the product by the rung of the ladder that the operands reach, or by the transform alone when the caller asks for it.
// A rung that cannot allocate its workspace steps down to the rung below. Long multiplication needs no workspace
static OriorExactStatus exact_multiply_by(const OriorExactInteger *left, const OriorExactInteger *right,
                                          OriorExactInteger *result, int transform_only)
{
    if ((left->sign == 0) || (right->sign == 0))
    {
        orior_exact_zero(result);
        return ORIOR_EXACT_OK;
    }

    // A factor with n used limbs is at least 2^(32 * (n - 1)). The product of factors with n and m used limbs
    // is at least 2^(32 * (n + m - 2)). Where n + m passes the width by more than one limb, that
    // product already overruns, and the call multiplies nothing.
    const embed_word left_used = magnitude_used(left->limb);
    const embed_word right_used = magnitude_used(right->limb);
    const embed_word range = left_used + right_used;
    if (range > (EXACT_LIMBS + 1u))
    {
        return ORIOR_EXACT_WILL_NOT_FIT;
    }
    // The product is below 2^(32 * range) and occupies at max `range` limbs, at max one past the
    // width. An overrun shows in that extra limb, and the accumulator retains it instead of wrapping
    // it away.
    EXACT_SCRATCH(wide, EXACT_LIMBS + 1u);
    if (!EXACT_SCRATCH_VALID(wide))
    {
        return ORIOR_EXACT_WILL_NOT_FIT;
    }
    const embed_word shorter = (left_used < right_used) ? left_used : right_used;
    int ok = 0;
    if ((transform_only != 0) || (shorter >= (embed_word)ORIOR_EXACT_TRANSFORM_LIMBS))
    {
        ok = transform_product(wide, left->limb, left_used, right->limb, right_used);
    }
    if ((ok == 0) && (transform_only == 0))
    {
        ok = limbs_product(wide, left->limb, left_used, right->limb, right_used);
        if (ok == 0)
        {
            limbs_long_product(wide, left->limb, left_used, right->limb, right_used);
            ok = 1;
        }
    }
    OriorExactStatus status = ORIOR_EXACT_OK;
    if ((ok == 0) || ((range > EXACT_LIMBS) && (wide[EXACT_LIMBS] != 0u)))
    {
        status = ORIOR_EXACT_WILL_NOT_FIT;
    }
    else
    {
        // Written only now, and the sign taken first, since `result` may be either factor.
        const embed_i32 sign = (left->sign == right->sign) ? 1 : -1;
        const embed_word range_used = (range < EXACT_LIMBS) ? range : EXACT_LIMBS;
        memor.cpy(&(MemoriaCfg){.dst = result->limb, .src = wide, .bytes = range_used * EMBED_SIZEOF(embed_u32)});
        memor.set(&(MemoriaCfg){.dst = &result->limb[range_used],
                                .bytes = (EXACT_LIMBS - range_used) * EMBED_SIZEOF(embed_u32),
                                .val = 0u});
        settle_sign(result, sign);
    }
    EXACT_SCRATCH_RELEASE(wide);
    return status;
}

OriorExactStatus orior_exact_multiply_transform(const OriorExactInteger *left, const OriorExactInteger *right,
                                                OriorExactInteger *result)
{
    return exact_multiply_by(left, right, result, 1);
}

OriorExactStatus orior_exact_multiply(const OriorExactInteger *left, const OriorExactInteger *right,
                                      OriorExactInteger *result)
{
    return exact_multiply_by(left, right, result, 0);
}
