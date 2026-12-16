// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// skeleton_attachment.c: the attachments of a skin of a skeleton, and their bodies. An attachment takes the keys of
// its type. A region can take shapes, and a polygon takes `vertices`. The `slot` of an attachment stays in its chain
// until the sort of the names, and skeleton_resolve.c finds it
#include "memoria_operor/memoria_operor.h"
#include "skeleton_internal.h"

// the keys of each type of attachment, and of a shape
static const SkeletonKey s_region_keys[] = {{"path", 0u, SKELETON_NAME, 0u},
                                            {"x", REDDO2D_ATTACHMENT_X, SKELETON_NUMBER, 0u},
                                            {"y", REDDO2D_ATTACHMENT_Y, SKELETON_NUMBER, 0u},
                                            {"rotation", REDDO2D_ATTACHMENT_ROTATION, SKELETON_NUMBER, 0u},
                                            {"scaleX", REDDO2D_ATTACHMENT_SCALE_X, SKELETON_NUMBER, 0u},
                                            {"scaleY", REDDO2D_ATTACHMENT_SCALE_Y, SKELETON_NUMBER, 0u},
                                            {"width", REDDO2D_ATTACHMENT_WIDTH, SKELETON_NUMBER, 0u},
                                            {"height", REDDO2D_ATTACHMENT_HEIGHT, SKELETON_NUMBER, 0u},
                                            {"color", REDDO2D_ATTACHMENT_COLOR, SKELETON_COLOR, 0u}};
static const SkeletonKey s_point_keys[] = {{"x", REDDO2D_ATTACHMENT_X, SKELETON_NUMBER, 0u},
                                           {"y", REDDO2D_ATTACHMENT_Y, SKELETON_NUMBER, 0u},
                                           {"rotation", REDDO2D_ATTACHMENT_ROTATION, SKELETON_NUMBER, 0u},
                                           {"color", REDDO2D_ATTACHMENT_COLOR, SKELETON_COLOR, 0u}};
static const SkeletonKey s_clipping_keys[] = {{"end", 0u, SKELETON_NAME, 0u},
                                              {"color", REDDO2D_ATTACHMENT_COLOR, SKELETON_COLOR, 0u}};
static const SkeletonKey s_shape_keys[] = {{"color", 0u, SKELETON_COLOR, 0u}, {"stroke", 1u, SKELETON_NUMBER, 0u}};
// the numbers of each kind of shape, in the order of the codes of the shapes
static const unsigned int s_shape_numbers[] = {4u, 6u, 8u, 2u, 4u, 3u, 4u, 0u};

// the keys of each type of attachment, in the order of the codes of the types, and whether the type takes a body
static const SkeletonKey *const s_type_keys[] = {s_region_keys, NULL, s_point_keys, s_clipping_keys};
static const unsigned int s_type_counts[] = {9u, 0u, 4u, 2u};
static const SkeletonKey s_box_keys[] = {{"color", REDDO2D_ATTACHMENT_COLOR, SKELETON_COLOR, 0u}};

// An attachment of the open skin, with its keys. The block becomes the body that can begin where the type takes one.
// The answer is REDDO2D_READ, or a refusal
unsigned int skeleton_attachment_read(SkeletonRead *read, const SkeletonWord *words, unsigned int count)
{
    Reddo2dSkeleton *const skeleton = read->skeleton;
    if (skeleton->count.attachments == skeleton->room.attachments)
    {
        return REDDO2D_TABLE_FULL;
    }
    Reddo2dAttachment *const attachment = &skeleton->attachments[skeleton->count.attachments];
    EMBED_CALL(memor.set, MemoriaCfg, .dst = attachment, .val = 0, .bytes = sizeof(*attachment));
    unsigned int answer = skeleton_named(words, count, attachment->name);
    answer = ((answer == REDDO2D_READ) && (count < 3u)) ? REDDO2D_WORD_COUNT : answer;
    answer = (answer == REDDO2D_READ) ? skeleton_code(words[2], SKELETON_WORDS_TYPE, &attachment->type) : answer;
    if (answer != REDDO2D_READ)
    {
        return answer;
    }
    attachment->skin = read->skin;
    attachment->line = read->line;
    attachment->first_shape = skeleton->count.shapes;
    attachment->first_number = skeleton->count.numbers;
    read->attachment = skeleton->count.attachments;
    skeleton->count.attachments += 1u;
    read->block = (attachment->type == REDDO2D_ATTACHMENT_POINT) ? SKELETON_SKIN : SKELETON_ATTACHMENT;
    const int box = attachment->type == REDDO2D_ATTACHMENT_BOUNDINGBOX;
    SkeletonRecord record =
        skeleton_record(box ? s_box_keys : s_type_keys[attachment->type], box ? 1u : s_type_counts[attachment->type],
                        attachment->value, &attachment->given);
    record.name = attachment->path;
    return skeleton_keys_read(read, words + 3u, count - 3u, &record);
}

// A shape of the region of the open attachment. The answer is REDDO2D_READ, or a refusal
static unsigned int skeleton_shape_read(SkeletonRead *read, const SkeletonWord *words, unsigned int count,
                                        unsigned int kind)
{
    Reddo2dSkeleton *const skeleton = read->skeleton;
    if (skeleton->count.shapes == skeleton->room.shapes)
    {
        return REDDO2D_TABLE_FULL;
    }
    Reddo2dShape *const shape = &skeleton->shapes[skeleton->count.shapes];
    EMBED_CALL(memor.set, MemoriaCfg, .dst = shape, .val = 0, .bytes = sizeof(*shape));
    shape->kind = kind;
    shape->color = 0x000000ffu;
    shape->line = read->line;
    const unsigned int numbers = (kind == REDDO2D_SHAPE_PATH) ? 1u : s_shape_numbers[kind];
    if (count < (numbers + 1u))
    {
        return REDDO2D_WORD_COUNT;
    }
    for (unsigned int at = 0u; (kind != REDDO2D_SHAPE_PATH) && (at < numbers); at += 1u)
    {
        double value = 0.0;
        if (skeleton_number(words[at + 1u], &value) != REDDO2D_READ)
        {
            return REDDO2D_NUMBER;
        }
        shape->number[at] = (float)value;
    }
    // the data lies inside the text, which is below REDDO2D_FILE_BYTES
    shape->data = (kind == REDDO2D_SHAPE_PATH) ? (unsigned int)(words[1].text - read->text) : 0u;
    shape->data_length = (kind == REDDO2D_SHAPE_PATH) ? words[1].length : 0u;
    double value[2] = {0.0, 0.0};
    unsigned int given = 0u;
    const SkeletonRecord record = skeleton_record(SKELETON_KEYS(s_shape_keys), value, &given);
    const unsigned int answer = skeleton_keys_read(read, words + numbers + 1u, count - numbers - 1u, &record);
    // a color is 32 bits, and a pen is a width of 0 or more
    shape->color = ((given & 1u) != 0u) ? (unsigned int)value[0] : shape->color;
    shape->stroke = (float)value[1];
    skeleton->attachments[read->attachment].shapes += 1u;
    skeleton->count.shapes += 1u;
    return ((answer == REDDO2D_READ) && (value[1] < 0.0)) ? REDDO2D_RANGE : answer;
}

// The numbers of a `vertices` of the open attachment. The answer is REDDO2D_READ, or a refusal
static unsigned int skeleton_vertices_read(SkeletonRead *read, const SkeletonWord *words, unsigned int count)
{
    Reddo2dSkeleton *const skeleton = read->skeleton;
    for (unsigned int at = 1u; at < count; at += 1u)
    {
        double value = 0.0;
        if (skeleton_number(words[at], &value) != REDDO2D_READ)
        {
            return REDDO2D_NUMBER;
        }
        if (skeleton->count.numbers == skeleton->room.numbers)
        {
            return REDDO2D_TABLE_FULL;
        }
        skeleton->numbers[skeleton->count.numbers] = (float)value;
        skeleton->count.numbers += 1u;
        skeleton->attachments[read->attachment].numbers += 1u;
    }
    return (count < 2u) ? REDDO2D_WORD_COUNT : REDDO2D_READ;
}

// A statement of the body of the open attachment: a shape of a region, or a `vertices`. The answer is REDDO2D_READ,
// REDDO2D_NONE for a statement that is no part of the body, or a refusal
unsigned int skeleton_body_read(SkeletonRead *read, const SkeletonWord *words, unsigned int count)
{
    const unsigned int type = read->skeleton->attachments[read->attachment].type;
    unsigned int kind = 0u;
    if ((type == REDDO2D_ATTACHMENT_REGION) && (skeleton_code(words[0], SKELETON_WORDS_SHAPE, &kind) == REDDO2D_READ))
    {
        read->block = SKELETON_BODY;
        return skeleton_shape_read(read, words, count, kind);
    }
    if ((type != REDDO2D_ATTACHMENT_REGION) && skeleton_word_is(words[0], "vertices"))
    {
        read->block = SKELETON_BODY;
        return skeleton_vertices_read(read, words, count);
    }
    return REDDO2D_NONE;
}
