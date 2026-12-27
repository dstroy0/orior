// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// skeleton_constraint_rule.c: the rows of the properties of each kind of constraint, and the values of a constraint of
// the skeleton for them. A weight shows from 0 to 100, and the text of the skeleton holds it from 0 to 1
#include "skeleton_constraint_rule.h"

#include "../../../includes/base/arith/arith.h"
#include "../../../includes/reddo/reddo2d/dopesheet.h"
#include "../../../includes/reddo/reddo2d/statement.h"
#include "../../../includes/text/text.h"
#include "skeleton_physics.h"

#include "cellularum_laboro/cellularum_laboro.h"
#include "memoria_operor/memoria_operor.h"

// a weight of the text times this is the weight on show, and the greatest number of a field with no bound of its own
#define CONSTRAINT_WHOLE 100.0
#define CONSTRAINT_FAR 100000.0
#define CONSTRAINT_DEGREES (180.0 / 3.14159265358979323846)
// the buttons of the rows
#define CONSTRAINT_MATCH 0u
#define CONSTRAINT_NAMED(label_, value_, flags_)                                                                       \
    {(label_), R2D_SKELETON_CONSTRAINT_NAME, (value_), EMBED_NULL, 1.0, 0.0, 0.0, 0.0, 0.0, REDDO2D_NONE, (flags_)}
#define CONSTRAINT_CHECKED(label_, value_, word_, rest_, timeline_, flags_)                                            \
    {(label_), R2D_SKELETON_CONSTRAINT_CHECK, (value_), (word_), 1.0, 0.0, 1.0, 1.0, (rest_), (timeline_), (flags_)}
#define CONSTRAINT_WEIGHT(label_, value_, word_, least_, most_, rest_, timeline_, flags_)                              \
    {(label_),         R2D_SKELETON_CONSTRAINT_NUMBER,                                                                 \
     (value_),         (word_),                                                                                        \
     CONSTRAINT_WHOLE, (least_),                                                                                       \
     (most_),          1.0,                                                                                            \
     (rest_),          (timeline_),                                                                                    \
     (flags_)}
#define CONSTRAINT_NUMBER(label_, value_, word_, least_, most_, step_, rest_, timeline_, flags_)                       \
    {                                                                                                                  \
        (label_), R2D_SKELETON_CONSTRAINT_NUMBER,                                                                      \
        (value_), (word_),                                                                                             \
        1.0,      (least_),                                                                                            \
        (most_),  (step_),                                                                                             \
        (rest_),  (timeline_),                                                                                         \
        (flags_)}
#define CONSTRAINT_CHOICE(value_, word_, rest_)                                                                        \
    {"", R2D_SKELETON_CONSTRAINT_WORDS, (value_), (word_), 1.0, 0.0, 3.0, 1.0, (rest_), REDDO2D_NONE, 0u}
// The words of `scaleY`. An ik keeps the key where it is at its default, as a statement with `uniform` has another one
#define CONSTRAINT_SCALES(value_, flags_)                                                                              \
    {"Scale Y",    R2D_SKELETON_CONSTRAINT_WORDS,   (value_), "scaleY", 1.0, 0.0, 2.0, 1.0, 0.0,                       \
     REDDO2D_NONE, (flags_) | R2D_CONSTRAINT_SCALED}

// a line of the grid of a transform, for the property `value_`
#define CONSTRAINT_MAPPED(label_, value_)                                                                              \
    {(label_), R2D_SKELETON_CONSTRAINT_MAP, (value_), EMBED_NULL, 1.0, 0.0, 0.0, 1.0, 0.0, REDDO2D_NONE, 0u}

static const R2dSkeletonConstraintRule s_ik_rows[] = {
    CONSTRAINT_NAMED("Parent", R2D_CONSTRAINT_BONES, 0u),
    CONSTRAINT_NAMED("Child", R2D_CONSTRAINT_CHILD, 0u),
    CONSTRAINT_NAMED("Target", R2D_CONSTRAINT_TARGET, 0u),
    CONSTRAINT_CHECKED("Positive", REDDO2D_IK_BEND_POSITIVE, "bendPositive", 1.0, REDDO2D_TIMELINE_MIX,
                       R2D_CONSTRAINT_PAIR),
    CONSTRAINT_CHECKED("Compress", REDDO2D_IK_COMPRESS, "compress", 0.0, REDDO2D_TIMELINE_MIX, R2D_CONSTRAINT_ALONE),
    CONSTRAINT_CHECKED("Stretch", REDDO2D_IK_STRETCH, "stretch", 0.0, REDDO2D_TIMELINE_MIX, R2D_CONSTRAINT_BESIDE),
    CONSTRAINT_SCALES(REDDO2D_IK_SCALE_Y, R2D_CONSTRAINT_KEPT),
    CONSTRAINT_NUMBER("Softness", REDDO2D_IK_SOFTNESS, "softness", 0.0, CONSTRAINT_FAR, 1.0, 0.0, REDDO2D_TIMELINE_MIX,
                      R2D_CONSTRAINT_PAIR),
    CONSTRAINT_WEIGHT("Mix", REDDO2D_IK_MIX, "mix", 0.0, 100.0, 1.0, REDDO2D_TIMELINE_MIX, R2D_CONSTRAINT_BUTTON)};

static const R2dSkeletonConstraintRule s_transform_rows[] = {
    CONSTRAINT_NAMED("Bones", R2D_CONSTRAINT_BONES, 0u),
    CONSTRAINT_NAMED("Target", R2D_CONSTRAINT_TARGET, 0u),
    CONSTRAINT_MAPPED("Rotate", REDDO2D_PROPERTY_ROTATE),
    CONSTRAINT_MAPPED("Translate X", REDDO2D_PROPERTY_X),
    CONSTRAINT_MAPPED("Translate Y", REDDO2D_PROPERTY_Y),
    CONSTRAINT_MAPPED("Scale X", REDDO2D_PROPERTY_SCALE_X),
    CONSTRAINT_MAPPED("Scale Y", REDDO2D_PROPERTY_SCALE_Y),
    CONSTRAINT_MAPPED("Shear Y", REDDO2D_PROPERTY_SHEAR_Y),
    CONSTRAINT_CHECKED("Local Source", REDDO2D_TRANSFORM_LOCAL, "local", 0.0, REDDO2D_NONE, R2D_CONSTRAINT_LEADS),
    CONSTRAINT_CHECKED("Local Target", REDDO2D_TRANSFORM_LOCAL_TARGET, "localTarget", 0.0, REDDO2D_NONE,
                       R2D_CONSTRAINT_BESIDE | R2D_CONSTRAINT_KEPT),
    CONSTRAINT_CHECKED("Additive", REDDO2D_TRANSFORM_RELATIVE, "relative", 0.0, REDDO2D_NONE, R2D_CONSTRAINT_BESIDE),
    CONSTRAINT_CHECKED("Clamp", REDDO2D_TRANSFORM_CLAMP, "clamp", 0.0, REDDO2D_NONE, R2D_CONSTRAINT_BESIDE),
    CONSTRAINT_NUMBER("Rotate Offset", REDDO2D_TRANSFORM_ROTATION, "rotation", -CONSTRAINT_FAR, CONSTRAINT_FAR, 1.0,
                      0.0, REDDO2D_NONE, 0u),
    CONSTRAINT_NUMBER("Translate X Offset", REDDO2D_TRANSFORM_X, "x", -CONSTRAINT_FAR, CONSTRAINT_FAR, 1.0, 0.0,
                      REDDO2D_NONE, 0u),
    CONSTRAINT_NUMBER("Y", REDDO2D_TRANSFORM_Y, "y", -CONSTRAINT_FAR, CONSTRAINT_FAR, 1.0, 0.0, REDDO2D_NONE,
                      R2D_CONSTRAINT_BESIDE),
    CONSTRAINT_NUMBER("Scale X Offset", REDDO2D_TRANSFORM_SCALE_X, "scaleX", -CONSTRAINT_FAR, CONSTRAINT_FAR, 0.1, 0.0,
                      REDDO2D_NONE, 0u),
    CONSTRAINT_NUMBER("Y", REDDO2D_TRANSFORM_SCALE_Y, "scaleY", -CONSTRAINT_FAR, CONSTRAINT_FAR, 0.1, 0.0, REDDO2D_NONE,
                      R2D_CONSTRAINT_BESIDE),
    CONSTRAINT_NUMBER("Shear Y Offset", REDDO2D_TRANSFORM_SHEAR_Y, "shearY", -CONSTRAINT_FAR, CONSTRAINT_FAR, 1.0, 0.0,
                      REDDO2D_NONE, 0u),
    {"Match", R2D_SKELETON_CONSTRAINT_ACT, CONSTRAINT_MATCH, EMBED_NULL, 1.0, 0.0, 0.0, 0.0, 0.0, REDDO2D_NONE,
     R2D_CONSTRAINT_BESIDE},
    CONSTRAINT_WEIGHT("Rotate Mix", REDDO2D_TRANSFORM_MIX_ROTATE, "mixRotate", -1000.0, 1000.0, 1.0,
                      REDDO2D_TIMELINE_MIX, R2D_CONSTRAINT_BUTTON | R2D_CONSTRAINT_LINKED),
    CONSTRAINT_WEIGHT("Translate X Mix", REDDO2D_TRANSFORM_MIX_X, "mixX", -1000.0, 1000.0, 1.0, REDDO2D_TIMELINE_MIX,
                      R2D_CONSTRAINT_LINKED | R2D_CONSTRAINT_LEADS),
    CONSTRAINT_WEIGHT("Y", REDDO2D_TRANSFORM_MIX_Y, "mixY", -1000.0, 1000.0, 1.0, REDDO2D_TIMELINE_MIX,
                      R2D_CONSTRAINT_LINKED | R2D_CONSTRAINT_KEPT | R2D_CONSTRAINT_BESIDE),
    CONSTRAINT_WEIGHT("Scale X Mix", REDDO2D_TRANSFORM_MIX_SCALE_X, "mixScaleX", -1000.0, 1000.0, 1.0,
                      REDDO2D_TIMELINE_MIX, R2D_CONSTRAINT_LINKED | R2D_CONSTRAINT_LEADS),
    CONSTRAINT_WEIGHT("Y", REDDO2D_TRANSFORM_MIX_SCALE_Y, "mixScaleY", -1000.0, 1000.0, 1.0, REDDO2D_TIMELINE_MIX,
                      R2D_CONSTRAINT_LINKED | R2D_CONSTRAINT_KEPT | R2D_CONSTRAINT_BESIDE),
    CONSTRAINT_WEIGHT("Shear Y Mix", REDDO2D_TRANSFORM_MIX_SHEAR_Y, "mixShearY", -1000.0, 1000.0, 1.0,
                      REDDO2D_TIMELINE_MIX, R2D_CONSTRAINT_LINKED),
    {"Link sliders", R2D_SKELETON_CONSTRAINT_LINK, 0u, EMBED_NULL, 1.0, 0.0, 1.0, 1.0, 0.0, REDDO2D_TIMELINE_MIX, 0u}};

static const R2dSkeletonConstraintRule s_path_rows[] = {
    CONSTRAINT_NAMED("Bones", R2D_CONSTRAINT_BONES, 0u),
    CONSTRAINT_NAMED("Target", R2D_CONSTRAINT_TARGET, 0u),
    CONSTRAINT_NUMBER("Spacing", REDDO2D_PATH_SPACING, "spacing", -CONSTRAINT_FAR, CONSTRAINT_FAR, 1.0, 0.0,
                      REDDO2D_TIMELINE_SPACING, R2D_CONSTRAINT_BUTTON | R2D_CONSTRAINT_MODAL),
    CONSTRAINT_CHOICE(REDDO2D_PATH_SPACING_MODE, "spacingMode", 0.0),
    CONSTRAINT_NUMBER("Position", REDDO2D_PATH_POSITION, "position", -CONSTRAINT_FAR, CONSTRAINT_FAR, 1.0, 0.0,
                      REDDO2D_TIMELINE_POSITION, R2D_CONSTRAINT_BUTTON | R2D_CONSTRAINT_MODAL),
    CONSTRAINT_CHOICE(REDDO2D_PATH_POSITION_MODE, "positionMode", 1.0),
    CONSTRAINT_NUMBER("Rotate Offset", REDDO2D_PATH_ROTATION, "rotation", -CONSTRAINT_FAR, CONSTRAINT_FAR, 1.0, 0.0,
                      REDDO2D_NONE, 0u),
    CONSTRAINT_WEIGHT("Rotate Mix", REDDO2D_PATH_MIX_ROTATE, "mixRotate", 0.0, 100.0, 1.0, REDDO2D_TIMELINE_MIX,
                      R2D_CONSTRAINT_BUTTON | R2D_CONSTRAINT_LINKED),
    CONSTRAINT_CHOICE(REDDO2D_PATH_ROTATE_MODE, "rotateMode", 0.0),
    CONSTRAINT_WEIGHT("Translate X Mix", REDDO2D_PATH_MIX_X, "mixX", 0.0, 100.0, 1.0, REDDO2D_TIMELINE_MIX,
                      R2D_CONSTRAINT_LINKED | R2D_CONSTRAINT_LEADS),
    CONSTRAINT_WEIGHT("Y", REDDO2D_PATH_MIX_Y, "mixY", 0.0, 100.0, 1.0, REDDO2D_TIMELINE_MIX,
                      R2D_CONSTRAINT_LINKED | R2D_CONSTRAINT_KEPT | R2D_CONSTRAINT_BESIDE),
    {"Link sliders", R2D_SKELETON_CONSTRAINT_LINK, 0u, EMBED_NULL, 1.0, 0.0, 1.0, 1.0, 0.0, REDDO2D_TIMELINE_MIX, 0u}};

// the flags of a value of a physics constraint with a timeline of its own
#define CONSTRAINT_SPRUNG (R2D_CONSTRAINT_BUTTON | R2D_CONSTRAINT_GLOBAL)
static const R2dSkeletonConstraintRule s_physics_rows[] = {
    CONSTRAINT_NAMED("Bone", R2D_CONSTRAINT_BONES, 0u),
    CONSTRAINT_WEIGHT("Translate X", REDDO2D_PHYSICS_X, "x", 0.0, 100.0, 0.0, REDDO2D_NONE, 0u),
    CONSTRAINT_WEIGHT("Y", REDDO2D_PHYSICS_Y, "y", 0.0, 100.0, 0.0, REDDO2D_NONE, R2D_CONSTRAINT_BESIDE),
    CONSTRAINT_WEIGHT("Rotation", REDDO2D_PHYSICS_ROTATE, "rotate", 0.0, 100.0, 0.0, REDDO2D_NONE, 0u),
    CONSTRAINT_WEIGHT("Shear X", REDDO2D_PHYSICS_SHEAR_X, "shearX", 0.0, 100.0, 0.0, REDDO2D_NONE, 0u),
    CONSTRAINT_WEIGHT("Scale X", REDDO2D_PHYSICS_SCALE_X, "scaleX", 0.0, 100.0, 0.0, REDDO2D_NONE, 0u),
    CONSTRAINT_SCALES(REDDO2D_PHYSICS_SCALE_Y, 0u),
    CONSTRAINT_NUMBER("Limit", REDDO2D_PHYSICS_LIMIT, "limit", 0.0, CONSTRAINT_FAR, 10.0, 5000.0, REDDO2D_NONE, 0u),
    CONSTRAINT_NUMBER("FPS", REDDO2D_PHYSICS_FPS, "fps", 1.0, 240.0, 1.0, 60.0, REDDO2D_NONE, R2D_CONSTRAINT_BESIDE),
    CONSTRAINT_WEIGHT("Inertia", REDDO2D_PHYSICS_INERTIA, "inertia", 0.0, 100.0, 1.0, REDDO2D_TIMELINE_INERTIA,
                      CONSTRAINT_SPRUNG),
    CONSTRAINT_NUMBER("Strength", REDDO2D_PHYSICS_STRENGTH, "strength", 0.0, CONSTRAINT_FAR, 1.0, 100.0,
                      REDDO2D_TIMELINE_STRENGTH, CONSTRAINT_SPRUNG),
    CONSTRAINT_WEIGHT("Damping", REDDO2D_PHYSICS_DAMPING, "damping", 0.0, 100.0, 1.0, REDDO2D_TIMELINE_DAMPING,
                      CONSTRAINT_SPRUNG),
    CONSTRAINT_NUMBER("Mass", REDDO2D_PHYSICS_MASS, "mass", 0.01, CONSTRAINT_FAR, 0.1, 1.0, REDDO2D_TIMELINE_MASS,
                      CONSTRAINT_SPRUNG),
    CONSTRAINT_NUMBER("Wind", REDDO2D_PHYSICS_WIND, "wind", -CONSTRAINT_FAR, CONSTRAINT_FAR, 1.0, 0.0,
                      REDDO2D_TIMELINE_WIND, CONSTRAINT_SPRUNG),
    CONSTRAINT_NUMBER("Gravity", REDDO2D_PHYSICS_GRAVITY, "gravity", -CONSTRAINT_FAR, CONSTRAINT_FAR, 1.0, 0.0,
                      REDDO2D_TIMELINE_GRAVITY, CONSTRAINT_SPRUNG),
    CONSTRAINT_WEIGHT("Mix", REDDO2D_PHYSICS_MIX, "mix", 0.0, 100.0, 1.0, REDDO2D_TIMELINE_MIX, CONSTRAINT_SPRUNG),
    {"Reset", R2D_SKELETON_CONSTRAINT_KEY, R2D_CONSTRAINT_RESET_ONE, EMBED_NULL, 1.0, 0.0, 0.0, 0.0, 0.0,
     REDDO2D_TIMELINE_RESET, R2D_CONSTRAINT_BUTTON},
    {"Reset All", R2D_SKELETON_CONSTRAINT_KEY, R2D_CONSTRAINT_RESET_ALL, EMBED_NULL, 1.0, 0.0, 0.0, 0.0, 0.0,
     REDDO2D_TIMELINE_RESET, R2D_CONSTRAINT_BUTTON},
    {"Simulate", R2D_SKELETON_CONSTRAINT_SWITCH, R2D_SKELETON_PHYSICS_SIMULATE, EMBED_NULL, 1.0, 0.0, 1.0, 1.0, 0.0,
     REDDO2D_NONE, 0u},
    {"Deterministic", R2D_SKELETON_CONSTRAINT_SWITCH, R2D_SKELETON_PHYSICS_DETERMINISTIC, EMBED_NULL, 1.0, 0.0, 1.0,
     1.0, 0.0, REDDO2D_NONE, R2D_CONSTRAINT_BESIDE}};

// A slider with no bone shows its frame. One with a bone shows the property of the bone, and the range of the property
// that gives the range of the frames
static const R2dSkeletonConstraintRule s_slider_rows[] = {
    CONSTRAINT_NAMED("Animation", R2D_CONSTRAINT_TARGET, 0u),
    CONSTRAINT_CHECKED("Loop", REDDO2D_SLIDER_LOOP, "loop", 0.0, REDDO2D_NONE, 0u),
    CONSTRAINT_CHECKED("Additive", REDDO2D_SLIDER_ADDITIVE, "additive", 0.0, REDDO2D_NONE, R2D_CONSTRAINT_BESIDE),
    {"Frame", R2D_SKELETON_CONSTRAINT_NUMBER, REDDO2D_SLIDER_TIME, "time", 1.0, -CONSTRAINT_FAR, CONSTRAINT_FAR, 1.0,
     0.0, REDDO2D_TIMELINE_TIME, R2D_CONSTRAINT_BUTTON | R2D_CONSTRAINT_FREED | R2D_CONSTRAINT_FRAMED},
    CONSTRAINT_NAMED("Bone", R2D_CONSTRAINT_BONES, 0u),
    CONSTRAINT_CHECKED("Local", REDDO2D_SLIDER_LOCAL, "local", 0.0, REDDO2D_NONE, R2D_CONSTRAINT_BONED),
    {"", R2D_SKELETON_CONSTRAINT_WORDS, REDDO2D_SLIDER_PROPERTY, "property", 1.0, 0.0, 5.0, 1.0, 0.0, REDDO2D_NONE,
     R2D_CONSTRAINT_BONED | R2D_CONSTRAINT_PROPERTY},
    {"", R2D_SKELETON_CONSTRAINT_WORDS, REDDO2D_SLIDER_PROPERTY, "property", 1.0, 0.0, 5.0, 1.0, 0.0, REDDO2D_NONE,
     R2D_CONSTRAINT_BONED | R2D_CONSTRAINT_PROPERTY | R2D_CONSTRAINT_LATER},
    CONSTRAINT_NUMBER("From", REDDO2D_SLIDER_FROM, "from", -CONSTRAINT_FAR, CONSTRAINT_FAR, 1.0, 0.0, REDDO2D_NONE,
                      R2D_CONSTRAINT_BONED | R2D_CONSTRAINT_RANGED),
    CONSTRAINT_NUMBER("", REDDO2D_SLIDER_SCALE, "scale", -CONSTRAINT_FAR, CONSTRAINT_FAR, 1.0, 1.0, REDDO2D_NONE,
                      R2D_CONSTRAINT_BONED | R2D_CONSTRAINT_REACH | R2D_CONSTRAINT_BESIDE),
    CONSTRAINT_NUMBER("To", REDDO2D_SLIDER_TO, "to", -CONSTRAINT_FAR, CONSTRAINT_FAR, 1.0, 0.0, REDDO2D_NONE,
                      R2D_CONSTRAINT_BONED | R2D_CONSTRAINT_RANGED | R2D_CONSTRAINT_FRAMED),
    CONSTRAINT_NUMBER("", REDDO2D_SLIDER_MAX, "max", -CONSTRAINT_FAR, CONSTRAINT_FAR, 1.0, 0.0, REDDO2D_NONE,
                      R2D_CONSTRAINT_BONED | R2D_CONSTRAINT_RANGED | R2D_CONSTRAINT_FRAMED | R2D_CONSTRAINT_BESIDE),
    CONSTRAINT_WEIGHT("Mix", REDDO2D_SLIDER_MIX, "mix", 0.0, 100.0, 1.0, REDDO2D_TIMELINE_MIX, R2D_CONSTRAINT_BUTTON)};

#define CONSTRAINT_COUNT(rows_) ((unsigned int)(EMBED_SIZEOF(rows_) / EMBED_SIZEOF((rows_)[0])))
_Static_assert((CONSTRAINT_COUNT(s_transform_rows) <= R2D_SKELETON_CONSTRAINT_ROWS) &&
                   (CONSTRAINT_COUNT(s_physics_rows) <= R2D_SKELETON_CONSTRAINT_ROWS),
               "skeleton_constraint_rule.c: the rows of each kind fit the record on show");

// the rows of each kind of constraint, and their count, in the order of REDDO2D_CONSTRAINT_*
static const R2dSkeletonConstraintRule *const s_constraint_rows[REDDO2D_CONSTRAINT_KINDS] = {
    s_ik_rows, s_transform_rows, s_path_rows, s_physics_rows, s_slider_rows};
static const unsigned int s_constraint_counts[REDDO2D_CONSTRAINT_KINDS] = {
    CONSTRAINT_COUNT(s_ik_rows), CONSTRAINT_COUNT(s_transform_rows), CONSTRAINT_COUNT(s_path_rows),
    CONSTRAINT_COUNT(s_physics_rows), CONSTRAINT_COUNT(s_slider_rows)};
// the first value of the mix of each kind, and the count of its values
static const unsigned int s_mix_first[REDDO2D_CONSTRAINT_KINDS] = {
    REDDO2D_IK_MIX, REDDO2D_TRANSFORM_MIX_ROTATE, REDDO2D_PATH_MIX_ROTATE, REDDO2D_PHYSICS_MIX, REDDO2D_SLIDER_MIX};
static const unsigned int s_mix_count[REDDO2D_CONSTRAINT_KINDS] = {5u, 6u, 3u, 1u, 1u};
// the keys of the checks Global of a physics constraint, from its inertia on
static const char *const s_global_words[7] = {"inertiaGlobal", "strengthGlobal", "dampingGlobal", "massGlobal",
                                              "windGlobal",    "gravityGlobal",  "mixGlobal"};

// The words of a choice by the place of its value: those of the show, then those of the text, each EMBED_NULL past the
// last
static const char *const s_spacing_names[R2D_SKELETON_CONSTRAINT_CHOICES] = {"Length", "Fixed", "Percent",
                                                                             "Proportional"};
static const char *const s_position_names[R2D_SKELETON_CONSTRAINT_CHOICES] = {"Fixed", "Percent", EMBED_NULL,
                                                                              EMBED_NULL};
static const char *const s_rotate_names[R2D_SKELETON_CONSTRAINT_CHOICES] = {"Tangent", "Chain", "Chain Scale",
                                                                            EMBED_NULL};
static const char *const s_spacing_words[R2D_SKELETON_CONSTRAINT_CHOICES] = {"length", "fixed", "percent",
                                                                             "proportional"};
static const char *const s_position_words[R2D_SKELETON_CONSTRAINT_CHOICES] = {"fixed", "percent", EMBED_NULL,
                                                                              EMBED_NULL};
static const char *const s_rotate_words[R2D_SKELETON_CONSTRAINT_CHOICES] = {"tangent", "chain", "chainScale",
                                                                            EMBED_NULL};
static const char *const s_scale_names[R2D_SKELETON_CONSTRAINT_CHOICES] = {"None", "Uniform", "Volume", EMBED_NULL};
static const char *const s_scale_words[R2D_SKELETON_CONSTRAINT_CHOICES] = {"none", "uniform", "volume", EMBED_NULL};
// the properties of the bone of a slider in two rows, by the places of REDDO2D_PROPERTY_*
static const char *const s_property_names[2][R2D_SKELETON_CONSTRAINT_CHOICES] = {
    {"Rotate", "Translate X", "Translate Y", EMBED_NULL}, {"Scale X", "Scale Y", "Shear Y", EMBED_NULL}};
static const char *const s_property_words[2][R2D_SKELETON_CONSTRAINT_CHOICES] = {
    {"rotate", "x", "y", EMBED_NULL}, {"scaleX", "scaleY", "shearY", EMBED_NULL}};
_Static_assert((REDDO2D_PROPERTY_ROTATE == 0u) && (REDDO2D_PROPERTY_SCALE_X == R2D_CONSTRAINT_PROPERTY_WORDS) &&
                   (REDDO2D_PROPERTY_SHEAR_Y == 5u),
               "skeleton_constraint_rule.c: the words of a property stand in the order of their codes");

unsigned int r2d_skeleton_constraint_rule_first(const R2dSkeletonConstraintRuleCfg *args)
{
    const unsigned int sprung = REDDO2D_PHYSICS_INERTIA + (args->timeline - REDDO2D_TIMELINE_INERTIA);
    const unsigned int placed =
        (args->timeline == REDDO2D_TIMELINE_POSITION) ? REDDO2D_PATH_POSITION : REDDO2D_PATH_SPACING;
    const unsigned int other = (args->timeline < REDDO2D_TIMELINE_INERTIA) ? placed : sprung;
    const unsigned int alone = (args->timeline == REDDO2D_TIMELINE_TIME) ? REDDO2D_SLIDER_TIME : other;
    const int mixed = args->timeline == REDDO2D_TIMELINE_MIX;
    // a reset has no value
    *args->count_out = mixed ? s_mix_count[args->kind] : (unsigned int)(args->timeline != REDDO2D_TIMELINE_RESET);
    return mixed ? s_mix_first[args->kind] : alone;
}

// The offsets of a transform constraint that match its first bone, into `match`: the turn, x, y, the two scales and the
// shear. With `local` 1 they come from the applied values, and else from the matrices
static void constraint_matched(const Reddo2dPoseBone *bone, const Reddo2dPoseBone *target, int local, double *match)
{
    if (local)
    {
        match[0] = (double)(bone->applied.rotation - target->applied.rotation);
        match[1] = (double)(bone->applied.x - target->applied.x);
        match[2] = (double)(bone->applied.y - target->applied.y);
        match[3] = (double)(bone->applied.scale_x - target->applied.scale_x);
        match[4] = (double)(bone->applied.scale_y - target->applied.scale_y);
        match[5] = (double)(bone->applied.shear_y - target->applied.shear_y);
        return;
    }
    const double a = (double)target->a;
    const double b = (double)target->b;
    const double c = (double)target->c;
    const double d = (double)target->d;
    const double whole = (a * d) - (b * c);
    const double turn = arith_atan2((double)bone->c, (double)bone->a);
    const double target_turn = arith_atan2(c, a);
    const double lean = arith_atan2((double)bone->d, (double)bone->b) - turn;
    const double target_lean = arith_atan2(d, b) - target_turn;
    // a target with a mirror turns the other way
    const double degrees = (whole > 0.0) ? CONSTRAINT_DEGREES : -CONSTRAINT_DEGREES;
    const double across = (double)(bone->world_x - target->world_x);
    const double down = (double)(bone->world_y - target->world_y);
    match[0] = (turn - target_turn) * degrees;
    // the place of the bone in the axes of the target, 0 for a target with no area
    match[1] = (whole != 0.0) ? (((d * across) - (b * down)) / whole) : 0.0;
    match[2] = (whole != 0.0) ? (((a * down) - (c * across)) / whole) : 0.0;
    match[3] = arith_hypot((double)bone->a, (double)bone->c) - arith_hypot(a, c);
    match[4] = arith_hypot((double)bone->b, (double)bone->d) - arith_hypot(b, d);
    match[5] = (lean - target_lean) * degrees;
}

// the names of the bones of `constraint` into the read, with a blank between two of them, and their lines
static void constraint_named(const Reddo2dSkeleton *skeleton, const Reddo2dConstraint *constraint,
                             R2dSkeletonConstraintRead *read)
{
    VerbaLinea all = mmgr_line_over(read->names[R2D_CONSTRAINT_BONES], REDDO2D_CHAIN_BYTES);
    const int ik = constraint->kind == REDDO2D_CONSTRAINT_IK;
    for (unsigned int at = 0u; (at < constraint->links) && (at < REDDO2D_BONES); at += 1u)
    {
        const unsigned int bone = REDDO2D_SKELETON_INDEX(skeleton->links[constraint->first_link + at]);
        const char *const name = skeleton->bones[bone].name;
        // the tree shows the last segment of a chain, and a row of the Inspector does too
        const char *const dot =
            EMBED_CALL(cellul.chr_last, CatenaFinitaCfg, .src = name, .cap = REDDO2D_CHAIN_BYTES, .byte = '.');
        const char *const last = (dot != EMBED_NULL) ? (dot + 1) : name;
        read->bone_lines[at] = skeleton->bones[bone].line;
        if (ik && (at == 1u))
        {
            EMBED_CALL(cellul.copy, CatenaFinitaCfg, .dst = read->names[R2D_CONSTRAINT_CHILD], .src = last,
                       .cap = REDDO2D_CHAIN_BYTES);
            continue;
        }
        mmgr_line_put(&all, (at != 0u) ? " " : "");
        mmgr_line_put(&all, last);
    }
    (void)mmgr_line_finish(&all);
    const char *const target = constraint->target_name;
    const char *const dot =
        EMBED_CALL(cellul.chr_last, CatenaFinitaCfg, .src = target, .cap = REDDO2D_CHAIN_BYTES, .byte = '.');
    // the name of an animation is no chain, and shows whole
    const int whole = (dot == EMBED_NULL) || (constraint->kind == REDDO2D_CONSTRAINT_SLIDER);
    EMBED_CALL(cellul.copy, CatenaFinitaCfg, .dst = read->names[R2D_CONSTRAINT_TARGET],
               .src = whole ? target : (dot + 1), .cap = REDDO2D_CHAIN_BYTES);
}

// The first key of the animation of `args` and the count of its keys into `keys_out`, both 0 for no animation
static unsigned int animation_keys(const R2dSkeletonConstraintRuleCfg *args, unsigned int *keys_out)
{
    const Reddo2dSkeleton *const skeleton = args->skeleton_read;
    const int own = args->animates && (args->animation < skeleton->count.animations);
    *keys_out = own ? skeleton->animations[args->animation].keys : 0u;
    return own ? skeleton->animations[args->animation].first_key : 0u;
}

// The keys at the place of `args` into `read`: the timelines of its constraint with a key there, and the constraints
// with a reset key there. The physics constraints of the skeleton go into it too
static void constraint_keys_read(const R2dSkeletonConstraintRuleCfg *args, R2dSkeletonConstraintRead *read)
{
    const Reddo2dSkeleton *const skeleton = args->skeleton_read;
    for (unsigned int at = 0u; at < skeleton->count.constraints; at += 1u)
    {
        const unsigned long long sprung = skeleton->constraints[at].kind == REDDO2D_CONSTRAINT_PHYSICS;
        read->physics |= sprung << (at % 64u);
    }
    unsigned int keys = 0u;
    const unsigned int first = animation_keys(args, &keys);
    for (unsigned int at = first; at < (first + keys); at += 1u)
    {
        const Reddo2dKey *const key = &skeleton->keys[at];
        const unsigned int place =
            EMBED_CALL(reddo2d_dopesheet_rate.placed, Reddo2dDopesheetCfg, .seconds = key->time, .fps = skeleton->fps);
        const unsigned int target =
            EMBED_CALL(reddo2d_skeleton.keyed_place, Reddo2dSkeletonCfg, .skeleton_read = skeleton,
                       .constraint = args->constraint, .timeline = key->timeline);
        const int every = key->target == REDDO2D_SKELETON_GLOBAL(REDDO2D_TIMELINE_RESET);
        const int own = (place == args->place) && (key->target == target);
        const unsigned long long resets = (place == args->place) && (key->timeline == REDDO2D_TIMELINE_RESET);
        read->keyed |= own ? R2D_CONSTRAINT_BIT(key->timeline) : 0u;
        read->reset |=
            every ? ((resets != 0ULL) ? read->physics : 0ULL) : (resets << (REDDO2D_SKELETON_INDEX(key->target) % 64u));
    }
}

R2dSkeletonConstraintRead r2d_skeleton_constraint_rule_read(const R2dSkeletonConstraintRuleCfg *args)
{
    const Reddo2dSkeleton *const skeleton = args->skeleton_read;
    const Reddo2dPose *const pose = args->pose_read;
    const Reddo2dConstraint *const constraint = &skeleton->constraints[args->constraint];
    R2dSkeletonConstraintRead read = {.constraint = args->constraint,
                                      .found = 1,
                                      .kind = constraint->kind,
                                      .line = constraint->line,
                                      .links = constraint->links,
                                      .fps = skeleton->fps};
    for (unsigned int value = 0u; value < REDDO2D_CONSTRAINT_VALUES; value += 1u)
    {
        read.values[value] =
            args->animates ? (double)pose->constraint[args->constraint][value] : constraint->value[value];
    }
    constraint_keys_read(args, &read);
    constraint_named(skeleton, constraint, &read);
    const unsigned int target = REDDO2D_SKELETON_INDEX(constraint->target);
    if (constraint->kind == REDDO2D_CONSTRAINT_PATH)
    {
        read.target_line = skeleton->slots[target].line;
    }
    else if (constraint->kind == REDDO2D_CONSTRAINT_SLIDER)
    {
        read.target_line = skeleton->animations[target].line;
    }
    else if (constraint->kind != REDDO2D_CONSTRAINT_PHYSICS)
    {
        read.target_line = skeleton->bones[target].line;
    }
    if ((constraint->kind == REDDO2D_CONSTRAINT_TRANSFORM) && (constraint->links != 0u))
    {
        const unsigned int bone = REDDO2D_SKELETON_INDEX(skeleton->links[constraint->first_link]);
        constraint_matched(&pose->bones[bone], &pose->bones[target], constraint->value[REDDO2D_TRANSFORM_LOCAL] != 0.0,
                           read.match);
    }
    if (constraint->kind == REDDO2D_CONSTRAINT_TRANSFORM)
    {
        read.grid =
            EMBED_CALL(r2d_skeleton_transform_grid.read, R2dSkeletonTransformGridCfg, .constraint_read = constraint);
    }
    return read;
}

unsigned int r2d_skeleton_constraint_rule_ruled(const R2dSkeletonConstraintRuleCfg *args)
{
    const R2dSkeletonConstraintRead *const read = args->read_from;
    const int pair = read->links == 2u;
    unsigned int count = 0u;
    for (unsigned int at = 0u; at < s_constraint_counts[read->kind]; at += 1u)
    {
        const R2dSkeletonConstraintRule *const rule = &s_constraint_rows[read->kind][at];
        const int hidden = (((rule->flags & R2D_CONSTRAINT_PAIR) != 0u) && !pair) ||
                           (((rule->flags & R2D_CONSTRAINT_ALONE) != 0u) && pair) ||
                           (((rule->flags & R2D_CONSTRAINT_FREED) != 0u) && (read->links != 0u)) ||
                           (((rule->flags & R2D_CONSTRAINT_BONED) != 0u) && (read->links == 0u));
        args->rules_out[count] = rule;
        count += hidden ? 0u : 1u;
    }
    return count;
}

double r2d_skeleton_constraint_rule_scale(const R2dSkeletonConstraintRuleCfg *args)
{
    const R2dSkeletonConstraintRule *const rule = args->rule;
    const double *const values = args->read_from->values;
    const int spaced = (rule->value == REDDO2D_PATH_SPACING) && (values[REDDO2D_PATH_SPACING_MODE] >= 2.0);
    const int placed = (rule->value == REDDO2D_PATH_POSITION) && (values[REDDO2D_PATH_POSITION_MODE] == 1.0);
    const int shared = ((rule->flags & R2D_CONSTRAINT_MODAL) != 0u) && (spaced || placed);
    const double frames = ((rule->flags & R2D_CONSTRAINT_FRAMED) != 0u) ? args->read_from->fps : rule->scale;
    return shared ? CONSTRAINT_WHOLE : frames;
}

// the value of the property that gives the last frame of the range of the slider with the values `values`
static double slider_reach(const double *values)
{
    const double scale = values[REDDO2D_SLIDER_SCALE];
    const double seconds = values[REDDO2D_SLIDER_MAX] - values[REDDO2D_SLIDER_TO];
    return values[REDDO2D_SLIDER_FROM] + ((scale != 0.0) ? (seconds / scale) : 0.0);
}

// The seconds of each unit of the property of the slider with the values `values`, where the value `reach` gives its
// last frame. A range with no width keeps the seconds of `values`
static double slider_scaled(const double *values, double reach)
{
    const double wide = reach - values[REDDO2D_SLIDER_FROM];
    const double seconds = values[REDDO2D_SLIDER_MAX] - values[REDDO2D_SLIDER_TO];
    return ((wide != 0.0) && (seconds != 0.0)) ? (seconds / wide) : values[REDDO2D_SLIDER_SCALE];
}

double r2d_skeleton_constraint_rule_number(const R2dSkeletonConstraintRuleCfg *args)
{
    const double *const values = args->read_from->values;
    return ((args->rule->flags & R2D_CONSTRAINT_REACH) != 0u)
               ? slider_reach(values)
               : (values[args->rule->value] * r2d_skeleton_constraint_rule_scale(args));
}

double r2d_skeleton_constraint_rule_bounded(const R2dSkeletonConstraintRuleCfg *args)
{
    const R2dSkeletonConstraintRule *const rule = args->rule;
    const double over = (args->value < rule->least) ? rule->least : args->value;
    const double bounded = (over > rule->most) ? rule->most : over;
    return ((rule->flags & R2D_CONSTRAINT_REACH) != 0u) ? slider_scaled(args->read_from->values, bounded)
                                                        : (bounded / r2d_skeleton_constraint_rule_scale(args));
}

int r2d_skeleton_constraint_rule_locked(const R2dSkeletonConstraintRuleCfg *args)
{
    const R2dSkeletonConstraintRule *const rule = args->rule;
    const int timed = (rule->timeline != REDDO2D_NONE) && args->animates;
    const int shows = (rule->type == R2D_SKELETON_CONSTRAINT_NAME) || (rule->type == R2D_SKELETON_CONSTRAINT_LINK) ||
                      (rule->type == R2D_SKELETON_CONSTRAINT_SWITCH);
    return !shows && (args->setup ? (rule->type == R2D_SKELETON_CONSTRAINT_KEY) : !timed);
}

unsigned int r2d_skeleton_constraint_rule_state(const R2dSkeletonConstraintRuleCfg *args)
{
    const R2dSkeletonConstraintRule *const rule = args->rule;
    const R2dSkeletonConstraintRead *const read = args->read_from;
    if (((rule->flags & R2D_CONSTRAINT_BUTTON) == 0u) || !args->animates)
    {
        return R2D_SKELETON_EDITOR_KEY_OFF;
    }
    if ((rule->timeline == REDDO2D_TIMELINE_RESET) && (rule->value == R2D_CONSTRAINT_RESET_ALL))
    {
        return ((read->physics & ~read->reset) == 0ULL) ? R2D_SKELETON_EDITOR_KEY_KEYED : R2D_SKELETON_EDITOR_KEY_NONE;
    }
    const unsigned int bit = R2D_CONSTRAINT_BIT(rule->timeline);
    const unsigned int held =
        ((read->keyed & bit) != 0u) ? R2D_SKELETON_EDITOR_KEY_KEYED : R2D_SKELETON_EDITOR_KEY_NONE;
    return ((args->changed & bit) != 0u) ? R2D_SKELETON_EDITOR_KEY_CHANGED : held;
}

const char *const *r2d_skeleton_constraint_rule_words(const R2dSkeletonConstraintRuleCfg *args)
{
    if ((args->rule->flags & R2D_CONSTRAINT_PROPERTY) != 0u)
    {
        const unsigned int row = ((args->rule->flags & R2D_CONSTRAINT_LATER) != 0u) ? 1u : 0u;
        return args->text ? s_property_words[row] : s_property_names[row];
    }
    if ((args->rule->flags & R2D_CONSTRAINT_SCALED) != 0u)
    {
        return args->text ? s_scale_words : s_scale_names;
    }
    if (args->rule->value == REDDO2D_PATH_SPACING_MODE)
    {
        return args->text ? s_spacing_words : s_spacing_names;
    }
    if (args->rule->value == REDDO2D_PATH_POSITION_MODE)
    {
        return args->text ? s_position_words : s_position_names;
    }
    return args->text ? s_rotate_words : s_rotate_names;
}

int r2d_skeleton_constraint_rule_valued(const R2dSkeletonConstraintRuleCfg *args)
{
    return (args->rule->type == R2D_SKELETON_CONSTRAINT_NUMBER) ||
           (args->rule->type == R2D_SKELETON_CONSTRAINT_CHECK) || (args->rule->type == R2D_SKELETON_CONSTRAINT_WORDS);
}

int r2d_skeleton_constraint_rule_worded(const R2dSkeletonConstraintRuleCfg *args)
{
    const R2dSkeletonConstraintRule *const rule = args->rule;
    VerbaLinea line = mmgr_line_over(args->text_out, R2D_CONSTRAINT_WORD_BYTES);
    if ((rule->flags & (R2D_CONSTRAINT_FRAMED | R2D_CONSTRAINT_REACH)) != 0u)
    {
        // the seconds of a frame, and those of a unit, keep the digits that give the number on show back
        statement_seconds_put(&line, args->value);
    }
    else if (rule->type == R2D_SKELETON_CONSTRAINT_NUMBER)
    {
        statement_value_put(&line, args->value);
    }
    else if ((rule->flags & R2D_CONSTRAINT_PROPERTY) != 0u)
    {
        // the value is one of REDDO2D_PROPERTY_*, and either row can write it
        const unsigned int property = (unsigned int)args->value;
        mmgr_line_put(
            &line,
            s_property_words[property / R2D_CONSTRAINT_PROPERTY_WORDS][property % R2D_CONSTRAINT_PROPERTY_WORDS]);
    }
    else if (rule->type == R2D_SKELETON_CONSTRAINT_WORDS)
    {
        const R2dSkeletonConstraintRuleCfg words = {.rule = rule, .text = 1};
        // a mode is a small whole number
        mmgr_line_put(&line, r2d_skeleton_constraint_rule_words(&words)[(unsigned int)args->value]);
    }
    else
    {
        mmgr_line_put(&line, (args->value != 0.0) ? "true" : "false");
    }
    (void)mmgr_line_finish(&line);
    return (args->value != rule->rest) || ((rule->flags & R2D_CONSTRAINT_KEPT) != 0u);
}

unsigned int r2d_skeleton_constraint_rule_linked(const R2dSkeletonConstraintRuleCfg *args)
{
    unsigned int puts = 1u << args->at;
    for (unsigned int row = 0u; row < args->rules; row += 1u)
    {
        const R2dSkeletonConstraintRule *const other = args->rules_read[row];
        const int takes = (row == args->at) || (args->links && ((other->flags & R2D_CONSTRAINT_LINKED) != 0u));
        args->values_out[row] = takes ? args->value : args->read_from->values[other->value];
        puts |= takes ? (1u << row) : 0u;
        puts |= (takes && ((other->flags & R2D_CONSTRAINT_LEADS) != 0u)) ? (1u << (row + 1u)) : 0u;
    }
    if ((args->rules_read[args->at]->flags & R2D_CONSTRAINT_RANGED) != 0u)
    {
        // the value that gives the last frame stays, and thus the seconds of each unit change
        double values[REDDO2D_CONSTRAINT_VALUES];
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = values, .src = args->read_from->values, .bytes = EMBED_SIZEOF(values));
        values[args->rules_read[args->at]->value] = args->value;
        const double scale = slider_scaled(values, slider_reach(args->read_from->values));
        for (unsigned int row = 0u; row < args->rules; row += 1u)
        {
            const int reaches = (args->rules_read[row]->flags & R2D_CONSTRAINT_REACH) != 0u;
            args->values_out[row] = reaches ? scale : args->values_out[row];
            puts |= reaches ? (1u << row) : 0u;
        }
    }
    return puts;
}

int r2d_skeleton_constraint_rule_offset(const R2dSkeletonConstraintRuleCfg *args)
{
    const R2dSkeletonConstraintRule *const rule = args->rule;
    const int offset = (args->read_from->kind == REDDO2D_CONSTRAINT_TRANSFORM) &&
                       (rule->type == R2D_SKELETON_CONSTRAINT_NUMBER) && (rule->value >= REDDO2D_TRANSFORM_ROTATION) &&
                       (rule->value <= REDDO2D_TRANSFORM_SHEAR_Y);
    if (offset)
    {
        // a number of the text keeps the decimals on show
        const double places = args->read_from->match[rule->value - REDDO2D_TRANSFORM_ROTATION] * R2D_CONSTRAINT_PLACES;
        *args->values_out = (double)arith_round_whole(places) / R2D_CONSTRAINT_PLACES;
    }
    return offset;
}

const char *r2d_skeleton_constraint_rule_global_word(const R2dSkeletonConstraintRuleCfg *args)
{
    return s_global_words[args->at];
}

void r2d_skeleton_constraint_rule_posed(const R2dSkeletonConstraintRuleCfg *args)
{
    const Reddo2dSkeleton *const skeleton = args->pose_out->skeleton;
    for (unsigned int at = 0u; at < skeleton->count.constraints; at += 1u)
    {
        for (unsigned int line = 0u; line < R2D_CONSTRAINT_TIMELINES; line += 1u)
        {
            unsigned int count = 0u;
            const unsigned int first = EMBED_CALL(r2d_skeleton_constraint_rule_first, R2dSkeletonConstraintRuleCfg,
                                                  .kind = skeleton->constraints[at].kind,
                                                  .timeline = REDDO2D_TIMELINE_MIX + line, .count_out = &count);
            const int own = ((args->changed_read[at] >> line) & 1u) != 0u;
            // the change of a global value goes to each constraint that has it global
            const int every = own && EMBED_CALL(reddo2d_skeleton.global, Reddo2dSkeletonCfg, .skeleton_read = skeleton,
                                                .constraint = at, .timeline = REDDO2D_TIMELINE_MIX + line);
            for (unsigned int to = every ? 0u : at; own && (to < (every ? skeleton->count.constraints : (at + 1u)));
                 to += 1u)
            {
                const int takes =
                    !every || EMBED_CALL(reddo2d_skeleton.global, Reddo2dSkeletonCfg, .skeleton_read = skeleton,
                                         .constraint = to, .timeline = REDDO2D_TIMELINE_MIX + line);
                for (unsigned int value = first; takes && (value < (first + count)); value += 1u)
                {
                    args->pose_out->constraint[to][value] = args->change[at][value];
                }
            }
        }
    }
}

// the row of the view for the rule `rule` at the place `at`
static R2dSkeletonConstraintRow rule_row(const R2dSkeletonConstraintRuleCfg *args, unsigned int at)
{
    const R2dSkeletonConstraintRule *const rule = args->rules_read[at];
    const R2dSkeletonConstraintRead *const read = args->read_from;
    R2dSkeletonConstraintRuleCfg own = *args;
    own.rule = rule;
    const int named = rule->type == R2D_SKELETON_CONSTRAINT_NAME;
    const int linking = rule->type == R2D_SKELETON_CONSTRAINT_LINK;
    const int turning = rule->type == R2D_SKELETON_CONSTRAINT_SWITCH;
    const int numbered = rule->type == R2D_SKELETON_CONSTRAINT_NUMBER;
    R2dSkeletonConstraintRow row = {.label = rule->label,
                                    .type = rule->type,
                                    .text = named ? read->names[rule->value] : args->texts[at],
                                    // a mode is a small whole number, and a check is 1 or 0
                                    .lit = linking   ? (unsigned int)args->links
                                           : turning ? ((args->switches >> rule->value) & 1u)
                                                     : (unsigned int)(read->values[rule->value] > 0.0),
                                    .state = r2d_skeleton_constraint_rule_state(&own),
                                    .locked = r2d_skeleton_constraint_rule_locked(&own),
                                    .beside = (rule->flags & R2D_CONSTRAINT_BESIDE) != 0u};
    if (numbered)
    {
        // the label of a number shines for the limit alone
        const int limits = (read->kind == REDDO2D_CONSTRAINT_PHYSICS) && (rule->value == REDDO2D_PHYSICS_LIMIT);
        row.lit = limits ? args->limited : 0u;
    }
    // a line of the grid has its property
    row.lit = (rule->type == R2D_SKELETON_CONSTRAINT_MAP) ? rule->value : row.lit;
    if (named && args->setup)
    {
        const int boned = (read->kind == REDDO2D_CONSTRAINT_SLIDER) && (rule->value == R2D_CONSTRAINT_BONES);
        const int clears =
            ((rule->value == R2D_CONSTRAINT_CHILD) && (read->links == 2u)) || (boned && (read->links == 1u));
        row.edits = clears ? 2u : 1u;
        // the pencil of the mode on now is lit
        row.lit = (rule->value == args->named) ? 1u : 0u;
    }
    if (rule->type == R2D_SKELETON_CONSTRAINT_WORDS)
    {
        const unsigned int first = ((rule->flags & R2D_CONSTRAINT_LATER) != 0u) ? R2D_CONSTRAINT_PROPERTY_WORDS : 0u;
        // a value of the row before it wraps past each word, and lights none
        row.lit = (unsigned int)read->values[rule->value] - first;
        own.text = 0;
        row.words = r2d_skeleton_constraint_rule_words(&own);
    }
    if ((rule->flags & R2D_CONSTRAINT_GLOBAL) != 0u)
    {
        const unsigned int value = REDDO2D_PHYSICS_INERTIA_GLOBAL + (rule->value - REDDO2D_PHYSICS_INERTIA);
        row.global = (read->values[value] != 0.0) ? 2u : 1u;
    }
    return row;
}

void r2d_skeleton_constraint_rule_rowed(const R2dSkeletonConstraintRuleCfg *args)
{
    const int mapped = args->read_from->found && (args->read_from->kind == REDDO2D_CONSTRAINT_TRANSFORM);
    *args->shown_out = (R2dSkeletonConstraintShown){.rows = args->rules,
                                                    .grid = mapped ? &args->read_from->grid : EMBED_NULL,
                                                    .grid_texts = mapped ? args->grid_texts : EMBED_NULL};
    for (unsigned int at = 0u; at < args->rules; at += 1u)
    {
        args->shown_out->row[at] = rule_row(args, at);
    }
}

void r2d_skeleton_constraint_rule_amounts(const R2dSkeletonConstraintRuleCfg *args)
{
    for (unsigned int line = 0u; line < R2D_CONSTRAINT_TIMELINES; line += 1u)
    {
        unsigned int count = 0u;
        const unsigned int first =
            EMBED_CALL(r2d_skeleton_constraint_rule_first, R2dSkeletonConstraintRuleCfg, .kind = args->read_from->kind,
                       .timeline = REDDO2D_TIMELINE_MIX + line, .count_out = &count);
        const int own = ((args->changed >> line) & 1u) != 0u;
        for (unsigned int value = first; own && (value < (first + count)); value += 1u)
        {
            // a value of a constraint is far inside the range of a float
            args->amounts_out[value] = (float)args->read_from->values[value];
        }
    }
}

unsigned int r2d_skeleton_constraint_rule_pasted(const R2dSkeletonConstraintRuleCfg *args)
{
    double *const values = args->read_out->values;
    // a value with no timeline belongs to setup mode
    unsigned int bits = 0u;
    for (unsigned int row = 0u; row < args->rules; row += 1u)
    {
        R2dSkeletonConstraintRuleCfg own = *args;
        own.rule = args->rules_read[row];
        const unsigned int value = own.rule->value;
        const int takes = r2d_skeleton_constraint_rule_valued(&own) && !r2d_skeleton_constraint_rule_locked(&own) &&
                          (args->copied[value] != values[value]);
        bits |= takes ? R2D_CONSTRAINT_BIT(own.rule->timeline) : 0u;
        values[value] = takes ? args->copied[value] : values[value];
    }
    return bits;
}
