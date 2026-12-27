// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// spine_binary_animation.c: the animations of the binary of Spine. A timeline is a list of keys, and a static table
// gives the shape of the keys of each. A curve goes from a key to the next key. Up to version 3.8 the curve comes after
// its key. From version 4.0 it comes after the values of the next key, and it has 4 numbers for each value of a key
#include "memoria_operor/memoria_operor.h"
#include "spine_binary_internal.h"

// the most values of a key
#define SPINE_KEY_VALUES 6u

// the types of a curve, as the file numbers them
#define SPINE_CURVE_NONE 0u
#define SPINE_CURVE_STEPPED 1u
#define SPINE_CURVE_BEZIER 2u

// The shapes of a key. A key holds numbers, a color with its dark color, or one byte as a part of 1. It can hold the
// name of an attachment, the code of an inherit, or nothing but its time. The last shape is the key of an ik. A key of
// the first three shapes and of the last has a curve
#define SPINE_KEY_NUMBERS 0u
#define SPINE_KEY_COLOR 1u
#define SPINE_KEY_PART 2u
#define SPINE_KEY_NAME 3u
#define SPINE_KEY_INHERIT 4u
#define SPINE_KEY_TIME 5u
#define SPINE_KEY_IK 6u

// A timeline. It holds its word in the JSON, EMBED_NULL for a number that no timeline has. It holds the shape of its
// keys and the count of the values of a key. Then come the members of the JSON that take the values. For a color they
// are the color and the dark color, whose digits of hex are twice the count of the values
typedef struct
{
    const char *word;
    unsigned int shape;
    unsigned int count;
    const char *members[SPINE_KEY_VALUES];
} SpineBinaryRow;

static const SpineBinaryRow s_bones_early[] = {{"rotate", SPINE_KEY_NUMBERS, 1u, {"angle"}},
                                               {"translate", SPINE_KEY_NUMBERS, 2u, {"x", "y"}},
                                               {"scale", SPINE_KEY_NUMBERS, 2u, {"x", "y"}},
                                               {"shear", SPINE_KEY_NUMBERS, 2u, {"x", "y"}}};
static const SpineBinaryRow s_bones[] = {
    {"rotate", SPINE_KEY_NUMBERS, 1u, {"value"}},     {"translate", SPINE_KEY_NUMBERS, 2u, {"x", "y"}},
    {"translatex", SPINE_KEY_NUMBERS, 1u, {"value"}}, {"translatey", SPINE_KEY_NUMBERS, 1u, {"value"}},
    {"scale", SPINE_KEY_NUMBERS, 2u, {"x", "y"}},     {"scalex", SPINE_KEY_NUMBERS, 1u, {"value"}},
    {"scaley", SPINE_KEY_NUMBERS, 1u, {"value"}},     {"shear", SPINE_KEY_NUMBERS, 2u, {"x", "y"}},
    {"shearx", SPINE_KEY_NUMBERS, 1u, {"value"}},     {"sheary", SPINE_KEY_NUMBERS, 1u, {"value"}},
    {"inherit", SPINE_KEY_INHERIT, 0u, {EMBED_NULL}}};
static const SpineBinaryRow s_slots_early[] = {{"attachment", SPINE_KEY_NAME, 0u, {EMBED_NULL}},
                                               {"color", SPINE_KEY_COLOR, 4u, {"color"}},
                                               {"twoColor", SPINE_KEY_COLOR, 7u, {"light", "dark"}}};
static const SpineBinaryRow s_slots[] = {
    {"attachment", SPINE_KEY_NAME, 0u, {EMBED_NULL}}, {"rgba", SPINE_KEY_COLOR, 4u, {"color"}},
    {"rgb", SPINE_KEY_COLOR, 3u, {"color"}},          {"rgba2", SPINE_KEY_COLOR, 7u, {"light", "dark"}},
    {"rgb2", SPINE_KEY_COLOR, 6u, {"light", "dark"}}, {"alpha", SPINE_KEY_PART, 1u, {"value"}}};
static const SpineBinaryRow s_paths_early[] = {{"position", SPINE_KEY_NUMBERS, 1u, {"position"}},
                                               {"spacing", SPINE_KEY_NUMBERS, 1u, {"spacing"}},
                                               {"mix", SPINE_KEY_NUMBERS, 2u, {"rotateMix", "translateMix"}}};
static const SpineBinaryRow s_paths[] = {{"position", SPINE_KEY_NUMBERS, 1u, {"value"}},
                                         {"spacing", SPINE_KEY_NUMBERS, 1u, {"value"}},
                                         {"mix", SPINE_KEY_NUMBERS, 3u, {"mixRotate", "mixX", "mixY"}}};
static const SpineBinaryRow s_physics[] = {
    {"inertia", SPINE_KEY_NUMBERS, 1u, {"value"}}, {"strength", SPINE_KEY_NUMBERS, 1u, {"value"}},
    {"damping", SPINE_KEY_NUMBERS, 1u, {"value"}}, {EMBED_NULL, SPINE_KEY_TIME, 0u, {EMBED_NULL}},
    {"mass", SPINE_KEY_NUMBERS, 1u, {"value"}},    {"wind", SPINE_KEY_NUMBERS, 1u, {"value"}},
    {"gravity", SPINE_KEY_NUMBERS, 1u, {"value"}}, {"mix", SPINE_KEY_NUMBERS, 1u, {"value"}},
    {"reset", SPINE_KEY_TIME, 0u, {EMBED_NULL}}};
static const SpineBinaryRow s_sliders[] = {{"time", SPINE_KEY_NUMBERS, 1u, {"value"}},
                                           {"mix", SPINE_KEY_NUMBERS, 1u, {"value"}}};

// the keys of an ik, and of a transform up to version 3.8 and from version 4.0
static const SpineBinaryRow s_ik = {"ik", SPINE_KEY_IK, 2u, {"mix", "softness"}};
static const SpineBinaryRow s_transform_early = {
    "transform", SPINE_KEY_NUMBERS, 4u, {"rotateMix", "translateMix", "scaleMix", "shearMix"}};
static const SpineBinaryRow s_transform = {
    "transform", SPINE_KEY_NUMBERS, 6u, {"mixRotate", "mixX", "mixY", "mixScaleX", "mixScaleY", "mixShearY"}};

// A group of timelines. It holds its word in the JSON, and the list that the places of its records name. Then come its
// table of timelines and the count of that table
typedef struct
{
    const char *word;
    unsigned int list;
    const SpineBinaryRow *rows;
    unsigned int count;
} SpineBinaryGroup;

// A key: its time, its values, and its color with its dark color. `place` is the place of a name or the code of an
// inherit. Then come the truths of an ik, and the type of the curve that ends at the key, which version 4.2 gives with
// its flags
typedef struct
{
    double time;
    double values[SPINE_KEY_VALUES];
    unsigned int colors[2];
    unsigned int place;
    embed_bool positive;
    embed_bool compress;
    embed_bool stretch;
    unsigned int curve;
} SpineBinaryKey;

// whether the curve of a key comes after the values of the next key
static embed_bool binary_late(const SpineBinary *binary)
{
    return binary->version >= SPINE_VERSION(4u, 0u);
}

// The bytes `count` of a color as one number, the first byte the highest
static unsigned int binary_bytes(SpineBinary *binary, unsigned int count)
{
    unsigned int value = 0u;
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        value = (value << 8u) | spine_binary_byte(binary);
    }
    return value;
}

// The bend of a key of an ik and its truths, up to version 4.1. The versions 3.5 and 3.6 give the bend alone
static void binary_ik_truths(SpineBinary *binary, SpineBinaryKey *key)
{
    key->positive = spine_binary_byte(binary) == 1u;
    if (binary->version >= SPINE_VERSION(3u, 7u))
    {
        key->compress = spine_binary_truth(binary);
        key->stretch = spine_binary_truth(binary);
    }
}

// The values of the next key of an ik. In the versions 4.0 and 4.1 the bend and the truths come after the curve, and so
// binary_keys_put reads them
static void binary_ik_read(SpineBinary *binary, SpineBinaryKey *key)
{
    if (binary->version < SPINE_VERSION(4u, 2u))
    {
        key->time = spine_binary_float(binary);
        key->values[0] = spine_binary_float(binary);
        key->values[1] = (binary->version >= SPINE_VERSION(3u, 8u)) ? spine_binary_float(binary) : 0.0;
        if (!binary_late(binary))
        {
            binary_ik_truths(binary, key);
        }
        return;
    }
    const unsigned int flags = spine_binary_byte(binary);
    key->time = spine_binary_float(binary);
    // a mix is 0 with no flag, 1 with the first flag alone, and else a float
    key->values[0] = ((flags & 1u) == 0u) ? 0.0 : (((flags & 2u) != 0u) ? spine_binary_float(binary) : 1.0);
    key->values[1] = ((flags & 4u) != 0u) ? spine_binary_float(binary) : 0.0;
    key->positive = (flags & 8u) != 0u;
    key->compress = (flags & 16u) != 0u;
    key->stretch = (flags & 32u) != 0u;
    key->curve =
        ((flags & 64u) != 0u) ? SPINE_CURVE_STEPPED : (((flags & 128u) != 0u) ? SPINE_CURVE_BEZIER : SPINE_CURVE_NONE);
}

// The next key of the shape of `row` into `key`
static void binary_key_read(SpineBinary *binary, const SpineBinaryRow *row, SpineBinaryKey *key)
{
    EMBED_CALL(memor.set, MemoriaCfg, .dst = key, .val = 0u, .bytes = EMBED_SIZEOF(*key));
    if (row->shape == SPINE_KEY_IK)
    {
        binary_ik_read(binary, key);
        return;
    }
    key->time = spine_binary_float(binary);
    switch (row->shape)
    {
    case SPINE_KEY_NUMBERS:
        for (unsigned int at = 0u; at < row->count; at += 1u)
        {
            key->values[at] = spine_binary_float(binary);
        }
        break;
    case SPINE_KEY_COLOR: {
        const embed_bool dark = row->members[1] != EMBED_NULL;
        key->colors[0] = binary_bytes(binary, row->count - (dark ? 3u : 0u));
        // up to version 3.8 a dark color takes 4 bytes, and its first byte is 0
        const unsigned int bytes = binary_late(binary) ? 3u : 4u;
        key->colors[1] = dark ? (binary_bytes(binary, bytes) & 0xffffffu) : 0u;
        break;
    }
    case SPINE_KEY_PART:
        key->values[0] = (double)spine_binary_byte(binary) / 255.0;
        break;
    case SPINE_KEY_NAME:
        key->place = spine_binary_reference(binary);
        break;
    case SPINE_KEY_INHERIT:
        key->place = spine_binary_byte(binary);
        break;
    default:
        break;
    }
}

// The members of the key `key` of the shape of `row`, with its time where that is not 0
static void binary_key_put(SpineBinary *binary, const SpineBinaryRow *row, const SpineBinaryKey *key)
{
    static const char *const s_inherits[] = {"normal", "onlyTranslation", "noRotationOrReflection", "noScale",
                                             "noScaleOrReflection"};
    if (key->time != 0.0)
    {
        spine_binary_number_put(binary, "time", key->time);
    }
    switch (row->shape)
    {
    case SPINE_KEY_COLOR: {
        const embed_bool dark = row->members[1] != EMBED_NULL;
        const unsigned int digits = 2u * (row->count - (dark ? 3u : 0u));
        // a color always goes out, and so its other value is never its own
        spine_binary_color_put(binary, row->members[0], key->colors[0], digits, ~key->colors[0]);
        if (dark)
        {
            spine_binary_color_put(binary, row->members[1], key->colors[1], 6u, ~key->colors[1]);
        }
        break;
    }
    case SPINE_KEY_NAME:
        // a key with no name takes the attachment away
        if (key->place != 0u)
        {
            spine_binary_text_put(binary, "name", key->place);
        }
        break;
    case SPINE_KEY_INHERIT:
        spine_binary_code_put(binary, "inherit", s_inherits, SPINE_ROWS(s_inherits), key->place);
        break;
    default:
        for (unsigned int at = 0u; at < row->count; at += 1u)
        {
            spine_binary_number_put(binary, row->members[at], key->values[at]);
        }
        break;
    }
    if (row->shape == SPINE_KEY_IK)
    {
        spine_binary_mark_put(binary, "bendPositive", key->positive, EMBED_TRUE);
        spine_binary_mark_put(binary, "compress", key->compress, EMBED_FALSE);
        spine_binary_mark_put(binary, "stretch", key->stretch, EMBED_FALSE);
    }
}

// The curve of the type `type` of a key of `count` values. Version 3.8 gives the first number of a curve as `curve`,
// and the other three as `c2`, `c3` and `c4`
static void binary_curve_put(SpineBinary *binary, unsigned int type, unsigned int count)
{
    static const char *const s_parts[] = {"curve", "c2", "c3", "c4"};
    spine_binary_refused(binary, type > SPINE_CURVE_BEZIER, REDDO2D_UNKNOWN);
    if (type == SPINE_CURVE_STEPPED)
    {
        spine_binary_word_put(binary, "curve", "stepped");
    }
    if (type != SPINE_CURVE_BEZIER)
    {
        return;
    }
    if (binary->version != SPINE_VERSION(3u, 8u))
    {
        spine_binary_floats_put(binary, "curve", 4u * (binary_late(binary) ? count : 1u));
        return;
    }
    for (unsigned int at = 0u; at < SPINE_ROWS(s_parts); at += 1u)
    {
        spine_binary_number_put(binary, s_parts[at], spine_binary_float(binary));
    }
}

// The next `count` keys of the shape of `row`, as the elements of the open array
static void binary_keys_put(SpineBinary *binary, const SpineBinaryRow *row, unsigned int count)
{
    const embed_bool late = binary_late(binary);
    const embed_bool of_ik = row->shape == SPINE_KEY_IK;
    const embed_bool curved = of_ik || (row->shape <= SPINE_KEY_PART);
    // the versions 4.0 and 4.1 give the bend and the truths of an ik after the curve that ends at the key
    const embed_bool apart = of_ik && late && (binary->version < SPINE_VERSION(4u, 2u));
    // the type of a curve is a byte, but for an ik from version 4.2, whose flags give it
    const embed_bool flagged = of_ik && (binary->version >= SPINE_VERSION(4u, 2u));
    spine_binary_refused(binary, count == 0u, REDDO2D_RANGE);
    SpineBinaryKey key;
    binary_key_read(binary, row, &key);
    for (unsigned int at = 0u; (binary->answer == REDDO2D_READ) && (at < count); at += 1u)
    {
        if (apart)
        {
            binary_ik_truths(binary, &key);
        }
        spine_binary_opened(binary, EMBED_NULL, '{');
        binary_key_put(binary, row, &key);
        const embed_bool last = (at + 1u) == count;
        if (!last && late)
        {
            binary_key_read(binary, row, &key);
        }
        if (!last && curved)
        {
            binary_curve_put(binary, flagged ? key.curve : spine_binary_byte(binary), row->count);
        }
        if (!last && !late)
        {
            binary_key_read(binary, row, &key);
        }
        spine_binary_closed(binary, '}');
    }
}

// The timelines of the group `group`, each record of it with its timelines. From version 4.0 a timeline with curves
// gives the count of its curves too. A physics constraint gives its place plus 1, and 0 is every one of them
static void binary_group_put(SpineBinary *binary, const SpineBinaryGroup *group)
{
    const unsigned int records = spine_binary_count(binary);
    spine_binary_opened(binary, group->word, '{');
    for (unsigned int at = 0u; (binary->answer == REDDO2D_READ) && (at < records); at += 1u)
    {
        const unsigned int given = spine_binary_count(binary);
        const embed_bool every = (group->rows == s_physics) && (given == 0u);
        const unsigned int place = given - (((group->rows == s_physics) && !every) ? 1u : 0u);
        spine_binary_opened_at(binary, every ? 0u : spine_binary_found(binary, group->list, place), '{');
        const unsigned int timelines = spine_binary_count(binary);
        for (unsigned int named = 0u; (binary->answer == REDDO2D_READ) && (named < timelines); named += 1u)
        {
            const unsigned int type = spine_binary_byte(binary);
            const SpineBinaryRow *const row = &group->rows[type % group->count];
            spine_binary_refused(binary, (type >= group->count) || (row->word == EMBED_NULL), REDDO2D_UNKNOWN);
            const unsigned int keys = spine_binary_count(binary);
            if (binary_late(binary) && (row->shape <= SPINE_KEY_PART))
            {
                (void)spine_binary_count(binary);
            }
            if (binary->answer == REDDO2D_READ)
            {
                spine_binary_opened(binary, row->word, '[');
                binary_keys_put(binary, row, keys);
                spine_binary_closed(binary, ']');
            }
        }
        spine_binary_closed(binary, '}');
    }
    spine_binary_closed(binary, '}');
}

// The keys of the constraints of one kind, each a list of keys of the shape of `row`
static void binary_mixes_put(SpineBinary *binary, const SpineBinaryRow *row, unsigned int list)
{
    const unsigned int records = spine_binary_count(binary);
    spine_binary_opened(binary, row->word, '{');
    for (unsigned int at = 0u; (binary->answer == REDDO2D_READ) && (at < records); at += 1u)
    {
        const unsigned int place = spine_binary_count(binary);
        spine_binary_opened_at(binary, spine_binary_found(binary, list, place), '[');
        const unsigned int keys = spine_binary_count(binary);
        if (binary_late(binary))
        {
            (void)spine_binary_count(binary);
        }
        binary_keys_put(binary, row, keys);
        spine_binary_closed(binary, ']');
    }
    spine_binary_closed(binary, '}');
}

// The `count` keys of a deform. A key gives the count of its values and the place of the first one, and a count of 0 is
// the mesh as it stands
static void binary_deforms_put(SpineBinary *binary, unsigned int count)
{
    const embed_bool late = binary_late(binary);
    spine_binary_refused(binary, count == 0u, REDDO2D_RANGE);
    double time = spine_binary_float(binary);
    for (unsigned int at = 0u; (binary->answer == REDDO2D_READ) && (at < count); at += 1u)
    {
        spine_binary_opened(binary, EMBED_NULL, '{');
        if (time != 0.0)
        {
            spine_binary_number_put(binary, "time", time);
        }
        const unsigned int values = spine_binary_count(binary);
        const unsigned int offset = (values != 0u) ? spine_binary_count(binary) : 0u;
        if (offset != 0u)
        {
            spine_binary_number_put(binary, "offset", (double)offset);
        }
        if (values != 0u)
        {
            spine_binary_floats_put(binary, "vertices", values);
        }
        const embed_bool last = (at + 1u) == count;
        time = (!last && late) ? spine_binary_float(binary) : time;
        if (!last)
        {
            binary_curve_put(binary, spine_binary_byte(binary), 1u);
        }
        time = (!last && !late) ? spine_binary_float(binary) : time;
        spine_binary_closed(binary, '}');
    }
}

// The `count` keys of a sequence. A key gives its mode in the 4 low bits of an int, the place of its image above them,
// and the seconds of each image
static void binary_sequences_put(SpineBinary *binary, unsigned int count)
{
    static const char *const s_modes[] = {"hold",        "once",        "loop",           "pingpong",
                                          "onceReverse", "loopReverse", "pingpongReverse"};
    spine_binary_refused(binary, count == 0u, REDDO2D_RANGE);
    for (unsigned int at = 0u; (binary->answer == REDDO2D_READ) && (at < count); at += 1u)
    {
        spine_binary_opened(binary, EMBED_NULL, '{');
        spine_binary_float_put(binary, "time", 0.0);
        const unsigned int joined = spine_binary_word(binary);
        spine_binary_code_put(binary, "mode", s_modes, SPINE_ROWS(s_modes), joined & 0xfu);
        spine_binary_number_put(binary, "index", (double)(joined >> 4u));
        spine_binary_number_put(binary, "delay", spine_binary_float(binary));
        spine_binary_closed(binary, '}');
    }
}

// The timelines of the attachments of each skin. Up to version 4.0 each is a deform. From version 4.1 each gives its
// type, a deform or a sequence
static void binary_attachments_put(SpineBinary *binary)
{
    const embed_bool typed = binary->version >= SPINE_VERSION(4u, 1u);
    const unsigned int skins = spine_binary_count(binary);
    spine_binary_opened(binary, typed ? "attachments" : "deform", '{');
    for (unsigned int skin_at = 0u; (binary->answer == REDDO2D_READ) && (skin_at < skins); skin_at += 1u)
    {
        const unsigned int skin = spine_binary_count(binary);
        spine_binary_opened_at(binary, spine_binary_found(binary, SPINE_LIST_SKINS, skin), '{');
        const unsigned int slots = spine_binary_count(binary);
        for (unsigned int slot_at = 0u; (binary->answer == REDDO2D_READ) && (slot_at < slots); slot_at += 1u)
        {
            const unsigned int slot = spine_binary_count(binary);
            spine_binary_opened_at(binary, spine_binary_found(binary, SPINE_LIST_SLOTS, slot), '{');
            const unsigned int meshes = spine_binary_count(binary);
            for (unsigned int mesh = 0u; (binary->answer == REDDO2D_READ) && (mesh < meshes); mesh += 1u)
            {
                spine_binary_opened_at(binary, spine_binary_reference(binary), typed ? '{' : '[');
                const unsigned int type = typed ? spine_binary_byte(binary) : 0u;
                const embed_bool images = type == 1u;
                spine_binary_refused(binary, type > 1u, REDDO2D_UNKNOWN);
                const unsigned int keys = spine_binary_count(binary);
                if (binary_late(binary) && !images)
                {
                    (void)spine_binary_count(binary);
                }
                if (typed)
                {
                    spine_binary_opened(binary, images ? "sequence" : "deform", '[');
                }
                if (images)
                {
                    binary_sequences_put(binary, keys);
                }
                else
                {
                    binary_deforms_put(binary, keys);
                }
                spine_binary_closed(binary, ']');
                if (typed)
                {
                    spine_binary_closed(binary, '}');
                }
            }
            spine_binary_closed(binary, '}');
        }
        spine_binary_closed(binary, '}');
    }
    spine_binary_closed(binary, '}');
}

// The keys of the draw order. A key gives each `slot` that it moves, with the places that it moves by
static void binary_orders_put(SpineBinary *binary)
{
    const unsigned int count = spine_binary_count(binary);
    spine_binary_opened(binary, "drawOrder", '[');
    for (unsigned int at = 0u; (binary->answer == REDDO2D_READ) && (at < count); at += 1u)
    {
        spine_binary_opened(binary, EMBED_NULL, '{');
        spine_binary_float_put(binary, "time", 0.0);
        const unsigned int moved = spine_binary_count(binary);
        spine_binary_opened(binary, "offsets", '[');
        for (unsigned int slot_at = 0u; (binary->answer == REDDO2D_READ) && (slot_at < moved); slot_at += 1u)
        {
            spine_binary_opened(binary, EMBED_NULL, '{');
            const unsigned int slot = spine_binary_count(binary);
            spine_binary_text_put(binary, "slot", spine_binary_found(binary, SPINE_LIST_SLOTS, slot));
            // the bits of the unsigned int are the bits of the int of two's complement that the file holds
            const embed_i32 offset = (embed_i32)spine_binary_count(binary);
            spine_binary_number_put(binary, "offset", (double)offset);
            spine_binary_closed(binary, '}');
        }
        spine_binary_closed(binary, ']');
        spine_binary_closed(binary, '}');
    }
    spine_binary_closed(binary, ']');
}

// The next `count` keys of a folder of the draw order. `slots` is the names of its `slots_count` slots, and a key moves
// a `slot` by its place among them
static void binary_folder_keys_put(SpineBinary *binary, const unsigned int *slots, unsigned int slots_count,
                                   unsigned int count)
{
    spine_binary_opened(binary, "keys", '[');
    for (unsigned int key = 0u; (binary->answer == REDDO2D_READ) && (key < count); key += 1u)
    {
        spine_binary_opened(binary, EMBED_NULL, '{');
        spine_binary_float_put(binary, "time", 0.0);
        const unsigned int moved = spine_binary_count(binary);
        spine_binary_opened(binary, "offsets", '[');
        for (unsigned int move = 0u; (binary->answer == REDDO2D_READ) && (move < moved); move += 1u)
        {
            const unsigned int place = spine_binary_count(binary);
            spine_binary_refused(binary, place >= slots_count, REDDO2D_RANGE);
            spine_binary_opened(binary, EMBED_NULL, '{');
            spine_binary_text_put(binary, "slot", (binary->answer == REDDO2D_READ) ? slots[place] : 0u);
            // the bits of the unsigned int are the bits of the int of two's complement that the file holds
            const embed_i32 offset = (embed_i32)spine_binary_count(binary);
            spine_binary_number_put(binary, "offset", (double)offset);
            spine_binary_closed(binary, '}');
        }
        spine_binary_closed(binary, ']');
        spine_binary_closed(binary, '}');
    }
    spine_binary_closed(binary, ']');
}

// The folders of the draw order, each with its slots and its keys
static void binary_folders_put(SpineBinary *binary)
{
    const unsigned int folders = spine_binary_count(binary);
    spine_binary_opened(binary, "drawOrderFolder", '[');
    for (unsigned int folder = 0u; (binary->answer == REDDO2D_READ) && (folder < folders); folder += 1u)
    {
        unsigned int slots[REDDO2D_SLOTS] = {0u};
        const unsigned int count = spine_binary_count(binary);
        spine_binary_refused(binary, count > REDDO2D_SLOTS, REDDO2D_RANGE);
        spine_binary_opened(binary, EMBED_NULL, '{');
        spine_binary_opened(binary, "slots", '[');
        for (unsigned int at = 0u; (binary->answer == REDDO2D_READ) && (at < count); at += 1u)
        {
            const unsigned int slot = spine_binary_count(binary);
            slots[at] = spine_binary_found(binary, SPINE_LIST_SLOTS, slot);
            spine_binary_text_put(binary, EMBED_NULL, slots[at]);
        }
        spine_binary_closed(binary, ']');
        const unsigned int keys = spine_binary_count(binary);
        binary_folder_keys_put(binary, slots, count, keys);
        spine_binary_closed(binary, '}');
    }
    spine_binary_closed(binary, ']');
}

// The keys of the events. Up to version 4.1 a truth gives whether a key has a text, and from version 4.2 a text of the
// count 0 is no text. A key of an event with an audio gives its volume and its balance
static void binary_events_put(SpineBinary *binary)
{
    const unsigned int count = spine_binary_count(binary);
    spine_binary_opened(binary, "events", '[');
    for (unsigned int at = 0u; (binary->answer == REDDO2D_READ) && (at < count); at += 1u)
    {
        spine_binary_opened(binary, EMBED_NULL, '{');
        spine_binary_float_put(binary, "time", 0.0);
        const unsigned int event = spine_binary_count(binary);
        spine_binary_text_put(binary, "name", spine_binary_found(binary, SPINE_LIST_EVENTS, event));
        spine_binary_number_put(binary, "int", (double)spine_binary_signed(binary));
        spine_binary_number_put(binary, "float", spine_binary_float(binary));
        const embed_bool given = (binary->version >= SPINE_VERSION(4u, 2u)) || spine_binary_truth(binary);
        const unsigned int text = given ? spine_binary_text(binary) : 0u;
        if ((text != 0u) && (binary->bytes[text] != 0u))
        {
            spine_binary_text_put(binary, "string", text);
        }
        if (spine_binary_found(binary, SPINE_LIST_AUDIO, event) != 0u)
        {
            spine_binary_number_put(binary, "volume", spine_binary_float(binary));
            spine_binary_number_put(binary, "balance", spine_binary_float(binary));
        }
        spine_binary_closed(binary, '}');
    }
    spine_binary_closed(binary, ']');
}

// The timelines of one animation, in the order of the file
static void binary_animation_put(SpineBinary *binary)
{
    const embed_bool late = binary_late(binary);
    const embed_bool shared = binary->version >= SPINE_VERSION(4u, 3u);
    const SpineBinaryGroup slots = {"slots", SPINE_LIST_SLOTS, late ? s_slots : s_slots_early,
                                    late ? SPINE_ROWS(s_slots) : SPINE_ROWS(s_slots_early)};
    // the code of an inherit has a timeline from version 4.2
    const unsigned int bone_rows = SPINE_ROWS(s_bones) - ((binary->version >= SPINE_VERSION(4u, 2u)) ? 0u : 1u);
    const SpineBinaryGroup bones = {"bones", SPINE_LIST_BONES, late ? s_bones : s_bones_early,
                                    late ? bone_rows : SPINE_ROWS(s_bones_early)};
    const SpineBinaryGroup paths = {"path", shared ? SPINE_LIST_CONSTRAINTS : SPINE_LIST_PATH,
                                    late ? s_paths : s_paths_early,
                                    late ? SPINE_ROWS(s_paths) : SPINE_ROWS(s_paths_early)};
    const SpineBinaryGroup physics = {"physics", shared ? SPINE_LIST_CONSTRAINTS : SPINE_LIST_PHYSICS, s_physics,
                                      SPINE_ROWS(s_physics)};
    const SpineBinaryGroup sliders = {"slider", SPINE_LIST_CONSTRAINTS, s_sliders, SPINE_ROWS(s_sliders)};
    if (late)
    {
        // the count of the timelines, which the groups give again
        (void)spine_binary_count(binary);
    }
    binary_group_put(binary, &slots);
    binary_group_put(binary, &bones);
    binary_mixes_put(binary, &s_ik, shared ? SPINE_LIST_CONSTRAINTS : SPINE_LIST_IK);
    binary_mixes_put(binary, late ? &s_transform : &s_transform_early,
                     shared ? SPINE_LIST_CONSTRAINTS : SPINE_LIST_TRANSFORM);
    binary_group_put(binary, &paths);
    if (binary->version >= SPINE_VERSION(4u, 2u))
    {
        binary_group_put(binary, &physics);
    }
    if (shared)
    {
        binary_group_put(binary, &sliders);
    }
    binary_attachments_put(binary);
    binary_orders_put(binary);
    if (shared)
    {
        binary_folders_put(binary);
    }
    binary_events_put(binary);
    if (shared && binary->extra)
    {
        // the color of the animation, which only the editor of Spine reads
        (void)spine_binary_word(binary);
    }
}

void spine_binary_animations_put(SpineBinary *binary)
{
    const unsigned int count = spine_binary_count(binary);
    spine_binary_grown(binary, SPINE_LIST_ANIMATIONS, count);
    spine_binary_opened(binary, "animations", '{');
    for (unsigned int at = 0u; (binary->answer == REDDO2D_READ) && (at < count); at += 1u)
    {
        const unsigned int name = spine_binary_text(binary);
        spine_binary_listed(binary, SPINE_LIST_ANIMATIONS, at, name);
        spine_binary_opened_at(binary, name, '{');
        binary_animation_put(binary);
        spine_binary_closed(binary, '}');
    }
    spine_binary_closed(binary, '}');
    // the animation of each slider, in the order of the constraints
    spine_binary_grown(binary, SPINE_LIST_DRIVEN, binary->sliders);
    for (unsigned int at = 0u; (binary->answer == REDDO2D_READ) && (at < binary->sliders); at += 1u)
    {
        const unsigned int animation = spine_binary_count(binary);
        spine_binary_listed(binary, SPINE_LIST_DRIVEN, at,
                            spine_binary_found(binary, SPINE_LIST_ANIMATIONS, animation));
    }
}
