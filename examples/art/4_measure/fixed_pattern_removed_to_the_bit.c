// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// Catalog: ART-4-005
//
// The fixed pattern of a camera taken off a stack of frames to the last bit.
//
//   Usage:  examples/art/build_art.sh fixed_pattern_removed_to_the_bit
//
// The program reads no corpus. Its scene is a drawn one whose sum over the frames is 0 at each pixel. The pattern is
// one value for each pixel, the same in every frame. The mean of a pixel over the frames is thus the pattern, and the
// rest is the scene.
//
// The program finds the period of the stack first. It must be one frame, and its ratio must be above that of every
// drawn order of the same values. A stack with no pattern and a stack with impulses must both stay below, and nothing
// goes from them. The score of 100% counts only because of those two.
//
// The floor is a part of the scene that never moves. It has the same shape as the pattern, and it goes with it. A dark
// frame or a scene that moves is thus necessary for this correction.
#include "../picture_noise.h"

#define FIXED_PEDESTAL 128
#define FIXED_DEPTHS 4u
#define FIXED_ARMS 3u

static const int s_depths[FIXED_DEPTHS] = {0, 5, 15, 30};

// the stacks are static, and the pool holds the means and the work of the exact numbers
unsigned long long program_pool_bytes(int count, char **words)
{
    (void)count;
    (void)words;
    return 1ULL << 24u;
}

// each value in the range of a byte. 0 where one of them is outside of it
static int fixed_raised(const int *values, int *raised)
{
    int inside = 1;
    for (unsigned int at = 0u; at < PICTURE_VALUES; at += 1u)
    {
        raised[at] = values[at] + FIXED_PEDESTAL;
        inside = inside && (raised[at] >= 0) && (raised[at] <= 255);
    }
    return inside;
}

static void fixed_cell_put(VerbaLinea *line, const ExactRational *value, double scale, unsigned int decimals,
                           unsigned int columns)
{
    char cell[32];
    VerbaLinea words = mmgr_line_over(cell, EMBED_SIZEOF(cell));
    picture_value_put(&words, value, scale, decimals);
    (void)mmgr_line_finish(&words);
    mmgr_line_put_columns(line, cell, columns);
}

// The best period of a stack, its ratio, and the ratio of one drawn order at that same period
static void fixed_period_put(VerbaLinea *line, const int *raised, PhasePeriod *live, ExactRational *dead, int *has)
{
    static int s_shuffled[PICTURE_VALUES];
    phase_energy_period(raised, PICTURE_VALUES, PICTURE_FRAME, live);
    drawn_scene_shuffled(raised, PICTURE_VALUES, PICTURE_NULL_SEED, s_shuffled);
    *has = live->found && phase_energy_ratio(s_shuffled, PICTURE_VALUES, live->period, dead);
    mmgr_line_put(line, "detector period ");
    mmgr_line_decimal(line, live->period, 1u);
}

// The stack with a pattern, the scene alone, and the scene with impulses, each against the band of the first one
static int fixed_arms_put(VerbaLinea *line, const int *stack, const int *scene, const PhaseBand *band)
{
    static const char *const s_names[FIXED_ARMS] = {"matched pattern", "no pattern", "wrong type (impulses)"};
    static int s_arm[PICTURE_VALUES];
    static int s_raised[PICTURE_VALUES];
    const int reach = 2 * (int)PICTURE_SWING;
    int ok = 1;
    for (unsigned int arm = 0u; ok && (arm < FIXED_ARMS); arm += 1u)
    {
        PhasePeriod live;
        PictureRemoval removal;
        for (unsigned int at = 0u; at < PICTURE_VALUES; at += 1u)
        {
            s_arm[at] = (arm == 0u) ? stack[at] : scene[at];
        }
        if (arm == 2u)
        {
            picture_impulses(s_arm, PICTURE_VALUES, PICTURE_VALUES / 12u, -reach, reach, PICTURE_SEED);
        }
        (void)fixed_raised(s_arm, s_raised);
        phase_energy_period(s_raised, PICTURE_VALUES, PICTURE_FRAME, &live);
        const int present = live.found && (exact_rational_order(&live.ratio, &band->high) > 0);
        mmgr_line_put(line, "  ");
        mmgr_line_put_columns(line, s_names[arm], 25u);
        fixed_cell_put(line, &live.ratio, 1.0, 3u, 13u);
        mmgr_line_put_columns(line, present ? "True" : "False", 13u);
        if (present)
        {
            ok = picture_removed(s_arm, scene, PICTURE_VALUES, live.period, &removal);
            mmgr_line_put(line, "remove -> NRR ");
            picture_value_put(line, &removal.share, 100.0, 2u);
            mmgr_line_put(line, "%\n");
        }
        else if (arm == 1u)
        {
            mmgr_line_put(line, "decline -> returned untouched: True\n");
        }
        else
        {
            mmgr_line_put(line, "decline -> noise left intact, NRR 0.00%\n");
        }
    }
    return ok;
}

// the first pixel brighter by a depth in every frame, and what the correction then takes with the pattern
static int fixed_floor_put(VerbaLinea *line, const int *scene, const int *pattern)
{
    static int s_shaped[PICTURE_VALUES];
    static int s_dirty[PICTURE_VALUES];
    int ok = 1;
    mmgr_line_put(line, "  floor: a static scene feature cannot be told from a fixed pattern\n"
                        "  depth      reduction      what the loss is\n");
    for (unsigned int row = 0u; ok && (row < FIXED_DEPTHS); row += 1u)
    {
        PictureRemoval removal;
        char cell[16];
        VerbaLinea words = mmgr_line_over(cell, EMBED_SIZEOF(cell));
        for (unsigned int at = 0u; at < PICTURE_VALUES; at += 1u)
        {
            s_shaped[at] = scene[at] + (((at % PICTURE_FRAME) == 0u) ? s_depths[row] : 0);
        }
        picture_stacked(s_shaped, PICTURE_VALUES, pattern, PICTURE_FRAME, s_dirty);
        ok = picture_removed(s_dirty, s_shaped, PICTURE_VALUES, PICTURE_FRAME, &removal);
        mmgr_line_decimal_signed(&words, s_depths[row]);
        (void)mmgr_line_finish(&words);
        mmgr_line_put(line, "  ");
        mmgr_line_put_columns(line, cell, 11u);
        fixed_cell_put(line, &removal.share, 100.0, 4u, 15u);
        mmgr_line_put(line, (s_depths[row] == 0) ? "full rejection\n"
                                                 : "a static feature, indistinguishable from the pattern\n");
    }
    return ok;
}

static void fixed_inputs_put(VerbaLinea *line)
{
    mmgr_line_put(line, "  fixed-pattern video noise removed to the bit\n  declared inputs: frame=");
    mmgr_line_decimal(line, PICTURE_SIDE, 1u);
    mmgr_line_ch(line, 'x');
    mmgr_line_decimal(line, PICTURE_SIDE, 1u);
    mmgr_line_put(line, " frames=");
    mmgr_line_decimal(line, PICTURE_FRAMES, 1u);
    mmgr_line_put(line, " swing=");
    mmgr_line_decimal(line, PICTURE_SWING, 1u);
    mmgr_line_put(line, " pattern=");
    mmgr_line_decimal(line, PICTURE_PATTERN, 1u);
    mmgr_line_put(line, " pedestal=");
    mmgr_line_decimal_signed(line, FIXED_PEDESTAL);
    mmgr_line_put(line, " seed=0xF17A\n\n");
}

// The period of a drawn order of the stack, and the correction at a period that is wrong by one
static int fixed_null_put(VerbaLinea *line, const int *raised, const int *stack, const int *scene)
{
    static int s_shuffled[PICTURE_VALUES];
    PhasePeriod live;
    ExactRational dead;
    PictureRemoval removal;
    int has = 0;
    drawn_scene_shuffled(raised, PICTURE_VALUES, PICTURE_SEED, s_shuffled);
    mmgr_line_put(line, "  null: shuffled stack ");
    fixed_period_put(line, s_shuffled, &live, &dead, &has);
    mmgr_line_put(line, " live ");
    picture_ratio_put(line, live.found, &live.ratio, 3u);
    mmgr_line_put(line, " vs shuffle ");
    picture_ratio_put(line, has, &dead, 3u);
    const int ok = picture_removed(stack, scene, PICTURE_VALUES, PICTURE_FRAME - 1u, &removal);
    mmgr_line_put(line, "\n  null: rejecting at the wrong period ");
    mmgr_line_decimal(line, PICTURE_FRAME - 1u, 1u);
    mmgr_line_put(line, " reduces noise by ");
    picture_value_put(line, &removal.share, 100.0, 4u);
    mmgr_line_put(line, "% (near zero)\n\n");
    return ok;
}

static void fixed_band_put(VerbaLinea *line, const PhaseBand *band)
{
    mmgr_line_put(line, "  negative controls: the score licensing the 100 is the 0 the wrong noise scores.\n"
                        "  null band over ");
    mmgr_line_decimal(line, PICTURE_DRAWS, 1u);
    mmgr_line_put(line, " shuffles spans ");
    picture_value_put(line, &band->low, 1.0, 3u);
    mmgr_line_put(line, " to ");
    picture_value_put(line, &band->high, 1.0, 3u);
    mmgr_line_put(line, "; a frame period must clear the top ");
    picture_value_put(line, &band->high, 1.0, 3u);
    mmgr_line_put(line, ":\n  case                     live ratio   above band   outcome\n");
}

int program_main(int argc, char **argv)
{
    (void)argc;
    (void)argv;
    static int s_scene[PICTURE_VALUES];
    static int s_stack[PICTURE_VALUES];
    static int s_raised[PICTURE_VALUES];
    static int s_room[PICTURE_VALUES];
    VerbaLinea *const line = platform_line_out();
    int pattern[PICTURE_FRAME];
    PhasePeriod live;
    PhaseBand band;
    ExactRational dead;
    PictureRemoval removal;
    int has = 0;
    unsigned int apart = 0u;
    int splits = 0;
    drawn_scene(PICTURE_FRAME, PICTURE_FRAMES, PICTURE_SWING, PICTURE_SEED, s_scene);
    picture_pattern(PICTURE_FRAME, PICTURE_PATTERN, PICTURE_SEED, pattern);
    picture_stacked(s_scene, PICTURE_VALUES, pattern, PICTURE_FRAME, s_stack);
    if (!fixed_raised(s_stack, s_raised))
    {
        mmgr_line_put(line, "control left the byte range; adjust SWING, PATTERN or PEDESTAL\n");
        return 1;
    }
    fixed_inputs_put(line);
    mmgr_line_put(line, "  identify: ");
    fixed_period_put(line, s_raised, &live, &dead, &has);
    mmgr_line_put(line, " (frame size ");
    mmgr_line_decimal(line, PICTURE_FRAME, 1u);
    mmgr_line_put(line, ")\n  identify: dispersion ratio live ");
    picture_ratio_put(line, live.found, &live.ratio, 3u);
    mmgr_line_put(line, " vs its own shuffle ");
    picture_ratio_put(line, has, &dead, 3u);
    int ok = picture_routes(s_stack, PICTURE_VALUES, PICTURE_FRAME, &apart, &splits) &&
             picture_removed(s_stack, s_scene, PICTURE_VALUES, PICTURE_FRAME, &removal);
    if (!ok)
    {
        // a stack that a step refuses has no removal to print
        mmgr_line_put(line, "\n  the removal did not run\n");
        return 1;
    }
    mmgr_line_put(line, "\n  reject: batch and incremental routes agree bit-exact: ");
    mmgr_line_put(line, (apart == 0u) ? "True" : "False");
    mmgr_line_put(line, "\n  reject: the broken route splits from both (the check has teeth): ");
    mmgr_line_put(line, splits ? "True" : "False");
    mmgr_line_put(line, "\n  reject: residual equals the moving scene as integers: ");
    mmgr_line_put(line, removal.exact ? "True" : "False");
    mmgr_line_put(line, "\n  reject: noise reduction ratio ");
    exact_rational_put(line, &removal.share);
    mmgr_line_put(line, " = ");
    picture_value_put(line, &removal.share, 100.0, 4u);
    mmgr_line_put(line, "%\n\n");

    ok = ok && fixed_null_put(line, s_raised, s_stack, s_scene);
    phase_energy_band(s_raised, PICTURE_VALUES, PICTURE_FRAME, PICTURE_DRAWS, PICTURE_NULL_SEED, drawn_scene_shuffled,
                      s_room, &band);
    fixed_band_put(line, &band);
    ok = ok && fixed_arms_put(line, s_stack, s_scene, &band);
    mmgr_line_ch(line, '\n');
    ok = ok && fixed_floor_put(line, s_scene, pattern);
    mmgr_line_put(line, "\n  depth zero is the full rejection: the scene moves everywhere, the pattern is fixed,\n"
                        "  so the pattern is removed to the bit and the scene is retained. every row below it is the\n"
                        "  reason a fixed-pattern correction needs a dark frame or motion: a thing that never\n"
                        "  moves is signal wearing the noise's exact shape, and no instrument separates those.\n");
    return (ok && (apart == 0u) && splits && removal.exact) ? 0 : 1;
}
