// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// Catalog: LNG-4-018
//
// What makes two German books differ, for Section 4.13 of theory/workbooks/orior.
//
//   Usage:  examples/language/build_language.sh german_variation [corpora]
//
// Three centuries of change in German move the measurement by five percent. What covers that is that two books are two
// books. That is a rest with a name and nothing in it, and this program opens it.
//
// The archive names every text for its author and its year. Three comparisons come from one prepared corpus, with no
// guess in them. They are two works by one author, two works by two authors of one century, and two works from two
// centuries. Each adds one change to the comparison before it. The differences between them are what that
// thing is worth.
//
// The other results predict that the century is worth almost nothing, as it was worth five percent. The author must be
// worth little, as this measurement tells seven English authors apart only 35 percent of the time. If both are small,
// most of what separates two books is neither of them. That rest then has a size, even where it has no name.
#include "memoria_operor/memoria_operor.h"
#include "platform/platform.h"

#include "../german_texts.h"
#include "../language_report.h"

#define VARIATION_PLACE platform_place_g_program_owner
// an author with many works does not decide the number of one author alone
#define VARIATION_WORKS_MOST 6u
#define VARIATION_TEXTS_LEAST 60u
#define VARIATION_PAIRS_LEAST 20u

// the squares of every text, and the bytes of the largest member with its packed copy
unsigned long long program_pool_bytes(int count, char **words)
{
    (void)count;
    (void)words;
    return 1ULL << 28u;
}

// by the author, then the year. The sort keeps the order of two works of one year
static int variation_order(const void *left, const void *right)
{
    const GermanText *const one = (const GermanText *)left;
    const GermanText *const other = (const GermanText *)right;
    const embed_iword differs = EMBED_CALL(memor.cmp, MemoriaCfg, .src = one->author.name, .other = other->author.name,
                                           .bytes = TEXT_CORPUS_NAME);
    if (differs != 0)
    {
        return (differs < 0) ? -1 : 1;
    }
    return (one->year == other->year) ? 0 : ((one->year < other->year) ? -1 : 1);
}

static int variation_same(const GermanText *one, const GermanText *other)
{
    return EMBED_CALL(memor.cmp, MemoriaCfg, .src = one->author.name, .other = other->author.name,
                      .bytes = TEXT_CORPUS_NAME) == 0;
}

// The authors of the texts from `texts` on, sorted with `spare`, and those of them with two works or more
static unsigned int variation_authors(GermanText *texts, unsigned int count, GermanText *spare, unsigned int *repeated)
{
    unsigned int authors = 0u;
    *repeated = 0u;
    (void)EMBED_CALL(memor.sort, MemoriaCfg, .dst = texts, .bytes = EMBED_SIZEOF(GermanText), .scratch = spare,
                     .count = (embed_word)count, .order = variation_order);
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        const int first = (at == 0u) || !variation_same(&texts[at - 1u], &texts[at]);
        authors += first ? 1u : 0u;
        *repeated += (first && ((at + 1u) < count) && variation_same(&texts[at], &texts[at + 1u])) ? 1u : 0u;
    }
    return authors;
}

static void variation_percent_put(VerbaLinea *line, const char *label, double share)
{
    mmgr_line_put(line, label);
    mmgr_line_fixed(line, 100.0 * share, 0u, 0u, EMBED_FALSE);
    mmgr_line_put(line, " percent\n");
}

static void variation_value_put(VerbaLinea *line, const char *label, double value, const char *end)
{
    mmgr_line_put(line, label);
    mmgr_line_fixed(line, value, 4u, 0u, EMBED_FALSE);
    mmgr_line_put(line, end);
}

// the three mean distances, and what each step between them is worth
static void variation_shares_put(VerbaLinea *line, const GermanText *texts, unsigned int count)
{
    static const char *const labels[3] = {"the author, and so the century", "the century, not the author", "neither"};
    double means[3] = {0.0, 0.0, 0.0};
    unsigned int pairs[3] = {0u, 0u, 0u};
    for (unsigned int one = 0u; one < count; one += 1u)
    {
        for (unsigned int other = one + 1u; other < count; other += 1u)
        {
            const unsigned int side = variation_same(&texts[one], &texts[other])
                                          ? 0u
                                          : ((texts[one].century == texts[other].century) ? 1u : 2u);
            means[side] += symbol_web_distance(texts[one].web, texts[other].web, GERMAN_WIDTH);
            pairs[side] += 1u;
        }
    }
    int every = 1;
    mmgr_line_put(line, "\n  ");
    language_report_name(line, "two works that share", 38u);
    language_report_name(line, "pairs", 9u);
    mmgr_line_put(line, "how far apart\n");
    for (unsigned int side = 0u; side < 3u; side += 1u)
    {
        means[side] /= (pairs[side] != 0u) ? (double)pairs[side] : 1.0;
        every = every && (pairs[side] >= VARIATION_PAIRS_LEAST);
        if (pairs[side] >= VARIATION_PAIRS_LEAST)
        {
            mmgr_line_put(line, "  ");
            language_report_name(line, labels[side], 38u);
            language_report_count(line, pairs[side], 9u);
            variation_value_put(line, "", means[side], "\n");
        }
    }
    if (!every)
    {
        return;
    }
    const double author = means[1] - means[0];
    const double century = means[2] - means[1];
    variation_value_put(line, "\n  sharing an author is worth        ", author, "\n");
    variation_value_put(line, "  sharing a century is worth        ", century, "\n");
    variation_value_put(line, "  what remains between two works    ", means[0], "\n");
    variation_value_put(line, "  the whole distance between two unrelated works is ", means[2], ", of which\n");
    variation_percent_put(line, "    the author accounts for ", author / means[2]);
    variation_percent_put(line, "    the century accounts for ", century / means[2]);
    variation_percent_put(line, "    neither accounts for    ", means[0] / means[2]);
}

int program_main(int argc, char **argv)
{
    const char *const folder = (argc > 1) ? argv[1] : "build/corpora";
    VerbaLinea *const line = platform_line_out();
    // Both cells last to the end of the program, past the cells of each archive: the persistent tier. The second half
    // of the texts is the room of their sort
    GermanText *const texts = (GermanText *)platform_cell_cleared(2ULL * GERMAN_TEXTS_MOST, EMBED_SIZEOF(GermanText),
                                                                  VARIATION_PLACE, PLATFORM_TIER_PERSISTENT);
    double *const webs =
        (double *)platform_cell_cleared((unsigned long long)GERMAN_TEXTS_MOST * GERMAN_WIDTH, EMBED_SIZEOF(double),
                                        VARIATION_PLACE, PLATFORM_TIER_PERSISTENT);
    unsigned int count = 0u;
    unsigned int repeated = 0u;
    int ok = (texts != EMBED_NULL) && (webs != EMBED_NULL);
    for (unsigned int century = 0u; ok && (century < GERMAN_CENTURIES); century += 1u)
    {
        const int read = german_texts_read(&(GermanTextsCfg){.folder = folder,
                                                             .century = century,
                                                             .most = GERMAN_TEXTS_MOST - count,
                                                             .place = VARIATION_PLACE,
                                                             .texts = &texts[count],
                                                             .webs = &webs[(unsigned long long)count * GERMAN_WIDTH]});
        ok = read >= 0;
        if (ok)
        {
            // Explicit cast of a count that is not negative here
            const unsigned int here = (unsigned int)read;
            mmgr_line_put(line, "  ");
            mmgr_line_put(line, german_century(century));
            mmgr_line_put(line, ": ");
            mmgr_line_decimal(line, here, 1u);
            mmgr_line_put(line, " texts long enough, ");
            mmgr_line_decimal(line, variation_authors(&texts[count], here, &texts[GERMAN_TEXTS_MOST], &repeated), 1u);
            mmgr_line_put(line, " authors\n");
            count += here;
        }
    }
    // a corpus at the bound can hold more texts than the program took
    if (!ok || (count == GERMAN_TEXTS_MOST))
    {
        mmgr_line_put(line, "  an archive did not read, or it does not fit the measurement\n");
        return 1;
    }
    if (count < VARIATION_TEXTS_LEAST)
    {
        mmgr_line_put(line, "\n  only ");
        mmgr_line_decimal(line, count, 1u);
        mmgr_line_put(line, " texts\n");
        return 0;
    }
    (void)variation_authors(texts, count, &texts[GERMAN_TEXTS_MOST], &repeated);
    unsigned int kept = 0u;
    unsigned int works = 0u;
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        works = ((at != 0u) && variation_same(&texts[kept - 1u], &texts[at])) ? (works + 1u) : 1u;
        if (works <= VARIATION_WORKS_MOST)
        {
            texts[kept] = texts[at];
            kept += 1u;
        }
    }
    const unsigned int authors = variation_authors(texts, kept, &texts[GERMAN_TEXTS_MOST], &repeated);
    mmgr_line_put(line, "\n  ");
    mmgr_line_decimal(line, kept, 1u);
    mmgr_line_put(line, " texts read, ");
    mmgr_line_decimal(line, authors, 1u);
    mmgr_line_put(line, " authors, ");
    mmgr_line_decimal(line, repeated, 1u);
    mmgr_line_put(line, " of them with more than one work\n");
    variation_shares_put(line, texts, kept);
    return 0;
}
