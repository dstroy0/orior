// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// psd_import_merge.c: the import of a PSD file into a skeleton that is there, as in Spine. The skeleton gets each bone,
// `slot`, skin and attachment that it does not have. A bone and a `slot` that it has stay where they are, and so do its
// animations. An attachment that it has stays, or the new one takes its place.
//
// The change is a list of parts by their lines, sorted once. One run of the text goes from the first part to the last
// one, and thus one write of the caller puts all of it
#include "psd_import_internal.h"

#include "cellularum_laboro/cellularum_laboro.h"
#include "edit_internal.h"
#include "memoria_operor/memoria_operor.h"
#include "skeleton_line.h"
#include "statement.h"

// The kinds of a part, in the order that parts of one line go. They are the folder of the images, the PSD file, a bone,
// a `slot`, an attachment, and a skin with its attachments
#define PSD_PART_IMAGES 0u
#define PSD_PART_SOURCE 1u
#define PSD_PART_BONE 2u
#define PSD_PART_SLOT 3u
#define PSD_PART_ATTACHMENT 4u
#define PSD_PART_SKIN 5u
#define PSD_PARTS 6u

// a part of the change: the line that it goes before, the lines that go out there, its kind, and its bone or its image
typedef struct
{
    unsigned int line;
    unsigned int out;
    unsigned int kind;
    unsigned int at;
} PsdPart;

static int psd_part_order(const void *left, const void *right)
{
    // each pointer is a row of the table that the sort has
    const PsdPart *const one = (const PsdPart *)left;
    const PsdPart *const other = (const PsdPart *)right;
    const unsigned int ones[3] = {one->line, one->kind, one->at};
    const unsigned int others[3] = {other->line, other->kind, other->at};
    int order = 0;
    for (unsigned int key = 0u; (order == 0) && (key < 3u); key += 1u)
    {
        order = (ones[key] < others[key]) ? -1 : ((ones[key] > others[key]) ? 1 : 0);
    }
    return order;
}

// The skin of the skeleton with the name of the skin of the image `at`, REDDO2D_NONE where it has none
static unsigned int psd_skin_found(const PsdImport *import, unsigned int at)
{
    const char *const own = import->set.images[at].skin;
    const char *const name = (own[0] != '\0') ? own : "default";
    unsigned int found = REDDO2D_NONE;
    for (unsigned int skin = 0u; (found == REDDO2D_NONE) && (skin < import->into->count.skins); skin += 1u)
    {
        found = EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = import->into->skins[skin].name, .other = name,
                           .cap = REDDO2D_CHAIN_BYTES)
                    ? skin
                    : REDDO2D_NONE;
    }
    return found;
}

// 1 where the attachment `at` of the skeleton is a mesh that something needs. A linked mesh has it as its parent, or a
// key of an animation moves its vertices
static int psd_mesh_needed(const Reddo2dSkeleton *skeleton, unsigned int at)
{
    const Reddo2dAttachment *const own = &skeleton->attachments[at];
    if ((own->type != REDDO2D_ATTACHMENT_MESH) && (own->type != REDDO2D_ATTACHMENT_LINKEDMESH))
    {
        return 0;
    }
    int needed = 0;
    for (unsigned int one = 0u; !needed && (one < skeleton->count.attachments); one += 1u)
    {
        needed = (skeleton->attachments[one].type == REDDO2D_ATTACHMENT_LINKEDMESH) &&
                 (skeleton->attachments[one].parent == at);
    }
    for (unsigned int key = 0u; !needed && (key < skeleton->count.keys); key += 1u)
    {
        needed = edit_key_deforms(&skeleton->keys[key], own);
    }
    return needed;
}

// The part of the image `at` in the skin `skin` of the skeleton, whose `slot` has the place `slot`, into `part`. 1, or
// 0 where the attachment that is there stays
static int psd_attachment_part(const PsdImport *import, unsigned int at, unsigned int skin, unsigned int slot,
                               PsdPart *part)
{
    const Reddo2dSkeleton *const into = import->into;
    const unsigned int old = (slot != REDDO2D_NONE)
                                 ? EMBED_CALL(reddo2d_skeleton.attachment, Reddo2dSkeletonCfg, .skeleton_read = into,
                                              .name = import->set.images[at].placeholder, .skin = skin, .slot = slot)
                                 : REDDO2D_NONE;
    *part = (PsdPart){.line = into->skins[skin].end_line, .kind = PSD_PART_ATTACHMENT, .at = at};
    if (old == REDDO2D_NONE)
    {
        return 1;
    }
    const Reddo2dAttachment *const own = &into->attachments[old];
    part->line = own->line;
    part->out = (own->end_line > own->line) ? ((own->end_line - own->line) + 1u) : 1u;
    return (import->args->settings_read->replace != 0u) && !psd_mesh_needed(into, old);
}

// The part of the statement of the PSD file into `part`. 1, or 0 where the call names no file, and where the skeleton
// has the statement with the settings of the import
static int psd_source_part(const PsdImport *import, PsdPart *part)
{
    const Reddo2dSkeleton *const into = import->into;
    const char *const source = import->args->source;
    unsigned int found = REDDO2D_NONE;
    for (unsigned int at = 0u; (source != EMBED_NULL) && (found == REDDO2D_NONE) && (at < into->count.psds); at += 1u)
    {
        found = EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = into->psds[at].path, .other = source,
                           .cap = REDDO2D_CHAIN_BYTES)
                    ? at
                    : REDDO2D_NONE;
    }
    *part = (PsdPart){.line = into->bones[0].line, .kind = PSD_PART_SOURCE};
    if (found == REDDO2D_NONE)
    {
        return source != EMBED_NULL;
    }
    Reddo2dPsdSettings old;
    const Reddo2dPsdSettings *const now = import->args->settings_read;
    EMBED_CALL(reddo2d_psd_import.kept, Reddo2dPsdImportCfg, .file_read = &into->psds[found], .settings = &old);
    part->line = into->psds[found].line;
    part->out = 1u;
    // each scale is the float that its text gives, and thus the same settings are equal
    return (old.scale < now->scale) || (old.scale > now->scale) || (old.pad != now->pad) || (old.trim != now->trim) ||
           (old.hidden != now->hidden) || (old.clears != now->clears) || (old.replace != now->replace);
}

// 1 where the skeleton has room for the records of the `count` parts `parts`, or 0
static int psd_parts_fit(const PsdImport *import, const PsdPart *parts, unsigned int count)
{
    const Reddo2dSkeletonCounts *const has = &import->into->count;
    unsigned int news[PSD_PARTS] = {0u};
    for (unsigned int part = 0u; part < count; part += 1u)
    {
        news[parts[part].kind] += (parts[part].out == 0u) ? 1u : 0u;
    }
    // each image of a new skin is a new attachment
    for (unsigned int at = 0u; at < import->set.images_count; at += 1u)
    {
        const int skinned = psd_shown(import, at) && (psd_skin_found(import, at) == REDDO2D_NONE);
        news[PSD_PART_ATTACHMENT] += skinned ? 1u : 0u;
    }
    return ((has->psds + news[PSD_PART_SOURCE]) <= REDDO2D_PSDS) &&
           ((has->bones + news[PSD_PART_BONE]) <= REDDO2D_BONES) &&
           ((has->slots + news[PSD_PART_SLOT]) <= REDDO2D_SLOTS) &&
           ((has->skins + news[PSD_PART_SKIN]) <= REDDO2D_SKINS) &&
           ((has->attachments + news[PSD_PART_ATTACHMENT]) <= REDDO2D_ATTACHMENTS);
}

// The parts of the change into `parts`, which has room for each of them. The answer is their count
static unsigned int psd_parts_made(const PsdImport *import, PsdPart *parts)
{
    const Reddo2dSkeleton *const into = import->into;
    unsigned int count = 0u;
    unsigned int bones = 0u;
    for (unsigned int bone = 0u; bone < into->count.bones; bone += 1u)
    {
        bones = (into->bones[bone].line > bones) ? into->bones[bone].line : bones;
    }
    if (into->images[0] == '\0')
    {
        parts[count] = (PsdPart){.line = into->bones[0].line, .kind = PSD_PART_IMAGES};
        count += 1u;
    }
    count += psd_source_part(import, &parts[count]) ? 1u : 0u;
    for (unsigned int bone = 0u; bone < import->set.bones_count; bone += 1u)
    {
        if (import->bones_into[bone] == REDDO2D_NONE)
        {
            parts[count] = (PsdPart){.line = bones + 1u, .kind = PSD_PART_BONE, .at = bone};
            count += 1u;
        }
    }
    unsigned int skins = 0u;
    for (unsigned int skin = 0u; skin < into->count.skins; skin += 1u)
    {
        skins = (into->skins[skin].end_line > skins) ? into->skins[skin].end_line : skins;
    }
    for (unsigned int at = 0u; at < import->set.images_count; at += 1u)
    {
        if (!psd_shown(import, at))
        {
            continue;
        }
        char chain[REDDO2D_CHAIN_BYTES];
        const unsigned int slot = psd_slot_put(import, at, chain);
        const unsigned int skin = psd_skin_found(import, at);
        if ((slot == REDDO2D_NONE) && (psd_first(import, at, EMBED_OFFSETOF(Reddo2dPsdImage, slot)) == at))
        {
            parts[count] = (PsdPart){.line = edit_slot_line(into), .kind = PSD_PART_SLOT, .at = at};
            count += 1u;
        }
        if (skin != REDDO2D_NONE)
        {
            count += psd_attachment_part(import, at, skin, slot, &parts[count]) ? 1u : 0u;
        }
        else if (psd_first(import, at, EMBED_OFFSETOF(Reddo2dPsdImage, skin)) == at)
        {
            // a new skin goes after the last one, and it has each of its images
            parts[count] =
                (PsdPart){.line = (skins != 0u) ? (skins + 1u) : edit_skin_line(into), .kind = PSD_PART_SKIN, .at = at};
            count += 1u;
        }
    }
    for (unsigned int part = 0u; part < count; part += 1u)
    {
        // the end of the text is after each line of it
        parts[part].line = (parts[part].line != 0u) ? parts[part].line : REDDO2D_NONE;
    }
    return count;
}

// the lines of the part `part` onto `out`
static unsigned int psd_part_put(const PsdImport *import, const PsdPart *part, VerbaLinea *out)
{
    char chain[REDDO2D_CHAIN_BYTES];
    switch (part->kind)
    {
    case PSD_PART_IMAGES:
        mmgr_line_put(out, "images ");
        statement_name_put(out, import->args->images);
        mmgr_line_ch(out, '\n');
        return REDDO2D_READ;
    case PSD_PART_SOURCE:
        psd_source_put(import, out);
        return REDDO2D_READ;
    case PSD_PART_BONE:
        return psd_bone_put(import, part->at, out);
    case PSD_PART_SLOT:
        (void)psd_slot_put(import, part->at, chain);
        return psd_slot_statement_put(import, part->at, chain, out);
    case PSD_PART_ATTACHMENT:
        return psd_attachment_put(import, part->at, out);
    default:
        return psd_skin_put(import, import->set.images[part->at].skin, out);
    }
}

unsigned int psd_merge_put(const PsdImport *import, VerbaLinea *out)
{
    const Reddo2dPsdImportCfg *const args = import->args;
    // the folder of the images, the PSD file, each bone, and for each image its slot and its attachment or its skin
    const embed_word room = 2u + import->set.bones_count + (2u * (embed_word)import->set.images_count);
    PsdPart *const parts = g_platform_guard->temporary_buf_alloc(room * EMBED_SIZEOF(PsdPart), args->owner);
    if (parts == EMBED_NULL)
    {
        return REDDO2D_NO_CELL;
    }
    args->places_out[0] = 0u;
    args->places_out[1] = 0u;
    const unsigned int count = psd_parts_made(import, parts);
    if (!psd_parts_fit(import, parts, count))
    {
        g_platform_guard->buf_release(parts, args->owner);
        return REDDO2D_TABLE_FULL;
    }
    unsigned int answer =
        (statement_sorted(parts, count, EMBED_SIZEOF(PsdPart), psd_part_order, args->owner) != REDDO2D_NONE)
            ? REDDO2D_READ
            : REDDO2D_NO_CELL;
    const char *const end = args->text + args->length;
    const char *from = args->text;
    unsigned int line = 1u;
    // a last line with no line end gets one before the first part after it
    int open = (args->length != 0ULL) && (end[-1] != '\n');
    for (unsigned int part = 0u; (part < count) && (answer == REDDO2D_READ); part += 1u)
    {
        const char *const at = EMBED_CALL(reddo2d_skeleton_line.passed, Reddo2dSkeletonLineCfg, .text = from,
                                          .end = end, .lines = parts[part].line - line);
        const char *const start = (at != EMBED_NULL) ? at : end;
        // the lines between two parts go out again as they are
        const int between = part != 0u;
        // both places are in the text, and their distance fits a size
        mmgr_line_put_n(out, from, between ? (embed_word)(start - from) : 0u);
        const int breaks = open && (start == end);
        if (!between)
        {
            args->places_out[0] = ((at != EMBED_NULL) && !breaks) ? parts[part].line : 0u;
        }
        mmgr_line_put(out, breaks ? "\n" : "");
        open = open && !breaks;
        answer = psd_part_put(import, &parts[part], out);
        const char *const after = EMBED_CALL(reddo2d_skeleton_line.passed, Reddo2dSkeletonLineCfg, .text = start,
                                             .end = end, .lines = parts[part].out);
        from = (after != EMBED_NULL) ? after : end;
        line = parts[part].line + parts[part].out;
        args->places_out[1] = (from != end) ? line : 0u;
    }
    g_platform_guard->buf_release(parts, args->owner);
    return answer;
}
