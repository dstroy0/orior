// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// language_family.c: the tables of the families, and the scores of a measurement by the distances of symbol_web.h
#include "language_family.h"
#include "../symbol_web/symbol_web.h"
#include "cellularum_laboro/cellularum_laboro.h"
#include "platform/platform.h"

#define LANGUAGE_FAMILY_INDO_ARYAN 3u

// the places of the Dravidian names
#define LANGUAGE_FAMILY_TAMIL 0u
#define LANGUAGE_FAMILY_MALAYALAM 1u
#define LANGUAGE_FAMILY_KANNADA 2u
#define LANGUAGE_FAMILY_TELUGU 3u

static const char *const s_dravidian[LANGUAGE_FAMILY_DRAVIDIAN] = {"tamil", "malayalam", "kannada", "telugu"};
static const char *const s_indo_aryan[LANGUAGE_FAMILY_INDO_ARYAN] = {"hindi", "bengali", "marathi"};

// the row of the language `name`, or `row_count` where no row has it
static unsigned int language_family_row(const LanguageFamilyCfg *args, const char *name)
{
    unsigned int row = 0u;
    while ((row < args->row_count) &&
           !EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = args->rows[row].name, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                       .other = name, .other_cap = PLATFORM_TEXT_TO_TERMINATOR))
    {
        row += 1u;
    }
    return row;
}

static double language_family_apart(const LanguageFamilyCfg *args, unsigned int one, unsigned int other)
{
    return symbol_web_distance(args->rows[one].values, args->rows[other].values, args->width);
}

unsigned int language_family_nearest(const LanguageFamilyCfg *args, unsigned int row)
{
    unsigned int nearest = args->row_count;
    double least = 0.0;
    for (unsigned int other = 0u; other < args->row_count; other += 1u)
    {
        if (other == row)
        {
            continue;
        }
        const double apart = language_family_apart(args, row, other);
        if ((nearest == args->row_count) || (apart < least))
        {
            nearest = other;
            least = apart;
        }
    }
    return nearest;
}

// the distance of the row `one` to the nearer of the rows of Tamil and Malayalam
static double language_family_to_pair(const LanguageFamilyCfg *args, const unsigned int *inside, unsigned int one)
{
    const double tamil = language_family_apart(args, one, inside[LANGUAGE_FAMILY_TAMIL]);
    const double malayalam = language_family_apart(args, one, inside[LANGUAGE_FAMILY_MALAYALAM]);
    return (malayalam < tamil) ? malayalam : tamil;
}

LanguageFamilyDravidian language_family_dravidian(const LanguageFamilyCfg *args)
{
    LanguageFamilyDravidian found = {0};
    const unsigned int none = args->row_count;
    unsigned int inside[LANGUAGE_FAMILY_DRAVIDIAN];
    unsigned int outside[LANGUAGE_FAMILY_INDO_ARYAN];
    unsigned int insiders = 0u;
    unsigned int outsiders = 0u;
    for (unsigned int at = 0u; at < LANGUAGE_FAMILY_DRAVIDIAN; at += 1u)
    {
        inside[at] = language_family_row(args, s_dravidian[at]);
        insiders += (inside[at] != none) ? 1u : 0u;
    }
    for (unsigned int at = 0u; at < LANGUAGE_FAMILY_INDO_ARYAN; at += 1u)
    {
        outside[at] = language_family_row(args, s_indo_aryan[at]);
        outsiders += (outside[at] != none) ? 1u : 0u;
    }
    if (insiders == LANGUAGE_FAMILY_DRAVIDIAN)
    {
        found.graded = 1;
        found.pair =
            language_family_apart(args, inside[LANGUAGE_FAMILY_TAMIL], inside[LANGUAGE_FAMILY_MALAYALAM]);
        found.kannada = language_family_to_pair(args, inside, inside[LANGUAGE_FAMILY_KANNADA]);
        found.telugu = language_family_to_pair(args, inside, inside[LANGUAGE_FAMILY_TELUGU]);
        found.order_holds = (found.pair < found.kannada) && (found.kannada < found.telugu);
    }
    if ((insiders == 0u) || (outsiders == 0u))
    {
        return found;
    }
    found.nearest_known = 1;
    for (unsigned int one = 0u; one < LANGUAGE_FAMILY_DRAVIDIAN; one += 1u)
    {
        if (inside[one] == none)
        {
            continue;
        }
        const unsigned int nearest = language_family_nearest(args, inside[one]);
        int stray = 1;
        for (unsigned int other = 0u; other < LANGUAGE_FAMILY_DRAVIDIAN; other += 1u)
        {
            stray = stray && (inside[other] != nearest);
            if ((other > one) && (inside[other] != none))
            {
                found.within += language_family_apart(args, inside[one], inside[other]);
                found.within_count += 1u;
            }
        }
        for (unsigned int other = 0u; other < LANGUAGE_FAMILY_INDO_ARYAN; other += 1u)
        {
            if (outside[other] != none)
            {
                found.across += language_family_apart(args, inside[one], outside[other]);
                found.across_count += 1u;
            }
        }
        if (stray)
        {
            found.strays[found.stray_count] = inside[one];
            found.stray_count += 1u;
        }
    }
    found.within /= (found.within_count != 0u) ? (double)found.within_count : 1.0;
    found.across /= (found.across_count != 0u) ? (double)found.across_count : 1.0;
    found.apart_holds = (found.within_count != 0u) && (found.within < found.across);
    return found;
}

// a language, and its family by its place in the names
typedef struct
{
    const char *language;
    unsigned int family;
} LanguageFamilyMember;

typedef enum
{
    FAMILY_GERMANIC,
    FAMILY_ROMANCE,
    FAMILY_SLAVIC,
    FAMILY_URALIC,
    FAMILY_CELTIC,
    FAMILY_HELLENIC,
    FAMILY_SEMITIC,
    FAMILY_IRANIAN,
    FAMILY_JAPONIC,
    FAMILY_SINITIC,
    FAMILY_AUSTRONESIAN,
    FAMILY_AUSTROASIATIC,
    FAMILY_INDIC,
    FAMILY_CONSTRUCTED,
    FAMILY_DRAVIDIAN,
    FAMILY_TIBETO_BURMAN,
    FAMILY_TAI,
    FAMILY_KOREANIC,
    FAMILY_ARMENIAN,
    FAMILY_ALBANIAN,
    FAMILY_KARTVELIAN,
    FAMILY_TURKIC,
    FAMILY_BALTIC,
    FAMILY_BANTU,
    FAMILY_CREOLE,
    FAMILY_COUNT
} LanguageFamilyName;

// in the order of LanguageFamilyName
static const char *const s_family_names[FAMILY_COUNT] = {
    "germanic",    "romance",       "slavic",        "uralic",      "celtic",    "hellenic", "semitic",
    "iranian",     "japonic",       "sinitic",       "austronesian", "austroasiatic", "indic",  "constructed",
    "dravidian",   "tibeto-burman", "tai",           "koreanic",    "armenian",  "albanian", "kartvelian",
    "turkic",      "baltic",        "bantu",         "creole"};

// every language that the books hold
static const LanguageFamilyMember s_books[] = {
    {"danish", FAMILY_GERMANIC},      {"norwegian", FAMILY_GERMANIC},     {"swedish", FAMILY_GERMANIC},
    {"icelandic", FAMILY_GERMANIC},   {"dutch", FAMILY_GERMANIC},         {"german", FAMILY_GERMANIC},
    {"afrikaans", FAMILY_GERMANIC},   {"french", FAMILY_ROMANCE},         {"italian", FAMILY_ROMANCE},
    {"spanish", FAMILY_ROMANCE},      {"portuguese", FAMILY_ROMANCE},     {"catalan", FAMILY_ROMANCE},
    {"romanian", FAMILY_ROMANCE},     {"polish", FAMILY_SLAVIC},          {"czech", FAMILY_SLAVIC},
    {"russian", FAMILY_SLAVIC},       {"serbian", FAMILY_SLAVIC},         {"slovenian", FAMILY_SLAVIC},
    {"finnish", FAMILY_URALIC},       {"hungarian", FAMILY_URALIC},       {"welsh", FAMILY_CELTIC},
    {"irish", FAMILY_CELTIC},         {"greek", FAMILY_HELLENIC},         {"hebrew", FAMILY_SEMITIC},
    {"persian", FAMILY_IRANIAN},      {"japanese", FAMILY_JAPONIC},       {"chinese", FAMILY_SINITIC},
    {"tagalog", FAMILY_AUSTRONESIAN}, {"vietnamese", FAMILY_AUSTROASIATIC}, {"urdu", FAMILY_INDIC},
    {"hindi", FAMILY_INDIC},          {"esperanto", FAMILY_CONSTRUCTED},
};

// the languages that the translated works add
static const LanguageFamilyMember s_translated[] = {
    {"tamil", FAMILY_DRAVIDIAN},      {"malayalam", FAMILY_DRAVIDIAN}, {"telugu", FAMILY_DRAVIDIAN},
    {"marathi", FAMILY_INDIC},        {"nepali", FAMILY_INDIC},        {"gujarati", FAMILY_INDIC},
    {"bengali", FAMILY_INDIC},        {"punjabi", FAMILY_INDIC},       {"burmese", FAMILY_TIBETO_BURMAN},
    {"thai", FAMILY_TAI},             {"korean", FAMILY_KOREANIC},     {"indonesian", FAMILY_AUSTRONESIAN},
    {"malay", FAMILY_AUSTRONESIAN},   {"cebuano", FAMILY_AUSTRONESIAN}, {"malagasy", FAMILY_AUSTRONESIAN},
    {"armenian", FAMILY_ARMENIAN},    {"albanian", FAMILY_ALBANIAN},   {"georgian", FAMILY_KARTVELIAN},
    {"amharic", FAMILY_SEMITIC},      {"arabic", FAMILY_SEMITIC},      {"turkish", FAMILY_TURKIC},
    {"kazakh", FAMILY_TURKIC},        {"latvian", FAMILY_BALTIC},      {"lithuanian", FAMILY_BALTIC},
    {"estonian", FAMILY_URALIC},      {"ukrainian", FAMILY_SLAVIC},    {"swahili", FAMILY_BANTU},
    {"haitian", FAMILY_CREOLE},
};

// the family of a language in one table of `count` members, or EMBED_NULL
static const char *language_family_member(const char *language, const LanguageFamilyMember *members, unsigned int count)
{
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        if (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = members[at].language, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                       .other = language, .other_cap = PLATFORM_TEXT_TO_TERMINATOR))
        {
            return s_family_names[members[at].family];
        }
    }
    return EMBED_NULL;
}

const char *language_family_of(const char *language, LanguageFamilyTable table)
{
    // Explicit casts to the width of a count, as each table holds fewer than 100 members
    const char *const family =
        language_family_member(language, s_books, (unsigned int)(EMBED_SIZEOF(s_books) / EMBED_SIZEOF(s_books[0])));
    if ((family != EMBED_NULL) || (table == LANGUAGE_FAMILY_BOOKS))
    {
        return family;
    }
    return language_family_member(language, s_translated,
                                  (unsigned int)(EMBED_SIZEOF(s_translated) / EMBED_SIZEOF(s_translated[0])));
}

unsigned int language_family_members(const LanguageFamilyCfg *args, LanguageFamilyTable table, const char *family)
{
    unsigned int members = 0u;
    for (unsigned int row = 0u; row < args->row_count; row += 1u)
    {
        members += (language_family_of(args->rows[row].name, table) == family) ? 1u : 0u;
    }
    return members;
}

LanguageFamilyScore language_family_score(const LanguageFamilyCfg *args, LanguageFamilyTable table,
                                          unsigned int *misses)
{
    LanguageFamilyScore score = {0u, 0u, 0u};
    for (unsigned int row = 0u; row < args->row_count; row += 1u)
    {
        const char *const family = language_family_of(args->rows[row].name, table);
        if ((family == EMBED_NULL) || (language_family_members(args, table, family) < 2u))
        {
            continue;
        }
        const unsigned int nearest = language_family_nearest(args, row);
        score.scored += 1u;
        if (language_family_of(args->rows[nearest].name, table) == family)
        {
            score.right += 1u;
        }
        else
        {
            misses[score.miss_count] = row;
            score.miss_count += 1u;
        }
    }
    return score;
}
