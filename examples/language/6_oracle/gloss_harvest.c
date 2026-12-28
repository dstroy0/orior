// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// Catalog: LNG-6-002
//
// The glossed examples of a volume of papers, and what their English translation throws away. For Section 4.13 of
// theory/workbooks/orior.
//
//   Usage:  examples/language/build_language.sh gloss_harvest build/papers icsnl2016
//
// Robertson and others end their paper on Lower Chehalis with a request for work that shows the literal content of
// Salish words. They give an example. The word for people is many=mouths=in.a.longhouse, and no English translation has
// that. To them a lexicographer gets it back by hand from what an elder explains.
//
// No hand is necessary, as the interlinear form already has both halves. An example has three lines: the form with the
// bounds of its morphemes, a gloss of each morpheme, and a translation. The second line is what the word composes. The
// third is what English keeps. The difference between them is the metaphor.
//
// That difference is a count. A word of five morphemes with one English word for it has four morphemes of a scene that
// the translation threw away. The morphemes for each English word say how much of the picture a reader of the English
// never sees. It is a lower bound, as a translation can keep the scene and be long.
//
// The text of the pages has no glottal and no retracted consonants in the first line, and a measurement of the sounds
// would fail. The other two lines are nearly plain ASCII and came through, and the program needs only those.
//
// What can this not see? The signs of a bound belong to authors. Van Eijk writes "=" for a telic reduplication, in the
// volume where Robertson writes it for a lexical suffix. A count of one sign across papers counts two things. Thus the
// morphemes come from every sign together, and the question for one paper needs a reader who opens it.
#include "compute/instrument/interlinear_gloss/interlinear_gloss.h"
#include "memoria_operor/memoria_operor.h"
#include "platform/platform.h"

#include "../language_report.h"

#define GLOSS_PLACE platform_place_g_program_owner
// how many examples the report prints, and how much of each line
#define GLOSS_SHOWN 8u
#define GLOSS_SHOWN_ENGLISH 66u
#define GLOSS_SHOWN_GLOSS 100u

// an example by its morphemes for each English word, and its place among the examples
typedef struct
{
    double ratio;
    unsigned int at;
} GlossRatio;

// the text of a volume at 4 bytes a symbol, its lines and its examples
unsigned long long program_pool_bytes(int count, char **words)
{
    (void)count;
    (void)words;
    return 1ULL << 27u;
}

// The larger ratio first, and two equal ones in the order of the volume
static int gloss_ratio_order(const void *left, const void *right)
{
    const GlossRatio *const one = (const GlossRatio *)left;
    const GlossRatio *const other = (const GlossRatio *)right;
    if (one->ratio != other->ratio)
    {
        return (one->ratio > other->ratio) ? -1 : 1;
    }
    return (one->at < other->at) ? -1 : ((one->at > other->at) ? 1 : 0);
}

// the first `most` symbols of a span
static void gloss_span_put(VerbaLinea *line, const InterlinearVolume *volume, InterlinearSpan span, unsigned int most)
{
    for (unsigned int at = 0u; (at < span.count) && (at < most); at += 1u)
    {
        language_report_symbol(line, volume->symbols[span.first + at]);
    }
}

static int gloss_path(char *path, const char *folder, const char *volume, const char *suffix)
{
    VerbaLinea line = mmgr_line_over(path, TEXT_CORPUS_PATH);
    mmgr_line_put(&line, folder);
    mmgr_line_ch(&line, '/');
    mmgr_line_put(&line, volume);
    mmgr_line_put(&line, suffix);
    const int formed = mmgr_line_ok(&line);
    (void)mmgr_line_finish(&line);
    return formed;
}

// The table of the examples at `path`, and the ratio of each into `ratios`. 1, or 0 where the file did not write
static int gloss_table_written(const char *path, const InterlinearVolume *volume, const InterlinearExample *examples,
                               unsigned int count, GlossRatio *ratios)
{
    PlatformFile *const file = platform_file_open(path, "wb");
    if (file == EMBED_NULL)
    {
        return 0;
    }
    VerbaLinea *const table = platform_file_line(file);
    mmgr_line_put(table, "page\tmorphemes\tenglish_words\tratio\tgloss\ttranslation\n");
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        const InterlinearExample *const one = &examples[at];
        const unsigned int morphemes = interlinear_morphemes(&volume->symbols[one->gloss.first], one->gloss.count);
        // the English of an example is never empty, and so it has a word
        const unsigned int words = interlinear_words(&volume->symbols[one->english.first], one->english.count);
        ratios[at] = (GlossRatio){.ratio = (double)morphemes / (double)words, .at = at};
        mmgr_line_decimal(table, one->page, 1u);
        mmgr_line_ch(table, '\t');
        mmgr_line_decimal(table, morphemes, 1u);
        mmgr_line_ch(table, '\t');
        mmgr_line_decimal(table, words, 1u);
        mmgr_line_ch(table, '\t');
        mmgr_line_fixed(table, ratios[at].ratio, 3u, 0u, EMBED_FALSE);
        mmgr_line_ch(table, '\t');
        gloss_span_put(table, volume, one->gloss, one->gloss.count);
        mmgr_line_ch(table, '\t');
        gloss_span_put(table, volume, one->english, one->english.count);
        mmgr_line_ch(table, '\n');
    }
    return platform_file_close(file) == 0;
}

static void gloss_ratios_put(VerbaLinea *line, const InterlinearVolume *volume, const InterlinearExample *examples,
                             const GlossRatio *ratios, unsigned int count)
{
    double sum = 0.0;
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        sum += ratios[at].ratio;
    }
    const double median = (ratios[(count - 1u) / 2u].ratio + ratios[count / 2u].ratio) / 2.0;
    mmgr_line_put(line, "\n  morphemes composed against English words retained\n  median ");
    mmgr_line_fixed(line, median, 3u, 0u, EMBED_FALSE);
    mmgr_line_put(line, ", mean ");
    mmgr_line_fixed(line, sum / (double)count, 3u, 0u, EMBED_FALSE);
    mmgr_line_put(line, ", over ");
    mmgr_line_decimal(line, count, 1u);
    mmgr_line_put(line, " examples\n"
                        "  a ratio above one means the morphology carries more pieces than the\n"
                        "  translation retains words, which is where the scene is being discarded\n"
                        "\n  the examples that lose the max, by that ratio\n");
    for (unsigned int at = 0u; (at < count) && (at < GLOSS_SHOWN); at += 1u)
    {
        const InterlinearExample *const one = &examples[ratios[at].at];
        mmgr_line_put(line, "  ");
        language_report_number(line, ratios[at].ratio, 2u, 6u);
        mmgr_line_put(line, " page ");
        language_report_count(line, one->page, 4u);
        gloss_span_put(line, volume, one->english, GLOSS_SHOWN_ENGLISH);
        mmgr_line_put(line, "\n         ");
        gloss_span_put(line, volume, one->gloss, GLOSS_SHOWN_GLOSS);
        mmgr_line_ch(line, '\n');
    }
}

int program_main(int argc, char **argv)
{
    VerbaLinea *const line = platform_line_out();
    char path[TEXT_CORPUS_PATH];
    InterlinearVolume volume;
    if (argc < 3)
    {
        mmgr_line_put(line, "usage: gloss_harvest <folder> <volume name>\n");
        return 1;
    }
    if (!gloss_path(path, argv[1], argv[2], ".txt") || !interlinear_volume_read(path, GLOSS_PLACE, &volume))
    {
        mmgr_line_put(line, "  no ");
        mmgr_line_put(line, path);
        mmgr_line_put(line, ", run icsnl_probe.py first\n");
        return 1;
    }
    const unsigned int count = interlinear_examples(&volume, EMBED_NULL);
    mmgr_line_put(line, "  ");
    mmgr_line_decimal(line, volume.page_count, 1u);
    mmgr_line_put(line, " pages read, ");
    mmgr_line_decimal(line, count, 1u);
    mmgr_line_put(line, " glossed examples found\n");
    if (count == 0u)
    {
        return 0;
    }
    // Each cell lasts to the end of the program and grows with the volume: the persistent tier
    InterlinearExample *const examples = (InterlinearExample *)platform_cell_cleared(
        count, EMBED_SIZEOF(InterlinearExample), GLOSS_PLACE, PLATFORM_TIER_PERSISTENT);
    GlossRatio *const ratios = (GlossRatio *)platform_cell_cleared(2ULL * count, EMBED_SIZEOF(GlossRatio), GLOSS_PLACE,
                                                                   PLATFORM_TIER_PERSISTENT);
    if ((examples == EMBED_NULL) || (ratios == EMBED_NULL))
    {
        mmgr_line_put(line, "  the pool cannot hold the examples\n");
        return 1;
    }
    (void)interlinear_examples(&volume, examples);
    if (!gloss_path(path, argv[1], argv[2], "_glosses.tsv") ||
        !gloss_table_written(path, &volume, examples, count, ratios))
    {
        mmgr_line_put(line, "  the table did not write to ");
        mmgr_line_put(line, path);
        mmgr_line_ch(line, '\n');
        return 1;
    }
    mmgr_line_put(line, "  written to ");
    mmgr_line_put(line, path);
    mmgr_line_ch(line, '\n');
    (void)EMBED_CALL(memor.sort, MemoriaCfg, .dst = ratios, .bytes = EMBED_SIZEOF(GlossRatio),
                     .scratch = &ratios[count], .count = (embed_word)count, .order = gloss_ratio_order);
    gloss_ratios_put(line, &volume, examples, ratios, count);
    return 0;
}
