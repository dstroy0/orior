// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// german_texts.c: the texts of one century from its archive, in a drawn order or in the order of their names
#include "german_texts.h"
#include "../0_experimental/exact_zeta/zeta_shuffle.h"
#include "cellularum_laboro/cellularum_laboro.h"
#include "compute/instrument/text_archive/text_archive.h"
#include "memoria_operor/memoria_operor.h"

#include "language_report.h"

#define GERMAN_SEED 0x51F7u
// the characters of "_" and a year
#define GERMAN_YEAR 5u

static const char *const s_centuries[GERMAN_CENTURIES] = {"1600-1699", "1700-1799", "1800-1899"};

const char *german_century(unsigned int century)
{
    return s_centuries[century];
}

// the year at the end of a name, from 1500 to 1999, or 0 where it has none
static unsigned int german_year(const char *name)
{
    const embed_word length = EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = name, .cap = TEXT_CORPUS_NAME);
    if (length < GERMAN_YEAR)
    {
        return 0u;
    }
    const char *const end = &name[length - GERMAN_YEAR];
    const embed_word digits = EMBED_CALL(cellul.span, CatenaFinitaCfg, .src = &end[1], .cap = GERMAN_YEAR,
                                         .other = "0123456789", .other_cap = 11u);
    if ((end[0] != '_') || (digits != (GERMAN_YEAR - 1u)) || (end[1] != '1') || (end[2] < '5'))
    {
        return 0u;
    }
    unsigned int year = 0u;
    for (unsigned int at = 1u; at < GERMAN_YEAR; at += 1u)
    {
        year = (year * 10u) + (unsigned int)(end[at] - '0');
    }
    return year;
}

// The order of two members by their names. The archive has one folder, and the names of its members with it and with no
// folder have one order
static int german_name_order(const void *left, const void *right)
{
    const LanguageFamilyRow one = {.name = ((const TextArchiveMember *)left)->name};
    const LanguageFamilyRow other = {.name = ((const TextArchiveMember *)right)->name};
    return language_report_row_order(&one, &other);
}

// the members in the order that Python draws, from the last place down, or sorted by their names
static int german_ordered(TextArchive *archive, int drawn)
{
    if (drawn)
    {
        ZetaTwister twister;
        twister_seed(&twister, GERMAN_SEED);
        for (unsigned int at = archive->member_count; at > 1u; at -= 1u)
        {
            const unsigned int other = twister_below(&twister, at);
            const TextArchiveMember held = archive->members[at - 1u];
            archive->members[at - 1u] = archive->members[other];
            archive->members[other] = held;
        }
        return 1;
    }
    void *const spare =
        platform_cell_taken(((unsigned long long)archive->member_count + 1ULL) * EMBED_SIZEOF(TextArchiveMember),
                            archive->place, PLATFORM_TIER_TEMPORARY);
    if (spare != EMBED_NULL)
    {
        (void)EMBED_CALL(memor.sort, MemoriaCfg, .dst = archive->members, .bytes = EMBED_SIZEOF(TextArchiveMember),
                         .scratch = spare, .count = (embed_word)archive->member_count, .order = german_name_order);
    }
    platform_cell_released(spare, archive->place);
    return spare != EMBED_NULL;
}

int german_texts_read(const GermanTextsCfg *args)
{
    char path[TEXT_CORPUS_PATH];
    unsigned long long size = 0ULL;
    TextArchive archive;
    VerbaLinea line = mmgr_line_over(path, TEXT_CORPUS_PATH);
    mmgr_line_put(&line, args->folder);
    mmgr_line_put(&line, "/dta_");
    mmgr_line_put(&line, s_centuries[args->century]);
    mmgr_line_put(&line, ".zip");
    const int formed = mmgr_line_ok(&line);
    (void)mmgr_line_finish(&line);
    if (!formed || !platform_file_size(path, &size))
    {
        return formed ? 0 : -1;
    }
    if (!text_archive_opened(path, args->place, &archive))
    {
        return -1;
    }
    unsigned int *const room = (unsigned int *)platform_cell_taken(GERMAN_LENGTH * EMBED_SIZEOF(unsigned int),
                                                                   args->place, PLATFORM_TIER_TEMPORARY);
    int ok = (room != EMBED_NULL) && german_ordered(&archive, args->drawn);
    int kept = 0;
    for (unsigned int at = 0u; ok && (at < archive.member_count) && ((unsigned int)kept < args->most); at += 1u)
    {
        const char *const name = archive.members[at].name;
        const unsigned int year = german_year(name);
        if (year == 0u)
        {
            continue;
        }
        unsigned int *const symbols =
            (args->symbols != EMBED_NULL) ? &args->symbols[(unsigned long long)kept * GERMAN_LENGTH] : room;
        const unsigned int count = text_archive_read(&archive, at, symbols, GERMAN_LENGTH);
        ok = count != TEXT_ARCHIVE_UNREAD;
        if (!ok || (count < GERMAN_LENGTH))
        {
            continue;
        }
        double *const web =
            (args->webs != EMBED_NULL) ? &args->webs[(unsigned long long)kept * GERMAN_WIDTH] : EMBED_NULL;
        ok = (web == EMBED_NULL) ||
             (language_report_web(symbols, count, GERMAN_RANKS, args->place, web) == LANGUAGE_WEB_MADE);
        GermanText *const text = &args->texts[kept];
        *text = (GermanText){.year = year, .century = args->century, .web = web};
        // the year follows a "_", and so every name has one
        const char *const cut =
            EMBED_CALL(cellul.chr, CatenaFinitaCfg, .src = name, .cap = TEXT_CORPUS_NAME, .byte = '_');
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = text->author.name, .src = name, .bytes = (embed_word)(cut - name));
        kept += 1;
    }
    platform_cell_released(room, args->place);
    text_archive_closed(&archive);
    return ok ? kept : -1;
}
