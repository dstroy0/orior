// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// edit_tree_names.c: new names of the things of a skeleton, put into each statement that has an old one. Rename and
// Duplicate of the tree of Spine use it. Rename puts the new statement in the place of the old one, and Duplicate puts
// it after the old one.
//
// The names after an edit show whether the new text reads, and no edit reads that text
#include "edit_tree_internal.h"

#include "cellularum_laboro/cellularum_laboro.h"
#include "memoria_operor/memoria_operor.h"
#include "skeleton_internal.h"

TreeNames *tree_names_begun(const Reddo2dEditTreeCfg *args)
{
    TreeNames *const names = (TreeNames *)g_platform_guard->temporary_buf_alloc(EMBED_SIZEOF(TreeNames), args->owner);
    if (names != EMBED_NULL)
    {
        EMBED_CALL(memor.set, MemoriaCfg, .dst = names, .val = 0, .bytes = EMBED_SIZEOF(*names));
        names->own = *args;
        names->args = &names->own;
        names->edit = (Reddo2dEditCfg){.skeleton_read = args->skeleton_read,
                                       .text = args->text,
                                       .length = args->length,
                                       .lines = args->lines,
                                       .context = args->context,
                                       .out = args->out,
                                       .owner = args->owner};
        names->fits = 1;
    }
    return names;
}

int tree_piece_ended(const Reddo2dEditTreeCfg *args, Reddo2dSkeletonPiece *piece)
{
    piece->bytes = statement_put_bytes(args->out) - piece->from;
    return (args->pieces_out == EMBED_NULL) || platform_array_appended(args->pieces_out, piece);
}

void tree_names_opened(TreeNames *names, unsigned int at, unsigned int line, unsigned int to, unsigned int next)
{
    const Reddo2dEditTreeCfg *const args = names->args;
    if (names->begun)
    {
        names->fits = (names->copies || tree_piece_ended(args, &names->piece)) && names->fits;
        // the pieces of a run of lines alone have no text between them, but the copy of a block has its own
        edit_text_put(&names->edit, ((args->lines != EMBED_NULL) && !names->copies) ? at : names->put, at);
    }
    else
    {
        args->places_out[0] = line;
    }
    args->places_out[1] = (to < args->length) ? next : 0u;
    names->begun = 1;
    names->put = to;
    names->piece =
        names->copies
            ? names->piece
            : (Reddo2dSkeletonPiece){.line = line, .out = next - line, .from = statement_put_bytes(args->out)};
}

int tree_names_same(const char *one, const char *other)
{
    return EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = one, .other = other, .cap = REDDO2D_CHAIN_BYTES) !=
           EMBED_FALSE;
}

embed_word tree_names_length(const char *name)
{
    return cellul.len(&(CatenaFinitaCfg){.src = name, .cap = REDDO2D_CHAIN_BYTES});
}

// the bits of the scopes that a name of a kind of `kinds` can have
static unsigned int names_scopes(unsigned int kinds)
{
    unsigned int scopes = 0u;
    for (unsigned int kind = REDDO2D_SKELETON_BONE; kind <= REDDO2D_SKELETON_ANIMATION; kind += 1u)
    {
        scopes |= (((kinds >> kind) & 1u) != 0u) ? skeleton_kind_scopes(kind) : 0u;
    }
    return scopes;
}

unsigned int tree_names_front(const Reddo2dSkeleton *skeleton, const char *name, unsigned int kinds, int whole,
                              embed_word *length_out)
{
    char front[REDDO2D_CHAIN_BYTES];
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = front, .src = name, .bytes = REDDO2D_CHAIN_BYTES);
    front[REDDO2D_CHAIN_BYTES - 1u] = '\0';
    embed_word length = tree_names_length(front);
    int asks = whole;
    unsigned int found = REDDO2D_NONE;
    while ((found == REDDO2D_NONE) && (length != 0u))
    {
        const unsigned int place =
            asks ? EMBED_CALL(reddo2d_skeleton.found, Reddo2dSkeletonCfg, .skeleton_read = skeleton, .name = front,
                              .scopes = names_scopes(kinds))
                 : REDDO2D_NONE;
        const unsigned int kind = (place != REDDO2D_NONE) ? REDDO2D_SKELETON_KIND(place) : 0u;
        found = (((kinds >> kind) & 1u) != 0u) ? place : REDDO2D_NONE;
        *length_out = length;
        const char *const dot = EMBED_CALL(cellul.chr_last, CatenaFinitaCfg, .src = front, .cap = length, .byte = '.');
        length = (dot != EMBED_NULL) ? (embed_word)(dot - front) : 0u;
        front[length] = '\0';
        asks = 1;
    }
    return found;
}

int tree_names_chain_put(const char *front, const char *link, char *chain)
{
    VerbaLinea made = mmgr_line_over(chain, REDDO2D_CHAIN_BYTES);
    if (front != EMBED_NULL)
    {
        mmgr_line_put(&made, front);
        mmgr_line_ch(&made, '.');
    }
    mmgr_line_put(&made, link);
    return mmgr_line_finish(&made) != EMBED_FALSE;
}

const char *tree_names_new(const TreeNames *names, unsigned int place)
{
    const Reddo2dSkeleton *const skeleton = names->args->skeleton_read;
    const unsigned int at = REDDO2D_SKELETON_INDEX(place);
    switch (REDDO2D_SKELETON_KIND(place))
    {
    case REDDO2D_SKELETON_BONE:
        return tree_names_same(names->bone[at], skeleton->bones[at].name) ? EMBED_NULL : names->bone[at];
    case REDDO2D_SKELETON_SLOT:
        return tree_names_same(names->slot[at], skeleton->slots[at].name) ? EMBED_NULL : names->slot[at];
    case REDDO2D_SKELETON_CONSTRAINT:
        return tree_names_same(names->constraint[at], skeleton->constraints[at].name) ? EMBED_NULL
                                                                                      : names->constraint[at];
    case REDDO2D_SKELETON_EVENT:
        return names->event[at];
    case REDDO2D_SKELETON_SKIN:
        return names->skin[at];
    case REDDO2D_SKELETON_EVERY:
        // the key of each global constraint names none
        return EMBED_NULL;
    default:
        return names->animation[at];
    }
}

// the new name of the attachment `name` of the `slot` `slot`, EMBED_NULL where it stays
static const char *names_attachment_found(const TreeNames *names, unsigned int slot, const char *name)
{
    const Reddo2dSkeleton *const skeleton = names->args->skeleton_read;
    const unsigned int count = (names->slot_named[slot] != 0u) ? skeleton->count.attachments : 0u;
    const char *found = EMBED_NULL;
    for (unsigned int at = 0u; (found == EMBED_NULL) && (at < count); at += 1u)
    {
        const Reddo2dAttachment *const one = &skeleton->attachments[at];
        found = ((names->attachment[at] != EMBED_NULL) && (one->slot == slot) && tree_names_same(one->name, name))
                    ? names->attachment[at]
                    : EMBED_NULL;
    }
    return found;
}

// the change of the bytes from `from` to `to` after the others of the line. A `put` of EMBED_NULL gives no change
static void names_part_put(TreeNames *names, const char *from, const char *to, const char *put, unsigned int how)
{
    TreeLine *const line = &names->line;
    if ((put != EMBED_NULL) && (line->count < TREE_PARTS))
    {
        line->part[line->count] = (TreePart){.from = from, .to = to, .put = put, .how = how};
        line->count += 1u;
    }
}

// the change of the word `word` of the line `line` to `put`
static void names_word_put(TreeNames *names, StatementLine line, StatementWord word, const char *put)
{
    names_part_put(names, statement_word_from(line.text, word), statement_word_end(line.text + line.length, word), put,
                   TREE_PART_NAME);
}

// The change of the word `word` where it is the whole name of a thing of a kind of `kinds`. `kind` is the kind of a
// constraint, REDDO2D_NONE for each. The answer is the place of that thing, REDDO2D_NONE for none
static unsigned int names_word_kinded(TreeNames *names, StatementLine line, StatementWord word, unsigned int kinds,
                                      unsigned int kind)
{
    const unsigned int scopes =
        (kind != REDDO2D_NONE) ? REDDO2D_SCOPE_BIT(REDDO2D_SCOPE_CONSTRAINT(kind)) : names_scopes(kinds);
    char name[REDDO2D_CHAIN_BYTES];
    const unsigned int place =
        (statement_name_set(name, word) == REDDO2D_READ)
            ? EMBED_CALL(reddo2d_skeleton.found, Reddo2dSkeletonCfg, .skeleton_read = names->args->skeleton_read,
                         .name = name, .scopes = scopes)
            : REDDO2D_NONE;
    if ((place == REDDO2D_NONE) || (((kinds >> REDDO2D_SKELETON_KIND(place)) & 1u) == 0u))
    {
        return REDDO2D_NONE;
    }
    names_word_put(names, line, word, tree_names_new(names, place));
    return place;
}

// the same for a thing of each kind of `kinds`
static unsigned int names_word_named(TreeNames *names, StatementLine line, StatementWord word, unsigned int kinds)
{
    return names_word_kinded(names, line, word, kinds, REDDO2D_NONE);
}

// the change of the word `word` where it is an attachment of the `slot` `slot`
static void names_word_attached(TreeNames *names, StatementLine line, StatementWord word, unsigned int slot)
{
    char name[REDDO2D_CHAIN_BYTES];
    if (statement_name_set(name, word) == REDDO2D_READ)
    {
        names_word_put(names, line, word, names_attachment_found(names, slot, name));
    }
}

// The change of the word `word`, the chain of the attachment whose statement is the line `number`: that of its `slot`,
// a dot and its name. The answer is the place of the attachment, REDDO2D_NONE for none
static unsigned int names_word_chained(TreeNames *names, StatementLine line, StatementWord word, unsigned int number)
{
    const Reddo2dSkeleton *const skeleton = names->args->skeleton_read;
    unsigned int at = 0u;
    while ((at < skeleton->count.attachments) && (skeleton->attachments[at].line != number))
    {
        at += 1u;
    }
    if (at == skeleton->count.attachments)
    {
        return REDDO2D_NONE;
    }
    const Reddo2dAttachment *const one = &skeleton->attachments[at];
    const char *const given = names->attachment[at];
    if ((given != EMBED_NULL) || !tree_names_same(names->slot[one->slot], skeleton->slots[one->slot].name))
    {
        names->fits = tree_names_chain_put(names->slot[one->slot], (given != EMBED_NULL) ? given : one->name,
                                           names->line.chain) &&
                      names->fits;
        names_word_put(names, line, word, names->line.chain);
        names->line.own = REDDO2D_NODE_ATTACHMENT;
    }
    return at;
}

// The changes of the statement of an attachment, whose line is `number`. An attachment under a placeholder keeps its
// image where the placeholder takes a new name. One of the skin `default` keeps it where `keeps` is 1
static void names_attachment_put(TreeNames *names, StatementLine line, unsigned int number, const StatementWord *words,
                                 unsigned int count)
{
    const Reddo2dSkeleton *const skeleton = names->args->skeleton_read;
    const unsigned int at = names_word_chained(names, line, words[1], number);
    if (at == REDDO2D_NONE)
    {
        return;
    }
    const Reddo2dAttachment *const one = &skeleton->attachments[at];
    const int drawn = ((one->type == REDDO2D_ATTACHMENT_REGION) && (one->shapes == 0u)) ||
                      (one->type == REDDO2D_ATTACHMENT_MESH) || (one->type == REDDO2D_ATTACHMENT_LINKEDMESH);
    const int keeps = names->keeps || !tree_names_same(skeleton->skins[one->skin].name, "default");
    const int renamed = names->attachment[at] != EMBED_NULL;
    int pathed = 0;
    // each key of an attachment has one value
    for (unsigned int key = 3u; (key + 1u) < count; key += 2u)
    {
        // the last `slot` of a clip, or the `slot` of the parent of a linked mesh
        if (statement_word_is(words[key], "end") || statement_word_is(words[key], "slot"))
        {
            (void)names_word_named(names, line, words[key + 1u], 1u << REDDO2D_SKELETON_SLOT);
        }
        else if (statement_word_is(words[key], "parent"))
        {
            names_word_put(names, line, words[key + 1u],
                           (one->parent != REDDO2D_NONE) ? names->attachment[one->parent] : EMBED_NULL);
        }
        else if (statement_word_is(words[key], "skin"))
        {
            (void)names_word_named(names, line, words[key + 1u], 1u << REDDO2D_SKELETON_SKIN);
        }
        else if (statement_word_is(words[key], "path"))
        {
            pathed = 1;
            const char *const end = line.text + line.length;
            const char *const gone = (renamed && drawn && !keeps) ? "" : EMBED_NULL;
            names_word_put(names, line, words[key + 1u], names->path[at]);
            names_part_put(names, statement_word_end(end, words[key - 1u]), statement_word_end(end, words[key + 1u]),
                           (names->path[at] == EMBED_NULL) ? gone : EMBED_NULL, TREE_PART_TEXT);
        }
    }
    const char *const added =
        (names->path[at] != EMBED_NULL) ? names->path[at] : ((renamed && drawn && keeps) ? one->name : EMBED_NULL);
    if (!pathed && (added != EMBED_NULL))
    {
        VerbaLinea made = mmgr_line_over(names->line.path, EMBED_SIZEOF(names->line.path));
        mmgr_line_put(&made, " path ");
        statement_name_put(&made, added);
        names->fits = (mmgr_line_finish(&made) != EMBED_FALSE) && names->fits;
        names_part_put(names, line.text + line.length, line.text + line.length, names->line.path, TREE_PART_TEXT);
    }
}

// The changes of the statement of a constraint. Its keys have one value each, but the list of its bones
static void names_constraint_put(TreeNames *names, StatementLine line, const StatementWord *words, unsigned int count)
{
    const unsigned int place = names_word_kinded(names, line, words[1], REDDO2D_SCOPE_BIT(REDDO2D_SKELETON_CONSTRAINT),
                                                 skeleton_constraint_kind(words[0]));
    if (place == REDDO2D_NONE)
    {
        return;
    }
    names->line.own = (names->line.count != 0u) ? REDDO2D_SKELETON_CONSTRAINT : 0u;
    names->line.place = REDDO2D_SKELETON_INDEX(place);
    const unsigned int links = names->args->skeleton_read->constraints[REDDO2D_SKELETON_INDEX(place)].links;
    for (unsigned int at = 2u; at < count;)
    {
        const int listed = statement_word_is(words[at], "bones") || statement_word_is(words[at], "bone");
        const unsigned int values = listed ? links : 1u;
        const int animated = statement_word_is(words[at], "animation");
        const int naming = listed || animated || statement_word_is(words[at], "target");
        for (unsigned int value = 1u; naming && (value <= values) && ((at + value) < count); value += 1u)
        {
            (void)names_word_named(
                names, line, words[at + value],
                animated ? REDDO2D_SCOPE_BIT(REDDO2D_SKELETON_ANIMATION)
                         : (REDDO2D_SCOPE_BIT(REDDO2D_SKELETON_BONE) | REDDO2D_SCOPE_BIT(REDDO2D_SKELETON_SLOT)));
        }
        at += values + 1u;
    }
}

// the changes of the names in the lists of a skin
static void names_skin_put(TreeNames *names, StatementLine line, const StatementWord *words, unsigned int count)
{
    static const char *const s_keys[] = {"bones", "ik", "transform", "path", "physics", "slider"};
    (void)names_word_named(names, line, words[1], 1u << REDDO2D_SKELETON_SKIN);
    unsigned int kind = REDDO2D_NONE;
    for (unsigned int at = 2u; at < count; at += 1u)
    {
        int key = 0;
        for (unsigned int each = 0u; each < (unsigned int)(EMBED_SIZEOF(s_keys) / EMBED_SIZEOF(s_keys[0])); each += 1u)
        {
            key = key || statement_word_is(words[at], s_keys[each]);
        }
        kind = key ? skeleton_constraint_kind(words[at]) : kind;
        if (!key)
        {
            const unsigned int named = (kind != REDDO2D_NONE) ? REDDO2D_SKELETON_CONSTRAINT : REDDO2D_SKELETON_BONE;
            (void)names_word_kinded(names, line, words[at], REDDO2D_SCOPE_BIT(named), kind);
        }
    }
}

// The changes of a key: its chain, and the attachment and the skin that a key of an attachment names in its brackets
static void names_key_put(TreeNames *names, StatementLine line)
{
    const Reddo2dSkeleton *const skeleton = names->args->skeleton_read;
    SkeletonKeyLine own;
    const unsigned int place = (skeleton_key_line(line.text, line.length, &own) == REDDO2D_READ)
                                   ? skeleton_key_target(skeleton, &own)
                                   : REDDO2D_NONE;
    if (place == REDDO2D_NONE)
    {
        return;
    }
    const char *const front = tree_names_new(names, place);
    const unsigned int index = REDDO2D_SKELETON_INDEX(place);
    const int shared = (REDDO2D_SKELETON_KIND(place) == REDDO2D_SKELETON_CONSTRAINT) && (names->shared[index] != 0u);
    if ((front != EMBED_NULL) || shared)
    {
        VerbaLinea made = mmgr_line_over(names->line.path, EMBED_SIZEOF(names->line.path));
        mmgr_line_put(&made, shared ? skeleton_constraint_word(skeleton->constraints[index].kind) : "");
        mmgr_line_put(&made, shared ? " " : "");
        statement_name_put(&made, (front != EMBED_NULL) ? front : own.name);
        names->fits = (mmgr_line_finish(&made) != EMBED_FALSE) && names->fits;
        names_part_put(names, line.text, own.end, names->line.path, TREE_PART_TEXT);
    }
    names->line.own = (front != EMBED_NULL) ? REDDO2D_SKELETON_KIND(place) : 0u;
    const char *const open = EMBED_CALL(cellul.chr, CatenaFinitaCfg, .src = own.verb, .cap = own.rest, .byte = '(');
    // the bracket lies inside the line, which is under REDDO2D_STATEMENT bytes
    const StatementWord verb = {.text = own.verb,
                                .length = (open != EMBED_NULL) ? (unsigned int)(open - own.verb) : 0u};
    const int shows = statement_word_is(verb, "attachment");
    if (!shows && !statement_word_is(verb, "deform") && !statement_word_is(verb, "sequence"))
    {
        return;
    }
    const unsigned int rest = (unsigned int)((line.text + line.length) - open) - 1u;
    const char *const close = EMBED_CALL(cellul.chr_last, CatenaFinitaCfg, .src = open + 1, .cap = rest, .byte = ')');
    StatementWord words[REDDO2D_WORDS];
    unsigned int count = 0u;
    // the bracket that closes lies inside the line too
    if ((close == EMBED_NULL) ||
        (statement_words_split(open + 1, (unsigned int)(close - open - 1), words, &count) != REDDO2D_READ))
    {
        return;
    }
    if (count == 0u)
    {
        return;
    }
    const unsigned int slot = index;
    const int skinned = (count > 2u) && statement_word_is(words[1], "skin");
    char attachment[REDDO2D_CHAIN_BYTES];
    char skin[REDDO2D_CHAIN_BYTES] = "default";
    if (shows || (statement_name_set(attachment, words[0]) != REDDO2D_READ) ||
        (skinned && (statement_name_set(skin, words[2]) != REDDO2D_READ)))
    {
        names_word_attached(names, line, words[0], slot);
        return;
    }
    // a key of `deform` or of `sequence` names the attachment of one skin
    const unsigned int owner = EMBED_CALL(reddo2d_skeleton.found, Reddo2dSkeletonCfg, .skeleton_read = skeleton,
                                          .name = skin, .scopes = REDDO2D_SCOPE_BIT(REDDO2D_SCOPE_SKIN));
    const unsigned int found = EMBED_CALL(reddo2d_skeleton.attachment, Reddo2dSkeletonCfg, .skeleton_read = skeleton,
                                          .skin = REDDO2D_SKELETON_INDEX(owner), .slot = slot, .name = attachment);
    const char *const given = (found != REDDO2D_NONE) ? names->attachment[found] : EMBED_NULL;
    names->line.held = given != EMBED_NULL;
    names_word_put(names, line, words[0], given);
    if (skinned)
    {
        (void)names_word_named(names, line, words[2], 1u << REDDO2D_SKELETON_SKIN);
    }
}

// the changes of the line `line` of the number `number` outside the animations
static void names_statement_put(TreeNames *names, StatementLine line, unsigned int number)
{
    static const struct
    {
        const char *word;
        unsigned int kinds;
    } s_named[] = {{"bone", 1u << REDDO2D_SKELETON_BONE},
                   {"bind", 1u << REDDO2D_SKELETON_BONE},
                   {"slot", 1u << REDDO2D_SKELETON_SLOT},
                   {"event", 1u << REDDO2D_SKELETON_EVENT},
                   {"animation", 1u << REDDO2D_SKELETON_ANIMATION}};
    StatementWord words[REDDO2D_WORDS];
    unsigned int count = 0u;
    if ((statement_words_split(line.text, line.length, words, &count) != REDDO2D_READ) || (count < 2u))
    {
        return;
    }
    unsigned int place = REDDO2D_NONE;
    for (unsigned int at = 0u; at < (unsigned int)(EMBED_SIZEOF(s_named) / EMBED_SIZEOF(s_named[0])); at += 1u)
    {
        place = statement_word_is(words[0], s_named[at].word)
                    ? names_word_named(names, line, words[1], s_named[at].kinds)
                    : place;
    }
    // a `bind` is a line of an attachment, and it copies with that
    const int owns = (names->line.count != 0u) && !statement_word_is(words[0], "bind");
    names->line.own = owns ? REDDO2D_SKELETON_KIND(place) : 0u;
    names->line.place = owns ? REDDO2D_SKELETON_INDEX(place) : 0u;
    if ((place != REDDO2D_NONE) && (REDDO2D_SKELETON_KIND(place) == REDDO2D_SKELETON_SLOT))
    {
        // each key of a `slot` has one value
        for (unsigned int key = 2u; (key + 1u) < count; key += 2u)
        {
            if (statement_word_is(words[key], "attachment"))
            {
                names_word_attached(names, line, words[key + 1u], REDDO2D_SKELETON_INDEX(place));
            }
        }
    }
    else if (statement_word_is(words[0], "attachment"))
    {
        names_attachment_put(names, line, number, words, count);
    }
    else if (statement_word_is(words[0], "placeholder"))
    {
        (void)names_word_chained(names, line, words[1], number);
    }
    else if (statement_word_is(words[0], "skin"))
    {
        names_skin_put(names, line, words, count);
    }
    else if (statement_word_is(words[0], "vertices"))
    {
        // a number is no bone, and each other word is a bone of the weights
        for (unsigned int at = 1u; at < count; at += 1u)
        {
            double number_read = 0.0;
            if (statement_number(words[at], &number_read) != REDDO2D_READ)
            {
                (void)names_word_named(names, line, words[at], 1u << REDDO2D_SKELETON_BONE);
            }
        }
    }
    else if (statement_word_is(words[0], "ik") || statement_word_is(words[0], "transform") ||
             statement_word_is(words[0], "path") || statement_word_is(words[0], "physics") ||
             statement_word_is(words[0], "slider"))
    {
        names_constraint_put(names, line, words, count);
    }
}

// the changes of a line of an animation: an event, a key of a folder of the draw order, or a key with a chain
static void names_animated_put(TreeNames *names, StatementLine line)
{
    const int foldered = statement_begins(line, "draworder");
    if (!foldered && !statement_begins(line, "event"))
    {
        names_key_put(names, line);
        return;
    }
    StatementWord words[REDDO2D_WORDS];
    unsigned int count = 0u;
    if ((statement_words_split(line.text, line.length, words, &count) == REDDO2D_READ) && (count > 1u))
    {
        // an event has its name in the first word, and a key of a folder has the slots of the folder
        const unsigned int named = foldered ? count : 2u;
        const unsigned int kinds = foldered ? (1u << REDDO2D_SKELETON_SLOT) : (1u << REDDO2D_SKELETON_EVENT);
        for (unsigned int at = 1u; at < named; at += 1u)
        {
            (void)names_word_named(names, line, words[at], kinds);
        }
    }
}

void tree_names_taken(TreeNames *names, StatementLine line, unsigned int number, int animated)
{
    names->line.count = 0u;
    names->line.own = 0u;
    names->line.held = 0;
    if ((line.length == 0u) || (line.text[0] == ';'))
    {
        return;
    }
    if (animated)
    {
        names_animated_put(names, line);
    }
    else
    {
        names_statement_put(names, line, number);
    }
}

void tree_names_line_put(const TreeNames *names, StatementLine line)
{
    VerbaLinea *const out = names->args->out;
    // the blanks before a statement stay with it
    const char *at = names->args->text + line.at;
    for (unsigned int part = 0u; part < names->line.count; part += 1u)
    {
        const TreePart *const one = &names->line.part[part];
        (void)mmgr_line_put_n(out, at, (embed_word)(one->from - at));
        (void)mmgr_line_put_n(out, " ", (one->how == TREE_PART_ADDED) ? 1u : 0u);
        if (one->how == TREE_PART_TEXT)
        {
            mmgr_line_put(out, one->put);
        }
        else
        {
            statement_name_put(out, one->put);
        }
        at = one->to;
    }
    (void)mmgr_line_put_n(out, at, (embed_word)(line.text + line.length - at));
    mmgr_line_ch(out, '\n');
}

// the bit of the index of a copy among the names of a check
#define NAMES_COPY 0x800000u

// The names of a check. `names` has those of the edit, and `named` is the skeleton with the names after it alone.
// `copy` is the bit of the copies, 0 for new names that take the place of the old ones
typedef struct
{
    const TreeNames *names;
    Reddo2dSkeleton named;
    unsigned int copy;
} NamesCheck;

// the count of the things of the kind `kind`
static unsigned int names_count(const Reddo2dSkeleton *skeleton, unsigned int kind)
{
    const Reddo2dSkeletonCounts *const count = &skeleton->count;
    const unsigned int counts[REDDO2D_NODE_ATTACHMENT] = {
        0u, count->bones, count->slots, count->constraints, count->events, count->skins, count->animations};
    return counts[kind];
}

// the name of the thing `at` of the kind `kind` before the edit
static const char *names_before(const Reddo2dSkeleton *skeleton, unsigned int kind, unsigned int at)
{
    switch (kind)
    {
    case REDDO2D_SKELETON_BONE:
        return skeleton->bones[at].name;
    case REDDO2D_SKELETON_SLOT:
        return skeleton->slots[at].name;
    case REDDO2D_SKELETON_CONSTRAINT:
        return skeleton->constraints[at].name;
    case REDDO2D_SKELETON_EVENT:
        return skeleton->events[at].name;
    case REDDO2D_SKELETON_SKIN:
        return skeleton->skins[at].name;
    default:
        return skeleton->animations[at].name;
    }
}

const char *tree_names_after(const TreeNames *names, unsigned int kind, unsigned int at)
{
    const char *const given = tree_names_new(names, REDDO2D_SKELETON_PLACE(kind, at));
    return (given != EMBED_NULL) ? given : names_before(names->args->skeleton_read, kind, at);
}

const char *tree_names_attachment_after(const TreeNames *names, unsigned int at)
{
    return (names->attachment[at] != EMBED_NULL) ? names->attachment[at]
                                                 : names->args->skeleton_read->attachments[at].name;
}

// the name `name` of the thing at `place` put after the names of `check`
static void names_key_added(NamesCheck *check, const char *name, unsigned int place)
{
    Reddo2dNameKey *const key = &check->named.names[check->named.count.names];
    EMBED_CALL(memor.set, MemoriaCfg, .dst = key, .val = 0, .bytes = EMBED_SIZEOF(*key));
    EMBED_CALL(cellul.copy, CatenaFinitaCfg, .dst = key->name, .src = name, .cap = REDDO2D_CHAIN_BYTES);
    key->place = place;
    // a copy has the scope of its source
    key->scope = skeleton_scope(check->names->args->skeleton_read, place & ~NAMES_COPY);
    check->named.count.names += 1u;
}

// The names after the edit into the table of `check`, which has room for them. 1, or 0 where a table of the skeleton
// has no room for the copies
static int names_keys_made(NamesCheck *check)
{
    static const unsigned int s_most[REDDO2D_NODE_ATTACHMENT] = {
        0u, REDDO2D_BONES, REDDO2D_SLOTS, REDDO2D_CONSTRAINTS, REDDO2D_EVENTS, REDDO2D_SKINS, REDDO2D_ANIMATIONS};
    const Reddo2dSkeleton *const skeleton = check->names->args->skeleton_read;
    int fits = 1;
    for (unsigned int kind = REDDO2D_SKELETON_BONE; kind < REDDO2D_NODE_ATTACHMENT; kind += 1u)
    {
        const unsigned int first = check->named.count.names;
        const unsigned int count = names_count(skeleton, kind);
        for (unsigned int at = 0u; at < count; at += 1u)
        {
            const unsigned int place = REDDO2D_SKELETON_PLACE(kind, at);
            const char *const given = tree_names_new(check->names, place);
            if ((given == EMBED_NULL) || (check->copy != 0u))
            {
                names_key_added(check, names_before(skeleton, kind, at), place);
            }
            if (given != EMBED_NULL)
            {
                names_key_added(check, given, place | check->copy);
            }
        }
        fits = fits && ((check->named.count.names - first) <= s_most[kind]);
    }
    return fits;
}

// Whether the name `name` finds the thing at `place` of the kind `kind` as its parent among the names of `check`
static int names_fronted(const NamesCheck *check, const char *name, unsigned int kind, unsigned int place)
{
    unsigned int cut = 0u;
    return skeleton_front(&check->named, name, kind, &cut) == place;
}

// Whether the thing at `place` finds its parent at `parent` of the kind `kind`. A thing with a copy finds it for both.
// The copy goes to the copy of the parent where the parent has one
static int names_parent_kept(const NamesCheck *check, unsigned int place, unsigned int kind, unsigned int parent)
{
    const char *const given = tree_names_new(check->names, place);
    const char *const before =
        names_before(check->names->args->skeleton_read, REDDO2D_SKELETON_KIND(place), REDDO2D_SKELETON_INDEX(place));
    const int moved = (parent != REDDO2D_NONE) && (tree_names_new(check->names, parent) != EMBED_NULL);
    const int stays = (given == EMBED_NULL) || (check->copy != 0u);
    return (!stays || names_fronted(check, before, kind, parent)) &&
           ((given == EMBED_NULL) || names_fronted(check, given, kind, moved ? (parent | check->copy) : parent));
}

// the same for the attachment `at` and its `slot`
static int names_slot_kept(const NamesCheck *check, unsigned int at)
{
    const TreeNames *const names = check->names;
    const Reddo2dAttachment *const attachment = &names->args->skeleton_read->attachments[at];
    const unsigned int slot = REDDO2D_SKELETON_PLACE(REDDO2D_SKELETON_SLOT, attachment->slot);
    const char *const given = tree_names_new(names, slot);
    const int changes = (given != EMBED_NULL) || (names->attachment[at] != EMBED_NULL);
    char chain[REDDO2D_CHAIN_BYTES];
    const int stays = !changes || (check->copy != 0u);
    const int before = !stays || (tree_names_chain_put(names->args->skeleton_read->slots[attachment->slot].name,
                                                       attachment->name, chain) &&
                                  names_fronted(check, chain, REDDO2D_SKELETON_SLOT, slot));
    return before &&
           (!changes ||
            (tree_names_chain_put(tree_names_after(names, REDDO2D_SKELETON_SLOT, attachment->slot),
                                  tree_names_attachment_after(names, at), chain) &&
             names_fronted(check, chain, REDDO2D_SKELETON_SLOT, (given != EMBED_NULL) ? (slot | check->copy) : slot)));
}

// Whether each bone, each `slot` and each attachment finds its parent among the names of `check`. 0 too where the
// attachments with their copies pass their table
static int names_parents_kept(const NamesCheck *check)
{
    const TreeNames *const names = check->names;
    const Reddo2dSkeleton *const skeleton = names->args->skeleton_read;
    int kept = 1;
    for (unsigned int at = 0u; kept && (at < skeleton->count.bones); at += 1u)
    {
        const unsigned int parent = (names->moved[at] != EMBED_NULL) ? names->args->parent : skeleton->bones[at].parent;
        const unsigned int place =
            (parent != REDDO2D_NONE) ? REDDO2D_SKELETON_PLACE(REDDO2D_SKELETON_BONE, parent) : REDDO2D_NONE;
        kept =
            names_parent_kept(check, REDDO2D_SKELETON_PLACE(REDDO2D_SKELETON_BONE, at), REDDO2D_SKELETON_BONE, place);
    }
    for (unsigned int at = 0u; kept && (at < skeleton->count.slots); at += 1u)
    {
        const unsigned int bone =
            (names->moved[REDDO2D_BONES + at] != EMBED_NULL) ? names->args->parent : skeleton->slots[at].bone;
        kept = names_parent_kept(check, REDDO2D_SKELETON_PLACE(REDDO2D_SKELETON_SLOT, at), REDDO2D_SKELETON_BONE,
                                 REDDO2D_SKELETON_PLACE(REDDO2D_SKELETON_BONE, bone));
    }
    unsigned int attachments = skeleton->count.attachments;
    for (unsigned int at = 0u; kept && (at < skeleton->count.attachments); at += 1u)
    {
        const unsigned int slot = REDDO2D_SKELETON_PLACE(REDDO2D_SKELETON_SLOT, skeleton->attachments[at].slot);
        const int copied = (check->copy != 0u) &&
                           ((names->attachment[at] != EMBED_NULL) || (tree_names_new(names, slot) != EMBED_NULL));
        attachments += copied ? 1u : 0u;
        kept = names_slot_kept(check, at);
    }
    return kept && (attachments <= REDDO2D_ATTACHMENTS);
}

int tree_names_read(const TreeNames *names, int copies)
{
    const Reddo2dSkeleton *const skeleton = names->args->skeleton_read;
    // each thing has its name, and at most one more for its copy
    const embed_word room = (2u * (embed_word)skeleton->count.names) + 1u;
    NamesCheck check = {.names = names, .named = *skeleton, .copy = copies ? NAMES_COPY : 0u};
    Reddo2dNameKey *const keys =
        g_platform_guard->temporary_buf_alloc(2u * room * EMBED_SIZEOF(Reddo2dNameKey), names->args->owner);
    if (keys == EMBED_NULL)
    {
        return 0;
    }
    check.named.names = keys;
    check.named.count.names = 0u;
    const int reads = names_keys_made(&check) &&
                      (EMBED_CALL(reddo2d_chain.names_sorted, Reddo2dChainCfg, .keys = keys,
                                  .names_count = check.named.count.names, .scratch = keys + room) == 0u) &&
                      names_parents_kept(&check);
    g_platform_guard->buf_release(keys, names->args->owner);
    return reads;
}

int tree_names_chained(TreeNames *names, const char *const *links)
{
    const Reddo2dSkeleton *const skeleton = names->args->skeleton_read;
    int fits = 1;
    // a bone comes after its parent, and thus the parent has its new chain
    for (unsigned int at = 0u; at < skeleton->count.bones; at += 1u)
    {
        const Reddo2dBone *const bone = &skeleton->bones[at];
        const int rooted = bone->parent == REDDO2D_NONE;
        const embed_word front = rooted ? 0u : (tree_names_length(skeleton->bones[bone->parent].name) + 1u);
        const char *const link = (links[at] != EMBED_NULL) ? links[at] : (bone->name + front);
        const char *const moved = names->moved[at];
        fits = tree_names_chain_put((rooted || (moved != EMBED_NULL)) ? EMBED_NULL : names->bone[bone->parent],
                                    (moved != EMBED_NULL) ? moved : link, names->bone[at]) &&
               fits;
    }
    for (unsigned int at = 0u; at < skeleton->count.slots; at += 1u)
    {
        const Reddo2dSlot *const slot = &skeleton->slots[at];
        const char *const given = links[REDDO2D_BONES + at];
        const embed_word front = tree_names_length(skeleton->bones[slot->bone].name) + 1u;
        const char *const link = (given != EMBED_NULL) ? given : (slot->name + front);
        const char *const moved = names->moved[REDDO2D_BONES + at];
        fits = tree_names_chain_put((moved != EMBED_NULL) ? EMBED_NULL : names->bone[slot->bone],
                                    (moved != EMBED_NULL) ? moved : link, names->slot[at]) &&
               fits;
    }
    for (unsigned int at = 0u; at < skeleton->count.constraints; at += 1u)
    {
        const char *const name = skeleton->constraints[at].name;
        const char *const given = links[REDDO2D_BONES + REDDO2D_SLOTS + at];
        embed_word length = 0u;
        const unsigned int place =
            tree_names_front(skeleton, name, (1u << REDDO2D_SKELETON_BONE) | (1u << REDDO2D_SKELETON_SLOT), 0, &length);
        const int free = place == REDDO2D_NONE;
        const unsigned int index = free ? 0u : REDDO2D_SKELETON_INDEX(place);
        const char *const front =
            free ? EMBED_NULL
                 : ((REDDO2D_SKELETON_KIND(place) == REDDO2D_SKELETON_BONE) ? names->bone[index] : names->slot[index]);
        const char *const link = name + (free ? 0u : (length + 1u));
        fits = tree_names_chain_put(front, (given != EMBED_NULL) ? given : link, names->constraint[at]) && fits;
    }
    return fits;
}

// The walk of the span `span` of the text, which writes each line that has an old name. `animated` is 1 where the span
// starts inside of an animation
static void names_walked(void *context, TreeSpan span, int animated)
{
    TreeNames *const names = (TreeNames *)context;
    const Reddo2dEditTreeCfg *const args = names->args;
    unsigned int at = span.at;
    unsigned int number = span.line;
    int inside = animated;
    while (at < args->length)
    {
        const StatementLine line = statement_line(args->text, args->length, at);
        const unsigned int next = edit_text_next(&names->edit, &line);
        const int said = (line.length != 0u) && (line.text[0] != ';');
        tree_names_taken(names, line, number, inside);
        if (names->line.count != 0u)
        {
            tree_names_opened(names, line.at, number, next, number + 1u);
            const int bone = !inside && (names->line.own == REDDO2D_SKELETON_BONE) && (names->bone_put != EMBED_NULL);
            if (bone && (names->moved[names->line.place] != EMBED_NULL))
            {
                names->bone_put(names, line, names->line.place);
            }
            else
            {
                tree_names_line_put(names, line);
            }
        }
        inside = said ? ((inside && !statement_begins(line, "end")) || statement_begins(line, "animation")) : inside;
        at = next;
        number += 1u;
    }
}

int tree_names_foldered(const TreeNames *names, const Reddo2dKey *key)
{
    // the slots are bytes of the name of the key, each below REDDO2D_SLOTS
    const unsigned char *const slots = (const unsigned char *)key->name;
    const unsigned int count = (unsigned int)key->value[REDDO2D_FOLDER_COUNT];
    int renamed = 0;
    for (unsigned int at = 0u; !renamed && (at < count); at += 1u)
    {
        renamed = tree_names_new(names, REDDO2D_SKELETON_PLACE(REDDO2D_SKELETON_SLOT, slots[at])) != EMBED_NULL;
    }
    return renamed;
}

// 1 where the statement of the key `key` has a name that is new. That is the chain of its target, or its attachment
// with the skin
static int names_key_new(const void *context, const Reddo2dKey *key)
{
    const TreeNames *const names = (const TreeNames *)context;
    if (key->timeline == REDDO2D_TIMELINE_FOLDER)
    {
        return tree_names_foldered(names, key);
    }
    const unsigned int slot = REDDO2D_SKELETON_INDEX(key->target);
    const int slotted = REDDO2D_SKELETON_KIND(key->target) == REDDO2D_SKELETON_SLOT;
    const int attached = slotted && (names->slot_named[slot] != 0u);
    const int skinned = REDDO2D_TIMELINE_ATTACHED(key->timeline) && (names->skin[key->skin] != EMBED_NULL);
    const int constrained = REDDO2D_SKELETON_KIND(key->target) == REDDO2D_SKELETON_CONSTRAINT;
    const int shared = constrained && (names->shared[REDDO2D_SKELETON_INDEX(key->target)] != 0u);
    return attached || skinned || shared || (tree_names_new(names, key->target) != EMBED_NULL);
}

// The constraints with the name of a constraint of another kind after the rename. A constraint that had such a name
// before it and keeps its name has the kind in its keys already
static void names_shared_found(TreeNames *names)
{
    const Reddo2dSkeleton *const skeleton = names->args->skeleton_read;
    for (unsigned int at = 0u; at < skeleton->count.constraints; at += 1u)
    {
        const char *const name = tree_names_after(names, REDDO2D_SKELETON_CONSTRAINT, at);
        int shared = 0;
        for (unsigned int other = 0u; !shared && (other < skeleton->count.constraints); other += 1u)
        {
            shared = (skeleton->constraints[other].kind != skeleton->constraints[at].kind) &&
                     tree_names_same(tree_names_after(names, REDDO2D_SKELETON_CONSTRAINT, other), name);
        }
        const int kept =
            (tree_names_new(names, REDDO2D_SKELETON_PLACE(REDDO2D_SKELETON_CONSTRAINT, at)) == EMBED_NULL) &&
            skeleton_constraint_shared(skeleton, at);
        names->shared[at] = (shared && !kept) ? 1u : 0u;
    }
}

int tree_names_renamed(TreeNames *names)
{
    const Reddo2dEditTreeCfg *const args = names->args;
    names_shared_found(names);
    return tree_names_read(names, 0) &&
           tree_names_walked(
               &(TreeNamesWalk){.names = names, .context = names, .keyed = names_key_new, .walked = names_walked}) &&
           names->begun && names->fits && tree_piece_ended(args, &names->piece) &&
           (mmgr_line_ok(args->out) != EMBED_FALSE);
}
