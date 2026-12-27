// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// ksc.c: a system's .ksc read, its rows read and replaced, and written back whole (ksc.h)
#include "ksc.h"
#include "../../platform/platform.h"
#include "cellularum_laboro/cellularum_laboro.h"
#include "memoria_operor/memoria_operor.h"

#include "../../text/parsers/line_read.h"
#include "../../text/parsers/who.h"

// the order of the texts `left` and `right`, each read to its terminator or to `cap`: below 0 where `left`
// comes first, 0 where they are the same, above 0 where `right` does
static inline int ksc_text_order(const char *left, const char *right, embed_word cap)
{
    const embed_word left_length = EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = left, .cap = cap);
    const embed_word right_length = EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = right, .cap = cap);
    const embed_word shorter = (left_length < right_length) ? left_length : right_length;
    const embed_word reach = (shorter < cap) ? (shorter + 1u) : cap;
    const embed_word differs =
        EMBED_CALL(cellul.diff, CatenaFinitaCfg, .src = left, .cap = reach, .other = right, .ci = EMBED_FALSE);
    if (differs >= reach)
    {
        return 0;
    }
    // a byte of a text read as unsigned, and its order as a signed count
    return (int)(unsigned char)left[differs] - (int)(unsigned char)right[differs];
}

// the max answers over which the call takes the counts of a channel again
#define KSC_ANSWERS 32u

int ksc_read(KscFile *file, const char *path)
{
    return kfile_lines_read(file, path);
}

int ksc_write_by(KscFile *file, const char *path, Who who)
{
    return kfile_lines_write_by(file, path, who);
}

void ksc_free(KscFile *file)
{
    kfile_lines_free(file);
}

int ksc_line_add(KscFile *file, const char *text)
{
    return kfile_lines_line_add(file, text);
}

// the word of `text` at `*at` into `word`, which has room for `room`. The call skips the spaces before it and moves
// `*at` past it. The return is 1, or 0 where there is no word or it does not fit
static int ksc_word_read(const char *text, embed_word *at, char *word, embed_word room)
{
    *at +=
        EMBED_CALL(cellul.span, CatenaFinitaCfg, .src = text + *at, .cap = PLATFORM_TEXT_TO_TERMINATOR, .other = " \t");
    const embed_word length = EMBED_CALL(cellul.span_not, CatenaFinitaCfg, .src = text + *at,
                                         .cap = PLATFORM_TEXT_TO_TERMINATOR, .other = " \t");
    if ((length == 0u) || (length >= room))
    {
        return 0;
    }
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = word, .src = text + *at, .bytes = length);
    word[length] = '\0';
    *at += length;
    return 1;
}

int ksc_row_read(const char *line, const char *channel, KscRow *row)
{
    embed_word at = 0u;
    if ((line == EMBED_NULL) || !ksc_word_read(line, &at, row->channel, EMBED_SIZEOF(row->channel)) ||
        (!EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = row->channel, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                     .other = channel, .ci = EMBED_FALSE)) ||
        !ksc_word_read(line, &at, row->answer, EMBED_SIZEOF(row->answer)) ||
        !ksc_word_read(line, &at, row->word, EMBED_SIZEOF(row->word)))
    {
        return 0;
    }
    const char *after = EMBED_NULL;
    row->value = EMBED_CALL(cellul.to_ulong_in, TransfiguroCfg, .src = row->word, .end = &after, .base = 16);
    at +=
        EMBED_CALL(cellul.span, CatenaFinitaCfg, .src = line + at, .cap = PLATFORM_TEXT_TO_TERMINATOR, .other = " \t");
    {
        VerbaLinea buffer_line = mmgr_line_over(row->question, EMBED_SIZEOF(row->question));
        mmgr_line_put(&buffer_line, line + at);
        (void)mmgr_line_finish(&buffer_line);
    }
    return 1;
}

// 1 where the question of `line` is one of `channel` that begins with the words `question_prefix`
static int ksc_row_question_starts(const char *line, const char *channel, const char *question_prefix)
{
    static KscRow s_row;
    const embed_word length =
        EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = question_prefix, .cap = PLATFORM_TEXT_TO_TERMINATOR);
    return ksc_row_read(line, channel, &s_row) &&
           (ksc_text_order(s_row.question, question_prefix, (embed_word)(length)) == 0) &&
           ((s_row.question[length] == '\0') || (s_row.question[length] == ' '));
}

// 1 where `line` is a count of `channel`, `count <channel> <answer> <number>`, with the answer in `answer`
static int ksc_count_read(const char *line, const char *channel, char *answer)
{
    embed_word at = 0u;
    char word[KSC_CHANNEL];
    char counted[KSC_CHANNEL];
    return ksc_word_read(line, &at, word, EMBED_SIZEOF(word)) &&
           (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = word, .cap = PLATFORM_TEXT_TO_TERMINATOR, .other = "count",
                       .ci = EMBED_FALSE)) &&
           ksc_word_read(line, &at, counted, EMBED_SIZEOF(counted)) &&
           (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = counted, .cap = PLATFORM_TEXT_TO_TERMINATOR, .other = channel,
                       .ci = EMBED_FALSE)) &&
           ksc_word_read(line, &at, answer, KSC_ANSWER);
}

int ksc_rows_replaced_by(KscFile *file, const char *channel, const char *question_prefix, const char *const *rows,
                         unsigned int count, Who who)
{
    return ksc_rows_replaced_traced_by(file, channel, question_prefix, rows, count, who, EMBED_NULL);
}

// 1 where the row `line` of the question is one that no row of `rows`, `count` of them, gives again
static int ksc_row_dropped(const char *line, const char *const *rows, unsigned int count)
{
    unsigned int same = 0u;
    while ((same < count) && (!EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = rows[same],
                                          .cap = PLATFORM_TEXT_TO_TERMINATOR, .other = line, .ci = EMBED_FALSE)))
    {
        same += 1u;
    }
    return same == count;
}

// The rows of the question in `file` that no row of `rows` gives again, into `removed` in the order of the file. The
// call counts them and their longest first, then takes the cell of the table, then fills it. 1, or 0 where a read did
// not go in or the pool gives no cell
static int ksc_rows_removed(KscFile *file, const char *channel, const char *question_prefix, const char *const *rows,
                            unsigned int count, KfileLineTable *removed)
{
    KfileLinesWalk walk = {0};
    unsigned int dropped = 0u;
    embed_word longest = 0u;
    int ok = 1;
    for (unsigned int at = 0u; ok && (at < file->lines); at += 1u)
    {
        const char *const line = kfile_lines_line(file, &walk, at);
        ok = line != EMBED_NULL;
        if (ok && ksc_row_question_starts(line, channel, question_prefix) && ksc_row_dropped(line, rows, count))
        {
            const embed_word length = EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = line, .cap = KFILE_LINE_BYTES);
            longest = (length > longest) ? length : longest;
            dropped += 1u;
        }
    }
    ok = ok && kfile_line_table_taken(removed, dropped, longest + 1u);
    for (unsigned int at = 0u; ok && (dropped != 0u) && (at < file->lines); at += 1u)
    {
        const char *const line = kfile_lines_line(file, &walk, at);
        ok = line != EMBED_NULL;
        if (ok && ksc_row_question_starts(line, channel, question_prefix) && ksc_row_dropped(line, rows, count))
        {
            ok = kfile_line_table_add(removed, line);
        }
    }
    kfile_lines_walk_end(&walk);
    return ok;
}

int ksc_rows_replaced_traced_by(KscFile *file, const char *channel, const char *question_prefix,
                                const char *const *rows, unsigned int count, Who who, KfileLineTable *removed)
{
    static KscRow s_row;
    // the rows let go that no row put gives again, in the order the file contains them, before any line moves
    if ((removed != EMBED_NULL) && !ksc_rows_removed(file, channel, question_prefix, rows, count, removed))
    {
        return 0;
    }
    // the rows go where the first row of the question was, and thus a row put again keeps its place. Where the file
    // has none of the question, they go after the last row of the channel that it keeps. Where it keeps none of the
    // channel, they go after its last line
    KfileLinesWalk walk = {0};
    int ok = 1;
    unsigned int place = file->lines;
    unsigned int first_match = file->lines;
    for (unsigned int at = 0u; ok && (at < file->lines); at += 1u)
    {
        const char *const line = kfile_lines_line(file, &walk, at);
        ok = line != EMBED_NULL;
        if (!ok || !ksc_row_read(line, channel, &s_row))
        {
            continue;
        }
        if (ksc_row_question_starts(line, channel, question_prefix))
        {
            first_match = (first_match == file->lines) ? at : first_match;
        }
        else
        {
            place = at + 1u;
        }
    }
    place = (first_match != file->lines) ? first_match : place;
    const unsigned int put = ok ? kfile_lines_put_by(file, place, rows, count, who) : 0u;
    if (!ok || ((put == 0u) && (count != 0u)))
    {
        kfile_lines_walk_end(&walk);
        return 0;
    }
    // Every row matched let go but those just put. A run of such rows goes in one put, from the line after `at` to
    // before `run_to`
    unsigned int at = file->lines;
    unsigned int run_to = 0u;
    int in_run = 0;
    while (ok && (at != 0u))
    {
        at -= 1u;
        const char *const line = kfile_lines_line(file, &walk, at);
        ok = line != EMBED_NULL;
        const int matched =
            ok && ((at < place) || (at >= (place + put))) && ksc_row_question_starts(line, channel, question_prefix);
        run_to = (matched && !in_run) ? (at + 1u) : run_to;
        ok = ok && (matched || !in_run || kfile_lines_replaced(file, at + 1u, run_to, EMBED_NULL, 0u));
        in_run = matched;
    }
    ok = ok && (!in_run || kfile_lines_replaced(file, 0u, run_to, EMBED_NULL, 0u));
    ok = ok && kfile_lines_who_tidied(file);
    // each answer of the channel and the rows that give it, then each count of the channel written again over them
    char answers[KSC_ANSWERS][KSC_ANSWER];
    unsigned int counted[KSC_ANSWERS];
    unsigned int distinct = 0u;
    for (at = 0u; ok && (at < file->lines); at += 1u)
    {
        const char *const line = kfile_lines_line(file, &walk, at);
        ok = line != EMBED_NULL;
        if (!ok || !ksc_row_read(line, channel, &s_row))
        {
            continue;
        }
        unsigned int seen = 0u;
        while ((seen < distinct) &&
               (!EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = answers[seen], .cap = PLATFORM_TEXT_TO_TERMINATOR,
                            .other = s_row.answer, .ci = EMBED_FALSE)))
        {
            seen += 1u;
        }
        if ((seen == distinct) && (distinct < KSC_ANSWERS))
        {
            {
                VerbaLinea buffer_line = mmgr_line_over(answers[distinct], EMBED_SIZEOF(answers[distinct]));
                mmgr_line_put(&buffer_line, s_row.answer);
                (void)mmgr_line_finish(&buffer_line);
            }
            counted[distinct] = 0u;
            distinct += 1u;
        }
        counted[seen] += (seen < distinct) ? 1u : 0u;
    }
    for (at = 0u; ok && (at < file->lines); at += 1u)
    {
        char answer[KSC_ANSWER];
        const char *const read = kfile_lines_line(file, &walk, at);
        ok = read != EMBED_NULL;
        if (!ok || !ksc_count_read(read, channel, answer))
        {
            continue;
        }
        unsigned int seen = 0u;
        while ((seen < distinct) &&
               (!EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = answers[seen], .cap = PLATFORM_TEXT_TO_TERMINATOR,
                            .other = answer, .ci = EMBED_FALSE)))
        {
            seen += 1u;
        }
        char line[KSC_CHANNEL + KSC_ANSWER + 32u];
        {
            VerbaLinea buffer_line = mmgr_line_over(line, EMBED_SIZEOF(line));
            mmgr_line_put(&buffer_line, "count ");
            mmgr_line_put_columns(&buffer_line, channel, 8u);
            mmgr_line_put(&buffer_line, " ");
            mmgr_line_put_columns(&buffer_line, answer, 8u);
            mmgr_line_put(&buffer_line, " ");
            mmgr_line_decimal(&buffer_line, (seen < distinct) ? counted[seen] : 0u, 1u);
            (void)mmgr_line_finish(&buffer_line);
        }
        // the call does not put again a count that holds already
        ok = EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = read, .cap = PLATFORM_TEXT_TO_TERMINATOR, .other = line,
                        .ci = EMBED_FALSE) ||
             kfile_lines_line_replaced(file, at, line);
    }
    kfile_lines_walk_end(&walk);
    return ok;
}

int ksc_field_read(const char *line, char *name, embed_word room, unsigned int *from, unsigned int *width)
{
    char type[8];
    unsigned long long first = 0ULL;
    unsigned long long bits = 0ULL;
    const char *at = line;
    if ((line == EMBED_NULL) || !line_word(&at, type, EMBED_SIZEOF(type)) ||
        (!EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = type, .cap = PLATFORM_TEXT_TO_TERMINATOR, .other = "field",
                     .ci = EMBED_FALSE)) ||
        !line_word(&at, name, room) || !line_number(&at, 0, &first) || !line_number(&at, 0, &bits) ||
        (first > 0xffffffffULL) || (bits > 0xffffffffULL))
    {
        return 0;
    }
    // each a bit's place or a count of bits, which an unsigned int represents
    *from = (unsigned int)first;
    *width = (unsigned int)bits;
    return 1;
}

int ksc_reach_read(const KscRow *row, KscReach *reach)
{
    const char *at = row->question;
    unsigned long long count = 0ULL;
    if (!EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = row->channel, .cap = KSC_CHANNEL, .other = "run",
                    .ci = EMBED_FALSE) ||
        !EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = row->answer, .cap = KSC_ANSWER, .other = "answers",
                    .ci = EMBED_FALSE) ||
        !line_characters(&at, "register past") || !line_number(&at, 0, &count) || (count >= KSC_REACH_COUNTS) ||
        (row->value == 0ULL) || (row->value > count))
    {
        return 0;
    }
    // a count is below KSC_REACH_COUNTS, and its past is at max the count. Thus each fits its type
    const unsigned int declared = (unsigned int)count;
    const unsigned char past = (unsigned char)row->value;
    reach->answered += (reach->past[declared] == 0u) ? 1u : 0u;
    reach->past[declared] =
        ((reach->past[declared] == 0u) || (past < reach->past[declared])) ? past : reach->past[declared];
    return 1;
}

int ksc_reach_covers(const KscReach *reach, unsigned int count, unsigned int named)
{
    return (count < KSC_REACH_COUNTS) && (reach->past[count] != 0u) &&
           (((unsigned long long)named + reach->past[count]) <= count);
}

unsigned int ksc_reach_count(const KscReach *reach, unsigned int named, unsigned int from)
{
    for (unsigned int count = from; count < KSC_REACH_COUNTS; count += 1u)
    {
        if (ksc_reach_covers(reach, count, named))
        {
            return count;
        }
    }
    return 0u;
}
