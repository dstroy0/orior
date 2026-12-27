// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// edit_image.c: a region attachment for each image that drops on a bone, on a `slot` or on an attachment, as in Spine.
// A bone takes a new `slot` for each image, the last in the draw order. A `slot` takes each image, and it shows the
// first of them. The attachments go into the skin `default`.
//
// The attachment has the name of the image, with its folders, and the new `slot` has that name with no folder. A byte
// that a chain cannot have in a name becomes `-`, and the key `path` then names the image. The change is one run of the
// text, as that of a new attachment is (edit_attachment.c)
#include "edit_internal.h"

#include "cellularum_laboro/cellularum_laboro.h"

// the bytes of an image name that no name of the file takes. A dot begins a new link of a chain
#define IMAGE_REPLACED "\"\t\r\n.;"

// the names of an attachment: its `slot`, its own name, and the chain of the two
typedef struct
{
    char slot[REDDO2D_CHAIN_BYTES];
    char name[REDDO2D_CHAIN_BYTES];
    char chain[REDDO2D_CHAIN_BYTES];
} EditImage;

// the name `image` into `name`, with `-` for each byte of IMAGE_REPLACED. The answer is its bytes, 0 for one too long
static embed_word image_name_put(const char *image, char *name)
{
    const embed_word length = EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = image, .cap = REDDO2D_CHAIN_BYTES);
    if (length >= REDDO2D_CHAIN_BYTES)
    {
        return 0u;
    }
    EMBED_CALL(cellul.copy, CatenaFinitaCfg, .dst = name, .src = image, .cap = REDDO2D_CHAIN_BYTES);
    for (embed_word at = 0u; at < length; at += 1u)
    {
        // the jump ends on a byte of the set, or past the end
        at +=
            EMBED_CALL(cellul.span_not, CatenaFinitaCfg, .src = name + at, .cap = length - at, .other = IMAGE_REPLACED);
        name[at] = (at < length) ? '-' : '\0';
    }
    return length;
}

// `front`, a dot and `back` into `chain`: 1, or 0 where they do not fit
static int image_joined(char *chain, const char *front, const char *back)
{
    VerbaLinea line = mmgr_line_over(chain, REDDO2D_CHAIN_BYTES);
    mmgr_line_put(&line, front);
    mmgr_line_put(&line, ".");
    mmgr_line_put(&line, back);
    return mmgr_line_ok(&line) != EMBED_FALSE;
}

// 1 where no image of the `count` at `images` before this one has the chain of `one`, or its `slot` where `renewed` is
// 1
static int image_alone(const EditImage *images, unsigned int count, const EditImage *one, int renewed)
{
    int alone = 1;
    for (unsigned int at = 0u; alone && (at < count); at += 1u)
    {
        alone = EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = renewed ? images[at].slot : images[at].chain,
                           .other = renewed ? one->slot : one->chain, .cap = REDDO2D_CHAIN_BYTES) == EMBED_FALSE;
    }
    return alone;
}

// The names of the image `at` of `args` into its place in `images`. A name that is not free takes a number, on the new
// `slot` of a bone, or on the attachment of a `slot`. 1, or 0 where a name does not fit
static int image_named(const Reddo2dEditCfg *args, EditImage *images, unsigned int at)
{
    const Reddo2dSkeleton *const skeleton = args->skeleton_read;
    const int renewed = args->slot == REDDO2D_NONE;
    EditImage *const one = &images[at];
    char own[REDDO2D_CHAIN_BYTES];
    if (image_name_put(args->words_read[at], own) == 0u)
    {
        return 0;
    }
    const char *const slash =
        EMBED_CALL(cellul.chr_last, CatenaFinitaCfg, .src = own, .cap = REDDO2D_CHAIN_BYTES, .byte = '/');
    char stem[REDDO2D_CHAIN_BYTES];
    if (renewed && !image_joined(stem, skeleton->bones[args->bone].name, (slash != EMBED_NULL) ? (slash + 1) : own))
    {
        return 0;
    }
    EMBED_CALL(cellul.copy, CatenaFinitaCfg, .dst = one->slot, .src = renewed ? stem : skeleton->slots[args->slot].name,
               .cap = REDDO2D_CHAIN_BYTES);
    EMBED_CALL(cellul.copy, CatenaFinitaCfg, .dst = one->name, .src = own, .cap = REDDO2D_CHAIN_BYTES);
    // each name of the file, and each image before this one, takes at most one of the names that the walk tries
    const unsigned int names = skeleton->count.bones + skeleton->count.slots + skeleton->count.attachments + at + 1u;
    int fits = 1;
    int vacant = 0;
    for (unsigned int number = 1u; fits && !vacant && (number <= names); number += 1u)
    {
        fits = edit_name_numbered(renewed ? one->slot : one->name, renewed ? stem : own, number) &&
               image_joined(one->chain, one->slot, one->name);
        // a chain that names a thing of the file finds that thing, and not the attachment
        vacant = fits && edit_chain_vacant(skeleton, renewed ? one->slot : one->chain, "", 0u) &&
                 (renewed || edit_attachment_vacant(skeleton, args->slot, one->name)) &&
                 image_alone(images, at, one, renewed);
    }
    return vacant;
}

// The place `x`, `y` of `args` in the world as the place in the axes of the bone of `args`, into `place`. 1, or 0 where
// the matrix of the bone has no inverse. With no pose, the place is the origin of the bone
static int image_placed(const Reddo2dEditCfg *args, float place[2])
{
    place[0] = 0.0f;
    place[1] = 0.0f;
    if ((args->pose_read == EMBED_NULL) || (args->slot != REDDO2D_NONE))
    {
        return 1;
    }
    const Reddo2dPoseBone *const bone = &args->pose_read->bones[args->bone];
    const float across = args->x - bone->world_x;
    const float down = args->y - bone->world_y;
    const float whole = (bone->a * bone->d) - (bone->b * bone->c);
    if (arith_abs_f32(whole) <= EDIT_SMALL)
    {
        return 0;
    }
    place[0] = ((across * bone->d) - (down * bone->b)) / whole;
    place[1] = ((down * bone->a) - (across * bone->c)) / whole;
    return 1;
}

// The transform of a new region onto `out`: that of the region `source`, or the place `place` where it is EMBED_NULL
static void image_transform_put(VerbaLinea *out, const Reddo2dAttachment *source, const float place[2])
{
    static const char *const s_keys[5] = {" x", " y", " rotation", " scaleX", " scaleY"};
    _Static_assert((REDDO2D_ATTACHMENT_X == 0u) && (REDDO2D_ATTACHMENT_SCALE_Y == 4u),
                   "edit_image.c: the keys of a transform stand in the order of the values of an attachment");
    for (unsigned int key = 0u; key < 5u; key += 1u)
    {
        const double plain = (key >= REDDO2D_ATTACHMENT_SCALE_X) ? 1.0 : 0.0;
        const double put = (key <= REDDO2D_ATTACHMENT_Y) ? (double)edit_rounded(place[key], EDIT_DRAG) : plain;
        const double value = (source != EMBED_NULL) ? source->value[key] : put;
        if (value != plain)
        {
            mmgr_line_put(out, s_keys[key]);
            mmgr_line_ch(out, ' ');
            statement_value_put(out, value);
        }
    }
}

// the statements of the new slots, or that of the `slot` of `args` with the first image on show: 1, or 0
static int image_slots_put(const Reddo2dEditCfg *args, const EditPart *part, const EditImage *images)
{
    if (args->slot != REDDO2D_NONE)
    {
        return edit_slot_shown_put(args, part, images[0].name);
    }
    for (unsigned int at = 0u; at < args->count; at += 1u)
    {
        mmgr_line_put(args->out, "slot ");
        statement_name_put(args->out, images[at].slot);
        mmgr_line_put(args->out, " attachment ");
        statement_name_put(args->out, images[at].name);
        mmgr_line_ch(args->out, '\n');
    }
    return 1;
}

// the statements of the regions, in a new skin `default` where `held` is 0
static void image_regions_put(const Reddo2dEditCfg *args, const EditImage *images, const float place[2], int held)
{
    const Reddo2dSkeleton *const skeleton = args->skeleton_read;
    const Reddo2dAttachment *const target =
        (args->attachment < skeleton->count.attachments) ? &skeleton->attachments[args->attachment] : EMBED_NULL;
    // an attachment with vertices has no transform
    const Reddo2dAttachment *const source =
        ((target != EMBED_NULL) && (target->type == REDDO2D_ATTACHMENT_REGION)) ? target : EMBED_NULL;
    mmgr_line_put(args->out, held ? "" : "skin default\n");
    for (unsigned int at = 0u; at < args->count; at += 1u)
    {
        mmgr_line_put(args->out, "attachment ");
        statement_name_put(args->out, images[at].chain);
        mmgr_line_put(args->out, " region");
        if (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = images[at].name, .other = args->words_read[at],
                       .cap = REDDO2D_CHAIN_BYTES) == EMBED_FALSE)
        {
            mmgr_line_put(args->out, " path ");
            statement_name_put(args->out, args->words_read[at]);
        }
        image_transform_put(args->out, source, place);
        mmgr_line_ch(args->out, '\n');
    }
    mmgr_line_put(args->out, held ? "" : "end\n");
}

// the change with the names `images`: 1, or 0
static int image_run_put(const Reddo2dEditCfg *args, const EditImage *images)
{
    const Reddo2dSkeleton *const skeleton = args->skeleton_read;
    const int renewed = args->slot == REDDO2D_NONE;
    float place[2];
    if (!image_placed(args, place))
    {
        return 0;
    }
    int held = 0;
    EditPart slot = {.line = renewed ? edit_slot_line(skeleton) : skeleton->slots[args->slot].line};
    EditPart skin = {.line = edit_default_line(skeleton, &held)};
    edit_part_found(args, &slot, !renewed);
    edit_part_found(args, &skin, 0);
    // two parts at one line put the `slot` first
    const int skin_first = skin.at < slot.at;
    const EditPart *const parts[2] = {skin_first ? &skin : &slot, skin_first ? &slot : &skin};
    int put = 1;
    for (unsigned int part = 0u; part < 2u; part += 1u)
    {
        edit_part_led(args, parts, part);
        if (parts[part] == &slot)
        {
            put = image_slots_put(args, &slot, images) && put;
        }
        else
        {
            image_regions_put(args, images, place, held);
        }
    }
    edit_parts_ended(args, parts);
    *args->lines_out = skin.number + ((renewed && !skin_first) ? args->count : 0u) + (held ? 0u : 1u);
    return put && (mmgr_line_ok(args->out) != EMBED_FALSE);
}

int reddo2d_edit_image_made(const Reddo2dEditCfg *args)
{
    const Reddo2dSkeleton *const skeleton = args->skeleton_read;
    const int renewed = args->slot == REDDO2D_NONE;
    // the counts of a read lie inside the bounds
    if ((args->count == 0u) || (args->count > (REDDO2D_ATTACHMENTS - skeleton->count.attachments)) ||
        (renewed && (args->count > (REDDO2D_SLOTS - skeleton->count.slots))) ||
        (renewed ? (args->bone >= skeleton->count.bones) : (args->slot >= skeleton->count.slots)))
    {
        return 0;
    }
    EditImage *const images =
        g_platform_guard->temporary_buf_alloc((embed_word)args->count * EMBED_SIZEOF(EditImage), args->owner);
    int put = images != EMBED_NULL;
    for (unsigned int at = 0u; put && (at < args->count); at += 1u)
    {
        put = image_named(args, images, at);
    }
    put = put && image_run_put(args, images);
    if (images != EMBED_NULL)
    {
        g_platform_guard->buf_release(images, args->owner);
    }
    return put;
}
