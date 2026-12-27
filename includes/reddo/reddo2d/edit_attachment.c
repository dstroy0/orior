// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// edit_attachment.c: `New Bounding Box`, `New Clipping`, `New Path` and `New Point` of Spine. A `slot` takes a new
// attachment in the skin `default` and shows it. A bone takes a new `slot` first, the last in the draw order. The new
// attachment has no vertices, and thus no body.
//
// `New Linked Mesh` gives the `slot` of a mesh a linked mesh of it, in the skin of the mesh and after its block. The
// linked mesh has the image of the mesh, and it takes the deform keys of the mesh.
//
// The change is one run of the text, as that of Duplicate is (edit_duplicate.c). It has two parts: the statement of the
// `slot`, and the statement of the attachment. A file with no skin `default` takes one before its other skins
#include "edit_internal.h"

#include "cellularum_laboro/cellularum_laboro.h"

// The type of each new attachment. It is also the stem of the names of the attachment and of its new `slot`, EMBED_NULL
// for a type that New does not make
static const char *new_stem(unsigned int type)
{
    static const char *const s_stems[REDDO2D_ATTACHMENT_PLACEHOLDER] = {EMBED_NULL, "boundingbox", "point", "clipping",
                                                                        EMBED_NULL, EMBED_NULL,    "path"};
    return (type < REDDO2D_ATTACHMENT_PLACEHOLDER) ? s_stems[type] : EMBED_NULL;
}

void edit_part_found(const Reddo2dEditCfg *args, EditPart *part, int takes)
{
    unsigned int at = 0u;
    unsigned int number = 1u;
    while ((at < args->length) && (number != part->line))
    {
        const StatementLine line = statement_line(args->text, args->length, at);
        at = edit_text_next(args, &line);
        number += 1u;
    }
    part->at = at;
    part->end = at;
    part->number = number;
    if (takes && (at < args->length))
    {
        const StatementLine line = statement_line(args->text, args->length, at);
        part->end = edit_text_next(args, &line);
    }
}

void edit_part_led(const Reddo2dEditCfg *args, const EditPart *const parts[2], unsigned int part)
{
    const EditPart *const one = parts[part];
    const unsigned int from = (part != 0u) ? parts[0]->end : one->at;
    // a statement after an open last line begins a line of its own, and the first part there ends that line
    const int open = (args->length != 0u) && (args->text[args->length - 1u] != '\n') && (one->at == args->length) &&
                     ((part == 0u) || (parts[0]->end != args->length));
    (void)mmgr_line_put_n(args->out, args->text + from, (embed_word)one->at - from);
    (void)mmgr_line_put_n(args->out, "\n", open ? 1u : 0u);
}

void edit_parts_ended(const Reddo2dEditCfg *args, const EditPart *const parts[2])
{
    const EditPart *const last = parts[1];
    // a part at the end of the text has no line there
    args->places_out[0] = (parts[0]->at < args->length) ? parts[0]->number : 0u;
    args->places_out[1] = (last->end < args->length) ? (last->number + ((last->end != last->at) ? 1u : 0u)) : 0u;
}

unsigned int edit_slot_line(const Reddo2dSkeleton *skeleton)
{
    unsigned int last = 0u;
    for (unsigned int at = 0u; at < skeleton->count.bones; at += 1u)
    {
        last = (skeleton->bones[at].line > last) ? skeleton->bones[at].line : last;
    }
    for (unsigned int at = 0u; at < skeleton->count.slots; at += 1u)
    {
        last = (skeleton->slots[at].line > last) ? skeleton->slots[at].line : last;
    }
    return last + 1u;
}

unsigned int edit_default_line(const Reddo2dSkeleton *skeleton, int *held)
{
    const unsigned int plain = EMBED_CALL(reddo2d_skeleton.found, Reddo2dSkeletonCfg, .skeleton_read = skeleton,
                                          .name = "default", .scopes = REDDO2D_SCOPE_BIT(REDDO2D_SCOPE_SKIN));
    *held = (plain != REDDO2D_NONE) && (REDDO2D_SKELETON_KIND(plain) == REDDO2D_SKELETON_SKIN);
    if (*held)
    {
        return skeleton->skins[REDDO2D_SKELETON_INDEX(plain)].line + 1u;
    }
    unsigned int first = (skeleton->count.skins != 0u) ? skeleton->skins[0].line : edit_skin_line(skeleton);
    for (unsigned int at = 1u; at < skeleton->count.skins; at += 1u)
    {
        first = (skeleton->skins[at].line < first) ? skeleton->skins[at].line : first;
    }
    return first;
}

int edit_slot_shown_put(const Reddo2dEditCfg *args, const EditPart *part, const char *name)
{
    VerbaLinea *const out = args->out;
    const StatementLine line = statement_line(args->text, args->length, part->at);
    const char *const front = args->text + part->at;
    (void)mmgr_line_put_n(out, front, (embed_word)(line.text - front));
    // a name with a blank stands in quotes
    char quoted[REDDO2D_CHAIN_BYTES + 3u];
    VerbaLinea value = mmgr_line_over(quoted, EMBED_SIZEOF(quoted));
    statement_name_put(&value, name);
    (void)mmgr_line_finish(&value);
    const int put = EMBED_CALL(reddo2d_edit.keyed, Reddo2dEditCfg, .text = line.text, .length = line.length,
                               .key_word = "attachment", .value_word = quoted, .out = out);
    mmgr_line_ch(out, '\n');
    return put;
}

// The statement of the `slot` onto `out`. The `slot` of `args` shows the attachment `name`, or a new `slot` named
// `chain` does. 1, or 0 where the statement does not go
static int box_slot_put(const Reddo2dEditCfg *args, const EditPart *part, const char *chain, const char *name)
{
    if (args->slot != REDDO2D_NONE)
    {
        return edit_slot_shown_put(args, part, name);
    }
    mmgr_line_put(args->out, "slot ");
    statement_name_put(args->out, chain);
    mmgr_line_put(args->out, " attachment ");
    statement_name_put(args->out, name);
    mmgr_line_ch(args->out, '\n');
    return 1;
}

// The mesh that a new linked mesh of `args` takes its vertices from, EMBED_NULL for another type of attachment. The
// linked mesh of a linked mesh takes the parent of that one
static const Reddo2dAttachment *new_source(const Reddo2dEditCfg *args)
{
    const Reddo2dSkeleton *const skeleton = args->skeleton_read;
    if ((args->options != REDDO2D_ATTACHMENT_LINKEDMESH) || (args->attachment >= skeleton->count.attachments))
    {
        return EMBED_NULL;
    }
    const Reddo2dAttachment *const own = &skeleton->attachments[args->attachment];
    const Reddo2dAttachment *const source =
        (own->type == REDDO2D_ATTACHMENT_LINKEDMESH) ? &skeleton->attachments[own->parent] : own;
    return ((source->type == REDDO2D_ATTACHMENT_MESH) && (source->skin < skeleton->count.skins) &&
            (source->slot == args->slot))
               ? source
               : EMBED_NULL;
}

// The keys of a new linked mesh of `source` onto `out`. Those are its parent and the skin of the parent, then the image
// of the parent with its size
static void new_link_put(const Reddo2dEditCfg *args, const Reddo2dAttachment *source)
{
    VerbaLinea *const out = args->out;
    const char *const skin = args->skeleton_read->skins[source->skin].name;
    mmgr_line_put(out, "linkedmesh parent ");
    statement_name_put(out, source->name);
    if (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = skin, .other = "default", .cap = REDDO2D_CHAIN_BYTES) ==
        EMBED_FALSE)
    {
        mmgr_line_put(out, " skin ");
        statement_name_put(out, skin);
    }
    mmgr_line_put(out, " path ");
    statement_name_put(out, source->path);
    static const char *const s_sides[2] = {" width", " height"};
    const double sides[2] = {source->value[REDDO2D_ATTACHMENT_WIDTH], source->value[REDDO2D_ATTACHMENT_HEIGHT]};
    for (unsigned int side = 0u; side < 2u; side += 1u)
    {
        if (sides[side] != 0.0)
        {
            mmgr_line_put(out, s_sides[side]);
            // a side of an image is far inside the range of a float
            edit_number_put(out, (float)sides[side], EDIT_PLACE);
        }
    }
}

// the line after the block of `source`, where its new linked mesh goes
static unsigned int new_link_line(const Reddo2dEditCfg *args, const Reddo2dAttachment *source)
{
    EditPart block = {.line = source->line};
    unsigned int lines = 0u;
    edit_part_found(args, &block, 0);
    (void)edit_attachment_end(args, block.at, &lines);
    return source->line + lines;
}

// The statement of the new attachment `chain` onto `out`, in a new skin `default` where `held` is 0
static void box_attachment_put(const Reddo2dEditCfg *args, const char *chain, int held)
{
    VerbaLinea *const out = args->out;
    mmgr_line_put(out, held ? "" : "skin default\n");
    mmgr_line_put(out, "attachment ");
    statement_name_put(out, chain);
    mmgr_line_ch(out, ' ');
    const Reddo2dAttachment *const source = new_source(args);
    if (source != EMBED_NULL)
    {
        new_link_put(args, source);
    }
    else
    {
        mmgr_line_put(out, new_stem(args->options));
    }
    mmgr_line_ch(out, '\n');
    mmgr_line_put(out, held ? "" : "end\n");
}

// The chain of the `slot` into `chain`, and the name of the attachment in it into `name`. The chain of the attachment
// goes into `whole`. 1, or 0 where a name is too long or no name is free
static int box_named(const Reddo2dEditCfg *args, char *chain, char *name, char *whole)
{
    const Reddo2dSkeleton *const skeleton = args->skeleton_read;
    const Reddo2dAttachment *const source = new_source(args);
    const char *const own = (source != EMBED_NULL) ? source->name : new_stem(args->options);
    const int renewed = args->slot == REDDO2D_NONE;
    if (own == EMBED_NULL)
    {
        return 0;
    }
    if (renewed ? (args->bone >= skeleton->count.bones) : (args->slot >= skeleton->count.slots))
    {
        return 0;
    }
    char stem[REDDO2D_CHAIN_BYTES];
    VerbaLinea line = mmgr_line_over(stem, EMBED_SIZEOF(stem));
    mmgr_line_put(&line, renewed ? skeleton->bones[args->bone].name : skeleton->slots[args->slot].name);
    mmgr_line_put(&line, renewed ? "." : "");
    mmgr_line_put(&line, renewed ? own : "");
    if (mmgr_line_ok(&line) == EMBED_FALSE)
    {
        return 0;
    }
    int named = renewed ? edit_name_free(skeleton, stem, 1u, chain) : 1;
    if (!renewed)
    {
        EMBED_CALL(cellul.copy, CatenaFinitaCfg, .dst = chain, .src = stem, .cap = REDDO2D_CHAIN_BYTES);
    }
    named = named && edit_attachment_free(skeleton, args->slot, own, name);
    VerbaLinea joined = mmgr_line_over(whole, REDDO2D_CHAIN_BYTES);
    mmgr_line_put(&joined, chain);
    mmgr_line_put(&joined, ".");
    mmgr_line_put(&joined, name);
    // a chain that names a thing of the file finds that thing, and not the attachment
    return named && (mmgr_line_ok(&joined) != EMBED_FALSE) &&
           (EMBED_CALL(reddo2d_skeleton.found, Reddo2dSkeletonCfg, .skeleton_read = skeleton, .name = whole,
                       .scopes = REDDO2D_SCOPE_BIT(REDDO2D_SCOPE_CHAIN)) == REDDO2D_NONE);
}

int reddo2d_edit_bone_slot_made(const Reddo2dEditCfg *args)
{
    const Reddo2dSkeleton *const skeleton = args->skeleton_read;
    if ((args->bone >= skeleton->count.bones) || (skeleton->count.slots >= REDDO2D_SLOTS))
    {
        return 0;
    }
    char stem[REDDO2D_CHAIN_BYTES];
    char chain[REDDO2D_CHAIN_BYTES];
    VerbaLinea line = mmgr_line_over(stem, EMBED_SIZEOF(stem));
    mmgr_line_put(&line, skeleton->bones[args->bone].name);
    mmgr_line_put(&line, ".");
    mmgr_line_put(&line, args->value_word);
    if ((mmgr_line_ok(&line) == EMBED_FALSE) || !edit_name_free(skeleton, stem, 1u, chain))
    {
        return 0;
    }
    EditPart slot = {.line = edit_slot_line(skeleton)};
    edit_part_found(args, &slot, 0);
    const EditPart *const parts[2] = {&slot, &slot};
    edit_part_led(args, parts, 0u);
    mmgr_line_put(args->out, "slot ");
    statement_name_put(args->out, chain);
    mmgr_line_ch(args->out, '\n');
    edit_parts_ended(args, parts);
    *args->lines_out = slot.number;
    return mmgr_line_ok(args->out) != EMBED_FALSE;
}

int reddo2d_edit_attachment_made(const Reddo2dEditCfg *args)
{
    const Reddo2dSkeleton *const skeleton = args->skeleton_read;
    char chain[REDDO2D_CHAIN_BYTES];
    char name[REDDO2D_CHAIN_BYTES];
    char whole[REDDO2D_CHAIN_BYTES];
    if (!box_named(args, chain, name, whole))
    {
        return 0;
    }
    const int renewed = args->slot == REDDO2D_NONE;
    int held = 0;
    EditPart slot = {.line = renewed ? edit_slot_line(skeleton) : skeleton->slots[args->slot].line};
    const Reddo2dAttachment *const source = new_source(args);
    EditPart skin = {.line = edit_default_line(skeleton, &held)};
    if (source != EMBED_NULL)
    {
        held = 1;
        skin.line = new_link_line(args, source);
    }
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
            put = box_slot_put(args, &slot, chain, name) && put;
        }
        else
        {
            box_attachment_put(args, whole, held);
        }
    }
    edit_parts_ended(args, parts);
    *args->lines_out = skin.number + ((renewed && !skin_first) ? 1u : 0u) + (held ? 0u : 1u);
    return put && (mmgr_line_ok(args->out) != EMBED_FALSE);
}
