// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// skeleton_statement.c: the statements of the first walk of a skeleton. These are the head, the records that declare a
// name, and the skins. A record takes its keys through its rules (skeleton_rules.c). The names of a record
// stay as text until the sort of the names, and skeleton_resolve.c finds what they name. The attachments of a skin
// and their bodies go to skeleton_attachment.c. The block of an animation goes by, and the second walk reads it
// (skeleton_animation.c)
#include "cellularum_laboro/cellularum_laboro.h"
#include "memoria_operor/memoria_operor.h"
#include "skeleton_internal.h"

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
        EMBED_CALL(memor.set, MemoriaCfg, .dst = bone, .val = 0, .bytes = EMBED_SIZEOF(*bone));
        answer = statement_named(words, count, bone->name);
        StatementRecord record = statement_record(SKELETON_RULED(SKELETON_RULES_BONE), bone->value, &bone->given);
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
        EMBED_CALL(memor.set, MemoriaCfg, .dst = slot, .val = 0, .bytes = EMBED_SIZEOF(*slot));
        answer = statement_named(words, count, slot->name);
        StatementRecord record = statement_record(SKELETON_RULED(SKELETON_RULES_SLOT), slot->value, &slot->given);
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
    EMBED_CALL(memor.set, MemoriaCfg, .dst = event, .val = 0, .bytes = EMBED_SIZEOF(*event));
    answer = statement_named(words, count, event->name);
    // an event that gives no volume plays its audio at the whole volume, as in Spine
    event->value[REDDO2D_EVENT_VOLUME] = skeleton_rules(SKELETON_RULES_EVENT)->defaults[REDDO2D_EVENT_VOLUME];
    unsigned int given = 0u;
    StatementRecord record = statement_record(SKELETON_RULED(SKELETON_RULES_EVENT), event->value, &given);
    record.text = event->text;
    event->line = read->line;
    skeleton->count.events += (answer == REDDO2D_READ) ? 1u : 0u;
    return (answer == REDDO2D_READ) ? statement_keys_read(read->text, skeleton_words(), words + 2u, count - 2u, &record)
                                    : answer;
}

// The map that the word `word` names, as the property of the target, a dot, and the property of the bones, into `map`.
// 1, or 0 for a word that names none
static int skeleton_map_named(StatementWord word, Reddo2dTransformMap *map)
{
    const StatementWords *const properties = &skeleton_words()[SKELETON_WORDS_PROPERTY];
    const char *const dot = (const char *)EMBED_CALL(memor.chr, MemoriaCfg, .src = word.text, .val = (unsigned char)'.',
                                                     .bytes = word.length);
    if (dot == EMBED_NULL)
    {
        return 0;
    }
    // the dot lies inside the word, which is below REDDO2D_STATEMENT bytes
    const unsigned int length = (unsigned int)(dot - word.text);
    const StatementWord from = {.text = word.text, .length = length};
    const StatementWord to = {.text = dot + 1, .length = word.length - length - 1u};
    return (statement_code(from, properties, &map->from) == REDDO2D_READ) &&
           (statement_code(to, properties, &map->to) == REDDO2D_READ);
}

// The four numbers of the word `word` of a map into `map`. The answer is REDDO2D_READ, or a refusal
static unsigned int skeleton_map_read(StatementWord word, Reddo2dTransformMap *map)
{
    float *const numbers[SKELETON_MAP_NUMBERS] = {&map->from_offset, &map->offset, &map->max, &map->scale};
    StatementWord words[SKELETON_MAP_NUMBERS];
    unsigned int count = 0u;
    // a word past the numbers of a map would pass the table
    for (unsigned int at = 0u; at < word.length;)
    {
        at += (unsigned int)EMBED_CALL(cellul.span, CatenaFinitaCfg, .src = word.text + at, .cap = word.length - at,
                                       .other = " \t");
        const unsigned int length = (unsigned int)EMBED_CALL(cellul.span_not, CatenaFinitaCfg, .src = word.text + at,
                                                             .cap = word.length - at, .other = " \t");
        if ((length != 0u) && (count == SKELETON_MAP_NUMBERS))
        {
            return REDDO2D_WORD_COUNT;
        }
        if (length != 0u)
        {
            words[count] = (StatementWord){.text = word.text + at, .length = length};
            count += 1u;
        }
        at += length;
    }
    unsigned int answer = (count == SKELETON_MAP_NUMBERS) ? REDDO2D_READ : REDDO2D_WORD_COUNT;
    for (unsigned int at = 0u; (answer == REDDO2D_READ) && (at < SKELETON_MAP_NUMBERS); at += 1u)
    {
        double number = 0.0;
        answer = statement_number(words[at], &number);
        // a place, a turn and a scale are far inside the range of a float
        *numbers[at] = (float)number;
    }
    return answer;
}

// The maps of the transform `constraint` from the `count` words `words` of its keys. The other words go to `left`, and
// their count to `left_count`. A map is a key with one word, and thus the list of the bones ends before it. The answer
// is REDDO2D_READ, or a refusal
static unsigned int skeleton_maps_read(const StatementWord *words, unsigned int count, Reddo2dConstraint *constraint,
                                       StatementWord *left, unsigned int *left_count)
{
    unsigned int answer = REDDO2D_READ;
    *left_count = 0u;
    for (unsigned int at = 0u; (answer == REDDO2D_READ) && (at < count); at += 1u)
    {
        Reddo2dTransformMap map;
        if (!skeleton_map_named(words[at], &map))
        {
            left[*left_count] = words[at];
            *left_count += 1u;
            continue;
        }
        at += 1u;
        answer = (at < count) ? skeleton_map_read(words[at], &map) : REDDO2D_WORD_COUNT;
        for (unsigned int own = 0u; (answer == REDDO2D_READ) && (own < constraint->maps); own += 1u)
        {
            const int same = (constraint->map[own].from == map.from) && (constraint->map[own].to == map.to);
            answer = same ? REDDO2D_TWICE : answer;
        }
        if (answer == REDDO2D_READ)
        {
            // each pair of properties comes once, and thus the table has room for it
            constraint->map[constraint->maps] = map;
            constraint->maps += 1u;
        }
    }
    return answer;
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
        EMBED_CALL(memor.set, MemoriaCfg, .dst = skin, .val = 0, .bytes = EMBED_SIZEOF(*skin));
        answer = statement_named(words, count, skin->name);
        skin->line = read->line;
        record.keys = skeleton_rules(SKELETON_RULES_SKIN)->keys;
        record.keys_count = skeleton_rules(SKELETON_RULES_SKIN)->count;
        record.links_keyed = 1;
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
    if (skeleton->count.constraints == skeleton->room.constraints)
    {
        return REDDO2D_TABLE_FULL;
    }
    Reddo2dConstraint *const constraint = &skeleton->constraints[skeleton->count.constraints];
    EMBED_CALL(memor.set, MemoriaCfg, .dst = constraint, .val = 0, .bytes = EMBED_SIZEOF(*constraint));
    answer = statement_named(words, count, constraint->name);
    constraint->kind = kind;
    constraint->line = read->line;
    record.keys = skeleton_rules(SKELETON_RULES_IK + kind)->keys;
    record.keys_count = skeleton_rules(SKELETON_RULES_IK + kind)->count;
    record.value = constraint->value;
    record.given = &constraint->given;
    record.name = constraint->target_name;
    record.first_link = &constraint->first_link;
    record.link_count = &constraint->links;
    skeleton->count.constraints += (answer == REDDO2D_READ) ? 1u : 0u;
    if ((answer != REDDO2D_READ) || (kind != REDDO2D_CONSTRAINT_TRANSFORM))
    {
        return (answer == REDDO2D_READ)
                   ? statement_keys_read(read->text, skeleton_words(), words + 2u, count - 2u, &record)
                   : answer;
    }
    StatementWord left[REDDO2D_WORDS];
    unsigned int left_count = 0u;
    answer = skeleton_maps_read(words + 2u, count - 2u, constraint, left, &left_count);
    return (answer == REDDO2D_READ) ? statement_keys_read(read->text, skeleton_words(), left, left_count, &record)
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
        EMBED_CALL(memor.set, MemoriaCfg, .dst = animation, .val = 0, .bytes = EMBED_SIZEOF(*animation));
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
    EMBED_CALL(memor.set, MemoriaCfg, .dst = tag, .val = 0, .bytes = EMBED_SIZEOF(*tag));
    unsigned int answer = statement_named(words, count, tag->name);
    double value[3] = {0.0, 0.0, 0.0};
    unsigned int given = 0u;
    const StatementRecord record = statement_record(SKELETON_RULED(SKELETON_RULES_TAG), value, &given);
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

// A PSD file of the skeleton, with the settings of its import. The answer is REDDO2D_READ, or a refusal
static unsigned int skeleton_psd_read(SkeletonRead *read, const StatementWord *words, unsigned int count)
{
    Reddo2dSkeleton *const skeleton = read->skeleton;
    if (skeleton->count.psds == skeleton->room.psds)
    {
        return REDDO2D_TABLE_FULL;
    }
    Reddo2dPsd *const psd = &skeleton->psds[skeleton->count.psds];
    EMBED_CALL(memor.set, MemoriaCfg, .dst = psd, .val = 0, .bytes = EMBED_SIZEOF(*psd));
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = psd->value, .src = skeleton_rules(SKELETON_RULES_PSD)->defaults,
               .bytes = EMBED_SIZEOF(psd->value));
    unsigned int answer = statement_named(words, count, psd->path);
    unsigned int given = 0u;
    const StatementRecord record = statement_record(SKELETON_RULED(SKELETON_RULES_PSD), psd->value, &given);
    psd->line = read->line;
    answer = (answer == REDDO2D_READ)
                 ? statement_keys_read(read->text, skeleton_words(), words + 2u, count - 2u, &record)
                 : answer;
    const double scale = psd->value[REDDO2D_PSD_FILE_SCALE];
    const double pad = psd->value[REDDO2D_PSD_FILE_PAD];
    const int fits = (scale >= (double)REDDO2D_PSD_SCALE_LEAST) && (scale <= (double)REDDO2D_PSD_SCALE_MOST) &&
                     (pad >= 0.0) && (pad <= (double)REDDO2D_PSD_PAD_MOST);
    answer = ((answer == REDDO2D_READ) && !fits) ? REDDO2D_RANGE : answer;
    skeleton->count.psds += (answer == REDDO2D_READ) ? 1u : 0u;
    return answer;
}

// A statement at the top. The answer is REDDO2D_READ, or a refusal
static unsigned int skeleton_top_read(SkeletonRead *read, const StatementWord *words, unsigned int count,
                                      unsigned int next)
{
    static const char *const heads[] = {"skeleton", "x", "y", "size", "fps", "images", "audio", "referenceScale"};
    if (!read->headed && !statement_word_is(words[0], "skeleton"))
    {
        return REDDO2D_NO_HEAD;
    }
    for (unsigned int at = 0u; at < (unsigned int)(EMBED_SIZEOF(heads) / EMBED_SIZEOF(heads[0])); at += 1u)
    {
        if (statement_word_is(words[0], heads[at]))
        {
            return ((at == 0u) && read->headed) ? REDDO2D_TWICE : skeleton_head_read(read, words, count);
        }
    }
    const unsigned int kind = skeleton_constraint_kind(words[0]);
    if (kind != REDDO2D_NONE)
    {
        return skeleton_linked_read(read, words, count, kind);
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
    if (statement_word_is(words[0], "psd"))
    {
        return skeleton_psd_read(read, words, count);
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
            read->skeleton->attachments[read->attachment].end_line = read->line;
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
            // a run of lines of a skin has no record of the skin
            if (read->skin < read->skeleton->count.skins)
            {
                read->skeleton->skins[read->skin].end_line = read->line;
            }
            read->block = SKELETON_TOP;
            return REDDO2D_READ;
        }
        return statement_word_is(words[0], "attachment") ? skeleton_attachment_read(read, words, count)
                                                         : REDDO2D_UNKNOWN;
    default:
        return skeleton_top_read(read, words, count, next);
    }
}
