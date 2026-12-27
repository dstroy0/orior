// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// edit_slots.c: the workflow of Create in Spine with selected attachments. A new bone goes under its parent, and the
// slots of the attachments go to the new bone. The bone takes the last link of the chain of the first `slot` for its
// name.
//
// The bone of a `slot` is the front of its chain, and thus each `slot` takes a new chain. Rename writes the new chains
// into each statement that names a `slot` (edit_tree_names.c). The slots stay on the parent until the statement of the
// new bone comes in, which is an edit of its own.
//
// The new bone has no transform of its own yet, and the move after this one gives it its place
#include "edit_tree_internal.h"

#include "cellularum_laboro/cellularum_laboro.h"
#include "memoria_operor/memoria_operor.h"

// the last link of the chain `name`
static const char *slots_link(const char *name)
{
    const char *const dot =
        EMBED_CALL(cellul.chr_last, CatenaFinitaCfg, .src = name, .cap = REDDO2D_CHAIN_BYTES, .byte = '.');
    return (dot != EMBED_NULL) ? (dot + 1) : name;
}

// the chain of the link `link` with the number `number` under `front` into `chain`. 1, or 0 where it is too long
static int slots_chain_put(const char *front, const char *link, unsigned int number, char *chain)
{
    VerbaLinea line = mmgr_line_over(chain, REDDO2D_CHAIN_BYTES);
    mmgr_line_put(&line, front);
    mmgr_line_put(&line, ".");
    mmgr_line_put(&line, link);
    if (number > 1u)
    {
        mmgr_line_decimal(&line, number, 1u);
    }
    return mmgr_line_ok(&line) != EMBED_FALSE;
}

// 1 where `name` is `front`, or a chain under it
static int slots_under(const char *name, const char *front)
{
    const embed_word length = cellul.len(&(CatenaFinitaCfg){.src = front, .cap = REDDO2D_CHAIN_BYTES});
    return (EMBED_CALL(cellul.starts, CatenaFinitaCfg, .src = name, .other = front, .cap = REDDO2D_CHAIN_BYTES) !=
            EMBED_FALSE) &&
           ((name[length] == '\0') || (name[length] == '.'));
}

// 1 where no bone, constraint or `slot` that stays has the name `name` or a chain under it. A chain under the name of a
// new bone would go to that bone
static int slots_name_free(const Reddo2dSkeleton *skeleton, const unsigned char *goes, const char *name)
{
    int vacant = 1;
    for (unsigned int at = 0u; vacant && (at < skeleton->count.bones); at += 1u)
    {
        vacant = !slots_under(skeleton->bones[at].name, name);
    }
    for (unsigned int at = 0u; vacant && (at < skeleton->count.constraints); at += 1u)
    {
        vacant = !slots_under(skeleton->constraints[at].name, name);
    }
    for (unsigned int at = 0u; vacant && (at < skeleton->count.slots); at += 1u)
    {
        vacant = (goes[at] != 0u) || !slots_under(skeleton->slots[at].name, name);
    }
    return vacant;
}

// 1 where no row of `chains` before the row `row` has the chain of that row
static int slots_chain_own(char (*chains)[REDDO2D_CHAIN_BYTES], unsigned int row)
{
    int own = 1;
    for (unsigned int before = 0u; own && (before < row); before += 1u)
    {
        own = !tree_names_same(chains[before], chains[row]);
    }
    return own;
}

// The name of the new bone into the row of `names_out` after the nodes. The new chain of each node goes into its row
// and at its place of `moved`. 1, or 0 where a node is no `slot`, stands twice, or takes a chain that is too long
static int slots_named(TreeNames *names)
{
    const Reddo2dEditTreeCfg *const args = names->args;
    const Reddo2dSkeleton *const skeleton = args->skeleton_read;
    unsigned char goes[REDDO2D_SLOTS] = {0u};
    int fits = (args->parent < skeleton->count.bones) && (args->lead < skeleton->count.slots);
    for (unsigned int node = 0u; fits && (node < args->nodes); node += 1u)
    {
        const unsigned int at = REDDO2D_SKELETON_INDEX(args->nodes_read[node]);
        fits = (REDDO2D_SKELETON_KIND(args->nodes_read[node]) == REDDO2D_SKELETON_SLOT) &&
               (at < skeleton->count.slots) && (goes[at] == 0u);
        goes[fits ? at : 0u] = 1u;
    }
    fits = fits && (goes[args->lead] != 0u);
    if (!fits)
    {
        return 0;
    }
    char *const bone = args->names_out[args->nodes];
    // each name of the file takes at most one of the names that the walk tries, and thus one past their count is free
    const unsigned int most = skeleton->count.bones + skeleton->count.constraints + skeleton->count.slots + 1u;
    int vacant = 0;
    for (unsigned int number = 1u; fits && !vacant && (number <= most); number += 1u)
    {
        fits = slots_chain_put(skeleton->bones[args->parent].name, slots_link(skeleton->slots[args->lead].name), number,
                               bone);
        vacant = fits && slots_name_free(skeleton, goes, bone);
    }
    for (unsigned int node = 0u; vacant && fits && (node < args->nodes); node += 1u)
    {
        const unsigned int at = REDDO2D_SKELETON_INDEX(args->nodes_read[node]);
        int own = 0;
        for (unsigned int number = 1u; fits && !own && (number <= most); number += 1u)
        {
            fits = slots_chain_put(bone, slots_link(skeleton->slots[at].name), number, args->names_out[node]);
            own = slots_chain_own(args->names_out, node);
        }
        names->moved[REDDO2D_BONES + at] = args->names_out[node];
    }
    return vacant && fits;
}

int reddo2d_edit_tree_boned(const Reddo2dEditTreeCfg *args)
{
    TreeNames *const names = (args->skeleton_read->count.bones < REDDO2D_BONES) ? tree_names_begun(args) : EMBED_NULL;
    if (names == EMBED_NULL)
    {
        return 0;
    }
    names->keeps = 1;
    const char *links[REDDO2D_BONES + REDDO2D_SLOTS + REDDO2D_CONSTRAINTS] = {EMBED_NULL};
    const int boned = slots_named(names) && tree_names_chained(names, links) && tree_names_renamed(names);
    g_platform_guard->buf_release(names, args->owner);
    return boned;
}

int reddo2d_edit_bone_named(const Reddo2dEditCfg *args)
{
    const Reddo2dSkeleton *const skeleton = args->skeleton_read;
    if ((skeleton->count.bones >= REDDO2D_BONES) || (args->bone >= skeleton->count.bones))
    {
        return 0;
    }
    // the new statement comes with the one before it, as that line can end the text with no line end
    const unsigned int line = edit_bone_line(skeleton, args->bone) - 1u;
    TreeSpan span = {.line = line, .last = line};
    TreeSpans spans = {.span = &span, .count = 1u};
    if (!tree_spans_read(args, &spans))
    {
        return 0;
    }
    Reddo2dSkeletonPiece piece = {.line = line, .out = 1u, .from = statement_put_bytes(args->out)};
    (void)mmgr_line_put_n(args->out, spans.text + span.at, span.end - span.at);
    g_platform_guard->buf_release(spans.text, args->owner);
    mmgr_line_put(args->out, "bone ");
    statement_name_put(args->out, args->name_read);
    mmgr_line_put(args->out, " x 0 y 0\n");
    piece.bytes = statement_put_bytes(args->out) - piece.from;
    *args->lines_out = line + 1u;
    args->places_out[0] = line;
    args->places_out[1] = line + 1u;
    return platform_array_appended(args->pieces_out, &piece) && (mmgr_line_ok(args->out) != EMBED_FALSE);
}
