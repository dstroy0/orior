// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// skeleton_animation.c: the statements of the second walk of a skeleton, the lines of its animations. A `time` gives
// the time and the curve of the keys after it. A key is a chain that chain.c reads against the sorted names of the
// skeleton and the rows of the timelines below. Then the timeline of its row reads the words in its brackets. The
// words after its brackets give its curve of its own (skeleton_curve.c)
#include "draw_order.h"

#include "cellularum_laboro/cellularum_laboro.h"
#include "memoria_operor/memoria_operor.h"
#include "skeleton_internal.h"

// The rows of the timelines, in the order of their verbs' bytes, which the check of the rows holds
#define SKELETON_TIMELINES 31u
static const Reddo2dVerbRow s_timelines[SKELETON_TIMELINES] = {{"alpha", REDDO2D_TIMELINE_ALPHA},
                                                               {"attachment", REDDO2D_TIMELINE_ATTACHMENT},
                                                               {"damping", REDDO2D_TIMELINE_DAMPING},
                                                               {"deform", REDDO2D_TIMELINE_DEFORM},
                                                               {"draworder", REDDO2D_TIMELINE_DRAWORDER},
                                                               {"gravity", REDDO2D_TIMELINE_GRAVITY},
                                                               {"inertia", REDDO2D_TIMELINE_INERTIA},
                                                               {"inherit", REDDO2D_TIMELINE_INHERIT},
                                                               {"mass", REDDO2D_TIMELINE_MASS},
                                                               {"mix", REDDO2D_TIMELINE_MIX},
                                                               {"position", REDDO2D_TIMELINE_POSITION},
                                                               {"reset", REDDO2D_TIMELINE_RESET},
                                                               {"rgb", REDDO2D_TIMELINE_RGB},
                                                               {"rgb2", REDDO2D_TIMELINE_RGB2},
                                                               {"rgba", REDDO2D_TIMELINE_RGBA},
                                                               {"rgba2", REDDO2D_TIMELINE_RGBA2},
                                                               {"rotate", REDDO2D_TIMELINE_ROTATE},
                                                               {"scale", REDDO2D_TIMELINE_SCALE},
                                                               {"scalex", REDDO2D_TIMELINE_SCALE_X},
                                                               {"scaley", REDDO2D_TIMELINE_SCALE_Y},
                                                               {"sequence", REDDO2D_TIMELINE_SEQUENCE},
                                                               {"shear", REDDO2D_TIMELINE_SHEAR},
                                                               {"shearx", REDDO2D_TIMELINE_SHEAR_X},
                                                               {"sheary", REDDO2D_TIMELINE_SHEAR_Y},
                                                               {"spacing", REDDO2D_TIMELINE_SPACING},
                                                               {"strength", REDDO2D_TIMELINE_STRENGTH},
                                                               {"time", REDDO2D_TIMELINE_TIME},
                                                               {"translate", REDDO2D_TIMELINE_TRANSLATE},
                                                               {"translatex", REDDO2D_TIMELINE_TRANSLATE_X},
                                                               {"translatey", REDDO2D_TIMELINE_TRANSLATE_Y},
                                                               {"wind", REDDO2D_TIMELINE_WIND}};

// How a timeline reads its words. It reads one turn, two numbers, one number, a word of `inherit`, or a name or none.
// Or it reads a color, a dark color, a color and a dark color, or two dark colors. Then come a place in the draw
// order, the mixes of a constraint, and no word. Last are a mesh and its offset, and an attachment with the mode, the
// image and the seconds of its sequence
#define SKELETON_TURN 0u
#define SKELETON_TWO 1u
#define SKELETON_ONE 2u
#define SKELETON_INHERIT 3u
#define SKELETON_ATTACH 4u
#define SKELETON_RGBA 5u
#define SKELETON_RGB 6u
#define SKELETON_RGBA2 7u
#define SKELETON_RGB2 8u
#define SKELETON_ORDER 9u
#define SKELETON_MIXES 10u
#define SKELETON_NOTHING 11u
#define SKELETON_DEFORM 12u
#define SKELETON_SEQUENCE 13u

// The rule of a timeline: the kind of the name that it takes, and the kinds of a constraint as bits. Then the read of
// its words, and the unit that its words can begin with
typedef struct
{
    unsigned char kind;
    unsigned char constraints;
    unsigned char read;
    unsigned char unit;
} SkeletonTimeline;

#define SKELETON_IK_BIT (1u << REDDO2D_CONSTRAINT_IK)
#define SKELETON_TRANSFORM_BIT (1u << REDDO2D_CONSTRAINT_TRANSFORM)
#define SKELETON_PATH_BIT (1u << REDDO2D_CONSTRAINT_PATH)
#define SKELETON_PHYSICS_BIT (1u << REDDO2D_CONSTRAINT_PHYSICS)
#define SKELETON_SLIDER_BIT (1u << REDDO2D_CONSTRAINT_SLIDER)

// the rules of the timelines, in the order of their codes
static const SkeletonTimeline s_rules[REDDO2D_TIMELINE_EVENT] = {
    {REDDO2D_SKELETON_BONE, 0u, SKELETON_TURN, REDDO2D_UNIT_DEG},
    {REDDO2D_SKELETON_BONE, 0u, SKELETON_TWO, REDDO2D_UNIT_PX},
    {REDDO2D_SKELETON_BONE, 0u, SKELETON_ONE, REDDO2D_UNIT_PX},
    {REDDO2D_SKELETON_BONE, 0u, SKELETON_ONE, REDDO2D_UNIT_PX},
    {REDDO2D_SKELETON_BONE, 0u, SKELETON_TWO, REDDO2D_UNIT_NONE},
    {REDDO2D_SKELETON_BONE, 0u, SKELETON_ONE, REDDO2D_UNIT_NONE},
    {REDDO2D_SKELETON_BONE, 0u, SKELETON_ONE, REDDO2D_UNIT_NONE},
    {REDDO2D_SKELETON_BONE, 0u, SKELETON_TWO, REDDO2D_UNIT_DEG},
    {REDDO2D_SKELETON_BONE, 0u, SKELETON_ONE, REDDO2D_UNIT_DEG},
    {REDDO2D_SKELETON_BONE, 0u, SKELETON_ONE, REDDO2D_UNIT_DEG},
    {REDDO2D_SKELETON_BONE, 0u, SKELETON_INHERIT, REDDO2D_UNIT_NONE},
    {REDDO2D_SKELETON_SLOT, 0u, SKELETON_ATTACH, REDDO2D_UNIT_NONE},
    {REDDO2D_SKELETON_SLOT, 0u, SKELETON_RGBA, REDDO2D_UNIT_NONE},
    {REDDO2D_SKELETON_SLOT, 0u, SKELETON_RGB, REDDO2D_UNIT_NONE},
    {REDDO2D_SKELETON_SLOT, 0u, SKELETON_ONE, REDDO2D_UNIT_NONE},
    {REDDO2D_SKELETON_SLOT, 0u, SKELETON_RGBA2, REDDO2D_UNIT_NONE},
    {REDDO2D_SKELETON_SLOT, 0u, SKELETON_RGB2, REDDO2D_UNIT_NONE},
    {REDDO2D_SKELETON_SLOT, 0u, SKELETON_ORDER, REDDO2D_UNIT_NONE},
    {REDDO2D_SKELETON_CONSTRAINT,
     SKELETON_IK_BIT | SKELETON_TRANSFORM_BIT | SKELETON_PATH_BIT | SKELETON_PHYSICS_BIT | SKELETON_SLIDER_BIT,
     SKELETON_MIXES, REDDO2D_UNIT_NONE},
    {REDDO2D_SKELETON_CONSTRAINT, SKELETON_PATH_BIT, SKELETON_ONE, REDDO2D_UNIT_NONE},
    {REDDO2D_SKELETON_CONSTRAINT, SKELETON_PATH_BIT, SKELETON_ONE, REDDO2D_UNIT_NONE},
    {REDDO2D_SKELETON_CONSTRAINT, SKELETON_PHYSICS_BIT, SKELETON_ONE, REDDO2D_UNIT_NONE},
    {REDDO2D_SKELETON_CONSTRAINT, SKELETON_PHYSICS_BIT, SKELETON_ONE, REDDO2D_UNIT_NONE},
    {REDDO2D_SKELETON_CONSTRAINT, SKELETON_PHYSICS_BIT, SKELETON_ONE, REDDO2D_UNIT_NONE},
    {REDDO2D_SKELETON_CONSTRAINT, SKELETON_PHYSICS_BIT, SKELETON_ONE, REDDO2D_UNIT_NONE},
    {REDDO2D_SKELETON_CONSTRAINT, SKELETON_PHYSICS_BIT, SKELETON_ONE, REDDO2D_UNIT_NONE},
    {REDDO2D_SKELETON_CONSTRAINT, SKELETON_PHYSICS_BIT, SKELETON_ONE, REDDO2D_UNIT_NONE},
    {REDDO2D_SKELETON_CONSTRAINT, SKELETON_PHYSICS_BIT, SKELETON_NOTHING, REDDO2D_UNIT_NONE},
    {REDDO2D_SKELETON_CONSTRAINT, SKELETON_SLIDER_BIT, SKELETON_ONE, REDDO2D_UNIT_NONE},
    {REDDO2D_SKELETON_SLOT, 0u, SKELETON_DEFORM, REDDO2D_UNIT_NONE},
    {REDDO2D_SKELETON_SLOT, 0u, SKELETON_SEQUENCE, REDDO2D_UNIT_NONE}};

// The mixes of each kind of constraint: the place of the first in the row of the constraint, and their count. A key of
// a mix gives them in that order, and a mix that it leaves out takes the value of the constraint
static const unsigned int s_mix_first[REDDO2D_CONSTRAINT_KINDS] = {
    REDDO2D_IK_MIX, REDDO2D_TRANSFORM_MIX_ROTATE, REDDO2D_PATH_MIX_ROTATE, REDDO2D_PHYSICS_MIX, REDDO2D_SLIDER_MIX};
static const unsigned int s_mix_count[REDDO2D_CONSTRAINT_KINDS] = {5u, 6u, 3u, 1u, 1u};

// a word of the arguments of a chain as a word of a statement
static StatementWord skeleton_argument(const Reddo2dChain *chain, unsigned int at)
{
    // an argument is below REDDO2D_CHAIN_BYTES bytes
    return (StatementWord){.text = chain->argument[at],
                           .length = (unsigned int)EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = chain->argument[at],
                                                              .cap = REDDO2D_CHAIN_BYTES)};
}

// A new key of the open animation at the open time, with its line. EMBED_NULL where the table has no room
static Reddo2dKey *skeleton_key_put(SkeletonRead *read)
{
    Reddo2dSkeleton *const skeleton = read->skeleton;
    if (skeleton->count.keys == skeleton->room.keys)
    {
        return EMBED_NULL;
    }
    Reddo2dKey *const key = &skeleton->keys[skeleton->count.keys];
    EMBED_CALL(memor.set, MemoriaCfg, .dst = key, .val = 0, .bytes = EMBED_SIZEOF(*key));
    key->time = read->time;
    key->curve = read->curve;
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = key->bezier, .src = read->bezier, .bytes = EMBED_SIZEOF(key->bezier));
    key->line = read->line;
    Reddo2dAnimation *const animation = &skeleton->animations[read->animation];
    animation->first_key = (animation->keys == 0u) ? skeleton->count.keys : animation->first_key;
    animation->keys += 1u;
    animation->duration = read->time;
    skeleton->count.keys += 1u;
    return key;
}

// A `time`, with its curve. The answer is REDDO2D_READ, or a refusal
static unsigned int skeleton_time_read(SkeletonRead *read, const StatementWord *words, unsigned int count)
{
    double time = 0.0;
    unsigned int curve = REDDO2D_CURVE_LINEAR;
    if ((count != 2u) && (count != 4u) && (count != 8u))
    {
        return REDDO2D_WORD_COUNT;
    }
    unsigned int answer = statement_number(words[1], &time);
    answer =
        ((answer == REDDO2D_READ) && (count > 2u) && !statement_word_is(words[2], "curve")) ? REDDO2D_UNKNOWN : answer;
    answer = ((answer == REDDO2D_READ) && (count > 2u))
                 ? statement_code(words[3], &skeleton_words()[SKELETON_WORDS_CURVE], &curve)
                 : answer;
    if (answer != REDDO2D_READ)
    {
        return answer;
    }
    if ((count == 8u) != (curve == REDDO2D_CURVE_BEZIER))
    {
        return REDDO2D_WORD_COUNT;
    }
    if ((time < 0.0) || (read->timed && (time <= read->time)))
    {
        return REDDO2D_RANGE;
    }
    float bezier[4] = {0.0f, 0.0f, 1.0f, 1.0f};
    for (unsigned int at = 0u; (curve == REDDO2D_CURVE_BEZIER) && (at < 4u); at += 1u)
    {
        double value = 0.0;
        if (statement_number(words[at + 4u], &value) != REDDO2D_READ)
        {
            return REDDO2D_NUMBER;
        }
        // the x of a handle lies across the time of the step
        if (((at % 2u) == 0u) && ((value < 0.0) || (value > 1.0)))
        {
            return REDDO2D_RANGE;
        }
        bezier[at] = (float)value;
    }
    read->timed = 1;
    read->time = time;
    read->curve = curve;
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = read->bezier, .src = bezier, .bytes = EMBED_SIZEOF(bezier));
    return REDDO2D_READ;
}

// A key of an event at the open time, with its keys. The answer is REDDO2D_READ, or a refusal
static unsigned int skeleton_event_key(SkeletonRead *read, const StatementWord *words, unsigned int count)
{
    const Reddo2dSkeleton *const skeleton = read->skeleton;
    char name[REDDO2D_CHAIN_BYTES];
    unsigned int answer = (count < 2u) ? REDDO2D_WORD_COUNT : statement_name_set(name, words[1]);
    if (answer != REDDO2D_READ)
    {
        return answer;
    }
    const unsigned int place = EMBED_CALL(reddo2d_skeleton.found, Reddo2dSkeletonCfg, .skeleton_read = skeleton,
                                          .name = name, .scopes = REDDO2D_SCOPE_BIT(REDDO2D_SCOPE_EVENT));
    if ((place == REDDO2D_NONE) || (REDDO2D_SKELETON_KIND(place) != REDDO2D_SKELETON_EVENT))
    {
        return REDDO2D_NAME_UNKNOWN;
    }
    Reddo2dKey *const key = skeleton_key_put(read);
    if (key == EMBED_NULL)
    {
        return REDDO2D_TABLE_FULL;
    }
    key->target = place;
    key->timeline = REDDO2D_TIMELINE_EVENT;
    const Reddo2dEvent *const event = &skeleton->events[REDDO2D_SKELETON_INDEX(place)];
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = key->value, .src = event->value, .bytes = EMBED_SIZEOF(event->value));
    const StatementRecord record = {.keys = skeleton_rules(SKELETON_RULES_KEYED)->keys,
                                    .keys_count = skeleton_rules(SKELETON_RULES_KEYED)->count,
                                    .value = key->value,
                                    .given = &key->given,
                                    .text = key->text};
    answer = statement_keys_read(read->text, skeleton_words(), words + 2u, count - 2u, &record);
    return answer;
}

// A key of a folder of the draw order at the open time. The words are the slots of the folder, and the first one draws
// behind the others. The answer is REDDO2D_READ, or a refusal
static unsigned int skeleton_folder_key(SkeletonRead *read, const StatementWord *words, unsigned int count)
{
    const Reddo2dSkeleton *const skeleton = read->skeleton;
    if (count < 2u)
    {
        return REDDO2D_WORD_COUNT;
    }
    if ((count - 1u) > REDDO2D_SLOTS)
    {
        return REDDO2D_TWICE;
    }
    Reddo2dKey *const key = skeleton_key_put(read);
    if (key == EMBED_NULL)
    {
        return REDDO2D_TABLE_FULL;
    }
    key->timeline = REDDO2D_TIMELINE_FOLDER;
    key->value[REDDO2D_FOLDER_COUNT] = (double)(count - 1u);
    for (unsigned int at = 1u; at < count; at += 1u)
    {
        char name[REDDO2D_CHAIN_BYTES];
        const unsigned int answer = statement_name_set(name, words[at]);
        const unsigned int place =
            (answer == REDDO2D_READ) ? EMBED_CALL(reddo2d_skeleton.found, Reddo2dSkeletonCfg, .skeleton_read = skeleton,
                                                  .name = name, .scopes = REDDO2D_SCOPE_BIT(REDDO2D_SCOPE_CHAIN))
                                     : REDDO2D_NONE;
        if ((place == REDDO2D_NONE) || (REDDO2D_SKELETON_KIND(place) != REDDO2D_SKELETON_SLOT))
        {
            return (answer != REDDO2D_READ) ? answer : REDDO2D_NAME_UNKNOWN;
        }
        // the place of a `slot` is below REDDO2D_SLOTS, which one byte holds
        key->name[at - 1u] = (char)(unsigned char)REDDO2D_SKELETON_INDEX(place);
    }
    return draw_order_folder_made(key) ? REDDO2D_READ : REDDO2D_TWICE;
}

// The mixes of a constraint key into `values`, each word of the chain in its order. A mix that the chain leaves out
// takes the value of the constraint. The answer is REDDO2D_READ, or a refusal
static unsigned int skeleton_mixes_read(const Reddo2dSkeleton *skeleton, const Reddo2dChain *chain, unsigned int place,
                                        double *values)
{
    const int every = REDDO2D_SKELETON_KIND(place) == REDDO2D_SKELETON_EVERY;
    const Reddo2dConstraint *const constraint =
        every ? EMBED_NULL : &skeleton->constraints[REDDO2D_SKELETON_INDEX(place)];
    const unsigned int kind = every ? REDDO2D_CONSTRAINT_PHYSICS : constraint->kind;
    const unsigned int first = s_mix_first[kind];
    const unsigned int count = s_mix_count[kind];
    if ((chain->arguments == 0u) || (chain->arguments > count))
    {
        return REDDO2D_WORD_COUNT;
    }
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        // a physics constraint has one mix, and the check above holds its word
        values[at] = every ? 0.0 : constraint->value[first + at];
        // the bend, the compress and the stretch of an ik are truths
        const int truth = (kind == REDDO2D_CONSTRAINT_IK) && (at >= 2u);
        const StatementWord word = skeleton_argument(chain, at);
        const unsigned int answer = (at >= chain->arguments) ? REDDO2D_READ
                                    : truth                  ? statement_truth(word, &values[at])
                                                             : statement_number(word, &values[at]);
        if (answer != REDDO2D_READ)
        {
            return answer;
        }
    }
    return REDDO2D_READ;
}

// The attachment of a key: its name is the first word of the chain, then `skin` and the skin of the attachment can
// follow. The place of the word after them goes into `at_out`. The answer is REDDO2D_READ, or a refusal
static unsigned int skeleton_key_attached(const SkeletonRead *read, const Reddo2dChain *chain, Reddo2dKey *key,
                                          unsigned int *at_out)
{
    const unsigned int answer = statement_name_set(key->name, skeleton_argument(chain, 0u));
    const int skinned = (chain->arguments > 2u) && statement_word_is(skeleton_argument(chain, 1u), "skin");
    const unsigned int found =
        EMBED_CALL(reddo2d_skeleton.found, Reddo2dSkeletonCfg, .skeleton_read = read->skeleton,
                   .name = skinned ? chain->argument[2] : "default", .scopes = REDDO2D_SCOPE_BIT(REDDO2D_SCOPE_SKIN));
    *at_out = skinned ? 3u : 1u;
    if ((found == REDDO2D_NONE) || (REDDO2D_SKELETON_KIND(found) != REDDO2D_SKELETON_SKIN))
    {
        return REDDO2D_NAME_UNKNOWN;
    }
    key->skin = REDDO2D_SKELETON_INDEX(found);
    return answer;
}

// The words of a sequence key. The name of its attachment comes first, then `skin` and the skin of the attachment. Then
// come its mode, the place of its first image, and the seconds of each image. The image and the seconds are 0 where the
// key gives none, and each mode but `hold` needs its seconds. The answer is REDDO2D_READ, or a refusal
static unsigned int skeleton_sequence_key(const SkeletonRead *read, const Reddo2dChain *chain, Reddo2dKey *key)
{
    unsigned int at = 0u;
    if (chain->arguments < 2u)
    {
        return REDDO2D_WORD_COUNT;
    }
    unsigned int answer = skeleton_key_attached(read, chain, key, &at);
    if ((answer == REDDO2D_READ) && ((chain->arguments <= at) || (chain->arguments > (at + 3u))))
    {
        return REDDO2D_WORD_COUNT;
    }
    unsigned int mode = REDDO2D_SEQUENCE_HOLD;
    answer = (answer == REDDO2D_READ)
                 ? statement_code(skeleton_argument(chain, at), &skeleton_words()[SKELETON_WORDS_SEQUENCE], &mode)
                 : answer;
    key->value[REDDO2D_SEQUENCE_MODE] = (double)mode;
    for (unsigned int word = at + 1u; (answer == REDDO2D_READ) && (word < chain->arguments); word += 1u)
    {
        answer = statement_number(skeleton_argument(chain, word), &key->value[REDDO2D_SEQUENCE_INDEX + word - at - 1u]);
    }
    if (answer != REDDO2D_READ)
    {
        return answer;
    }
    const double index = key->value[REDDO2D_SEQUENCE_INDEX];
    const double delay = key->value[REDDO2D_SEQUENCE_DELAY];
    // the bounds come first, and an index inside them lies inside an unsigned int
    const int placed =
        (index >= 0.0) && (index < (double)REDDO2D_SEQUENCE_IMAGES) && (index == (double)(unsigned int)index);
    const int timed = (delay > 0.0) || ((mode == REDDO2D_SEQUENCE_HOLD) && (delay == 0.0));
    return (placed && timed) ? REDDO2D_READ : REDDO2D_RANGE;
}

// The words of a deform key. The name of its mesh comes first, then `skin` and the skin of the mesh. Then come `offset`
// and the place of its first offset. The skin is `default` where the key gives none. The sort of the names comes before
// the read of the keys, and so the skin has its place here. The offsets come on the lines of `vertices` after the key.
//
// The answer is REDDO2D_READ, or a refusal
static unsigned int skeleton_deform_read(const SkeletonRead *read, const Reddo2dChain *chain, Reddo2dKey *key)
{
    if ((chain->arguments != 1u) && (chain->arguments != 3u) && (chain->arguments != 5u))
    {
        return REDDO2D_WORD_COUNT;
    }
    unsigned int at = 0u;
    unsigned int answer = skeleton_key_attached(read, chain, key, &at);
    if ((answer == REDDO2D_READ) && (chain->arguments > at))
    {
        answer = statement_word_is(skeleton_argument(chain, at), "offset")
                     ? statement_number(skeleton_argument(chain, at + 1u), &key->value[REDDO2D_DEFORM_OFFSET])
                     : REDDO2D_UNKNOWN;
    }
    const double offset = key->value[REDDO2D_DEFORM_OFFSET];
    if ((answer == REDDO2D_READ) &&
        ((offset < 0.0) || (offset > (double)REDDO2D_FILE_BYTES) || (offset != (double)(unsigned int)offset)))
    {
        return REDDO2D_RANGE;
    }
    key->value[REDDO2D_DEFORM_FIRST] = (double)read->skeleton->count.numbers;
    key->value[REDDO2D_DEFORM_COUNT] = 0.0;
    return answer;
}

// The words of a chain read by the rule of its timeline into the key. The answer is REDDO2D_READ, or a refusal
static unsigned int skeleton_values_read(const SkeletonRead *read, const Reddo2dChain *chain, Reddo2dKey *key)
{
    const SkeletonTimeline *const rule = &s_rules[key->timeline];
    static const unsigned int counts[] = {1u, 2u, 1u, 1u, 0u, 1u, 1u, 2u, 2u, 1u, 0u, 0u, 0u, 0u};
    // a chain gives no unit, the unit of its timeline, or radians for a turn
    const int unit_fits = (chain->unit == REDDO2D_UNIT_NONE) ||
                          ((rule->unit != REDDO2D_UNIT_NONE) && (chain->unit == rule->unit)) ||
                          ((rule->read == SKELETON_TURN) && (chain->unit == REDDO2D_UNIT_RAD));
    if (!unit_fits)
    {
        return REDDO2D_UNKNOWN;
    }
    if (rule->read == SKELETON_DEFORM)
    {
        return skeleton_deform_read(read, chain, key);
    }
    if (rule->read == SKELETON_SEQUENCE)
    {
        return skeleton_sequence_key(read, chain, key);
    }
    if ((rule->read == SKELETON_MIXES) || (rule->read == SKELETON_ATTACH))
    {
        if (rule->read == SKELETON_MIXES)
        {
            // the words of a chain are far below the bits of an unsigned int
            key->given = (1u << chain->arguments) - 1u;
            return skeleton_mixes_read(read->skeleton, chain, key->target, key->value);
        }
        return (chain->arguments > 1u)    ? REDDO2D_WORD_COUNT
               : (chain->arguments == 0u) ? REDDO2D_READ
                                          : statement_name_set(key->name, skeleton_argument(chain, 0u));
    }
    if (chain->arguments != counts[rule->read])
    {
        return REDDO2D_WORD_COUNT;
    }
    unsigned int answer = REDDO2D_READ;
    unsigned int code = 0u;
    switch (rule->read)
    {
    case SKELETON_INHERIT:
        answer = statement_code(skeleton_argument(chain, 0u), &skeleton_words()[SKELETON_WORDS_INHERIT], &code);
        key->value[0] = (double)code;
        return answer;
    case SKELETON_RGBA:
    case SKELETON_RGBA2:
        answer = statement_color(skeleton_argument(chain, 0u), 8u, &key->value[0]);
        return ((answer == REDDO2D_READ) && (rule->read == SKELETON_RGBA2))
                   ? statement_color(skeleton_argument(chain, 1u), 6u, &key->value[1])
                   : answer;
    case SKELETON_RGB:
    case SKELETON_RGB2:
        answer = statement_color(skeleton_argument(chain, 0u), 6u, &key->value[0]);
        return ((answer == REDDO2D_READ) && (rule->read == SKELETON_RGB2))
                   ? statement_color(skeleton_argument(chain, 1u), 6u, &key->value[1])
                   : answer;
    default:
        break;
    }
    for (unsigned int at = 0u; (answer == REDDO2D_READ) && (at < chain->arguments); at += 1u)
    {
        answer = statement_number(skeleton_argument(chain, at), &key->value[at]);
    }
    if (answer != REDDO2D_READ)
    {
        return answer;
    }
    // a turn in radians goes as degrees, and a place in the draw order is whole
    key->value[0] =
        (chain->unit == REDDO2D_UNIT_RAD) ? (key->value[0] * (180.0 / 3.14159265358979323846)) : key->value[0];
    const int alpha = key->timeline == REDDO2D_TIMELINE_ALPHA;
    const int whole = (rule->read != SKELETON_ORDER) || (key->value[0] == (double)(long long)key->value[0]);
    return (!whole || (alpha && ((key->value[0] < 0.0) || (key->value[0] > 1.0)))) ? REDDO2D_RANGE : REDDO2D_READ;
}

// The place of the thing that the key `line` is about, for the timeline `timeline`. The answer is REDDO2D_READ with the
// place in `place_out`, REDDO2D_NAME_UNKNOWN where nothing has the name, or REDDO2D_UNKNOWN where the timeline is not
// one of the thing. It is REDDO2D_TWICE where the name alone names two constraints with that timeline. The word
// `physics` with no name is each physics constraint whose value is global
static unsigned int skeleton_key_named(const Reddo2dSkeleton *skeleton, const SkeletonKeyLine *line,
                                       unsigned int timeline, unsigned int *place_out)
{
    const SkeletonTimeline *const rule = &s_rules[timeline];
    const int constrained = rule->kind == REDDO2D_SKELETON_CONSTRAINT;
    const int every = constrained && (line->kind == REDDO2D_CONSTRAINT_PHYSICS) && (line->name[0] == '\0') &&
                      ((rule->constraints & SKELETON_PHYSICS_BIT) != 0u);
    if (every)
    {
        *place_out = REDDO2D_SKELETON_GLOBAL(timeline);
        return REDDO2D_READ;
    }
    const unsigned int own = (line->kind != REDDO2D_NONE) ? REDDO2D_SCOPE_BIT(line->kind) : ~0u;
    unsigned int kinds = 0u;
    *place_out = REDDO2D_NONE;
    for (unsigned int kind = 0u; constrained && (kind < REDDO2D_CONSTRAINT_KINDS); kind += 1u)
    {
        const unsigned int found =
            ((rule->constraints & own & REDDO2D_SCOPE_BIT(kind)) != 0u)
                ? EMBED_CALL(reddo2d_skeleton.found, Reddo2dSkeletonCfg, .skeleton_read = skeleton, .name = line->name,
                             .scopes = REDDO2D_SCOPE_BIT(REDDO2D_SCOPE_CONSTRAINT(kind)))
                : REDDO2D_NONE;
        *place_out = (found != REDDO2D_NONE) ? found : *place_out;
        kinds += (found != REDDO2D_NONE) ? 1u : 0u;
    }
    if (!constrained && (line->kind == REDDO2D_NONE))
    {
        const unsigned int found = EMBED_CALL(reddo2d_skeleton.found, Reddo2dSkeletonCfg, .skeleton_read = skeleton,
                                              .name = line->name, .scopes = REDDO2D_SCOPE_BIT(REDDO2D_SCOPE_CHAIN));
        const int fits = (found != REDDO2D_NONE) && (REDDO2D_SKELETON_KIND(found) == rule->kind);
        *place_out = fits ? found : REDDO2D_NONE;
        kinds = fits ? 1u : 0u;
    }
    if (kinds != 0u)
    {
        return (kinds == 1u) ? REDDO2D_READ : REDDO2D_TWICE;
    }
    const unsigned int other =
        EMBED_CALL(reddo2d_skeleton.found, Reddo2dSkeletonCfg, .skeleton_read = skeleton, .name = line->name,
                   .scopes = REDDO2D_SCOPE_BIT(REDDO2D_SCOPE_CHAIN) | REDDO2D_SCOPE_CONSTRAINTS);
    return (other != REDDO2D_NONE) ? REDDO2D_UNKNOWN : REDDO2D_NAME_UNKNOWN;
}

unsigned int skeleton_key_target(const Reddo2dSkeleton *skeleton, const SkeletonKeyLine *line)
{
    const char *const open = EMBED_CALL(cellul.chr, CatenaFinitaCfg, .src = line->verb, .cap = line->rest, .byte = '(');
    // the bracket lies inside the statement
    const unsigned int length = (open != EMBED_NULL) ? (unsigned int)(open - line->verb) : line->rest;
    Reddo2dChain chain;
    unsigned int place = REDDO2D_NONE;
    const int read =
        EMBED_CALL(reddo2d_chain.read, Reddo2dChainCfg, .text = line->verb, .length = length, .verbs = s_timelines,
                   .verbs_count = SKELETON_TIMELINES, .chain_out = &chain) == REDDO2D_READ;
    return (read && (skeleton_key_named(skeleton, line, chain.verb, &place) == REDDO2D_READ)) ? place : REDDO2D_NONE;
}

// A key of a timeline: the start of the line, and then the words in its brackets. The words after its brackets give its
// own curve. The answer is REDDO2D_READ, or a refusal
static unsigned int skeleton_chain_key(SkeletonRead *read, const StatementWord *words, unsigned int count,
                                       const char *line, unsigned int whole)
{
    const Reddo2dSkeleton *const skeleton = read->skeleton;
    SkeletonKeyLine own;
    unsigned int answer = skeleton_key_line(line, whole, &own);
    if (answer != REDDO2D_READ)
    {
        return answer;
    }
    const char *const close =
        EMBED_CALL(cellul.chr_last, CatenaFinitaCfg, .src = own.verb, .cap = own.rest, .byte = ')');
    const char *const end = (close != EMBED_NULL) ? (close + 1) : (own.verb + own.rest);
    unsigned int tail = count;
    for (unsigned int at = count; at > 0u; at -= 1u)
    {
        tail = (words[at - 1u].text >= end) ? (at - 1u) : tail;
    }
    Reddo2dChain chain;
    // the end of the brackets lies inside the line
    answer = EMBED_CALL(reddo2d_chain.read, Reddo2dChainCfg, .text = own.verb, .length = (unsigned int)(end - own.verb),
                        .verbs = s_timelines, .verbs_count = SKELETON_TIMELINES, .chain_out = &chain);
    answer = (answer == REDDO2D_READ) ? skeleton_key_named(skeleton, &own, chain.verb, &chain.name) : answer;
    if (answer != REDDO2D_READ)
    {
        return answer;
    }
    Reddo2dKey *const key = skeleton_key_put(read);
    if (key == EMBED_NULL)
    {
        return REDDO2D_TABLE_FULL;
    }
    key->target = chain.name;
    key->timeline = chain.verb;
    answer = skeleton_values_read(read, &chain, key);
    answer = ((answer == REDDO2D_READ) && (tail < count)) ? skeleton_curve_read(read, key, words + tail, count - tail)
                                                          : answer;
    // the key lies in the table of keys, whose count fits an unsigned int
    read->deform = (chain.verb == REDDO2D_TIMELINE_DEFORM) ? (unsigned int)(key - skeleton->keys) : REDDO2D_NONE;
    return answer;
}

// The offsets of a line of `vertices` added to the deform key of the line before. The answer is REDDO2D_READ, or a
// refusal
static unsigned int skeleton_offsets_read(SkeletonRead *read, const StatementWord *words, unsigned int count)
{
    Reddo2dSkeleton *const skeleton = read->skeleton;
    if (read->deform == REDDO2D_NONE)
    {
        return REDDO2D_UNKNOWN;
    }
    double *const value = skeleton->keys[read->deform].value;
    for (unsigned int at = 1u; at < count; at += 1u)
    {
        double number = 0.0;
        if (statement_number(words[at], &number) != REDDO2D_READ)
        {
            return REDDO2D_NUMBER;
        }
        if (skeleton->count.numbers == skeleton->room.numbers)
        {
            return REDDO2D_TABLE_FULL;
        }
        skeleton->numbers[skeleton->count.numbers] = (float)number;
        skeleton->count.numbers += 1u;
        value[REDDO2D_DEFORM_COUNT] += 1.0;
    }
    return (count < 2u) ? REDDO2D_WORD_COUNT : REDDO2D_READ;
}

unsigned int skeleton_animation_read(SkeletonRead *read, const StatementWord *words, unsigned int count,
                                     const char *line, unsigned int length)
{
    if (statement_word_is(words[0], "vertices"))
    {
        return skeleton_offsets_read(read, words, count);
    }
    read->deform = REDDO2D_NONE;
    if (statement_word_is(words[0], "time"))
    {
        return skeleton_time_read(read, words, count);
    }
    if (!read->timed)
    {
        return REDDO2D_NO_HEAD;
    }
    if (statement_word_is(words[0], "draworder"))
    {
        return skeleton_folder_key(read, words, count);
    }
    return statement_word_is(words[0], "event") ? skeleton_event_key(read, words, count)
                                                : skeleton_chain_key(read, words, count, line, length);
}

void skeleton_keys_filled(Reddo2dSkeleton *skeleton, unsigned int place)
{
    const unsigned int index = REDDO2D_SKELETON_INDEX(place);
    const int event = REDDO2D_SKELETON_KIND(place) == REDDO2D_SKELETON_EVENT;
    const unsigned int kind = event ? 0u : skeleton->constraints[index].kind;
    const double *const from =
        event ? skeleton->events[index].value : &skeleton->constraints[index].value[s_mix_first[kind]];
    const unsigned int count = event ? REDDO2D_EVENT_VALUES : s_mix_count[kind];
    const unsigned int timeline = event ? REDDO2D_TIMELINE_EVENT : REDDO2D_TIMELINE_MIX;
    for (unsigned int at = 0u; at < skeleton->count.keys; at += 1u)
    {
        Reddo2dKey *const key = &skeleton->keys[at];
        const int own = (key->target == place) && (key->timeline == timeline);
        for (unsigned int value = 0u; own && (value < count); value += 1u)
        {
            key->value[value] = ((key->given & (1u << value)) != 0u) ? key->value[value] : from[value];
        }
    }
}

int skeleton_timelines_sorted(void)
{
    return EMBED_CALL(reddo2d_chain.verbs_sorted, Reddo2dChainCfg, .verbs = s_timelines,
                      .verbs_count = SKELETON_TIMELINES);
}

const char *reddo2d_skeleton_timeline(const Reddo2dSkeletonCfg *args)
{
    const char *word = (args->timeline == REDDO2D_TIMELINE_FOLDER) ? "folder" : "event";
    for (unsigned int at = 0u; at < SKELETON_TIMELINES; at += 1u)
    {
        word = (s_timelines[at].code == args->timeline) ? s_timelines[at].verb : word;
    }
    return word;
}
