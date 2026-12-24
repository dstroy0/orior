// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// skeleton_editor_constraint.c: the properties of the picked constraint, as Spine gives them. Each kind of constraint
// has a table of rows. A row is a name, a check, a number, a choice of words, or a button. A weight shows from 0 to
// 100, and the text of the skeleton holds it from 0 to 1.
//
// In setup mode a change goes into the statement of the constraint, and a value at its default has no key there. In
// animate mode a value with a timeline takes a change that no key holds, and the viewport shows it. Auto Key keys it at
// once, and K keys it with the other changes. The key button of a row keys each value of its timeline.
//
// The values on show come from a pose of the text at the frame on show. The read runs again only where the text, the
// frame, the constraint or a change is new
#include "skeleton_editor_internal.h"

#include "../../../includes/arith/arith.h"
#include "../../../includes/editor/document.h"
#include "../../../includes/editor/view.h"
#include "../../../includes/reddo/reddo2d/statement.h"
#include "cellularum_laboro/cellularum_laboro.h"
#include "memoria_operor/memoria_operor.h"

// the marks of what the last read saw
#define CONSTRAINT_MARKS 7u
// the timelines of a constraint, from `mix` on, each with a bit
#define CONSTRAINT_TIMELINES (REDDO2D_TIMELINE_RESET - REDDO2D_TIMELINE_MIX + 1u)
#define CONSTRAINT_BIT(timeline_) (1u << ((timeline_) - REDDO2D_TIMELINE_MIX))
// the most values of a key of a constraint, and the decimals of a number on show
#define CONSTRAINT_AMOUNTS 6u
#define CONSTRAINT_PLACES 10000.0
// a weight of the text times this is the weight on show, and the greatest number of a field with no bound of its own
#define CONSTRAINT_WHOLE 100.0
#define CONSTRAINT_FAR 100000.0
#define CONSTRAINT_DEGREES (180.0 / 3.14159265358979323846)
// the names of a constraint: its bones or its first bone, its second bone, and its target
#define CONSTRAINT_BONES 0u
#define CONSTRAINT_CHILD 1u
#define CONSTRAINT_TARGET 2u
#define CONSTRAINT_NAMES 3u
// the buttons of the rows
#define CONSTRAINT_MATCH 0u
// the key buttons of Reset, that of the picked constraint and that of each physics constraint
#define CONSTRAINT_RESET_ONE 0u
#define CONSTRAINT_RESET_ALL 1u
// What is special to a row. It has the key button of its timeline. It shows for two bones alone, or for one bone alone.
// Its key stays in the statement at its default. The value after it takes its value where the statement leaves it out.
//
// It has the check Global, or it moves with Link sliders. Its scale goes by the mode of its value. Last, it stands
// beside the row before it
#define CONSTRAINT_BUTTON 1u
#define CONSTRAINT_PAIR 2u
#define CONSTRAINT_ALONE 4u
#define CONSTRAINT_KEPT 8u
#define CONSTRAINT_LEADS 16u
#define CONSTRAINT_GLOBAL 32u
#define CONSTRAINT_LINKED 64u
#define CONSTRAINT_MODAL 128u
#define CONSTRAINT_BESIDE 256u

// A row: its label, its type, and the place of its value among those of the constraint. A name and a button have a code
// there. Then come its key in the statement, and its scale from the text to the show. The bounds and a step follow, on
// show, then its default in the text. Last come its timeline, REDDO2D_NONE for none, and the bits of what is special to
// it
typedef struct
{
    const char *label;
    unsigned int type;
    unsigned int value;
    const char *word;
    double scale;
    double least;
    double most;
    double step;
    double rest;
    unsigned int timeline;
    unsigned int flags;
} ConstraintRule;

#define CONSTRAINT_NAMED(label_, value_, flags_)                                                                       \
    {(label_), R2D_SKELETON_CONSTRAINT_NAME, (value_), NULL, 1.0, 0.0, 0.0, 0.0, 0.0, REDDO2D_NONE, (flags_)}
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

static const ConstraintRule s_ik_rows[] = {
    CONSTRAINT_NAMED("Parent", CONSTRAINT_BONES, 0u),
    CONSTRAINT_NAMED("Child", CONSTRAINT_CHILD, 0u),
    CONSTRAINT_NAMED("Target", CONSTRAINT_TARGET, 0u),
    CONSTRAINT_CHECKED("Positive", REDDO2D_IK_BEND_POSITIVE, "bendPositive", 1.0, REDDO2D_TIMELINE_MIX,
                       CONSTRAINT_PAIR),
    CONSTRAINT_CHECKED("Compress", REDDO2D_IK_COMPRESS, "compress", 0.0, REDDO2D_TIMELINE_MIX, CONSTRAINT_ALONE),
    CONSTRAINT_CHECKED("Stretch", REDDO2D_IK_STRETCH, "stretch", 0.0, REDDO2D_TIMELINE_MIX, CONSTRAINT_BESIDE),
    CONSTRAINT_CHECKED("Uniform", REDDO2D_IK_UNIFORM, "uniform", 0.0, REDDO2D_NONE, CONSTRAINT_BESIDE),
    CONSTRAINT_NUMBER("Softness", REDDO2D_IK_SOFTNESS, "softness", 0.0, CONSTRAINT_FAR, 1.0, 0.0, REDDO2D_TIMELINE_MIX,
                      CONSTRAINT_PAIR),
    CONSTRAINT_WEIGHT("Mix", REDDO2D_IK_MIX, "mix", 0.0, 100.0, 1.0, REDDO2D_TIMELINE_MIX, CONSTRAINT_BUTTON)};

static const ConstraintRule s_transform_rows[] = {
    CONSTRAINT_NAMED("Bones", CONSTRAINT_BONES, 0u),
    CONSTRAINT_NAMED("Target", CONSTRAINT_TARGET, 0u),
    CONSTRAINT_CHECKED("Local", REDDO2D_TRANSFORM_LOCAL, "local", 0.0, REDDO2D_NONE, 0u),
    CONSTRAINT_CHECKED("Relative", REDDO2D_TRANSFORM_RELATIVE, "relative", 0.0, REDDO2D_NONE, CONSTRAINT_BESIDE),
    CONSTRAINT_NUMBER("Rotate Offset", REDDO2D_TRANSFORM_ROTATION, "rotation", -CONSTRAINT_FAR, CONSTRAINT_FAR, 1.0,
                      0.0, REDDO2D_NONE, 0u),
    CONSTRAINT_NUMBER("Translate X", REDDO2D_TRANSFORM_X, "x", -CONSTRAINT_FAR, CONSTRAINT_FAR, 1.0, 0.0, REDDO2D_NONE,
                      0u),
    CONSTRAINT_NUMBER("Y", REDDO2D_TRANSFORM_Y, "y", -CONSTRAINT_FAR, CONSTRAINT_FAR, 1.0, 0.0, REDDO2D_NONE,
                      CONSTRAINT_BESIDE),
    CONSTRAINT_NUMBER("Scale X", REDDO2D_TRANSFORM_SCALE_X, "scaleX", -CONSTRAINT_FAR, CONSTRAINT_FAR, 0.1, 0.0,
                      REDDO2D_NONE, 0u),
    CONSTRAINT_NUMBER("Y", REDDO2D_TRANSFORM_SCALE_Y, "scaleY", -CONSTRAINT_FAR, CONSTRAINT_FAR, 0.1, 0.0, REDDO2D_NONE,
                      CONSTRAINT_BESIDE),
    CONSTRAINT_NUMBER("Shear Y", REDDO2D_TRANSFORM_SHEAR_Y, "shearY", -CONSTRAINT_FAR, CONSTRAINT_FAR, 1.0, 0.0,
                      REDDO2D_NONE, 0u),
    {"Match", R2D_SKELETON_CONSTRAINT_ACT, CONSTRAINT_MATCH, NULL, 1.0, 0.0, 0.0, 0.0, 0.0, REDDO2D_NONE,
     CONSTRAINT_BESIDE},
    CONSTRAINT_WEIGHT("Rotate Mix", REDDO2D_TRANSFORM_MIX_ROTATE, "mixRotate", -1000.0, 1000.0, 1.0,
                      REDDO2D_TIMELINE_MIX, CONSTRAINT_BUTTON | CONSTRAINT_LINKED),
    CONSTRAINT_WEIGHT("Translate X Mix", REDDO2D_TRANSFORM_MIX_X, "mixX", -1000.0, 1000.0, 1.0, REDDO2D_TIMELINE_MIX,
                      CONSTRAINT_LINKED | CONSTRAINT_LEADS),
    CONSTRAINT_WEIGHT("Y", REDDO2D_TRANSFORM_MIX_Y, "mixY", -1000.0, 1000.0, 1.0, REDDO2D_TIMELINE_MIX,
                      CONSTRAINT_LINKED | CONSTRAINT_KEPT | CONSTRAINT_BESIDE),
    CONSTRAINT_WEIGHT("Scale X Mix", REDDO2D_TRANSFORM_MIX_SCALE_X, "mixScaleX", -1000.0, 1000.0, 1.0,
                      REDDO2D_TIMELINE_MIX, CONSTRAINT_LINKED | CONSTRAINT_LEADS),
    CONSTRAINT_WEIGHT("Y", REDDO2D_TRANSFORM_MIX_SCALE_Y, "mixScaleY", -1000.0, 1000.0, 1.0, REDDO2D_TIMELINE_MIX,
                      CONSTRAINT_LINKED | CONSTRAINT_KEPT | CONSTRAINT_BESIDE),
    CONSTRAINT_WEIGHT("Shear Y Mix", REDDO2D_TRANSFORM_MIX_SHEAR_Y, "mixShearY", -1000.0, 1000.0, 1.0,
                      REDDO2D_TIMELINE_MIX, CONSTRAINT_LINKED),
    {"Link sliders", R2D_SKELETON_CONSTRAINT_LINK, 0u, NULL, 1.0, 0.0, 1.0, 1.0, 0.0, REDDO2D_TIMELINE_MIX, 0u}};

static const ConstraintRule s_path_rows[] = {
    CONSTRAINT_NAMED("Bones", CONSTRAINT_BONES, 0u),
    CONSTRAINT_NAMED("Target", CONSTRAINT_TARGET, 0u),
    CONSTRAINT_NUMBER("Spacing", REDDO2D_PATH_SPACING, "spacing", -CONSTRAINT_FAR, CONSTRAINT_FAR, 1.0, 0.0,
                      REDDO2D_TIMELINE_SPACING, CONSTRAINT_BUTTON | CONSTRAINT_MODAL),
    CONSTRAINT_CHOICE(REDDO2D_PATH_SPACING_MODE, "spacingMode", 0.0),
    CONSTRAINT_NUMBER("Position", REDDO2D_PATH_POSITION, "position", -CONSTRAINT_FAR, CONSTRAINT_FAR, 1.0, 0.0,
                      REDDO2D_TIMELINE_POSITION, CONSTRAINT_BUTTON | CONSTRAINT_MODAL),
    CONSTRAINT_CHOICE(REDDO2D_PATH_POSITION_MODE, "positionMode", 1.0),
    CONSTRAINT_NUMBER("Rotate Offset", REDDO2D_PATH_ROTATION, "rotation", -CONSTRAINT_FAR, CONSTRAINT_FAR, 1.0, 0.0,
                      REDDO2D_NONE, 0u),
    CONSTRAINT_WEIGHT("Rotate Mix", REDDO2D_PATH_MIX_ROTATE, "mixRotate", 0.0, 100.0, 1.0, REDDO2D_TIMELINE_MIX,
                      CONSTRAINT_BUTTON | CONSTRAINT_LINKED),
    CONSTRAINT_CHOICE(REDDO2D_PATH_ROTATE_MODE, "rotateMode", 0.0),
    CONSTRAINT_WEIGHT("Translate X Mix", REDDO2D_PATH_MIX_X, "mixX", 0.0, 100.0, 1.0, REDDO2D_TIMELINE_MIX,
                      CONSTRAINT_LINKED | CONSTRAINT_LEADS),
    CONSTRAINT_WEIGHT("Y", REDDO2D_PATH_MIX_Y, "mixY", 0.0, 100.0, 1.0, REDDO2D_TIMELINE_MIX,
                      CONSTRAINT_LINKED | CONSTRAINT_KEPT | CONSTRAINT_BESIDE),
    {"Link sliders", R2D_SKELETON_CONSTRAINT_LINK, 0u, NULL, 1.0, 0.0, 1.0, 1.0, 0.0, REDDO2D_TIMELINE_MIX, 0u}};

// the flags of a value of a physics constraint with a timeline of its own
#define CONSTRAINT_SPRUNG (CONSTRAINT_BUTTON | CONSTRAINT_GLOBAL)
static const ConstraintRule s_physics_rows[] = {
    CONSTRAINT_NAMED("Bone", CONSTRAINT_BONES, 0u),
    CONSTRAINT_WEIGHT("Translate X", REDDO2D_PHYSICS_X, "x", 0.0, 100.0, 0.0, REDDO2D_NONE, 0u),
    CONSTRAINT_WEIGHT("Y", REDDO2D_PHYSICS_Y, "y", 0.0, 100.0, 0.0, REDDO2D_NONE, CONSTRAINT_BESIDE),
    CONSTRAINT_WEIGHT("Rotation", REDDO2D_PHYSICS_ROTATE, "rotate", 0.0, 100.0, 0.0, REDDO2D_NONE, 0u),
    CONSTRAINT_WEIGHT("Shear X", REDDO2D_PHYSICS_SHEAR_X, "shearX", 0.0, 100.0, 0.0, REDDO2D_NONE, 0u),
    CONSTRAINT_WEIGHT("Scale X", REDDO2D_PHYSICS_SCALE_X, "scaleX", 0.0, 100.0, 0.0, REDDO2D_NONE, 0u),
    CONSTRAINT_NUMBER("Limit", REDDO2D_PHYSICS_LIMIT, "limit", 0.0, CONSTRAINT_FAR, 10.0, 5000.0, REDDO2D_NONE, 0u),
    CONSTRAINT_NUMBER("FPS", REDDO2D_PHYSICS_FPS, "fps", 1.0, 240.0, 1.0, 60.0, REDDO2D_NONE, CONSTRAINT_BESIDE),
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
    {"Reset", R2D_SKELETON_CONSTRAINT_KEY, CONSTRAINT_RESET_ONE, NULL, 1.0, 0.0, 0.0, 0.0, 0.0, REDDO2D_TIMELINE_RESET,
     CONSTRAINT_BUTTON},
    {"Reset All", R2D_SKELETON_CONSTRAINT_KEY, CONSTRAINT_RESET_ALL, NULL, 1.0, 0.0, 0.0, 0.0, 0.0,
     REDDO2D_TIMELINE_RESET, CONSTRAINT_BUTTON}};

#define CONSTRAINT_COUNT(rows_) ((unsigned int)(sizeof(rows_) / sizeof((rows_)[0])))
_Static_assert((sizeof(s_transform_rows) / sizeof(s_transform_rows[0])) <= R2D_SKELETON_CONSTRAINT_ROWS,
               "skeleton_editor_constraint.c: the rows of each kind fit the record on show");

// the rows of each kind of constraint, and their count, in the order of REDDO2D_CONSTRAINT_*
static const ConstraintRule *const s_constraint_rows[4] = {s_ik_rows, s_transform_rows, s_path_rows, s_physics_rows};
static const unsigned int s_constraint_counts[4] = {CONSTRAINT_COUNT(s_ik_rows), CONSTRAINT_COUNT(s_transform_rows),
                                                    CONSTRAINT_COUNT(s_path_rows), CONSTRAINT_COUNT(s_physics_rows)};
// the first value of the mix of each kind, and the count of its values
static const unsigned int s_mix_first[4] = {REDDO2D_IK_MIX, REDDO2D_TRANSFORM_MIX_ROTATE, REDDO2D_PATH_MIX_ROTATE,
                                            REDDO2D_PHYSICS_MIX};
static const unsigned int s_mix_count[4] = {5u, 6u, 3u, 1u};
// the keys of the checks Global of a physics constraint, from its inertia on
static const char *const s_global_words[7] = {"inertiaGlobal", "strengthGlobal", "dampingGlobal", "massGlobal",
                                              "windGlobal",    "gravityGlobal",  "mixGlobal"};

// The words of a choice by the place of its value: those of the show, then those of the text, each NULL past the last
static const char *const s_spacing_names[R2D_SKELETON_CONSTRAINT_CHOICES] = {"Length", "Fixed", "Percent",
                                                                             "Proportional"};
static const char *const s_position_names[R2D_SKELETON_CONSTRAINT_CHOICES] = {"Fixed", "Percent", NULL, NULL};
static const char *const s_rotate_names[R2D_SKELETON_CONSTRAINT_CHOICES] = {"Tangent", "Chain", "Chain Scale", NULL};
static const char *const s_spacing_words[R2D_SKELETON_CONSTRAINT_CHOICES] = {"length", "fixed", "percent",
                                                                             "proportional"};
static const char *const s_position_words[R2D_SKELETON_CONSTRAINT_CHOICES] = {"fixed", "percent", NULL, NULL};
static const char *const s_rotate_words[R2D_SKELETON_CONSTRAINT_CHOICES] = {"tangent", "chain", "chainScale", NULL};

// The read of the constraint of the place `constraint`: whether the text has it, its kind, its line and the count of
// its bones. Then come its values, the timelines with a key at the frame on show, and its names. The lines of its
// bones and of its target follow, and the offsets that Match gives.
//
// Last is a bit for each physics constraint of the text. The bits after it are for the constraints with a reset key at
// the frame on show
typedef struct
{
    unsigned int constraint;
    int found;
    unsigned int kind;
    unsigned int line;
    unsigned int links;
    double values[REDDO2D_CONSTRAINT_VALUES];
    unsigned int keyed;
    char names[CONSTRAINT_NAMES][REDDO2D_CHAIN_BYTES];
    unsigned int bone_lines[REDDO2D_BONES];
    unsigned int target_line;
    double match[CONSTRAINT_AMOUNTS];
    unsigned long long physics;
    unsigned long long reset;
} ConstraintRead;

// The values of each constraint with a change, the timelines that changed, and those that the next put of keys keys.
// The count of the reads that a change asks for follows, then the marks and the read of the picked one. Last come its
// rows with their texts, and Link sliders
typedef struct
{
    float change[REDDO2D_CONSTRAINTS][REDDO2D_CONSTRAINT_VALUES];
    unsigned int changed[REDDO2D_CONSTRAINTS];
    unsigned int keying[REDDO2D_CONSTRAINTS];
    unsigned long long serial;
    unsigned long long marks[CONSTRAINT_MARKS];
    ConstraintRead read;
    const ConstraintRule *rows[R2D_SKELETON_CONSTRAINT_ROWS];
    char texts[R2D_SKELETON_CONSTRAINT_ROWS][R2D_SKELETON_FIELD_BYTES];
    unsigned int row_count;
    int linked;
} SkeletonConstraint;

static SkeletonConstraint s_constraint;

// the copied settings: whether there are any, the kind of their constraint, and its values
typedef struct
{
    int held;
    unsigned int kind;
    double values[REDDO2D_CONSTRAINT_VALUES];
} ConstraintCopied;

static ConstraintCopied s_copied;

int skeleton_editor_constraint_held(void)
{
    unsigned int any = 0u;
    for (unsigned int at = 0u; at < REDDO2D_CONSTRAINTS; at += 1u)
    {
        any |= s_constraint.changed[at];
    }
    return any != 0u;
}

void skeleton_editor_constraint_cleared(void)
{
    EMBED_CALL(memor.set, MemoriaCfg, .dst = s_constraint.changed, .val = 0, .bytes = sizeof(s_constraint.changed));
    EMBED_CALL(memor.set, MemoriaCfg, .dst = s_constraint.keying, .val = 0, .bytes = sizeof(s_constraint.keying));
    s_constraint.serial += 1ULL;
}

void skeleton_editor_constraint_keying(void)
{
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = s_constraint.keying, .src = s_constraint.changed,
               .bytes = sizeof(s_constraint.keying));
}

void skeleton_editor_constraint_keyed(int written)
{
    for (unsigned int at = 0u; at < REDDO2D_CONSTRAINTS; at += 1u)
    {
        s_constraint.changed[at] &= ~(written ? s_constraint.keying[at] : 0u);
        s_constraint.keying[at] = 0u;
    }
    s_constraint.serial += 1ULL;
}

// The first value of the timeline `timeline` of a constraint of the kind `kind`. The count of its values goes into
// `count_out`
static unsigned int constraint_first(unsigned int kind, unsigned int timeline, unsigned int *count_out)
{
    const unsigned int sprung = REDDO2D_PHYSICS_INERTIA + (timeline - REDDO2D_TIMELINE_INERTIA);
    const unsigned int placed = (timeline == REDDO2D_TIMELINE_POSITION) ? REDDO2D_PATH_POSITION : REDDO2D_PATH_SPACING;
    const unsigned int alone = (timeline < REDDO2D_TIMELINE_INERTIA) ? placed : sprung;
    const int mixed = timeline == REDDO2D_TIMELINE_MIX;
    // a reset has no value
    *count_out = mixed ? s_mix_count[kind] : (unsigned int)(timeline != REDDO2D_TIMELINE_RESET);
    return mixed ? s_mix_first[kind] : alone;
}

void skeleton_editor_constraint_posed(Reddo2dPose *pose)
{
    const Reddo2dSkeleton *const skeleton = pose->skeleton;
    for (unsigned int at = 0u; at < skeleton->count.constraints; at += 1u)
    {
        for (unsigned int line = 0u; line < CONSTRAINT_TIMELINES; line += 1u)
        {
            unsigned int count = 0u;
            const unsigned int first =
                constraint_first(skeleton->constraints[at].kind, REDDO2D_TIMELINE_MIX + line, &count);
            const int own = ((s_constraint.changed[at] >> line) & 1u) != 0u;
            for (unsigned int value = first; own && (value < (first + count)); value += 1u)
            {
                pose->constraint[at][value] = s_constraint.change[at][value];
            }
        }
    }
}

int skeleton_editor_constraint_put(const Reddo2dSkeleton *skeleton, unsigned int animation, SkeletonKeysTake *take,
                                   unsigned int *any)
{
    int kept = 1;
    for (unsigned int at = 0u; kept && (at < skeleton->count.constraints); at += 1u)
    {
        for (unsigned int line = 0u; kept && (line < CONSTRAINT_TIMELINES); line += 1u)
        {
            if (((s_constraint.keying[at] >> line) & 1u) == 0u)
            {
                continue;
            }
            unsigned int count = 0u;
            const unsigned int first =
                constraint_first(skeleton->constraints[at].kind, REDDO2D_TIMELINE_MIX + line, &count);
            double amounts[CONSTRAINT_AMOUNTS] = {0.0};
            for (unsigned int value = 0u; value < count; value += 1u)
            {
                amounts[value] = (double)s_constraint.change[at][first + value];
            }
            *any = 1u;
            kept = EMBED_CALL(reddo2d_dopesheet_constraint.keyed, Reddo2dDopesheetCfg, .skeleton_read = skeleton,
                              .animation = animation, .constraint = at, .timeline = REDDO2D_TIMELINE_MIX + line,
                              .amounts_read = amounts, .frame = g_skeleton_editor.at, .entries = take->entries,
                              .entries_count = take->count, .entries_room = R2D_SKELETON_EDITOR_SHEET_KEYS,
                              .entries_count_out = &take->count, .text_out = take->text, .length = take->length,
                              .text_room = SKELETON_KEYS_BODY, .length_out = &take->length);
        }
    }
    return kept;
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
static void constraint_named(const Reddo2dSkeleton *skeleton, const Reddo2dConstraint *constraint, ConstraintRead *read)
{
    VerbaLinea all = mmgr_line_over(read->names[CONSTRAINT_BONES], REDDO2D_CHAIN_BYTES);
    const int ik = constraint->kind == REDDO2D_CONSTRAINT_IK;
    for (unsigned int at = 0u; (at < constraint->links) && (at < REDDO2D_BONES); at += 1u)
    {
        const unsigned int bone = REDDO2D_SKELETON_INDEX(skeleton->links[constraint->first_link + at]);
        const char *const name = skeleton->bones[bone].name;
        // the tree shows the last segment of a chain, and a row of the Inspector does too
        const char *const dot =
            EMBED_CALL(cellul.chr_last, CatenaFinitaCfg, .src = name, .cap = REDDO2D_CHAIN_BYTES, .byte = '.');
        const char *const last = (dot != NULL) ? (dot + 1) : name;
        read->bone_lines[at] = skeleton->bones[bone].line;
        if (ik && (at == 1u))
        {
            EMBED_CALL(cellul.copy, CatenaFinitaCfg, .dst = read->names[CONSTRAINT_CHILD], .src = last,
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
    EMBED_CALL(cellul.copy, CatenaFinitaCfg, .dst = read->names[CONSTRAINT_TARGET],
               .src = (dot != NULL) ? (dot + 1) : target, .cap = REDDO2D_CHAIN_BYTES);
}

// the timelines of the constraint of the read with a key at the frame on show, a bit for each
static unsigned int constraint_marked(const Reddo2dSkeleton *skeleton, unsigned int constraint)
{
    const unsigned int animation =
        skeleton_editor_inherit_animates() ? skeleton_editor_animation_found(skeleton) : REDDO2D_NONE;
    const unsigned int first = (animation != REDDO2D_NONE) ? skeleton->animations[animation].first_key : 0u;
    const unsigned int keys = (animation != REDDO2D_NONE) ? skeleton->animations[animation].keys : 0u;
    unsigned int marked = 0u;
    for (unsigned int at = first; at < (first + keys); at += 1u)
    {
        const Reddo2dKey *const key = &skeleton->keys[at];
        // a time of an animation is a few minutes at most, and its frame is far inside an unsigned int
        const int own = (key->target == REDDO2D_SKELETON_PLACE(REDDO2D_SKELETON_CONSTRAINT, constraint)) &&
                        ((unsigned int)((key->time * skeleton->fps) + 0.5) == g_skeleton_editor.at);
        marked |= own ? CONSTRAINT_BIT(key->timeline) : 0u;
    }
    return marked;
}

// the physics constraints of `skeleton`, and the constraints with a reset key at the frame on show, into `read`
static void constraint_resets_read(const Reddo2dSkeleton *skeleton, ConstraintRead *read)
{
    for (unsigned int at = 0u; at < skeleton->count.constraints; at += 1u)
    {
        const unsigned long long sprung = skeleton->constraints[at].kind == REDDO2D_CONSTRAINT_PHYSICS;
        read->physics |= sprung << (at % 64u);
    }
    const unsigned int animation =
        skeleton_editor_inherit_animates() ? skeleton_editor_animation_found(skeleton) : REDDO2D_NONE;
    const unsigned int first = (animation != REDDO2D_NONE) ? skeleton->animations[animation].first_key : 0u;
    const unsigned int keys = (animation != REDDO2D_NONE) ? skeleton->animations[animation].keys : 0u;
    for (unsigned int at = first; at < (first + keys); at += 1u)
    {
        const Reddo2dKey *const key = &skeleton->keys[at];
        // a time of an animation is a few minutes at most, and its frame is far inside an unsigned int
        const unsigned long long own = (key->timeline == REDDO2D_TIMELINE_RESET) &&
                                       ((unsigned int)((key->time * skeleton->fps) + 0.5) == g_skeleton_editor.at);
        read->reset |= own << (REDDO2D_SKELETON_INDEX(key->target) % 64u);
    }
}

// the picked constraint of `skeleton` into the read `context`, at the frame on show
static void constraint_read(const Reddo2dSkeleton *skeleton, void *context)
{
    ConstraintRead *const read = (ConstraintRead *)context;
    Reddo2dPose *const pose =
        (read->constraint < skeleton->count.constraints) ? skeleton_editor_vertices_posed(skeleton) : NULL;
    if (pose == NULL)
    {
        return;
    }
    const Reddo2dConstraint *const constraint = &skeleton->constraints[read->constraint];
    const int animates = skeleton_editor_inherit_animates();
    for (unsigned int value = 0u; value < REDDO2D_CONSTRAINT_VALUES; value += 1u)
    {
        read->values[value] = animates ? (double)pose->constraint[read->constraint][value] : constraint->value[value];
    }
    read->kind = constraint->kind;
    read->line = constraint->line;
    read->links = constraint->links;
    read->keyed = constraint_marked(skeleton, read->constraint);
    constraint_resets_read(skeleton, read);
    constraint_named(skeleton, constraint, read);
    const unsigned int target = REDDO2D_SKELETON_INDEX(constraint->target);
    if (constraint->kind == REDDO2D_CONSTRAINT_PATH)
    {
        read->target_line = skeleton->slots[target].line;
    }
    else if (constraint->kind != REDDO2D_CONSTRAINT_PHYSICS)
    {
        read->target_line = skeleton->bones[target].line;
    }
    if ((constraint->kind == REDDO2D_CONSTRAINT_TRANSFORM) && (constraint->links != 0u))
    {
        const unsigned int bone = REDDO2D_SKELETON_INDEX(skeleton->links[constraint->first_link]);
        constraint_matched(&pose->bones[bone], &pose->bones[target], constraint->value[REDDO2D_TRANSFORM_LOCAL] != 0.0,
                           read->match);
    }
    read->found = 1;
    g_platform_guard->buf_release(pose, g_skeleton_owner);
}

static void constraint_text_read(const EachTextLengthCfg *args)
{
    (void)skeleton_editor_read(&(SkeletonEditorRead){
        .text = args->text, .length = args->length, .use = constraint_read, .context = args->context});
}

// The scale of the row `rule` from the text to the show. The spacing and the position of a path are a share of its
// length in the modes with a percent
static double constraint_scale(const ConstraintRule *rule)
{
    const double *const values = s_constraint.read.values;
    const int spaced = (rule->value == REDDO2D_PATH_SPACING) && (values[REDDO2D_PATH_SPACING_MODE] >= 2.0);
    const int placed = (rule->value == REDDO2D_PATH_POSITION) && (values[REDDO2D_PATH_POSITION_MODE] == 1.0);
    const int shared = ((rule->flags & CONSTRAINT_MODAL) != 0u) && (spaced || placed);
    return shared ? CONSTRAINT_WHOLE : rule->scale;
}

// The picked constraint read again where a mark of the last read is new. A play shows a new frame each few
// milliseconds, and the properties follow it as it stops
static void constraint_followed(void)
{
    const SkeletonEditor *const editor = &g_skeleton_editor;
    DocumentMarks marks;
    const int placed = (editor->key[0] != '\0') && document_marks(editor->key, &marks);
    const unsigned long long seen[CONSTRAINT_MARKS] = {placed ? marks.serial : 0ULL, editor->mode,        editor->at,
                                                       editor->constraint_picked,    s_constraint.serial, editor->skin,
                                                       editor->span.frames};
    if (editor->playing ||
        (EMBED_CALL(memor.cmp, MemoriaCfg, .src = seen, .other = s_constraint.marks, .bytes = sizeof(seen)) == 0))
    {
        return;
    }
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = s_constraint.marks, .src = seen, .bytes = sizeof(seen));
    ConstraintRead *const read = &s_constraint.read;
    *read = (ConstraintRead){.constraint = editor->constraint_picked};
    s_constraint.row_count = 0u;
    if (placed && (editor->constraint_picked != REDDO2D_NONE))
    {
        (void)EMBED_CALL(document_key.text_each, DocumentKeyCfg, .key = editor->key, .each = constraint_text_read,
                         .context = read);
    }
    const unsigned int count = read->found ? s_constraint_counts[read->kind] : 0u;
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        const ConstraintRule *const rule = &s_constraint_rows[read->kind][at];
        const int pair = read->links == 2u;
        if ((((rule->flags & CONSTRAINT_PAIR) != 0u) && !pair) || (((rule->flags & CONSTRAINT_ALONE) != 0u) && pair))
        {
            continue;
        }
        s_constraint.rows[s_constraint.row_count] = rule;
        // a value of a constraint is far inside the range of a float
        const float number = (float)(read->values[rule->value] * constraint_scale(rule));
        skeleton_editor_number_put(number, CONSTRAINT_PLACES, s_constraint.texts[s_constraint.row_count]);
        s_constraint.row_count += 1u;
    }
}

// 1 where the row `rule` takes no change now
static int constraint_locked(const ConstraintRule *rule)
{
    const int setup = g_skeleton_editor.mode == R2D_SKELETON_EDITOR_SETUP;
    const int timed = (rule->timeline != REDDO2D_NONE) && skeleton_editor_inherit_animates();
    const int shows = (rule->type == R2D_SKELETON_CONSTRAINT_NAME) || (rule->type == R2D_SKELETON_CONSTRAINT_LINK);
    return !shows && (setup ? (rule->type == R2D_SKELETON_CONSTRAINT_KEY) : !timed);
}

// the state of the key button of the row `rule`, one of R2D_SKELETON_EDITOR_KEY_*
static unsigned int constraint_state(const ConstraintRule *rule)
{
    if (((rule->flags & CONSTRAINT_BUTTON) == 0u) || !skeleton_editor_inherit_animates())
    {
        return R2D_SKELETON_EDITOR_KEY_OFF;
    }
    const ConstraintRead *const read = &s_constraint.read;
    if ((rule->timeline == REDDO2D_TIMELINE_RESET) && (rule->value == CONSTRAINT_RESET_ALL))
    {
        return ((read->physics & ~read->reset) == 0ULL) ? R2D_SKELETON_EDITOR_KEY_KEYED : R2D_SKELETON_EDITOR_KEY_NONE;
    }
    const unsigned int bit = CONSTRAINT_BIT(rule->timeline);
    const unsigned int held =
        ((read->keyed & bit) != 0u) ? R2D_SKELETON_EDITOR_KEY_KEYED : R2D_SKELETON_EDITOR_KEY_NONE;
    return ((s_constraint.changed[read->constraint] & bit) != 0u) ? R2D_SKELETON_EDITOR_KEY_CHANGED : held;
}

// the words on show of the choice `rule`, or those of the text where `text` is 1
static const char *const *constraint_words(const ConstraintRule *rule, int text)
{
    if (rule->value == REDDO2D_PATH_SPACING_MODE)
    {
        return text ? s_spacing_words : s_spacing_names;
    }
    if (rule->value == REDDO2D_PATH_POSITION_MODE)
    {
        return text ? s_position_words : s_position_names;
    }
    return text ? s_rotate_words : s_rotate_names;
}

void skeleton_editor_constraint_shown(R2dSkeletonConstraintShown *shown_out)
{
    // the rows of a sequence are rows of the same view
    if (skeleton_editor_sequence_offered())
    {
        skeleton_editor_sequence_shown(shown_out);
        return;
    }
    constraint_followed();
    const ConstraintRead *const read = &s_constraint.read;
    *shown_out = (R2dSkeletonConstraintShown){.rows = s_constraint.row_count};
    for (unsigned int at = 0u; at < s_constraint.row_count; at += 1u)
    {
        const ConstraintRule *const rule = s_constraint.rows[at];
        R2dSkeletonConstraintRow *const row = &shown_out->row[at];
        const int named = rule->type == R2D_SKELETON_CONSTRAINT_NAME;
        const int linking = rule->type == R2D_SKELETON_CONSTRAINT_LINK;
        *row = (R2dSkeletonConstraintRow){.label = rule->label,
                                          .type = rule->type,
                                          .text = named ? read->names[rule->value] : s_constraint.texts[at],
                                          // a mode is a small whole number, and a check is 1 or 0
                                          .lit = linking ? (unsigned int)s_constraint.linked
                                                         : (unsigned int)(read->values[rule->value] > 0.0),
                                          .state = constraint_state(rule),
                                          .locked = constraint_locked(rule),
                                          .beside = (rule->flags & CONSTRAINT_BESIDE) != 0u};
        if (named && (g_skeleton_editor.mode == R2D_SKELETON_EDITOR_SETUP))
        {
            const int clears = (rule->value == CONSTRAINT_CHILD) && (read->links == 2u);
            row->edits = clears ? 2u : 1u;
            // the pencil of the mode on now is lit
            row->lit = (unsigned int)(skeleton_editor_choosing() == skeleton_editor_constraint_choice(at));
        }
        if (rule->type == R2D_SKELETON_CONSTRAINT_WORDS)
        {
            row->lit = (unsigned int)read->values[rule->value];
            row->words = constraint_words(rule, 0);
        }
        if ((rule->flags & CONSTRAINT_GLOBAL) != 0u)
        {
            const unsigned int value = REDDO2D_PHYSICS_INERTIA_GLOBAL + (rule->value - REDDO2D_PHYSICS_INERTIA);
            row->global = (read->values[value] != 0.0) ? 2u : 1u;
        }
    }
}

unsigned int skeleton_editor_constraint_choice(unsigned int at)
{
    static const unsigned int s_choices[CONSTRAINT_NAMES] = {R2D_SKELETON_CHOOSE_BONES, R2D_SKELETON_CHOOSE_CHILD,
                                                             R2D_SKELETON_CHOOSE_TARGET};
    const int named = (at < s_constraint.row_count) && (s_constraint.rows[at]->type == R2D_SKELETON_CONSTRAINT_NAME);
    return named ? s_choices[s_constraint.rows[at]->value] : R2D_SKELETON_CHOOSE_NONE;
}

int skeleton_editor_constraint_path(void)
{
    const unsigned int mode = skeleton_editor_choosing();
    const int news = (mode == R2D_SKELETON_CHOOSE_NEW) && (skeleton_editor_choose_kind() == REDDO2D_CONSTRAINT_PATH);
    const int own = (mode == R2D_SKELETON_CHOOSE_TARGET) && s_constraint.read.found &&
                    (s_constraint.read.kind == REDDO2D_CONSTRAINT_PATH);
    return news || own;
}

const char *skeleton_editor_constraint_text(unsigned int at)
{
    if (skeleton_editor_sequence_offered())
    {
        return skeleton_editor_sequence_text(at);
    }
    constraint_followed();
    const int numbered =
        (at < s_constraint.row_count) && (s_constraint.rows[at]->type == R2D_SKELETON_CONSTRAINT_NUMBER);
    return (numbered && !constraint_locked(s_constraint.rows[at])) ? s_constraint.texts[at] : NULL;
}

// the value `value` of the row `rule` put into the statement of the picked constraint. `drag` is the step of undo
static int constraint_written(const ConstraintRule *rule, double value, unsigned int drag)
{
    char word[R2D_SKELETON_FIELD_BYTES];
    VerbaLinea line = mmgr_line_over(word, sizeof(word));
    if (rule->type == R2D_SKELETON_CONSTRAINT_NUMBER)
    {
        statement_value_put(&line, value);
    }
    else if (rule->type == R2D_SKELETON_CONSTRAINT_WORDS)
    {
        // a mode is a small whole number
        mmgr_line_put(&line, constraint_words(rule, 1)[(unsigned int)value]);
    }
    else
    {
        mmgr_line_put(&line, (value != 0.0) ? "true" : "false");
    }
    (void)mmgr_line_finish(&line);
    const int rests = (value == rule->rest) && ((rule->flags & CONSTRAINT_KEPT) == 0u);
    return skeleton_editor_line_word_put(g_skeleton_editor.key, s_constraint.read.line, rule->word, rests ? NULL : word,
                                         drag);
}

// The timelines of the bits `bits` of the constraint at the place `constraint` made changes, whose values are in the
// table. They take a key where Auto Key is on or `keys` is 1. `drag` is the step of undo. 1 where the text changed
static int constraint_held_put(unsigned int constraint, unsigned int bits, int keys, unsigned int drag)
{
    SkeletonEditor *const editor = &g_skeleton_editor;
    // a change of another frame went with that frame
    editor->change_at = editor->at;
    s_constraint.changed[constraint] |= bits;
    s_constraint.serial += 1ULL;
    if (keys || (editor->auto_key != 0))
    {
        s_constraint.keying[constraint] |= bits;
        return skeleton_editor_visible_key(drag);
    }
    skeleton_editor_frame_read();
    return 0;
}

// the values of the timelines of the bits `bits` put from the read into the table of the changes
static void constraint_amounts_held(unsigned int bits)
{
    const ConstraintRead *const read = &s_constraint.read;
    for (unsigned int line = 0u; line < CONSTRAINT_TIMELINES; line += 1u)
    {
        unsigned int count = 0u;
        const unsigned int first = constraint_first(read->kind, REDDO2D_TIMELINE_MIX + line, &count);
        const int own = ((bits >> line) & 1u) != 0u;
        for (unsigned int value = first; own && (value < (first + count)); value += 1u)
        {
            // a value of a constraint is far inside the range of a float
            s_constraint.change[read->constraint][value] = (float)read->values[value];
        }
    }
}

// The timelines of the bits `bits` of the picked constraint as changes, from the values of the read. They take a key
// where Auto Key is on or `keys` is 1. 1 where the text changed
static int constraint_changed(unsigned int bits, int keys)
{
    constraint_amounts_held(bits);
    return constraint_held_put(s_constraint.read.constraint, bits, keys, VIEW_DRAG_NONE);
}

int skeleton_editor_constraint_positioned(unsigned int constraint, unsigned int line, double value, unsigned int drag)
{
    if (g_skeleton_editor.mode == R2D_SKELETON_EDITOR_SETUP)
    {
        char word[R2D_SKELETON_FIELD_BYTES];
        VerbaLinea out = mmgr_line_over(word, sizeof(word));
        statement_value_put(&out, value);
        (void)mmgr_line_finish(&out);
        return skeleton_editor_line_word_put(g_skeleton_editor.key, line, "position", word, drag);
    }
    if (!skeleton_editor_inherit_animates() || (constraint >= REDDO2D_CONSTRAINTS))
    {
        return 0;
    }
    // a position is a few lengths of a path, far inside the range of a float
    s_constraint.change[constraint][REDDO2D_PATH_POSITION] = (float)value;
    return constraint_held_put(constraint, CONSTRAINT_BIT(REDDO2D_TIMELINE_POSITION), 0, drag);
}

// The value `value` for the row `at`, and for each other weight with it where Link sliders is on. 1 where the text
// changed
static int constraint_put(unsigned int at, double value)
{
    const ConstraintRule *const rule = s_constraint.rows[at];
    ConstraintRead *const read = &s_constraint.read;
    if ((value == read->values[rule->value]) || constraint_locked(rule))
    {
        return 0;
    }
    const int links = s_constraint.linked && ((rule->flags & CONSTRAINT_LINKED) != 0u);
    if (g_skeleton_editor.mode == R2D_SKELETON_EDITOR_ANIMATE)
    {
        for (unsigned int row = 0u; row < s_constraint.row_count; row += 1u)
        {
            const ConstraintRule *const other = s_constraint.rows[row];
            const int takes = (row == at) || (links && ((other->flags & CONSTRAINT_LINKED) != 0u));
            read->values[other->value] = takes ? value : read->values[other->value];
        }
        return constraint_changed(CONSTRAINT_BIT(rule->timeline), 0);
    }
    // the rows of the write, a bit for each. A mix of y that the statement leaves out follows the mix of x.
    // Thus a new mix of x puts the mix of y too
    unsigned int puts = 1u << at;
    double values[R2D_SKELETON_CONSTRAINT_ROWS];
    for (unsigned int row = 0u; row < s_constraint.row_count; row += 1u)
    {
        const ConstraintRule *const other = s_constraint.rows[row];
        const int takes = (row == at) || (links && ((other->flags & CONSTRAINT_LINKED) != 0u));
        values[row] = takes ? value : read->values[other->value];
        puts |= takes ? (1u << row) : 0u;
        puts |= (takes && ((other->flags & CONSTRAINT_LEADS) != 0u)) ? (1u << (row + 1u)) : 0u;
    }
    int written = 0;
    // each write reads the rows again, and thus the walk takes the rows of now
    const ConstraintRule *rows[R2D_SKELETON_CONSTRAINT_ROWS];
    const unsigned int count = s_constraint.row_count;
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = rows, .src = s_constraint.rows, .bytes = sizeof(rows));
    for (unsigned int row = 0u; row < count; row += 1u)
    {
        if (((puts >> row) & 1u) != 0u)
        {
            written |= constraint_written(rows[row], values[row], written ? VIEW_DRAG_MOVED : VIEW_DRAG_BEGUN);
        }
    }
    return written;
}

int skeleton_editor_constraint_typed(unsigned int at, const char *text, unsigned long long length)
{
    if (skeleton_editor_sequence_offered())
    {
        return skeleton_editor_sequence_typed(at, text, length);
    }
    char act = '=';
    float operand = 0.0f;
    if ((skeleton_editor_constraint_text(at) == NULL) || !skeleton_editor_number_read(text, length, &act, &operand))
    {
        return 0;
    }
    const ConstraintRule *const rule = s_constraint.rows[at];
    const double scale = constraint_scale(rule);
    // a value of a constraint is far inside the range of a float
    const float held = (float)(s_constraint.read.values[rule->value] * scale);
    const double number = (double)skeleton_editor_number_acted(act, held, operand);
    const double over = (number < rule->least) ? rule->least : number;
    return constraint_put(at, ((over > rule->most) ? rule->most : over) / scale);
}

int skeleton_editor_constraint_stepped(unsigned int at, float steps)
{
    if (skeleton_editor_sequence_offered())
    {
        return skeleton_editor_sequence_stepped(at, steps);
    }
    if (skeleton_editor_constraint_text(at) == NULL)
    {
        return 0;
    }
    const ConstraintRule *const rule = s_constraint.rows[at];
    const double scale = constraint_scale(rule);
    const double number = (s_constraint.read.values[rule->value] * scale) + ((double)steps * rule->step);
    const double over = (number < rule->least) ? rule->least : number;
    return constraint_put(at, ((over > rule->most) ? rule->most : over) / scale);
}

// the six offsets that Match gives, written as one step of undo
static int constraint_match(void)
{
    double match[CONSTRAINT_AMOUNTS];
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = match, .src = s_constraint.read.match, .bytes = sizeof(match));
    int written = 0;
    for (unsigned int row = 0u; row < CONSTRAINT_COUNT(s_transform_rows); row += 1u)
    {
        const ConstraintRule *const rule = &s_transform_rows[row];
        const int offset = (rule->type == R2D_SKELETON_CONSTRAINT_NUMBER) &&
                           (rule->value >= REDDO2D_TRANSFORM_ROTATION) && (rule->value <= REDDO2D_TRANSFORM_SHEAR_Y);
        if (offset)
        {
            // a number of the text keeps the decimals on show
            const double places = match[rule->value - REDDO2D_TRANSFORM_ROTATION] * CONSTRAINT_PLACES;
            const double value = (double)arith_round_whole(places) / CONSTRAINT_PLACES;
            written |= constraint_written(rule, value, written ? VIEW_DRAG_MOVED : VIEW_DRAG_BEGUN);
        }
    }
    return written;
}

int r2d_skeleton_constraint_pressed(const R2dSkeletonEditorCfg *args)
{
    if (skeleton_editor_sequence_offered())
    {
        return skeleton_editor_sequence_pressed(args->at, args->to);
    }
    constraint_followed();
    if (args->at >= s_constraint.row_count)
    {
        return 0;
    }
    const ConstraintRule *const rule = s_constraint.rows[args->at];
    if (rule->type == R2D_SKELETON_CONSTRAINT_LINK)
    {
        s_constraint.linked = !s_constraint.linked;
        return 0;
    }
    if (constraint_locked(rule))
    {
        return 0;
    }
    if (rule->type == R2D_SKELETON_CONSTRAINT_ACT)
    {
        return constraint_match();
    }
    if ((rule->type == R2D_SKELETON_CONSTRAINT_WORDS) && (args->to < R2D_SKELETON_CONSTRAINT_CHOICES) &&
        (constraint_words(rule, 1)[args->to] != NULL))
    {
        // a place of a word is a small whole number
        return constraint_put(args->at, (double)args->to);
    }
    return (rule->type == R2D_SKELETON_CONSTRAINT_CHECK) &&
           constraint_put(args->at, (s_constraint.read.values[rule->value] != 0.0) ? 0.0 : 1.0);
}

unsigned long long r2d_skeleton_constraint_named(const R2dSkeletonEditorCfg *args)
{
    constraint_followed();
    const ConstraintRead *const read = &s_constraint.read;
    if ((args->at >= s_constraint.row_count) || (s_constraint.rows[args->at]->type != R2D_SKELETON_CONSTRAINT_NAME))
    {
        return 0ULL;
    }
    const unsigned int name = s_constraint.rows[args->at]->value;
    if (name == CONSTRAINT_TARGET)
    {
        return read->target_line;
    }
    if (name == CONSTRAINT_CHILD)
    {
        return (read->links == 2u) ? read->bone_lines[1] : 0ULL;
    }
    // each bone of the constraint becomes the selection, and the cursor goes to the first of them
    const unsigned int bones = (read->kind == REDDO2D_CONSTRAINT_IK) ? 1u : read->links;
    EMBED_CALL(r2d_skeleton_bones.cleared, R2dSkeletonEditorCfg, .key = NULL);
    for (unsigned int at = 0u; (at < bones) && (at < REDDO2D_BONES); at += 1u)
    {
        (void)EMBED_CALL(r2d_skeleton_bones.picked, R2dSkeletonEditorCfg, .line = read->bone_lines[bones - 1u - at],
                         .adds = at != 0u);
    }
    return (bones != 0u) ? read->bone_lines[0] : 0ULL;
}

int r2d_skeleton_constraint_keyed(const R2dSkeletonEditorCfg *args)
{
    if (skeleton_editor_sequence_offered())
    {
        return skeleton_editor_sequence_key(args->at);
    }
    constraint_followed();
    if ((args->at >= s_constraint.row_count) ||
        (constraint_state(s_constraint.rows[args->at]) == R2D_SKELETON_EDITOR_KEY_OFF))
    {
        return 0;
    }
    const ConstraintRule *const rule = s_constraint.rows[args->at];
    if ((rule->timeline == REDDO2D_TIMELINE_RESET) && (rule->value == CONSTRAINT_RESET_ALL))
    {
        // a reset has no value, and one put of keys takes the key of each constraint
        const unsigned long long physics = s_constraint.read.physics;
        for (unsigned int at = 0u; at < REDDO2D_CONSTRAINTS; at += 1u)
        {
            const unsigned int bit = (((physics >> (at % 64u)) & 1ULL) != 0ULL) ? CONSTRAINT_BIT(rule->timeline) : 0u;
            s_constraint.changed[at] |= bit;
            s_constraint.keying[at] |= bit;
        }
        g_skeleton_editor.change_at = g_skeleton_editor.at;
        s_constraint.serial += 1ULL;
        return skeleton_editor_visible_key(VIEW_DRAG_NONE);
    }
    return constraint_changed(CONSTRAINT_BIT(rule->timeline), 1);
}

int r2d_skeleton_constraint_copied(const R2dSkeletonEditorCfg *args)
{
    constraint_followed();
    const ConstraintRead *const read = &s_constraint.read;
    s_copied.held = args->on && read->found;
    if (s_copied.held)
    {
        s_copied.kind = read->kind;
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = s_copied.values, .src = read->values, .bytes = sizeof(read->values));
    }
    return s_copied.held;
}

// 1 where the row `rule` has a value of the constraint
static int constraint_valued(const ConstraintRule *rule)
{
    return (rule->type == R2D_SKELETON_CONSTRAINT_NUMBER) || (rule->type == R2D_SKELETON_CONSTRAINT_CHECK) ||
           (rule->type == R2D_SKELETON_CONSTRAINT_WORDS);
}

// The copied values that differ put into the statement of the picked constraint. `written` is 1 where the step of undo
// has a write already, and the answer is 1 where it has one now
static int constraint_pasted_setup(int written)
{
    // each write reads the rows again, and thus the walk takes the rows and the values of now
    const ConstraintRule *rows[R2D_SKELETON_CONSTRAINT_ROWS];
    double values[REDDO2D_CONSTRAINT_VALUES];
    const unsigned int count = s_constraint.row_count;
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = rows, .src = s_constraint.rows, .bytes = sizeof(rows));
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = values, .src = s_constraint.read.values, .bytes = sizeof(values));
    int led = 0;
    for (unsigned int row = 0u; row < count; row += 1u)
    {
        const ConstraintRule *const rule = rows[row];
        if (!constraint_valued(rule))
        {
            continue;
        }
        const double value = s_copied.values[rule->value];
        const int differs = value != values[rule->value];
        // a value that the statement leaves out can follow the value before it
        if (differs || led)
        {
            written |= constraint_written(rule, value, written ? VIEW_DRAG_MOVED : VIEW_DRAG_BEGUN);
        }
        led = differs && ((rule->flags & CONSTRAINT_LEADS) != 0u);
        const unsigned int own = rule->value - REDDO2D_PHYSICS_INERTIA;
        const int global = (rule->flags & CONSTRAINT_GLOBAL) != 0u;
        const double on = global ? s_copied.values[REDDO2D_PHYSICS_INERTIA_GLOBAL + own] : 0.0;
        if (global && (on != values[REDDO2D_PHYSICS_INERTIA_GLOBAL + own]))
        {
            written |=
                skeleton_editor_line_word_put(g_skeleton_editor.key, s_constraint.read.line, s_global_words[own],
                                              (on != 0.0) ? "true" : NULL, written ? VIEW_DRAG_MOVED : VIEW_DRAG_BEGUN);
        }
    }
    return written;
}

// The copied values that differ made changes of the picked constraint, 1 where one differs
static int constraint_pasted_change(void)
{
    ConstraintRead *const read = &s_constraint.read;
    // a value with no timeline belongs to setup mode
    unsigned int bits = 0u;
    for (unsigned int row = 0u; row < s_constraint.row_count; row += 1u)
    {
        const ConstraintRule *const rule = s_constraint.rows[row];
        const int takes = constraint_valued(rule) && !constraint_locked(rule) &&
                          (s_copied.values[rule->value] != read->values[rule->value]);
        bits |= takes ? CONSTRAINT_BIT(rule->timeline) : 0u;
        read->values[rule->value] = takes ? s_copied.values[rule->value] : read->values[rule->value];
    }
    constraint_amounts_held(bits);
    s_constraint.changed[read->constraint] |= bits;
    s_constraint.keying[read->constraint] |= (g_skeleton_editor.auto_key != 0) ? bits : 0u;
    return bits != 0u;
}

unsigned int r2d_skeleton_constraint_pasted(const R2dSkeletonEditorCfg *args)
{
    (void)args;
    if (!s_copied.held)
    {
        return R2D_SKELETON_PASTE_NONE;
    }
    SkeletonEditor *const editor = &g_skeleton_editor;
    const int setup = editor->mode == R2D_SKELETON_EDITOR_SETUP;
    const unsigned int picked = editor->constraint_picked;
    const unsigned long long picks = skeleton_editor_constraint_picks();
    int written = 0;
    for (unsigned int at = 0u; at < REDDO2D_CONSTRAINTS; at += 1u)
    {
        if (((picks >> at) & 1ULL) == 0ULL)
        {
            continue;
        }
        // the read follows the picked constraint, and each selected one has its turn there
        editor->constraint_picked = at;
        constraint_followed();
        if (s_constraint.read.found && (s_constraint.read.kind == s_copied.kind))
        {
            written = setup ? constraint_pasted_setup(written) : (constraint_pasted_change() || written);
        }
    }
    editor->constraint_picked = picked;
    if (!setup && written)
    {
        // each change then takes its key in one step of undo
        editor->change_at = editor->at;
        s_constraint.serial += 1ULL;
        written = (editor->auto_key != 0) && skeleton_editor_visible_key(VIEW_DRAG_NONE);
        skeleton_editor_frame_read();
    }
    return written ? R2D_SKELETON_PASTE_WRITTEN : R2D_SKELETON_PASTE_TAKEN;
}

int r2d_skeleton_constraint_globaled(const R2dSkeletonEditorCfg *args)
{
    constraint_followed();
    if ((args->at >= s_constraint.row_count) || (g_skeleton_editor.mode != R2D_SKELETON_EDITOR_SETUP) ||
        ((s_constraint.rows[args->at]->flags & CONSTRAINT_GLOBAL) == 0u))
    {
        return 0;
    }
    const unsigned int own = s_constraint.rows[args->at]->value - REDDO2D_PHYSICS_INERTIA;
    const int on = s_constraint.read.values[REDDO2D_PHYSICS_INERTIA_GLOBAL + own] != 0.0;
    return skeleton_editor_line_word_put(g_skeleton_editor.key, s_constraint.read.line, s_global_words[own],
                                         on ? NULL : "true", VIEW_DRAG_NONE);
}
