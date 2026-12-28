// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// Catalog: LNG-4-033
//
// How is a procedure arranged, over the centuries in which people wrote them down? For Section 4.13 of
// theory/workbooks/orior.
//
//   Usage:  examples/language/build_language.sh procedure_arc [corpora] [dates]
//
// Every other text in this work is either a procedure for a machine, as source code is, or no procedure. A recipe is
// between them. It tells a person how to do a thing, in the order of the work, and leaves out what the reader knows.
// No one has what a reader knew in 1390, nor the measures, the plants and the methods. The page keeps the shape of an
// instruction.
//
// Two statements about that shape need nothing of the content. The first is about the arrangement. A recent recipe has
// one order, the things and then the steps, and an older one has another logic. An order counts for something where a
// shuffle takes something away.
//
// The second is about how alike the books are. A standard came late. Before it each author had an order, and the books
// of one period must be further apart. That is a distance between books, and it needs no standard to compare with.
//
// One fault stays. The Roman book is a recent English translation, and the medieval one is a later edition. The date of
// a text and the date of its language are two things here. The report gives both for each book, and no mean of them.
#include "cellularum_laboro/cellularum_laboro.h"
#include "compute/instrument/dispersion/dispersion.h"
#include "compute/instrument/unicode_class/unicode_class.h"
#include "memoria_operor/memoria_operor.h"
#include "platform/platform.h"

#include "../../0_experimental/exact_zeta/zeta_shuffle.h"
#include "../language_report.h"

#define ARC_PLACE platform_place_g_program_owner
#define ARC_CAP 400000u
#define ARC_LEAST 90000u
#define ARC_RANKS 48u
#define ARC_WIDTH (ARC_RANKS * ARC_RANKS)
#define ARC_SEED 0x51F7u
// The least uses of a word, which is lower than that of a symbol. A book has far fewer of one word than of one
// character
#define ARC_USES_LEAST 24u
#define ARC_LETTERS_LEAST 3u
#define ARC_WORDS_LEAST 20000u
#define ARC_MARKS_LEAST 20u
#define ARC_BOOKS_LEAST 5u
#define ARC_BOOKS_MOST 256u
// the year that divides the two periods, and the year of a book with no date, which puts it last
#define ARC_YEAR 1810u
#define ARC_UNDATED 9999u
// the characters of a title that a row keeps, and the ones that a line prints
#define ARC_TITLE 44u
#define ARC_TITLE_PUT 40u
#define ARC_FIELDS_LEAST 4u

typedef struct
{
    unsigned int title[ARC_TITLE];
    unsigned int title_count;
    unsigned int born;
    int dated;
    double moved;
    const double *web;
} ArcBook;

// a word of a book: its bytes, its length and its place among the words
typedef struct
{
    const char *bytes;
    unsigned int length;
    unsigned int at;
} ArcWord;

// the texts at 4 bytes a symbol, the words of one text with the room of their sort, and a square for each
unsigned long long program_pool_bytes(int count, char **words)
{
    (void)count;
    (void)words;
    return 1ULL << 28u;
}

static int arc_word_order(const void *left, const void *right)
{
    const ArcWord *const one = (const ArcWord *)left;
    const ArcWord *const other = (const ArcWord *)right;
    if (one->length != other->length)
    {
        return (one->length < other->length) ? -1 : 1;
    }
    const embed_iword differs =
        EMBED_CALL(memor.cmp, MemoriaCfg, .src = one->bytes, .other = other->bytes, .bytes = (embed_word)one->length);
    return (differs == 0) ? 0 : ((differs < 0) ? -1 : 1);
}

// The runs of the letters a to z in the lower case of a text, each of three letters or more, into `words`. `bytes` has
// room for the text and a byte more. The count of the words
static unsigned int arc_words(const TextCorpusText *text, char *bytes, ArcWord *words)
{
    unsigned int count = 0u;
    unsigned int length = 0u;
    for (unsigned int at = 0u; at <= text->count; at += 1u)
    {
        // the second code point of a lower case is a mark, which ends the run
        unsigned int lower[2] = {0u, 0u};
        const unsigned int lowers = (at < text->count) ? unicode_lower(text->symbols[at], lower) : 1u;
        const int letter = (lower[0] >= 'a') && (lower[0] <= 'z');
        // Explicit cast of a letter of ASCII, which a char holds
        bytes[at] = letter ? (char)lower[0] : '\0';
        length += letter ? 1u : 0u;
        if (letter && (lowers == 1u))
        {
            continue;
        }
        if (length >= ARC_LETTERS_LEAST)
        {
            words[count] =
                (ArcWord){.bytes = &bytes[(letter ? (at + 1u) : at) - length], .length = length, .at = count};
            count += 1u;
        }
        length = 0u;
    }
    return count;
}

// The mean dispersion of the words with enough uses, or DISPERSION_NONE where they are few
static double arc_spread(const unsigned int *numbers, unsigned int count, unsigned int distinct, DispersionUses *uses)
{
    double sum = 0.0;
    unsigned int marks = 0u;
    dispersion_counted(numbers, count, distinct, uses);
    for (unsigned int word = 0u; word < distinct; word += 1u)
    {
        const double one = dispersion_of(&uses[word], ARC_USES_LEAST);
        sum += (one != DISPERSION_NONE) ? one : 0.0;
        marks += (one != DISPERSION_NONE) ? 1u : 0u;
    }
    return (marks >= ARC_MARKS_LEAST) ? (sum / (double)marks) : DISPERSION_NONE;
}

// How much each word keeps to one part of a book, against the same words in a drawn order.
//
// An arrangement belongs to a whole book, and the square to neighbors. A shuffle of blocks moved the square by less
// than 0.03 and said nothing. The arrangement shows in where a word stands. A book of separate recipes keeps the word
// for a plant inside the recipe that asks for it. A book that wanders puts the same word in every part.
//
// DISPERSION_NONE where the book is too short, or -2 where the pool cannot meet a cell
static double arc_moved(const TextCorpusText *text)
{
    const unsigned long long room = (unsigned long long)text->count + 1ULL;
    double moved = -2.0;
    // each cell goes back at the end of this call: the temporary tier. A word and the space after it take four symbols
    const unsigned long long most = (room / (ARC_LETTERS_LEAST + 1u)) + 1ULL;
    char *const bytes = (char *)platform_cell_taken(room, ARC_PLACE, PLATFORM_TIER_TEMPORARY);
    ArcWord *const words =
        (ArcWord *)platform_cell_taken(2ULL * most * EMBED_SIZEOF(ArcWord), ARC_PLACE, PLATFORM_TIER_TEMPORARY);
    unsigned int *const numbers =
        (unsigned int *)platform_cell_taken(most * EMBED_SIZEOF(unsigned int), ARC_PLACE, PLATFORM_TIER_TEMPORARY);
    DispersionUses *const uses =
        (DispersionUses *)platform_cell_taken(most * EMBED_SIZEOF(DispersionUses), ARC_PLACE, PLATFORM_TIER_TEMPORARY);
    if ((bytes != EMBED_NULL) && (words != EMBED_NULL) && (numbers != EMBED_NULL) && (uses != EMBED_NULL))
    {
        const unsigned int count = arc_words(text, bytes, words);
        unsigned int distinct = 0u;
        moved = DISPERSION_NONE;
        (void)EMBED_CALL(memor.sort, MemoriaCfg, .dst = words, .bytes = EMBED_SIZEOF(ArcWord), .scratch = &words[most],
                         .count = (embed_word)count, .order = arc_word_order);
        for (unsigned int at = 0u; at < count; at += 1u)
        {
            distinct += ((at == 0u) || (arc_word_order(&words[at - 1u], &words[at]) != 0)) ? 1u : 0u;
            numbers[words[at].at] = distinct - 1u;
        }
        const double straight =
            (count >= ARC_WORDS_LEAST) ? arc_spread(numbers, count, distinct, uses) : DISPERSION_NONE;
        ZetaTwister twister;
        twister_seed(&twister, ARC_SEED);
        for (unsigned int at = count; at > 1u; at -= 1u)
        {
            const unsigned int other = twister_below(&twister, at);
            const unsigned int held = numbers[at - 1u];
            numbers[at - 1u] = numbers[other];
            numbers[other] = held;
        }
        const double loose = (straight != DISPERSION_NONE) ? arc_spread(numbers, count, distinct, uses) : 0.0;
        moved = (loose > 0.0) ? (straight / loose) : DISPERSION_NONE;
    }
    platform_cell_released(uses, ARC_PLACE);
    platform_cell_released(numbers, ARC_PLACE);
    platform_cell_released(words, ARC_PLACE);
    platform_cell_released(bytes, ARC_PLACE);
    return moved;
}

// a whole number that fills the `size` bytes at `text`. 1, or 0 where they are not all digits
static int arc_number(const char *text, embed_word size, unsigned int *number)
{
    *number = 0u;
    if ((size == 0u) || (EMBED_CALL(cellul.span, CatenaFinitaCfg, .src = text, .cap = size, .other = "0123456789",
                                    .other_cap = 11u) != size))
    {
        return 0;
    }
    for (embed_word at = 0u; at < size; at += 1u)
    {
        *number = (*number * 10u) + (unsigned int)(text[at] - '0');
    }
    return 1;
}

// A line of the table of dates: the number of a book, its title, the birth year of its author, and one field more. A
// title can have commas. The title and the year go into the book where the number is `wanted`
static void arc_date_line(const char *line, embed_word size, unsigned int wanted, ArcBook *book)
{
    embed_word last = 0u;
    embed_word before = 0u;
    embed_word first = size;
    unsigned int commas = 0u;
    unsigned int number = 0u;
    for (embed_word at = 0u; at < size; at += 1u)
    {
        const embed_word next = EMBED_CALL(cellul.span_not, CatenaFinitaCfg, .src = &line[at], .cap = size - at,
                                           .other = ",", .other_cap = 2u);
        at += next;
        if (at < size)
        {
            first = (commas == 0u) ? at : first;
            before = last;
            last = at;
            commas += 1u;
        }
    }
    if ((commas < (ARC_FIELDS_LEAST - 1u)) || !arc_number(line, first, &number) || (number != wanted))
    {
        return;
    }
    book->dated = arc_number(&line[before + 1u], last - before - 1u, &book->born);
    book->title_count =
        text_corpus_symbols((const unsigned char *)&line[first + 1u], before - first - 1u, book->title, ARC_TITLE);
}

// The title and the date of a book as the catalog that gave it states them. The first number of four digits in a book
// is as often a street or a page, and it put a book of 1919 at 1600
static void arc_dated(const char *table, unsigned long long size, const char *label, ArcBook *book)
{
    const embed_word prefix = 7u;
    unsigned int wanted = 0u;
    const embed_word length = EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = label, .cap = TEXT_CORPUS_NAME);
    book->title_count = text_corpus_symbols((const unsigned char *)"unnamed", 7u, book->title, ARC_TITLE);
    if ((table == EMBED_NULL) || !arc_number(&label[prefix], length - prefix, &wanted))
    {
        return;
    }
    unsigned long long at = 0ULL;
    for (unsigned int row = 0u; at < size; row += 1u)
    {
        const embed_word span = EMBED_CALL(cellul.span_not, CatenaFinitaCfg, .src = &table[at],
                                           .cap = (embed_word)(size - at), .other = "\r\n", .other_cap = 3u);
        // the first row names the fields
        if (row != 0u)
        {
            arc_date_line(&table[at], span, wanted, book);
        }
        at += span;
        at += ((at < size) && (table[at] == '\r')) ? 1ULL : 0ULL;
        at += ((at < size) && (table[at] == '\n')) ? 1ULL : 0ULL;
    }
}

static unsigned int arc_year(const ArcBook *book)
{
    return (book->dated && (book->born != 0u)) ? book->born : ARC_UNDATED;
}

static void arc_year_put(VerbaLinea *line, const ArcBook *book)
{
    if (arc_year(book) == ARC_UNDATED)
    {
        language_report_name(line, "unknown", 9u);
        return;
    }
    language_report_count(line, book->born, 9u);
}

// the books in the order of their dates, two of one date in the order of their names
static void arc_books_put(VerbaLinea *line, const ArcBook *books, unsigned int count)
{
    unsigned int order[ARC_BOOKS_MOST];
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        unsigned int place = 0u;
        for (unsigned int other = 0u; other < count; other += 1u)
        {
            place += ((arc_year(&books[other]) < arc_year(&books[at])) ||
                      ((arc_year(&books[other]) == arc_year(&books[at])) && (other < at)))
                         ? 1u
                         : 0u;
        }
        order[place] = at;
    }
    mmgr_line_put(line, "  ");
    language_report_name(line, "book", 40u);
    language_report_name(line, "written", 9u);
    language_report_name(line, "language", 9u);
    mmgr_line_put(line, "words retained in place\n");
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        const ArcBook *const book = &books[order[at]];
        mmgr_line_put(line, "  ");
        for (unsigned int symbol = 0u; symbol < ARC_TITLE_PUT; symbol += 1u)
        {
            language_report_symbol(line, (symbol < book->title_count) ? book->title[symbol] : ' ');
        }
        mmgr_line_ch(line, ' ');
        arc_year_put(line, book);
        arc_year_put(line, book);
        mmgr_line_fixed(line, book->moved, 4u, 0u, EMBED_FALSE);
        mmgr_line_ch(line, '\n');
    }
}

// The correlation of the ranks of the dates with the ranks of the measurement, over the books with a date. Two equal
// dates take their ranks in the order of the names
static double arc_correlation(const ArcBook *books, unsigned int count, unsigned int dated)
{
    const double middle = ((double)dated - 1.0) / 2.0;
    double products = 0.0;
    double squares = 0.0;
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        unsigned int year = 0u;
        unsigned int moved = 0u;
        for (unsigned int other = 0u; books[at].dated && (other < count); other += 1u)
        {
            const int before = other < at;
            const int counts = books[other].dated;
            year +=
                (counts && ((books[other].born < books[at].born) || (before && (books[other].born == books[at].born))))
                    ? 1u
                    : 0u;
            moved += (counts &&
                      ((books[other].moved < books[at].moved) || (before && (books[other].moved == books[at].moved))))
                         ? 1u
                         : 0u;
        }
        products += books[at].dated ? (((double)year - middle) * ((double)moved - middle)) : 0.0;
        squares += books[at].dated ? (((double)year - middle) * ((double)year - middle)) : 0.0;
    }
    return products / squares;
}

// how far the books of one period are from each other, and how many they are
static double arc_period(const ArcBook *books, unsigned int count, int late, unsigned int *held)
{
    double sum = 0.0;
    unsigned int pairs = 0u;
    *held = 0u;
    for (unsigned int one = 0u; one < count; one += 1u)
    {
        if (!books[one].dated || ((books[one].born >= ARC_YEAR) != late))
        {
            continue;
        }
        *held += 1u;
        for (unsigned int other = one + 1u; other < count; other += 1u)
        {
            if (books[other].dated && ((books[other].born >= ARC_YEAR) == late))
            {
                sum += symbol_web_distance(books[one].web, books[other].web, ARC_WIDTH);
                pairs += 1u;
            }
        }
    }
    return (pairs != 0u) ? (sum / (double)pairs) : 0.0;
}

static void arc_dated_put(VerbaLinea *line, const ArcBook *books, unsigned int count)
{
    unsigned int dated = 0u;
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        dated += books[at].dated ? 1u : 0u;
    }
    if (dated < ARC_BOOKS_LEAST)
    {
        return;
    }
    mmgr_line_put(line, "\n  clustering against when the author was born: rho ");
    mmgr_line_fixed(line, arc_correlation(books, count, dated), 3u, 0u, EMBED_FALSE);
    mmgr_line_put(line, " over ");
    mmgr_line_decimal(line, dated, 1u);
    mmgr_line_put(line, " books\n  a positive value means the later a book is, the more its order carries\n");
    // how far the books of a period are from each other, a distance that a standard makes smaller
    unsigned int early_count = 0u;
    unsigned int late_count = 0u;
    const double early = arc_period(books, count, 0, &early_count);
    const double late = arc_period(books, count, 1, &late_count);
    if ((early_count < 2u) || (late_count < 2u))
    {
        return;
    }
    mmgr_line_put(line, "\n  authors born before 1810 sit ");
    mmgr_line_fixed(line, early, 4u, 0u, EMBED_FALSE);
    mmgr_line_put(line, " from each other, ");
    mmgr_line_decimal(line, early_count, 1u);
    mmgr_line_put(line, " of them\n  authors born from 1810 on sit ");
    mmgr_line_fixed(line, late, 4u, 0u, EMBED_FALSE);
    mmgr_line_put(line, " from each other, ");
    mmgr_line_decimal(line, late_count, 1u);
    mmgr_line_put(line, " of them\n");
}

int program_main(int argc, char **argv)
{
    const char *const folder = (argc > 1) ? argv[1] : "build/corpora";
    const char *const dates = (argc > 2) ? argv[2] : "build/recipe_dates.csv";
    VerbaLinea *const line = platform_line_out();
    ArcBook books[ARC_BOOKS_MOST];
    TextCorpus corpus;
    if (!text_corpus_read(&(TextCorpusCfg){.folder = folder,
                                           .prefix = "recipe_",
                                           .cap = ARC_CAP,
                                           .least = ARC_LEAST,
                                           .place = ARC_PLACE,
                                           .corpus = &corpus}) ||
        (corpus.text_count > ARC_BOOKS_MOST))
    {
        mmgr_line_put(line, "  the corpora did not read\n");
        return 1;
    }
    // The squares last to the end of the program, past the cells of each text: the persistent tier
    double *const webs = (double *)platform_cell_cleared((corpus.text_count + 1ULL) * ARC_WIDTH, EMBED_SIZEOF(double),
                                                         ARC_PLACE, PLATFORM_TIER_PERSISTENT);
    unsigned long long size = 0ULL;
    unsigned int count = 0u;
    int ok = webs != EMBED_NULL;
    // with no table, no book has a title or a date
    const char *const table = (const char *)platform_file_mapped(dates, &size);
    for (unsigned int at = 0u; ok && (at < corpus.text_count); at += 1u)
    {
        const TextCorpusText *const text = &corpus.texts[at];
        double *const web = &webs[(unsigned long long)count * ARC_WIDTH];
        const double moved = arc_moved(text);
        const int made = language_report_web(text->symbols, text->count, ARC_RANKS, ARC_PLACE, web);
        ok = (moved > -2.0) && (made != LANGUAGE_WEB_NO_ROOM);
        if (ok && (moved != DISPERSION_NONE) && (made == LANGUAGE_WEB_MADE))
        {
            books[count] = (ArcBook){.moved = moved, .web = web};
            arc_dated(table, size, text->label, &books[count]);
            count += 1u;
        }
    }
    if (table != EMBED_NULL)
    {
        platform_file_unmapped((const unsigned char *)table, size);
    }
    if (!ok)
    {
        mmgr_line_put(line, "  the pool cannot hold the measurement\n");
        return 1;
    }
    if (count < ARC_BOOKS_LEAST)
    {
        mmgr_line_put(line, "  too few cookery books to compare\n");
        return 0;
    }
    arc_books_put(line, books, count);
    arc_dated_put(line, books, count);
    return 0;
}
