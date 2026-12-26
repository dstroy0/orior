// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// skeleton_held.c: the keys that a press of the Dopesheet holds, and the edits of a drag of them.
//
// The press gives the place of each of its keys in the skeleton that r2d keeps. Each edit of the drag goes out of that
// skeleton before the next one goes in, and thus the places stay those of the press. The text goes from the one edit to
// the other in one step, with the lines alone that differ between them.
//
// A copy and a paste hold new keys with their lines, and each edit puts them in at the times of that edit
#include "skeleton_held.h"

#include "../../../includes/develop/editor/view.h"
#include "../../../includes/reddo/reddo2d/dopesheet_edit.h"
#include "../../../includes/reddo/reddo2d/skeleton_line.h"
#include "../../../includes/reddo/reddo2d/statement.h"
#include "skeleton_editor.h"
#include "skeleton_sorted.h"
#include "skeleton_text.h"

#include "cellularum_laboro/cellularum_laboro.h"
#include "memoria_operor/memoria_operor.h"

// The hold of a press: the places of its keys, and its keys to put in with their lines. `homes` has the place of each
// of those that stands in the text. Then come the last edit and the next one, and the change of the text between them.
//
// `now` is the place of the last edit. Then come the animation, the view, and the serial of its text after the last
// edit. `begun` is 1 after the first write into the text. `taken` is 1 while the hold has keys, and `made` once the
// cells have their owner. `puts` counts the edits that the text took
typedef struct
{
    PlatformArray places;
    PlatformArray fresh;
    PlatformArray homes;
    PlatformText text;
    Reddo2dDopesheetEdit edits[2];
    Reddo2dDopesheetEdit net;
    unsigned int now;
    unsigned int animation;
    char key[ERR_MSG_MAX_LEN];
    unsigned long long serial;
    int begun;
    int taken;
    int made;
    unsigned int puts;
} SkeletonHeld;

// only the thread of the window reads and writes it
static SkeletonHeld s_held;

// the seconds that a copy moves at the least, half of a place of a time in the text
#define HELD_STILL (0.5 / REDDO2D_DOPESHEET_TICKS)

// The cells of the hold given back, and begun again for a press where `begins`
static void held_cells(int begins)
{
    Reddo2dDopesheetEdit *const edits[3] = {&s_held.edits[0], &s_held.edits[1], &s_held.net};
    for (unsigned int at = 0u; at < 3u; at += 1u)
    {
        const Reddo2dDopesheetEditCfg cell = {.edit = edits[at], .owner = g_skeleton_owner};
        if (s_held.made)
        {
            reddo2d_dopesheet_edit.ended(&cell);
        }
        if (begins)
        {
            reddo2d_dopesheet_edit.begun(&cell);
        }
    }
    if (s_held.made)
    {
        platform_array_ended(&s_held.places);
        platform_array_ended(&s_held.fresh);
        platform_array_ended(&s_held.homes);
        platform_text_ended(&s_held.text);
    }
    if (begins)
    {
        const unsigned int owner = platform_owner_place(g_skeleton_owner);
        platform_array_begun(&s_held.places, sizeof(unsigned int), owner, PLATFORM_TIER_MOVABLE);
        platform_array_begun(&s_held.fresh, sizeof(Reddo2dDopesheetEntry), owner, PLATFORM_TIER_MOVABLE);
        platform_array_begun(&s_held.homes, sizeof(unsigned int), owner, PLATFORM_TIER_MOVABLE);
        platform_text_begun(&s_held.text, REDDO2D_FILE_BYTES, owner, PLATFORM_TIER_MOVABLE);
    }
    s_held.made = begins;
    s_held.taken = 0;
    s_held.begun = 0;
    s_held.now = 0u;
    s_held.puts = 0u;
}

void r2d_skeleton_held_released(void)
{
    held_cells(0);
}

// A read of the keys of the caller in the skeleton of the text: its parameters, and the places that it fills. Then come
// the place of the animation, REDDO2D_NONE until the read finds it, and 1 while each place goes in
typedef struct
{
    const R2dSkeletonHeldCfg *args;
    PlatformArray *places;
    unsigned int animation;
    int whole;
} HeldFound;

// the place of the animation of `args` in the skeleton, REDDO2D_NONE where it has none
static unsigned int held_animation(const Reddo2dSkeleton *skeleton, const R2dSkeletonHeldCfg *args)
{
    return EMBED_CALL(reddo2d_skeleton_line.named, Reddo2dSkeletonLineCfg, .skeleton_read = skeleton,
                      .kind = REDDO2D_SKELETON_ANIMATION, .name = args->animation);
}

// the keys of the caller found in the skeleton of the text, in one pass of the keys of the animation
static void held_found(const Reddo2dSkeleton *skeleton, void *context)
{
    HeldFound *const found = (HeldFound *)context;
    const R2dSkeletonHeldCfg *const args = found->args;
    found->animation = held_animation(skeleton, args);
    if (found->animation == REDDO2D_NONE)
    {
        return;
    }
    const Reddo2dAnimation *const animation = &skeleton->animations[found->animation];
    double least = animation->duration;
    found->whole = 1;
    for (unsigned int at = 0u; found->whole && (at < animation->keys); at += 1u)
    {
        const unsigned int place = animation->first_key + at;
        const Reddo2dKey *const key = &skeleton->keys[place];
        const int takes = (args->kept != NULL) ? args->kept(args->context, skeleton, key)
                                               : EMBED_CALL(r2d_skeleton_sorted.held, R2dSkeletonSortedCfg,
                                                            .src = args->lines_read, .count = args->lines_count,
                                                            .bytes = sizeof(unsigned int), .name = key->line);
        if (takes)
        {
            found->whole = platform_array_appended(found->places, &place);
            least = (key->time < least) ? key->time : least;
        }
    }
    if (args->fps_out != NULL)
    {
        *args->fps_out = skeleton->fps;
    }
    if (args->duration_out != NULL)
    {
        *args->duration_out = animation->duration;
    }
    if (args->least_out != NULL)
    {
        *args->least_out = least;
    }
}

// a line of the text of the view `context` as it is now
static int held_view_line(const Reddo2dDopesheetLinesCfg *args)
{
    // the lines of a skeleton count from 1, and those of a document from 0
    return EMBED_CALL(document_key.lines_read, DocumentKeyCfg, .key = (const char *)args->context,
                      .first = (unsigned long long)args->first - 1ULL, .last = (unsigned long long)args->last - 1ULL,
                      .out = args->out);
}

// The keys at `places` of the animation `animation` read with their lines from the text of the view `key`, into `keys`
// and `text`. With `timelines` 1 each other key of their timelines comes too. The place of each key goes into `homes`
// where it is not NULL. 1, or 0 where a read fails
static int held_lines_taken(const char *key, unsigned int animation, const PlatformArray *places, PlatformArray *keys,
                            PlatformText *text, int timelines, PlatformArray *homes)
{
    const Reddo2dSkeleton *const skeleton = skeleton_text_kept(key);
    unsigned int *const found = dopesheet_array_copied(places, g_skeleton_owner);
    const int whole = (skeleton != NULL) && (found != NULL) &&
                      EMBED_CALL(reddo2d_dopesheet_edit.taken, Reddo2dDopesheetEditCfg, .owner = g_skeleton_owner,
                                 .skeleton_read = skeleton, .animation = animation, .places_read = found,
                                 // the keys of a skeleton are below REDDO2D_KEY_GROUPS
                                 .places_count = (unsigned int)places->count, .lines = held_view_line, .context = key,
                                 .timelines = timelines, .fresh_out = keys, .places_out = homes, .text_out = text);
    if (found != NULL)
    {
        g_platform_guard->buf_release(found, g_skeleton_owner);
    }
    return whole;
}

// room in the skeleton for the `length` bytes of keys at `text`, by the count that the read of a text takes: 1, or 0
static int held_roomed(const char *text, unsigned int length)
{
    Reddo2dSkeletonCounts more;
    return (text != NULL) &&
           (EMBED_CALL(reddo2d_skeleton.counted, Reddo2dSkeletonCfg, .text = text, .length = length,
                       .counts_out = &more) == REDDO2D_READ) &&
           skeleton_text_roomed(s_held.key, &more);
}

// room in the skeleton for the keys of the hold with their lines: 1, or 0
static int held_text_roomed(void)
{
    // a text of keys is below REDDO2D_FILE_BYTES, which an unsigned int holds
    return held_roomed(platform_text_bytes(&s_held.text), (unsigned int)platform_text_size(&s_held.text));
}

// a new hold on the view of `args` with no key yet: 1, or 0 where no view has it
static int held_opened(const R2dSkeletonHeldCfg *args)
{
    DocumentMarks marks;
    held_cells(1);
    if (!document_marks(args->key, &marks))
    {
        return 0;
    }
    EMBED_CALL(cellul.copy, CatenaFinitaCfg, .dst = s_held.key, .src = args->key, .cap = sizeof(s_held.key));
    s_held.serial = marks.serial;
    return 1;
}

unsigned int r2d_skeleton_held_taken(const R2dSkeletonHeldCfg *args)
{
    if ((args->lines_count == 0u) || !held_opened(args))
    {
        r2d_skeleton_held_released();
        return 0u;
    }
    HeldFound found = {.args = args, .places = &s_held.places, .animation = REDDO2D_NONE};
    skeleton_text_used(&(SkeletonTextCfg){.key = args->key, .use = held_found, .context = &found});
    s_held.animation = found.animation;
    s_held.taken = found.whole && (s_held.places.count != 0ULL);
    if (s_held.taken && ((args->copies != 0) || (args->timelines != 0)))
    {
        s_held.taken = held_lines_taken(args->key, found.animation, &s_held.places, &s_held.fresh, &s_held.text,
                                        args->timelines, &s_held.homes) &&
                       held_text_roomed();
    }
    // the keys of a skeleton are below REDDO2D_KEY_GROUPS
    return s_held.taken ? (unsigned int)s_held.places.count : 0u;
}

int r2d_skeleton_held_picked(const R2dSkeletonHeldCfg *args)
{
    if (!held_opened(args))
    {
        r2d_skeleton_held_released();
        return 0;
    }
    HeldFound found = {.args = args, .places = &s_held.places, .animation = REDDO2D_NONE};
    skeleton_text_used(&(SkeletonTextCfg){.key = args->key, .use = held_found, .context = &found});
    s_held.animation = found.animation;
    s_held.taken = found.whole && held_lines_taken(args->key, found.animation, &s_held.places, &s_held.fresh,
                                                   &s_held.text, args->timelines, &s_held.homes);
    return s_held.taken;
}

// the new keys of the caller put into the hold, with the skeleton of the text
static void held_filled(const Reddo2dSkeleton *skeleton, void *context)
{
    const R2dSkeletonHeldCfg *const args = (const R2dSkeletonHeldCfg *)context;
    s_held.animation = held_animation(skeleton, args);
    const unsigned int count = (s_held.animation != REDDO2D_NONE)
                                   ? args->fill(args->context, skeleton, s_held.animation, &s_held.fresh, &s_held.text)
                                   : 0u;
    s_held.taken = (count != 0u) && (s_held.fresh.count == count) && mmgr_line_ok(&s_held.text.line);
    *args->fps_out = skeleton->fps;
}

unsigned int r2d_skeleton_held_given(const R2dSkeletonHeldCfg *args)
{
    if (!held_opened(args))
    {
        r2d_skeleton_held_released();
        return 0u;
    }
    // the context of the read is not const, and the use reads the parameters through it and writes none of them
    skeleton_text_used(&(SkeletonTextCfg){.key = args->key, .use = held_filled, .context = (void *)args});
    s_held.taken = s_held.taken && held_text_roomed();
    // the new keys of a hold are below REDDO2D_KEY_GROUPS
    return s_held.taken ? (unsigned int)s_held.fresh.count : 0u;
}

unsigned int r2d_skeleton_held_read(const R2dSkeletonHeldCfg *args)
{
    PlatformArray places;
    platform_array_begun(&places, sizeof(unsigned int), platform_owner_place(g_skeleton_owner), PLATFORM_TIER_MOVABLE);
    HeldFound found = {.args = args, .places = &places, .animation = REDDO2D_NONE};
    if (args->lines_count != 0u)
    {
        skeleton_text_used(&(SkeletonTextCfg){.key = args->key, .use = held_found, .context = &found});
    }
    // the keys of a skeleton are below REDDO2D_KEY_GROUPS
    const unsigned int count = found.whole ? (unsigned int)places.count : 0u;
    int whole = 0;
    if (count != 0u)
    {
        platform_text_reset(args->text_out);
        whole = platform_array_counted(args->keys_out, 0ULL) &&
                held_lines_taken(args->key, found.animation, &places, args->keys_out, args->text_out, 0, NULL);
    }
    platform_array_ended(&places);
    return whole ? count : 0u;
}

// The line of the text at the press. The last edit has the lines that it took out, and the view has each other line
static int held_line_read(const Reddo2dDopesheetLinesCfg *args)
{
    const Reddo2dDopesheetEdit *const edit = (const Reddo2dDopesheetEdit *)args->context;
    const unsigned int line = EMBED_CALL(reddo2d_dopesheet_edit.before, Reddo2dDopesheetEditCfg, .edit_read = edit,
                                         .line = args->first, .out = args->out, .owner = g_skeleton_owner);
    // the lines of a skeleton count from 1, and those of a document from 0
    return (line == 0u) || EMBED_CALL(document_key.lines_read, DocumentKeyCfg, .key = s_held.key,
                                      .first = (unsigned long long)line - 1ULL, .last = (unsigned long long)line - 1ULL,
                                      .out = args->out);
}

// one input given to the view of the hold: 1, or 0 where the view refuses it
static int held_view_put(const ViewInput *input)
{
    char why[ERR_MSG_MAX_LEN];
    VerbaLinea err_msg = mmgr_line_over(why, sizeof(why));
    return EMBED_CALL(view_input_table.input, ViewInputCfg, .key = s_held.key, .input = input, .err_msg = &err_msg) !=
           0;
}

// The line `row` of the view, counted from 0, after the `count` runs at `runs`. A line that goes out gives the first
// line of its run
static unsigned long long held_row(const Reddo2dDopesheetRun *runs, unsigned int count, unsigned long long row)
{
    unsigned long long now = row;
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        const unsigned long long first = (unsigned long long)runs[at].line - 1ULL;
        const unsigned long long end = first + runs[at].out;
        const int inside = (row >= first) && (row < end) && (runs[at].in != runs[at].out);
        // a run after the row adds nothing, and the sum wraps below 0 as unsigned and back
        now += (row >= end) ? ((unsigned long long)runs[at].in - runs[at].out) : 0ULL;
        now -= inside ? (row - first) : 0ULL;
    }
    return now;
}

// The runs of the change written into the view from the last to the first, so that the line of each stays true. Then
// the cursor goes back to its line. 1, or 0 where a cell fails or the view refuses a run
static int held_written(void)
{
    // the runs of an edit are below the lines of its text
    const unsigned int count = (unsigned int)s_held.net.runs.count;
    if (count == 0u)
    {
        return 1;
    }
    const size_t bytes = (size_t)platform_text_size(&s_held.net.text);
    Reddo2dDopesheetRun *const runs = dopesheet_array_copied(&s_held.net.runs, g_skeleton_owner);
    char *const text = g_platform_guard->temporary_buf_alloc(bytes + 1u, g_skeleton_owner);
    int whole =
        (runs != NULL) && (text != NULL) && ((bytes == 0u) || platform_text_read(&s_held.net.text, 0ULL, text, bytes));
    Position cursor = {0ULL, 0ULL};
    const int placed = EMBED_CALL(view_cursor_table.cursor, ViewCursorCfg, .key = s_held.key, .cursor = &cursor);
    for (unsigned int left = count; whole && (left > 0u); left -= 1u)
    {
        const Reddo2dDopesheetRun *const run = &runs[left - 1u];
        const unsigned long long first = (unsigned long long)run->line - 1ULL;
        const ViewInput replaced = {.type = VIEW_REPLACE,
                                    .text = text + run->to,
                                    .length = run->put,
                                    .from = {first, 0ULL},
                                    .to = {first + run->out, 0ULL},
                                    .drag = s_held.begun ? VIEW_DRAG_MOVED : VIEW_DRAG_BEGUN};
        whole = held_view_put(&replaced);
        s_held.begun = s_held.begun || whole;
    }
    if (whole && placed)
    {
        (void)held_view_put(
            &(ViewInput){.type = VIEW_POSITION, .row = held_row(runs, count, cursor.line), .column = cursor.col});
    }
    if (text != NULL)
    {
        g_platform_guard->buf_release(text, g_skeleton_owner);
    }
    if (runs != NULL)
    {
        g_platform_guard->buf_release(runs, g_skeleton_owner);
    }
    return whole;
}

// What an edit of the hold puts into the text. First come the places of the keys that it changes or that go, with their
// count. Then come the keys that come in, with their count and their lines. `replaces` is 1 where the keys at the
// places go out for those, and `own` 1 for a paste. Last come the write and its shift
typedef struct
{
    const unsigned int *places;
    unsigned int places_count;
    const Reddo2dDopesheetEntry *fresh;
    unsigned int fresh_count;
    const char *text;
    unsigned int length;
    int replaces;
    int own;
    unsigned int write;
    double shift;
} HeldPut;

// The edit `put` of `args` in the skeleton `skeleton` and in the text. The lines of the keys go into `lines`, first
// those at the places, then those that come in. 1, or 0 where the edit does not take the text, and the skeleton is then
// as it was
static int held_changed(const R2dSkeletonHeldCfg *args, Reddo2dSkeleton *skeleton, const HeldPut *put,
                        unsigned int *lines)
{
    Reddo2dDopesheetEdit *const before = &s_held.edits[s_held.now];
    Reddo2dDopesheetEdit *const after = &s_held.edits[s_held.now ^ 1u];
    if (!EMBED_CALL(reddo2d_dopesheet_edit.applied, Reddo2dDopesheetEditCfg, .edit_read = before, .skeleton = skeleton,
                    .owner = g_skeleton_owner, .back = 1))
    {
        skeleton_text_lost();
        return 0;
    }
    after->near_line = before->near_line;
    after->near_tick = before->near_tick;
    const int made = EMBED_CALL(reddo2d_dopesheet_edit.made, Reddo2dDopesheetEditCfg, .edit = after,
                                .owner = g_skeleton_owner, .skeleton_read = skeleton, .animation = s_held.animation,
                                .places_read = put->places, .places_count = put->places_count, .lines_out = lines,
                                .fresh_read = put->fresh, .fresh_count = put->fresh_count, .fresh_text = put->text,
                                .fresh_length = put->length, .own = put->own, .replaces = put->replaces,
                                .write = put->write, .shift = put->shift, .pivot = args->pivot, .factor = args->factor,
                                .shape = args->shape, .lines = held_line_read, .context = before) &&
                     EMBED_CALL(reddo2d_dopesheet_edit.netted, Reddo2dDopesheetEditCfg, .edit_before = before,
                                .edit_read = after, .net = &s_held.net, .owner = g_skeleton_owner);
    const int stands = EMBED_CALL(reddo2d_dopesheet_edit.applied, Reddo2dDopesheetEditCfg,
                                  .edit_read = made ? after : before, .skeleton = skeleton, .owner = g_skeleton_owner);
    const int written = made && stands && held_written();
    s_held.now ^= made ? 1u : 0u;
    // the skeleton and the text are one while each step goes well. A text whose start is past its last key does not
    // read, and the next use then reads it and says so
    const Reddo2dAnimation *const animation = &skeleton->animations[s_held.animation];
    if (!stands || (made && !written) || (animation->start > animation->duration))
    {
        skeleton_text_lost();
    }
    else if (written)
    {
        skeleton_text_followed(s_held.key);
    }
    DocumentMarks marks;
    s_held.taken = !written || document_marks(s_held.key, &marks);
    s_held.serial = (written && s_held.taken) ? marks.serial : s_held.serial;
    s_held.puts += written ? 1u : 0u;
    return written;
}

// the skeleton that r2d keeps for an edit of the hold, NULL where the text changed since the last edit
static Reddo2dSkeleton *held_skeleton(void)
{
    DocumentMarks marks;
    const int same = s_held.taken && document_marks(s_held.key, &marks) && (marks.serial == s_held.serial);
    return same ? skeleton_text_kept(s_held.key) : NULL;
}

int r2d_skeleton_held_edited(const R2dSkeletonHeldCfg *args)
{
    Reddo2dSkeleton *const skeleton = held_skeleton();
    if (skeleton == NULL)
    {
        return 0;
    }
    // the keys of a skeleton are below REDDO2D_KEY_GROUPS. A hold has the lines of each key of it, or new keys alone
    const unsigned int named = (unsigned int)s_held.places.count;
    const unsigned int count = (named != 0u) ? named : (unsigned int)s_held.fresh.count;
    unsigned int *const places = dopesheet_array_copied(&s_held.places, g_skeleton_owner);
    Reddo2dDopesheetEntry *const fresh = dopesheet_array_copied(&s_held.fresh, g_skeleton_owner);
    unsigned int *const lines =
        g_platform_guard->temporary_buf_alloc(((size_t)count + 1u) * sizeof(unsigned int), g_skeleton_owner);
    const char *const text = platform_text_bytes(&s_held.text);
    // A copy puts the new keys in and leaves the keys of the hold. A copy that stays on its key is no copy
    const int still = (args->shift < HELD_STILL) && (args->shift > -HELD_STILL);
    const int puts = ((args->write == REDDO2D_DOPESHEET_COPIED) && !still) || (named == 0u);
    const HeldPut put = {.places = places,
                         .places_count = puts ? 0u : named,
                         .fresh = fresh,
                         .fresh_count = puts ? (unsigned int)s_held.fresh.count : 0u,
                         .text = text,
                         // a text of keys is below REDDO2D_FILE_BYTES, which an unsigned int holds
                         .length = (unsigned int)platform_text_size(&s_held.text),
                         .own = named == 0u,
                         .write = args->write,
                         .shift = args->shift};
    const int written = (places != NULL) && (fresh != NULL) && (lines != NULL) && (text != NULL) &&
                        held_changed(args, skeleton, &put, lines);
    if (written)
    {
        unsigned int stands = 0u;
        for (unsigned int at = 0u; at < count; at += 1u)
        {
            args->lines_out[stands] = lines[at];
            // a key with a line adds it, and a deleted key adds nothing
            stands += (lines[at] != REDDO2D_NONE) ? 1u : 0u;
        }
        *args->lines_count_out = stands;
    }
    void *const cells[3] = {lines, fresh, places};
    for (unsigned int at = 0u; at < 3u; at += 1u)
    {
        if (cells[at] != NULL)
        {
            g_platform_guard->buf_release(cells[at], g_skeleton_owner);
        }
    }
    return written;
}

unsigned int r2d_skeleton_held_keys(const R2dSkeletonHeldCfg *args)
{
    const unsigned long long bytes = platform_text_size(&s_held.text);
    if (!s_held.taken || (s_held.fresh.count > args->entries_room) || (bytes > args->text_room) ||
        ((bytes != 0ULL) && !platform_text_read(&s_held.text, 0ULL, args->lines_text_out, bytes)))
    {
        return REDDO2D_NONE;
    }
    int whole = 1;
    // the count is at most the room of the caller, which an unsigned int holds
    const unsigned int count = (unsigned int)s_held.fresh.count;
    for (unsigned int at = 0u; whole && (at < count); at += 1u)
    {
        whole = platform_array_read(&s_held.fresh, at, &args->entries_out[at]);
    }
    *args->length_out = (unsigned int)bytes;
    return whole ? count : REDDO2D_NONE;
}

// The state of a replace. First come its parameters, the keys of the hold at the press, and the place of each with
// their count. `seen` is 1 for each of those that a key of the caller has the line of. Then come the places of the keys
// that go out, and the keys that come in with their lines. `from` is the place in the keys of the caller of each key
// that comes in
typedef struct
{
    const R2dSkeletonHeldCfg *args;
    const Reddo2dDopesheetEntry *press;
    const unsigned int *homes;
    unsigned int count;
    unsigned int *seen;
    unsigned int *places;
    unsigned int gone;
    Reddo2dDopesheetEntry *fresh;
    unsigned int *from;
    unsigned int come;
    PlatformText text;
} HeldReplace;

// The place among the `count` keys at `press` of the key whose statement is at `line`, REDDO2D_NONE for none. The keys
// lie in the order of the text
static unsigned int held_press_found(const Reddo2dDopesheetEntry *press, unsigned int count, unsigned int line)
{
    unsigned int low = 0u;
    unsigned int high = count;
    while (low < high)
    {
        const unsigned int middle = low + ((high - low) >> 1u);
        const int below = press[middle].statement < line;
        low = below ? (middle + 1u) : low;
        high = below ? high : middle;
    }
    return ((low < count) && (press[low].statement == line)) ? low : REDDO2D_NONE;
}

// whether the key `now` is still the key `press`, but for its selection and its line after a write
static int held_same(const Reddo2dDopesheetEntry *press, const Reddo2dDopesheetEntry *now)
{
    Reddo2dDopesheetEntry one = *press;
    Reddo2dDopesheetEntry other = *now;
    one.selected = 0u;
    one.line = 0u;
    other.selected = 0u;
    other.line = 0u;
    return EMBED_CALL(memor.cmp, MemoriaCfg, .src = &one, .other = &other, .bytes = sizeof(one)) == 0;
}

// the time of the key `entry` after the write of `args`
static double held_time(const R2dSkeletonHeldCfg *args, const Reddo2dDopesheetEntry *entry)
{
    const double scaled = args->pivot + ((entry->time - args->pivot) * args->factor);
    const double moved = (args->write == REDDO2D_DOPESHEET_SCALED) ? scaled : (entry->time + args->shift);
    const double time = ((entry->selected != 0u) && (args->write != REDDO2D_DOPESHEET_DELETED)) ? moved : entry->time;
    return (time > 0.0) ? time : 0.0;
}

// The key `at` of the caller put into the keys that come in, with its lines from `from` to before `to` of them
static void held_piece_put(HeldReplace *replace, unsigned int at, unsigned int line, unsigned int from, unsigned int to,
                           unsigned int lines)
{
    const R2dSkeletonHeldCfg *const args = replace->args;
    const Reddo2dDopesheetEntry *const entry = &args->entries[at];
    Reddo2dDopesheetEntry *const fresh = &replace->fresh[replace->come];
    *fresh = *entry;
    fresh->time = held_time(args, entry);
    fresh->statement = line;
    // a text of keys is below REDDO2D_FILE_BYTES, which an unsigned int holds
    fresh->from = (unsigned int)platform_text_size(&replace->text);
    fresh->bytes = to - from;
    fresh->lines = lines;
    fresh->lead = (from == entry->from) ? entry->lead : 0u;
    (void)mmgr_line_put_n(&replace->text.line, args->lines_text + from, to - from);
    replace->from[replace->come] = at;
    replace->come += 1u;
}

// The key `at` of the caller put into the keys that come in, at the line `line` of the text. A key of the draw order
// has a statement for each `slot` that moves, and each of them comes in as a key of its own
static void held_entry_put(HeldReplace *replace, unsigned int at, unsigned int line)
{
    const Reddo2dDopesheetEntry *const entry = &replace->args->entries[at];
    const char *const text = replace->args->lines_text;
    const unsigned int end = entry->from + entry->bytes;
    unsigned int from = entry->from;
    unsigned int lines = 0u;
    unsigned int statements = 0u;
    for (unsigned int walk = from; (entry->timeline == REDDO2D_TIMELINE_DRAWORDER) && (walk < end);)
    {
        const StatementLine read = statement_line(text, end, walk);
        const int states = (read.length != 0u) && (read.text[0] != ';');
        if (states && (statements != 0u))
        {
            held_piece_put(replace, at, line, from, walk, lines);
            from = walk;
            lines = 0u;
        }
        statements += (unsigned int)states;
        lines += 1u;
        walk = read.next;
    }
    held_piece_put(replace, at, line, from, end, (statements != 0u) ? lines : entry->lines);
}

// the keys of the caller that changed, or that the write changes, put into the lists of the replace. A key of the hold
// that the caller has no more goes out
static void held_listed(HeldReplace *replace)
{
    const R2dSkeletonHeldCfg *const args = replace->args;
    for (unsigned int at = 0u; at < args->entries_count; at += 1u)
    {
        const Reddo2dDopesheetEntry *const entry = &args->entries[at];
        // no statement of a key is at the line 0
        const unsigned int home = held_press_found(replace->press, replace->count, entry->statement);
        const int stood = home != REDDO2D_NONE;
        const int first = stood && (replace->seen[home] == 0u);
        const int selected = entry->selected != 0u;
        if (stood)
        {
            replace->seen[home] = 1u;
        }
        if (first && !selected && held_same(&replace->press[home], entry))
        {
            continue;
        }
        if (first)
        {
            replace->places[replace->gone] = replace->homes[home];
            replace->gone += 1u;
        }
        if (!selected || (args->write != REDDO2D_DOPESHEET_DELETED))
        {
            held_entry_put(replace, at, stood ? entry->statement : REDDO2D_NONE);
        }
    }
    for (unsigned int home = 0u; home < replace->count; home += 1u)
    {
        replace->places[replace->gone] = replace->homes[home];
        // a key that the caller has adds nothing
        replace->gone += (replace->seen[home] == 0u) ? 1u : 0u;
    }
}

int r2d_skeleton_held_replaced(const R2dSkeletonHeldCfg *args)
{
    if (held_skeleton() == NULL)
    {
        return 0;
    }
    // a key has a statement on one of its lines at the least, and each statement can come in
    size_t room = s_held.homes.count + 1u;
    for (unsigned int at = 0u; at < args->entries_count; at += 1u)
    {
        room += (args->entries[at].timeline == REDDO2D_TIMELINE_DRAWORDER) ? args->entries[at].lines : 1u;
    }
    Reddo2dDopesheetEntry *const press = dopesheet_array_copied(&s_held.fresh, g_skeleton_owner);
    unsigned int *const homes = dopesheet_array_copied(&s_held.homes, g_skeleton_owner);
    // the marks of the keys at the press, the places that go, the keys that come, and then the lines of both
    unsigned int *const lists =
        g_platform_guard->temporary_buf_alloc(5u * room * sizeof(unsigned int), g_skeleton_owner);
    Reddo2dDopesheetEntry *const fresh =
        g_platform_guard->temporary_buf_alloc(room * sizeof(Reddo2dDopesheetEntry), g_skeleton_owner);
    HeldReplace replace = {.args = args,
                           .press = press,
                           .homes = homes,
                           // the keys of a hold are below REDDO2D_KEY_GROUPS
                           .count = (unsigned int)s_held.homes.count,
                           .seen = lists,
                           .places = lists + room,
                           .fresh = fresh,
                           .from = lists + (2u * room)};
    platform_text_begun(&replace.text, REDDO2D_FILE_BYTES, platform_owner_place(g_skeleton_owner),
                        PLATFORM_TIER_TEMPORARY);
    int written =
        (press != NULL) && (homes != NULL) && (lists != NULL) && (fresh != NULL) && (replace.text.cell != NULL);
    if (written)
    {
        EMBED_CALL(memor.set, MemoriaCfg, .dst = replace.seen, .val = 0, .bytes = room * sizeof(unsigned int));
        held_listed(&replace);
        unsigned int *const lines = lists + (3u * room);
        // The tables take the keys of the first edit, and each later edit of the hold has room by it. A read into
        // larger tables is right only while no edit is in the skeleton
        const int roomed =
            (s_held.puts != 0u) || held_roomed(replace.text.cell, (unsigned int)platform_text_size(&replace.text));
        Reddo2dSkeleton *const skeleton = roomed ? held_skeleton() : NULL;
        // the places go to the edit in the order of the table
        const unsigned int sorted = EMBED_CALL(r2d_skeleton_sorted.lines, R2dSkeletonSortedCfg, .dst = replace.places,
                                               .count = replace.gone, .owner = g_skeleton_owner);
        const HeldPut put = {.places = replace.places,
                             .places_count = replace.gone,
                             .fresh = fresh,
                             .fresh_count = replace.come,
                             .text = replace.text.cell,
                             .length = (unsigned int)platform_text_size(&replace.text),
                             .replaces = 1,
                             .write = (args->write == REDDO2D_DOPESHEET_DELETED) ? REDDO2D_DOPESHEET_DELETED
                                                                                 : REDDO2D_DOPESHEET_MOVED};
        s_held.begun = s_held.begun || (args->joins != 0);
        written = (skeleton != NULL) && (sorted == replace.gone) && mmgr_line_ok(&replace.text.line) &&
                  held_changed(args, skeleton, &put, lines);
        for (unsigned int at = 0u; written && (at < args->entries_count); at += 1u)
        {
            args->entries[at].line = REDDO2D_NONE;
        }
        for (unsigned int at = 0u; written && (at < replace.come); at += 1u)
        {
            unsigned int *const line = &args->entries[replace.from[at]].line;
            // a key of more statements has the line of the first
            *line = (*line == REDDO2D_NONE) ? lines[replace.gone + at] : *line;
        }
    }
    platform_text_ended(&replace.text);
    void *const cells[4] = {fresh, lists, homes, press};
    for (unsigned int at = 0u; at < 4u; at += 1u)
    {
        if (cells[at] != NULL)
        {
            g_platform_guard->buf_release(cells[at], g_skeleton_owner);
        }
    }
    return written;
}

unsigned int r2d_skeleton_held_followed(const R2dSkeletonHeldCfg *args)
{
    if (s_held.puts != 1u)
    {
        return 0u;
    }
    Reddo2dDopesheetRun *const runs = dopesheet_array_copied(&s_held.net.runs, g_skeleton_owner);
    Reddo2dDopesheetEntry *const press = dopesheet_array_copied(&s_held.fresh, g_skeleton_owner);
    unsigned int stays = 0u;
    for (unsigned int at = 0u; (runs != NULL) && (press != NULL) && (at < args->lines_count); at += 1u)
    {
        const unsigned int line = args->lines_out[at];
        // the runs of an edit and the keys of a hold are below the lines of a text
        const int held = held_press_found(press, (unsigned int)s_held.fresh.count, line) != REDDO2D_NONE;
        // a line of the text is far inside an unsigned int
        args->lines_out[stays] =
            (unsigned int)held_row(runs, (unsigned int)s_held.net.runs.count, (unsigned long long)line - 1ULL) + 1u;
        stays += held ? 0u : 1u;
    }
    void *const cells[2] = {press, runs};
    for (unsigned int at = 0u; at < 2u; at += 1u)
    {
        if (cells[at] != NULL)
        {
            g_platform_guard->buf_release(cells[at], g_skeleton_owner);
        }
    }
    return stays;
}
