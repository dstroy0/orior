// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// skeleton_constraint_rule_test.c: the check of the rows of the properties of a constraint, and of the values of a
// constraint for them, with no editor. The skeleton has a constraint of each kind and one animation
#include "../../../../../includes/base/arith/arith.h"
#include "../../../../../includes/platform/platform.h"
#include "../../../../../includes/reddo/reddo2d/dopesheet.h"
#include "../../../../../ui/r2d/r2d.h"
#include "../../../../../ui/r2d/skeleton/skeleton_constraint_rule.h"
#include "../cli/cli_check.h"

#include "cellularum_laboro/cellularum_laboro.h"

void r2d_said(const R2dCfg *args)
{
    cli_check(0, args->text);
}

int r2d_refused(const R2dCfg *args)
{
    cli_check(0, args->text);
    return 1;
}

// the cell of the tables of the skeleton, at the alignment of a double
#define CHECK_CELL_DOUBLES (1u << 14u)
// the places of the constraints in the text
#define CHECK_IK 0u
#define CHECK_TRANSFORM 1u
#define CHECK_PATH 2u
#define CHECK_PHYSICS 3u
#define CHECK_SLIDER 4u
#define CHECK_REACHED 5u
static double s_cell[CHECK_CELL_DOUBLES];
static Reddo2dSkeleton s_skeleton;
static Reddo2dPose s_pose;
static const R2dSkeletonConstraintRule *s_rules[R2D_SKELETON_CONSTRAINT_ROWS];
static const char s_text[] = "skeleton limb\n"
                             "fps 10\n"
                             "bone root\n"
                             "bone root.leg x 6 y 2 length 4\n"
                             "bone hand x 1 y 5\n"
                             "slot root.rail\n"
                             "ik reach bones root.leg target hand mix 0\n"
                             "transform follow bones root.leg target hand mixRotate 0 mixX 0 mixScaleX 0 mixShearY 0\n"
                             "path ride bones root.leg target root.rail mixRotate 0 mixX 0\n"
                             "physics swing bone root.leg gravityGlobal true\n"
                             "slider glide animation sway time 0.3\n"
                             "slider lean animation sway bone hand property scaleX from 2 to 0.5 scale 0.25 max 1\n"
                             "animation sway\n"
                             "time 0\n"
                             "reach.mix(0 0)\n"
                             "swing.reset()\n"
                             "physics gravity(2)\n"
                             "time 1\n"
                             "reach.mix(0 0)\n"
                             "end\n";

// 1 where the text of the check reads into the skeleton, with its setup pose
static int skeleton_read(void)
{
    const unsigned int length = (unsigned int)(EMBED_SIZEOF(s_text) - 1u);
    Reddo2dSkeletonCounts counts;
    unsigned int line = 0u;
    if ((EMBED_CALL(reddo2d_skeleton.counted, Reddo2dSkeletonCfg, .text = s_text, .length = length,
                    .counts_out = &counts) != REDDO2D_READ) ||
        (EMBED_CALL(reddo2d_skeleton.bytes, Reddo2dSkeletonCfg, .counts = &counts) > EMBED_SIZEOF(s_cell)))
    {
        return 0;
    }
    EMBED_CALL(reddo2d_skeleton.laid, Reddo2dSkeletonCfg, .counts = &counts, .cell = s_cell, .skeleton = &s_skeleton);
    if (EMBED_CALL(reddo2d_skeleton.read, Reddo2dSkeletonCfg, .text = s_text, .length = length, .skeleton = &s_skeleton,
                   .owner = g_view_owner, .line_out = &line) != REDDO2D_READ)
    {
        return 0;
    }
    EMBED_CALL(reddo2d_pose.setup, Reddo2dPoseCfg, .skeleton_read = &s_skeleton, .pose = &s_pose);
    EMBED_CALL(reddo2d_pose.world, Reddo2dPoseCfg, .pose = &s_pose);
    return 1;
}

// the constraint `constraint` at the frame `frame` of the animation, or of the setup pose where `animates` is 0
static R2dSkeletonConstraintRead constraint_at(unsigned int constraint, int animates, unsigned int frame)
{
    return EMBED_CALL(r2d_skeleton_constraint_rule.read, R2dSkeletonConstraintRuleCfg, .skeleton_read = &s_skeleton,
                      .pose_read = &s_pose, .constraint = constraint, .animates = animates,
                      .animation = animates ? 0u : REDDO2D_NONE, .place = frame * REDDO2D_DOPESHEET_PARTS);
}

// The rule of the constraint `read` whose key in the statement is `word`, with the rules of its kind in the table.
// EMBED_NULL for none
static const R2dSkeletonConstraintRule *rule_found(const R2dSkeletonConstraintRead *read, const char *word)
{
    const R2dSkeletonConstraintRule *found = EMBED_NULL;
    const unsigned int count = EMBED_CALL(r2d_skeleton_constraint_rule.ruled, R2dSkeletonConstraintRuleCfg,
                                          .read_from = read, .rules_out = s_rules);
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        const int own =
            (s_rules[at]->word != EMBED_NULL) &&
            EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = s_rules[at]->word, .other = word, .cap = REDDO2D_CHAIN_BYTES);
        found = own ? s_rules[at] : found;
    }
    return found;
}

static int word_is(const char *text, const char *other)
{
    return EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = text, .other = other, .cap = REDDO2D_CHAIN_BYTES);
}

static void read_checked(void)
{
    const R2dSkeletonConstraintRead ik = constraint_at(CHECK_IK, 1, 0u);
    cli_check(ik.found && (ik.kind == REDDO2D_CONSTRAINT_IK) && (ik.links == 1u) &&
                  word_is(ik.names[R2D_CONSTRAINT_BONES], "leg") && word_is(ik.names[R2D_CONSTRAINT_TARGET], "hand"),
              "the read has the kind of the constraint, its bone and its target");
    cli_check((ik.bone_lines[0] == s_skeleton.bones[1].line) && (ik.target_line == s_skeleton.bones[2].line),
              "the read has the lines of the bone and of the target");
    cli_check((rule_found(&ik, "compress") != EMBED_NULL) && (rule_found(&ik, "softness") == EMBED_NULL),
              "an ik of one bone has Compress and no Softness");
    const unsigned int mix = R2D_CONSTRAINT_BIT(REDDO2D_TIMELINE_MIX);
    cli_check(((ik.keyed & mix) != 0u) && ((constraint_at(CHECK_IK, 1, 5u).keyed & mix) == 0u) &&
                  (constraint_at(CHECK_IK, 0, 0u).keyed == 0u),
              "a timeline has its bit at the frame of a key alone, and none in setup mode");
    cli_check((ik.physics == (1ULL << CHECK_PHYSICS)) && (ik.reset == (1ULL << CHECK_PHYSICS)),
              "the read has the physics constraints and their reset keys");
    cli_check((constraint_at(CHECK_PHYSICS, 1, 0u).keyed & R2D_CONSTRAINT_BIT(REDDO2D_TIMELINE_GRAVITY)) != 0u,
              "a global value of a constraint has the key that all of them share");
}

static void states_checked(void)
{
    const R2dSkeletonConstraintRead keyed = constraint_at(CHECK_IK, 1, 0u);
    const R2dSkeletonConstraintRead plain = constraint_at(CHECK_IK, 1, 5u);
    const R2dSkeletonConstraintRule *const rule = rule_found(&keyed, "mix");
    cli_check(rule != EMBED_NULL, "an ik has a mix");
    if (rule == EMBED_NULL)
    {
        return;
    }
    const unsigned int held = EMBED_CALL(r2d_skeleton_constraint_rule.state, R2dSkeletonConstraintRuleCfg, .rule = rule,
                                         .read_from = &keyed, .animates = 1);
    const unsigned int none = EMBED_CALL(r2d_skeleton_constraint_rule.state, R2dSkeletonConstraintRuleCfg, .rule = rule,
                                         .read_from = &plain, .animates = 1);
    const unsigned int changed =
        EMBED_CALL(r2d_skeleton_constraint_rule.state, R2dSkeletonConstraintRuleCfg, .rule = rule, .read_from = &plain,
                   .animates = 1, .changed = R2D_CONSTRAINT_BIT(REDDO2D_TIMELINE_MIX));
    const unsigned int off =
        EMBED_CALL(r2d_skeleton_constraint_rule.state, R2dSkeletonConstraintRuleCfg, .rule = rule, .read_from = &plain);
    cli_check((held == R2D_SKELETON_EDITOR_KEY_KEYED) && (none == R2D_SKELETON_EDITOR_KEY_NONE) &&
                  (changed == R2D_SKELETON_EDITOR_KEY_CHANGED) && (off == R2D_SKELETON_EDITOR_KEY_OFF),
              "the key button shows a key, no key, a change, and nothing in setup mode");
    const R2dSkeletonConstraintRule *const scale = rule_found(&keyed, "scaleY");
    cli_check(
        !EMBED_CALL(r2d_skeleton_constraint_rule.locked, R2dSkeletonConstraintRuleCfg, .rule = rule, .animates = 1) &&
            EMBED_CALL(r2d_skeleton_constraint_rule.locked, R2dSkeletonConstraintRuleCfg, .rule = scale,
                       .animates = 1) &&
            !EMBED_CALL(r2d_skeleton_constraint_rule.locked, R2dSkeletonConstraintRuleCfg, .rule = scale, .setup = 1),
        "a value with no timeline takes its change in setup mode alone");
}

static void values_checked(void)
{
    const R2dSkeletonConstraintRead ik = constraint_at(CHECK_IK, 0, 0u);
    const R2dSkeletonConstraintRule *const mix = rule_found(&ik, "mix");
    char word[R2D_CONSTRAINT_WORD_BYTES];
    const double most = EMBED_CALL(r2d_skeleton_constraint_rule.bounded, R2dSkeletonConstraintRuleCfg, .rule = mix,
                                   .read_from = &ik, .value = 250.0);
    const double half = EMBED_CALL(r2d_skeleton_constraint_rule.bounded, R2dSkeletonConstraintRuleCfg, .rule = mix,
                                   .read_from = &ik, .value = 50.0);
    cli_check((most == 1.0) && (half == 0.5), "a weight shows to 100, and the text has it to 1");
    const int puts = EMBED_CALL(r2d_skeleton_constraint_rule.worded, R2dSkeletonConstraintRuleCfg, .rule = mix,
                                .value = 0.5, .text_out = word);
    cli_check(puts && word_is(word, "0.5"), "a value has its word in the statement");
    cli_check(!EMBED_CALL(r2d_skeleton_constraint_rule.worded, R2dSkeletonConstraintRuleCfg, .rule = mix, .value = 1.0,
                          .text_out = word),
              "a value at its default has no word there");
    R2dSkeletonConstraintRead path = constraint_at(CHECK_PATH, 0, 0u);
    const R2dSkeletonConstraintRule *const mode = rule_found(&path, "spacingMode");
    (void)EMBED_CALL(r2d_skeleton_constraint_rule.worded, R2dSkeletonConstraintRuleCfg, .rule = mode, .value = 2.0,
                     .text_out = word);
    const char *const *const shown =
        EMBED_CALL(r2d_skeleton_constraint_rule.words, R2dSkeletonConstraintRuleCfg, .rule = mode);
    cli_check(word_is(word, "percent") && word_is(shown[2], "Percent"),
              "a mode has a word on show and one in the text");
    const R2dSkeletonConstraintRule *const spacing = rule_found(&path, "spacing");
    path.values[REDDO2D_PATH_SPACING_MODE] = 0.0;
    const double units = EMBED_CALL(r2d_skeleton_constraint_rule.scale, R2dSkeletonConstraintRuleCfg, .rule = spacing,
                                    .read_from = &path);
    path.values[REDDO2D_PATH_SPACING_MODE] = 2.0;
    const double shares = EMBED_CALL(r2d_skeleton_constraint_rule.scale, R2dSkeletonConstraintRuleCfg, .rule = spacing,
                                     .read_from = &path);
    cli_check((units == 1.0) && (shares == 100.0), "the spacing shows as a percent in the mode Percent");
}

static void links_checked(void)
{
    const R2dSkeletonConstraintRead follow = constraint_at(CHECK_TRANSFORM, 0, 0u);
    const R2dSkeletonConstraintRule *const mix = rule_found(&follow, "mixX");
    const unsigned int count = EMBED_CALL(r2d_skeleton_constraint_rule.ruled, R2dSkeletonConstraintRuleCfg,
                                          .read_from = &follow, .rules_out = s_rules);
    unsigned int at = 0u;
    while ((at < count) && (s_rules[at] != mix))
    {
        at += 1u;
    }
    double values[R2D_SKELETON_CONSTRAINT_ROWS] = {0.0};
    const unsigned int alone =
        EMBED_CALL(r2d_skeleton_constraint_rule.linked, R2dSkeletonConstraintRuleCfg, .rules_read = s_rules,
                   .rules = count, .read_from = &follow, .at = at, .value = 0.25, .values_out = values);
    cli_check((alone == (3u << at)) && (values[at] == 0.25) && (values[at + 1u] == 0.0),
              "a new mix of x takes the mix of y with it, at the value that y has");
    const unsigned int all =
        EMBED_CALL(r2d_skeleton_constraint_rule.linked, R2dSkeletonConstraintRuleCfg, .rules_read = s_rules,
                   .rules = count, .read_from = &follow, .at = at, .links = 1, .value = 0.25, .values_out = values);
    unsigned int weights = 0u;
    for (unsigned int row = 0u; row < count; row += 1u)
    {
        weights += (((all >> row) & 1u) != 0u) && (values[row] == 0.25);
    }
    cli_check(weights == 6u, "Link sliders gives the value to each of the six mixes");
    // the bone stands at 6, 2 and the target at 1, 5
    double offset = 0.0;
    const int moved = EMBED_CALL(r2d_skeleton_constraint_rule.offset, R2dSkeletonConstraintRuleCfg,
                                 .rule = rule_found(&follow, "x"), .read_from = &follow, .values_out = &offset);
    cli_check(moved && (arith_abs(offset - 5.0) < 0.001) &&
                  !EMBED_CALL(r2d_skeleton_constraint_rule.offset, R2dSkeletonConstraintRuleCfg, .rule = mix,
                              .read_from = &follow, .values_out = &offset),
              "Match gives the way from the target to the bone, and a mix has no offset");
}

// the number on show of `rule`, and the value of the text that the number `value` gives it
static double number_shown(const R2dSkeletonConstraintRule *rule, const R2dSkeletonConstraintRead *read)
{
    return EMBED_CALL(r2d_skeleton_constraint_rule.number, R2dSkeletonConstraintRuleCfg, .rule = rule,
                      .read_from = read);
}
static double value_typed(const R2dSkeletonConstraintRule *rule, const R2dSkeletonConstraintRead *read, double value)
{
    return EMBED_CALL(r2d_skeleton_constraint_rule.bounded, R2dSkeletonConstraintRuleCfg, .rule = rule,
                      .read_from = read, .value = value);
}

// The rows of a slider. The one with a bone goes from 0.5 to 1 second, which is 2 units of its property after 2
static void slider_checked(void)
{
    const R2dSkeletonConstraintRead free = constraint_at(CHECK_SLIDER, 0, 0u);
    const R2dSkeletonConstraintRule *const time = rule_found(&free, "time");
    cli_check(word_is(free.names[R2D_CONSTRAINT_TARGET], "sway") && (rule_found(&free, "from") == EMBED_NULL) &&
                  (free.target_line == s_skeleton.animations[0].line) && (time != EMBED_NULL),
              "a slider with no bone has its animation and its frame, and no range");
    cli_check((time != EMBED_NULL) && (arith_abs(number_shown(time, &free) - 3.0) < 0.001) &&
                  (arith_abs(value_typed(time, &free, 5.0) - 0.5) < 0.001),
              "the time of the text shows as a count of frames");
    if (time == EMBED_NULL)
    {
        return;
    }
    const R2dSkeletonConstraintRead lean = constraint_at(CHECK_REACHED, 0, 0u);
    const R2dSkeletonConstraintRule *const reach = rule_found(&lean, "scale");
    const R2dSkeletonConstraintRule *const from = rule_found(&lean, "from");
    const int ranged = (reach != EMBED_NULL) && (from != EMBED_NULL) && (rule_found(&lean, "time") == EMBED_NULL) &&
                       word_is(lean.names[R2D_CONSTRAINT_BONES], "hand");
    cli_check(ranged, "a slider with a bone has its bone and its range, and no frame");
    if (!ranged)
    {
        return;
    }
    cli_check((arith_abs(number_shown(reach, &lean) - 4.0) < 0.001) &&
                  (arith_abs(value_typed(reach, &lean, 3.0) - 0.5) < 0.001) && (value_typed(reach, &lean, 2.0) == 0.25),
              "the end of the range gives the seconds of a unit, and a range with no width keeps them");
    char word[R2D_CONSTRAINT_WORD_BYTES];
    (void)EMBED_CALL(r2d_skeleton_constraint_rule.worded, R2dSkeletonConstraintRuleCfg,
                     .rule = rule_found(&lean, "property"), .value = (double)REDDO2D_PROPERTY_SCALE_Y,
                     .text_out = word);
    cli_check(word_is(word, "scaleY"), "each row of the properties writes the word of any property");
    (void)EMBED_CALL(r2d_skeleton_constraint_rule.worded, R2dSkeletonConstraintRuleCfg, .rule = time,
                     .value = 4.0 / 30.0, .text_out = word);
    cli_check(word_is(word, "0.133333333"), "the seconds of a frame keep nine digits");
    (void)EMBED_CALL(r2d_skeleton_constraint_rule.worded, R2dSkeletonConstraintRuleCfg, .rule = reach,
                     .value = 1.0 / 360.0, .text_out = word);
    cli_check(word_is(word, "0.00277777778"), "the seconds of a unit keep nine digits");
    const unsigned int count = EMBED_CALL(r2d_skeleton_constraint_rule.ruled, R2dSkeletonConstraintRuleCfg,
                                          .read_from = &lean, .rules_out = s_rules);
    unsigned int at = 0u;
    unsigned int end = 0u;
    for (unsigned int row = 0u; row < count; row += 1u)
    {
        at = (s_rules[row] == from) ? row : at;
        end = (s_rules[row] == reach) ? row : end;
    }
    double values[R2D_SKELETON_CONSTRAINT_ROWS] = {0.0};
    const unsigned int puts =
        EMBED_CALL(r2d_skeleton_constraint_rule.linked, R2dSkeletonConstraintRuleCfg, .rules_read = s_rules,
                   .rules = count, .read_from = &lean, .at = at, .value = 3.0, .values_out = values);
    cli_check((((puts >> at) & 1u) != 0u) && (((puts >> end) & 1u) != 0u) && (values[at] == 3.0) &&
                  (arith_abs(values[end] - 0.5) < 0.001),
              "a new start of the range keeps its end");
}

int program_main(int word_count, char **words)
{
    (void)word_count;
    (void)words;
    (void)pool_made(1u << 26u);
    const int reads = skeleton_read();
    cli_check(reads, "the skeleton of the check reads");
    if (reads)
    {
        read_checked();
        states_checked();
        values_checked();
        links_checked();
        slider_checked();
        unsigned int count = 0u;
        const unsigned int mass =
            EMBED_CALL(r2d_skeleton_constraint_rule.first, R2dSkeletonConstraintRuleCfg,
                       .kind = REDDO2D_CONSTRAINT_PHYSICS, .timeline = REDDO2D_TIMELINE_MASS, .count_out = &count);
        cli_check((mass == REDDO2D_PHYSICS_MASS) && (count == 1u) &&
                      word_is(EMBED_CALL(r2d_skeleton_constraint_rule.global_word, R2dSkeletonConstraintRuleCfg,
                                         .at = REDDO2D_PHYSICS_MASS - REDDO2D_PHYSICS_INERTIA),
                              "massGlobal"),
                  "the timeline of the mass has one value, and its check Global has its key");
    }
    return cli_on_check();
}
