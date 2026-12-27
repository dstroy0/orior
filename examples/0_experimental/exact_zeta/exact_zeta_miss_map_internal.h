// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
/**
 * @file exact_zeta_miss_map_internal.h
 * @brief What the files of the miss map share: its bounds, its records, and the calls that one file makes
 *        into another (exact_zeta_miss_map.c).
 */
#ifndef EXACT_ZETA_MISS_MAP_INTERNAL_H
#define EXACT_ZETA_MISS_MAP_INTERNAL_H
#include "../../../includes/base/arith/arith.h"
#include "../../../includes/base/error_frame/error_note.h"
#include "../../../includes/platform/platform.h"
#include "embed_types.h"
#include "zeta_machine.h"
#include "zeta_shuffle.h"

#include "ascii_persona_bitorum/ascii_persona_bitorum.h"
#include "cellularum_laboro/cellularum_laboro.h"
#include "memoria_operor/memoria_operor.h"

#ifdef _WIN32
/** @brief The separator that os.path.join of Python puts between a folder and a name. */
#define PATH_JOIN "\\"
#else
#define PATH_JOIN "/"
#endif

/** @brief Pi as a double, as math.pi holds it. */
#define PI_DOUBLE 3.141592653589793

/** @brief 2 pi as a double, the product 2 * math.pi of Python. */
#define TWO_PI (2.0 * PI_DOUBLE)

/** @brief The scale of the device as a double, 2^62. */
#define UNIT 4611686018427387904.0

/** @brief The panel and margin of the figures. */
#define PANEL 420
#define MARGIN 40

/** @brief The longest path of a folder or a file. */
#define PATH_BYTES 600

/** @brief A complex number, as CPython holds one. */
typedef struct
{
    double re; /**< The real part. */
    double im; /**< The imaginary part. */
} Complex;
/** @brief A compensated sum of doubles, as sum() of CPython 3.14 adds them. */
typedef struct
{
    double high; /**< The sum. */
    double low;  /**< The compensation. */
} Sum;
/** @brief A list of doubles, taken once at a count known before it fills. */
typedef struct
{
    double *values;      /**< The values [OWNS]. */
    embed_word count;    /**< How many. */
    embed_word capacity; /**< How many the array holds. */
} Doubles;
/** @brief A list of places, taken once at a count known before it fills. */
typedef struct
{
    embed_word *values;  /**< The places [OWNS]. */
    embed_word count;    /**< How many. */
    embed_word capacity; /**< How many the array holds. */
} Places;
/** @brief A listed point: its sign, S, Z, w, and, with the twist, F'/F. */
typedef struct
{
    embed_i64 sign;    /**< The certified sign. */
    embed_i64 s;       /**< S. */
    double z;          /**< Z. */
    Complex w;         /**< w. */
    Complex ratio;     /**< F'/F, with the listing word 2. */
    char low_text[48]; /**< theta / pi less its bound at 2^-62, in hexadecimal, with the listing word 3. */
} MapPoint;
/** @brief The points of a cell. */
typedef struct
{
    MapPoint *points; /**< The points [OWNS]. */
    embed_word count; /**< How many. */
    embed_i64 shift;  /**< The shift of the twist. */
} Listing;
/** @brief A sign change between two certified points: the two lanes it lies between. */
typedef struct
{
    embed_word before; /**< The lane before the change. */
    embed_word after;  /**< The lane after it. */
} Zero;
/** @brief A list of zeros. */
typedef struct
{
    Zero *values;     /**< The zeros [OWNS]. */
    embed_word count; /**< How many. */
} Zeros;
/** @brief A miss: the coarse step it hides in, and the two fine zeros. */
typedef struct
{
    embed_word start;  /**< The coarse point before. */
    embed_word finish; /**< The coarse point after. */
    Zero first;        /**< The first fine zero. */
    Zero second;       /**< The second fine zero. */
} Miss;
/** @brief A list of misses, taken once at a count known before it fills. */
typedef struct
{
    Miss *values;        /**< The misses [OWNS]. */
    embed_word count;    /**< How many. */
    embed_word capacity; /**< How many the array holds. */
} Misses;
/** @brief A miss placed from the center at its coarse point. */
typedef struct
{
    embed_i64 nu;           /**< The cell. */
    embed_i64 dip_s;        /**< S at the dip. */
    double step_place;      /**< The place u of the dip in the step. */
    double angle;           /**< Its direction from the heading. */
    double radii;           /**< Its distance in radii. */
    double units;           /**< Its distance in units. */
    double residual_angle;  /**< Its direction from the steady arc. */
    double residual_radii;  /**< Its distance from the arc in radii. */
    double residual_steps;  /**< Its distance from the arc in steps. */
    double radius;          /**< The radius at the center. */
    double spin;            /**< The turn over the last step. */
    double seen_turn;       /**< The turn across the step, as the coarse chords show it. */
    double true_turn;       /**< The own turn of the tip across the step. */
    double speed;           /**< The size of the heading. */
    double dip_radius;      /**< |w| at the dip. */
    double along;           /**< The part along the track, in steps. */
    double cross;           /**< The part across the track, in steps. */
    double d_steps;         /**< The distance from the center in steps. */
    double (*curve)[3];     /**< The curve of the fine points from the start of the step to its end [OWNS]. */
    embed_word curve_count; /**< How many. */
} Placed;
/** @brief A list of placed misses, taken once at the count of a whole gather. */
typedef struct
{
    Placed *values;      /**< The misses [OWNS]. */
    embed_word count;    /**< How many. */
    embed_word capacity; /**< How many the array holds. */
} Placements;

// The calls that one of the exact_zeta_miss_map files makes into another. The file that defines each one describes it
void *map_memory(void *block);
Complex cx(double re, double im);
Complex c_sub(Complex left, Complex right);
Complex c_mul(Complex left, Complex right);
Complex c_div(Complex left, Complex right);
Complex c_scale(Complex value, double factor);
Complex c_over(Complex value, double divisor);
Complex c_plus_real(double real, Complex value);
Complex c_real_less(double real, Complex value);
double c_abs(Complex value);
double c_angle(Complex value);
int c_zero(Complex value);
double degrees(double value);
double py_mod(double dividend, double divisor);
embed_i64 py_round(double value);
void py_repr(double value, int dot_zero, char *text, embed_word capacity);
void complex_repr(Complex value, char *text, embed_word capacity);
double py_hypot(double first, double second);
void sum_add(Sum *sum, double value);
double sum_value(const Sum *sum);
void doubles_taken(Doubles *list, embed_word count, int tier);
void gathered_begun(PlatformArray *gathered, embed_word element);
void gathered_put(PlatformArray *gathered, const void *value);
void *gathered_taken(PlatformArray *gathered, embed_word *count, int tier);
void doubles_gathered(PlatformArray *gathered, Doubles *list, int tier);
void doubles_push(Doubles *list, double value);
void doubles_sort(Doubles *list);
double *sorted_copy(const double *values, embed_word count);
double sorted_at(const double *values, embed_word count, embed_word at);
embed_word quantile_at(double fraction, embed_word count);
double sorted_place(Doubles *values, embed_word at);
void places_taken(Places *list, embed_word count, int tier);
void places_push(Places *list, embed_word value);
embed_i64 run_listed(const char *binary, const TuringConstants *constants, embed_i64 nu, embed_i64 bits, int listing,
                     Listing *out);
embed_i64 fine_bits(double rate, double rise);
embed_i64 coarse_step(embed_i64 bits, double rate, double rise);
double *squares_of(embed_i64 nu, embed_word count);
void zeros_of(const MapPoint *points, embed_word count, Zeros *zeros, Places *certified);
embed_word zero_count(const MapPoint *points, embed_word count);
void misses_on(const Places *places, const MapPoint *fine, embed_word fine_count, Misses *misses);
embed_word dip_of(const MapPoint *fine, const Miss *miss);
void placements_gathered(PlatformArray *gathered, Placements *list, int tier);
void placements_free(Placements *list);
void place_on(embed_i64 nu, const Places *places, const MapPoint *fine, const Miss *miss, Placed *placed);
void folder_of(char folder[PATH_BYTES], const char *given, const char *name);
int main_map(const char *binary, embed_i64 first, embed_i64 last, embed_i64 coarse_bits, embed_i64 fine_p,
             const char *given);
int main_folds(const char *binary, embed_i64 base, embed_i64 count, embed_i64 folds, double rate, const char *given);

#endif
