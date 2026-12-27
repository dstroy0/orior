// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
#include "../../includes/base/arith/arith.h"
#include "../../includes/platform/platform.h"
#include "embed_types.h"
#include "memoria_operor/memoria_operor.h"

#define PATTERN_POINTS 8u

#define PATTERN_POINTS_MAX 32u

#define LATTICE_MAX_ANCHORS PATTERN_POINTS_MAX

#define SYMBOL_LEVELS 2u

static const unsigned ALPHABET_SIZES[] = {2u, 3u, 4u, 16u, 64u, 256u};

static const unsigned POINT_COUNTS[] = {1u, 2u, 3u, 5u, 8u, 13u, 21u, 32u};

#define PLANTED_COPIES 24u

#define PATTERN_SAMPLES 64u

typedef embed_bool (*SameSymbol)(const void *domain, embed_word left, embed_word right);

typedef struct
{
    const char *name;
    const void *domain;
    SameSymbol same;
    const embed_word *bases;
    embed_word base_count;
    const embed_iword *displacements;
    unsigned point_count;
} LatticeCase;

typedef enum
{
    ANCHOR_LEADING = 0,
    ANCHOR_SPREAD = 1,
    ANCHOR_SHUFFLED = 2
} LatticeRule;

static const char *rule_name(LatticeRule rule)
{
    switch (rule)
    {
    case ANCHOR_SPREAD: {
        return "spread";
    }
    case ANCHOR_SHUFFLED: {
        return "shuffled";
    }
    case ANCHOR_LEADING:
    default: {
        return "leading";
    }
    }
}

static embed_u64 next_random(embed_u64 *state)
{
    *state += 0x9E3779B97F4A7C15ULL;
    embed_u64 held = *state;

    held = (held ^ (held >> 30)) * 0xBF58476D1CE4E5B9ULL;
    held = (held ^ (held >> 27)) * 0x94D049BB133111EBULL;
    return held ^ (held >> 31);
}

static void draw_bytes(embed_u8 *into, embed_word length, embed_u64 salt)
{
    embed_u64 state = salt;
    embed_word written = 0u;

    while (written < length)
    {
        const embed_u64 held = next_random(&state);
        embed_word taking = length - written;

        if (taking > EMBED_SIZEOF(held))
        {
            taking = EMBED_SIZEOF(held);
        }
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = into + written, .src = &held, .bytes = taking);
        written += taking;
    }
}

static embed_u32 candidates_lattice(SameSymbol same, const void *domain, const embed_word *bases, embed_word base_count,
                                    embed_word pattern_base, const embed_iword *displacements, const unsigned *anchors,
                                    unsigned anchor_count)
{
    embed_u32 surviving = 0u;

    for (embed_word index = 0u; index < base_count; index++)
    {
        const embed_iword base = (embed_iword)bases[index];
        unsigned matched = 0u;

        while ((matched < anchor_count) &&
               (same(domain, (embed_word)(base + displacements[anchors[matched]]),
                     (embed_word)((embed_iword)pattern_base + displacements[anchors[matched]])) != EMBED_FALSE))
        {
            matched++;
        }
        if (matched == anchor_count)
        {
            surviving++;
        }
    }
    return surviving;
}

static embed_u32 error_lattice(SameSymbol same, const void *domain, const embed_word *bases, embed_word base_count,
                               embed_word pattern_base, const embed_iword *displacements, unsigned point_count,
                               const unsigned *anchors, unsigned anchor_count, embed_u32 *found)
{
    embed_u32 error = 0u;
    embed_u32 occurrences = 0u;

    for (embed_word index = 0u; index < base_count; index++)
    {
        const embed_iword base = (embed_iword)bases[index];
        unsigned matched = 0u;

        while ((matched < point_count) &&
               (same(domain, (embed_word)(base + displacements[matched]),
                     (embed_word)((embed_iword)pattern_base + displacements[matched])) != EMBED_FALSE))
        {
            matched++;
        }
        if (matched < point_count)
        {
            continue;
        }
        occurrences++;

        for (unsigned which = 0u; which < anchor_count; which++)
        {
            const embed_iword reach = displacements[anchors[which]];

            if (same(domain, (embed_word)(base + reach), (embed_word)((embed_iword)pattern_base + reach)) ==
                EMBED_FALSE)
            {
                error++;
                break;
            }
        }
    }
    *found = occurrences;
    return error;
}

static unsigned pick_lattice_anchors(LatticeRule rule, unsigned point_count, unsigned want, unsigned *anchors,
                                     embed_u64 salt)
{
    if (want > point_count)
    {
        return 0u;
    }

    switch (rule)
    {
    case ANCHOR_SPREAD: {
        for (unsigned index = 0u; index < want; index++)
        {
            anchors[index] = (index * point_count) / want;
        }
        break;
    }
    case ANCHOR_SHUFFLED: {
        unsigned order[PATTERN_POINTS_MAX];
        embed_u8 noise[PATTERN_POINTS_MAX];

        draw_bytes(noise, EMBED_SIZEOF(noise), salt);

        for (unsigned index = 0u; index < point_count; index++)
        {
            order[index] = index;
        }
        for (unsigned slot = point_count - 1u; slot > 0u; slot--)
        {
            const unsigned pick = (unsigned)noise[slot] % (slot + 1u);
            const unsigned held = order[slot];

            order[slot] = order[pick];
            order[pick] = held;
        }
        for (unsigned index = 0u; index < want; index++)
        {
            anchors[index] = order[index];
        }
        break;
    }
    case ANCHOR_LEADING:
    default: {
        for (unsigned index = 0u; index < want; index++)
        {
            anchors[index] = index;
        }
        break;
    }
    }
    return want;
}

static void report_lattice(const LatticeCase *shape)
{
    static const LatticeRule rules[] = {ANCHOR_LEADING, ANCHOR_SPREAD, ANCHOR_SHUFFLED};

    const embed_word step = (shape->base_count > PATTERN_SAMPLES) ? (shape->base_count / PATTERN_SAMPLES) : 1u;

    for (embed_word which = 0u; which < (EMBED_SIZEOF(rules) / EMBED_SIZEOF(rules[0])); which++)
    {
        const LatticeRule rule = rules[which];

        for (unsigned count = 1u; (count <= LATTICE_MAX_ANCHORS) && (count <= shape->point_count); count++)
        {
            embed_u32 checked = 0u;
            embed_u32 error = 0u;
            double candidates = 0.0;
            unsigned samples = 0u;

            for (embed_word index = 0u; index < shape->base_count; index += step)
            {
                const embed_word pattern_base = shape->bases[index];
                unsigned anchors[LATTICE_MAX_ANCHORS];
                embed_u32 found = 0u;

                if (pick_lattice_anchors(rule, shape->point_count, count, anchors, (embed_u64)index) < count)
                {
                    continue;
                }

                error += error_lattice(shape->same, shape->domain, shape->bases, shape->base_count, pattern_base,
                                       shape->displacements, shape->point_count, anchors, count, &found);
                checked += found;
                candidates += (double)candidates_lattice(shape->same, shape->domain, shape->bases, shape->base_count,
                                                         pattern_base, shape->displacements, anchors, count);
                samples++;
            }

            if (samples == 0u)
            {
                continue;
            }

            {
                VerbaLinea *const output_line = platform_line_out();
                mmgr_line_put(output_line, "ancorae_lattice,");
                mmgr_line_put(output_line, shape->name);
                mmgr_line_put(output_line, ",");
                mmgr_line_put(output_line, rule_name(rule));
                mmgr_line_put(output_line, ",");
                mmgr_line_decimal(output_line, shape->point_count, 1u);
                mmgr_line_put(output_line, ",");
                mmgr_line_decimal(output_line, count, 1u);
                mmgr_line_put(output_line, ",");
                mmgr_line_decimal(output_line, (unsigned)shape->base_count, 1u);
                mmgr_line_put(output_line, ",");
                mmgr_line_decimal(output_line, samples, 1u);
                mmgr_line_put(output_line, ",");
                mmgr_line_decimal(output_line, checked, 1u);
                mmgr_line_put(output_line, ",");
                mmgr_line_fixed(output_line, (double)(candidates / (double)samples), 2u, 0u, EMBED_FALSE);
                mmgr_line_put(output_line, ",");
                mmgr_line_put(output_line, (checked == 0u) ? "none" : ((error == 0u) ? "hold" : "BROKEN"));
                mmgr_line_ch(output_line, '\n');
                platform_line_out_ended();
            }
        }
    }
}

#define LINE_LENGTH 4096u

#define GRID_SIDE 64u

#define CUBE_SIDE 16u

#define FIELD_LENGTH 4096u

#define SCATTER_SIDE 5u

static embed_u8 s_line[LINE_LENGTH];
static embed_u8 s_grid[GRID_SIDE * GRID_SIDE];
static embed_u8 s_cube[CUBE_SIDE * CUBE_SIDE * CUBE_SIDE];

static double _Complex s_field[FIELD_LENGTH];

static embed_word s_line_bases[LINE_LENGTH];

static embed_word s_shuffled_bases[LINE_LENGTH];
static embed_word s_grid_bases[GRID_SIDE * GRID_SIDE];
static embed_word s_cube_bases[CUBE_SIDE * CUBE_SIDE * CUBE_SIDE];
static embed_word s_field_bases[FIELD_LENGTH];

static embed_iword s_line_points[PATTERN_POINTS_MAX];
static embed_iword s_grid_box[PATTERN_POINTS];
static embed_iword s_grid_scatter[PATTERN_POINTS];
static embed_iword s_grid_turned[PATTERN_POINTS];
static embed_iword s_cube_box[PATTERN_POINTS];

static unsigned plant(embed_u8 *domain, const embed_word *bases, embed_word base_count, embed_word pattern_base,
                      const embed_iword *displacements, unsigned point_count, unsigned copies)
{
    unsigned written = 0u;

    if ((base_count == 0u) || (copies == 0u))
    {
        return 0u;
    }

    const embed_word step = (base_count > copies) ? (base_count / copies) : 1u;

    for (embed_word index = 0u; (index < base_count) && (written < copies); index += step)
    {
        const embed_iword target = (embed_iword)bases[index];

        if (bases[index] == pattern_base)
        {
            continue;
        }
        for (unsigned point = 0u; point < point_count; point++)
        {
            const embed_iword reach = displacements[point];

            domain[(embed_word)(target + reach)] = domain[(embed_word)((embed_iword)pattern_base + reach)];
        }
        written++;
    }
    return written;
}

static embed_bool same_byte(const void *domain, embed_word left, embed_word right)
{
    const embed_u8 *const bytes = (const embed_u8 *)domain;

    return (bytes[left] == bytes[right]) ? EMBED_TRUE : EMBED_FALSE;
}

static embed_bool same_field(const void *domain, embed_word left, embed_word right)
{
    const double _Complex *const values = (const double _Complex *)domain;

    return (EMBED_CALL(memor.cmp, MemoriaCfg, .src = &values[left], .other = &values[right],
                       .bytes = EMBED_SIZEOF(values[0])) == 0)
               ? EMBED_TRUE
               : EMBED_FALSE;
}

static void fill_levels(embed_u8 *into, embed_word length, embed_u64 salt, unsigned levels)
{
    draw_bytes(into, length, salt);

    if (levels < 256u)
    {
        for (embed_word index = 0u; index < length; index++)
        {
            into[index] = (embed_u8)(into[index] % levels);
        }
    }
}

static void fill_field(void)
{
    double _Complex alphabet[SYMBOL_LEVELS];
    embed_u8 picks[FIELD_LENGTH];

    for (unsigned level = 0u; level < SYMBOL_LEVELS; level++)
    {
        const double real = arith_root((double)(2u + (level * 3u)));
        const double imaginary = arith_root((double)(5u + (level * 7u)));

        alphabet[level] = __builtin_complex(real, imaginary);
    }

    draw_bytes(picks, EMBED_SIZEOF(picks), 0x5EEDu);

    for (embed_word index = 0u; index < FIELD_LENGTH; index++)
    {
        s_field[index] = alphabet[picks[index] % SYMBOL_LEVELS];
    }
}

static embed_word build_line(unsigned points)
{
    embed_word count = 0u;

    for (unsigned point = 0u; point < points; point++)
    {
        s_line_points[point] = (embed_iword)point;
    }
    for (embed_word start = 0u; (start + points) <= LINE_LENGTH; start++)
    {
        s_line_bases[count] = start;
        count++;
    }
    return count;
}

static void build_shuffled(embed_word count)
{
    embed_u64 state = 0x9A17C0DEULL;

    for (embed_word index = 0u; index < count; index++)
    {
        s_shuffled_bases[index] = s_line_bases[index];
    }
    for (embed_word slot = count - 1u; slot > 0u; slot--)
    {
        const embed_word pick = (embed_word)(next_random(&state) % (embed_u64)(slot + 1u));
        const embed_word retained = s_shuffled_bases[slot];

        s_shuffled_bases[slot] = s_shuffled_bases[pick];
        s_shuffled_bases[pick] = retained;
    }
}

static embed_word build_field(void)
{
    embed_word count = 0u;

    for (embed_word start = 0u; (start + PATTERN_POINTS) <= FIELD_LENGTH; start++)
    {
        s_field_bases[count] = start;
        count++;
    }
    return count;
}

static embed_word build_grid(void)
{
    static const unsigned scatter[PATTERN_POINTS][2] = {{0u, 0u}, {0u, 3u}, {1u, 1u}, {2u, 4u},
                                                        {3u, 0u}, {3u, 2u}, {4u, 1u}, {4u, 4u}};
    embed_word count = 0u;

    for (unsigned point = 0u; point < PATTERN_POINTS; point++)
    {
        const unsigned row = point / 4u;
        const unsigned column = point % 4u;

        s_grid_box[point] = (embed_iword)((row * GRID_SIDE) + column);
        s_grid_scatter[point] = (embed_iword)((scatter[point][0] * GRID_SIDE) + scatter[point][1]);
        s_grid_turned[point] =
            (embed_iword)((scatter[point][1] * GRID_SIDE) + ((SCATTER_SIDE - 1u) - scatter[point][0]));
    }

    for (unsigned row = 0u; (row + SCATTER_SIDE) <= GRID_SIDE; row++)
    {
        for (unsigned column = 0u; (column + SCATTER_SIDE) <= GRID_SIDE; column++)
        {
            s_grid_bases[count] = (embed_word)((row * GRID_SIDE) + column);
            count++;
        }
    }
    return count;
}

static embed_word build_cube(void)
{
    embed_word count = 0u;

    for (unsigned point = 0u; point < PATTERN_POINTS; point++)
    {
        const unsigned plane = point / 4u;
        const unsigned row = (point / 2u) % 2u;
        const unsigned column = point % 2u;

        s_cube_box[point] = (embed_iword)((plane * CUBE_SIDE * CUBE_SIDE) + (row * CUBE_SIDE) + column);
    }

    for (unsigned plane = 0u; (plane + 2u) <= CUBE_SIDE; plane++)
    {
        for (unsigned row = 0u; (row + 2u) <= CUBE_SIDE; row++)
        {
            for (unsigned column = 0u; (column + 2u) <= CUBE_SIDE; column++)
            {
                s_cube_bases[count] = (embed_word)((plane * CUBE_SIDE * CUBE_SIDE) + (row * CUBE_SIDE) + column);
                count++;
            }
        }
    }
    return count;
}

#define MAX_DIMENSION 8u

#define DOMAIN_MAX 65536u

static embed_u8 s_hypercube[DOMAIN_MAX];
static embed_word s_hypercube_bases[DOMAIN_MAX];
static embed_iword s_hypercube_points[PATTERN_POINTS_MAX];

static embed_word build_hypercube(unsigned dimension, unsigned side, unsigned points, embed_word *cells)
{
    const unsigned extent = (points <= 1u) ? 1u : (2u + ((points - 2u) / dimension));

    embed_word stride[MAX_DIMENSION];
    embed_word total = 1u;

    for (unsigned axis = 0u; axis < dimension; axis++)
    {
        stride[axis] = total;
        total *= side;
    }
    *cells = total;

    if (side < extent)
    {
        return 0u;
    }

    s_hypercube_points[0] = 0;

    for (unsigned point = 1u; point < points; point++)
    {
        const unsigned axis = (point - 1u) % dimension;
        const unsigned step = 1u + ((point - 1u) / dimension);

        s_hypercube_points[point] = (embed_iword)((embed_word)step * stride[axis]);
    }

    const unsigned room = (side - extent) + 1u;
    embed_word written = 0u;
    embed_word combinations = 1u;

    for (unsigned axis = 0u; axis < dimension; axis++)
    {
        combinations *= room;
    }

    for (embed_word which = 0u; which < combinations; which++)
    {
        embed_word offset = 0u;
        embed_word remaining = which;

        for (unsigned axis = 0u; axis < dimension; axis++)
        {
            offset += (remaining % room) * stride[axis];
            remaining /= room;
        }
        s_hypercube_bases[written] = offset;
        written++;
    }
    return written;
}

static void report_swept(const LatticeCase *shape, unsigned levels, unsigned planted, embed_word pattern_base)
{
    static const LatticeRule rules[] = {ANCHOR_LEADING, ANCHOR_SPREAD, ANCHOR_SHUFFLED};

    for (embed_word which = 0u; which < (EMBED_SIZEOF(rules) / EMBED_SIZEOF(rules[0])); which++)
    {
        const LatticeRule rule = rules[which];

        for (unsigned count = 1u; count <= shape->point_count; count++)
        {
            unsigned anchors[LATTICE_MAX_ANCHORS];
            embed_u32 found = 0u;

            if (pick_lattice_anchors(rule, shape->point_count, count, anchors, (embed_u64)count) < count)
            {
                continue;
            }

            const embed_u32 error =
                error_lattice(shape->same, shape->domain, shape->bases, shape->base_count, pattern_base,
                              shape->displacements, shape->point_count, anchors, count, &found);
            const embed_u32 surviving = candidates_lattice(shape->same, shape->domain, shape->bases, shape->base_count,
                                                           pattern_base, shape->displacements, anchors, count);

            {
                VerbaLinea *const output_line = platform_line_out();
                mmgr_line_put(output_line, "ancorae_sweep,");
                mmgr_line_put(output_line, shape->name);
                mmgr_line_put(output_line, ",");
                mmgr_line_put(output_line, rule_name(rule));
                mmgr_line_put(output_line, ",");
                mmgr_line_decimal(output_line, levels, 1u);
                mmgr_line_put(output_line, ",");
                mmgr_line_decimal(output_line, shape->point_count, 1u);
                mmgr_line_put(output_line, ",");
                mmgr_line_decimal(output_line, count, 1u);
                mmgr_line_put(output_line, ",");
                mmgr_line_decimal(output_line, (unsigned)shape->base_count, 1u);
                mmgr_line_put(output_line, ",");
                mmgr_line_decimal(output_line, found, 1u);
                mmgr_line_put(output_line, ",");
                mmgr_line_decimal(output_line, planted, 1u);
                mmgr_line_put(output_line, ",");
                mmgr_line_decimal(output_line, surviving, 1u);
                mmgr_line_put(output_line, ",");
                mmgr_line_put(output_line, (found == 0u) ? "none" : ((error == 0u) ? "hold" : "BROKEN"));
                mmgr_line_ch(output_line, '\n');
                platform_line_out_ended();
            }
        }
    }
}

int program_main(int argc, char **argv)
{
    (void)argc;
    (void)argv;
    fill_levels(s_line, EMBED_SIZEOF(s_line), 0x11u, SYMBOL_LEVELS);
    fill_levels(s_grid, EMBED_SIZEOF(s_grid), 0x22u, SYMBOL_LEVELS);
    fill_levels(s_cube, EMBED_SIZEOF(s_cube), 0x33u, SYMBOL_LEVELS);
    fill_field();

    const embed_word line_bases = build_line(PATTERN_POINTS);

    build_shuffled(line_bases);

    const embed_word grid_bases = build_grid();
    const embed_word cube_bases = build_cube();
    const embed_word field_bases = build_field();

    const LatticeCase cases[] = {
        {"line1d", s_line, same_byte, s_line_bases, line_bases, s_line_points, PATTERN_POINTS},
        {"line1d_unordered", s_line, same_byte, s_shuffled_bases, line_bases, s_line_points, PATTERN_POINTS},
        {"grid2d_box", s_grid, same_byte, s_grid_bases, grid_bases, s_grid_box, PATTERN_POINTS},
        {"grid2d_scatter", s_grid, same_byte, s_grid_bases, grid_bases, s_grid_scatter, PATTERN_POINTS},
        {"grid2d_turned", s_grid, same_byte, s_grid_bases, grid_bases, s_grid_turned, PATTERN_POINTS},
        {"cube3d_box", s_cube, same_byte, s_cube_bases, cube_bases, s_cube_box, PATTERN_POINTS},
        {"field1d_complex", s_field, same_field, s_field_bases, field_bases, s_line_points, PATTERN_POINTS},
    };

    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "bench,domain,rule,points,anchors,positions,samples,occurrences,candidates,verdict");
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }

    for (embed_word index = 0u; index < (EMBED_SIZEOF(cases) / EMBED_SIZEOF(cases[0])); index++)
    {
        report_lattice(&cases[index]);
    }

    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "bench,domain,points,disagreements,verdict");
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }
    {
        unsigned anchors[LATTICE_MAX_ANCHORS];
        unsigned disagreed = 0u;

        for (unsigned count = 1u; count <= PATTERN_POINTS; count++)
        {
            if (pick_lattice_anchors(ANCHOR_SPREAD, PATTERN_POINTS, count, anchors, 0u) < count)
            {
                continue;
            }

            for (embed_word sample = 0u; sample < PATTERN_SAMPLES; sample++)
            {
                const embed_word pattern_base = s_line_bases[(sample * line_bases) / PATTERN_SAMPLES];
                embed_u32 ordered_found = 0u;
                embed_u32 shuffled_found = 0u;

                const embed_u32 ordered_error =
                    error_lattice(same_byte, s_line, s_line_bases, line_bases, pattern_base, s_line_points,
                                  PATTERN_POINTS, anchors, count, &ordered_found);
                const embed_u32 shuffled_error =
                    error_lattice(same_byte, s_line, s_shuffled_bases, line_bases, pattern_base, s_line_points,
                                  PATTERN_POINTS, anchors, count, &shuffled_found);

                if ((ordered_found != shuffled_found) || (ordered_error != shuffled_error))
                {
                    disagreed++;
                }
            }
        }
        {
            VerbaLinea *const output_line = platform_line_out();
            mmgr_line_put(output_line, "ancorae_order,line1d,");
            mmgr_line_decimal(output_line, PATTERN_POINTS, 1u);
            mmgr_line_put(output_line, ",");
            mmgr_line_decimal(output_line, disagreed, 1u);
            mmgr_line_put(output_line, ",");
            mmgr_line_put(output_line, (disagreed == 0u) ? "hold" : "BROKEN");
            mmgr_line_ch(output_line, '\n');
            platform_line_out_ended();
        }
    }

    static const unsigned sides[MAX_DIMENSION + 1u] = {0u, 4096u, 64u, 20u, 10u, 6u, 5u, 4u, 3u};

    for (unsigned dimension = 1u; dimension <= MAX_DIMENSION; dimension++)
    {
        embed_word cells = 0u;
        const embed_word bases = build_hypercube(dimension, sides[dimension], PATTERN_POINTS, &cells);
        char label[16];

        if (bases == 0u)
        {
            continue;
        }
        fill_levels(s_hypercube, cells, 0x400u + dimension, SYMBOL_LEVELS);
        {
            VerbaLinea buffer_line = mmgr_line_over(label, EMBED_SIZEOF(label));
            mmgr_line_put(&buffer_line, "cube");
            mmgr_line_decimal(&buffer_line, dimension, 1u);
            mmgr_line_put(&buffer_line, "d");
            (void)mmgr_line_finish(&buffer_line);
        }

        const LatticeCase shape = {label, s_hypercube,        same_byte,     s_hypercube_bases,
                                   bases, s_hypercube_points, PATTERN_POINTS};

        report_lattice(&shape);
    }

    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line,
                      "bench,geometry,rule,levels,points,anchors,positions,occurrences,planted,candidates,verdict");
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }

    for (embed_word which_level = 0u; which_level < (EMBED_SIZEOF(ALPHABET_SIZES) / EMBED_SIZEOF(ALPHABET_SIZES[0]));
         which_level++)
    {
        const unsigned levels = ALPHABET_SIZES[which_level];

        for (embed_word which_points = 0u; which_points < (EMBED_SIZEOF(POINT_COUNTS) / EMBED_SIZEOF(POINT_COUNTS[0]));
             which_points++)
        {
            const unsigned points = POINT_COUNTS[which_points];

            fill_levels(s_line, EMBED_SIZEOF(s_line), 0x11u, levels);

            const embed_word swept_bases = build_line(points);
            const embed_word seat = s_line_bases[0];
            const unsigned planted =
                plant(s_line, s_line_bases, swept_bases, seat, s_line_points, points, PLANTED_COPIES);
            const LatticeCase line = {"line1d", s_line, same_byte, s_line_bases, swept_bases, s_line_points, points};

            report_swept(&line, levels, planted, seat);

            embed_word cells = 0u;
            const embed_word cube_swept = build_hypercube(3u, 20u, points, &cells);

            if (cube_swept == 0u)
            {
                continue;
            }
            fill_levels(s_hypercube, cells, 0x77u, levels);

            const embed_word cube_seat = s_hypercube_bases[0];
            const unsigned cube_planted = plant(s_hypercube, s_hypercube_bases, cube_swept, cube_seat,
                                                s_hypercube_points, points, PLANTED_COPIES);
            const LatticeCase cube = {"cube3d",   s_hypercube,        same_byte, s_hypercube_bases,
                                      cube_swept, s_hypercube_points, points};

            report_swept(&cube, levels, cube_planted, cube_seat);
        }
    }
    return 0;
}
