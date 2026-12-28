// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// kdecode.c: a k-file of records (krep_records.h) written for a person to read, the way a person reads a stack trace
// through its symbols. Each record is in the text that its format gives it, and each who goes by its name from the who
// table (who.h, Who). A type that no format here reads goes as the codes and numbers of its records, and as its texts.
// The program reads a table of the .qry of a run the same way, as the select over its rows. That is the rows of the
// table, a range of their keys, raw or decoded through the oracle of the table.
//
//     orior_kdecode [--raw] [--from <record>] [--count <records>] <file>...
//     orior_kdecode [--raw] [--from <key>] [--to <key>] [--count <rows>] --table <table> <run.qry>...
//     orior_kdecode [--latest] --blob <name> <run.qry>...
//
// orior_kdecode passes what it writes for a person to read to the run that it is a member of. It is the record
// `orior_kdecode` (KDECODE_DISPLAYED), with its failures among it. A member of no run writes it to its standard output,
// and its failures to its standard error.
//
// The program prints a blob of the run by its name whole: every blob of that name in sequence, or the latest alone
// with --latest. Each comes after a line of its sequence, its name and its size, with a NUL byte shown as a space. It
// is a blob of a console, a trace, a kernel listing or a file that the run stores, as the run stores it.
//
// A reader that shows a file grows it one slice at a time, from the record that it is at. It adds a slice after it or
// before it as it scrolls, and on both sides while it is stationary. Where it moves fast, it requests --raw.
//
// Then each record is a line of its code and its numbers in hex as the file stores them. A text goes by its number, and
// a who by its code. That is the fewest characters to draw, so that the most records fit what it shows. Where it is
// stationary, it requests no --raw, with each record decoded.
//
// The program counts the records from 0, as the file stores them, with the texts apart. A raw line and a decoded line
// are for the same record. The program reads each file as the run stores it where a writer of the run runs, and from
// the disk where none does.
//
// The rows of a table are its blobs in the run (qry_member.h), and the key of a row is the sequence of its blob. The
// options --from and --to give the least key and the max. The option --count gives the max rows, counted from the first
// row at or past --from. Raw, each row is a line of its key and every word of it in hex, as the run stores them.
//
// Decoded, a table whose oracle is beside qry_member.h (<table>.oracle.tsv) is a line of its key and the type of the
// row. Then each column as the oracle gives it, with the who named last. A key goes with the name of its blob, and a
// text by its number and its bytes. A code goes by its name in the oracle, or in the oracle that its gloss names. One
// of two words goes by the word, a hash in hex, and any other number in decimal.
//
// The table of texts is a line of its key and its text. Any other table belongs to a k-file (krep_tabled_by). Each row
// is its change as krep_records.oracle.tsv names it, the key of the file, and the numbers that the change gives. The
// oracle of its format names the code of a put record, and the texts of the file that a record names follow it.
//
// Exit 0 where the program read every file, and 1 where it did not read one
#include "../../../../../../includes/file_defs/kqr/kqr_record.h"
#include "file_defs/krep/krep_head.h"
#include "file_defs/krep/krep_records.h"
#include "file_defs/qry/qry_read.h"
#include "file_defs/qry/writer/qry_member.h"
#include "file_defs/table_text/table_text.h"
#include "platform/platform.h"
#include "text/parsers/line_read.h"
#include "text/parsers/who.h"

#include "ascii_persona_bitorum/ascii_persona_bitorum.h"
#include "cellularum_laboro/cellularum_laboro.h"
#include "endian/endian.h"
#include "memoria_operor/memoria_operor.h"
#include "verba_scribo/verba_linea.h"
#include "verba_scribo/verba_scribo.h"

// the longest line of an oracle, a word of one of its fields, and a who named
#define KDECODE_LINE 8192u

// the folder of the oracles of the run's own tables, from the top of the tree
#define KDECODE_ORACLES "src/cu/transpiler/lstar/protocol"

// the oracle of the rows of a k-file's table, from the top of the tree
#define KDECODE_KFILE_ROWS "deps/base/includes/file_defs/krep/krep_records.oracle.tsv"

#define KDECODE_WORD 64u

#define KDECODE_NAMED 2400u

// the max records of a run that a walk keeps, for blobs, texts and rows each. Then the max k-files of a table, oracles
// that a run holds, and codes that an oracle gives
#define KDECODE_RECORDS_MAX (1u << 21u)

#define KDECODE_FILES_MAX 4096u

#define KDECODE_CONTENTS_MAX 1024u

#define KDECODE_CODES_MAX 16384u

// the record that the decoder passes its text to the run in, gathered in s_displayed. The decoder passes it whenever it
// holds past half its room, and when the decoder ends (kdecode_displayed_passed). It passes a failure at once
// (kdecode_failure_passed). A decoder that is a member of no run writes its text to the standard output, and its
// failures to the standard error
#define KDECODE_DISPLAYED "orior_kdecode"

// The longest line of a record of R, other than a text of its own. It is a query of KQR_WORDS words in hex, each word
// 16 digits and a space, and the identity, the answer and the refusal in 512 bytes
#define KDECODE_RECORD_LINE ((KQR_WORDS * 17u) + 512u)

// The records of R that the decoder renders in one call. After a pass, the room of s_displayed holds at the least half
// of its bytes free. A slice of the longest lines fits in that half
#define KDECODE_RECORDS_SLICE 128u
_Static_assert((unsigned long long)KDECODE_RECORDS_SLICE *KDECODE_RECORD_LINE <= (QRY_WRITER_RING_BYTES / 4ULL),
               "KDECODE_RECORDS_SLICE: a slice of the longest lines of R is past half the room of s_displayed");

// A code an oracle gives: the family its `where` names, its name and its value
typedef struct
{
    char family[KDECODE_WORD];
    char name[KDECODE_WORD];
    unsigned long long value;
} KdecodeCode;

// A column of the row of a table as its oracle gives it: its name, its form, and the oracle that its gloss names. The
// codes of that oracle are for it where its own oracle gives none
typedef struct
{
    char name[KDECODE_WORD];
    char form[KDECODE_WORD];
    char codes_from[KDECODE_WORD];
} KdecodeColumn;

// An oracle read: the type of its row, its columns in their order, and every code it gives
typedef struct
{
    char type[KDECODE_WORD];
    KdecodeColumn column[TABLE_ROW_COLUMNS];
    unsigned int columns;
    KdecodeCode code[KDECODE_CODES_MAX];
    unsigned int codes;
} KdecodeOracle;

// A blob of the run, its sequence and its name where it is in the mapped run
typedef struct
{
    unsigned long long sequence;
    const char *name;
    unsigned int name_length;
} KdecodeBlob;

// A text of the run or of a k-file of it. It holds the key of the file, 0 for the table of texts of the run, and its
// number. Then its bytes where they are in the mapped run, and their count
typedef struct
{
    unsigned long long file;
    unsigned long long number;
    const unsigned char *bytes;
    unsigned long long length;
} KdecodeText;

// A k-file of a table, its key and the four bytes of its type
typedef struct
{
    unsigned long long key;
    char type[5];
} KdecodeFile;

// A row of the table read, its key and its words where they are in the mapped run and their count
typedef struct
{
    unsigned long long key;
    const unsigned char *words_at;
    embed_word words;
} KdecodeRow;

// An oracle that the run holds, the latest blob of its name. It holds its name and its bytes where they are in the
// mapped run, and their counts
typedef struct
{
    const char *name;
    unsigned int name_length;
    const unsigned char *bytes;
    unsigned long long size;
} KdecodeContent;

// What one walk of the blobs of a run keeps, each where it is in the mapped run:
//
// - the table requested, its range of keys and the max rows
// - the sequence and name of every blob, the texts of the run, and the texts and heads of the k-files of the table
// - the rows of the range
// - the oracles that the run holds
//
// and 1 in `failed` where the run holds more than a walk keeps
typedef struct
{
    const char *table;
    unsigned long long from;
    unsigned long long to;
    unsigned long long max;
    KdecodeBlob *blob;
    embed_word blobs;
    KdecodeText *text;
    embed_word texts;
    KdecodeFile *file;
    embed_word files;
    KdecodeRow *row;
    embed_word rows;
    KdecodeContent *contents;
    embed_word content_count;
    int failed;
} KdecodeRun;

static void kdecode_displayed_passed(int whole);
static void kdecode_failure_passed(void);
static void kdecode_decimal_displayed(unsigned long long number);
static void kdecode_line_ended(void);
static int kdecode_records_each(const unsigned char *bytes, unsigned long long size,
                                void (*each)(void *context, const char *name, unsigned int name_length,
                                             unsigned long long time, const unsigned char *blob,
                                             unsigned long long blob_size),
                                void *context);
static void kdecode_records(const KrepFile *file, int raw, unsigned int from, unsigned int count);
static int kdecode_number(const char *word, unsigned long long *value);
static void kdecode_oracle_free(KdecodeOracle *oracle);
static const char *kdecode_code_named(const KdecodeOracle *oracle, const char *family, unsigned long long value);
static int kdecode_family_given(const KdecodeOracle *oracle, const char *family);
static void kdecode_blob(void *context, const char *name, unsigned int name_length, unsigned long long sequence,
                         const unsigned char *bytes, unsigned long long size);
static int kdecode_oracle_read(const KdecodeRun *run, const char *path, KdecodeOracle *oracle, int codes_only);
static int kdecode_table(const char *path, const char *table, int raw, unsigned long long from, unsigned long long to,
                         unsigned long long max);
// every blob of the run at `path` named `name`, each written whole after a line of its sequence, its name and its size.
// A NUL byte shows as a space. The latest alone where `latest` is 1. The return is 1, or 0 where the read of the run
// failed
static int kdecode_blobs(const char *path, const char *name, int latest);
// whether the `size` bytes at `bytes` are the records of a run whole, as a .qry stores them with no head of its own.
// The return is 1, or 0 where they are none, or not records to their last byte
static int kdecode_run_whole(const unsigned char *bytes, unsigned long long size);

// the folders of the k-files' oracles, each `<type>/<type>.oracle.tsv` in one of them, from the top of the tree
static const char *const s_kfile_oracles[] = {"includes/file_defs", "deps/base/includes/file_defs"};

static KqrRecord s_record;

static KrepFile s_file;

static VerbaLinea s_displayed;

// The pool of the program. A k-file keeps one place for each record and one span for each text. Its bytes stay where
// the run or the map holds them. The places of the record of a part pass the default pool
unsigned long long program_pool_bytes(int count, char **words)
{
    (void)count;
    (void)words;
    return 1ULL << 28u;
}

int program_main(int count, char **words)
{
    int raw = 0;
    unsigned long long from = 0ULL;
    unsigned long long to = ~0ULL;
    unsigned long long slice = 0ULL;
    const char *table = EMBED_NULL;
    const char *blob = EMBED_NULL;
    int latest = 0;
    int given = 1;
    while ((given < count) && (EMBED_CALL(cellul.starts, CatenaFinitaCfg, .src = words[given],
                                          .cap = PLATFORM_TEXT_TO_TERMINATOR, .other = "--", .ci = EMBED_FALSE)))
    {
        if (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = words[given], .cap = PLATFORM_TEXT_TO_TERMINATOR,
                       .other = "--raw", .ci = EMBED_FALSE))
        {
            raw = 1;
            given += 1;
        }
        else if ((EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = words[given], .cap = PLATFORM_TEXT_TO_TERMINATOR,
                             .other = "--from", .ci = EMBED_FALSE)) &&
                 ((given + 1) < count) && kdecode_number(words[given + 1], &from))
        {
            given += 2;
        }
        else if ((EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = words[given], .cap = PLATFORM_TEXT_TO_TERMINATOR,
                             .other = "--to", .ci = EMBED_FALSE)) &&
                 ((given + 1) < count) && kdecode_number(words[given + 1], &to))
        {
            given += 2;
        }
        else if ((EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = words[given], .cap = PLATFORM_TEXT_TO_TERMINATOR,
                             .other = "--count", .ci = EMBED_FALSE)) &&
                 ((given + 1) < count) && kdecode_number(words[given + 1], &slice))
        {
            given += 2;
        }
        else if ((EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = words[given], .cap = PLATFORM_TEXT_TO_TERMINATOR,
                             .other = "--table", .ci = EMBED_FALSE)) &&
                 ((given + 1) < count))
        {
            table = words[given + 1];
            given += 2;
        }
        else if ((EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = words[given], .cap = PLATFORM_TEXT_TO_TERMINATOR,
                             .other = "--blob", .ci = EMBED_FALSE)) &&
                 ((given + 1) < count))
        {
            blob = words[given + 1];
            given += 2;
        }
        else if (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = words[given], .cap = PLATFORM_TEXT_TO_TERMINATOR,
                            .other = "--latest", .ci = EMBED_FALSE))
        {
            latest = 1;
            given += 1;
        }
        else
        {
            break;
        }
    }
    if (given >= count)
    {
        mmgr_line_put(&s_displayed,
                      "orior_kdecode [--raw] [--from <record>] [--count <records>] <file>...\n"
                      "orior_kdecode [--raw] [--from <key>] [--to <key>] [--count <rows>] --table <table> "
                      "<run.qry>...\n"
                      "orior_kdecode [--latest] --blob <name> <run.qry>...\n");
        kdecode_failure_passed();
        qry_member_settled();
        return 2;
    }
    // an unsigned int counts the records of a k-file, and a record past what it counts is past every record
    const unsigned int record_from = (from > 0xffffffffULL) ? 0xffffffffu : (unsigned int)from;
    const unsigned int record_slice = (slice > 0xffffffffULL) ? 0u : (unsigned int)slice;
    int read = 1;
    for (; given < count; given += 1)
    {
        const unsigned char *bytes = EMBED_NULL;
        unsigned long long size = 0ULL;
        if (blob != EMBED_NULL)
        {
            read = kdecode_blobs(words[given], blob, latest) && read;
            continue;
        }
        if (table != EMBED_NULL)
        {
            read = kdecode_table(words[given], table, raw, from, to, slice) && read;
            continue;
        }
        // In a run, the file is as the run stores it. With no run, the call maps the disk's file and does not copy it.
        // A run given whole can be larger than the pool of the program
        const int mapped = (qry_member_run() == EMBED_NULL);
        if (mapped)
        {
            bytes = platform_file_mapped(words[given], &size);
        }
        const int found = mapped ? (bytes != EMBED_NULL) : qry_member_file_blob(words[given], &bytes, &size);
        const int k_file = found && (size >= KREP_HEAD_BYTES) &&
                           (EMBED_CALL(memor.cmp, MemoriaCfg, .src = bytes, .other = KREP_MAGIC, .bytes = 8u) == 0);
        char type[4];
        if (k_file)
        {
            EMBED_CALL(memor.cpy, MemoriaCfg, .dst = type, .src = bytes + 8u, .bytes = 4u);
        }
        const int ran = !k_file && found && kdecode_run_whole(bytes, size);
        if (mapped && (bytes != EMBED_NULL))
        {
            platform_file_unmapped(bytes, size);
        }
        if (!k_file)
        {
            kdecode_displayed_passed(1);
            mmgr_line_put(&s_displayed, "orior_kdecode: ");
            mmgr_line_put(&s_displayed, words[given]);
            mmgr_line_put(&s_displayed, ran ? " is a run: name its table with --table\n" : " is no k-file\n");
            kdecode_failure_passed();
            read = 0;
            continue;
        }
        char error[1400];
        if (!raw && (EMBED_CALL(memor.cmp, MemoriaCfg, .src = type, .other = KQR_TYPE, .bytes = 4u) == 0))
        {
            if (!kqr_read(&s_record, words[given], "-", error, EMBED_SIZEOF(error)))
            {
                kdecode_displayed_passed(1);
                mmgr_line_put(&s_displayed, "orior_kdecode: ");
                mmgr_line_put(&s_displayed, error);
                mmgr_line_ch(&s_displayed, '\n');
                kdecode_failure_passed();
                read = 0;
                continue;
            }
            // The decoder passes the text before the record first. Then it renders the record one slice of records at
            // a time, and passes the text where it holds past half its room. A text of R that is longer than that
            // half is a failure
            kdecode_displayed_passed(1);
            const unsigned int records = s_record.file.records;
            const unsigned int past = (record_from >= records)
                                          ? record_from
                                          : (((record_slice == 0u) || (record_slice > (records - record_from)))
                                                 ? records
                                                 : (record_from + record_slice));
            int whole = 1;
            for (unsigned int at = record_from; whole && (at < past); at += KDECODE_RECORDS_SLICE)
            {
                const unsigned int slice_records =
                    ((past - at) < KDECODE_RECORDS_SLICE) ? (past - at) : KDECODE_RECORDS_SLICE;
                s_displayed.at = kqr_text_sliced(&s_record, s_displayed.out, s_displayed.capacity, s_displayed.at, 1,
                                                 at, slice_records);
                whole = mmgr_line_ok(&s_displayed);
                kdecode_displayed_passed(0);
            }
            kdecode_displayed_passed(1);
            kqr_free(&s_record);
            if (!whole)
            {
                mmgr_line_put(&s_displayed, "orior_kdecode: ");
                mmgr_line_put(&s_displayed, words[given]);
                mmgr_line_put(&s_displayed, ": a text of the record is longer than the room of the decoder's text\n");
                kdecode_failure_passed();
                read = 0;
            }
            continue;
        }
        if (krep_read(&s_file, words[given], type, error, EMBED_SIZEOF(error)) != 1)
        {
            kdecode_displayed_passed(1);
            mmgr_line_put(&s_displayed, "orior_kdecode: ");
            mmgr_line_put(&s_displayed, error);
            mmgr_line_ch(&s_displayed, '\n');
            kdecode_failure_passed();
            read = 0;
            continue;
        }
        kdecode_records(&s_file, raw, record_from, record_slice);
        krep_free(&s_file);
    }
    kdecode_displayed_passed(1);
    qry_member_settled();
    return read ? 0 : 1;
}

// What the run reads. It reads the text passed to the run, the records, and the numbers and fields of a
// row. It parses and empties an oracle, names a code and gives its family, and keeps the blobs of a run where they are.
// Last, it reads the oracle from the run.

static char s_displayed_bytes[QRY_WRITER_RING_BYTES / 2ULL];
static VerbaLinea s_displayed = {.out = s_displayed_bytes, .capacity = EMBED_SIZEOF(s_displayed_bytes), .at = 0ULL};

// what s_displayed holds, passed on and emptied. It goes to the run as KDECODE_DISPLAYED where this process is a member
// of one. Where it is a member of none, it goes to the standard error where `failure` is 1, and to the standard output
// where 0
static void kdecode_displayed_given(int failure)
{
    if (mmgr_line_ok(&s_displayed) && (s_displayed.at != 0ULL))
    {
        if (qry_member_run() != EMBED_NULL)
        {
            qry_member_append(KDECODE_DISPLAYED, s_displayed.out, s_displayed.at, QRY_ORDINARY);
        }
        else
        {
            // a failure goes to the error stream, and the rows go to the line of the output stream
            if (failure != 0)
            {
                platform_terminal_write(1, s_displayed.out, (unsigned long long)s_displayed.at);
            }
            else
            {
                (void)platform_line_out_put(s_displayed.out, (unsigned long long)s_displayed.at);
            }
        }
    }
    s_displayed.at = 0ULL;
}

static void kdecode_displayed_passed(int whole)
{
    if (!whole && (s_displayed.at < (s_displayed.capacity / 2ULL)))
    {
        return;
    }
    kdecode_displayed_given(0);
}

static void kdecode_failure_passed(void)
{
    kdecode_displayed_given(1);
}

// the text of the number `number` of `file` put into s_displayed, 1024 bytes at a time. 1, or 0 where the file gives
// no such text
static int kdecode_text_put(const KrepFile *file, unsigned long long number)
{
    char piece[1024];
    unsigned long long offset = 0ULL;
    unsigned long long length = krep_text_copied(file, number, 0ULL, piece, EMBED_SIZEOF(piece));
    const int given = (length != KREP_TEXT_NONE);
    while ((length != KREP_TEXT_NONE) && (offset < length))
    {
        const unsigned long long taken =
            ((length - offset) < EMBED_SIZEOF(piece)) ? (length - offset) : EMBED_SIZEOF(piece);
        mmgr_line_put_n(&s_displayed, piece, taken);
        offset += taken;
        length = (offset < length) ? krep_text_copied(file, number, offset, piece, EMBED_SIZEOF(piece)) : length;
    }
    return given;
}

// The records of `file` from `from`, `count` of them, or every one past it where `count` is 0, one line each. Where
// `raw`, each line is its code and its numbers in hex. Where not, the call names each who. It gives every other record
// with its code, its numbers, and after it the texts that it names by number. One walk reads the records, and their
// words pass through one cell of the temporary tier, which holds the longest
static void kdecode_records(const KrepFile *file, int raw, unsigned int from, unsigned int count)
{
    const unsigned int past =
        (from >= file->records)
            ? from
            : (((count == 0u) || (count > (file->records - from))) ? file->records : (from + count));
    unsigned long long *const words = (unsigned long long *)platform_cell_taken(
        ((unsigned long long)file->word_most + 1u) * EMBED_SIZEOF(unsigned long long), platform_place_g_program_owner,
        PLATFORM_TIER_TEMPORARY);
    KrepRecord read;
    const KrepRecord *const record = &read;
    KrepWalk walk;
    krep_walk_begun(file, from, &walk);
    for (unsigned int at = from;
         (words != EMBED_NULL) && (at < past) && krep_walk_read(file, &walk, &read, words, file->word_most); at += 1u)
    {
        if (!raw && (record->code == KREP_RECORD_WHO) && (record->count == 2u))
        {
            char code[WHO_CODE_CHARACTERS + 1u];
            char named[KDECODE_NAMED];
            const Who who = who_of_words(record->word);
            who_code(who, code, EMBED_SIZEOF(code));
            mmgr_line_put(&s_displayed, "who ");
            mmgr_line_put(&s_displayed, code);
            mmgr_line_ch(&s_displayed, ' ');
            mmgr_line_put(&s_displayed, who_named(who, named, EMBED_SIZEOF(named)) ? named : "");
            mmgr_line_ch(&s_displayed, '\n');
            kdecode_displayed_passed(0);
            continue;
        }
        mmgr_line_hex(&s_displayed, record->code, 0u);
        for (unsigned int place = 0u; place < record->count; place += 1u)
        {
            mmgr_line_ch(&s_displayed, ' ');
            mmgr_line_hex(&s_displayed, record->word[place], 0u);
        }
        for (unsigned int place = 0u; !raw && (record->code != KREP_RECORD_WHO) && (place < record->count); place += 1u)
        {
            const unsigned long long number = record->word[place];
            if ((number != 0ULL) && (krep_text_copied(file, number, 0ULL, EMBED_NULL, 0ULL) != KREP_TEXT_NONE))
            {
                mmgr_line_put(&s_displayed, " [");
                mmgr_line_hex(&s_displayed, number, 0u);
                mmgr_line_ch(&s_displayed, ' ');
                (void)kdecode_text_put(file, number);
                mmgr_line_ch(&s_displayed, ']');
            }
        }
        mmgr_line_ch(&s_displayed, '\n');
        kdecode_displayed_passed(0);
    }
    platform_cell_released(words, platform_place_g_program_owner);
}

// the number the word `word` writes into `value`: 1, or 0 where it is not one written plain in decimal
static int kdecode_number(const char *word, unsigned long long *value)
{
    const char *at = word;
    return line_number(&at, 0, value) && (*at == '\0');
}

// `field` of the line `line`, its fields apart by tabs, copied into `word`, which has room for `room`, cut to it: 1, or
// 0 where the line has no such field
static int kdecode_field(const char *line, unsigned int field, char *word, embed_word room)
{
    const char *at = line;
    for (unsigned int passed = 0u; passed < field; passed += 1u)
    {
        at = EMBED_CALL(cellul.chr, CatenaFinitaCfg, .src = at, .cap = PLATFORM_TEXT_TO_TERMINATOR, .byte = '\t');
        if (at == EMBED_NULL)
        {
            return 0;
        }
        at += 1;
    }
    const embed_word length =
        EMBED_CALL(cellul.span_not, CatenaFinitaCfg, .src = at, .cap = PLATFORM_TEXT_TO_TERMINATOR, .other = "\t\r\n");
    VerbaLinea copied = mmgr_line_over(word, room);
    mmgr_line_put_max(&copied, at, (length < room) ? length : (room - 1u));
    mmgr_line_finish(&copied);
    return 1;
}

// the oracle `bytes` contain, `size` of them, read into `oracle`: its codes, and where `codes_only` is 0 its row's type
// and its columns too
static void kdecode_oracle_parsed(const unsigned char *bytes, unsigned long long size, KdecodeOracle *oracle,
                                  int codes_only)
{
    static char s_line[KDECODE_LINE];
    unsigned long long at = 0ULL;
    while (line_read(bytes, size, &at, s_line, EMBED_SIZEOF(s_line)))
    {
        char where[KDECODE_WORD];
        char type[KDECODE_WORD];
        char code[KDECODE_WORD];
        char form[KDECODE_WORD];
        if (!kdecode_field(s_line, 0u, where, EMBED_SIZEOF(where)) ||
            !kdecode_field(s_line, 2u, type, EMBED_SIZEOF(type)) ||
            !kdecode_field(s_line, 3u, code, EMBED_SIZEOF(code)) ||
            !kdecode_field(s_line, 4u, form, EMBED_SIZEOF(form)))
        {
            continue;
        }
        if (!codes_only &&
            (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = where, .cap = PLATFORM_TEXT_TO_TERMINATOR, .other = "row",
                        .ci = EMBED_FALSE)) &&
            (oracle->type[0] == '\0'))
        {
            (void)verba_finis.finish(
                &(VerbaFinisCfg){.out = oracle->type,
                                 .cap = EMBED_SIZEOF(oracle->type),
                                 .at = verba_textus.put_clip(&(VerbaTextusCfg){
                                     .out = oracle->type, .cap = EMBED_SIZEOF(oracle->type), .at = 0u, .text = type})});
        }
        if (!codes_only && (EMBED_CALL(cellul.starts, CatenaFinitaCfg, .src = where, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                                       .other = "column ", .ci = EMBED_FALSE)))
        {
            const char *place_at = where + 7;
            unsigned long long place = 0ULL;
            line_number(&place_at, 0, &place);
            if (place < TABLE_ROW_COLUMNS)
            {
                // a column's place is below TABLE_ROW_COLUMNS, which an unsigned int represents
                KdecodeColumn *const column = &oracle->column[place];
                (void)verba_finis.finish(&(VerbaFinisCfg){
                    .out = column->name,
                    .cap = EMBED_SIZEOF(column->name),
                    .at = verba_textus.put_clip(&(VerbaTextusCfg){
                        .out = column->name, .cap = EMBED_SIZEOF(column->name), .at = 0u, .text = type})});
                (void)verba_finis.finish(&(VerbaFinisCfg){
                    .out = column->form,
                    .cap = EMBED_SIZEOF(column->form),
                    .at = verba_textus.put_clip(&(VerbaTextusCfg){
                        .out = column->form, .cap = EMBED_SIZEOF(column->form), .at = 0u, .text = form})});
                const char *const gloss = EMBED_CALL(cellul.chr_last, CatenaFinitaCfg, .src = s_line,
                                                     .cap = PLATFORM_TEXT_TO_TERMINATOR, .byte = '\t');
                const char *const named = (gloss != EMBED_NULL)
                                              ? EMBED_CALL(cellul.find, CatenaFinitaCfg, .src = gloss,
                                                           .cap = PLATFORM_TEXT_TO_TERMINATOR, .other = ".oracle.tsv",
                                                           .other_cap = PLATFORM_TEXT_TO_TERMINATOR, .ci = EMBED_FALSE)
                                              : EMBED_NULL;
                const char *start = named;
                while ((start != EMBED_NULL) && (start > gloss) &&
                       (EMBED_CALL(ascii.in, AsciiCfg, .type = MMGR_ASCII_ALNUM, .byte = (unsigned char)start[-1]) ||
                        (start[-1] == '_')))
                {
                    start -= 1;
                }
                if ((named != EMBED_NULL) && (start < named))
                {
                    // the oracle's name, its stem and .oracle.tsv, is far shorter than its room
                    VerbaLinea codes_from = mmgr_line_over(column->codes_from, EMBED_SIZEOF(column->codes_from));
                    mmgr_line_put_max(&codes_from, start,
                                      (unsigned long long)(named - start) + (EMBED_SIZEOF(".oracle.tsv") - 1u));
                    mmgr_line_finish(&codes_from);
                }
                oracle->columns =
                    ((unsigned int)place >= oracle->columns) ? ((unsigned int)place + 1u) : oracle->columns;
            }
        }
        if ((EMBED_CALL(cellul.starts, CatenaFinitaCfg, .src = code, .cap = PLATFORM_TEXT_TO_TERMINATOR, .other = "0x",
                        .ci = EMBED_FALSE)) &&
            (oracle->codes < KDECODE_CODES_MAX))
        {
            // a family numbered past its name, `record 1`, is the family its name gives
            KdecodeCode *const one = &oracle->code[oracle->codes];
            VerbaLinea family = mmgr_line_over(one->family, EMBED_SIZEOF(one->family));
            mmgr_line_put_max(&family, where,
                              EMBED_CALL(cellul.span_not, CatenaFinitaCfg, .src = where,
                                         .cap = PLATFORM_TEXT_TO_TERMINATOR, .other = " "));
            mmgr_line_finish(&family);
            (void)verba_finis.finish(
                &(VerbaFinisCfg){.out = one->name,
                                 .cap = EMBED_SIZEOF(one->name),
                                 .at = verba_textus.put_clip(&(VerbaTextusCfg){
                                     .out = one->name, .cap = EMBED_SIZEOF(one->name), .at = 0u, .text = type})});
            const char *value_at = code;
            one->value = 0ULL;
            line_number(&value_at, 1, &one->value);
            oracle->codes += 1u;
        }
    }
}

static void kdecode_oracle_free(KdecodeOracle *oracle)
{
    oracle->type[0] = '\0';
    EMBED_CALL(memor.set, MemoriaCfg, .dst = oracle->column, .bytes = EMBED_SIZEOF(oracle->column), .val = 0);
    oracle->columns = 0u;
    oracle->codes = 0u;
}

// the name of the code `value` of the family `family` in `oracle`, or EMBED_NULL where it gives none
static const char *kdecode_code_named(const KdecodeOracle *oracle, const char *family, unsigned long long value)
{
    for (unsigned int at = 0u; at < oracle->codes; at += 1u)
    {
        if ((oracle->code[at].value == value) &&
            (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = oracle->code[at].family, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                        .other = family, .ci = EMBED_FALSE)))
        {
            return oracle->code[at].name;
        }
    }
    return EMBED_NULL;
}

// 1 where `oracle` gives a code of the family `family`
static int kdecode_family_given(const KdecodeOracle *oracle, const char *family)
{
    for (unsigned int at = 0u; at < oracle->codes; at += 1u)
    {
        if (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = oracle->code[at].family, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                       .other = family, .ci = EMBED_FALSE))
        {
            return 1;
        }
    }
    return 0;
}

// the word at `place` of the `size` bytes at `bytes`, the low byte first, its bytes past `size` taken as zeros
static unsigned long long kdecode_word(const unsigned char *bytes, unsigned long long size, unsigned long long place)
{
    // A read of fewer bytes leaves the high bytes zero. A width of 0 reads nothing. A word past the end then never
    // forms an address past the bytes
    const unsigned long long first = place * 8ULL;
    const unsigned long long held = (first < size) ? (size - first) : 0ULL;
    return EMBED_CALL(parva_extremitas.rd, EndianCfg, .src = (held != 0ULL) ? &bytes[first] : bytes,
                      .width = (mmgr_endian_width)((held < 8ULL) ? held : 8ULL));
}

// a text `length` bytes at `bytes` of the file `file` stored under `number`, where it is
static void kdecode_text_stored(KdecodeRun *run, unsigned long long file, unsigned long long number,
                                const unsigned char *bytes, unsigned long long length)
{
    if (run->texts >= KDECODE_RECORDS_MAX)
    {
        run->failed = 1;
        return;
    }
    run->text[run->texts] = (KdecodeText){file, number, bytes, length};
    run->texts += 1u;
}

// 1 where the `name_length` characters at `name` are the text `text`
static int kdecode_name_is(const char *name, unsigned int name_length, const char *text)
{
    return (EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = text, .cap = PLATFORM_TEXT_TO_TERMINATOR) == name_length) &&
           (EMBED_CALL(memor.cmp, MemoriaCfg, .src = name, .other = text, .bytes = name_length) == 0);
}

// an oracle that the run holds, stored as `size` bytes at `bytes` under its name, in place of an earlier blob of the
// name. The blobs come in the order of their sequences, and the call keeps the latest
static void kdecode_content_stored(KdecodeRun *run, const char *name, unsigned int name_length,
                                   const unsigned char *bytes, unsigned long long size)
{
    embed_word place = 0u;
    while ((place < run->content_count) && ((run->contents[place].name_length != name_length) ||
                                            (EMBED_CALL(memor.cmp, MemoriaCfg, .src = run->contents[place].name,
                                                        .other = name, .bytes = name_length) != 0)))
    {
        place += 1u;
    }
    if ((place == run->content_count) && (run->content_count >= KDECODE_CONTENTS_MAX))
    {
        run->failed = 1;
        return;
    }
    run->contents[place] = (KdecodeContent){name, name_length, bytes, size};
    run->content_count += (place == run->content_count) ? 1u : 0u;
}

// one blob of the run, passed by kdecode_table in the order of the sequences. The call records, each where it is in
// the mapped run:
//
// - its sequence and name
// - an oracle, and a text of the table of texts of the run
// - where it is of the table requested, the head and text of a k-file, and a row of the range
static void kdecode_blob(void *context, const char *name, unsigned int name_length, unsigned long long sequence,
                         const unsigned char *bytes, unsigned long long size)
{
    KdecodeRun *const run = (KdecodeRun *)context;
    if (run->failed)
    {
        return;
    }
    if (run->blobs >= KDECODE_RECORDS_MAX)
    {
        run->failed = 1;
        return;
    }
    run->blob[run->blobs] = (KdecodeBlob){sequence, name, name_length};
    run->blobs += 1u;
    const unsigned int suffix = (unsigned int)(EMBED_SIZEOF(".oracle.tsv") - 1u);
    if ((name_length > suffix) && (EMBED_CALL(memor.cmp, MemoriaCfg, .src = name + name_length - suffix,
                                              .other = ".oracle.tsv", .bytes = suffix) == 0))
    {
        kdecode_content_stored(run, name, name_length, bytes, size);
    }
    const unsigned long long words = (size + 7ULL) / 8ULL;
    if (kdecode_name_is(name, name_length, TABLE_TEXTS) && (words >= 4ULL) &&
        (kdecode_word(bytes, size, 3ULL) <= (size - 32ULL)))
    {
        kdecode_text_stored(run, 0ULL, kdecode_word(bytes, size, 2ULL), bytes + 32u, kdecode_word(bytes, size, 3ULL));
    }
    if (!kdecode_name_is(name, name_length, run->table))
    {
        return;
    }
    const unsigned long long change = (words >= 4ULL) ? kdecode_word(bytes, size, 3ULL) : ~0ULL;
    if ((change == KREP_ROW_HEAD) && (words >= 5ULL) && (run->files < KDECODE_FILES_MAX))
    {
        KdecodeFile *const file = &run->file[run->files];
        file->key = sequence;
        for (unsigned int at = 0u; at < 4u; at += 1u)
        {
            // the type's four bytes are the low first in its word
            file->type[at] = (char)((kdecode_word(bytes, size, 4ULL) >> (8u * at)) & 0xffULL);
        }
        file->type[4] = '\0';
        run->files += 1u;
    }
    if ((change == KREP_ROW_TEXT) && (words >= 6ULL) && (kdecode_word(bytes, size, 5ULL) <= (size - 48ULL)))
    {
        kdecode_text_stored(run, kdecode_word(bytes, size, 0ULL), kdecode_word(bytes, size, 4ULL), bytes + 48u,
                            kdecode_word(bytes, size, 5ULL));
    }
    const int ranged =
        (sequence >= run->from) && (sequence <= run->to) && ((run->max == 0ULL) || (run->rows < run->max));
    if (!ranged)
    {
        return;
    }
    if (run->rows >= KDECODE_RECORDS_MAX)
    {
        run->failed = 1;
        return;
    }
    // a row's words are its blob's, which the mapped run contains and an embed_word counts
    run->row[run->rows] = (KdecodeRow){sequence, bytes, (embed_word)words};
    run->rows += 1u;
}

// the oracle at `path` from the top of the tree, read into `oracle` as kdecode_oracle_parsed reads it. It is the
// oracle that the run read stores, the latest blob of its name. Where the run stores none, it is that of the tree, read
// from the top of the tree where orior_kdecode is. The return is 1, or 0 where the call could read neither
static int kdecode_oracle_read(const KdecodeRun *run, const char *path, KdecodeOracle *oracle, int codes_only)
{
    for (embed_word at = 0u; at < run->content_count; at += 1u)
    {
        if (kdecode_name_is(run->contents[at].name, run->contents[at].name_length, path))
        {
            kdecode_oracle_parsed(run->contents[at].bytes, run->contents[at].size, oracle, codes_only);
            return 1;
        }
    }
    // an oracle is far below a mebibyte of lines
    static unsigned char s_oracle[1ULL << 22u];
    const unsigned long long size = qry_member_file_read(path, s_oracle, EMBED_SIZEOF(s_oracle));
    if (size == QRY_MEMBER_UNREAD)
    {
        return 0;
    }
    kdecode_oracle_parsed(s_oracle, size, oracle, codes_only);
    return 1;
}

// A run's records walked in the order the writer wrote them, the run read whole, and its blobs of a name
// written whole

// a blob written whole: a line of its sequence, its name and its size, then its bytes, a NUL as a space, and a newline
static void blob_printed(const char *name, unsigned int name_length, unsigned long long sequence,
                         const unsigned char *bytes, unsigned long long size)
{
    mmgr_line_decimal(&s_displayed, sequence, 0u);
    mmgr_line_ch(&s_displayed, ' ');
    mmgr_line_put_n(&s_displayed, name, name_length);
    kdecode_decimal_displayed(size);
    mmgr_line_ch(&s_displayed, '\n');
    for (unsigned long long at = 0ULL; at < size; at += 1ULL)
    {
        // the call passes the text every 64 KiB at max, far inside the half of its room that it can still take
        if ((at & 0xffffULL) == 0ULL)
        {
            kdecode_displayed_passed(0);
        }
        mmgr_line_ch(&s_displayed, (bytes[at] == 0u) ? ' ' : (char)bytes[at]);
    }
    kdecode_line_ended();
}

// every record of the `size` bytes at `bytes`, a mapped .qry, passed to `each` with `context`. They go in the order
// that the writer wrote them, with its time in place of its place. The return is 1, or 0 where the bytes are not
// records whole
static int kdecode_records_each(const unsigned char *bytes, unsigned long long size,
                                void (*each)(void *context, const char *name, unsigned int name_length,
                                             unsigned long long time, const unsigned char *blob,
                                             unsigned long long blob_size),
                                void *context)
{
    unsigned long long at = 0ULL;
    const QryRecord *record = EMBED_NULL;
    while ((bytes != EMBED_NULL) && qry_record_read(bytes, size, &at, &record))
    {
        each(context, QRY_RECORD_NAME(record), record->name_length, record->time, QRY_RECORD_BLOB(record),
             record->blob_length);
    }
    return (bytes != EMBED_NULL) && (at == size);
}

static void records_passed(void *context, const char *name, unsigned int name_length, unsigned long long time,
                           const unsigned char *blob, unsigned long long blob_size)
{
    (void)context;
    (void)name;
    (void)name_length;
    (void)time;
    (void)blob;
    (void)blob_size;
}

static int kdecode_run_whole(const unsigned char *bytes, unsigned long long size)
{
    return (size > 0ULL) && kdecode_records_each(bytes, size, records_passed, EMBED_NULL);
}

// what the blob walk of kdecode_blobs keeps: the name wanted, and whether the call writes the latest alone. Then that
// blob, where it is in the mapped run
typedef struct
{
    const char *name;
    int latest;
    unsigned long long sequence;
    const unsigned char *bytes;
    unsigned long long size;
} KdecodeBlobs;

static void blobs_each(void *context, const char *name, unsigned int name_length, unsigned long long sequence,
                       const unsigned char *bytes, unsigned long long size)
{
    KdecodeBlobs *const walk = (KdecodeBlobs *)context;
    if ((EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = walk->name, .cap = PLATFORM_TEXT_TO_TERMINATOR) !=
         name_length) ||
        (EMBED_CALL(memor.cmp, MemoriaCfg, .src = name, .other = walk->name, .bytes = name_length) != 0))
    {
        return;
    }
    if (!walk->latest)
    {
        blob_printed(name, name_length, sequence, bytes, size);
        return;
    }
    walk->bytes = bytes;
    walk->size = size;
    walk->sequence = sequence;
}

static int kdecode_blobs(const char *path, const char *name, int latest)
{
    KdecodeBlobs walk = {name, latest, 0ULL, EMBED_NULL, 0ULL};
    unsigned long long size = 0ULL;
    const unsigned char *const bytes = platform_file_mapped(path, &size);
    const int read = kdecode_records_each(bytes, size, blobs_each, &walk);
    if (!read)
    {
        kdecode_displayed_passed(1);
        mmgr_line_put(&s_displayed, "orior_kdecode: the run could not be read whole\n");
        kdecode_failure_passed();
    }
    if (read && latest && (walk.bytes != EMBED_NULL))
    {
        blob_printed(
            name,
            (unsigned int)EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = name, .cap = PLATFORM_TEXT_TO_TERMINATOR),
            walk.sequence, walk.bytes, walk.size);
    }
    if (bytes != EMBED_NULL)
    {
        platform_file_unmapped(bytes, size);
    }
    return read;
}

// What the run writes into the text passed to it. It writes a row's word, a key named, a text, a who and a
// column. Also the columns of a table, the format oracle, a change, and the table.

// the word at `place` of the retained row `row`
static unsigned long long kdecode_row_word(const KdecodeRow *row, embed_word place)
{
    unsigned long long word = 0ULL;
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = &word, .src = row->words_at + (place * 8u), .bytes = 8u);
    return word;
}

// the blob whose sequence is `key`, or EMBED_NULL where the run holds none. The blobs are in the order of their
// sequences, and a search halves them
static const KdecodeBlob *kdecode_key_named(const KdecodeRun *run, unsigned long long key)
{
    embed_word low = 0u;
    embed_word high = run->blobs;
    while (low < high)
    {
        const embed_word middle = low + ((high - low) / 2u);
        if (run->blob[middle].sequence < key)
        {
            low = middle + 1u;
        }
        else
        {
            high = middle;
        }
    }
    return ((low < run->blobs) && (run->blob[low].sequence == key)) ? &run->blob[low] : EMBED_NULL;
}

// the text of the file `file` numbered `number`, its length in `length`, or EMBED_NULL where the run contains none
static const char *kdecode_text(const KdecodeRun *run, unsigned long long file, unsigned long long number,
                                unsigned long long *length)
{
    for (embed_word at = 0u; at < run->texts; at += 1u)
    {
        if ((run->text[at].file == file) && (run->text[at].number == number))
        {
            *length = run->text[at].length;
            return (const char *)run->text[at].bytes;
        }
    }
    return EMBED_NULL;
}

// ` <number>` in hex
static void kdecode_hex_displayed(unsigned long long number)
{
    mmgr_line_ch(&s_displayed, ' ');
    mmgr_line_hex(&s_displayed, number, 0u);
}

// ` <number>` in decimal
static void kdecode_decimal_displayed(unsigned long long number)
{
    mmgr_line_ch(&s_displayed, ' ');
    mmgr_line_decimal(&s_displayed, number, 0u);
}

// ` [<number> <text>]` of the `length` bytes of `text` numbered `number`
static void kdecode_numbered_displayed(unsigned long long number, const char *text, unsigned long long length)
{
    mmgr_line_put(&s_displayed, " [");
    mmgr_line_hex(&s_displayed, number, 0u);
    mmgr_line_ch(&s_displayed, ' ');
    mmgr_line_put_n(&s_displayed, text, length);
    mmgr_line_ch(&s_displayed, ']');
}

// a line ended, and the text passed where it contains past half its room
static void kdecode_line_ended(void)
{
    mmgr_line_ch(&s_displayed, '\n');
    kdecode_displayed_passed(0);
}

// ` [<number> <text>]` of the text `number` of the file `file`, ` -` where the number is 0, and the number alone where
// the run contains no such text
static void kdecode_text_printed(const KdecodeRun *run, unsigned long long file, unsigned long long number)
{
    unsigned long long length = 0ULL;
    const char *const text = (number != 0ULL) ? kdecode_text(run, file, number, &length) : EMBED_NULL;
    if (number == 0ULL)
    {
        mmgr_line_put(&s_displayed, " -");
    }
    else if (text == EMBED_NULL)
    {
        kdecode_hex_displayed(number);
    }
    else
    {
        kdecode_numbered_displayed(number, text, length);
    }
}

// ` who <named>` of the who words `words` carry, nothing where both are 0, a row of no who
static void kdecode_who_printed(const unsigned long long *words)
{
    char named[KDECODE_NAMED];
    if (((words[0] != 0ULL) || (words[1] != 0ULL)) && who_named(who_of_words(words), named, EMBED_SIZEOF(named)))
    {
        mmgr_line_put(&s_displayed, " who ");
        mmgr_line_put(&s_displayed, named);
    }
}

// the column `column` of value `value` written as `oracle` gives it
static void kdecode_column_printed(const KdecodeRun *run, const KdecodeOracle *oracle, const KdecodeColumn *column,
                                   unsigned long long value)
{
    const char *const form = column->form;
    const char *const either =
        EMBED_CALL(cellul.chr, CatenaFinitaCfg, .src = form, .cap = PLATFORM_TEXT_TO_TERMINATOR, .byte = '|');
    char family[KDECODE_WORD] = "";
    if ((form[0] == '<') && (EMBED_CALL(cellul.chr, CatenaFinitaCfg, .src = form, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                                        .byte = '>') != EMBED_NULL))
    {
        // the family is the form's word, between its brackets
        VerbaLinea word = mmgr_line_over(family, EMBED_SIZEOF(family));
        mmgr_line_put_max(&word, form + 1,
                          (unsigned long long)(EMBED_CALL(cellul.chr, CatenaFinitaCfg, .src = form,
                                                          .cap = PLATFORM_TEXT_TO_TERMINATOR, .byte = '>') -
                                               form - 1));
        mmgr_line_finish(&word);
    }
    const char *const named = kdecode_code_named(oracle, family, value);
    if (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = family, .cap = PLATFORM_TEXT_TO_TERMINATOR, .other = "key",
                   .ci = EMBED_FALSE))
    {
        const KdecodeBlob *const blob = kdecode_key_named(run, value);
        kdecode_decimal_displayed(value);
        if (blob != EMBED_NULL)
        {
            mmgr_line_ch(&s_displayed, ':');
            mmgr_line_put_n(&s_displayed, blob->name, blob->name_length);
        }
    }
    else if (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = family, .cap = PLATFORM_TEXT_TO_TERMINATOR, .other = "text",
                        .ci = EMBED_FALSE))
    {
        kdecode_text_printed(run, 0ULL, value);
    }
    else if ((either != EMBED_NULL) && (value <= 1ULL))
    {
        // the first word is for 1 and the second for 0
        mmgr_line_ch(&s_displayed, ' ');
        if (value == 1ULL)
        {
            mmgr_line_put_n(&s_displayed, form, (unsigned long long)(either - form));
        }
        else
        {
            mmgr_line_put(&s_displayed, either + 1);
        }
    }
    else if (named != EMBED_NULL)
    {
        mmgr_line_ch(&s_displayed, ' ');
        mmgr_line_put(&s_displayed, named);
    }
    else if (kdecode_family_given(oracle, family) ||
             (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = family, .cap = PLATFORM_TEXT_TO_TERMINATOR, .other = "hash",
                         .ci = EMBED_FALSE)) ||
             (either != EMBED_NULL))
    {
        kdecode_hex_displayed(value);
    }
    else
    {
        kdecode_decimal_displayed(value);
    }
}

// the row `row` of a table with an oracle, the two words of its who and then its columns, decoded. That is its key,
// the type of the row, each column, any word past the columns of the oracle in hex, and its who named
static void kdecode_columns_printed(const KdecodeRun *run, const KdecodeOracle *oracle, const KdecodeRow *row)
{
    unsigned long long who[2] = {0ULL, 0ULL};
    for (embed_word at = 0u; (at < 2u) && (at < row->words); at += 1u)
    {
        who[at] = kdecode_row_word(row, at);
    }
    mmgr_line_decimal(&s_displayed, row->key, 0u);
    mmgr_line_ch(&s_displayed, ' ');
    mmgr_line_put(&s_displayed, oracle->type);
    for (embed_word at = 2u; at < row->words; at += 1u)
    {
        const embed_word place = at - 2u;
        const unsigned long long value = kdecode_row_word(row, at);
        if ((place < oracle->columns) && (oracle->column[place].form[0] != '\0'))
        {
            kdecode_column_printed(run, oracle, &oracle->column[place], value);
        }
        else
        {
            kdecode_hex_displayed(value);
        }
    }
    kdecode_who_printed(who);
    kdecode_line_ended();
}

// the oracle of the type of the file `key` of the table, read into `oracle` once for each file. It is the own oracle
// of the type, whose folder and stem are the characters of the type in lower case
static const KdecodeOracle *kdecode_format_oracle(const KdecodeRun *run, unsigned long long key, KdecodeOracle *oracle,
                                                  unsigned long long *read_for)
{
    if (*read_for == key)
    {
        return oracle;
    }
    kdecode_oracle_free(oracle);
    *read_for = key;
    for (embed_word at = 0u; at < run->files; at += 1u)
    {
        if (run->file[at].key != key)
        {
            continue;
        }
        char stem[5];
        embed_word length = 0u;
        while ((length < 4u) && (run->file[at].type[length] != '\0'))
        {
            stem[length] = (char)EMBED_CALL(ascii.lower, AsciiCfg, .byte = (unsigned char)run->file[at].type[length]);
            length += 1u;
        }
        stem[length] = '\0';
        int read = 0;
        for (embed_word from = 0u; !read && (from < (EMBED_SIZEOF(s_kfile_oracles) / EMBED_SIZEOF(s_kfile_oracles[0])));
             from += 1u)
        {
            char path[256];
            VerbaLinea oracle_path = mmgr_line_over(path, EMBED_SIZEOF(path));
            mmgr_line_put(&oracle_path, s_kfile_oracles[from]);
            mmgr_line_ch(&oracle_path, '/');
            mmgr_line_put(&oracle_path, stem);
            mmgr_line_ch(&oracle_path, '/');
            mmgr_line_put(&oracle_path, stem);
            mmgr_line_put(&oracle_path, ".oracle.tsv");
            mmgr_line_finish(&oracle_path);
            read = kdecode_oracle_read(run, path, oracle, 1);
        }
    }
    return oracle;
}

// the row `row` of the table of a k-file, decoded:
//
// - its key, and its change as `rows` names it
// - the key of the file, and the numbers that the change gives
// - the code of a put record, named by the oracle of its format
// - the texts of the file that a record names, and its who
static void kdecode_change_printed(const KdecodeRun *run, const KdecodeOracle *rows, const KdecodeRow *row,
                                   KdecodeOracle *format, unsigned long long *format_for)
{
    if (row->words < 4u)
    {
        mmgr_line_decimal(&s_displayed, row->key, 0u);
        for (embed_word at = 0u; at < row->words; at += 1u)
        {
            kdecode_hex_displayed(kdecode_row_word(row, at));
        }
        kdecode_line_ended();
        return;
    }
    const unsigned long long change = kdecode_row_word(row, 3u);
    const unsigned long long file = (change == KREP_ROW_HEAD) ? row->key : kdecode_row_word(row, 0u);
    const unsigned long long who[2] = {kdecode_row_word(row, 1u), kdecode_row_word(row, 2u)};
    const char *const named = kdecode_code_named(rows, "row", change);
    mmgr_line_decimal(&s_displayed, row->key, 0u);
    if (named != EMBED_NULL)
    {
        mmgr_line_ch(&s_displayed, ' ');
        mmgr_line_put(&s_displayed, named);
    }
    else
    {
        kdecode_hex_displayed(change);
    }
    if ((change == KREP_ROW_HEAD) && (row->words >= 7u))
    {
        const unsigned long long type = kdecode_row_word(row, 4u);
        const unsigned long long length = kdecode_row_word(row, 6u);
        const unsigned long long room = (row->words - 7u) * 8u;
        char characters[5] = "";
        for (unsigned int at = 0u; (at < 4u) && (((type >> (8u * at)) & 0xffULL) != 0ULL); at += 1u)
        {
            // the type's four bytes are the low first in its word, its zeros past its characters
            characters[at] = (char)((type >> (8u * at)) & 0xffULL);
        }
        // the name is at max its row's bytes
        mmgr_line_ch(&s_displayed, ' ');
        mmgr_line_put(&s_displayed, characters);
        kdecode_decimal_displayed(kdecode_row_word(row, 5u));
        mmgr_line_ch(&s_displayed, ' ');
        mmgr_line_put_n(&s_displayed, (const char *)(row->words_at + 56u), (length <= room) ? length : room);
    }
    else if ((change == KREP_ROW_TEXT) && (row->words >= 5u))
    {
        kdecode_decimal_displayed(file);
        kdecode_text_printed(run, file, kdecode_row_word(row, 4u));
    }
    else
    {
        kdecode_decimal_displayed(file);
        // a put gives its place, its code and its count; a set its place and its count; a drop its place
        const embed_word opening = (change == KREP_ROW_PUT) ? 7u : ((change == KREP_ROW_SET) ? 6u : 5u);
        for (embed_word at = 4u; (at < opening) && (at < row->words); at += 1u)
        {
            const unsigned long long value = kdecode_row_word(row, at);
            const KdecodeOracle *const type = ((change == KREP_ROW_PUT) && (at == 5u))
                                                  ? kdecode_format_oracle(run, file, format, format_for)
                                                  : EMBED_NULL;
            const char *const code = (type != EMBED_NULL) ? kdecode_code_named(type, "record", value) : EMBED_NULL;
            if (code != EMBED_NULL)
            {
                mmgr_line_ch(&s_displayed, ' ');
                mmgr_line_put(&s_displayed, code);
            }
            else
            {
                kdecode_hex_displayed(value);
            }
        }
        for (embed_word at = opening; at < row->words; at += 1u)
        {
            kdecode_hex_displayed(kdecode_row_word(row, at));
        }
        for (embed_word at = opening; at < row->words; at += 1u)
        {
            unsigned long long length = 0ULL;
            const unsigned long long number = kdecode_row_word(row, at);
            const char *const text = (number != 0ULL) ? kdecode_text(run, file, number, &length) : EMBED_NULL;
            if (text != EMBED_NULL)
            {
                kdecode_numbered_displayed(number, text, length);
            }
        }
    }
    kdecode_who_printed(who);
    kdecode_line_ended();
}

// the table `table` of the run at `path` from `from` through `to`, `max` rows of it or every one where `max` is 0, raw
// or decoded. The return is 1, or 0 where the read of the run failed
static int kdecode_table(const char *path, const char *table, int raw, unsigned long long from, unsigned long long to,
                         unsigned long long max)
{
    static KdecodeBlob s_blobs[KDECODE_RECORDS_MAX];
    static KdecodeText s_texts[KDECODE_RECORDS_MAX];
    static KdecodeFile s_files[KDECODE_FILES_MAX];
    static KdecodeRow s_rows[KDECODE_RECORDS_MAX];
    static KdecodeContent s_contents[KDECODE_CONTENTS_MAX];
    KdecodeRun run = {table, from, to, max, s_blobs, 0u, s_texts, 0u, s_files, 0u, s_rows, 0u, s_contents, 0u, 0};
    unsigned long long size = 0ULL;
    const unsigned char *const bytes = platform_file_mapped(path, &size);
    const int read = kdecode_records_each(bytes, size, kdecode_blob, &run);
    if (!read || run.failed)
    {
        kdecode_displayed_passed(1);
        mmgr_line_put(&s_displayed, run.failed ? "orior_kdecode: the run contains more than a walk retains\n"
                                               : "orior_kdecode: the run could not be read whole\n");
        kdecode_failure_passed();
    }
    static KdecodeOracle s_oracle;
    static KdecodeOracle s_format;
    kdecode_oracle_free(&s_oracle);
    kdecode_oracle_free(&s_format);
    unsigned long long format_for = 0ULL;
    char oracle_path[256];
    VerbaLinea oracle_line = mmgr_line_over(oracle_path, EMBED_SIZEOF(oracle_path));
    mmgr_line_put(&oracle_line, KDECODE_ORACLES);
    mmgr_line_ch(&oracle_line, '/');
    mmgr_line_put(&oracle_line, table);
    mmgr_line_put(&oracle_line, ".oracle.tsv");
    mmgr_line_finish(&oracle_line);
    const int texts = (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = table, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                                  .other = TABLE_TEXTS, .ci = EMBED_FALSE));
    const int columned =
        !raw && !texts && kdecode_oracle_read(&run, oracle_path, &s_oracle, 0) && (s_oracle.columns != 0u);
    for (unsigned int at = 0u; columned && (at < s_oracle.columns); at += 1u)
    {
        char from_path[256];
        const char *const named = s_oracle.column[at].codes_from;
        if (named[0] != '\0')
        {
            VerbaLinea from_line = mmgr_line_over(from_path, EMBED_SIZEOF(from_path));
            mmgr_line_put(&from_line, KDECODE_ORACLES);
            mmgr_line_ch(&from_line, '/');
            mmgr_line_put(&from_line, named);
            if (mmgr_line_finish(&from_line) != 0ULL)
            {
                kdecode_oracle_read(&run, from_path, &s_oracle, 1);
            }
        }
    }
    // a table with no oracle belongs to a k-file where the run holds a head of it. The call gives it raw where the run
    // holds none
    const int changed = !raw && !texts && !columned && (run.files != 0u);
    if (changed)
    {
        kdecode_oracle_free(&s_oracle);
        kdecode_oracle_read(&run, KDECODE_KFILE_ROWS, &s_oracle, 1);
    }
    const int bare = raw || (!texts && !columned && !changed);
    for (embed_word at = 0u; read && !run.failed && (at < run.rows); at += 1u)
    {
        const KdecodeRow *const row = &run.row[at];
        if (bare || (texts && (row->words < 4u)))
        {
            mmgr_line_hex(&s_displayed, row->key, 0u);
            for (embed_word place = 0u; place < row->words; place += 1u)
            {
                kdecode_hex_displayed(kdecode_row_word(row, place));
            }
            kdecode_line_ended();
        }
        else if (texts)
        {
            mmgr_line_decimal(&s_displayed, row->key, 0u);
            mmgr_line_put(&s_displayed, " text");
            kdecode_text_printed(&run, 0ULL, kdecode_row_word(row, 2u));
            kdecode_line_ended();
        }
        else if (columned)
        {
            kdecode_columns_printed(&run, &s_oracle, row);
        }
        else
        {
            kdecode_change_printed(&run, &s_oracle, row, &s_format, &format_for);
        }
    }
    if (bytes != EMBED_NULL)
    {
        platform_file_unmapped(bytes, size);
    }
    return read && !run.failed;
}
