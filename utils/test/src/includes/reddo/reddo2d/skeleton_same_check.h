// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// skeleton_same_check.h: whether two skeletons have the same records. The bodies, the links and the texts of a record
// can lie at two places of their tables, and then their content counts
#ifndef SKELETON_SAME_CHECK_H
#define SKELETON_SAME_CHECK_H
#include "../../../../../../includes/reddo/reddo2d/skeleton.h"

#include "memoria_operor/memoria_operor.h"

static int bytes_same(const void *one, const void *other, embed_word bytes)
{
    return (bytes == 0u) || (EMBED_CALL(memor.cmp, MemoriaCfg, .src = one, .other = other, .bytes = bytes) == 0);
}

// 1 where the event `at` is one in both. Its texts can lie at two places
static int event_same(const Reddo2dSkeleton *one, const Reddo2dSkeleton *other, unsigned int at)
{
    Reddo2dEvent own = one->events[at];
    Reddo2dEvent held = other->events[at];
    int same = 1;
    for (unsigned int text = 0u; text < 4u; text += 2u)
    {
        same = same && ((own.text[text] == 0u) == (held.text[text] == 0u)) &&
               (own.text[text + 1u] == held.text[text + 1u]) &&
               bytes_same(&one->strings[own.text[text]], &other->strings[held.text[text]], own.text[text + 1u]);
        own.text[text] = 0u;
        held.text[text] = 0u;
    }
    return same && bytes_same(&own, &held, EMBED_SIZEOF(own));
}

// 1 where the `count` numbers from `one_at` on in one are those from `other_at` on in the other
static int numbers_same(const Reddo2dSkeleton *one, unsigned int one_at, const Reddo2dSkeleton *other,
                        unsigned int other_at, unsigned int count)
{
    return bytes_same(&one->numbers[one_at], &other->numbers[other_at], count * EMBED_SIZEOF(float));
}

// the same for the links
static int links_same(const Reddo2dSkeleton *one, unsigned int one_at, const Reddo2dSkeleton *other,
                      unsigned int other_at, unsigned int count)
{
    return bytes_same(&one->links[one_at], &other->links[other_at], count * EMBED_SIZEOF(unsigned int));
}

// 1 where the shapes at `own` and `held` are one in both. The data of a path can lie at two places
static int shape_same(const Reddo2dSkeleton *one, unsigned int own, const Reddo2dSkeleton *other, unsigned int held)
{
    Reddo2dShape left = one->shapes[own];
    Reddo2dShape right = other->shapes[held];
    const int same = (left.data_length == right.data_length) &&
                     bytes_same(&one->strings[left.data], &other->strings[right.data], left.data_length);
    left.data = 0u;
    right.data = 0u;
    return same && bytes_same(&left, &right, EMBED_SIZEOF(left));
}

// 1 where the attachment `at` is one in both, with its body and its texts. Each of them can lie at two places
static int attachment_same(const Reddo2dSkeleton *one, const Reddo2dSkeleton *other, unsigned int at)
{
    Reddo2dAttachment own = one->attachments[at];
    Reddo2dAttachment held = other->attachments[at];
    int same = (own.shapes == held.shapes) && (own.numbers == held.numbers) && (own.uvs == held.uvs) &&
               (own.triangles == held.triangles) && (own.edges == held.edges) && (own.lengths == held.lengths) &&
               (own.binds == held.binds) && (own.links == held.links) &&
               numbers_same(one, own.first_number, other, held.first_number, own.numbers) &&
               numbers_same(one, own.first_uv, other, held.first_uv, own.uvs) &&
               numbers_same(one, own.first_triangle, other, held.first_triangle, own.triangles) &&
               numbers_same(one, own.first_edge, other, held.first_edge, own.edges) &&
               numbers_same(one, own.first_length, other, held.first_length, own.lengths) &&
               numbers_same(one, own.first_bind, other, held.first_bind, REDDO2D_BIND_NUMBERS * own.binds) &&
               links_same(one, own.first_link, other, held.first_link, own.links) &&
               links_same(one, own.first_bind_link, other, held.first_bind_link, own.binds);
    for (unsigned int shape = 0u; same && (shape < own.shapes); shape += 1u)
    {
        same = shape_same(one, own.first_shape + shape, other, held.first_shape + shape);
    }
    for (unsigned int text = 0u; same && (text < (2u * REDDO2D_LINKED_TEXTS)); text += 2u)
    {
        same = (own.text[text + 1u] == held.text[text + 1u]) &&
               bytes_same(&one->strings[own.text[text]], &other->strings[held.text[text]], own.text[text + 1u]);
    }
    Reddo2dAttachment *const both[2] = {&own, &held};
    for (unsigned int each = 0u; each < 2u; each += 1u)
    {
        unsigned int *const places[9] = {
            &both[each]->first_shape,    &both[each]->first_number, &both[each]->first_uv,
            &both[each]->first_triangle, &both[each]->first_edge,   &both[each]->first_length,
            &both[each]->first_bind,     &both[each]->first_link,   &both[each]->first_bind_link};
        for (unsigned int place = 0u; place < 9u; place += 1u)
        {
            *places[place] = 0u;
        }
        for (unsigned int text = 0u; text < REDDO2D_LINKED_TEXTS; text += 1u)
        {
            both[each]->text[2u * text] = 0u;
        }
    }
    return same && bytes_same(&own, &held, EMBED_SIZEOF(own));
}

// 1 where the constraint `at` is one in both, with its links
static int constraint_same(const Reddo2dSkeleton *one, const Reddo2dSkeleton *other, unsigned int at)
{
    Reddo2dConstraint own = one->constraints[at];
    Reddo2dConstraint held = other->constraints[at];
    const int same = (own.links == held.links) && links_same(one, own.first_link, other, held.first_link, own.links);
    own.first_link = 0u;
    held.first_link = 0u;
    return same && bytes_same(&own, &held, EMBED_SIZEOF(own));
}

// 1 where the skin `at` is one in both, with its links
static int skin_same(const Reddo2dSkeleton *one, const Reddo2dSkeleton *other, unsigned int at)
{
    Reddo2dSkin own = one->skins[at];
    Reddo2dSkin held = other->skins[at];
    const int same = (own.links == held.links) && links_same(one, own.first_link, other, held.first_link, own.links);
    own.first_link = 0u;
    held.first_link = 0u;
    return same && bytes_same(&own, &held, EMBED_SIZEOF(own));
}

// 1 where the key `at` is one in both. The offsets of a deform key and the string of an event key can lie at two places
static int key_same(const Reddo2dSkeleton *one, const Reddo2dSkeleton *other, unsigned int at)
{
    Reddo2dKey own = one->keys[at];
    Reddo2dKey held = other->keys[at];
    int same = own.timeline == held.timeline;
    if (same && (own.timeline == REDDO2D_TIMELINE_DEFORM))
    {
        // the places and the count are whole numbers of an unsigned int
        same =
            (own.value[REDDO2D_DEFORM_COUNT] == held.value[REDDO2D_DEFORM_COUNT]) &&
            numbers_same(one, (unsigned int)own.value[REDDO2D_DEFORM_FIRST], other,
                         (unsigned int)held.value[REDDO2D_DEFORM_FIRST], (unsigned int)own.value[REDDO2D_DEFORM_COUNT]);
        own.value[REDDO2D_DEFORM_FIRST] = 0.0;
        held.value[REDDO2D_DEFORM_FIRST] = 0.0;
    }
    same = same && ((own.text[0] == 0u) == (held.text[0] == 0u)) && (own.text[1] == held.text[1]) &&
           bytes_same(&one->strings[own.text[0]], &other->strings[held.text[0]], own.text[1]);
    own.text[0] = 0u;
    held.text[0] = 0u;
    return same && bytes_same(&own, &held, EMBED_SIZEOF(own));
}

// 1 where each record of `one` is that of `other`
static int skeleton_same(const Reddo2dSkeleton *one, const Reddo2dSkeleton *other)
{
    int same = (one->count.bones == other->count.bones) && (one->count.slots == other->count.slots) &&
               (one->count.constraints == other->count.constraints) && (one->count.events == other->count.events) &&
               (one->count.tags == other->count.tags) && (one->count.psds == other->count.psds) &&
               (one->count.keys == other->count.keys) && (one->count.skins == other->count.skins) &&
               (one->count.names == other->count.names) && (one->count.attachments == other->count.attachments) &&
               (one->count.animations == other->count.animations) &&
               bytes_same(one->bones, other->bones, one->count.bones * EMBED_SIZEOF(Reddo2dBone)) &&
               bytes_same(one->slots, other->slots, one->count.slots * EMBED_SIZEOF(Reddo2dSlot)) &&
               bytes_same(one->tags, other->tags, one->count.tags * EMBED_SIZEOF(Reddo2dTag)) &&
               bytes_same(one->psds, other->psds, one->count.psds * EMBED_SIZEOF(Reddo2dPsd)) &&
               bytes_same(one->names, other->names, one->count.names * EMBED_SIZEOF(Reddo2dNameKey)) &&
               bytes_same(one->animations, other->animations, one->count.animations * EMBED_SIZEOF(Reddo2dAnimation));
    for (unsigned int at = 0u; same && (at < one->count.events); at += 1u)
    {
        same = event_same(one, other, at);
    }
    for (unsigned int at = 0u; same && (at < one->count.constraints); at += 1u)
    {
        same = constraint_same(one, other, at);
    }
    for (unsigned int at = 0u; same && (at < one->count.skins); at += 1u)
    {
        same = skin_same(one, other, at);
    }
    for (unsigned int at = 0u; same && (at < one->count.attachments); at += 1u)
    {
        same = attachment_same(one, other, at);
    }
    for (unsigned int at = 0u; same && (at < one->count.keys); at += 1u)
    {
        same = key_same(one, other, at);
    }
    return same;
}

#endif
