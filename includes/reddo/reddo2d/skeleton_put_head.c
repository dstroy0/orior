// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// skeleton_put_head.c: the statement of a skin or of an animation put into the tables of its skeleton, for the
// statement at its line. What its block has stays
#include "cellularum_laboro/cellularum_laboro.h"
#include "memoria_operor/memoria_operor.h"
#include "skeleton_internal.h"

// the order of two names, each REDDO2D_CHAIN_BYTES bytes
static int head_name_order(const char *one, const char *other)
{
    return (int)EMBED_CALL(memor.cmp, MemoriaCfg, .src = one, .other = other, .bytes = REDDO2D_CHAIN_BYTES);
}

unsigned int skeleton_put_head_found(const Reddo2dSkeleton *skeleton, unsigned int line)
{
    unsigned int found = REDDO2D_NONE;
    for (unsigned int at = 0u; at < skeleton->count.skins; at += 1u)
    {
        found = (skeleton->skins[at].line == line) ? REDDO2D_SKELETON_PLACE(REDDO2D_SKELETON_SKIN, at) : found;
    }
    for (unsigned int at = 0u; at < skeleton->count.animations; at += 1u)
    {
        found =
            (skeleton->animations[at].line == line) ? REDDO2D_SKELETON_PLACE(REDDO2D_SKELETON_ANIMATION, at) : found;
    }
    return found;
}

// The name of the record at `place` in the table of names made `name`. The names between its old place and its new one
// move by one. 1, or 0 where another record has the name
static int head_named(Reddo2dSkeleton *skeleton, unsigned int place, const char *name)
{
    Reddo2dNameKey *const names = skeleton->names;
    unsigned int old = 0u;
    unsigned int now = 0u;
    for (unsigned int at = 0u; at < skeleton->count.names; at += 1u)
    {
        const int own = names[at].place == place;
        const int order = head_name_order(names[at].name, name);
        if (!own && (order == 0))
        {
            return 0;
        }
        old = own ? at : old;
        now += (!own && (order < 0)) ? 1u : 0u;
    }
    if (now < old)
    {
        EMBED_CALL(memor.move_up, MemoriaCfg, .dst = &names[now + 1u], .src = &names[now],
                   .bytes = (old - now) * sizeof(Reddo2dNameKey));
    }
    if (now > old)
    {
        EMBED_CALL(memor.move_down, MemoriaCfg, .dst = &names[old], .src = &names[old + 1u],
                   .bytes = (now - old) * sizeof(Reddo2dNameKey));
    }
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = names[now].name, .src = name, .bytes = REDDO2D_CHAIN_BYTES);
    names[now].place = place;
    return 1;
}

// The skin `at` made the one of `made`, with its links in the place of the old ones. The answer is REDDO2D_READ, or a
// refusal that leaves the tables as they were
static unsigned int head_skin_put(const Reddo2dSkeletonCfg *args, Reddo2dSkeleton *made, unsigned int at)
{
    Reddo2dSkeleton *const skeleton = args->skeleton;
    Reddo2dSkin *const old = &skeleton->skins[at];
    Reddo2dSkin *const come = &made->skins[0];
    const int named = head_name_order(old->name, come->name) == 0;
    unsigned int line = 0u;
    const unsigned int answer = skeleton_skins_resolved(made, args->text, &line);
    if ((answer != REDDO2D_READ) || (!named && (args->way != REDDO2D_PIECES_RENAME)) ||
        ((skeleton->count.links - old->links + come->links) > skeleton->room.links) ||
        !head_named(skeleton, REDDO2D_SKELETON_PLACE(REDDO2D_SKELETON_SKIN, at), come->name))
    {
        // the keys and the linked meshes hold the name of a skin
        return (answer != REDDO2D_READ) ? answer : REDDO2D_UNKNOWN;
    }
    const unsigned int links[2] = {(old->links != 0u) ? old->first_link : skeleton->count.links,
                                   (old->links != 0u) ? (old->first_link + old->links) : skeleton->count.links};
    come->end_line = old->end_line;
    // a skin with no links has the place 0, as the read of a text gives it
    old->links = 0u;
    skeleton_links_replaced(skeleton, made, links);
    come->first_link += (come->links != 0u) ? links[0] : 0u;
    *old = *come;
    return REDDO2D_READ;
}

// The animation `at` made the one of `made`, with the keys of the old one. The answer is REDDO2D_READ, or a refusal
// that leaves the tables as they were
static unsigned int head_animation_put(const Reddo2dSkeletonCfg *args, const Reddo2dSkeleton *made, unsigned int at)
{
    Reddo2dAnimation *const old = &args->skeleton->animations[at];
    Reddo2dAnimation come = made->animations[0];
    // the last check of an edit of several pieces has the start, as the keys can come after the statement
    const int starts = (args->pieces_read != NULL) || (come.start <= old->duration);
    if (!starts || !head_named(args->skeleton, REDDO2D_SKELETON_PLACE(REDDO2D_SKELETON_ANIMATION, at), come.name))
    {
        return REDDO2D_UNKNOWN;
    }
    come.first_key = old->first_key;
    come.keys = old->keys;
    come.duration = old->duration;
    come.end_line = old->end_line;
    come.from = 0u;
    *old = come;
    return REDDO2D_READ;
}

unsigned int skeleton_put_headed(const Reddo2dSkeletonCfg *args, Reddo2dSkeleton *made, unsigned int place)
{
    made->names = args->skeleton->names;
    made->count.names = args->skeleton->count.names;
    SkeletonRead read = {
        .skeleton = made, .text = args->text, .walk = 1u, .line = args->line - 1u, .headed = 1, .block = SKELETON_TOP};
    const unsigned int answer = skeleton_walked(&read, 0u, args->length);
    const int skin = REDDO2D_SKELETON_KIND(place) == REDDO2D_SKELETON_SKIN;
    // the run is one statement, which opens the block again
    const int one = (read.line == args->line) && (made->count.skins == (skin ? 1u : 0u)) &&
                    (made->count.animations == (skin ? 0u : 1u));
    if ((answer != REDDO2D_READ) || !one)
    {
        return (answer != REDDO2D_READ) ? answer : REDDO2D_UNKNOWN;
    }
    return skin ? head_skin_put(args, made, REDDO2D_SKELETON_INDEX(place))
                : head_animation_put(args, made, REDDO2D_SKELETON_INDEX(place));
}
