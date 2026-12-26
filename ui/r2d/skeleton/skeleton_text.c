// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// skeleton_text.c: the skeleton of the text of a view. The first use of a text reads it, and each later use takes that
// skeleton until the text changes.
//
// The skeleton has pointers into its own cell, and it outlasts the call that reads it. Thus the cell is on the
// persistent tier. It has room past its bytes, and a text that grows a little takes no new cell
#include "skeleton_text.h"

#include "../../../includes/platform/platform_pool.h"
#include "skeleton_editor.h"

// The skeleton that r2d keeps: its cell with the room of it, and the serial of its text. `reads` is 1 where that text
// reads as a skeleton. `uses` counts the uses that go on, and no read writes into the cell while one does
typedef struct
{
    Reddo2dSkeleton skeleton;
    void *cell;
    size_t room;
    unsigned long long serial;
    int reads;
    unsigned int uses;
} SkeletonTextKept;

// only the thread of the window reads and writes it
static SkeletonTextKept s_kept;

// The cell of the skeleton made ready for `bytes` bytes. It stays where it holds them. Else a new cell with half the
// bytes again as room takes its place. 1, or 0 where the pool has no room, and there is then no cell
static int text_room_taken(size_t bytes)
{
    if ((s_kept.cell != NULL) && (bytes <= s_kept.room))
    {
        return 1;
    }
    if (s_kept.cell != NULL)
    {
        g_platform_guard->buf_release(s_kept.cell, g_skeleton_owner);
    }
    s_kept.room = bytes + (bytes / 2u);
    s_kept.cell = g_platform_guard->persistent_buf_alloc(s_kept.room, g_skeleton_owner);
    s_kept.room = (s_kept.cell != NULL) ? s_kept.room : 0u;
    return s_kept.cell != NULL;
}

// the `length` bytes at `text` read into the skeleton that r2d keeps: 1, or 0 where they do not read
static int text_kept_read(const char *text, unsigned long long length)
{
    Reddo2dSkeletonCounts counts;
    if ((length >= REDDO2D_FILE_BYTES) ||
        // a text under REDDO2D_FILE_BYTES fits an unsigned int
        (EMBED_CALL(reddo2d_skeleton.counted, Reddo2dSkeletonCfg, .text = text, .length = (unsigned int)length,
                    .counts_out = &counts) != REDDO2D_READ))
    {
        return 0;
    }
    // the tables of a text under REDDO2D_FILE_BYTES fit a size_t
    if (!text_room_taken((size_t)EMBED_CALL(reddo2d_skeleton.bytes, Reddo2dSkeletonCfg, .counts = &counts)))
    {
        return 0;
    }
    unsigned int line = 0u;
    EMBED_CALL(reddo2d_skeleton.laid, Reddo2dSkeletonCfg, .counts = &counts, .cell = s_kept.cell,
               .skeleton = &s_kept.skeleton);
    // a text under REDDO2D_FILE_BYTES fits an unsigned int
    return EMBED_CALL(reddo2d_skeleton.read, Reddo2dSkeletonCfg, .text = text, .length = (unsigned int)length,
                      .skeleton = &s_kept.skeleton, .owner = g_skeleton_owner, .line_out = &line) == REDDO2D_READ;
}

void skeleton_text_read(const SkeletonTextCfg *args)
{
    DocumentMarks marks;
    // a serial is a number that no text took before, and thus it names the text too
    const int marked = document_marks(args->key, &marks);
    const int kept = marked && (s_kept.serial == marks.serial);
    if (!marked || (!kept && (s_kept.uses != 0u)))
    {
        // a use of another text goes on, and this one reads into a cell of its own
        (void)EMBED_CALL(r2d_skeleton_run.read, R2dSkeletonRunCfg, .text = args->text, .length = args->length,
                         .use = args->use, .context = args->context, .owner = g_skeleton_owner);
        return;
    }
    if (!kept)
    {
        s_kept.serial = marks.serial;
        s_kept.reads = text_kept_read(args->text, args->length);
    }
    if (!s_kept.reads)
    {
        return;
    }
    // the skeleton has places in its text, and each use brings the text in a cell of its own
    const char *const before = s_kept.skeleton.text;
    s_kept.skeleton.text = args->text;
    s_kept.uses += 1u;
    args->use(&s_kept.skeleton, args->context);
    s_kept.uses -= 1u;
    s_kept.skeleton.text = before;
}

// the use of a call on the text that the walk of the document gives it
static void text_given(const EachTextLengthCfg *given)
{
    SkeletonTextCfg use = *(const SkeletonTextCfg *)given->context;
    use.text = given->text;
    use.length = given->length;
    if (use.run != NULL)
    {
        use.run->text = given->text;
        use.run->length = given->length;
        use.run->owner = g_skeleton_owner;
    }
    skeleton_text_read(&use);
}

void skeleton_text_used(const SkeletonTextCfg *args)
{
    SkeletonTextCfg use = *args;
    (void)EMBED_CALL(document_key.text_each, DocumentKeyCfg, .key = args->key, .each = text_given, .context = &use);
}

void skeleton_text_use(const Reddo2dSkeleton *skeleton, void *context)
{
    const SkeletonTextUse *const held = (const SkeletonTextUse *)context;
    held->use(held->call, skeleton, held->context);
}

Reddo2dSkeleton *skeleton_text_kept(const char *key)
{
    DocumentMarks marks;
    const int kept =
        document_marks(key, &marks) && (s_kept.serial == marks.serial) && s_kept.reads && (s_kept.uses == 0u);
    return kept ? &s_kept.skeleton : NULL;
}

void skeleton_text_followed(const char *key)
{
    DocumentMarks marks;
    s_kept.serial = document_marks(key, &marks) ? marks.serial : 0ULL;
}

void skeleton_text_lost(void)
{
    s_kept.serial = 0ULL;
    s_kept.reads = 0;
}
