// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
/**
 * @file torus_fields_vectors.c
 * @brief The vectors of the ring, their operators and the fields that the programs start from.
 *
 * @note torus_fields.c holds the integers, the polynomials, the ratios and the scalars that these use.
 */
#include "torus_fields_internal.h"

/* ---------------------------------------------------------------- vector fields */

void vec_free(TorusVector *vector)
{
    for (unsigned axis = 0u; axis < TORUS_AXES; axis += 1u)
    {
        scalar_free(&vector->axis[axis]);
    }
}

void vec_zero(TorusVector *vector)
{
    for (unsigned axis = 0u; axis < TORUS_AXES; axis += 1u)
    {
        scalar_zero(&vector->axis[axis]);
    }
}

void vec_copy(const TorusVector *source, TorusVector *copy)
{
    for (unsigned axis = 0u; axis < TORUS_AXES; axis += 1u)
    {
        scalar_copy(&source->axis[axis], &copy->axis[axis]);
    }
}

void vec_add(const TorusVector *left, const TorusVector *right, TorusVector *sum)
{
    for (unsigned axis = 0u; axis < TORUS_AXES; axis += 1u)
    {
        scalar_add(&left->axis[axis], &right->axis[axis], &sum->axis[axis]);
    }
}

void vec_sub(const TorusVector *left, const TorusVector *right, TorusVector *difference)
{
    for (unsigned axis = 0u; axis < TORUS_AXES; axis += 1u)
    {
        scalar_sub(&left->axis[axis], &right->axis[axis], &difference->axis[axis]);
    }
}

void vec_scale(const TorusVector *vector, embed_i64 numerator, embed_i64 denominator, TorusVector *result)
{
    for (unsigned axis = 0u; axis < TORUS_AXES; axis += 1u)
    {
        scalar_scale(&vector->axis[axis], numerator, denominator, &result->axis[axis]);
    }
}

void vec_times(const TorusVector *vector, const RingRatio *ratio, TorusVector *result)
{
    for (unsigned axis = 0u; axis < TORUS_AXES; axis += 1u)
    {
        scalar_times(&vector->axis[axis], ratio, &result->axis[axis]);
    }
}

int vec_is_zero(const TorusVector *vector)
{
    for (unsigned axis = 0u; axis < TORUS_AXES; axis += 1u)
    {
        if (!scalar_is_zero(&vector->axis[axis]))
        {
            return 0;
        }
    }
    return 1;
}

int vec_equal(const TorusVector *left, const TorusVector *right)
{
    for (unsigned axis = 0u; axis < TORUS_AXES; axis += 1u)
    {
        if (!scalar_equal(&left->axis[axis], &right->axis[axis]))
        {
            return 0;
        }
    }
    return 1;
}

void vec_laplacian(const TorusVector *vector, TorusVector *result)
{
    for (unsigned axis = 0u; axis < TORUS_AXES; axis += 1u)
    {
        scalar_laplacian(&vector->axis[axis], &result->axis[axis]);
    }
}

/**
 * @brief Adds a field into a running sum, and frees the field.
 *
 * @param[in,out] total The running sum [BORROWS].
 * @param[in,out] term  The field to add. This frees it [OWNS].
 */
static void scalar_accumulate(TorusScalar *total, TorusScalar *term)
{
    TorusScalar sum;
    scalar_add(total, term, &sum);
    scalar_free(total);
    scalar_free(term);
    *total = sum;
}

/**
 * @brief Adds a vector field into a running sum, and frees the field.
 *
 * @param[in,out] total The running sum [BORROWS].
 * @param[in,out] term  The field to add. This frees it [OWNS].
 */
static void vec_accumulate(TorusVector *total, TorusVector *term)
{
    for (unsigned axis = 0u; axis < TORUS_AXES; axis += 1u)
    {
        scalar_accumulate(&total->axis[axis], &term->axis[axis]);
    }
}

void divergence(const TorusVector *vector, TorusScalar *result)
{
    scalar_zero(result);
    for (unsigned axis = 0u; axis < TORUS_AXES; axis += 1u)
    {
        TorusScalar term;
        scalar_derivative(&vector->axis[axis], axis, &term);
        scalar_accumulate(result, &term);
    }
}

void gradient(const TorusScalar *scalar, TorusVector *result)
{
    for (unsigned axis = 0u; axis < TORUS_AXES; axis += 1u)
    {
        scalar_derivative(scalar, axis, &result->axis[axis]);
    }
}

void curl(const TorusVector *vector, TorusVector *result)
{
    // Component c is d_first v_second - d_second v_first, with (c, first, second) a cyclic order of the axes.
    static const unsigned first_of[TORUS_AXES] = {1u, 2u, 0u};
    static const unsigned second_of[TORUS_AXES] = {2u, 0u, 1u};
    for (unsigned axis = 0u; axis < TORUS_AXES; axis += 1u)
    {
        TorusScalar plus;
        TorusScalar minus;
        scalar_derivative(&vector->axis[second_of[axis]], first_of[axis], &plus);
        scalar_derivative(&vector->axis[first_of[axis]], second_of[axis], &minus);
        scalar_sub(&plus, &minus, &result->axis[axis]);
        scalar_free(&plus);
        scalar_free(&minus);
    }
}

void advect(const TorusVector *carrier, const TorusVector *carried, TorusVector *result)
{
    for (unsigned axis = 0u; axis < TORUS_AXES; axis += 1u)
    {
        scalar_zero(&result->axis[axis]);
        for (unsigned along = 0u; along < TORUS_AXES; along += 1u)
        {
            TorusScalar slope;
            scalar_derivative(&carried->axis[axis], along, &slope);
            TorusScalar term;
            scalar_mul(&carrier->axis[along], &slope, &term);
            scalar_free(&slope);
            scalar_accumulate(&result->axis[axis], &term);
        }
    }
}

void dot(const TorusVector *left, const TorusVector *right, TorusScalar *result)
{
    scalar_zero(result);
    for (unsigned axis = 0u; axis < TORUS_AXES; axis += 1u)
    {
        TorusScalar term;
        scalar_mul(&left->axis[axis], &right->axis[axis], &term);
        scalar_accumulate(result, &term);
    }
}

/**
 * @brief The order of two modes in a list, for qsort.
 *
 * @param[in] left  First mode [BORROWS].
 * @param[in] right Second mode [BORROWS].
 * @return          -1, 0 or 1.
 */
static int list_order(const void *left, const void *right)
{
    return mode_compare((const embed_i32 *)left, (const embed_i32 *)right);
}

void modes_of(const TorusVector *vector, ModeList *list)
{
    embed_word total = 0u;
    for (unsigned axis = 0u; axis < TORUS_AXES; axis += 1u)
    {
        total += vector->axis[axis].count;
    }
    // The modes last past this call until the caller gives them back. No call below the caller holds that life: the
    // persistent tier
    list->modes = (total > 0u) ? (embed_i32(*)[TORUS_AXES])ring_memory(
                                     platform_cell_taken(total * EMBED_SIZEOF(*list->modes),
                                                         platform_place_g_program_owner, PLATFORM_TIER_PERSISTENT))
                               : EMBED_NULL;
    embed_word made = 0u;
    for (unsigned axis = 0u; axis < TORUS_AXES; axis += 1u)
    {
        for (embed_word at = 0u; at < vector->axis[axis].count; at += 1u)
        {
            EMBED_CALL(memor.cpy, MemoriaCfg, .dst = list->modes[made], .src = vector->axis[axis].entries[at].mode,
                       .bytes = EMBED_SIZEOF(embed_i32) * TORUS_AXES);
            made += 1u;
        }
    }
    if (made > 1u)
    {
        {
            // the sort of MMgr, a merge through a temporary cell of every element
            void *const sort_scratch = platform_cell_taken((unsigned long long)(made) * (EMBED_SIZEOF(*list->modes)),
                                                           platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
            if (sort_scratch == EMBED_NULL)
            {
                platform_terminal_write(1, "the pool refused the cell of a sort\n", 36ULL);
                platform_process_ended(1);
            }
            (void)EMBED_CALL(memor.sort, MemoriaCfg, .dst = list->modes, .bytes = EMBED_SIZEOF(*list->modes),
                             .scratch = sort_scratch, .count = made, .order = list_order);
            platform_cell_released(sort_scratch, platform_place_g_program_owner);
        }
    }
    embed_word retained = 0u;
    for (embed_word at = 0u; at < made; at += 1u)
    {
        if ((retained == 0u) || (mode_compare(list->modes[retained - 1u], list->modes[at]) != 0))
        {
            EMBED_CALL(memor.move_down, MemoriaCfg, .dst = list->modes[retained], .src = list->modes[at],
                       .bytes = EMBED_SIZEOF(embed_i32) * TORUS_AXES);
            retained += 1u;
        }
    }
    list->count = retained;
}

/** @brief The three components of a field over one common denominator, before any normal form. */
typedef struct
{
    TorusScalar axis[TORUS_AXES]; /**< The numerators, each over the common denominator. */
    OriorExactInteger common;     /**< The common denominator. */
} CommonNumerators;

/**
 * @brief The three components brought to one denominator: their polynomials scaled, and that denominator.
 *
 * @param[in]  vector The field [BORROWS].
 * @param[out] result The numerators and the common denominator [BORROWS].
 */
static void common_numerators(const TorusVector *vector, CommonNumerators *result)
{
    big_lcm(&vector->axis[0].denominator, &vector->axis[1].denominator, &result->common);
    big_lcm(&result->common, &vector->axis[2].denominator, &result->common);
    for (unsigned axis = 0u; axis < TORUS_AXES; axis += 1u)
    {
        OriorExactInteger factor;
        big_div_exact(&result->common, &vector->axis[axis].denominator, &factor);
        scalar_begin(&result->axis[axis]);
        scalar_reserve(&result->axis[axis], vector->axis[axis].count);
        for (embed_word at = 0u; at < vector->axis[axis].count; at += 1u)
        {
            PiPoly poly;
            poly_scale_big(&vector->axis[axis].entries[at].poly, &factor, &poly);
            scalar_push(&result->axis[axis], vector->axis[axis].entries[at].mode, &poly);
        }
    }
}

/**
 * @brief Frees the numerators of common_numerators.
 *
 * @param[in,out] numerators The numerators [BORROWS].
 */
static void common_free(CommonNumerators *numerators)
{
    for (unsigned axis = 0u; axis < TORUS_AXES; axis += 1u)
    {
        scalar_free(&numerators->axis[axis]);
    }
}

/**
 * @brief The polynomial of a numerator at a mode, or the empty polynomial where it has none.
 *
 * @param[in] numerators The numerators [BORROWS].
 * @param[in] axis       The axis.
 * @param[in] mode       The mode [BORROWS].
 * @return               The polynomial [BORROWS].
 */
static const PiPoly *numerator_at(const CommonNumerators *numerators, unsigned axis, const embed_i32 mode[TORUS_AXES])
{
    static const PiPoly nothing = {EMBED_NULL, 0u, 0u};
    const ModeEntry *const entry = scalar_find(&numerators->axis[axis], mode);
    return (entry != EMBED_NULL) ? &entry->poly : &nothing;
}

/**
 * @brief The least common multiple of |k|^2 over the nonzero modes: the one integer that each projection divides by.
 *
 * @param[in]  list     The modes [BORROWS].
 * @param[out] multiple The multiple [BORROWS].
 */
static void norm_multiple(const ModeList *list, OriorExactInteger *multiple)
{
    big_set(multiple, 1);
    for (embed_word at = 0u; at < list->count; at += 1u)
    {
        const embed_i64 norm = norm_of(list->modes[at]);
        if (norm != 0)
        {
            OriorExactInteger value;
            big_set(&value, norm);
            big_lcm(multiple, &value, multiple);
        }
    }
}

/**
 * @brief The sum over the axes of k_axis times a polynomial of each axis.
 *
 * @param[in]  parts The three polynomials [BORROWS].
 * @param[in]  mode  The mode k [BORROWS].
 * @param[out] along The sum [BORROWS].
 */
static void along_mode(const PiPoly *const parts[TORUS_AXES], const embed_i32 mode[TORUS_AXES], PiPoly *along)
{
    poly_empty(along);
    for (unsigned axis = 0u; axis < TORUS_AXES; axis += 1u)
    {
        PiPoly scaled;
        poly_scale(parts[axis], mode[axis], &scaled);
        PiPoly sum;
        poly_add(along, &scaled, &sum);
        poly_free(along);
        poly_free(&scaled);
        *along = sum;
    }
}

void leray(const TorusVector *vector, TorusVector *result)
{
    CommonNumerators numerators;
    common_numerators(vector, &numerators);
    ModeList list;
    modes_of(vector, &list);
    OriorExactInteger multiple;
    norm_multiple(&list, &multiple);
    for (unsigned axis = 0u; axis < TORUS_AXES; axis += 1u)
    {
        scalar_begin(&result->axis[axis]);
        scalar_reserve(&result->axis[axis], list.count);
    }
    for (embed_word at = 0u; at < list.count; at += 1u)
    {
        const embed_i32 *const mode = list.modes[at];
        const embed_i64 norm = norm_of(mode);
        const PiPoly *const parts[TORUS_AXES] = {numerator_at(&numerators, 0u, mode),
                                                 numerator_at(&numerators, 1u, mode),
                                                 numerator_at(&numerators, 2u, mode)};
        if (norm == 0)
        {
            for (unsigned axis = 0u; axis < TORUS_AXES; axis += 1u)
            {
                PiPoly poly;
                poly_scale_big(parts[axis], &multiple, &poly);
                scalar_push(&result->axis[axis], mode, &poly);
            }
            continue;
        }
        PiPoly along;
        along_mode(parts, mode, &along);
        OriorExactInteger norm_value;
        big_set(&norm_value, norm);
        OriorExactInteger share;
        big_div_exact(&multiple, &norm_value, &share);
        for (unsigned axis = 0u; axis < TORUS_AXES; axis += 1u)
        {
            PiPoly retained;
            poly_scale_big(parts[axis], &multiple, &retained);
            OriorExactInteger factor;
            big_mul_small(&share, mode[axis], &factor);
            PiPoly removed;
            poly_scale_big(&along, &factor, &removed);
            poly_negate(&removed);
            PiPoly poly;
            poly_add(&retained, &removed, &poly);
            poly_free(&retained);
            poly_free(&removed);
            scalar_push(&result->axis[axis], mode, &poly);
        }
        poly_free(&along);
    }
    OriorExactInteger denominator;
    big_mul(&numerators.common, &multiple, &denominator);
    for (unsigned axis = 0u; axis < TORUS_AXES; axis += 1u)
    {
        scalar_finish(&result->axis[axis], &denominator);
    }
    platform_cell_released(list.modes, platform_place_g_program_owner);
    common_free(&numerators);
}

void pressure_of(const TorusVector *nonlinear, TorusScalar *result)
{
    CommonNumerators numerators;
    common_numerators(nonlinear, &numerators);
    ModeList list;
    modes_of(nonlinear, &list);
    OriorExactInteger multiple;
    norm_multiple(&list, &multiple);
    PiPoly inverse_pi;
    poly_term(&inverse_pi, -1, 0, 1);
    scalar_begin(result);
    scalar_reserve(result, list.count);
    for (embed_word at = 0u; at < list.count; at += 1u)
    {
        const embed_i32 *const mode = list.modes[at];
        const embed_i64 norm = norm_of(mode);
        if (norm == 0)
        {
            continue;
        }
        const PiPoly *const parts[TORUS_AXES] = {numerator_at(&numerators, 0u, mode),
                                                 numerator_at(&numerators, 1u, mode),
                                                 numerator_at(&numerators, 2u, mode)};
        PiPoly along;
        along_mode(parts, mode, &along);
        OriorExactInteger norm_value;
        big_set(&norm_value, norm);
        OriorExactInteger share;
        big_div_exact(&multiple, &norm_value, &share);
        PiPoly scaled;
        poly_scale_big(&along, &share, &scaled);
        PiPoly poly;
        poly_mul(&scaled, &inverse_pi, &poly);
        poly_free(&along);
        poly_free(&scaled);
        scalar_push(result, mode, &poly);
    }
    OriorExactInteger denominator;
    big_mul_small(&numerators.common, 2, &denominator);
    big_mul(&denominator, &multiple, &denominator);
    scalar_finish(result, &denominator);
    poly_free(&inverse_pi);
    platform_cell_released(list.modes, platform_place_g_program_owner);
    common_free(&numerators);
}

void biot_savart(const TorusVector *vorticity, TorusVector *result)
{
    CommonNumerators numerators;
    common_numerators(vorticity, &numerators);
    ModeList list;
    modes_of(vorticity, &list);
    OriorExactInteger multiple;
    norm_multiple(&list, &multiple);
    PiPoly inverse_pi;
    poly_term(&inverse_pi, -1, 0, 1);
    for (unsigned axis = 0u; axis < TORUS_AXES; axis += 1u)
    {
        scalar_begin(&result->axis[axis]);
        scalar_reserve(&result->axis[axis], list.count);
    }
    // Component c of k x w is k_first w_second - k_second w_first, with (c, first, second) a cyclic order.
    static const unsigned first_of[TORUS_AXES] = {1u, 2u, 0u};
    static const unsigned second_of[TORUS_AXES] = {2u, 0u, 1u};
    for (embed_word at = 0u; at < list.count; at += 1u)
    {
        const embed_i32 *const mode = list.modes[at];
        const embed_i64 norm = norm_of(mode);
        if (norm == 0)
        {
            continue;
        }
        OriorExactInteger norm_value;
        big_set(&norm_value, norm);
        OriorExactInteger share;
        big_div_exact(&multiple, &norm_value, &share);
        for (unsigned axis = 0u; axis < TORUS_AXES; axis += 1u)
        {
            const unsigned first = first_of[axis];
            const unsigned second = second_of[axis];
            PiPoly plus;
            PiPoly minus;
            poly_scale(numerator_at(&numerators, second, mode), mode[first], &plus);
            poly_scale(numerator_at(&numerators, first, mode), mode[second], &minus);
            poly_negate(&minus);
            PiPoly cross;
            poly_add(&plus, &minus, &cross);
            poly_free(&plus);
            poly_free(&minus);
            PiPoly scaled;
            poly_scale_big(&cross, &share, &scaled);
            PiPoly poly;
            poly_mul(&scaled, &inverse_pi, &poly);
            poly_free(&cross);
            poly_free(&scaled);
            scalar_push(&result->axis[axis], mode, &poly);
        }
    }
    OriorExactInteger denominator;
    big_mul_small(&numerators.common, 2, &denominator);
    big_mul(&denominator, &multiple, &denominator);
    for (unsigned axis = 0u; axis < TORUS_AXES; axis += 1u)
    {
        scalar_finish(&result->axis[axis], &denominator);
    }
    poly_free(&inverse_pi);
    platform_cell_released(list.modes, platform_place_g_program_owner);
    common_free(&numerators);
}

void parseval(const TorusVector *left, const TorusVector *right, RingRatio *result)
{
    RingRatio total;
    PiPoly nothing;
    poly_empty(&nothing);
    OriorExactInteger one;
    big_set(&one, 1);
    ratio_make(&total, &nothing, &one);
    for (unsigned axis = 0u; axis < TORUS_AXES; axis += 1u)
    {
        PiPoly piece;
        poly_empty(&piece);
        for (embed_word at = 0u; at < left->axis[axis].count; at += 1u)
        {
            const ModeEntry *const other = scalar_find(&right->axis[axis], left->axis[axis].entries[at].mode);
            if (other == EMBED_NULL)
            {
                continue;
            }
            PiPoly conjugate;
            poly_conj(&other->poly, &conjugate);
            PiPoly product;
            poly_mul(&left->axis[axis].entries[at].poly, &conjugate, &product);
            PiPoly sum;
            poly_add(&piece, &product, &sum);
            poly_free(&conjugate);
            poly_free(&product);
            poly_free(&piece);
            piece = sum;
        }
        OriorExactInteger denominator;
        big_mul(&left->axis[axis].denominator, &right->axis[axis].denominator, &denominator);
        RingRatio part;
        ratio_make(&part, &piece, &denominator);
        RingRatio sum;
        ratio_add(&total, &part, &sum);
        ratio_free(&total);
        ratio_free(&part);
        total = sum;
    }
    ratio_real_part(&total, result);
    ratio_free(&total);
}

int is_real_field(const TorusVector *vector)
{
    for (unsigned axis = 0u; axis < TORUS_AXES; axis += 1u)
    {
        const TorusScalar *const scalar = &vector->axis[axis];
        for (embed_word at = 0u; at < scalar->count; at += 1u)
        {
            embed_i32 mirror[TORUS_AXES];
            for (unsigned index = 0u; index < TORUS_AXES; index += 1u)
            {
                mirror[index] = -scalar->entries[at].mode[index];
            }
            const ModeEntry *const other = scalar_find(scalar, mirror);
            if (other == EMBED_NULL)
            {
                return 0;
            }
            PiPoly conjugate;
            poly_conj(&scalar->entries[at].poly, &conjugate);
            const int same = poly_equal(&other->poly, &conjugate);
            poly_free(&conjugate);
            if (!same)
            {
                return 0;
            }
        }
    }
    return 1;
}

/* ---------------------------------------------------------------- the recurrences */

embed_i64 binomial(embed_i64 row, embed_i64 column)
{
    embed_i64 result = 1;
    for (embed_i64 index = 0; index < column; index += 1)
    {
        result = (result * (row - index)) / (index + 1);
    }
    return result;
}

/**
 * @brief nu times a field, nu as a numerator at decimal places.
 *
 * @param[in]  vector    The field [BORROWS].
 * @param[in]  viscosity The viscosity.
 * @param[out] result    The product [BORROWS].
 */
static void viscous(const TorusVector *vector, Viscosity viscosity, TorusVector *result)
{
    embed_i64 scale = 1;
    for (embed_u32 place = 0u; place < viscosity.places; place += 1u)
    {
        scale *= 10;
    }
    vec_scale(vector, viscosity.numerator, scale, result);
}

/**
 * @brief The sum over the splits of C(step, split) times the advection of two coefficient lists.
 *
 * @param[in]  first  The coefficients of the carrier [BORROWS].
 * @param[in]  second The coefficients that the carrier moves [BORROWS].
 * @param[in]  step   The order.
 * @param[out] result The sum of C(step, split) advect(first[split], second[step - split]) [BORROWS].
 */
static void nonlinear_sum(const TorusVector *first, const TorusVector *second, unsigned step, TorusVector *result)
{
    vec_zero(result);
    for (unsigned split = 0u; split <= step; split += 1u)
    {
        TorusVector term;
        advect(&first[split], &second[step - split], &term);
        TorusVector scaled;
        vec_scale(&term, binomial(step, split), 1, &scaled);
        vec_free(&term);
        vec_accumulate(result, &scaled);
    }
}

void taylor_velocity(const TorusVector *datum, Viscosity viscosity, unsigned order, TorusVector *velocities,
                     TorusScalar *pressures)
{
    vec_copy(datum, &velocities[0]);
    for (unsigned step = 0u; step < order; step += 1u)
    {
        TorusVector nonlinear;
        nonlinear_sum(velocities, velocities, step, &nonlinear);
        if (pressures != EMBED_NULL)
        {
            pressure_of(&nonlinear, &pressures[step]);
        }
        TorusVector laplacian;
        vec_laplacian(&velocities[step], &laplacian);
        TorusVector diffusion;
        viscous(&laplacian, viscosity, &diffusion);
        TorusVector projected;
        leray(&nonlinear, &projected);
        vec_sub(&diffusion, &projected, &velocities[step + 1u]);
        vec_free(&nonlinear);
        vec_free(&laplacian);
        vec_free(&diffusion);
        vec_free(&projected);
    }
}

void taylor_vorticity(const TorusVector *datum_vorticity, Viscosity viscosity, unsigned order, int stretch_term,
                      TorusVector *vorticities)
{
    vec_copy(datum_vorticity, &vorticities[0]);
    for (unsigned step = 0u; step < order; step += 1u)
    {
        TorusVector transport;
        vec_zero(&transport);
        for (unsigned split = 0u; split <= step; split += 1u)
        {
            TorusVector carrier;
            TorusVector carried;
            biot_savart(&vorticities[split], &carrier);
            biot_savart(&vorticities[step - split], &carried);
            TorusVector term;
            advect(&carrier, &vorticities[step - split], &term);
            if (stretch_term)
            {
                TorusVector stretched;
                advect(&vorticities[split], &carried, &stretched);
                TorusVector difference;
                vec_sub(&term, &stretched, &difference);
                vec_free(&term);
                vec_free(&stretched);
                term = difference;
            }
            TorusVector scaled;
            vec_scale(&term, binomial(step, split), 1, &scaled);
            vec_free(&term);
            vec_free(&carrier);
            vec_free(&carried);
            vec_accumulate(&transport, &scaled);
        }
        TorusVector laplacian;
        vec_laplacian(&vorticities[step], &laplacian);
        TorusVector diffusion;
        viscous(&laplacian, viscosity, &diffusion);
        vec_sub(&diffusion, &transport, &vorticities[step + 1u]);
        vec_free(&transport);
        vec_free(&laplacian);
        vec_free(&diffusion);
    }
}

void residual(const TorusVector *velocities, const TorusScalar *pressures, Viscosity viscosity, unsigned step,
              TorusVector *result)
{
    TorusVector nonlinear;
    nonlinear_sum(velocities, velocities, step, &nonlinear);
    TorusVector total;
    vec_add(&velocities[step + 1u], &nonlinear, &total);
    TorusVector laplacian;
    vec_laplacian(&velocities[step], &laplacian);
    TorusVector diffusion;
    viscous(&laplacian, viscosity, &diffusion);
    TorusVector less;
    vec_sub(&total, &diffusion, &less);
    TorusVector slope;
    gradient(&pressures[step], &slope);
    vec_add(&less, &slope, result);
    vec_free(&nonlinear);
    vec_free(&total);
    vec_free(&laplacian);
    vec_free(&diffusion);
    vec_free(&less);
    vec_free(&slope);
}

/* ---------------------------------------------------------------- data */

/**
 * @brief The field of two modes, k and -k, each with one constant coefficient.
 *
 * @param[in]  mode        The mode k [BORROWS].
 * @param[in]  plus_real   The real part at k.
 * @param[in]  plus_imag   The imaginary part at k.
 * @param[in]  minus_real  The real part at -k.
 * @param[in]  minus_imag  The imaginary part at -k.
 * @param[in]  denominator The denominator.
 * @param[out] scalar      The field [BORROWS].
 */
static void mode_pair(const embed_i32 mode[TORUS_AXES], embed_i64 plus_real, embed_i64 plus_imag, embed_i64 minus_real,
                      embed_i64 minus_imag, embed_i64 denominator, TorusScalar *scalar)
{
    embed_i32 mirror[TORUS_AXES];
    for (unsigned axis = 0u; axis < TORUS_AXES; axis += 1u)
    {
        mirror[axis] = -mode[axis];
    }
    scalar_begin(scalar);
    scalar_reserve(scalar, 2u);
    PiPoly plus;
    PiPoly minus;
    poly_term(&plus, 0, plus_real, plus_imag);
    poly_term(&minus, 0, minus_real, minus_imag);
    scalar_push(scalar, mode, &plus);
    scalar_push(scalar, mirror, &minus);
    OriorExactInteger value;
    big_set(&value, denominator);
    scalar_finish(scalar, &value);
}

/**
 * @brief The unit mode along an axis.
 *
 * @param[in]  axis The axis.
 * @param[out] mode The mode [BORROWS].
 */
static void unit_mode(unsigned axis, embed_i32 mode[TORUS_AXES])
{
    for (unsigned index = 0u; index < TORUS_AXES; index += 1u)
    {
        mode[index] = (index == axis) ? 1 : 0;
    }
}

void sine(unsigned axis, embed_i64 numerator, embed_i64 denominator, TorusScalar *scalar)
{
    embed_i32 mode[TORUS_AXES];
    unit_mode(axis, mode);
    mode_pair(mode, 0, -numerator, 0, numerator, 2 * denominator, scalar);
}

void harmonic(const embed_i32 mode[TORUS_AXES], embed_i64 numerator, embed_i64 denominator, TorusScalar *scalar)
{
    mode_pair(mode, numerator, 0, numerator, 0, 2 * denominator, scalar);
}

void cosine(unsigned axis, embed_i64 numerator, embed_i64 denominator, TorusScalar *scalar)
{
    embed_i32 mode[TORUS_AXES];
    unit_mode(axis, mode);
    harmonic(mode, numerator, denominator, scalar);
}

/**
 * @brief The sum of a sine and a cosine, into one component.
 *
 * @param[in]  sine_axis   The axis of the sine.
 * @param[in]  sine_top    The numerator of the amplitude of the sine.
 * @param[in]  sine_under  The denominator of the amplitude of the sine.
 * @param[in]  cosine_axis The axis of the cosine.
 * @param[in]  cosine_top  The numerator of the amplitude of the cosine.
 * @param[in]  cosine_under The denominator of the amplitude of the cosine.
 * @param[out] scalar      The sum [BORROWS].
 */
static void sine_plus_cosine(unsigned sine_axis, embed_i64 sine_top, embed_i64 sine_under, unsigned cosine_axis,
                             embed_i64 cosine_top, embed_i64 cosine_under, TorusScalar *scalar)
{
    TorusScalar first;
    TorusScalar second;
    sine(sine_axis, sine_top, sine_under, &first);
    cosine(cosine_axis, cosine_top, cosine_under, &second);
    scalar_add(&first, &second, scalar);
    scalar_free(&first);
    scalar_free(&second);
}

void abc_field_fraction(embed_i64 top_a, embed_i64 under_a, embed_i64 amplitude_b, embed_i64 amplitude_c,
                        TorusVector *vector)
{
    sine_plus_cosine(2u, top_a, under_a, 1u, amplitude_c, 1, &vector->axis[0]);
    sine_plus_cosine(0u, amplitude_b, 1, 2u, top_a, under_a, &vector->axis[1]);
    sine_plus_cosine(1u, amplitude_c, 1, 0u, amplitude_b, 1, &vector->axis[2]);
}

void abc_field(embed_i64 amplitude_a, embed_i64 amplitude_b, embed_i64 amplitude_c, TorusVector *vector)
{
    abc_field_fraction(amplitude_a, 1, amplitude_b, amplitude_c, vector);
}

void generic_field(TorusVector *vector)
{
    generic_field_fraction(1, 1, vector);
}

void generic_field_fraction(embed_i64 top, embed_i64 under, TorusVector *vector)
{
    TorusScalar first;
    TorusScalar second;
    sine(1u, top, under, &first);
    sine(2u, 1, 1, &second);
    scalar_add(&first, &second, &vector->axis[0]);
    scalar_free(&first);
    scalar_free(&second);
    sine(2u, 1, 1, &vector->axis[1]);
    sine(0u, 1, 1, &vector->axis[2]);
}

void vec_stretched(const TorusVector *vector, embed_i32 factor, TorusVector *result)
{
    for (unsigned axis = 0u; axis < TORUS_AXES; axis += 1u)
    {
        const TorusScalar *const scalar = &vector->axis[axis];
        scalar_begin(&result->axis[axis]);
        scalar_reserve(&result->axis[axis], scalar->count);
        for (embed_word at = 0u; at < scalar->count; at += 1u)
        {
            embed_i32 mode[TORUS_AXES];
            for (unsigned index = 0u; index < TORUS_AXES; index += 1u)
            {
                mode[index] = factor * scalar->entries[at].mode[index];
            }
            PiPoly poly;
            poly_scale(&scalar->entries[at].poly, factor, &poly);
            scalar_push(&result->axis[axis], mode, &poly);
        }
        scalar_finish(&result->axis[axis], &scalar->denominator);
    }
}

/* ---------------------------------------------------------------- the box horizon */

/**
 * @brief The largest |k_axis| of a mode, its |k|_inf.
 *
 * @param[in] mode The mode [BORROWS].
 * @return         The value.
 */
static embed_i64 box_size(const embed_i32 mode[TORUS_AXES])
{
    embed_i64 largest = 0;
    for (unsigned axis = 0u; axis < TORUS_AXES; axis += 1u)
    {
        const embed_i64 size = (mode[axis] < 0) ? -(embed_i64)mode[axis] : (embed_i64)mode[axis];
        largest = (size > largest) ? size : largest;
    }
    return largest;
}

/**
 * @brief Keeps the modes with |k|_inf at most the radius.
 *
 * @param[in] mode   The mode [BORROWS].
 * @param[in] radius The radius.
 * @param[in] other  Unused [BORROWS].
 * @return           1 where the mode lies in the box.
 */
static int mode_in_box(const embed_i32 mode[TORUS_AXES], embed_i64 radius, const embed_i32 *other)
{
    (void)other;
    return box_size(mode) <= radius;
}

void scalar_within_box(const TorusScalar *scalar, embed_i64 radius, TorusScalar *result)
{
    scalar_filter(scalar, mode_in_box, radius, EMBED_NULL, result);
}

embed_i64 vec_mode_radius(const TorusVector *vector)
{
    ModeList list;
    modes_of(vector, &list);
    embed_i64 largest = 0;
    for (embed_word at = 0u; at < list.count; at += 1u)
    {
        const embed_i64 size = box_size(list.modes[at]);
        largest = (size > largest) ? size : largest;
    }
    platform_cell_released(list.modes, platform_place_g_program_owner);
    return largest;
}

embed_word vec_modes_outside(const TorusVector *vector, embed_i64 radius)
{
    ModeList list;
    modes_of(vector, &list);
    embed_word count = 0u;
    for (embed_word at = 0u; at < list.count; at += 1u)
    {
        count += (box_size(list.modes[at]) > radius) ? 1u : 0u;
    }
    platform_cell_released(list.modes, platform_place_g_program_owner);
    return count;
}
