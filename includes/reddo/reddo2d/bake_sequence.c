// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// bake_sequence.c: the images of a bake. An attachment has one image, and one with a sequence has an image for each of
// its frames. The name of such an image is `path` and the number of the frame, as Sequence of Spine makes it.
//
// The regions of a bake are its records. The first records are those of the attachments, in their order. The record of
// an attachment with a sequence has the image of its setup frame. Then come the records of the frames of each
// sequence. The bake thus finds, paints and places each image once, and a frame takes the record that its pose shows
#include "bake_internal.h"
#include "verba_scribo/verba_linea.h"

unsigned int bake_sequence_images(const Reddo2dAttachment *attachment)
{
    // the read holds the count of a sequence from 1 to REDDO2D_SEQUENCE_IMAGES
    return ((attachment->given & (1u << REDDO2D_ATTACHMENT_SEQUENCE_COUNT)) != 0u)
               ? (unsigned int)attachment->value[REDDO2D_ATTACHMENT_SEQUENCE_COUNT]
               : 0u;
}

unsigned int bake_records_counted(const Reddo2dSkeleton *skeleton)
{
    unsigned int records = skeleton->count.attachments;
    for (unsigned int at = 0u; at < skeleton->count.attachments; at += 1u)
    {
        // the attachments and the images of each are at most 1024, and their product is far inside an unsigned int
        records += bake_sequence_images(&skeleton->attachments[at]);
    }
    return records;
}

void bake_records_laid(Bake *bake)
{
    const Reddo2dSkeleton *const skeleton = bake->skeleton;
    unsigned int next = skeleton->count.attachments;
    for (unsigned int at = 0u; at < skeleton->count.attachments; at += 1u)
    {
        const Reddo2dAttachment *const attachment = &skeleton->attachments[at];
        const unsigned int images = bake_sequence_images(attachment);
        bake->regions[at].attachment = at;
        // the read holds the setup frame below the count of the images
        bake->regions[at].image_index = (unsigned int)attachment->value[REDDO2D_ATTACHMENT_SEQUENCE_SETUP];
        bake->regions[at].first_image = next;
        for (unsigned int index = 0u; index < images; index += 1u)
        {
            bake->regions[next + index].attachment = at;
            bake->regions[next + index].image_index = index;
        }
        next += images;
    }
}

const Reddo2dAttachment *bake_attachment_of(const Bake *bake, unsigned int at)
{
    return &bake->skeleton->attachments[bake->regions[at].attachment];
}

unsigned int bake_record_shown(const Bake *bake, unsigned int slot)
{
    const Reddo2dPoseSlot *const posed = &bake->pose.slots[slot];
    const unsigned int at = posed->attachment;
    const unsigned int images = bake_sequence_images(&bake->skeleton->attachments[at]);
    if ((images == 0u) || (posed->sequence == REDDO2D_NONE))
    {
        return at;
    }
    const unsigned int index = (posed->sequence < images) ? posed->sequence : (images - 1u);
    return bake->regions[at].first_image + index;
}

unsigned int bake_image_found(const Reddo2dBakeCfg *args, const Reddo2dAttachment *attachment, unsigned int index,
                              const char *end, unsigned int *source)
{
    char name[REDDO2D_CHAIN_BYTES];
    VerbaLinea line = mmgr_line_over(name, REDDO2D_CHAIN_BYTES);
    mmgr_line_put(&line, attachment->path);
    if (bake_sequence_images(attachment) != 0u)
    {
        // the start and the digits are small whole numbers, which the read holds
        const unsigned int start = (unsigned int)attachment->value[REDDO2D_ATTACHMENT_SEQUENCE_START];
        const unsigned int digits = (unsigned int)attachment->value[REDDO2D_ATTACHMENT_SEQUENCE_DIGITS];
        mmgr_line_decimal(&line, (embed_u64)start + index, (digits == 0u) ? 1u : digits);
    }
    mmgr_line_put(&line, end);
    *source = REDDO2D_NONE;
    if (mmgr_line_finish(&line) == 0u)
    {
        return BAKE_NONE;
    }
    *source = (args->art_read != EMBED_NULL) ? EMBED_CALL(reddo2d_svg_document.group, Reddo2dSvgDocumentCfg,
                                                          .document_read = args->art_read, .name = name)
                                             : REDDO2D_NONE;
    if (*source != REDDO2D_NONE)
    {
        return BAKE_GROUP;
    }
    *source = (args->parts_read != EMBED_NULL)
                  ? EMBED_CALL(reddo2d_png_art.imaged, Reddo2dPngArtCfg, .parts_read = args->parts_read,
                               .count = args->parts_count, .name = name)
                  : REDDO2D_NONE;
    return (*source != REDDO2D_NONE) ? BAKE_PART : BAKE_NONE;
}
