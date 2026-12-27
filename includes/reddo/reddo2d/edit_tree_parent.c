// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// edit_tree_parent.c: Set Parent of Spine for the bones and the slots of the tree. The chain is the hierarchy, and thus
// each of them takes a new chain. What stands under it goes with it. Rename writes the new chains (edit_tree_names.c),
// and a bone takes new values too, so that it keeps its place in the world.
//
// A bone stands after its parent in the text. Where the new parent stands after a bone, the bone goes after it, and so
// does each child bone that stands before it. That is an edit of its own, before the new names
#include "edit_tree_internal.h"

#include "cellularum_laboro/cellularum_laboro.h"

// the bytes that the new values of a bone add to its statement at most
#define PARENT_ADDS 256u

// 1 where `name` is the chain `front` of `length` bytes, or a chain under it
static int parent_under(const char *name, const char *front, embed_word length)
{
    return (EMBED_CALL(cellul.starts, CatenaFinitaCfg, .src = name, .other = front, .cap = REDDO2D_CHAIN_BYTES) !=
            EMBED_FALSE) &&
           ((name[length] == '\0') || (name[length] == '.'));
}

int edit_chain_vacant(const Reddo2dSkeleton *skeleton, const char *name, const char *from, embed_word from_length)
{
    const embed_word length = cellul.len(&(CatenaFinitaCfg){.src = name, .cap = REDDO2D_CHAIN_BYTES});
    int vacant = 1;
    for (unsigned int at = 0u; vacant && (at < skeleton->count.bones); at += 1u)
    {
        const char *const own = skeleton->bones[at].name;
        vacant = parent_under(own, from, from_length) || !parent_under(own, name, length);
    }
    for (unsigned int at = 0u; vacant && (at < skeleton->count.slots); at += 1u)
    {
        const char *const own = skeleton->slots[at].name;
        vacant = parent_under(own, from, from_length) || !parent_under(own, name, length);
    }
    for (unsigned int at = 0u; vacant && (at < skeleton->count.constraints); at += 1u)
    {
        const char *const own = skeleton->constraints[at].name;
        vacant = parent_under(own, from, from_length) || !parent_under(own, name, length);
    }
    for (unsigned int at = 0u; vacant && (at < skeleton->count.skins); at += 1u)
    {
        vacant = !parent_under(skeleton->skins[at].name, name, length);
    }
    for (unsigned int at = 0u; vacant && (at < skeleton->count.events); at += 1u)
    {
        vacant = !parent_under(skeleton->events[at].name, name, length);
    }
    for (unsigned int at = 0u; vacant && (at < skeleton->count.animations); at += 1u)
    {
        vacant = !parent_under(skeleton->animations[at].name, name, length);
    }
    return vacant;
}

// The new chain of the thing `from` into `made`. It is the last link of its old chain under the new parent, and takes a
// number where another thing has the name. 1, or 0 where it is too long
static int parent_named(const TreeNames *names, const char *from, char *made)
{
    const Reddo2dEditTreeCfg *const args = names->args;
    const Reddo2dSkeleton *const skeleton = args->skeleton_read;
    const embed_word length = tree_names_length(from);
    const char *const dot =
        EMBED_CALL(cellul.chr_last, CatenaFinitaCfg, .src = from, .cap = REDDO2D_CHAIN_BYTES, .byte = '.');
    const char *const link = (dot != EMBED_NULL) ? (dot + 1) : from;
    // Each name of the file and each new one takes at most one of the names that the walk tries. Thus one past their
    // count is free
    const unsigned int most = skeleton->count.names + args->nodes + 1u;
    int vacant = 0;
    int fits = 1;
    for (unsigned int number = 1u; fits && !vacant && (number <= most); number += 1u)
    {
        VerbaLinea line = mmgr_line_over(made, REDDO2D_CHAIN_BYTES);
        mmgr_line_put(&line, skeleton->bones[args->parent].name);
        mmgr_line_put(&line, ".");
        mmgr_line_put(&line, link);
        if (number > 1u)
        {
            mmgr_line_decimal(&line, number, 1u);
        }
        fits = mmgr_line_finish(&line) != EMBED_FALSE;
        vacant = fits && edit_chain_vacant(skeleton, made, from, length);
        for (unsigned int at = 0u; vacant && (at < (REDDO2D_BONES + REDDO2D_SLOTS)); at += 1u)
        {
            vacant = (names->moved[at] == EMBED_NULL) || !tree_names_same(names->moved[at], made);
        }
    }
    return vacant && fits;
}

// The nodes of the arguments that move, each with its new chain in its row of `names_out` and at its place of `moved`.
// 1, or 0 where a node cannot go, a chain is too long or no node moves
static int parent_nodes_named(TreeNames *names)
{
    const Reddo2dEditTreeCfg *const args = names->args;
    const Reddo2dSkeleton *const skeleton = args->skeleton_read;
    unsigned char goes[REDDO2D_BONES] = {0u};
    int fits = args->parent < skeleton->count.bones;
    int moves = 0;
    for (unsigned int node = 0u; fits && (node < args->nodes); node += 1u)
    {
        const unsigned int kind = REDDO2D_SKELETON_KIND(args->nodes_read[node]);
        const unsigned int at = REDDO2D_SKELETON_INDEX(args->nodes_read[node]);
        const int bone = kind == REDDO2D_SKELETON_BONE;
        fits = bone ? ((at < skeleton->count.bones) && (skeleton->bones[at].parent != REDDO2D_NONE))
                    : ((kind == REDDO2D_SKELETON_SLOT) && (at < skeleton->count.slots));
        goes[(fits && bone) ? at : args->parent] |= (fits && bone) ? 1u : 0u;
    }
    // a bone does not go under itself or under a bone of its own
    for (unsigned int at = args->parent; fits && (at != REDDO2D_NONE); at = skeleton->bones[at].parent)
    {
        fits = goes[at] == 0u;
    }
    for (unsigned int node = 0u; fits && (node < args->nodes); node += 1u)
    {
        const unsigned int at = REDDO2D_SKELETON_INDEX(args->nodes_read[node]);
        const int bone = REDDO2D_SKELETON_KIND(args->nodes_read[node]) == REDDO2D_SKELETON_BONE;
        const unsigned int own = bone ? skeleton->bones[at].parent : skeleton->slots[at].bone;
        int stays = own == args->parent;
        for (unsigned int over = own; !stays && (over != REDDO2D_NONE); over = skeleton->bones[over].parent)
        {
            stays = goes[over] != 0u;
        }
        const char **const moved = &names->moved[bone ? at : (REDDO2D_BONES + at)];
        char *const made = args->names_out[node];
        made[0] = '\0';
        if (!stays && (*moved == EMBED_NULL))
        {
            fits = parent_named(names, bone ? skeleton->bones[at].name : skeleton->slots[at].name, made);
            *moved = made;
            moves = 1;
        }
    }
    return fits && moves;
}

// The statement `line` of the bone `bone` onto `out`, with its new values and its new chain
static void parent_bone_put(TreeNames *names, StatementLine line, unsigned int bone)
{
    const Reddo2dEditTreeCfg *const args = names->args;
    const embed_word room = (embed_word)line.length + PARENT_ADDS;
    char *const cell = g_platform_guard->temporary_buf_alloc(room, args->owner);
    Reddo2dPoseValues values;
    const unsigned int changed = edit_bone_carried(args->poses, bone, args->parent, &values);
    VerbaLinea made = mmgr_line_over(cell, (cell != EMBED_NULL) ? room : 0u);
    const int written = (cell != EMBED_NULL) &&
                        EMBED_CALL(reddo2d_edit_written, Reddo2dEditCfg, .text = line.text, .length = line.length,
                                   .values_read = &values, .changed = changed, .out = &made) &&
                        (mmgr_line_finish(&made) != EMBED_FALSE);
    names->fits = names->fits && written;
    if (written)
    {
        const char *const text = args->text;
        // the blanks before the statement stay with it
        (void)mmgr_line_put_n(args->out, text + line.at, (embed_word)(line.text - (text + line.at)));
        // a statement is under REDDO2D_STATEMENT bytes
        const StatementLine valued = statement_line(cell, (unsigned int)made.at, 0u);
        names->own.text = cell;
        tree_names_taken(names, valued, 0u, 0);
        tree_names_line_put(names, valued);
        names->own.text = text;
    }
    if (cell != EMBED_NULL)
    {
        g_platform_guard->buf_release(cell, args->owner);
    }
}

// The bones that go past the new parent into `waits`, a byte for each. Those are the bones that move, and each bone
// under one of them, that stand before the parent. The answer is the line of the first of them, 0 for none
static unsigned int parent_waits_found(const TreeNames *names, unsigned char *waits)
{
    const Reddo2dSkeleton *const skeleton = names->args->skeleton_read;
    const unsigned int line = skeleton->bones[names->args->parent].line;
    unsigned int first = 0u;
    for (unsigned int at = 0u; (at < skeleton->count.bones) && (skeleton->bones[at].line < line); at += 1u)
    {
        const unsigned int own = skeleton->bones[at].parent;
        waits[at] = ((names->moved[at] != EMBED_NULL) || ((own != REDDO2D_NONE) && (waits[own] != 0u))) ? 1u : 0u;
        first = ((first == 0u) && (waits[at] != 0u)) ? skeleton->bones[at].line : first;
    }
    return first;
}

// The lines of the span `span` of `text` onto `out`, and the statements of the bones of `waits` after the others
static void parent_lines_ordered(const Reddo2dEditTreeCfg *args, const char *text, TreeSpan span,
                                 const unsigned char *waits)
{
    const Reddo2dSkeleton *const skeleton = args->skeleton_read;
    for (unsigned int pass = 0u; pass < 2u; pass += 1u)
    {
        unsigned int at = span.at;
        unsigned int bone = 0u;
        for (unsigned int number = span.line; number <= span.last; number += 1u)
        {
            const StatementLine line = statement_line(text, span.end, at);
            // the bones are in the order of their lines
            while ((bone < skeleton->count.bones) && (skeleton->bones[bone].line < number))
            {
                bone += 1u;
            }
            const int late =
                (bone < skeleton->count.bones) && (skeleton->bones[bone].line == number) && (waits[bone] != 0u);
            if (late == (pass != 0u))
            {
                // each line of a span has its line end
                (void)mmgr_line_put_n(args->out, text + at, (embed_word)(line.next - at));
            }
            at = line.next;
        }
    }
}

int reddo2d_edit_tree_ordered(const Reddo2dEditTreeCfg *args)
{
    TreeNames *const names = tree_names_begun(args);
    if (names == EMBED_NULL)
    {
        return 0;
    }
    const char *links[REDDO2D_BONES + REDDO2D_SLOTS + REDDO2D_CONSTRAINTS] = {EMBED_NULL};
    unsigned char waits[REDDO2D_BONES] = {0u};
    // an order that no new names follow is no change
    const int named = parent_nodes_named(names) && tree_names_chained(names, links) && tree_names_read(names, 0);
    const unsigned int first = named ? parent_waits_found(names, waits) : 0u;
    TreeSpan span = {.line = first, .last = named ? args->skeleton_read->bones[args->parent].line : 0u};
    TreeSpans spans = {.span = &span, .count = 1u};
    int ordered = (first != 0u) && tree_spans_read(&names->edit, &spans);
    if (ordered)
    {
        Reddo2dSkeletonPiece piece = {
            .line = first, .out = (span.last - first) + 1u, .from = statement_put_bytes(args->out)};
        parent_lines_ordered(args, spans.text, span, waits);
        g_platform_guard->buf_release(spans.text, args->owner);
        args->places_out[0] = first;
        args->places_out[1] = span.last + 1u;
        ordered = tree_piece_ended(args, &piece) && (mmgr_line_ok(args->out) != EMBED_FALSE);
    }
    g_platform_guard->buf_release(names, args->owner);
    return ordered;
}

int reddo2d_edit_tree_parented(const Reddo2dEditTreeCfg *args)
{
    TreeNames *const names = tree_names_begun(args);
    if (names == EMBED_NULL)
    {
        return 0;
    }
    names->keeps = 1;
    names->bone_put = parent_bone_put;
    const char *links[REDDO2D_BONES + REDDO2D_SLOTS + REDDO2D_CONSTRAINTS] = {EMBED_NULL};
    const int parented = parent_nodes_named(names) && tree_names_chained(names, links) && tree_names_renamed(names);
    g_platform_guard->buf_release(names, args->owner);
    return parented;
}
