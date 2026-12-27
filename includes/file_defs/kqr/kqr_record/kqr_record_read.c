// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// kqr_record_read.c: the record read. It gives each line's type, reads a line as a query and reads the text form whole.
// It keeps each query once, reads the record from its file, and views the record in a run's table of queries
#include "../../../platform/platform.h"
#include "../../../text/parsers/line_read.h"
#include "cellularum_laboro/cellularum_laboro.h"
#include "kqr_internal.h"
#include "memoria_operor/memoria_operor.h"

// the order of the texts `left` and `right`, each read to its terminator or to `cap`: below 0 where `left`
// comes first, 0 where they are the same, above 0 where `right` does
static inline int read_text_order(const char *left, const char *right, embed_word cap)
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

// 1 where `line` is of the type `type`: its first word, and a space or its end after it
static int kqr_line_type(const char *line, const char *type)
{
    const embed_word length = EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = type, .cap = PLATFORM_TEXT_TO_TERMINATOR);
    return (read_text_order(line, type, (embed_word)(length)) == 0) &&
           ((line[length] == ' ') || (line[length] == '\0'));
}

// the `length` bytes at `text`, as many of them as fit, into `out`, which has room for `room`, and ended
static void kqr_text_cut(char *out, embed_word room, const char *text, embed_word length)
{
    const embed_word at = verba_textus.put_n(&(VerbaTextusCfg){
        .out = out, .cap = room, .at = 0u, .text = text, .text_len = (length < room) ? length : (room - 1u)});
    verba_finis.finish(&(VerbaFinisCfg){.out = out, .cap = room, .at = at});
}

// the `length` bytes at `text` written after the `at` bytes of `error`, which has room for `room`, as many of them as
// fit: the offset after them
static embed_word kqr_error_put(char *error, embed_word room, embed_word at, const char *text, embed_word length)
{
    const embed_word left = room - 1u - at;
    return verba_textus.put_n(&(VerbaTextusCfg){
        .out = error, .cap = room, .at = at, .text = text, .text_len = (length < left) ? length : left});
}

// the query or sample line `line`, past its type, read into its identity, its answer and where what follows starts.
// The return is 1, or 0 where it has no identity or no answer that the oracle gives
static int kqr_line_identity(const char *line, KqrIdentity *identity, unsigned int *answer, const char **rest)
{
    const char *at =
        EMBED_CALL(cellul.chr, CatenaFinitaCfg, .src = line, .cap = PLATFORM_TEXT_TO_TERMINATOR, .byte = ' ');
    if (at == EMBED_NULL)
    {
        return 0;
    }
    at += 1;
    const char *end = at;
    for (unsigned int word = 0u; (word < 7u) && (end != EMBED_NULL); word += 1u)
    {
        end = EMBED_CALL(cellul.chr, CatenaFinitaCfg, .src = end, .cap = PLATFORM_TEXT_TO_TERMINATOR, .byte = ' ');
        end += ((end != EMBED_NULL) && (word < 6u)) ? 1 : 0;
    }
    char text[256];
    // the identity is before its end, which an int counts
    if ((end == EMBED_NULL) || ((embed_word)(end - at) >= EMBED_SIZEOF(text)))
    {
        return 0;
    }
    kqr_text_cut(text, EMBED_SIZEOF(text), at, (embed_word)(end - at));
    if (!kqr_identity_read(text, identity))
    {
        return 0;
    }
    const char *const name_start = end + 1;
    const embed_word length = EMBED_CALL(cellul.span_not, CatenaFinitaCfg, .src = name_start,
                                         .cap = PLATFORM_TEXT_TO_TERMINATOR, .other = " ");
    char name[16];
    if (length >= EMBED_SIZEOF(name))
    {
        return 0;
    }
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = name, .src = name_start, .bytes = length);
    name[length] = '\0';
    *answer = kqr_answer_of(name);
    *rest = name_start + length + ((name_start[length] == ' ') ? 1u : 0u);
    return *answer < KQR_ANSWER_COUNT;
}

// The text form of the .kqr, `size` bytes at `bytes`, read into `record` as records. The first line is its member.
// Every query goes in once, with an answer in place of one that timed out, and every pair after every other record.
// The return is 1, or 0 with the reason in `error` where a line is none that the oracle gives
static int kqr_text_read(KqrRecord *record, const unsigned char *bytes, unsigned long long size, const char *path,
                         char *error, embed_word room)
{
    static char s_line[KQR_LINE];
    static unsigned long long s_words[KQR_QUERY_WORDS + KQR_WORDS + 1u];
    static KqrQuery s_query;
    static KqrSample s_sample;
    // the pairs, stored apart and put after every other record
    KrepFile pairs;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &pairs, .bytes = EMBED_SIZEOF(pairs), .val = 0);
    unsigned long long at = 0ULL;
    unsigned int number = 0u;
    const char *stopped = EMBED_NULL;
    while ((stopped == EMBED_NULL) && line_read(bytes, size, &at, s_line, EMBED_SIZEOF(s_line)))
    {
        number += 1u;
        s_line[EMBED_CALL(cellul.span_not, CatenaFinitaCfg, .src = s_line, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                          .other = "\r\n")] = '\0';
        if (s_line[EMBED_CALL(cellul.span, CatenaFinitaCfg, .src = s_line, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                              .other = " ")] == '\0')
        {
            continue;
        }
        const char *rest = EMBED_NULL;
        unsigned long long words[5] = {0ULL, 0ULL, 0ULL, 0ULL, 0ULL};
        if ((number == 1u) && kqr_line_type(s_line, "kqr"))
        {
            const char *const named = s_line + 3 +
                                      EMBED_CALL(cellul.span, CatenaFinitaCfg, .src = s_line + 3,
                                                 .cap = PLATFORM_TEXT_TO_TERMINATOR, .other = " ");
            const unsigned long long member_text = kqr_text_number(record, named);
            (void)krep_record_set(&record->file, 0u, &member_text, 1u);
        }
        else if (s_line[0] == '#')
        {
            words[0] = kqr_text_number(record, s_line);
            krep_record_add(&record->file, KQR_COMMENT_RECORD, words, 1u);
        }
        else if (kqr_line_type(s_line, "cycle"))
        {
            const char *const after = s_line + 6;
            const embed_word length = EMBED_CALL(cellul.span_not, CatenaFinitaCfg, .src = after,
                                                 .cap = PLATFORM_TEXT_TO_TERMINATOR, .other = " ");
            stopped = kqr_number_read(after, length, 10, &words[0]) ? EMBED_NULL : "a cycle with no number";
            words[1] = kqr_text_number(record, after + length + ((after[length] == ' ') ? 1u : 0u));
            krep_record_add(&record->file, KQR_CYCLE_RECORD, words, 2u);
        }
        else if (kqr_line_type(s_line, "seed") || kqr_line_type(s_line, "round"))
        {
            const int seed = kqr_line_type(s_line, "seed");
            const char *const after = s_line + (seed ? 5 : 6);
            stopped =
                kqr_number_read(
                    after, EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = after, .cap = PLATFORM_TEXT_TO_TERMINATOR),
                    10, &words[0])
                    ? EMBED_NULL
                    : "a seed or a round of no number";
            krep_record_add(&record->file, seed ? KQR_SEED_RECORD : KQR_ROUND_RECORD, words, 1u);
        }
        else if (kqr_line_type(s_line, "pair"))
        {
            const char *field = s_line + 4 +
                                EMBED_CALL(cellul.span, CatenaFinitaCfg, .src = s_line + 4,
                                           .cap = PLATFORM_TEXT_TO_TERMINATOR, .other = " ");
            const embed_word first = EMBED_CALL(cellul.span_not, CatenaFinitaCfg, .src = field,
                                                .cap = PLATFORM_TEXT_TO_TERMINATOR, .other = " ");
            char text[KQR_VERDICT];
            kqr_text_cut(text, EMBED_SIZEOF(text), field, first);
            words[0] = kqr_text_number(record, text);
            field += first + EMBED_CALL(cellul.span, CatenaFinitaCfg, .src = field + first,
                                        .cap = PLATFORM_TEXT_TO_TERMINATOR, .other = " ");
            const embed_word second = EMBED_CALL(cellul.span_not, CatenaFinitaCfg, .src = field,
                                                 .cap = PLATFORM_TEXT_TO_TERMINATOR, .other = " ");
            kqr_text_cut(text, EMBED_SIZEOF(text), field, second);
            words[1] = kqr_text_number(record, text);
            field += second + EMBED_CALL(cellul.span, CatenaFinitaCfg, .src = field + second,
                                         .cap = PLATFORM_TEXT_TO_TERMINATOR, .other = " ");
            // the hash of the pair's reads, sixteen hex digits ahead of the verdict, where the record contains one
            const embed_word gap = EMBED_CALL(cellul.span_not, CatenaFinitaCfg, .src = field,
                                              .cap = PLATFORM_TEXT_TO_TERMINATOR, .other = " ");
            words[2] = ((gap == 16u) && (field[gap] == ' ') &&
                        (EMBED_CALL(cellul.span, CatenaFinitaCfg, .src = field, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                                    .other = "0123456789abcdef") >= 16u))
                           ? 1ULL
                           : 0ULL;
            words[3] = words[2]
                           ? EMBED_CALL(cellul.to_ulong_in, TransfiguroCfg, .src = field, .end = EMBED_NULL, .base = 16)
                           : 0ULL;
            field += words[2] ? 17 : 0;
            words[4] = kqr_text_number(record, field);
            stopped = (field[0] != '\0') ? EMBED_NULL : "a pair with no verdict";
            krep_record_add(&pairs, KQR_PAIR_RECORD, words, 5u);
        }
        else if (kqr_line_type(s_line, "sample"))
        {
            EMBED_CALL(memor.set, MemoriaCfg, .dst = &s_sample, .bytes = EMBED_SIZEOF(s_sample), .val = 0);
            stopped = kqr_line_identity(s_line, &s_sample.identity, &s_sample.answer, &rest)
                          ? EMBED_NULL
                          : "a sample with no identity or no answer";
            if ((stopped == EMBED_NULL) && (s_sample.answer == KQR_ANSWERS))
            {
                const char *after = EMBED_NULL;
                s_sample.nanoseconds =
                    EMBED_CALL(cellul.to_ulong_in, TransfiguroCfg, .src = rest, .end = &after, .base = 10);
                const char *least_after = EMBED_NULL;
                const unsigned long long least =
                    EMBED_CALL(cellul.to_ulong_in, TransfiguroCfg, .src = after, .end = &least_after, .base = 10);
                const char *max_after = EMBED_NULL;
                const unsigned long long max =
                    EMBED_CALL(cellul.to_ulong_in, TransfiguroCfg, .src = least_after, .end = &max_after, .base = 10);
                s_sample.launched = ((least_after != after) && (max_after != least_after)) ? 1 : 0;
                s_sample.least = s_sample.launched ? least : 0ULL;
                s_sample.max = s_sample.launched ? max : 0ULL;
            }
            else if (stopped == EMBED_NULL)
            {
                kqr_text_cut(s_sample.refusal, EMBED_SIZEOF(s_sample.refusal), rest,
                             EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = rest, .cap = PLATFORM_TEXT_TO_TERMINATOR));
            }
            if (stopped == EMBED_NULL)
            {
                krep_record_add(&record->file, KQR_SAMPLE_RECORD, s_words,
                                kqr_sample_words(record, &s_sample, s_words));
            }
        }
        else if (kqr_line_type(s_line, "query"))
        {
            s_query.words = 0u;
            s_query.cases_address = 0ULL;
            s_query.refusal[0] = '\0';
            stopped = kqr_line_identity(s_line, &s_query.identity, &s_query.answer, &rest)
                          ? EMBED_NULL
                          : "a query with no identity or no answer";
            if ((stopped == EMBED_NULL) && (s_query.answer == KQR_ANSWERS))
            {
                const char *after = EMBED_NULL;
                while ((*rest != '\0') && (s_query.words < KQR_WORDS))
                {
                    s_query.word[s_query.words] =
                        EMBED_CALL(cellul.to_ulong_in, TransfiguroCfg, .src = rest, .end = &after, .base = 16);
                    if (after == rest)
                    {
                        break;
                    }
                    s_query.words += 1u;
                    rest = after + ((*after == ' ') ? 1 : 0);
                }
                // a word after the word of every case is the address of the cases
                if (s_query.words > s_query.identity.cases)
                {
                    s_query.cases_address = s_query.word[s_query.identity.cases];
                    s_query.words = s_query.identity.cases;
                }
            }
            else if (stopped == EMBED_NULL)
            {
                kqr_text_cut(s_query.refusal, EMBED_SIZEOF(s_query.refusal), rest,
                             EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = rest, .cap = PLATFORM_TEXT_TO_TERMINATOR));
            }
            if (stopped == EMBED_NULL)
            {
                krep_record_add(&record->file, KQR_QUERY_RECORD, s_words, kqr_query_words(record, &s_query, s_words));
            }
        }
        else
        {
            stopped = "is no line of a query record";
        }
    }
    // each pair is five words
    unsigned long long pair_words[5];
    KrepRecord pair;
    KrepWalk walk;
    krep_walk_begun(&pairs, 0u, &walk);
    for (unsigned int each = 0u; (each < pairs.records) && krep_walk_read(&pairs, &walk, &pair, pair_words, 5u);
         each += 1u)
    {
        krep_record_add(&record->file, KQR_PAIR_RECORD, pair_words, (pair.count < 5u) ? pair.count : 5u);
    }
    krep_free(&pairs);
    if (stopped != EMBED_NULL)
    {
        char digits[24];
        const embed_word digits_at =
            verba_numerus.u64(&(VerbaNumerusCfg){.out = digits, .cap = EMBED_SIZEOF(digits), .at = 0u, .val = number});
        embed_word error_at =
            kqr_error_put(error, room, 0u, path,
                          EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = path, .cap = PLATFORM_TEXT_TO_TERMINATOR));
        error_at = kqr_error_put(error, room, error_at, ":", 1u);
        error_at = kqr_error_put(error, room, error_at, digits, digits_at);
        error_at = kqr_error_put(error, room, error_at, ": ", 2u);
        if (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = stopped, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                       .other = "is no line of a query record", .ci = EMBED_FALSE))
        {
            error_at = kqr_error_put(error, room, error_at, s_line,
                                     EMBED_CALL(cellul.span_not, CatenaFinitaCfg, .src = s_line,
                                                .cap = PLATFORM_TEXT_TO_TERMINATOR, .other = " "));
            error_at = kqr_error_put(error, room, error_at, " ", 1u);
        }
        error_at =
            kqr_error_put(error, room, error_at, stopped,
                          EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = stopped, .cap = PLATFORM_TEXT_TO_TERMINATOR));
        verba_finis.finish(&(VerbaFinisCfg){.out = error, .cap = room, .at = error_at});
        return 0;
    }
    return 1;
}

// every query of an identity stored before it let go, except where the one before timed out. There it takes the
// place of that one. Thus the query of each identity goes in once, as the read of the text form holds it
static void kqr_queries_once(KqrRecord *record)
{
    static KqrQuery s_query;
    static KqrQuery s_before;
    static unsigned long long s_words[KQR_RECORD_WORDS];
    static unsigned long long s_read[KQR_RECORD_WORDS];
    kqr_queries_forgotten(record);
    KrepRecord entry;
    unsigned int at = 0u;
    while ((at < record->file.records) && krep_record_read(&record->file, at, &entry, s_read, KQR_RECORD_WORDS))
    {
        if ((entry.code != KQR_QUERY_RECORD) || !kqr_query_of(record, &entry, &s_query))
        {
            at += 1u;
            continue;
        }
        const unsigned int before = kqr_query_at(record, &s_query.identity);
        if (before == KQR_QUERY_NONE)
        {
            (void)kqr_query_noted(record, &s_query.identity, entry.id);
            at += 1u;
            continue;
        }
        if (krep_record_of(&record->file, before, &entry, s_read, KQR_RECORD_WORDS) &&
            kqr_query_of(record, &entry, &s_before) && (s_before.answer == KQR_TIMED_OUT))
        {
            krep_record_set(&record->file, krep_record_at(&record->file, before), s_words,
                            kqr_query_words(record, &s_query, s_words));
        }
        krep_record_drop(&record->file, at);
    }
}

// the code of the first record of `record`, or KREP_RECORD_NONE where it holds none
static unsigned int kqr_first_code(const KqrRecord *record)
{
    KrepRecord entry;
    return krep_record_read(&record->file, 0u, &entry, EMBED_NULL, 0u) ? entry.code : KREP_RECORD_NONE;
}

int kqr_read(KqrRecord *record, const char *path, const char *member, char *error, embed_word room)
{
    if (!kqr_opened(record, member))
    {
        static const char s_no_room[] = ": no room for the table of queries";
        const embed_word error_at =
            kqr_error_put(error, room, 0u, path,
                          EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = path, .cap = PLATFORM_TEXT_TO_TERMINATOR));
        verba_finis.finish(
            &(VerbaFinisCfg){.out = error,
                             .cap = room,
                             .at = kqr_error_put(error, room, error_at, s_no_room, EMBED_SIZEOF(s_no_room) - 1u)});
        return 0;
    }
    const int read = krep_read(&record->file, path, KQR_TYPE, error, room);
    int ok = (read != 0);
    if (read == 2)
    {
        // the text form: its bytes read again, as the run stores them, and taken as records
        const unsigned char *bytes = EMBED_NULL;
        unsigned long long size = 0ULL;
        krep_open(&record->file, KQR_TYPE);
        const unsigned long long named = krep_text_number(
            &record->file, member,
            EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = member, .cap = PLATFORM_TEXT_TO_TERMINATOR));
        krep_record_add(&record->file, KQR_MEMBER_RECORD, &named, 1u);
        ok = qry_member_file_blob(path, &bytes, &size) && kqr_text_read(record, bytes, size, path, error, room);
        if (ok)
        {
            kqr_queries_once(record);
        }
    }
    else if (ok && (kqr_first_code(record) != KQR_MEMBER_RECORD))
    {
        const unsigned long long named = krep_text_number(
            &record->file, member,
            EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = member, .cap = PLATFORM_TEXT_TO_TERMINATOR));
        ok = krep_record_put(&record->file, 0u, KQR_MEMBER_RECORD, &named, 1u);
    }
    if (!ok)
    {
        kqr_opened(record, member);
        return 0;
    }
    kqr_indexed(record);
    return 1;
}

int kqr_viewed_at(KqrRecord *record, const char *path, const char *name, const char *member, char *error,
                  embed_word room)
{
    if (!kqr_opened(record, member))
    {
        static const char s_no_room[] = ": no room for the table of queries";
        const embed_word error_at =
            kqr_error_put(error, room, 0u, path,
                          EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = path, .cap = PLATFORM_TEXT_TO_TERMINATOR));
        verba_finis.finish(
            &(VerbaFinisCfg){.out = error,
                             .cap = room,
                             .at = kqr_error_put(error, room, error_at, s_no_room, EMBED_SIZEOF(s_no_room) - 1u)});
        return 0;
    }
    int ok = krep_viewed_at(path, KQR_TABLE, name, &record->file, error, room);
    if (ok && (EMBED_CALL(memor.cmp, MemoriaCfg, .src = record->file.type, .other = KQR_TYPE, .bytes = 4u) != 0))
    {
        static const char s_no_kqr[] = ": the record in " KQR_TABLE " is no .kqr";
        const embed_word error_at =
            kqr_error_put(error, room, 0u, path,
                          EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = path, .cap = PLATFORM_TEXT_TO_TERMINATOR));
        verba_finis.finish(
            &(VerbaFinisCfg){.out = error,
                             .cap = room,
                             .at = kqr_error_put(error, room, error_at, s_no_kqr, EMBED_SIZEOF(s_no_kqr) - 1u)});
        ok = 0;
    }
    if (ok && (kqr_first_code(record) != KQR_MEMBER_RECORD))
    {
        const unsigned long long named = krep_text_number(
            &record->file, member,
            EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = member, .cap = PLATFORM_TEXT_TO_TERMINATOR));
        ok = krep_record_put(&record->file, 0u, KQR_MEMBER_RECORD, &named, 1u);
    }
    if (!ok)
    {
        kqr_opened(record, member);
        return 0;
    }
    kqr_indexed(record);
    return 1;
}
