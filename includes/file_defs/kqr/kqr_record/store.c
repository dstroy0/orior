// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// store.c: the record stored. It tables, writes and frees the record, finds and stores a query, and stores a sample.
// It makes a mark, and reads a query, a sample and a path. It clears and adds the paths, and writes the text form
#include "../../../platform/platform.h"
#include "../../../text/parsers/who.h"
#include "cellularum_laboro/cellularum_laboro.h"
#include "kqr_internal.h"
#include "memoria_operor/memoria_operor.h"

int kqr_tabled_by(KqrRecord *record, QryShared *buffer, const char *path, Who who)
{
    return record->open && krep_tabled_by(&record->file, buffer, KQR_TABLE, path, who);
}

int kqr_write_by(const KqrRecord *record, const char *path, Who who)
{
    return krep_write_by(&record->file, path, who);
}

void kqr_free(KqrRecord *record)
{
    krep_free(&record->file);
    platform_cell_released(record->order, platform_place_g_program_owner);
    platform_array_ended(&record->sample);
    EMBED_CALL(memor.set, MemoriaCfg, .dst = record, .bytes = EMBED_SIZEOF(*record), .val = 0);
}

// the words of the record that a read of the record last took, KQR_RECORD_WORDS of them at max
static unsigned long long s_record_words[KQR_RECORD_WORDS];

int kqr_find(const KqrRecord *record, const KqrIdentity *identity, KqrQuery *out)
{
    if (!record->open)
    {
        return 0;
    }
    const unsigned int id = kqr_query_at(record, identity);
    KrepRecord entry;
    return (id != KQR_QUERY_NONE) && krep_record_of(&record->file, id, &entry, s_record_words, KQR_RECORD_WORDS) &&
           kqr_query_of(record, &entry, out);
}

void kqr_store_by(KqrRecord *record, const KqrQuery *query, Who who)
{
    if (!record->open)
    {
        return;
    }
    static unsigned long long s_words[KQR_RECORD_WORDS];
    static KqrQuery s_stored;
    const unsigned int count = kqr_query_words(record, query, s_words);
    const unsigned int stored_id = kqr_query_at(record, &query->identity);
    if (stored_id == KQR_QUERY_NONE)
    {
        kqr_marks_written(record, who);
        const unsigned int at = kqr_put(record, KQR_QUERY_RECORD, s_words, count, who);
        if (at < record->file.records)
        {
            (void)kqr_query_noted(record, &query->identity, krep_record_id(&record->file, at));
            record->query_count += 1u;
            record->changed = 1;
        }
        return;
    }
    KrepRecord entry;
    if (!krep_record_of(&record->file, stored_id, &entry, s_record_words, KQR_RECORD_WORDS) ||
        !kqr_query_of(record, &entry, &s_stored) ||
        ((s_stored.answer != KQR_TIMED_OUT) && (s_stored.answer != KQR_CENSORED)))
    {
        return;
    }
    // The answer that resolves it takes its place, or the own word of the part where the gate gated it. It goes after
    // a who record of `who`, and before the who in force there again where that one belongs to another. Each who goes
    // before the pairs, and the place where they start moves one on for each
    unsigned int at = krep_record_at(&record->file, stored_id);
    Who there;
    const int there_has_who = krep_who_at(&record->file, at, &there);
    if (!there_has_who || !krep_who_same(there, who))
    {
        if (!kqr_who_put(record, at, 1, who))
        {
            return;
        }
        record->first_pair += (record->first_pair >= at) ? 1u : 0u;
        at += 1u;
        if (((at + 1u) < record->file.records) && kqr_who_put(record, at + 1u, there_has_who, there))
        {
            record->first_pair += (record->first_pair >= (at + 1u)) ? 1u : 0u;
        }
    }
    if (krep_record_set(&record->file, at, s_words, count))
    {
        record->changed = 1;
    }
}

void kqr_sample_by(KqrRecord *record, const KqrSample *sample, Who who)
{
    if (!record->open)
    {
        return;
    }
    unsigned long long words[KQR_QUERY_WORDS + 3u];
    const unsigned int count = kqr_sample_words(record, sample, words);
    kqr_marks_written(record, who);
    const unsigned int at = kqr_put(record, KQR_SAMPLE_RECORD, words, count, who);
    if ((at < record->file.records) && kqr_sample_take(record, krep_record_id(&record->file, at)))
    {
        record->changed = 1;
    }
}

void kqr_mark(KqrRecord *record, unsigned int code, const char *value)
{
    unsigned long long word = 0ULL;
    if (code == KQR_CYCLE_RECORD)
    {
        word = kqr_text_number(record, value);
    }
    else if (!kqr_number_read(value,
                              EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = value, .cap = PLATFORM_TEXT_TO_TERMINATOR),
                              10, &word))
    {
        return;
    }
    if ((code == KQR_ROUND_RECORD) && (record->pendings != 0u) &&
        (record->pending_code[record->pendings - 1u] == KQR_ROUND_RECORD))
    {
        record->pending_word[record->pendings - 1u][0] = word;
        return;
    }
    if (record->pendings == KQR_PENDING)
    {
        return;
    }
    record->pending_code[record->pendings] = code;
    record->pending_word[record->pendings][0] = word;
    record->pending_word[record->pendings][1] = 0ULL;
    record->pendings += 1u;
}

int kqr_query_read(const KqrRecord *record, unsigned int at, KqrQuery *out)
{
    // the walk reads the codes alone, and the call reads the words of the query it seeks
    unsigned int seen = 0u;
    KrepRecord entry;
    KrepWalk walk;
    krep_walk_begun(&record->file, 0u, &walk);
    for (unsigned int place = 0u;
         record->open && (place < record->first_pair) && krep_walk_read(&record->file, &walk, &entry, EMBED_NULL, 0u);
         place += 1u)
    {
        if (entry.code != KQR_QUERY_RECORD)
        {
            continue;
        }
        if (seen == at)
        {
            return krep_record_of(&record->file, entry.id, &entry, s_record_words, KQR_RECORD_WORDS) &&
                   kqr_query_of(record, &entry, out);
        }
        seen += 1u;
    }
    return 0;
}

int kqr_sample_read(const KqrRecord *record, unsigned int at, KqrSample *out)
{
    KrepRecord entry;
    unsigned int id = 0u;
    return (at < record->samples) && platform_array_read(&record->sample, at, &id) &&
           krep_record_of(&record->file, id, &entry, s_record_words, KQR_RECORD_WORDS) &&
           kqr_sample_of(record, &entry, out);
}

int kqr_path_read(const KqrRecord *record, unsigned int at, KqrPath *out)
{
    unsigned int seen = 0u;
    KrepRecord entry;
    const KrepRecord *const pair = &entry;
    KrepWalk walk;
    krep_walk_begun(&record->file, record->first_pair, &walk);
    for (unsigned int place = record->first_pair;
         (place < record->file.records) &&
         krep_walk_read(&record->file, &walk, &entry, s_record_words, KQR_RECORD_WORDS);
         place += 1u)
    {
        if ((pair->code != KQR_PAIR_RECORD) || (pair->count < 5u))
        {
            continue;
        }
        if (seen == at)
        {
            EMBED_CALL(memor.set, MemoriaCfg, .dst = out, .bytes = EMBED_SIZEOF(*out), .val = 0);
            kqr_text_copied(record, pair->word[0], out->first, EMBED_SIZEOF(out->first));
            kqr_text_copied(record, pair->word[1], out->second, EMBED_SIZEOF(out->second));
            out->read = (pair->word[2] != 0ULL);
            out->reads = pair->word[3];
            kqr_text_copied(record, pair->word[4], out->verdict, EMBED_SIZEOF(out->verdict));
            return 1;
        }
        seen += 1u;
    }
    return 0;
}

void kqr_paths_clear(KqrRecord *record)
{
    record->changed = record->changed || (record->first_pair < record->file.records);
    while (record->file.records > record->first_pair)
    {
        krep_record_drop(&record->file, record->file.records - 1u);
    }
}

void kqr_path_add_by(KqrRecord *record, const KqrPath *path, Who who)
{
    Who last;
    const int last_has_who = krep_who_at(&record->file, record->file.records, &last);
    if ((!last_has_who || !krep_who_same(last, who)) && !kqr_who_put(record, record->file.records, 1, who))
    {
        return;
    }
    const unsigned long long words[5] = {kqr_text_number(record, path->first), kqr_text_number(record, path->second),
                                         path->read ? 1ULL : 0ULL, path->read ? path->reads : 0ULL,
                                         kqr_text_number(record, path->verdict)};
    if (krep_record_add(&record->file, KQR_PAIR_RECORD, words, 5u))
    {
        record->changed = 1;
    }
}

// the text kqr_text_sliced writes: its bytes, the room they have, and the offset written to, the room once a write did
// not fit
static char *s_text_out;
static embed_word s_text_cap;
static embed_word s_text_at;

// `text` written after what the text contains
static void text_put(const char *text)
{
    s_text_at =
        verba_textus.put(&(VerbaTextusCfg){.out = s_text_out, .cap = s_text_cap, .at = s_text_at, .text = text});
}

// the `length` bytes at `text` written after what the text contains
static void text_counted(const char *text, embed_word length)
{
    s_text_at = verba_textus.put_n(
        &(VerbaTextusCfg){.out = s_text_out, .cap = s_text_cap, .at = s_text_at, .text = text, .text_len = length});
}

// `character` written after what the text contains
static void text_character(char character)
{
    s_text_at =
        verba_littera.ch(&(VerbaLitteraCfg){.out = s_text_out, .cap = s_text_cap, .at = s_text_at, .ch = character});
}

// `value` written in base ten after what the text contains
static void text_decimal(unsigned long long value)
{
    s_text_at =
        verba_numerus.u64(&(VerbaNumerusCfg){.out = s_text_out, .cap = s_text_cap, .at = s_text_at, .val = value});
}

// `value` written in base sixteen, in `digits_least` digits at the least, after what the text contains
static void text_hex(unsigned long long value, unsigned int digits_least)
{
    // Explicit cast narrows a count of digits, 16 at max for a value of 64 bits, to the byte that min holds
    s_text_at = verba_numerus.hex(&(VerbaNumerusCfg){
        .out = s_text_out, .cap = s_text_cap, .at = s_text_at, .val = value, .min = (embed_u8)digits_least});
}

// the text of the number `number` of `record` written after what the text contains, 256 bytes at a time. The call
// writes nothing where the record gives no such text
static void text_numbered(const KqrRecord *record, unsigned long long number)
{
    char piece[256];
    unsigned long long offset = 0ULL;
    unsigned long long length = krep_text_copied(&record->file, number, 0ULL, piece, EMBED_SIZEOF(piece));
    while ((length != KREP_TEXT_NONE) && (offset < length))
    {
        const unsigned long long count =
            ((length - offset) < EMBED_SIZEOF(piece)) ? (length - offset) : EMBED_SIZEOF(piece);
        // a piece is at max 256 bytes, which an embed_word counts
        text_counted(piece, (embed_word)count);
        offset += count;
        length =
            (offset < length) ? krep_text_copied(&record->file, number, offset, piece, EMBED_SIZEOF(piece)) : length;
    }
}

embed_word kqr_text_rendered(const KqrRecord *record, char *out, embed_word cap, embed_word at, int named)
{
    return kqr_text_sliced(record, out, cap, at, named, 0u, 0u);
}

embed_word kqr_text_sliced(const KqrRecord *record, char *out, embed_word cap, embed_word at, int named,
                           unsigned int from, unsigned int count)
{
    static KqrQuery s_query;
    static KqrSample s_sample;
    static KqrPath s_path;
    char identity[128];
    char who_name[2400];
    s_text_out = out;
    s_text_cap = cap;
    s_text_at = at;
    if (from >= record->file.records)
    {
        return s_text_at;
    }
    const unsigned int past =
        ((count == 0u) || (count > (record->file.records - from))) ? record->file.records : (from + count);
    KrepRecord read;
    const KrepRecord *const entry = &read;
    KrepWalk walk;
    krep_walk_begun(&record->file, from, &walk);
    for (unsigned int record_at = from;
         (record_at < past) && krep_walk_read(&record->file, &walk, &read, s_record_words, KQR_RECORD_WORDS);
         record_at += 1u)
    {
        switch (entry->code)
        {
        case KQR_MEMBER_RECORD:
            text_put("kqr ");
            if (entry->count != 0u)
            {
                text_numbered(record, entry->word[0]);
            }
            text_character('\n');
            break;
        case KQR_COMMENT_RECORD:
            if (entry->count != 0u)
            {
                text_numbered(record, entry->word[0]);
            }
            text_character('\n');
            break;
        case KQR_CYCLE_RECORD:
            text_put("cycle ");
            text_decimal(entry->word[0]);
            text_character(' ');
            if (entry->count > 1u)
            {
                text_numbered(record, entry->word[1]);
            }
            text_character('\n');
            break;
        case KQR_SEED_RECORD:
            text_put("seed ");
            text_decimal(entry->word[0]);
            text_character('\n');
            break;
        case KQR_ROUND_RECORD:
            text_put("round ");
            text_decimal(entry->word[0]);
            text_character('\n');
            break;
        case KQR_QUERY_RECORD:
            kqr_query_of(record, entry, &s_query);
            kqr_identity_text(&s_query.identity, identity, EMBED_SIZEOF(identity));
            text_put("query ");
            text_put(identity);
            text_character(' ');
            text_put(kqr_answer_name(s_query.answer));
            for (unsigned int place = 0u; (s_query.answer == KQR_ANSWERS) && (place < s_query.words); place += 1u)
            {
                text_character(' ');
                text_hex(s_query.word[place], 0u);
            }
            if ((s_query.answer == KQR_ANSWERS) && (s_query.cases_address != 0ULL))
            {
                text_character(' ');
                text_hex(s_query.cases_address, 0u);
            }
            text_put((s_query.refusal[0] != '\0') ? " " : "");
            text_put(s_query.refusal);
            text_character('\n');
            break;
        case KQR_SAMPLE_RECORD:
            kqr_sample_of(record, entry, &s_sample);
            kqr_identity_text(&s_sample.identity, identity, EMBED_SIZEOF(identity));
            text_put("sample ");
            text_put(identity);
            text_character(' ');
            text_put(kqr_answer_name(s_sample.answer));
            if (s_sample.answer == KQR_ANSWERS)
            {
                text_character(' ');
                text_decimal(s_sample.nanoseconds);
            }
            if ((s_sample.answer == KQR_ANSWERS) && s_sample.launched)
            {
                text_character(' ');
                text_decimal(s_sample.least);
                text_character(' ');
                text_decimal(s_sample.max);
            }
            if ((s_sample.answer != KQR_ANSWERS) && (s_sample.refusal[0] != '\0'))
            {
                text_character(' ');
                text_put(s_sample.refusal);
            }
            text_character('\n');
            break;
        case KQR_PAIR_RECORD:
            EMBED_CALL(memor.set, MemoriaCfg, .dst = &s_path, .bytes = EMBED_SIZEOF(s_path), .val = 0);
            kqr_text_copied(record, entry->word[0], s_path.first, EMBED_SIZEOF(s_path.first));
            kqr_text_copied(record, entry->word[1], s_path.second, EMBED_SIZEOF(s_path.second));
            kqr_text_copied(record, entry->word[4], s_path.verdict, EMBED_SIZEOF(s_path.verdict));
            if (entry->word[2] != 0ULL)
            {
                text_put("pair ");
                text_put(s_path.first);
                text_character(' ');
                text_put(s_path.second);
                text_character(' ');
                text_hex(entry->word[3], 16u);
                text_character(' ');
                text_put(s_path.verdict);
                text_character('\n');
            }
            else
            {
                text_put("pair ");
                text_put(s_path.first);
                text_character(' ');
                text_put(s_path.second);
                text_character(' ');
                text_put(s_path.verdict);
                text_character('\n');
            }
            break;
        case KREP_RECORD_WHO:
            if (entry->count != 2u)
            {
                text_put("who -\n");
                break;
            }
            {
                char code[WHO_CODE_CHARACTERS + 1u];
                who_code(who_of_words(entry->word), code, EMBED_SIZEOF(code));
                if (named && who_named(who_of_words(entry->word), who_name, EMBED_SIZEOF(who_name)))
                {
                    text_put("who ");
                    text_put(code);
                    text_character(' ');
                    text_put(who_name);
                    text_character('\n');
                    break;
                }
                text_put("who ");
                text_put(code);
                text_character('\n');
                break;
            }
        default:
            text_put("record ");
            text_hex(entry->code, 0u);
            text_put(" of ");
            text_decimal(entry->count);
            text_put(" words\n");
            break;
        }
    }
    return s_text_at;
}
