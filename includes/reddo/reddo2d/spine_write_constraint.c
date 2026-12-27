// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// spine_write_constraint.c: the constraints of an export to Spine. Up to version 4.2 each kind has a list of its own,
// and a constraint gives its order. From version 4.3 one list holds each kind, and its order is that of the pose.
//
// From version 4.3 a transform gives a map of its properties. A transform with no map takes each property to itself.
// Its map then has each property whose mix is not 0, in the setup pose or in a key
#include "memoria_operor/memoria_operor.h"
#include "spine_write_internal.h"

// the words of the kinds of a constraint, in the order of skeleton.h. Each is the name of its record in the ruleset
static const char *const s_kinds[REDDO2D_CONSTRAINT_KINDS] = {"ik", "transform", "path", "physics", "slider"};

// the numbers of a map after the offset of its first property, as sources of the rows of the record `map`
#define CONSTRAINT_MAP_VALUES 3u
static const StatementKey s_map_keys[CONSTRAINT_MAP_VALUES] = {
    {"offset", 0u, STATEMENT_NUMBER, 0u}, {"max", 1u, STATEMENT_NUMBER, 0u}, {"scale", 2u, STATEMENT_NUMBER, 0u}};

_Static_assert(((REDDO2D_TRANSFORM_MIX_ROTATE + REDDO2D_PROPERTY_SHEAR_Y) == REDDO2D_TRANSFORM_MIX_SHEAR_Y) &&
                   ((REDDO2D_PROPERTY_SHEAR_Y + 1u) == REDDO2D_PROPERTIES),
               "spine_write_constraint.c: the mixes of a transform go in the order of the properties");

// the bit of the value `value_` of a constraint
#define CONSTRAINT_BIT(value_) (1u << (value_))

// whether the record `record` of the ruleset has a row or a word for the key `key`
static int constraint_ruled(const SpineWrite *write, unsigned int record, const char *key)
{
    return EMBED_CALL(reddo2d_rules.found, Reddo2dRulesCfg, .rules_read = write->rules, .record = record, .key = key) !=
           REDDO2D_NONE;
}

// The scale of y of the ik with the values `values` and the given keys `given`, in the key that the record `record`
// has. From version 4.3 that is `scaleY`. A version before it has `uniform`, and the volume then stays in `scaleY`
static void constraint_ik_scaled(const SpineWrite *write, unsigned int record, double *values, unsigned int *given)
{
    const unsigned int scale_bit = CONSTRAINT_BIT(REDDO2D_IK_SCALE_Y);
    const unsigned int uniform_bit = CONSTRAINT_BIT(REDDO2D_IK_UNIFORM);
    // the mode is a small whole number
    const unsigned int mode = (unsigned int)values[REDDO2D_IK_SCALE_Y];
    const int scaled = constraint_ruled(write, record, "scaleY") || (mode == REDDO2D_SCALE_VOLUME);
    const unsigned int bit = scaled ? scale_bit : uniform_bit;
    values[REDDO2D_IK_UNIFORM] = (mode == REDDO2D_SCALE_UNIFORM) ? 1.0 : 0.0;
    *given = (*given & ~(scale_bit | uniform_bit)) | ((mode != REDDO2D_SCALE_NONE) ? bit : 0u);
}

// The properties that the maps of the transform `place` give, a bit for each. With no map, those are the properties
// whose mix is not 0 in the setup pose or in a key
static unsigned int constraint_mapped(const Reddo2dSkeleton *skeleton, unsigned int place)
{
    const Reddo2dConstraint *const own = &skeleton->constraints[place];
    unsigned int mapped = 0u;
    for (unsigned int map = 0u; map < own->maps; map += 1u)
    {
        mapped |= CONSTRAINT_BIT(own->map[map].to);
    }
    if (own->maps != 0u)
    {
        return mapped;
    }
    for (unsigned int property = 0u; property < REDDO2D_PROPERTIES; property += 1u)
    {
        mapped |= (own->value[REDDO2D_TRANSFORM_MIX_ROTATE + property] != 0.0) ? CONSTRAINT_BIT(property) : 0u;
    }
    for (unsigned int at = 0u; at < skeleton->count.keys; at += 1u)
    {
        const Reddo2dKey *const key = &skeleton->keys[at];
        const int mixes = (key->timeline == REDDO2D_TIMELINE_MIX) &&
                          (key->target == REDDO2D_SKELETON_PLACE(REDDO2D_SKELETON_CONSTRAINT, place));
        for (unsigned int property = 0u; mixes && (property < REDDO2D_PROPERTIES); property += 1u)
        {
            mapped |= (key->value[property] != 0.0) ? CONSTRAINT_BIT(property) : 0u;
        }
    }
    return mapped;
}

// The row of the property `property` in the record `record` of the ruleset, whose key is the mix of the property
static const Reddo2dRule *constraint_property(const SpineWrite *write, unsigned int record, unsigned int property)
{
    const Reddo2dRuleRecord *const rows = &write->rules->records[record];
    return (property < rows->rules) ? &write->rules->rules[rows->first_rule + property] : EMBED_NULL;
}

// the sign of the row `row` of a property, -1 where the property goes the other way in Spine
static double constraint_sign(const Reddo2dRule *row)
{
    return ((row != EMBED_NULL) && (row->negate == REDDO2D_RULE_NEGATED)) ? -1.0 : 1.0;
}

// The map `map` as the member of its second property. Each number takes the sign of its property
static void constraint_map_put(SpineWrite *write, unsigned int properties, unsigned int record,
                               const Reddo2dTransformMap *map)
{
    const Reddo2dRule *const to = constraint_property(write, properties, map->to);
    const double first = constraint_sign(constraint_property(write, properties, map->from));
    const double second = constraint_sign(to);
    // a sum with 0 takes the sign off a 0, and a float widens to a double with no loss
    const double values[CONSTRAINT_MAP_VALUES] = {(second * (double)map->offset) + 0.0,
                                                  (second * (double)map->max) + 0.0,
                                                  (first * second * (double)map->scale) + 0.0};
    const SpineSource source = {
        .keys = s_map_keys, .keys_count = CONSTRAINT_MAP_VALUES, .value = values, .given = 0xffffffffu};
    const Reddo2dRuleRecord *const rows = &write->rules->records[record];
    spine_write_opened(write, (to != EMBED_NULL) ? to->member : "", '{');
    spine_write_rows(write, rows->first_rule, rows->rules, &source);
    spine_write_closed(write, '}');
}

// The maps of the transform `place` as the record `properties` of the ruleset, an object by the first property of each
static void constraint_maps_put(SpineWrite *write, unsigned int place, unsigned int properties, unsigned int mapped)
{
    const Reddo2dConstraint *const own = &write->skeleton->constraints[place];
    const unsigned int record = spine_write_record(write, "map", EMBED_NULL, EMBED_NULL);
    if (record == REDDO2D_NONE)
    {
        return;
    }
    spine_write_opened(write, write->rules->records[properties].at, '{');
    for (unsigned int from = 0u; from < REDDO2D_PROPERTIES; from += 1u)
    {
        const Reddo2dRule *const row = constraint_property(write, properties, from);
        int open = 0;
        for (unsigned int at = 0u; at < REDDO2D_TRANSFORM_MAPS; at += 1u)
        {
            // with no map, the first map of each property is that of the property to itself
            const Reddo2dTransformMap same = {
                .from = from, .to = from, .max = (float)constraint_sign(row), .scale = 1.0f};
            const int plain = (own->maps == 0u) && (at == 0u) && ((mapped & CONSTRAINT_BIT(from)) != 0u);
            const int taken = plain || ((at < own->maps) && (own->map[at].from == from));
            const Reddo2dTransformMap *const map = plain ? &same : &own->map[at];
            if (!taken || (row == EMBED_NULL))
            {
                continue;
            }
            if (!open)
            {
                const double offset = (constraint_sign(row) * (double)map->from_offset) + 0.0;
                const Reddo2dRule *const offsets = &write->rules->rules[write->rules->records[record].first_rule];
                spine_write_opened(write, row->member, '{');
                if (offset != 0.0)
                {
                    // the offset is the first row of a map, and the first property has one under the same name
                    spine_write_member(write, offsets->member, spine_write_length(offsets->member));
                    spine_write_number(write, offset);
                }
                spine_write_opened(write, write->rules->records[record].at, '{');
                open = 1;
            }
            constraint_map_put(write, properties, record, map);
        }
        if (open)
        {
            spine_write_closed(write, '}');
            spine_write_closed(write, '}');
        }
    }
    spine_write_closed(write, '}');
}

// The values `values` and the given keys `given` of a transform as the version has them. A mix that no map gives is 0,
// as the runtimes of Spine have it. A version with no `localTarget` takes one that agrees with `local`
static void constraint_transform_turned(const SpineWrite *write, unsigned int record, unsigned int properties,
                                        unsigned int mapped, double *values, unsigned int *given)
{
    for (unsigned int property = 0u; (properties != REDDO2D_NONE) && (property < REDDO2D_PROPERTIES); property += 1u)
    {
        const int acts = (mapped & CONSTRAINT_BIT(property)) != 0u;
        double *const mix = &values[REDDO2D_TRANSFORM_MIX_ROTATE + property];
        *mix = acts ? *mix : 0.0;
    }
    const int agrees = values[REDDO2D_TRANSFORM_LOCAL] == values[REDDO2D_TRANSFORM_LOCAL_TARGET];
    if (agrees && !constraint_ruled(write, record, "localTarget"))
    {
        *given &= ~CONSTRAINT_BIT(REDDO2D_TRANSFORM_LOCAL_TARGET);
    }
}

// The values `values` of a slider as Spine has them. One with a bone, where `boned` is 1, has the sign of its property
// on its `from` and its `scale`, and no time. One with no bone has its time alone
static void constraint_slider_turned(const SpineWrite *write, int boned, double *values)
{
    static const unsigned int s_bone[] = {REDDO2D_SLIDER_FROM, REDDO2D_SLIDER_TO, REDDO2D_SLIDER_MAX,
                                          REDDO2D_SLIDER_LOCAL};
    const unsigned int properties = EMBED_CALL(reddo2d_rules.record, Reddo2dRulesCfg, .rules_read = write->rules,
                                               .name = "properties", .at = EMBED_NULL, .type = EMBED_NULL);
    // the read holds the property to the words of its table
    const unsigned int property = (unsigned int)values[REDDO2D_SLIDER_PROPERTY];
    const double sign =
        (properties == REDDO2D_NONE) ? 1.0 : constraint_sign(constraint_property(write, properties, property));
    if (boned)
    {
        values[REDDO2D_SLIDER_FROM] = (sign * values[REDDO2D_SLIDER_FROM]) + 0.0;
        values[REDDO2D_SLIDER_SCALE] = (sign * values[REDDO2D_SLIDER_SCALE]) + 0.0;
        values[REDDO2D_SLIDER_TIME] = 0.0;
        return;
    }
    for (unsigned int at = 0u; at < (EMBED_SIZEOF(s_bone) / EMBED_SIZEOF(s_bone[0])); at += 1u)
    {
        values[s_bone[at]] = 0.0;
    }
    values[REDDO2D_SLIDER_SCALE] = 1.0;
}

// The constraint `place` as an element of its list, by the record `record` of its kind
static void constraint_put(SpineWrite *write, unsigned int place, unsigned int record)
{
    const Reddo2dSkeleton *const skeleton = write->skeleton;
    const Reddo2dConstraint *const own = &skeleton->constraints[place];
    const unsigned int kind = own->kind;
    const unsigned int *const links = &skeleton->links[own->first_link];
    const unsigned int target = (own->target == REDDO2D_NONE) ? 0u : REDDO2D_SKELETON_INDEX(own->target);
    const int slides = kind == REDDO2D_CONSTRAINT_SLIDER;
    const int transforms = kind == REDDO2D_CONSTRAINT_TRANSFORM;
    const int boned = (own->links != 0u) && (slides || (kind == REDDO2D_CONSTRAINT_PHYSICS));
    const SpineName *const targets = (kind == REDDO2D_CONSTRAINT_PATH) ? write->slots : write->bones;
    double values[REDDO2D_CONSTRAINT_VALUES];
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = values, .src = own->value, .bytes = EMBED_SIZEOF(values));
    SpineSource source = {.value = values, .given = own->given};
    source.keys = skeleton_record_keys(REDDO2D_SKELETON_CONSTRAINT, kind, &source.keys_count);
    write->line = own->line;
    const unsigned int properties = transforms
                                        ? EMBED_CALL(reddo2d_rules.record, Reddo2dRulesCfg, .rules_read = write->rules,
                                                     .name = "properties", .at = EMBED_NULL, .type = EMBED_NULL)
                                        : REDDO2D_NONE;
    const unsigned int mapped = transforms ? constraint_mapped(skeleton, place) : 0u;
    if (kind == REDDO2D_CONSTRAINT_IK)
    {
        constraint_ik_scaled(write, record, values, &source.given);
    }
    if (transforms)
    {
        constraint_transform_turned(write, record, properties, mapped, values, &source.given);
    }
    if (slides)
    {
        constraint_slider_turned(write, boned, values);
        source.texts[3] = spine_write_named("animation", skeleton->animations[target].name);
        // a slider with no bone reads no property, and an empty text leaves the word out
        source.texts[4] = boned ? source.texts[4] : spine_write_named("property", "");
    }
    source.texts[0] = spine_write_named("chain", own->name);
    const char *const bone = boned ? write->bones[REDDO2D_SKELETON_INDEX(links[0])].name : "";
    source.texts[1] = (slides || (kind == REDDO2D_CONSTRAINT_PHYSICS))
                          ? spine_write_named("bone", bone)
                          : spine_write_named("target", targets[target].name);
    // the one list of version 4.3 has the kind of each constraint
    if (constraint_ruled(write, record, "type"))
    {
        source.texts[2] = spine_write_named("type", s_kinds[kind]);
    }
    source.links[0] = (SpineWriteLinks){.key = "bones", .links = links, .count = own->links};
    spine_write_opened(write, EMBED_NULL, '{');
    spine_write_record_put(write, record, &source);
    if (properties != REDDO2D_NONE)
    {
        constraint_maps_put(write, place, properties, mapped);
    }
    spine_write_closed(write, '}');
    if ((own->maps != 0u) && (properties == REDDO2D_NONE))
    {
        // the maps of a transform are no keys of its record
        spine_write_lost(write, "transform", "properties");
    }
}

// The constraints of the kind `kind` as a list of their own
static void constraint_kind_put(SpineWrite *write, unsigned int kind)
{
    const Reddo2dSkeleton *const skeleton = write->skeleton;
    unsigned int record = REDDO2D_NONE;
    for (unsigned int at = 0u; (write->answer == REDDO2D_READ) && (at < skeleton->count.constraints); at += 1u)
    {
        if (skeleton->constraints[at].kind != kind)
        {
            continue;
        }
        if (record == REDDO2D_NONE)
        {
            write->line = skeleton->constraints[at].line;
            record = spine_write_record(write, s_kinds[kind], EMBED_NULL, EMBED_NULL);
            if (record == REDDO2D_NONE)
            {
                return;
            }
            spine_write_opened(write, write->rules->records[record].at, '[');
        }
        constraint_put(write, at, record);
    }
    if (record != REDDO2D_NONE)
    {
        spine_write_closed(write, ']');
    }
}

// The constraint after the constraint `before` in the order of the pose, REDDO2D_NONE for the first one and after the
// last one. Two constraints of one order go in the order of the skeleton
static unsigned int constraint_next(const Reddo2dSkeleton *skeleton, unsigned int before)
{
    unsigned int found = REDDO2D_NONE;
    const double last = (before != REDDO2D_NONE) ? skeleton->constraints[before].value[REDDO2D_CONSTRAINT_ORDER] : 0.0;
    for (unsigned int at = 0u; at < skeleton->count.constraints; at += 1u)
    {
        const double order = skeleton->constraints[at].value[REDDO2D_CONSTRAINT_ORDER];
        const int after = (before == REDDO2D_NONE) || (order > last) || ((order == last) && (at > before));
        const int first =
            (found == REDDO2D_NONE) || (order < skeleton->constraints[found].value[REDDO2D_CONSTRAINT_ORDER]);
        found = (after && first) ? at : found;
    }
    return found;
}

void spine_write_constraints(SpineWrite *write)
{
    const Reddo2dSkeleton *const skeleton = write->skeleton;
    const unsigned int first = EMBED_CALL(reddo2d_rules.record, Reddo2dRulesCfg, .rules_read = write->rules,
                                          .name = s_kinds[0], .at = EMBED_NULL, .type = EMBED_NULL);
    const int listed = (first != REDDO2D_NONE) && (write->rules->records[first].type[0] != '\0');
    for (unsigned int kind = 0u; !listed && (kind < REDDO2D_CONSTRAINT_KINDS); kind += 1u)
    {
        constraint_kind_put(write, kind);
    }
    if (!listed || (skeleton->count.constraints == 0u))
    {
        return;
    }
    spine_write_opened(write, write->rules->records[first].at, '[');
    for (unsigned int at = constraint_next(skeleton, REDDO2D_NONE);
         (write->answer == REDDO2D_READ) && (at != REDDO2D_NONE); at = constraint_next(skeleton, at))
    {
        write->line = skeleton->constraints[at].line;
        const unsigned int record =
            spine_write_record(write, s_kinds[skeleton->constraints[at].kind], EMBED_NULL, EMBED_NULL);
        if (record != REDDO2D_NONE)
        {
            constraint_put(write, at, record);
        }
    }
    spine_write_closed(write, ']');
}
