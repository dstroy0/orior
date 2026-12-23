// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// spine_record.c: the head, the bones, the `slot` records, the constraints and the events of an import of Spine. A
// static table of rows gives the keys of each record, as the read of a skeleton gives them (skeleton_statement.c).
//
// A constraint takes each value that Spine gives it, and each default of Spine that the format does not share. Up to
// version 3.8, a transform and a path give their mixes as a mix of a turn, a move, a scale and a shear. From version
// 4.3, a transform gives its mixes through a map of properties. The format holds a map of each property to itself. That
// map has an offset of 0, a scale of 1 and no clamp
#include "cellularum_laboro/cellularum_laboro.h"
#include "spine_internal.h"

// the rows of the keys of a bone
static const SpineRow s_bone_rows[] = {{"x", "x", SPINE_ROW_NUMBER, 0u, 0.0},
                                       {"y", "y", SPINE_ROW_NUMBER, SPINE_ROW_NEGATE, 0.0},
                                       {"rotation", "rotation", SPINE_ROW_NUMBER, SPINE_ROW_NEGATE, 0.0},
                                       {"scaleX", "scaleX", SPINE_ROW_NUMBER, 0u, 1.0},
                                       {"scaleY", "scaleY", SPINE_ROW_NUMBER, 0u, 1.0},
                                       {"shearX", "shearX", SPINE_ROW_NUMBER, SPINE_ROW_NEGATE, 0.0},
                                       {"shearY", "shearY", SPINE_ROW_NUMBER, SPINE_ROW_NEGATE, 0.0},
                                       {"length", "length", SPINE_ROW_NUMBER, 0u, 0.0},
                                       {"inherit", "inherit", SPINE_ROW_WORD, 0u, 0.0},
                                       {"transform", "transform", SPINE_ROW_WORD, 0u, 0.0},
                                       {"skin", "skin", SPINE_ROW_TRUTH, 0u, 0.0},
                                       {"color", "color", SPINE_ROW_WORD, 0u, 0.0},
                                       {"icon", "icon", SPINE_ROW_WORD, 0u, 0.0},
                                       {"visible", "visible", SPINE_ROW_TRUTH, 0u, 1.0}};

// the rows of the keys of a `slot`
static const SpineRow s_slot_rows[] = {{"attachment", "attachment", SPINE_ROW_WORD, 0u, 0.0},
                                       {"color", "color", SPINE_ROW_WORD, 0u, 0.0},
                                       {"dark", "dark", SPINE_ROW_WORD, 0u, 0.0},
                                       {"blend", "blend", SPINE_ROW_WORD, 0u, 0.0},
                                       {"visible", "visible", SPINE_ROW_TRUTH, 0u, 1.0}};

// the rows of the keys of the head after the box, each on a line of its own
static const SpineRow s_head_rows[] = {{"fps", "fps", SPINE_ROW_NUMBER, 0u, 30.0},
                                       {"images", "images", SPINE_ROW_TEXT, 0u, 0.0},
                                       {"audio", "audio", SPINE_ROW_TEXT, 0u, 0.0},
                                       {"referenceScale", "referenceScale", SPINE_ROW_NUMBER, 0u, 100.0}};

// The rows of the keys of an ik. Spine bends a positive bend counterclockwise, and the format clockwise. Thus the bend
// changes, and it goes into the text where Spine leaves it out
static const SpineRow s_ik_rows[] = {
    {"skin", "skin", SPINE_ROW_TRUTH, 0u, 0.0},
    {"bones", "bones", SPINE_ROW_BONES, 0u, 0.0},
    {"target", "target", SPINE_ROW_BONE, 0u, 0.0},
    {"mix", "mix", SPINE_ROW_NUMBER, 0u, 1.0},
    {"softness", "softness", SPINE_ROW_NUMBER, 0u, 0.0},
    {"bendPositive", "bendPositive", SPINE_ROW_TRUTH, SPINE_ROW_NEGATE | SPINE_ROW_ALWAYS, 1.0},
    {"compress", "compress", SPINE_ROW_TRUTH, 0u, 0.0},
    {"stretch", "stretch", SPINE_ROW_TRUTH, 0u, 0.0},
    {"uniform", "uniform", SPINE_ROW_TRUTH, 0u, 0.0}};

// The rows of the keys of a transform up to version 4.2 but its mixes. A transform of one bone can give it as `bone`.
// The target of version 4.3 is its `source`
static const SpineRow s_transform_rows[] = {{"skin", "skin", SPINE_ROW_TRUTH, 0u, 0.0},
                                            {"bones", "bones", SPINE_ROW_BONES, 0u, 0.0},
                                            {"bone", "bones", SPINE_ROW_BONE, 0u, 0.0},
                                            {"target", "target", SPINE_ROW_BONE, 0u, 0.0},
                                            {"source", "target", SPINE_ROW_BONE, 0u, 0.0},
                                            {"rotation", "rotation", SPINE_ROW_NUMBER, SPINE_ROW_NEGATE, 0.0},
                                            {"x", "x", SPINE_ROW_NUMBER, 0u, 0.0},
                                            {"y", "y", SPINE_ROW_NUMBER, SPINE_ROW_NEGATE, 0.0},
                                            {"scaleX", "scaleX", SPINE_ROW_NUMBER, 0u, 0.0},
                                            {"scaleY", "scaleY", SPINE_ROW_NUMBER, 0u, 0.0},
                                            {"shearY", "shearY", SPINE_ROW_NUMBER, SPINE_ROW_NEGATE, 0.0},
                                            {"local", "local", SPINE_ROW_TRUTH, 0u, 0.0},
                                            {"relative", "relative", SPINE_ROW_TRUTH, 0u, 0.0},
                                            {"localSource", "local", SPINE_ROW_TRUTH, 0u, 0.0},
                                            {"additive", "relative", SPINE_ROW_TRUTH, 0u, 0.0}};

// The mixes of a transform before version 4.0. A move, a scale and a shear give their mix to both of their axes
static const SpineRow s_transform_mixes_3[] = {{"rotateMix", "mixRotate", SPINE_ROW_NUMBER, SPINE_ROW_ALWAYS, 1.0},
                                               {"translateMix", "mixX", SPINE_ROW_NUMBER, SPINE_ROW_ALWAYS, 1.0},
                                               {"translateMix", "mixY", SPINE_ROW_NUMBER, SPINE_ROW_ALWAYS, 1.0},
                                               {"scaleMix", "mixScaleX", SPINE_ROW_NUMBER, SPINE_ROW_ALWAYS, 1.0},
                                               {"scaleMix", "mixScaleY", SPINE_ROW_NUMBER, SPINE_ROW_ALWAYS, 1.0},
                                               {"shearMix", "mixShearY", SPINE_ROW_NUMBER, SPINE_ROW_ALWAYS, 1.0}};

// The mixes of a transform from version 4.0, in the order of the properties of version 4.3. A mix of y that a
// transform leaves out takes the mix of x in Spine and in the format. SPINE_PROPERTY_Y is the place of y, after x
#define SPINE_PROPERTIES 6u
#define SPINE_PROPERTY_Y 2u
static const SpineRow s_transform_mixes[SPINE_PROPERTIES] = {
    {"mixRotate", "mixRotate", SPINE_ROW_NUMBER, 0u, 1.0}, {"mixX", "mixX", SPINE_ROW_NUMBER, 0u, 1.0},
    {"mixY", "mixY", SPINE_ROW_NUMBER, 0u, 1.0},           {"mixScaleX", "mixScaleX", SPINE_ROW_NUMBER, 0u, 1.0},
    {"mixScaleY", "mixScaleY", SPINE_ROW_NUMBER, 0u, 1.0}, {"mixShearY", "mixShearY", SPINE_ROW_NUMBER, 0u, 1.0}};

// the properties of a transform of version 4.3, in the order of its mixes
static const char *const s_properties[SPINE_PROPERTIES] = {"rotate", "x", "y", "scaleX", "scaleY", "shearY"};

// The rows of the keys of a path but its mixes. The target of version 4.3 is its `slot`
static const SpineRow s_path_rows[] = {{"skin", "skin", SPINE_ROW_TRUTH, 0u, 0.0},
                                       {"bones", "bones", SPINE_ROW_BONES, 0u, 0.0},
                                       {"target", "target", SPINE_ROW_SLOT, 0u, 0.0},
                                       {"slot", "target", SPINE_ROW_SLOT, 0u, 0.0},
                                       {"positionMode", "positionMode", SPINE_ROW_WORD, 0u, 0.0},
                                       {"spacingMode", "spacingMode", SPINE_ROW_WORD, 0u, 0.0},
                                       {"rotateMode", "rotateMode", SPINE_ROW_WORD, 0u, 0.0},
                                       {"rotation", "rotation", SPINE_ROW_NUMBER, SPINE_ROW_NEGATE, 0.0},
                                       {"position", "position", SPINE_ROW_NUMBER, 0u, 0.0},
                                       {"spacing", "spacing", SPINE_ROW_NUMBER, 0u, 0.0}};

// The mixes of a path before version 4.0, and from it. From version 4.0 to 4.2, a mix of y that a path leaves out is 1.
// In version 4.3, it takes the mix of x, as in the format
static const SpineRow s_path_mixes_3[] = {{"rotateMix", "mixRotate", SPINE_ROW_NUMBER, SPINE_ROW_ALWAYS, 1.0},
                                          {"translateMix", "mixX", SPINE_ROW_NUMBER, SPINE_ROW_ALWAYS, 1.0},
                                          {"translateMix", "mixY", SPINE_ROW_NUMBER, SPINE_ROW_ALWAYS, 1.0}};
static const SpineRow s_path_mixes[] = {{"mixRotate", "mixRotate", SPINE_ROW_NUMBER, 0u, 1.0},
                                        {"mixX", "mixX", SPINE_ROW_NUMBER, 0u, 1.0}};

// The rows of the keys of a physics constraint but its inertia and its damping, whose defaults change in version 4.3
static const SpineRow s_physics_rows[] = {{"skin", "skin", SPINE_ROW_TRUTH, 0u, 0.0},
                                          {"bone", "bone", SPINE_ROW_BONE, 0u, 0.0},
                                          {"x", "x", SPINE_ROW_NUMBER, 0u, 0.0},
                                          {"y", "y", SPINE_ROW_NUMBER, 0u, 0.0},
                                          {"rotate", "rotate", SPINE_ROW_NUMBER, 0u, 0.0},
                                          {"scaleX", "scaleX", SPINE_ROW_NUMBER, 0u, 0.0},
                                          {"shearX", "shearX", SPINE_ROW_NUMBER, 0u, 0.0},
                                          {"limit", "limit", SPINE_ROW_NUMBER, 0u, 5000.0},
                                          {"fps", "fps", SPINE_ROW_NUMBER, 0u, 60.0},
                                          {"strength", "strength", SPINE_ROW_NUMBER, 0u, 100.0},
                                          {"mass", "mass", SPINE_ROW_NUMBER, 0u, 1.0},
                                          {"wind", "wind", SPINE_ROW_NUMBER, 0u, 0.0},
                                          {"gravity", "gravity", SPINE_ROW_NUMBER, 0u, 0.0},
                                          {"mix", "mix", SPINE_ROW_NUMBER, 0u, 1.0},
                                          {"inertiaGlobal", "inertiaGlobal", SPINE_ROW_TRUTH, 0u, 0.0},
                                          {"strengthGlobal", "strengthGlobal", SPINE_ROW_TRUTH, 0u, 0.0},
                                          {"dampingGlobal", "dampingGlobal", SPINE_ROW_TRUTH, 0u, 0.0},
                                          {"massGlobal", "massGlobal", SPINE_ROW_TRUTH, 0u, 0.0},
                                          {"windGlobal", "windGlobal", SPINE_ROW_TRUTH, 0u, 0.0},
                                          {"gravityGlobal", "gravityGlobal", SPINE_ROW_TRUTH, 0u, 0.0},
                                          {"mixGlobal", "mixGlobal", SPINE_ROW_TRUTH, 0u, 0.0}};

// the rows of the keys of an event
static const SpineRow s_event_rows[] = {
    {"int", "int", SPINE_ROW_NUMBER, 0u, 0.0},       {"float", "float", SPINE_ROW_NUMBER, 0u, 0.0},
    {"string", "string", SPINE_ROW_TEXT, 0u, 0.0},   {"audio", "audio", SPINE_ROW_TEXT, 0u, 0.0},
    {"volume", "volume", SPINE_ROW_NUMBER, 0u, 1.0}, {"balance", "balance", SPINE_ROW_NUMBER, 0u, 0.0}};

// The head: the name, the box round the setup pose, and the keys after it. Spine puts the box from its y up, and the
// format from its y down.
//
// From version 3.8 the head gives its place, and a side that is not there is 0. Before it, a head gives its size alone.
// The text then has no place, where the caller closes the head with the box of the setup pose. The answer is
// REDDO2D_READ, or a refusal of a read
static unsigned int spine_head_written(SpineImport *import, const char *name)
{
    VerbaLinea *const out = import->out;
    const unsigned int head = spine_member(import, 0u, "skeleton");
    double box[4] = {0.0, 0.0, 0.0, 0.0};
    static const char *const s_box[4] = {"x", "y", "width", "height"};
    unsigned int answer = REDDO2D_READ;
    for (unsigned int at = 0u; (answer == REDDO2D_READ) && (at < SPINE_ROWS(s_box)); at += 1u)
    {
        answer = spine_number(import, head, s_box[at], &box[at]);
    }
    mmgr_line_put(out, "skeleton");
    spine_word_put(out, name);
    const embed_bool sized = (box[2] > 0.0) && (box[3] > 0.0);
    const embed_bool placed = (import->version >= SPINE_VERSION(3u, 8u)) || (spine_member(import, head, "x") != 0u) ||
                              (spine_member(import, head, "y") != 0u);
    if ((import->boxed == NULL) || placed || !sized)
    {
        mmgr_line_put(out, "\nx");
        spine_number_put(out, box[0]);
        mmgr_line_put(out, "\ny");
        spine_number_put(out, -(box[1] + box[3]));
    }
    if (import->boxed != NULL)
    {
        *import->boxed = (placed && sized) ? 1u : 0u;
    }
    mmgr_line_ch(out, '\n');
    if (sized)
    {
        mmgr_line_put(out, "size");
        spine_number_put(out, box[2]);
        spine_number_put(out, box[3]);
        mmgr_line_ch(out, '\n');
    }
    // a row puts a space before its word, and a statement of the head begins its line with its word
    char row[(2u * REDDO2D_CHAIN_BYTES) + 32u];
    for (unsigned int at = 0u; (answer == REDDO2D_READ) && (at < SPINE_ROWS(s_head_rows)); at += 1u)
    {
        VerbaLinea line = {row, sizeof(row), 0ULL};
        import->out = &line;
        answer = spine_rows_put(import, head, &s_head_rows[at], 1u);
        import->out = out;
        (void)mmgr_line_finish(&line);
        mmgr_line_put(out, (row[0] != '\0') ? (row + 1) : "");
        mmgr_line_put(out, (row[0] != '\0') ? "\n" : "");
    }
    return answer;
}

// Each record of the table `table`, in the order of the file, as the statement `word` with the rows `rows`. The
// answer is REDDO2D_READ, or a refusal of a read
static unsigned int spine_chains_written(SpineImport *import, unsigned int table, const char *word,
                                         const SpineRow *rows, unsigned int count)
{
    unsigned int answer = REDDO2D_READ;
    for (unsigned int order = 0u; (answer == REDDO2D_READ) && (order < import->counts[table]); order += 1u)
    {
        const SpineRecord *const record = &import->records[table][import->orders[table][order]];
        mmgr_line_put(import->out, word);
        spine_word_put(import->out, record->chain);
        answer = spine_rows_put(import, record->node, rows, count);
        mmgr_line_ch(import->out, '\n');
    }
    return answer;
}

// The place of the property `name` in s_properties, SPINE_PROPERTIES where none has it
static unsigned int spine_property_found(const char *name)
{
    unsigned int found = SPINE_PROPERTIES;
    for (unsigned int at = 0u; at < SPINE_PROPERTIES; at += 1u)
    {
        found =
            EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = name, .other = s_properties[at], .cap = REDDO2D_CHAIN_BYTES)
                ? at
                : found;
    }
    return found;
}

// Whether the number `name` of the object `node` is absent or `value`. The answer goes into `held`, and the answer is
// REDDO2D_READ, or REDDO2D_NUMBER
static unsigned int spine_number_held(SpineImport *import, unsigned int node, const char *name, double value,
                                      embed_bool *held)
{
    double read_value = value;
    const unsigned int answer = spine_number(import, node, name, &read_value);
    *held = *held && (read_value == value);
    return answer;
}

// The properties of a transform of version 4.3 that map to themselves, as bits in the order of s_properties, into
// `mapped`. The answer is REDDO2D_READ, a refusal of a read, or REDDO2D_UNKNOWN for a map to another property, an
// offset, a scale or a clamp
static unsigned int spine_properties_mapped(SpineImport *import, unsigned int node, unsigned int *mapped)
{
    const unsigned int properties = spine_member(import, node, "properties");
    embed_bool clamp = EMBED_FALSE;
    unsigned int answer = spine_truth(import, node, "clamp", &clamp);
    embed_bool held = !clamp;
    embed_bool local[2] = {EMBED_FALSE, EMBED_FALSE};
    answer = (answer == REDDO2D_READ) ? spine_truth(import, node, "localSource", &local[0]) : answer;
    answer = (answer == REDDO2D_READ) ? spine_truth(import, node, "localTarget", &local[1]) : answer;
    held = held && (local[0] == local[1]);
    *mapped = 0u;
    unsigned int key = properties + 1u;
    for (unsigned int at = 0u; (answer == REDDO2D_READ) && (at < spine_count(import, properties)); at += 1u)
    {
        char from_property[REDDO2D_CHAIN_BYTES];
        answer = spine_text(import, key, NULL, SPINE_NAME, from_property, REDDO2D_CHAIN_BYTES);
        answer = (answer == REDDO2D_READ) ? spine_number_held(import, key + 1u, "offset", 0.0, &held) : answer;
        const unsigned int to_array = spine_member(import, key + 1u, "to");
        unsigned int target = to_array + 1u;
        for (unsigned int target_at = 0u; (answer == REDDO2D_READ) && (target_at < spine_count(import, to_array));
             target_at += 1u)
        {
            char name[REDDO2D_CHAIN_BYTES];
            answer = spine_text(import, target, NULL, SPINE_NAME, name, REDDO2D_CHAIN_BYTES);
            held = held && EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = name, .other = from_property,
                                      .cap = REDDO2D_CHAIN_BYTES);
            answer = (answer == REDDO2D_READ) ? spine_number_held(import, target + 1u, "offset", 0.0, &held) : answer;
            answer = (answer == REDDO2D_READ) ? spine_number_held(import, target + 1u, "scale", 1.0, &held) : answer;
            const unsigned int property = spine_property_found(name);
            *mapped |= (property < SPINE_PROPERTIES) ? (1u << property) : 0u;
            target = import->tokens[target + 1u].next;
        }
        key = import->tokens[key + 1u].next;
    }
    return ((answer == REDDO2D_READ) && !held) ? REDDO2D_UNKNOWN : answer;
}

// The mixes of the transform `record`, and the mixes that act into its `mapped`. A property of version 4.3 that its map
// leaves out has a mix of 0. Where the map has y and not x, there is no mix of x to take. A mix of y that is not
// there is then 1. The answer is REDDO2D_READ, or a refusal
static unsigned int spine_transform_mixes_put(SpineImport *import, SpineRecord *record)
{
    const unsigned int node = record->node;
    record->mapped = (1u << SPINE_PROPERTIES) - 1u;
    if (import->version < SPINE_VERSION(4u, 0u))
    {
        return spine_rows_put(import, node, s_transform_mixes_3, SPINE_ROWS(s_transform_mixes_3));
    }
    unsigned int answer = (import->version >= SPINE_VERSION(4u, 3u))
                              ? spine_properties_mapped(import, node, &record->mapped)
                              : REDDO2D_READ;
    const unsigned int mapped = record->mapped;
    for (unsigned int at = 0u; (answer == REDDO2D_READ) && (at < SPINE_PROPERTIES); at += 1u)
    {
        // The format takes the mix of x for a mix of y that is not there. Thus a mix of y alone always goes out
        const embed_bool acts = ((mapped >> at) & 1u) != 0u;
        const embed_bool alone = acts && (at == SPINE_PROPERTY_Y) && (((mapped >> (at - 1u)) & 1u) == 0u);
        const SpineRow unmapped_row = {"", s_transform_mixes[at].word, SPINE_ROW_NUMBER, SPINE_ROW_ALWAYS, 0.0};
        SpineRow row = acts ? s_transform_mixes[at] : unmapped_row;
        row.marks |= alone ? SPINE_ROW_ALWAYS : 0u;
        answer = spine_rows_put(import, node, &row, 1u);
    }
    return answer;
}

// The mixes of a path, as above
static unsigned int spine_path_mixes_put(SpineImport *import, unsigned int node)
{
    if (import->version < SPINE_VERSION(4u, 0u))
    {
        return spine_rows_put(import, node, s_path_mixes_3, SPINE_ROWS(s_path_mixes_3));
    }
    const SpineRow mix_y = {"mixY", "mixY", SPINE_ROW_NUMBER,
                            (import->version < SPINE_VERSION(4u, 3u)) ? SPINE_ROW_ALWAYS : 0u, 1.0};
    const unsigned int answer = spine_rows_put(import, node, s_path_mixes, SPINE_ROWS(s_path_mixes));
    return (answer == REDDO2D_READ) ? spine_rows_put(import, node, &mix_y, 1u) : answer;
}

// The keys of a physics constraint. The answer is REDDO2D_READ, or a refusal
static unsigned int spine_physics_keys_put(SpineImport *import, unsigned int node)
{
    const embed_bool late = import->version >= SPINE_VERSION(4u, 3u);
    const SpineRow defaults[] = {{"inertia", "inertia", SPINE_ROW_NUMBER, SPINE_ROW_ALWAYS, late ? 0.5 : 1.0},
                                 {"damping", "damping", SPINE_ROW_NUMBER, SPINE_ROW_ALWAYS, late ? 0.85 : 1.0}};
    const unsigned int answer = spine_rows_put(import, node, s_physics_rows, SPINE_ROWS(s_physics_rows));
    return (answer == REDDO2D_READ) ? spine_rows_put(import, node, defaults, SPINE_ROWS(defaults)) : answer;
}

// The constraint `record`, with its place `order` in the order of the pose. The answer is REDDO2D_READ, or a refusal.
// A scale of y of an ik or a physics constraint of version 4.3 is REDDO2D_UNKNOWN
static unsigned int spine_constraint_written(SpineImport *import, SpineRecord *record, double order)
{
    const unsigned int node = record->node;
    const unsigned int kind = record->kind;
    import->node = node;
    const unsigned int scale_y = spine_member(import, node, "scaleY");
    if ((kind != REDDO2D_CONSTRAINT_TRANSFORM) && (scale_y != 0u))
    {
        import->node = scale_y;
        return REDDO2D_UNKNOWN;
    }
    static const char *const s_words[REDDO2D_CONSTRAINT_PHYSICS + 1u] = {"ik", "transform", "path", "physics"};
    mmgr_line_put(import->out, s_words[kind]);
    spine_word_put(import->out, record->name);
    mmgr_line_put(import->out, " order");
    spine_number_put(import->out, order);
    unsigned int answer = REDDO2D_READ;
    switch (kind)
    {
    case REDDO2D_CONSTRAINT_IK:
        answer = spine_rows_put(import, node, s_ik_rows, SPINE_ROWS(s_ik_rows));
        break;
    case REDDO2D_CONSTRAINT_TRANSFORM:
        answer = spine_rows_put(import, node, s_transform_rows, SPINE_ROWS(s_transform_rows));
        answer = (answer == REDDO2D_READ) ? spine_transform_mixes_put(import, record) : answer;
        break;
    case REDDO2D_CONSTRAINT_PATH:
        answer = spine_rows_put(import, node, s_path_rows, SPINE_ROWS(s_path_rows));
        answer = (answer == REDDO2D_READ) ? spine_path_mixes_put(import, node) : answer;
        break;
    default:
        answer = spine_physics_keys_put(import, node);
        break;
    }
    mmgr_line_ch(import->out, '\n');
    return answer;
}

// Each constraint, in the order of the file. Up to version 4.2 each gives its place in the order of the pose, and from
// version 4.3 its place in the list is that place. The answer is REDDO2D_READ, or a refusal
static unsigned int spine_constraints_written(SpineImport *import)
{
    SpineRecord *const records = import->records[SPINE_CONSTRAINTS];
    unsigned int answer = REDDO2D_READ;
    for (unsigned int at = 0u; (answer == REDDO2D_READ) && (at < import->counts[SPINE_CONSTRAINTS]); at += 1u)
    {
        SpineRecord *const record = &records[import->orders[SPINE_CONSTRAINTS][at]];
        const embed_bool listed = import->version >= SPINE_VERSION(4u, 3u);
        // a place below REDDO2D_CONSTRAINTS is a whole number that a double holds exactly
        double order = listed ? (double)at : 0.0;
        answer = listed ? REDDO2D_READ : spine_number(import, record->node, "order", &order);
        answer = (answer == REDDO2D_READ) ? spine_constraint_written(import, record, order) : answer;
    }
    return answer;
}

// Each event, with its keys. The answer is REDDO2D_READ, or a refusal of a read
static unsigned int spine_events_written(SpineImport *import)
{
    const unsigned int events = spine_member(import, 0u, "events");
    unsigned int key = events + 1u;
    unsigned int answer = REDDO2D_READ;
    for (unsigned int at = 0u; (answer == REDDO2D_READ) && (at < spine_count(import, events)); at += 1u)
    {
        char name[REDDO2D_CHAIN_BYTES];
        answer = spine_text(import, key, NULL, SPINE_NAME, name, REDDO2D_CHAIN_BYTES);
        mmgr_line_put(import->out, "event");
        spine_word_put(import->out, name);
        answer = (answer == REDDO2D_READ) ? spine_rows_put(import, key + 1u, s_event_rows, SPINE_ROWS(s_event_rows))
                                          : answer;
        mmgr_line_ch(import->out, '\n');
        key = import->tokens[key + 1u].next;
    }
    return answer;
}

unsigned int spine_records_written(SpineImport *import, const char *name)
{
    unsigned int answer = spine_head_written(import, name);
    answer = (answer == REDDO2D_READ)
                 ? spine_chains_written(import, SPINE_BONES, "bone", s_bone_rows, SPINE_ROWS(s_bone_rows))
                 : answer;
    answer = (answer == REDDO2D_READ)
                 ? spine_chains_written(import, SPINE_SLOTS, "slot", s_slot_rows, SPINE_ROWS(s_slot_rows))
                 : answer;
    answer = (answer == REDDO2D_READ) ? spine_constraints_written(import) : answer;
    return (answer == REDDO2D_READ) ? spine_events_written(import) : answer;
}

// the members of each record that no row has, as a read of its own takes them
static const char *const s_head_more[] = {"spine", "hash", "x", "y", "width", "height"};
static const char *const s_bone_more[] = {"name", "parent"};
static const char *const s_slot_more[] = {"name", "bone"};
static const char *const s_ik_more[] = {"name", "type", "order", "scaleY"};
static const char *const s_transform_more[] = {
    "name",     "type",     "order",     "properties", "clamp", "localTarget", "rotateMix", "translateMix",
    "scaleMix", "shearMix", "mixRotate", "mixX",       "mixY",  "mixScaleX",   "mixScaleY", "mixShearY"};
static const char *const s_path_more[] = {"name",         "type",      "order", "rotateMix",
                                          "translateMix", "mixRotate", "mixX",  "mixY"};
static const char *const s_physics_more[] = {"name", "type", "order", "scaleY", "inertia", "damping"};

void spine_records_members(SpineImport *import)
{
    static const SpineMembers s_head = {s_head_rows, SPINE_ROWS(s_head_rows), s_head_more, SPINE_ROWS(s_head_more)};
    static const SpineMembers s_records[SPINE_CONSTRAINTS] = {
        {s_bone_rows, SPINE_ROWS(s_bone_rows), s_bone_more, SPINE_ROWS(s_bone_more)},
        {s_slot_rows, SPINE_ROWS(s_slot_rows), s_slot_more, SPINE_ROWS(s_slot_more)}};
    static const SpineMembers s_constraints[REDDO2D_CONSTRAINT_PHYSICS + 1u] = {
        {s_ik_rows, SPINE_ROWS(s_ik_rows), s_ik_more, SPINE_ROWS(s_ik_more)},
        {s_transform_rows, SPINE_ROWS(s_transform_rows), s_transform_more, SPINE_ROWS(s_transform_more)},
        {s_path_rows, SPINE_ROWS(s_path_rows), s_path_more, SPINE_ROWS(s_path_more)},
        {s_physics_rows, SPINE_ROWS(s_physics_rows), s_physics_more, SPINE_ROWS(s_physics_more)}};
    static const SpineMembers s_event = {s_event_rows, SPINE_ROWS(s_event_rows), NULL, 0u};
    const unsigned int head = spine_member(import, 0u, "skeleton");
    if (head != 0u)
    {
        spine_members_walked(import, SPINE_MEMBERS_HEAD, head, &s_head);
    }
    for (unsigned int table = 0u; table < SPINE_TABLES; table += 1u)
    {
        for (unsigned int at = 0u; at < import->counts[table]; at += 1u)
        {
            const SpineRecord *const record = &import->records[table][at];
            const embed_bool constraint = table == SPINE_CONSTRAINTS;
            spine_members_walked(import,
                                 constraint ? (SPINE_MEMBERS_CONSTRAINT + record->kind) : (SPINE_MEMBERS_BONE + table),
                                 record->node, constraint ? &s_constraints[record->kind] : &s_records[table]);
        }
    }
    const unsigned int events = spine_member(import, 0u, "events");
    unsigned int key = events + 1u;
    for (unsigned int at = 0u; at < spine_count(import, events); at += 1u)
    {
        spine_members_walked(import, SPINE_MEMBERS_EVENT, key + 1u, &s_event);
        key = import->tokens[key + 1u].next;
    }
}
