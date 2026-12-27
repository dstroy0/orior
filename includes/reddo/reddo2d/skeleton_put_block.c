// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// skeleton_put_block.c: a whole skin or a whole animation taken from the tables of its skeleton, and a whole one put
// into them. The records of the block go or come with it, and each later block moves by one place
#include "cellularum_laboro/cellularum_laboro.h"
#include "memoria_operor/memoria_operor.h"
#include "skeleton_internal.h"

unsigned int skeleton_put_block_found(const Reddo2dSkeleton *skeleton, unsigned int line, unsigned int lines)
{
    unsigned int found = REDDO2D_NONE;
    for (unsigned int at = 0u; at < skeleton->count.skins; at += 1u)
    {
        const Reddo2dSkin *const skin = &skeleton->skins[at];
        const int whole = (skin->line == line) && ((skin->end_line + 1u) == (line + lines));
        found = whole ? REDDO2D_SKELETON_PLACE(REDDO2D_SKELETON_SKIN, at) : found;
    }
    for (unsigned int at = 0u; at < skeleton->count.animations; at += 1u)
    {
        const Reddo2dAnimation *const animation = &skeleton->animations[at];
        const int whole = (animation->line == line) && ((animation->end_line + 1u) == (line + lines));
        found = whole ? REDDO2D_SKELETON_PLACE(REDDO2D_SKELETON_ANIMATION, at) : found;
    }
    return found;
}

// The name of the record at `place` taken from the table of names. Each later record of its kind has the place before
static void block_name_taken(Reddo2dSkeleton *skeleton, unsigned int place)
{
    unsigned int kept = 0u;
    for (unsigned int at = 0u; at < skeleton->count.names; at += 1u)
    {
        Reddo2dNameKey name = skeleton->names[at];
        const int goes = name.place == place;
        const int later = (REDDO2D_SKELETON_KIND(name.place) == REDDO2D_SKELETON_KIND(place)) && (name.place > place);
        name.place -= later ? 1u : 0u;
        skeleton->names[kept] = name;
        kept += goes ? 0u : 1u;
    }
    skeleton->count.names = kept;
}

// The skin `skin` taken with its attachments. 1, or 0 where a key that stays has an attachment of the skin
static int block_skin_taken(Reddo2dSkeleton *skeleton, unsigned int skin)
{
    for (unsigned int at = 0u; at < skeleton->count.keys; at += 1u)
    {
        Reddo2dKey *const key = &skeleton->keys[at];
        const int attached = REDDO2D_TIMELINE_ATTACHED(key->timeline);
        if (attached && (key->skin == skin))
        {
            return 0;
        }
        key->skin -= (attached && (key->skin > skin)) ? 1u : 0u;
    }
    const Reddo2dSkin *const own = &skeleton->skins[skin];
    // no record has these links after the skin, and a link that names nothing can stay
    for (unsigned int link = 0u; link < own->links; link += 1u)
    {
        skeleton->links[own->first_link + link] = REDDO2D_NONE;
    }
    unsigned int kept = 0u;
    for (unsigned int at = 0u; at < skeleton->count.attachments; at += 1u)
    {
        const Reddo2dAttachment *const one = &skeleton->attachments[at];
        const int goes = one->skin == skin;
        const int later = (one->skin != REDDO2D_NONE) && (one->skin > skin);
        for (unsigned int link = 0u; goes && (link < one->links); link += 1u)
        {
            skeleton->links[one->first_link + link] = REDDO2D_NONE;
        }
        for (unsigned int bind = 0u; goes && (bind < one->binds); bind += 1u)
        {
            skeleton->links[one->first_bind_link + bind] = REDDO2D_NONE;
        }
        skeleton->attachments[kept] = skeleton->attachments[at];
        skeleton->attachments[kept].skin -= later ? 1u : 0u;
        kept += goes ? 0u : 1u;
    }
    skeleton->count.attachments = kept;
    EMBED_CALL(memor.move_down, MemoriaCfg, .dst = &skeleton->skins[skin], .src = &skeleton->skins[skin + 1u],
               .bytes = (skeleton->count.skins - skin - 1u) * EMBED_SIZEOF(Reddo2dSkin));
    skeleton->count.skins -= 1u;
    return 1;
}

// 1 where a slider of the skeleton applies the animation `animation`
static int block_animation_used(const Reddo2dSkeleton *skeleton, unsigned int animation)
{
    int used = 0;
    for (unsigned int at = 0u; at < skeleton->count.constraints; at += 1u)
    {
        used |= skeleton->constraints[at].target == REDDO2D_SKELETON_PLACE(REDDO2D_SKELETON_ANIMATION, animation);
    }
    return used;
}

// The target of each slider whose animation is at the place `from` or after it moved by `added` places
static void block_sliders_moved(Reddo2dSkeleton *skeleton, unsigned int from, unsigned int added)
{
    for (unsigned int at = 0u; at < skeleton->count.constraints; at += 1u)
    {
        Reddo2dConstraint *const own = &skeleton->constraints[at];
        const int moves = (own->kind == REDDO2D_CONSTRAINT_SLIDER) && (REDDO2D_SKELETON_INDEX(own->target) >= from);
        // the sum wraps back where `added` stands for a count below 0
        own->target += moves ? added : 0u;
    }
}

// the animation `animation` taken with its keys
static void block_animation_taken(Reddo2dSkeleton *skeleton, unsigned int animation)
{
    const unsigned int first = skeleton->animations[animation].first_key;
    const unsigned int keys = skeleton->animations[animation].keys;
    const unsigned int rest = (keys != 0u) ? (skeleton->count.keys - first - keys) : 0u;
    EMBED_CALL(memor.move_down, MemoriaCfg, .dst = &skeleton->keys[first], .src = &skeleton->keys[first + keys],
               .bytes = rest * EMBED_SIZEOF(Reddo2dKey));
    skeleton->count.keys -= keys;
    EMBED_CALL(memor.move_down, MemoriaCfg, .dst = &skeleton->animations[animation],
               .src = &skeleton->animations[animation + 1u],
               .bytes = (skeleton->count.animations - animation - 1u) * EMBED_SIZEOF(Reddo2dAnimation));
    skeleton->count.animations -= 1u;
    for (unsigned int at = animation; at < skeleton->count.animations; at += 1u)
    {
        // an animation with no key has the place 0
        skeleton->animations[at].first_key -= (skeleton->animations[at].keys != 0u) ? keys : 0u;
    }
}

int skeleton_put_block_taken(Reddo2dSkeleton *skeleton, unsigned int place)
{
    const unsigned int index = REDDO2D_SKELETON_INDEX(place);
    if ((REDDO2D_SKELETON_KIND(place) == REDDO2D_SKELETON_SKIN) && !block_skin_taken(skeleton, index))
    {
        return 0;
    }
    if (REDDO2D_SKELETON_KIND(place) == REDDO2D_SKELETON_ANIMATION)
    {
        if (block_animation_used(skeleton, index))
        {
            return 0;
        }
        block_animation_taken(skeleton, index);
        block_sliders_moved(skeleton, index, 0u - 1u);
    }
    block_name_taken(skeleton, place);
    return 1;
}

// The name `name` of the block at the place `place` put into the table of names, which has room for it. Each later
// block of its kind has the place after. 1, or 0 where another block of its kind has the name
static int block_name_put(Reddo2dSkeleton *skeleton, unsigned int place, const char *name)
{
    Reddo2dNameKey come = {.place = place, .scope = skeleton_scope(skeleton, place)};
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = come.name, .src = name, .bytes = REDDO2D_CHAIN_BYTES);
    unsigned int now = 0u;
    for (unsigned int at = 0u; at < skeleton->count.names; at += 1u)
    {
        const int order = skeleton_name_order(&skeleton->names[at], &come);
        if (order == 0)
        {
            return 0;
        }
        now += (order < 0) ? 1u : 0u;
    }
    for (unsigned int at = 0u; at < skeleton->count.names; at += 1u)
    {
        const int later = (REDDO2D_SKELETON_KIND(skeleton->names[at].place) == REDDO2D_SKELETON_KIND(place)) &&
                          (skeleton->names[at].place >= place);
        skeleton->names[at].place += later ? 1u : 0u;
    }
    EMBED_CALL(memor.move_up, MemoriaCfg, .dst = &skeleton->names[now + 1u], .src = &skeleton->names[now],
               .bytes = (skeleton->count.names - now) * EMBED_SIZEOF(Reddo2dNameKey));
    skeleton->names[now] = come;
    skeleton->count.names += 1u;
    return 1;
}

// The lines of `args` read as one whole animation into `made`, with its keys in their order. The answer is
// REDDO2D_READ, or a refusal
static unsigned int block_animation_read(const Reddo2dSkeletonCfg *args, Reddo2dSkeleton *made)
{
    SkeletonRead read = {
        .skeleton = made, .text = args->text, .walk = 1u, .line = args->line - 1u, .headed = 1, .block = SKELETON_TOP};
    unsigned int answer = skeleton_walked(&read, 0u, args->length);
    const unsigned int lines = read.line - (args->line - 1u);
    Reddo2dAnimation *const animation = &made->animations[0];
    const int one = (answer == REDDO2D_READ) && (read.block == SKELETON_TOP) && (made->count.animations == 1u) &&
                    (animation->line == args->line) && ((animation->end_line - animation->line + 1u) == lines);
    if (!one)
    {
        return (answer != REDDO2D_READ) ? answer : REDDO2D_UNKNOWN;
    }
    made->names = args->skeleton->names;
    made->count.names = args->skeleton->count.names;
    // the keys take the values that they leave out from the events and the constraints of the skeleton
    made->events = args->skeleton->events;
    made->constraints = args->skeleton->constraints;
    read.walk = 2u;
    read.animation = 0u;
    read.line = animation->line;
    read.deform = REDDO2D_NONE;
    answer = skeleton_walked(&read, animation->from, animation->to);
    const unsigned int same =
        (answer == REDDO2D_READ)
            ? statement_sorted(made->keys, made->count.keys, EMBED_SIZEOF(Reddo2dKey), skeleton_key_order, args->owner)
            : 0u;
    answer = (same == REDDO2D_NONE) ? REDDO2D_NO_CELL : ((same != 0u) ? REDDO2D_TWICE : answer);
    return ((answer == REDDO2D_READ) && (animation->start > animation->duration)) ? REDDO2D_RANGE : answer;
}

// The animation of `made` put into the tables. The answer is REDDO2D_READ, or a refusal
static unsigned int block_animation_put(const Reddo2dSkeletonCfg *args, Reddo2dSkeleton *made)
{
    Reddo2dSkeleton *const skeleton = args->skeleton;
    Reddo2dAnimation *const come = &made->animations[0];
    const unsigned int numbers = skeleton->count.numbers;
    unsigned int place = 0u;
    unsigned int first = 0u;
    while ((place < skeleton->count.animations) && (skeleton->animations[place].line < args->line))
    {
        first += skeleton->animations[place].keys;
        place += 1u;
    }
    if ((skeleton->count.animations == skeleton->room.animations) || (skeleton->count.names == skeleton->room.names) ||
        (come->keys > (skeleton->room.keys - skeleton->count.keys)) ||
        (made->count.numbers > (skeleton->room.numbers - numbers)) ||
        ((made->room.strings - 1u) > (skeleton->room.strings - skeleton->count.strings)))
    {
        return REDDO2D_TABLE_FULL;
    }
    if (!block_name_put(skeleton, REDDO2D_SKELETON_PLACE(REDDO2D_SKELETON_ANIMATION, place), come->name))
    {
        return REDDO2D_TWICE;
    }
    for (unsigned int at = 0u; at < come->keys; at += 1u)
    {
        Reddo2dKey *const key = &made->keys[at];
        (void)skeleton_string_put(skeleton, args->text, &key->text[0], key->text[1]);
        // the places in the table of numbers are far inside the whole numbers of a double
        key->value[REDDO2D_DEFORM_FIRST] += (key->timeline == REDDO2D_TIMELINE_DEFORM) ? (double)numbers : 0.0;
    }
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = &skeleton->numbers[numbers], .src = made->numbers,
               .bytes = made->count.numbers * EMBED_SIZEOF(float));
    skeleton->count.numbers += made->count.numbers;
    skeleton_lines_moved(skeleton, args->line, come->end_line - come->line + 1u);
    EMBED_CALL(memor.move_up, MemoriaCfg, .dst = &skeleton->keys[first + come->keys], .src = &skeleton->keys[first],
               .bytes = (skeleton->count.keys - first) * EMBED_SIZEOF(Reddo2dKey));
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = &skeleton->keys[first], .src = made->keys,
               .bytes = come->keys * EMBED_SIZEOF(Reddo2dKey));
    skeleton->count.keys += come->keys;
    EMBED_CALL(memor.move_up, MemoriaCfg, .dst = &skeleton->animations[place + 1u], .src = &skeleton->animations[place],
               .bytes = (skeleton->count.animations - place) * EMBED_SIZEOF(Reddo2dAnimation));
    skeleton->count.animations += 1u;
    // an animation with no key has the place 0
    come->first_key = (come->keys != 0u) ? first : 0u;
    come->from = 0u;
    come->to = 0u;
    skeleton->animations[place] = *come;
    block_sliders_moved(skeleton, place, 1u);
    for (unsigned int at = place + 1u; at < skeleton->count.animations; at += 1u)
    {
        skeleton->animations[at].first_key += (skeleton->animations[at].keys != 0u) ? come->keys : 0u;
    }
    return REDDO2D_READ;
}

// whether the line `line` lies inside of a skin or of an animation, where no other block can start
static int block_inside(const Reddo2dSkeleton *skeleton, unsigned int line)
{
    int inside = 0;
    for (unsigned int at = 0u; !inside && (at < skeleton->count.skins); at += 1u)
    {
        inside = (skeleton->skins[at].line < line) && (line <= skeleton->skins[at].end_line);
    }
    for (unsigned int at = 0u; !inside && (at < skeleton->count.animations); at += 1u)
    {
        inside = (skeleton->animations[at].line < line) && (line <= skeleton->animations[at].end_line);
    }
    return inside;
}

// The lines of `args` read as one whole skin into `made`, with its attachments. The answer is REDDO2D_READ, or a
// refusal
static unsigned int block_skin_read(const Reddo2dSkeletonCfg *args, Reddo2dSkeleton *made)
{
    SkeletonRead read = {
        .skeleton = made, .text = args->text, .walk = 1u, .line = args->line - 1u, .headed = 1, .block = SKELETON_TOP};
    unsigned int answer = skeleton_walked(&read, 0u, args->length);
    const unsigned int lines = read.line - (args->line - 1u);
    const Reddo2dSkin *const skin = &made->skins[0];
    const int one = (answer == REDDO2D_READ) && (read.block == SKELETON_TOP) && (made->count.skins == 1u) &&
                    (skin->line == args->line) && ((skin->end_line - skin->line + 1u) == lines);
    if (!one)
    {
        return (answer != REDDO2D_READ) ? answer : REDDO2D_UNKNOWN;
    }
    made->names = args->skeleton->names;
    made->count.names = args->skeleton->count.names;
    unsigned int line = 0u;
    answer = skeleton_skins_resolved(made, args->text, &line);
    return (answer == REDDO2D_READ) ? skeleton_attachments_resolved(made, args->text, &line) : answer;
}

// The skin of `made` put into the tables with its attachments. The answer is REDDO2D_READ, or a refusal
static unsigned int block_skin_put(const Reddo2dSkeletonCfg *args, Reddo2dSkeleton *made)
{
    Reddo2dSkeleton *const skeleton = args->skeleton;
    const Reddo2dSkeletonCounts *const count = &skeleton->count;
    const Reddo2dSkeletonCounts *const room = &skeleton->room;
    Reddo2dSkin *const come = &made->skins[0];
    unsigned int place = 0u;
    while ((place < count->skins) && (skeleton->skins[place].line < args->line))
    {
        place += 1u;
    }
    if ((count->skins == room->skins) || (count->names == room->names) ||
        (made->count.attachments > (room->attachments - count->attachments)) ||
        (made->count.shapes > (room->shapes - count->shapes)) ||
        (made->count.numbers > (room->numbers - count->numbers)) ||
        (made->count.links > (room->links - count->links)) ||
        ((made->room.strings - 1u) > (room->strings - count->strings)))
    {
        return REDDO2D_TABLE_FULL;
    }
    if (!block_name_put(skeleton, REDDO2D_SKELETON_PLACE(REDDO2D_SKELETON_SKIN, place), come->name))
    {
        return REDDO2D_TWICE;
    }
    // the table of strings has room for each text of the skin
    for (unsigned int at = 0u; at < made->count.shapes; at += 1u)
    {
        (void)skeleton_string_put(skeleton, args->text, &made->shapes[at].data, made->shapes[at].data_length);
    }
    for (unsigned int at = 0u; at < made->count.attachments; at += 1u)
    {
        Reddo2dAttachment *const one = &made->attachments[at];
        for (unsigned int each = 0u; each < REDDO2D_LINKED_TEXTS; each += 1u)
        {
            (void)skeleton_string_put(skeleton, args->text, &one->text[2u * each], one->text[(2u * each) + 1u]);
        }
        one->skin = place;
    }
    skeleton_lines_moved(skeleton, args->line, come->end_line - come->line + 1u);
    for (unsigned int at = 0u; at < count->attachments; at += 1u)
    {
        const unsigned int own = skeleton->attachments[at].skin;
        skeleton->attachments[at].skin += ((own != REDDO2D_NONE) && (own >= place)) ? 1u : 0u;
    }
    for (unsigned int at = 0u; at < count->keys; at += 1u)
    {
        Reddo2dKey *const key = &skeleton->keys[at];
        key->skin += (REDDO2D_TIMELINE_ATTACHED(key->timeline) && (key->skin >= place)) ? 1u : 0u;
    }
    come->first_link += count->links;
    skeleton_bodies_added(skeleton, made);
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = &skeleton->attachments[count->attachments], .src = made->attachments,
               .bytes = made->count.attachments * EMBED_SIZEOF(Reddo2dAttachment));
    skeleton->count.attachments += made->count.attachments;
    EMBED_CALL(memor.move_up, MemoriaCfg, .dst = &skeleton->skins[place + 1u], .src = &skeleton->skins[place],
               .bytes = (count->skins - place) * EMBED_SIZEOF(Reddo2dSkin));
    skeleton->count.skins += 1u;
    skeleton->skins[place] = *come;
    if (args->pieces_read != EMBED_NULL)
    {
        // an edit of several pieces finds the parents and checks the keys at its end
        return (skeleton_attachments_ordered(skeleton, args->owner) != REDDO2D_NO_CELL) ? REDDO2D_READ
                                                                                        : REDDO2D_NO_CELL;
    }
    unsigned int line = 0u;
    const int whole = (skeleton_attachments_sorted(skeleton, args->owner) == REDDO2D_READ) &&
                      (skeleton_deforms_resolved(skeleton, &line) == REDDO2D_READ);
    return whole ? REDDO2D_READ : REDDO2D_NO_CELL;
}

// The lines of `args` read into tables of their own by `read`, and put into the skeleton by `put`. The answer is
// REDDO2D_READ, or a refusal
static unsigned int block_come(const Reddo2dSkeletonCfg *args,
                               unsigned int (*read)(const Reddo2dSkeletonCfg *args, Reddo2dSkeleton *made),
                               unsigned int (*put)(const Reddo2dSkeletonCfg *args, Reddo2dSkeleton *made))
{
    Reddo2dSkeletonCounts counts;
    unsigned int answer = EMBED_CALL(reddo2d_skeleton.counted, Reddo2dSkeletonCfg, .text = args->text,
                                     .length = args->length, .counts_out = &counts);
    if (answer != REDDO2D_READ)
    {
        return answer;
    }
    // the tables of the lines of a text under REDDO2D_FILE_BYTES fit an embed_word
    void *const cell = g_platform_guard->temporary_buf_alloc(
        (embed_word)EMBED_CALL(reddo2d_skeleton.bytes, Reddo2dSkeletonCfg, .counts = &counts), args->owner);
    if (cell == EMBED_NULL)
    {
        return REDDO2D_NO_CELL;
    }
    Reddo2dSkeleton made;
    EMBED_CALL(reddo2d_skeleton.laid, Reddo2dSkeletonCfg, .counts = &counts, .cell = cell, .skeleton = &made);
    answer = ((counts.animations + counts.skins) == 1u) ? read(args, &made) : REDDO2D_UNKNOWN;
    answer = (answer == REDDO2D_READ) ? put(args, &made) : answer;
    g_platform_guard->buf_release(cell, args->owner);
    return answer;
}

unsigned int skeleton_put_animation_come(const Reddo2dSkeletonCfg *args)
{
    return block_inside(args->skeleton, args->line) ? REDDO2D_BLOCK
                                                    : block_come(args, block_animation_read, block_animation_put);
}

unsigned int skeleton_put_skin_come(const Reddo2dSkeletonCfg *args)
{
    return block_inside(args->skeleton, args->line) ? REDDO2D_BLOCK : block_come(args, block_skin_read, block_skin_put);
}
