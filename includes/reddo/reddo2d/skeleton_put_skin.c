// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// skeleton_put_skin.c: a run of lines inside of a skin put into the tables of its skeleton. The run has whole
// attachments, each from its statement to the end of its body. Or it is the statement of one attachment alone, whose
// body stays.
//
// The body of an attachment is runs of shapes, of numbers and of links. A body with the counts of the one that goes
// out takes its place. Another body goes after the last one, and no record has the place of the old one until the next
// whole read
#include "cellularum_laboro/cellularum_laboro.h"
#include "memoria_operor/memoria_operor.h"
#include "skeleton_internal.h"

// A run on its way into a skin. First come the skeleton, the attachments of the run, and the text of the run. Then come
// the first line of the run and the line after it. `gone` is the count of the attachments that go out, and `old` is the
// place of the first of them. `heads` is 1 for a run of one statement whose body stays
typedef struct
{
    Reddo2dSkeleton *skeleton;
    Reddo2dSkeleton *made;
    const char *text;
    unsigned int line;
    unsigned int end;
    unsigned int gone;
    unsigned int old;
    int heads;
} SkinPut;

unsigned int skeleton_put_skin_found(const Reddo2dSkeleton *skeleton, unsigned int line, unsigned int lines)
{
    unsigned int found = REDDO2D_NONE;
    for (unsigned int at = 0u; at < skeleton->count.skins; at += 1u)
    {
        const Reddo2dSkin *const skin = &skeleton->skins[at];
        found = ((skin->line < line) && ((line + lines) <= skin->end_line)) ? at : found;
    }
    return found;
}

// whether the attachment `one` goes out with the run
static int skin_goes(const SkinPut *put, const Reddo2dAttachment *one)
{
    return (one->line >= put->line) && (one->line < put->end);
}

// The attachments that go out with the run counted. 1, or 0 where the run cuts one, but for its statement alone
static int skin_gone_found(SkinPut *put)
{
    const Reddo2dSkeleton *const skeleton = put->skeleton;
    int fits = 1;
    for (unsigned int at = 0u; at < skeleton->count.attachments; at += 1u)
    {
        const Reddo2dAttachment *const one = &skeleton->attachments[at];
        const int goes = skin_goes(put, one);
        const int cut = goes ? (one->end_line >= put->end) : ((one->line < put->line) && (one->end_line >= put->line));
        put->old = (goes && (put->gone == 0u)) ? at : put->old;
        put->gone += goes ? 1u : 0u;
        put->heads = put->heads || (goes && cut);
        fits = fits && (!cut || (goes && ((put->end - put->line) == 1u)));
    }
    return fits;
}

// The statement of the run on the attachment that it goes out for, whose body stays, into the record of the run. The
// answer is REDDO2D_READ, or a refusal where the body needs a check again
static unsigned int skin_head_resolved(const SkinPut *put)
{
    const Reddo2dAttachment *const old = &put->skeleton->attachments[put->old];
    Reddo2dAttachment *const come = &put->made->attachments[0];
    if ((put->made->count.attachments != 1u) || (put->made->count.shapes != 0u) || (put->made->count.numbers != 0u) ||
        (come->type != old->type))
    {
        return REDDO2D_UNKNOWN;
    }
    Reddo2dAttachment whole = *old;
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = whole.name, .src = come->name, .bytes = EMBED_SIZEOF(whole.name));
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = whole.path, .src = come->path, .bytes = EMBED_SIZEOF(whole.path));
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = whole.text, .src = come->text, .bytes = EMBED_SIZEOF(whole.text));
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = whole.value, .src = come->value, .bytes = EMBED_SIZEOF(whole.value));
    whole.given = come->given;
    *come = whole;
    const unsigned int answer = skeleton_attachment_headed(put->made, come);
    const int kept = (come->value[REDDO2D_ATTACHMENT_HULL] == old->value[REDDO2D_ATTACHMENT_HULL]) &&
                     (come->value[REDDO2D_ATTACHMENT_CONSTANT_SPEED] == old->value[REDDO2D_ATTACHMENT_CONSTANT_SPEED]);
    return ((answer == REDDO2D_READ) && !kept) ? REDDO2D_UNKNOWN : answer;
}

// whether the attachments `one` and `other` have bodies with the same counts
static int skin_bodies_match(const Reddo2dAttachment *one, const Reddo2dAttachment *other)
{
    return (one->shapes == other->shapes) && (one->numbers == other->numbers) && (one->uvs == other->uvs) &&
           (one->triangles == other->triangles) && (one->edges == other->edges) && (one->links == other->links) &&
           (one->binds == other->binds) && (one->lengths == other->lengths) && (one->weighted == other->weighted);
}

// whether the attachments `one` and `other` are one for the keys: the type, the `slot`, the skin and the name
static int skin_named_same(const Reddo2dAttachment *one, const Reddo2dAttachment *other)
{
    return (one->type == other->type) && (one->slot == other->slot) && (one->skin == other->skin) &&
           (EMBED_CALL(memor.cmp, MemoriaCfg, .src = one->name, .other = other->name, .bytes = REDDO2D_CHAIN_BYTES) ==
            0);
}

// The text of a record of the run, its place and its length at `own`, put into the table of strings. A text that the
// old record has at `old` stays there, EMBED_NULL for no old record. 1, or 0 with no room
static int skin_string_put(const SkinPut *put, unsigned int *own, const unsigned int *old)
{
    const int same = (old != EMBED_NULL) && (own[0] != 0u) && (old[0] != 0u) && (own[1] == old[1]) &&
                     (EMBED_CALL(memor.cmp, MemoriaCfg, .src = put->text + own[0],
                                 .other = put->skeleton->strings + old[0], .bytes = own[1]) == 0);
    own[0] = same ? old[0] : own[0];
    return same || skeleton_string_put(put->skeleton, put->text, &own[0], own[1]);
}

// The numbers of one run of a body from the place `*first` of those that come in to the place `old` of those that go
// out. `*first` then is that place. A run with no numbers has no place
static void skin_numbers_put(const SkinPut *put, unsigned int *first, unsigned int old, unsigned int count)
{
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = &put->skeleton->numbers[old], .src = &put->made->numbers[*first],
               .bytes = count * EMBED_SIZEOF(float));
    *first = old;
}

// the same for a run of links
static void skin_links_put(const SkinPut *put, unsigned int *first, unsigned int old, unsigned int count)
{
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = &put->skeleton->links[old], .src = &put->made->links[*first],
               .bytes = count * EMBED_SIZEOF(unsigned int));
    *first = old;
}

// the body of the one attachment of the run put in the place of the body of `old`, which goes out
static void skin_body_replaced(const SkinPut *put, const Reddo2dAttachment *old)
{
    Reddo2dAttachment *const come = &put->made->attachments[0];
    skin_numbers_put(put, &come->first_number, old->first_number, come->numbers);
    skin_numbers_put(put, &come->first_uv, old->first_uv, come->uvs);
    skin_numbers_put(put, &come->first_triangle, old->first_triangle, come->triangles);
    skin_numbers_put(put, &come->first_edge, old->first_edge, come->edges);
    skin_numbers_put(put, &come->first_length, old->first_length, come->lengths);
    skin_numbers_put(put, &come->first_bind, old->first_bind, REDDO2D_BIND_NUMBERS * come->binds);
    skin_links_put(put, &come->first_link, old->first_link, come->links);
    skin_links_put(put, &come->first_bind_link, old->first_bind_link, come->binds);
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = &put->skeleton->shapes[old->first_shape], .src = put->made->shapes,
               .bytes = come->shapes * EMBED_SIZEOF(Reddo2dShape));
    come->first_shape = old->first_shape;
}

// The attachments that go out taken from the table. Their links then name nothing, as a bone that they name can go too
static void skin_gone_taken(const SkinPut *put)
{
    Reddo2dSkeleton *const skeleton = put->skeleton;
    unsigned int kept = 0u;
    for (unsigned int at = 0u; at < skeleton->count.attachments; at += 1u)
    {
        const Reddo2dAttachment *const old = &skeleton->attachments[at];
        const int goes = skin_goes(put, old);
        for (unsigned int link = 0u; goes && (link < old->links); link += 1u)
        {
            skeleton->links[old->first_link + link] = REDDO2D_NONE;
        }
        for (unsigned int bind = 0u; goes && (bind < old->binds); bind += 1u)
        {
            skeleton->links[old->first_bind_link + bind] = REDDO2D_NONE;
        }
        skeleton->attachments[kept] = skeleton->attachments[at];
        kept += goes ? 0u : 1u;
    }
    skeleton->count.attachments = kept;
}

void skeleton_bodies_added(Reddo2dSkeleton *skeleton, const Reddo2dSkeleton *made)
{
    const Reddo2dSkeletonCounts base = skeleton->count;
    for (unsigned int at = 0u; at < made->count.attachments; at += 1u)
    {
        Reddo2dAttachment *const come = &made->attachments[at];
        come->first_shape += base.shapes;
        come->first_number += base.numbers;
        come->first_uv += base.numbers;
        come->first_triangle += base.numbers;
        come->first_edge += base.numbers;
        come->first_length += base.numbers;
        come->first_bind += base.numbers;
        come->first_link += base.links;
        come->first_bind_link += base.links;
    }
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = &skeleton->shapes[base.shapes], .src = made->shapes,
               .bytes = made->count.shapes * EMBED_SIZEOF(Reddo2dShape));
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = &skeleton->numbers[base.numbers], .src = made->numbers,
               .bytes = made->count.numbers * EMBED_SIZEOF(float));
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = &skeleton->links[base.links], .src = made->links,
               .bytes = made->count.links * EMBED_SIZEOF(unsigned int));
    skeleton->count.shapes += made->count.shapes;
    skeleton->count.numbers += made->count.numbers;
    skeleton->count.links += made->count.links;
}

// whether the tables have room for the records of the run and for its texts
static int skin_fits(const SkinPut *put, int replaces)
{
    const Reddo2dSkeletonCounts *const count = &put->skeleton->count;
    const Reddo2dSkeletonCounts *const room = &put->skeleton->room;
    const Reddo2dSkeletonCounts *const come = &put->made->count;
    const int body = replaces || ((come->shapes <= (room->shapes - count->shapes)) &&
                                  (come->numbers <= (room->numbers - count->numbers)) &&
                                  (come->links <= (room->links - count->links)));
    return body && ((count->attachments - put->gone + come->attachments) <= room->attachments) &&
           ((put->made->room.strings - 1u) <= (room->strings - count->strings));
}

// The run put into the tables, which have room for it. `replaces` is 1 where one body takes the place of another. The
// answer is REDDO2D_READ, or REDDO2D_NO_CELL where only a read of the whole text makes the skeleton whole
static unsigned int skin_put(const Reddo2dSkeletonCfg *args, const SkinPut *put, unsigned int lines_come, int replaces)
{
    Reddo2dSkeleton *const skeleton = put->skeleton;
    Reddo2dSkeleton *const made = put->made;
    const Reddo2dAttachment *const old = replaces ? &skeleton->attachments[put->old] : EMBED_NULL;
    // a linked mesh finds its parent again, as its statement can name another one
    const int same = replaces && (old->type != REDDO2D_ATTACHMENT_LINKEDMESH) &&
                     skin_named_same(old, &made->attachments[0]) &&
                     (old->value[REDDO2D_ATTACHMENT_SEQUENCE_COUNT] ==
                      made->attachments[0].value[REDDO2D_ATTACHMENT_SEQUENCE_COUNT]);
    int whole = 1;
    for (unsigned int at = 0u; whole && !put->heads && (at < made->count.shapes); at += 1u)
    {
        const Reddo2dShape *const before = replaces ? &skeleton->shapes[old->first_shape + at] : EMBED_NULL;
        const unsigned int held[2] = {replaces ? before->data : 0u, replaces ? before->data_length : 0u};
        unsigned int own[2] = {made->shapes[at].data, made->shapes[at].data_length};
        whole = skin_string_put(put, own, replaces ? held : EMBED_NULL);
        made->shapes[at].data = own[0];
    }
    for (unsigned int at = 0u; whole && (at < made->count.attachments); at += 1u)
    {
        unsigned int *const own = made->attachments[at].text;
        for (unsigned int each = 0u; whole && (each < REDDO2D_LINKED_TEXTS); each += 1u)
        {
            whole = skin_string_put(put, &own[2u * each], replaces ? &old->text[2u * each] : EMBED_NULL);
        }
    }
    if (!whole)
    {
        return REDDO2D_TABLE_FULL;
    }
    // The old records go out first, and then the lines move. A line of the run is then the line of a new record alone,
    // and the new records come in last
    Reddo2dAttachment before = {.type = REDDO2D_ATTACHMENT_REGION};
    if (replaces)
    {
        before = *old;
    }
    if (!same && !put->heads)
    {
        skin_gone_taken(put);
    }
    if (lines_come != (put->end - put->line))
    {
        // the difference wraps below 0 as unsigned, and a line plus it wraps back
        skeleton_lines_moved(skeleton, put->end, lines_come - (put->end - put->line));
    }
    if (replaces && !put->heads)
    {
        skin_body_replaced(put, &before);
    }
    if (!replaces)
    {
        skeleton_bodies_added(skeleton, made);
    }
    if (same || put->heads)
    {
        // the attachment takes the place of the old one, whose body it has
        skeleton->attachments[put->old] = made->attachments[0];
    }
    else
    {
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = &skeleton->attachments[skeleton->count.attachments],
                   .src = made->attachments, .bytes = made->count.attachments * EMBED_SIZEOF(Reddo2dAttachment));
        skeleton->count.attachments += made->count.attachments;
    }
    if (same)
    {
        // the order stays, and so does each key and each linked mesh
        return REDDO2D_READ;
    }
    // An edit of several pieces finds the parents and checks the keys at its end. A mesh and what names it can be in
    // two of them. An attachment can also come before the one that has its name goes
    unsigned int line = 0u;
    const int fits = (args->pieces_read != EMBED_NULL)
                         ? (skeleton_attachments_ordered(skeleton, args->owner) != REDDO2D_NO_CELL)
                         : ((skeleton_attachments_sorted(skeleton, args->owner) == REDDO2D_READ) &&
                            (skeleton_deforms_resolved(skeleton, &line) == REDDO2D_READ));
    return fits ? REDDO2D_READ : REDDO2D_NO_CELL;
}

unsigned int skeleton_put_skinned(const Reddo2dSkeletonCfg *args, Reddo2dSkeleton *made, unsigned int skin)
{
    SkinPut put = {.skeleton = args->skeleton,
                   .made = made,
                   .text = args->text,
                   .line = args->line,
                   .end = args->line + args->lines_count};
    const int placed = skin == REDDO2D_NONE;
    // a line at the top that goes out must be a placeholder, as the other records have tables of their own
    if (!skin_gone_found(&put) || (placed && (put.gone != args->lines_count)))
    {
        return REDDO2D_UNKNOWN;
    }
    made->names = args->skeleton->names;
    made->count.names = args->skeleton->count.names;
    SkeletonRead read = {.skeleton = made,
                         .text = args->text,
                         .walk = 1u,
                         .line = args->line - 1u,
                         .headed = 1,
                         .block = placed ? SKELETON_TOP : SKELETON_SKIN,
                         .skin = skin};
    unsigned int answer = skeleton_walked(&read, 0u, args->length);
    // a run that closes the skin or leaves a body open is not one of whole attachments
    const unsigned int lines_come = read.line - (args->line - 1u);
    const int closed =
        placed ? ((read.block == SKELETON_TOP) && (made->count.skins == 0u) && (made->count.attachments == lines_come))
               : ((read.block == SKELETON_SKIN) || (read.block == SKELETON_ATTACHMENT));
    answer = ((answer == REDDO2D_READ) && !closed) ? REDDO2D_UNKNOWN : answer;
    if (answer != REDDO2D_READ)
    {
        return answer;
    }
    unsigned int line = 0u;
    answer = put.heads ? skin_head_resolved(&put) : skeleton_attachments_resolved(made, args->text, &line);
    answer = ((answer == REDDO2D_READ) && put.heads && (lines_come != 1u)) ? REDDO2D_UNKNOWN : answer;
    if (answer != REDDO2D_READ)
    {
        return answer;
    }
    const int replaces = (put.gone == 1u) && (made->count.attachments == 1u) &&
                         skin_bodies_match(&args->skeleton->attachments[put.old], &made->attachments[0]);
    return skin_fits(&put, replaces) ? skin_put(args, &put, lines_come, replaces) : REDDO2D_TABLE_FULL;
}
