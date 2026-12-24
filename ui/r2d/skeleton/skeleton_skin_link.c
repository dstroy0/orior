// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// skeleton_skin_link.c: the statements that Add to Skin and Remove write
#include "skeleton_skin_link.h"

#include "../../../includes/reddo/reddo2d/edit.h"
#include "../../../includes/reddo/reddo2d/skeleton_line.h"
#include "../../../includes/reddo/reddo2d/tree.h"
#include "../../../includes/text/text.h"

#include "verba_scribo/verba_linea.h"

// the lists of a skin for each kind of a constraint, in the order of REDDO2D_CONSTRAINT_*
static const char *const s_link_keys[] = {"ik", "transform", "path", "physics"};
_Static_assert((sizeof(s_link_keys) / sizeof(s_link_keys[0])) == (REDDO2D_CONSTRAINT_PHYSICS + 1u),
               "s_link_keys must hold a list for each kind of a constraint");

// The text of the line `line` from 0 of the read into `from` and its length into `length`. 1, or 0 where the text has
// no such line
static int link_line_found(const R2dSkeletonSkinLink *read, unsigned long long line, const char **from,
                           unsigned int *length)
{
    const char *const end = read->text + read->length;
    const char *const at =
        EMBED_CALL(reddo2d_skeleton_line.passed, Reddo2dSkeletonLineCfg, .text = read->text, .end = end, .lines = line);
    if (at == NULL)
    {
        return 0;
    }
    *from = at;
    // a line of a text under REDDO2D_FILE_BYTES fits an unsigned int
    *length =
        (unsigned int)(EMBED_CALL(reddo2d_skeleton_line.stop, Reddo2dSkeletonLineCfg, .text = at, .end = end) - at);
    return 1;
}

// The statement at the line `line` from 1, written by `edit` with `key_word` and `value_word` into the next part of
// the cell. The next statement of the read keeps it. 1, or 0 where it does not change
static int link_line_put(R2dSkeletonSkinLink *read, unsigned int line, int (*edit)(const Reddo2dEditCfg *args),
                         const char *key_word, const char *value_word)
{
    const char *from = NULL;
    unsigned int length = 0u;
    if ((line == 0u) || (read->count >= read->room) ||
        !link_line_found(read, (unsigned long long)line - 1ULL, &from, &length))
    {
        return 0;
    }
    char *const put = read->cell + ((size_t)read->count * R2D_SKELETON_SKIN_LINK_BYTES);
    VerbaLinea out = mmgr_line_over(put, R2D_SKELETON_SKIN_LINK_BYTES);
    if (!EMBED_CALL(edit, Reddo2dEditCfg, .text = from, .length = length, .key_word = key_word,
                    .value_word = value_word, .out = &out))
    {
        return 0;
    }
    read->lines[read->count] = (R2dSkeletonSkinLinkLine){
        .line = (unsigned long long)line - 1ULL,
        .put = put,
        .length = out.at,
        .units = EMBED_CALL(text_size_byte.units, TextSizeByteCfg, .text = from, .size = length),
        .written = 1};
    read->count += 1u;
    return 1;
}

void r2d_skeleton_skin_link_made(const Reddo2dSkeleton *skeleton, void *context)
{
    R2dSkeletonSkinLink *const read = (R2dSkeletonSkinLink *)context;
    const unsigned int skin = read->skin;
    const int bone = read->kind == REDDO2D_TREE_BONE;
    const unsigned int count = bone ? skeleton->count.bones : skeleton->count.constraints;
    if (read->place >= count)
    {
        return;
    }
    const char *const chain = bone ? skeleton->bones[read->place].name : skeleton->constraints[read->place].name;
    const unsigned int line = bone ? skeleton->bones[read->place].line : skeleton->constraints[read->place].line;
    const int skinned = bone ? (skeleton->bones[read->place].value[REDDO2D_BONE_SKIN] != 0.0)
                             : (skeleton->constraints[read->place].value[REDDO2D_CONSTRAINT_SKIN] != 0.0);
    const char *const list = bone ? "bones" : s_link_keys[skeleton->constraints[read->place].kind];
    const unsigned long long skins =
        EMBED_CALL(reddo2d_skeleton_line.skins, Reddo2dSkeletonLineCfg, .skeleton_read = skeleton,
                   .kind = bone ? REDDO2D_SKELETON_BONE : REDDO2D_SKELETON_CONSTRAINT, .place = read->place);
    const unsigned long long active = (skin != REDDO2D_NONE) ? (1ULL << (skin & 63u)) : 0ULL;
    // an add writes the active skin where it does not name the record, and a removal each skin that names it
    const unsigned long long writes = read->adds ? (active & ~skins) : (read->removes & skins);
    int written = 0;
    for (unsigned int at = 0u; at < skeleton->count.skins; at += 1u)
    {
        const int writes_skin = ((writes >> (at & 63u)) & 1ULL) != 0ULL;
        written = (writes_skin &&
                   link_line_put(read, skeleton->skins[at].line,
                                 read->adds ? reddo2d_edit.skin_linked : reddo2d_edit.skin_unlinked, list, chain)) ||
                  written;
    }
    // a record that no skin names after the press loses its key `skin`
    const int keys = read->adds ? !skinned : (skinned && ((skins & ~writes) == 0ULL));
    if (written && keys)
    {
        (void)link_line_put(read, line, reddo2d_edit.keyed, "skin", read->adds ? "true" : NULL);
    }
}

unsigned int r2d_skeleton_skin_link_room(const R2dSkeletonSkinLink *read)
{
    unsigned int count = 0u;
    // each step takes the lowest bit out
    for (unsigned long long rest = read->removes; rest != 0ULL; rest &= rest - 1ULL)
    {
        count += 1u;
    }
    return (read->adds ? 1u : count) + 1u;
}
