// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// skeleton_put_pieces.c: the pieces of one edit put into the tables of a skeleton as one change. An edit such as a
// delete of a bone changes lines at many places, and the skeleton is whole again with all of them alone.
//
// The pieces inside of the animations go in together. One walk of the keys takes out those that go, and moves the line
// of each other key. The keys that come in are in the order of the table, and one merge from the end puts them in.
// Each other piece is a run of its own (skeleton_put.c).
//
// The records that a line names must be there while the line comes in. Thus a delete goes from the last piece to the
// first, and what adds or renames goes from the first to the last
#include "cellularum_laboro/cellularum_laboro.h"
#include "dopesheet_edit.h"
#include "memoria_operor/memoria_operor.h"
#include "skeleton_internal.h"

// A piece inside of an animation. First come the place of its animation and the first line that it takes in the text.
// Then come the key that goes out with the least line, REDDO2D_NONE for none, and that line
typedef struct
{
    unsigned int animation;
    unsigned int key;
    unsigned int key_line;
} KeyedPiece;

// The keys on their way in. First come the skeleton, the pieces with their count, and what each one has. The shifts
// are those of the lines after each piece. Then come the tables of the keys that come in. `come` has the keys that come
// for each animation, and `gone` is the count of the keys that go
typedef struct
{
    Reddo2dSkeleton *skeleton;
    const Reddo2dSkeletonCfg *args;
    const Reddo2dSkeletonPiece *pieces;
    unsigned int count;
    KeyedPiece *keyed;
    DopesheetShift *shifts;
    Reddo2dSkeleton made;
    unsigned int *come;
    unsigned int gone;
} KeysPut;

// The animation that has the piece `piece` inside of its block, from the place `from` on, REDDO2D_NONE for none
static unsigned int keys_animation_found(const Reddo2dSkeleton *skeleton, const Reddo2dSkeletonPiece *piece,
                                         unsigned int from)
{
    unsigned int at = from;
    while ((at < skeleton->count.animations) && (skeleton->animations[at].end_line < piece->line))
    {
        at += 1u;
    }
    const int inside = (at < skeleton->count.animations) && (skeleton->animations[at].line < piece->line) &&
                       ((piece->line + piece->out) <= skeleton->animations[at].end_line);
    return inside ? at : REDDO2D_NONE;
}

// The last piece at the line `line` or before it, REDDO2D_NONE for none
static unsigned int keys_piece_found(const KeysPut *put, unsigned int line)
{
    unsigned int low = 0u;
    unsigned int high = put->count;
    while (low < high)
    {
        const unsigned int middle = low + ((high - low) >> 1u);
        const int reached = put->pieces[middle].line <= line;
        low = reached ? (middle + 1u) : low;
        high = reached ? high : middle;
    }
    return (low != 0u) ? (low - 1u) : REDDO2D_NONE;
}

// The keys whose lines go out found by one walk. Each takes the line 0, which no key has, and its piece takes the first
static void keys_gone_found(KeysPut *put)
{
    Reddo2dSkeleton *const skeleton = put->skeleton;
    for (unsigned int at = 0u; at < skeleton->count.keys; at += 1u)
    {
        Reddo2dKey *const key = &skeleton->keys[at];
        const unsigned int found = keys_piece_found(put, key->line);
        const int goes = (found != REDDO2D_NONE) && (key->line < (put->pieces[found].line + put->pieces[found].out));
        if (goes)
        {
            KeyedPiece *const keyed = &put->keyed[found];
            const int first = (keyed->key == REDDO2D_NONE) || (key->line < keyed->key_line);
            keyed->key = first ? at : keyed->key;
            keyed->key_line = first ? key->line : keyed->key_line;
            key->line = 0u;
            put->gone += 1u;
        }
    }
}

// The offsets of the deform keys that the piece `at` brings, from the key `from` on. They go after the numbers of the
// skeleton. A statement that comes in alone for that of a deform key keeps the offsets of the lines after it
static void keys_offsets_placed(const KeysPut *put, unsigned int at, unsigned int from)
{
    const Reddo2dSkeleton *const skeleton = put->skeleton;
    const KeyedPiece *const keyed = &put->keyed[at];
    const Reddo2dKey *const old = &skeleton->keys[keyed->key];
    for (unsigned int each = from; each < put->made.count.keys; each += 1u)
    {
        Reddo2dKey *const key = &put->made.keys[each];
        if (key->timeline != REDDO2D_TIMELINE_DEFORM)
        {
            continue;
        }
        const int alone = (put->pieces[at].out == 1u) && (put->made.count.keys == (from + 1u)) &&
                          (old->timeline == REDDO2D_TIMELINE_DEFORM) && (key->value[REDDO2D_DEFORM_COUNT] == 0.0);
        // the places in the table of numbers are far inside the whole numbers of a double
        key->value[REDDO2D_DEFORM_FIRST] = alone ? old->value[REDDO2D_DEFORM_FIRST]
                                                 : (key->value[REDDO2D_DEFORM_FIRST] + (double)skeleton->count.numbers);
        key->value[REDDO2D_DEFORM_COUNT] = alone ? old->value[REDDO2D_DEFORM_COUNT] : key->value[REDDO2D_DEFORM_COUNT];
    }
}

// The lines of each piece read into the tables of the keys that come in, with the shift of the lines after the piece. A
// key takes the time and the curve of the first key that goes out with its piece. The answer is REDDO2D_READ, or a
// refusal. A piece with a `time` of its own is one, and so is a piece of new keys alone
static unsigned int keys_read(KeysPut *put)
{
    Reddo2dAnimation block = {.keys = 0u};
    put->made.animations = &block;
    unsigned int answer = REDDO2D_READ;
    unsigned int lines = 0u;
    for (unsigned int at = 0u; (answer == REDDO2D_READ) && (at < put->count); at += 1u)
    {
        const Reddo2dSkeletonPiece *const piece = &put->pieces[at];
        const KeyedPiece *const keyed = &put->keyed[at];
        const unsigned int from = put->made.count.keys;
        // the sum wraps below 0 as unsigned, and a line plus the sum wraps back
        const unsigned int first = piece->line + lines - 1u;
        unsigned int last = first;
        if (piece->bytes != 0u)
        {
            if (keyed->key == REDDO2D_NONE)
            {
                return REDDO2D_UNKNOWN;
            }
            const Reddo2dKey *const old = &put->skeleton->keys[keyed->key];
            SkeletonRead read = {.skeleton = &put->made,
                                 .text = put->args->text,
                                 .walk = 2u,
                                 .line = first,
                                 .block = SKELETON_ANIMATION,
                                 .timed = 1,
                                 .time = old->time,
                                 .curve = old->curve,
                                 .deform = REDDO2D_NONE};
            EMBED_CALL(memor.cpy, MemoriaCfg, .dst = read.bezier, .src = old->bezier,
                       .bytes = EMBED_SIZEOF(read.bezier));
            // the text of an edit is under REDDO2D_FILE_BYTES, which an unsigned int holds
            answer = skeleton_walked(&read, (unsigned int)piece->from, (unsigned int)(piece->from + piece->bytes));
            answer = ((answer == REDDO2D_READ) && (read.time != old->time)) ? REDDO2D_UNKNOWN : answer;
            last = read.line;
            keys_offsets_placed(put, at, from);
            put->come[keyed->animation] += put->made.count.keys - from;
        }
        lines += (last - first) - piece->out;
        put->shifts[at] = (DopesheetShift){.at = piece->line + piece->out, .lines = lines};
    }
    put->made.animations = put->skeleton->animations;
    return answer;
}

// The keys that stay moved together, with the lines after the pieces. The first key of each animation, and its count,
// are those of the keys that stay
static void keys_gone_taken(const KeysPut *put)
{
    Reddo2dSkeleton *const skeleton = put->skeleton;
    unsigned int kept = 0u;
    for (unsigned int each = 0u; each < skeleton->count.animations; each += 1u)
    {
        Reddo2dAnimation *const animation = &skeleton->animations[each];
        const unsigned int first = kept;
        for (unsigned int at = 0u; at < animation->keys; at += 1u)
        {
            const Reddo2dKey *const key = &skeleton->keys[animation->first_key + at];
            if (key->line != 0u)
            {
                skeleton->keys[kept] = *key;
                skeleton->keys[kept].line += dopesheet_shift_found(put->shifts, put->count, key->line).lines;
                kept += 1u;
            }
        }
        animation->first_key = first;
        animation->keys = kept - first;
    }
    skeleton->count.keys = kept;
}

// The keys of one animation merged from the end: those that stay, and the `come` keys at `made`. `end` is the place
// after the last of them. 1, or 0 where a key stands twice
static int keys_merged(Reddo2dSkeleton *skeleton, Reddo2dAnimation *animation, const Reddo2dKey *made,
                       unsigned int come, unsigned int end)
{
    unsigned int kept = animation->keys;
    unsigned int left = come;
    unsigned int to = end;
    int whole = 1;
    while (left > 0u)
    {
        const Reddo2dKey *const own = (kept != 0u) ? &skeleton->keys[animation->first_key + kept - 1u] : EMBED_NULL;
        const int order = (own != EMBED_NULL) ? skeleton_key_order(own, &made[left - 1u]) : -1;
        whole = whole && (order != 0);
        to -= 1u;
        skeleton->keys[to] = (order > 0) ? *own : made[left - 1u];
        kept -= (order > 0) ? 1u : 0u;
        left -= (order > 0) ? 0u : 1u;
    }
    // the rest of the keys that stay moves as one
    EMBED_CALL(memor.move_up, MemoriaCfg, .dst = &skeleton->keys[to - kept],
               .src = &skeleton->keys[animation->first_key], .bytes = kept * EMBED_SIZEOF(Reddo2dKey));
    animation->keys += come;
    // an animation with no key has the place 0, as the read of a text gives it
    animation->first_key = (animation->keys != 0u) ? (to - kept) : 0u;
    return whole;
}

// The keys that come in put into the table, which has room for them. Then the time of the last key of each animation
// found again. 1, or 0 where a key stands twice or where the pool has no cell for the sort
static int keys_put(const KeysPut *put)
{
    Reddo2dSkeleton *const skeleton = put->skeleton;
    Reddo2dKey *const made = put->made.keys;
    int whole = 1;
    unsigned int from = put->made.count.keys;
    unsigned int end = skeleton->count.keys + from;
    skeleton->count.keys = end;
    for (unsigned int left = skeleton->count.animations; left > 0u; left -= 1u)
    {
        Reddo2dAnimation *const animation = &skeleton->animations[left - 1u];
        const unsigned int come = put->come[left - 1u];
        from -= come;
        whole = (statement_sorted(&made[from], come, EMBED_SIZEOF(Reddo2dKey), skeleton_key_order, put->args->owner) ==
                 0u) &&
                whole;
        const unsigned int first = end - (animation->keys + come);
        whole = keys_merged(skeleton, animation, &made[from], come, end) && whole;
        end = first;
        double last = 0.0;
        for (unsigned int at = 0u; at < animation->keys; at += 1u)
        {
            const double time = skeleton->keys[animation->first_key + at].time;
            last = (time > last) ? time : last;
        }
        animation->duration = last;
    }
    return whole;
}

// The room that the lines of the pieces need into `counts`: the keys, the numbers of their offsets, and the strings
static unsigned int keys_counted(const KeysPut *put, Reddo2dSkeletonCounts *counts)
{
    unsigned int answer = REDDO2D_READ;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = counts, .val = 0, .bytes = EMBED_SIZEOF(*counts));
    for (unsigned int at = 0u; (answer == REDDO2D_READ) && (at < put->count); at += 1u)
    {
        Reddo2dSkeletonCounts own;
        answer =
            EMBED_CALL(reddo2d_skeleton.counted, Reddo2dSkeletonCfg, .text = put->args->text + put->pieces[at].from,
                       // a text under REDDO2D_FILE_BYTES fits an unsigned int
                       .length = (unsigned int)put->pieces[at].bytes, .counts_out = &own);
        if (answer == REDDO2D_READ)
        {
            counts->keys += own.keys;
            counts->numbers += own.numbers;
            counts->strings += own.strings;
        }
    }
    return answer;
}

// The pieces of `put`, each inside of an animation, put into the keys. The answer is REDDO2D_READ, or a refusal
static unsigned int keys_pieces_put(KeysPut *put)
{
    Reddo2dSkeleton *const skeleton = put->skeleton;
    Reddo2dSkeletonCounts counts;
    unsigned int answer = keys_counted(put, &counts);
    if (answer != REDDO2D_READ)
    {
        return answer;
    }
    // the tables of the lines of a text under REDDO2D_FILE_BYTES fit an embed_word
    void *const cell = g_platform_guard->temporary_buf_alloc(
        (embed_word)EMBED_CALL(reddo2d_skeleton.bytes, Reddo2dSkeletonCfg, .counts = &counts), put->args->owner);
    if (cell == EMBED_NULL)
    {
        return REDDO2D_NO_CELL;
    }
    Reddo2dSkeleton tables;
    EMBED_CALL(reddo2d_skeleton.laid, Reddo2dSkeletonCfg, .counts = &counts, .cell = cell, .skeleton = &tables);
    put->made = *skeleton;
    put->made.keys = tables.keys;
    put->made.numbers = tables.numbers;
    put->made.room.keys = counts.keys;
    put->made.room.numbers = counts.numbers;
    put->made.count.keys = 0u;
    put->made.count.numbers = 0u;
    keys_gone_found(put);
    answer = keys_read(put);
    const unsigned int numbers = put->made.count.numbers;
    const int fits = ((skeleton->count.keys - put->gone + put->made.count.keys) <= skeleton->room.keys) &&
                     (numbers <= (skeleton->room.numbers - skeleton->count.numbers));
    answer = ((answer == REDDO2D_READ) && !fits) ? REDDO2D_TABLE_FULL : answer;
    for (unsigned int at = 0u; (answer == REDDO2D_READ) && (at < put->made.count.keys); at += 1u)
    {
        unsigned int *const own = put->made.keys[at].text;
        answer = skeleton_string_put(skeleton, put->args->text, &own[0], own[1]) ? answer : REDDO2D_TABLE_FULL;
    }
    if (answer == REDDO2D_READ)
    {
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = &skeleton->numbers[skeleton->count.numbers], .src = put->made.numbers,
                   .bytes = numbers * EMBED_SIZEOF(float));
        skeleton->count.numbers += numbers;
        keys_gone_taken(put);
        dopesheet_lines_shifted(skeleton, put->shifts, put->count);
        answer = keys_put(put) ? REDDO2D_READ : REDDO2D_TWICE;
    }
    g_platform_guard->buf_release(cell, put->args->owner);
    return answer;
}

// The `count` pieces at `pieces` put into the keys, with the cell of what each has. The answer is REDDO2D_READ, or a
// refusal
static unsigned int keys_pieces_begun(const Reddo2dSkeletonCfg *args, const Reddo2dSkeletonPiece *pieces,
                                      unsigned int count)
{
    if (count == 0u)
    {
        return REDDO2D_READ;
    }
    const unsigned int animations = args->skeleton->count.animations;
    const embed_word each = EMBED_SIZEOF(KeyedPiece) + EMBED_SIZEOF(DopesheetShift);
    KeyedPiece *const cell = g_platform_guard->temporary_buf_alloc(
        ((embed_word)count * each) + ((embed_word)animations * EMBED_SIZEOF(unsigned int)), args->owner);
    if (cell == EMBED_NULL)
    {
        return REDDO2D_NO_CELL;
    }
    DopesheetShift *const shifts = (DopesheetShift *)(void *)(cell + count);
    KeysPut put = {.skeleton = args->skeleton,
                   .args = args,
                   .pieces = pieces,
                   .count = count,
                   .keyed = cell,
                   .shifts = shifts,
                   .come = (unsigned int *)(void *)(shifts + count)};
    EMBED_CALL(memor.set, MemoriaCfg, .dst = put.come, .val = 0, .bytes = animations * EMBED_SIZEOF(unsigned int));
    unsigned int from = 0u;
    int inside = 1;
    for (unsigned int at = 0u; inside && (at < count); at += 1u)
    {
        const unsigned int found = keys_animation_found(args->skeleton, &pieces[at], from);
        inside = found != REDDO2D_NONE;
        from = inside ? found : from;
        cell[at] = (KeyedPiece){.animation = found, .key = REDDO2D_NONE};
    }
    const unsigned int answer = inside ? keys_pieces_put(&put) : REDDO2D_UNKNOWN;
    g_platform_guard->buf_release(cell, args->owner);
    return answer;
}

// the lines of the `bytes` bytes at `text`, each with its line end
static unsigned int pieces_lines(const char *text, embed_word bytes)
{
    unsigned int lines = 0u;
    const char *at = text;
    const char *const end = text + bytes;
    while (at < end)
    {
        const char *const stop =
            EMBED_CALL(memor.chr, MemoriaCfg, .src = at, .val = '\n', .bytes = (embed_word)(end - at));
        at = (stop != EMBED_NULL) ? (stop + 1) : end;
        lines += 1u;
    }
    return lines;
}

// The `bytes` bytes from `from` on of the text of the edit put in the place of `out` lines from the line `line` on. The
// answer is that of reddo2d_skeleton_put
static unsigned int pieces_lines_put(const Reddo2dSkeletonCfg *args, unsigned int line, unsigned int out,
                                     embed_word from, embed_word bytes)
{
    return EMBED_CALL(reddo2d_skeleton.put, Reddo2dSkeletonCfg, .skeleton = args->skeleton, .line = line,
                      .lines_count = out, .text = args->text + from,
                      // a text under REDDO2D_FILE_BYTES fits an unsigned int
                      .length = (unsigned int)bytes, .pieces_read = args->pieces_read, .way = args->way,
                      .owner = args->owner);
}

// whether the line `line` lies in the body of an attachment
static int pieces_in_body(const Reddo2dSkeleton *skeleton, unsigned int line)
{
    int inside = 0;
    for (unsigned int at = 0u; !inside && (at < skeleton->count.attachments); at += 1u)
    {
        inside = (skeleton->attachments[at].line < line) && (line <= skeleton->attachments[at].end_line);
    }
    return inside;
}

// whether a skin or an animation ends at the line `line`
static int pieces_block_ends(const Reddo2dSkeleton *skeleton, unsigned int line)
{
    int ends = 0;
    for (unsigned int at = 0u; !ends && (at < skeleton->count.animations); at += 1u)
    {
        ends = skeleton->animations[at].end_line == line;
    }
    for (unsigned int at = 0u; !ends && (at < skeleton->count.skins); at += 1u)
    {
        ends = skeleton->skins[at].end_line == line;
    }
    return ends;
}

// The piece `piece`, outside of the keys, put at the line `line`. Most pieces are a run of their own, and these are
// not:
// - a new name in the body of an attachment changes no record, as the records hold places
// - a whole skin or a whole animation goes, and the placeholders of the skin can come for it
// - placeholders come before the statement of a skin
// - a whole animation or a whole skin comes after the `end` of another one
//
// The answer is REDDO2D_READ, or a refusal
static unsigned int pieces_run_put(const Reddo2dSkeletonCfg *args, const Reddo2dSkeletonPiece *piece, unsigned int line)
{
    Reddo2dSkeleton *const skeleton = args->skeleton;
    const char *const text = args->text + piece->from;
    const unsigned int come = pieces_lines(text, piece->bytes);
    if ((args->way == REDDO2D_PIECES_RENAME) && (come == piece->out) && pieces_in_body(skeleton, line))
    {
        return REDDO2D_READ;
    }
    const unsigned int block = skeleton_put_block_found(skeleton, line, piece->out);
    if (block != REDDO2D_NONE)
    {
        if (!skeleton_put_block_taken(skeleton, block))
        {
            return REDDO2D_NAME_UNKNOWN;
        }
        // the sum wraps below 0 as unsigned, and a line plus the sum wraps back
        skeleton_lines_moved(skeleton, line + piece->out, 0u - piece->out);
        return (come != 0u) ? pieces_lines_put(args, line, 0u, piece->from, piece->bytes) : REDDO2D_READ;
    }
    if ((piece->out != 1u) || (come < 2u))
    {
        return pieces_lines_put(args, line, piece->out, piece->from, piece->bytes);
    }
    if (skeleton_put_head_found(skeleton, line) != REDDO2D_NONE)
    {
        // the statement of the skin is the last line, and the text has a line end before it
        const char *const stop =
            EMBED_CALL(cellul.chr_last, CatenaFinitaCfg, .src = text, .cap = piece->bytes - 1u, .byte = '\n');
        const embed_word front = (stop != EMBED_NULL) ? ((embed_word)(stop - text) + 1u) : 0u;
        const unsigned int answer = pieces_lines_put(args, line, 0u, piece->from, front);
        return (answer == REDDO2D_READ)
                   ? pieces_lines_put(args, line + come - 1u, 1u, piece->from + front, piece->bytes - front)
                   : answer;
    }
    if (pieces_block_ends(skeleton, line))
    {
        const char *const stop = EMBED_CALL(memor.chr, MemoriaCfg, .src = text, .val = '\n', .bytes = piece->bytes);
        // the first of two lines has a line end
        const embed_word front = (stop != EMBED_NULL) ? ((embed_word)(stop - text) + 1u) : piece->bytes;
        return pieces_lines_put(args, line + 1u, 0u, piece->from + front, piece->bytes - front);
    }
    return pieces_lines_put(args, line, piece->out, piece->from, piece->bytes);
}

// the line of the statement of the record at `place`, 0 for a place of no such record
static unsigned int pieces_record_line(const Reddo2dSkeleton *skeleton, unsigned int place)
{
    const unsigned int at = REDDO2D_SKELETON_INDEX(place);
    switch (REDDO2D_SKELETON_KIND(place))
    {
    case REDDO2D_SKELETON_BONE:
        return skeleton->bones[at].line;
    case REDDO2D_SKELETON_SLOT:
        return skeleton->slots[at].line;
    case REDDO2D_SKELETON_CONSTRAINT:
        return skeleton->constraints[at].line;
    case REDDO2D_SKELETON_EVENT:
        return skeleton->events[at].line;
    case REDDO2D_SKELETON_SKIN:
        return skeleton->skins[at].line;
    case REDDO2D_SKELETON_ANIMATION:
        return skeleton->animations[at].line;
    default:
        return 0u;
    }
}

// The name that the pieces of a rename give the statement at the line `line`, into `name` of REDDO2D_CHAIN_BYTES: 1, or
// 0 where no piece has that line alone
static int pieces_name_found(const Reddo2dSkeletonCfg *args, unsigned int line, char *name)
{
    unsigned int low = 0u;
    unsigned int high = args->pieces_count;
    while (low < high)
    {
        const unsigned int middle = low + ((high - low) >> 1u);
        const int below = args->pieces_read[middle].line < line;
        low = below ? (middle + 1u) : low;
        high = below ? high : middle;
    }
    const Reddo2dSkeletonPiece *const piece = (low < args->pieces_count) ? &args->pieces_read[low] : EMBED_NULL;
    if ((piece == EMBED_NULL) || (piece->line != line) || (piece->out != 1u) || (piece->bytes == 0u))
    {
        return 0;
    }
    StatementWord words[REDDO2D_WORDS];
    unsigned int count = 0u;
    // a text under REDDO2D_FILE_BYTES fits an unsigned int
    const StatementLine come = statement_line(args->text + piece->from, (unsigned int)piece->bytes, 0u);
    return (statement_words_split(come.text, come.length, words, &count) == REDDO2D_READ) && (count > 1u) &&
           (statement_name_set(name, words[1]) == REDDO2D_READ);
}

// Two records of a rename can take each other's names, and one can take the name that another one gives up. The pieces
// come in one after another, and for a time two records would have one name. Thus each record with a new name first
// gives its old one up in the table of names. It has a name there that no text can give until its piece comes.
//
// The table stays as it is where no new name stands in it. 1, or 0 where the pool has no cell
static int pieces_names_freed(const Reddo2dSkeletonCfg *args)
{
    Reddo2dSkeleton *const skeleton = args->skeleton;
    const unsigned int count = skeleton->count.names;
    Reddo2dNameKey *const spare = g_platform_guard->temporary_buf_alloc(
        ((embed_word)count + 1u) * (EMBED_SIZEOF(Reddo2dNameKey) + 1u), args->owner);
    if (spare == EMBED_NULL)
    {
        return 0;
    }
    unsigned char *const changes = (unsigned char *)(spare + count);
    int taken = 0;
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        char name[REDDO2D_CHAIN_BYTES];
        const Reddo2dNameKey *const own = &skeleton->names[at];
        const int changed =
            pieces_name_found(args, pieces_record_line(skeleton, own->place), name) &&
            (EMBED_CALL(memor.cmp, MemoriaCfg, .src = name, .other = own->name, .bytes = REDDO2D_CHAIN_BYTES) != 0);
        changes[at] = changed ? 1u : 0u;
        taken =
            taken || (changed && (EMBED_CALL(reddo2d_skeleton.found, Reddo2dSkeletonCfg, .skeleton_read = skeleton,
                                             .name = name, .scopes = REDDO2D_SCOPE_BIT(own->scope)) != REDDO2D_NONE));
    }
    for (unsigned int at = 0u; taken && (at < count); at += 1u)
    {
        if (changes[at] != 0u)
        {
            Reddo2dNameKey *const own = &skeleton->names[at];
            EMBED_CALL(memor.set, MemoriaCfg, .dst = own->name, .val = 0, .bytes = REDDO2D_CHAIN_BYTES);
            VerbaLinea line = mmgr_line_over(own->name, REDDO2D_CHAIN_BYTES);
            // no word of a text has this byte
            mmgr_line_ch(&line, '\n');
            mmgr_line_decimal(&line, at, 1u);
        }
    }
    const int sorted = !taken || (EMBED_CALL(reddo2d_chain.names_sorted, Reddo2dChainCfg, .keys = skeleton->names,
                                             .names_count = count, .scratch = spare) == 0u);
    g_platform_guard->buf_release(spare, args->owner);
    return sorted;
}

unsigned int reddo2d_skeleton_pieces_put(const Reddo2dSkeletonCfg *args)
{
    Reddo2dSkeleton *const skeleton = args->skeleton;
    const Reddo2dSkeletonPiece *const pieces = args->pieces_read;
    Reddo2dSkeletonPiece *const inside = g_platform_guard->temporary_buf_alloc(
        ((embed_word)args->pieces_count + 1u) * EMBED_SIZEOF(Reddo2dSkeletonPiece), args->owner);
    if (inside == EMBED_NULL)
    {
        return REDDO2D_NO_CELL;
    }
    const int goes = args->way == REDDO2D_PIECES_GO;
    unsigned int answer =
        ((args->way != REDDO2D_PIECES_RENAME) || pieces_names_freed(args)) ? REDDO2D_READ : REDDO2D_NO_CELL;
    unsigned int count = 0u;
    unsigned int lines = 0u;
    unsigned int animation = 0u;
    for (unsigned int at = 0u; (answer == REDDO2D_READ) && (at < args->pieces_count); at += 1u)
    {
        Reddo2dSkeletonPiece piece = pieces[at];
        // the sum wraps below 0 as unsigned, and a line plus the sum wraps back
        piece.line += lines;
        const unsigned int found = keys_animation_found(skeleton, &piece, animation);
        if (found != REDDO2D_NONE)
        {
            animation = found;
            inside[count] = piece;
            count += 1u;
        }
        else if (!goes)
        {
            answer = pieces_run_put(args, &piece, piece.line);
            lines += pieces_lines(args->text + piece.from, piece.bytes) - piece.out;
        }
    }
    answer = (answer == REDDO2D_READ) ? keys_pieces_begun(args, inside, count) : answer;
    // The keys of a delete went first, and a piece after them moved by the lines of each. The walk back passes each
    // piece of the keys, and those before it have the rest
    unsigned int moved = 0u;
    for (unsigned int at = 0u; goes && (at < count); at += 1u)
    {
        moved += pieces_lines(args->text + inside[at].from, inside[at].bytes) - inside[at].out;
    }
    for (unsigned int left = args->pieces_count; goes && (answer == REDDO2D_READ) && (left > 0u); left -= 1u)
    {
        const Reddo2dSkeletonPiece *const piece = &pieces[left - 1u];
        const int keyed = (count != 0u) && (inside[count - 1u].line == piece->line);
        count -= keyed ? 1u : 0u;
        moved -= keyed ? (pieces_lines(args->text + piece->from, piece->bytes) - piece->out) : 0u;
        answer = keyed ? answer : pieces_run_put(args, piece, piece->line + moved);
    }
    g_platform_guard->buf_release(inside, args->owner);
    unsigned int line = 0u;
    // each name is there only now, and a new name can give a thing another parent
    const int renames = args->way == REDDO2D_PIECES_RENAME;
    answer = ((answer == REDDO2D_READ) && renames) ? skeleton_parents_resolved(skeleton, &line) : answer;
    answer = (answer == REDDO2D_READ) ? skeleton_attachments_sorted(skeleton, args->owner) : answer;
    answer = (answer == REDDO2D_READ) ? skeleton_deforms_resolved(skeleton, &line) : answer;
    for (unsigned int at = 0u; (answer == REDDO2D_READ) && (at < skeleton->count.animations); at += 1u)
    {
        answer = (skeleton->animations[at].start > skeleton->animations[at].duration) ? REDDO2D_RANGE : answer;
    }
    return answer;
}
