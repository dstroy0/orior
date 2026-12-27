// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// dopesheet_edit_test.c: the check of an edit of keys in the skeleton and in the text. Each round makes an animation of
// keys at random and drags some of them through several edits. After each edit, the skeleton in memory equals a fresh
// read of the text, table by table. The text equals the text that a write of the whole animation gives. The last edit
// of a drag goes out again, and the text and the skeleton are then as they were at the press.
//
// A drag moves the keys, scales them, deletes them or copies them, or it pastes copies of them onto bones at random. A
// drag of the Graph changes the keys at their lines. The first key of an animation with no key goes in too
#include "../../../../../../includes/platform/platform.h"
#include "../../../../../../includes/reddo/reddo2d/dopesheet_edit.h"
#include "../../../ui/cli/cli_check.h"

#include "memoria_operor/memoria_operor.h"

#define CHECK_CELL_DOUBLES (1u << 18u)
#define CHECK_TEXT (1u << 16u)
#define CHECK_KEYS 512u
#define CHECK_ROUNDS 300u
#define CHECK_MOVES 6u
#define CHECK_FRAMES 14u
// the numbers and the strings that the new keys of a drag take at most
#define CHECK_MORE 4096u
// a drag that pastes, after the writes of dopesheet.h
#define CHECK_PASTES 4u
// a drag that changes the values, the curves, the handles and the times of its keys, as the Graph does
#define CHECK_CHANGES 5u

// a text of the check, its length, and the skeleton that a read of it gives
typedef struct
{
    char text[CHECK_TEXT];
    unsigned int length;
    double cell[CHECK_CELL_DOUBLES];
    Reddo2dSkeleton skeleton;
} CheckText;

// the text at the press, the text that the edits change, and the text of a write of the whole animation
static CheckText s_press;
static CheckText s_live;
static CheckText s_whole;
static Reddo2dDopesheetEntry s_entries[CHECK_KEYS];

// the text that the reads of an edit take, with the edit that is in it now
typedef struct
{
    const CheckText *text;
    const Reddo2dDopesheetEdit *edit;
    unsigned int reads;
} CheckLines;

static CheckLines s_lines;
static unsigned long long s_random = 88172645463325252ULL;
// 1 while the texts have automatic keys, and 1 while they have event keys with a string
static int s_automatic;
static int s_strings;

// the next number at random below `bound`, from a xorshift of 64 bits
static unsigned int random_below(unsigned int bound)
{
    s_random ^= s_random << 13u;
    s_random ^= s_random >> 7u;
    s_random ^= s_random << 17u;
    // the remainder is below the bound, which an unsigned int holds
    return (unsigned int)((s_random >> 11u) % bound);
}

// the text of `held` read into its skeleton: 1 where it reads whole
static int text_read(CheckText *held)
{
    Reddo2dSkeletonCounts counts;
    unsigned int line = 0u;
    if ((EMBED_CALL(reddo2d_skeleton.counted, Reddo2dSkeletonCfg, .text = held->text, .length = held->length,
                    .counts_out = &counts) != REDDO2D_READ) ||
        (EMBED_CALL(reddo2d_skeleton.bytes, Reddo2dSkeletonCfg, .counts = &counts) > EMBED_SIZEOF(held->cell)))
    {
        return 0;
    }
    // the room of the new keys of a drag
    counts.keys += CHECK_KEYS;
    counts.numbers += CHECK_MORE;
    counts.strings += CHECK_MORE;
    if (EMBED_CALL(reddo2d_skeleton.bytes, Reddo2dSkeletonCfg, .counts = &counts) > EMBED_SIZEOF(held->cell))
    {
        return 0;
    }
    EMBED_CALL(reddo2d_skeleton.laid, Reddo2dSkeletonCfg, .counts = &counts, .cell = held->cell,
               .skeleton = &held->skeleton);
    const unsigned int answer =
        EMBED_CALL(reddo2d_skeleton.read, Reddo2dSkeletonCfg, .text = held->text, .length = held->length,
                   .skeleton = &held->skeleton, .owner = g_view_owner, .line_out = &line);
    return answer == REDDO2D_READ;
}

// the line `line` from 1 of the text `held`, or the end of the text past the last one
static const char *line_at(const CheckText *held, unsigned int line)
{
    const char *at = held->text;
    const char *const end = held->text + held->length;
    for (unsigned int each = 1u; (each < line) && (at < end); each += 1u)
    {
        const char *const next =
            EMBED_CALL(memor.chr, MemoriaCfg, .src = at, .val = '\n', .bytes = (embed_word)(end - at));
        at = (next != EMBED_NULL) ? (next + 1) : end;
    }
    return at;
}

static int lines_read(const Reddo2dSkeletonLinesCfg *args)
{
    CheckLines *const from = (CheckLines *)args->context;
    from->reads += 1u;
    const unsigned int now = EMBED_CALL(reddo2d_dopesheet_edit.before, Reddo2dDopesheetEditCfg, .edit_read = from->edit,
                                        .line = args->first, .out = args->out, .owner = g_view_owner);
    if (now != 0u)
    {
        const char *const first = line_at(from->text, now);
        const char *const end = from->text->text + from->text->length;
        const char *const stop =
            EMBED_CALL(memor.chr, MemoriaCfg, .src = first, .val = '\n', .bytes = (embed_word)(end - first));
        (void)mmgr_line_put_n(args->out, first, (embed_word)(((stop != EMBED_NULL) ? stop : end) - first));
    }
    return args->first == args->last;
}

// 1 where the `count` records of `bytes` bytes at `one` are those at `other`
static int table_same(const void *one, const void *other, unsigned int count, embed_word bytes)
{
    return (count == 0u) ||
           (EMBED_CALL(memor.cmp, MemoriaCfg, .src = one, .other = other, .bytes = count * bytes) == 0);
}

// 1 where the two keys are one. The offsets of a deform key can lie at two places of the numbers. The string of an
// event key can lie at two places of the strings
static int key_same(const Reddo2dSkeleton *one, const Reddo2dSkeleton *other, unsigned int at)
{
    Reddo2dKey keys[2] = {one->keys[at], other->keys[at]};
    int same = 1;
    if (keys[0].timeline == REDDO2D_TIMELINE_DEFORM)
    {
        // the place and the count of the offsets of a key are whole numbers below the numbers of the text
        const float *const offsets = &one->numbers[(unsigned int)keys[0].value[REDDO2D_DEFORM_FIRST]];
        const float *const others = &other->numbers[(unsigned int)keys[1].value[REDDO2D_DEFORM_FIRST]];
        same = table_same(offsets, others, (unsigned int)keys[0].value[REDDO2D_DEFORM_COUNT], EMBED_SIZEOF(float));
        keys[0].value[REDDO2D_DEFORM_FIRST] = 0.0;
        keys[1].value[REDDO2D_DEFORM_FIRST] = 0.0;
    }
    same = same && ((keys[0].text[0] == 0u) == (keys[1].text[0] == 0u)) && (keys[0].text[1] == keys[1].text[1]) &&
           table_same(&one->strings[keys[0].text[0]], &other->strings[keys[1].text[0]], keys[0].text[1], 1u);
    keys[0].text[0] = keys[1].text[0];
    return same && table_same(&keys[0], &keys[1], 1u, EMBED_SIZEOF(Reddo2dKey));
}

// 1 where each table of `one` is that of `other`
static int skeleton_same(const Reddo2dSkeleton *one, const Reddo2dSkeleton *other)
{
    int same =
        (one->count.keys == other->count.keys) && (one->count.animations == other->count.animations) &&
        table_same(one->bones, other->bones, one->count.bones, EMBED_SIZEOF(Reddo2dBone)) &&
        table_same(one->slots, other->slots, one->count.slots, EMBED_SIZEOF(Reddo2dSlot)) &&
        table_same(one->events, other->events, one->count.events, EMBED_SIZEOF(Reddo2dEvent)) &&
        table_same(one->attachments, other->attachments, one->count.attachments, EMBED_SIZEOF(Reddo2dAttachment)) &&
        table_same(one->animations, other->animations, one->count.animations, EMBED_SIZEOF(Reddo2dAnimation));
    for (unsigned int at = 0u; same && (at < one->count.keys); at += 1u)
    {
        same = key_same(one, other, at);
    }
    return same;
}

// the timelines of the check, each a statement of a key with one number or a second one
static const char *const s_timelines[] = {
    "a.rotate(deg ", "a.translate(px ",      "b.rotate(deg ",  "b.scale(",       "c.shear(deg ",
    "a.s.alpha(",    "a.s.attachment(sheet", "a.s.draworder(", "a.t.draworder(", "a.s.deform(sheet",
    "event beat",    "draworder a.t a.s",    "draworder a.t"};
#define CHECK_TIMELINES 13u

// A curve of its own or a state at random onto `out`, for a key at `time` with `curves` curves. The next key stands at
// most a frame of 0.1 seconds later, and the handles lie inside that
static void curve_put(VerbaLinea *out, double time, unsigned int curves)
{
    const unsigned int kind = random_below(6u);
    mmgr_line_put(out, (kind == 1u) ? " curve stepped" : ((kind == 2u) ? " curve linear" : ""));
    if (kind == 3u)
    {
        mmgr_line_put(out, " curve bezier");
        for (unsigned int at = 0u; at < (4u * curves); at += 1u)
        {
            const double part = (double)random_below(100u) / 1000.0;
            mmgr_line_ch(out, ' ');
            mmgr_line_general(out, ((at & 1u) == 0u) ? (time + part) : (part * 40.0), 7u, 0u, EMBED_FALSE);
        }
    }
    mmgr_line_put(out, (s_automatic && (random_below(5u) == 0u)) ? " automatic" : "");
    mmgr_line_put(out, (random_below(7u) == 0u) ? " separate" : "");
}

// a key of the timeline `timeline` at the time `time` onto `out`, with the lines under it
static void key_put(VerbaLinea *out, unsigned int timeline, double time)
{
    mmgr_line_put(out, s_timelines[timeline]);
    if (timeline < 6u)
    {
        const int two = (timeline == 1u) || (timeline == 3u) || (timeline == 4u);
        const double whole = (timeline == 5u) ? 10.0 : 1.0;
        mmgr_line_general(out, (double)random_below(10u) / whole, 6u, 0u, EMBED_FALSE);
        mmgr_line_put(out, two ? " " : "");
        mmgr_line_put(out, two ? "3" : "");
        mmgr_line_put(out, ")");
        curve_put(out, time, two ? 2u : 1u);
    }
    else
    {
        mmgr_line_put(out, (timeline == 7u) ? "1)" : ((timeline == 8u) ? "-1)" : ((timeline >= 10u) ? "" : ")")));
        const int strings = s_strings && (timeline == 10u) && (random_below(2u) == 0u);
        mmgr_line_put(out, strings ? " string \"heel " : "");
        mmgr_line_put(out, strings ? ((random_below(2u) == 0u) ? "left\"" : "right foot\"") : "");
    }
    mmgr_line_ch(out, '\n');
    if (timeline == 9u)
    {
        mmgr_line_put(out, "vertices 1 ");
        mmgr_line_general(out, (double)random_below(9u), 6u, 0u, EMBED_FALSE);
        mmgr_line_put(out, "\nvertices 2 3\n");
    }
    mmgr_line_put(out, (random_below(9u) == 0u) ? "; a word under a key\n" : "");
}

// An animation at random onto `out`, with its keys at frames of 0.1 seconds
static void animation_put(VerbaLinea *out, const char *name)
{
    mmgr_line_put(out, "animation ");
    mmgr_line_put(out, name);
    mmgr_line_put(out, "\n; the head\n");
    for (unsigned int frame = 0u; frame < CHECK_FRAMES; frame += 1u)
    {
        unsigned int keyed = 0u;
        for (unsigned int timeline = 0u; timeline < CHECK_TIMELINES; timeline += 1u)
        {
            if (random_below(3u) != 0u)
            {
                continue;
            }
            const double time = (double)frame / 10.0;
            if (keyed == 0u)
            {
                const unsigned int curve = random_below(5u);
                mmgr_line_put(out, "time ");
                mmgr_line_general(out, time, 6u, 0u, EMBED_FALSE);
                mmgr_line_put(out, (curve == 1u) ? " curve stepped"
                                                 : ((curve == 2u) ? " curve bezier 0.2 0.1 0.6 0.9" : ""));
                mmgr_line_put(out, "\n");
                mmgr_line_put(out, (random_below(6u) == 0u) ? "; a word before a key\n\n" : "");
            }
            key_put(out, timeline, time);
            keyed += 1u;
        }
    }
    mmgr_line_put(out, "end\n");
}

// a skeleton at random with two animations into `held`, and records after the first of them
static void text_made(CheckText *held)
{
    VerbaLinea out = mmgr_line_over(held->text, EMBED_SIZEOF(held->text));
    mmgr_line_put(&out,
                  "skeleton d\nfps 10\nbone a\nbone b\nbone c\nslot a.s\nslot a.t\nevent beat\nskin default\n"
                  "attachment a.s.sheet mesh\nuvs 0 0 1 0 1 1\ntriangles 0 1 2\nvertices 0 0 8 0 8 8\nend\nend\n");
    animation_put(&out, "walk");
    mmgr_line_put(&out, "event late string \"left foot\" audio step.wav\n");
    animation_put(&out, "run");
    // the text is below CHECK_TEXT bytes
    held->length = (unsigned int)out.at;
}

// The new keys of a drag: the keys that the edit took at the press, with their lines. A paste has the records that they
// go onto too, EMBED_NULL for their own
typedef struct
{
    Reddo2dDopesheetEntry keys[CHECK_KEYS];
    unsigned int count;
    char text[CHECK_TEXT];
    unsigned int length;
    Reddo2dDopesheetEntry from[CHECK_KEYS];
    unsigned int from_count;
    char from_text[CHECK_TEXT];
    const char *onto[CHECK_KEYS];
    unsigned int lost;
} CheckFresh;

static CheckFresh s_fresh;

// A change of a key in a drag of the Graph. It has what the change does, the number that it takes, and the seconds that
// it moves the key
typedef struct
{
    unsigned int kind;
    double number;
    double shift;
} CheckChange;

static CheckChange s_changes[CHECK_KEYS];

// The change `change` made on the key `entry` of the `count` keys at `entries`, whose lines are the `length` bytes at
// `text`. The answer is the new length, 0 where the change has no room
static unsigned int key_changed(const CheckChange *change, Reddo2dDopesheetEntry *entries, unsigned int count,
                                unsigned int entry, char *text, unsigned int length)
{
    unsigned int end = length;
    const Reddo2dDopesheetCfg args = {.entries = entries,
                                      .entries_count = count,
                                      .entry = entry,
                                      .curve = change->kind % 3u,
                                      .handle = change->kind & 1u,
                                      .seconds = entries[entry].time + (change->number / 100.0),
                                      .number = change->number,
                                      .text_out = text,
                                      .length = length,
                                      .text_room = CHECK_TEXT,
                                      .length_out = &end};
    // a key with no such curve stays as it is
    (void)((change->kind < 3u)   ? reddo2d_dopesheet.curved(&args)
           : (change->kind < 6u) ? reddo2d_dopesheet.valued(&args)
                                 : ((change->kind < 8u) ? reddo2d_dopesheet.handled(&args) : 0));
    const double moved = entries[entry].time + change->shift;
    entries[entry].time = (moved > 0.0) ? moved : 0.0;
    return end;
}

// The text that a write of the whole animation gives from the text at the press into `s_whole`. The keys at the `count`
// places at `places` are the selection. A drag that pastes puts its keys into the take first, one after the other. 1,
// or 0 where the write refuses
static int whole_written(const Reddo2dDopesheetEditCfg *edit, const unsigned int *places, unsigned int count)
{
    const Reddo2dSkeleton *const skeleton = &s_press.skeleton;
    Reddo2dDopesheetBody body;
    unsigned int keys = 0u;
    if (EMBED_CALL(reddo2d_dopesheet.taken, Reddo2dDopesheetCfg, .skeleton_read = skeleton, .animation = 0u,
                   .text = s_press.text, .length = s_press.length, .body_out = &body, .entries_out = s_entries,
                   .entries_room = CHECK_KEYS, .entries_count_out = &keys, .owner = g_view_owner) != REDDO2D_READ)
    {
        return 0;
    }
    for (unsigned int at = 0u; at < keys; at += 1u)
    {
        s_entries[at].selected = 0u;
        for (unsigned int each = 0u; each < count; each += 1u)
        {
            s_entries[at].selected |= (skeleton->keys[places[each]].line == s_entries[at].statement) ? 1u : 0u;
        }
    }
    static char s_body[CHECK_TEXT];
    unsigned int length = body.bytes;
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = s_body, .src = s_press.text + body.from, .bytes = body.bytes);
    for (unsigned int at = 0u; edit->own && (at < s_fresh.from_count); at += 1u)
    {
        if (!EMBED_CALL(reddo2d_dopesheet.pasted, Reddo2dDopesheetCfg, .skeleton_read = skeleton, .entries = s_entries,
                        .entries_count = keys, .entries_room = CHECK_KEYS, .entries_count_out = &keys,
                        .text = s_fresh.from_text, .text_out = s_body, .length = length,
                        .text_room = EMBED_SIZEOF(s_body), .length_out = &length, .pasted = &s_fresh.from[at],
                        .entry = at, .seconds = s_fresh.from[at].time + edit->shift, .record = s_fresh.onto[at],
                        .attachment = REDDO2D_NONE))
        {
            return 0;
        }
    }
    for (unsigned int at = 0u, change = 0u; edit->replaces && (at < keys); at += 1u)
    {
        if (s_entries[at].selected != 0u)
        {
            length = key_changed(&s_changes[change], s_entries, keys, at, s_body, length);
            s_entries[at].selected = 0u;
            change += 1u;
        }
    }
    unsigned int lines = 0u;
    VerbaLinea out = mmgr_line_over(s_whole.text, EMBED_SIZEOF(s_whole.text));
    (void)mmgr_line_put_n(&out, s_press.text, body.from);
    const int written =
        EMBED_CALL(reddo2d_dopesheet.written, Reddo2dDopesheetCfg, .body = &body, .text = s_body, .entries = s_entries,
                   .entries_count = keys, .write = edit->own ? REDDO2D_DOPESHEET_MOVED : edit->write,
                   .shift = edit->own ? 0.0 : edit->shift, .pivot = edit->pivot, .factor = edit->factor,
                   .shape = edit->shape, .out = &out, .lines_out = &lines, .owner = g_view_owner);
    const unsigned int end = body.from + body.bytes;
    (void)mmgr_line_put_n(&out, s_press.text + end, s_press.length - end);
    // the text is below CHECK_TEXT bytes
    s_whole.length = (unsigned int)out.at;
    return written && mmgr_line_ok(&out);
}

// the runs of `net` written into the text of the edits, from the last to the first
static int net_written(const Reddo2dDopesheetEdit *net)
{
    static char s_put[CHECK_TEXT];
    int whole = 1;
    for (unsigned long long left = net->runs.count; whole && (left > 0ULL); left -= 1ULL)
    {
        Reddo2dDopesheetRun run;
        whole = platform_array_read(&net->runs, left - 1ULL, &run) &&
                ((run.put == 0u) || platform_text_read(&net->text, run.to, s_put, run.put));
        const char *const from = line_at(&s_live, run.line);
        const char *const to = line_at(&s_live, run.line + run.out);
        VerbaLinea out = mmgr_line_over(s_whole.text, EMBED_SIZEOF(s_whole.text));
        (void)mmgr_line_put_n(&out, s_live.text, (embed_word)(from - s_live.text));
        (void)mmgr_line_put_n(&out, s_put, run.put);
        (void)mmgr_line_put_n(&out, to, (embed_word)((s_live.text + s_live.length) - to));
        whole = whole && mmgr_line_ok(&out);
        // the text is below CHECK_TEXT bytes
        s_live.length = (unsigned int)out.at;
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = s_live.text, .src = s_whole.text, .bytes = s_live.length);
    }
    return whole;
}

static int text_same(const CheckText *one, const CheckText *other)
{
    return (one->length == other->length) && table_same(one->text, other->text, one->length, 1u);
}

// What the rounds found: the edits, those that the edit did not take, and those whose text a whole write gives too.
// Then come those where a key took the place of another. Then come the rounds that failed in each way
typedef struct
{
    unsigned int edits;
    unsigned int left;
    unsigned int alike;
    unsigned int covered;
    unsigned int failed_write;
    unsigned int failed_read;
    unsigned int failed_same;
    unsigned int failed_text;
    unsigned int failed_lines;
    unsigned int failed_back;
} CheckRounds;

// the line after the edit of each key of the drag, against the statement at `was` that it had at the press
static int lines_right(const char *const *was, const unsigned int *lines, unsigned int count)
{
    int right = 1;
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        if (lines[at] == REDDO2D_NONE)
        {
            continue;
        }
        const char *const now = line_at(&s_live, lines[at]);
        const char *const end = EMBED_CALL(memor.chr, MemoriaCfg, .src = was[at], .val = '\n', .bytes = CHECK_TEXT);
        const char *const close = EMBED_CALL(cellul.chr_last, CatenaFinitaCfg, .src = was[at], .byte = ')',
                                             .cap = (embed_word)(end - was[at]));
        const embed_word bytes = (embed_word)(((close != EMBED_NULL) ? close : end) - was[at]);
        right = right && table_same(was[at], now, 1u, bytes);
    }
    return right;
}

// The keys at the `count` places at `places` taken from the text at the press as the new keys of a drag. With `pastes`
// 1 each goes onto a bone at random, or onto its own record. With 2 each goes onto its own. The least time of them goes
// into `least`. 1, or 0 where the take fails
static int fresh_taken(const unsigned int *places, unsigned int count, int pastes, double *least)
{
    PlatformArray keys;
    PlatformText text;
    const unsigned int owner = platform_owner_place(g_view_owner);
    platform_array_begun(&keys, EMBED_SIZEOF(Reddo2dDopesheetEntry), owner, PLATFORM_TIER_MOVABLE);
    platform_text_begun(&text, CHECK_TEXT, owner, PLATFORM_TIER_MOVABLE);
    static const Reddo2dDopesheetEdit s_none;
    s_lines = (CheckLines){.text = &s_press, .edit = &s_none};
    int whole =
        EMBED_CALL(reddo2d_dopesheet_edit.taken, Reddo2dDopesheetEditCfg, .owner = g_view_owner,
                   .skeleton_read = &s_press.skeleton, .animation = 0u, .places_read = places, .places_count = count,
                   .lines = lines_read, .context = &s_lines, .fresh_out = &keys, .text_out = &text) &&
        (keys.count == count);
    // the text is below CHECK_TEXT bytes
    const unsigned int length = (unsigned int)platform_text_size(&text);
    whole = whole && ((length == 0u) || platform_text_read(&text, 0ULL, s_fresh.from_text, length));
    s_fresh.from_text[length] = '\0';
    s_fresh.from_count = 0u;
    s_fresh.count = 0u;
    *least = 100.0;
    platform_text_reset(&text);
    for (unsigned int at = 0u; whole && (at < count); at += 1u)
    {
        Reddo2dDopesheetEntry *const from = &s_fresh.from[s_fresh.from_count];
        whole = platform_array_read(&keys, at, from);
        *least = (from->time < *least) ? from->time : *least;
        const unsigned int bone = random_below(6u);
        const int onto = (pastes == 1) && (from->timeline <= REDDO2D_TIMELINE_SHEAR_Y) && (bone < 3u);
        s_fresh.onto[s_fresh.from_count] = onto ? s_press.skeleton.bones[bone].name : EMBED_NULL;
        Reddo2dDopesheetEntry put = *from;
        const int answer =
            EMBED_CALL(reddo2d_dopesheet.onto, Reddo2dDopesheetCfg, .skeleton_read = &s_press.skeleton, .animation = 0u,
                       .text = s_fresh.from_text, .pasted = from, .text_to = &text, .entries_out = &put,
                       .node = onto ? REDDO2D_SKELETON_PLACE(REDDO2D_SKELETON_BONE, bone) : REDDO2D_NONE);
        s_fresh.lost += (answer == 1) ? 0u : 1u;
        s_fresh.keys[at] = pastes ? put : *from;
        s_fresh.from_count += 1u;
    }
    s_fresh.count = count;
    s_fresh.length = pastes ? (unsigned int)platform_text_size(&text) : length;
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = s_fresh.text, .src = s_fresh.from_text, .bytes = length);
    whole =
        whole && (!pastes || (s_fresh.length == 0u) || platform_text_read(&text, 0ULL, s_fresh.text, s_fresh.length));
    platform_text_ended(&text);
    platform_array_ended(&keys);
    return whole;
}

// New changes at random for the keys of the drag, a part of them `shift` seconds on. The keys go into `s_fresh.keys`
// with those changes, and their lines after each other into `s_fresh.text`
static void fresh_changed(double shift)
{
    static char s_text[CHECK_TEXT];
    unsigned int length = (unsigned int)EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = s_fresh.from_text,
                                                   .cap = EMBED_SIZEOF(s_fresh.from_text));
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = s_text, .src = s_fresh.from_text, .bytes = length);
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = s_fresh.keys, .src = s_fresh.from,
               .bytes = s_fresh.count * EMBED_SIZEOF(Reddo2dDopesheetEntry));
    s_fresh.length = 0u;
    for (unsigned int at = 0u; at < s_fresh.count; at += 1u)
    {
        s_changes[at] = (CheckChange){.kind = random_below(10u),
                                      .number = (double)random_below(100u) / 10.0,
                                      .shift = (random_below(2u) == 0u) ? shift : 0.0};
        length = key_changed(&s_changes[at], s_fresh.keys, s_fresh.count, at, s_text, length);
        Reddo2dDopesheetEntry *const key = &s_fresh.keys[at];
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = s_fresh.text + s_fresh.length, .src = s_text + key->from,
                   .bytes = key->bytes);
        key->from = s_fresh.length;
        s_fresh.length += key->bytes;
    }
}

// the statement of each key of the drag at the press into `was`
static void statements_found(const char **was, const unsigned int *places, unsigned int count, int fresh)
{
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        const Reddo2dDopesheetEntry *const entry = &s_fresh.keys[at];
        const CheckText *const press = &s_press;
        const char *first =
            fresh ? (s_fresh.text + entry->from) : line_at(press, press->skeleton.keys[places[at]].line);
        for (unsigned int lead = 0u; fresh && (lead < entry->lead); lead += 1u)
        {
            first = (const char *)EMBED_CALL(memor.chr, MemoriaCfg, .src = first, .val = '\n', .bytes = CHECK_TEXT) + 1;
        }
        was[at] = first;
    }
}

// one drag of the keys at `places` through several edits, then back
static void drag_checked(CheckRounds *found, const unsigned int *places, unsigned int count)
{
    static Reddo2dDopesheetEdit s_edits[2];
    static Reddo2dDopesheetEdit s_net;
    static unsigned int s_places_lines[CHECK_KEYS];
    static const char *s_was[CHECK_KEYS];
    Reddo2dDopesheetEdit *const cells[3] = {&s_edits[0], &s_edits[1], &s_net};
    for (unsigned int at = 0u; at < 3u; at += 1u)
    {
        EMBED_CALL(reddo2d_dopesheet_edit.begun, Reddo2dDopesheetEditCfg, .edit = cells[at], .owner = g_view_owner);
    }
    const unsigned int write = random_below(6u);
    const int changes = write == CHECK_CHANGES;
    const int pastes = write == CHECK_PASTES;
    const int adds = pastes || changes || (write == REDDO2D_DOPESHEET_COPIED);
    double least = 0.0;
    if (adds && !fresh_taken(places, count, pastes, &least))
    {
        found->failed_write += 1u;
        return;
    }
    statements_found(s_was, places, count, adds);
    unsigned int now = 0u;
    const unsigned int moves = (write == REDDO2D_DOPESHEET_DELETED) ? 1u : CHECK_MOVES;
    for (unsigned int move = 0u; move <= moves; move += 1u)
    {
        Reddo2dDopesheetEdit *const before = &s_edits[now];
        Reddo2dDopesheetEdit *const after = &s_edits[now ^ 1u];
        const int last = move == moves;
        s_lines = (CheckLines){.text = &s_live, .edit = before};
        const double pivot = (double)random_below(CHECK_FRAMES) / 10.0;
        const double moved = ((double)random_below(2u * CHECK_FRAMES) - (double)CHECK_FRAMES) / 20.0;
        const double shift = (adds && ((least + moved) < 0.0)) ? -least : moved;
        // a copy that stays on its key is no copy
        const int still = !pastes && !changes && (shift < 0.00005) && (shift > -0.00005);
        const unsigned int fresh = (adds && !last && !still) ? count : 0u;
        if (changes)
        {
            fresh_changed(moved);
        }
        const Reddo2dDopesheetEditCfg args = {.edit = after,
                                              .owner = g_view_owner,
                                              .skeleton_read = &s_live.skeleton,
                                              .animation = 0u,
                                              .places_read = places,
                                              .places_count = (last || (adds && !changes)) ? 0u : count,
                                              .lines_out = s_places_lines,
                                              .fresh_read = s_fresh.keys,
                                              .fresh_count = fresh,
                                              .fresh_text = s_fresh.text,
                                              .fresh_length = s_fresh.length,
                                              .own = pastes,
                                              .replaces = changes,
                                              .write = (pastes || changes) ? REDDO2D_DOPESHEET_MOVED : write,
                                              .shift = changes ? 0.0 : shift,
                                              .pivot = pivot,
                                              .factor = (double)random_below(9u) / 4.0,
                                              .shape = random_below(2u),
                                              .lines = lines_read,
                                              .context = &s_lines};
        int whole = EMBED_CALL(reddo2d_dopesheet_edit.applied, Reddo2dDopesheetEditCfg, .edit_read = before,
                               .skeleton = &s_live.skeleton, .owner = g_view_owner, .back = 1);
        found->failed_back += (whole && skeleton_same(&s_live.skeleton, &s_press.skeleton)) ? 0u : 1u;
        found->edits += 1u;
        if (!reddo2d_dopesheet_edit_made(&args))
        {
            found->left += 1u;
            whole = EMBED_CALL(reddo2d_dopesheet_edit.applied, Reddo2dDopesheetEditCfg, .edit_read = before,
                               .skeleton = &s_live.skeleton, .owner = g_view_owner);
            continue;
        }
        whole = whole &&
                EMBED_CALL(reddo2d_dopesheet_edit.applied, Reddo2dDopesheetEditCfg, .edit_read = after,
                           .skeleton = &s_live.skeleton, .owner = g_view_owner) &&
                EMBED_CALL(reddo2d_dopesheet_edit.netted, Reddo2dDopesheetEditCfg, .edit_before = before,
                           .edit_read = after, .net = &s_net, .owner = g_view_owner) &&
                net_written(&s_net);
        now ^= 1u;
        found->failed_write += whole ? 0u : 1u;
        // the text of the edit goes into the cell of the whole write for its read, and that cell is free here
        s_whole.length = s_live.length;
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = s_whole.text, .src = s_live.text, .bytes = s_live.length);
        const int reads = text_read(&s_whole);
        found->failed_read += reads ? 0u : 1u;
        found->failed_same += (!reads || skeleton_same(&s_live.skeleton, &s_whole.skeleton)) ? 0u : 1u;
        found->failed_lines +=
            lines_right(s_was, s_places_lines, (last || changes) ? 0u : (adds ? fresh : count)) ? 0u : 1u;
        if (last)
        {
            found->failed_text += text_same(&s_live, &s_press) ? 0u : 1u;
            continue;
        }
        const int written = whole_written(&args, places, count);
        const int same = written && text_same(&s_live, &s_whole);
        // where a key comes onto another, the whole write leaves both keys, and that text does not read
        const int covered = !same && written && !text_read(&s_whole);
        found->alike += same ? 1u : 0u;
        found->covered += covered ? 1u : 0u;
        // A whole write keeps one record for a key and its copy, and an automatic key places the handles of one of
        // them. A whole paste takes an event with another string for another event
        const int shared = (s_automatic && (write == REDDO2D_DOPESHEET_COPIED)) || (s_strings && pastes);
        found->failed_text += (same || covered || shared) ? 0u : 1u;
    }
    for (unsigned int at = 0u; at < 3u; at += 1u)
    {
        EMBED_CALL(reddo2d_dopesheet_edit.ended, Reddo2dDopesheetEditCfg, .edit = cells[at], .owner = g_view_owner);
    }
}

// the text of the press made at random and put through one whole write, so that each number has the digits of a write
static int press_made(void)
{
    text_made(&s_press);
    const Reddo2dDopesheetEditCfg still = {.write = REDDO2D_DOPESHEET_MOVED, .factor = 1.0};
    int made = text_read(&s_press);
    for (unsigned int pass = 0u; made && (pass < 2u); pass += 1u)
    {
        made = whole_written(&still, EMBED_NULL, 0u);
        s_press.length = s_whole.length;
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = s_press.text, .src = s_whole.text, .bytes = s_whole.length);
        made = made && text_read(&s_press);
    }
    s_live.length = s_press.length;
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = s_live.text, .src = s_press.text, .bytes = s_press.length);
    return made && text_read(&s_live);
}

static void rounds_checked(void)
{
    static unsigned int s_places[CHECK_KEYS];
    CheckRounds found = {0u};
    unsigned int refused = 0u;
    for (unsigned int round = 0u; round < CHECK_ROUNDS; round += 1u)
    {
        s_automatic = random_below(2u) == 0u;
        s_strings = random_below(2u) == 0u;
        if (!press_made())
        {
            refused += 1u;
            continue;
        }
        const unsigned int keys = s_press.skeleton.animations[0].keys;
        const unsigned int share = 1u + random_below(12u);
        unsigned int count = 0u;
        for (unsigned int at = 0u; at < keys; at += 1u)
        {
            s_places[count] = s_press.skeleton.animations[0].first_key + at;
            count += (random_below(share) == 0u) ? 1u : 0u;
        }
        drag_checked(&found, s_places, count);
    }
    cli_check(refused == 0u, "each text of the check reads");
    cli_check(found.failed_back == 0u, "an edit that goes out leaves the skeleton as it was at the press");
    cli_check(found.failed_write == 0u, "each edit goes into the skeleton and into the text");
    cli_check(found.failed_read == 0u, "the text of each edit reads");
    cli_check(found.failed_same == 0u, "the skeleton in memory is that of a fresh read of the text");
    cli_check(found.failed_text == 0u, "the text is that of a write of the whole animation");
    cli_check(found.failed_lines == 0u, "each named key gets the line of its statement");
    cli_check((found.alike > (CHECK_ROUNDS * 2u)) && (found.covered > 0u),
              "the rounds reach keys that meet, and others");
    cli_check(found.left == 0u, "the edit takes each move, scale, delete, copy, paste and change of the check");
    cli_check(s_fresh.lost == 0u, "each key goes onto its own record or onto a bone");
}

// The text `text` into `held`, read into its skeleton
static int text_given(CheckText *held, const char *text)
{
    VerbaLinea out = mmgr_line_over(held->text, EMBED_SIZEOF(held->text));
    mmgr_line_put(&out, text);
    // the text is below CHECK_TEXT bytes
    held->length = (unsigned int)out.at;
    return text_read(held);
}

// A key of the first animation pasted into the second one, which has no key. The third has keys after it in the table
static void empty_checked(void)
{
    static const char s_empty[] =
        "skeleton d\nfps 10\nbone a\nbone b\nevent beat\nanimation walk\ntime 0.5 curve stepped\n"
        "a.rotate(deg 4)\nend\nanimation none\n; no key\nend\nanimation run\ntime 0\n"
        "b.rotate(deg 1)\nend\n";
    static const char s_filled[] = "skeleton d\nfps 10\nbone a\nbone b\nevent beat\nanimation walk\n"
                                   "time 0.5 curve stepped\na.rotate(deg 4)\nend\nanimation none\n; no key\n"
                                   "time 1.5 curve stepped\na.rotate(deg 4)\nend\nanimation run\ntime 0\n"
                                   "b.rotate(deg 1)\nend\n";
    static Reddo2dDopesheetEdit s_edits[3];
    const unsigned int place = 0u;
    double least = 0.0;
    unsigned int line = 0u;
    int whole = text_given(&s_press, s_empty) && text_given(&s_live, s_empty) && text_given(&s_whole, s_filled) &&
                fresh_taken(&place, 1u, 2, &least);
    s_fresh.keys[0].bytes = s_fresh.length;
    for (unsigned int at = 0u; at < 3u; at += 1u)
    {
        EMBED_CALL(reddo2d_dopesheet_edit.begun, Reddo2dDopesheetEditCfg, .edit = &s_edits[at], .owner = g_view_owner);
    }
    s_lines = (CheckLines){.text = &s_live, .edit = &s_edits[0]};
    whole =
        whole &&
        EMBED_CALL(reddo2d_dopesheet_edit.made, Reddo2dDopesheetEditCfg, .edit = &s_edits[1], .owner = g_view_owner,
                   .skeleton_read = &s_live.skeleton, .animation = 1u, .lines_out = &line, .fresh_read = s_fresh.keys,
                   .fresh_count = 1u, .fresh_text = s_fresh.text, .fresh_length = s_fresh.length, .own = 1,
                   .write = REDDO2D_DOPESHEET_MOVED, .shift = 1.0, .lines = lines_read, .context = &s_lines) &&
        EMBED_CALL(reddo2d_dopesheet_edit.applied, Reddo2dDopesheetEditCfg, .edit_read = &s_edits[1],
                   .skeleton = &s_live.skeleton, .owner = g_view_owner);
    cli_check(whole && skeleton_same(&s_live.skeleton, &s_whole.skeleton) && (line == 13u),
              "the first key of an animation goes in between the keys of the other animations");
    whole = whole &&
            EMBED_CALL(reddo2d_dopesheet_edit.netted, Reddo2dDopesheetEditCfg, .edit_before = &s_edits[0],
                       .edit_read = &s_edits[1], .net = &s_edits[2], .owner = g_view_owner) &&
            net_written(&s_edits[2]) && text_given(&s_whole, s_filled);
    cli_check(whole && text_same(&s_live, &s_whole), "its lines go before the end of the animation");
    whole = whole && EMBED_CALL(reddo2d_dopesheet_edit.applied, Reddo2dDopesheetEditCfg, .edit_read = &s_edits[1],
                                .skeleton = &s_live.skeleton, .owner = g_view_owner, .back = 1);
    cli_check(whole && skeleton_same(&s_live.skeleton, &s_press.skeleton), "the key goes out again");
    // a table with no room takes no edit
    s_live.skeleton.room.keys = s_live.skeleton.count.keys;
    cli_check(!EMBED_CALL(reddo2d_dopesheet_edit.applied, Reddo2dDopesheetEditCfg, .edit_read = &s_edits[1],
                          .skeleton = &s_live.skeleton, .owner = g_view_owner) &&
                  skeleton_same(&s_live.skeleton, &s_press.skeleton),
              "a skeleton with no room for the key stays as it was");
    for (unsigned int at = 0u; at < 3u; at += 1u)
    {
        EMBED_CALL(reddo2d_dopesheet_edit.ended, Reddo2dDopesheetEditCfg, .edit = &s_edits[at], .owner = g_view_owner);
    }
}

int program_main(int word_count, char **words)
{
    (void)word_count;
    (void)words;
    (void)pool_made(POOL_BYTES);
    rounds_checked();
    empty_checked();
    return cli_on_check();
}
