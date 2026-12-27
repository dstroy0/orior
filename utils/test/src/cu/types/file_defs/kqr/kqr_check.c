// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// kqr_check.c: the check of the .kqr's reader and writer against the oracle of the record (kqr.oracle.tsv). It checks
// a record that it writes in the text form and as records. It also checks the own record of a part.
//
//   - numbers    The check reads a record of the text form and writes it as records. It reads them back and
//                writes the text form again, byte for byte.
//   - found      The check finds a query of the record by the numbers of its identity. It gets the word of each
//                case or the refusal.
//   - timed out  The check finds a query that timed out as timed out. The answer that resolves it takes its place.
//                It goes between a who record of the code that put it and the earlier who in force there.
//   - added      A run adds its records after each stored record and before the pairs. They come after a who record
//                of the code that put them, under one cycle numbered after those of the record. A seed and a round
//                come where the run marked them. Where the run puts nothing new, the record gets nothing.
//   - samples    The check reads each sample back as the run stored it, with the least and the max of its launches.
//   - pairs      The check reads each pair back. The pairs that a run reads off its queries take the place of the
//                earlier pairs.
//   - refused    The reader refuses a line of no type that the oracle gives, and names the line.
//   - rows       The check makes a record a view of the table of queries of the run. Its rows put it together as
//                the run stores it. Each text and each record is in its order, before and after the puts of a run.
//                The bytes that the run writes link to the rows that they come from. With no run, the record is of
//                no table.
//   - a part's   The check finds each query of the record on the command line by its identity. It stores the
//                record as records and as a view of the table of the run. It writes it as records again and reads
//                it back, and the text form is the same byte for byte.
//
//     kqr_check <folder> [<a part's .kqr>]...
//
// It runs in a query run (qry_run.sh). Each record that it writes goes to the writer of the run.
#include "../../../../../../../includes/file_defs/kqr/kqr_record.h"
#include "../../../../../../../includes/file_defs/qry/writer/qry_member.h"
#include "../../../../../../../includes/platform/owners.h"
#include "../../../../../../../includes/platform/platform.h"

#include "../../../../../../../includes/text/parsers/who.h"
#include "../../../../../../../src/cu/transpiler/lstar/protocol/table_text.h"
#include "cellularum_laboro/cellularum_laboro.h"
#include "memoria_operor/memoria_operor.h"
#include "verba_scribo/verba_scribo.h"

// The pool of the check. A part's record opens over its file, and its tables take less than the file
unsigned long long program_pool_bytes(int count, char **words)
{
    (void)count;
    (void)words;
    return 1ULL << 30u;
}

static unsigned int s_checks = 0u;
static unsigned int s_failed = 0u;

static void check_that(int passed, const char *what)
{
    s_checks += 1u;
    if (passed == 0)
    {
        s_failed += 1u;
        {
            VerbaLinea *const output_line = platform_line_out();
            mmgr_line_put(output_line, "  FAILED: ");
            mmgr_line_put(output_line, what);
            mmgr_line_ch(output_line, '\n');
            platform_line_out_ended();
        }
    }
}

// The bytes of a room that holds a file read. A file of the run is at max the ring of its writer. One byte more ends it
#define CHECK_FILE_BYTES ((embed_word)QRY_WRITER_RING_BYTES + 1u)
// The bytes of a room that holds a text form. A word of one byte in the record can be sixteen hex digits in the text.
// The bound holds twice the ring of the writer
#define CHECK_RENDER_BYTES ((embed_word)QRY_WRITER_RING_BYTES * 2u)

// The rooms that hold a file read or a record rendered, four at once, each a static array at its bound. Rooms 0 and 2
// hold files, and rooms 1 and 3 hold text forms
static char s_file_room_0[CHECK_FILE_BYTES];
static char s_render_room_1[CHECK_RENDER_BYTES];
static char s_file_room_2[CHECK_FILE_BYTES];
static char s_render_room_3[CHECK_RENDER_BYTES];
static char *const s_room[4] = {s_file_room_0, s_render_room_1, s_file_room_2, s_render_room_3};
static const embed_word s_room_bytes[4] = {CHECK_FILE_BYTES, CHECK_RENDER_BYTES, CHECK_FILE_BYTES, CHECK_RENDER_BYTES};

// a room that a file or a text did not fit, named with the bytes it holds
static void room_refused(unsigned int room, const char *what)
{
    VerbaLinea *const output_line = platform_line_out();
    mmgr_line_put(output_line, "    ");
    mmgr_line_put(output_line, what);
    mmgr_line_put(output_line, " passes its room of ");
    mmgr_line_decimal(output_line, (unsigned long long)s_room_bytes[room], 1u);
    mmgr_line_put(output_line, " bytes\n");
    platform_line_out_ended();
}

// The whole file at `path` into the room `room`, ended, and its length in `size`. The call reads it as the run stores
// it, or from the disk where the run stores none (qry_member_file_blob). The room, or EMBED_NULL where it did not read
// or does not fit the room
static char *file_read(const char *path, embed_word *size, unsigned int room)
{
    const unsigned char *blob = EMBED_NULL;
    unsigned long long length = 0ULL;
    if (!qry_member_file_blob(path, &blob, &length))
    {
        return EMBED_NULL;
    }
    if (length >= (unsigned long long)s_room_bytes[room])
    {
        room_refused(room, "a file");
        return EMBED_NULL;
    }
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = s_room[room], .src = blob, .bytes = (embed_word)length);
    s_room[room][length] = '\0';
    *size = (embed_word)length;
    return s_room[room];
}

// `record` written as its text form into the room `room`, and its length in `size`. Each who is its code. The room,
// or EMBED_NULL where the text does not fit the room
static char *rendered(const KqrRecord *record, embed_word *size, unsigned int room)
{
    const embed_word at = kqr_text_rendered(record, s_room[room], s_room_bytes[room], 0u, 0);
    if (verba_finis.ok(&(VerbaFinisCfg){.cap = s_room_bytes[room], .at = at}))
    {
        *size = verba_finis.finish(&(VerbaFinisCfg){.out = s_room[room], .cap = s_room_bytes[room], .at = at});
        return s_room[room];
    }
    room_refused(room, "a text form");
    return EMBED_NULL;
}

static const char *const s_written =
    "kqr part\n"
    "cycle 1 queue\n"
    "query 00000000000000aa 12 0 0 0 3 00000000000000bb answers 1 2 ffffffff\n"
    "query 00000000000000ac 12 0 0 0 2 00000000000000bb illegal ILLEGAL_INSTRUCTION\n"
    "query 00000000000000ad 12 0 0 0 2 00000000000000bb timed_out the carrier out of time\n"
    "cycle 2 pair\n"
    "seed 1\n"
    "round 1\n"
    "sample 00000000000000ae 12 256 4096 100 648 00000000000000bb answers 1800000\n"
    "pair word_add word_sub 0123456789abcdef closed 1006:0040 1,1,0->2\n";

static KqrRecord s_record;

// the words of a record that files_same reads, two records at once, and the bytes of a text it reads, two texts at once
#define CHECK_WORDS (KQR_WORDS + 16u)
#define CHECK_TEXT 4096u
static unsigned long long s_left_words[CHECK_WORDS];
static unsigned long long s_right_words[CHECK_WORDS];
static char s_left_text[CHECK_TEXT];
static char s_right_text[CHECK_TEXT];

// 1 where the two files are of one type, with the same texts in the same order and the same records. The call
// compares the bytes that the writer writes for each
static int files_same(const KrepFile *one, const KrepFile *other)
{
    int same = (EMBED_CALL(memor.cmp, MemoriaCfg, .src = one->type, .other = other->type, .bytes = 4u) == 0) &&
               (one->texts == other->texts) && (one->records == other->records);
    for (unsigned int number = 1u; same && (number <= one->texts); number += 1u)
    {
        const unsigned long long left = krep_text_copied(one, number, 0ULL, s_left_text, EMBED_SIZEOF(s_left_text));
        const unsigned long long right =
            krep_text_copied(other, number, 0ULL, s_right_text, EMBED_SIZEOF(s_right_text));
        // the bytes compared are at max CHECK_TEXT, which an embed_word counts
        const embed_word compared = (embed_word)((left < CHECK_TEXT) ? left : CHECK_TEXT);
        same = (left != KREP_TEXT_NONE) && (left == right) &&
               (EMBED_CALL(memor.cmp, MemoriaCfg, .src = s_left_text, .other = s_right_text, .bytes = compared) == 0);
    }
    KrepWalk left_walk;
    KrepWalk right_walk;
    krep_walk_begun(one, 0u, &left_walk);
    krep_walk_begun(other, 0u, &right_walk);
    KrepRecord left;
    KrepRecord right;
    for (unsigned int at = 0u; same && (at < one->records); at += 1u)
    {
        same = krep_walk_read(one, &left_walk, &left, s_left_words, CHECK_WORDS) &&
               krep_walk_read(other, &right_walk, &right, s_right_words, CHECK_WORDS) && (left.code == right.code) &&
               (left.count == right.count) &&
               ((left.count == 0u) ||
                (EMBED_CALL(memor.cmp, MemoriaCfg, .src = left.word, .other = right.word,
                            .bytes = (embed_word)((left.count < CHECK_WORDS) ? left.count : CHECK_WORDS) *
                                     EMBED_SIZEOF(unsigned long long)) == 0));
    }
    return same;
}

// the run's table of links, gathered
static unsigned char s_links[QRY_WRITER_RING_BYTES / 2ULL];

// 1 where the run's table of links has a link from the latest record of the file at `path`, by its time, to the head
// row `key`. The link shows that the rows of its table gave the bytes of the file
static int written_from(const char *path, unsigned long long key)
{
    char name[QRY_NAME_MAX_LEN + 1u];
    const int named = qry_member_file_name(path, name, EMBED_SIZEOF(name));
    const QryRecord *record = EMBED_NULL;
    const unsigned long long size = qry_member_gathered(TABLE_LINKS, s_links, EMBED_SIZEOF(s_links));
    const unsigned char *const bytes = s_links;
    if (!named || !qry_member_latest(name, &record, EMBED_NULL) || (size == QRY_MEMBER_UNREAD))
    {
        return 0;
    }
    const unsigned long long sequence = record->time;
    // a link's row: the who's two words, the key it is from, the key it is to and its code
    unsigned long long row[5];
    int found = 0;
    for (unsigned long long at = 0ULL; !found && ((at + EMBED_SIZEOF(row)) <= size); at += EMBED_SIZEOF(row))
    {
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = row, .src = bytes + at, .bytes = EMBED_SIZEOF(row));
        found = (row[2] == sequence) && (row[3] == key) && (row[4] == TABLE_LINK_WRITTEN_FROM);
    }
    return found;
}

// 1 where `record`'s rows in the run's table put together the record it contains
static int view_same(const KqrRecord *record)
{
    KrepFile view;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &view, .bytes = EMBED_SIZEOF(view), .val = 0);
    const int same = krep_viewed(&record->file, &view) && files_same(&view, &record->file);
    krep_free(&view);
    return same;
}

// the bytes of the rows of the run's table of queries so far, gathered into the room of the links. QRY_MEMBER_UNREAD
// where they pass the room
static unsigned long long queries_rows(void)
{
    return qry_member_gathered(KQR_TABLE, s_links, EMBED_SIZEOF(s_links));
}

// the identity `text` writes, read
static KqrIdentity identity_of(const char *text)
{
    KqrIdentity identity;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &identity, .bytes = EMBED_SIZEOF(identity), .val = 0);
    kqr_identity_read(text, &identity);
    return identity;
}

// The record of a part at `part`, stored as records. The call finds each query of its text form by its identity. It
// writes the record as records under `folder` and reads it back, and the text form is the same byte for byte
static void part_checked(const char *part, const char *folder, unsigned int number)
{
    char error[1280];
    embed_word records_size = 0u;
    char *const records = file_read(part, &records_size, 0u);
    check_that(records != EMBED_NULL, "a part's record reads");
    error[0] = '\0';
    const embed_word held_before = mmgr_owner_in_use(g_program_owner);
    const int opened = kqr_read(&s_record, part, "part", error, EMBED_SIZEOF(error)) == 1;
    check_that(opened, "a part's record opens");
    const embed_word held_after = mmgr_owner_in_use(g_program_owner);
    check_that((held_after > held_before) && ((held_after - held_before) < records_size),
               "a part's record opens over its file, its tables smaller than the file");
    // the reason of the reader, where the record does not open
    if (!opened)
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "    ");
        mmgr_line_put(output_line, error);
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }
    embed_word size = 0u;
    char *const text = rendered(&s_record, &size, 1u);
    check_that(text != EMBED_NULL, "a part's record renders its text form");
    char again[1024];
    {
        VerbaLinea buffer_line = mmgr_line_over(again, EMBED_SIZEOF(again));
        mmgr_line_put(&buffer_line, folder);
        mmgr_line_put(&buffer_line, "/kqr_check_part_");
        mmgr_line_decimal(&buffer_line, number, 1u);
        mmgr_line_put(&buffer_line, ".kqr");
        (void)mmgr_line_finish(&buffer_line);
    }
    const unsigned long long rows_before = queries_rows();
    check_that(kqr_tabled(&s_record, qry_member_run(), again) == 1,
               "a part's record is made a view of the run's table");
    const unsigned long long rows_after = queries_rows();
    check_that((rows_before != QRY_MEMBER_UNREAD) && (rows_after != QRY_MEMBER_UNREAD) &&
                   ((rows_after - rows_before) < 4096ULL),
               "and the table takes its head row, which names the file's blob, and no row of a record");
    check_that(view_same(&s_record), "and its rows put together the record as it was read");
    unsigned int queries = 0u;
    unsigned int found = 0u;
    static KqrQuery s_found;
    for (const char *line = text; (line != EMBED_NULL) && (*line != '\0');)
    {
        const char *const end =
            EMBED_CALL(cellul.chr, CatenaFinitaCfg, .src = line, .cap = PLATFORM_TEXT_TO_TERMINATOR, .byte = '\n');
        if (EMBED_CALL(cellul.starts, CatenaFinitaCfg, .src = line, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                       .other = "query ", .ci = EMBED_FALSE))
        {
            char identity[160];
            const char *at = line + 6;
            const char *cut = at;
            for (unsigned int word = 0u; (word < 7u) && (cut != EMBED_NULL); word += 1u)
            {
                cut = EMBED_CALL(cellul.chr, CatenaFinitaCfg, .src = cut, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                                 .byte = ' ');
                cut += ((cut != EMBED_NULL) && (word < 6u)) ? 1 : 0;
            }
            if ((cut != EMBED_NULL) && ((embed_word)(cut - at) < EMBED_SIZEOF(identity)))
            {
                EMBED_CALL(memor.cpy, MemoriaCfg, .dst = identity, .src = at, .bytes = (embed_word)(cut - at));
                identity[cut - at] = '\0';
                const KqrIdentity numbers = identity_of(identity);
                queries += 1u;
                found +=
                    (kqr_find(&s_record, &numbers, &s_found) &&
                     (EMBED_CALL(cellul.starts, CatenaFinitaCfg, .src = cut + 1, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                                 .other = kqr_answer_name(s_found.answer), .ci = EMBED_FALSE)))
                        ? 1u
                        : 0u;
            }
        }
        line = (end != EMBED_NULL) ? (end + 1) : EMBED_NULL;
    }
    check_that(kqr_write(&s_record, again) == 1, "a part's record is written as records");
    embed_word numbered_size = 0u;
    const char *const numbered = file_read(again, &numbered_size, 2u);
    check_that((records != EMBED_NULL) && (numbered != EMBED_NULL) && (numbered_size == records_size) &&
                   (EMBED_CALL(memor.cmp, MemoriaCfg, .src = numbered, .other = records, .bytes = records_size) == 0),
               "a part's record written again is its file byte for byte");
    check_that(kqr_read(&s_record, again, "part", error, EMBED_SIZEOF(error)) == 1, "and read back");
    embed_word again_size = 0u;
    char *const again_text = rendered(&s_record, &again_size, 3u);
    const int same = (again_text != EMBED_NULL) && (text != EMBED_NULL) && (again_size == size) &&
                     (EMBED_CALL(memor.cmp, MemoriaCfg, .src = again_text, .other = text, .bytes = size) == 0);
    check_that(same, "a part's record read back from its records is its text form byte for byte");
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "  ");
        mmgr_line_put(output_line, part);
        mmgr_line_put(output_line, ": ");
        mmgr_line_decimal(output_line, queries, 1u);
        mmgr_line_put(output_line, " queries, ");
        mmgr_line_decimal(output_line, found, 1u);
        mmgr_line_put(output_line, " found by their identity, ");
        mmgr_line_decimal(output_line, s_record.samples, 1u);
        mmgr_line_put(output_line, " samples, ");
        mmgr_line_decimal(output_line, s_record.cycles, 1u);
        mmgr_line_put(output_line, " cycles, ");
        mmgr_line_decimal(output_line, size, 1u);
        mmgr_line_put(output_line, " bytes of text, ");
        mmgr_line_decimal(output_line, numbered_size, 1u);
        mmgr_line_put(output_line, " as records, written back ");
        mmgr_line_put(output_line, same ? "the same" : "DIFFERING");
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }
    check_that((queries != 0u) && (found == queries), "every query of a part's record is found by its identity");
    kqr_free(&s_record);
}

int program_main(int count, char **words)
{
    if (count < 2)
    {
        {
            VerbaLinea *const output_line = platform_line_out();
            mmgr_line_put(output_line, "kqr_check <folder> [<a part's .kqr>]...");
            mmgr_line_ch(output_line, '\n');
            platform_line_out_ended();
        }
        return 2;
    }
    char path[1024];
    char error[1280];
    {
        VerbaLinea buffer_line = mmgr_line_over(path, EMBED_SIZEOF(path));
        mmgr_line_put(&buffer_line, words[1]);
        mmgr_line_put(&buffer_line, "/kqr_check.kqr");
        (void)mmgr_line_finish(&buffer_line);
    }
    if (qry_member_filed(
            path, s_written,
            EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = s_written, .cap = PLATFORM_TEXT_TO_TERMINATOR)) == 0ULL)
    {
        {
            VerbaLinea *const output_line = platform_line_out();
            mmgr_line_put(output_line, "  ");
            mmgr_line_put(output_line, path);
            mmgr_line_put(output_line, " could not be written: no run's writer runs, or it is outside the tree");
            mmgr_line_ch(output_line, '\n');
            platform_line_out_ended();
        }
        return 2;
    }

    static KqrQuery s_found;
    check_that(kqr_read(&s_record, path, "part", error, EMBED_SIZEOF(error)) == 1, "the record of the text form opens");
    check_that((s_record.cycles == 2u) && (s_record.query_count == 3u) && (s_record.samples == 1u),
               "its cycles, its queries and its samples counted");
    embed_word size = 0u;
    char *text = rendered(&s_record, &size, 1u);
    check_that((text != EMBED_NULL) &&
                   (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = text, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                               .other = s_written, .ci = EMBED_FALSE)),
               "it is written as its text form byte for byte");
    check_that(kqr_write(&s_record, path) == 1, "it is written as records");
    char *bytes = file_read(path, &size, 0u);
    check_that((bytes != EMBED_NULL) && (size > 16u) &&
                   (EMBED_CALL(memor.cmp, MemoriaCfg, .src = bytes, .other = "KREP\0\0\0\0KQR\0", .bytes = 12u) == 0),
               "which open with the k-file head and the .kqr's type");
    check_that(kqr_read(&s_record, path, "part", error, EMBED_SIZEOF(error)) == 1, "the records are read back");
    text = rendered(&s_record, &size, 1u);
    check_that((text != EMBED_NULL) &&
                   (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = text, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                               .other = s_written, .ci = EMBED_FALSE)),
               "as the text form byte for byte");
    check_that(kqr_tabled(&s_record, EMBED_NULL, path) == 0, "with no run, a record is no table's");
    check_that(kqr_tabled(&s_record, qry_member_run(), path) == 1,
               "a record is made a view of the run's table of queries");
    check_that(view_same(&s_record), "and its rows put together every text and every record it contains");

    KqrIdentity identity = identity_of("00000000000000aa 12 0 0 0 3 00000000000000bb");
    check_that(kqr_find(&s_record, &identity, &s_found) == 1, "a query stored is found by its identity's numbers");
    check_that((s_found.answer == KQR_ANSWERS) && (s_found.words == 3u) && (s_found.word[2] == 0xffffffffULL),
               "with the word of every case");
    identity = identity_of("00000000000000ac 12 0 0 0 2 00000000000000bb");
    check_that(kqr_find(&s_record, &identity, &s_found) && (s_found.answer == KQR_ILLEGAL) &&
                   (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = s_found.refusal, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                               .other = "ILLEGAL_INSTRUCTION", .ci = EMBED_FALSE)),
               "an illegal query is found with its refusal");
    identity = identity_of("00000000000000ad 12 0 0 0 2 00000000000000bb");
    check_that(kqr_find(&s_record, &identity, &s_found) && (s_found.answer == KQR_TIMED_OUT),
               "a query that timed out is found as timed out");
    identity = identity_of("00000000000000ff 12 0 0 0 2 00000000000000bb");
    check_that(kqr_find(&s_record, &identity, &s_found) == 0, "a query not stored is none");
    static KqrSample s_sample;
    check_that(kqr_sample_read(&s_record, 0u, &s_sample) && (s_sample.nanoseconds == 1800000ULL) && !s_sample.launched,
               "a sample is read back with the time its launches took");
    static KqrPath s_path;
    check_that(kqr_path_read(&s_record, 0u, &s_path) &&
                   (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = s_path.first, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                               .other = "word_add", .ci = EMBED_FALSE)) &&
                   (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = s_path.second, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                               .other = "word_sub", .ci = EMBED_FALSE)) &&
                   s_path.read && (s_path.reads == 0x0123456789abcdefULL) &&
                   (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = s_path.verdict, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                               .other = "closed 1006:0040 1,1,0->2", .ci = EMBED_FALSE)),
               "a pair is read back with its forms, the hash of its reads and its verdict");
    check_that(!kqr_path_read(&s_record, 1u, &s_path), "and nothing past the last pair");
    kqr_mark(&s_record, KQR_CYCLE_RECORD, "check");
    check_that(!s_record.changed, "a record nothing was put to is unchanged");
    text = rendered(&s_record, &size, 1u);
    check_that((text != EMBED_NULL) &&
                   (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = text, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                               .other = s_written, .ci = EMBED_FALSE)),
               "and a cycle marked with nothing put after it adds nothing");

    kqr_mark(&s_record, KQR_SEED_RECORD, "7");
    kqr_mark(&s_record, KQR_ROUND_RECORD, "1");
    kqr_mark(&s_record, KQR_ROUND_RECORD, "2");
    static KqrQuery s_resolved;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &s_resolved, .bytes = EMBED_SIZEOF(s_resolved), .val = 0);
    s_resolved.answer = KQR_ANSWERS;
    s_resolved.word[0] = 7ULL;
    s_resolved.word[1] = 9ULL;
    s_resolved.words = 2u;
    s_resolved.identity = identity_of("00000000000000ad 12 0 0 0 2 00000000000000bb");
    kqr_store(&s_record, &s_resolved);
    s_resolved.identity = identity_of("00000000000000aa 12 0 0 0 3 00000000000000bb");
    kqr_store(&s_record, &s_resolved);
    s_resolved.identity = identity_of("00000000000000f0 12 0 0 0 2 00000000000000bb");
    s_resolved.cases_address = 0x00007f0012345600ULL;
    const Who put = WHO_HERE;
    kqr_store_by(&s_record, &s_resolved, put);
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &s_sample, .bytes = EMBED_SIZEOF(s_sample), .val = 0);
    s_sample.identity = identity_of("00000000000000f1 12 256 4096 100 648 00000000000000bb");
    s_sample.answer = KQR_ANSWERS;
    s_sample.nanoseconds = 42ULL;
    kqr_sample_by(&s_record, &s_sample, put);
    s_sample.identity = identity_of("00000000000000f2 12 256 4096 100 648 00000000000000bb");
    s_sample.nanoseconds = 300ULL;
    s_sample.launched = 1;
    s_sample.least = 2ULL;
    s_sample.max = 5ULL;
    kqr_sample_by(&s_record, &s_sample, put);
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &s_sample, .bytes = EMBED_SIZEOF(s_sample), .val = 0);
    s_sample.identity = identity_of("00000000000000f3 12 256 4096 100 648 00000000000000bb");
    s_sample.answer = KQR_CENSORED;
    {
        VerbaLinea buffer_line = mmgr_line_over(s_sample.refusal, EMBED_SIZEOF(s_sample.refusal));
        mmgr_line_put(&buffer_line, "the gate blocked it");
        (void)mmgr_line_finish(&buffer_line);
    }
    kqr_sample_by(&s_record, &s_sample, put);
    identity = identity_of("00000000000000ad 12 0 0 0 2 00000000000000bb");
    check_that(kqr_find(&s_record, &identity, &s_found) && (s_found.answer == KQR_ANSWERS),
               "the answer that resolves a timed out query takes its place");
    identity = identity_of("00000000000000aa 12 0 0 0 3 00000000000000bb");
    check_that(kqr_find(&s_record, &identity, &s_found) && (s_found.words == 3u),
               "a query stored that did not time out retains its answer");
    identity = identity_of("00000000000000f0 12 0 0 0 2 00000000000000bb");
    check_that(kqr_find(&s_record, &identity, &s_found) && (s_found.word[1] == 9ULL), "a new query is stored");
    check_that((s_found.words == 2u) && (s_found.cases_address == 0x00007f0012345600ULL),
               "with the address of its cases after the word of every case");
    identity = identity_of("00000000000000ad 12 0 0 0 2 00000000000000bb");
    check_that(kqr_find(&s_record, &identity, &s_found) && (s_found.cases_address == 0ULL),
               "and a query stored with no address of its cases reads 0 there");
    check_that(kqr_sample_read(&s_record, 2u, &s_sample) && s_sample.launched && (s_sample.least == 2ULL) &&
                   (s_sample.max == 5ULL),
               "a sample is read back with its launches' least and max");
    check_that(kqr_sample_read(&s_record, 3u, &s_sample) &&
                   (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = s_sample.refusal, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                               .other = "the gate blocked it", .ci = EMBED_FALSE)),
               "and a sample refused with its refusal");
    kqr_paths_clear(&s_record);
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &s_path, .bytes = EMBED_SIZEOF(s_path), .val = 0);
    {
        VerbaLinea buffer_line = mmgr_line_over(s_path.first, EMBED_SIZEOF(s_path.first));
        mmgr_line_put(&buffer_line, "word_add");
        (void)mmgr_line_finish(&buffer_line);
    }
    {
        VerbaLinea buffer_line = mmgr_line_over(s_path.second, EMBED_SIZEOF(s_path.second));
        mmgr_line_put(&buffer_line, "word_xor");
        (void)mmgr_line_finish(&buffer_line);
    }
    {
        VerbaLinea buffer_line = mmgr_line_over(s_path.verdict, EMBED_SIZEOF(s_path.verdict));
        mmgr_line_put(&buffer_line, "open 3");
        (void)mmgr_line_finish(&buffer_line);
    }
    kqr_path_add_by(&s_record, &s_path, put);
    check_that(s_record.changed, "a record put to is changed");
    check_that(view_same(&s_record),
               "the rows of what a run put, an answer in place of one timed out and the pairs let "
               "go and put again, put together the record as it is stored");
    const unsigned long long key = s_record.file.key;
    check_that(kqr_write(&s_record, path) == 1, "the record is written as records");
    check_that(written_from(path, key), "its bytes are linked to the rows they were written from");
    check_that(kqr_read(&s_record, path, "part", error, EMBED_SIZEOF(error)) == 1, "and read back");
    identity = identity_of("00000000000000f0 12 0 0 0 2 00000000000000bb");
    check_that(kqr_find(&s_record, &identity, &s_found) && (s_found.words == 2u) &&
                   (s_found.cases_address == 0x00007f0012345600ULL),
               "the address of the cases of a query is read back with it");
    text = rendered(&s_record, &size, 1u);
    char put_code[WHO_CODE_CHARACTERS + 1u];
    who_code(put, put_code, EMBED_SIZEOF(put_code));
    // a who line is `who`, a space, the code's characters and the line's end
    const embed_word who_line = 4u + WHO_CODE_CHARACTERS + 1u;
    const char *const resolved_at =
        (text != EMBED_NULL)
            ? EMBED_CALL(cellul.find, CatenaFinitaCfg, .src = text, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                         .other =
                             "query 00000000000000ad 12 0 0 0 2 00000000000000bb answers 7 9\nwho -\ncycle 2 pair\n",
                         .other_cap = PLATFORM_TEXT_TO_TERMINATOR, .ci = EMBED_FALSE)
            : EMBED_NULL;
    check_that((resolved_at != EMBED_NULL) && ((embed_word)(resolved_at - text) > who_line) &&
                   (EMBED_CALL(cellul.starts, CatenaFinitaCfg, .src = resolved_at - who_line,
                               .cap = PLATFORM_TEXT_TO_TERMINATOR, .other = "who ", .ci = EMBED_FALSE)),
               "the resolved query is where the timed out one was, between its who and the who before, none");
    const char *const cycle_at =
        (text != EMBED_NULL)
            ? EMBED_CALL(cellul.find, CatenaFinitaCfg, .src = text, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                         .other = "answers 1800000\n", .other_cap = PLATFORM_TEXT_TO_TERMINATOR, .ci = EMBED_FALSE)
            : EMBED_NULL;
    check_that((cycle_at != EMBED_NULL) &&
                   (EMBED_CALL(cellul.starts, CatenaFinitaCfg, .src = cycle_at + 16, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                               .other = "who ", .ci = EMBED_FALSE)) &&
                   (EMBED_CALL(cellul.starts, CatenaFinitaCfg, .src = cycle_at + 16 + who_line,
                               .cap = PLATFORM_TEXT_TO_TERMINATOR,
                               .other = "cycle 3 check\nseed 7\nround 2\nquery 00000000000000f0", .ci = EMBED_FALSE)),
               "what this run put comes after a who of the code that put it, one cycle numbered after the record's "
               "own, its seed and its last round");
    char put_line[64];
    {
        VerbaLinea buffer_line = mmgr_line_over(put_line, EMBED_SIZEOF(put_line));
        mmgr_line_put(&buffer_line, "\nwho ");
        mmgr_line_put(&buffer_line, put_code);
        mmgr_line_put(&buffer_line, "\ncycle 3 check\n");
        (void)mmgr_line_finish(&buffer_line);
    }
    check_that((text != EMBED_NULL) &&
                   (EMBED_CALL(cellul.find, CatenaFinitaCfg, .src = text, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                               .other = put_line, .other_cap = PLATFORM_TEXT_TO_TERMINATOR,
                               .ci = EMBED_FALSE) != EMBED_NULL) &&
                   (EMBED_CALL(cellul.find, CatenaFinitaCfg, .src = text, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                               .other = "answers 7 9 7f0012345600\nsample 00000000000000f1",
                               .other_cap = PLATFORM_TEXT_TO_TERMINATOR, .ci = EMBED_FALSE) != EMBED_NULL),
               "that who's code the who the run's records were put by, one who over them all");
    check_that(
        (text != EMBED_NULL) &&
            (EMBED_CALL(cellul.find, CatenaFinitaCfg, .src = text, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                        .other =
                            "sample 00000000000000f2 12 256 4096 100 648 00000000000000bb answers 300 2 5\n"
                            "sample 00000000000000f3 12 256 4096 100 648 00000000000000bb censored the gate blocked "
                            "it\npair word_add word_xor open 3\n",
                        .other_cap = PLATFORM_TEXT_TO_TERMINATOR, .ci = EMBED_FALSE) != EMBED_NULL),
        "the samples stored as put, and the pairs read off the queries after them, a pair with no hash of its reads");
    check_that((text != EMBED_NULL) &&
                   (EMBED_CALL(cellul.find, CatenaFinitaCfg, .src = text, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                               .other = "word_sub", .other_cap = PLATFORM_TEXT_TO_TERMINATOR,
                               .ci = EMBED_FALSE) == EMBED_NULL),
               "the pairs before them gone");
    static char s_named_bytes[QRY_WRITER_RING_BYTES / 2ULL];
    const embed_word named = kqr_text_rendered(&s_record, s_named_bytes, EMBED_SIZEOF(s_named_bytes), 0u, 1);
    check_that(verba_finis.ok(&(VerbaFinisCfg){.cap = EMBED_SIZEOF(s_named_bytes), .at = named}) &&
                   (verba_finis.finish(&(VerbaFinisCfg){
                        .out = s_named_bytes, .cap = EMBED_SIZEOF(s_named_bytes), .at = named}) != 0u) &&
                   (EMBED_CALL(cellul.find, CatenaFinitaCfg, .src = s_named_bytes, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                               .other = "utils/test/src/cu/types/file_defs/kqr/kqr_check.c:",
                               .other_cap = PLATFORM_TEXT_TO_TERMINATOR, .ci = EMBED_FALSE) != EMBED_NULL),
               "a who record named through the who table gives this file and the line of the put");
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, (text != EMBED_NULL) ? text : "");
        platform_line_out_ended();
    }
    kqr_free(&s_record);

    const char *const unknown = "kqr part\nquery 00000000000000aa 12 0 0 0 3 00000000000000bb answers\nwhat\n";
    check_that(qry_member_filed(
                   path, unknown,
                   EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = unknown, .cap = PLATFORM_TEXT_TO_TERMINATOR)) != 0ULL,
               "a record with a line of no type is written");
    check_that(kqr_read(&s_record, path, "part", error, EMBED_SIZEOF(error)) == 0, "a line of no type is refused");
    check_that(EMBED_CALL(cellul.find, CatenaFinitaCfg, .src = error, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                          .other = ":3: what is no line of a query record", .other_cap = PLATFORM_TEXT_TO_TERMINATOR,
                          .ci = EMBED_FALSE) != EMBED_NULL,
               "with its line");
    check_that(s_record.open && (s_record.query_count == 0u), "and the record is open and empty");
    kqr_free(&s_record);

    for (int given = 2; given < count; given += 1)
    {
        part_checked(words[given], words[1], (unsigned int)given);
    }

    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "kqr_check: ");
        mmgr_line_decimal(output_line, s_checks, 1u);
        mmgr_line_put(output_line, " checks, ");
        mmgr_line_decimal(output_line, s_failed, 1u);
        mmgr_line_put(output_line, " failed");
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }
    return (s_failed == 0u) ? 0 : 1;
}
