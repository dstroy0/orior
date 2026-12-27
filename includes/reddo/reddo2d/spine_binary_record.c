// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// spine_binary_record.c: the bones, the `slot` records, the constraints and the events of the binary of Spine. Up to
// version 4.1 each value of a constraint is there. From version 4.2 a byte of flags gives which values are there. A
// value that is not there is 0 where the text does not say another. Up to version 4.2 each kind of constraint has a
// list of its own. From version 4.3 one list holds them all, each with its kind
#include "spine_binary_internal.h"

// the words of the codes of the file, each at the place of its code
static const char *const s_inherits[] = {"normal", "onlyTranslation", "noRotationOrReflection", "noScale",
                                         "noScaleOrReflection"};
static const char *const s_blends[] = {"normal", "additive", "multiply", "screen"};
static const char *const s_position_modes[] = {"fixed", "percent"};
static const char *const s_spacing_modes[] = {"length", "fixed", "percent", "proportional"};
static const char *const s_rotate_modes[] = {"tangent", "chain", "chainScale"};
static const char *const s_scale_modes[] = {"none", "uniform", "volume"};
static const char *const s_properties[] = {"rotate", "x", "y", "scaleX", "scaleY", "shearY"};

// the offsets of a transform and its mixes, in the order of the file
static const char *const s_offsets[] = {"rotation", "x", "y", "scaleX", "scaleY", "shearY"};
static const char *const s_mixes_early[] = {"rotateMix", "translateMix", "scaleMix", "shearMix"};
static const char *const s_mixes[] = {"mixRotate", "mixX", "mixY", "mixScaleX", "mixScaleY", "mixShearY"};

// the kinds of a constraint of version 4.3, as the file numbers them
#define SPINE_KIND_IK 0u
#define SPINE_KIND_PATH 1u
#define SPINE_KIND_TRANSFORM 2u
#define SPINE_KIND_PHYSICS 3u
#define SPINE_KINDS 5u

// The bones of the file
static void binary_bones_put(SpineBinary *binary)
{
    const embed_bool late = binary->version >= SPINE_VERSION(4u, 3u);
    const char *const inherit = (binary->version >= SPINE_VERSION(4u, 2u)) ? "inherit" : "transform";
    const unsigned int count = spine_binary_count(binary);
    spine_binary_grown(binary, SPINE_LIST_BONES, count);
    spine_binary_opened(binary, "bones", '[');
    for (unsigned int at = 0u; (binary->answer == REDDO2D_READ) && (at < count); at += 1u)
    {
        spine_binary_opened(binary, EMBED_NULL, '{');
        const unsigned int name = spine_binary_text(binary);
        spine_binary_listed(binary, SPINE_LIST_BONES, at, name);
        spine_binary_text_put(binary, "name", name);
        if (at != 0u)
        {
            const unsigned int parent = spine_binary_count(binary);
            spine_binary_text_put(binary, "parent", spine_binary_found(binary, SPINE_LIST_BONES, parent));
        }
        spine_binary_float_put(binary, "rotation", 0.0);
        spine_binary_float_put(binary, "x", 0.0);
        spine_binary_float_put(binary, "y", 0.0);
        spine_binary_float_put(binary, "scaleX", 1.0);
        spine_binary_float_put(binary, "scaleY", 1.0);
        spine_binary_float_put(binary, "shearX", 0.0);
        spine_binary_float_put(binary, "shearY", 0.0);
        // the length comes after the code of the inherit from version 4.3, and before it up to version 4.2
        if (!late)
        {
            spine_binary_float_put(binary, "length", 0.0);
        }
        const unsigned int code = spine_binary_count(binary);
        if (code != 0u)
        {
            spine_binary_code_put(binary, inherit, s_inherits, SPINE_ROWS(s_inherits), code);
        }
        if (late)
        {
            spine_binary_float_put(binary, "length", 0.0);
        }
        if (binary->version >= SPINE_VERSION(3u, 8u))
        {
            spine_binary_mark_put(binary, "skin", spine_binary_truth(binary), EMBED_FALSE);
        }
        if (binary->extra)
        {
            spine_binary_color_put(binary, "color", spine_binary_word(binary), 8u, 0x9b9b9bffu);
        }
        if (binary->extra && (binary->version >= SPINE_VERSION(4u, 2u)))
        {
            const unsigned int icon = spine_binary_text(binary);
            if (spine_binary_held(binary, icon))
            {
                spine_binary_text_put(binary, "icon", icon);
            }
            // the size and the turn of the icon, which only the editor of Spine reads
            if (late)
            {
                (void)spine_binary_float(binary);
                (void)spine_binary_float(binary);
            }
            spine_binary_mark_put(binary, "visible", spine_binary_truth(binary), EMBED_TRUE);
        }
        spine_binary_closed(binary, '}');
    }
    spine_binary_closed(binary, ']');
}

// The `slot` records of the file
static void binary_slots_put(SpineBinary *binary)
{
    const unsigned int count = spine_binary_count(binary);
    spine_binary_grown(binary, SPINE_LIST_SLOTS, count);
    spine_binary_opened(binary, "slots", '[');
    for (unsigned int at = 0u; (binary->answer == REDDO2D_READ) && (at < count); at += 1u)
    {
        spine_binary_opened(binary, EMBED_NULL, '{');
        const unsigned int name = spine_binary_text(binary);
        spine_binary_listed(binary, SPINE_LIST_SLOTS, at, name);
        spine_binary_text_put(binary, "name", name);
        const unsigned int bone = spine_binary_count(binary);
        spine_binary_text_put(binary, "bone", spine_binary_found(binary, SPINE_LIST_BONES, bone));
        spine_binary_color_put(binary, "color", spine_binary_word(binary), 8u, 0xffffffffu);
        if (binary->version >= SPINE_VERSION(3u, 6u))
        {
            // a dark color of each bit set is no dark color
            spine_binary_color_put(binary, "dark", spine_binary_word(binary), 6u, 0xffffffffu);
        }
        const unsigned int attachment = spine_binary_reference(binary);
        if (attachment != 0u)
        {
            spine_binary_text_put(binary, "attachment", attachment);
        }
        const unsigned int blend = spine_binary_count(binary);
        if (blend != 0u)
        {
            spine_binary_code_put(binary, "blend", s_blends, SPINE_ROWS(s_blends), blend);
        }
        if (binary->extra && (binary->version >= SPINE_VERSION(4u, 2u)))
        {
            spine_binary_mark_put(binary, "visible", spine_binary_truth(binary), EMBED_TRUE);
        }
        spine_binary_closed(binary, '}');
    }
    spine_binary_closed(binary, ']');
}

// The member `skin` of a constraint of the versions 3.8 to 4.1, or of a path up to version 4.2
static void binary_skin_put(SpineBinary *binary, unsigned int last)
{
    if ((binary->version >= SPINE_VERSION(3u, 8u)) && (binary->version <= last))
    {
        spine_binary_mark_put(binary, "skin", spine_binary_truth(binary), EMBED_FALSE);
    }
}

// The bones of a constraint, and then its target from the list `list` as the member `target`
static void binary_bound_put(SpineBinary *binary, const char *target, unsigned int list)
{
    const unsigned int count = spine_binary_count(binary);
    spine_binary_opened(binary, "bones", '[');
    for (unsigned int at = 0u; (binary->answer == REDDO2D_READ) && (at < count); at += 1u)
    {
        const unsigned int bone = spine_binary_count(binary);
        spine_binary_text_put(binary, EMBED_NULL, spine_binary_found(binary, SPINE_LIST_BONES, bone));
    }
    spine_binary_closed(binary, ']');
    const unsigned int place = spine_binary_count(binary);
    spine_binary_text_put(binary, target, spine_binary_found(binary, list, place));
}

// The members of an ik after its name and its order
static void binary_ik_put(SpineBinary *binary)
{
    binary_skin_put(binary, SPINE_VERSION(4u, 1u));
    binary_bound_put(binary, "target", SPINE_LIST_BONES);
    if (binary->version < SPINE_VERSION(4u, 2u))
    {
        spine_binary_float_put(binary, "mix", 1.0);
        if (binary->version >= SPINE_VERSION(3u, 8u))
        {
            spine_binary_float_put(binary, "softness", 0.0);
        }
        // the bend is the byte 1, or the byte of -1
        spine_binary_mark_put(binary, "bendPositive", spine_binary_byte(binary) == 1u, EMBED_TRUE);
        if (binary->version >= SPINE_VERSION(3u, 7u))
        {
            spine_binary_mark_put(binary, "compress", spine_binary_truth(binary), EMBED_FALSE);
            spine_binary_mark_put(binary, "stretch", spine_binary_truth(binary), EMBED_FALSE);
            spine_binary_mark_put(binary, "uniform", spine_binary_truth(binary), EMBED_FALSE);
        }
        return;
    }
    const embed_bool late = binary->version >= SPINE_VERSION(4u, 3u);
    const unsigned int flags = spine_binary_byte(binary);
    spine_binary_mark_put(binary, "skin", (flags & 1u) != 0u, EMBED_FALSE);
    if (late && ((flags & 2u) != 0u))
    {
        spine_binary_code_put(binary, "scaleY", s_scale_modes, SPINE_ROWS(s_scale_modes), spine_binary_byte(binary));
    }
    // version 4.2 marks a bend that is positive, and version 4.3 marks one that is not
    spine_binary_mark_put(binary, "bendPositive", late ? ((flags & 4u) == 0u) : ((flags & 2u) != 0u), EMBED_TRUE);
    spine_binary_mark_put(binary, "compress", (flags & (late ? 8u : 4u)) != 0u, EMBED_FALSE);
    spine_binary_mark_put(binary, "stretch", (flags & (late ? 16u : 8u)) != 0u, EMBED_FALSE);
    spine_binary_mark_put(binary, "uniform", !late && ((flags & 16u) != 0u), EMBED_FALSE);
    if ((flags & 32u) == 0u)
    {
        spine_binary_number_put(binary, "mix", 0.0);
    }
    else if ((flags & 64u) != 0u)
    {
        spine_binary_float_put(binary, "mix", 1.0);
    }
    if ((flags & 128u) != 0u)
    {
        spine_binary_float_put(binary, "softness", 0.0);
    }
}

// The next `count` floats put as the members `names`, each one that its bit of `flags` gives. A float that is not there
// is 0, and it goes out only where `always` holds
static void binary_flagged_put(SpineBinary *binary, const char *const *names, unsigned int count, unsigned int flags,
                               embed_bool always)
{
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        const double value = (((flags >> at) & 1u) != 0u) ? spine_binary_float(binary) : 0.0;
        if (always || (value != 0.0))
        {
            spine_binary_number_put(binary, names[at], value);
        }
    }
}

// The map of the properties of a transform of version 4.3, `count` of them
static void binary_properties_put(SpineBinary *binary, unsigned int count)
{
    spine_binary_opened(binary, "properties", '{');
    for (unsigned int at = 0u; (binary->answer == REDDO2D_READ) && (at < count); at += 1u)
    {
        const unsigned int property = spine_binary_byte(binary);
        spine_binary_refused(binary, property >= SPINE_ROWS(s_properties), REDDO2D_UNKNOWN);
        spine_binary_opened(binary, s_properties[property % SPINE_ROWS(s_properties)], '{');
        spine_binary_float_put(binary, "offset", 0.0);
        spine_binary_opened(binary, "to", '{');
        const unsigned int targets = spine_binary_byte(binary);
        for (unsigned int to_at = 0u; (binary->answer == REDDO2D_READ) && (to_at < targets); to_at += 1u)
        {
            const unsigned int target = spine_binary_byte(binary);
            spine_binary_refused(binary, target >= SPINE_ROWS(s_properties), REDDO2D_UNKNOWN);
            spine_binary_opened(binary, s_properties[target % SPINE_ROWS(s_properties)], '{');
            spine_binary_float_put(binary, "offset", 0.0);
            spine_binary_float_put(binary, "max", 1.0);
            spine_binary_float_put(binary, "scale", 1.0);
            spine_binary_closed(binary, '}');
        }
        spine_binary_closed(binary, '}');
        spine_binary_closed(binary, '}');
    }
    spine_binary_closed(binary, '}');
}

// The members of a transform after its name and its order
static void binary_transform_put(SpineBinary *binary)
{
    const embed_bool late = binary->version >= SPINE_VERSION(4u, 3u);
    const unsigned int every = (1u << SPINE_ROWS(s_offsets)) - 1u;
    binary_skin_put(binary, SPINE_VERSION(4u, 1u));
    binary_bound_put(binary, late ? "source" : "target", SPINE_LIST_BONES);
    if (binary->version < SPINE_VERSION(4u, 2u))
    {
        if (binary->version >= SPINE_VERSION(3u, 6u))
        {
            spine_binary_mark_put(binary, "local", spine_binary_truth(binary), EMBED_FALSE);
            spine_binary_mark_put(binary, "relative", spine_binary_truth(binary), EMBED_FALSE);
        }
        const embed_bool early = binary->version < SPINE_VERSION(4u, 0u);
        binary_flagged_put(binary, s_offsets, SPINE_ROWS(s_offsets), every, EMBED_FALSE);
        binary_flagged_put(binary, early ? s_mixes_early : s_mixes,
                           early ? SPINE_ROWS(s_mixes_early) : SPINE_ROWS(s_mixes), every, EMBED_TRUE);
        return;
    }
    const unsigned int flags = spine_binary_byte(binary);
    spine_binary_mark_put(binary, "skin", (flags & 1u) != 0u, EMBED_FALSE);
    spine_binary_mark_put(binary, late ? "localSource" : "local", (flags & 2u) != 0u, EMBED_FALSE);
    if (late)
    {
        spine_binary_mark_put(binary, "localTarget", (flags & 4u) != 0u, EMBED_FALSE);
        spine_binary_mark_put(binary, "additive", (flags & 8u) != 0u, EMBED_FALSE);
        spine_binary_mark_put(binary, "clamp", (flags & 16u) != 0u, EMBED_FALSE);
        binary_properties_put(binary, flags >> 5u);
        binary_flagged_put(binary, s_offsets, SPINE_ROWS(s_offsets), spine_binary_byte(binary), EMBED_FALSE);
        binary_flagged_put(binary, s_mixes, SPINE_ROWS(s_mixes), spine_binary_byte(binary), EMBED_TRUE);
        return;
    }
    spine_binary_mark_put(binary, "relative", (flags & 4u) != 0u, EMBED_FALSE);
    // the flags of the first 5 offsets are in the first byte, and the flag of the last one starts the second byte
    binary_flagged_put(binary, s_offsets, 5u, flags >> 3u, EMBED_FALSE);
    const unsigned int more = spine_binary_byte(binary);
    binary_flagged_put(binary, &s_offsets[5], 1u, more, EMBED_FALSE);
    binary_flagged_put(binary, s_mixes, SPINE_ROWS(s_mixes), more >> 1u, EMBED_TRUE);
}

// The members of a path after its name and its order
static void binary_path_put(SpineBinary *binary)
{
    const embed_bool late = binary->version >= SPINE_VERSION(4u, 3u);
    binary_skin_put(binary, SPINE_VERSION(4u, 2u));
    binary_bound_put(binary, late ? "slot" : "target", SPINE_LIST_SLOTS);
    unsigned int position = 0u;
    unsigned int spacing = 0u;
    unsigned int rotate = 0u;
    embed_bool turned = EMBED_TRUE;
    if (binary->version < SPINE_VERSION(4u, 2u))
    {
        position = spine_binary_count(binary);
        spacing = spine_binary_count(binary);
        rotate = spine_binary_count(binary);
    }
    else
    {
        const unsigned int flags = spine_binary_byte(binary);
        // the first flag of version 4.3 is the member `skin`, which version 4.2 gives as a byte of its own
        spine_binary_mark_put(binary, "skin", late && ((flags & 1u) != 0u), EMBED_FALSE);
        const unsigned int modes = late ? (flags >> 1u) : flags;
        position = modes & 1u;
        spacing = (modes >> 1u) & 3u;
        rotate = (modes >> 3u) & 3u;
        turned = (flags & 128u) != 0u;
    }
    spine_binary_code_put(binary, "positionMode", s_position_modes, SPINE_ROWS(s_position_modes), position);
    spine_binary_code_put(binary, "spacingMode", s_spacing_modes, SPINE_ROWS(s_spacing_modes), spacing);
    spine_binary_code_put(binary, "rotateMode", s_rotate_modes, SPINE_ROWS(s_rotate_modes), rotate);
    if (turned)
    {
        spine_binary_float_put(binary, "rotation", 0.0);
    }
    spine_binary_float_put(binary, "position", 0.0);
    spine_binary_float_put(binary, "spacing", 0.0);
    // a path has the mixes of a turn and of a move alone, the first of each table
    const embed_bool early = binary->version < SPINE_VERSION(4u, 0u);
    binary_flagged_put(binary, early ? s_mixes_early : s_mixes, early ? 2u : 3u, 7u, EMBED_TRUE);
}

// The mass of the inverse `inverse` of the file, with the fewest decimals that give the same inverse as a float
static double binary_mass(double inverse)
{
    const double whole = 1.0 / inverse;
    double mass = whole;
    embed_bool found = EMBED_FALSE;
    for (double places = 1.0; !found && (places <= 1000000.0) && (whole < 1000000.0) && (whole > 0.0); places *= 10.0)
    {
        // the product is below 1e12, which a long long holds
        const double kept = (double)(long long)((whole * places) + 0.5) / places;
        // Spine holds the mass and its inverse as floats
        found = (kept != 0.0) && ((float)(1.0 / kept) == (float)inverse);
        mass = found ? kept : mass;
    }
    return mass;
}

// The members of a physics constraint after its name and its order
static void binary_physics_put(SpineBinary *binary)
{
    static const char *const s_globals[] = {"inertiaGlobal", "strengthGlobal", "dampingGlobal", "massGlobal",
                                            "windGlobal",    "gravityGlobal",  "mixGlobal"};
    static const char *const s_moves[] = {"x", "y", "rotate"};
    const unsigned int bone = spine_binary_count(binary);
    spine_binary_text_put(binary, "bone", spine_binary_found(binary, SPINE_LIST_BONES, bone));
    const unsigned int flags = spine_binary_byte(binary);
    spine_binary_mark_put(binary, "skin", (flags & 1u) != 0u, EMBED_FALSE);
    binary_flagged_put(binary, s_moves, SPINE_ROWS(s_moves), flags >> 1u, EMBED_FALSE);
    double scale = ((flags & 16u) != 0u) ? spine_binary_float(binary) : 0.0;
    // version 4.3 gives the mode of the scale of y inside the scale of x, as a number below 0
    if ((binary->version >= SPINE_VERSION(4u, 3u)) && (scale < 0.0))
    {
        const embed_bool volume = scale < -2.0;
        spine_binary_word_put(binary, "scaleY", s_scale_modes[volume ? 2u : 1u]);
        scale = (volume ? -2.0 : -1.0) - scale;
    }
    if (scale != 0.0)
    {
        spine_binary_number_put(binary, "scaleX", scale);
    }
    if ((flags & 32u) != 0u)
    {
        spine_binary_float_put(binary, "shearX", 0.0);
    }
    if ((flags & 64u) != 0u)
    {
        spine_binary_float_put(binary, "limit", 5000.0);
    }
    const unsigned int steps = spine_binary_byte(binary);
    if (steps != 60u)
    {
        spine_binary_number_put(binary, "fps", (double)steps);
    }
    spine_binary_number_put(binary, "inertia", spine_binary_float(binary));
    spine_binary_float_put(binary, "strength", 100.0);
    spine_binary_number_put(binary, "damping", spine_binary_float(binary));
    // the file gives 1 over the mass, and the JSON gives the mass
    const double inverse = ((flags & 128u) != 0u) ? spine_binary_float(binary) : 1.0;
    spine_binary_refused(binary, inverse == 0.0, REDDO2D_RANGE);
    if ((inverse != 0.0) && (inverse != 1.0))
    {
        spine_binary_number_put(binary, "mass", binary_mass(inverse));
    }
    spine_binary_float_put(binary, "wind", 0.0);
    spine_binary_float_put(binary, "gravity", 0.0);
    const unsigned int global = spine_binary_byte(binary);
    for (unsigned int at = 0u; at < SPINE_ROWS(s_globals); at += 1u)
    {
        spine_binary_mark_put(binary, s_globals[at], ((global >> at) & 1u) != 0u, EMBED_FALSE);
    }
    if ((global & 128u) != 0u)
    {
        spine_binary_float_put(binary, "mix", 1.0);
    }
}

// The members of a slider after its name. The file gives the name of its animation after the animations. A slider with
// a bone has no time. The most of its time is in that place where the file has the data of the editor of Spine
static void binary_slider_put(SpineBinary *binary)
{
    const unsigned int flags = spine_binary_byte(binary);
    const embed_bool boned = (flags & 64u) != 0u;
    spine_binary_mark_put(binary, "skin", (flags & 1u) != 0u, EMBED_FALSE);
    spine_binary_mark_put(binary, "loop", (flags & 2u) != 0u, EMBED_FALSE);
    spine_binary_mark_put(binary, "additive", (flags & 4u) != 0u, EMBED_FALSE);
    if ((flags & 8u) != 0u)
    {
        spine_binary_float_put(binary, (boned && binary->extra) ? "max" : "time", 0.0);
    }
    if ((flags & 16u) == 0u)
    {
        spine_binary_number_put(binary, "mix", 0.0);
    }
    else if ((flags & 32u) != 0u)
    {
        spine_binary_float_put(binary, "mix", 1.0);
    }
    if (boned)
    {
        spine_binary_mark_put(binary, "local", (flags & 128u) != 0u, EMBED_FALSE);
        const unsigned int bone = spine_binary_count(binary);
        spine_binary_text_put(binary, "bone", spine_binary_found(binary, SPINE_LIST_BONES, bone));
        spine_binary_float_put(binary, "from", 0.0);
        spine_binary_code_put(binary, "property", s_properties, SPINE_ROWS(s_properties), spine_binary_byte(binary));
        spine_binary_float_put(binary, "to", 0.0);
        spine_binary_float_put(binary, "scale", 1.0);
    }
    if ((binary->driven != REDDO2D_NONE) && (binary->answer == REDDO2D_READ))
    {
        // the first pass read each slider, and thus its list has this one
        spine_binary_text_put(binary, "animation", binary->places[binary->driven + binary->sliders]);
    }
    binary->sliders += 1u;
}

// A kind of constraint: the member of the JSON that holds its list, the list of its names, and the write of its members
typedef struct
{
    const char *word;
    unsigned int list;
    void (*put)(SpineBinary *binary);
} SpineBinaryKind;

// the kinds of a constraint, each at its number in version 4.3
static const SpineBinaryKind s_kinds[SPINE_KINDS] = {{"ik", SPINE_LIST_IK, binary_ik_put},
                                                     {"path", SPINE_LIST_PATH, binary_path_put},
                                                     {"transform", SPINE_LIST_TRANSFORM, binary_transform_put},
                                                     {"physics", SPINE_LIST_PHYSICS, binary_physics_put},
                                                     {"slider", SPINE_LIST_SLIDER, binary_slider_put}};

// The list of the constraints of the kind `kind`, up to version 4.2
static void binary_constraints_put(SpineBinary *binary, const SpineBinaryKind *kind)
{
    const unsigned int count = spine_binary_count(binary);
    spine_binary_grown(binary, kind->list, count);
    spine_binary_opened(binary, kind->word, '[');
    for (unsigned int at = 0u; (binary->answer == REDDO2D_READ) && (at < count); at += 1u)
    {
        spine_binary_opened(binary, EMBED_NULL, '{');
        const unsigned int name = spine_binary_text(binary);
        spine_binary_listed(binary, kind->list, at, name);
        spine_binary_text_put(binary, "name", name);
        spine_binary_number_put(binary, "order", (double)spine_binary_count(binary));
        kind->put(binary);
        spine_binary_closed(binary, '}');
    }
    spine_binary_closed(binary, ']');
}

// The one list of the constraints of version 4.3
static void binary_constraints_late_put(SpineBinary *binary)
{
    const unsigned int count = spine_binary_count(binary);
    spine_binary_grown(binary, SPINE_LIST_CONSTRAINTS, count);
    spine_binary_grown(binary, SPINE_LIST_KINDS, count);
    spine_binary_opened(binary, "constraints", '[');
    for (unsigned int at = 0u; (binary->answer == REDDO2D_READ) && (at < count); at += 1u)
    {
        const unsigned int name = spine_binary_text(binary);
        const unsigned int kind = spine_binary_byte(binary);
        spine_binary_refused(binary, kind >= SPINE_KINDS, REDDO2D_UNKNOWN);
        const SpineBinaryKind *const row = &s_kinds[kind % SPINE_KINDS];
        spine_binary_listed(binary, SPINE_LIST_CONSTRAINTS, at, name);
        // the list of a kind stands for the kind
        spine_binary_listed(binary, SPINE_LIST_KINDS, at, row->list);
        spine_binary_opened(binary, EMBED_NULL, '{');
        spine_binary_word_put(binary, "type", row->word);
        spine_binary_text_put(binary, "name", name);
        row->put(binary);
        spine_binary_closed(binary, '}');
    }
    spine_binary_closed(binary, ']');
}

void spine_binary_records_put(SpineBinary *binary)
{
    binary_bones_put(binary);
    binary_slots_put(binary);
    if (binary->version >= SPINE_VERSION(4u, 3u))
    {
        binary_constraints_late_put(binary);
        return;
    }
    binary_constraints_put(binary, &s_kinds[SPINE_KIND_IK]);
    binary_constraints_put(binary, &s_kinds[SPINE_KIND_TRANSFORM]);
    binary_constraints_put(binary, &s_kinds[SPINE_KIND_PATH]);
    if (binary->version >= SPINE_VERSION(4u, 2u))
    {
        binary_constraints_put(binary, &s_kinds[SPINE_KIND_PHYSICS]);
    }
}

void spine_binary_events_put(SpineBinary *binary)
{
    // the versions 3.8 to 4.1 give the name of an event through the table of texts
    const embed_bool named_once =
        (binary->version >= SPINE_VERSION(3u, 8u)) && (binary->version <= SPINE_VERSION(4u, 1u));
    const unsigned int count = spine_binary_count(binary);
    spine_binary_grown(binary, SPINE_LIST_EVENTS, count);
    spine_binary_grown(binary, SPINE_LIST_AUDIO, count);
    spine_binary_opened(binary, "events", '{');
    for (unsigned int at = 0u; (binary->answer == REDDO2D_READ) && (at < count); at += 1u)
    {
        const unsigned int name = named_once ? spine_binary_reference(binary) : spine_binary_text(binary);
        spine_binary_listed(binary, SPINE_LIST_EVENTS, at, name);
        spine_binary_opened_at(binary, name, '{');
        const embed_i32 whole = spine_binary_signed(binary);
        if (whole != 0)
        {
            spine_binary_number_put(binary, "int", (double)whole);
        }
        spine_binary_float_put(binary, "float", 0.0);
        const unsigned int text = spine_binary_text(binary);
        if (spine_binary_held(binary, text))
        {
            spine_binary_text_put(binary, "string", text);
        }
        const unsigned int audio = (binary->version >= SPINE_VERSION(3u, 7u)) ? spine_binary_text(binary) : 0u;
        // an event with an audio gives its volume and its balance, though the text of the audio has no byte
        if ((audio != 0u) && (binary->bytes[audio] != 0u))
        {
            spine_binary_listed(binary, SPINE_LIST_AUDIO, at, audio);
            spine_binary_text_put(binary, "audio", audio);
            spine_binary_float_put(binary, "volume", 1.0);
            spine_binary_float_put(binary, "balance", 0.0);
        }
        spine_binary_closed(binary, '}');
    }
    spine_binary_closed(binary, '}');
}
