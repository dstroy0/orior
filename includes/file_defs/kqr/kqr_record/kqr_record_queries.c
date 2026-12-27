// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// kqr_record_queries.c: a query and a sample as the record stores them. It holds an answer's name, and the read, the
// write, the hash and the store of a query's identity. It finds the record of an identity, and gives the words of a
// query and a sample. It also puts a record with its who, writes the marks, opens the record and indexes the queries
#include "../../../platform/platform.h"
#include "../../../text/parsers/who.h"
#include "cellularum_laboro/cellularum_laboro.h"
#include "kqr_internal.h"
#include "memoria_operor/memoria_operor.h"

// what came back of a query, each as the text form writes it, by its code
static const char *const s_answers[KQR_ANSWER_COUNT] = {"answers", "illegal", "nothing", "timed_out", "censored"};

const char *kqr_answer_name(unsigned int answer)
{
    return (answer < KQR_ANSWER_COUNT) ? s_answers[answer] : "-";
}

unsigned int kqr_answer_of(const char *name)
{
    unsigned int answer = 0u;
    while ((answer < KQR_ANSWER_COUNT) &&
           (!EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = s_answers[answer], .cap = PLATFORM_TEXT_TO_TERMINATOR,
                        .other = name, .ci = EMBED_FALSE)))
    {
        answer += 1u;
    }
    return answer;
}

// the number `text` writes in `base`, all of it, into `value`: 1, or 0 where it is not that number written plain
int kqr_number_read(const char *text, embed_word length, int base, unsigned long long *value)
{
    char plain[32];
    if ((length == 0u) || (length >= EMBED_SIZEOF(plain)))
    {
        return 0;
    }
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = plain, .src = text, .bytes = length);
    plain[length] = '\0';
    const char *after = EMBED_NULL;
    *value = EMBED_CALL(cellul.to_ulong_in, TransfiguroCfg, .src = plain, .end = &after, .base = base);
    return (*after == '\0') && (plain[0] != '-') && (plain[0] != '+');
}

int kqr_identity_read(const char *text, KqrIdentity *identity)
{
    unsigned long long value[7];
    const char *at = text;
    for (unsigned int word = 0u; word < 7u; word += 1u)
    {
        const embed_word length =
            EMBED_CALL(cellul.span_not, CatenaFinitaCfg, .src = at, .cap = PLATFORM_TEXT_TO_TERMINATOR, .other = " ");
        const int hexed = (word == 0u) || (word == 6u);
        if (!kqr_number_read(at, length, hexed ? 16 : 10, &value[word]) || (!hexed && (value[word] > 0xffffffffULL)))
        {
            return 0;
        }
        at += length;
        if ((word < 6u) && (*at != ' '))
        {
            return 0;
        }
        at += (word < 6u) ? 1 : 0;
    }
    if (*at != '\0')
    {
        return 0;
    }
    // the five counts are each at max what an unsigned int represents, as read above
    identity->code = value[0];
    identity->registers = (unsigned int)value[1];
    identity->threads = (unsigned int)value[2];
    identity->blocks = (unsigned int)value[3];
    identity->launches = (unsigned int)value[4];
    identity->cases = (unsigned int)value[5];
    identity->cases_hash = value[6];
    return 1;
}

void kqr_identity_text(const KqrIdentity *identity, char *text, embed_word room)
{
    embed_word written =
        verba_numerus.hex(&(VerbaNumerusCfg){.out = text, .cap = room, .at = 0u, .val = identity->code, .min = 16u});
    const unsigned int counts[5] = {identity->registers, identity->threads, identity->blocks, identity->launches,
                                    identity->cases};
    for (unsigned int at = 0u; at < 5u; at += 1u)
    {
        written = verba_littera.ch(&(VerbaLitteraCfg){.out = text, .cap = room, .at = written, .ch = ' '});
        written = verba_numerus.u64(&(VerbaNumerusCfg){.out = text, .cap = room, .at = written, .val = counts[at]});
    }
    written = verba_littera.ch(&(VerbaLitteraCfg){.out = text, .cap = room, .at = written, .ch = ' '});
    written = verba_numerus.hex(
        &(VerbaNumerusCfg){.out = text, .cap = room, .at = written, .val = identity->cases_hash, .min = 16u});
    verba_finis.finish(&(VerbaFinisCfg){.out = text, .cap = room, .at = written});
}

// `identity` and `answer` as the first KQR_QUERY_WORDS words of a query's or a sample's record
static void kqr_identity_words(const KqrIdentity *identity, unsigned int answer, unsigned long long *words)
{
    words[0] = identity->code;
    words[1] = identity->registers;
    words[2] = identity->threads;
    words[3] = identity->blocks;
    words[4] = identity->launches;
    words[5] = identity->cases;
    words[6] = identity->cases_hash;
    words[7] = answer;
}

// the identity and the answer of the first KQR_QUERY_WORDS words of a query's or a sample's record
static unsigned int kqr_identity_of_words(const unsigned long long *words, KqrIdentity *identity)
{
    // the code wrote each count and the answer from an unsigned int, which holds them again
    identity->code = words[0];
    identity->registers = (unsigned int)words[1];
    identity->threads = (unsigned int)words[2];
    identity->blocks = (unsigned int)words[3];
    identity->launches = (unsigned int)words[4];
    identity->cases = (unsigned int)words[5];
    identity->cases_hash = words[6];
    return (unsigned int)words[7];
}

// a 64-bit FNV-1a hash of the identity's seven numbers
static unsigned long long kqr_identity_hash(const KqrIdentity *identity)
{
    unsigned long long words[KQR_QUERY_WORDS];
    kqr_identity_words(identity, 0u, words);
    unsigned long long hash = 0xcbf29ce484222325ULL;
    for (unsigned int word = 0u; word < (KQR_QUERY_WORDS - 1u); word += 1u)
    {
        for (unsigned int byte = 0u; byte < 8u; byte += 1u)
        {
            hash = (hash ^ ((words[word] >> (8u * byte)) & 0xffULL)) * 0x100000001b3ULL;
        }
    }
    return hash;
}

// 1 where the query or sample record of the id `id` is of `identity`, its seven numbers compared as numbers. The call
// reads the first words of the record alone
static int kqr_identity_matches(const KqrRecord *record, unsigned int id, const KqrIdentity *identity)
{
    unsigned long long words[KQR_QUERY_WORDS];
    unsigned long long held[KQR_QUERY_WORDS];
    KrepRecord entry;
    kqr_identity_words(identity, 0u, words);
    return krep_record_of(&record->file, id, &entry, held, KQR_QUERY_WORDS) && (entry.count >= KQR_QUERY_WORDS) &&
           (EMBED_CALL(memor.cmp, MemoriaCfg, .src = held, .other = words,
                       .bytes = (KQR_QUERY_WORDS - 1u) * EMBED_SIZEOF(unsigned long long)) == 0);
}

// the order of two places, by the hash of the identity: below 0, 0 or above 0
static int kqr_place_order(const void *left, const void *right)
{
    const KqrQueryPlace *const one = (const KqrQueryPlace *)left;
    const KqrQueryPlace *const other = (const KqrQueryPlace *)right;
    return (one->hash < other->hash) ? -1 : ((one->hash > other->hash) ? 1 : 0);
}

// The id of the record of the query of `identity`. The call reads the run first, then the order from the first place
// of the hash, which a binary search finds. KQR_QUERY_NONE where the record holds none
unsigned int kqr_query_at(const KqrRecord *record, const KqrIdentity *identity)
{
    const unsigned long long hash = kqr_identity_hash(identity);
    for (unsigned int each = 0u; each < record->run_count; each += 1u)
    {
        if ((record->run[each].hash == hash) && kqr_identity_matches(record, record->run[each].id, identity))
        {
            return record->run[each].id;
        }
    }
    unsigned int low = 0u;
    unsigned int high = record->ordered;
    while (low < high)
    {
        const unsigned int middle = low + ((high - low) / 2u);
        if (record->order[middle].hash < hash)
        {
            low = middle + 1u;
        }
        else
        {
            high = middle;
        }
    }
    for (unsigned int each = low; (each < record->ordered) && (record->order[each].hash == hash); each += 1u)
    {
        if (kqr_identity_matches(record, record->order[each].id, identity))
        {
            return record->order[each].id;
        }
    }
    return KQR_QUERY_NONE;
}

// the query of `identity` in the record of the id `id` noted into the run. Where the run is full, the call sorts it
// once and merges it into the order from its end first. 1, or 0 where the record holds KQR_QUERIES_MAX queries
int kqr_query_noted(KqrRecord *record, const KqrIdentity *identity, unsigned int id)
{
    if ((record->ordered + record->run_count) >= KQR_QUERIES_MAX)
    {
        return 0;
    }
    if (record->run_count == KQR_QUERY_RUN)
    {
        (void)EMBED_CALL(memor.sort, MemoriaCfg, .dst = record->run, .bytes = EMBED_SIZEOF(KqrQueryPlace),
                         .scratch = record->run_room, .count = record->run_count, .order = kqr_place_order);
        unsigned int from_order = record->ordered;
        unsigned int from_run = record->run_count;
        unsigned int to = record->ordered + record->run_count;
        while (from_run != 0u)
        {
            const int order_first =
                (from_order != 0u) && (record->order[from_order - 1u].hash > record->run[from_run - 1u].hash);
            to -= 1u;
            if (order_first)
            {
                from_order -= 1u;
                record->order[to] = record->order[from_order];
            }
            else
            {
                from_run -= 1u;
                record->order[to] = record->run[from_run];
            }
        }
        record->ordered += record->run_count;
        record->run_count = 0u;
    }
    record->run[record->run_count] = (KqrQueryPlace){kqr_identity_hash(identity), id};
    record->run_count += 1u;
    return 1;
}

// every query's place forgotten
void kqr_queries_forgotten(KqrRecord *record)
{
    record->ordered = 0u;
    record->run_count = 0u;
}

// the text of the number `number` copied into `text`, which has room for `room`, cut to it; empty where the file gives
// none
void kqr_text_copied(const KqrRecord *record, unsigned long long number, char *text, embed_word room)
{
    const unsigned long long length = krep_text_copied(&record->file, number, 0ULL, text, room - 1u);
    // the code cuts a text to its room, which an embed_word counts
    const embed_word written = (length == KREP_TEXT_NONE) ? 0u : (embed_word)((length < room) ? length : (room - 1u));
    text[written] = '\0';
}

// the number of `text`, stored once, or 0 where it is empty or there was no memory for it
unsigned long long kqr_text_number(KqrRecord *record, const char *text)
{
    return (text[0] == '\0') ? 0ULL
                             : krep_text_number(&record->file, text,
                                                EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = text,
                                                           .cap = PLATFORM_TEXT_TO_TERMINATOR));
}

// The query record `entry` read into `query`: 1, or 0 where it is not a query's
int kqr_query_of(const KqrRecord *record, const KrepRecord *entry, KqrQuery *query)
{
    if ((entry->code != KQR_QUERY_RECORD) || (entry->count < KQR_QUERY_WORDS))
    {
        return 0;
    }
    query->answer = kqr_identity_of_words(entry->word, &query->identity);
    query->words = 0u;
    query->cases_address = 0ULL;
    query->refusal[0] = '\0';
    if (query->answer == KQR_ANSWERS)
    {
        // the word of every case, then the address of the cases where the record holds one more word
        const unsigned int cases_end = KQR_QUERY_WORDS + query->identity.cases;
        for (unsigned int place = KQR_QUERY_WORDS; (place < entry->count) && (query->words < KQR_WORDS); place += 1u)
        {
            if (place == cases_end)
            {
                query->cases_address = entry->word[place];
                break;
            }
            query->word[query->words] = entry->word[place];
            query->words += 1u;
        }
    }
    else if (entry->count > KQR_QUERY_WORDS)
    {
        kqr_text_copied(record, entry->word[KQR_QUERY_WORDS], query->refusal, EMBED_SIZEOF(query->refusal));
    }
    return 1;
}

// the record of `query` into `words`, which has room for KQR_QUERY_WORDS + KQR_WORDS + 1, the refusal's text taken: its
// count
unsigned int kqr_query_words(KqrRecord *record, const KqrQuery *query, unsigned long long *words)
{
    kqr_identity_words(&query->identity, query->answer, words);
    unsigned int count = KQR_QUERY_WORDS;
    if (query->answer == KQR_ANSWERS)
    {
        for (unsigned int place = 0u; (place < query->words) && (place < KQR_WORDS); place += 1u)
        {
            words[count] = query->word[place];
            count += 1u;
        }
        if (query->cases_address != 0ULL)
        {
            words[count] = query->cases_address;
            count += 1u;
        }
    }
    else if (query->refusal[0] != '\0')
    {
        words[count] = kqr_text_number(record, query->refusal);
        count += 1u;
    }
    return count;
}

// The sample record `entry` read into `sample`: 1, or 0 where it is not a sample's
int kqr_sample_of(const KqrRecord *record, const KrepRecord *entry, KqrSample *sample)
{
    if ((entry->code != KQR_SAMPLE_RECORD) || (entry->count < KQR_QUERY_WORDS))
    {
        return 0;
    }
    EMBED_CALL(memor.set, MemoriaCfg, .dst = sample, .bytes = EMBED_SIZEOF(*sample), .val = 0);
    sample->answer = kqr_identity_of_words(entry->word, &sample->identity);
    if (sample->answer == KQR_ANSWERS)
    {
        sample->nanoseconds = (entry->count > KQR_QUERY_WORDS) ? entry->word[KQR_QUERY_WORDS] : 0ULL;
        sample->launched = (entry->count >= (KQR_QUERY_WORDS + 3u)) ? 1 : 0;
        sample->least = sample->launched ? entry->word[KQR_QUERY_WORDS + 1u] : 0ULL;
        sample->max = sample->launched ? entry->word[KQR_QUERY_WORDS + 2u] : 0ULL;
    }
    else if (entry->count > KQR_QUERY_WORDS)
    {
        kqr_text_copied(record, entry->word[KQR_QUERY_WORDS], sample->refusal, EMBED_SIZEOF(sample->refusal));
    }
    return 1;
}

// the record of `sample` into `words`, which has room for KQR_QUERY_WORDS + 3, the refusal's text taken: its count
unsigned int kqr_sample_words(KqrRecord *record, const KqrSample *sample, unsigned long long *words)
{
    kqr_identity_words(&sample->identity, sample->answer, words);
    unsigned int count = KQR_QUERY_WORDS;
    if (sample->answer == KQR_ANSWERS)
    {
        words[count] = sample->nanoseconds;
        count += 1u;
        if (sample->launched)
        {
            words[count] = sample->least;
            words[count + 1u] = sample->max;
            count += 2u;
        }
    }
    else if (sample->refusal[0] != '\0')
    {
        words[count] = kqr_text_number(record, sample->refusal);
        count += 1u;
    }
    return count;
}

// a who record of `who` put at `at`, or one of no words, no who, where `has_who` is 0
int kqr_who_put(KqrRecord *record, unsigned int at, int has_who, Who who)
{
    unsigned long long words[2];
    who_words(who, words);
    return krep_record_put(&record->file, at, KREP_RECORD_WHO, words, has_who ? 2u : 0u);
}

// the code of the record at `at`, or KREP_RECORD_NONE past the last
static unsigned int kqr_code_at(const KqrRecord *record, unsigned int at)
{
    KrepRecord entry;
    return krep_record_read(&record->file, at, &entry, EMBED_NULL, 0u) ? entry.code : KREP_RECORD_NONE;
}

// a record of `code` and `count` words from `words`, put by `who` before the pairs. It comes after a who record of
// `who`, where the who in force there is another. The pairs then go after the who that was in force over them.
// The result is the place of the record, or the count of records where the put failed
unsigned int kqr_put(KqrRecord *record, unsigned int code, const unsigned long long *words, unsigned int count, Who who)
{
    Who before;
    const int before_has_who = krep_who_at(&record->file, record->first_pair, &before);
    if (!before_has_who || !krep_who_same(before, who))
    {
        const int pairs = (record->first_pair < record->file.records);
        const int pairs_own = pairs && (kqr_code_at(record, record->first_pair) == KREP_RECORD_WHO);
        if (pairs && !pairs_own && !kqr_who_put(record, record->first_pair, before_has_who, before))
        {
            return record->file.records;
        }
        if (!kqr_who_put(record, record->first_pair, 1, who))
        {
            return record->file.records;
        }
        record->first_pair += 1u;
    }
    if (!krep_record_put(&record->file, record->first_pair, code, words, count))
    {
        return record->file.records;
    }
    record->first_pair += 1u;
    return record->first_pair - 1u;
}

// the marks pending written by `who` before the pairs, a cycle numbered after every cycle the record contains
void kqr_marks_written(KqrRecord *record, Who who)
{
    for (unsigned int at = 0u; at < record->pendings; at += 1u)
    {
        unsigned long long words[2] = {record->pending_word[at][0], record->pending_word[at][1]};
        unsigned int count = 1u;
        if (record->pending_code[at] == KQR_CYCLE_RECORD)
        {
            words[0] = record->cycles + 1u;
            words[1] = record->pending_word[at][0];
            count = 2u;
            record->cycles += 1u;
        }
        kqr_put(record, record->pending_code[at], words, count, who);
    }
    record->pendings = 0u;
}

// `record` open and empty, the member `member`: 1, or 0 where there is no room for the table of queries
int kqr_opened(KqrRecord *record, const char *member)
{
    kqr_free(record);
    krep_open(&record->file, KQR_TYPE);
    // A record keeps its table of queries across the calls that add and find them, until kqr_free. A static record of a
    // merge holds it for the whole run. Thus the table goes on the persistent tier
    record->order = (KqrQueryPlace *)platform_cell_taken((embed_word)KQR_QUERIES_MAX * EMBED_SIZEOF(KqrQueryPlace),
                                                         platform_place_g_program_owner, PLATFORM_TIER_PERSISTENT);
    kqr_queries_forgotten(record);
    record->open = (record->order != EMBED_NULL);
    const unsigned long long named =
        krep_text_number(&record->file, member,
                         EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = member, .cap = PLATFORM_TEXT_TO_TERMINATOR));
    return record->open && krep_record_add(&record->file, KQR_MEMBER_RECORD, &named, 1u);
}

// the sample in the record of the id `id`, taken into the samples of the record. The result is 1, or 0 where the
// store failed
int kqr_sample_take(KqrRecord *record, unsigned int id)
{
    // a record that its caller zeroed begins its table at its first sample
    if (record->sample.element == 0ULL)
    {
        platform_array_begun(&record->sample, EMBED_SIZEOF(unsigned int), platform_place_g_program_owner,
                             PLATFORM_TIER_MOVABLE);
    }
    const unsigned long long at = (unsigned long long)record->samples;
    const int room = (at < record->sample.count) || platform_array_counted(&record->sample, at + 1ULL);
    if (!room || !platform_array_written(&record->sample, at, &id))
    {
        return 0;
    }
    record->samples += 1u;
    return 1;
}

// The record's table of queries, its samples, its cycles and where its pairs start, read off its records. One walk
// reads each record in turn, KQR_RECORD_WORDS of its words at max
void kqr_indexed(KqrRecord *record)
{
    kqr_queries_forgotten(record);
    record->samples = 0u;
    record->query_count = 0u;
    record->cycles = 0u;
    record->first_pair = record->file.records;
    static KqrQuery s_query;
    static unsigned long long s_words[KQR_RECORD_WORDS];
    KrepRecord entry;
    KrepWalk walk;
    unsigned int previous = KREP_RECORD_NONE;
    krep_walk_begun(&record->file, 0u, &walk);
    for (unsigned int at = 0u;
         (at < record->file.records) && krep_walk_read(&record->file, &walk, &entry, s_words, KQR_RECORD_WORDS);
         at += 1u)
    {
        if ((entry.code == KQR_QUERY_RECORD) && kqr_query_of(record, &entry, &s_query))
        {
            if (kqr_query_at(record, &s_query.identity) == KQR_QUERY_NONE)
            {
                (void)kqr_query_noted(record, &s_query.identity, entry.id);
            }
            record->query_count += 1u;
        }
        if (entry.code == KQR_SAMPLE_RECORD)
        {
            kqr_sample_take(record, entry.id);
        }
        record->cycles += (entry.code == KQR_CYCLE_RECORD) ? 1u : 0u;
        if ((entry.code == KQR_PAIR_RECORD) && (record->first_pair == record->file.records))
        {
            // the pairs start at the first pair, or at the who just before it
            record->first_pair = (previous == KREP_RECORD_WHO) ? (at - 1u) : at;
        }
        previous = entry.code;
    }
}
