// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// rules.h: the read of a reddo ruleset, a `.rrs` file. A ruleset maps the file of another program to the skeleton of
// reddo2d. The import and the export of that file both read it. Thus no source of C holds a member, a sign or a
// default of that program. Each version of a file format has a ruleset of its own.
//
// The first line is `rrs 1`. A line that begins with `#` is a comment. Each other line is a statement of these:
// - `ruleset <name>` and `version <version>`, before the first record.
// - `record <name>` with `at <member>`, `or <member>` and `type <word>`, each where the record has one.
// - `row <member> <key> <kind>` with `negate true`, `default <value>`, `from <member>`, `or <member>`, `always true`
//   and `given true`.
// - `list <member> <key>` with `negate odd` and `scale <number>`.
// - A row, a list and a field take `nonessential true` for a value that only the editor of the other program reads.
// - `timeline <member> <verb>` with `curves <count>`. The rows after it are the rows of its keys.
// - `curve <member> <form>` for the curve of a key, of the form `absolute` or `share`.
// - `nop <key>` for a thing that changes no picture, and `err <key>` for a thing that the file cannot hold.
// - `skip <member>` for a member that changes nothing, and `refuse <member>` for one that reddo2d does not hold.
//
// A format with a binary has its bytes in records of the name `bytes`, and `at` is then the name of the record whose
// bytes they are. The statements of such a record are these, and the ruleset of Spine 4.3 gives what each word means:
// - `field <member> <form>` with `when <bits>`, `with <member>`, `in <record>`, `default <value>`, `first false`,
//   `apart true`, `vertices <number>`, `hull <number>`, `more <number>` and `part <number>`.
// - `flag <member> <bits> <test>`, `code <word> <number>` and `keys <member> <number>`.
//
// A first pass counts the records and the rules. The caller takes one cell at the bytes of those counts, and the lay of
// the cell gives each table its place (rules.c)
#ifndef REDDO2D_RULES_H
#define REDDO2D_RULES_H
#include "../../platform/platform.h"
#include "embed_dispatch_layout.h"
#include "locus_carcerum/locus_carcerum.h"
#include "reddo2d.h"
#include "statement.h"

typedef struct Reddo2dRulesCfg Reddo2dRulesCfg;

// the bytes of a word of a ruleset, its end among them
#define REDDO2D_RULE_BYTES 32u

// the statements that a rule comes from
#define REDDO2D_RULE_ROW 0u
#define REDDO2D_RULE_LIST 1u
#define REDDO2D_RULE_TIMELINE 2u
#define REDDO2D_RULE_NOP 3u
#define REDDO2D_RULE_ERR 4u
#define REDDO2D_RULE_SKIP 5u
#define REDDO2D_RULE_REFUSE 6u
#define REDDO2D_RULE_CURVE 7u
#define REDDO2D_RULE_FIELD 8u
#define REDDO2D_RULE_FLAG 9u
#define REDDO2D_RULE_CODE 10u
#define REDDO2D_RULE_KEYS 11u

// the forms of a field, which are the kinds of its rule, in the order of their words
#define REDDO2D_FIELD_TEXT 0u
#define REDDO2D_FIELD_STRING 1u
#define REDDO2D_FIELD_REF 2u
#define REDDO2D_FIELD_COUNT 3u
#define REDDO2D_FIELD_SIGNED 4u
#define REDDO2D_FIELD_BYTE 5u
#define REDDO2D_FIELD_TRUTH 6u
#define REDDO2D_FIELD_LONG 7u
#define REDDO2D_FIELD_FLOAT 8u
#define REDDO2D_FIELD_PART 9u
#define REDDO2D_FIELD_INVERSE 10u
#define REDDO2D_FIELD_CODE 11u
#define REDDO2D_FIELD_JOINED 12u
#define REDDO2D_FIELD_COLOR 13u
#define REDDO2D_FIELD_DARK 14u
#define REDDO2D_FIELD_RGB 15u
#define REDDO2D_FIELD_PLACE 16u
#define REDDO2D_FIELD_PLACES 17u
#define REDDO2D_FIELD_FLOATS 18u
#define REDDO2D_FIELD_COUNTS 19u
#define REDDO2D_FIELD_COUNTED 20u
#define REDDO2D_FIELD_SIZE 21u
#define REDDO2D_FIELD_VERTICES 22u
#define REDDO2D_FIELD_RECORD 23u
#define REDDO2D_FIELD_RECORDS 24u
#define REDDO2D_FIELD_CURVE 25u
#define REDDO2D_FIELD_HANDLES 26u
#define REDDO2D_FIELD_STRINGS 27u
#define REDDO2D_FIELD_TIMELINES 28u
#define REDDO2D_FIELD_NONESSENTIAL 29u
#define REDDO2D_FIELD_TYPED 30u
#define REDDO2D_FIELD_GATHERED 31u
#define REDDO2D_FIELD_MAPS 32u
#define REDDO2D_FIELD_SCALED 33u
#define REDDO2D_FIELD_SKINNED 34u
#define REDDO2D_FIELD_OWN 35u
#define REDDO2D_FIELD_FOLLOWERS 36u

// the tests of a flag, which are the kinds of its rule, in the order of their words
#define REDDO2D_TEST_TRUE 0u
#define REDDO2D_TEST_GIVEN 1u
#define REDDO2D_TEST_NONZERO 2u
#define REDDO2D_TEST_OTHER 3u
#define REDDO2D_TEST_WEIGHTED 4u
#define REDDO2D_TEST_CODE 5u
#define REDDO2D_TEST_STEPPED 6u
#define REDDO2D_TEST_BEZIER 7u
#define REDDO2D_TEST_FALSE 8u
#define REDDO2D_TEST_SIZE 9u

// the forms of a curve, which are the kinds of its rule
#define REDDO2D_RULE_ABSOLUTE 0u
#define REDDO2D_RULE_SHARE 1u

// The kinds of a row, in the order of their words: number, truth, word, text, color, dark, bone, slot, bones, names and
// animation
#define REDDO2D_RULE_NUMBER 0u
#define REDDO2D_RULE_TRUTH 1u
#define REDDO2D_RULE_WORD 2u
#define REDDO2D_RULE_TEXT 3u
#define REDDO2D_RULE_COLOR 4u
#define REDDO2D_RULE_DARK 5u
#define REDDO2D_RULE_BONE 6u
#define REDDO2D_RULE_SLOT 7u
#define REDDO2D_RULE_BONES 8u
#define REDDO2D_RULE_NAMES 9u
#define REDDO2D_RULE_ANIMATION 10u

// What changes its sign: nothing, the value of a row, or the numbers at the odd places of a list
#define REDDO2D_RULE_KEPT 0u
#define REDDO2D_RULE_NEGATED 1u
#define REDDO2D_RULE_NEGATED_ODD 2u

// A rule: its statement, the kind of a row, and its sign. Then its member in the file, and its key in reddo2d. A `nop`
// and an `err` have no member.
//
// `defaulted` is 1 where the row gives a default. `fallback` is that default as a number, a truth or a color, and
// `fallback_word` is its word. `from` is the member whose value the row takes in place of a default, empty for none.
// `scale` is the number of the file over the number of reddo2d. `curves` is the count of the curves of a timeline.
//
// `always` is 1 for a row that goes out each time. `given` is 1 for a row whose default the import puts into the text.
// `nonessential` is 1 for a value that only the editor of the other program reads.
//
// `other` is the second name of the member, empty for none. A `skip` and a `refuse` have no key, and a `curve` has the
// key `curve`.
//
// The rules of the bytes of a record have no key. `bits` is the `when` of a field, the bits of a flag, or the number of
// a code or of a type of timeline. `from` is the `with` of a field, and `other` is its `in`. `first` is 0 for a field
// that the first record does not have, and `apart`, `vertices`, `hull`, `more` and `part` are its other keys.
//
// `type` is the STATEMENT_* of the value of a row, and `table` is the table of its words. `place` is the place of
// that value among the values or the texts of its record
typedef struct
{
    unsigned int statement;
    unsigned int kind;
    unsigned int negate;
    unsigned int defaulted;
    unsigned int curves;
    unsigned int always;
    unsigned int given;
    unsigned int nonessential;
    unsigned int bits;
    unsigned int first;
    unsigned int apart;
    unsigned int line;
    unsigned int type;
    unsigned int table;
    unsigned int place;
    double fallback;
    double scale;
    double vertices;
    double hull;
    double more;
    double part;
    char member[REDDO2D_RULE_BYTES];
    char key[REDDO2D_RULE_BYTES];
    char fallback_word[REDDO2D_RULE_BYTES];
    char from[REDDO2D_RULE_BYTES];
    char other[REDDO2D_RULE_BYTES];
} Reddo2dRule;

// A record: its name, the member of the file that holds it, the word of its type, and the second name of that member.
// Each is empty for none. Then the place of its first rule, the count of its rules, and its line. Last are the place of
// its first key, the count of its keys, and the count of its values
typedef struct
{
    char name[REDDO2D_RULE_BYTES];
    char at[REDDO2D_RULE_BYTES];
    char type[REDDO2D_RULE_BYTES];
    char other[REDDO2D_RULE_BYTES];
    unsigned int first_rule;
    unsigned int rules;
    unsigned int line;
    unsigned int first_key;
    unsigned int keys;
    unsigned int values;
} Reddo2dRuleRecord;

// the values of a record at most, which have a default each
#define REDDO2D_RULE_VALUES 32u

// A ruleset as the read gives it: its name, its version, and its two tables, each with its count and its room.
//
// Then comes what a read of statements takes from the rows of each record (statement.h). `keys` has a key for each row
// before the first timeline of its record, and one more for the second name of its member. `defaults` has
// REDDO2D_RULE_VALUES defaults for each record. The place of a value is the count of the values before it in its
// record. A record with a type shares the places of the record of its name that has none, which comes before it.
//
// `taken` has a place for each default. A value that the text leaves out takes the value at that place, and its default
// where the place is its own
//
// `words` has the words of each record `words`, in the order of the file, with their count. A row of the kind word with
// no such record is a name
typedef struct
{
    char name[REDDO2D_RULE_BYTES];
    char version[REDDO2D_RULE_BYTES];
    Reddo2dRuleRecord *records;
    unsigned int records_count;
    unsigned int records_room;
    Reddo2dRule *rules;
    unsigned int rules_count;
    unsigned int rules_room;
    StatementKey *keys;
    unsigned int keys_count;
    double *defaults;
    unsigned char *taken;
    StatementWords *words;
    unsigned int words_count;
    const char **members;
} Reddo2dRules;

// A ruleset that comes with the program: the name of its file without `.rrs`, and its text of `size` bytes. The table
// holds them in the order of their names (library_bundle.c writes them)
typedef struct
{
    const char *name;
    const unsigned char *text;
    unsigned long long size;
} Reddo2dRulesetBundled;
const Reddo2dRulesetBundled *bundled_rulesets(void);
unsigned int bundled_rulesets_count(void);

// The room of the tables of the `length` bytes at `text` into `rules`, whose tables stay empty. The answer is
// REDDO2D_READ, REDDO2D_NOT_TEXT for a text with a 0 byte, or REDDO2D_TOO_LARGE past REDDO2D_FILE_BYTES
unsigned int reddo2d_rules_counted(const Reddo2dRulesCfg *args);
// the bytes of a cell that holds each table of `rules` at its room, each at the alignment of a double
unsigned long long reddo2d_rules_bytes(const Reddo2dRulesCfg *args);
// the tables of `rules` laid in the cell at `cell`, each at its room
void reddo2d_rules_laid(const Reddo2dRulesCfg *args);
// The `length` bytes at `text` read into `rules`, which the lay gave its tables. The answer is REDDO2D_READ, or one of
// these refusals at the line in `line_out`:
// - REDDO2D_NO_HEAD for a first line that is not `rrs 1`, a file with no name or no version, and a rule before the
//   first record.
// - REDDO2D_UNKNOWN for a statement, a kind or a key that this file does not give.
// - REDDO2D_WORD_COUNT for a statement with too few words, and REDDO2D_NUMBER for a value that does not read.
// - REDDO2D_TEXT_LONG for a word past REDDO2D_RULE_BYTES.
// - REDDO2D_TWICE for a second rule of one key, or of one member with no key, in one record or one timeline.
// - REDDO2D_NAME_UNKNOWN for a `from` that names no row before it, and REDDO2D_TABLE_FULL
unsigned int reddo2d_rules_read(const Reddo2dRulesCfg *args);
// The place of the record `name` of `rules_read` at the member `at` with the type `type`, REDDO2D_NONE for none. An
// `at` or a `type` of EMBED_NULL takes each
unsigned int reddo2d_rules_record(const Reddo2dRulesCfg *args);
// The place of the rule of the key `key` in the record `record` of `rules_read`, REDDO2D_NONE for none. The rows of
// the timelines of a record are no part of it. The caller refuses a key with no rule, as the ruleset leaves it open
unsigned int reddo2d_rules_found(const Reddo2dRulesCfg *args);
// The place of the timeline of the verb `key` in the record `record` of `rules_read`, REDDO2D_NONE for none. The count
// of the rules of its keys goes into `count_out`, and those rules follow it
unsigned int reddo2d_rules_timeline(const Reddo2dRulesCfg *args);
// The ruleset `name` that comes with the program read into `rules`. Its tables take one cell of the temporary tier from
// `owner` into `cell_out`, which the caller gives back. The answer is REDDO2D_READ, REDDO2D_NAME_UNKNOWN where the
// program has no such ruleset, REDDO2D_NO_CELL, or a refusal of the read at the line in `line_out`. A refusal leaves
// no cell. With `kept` the cell is on the persistent tier, for a program that keeps the ruleset as long as it runs
unsigned int reddo2d_rules_bundled(const Reddo2dRulesCfg *args);

struct Reddo2dRulesCfg
{
    const char *text;
    unsigned int length;
    Reddo2dRules *rules;
    const Reddo2dRules *rules_read;
    void *cell;
    unsigned int *line_out;
    const char *name;
    const char *at;
    const char *type;
    const char *key;
    unsigned int record;
    unsigned int *count_out;
    const CellOwner *owner;
    void **cell_out;
    int kept;
};

typedef struct
{
    unsigned int (*counted)(const Reddo2dRulesCfg *args);
    unsigned long long (*bytes)(const Reddo2dRulesCfg *args);
    void (*laid)(const Reddo2dRulesCfg *args);
    unsigned int (*read)(const Reddo2dRulesCfg *args);
    unsigned int (*record)(const Reddo2dRulesCfg *args);
    unsigned int (*found)(const Reddo2dRulesCfg *args);
    unsigned int (*timeline)(const Reddo2dRulesCfg *args);
    unsigned int (*bundled)(const Reddo2dRulesCfg *args);
} Reddo2dRulesNs;
EMBED_TABLE_LAYOUT(Reddo2dRulesNs, counted, bytes, laid, read, record, found, timeline, bundled);
EMBED_TABLE_STORAGE Reddo2dRulesNs reddo2d_rules EMBED_UNUSED = {
    .counted = reddo2d_rules_counted,
    .bytes = reddo2d_rules_bytes,
    .laid = reddo2d_rules_laid,
    .read = reddo2d_rules_read,
    .record = reddo2d_rules_record,
    .found = reddo2d_rules_found,
    .timeline = reddo2d_rules_timeline,
    .bundled = reddo2d_rules_bundled,
};

#endif
