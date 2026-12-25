// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// skeleton_statement.c: the statements of the first walk of a skeleton. These are the head, the records that declare a
// name, and the skins. A record takes its keys through its table of keys (skeleton_words.c). The names of a record
// stay as text until the sort of the names, and skeleton_resolve.c finds what they name. The attachments of a skin
// and their bodies go to skeleton_attachment.c. The block of an animation goes by, and the second walk reads it
// (skeleton_animation.c)
#include "cellularum_laboro/cellularum_laboro.h"
#include "memoria_operor/memoria_operor.h"
#include "skeleton_internal.h"

// The keys of each record. A row of the table of a record is below 32, which the bits of the read of the keys hold
static const StatementKey s_bone_keys[] = {{"x", REDDO2D_BONE_X, STATEMENT_NUMBER, 0u},
                                           {"y", REDDO2D_BONE_Y, STATEMENT_NUMBER, 0u},
                                           {"rotation", REDDO2D_BONE_ROTATION, STATEMENT_NUMBER, 0u},
                                           {"scaleX", REDDO2D_BONE_SCALE_X, STATEMENT_NUMBER, 0u},
                                           {"scaleY", REDDO2D_BONE_SCALE_Y, STATEMENT_NUMBER, 0u},
                                           {"shearX", REDDO2D_BONE_SHEAR_X, STATEMENT_NUMBER, 0u},
                                           {"shearY", REDDO2D_BONE_SHEAR_Y, STATEMENT_NUMBER, 0u},
                                           {"length", REDDO2D_BONE_LENGTH, STATEMENT_NUMBER, 0u},
                                           {"inherit", REDDO2D_BONE_INHERIT, STATEMENT_WORD, SKELETON_WORDS_INHERIT},
                                           {"transform", REDDO2D_BONE_INHERIT, STATEMENT_WORD, SKELETON_WORDS_INHERIT},
                                           {"skin", REDDO2D_BONE_SKIN, STATEMENT_TRUTH, 0u},
                                           {"color", REDDO2D_BONE_COLOR, STATEMENT_COLOR, 0u},
                                           {"icon", 0u, STATEMENT_NAME, 0u},
                                           {"visible", REDDO2D_BONE_VISIBLE, STATEMENT_TRUTH, 0u},
                                           {"name", REDDO2D_BONE_NAME, STATEMENT_TRUTH, 0u},
                                           {"select", REDDO2D_BONE_SELECT, STATEMENT_TRUTH, 0u}};
static const StatementKey s_slot_keys[] = {{"attachment", 0u, STATEMENT_NAME, 0u},
                                           {"color", REDDO2D_SLOT_COLOR, STATEMENT_COLOR, 0u},
                                           {"dark", REDDO2D_SLOT_DARK, STATEMENT_DARK, 0u},
                                           {"blend", REDDO2D_SLOT_BLEND, STATEMENT_WORD, SKELETON_WORDS_BLEND},
                                           {"visible", REDDO2D_SLOT_VISIBLE, STATEMENT_TRUTH, 0u}};
static const StatementKey s_skin_keys[] = {{"bones", 0u, STATEMENT_LIST, 0u},     {"ik", 0u, STATEMENT_LIST, 0u},
                                           {"transform", 0u, STATEMENT_LIST, 0u}, {"path", 0u, STATEMENT_LIST, 0u},
                                           {"physics", 0u, STATEMENT_LIST, 0u},   {"export", 0u, STATEMENT_TRUTH, 0u}};
static const StatementKey s_ik_keys[] = {{"order", REDDO2D_CONSTRAINT_ORDER, STATEMENT_NUMBER, 0u},
                                         {"skin", REDDO2D_CONSTRAINT_SKIN, STATEMENT_TRUTH, 0u},
                                         {"bones", 0u, STATEMENT_LIST, 0u},
                                         {"target", 0u, STATEMENT_NAME, 0u},
                                         {"mix", REDDO2D_IK_MIX, STATEMENT_NUMBER, 0u},
                                         {"softness", REDDO2D_IK_SOFTNESS, STATEMENT_NUMBER, 0u},
                                         {"bendPositive", REDDO2D_IK_BEND_POSITIVE, STATEMENT_TRUTH, 0u},
                                         {"compress", REDDO2D_IK_COMPRESS, STATEMENT_TRUTH, 0u},
                                         {"stretch", REDDO2D_IK_STRETCH, STATEMENT_TRUTH, 0u},
                                         {"uniform", REDDO2D_IK_UNIFORM, STATEMENT_TRUTH, 0u}};
static const StatementKey s_transform_keys[] = {{"order", REDDO2D_CONSTRAINT_ORDER, STATEMENT_NUMBER, 0u},
                                                {"skin", REDDO2D_CONSTRAINT_SKIN, STATEMENT_TRUTH, 0u},
                                                {"bones", 0u, STATEMENT_LIST, 0u},
                                                {"target", 0u, STATEMENT_NAME, 0u},
                                                {"rotation", REDDO2D_TRANSFORM_ROTATION, STATEMENT_NUMBER, 0u},
                                                {"x", REDDO2D_TRANSFORM_X, STATEMENT_NUMBER, 0u},
                                                {"y", REDDO2D_TRANSFORM_Y, STATEMENT_NUMBER, 0u},
                                                {"scaleX", REDDO2D_TRANSFORM_SCALE_X, STATEMENT_NUMBER, 0u},
                                                {"scaleY", REDDO2D_TRANSFORM_SCALE_Y, STATEMENT_NUMBER, 0u},
                                                {"shearY", REDDO2D_TRANSFORM_SHEAR_Y, STATEMENT_NUMBER, 0u},
                                                {"mixRotate", REDDO2D_TRANSFORM_MIX_ROTATE, STATEMENT_NUMBER, 0u},
                                                {"mixX", REDDO2D_TRANSFORM_MIX_X, STATEMENT_NUMBER, 0u},
                                                {"mixY", REDDO2D_TRANSFORM_MIX_Y, STATEMENT_NUMBER, 0u},
                                                {"mixScaleX", REDDO2D_TRANSFORM_MIX_SCALE_X, STATEMENT_NUMBER, 0u},
                                                {"mixScaleY", REDDO2D_TRANSFORM_MIX_SCALE_Y, STATEMENT_NUMBER, 0u},
                                                {"mixShearY", REDDO2D_TRANSFORM_MIX_SHEAR_Y, STATEMENT_NUMBER, 0u},
                                                {"local", REDDO2D_TRANSFORM_LOCAL, STATEMENT_TRUTH, 0u},
                                                {"relative", REDDO2D_TRANSFORM_RELATIVE, STATEMENT_TRUTH, 0u}};
static const StatementKey s_path_keys[] = {
    {"order", REDDO2D_CONSTRAINT_ORDER, STATEMENT_NUMBER, 0u},
    {"skin", REDDO2D_CONSTRAINT_SKIN, STATEMENT_TRUTH, 0u},
    {"bones", 0u, STATEMENT_LIST, 0u},
    {"target", 0u, STATEMENT_NAME, 0u},
    {"positionMode", REDDO2D_PATH_POSITION_MODE, STATEMENT_WORD, SKELETON_WORDS_POSITION},
    {"spacingMode", REDDO2D_PATH_SPACING_MODE, STATEMENT_WORD, SKELETON_WORDS_SPACING},
    {"rotateMode", REDDO2D_PATH_ROTATE_MODE, STATEMENT_WORD, SKELETON_WORDS_ROTATE},
    {"rotation", REDDO2D_PATH_ROTATION, STATEMENT_NUMBER, 0u},
    {"position", REDDO2D_PATH_POSITION, STATEMENT_NUMBER, 0u},
    {"spacing", REDDO2D_PATH_SPACING, STATEMENT_NUMBER, 0u},
    {"mixRotate", REDDO2D_PATH_MIX_ROTATE, STATEMENT_NUMBER, 0u},
    {"mixX", REDDO2D_PATH_MIX_X, STATEMENT_NUMBER, 0u},
    {"mixY", REDDO2D_PATH_MIX_Y, STATEMENT_NUMBER, 0u}};
static const StatementKey s_physics_keys[] = {
    {"order", REDDO2D_CONSTRAINT_ORDER, STATEMENT_NUMBER, 0u},
    {"skin", REDDO2D_CONSTRAINT_SKIN, STATEMENT_TRUTH, 0u},
    {"bone", 0u, STATEMENT_LIST, 0u},
    {"x", REDDO2D_PHYSICS_X, STATEMENT_NUMBER, 0u},
    {"y", REDDO2D_PHYSICS_Y, STATEMENT_NUMBER, 0u},
    {"rotate", REDDO2D_PHYSICS_ROTATE, STATEMENT_NUMBER, 0u},
    {"scaleX", REDDO2D_PHYSICS_SCALE_X, STATEMENT_NUMBER, 0u},
    {"shearX", REDDO2D_PHYSICS_SHEAR_X, STATEMENT_NUMBER, 0u},
    {"limit", REDDO2D_PHYSICS_LIMIT, STATEMENT_NUMBER, 0u},
    {"fps", REDDO2D_PHYSICS_FPS, STATEMENT_NUMBER, 0u},
    {"inertia", REDDO2D_PHYSICS_INERTIA, STATEMENT_NUMBER, 0u},
    {"strength", REDDO2D_PHYSICS_STRENGTH, STATEMENT_NUMBER, 0u},
    {"damping", REDDO2D_PHYSICS_DAMPING, STATEMENT_NUMBER, 0u},
    {"mass", REDDO2D_PHYSICS_MASS, STATEMENT_NUMBER, 0u},
    {"wind", REDDO2D_PHYSICS_WIND, STATEMENT_NUMBER, 0u},
    {"gravity", REDDO2D_PHYSICS_GRAVITY, STATEMENT_NUMBER, 0u},
    {"mix", REDDO2D_PHYSICS_MIX, STATEMENT_NUMBER, 0u},
    {"inertiaGlobal", REDDO2D_PHYSICS_INERTIA_GLOBAL, STATEMENT_TRUTH, 0u},
    {"strengthGlobal", REDDO2D_PHYSICS_INERTIA_GLOBAL + 1u, STATEMENT_TRUTH, 0u},
    {"dampingGlobal", REDDO2D_PHYSICS_INERTIA_GLOBAL + 2u, STATEMENT_TRUTH, 0u},
    {"massGlobal", REDDO2D_PHYSICS_INERTIA_GLOBAL + 3u, STATEMENT_TRUTH, 0u},
    {"windGlobal", REDDO2D_PHYSICS_INERTIA_GLOBAL + 4u, STATEMENT_TRUTH, 0u},
    {"gravityGlobal", REDDO2D_PHYSICS_INERTIA_GLOBAL + 5u, STATEMENT_TRUTH, 0u},
    {"mixGlobal", REDDO2D_PHYSICS_INERTIA_GLOBAL + 6u, STATEMENT_TRUTH, 0u}};
static const StatementKey s_event_keys[] = {
    {"int", REDDO2D_EVENT_INT, STATEMENT_NUMBER, 0u},       {"float", REDDO2D_EVENT_FLOAT, STATEMENT_NUMBER, 0u},
    {"volume", REDDO2D_EVENT_VOLUME, STATEMENT_NUMBER, 0u}, {"balance", REDDO2D_EVENT_BALANCE, STATEMENT_NUMBER, 0u},
    {"string", REDDO2D_EVENT_STRING, STATEMENT_TEXT, 0u},   {"audio", REDDO2D_EVENT_AUDIO, STATEMENT_TEXT, 0u}};
static const StatementKey s_tag_keys[] = {{"from", 0u, STATEMENT_NUMBER, 0u},
                                          {"to", 1u, STATEMENT_NUMBER, 0u},
                                          {"direction", 2u, STATEMENT_WORD, SKELETON_WORDS_DIRECTION}};
_Static_assert((sizeof(s_physics_keys) / sizeof(s_physics_keys[0])) < 32u, "the keys of a record must fit 32 bits");

// The head: the name of the skeleton, or one fact of it. The answer is REDDO2D_READ, or a refusal
static unsigned int skeleton_head_read(SkeletonRead *read, const StatementWord *words, unsigned int count)
{
    Reddo2dSkeleton *const skeleton = read->skeleton;
    const int size = statement_word_is(words[0], "size");
    if (count != (size ? 3u : 2u))
    {
        return REDDO2D_WORD_COUNT;
    }
    if (statement_word_is(words[0], "skeleton"))
    {
        read->headed = 1;
        return statement_name_set(skeleton->name, words[1]);
    }
    if (statement_word_is(words[0], "images") || statement_word_is(words[0], "audio"))
    {
        return statement_name_set(statement_word_is(words[0], "images") ? skeleton->images : skeleton->audio, words[1]);
    }
    double first = 0.0;
    double second = 0.0;
    unsigned int answer = statement_number(words[1], &first);
    answer = ((answer == REDDO2D_READ) && size) ? statement_number(words[2], &second) : answer;
    if (answer != REDDO2D_READ)
    {
        return answer;
    }
    if (statement_word_is(words[0], "fps"))
    {
        skeleton->fps = first;
        return ((first < 1.0) || (first > 240.0)) ? REDDO2D_RANGE : REDDO2D_READ;
    }
    skeleton->x = statement_word_is(words[0], "x") ? first : skeleton->x;
    skeleton->y = statement_word_is(words[0], "y") ? first : skeleton->y;
    skeleton->width = size ? first : skeleton->width;
    skeleton->height = size ? second : skeleton->height;
    skeleton->reference_scale = statement_word_is(words[0], "referenceScale") ? first : skeleton->reference_scale;
    return (size && ((first <= 0.0) || (second <= 0.0))) ? REDDO2D_RANGE : REDDO2D_READ;
}

// A bone, a `slot` or an event, with its keys. The answer is REDDO2D_READ, or a refusal
static unsigned int skeleton_record_read(SkeletonRead *read, const StatementWord *words, unsigned int count)
{
    Reddo2dSkeleton *const skeleton = read->skeleton;
    unsigned int answer = REDDO2D_READ;
    if (statement_word_is(words[0], "bone"))
    {
        if (skeleton->count.bones == skeleton->room.bones)
        {
            return REDDO2D_TABLE_FULL;
        }
        Reddo2dBone *const bone = &skeleton->bones[skeleton->count.bones];
        EMBED_CALL(memor.set, MemoriaCfg, .dst = bone, .val = 0, .bytes = sizeof(*bone));
        answer = statement_named(words, count, bone->name);
        StatementRecord record = statement_record(STATEMENT_KEYS(s_bone_keys), bone->value, &bone->given);
        record.name = bone->icon;
        bone->line = read->line;
        skeleton->count.bones += (answer == REDDO2D_READ) ? 1u : 0u;
        return (answer == REDDO2D_READ)
                   ? statement_keys_read(read->text, skeleton_words(), words + 2u, count - 2u, &record)
                   : answer;
    }
    if (statement_word_is(words[0], "slot"))
    {
        if (skeleton->count.slots == skeleton->room.slots)
        {
            return REDDO2D_TABLE_FULL;
        }
        Reddo2dSlot *const slot = &skeleton->slots[skeleton->count.slots];
        EMBED_CALL(memor.set, MemoriaCfg, .dst = slot, .val = 0, .bytes = sizeof(*slot));
        answer = statement_named(words, count, slot->name);
        StatementRecord record = statement_record(STATEMENT_KEYS(s_slot_keys), slot->value, &slot->given);
        record.name = slot->attachment;
        slot->line = read->line;
        skeleton->count.slots += (answer == REDDO2D_READ) ? 1u : 0u;
        return (answer == REDDO2D_READ)
                   ? statement_keys_read(read->text, skeleton_words(), words + 2u, count - 2u, &record)
                   : answer;
    }
    if (skeleton->count.events == skeleton->room.events)
    {
        return REDDO2D_TABLE_FULL;
    }
    Reddo2dEvent *const event = &skeleton->events[skeleton->count.events];
    EMBED_CALL(memor.set, MemoriaCfg, .dst = event, .val = 0, .bytes = sizeof(*event));
    answer = statement_named(words, count, event->name);
    // an event that gives no volume plays its audio at the whole volume, as in Spine
    event->value[REDDO2D_EVENT_VOLUME] = 1.0;
    unsigned int given = 0u;
    StatementRecord record = statement_record(STATEMENT_KEYS(s_event_keys), event->value, &given);
    record.text = event->text;
    event->line = read->line;
    skeleton->count.events += (answer == REDDO2D_READ) ? 1u : 0u;
    return (answer == REDDO2D_READ) ? statement_keys_read(read->text, skeleton_words(), words + 2u, count - 2u, &record)
                                    : answer;
}

// A skin, which opens its block, or a constraint of the kind `kind`, with their keys. The answer is REDDO2D_READ, or a
// refusal
static unsigned int skeleton_linked_read(SkeletonRead *read, const StatementWord *words, unsigned int count,
                                         unsigned int kind)
{
    Reddo2dSkeleton *const skeleton = read->skeleton;
    StatementRecord record = {
        .links = skeleton->links, .links_room = skeleton->room.links, .links_count = &skeleton->count.links};
    unsigned int answer = REDDO2D_READ;
    if (kind == REDDO2D_NONE)
    {
        if (skeleton->count.skins == skeleton->room.skins)
        {
            return REDDO2D_TABLE_FULL;
        }
        Reddo2dSkin *const skin = &skeleton->skins[skeleton->count.skins];
        EMBED_CALL(memor.set, MemoriaCfg, .dst = skin, .val = 0, .bytes = sizeof(*skin));
        answer = statement_named(words, count, skin->name);
        skin->line = read->line;
        record.keys = s_skin_keys;
        record.keys_count = (unsigned int)(sizeof(s_skin_keys) / sizeof(s_skin_keys[0]));
        record.first_link = &skin->first_link;
        record.link_count = &skin->links;
        double exports = 1.0;
        unsigned int given = 0u;
        record.value = &exports;
        record.given = &given;
        read->skin = skeleton->count.skins;
        read->block = SKELETON_SKIN;
        skeleton->count.skins += (answer == REDDO2D_READ) ? 1u : 0u;
        answer = (answer == REDDO2D_READ)
                     ? statement_keys_read(read->text, skeleton_words(), words + 2u, count - 2u, &record)
                     : answer;
        skin->exported = (exports != 0.0) ? 1u : 0u;
        return answer;
    }
    static const StatementKey *const tables[] = {s_ik_keys, s_transform_keys, s_path_keys, s_physics_keys};
    static const unsigned int counts[] = {(unsigned int)(sizeof(s_ik_keys) / sizeof(s_ik_keys[0])),
                                          (unsigned int)(sizeof(s_transform_keys) / sizeof(s_transform_keys[0])),
                                          (unsigned int)(sizeof(s_path_keys) / sizeof(s_path_keys[0])),
                                          (unsigned int)(sizeof(s_physics_keys) / sizeof(s_physics_keys[0]))};
    if (skeleton->count.constraints == skeleton->room.constraints)
    {
        return REDDO2D_TABLE_FULL;
    }
    Reddo2dConstraint *const constraint = &skeleton->constraints[skeleton->count.constraints];
    EMBED_CALL(memor.set, MemoriaCfg, .dst = constraint, .val = 0, .bytes = sizeof(*constraint));
    answer = statement_named(words, count, constraint->name);
    constraint->kind = kind;
    constraint->line = read->line;
    record.keys = tables[kind];
    record.keys_count = counts[kind];
    record.value = constraint->value;
    record.given = &constraint->given;
    record.name = constraint->target_name;
    record.first_link = &constraint->first_link;
    record.link_count = &constraint->links;
    skeleton->count.constraints += (answer == REDDO2D_READ) ? 1u : 0u;
    return (answer == REDDO2D_READ) ? statement_keys_read(read->text, skeleton_words(), words + 2u, count - 2u, &record)
                                    : answer;
}

// The keys `start`, `layered` and `export` of an animation, from the `count` words at `words`, in each order. The
// answer is REDDO2D_READ, or a refusal
static unsigned int skeleton_animation_keys(const StatementWord *words, unsigned int count, Reddo2dAnimation *animation)
{
    unsigned int answer = ((count % 2u) == 0u) ? REDDO2D_READ : REDDO2D_WORD_COUNT;
    // 1 for `start`, 2 for `layered` and 4 for `export`, once the statement gave it
    unsigned int seen = 0u;
    animation->exported = 1u;
    for (unsigned int at = 0u; (answer == REDDO2D_READ) && (at < count); at += 2u)
    {
        const int starts = statement_word_is(words[at], "start");
        const int layers = statement_word_is(words[at], "layered");
        const int exports = statement_word_is(words[at], "export");
        const int truth = statement_word_is(words[at + 1u], "true");
        const int known = starts || ((layers || exports) && (truth || statement_word_is(words[at + 1u], "false")));
        animation->layered = layers ? (unsigned int)truth : animation->layered;
        animation->exported = exports ? (unsigned int)truth : animation->exported;
        answer =
            known ? (starts ? statement_number(words[at + 1u], &animation->start) : REDDO2D_READ) : REDDO2D_UNKNOWN;
        answer = ((answer == REDDO2D_READ) && (animation->start < 0.0)) ? REDDO2D_RANGE : answer;
        const unsigned int own = starts ? 1u : (layers ? 2u : 4u);
        answer = ((answer == REDDO2D_READ) && ((seen & own) != 0u)) ? REDDO2D_TWICE : answer;
        seen |= own;
    }
    return answer;
}

// An animation, which opens its block for the second walk, or a tag of frames. The answer is REDDO2D_READ, or a refusal
static unsigned int skeleton_sequence_read(SkeletonRead *read, const StatementWord *words, unsigned int count,
                                           unsigned int next)
{
    Reddo2dSkeleton *const skeleton = read->skeleton;
    if (statement_word_is(words[0], "animation"))
    {
        if (skeleton->count.animations == skeleton->room.animations)
        {
            return REDDO2D_TABLE_FULL;
        }
        Reddo2dAnimation *const animation = &skeleton->animations[skeleton->count.animations];
        EMBED_CALL(memor.set, MemoriaCfg, .dst = animation, .val = 0, .bytes = sizeof(*animation));
        unsigned int answer = statement_named(words, count, animation->name);
        animation->line = read->line;
        animation->from = next;
        read->animation = skeleton->count.animations;
        read->block = SKELETON_ANIMATION;
        answer = (answer == REDDO2D_READ) ? skeleton_animation_keys(words + 2u, count - 2u, animation) : answer;
        skeleton->count.animations += (answer == REDDO2D_READ) ? 1u : 0u;
        return answer;
    }
    if (skeleton->count.tags == skeleton->room.tags)
    {
        return REDDO2D_TABLE_FULL;
    }
    Reddo2dTag *const tag = &skeleton->tags[skeleton->count.tags];
    EMBED_CALL(memor.set, MemoriaCfg, .dst = tag, .val = 0, .bytes = sizeof(*tag));
    unsigned int answer = statement_named(words, count, tag->name);
    double value[3] = {0.0, 0.0, 0.0};
    unsigned int given = 0u;
    const StatementRecord record = statement_record(STATEMENT_KEYS(s_tag_keys), value, &given);
    answer = (answer == REDDO2D_READ)
                 ? statement_keys_read(read->text, skeleton_words(), words + 2u, count - 2u, &record)
                 : answer;
    if (answer != REDDO2D_READ)
    {
        return answer;
    }
    if ((given & 3u) != 3u)
    {
        return REDDO2D_WORD_COUNT;
    }
    if ((value[0] < 0.0) || (value[1] < value[0]) || (value[1] > 4294967295.0))
    {
        return REDDO2D_RANGE;
    }
    // the frames lie from 0 to 2^32 - 1, which the check above holds
    tag->from = (unsigned int)value[0];
    tag->to = (unsigned int)value[1];
    tag->direction = (unsigned int)value[2];
    tag->line = read->line;
    skeleton->count.tags += 1u;
    return REDDO2D_READ;
}

// A statement at the top. The answer is REDDO2D_READ, or a refusal
static unsigned int skeleton_top_read(SkeletonRead *read, const StatementWord *words, unsigned int count,
                                      unsigned int next)
{
    static const char *const heads[] = {"skeleton", "x", "y", "size", "fps", "images", "audio", "referenceScale"};
    static const char *const constraints[] = {"ik", "transform", "path", "physics"};
    if (!read->headed && !statement_word_is(words[0], "skeleton"))
    {
        return REDDO2D_NO_HEAD;
    }
    for (unsigned int at = 0u; at < (unsigned int)(sizeof(heads) / sizeof(heads[0])); at += 1u)
    {
        if (statement_word_is(words[0], heads[at]))
        {
            return ((at == 0u) && read->headed) ? REDDO2D_TWICE : skeleton_head_read(read, words, count);
        }
    }
    for (unsigned int kind = 0u; kind < 4u; kind += 1u)
    {
        if (statement_word_is(words[0], constraints[kind]))
        {
            return skeleton_linked_read(read, words, count, kind);
        }
    }
    if (statement_word_is(words[0], "skin"))
    {
        return skeleton_linked_read(read, words, count, REDDO2D_NONE);
    }
    if (statement_word_is(words[0], "placeholder"))
    {
        return skeleton_placeholder_read(read, words, count);
    }
    if (statement_word_is(words[0], "bone") || statement_word_is(words[0], "slot") ||
        statement_word_is(words[0], "event"))
    {
        return skeleton_record_read(read, words, count);
    }
    if (statement_word_is(words[0], "animation") || statement_word_is(words[0], "tag"))
    {
        return skeleton_sequence_read(read, words, count, next);
    }
    return statement_word_is(words[0], "end") ? REDDO2D_BLOCK : REDDO2D_UNKNOWN;
}

unsigned int skeleton_statement_read(SkeletonRead *read, const StatementWord *words, unsigned int count,
                                     unsigned int at, unsigned int next)
{
    const int end = statement_word_is(words[0], "end") && (count == 1u);
    if (read->block == SKELETON_ATTACHMENT)
    {
        const unsigned int answer = skeleton_body_read(read, words, count);
        if (answer != REDDO2D_NONE)
        {
            return answer;
        }
        // the statement after an attachment with no body lies in the skin
        read->block = SKELETON_SKIN;
    }
    switch (read->block)
    {
    case SKELETON_ANIMATION:
        if (end)
        {
            read->skeleton->animations[read->animation].to = at;
            read->skeleton->animations[read->animation].end_line = read->line;
            read->block = SKELETON_TOP;
        }
        return REDDO2D_READ;
    case SKELETON_BODY:
        if (end)
        {
            read->block = SKELETON_SKIN;
            return REDDO2D_READ;
        }
        {
            const unsigned int answer = skeleton_body_read(read, words, count);
            return (answer == REDDO2D_NONE) ? REDDO2D_UNKNOWN : answer;
        }
    case SKELETON_SKIN:
        if (end)
        {
            read->block = SKELETON_TOP;
            return REDDO2D_READ;
        }
        return statement_word_is(words[0], "attachment") ? skeleton_attachment_read(read, words, count)
                                                         : REDDO2D_UNKNOWN;
    default:
        return skeleton_top_read(read, words, count, next);
    }
}

const StatementKey *skeleton_record_keys(unsigned int kind, unsigned int constraint, unsigned int *count)
{
    static const struct
    {
        const StatementKey *keys;
        unsigned int count;
    } s_records[] = {{STATEMENT_KEYS(s_bone_keys)}, {STATEMENT_KEYS(s_slot_keys)},
                     {STATEMENT_KEYS(s_event_keys)}, {STATEMENT_KEYS(s_ik_keys)},
                     {STATEMENT_KEYS(s_transform_keys)}, {STATEMENT_KEYS(s_path_keys)},
                     {STATEMENT_KEYS(s_physics_keys)}};
    // the constraints come after the other records, in the order of their kinds
    unsigned int record = 3u + constraint;
    record = (kind == REDDO2D_SKELETON_BONE) ? 0u : record;
    record = (kind == REDDO2D_SKELETON_SLOT) ? 1u : record;
    record = (kind == REDDO2D_SKELETON_EVENT) ? 2u : record;
    *count = s_records[record].count;
    return s_records[record].keys;
}
