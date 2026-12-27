// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// skeleton_text.c: the skeleton of the text of a view. The first use of a text reads it, and each later use takes that
// skeleton until the text changes.
//
// The skeleton has pointers into its own cell, and it outlasts the call that reads it. Thus the cell is on the
// persistent tier. It has room past its bytes, and a text that grows a little takes no new cell.
// An edit of the keys adds to the tables of the keys, the numbers and the strings, and thus the three share that room
#include "skeleton_text.h"

#include "../../../includes/platform/platform_pool.h"
#include "../../../includes/reddo/reddo2d/dopesheet_edit.h"
#include "../../../includes/reddo/reddo2d/skeleton_line.h"
#include "skeleton_editor.h"

#include "cellularum_laboro/cellularum_laboro.h"
#include "memoria_operor/memoria_operor.h"

// the bytes of the cell past the tables that their alignment can take, and with no more of them the tables get no room
#define TEXT_SPARE 256u
// The new records of each kind that the tables take before the next read. The kinds are the bones, the `slot` records,
// the constraints, the events, the tags, the attachments and the shapes
#define TEXT_RECORDS 16u

// The skeleton that r2d keeps: its cell with the room of it, and the serial of its text. `reads` is 1 where that text
// reads as a skeleton. `uses` counts the uses that go on, and no read writes into the cell while one does. `more` has
// the records that the next read leaves room for
typedef struct
{
    Reddo2dSkeleton skeleton;
    void *cell;
    embed_word room;
    unsigned long long serial;
    int reads;
    unsigned int uses;
    Reddo2dSkeletonCounts more;
} SkeletonTextKept;

// only the thread of the window reads and writes it
static SkeletonTextKept s_kept;

// The cell of the skeleton made ready for `bytes` bytes. It stays where it holds them. Else a new cell with half the
// bytes again as room takes its place. 1, or 0 where the pool has no room, and there is then no cell
static int text_room_taken(embed_word bytes)
{
    if ((s_kept.cell != EMBED_NULL) && (bytes <= s_kept.room))
    {
        return 1;
    }
    if (s_kept.cell != EMBED_NULL)
    {
        g_platform_guard->buf_release(s_kept.cell, g_skeleton_owner);
    }
    s_kept.room = bytes + (bytes / 2u);
    s_kept.cell = g_platform_guard->persistent_buf_alloc(s_kept.room, g_skeleton_owner);
    s_kept.room = (s_kept.cell != EMBED_NULL) ? s_kept.room : 0u;
    return s_kept.cell != EMBED_NULL;
}

// the records of a table with room for TEXT_RECORDS new ones, and with no more than `most`
static unsigned int text_records_more(unsigned int count, unsigned int most)
{
    return ((most - count) > TEXT_RECORDS) ? (count + TEXT_RECORDS) : most;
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
    counts.keys += s_kept.more.keys;
    counts.numbers += s_kept.more.numbers;
    counts.strings += s_kept.more.strings;
    counts.bones = text_records_more(counts.bones, REDDO2D_BONES);
    counts.slots = text_records_more(counts.slots, REDDO2D_SLOTS);
    counts.skins = text_records_more(counts.skins, REDDO2D_SKINS);
    counts.constraints = text_records_more(counts.constraints, REDDO2D_CONSTRAINTS);
    counts.events = text_records_more(counts.events, REDDO2D_EVENTS);
    counts.tags = text_records_more(counts.tags, REDDO2D_ANIMATIONS);
    counts.psds = text_records_more(counts.psds, REDDO2D_PSDS);
    counts.attachments = text_records_more(counts.attachments, REDDO2D_ATTACHMENTS);
    counts.shapes = text_records_more(counts.shapes, REDDO2D_SHAPES);
    counts.animations = text_records_more(counts.animations, REDDO2D_ANIMATIONS);
    counts.names = counts.bones + counts.slots + counts.skins + counts.constraints + counts.events + counts.animations;
    // the tables of a text under REDDO2D_FILE_BYTES fit an embed_word
    const embed_word bytes = (embed_word)EMBED_CALL(reddo2d_skeleton.bytes, Reddo2dSkeletonCfg, .counts = &counts);
    if (!text_room_taken(bytes))
    {
        return 0;
    }
    // Half of the bytes that the tables leave go to the keys, and a quarter to the numbers. The strings take an eighth,
    // and the links a sixteenth. The rest holds their alignment. Each share is below the bytes of the cell, which an
    // unsigned int counts
    const embed_word spare = ((s_kept.room - bytes) > TEXT_SPARE) ? (s_kept.room - bytes) : 0u;
    counts.keys += (unsigned int)((spare / 2u) / EMBED_SIZEOF(Reddo2dKey));
    counts.numbers += (unsigned int)((spare / 4u) / EMBED_SIZEOF(float));
    counts.strings += (unsigned int)(spare / 8u);
    counts.links += (unsigned int)((spare / 16u) / EMBED_SIZEOF(unsigned int));
    unsigned int line = 0u;
    EMBED_CALL(reddo2d_skeleton.laid, Reddo2dSkeletonCfg, .counts = &counts, .cell = s_kept.cell,
               .skeleton = &s_kept.skeleton);
    // a text under REDDO2D_FILE_BYTES fits an unsigned int
    return EMBED_CALL(reddo2d_skeleton.read, Reddo2dSkeletonCfg, .text = text, .length = (unsigned int)length,
                      .skeleton = &s_kept.skeleton, .owner = g_skeleton_owner, .line_out = &line) == REDDO2D_READ;
}

void skeleton_text_read(const SkeletonTextCfg *args)
{
    R2dTextMarks marks;
    // a serial is a number that no text took before, and thus it names the text too
    const int marked = r2d_text_marks(args->key, &marks);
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
    s_kept.uses += 1u;
    args->use(&s_kept.skeleton, args->context);
    s_kept.uses -= 1u;
}

// the use of a call on the text that the walk of the document gives it
static void text_given(const EachTextLengthCfg *given)
{
    SkeletonTextCfg use = *(const SkeletonTextCfg *)given->context;
    use.text = given->text;
    use.length = given->length;
    if ((use.run != EMBED_NULL) && !use.lined)
    {
        use.run->text = given->text;
        use.run->length = given->length;
        use.run->owner = g_skeleton_owner;
        use.run->past = 0u;
    }
    skeleton_text_read(&use);
}

// the use of a call on the skeleton that r2d keeps
static void text_kept_used(const SkeletonTextCfg *use)
{
    s_kept.uses += 1u;
    use->use(&s_kept.skeleton, use->context);
    s_kept.uses -= 1u;
}

// The same with the lines of the setup, which the document gives with the statement of the animation after them. The
// text of the run ends with the line end before that statement
static void text_setup_given(const EachTextLengthCfg *given)
{
    const SkeletonTextCfg *const use = (const SkeletonTextCfg *)given->context;
    const char *const stop = EMBED_CALL(cellul.chr_last, CatenaFinitaCfg, .src = given->text,
                                        // a text under REDDO2D_FILE_BYTES fits an embed_word
                                        .cap = (embed_word)given->length, .byte = '\n');
    use->run->text = given->text;
    use->run->length = (stop != EMBED_NULL) ? ((unsigned long long)(stop - given->text) + 1ULL) : 0ULL;
    use->run->owner = g_skeleton_owner;
    use->run->past = EMBED_CALL(reddo2d_skeleton_line.tail, Reddo2dSkeletonLineCfg, .skeleton_read = &s_kept.skeleton);
    text_kept_used(use);
}

void skeleton_text_used(const SkeletonTextCfg *args)
{
    SkeletonTextCfg use = *args;
    R2dTextMarks marks;
    const int kept = r2d_text_marks(args->key, &marks) && (s_kept.serial == marks.serial) && s_kept.reads;
    if (use.run != EMBED_NULL)
    {
        use.run->key = args->key;
        use.run->lines = skeleton_text_lines;
        use.run->total = marks.lines;
        use.run->owner = g_skeleton_owner;
    }
    if (kept && ((use.run == EMBED_NULL) || use.lined))
    {
        text_kept_used(&use);
        return;
    }
    const unsigned int tail =
        (kept && (use.setup != 0))
            ? EMBED_CALL(reddo2d_skeleton_line.tail, Reddo2dSkeletonLineCfg, .skeleton_read = &s_kept.skeleton)
            : 0u;
    if (tail != 0u)
    {
        // the lines of a skeleton count from 1, and those of a document from 0
        (void)EMBED_CALL(r2d_text.spanned, R2dTextCfg, .key = args->key, .first = 0ULL,
                         .last = (unsigned long long)tail - 1ULL, .each = text_setup_given, .context = &use);
        return;
    }
    (void)EMBED_CALL(r2d_text.whole, R2dTextCfg, .key = args->key, .each = text_given, .context = &use);
}

void skeleton_text_use(const Reddo2dSkeleton *skeleton, void *context)
{
    const SkeletonTextUse *const held = (const SkeletonTextUse *)context;
    held->use(held->call, skeleton, held->context);
}

Reddo2dSkeleton *skeleton_text_kept(const char *key)
{
    R2dTextMarks marks;
    const int kept =
        r2d_text_marks(key, &marks) && (s_kept.serial == marks.serial) && s_kept.reads && (s_kept.uses == 0u);
    return kept ? &s_kept.skeleton : EMBED_NULL;
}

// a use that only reads the text
static void text_only_read(const Reddo2dSkeleton *skeleton, void *context)
{
    (void)skeleton;
    (void)context;
}

// whether the tables of the skeleton have room for `more`
static int text_fits(const Reddo2dSkeleton *skeleton, const Reddo2dSkeletonCounts *more)
{
    return (more->keys <= (skeleton->room.keys - skeleton->count.keys)) &&
           (more->numbers <= (skeleton->room.numbers - skeleton->count.numbers)) &&
           (more->strings <= (skeleton->room.strings - skeleton->count.strings));
}

int skeleton_text_roomed(const char *key, const Reddo2dSkeletonCounts *more)
{
    const Reddo2dSkeleton *skeleton = skeleton_text_kept(key);
    if ((skeleton != EMBED_NULL) && text_fits(skeleton, more))
    {
        return 1;
    }
    if (s_kept.uses != 0u)
    {
        return 0;
    }
    skeleton_text_lost();
    s_kept.more = *more;
    skeleton_text_used(&(SkeletonTextCfg){.key = key, .use = text_only_read});
    s_kept.more = (Reddo2dSkeletonCounts){.keys = 0u};
    skeleton = skeleton_text_kept(key);
    return (skeleton != EMBED_NULL) && text_fits(skeleton, more);
}

void skeleton_text_followed(const char *key)
{
    R2dTextMarks marks;
    s_kept.serial = r2d_text_marks(key, &marks) ? marks.serial : 0ULL;
}

// whether `at` is the end of the text `key`, after the last byte of its last line
static int text_ends_at(const char *key, Position at)
{
    R2dTextMarks marks;
    if (!r2d_text_marks(key, &marks) || (marks.lines != (at.line + 1ULL)))
    {
        return 0;
    }
    R2dSkeletonRun run = {.key = key, .lines = skeleton_text_lines, .owner = g_skeleton_owner};
    unsigned long long length = 0ULL;
    unsigned long long units = 0ULL;
    // the lines of a text under REDDO2D_FILE_BYTES fit an unsigned int
    const unsigned int last = (unsigned int)marks.lines;
    char *const text = EMBED_CALL(r2d_skeleton_run.taken, R2dSkeletonRunCfg, .run = &run, .line = last, .last = last,
                                  .length_out = &length);
    if (text == EMBED_NULL)
    {
        return 0;
    }
    (void)EMBED_CALL(r2d_skeleton_run.end, R2dSkeletonRunCfg, .text = text, .length = length, .units_out = &units);
    g_platform_guard->buf_release(text, g_skeleton_owner);
    return units == at.col;
}

int skeleton_text_replaced(const R2dTextCfg *input)
{
    Reddo2dSkeleton *const kept = skeleton_text_kept(input->key);
    // the text ends its last line where the replace ends at the start of one
    const int whole = (input->length == 0ULL) || (input->text[input->length - 1ULL] == '\n');
    const int plain = (input->from.col == 0ULL) && (whole == (input->to.col == 0ULL));
    // Lines that come after a last line with no line end begin with that line end, and the last line stays. A last line
    // that the replace takes out can also come in with a line end or with none
    const int ends = (kept != EMBED_NULL) && !plain && text_ends_at(input->key, input->to);
    const int opens = ends && (input->from.line == input->to.line) && (input->from.col == input->to.col) &&
                      (input->from.col != 0ULL) && (input->length > 1ULL) && (input->text[0] == '\n');
    if (!r2d_text.replaced(input))
    {
        return 0;
    }
    // the line that the replace ends in goes out too, but where the replace ends at its start
    const unsigned long long lines =
        opens ? 0ULL : ((input->to.line - input->from.line) + ((input->to.col != 0ULL) ? 1ULL : 0ULL));
    const unsigned long long first = input->from.line + (opens ? 2ULL : 1ULL);
    const unsigned long long skipped = opens ? 1ULL : 0ULL;
    if ((kept != EMBED_NULL) && (plain || opens || (ends && (input->from.col == 0ULL))) &&
        (input->length < REDDO2D_FILE_BYTES) &&
        // the lines and the bytes of a text under REDDO2D_FILE_BYTES fit an unsigned int. The lines of a skeleton count
        // from 1, and those of a view from 0
        (EMBED_CALL(reddo2d_skeleton.put, Reddo2dSkeletonCfg, .skeleton = kept, .line = (unsigned int)first,
                    .lines_count = (unsigned int)lines, .text = input->text + skipped,
                    .length = (unsigned int)(input->length - skipped), .owner = g_skeleton_owner) == REDDO2D_READ))
    {
        skeleton_text_followed(input->key);
    }
    return 1;
}

// The `count` pieces at `pieces` of the run `run` written into the text `key` as one step of undo. 1, or 0 where the
// text refuses them
static int text_pieces_written(const char *key, const R2dSkeletonRun *run, const Reddo2dSkeletonPiece *pieces,
                               unsigned int count)
{
    FilePageEdit *const edits =
        g_platform_guard->temporary_buf_alloc(((embed_word)count + 1u) * EMBED_SIZEOF(FilePageEdit), g_skeleton_owner);
    if (edits == EMBED_NULL)
    {
        return 0;
    }
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        // the lines of a skeleton count from 1, and those of a text from 0
        const unsigned long long first = (unsigned long long)pieces[at].line - 1ULL;
        edits[at] = (FilePageEdit){first, first + pieces[at].out, run->cell + pieces[at].from, pieces[at].bytes};
    }
    // a run that goes on from a step of undo before it stays in that step
    const int taken = EMBED_CALL(r2d_text.lined, R2dTextCfg, .key = key, .edits_read = edits, .count = count,
                                 .drag = (run->drag == R2D_TEXT_ALONE) ? R2D_TEXT_BEGUN : run->drag);
    g_platform_guard->buf_release(edits, g_skeleton_owner);
    return taken;
}

int skeleton_text_pieces_put(const char *key, const R2dSkeletonRun *run)
{
    // the pieces of a run are below the lines of its text
    const unsigned int count = (unsigned int)run->pieces.count;
    Reddo2dSkeletonPiece *const pieces = dopesheet_array_copied(&run->pieces, g_skeleton_owner);
    if (pieces == EMBED_NULL)
    {
        return 0;
    }
    Reddo2dSkeleton *const kept = skeleton_text_kept(key);
    const int taken = text_pieces_written(key, run, pieces, count);
    if (taken && (kept != EMBED_NULL) &&
        (EMBED_CALL(reddo2d_skeleton.pieces_put, Reddo2dSkeletonCfg, .skeleton = kept, .pieces_read = pieces,
                    .pieces_count = count, .text = run->cell, .way = run->way,
                    .owner = g_skeleton_owner) == REDDO2D_READ))
    {
        skeleton_text_followed(key);
    }
    else if (kept != EMBED_NULL)
    {
        // the skeleton can have a part of the pieces, and the next use reads the text
        skeleton_text_lost();
    }
    g_platform_guard->buf_release(pieces, g_skeleton_owner);
    return taken;
}

// The writes of a step of undo that go into the skeleton at most. A step with more, as that of a long drag of many
// keys, costs more there than one read of the text
#define TEXT_STEP_WRITES 64u

// A step of undo in the skeleton that r2d keeps: the skeleton, or EMBED_NULL once it needs a read. Then the count of
// its writes
typedef struct
{
    Reddo2dSkeleton *kept;
    unsigned int writes;
} TextStepped;

// a write of a step of undo put into the skeleton of the context
static void text_step_wrote(const R2dTextCfg *write, void *context)
{
    TextStepped *const stepped = (TextStepped *)context;
    const int whole = (write->length == 0ULL) || (write->text[write->length - 1ULL] == '\n');
    const int plain = (write->from.col == 0ULL) && (write->to.col == 0ULL) && whole;
    stepped->writes += 1u;
    if ((stepped->kept == EMBED_NULL) || !plain || (stepped->writes > TEXT_STEP_WRITES) ||
        (write->length >= REDDO2D_FILE_BYTES))
    {
        stepped->kept = EMBED_NULL;
        return;
    }
    // The lines and the bytes of a text under REDDO2D_FILE_BYTES fit an unsigned int. The lines of a skeleton count
    // from 1, and those of a text from 0
    const Reddo2dSkeletonCfg change = {.skeleton = stepped->kept,
                                       .line = (unsigned int)(write->from.line + 1ULL),
                                       .lines_count = (unsigned int)(write->to.line - write->from.line),
                                       .text = write->text,
                                       .length = (unsigned int)write->length,
                                       .lines = skeleton_text_lines,
                                       .context = write->key,
                                       .owner = g_skeleton_owner};
    unsigned int put = reddo2d_skeleton.keys_put(&change);
    // the lines outside of the animations are no lines of keys, and that refusal leaves the tables as they were
    put = (put == REDDO2D_UNKNOWN) ? reddo2d_skeleton.put(&change) : put;
    stepped->kept = (put == REDDO2D_READ) ? stepped->kept : EMBED_NULL;
}

int skeleton_text_stepped(const R2dTextCfg *args)
{
    TextStepped stepped = {.kept = skeleton_text_kept(args->key)};
    const int kept = stepped.kept != EMBED_NULL;
    const int whole = EMBED_CALL(r2d_text.stepped, R2dTextCfg, .key = args->key, .name = args->name,
                                 .err_msg = args->err_msg, .wrote = text_step_wrote, .context = &stepped);
    if (whole && (stepped.kept != EMBED_NULL))
    {
        skeleton_text_followed(args->key);
    }
    else if (kept && (stepped.writes != 0u))
    {
        // the skeleton can have a part of the step, and the next use reads the text
        skeleton_text_lost();
    }
    return whole;
}

int skeleton_text_pieces_used(const SkeletonTextCfg *args)
{
    const R2dSkeletonRun *const run = args->run;
    const Reddo2dSkeleton *const kept = skeleton_text_kept(args->key);
    Reddo2dSkeletonCounts more;
    // a run is under REDDO2D_FILE_BYTES, and it fits an unsigned int
    if ((kept == EMBED_NULL) || (EMBED_CALL(reddo2d_skeleton.counted, Reddo2dSkeletonCfg, .text = run->cell,
                                            .length = (unsigned int)run->bytes, .counts_out = &more) != REDDO2D_READ))
    {
        return 0;
    }
    Reddo2dSkeletonCounts counts = kept->count;
    unsigned int *const rooms[] = {&counts.bones,       &counts.slots,   &counts.skins,   &counts.constraints,
                                   &counts.attachments, &counts.shapes,  &counts.numbers, &counts.links,
                                   &counts.events,      &counts.keys,    &counts.tags,    &counts.animations,
                                   &counts.names,       &counts.strings, &counts.psds};
    const unsigned int adds[] = {more.bones,  more.slots,      more.skins, more.constraints, more.attachments,
                                 more.shapes, more.numbers,    more.links, more.events,      more.keys,
                                 more.tags,   more.animations, more.names, more.strings,     more.psds};
    _Static_assert(EMBED_SIZEOF(counts) ==
                       ((EMBED_SIZEOF(rooms) / EMBED_SIZEOF(rooms[0])) * EMBED_SIZEOF(unsigned int)),
                   "skeleton_text.c: each count has its room");
    for (unsigned int at = 0u; at < (EMBED_SIZEOF(adds) / EMBED_SIZEOF(adds[0])); at += 1u)
    {
        // the counts of two texts under REDDO2D_FILE_BYTES are far inside an unsigned int
        *rooms[at] += adds[at];
    }
    // the editor has a table of REDDO2D_PSDS files
    counts.psds = (counts.psds < REDDO2D_PSDS) ? counts.psds : REDDO2D_PSDS;
    // the tables of a text under REDDO2D_FILE_BYTES fit an embed_word
    void *const cell = g_platform_guard->temporary_buf_alloc(
        (embed_word)EMBED_CALL(reddo2d_skeleton.bytes, Reddo2dSkeletonCfg, .counts = &counts), g_skeleton_owner);
    if (cell == EMBED_NULL)
    {
        return 0;
    }
    Reddo2dSkeleton copy;
    EMBED_CALL(reddo2d_skeleton.copied, Reddo2dSkeletonCfg, .skeleton_read = kept, .counts = &counts, .cell = cell,
               .skeleton = &copy);
    Reddo2dSkeletonPiece *const pieces = dopesheet_array_copied(&run->pieces, g_skeleton_owner);
    const int put =
        (pieces != EMBED_NULL) &&
        (EMBED_CALL(reddo2d_skeleton.pieces_put, Reddo2dSkeletonCfg, .skeleton = &copy, .pieces_read = pieces,
                    // the pieces of a run are below the lines of its text
                    .pieces_count = (unsigned int)run->pieces.count, .text = run->cell, .way = run->way,
                    .owner = g_skeleton_owner) == REDDO2D_READ);
    if (pieces != EMBED_NULL)
    {
        g_platform_guard->buf_release(pieces, g_skeleton_owner);
    }
    if (put)
    {
        args->use(&copy, args->context);
    }
    g_platform_guard->buf_release(cell, g_skeleton_owner);
    return put;
}

int skeleton_text_lines(const Reddo2dSkeletonLinesCfg *args)
{
    // the lines of a skeleton count from 1, and those of a document from 0
    return EMBED_CALL(r2d_text.read, R2dTextCfg, .key = (const char *)args->context,
                      .first = (unsigned long long)args->first - 1ULL, .last = (unsigned long long)args->last - 1ULL,
                      .out = args->out);
}

void skeleton_text_lost(void)
{
    s_kept.serial = 0ULL;
    s_kept.reads = 0;
}

int skeleton_text_copied(const char *key, SkeletonTextCopy *copy)
{
    const Reddo2dSkeleton *const kept = skeleton_text_kept(key);
    copy->cell = EMBED_NULL;
    return (kept != EMBED_NULL) && skeleton_text_copy_made(kept, copy);
}

int skeleton_text_copy_made(const Reddo2dSkeleton *skeleton, SkeletonTextCopy *copy)
{
    // the tables of a text under REDDO2D_FILE_BYTES fit an embed_word
    const embed_word tables =
        (embed_word)EMBED_CALL(reddo2d_skeleton.bytes, Reddo2dSkeletonCfg, .counts = &skeleton->count);
    copy->bytes = tables + EMBED_SIZEOF(Reddo2dSkeleton);
    // the copy has pointers into its own cell, and it outlasts the call that makes it: the persistent tier
    copy->cell = g_platform_guard->persistent_buf_alloc(copy->bytes, g_skeleton_owner);
    if (copy->cell == EMBED_NULL)
    {
        return 0;
    }
    EMBED_CALL(memor.set, MemoriaCfg, .dst = copy->cell, .val = 0, .bytes = copy->bytes);
    EMBED_CALL(reddo2d_skeleton.copied, Reddo2dSkeletonCfg, .skeleton_read = skeleton, .cell = copy->cell,
               .skeleton = &copy->skeleton);
    Reddo2dSkeleton head = copy->skeleton;
    head.bones = EMBED_NULL;
    head.slots = EMBED_NULL;
    head.skins = EMBED_NULL;
    head.constraints = EMBED_NULL;
    head.attachments = EMBED_NULL;
    head.shapes = EMBED_NULL;
    head.numbers = EMBED_NULL;
    head.links = EMBED_NULL;
    head.events = EMBED_NULL;
    head.animations = EMBED_NULL;
    head.keys = EMBED_NULL;
    head.tags = EMBED_NULL;
    head.names = EMBED_NULL;
    head.strings = EMBED_NULL;
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = (unsigned char *)copy->cell + tables, .src = &head,
               .bytes = EMBED_SIZEOF(head));
    return 1;
}

void skeleton_text_copy_ended(SkeletonTextCopy *copy)
{
    if (copy->cell != EMBED_NULL)
    {
        g_platform_guard->buf_release(copy->cell, g_skeleton_owner);
        copy->cell = EMBED_NULL;
    }
}
