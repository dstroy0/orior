// exact_integer_line.c: the least-squares line through points that each carry a count, in exact integers
#include "embed_types.h"
#include "exact_integer_internal.h"

// an unsigned word as an exact integer: its low and its high 32 bits, and a sign of 1 or 0
static void line_word(embed_u64 word, OriorExactInteger *value)
{
    orior_exact_zero(value);
    value->limb[0] = (embed_u32)(word & 0xFFFFFFFFULL);
    value->limb[1] = (embed_u32)(word >> 32u);
    value->sign = (word != 0ULL) ? 1 : 0;
}

// sum gains left times right
static OriorExactStatus line_add_product(OriorExactInteger *sum, const OriorExactInteger *left,
                                         const OriorExactInteger *right)
{
    OriorExactInteger product;
    const OriorExactStatus multiplied = orior_exact_multiply(left, right, &product);
    return (multiplied == ORIOR_EXACT_OK) ? orior_exact_add(sum, &product, sum) : multiplied;
}

void orior_exact_line_sums_zero(OriorExactLineSums *sums)
{
    orior_exact_zero(&sums->samples);
    orior_exact_zero(&sums->along);
    orior_exact_zero(&sums->along_square);
    orior_exact_zero(&sums->measured);
    orior_exact_zero(&sums->cross);
}

OriorExactStatus orior_exact_line_sums_add(OriorExactLineSums *sums, embed_u64 count, embed_u64 place,
                                           const OriorExactInteger *total)
{
    // the sums change only where every step fits; the work runs on a copy
    OriorExactLineSums gained = *sums;
    OriorExactInteger number;
    OriorExactInteger level;
    OriorExactInteger weighted;
    line_word(count, &number);
    line_word(place, &level);
    OriorExactStatus status = orior_exact_add(&gained.samples, &number, &gained.samples);
    status = (status == ORIOR_EXACT_OK) ? orior_exact_multiply(&number, &level, &weighted) : status;
    status = (status == ORIOR_EXACT_OK) ? orior_exact_add(&gained.along, &weighted, &gained.along) : status;
    status = (status == ORIOR_EXACT_OK) ? line_add_product(&gained.along_square, &weighted, &level) : status;
    status = (status == ORIOR_EXACT_OK) ? orior_exact_add(&gained.measured, total, &gained.measured) : status;
    status = (status == ORIOR_EXACT_OK) ? line_add_product(&gained.cross, &level, total) : status;
    if (status == ORIOR_EXACT_OK)
    {
        *sums = gained;
    }
    return status;
}

OriorExactStatus orior_exact_line_fit(const OriorExactLineSums *sums, embed_u64 level_scale,
                                      embed_u64 measurement_scale, OriorExactLine *line)
{
    if ((level_scale == 0ULL) || (measurement_scale == 0ULL))
    {
        return ORIOR_EXACT_BY_ZERO;
    }
    OriorExactInteger left;
    OriorExactInteger right;
    OriorExactInteger scale;
    OriorExactLine fitted;
    // N B - A^2 is positive exactly where the places span two levels, by Cauchy-Schwarz over the counts
    OriorExactStatus status = orior_exact_multiply(&sums->samples, &sums->along_square, &left);
    status = (status == ORIOR_EXACT_OK) ? orior_exact_multiply(&sums->along, &sums->along, &right) : status;
    status = (status == ORIOR_EXACT_OK) ? orior_exact_subtract(&left, &right, &fitted.denominator) : status;
    if ((status == ORIOR_EXACT_OK) && (fitted.denominator.sign <= 0))
    {
        return ORIOR_EXACT_BY_ZERO;
    }
    line_word(level_scale, &scale);
    status = (status == ORIOR_EXACT_OK) ? orior_exact_multiply(&sums->samples, &sums->cross, &left) : status;
    status = (status == ORIOR_EXACT_OK) ? orior_exact_multiply(&sums->along, &sums->measured, &right) : status;
    status = (status == ORIOR_EXACT_OK) ? orior_exact_subtract(&left, &right, &fitted.slope) : status;
    status = (status == ORIOR_EXACT_OK) ? orior_exact_multiply(&fitted.slope, &scale, &fitted.slope) : status;
    status = (status == ORIOR_EXACT_OK) ? orior_exact_multiply(&sums->measured, &sums->along_square, &left) : status;
    status = (status == ORIOR_EXACT_OK) ? orior_exact_multiply(&sums->along, &sums->cross, &right) : status;
    status = (status == ORIOR_EXACT_OK) ? orior_exact_subtract(&left, &right, &fitted.intercept) : status;
    line_word(measurement_scale, &scale);
    status = (status == ORIOR_EXACT_OK) ? orior_exact_multiply(&fitted.denominator, &scale, &fitted.denominator)
                                        : status;
    if (status == ORIOR_EXACT_OK)
    {
        *line = fitted;
    }
    return status;
}
