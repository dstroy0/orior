// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// lng.c: the three language tables read, and each checked against the tree and against the others (lng.h)
//
// This file reads the tables, the words and the uses. The file lng_checks.c holds the checks. Each record takes
// the shape of identity_internal.h: a word is an IdentityName. A set settles as identity_names_settled settles
// one. A search finds the run of one key as question_exact_run finds one. A walk counts each cell that it fills
// first, as zarr_shard.c counts its parts, and takes the cell once at that count.
#include "lng_internal.h"

// the order of the texts `left` and `right`, each read to its terminator or to `cap`: below 0 where `left`
// comes first, 0 where they are the same, above 0 where `right` does
int lng_text_order(const char *left, const char *right, size_t cap)
{
    const size_t left_length = EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = left, .cap = cap);
    const size_t right_length = EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = right, .cap = cap);
    const size_t shorter = (left_length < right_length) ? left_length : right_length;
    const size_t reach = (shorter < cap) ? (shorter + 1u) : cap;
    const size_t differs =
        EMBED_CALL(cellul.diff, CatenaFinitaCfg, .src = left, .cap = reach, .other = right, .ci = EMBED_FALSE);
    if (differs >= reach)
    {
        return 0;
    }
    // a byte of a text read as unsigned, and its order as a signed count
    return (int)(unsigned char)left[differs] - (int)(unsigned char)right[differs];
}

const char *const g_lng_types[LNG_TYPES] = {"thing", "doing", "gluing", "record", "ksc", "selection"};
const char *const g_lng_hol_types[LNG_HOL_TYPES] = {"type", "plain", "core op"};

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
static const char *const s_punctuators[] = {
    "<<=", ">>=", "&&", "||", "<<", ">>", "<=", ">=", "==", "!=", "+=", "-=", "*=", "/=", "%=",
    "&=",  "|=",  "^=", "->", "++", "--", "+",  "-",  "*",  "/",  "%",  "&",  "|",  "^",  "<",
    ">",   "=",   "!",  "~",  "?",  ":",  "(",  ")",  "[",  "]",  "{",  "}",  ";",  ",",  "."};
// the count of the punctuators, from the table, which holds no empty entry
#define LNG_PUNCTUATORS ((unsigned int)(sizeof(s_punctuators) / sizeof(s_punctuators[0])))

const char *const g_lng_family[LNG_FAMILY][2] = {{"==0", "=="}, {"!=0", "!="}, {"<0", "<"}, {"-x", "-"}, {"~x", "~"},
                                                 {"!x", "!"},   {"?:", "?"},   {"*p", "*"}, {"*p=", "="}};

const char *const g_lng_checked[LNG_CHECKED] = {"+",  "-", "*",  "/",  "%",  "&",  "|",  "^", "<<", ">>", "<",
                                                "<=", ">", ">=", "==", "!=", "&&", "||", "~", "!",  "?"};

const char *const g_lng_hol_bits[LNG_HOL_BITS] = {"8", "16", "32", "64"};

const char *const g_lng_hol_as_c[LNG_HOL_AS_C] = {"f()", "(T)", "&&",    "||",       "*p",   "*p=",    ".",
                                                  "//",  "T x", "const", "atomic()", "{}",   "==0",    "!=0",
                                                  "<0",  "?:",  "if",    "switch",   "goto", "return", "label:"};

// the tables whose transitions the check compares with each other
const char g_lng_matrix[] = "the state-transition matrix";
const char g_lng_high_energy_matrix[] = "the high-energy transition matrix";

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
        platform_terminal_write(
            1, texts[at],
            (unsigned long long)EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = texts[at], .cap = PLATFORM_TEXT_TO_TERMINATOR));
    }
    platform_process_ended(2);
}

// `cell`, or the run ended where the pool gave no cell
void *lng_taken(void *cell)
{
    if (cell == NULL)
    {
        lng_refused("the pool gave no cell");
    }
    return cell;
}

// ---- words ----

void lng_word_set(LngWord *to, const char *from, size_t length)
{
    if (length >= sizeof(to->text))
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

void lng_few_add(LngFew *few, const char *text, size_t length)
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
void lng_sorted(void *elements, unsigned long long count, size_t size, int (*order)(const void *, const void *))
{
    if (count < 2ULL)
    {
        return;
    }
    // the elements fit the pool, whose bytes a size_t counts
    void *const scratch = lng_taken(
        platform_cell_taken(count * (unsigned long long)size, platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY));
    (void)EMBED_CALL(memor.sort, MemoriaCfg, .dst = elements, .scratch = scratch, .count = (size_t)count, .bytes = size,
                     .order = order);
    platform_cell_released(scratch, platform_place_g_program_owner);
}

// The `count` words at `words` in the order of their bytes, each once, as identity_names_settled settles names. The
// answer is the count kept
unsigned long long lng_words_settled(LngWord *words, unsigned long long count)
{
    lng_sorted(words, count, sizeof(LngWord), lng_word_order);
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
void lng_few_settled(LngFew *few)
{
    // the count kept is at most LNG_FEW_MAX, which an unsigned int holds
    few->count = (unsigned int)lng_words_settled(few->word, few->count);
}

int lng_words_has(const LngWord *words, unsigned long long count, const char *text)
{
    // a set is at most the pool's bytes, which a size_t counts
    return (count != 0ULL) &&
           (platform_sorted_found(text, words, (size_t)count, sizeof(LngWord), lng_word_key_order) != NULL);
}

// 1 where the two arrays hold the same words in the same order
int lng_words_same(const LngWord *left, unsigned long long left_count, const LngWord *right,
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
    return (LngWord *)lng_taken(platform_cell_taken((count + 1ULL) * sizeof(LngWord), platform_place_g_program_owner,
                                                    PLATFORM_TIER_TEMPORARY));
}

void lng_words_ended(LngWords *words)
{
    platform_cell_released(words->word, platform_place_g_program_owner);
    words->word = NULL;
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
void lng_keyed_sorted(LngKeyed *keyed, unsigned long long count)
{
    lng_sorted(keyed, count, sizeof(LngKeyed), lng_keyed_order);
}

// The run of `key` in the `count` sorted keyed rows at `keyed`: its first entry into `first`, and its length. 0 where
// no row has the key
unsigned long long lng_keyed_run(const LngKeyed *keyed, unsigned long long count, const char *key,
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
unsigned long long lng_pairs_settled(LngPair *pairs, unsigned long long count)
{
    lng_sorted(pairs, count, sizeof(LngPair), lng_pair_order);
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
unsigned long long lng_pairs_run(const LngPair *pairs, unsigned long long count, const char *key,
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
    if (bytes == NULL)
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

void lng_uses_put(LngUses *used, const char *word, size_t length, const char *where)
{
    if (used->use == NULL)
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
    const size_t where_length =
        EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = where, .cap = PLATFORM_TEXT_TO_TERMINATOR);
    if (where_length >= sizeof(use->where))
    {
        lng_refused("the place of a use passes LNG_WHERE_BYTES");
    }
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = use->where, .src = where, .bytes = where_length + 1u);
    used->count += 1ULL;
}

void lng_uses_taken(LngUses *used)
{
    used->room = used->count;
    used->use = (LngUse *)lng_taken(platform_cell_taken((used->room + 1ULL) * sizeof(LngUse),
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
    lng_sorted(used->use, used->count, sizeof(LngUse), lng_use_order);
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
    used->use = NULL;
    used->count = 0ULL;
    used->room = 0ULL;
}

void lng_lines_ended(LngLines *lines)
{
    platform_cell_released(lines->text, platform_place_g_program_owner);
    platform_cell_released((void *)lines->line, platform_place_g_program_owner);
    lines->text = NULL;
    lines->line = NULL;
    lines->count = 0u;
}

void lng_paths_ended(LngPaths *paths)
{
    platform_cell_released(paths->path, platform_place_g_program_owner);
    paths->path = NULL;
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
    while (tab != NULL)
    {
        cells += 1u;
        tab = EMBED_CALL(cellul.chr, CatenaFinitaCfg, .src = tab + 1, .cap = PLATFORM_TEXT_TO_TERMINATOR, .byte = '\t');
    }
    return cells;
}

// The bytes of `line` copied into `text` at `written`, each tab made a terminator, and each cell's start put in
// `cell`. The answer is the place past the copy
static size_t lng_cells_split(const char *line, char *text, size_t written, const char **cell)
{
    const size_t length = EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = line, .cap = PLATFORM_TEXT_TO_TERMINATOR);
    char *const copy = &text[written];
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = copy, .src = line, .bytes = length + 1u);
    unsigned int at = 0u;
    cell[at] = copy;
    char *tab = (char *)EMBED_CALL(memor.chr, MemoriaCfg, .src = copy, .bytes = length, .val = '\t');
    while (tab != NULL)
    {
        *tab = '\0';
        at += 1u;
        cell[at] = tab + 1;
        tab = (char *)EMBED_CALL(memor.chr, MemoriaCfg, .src = tab + 1, .bytes = (size_t)(&copy[length] - (tab + 1)),
                                 .val = '\t');
    }
    return written + length + 1u;
}

// The head's columns of `table` in the order of their names, and the rows of each column in the order of their
// cells. Each order takes one cell of the temporary tier for its places, and gives it back
static void lng_table_indexed(LngTable *table)
{
    const unsigned int most = (table->rows > table->columns) ? table->rows : table->columns;
    LngPlace *const places = (LngPlace *)lng_taken(platform_cell_taken(
        ((size_t)most + 1u) * sizeof(LngPlace), platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY));
    for (unsigned int column = 0u; column < table->columns; column += 1u)
    {
        places[column].text = table->cell[column];
        places[column].place = column;
    }
    lng_sorted(places, table->columns, sizeof(LngPlace), lng_place_order);
    for (unsigned int column = 0u; column < table->columns; column += 1u)
    {
        table->heads[column] = places[column].place;
    }
    for (unsigned int column = 0u; column < table->columns; column += 1u)
    {
        for (unsigned int row = 0u; row < table->rows; row += 1u)
        {
            places[row].text = table->cell[(((size_t)row + 1u) * table->columns) + column];
            places[row].place = row;
        }
        lng_sorted(places, table->rows, sizeof(LngPlace), lng_place_order);
        for (unsigned int row = 0u; row < table->rows; row += 1u)
        {
            table->order[((size_t)column * table->rows) + row] = places[row].place;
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
    size_t bytes = EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = line[head], .cap = PLATFORM_TEXT_TO_TERMINATOR) + 1u;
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
    table->text = (char *)lng_taken(
        platform_cell_taken(bytes, platform_place_g_program_owner, PLATFORM_TIER_PERSISTENT));
    table->cell = (const char **)lng_taken(platform_cell_taken((((size_t)rows + 1u) * columns) * sizeof(const char *),
                                                               platform_place_g_program_owner,
                                                               PLATFORM_TIER_PERSISTENT));
    table->heads = (unsigned int *)lng_taken(platform_cell_taken((size_t)columns * sizeof(unsigned int),
                                                                 platform_place_g_program_owner,
                                                                 PLATFORM_TIER_PERSISTENT));
    table->order = (unsigned int *)lng_taken(platform_cell_taken(
        (((size_t)rows * columns) + 1u) * sizeof(unsigned int), platform_place_g_program_owner, PLATFORM_TIER_PERSISTENT));
    table->columns = columns;
    table->rows = rows;
    size_t written = 0u;
    unsigned int kept = 0u;
    for (unsigned int at = head; at < lines; at += 1u)
    {
        if ((line[at][0] == '\0') || ((at != head) && (lng_cells_counted(line[at]) != columns)))
        {
            continue;
        }
        written = lng_cells_split(line[at], table->text, written, &table->cell[(size_t)kept * columns]);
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
    EMBED_CALL(memor.set, MemoriaCfg, .dst = table, .bytes = sizeof(*table), .val = 0);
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
        return NULL;
    }
    return table->cell[(((size_t)row + 1u) * table->columns) + table->heads[first + named - 1u]];
}

// the cell of the row `row` under `column`, or "" where the head names none
const char *lng_cell_or_none(const LngTable *table, unsigned int row, const char *column)
{
    const char *const cell = lng_cell(table, row, column);
    return (cell != NULL) ? cell : "";
}

// The rows of `table` whose cell under the last column named `column` is `value`, in their order, with their count
// into `count` [BORROWS]. NULL where none is
const unsigned int *lng_rows_of(const LngTable *table, const char *column, const char *value, unsigned int *count)
{
    *count = 0u;
    unsigned int first = 0u;
    const unsigned int named = lng_column_run(table, column, &first);
    if (named == 0u)
    {
        return NULL;
    }
    const unsigned int place = table->heads[first + named - 1u];
    const unsigned int *const rows = &table->order[(size_t)place * table->rows];
    unsigned int low = 0u;
    unsigned int high = table->rows;
    while (low < high)
    {
        const unsigned int middle = low + ((high - low) / 2u);
        if (lng_text_order(table->cell[(((size_t)rows[middle] + 1u) * table->columns) + place], value,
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
    while ((end < table->rows) && (lng_text_order(table->cell[(((size_t)rows[end] + 1u) * table->columns) + place],
                                                  value, PLATFORM_TEXT_TO_TERMINATOR) == 0))
    {
        end += 1u;
    }
    *count = end - low;
    return (end > low) ? &rows[low] : NULL;
}

// 1 where the row `row` names a target, a ruleset's own word, and 0 where the word is the transpiler's
int lng_row_targeted(const LngTable *table, unsigned int row)
{
    return lng_cell_or_none(table, row, "target")[0] != '\0';
}

// 1 where `text` is one of the `count` texts at `texts`
int lng_one_of(const char *text, const char *const *texts, unsigned int count)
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
        const size_t length =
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
    return (LngKeyed *)lng_taken(platform_cell_taken((count + 1ULL) * sizeof(LngKeyed), platform_place_g_program_owner,
                                                     PLATFORM_TIER_TEMPORARY));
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
        (complemented + 1ULL) * sizeof(LngRun), platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY));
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
    lng_sorted(runs, run_count, sizeof(LngRun), lng_run_order);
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

void lng_table_check(const LngTable *table, const char *const *types, unsigned int count, LngNotes *defects)
{
    const unsigned int start = lng_operators_start(table);
    // each row's word, type and target as one key; the table lists twice a row whose key an earlier row holds
    LngKeyed *const keyed = lng_keyed_taken(table->rows);
    unsigned char *const twice = (unsigned char *)lng_taken(platform_cell_cleared(
        (size_t)table->rows + 1u, 1u, platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY));
    for (unsigned int row = 0u; row < table->rows; row += 1u)
    {
        VerbaLinea key_line = mmgr_line_over(keyed[row].key.text, sizeof(keyed[row].key.text));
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
        VerbaLinea key_line = mmgr_line_over(keyed[grouped].key.text, sizeof(keyed[grouped].key.text));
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
        (grouped + 1ULL) * sizeof(LngGroup), platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY));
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
        VerbaLinea words_line = mmgr_line_over(group->words, sizeof(group->words));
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
    lng_sorted(groups, group_count, sizeof(LngGroup), lng_group_order);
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
        VerbaLinea key_line = mmgr_line_over(keyed[row].key.text, sizeof(keyed[row].key.text));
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
    while (at != NULL)
    {
        const char *const upper = at + (sizeof(s_form) - 1u);
        const size_t uppers = EMBED_CALL(cellul.span, CatenaFinitaCfg, .src = upper, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                                         .other = "ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789_");
        const char *next = at + 1;
        if ((uppers != 0u) && (lng_text_order(&upper[uppers], ", \"", (size_t)(3u)) == 0))
        {
            const char *const name = &upper[uppers + 3u];
            const size_t length =
                EMBED_CALL(cellul.span, CatenaFinitaCfg, .src = name, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                           .other = "abcdefghijklmnopqrstuvwxyz0123456789_");
            if ((length != 0u) && (name[length] == '"'))
            {
                if (names != NULL)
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
static int lng_braced_at(const char *text, size_t at, size_t *name, size_t *length, size_t *past)
{
    if (text[at] != '{')
    {
        return 0;
    }
    const size_t characters = EMBED_CALL(cellul.span, CatenaFinitaCfg, .src = &text[at + 1u],
                                         .cap = PLATFORM_TEXT_TO_TERMINATOR, .other = s_lower);
    if (characters == 0u)
    {
        return 0;
    }
    size_t end = at + 1u + characters;
    if (text[end] == ':')
    {
        const size_t digits = EMBED_CALL(cellul.span, CatenaFinitaCfg, .src = &text[end + 1u],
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
    const size_t whole = EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = token, .cap = PLATFORM_TEXT_TO_TERMINATOR);
    if ((whole != 0u) && (EMBED_CALL(cellul.span, CatenaFinitaCfg, .src = token, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                                     .other = s_lower) == whole))
    {
        lng_few_add(names, token, whole);
        return;
    }
    const char *brace =
        EMBED_CALL(cellul.chr, CatenaFinitaCfg, .src = token, .cap = PLATFORM_TEXT_TO_TERMINATOR, .byte = '{');
    while (brace != NULL)
    {
        size_t name = 0u;
        size_t length = 0u;
        size_t past = 0u;
        // the brace lies inside the token, at or above its start
        const size_t at = (size_t)(brace - token);
        const int braced = lng_braced_at(token, at, &name, &length, &past);
        if (braced)
        {
            lng_few_add(names, &token[name], length);
        }
        const size_t next = braced ? past : (at + 1u);
        brace = EMBED_CALL(cellul.chr, CatenaFinitaCfg, .src = &token[next], .cap = PLATFORM_TEXT_TO_TERMINATOR,
                           .byte = '{');
    }
}

// The next word of the `length` characters at `text`, apart by space, from the place `at`, into `token`. The place
// moves past the word. The answer is 1, or 0 where no word stays
static int lng_token_next(const char *text, size_t length, size_t *at, LngWord *token)
{
    if (*at < length)
    {
        *at += EMBED_CALL(cellul.span, CatenaFinitaCfg, .src = &text[*at], .cap = length - *at, .other = s_space);
    }
    if (*at >= length)
    {
        return 0;
    }
    const size_t word =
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
                     EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = words.word[at].text, .cap = sizeof(LngWord)),
                     where);
    }
}

// the place of line `number` of the file at `path`, into `where`
static void lng_where(const char *path, unsigned int number, char *where, size_t capacity)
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
        size_t length = EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = text, .cap = PLATFORM_TEXT_TO_TERMINATOR);
        size_t place = 0u;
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
        lng_where(path, number, where, sizeof(where));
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
static void lng_lines_taken(LngLines *lines, unsigned int count, size_t bytes)
{
    lines->text = (char *)lng_taken(
        platform_cell_taken(bytes + 1u, platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY));
    lines->line = (const char **)lng_taken(platform_cell_taken(((size_t)count + 1u) * sizeof(const char *),
                                                               platform_place_g_program_owner,
                                                               PLATFORM_TIER_TEMPORARY));
    lines->count = count;
}

// the `length` bytes at `from` put into the texts of `lines` at `*at`, and `*at` past them
static void lng_part_put(LngLines *lines, size_t capacity, size_t *at, const char *from, size_t length)
{
    *at = verba_textus.put_n(
        &(VerbaTextusCfg){.out = lines->text, .cap = capacity, .at = *at, .text = from, .text_len = length});
}

// Each line of `file` cut at the blocks of the ruleset's language (klang.h). The part of a line in the text of a
// block goes into `inside`. The part outside every block goes into `outside`, and a block's opener and closer are
// part of the block. Each of the two that is not NULL gets one text for each line, and "" where the line has no such
// part. The two give back their cells through lng_lines_ended
static void lng_block_parts(KfileLines *file, LngLines *inside, LngLines *outside)
{
    // the lines joined, each ended by a newline, and where each starts. The entry past the last line is where the
    // text ends
    static char s_text_bytes[QRY_WRITER_RING_BYTES / 2ULL];
    size_t length = 0u;
    size_t *const starts = (size_t *)lng_taken(platform_cell_cleared(
        (size_t)file->lines + 1u, sizeof(size_t), platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY));
    KfileLinesWalk walk = {0};
    for (unsigned int at = 0u; at < file->lines; at += 1u)
    {
        const char *const line = kfile_lines_line(file, &walk, at);
        if (line == NULL)
        {
            lng_refused("a line of the file passes KFILE_LINE_BYTES");
        }
        starts[at] = length;
        length = verba_textus.put(
            &(VerbaTextusCfg){.out = s_text_bytes, .cap = sizeof(s_text_bytes), .at = length, .text = line});
        length = verba_littera.ch(
            &(VerbaLitteraCfg){.out = s_text_bytes, .cap = sizeof(s_text_bytes), .at = length, .ch = '\n'});
    }
    kfile_lines_walk_end(&walk);
    starts[file->lines] = length;
    if (!verba_finis.ok(&(VerbaFinisCfg){.cap = sizeof(s_text_bytes), .at = length}))
    {
        lng_refused("the lines of the file pass the bytes of its join");
    }
    // the blocks counted, then taken once at their count, then found again into the cell
    unsigned int blocks = 0u;
    size_t from = 0u;
    KlangBlock found;
    while (klang_block_find(s_text_bytes, length, from, "krs", &found))
    {
        blocks += 1u;
        from = found.closed;
    }
    KlangBlock *const block = (KlangBlock *)lng_taken(platform_cell_taken(
        ((size_t)blocks + 1u) * sizeof(KlangBlock), platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY));
    from = 0u;
    for (unsigned int at = 0u; (at < blocks) && klang_block_find(s_text_bytes, length, from, "krs", &block[at]); at += 1u)
    {
        from = block[at].closed;
    }
    // each part is at most its line, and each line ends in one terminator
    const size_t capacity = length + 1u;
    if (inside != NULL)
    {
        lng_lines_taken(inside, file->lines, capacity);
    }
    if (outside != NULL)
    {
        lng_lines_taken(outside, file->lines, capacity);
    }
    size_t in = 0u;
    size_t out = 0u;
    for (unsigned int at = 0u; at < file->lines; at += 1u)
    {
        const size_t start = starts[at];
        // the line ends before the newline that the join put after it
        const size_t end = starts[at + 1u] - 1u;
        const size_t in_start = in;
        const size_t out_start = out;
        size_t cursor = start;
        for (unsigned int one = 0u; one < blocks; one += 1u)
        {
            const size_t low = (block[one].text > start) ? block[one].text : start;
            const size_t high = (block[one].text_end < end) ? block[one].text_end : end;
            if ((inside != NULL) && (low < high))
            {
                lng_part_put(inside, capacity, &in, &s_text_bytes[low], high - low);
            }
            if ((block[one].closed <= cursor) || (block[one].opened >= end))
            {
                continue;
            }
            if ((outside != NULL) && (block[one].opened > cursor))
            {
                lng_part_put(outside, capacity, &out, &s_text_bytes[cursor], block[one].opened - cursor);
            }
            cursor = (block[one].closed < end) ? block[one].closed : end;
        }
        if ((outside != NULL) && (cursor < end))
        {
            lng_part_put(outside, capacity, &out, &s_text_bytes[cursor], end - cursor);
        }
        if (inside != NULL)
        {
            inside->text[in] = '\0';
            inside->line[at] = &inside->text[in_start];
            in += 1u;
        }
        if (outside != NULL)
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
    lng_block_parts(file, lines, NULL);
}

// every match of "folds the <fold> put for <put>" in `line`, the two put after the words of `folds` and `puts`
static void lng_folds(const char *line, LngFew *folds, LngFew *puts)
{
    static const char s_folds[] = "folds the ";
    static const char s_put[] = " put for ";
    const char *at = EMBED_CALL(cellul.find, CatenaFinitaCfg, .src = line, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                                .other = s_folds, .other_cap = PLATFORM_TEXT_TO_TERMINATOR, .ci = EMBED_FALSE);
    while (at != NULL)
    {
        const char *const fold = at + (sizeof(s_folds) - 1u);
        const size_t fold_length = EMBED_CALL(cellul.span_not, CatenaFinitaCfg, .src = fold,
                                              .cap = PLATFORM_TEXT_TO_TERMINATOR, .other = s_space);
        const char *next = at + 1;
        if ((fold_length != 0u) && (lng_text_order(&fold[fold_length], s_put, (size_t)(sizeof(s_put) - 1u)) == 0))
        {
            const char *const put = &fold[fold_length + (sizeof(s_put) - 1u)];
            const size_t put_length = EMBED_CALL(cellul.span_not, CatenaFinitaCfg, .src = put,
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
        const size_t length = EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = line, .cap = PLATFORM_TEXT_TO_TERMINATOR);
        size_t place = 0u;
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
        lng_where(path, at + 1u, where, sizeof(where));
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
                         EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = token[2].text, .cap = sizeof(LngWord)), where);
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
            size_t count = EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = named, .cap = sizeof(LngWord));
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
    LngLines outside = {NULL, NULL, 0u};
    lng_block_parts(file, NULL, &outside);
    lng_ksc_walk(path, &outside, used);
    lng_uses_taken(used);
    lng_ksc_walk(path, &outside, used);
    lng_uses_settled(used);
    lng_lines_ended(&outside);
}

// Every name in backticks, `[a-z_]+`, of the `length` characters at `text`, put into `words` where it is not NULL.
// The walk jumps from one backtick to the next. The answer is the count of names
static unsigned long long lng_ticked(const char *text, size_t length, LngWord *words)
{
    unsigned long long count = 0ULL;
    size_t at = 0u;
    while (at < length)
    {
        const char *const tick =
            (const char *)EMBED_CALL(memor.chr, MemoriaCfg, .src = &text[at], .bytes = length - at, .val = '`');
        if (tick == NULL)
        {
            return count;
        }
        // the tick lies inside the text, at or above `at`
        const size_t place = (size_t)(tick - text);
        const size_t characters =
            ((place + 1u) < length) ? EMBED_CALL(cellul.span, CatenaFinitaCfg, .src = &text[place + 1u],
                                                 .cap = length - place - 1u, .other = s_lower)
                                    : 0u;
        if ((characters != 0u) && ((place + 1u + characters) < length) && (text[place + 1u + characters] == '`'))
        {
            if (words != NULL)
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
int lng_field(const char *text, size_t length, char mark, unsigned int field, size_t *start, size_t *size)
{
    size_t at = 0u;
    for (unsigned int passed = 0u; passed < field; passed += 1u)
    {
        const char *const found = (const char *)EMBED_CALL(memor.chr, MemoriaCfg, .src = &text[at], .bytes = length - at,
                                                           .val = (uint8_t)mark);
        if (found == NULL)
        {
            return 0;
        }
        // the mark lies inside the text, at or above `at`
        at = (size_t)(found - text) + 1u;
    }
    const char *const next =
        (const char *)EMBED_CALL(memor.chr, MemoriaCfg, .src = &text[at], .bytes = length - at, .val = (uint8_t)mark);
    *start = at;
    // the next mark lies inside the text, at or above `at`
    *size = (next != NULL) ? (size_t)(next - &text[at]) : (length - at);
    return 1;
}

// The words gnascor's word map, `text`, lists under one type, put into `words` where it is not NULL. `type` is 0 for
// the things, 1 for the `doing` words and 2 for the `gluing` words. The answer is their count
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
    if ((things == NULL) || (doings == NULL) || (gluings == NULL))
    {
        return 0ULL;
    }
    unsigned long long count = 0ULL;
    size_t start = 0u;
    size_t size = 0u;
    if (type == 0u)
    {
        const char *line = things;
        while (line < doings)
        {
            // the section lies before the `doing` words, and each line inside it
            const size_t rest = (size_t)(doings - line);
            const char *const newline = EMBED_CALL(memor.chr, MemoriaCfg, .src = line, .bytes = rest, .val = '\n');
            const size_t length = (newline != NULL) ? (size_t)(newline - line) : rest;
            if ((EMBED_CALL(cellul.starts, CatenaFinitaCfg, .src = line, .cap = length, .other = "| ",
                            .ci = EMBED_FALSE)) &&
                (EMBED_CALL(cellul.find, CatenaFinitaCfg, .src = line, .cap = length, .other = "---",
                            .other_cap = PLATFORM_TEXT_TO_TERMINATOR, .ci = EMBED_FALSE) == NULL) &&
                (EMBED_CALL(cellul.find, CatenaFinitaCfg, .src = line, .cap = length, .other = "| type |",
                            .other_cap = PLATFORM_TEXT_TO_TERMINATOR, .ci = EMBED_FALSE) == NULL) &&
                lng_field(line, length, '|', 2u, &start, &size))
            {
                count += lng_ticked(&line[start], size, (words != NULL) ? &words[count] : NULL);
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
        const size_t rest = (size_t)(gluings - doings);
        const char *const newline = EMBED_CALL(memor.chr, MemoriaCfg, .src = doings, .bytes = rest, .val = '\n');
        return lng_ticked(doings, (newline != NULL) ? (size_t)(newline - doings) : rest, words);
    }
    const size_t length =
        EMBED_CALL(cellul.span_not, CatenaFinitaCfg, .src = gluings, .cap = PLATFORM_TEXT_TO_TERMINATOR, .other = "\n");
    return lng_field(gluings, length, '.', 1u, &start, &size) ? lng_ticked(&gluings[start], size, words) : 0ULL;
}

void lng_gnascor_lists(const char *text, LngWords *thing, LngWords *doing, LngWords *gluing)
{
    LngWords *const sets[3] = {thing, doing, gluing};
    for (unsigned int type = 0u; type < 3u; type += 1u)
    {
        const unsigned long long count = lng_gnascor_walk(text, type, NULL);
        sets[type]->word = lng_words_taken(count);
        (void)lng_gnascor_walk(text, type, sets[type]->word);
        sets[type]->count = lng_words_settled(sets[type]->word, count);
    }
}

// The length of a literal or a name at `text`, or 0 where none starts there. It reads a name in braces, a C name, a
// hex number with its u, or a decimal number with its suffix
static size_t lng_literal_at(const char *text)
{
    size_t name = 0u;
    size_t length = 0u;
    size_t past = 0u;
    if (lng_braced_at(text, 0u, &name, &length, &past))
    {
        return past;
    }
    static const char s_name_start[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz_";
    if ((text[0] != '\0') && (EMBED_CALL(cellul.chr, CatenaFinitaCfg, .src = s_name_start,
                                         .cap = PLATFORM_TEXT_TO_TERMINATOR, .byte = text[0]) != NULL))
    {
        return 1u + EMBED_CALL(cellul.span, CatenaFinitaCfg, .src = &text[1], .cap = PLATFORM_TEXT_TO_TERMINATOR,
                               .other = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz_0123456789");
    }
    if ((text[0] == '0') && (text[1] == 'x'))
    {
        const size_t digits = EMBED_CALL(cellul.span, CatenaFinitaCfg, .src = &text[2],
                                         .cap = PLATFORM_TEXT_TO_TERMINATOR, .other = "0123456789abcdefABCDEF");
        if (digits != 0u)
        {
            return 2u + digits + ((text[2u + digits] == 'u') ? 1u : 0u);
        }
    }
    const size_t digits = EMBED_CALL(cellul.span, CatenaFinitaCfg, .src = text, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                                     .other = "0123456789");
    if (digits == 0u)
    {
        return 0u;
    }
    static const char *const s_suffix[5] = {"ull", "ul", "u", "ll", "l"};
    for (unsigned int at = 0u; at < 5u; at += 1u)
    {
        const size_t suffix =
            EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = s_suffix[at], .cap = PLATFORM_TEXT_TO_TERMINATOR);
        if (lng_text_order(&text[digits], s_suffix[at], (size_t)(suffix)) == 0)
        {
            return digits + suffix;
        }
    }
    return digits;
}

// the operator the punctuator `punctuator` writes: a compound assignment its operator, every other punctuator itself
static void lng_punctuator_operator(const char *punctuator, LngWord *operator_word)
{
    const size_t length =
        EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = punctuator, .cap = PLATFORM_TEXT_TO_TERMINATOR);
    static const char *const s_compared[4] = {"<=", ">=", "==", "!="};
    // a compound assignment of C ends in one `=`, and its operator is the rest
    const int compound = (length > 1u) && (punctuator[length - 1u] == '=') && !lng_one_of(punctuator, s_compared, 4u);
    lng_word_set(operator_word, punctuator, compound ? (length - 1u) : length);
}

void lng_c_operators(const char *text, LngFew *operators)
{
    operators->count = 0u;
    const size_t length = EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = text, .cap = PLATFORM_TEXT_TO_TERMINATOR);
    // The text with each written newline a newline, then each note from `//` to the next backslash cut, then each
    // literal and name a space. Each of the three is a cell of the temporary tier that the call gives back
    char *const unescaped = (char *)lng_taken(
        platform_cell_taken(length + 1u, platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY));
    size_t size = 0u;
    for (size_t at = 0u; at < length;)
    {
        const char *const slash =
            (const char *)EMBED_CALL(memor.chr, MemoriaCfg, .src = &text[at], .bytes = length - at, .val = '\\');
        // the backslash lies inside the text, at or above `at`
        const size_t plain = (slash != NULL) ? (size_t)(slash - &text[at]) : (length - at);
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
    char *const unnoted = (char *)lng_taken(
        platform_cell_taken(size + 1u, platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY));
    size_t copied = 0u;
    for (size_t at = 0u; at < size;)
    {
        const char *const note =
            EMBED_CALL(cellul.find, CatenaFinitaCfg, .src = &unescaped[at], .cap = size - at, .other = "//",
                       .other_cap = PLATFORM_TEXT_TO_TERMINATOR, .ci = EMBED_FALSE);
        // the note lies inside the text, at or above `at`
        const size_t plain = (note != NULL) ? (size_t)(note - &unescaped[at]) : (size - at);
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
    char *const stripped = (char *)lng_taken(
        platform_cell_taken(copied + 1u, platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY));
    size_t left = 0u;
    for (size_t at = 0u; at < copied;)
    {
        const size_t literal = lng_literal_at(&unnoted[at]);
        stripped[left] = (literal != 0u) ? ' ' : unnoted[at];
        left += 1u;
        at += (literal != 0u) ? literal : 1u;
    }
    stripped[left] = '\0';

    // each punctuator the text writes, marked once at its place among C's punctuators
    unsigned char seen[LNG_PUNCTUATORS] = {0u};
    for (size_t at = 0u; at < left;)
    {
        at += EMBED_CALL(cellul.span, CatenaFinitaCfg, .src = &stripped[at], .cap = left - at, .other = s_space);
        if (at >= left)
        {
            break;
        }
        unsigned int which = 0u;
        while ((which < LNG_PUNCTUATORS) &&
               (lng_text_order(&stripped[at], s_punctuators[which],
                               (size_t)(EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = s_punctuators[which],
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
        if ((seen[which] != 0u) && lng_one_of(operator_word.text, g_lng_checked, LNG_CHECKED))
        {
            lng_few_add(operators, operator_word.text,
                        EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = operator_word.text, .cap = sizeof(LngWord)));
        }
    }
    lng_few_settled(operators);
    platform_cell_released(stripped, platform_place_g_program_owner);
    platform_cell_released(unnoted, platform_place_g_program_owner);
    platform_cell_released(unescaped, platform_place_g_program_owner);
}
