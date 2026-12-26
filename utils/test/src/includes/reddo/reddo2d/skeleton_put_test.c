// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// skeleton_put_test.c: the check of a run of lines put into the tables of a skeleton. Each round gives new values at
// random to some lines of a text, and puts those lines into the skeleton in memory. That skeleton then equals a fresh
// read of the whole text. More rounds put in records that come new, go, or change their names. A run that the tables do
// not take leaves them as they were
#include "../../../../../../includes/platform/platform.h"
#include "../../../../../../includes/reddo/reddo2d/skeleton.h"
#include "../../../ui/cli/cli_check.h"

#include "cellularum_laboro/cellularum_laboro.h"
#include "memoria_operor/memoria_operor.h"

#define CHECK_TEXT 8192u
#define CHECK_CELL_DOUBLES (1u << 16u)
#define CHECK_ROUNDS 2000u
// the lines of the records of the text, from 1, and the count of them
#define CHECK_FIRST 3u
#define CHECK_RECORDS 12u
// the rounds that change the records themselves, the records that can come new, and the room for them
#define CHECK_CHANGES 20000u
#define CHECK_OTHERS 20u
#define CHECK_MORE 1024u
// the whole attachments that a round of the skin can put in
#define CHECK_BLOCKS 16u
// the lines at most that a round puts in another order
#define CHECK_MIXED 6u

typedef struct
{
    char text[CHECK_TEXT];
    unsigned int length;
    double cell[CHECK_CELL_DOUBLES];
    Reddo2dSkeleton skeleton;
} CheckText;

// the skeleton that the runs go into, and a fresh read of the text
static CheckText s_live;
static CheckText s_fresh;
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

// the text of `held` read into its skeleton, with room for `more` links and strings: 1 where it reads
static int text_read(CheckText *held, unsigned int more)
{
    Reddo2dSkeletonCounts counts;
    unsigned int line = 0u;
    if (EMBED_CALL(reddo2d_skeleton.counted, Reddo2dSkeletonCfg, .text = held->text, .length = held->length,
                   .counts_out = &counts) != REDDO2D_READ)
    {
        return 0;
    }
    counts.links += more;
    counts.strings += more;
    const unsigned int records = (more != 0u) ? CHECK_RECORDS : 0u;
    counts.bones += records;
    counts.slots += records;
    counts.constraints += records;
    counts.events += records;
    counts.tags += records;
    counts.names += 4u * records;
    counts.attachments += records;
    counts.shapes += more;
    counts.numbers += more;
    if (EMBED_CALL(reddo2d_skeleton.bytes, Reddo2dSkeletonCfg, .counts = &counts) > sizeof(held->cell))
    {
        return 0;
    }
    EMBED_CALL(reddo2d_skeleton.laid, Reddo2dSkeletonCfg, .counts = &counts, .cell = held->cell,
               .skeleton = &held->skeleton);
    return EMBED_CALL(reddo2d_skeleton.read, Reddo2dSkeletonCfg, .text = held->text, .length = held->length,
                      .skeleton = &held->skeleton, .owner = g_view_owner, .line_out = &line) == REDDO2D_READ;
}

static int bytes_same(const void *one, const void *other, size_t bytes)
{
    return (bytes == 0u) || (EMBED_CALL(memor.cmp, MemoriaCfg, .src = one, .other = other, .bytes = bytes) == 0);
}

// 1 where the event `at` is one in both. Its texts can lie at two places
static int event_same(const Reddo2dSkeleton *one, const Reddo2dSkeleton *other, unsigned int at)
{
    Reddo2dEvent own = one->events[at];
    Reddo2dEvent held = other->events[at];
    int same = 1;
    for (unsigned int text = 0u; text < 4u; text += 2u)
    {
        same = same && ((own.text[text] == 0u) == (held.text[text] == 0u)) &&
               (own.text[text + 1u] == held.text[text + 1u]) &&
               bytes_same(&one->strings[own.text[text]], &other->strings[held.text[text]], own.text[text + 1u]);
        own.text[text] = 0u;
        held.text[text] = 0u;
    }
    return same && bytes_same(&own, &held, sizeof(own));
}

// 1 where the `count` numbers from `one_at` on in one are those from `other_at` on in the other
static int numbers_same(const Reddo2dSkeleton *one, unsigned int one_at, const Reddo2dSkeleton *other,
                        unsigned int other_at, unsigned int count)
{
    return bytes_same(&one->numbers[one_at], &other->numbers[other_at], count * sizeof(float));
}

// the same for the links
static int links_same(const Reddo2dSkeleton *one, unsigned int one_at, const Reddo2dSkeleton *other,
                      unsigned int other_at, unsigned int count)
{
    return bytes_same(&one->links[one_at], &other->links[other_at], count * sizeof(unsigned int));
}

// 1 where the shapes at `own` and `held` are one in both. The data of a path can lie at two places
static int shape_same(const Reddo2dSkeleton *one, unsigned int own, const Reddo2dSkeleton *other, unsigned int held)
{
    Reddo2dShape left = one->shapes[own];
    Reddo2dShape right = other->shapes[held];
    const int same = (left.data_length == right.data_length) &&
                     bytes_same(&one->strings[left.data], &other->strings[right.data], left.data_length);
    left.data = 0u;
    right.data = 0u;
    return same && bytes_same(&left, &right, sizeof(left));
}

// 1 where the attachment `at` is one in both, with its body and its texts. Each of them can lie at two places
static int attachment_same(const Reddo2dSkeleton *one, const Reddo2dSkeleton *other, unsigned int at)
{
    Reddo2dAttachment own = one->attachments[at];
    Reddo2dAttachment held = other->attachments[at];
    int same = (own.shapes == held.shapes) && (own.numbers == held.numbers) && (own.uvs == held.uvs) &&
               (own.triangles == held.triangles) && (own.edges == held.edges) && (own.lengths == held.lengths) &&
               (own.binds == held.binds) && (own.links == held.links) &&
               numbers_same(one, own.first_number, other, held.first_number, own.numbers) &&
               numbers_same(one, own.first_uv, other, held.first_uv, own.uvs) &&
               numbers_same(one, own.first_triangle, other, held.first_triangle, own.triangles) &&
               numbers_same(one, own.first_edge, other, held.first_edge, own.edges) &&
               numbers_same(one, own.first_length, other, held.first_length, own.lengths) &&
               numbers_same(one, own.first_bind, other, held.first_bind, REDDO2D_BIND_NUMBERS * own.binds) &&
               links_same(one, own.first_link, other, held.first_link, own.links) &&
               links_same(one, own.first_bind_link, other, held.first_bind_link, own.binds);
    for (unsigned int shape = 0u; same && (shape < own.shapes); shape += 1u)
    {
        same = shape_same(one, own.first_shape + shape, other, held.first_shape + shape);
    }
    for (unsigned int text = 0u; same && (text < 4u); text += 2u)
    {
        same = (own.text[text + 1u] == held.text[text + 1u]) &&
               bytes_same(&one->strings[own.text[text]], &other->strings[held.text[text]], own.text[text + 1u]);
    }
    Reddo2dAttachment *const both[2] = {&own, &held};
    for (unsigned int each = 0u; each < 2u; each += 1u)
    {
        unsigned int *const places[9] = {
            &both[each]->first_shape,    &both[each]->first_number, &both[each]->first_uv,
            &both[each]->first_triangle, &both[each]->first_edge,   &both[each]->first_length,
            &both[each]->first_bind,     &both[each]->first_link,   &both[each]->first_bind_link};
        for (unsigned int place = 0u; place < 9u; place += 1u)
        {
            *places[place] = 0u;
        }
        both[each]->text[0] = 0u;
        both[each]->text[2] = 0u;
    }
    return same && bytes_same(&own, &held, sizeof(own));
}

// 1 where the constraint `at` is one in both, with its links
static int constraint_same(const Reddo2dSkeleton *one, const Reddo2dSkeleton *other, unsigned int at)
{
    Reddo2dConstraint own = one->constraints[at];
    Reddo2dConstraint held = other->constraints[at];
    const int same = (own.links == held.links) && links_same(one, own.first_link, other, held.first_link, own.links);
    own.first_link = 0u;
    held.first_link = 0u;
    return same && bytes_same(&own, &held, sizeof(own));
}

// 1 where the skin `at` is one in both, with its links
static int skin_same(const Reddo2dSkeleton *one, const Reddo2dSkeleton *other, unsigned int at)
{
    Reddo2dSkin own = one->skins[at];
    Reddo2dSkin held = other->skins[at];
    const int same = (own.links == held.links) && links_same(one, own.first_link, other, held.first_link, own.links);
    own.first_link = 0u;
    held.first_link = 0u;
    return same && bytes_same(&own, &held, sizeof(own));
}

// 1 where the key `at` is one in both. The offsets of a deform key can lie at two places
static int key_same(const Reddo2dSkeleton *one, const Reddo2dSkeleton *other, unsigned int at)
{
    Reddo2dKey own = one->keys[at];
    Reddo2dKey held = other->keys[at];
    int same = own.timeline == held.timeline;
    if (same && (own.timeline == REDDO2D_TIMELINE_DEFORM))
    {
        // the places and the count are whole numbers of an unsigned int
        same =
            (own.value[REDDO2D_DEFORM_COUNT] == held.value[REDDO2D_DEFORM_COUNT]) &&
            numbers_same(one, (unsigned int)own.value[REDDO2D_DEFORM_FIRST], other,
                         (unsigned int)held.value[REDDO2D_DEFORM_FIRST], (unsigned int)own.value[REDDO2D_DEFORM_COUNT]);
        own.value[REDDO2D_DEFORM_FIRST] = 0.0;
        held.value[REDDO2D_DEFORM_FIRST] = 0.0;
    }
    return same && bytes_same(&own, &held, sizeof(own));
}

// 1 where each record of `one` is that of `other`
static int skeleton_same(const Reddo2dSkeleton *one, const Reddo2dSkeleton *other)
{
    int same = (one->count.bones == other->count.bones) && (one->count.slots == other->count.slots) &&
               (one->count.constraints == other->count.constraints) && (one->count.events == other->count.events) &&
               (one->count.tags == other->count.tags) && (one->count.keys == other->count.keys) &&
               (one->count.skins == other->count.skins) && (one->count.names == other->count.names) &&
               (one->count.attachments == other->count.attachments) &&
               (one->count.animations == other->count.animations) &&
               bytes_same(one->bones, other->bones, one->count.bones * sizeof(Reddo2dBone)) &&
               bytes_same(one->slots, other->slots, one->count.slots * sizeof(Reddo2dSlot)) &&
               bytes_same(one->tags, other->tags, one->count.tags * sizeof(Reddo2dTag)) &&
               bytes_same(one->names, other->names, one->count.names * sizeof(Reddo2dNameKey)) &&
               bytes_same(one->animations, other->animations, one->count.animations * sizeof(Reddo2dAnimation));
    for (unsigned int at = 0u; same && (at < one->count.events); at += 1u)
    {
        same = event_same(one, other, at);
    }
    for (unsigned int at = 0u; same && (at < one->count.constraints); at += 1u)
    {
        same = constraint_same(one, other, at);
    }
    for (unsigned int at = 0u; same && (at < one->count.skins); at += 1u)
    {
        same = skin_same(one, other, at);
    }
    for (unsigned int at = 0u; same && (at < one->count.attachments); at += 1u)
    {
        same = attachment_same(one, other, at);
    }
    for (unsigned int at = 0u; same && (at < one->count.keys); at += 1u)
    {
        same = key_same(one, other, at);
    }
    return same;
}

// a number at random from -20 to 20 with one place after the point onto `out`, after the word `word`
static void number_put(VerbaLinea *out, const char *word)
{
    mmgr_line_put(out, word);
    mmgr_line_general(out, ((double)random_below(400u) / 10.0) - 20.0, 6u, 0u, EMBED_FALSE);
}

// The record `at` of the text at random onto `out`: the start of its statement, with each key that it can have or not
static void record_put(VerbaLinea *out, unsigned int at)
{
    static const char *const s_heads[CHECK_RECORDS] = {
        "bone root",          "bone root.arm",     "bone root.arm.hand",
        "bone root.leg",      "slot root.body",    "slot root.arm.hand.glove",
        "slot root.leg.boot", "ik root.arm.reach", "transform root.leg.follow",
        "event step",         "event ring",        "tag loop"};
    static const char *const s_colors[3] = {" color ff0000ff", " color 10203040", " dark 00ff00"};
    static const char *const s_words[3] = {" string left", " string \"right foot\"", " audio step.wav"};
    mmgr_line_put(out, s_heads[at]);
    const unsigned int kind = (at < 4u) ? 0u : ((at < 7u) ? 1u : ((at < 9u) ? (at - 5u) : ((at < 11u) ? 4u : 5u)));
    const unsigned int keys = random_below(8u);
    if (kind == 0u)
    {
        number_put(out, ((keys & 1u) != 0u) ? " x " : " length ");
        if ((keys & 2u) != 0u)
        {
            number_put(out, " rotation ");
        }
        mmgr_line_put(out, ((keys & 4u) != 0u) ? " inherit noScale" : "");
    }
    if (kind == 1u)
    {
        mmgr_line_put(out, ((keys & 1u) != 0u) ? s_colors[random_below(2u)] : "");
        mmgr_line_put(out, ((keys & 2u) != 0u) ? s_colors[2] : "");
        mmgr_line_put(out, ((keys & 4u) != 0u) ? " attachment shape" : "");
    }
    if (kind == 2u)
    {
        mmgr_line_put(out, ((keys & 1u) != 0u) ? " bones root.arm root.arm.hand" : " bones root.leg");
        mmgr_line_put(out, ((keys & 2u) != 0u) ? " target root mix 0.5" : " target root.leg");
    }
    if (kind == 3u)
    {
        mmgr_line_put(out, ((keys & 1u) != 0u) ? " bones root.leg" : " bones root.leg root.arm.hand");
        mmgr_line_put(out, " target root.arm");
        mmgr_line_put(out, ((keys & 2u) != 0u) ? " mixX 0.25" : "");
    }
    if (kind == 4u)
    {
        mmgr_line_put(out, ((keys & 1u) != 0u) ? " int 7" : "");
        mmgr_line_put(out, ((keys & 2u) != 0u) ? s_words[random_below(2u)] : "");
        mmgr_line_put(out, ((keys & 4u) != 0u) ? s_words[2] : "");
    }
    if (kind == 5u)
    {
        mmgr_line_put(out, ((keys & 1u) != 0u) ? " from 0 to 5" : " from 2 to 9 direction pingpong");
    }
    mmgr_line_ch(out, '\n');
}

// the place after the line `line` from 1 of the text `held`, and the first byte for the line 0
static unsigned int line_after(const CheckText *held, unsigned int line)
{
    unsigned int at = 0u;
    for (unsigned int each = 0u; (each < line) && (at < held->length); each += 1u)
    {
        const char *const end =
            EMBED_CALL(memor.chr, MemoriaCfg, .src = held->text + at, .val = '\n', .bytes = held->length - at);
        at = (end != NULL) ? ((unsigned int)(end - held->text) + 1u) : held->length;
    }
    return at;
}

// The `count` lines from the line `line` on of the text of `s_live` replaced by the `length` bytes at `text`. The new
// text goes into `s_fresh` too
static void text_replaced(unsigned int line, unsigned int count, const char *text, unsigned int length)
{
    const unsigned int from = line_after(&s_live, line - 1u);
    const unsigned int to = line_after(&s_live, line - 1u + count);
    VerbaLinea out = mmgr_line_over(s_fresh.text, sizeof(s_fresh.text));
    (void)mmgr_line_put_n(&out, s_live.text, from);
    (void)mmgr_line_put_n(&out, text, length);
    (void)mmgr_line_put_n(&out, s_live.text + to, s_live.length - to);
    // the text is below CHECK_TEXT bytes
    s_fresh.length = (unsigned int)out.at;
}

// the run of `length` bytes at `text` put into the skeleton of `s_live` in place of `count` lines from the line `line`
static unsigned int run_put(unsigned int line, unsigned int count, const char *text, unsigned int length)
{
    return EMBED_CALL(reddo2d_skeleton.put, Reddo2dSkeletonCfg, .skeleton = &s_live.skeleton, .line = line,
                      .lines_count = count, .text = text, .length = length, .owner = g_view_owner);
}

static void text_begun(void)
{
    VerbaLinea out = mmgr_line_over(s_live.text, sizeof(s_live.text));
    mmgr_line_put(&out, "skeleton p\nfps 10\n");
    for (unsigned int at = 0u; at < CHECK_RECORDS; at += 1u)
    {
        record_put(&out, at);
    }
    mmgr_line_put(&out, "skin default bones root.leg\nattachment root.body.shape region\ncircle 0 0 4\nend\n"
                        "attachment root.leg.boot.box boundingbox\nbind root.leg 1 0 0 1 0 0\n"
                        "vertices 1 root.leg 0 0 1 1 root.leg 4 0 1 1 root 0 4 1\nend\n"
                        "attachment root.arm.hand.glove.sheet mesh hull 3 width 4 height 4\nuvs 0 0 1 0 1 1\n"
                        "triangles 0 1 2\nvertices 0 0 4 0 4 4\nend\n"
                        "attachment root.arm.hand.glove.copy linkedmesh parent sheet\nend\n");
    // the keys of the events and of the mixes leave some values to their records
    mmgr_line_put(&out,
                  "animation walk\ntime 0\nroot.arm.rotate(deg 5)\nroot.leg.rotate(deg 1)\nroot.body.draworder(1)\n"
                  "root.leg.boot.draworder(-1)\nevent step\nevent ring int 2\n"
                  "root.arm.reach.mix(0.4)\nroot.leg.follow.mix(1 0.5 0.5)\ntime 1\n"
                  "root.leg.rotate(deg 2)\nroot.arm.rotate(deg 9)\nend\nanimation run\ntime 0\n"
                  "root.leg.boot.attachment(box)\nroot.body.attachment(shape)\nroot.arm.hand.glove.deform(sheet)\n"
                  "vertices 1 2\nend\n");
    s_live.length = (unsigned int)out.at;
}

static void rounds_checked(void)
{
    text_begun();
    cli_check(text_read(&s_live, 4096u), "the text of the check reads");
    unsigned int refused = 0u;
    unsigned int apart = 0u;
    unsigned int again = 0u;
    for (unsigned int round = 0u; round < CHECK_ROUNDS; round += 1u)
    {
        char run[1024];
        const unsigned int first = random_below(CHECK_RECORDS);
        const unsigned int count = 1u + random_below(((CHECK_RECORDS - first) < 3u) ? (CHECK_RECORDS - first) : 3u);
        VerbaLinea out = mmgr_line_over(run, sizeof(run));
        for (unsigned int at = first; at < (first + count); at += 1u)
        {
            record_put(&out, at);
        }
        text_replaced(CHECK_FIRST + first, count, run, (unsigned int)out.at);
        const unsigned int answer = run_put(CHECK_FIRST + first, count, run, (unsigned int)out.at);
        s_live.length = s_fresh.length;
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = s_live.text, .src = s_fresh.text, .bytes = s_fresh.length);
        refused += (text_read(&s_fresh, 0u) && (answer != REDDO2D_READ)) ? 1u : 0u;
        // the tables fill with the links and the strings that no record names, and a read then makes room
        if (answer != REDDO2D_READ)
        {
            again += 1u;
            (void)text_read(&s_live, 4096u);
        }
        apart += skeleton_same(&s_live.skeleton, &s_fresh.skeleton) ? 0u : 1u;
    }
    cli_check(apart == 0u, "the skeleton in memory is that of a fresh read of the text");
    cli_check((refused == again) && (again > 0u) && (again < (CHECK_ROUNDS / 50u)),
              "a run is put in until the links or the strings have no room");
}

// A record at random onto `out` that can come new. Some of the names lie between a name and those below it.
// Some take a part of the chain of a key or of an attachment. Some statements have a name that the skeleton can lack
static void other_put(VerbaLinea *out)
{
    static const char *const s_records[CHECK_OTHERS] = {
        "bone root.arm.mid x 2",
        "bone root.arm.hand",
        "bone root.wing rotation 5",
        "bone root.wing.tip x 1",
        "bone other",
        "bone root.arm.rotate",
        "bone root.leg.boot",
        "slot root.wing.feather",
        "slot root.arm.sleeve color 10203040",
        "slot root.body.shape",
        "slot root.leg.boot",
        "ik root.arm.pull bones root.arm target root",
        "ik root.wing.pull bones root.wing root.wing.tip target other",
        "transform root.arm.hold bones root.leg root.arm target root mixX 0.5",
        "event hop string \"a b\"",
        "event jump int 3",
        "tag run from 0 to 3",
        "tag loop from 1 to 4",
        "; a word",
        "fps 12"};
    mmgr_line_put(out, s_records[random_below(CHECK_OTHERS)]);
    mmgr_line_ch(out, '\n');
}

// The lines of the `count` records from the record `first` of `s_live` on onto `out`, in an order at random
static void lines_mixed(VerbaLinea *out, unsigned int first, unsigned int count)
{
    unsigned int order[CHECK_MIXED];
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        const unsigned int other = random_below(at + 1u);
        order[at] = order[other];
        order[other] = first + at;
    }
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        const unsigned int from = line_after(&s_live, CHECK_FIRST - 1u + order[at]);
        (void)mmgr_line_put_n(out, s_live.text + from, line_after(&s_live, CHECK_FIRST + order[at]) - from);
    }
}

// Rounds of runs that change the records themselves. The text of a round stays where the whole text reads, and the next
// round goes on from it
static void records_checked(void)
{
    text_begun();
    cli_check(text_read(&s_live, CHECK_MORE), "the text of the records reads");
    unsigned int records = CHECK_RECORDS;
    unsigned int put = 0u;
    unsigned int read = 0u;
    unsigned int wrong = 0u;
    unsigned int apart = 0u;
    for (unsigned int round = 0u; round < CHECK_CHANGES; round += 1u)
    {
        char run[1024];
        const unsigned int first = random_below(records + 1u);
        const unsigned int rest = records - first;
        // one round of three gives some lines again in another order
        const int mixes = random_below(3u) == 0u;
        const unsigned int most = mixes ? CHECK_MIXED : 2u;
        const unsigned int gone = random_below((rest < most) ? (rest + 1u) : (most + 1u));
        const unsigned int come = mixes ? gone : random_below(3u);
        VerbaLinea out = mmgr_line_over(run, sizeof(run));
        if (mixes)
        {
            lines_mixed(&out, first, gone);
        }
        for (unsigned int at = 0u; !mixes && (at < come); at += 1u)
        {
            if (random_below(3u) == 0u)
            {
                record_put(&out, random_below(CHECK_RECORDS));
            }
            else
            {
                other_put(&out);
            }
        }
        // the run is below its room
        const unsigned int length = (unsigned int)out.at;
        text_replaced(CHECK_FIRST + first, gone, run, length);
        const int reads = text_read(&s_fresh, 0u);
        const unsigned int answer = run_put(CHECK_FIRST + first, gone, run, length);
        wrong += (!reads && (answer == REDDO2D_READ)) ? 1u : 0u;
        if (reads)
        {
            s_live.length = s_fresh.length;
            EMBED_CALL(memor.cpy, MemoriaCfg, .dst = s_live.text, .src = s_fresh.text, .bytes = s_fresh.length);
            records = (records - gone) + come;
            read += 1u;
            put += (answer == REDDO2D_READ) ? 1u : 0u;
        }
        else
        {
            // the text stays, and the fresh skeleton is that of the text again
            s_fresh.length = s_live.length;
            EMBED_CALL(memor.cpy, MemoriaCfg, .dst = s_fresh.text, .src = s_live.text, .bytes = s_live.length);
            (void)text_read(&s_fresh, 0u);
        }
        if ((reads && (answer != REDDO2D_READ)) || (!reads && (answer == REDDO2D_READ)))
        {
            (void)text_read(&s_live, CHECK_MORE);
        }
        apart += skeleton_same(&s_live.skeleton, &s_fresh.skeleton) ? 0u : 1u;
    }
    cli_check(wrong == 0u, "a run that makes a text that does not read is refused");
    cli_check(apart == 0u, "the skeleton with new, gone and renamed records is that of a fresh read");
    cli_check((read > (CHECK_CHANGES / 8u)) && (put > ((read * 3u) / 4u)), "most runs of records are put in");
}

// The statement of the attachment `at` of `s_live` with other keys at random onto `out`, with its name and its type
static void head_put(VerbaLinea *out, const Reddo2dAttachment *one)
{
    static const char *const s_types[7] = {
        " region", " boundingbox", " point", " clipping", " mesh hull 3 width 4 height 4", " linkedmesh parent sheet",
        " path"};
    static const char *const s_keys[5] = {"", " color 10203040", " color ff0000ff", " x 3", " path art"};
    mmgr_line_put(out, "attachment ");
    mmgr_line_put(out, s_live.skeleton.slots[one->slot].name);
    mmgr_line_ch(out, '.');
    mmgr_line_put(out, one->name);
    mmgr_line_put(out, s_types[one->type]);
    mmgr_line_put(out, s_keys[random_below(5u)]);
    mmgr_line_ch(out, '\n');
}

// A whole attachment at random onto `out`. Some have a name of the text, and some have a body with other counts. The
// last ones are no attachment
static void block_put(VerbaLinea *out)
{
    static const char *const s_blocks[CHECK_BLOCKS] = {
        "attachment root.body.shape region\ncircle 0 0 7 color 00ff00ff\nend\n",
        "attachment root.body.shape region\npath \"M 0 0 L 4 4\"\ncircle 1 1 2\nend\n",
        "attachment root.body.shape region\n",
        "attachment root.body.other region width 4 height 4\n",
        "attachment root.leg.boot.box boundingbox\nvertices 0 0 5 0 5 5\nend\n",
        "attachment root.leg.boot.box boundingbox\nbind root.leg 1 0 0 1 2 2\n"
        "vertices 1 root 0 0 1 1 root.leg 4 0 1 1 root 0 4 1\nend\n",
        "attachment root.leg.boot.cut clipping end root.body\nvertices 0 0 5 0 5 5 0 5\nend\n",
        "attachment root.arm.hand.glove.sheet mesh hull 3 width 4 height 4\nuvs 0 0 1 0 1 1\ntriangles 0 1 2\n"
        "vertices 1 1 4 1 4 4\nend\n",
        "attachment root.arm.hand.glove.sheet mesh hull 4 width 4 height 4\nuvs 0 0 1 0 1 1 0 1\n"
        "triangles 0 1 2 0 2 3\nvertices 0 0 4 0 4 4 0 4\nend\n",
        "attachment root.arm.hand.glove.copy linkedmesh parent sheet\n",
        "attachment root.arm.hand.glove.more linkedmesh parent sheet\n",
        "attachment root.arm.hand.glove.lost linkedmesh parent none\n",
        "attachment root.leg.boot.dot point x 2\n",
        "attachment root.none.dot point\n",
        "circle 0 0 5\n",
        "end\n"};
    mmgr_line_put(out, s_blocks[random_below(CHECK_BLOCKS)]);
}

// Rounds of runs inside of the skin: a new statement on an attachment, and whole attachments that come, go or change.
// The text of a round stays where the whole text reads
static void skin_checked(void)
{
    text_begun();
    cli_check(text_read(&s_live, CHECK_MORE), "the text of the skin reads");
    unsigned int put = 0u;
    unsigned int read = 0u;
    unsigned int wrong = 0u;
    unsigned int apart = 0u;
    for (unsigned int round = 0u; round < CHECK_CHANGES; round += 1u)
    {
        char run[2048];
        const Reddo2dSkeleton *const skeleton = &s_live.skeleton;
        const unsigned int count = skeleton->count.attachments;
        // a run at the place past the last attachment goes before the end of the skin
        const Reddo2dAttachment *const one = (count != 0u) ? &skeleton->attachments[random_below(count)] : NULL;
        const unsigned int way = (one == NULL) ? 3u : random_below(5u);
        VerbaLinea out = mmgr_line_over(run, sizeof(run));
        unsigned int line = (one != NULL) ? one->line : skeleton->skins[0].end_line;
        unsigned int gone = 0u;
        if (way < 2u)
        {
            head_put(&out, one);
            gone = 1u;
        }
        else if (way == 2u)
        {
            gone = one->end_line - one->line + 1u;
        }
        else
        {
            line = (way == 4u) ? skeleton->skins[0].end_line : line;
        }
        for (unsigned int block = (way < 2u) ? 2u : random_below(2u); block < 2u; block += 1u)
        {
            block_put(&out);
        }
        // the run is below its room
        const unsigned int length = (unsigned int)out.at;
        text_replaced(line, gone, run, length);
        const int reads = text_read(&s_fresh, 0u);
        const unsigned int answer = run_put(line, gone, run, length);
        wrong += (!reads && (answer == REDDO2D_READ)) ? 1u : 0u;
        read += reads ? 1u : 0u;
        put += (reads && (answer == REDDO2D_READ)) ? 1u : 0u;
        if (reads)
        {
            s_live.length = s_fresh.length;
            EMBED_CALL(memor.cpy, MemoriaCfg, .dst = s_live.text, .src = s_fresh.text, .bytes = s_fresh.length);
        }
        else
        {
            s_fresh.length = s_live.length;
            EMBED_CALL(memor.cpy, MemoriaCfg, .dst = s_fresh.text, .src = s_live.text, .bytes = s_live.length);
            (void)text_read(&s_fresh, 0u);
        }
        if (reads ? (answer != REDDO2D_READ) : ((answer == REDDO2D_READ) || (answer == REDDO2D_NO_CELL)))
        {
            (void)text_read(&s_live, CHECK_MORE);
        }
        apart += skeleton_same(&s_live.skeleton, &s_fresh.skeleton) ? 0u : 1u;
    }
    cli_check(wrong == 0u, "a run that makes a skin that does not read is refused");
    cli_check(apart == 0u, "the skeleton with other attachments is that of a fresh read");
    cli_check((read > (CHECK_CHANGES / 8u)) && (put > ((read * 3u) / 4u)), "most runs of attachments are put in");
}

// a run that the tables do not take: the answer says so, and the tables stay as they were
static int refused(unsigned int line, unsigned int count, const char *text)
{
    const unsigned int length = (unsigned int)EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = text, .cap = CHECK_TEXT);
    return (run_put(line, count, text, length) != REDDO2D_READ) && skeleton_same(&s_live.skeleton, &s_fresh.skeleton);
}

static void refusals_checked(void)
{
    text_begun();
    s_fresh.length = s_live.length;
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = s_fresh.text, .src = s_live.text, .bytes = s_live.length);
    cli_check(text_read(&s_live, 64u) && text_read(&s_fresh, 0u), "the text of the refusals reads");
    cli_check(refused(4u, 1u, "bone root.wing x 1\n"), "a name that others hold does not go");
    cli_check(refused(5u, 0u, "bone root.arm.rotate x 1\n"), "a name that ends with the word of a timeline is none");
    cli_check(refused(5u, 0u, "slot root.body.shape\n"), "a name that takes the name of an attachment is none");
    cli_check(refused(17u, 0u, "bone root.wing\n"), "a new line inside of a skin is none");
    cli_check(refused(4u, 1u, "bone root.arm x 1\n; a word\n"), "a line of words after a record is none");
    cli_check(refused(4u, 1u, ""), "a line that others hold does not go");
    cli_check(refused(4u, 1u, "bone root.arm x one\n"), "a statement that does not read is none");
    cli_check(refused(10u, 1u, "ik root.arm.reach bones root.arm target root.none\n"),
              "a target that the skeleton has not is none");
    cli_check(refused(15u, 1u, "skin default\n"), "a line that opens a block is none");
    cli_check(refused(17u, 1u, "circle 0 0 5\n"), "a line of a skin is none");
}

int program_main(int word_count, char **words)
{
    (void)word_count;
    (void)words;
    (void)pool_made(POOL_BYTES);
    rounds_checked();
    records_checked();
    skin_checked();
    refusals_checked();
    return cli_on_check();
}
