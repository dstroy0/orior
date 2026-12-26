// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// edit_tree_names.c: new names of the things of a skeleton, put into each statement that has an old one. Rename and
// Duplicate of the tree of Spine use it. Rename puts the new statement in the place of the old one, and Duplicate puts
// it after the old one.
//
// Duplicate reads the new text once, and it refuses a text that does not read
#include "edit_tree_internal.h"

#include "cellularum_laboro/cellularum_laboro.h"
#include "memoria_operor/memoria_operor.h"

TreeNames *tree_names_begun(const Reddo2dEditTreeCfg *args)
{
    TreeNames *const names = (TreeNames *)g_platform_guard->temporary_buf_alloc(sizeof(TreeNames), args->owner);
    if (names != NULL)
    {
        EMBED_CALL(memor.set, MemoriaCfg, .dst = names, .val = 0, .bytes = sizeof(*names));
        names->own = *args;
        names->args = &names->own;
        names->edit = (Reddo2dEditCfg){.skeleton_read = args->skeleton_read,
                                       .text = args->text,
                                       .length = args->length,
                                       .out = args->out,
                                       .owner = args->owner};
        names->fits = 1;
    }
    return names;
}

void tree_names_spanned(TreeNames *names, const char *text, unsigned int end)
{
    names->own.text = text;
    names->own.length = end;
    names->edit.text = text;
    names->edit.length = end;
}

int tree_piece_ended(const Reddo2dEditTreeCfg *args, Reddo2dSkeletonPiece *piece)
{
    piece->bytes = args->out->at - piece->from;
    return (args->pieces_out == NULL) || platform_array_appended(args->pieces_out, piece);
}

void tree_names_opened(TreeNames *names, unsigned int at, unsigned int line, unsigned int to, unsigned int next)
{
    const Reddo2dEditTreeCfg *const args = names->args;
    if (names->begun)
    {
        names->fits = (names->copies || tree_piece_ended(args, &names->piece)) && names->fits;
        // the pieces of a run of lines alone have no text between them
        edit_text_put(&names->edit, (args->lines != NULL) ? at : names->put, at);
    }
    else
    {
        args->places_out[0] = line;
    }
    args->places_out[1] = (to < args->length) ? next : 0u;
    names->begun = 1;
    names->put = to;
    names->piece =
        names->copies ? names->piece : (Reddo2dSkeletonPiece){.line = line, .out = next - line, .from = args->out->at};
}

int tree_names_same(const char *one, const char *other)
{
    return EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = one, .other = other, .cap = REDDO2D_CHAIN_BYTES) !=
           EMBED_FALSE;
}

size_t tree_names_length(const char *name)
{
    return cellul.len(&(CatenaFinitaCfg){.src = name, .cap = REDDO2D_CHAIN_BYTES});
}

unsigned int tree_names_front(const Reddo2dSkeleton *skeleton, const char *name, unsigned int kinds, int whole,
                              size_t *length_out)
{
    char front[REDDO2D_CHAIN_BYTES];
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = front, .src = name, .bytes = REDDO2D_CHAIN_BYTES);
    front[REDDO2D_CHAIN_BYTES - 1u] = '\0';
    size_t length = tree_names_length(front);
    int asks = whole;
    unsigned int found = REDDO2D_NONE;
    while ((found == REDDO2D_NONE) && (length != 0u))
    {
        const unsigned int place =
            asks ? EMBED_CALL(reddo2d_skeleton.found, Reddo2dSkeletonCfg, .skeleton_read = skeleton, .name = front)
                 : REDDO2D_NONE;
        const unsigned int kind = (place != REDDO2D_NONE) ? REDDO2D_SKELETON_KIND(place) : 0u;
        found = (((kinds >> kind) & 1u) != 0u) ? place : REDDO2D_NONE;
        *length_out = length;
        const char *const dot = EMBED_CALL(cellul.chr_last, CatenaFinitaCfg, .src = front, .cap = length, .byte = '.');
        length = (dot != NULL) ? (size_t)(dot - front) : 0u;
        front[length] = '\0';
        asks = 1;
    }
    return found;
}

int tree_names_chain_put(const char *front, const char *link, char *chain)
{
    VerbaLinea made = mmgr_line_over(chain, REDDO2D_CHAIN_BYTES);
    if (front != NULL)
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
        return tree_names_same(names->bone[at], skeleton->bones[at].name) ? NULL : names->bone[at];
    case REDDO2D_SKELETON_SLOT:
        return tree_names_same(names->slot[at], skeleton->slots[at].name) ? NULL : names->slot[at];
    case REDDO2D_SKELETON_CONSTRAINT:
        return tree_names_same(names->constraint[at], skeleton->constraints[at].name) ? NULL : names->constraint[at];
    case REDDO2D_SKELETON_EVENT:
        return names->event[at];
    case REDDO2D_SKELETON_SKIN:
        return names->skin[at];
    default:
        return names->animation[at];
    }
}

// the new name of the attachment `name` of the `slot` `slot`, NULL where it stays
static const char *names_attachment_found(const TreeNames *names, unsigned int slot, const char *name)
{
    const Reddo2dSkeleton *const skeleton = names->args->skeleton_read;
    const unsigned int count = (names->slot_named[slot] != 0u) ? skeleton->count.attachments : 0u;
    const char *found = NULL;
    for (unsigned int at = 0u; (found == NULL) && (at < count); at += 1u)
    {
        const Reddo2dAttachment *const one = &skeleton->attachments[at];
        found = ((names->attachment[at] != NULL) && (one->slot == slot) && tree_names_same(one->name, name))
                    ? names->attachment[at]
                    : NULL;
    }
    return found;
}

// the change of the bytes from `from` to `to` after the others of the line. A `put` of NULL gives no change
static void names_part_put(TreeNames *names, const char *from, const char *to, const char *put, unsigned int how)
{
    TreeLine *const line = &names->line;
    if ((put != NULL) && (line->count < TREE_PARTS))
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

// The change of the word `word` where it is the whole name of a thing of a kind of `kinds`. The answer is the place of
// that thing, REDDO2D_NONE for none
static unsigned int names_word_named(TreeNames *names, StatementLine line, StatementWord word, unsigned int kinds)
{
    char name[REDDO2D_CHAIN_BYTES];
    const unsigned int place = (statement_name_set(name, word) == REDDO2D_READ)
                                   ? EMBED_CALL(reddo2d_skeleton.found, Reddo2dSkeletonCfg,
                                                .skeleton_read = names->args->skeleton_read, .name = name)
                                   : REDDO2D_NONE;
    if ((place == REDDO2D_NONE) || (((kinds >> REDDO2D_SKELETON_KIND(place)) & 1u) == 0u))
    {
        return REDDO2D_NONE;
    }
    names_word_put(names, line, word, tree_names_new(names, place));
    return place;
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
    if ((given != NULL) || !tree_names_same(names->slot[one->slot], skeleton->slots[one->slot].name))
    {
        names->fits =
            tree_names_chain_put(names->slot[one->slot], (given != NULL) ? given : one->name, names->line.chain) &&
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
    const int renamed = names->attachment[at] != NULL;
    int pathed = 0;
    // each key of an attachment has one value
    for (unsigned int key = 3u; (key + 1u) < count; key += 2u)
    {
        if (statement_word_is(words[key], "end"))
        {
            (void)names_word_named(names, line, words[key + 1u], 1u << REDDO2D_SKELETON_SLOT);
        }
        else if (statement_word_is(words[key], "parent"))
        {
            names_word_put(names, line, words[key + 1u],
                           (one->parent != REDDO2D_NONE) ? names->attachment[one->parent] : NULL);
        }
        else if (statement_word_is(words[key], "skin"))
        {
            (void)names_word_named(names, line, words[key + 1u], 1u << REDDO2D_SKELETON_SKIN);
        }
        else if (statement_word_is(words[key], "path"))
        {
            pathed = 1;
            const char *const end = line.text + line.length;
            const char *const gone = (renamed && drawn && !keeps) ? "" : NULL;
            names_word_put(names, line, words[key + 1u], names->path[at]);
            names_part_put(names, statement_word_end(end, words[key - 1u]), statement_word_end(end, words[key + 1u]),
                           (names->path[at] == NULL) ? gone : NULL, TREE_PART_TEXT);
        }
    }
    const char *const added =
        (names->path[at] != NULL) ? names->path[at] : ((renamed && drawn && keeps) ? one->name : NULL);
    if (!pathed && (added != NULL))
    {
        VerbaLinea made = mmgr_line_over(names->line.path, sizeof(names->line.path));
        mmgr_line_put(&made, " path ");
        statement_name_put(&made, added);
        names->fits = (mmgr_line_finish(&made) != EMBED_FALSE) && names->fits;
        names_part_put(names, line.text + line.length, line.text + line.length, names->line.path, TREE_PART_TEXT);
    }
}

// The changes of the statement of a constraint. Its keys have one value each, but the list of its bones
static void names_constraint_put(TreeNames *names, StatementLine line, const StatementWord *words, unsigned int count)
{
    const unsigned int place = names_word_named(names, line, words[1], 1u << REDDO2D_SKELETON_CONSTRAINT);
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
        const int naming = listed || statement_word_is(words[at], "target");
        for (unsigned int value = 1u; naming && (value <= values) && ((at + value) < count); value += 1u)
        {
            (void)names_word_named(names, line, words[at + value],
                                   (1u << REDDO2D_SKELETON_BONE) | (1u << REDDO2D_SKELETON_SLOT));
        }
        at += values + 1u;
    }
}

// the changes of the names in the lists of a skin
static void names_skin_put(TreeNames *names, StatementLine line, const StatementWord *words, unsigned int count)
{
    static const char *const s_keys[] = {"bones", "ik", "transform", "path", "physics"};
    (void)names_word_named(names, line, words[1], 1u << REDDO2D_SKELETON_SKIN);
    for (unsigned int at = 2u; at < count; at += 1u)
    {
        int key = 0;
        for (unsigned int each = 0u; each < (unsigned int)(sizeof(s_keys) / sizeof(s_keys[0])); each += 1u)
        {
            key = key || statement_word_is(words[at], s_keys[each]);
        }
        if (!key)
        {
            (void)names_word_named(names, line, words[at],
                                   (1u << REDDO2D_SKELETON_BONE) | (1u << REDDO2D_SKELETON_CONSTRAINT));
        }
    }
}

// The changes of a key: its chain, and the attachment and the skin that a key of an attachment names in its brackets
static void names_key_put(TreeNames *names, StatementLine line)
{
    const char *const open = EMBED_CALL(cellul.chr, CatenaFinitaCfg, .src = line.text, .cap = line.length, .byte = '(');
    char name[REDDO2D_CHAIN_BYTES];
    // the bracket lies inside the line, which is under REDDO2D_STATEMENT bytes
    const unsigned int chain = (open != NULL) ? (unsigned int)(open - line.text) : 0u;
    size_t length = 0u;
    if ((chain == 0u) ||
        (statement_name_set(name, (StatementWord){.text = line.text, .length = chain}) != REDDO2D_READ))
    {
        return;
    }
    const unsigned int place = tree_names_front(names->args->skeleton_read, name,
                                                (1u << REDDO2D_SKELETON_BONE) | (1u << REDDO2D_SKELETON_SLOT) |
                                                    (1u << REDDO2D_SKELETON_CONSTRAINT),
                                                1, &length);
    const char *const front = (place != REDDO2D_NONE) ? tree_names_new(names, place) : NULL;
    names_part_put(names, line.text, line.text + length, front, TREE_PART_TEXT);
    names->line.own = (front != NULL) ? REDDO2D_SKELETON_KIND(place) : 0u;
    if ((place == REDDO2D_NONE) || (REDDO2D_SKELETON_KIND(place) != REDDO2D_SKELETON_SLOT) ||
        (!tree_names_same(name + length, ".attachment") && !tree_names_same(name + length, ".deform") &&
         !tree_names_same(name + length, ".sequence")))
    {
        return;
    }
    const unsigned int rest = line.length - chain - 1u;
    const char *const close = EMBED_CALL(cellul.chr, CatenaFinitaCfg, .src = open + 1, .cap = rest, .byte = ')');
    StatementWord words[REDDO2D_WORDS];
    unsigned int count = 0u;
    // the bracket that closes lies inside the line too
    if ((close == NULL) ||
        (statement_words_split(open + 1, (unsigned int)(close - open - 1), words, &count) != REDDO2D_READ))
    {
        return;
    }
    if (count == 0u)
    {
        return;
    }
    const unsigned int slot = REDDO2D_SKELETON_INDEX(place);
    const int skinned = (count > 2u) && statement_word_is(words[1], "skin");
    char attachment[REDDO2D_CHAIN_BYTES];
    char skin[REDDO2D_CHAIN_BYTES] = "default";
    if (tree_names_same(name + length, ".attachment") || (statement_name_set(attachment, words[0]) != REDDO2D_READ) ||
        (skinned && (statement_name_set(skin, words[2]) != REDDO2D_READ)))
    {
        names_word_attached(names, line, words[0], slot);
        return;
    }
    // a key of `deform` or of `sequence` names the attachment of one skin
    const Reddo2dSkeleton *const skeleton = names->args->skeleton_read;
    const unsigned int owner =
        EMBED_CALL(reddo2d_skeleton.found, Reddo2dSkeletonCfg, .skeleton_read = skeleton, .name = skin);
    const unsigned int found = EMBED_CALL(reddo2d_skeleton.attachment, Reddo2dSkeletonCfg, .skeleton_read = skeleton,
                                          .skin = REDDO2D_SKELETON_INDEX(owner), .slot = slot, .name = attachment);
    const char *const given = (found != REDDO2D_NONE) ? names->attachment[found] : NULL;
    names->line.held = given != NULL;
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
    for (unsigned int at = 0u; at < (unsigned int)(sizeof(s_named) / sizeof(s_named[0])); at += 1u)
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
             statement_word_is(words[0], "path") || statement_word_is(words[0], "physics"))
    {
        names_constraint_put(names, line, words, count);
    }
}

// the changes of a line of an animation: an event or a key
static void names_animated_put(TreeNames *names, StatementLine line)
{
    if (!statement_begins(line, "event"))
    {
        names_key_put(names, line);
        return;
    }
    StatementWord words[REDDO2D_WORDS];
    unsigned int count = 0u;
    if ((statement_words_split(line.text, line.length, words, &count) == REDDO2D_READ) && (count > 1u))
    {
        (void)names_word_named(names, line, words[1], 1u << REDDO2D_SKELETON_EVENT);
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
        (void)mmgr_line_put_n(out, at, (size_t)(one->from - at));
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
    (void)mmgr_line_put_n(out, at, (size_t)(line.text + line.length - at));
    mmgr_line_ch(out, '\n');
}

// 1 where the `length` bytes at `text` read as a skeleton
static int names_text_reads(const TreeNames *names, const char *text, unsigned int length)
{
    const CellOwner *const owner = names->args->owner;
    Reddo2dSkeletonCounts counts;
    Reddo2dSkeleton made;
    unsigned int line = 0u;
    if (EMBED_CALL(reddo2d_skeleton.counted, Reddo2dSkeletonCfg, .text = text, .length = length,
                   .counts_out = &counts) != REDDO2D_READ)
    {
        return 0;
    }
    void *const cell = g_platform_guard->temporary_buf_alloc(
        EMBED_CALL(reddo2d_skeleton.bytes, Reddo2dSkeletonCfg, .counts = &counts), owner);
    if (cell == NULL)
    {
        return 0;
    }
    EMBED_CALL(reddo2d_skeleton.laid, Reddo2dSkeletonCfg, .counts = &counts, .cell = cell, .skeleton = &made);
    const int reads = (EMBED_CALL(reddo2d_skeleton.read, Reddo2dSkeletonCfg, .text = text, .length = length,
                                  .skeleton = &made, .owner = owner, .line_out = &line) == REDDO2D_READ);
    g_platform_guard->buf_release(cell, owner);
    return reads;
}

int tree_names_run_reads(const TreeNames *names, size_t first)
{
    const Reddo2dEditTreeCfg *const args = names->args;
    const size_t run = args->out->at - first;
    const size_t bytes = (size_t)args->length + run;
    if ((mmgr_line_ok(args->out) == EMBED_FALSE) || (bytes >= REDDO2D_FILE_BYTES))
    {
        return 0;
    }
    char *const cell = (char *)g_platform_guard->temporary_buf_alloc(bytes + 1u, args->owner);
    if (cell == NULL)
    {
        return 0;
    }
    unsigned int from = 0u;
    for (unsigned int passed = 1u; passed < args->places_out[0]; passed += 1u)
    {
        const StatementLine line = statement_line(args->text, args->length, from);
        from = edit_text_next(&names->edit, &line);
    }
    VerbaLinea text = mmgr_line_over(cell, bytes + 1u);
    (void)mmgr_line_put_n(&text, args->text, from);
    (void)mmgr_line_put_n(&text, args->out->out + first, run);
    (void)mmgr_line_put_n(&text, args->text + names->put, (size_t)args->length - names->put);
    // the text is under REDDO2D_FILE_BYTES
    const unsigned int length = (unsigned int)text.at;
    const int reads = (mmgr_line_finish(&text) != EMBED_FALSE) && names_text_reads(names, cell, length);
    g_platform_guard->buf_release(cell, args->owner);
    return reads;
}
