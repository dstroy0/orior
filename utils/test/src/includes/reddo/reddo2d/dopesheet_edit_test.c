// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// dopesheet_edit_test.c: the check of an edit of keys in the skeleton and in the text. Each round makes an animation of
// keys at random and drags some of them through several edits. After each edit, the skeleton in memory equals a fresh
// read of the text, table by table. The text equals the text that a write of the whole animation gives. The last edit
// of a drag goes out again, and the text and the skeleton are then as they were at the press
#include "../../../../../../includes/platform/platform.h"
#include "../../../../../../includes/reddo/reddo2d/dopesheet_edit.h"
#include "../../../ui/cli/cli_check.h"

#include "memoria_operor/memoria_operor.h"

#define CHECK_CELL_DOUBLES (1u << 17u)
#define CHECK_TEXT (1u << 16u)
#define CHECK_KEYS 512u
#define CHECK_ROUNDS 300u
#define CHECK_MOVES 6u
#define CHECK_FRAMES 14u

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

// the next number at random below `bound`, from a xorshift of 64 bits
static unsigned int random_below(unsigned int bound)
{
    s_random ^= s_random << 13u;
    s_random ^= s_random >> 7u;
    s_random ^= s_random << 17u;
    // the remainder is below the bound, which an unsigned int holds
    return (unsigned int)((s_random >> 11u) % bound);
}

static const char *line_at(const CheckText *held, unsigned int line);
// the text of `held` read into its skeleton: 1 where it reads whole
static int text_read(CheckText *held)
{
    Reddo2dSkeletonCounts counts;
    unsigned int line = 0u;
    if ((EMBED_CALL(reddo2d_skeleton.counted, Reddo2dSkeletonCfg, .text = held->text, .length = held->length,
                    .counts_out = &counts) != REDDO2D_READ) ||
        (EMBED_CALL(reddo2d_skeleton.bytes, Reddo2dSkeletonCfg, .counts = &counts) > sizeof(held->cell)))
    {
        return 0;
    }
    EMBED_CALL(reddo2d_skeleton.laid, Reddo2dSkeletonCfg, .counts = &counts, .cell = held->cell,
               .skeleton = &held->skeleton);
    const unsigned int answer =
        EMBED_CALL(reddo2d_skeleton.read, Reddo2dSkeletonCfg, .text = held->text, .length = held->length,
                   .skeleton = &held->skeleton, .owner = g_view_owner, .line_out = &line);
    if ((answer != REDDO2D_READ) && (held == &s_press))
    {
        static char w[300];
        VerbaLinea o = mmgr_line_over(w, sizeof(w) - 1u);
        mmgr_line_general(&o, answer, 6u, 0u, 0);
        mmgr_line_put(&o, " at ");
        mmgr_line_general(&o, line, 6u, 0u, 0);
        (void)mmgr_line_put_n(&o, line_at(held, line), 100u);
        w[o.at] = 0;
        cli_check(0, w);
    }
    return answer == REDDO2D_READ;
}

// the line `line` from 1 of the text `held`, or the end of the text past the last one
static const char *line_at(const CheckText *held, unsigned int line)
{
    const char *at = held->text;
    const char *const end = held->text + held->length;
    for (unsigned int each = 1u; (each < line) && (at < end); each += 1u)
    {
        const char *const next = EMBED_CALL(memor.chr, MemoriaCfg, .src = at, .val = '\n', .bytes = (size_t)(end - at));
        at = (next != NULL) ? (next + 1) : end;
    }
    return at;
}

static int lines_read(const Reddo2dDopesheetLinesCfg *args)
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
            EMBED_CALL(memor.chr, MemoriaCfg, .src = first, .val = '\n', .bytes = (size_t)(end - first));
        (void)mmgr_line_put_n(args->out, first, (size_t)(((stop != NULL) ? stop : end) - first));
    }
    return args->first == args->last;
}

// 1 where the `count` records of `bytes` bytes at `one` are those at `other`
static int table_same(const void *one, const void *other, unsigned int count, size_t bytes)
{
    return (count == 0u) ||
           (EMBED_CALL(memor.cmp, MemoriaCfg, .src = one, .other = other, .bytes = count * bytes) == 0);
}

// 1 where the two keys are one. The offsets of a deform key can lie at two places of the numbers. The string of an event
// key can lie at two places of the strings
static int key_same(const Reddo2dSkeleton *one, const Reddo2dSkeleton *other, unsigned int at)
{
    Reddo2dKey keys[2] = {one->keys[at], other->keys[at]};
    int same = 1;
    if (keys[0].timeline == REDDO2D_TIMELINE_DEFORM)
    {
        // the place and the count of the offsets of a key are whole numbers below the numbers of the text
        const float *const offsets = &one->numbers[(unsigned int)keys[0].value[REDDO2D_DEFORM_FIRST]];
        const float *const others = &other->numbers[(unsigned int)keys[1].value[REDDO2D_DEFORM_FIRST]];
        same = table_same(offsets, others, (unsigned int)keys[0].value[REDDO2D_DEFORM_COUNT], sizeof(float));
        keys[0].value[REDDO2D_DEFORM_FIRST] = 0.0;
        keys[1].value[REDDO2D_DEFORM_FIRST] = 0.0;
    }
    same = same && ((keys[0].text[0] == 0u) == (keys[1].text[0] == 0u)) && (keys[0].text[1] == keys[1].text[1]) &&
           table_same(&one->strings[keys[0].text[0]], &other->strings[keys[1].text[0]], keys[0].text[1], 1u);
    keys[0].text[0] = keys[1].text[0];
    return same && table_same(&keys[0], &keys[1], 1u, sizeof(Reddo2dKey));
}

// 1 where each table of `one` is that of `other`
static int skeleton_same(const Reddo2dSkeleton *one, const Reddo2dSkeleton *other)
{
    int same = (one->count.keys == other->count.keys) && (one->count.animations == other->count.animations) &&
               table_same(one->bones, other->bones, one->count.bones, sizeof(Reddo2dBone)) &&
               table_same(one->slots, other->slots, one->count.slots, sizeof(Reddo2dSlot)) &&
               table_same(one->events, other->events, one->count.events, sizeof(Reddo2dEvent)) &&
               table_same(one->attachments, other->attachments, one->count.attachments, sizeof(Reddo2dAttachment)) &&
               table_same(one->animations, other->animations, one->count.animations, sizeof(Reddo2dAnimation));
    for (unsigned int at = 0u; same && (at < one->count.keys); at += 1u)
    {
        same = key_same(one, other, at);
    }
    return same;
}

// the timelines of the check, each a statement of a key with one number or a second one
static const char *const s_timelines[] = {
    "a.rotate(deg ",        "a.translate(px ", "b.rotate(deg ",  "b.scale(",         "c.shear(deg ", "a.s.alpha(",
    "a.s.attachment(sheet", "a.s.draworder(",  "a.t.draworder(", "a.s.deform(sheet", "event beat"};
#define CHECK_TIMELINES 11u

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
    mmgr_line_put(out, (random_below(5u) == 0u) ? " automatic" : "");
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
        mmgr_line_put(out, (timeline == 7u) ? "1)" : ((timeline == 8u) ? "-1)" : ((timeline == 10u) ? "" : ")")));
        const int strings = (timeline == 10u) && (random_below(2u) == 0u);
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
    VerbaLinea out = mmgr_line_over(held->text, sizeof(held->text));
    mmgr_line_put(&out,
                  "skeleton d\nfps 10\nbone a\nbone b\nbone c\nslot a.s\nslot a.t\nevent beat\nskin default\n"
                  "attachment a.s.sheet mesh\nuvs 0 0 1 0 1 1\ntriangles 0 1 2\nvertices 0 0 8 0 8 8\nend\nend\n");
    animation_put(&out, "walk");
    mmgr_line_put(&out, "event late string \"left foot\" audio step.wav\n");
    animation_put(&out, "run");
    // the text is below CHECK_TEXT bytes
    held->length = (unsigned int)out.at;
}

// The text that a write of the whole animation gives from the text at the press into `s_whole`. The keys at the `count`
// places at `places` are the selection. 1, or 0 where the write refuses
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
    unsigned int lines = 0u;
    VerbaLinea out = mmgr_line_over(s_whole.text, sizeof(s_whole.text));
    (void)mmgr_line_put_n(&out, s_press.text, body.from);
    const int written = EMBED_CALL(
        reddo2d_dopesheet.written, Reddo2dDopesheetCfg, .body = &body, .text = s_press.text + body.from,
        .entries = s_entries, .entries_count = keys, .write = edit->write, .shift = edit->shift, .pivot = edit->pivot,
        .factor = edit->factor, .shape = edit->shape, .out = &out, .lines_out = &lines, .owner = g_view_owner);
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
        VerbaLinea out = mmgr_line_over(s_whole.text, sizeof(s_whole.text));
        (void)mmgr_line_put_n(&out, s_live.text, (size_t)(from - s_live.text));
        (void)mmgr_line_put_n(&out, s_put, run.put);
        (void)mmgr_line_put_n(&out, to, (size_t)((s_live.text + s_live.length) - to));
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

// the line of each named key after the edit, against the statement that stood at its line at the press
static int lines_right(const unsigned int *places, const unsigned int *lines, unsigned int count)
{
    int right = 1;
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        if (lines[at] == REDDO2D_NONE)
        {
            continue;
        }
        const char *const was = line_at(&s_press, s_press.skeleton.keys[places[at]].line);
        const char *const now = line_at(&s_live, lines[at]);
        const char *const end = EMBED_CALL(memor.chr, MemoriaCfg, .src = was, .val = '\n', .bytes = CHECK_TEXT);
        const char *const close =
            EMBED_CALL(cellul.chr_last, CatenaFinitaCfg, .src = was, .byte = ')', .cap = (size_t)(end - was));
        const size_t bytes = (size_t)(((close != NULL) ? close : end) - was);
        right = right && table_same(was, now, 1u, bytes);
    }
    return right;
}

// one drag of the keys at `places` through several edits, then back
static void drag_checked(CheckRounds *found, const unsigned int *places, unsigned int count)
{
    static Reddo2dDopesheetEdit s_edits[2];
    static Reddo2dDopesheetEdit s_net;
    static unsigned int s_places_lines[CHECK_KEYS];
    Reddo2dDopesheetEdit *const cells[3] = {&s_edits[0], &s_edits[1], &s_net};
    for (unsigned int at = 0u; at < 3u; at += 1u)
    {
        EMBED_CALL(reddo2d_dopesheet_edit.begun, Reddo2dDopesheetEditCfg, .edit = cells[at], .owner = g_view_owner);
    }
    const unsigned int write = random_below(4u);
    unsigned int now = 0u;
    const unsigned int moves = (write == REDDO2D_DOPESHEET_DELETED) ? 1u : CHECK_MOVES;
    for (unsigned int move = 0u; move <= moves; move += 1u)
    {
        Reddo2dDopesheetEdit *const before = &s_edits[now];
        Reddo2dDopesheetEdit *const after = &s_edits[now ^ 1u];
        const int last = move == moves;
        s_lines = (CheckLines){.text = &s_live, .edit = before};
        const double pivot = (double)random_below(CHECK_FRAMES) / 10.0;
        const Reddo2dDopesheetEditCfg args = {
            .edit = after,
            .owner = g_view_owner,
            .skeleton_read = &s_live.skeleton,
            .animation = 0u,
            .places_read = places,
            .places_count = last ? 0u : count,
            .lines_out = s_places_lines,
            .write = (write == REDDO2D_DOPESHEET_COPIED) ? REDDO2D_DOPESHEET_MOVED : write,
            .shift = ((double)random_below(2u * CHECK_FRAMES) - (double)CHECK_FRAMES) / 20.0,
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
        found->failed_lines += lines_right(places, s_places_lines, last ? 0u : count) ? 0u : 1u;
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
        found->failed_text += (same || covered) ? 0u : 1u;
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
        made = whole_written(&still, NULL, 0u);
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
    cli_check(found.left == 0u, "the edit takes each move, scale and delete of the check");
}

int program_main(int word_count, char **words)
{
    (void)word_count;
    (void)words;
    (void)pool_made(POOL_BYTES);
    rounds_checked();
    return cli_on_check();
}
