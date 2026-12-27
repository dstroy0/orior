// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// skeleton_constraint_rule.h: the rows of the properties of each kind of constraint, as Spine gives them. A row is a
// name, a check, a number, a choice of words, or a button. The calls give the values of a constraint of the skeleton
// for the rows. Each call reads what its caller gives and holds no state (skeleton_constraint_rule.c)
#ifndef R2D_SKELETON_CONSTRAINT_RULE_H
#define R2D_SKELETON_CONSTRAINT_RULE_H
#include "../../../includes/reddo/reddo2d/pose.h"
#include "../../../includes/reddo/reddo2d/skeleton.h"
#include "skeleton_key_state.h"
#include "skeleton_number.h"
#include "skeleton_transform_grid.h"

typedef struct R2dSkeletonConstraintRuleCfg R2dSkeletonConstraintRuleCfg;

// The types of a row of the properties of a constraint. They are a name of a bone or a `slot`, a check, a number, a
// choice of words, and a button. Then come the button of Reset with its key button, Link sliders, and a check of the
// viewport, which the text does not hold. The most rows of a constraint follow, and the most words of a choice
#define R2D_SKELETON_CONSTRAINT_NAME 0u
#define R2D_SKELETON_CONSTRAINT_CHECK 1u
#define R2D_SKELETON_CONSTRAINT_NUMBER 2u
#define R2D_SKELETON_CONSTRAINT_WORDS 3u
#define R2D_SKELETON_CONSTRAINT_ACT 4u
#define R2D_SKELETON_CONSTRAINT_KEY 5u
#define R2D_SKELETON_CONSTRAINT_LINK 6u
#define R2D_SKELETON_CONSTRAINT_SWITCH 7u
// a line of the grid of a transform, whose value is one of REDDO2D_PROPERTY_*
#define R2D_SKELETON_CONSTRAINT_MAP 8u
#define R2D_SKELETON_CONSTRAINT_ROWS 34u
#define R2D_SKELETON_CONSTRAINT_CHOICES 4u

// the timelines of a constraint, from `mix` on, each with a bit
#define R2D_CONSTRAINT_TIMELINES (REDDO2D_TIMELINE_TIME - REDDO2D_TIMELINE_MIX + 1u)
// the bit of the reset of all the physics constraints, which is no timeline of one of them
#define R2D_CONSTRAINT_EVERY (1u << (R2D_CONSTRAINT_TIMELINES))
#define R2D_CONSTRAINT_BIT(timeline_) (1u << ((timeline_) - REDDO2D_TIMELINE_MIX))
// the most values of a key of a constraint, and the decimals of a number on show
#define R2D_CONSTRAINT_AMOUNTS 6u
#define R2D_CONSTRAINT_PLACES 10000.0
// the names of a constraint: its bones or its first bone, its second bone, and its target
#define R2D_CONSTRAINT_BONES 0u
#define R2D_CONSTRAINT_CHILD 1u
#define R2D_CONSTRAINT_TARGET 2u
#define R2D_CONSTRAINT_NAMES 3u
// the key buttons of Reset, that of the picked constraint and that of each physics constraint
#define R2D_CONSTRAINT_RESET_ONE 0u
#define R2D_CONSTRAINT_RESET_ALL 1u
// What is special to a row. It has the key button of its timeline. It shows for two bones alone, or for one bone alone.
// Its key stays in the statement at its default. The value after it takes its value where the statement leaves it out.
//
// It has the check Global, or it moves with Link sliders. Its scale goes by the mode of its value. Last, it stands
// beside the row before it
#define R2D_CONSTRAINT_BUTTON 1u
#define R2D_CONSTRAINT_PAIR 2u
#define R2D_CONSTRAINT_ALONE 4u
#define R2D_CONSTRAINT_KEPT 8u
#define R2D_CONSTRAINT_LEADS 16u
#define R2D_CONSTRAINT_GLOBAL 32u
#define R2D_CONSTRAINT_LINKED 64u
#define R2D_CONSTRAINT_MODAL 128u
#define R2D_CONSTRAINT_BESIDE 256u
// What is special to a row of a slider. It shows for a slider with no bone alone, or for one with a bone alone. Its
// number is a count of frames, and the statement has seconds. It has the first words of `property`, or the words after
// them.
//
// A change of it keeps the end of the range of the property. Last, it shows that end, and its key in the statement is
// `scale`
#define R2D_CONSTRAINT_FREED 512u
#define R2D_CONSTRAINT_BONED 1024u
#define R2D_CONSTRAINT_FRAMED 2048u
#define R2D_CONSTRAINT_PROPERTY 4096u
#define R2D_CONSTRAINT_LATER 8192u
#define R2D_CONSTRAINT_RANGED 16384u
#define R2D_CONSTRAINT_REACH 32768u
// the row has the words of `scaleY`, of an ik or of a physics constraint
#define R2D_CONSTRAINT_SCALED 65536u
// the words of `property` in each of its two rows
#define R2D_CONSTRAINT_PROPERTY_WORDS 3u

// the bytes of the word of a value in a statement, with its end
#define R2D_CONSTRAINT_WORD_BYTES 24u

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
} R2dSkeletonConstraintRule;

// The read of the constraint of the place `constraint`: whether the text has it, its kind, its line and the count of
// its bones. Then come its values, the timelines with a key at the frame on show, and its names. The lines of its
// bones and of its target follow, the offsets that Match gives, and the grid of a transform.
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
    char names[R2D_CONSTRAINT_NAMES][REDDO2D_CHAIN_BYTES];
    unsigned int bone_lines[REDDO2D_BONES];
    unsigned int target_line;
    double match[R2D_CONSTRAINT_AMOUNTS];
    R2dSkeletonTransformGrid grid;
    unsigned long long physics;
    unsigned long long reset;
    // the frames of a second
    double fps;
} R2dSkeletonConstraintRead;

// A row of the properties of a constraint on show: its label, its type and its text. `lit` is 1 for a check that is on,
// and for a choice it is the place of its word. `state` is the state of its key button, one of
// R2D_SKELETON_EDITOR_KEY_*.
//
// `global` is 0 for a row with no check Global, 1 for the check off, and 2 for it on. `locked` is 1 where the row takes
// no change, and `beside` where it shares the line of the row before it. `words` are those of a choice, EMBED_NULL past
// the last
typedef struct
{
    const char *label;
    unsigned int type;
    const char *text;
    unsigned int lit;
    unsigned int state;
    unsigned int global;
    int locked;
    int beside;
    // 1 for a name with a pencil, 2 for one with a pencil and a button that clears it, and else 0
    unsigned int edits;
    const char *const *words;
    // 1 for a name of a file that is not there
    unsigned int missing;
} R2dSkeletonConstraintRow;

// The properties of the picked constraint. A selected region or mesh gives the rows of its sequence there
// (skeleton_editor.c). There are 0 rows for each other selection. `grid` has the wires of a transform, and `grid_texts`
// the text of each of its numbers, empty for one with no wire. Both are EMBED_NULL for another constraint
typedef struct
{
    unsigned int rows;
    R2dSkeletonConstraintRow row[R2D_SKELETON_CONSTRAINT_ROWS];
    const R2dSkeletonTransformGrid *grid;
    const char (*grid_texts)[R2D_SKELETON_FIELD_BYTES];
} R2dSkeletonConstraintShown;

// The rules of the kind of the read into `rules_out`, a table of R2D_SKELETON_CONSTRAINT_ROWS, and their count. A rule
// for two bones, or for one bone, stays out where the constraint has the other count
unsigned int r2d_skeleton_constraint_rule_ruled(const R2dSkeletonConstraintRuleCfg *args);
// The first value of the timeline `timeline` of a constraint of the kind `kind`. The count of its values goes into
// `count_out`
unsigned int r2d_skeleton_constraint_rule_first(const R2dSkeletonConstraintRuleCfg *args);
// The constraint `constraint` of `skeleton_read` read at the place `place` of the timeline. With `animates` 1 the
// values are those of the pose, and the keys are those of `animation`. The constraint is one of the skeleton
R2dSkeletonConstraintRead r2d_skeleton_constraint_rule_read(const R2dSkeletonConstraintRuleCfg *args);
// The scale of `rule` from the text to the show. The spacing and the position of a path are a share of its length in
// the modes with a percent
double r2d_skeleton_constraint_rule_scale(const R2dSkeletonConstraintRuleCfg *args);
// The number on show of `rule`. It is the value of the text times the scale. For the end of the range of a slider
// it is the value of the property that gives the last frame
double r2d_skeleton_constraint_rule_number(const R2dSkeletonConstraintRuleCfg *args);
// The number `value` on show inside the bounds of `rule`, as the value of the text. The end of the range of a slider
// gives the seconds of each unit of the property
double r2d_skeleton_constraint_rule_bounded(const R2dSkeletonConstraintRuleCfg *args);
// 1 where `rule` takes no change. In setup mode, with `setup` 1, a key button alone takes none. In animate mode a rule
// takes a change where it has a timeline and `animates` is 1
int r2d_skeleton_constraint_rule_locked(const R2dSkeletonConstraintRuleCfg *args);
// the state of the key button of `rule`, one of R2D_SKELETON_EDITOR_KEY_*. `changed` has the timelines with a change
unsigned int r2d_skeleton_constraint_rule_state(const R2dSkeletonConstraintRuleCfg *args);
// the words on show of the choice `rule`, or those of the text where `text` is 1
const char *const *r2d_skeleton_constraint_rule_words(const R2dSkeletonConstraintRuleCfg *args);
// 1 where `rule` has a value of the constraint
int r2d_skeleton_constraint_rule_valued(const R2dSkeletonConstraintRuleCfg *args);
// The word of `value` in the statement into `text_out`, R2D_CONSTRAINT_WORD_BYTES bytes. 0 where the statement leaves
// the value out, as it is the default of `rule`
int r2d_skeleton_constraint_rule_worded(const R2dSkeletonConstraintRuleCfg *args);
// The value of each rule of `rules_read` into `values_out`, with `value` at the rule `at` and, with `links` 1, at each
// weight. The answer has a bit for each rule that the statement takes. A mix of y that the statement leaves out follows
// the mix of x. Thus a new mix of x takes the mix of y too. A new range of a slider takes its `scale` too
unsigned int r2d_skeleton_constraint_rule_linked(const R2dSkeletonConstraintRuleCfg *args);
// the offset that Match gives `rule`, with the decimals on show, into `values_out`. 0 for a rule with no offset
int r2d_skeleton_constraint_rule_offset(const R2dSkeletonConstraintRuleCfg *args);
// the key of the check Global of the value `at` of a physics constraint, from its inertia on
const char *r2d_skeleton_constraint_rule_global_word(const R2dSkeletonConstraintRuleCfg *args);

// The values `change` of each constraint put on `pose_out`, for each timeline with a bit in the word of the constraint
// of `changed_read`
void r2d_skeleton_constraint_rule_posed(const R2dSkeletonConstraintRuleCfg *args);

// The rows of the read `read_from` for the view, into `shown_out`. `texts` has the number of each of the `rules` rules,
// and `links` is Link sliders. `changed` has the timelines with a change, and `switches` a bit for each check of the
// viewport. `limited` is 1 where a spring of the constraint is at its limit. `named` is the name whose pencil takes the
// next press, R2D_CONSTRAINT_NAMES for none
void r2d_skeleton_constraint_rule_rowed(const R2dSkeletonConstraintRuleCfg *args);
// the values of the timelines of the bits `changed` of the read `read_from`, into `amounts_out`
void r2d_skeleton_constraint_rule_amounts(const R2dSkeletonConstraintRuleCfg *args);
// The copied values `copied` that a change can take put into the read `read_out` in animate mode. The answer has a bit
// for each timeline with a value that differs
unsigned int r2d_skeleton_constraint_rule_pasted(const R2dSkeletonConstraintRuleCfg *args);

struct R2dSkeletonConstraintRuleCfg
{
    const Reddo2dSkeleton *skeleton_read;
    const Reddo2dPose *pose_read;
    const R2dSkeletonConstraintRule *rule;
    const R2dSkeletonConstraintRead *read_from;
    const R2dSkeletonConstraintRule *const *rules_read;
    unsigned int rules;
    unsigned int constraint;
    unsigned int animation;
    unsigned int place;
    unsigned int kind;
    unsigned int timeline;
    unsigned int changed;
    unsigned int at;
    int animates;
    int setup;
    int text;
    int links;
    double value;
    const R2dSkeletonConstraintRule **rules_out;
    unsigned int *count_out;
    double *values_out;
    char *text_out;
    Reddo2dPose *pose_out;
    const unsigned int *changed_read;
    const float (*change)[REDDO2D_CONSTRAINT_VALUES];
    const char (*texts)[R2D_SKELETON_FIELD_BYTES];
    const char (*grid_texts)[R2D_SKELETON_FIELD_BYTES];
    unsigned int switches;
    unsigned int limited;
    unsigned int named;
    R2dSkeletonConstraintShown *shown_out;
    float *amounts_out;
    const double *copied;
    R2dSkeletonConstraintRead *read_out;
};

typedef struct
{
    unsigned int (*ruled)(const R2dSkeletonConstraintRuleCfg *args);
    unsigned int (*first)(const R2dSkeletonConstraintRuleCfg *args);
    R2dSkeletonConstraintRead (*read)(const R2dSkeletonConstraintRuleCfg *args);
    double (*scale)(const R2dSkeletonConstraintRuleCfg *args);
    double (*number)(const R2dSkeletonConstraintRuleCfg *args);
    double (*bounded)(const R2dSkeletonConstraintRuleCfg *args);
    int (*locked)(const R2dSkeletonConstraintRuleCfg *args);
    unsigned int (*state)(const R2dSkeletonConstraintRuleCfg *args);
    const char *const *(*words)(const R2dSkeletonConstraintRuleCfg *args);
    int (*valued)(const R2dSkeletonConstraintRuleCfg *args);
    int (*worded)(const R2dSkeletonConstraintRuleCfg *args);
    unsigned int (*linked)(const R2dSkeletonConstraintRuleCfg *args);
    int (*offset)(const R2dSkeletonConstraintRuleCfg *args);
    const char *(*global_word)(const R2dSkeletonConstraintRuleCfg *args);
    void (*posed)(const R2dSkeletonConstraintRuleCfg *args);
    void (*rowed)(const R2dSkeletonConstraintRuleCfg *args);
    void (*amounts)(const R2dSkeletonConstraintRuleCfg *args);
    unsigned int (*pasted)(const R2dSkeletonConstraintRuleCfg *args);
} R2dSkeletonConstraintRuleNs;
EMBED_TABLE_LAYOUT(R2dSkeletonConstraintRuleNs, ruled, first, read, scale, number, bounded, locked, state, words,
                   valued, worded, linked, offset, global_word, posed, rowed, amounts, pasted);
EMBED_TABLE_STORAGE R2dSkeletonConstraintRuleNs r2d_skeleton_constraint_rule EMBED_UNUSED = {
    .ruled = r2d_skeleton_constraint_rule_ruled,
    .first = r2d_skeleton_constraint_rule_first,
    .read = r2d_skeleton_constraint_rule_read,
    .scale = r2d_skeleton_constraint_rule_scale,
    .number = r2d_skeleton_constraint_rule_number,
    .bounded = r2d_skeleton_constraint_rule_bounded,
    .locked = r2d_skeleton_constraint_rule_locked,
    .state = r2d_skeleton_constraint_rule_state,
    .words = r2d_skeleton_constraint_rule_words,
    .valued = r2d_skeleton_constraint_rule_valued,
    .worded = r2d_skeleton_constraint_rule_worded,
    .linked = r2d_skeleton_constraint_rule_linked,
    .offset = r2d_skeleton_constraint_rule_offset,
    .global_word = r2d_skeleton_constraint_rule_global_word,
    .posed = r2d_skeleton_constraint_rule_posed,
    .rowed = r2d_skeleton_constraint_rule_rowed,
    .amounts = r2d_skeleton_constraint_rule_amounts,
    .pasted = r2d_skeleton_constraint_rule_pasted,
};

#endif
