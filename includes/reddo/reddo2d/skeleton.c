// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// skeleton.c: the count, the lay and the read of a skeleton, and its finds. The count and each walk jump from one line
// end to the next, as the walk of an atlas does (atlas.c). The first walk gives its lines to skeleton_statement.c.
// Then the read sorts the names once, through a cell of the temporary tier, and skeleton_resolve.c finds what the
// names of the records name.
//
// The second walk gives the lines of each animation to skeleton_animation.c. Last, the read sorts the attachments
// and the keys of each animation once. Each find is a binary search (chain.c)
#include "../../platform/platform_pool.h"
#include "cellularum_laboro/cellularum_laboro.h"
#include "draw_order.h"
#include "memoria_operor/memoria_operor.h"
#include "skeleton_internal.h"

// the words of the shapes that the count counts, without `path`, which the count counts twice
static const char *const s_shapes[] = {"line", "quad", "cubic", "dot", "rect", "circle", "ellipse"};

// the room of a table at its count, at most its bound
static unsigned int skeleton_room(unsigned int count, unsigned int bound)
{
    return (count < bound) ? count : bound;
}

// the counts of the records that one line with `count` words can begin, put on `counts`
static void skeleton_line_counted(const char *line, const StatementWord *words, unsigned int count,
                                  Reddo2dSkeletonCounts *counts)
{
    const StatementWord first = words[0];
    const int path = statement_word_is(first, "path");
    const int linked = path || statement_word_is(first, "ik") || statement_word_is(first, "transform") ||
                       statement_word_is(first, "physics") || statement_word_is(first, "slider");
    // the texts of a record lie in its line, after its first word
    const int texted = path || statement_word_is(first, "event") || statement_word_is(first, "attachment");
    const StatementWord last = words[count - 1u];
    // the line is below REDDO2D_FILE_BYTES, which an unsigned int holds
    counts->strings += texted ? (unsigned int)((last.text + last.length) - first.text) : 0u;
    counts->bones += statement_word_is(first, "bone") ? 1u : 0u;
    counts->slots += statement_word_is(first, "slot") ? 1u : 0u;
    counts->skins += statement_word_is(first, "skin") ? 1u : 0u;
    counts->constraints += linked ? 1u : 0u;
    // a line of `vertices` names the bones of its weights, and a line of `bind` names one bone, as links
    const int vertices = statement_word_is(first, "vertices") || statement_word_is(first, "bind");
    const int listed = vertices || statement_word_is(first, "uvs") || statement_word_is(first, "triangles") ||
                       statement_word_is(first, "lengths") || statement_word_is(first, "edges");
    counts->links += (linked || vertices || statement_word_is(first, "skin")) ? count : 0u;
    // a skin placeholder is an attachment with no skin
    counts->attachments +=
        (statement_word_is(first, "attachment") || statement_word_is(first, "placeholder")) ? 1u : 0u;
    counts->numbers += listed ? count : 0u;
    counts->events += statement_word_is(first, "event") ? 1u : 0u;
    counts->animations += statement_word_is(first, "animation") ? 1u : 0u;
    counts->tags += statement_word_is(first, "tag") ? 1u : 0u;
    counts->psds += statement_word_is(first, "psd") ? 1u : 0u;
    // A key is an event of an animation, a folder of the draw order, or a chain, which holds a dot. A chain can begin
    // with a name in quotes, or with the kind of its constraint
    const int quoted = first.text != line;
    const int chained =
        quoted || linked ||
        EMBED_CALL(cellul.chr, CatenaFinitaCfg, .src = first.text, .cap = first.length, .byte = '.') != EMBED_NULL;
    const int foldered = statement_word_is(first, "draworder");
    counts->keys += (statement_word_is(first, "event") || foldered || chained) ? 1u : 0u;
    counts->shapes += path ? 1u : 0u;
    for (unsigned int at = 0u; at < (unsigned int)(EMBED_SIZEOF(s_shapes) / EMBED_SIZEOF(s_shapes[0])); at += 1u)
    {
        counts->shapes += statement_word_is(first, s_shapes[at]) ? 1u : 0u;
    }
}

unsigned int reddo2d_skeleton_counted(const Reddo2dSkeletonCfg *args)
{
    if (args->length > REDDO2D_FILE_BYTES)
    {
        return REDDO2D_TOO_LARGE;
    }
    if (EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = args->text, .cap = args->length) != args->length)
    {
        return REDDO2D_NOT_TEXT;
    }
    Reddo2dSkeletonCounts counts;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &counts, .val = 0, .bytes = EMBED_SIZEOF(counts));
    for (unsigned int at = 0u; at < args->length;)
    {
        const StatementLine line = statement_line(args->text, args->length, at);
        StatementWord words[REDDO2D_WORDS];
        unsigned int count = 0u;
        // a line past its bound or its words gives no count, and the read refuses it
        if ((line.length != 0u) && (line.length < REDDO2D_STATEMENT) &&
            (statement_words_split(line.text, line.length, words, &count) == REDDO2D_READ) && (count != 0u))
        {
            skeleton_line_counted(line.text, words, count, &counts);
        }
        at = line.next;
    }
    counts.bones = skeleton_room(counts.bones, REDDO2D_BONES);
    counts.slots = skeleton_room(counts.slots, REDDO2D_SLOTS);
    counts.skins = skeleton_room(counts.skins, REDDO2D_SKINS);
    counts.constraints = skeleton_room(counts.constraints, REDDO2D_CONSTRAINTS);
    counts.attachments = skeleton_room(counts.attachments, REDDO2D_ATTACHMENTS);
    counts.shapes = skeleton_room(counts.shapes, REDDO2D_SHAPES);
    counts.animations = skeleton_room(counts.animations, REDDO2D_ANIMATIONS);
    counts.events = skeleton_room(counts.events, REDDO2D_EVENTS);
    counts.tags = skeleton_room(counts.tags, REDDO2D_ANIMATIONS);
    counts.psds = skeleton_room(counts.psds, REDDO2D_PSDS);
    counts.names = counts.bones + counts.slots + counts.skins + counts.constraints + counts.events + counts.animations;
    // the place 0 is no text
    counts.strings += 1u;
    *args->counts_out = counts;
    return REDDO2D_READ;
}

// the bytes of `count` records of `size` bytes, up to the alignment of a double
static unsigned long long skeleton_table_bytes(unsigned int count, unsigned long long size)
{
    return (((unsigned long long)count * size) + 7ULL) & ~7ULL;
}

// the bytes of each table of `counts`, in the order that the lay gives them their places
static void skeleton_tables_measured(const Reddo2dSkeletonCounts *counts, unsigned long long *bytes)
{
    bytes[0] = skeleton_table_bytes(counts->bones, EMBED_SIZEOF(Reddo2dBone));
    bytes[1] = skeleton_table_bytes(counts->slots, EMBED_SIZEOF(Reddo2dSlot));
    bytes[2] = skeleton_table_bytes(counts->skins, EMBED_SIZEOF(Reddo2dSkin));
    bytes[3] = skeleton_table_bytes(counts->constraints, EMBED_SIZEOF(Reddo2dConstraint));
    bytes[4] = skeleton_table_bytes(counts->attachments, EMBED_SIZEOF(Reddo2dAttachment));
    bytes[5] = skeleton_table_bytes(counts->shapes, EMBED_SIZEOF(Reddo2dShape));
    bytes[6] = skeleton_table_bytes(counts->numbers, EMBED_SIZEOF(float));
    bytes[7] = skeleton_table_bytes(counts->links, EMBED_SIZEOF(unsigned int));
    bytes[8] = skeleton_table_bytes(counts->events, EMBED_SIZEOF(Reddo2dEvent));
    bytes[9] = skeleton_table_bytes(counts->animations, EMBED_SIZEOF(Reddo2dAnimation));
    bytes[10] = skeleton_table_bytes(counts->keys, EMBED_SIZEOF(Reddo2dKey));
    bytes[11] = skeleton_table_bytes(counts->tags, EMBED_SIZEOF(Reddo2dTag));
    bytes[12] = skeleton_table_bytes(counts->names, EMBED_SIZEOF(Reddo2dNameKey));
    bytes[13] = skeleton_table_bytes(counts->psds, EMBED_SIZEOF(Reddo2dPsd));
    bytes[14] = skeleton_table_bytes(counts->strings, 1ULL);
}

#define SKELETON_TABLES 15u

unsigned long long reddo2d_skeleton_bytes(const Reddo2dSkeletonCfg *args)
{
    unsigned long long bytes[SKELETON_TABLES];
    skeleton_tables_measured(args->counts, bytes);
    unsigned long long whole = 0ULL;
    for (unsigned int at = 0u; at < SKELETON_TABLES; at += 1u)
    {
        whole += bytes[at];
    }
    return whole;
}

void reddo2d_skeleton_laid(const Reddo2dSkeletonCfg *args)
{
    Reddo2dSkeleton *const skeleton = args->skeleton;
    unsigned long long bytes[SKELETON_TABLES];
    skeleton_tables_measured(args->counts, bytes);
    unsigned char *place = (unsigned char *)args->cell;
    void *tables[SKELETON_TABLES];
    for (unsigned int at = 0u; at < SKELETON_TABLES; at += 1u)
    {
        tables[at] = place;
        place += bytes[at];
    }
    skeleton->bones = (Reddo2dBone *)tables[0];
    skeleton->slots = (Reddo2dSlot *)tables[1];
    skeleton->skins = (Reddo2dSkin *)tables[2];
    skeleton->constraints = (Reddo2dConstraint *)tables[3];
    skeleton->attachments = (Reddo2dAttachment *)tables[4];
    skeleton->shapes = (Reddo2dShape *)tables[5];
    skeleton->numbers = (float *)tables[6];
    skeleton->links = (unsigned int *)tables[7];
    skeleton->events = (Reddo2dEvent *)tables[8];
    skeleton->animations = (Reddo2dAnimation *)tables[9];
    skeleton->keys = (Reddo2dKey *)tables[10];
    skeleton->tags = (Reddo2dTag *)tables[11];
    skeleton->names = (Reddo2dNameKey *)tables[12];
    skeleton->psds = (Reddo2dPsd *)tables[13];
    skeleton->strings = (char *)tables[14];
    skeleton->room = *args->counts;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &skeleton->count, .val = 0, .bytes = EMBED_SIZEOF(skeleton->count));
}

// The lines of the `length` bytes from `at` to `to` of the text, each given to the walk `walk`. The line of the first
// is `line`, and the walk moves it on. The answer is REDDO2D_READ, or the refusal of a line
unsigned int skeleton_walked(SkeletonRead *read, unsigned int at, unsigned int to)
{
    const char *const text = read->text;
    unsigned int answer = REDDO2D_READ;
    while ((answer == REDDO2D_READ) && (at < to))
    {
        const StatementLine line = statement_line(text, to, at);
        StatementWord words[REDDO2D_WORDS];
        unsigned int count = 0u;
        read->line += 1u;
        at = line.next;
        if (line.length == 0u)
        {
            continue;
        }
        answer = (line.length >= REDDO2D_STATEMENT) ? REDDO2D_TEXT_LONG
                                                    : statement_words_split(line.text, line.length, words, &count);
        if ((answer != REDDO2D_READ) || (words[0].text[0] == ';'))
        {
            continue;
        }
        answer = (read->walk == 1u) ? skeleton_statement_read(read, words, count, line.at, line.next)
                                    : skeleton_animation_read(read, words, count, line.text, line.length);
    }
    return answer;
}

int skeleton_name_order(const void *left, const void *right)
{
    const Reddo2dNameKey *const one = (const Reddo2dNameKey *)left;
    const Reddo2dNameKey *const other = (const Reddo2dNameKey *)right;
    const int names =
        (int)EMBED_CALL(memor.cmp, MemoriaCfg, .src = one->name, .other = other->name, .bytes = REDDO2D_CHAIN_BYTES);
    return (names != 0) ? names : ((one->scope < other->scope) ? -1 : ((one->scope > other->scope) ? 1 : 0));
}

// The names of the records put in the table of names, each with the place of its record and its line in `lines`
static void skeleton_names_put(Reddo2dSkeleton *skeleton)
{
    unsigned int at = 0u;
    const struct
    {
        unsigned int kind;
        unsigned int count;
    } kinds[] = {{REDDO2D_SKELETON_BONE, skeleton->count.bones},
                 {REDDO2D_SKELETON_SLOT, skeleton->count.slots},
                 {REDDO2D_SKELETON_CONSTRAINT, skeleton->count.constraints},
                 {REDDO2D_SKELETON_EVENT, skeleton->count.events},
                 {REDDO2D_SKELETON_SKIN, skeleton->count.skins},
                 {REDDO2D_SKELETON_ANIMATION, skeleton->count.animations}};
    for (unsigned int kind = 0u; kind < 6u; kind += 1u)
    {
        for (unsigned int each = 0u; each < kinds[kind].count; each += 1u)
        {
            const unsigned int which = kinds[kind].kind;
            const char *const name = (which == REDDO2D_SKELETON_BONE)         ? skeleton->bones[each].name
                                     : (which == REDDO2D_SKELETON_SLOT)       ? skeleton->slots[each].name
                                     : (which == REDDO2D_SKELETON_CONSTRAINT) ? skeleton->constraints[each].name
                                     : (which == REDDO2D_SKELETON_EVENT)      ? skeleton->events[each].name
                                     : (which == REDDO2D_SKELETON_SKIN)       ? skeleton->skins[each].name
                                                                              : skeleton->animations[each].name;
            EMBED_CALL(memor.cpy, MemoriaCfg, .dst = skeleton->names[at].name, .src = name,
                       .bytes = REDDO2D_CHAIN_BYTES);
            skeleton->names[at].place = REDDO2D_SKELETON_PLACE(which, each);
            skeleton->names[at].scope = skeleton_scope(skeleton, skeleton->names[at].place);
            at += 1u;
        }
    }
    skeleton->count.names = at;
}

// the line of the record of the place `place`
static unsigned int skeleton_place_line(const Reddo2dSkeleton *skeleton, unsigned int place)
{
    const unsigned int index = REDDO2D_SKELETON_INDEX(place);
    switch (REDDO2D_SKELETON_KIND(place))
    {
    case REDDO2D_SKELETON_BONE:
        return skeleton->bones[index].line;
    case REDDO2D_SKELETON_SLOT:
        return skeleton->slots[index].line;
    case REDDO2D_SKELETON_CONSTRAINT:
        return skeleton->constraints[index].line;
    case REDDO2D_SKELETON_EVENT:
        return skeleton->events[index].line;
    case REDDO2D_SKELETON_SKIN:
        return skeleton->skins[index].line;
    default:
        return skeleton->animations[index].line;
    }
}

// the order of two attachments: by skin, then by `slot`, then by name
static int skeleton_attachment_order(const void *left, const void *right)
{
    const Reddo2dAttachment *const one = (const Reddo2dAttachment *)left;
    const Reddo2dAttachment *const other = (const Reddo2dAttachment *)right;
    if (one->skin != other->skin)
    {
        return (one->skin < other->skin) ? -1 : 1;
    }
    if (one->slot != other->slot)
    {
        return (one->slot < other->slot) ? -1 : 1;
    }
    return (int)EMBED_CALL(memor.cmp, MemoriaCfg, .src = one->name, .other = other->name, .bytes = REDDO2D_CHAIN_BYTES);
}

// The order of two keys: by timeline, then by target and time. The keys of the draw order and of the events go by
// time, then by target. The pose takes all the keys of one time at once. Deform keys and sequence keys go by target,
// then by the skin and the name of their attachment, then by time. The keys of the folders of the draw order go by the
// slots of their folder, then by time
int skeleton_key_order(const void *left, const void *right)
{
    const Reddo2dKey *const one = (const Reddo2dKey *)left;
    const Reddo2dKey *const other = (const Reddo2dKey *)right;
    if (one->timeline != other->timeline)
    {
        return (one->timeline < other->timeline) ? -1 : 1;
    }
    const int timed_first = (one->timeline == REDDO2D_TIMELINE_DRAWORDER) || (one->timeline == REDDO2D_TIMELINE_EVENT);
    const int times = (one->time < other->time) ? -1 : ((one->time > other->time) ? 1 : 0);
    if (one->timeline == REDDO2D_TIMELINE_FOLDER)
    {
        const int folders = draw_order_folder_order(one, other);
        return (folders != 0) ? folders : times;
    }
    const int targets = (one->target < other->target) ? -1 : ((one->target > other->target) ? 1 : 0);
    // two keys of one event at one time go by their lines
    const int lines = (one->timeline != REDDO2D_TIMELINE_EVENT)
                          ? 0
                          : ((one->line < other->line) ? -1 : ((one->line > other->line) ? 1 : 0));
    const int names = !REDDO2D_TIMELINE_ATTACHED(one->timeline)
                          ? 0
                          : (int)EMBED_CALL(memor.cmp, MemoriaCfg, .src = one->name, .other = other->name,
                                            .bytes = REDDO2D_CHAIN_BYTES);
    const int skins = (one->skin < other->skin) ? -1 : ((one->skin > other->skin) ? 1 : 0);
    const int later = (skins != 0) ? skins : ((names != 0) ? names : times);
    return timed_first ? ((times != 0) ? times : ((targets != 0) ? targets : lines))
                       : ((targets != 0) ? targets : later);
}

// The names sorted, and the names of the records found in the text `text`. The answer is REDDO2D_READ, or a refusal at
// `line_out`
static unsigned int skeleton_names_sorted(Reddo2dSkeleton *skeleton, const char *text, const CellOwner *owner,
                                          unsigned int *line_out)
{
    skeleton_names_put(skeleton);
    const unsigned int twice = statement_sorted(skeleton->names, skeleton->count.names, EMBED_SIZEOF(Reddo2dNameKey),
                                                skeleton_name_order, owner);
    if (twice != 0u)
    {
        // the sort can put either of the two first, and the refusal names the later line
        const unsigned int one =
            (twice == REDDO2D_NONE) ? 0u : skeleton_place_line(skeleton, skeleton->names[twice - 1u].place);
        const unsigned int other =
            (twice == REDDO2D_NONE) ? 0u : skeleton_place_line(skeleton, skeleton->names[twice].place);
        *line_out = (one > other) ? one : other;
        return (twice == REDDO2D_NONE) ? REDDO2D_NO_CELL : REDDO2D_TWICE;
    }
    unsigned int answer = skeleton_resolved(skeleton, text, line_out);
    if (answer != REDDO2D_READ)
    {
        return answer;
    }
    const unsigned int same = statement_sorted(skeleton->attachments, skeleton->count.attachments,
                                               EMBED_SIZEOF(Reddo2dAttachment), skeleton_attachment_order, owner);
    if (same != 0u)
    {
        const unsigned int one = (same == REDDO2D_NONE) ? 0u : skeleton->attachments[same - 1u].line;
        const unsigned int other = (same == REDDO2D_NONE) ? 0u : skeleton->attachments[same].line;
        *line_out = (one > other) ? one : other;
        answer = (same == REDDO2D_NONE) ? REDDO2D_NO_CELL : REDDO2D_TWICE;
    }
    return (answer == REDDO2D_READ) ? skeleton_linked_resolved(skeleton, text, line_out) : answer;
}

// The keys of each animation sorted. Two keys of one timeline, target and time are a refusal, save events. The answer
// is REDDO2D_READ, or a refusal at `line_out`
static unsigned int skeleton_keys_sorted(Reddo2dSkeleton *skeleton, const CellOwner *owner, unsigned int *line_out)
{
    for (unsigned int at = 0u; at < skeleton->count.animations; at += 1u)
    {
        const Reddo2dAnimation *const animation = &skeleton->animations[at];
        Reddo2dKey *const keys = &skeleton->keys[animation->first_key];
        const unsigned int same =
            statement_sorted(keys, animation->keys, EMBED_SIZEOF(Reddo2dKey), skeleton_key_order, owner);
        if (same == REDDO2D_NONE)
        {
            *line_out = 0u;
            return REDDO2D_NO_CELL;
        }
        for (unsigned int key = (same == 0u) ? animation->keys : same; key < animation->keys; key += 1u)
        {
            if ((skeleton_key_order(&keys[key - 1u], &keys[key]) == 0) &&
                (keys[key].timeline != REDDO2D_TIMELINE_EVENT))
            {
                *line_out = (keys[key - 1u].line > keys[key].line) ? keys[key - 1u].line : keys[key].line;
                return REDDO2D_TWICE;
            }
        }
    }
    return REDDO2D_READ;
}

// The bytes at the place `at` of the text `text` put into the table of strings, with their new place in `at`. A place
// of 0 is no text, and no text of a record is the first of the file. 1, or 0 where the table has no room
int skeleton_string_put(Reddo2dSkeleton *skeleton, const char *text, unsigned int *at, unsigned int length)
{
    if (*at == 0u)
    {
        return 1;
    }
    if ((skeleton->room.strings - skeleton->count.strings) < length)
    {
        return 0;
    }
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = skeleton->strings + skeleton->count.strings, .src = text + *at,
               .bytes = length);
    *at = skeleton->count.strings;
    skeleton->count.strings += length;
    return 1;
}

// The string of each key put into the table of strings, from its place in the text `text`: 1, or 0 with no room
static int skeleton_key_strings_put(Reddo2dSkeleton *skeleton, const char *text)
{
    int put = 1;
    for (unsigned int at = 0u; put && (at < skeleton->count.keys); at += 1u)
    {
        unsigned int *const own = skeleton->keys[at].text;
        put = skeleton_string_put(skeleton, text, &own[0], own[1]);
    }
    return put;
}

// Whether the `count` records of `size` bytes at `records` are in the order `order`. `ties` is 1 where two records can
// be the same in it
static int skeleton_in_order(const void *records, unsigned int count, embed_word size,
                             int (*order)(const void *left, const void *right), int ties)
{
    const unsigned char *const bytes = (const unsigned char *)records;
    int ordered = 1;
    for (unsigned int at = 1u; ordered && (at < count); at += 1u)
    {
        ordered = order(bytes + ((at - 1u) * size), bytes + (at * size)) < (ties ? 1 : 0);
    }
    return ordered;
}

unsigned int skeleton_attachments_ordered(Reddo2dSkeleton *skeleton, const CellOwner *owner)
{
    const embed_word size = EMBED_SIZEOF(Reddo2dAttachment);
    const unsigned int same =
        skeleton_in_order(skeleton->attachments, skeleton->count.attachments, size, skeleton_attachment_order, 0)
            ? 0u
            : statement_sorted(skeleton->attachments, skeleton->count.attachments, size, skeleton_attachment_order,
                               owner);
    if (same != 0u)
    {
        return (same == REDDO2D_NONE) ? REDDO2D_NO_CELL : REDDO2D_TWICE;
    }
    return REDDO2D_READ;
}

unsigned int skeleton_attachments_sorted(Reddo2dSkeleton *skeleton, const CellOwner *owner)
{
    unsigned int line = 0u;
    const unsigned int answer = skeleton_attachments_ordered(skeleton, owner);
    // the names of the parents lie in the table of strings after the read
    return (answer == REDDO2D_READ) ? skeleton_linked_resolved(skeleton, skeleton->strings, &line) : answer;
}

unsigned int skeleton_places_sorted(Reddo2dSkeleton *skeleton, const CellOwner *owner)
{
    int whole = skeleton_attachments_sorted(skeleton, owner) == REDDO2D_READ;
    for (unsigned int at = 0u; whole && (at < skeleton->count.animations); at += 1u)
    {
        const Reddo2dAnimation *const animation = &skeleton->animations[at];
        Reddo2dKey *const keys = &skeleton->keys[animation->first_key];
        whole = skeleton_in_order(keys, animation->keys, EMBED_SIZEOF(Reddo2dKey), skeleton_key_order, 1) ||
                (statement_sorted(keys, animation->keys, EMBED_SIZEOF(Reddo2dKey), skeleton_key_order, owner) !=
                 REDDO2D_NONE);
    }
    return whole ? REDDO2D_READ : REDDO2D_NO_CELL;
}

// The texts of each record of the read put into the table of strings, from their places in the text `text`. The keys
// come last. The answer is REDDO2D_READ, or REDDO2D_TABLE_FULL
static unsigned int skeleton_strings_put(Reddo2dSkeleton *skeleton, const char *text)
{
    int put = 1;
    // the place 0 is no text
    skeleton->strings[0] = '\0';
    skeleton->count.strings = 1u;
    for (unsigned int at = 0u; at < skeleton->count.attachments; at += 1u)
    {
        unsigned int *const own = skeleton->attachments[at].text;
        for (unsigned int each = 0u; each < REDDO2D_LINKED_TEXTS; each += 1u)
        {
            put = put && skeleton_string_put(skeleton, text, &own[2u * each], own[(2u * each) + 1u]);
        }
    }
    for (unsigned int at = 0u; at < skeleton->count.shapes; at += 1u)
    {
        Reddo2dShape *const shape = &skeleton->shapes[at];
        put = put && skeleton_string_put(skeleton, text, &shape->data, shape->data_length);
    }
    for (unsigned int at = 0u; at < skeleton->count.events; at += 1u)
    {
        unsigned int *const own = skeleton->events[at].text;
        put = put && skeleton_string_put(skeleton, text, &own[0], own[1]) &&
              skeleton_string_put(skeleton, text, &own[2], own[3]);
    }
    put = put && skeleton_key_strings_put(skeleton, text);
    return put ? REDDO2D_READ : REDDO2D_TABLE_FULL;
}

unsigned int reddo2d_skeleton_read(const Reddo2dSkeletonCfg *args)
{
    Reddo2dSkeleton *const skeleton = args->skeleton;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &skeleton->count, .val = 0, .bytes = EMBED_SIZEOF(skeleton->count));
    EMBED_CALL(memor.set, MemoriaCfg, .dst = skeleton->name, .val = 0, .bytes = EMBED_SIZEOF(skeleton->name));
    EMBED_CALL(memor.set, MemoriaCfg, .dst = skeleton->images, .val = 0, .bytes = EMBED_SIZEOF(skeleton->images));
    EMBED_CALL(memor.set, MemoriaCfg, .dst = skeleton->audio, .val = 0, .bytes = EMBED_SIZEOF(skeleton->audio));
    skeleton->x = 0.0;
    skeleton->y = 0.0;
    skeleton->width = 0.0;
    skeleton->height = 0.0;
    skeleton->fps = 30.0;
    skeleton->reference_scale = 100.0;
    SkeletonRead read = {.skeleton = skeleton, .text = args->text, .walk = 1u, .block = SKELETON_TOP};
    unsigned int line = 0u;
    unsigned int answer = skeleton_timelines_sorted() ? REDDO2D_READ : REDDO2D_UNKNOWN;
    answer = skeleton_rules_ready() ? answer : REDDO2D_NO_CELL;
    answer = (answer == REDDO2D_READ) ? skeleton_walked(&read, 0u, args->length) : answer;
    line = read.line;
    if ((answer == REDDO2D_READ) && (!read.headed || (read.block != SKELETON_TOP)))
    {
        answer = read.headed ? REDDO2D_BLOCK : REDDO2D_NO_HEAD;
        line = read.headed ? line : 0u;
    }
    answer = (answer == REDDO2D_READ) ? skeleton_names_sorted(skeleton, args->text, args->owner, &line) : answer;
    read.walk = 2u;
    for (unsigned int at = 0u; (answer == REDDO2D_READ) && (at < skeleton->count.animations); at += 1u)
    {
        const Reddo2dAnimation *const animation = &skeleton->animations[at];
        read.animation = at;
        read.timed = 0;
        read.time = 0.0;
        read.deform = REDDO2D_NONE;
        read.line = animation->line;
        answer = skeleton_walked(&read, animation->from, animation->to);
        line = read.line;
        // a start past the last key is a refusal at the head of the animation
        line = ((answer == REDDO2D_READ) && (animation->start > animation->duration)) ? animation->line : line;
        answer = ((answer == REDDO2D_READ) && (animation->start > animation->duration)) ? REDDO2D_RANGE : answer;
    }
    answer = (answer == REDDO2D_READ) ? skeleton_keys_sorted(skeleton, args->owner, &line) : answer;
    answer = (answer == REDDO2D_READ) ? skeleton_deforms_resolved(skeleton, &line) : answer;
    answer = (answer == REDDO2D_READ) ? skeleton_strings_put(skeleton, args->text) : answer;
    // the places in the text are for the walks of the read alone
    for (unsigned int at = 0u; at < skeleton->count.animations; at += 1u)
    {
        skeleton->animations[at].from = 0u;
        skeleton->animations[at].to = 0u;
    }
    if (answer != REDDO2D_READ)
    {
        EMBED_CALL(memor.set, MemoriaCfg, .dst = &skeleton->count, .val = 0, .bytes = EMBED_SIZEOF(skeleton->count));
        if (args->line_out != EMBED_NULL)
        {
            *args->line_out = line;
        }
    }
    return answer;
}

unsigned int reddo2d_skeleton_keyed(const Reddo2dSkeletonCfg *args)
{
    Reddo2dSkeleton *const skeleton = args->skeleton;
    Reddo2dSkeleton made = *args->skeleton_read;
    // the read of a key counts it into its animation, and these keys lie in none
    Reddo2dAnimation block = {.keys = 0u};
    made.animations = &block;
    made.keys = skeleton->keys;
    made.numbers = skeleton->numbers;
    made.strings = skeleton->strings;
    made.room.keys = skeleton->room.keys;
    made.room.numbers = skeleton->room.numbers;
    made.room.strings = skeleton->room.strings;
    made.count.keys = 0u;
    made.count.numbers = 0u;
    // the place 0 is no text
    made.strings[0] = '\0';
    made.count.strings = 1u;
    SkeletonRead read = {.skeleton = &made,
                         .text = args->text,
                         .walk = 2u,
                         .block = SKELETON_ANIMATION,
                         .timed = 1,
                         .bezier = {0.0f, 0.0f, 1.0f, 1.0f},
                         .deform = REDDO2D_NONE};
    unsigned int line = 0u;
    unsigned int answer = skeleton_walked(&read, 0u, args->length);
    answer = (answer == REDDO2D_READ) ? skeleton_deforms_resolved(&made, &line) : answer;
    answer = ((answer == REDDO2D_READ) && !skeleton_key_strings_put(&made, args->text)) ? REDDO2D_TABLE_FULL : answer;
    made.animations = args->skeleton_read->animations;
    *skeleton = made;
    return answer;
}

void reddo2d_skeleton_copied(const Reddo2dSkeletonCfg *args)
{
    const Reddo2dSkeleton *const from = args->skeleton_read;
    Reddo2dSkeleton tables;
    EMBED_CALL(reddo2d_skeleton.laid, Reddo2dSkeletonCfg,
               .counts = (args->counts != EMBED_NULL) ? args->counts : &from->count, .cell = args->cell,
               .skeleton = &tables);
    const struct
    {
        void *to;
        const void *from;
        embed_word bytes;
    } parts[SKELETON_TABLES] = {
        {tables.bones, from->bones, from->count.bones * EMBED_SIZEOF(Reddo2dBone)},
        {tables.slots, from->slots, from->count.slots * EMBED_SIZEOF(Reddo2dSlot)},
        {tables.skins, from->skins, from->count.skins * EMBED_SIZEOF(Reddo2dSkin)},
        {tables.constraints, from->constraints, from->count.constraints * EMBED_SIZEOF(Reddo2dConstraint)},
        {tables.attachments, from->attachments, from->count.attachments * EMBED_SIZEOF(Reddo2dAttachment)},
        {tables.shapes, from->shapes, from->count.shapes * EMBED_SIZEOF(Reddo2dShape)},
        {tables.numbers, from->numbers, from->count.numbers * EMBED_SIZEOF(float)},
        {tables.links, from->links, from->count.links * EMBED_SIZEOF(unsigned int)},
        {tables.events, from->events, from->count.events * EMBED_SIZEOF(Reddo2dEvent)},
        {tables.animations, from->animations, from->count.animations * EMBED_SIZEOF(Reddo2dAnimation)},
        {tables.keys, from->keys, from->count.keys * EMBED_SIZEOF(Reddo2dKey)},
        {tables.tags, from->tags, from->count.tags * EMBED_SIZEOF(Reddo2dTag)},
        {tables.names, from->names, from->count.names * EMBED_SIZEOF(Reddo2dNameKey)},
        {tables.psds, from->psds, from->count.psds * EMBED_SIZEOF(Reddo2dPsd)},
        {tables.strings, from->strings, from->count.strings * EMBED_SIZEOF(char)}};
    for (unsigned int at = 0u; at < SKELETON_TABLES; at += 1u)
    {
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = parts[at].to, .src = parts[at].from, .bytes = parts[at].bytes);
    }
    // the head of the copy is that of the skeleton, and its tables are its own
    Reddo2dSkeleton copy = *from;
    copy.room = tables.room;
    copy.bones = tables.bones;
    copy.slots = tables.slots;
    copy.skins = tables.skins;
    copy.constraints = tables.constraints;
    copy.attachments = tables.attachments;
    copy.shapes = tables.shapes;
    copy.numbers = tables.numbers;
    copy.links = tables.links;
    copy.events = tables.events;
    copy.animations = tables.animations;
    copy.keys = tables.keys;
    copy.tags = tables.tags;
    copy.names = tables.names;
    copy.psds = tables.psds;
    copy.strings = tables.strings;
    *args->skeleton = copy;
}

unsigned int reddo2d_skeleton_found(const Reddo2dSkeletonCfg *args)
{
    unsigned int found = REDDO2D_NONE;
    for (unsigned int scope = 0u; (found == REDDO2D_NONE) && (scope < REDDO2D_SCOPES); scope += 1u)
    {
        const int looks = (args->scopes == 0u) || ((args->scopes & REDDO2D_SCOPE_BIT(scope)) != 0u);
        found = looks ? EMBED_CALL(reddo2d_chain.found, Reddo2dChainCfg, .names = args->skeleton_read->names,
                                   .names_count = args->skeleton_read->count.names, .name = args->name, .scope = scope)
                      : REDDO2D_NONE;
    }
    return found;
}

unsigned int reddo2d_skeleton_attachment(const Reddo2dSkeletonCfg *args)
{
    const Reddo2dSkeleton *const skeleton = args->skeleton_read;
    Reddo2dAttachment key;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &key, .val = 0, .bytes = EMBED_SIZEOF(key));
    if (statement_name_set(
            key.name, (StatementWord){.text = args->name,
                                      .length = (unsigned int)EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = args->name,
                                                                         .cap = REDDO2D_CHAIN_BYTES)}) != REDDO2D_READ)
    {
        return REDDO2D_NONE;
    }
    key.skin = args->skin;
    key.slot = args->slot;
    unsigned int low = 0u;
    unsigned int high = skeleton->count.attachments;
    while (low < high)
    {
        const unsigned int middle = low + ((high - low) / 2u);
        const int order = skeleton_attachment_order(&skeleton->attachments[middle], &key);
        if (order == 0)
        {
            return middle;
        }
        low = (order < 0) ? (middle + 1u) : low;
        high = (order < 0) ? high : middle;
    }
    return REDDO2D_NONE;
}
