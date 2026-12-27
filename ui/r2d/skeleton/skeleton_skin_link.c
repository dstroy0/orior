// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// skeleton_skin_link.c: the statements that Add to Skin and Remove write
#include "skeleton_skin_link.h"

#include "../../../includes/platform/platform.h"
#include "../../../includes/reddo/reddo2d/edit.h"
#include "../../../includes/reddo/reddo2d/skeleton_line.h"
#include "../../../includes/reddo/reddo2d/statement.h"
#include "../../../includes/reddo/reddo2d/tree.h"

// the lists of a skin for each kind of a constraint, in the order of REDDO2D_CONSTRAINT_*
static const char *const s_link_keys[] = {"ik", "transform", "path", "physics", "slider"};
_Static_assert((sizeof(s_link_keys) / sizeof(s_link_keys[0])) == REDDO2D_CONSTRAINT_KINDS,
               "s_link_keys must hold a list for each kind of a constraint");

// The new statements of a press: the run that they go to, their text, and a piece for each of them with their count.
// Last is the line of the last one, 0 for none
typedef struct
{
    R2dSkeletonRun *run;
    PlatformText text;
    Reddo2dSkeletonPiece pieces[R2D_SKELETON_SKIN_LINK_LINES];
    unsigned int count;
    unsigned int line;
} LinkLines;

// The statement at the line `line` written by `edit` with `key_word` and `value_word` after the others. 1, or 0 where
// it does not change
static int link_line_put(LinkLines *lines, unsigned int line, int (*edit)(const Reddo2dEditCfg *args),
                         const char *key_word, const char *value_word)
{
    unsigned long long length = 0ULL;
    char *const from = (lines->count < R2D_SKELETON_SKIN_LINK_LINES)
                           ? EMBED_CALL(r2d_skeleton_run.taken, R2dSkeletonRunCfg, .run = lines->run, .line = line,
                                        .last = line, .length_out = &length)
                           : NULL;
    if (from == NULL)
    {
        return 0;
    }
    const unsigned long long begun = platform_text_size(&lines->text);
    // a line of a text under REDDO2D_FILE_BYTES fits an unsigned int
    const int put = EMBED_CALL(edit, Reddo2dEditCfg, .text = from, .length = (unsigned int)length, .key_word = key_word,
                               .value_word = value_word, .out = &lines->text.line);
    g_platform_guard->buf_release(from, lines->run->owner);
    if (!put)
    {
        platform_text_cut(&lines->text, begun);
        return 0;
    }
    mmgr_line_ch(&lines->text.line, '\n');
    lines->pieces[lines->count] = (Reddo2dSkeletonPiece){.line = line,
                                                         .out = 1u,
                                                         // a text under REDDO2D_FILE_BYTES fits a size_t
                                                         .from = (size_t)begun,
                                                         .bytes = (size_t)(platform_text_size(&lines->text) - begun)};
    lines->count += 1u;
    lines->line = line;
    return 1;
}

static int link_order(const void *left, const void *right)
{
    const unsigned int one = ((const Reddo2dSkeletonPiece *)left)->line;
    const unsigned int other = ((const Reddo2dSkeletonPiece *)right)->line;
    return (int)(one > other) - (int)(one < other);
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
    LinkLines lines = {.run = &read->run, .count = 0u, .line = 0u};
    platform_text_begun(&lines.text, REDDO2D_FILE_BYTES, platform_owner_place(read->run.owner), PLATFORM_TIER_MOVABLE);
    int written = 0;
    for (unsigned int at = 0u; at < skeleton->count.skins; at += 1u)
    {
        const int writes_skin = ((writes >> (at & 63u)) & 1ULL) != 0ULL;
        written = (writes_skin &&
                   link_line_put(&lines, skeleton->skins[at].line,
                                 read->adds ? reddo2d_edit.skin_linked : reddo2d_edit.skin_unlinked, list, chain)) ||
                  written;
    }
    // a record that no skin names after the press loses its key `skin`
    const int keys = read->adds ? !skinned : (skinned && ((skins & ~writes) == 0ULL));
    if (written && keys)
    {
        (void)link_line_put(&lines, line, reddo2d_edit.keyed, "skin", read->adds ? "true" : NULL);
    }
    // the record can stand before the skins or after them, and the pieces go in the order of the text
    int made = written && (statement_sorted(lines.pieces, lines.count, sizeof(Reddo2dSkeletonPiece), link_order,
                                            read->run.owner) == 0u);
    PlatformArray *const pieces =
        EMBED_CALL(r2d_skeleton_run.pieced, R2dSkeletonRunCfg, .run = &read->run, .way = REDDO2D_PIECES_COME);
    for (unsigned int at = 0u; made && (at < lines.count); at += 1u)
    {
        made = platform_array_appended(pieces, &lines.pieces[at]);
    }
    made = made && (mmgr_line_ok(&lines.text.line) != EMBED_FALSE);
    made = EMBED_CALL(r2d_skeleton_run.filled, R2dSkeletonRunCfg, .run = &read->run, .text_out = &lines.text,
                      .made = made);
    read->run.line = made ? lines.line : 0u;
}
