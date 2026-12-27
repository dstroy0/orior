// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// record_boundary_test.cu: the boundary of a record: its transform, its runs, its identity, its floors and its codes
#include "../../../../../../../includes/base/arith/arith.h"
#include "../../../../../../../includes/platform/platform.h"
#include "../../../../../../../includes/platform/platform_device.h"

#include "cellularum_laboro/cellularum_laboro.h"
#include "memoria_operor/memoria_operor.h"

//
// The crystal as a boundary, measured on itself. A 5/3 lifting tower T of four levels over 64 samples runs as record
// floors. Its crystal is the level-4 lows and every high, in Mallat order. It is the boundary between the tower and its
// inverse. The test reads all of it there, and not from an end.
//
// The coordinates: the test writes arbitrary crystals onto the boundary. T^-1 then T gives each of them back exactly.
// The boundary is a whole coordinate chart of Z^n.
//
// The precision: a flip of input bit b moves a crystal coefficient only at bit b - 3L and above. For b >= 3L the move
// is exactly 2^b times a column of M, the rational matrix of T. The 2-adic valuations of M give the range of each band:
// 3l for the lows at level l, and 3l - 2 for its highs. The same rule bounds T^-1 to the range L + 2.
//
// What goes through T: a constant that the test adds to every sample lands on the lows of the crystal alone. A vector
// in 2^(3L) Z^n lands as M times it. Negation and a product with 2 do not go through.
//
// The identity of the structure of a lane comes from T and null permutations of its own samples. The crystal heap of
// every structured lane is below the heaps of all its shuffles. Noise is below them no more often than 1 / (draws + 1)
// allows.
//
// The heap and the ring at every floor of T then T^-1: the heap mirrors exactly. The ring is ring_0 + n + 2(n - n /
// 2^l) at floor l >= 1. The linear forms of keymath give every register at level l, low and high, w + l + 1 bits. The
// mirror of that floor is one bit wider for each wrapped low. The pinch of the heap at the crystal orders a ramp, a
// ramp +-8, a ramp
// +-1024 and noise.
//
// The top projection x -> x / 2^k toward zero is the other end of the window from the 2-adic projection. Nested
// quotients commute with it. It never reverses a comparison, and the 8-bit wrap reverses many. A sum through it is off
// by at max one.
//
// The count that each crystal preserves: on a 4-sample tower the test runs every input quantum at level w + 3. T and
// T^-1 send exactly as many onto every output quantum at level w. That is the Haar measure on Z_2^n. det M and det M^-1
// are +-1 exactly. The test proves it modulo primes past the bound of Hadamard, which gives the volume on R^n.
#include "../../../../../../../src/cu/engine/analysis/cycle/cycle.h"
#include "../../../../../../../src/cu/engine/analysis/key_schedule/key_schedule.h"
#include "../../../../../../../src/cu/engine/analysis/keymath/keymath.h"
#include "sim.h"
#include "verba_scribo/verba_linea.h"

#define BOUNDARY_TEST_LINE 16384ULL

#define BOUNDARY_TEST_SAMPLES 64u

#define BOUNDARY_TEST_LEVELS 4u

#define BOUNDARY_TEST_FIELD_BITS 24u

// The precision bound of T in bits: three for each level. A high reads through a floor shift by 1, and a low then reads
// through a shift by 2
#define BOUNDARY_TEST_RANGE (3u * BOUNDARY_TEST_LEVELS)

// T^-1's bound: one bit per level a low passes back through, and three at a high's own level
#define BOUNDARY_TEST_INVERSE_RANGE (BOUNDARY_TEST_LEVELS + 2u)

#define BOUNDARY_TEST_FLOORS ((2u * BOUNDARY_TEST_LEVELS) + 1u)

#define BOUNDARY_TEST_STEPS 2560u

#define BOUNDARY_TEST_OUTPUTS 320u

#define BOUNDARY_TEST_PAIRS 8192u

#define BOUNDARY_TEST_CLASSES 4u

#define BOUNDARY_TEST_CLASS_LANES 1024u

#define BOUNDARY_TEST_TOP_LANES 65536u

#define BOUNDARY_TEST_TOP_SETTINGS 3u

// the highest bit a precision pair flips, below the field's sign bit so the flip moves the value by exactly 2^b
#define BOUNDARY_TEST_FLIP_TOP (BOUNDARY_TEST_FIELD_BITS - 2u)

// the tower counted whole: 4 samples and one level, whose range each way is 3 bits
#define BOUNDARY_TEST_COUNT_SAMPLES 4u

#define BOUNDARY_TEST_COUNT_RANGE 3u

// the identity by null permutation: lanes drawn for each class, and the keyed shuffles drawn of each
#define BOUNDARY_TEST_IDENTITY_BASES 256u

#define BOUNDARY_TEST_IDENTITY_DRAWS 8u

typedef struct
{
    unsigned long long checks;
    unsigned long long failures;
    VerbaLinea line;
} BoundaryResults;

typedef struct
{
    EngineRecordStep steps[BOUNDARY_TEST_STEPS];
    unsigned int count;
    int overflow;
    unsigned int outputs[BOUNDARY_TEST_OUTPUTS];
    unsigned int output_count;
} BoundaryProgram;

// The registers of a tower. low[l] is the band at level l, and low[0] is the samples. The crystal is in Mallat order:
// the level-L lows, then the highs of levels L, L - 1, ..., 1. The highs of level l lie at [n / 2^l, n / 2^(l - 1))
typedef struct
{
    unsigned int low[BOUNDARY_TEST_LEVELS + 1u][BOUNDARY_TEST_SAMPLES];
    unsigned int crystal[BOUNDARY_TEST_SAMPLES];
} BoundaryTower;

typedef struct
{
    EngineRecordKey key;
    EngineRecordLayout layout;
    CycleRecord *record;
    EngineError error;
} BoundaryLoaded;

// the host's own T or T^-1 over n values
typedef void (*BoundaryMap)(const long long *in, long long *out);

static void boundary_seed(unsigned int part);

static unsigned int boundary_random(void);

static void boundary_check(BoundaryResults *results, int passed, const char *what);

static void boundary_hundredths(VerbaLinea *line, unsigned long long top, unsigned long long bottom);

static unsigned int boundary_append(BoundaryProgram *program, EngineRecordOperation operation, unsigned int left,
                                    unsigned int right);

static void boundary_output(BoundaryProgram *program, unsigned int step);

static void boundary_forward(BoundaryProgram *program, BoundaryTower *tower, unsigned int samples, unsigned int levels);

static void boundary_inverse(BoundaryProgram *program, const unsigned int *crystal, const BoundaryTower *twin,
                             const EngineRecordKey *twin_key, BoundaryTower *back, unsigned int samples,
                             unsigned int levels);

static void boundary_host_forward(const long long *samples, long long *crystal);

static void boundary_host_inverse(const long long *crystal, long long *samples);

static void boundary_matrices(void);

static int boundary_valuation(long long value);

static int boundary_row_range(const long long (*matrix)[BOUNDARY_TEST_SAMPLES], unsigned int output);

static int boundary_encode(const BoundaryProgram *program, unsigned int count, unsigned int fields,
                           EngineRecordKey *key, EngineError *error);

// Sets the count pass of the test. In the count pass the loads and the runs on the device take no cell. The test then
// declares boundary_counted, the bytes of the largest cell that one of them takes
static void boundary_counting_set(int counting);

static unsigned long long boundary_counted(void);

static int boundary_load(const BoundaryProgram *program, unsigned int fields, BoundaryLoaded *loaded);

static void boundary_free(BoundaryLoaded *loaded);

static int boundary_run(BoundaryLoaded *loaded, const unsigned int *atoms, unsigned int count, unsigned int *host_out,
                        unsigned int *device_out);

static unsigned int boundary_word(long long value);

static long long boundary_field(unsigned int word);

static long long boundary_read(const unsigned int *record, const DeviceRecordStep *step);

static int boundary_narrow_enough(const BoundaryLoaded *loaded, const BoundaryProgram *program);

static void boundary_precision(BoundaryResults *results, BoundaryLoaded *loaded, const BoundaryProgram *program,
                               BoundaryMap map, const long long (*matrix)[BOUNDARY_TEST_SAMPLES], unsigned int bound,
                               int readback, const char *name, int *range_seen);

static void boundary_bands(BoundaryResults *results);

static void boundary_written(BoundaryResults *results);

static void boundary_read_off(BoundaryResults *results);

static void boundary_class_fill(unsigned int *atom, unsigned int type);

static unsigned int boundary_heap(long long value);

static void boundary_floors(BoundaryResults *results);

static void boundary_top(BoundaryResults *results);

static void boundary_counted(BoundaryResults *results, unsigned int inverse);

static unsigned long long boundary_prime_below(unsigned long long above);

static void boundary_volume(BoundaryResults *results);

// The moduli of the redundant residue code: odd primes in ascending order. The first two cover the legal range of the
// crystal, and the last two are its redundancy
#define BOUNDARY_TEST_CODE_MODULI 4u

#define BOUNDARY_TEST_CODE_NEEDED 2u

// the legal range the code bounds a crystal coefficient to, [-2^21, 2^21), carried shifted by 2^21 onto [0, 2^22)
#define BOUNDARY_TEST_CODE_BITS 22u

#define BOUNDARY_TEST_CODE_CRYSTALS 256u

// the decoder runs each crystal three ways: clean, one residue corrupted, two residues corrupted
#define BOUNDARY_TEST_CODE_TYPES 3u

// the samples are 16-bit signed, as a camera's are after its offset
#define BOUNDARY_TEST_CODE_SAMPLE_BITS 16u

static const unsigned int s_boundary_moduli[BOUNDARY_TEST_CODE_MODULI] = {2053u, 2063u, 2069u, 2081u};

static unsigned int boundary_code_garner(BoundaryProgram *program, const unsigned int *residue,
                                         const unsigned int *chosen, unsigned int count);

static unsigned int boundary_code_outside(BoundaryProgram *program, unsigned int value, unsigned int range,
                                          unsigned int zero);

// 2^RANGE times T's matrix and T^-1's, column i the image of 2^RANGE e_i: [output][input]
static long long s_boundary_forward_matrix[BOUNDARY_TEST_SAMPLES][BOUNDARY_TEST_SAMPLES];

static long long s_boundary_inverse_matrix[BOUNDARY_TEST_SAMPLES][BOUNDARY_TEST_SAMPLES];

// The pool of the test. The counted tower runs 2^20 lanes, and their atoms and their two copies of the records take
// persistent cells of up to 16 MiB each
extern "C" unsigned long long program_pool_bytes(int count, char **words)
{
    (void)count;
    (void)words;
    return 1ULL << 30u;
}

// The redundant residue code on the boundary ("Redundancy" in two_crystals' Open). T is n to n and every crystal is
// legal. A corrupted crystal is another crystal, and T^-1 returns other samples with no sign of it. The code carries
// each crystal coefficient c, shifted to y = c + 2^21 in [0, 2^22), as its residues modulo four odd primes. Two of them
// cover the range (2053 . 2063 >= 2^22), and two are redundant.
//
// The decoder, a record program, builds y again from all four by the mixed radix of Garner. A value past the range is a
// corrupted residue that it catches (the syndrome). It then drops each modulus in turn. With one residue corrupted,
// only the result that drops it lands in the range. The code corrects one and detects two. The encoder (T then the
// residues), the decoder and T^-1 run on the device and the host, word for word.
static void boundary_redundant(BoundaryResults *results)
{
    const unsigned int n = BOUNDARY_TEST_SAMPLES;
    const unsigned int crystals = BOUNDARY_TEST_CODE_CRYSTALS;
    const unsigned int coefficients = crystals * n;
    const long long shift = 1LL << (BOUNDARY_TEST_CODE_BITS - 1u);
    // the moduli are odd, pairwise prime and ascending, and the two that carry the value cover the legal range
    int moduli_valid = 1;
    for (unsigned int at = 0u; at < BOUNDARY_TEST_CODE_MODULI; at += 1u)
    {
        moduli_valid = moduli_valid && ((s_boundary_moduli[at] & 1u) != 0u) &&
                       (boundary_prime_below(s_boundary_moduli[at] + 1u) == s_boundary_moduli[at]) &&
                       ((at == 0u) || (s_boundary_moduli[at - 1u] < s_boundary_moduli[at]));
    }
    moduli_valid = moduli_valid && (((unsigned long long)s_boundary_moduli[0] * s_boundary_moduli[1]) >=
                                    (1ULL << BOUNDARY_TEST_CODE_BITS));
    BoundaryProgram *const encoder = (BoundaryProgram *)platform_cell_cleared(
        1u, EMBED_SIZEOF(BoundaryProgram), platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    BoundaryProgram *const decoder = (BoundaryProgram *)platform_cell_cleared(
        1u, EMBED_SIZEOF(BoundaryProgram), platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    BoundaryProgram *const inverse = (BoundaryProgram *)platform_cell_cleared(
        1u, EMBED_SIZEOF(BoundaryProgram), platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    BoundaryTower *const tower = (BoundaryTower *)platform_cell_cleared(
        1u, EMBED_SIZEOF(BoundaryTower), platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    BoundaryTower *const back = (BoundaryTower *)platform_cell_cleared(
        1u, EMBED_SIZEOF(BoundaryTower), platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    if ((encoder == EMBED_NULL) || (decoder == EMBED_NULL) || (inverse == EMBED_NULL) || (tower == EMBED_NULL) ||
        (back == EMBED_NULL))
    {
        boundary_check(results, 0, "the redundant residue code is allocated");
        platform_cell_released(encoder, platform_place_g_program_owner);
        platform_cell_released(decoder, platform_place_g_program_owner);
        platform_cell_released(inverse, platform_place_g_program_owner);
        platform_cell_released(tower, platform_place_g_program_owner);
        platform_cell_released(back, platform_place_g_program_owner);
        return;
    }
    // the encoder: T over the samples, then each coefficient's residues, coefficient by coefficient
    for (unsigned int at = 0u; at < n; at += 1u)
    {
        tower->low[0][at] = boundary_append(encoder, ENGINE_RECORD_FIELD_SIGNED, at, 0u);
    }
    boundary_forward(encoder, tower, BOUNDARY_TEST_SAMPLES, BOUNDARY_TEST_LEVELS);
    // the shift is 2^21, which fits the constant's word
    const unsigned int encoder_shift = boundary_append(encoder, ENGINE_RECORD_CONSTANT, (unsigned int)shift, 0u);
    unsigned int encoder_moduli[BOUNDARY_TEST_CODE_MODULI];
    for (unsigned int at = 0u; at < BOUNDARY_TEST_CODE_MODULI; at += 1u)
    {
        encoder_moduli[at] = boundary_append(encoder, ENGINE_RECORD_CONSTANT, s_boundary_moduli[at], 0u);
    }
    for (unsigned int at = 0u; at < n; at += 1u)
    {
        const unsigned int shifted = boundary_append(encoder, ENGINE_RECORD_SUM, tower->crystal[at], encoder_shift);
        for (unsigned int modulus = 0u; modulus < BOUNDARY_TEST_CODE_MODULI; modulus += 1u)
        {
            boundary_output(encoder,
                            boundary_append(encoder, ENGINE_RECORD_REMAINDER, shifted, encoder_moduli[modulus]));
        }
    }
    // the decoder, one coefficient a lane: the information residues alone, the syndrome, the reconstructions in the
    // range, and the corrected coefficient
    unsigned int residue[BOUNDARY_TEST_CODE_MODULI];
    for (unsigned int at = 0u; at < BOUNDARY_TEST_CODE_MODULI; at += 1u)
    {
        residue[at] = boundary_append(decoder, ENGINE_RECORD_FIELD, at, 0u);
    }
    const unsigned int range = boundary_append(decoder, ENGINE_RECORD_CONSTANT, 1u << BOUNDARY_TEST_CODE_BITS, 0u);
    const unsigned int decoder_shift = boundary_append(decoder, ENGINE_RECORD_CONSTANT, (unsigned int)shift, 0u);
    const unsigned int zero = boundary_append(decoder, ENGINE_RECORD_CONSTANT, 0u, 0u);
    const unsigned int one = boundary_append(decoder, ENGINE_RECORD_CONSTANT, 1u, 0u);
    const unsigned int every[BOUNDARY_TEST_CODE_MODULI] = {0u, 1u, 2u, 3u};
    const unsigned int plain = boundary_code_garner(decoder, residue, every, BOUNDARY_TEST_CODE_NEEDED);
    boundary_output(decoder, boundary_append(decoder, ENGINE_RECORD_DIFFERENCE, plain, decoder_shift));
    const unsigned int full = boundary_code_garner(decoder, residue, every, BOUNDARY_TEST_CODE_MODULI);
    boundary_output(decoder, boundary_code_outside(decoder, full, range, zero));
    unsigned int weighted = zero;
    unsigned int inside_count = zero;
    for (unsigned int dropped = 0u; dropped < BOUNDARY_TEST_CODE_MODULI; dropped += 1u)
    {
        unsigned int residues[BOUNDARY_TEST_CODE_MODULI - 1u];
        unsigned int count = 0u;
        for (unsigned int at = 0u; at < BOUNDARY_TEST_CODE_MODULI; at += 1u)
        {
            if (at != dropped)
            {
                residues[count] = at;
                count += 1u;
            }
        }
        const unsigned int candidate = boundary_code_garner(decoder, residue, residues, count);
        const unsigned int inside = boundary_append(decoder, ENGINE_RECORD_DIFFERENCE, one,
                                                    boundary_code_outside(decoder, candidate, range, zero));
        weighted = boundary_append(decoder, ENGINE_RECORD_SUM, weighted,
                                   boundary_append(decoder, ENGINE_RECORD_PRODUCT, inside, candidate));
        inside_count = boundary_append(decoder, ENGINE_RECORD_SUM, inside_count, inside);
    }
    boundary_output(decoder, inside_count);
    // the mean of the reconstructions in the range, the count bounded at one or more so no lane divides by zero
    const unsigned int none = boundary_append(decoder, ENGINE_RECORD_DIFFERENCE, one,
                                              boundary_append(decoder, ENGINE_RECORD_COMPARE, inside_count, zero));
    const unsigned int divisor = boundary_append(decoder, ENGINE_RECORD_SUM, inside_count, none);
    const unsigned int corrected = boundary_append(decoder, ENGINE_RECORD_QUOTIENT, weighted, divisor);
    boundary_output(decoder, boundary_append(decoder, ENGINE_RECORD_DIFFERENCE, corrected, decoder_shift));
    // T^-1 over a crystal's fields
    unsigned int crystal_fields[BOUNDARY_TEST_SAMPLES];
    for (unsigned int at = 0u; at < n; at += 1u)
    {
        crystal_fields[at] = boundary_append(inverse, ENGINE_RECORD_FIELD_SIGNED, at, 0u);
    }
    boundary_inverse(inverse, crystal_fields, EMBED_NULL, EMBED_NULL, back, BOUNDARY_TEST_SAMPLES,
                     BOUNDARY_TEST_LEVELS);
    for (unsigned int at = 0u; at < n; at += 1u)
    {
        boundary_output(inverse, back->low[0][at]);
    }
    BoundaryLoaded encoder_loaded;
    BoundaryLoaded decoder_loaded;
    BoundaryLoaded inverse_loaded;
    const int encoder_loads = boundary_load(encoder, n, &encoder_loaded);
    const int decoder_loads =
        (encoder_loads != 0) && (boundary_load(decoder, BOUNDARY_TEST_CODE_MODULI, &decoder_loaded) != 0);
    const int loads = (decoder_loads != 0) && (boundary_load(inverse, n, &inverse_loaded) != 0);
    boundary_check(results, loads,
                   "the code's encoder (T then the residues), decoder and T^-1 encode, arrange and load");
    if (loads == 0)
    {
        if (decoder_loads != 0)
        {
            boundary_free(&decoder_loaded);
        }
        if (encoder_loads != 0)
        {
            boundary_free(&encoder_loaded);
        }
        platform_cell_released(encoder, platform_place_g_program_owner);
        platform_cell_released(decoder, platform_place_g_program_owner);
        platform_cell_released(inverse, platform_place_g_program_owner);
        platform_cell_released(tower, platform_place_g_program_owner);
        platform_cell_released(back, platform_place_g_program_owner);
        return;
    }
    const unsigned int decoder_lanes = BOUNDARY_TEST_CODE_TYPES * coefficients;
    const unsigned int inverse_lanes = 2u * crystals;
    unsigned int *const samples = (unsigned int *)platform_cell_cleared(
        (embed_word)crystals * n, EMBED_SIZEOF(unsigned int), platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    long long *const crystal = (long long *)platform_cell_cleared(
        (embed_word)coefficients, EMBED_SIZEOF(long long), platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    unsigned int *const encoder_host = (unsigned int *)platform_cell_cleared(
        (embed_word)crystals * encoder_loaded.layout.out_limbs, EMBED_SIZEOF(unsigned int),
        platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    unsigned int *const encoder_device = (unsigned int *)platform_cell_cleared(
        (embed_word)crystals * encoder_loaded.layout.out_limbs, EMBED_SIZEOF(unsigned int),
        platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    unsigned int *const words = (unsigned int *)platform_cell_cleared(
        (embed_word)decoder_lanes * BOUNDARY_TEST_CODE_MODULI, EMBED_SIZEOF(unsigned int),
        platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    // which residues each decoder lane corrupted, one bit a modulus
    unsigned char *const hit = (unsigned char *)platform_cell_cleared(
        decoder_lanes, EMBED_SIZEOF(unsigned char), platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    unsigned int *const decoder_host = (unsigned int *)platform_cell_cleared(
        (embed_word)decoder_lanes * decoder_loaded.layout.out_limbs, EMBED_SIZEOF(unsigned int),
        platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    unsigned int *const decoder_device = (unsigned int *)platform_cell_cleared(
        (embed_word)decoder_lanes * decoder_loaded.layout.out_limbs, EMBED_SIZEOF(unsigned int),
        platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    unsigned int *const rebuilt =
        (unsigned int *)platform_cell_cleared((embed_word)inverse_lanes * n, EMBED_SIZEOF(unsigned int),
                                              platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    unsigned int *const inverse_host = (unsigned int *)platform_cell_cleared(
        (embed_word)inverse_lanes * inverse_loaded.layout.out_limbs, EMBED_SIZEOF(unsigned int),
        platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    unsigned int *const inverse_device = (unsigned int *)platform_cell_cleared(
        (embed_word)inverse_lanes * inverse_loaded.layout.out_limbs, EMBED_SIZEOF(unsigned int),
        platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    const int buffers = (samples != EMBED_NULL) && (crystal != EMBED_NULL) && (encoder_host != EMBED_NULL) &&
                        (encoder_device != EMBED_NULL) && (words != EMBED_NULL) && (hit != EMBED_NULL) &&
                        (decoder_host != EMBED_NULL) && (decoder_device != EMBED_NULL) && (rebuilt != EMBED_NULL) &&
                        (inverse_host != EMBED_NULL) && (inverse_device != EMBED_NULL);
    const long long sample_half = 1LL << (BOUNDARY_TEST_CODE_SAMPLE_BITS - 1u);
    for (unsigned int at = 0u; (buffers != 0) && (at < (crystals * n)); at += 1u)
    {
        const long long value =
            (long long)(boundary_random() & ((1u << BOUNDARY_TEST_CODE_SAMPLE_BITS) - 1u)) - sample_half;
        samples[at] = boundary_word(value);
    }
    const int encoded = (buffers != 0) &&
                        (boundary_run(&encoder_loaded, samples, crystals, encoder_host, encoder_device) != 0) &&
                        boundary_narrow_enough(&encoder_loaded, encoder);
    // the host's T gives each coefficient; it must lie in the legal range, and the encoder's residues must be its
    unsigned int in_range = 0u;
    unsigned int residues_right = 0u;
    for (unsigned int lane = 0u; (encoded != 0) && (lane < crystals); lane += 1u)
    {
        long long in[BOUNDARY_TEST_SAMPLES];
        for (unsigned int at = 0u; at < n; at += 1u)
        {
            in[at] = boundary_field(samples[((embed_word)lane * n) + at]);
        }
        boundary_host_forward(in, &crystal[(embed_word)lane * n]);
        const unsigned int *const record = &encoder_device[(embed_word)lane * encoder_loaded.layout.out_limbs];
        for (unsigned int at = 0u; at < n; at += 1u)
        {
            const long long value = crystal[((embed_word)lane * n) + at];
            in_range += ((value >= -shift) && (value < shift)) ? 1u : 0u;
            int right = 1;
            for (unsigned int modulus = 0u; modulus < BOUNDARY_TEST_CODE_MODULI; modulus += 1u)
            {
                const long long read = boundary_read(
                    record,
                    &encoder_loaded.layout.step_table[encoder->outputs[(at * BOUNDARY_TEST_CODE_MODULI) + modulus]]);
                right = right && (read == ((value + shift) % (long long)s_boundary_moduli[modulus]));
                // the types share the clean residues, which a corruption then changes; a residue is below 2^12
                for (unsigned int type = 0u; type < BOUNDARY_TEST_CODE_TYPES; type += 1u)
                {
                    const embed_word place = ((embed_word)type * coefficients) + ((embed_word)lane * n) + at;
                    words[(place * BOUNDARY_TEST_CODE_MODULI) + modulus] = (unsigned int)read;
                }
            }
            residues_right += (right != 0) ? 1u : 0u;
        }
    }
    // corrupt half the coefficients: one residue in the second type, two distinct residues in the third, each moved to
    // another value below its modulus
    unsigned int corrupted[BOUNDARY_TEST_CODE_TYPES] = {0u, 0u, 0u};
    for (unsigned int type = 1u; (encoded != 0) && (type < BOUNDARY_TEST_CODE_TYPES); type += 1u)
    {
        for (unsigned int at = 0u; at < coefficients; at += 1u)
        {
            const embed_word place = ((embed_word)type * coefficients) + at;
            if ((boundary_random() & 1u) == 0u)
            {
                continue;
            }
            const unsigned int first = boundary_random() % BOUNDARY_TEST_CODE_MODULI;
            const unsigned int second =
                (first + 1u + (boundary_random() % (BOUNDARY_TEST_CODE_MODULI - 1u))) % BOUNDARY_TEST_CODE_MODULI;
            const unsigned int moved[2] = {first, second};
            for (unsigned int which = 0u; which < type; which += 1u)
            {
                const unsigned int modulus = s_boundary_moduli[moved[which]];
                unsigned int *const word = &words[(place * BOUNDARY_TEST_CODE_MODULI) + moved[which]];
                *word = (*word + 1u + (boundary_random() % (modulus - 1u))) % modulus;
                hit[place] |= (unsigned char)(1u << moved[which]);
            }
            corrupted[type] += 1u;
        }
    }
    const int decoded = (encoded != 0) &&
                        (boundary_run(&decoder_loaded, words, decoder_lanes, decoder_host, decoder_device) != 0) &&
                        boundary_narrow_enough(&decoder_loaded, decoder);
    unsigned int clean_right = 0u;
    unsigned int false_alarms = 0u;
    unsigned int flagged_right[BOUNDARY_TEST_CODE_TYPES] = {0u, 0u, 0u};
    unsigned int corrected_right = 0u;
    unsigned int detected = 0u;
    unsigned int miscorrected = 0u;
    unsigned int plain_moved = 0u;
    for (unsigned int lane = 0u; (decoded != 0) && (lane < decoder_lanes); lane += 1u)
    {
        const unsigned int type = lane / coefficients;
        const long long value = crystal[lane % coefficients];
        const unsigned int *const record = &decoder_device[(embed_word)lane * decoder_loaded.layout.out_limbs];
        const DeviceRecordStep *const steps = decoder_loaded.layout.step_table;
        const long long plain_value = boundary_read(record, &steps[decoder->outputs[0]]);
        const long long syndrome = boundary_read(record, &steps[decoder->outputs[1]]);
        const long long inside = boundary_read(record, &steps[decoder->outputs[2]]);
        const long long corrected_value = boundary_read(record, &steps[decoder->outputs[3]]);
        const int struck = hit[lane] != 0u;
        flagged_right[type] += ((syndrome == 1LL) == (struck != 0)) ? 1u : 0u;
        if (type == 0u)
        {
            clean_right += ((plain_value == value) && (corrected_value == value) && (inside == 4LL)) ? 1u : 0u;
            false_alarms += (syndrome != 0LL) ? 1u : 0u;
        }
        else if (type == 1u)
        {
            corrected_right += ((corrected_value == value) && (inside == (struck ? 1LL : 4LL))) ? 1u : 0u;
            plain_moved += (plain_value != value) ? 1u : 0u;
            // the corrected crystal and the information residues' crystal, for T^-1
            const unsigned int coefficient = lane % coefficients;
            rebuilt[coefficient] = boundary_word(corrected_value);
            rebuilt[coefficients + coefficient] = boundary_word(plain_value);
        }
        else
        {
            detected += ((struck != 0) && (syndrome == 1LL)) ? 1u : 0u;
            miscorrected += ((struck != 0) && (corrected_value != value)) ? 1u : 0u;
        }
    }
    const int inverted = (decoded != 0) &&
                         (boundary_run(&inverse_loaded, rebuilt, inverse_lanes, inverse_host, inverse_device) != 0) &&
                         boundary_narrow_enough(&inverse_loaded, inverse);
    unsigned int returned = 0u;
    unsigned int plain_mapped = 0u;
    unsigned int plain_other = 0u;
    unsigned int plain_right = 0u;
    for (unsigned int lane = 0u; (inverted != 0) && (lane < crystals); lane += 1u)
    {
        const unsigned int *const corrected_record =
            &inverse_device[(embed_word)lane * inverse_loaded.layout.out_limbs];
        const unsigned int *const plain_record =
            &inverse_device[(embed_word)(crystals + lane) * inverse_loaded.layout.out_limbs];
        long long plain_crystal[BOUNDARY_TEST_SAMPLES];
        long long plain_samples[BOUNDARY_TEST_SAMPLES];
        // an information residue struck in any of the lane's coefficients moves its crystal
        int information_struck = 0;
        for (unsigned int at = 0u; at < n; at += 1u)
        {
            plain_crystal[at] = boundary_field(rebuilt[coefficients + (lane * n) + at]);
            information_struck = information_struck || ((hit[coefficients + (lane * n) + at] & 3u) != 0u);
        }
        boundary_host_inverse(plain_crystal, plain_samples);
        int same = 1;
        int mapped = 1;
        int differs = 0;
        for (unsigned int at = 0u; at < n; at += 1u)
        {
            const DeviceRecordStep *const step = &inverse_loaded.layout.step_table[inverse->outputs[at]];
            const long long original = boundary_field(samples[((embed_word)lane * n) + at]);
            const long long plain_sample = boundary_read(plain_record, step);
            same = same && (boundary_read(corrected_record, step) == original);
            mapped = mapped && (plain_sample == plain_samples[at]);
            differs = differs || (plain_sample != original);
        }
        returned += (same != 0) ? 1u : 0u;
        plain_mapped += (mapped != 0) ? 1u : 0u;
        plain_other += (differs != 0) ? 1u : 0u;
        plain_right += (differs == information_struck) ? 1u : 0u;
    }
    mmgr_line_put(&results->line, "  redundant residue code: moduli");
    for (unsigned int at = 0u; at < BOUNDARY_TEST_CODE_MODULI; at += 1u)
    {
        mmgr_line_ch(&results->line, ' ');
        mmgr_line_decimal(&results->line, s_boundary_moduli[at], 1u);
    }
    mmgr_line_put(&results->line, ", the first two covering [-2^21, 2^21); ");
    mmgr_line_decimal(&results->line, crystals, 1u);
    mmgr_line_put(&results->line, " crystals of T over 16-bit samples, ");
    mmgr_line_decimal(&results->line, in_range, 1u);
    mmgr_line_put(&results->line, " of ");
    mmgr_line_decimal(&results->line, coefficients, 1u);
    mmgr_line_put(&results->line, " coefficients in the range, ");
    mmgr_line_decimal(&results->line, residues_right, 1u);
    mmgr_line_put(&results->line, " encoded right\n    clean: ");
    mmgr_line_decimal(&results->line, clean_right, 1u);
    mmgr_line_put(&results->line, " decode to their coefficient, ");
    mmgr_line_decimal(&results->line, false_alarms, 1u);
    mmgr_line_put(&results->line, " false alarms\n    one residue corrupted in ");
    mmgr_line_decimal(&results->line, corrupted[1], 1u);
    mmgr_line_put(&results->line, ": the syndrome is right on ");
    mmgr_line_decimal(&results->line, flagged_right[1], 1u);
    mmgr_line_put(&results->line, " and the coefficient corrected on ");
    mmgr_line_decimal(&results->line, corrected_right, 1u);
    mmgr_line_put(&results->line, " of ");
    mmgr_line_decimal(&results->line, coefficients, 1u);
    mmgr_line_put(&results->line, "; T^-1 of the corrected crystal returns the samples on ");
    mmgr_line_decimal(&results->line, returned, 1u);
    mmgr_line_put(&results->line, " of ");
    mmgr_line_decimal(&results->line, crystals, 1u);
    mmgr_line_put(&results->line, "\n    two residues corrupted in ");
    mmgr_line_decimal(&results->line, corrupted[2], 1u);
    mmgr_line_put(&results->line, ": detected on ");
    mmgr_line_decimal(&results->line, detected, 1u);
    mmgr_line_put(&results->line, ", the syndrome right on ");
    mmgr_line_decimal(&results->line, flagged_right[2], 1u);
    mmgr_line_put(&results->line, " of ");
    mmgr_line_decimal(&results->line, coefficients, 1u);
    mmgr_line_put(&results->line, "; the one-error correction misses ");
    mmgr_line_decimal(&results->line, miscorrected, 1u);
    mmgr_line_put(&results->line, " of them\n    without the code: the two information residues alone read ");
    mmgr_line_decimal(&results->line, plain_moved, 1u);
    mmgr_line_put(&results->line, " coefficients as another's, and T^-1 runs on all ");
    mmgr_line_decimal(&results->line, crystals, 1u);
    mmgr_line_put(&results->line, " crystals, returning other samples on ");
    mmgr_line_decimal(&results->line, plain_other, 1u);
    mmgr_line_put(&results->line, ", exactly where an information residue was struck on ");
    mmgr_line_decimal(&results->line, plain_right, 1u);
    mmgr_line_ch(&results->line, '\n');
    boundary_check(results, moduli_valid,
                   "the moduli are odd primes, ascending, and the first two cover the range 2^22");
    boundary_check(results, (encoded != 0) && (decoded != 0) && (inverted != 0),
                   "encoder, decoder and T^-1 run on the host and the device, word for word");
    boundary_check(results, (in_range == coefficients) && (residues_right == coefficients),
                   "every coefficient of T lies in the legal range and the encoder's residues are its");
    boundary_check(results, (clean_right == coefficients) && (false_alarms == 0u),
                   "a clean codeword decodes to its coefficient with no false alarm");
    boundary_check(results, (corrupted[1] != 0u) && (flagged_right[1] == coefficients),
                   "the syndrome flags exactly the coefficients with a corrupted residue");
    boundary_check(results, corrected_right == coefficients, "one corrupted residue is corrected on every coefficient");
    boundary_check(results, returned == crystals, "T^-1 of the corrected crystal returns the samples exactly");
    boundary_check(results, (corrupted[2] != 0u) && (detected == corrupted[2]) && (flagged_right[2] == coefficients),
                   "two corrupted residues are detected on every coefficient");
    boundary_check(
        results, (plain_mapped == crystals) && (plain_other != 0u) && (plain_right == crystals),
        "without the code a corrupted crystal is another crystal: T^-1 returns other samples, no sign of it");
    platform_cell_released(samples, platform_place_g_program_owner);
    platform_cell_released(crystal, platform_place_g_program_owner);
    platform_cell_released(encoder_host, platform_place_g_program_owner);
    platform_cell_released(encoder_device, platform_place_g_program_owner);
    platform_cell_released(words, platform_place_g_program_owner);
    platform_cell_released(hit, platform_place_g_program_owner);
    platform_cell_released(decoder_host, platform_place_g_program_owner);
    platform_cell_released(decoder_device, platform_place_g_program_owner);
    platform_cell_released(rebuilt, platform_place_g_program_owner);
    platform_cell_released(inverse_host, platform_place_g_program_owner);
    platform_cell_released(inverse_device, platform_place_g_program_owner);
    boundary_free(&encoder_loaded);
    boundary_free(&decoder_loaded);
    boundary_free(&inverse_loaded);
    platform_cell_released(encoder, platform_place_g_program_owner);
    platform_cell_released(decoder, platform_place_g_program_owner);
    platform_cell_released(inverse, platform_place_g_program_owner);
    platform_cell_released(tower, platform_place_g_program_owner);
    platform_cell_released(back, platform_place_g_program_owner);
}

static void boundary_counted_forward(BoundaryResults *results)
{
    boundary_counted(results, 0u);
}

static void boundary_counted_inverse(BoundaryResults *results)
{
    boundary_counted(results, 1u);
}

// one part of the test, run on the device under the daemon's job
typedef struct
{
    const char *name;
    void (*run)(BoundaryResults *results);
} BoundaryPart;

static const BoundaryPart s_boundary_parts[] = {
    {"written", boundary_written},
    {"read_off", boundary_read_off},
    {"floors", boundary_floors},
    {"top", boundary_top},
    {"counted_forward", boundary_counted_forward},
    {"counted_inverse", boundary_counted_inverse},
    {"redundant", boundary_redundant},
};

#define BOUNDARY_TEST_PARTS (EMBED_SIZEOF(s_boundary_parts) / EMBED_SIZEOF(s_boundary_parts[0]))

// the lines buffered so far written out and the line emptied: a suite's log grows as each part ends
static void boundary_lines_out(BoundaryResults *results)
{
    (void)(mmgr_line_ok(&results->line) &&
           (platform_line_out_put(results->line.out, mmgr_line_finish(&results->line)) == results->line.at));
    platform_line_flushed();
    results->line.at = 0ULL;
}

// RECORD_BOUNDARY_PART names the parts to run, separated by commas; every part runs in order where it is unset or
// empty. Each part draws from its own seed and answers the same alone as among the others. A name that is no part is
// a failed check
int program_main(int count, char **arguments)
{
    BoundaryResults results;
    results.checks = 0ULL;
    results.failures = 0ULL;
    results.line.capacity = BOUNDARY_TEST_LINE;
    results.line.out = (char *)platform_cell_taken((embed_word)BOUNDARY_TEST_LINE, platform_place_g_program_owner,
                                                   PLATFORM_TIER_TEMPORARY);
    results.line.at = 0ULL;
    if (results.line.out == EMBED_NULL)
    {
        return 2;
    }
    char named[256];
    const int every = platform_environment("RECORD_BOUNDARY_PART", named, EMBED_SIZEOF(named)) == 0ULL;
    unsigned int chosen = 0u;
    for (unsigned int part = 0u; (every == 0) && (part < BOUNDARY_TEST_PARTS); part += 1u)
    {
        const embed_word length = EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = s_boundary_parts[part].name,
                                             .cap = PLATFORM_TEXT_TO_TERMINATOR);
        for (const char *at = named; at != EMBED_NULL;
             at = EMBED_CALL(cellul.chr, CatenaFinitaCfg, .src = at, .cap = PLATFORM_TEXT_TO_TERMINATOR, .byte = ','))
        {
            at += (at[0] == ',') ? 1 : 0;
            if (EMBED_CALL(cellul.starts, CatenaFinitaCfg, .src = at, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                           .other = s_boundary_parts[part].name, .ci = EMBED_FALSE) &&
                ((at[length] == ',') || (at[length] == '\0')))
            {
                chosen |= 1u << part;
            }
        }
    }
    if (every != 0)
    {
        chosen = (1u << BOUNDARY_TEST_PARTS) - 1u;
    }
    boundary_check(&results, chosen != 0u, "RECORD_BOUNDARY_PART names a part of the test");
    // the matrices, their bands and their volumes are the host's alone and run beside every part
    boundary_matrices();
    boundary_bands(&results);
    boundary_volume(&results);
    boundary_lines_out(&results);
    // the count pass runs the chosen parts on the host first, and the job declares the most that the device holds at
    // once. Its checks and its text go back with it
    BoundaryResults counting = results;
    boundary_counting_set(1);
    for (unsigned int part = 0u; part < BOUNDARY_TEST_PARTS; part += 1u)
    {
        if ((chosen & (1u << part)) != 0u)
        {
            boundary_seed(part);
            s_boundary_parts[part].run(&counting);
        }
    }
    boundary_counting_set(0);
    char job_capacity[SIM_LINE_CAPACITY];
    SimResults job;
    sim_open(&job, job_capacity);
    const int admitted = sim_job_submit(&job, "record_boundary_test", count, arguments, boundary_counted());
    for (unsigned int part = 0u; (admitted != 0) && (part < BOUNDARY_TEST_PARTS); part += 1u)
    {
        if ((chosen & (1u << part)) != 0u)
        {
            boundary_seed(part);
            mmgr_line_put(&results.line, "  part ");
            mmgr_line_put(&results.line, s_boundary_parts[part].name);
            mmgr_line_ch(&results.line, '\n');
            s_boundary_parts[part].run(&results);
            boundary_lines_out(&results);
        }
    }
    sim_job_release(&job);
    sim_flush(&job);
    boundary_check(&results, (admitted != 0) && (job.failures == 0ULL),
                   "tessera: the device's daemon admits the test's job and it releases");
    mmgr_line_put(&results.line, "  record boundary test: ");
    mmgr_line_decimal(&results.line, results.checks, 1u);
    mmgr_line_put(&results.line, " checks, ");
    mmgr_line_decimal(&results.line, results.failures, 1u);
    mmgr_line_put(&results.line, " failed\n");
    (void)(mmgr_line_ok(&results.line) &&
           (platform_line_out_put(results.line.out, mmgr_line_finish(&results.line)) == results.line.at));
    platform_cell_released(results.line.out, platform_place_g_program_owner);
    return (results.failures == 0ULL) ? 0 : 1;
}

// The forward and inverse transforms

#define BOUNDARY_TEST_SEED 0xB0DA7C0FFEE5EEDULL

static unsigned long long s_boundary_state = BOUNDARY_TEST_SEED;

// the draws started again for part `part`: a part draws the same alone as among the others
static void boundary_seed(unsigned int part)
{
    s_boundary_state = BOUNDARY_TEST_SEED + part;
}

static unsigned int boundary_random(void)
{
    s_boundary_state ^= s_boundary_state << 13u;
    s_boundary_state ^= s_boundary_state >> 7u;
    s_boundary_state ^= s_boundary_state << 17u;
    return (unsigned int)(s_boundary_state >> 16u);
}

static void boundary_check(BoundaryResults *results, int passed, const char *what)
{
    results->checks += 1ULL;
    if (passed == 0)
    {
        results->failures += 1ULL;
        mmgr_line_put(&results->line, "  FAILED: ");
        mmgr_line_put(&results->line, what);
        mmgr_line_ch(&results->line, '\n');
    }
}

// a ratio in hundredths, as whole.fraction
static void boundary_hundredths(VerbaLinea *line, unsigned long long top, unsigned long long bottom)
{
    const unsigned long long hundredths = (bottom == 0ULL) ? 0ULL : (((100ULL * top) + (bottom / 2ULL)) / bottom);
    mmgr_line_decimal(line, hundredths / 100ULL, 1u);
    mmgr_line_ch(line, '.');
    mmgr_line_decimal(line, hundredths % 100ULL, 2u);
}

static unsigned int boundary_append(BoundaryProgram *program, EngineRecordOperation operation, unsigned int left,
                                    unsigned int right)
{
    if (program->count >= BOUNDARY_TEST_STEPS)
    {
        program->overflow = 1;
        return 0u;
    }
    program->steps[program->count] = EngineRecordStep{operation, left, right, 0u};
    program->count += 1u;
    return program->count - 1u;
}

static void boundary_output(BoundaryProgram *program, unsigned int step)
{
    if (program->output_count >= BOUNDARY_TEST_OUTPUTS)
    {
        program->overflow = 1;
        return;
    }
    program->outputs[program->output_count] = step;
    program->output_count += 1u;
}

// floor(v / 2^k), toward minus infinity, from record steps: the and with 2^k - 1 is v's residue, never negative, and
// v less it divides exactly
static unsigned int boundary_floor_shift(BoundaryProgram *program, unsigned int value, unsigned int shift)
{
    const unsigned int mask = boundary_append(program, ENGINE_RECORD_CONSTANT, (1u << shift) - 1u, 0u);
    const unsigned int residue = boundary_append(program, ENGINE_RECORD_AND, value, mask);
    const unsigned int difference = boundary_append(program, ENGINE_RECORD_DIFFERENCE, value, residue);
    const unsigned int power = boundary_append(program, ENGINE_RECORD_CONSTANT, 1u << shift, 0u);
    return boundary_append(program, ENGINE_RECORD_EXACT_QUOTIENT, difference, power);
}

// T over the registers of the samples in tower->low[0], `samples` of them over `levels` levels. Each level splits its
// band into highs d_j = x_(2j+1) - floor((x_2j + x_(2j+2)) / 2). Its lows are s_i = x_2i + floor((d_(i-1) + d_i + 2) /
// 4). The edges repeat their neighbor, as tower_*.cu does
static void boundary_forward(BoundaryProgram *program, BoundaryTower *tower, unsigned int samples, unsigned int levels)
{
    unsigned int count = samples;
    for (unsigned int level = 1u; level <= levels; level += 1u)
    {
        const unsigned int *const band = tower->low[level - 1u];
        const unsigned int highs = count / 2u;
        const unsigned int lows = (count + 1u) / 2u;
        // this level's highs begin at n / 2^level, the band's half
        unsigned int *const high = &tower->crystal[highs];
        for (unsigned int j = 0u; j < highs; j += 1u)
        {
            const unsigned int left = band[2u * j];
            const unsigned int right = (((2u * j) + 2u) < count) ? band[(2u * j) + 2u] : left;
            const unsigned int pair = boundary_append(program, ENGINE_RECORD_SUM, left, right);
            high[j] = boundary_append(program, ENGINE_RECORD_DIFFERENCE, band[(2u * j) + 1u],
                                      boundary_floor_shift(program, pair, 1u));
        }
        const unsigned int two = boundary_append(program, ENGINE_RECORD_CONSTANT, 2u, 0u);
        for (unsigned int i = 0u; i < lows; i += 1u)
        {
            const unsigned int before = (i > 0u) ? high[i - 1u] : high[0];
            const unsigned int after = (i < highs) ? high[i] : before;
            const unsigned int pair = boundary_append(program, ENGINE_RECORD_SUM, before, after);
            const unsigned int rounded = boundary_append(program, ENGINE_RECORD_SUM, pair, two);
            tower->low[level][i] =
                boundary_append(program, ENGINE_RECORD_SUM, band[2u * i], boundary_floor_shift(program, rounded, 2u));
        }
        count = lows;
    }
    for (unsigned int i = 0u; i < count; i += 1u)
    {
        tower->crystal[i] = tower->low[levels][i];
    }
}

// with a twin, a rebuilt register wrapped to its forward twin's width and one bit more: the value is the twin's. The
// wrap represents it exactly and the inverse stays as narrow as the forward
static unsigned int boundary_mirror(BoundaryProgram *program, unsigned int value, const BoundaryTower *twin,
                                    const EngineRecordKey *twin_key, unsigned int level, unsigned int at)
{
    if (twin == EMBED_NULL)
    {
        return value;
    }
    return boundary_append(program, ENGINE_RECORD_WRAP, value, twin_key->term[twin->low[level][at]].bits + 1u);
}

// T^-1 from the registers of a crystal, `samples` of them over `levels` levels, level by level from the boundary out.
// Each level gives x_2i = s_i - floor((d_(i-1) + d_i + 2) / 4). Then x_(2j+1) = d_j + floor((x_2j + x_(2j+2)) / 2).
// back->low[l] represents the band that the call makes again at level l
static void boundary_inverse(BoundaryProgram *program, const unsigned int *crystal, const BoundaryTower *twin,
                             const EngineRecordKey *twin_key, BoundaryTower *back, unsigned int samples,
                             unsigned int levels)
{
    unsigned int count = samples >> levels;
    for (unsigned int i = 0u; i < count; i += 1u)
    {
        back->low[levels][i] = crystal[i];
    }
    for (unsigned int level = levels; level >= 1u; level -= 1u)
    {
        const unsigned int *const band = back->low[level];
        // this level's highs begin at n / 2^level, the band's count
        const unsigned int *const high = &crystal[count];
        const unsigned int two = boundary_append(program, ENGINE_RECORD_CONSTANT, 2u, 0u);
        unsigned int even[BOUNDARY_TEST_SAMPLES];
        for (unsigned int i = 0u; i < count; i += 1u)
        {
            const unsigned int before = (i > 0u) ? high[i - 1u] : high[0];
            const unsigned int pair = boundary_append(program, ENGINE_RECORD_SUM, before, high[i]);
            const unsigned int rounded = boundary_append(program, ENGINE_RECORD_SUM, pair, two);
            const unsigned int rebuilt =
                boundary_append(program, ENGINE_RECORD_DIFFERENCE, band[i], boundary_floor_shift(program, rounded, 2u));
            even[i] = boundary_mirror(program, rebuilt, twin, twin_key, level - 1u, 2u * i);
        }
        for (unsigned int j = 0u; j < count; j += 1u)
        {
            const unsigned int left = even[j];
            const unsigned int right = ((j + 1u) < count) ? even[j + 1u] : left;
            const unsigned int pair = boundary_append(program, ENGINE_RECORD_SUM, left, right);
            const unsigned int rebuilt =
                boundary_append(program, ENGINE_RECORD_SUM, high[j], boundary_floor_shift(program, pair, 1u));
            back->low[level - 1u][(2u * j) + 1u] =
                boundary_mirror(program, rebuilt, twin, twin_key, level - 1u, (2u * j) + 1u);
            back->low[level - 1u][2u * j] = even[j];
        }
        count *= 2u;
    }
}

// the tower's own floor shift, as tower_*.cu computes it on the device
static long long boundary_tower_shift(long long value, unsigned int shift)
{
    return (value >= 0LL) ? (value >> shift) : -(((-value) + (1LL << shift) - 1LL) >> shift);
}

// the host's T on long long, the oracle for the record floors
static void boundary_host_forward(const long long *samples, long long *crystal)
{
    long long band[BOUNDARY_TEST_SAMPLES];
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = band, .src = samples, .bytes = EMBED_SIZEOF(band));
    unsigned int count = BOUNDARY_TEST_SAMPLES;
    for (unsigned int level = 1u; level <= BOUNDARY_TEST_LEVELS; level += 1u)
    {
        const unsigned int highs = count / 2u;
        const unsigned int lows = (count + 1u) / 2u;
        long long *const high = &crystal[highs];
        for (unsigned int j = 0u; j < highs; j += 1u)
        {
            const long long left = band[2u * j];
            const long long right = (((2u * j) + 2u) < count) ? band[(2u * j) + 2u] : left;
            high[j] = band[(2u * j) + 1u] - boundary_tower_shift(left + right, 1u);
        }
        for (unsigned int i = 0u; i < lows; i += 1u)
        {
            const long long before = (i > 0u) ? high[i - 1u] : high[0];
            const long long after = (i < highs) ? high[i] : before;
            band[i] = band[2u * i] + boundary_tower_shift(before + after + 2LL, 2u);
        }
        count = lows;
    }
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = crystal, .src = band,
               .bytes = (embed_word)count * EMBED_SIZEOF(long long));
}

// the host's T^-1 on long long
static void boundary_host_inverse(const long long *crystal, long long *samples)
{
    long long band[BOUNDARY_TEST_SAMPLES];
    unsigned int count = BOUNDARY_TEST_SAMPLES >> BOUNDARY_TEST_LEVELS;
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = band, .src = crystal,
               .bytes = (embed_word)count * EMBED_SIZEOF(long long));
    for (unsigned int level = BOUNDARY_TEST_LEVELS; level >= 1u; level -= 1u)
    {
        const long long *const high = &crystal[count];
        long long even[BOUNDARY_TEST_SAMPLES];
        for (unsigned int i = 0u; i < count; i += 1u)
        {
            const long long before = (i > 0u) ? high[i - 1u] : high[0];
            even[i] = band[i] - boundary_tower_shift(before + high[i] + 2LL, 2u);
        }
        for (unsigned int j = 0u; j < count; j += 1u)
        {
            const long long right = ((j + 1u) < count) ? even[j + 1u] : even[j];
            band[(2u * j) + 1u] = high[j] + boundary_tower_shift(even[j] + right, 1u);
            band[2u * j] = even[j];
        }
        count *= 2u;
    }
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = samples, .src = band, .bytes = EMBED_SIZEOF(band));
}

// the matrices: the image of 2^RANGE e_i under each map. Every floor divides a multiple of its power there. The
// host's floors are exact and each column is 2^RANGE times the rational map's.
static void boundary_matrices(void)
{
    for (unsigned int input = 0u; input < BOUNDARY_TEST_SAMPLES; input += 1u)
    {
        long long unit[BOUNDARY_TEST_SAMPLES];
        long long forward[BOUNDARY_TEST_SAMPLES];
        long long inverse[BOUNDARY_TEST_SAMPLES];
        EMBED_CALL(memor.set, MemoriaCfg, .dst = unit, .bytes = EMBED_SIZEOF(unit), .val = 0);
        unit[input] = 1LL << BOUNDARY_TEST_RANGE;
        boundary_host_forward(unit, forward);
        boundary_host_inverse(unit, inverse);
        for (unsigned int output = 0u; output < BOUNDARY_TEST_SAMPLES; output += 1u)
        {
            s_boundary_forward_matrix[output][input] = forward[output];
            s_boundary_inverse_matrix[output][input] = inverse[output];
        }
    }
}

// the 2-adic valuation of a nonzero value: the index of its lowest set bit
static int boundary_valuation(long long value)
{
    // the low bits of the magnitude are those of the value, and the call reads the two's complement word as it is
    unsigned long long word = (unsigned long long)value;
    int valuation = 0;
    while ((word & 1ULL) == 0ULL)
    {
        word >>= 1u;
        valuation += 1;
    }
    return valuation;
}

// how many bits below an input flip a row of the matrix reaches: REACH less the least valuation over its entries
static int boundary_row_range(const long long (*matrix)[BOUNDARY_TEST_SAMPLES], unsigned int output)
{
    int range = -1000;
    for (unsigned int input = 0u; input < BOUNDARY_TEST_SAMPLES; input += 1u)
    {
        const long long entry = matrix[output][input];
        const int here = (entry == 0LL) ? -1000 : ((int)BOUNDARY_TEST_RANGE - boundary_valuation(entry));
        range = (here > range) ? here : range;
    }
    return range;
}

static int boundary_encode(const BoundaryProgram *program, unsigned int count, unsigned int fields,
                           EngineRecordKey *key, EngineError *error)
{
    unsigned int field_bits[BOUNDARY_TEST_SAMPLES];
    for (unsigned int at = 0u; at < fields; at += 1u)
    {
        field_bits[at] = BOUNDARY_TEST_FIELD_BITS;
    }
    const KeymathRecordRequest encode_request = {
        program->steps,        count,      field_bits, fields, 1u,   program->outputs,
        program->output_count, EMBED_NULL, 0u,         key,    error};
    return keymath_record_encode(&encode_request) != KEYMATH_ERROR;
}

// The load, the run and the read, the precision and the bands

// The count pass. While it is on, a load or a run on the device takes no cell. It adds what the device would take to
// the most bytes, and a run on the device gives the records of the host
static int s_boundary_counting = 0;
static unsigned long long s_boundary_counted = 0ULL;

static void boundary_counting_set(int counting)
{
    s_boundary_counting = counting;
}

static unsigned long long boundary_counted(void)
{
    return s_boundary_counted;
}

static void boundary_count(unsigned long long bytes)
{
    s_boundary_counted = (bytes > s_boundary_counted) ? bytes : s_boundary_counted;
}

// each field its own 32-bit word, `fields` words a lane, arranged with register reuse
static int boundary_load(const BoundaryProgram *program, unsigned int fields, BoundaryLoaded *loaded)
{
    EMBED_CALL(memor.set, MemoriaCfg, .dst = loaded, .bytes = EMBED_SIZEOF(*loaded), .val = 0);
    if ((program->overflow != 0) ||
        (boundary_encode(program, program->count, fields, &loaded->key, &loaded->error) == 0))
    {
        return 0;
    }
    unsigned int field_offset[BOUNDARY_TEST_SAMPLES];
    for (unsigned int at = 0u; at < fields; at += 1u)
    {
        field_offset[at] = 32u * at;
    }
    unsigned int in_limbs[ENGINE_RECORD_MEMBERS_MAX] = {fields, 0u, 0u};
    const KeyScheduleRecordRequest layout_request = {&loaded->key,    field_offset,  fields, in_limbs, 1,
                                                     &loaded->layout, &loaded->error};
    if (key_schedule_record_layout(&layout_request) == KEY_SCHEDULE_ERROR)
    {
        keymath_record_release(&loaded->key);
        return 0;
    }
    if (s_boundary_counting != 0)
    {
        boundary_count(cycle_record_load_bytes(&loaded->layout));
        loaded->record = EMBED_NULL;
        return 1;
    }
    if (cycle_record_load(&loaded->layout, &loaded->record, &loaded->error) == CYCLE_ERROR)
    {
        key_schedule_record_release(&loaded->layout);
        keymath_record_release(&loaded->key);
        return 0;
    }
    return 1;
}

static void boundary_free(BoundaryLoaded *loaded)
{
    cycle_record_release(loaded->record);
    key_schedule_record_release(&loaded->layout);
    keymath_record_release(&loaded->key);
}

// run a loaded program over `count` atoms on the host and on the device; 1 where both ran and their records agree
// word for word
static int boundary_run(BoundaryLoaded *loaded, const unsigned int *atoms, unsigned int count, unsigned int *host_out,
                        unsigned int *device_out)
{
    const unsigned int in_limbs = loaded->layout.in_limbs[0];
    const unsigned int out_limbs = loaded->layout.out_limbs;
    const CycleRecordHostRequest host = {
        &loaded->layout, {atoms, EMBED_NULL, EMBED_NULL}, {count, 0ULL, 0ULL}, EMBED_NULL, count, host_out,
        &loaded->error};
    const int host_ran = cycle_record_run_host(&host) != CYCLE_ERROR;
    if (s_boundary_counting != 0)
    {
        // the record, the atoms and the records of the run, and the cells of the run
        boundary_count(cycle_record_bytes(&loaded->layout) +
                       platform_cell_bytes((unsigned long long)count * in_limbs * EMBED_SIZEOF(unsigned int)) +
                       platform_cell_bytes((unsigned long long)count * out_limbs * EMBED_SIZEOF(unsigned int)) +
                       cycle_record_run_bytes(out_limbs, count));
        if (host_ran != 0)
        {
            EMBED_CALL(memor.cpy, MemoriaCfg, .dst = device_out, .src = host_out,
                       .bytes = (embed_word)count * out_limbs * EMBED_SIZEOF(unsigned int));
        }
        return host_ran;
    }
    unsigned int *device_atoms = EMBED_NULL;
    unsigned int *device_record = EMBED_NULL;
    int ok =
        (platform_device_room_taken((embed_word)count * in_limbs * EMBED_SIZEOF(unsigned int),
                                    platform_place_g_program_owner, 1, (void **)&device_atoms)) &&
        (platform_device_room_taken((embed_word)count * out_limbs * EMBED_SIZEOF(unsigned int),
                                    platform_place_g_program_owner, 1, (void **)&device_record)) &&
        (platform_device_crossed_into(device_atoms, atoms, (embed_word)count * in_limbs * EMBED_SIZEOF(unsigned int)));
    if (ok != 0)
    {
        const CycleRecordRunRequest run = {loaded->record,
                                           {device_atoms, EMBED_NULL, EMBED_NULL},
                                           {count, 0ULL, 0ULL},
                                           EMBED_NULL,
                                           count,
                                           device_record,
                                           &loaded->error};
        ok = cycle_record_run(&run) != CYCLE_ERROR;
        ok = ok && (platform_device_crossed_out(device_out, device_record,
                                                (embed_word)count * out_limbs * EMBED_SIZEOF(unsigned int)));
    }
    platform_device_given(device_atoms, platform_place_g_program_owner);
    platform_device_given(device_record, platform_place_g_program_owner);
    return (host_ran != 0) && (ok != 0) &&
           (EMBED_CALL(memor.cmp, MemoriaCfg, .src = host_out, .other = device_out,
                       .bytes = (embed_word)count * out_limbs * EMBED_SIZEOF(unsigned int)) == 0);
}

// a field's word: the value's low 24 bits of two's complement
static unsigned int boundary_word(long long value)
{
    // the mask retains the low 24 bits, the field's whole content
    return (unsigned int)((unsigned long long)value & ((1ULL << BOUNDARY_TEST_FIELD_BITS) - 1ULL));
}

// the word of a field as a signed value: the call takes 2^24 off where its top bit is on
static long long boundary_field(unsigned int word)
{
    const long long raw = (long long)word;
    return ((word >> (BOUNDARY_TEST_FIELD_BITS - 1u)) != 0u) ? (raw - (1LL << BOUNDARY_TEST_FIELD_BITS)) : raw;
}

// one output's value from a lane's record: its out_bits of two's complement, the top written bit the sign. Every
// output here is 64 bits or narrower, which the caller verifies before reading.
static long long boundary_read(const unsigned int *record, const DeviceRecordStep *step)
{
    unsigned long long raw = 0ULL;
    for (unsigned int bit = 0u; bit < step->out_bits; bit += 1u)
    {
        const unsigned int from = step->out_offset + bit;
        raw |= (unsigned long long)((record[from / 32u] >> (from % 32u)) & 1u) << bit;
    }
    if ((step->out_bits < 64u) && (((raw >> (step->out_bits - 1u)) & 1u) != 0ULL))
    {
        raw |= ~0ULL << step->out_bits;
    }
    // the word is the value's two's complement. The conversion reads it back signed
    return (long long)raw;
}

// every output of a loaded program fits the oracle's 64-bit word
static int boundary_narrow_enough(const BoundaryLoaded *loaded, const BoundaryProgram *program)
{
    int passed = 1;
    for (unsigned int output = 0u; output < program->output_count; output += 1u)
    {
        passed = passed && (loaded->layout.step_table[program->outputs[output]].out_bits <= 64u);
    }
    return passed;
}

// flip one input bit b per lane pair and read the move at the first n outputs. For b >= REACH the move must be
// exactly 2^b times column i of the map's matrix. For every b it must lie at bit b - bound or above. Each lane must
// also equal the host's map, and with readback the next n outputs must return the inputs. The greatest reach met
// comes back in range_seen.
static void boundary_precision(BoundaryResults *results, BoundaryLoaded *loaded, const BoundaryProgram *program,
                               BoundaryMap map, const long long (*matrix)[BOUNDARY_TEST_SAMPLES], unsigned int bound,
                               int readback, const char *name, int *range_seen)
{
    const unsigned int n = BOUNDARY_TEST_SAMPLES;
    const unsigned int lanes = 2u * BOUNDARY_TEST_PAIRS;
    const unsigned int out_limbs = loaded->layout.out_limbs;
    unsigned int *const atoms = (unsigned int *)platform_cell_cleared(
        (embed_word)lanes * n, EMBED_SIZEOF(unsigned int), platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    unsigned int *const host_out =
        (unsigned int *)platform_cell_cleared((embed_word)lanes * out_limbs, EMBED_SIZEOF(unsigned int),
                                              platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    unsigned int *const device_out =
        (unsigned int *)platform_cell_cleared((embed_word)lanes * out_limbs, EMBED_SIZEOF(unsigned int),
                                              platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    unsigned int *const flip_at = (unsigned int *)platform_cell_cleared(
        BOUNDARY_TEST_PAIRS, EMBED_SIZEOF(unsigned int), platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    unsigned int *const flip_bit = (unsigned int *)platform_cell_cleared(
        BOUNDARY_TEST_PAIRS, EMBED_SIZEOF(unsigned int), platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    const int buffers = (atoms != EMBED_NULL) && (host_out != EMBED_NULL) && (device_out != EMBED_NULL) &&
                        (flip_at != EMBED_NULL) && (flip_bit != EMBED_NULL);
    for (unsigned int pair = 0u; (buffers != 0) && (pair < BOUNDARY_TEST_PAIRS); pair += 1u)
    {
        unsigned int *const base = &atoms[(embed_word)(2u * pair) * n];
        unsigned int *const moved = &atoms[(embed_word)((2u * pair) + 1u) * n];
        for (unsigned int at = 0u; at < n; at += 1u)
        {
            base[at] = boundary_random() & ((1u << BOUNDARY_TEST_FIELD_BITS) - 1u);
            moved[at] = base[at];
        }
        flip_at[pair] = boundary_random() % n;
        flip_bit[pair] = boundary_random() % (BOUNDARY_TEST_FLIP_TOP + 1u);
        moved[flip_at[pair]] ^= 1u << flip_bit[pair];
    }
    const int ran = (buffers != 0) && (boundary_run(loaded, atoms, lanes, host_out, device_out) != 0);
    const int narrow = boundary_narrow_enough(loaded, program);
    unsigned int mapped = 0u;
    unsigned int returned = 0u;
    unsigned int lawful = 0u;
    unsigned int lawful_pairs = 0u;
    unsigned int bounded = 0u;
    // a single flipped bit must move some output: the map is one to one. No flip leaves the image unchanged
    unsigned int changed = 0u;
    int seen = -1000;
    for (unsigned int pair = 0u; (ran != 0) && (narrow != 0) && (pair < BOUNDARY_TEST_PAIRS); pair += 1u)
    {
        long long out[2][BOUNDARY_TEST_SAMPLES];
        for (unsigned int side = 0u; side < 2u; side += 1u)
        {
            const unsigned int lane = (2u * pair) + side;
            const unsigned int *const record = &device_out[(embed_word)lane * out_limbs];
            long long in[BOUNDARY_TEST_SAMPLES];
            long long expected[BOUNDARY_TEST_SAMPLES];
            for (unsigned int at = 0u; at < n; at += 1u)
            {
                in[at] = boundary_field(atoms[((embed_word)lane * n) + at]);
            }
            map(in, expected);
            int equal = 1;
            int back = 1;
            for (unsigned int at = 0u; at < n; at += 1u)
            {
                out[side][at] = boundary_read(record, &loaded->layout.step_table[program->outputs[at]]);
                equal = equal && (out[side][at] == expected[at]);
                if (readback != 0)
                {
                    back =
                        back && (boundary_read(record, &loaded->layout.step_table[program->outputs[n + at]]) == in[at]);
                }
            }
            mapped += (equal != 0) ? 1u : 0u;
            returned += (back != 0) ? 1u : 0u;
        }
        const unsigned int input = flip_at[pair];
        const unsigned int bit = flip_bit[pair];
        // a set bit cleared moves the value down by 2^b, a clear bit set moves it up
        const long long sign = (((atoms[((embed_word)(2u * pair) * n) + input] >> bit) & 1u) != 0u) ? -1LL : 1LL;
        const int in_law = bit >= BOUNDARY_TEST_RANGE;
        int law = 1;
        int within = 1;
        int moved_any = 0;
        for (unsigned int at = 0u; at < n; at += 1u)
        {
            const long long move = out[1][at] - out[0][at];
            moved_any = moved_any || (move != 0LL);
            if (in_law != 0)
            {
                law = law && (move == (sign * matrix[at][input] * (1LL << (bit - BOUNDARY_TEST_RANGE))));
            }
            if (move != 0LL)
            {
                const int range = (int)bit - boundary_valuation(move);
                within = within && (range <= (int)bound);
                seen = (range > seen) ? range : seen;
            }
        }
        lawful_pairs += (in_law != 0) ? 1u : 0u;
        lawful += ((in_law != 0) && (law != 0)) ? 1u : 0u;
        bounded += (within != 0) ? 1u : 0u;
        changed += (moved_any != 0) ? 1u : 0u;
    }
    *range_seen = seen;
    mmgr_line_put(&results->line, "  ");
    mmgr_line_put(&results->line, name);
    mmgr_line_put(&results->line, ": ");
    mmgr_line_decimal(&results->line, program->count, 1u);
    mmgr_line_put(&results->line, " steps, file ");
    mmgr_line_decimal(&results->line, loaded->layout.file_limbs, 1u);
    mmgr_line_put(&results->line, " limbs; ");
    mmgr_line_decimal(&results->line, mapped, 1u);
    mmgr_line_put(&results->line, " of ");
    mmgr_line_decimal(&results->line, lanes, 1u);
    mmgr_line_put(&results->line, " lanes equal the host's map");
    if (readback != 0)
    {
        mmgr_line_put(&results->line, ", ");
        mmgr_line_decimal(&results->line, returned, 1u);
        mmgr_line_put(&results->line, " return their crystal exactly");
    }
    mmgr_line_put(&results->line, "\n    flips: ");
    mmgr_line_decimal(&results->line, lawful, 1u);
    mmgr_line_put(&results->line, " of ");
    mmgr_line_decimal(&results->line, lawful_pairs, 1u);
    mmgr_line_put(&results->line, " at bit 12 or above move by exactly 2^b M e_i; ");
    mmgr_line_decimal(&results->line, bounded, 1u);
    mmgr_line_put(&results->line, " of ");
    mmgr_line_decimal(&results->line, BOUNDARY_TEST_PAIRS, 1u);
    mmgr_line_put(&results->line, " reach no further than ");
    mmgr_line_decimal(&results->line, bound, 1u);
    mmgr_line_put(&results->line, " bits below the flip; the furthest reach met is ");
    mmgr_line_decimal_signed(&results->line, seen);
    mmgr_line_put(&results->line, "; ");
    mmgr_line_decimal(&results->line, changed, 1u);
    mmgr_line_put(&results->line, " of ");
    mmgr_line_decimal(&results->line, BOUNDARY_TEST_PAIRS, 1u);
    mmgr_line_put(&results->line, " flips change the image\n");
    boundary_check(results, ran != 0,
                   "the program runs on the host and the device, and the records agree word for word");
    boundary_check(results, narrow != 0, "every output fits a 64-bit word");
    boundary_check(results, mapped == lanes, "every lane equals the host's map");
    if (readback != 0)
    {
        boundary_check(results, returned == lanes,
                       "a crystal written onto the boundary is read back exactly: T . T^-1 = id");
    }
    boundary_check(results, (lawful_pairs != 0u) && (lawful == lawful_pairs),
                   "a flip at bit 3L or above moves the outputs by exactly 2^b times the matrix's column");
    boundary_check(results, bounded == BOUNDARY_TEST_PAIRS, "no flip reaches further below itself than the bound");
    boundary_check(results, changed == BOUNDARY_TEST_PAIRS,
                   "every single flipped bit changes the image: the map is one to one");
    platform_cell_released(atoms, platform_place_g_program_owner);
    platform_cell_released(host_out, platform_place_g_program_owner);
    platform_cell_released(device_out, platform_place_g_program_owner);
    platform_cell_released(flip_at, platform_place_g_program_owner);
    platform_cell_released(flip_bit, platform_place_g_program_owner);
}

// the crystal band a coefficient lies in: 0 for the level-L lows, l for the highs of level l
static unsigned int boundary_band(unsigned int at)
{
    if (at < (BOUNDARY_TEST_SAMPLES >> BOUNDARY_TEST_LEVELS))
    {
        return 0u;
    }
    unsigned int level = BOUNDARY_TEST_LEVELS;
    while (at >= (BOUNDARY_TEST_SAMPLES >> (level - 1u)))
    {
        level -= 1u;
    }
    return level;
}

// T's range read off its matrix per band, against the count: 3L for the level-L lows, 3l - 2 for the highs of level l
static void boundary_bands(BoundaryResults *results)
{
    int range[BOUNDARY_TEST_LEVELS + 1u];
    for (unsigned int band = 0u; band <= BOUNDARY_TEST_LEVELS; band += 1u)
    {
        range[band] = -1000;
    }
    int inverse_range = -1000;
    for (unsigned int at = 0u; at < BOUNDARY_TEST_SAMPLES; at += 1u)
    {
        const unsigned int band = boundary_band(at);
        const int here = boundary_row_range(s_boundary_forward_matrix, at);
        range[band] = (here > range[band]) ? here : range[band];
        const int back = boundary_row_range(s_boundary_inverse_matrix, at);
        inverse_range = (back > inverse_range) ? back : inverse_range;
    }
    int counted = range[0] == (int)(3u * BOUNDARY_TEST_LEVELS);
    mmgr_line_put(&results->line, "  bands: T's matrix reaches ");
    mmgr_line_decimal_signed(&results->line, range[0]);
    mmgr_line_put(&results->line, " bits from the level-4 lows, and from the highs of levels 4 to 1");
    for (unsigned int level = BOUNDARY_TEST_LEVELS; level >= 1u; level -= 1u)
    {
        mmgr_line_ch(&results->line, ' ');
        mmgr_line_decimal_signed(&results->line, range[level]);
        counted = counted && (range[level] == ((3 * (int)level) - 2));
    }
    mmgr_line_put(&results->line, "; T^-1's matrix reaches ");
    mmgr_line_decimal_signed(&results->line, inverse_range);
    mmgr_line_put(&results->line, " bits\n");
    boundary_check(results, counted, "T's range is 3l at the level-l lows and 3l - 2 at its highs, on the matrix");
    boundary_check(results, inverse_range == (int)BOUNDARY_TEST_INVERSE_RANGE, "T^-1's range is L + 2, on the matrix");
}

// Written, read off, through and the identity

// write onto the boundary and read back: the fields are a crystal, T^-1 rebuilds the samples and T the crystal again.
// Flips of the crystal's bits are T^-1's precision.
static void boundary_written(BoundaryResults *results)
{
    BoundaryProgram *const program = (BoundaryProgram *)platform_cell_cleared(
        1u, EMBED_SIZEOF(BoundaryProgram), platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    BoundaryTower *const back = (BoundaryTower *)platform_cell_cleared(
        1u, EMBED_SIZEOF(BoundaryTower), platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    BoundaryTower *const again = (BoundaryTower *)platform_cell_cleared(
        1u, EMBED_SIZEOF(BoundaryTower), platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    if ((program == EMBED_NULL) || (back == EMBED_NULL) || (again == EMBED_NULL))
    {
        boundary_check(results, 0, "the written boundary is allocated");
        platform_cell_released(program, platform_place_g_program_owner);
        platform_cell_released(back, platform_place_g_program_owner);
        platform_cell_released(again, platform_place_g_program_owner);
        return;
    }
    unsigned int crystal[BOUNDARY_TEST_SAMPLES];
    for (unsigned int at = 0u; at < BOUNDARY_TEST_SAMPLES; at += 1u)
    {
        crystal[at] = boundary_append(program, ENGINE_RECORD_FIELD_SIGNED, at, 0u);
    }
    boundary_inverse(program, crystal, EMBED_NULL, EMBED_NULL, back, BOUNDARY_TEST_SAMPLES, BOUNDARY_TEST_LEVELS);
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = again->low[0], .src = back->low[0], .bytes = EMBED_SIZEOF(again->low[0]));
    boundary_forward(program, again, BOUNDARY_TEST_SAMPLES, BOUNDARY_TEST_LEVELS);
    for (unsigned int at = 0u; at < BOUNDARY_TEST_SAMPLES; at += 1u)
    {
        boundary_output(program, back->low[0][at]);
    }
    for (unsigned int at = 0u; at < BOUNDARY_TEST_SAMPLES; at += 1u)
    {
        boundary_output(program, again->crystal[at]);
    }
    BoundaryLoaded loaded;
    const int loads = boundary_load(program, BOUNDARY_TEST_SAMPLES, &loaded);
    boundary_check(results, loads, "T^-1 then T over a written crystal encodes, arranges with reuse and loads");
    if (loads != 0)
    {
        int range = 0;
        boundary_precision(results, &loaded, program, boundary_host_inverse, s_boundary_inverse_matrix,
                           BOUNDARY_TEST_INVERSE_RANGE, 1, "written (T^-1 then T)", &range);
        boundary_check(results, range == (int)BOUNDARY_TEST_INVERSE_RANGE, "T^-1's range L + 2 is met on the device");
        boundary_free(&loaded);
    }
    platform_cell_released(program, platform_place_g_program_owner);
    platform_cell_released(back, platform_place_g_program_owner);
    platform_cell_released(again, platform_place_g_program_owner);
}

// T alone over the samples: its precision, then what passes through it, then the identity null permutations take
static void boundary_through(BoundaryResults *results, BoundaryLoaded *loaded, const BoundaryProgram *program);

static void boundary_identity(BoundaryResults *results, BoundaryLoaded *loaded, const BoundaryProgram *program);

static void boundary_read_off(BoundaryResults *results)
{
    BoundaryProgram *const program = (BoundaryProgram *)platform_cell_cleared(
        1u, EMBED_SIZEOF(BoundaryProgram), platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    BoundaryTower *const tower = (BoundaryTower *)platform_cell_cleared(
        1u, EMBED_SIZEOF(BoundaryTower), platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    if ((program == EMBED_NULL) || (tower == EMBED_NULL))
    {
        boundary_check(results, 0, "the forward tower is allocated");
        platform_cell_released(program, platform_place_g_program_owner);
        platform_cell_released(tower, platform_place_g_program_owner);
        return;
    }
    for (unsigned int at = 0u; at < BOUNDARY_TEST_SAMPLES; at += 1u)
    {
        tower->low[0][at] = boundary_append(program, ENGINE_RECORD_FIELD_SIGNED, at, 0u);
    }
    boundary_forward(program, tower, BOUNDARY_TEST_SAMPLES, BOUNDARY_TEST_LEVELS);
    for (unsigned int at = 0u; at < BOUNDARY_TEST_SAMPLES; at += 1u)
    {
        boundary_output(program, tower->crystal[at]);
    }
    BoundaryLoaded loaded;
    const int loads = boundary_load(program, BOUNDARY_TEST_SAMPLES, &loaded);
    boundary_check(results, loads, "T over 64 samples encodes, arranges with reuse and loads");
    if (loads != 0)
    {
        int range = 0;
        boundary_precision(results, &loaded, program, boundary_host_forward, s_boundary_forward_matrix,
                           BOUNDARY_TEST_RANGE, 0, "read off (T)", &range);
        boundary_check(results, range == (int)BOUNDARY_TEST_RANGE, "T's range 3L is met on the device");
        boundary_through(results, &loaded, program);
        boundary_identity(results, &loaded, program);
        boundary_free(&loaded);
    }
    platform_cell_released(program, platform_place_g_program_owner);
    platform_cell_released(tower, platform_place_g_program_owner);
}

// What goes through T, one type for each quarter of the pairs. A constant c that the test adds to every sample must
// move only the lows of the crystal, each by c. A vector 2^(3L) z must move the crystal by M z exactly. The test counts
// the pairs where negation and a product with 2 go through
static void boundary_through(BoundaryResults *results, BoundaryLoaded *loaded, const BoundaryProgram *program)
{
    const unsigned int n = BOUNDARY_TEST_SAMPLES;
    const unsigned int lows = BOUNDARY_TEST_SAMPLES >> BOUNDARY_TEST_LEVELS;
    const unsigned int lanes = 2u * BOUNDARY_TEST_PAIRS;
    const unsigned int out_limbs = loaded->layout.out_limbs;
    unsigned int *const atoms = (unsigned int *)platform_cell_cleared(
        (embed_word)lanes * n, EMBED_SIZEOF(unsigned int), platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    unsigned int *const host_out =
        (unsigned int *)platform_cell_cleared((embed_word)lanes * out_limbs, EMBED_SIZEOF(unsigned int),
                                              platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    unsigned int *const device_out =
        (unsigned int *)platform_cell_cleared((embed_word)lanes * out_limbs, EMBED_SIZEOF(unsigned int),
                                              platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    long long *const added =
        (long long *)platform_cell_cleared((embed_word)BOUNDARY_TEST_PAIRS * n, EMBED_SIZEOF(long long),
                                           platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    const int buffers =
        (atoms != EMBED_NULL) && (host_out != EMBED_NULL) && (device_out != EMBED_NULL) && (added != EMBED_NULL);
    for (unsigned int pair = 0u; (buffers != 0) && (pair < BOUNDARY_TEST_PAIRS); pair += 1u)
    {
        const unsigned int type = pair % 4u;
        // a constant below 2^19 in magnitude, shared by every sample
        const long long constant = (long long)(boundary_random() & 0xFFFFFu) - (1LL << 19u);
        for (unsigned int at = 0u; at < n; at += 1u)
        {
            // a base sample below 2^21 in magnitude. Every moved sample stays inside the field
            const long long base = (long long)(boundary_random() & 0x3FFFFFu) - (1LL << 21u);
            long long moved = base;
            if (type == 0u)
            {
                added[((embed_word)pair * n) + at] = constant;
                moved = base + constant;
            }
            else if (type == 1u)
            {
                const long long lattice = (long long)(boundary_random() & 0xFFu) - 128LL;
                added[((embed_word)pair * n) + at] = lattice;
                moved = base + (lattice * (1LL << BOUNDARY_TEST_RANGE));
            }
            else if (type == 2u)
            {
                moved = -base;
            }
            else
            {
                moved = 2LL * base;
            }
            atoms[((embed_word)(2u * pair) * n) + at] = boundary_word(base);
            atoms[((embed_word)((2u * pair) + 1u) * n) + at] = boundary_word(moved);
        }
    }
    const int ran = (buffers != 0) && (boundary_run(loaded, atoms, lanes, host_out, device_out) != 0);
    unsigned int passed[4] = {0u, 0u, 0u, 0u};
    for (unsigned int pair = 0u; (ran != 0) && (pair < BOUNDARY_TEST_PAIRS); pair += 1u)
    {
        const unsigned int type = pair % 4u;
        const unsigned int *const base = &device_out[(embed_word)(2u * pair) * out_limbs];
        const unsigned int *const moved = &device_out[(embed_word)((2u * pair) + 1u) * out_limbs];
        int passes = 1;
        for (unsigned int at = 0u; at < n; at += 1u)
        {
            const DeviceRecordStep *const step = &loaded->layout.step_table[program->outputs[at]];
            const long long before = boundary_read(base, step);
            const long long after = boundary_read(moved, step);
            long long expected = 0LL;
            if (type == 0u)
            {
                expected = before + ((at < lows) ? added[(embed_word)pair * n] : 0LL);
            }
            else if (type == 1u)
            {
                expected = before;
                for (unsigned int input = 0u; input < n; input += 1u)
                {
                    expected += s_boundary_forward_matrix[at][input] * added[((embed_word)pair * n) + input];
                }
            }
            else if (type == 2u)
            {
                expected = -before;
            }
            else
            {
                expected = 2LL * before;
            }
            passes = passes && (after == expected);
        }
        passed[type] += (passes != 0) ? 1u : 0u;
    }
    const unsigned int each = BOUNDARY_TEST_PAIRS / 4u;
    mmgr_line_put(&results->line, "  through T, of ");
    mmgr_line_decimal(&results->line, each, 1u);
    mmgr_line_put(&results->line, " pairs each: a constant lands on the lows alone on ");
    mmgr_line_decimal(&results->line, passed[0], 1u);
    mmgr_line_put(&results->line, ", 2^12 z lands as M z on ");
    mmgr_line_decimal(&results->line, passed[1], 1u);
    mmgr_line_put(&results->line, "; negation passes on ");
    mmgr_line_decimal(&results->line, passed[2], 1u);
    mmgr_line_put(&results->line, ", doubling on ");
    mmgr_line_decimal(&results->line, passed[3], 1u);
    mmgr_line_ch(&results->line, '\n');
    boundary_check(results, ran != 0, "the pairs run on the host and the device, word for word");
    boundary_check(results, passed[0] == each, "a constant on every sample moves only the crystal's lows, each by it");
    boundary_check(results, passed[1] == each, "a vector in 2^(3L) Z^n moves the crystal by M times it exactly");
    boundary_check(results, (passed[2] < each) && (passed[3] < each), "negation and doubling do not pass through T");
    platform_cell_released(atoms, platform_place_g_program_owner);
    platform_cell_released(host_out, platform_place_g_program_owner);
    platform_cell_released(device_out, platform_place_g_program_owner);
    platform_cell_released(added, platform_place_g_program_owner);
}

// one lane's samples in a complexity class: 0 a ramp, 1 a ramp +-8, 2 a ramp +-1024, 3 noise over the field
static void boundary_class_fill(unsigned int *atom, unsigned int type)
{
    const long long start = (long long)(boundary_random() & 0xFFFFFu) - (1LL << 19u);
    const long long slope = (long long)(boundary_random() & 0xFFFu) - 2048LL;
    for (unsigned int at = 0u; at < BOUNDARY_TEST_SAMPLES; at += 1u)
    {
        long long value = start + (slope * (long long)at);
        if (type == 1u)
        {
            value += (long long)(boundary_random() % 17u) - 8LL;
        }
        else if (type == 2u)
        {
            value += (long long)(boundary_random() % 2049u) - 1024LL;
        }
        atom[at] = (type == 3u) ? (boundary_random() & ((1u << BOUNDARY_TEST_FIELD_BITS) - 1u)) : boundary_word(value);
    }
}

// a value's heap: its magnitude's bits and a sign bit where it is not zero
static unsigned int boundary_heap(long long value)
{
    // the magnitude of any value here is below 2^63
    unsigned long long magnitude = (value < 0LL) ? (unsigned long long)(-value) : (unsigned long long)value;
    unsigned int bits = 0u;
    while (magnitude != 0ULL)
    {
        magnitude >>= 1u;
        bits += 1u;
    }
    return (bits == 0u) ? 0u : (bits + 1u);
}

// The identity of the structure of a lane, by T and null permutations of the input of T. The test draws
// BOUNDARY_TEST_IDENTITY_DRAWS keyed shuffles of the samples of each lane. A shuffle preserves every value. The heap of
// the samples is thus the same on every draw, and T preserves the count exactly (det M = 1, Haar measure). Whatever the
// heap of the crystal distinguishes is the arrangement alone.
//
// The test identifies a lane when the heap of its crystal is below that of every draw. With no arrangement to find, the
// lane and its draws are exchangeable. The probability of an identity is then at max 1/(draws + 1), as in the null of
// the period (A12).
static void boundary_identity(BoundaryResults *results, BoundaryLoaded *loaded, const BoundaryProgram *program)
{
    const unsigned int n = BOUNDARY_TEST_SAMPLES;
    const unsigned int group = 1u + BOUNDARY_TEST_IDENTITY_DRAWS;
    const unsigned int lanes = BOUNDARY_TEST_CLASSES * BOUNDARY_TEST_IDENTITY_BASES * group;
    const unsigned int out_limbs = loaded->layout.out_limbs;
    unsigned int *const atoms = (unsigned int *)platform_cell_cleared(
        (embed_word)lanes * n, EMBED_SIZEOF(unsigned int), platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    unsigned int *const host_out =
        (unsigned int *)platform_cell_cleared((embed_word)lanes * out_limbs, EMBED_SIZEOF(unsigned int),
                                              platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    unsigned int *const device_out =
        (unsigned int *)platform_cell_cleared((embed_word)lanes * out_limbs, EMBED_SIZEOF(unsigned int),
                                              platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    const int buffers = (atoms != EMBED_NULL) && (host_out != EMBED_NULL) && (device_out != EMBED_NULL);
    for (unsigned int first = 0u; (buffers != 0) && (first < lanes); first += group)
    {
        unsigned int *const own = &atoms[(embed_word)first * n];
        boundary_class_fill(own, first / (BOUNDARY_TEST_IDENTITY_BASES * group));
        for (unsigned int draw = 1u; draw < group; draw += 1u)
        {
            unsigned int *const shuffled = &atoms[(embed_word)(first + draw) * n];
            EMBED_CALL(memor.cpy, MemoriaCfg, .dst = shuffled, .src = own,
                       .bytes = (embed_word)n * EMBED_SIZEOF(unsigned int));
            // Fisher-Yates from the top: each place swaps with one at or below it
            for (unsigned int at = n - 1u; at >= 1u; at -= 1u)
            {
                const unsigned int with = boundary_random() % (at + 1u);
                const unsigned int temporary = shuffled[at];
                shuffled[at] = shuffled[with];
                shuffled[with] = temporary;
            }
        }
    }
    const int ran = (buffers != 0) && (boundary_run(loaded, atoms, lanes, host_out, device_out) != 0);
    unsigned int identified[BOUNDARY_TEST_CLASSES] = {0u, 0u, 0u, 0u};
    unsigned long long own_heap[BOUNDARY_TEST_CLASSES] = {0ULL, 0ULL, 0ULL, 0ULL};
    unsigned long long null_heap[BOUNDARY_TEST_CLASSES] = {0ULL, 0ULL, 0ULL, 0ULL};
    int unchanged = 1;
    // The crystal is a one-to-one identity of its samples. The crystal of a draw equals that of the lane exactly when
    // the shuffle moved no value. Every draw that moved one must change the crystal
    unsigned int draws_fixed = 0u;
    unsigned int draws_one_to_one = 0u;
    for (unsigned int first = 0u; (ran != 0) && (first < lanes); first += group)
    {
        const unsigned int type = first / (BOUNDARY_TEST_IDENTITY_BASES * group);
        unsigned long long crystal[1u + BOUNDARY_TEST_IDENTITY_DRAWS];
        unsigned long long samples[1u + BOUNDARY_TEST_IDENTITY_DRAWS];
        for (unsigned int member = 0u; member < group; member += 1u)
        {
            const unsigned int lane = first + member;
            crystal[member] = 0ULL;
            samples[member] = 0ULL;
            for (unsigned int at = 0u; at < n; at += 1u)
            {
                crystal[member] += boundary_heap(boundary_read(&device_out[(embed_word)lane * out_limbs],
                                                               &loaded->layout.step_table[program->outputs[at]]));
                samples[member] += boundary_heap(boundary_field(atoms[((embed_word)lane * n) + at]));
            }
            unchanged = unchanged && (samples[member] == samples[0]);
        }
        int below = 1;
        for (unsigned int draw = 1u; draw < group; draw += 1u)
        {
            below = below && (crystal[0] < crystal[draw]);
            null_heap[type] += crystal[draw];
            const int same_samples = EMBED_CALL(memor.cmp, MemoriaCfg, .src = &atoms[(embed_word)first * n],
                                                .other = &atoms[(embed_word)(first + draw) * n],
                                                .bytes = (embed_word)n * EMBED_SIZEOF(unsigned int)) == 0;
            int same_crystal = 1;
            for (unsigned int at = 0u; at < n; at += 1u)
            {
                const DeviceRecordStep *const step = &loaded->layout.step_table[program->outputs[at]];
                same_crystal =
                    same_crystal && (boundary_read(&device_out[(embed_word)first * out_limbs], step) ==
                                     boundary_read(&device_out[(embed_word)(first + draw) * out_limbs], step));
            }
            draws_fixed += (same_samples != 0) ? 1u : 0u;
            draws_one_to_one += (same_samples == same_crystal) ? 1u : 0u;
        }
        own_heap[type] += crystal[0];
        identified[type] += (below != 0) ? 1u : 0u;
    }
    const char *const names[BOUNDARY_TEST_CLASSES] = {"ramp", "ramp +-8", "ramp +-1024", "noise"};
    mmgr_line_put(&results->line, "  identity by null permutation, ");
    mmgr_line_decimal(&results->line, BOUNDARY_TEST_IDENTITY_DRAWS, 1u);
    mmgr_line_put(&results->line, " draws a lane, lanes identified of ");
    mmgr_line_decimal(&results->line, BOUNDARY_TEST_IDENTITY_BASES, 1u);
    mmgr_line_put(&results->line, " (crystal heap against the draws' mean):");
    for (unsigned int type = 0u; type < BOUNDARY_TEST_CLASSES; type += 1u)
    {
        mmgr_line_put(&results->line, (type == 0u) ? " " : "; ");
        mmgr_line_put(&results->line, names[type]);
        mmgr_line_ch(&results->line, ' ');
        mmgr_line_decimal(&results->line, identified[type], 1u);
        mmgr_line_put(&results->line, " (");
        boundary_hundredths(&results->line, own_heap[type] * BOUNDARY_TEST_IDENTITY_DRAWS, null_heap[type]);
        mmgr_line_ch(&results->line, ')');
    }
    const unsigned int draws_total =
        BOUNDARY_TEST_CLASSES * BOUNDARY_TEST_IDENTITY_BASES * BOUNDARY_TEST_IDENTITY_DRAWS;
    mmgr_line_put(&results->line, "\n    one to one: ");
    mmgr_line_decimal(&results->line, draws_one_to_one, 1u);
    mmgr_line_put(&results->line, " of ");
    mmgr_line_decimal(&results->line, draws_total, 1u);
    mmgr_line_put(&results->line, " draws change the crystal exactly when they move a value (");
    mmgr_line_decimal(&results->line, draws_fixed, 1u);
    mmgr_line_put(&results->line, " moved none)\n");
    // the null's bound on identified noise lanes: bases / (draws + 1) and five of its standard deviations
    const double rate = 1.0 / (double)(BOUNDARY_TEST_IDENTITY_DRAWS + 1u);
    const double bases = (double)BOUNDARY_TEST_IDENTITY_BASES;
    const double ceiling = (bases * rate) + (5.0 * arith_root(bases * rate * (1.0 - rate)));
    boundary_check(results, ran != 0, "the identity lanes run on the host and the device, word for word");
    boundary_check(results, unchanged,
                   "a null permutation preserves every value: the samples' heap is the same on every draw");
    boundary_check(results, draws_one_to_one == draws_total,
                   "the crystal is a one-to-one identity: T(pi x) = T(x) exactly when pi x = x");
    // The test does not require an identity of each structured lane. A shallow ramp under +-1024 is mostly noise, and
    // its shuffles have little arrangement to destroy. The null bounds the rate, and each structured class must be far
    // past it
    boundary_check(results,
                   ((double)identified[0] > ceiling) && ((double)identified[1] > ceiling) &&
                       ((double)identified[2] > ceiling),
                   "each structured class is identified past the null's bound");
    boundary_check(results, (double)identified[3] <= ceiling,
                   "noise is identified no more often than the null allows, 1 / (draws + 1) within five deviations");
    platform_cell_released(atoms, platform_place_g_program_owner);
    platform_cell_released(host_out, platform_place_g_program_owner);
    platform_cell_released(device_out, platform_place_g_program_owner);
}

// Floor registers, floors and the top

// The registers at floor k of T then T^-1. A forward floor l has the level-l lows and the highs of levels 1 to l. The
// mirror floor 2L - l has the lows that T^-1 makes and the same highs
static unsigned int boundary_floor_registers(const BoundaryTower *tower, const BoundaryTower *back, unsigned int floor,
                                             unsigned int *registers)
{
    const unsigned int level = (floor <= BOUNDARY_TEST_LEVELS) ? floor : ((2u * BOUNDARY_TEST_LEVELS) - floor);
    const unsigned int lows = BOUNDARY_TEST_SAMPLES >> level;
    const BoundaryTower *const side = (floor <= BOUNDARY_TEST_LEVELS) ? tower : back;
    unsigned int count = 0u;
    for (unsigned int at = 0u; at < lows; at += 1u)
    {
        registers[count] = side->low[level][at];
        count += 1u;
    }
    for (unsigned int at = lows; at < BOUNDARY_TEST_SAMPLES; at += 1u)
    {
        registers[count] = tower->crystal[at];
        count += 1u;
    }
    return count;
}

// T then T^-1 with the mirror wraps, with the registers of every floor as an output. The widths of the encoding give
// the ring. The values of the device give the heap, for each floor and each class
static void boundary_floors(BoundaryResults *results)
{
    BoundaryProgram *const program = (BoundaryProgram *)platform_cell_cleared(
        1u, EMBED_SIZEOF(BoundaryProgram), platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    BoundaryTower *const tower = (BoundaryTower *)platform_cell_cleared(
        1u, EMBED_SIZEOF(BoundaryTower), platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    BoundaryTower *const back = (BoundaryTower *)platform_cell_cleared(
        1u, EMBED_SIZEOF(BoundaryTower), platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    if ((program == EMBED_NULL) || (tower == EMBED_NULL) || (back == EMBED_NULL))
    {
        boundary_check(results, 0, "the floors are allocated");
        platform_cell_released(program, platform_place_g_program_owner);
        platform_cell_released(tower, platform_place_g_program_owner);
        platform_cell_released(back, platform_place_g_program_owner);
        return;
    }
    const unsigned int n = BOUNDARY_TEST_SAMPLES;
    for (unsigned int at = 0u; at < n; at += 1u)
    {
        tower->low[0][at] = boundary_append(program, ENGINE_RECORD_FIELD_SIGNED, at, 0u);
    }
    boundary_forward(program, tower, BOUNDARY_TEST_SAMPLES, BOUNDARY_TEST_LEVELS);
    for (unsigned int at = 0u; at < n; at += 1u)
    {
        boundary_output(program, tower->crystal[at]);
    }
    // the forward's widths, encoded alone, set the mirror wraps
    EngineRecordKey twin_key;
    EngineError twin_error;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &twin_key, .bytes = EMBED_SIZEOF(twin_key), .val = 0);
    const int twin = boundary_encode(program, program->count, n, &twin_key, &twin_error);
    boundary_check(results, twin, "the forward tower encodes alone for its widths");
    if (twin == 0)
    {
        platform_cell_released(program, platform_place_g_program_owner);
        platform_cell_released(tower, platform_place_g_program_owner);
        platform_cell_released(back, platform_place_g_program_owner);
        return;
    }
    boundary_inverse(program, tower->crystal, tower, &twin_key, back, BOUNDARY_TEST_SAMPLES, BOUNDARY_TEST_LEVELS);
    keymath_record_release(&twin_key);
    program->output_count = 0u;
    for (unsigned int level = 0u; level < BOUNDARY_TEST_LEVELS; level += 1u)
    {
        for (unsigned int at = 0u; at < (n >> level); at += 1u)
        {
            boundary_output(program, tower->low[level][at]);
            boundary_output(program, back->low[level][at]);
        }
    }
    for (unsigned int at = 0u; at < n; at += 1u)
    {
        boundary_output(program, tower->crystal[at]);
    }
    BoundaryLoaded loaded;
    const int loads = boundary_load(program, n, &loaded);
    boundary_check(results, loads, "T then T^-1 with mirror wraps, every floor an output, encodes and loads");
    if (loads == 0)
    {
        platform_cell_released(program, platform_place_g_program_owner);
        platform_cell_released(tower, platform_place_g_program_owner);
        platform_cell_released(back, platform_place_g_program_owner);
        return;
    }
    // each output register's place in the record, by register
    unsigned int *const place = (unsigned int *)platform_cell_cleared(
        program->count, EMBED_SIZEOF(unsigned int), platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    const unsigned int lanes = BOUNDARY_TEST_CLASSES * BOUNDARY_TEST_CLASS_LANES;
    const unsigned int out_limbs = loaded.layout.out_limbs;
    unsigned int *const atoms = (unsigned int *)platform_cell_cleared(
        (embed_word)lanes * n, EMBED_SIZEOF(unsigned int), platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    unsigned int *const host_out =
        (unsigned int *)platform_cell_cleared((embed_word)lanes * out_limbs, EMBED_SIZEOF(unsigned int),
                                              platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    unsigned int *const device_out =
        (unsigned int *)platform_cell_cleared((embed_word)lanes * out_limbs, EMBED_SIZEOF(unsigned int),
                                              platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    const int buffers =
        (place != EMBED_NULL) && (atoms != EMBED_NULL) && (host_out != EMBED_NULL) && (device_out != EMBED_NULL);
    for (unsigned int lane = 0u; (buffers != 0) && (lane < lanes); lane += 1u)
    {
        boundary_class_fill(&atoms[(embed_word)lane * n], lane / BOUNDARY_TEST_CLASS_LANES);
    }
    const int ran = (buffers != 0) && (boundary_run(&loaded, atoms, lanes, host_out, device_out) != 0);
    const int narrow = boundary_narrow_enough(&loaded, program);
    unsigned long long ring[BOUNDARY_TEST_FLOORS];
    unsigned long long heap[BOUNDARY_TEST_CLASSES][BOUNDARY_TEST_FLOORS];
    EMBED_CALL(memor.set, MemoriaCfg, .dst = heap, .bytes = EMBED_SIZEOF(heap), .val = 0);
    unsigned int registers[BOUNDARY_TEST_FLOORS][BOUNDARY_TEST_SAMPLES];
    unsigned int counts[BOUNDARY_TEST_FLOORS];
    for (unsigned int floor = 0u; floor < BOUNDARY_TEST_FLOORS; floor += 1u)
    {
        counts[floor] = boundary_floor_registers(tower, back, floor, registers[floor]);
        ring[floor] = 0ULL;
        for (unsigned int at = 0u; at < counts[floor]; at += 1u)
        {
            ring[floor] += (unsigned long long)loaded.key.term[registers[floor][at]].bits;
        }
    }
    unsigned int mirrored = 0u;
    unsigned int rebuilt = 0u;
    unsigned int within = 0u;
    for (unsigned int lane = 0u; (ran != 0) && (narrow != 0) && (lane < lanes); lane += 1u)
    {
        const unsigned int *const record = &device_out[(embed_word)lane * out_limbs];
        unsigned long long lane_heap[BOUNDARY_TEST_FLOORS];
        int fits = 1;
        for (unsigned int floor = 0u; floor < BOUNDARY_TEST_FLOORS; floor += 1u)
        {
            lane_heap[floor] = 0ULL;
            unsigned long long nonzero = 0ULL;
            for (unsigned int at = 0u; at < counts[floor]; at += 1u)
            {
                const long long value = boundary_read(record, &loaded.layout.step_table[registers[floor][at]]);
                lane_heap[floor] += boundary_heap(value);
                nonzero += (value != 0LL) ? 1ULL : 0ULL;
            }
            fits = fits && (lane_heap[floor] <= (ring[floor] + nonzero));
            heap[lane / BOUNDARY_TEST_CLASS_LANES][floor] += lane_heap[floor];
        }
        int mirror = 1;
        for (unsigned int floor = 0u; floor < BOUNDARY_TEST_FLOORS; floor += 1u)
        {
            mirror = mirror && (lane_heap[floor] == lane_heap[(2u * BOUNDARY_TEST_LEVELS) - floor]);
        }
        int samples = 1;
        for (unsigned int at = 0u; at < n; at += 1u)
        {
            const long long value = boundary_read(record, &loaded.layout.step_table[back->low[0][at]]);
            samples = samples && (value == boundary_field(atoms[((embed_word)lane * n) + at]));
        }
        mirrored += (mirror != 0) ? 1u : 0u;
        rebuilt += (samples != 0) ? 1u : 0u;
        within += (fits != 0) ? 1u : 0u;
    }
    int ring_forward = 1;
    int ring_mirror = 1;
    int ring_widest = 1;
    for (unsigned int level = 0u; level <= BOUNDARY_TEST_LEVELS; level += 1u)
    {
        // the first level widens every register by 2 bits and each after it by 1: ring_0 + n + 2(n - n / 2^l)
        const unsigned long long integer = (unsigned long long)n;
        const unsigned long long grown = (level == 0u) ? 0ULL : (integer + (2ULL * (integer - (integer >> level))));
        ring_forward = ring_forward && (ring[level] == (ring[0] + grown));
        ring_widest = ring_widest && (ring[level] <= ring[BOUNDARY_TEST_LEVELS]);
        if (level < BOUNDARY_TEST_LEVELS)
        {
            ring_mirror = ring_mirror && (ring[(2u * BOUNDARY_TEST_LEVELS) - level] ==
                                          (ring[level] + (unsigned long long)(n >> level)));
            ring_widest = ring_widest && (ring[(2u * BOUNDARY_TEST_LEVELS) - level] <= ring[BOUNDARY_TEST_LEVELS]);
        }
    }
    mmgr_line_put(&results->line, "  floors: ");
    mmgr_line_decimal(&results->line, program->count, 1u);
    mmgr_line_put(&results->line, " steps, file ");
    mmgr_line_decimal(&results->line, loaded.layout.file_limbs, 1u);
    mmgr_line_put(&results->line, " limbs, ");
    mmgr_line_decimal(&results->line, program->output_count, 1u);
    mmgr_line_put(&results->line, " outputs; ");
    mmgr_line_decimal(&results->line, rebuilt, 1u);
    mmgr_line_put(&results->line, " of ");
    mmgr_line_decimal(&results->line, lanes, 1u);
    mmgr_line_put(&results->line, " lanes rebuilt, ");
    mmgr_line_decimal(&results->line, mirrored, 1u);
    mmgr_line_put(&results->line, " with the heap mirrored at every floor, ");
    mmgr_line_decimal(&results->line, within, 1u);
    mmgr_line_put(&results->line, " inside the ring\n    ring by floor:");
    for (unsigned int floor = 0u; floor < BOUNDARY_TEST_FLOORS; floor += 1u)
    {
        mmgr_line_ch(&results->line, ' ');
        mmgr_line_decimal(&results->line, ring[floor], 1u);
    }
    mmgr_line_ch(&results->line, '\n');
    const char *const names[BOUNDARY_TEST_CLASSES] = {"ramp", "ramp +-8", "ramp +-1024", "noise"};
    unsigned long long pinch_top[BOUNDARY_TEST_CLASSES];
    unsigned long long pinch_bottom[BOUNDARY_TEST_CLASSES];
    for (unsigned int type = 0u; type < BOUNDARY_TEST_CLASSES; type += 1u)
    {
        mmgr_line_put(&results->line, "    heap by floor, ");
        mmgr_line_put(&results->line, names[type]);
        mmgr_line_put(&results->line, ":");
        for (unsigned int floor = 0u; floor < BOUNDARY_TEST_FLOORS; floor += 1u)
        {
            mmgr_line_ch(&results->line, ' ');
            mmgr_line_decimal(&results->line, heap[type][floor] / BOUNDARY_TEST_CLASS_LANES, 1u);
        }
        pinch_top[type] = heap[type][0];
        pinch_bottom[type] = heap[type][BOUNDARY_TEST_LEVELS];
        mmgr_line_put(&results->line, "; pinch ");
        boundary_hundredths(&results->line, pinch_top[type], pinch_bottom[type]);
        mmgr_line_ch(&results->line, '\n');
    }
    int ordered = 1;
    for (unsigned int type = 1u; type < BOUNDARY_TEST_CLASSES; type += 1u)
    {
        // pinch[type - 1] > pinch[type], cross-multiplied; every sum is below 2^40
        ordered =
            ordered && ((pinch_top[type - 1u] * pinch_bottom[type]) > (pinch_top[type] * pinch_bottom[type - 1u]));
    }
    boundary_check(results, ran != 0, "the floors run on the host and the device, word for word");
    boundary_check(results, narrow != 0, "every floor's register fits a 64-bit word");
    boundary_check(results, rebuilt == lanes, "the last floor returns every sample exactly");
    boundary_check(results, mirrored == lanes, "the heap at floor 2L - k equals the heap at floor k, every lane");
    boundary_check(results, within == lanes,
                   "every floor's heap lies inside its ring and one sign bit per nonzero value");
    boundary_check(results, ring_forward, "the ring at forward floor l >= 1 is ring_0 + n + 2(n - n / 2^l)");
    boundary_check(results, ring_mirror, "the ring at floor 2L - l is the ring at floor l and one bit per wrapped low");
    boundary_check(results, ring_widest, "the ring is widest at the crystal");
    boundary_check(results, ordered, "the heap's pinch at the crystal falls from ramp to +-8 to +-1024 to noise");
    platform_cell_released(place, platform_place_g_program_owner);
    platform_cell_released(atoms, platform_place_g_program_owner);
    platform_cell_released(host_out, platform_place_g_program_owner);
    platform_cell_released(device_out, platform_place_g_program_owner);
    platform_cell_released(program, platform_place_g_program_owner);
    platform_cell_released(tower, platform_place_g_program_owner);
    platform_cell_released(back, platform_place_g_program_owner);
    boundary_free(&loaded);
}

// The top projection x -> x / 2^k toward zero, against the wrap of the 2-adic projection. It is the quotient of the
// machine by a power of two. Nested quotients by 2^k and by c commute, and a comparison through it never reverses. A
// sum through it is off by at max one. The test counts the pairs where the 8-bit wrap reverses the comparison
static void boundary_top(BoundaryResults *results)
{
    const unsigned int shifts[BOUNDARY_TEST_TOP_SETTINGS] = {3u, 7u, 5u};
    const unsigned int divisors[BOUNDARY_TEST_TOP_SETTINGS] = {3u, 5u, 12345u};
    const unsigned int lanes = BOUNDARY_TEST_TOP_LANES;
    unsigned long long commuted = 0ULL;
    unsigned long long retained = 0ULL;
    unsigned long long tied = 0ULL;
    unsigned long long near = 0ULL;
    unsigned long long carried = 0ULL;
    unsigned long long reversed = 0ULL;
    int ran_all = 1;
    for (unsigned int setting = 0u; setting < BOUNDARY_TEST_TOP_SETTINGS; setting += 1u)
    {
        BoundaryProgram *const program = (BoundaryProgram *)platform_cell_cleared(
            1u, EMBED_SIZEOF(BoundaryProgram), platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
        if (program == EMBED_NULL)
        {
            ran_all = 0;
            continue;
        }
        const unsigned int x = boundary_append(program, ENGINE_RECORD_FIELD_SIGNED, 0u, 0u);
        const unsigned int y = boundary_append(program, ENGINE_RECORD_FIELD_SIGNED, 1u, 0u);
        const unsigned int power = boundary_append(program, ENGINE_RECORD_CONSTANT, 1u << shifts[setting], 0u);
        const unsigned int divisor = boundary_append(program, ENGINE_RECORD_CONSTANT, divisors[setting], 0u);
        const unsigned int top_x = boundary_append(program, ENGINE_RECORD_QUOTIENT, x, power);
        const unsigned int top_first = boundary_append(program, ENGINE_RECORD_QUOTIENT, top_x, divisor);
        const unsigned int divided = boundary_append(program, ENGINE_RECORD_QUOTIENT, x, divisor);
        const unsigned int top_last = boundary_append(program, ENGINE_RECORD_QUOTIENT, divided, power);
        const unsigned int order = boundary_append(program, ENGINE_RECORD_COMPARE, x, y);
        const unsigned int top_y = boundary_append(program, ENGINE_RECORD_QUOTIENT, y, power);
        const unsigned int top_order = boundary_append(program, ENGINE_RECORD_COMPARE, top_x, top_y);
        const unsigned int sum = boundary_append(program, ENGINE_RECORD_SUM, x, y);
        const unsigned int top_sum = boundary_append(program, ENGINE_RECORD_QUOTIENT, sum, power);
        const unsigned int sum_top = boundary_append(program, ENGINE_RECORD_SUM, top_x, top_y);
        const unsigned int wrapped_x = boundary_append(program, ENGINE_RECORD_WRAP, x, 8u);
        const unsigned int wrapped_y = boundary_append(program, ENGINE_RECORD_WRAP, y, 8u);
        const unsigned int wrapped_order = boundary_append(program, ENGINE_RECORD_COMPARE, wrapped_x, wrapped_y);
        const unsigned int outputs[7] = {top_first, top_last, order, top_order, top_sum, sum_top, wrapped_order};
        for (unsigned int at = 0u; at < 7u; at += 1u)
        {
            boundary_output(program, outputs[at]);
        }
        BoundaryLoaded loaded;
        if (boundary_load(program, 2u, &loaded) == 0)
        {
            ran_all = 0;
            platform_cell_released(program, platform_place_g_program_owner);
            continue;
        }
        const unsigned int out_limbs = loaded.layout.out_limbs;
        unsigned int *const atoms =
            (unsigned int *)platform_cell_cleared((embed_word)lanes * 2u, EMBED_SIZEOF(unsigned int),
                                                  platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
        unsigned int *const host_out =
            (unsigned int *)platform_cell_cleared((embed_word)lanes * out_limbs, EMBED_SIZEOF(unsigned int),
                                                  platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
        unsigned int *const device_out =
            (unsigned int *)platform_cell_cleared((embed_word)lanes * out_limbs, EMBED_SIZEOF(unsigned int),
                                                  platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
        const int buffers = (atoms != EMBED_NULL) && (host_out != EMBED_NULL) && (device_out != EMBED_NULL);
        for (unsigned int word = 0u; (buffers != 0) && (word < (2u * lanes)); word += 1u)
        {
            atoms[word] = boundary_random() & ((1u << BOUNDARY_TEST_FIELD_BITS) - 1u);
        }
        const int ran = (buffers != 0) && (boundary_run(&loaded, atoms, lanes, host_out, device_out) != 0);
        ran_all = ran_all && ran && boundary_narrow_enough(&loaded, program);
        for (unsigned int lane = 0u; (ran != 0) && (lane < lanes); lane += 1u)
        {
            const unsigned int *const record = &device_out[(embed_word)lane * out_limbs];
            long long value[7];
            for (unsigned int at = 0u; at < 7u; at += 1u)
            {
                value[at] = boundary_read(record, &loaded.layout.step_table[outputs[at]]);
            }
            commuted += (value[0] == value[1]) ? 1ULL : 0ULL;
            retained += ((value[3] == 0LL) || (value[3] == value[2])) ? 1ULL : 0ULL;
            tied += ((value[3] == 0LL) && (value[2] != 0LL)) ? 1ULL : 0ULL;
            const long long off = value[4] - value[5];
            near += ((off >= -1LL) && (off <= 1LL)) ? 1ULL : 0ULL;
            carried += (off != 0LL) ? 1ULL : 0ULL;
            reversed += ((value[6] != 0LL) && (value[6] == -value[2])) ? 1ULL : 0ULL;
        }
        platform_cell_released(atoms, platform_place_g_program_owner);
        platform_cell_released(host_out, platform_place_g_program_owner);
        platform_cell_released(device_out, platform_place_g_program_owner);
        platform_cell_released(program, platform_place_g_program_owner);
        boundary_free(&loaded);
    }
    const unsigned long long total = (unsigned long long)BOUNDARY_TEST_TOP_SETTINGS * lanes;
    mmgr_line_put(&results->line, "  top projection, x / 2^k for k = 3, 7, 5 and c = 3, 5, 12345 over ");
    mmgr_line_decimal(&results->line, total, 1u);
    mmgr_line_put(&results->line, " lanes: nested quotients agree on ");
    mmgr_line_decimal(&results->line, commuted, 1u);
    mmgr_line_put(&results->line, ", the order is preserved on ");
    mmgr_line_decimal(&results->line, retained, 1u);
    mmgr_line_put(&results->line, " (tied on ");
    mmgr_line_decimal(&results->line, tied, 1u);
    mmgr_line_put(&results->line, "), the sum is within one on ");
    mmgr_line_decimal(&results->line, near, 1u);
    mmgr_line_put(&results->line, " (carried on ");
    mmgr_line_decimal(&results->line, carried, 1u);
    mmgr_line_put(&results->line, "); the 8-bit wrap reverses the order on ");
    mmgr_line_decimal(&results->line, reversed, 1u);
    mmgr_line_ch(&results->line, '\n');
    boundary_check(results, ran_all != 0, "the top projections run on the host and the device, word for word");
    boundary_check(results, commuted == total,
                   "the quotient by c passes through the top projection: (x / 2^k) / c = (x / c) / 2^k");
    boundary_check(results, retained == total, "the top projection never reverses a comparison, it only ties");
    boundary_check(results, (near == total) && (carried != 0ULL),
                   "a sum through the top projection is off by the carry from below, at max one");
    boundary_check(results, reversed != 0ULL, "the 8-bit wrap reverses comparisons the top projection preserves");
}

// Counts, primes, determinants and codes

// The Haar measure by a count, on a tower of 4 samples and one level, whose range each way is 3 bits. Every input
// quantum at level w + 3 runs through the map, and the test counts the output quantum of each at level w. The low w
// bits of the map read only the low w + 3 bits of the inputs, and the map on quanta is thus well defined. A map that
// preserves Haar measure sends exactly 2^(4 . 3) input quanta onto every output quantum, from any window of
// representatives. T runs where `inverse` is 0 and T^-1 where it is 1, each a part of its own
static void boundary_counted(BoundaryResults *results, unsigned int inverse)
{
    const unsigned int samples = BOUNDARY_TEST_COUNT_SAMPLES;
    const char *const map = (inverse == 0u) ? "T" : "T^-1";
    unsigned int runs = 0u;
    unsigned int balanced = 0u;
    int ran_all = 1;
    BoundaryProgram *const program = (BoundaryProgram *)platform_cell_cleared(
        1u, EMBED_SIZEOF(BoundaryProgram), platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    BoundaryTower *const tower = (BoundaryTower *)platform_cell_cleared(
        1u, EMBED_SIZEOF(BoundaryTower), platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    // a single pass, left early where a buffer or the load fails
    do
    {
        if ((program == EMBED_NULL) || (tower == EMBED_NULL))
        {
            ran_all = 0;
            break;
        }
        unsigned int fields[BOUNDARY_TEST_COUNT_SAMPLES];
        for (unsigned int at = 0u; at < samples; at += 1u)
        {
            fields[at] = boundary_append(program, ENGINE_RECORD_FIELD_SIGNED, at, 0u);
            tower->low[0][at] = fields[at];
        }
        const unsigned int *mapped = tower->crystal;
        if (inverse == 0u)
        {
            boundary_forward(program, tower, samples, 1u);
        }
        else
        {
            boundary_inverse(program, fields, EMBED_NULL, EMBED_NULL, tower, samples, 1u);
            mapped = tower->low[0];
        }
        for (unsigned int at = 0u; at < samples; at += 1u)
        {
            boundary_output(program, mapped[at]);
        }
        BoundaryLoaded loaded;
        if (boundary_load(program, samples, &loaded) == 0)
        {
            ran_all = 0;
            break;
        }
        for (unsigned int width = 1u; width <= 2u; width += 1u)
        {
            const unsigned int digit = width + BOUNDARY_TEST_COUNT_RANGE;
            const unsigned int lanes = 1u << (samples * digit);
            const unsigned int buckets = 1u << (samples * width);
            const unsigned int out_limbs = loaded.layout.out_limbs;
            for (unsigned int shifted = 0u; shifted < 2u; shifted += 1u)
            {
                // representatives from [0, 2^(w+3)) or from [-2^(w+2), 2^(w+2))
                const long long window = (shifted == 0u) ? 0LL : -(1LL << (digit - 1u));
                unsigned int *const atoms =
                    (unsigned int *)platform_cell_cleared((embed_word)lanes * samples, EMBED_SIZEOF(unsigned int),
                                                          platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
                unsigned int *const host_out =
                    (unsigned int *)platform_cell_cleared((embed_word)lanes * out_limbs, EMBED_SIZEOF(unsigned int),
                                                          platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
                unsigned int *const device_out =
                    (unsigned int *)platform_cell_cleared((embed_word)lanes * out_limbs, EMBED_SIZEOF(unsigned int),
                                                          platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
                unsigned int *const tallied = (unsigned int *)platform_cell_cleared(
                    buckets, EMBED_SIZEOF(unsigned int), platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
                const int buffers = (atoms != EMBED_NULL) && (host_out != EMBED_NULL) && (device_out != EMBED_NULL) &&
                                    (tallied != EMBED_NULL);
                for (unsigned int lane = 0u; (buffers != 0) && (lane < lanes); lane += 1u)
                {
                    for (unsigned int at = 0u; at < samples; at += 1u)
                    {
                        const long long quantum = (long long)((lane >> (at * digit)) & ((1u << digit) - 1u));
                        atoms[((embed_word)lane * samples) + at] = boundary_word(quantum + window);
                    }
                }
                const int ran = (buffers != 0) && (boundary_run(&loaded, atoms, lanes, host_out, device_out) != 0);
                ran_all = ran_all && ran && boundary_narrow_enough(&loaded, program);
                for (unsigned int lane = 0u; (ran != 0) && (lane < lanes); lane += 1u)
                {
                    unsigned int bucket = 0u;
                    for (unsigned int at = 0u; at < samples; at += 1u)
                    {
                        const long long value = boundary_read(&device_out[(embed_word)lane * out_limbs],
                                                              &loaded.layout.step_table[program->outputs[at]]);
                        // the value's low w bits of two's complement are its quantum at level w
                        const unsigned int quantum =
                            (unsigned int)((unsigned long long)value & ((1ULL << width) - 1ULL));
                        bucket |= quantum << (at * width);
                    }
                    tallied[bucket] += 1u;
                }
                int even = ran;
                for (unsigned int bucket = 0u; bucket < buckets; bucket += 1u)
                {
                    even = even && (tallied[bucket] == (lanes / buckets));
                }
                runs += 1u;
                balanced += (even != 0) ? 1u : 0u;
                platform_cell_released(atoms, platform_place_g_program_owner);
                platform_cell_released(host_out, platform_place_g_program_owner);
                platform_cell_released(device_out, platform_place_g_program_owner);
                platform_cell_released(tallied, platform_place_g_program_owner);
            }
        }
        boundary_free(&loaded);
    } while (0);
    platform_cell_released(program, platform_place_g_program_owner);
    platform_cell_released(tower, platform_place_g_program_owner);
    mmgr_line_put(&results->line, "  counted: ");
    mmgr_line_put(&results->line, map);
    mmgr_line_put(&results->line,
                  " over 4 samples and one level, every input quantum at level w + 3 for w = 1 and 2, from two "
                  "windows; ");
    mmgr_line_decimal(&results->line, balanced, 1u);
    mmgr_line_put(&results->line, " of ");
    mmgr_line_decimal(&results->line, runs, 1u);
    mmgr_line_put(&results->line, " runs send exactly 4096 input quanta onto every output quantum\n");
    boundary_check(results, ran_all != 0, "the counted tower runs on the host and the device, word for word");
    boundary_check(
        results, (runs == 4u) && (balanced == runs),
        "the map preserves Haar measure: every output quantum at level w has 2^12 input quanta at level w + 3");
}

static unsigned long long boundary_power_mod(unsigned long long base, unsigned long long exponent,
                                             unsigned long long modulus)
{
    unsigned long long result = 1ULL % modulus;
    unsigned long long square = base % modulus;
    while (exponent != 0ULL)
    {
        if ((exponent & 1ULL) != 0ULL)
        {
            result = (result * square) % modulus;
        }
        square = (square * square) % modulus;
        exponent >>= 1u;
    }
    return result;
}

// the greatest prime below `above`, by trial division
static unsigned long long boundary_prime_below(unsigned long long above)
{
    for (unsigned long long candidate = above - 1ULL; candidate > 2ULL; candidate -= 1ULL)
    {
        int prime = (candidate & 1ULL) != 0ULL;
        for (unsigned long long divisor = 3ULL; (prime != 0) && ((divisor * divisor) <= candidate); divisor += 2ULL)
        {
            prime = (candidate % divisor) != 0ULL;
        }
        if (prime != 0)
        {
            return candidate;
        }
    }
    return 2ULL;
}

// a matrix's determinant modulo a prime below 2^31, by elimination over Z/p
static unsigned long long boundary_determinant_mod(const long long (*matrix)[BOUNDARY_TEST_SAMPLES],
                                                   unsigned long long prime)
{
    static unsigned long long s_work[BOUNDARY_TEST_SAMPLES][BOUNDARY_TEST_SAMPLES];
    const unsigned int n = BOUNDARY_TEST_SAMPLES;
    for (unsigned int row = 0u; row < n; row += 1u)
    {
        for (unsigned int column = 0u; column < n; column += 1u)
        {
            // the residue in [0, p): a prime below 2^31 fits a long long's range as is
            const long long residue = matrix[row][column] % (long long)prime;
            s_work[row][column] = (unsigned long long)((residue < 0LL) ? (residue + (long long)prime) : residue);
        }
    }
    unsigned long long determinant = 1ULL;
    for (unsigned int column = 0u; column < n; column += 1u)
    {
        unsigned int pivot = column;
        while ((pivot < n) && (s_work[pivot][column] == 0ULL))
        {
            pivot += 1u;
        }
        if (pivot == n)
        {
            return 0ULL;
        }
        if (pivot != column)
        {
            for (unsigned int at = 0u; at < n; at += 1u)
            {
                const unsigned long long temporary = s_work[pivot][at];
                s_work[pivot][at] = s_work[column][at];
                s_work[column][at] = temporary;
            }
            determinant = (prime - determinant) % prime;
        }
        determinant = (determinant * s_work[column][column]) % prime;
        const unsigned long long inverse = boundary_power_mod(s_work[column][column], prime - 2ULL, prime);
        for (unsigned int row = column + 1u; row < n; row += 1u)
        {
            const unsigned long long factor = (s_work[row][column] * inverse) % prime;
            for (unsigned int at = column; at < n; at += 1u)
            {
                s_work[row][at] = (s_work[row][at] + prime - ((factor * s_work[column][at]) % prime)) % prime;
            }
        }
    }
    return determinant;
}

// The determinant of 2^RANGE M against +-2^(RANGE . n), modulo primes. The product of the primes is past the bound of
// Hadamard on |det - (+-2^(RANGE . n))|. Agreement modulo all of them is thus equality. The sign goes into `sign`
static int boundary_unimodular(const long long (*matrix)[BOUNDARY_TEST_SAMPLES], int *sign, double *bound_bits)
{
    const unsigned int n = BOUNDARY_TEST_SAMPLES;
    double hadamard = 0.0;
    for (unsigned int column = 0u; column < n; column += 1u)
    {
        double norm = 0.0;
        for (unsigned int row = 0u; row < n; row += 1u)
        {
            norm += (double)matrix[row][column] * (double)matrix[row][column];
        }
        hadamard += 0.5 * arith_log2(norm);
    }
    const double scale_bits = (double)(BOUNDARY_TEST_RANGE * n);
    const double needed = ((hadamard > scale_bits) ? hadamard : scale_bits) + 2.0;
    *bound_bits = needed;
    double product_bits = 0.0;
    unsigned int plus = 0u;
    unsigned int minus = 0u;
    unsigned int primes = 0u;
    unsigned long long prime = 1ULL << 31u;
    while (product_bits <= needed)
    {
        prime = boundary_prime_below(prime);
        const unsigned long long determinant = boundary_determinant_mod(matrix, prime);
        const unsigned long long scale = boundary_power_mod(2ULL, (unsigned long long)BOUNDARY_TEST_RANGE * n, prime);
        plus += (determinant == scale) ? 1u : 0u;
        minus += (determinant == ((prime - scale) % prime)) ? 1u : 0u;
        primes += 1u;
        product_bits += arith_log2((double)prime);
    }
    *sign = (plus == primes) ? 1 : ((minus == primes) ? -1 : 0);
    return *sign != 0;
}

// the rational maps' volumes: det M and det M^-1 are +-1 exactly, and M times M^-1 is the identity
static void boundary_volume(BoundaryResults *results)
{
    int forward_sign = 0;
    int inverse_sign = 0;
    double forward_bits = 0.0;
    double inverse_bits = 0.0;
    const int forward = boundary_unimodular(s_boundary_forward_matrix, &forward_sign, &forward_bits);
    const int inverse = boundary_unimodular(s_boundary_inverse_matrix, &inverse_sign, &inverse_bits);
    int identity = 1;
    for (unsigned int row = 0u; row < BOUNDARY_TEST_SAMPLES; row += 1u)
    {
        for (unsigned int column = 0u; column < BOUNDARY_TEST_SAMPLES; column += 1u)
        {
            long long entry = 0LL;
            for (unsigned int at = 0u; at < BOUNDARY_TEST_SAMPLES; at += 1u)
            {
                entry += s_boundary_forward_matrix[row][at] * s_boundary_inverse_matrix[at][column];
            }
            identity = identity && (entry == ((row == column) ? (1LL << (2u * BOUNDARY_TEST_RANGE)) : 0LL));
        }
    }
    mmgr_line_put(&results->line, "  volume: det M = ");
    mmgr_line_decimal_signed(&results->line, forward_sign);
    mmgr_line_put(&results->line, " and det M^-1 = ");
    mmgr_line_decimal_signed(&results->line, inverse_sign);
    mmgr_line_put(&results->line, " exactly, by primes past ");
    mmgr_line_decimal(&results->line, (unsigned long long)forward_bits, 1u);
    mmgr_line_put(&results->line, " and ");
    mmgr_line_decimal(&results->line, (unsigned long long)inverse_bits, 1u);
    mmgr_line_put(&results->line, " bits; M M^-1 = I ");
    mmgr_line_put(&results->line, (identity != 0) ? "passes\n" : "fails\n");
    boundary_check(results, (forward != 0) && (inverse != 0),
                   "T and T^-1 preserve volume: det M = det M^-1 = +-1 exactly");
    boundary_check(results, identity, "T^-1's matrix is the inverse of T's");
}

// The residue of a value modulo the modulus m of a register, in [0, m). The remainder has the sign of the value. The
// code adds m, and takes the remainder again
static unsigned int boundary_code_reduce(BoundaryProgram *program, unsigned int value, unsigned int modulus)
{
    const unsigned int signed_residue = boundary_append(program, ENGINE_RECORD_REMAINDER, value, modulus);
    const unsigned int lifted = boundary_append(program, ENGINE_RECORD_SUM, signed_residue, modulus);
    return boundary_append(program, ENGINE_RECORD_REMAINDER, lifted, modulus);
}

// The mixed radix of Garner over the given moduli: the one value below their product with the given residues. It is
// x = a_0 + m_0 (a_1 + m_1 (a_2 + ...)), with the digits a_j = (... ((r_j - a_0) m_0^-1 - a_1) m_1^-1 ...) mod m_j.
// Every constant is below 2^12. The inverses come from Fermat, as each modulus is prime
static unsigned int boundary_code_garner(BoundaryProgram *program, const unsigned int *residue,
                                         const unsigned int *chosen, unsigned int count)
{
    unsigned int digit[BOUNDARY_TEST_CODE_MODULI];
    for (unsigned int j = 0u; j < count; j += 1u)
    {
        const unsigned long long modulus = s_boundary_moduli[chosen[j]];
        const unsigned int modulus_register =
            boundary_append(program, ENGINE_RECORD_CONSTANT, s_boundary_moduli[chosen[j]], 0u);
        unsigned int value = residue[chosen[j]];
        for (unsigned int i = 0u; i < j; i += 1u)
        {
            const unsigned long long inverse =
                boundary_power_mod(s_boundary_moduli[chosen[i]] % modulus, modulus - 2ULL, modulus);
            // the inverse is below the modulus, below 2^12
            const unsigned int inverse_register =
                boundary_append(program, ENGINE_RECORD_CONSTANT, (unsigned int)inverse, 0u);
            const unsigned int apart = boundary_append(program, ENGINE_RECORD_DIFFERENCE, value, digit[i]);
            const unsigned int scaled = boundary_append(program, ENGINE_RECORD_PRODUCT, apart, inverse_register);
            value = boundary_code_reduce(program, scaled, modulus_register);
        }
        digit[j] = value;
    }
    unsigned int top_digit = digit[count - 1u];
    for (unsigned int j = count - 1u; j >= 1u; j -= 1u)
    {
        const unsigned int radix =
            boundary_append(program, ENGINE_RECORD_CONSTANT, s_boundary_moduli[chosen[j - 1u]], 0u);
        const unsigned int placed = boundary_append(program, ENGINE_RECORD_PRODUCT, top_digit, radix);
        top_digit = boundary_append(program, ENGINE_RECORD_SUM, digit[j - 1u], placed);
    }
    return top_digit;
}

// 1 where a value that is never negative is at or past the legal range 2^22, and 0 inside it. Its quotient by the range
// is 0 exactly inside, and the comparison with 0 reads that
static unsigned int boundary_code_outside(BoundaryProgram *program, unsigned int value, unsigned int range,
                                          unsigned int zero)
{
    const unsigned int above = boundary_append(program, ENGINE_RECORD_QUOTIENT, value, range);
    return boundary_append(program, ENGINE_RECORD_COMPARE, above, zero);
}
