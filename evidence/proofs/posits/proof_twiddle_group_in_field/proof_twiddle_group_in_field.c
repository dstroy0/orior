// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// Catalog: PRF-x-014
//
// The roots of unity of a number theoretic transform, bright in the picture of the whole field of residues.
//
//   Usage:  evidence/proofs/posits/proof_twiddle_group_in_field/proof_twiddle_group_in_field.sh
//           The picture goes to build/figures/twiddle_group_in_field.png at each run.
//
// The roots are a cyclic group. Their residues are all over the field, and no eye sees the order of the group in them.
// Only a test of the order finds it. A root of half the order passes every other cheap test
// (examples/0_experimental/ntt_twiddle_certificate.py).
//
// The picture comes from the renderer of the engine on the host. Each value is an integer, and each residue has its own
// cell. The circle of the roots is in the complex plane, and it is not in this picture.
//
// Two routes give the set. The first one takes the powers of a root, and the second one takes every x of the field with
// x^n = 1. They must agree.
//
// The null has three faults in it. The square of the root has half the order, and its powers are half of the group. The
// table of that square agrees with the right table on four tests. They are the first value, the sum, the sum of squares
// and the law of the group. A residue with x^n other than 1 must stay out, as a test that lets all through shows
// nothing.
//
// The floor: the picture has one prime and one length in it. The roots of unity and their spread are classical.
#include "base/error_frame/error_note.h"
#include "formats/png/png_write.h"
#include "platform/platform.h"

#include "orior_raster.h"

// 3 times 2 to the 12, plus 1. A root of unity of each order that divides 2 to the 12 is in its field
#define TWIDDLE_PRIME 12289u
#define TWIDDLE_ORDER 256u

// what a residue is in the picture, and a cell past the last residue
#define TWIDDLE_FIELD 45u
#define TWIDDLE_ROOT 255u
#define TWIDDLE_EMPTY 20u

// a sheet of 111 by 111 cells has room for the field, and a cell is 5 by 5 pixels
#define TWIDDLE_SIDE 111u
#define TWIDDLE_CELLS (TWIDDLE_SIDE * TWIDDLE_SIDE)
#define TWIDDLE_PIXELS 5u
#define TWIDDLE_WIDTH (TWIDDLE_SIDE * TWIDDLE_PIXELS)

#define TWIDDLE_FOLDER "build/figures"
#define TWIDDLE_PATH "build/figures/twiddle_group_in_field.png"

// What a reader finds in the table of a root with no test of its order
typedef struct
{
    int first;
    unsigned int sum;
    unsigned int squares;
    int law;
} TwiddleTable;

// one byte for each residue, 1 where the set has it
typedef struct
{
    unsigned char has[TWIDDLE_PRIME];
    unsigned int count;
} TwiddleSet;

// the pixels, the file of the picture, and the work of its compression
unsigned long long program_pool_bytes(int count, char **words)
{
    (void)count;
    (void)words;
    return 1ULL << 26u;
}

// a claim that fails stops the proof with a note
static void twiddle_required(int holds, const char *claim)
{
    if (!holds)
    {
        EngineNote note;
        engine_note_begun(&note);
        mmgr_line_put(&note.line, "  ");
        mmgr_line_put(&note.line, claim);
        mmgr_line_ch(&note.line, '\n');
        engine_note_written(&note);
        platform_process_ended(1);
    }
}

// a power in the field: each product is below the square of the prime
static unsigned int twiddle_power(unsigned int base, unsigned int exponent)
{
    unsigned int value = 1u;
    unsigned int square = base % TWIDDLE_PRIME;
    for (unsigned int left = exponent; left != 0u; left >>= 1u)
    {
        value = ((left & 1u) != 0u) ? ((value * square) % TWIDDLE_PRIME) : value;
        square = (square * square) % TWIDDLE_PRIME;
    }
    return value;
}

// 1 where the order of a residue is the prime less 1, as no prime factor of that number cuts it
static int twiddle_primitive(unsigned int candidate)
{
    unsigned int left = TWIDDLE_PRIME - 1u;
    int whole = 1;
    for (unsigned int factor = 2u; left > 1u; factor += 1u)
    {
        if ((left % factor) == 0u)
        {
            whole = whole && (twiddle_power(candidate, (TWIDDLE_PRIME - 1u) / factor) != 1u);
            while ((left % factor) == 0u)
            {
                left /= factor;
            }
        }
    }
    return whole;
}

static unsigned int twiddle_primitive_first(void)
{
    unsigned int candidate = 2u;
    while ((candidate < TWIDDLE_PRIME) && !twiddle_primitive(candidate))
    {
        candidate += 1u;
    }
    twiddle_required(candidate < TWIDDLE_PRIME, "the field has no primitive root");
    return candidate;
}

// the least divisor of the length that takes a residue to 1, or 0
static unsigned int twiddle_order(unsigned int root)
{
    unsigned int order = 0u;
    for (unsigned int candidate = 1u; (candidate <= TWIDDLE_ORDER) && (order == 0u); candidate += 1u)
    {
        const int is = ((TWIDDLE_ORDER % candidate) == 0u) && (twiddle_power(root, candidate) == 1u);
        order = is ? candidate : 0u;
    }
    return order;
}

static void twiddle_put_in(TwiddleSet *set, unsigned int residue)
{
    set->count += (set->has[residue] == 0u) ? 1u : 0u;
    set->has[residue] = 1u;
}

// the powers of a root, up to an order
static void twiddle_group(unsigned int root, unsigned int order, TwiddleSet *set)
{
    for (unsigned int exponent = 0u; exponent < order; exponent += 1u)
    {
        twiddle_put_in(set, twiddle_power(root, exponent));
    }
}

// every residue of the field with x^n = 1
static void twiddle_solutions(TwiddleSet *set)
{
    for (unsigned int residue = 1u; residue < TWIDDLE_PRIME; residue += 1u)
    {
        if (twiddle_power(residue, TWIDDLE_ORDER) == 1u)
        {
            twiddle_put_in(set, residue);
        }
    }
}

// 1 where each residue of one set is in the other one
static int twiddle_inside(const TwiddleSet *part, const TwiddleSet *whole)
{
    int inside = 1;
    for (unsigned int residue = 0u; residue < TWIDDLE_PRIME; residue += 1u)
    {
        inside = inside && ((part->has[residue] == 0u) || (whole->has[residue] != 0u));
    }
    return inside;
}

static TwiddleTable twiddle_tabled(unsigned int root)
{
    static const unsigned int s_pairs[5][2] = {{1u, 1u}, {3u, 100u}, {200u, 55u}, {255u, 2u}, {128u, 128u}};
    unsigned int table[TWIDDLE_ORDER];
    TwiddleTable found = {.law = 1};
    for (unsigned int at = 0u; at < TWIDDLE_ORDER; at += 1u)
    {
        table[at] = twiddle_power(root, at);
        found.sum = (found.sum + table[at]) % TWIDDLE_PRIME;
        found.squares = (found.squares + (table[at] * table[at])) % TWIDDLE_PRIME;
    }
    found.first = table[0] == 1u;
    for (unsigned int at = 0u; at < 5u; at += 1u)
    {
        const unsigned int one = s_pairs[at][0];
        const unsigned int other = s_pairs[at][1];
        found.law =
            found.law && (((table[one] * table[other]) % TWIDDLE_PRIME) == table[(one + other) % TWIDDLE_ORDER]);
    }
    return found;
}

// The field through the renderer. A needle of one byte gives each cell one place of the corpus. The answer is the count
// of the bright cells
static unsigned int twiddle_rendered(const TwiddleSet *roots, unsigned char sheet[TWIDDLE_CELLS])
{
    static unsigned char s_corpus[TWIDDLE_CELLS];
    const OriorRasterConfig config = {TWIDDLE_SIDE,       TWIDDLE_SIDE,     ORIOR_LAYOUT_ROWS,
                                      ORIOR_CHANNEL_BYTE, ORIOR_REDUCE_MAX, 1u};
    unsigned int bright = 0u;
    for (unsigned int at = 0u; at < TWIDDLE_CELLS; at += 1u)
    {
        const int root = (at < TWIDDLE_PRIME) && (roots->has[at] != 0u);
        s_corpus[at] = (at >= TWIDDLE_PRIME) ? TWIDDLE_EMPTY : (root ? TWIDDLE_ROOT : TWIDDLE_FIELD);
    }
    twiddle_required(orior_raster_host(sheet, &config, s_corpus, TWIDDLE_CELLS, s_corpus, 1u, EMBED_NULL, 0u) != 0,
                     "the renderer refused the sheet");
    for (unsigned int at = 0u; at < TWIDDLE_CELLS; at += 1u)
    {
        bright += (sheet[at] == TWIDDLE_ROOT) ? 1u : 0u;
    }
    return bright;
}

// the sheet as a file, with each cell a square of pixels
static void twiddle_written(const unsigned char sheet[TWIDDLE_CELLS])
{
    const embed_word count = (embed_word)TWIDDLE_WIDTH * TWIDDLE_WIDTH;
    Color *const pixels = (Color *)platform_cell_taken(count * EMBED_SIZEOF(Color), platform_place_g_program_owner,
                                                       PLATFORM_TIER_TEMPORARY);
    const Raster raster = {.width = TWIDDLE_WIDTH, .height = TWIDDLE_WIDTH, .pixels = pixels};
    PngWriteCfg write = {.width = TWIDDLE_WIDTH, .height = TWIDDLE_WIDTH, .raster = &raster};
    unsigned long long size = 0ULL;
    write.room = formats_png_write.bound(&write);
    write.size_out = &size;
    // Explicit cast of a bound of a few megabytes
    write.out = (unsigned char *)platform_cell_taken((embed_word)write.room, platform_place_g_program_owner,
                                                     PLATFORM_TIER_TEMPORARY);
    twiddle_required((pixels != EMBED_NULL) && (write.out != EMBED_NULL), "the pool has no room for the picture");
    for (embed_word at = 0u; at < count; at += 1u)
    {
        const embed_word row = (at / TWIDDLE_WIDTH) / TWIDDLE_PIXELS;
        const embed_word column = (at % TWIDDLE_WIDTH) / TWIDDLE_PIXELS;
        // one gray in each of the three colors, with no part of it clear
        pixels[at] = 0xFF000000u | (sheet[(row * TWIDDLE_SIDE) + column] * 0x010101u);
    }
    twiddle_required(formats_png_write.written(&write) == PNG_WRITTEN, "the picture has no file");
    twiddle_required(platform_folder_made("build") && platform_folder_made(TWIDDLE_FOLDER) &&
                         platform_file_written(TWIDDLE_PATH, write.out, size),
                     "the system did not write the picture");
    platform_cell_released(write.out, platform_place_g_program_owner);
    platform_cell_released(pixels, platform_place_g_program_owner);
}

static void twiddle_number_put(VerbaLinea *line, const char *label, unsigned int number)
{
    mmgr_line_put(line, label);
    mmgr_line_decimal(line, number, 1u);
}

int program_main(int argc, char **argv)
{
    (void)argc;
    (void)argv;
    VerbaLinea *const line = platform_line_out();
    static TwiddleSet s_roots;
    static TwiddleSet s_solutions;
    static TwiddleSet s_half;
    static unsigned char s_sheet[TWIDDLE_CELLS];
    const unsigned int primitive = twiddle_primitive_first();
    const unsigned int root = twiddle_power(primitive, (TWIDDLE_PRIME - 1u) / TWIDDLE_ORDER);
    const unsigned int square = twiddle_power(root, 2u);
    twiddle_required(twiddle_order(root) == TWIDDLE_ORDER, "the root does not have the order of the transform");
    twiddle_group(root, TWIDDLE_ORDER, &s_roots);
    twiddle_solutions(&s_solutions);
    twiddle_required(s_roots.count == TWIDDLE_ORDER, "two powers of the root are the same");
    twiddle_required((s_solutions.count == s_roots.count) && twiddle_inside(&s_solutions, &s_roots),
                     "the two routes do not give one set");

    twiddle_required(twiddle_order(square) == (TWIDDLE_ORDER / 2u),
                     "the square of the root does not have half the order");
    twiddle_group(square, TWIDDLE_ORDER / 2u, &s_half);
    twiddle_required(s_half.count == (TWIDDLE_ORDER / 2u), "two powers of the square are the same");
    const int proper = twiddle_inside(&s_half, &s_roots) && (s_half.count < s_roots.count);
    twiddle_required(proper, "the powers of the square are not a part of the group");

    const TwiddleTable right = twiddle_tabled(root);
    const TwiddleTable wrong = twiddle_tabled(square);
    const int same = (right.first == wrong.first) && (right.sum == wrong.sum) && (right.squares == wrong.squares) &&
                     (right.law == wrong.law);
    twiddle_required(same && right.first && (right.sum == 0u) && (right.squares == 0u) && right.law,
                     "the two tables do not pass the same tests");

    unsigned int outside = 2u;
    while (twiddle_power(outside, TWIDDLE_ORDER) == 1u)
    {
        outside += 1u;
    }
    twiddle_required(s_roots.has[outside] == 0u, "a residue that is no root is in the group");

    const unsigned int bright = twiddle_rendered(&s_roots, s_sheet);
    twiddle_required(bright == TWIDDLE_ORDER, "the bright cells are not the roots");
    twiddle_written(s_sheet);

    twiddle_number_put(line, "prime ", TWIDDLE_PRIME);
    twiddle_number_put(line, ", primitive root ", primitive);
    twiddle_number_put(line, ", omega ", root);
    twiddle_number_put(line, ", order ", TWIDDLE_ORDER);
    twiddle_number_put(line, "\ngroup generated by omega equals the solutions of x^n == 1: ", s_roots.count);
    twiddle_number_put(line, " residues\nhalf-order impostor: order ", TWIDDLE_ORDER / 2u);
    twiddle_number_put(line, ", ", s_half.count);
    mmgr_line_put(line, " residues, proper subgroup: ");
    mmgr_line_put(line, proper ? "True" : "False");
    mmgr_line_put(line, "\ncheap invariants match (identity, sum, sum of squares, group law): ");
    mmgr_line_put(line, same ? "True" : "False");
    twiddle_number_put(line, "\nsheet ", TWIDDLE_SIDE);
    twiddle_number_put(line, "x", TWIDDLE_SIDE);
    twiddle_number_put(line, ", lit roots ", bright);
    twiddle_number_put(line, " of ", TWIDDLE_CELLS);
    twiddle_number_put(line, " cells\nwrote " TWIDDLE_PATH " (", TWIDDLE_WIDTH);
    twiddle_number_put(line, "x", TWIDDLE_WIDTH);
    mmgr_line_put(line, ", grayscale)\n");
    return 0;
}
