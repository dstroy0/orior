// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// edit_bone_split.c: Split of Spine for bones. A bone becomes a number of shorter bones along its axis x, and the last
// of them ends at the old tip. The bone itself is the first of them. It keeps its name, its child bones and its slots.
//
// With Nested, each new bone is a child of the bone before it. With no Nested, each new bone has the parent of the bone
// and its turn. A root has no parent, and thus its new bones always nest. With Fibonacci, the lengths follow the
// numbers of Fibonacci, the longest first. With no Fibonacci, they are equal.
//
// A new bone takes the color, the icon and the checks of the bone. Its name is the last link of the bone with the next
// number. The new statements stand after the statement of the bone
#include "edit_internal.h"

#include "cellularum_laboro/cellularum_laboro.h"

// the most digits at the end of a name that count as its number
#define SPLIT_DIGITS 4u

// the names of the new bones in the order of the text, and their count
typedef struct
{
    const Reddo2dEditCfg *args;
    char (*names)[REDDO2D_CHAIN_BYTES];
    unsigned int made;
} BoneSplit;

// 1 where the edit splits the bone `bone`: it is in the picks and has a length
static int split_takes(const Reddo2dEditCfg *args, unsigned int bone)
{
    // a length of a few thousand pixels fits a float
    const float length = (float)args->skeleton_read->bones[bone].value[REDDO2D_BONE_LENGTH];
    return edit_bone_picked(args->vertex_picks, bone) && (edit_rounded(length, EDIT_DRAG) > 0.0f);
}

// the count of the bones that the edit splits
static unsigned int split_count(const Reddo2dEditCfg *args)
{
    unsigned int count = 0u;
    for (unsigned int at = 0u; at < args->skeleton_read->count.bones; at += 1u)
    {
        count += split_takes(args, at) ? 1u : 0u;
    }
    return count;
}

// 1 where the new bones of the bone `bone` nest
static int split_nests(const Reddo2dEditCfg *args, unsigned int bone)
{
    return ((args->options & REDDO2D_SPLIT_NESTED) != 0u) || (args->skeleton_read->bones[bone].parent == REDDO2D_NONE);
}

// The bytes of the link `link` before its number, and the number that comes next into `number`. A link with no number,
// a link of digits alone and a long number keep the whole link, and the next number is 2
static embed_word split_stem(const char *link, unsigned int *number)
{
    static const char s_digits[] = "0123456789";
    const embed_word length = cellul.len(&(CatenaFinitaCfg){.src = link, .cap = REDDO2D_CHAIN_BYTES});
    embed_word at = 0u;
    embed_word stem = length;
    while (at < length)
    {
        at += EMBED_CALL(cellul.span_not, CatenaFinitaCfg, .src = link + at, .cap = length - at, .other = s_digits);
        const embed_word digits =
            EMBED_CALL(cellul.span, CatenaFinitaCfg, .src = link + at, .cap = length - at, .other = s_digits);
        stem = ((at + digits) == length) ? at : length;
        at += digits;
    }
    const int numbered = (stem != 0u) && (stem != length) && ((length - stem) <= SPLIT_DIGITS);
    // a number of SPLIT_DIGITS digits is far inside an unsigned int
    *number = numbered ? ((unsigned int)EMBED_CALL(cellul.to_ulong, TransfiguroCfg, .src = link + stem) + 1u) : 2u;
    return numbered ? stem : length;
}

// 1 where no thing of the skeleton and no new bone has the name `name`
static int split_vacant(const BoneSplit *split, const char *name)
{
    int vacant = edit_chain_vacant(split->args->skeleton_read, name, "", 0u);
    for (unsigned int at = 0u; vacant && (at < split->made); at += 1u)
    {
        vacant = EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = split->names[at], .other = name,
                            .cap = REDDO2D_CHAIN_BYTES) == EMBED_FALSE;
    }
    return vacant;
}

// The names of the `count` - 1 new bones of the bone `bone`. 1, or 0 where a chain is too long
static int split_bone_named(BoneSplit *split, unsigned int bone, unsigned int count)
{
    const Reddo2dSkeleton *const skeleton = split->args->skeleton_read;
    const char *const name = skeleton->bones[bone].name;
    const char *const dot =
        EMBED_CALL(cellul.chr_last, CatenaFinitaCfg, .src = name, .cap = REDDO2D_CHAIN_BYTES, .byte = '.');
    const char *const link = (dot != EMBED_NULL) ? (dot + 1) : name;
    const int nests = split_nests(split->args, bone);
    unsigned int number = 0u;
    const embed_word stem = split_stem(link, &number);
    // each name of the file and each new name takes at most one of the numbers that the walk tries
    const Reddo2dSkeletonCounts *const have = &skeleton->count;
    const unsigned int last = number + have->bones + have->slots + have->constraints + have->skins + have->events +
                              have->animations + REDDO2D_BONES;
    const char *front = name;
    int fits = 1;
    for (unsigned int piece = 1u; fits && (piece < count); piece += 1u)
    {
        char *const to = split->names[split->made];
        int vacant = 0;
        for (; fits && !vacant && (number <= last); number += 1u)
        {
            VerbaLinea line = mmgr_line_over(to, REDDO2D_CHAIN_BYTES);
            if (nests)
            {
                mmgr_line_put(&line, front);
                mmgr_line_ch(&line, '.');
            }
            else
            {
                // the link lies inside the name
                (void)mmgr_line_put_n(&line, name, (embed_word)(link - name));
            }
            (void)mmgr_line_put_n(&line, link, stem);
            mmgr_line_decimal(&line, number, 1u);
            fits = mmgr_line_ok(&line) != EMBED_FALSE;
            vacant = fits && split_vacant(split, to);
        }
        fits = fits && vacant;
        front = to;
        split->made += 1u;
    }
    return fits;
}

// the names of each new bone, with `count` bones for each bone that the edit splits. 1, or 0 where one does not fit
static int split_named(BoneSplit *split, unsigned int count)
{
    int fits = 1;
    split->made = 0u;
    for (unsigned int at = 0u; fits && (at < split->args->skeleton_read->count.bones); at += 1u)
    {
        fits = !split_takes(split->args, at) || split_bone_named(split, at, count);
    }
    return fits;
}

// the most bones that each of the `takes` bones can become inside the bound of the bones
static unsigned int split_room(const Reddo2dEditCfg *args, unsigned int takes)
{
    const unsigned int room = 1u + ((REDDO2D_BONES - args->skeleton_read->count.bones) / takes);
    return (room < REDDO2D_SPLITS) ? room : REDDO2D_SPLITS;
}

unsigned int reddo2d_edit_bone_splits(const Reddo2dEditCfg *args)
{
    const unsigned int takes = split_count(args);
    if (takes == 0u)
    {
        return 0u;
    }
    const embed_word room = (embed_word)REDDO2D_BONES * REDDO2D_CHAIN_BYTES;
    BoneSplit split = {.args = args, .names = g_platform_guard->temporary_buf_alloc(room, args->owner)};
    if (split.names == EMBED_NULL)
    {
        return 0u;
    }
    unsigned int most = split_room(args, takes);
    while ((most > 1u) && !split_named(&split, most))
    {
        most -= 1u;
    }
    g_platform_guard->buf_release(split.names, args->owner);
    return most;
}

// The end of each of the `count` bones along the length `length`, rounded, into `ends` from the place 1. The place 0
// has the start. The numbers of Fibonacci for REDDO2D_SPLITS bones have a sum under 2 to the power 24, which a float
// holds whole
static void split_ends(float length, unsigned int count, int fibonacci, float *ends)
{
    unsigned int shares[REDDO2D_SPLITS];
    unsigned int before = 1u;
    unsigned int share = 1u;
    unsigned int whole = 0u;
    for (unsigned int at = count; at > 0u; at -= 1u)
    {
        shares[at - 1u] = fibonacci ? share : 1u;
        whole += shares[at - 1u];
        const unsigned int next = before + share;
        before = share;
        share = next;
    }
    unsigned int passed = 0u;
    ends[0] = 0.0f;
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        passed += shares[at];
        ends[at + 1u] = edit_rounded(length * ((float)passed / (float)whole), EDIT_DRAG);
    }
}

// The keys of the statement `line` that a new bone takes, onto `out`. Each new bone takes the color, the icon and the
// checks, and one that does not nest takes the turn too
static void split_keys_put(StatementLine line, int nests, VerbaLinea *out)
{
    static const char *const s_keys[] = {"color",  "icon",   "visible", "name",   "select",  "rotation",
                                         "scaleX", "scaleY", "shearX",  "shearY", "inherit", "transform"};
    const unsigned int kinds = nests ? 5u : (unsigned int)(EMBED_SIZEOF(s_keys) / EMBED_SIZEOF(s_keys[0]));
    StatementWord words[REDDO2D_WORDS];
    unsigned int count = 0u;
    const int reads = statement_words_split(line.text, line.length, words, &count) == REDDO2D_READ;
    for (unsigned int at = 2u; reads && ((at + 1u) < count); at += 2u)
    {
        int takes = 0;
        for (unsigned int kind = 0u; !takes && (kind < kinds); kind += 1u)
        {
            takes = statement_word_is(words[at], s_keys[kind]);
        }
        if (takes)
        {
            // a quoted value takes its quotes with it
            const char *const from = statement_word_from(line.text, words[at + 1u]);
            const char *const to = statement_word_end(line.text + line.length, words[at + 1u]);
            mmgr_line_ch(out, ' ');
            (void)mmgr_line_put_n(out, words[at].text, words[at].length);
            mmgr_line_ch(out, ' ');
            (void)mmgr_line_put_n(out, from, (embed_word)(to - from));
        }
    }
}

// The statement of the bone `bone` with its new length, then the statements of its new bones, whose names start at the
// place `*name`. 1, or 0 where the matrix of the parent has no inverse
static int split_bone_put(const BoneSplit *split, EditWalk *walk, unsigned int bone, unsigned int *name)
{
    const Reddo2dEditCfg *const args = split->args;
    const Reddo2dPoseBone *const posed = &args->poses->bones[bone];
    const int nests = split_nests(args, bone);
    const PoseMatrix parent = pose_parent(args->poses, bone);
    const float whole = (parent.a * parent.d) - (parent.b * parent.c);
    if (!nests && (arith_abs_f32(whole) <= EDIT_SMALL))
    {
        return 0;
    }
    float ends[REDDO2D_SPLITS + 1u];
    split_ends(posed->local.length, args->count, (args->options & REDDO2D_SPLIT_FIBONACCI) != 0u, ends);
    const StatementLine line = statement_line(args->text, args->length, walk->at);
    Reddo2dPoseValues values = posed->local;
    values.length = ends[1];
    int written = edit_walk_statement(args, walk, &values, REDDO2D_EDIT_BIT(REDDO2D_BONE_LENGTH));
    if (args->text[walk->at - 1u] != '\n')
    {
        // the open last line of the text ends before a new statement
        mmgr_line_ch(args->out, '\n');
    }
    // the way of a unit along the bone, in the axes of its parent
    const float across = nests ? 0.0f : (((posed->a * parent.d) - (posed->c * parent.b)) / whole);
    const float down = nests ? 0.0f : (((posed->c * parent.a) - (posed->a * parent.c)) / whole);
    for (unsigned int piece = 1u; piece < args->count; piece += 1u)
    {
        // the blanks before the statement go before each new one
        const char *const front = args->text + line.at;
        (void)mmgr_line_put_n(args->out, front, (embed_word)(line.text - front));
        mmgr_line_put(args->out, "bone ");
        statement_name_put(args->out, split->names[*name]);
        const float before = ends[piece] - ends[piece - 1u];
        const float x = nests ? before : (posed->local.x + (across * ends[piece]));
        mmgr_line_put(args->out, " x ");
        statement_value_put(args->out, (double)edit_rounded(x, EDIT_DRAG));
        if (!nests)
        {
            mmgr_line_put(args->out, " y ");
            statement_value_put(args->out, (double)edit_rounded(posed->local.y + (down * ends[piece]), EDIT_DRAG));
        }
        mmgr_line_put(args->out, " length ");
        statement_value_put(args->out, (double)edit_rounded(ends[piece + 1u] - ends[piece], EDIT_DRAG));
        split_keys_put(line, nests, args->out);
        mmgr_line_ch(args->out, '\n');
        *name += 1u;
    }
    return written;
}

// The run of the text with each new bone. A bone goes down one line and one place in the table for each new bone before
// it
static int split_put(const BoneSplit *split)
{
    const Reddo2dEditCfg *const args = split->args;
    const Reddo2dSkeleton *const skeleton = args->skeleton_read;
    EditWalk walk = {.line = 1u};
    unsigned int name = 0u;
    int written = 1;
    int begun = 0;
    // the bones stand in the order of the text
    for (unsigned int at = 0u; written && (at < skeleton->count.bones); at += 1u)
    {
        const unsigned int place = at + name;
        if (at == args->bone)
        {
            *args->lines_out = skeleton->bones[at].line + name;
        }
        if (edit_bone_picked(args->vertex_picks, at))
        {
            args->picks_out[place / 64u] |= 1ULL << (place % 64u);
        }
        if (split_takes(args, at))
        {
            edit_walked(args, &walk, skeleton->bones[at].line, begun);
            args->places_out[0] = begun ? args->places_out[0] : walk.line;
            begun = 1;
            written = split_bone_put(split, &walk, at, &name);
        }
    }
    args->places_out[1] = (walk.at < args->length) ? walk.line : 0u;
    return written && begun && (mmgr_line_ok(args->out) != EMBED_FALSE);
}

int reddo2d_edit_bone_split(const Reddo2dEditCfg *args)
{
    const unsigned int takes = split_count(args);
    if ((takes == 0u) || (args->count < 2u) || (args->count > split_room(args, takes)))
    {
        return 0;
    }
    const embed_word room = (embed_word)REDDO2D_BONES * REDDO2D_CHAIN_BYTES;
    BoneSplit split = {.args = args, .names = g_platform_guard->temporary_buf_alloc(room, args->owner)};
    if (split.names == EMBED_NULL)
    {
        return 0;
    }
    edit_bones_placed(args->poses);
    const int made = split_named(&split, args->count) && split_put(&split);
    g_platform_guard->buf_release(split.names, args->owner);
    return made;
}
