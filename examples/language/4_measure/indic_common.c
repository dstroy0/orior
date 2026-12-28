// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// Catalog: LNG-4-021
//
// The script out of the text, to see whether the family comes back. For Section 4.13 of theory/workbooks/orior.
//
//   Usage:  examples/language/build_language.sh indic_common [corpora]
//
// By characters, the Dravidian family does not come out. Tamil and Malayalam split near the ninth century. They are
// 0.1005 apart, the widest distance of all. The four Dravidian languages are further from each other than from
// Indo-Aryan, and the nearest of Telugu is Bengali. That is the opposite of a family.
//
// Each of those languages has a script of its own. Two close languages arrive with entirely different characters.
// Tamil has a small set, with no difference of voice and no mark of breath. Malayalam has a large set with both. The
// measurement cannot see past that, as the characters are all that it has.
//
// The scripts align, and not by hand. One sound has one offset in every Indic block of Unicode (indic_text.h). That
// conversion takes no judgement and loses nothing.
//
// If the family appears once the scripts align, the measurement followed scripts. The European families that it found
// are then in doubt for the same reason: a relation and a shared alphabet travel together there.
#include "compute/instrument/indic_text/indic_text.h"
#include "compute/instrument/text_corpus/text_corpus.h"

#include "../language_report.h"

#define COMMON_PLACE platform_place_g_program_owner
#define COMMON_LENGTH 480000u
#define COMMON_RANKS 64u
#define COMMON_WIDTH (COMMON_RANKS * COMMON_RANKS)
#define COMMON_LEAST 5u

// the texts at 4 bytes a symbol and twice the length, a copy of one, its ranks, and two squares for each
unsigned long long program_pool_bytes(int count, char **words)
{
    (void)count;
    (void)words;
    return 1ULL << 28u;
}

int program_main(int argc, char **argv)
{
    const char *const folder = (argc > 1) ? argv[1] : "build/corpora";
    VerbaLinea *const line = platform_line_out();
    TextCorpus corpus;
    if (!text_corpus_read(&(TextCorpusCfg){.folder = folder,
                                           .prefix = "drav_",
                                           .cap = COMMON_LENGTH * 2u,
                                           .least = COMMON_LENGTH,
                                           .place = COMMON_PLACE,
                                           .corpus = &corpus}))
    {
        mmgr_line_put(line, "  the corpora did not read\n");
        return 1;
    }
    if (corpus.text_count < COMMON_LEAST)
    {
        mmgr_line_put(line, "  too few languages loaded\n");
        return 0;
    }
    // The cells last to the end of the program and grow with the corpus: the persistent tier
    const unsigned long long texts = corpus.text_count;
    double *const values = (double *)platform_cell_cleared(texts * 2ULL * COMMON_WIDTH, EMBED_SIZEOF(double),
                                                           COMMON_PLACE, PLATFORM_TIER_PERSISTENT);
    LanguageFamilyRow *const rows = (LanguageFamilyRow *)platform_cell_cleared(
        texts * 2ULL, EMBED_SIZEOF(LanguageFamilyRow), COMMON_PLACE, PLATFORM_TIER_PERSISTENT);
    unsigned int *const aligned = (unsigned int *)platform_cell_cleared(COMMON_LENGTH, EMBED_SIZEOF(unsigned int),
                                                                        COMMON_PLACE, PLATFORM_TIER_PERSISTENT);
    int ok = (values != EMBED_NULL) && (rows != EMBED_NULL) && (aligned != EMBED_NULL);
    for (unsigned int at = 0u; ok && (at < corpus.text_count); at += 1u)
    {
        const TextCorpusText *const text = &corpus.texts[at];
        double *const web = &values[2ULL * at * COMMON_WIDTH];
        rows[at] = (LanguageFamilyRow){.name = corpus.languages[text->language].name, .values = web};
        rows[texts + at] = (LanguageFamilyRow){.name = rows[at].name, .values = &web[COMMON_WIDTH]};
        // every distinction of every script stays, and only the script goes
        indic_text_aligned(text->symbols, COMMON_LENGTH, 0, aligned);
        ok = (language_report_web(text->symbols, COMMON_LENGTH, COMMON_RANKS, COMMON_PLACE, web) ==
              LANGUAGE_WEB_MADE) &&
             (language_report_web(aligned, COMMON_LENGTH, COMMON_RANKS, COMMON_PLACE, &web[COMMON_WIDTH]) ==
              LANGUAGE_WEB_MADE);
    }
    if (!ok)
    {
        mmgr_line_put(line, "  the pool cannot hold the measurement\n");
        return 1;
    }
    const LanguageFamilyCfg plain = {.rows = rows, .row_count = corpus.text_count, .width = COMMON_WIDTH};
    const LanguageFamilyCfg common = {.rows = &rows[texts], .row_count = corpus.text_count, .width = COMMON_WIDTH};
    mmgr_line_put(line, "  with the scripts aligned by where each character sits in its own block\n\n");
    language_report_distances(line, &common);
    language_report_dravidian(line, &plain, "as written");
    language_report_dravidian(line, &common, "scripts aligned");
    return 0;
}
