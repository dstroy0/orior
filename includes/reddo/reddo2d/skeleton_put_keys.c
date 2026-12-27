// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// skeleton_put_keys.c: a run of lines inside of an animation put into the tables of its skeleton. The keys after a
// `time` have its time and its curve. Thus the run grows to whole blocks, from the `time` over it to the next `time`
// after it. The keys of the lines that go out leave the table, and those of the lines that come in take their places
#include "../../platform/platform_pool.h"
#include "memoria_operor/memoria_operor.h"
#include "skeleton_internal.h"
#include "verba_scribo/verba_linea.h"

// the lines that one step of the walk to a `time` reads
#define KEYS_WALK 32u

// The run of a put. `line` is its first line, and `end` is the line after it in the text before the change. `next` is
// the line after it in the text after the change. Then come the animation and the place of its first key. Last are the
// places of the keys that go out in the keys of the animation, in their order, with their count
typedef struct
{
    unsigned int line;
    unsigned int end;
    unsigned int next;
    unsigned int animation;
    unsigned int first;
    unsigned int *places;
    unsigned int gone;
} KeysRun;

// The animation that has the lines from `line` to before `end` inside of its block, with the count of the keys before
// its own in `first_out`. REDDO2D_NONE for none
static unsigned int keys_animation(const Reddo2dSkeleton *skeleton, unsigned int line, unsigned int end,
                                   unsigned int *first_out)
{
    unsigned int found = REDDO2D_NONE;
    unsigned int first = 0u;
    for (unsigned int at = 0u; (found == REDDO2D_NONE) && (at < skeleton->count.animations); at += 1u)
    {
        const Reddo2dAnimation *const animation = &skeleton->animations[at];
        *first_out = first;
        found = ((animation->line < line) && (end <= animation->end_line)) ? at : REDDO2D_NONE;
        first += animation->keys;
    }
    return found;
}

// The first or the last line of the lines from `from` to before `to` whose statement is a `time`, 0 for none. `last` is
// 1 for the last one. The lines come from the reader of `args`. A line that does not read gives REDDO2D_NONE
static unsigned int keys_time_found(const Reddo2dSkeletonCfg *args, unsigned int from, unsigned int to, int last)
{
    PlatformText text;
    platform_text_begun(&text, REDDO2D_FILE_BYTES, platform_owner_place(args->owner), PLATFORM_TIER_TEMPORARY);
    unsigned int found = REDDO2D_NONE;
    if (EMBED_CALL(args->lines, Reddo2dSkeletonLinesCfg, .context = args->context, .first = from, .last = to - 1u,
                   .out = &text.line) &&
        mmgr_line_ok(&text.line))
    {
        found = 0u;
        // the lines of a skeleton are below REDDO2D_FILE_BYTES, which an unsigned int holds
        const unsigned int length = (unsigned int)platform_text_size(&text);
        const char *const bytes = platform_text_bytes(&text);
        unsigned int at = 0u;
        for (unsigned int line = from; (line < to) && (at < length) && (last || (found == 0u)); line += 1u)
        {
            const StatementLine read = statement_line(bytes, length, at);
            found = statement_begins(read, "time") ? line : found;
            at = read.next;
        }
    }
    platform_text_ended(&text);
    return found;
}

// The run of `args` grown to whole blocks of `time`. `come` is the count of the lines that come in. 1, or 0 where a
// line does not read
static int keys_run_grown(const Reddo2dSkeletonCfg *args, KeysRun *run, unsigned int come)
{
    const Reddo2dAnimation *const animation = &args->skeleton->animations[run->animation];
    const unsigned int top = animation->line + 1u;
    unsigned int found = 0u;
    while ((found == 0u) && (run->line > top))
    {
        const unsigned int from = ((run->line - top) > KEYS_WALK) ? (run->line - KEYS_WALK) : top;
        found = keys_time_found(args, from, run->line, 1);
        run->line = (found == 0u) ? from : found;
    }
    // the lines after the run are the same before the change and after it, and the reader has the text after it
    unsigned int left = animation->end_line - run->end;
    run->next = args->line + come;
    unsigned int after = 0u;
    while ((found != REDDO2D_NONE) && (after == 0u) && (left != 0u))
    {
        const unsigned int step = (left < KEYS_WALK) ? left : KEYS_WALK;
        after = keys_time_found(args, run->next, run->next + step, 0);
        const unsigned int passed = (after == 0u) ? step : (after - run->next);
        run->next += passed;
        run->end += passed;
        left -= passed;
    }
    return (found != REDDO2D_NONE) && (after != REDDO2D_NONE);
}

// The lines of the run at `text` read as keys into `made`, in their order. The answer is REDDO2D_READ, or a refusal
static unsigned int keys_read(const Reddo2dSkeletonCfg *args, const KeysRun *run, const char *text, unsigned int length,
                              Reddo2dSkeleton *made)
{
    const Reddo2dSkeleton *const skeleton = args->skeleton;
    made->animations[0] = (Reddo2dAnimation){.first_key = 0u};
    made->count.animations = 1u;
    // the keys name the records of the skeleton, and take the values that they leave out from them
    made->names = skeleton->names;
    made->count.names = skeleton->count.names;
    made->events = skeleton->events;
    made->constraints = skeleton->constraints;
    SkeletonRead read = {.skeleton = made,
                         .text = text,
                         .walk = 2u,
                         .line = run->line - 1u,
                         .headed = 1,
                         .block = SKELETON_ANIMATION,
                         .deform = REDDO2D_NONE};
    const unsigned int answer = skeleton_walked(&read, 0u, length);
    const unsigned int same =
        (answer == REDDO2D_READ)
            ? statement_sorted(made->keys, made->count.keys, EMBED_SIZEOF(Reddo2dKey), skeleton_key_order, args->owner)
            : 0u;
    return (same == REDDO2D_NONE) ? REDDO2D_NO_CELL : ((same != 0u) ? REDDO2D_TWICE : answer);
}

// The time of the last key of the animation of `run` after the put, where the keys of `made` come for those that go
static double keys_duration(const Reddo2dSkeleton *skeleton, const KeysRun *run, const Reddo2dSkeleton *made)
{
    const Reddo2dKey *const keys = &skeleton->keys[run->first];
    const unsigned int count = skeleton->animations[run->animation].keys;
    double last = made->animations[0].duration;
    unsigned int gone = 0u;
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        const int goes = (gone < run->gone) && (run->places[gone] == at);
        gone += goes ? 1u : 0u;
        last = (!goes && (keys[at].time > last)) ? keys[at].time : last;
    }
    return last;
}

// Whether each key of `made` can stand at the place of a key that goes, with the keys beside it in their order: 1, or 0
static int keys_stand(const Reddo2dSkeleton *skeleton, const KeysRun *run, const Reddo2dSkeleton *made)
{
    const Reddo2dKey *const keys = &skeleton->keys[run->first];
    const unsigned int count = skeleton->animations[run->animation].keys;
    int stand = made->count.keys == run->gone;
    for (unsigned int at = 0u; stand && (at < run->gone); at += 1u)
    {
        const unsigned int place = run->places[at];
        const int before = (place != 0u) && ((at == 0u) || (run->places[at - 1u] != (place - 1u)));
        const int after =
            ((place + 1u) < count) && (((at + 1u) == run->gone) || (run->places[at + 1u] != (place + 1u)));
        stand = (!before || (skeleton_key_order(&keys[place - 1u], &made->keys[at]) < 0)) &&
                (!after || (skeleton_key_order(&made->keys[at], &keys[place + 1u]) < 0));
    }
    return stand;
}

// the place of the first of the `count` keys at `keys` that comes after `key` in their order
static unsigned int keys_place(const Reddo2dKey *keys, unsigned int count, const Reddo2dKey *key)
{
    unsigned int low = 0u;
    unsigned int high = count;
    while (low < high)
    {
        const unsigned int middle = low + ((high - low) >> 1u);
        const int before = skeleton_key_order(&keys[middle], key) <= 0;
        low = before ? (middle + 1u) : low;
        high = before ? high : middle;
    }
    return low;
}

// The keys of `made` put for those that go, in the order of the table. The keys between two places move as one run
static void keys_replaced(Reddo2dSkeleton *skeleton, const KeysRun *run, const Reddo2dSkeleton *made)
{
    Reddo2dAnimation *const animation = &skeleton->animations[run->animation];
    Reddo2dKey *const keys = &skeleton->keys[run->first];
    const unsigned int come = made->count.keys;
    if (keys_stand(skeleton, run, made))
    {
        for (unsigned int at = 0u; at < come; at += 1u)
        {
            keys[run->places[at]] = made->keys[at];
        }
        return;
    }
    for (unsigned int at = 0u; at < run->gone; at += 1u)
    {
        const unsigned int first = run->places[at] + 1u;
        const unsigned int end = ((at + 1u) < run->gone) ? run->places[at + 1u] : animation->keys;
        EMBED_CALL(memor.move_down, MemoriaCfg, .dst = &keys[first - (at + 1u)], .src = &keys[first],
                   .bytes = (embed_word)(end - first) * EMBED_SIZEOF(Reddo2dKey));
    }
    const unsigned int stay = animation->keys - run->gone;
    // the keys of the later animations
    const MemoriaCfg later = {.dst = &keys[stay + come],
                              .src = &keys[animation->keys],
                              .bytes = (embed_word)(skeleton->count.keys - run->first - animation->keys) *
                                       EMBED_SIZEOF(Reddo2dKey)};
    if (come > run->gone)
    {
        memor.move_up(&later);
    }
    else if (come < run->gone)
    {
        memor.move_down(&later);
    }
    unsigned int end = stay;
    for (unsigned int left = come; left > 0u; left -= 1u)
    {
        const Reddo2dKey *const key = &made->keys[left - 1u];
        const unsigned int place = keys_place(keys, end, key);
        EMBED_CALL(memor.move_up, MemoriaCfg, .dst = &keys[place + left], .src = &keys[place],
                   .bytes = (embed_word)(end - place) * EMBED_SIZEOF(Reddo2dKey));
        keys[place + left - 1u] = *key;
        end = place;
    }
    // the sums wrap below 0 as unsigned, and a count plus a sum wraps back
    const unsigned int more = come - run->gone;
    skeleton->count.keys += more;
    animation->keys += more;
    // an animation with no key has the place 0
    animation->first_key = (animation->keys != 0u) ? run->first : 0u;
    for (unsigned int at = run->animation + 1u; at < skeleton->count.animations; at += 1u)
    {
        skeleton->animations[at].first_key += (skeleton->animations[at].keys != 0u) ? more : 0u;
    }
}

// The keys of `made`, from the lines at `text`, put into the tables. The answer is REDDO2D_READ, or a refusal with the
// tables as they were
static unsigned int keys_put(Reddo2dSkeleton *skeleton, const KeysRun *run, const char *text, Reddo2dSkeleton *made)
{
    Reddo2dAnimation *const animation = &skeleton->animations[run->animation];
    const unsigned int numbers = skeleton->count.numbers;
    // the keys that go are in the table, and thus the difference is no wrap
    if ((made->count.keys > (skeleton->room.keys - (skeleton->count.keys - run->gone))) ||
        (made->count.numbers > (skeleton->room.numbers - numbers)) ||
        ((made->room.strings - 1u) > (skeleton->room.strings - skeleton->count.strings)))
    {
        return REDDO2D_TABLE_FULL;
    }
    const double duration = keys_duration(skeleton, run, made);
    if (animation->start > duration)
    {
        return REDDO2D_RANGE;
    }
    for (unsigned int at = 0u; at < made->count.keys; at += 1u)
    {
        Reddo2dKey *const key = &made->keys[at];
        (void)skeleton_string_put(skeleton, text, &key->text[0], key->text[1]);
        // the places in the table of numbers are far inside the whole numbers of a double
        key->value[REDDO2D_DEFORM_FIRST] += (key->timeline == REDDO2D_TIMELINE_DEFORM) ? (double)numbers : 0.0;
    }
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = &skeleton->numbers[numbers], .src = made->numbers,
               .bytes = made->count.numbers * EMBED_SIZEOF(float));
    skeleton->count.numbers += made->count.numbers;
    // the lines go first, since the order of two events of one time comes from them
    skeleton_lines_moved(skeleton, run->end, run->next - run->end);
    keys_replaced(skeleton, run, made);
    animation->duration = duration;
    return REDDO2D_READ;
}

// the places of the keys that go with the lines of `run`, in a cell of `owner`: 1, or 0 where there is none
static int keys_gone_found(const Reddo2dSkeleton *skeleton, KeysRun *run, const CellOwner *owner)
{
    const Reddo2dKey *const keys = &skeleton->keys[run->first];
    const unsigned int count = skeleton->animations[run->animation].keys;
    // each key has a line of its own
    const unsigned int most = run->end - run->line;
    run->places = g_platform_guard->temporary_buf_alloc(((embed_word)most + 1u) * EMBED_SIZEOF(unsigned int), owner);
    if (run->places == EMBED_NULL)
    {
        return 0;
    }
    run->gone = 0u;
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        const int goes = (keys[at].line >= run->line) && (keys[at].line < run->end);
        run->places[run->gone] = at;
        run->gone += goes ? 1u : 0u;
    }
    return 1;
}

unsigned int reddo2d_skeleton_keys_put(const Reddo2dSkeletonCfg *args)
{
    unsigned int come = 0u;
    for (unsigned int at = 0u; at < args->length;)
    {
        at = statement_line(args->text, args->length, at).next;
        come += 1u;
    }
    KeysRun run = {.line = args->line, .end = args->line + args->lines_count};
    run.animation = keys_animation(args->skeleton, run.line, run.end, &run.first);
    if ((run.animation == REDDO2D_NONE) || !keys_run_grown(args, &run, come))
    {
        return REDDO2D_UNKNOWN;
    }
    PlatformText text;
    platform_text_begun(&text, REDDO2D_FILE_BYTES, platform_owner_place(args->owner), PLATFORM_TIER_TEMPORARY);
    unsigned int answer = REDDO2D_READ;
    if ((run.next > run.line) && (!EMBED_CALL(args->lines, Reddo2dSkeletonLinesCfg, .context = args->context,
                                              .first = run.line, .last = run.next - 1u, .out = &text.line) ||
                                  !mmgr_line_ok(&text.line)))
    {
        answer = REDDO2D_UNKNOWN;
    }
    // the lines of a skeleton are below REDDO2D_FILE_BYTES, which an unsigned int holds
    const unsigned int length = (unsigned int)platform_text_size(&text);
    const char *const lines = (length != 0u) ? platform_text_bytes(&text) : "";
    Reddo2dSkeletonCounts counts;
    answer = (answer == REDDO2D_READ) ? EMBED_CALL(reddo2d_skeleton.counted, Reddo2dSkeletonCfg, .text = lines,
                                                   .length = length, .counts_out = &counts)
                                      : answer;
    if (answer == REDDO2D_READ)
    {
        counts.animations = 1u;
        // the room of a few lines is far inside an embed_word
        void *const cell = g_platform_guard->temporary_buf_alloc(
            (embed_word)EMBED_CALL(reddo2d_skeleton.bytes, Reddo2dSkeletonCfg, .counts = &counts), args->owner);
        Reddo2dSkeleton made;
        answer = ((cell != EMBED_NULL) && keys_gone_found(args->skeleton, &run, args->owner)) ? REDDO2D_READ
                                                                                              : REDDO2D_NO_CELL;
        if (answer == REDDO2D_READ)
        {
            EMBED_CALL(reddo2d_skeleton.laid, Reddo2dSkeletonCfg, .counts = &counts, .cell = cell, .skeleton = &made);
            answer = keys_read(args, &run, lines, length, &made);
            answer = (answer == REDDO2D_READ) ? keys_put(args->skeleton, &run, lines, &made) : answer;
        }
        if (run.places != EMBED_NULL)
        {
            g_platform_guard->buf_release(run.places, args->owner);
        }
        if (cell != EMBED_NULL)
        {
            g_platform_guard->buf_release(cell, args->owner);
        }
    }
    platform_text_ended(&text);
    return answer;
}
