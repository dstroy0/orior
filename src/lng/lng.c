// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// lng.c: the three language tables read, and each checked against the tree and against the others (lng.h)
//
// This file reads the tables, the words and the uses, and then it checks them. Each record takes the shape of
// identity_internal.h: a word is an IdentityName. A set settles as identity_names_settled settles one. A search
// finds the run of one key as question_exact_run finds one. A walk counts each cell that it fills first, as
// zarr_shard.c counts its parts, and takes the cell once at that count.
#include "lng.h"
#include "../../includes/file_defs/klang/klang.h"
#include "../../includes/platform/platform.h"
#include "../../includes/text/parsers/who.h"
#include "lng_internal.h"

#include "cellularum_laboro/cellularum_laboro.h"
#include "memoria_operor/memoria_operor.h"
#include "verba_scribo/verba_scribo.h"

// The functions that this file calls above their definitions, where the comments of each one stand
static int lng_text_order(const char *left, const char *right, embed_word cap);
static void lng_sorted(void *elements, unsigned long long count, embed_word size,
                       int (*order)(const void *, const void *));
static void lng_few_settled(LngFew *few);
static int lng_words_same(const LngWord *left, unsigned long long left_count, const LngWord *right,
                          unsigned long long right_count);
static void lng_keyed_sorted(LngKeyed *keyed, unsigned long long count);
static unsigned long long lng_keyed_run(const LngKeyed *keyed, unsigned long long count, const char *key,
                                        unsigned long long *first);
static unsigned long long lng_pairs_settled(LngPair *pairs, unsigned long long count);
static unsigned long long lng_pairs_run(const LngPair *pairs, unsigned long long count, const char *key,
                                        unsigned long long *first);
static int lng_one_of(const char *text, const char *const *texts, unsigned int count);
static int lng_field(const char *text, embed_word length, char mark, unsigned int field, embed_word *start,
                     embed_word *size);

// The state that more than one of the lng files reads. The file that defines each one describes it
static const char *const s_lng_family[LNG_FAMILY][2] = {{"==0", "=="}, {"!=0", "!="}, {"<0", "<"},
                                                        {"-x", "-"},   {"~x", "~"},   {"!x", "!"},
                                                        {"?:", "?"},   {"*p", "*"},   {"*p=", "="}};

static const char *const s_lng_checked[LNG_CHECKED] = {"+",  "-", "*",  "/",  "%",  "&",  "|",  "^", "<<", ">>", "<",
                                                       "<=", ">", ">=", "==", "!=", "&&", "||", "~", "!",  "?"};

static const char *const s_lng_hol_bits[LNG_HOL_BITS] = {"8", "16", "32", "64"};

static const char *const s_lng_hol_as_c[LNG_HOL_AS_C] = {"f()", "(T)", "&&",    "||",       "*p",   "*p=",    ".",
                                                         "//",  "T x", "const", "atomic()", "{}",   "==0",    "!=0",
                                                         "<0",  "?:",  "if",    "switch",   "goto", "return", "label:"};

// the tables whose transitions the check compares with each other
static const char s_lng_matrix[] = "the state-transition matrix";

static const char s_lng_high_energy_matrix[] = "the high-energy transition matrix";

// the order of the texts `left` and `right`, each read to its terminator or to `cap`: below 0 where `left`
// comes first, 0 where they are the same, above 0 where `right` does
static int lng_text_order(const char *left, const char *right, embed_word cap)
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

// the types of a word of the table of the transpiler, and of a word of the table of the high order language
#define LNG_TYPES 6u
static const char *const s_lng_types[LNG_TYPES] = {"thing", "doing", "gluing", "record", "ksc", "selection"};
#define LNG_HOL_TYPES 3u
static const char *const s_lng_hol_types[LNG_HOL_TYPES] = {"type", "plain", "core op"};

// the last of the selected columns; the operator columns are the ones after it
static const char s_selected_last[] = "selected_by_fulltrace";

// the columns after it that are no operator
#define LNG_NOT_OPERATORS 5u
static const char *const s_not_operators[LNG_NOT_OPERATORS] = {"bits", "signed", "c_type", "complement", "transpiler"};

// each comparison and the one it complements
#define LNG_COMPLEMENTS 8u
static const char *const s_complement[LNG_COMPLEMENTS][2] = {
    {"<", ">="}, {">=", "<"}, {"<=", ">"}, {">", "<="}, {"==", "!="}, {"!=", "=="}, {"==0", "!=0"}, {"!=0", "==0"}};

// C's punctuators, the longest first where one begins another
static const char *const s_punctuators[] = {"<<=", ">>=", "&&", "||", "<<", ">>", "<=", ">=", "==", "!=", "+=", "-=",
                                            "*=",  "/=",  "%=", "&=", "|=", "^=", "->", "++", "--", "+",  "-",  "*",
                                            "/",   "%",   "&",  "|",  "^",  "<",  ">",  "=",  "!",  "~",  "?",  ":",
                                            "(",   ")",   "[",  "]",  "{",  "}",  ";",  ",",  "."};
// the count of the punctuators, from the table, which holds no empty entry
#define LNG_PUNCTUATORS ((unsigned int)(EMBED_SIZEOF(s_punctuators) / EMBED_SIZEOF(s_punctuators[0])))

// the characters Python's split takes as space
static const char s_space[] = " \t\n\r\v\f\x1c\x1d\x1e\x1f";

// the characters of a name the rulesets write
static const char s_lower[] = "abcdefghijklmnopqrstuvwxyz_";

// ---- refusals and cells ----

// the run ended with `reason` on the error stream, where a cell or a bound cannot hold what the check reads
void lng_refused(const char *reason)
{
    const char *const texts[3] = {"lng: ", reason, "\n"};
    for (unsigned int at = 0u; at < 3u; at += 1u)
    {
        platform_terminal_write(1, texts[at],
                                (unsigned long long)EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = texts[at],
                                                               .cap = PLATFORM_TEXT_TO_TERMINATOR));
    }
    platform_process_ended(2);
}

// `cell`, or the run ended where the pool gave no cell
void *lng_taken(void *cell)
{
    if (cell == EMBED_NULL)
    {
        lng_refused("the pool gave no cell");
    }
    return cell;
}

// ---- words ----

void lng_word_set(LngWord *to, const char *from, embed_word length)
{
    if (length >= EMBED_SIZEOF(to->text))
    {
        lng_refused("a word passes LNG_WORD_BYTES");
    }
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = to->text, .src = from, .bytes = length);
    to->text[length] = '\0';
}

// the line over a record's text terminated, or the run ended where a write did not fit the record
void lng_word_kept(VerbaLinea *line)
{
    if (!mmgr_line_ok(line))
    {
        lng_refused("a text passes the bound of its record");
    }
    (void)mmgr_line_finish(line);
}

void lng_few_add(LngFew *few, const char *text, embed_word length)
{
    if (few->count >= LNG_FEW_MAX)
    {
        lng_refused("a row, a name or a line passes LNG_FEW_MAX words");
    }
    lng_word_set(&few->word[few->count], text, length);
    few->count += 1u;
}

// the order of two words as their bytes order, for a sort
static int lng_word_order(const void *left, const void *right)
{
    return lng_text_order(((const LngWord *)left)->text, ((const LngWord *)right)->text, PLATFORM_TEXT_TO_TERMINATOR);
}

// the order of the terminated text `key` against a word, for a search
static int lng_word_key_order(const void *key, const void *element)
{
    return lng_text_order((const char *)key, ((const LngWord *)element)->text, PLATFORM_TEXT_TO_TERMINATOR);
}

// The `count` elements of `size` bytes at `elements` in the order of `order`, which keeps two equal elements in the
// order they had. The merge takes one cell of the temporary tier as large as the elements, and gives it back
static void lng_sorted(void *elements, unsigned long long count, embed_word size,
                       int (*order)(const void *, const void *))
{
    if (count < 2ULL)
    {
        return;
    }
    // the elements fit the pool, whose bytes an embed_word counts
    void *const scratch = lng_taken(
        platform_cell_taken(count * (unsigned long long)size, platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY));
    (void)EMBED_CALL(memor.sort, MemoriaCfg, .dst = elements, .scratch = scratch, .count = (embed_word)count,
                     .bytes = size, .order = order);
    platform_cell_released(scratch, platform_place_g_program_owner);
}

// The `count` words at `words` in the order of their bytes, each once, as identity_names_settled settles names. The
// answer is the count kept
unsigned long long lng_words_settled(LngWord *words, unsigned long long count)
{
    lng_sorted(words, count, EMBED_SIZEOF(LngWord), lng_word_order);
    unsigned long long retained = 0ULL;
    for (unsigned long long at = 0ULL; at < count; at += 1ULL)
    {
        if ((retained == 0ULL) ||
            (lng_text_order(words[retained - 1ULL].text, words[at].text, PLATFORM_TEXT_TO_TERMINATOR) != 0))
        {
            words[retained] = words[at];
            retained += 1ULL;
        }
    }
    return retained;
}

// the words of `few` in the order of their bytes, each once
static void lng_few_settled(LngFew *few)
{
    // the count kept is at most LNG_FEW_MAX, which an unsigned int holds
    few->count = (unsigned int)lng_words_settled(few->word, few->count);
}

int lng_words_has(const LngWord *words, unsigned long long count, const char *text)
{
    // a set is at most the pool's bytes, which an embed_word counts
    return (count != 0ULL) && (platform_sorted_found(text, words, (embed_word)count, EMBED_SIZEOF(LngWord),
                                                     lng_word_key_order) != EMBED_NULL);
}

// 1 where the two arrays hold the same words in the same order
static int lng_words_same(const LngWord *left, unsigned long long left_count, const LngWord *right,
                          unsigned long long right_count)
{
    int same = (left_count == right_count);
    for (unsigned long long at = 0ULL; same && (at < left_count); at += 1ULL)
    {
        same = (lng_text_order(left[at].text, right[at].text, PLATFORM_TEXT_TO_TERMINATOR) == 0);
    }
    return same;
}

void lng_words_put(VerbaLinea *line, const LngWord *words, unsigned long long count, const char *between)
{
    for (unsigned long long at = 0ULL; at < count; at += 1ULL)
    {
        mmgr_line_put(line, (at == 0ULL) ? "" : between);
        mmgr_line_put(line, words[at].text);
    }
}

// a cell of the temporary tier for `count` words, which the caller gives back
LngWord *lng_words_taken(unsigned long long count)
{
    return (LngWord *)lng_taken(platform_cell_taken((count + 1ULL) * EMBED_SIZEOF(LngWord),
                                                    platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY));
}

void lng_words_ended(LngWords *words)
{
    platform_cell_released(words->word, platform_place_g_program_owner);
    words->word = EMBED_NULL;
    words->count = 0ULL;
}

// ---- keys ----

// the order of two keyed rows: their keys, and then their rows
static int lng_keyed_order(const void *left, const void *right)
{
    const LngKeyed *const one = (const LngKeyed *)left;
    const LngKeyed *const other = (const LngKeyed *)right;
    const int order = lng_text_order(one->key.text, other->key.text, PLATFORM_TEXT_TO_TERMINATOR);
    return (order != 0) ? order : ((one->row < other->row) ? -1 : ((one->row > other->row) ? 1 : 0));
}

// the `count` keyed rows at `keyed` in the order of their keys, and then of their rows
static void lng_keyed_sorted(LngKeyed *keyed, unsigned long long count)
{
    lng_sorted(keyed, count, EMBED_SIZEOF(LngKeyed), lng_keyed_order);
}

// The run of `key` in the `count` sorted keyed rows at `keyed`: its first entry into `first`, and its length. 0 where
// no row has the key
static unsigned long long lng_keyed_run(const LngKeyed *keyed, unsigned long long count, const char *key,
                                        unsigned long long *first)
{
    unsigned long long low = 0ULL;
    unsigned long long high = count;
    while (low < high)
    {
        const unsigned long long middle = low + ((high - low) / 2ULL);
        if (lng_text_order(keyed[middle].key.text, key, PLATFORM_TEXT_TO_TERMINATOR) < 0)
        {
            low = middle + 1ULL;
        }
        else
        {
            high = middle;
        }
    }
    unsigned long long end = low;
    while ((end < count) && (lng_text_order(keyed[end].key.text, key, PLATFORM_TEXT_TO_TERMINATOR) == 0))
    {
        end += 1ULL;
    }
    *first = low;
    return end - low;
}

// the order of two pairs: their keys, and then their members
static int lng_pair_order(const void *left, const void *right)
{
    const LngPair *const one = (const LngPair *)left;
    const LngPair *const other = (const LngPair *)right;
    const int order = lng_text_order(one->key.text, other->key.text, PLATFORM_TEXT_TO_TERMINATOR);
    return (order != 0) ? order : lng_text_order(one->member.text, other->member.text, PLATFORM_TEXT_TO_TERMINATOR);
}

// The `count` pairs at `pairs` in the order of their keys, and then of their members, each once. The answer is the
// count kept
static unsigned long long lng_pairs_settled(LngPair *pairs, unsigned long long count)
{
    lng_sorted(pairs, count, EMBED_SIZEOF(LngPair), lng_pair_order);
    unsigned long long retained = 0ULL;
    for (unsigned long long at = 0ULL; at < count; at += 1ULL)
    {
        if ((retained == 0ULL) || (lng_pair_order(&pairs[retained - 1ULL], &pairs[at]) != 0))
        {
            pairs[retained] = pairs[at];
            retained += 1ULL;
        }
    }
    return retained;
}

// The run of `key` in the `count` settled pairs at `pairs`, its set: its first entry into `first`, and its length. 0
// where no pair has the key
static unsigned long long lng_pairs_run(const LngPair *pairs, unsigned long long count, const char *key,
                                        unsigned long long *first)
{
    unsigned long long low = 0ULL;
    unsigned long long high = count;
    while (low < high)
    {
        const unsigned long long middle = low + ((high - low) / 2ULL);
        if (lng_text_order(pairs[middle].key.text, key, PLATFORM_TEXT_TO_TERMINATOR) < 0)
        {
            low = middle + 1ULL;
        }
        else
        {
            high = middle;
        }
    }
    unsigned long long end = low;
    while ((end < count) && (lng_text_order(pairs[end].key.text, key, PLATFORM_TEXT_TO_TERMINATOR) == 0))
    {
        end += 1ULL;
    }
    *first = low;
    return end - low;
}

// ---- notes ----

VerbaLinea *lng_note_line(LngNotes *notes)
{
    if (notes->begun == 0)
    {
        platform_text_begun(&notes->text, LNG_NOTES_MAX, platform_place_g_program_owner, PLATFORM_TIER_MOVABLE);
        notes->begun = 1;
    }
    return &notes->text.line;
}

void lng_note_ended(LngNotes *notes)
{
    mmgr_line_ch(&notes->text.line, '\n');
    notes->count += 1ULL;
}

const char *lng_notes_bytes(LngNotes *notes, unsigned long long *size)
{
    *size = 0ULL;
    if (notes->begun == 0)
    {
        return "";
    }
    const char *const bytes = platform_text_bytes(&notes->text);
    if (bytes == EMBED_NULL)
    {
        lng_refused("the pool gave no cell for the notes");
    }
    *size = platform_text_size(&notes->text);
    return bytes;
}

void lng_notes_ended(LngNotes *notes)
{
    if (notes->begun != 0)
    {
        platform_text_ended(&notes->text);
    }
    notes->begun = 0;
    notes->count = 0ULL;
}

// ---- uses ----

void lng_uses_put(LngUses *used, const char *word, embed_word length, const char *where)
{
    if (used->use == EMBED_NULL)
    {
        used->count += 1ULL;
        return;
    }
    if (used->count >= used->room)
    {
        lng_refused("a walk of a file gives more uses than its count");
    }
    LngUse *const use = &used->use[used->count];
    lng_word_set(&use->word, word, length);
    const embed_word where_length =
        EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = where, .cap = PLATFORM_TEXT_TO_TERMINATOR);
    if (where_length >= EMBED_SIZEOF(use->where))
    {
        lng_refused("the place of a use passes LNG_WHERE_BYTES");
    }
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = use->where, .src = where, .bytes = where_length + 1u);
    used->count += 1ULL;
}

void lng_uses_taken(LngUses *used)
{
    used->room = used->count;
    used->use = (LngUse *)lng_taken(platform_cell_taken((used->room + 1ULL) * EMBED_SIZEOF(LngUse),
                                                        platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY));
    used->count = 0ULL;
}

// the order of two uses as their words order, for a sort that keeps the order of two uses of one word
static int lng_use_order(const void *left, const void *right)
{
    return lng_text_order(((const LngUse *)left)->word.text, ((const LngUse *)right)->word.text,
                          PLATFORM_TEXT_TO_TERMINATOR);
}

void lng_uses_settled(LngUses *used)
{
    lng_sorted(used->use, used->count, EMBED_SIZEOF(LngUse), lng_use_order);
    unsigned long long retained = 0ULL;
    for (unsigned long long at = 0ULL; at < used->count; at += 1ULL)
    {
        if ((retained == 0ULL) || (lng_use_order(&used->use[retained - 1ULL], &used->use[at]) != 0))
        {
            used->use[retained] = used->use[at];
            retained += 1ULL;
        }
    }
    used->count = retained;
}

void lng_uses_ended(LngUses *used)
{
    platform_cell_released(used->use, platform_place_g_program_owner);
    used->use = EMBED_NULL;
    used->count = 0ULL;
    used->room = 0ULL;
}

void lng_lines_ended(LngLines *lines)
{
    platform_cell_released(lines->text, platform_place_g_program_owner);
    platform_cell_released((void *)lines->line, platform_place_g_program_owner);
    lines->text = EMBED_NULL;
    lines->line = EMBED_NULL;
    lines->count = 0u;
}

void lng_paths_ended(LngPaths *paths)
{
    platform_cell_released(paths->path, platform_place_g_program_owner);
    paths->path = EMBED_NULL;
    paths->count = 0ULL;
}

// ---- tables ----

// a cell's text and its place, for the order of the cells of one column or of the head
typedef struct
{
    const char *text;
    unsigned int place;
} LngPlace;

// the order of two places: their texts, and then their places
static int lng_place_order(const void *left, const void *right)
{
    const LngPlace *const one = (const LngPlace *)left;
    const LngPlace *const other = (const LngPlace *)right;
    const int order = lng_text_order(one->text, other->text, PLATFORM_TEXT_TO_TERMINATOR);
    return (order != 0) ? order : ((one->place < other->place) ? -1 : ((one->place > other->place) ? 1 : 0));
}

// the cells of `line`, each a text between two tabs, counted by the jumps between its tabs
static unsigned int lng_cells_counted(const char *line)
{
    unsigned int cells = 1u;
    const char *tab =
        EMBED_CALL(cellul.chr, CatenaFinitaCfg, .src = line, .cap = PLATFORM_TEXT_TO_TERMINATOR, .byte = '\t');
    while (tab != EMBED_NULL)
    {
        cells += 1u;
        tab = EMBED_CALL(cellul.chr, CatenaFinitaCfg, .src = tab + 1, .cap = PLATFORM_TEXT_TO_TERMINATOR, .byte = '\t');
    }
    return cells;
}

// The bytes of `line` copied into `text` at `written`, each tab made a terminator, and each cell's start put in
// `cell`. The answer is the place past the copy
static embed_word lng_cells_split(const char *line, char *text, embed_word written, const char **cell)
{
    const embed_word length = EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = line, .cap = PLATFORM_TEXT_TO_TERMINATOR);
    char *const copy = &text[written];
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = copy, .src = line, .bytes = length + 1u);
    unsigned int at = 0u;
    cell[at] = copy;
    char *tab = (char *)EMBED_CALL(memor.chr, MemoriaCfg, .src = copy, .bytes = length, .val = '\t');
    while (tab != EMBED_NULL)
    {
        *tab = '\0';
        at += 1u;
        cell[at] = tab + 1;
        tab = (char *)EMBED_CALL(memor.chr, MemoriaCfg, .src = tab + 1,
                                 .bytes = (embed_word)(&copy[length] - (tab + 1)), .val = '\t');
    }
    return written + length + 1u;
}

// The head's columns of `table` in the order of their names, and the rows of each column in the order of their
// cells. Each order takes one cell of the temporary tier for its places, and gives it back
static void lng_table_indexed(LngTable *table)
{
    const unsigned int most = (table->rows > table->columns) ? table->rows : table->columns;
    LngPlace *const places = (LngPlace *)lng_taken(platform_cell_taken(
        ((embed_word)most + 1u) * EMBED_SIZEOF(LngPlace), platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY));
    for (unsigned int column = 0u; column < table->columns; column += 1u)
    {
        places[column].text = table->cell[column];
        places[column].place = column;
    }
    lng_sorted(places, table->columns, EMBED_SIZEOF(LngPlace), lng_place_order);
    for (unsigned int column = 0u; column < table->columns; column += 1u)
    {
        table->heads[column] = places[column].place;
    }
    for (unsigned int column = 0u; column < table->columns; column += 1u)
    {
        for (unsigned int row = 0u; row < table->rows; row += 1u)
        {
            places[row].text = table->cell[(((embed_word)row + 1u) * table->columns) + column];
            places[row].place = row;
        }
        lng_sorted(places, table->rows, EMBED_SIZEOF(LngPlace), lng_place_order);
        for (unsigned int row = 0u; row < table->rows; row += 1u)
        {
            table->order[((embed_word)column * table->rows) + row] = places[row].place;
        }
    }
    platform_cell_released(places, platform_place_g_program_owner);
}

void lng_table_read(const char *const *line, unsigned int lines, LngTable *table, LngNotes *defects)
{
    unsigned int head = 0u;
    while ((head < lines) && (line[head][0] == '\0'))
    {
        head += 1u;
    }
    if (head == lines)
    {
        return;
    }
    const unsigned int columns = lng_cells_counted(line[head]);
    // The rows whose count of cells is the head's, and the bytes of the head and of those rows. Each other row is a
    // defect. The number of a line counts the lines that are not empty, the head's 1
    unsigned int rows = 0u;
    embed_word bytes =
        EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = line[head], .cap = PLATFORM_TEXT_TO_TERMINATOR) + 1u;
    unsigned int number = 1u;
    for (unsigned int at = head + 1u; at < lines; at += 1u)
    {
        if (line[at][0] == '\0')
        {
            continue;
        }
        number += 1u;
        const unsigned int cells = lng_cells_counted(line[at]);
        if (cells != columns)
        {
            VerbaLinea *const note = lng_note_line(defects);
            mmgr_line_put(note, "line ");
            mmgr_line_decimal(note, number, 1u);
            mmgr_line_put(note, " has ");
            mmgr_line_decimal(note, cells, 1u);
            mmgr_line_put(note, " cells where the head has ");
            mmgr_line_decimal(note, columns, 1u);
            lng_note_ended(defects);
            continue;
        }
        rows += 1u;
        bytes += EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = line[at], .cap = PLATFORM_TEXT_TO_TERMINATOR) + 1u;
    }
    // the process reads a table once and keeps it past every call but its caller's: the persistent tier
    table->text =
        (char *)lng_taken(platform_cell_taken(bytes, platform_place_g_program_owner, PLATFORM_TIER_PERSISTENT));
    table->cell =
        (const char **)lng_taken(platform_cell_taken((((embed_word)rows + 1u) * columns) * EMBED_SIZEOF(const char *),
                                                     platform_place_g_program_owner, PLATFORM_TIER_PERSISTENT));
    table->heads = (unsigned int *)lng_taken(platform_cell_taken(
        (embed_word)columns * EMBED_SIZEOF(unsigned int), platform_place_g_program_owner, PLATFORM_TIER_PERSISTENT));
    table->order =
        (unsigned int *)lng_taken(platform_cell_taken((((embed_word)rows * columns) + 1u) * EMBED_SIZEOF(unsigned int),
                                                      platform_place_g_program_owner, PLATFORM_TIER_PERSISTENT));
    table->columns = columns;
    table->rows = rows;
    embed_word written = 0u;
    unsigned int kept = 0u;
    for (unsigned int at = head; at < lines; at += 1u)
    {
        if ((line[at][0] == '\0') || ((at != head) && (lng_cells_counted(line[at]) != columns)))
        {
            continue;
        }
        written = lng_cells_split(line[at], table->text, written, &table->cell[(embed_word)kept * columns]);
        kept += 1u;
    }
    lng_table_indexed(table);
}

void lng_table_free(LngTable *table)
{
    platform_cell_released(table->text, platform_place_g_program_owner);
    platform_cell_released((void *)table->cell, platform_place_g_program_owner);
    platform_cell_released(table->heads, platform_place_g_program_owner);
    platform_cell_released(table->order, platform_place_g_program_owner);
    EMBED_CALL(memor.set, MemoriaCfg, .dst = table, .bytes = EMBED_SIZEOF(*table), .val = 0);
}

// The run of the columns of `table` named `column`, in the order of their places: its first entry of the head's order
// into `first`, and its length. 0 where the head names no such column
static unsigned int lng_column_run(const LngTable *table, const char *column, unsigned int *first)
{
    unsigned int low = 0u;
    unsigned int high = table->columns;
    while (low < high)
    {
        const unsigned int middle = low + ((high - low) / 2u);
        if (lng_text_order(table->cell[table->heads[middle]], column, PLATFORM_TEXT_TO_TERMINATOR) < 0)
        {
            low = middle + 1u;
        }
        else
        {
            high = middle;
        }
    }
    unsigned int end = low;
    while ((end < table->columns) &&
           (lng_text_order(table->cell[table->heads[end]], column, PLATFORM_TEXT_TO_TERMINATOR) == 0))
    {
        end += 1u;
    }
    *first = low;
    return end - low;
}

const char *lng_cell(const LngTable *table, unsigned int row, const char *column)
{
    unsigned int first = 0u;
    const unsigned int named = lng_column_run(table, column, &first);
    if (named == 0u)
    {
        return EMBED_NULL;
    }
    return table->cell[(((embed_word)row + 1u) * table->columns) + table->heads[first + named - 1u]];
}

// the cell of the row `row` under `column`, or "" where the head names none
const char *lng_cell_or_none(const LngTable *table, unsigned int row, const char *column)
{
    const char *const cell = lng_cell(table, row, column);
    return (cell != EMBED_NULL) ? cell : "";
}

// The rows of `table` whose cell under the last column named `column` is `value`, in their order, with their count
// into `count` [BORROWS]. EMBED_NULL where none is
const unsigned int *lng_rows_of(const LngTable *table, const char *column, const char *value, unsigned int *count)
{
    *count = 0u;
    unsigned int first = 0u;
    const unsigned int named = lng_column_run(table, column, &first);
    if (named == 0u)
    {
        return EMBED_NULL;
    }
    const unsigned int place = table->heads[first + named - 1u];
    const unsigned int *const rows = &table->order[(embed_word)place * table->rows];
    unsigned int low = 0u;
    unsigned int high = table->rows;
    while (low < high)
    {
        const unsigned int middle = low + ((high - low) / 2u);
        if (lng_text_order(table->cell[(((embed_word)rows[middle] + 1u) * table->columns) + place], value,
                           PLATFORM_TEXT_TO_TERMINATOR) < 0)
        {
            low = middle + 1u;
        }
        else
        {
            high = middle;
        }
    }
    unsigned int end = low;
    while ((end < table->rows) && (lng_text_order(table->cell[(((embed_word)rows[end] + 1u) * table->columns) + place],
                                                  value, PLATFORM_TEXT_TO_TERMINATOR) == 0))
    {
        end += 1u;
    }
    *count = end - low;
    return (end > low) ? &rows[low] : EMBED_NULL;
}

// 1 where the row `row` names a target, a ruleset's own word, and 0 where the word is the transpiler's
int lng_row_targeted(const LngTable *table, unsigned int row)
{
    return lng_cell_or_none(table, row, "target")[0] != '\0';
}

// 1 where `text` is one of the `count` texts at `texts`
static int lng_one_of(const char *text, const char *const *texts, unsigned int count)
{
    int found = 0;
    for (unsigned int at = 0u; (at < count) && !found; at += 1u)
    {
        found = (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = text, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                            .other = texts[at], .ci = EMBED_FALSE));
    }
    return found;
}

// the first operator column of `table`, the one after the first selected column of its name, or the head's count
static unsigned int lng_operators_start(const LngTable *table)
{
    unsigned int first = 0u;
    return (lng_column_run(table, s_selected_last, &first) != 0u) ? (table->heads[first] + 1u) : table->columns;
}

void lng_operators_of(const LngTable *table, unsigned int row, LngFew *operators)
{
    operators->count = 0u;
    for (unsigned int at = lng_operators_start(table); at < table->columns; at += 1u)
    {
        const char *const column = table->cell[at];
        if (!lng_one_of(column, s_not_operators, LNG_NOT_OPERATORS) &&
            (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = lng_cell_or_none(table, row, column),
                        .cap = PLATFORM_TEXT_TO_TERMINATOR, .other = "1", .ci = EMBED_FALSE)))
        {
            lng_few_add(operators, column,
                        EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = column, .cap = PLATFORM_TEXT_TO_TERMINATOR));
        }
    }
    lng_few_settled(operators);
}

void lng_words_of(const char *name, LngFew *words)
{
    const char *at = name;
    for (;;)
    {
        const embed_word length =
            EMBED_CALL(cellul.span_not, CatenaFinitaCfg, .src = at, .cap = PLATFORM_TEXT_TO_TERMINATOR, .other = "_");
        if ((length != 0u) && (EMBED_CALL(cellul.span, CatenaFinitaCfg, .src = at, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                                          .other = "0123456789") < length))
        {
            lng_few_add(words, at, length);
        }
        if (at[length] == '\0')
        {
            return;
        }
        at += length + 1u;
    }
}

// ---- the checks of one table ----

// the first row and the last row of one word's run
typedef struct
{
    unsigned int first;
    unsigned int last;
} LngRun;

// the order of two runs as their first rows order
static int lng_run_order(const void *left, const void *right)
{
    const unsigned int one = ((const LngRun *)left)->first;
    const unsigned int other = ((const LngRun *)right)->first;
    return (one < other) ? -1 : ((one > other) ? 1 : 0);
}

// a cell of the temporary tier for `count` keyed rows, which the caller gives back
static LngKeyed *lng_keyed_taken(unsigned long long count)
{
    return (LngKeyed *)lng_taken(platform_cell_taken((count + 1ULL) * EMBED_SIZEOF(LngKeyed),
                                                     platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY));
}

// The complements of `table`, each word with a complement in the order of its first row. A complement that does not
// point back or does not negate is a defect in `defects`. `keyed` holds room for each row
static void lng_complements_check(const LngTable *table, LngKeyed *keyed, LngNotes *defects)
{
    // each row with a complement, keyed by its word; a run of one word holds its rows in their order
    unsigned long long complemented = 0ULL;
    for (unsigned int row = 0u; row < table->rows; row += 1u)
    {
        if (lng_cell_or_none(table, row, "complement")[0] == '\0')
        {
            continue;
        }
        const char *const word = lng_cell_or_none(table, row, "word");
        lng_word_set(&keyed[complemented].key, word,
                     EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = word, .cap = PLATFORM_TEXT_TO_TERMINATOR));
        keyed[complemented].row = row;
        complemented += 1ULL;
    }
    lng_keyed_sorted(keyed, complemented);
    LngRun *const runs = (LngRun *)lng_taken(platform_cell_taken(
        (complemented + 1ULL) * EMBED_SIZEOF(LngRun), platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY));
    unsigned long long run_count = 0ULL;
    for (unsigned long long at = 0ULL; at < complemented; at += 1ULL)
    {
        if ((at == 0ULL) ||
            (lng_text_order(keyed[at - 1ULL].key.text, keyed[at].key.text, PLATFORM_TEXT_TO_TERMINATOR) != 0))
        {
            runs[run_count].first = keyed[at].row;
            run_count += 1ULL;
        }
        runs[run_count - 1ULL].last = keyed[at].row;
    }
    lng_sorted(runs, run_count, EMBED_SIZEOF(LngRun), lng_run_order);
    for (unsigned long long at = 0ULL; at < run_count; at += 1ULL)
    {
        const char *const word = lng_cell_or_none(table, runs[at].first, "word");
        const unsigned int last = runs[at].last;
        const char *const complement = lng_cell_or_none(table, last, "complement");
        unsigned long long first = 0ULL;
        const unsigned long long other_run = lng_keyed_run(keyed, complemented, complement, &first);
        const unsigned int other = (other_run != 0ULL) ? keyed[first + other_run - 1ULL].row : 0u;
        if ((other_run == 0ULL) ||
            (!EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = lng_cell_or_none(table, other, "complement"),
                         .cap = PLATFORM_TEXT_TO_TERMINATOR, .other = word, .ci = EMBED_FALSE)))
        {
            VerbaLinea *const note = lng_note_line(defects);
            mmgr_line_put(note, word);
            mmgr_line_put(note, " complements ");
            mmgr_line_put(note, complement);
            mmgr_line_put(note, ", which does not complement it back");
            lng_note_ended(defects);
            continue;
        }
        LngFew mine;
        LngFew theirs;
        LngFew negated;
        negated.count = 0u;
        lng_operators_of(table, last, &mine);
        lng_operators_of(table, other, &theirs);
        // an operator with no complement negates to nothing any set holds
        int negates = 1;
        for (unsigned int one = 0u; one < mine.count; one += 1u)
        {
            unsigned int pair = 0u;
            while ((pair < LNG_COMPLEMENTS) &&
                   (!EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = s_complement[pair][0],
                                .cap = PLATFORM_TEXT_TO_TERMINATOR, .other = mine.word[one].text, .ci = EMBED_FALSE)))
            {
                pair += 1u;
            }
            negates = negates && (pair < LNG_COMPLEMENTS);
            if (pair < LNG_COMPLEMENTS)
            {
                lng_few_add(&negated, s_complement[pair][1],
                            EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = s_complement[pair][1],
                                       .cap = PLATFORM_TEXT_TO_TERMINATOR));
            }
        }
        lng_few_settled(&negated);
        if (!negates || !lng_words_same(negated.word, negated.count, theirs.word, theirs.count))
        {
            VerbaLinea *const note = lng_note_line(defects);
            mmgr_line_put(note, word);
            mmgr_line_put(note, " complements ");
            mmgr_line_put(note, lng_cell_or_none(table, other, "word"));
            mmgr_line_put(note, ", and ");
            lng_words_put(note, theirs.word, theirs.count, " ");
            mmgr_line_put(note, " does not negate ");
            lng_words_put(note, mine.word, mine.count, " ");
            lng_note_ended(defects);
        }
    }
    platform_cell_released(runs, platform_place_g_program_owner);
}

void lng_table_check(const LngTable *table, LngLanguage language, LngNotes *defects)
{
    const char *const *const types = (language == LNG_HIGH_ORDER) ? s_lng_hol_types : s_lng_types;
    const unsigned int count = (language == LNG_HIGH_ORDER) ? LNG_HOL_TYPES : LNG_TYPES;
    const unsigned int start = lng_operators_start(table);
    // each row's word, type and target as one key; the table lists twice a row whose key an earlier row holds
    LngKeyed *const keyed = lng_keyed_taken(table->rows);
    unsigned char *const twice = (unsigned char *)lng_taken(platform_cell_cleared(
        (embed_word)table->rows + 1u, 1u, platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY));
    for (unsigned int row = 0u; row < table->rows; row += 1u)
    {
        VerbaLinea key_line = mmgr_line_over(keyed[row].key.text, EMBED_SIZEOF(keyed[row].key.text));
        mmgr_line_put(&key_line, lng_cell_or_none(table, row, "word"));
        mmgr_line_put(&key_line, "\x1f");
        mmgr_line_put(&key_line, lng_cell_or_none(table, row, "type"));
        mmgr_line_put(&key_line, "\x1f");
        mmgr_line_put(&key_line, lng_cell_or_none(table, row, "target"));
        lng_word_kept(&key_line);
        keyed[row].row = row;
    }
    lng_keyed_sorted(keyed, table->rows);
    for (unsigned int at = 1u; at < table->rows; at += 1u)
    {
        if (lng_text_order(keyed[at - 1u].key.text, keyed[at].key.text, PLATFORM_TEXT_TO_TERMINATOR) == 0)
        {
            twice[keyed[at].row] = 1u;
        }
    }
    for (unsigned int row = 0u; row < table->rows; row += 1u)
    {
        const char *const word = lng_cell_or_none(table, row, "word");
        const char *const type = lng_cell_or_none(table, row, "type");
        const char *const target = lng_cell_or_none(table, row, "target");
        if (twice[row] != 0u)
        {
            VerbaLinea *const note = lng_note_line(defects);
            mmgr_line_put(note, word);
            mmgr_line_put(note, " ");
            mmgr_line_put(note, type);
            mmgr_line_put(note, (target[0] != '\0') ? " of " : "");
            mmgr_line_put(note, target);
            mmgr_line_put(note, " is listed twice");
            lng_note_ended(defects);
        }
        if (!lng_one_of(type, types, count))
        {
            VerbaLinea *const note = lng_note_line(defects);
            mmgr_line_put(note, word);
            mmgr_line_put(note, " has the type ");
            mmgr_line_put(note, type);
            mmgr_line_put(note, ", which no table names");
            lng_note_ended(defects);
        }
        for (unsigned int at = start; at < table->columns; at += 1u)
        {
            const char *const column = table->cell[at];
            const char *const cell = lng_cell_or_none(table, row, column);
            if (!lng_one_of(column, s_not_operators, LNG_NOT_OPERATORS) && (cell[0] != '\0') &&
                (!EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = cell, .cap = PLATFORM_TEXT_TO_TERMINATOR, .other = "1",
                             .ci = EMBED_FALSE)))
            {
                VerbaLinea *const note = lng_note_line(defects);
                mmgr_line_put(note, word);
                mmgr_line_put(note, " has ");
                mmgr_line_put(note, cell);
                mmgr_line_put(note, " under ");
                mmgr_line_put(note, column);
                mmgr_line_put(note, ", where an operator cell has 1 or nothing");
                lng_note_ended(defects);
            }
        }
    }
    platform_cell_released(twice, platform_place_g_program_owner);
    lng_complements_check(table, keyed, defects);
    platform_cell_released(keyed, platform_place_g_program_owner);
}

// A group of rows of one type that mark the same operators, width, sign and C type. It is a run of one key of the
// keyed rows. `words` holds the words of its rows, in the order of the rows, apart by \x01. That byte goes before
// every byte of a word. Two groups thus order by their words as two lists of words order
typedef struct
{
    char words[LNG_GROUP_BYTES];
    unsigned long long start;
    unsigned long long length;
    unsigned int first;
} LngGroup;

// the order of two groups: their words, and then their first rows
static int lng_group_order(const void *left, const void *right)
{
    const LngGroup *const one = (const LngGroup *)left;
    const LngGroup *const other = (const LngGroup *)right;
    const int order = lng_text_order(one->words, other->words, PLATFORM_TEXT_TO_TERMINATOR);
    return (order != 0) ? order : ((one->first < other->first) ? -1 : ((one->first > other->first) ? 1 : 0));
}

// The synonyms of `table`, each group of more than one word a finding in `findings`. `keyed` holds room for each row
static void lng_synonyms_found(const LngTable *table, LngKeyed *keyed, LngNotes *findings)
{
    unsigned long long grouped = 0ULL;
    for (unsigned int row = 0u; row < table->rows; row += 1u)
    {
        LngFew operators;
        lng_operators_of(table, row, &operators);
        if (operators.count == 0u)
        {
            continue;
        }
        VerbaLinea key_line = mmgr_line_over(keyed[grouped].key.text, EMBED_SIZEOF(keyed[grouped].key.text));
        mmgr_line_put(&key_line, lng_cell_or_none(table, row, "type"));
        mmgr_line_put(&key_line, "\x1f");
        lng_words_put(&key_line, operators.word, operators.count, "\x1e");
        mmgr_line_put(&key_line, "\x1f");
        mmgr_line_put(&key_line, lng_cell_or_none(table, row, "bits"));
        mmgr_line_put(&key_line, "\x1f");
        mmgr_line_put(&key_line, lng_cell_or_none(table, row, "signed"));
        mmgr_line_put(&key_line, "\x1f");
        mmgr_line_put(&key_line, lng_cell_or_none(table, row, "c_type"));
        lng_word_kept(&key_line);
        keyed[grouped].row = row;
        grouped += 1ULL;
    }
    lng_keyed_sorted(keyed, grouped);
    LngGroup *const groups = (LngGroup *)lng_taken(platform_cell_taken(
        (grouped + 1ULL) * EMBED_SIZEOF(LngGroup), platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY));
    unsigned long long group_count = 0ULL;
    for (unsigned long long at = 0ULL; at < grouped;)
    {
        unsigned long long end = at + 1ULL;
        while ((end < grouped) &&
               (lng_text_order(keyed[at].key.text, keyed[end].key.text, PLATFORM_TEXT_TO_TERMINATOR) == 0))
        {
            end += 1ULL;
        }
        LngGroup *const group = &groups[group_count];
        VerbaLinea words_line = mmgr_line_over(group->words, EMBED_SIZEOF(group->words));
        for (unsigned long long one = at; one < end; one += 1ULL)
        {
            mmgr_line_put(&words_line, (one == at) ? "" : "\x01");
            mmgr_line_put(&words_line, lng_cell_or_none(table, keyed[one].row, "word"));
        }
        lng_word_kept(&words_line);
        group->start = at;
        group->length = end - at;
        group->first = keyed[at].row;
        group_count += 1ULL;
        at = end;
    }
    lng_sorted(groups, group_count, EMBED_SIZEOF(LngGroup), lng_group_order);
    for (unsigned long long at = 0ULL; at < group_count; at += 1ULL)
    {
        if (groups[at].length <= 1ULL)
        {
            continue;
        }
        LngFew operators;
        lng_operators_of(table, groups[at].first, &operators);
        VerbaLinea *const note = lng_note_line(findings);
        for (unsigned long long one = 0ULL; one < groups[at].length; one += 1ULL)
        {
            mmgr_line_put(note, (one == 0ULL) ? "" : ", ");
            mmgr_line_put(note, lng_cell_or_none(table, keyed[groups[at].start + one].row, "word"));
        }
        mmgr_line_put(note, " are ");
        mmgr_line_put(note, lng_cell_or_none(table, groups[at].first, "type"));
        mmgr_line_put(note, " words that all mean ");
        lng_words_put(note, operators.word, operators.count, " ");
        lng_note_ended(findings);
    }
    platform_cell_released(groups, platform_place_g_program_owner);
}

void lng_table_findings(const LngTable *table, LngNotes *findings)
{
    LngKeyed *const keyed = lng_keyed_taken(table->rows);
    lng_synonyms_found(table, keyed, findings);
    // a word of the transpiler and a target's word of the same letters are two words. The check reads each word in
    // its target, and a run of one word and target holds its rows in their order
    for (unsigned int row = 0u; row < table->rows; row += 1u)
    {
        VerbaLinea key_line = mmgr_line_over(keyed[row].key.text, EMBED_SIZEOF(keyed[row].key.text));
        mmgr_line_put(&key_line, lng_cell_or_none(table, row, "word"));
        mmgr_line_put(&key_line, "\x1f");
        mmgr_line_put(&key_line, lng_cell_or_none(table, row, "target"));
        lng_word_kept(&key_line);
        keyed[row].row = row;
    }
    lng_keyed_sorted(keyed, table->rows);
    for (unsigned int at = 0u; at < table->rows;)
    {
        unsigned int end = at + 1u;
        while ((end < table->rows) &&
               (lng_text_order(keyed[at].key.text, keyed[end].key.text, PLATFORM_TEXT_TO_TERMINATOR) == 0))
        {
            end += 1u;
        }
        if ((end - at) > 1u)
        {
            const unsigned int first = keyed[at].row;
            const char *const target = lng_cell_or_none(table, first, "target");
            VerbaLinea *const note = lng_note_line(findings);
            mmgr_line_put(note, lng_cell_or_none(table, first, "word"));
            mmgr_line_put(note, (target[0] != '\0') ? " of " : "");
            mmgr_line_put(note, target);
            mmgr_line_put(note, " is ");
            for (unsigned int one = at; one < end; one += 1u)
            {
                LngFew operators;
                lng_operators_of(table, keyed[one].row, &operators);
                mmgr_line_put(note, (one == at) ? "" : " and ");
                mmgr_line_put(note, lng_cell_or_none(table, keyed[one].row, "type"));
                mmgr_line_put(note, " meaning ");
                if (operators.count == 0u)
                {
                    mmgr_line_put(note, "no operator");
                }
                lng_words_put(note, operators.word, operators.count, " ");
            }
            lng_note_ended(findings);
        }
        at = end;
    }
    platform_cell_released(keyed, platform_place_g_program_owner);
}

// ---- the words of the tree ----

unsigned long long lng_schema_forms(const char *text, LngWord *names)
{
    static const char s_form[] = "form_(";
    unsigned long long count = 0ULL;
    const char *at = EMBED_CALL(cellul.find, CatenaFinitaCfg, .src = text, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                                .other = s_form, .other_cap = PLATFORM_TEXT_TO_TERMINATOR, .ci = EMBED_FALSE);
    while (at != EMBED_NULL)
    {
        const char *const upper = at + (EMBED_SIZEOF(s_form) - 1u);
        const embed_word uppers =
            EMBED_CALL(cellul.span, CatenaFinitaCfg, .src = upper, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                       .other = "ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789_");
        const char *next = at + 1;
        if ((uppers != 0u) && (lng_text_order(&upper[uppers], ", \"", (embed_word)(3u)) == 0))
        {
            const char *const name = &upper[uppers + 3u];
            const embed_word length =
                EMBED_CALL(cellul.span, CatenaFinitaCfg, .src = name, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                           .other = "abcdefghijklmnopqrstuvwxyz0123456789_");
            if ((length != 0u) && (name[length] == '"'))
            {
                if (names != EMBED_NULL)
                {
                    lng_word_set(&names[count], name, length);
                }
                count += 1ULL;
                next = &name[length + 1u];
            }
        }
        at = EMBED_CALL(cellul.find, CatenaFinitaCfg, .src = next, .cap = PLATFORM_TEXT_TO_TERMINATOR, .other = s_form,
                        .other_cap = PLATFORM_TEXT_TO_TERMINATOR, .ci = EMBED_FALSE);
    }
    return count;
}

// 1 where a name in braces, `{name}` or `{name:<digits>}`, starts at `at` of `text`, with the name's start and length
// and the place past the braces
static int lng_braced_at(const char *text, embed_word at, embed_word *name, embed_word *length, embed_word *past)
{
    if (text[at] != '{')
    {
        return 0;
    }
    const embed_word characters = EMBED_CALL(cellul.span, CatenaFinitaCfg, .src = &text[at + 1u],
                                             .cap = PLATFORM_TEXT_TO_TERMINATOR, .other = s_lower);
    if (characters == 0u)
    {
        return 0;
    }
    embed_word end = at + 1u + characters;
    if (text[end] == ':')
    {
        const embed_word digits = EMBED_CALL(cellul.span, CatenaFinitaCfg, .src = &text[end + 1u],
                                             .cap = PLATFORM_TEXT_TO_TERMINATOR, .other = "0123456789");
        end = ((digits != 0u) && (text[end + 1u + digits] == '}')) ? (end + 1u + digits) : end;
    }
    if (text[end] != '}')
    {
        return 0;
    }
    *name = at + 1u;
    *length = characters;
    *past = end + 1u;
    return 1;
}

// The names a token of a construct body uses, put after the words of `names`. They are the token where it is a
// name, or each name in braces in it. The walk jumps from one open brace to the next
static void lng_braced_names(const char *token, LngFew *names)
{
    const embed_word whole = EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = token, .cap = PLATFORM_TEXT_TO_TERMINATOR);
    if ((whole != 0u) && (EMBED_CALL(cellul.span, CatenaFinitaCfg, .src = token, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                                     .other = s_lower) == whole))
    {
        lng_few_add(names, token, whole);
        return;
    }
    const char *brace =
        EMBED_CALL(cellul.chr, CatenaFinitaCfg, .src = token, .cap = PLATFORM_TEXT_TO_TERMINATOR, .byte = '{');
    while (brace != EMBED_NULL)
    {
        embed_word name = 0u;
        embed_word length = 0u;
        embed_word past = 0u;
        // the brace lies inside the token, at or above its start
        const embed_word at = (embed_word)(brace - token);
        const int braced = lng_braced_at(token, at, &name, &length, &past);
        if (braced)
        {
            lng_few_add(names, &token[name], length);
        }
        const embed_word next = braced ? past : (at + 1u);
        brace = EMBED_CALL(cellul.chr, CatenaFinitaCfg, .src = &token[next], .cap = PLATFORM_TEXT_TO_TERMINATOR,
                           .byte = '{');
    }
}

// The next word of the `length` characters at `text`, apart by space, from the place `at`, into `token`. The place
// moves past the word. The answer is 1, or 0 where no word stays
static int lng_token_next(const char *text, embed_word length, embed_word *at, LngWord *token)
{
    if (*at < length)
    {
        *at += EMBED_CALL(cellul.span, CatenaFinitaCfg, .src = &text[*at], .cap = length - *at, .other = s_space);
    }
    if (*at >= length)
    {
        return 0;
    }
    const embed_word word =
        EMBED_CALL(cellul.span_not, CatenaFinitaCfg, .src = &text[*at], .cap = length - *at, .other = s_space);
    if (word == 0u)
    {
        return 0;
    }
    lng_word_set(token, &text[*at], word);
    *at += word;
    return 1;
}

// every word of `name` used at `where`, counted or put in `used`
static void lng_use(LngUses *used, const char *name, const char *where)
{
    LngFew words;
    words.count = 0u;
    lng_words_of(name, &words);
    for (unsigned int at = 0u; at < words.count; at += 1u)
    {
        lng_uses_put(used, words.word[at].text,
                     EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = words.word[at].text, .cap = EMBED_SIZEOF(LngWord)),
                     where);
    }
}

// the place of line `number` of the file at `path`, into `where`
static void lng_where(const char *path, unsigned int number, char *where, embed_word capacity)
{
    VerbaLinea where_line = mmgr_line_over(where, capacity);
    mmgr_line_put(&where_line, path);
    mmgr_line_put(&where_line, ":");
    mmgr_line_decimal(&where_line, number, 1u);
    lng_word_kept(&where_line);
}

// every use of a word of a ruleset at `path`, `lines` of its lines at `line`, counted or put in `used`
static void lng_ruleset_walk(const char *path, const char *const *line, unsigned int lines, LngUses *used)
{
    int inside = 0;
    for (unsigned int number = 1u; number <= lines; number += 1u)
    {
        const char *const text = line[number - 1u];
        if ((text[0] == '\0') || (text[0] == '#'))
        {
            continue;
        }
        // the walk steps from one token of the line to the next and keeps only the first and the one it reads
        embed_word length = EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = text, .cap = PLATFORM_TEXT_TO_TERMINATOR);
        embed_word place = 0u;
        LngWord first;
        LngWord token;
        if (!lng_token_next(text, length, &place, &first))
        {
            continue;
        }
        static const char *const s_written[3] = {"form", "err", "nop"};
        if (lng_one_of(first.text, s_written, 3u))
        {
            // a form's text, after its first `=`, is no word of the ruleset
            length = EMBED_CALL(cellul.span_not, CatenaFinitaCfg, .src = text, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                                .other = "=");
        }
        char where[LNG_WHERE_BYTES];
        lng_where(path, number, where, EMBED_SIZEOF(where));
        if (inside && (!EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = first.text, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                                   .other = "end", .ci = EMBED_FALSE)))
        {
            lng_use(used, first.text, where);
            while (lng_token_next(text, length, &place, &token))
            {
                LngFew names;
                names.count = 0u;
                lng_braced_names(token.text, &names);
                for (unsigned int name = 0u; name < names.count; name += 1u)
                {
                    lng_use(used, names.word[name].text, where);
                }
            }
            continue;
        }
        lng_use(used, first.text, where);
        static const char *const s_naming[4] = {"form", "err", "nop", "construct"};
        static const char *const s_named[3] = {"bank", "fixed", "header"};
        if (lng_one_of(first.text, s_naming, 4u))
        {
            while (lng_token_next(text, length, &place, &token))
            {
                lng_use(used, token.text, where);
            }
        }
        else if (lng_one_of(first.text, s_named, 3u) && lng_token_next(text, length, &place, &token))
        {
            lng_use(used, token.text, where);
        }
        inside = (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = first.text, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                             .other = "construct", .ci = EMBED_FALSE)) ||
                 (inside && (!EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = first.text,
                                         .cap = PLATFORM_TEXT_TO_TERMINATOR, .other = "end", .ci = EMBED_FALSE)));
    }
}

void lng_ruleset_words(const char *path, const char *const *line, unsigned int lines, LngUses *used)
{
    lng_ruleset_walk(path, line, lines, used);
    lng_uses_taken(used);
    lng_ruleset_walk(path, line, lines, used);
    lng_uses_settled(used);
}

// the two cells of `lines` taken for `count` lines of `bytes` bytes at most, each line's terminator among them
static void lng_lines_taken(LngLines *lines, unsigned int count, embed_word bytes)
{
    lines->text =
        (char *)lng_taken(platform_cell_taken(bytes + 1u, platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY));
    lines->line =
        (const char **)lng_taken(platform_cell_taken(((embed_word)count + 1u) * EMBED_SIZEOF(const char *),
                                                     platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY));
    lines->count = count;
}

// the `length` bytes at `from` put into the texts of `lines` at `*at`, and `*at` past them
static void lng_part_put(LngLines *lines, embed_word capacity, embed_word *at, const char *from, embed_word length)
{
    *at = verba_textus.put_n(
        &(VerbaTextusCfg){.out = lines->text, .cap = capacity, .at = *at, .text = from, .text_len = length});
}

// Each line of `file` cut at the blocks of the ruleset's language (klang.h). The part of a line in the text of a
// block goes into `inside`. The part outside every block goes into `outside`, and a block's opener and closer are
// part of the block. Each of the two that is not EMBED_NULL gets one text for each line, and "" where the line has no
// such part. The two give back their cells through lng_lines_ended
static void lng_block_parts(KfileLines *file, LngLines *inside, LngLines *outside)
{
    // the lines joined, each ended by a newline, and where each starts. The entry past the last line is where the
    // text ends
    static char s_text_bytes[QRY_WRITER_RING_BYTES / 2ULL];
    embed_word length = 0u;
    embed_word *const starts =
        (embed_word *)lng_taken(platform_cell_cleared((embed_word)file->lines + 1u, EMBED_SIZEOF(embed_word),
                                                      platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY));
    KfileLinesWalk walk = {0};
    for (unsigned int at = 0u; at < file->lines; at += 1u)
    {
        const char *const line = kfile_lines_line(file, &walk, at);
        if (line == EMBED_NULL)
        {
            lng_refused("a line of the file passes KFILE_LINE_BYTES");
        }
        starts[at] = length;
        length = verba_textus.put(
            &(VerbaTextusCfg){.out = s_text_bytes, .cap = EMBED_SIZEOF(s_text_bytes), .at = length, .text = line});
        length = verba_littera.ch(
            &(VerbaLitteraCfg){.out = s_text_bytes, .cap = EMBED_SIZEOF(s_text_bytes), .at = length, .ch = '\n'});
    }
    kfile_lines_walk_end(&walk);
    starts[file->lines] = length;
    if (!verba_finis.ok(&(VerbaFinisCfg){.cap = EMBED_SIZEOF(s_text_bytes), .at = length}))
    {
        lng_refused("the lines of the file pass the bytes of its join");
    }
    // the blocks counted, then taken once at their count, then found again into the cell
    unsigned int blocks = 0u;
    embed_word from = 0u;
    KlangBlock found;
    while (klang_block_find(s_text_bytes, length, from, "krs", &found))
    {
        blocks += 1u;
        from = found.closed;
    }
    KlangBlock *const block = (KlangBlock *)lng_taken(platform_cell_taken(
        ((embed_word)blocks + 1u) * EMBED_SIZEOF(KlangBlock), platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY));
    from = 0u;
    for (unsigned int at = 0u; (at < blocks) && klang_block_find(s_text_bytes, length, from, "krs", &block[at]);
         at += 1u)
    {
        from = block[at].closed;
    }
    // each part is at most its line, and each line ends in one terminator
    const embed_word capacity = length + 1u;
    if (inside != EMBED_NULL)
    {
        lng_lines_taken(inside, file->lines, capacity);
    }
    if (outside != EMBED_NULL)
    {
        lng_lines_taken(outside, file->lines, capacity);
    }
    embed_word in = 0u;
    embed_word out = 0u;
    for (unsigned int at = 0u; at < file->lines; at += 1u)
    {
        const embed_word start = starts[at];
        // the line ends before the newline that the join put after it
        const embed_word end = starts[at + 1u] - 1u;
        const embed_word in_start = in;
        const embed_word out_start = out;
        embed_word cursor = start;
        for (unsigned int one = 0u; one < blocks; one += 1u)
        {
            const embed_word low = (block[one].text > start) ? block[one].text : start;
            const embed_word high = (block[one].text_end < end) ? block[one].text_end : end;
            if ((inside != EMBED_NULL) && (low < high))
            {
                lng_part_put(inside, capacity, &in, &s_text_bytes[low], high - low);
            }
            if ((block[one].closed <= cursor) || (block[one].opened >= end))
            {
                continue;
            }
            if ((outside != EMBED_NULL) && (block[one].opened > cursor))
            {
                lng_part_put(outside, capacity, &out, &s_text_bytes[cursor], block[one].opened - cursor);
            }
            cursor = (block[one].closed < end) ? block[one].closed : end;
        }
        if ((outside != EMBED_NULL) && (cursor < end))
        {
            lng_part_put(outside, capacity, &out, &s_text_bytes[cursor], end - cursor);
        }
        if (inside != EMBED_NULL)
        {
            inside->text[in] = '\0';
            inside->line[at] = &inside->text[in_start];
            in += 1u;
        }
        if (outside != EMBED_NULL)
        {
            outside->text[out] = '\0';
            outside->line[at] = &outside->text[out_start];
            out += 1u;
        }
    }
    platform_cell_released(block, platform_place_g_program_owner);
    platform_cell_released(starts, platform_place_g_program_owner);
}

void lng_ruleset_lines(KfileLines *file, LngLines *lines)
{
    lng_block_parts(file, lines, EMBED_NULL);
}

// every match of "folds the <fold> put for <put>" in `line`, the two put after the words of `folds` and `puts`
static void lng_folds(const char *line, LngFew *folds, LngFew *puts)
{
    static const char s_folds[] = "folds the ";
    static const char s_put[] = " put for ";
    const char *at = EMBED_CALL(cellul.find, CatenaFinitaCfg, .src = line, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                                .other = s_folds, .other_cap = PLATFORM_TEXT_TO_TERMINATOR, .ci = EMBED_FALSE);
    while (at != EMBED_NULL)
    {
        const char *const fold = at + (EMBED_SIZEOF(s_folds) - 1u);
        const embed_word fold_length = EMBED_CALL(cellul.span_not, CatenaFinitaCfg, .src = fold,
                                                  .cap = PLATFORM_TEXT_TO_TERMINATOR, .other = s_space);
        const char *next = at + 1;
        if ((fold_length != 0u) &&
            (lng_text_order(&fold[fold_length], s_put, (embed_word)(EMBED_SIZEOF(s_put) - 1u)) == 0))
        {
            const char *const put = &fold[fold_length + (EMBED_SIZEOF(s_put) - 1u)];
            const embed_word put_length = EMBED_CALL(cellul.span_not, CatenaFinitaCfg, .src = put,
                                                     .cap = PLATFORM_TEXT_TO_TERMINATOR, .other = s_space);
            if (put_length != 0u)
            {
                lng_few_add(folds, fold, fold_length);
                lng_few_add(puts, put, put_length);
                next = &put[put_length];
            }
        }
        at = EMBED_CALL(cellul.find, CatenaFinitaCfg, .src = next, .cap = PLATFORM_TEXT_TO_TERMINATOR, .other = s_folds,
                        .other_cap = PLATFORM_TEXT_TO_TERMINATOR, .ci = EMBED_FALSE);
    }
}

// every use of a word of a ksc at `path`, the ksc's own lines `outside`, counted or put in `used`
static void lng_ksc_walk(const char *path, const LngLines *outside, LngUses *used)
{
    for (unsigned int at = 0u; at < outside->count; at += 1u)
    {
        const char *const line = outside->line[at];
        Who who;
        int named_found = 0;
        if ((line[0] == '\0') || (line[0] == '#') || kfile_lines_who_line(line, &who, &named_found))
        {
            continue;
        }
        // the first four tokens of the line, the most that the walk reads; `tokens` counts those found
        const embed_word length =
            EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = line, .cap = PLATFORM_TEXT_TO_TERMINATOR);
        embed_word place = 0u;
        LngWord token[4];
        unsigned int tokens = 0u;
        while ((tokens < 4u) && lng_token_next(line, length, &place, &token[tokens]))
        {
            tokens += 1u;
        }
        if (tokens == 0u)
        {
            continue;
        }
        char where[LNG_WHERE_BYTES];
        lng_where(path, at + 1u, where, EMBED_SIZEOF(where));
        lng_use(used, token[0].text, where);
        static const char *const s_naming[4] = {"channel", "class", "count", "compile"};
        if (lng_one_of(token[0].text, s_naming, 4u) && (tokens > 1u))
        {
            lng_use(used, token[1].text, where);
        }
        if ((EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = token[0].text, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                        .other = "count", .ci = EMBED_FALSE)) &&
            (tokens > 2u))
        {
            lng_uses_put(used, token[2].text,
                         EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = token[2].text, .cap = EMBED_SIZEOF(LngWord)),
                         where);
        }
        if ((EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = token[0].text, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                        .other = "compile", .ci = EMBED_FALSE)) &&
            (tokens > 3u))
        {
            LngFew folds;
            LngFew puts;
            folds.count = 0u;
            puts.count = 0u;
            lng_folds(line, &folds, &puts);
            // the fourth word, its colons at its end cut
            char *const named = token[3].text;
            embed_word count = EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = named, .cap = EMBED_SIZEOF(LngWord));
            while ((count != 0u) && (named[count - 1u] == ':'))
            {
                count -= 1u;
            }
            named[count] = '\0';
            for (unsigned int fold = 0u; fold < folds.count; fold += 1u)
            {
                lng_use(used, folds.word[fold].text, where);
                lng_use(used, puts.word[fold].text, where);
                lng_use(used, named, where);
            }
        }
    }
}

void lng_ksc_words(const char *path, KfileLines *file, LngUses *used)
{
    LngLines outside = {EMBED_NULL, EMBED_NULL, 0u};
    lng_block_parts(file, EMBED_NULL, &outside);
    lng_ksc_walk(path, &outside, used);
    lng_uses_taken(used);
    lng_ksc_walk(path, &outside, used);
    lng_uses_settled(used);
    lng_lines_ended(&outside);
}

// Every name in backticks, `[a-z_]+`, of the `length` characters at `text`, put into `words` where it is not
// EMBED_NULL. The walk jumps from one backtick to the next. The answer is the count of names
static unsigned long long lng_ticked(const char *text, embed_word length, LngWord *words)
{
    unsigned long long count = 0ULL;
    embed_word at = 0u;
    while (at < length)
    {
        const char *const tick =
            (const char *)EMBED_CALL(memor.chr, MemoriaCfg, .src = &text[at], .bytes = length - at, .val = '`');
        if (tick == EMBED_NULL)
        {
            return count;
        }
        // the tick lies inside the text, at or above `at`
        const embed_word place = (embed_word)(tick - text);
        const embed_word characters = ((place + 1u) < length)
                                          ? EMBED_CALL(cellul.span, CatenaFinitaCfg, .src = &text[place + 1u],
                                                       .cap = length - place - 1u, .other = s_lower)
                                          : 0u;
        if ((characters != 0u) && ((place + 1u + characters) < length) && (text[place + 1u + characters] == '`'))
        {
            if (words != EMBED_NULL)
            {
                lng_word_set(&words[count], &text[place + 1u], characters);
            }
            count += 1ULL;
            at = place + characters + 2u;
        }
        else
        {
            at = place + 1u;
        }
    }
    return count;
}

// The part of the `length` characters at `text` after their `field`th `mark`, to the next mark or to their end. The
// result is 1 with its start and length, or 0 where they contain fewer marks. The walk jumps between the marks
static int lng_field(const char *text, embed_word length, char mark, unsigned int field, embed_word *start,
                     embed_word *size)
{
    embed_word at = 0u;
    for (unsigned int passed = 0u; passed < field; passed += 1u)
    {
        const char *const found = (const char *)EMBED_CALL(memor.chr, MemoriaCfg, .src = &text[at],
                                                           .bytes = length - at, .val = (embed_u8)mark);
        if (found == EMBED_NULL)
        {
            return 0;
        }
        // the mark lies inside the text, at or above `at`
        at = (embed_word)(found - text) + 1u;
    }
    const char *const next =
        (const char *)EMBED_CALL(memor.chr, MemoriaCfg, .src = &text[at], .bytes = length - at, .val = (embed_u8)mark);
    *start = at;
    // the next mark lies inside the text, at or above `at`
    *size = (next != EMBED_NULL) ? (embed_word)(next - &text[at]) : (length - at);
    return 1;
}

// The words gnascor's word map, `text`, lists under one type, put into `words` where it is not EMBED_NULL. `type` is 0
// for the things, 1 for the `doing` words and 2 for the `gluing` words. The answer is their count
static unsigned long long lng_gnascor_walk(const char *text, unsigned int type, LngWord *words)
{
    const char *const things =
        EMBED_CALL(cellul.find, CatenaFinitaCfg, .src = text, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                   .other = "**Thing words.**", .other_cap = PLATFORM_TEXT_TO_TERMINATOR, .ci = EMBED_FALSE);
    const char *const doings =
        EMBED_CALL(cellul.find, CatenaFinitaCfg, .src = text, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                   .other = "**Doing words.**", .other_cap = PLATFORM_TEXT_TO_TERMINATOR, .ci = EMBED_FALSE);
    const char *const gluings =
        EMBED_CALL(cellul.find, CatenaFinitaCfg, .src = text, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                   .other = "**Gluing words.**", .other_cap = PLATFORM_TEXT_TO_TERMINATOR, .ci = EMBED_FALSE);
    if ((things == EMBED_NULL) || (doings == EMBED_NULL) || (gluings == EMBED_NULL))
    {
        return 0ULL;
    }
    unsigned long long count = 0ULL;
    embed_word start = 0u;
    embed_word size = 0u;
    if (type == 0u)
    {
        const char *line = things;
        while (line < doings)
        {
            // the section lies before the `doing` words, and each line inside it
            const embed_word rest = (embed_word)(doings - line);
            const char *const newline = EMBED_CALL(memor.chr, MemoriaCfg, .src = line, .bytes = rest, .val = '\n');
            const embed_word length = (newline != EMBED_NULL) ? (embed_word)(newline - line) : rest;
            if ((EMBED_CALL(cellul.starts, CatenaFinitaCfg, .src = line, .cap = length, .other = "| ",
                            .ci = EMBED_FALSE)) &&
                (EMBED_CALL(cellul.find, CatenaFinitaCfg, .src = line, .cap = length, .other = "---",
                            .other_cap = PLATFORM_TEXT_TO_TERMINATOR, .ci = EMBED_FALSE) == EMBED_NULL) &&
                (EMBED_CALL(cellul.find, CatenaFinitaCfg, .src = line, .cap = length, .other = "| type |",
                            .other_cap = PLATFORM_TEXT_TO_TERMINATOR, .ci = EMBED_FALSE) == EMBED_NULL) &&
                lng_field(line, length, '|', 2u, &start, &size))
            {
                count += lng_ticked(&line[start], size, (words != EMBED_NULL) ? &words[count] : EMBED_NULL);
            }
            line += length + 1u;
        }
        return count;
    }
    if (type == 1u)
    {
        if (gluings <= doings)
        {
            return 0ULL;
        }
        // the `gluing` words come after the `doing` words
        const embed_word rest = (embed_word)(gluings - doings);
        const char *const newline = EMBED_CALL(memor.chr, MemoriaCfg, .src = doings, .bytes = rest, .val = '\n');
        return lng_ticked(doings, (newline != EMBED_NULL) ? (embed_word)(newline - doings) : rest, words);
    }
    const embed_word length =
        EMBED_CALL(cellul.span_not, CatenaFinitaCfg, .src = gluings, .cap = PLATFORM_TEXT_TO_TERMINATOR, .other = "\n");
    return lng_field(gluings, length, '.', 1u, &start, &size) ? lng_ticked(&gluings[start], size, words) : 0ULL;
}

void lng_gnascor_lists(const char *text, LngWords *thing, LngWords *doing, LngWords *gluing)
{
    LngWords *const sets[3] = {thing, doing, gluing};
    for (unsigned int type = 0u; type < 3u; type += 1u)
    {
        const unsigned long long count = lng_gnascor_walk(text, type, EMBED_NULL);
        sets[type]->word = lng_words_taken(count);
        (void)lng_gnascor_walk(text, type, sets[type]->word);
        sets[type]->count = lng_words_settled(sets[type]->word, count);
    }
}

// The length of a literal or a name at `text`, or 0 where none starts there. It reads a name in braces, a C name, a
// hex number with its u, or a decimal number with its suffix
static embed_word lng_literal_at(const char *text)
{
    embed_word name = 0u;
    embed_word length = 0u;
    embed_word past = 0u;
    if (lng_braced_at(text, 0u, &name, &length, &past))
    {
        return past;
    }
    static const char s_name_start[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz_";
    // Explicit cast reads the character as the byte that the search takes
    if ((text[0] != '\0') && (EMBED_CALL(cellul.chr, CatenaFinitaCfg, .src = s_name_start,
                                         .cap = PLATFORM_TEXT_TO_TERMINATOR, .byte = (embed_u8)text[0]) != EMBED_NULL))
    {
        return 1u + EMBED_CALL(cellul.span, CatenaFinitaCfg, .src = &text[1], .cap = PLATFORM_TEXT_TO_TERMINATOR,
                               .other = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz_0123456789");
    }
    if ((text[0] == '0') && (text[1] == 'x'))
    {
        const embed_word digits = EMBED_CALL(cellul.span, CatenaFinitaCfg, .src = &text[2],
                                             .cap = PLATFORM_TEXT_TO_TERMINATOR, .other = "0123456789abcdefABCDEF");
        if (digits != 0u)
        {
            return 2u + digits + ((text[2u + digits] == 'u') ? 1u : 0u);
        }
    }
    const embed_word digits = EMBED_CALL(cellul.span, CatenaFinitaCfg, .src = text, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                                         .other = "0123456789");
    if (digits == 0u)
    {
        return 0u;
    }
    static const char *const s_suffix[5] = {"ull", "ul", "u", "ll", "l"};
    for (unsigned int at = 0u; at < 5u; at += 1u)
    {
        const embed_word suffix =
            EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = s_suffix[at], .cap = PLATFORM_TEXT_TO_TERMINATOR);
        if (lng_text_order(&text[digits], s_suffix[at], (embed_word)(suffix)) == 0)
        {
            return digits + suffix;
        }
    }
    return digits;
}

// the operator the punctuator `punctuator` writes: a compound assignment its operator, every other punctuator itself
static void lng_punctuator_operator(const char *punctuator, LngWord *operator_word)
{
    const embed_word length =
        EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = punctuator, .cap = PLATFORM_TEXT_TO_TERMINATOR);
    static const char *const s_compared[4] = {"<=", ">=", "==", "!="};
    // a compound assignment of C ends in one `=`, and its operator is the rest
    const int compound = (length > 1u) && (punctuator[length - 1u] == '=') && !lng_one_of(punctuator, s_compared, 4u);
    lng_word_set(operator_word, punctuator, compound ? (length - 1u) : length);
}

void lng_c_operators(const char *text, LngFew *operators)
{
    operators->count = 0u;
    const embed_word length = EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = text, .cap = PLATFORM_TEXT_TO_TERMINATOR);
    // The text with each written newline a newline, then each note from `//` to the next backslash cut, then each
    // literal and name a space. Each of the three is a cell of the temporary tier that the call gives back
    char *const unescaped =
        (char *)lng_taken(platform_cell_taken(length + 1u, platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY));
    embed_word size = 0u;
    for (embed_word at = 0u; at < length;)
    {
        const char *const slash =
            (const char *)EMBED_CALL(memor.chr, MemoriaCfg, .src = &text[at], .bytes = length - at, .val = '\\');
        // the backslash lies inside the text, at or above `at`
        const embed_word plain = (slash != EMBED_NULL) ? (embed_word)(slash - &text[at]) : (length - at);
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = &unescaped[size], .src = &text[at], .bytes = plain);
        size += plain;
        at += plain;
        if (at < length)
        {
            const int newline = (text[at + 1u] == 'n');
            unescaped[size] = newline ? '\n' : '\\';
            size += 1u;
            at += newline ? 2u : 1u;
        }
    }
    unescaped[size] = '\0';
    char *const unnoted =
        (char *)lng_taken(platform_cell_taken(size + 1u, platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY));
    embed_word copied = 0u;
    for (embed_word at = 0u; at < size;)
    {
        const char *const note = EMBED_CALL(cellul.find, CatenaFinitaCfg, .src = &unescaped[at], .cap = size - at,
                                            .other = "//", .other_cap = PLATFORM_TEXT_TO_TERMINATOR, .ci = EMBED_FALSE);
        // the note lies inside the text, at or above `at`
        const embed_word plain = (note != EMBED_NULL) ? (embed_word)(note - &unescaped[at]) : (size - at);
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = &unnoted[copied], .src = &unescaped[at], .bytes = plain);
        copied += plain;
        at += plain;
        if (at < size)
        {
            at += 2u + EMBED_CALL(cellul.span_not, CatenaFinitaCfg, .src = &unescaped[at + 2u],
                                  .cap = PLATFORM_TEXT_TO_TERMINATOR, .other = "\\");
        }
    }
    unnoted[copied] = '\0';
    char *const stripped =
        (char *)lng_taken(platform_cell_taken(copied + 1u, platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY));
    embed_word left = 0u;
    for (embed_word at = 0u; at < copied;)
    {
        const embed_word literal = lng_literal_at(&unnoted[at]);
        stripped[left] = (literal != 0u) ? ' ' : unnoted[at];
        left += 1u;
        at += (literal != 0u) ? literal : 1u;
    }
    stripped[left] = '\0';

    // each punctuator the text writes, marked once at its place among C's punctuators
    unsigned char seen[LNG_PUNCTUATORS] = {0u};
    for (embed_word at = 0u; at < left;)
    {
        at += EMBED_CALL(cellul.span, CatenaFinitaCfg, .src = &stripped[at], .cap = left - at, .other = s_space);
        if (at >= left)
        {
            break;
        }
        unsigned int which = 0u;
        while ((which < LNG_PUNCTUATORS) &&
               (lng_text_order(&stripped[at], s_punctuators[which],
                               (embed_word)(EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = s_punctuators[which],
                                                       .cap = PLATFORM_TEXT_TO_TERMINATOR))) != 0))
        {
            which += 1u;
        }
        if (which == LNG_PUNCTUATORS)
        {
            at += 1u;
            continue;
        }
        seen[which] = 1u;
        at += EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = s_punctuators[which], .cap = PLATFORM_TEXT_TO_TERMINATOR);
    }
    for (unsigned int which = 0u; which < LNG_PUNCTUATORS; which += 1u)
    {
        LngWord operator_word;
        lng_punctuator_operator(s_punctuators[which], &operator_word);
        if ((seen[which] != 0u) && lng_one_of(operator_word.text, s_lng_checked, LNG_CHECKED))
        {
            lng_few_add(
                operators, operator_word.text,
                EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = operator_word.text, .cap = EMBED_SIZEOF(LngWord)));
        }
    }
    lng_few_settled(operators);
    platform_cell_released(stripped, platform_place_g_program_owner);
    platform_cell_released(unnoted, platform_place_g_program_owner);
    platform_cell_released(unescaped, platform_place_g_program_owner);
}

// The checks of the language tables against the forms, against each other and against the
// targets. It also holds the files of the tree that the checks read, and the anchors of the forms.
//
// The check counts each set and each map first, takes it once at its count, fills it and sorts it once, as lng.c
// describes. A map of a key to a set holds pairs, and a run of one key is its set.

// the operator C writes for `operator_text`
static const char *lng_family(const char *operator_text)
{
    for (unsigned int at = 0u; at < LNG_FAMILY; at += 1u)
    {
        if (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = s_lng_family[at][0], .cap = PLATFORM_TEXT_TO_TERMINATOR,
                       .other = operator_text, .ci = EMBED_FALSE))
        {
            return s_lng_family[at][1];
        }
    }
    return operator_text;
}

// the length of the terminated `text`
static embed_word lng_length(const char *text)
{
    return EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = text, .cap = PLATFORM_TEXT_TO_TERMINATOR);
}

// 1 where the terminated texts `left` and `right` hold the same bytes
static int lng_same(const char *left, const char *right)
{
    return EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = left, .cap = PLATFORM_TEXT_TO_TERMINATOR, .other = right,
                      .ci = EMBED_FALSE);
}

// the place past the run of one key that starts at `at` of the `count` sorted pairs at `pairs`
static unsigned long long lng_pairs_end(const LngPair *pairs, unsigned long long count, unsigned long long at)
{
    unsigned long long end = at + 1ULL;
    while ((end < count) && lng_same(pairs[at].key.text, pairs[end].key.text))
    {
        end += 1ULL;
    }
    return end;
}

// a cell of the temporary tier for `count` pairs, which the caller gives back
static LngPair *lng_pairs_taken(unsigned long long count)
{
    return (LngPair *)lng_taken(platform_cell_taken((count + 1ULL) * EMBED_SIZEOF(LngPair),
                                                    platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY));
}

// the pair at `pair` made `key` and `member`
static void lng_pair_set(LngPair *pair, const char *key, const char *member)
{
    lng_word_set(&pair->key, key, lng_length(key));
    lng_word_set(&pair->member, member, lng_length(member));
}

// the members of the `count` pairs at `pairs` put on `line`, `between` between each two
static void lng_members_put(VerbaLinea *line, const LngPair *pairs, unsigned long long count, const char *between)
{
    for (unsigned long long at = 0ULL; at < count; at += 1ULL)
    {
        mmgr_line_put(line, (at == 0ULL) ? "" : between);
        mmgr_line_put(line, pairs[at].member.text);
    }
}

// 1 where the run of `count` pairs at `one` and the run of `other_count` pairs at `other` hold the same members
static int lng_members_same(const LngPair *one, unsigned long long count, const LngPair *other,
                            unsigned long long other_count)
{
    int same = (count == other_count);
    for (unsigned long long at = 0ULL; same && (at < count); at += 1ULL)
    {
        same = lng_same(one[at].member.text, other[at].member.text);
    }
    return same;
}

void lng_form_findings(const LngTable *table, const LngWord *names, const char *const *texts, unsigned long long count,
                       LngNotes *findings)
{
    // The operators each word claims, every row of it taken together, C's operator for each: a pair of the word and
    // the operator. The call counts the pairs, then takes them once and fills them. A target's own word names no form
    // of the transpiler's
    unsigned long long claim_count = 0ULL;
    for (unsigned int row = 0u; row < table->rows; row += 1u)
    {
        if (!lng_row_targeted(table, row))
        {
            LngFew operators;
            lng_operators_of(table, row, &operators);
            claim_count += operators.count;
        }
    }
    LngPair *const claims = lng_pairs_taken(claim_count);
    LngWord *const doing = lng_words_taken(table->rows);
    unsigned long long filled = 0ULL;
    unsigned long long doing_count = 0ULL;
    for (unsigned int row = 0u; row < table->rows; row += 1u)
    {
        if (lng_row_targeted(table, row))
        {
            continue;
        }
        const char *const word = lng_cell_or_none(table, row, "word");
        LngFew operators;
        lng_operators_of(table, row, &operators);
        for (unsigned int at = 0u; at < operators.count; at += 1u)
        {
            lng_pair_set(&claims[filled], word, lng_family(operators.word[at].text));
            filled += 1ULL;
        }
        if (lng_same(lng_cell_or_none(table, row, "type"), "doing"))
        {
            lng_word_set(&doing[doing_count], word, lng_length(word));
            doing_count += 1ULL;
        }
    }
    claim_count = lng_pairs_settled(claims, filled);
    doing_count = lng_words_settled(doing, doing_count);
    for (unsigned long long form = 0ULL; form < count; form += 1ULL)
    {
        const char *const name = names[form].text;
        LngFew words;
        words.count = 0u;
        lng_words_of(name, &words);
        // the operators every word of the name claims, counted over the runs, then taken once, filled and settled
        unsigned long long claimed_count = 0ULL;
        for (unsigned int at = 0u; at < words.count; at += 1u)
        {
            unsigned long long first = 0ULL;
            claimed_count += lng_pairs_run(claims, claim_count, words.word[at].text, &first);
        }
        LngWord *const claimed = lng_words_taken(claimed_count);
        claimed_count = 0ULL;
        for (unsigned int at = 0u; at < words.count; at += 1u)
        {
            unsigned long long first = 0ULL;
            const unsigned long long its = lng_pairs_run(claims, claim_count, words.word[at].text, &first);
            for (unsigned long long one = 0ULL; one < its; one += 1ULL)
            {
                claimed[claimed_count] = claims[first + one].member;
                claimed_count += 1ULL;
            }
        }
        claimed_count = lng_words_settled(claimed, claimed_count);
        LngFew written;
        lng_c_operators(texts[form], &written);
        for (unsigned int at = 0u; at < words.count; at += 1u)
        {
            unsigned long long first = 0ULL;
            const unsigned long long its = lng_pairs_run(claims, claim_count, words.word[at].text, &first);
            // the run holds its members in the order of their bytes, each once, and so does `checked`
            LngFew checked;
            checked.count = 0u;
            for (unsigned long long one = 0ULL; one < its; one += 1ULL)
            {
                const char *const family = claims[first + one].member.text;
                if (lng_one_of(family, s_lng_checked, LNG_CHECKED))
                {
                    lng_few_add(&checked, family, lng_length(family));
                }
            }
            int writes = 0;
            for (unsigned int one = 0u; (one < checked.count) && !writes; one += 1u)
            {
                writes = lng_words_has(written.word, written.count, checked.word[one].text);
            }
            if (lng_words_has(doing, doing_count, words.word[at].text) && (checked.count != 0u) && !writes)
            {
                VerbaLinea *const note = lng_note_line(findings);
                mmgr_line_put(note, name);
                mmgr_line_put(note, " claims ");
                lng_words_put(note, checked.word, checked.count, " ");
                mmgr_line_put(note, " through ");
                mmgr_line_put(note, words.word[at].text);
                mmgr_line_put(note, ", and its form writes none of it");
                lng_note_ended(findings);
            }
        }
        LngFew unclaimed;
        unclaimed.count = 0u;
        for (unsigned int at = 0u; at < written.count; at += 1u)
        {
            if (!lng_words_has(claimed, claimed_count, written.word[at].text))
            {
                unclaimed.word[unclaimed.count] = written.word[at];
                unclaimed.count += 1u;
            }
        }
        if (unclaimed.count != 0u)
        {
            VerbaLinea *const note = lng_note_line(findings);
            mmgr_line_put(note, name);
            mmgr_line_put(note, " writes ");
            lng_words_put(note, unclaimed.word, unclaimed.count, " ");
            mmgr_line_put(note, ", which no word of its name claims");
            lng_note_ended(findings);
        }
        platform_cell_released(claimed, platform_place_g_program_owner);
    }
    platform_cell_released(doing, platform_place_g_program_owner);
    platform_cell_released(claims, platform_place_g_program_owner);
}

// The last row of `table` with the word `word` and the type `type`, or the table's count of rows where none is. A row
// with a target is not a row of the transpiler, and this skips it
static unsigned int lng_row_of(const LngTable *table, const char *word, const char *type)
{
    unsigned int count = 0u;
    const unsigned int *const rows = lng_rows_of(table, "word", word, &count);
    unsigned int found = table->rows;
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        found = (!lng_row_targeted(table, rows[at]) && lng_same(lng_cell_or_none(table, rows[at], "type"), type))
                    ? rows[at]
                    : found;
    }
    return found;
}

// The words of the rows of `table` with no target, into `words`, and the things among them into `things`. Each goes
// in the order of its bytes, each once, and the answers go into `word_count` and `thing_count`
static void lng_own_words(const LngTable *table, LngWord *words, unsigned long long *word_count, LngWord *things,
                          unsigned long long *thing_count)
{
    unsigned long long count = 0ULL;
    unsigned long long thing = 0ULL;
    for (unsigned int row = 0u; row < table->rows; row += 1u)
    {
        if (lng_row_targeted(table, row))
        {
            continue;
        }
        const char *const word = lng_cell_or_none(table, row, "word");
        lng_word_set(&words[count], word, lng_length(word));
        count += 1ULL;
        if (lng_same(lng_cell_or_none(table, row, "type"), "thing"))
        {
            lng_word_set(&things[thing], word, lng_length(word));
            thing += 1ULL;
        }
    }
    *word_count = lng_words_settled(words, count);
    *thing_count = lng_words_settled(things, thing);
}

// The operators each row of `table` marks, as a pair of the operator and the row's word, into `pairs` where it is not
// EMBED_NULL. Where `core` is 1, a row whose type is not `core op` gives none. The answer is the count of pairs
static unsigned long long lng_meanings(const LngTable *table, int core, LngPair *pairs)
{
    unsigned long long count = 0ULL;
    for (unsigned int row = 0u; row < table->rows; row += 1u)
    {
        if (core && !lng_same(lng_cell_or_none(table, row, "type"), "core op"))
        {
            continue;
        }
        LngFew operators;
        lng_operators_of(table, row, &operators);
        for (unsigned int at = 0u; (pairs != EMBED_NULL) && (at < operators.count); at += 1u)
        {
            lng_pair_set(&pairs[count + at], operators.word[at].text, lng_cell_or_none(table, row, "word"));
        }
        count += operators.count;
    }
    return count;
}

// the pairs of `table` that lng_meanings gives, counted, taken once, filled and settled, with their count into `count`
static LngPair *lng_meanings_settled(const LngTable *table, int core, unsigned long long *count)
{
    LngPair *const pairs = lng_pairs_taken(lng_meanings(table, core, EMBED_NULL));
    *count = lng_pairs_settled(pairs, lng_meanings(table, core, pairs));
    return pairs;
}

void lng_hol_check(const LngTable *transpiler, const LngTable *hol, LngNotes *defects, LngNotes *findings)
{
    // the high order language crosses into the transpiler's own words, and no target's word
    LngWord *const words = lng_words_taken(transpiler->rows);
    LngWord *const things = lng_words_taken(transpiler->rows);
    unsigned long long word_count = 0ULL;
    unsigned long long thing_count = 0ULL;
    lng_own_words(transpiler, words, &word_count, things, &thing_count);
    for (unsigned int row = 0u; row < hol->rows; row += 1u)
    {
        const char *const crossed = lng_cell_or_none(hol, row, "transpiler");
        if (crossed[0] == '\0')
        {
            continue;
        }
        const char *const word = lng_cell_or_none(hol, row, "word");
        const char *const bits = lng_cell_or_none(hol, row, "bits");
        const char *const sign = lng_cell_or_none(hol, row, "signed");
        const unsigned int other = lng_row_of(transpiler, crossed, "thing");
        if (!lng_words_has(words, word_count, crossed))
        {
            VerbaLinea *const note = lng_note_line(defects);
            mmgr_line_put(note, word);
            mmgr_line_put(note, " crosses to ");
            mmgr_line_put(note, crossed);
            mmgr_line_put(note, ", which the transpiler has no word for");
            lng_note_ended(defects);
        }
        else if ((other != transpiler->rows) && ((!lng_same(lng_cell_or_none(transpiler, other, "bits"), bits)) ||
                                                 (!lng_same(lng_cell_or_none(transpiler, other, "signed"), sign))))
        {
            VerbaLinea *const note = lng_note_line(defects);
            mmgr_line_put(note, word);
            mmgr_line_put(note, " is ");
            mmgr_line_put(note, bits);
            mmgr_line_put(note, " bits signed ");
            mmgr_line_put(note, sign);
            mmgr_line_put(note, " and crosses to ");
            mmgr_line_put(note, lng_cell_or_none(transpiler, other, "word"));
            mmgr_line_put(note, ", which is ");
            mmgr_line_put(note, lng_cell_or_none(transpiler, other, "bits"));
            mmgr_line_put(note, " bits signed ");
            mmgr_line_put(note, lng_cell_or_none(transpiler, other, "signed"));
            lng_note_ended(defects);
        }
    }
    // the width and sign of each high order type, as one key
    LngWord *const found = lng_words_taken(hol->rows);
    unsigned long long found_count = 0ULL;
    for (unsigned int row = 0u; row < hol->rows; row += 1u)
    {
        if (lng_same(lng_cell_or_none(hol, row, "type"), "type"))
        {
            VerbaLinea width_line = mmgr_line_over(found[found_count].text, EMBED_SIZEOF(found[found_count].text));
            mmgr_line_put(&width_line, lng_cell_or_none(hol, row, "bits"));
            mmgr_line_put(&width_line, "\x1f");
            mmgr_line_put(&width_line, lng_cell_or_none(hol, row, "signed"));
            lng_word_kept(&width_line);
            found_count += 1ULL;
        }
    }
    found_count = lng_words_settled(found, found_count);
    for (unsigned long long at = 0ULL; at < thing_count; at += 1ULL)
    {
        const unsigned int row = lng_row_of(transpiler, things[at].text, "thing");
        const char *const bits = lng_cell_or_none(transpiler, row, "bits");
        const char *const sign = lng_cell_or_none(transpiler, row, "signed");
        LngWord width;
        VerbaLinea width_line = mmgr_line_over(width.text, EMBED_SIZEOF(width.text));
        mmgr_line_put(&width_line, bits);
        mmgr_line_put(&width_line, "\x1f");
        mmgr_line_put(&width_line, sign);
        lng_word_kept(&width_line);
        if (lng_one_of(bits, s_lng_hol_bits, LNG_HOL_BITS) && !lng_words_has(found, found_count, width.text))
        {
            VerbaLinea *const note = lng_note_line(findings);
            mmgr_line_put(note, "the transpiler's ");
            mmgr_line_put(note, things[at].text);
            mmgr_line_put(note, " is ");
            mmgr_line_put(note, bits);
            mmgr_line_put(note, " bits signed ");
            mmgr_line_put(note, sign);
            mmgr_line_put(note, ", and no high order type is");
            lng_note_ended(findings);
        }
    }

    // every operator a row of the high order table marks, each with its words, and the core ops of each
    unsigned long long hol_count = 0ULL;
    LngPair *const hol_means = lng_meanings_settled(hol, 0, &hol_count);
    unsigned long long core_count = 0ULL;
    LngPair *const ops = lng_meanings_settled(hol, 1, &core_count);
    unsigned long long means_count = 0ULL;
    LngPair *const transpiler_means = lng_meanings_settled(transpiler, 0, &means_count);
    for (unsigned long long at = 0ULL; at < means_count;)
    {
        const unsigned long long end = lng_pairs_end(transpiler_means, means_count, at);
        const char *const operator_text = transpiler_means[at].key.text;
        unsigned long long first = 0ULL;
        if ((lng_pairs_run(hol_means, hol_count, operator_text, &first) == 0ULL) &&
            !lng_one_of(operator_text, s_lng_hol_as_c, LNG_HOL_AS_C))
        {
            VerbaLinea *const note = lng_note_line(findings);
            mmgr_line_put(note, "the high order language has no word for ");
            mmgr_line_put(note, operator_text);
            mmgr_line_put(note, ", which the transpiler means by ");
            lng_members_put(note, &transpiler_means[at], end - at, ", ");
            lng_note_ended(findings);
        }
        at = end;
    }
    for (unsigned int row = 0u; row < transpiler->rows; row += 1u)
    {
        if (!lng_same(lng_cell_or_none(transpiler, row, "type"), "doing"))
        {
            continue;
        }
        const char *const word = lng_cell_or_none(transpiler, row, "word");
        LngFew operators;
        lng_operators_of(transpiler, row, &operators);
        for (unsigned int at = 0u; at < operators.count; at += 1u)
        {
            unsigned long long first = 0ULL;
            const unsigned long long core = lng_pairs_run(ops, core_count, operators.word[at].text, &first);
            int named = 0;
            for (unsigned long long one = 0ULL; (one < core) && !named; one += 1ULL)
            {
                named = lng_same(ops[first + one].member.text, word);
            }
            if ((core != 0ULL) && !named)
            {
                VerbaLinea *const note = lng_note_line(findings);
                mmgr_line_put(note, "the transpiler names ");
                mmgr_line_put(note, operators.word[at].text);
                mmgr_line_put(note, " ");
                mmgr_line_put(note, word);
                mmgr_line_put(note, " where the core op is ");
                lng_members_put(note, &ops[first], core, ", ");
                lng_note_ended(findings);
            }
        }
    }
    platform_cell_released(transpiler_means, platform_place_g_program_owner);
    platform_cell_released(ops, platform_place_g_program_owner);
    platform_cell_released(hol_means, platform_place_g_program_owner);
    platform_cell_released(found, platform_place_g_program_owner);
    platform_cell_released(things, platform_place_g_program_owner);
    platform_cell_released(words, platform_place_g_program_owner);
}

const char *lng_arrow_of(const LngTable *table, unsigned int row)
{
    const char *const left = lng_cell_or_none(table, row, "left");
    const char *const right = lng_cell_or_none(table, row, "right");
    if (lng_same(lng_cell_or_none(table, row, "table"), "the branch pair"))
    {
        return "";
    }
    if (lng_same(left, "-") || lng_same(right, "-"))
    {
        return "*>";
    }
    if (!lng_same(left, "=") && !lng_same(right, "="))
    {
        return "x>";
    }
    return "->";
}

// the mirror of `side`, with lead and rite in each other's places
static const char *lng_mirror(const char *side)
{
    return lng_same(side, "lead") ? "rite" : (lng_same(side, "rite") ? "lead" : side);
}

// the `field`th field of `key`, its fields apart by \x1f, into `to`, and "" where the key holds fewer
static void lng_key_field(const char *key, unsigned int field, LngWord *to)
{
    embed_word start = 0u;
    embed_word size = 0u;
    if (!lng_field(key, lng_length(key), '\x1f', field, &start, &size))
    {
        to->text[0] = '\0';
        return;
    }
    lng_word_set(to, &key[start], size);
}

// the past, the present and the table of the row `row` of `table` put on `line` as "past to present in table"
static void lng_transition_put(VerbaLinea *line, const LngTable *table, unsigned int row)
{
    mmgr_line_put(line, lng_cell_or_none(table, row, "past"));
    mmgr_line_put(line, " to ");
    mmgr_line_put(line, lng_cell_or_none(table, row, "present"));
    mmgr_line_put(line, " in ");
    mmgr_line_put(line, lng_cell_or_none(table, row, "table"));
}

// the arrow of each row of `table` that its bits do not give, a defect in `defects`
static void lng_arrows_check(const LngTable *table, LngNotes *defects)
{
    for (unsigned int row = 0u; row < table->rows; row += 1u)
    {
        const char *const arrow = lng_arrow_of(table, row);
        const char *const written = lng_cell(table, row, "arrow");
        const char *const given = (written != EMBED_NULL) ? written : arrow;
        if (!lng_same(given, arrow))
        {
            VerbaLinea *const note = lng_note_line(defects);
            lng_transition_put(note, table, row);
            mmgr_line_put(note, " is written ");
            mmgr_line_put(note, (given[0] != '\0') ? given : "no arrow");
            mmgr_line_put(note, " and its bits give ");
            mmgr_line_put(note, (arrow[0] != '\0') ? arrow : "none");
            lng_note_ended(defects);
        }
    }
}

// each mnemonic of `table` that is also the name of a state, a finding in `findings`
static void lng_states_check(const LngTable *table, LngNotes *findings)
{
    LngWord *const states = lng_words_taken(2ULL * table->rows);
    LngWord *const mnemonics = lng_words_taken(table->rows);
    for (unsigned int row = 0u; row < table->rows; row += 1u)
    {
        const char *const past = lng_cell_or_none(table, row, "past");
        const char *const present = lng_cell_or_none(table, row, "present");
        const char *const mnemonic = lng_cell_or_none(table, row, "mnemonic");
        lng_word_set(&states[2u * row], past, lng_length(past));
        lng_word_set(&states[(2u * row) + 1u], present, lng_length(present));
        lng_word_set(&mnemonics[row], mnemonic, lng_length(mnemonic));
    }
    const unsigned long long state_count = lng_words_settled(states, 2ULL * table->rows);
    const unsigned long long mnemonic_count = lng_words_settled(mnemonics, table->rows);
    for (unsigned long long at = 0ULL; at < mnemonic_count; at += 1ULL)
    {
        if (!lng_words_has(states, state_count, mnemonics[at].text))
        {
            continue;
        }
        unsigned int count = 0u;
        const unsigned int *const rows = lng_rows_of(table, "mnemonic", mnemonics[at].text, &count);
        VerbaLinea *const note = lng_note_line(findings);
        mmgr_line_put(note, mnemonics[at].text);
        mmgr_line_put(note, " is a state and also the mnemonic of ");
        for (unsigned int one = 0u; one < count; one += 1u)
        {
            mmgr_line_put(note, (one == 0u) ? "" : ", ");
            lng_transition_put(note, table, rows[one]);
        }
        lng_note_ended(findings);
    }
    platform_cell_released(mnemonics, platform_place_g_program_owner);
    platform_cell_released(states, platform_place_g_program_owner);
}

// a key of the fields `first`, `second` and `third` apart by \x1f into `to`, the third left out where it is EMBED_NULL
static void lng_key_made(LngWord *to, const char *first, const char *second, const char *third)
{
    VerbaLinea key_line = mmgr_line_over(to->text, EMBED_SIZEOF(to->text));
    mmgr_line_put(&key_line, first);
    mmgr_line_put(&key_line, "\x1f");
    mmgr_line_put(&key_line, second);
    if (third != EMBED_NULL)
    {
        mmgr_line_put(&key_line, "\x1f");
        mmgr_line_put(&key_line, third);
    }
    lng_word_kept(&key_line);
}

// Each transition of the matrices of the `named_count` settled pairs at `named`, named by two tables or more with more
// than one mnemonic, a finding in `findings`. Two matrices share only the mnemonic sync
static void lng_across_check(const LngPair *named, unsigned long long named_count, LngNotes *findings)
{
    // a pair of each transition of a matrix, its past and present as the key, and the matrix as the member
    unsigned long long across_count = 0ULL;
    for (unsigned long long at = 0ULL; at < named_count; at = lng_pairs_end(named, named_count, at))
    {
        across_count += 1ULL;
    }
    LngPair *const across = lng_pairs_taken(across_count);
    unsigned long long filled = 0ULL;
    for (unsigned long long at = 0ULL; at < named_count; at = lng_pairs_end(named, named_count, at))
    {
        LngWord table_name;
        LngWord past;
        LngWord present;
        lng_key_field(named[at].key.text, 0u, &table_name);
        lng_key_field(named[at].key.text, 1u, &past);
        lng_key_field(named[at].key.text, 2u, &present);
        if (lng_same(table_name.text, s_lng_matrix) || lng_same(table_name.text, s_lng_high_energy_matrix))
        {
            lng_key_made(&across[filled].key, past.text, present.text, EMBED_NULL);
            lng_word_set(&across[filled].member, table_name.text, lng_length(table_name.text));
            filled += 1ULL;
        }
    }
    across_count = lng_pairs_settled(across, filled);
    for (unsigned long long at = 0ULL; at < across_count;)
    {
        const unsigned long long end = lng_pairs_end(across, across_count, at);
        LngWord past;
        LngWord present;
        lng_key_field(across[at].key.text, 0u, &past);
        lng_key_field(across[at].key.text, 1u, &present);
        // the mnemonics every matrix of the run gives the transition, each once
        LngFew names;
        names.count = 0u;
        for (unsigned long long one = at; one < end; one += 1ULL)
        {
            LngWord key;
            lng_key_made(&key, across[one].member.text, past.text, present.text);
            unsigned long long first = 0ULL;
            const unsigned long long its = lng_pairs_run(named, named_count, key.text, &first);
            for (unsigned long long name = 0ULL; name < its; name += 1ULL)
            {
                lng_few_add(&names, named[first + name].member.text, lng_length(named[first + name].member.text));
            }
        }
        lng_few_settled(&names);
        if (((end - at) > 1ULL) && (names.count > 1u) && !lng_words_has(names.word, names.count, "sync"))
        {
            VerbaLinea *const note = lng_note_line(findings);
            mmgr_line_put(note, past.text);
            mmgr_line_put(note, " to ");
            mmgr_line_put(note, present.text);
            mmgr_line_put(note, " is ");
            for (unsigned long long one = at; one < end; one += 1ULL)
            {
                LngWord key;
                lng_key_made(&key, across[one].member.text, past.text, present.text);
                unsigned long long first = 0ULL;
                const unsigned long long its = lng_pairs_run(named, named_count, key.text, &first);
                mmgr_line_put(note, (one == at) ? "" : " in one matrix and ");
                lng_members_put(note, &named[first], its, " ");
            }
            lng_note_ended(findings);
        }
        at = end;
    }
    platform_cell_released(across, platform_place_g_program_owner);
}

// Each transition of the `named_count` settled pairs at `named` whose mirror in the same table has other mnemonics, a
// finding in `findings`. The transition that sorts first of the two gives the finding
static void lng_mirrors_check(const LngPair *named, unsigned long long named_count, LngNotes *findings)
{
    for (unsigned long long at = 0ULL; at < named_count;)
    {
        const unsigned long long end = lng_pairs_end(named, named_count, at);
        LngWord table_name;
        LngWord past;
        LngWord present;
        lng_key_field(named[at].key.text, 0u, &table_name);
        lng_key_field(named[at].key.text, 1u, &past);
        lng_key_field(named[at].key.text, 2u, &present);
        const char *const mirror_past = lng_mirror(past.text);
        const char *const mirror_present = lng_mirror(present.text);
        LngWord key;
        lng_key_made(&key, table_name.text, mirror_past, mirror_present);
        unsigned long long first = 0ULL;
        const unsigned long long mirror = lng_pairs_run(named, named_count, key.text, &first);
        const int order = lng_text_order(past.text, mirror_past, PLATFORM_TEXT_TO_TERMINATOR);
        const int sooner =
            (order < 0) ||
            ((order == 0) && (lng_text_order(present.text, mirror_present, PLATFORM_TEXT_TO_TERMINATOR) < 0));
        if (!lng_same(key.text, named[at].key.text) && (mirror != 0ULL) &&
            !lng_members_same(&named[first], mirror, &named[at], end - at) && sooner)
        {
            VerbaLinea *const note = lng_note_line(findings);
            mmgr_line_put(note, table_name.text);
            mmgr_line_put(note, " names ");
            mmgr_line_put(note, past.text);
            mmgr_line_put(note, " to ");
            mmgr_line_put(note, present.text);
            mmgr_line_put(note, " ");
            lng_members_put(note, &named[at], end - at, " ");
            mmgr_line_put(note, " and its mirror ");
            mmgr_line_put(note, mirror_past);
            mmgr_line_put(note, " to ");
            mmgr_line_put(note, mirror_present);
            mmgr_line_put(note, " ");
            lng_members_put(note, &named[first], mirror, " ");
            lng_note_ended(findings);
        }
        at = end;
    }
}

void lng_asm_check(const LngTable *table, LngNotes *defects, LngNotes *findings)
{
    lng_arrows_check(table, defects);
    lng_states_check(table, findings);

    // A pair for each transition: its table, its past and its present as the key, with \x1f between them, and its
    // mnemonic as the member. The \x1f sorts before every character of a cell, and the keys sort in the order of the
    // three. A pair for each mnemonic and what each transition of it does to the pair, where both sides hold a bit
    LngPair *const named = lng_pairs_taken(table->rows);
    LngPair *const doing = lng_pairs_taken(table->rows);
    unsigned long long doing_count = 0ULL;
    for (unsigned int row = 0u; row < table->rows; row += 1u)
    {
        const char *const mnemonic = lng_cell_or_none(table, row, "mnemonic");
        lng_key_made(&named[row].key, lng_cell_or_none(table, row, "table"), lng_cell_or_none(table, row, "past"),
                     lng_cell_or_none(table, row, "present"));
        lng_word_set(&named[row].member, mnemonic, lng_length(mnemonic));
        const char *const left = lng_cell_or_none(table, row, "left");
        const char *const right = lng_cell_or_none(table, row, "right");
        if (!lng_same(left, "-") && !lng_same(right, "-"))
        {
            lng_word_set(&doing[doing_count].key, mnemonic, lng_length(mnemonic));
            lng_key_made(&doing[doing_count].member, left, right, EMBED_NULL);
            doing_count += 1ULL;
        }
    }
    const unsigned long long named_count = lng_pairs_settled(named, table->rows);
    doing_count = lng_pairs_settled(doing, doing_count);
    for (unsigned long long at = 0ULL; at < named_count;)
    {
        const unsigned long long end = lng_pairs_end(named, named_count, at);
        if ((end - at) > 1ULL)
        {
            LngWord table_name;
            LngWord past;
            LngWord present;
            lng_key_field(named[at].key.text, 0u, &table_name);
            lng_key_field(named[at].key.text, 1u, &past);
            lng_key_field(named[at].key.text, 2u, &present);
            VerbaLinea *const note = lng_note_line(defects);
            mmgr_line_put(note, table_name.text);
            mmgr_line_put(note, " names ");
            mmgr_line_put(note, past.text);
            mmgr_line_put(note, " to ");
            mmgr_line_put(note, present.text);
            mmgr_line_put(note, " both ");
            lng_members_put(note, &named[at], end - at, " and ");
            lng_note_ended(defects);
        }
        at = end;
    }
    lng_across_check(named, named_count, findings);
    for (unsigned long long at = 0ULL; at < doing_count;)
    {
        const unsigned long long end = lng_pairs_end(doing, doing_count, at);
        if ((end - at) > 1ULL)
        {
            VerbaLinea *const note = lng_note_line(findings);
            mmgr_line_put(note, doing[at].key.text);
            mmgr_line_put(note, " does ");
            for (unsigned long long one = at; one < end; one += 1ULL)
            {
                LngWord left;
                LngWord right;
                lng_key_field(doing[one].member.text, 0u, &left);
                lng_key_field(doing[one].member.text, 1u, &right);
                mmgr_line_put(note, (one == at) ? "left " : ", left ");
                mmgr_line_put(note, left.text);
                mmgr_line_put(note, " right ");
                mmgr_line_put(note, right.text);
            }
            mmgr_line_put(note, " to the pair");
            lng_note_ended(findings);
        }
        at = end;
    }
    lng_mirrors_check(named, named_count, findings);
    platform_cell_released(doing, platform_place_g_program_owner);
    platform_cell_released(named, platform_place_g_program_owner);
}

// The suffixes a walk seeks, `count` of them, and the set of each at the suffix's place. The first walk counts the
// paths of each set into its count, with `filling` 0. The second fills each set's cell up to its room, with `filling` 1
typedef struct
{
    const char *const *suffixes;
    unsigned int count;
    LngPaths *found;
    unsigned long long *room;
    int filling;
} LngWalk;

// The entry `name` of the folder `folder`, a folder where `folder_exists`. For a folder, each file under it that the
// walk seeks goes into its set. For a file that ends in a suffix the walk seeks, the file goes into its set. Each
// path starts at the folder the run is in
static void lng_files_under(const char *folder, const LngWalk *walk);
static void lng_entry_taken(const char *folder, const char *name, int folder_exists, const LngWalk *walk)
{
    if (lng_same(name, ".") || lng_same(name, ".."))
    {
        return;
    }
    LngPath path;
    VerbaLinea path_line = mmgr_line_over(path.text, EMBED_SIZEOF(path.text));
    mmgr_line_put(&path_line, folder);
    mmgr_line_put(&path_line, "/");
    mmgr_line_put(&path_line, name);
    lng_word_kept(&path_line);
    if (folder_exists)
    {
        lng_files_under(path.text, walk);
        return;
    }
    const embed_word length = lng_length(name);
    for (unsigned int at = 0u; at < walk->count; at += 1u)
    {
        const embed_word ending = lng_length(walk->suffixes[at]);
        if ((length < ending) || !lng_same(&name[length - ending], walk->suffixes[at]))
        {
            continue;
        }
        LngPaths *const found = &walk->found[at];
        if (walk->filling && (found->count >= walk->room[at]))
        {
            lng_refused("the second walk of the tree finds more paths than the first");
        }
        if (walk->filling)
        {
            found->path[found->count] = path;
        }
        found->count += 1ULL;
    }
}

// what one listing of a folder hands to the platform: the folder and the walk that it is part of
typedef struct
{
    const char *folder;
    const LngWalk *walk;
} LngListing;

// one entry of the folder, which the platform heard, taken into the walk
static void lng_entry_heard(void *context, const char *name, int folder)
{
    // Explicit cast takes the context that lng_files_under gave as the listing that it holds
    const LngListing *const listing = (const LngListing *)context;
    lng_entry_taken(listing->folder, name, folder, listing->walk);
}

static void lng_files_under(const char *folder, const LngWalk *walk)
{
    LngListing listing = {folder, walk};
    // a folder that the system does not open adds nothing to the walk
    (void)platform_folder_listed(folder, lng_entry_heard, &listing);
}

// the order of two paths as their bytes order, for a sort
static int lng_path_order(const void *left, const void *right)
{
    return lng_text_order(((const LngPath *)left)->text, ((const LngPath *)right)->text, PLATFORM_TEXT_TO_TERMINATOR);
}

void lng_files_ending(const char *const *suffixes, unsigned int count, LngPaths *found)
{
    static const char *const s_searched[2] = {"src", "utils"};
    // the rooms of the sets, a count of suffixes at most that the caller's array holds
    unsigned long long room[8] = {0ULL};
    if (count > 8u)
    {
        lng_refused("a walk seeks more than 8 suffixes");
    }
    LngWalk walk = {suffixes, count, found, room, 0};
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        found[at].path = EMBED_NULL;
        found[at].count = 0ULL;
    }
    for (unsigned int at = 0u; at < 2u; at += 1u)
    {
        lng_files_under(s_searched[at], &walk);
    }
    // the process keeps the paths of the tree until the run ends, past every call but the caller's: the persistent
    // tier
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        room[at] = found[at].count;
        found[at].path = (LngPath *)lng_taken(platform_cell_taken(
            (room[at] + 1ULL) * EMBED_SIZEOF(LngPath), platform_place_g_program_owner, PLATFORM_TIER_PERSISTENT));
        found[at].count = 0ULL;
    }
    walk.filling = 1;
    for (unsigned int at = 0u; at < 2u; at += 1u)
    {
        lng_files_under(s_searched[at], &walk);
    }
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        lng_sorted(found[at].path, found[at].count, EMBED_SIZEOF(LngPath), lng_path_order);
    }
}

void lng_target_of(const char *path, char *target, embed_word capacity)
{
    // the name past the last separator of either kind
    const char *const slash =
        EMBED_CALL(cellul.chr_last, CatenaFinitaCfg, .src = path, .cap = PLATFORM_TEXT_TO_TERMINATOR, .byte = '/');
    const char *const back =
        EMBED_CALL(cellul.chr_last, CatenaFinitaCfg, .src = path, .cap = PLATFORM_TEXT_TO_TERMINATOR, .byte = '\\');
    const char *const separator = ((back != EMBED_NULL) && ((slash == EMBED_NULL) || (back > slash))) ? back : slash;
    const char *const name = (separator != EMBED_NULL) ? (separator + 1) : path;
    const char *const dot =
        EMBED_CALL(cellul.chr, CatenaFinitaCfg, .src = name, .cap = PLATFORM_TEXT_TO_TERMINATOR, .byte = '.');
    const embed_word length = (dot != EMBED_NULL) ? (embed_word)(dot - name) : lng_length(name);
    const embed_word retained = (length < capacity) ? length : (capacity - 1u);
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = target, .src = name, .bytes = retained);
    target[retained] = '\0';
}

void lng_used_check(const LngTable *table, const char *path, const LngUses *used, LngNotes *defects)
{
    char target[256];
    lng_target_of(path, target, EMBED_SIZEOF(target));
    for (unsigned long long at = 0ULL; at < used->count; at += 1ULL)
    {
        unsigned int count = 0u;
        const unsigned int *const rows = lng_rows_of(table, "word", used->use[at].word.text, &count);
        int contained = 0;
        for (unsigned int one = 0u; (one < count) && !contained; one += 1u)
        {
            const char *const row_target = lng_cell_or_none(table, rows[one], "target");
            contained = (row_target[0] == '\0') || lng_same(row_target, target);
        }
        if (!contained)
        {
            VerbaLinea *const note = lng_note_line(defects);
            mmgr_line_put(note, used->use[at].word.text);
            mmgr_line_put(note, " is used at ");
            mmgr_line_put(note, used->use[at].where);
            mmgr_line_put(note, " and no table contains it");
            lng_note_ended(defects);
        }
    }
}

// the first row of the transpiler's own words in `transpiler` whose word is `word`, or the table's count of rows where
// none is
static unsigned int lng_bridge_word_row(const LngTable *transpiler, const char *word)
{
    unsigned int count = 0u;
    const unsigned int *const rows = lng_rows_of(transpiler, "word", word, &count);
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        if (!lng_row_targeted(transpiler, rows[at]))
        {
            return rows[at];
        }
    }
    return transpiler->rows;
}

// the first row of the target table `target` that bridges to the transpiler word `bridge`, or the table's count of
// rows where none does
static unsigned int lng_bridged_row(const LngTable *target, const char *bridge)
{
    unsigned int count = 0u;
    const unsigned int *const rows = lng_rows_of(target, "transpiler", bridge, &count);
    return (count != 0u) ? rows[0] : target->rows;
}

// the start of a note of the target table `name` about its word `word`: "name's word"
static VerbaLinea *lng_target_note(LngNotes *notes, const char *name, const char *word)
{
    VerbaLinea *const note = lng_note_line(notes);
    mmgr_line_put(note, name);
    mmgr_line_put(note, "'s ");
    mmgr_line_put(note, word);
    return note;
}

void lng_target_check(const LngTable *transpiler, const LngTable *target, const char *name, LngNotes *defects,
                      LngNotes *findings)
{
    // each row whose bridge word the transpiler has, with that word as its key; a row of a run after its first
    // bridges twice
    LngKeyed *const keyed =
        (LngKeyed *)lng_taken(platform_cell_taken(((embed_word)target->rows + 1u) * EMBED_SIZEOF(LngKeyed),
                                                  platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY));
    unsigned char *const twice = (unsigned char *)lng_taken(platform_cell_cleared(
        (embed_word)target->rows + 1u, 1u, platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY));
    unsigned long long reached = 0ULL;
    for (unsigned int row = 0u; row < target->rows; row += 1u)
    {
        const char *const bridge = lng_cell_or_none(target, row, "transpiler");
        if ((bridge[0] != '\0') && (lng_bridge_word_row(transpiler, bridge) != transpiler->rows))
        {
            lng_word_set(&keyed[reached].key, bridge, lng_length(bridge));
            keyed[reached].row = row;
            reached += 1ULL;
        }
    }
    lng_keyed_sorted(keyed, reached);
    for (unsigned long long at = 1ULL; at < reached; at += 1ULL)
    {
        if (lng_same(keyed[at - 1ULL].key.text, keyed[at].key.text))
        {
            twice[keyed[at].row] = 1u;
        }
    }
    for (unsigned int row = 0u; row < target->rows; row += 1u)
    {
        const char *const word = lng_cell_or_none(target, row, "word");
        const char *const type = lng_cell_or_none(target, row, "type");
        const char *const bridge = lng_cell_or_none(target, row, "transpiler");
        const int probed = (lng_cell_or_none(target, row, "probe")[0] != '\0');
        const int expected = (lng_cell_or_none(target, row, "expected")[0] != '\0');
        const int typed = lng_same(type, "type");
        if (!lng_one_of(type, s_lng_hol_types, LNG_HOL_TYPES))
        {
            VerbaLinea *const note = lng_target_note(defects, name, word);
            mmgr_line_put(note, " has the type ");
            mmgr_line_put(note, type);
            mmgr_line_put(note, ", which no table names");
            lng_note_ended(defects);
        }
        // a type's probe prints its expected output; a relation's probe runs on the ladder's cases, which give the
        // expected outputs
        if (typed && (probed != expected))
        {
            VerbaLinea *const note = lng_target_note(defects, name, word);
            mmgr_line_put(note, " has a ");
            mmgr_line_put(note, probed ? "probe" : "expected output");
            mmgr_line_put(note, " and no ");
            mmgr_line_put(note, probed ? "expected output" : "probe");
            lng_note_ended(defects);
        }
        if (!typed && expected)
        {
            VerbaLinea *const note = lng_target_note(defects, name, word);
            mmgr_line_put(note, " has an expected output, and the ladder's cases give a relation's outputs");
            lng_note_ended(defects);
        }
        if (bridge[0] == '\0')
        {
            VerbaLinea *const note = lng_target_note(defects, name, word);
            mmgr_line_put(note, " bridges to no transpiler word, and no lift takes it to gsm");
            lng_note_ended(defects);
            continue;
        }
        const unsigned int crossed = lng_bridge_word_row(transpiler, bridge);
        if (crossed == transpiler->rows)
        {
            VerbaLinea *const note = lng_target_note(defects, name, word);
            mmgr_line_put(note, " bridges to ");
            mmgr_line_put(note, bridge);
            mmgr_line_put(note, ", which the transpiler has no word for");
            lng_note_ended(defects);
            continue;
        }
        if (twice[row] != 0u)
        {
            VerbaLinea *const note = lng_note_line(defects);
            mmgr_line_put(note, name);
            mmgr_line_put(note, " bridges to ");
            mmgr_line_put(note, bridge);
            mmgr_line_put(note, " twice");
            lng_note_ended(defects);
        }
        // a type and its bridge agree on width and sign
        if (typed &&
            ((!lng_same(lng_cell_or_none(target, row, "bits"), lng_cell_or_none(transpiler, crossed, "bits"))) ||
             (!lng_same(lng_cell_or_none(target, row, "signed"), lng_cell_or_none(transpiler, crossed, "signed")))))
        {
            VerbaLinea *const note = lng_target_note(defects, name, word);
            mmgr_line_put(note, " is ");
            mmgr_line_put(note, lng_cell_or_none(target, row, "bits"));
            mmgr_line_put(note, " bits signed ");
            mmgr_line_put(note, lng_cell_or_none(target, row, "signed"));
            mmgr_line_put(note, " and bridges to ");
            mmgr_line_put(note, bridge);
            mmgr_line_put(note, ", which is ");
            mmgr_line_put(note, lng_cell_or_none(transpiler, crossed, "bits"));
            mmgr_line_put(note, " bits signed ");
            mmgr_line_put(note, lng_cell_or_none(transpiler, crossed, "signed"));
            lng_note_ended(defects);
        }
        // each relation the row marks, its bridge marks too
        LngFew marked;
        LngFew bridge_marked;
        lng_operators_of(target, row, &marked);
        lng_operators_of(transpiler, crossed, &bridge_marked);
        for (unsigned int at = 0u; at < marked.count; at += 1u)
        {
            if (!lng_words_has(bridge_marked.word, bridge_marked.count, marked.word[at].text))
            {
                VerbaLinea *const note = lng_target_note(defects, name, word);
                mmgr_line_put(note, " marks ");
                mmgr_line_put(note, marked.word[at].text);
                mmgr_line_put(note, ", and its bridge ");
                mmgr_line_put(note, bridge);
                mmgr_line_put(note, " does not");
                lng_note_ended(defects);
            }
        }
        // a relation goes to gsm through the ladder anchor of its bridge word
        const char *const anchor = lng_cell_or_none(transpiler, crossed, "anchor");
        if (!typed && (anchor[0] == '\0'))
        {
            VerbaLinea *const note = lng_target_note(findings, name, word);
            mmgr_line_put(note, " bridges to ");
            mmgr_line_put(note, bridge);
            mmgr_line_put(note, ", which has no gsm cases, and no lift goes through it");
            lng_note_ended(findings);
            continue;
        }
        if (!typed && !probed)
        {
            VerbaLinea *const note = lng_target_note(defects, name, word);
            mmgr_line_put(note, " bridges to ");
            mmgr_line_put(note, bridge);
            mmgr_line_put(note, ", which gsm reads as ");
            mmgr_line_put(note, anchor);
            mmgr_line_put(note, ", and has no probe");
            lng_note_ended(defects);
        }
        if (lng_cell_or_none(target, row, "witness")[0] == '\0')
        {
            VerbaLinea *const note = lng_target_note(findings, name, word);
            mmgr_line_put(note, " for ");
            mmgr_line_put(note, bridge);
            mmgr_line_put(note, " has no witness, and no lift goes through it");
            lng_note_ended(findings);
        }
    }
    platform_cell_released(twice, platform_place_g_program_owner);
    platform_cell_released(keyed, platform_place_g_program_owner);
}

void lng_targets_holes(const LngTable *const *targets, const char *const *names, unsigned int count, LngNotes *defects,
                       LngNotes *findings)
{
    // every bridge word a target table gives, with the place of each table that gives it; the first of a run is the
    // first table
    unsigned long long given_count = 0ULL;
    for (unsigned int table = 0u; table < count; table += 1u)
    {
        for (unsigned int row = 0u; row < targets[table]->rows; row += 1u)
        {
            given_count += (lng_cell_or_none(targets[table], row, "transpiler")[0] != '\0') ? 1ULL : 0ULL;
        }
    }
    LngKeyed *const given = (LngKeyed *)lng_taken(platform_cell_taken(
        (given_count + 1ULL) * EMBED_SIZEOF(LngKeyed), platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY));
    unsigned long long filled = 0ULL;
    for (unsigned int table = 0u; table < count; table += 1u)
    {
        for (unsigned int row = 0u; row < targets[table]->rows; row += 1u)
        {
            const char *const bridge = lng_cell_or_none(targets[table], row, "transpiler");
            if (bridge[0] != '\0')
            {
                lng_word_set(&given[filled].key, bridge, lng_length(bridge));
                given[filled].row = table;
                filled += 1ULL;
            }
        }
    }
    lng_keyed_sorted(given, filled);
    for (unsigned long long at = 0ULL; at < filled;)
    {
        unsigned long long end = at + 1ULL;
        while ((end < filled) && lng_same(given[at].key.text, given[end].key.text))
        {
            end += 1ULL;
        }
        const char *const bridge = given[at].key.text;
        const char *const giver = names[given[at].row];
        const char *first_expected = EMBED_NULL;
        const char *first_name = EMBED_NULL;
        for (unsigned int table = 0u; table < count; table += 1u)
        {
            const unsigned int row = lng_bridged_row(targets[table], bridge);
            if (row == targets[table]->rows)
            {
                VerbaLinea *const note = lng_note_line(findings);
                mmgr_line_put(note, names[table]);
                mmgr_line_put(note, " has no row for ");
                mmgr_line_put(note, bridge);
                mmgr_line_put(note, ", which ");
                mmgr_line_put(note, giver);
                mmgr_line_put(note, " bridges to");
                lng_note_ended(findings);
                continue;
            }
            // one bridge word, one output for every target's probe
            const char *const expected = lng_cell_or_none(targets[table], row, "expected");
            if ((first_expected != EMBED_NULL) && !lng_same(first_expected, expected))
            {
                VerbaLinea *const note = lng_note_line(defects);
                mmgr_line_put(note, first_name);
                mmgr_line_put(note, " expects ");
                mmgr_line_put(note, first_expected);
                mmgr_line_put(note, " for ");
                mmgr_line_put(note, bridge);
                mmgr_line_put(note, ", and ");
                mmgr_line_put(note, names[table]);
                mmgr_line_put(note, " expects ");
                mmgr_line_put(note, expected);
                lng_note_ended(defects);
            }
            first_expected = (first_expected == EMBED_NULL) ? expected : first_expected;
            first_name = (first_name == EMBED_NULL) ? names[table] : first_name;
        }
        at = end;
    }
    platform_cell_released(given, platform_place_g_program_owner);
}

// The name of the theorem the line `text` states, into `name`. 1, or 0 where the line states none
static int lng_theorem_name(const char *text, LngWord *name)
{
    static const char s_theorem[] = "theorem ";
    if (lng_text_order(text, s_theorem, (embed_word)(EMBED_SIZEOF(s_theorem) - 1u)) != 0)
    {
        return 0;
    }
    // a name that Lean keeps for itself goes in guillemets, as «not»
    const char *start = text + EMBED_SIZEOF(s_theorem) - 1u;
    const int guarded = (lng_text_order(start, "\xc2\xab", (embed_word)(2u)) == 0);
    start += guarded ? 2u : 0u;
    // the name up to a space, a colon or the close of its guillemets. Each lead byte 0xc2 reached is the close where
    // 0xbb follows it, and is part of the name where not
    embed_word length = 0u;
    for (;;)
    {
        length += EMBED_CALL(cellul.span_not, CatenaFinitaCfg, .src = &start[length],
                             .cap = PLATFORM_TEXT_TO_TERMINATOR, .other = " :\xc2");
        if ((start[length] != '\xc2') || (lng_text_order(&start[length], "\xc2\xbb", (embed_word)(2u)) == 0))
        {
            break;
        }
        length += 1u;
    }
    if (name != EMBED_NULL)
    {
        lng_word_set(name, start, length);
    }
    return 1;
}

void lng_theorem_names(const char *const *line, unsigned int lines, LngWords *names)
{
    unsigned long long count = 0ULL;
    for (unsigned int at = 0u; at < lines; at += 1u)
    {
        count += (unsigned long long)lng_theorem_name(line[at], EMBED_NULL);
    }
    names->word = lng_words_taken(count);
    unsigned long long filled = 0ULL;
    for (unsigned int at = 0u; at < lines; at += 1u)
    {
        filled += (unsigned long long)lng_theorem_name(line[at], &names->word[filled]);
    }
    names->count = lng_words_settled(names->word, filled);
}

void lng_target_proofs(const LngTable *target, const char *name, const char *path, const LngWords *theorems,
                       LngNotes *findings)
{
    if (theorems == EMBED_NULL)
    {
        VerbaLinea *const note = lng_note_line(findings);
        mmgr_line_put(note, name);
        mmgr_line_put(note, " has no proof file, ");
        mmgr_line_put(note, path);
        lng_note_ended(findings);
        return;
    }
    for (unsigned int row = 0u; row < target->rows; row += 1u)
    {
        const char *const bridge = lng_cell_or_none(target, row, "transpiler");
        // a type and a hole have no proof to give: a type is a width, and a hole is no symbol of the relation
        if (lng_same(lng_cell_or_none(target, row, "type"), "type") || (bridge[0] == '\0') ||
            (lng_cell_or_none(target, row, "witness")[0] == '\0'))
        {
            continue;
        }
        if (!lng_words_has(theorems->word, theorems->count, bridge))
        {
            VerbaLinea *const note = lng_target_note(findings, name, lng_cell_or_none(target, row, "word"));
            mmgr_line_put(note, " for ");
            mmgr_line_put(note, bridge);
            mmgr_line_put(note, " has no proof in ");
            mmgr_line_put(note, path);
            lng_note_ended(findings);
        }
    }
}

const char *lng_side_anchor(const char *operation)
{
    if ((operation[0] == '\0') || lng_same(operation, "-"))
    {
        return EMBED_NULL;
    }
    // a side that keeps its bit copies it, and a side that reaches the other bit inverts it
    return lng_same(operation, "=") ? "copy" : "invert";
}

// the transpiler's own word whose anchor is `anchor`, or EMBED_NULL where no word or two words have it
static const char *lng_anchor_word(const LngTable *transpiler, const char *anchor)
{
    unsigned int count = 0u;
    const unsigned int *const rows = lng_rows_of(transpiler, "anchor", anchor, &count);
    const char *found = EMBED_NULL;
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        if (lng_row_targeted(transpiler, rows[at]))
        {
            continue;
        }
        if (found != EMBED_NULL)
        {
            return EMBED_NULL;
        }
        found = lng_cell_or_none(transpiler, rows[at], "word");
    }
    return found;
}

int lng_asm_form(const LngTable *transpiler, const LngTable *table, unsigned int row, const char **left,
                 const char **right)
{
    const char *const left_anchor = lng_side_anchor(lng_cell_or_none(table, row, "left"));
    const char *const right_anchor = lng_side_anchor(lng_cell_or_none(table, row, "right"));
    if ((left_anchor == EMBED_NULL) || (right_anchor == EMBED_NULL))
    {
        return 0;
    }
    *left = lng_anchor_word(transpiler, left_anchor);
    *right = lng_anchor_word(transpiler, right_anchor);
    return (*left != EMBED_NULL) && (*right != EMBED_NULL);
}

unsigned int lng_asm_forms(const LngTable *transpiler, const LngTable *table, LngNotes *defects, LngNotes *findings)
{
    LngWord *const mnemonics = lng_words_taken(table->rows);
    for (unsigned int row = 0u; row < table->rows; row += 1u)
    {
        const char *const mnemonic = lng_cell_or_none(table, row, "mnemonic");
        lng_word_set(&mnemonics[row], mnemonic, lng_length(mnemonic));
        const char *const left = lng_side_anchor(lng_cell_or_none(table, row, "left"));
        const char *const right = lng_side_anchor(lng_cell_or_none(table, row, "right"));
        const char *const sides[2] = {left, right};
        for (unsigned int side = 0u; side < 2u; side += 1u)
        {
            if ((sides[side] != EMBED_NULL) && (lng_anchor_word(transpiler, sides[side]) == EMBED_NULL))
            {
                VerbaLinea *const note = lng_note_line(defects);
                lng_transition_put(note, table, row);
                mmgr_line_put(note, " takes the anchor ");
                mmgr_line_put(note, sides[side]);
                mmgr_line_put(note, ", and no one transpiler word has it");
                lng_note_ended(defects);
            }
        }
    }
    const unsigned long long mnemonic_count = lng_words_settled(mnemonics, table->rows);
    unsigned int formed = 0u;
    for (unsigned long long at = 0ULL; at < mnemonic_count; at += 1ULL)
    {
        unsigned int count = 0u;
        const unsigned int *const rows = lng_rows_of(table, "mnemonic", mnemonics[at].text, &count);
        unsigned int given = 0u;
        for (unsigned int one = 0u; one < count; one += 1u)
        {
            const char *left = EMBED_NULL;
            const char *right = EMBED_NULL;
            given += lng_asm_form(transpiler, table, rows[one], &left, &right) ? 1u : 0u;
        }
        if (given == 0u)
        {
            VerbaLinea *const note = lng_note_line(findings);
            mmgr_line_put(note, mnemonics[at].text);
            mmgr_line_put(note, " has no transpiler form: no transition of it gives each side a bit");
            lng_note_ended(findings);
        }
        formed += (given != 0u) ? 1u : 0u;
    }
    platform_cell_released(mnemonics, platform_place_g_program_owner);
    return formed;
}

const char *lng_g_anchor(const LngTable *hol, const LngTable *transpiler, const char *symbol, const char **word)
{
    unsigned int count = 0u;
    const unsigned int *const rows = lng_rows_of(hol, "type", "core op", &count);
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        const unsigned int row = rows[at];
        if (!lng_same(lng_cell_or_none(hol, row, symbol), "1"))
        {
            continue;
        }
        *word = lng_cell_or_none(hol, row, "word");
        // a core op crosses to the transpiler's word of its own name, where its row names no other
        const char *const crossed = lng_cell_or_none(hol, row, "transpiler");
        const unsigned int bridge = lng_bridge_word_row(transpiler, (crossed[0] != '\0') ? crossed : *word);
        if (bridge == transpiler->rows)
        {
            return EMBED_NULL;
        }
        const char *const anchor = lng_cell_or_none(transpiler, bridge, "anchor");
        return (anchor[0] != '\0') ? anchor : EMBED_NULL;
    }
    *word = EMBED_NULL;
    return EMBED_NULL;
}

// The operators each row of `hol` that is no type marks, into `symbols` where it is not EMBED_NULL. The answer is their
// count
static unsigned long long lng_symbols(const LngTable *hol, LngWord *symbols)
{
    unsigned long long count = 0ULL;
    for (unsigned int row = 0u; row < hol->rows; row += 1u)
    {
        if (lng_same(lng_cell_or_none(hol, row, "type"), "type"))
        {
            continue;
        }
        LngFew operators;
        lng_operators_of(hol, row, &operators);
        for (unsigned int at = 0u; (symbols != EMBED_NULL) && (at < operators.count); at += 1u)
        {
            symbols[count + at] = operators.word[at];
        }
        count += operators.count;
    }
    return count;
}

unsigned int lng_g_bindings(const LngTable *hol, const LngTable *transpiler, LngNotes *findings)
{
    LngWord *const symbols = lng_words_taken(lng_symbols(hol, EMBED_NULL));
    const unsigned long long symbol_count = lng_words_settled(symbols, lng_symbols(hol, symbols));
    unsigned int bound = 0u;
    for (unsigned long long at = 0ULL; at < symbol_count; at += 1ULL)
    {
        const char *word = EMBED_NULL;
        if (lng_g_anchor(hol, transpiler, symbols[at].text, &word) != EMBED_NULL)
        {
            bound += 1u;
            continue;
        }
        VerbaLinea *const note = lng_note_line(findings);
        mmgr_line_put(note, "the .g operator ");
        mmgr_line_put(note, symbols[at].text);
        if (word == EMBED_NULL)
        {
            mmgr_line_put(note, " has no core op, and no gsm cases");
        }
        else
        {
            mmgr_line_put(note, " reads ");
            mmgr_line_put(note, word);
            mmgr_line_put(note, ", which has no gsm cases");
        }
        lng_note_ended(findings);
    }
    platform_cell_released(symbols, platform_place_g_program_owner);
    return bound;
}
