// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// language_family.c: the Dravidian order scored against the distances of symbol_web.h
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
