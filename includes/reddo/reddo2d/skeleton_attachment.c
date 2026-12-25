// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// skeleton_attachment.c: the attachments of a skin of a skeleton, and their bodies. An attachment takes the keys of
// its type. A region can take shapes, and a polygon takes `vertices`. A mesh takes `uvs`, `triangles` and `vertices`,
// and a path takes `lengths` and `vertices`, as the JSON format of Spine gives them. The `slot` of an attachment stays
// in its chain until the sort of the names, and skeleton_resolve.c finds it.
//
// Each list of a body is one run of the table of numbers. More lines of a list add to its run, and a list that another
// run comes between is a refusal. A vertex of a mesh with weights names each of its bones by its chain. The table of
// links takes the place of each name in the text
#include "memoria_operor/memoria_operor.h"
#include "skeleton_internal.h"

// the least determinant of the matrix of a `bind`
#define SKELETON_BIND_LEAST 0.000000001

// the keys of the sequence of an attachment, and their count
#define SKELETON_SEQUENCE_KEYS                                                                                         \
    {"count", REDDO2D_ATTACHMENT_SEQUENCE_COUNT, STATEMENT_NUMBER, 0u},                                                \
        {"start", REDDO2D_ATTACHMENT_SEQUENCE_START, STATEMENT_NUMBER, 0u},                                            \
        {"digits", REDDO2D_ATTACHMENT_SEQUENCE_DIGITS, STATEMENT_NUMBER, 0u},                                          \
        {"setup", REDDO2D_ATTACHMENT_SEQUENCE_SETUP, STATEMENT_NUMBER, 0u}
// the key of `Export`, which each type of attachment has
#define SKELETON_EXPORT_KEY {"export", REDDO2D_ATTACHMENT_EXPORT, STATEMENT_TRUTH, 0u}
// the keys of each type of attachment, and of a shape
static const StatementKey s_region_keys[] = {{"path", 0u, STATEMENT_NAME, 0u},
                                             {"x", REDDO2D_ATTACHMENT_X, STATEMENT_NUMBER, 0u},
                                             {"y", REDDO2D_ATTACHMENT_Y, STATEMENT_NUMBER, 0u},
                                             {"rotation", REDDO2D_ATTACHMENT_ROTATION, STATEMENT_NUMBER, 0u},
                                             {"scaleX", REDDO2D_ATTACHMENT_SCALE_X, STATEMENT_NUMBER, 0u},
                                             {"scaleY", REDDO2D_ATTACHMENT_SCALE_Y, STATEMENT_NUMBER, 0u},
                                             {"width", REDDO2D_ATTACHMENT_WIDTH, STATEMENT_NUMBER, 0u},
                                             {"height", REDDO2D_ATTACHMENT_HEIGHT, STATEMENT_NUMBER, 0u},
                                             {"color", REDDO2D_ATTACHMENT_COLOR, STATEMENT_COLOR, 0u},
                                             SKELETON_EXPORT_KEY,
                                             SKELETON_SEQUENCE_KEYS};
static const StatementKey s_point_keys[] = {{"x", REDDO2D_ATTACHMENT_X, STATEMENT_NUMBER, 0u},
                                            {"y", REDDO2D_ATTACHMENT_Y, STATEMENT_NUMBER, 0u},
                                            {"rotation", REDDO2D_ATTACHMENT_ROTATION, STATEMENT_NUMBER, 0u},
                                            {"color", REDDO2D_ATTACHMENT_COLOR, STATEMENT_COLOR, 0u},
                                            SKELETON_EXPORT_KEY};
static const StatementKey s_clipping_keys[] = {
    {"end", 0u, STATEMENT_NAME, 0u}, {"color", REDDO2D_ATTACHMENT_COLOR, STATEMENT_COLOR, 0u}, SKELETON_EXPORT_KEY};
static const StatementKey s_mesh_keys[] = {{"path", 0u, STATEMENT_NAME, 0u},
                                           {"rotation", REDDO2D_ATTACHMENT_ROTATION, STATEMENT_NUMBER, 0u},
                                           {"scaleX", REDDO2D_ATTACHMENT_SCALE_X, STATEMENT_NUMBER, 0u},
                                           {"scaleY", REDDO2D_ATTACHMENT_SCALE_Y, STATEMENT_NUMBER, 0u},
                                           {"width", REDDO2D_ATTACHMENT_WIDTH, STATEMENT_NUMBER, 0u},
                                           {"height", REDDO2D_ATTACHMENT_HEIGHT, STATEMENT_NUMBER, 0u},
                                           {"color", REDDO2D_ATTACHMENT_COLOR, STATEMENT_COLOR, 0u},
                                           {"hull", REDDO2D_ATTACHMENT_HULL, STATEMENT_NUMBER, 0u},
                                           {"wireframe", REDDO2D_ATTACHMENT_WIREFRAME, STATEMENT_TRUTH, 0u},
                                           SKELETON_EXPORT_KEY,
                                           SKELETON_SEQUENCE_KEYS};
static const StatementKey s_linked_keys[] = {{"path", 0u, STATEMENT_NAME, 0u},
                                             {"parent", REDDO2D_LINKED_PARENT, STATEMENT_TEXT, 0u},
                                             {"skin", REDDO2D_LINKED_SKIN, STATEMENT_TEXT, 0u},
                                             {"timelines", REDDO2D_ATTACHMENT_TIMELINES, STATEMENT_TRUTH, 0u},
                                             {"width", REDDO2D_ATTACHMENT_WIDTH, STATEMENT_NUMBER, 0u},
                                             {"height", REDDO2D_ATTACHMENT_HEIGHT, STATEMENT_NUMBER, 0u},
                                             {"color", REDDO2D_ATTACHMENT_COLOR, STATEMENT_COLOR, 0u},
                                             SKELETON_EXPORT_KEY,
                                             SKELETON_SEQUENCE_KEYS};
static const StatementKey s_path_keys[] = {{"closed", REDDO2D_ATTACHMENT_CLOSED, STATEMENT_TRUTH, 0u},
                                           {"constantSpeed", REDDO2D_ATTACHMENT_CONSTANT_SPEED, STATEMENT_TRUTH, 0u},
                                           {"color", REDDO2D_ATTACHMENT_COLOR, STATEMENT_COLOR, 0u},
                                           SKELETON_EXPORT_KEY};
static const StatementKey s_shape_keys[] = {{"color", 0u, STATEMENT_COLOR, 0u}, {"stroke", 1u, STATEMENT_NUMBER, 0u}};
// the numbers of each kind of shape, in the order of the codes of the shapes
static const unsigned int s_shape_numbers[] = {4u, 6u, 8u, 2u, 4u, 3u, 4u, 0u};

// the keys of each type of attachment, in the order of the codes of the types, and whether the type takes a body
static const StatementKey *const s_type_keys[] = {s_region_keys, NULL,          s_point_keys, s_clipping_keys,
                                                  s_mesh_keys,   s_linked_keys, s_path_keys};
static const unsigned int s_type_counts[] = {14u, 0u, 5u, 3u, 14u, 12u, 4u};
static const StatementKey s_box_keys[] = {{"color", REDDO2D_ATTACHMENT_COLOR, STATEMENT_COLOR, 0u},
                                          SKELETON_EXPORT_KEY};

// An attachment of the open skin, with its keys. The block becomes the body that can begin where the type takes one.
// The answer is REDDO2D_READ, or a refusal
unsigned int skeleton_attachment_read(SkeletonRead *read, const StatementWord *words, unsigned int count)
{
    Reddo2dSkeleton *const skeleton = read->skeleton;
    if (skeleton->count.attachments == skeleton->room.attachments)
    {
        return REDDO2D_TABLE_FULL;
    }
    Reddo2dAttachment *const attachment = &skeleton->attachments[skeleton->count.attachments];
    EMBED_CALL(memor.set, MemoriaCfg, .dst = attachment, .val = 0, .bytes = sizeof(*attachment));
    unsigned int answer = statement_named(words, count, attachment->name);
    answer = ((answer == REDDO2D_READ) && (count < 3u)) ? REDDO2D_WORD_COUNT : answer;
    answer = (answer == REDDO2D_READ)
                 ? statement_code(words[2], &skeleton_words()[SKELETON_WORDS_TYPE], &attachment->type)
                 : answer;
    if (answer != REDDO2D_READ)
    {
        return answer;
    }
    attachment->skin = read->skin;
    attachment->line = read->line;
    attachment->first_shape = skeleton->count.shapes;
    attachment->first_number = skeleton->count.numbers;
    attachment->parent = REDDO2D_NONE;
    read->attachment = skeleton->count.attachments;
    skeleton->count.attachments += 1u;
    const int bodiless =
        (attachment->type == REDDO2D_ATTACHMENT_POINT) || (attachment->type == REDDO2D_ATTACHMENT_LINKEDMESH);
    read->block = bodiless ? SKELETON_SKIN : SKELETON_ATTACHMENT;
    const int box = attachment->type == REDDO2D_ATTACHMENT_BOUNDINGBOX;
    StatementRecord record =
        statement_record(box ? s_box_keys : s_type_keys[attachment->type], box ? 2u : s_type_counts[attachment->type],
                         attachment->value, &attachment->given);
    record.name = attachment->path;
    record.text = attachment->text;
    return statement_keys_read(read->text, skeleton_words(), words + 3u, count - 3u, &record);
}

unsigned int skeleton_placeholder_read(SkeletonRead *read, const StatementWord *words, unsigned int count)
{
    Reddo2dSkeleton *const skeleton = read->skeleton;
    if (skeleton->count.attachments == skeleton->room.attachments)
    {
        return REDDO2D_TABLE_FULL;
    }
    Reddo2dAttachment *const attachment = &skeleton->attachments[skeleton->count.attachments];
    EMBED_CALL(memor.set, MemoriaCfg, .dst = attachment, .val = 0, .bytes = sizeof(*attachment));
    const unsigned int answer = (count != 2u) ? REDDO2D_WORD_COUNT : statement_named(words, count, attachment->name);
    if (answer != REDDO2D_READ)
    {
        return answer;
    }
    attachment->type = REDDO2D_ATTACHMENT_PLACEHOLDER;
    attachment->skin = REDDO2D_NONE;
    attachment->line = read->line;
    attachment->first_shape = skeleton->count.shapes;
    attachment->first_number = skeleton->count.numbers;
    attachment->parent = REDDO2D_NONE;
    skeleton->count.attachments += 1u;
    return REDDO2D_READ;
}

// A shape of the region of the open attachment. The answer is REDDO2D_READ, or a refusal
static unsigned int skeleton_shape_read(SkeletonRead *read, const StatementWord *words, unsigned int count,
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
        if (statement_number(words[at + 1u], &value) != REDDO2D_READ)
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
    const StatementRecord record = statement_record(STATEMENT_KEYS(s_shape_keys), value, &given);
    const unsigned int answer =
        statement_keys_read(read->text, skeleton_words(), words + numbers + 1u, count - numbers - 1u, &record);
    // a color is 32 bits, and a pen is a width of 0 or more
    shape->color = ((given & 1u) != 0u) ? (unsigned int)value[0] : shape->color;
    shape->stroke = (float)value[1];
    skeleton->attachments[read->attachment].shapes += 1u;
    skeleton->count.shapes += 1u;
    return ((answer == REDDO2D_READ) && (value[1] < 0.0)) ? REDDO2D_RANGE : answer;
}

// The run from `*first` of `*put` rows of a table whose count is `count`, opened or carried on. The answer is
// REDDO2D_READ, or REDDO2D_TWICE where another run lies after it
static unsigned int skeleton_run_opened(unsigned int *first, unsigned int put, unsigned int count)
{
    if ((put != 0u) && ((*first + put) != count))
    {
        return REDDO2D_TWICE;
    }
    *first = (put == 0u) ? count : *first;
    return REDDO2D_READ;
}

// The number `value` put at the end of the table of numbers, and `*put` moved on. The answer is REDDO2D_READ, or
// REDDO2D_TABLE_FULL
static unsigned int skeleton_number_put(Reddo2dSkeleton *skeleton, double value, unsigned int *put)
{
    if (skeleton->count.numbers == skeleton->room.numbers)
    {
        return REDDO2D_TABLE_FULL;
    }
    skeleton->numbers[skeleton->count.numbers] = (float)value;
    skeleton->count.numbers += 1u;
    *put += 1u;
    return REDDO2D_READ;
}

// The numbers of the words after the first put on the run from `*first` of `*put` numbers. The answer is REDDO2D_READ,
// or a refusal
static unsigned int skeleton_run_put(SkeletonRead *read, const StatementWord *words, unsigned int count,
                                     unsigned int *first, unsigned int *put)
{
    Reddo2dSkeleton *const skeleton = read->skeleton;
    unsigned int answer = (count < 2u) ? REDDO2D_WORD_COUNT : skeleton_run_opened(first, *put, skeleton->count.numbers);
    for (unsigned int at = 1u; (answer == REDDO2D_READ) && (at < count); at += 1u)
    {
        double value = 0.0;
        answer = statement_number(words[at], &value);
        answer = (answer == REDDO2D_READ) ? skeleton_number_put(skeleton, value, put) : answer;
    }
    return answer;
}

// The vertices of a mesh with weights. Each vertex is the count of its bones, then the chain of each bone with x, y
// and the weight. The answer is REDDO2D_READ, or a refusal
static unsigned int skeleton_weights_read(SkeletonRead *read, const StatementWord *words, unsigned int count)
{
    Reddo2dSkeleton *const skeleton = read->skeleton;
    Reddo2dAttachment *const attachment = &skeleton->attachments[read->attachment];
    unsigned int answer = skeleton_run_opened(&attachment->first_number, attachment->numbers, skeleton->count.numbers);
    answer = (answer == REDDO2D_READ)
                 ? skeleton_run_opened(&attachment->first_link, attachment->links, skeleton->count.links)
                 : answer;
    unsigned int at = 1u;
    while ((answer == REDDO2D_READ) && (at < count))
    {
        double bones = 0.0;
        answer = statement_number(words[at], &bones);
        if ((answer == REDDO2D_READ) &&
            ((bones < 1.0) || (bones > (double)REDDO2D_VERTEX_BONES) || (bones != (double)(unsigned int)bones)))
        {
            return REDDO2D_RANGE;
        }
        // the count of the bones is a whole number from 1 to REDDO2D_VERTEX_BONES
        const unsigned int each = (answer == REDDO2D_READ) ? (unsigned int)bones : 0u;
        if ((at + 1u + (4u * each)) > count)
        {
            return REDDO2D_WORD_COUNT;
        }
        answer = (answer == REDDO2D_READ) ? skeleton_number_put(skeleton, bones, &attachment->numbers) : answer;
        at += 1u;
        for (unsigned int bone = 0u; (answer == REDDO2D_READ) && (bone < each); bone += 1u)
        {
            if (skeleton->count.links == skeleton->room.links)
            {
                return REDDO2D_TABLE_FULL;
            }
            // the word lies inside the text, which is below REDDO2D_FILE_BYTES
            skeleton->links[skeleton->count.links] = (unsigned int)(words[at].text - read->text);
            skeleton->count.links += 1u;
            attachment->links += 1u;
            for (unsigned int value = 1u; (answer == REDDO2D_READ) && (value < 4u); value += 1u)
            {
                double number = 0.0;
                answer = statement_number(words[at + value], &number);
                answer =
                    (answer == REDDO2D_READ) ? skeleton_number_put(skeleton, number, &attachment->numbers) : answer;
            }
            at += 4u;
        }
        attachment->vertices += (answer == REDDO2D_READ) ? 1u : 0u;
    }
    return answer;
}

// A line of `bind`: the chain of a bone that the attachment is bound to, then the matrix of the bone at the bind. The
// answer is REDDO2D_READ, REDDO2D_WORD_COUNT, REDDO2D_TABLE_FULL past REDDO2D_BOUND_BONES, REDDO2D_TWICE where another
// list lies between two lines, or REDDO2D_RANGE for a matrix with no inverse
static unsigned int skeleton_bind_read(SkeletonRead *read, const StatementWord *words, unsigned int count)
{
    Reddo2dSkeleton *const skeleton = read->skeleton;
    Reddo2dAttachment *const attachment = &skeleton->attachments[read->attachment];
    if (count != (2u + REDDO2D_BIND_NUMBERS))
    {
        return REDDO2D_WORD_COUNT;
    }
    if ((attachment->binds == REDDO2D_BOUND_BONES) || (skeleton->count.links == skeleton->room.links))
    {
        return REDDO2D_TABLE_FULL;
    }
    unsigned int put = REDDO2D_BIND_NUMBERS * attachment->binds;
    unsigned int answer = skeleton_run_opened(&attachment->first_bind, put, skeleton->count.numbers);
    answer = (answer == REDDO2D_READ)
                 ? skeleton_run_opened(&attachment->first_bind_link, attachment->binds, skeleton->count.links)
                 : answer;
    double value[REDDO2D_BIND_NUMBERS] = {0.0};
    for (unsigned int at = 0u; (answer == REDDO2D_READ) && (at < REDDO2D_BIND_NUMBERS); at += 1u)
    {
        answer = statement_number(words[2u + at], &value[at]);
        answer = (answer == REDDO2D_READ) ? skeleton_number_put(skeleton, value[at], &put) : answer;
    }
    if (answer != REDDO2D_READ)
    {
        return answer;
    }
    // the word lies inside the text, which is below REDDO2D_FILE_BYTES
    skeleton->links[skeleton->count.links] = (unsigned int)(words[1].text - read->text);
    skeleton->count.links += 1u;
    attachment->binds += 1u;
    const double scale = (value[0] * value[3]) - (value[1] * value[2]);
    return ((scale > SKELETON_BIND_LEAST) || (scale < -SKELETON_BIND_LEAST)) ? REDDO2D_READ : REDDO2D_RANGE;
}

// A statement of the body of an attachment with vertices. A mesh takes `uvs`, `triangles` and `edges`. A path takes
// `lengths`. Each takes `bind`, and `vertices` with weights or without. Each line of `vertices` has weights where its
// third word is no number, and all the lines of one attachment agree. The answer is REDDO2D_READ, REDDO2D_NONE for a
// statement that is no part of the body, or a refusal
static unsigned int skeleton_mesh_read(SkeletonRead *read, const StatementWord *words, unsigned int count)
{
    Reddo2dAttachment *const attachment = &read->skeleton->attachments[read->attachment];
    const int mesh = attachment->type == REDDO2D_ATTACHMENT_MESH;
    if (mesh && statement_word_is(words[0], "uvs"))
    {
        return skeleton_run_put(read, words, count, &attachment->first_uv, &attachment->uvs);
    }
    if (mesh && statement_word_is(words[0], "triangles"))
    {
        return skeleton_run_put(read, words, count, &attachment->first_triangle, &attachment->triangles);
    }
    if (mesh && statement_word_is(words[0], "edges"))
    {
        return skeleton_run_put(read, words, count, &attachment->first_edge, &attachment->edges);
    }
    if ((attachment->type == REDDO2D_ATTACHMENT_PATH) && statement_word_is(words[0], "lengths"))
    {
        return skeleton_run_put(read, words, count, &attachment->first_length, &attachment->lengths);
    }
    if (statement_word_is(words[0], "bind"))
    {
        return skeleton_bind_read(read, words, count);
    }
    if (!statement_word_is(words[0], "vertices"))
    {
        return REDDO2D_NONE;
    }
    double probe = 0.0;
    const unsigned int weighted = ((count >= 6u) && (statement_number(words[2], &probe) != REDDO2D_READ)) ? 1u : 0u;
    if ((attachment->numbers != 0u) && (weighted != attachment->weighted))
    {
        return REDDO2D_UNKNOWN;
    }
    attachment->weighted = weighted;
    return (weighted != 0u) ? skeleton_weights_read(read, words, count)
                            : skeleton_run_put(read, words, count, &attachment->first_number, &attachment->numbers);
}

// A statement of the body of the open attachment. It is a shape of a region, or a list of an attachment
// with vertices. The answer is REDDO2D_READ, REDDO2D_NONE for a statement that is no part of the body, or a
// refusal
unsigned int skeleton_body_read(SkeletonRead *read, const StatementWord *words, unsigned int count)
{
    Reddo2dAttachment *const attachment = &read->skeleton->attachments[read->attachment];
    const unsigned int type = attachment->type;
    unsigned int kind = 0u;
    unsigned int answer = REDDO2D_NONE;
    if ((type == REDDO2D_ATTACHMENT_REGION) &&
        (statement_code(words[0], &skeleton_words()[SKELETON_WORDS_SHAPE], &kind) == REDDO2D_READ))
    {
        answer = skeleton_shape_read(read, words, count, kind);
    }
    else if (type != REDDO2D_ATTACHMENT_REGION)
    {
        answer = skeleton_mesh_read(read, words, count);
    }
    read->block = (answer == REDDO2D_NONE) ? read->block : SKELETON_BODY;
    return answer;
}

const StatementKey *skeleton_attachment_keys(unsigned int type, unsigned int *count)
{
    const int box = type == REDDO2D_ATTACHMENT_BOUNDINGBOX;
    *count = box ? 1u : s_type_counts[type];
    return box ? s_box_keys : s_type_keys[type];
}
