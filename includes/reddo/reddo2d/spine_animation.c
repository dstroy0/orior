// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// spine_animation.c: the animations of an import of Spine. The walk of the timelines of an animation puts a key in the
// table of keys for each key of Spine. The keys go in the order of the walk. A key of the draw order puts a key for
// each `slot` that it moves. The import sorts the table once by time, and a `time` leads the keys of each time.
//
// Each key takes the curve of Spine to the next key of its timeline as a curve of its own. Up to version 3.8 a curve
// gives its handles as parts of the step, from 0 to 1. The import gives each handle its time and its value, as from
// version 4.0. A key of `deform` goes from 0 at the key to 1 at the next key
#include "cellularum_laboro/cellularum_laboro.h"
#include "spine_internal.h"

// A timeline of Spine: its name in the JSON, and its timeline as skeleton.h numbers it
typedef struct
{
    const char *name;
    unsigned int timeline;
} SpineTimeline;

// the timelines of a bone
static const SpineTimeline s_bone_timelines[] = {{"rotate", REDDO2D_TIMELINE_ROTATE},
                                                 {"translate", REDDO2D_TIMELINE_TRANSLATE},
                                                 {"translatex", REDDO2D_TIMELINE_TRANSLATE_X},
                                                 {"translatey", REDDO2D_TIMELINE_TRANSLATE_Y},
                                                 {"scale", REDDO2D_TIMELINE_SCALE},
                                                 {"scalex", REDDO2D_TIMELINE_SCALE_X},
                                                 {"scaley", REDDO2D_TIMELINE_SCALE_Y},
                                                 {"shear", REDDO2D_TIMELINE_SHEAR},
                                                 {"shearx", REDDO2D_TIMELINE_SHEAR_X},
                                                 {"sheary", REDDO2D_TIMELINE_SHEAR_Y},
                                                 {"inherit", REDDO2D_TIMELINE_INHERIT}};

// The timelines of a `slot`. Up to version 3.8 a color is `color`, and a color with a dark color is `twoColor`
static const SpineTimeline s_slot_timelines[] = {{"attachment", REDDO2D_TIMELINE_ATTACHMENT},
                                                 {"color", REDDO2D_TIMELINE_RGBA},
                                                 {"twoColor", REDDO2D_TIMELINE_RGBA2},
                                                 {"rgba", REDDO2D_TIMELINE_RGBA},
                                                 {"rgb", REDDO2D_TIMELINE_RGB},
                                                 {"alpha", REDDO2D_TIMELINE_ALPHA},
                                                 {"rgba2", REDDO2D_TIMELINE_RGBA2},
                                                 {"rgb2", REDDO2D_TIMELINE_RGB2}};

// the timelines of a path constraint and of a physics constraint
static const SpineTimeline s_path_timelines[] = {
    {"position", REDDO2D_TIMELINE_POSITION}, {"spacing", REDDO2D_TIMELINE_SPACING}, {"mix", REDDO2D_TIMELINE_MIX}};
static const SpineTimeline s_physics_timelines[] = {
    {"inertia", REDDO2D_TIMELINE_INERTIA}, {"strength", REDDO2D_TIMELINE_STRENGTH},
    {"damping", REDDO2D_TIMELINE_DAMPING}, {"mass", REDDO2D_TIMELINE_MASS},
    {"wind", REDDO2D_TIMELINE_WIND},       {"gravity", REDDO2D_TIMELINE_GRAVITY},
    {"mix", REDDO2D_TIMELINE_MIX},         {"reset", REDDO2D_TIMELINE_RESET}};

// The values of each timeline that change sign, in the order of the timelines. Each is bits in the order of the
// values: a turn, the y of a move and each shear
static const unsigned char s_negated[REDDO2D_TIMELINE_EVENT + 1u] = {1u, 2u, 0u, 1u, 0u, 0u, 0u, 3u, 1u, 1u};

// the members of the mixes of a transform and of a path up to version 3.8, and from version 4.0
static const char *const s_transform_mixes_early[6] = {"rotateMix", "translateMix", "translateMix",
                                                       "scaleMix",  "scaleMix",     "shearMix"};
static const char *const s_transform_mixes[6] = {"mixRotate", "mixX", "mixY", "mixScaleX", "mixScaleY", "mixShearY"};

// the rows of the keys of an event key
static const SpineRow s_event_rows[] = {{"int", "int", SPINE_ROW_NUMBER, 0u, 0.0},
                                        {"float", "float", SPINE_ROW_NUMBER, 0u, 0.0},
                                        {"string", "string", SPINE_ROW_TEXT, 0u, 0.0},
                                        {"volume", "volume", SPINE_ROW_NUMBER, 0u, 1.0},
                                        {"balance", "balance", SPINE_ROW_NUMBER, 0u, 0.0}};

// The members of an animation that the format does not hold where they hold anything: a slider and a folder of the
// draw order
static const char *const s_refused[2] = {"slider", "drawOrderFolder"};

// The key `key` put in the table of keys at the place of its walk, with the time of its node. A walk with no table
// counts the key alone. The count of that walk gives the room of the table, and so each key fits. The answer is
// REDDO2D_READ, or REDDO2D_NUMBER for a time that is not a number
static unsigned int spine_key_added(SpineImport *import, const SpineKey *key)
{
    double time = 0.0;
    const unsigned int answer = spine_number(import, key->node, "time", &time);
    if (import->keys != NULL)
    {
        SpineKey *const added = &import->keys[import->keys_count];
        *added = *key;
        added->time = time;
        added->walk = import->keys_count;
    }
    import->keys_count += 1u;
    return answer;
}

// The keys of the array `array` of the timeline `timeline`, each with its next key, the node of data `data`, the
// target `target` and the node `skin` of a skin. The answer is REDDO2D_READ, or a refusal
static unsigned int spine_keys_added(SpineImport *import, unsigned int array, unsigned int timeline, unsigned int data,
                                     unsigned int target, unsigned int skin)
{
    const unsigned int count = spine_count(import, array);
    unsigned int element = array + 1u;
    unsigned int answer = REDDO2D_READ;
    for (unsigned int at = 0u; (answer == REDDO2D_READ) && (at < count); at += 1u)
    {
        const unsigned int next = ((at + 1u) < count) ? import->tokens[element].next : 0u;
        const SpineKey key = {0.0, 0u, timeline, element, next, data, target, skin};
        answer = spine_key_added(import, &key);
        element = import->tokens[element].next;
    }
    return answer;
}

// The timeline of the name at the member `key` among the `count` rows `rows` into `timeline`. The answer is
// REDDO2D_READ, a refusal of spine_text, or REDDO2D_UNKNOWN for a timeline of no row
static unsigned int spine_timeline_named(SpineImport *import, unsigned int key, const SpineTimeline *rows,
                                         unsigned int count, unsigned int *timeline)
{
    char name[REDDO2D_CHAIN_BYTES];
    const unsigned int answer = spine_text(import, key, NULL, SPINE_NAME, name, REDDO2D_CHAIN_BYTES);
    *timeline = REDDO2D_NONE;
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        *timeline =
            EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = name, .other = rows[at].name, .cap = REDDO2D_CHAIN_BYTES)
                ? rows[at].timeline
                : *timeline;
    }
    return ((answer == REDDO2D_READ) && (*timeline == REDDO2D_NONE)) ? REDDO2D_UNKNOWN : answer;
}

// The keys of the object `group` of records of the table `table`, each an object of its timelines of the `count` rows
// `rows`. The constraints of the kind `kind` alone are in the group of a constraint. The answer is REDDO2D_READ, or a
// refusal
static unsigned int spine_records_walked(SpineImport *import, unsigned int group, unsigned int table,
                                         const SpineTimeline *rows, unsigned int count, unsigned int kind)
{
    unsigned int key = group + 1u;
    unsigned int answer = REDDO2D_READ;
    for (unsigned int at = 0u; (answer == REDDO2D_READ) && (at < spine_count(import, group)); at += 1u)
    {
        unsigned int place = 0u;
        answer = spine_record_named(import, key, NULL, table, &place);
        if ((answer == REDDO2D_READ) && (table == SPINE_CONSTRAINTS) && (import->records[table][place].kind != kind))
        {
            answer = REDDO2D_NAME_UNKNOWN;
        }
        const unsigned int timelines = key + 1u;
        unsigned int timeline_key = timelines + 1u;
        for (unsigned int named = 0u; (answer == REDDO2D_READ) && (named < spine_count(import, timelines)); named += 1u)
        {
            unsigned int timeline = 0u;
            answer = spine_timeline_named(import, timeline_key, rows, count, &timeline);
            answer = (answer == REDDO2D_READ) ? spine_keys_added(import, timeline_key + 1u, timeline, 0u, place, 0u)
                                              : answer;
            timeline_key = import->tokens[timeline_key + 1u].next;
        }
        key = import->tokens[timelines].next;
    }
    return answer;
}

// The keys of the object `group` of constraints of the kind `kind`, each a list of keys of `mix`. The answer is
// REDDO2D_READ, or a refusal
static unsigned int spine_mixes_walked(SpineImport *import, unsigned int group, unsigned int kind)
{
    unsigned int key = group + 1u;
    unsigned int answer = REDDO2D_READ;
    for (unsigned int at = 0u; (answer == REDDO2D_READ) && (at < spine_count(import, group)); at += 1u)
    {
        unsigned int place = 0u;
        answer = spine_record_named(import, key, NULL, SPINE_CONSTRAINTS, &place);
        if ((answer == REDDO2D_READ) && (import->records[SPINE_CONSTRAINTS][place].kind != kind))
        {
            answer = REDDO2D_NAME_UNKNOWN;
        }
        answer =
            (answer == REDDO2D_READ) ? spine_keys_added(import, key + 1u, REDDO2D_TIMELINE_MIX, 0u, place, 0u) : answer;
        key = import->tokens[key + 1u].next;
    }
    return answer;
}

// The deform keys of the object `group` of skins, each an object of `slot` records, each an object of meshes. Up to
// version 4.0 each mesh is a list of keys. From version 4.1 each is an object of its timelines, and a timeline other
// than `deform` is REDDO2D_UNKNOWN. The answer is REDDO2D_READ, or a refusal
static unsigned int spine_deforms_walked(SpineImport *import, unsigned int group)
{
    const embed_bool timed = import->version >= SPINE_VERSION(4u, 1u);
    unsigned int skin = group + 1u;
    unsigned int answer = REDDO2D_READ;
    for (unsigned int at = 0u; (answer == REDDO2D_READ) && (at < spine_count(import, group)); at += 1u)
    {
        const unsigned int slots = skin + 1u;
        unsigned int slot = slots + 1u;
        for (unsigned int slot_at = 0u; (answer == REDDO2D_READ) && (slot_at < spine_count(import, slots));
             slot_at += 1u)
        {
            unsigned int place = 0u;
            answer = spine_record_named(import, slot, NULL, SPINE_SLOTS, &place);
            const unsigned int meshes = slot + 1u;
            unsigned int mesh = meshes + 1u;
            for (unsigned int mesh_at = 0u; (answer == REDDO2D_READ) && (mesh_at < spine_count(import, meshes));
                 mesh_at += 1u)
            {
                const unsigned int deform = timed ? spine_member(import, mesh + 1u, "deform") : (mesh + 1u);
                import->node = mesh;
                answer = (timed && (spine_count(import, mesh + 1u) != ((deform != 0u) ? 1u : 0u))) ? REDDO2D_UNKNOWN
                                                                                                   : REDDO2D_READ;
                answer = (answer == REDDO2D_READ)
                             ? spine_keys_added(import, deform, REDDO2D_TIMELINE_DEFORM, mesh, place, skin)
                             : answer;
                mesh = import->tokens[mesh + 1u].next;
            }
            slot = import->tokens[meshes].next;
        }
        skin = import->tokens[slots].next;
    }
    return answer;
}

// The keys of the draw order of the array `array`. A key puts a key for each `slot` that it moves. A key that moves
// none puts a key of the first `slot` that moves it by 0. The answer is REDDO2D_READ, or a refusal
static unsigned int spine_orders_walked(SpineImport *import, unsigned int array)
{
    unsigned int element = array + 1u;
    unsigned int answer = REDDO2D_READ;
    for (unsigned int at = 0u; (answer == REDDO2D_READ) && (at < spine_count(import, array)); at += 1u)
    {
        const unsigned int offsets = spine_member(import, element, "offsets");
        const unsigned int count = spine_count(import, offsets);
        const SpineKey setup = {0.0,
                                0u,
                                REDDO2D_TIMELINE_DRAWORDER,
                                element,
                                0u,
                                0u,
                                (import->counts[SPINE_SLOTS] != 0u) ? import->orders[SPINE_SLOTS][0] : 0u,
                                0u};
        answer = ((count == 0u) && (import->counts[SPINE_SLOTS] != 0u)) ? spine_key_added(import, &setup) : answer;
        unsigned int offset = offsets + 1u;
        for (unsigned int offset_at = 0u; (answer == REDDO2D_READ) && (offset_at < count); offset_at += 1u)
        {
            SpineKey key = {0.0, 0u, REDDO2D_TIMELINE_DRAWORDER, element, 0u, offset, 0u, 0u};
            answer = spine_record_named(import, offset, "slot", SPINE_SLOTS, &key.target);
            answer = (answer == REDDO2D_READ) ? spine_key_added(import, &key) : answer;
            offset = import->tokens[offset].next;
        }
        element = import->tokens[element].next;
    }
    return answer;
}

// The keys of the animation `node` put in the table of keys, in the order of the walk. The answer is REDDO2D_READ, or
// a refusal
static unsigned int spine_animation_walked(SpineImport *import, unsigned int node)
{
    import->keys_count = 0u;
    unsigned int answer = REDDO2D_READ;
    for (unsigned int at = 0u; (answer == REDDO2D_READ) && (at < SPINE_ROWS(s_refused)); at += 1u)
    {
        const unsigned int refused = spine_member(import, node, s_refused[at]);
        import->node = (refused != 0u) ? refused : import->node;
        answer = (spine_count(import, refused) != 0u) ? REDDO2D_UNKNOWN : REDDO2D_READ;
    }
    answer = (answer == REDDO2D_READ) ? spine_records_walked(import, spine_member(import, node, "bones"), SPINE_BONES,
                                                             s_bone_timelines, SPINE_ROWS(s_bone_timelines), 0u)
                                      : answer;
    answer = (answer == REDDO2D_READ) ? spine_records_walked(import, spine_member(import, node, "slots"), SPINE_SLOTS,
                                                             s_slot_timelines, SPINE_ROWS(s_slot_timelines), 0u)
                                      : answer;
    answer = (answer == REDDO2D_READ)
                 ? spine_mixes_walked(import, spine_member(import, node, "ik"), REDDO2D_CONSTRAINT_IK)
                 : answer;
    answer = (answer == REDDO2D_READ)
                 ? spine_mixes_walked(import, spine_member(import, node, "transform"), REDDO2D_CONSTRAINT_TRANSFORM)
                 : answer;
    // the paths of version 3.6 and 3.7 are under `paths`
    const unsigned int paths = spine_member(import, node, "path");
    answer = (answer == REDDO2D_READ)
                 ? spine_records_walked(import, (paths != 0u) ? paths : spine_member(import, node, "paths"),
                                        SPINE_CONSTRAINTS, s_path_timelines, SPINE_ROWS(s_path_timelines),
                                        REDDO2D_CONSTRAINT_PATH)
                 : answer;
    answer =
        (answer == REDDO2D_READ)
            ? spine_records_walked(import, spine_member(import, node, "physics"), SPINE_CONSTRAINTS,
                                   s_physics_timelines, SPINE_ROWS(s_physics_timelines), REDDO2D_CONSTRAINT_PHYSICS)
            : answer;
    const unsigned int deform = spine_member(import, node, "deform");
    answer = (answer == REDDO2D_READ)
                 ? spine_deforms_walked(import, (deform != 0u) ? deform : spine_member(import, node, "attachments"))
                 : answer;
    // the draw order of version 3.5 can be under `draworder`
    const unsigned int order = spine_member(import, node, "drawOrder");
    answer = (answer == REDDO2D_READ)
                 ? spine_orders_walked(import, (order != 0u) ? order : spine_member(import, node, "draworder"))
                 : answer;
    return (answer == REDDO2D_READ)
               ? spine_keys_added(import, spine_member(import, node, "events"), REDDO2D_TIMELINE_EVENT, 0u, 0u, 0u)
               : answer;
}

unsigned int spine_keys_counted(SpineImport *import, unsigned int *most_keys)
{
    const unsigned int animations = spine_member(import, 0u, "animations");
    unsigned int key = animations + 1u;
    unsigned int answer = REDDO2D_READ;
    *most_keys = 0u;
    for (unsigned int at = 0u; (answer == REDDO2D_READ) && (at < spine_count(import, animations)); at += 1u)
    {
        answer = spine_animation_walked(import, key + 1u);
        *most_keys = (import->keys_count > *most_keys) ? import->keys_count : *most_keys;
        key = import->tokens[key + 1u].next;
    }
    return answer;
}

// the order of two keys by their times, then by their places in the walk
static int spine_key_order(const void *left, const void *right)
{
    const SpineKey *const left_key = (const SpineKey *)left;
    const SpineKey *const right_key = (const SpineKey *)right;
    if (left_key->time != right_key->time)
    {
        return (left_key->time < right_key->time) ? -1 : 1;
    }
    return (left_key->walk < right_key->walk) ? -1 : ((left_key->walk > right_key->walk) ? 1 : 0);
}

// The number `name` of the object `node` into `value`, `fallback` where the object leaves it out. The answer is
// REDDO2D_READ, or REDDO2D_NUMBER
static unsigned int spine_value_read(SpineImport *import, unsigned int node, const char *name, double fallback,
                                     double *value)
{
    *value = fallback;
    return spine_number(import, node, name, value);
}

// The channels of the color `name` of the object `node`, of `digits` hex digits, from 0 to 1 into `values`. The answer
// is REDDO2D_READ, a refusal of spine_text, or REDDO2D_NUMBER for a color that does not read
static unsigned int spine_color_read(SpineImport *import, unsigned int node, const char *name, unsigned int digits,
                                     double *values)
{
    char text[REDDO2D_CHAIN_BYTES];
    const unsigned int answer = spine_text(import, node, name, SPINE_NAME, text, REDDO2D_CHAIN_BYTES);
    const char *end = NULL;
    const embed_word color = EMBED_CALL(cellul.to_ulong_in, TransfiguroCfg, .src = text, .end = &end, .base = 16u);
    if ((answer == REDDO2D_READ) && ((end != (text + digits)) || (text[digits] != '\0')))
    {
        return REDDO2D_NUMBER;
    }
    for (unsigned int channel = 0u; channel < (digits / 2u); channel += 1u)
    {
        // a channel is one byte of the color
        values[channel] = (double)((color >> (4u * (digits - 2u - (2u * channel)))) & 0xffu) / 255.0;
    }
    return answer;
}

// The mixes of the constraint `record` of the object `node` into `values`, and their count into `count`. The answer
// is REDDO2D_READ, or REDDO2D_NUMBER
static unsigned int spine_mixes_read(SpineImport *import, const SpineRecord *record, unsigned int node, double *values,
                                     unsigned int *count)
{
    const embed_bool early = import->version < SPINE_VERSION(4u, 0u);
    unsigned int answer = REDDO2D_READ;
    switch (record->kind)
    {
    case REDDO2D_CONSTRAINT_IK:
        *count = 2u;
        answer = spine_value_read(import, node, "mix", 1.0, &values[0]);
        return (answer == REDDO2D_READ) ? spine_value_read(import, node, "softness", 0.0, &values[1]) : answer;
    case REDDO2D_CONSTRAINT_PHYSICS:
        *count = 1u;
        return spine_value_read(import, node, "value", 1.0, &values[0]);
    default:
        break;
    }
    // a path has the first three mixes of a transform, and each of its mixes acts
    *count = (record->kind == REDDO2D_CONSTRAINT_PATH) ? 3u : 6u;
    const unsigned int mapped = (record->kind == REDDO2D_CONSTRAINT_PATH) ? 7u : record->mapped;
    for (unsigned int at = 0u; (answer == REDDO2D_READ) && (at < *count); at += 1u)
    {
        // From version 4.0, a mix of y takes the mix of x where a key leaves it out. Up to version 4.2 a mix of the
        // scale of y does the same. A mix of a property that the map of a transform of version 4.3 leaves out is 0
        const embed_bool scale_y = (at == 4u) && (import->version < SPINE_VERSION(4u, 3u));
        const double fallback = (!early && ((at == 2u) || scale_y)) ? values[at - 1u] : 1.0;
        answer = spine_value_read(import, node, early ? s_transform_mixes_early[at] : s_transform_mixes[at], fallback,
                                  &values[at]);
    }
    // a mix of y takes the mix of x as the key gives it, and so the mask comes after each read
    for (unsigned int at = 0u; at < *count; at += 1u)
    {
        values[at] = (((mapped >> at) & 1u) != 0u) ? values[at] : 0.0;
    }
    return answer;
}

// The values of the curves of the key `key` at the node `node` into `values`, in the units of Spine, and their count
// into `count`. The answer is REDDO2D_READ, or a refusal of a read
static unsigned int spine_channels_read(SpineImport *import, const SpineKey *key, unsigned int node, double *values,
                                        unsigned int *count)
{
    const embed_bool early = import->version < SPINE_VERSION(4u, 0u);
    const unsigned int timeline = key->timeline;
    const embed_bool paired = (timeline == REDDO2D_TIMELINE_TRANSLATE) || (timeline == REDDO2D_TIMELINE_SCALE) ||
                              (timeline == REDDO2D_TIMELINE_SHEAR);
    const embed_bool scaled = (timeline == REDDO2D_TIMELINE_SCALE) || (timeline == REDDO2D_TIMELINE_SCALE_X) ||
                              (timeline == REDDO2D_TIMELINE_SCALE_Y);
    // up to version 3.7 a scale that a key leaves out is 0
    const double fallback = (scaled && (import->version >= SPINE_VERSION(3u, 8u))) ? 1.0 : 0.0;
    unsigned int answer = REDDO2D_READ;
    *count = 1u;
    switch (timeline)
    {
    case REDDO2D_TIMELINE_ROTATE:
        return spine_value_read(import, node, early ? "angle" : "value", 0.0, &values[0]);
    case REDDO2D_TIMELINE_POSITION:
    case REDDO2D_TIMELINE_SPACING:
        return spine_value_read(import, node,
                                early ? ((timeline == REDDO2D_TIMELINE_POSITION) ? "position" : "spacing") : "value",
                                0.0, &values[0]);
    case REDDO2D_TIMELINE_RGBA:
    case REDDO2D_TIMELINE_RGB:
        *count = (timeline == REDDO2D_TIMELINE_RGBA) ? 4u : 3u;
        return spine_color_read(import, node, "color", 2u * *count, values);
    case REDDO2D_TIMELINE_RGBA2:
    case REDDO2D_TIMELINE_RGB2:
        *count = (timeline == REDDO2D_TIMELINE_RGBA2) ? 7u : 6u;
        answer = spine_color_read(import, node, "light", 2u * (*count - 3u), values);
        return (answer == REDDO2D_READ) ? spine_color_read(import, node, "dark", 6u, values + *count - 3u) : answer;
    case REDDO2D_TIMELINE_MIX:
        return spine_mixes_read(import, &import->records[SPINE_CONSTRAINTS][key->target], node, values, count);
    case REDDO2D_TIMELINE_DEFORM:
        values[0] = 0.0;
        return REDDO2D_READ;
    case REDDO2D_TIMELINE_INHERIT:
    case REDDO2D_TIMELINE_ATTACHMENT:
    case REDDO2D_TIMELINE_DRAWORDER:
    case REDDO2D_TIMELINE_RESET:
    case REDDO2D_TIMELINE_EVENT:
        *count = 0u;
        return REDDO2D_READ;
    default:
        break;
    }
    if (paired)
    {
        *count = 2u;
        answer = spine_value_read(import, node, "x", fallback, &values[0]);
        return (answer == REDDO2D_READ) ? spine_value_read(import, node, "y", fallback, &values[1]) : answer;
    }
    return spine_value_read(import, node, "value", fallback, &values[0]);
}

// The number `value` of the curve `channel` of the key `key` put on the line, its sign changed where the format turns
// the axes of the value
static void spine_channel_put(SpineImport *import, const SpineKey *key, unsigned int channel, double value)
{
    spine_number_put(import->out, (((s_negated[key->timeline] >> channel) & 1u) != 0u) ? -value : value);
}

// The handles of a curve of Spine up to version 3.8 as parts of the step into `parts`. Up to version 3.7 the curve is a
// list of 4 numbers. In version 3.8 it is the number c1 with the members c2, c3 and c4. The answer is REDDO2D_READ, or
// a refusal
static unsigned int spine_parts_read(SpineImport *import, unsigned int node, unsigned int curve, double *parts)
{
    static const char *const s_parts[3] = {"c2", "c3", "c4"};
    static const double s_defaults[3] = {0.0, 1.0, 1.0};
    unsigned int answer = REDDO2D_READ;
    if (import->tokens[curve].type == CFG_JSON_NUMBER)
    {
        answer = spine_number(import, curve, NULL, &parts[0]);
        for (unsigned int at = 0u; (answer == REDDO2D_READ) && (at < SPINE_ROWS(s_parts)); at += 1u)
        {
            answer = spine_value_read(import, node, s_parts[at], s_defaults[at], &parts[at + 1u]);
        }
        return answer;
    }
    unsigned int element = curve + 1u;
    answer = (spine_count(import, curve) < 4u) ? REDDO2D_RANGE : REDDO2D_READ;
    for (unsigned int at = 0u; (answer == REDDO2D_READ) && (at < 4u); at += 1u)
    {
        answer = spine_number(import, element, NULL, &parts[at]);
        element = import->tokens[element].next;
    }
    return answer;
}

// The curve of its own of the key `key` put on the line: the curve of Spine to the next key of its timeline. A last key
// and a key with no curve put none. The answer is REDDO2D_READ, or a refusal of a read
static unsigned int spine_curve_put(SpineImport *import, const SpineKey *key)
{
    const unsigned int curve = (key->next == 0u) ? 0u : spine_member(import, key->node, "curve");
    double from[REDDO2D_CURVES] = {0.0};
    double to[REDDO2D_CURVES] = {0.0};
    unsigned int count = 0u;
    unsigned int answer = (curve == 0u) ? REDDO2D_READ : spine_channels_read(import, key, key->node, from, &count);
    import->node = (curve != 0u) ? curve : import->node;
    // a timeline with no curve, such as the timeline of an attachment, takes none of its own
    if ((answer != REDDO2D_READ) || (count == 0u) || (import->tokens[curve].type == CFG_JSON_STRING))
    {
        mmgr_line_put(import->out, ((count != 0u) && (answer == REDDO2D_READ)) ? " curve stepped" : "");
        return answer;
    }
    answer = spine_channels_read(import, key, key->next, to, &count);
    to[0] = (key->timeline == REDDO2D_TIMELINE_DEFORM) ? 1.0 : to[0];
    double times[2] = {key->time, 0.0};
    answer = (answer == REDDO2D_READ) ? spine_number(import, key->next, "time", &times[1]) : answer;
    if (answer != REDDO2D_READ)
    {
        return answer;
    }
    mmgr_line_put(import->out, " curve bezier");
    if (import->version >= SPINE_VERSION(4u, 0u))
    {
        answer = (spine_count(import, curve) < (4u * count)) ? REDDO2D_RANGE : REDDO2D_READ;
        unsigned int element = curve + 1u;
        for (unsigned int at = 0u; (answer == REDDO2D_READ) && (at < (4u * count)); at += 1u)
        {
            double handle = 0.0;
            answer = spine_number(import, element, NULL, &handle);
            // each second number of a handle is a value of its curve, and the first is a time
            if ((at % 2u) == 0u)
            {
                spine_number_put(import->out, handle);
            }
            else
            {
                spine_channel_put(import, key, at / 4u, handle);
            }
            element = import->tokens[element].next;
        }
        return answer;
    }
    double parts[4] = {0.0, 0.0, 1.0, 1.0};
    answer = spine_parts_read(import, key->node, curve, parts);
    for (unsigned int channel = 0u; (answer == REDDO2D_READ) && (channel < count); channel += 1u)
    {
        for (unsigned int handle = 0u; handle < 2u; handle += 1u)
        {
            spine_number_put(import->out, times[0] + (parts[2u * handle] * (times[1] - times[0])));
            spine_channel_put(import, key, channel,
                              from[channel] + (parts[(2u * handle) + 1u] * (to[channel] - from[channel])));
        }
    }
    return answer;
}

// The values of the mix of an ik in the brackets of its key. They are the mix and the softness, then the bend, the
// compress and the stretch as truths. The bend changes, as the bend of the ik does. The answer is REDDO2D_READ, or a
// refusal of a read
static unsigned int spine_ik_put(SpineImport *import, unsigned int node, const double *values)
{
    static const char *const s_truths[3] = {"bendPositive", "compress", "stretch"};
    static const embed_bool s_defaults[3] = {EMBED_TRUE, EMBED_FALSE, EMBED_FALSE};
    spine_number_put(import->out, values[0]);
    spine_number_put(import->out, values[1]);
    unsigned int answer = REDDO2D_READ;
    for (unsigned int at = 0u; (answer == REDDO2D_READ) && (at < SPINE_ROWS(s_truths)); at += 1u)
    {
        embed_bool truth = s_defaults[at];
        answer = spine_truth(import, node, s_truths[at], &truth);
        spine_word_put(import->out, (truth != (at == 0u)) ? "true" : "false");
    }
    return answer;
}

// The words of the key `key` in its brackets but the numbers of its curves. The answer is REDDO2D_READ, or a refusal
static unsigned int spine_words_put(SpineImport *import, const SpineKey *key)
{
    char text[REDDO2D_CHAIN_BYTES];
    double offset = 0.0;
    unsigned int answer = REDDO2D_READ;
    switch (key->timeline)
    {
    case REDDO2D_TIMELINE_INHERIT:
        answer = spine_text(import, key->node, "inherit", SPINE_NAME, text, REDDO2D_CHAIN_BYTES);
        spine_word_put(import->out, (text[0] != '\0') ? text : "normal");
        return answer;
    case REDDO2D_TIMELINE_ATTACHMENT:
        answer = spine_text(import, key->node, "name", SPINE_NAME, text, REDDO2D_CHAIN_BYTES);
        if (text[0] != '\0')
        {
            spine_word_put(import->out, text);
        }
        return answer;
    case REDDO2D_TIMELINE_RGBA:
    case REDDO2D_TIMELINE_RGB:
        answer = spine_text(import, key->node, "color", SPINE_NAME, text, REDDO2D_CHAIN_BYTES);
        spine_word_put(import->out, text);
        return answer;
    case REDDO2D_TIMELINE_RGBA2:
    case REDDO2D_TIMELINE_RGB2:
        answer = spine_text(import, key->node, "light", SPINE_NAME, text, REDDO2D_CHAIN_BYTES);
        spine_word_put(import->out, text);
        answer = (answer == REDDO2D_READ) ? spine_text(import, key->node, "dark", SPINE_NAME, text, REDDO2D_CHAIN_BYTES)
                                          : answer;
        spine_word_put(import->out, text);
        return answer;
    case REDDO2D_TIMELINE_DRAWORDER:
        answer = (key->data != 0u) ? spine_number(import, key->data, "offset", &offset) : REDDO2D_READ;
        spine_number_put(import->out, offset);
        return answer;
    case REDDO2D_TIMELINE_DEFORM:
        answer = spine_text(import, key->data, NULL, SPINE_NAME, text, REDDO2D_CHAIN_BYTES);
        spine_word_put(import->out, text);
        answer = (answer == REDDO2D_READ) ? spine_text(import, key->skin, NULL, SPINE_NAME, text, REDDO2D_CHAIN_BYTES)
                                          : answer;
        // a key with no skin takes the skin `default`
        if (!EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = text, .other = "default", .cap = REDDO2D_CHAIN_BYTES))
        {
            mmgr_line_put(import->out, " skin");
            spine_word_put(import->out, text);
        }
        answer = (answer == REDDO2D_READ) ? spine_number(import, key->node, "offset", &offset) : answer;
        mmgr_line_put(import->out, (offset != 0.0) ? " offset" : "");
        if (offset != 0.0)
        {
            spine_number_put(import->out, offset);
        }
        return answer;
    case REDDO2D_TIMELINE_RESET:
        return REDDO2D_READ;
    default:
        break;
    }
    double values[REDDO2D_CURVES] = {0.0};
    unsigned int count = 0u;
    answer = spine_channels_read(import, key, key->node, values, &count);
    const embed_bool ik = (key->timeline == REDDO2D_TIMELINE_MIX) &&
                          (import->records[SPINE_CONSTRAINTS][key->target].kind == REDDO2D_CONSTRAINT_IK);
    if ((answer == REDDO2D_READ) && ik)
    {
        return spine_ik_put(import, key->node, values);
    }
    for (unsigned int at = 0u; (answer == REDDO2D_READ) && (at < count); at += 1u)
    {
        spine_channel_put(import, key, at, values[at]);
    }
    return answer;
}

// The lines of `vertices` of a deform key: the offsets of Spine from its `offset`, each y with its sign changed. The
// answer is REDDO2D_READ, or a refusal
static unsigned int spine_offsets_put(SpineImport *import, const SpineKey *key)
{
    double offset = 0.0;
    const unsigned int vertices = spine_member(import, key->node, "vertices");
    unsigned int answer = spine_number(import, key->node, "offset", &offset);
    import->node = key->node;
    // The reader of the format refuses an offset past REDDO2D_FILE_BYTES, and so the import refuses it too. The bound
    // comes first, and so each cast to unsigned int holds the offset
    if ((answer == REDDO2D_READ) &&
        ((offset < 0.0) || (offset > (double)REDDO2D_FILE_BYTES) || (offset != (double)(unsigned int)offset)))
    {
        return REDDO2D_RANGE;
    }
    // the offset is whole and from 0 to REDDO2D_FILE_BYTES where the answer is REDDO2D_READ
    const unsigned int flip = ((((unsigned int)offset) & 1u) == 0u) ? 1u : 0u;
    return (answer == REDDO2D_READ)
               ? spine_list_put(import, "vertices", vertices, 0u, spine_count(import, vertices), flip)
               : answer;
}

// The key `key` on a line of its own. The answer is REDDO2D_READ, or a refusal
static unsigned int spine_key_put(SpineImport *import, const SpineKey *key)
{
    import->node = key->node;
    if (key->timeline == REDDO2D_TIMELINE_EVENT)
    {
        char name[REDDO2D_CHAIN_BYTES];
        unsigned int answer = spine_text(import, key->node, "name", SPINE_NAME, name, REDDO2D_CHAIN_BYTES);
        mmgr_line_put(import->out, "event");
        spine_word_put(import->out, name);
        answer = (answer == REDDO2D_READ) ? spine_rows_put(import, key->node, s_event_rows, SPINE_ROWS(s_event_rows))
                                          : answer;
        mmgr_line_ch(import->out, '\n');
        return answer;
    }
    const unsigned int table = (key->timeline < REDDO2D_TIMELINE_ATTACHMENT) ? SPINE_BONES
                               : ((key->timeline >= REDDO2D_TIMELINE_MIX) && (key->timeline <= REDDO2D_TIMELINE_RESET))
                                   ? SPINE_CONSTRAINTS
                                   : SPINE_SLOTS;
    const SpineRecord *const record = &import->records[table][key->target];
    mmgr_line_put(import->out, (table == SPINE_CONSTRAINTS) ? record->name : record->chain);
    mmgr_line_ch(import->out, '.');
    mmgr_line_put(import->out, EMBED_CALL(reddo2d_skeleton.timeline, Reddo2dSkeletonCfg, .timeline = key->timeline));
    const embed_bool bare = (key->timeline == REDDO2D_TIMELINE_RESET) ||
                            ((key->timeline == REDDO2D_TIMELINE_ATTACHMENT) &&
                             (import->tokens[spine_member(import, key->node, "name")].type != CFG_JSON_STRING));
    // each word in the brackets puts a space before it, and the first word follows the bracket
    char words[(2u * REDDO2D_CHAIN_BYTES) + 256u];
    VerbaLinea line = {words, sizeof(words), 0ULL};
    VerbaLinea *const out = import->out;
    import->out = &line;
    unsigned int answer = bare ? REDDO2D_READ : spine_words_put(import, key);
    import->out = out;
    (void)mmgr_line_finish(&line);
    mmgr_line_put(out, bare ? "" : "(");
    mmgr_line_put(out, (words[0] == ' ') ? (words + 1) : words);
    mmgr_line_put(out, bare ? "" : ")");
    answer = (answer == REDDO2D_READ) ? spine_curve_put(import, key) : answer;
    mmgr_line_ch(import->out, '\n');
    return ((answer == REDDO2D_READ) && (key->timeline == REDDO2D_TIMELINE_DEFORM)) ? spine_offsets_put(import, key)
                                                                                    : answer;
}

// The animation of the name at the member `key`: its keys sorted by time, each time with its `time`. The answer is
// REDDO2D_READ, or a refusal
static unsigned int spine_animation_written(SpineImport *import, unsigned int key)
{
    char name[REDDO2D_CHAIN_BYTES];
    unsigned int answer = spine_text(import, key, NULL, SPINE_NAME, name, REDDO2D_CHAIN_BYTES);
    answer = (answer == REDDO2D_READ) ? spine_animation_walked(import, key + 1u) : answer;
    const unsigned int second_place =
        (answer == REDDO2D_READ)
            ? statement_sorted(import->keys, import->keys_count, sizeof(SpineKey), spine_key_order, import->owner)
            : 0u;
    answer = (second_place == REDDO2D_NONE) ? REDDO2D_NO_CELL : answer;
    mmgr_line_put(import->out, "animation");
    spine_word_put(import->out, name);
    mmgr_line_ch(import->out, '\n');
    for (unsigned int at = 0u; (answer == REDDO2D_READ) && (at < import->keys_count); at += 1u)
    {
        const SpineKey *const sorted_key = &import->keys[at];
        if ((at == 0u) || (sorted_key->time != import->keys[at - 1u].time))
        {
            mmgr_line_put(import->out, "time");
            spine_number_put(import->out, sorted_key->time);
            mmgr_line_ch(import->out, '\n');
        }
        answer = spine_key_put(import, sorted_key);
    }
    mmgr_line_put(import->out, "end\n");
    return answer;
}

unsigned int spine_animations_written(SpineImport *import)
{
    const unsigned int animations = spine_member(import, 0u, "animations");
    unsigned int key = animations + 1u;
    unsigned int answer = REDDO2D_READ;
    for (unsigned int at = 0u; (answer == REDDO2D_READ) && (at < spine_count(import, animations)); at += 1u)
    {
        answer = spine_animation_written(import, key);
        key = import->tokens[key + 1u].next;
    }
    return answer;
}

// the members of an animation, and the members of a key of an event that no row has
static const char *const s_animation_more[] = {
    "bones",  "slots",  "ik",          "transform", "path",      "paths",           "physics",
    "slider", "deform", "attachments", "drawOrder", "draworder", "drawOrderFolder", "events"};
static const char *const s_event_more[] = {"time", "name"};

void spine_animations_members(SpineImport *import)
{
    static const SpineMembers s_animation = {NULL, 0u, s_animation_more, SPINE_ROWS(s_animation_more)};
    static const SpineMembers s_event = {s_event_rows, SPINE_ROWS(s_event_rows), s_event_more,
                                         SPINE_ROWS(s_event_more)};
    const unsigned int animations = spine_member(import, 0u, "animations");
    unsigned int key = animations + 1u;
    for (unsigned int at = 0u; at < spine_count(import, animations); at += 1u)
    {
        spine_members_walked(import, SPINE_MEMBERS_ANIMATION, key + 1u, &s_animation);
        const unsigned int events = spine_member(import, key + 1u, "events");
        unsigned int element = events + 1u;
        for (unsigned int event = 0u; event < spine_count(import, events); event += 1u)
        {
            spine_members_walked(import, SPINE_MEMBERS_EVENT_KEY, element, &s_event);
            element = import->tokens[element].next;
        }
        key = import->tokens[key + 1u].next;
    }
}
