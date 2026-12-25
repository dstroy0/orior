// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// font_features.c: three features of a font that XeTeX shapes with. The kern feature of GPOS gives the kern between
// two glyphs. The liga feature of GSUB joins glyphs into a ligature. Its onum feature gives old style figures, and smcp
// small capitals. font.c finds the subtables of each as it reads the font
#include "font.h"

typedef struct
{
    const Font *font;
    unsigned long long at;
    unsigned int glyph;
    unsigned int right;
    int *kern_out;
} FontPairCtx;

// the bits set in each value of four bits, for the size of a value record
static const unsigned int s_bits[16] = {0u, 1u, 1u, 2u, 1u, 2u, 2u, 3u, 1u, 2u, 2u, 3u, 2u, 3u, 3u, 4u};

// the bytes of a value record of the format `glyph`: two for each bit of the format
EMBED_INLINE unsigned int font_value_bytes(const FontPairCtx *args)
{
    return 2u * (s_bits[args->glyph & 15u] + s_bits[(args->glyph >> 4u) & 15u]);
}

// The index of the glyph `glyph` in the coverage table at `at`, found by halves. It is 0xffffffff where the table
// does not hold the glyph
EMBED_INLINE unsigned int font_coverage(const FontPairCtx *args)
{
    const Font *font = args->font;
    const unsigned long long at = args->at;
    const unsigned int format = EMBED_CALL(font_at.u16, FontAtCfg, .font = font, .at = at);
    const unsigned int count = EMBED_CALL(font_at.u16, FontAtCfg, .font = font, .at = at + 2u);
    // a list of glyphs takes two bytes for each, and a list of ranges six: its first, its last and its first's index
    const unsigned long long row = (format == 1u) ? 2ULL : 6ULL;
    const unsigned int last = (format == 1u) ? 0u : 2u;
    unsigned int low = 0u;
    unsigned int high = count;
    while (low < high)
    {
        const unsigned int middle = low + ((high - low) / 2u);
        const unsigned int end =
            EMBED_CALL(font_at.u16, FontAtCfg, .font = font, .at = at + 4u + (middle * row) + last);
        if (end < args->glyph)
        {
            low = middle + 1u;
        }
        else
        {
            high = middle;
        }
    }
    if ((low >= count) || ((format != 1u) && (format != 2u)))
    {
        return 0xffffffffu;
    }
    const unsigned long long place = at + 4u + (low * row);
    const unsigned int first = EMBED_CALL(font_at.u16, FontAtCfg, .font = font, .at = place);
    if (format == 1u)
    {
        return (first == args->glyph) ? low : 0xffffffffu;
    }
    if (first > args->glyph)
    {
        return 0xffffffffu;
    }
    return EMBED_CALL(font_at.u16, FontAtCfg, .font = font, .at = place + 4u) + (args->glyph - first);
}

// The class of the glyph `glyph` in the class table at `at`. Format 1 gives it by its index from the table's first
// glyph. Format 2 gives it by the range that holds it, found by halves. The class is 0 where the table gives none
EMBED_INLINE unsigned int font_class(const FontPairCtx *args)
{
    const Font *font = args->font;
    const unsigned long long at = args->at;
    const unsigned int format = EMBED_CALL(font_at.u16, FontAtCfg, .font = font, .at = at);
    if (format == 1u)
    {
        const unsigned int first = EMBED_CALL(font_at.u16, FontAtCfg, .font = font, .at = at + 2u);
        const unsigned int count = EMBED_CALL(font_at.u16, FontAtCfg, .font = font, .at = at + 4u);
        return ((args->glyph >= first) && (args->glyph - first < count))
                   ? EMBED_CALL(font_at.u16, FontAtCfg, .font = font, .at = at + 6u + ((args->glyph - first) * 2ULL))
                   : 0u;
    }
    if (format != 2u)
    {
        return 0u;
    }
    const unsigned int count = EMBED_CALL(font_at.u16, FontAtCfg, .font = font, .at = at + 2u);
    unsigned int low = 0u;
    unsigned int high = count;
    while (low < high)
    {
        const unsigned int middle = low + ((high - low) / 2u);
        if (EMBED_CALL(font_at.u16, FontAtCfg, .font = font, .at = at + 4u + (middle * 6ULL) + 2u) < args->glyph)
        {
            low = middle + 1u;
        }
        else
        {
            high = middle;
        }
    }
    if ((low >= count) ||
        (EMBED_CALL(font_at.u16, FontAtCfg, .font = font, .at = at + 4u + (low * 6ULL)) > args->glyph))
    {
        return 0u;
    }
    return EMBED_CALL(font_at.u16, FontAtCfg, .font = font, .at = at + 4u + (low * 6ULL) + 4u);
}

// The kern of the subtable at `at` from the glyph `glyph` to the glyph `right`, into `kern_out`. It is the x advance
// of the first value record. Format 1 holds the pair in a pair set, and format 2 by the classes of the two glyphs.
// The result is 1 where the subtable holds the pair, else 0
EMBED_INLINE int font_pair_held(const FontPairCtx *args)
{
    const Font *font = args->font;
    const unsigned long long at = args->at;
    const unsigned int format = EMBED_CALL(font_at.u16, FontAtCfg, .font = font, .at = at);
    const unsigned long long coverage = at + EMBED_CALL(font_at.u16, FontAtCfg, .font = font, .at = at + 2u);
    const unsigned int first_format = EMBED_CALL(font_at.u16, FontAtCfg, .font = font, .at = at + 4u);
    const unsigned int second_format = EMBED_CALL(font_at.u16, FontAtCfg, .font = font, .at = at + 6u);
    const unsigned int covered =
        EMBED_CALL(font_coverage, FontPairCtx, .font = font, .at = coverage, .glyph = args->glyph);
    if (covered == 0xffffffffu)
    {
        return 0;
    }
    const unsigned int first_bytes = EMBED_CALL(font_value_bytes, FontPairCtx, .glyph = first_format);
    const unsigned int record_bytes = first_bytes + EMBED_CALL(font_value_bytes, FontPairCtx, .glyph = second_format);
    // the x advance follows the x and the y placement where the format holds them
    const unsigned int advance_at = EMBED_CALL(font_value_bytes, FontPairCtx, .glyph = first_format & 3u);
    const int has_advance = (first_format & 4u) != 0u;
    unsigned long long value = 0ULL;
    if (format == 1u)
    {
        const unsigned long long set =
            at + EMBED_CALL(font_at.u16, FontAtCfg, .font = font, .at = at + 10u + (covered * 2ULL));
        const unsigned int count = EMBED_CALL(font_at.u16, FontAtCfg, .font = font, .at = set);
        const unsigned long long row = 2ULL + record_bytes;
        unsigned int low = 0u;
        unsigned int high = count;
        while (low < high)
        {
            const unsigned int middle = low + ((high - low) / 2u);
            if (EMBED_CALL(font_at.u16, FontAtCfg, .font = font, .at = set + 2u + (middle * row)) < args->right)
            {
                low = middle + 1u;
            }
            else
            {
                high = middle;
            }
        }
        if ((low >= count) ||
            (EMBED_CALL(font_at.u16, FontAtCfg, .font = font, .at = set + 2u + (low * row)) != args->right))
        {
            return 0;
        }
        value = set + 2u + (low * row) + 2u;
    }
    else if (format == 2u)
    {
        const unsigned long long first_classes = at + EMBED_CALL(font_at.u16, FontAtCfg, .font = font, .at = at + 8u);
        const unsigned long long second_classes = at + EMBED_CALL(font_at.u16, FontAtCfg, .font = font, .at = at + 10u);
        const unsigned int first_count = EMBED_CALL(font_at.u16, FontAtCfg, .font = font, .at = at + 12u);
        const unsigned int second_count = EMBED_CALL(font_at.u16, FontAtCfg, .font = font, .at = at + 14u);
        const unsigned int first_class =
            EMBED_CALL(font_class, FontPairCtx, .font = font, .at = first_classes, .glyph = args->glyph);
        const unsigned int second_class =
            EMBED_CALL(font_class, FontPairCtx, .font = font, .at = second_classes, .glyph = args->right);
        if ((first_class >= first_count) || (second_class >= second_count))
        {
            return 0;
        }
        value = at + 16u + ((((unsigned long long)first_class * second_count) + second_class) * record_bytes);
    }
    else
    {
        return 0;
    }
    *args->kern_out = has_advance ? EMBED_CALL(font_at.i16, FontAtCfg, .font = font, .at = value + advance_at) : 0;
    return 1;
}

int font_kern(const FontPairCfg *args)
{
    const Font *font = args->font;
    int kern = 0;
    // in each lookup, the first subtable that holds the pair gives its kern, and the later ones of that lookup do not
    unsigned int done = 0xffffffffu;
    for (unsigned int index = 0u; index < font->kern.count; index += 1u)
    {
        if (font->kern.lookup[index] == done)
        {
            continue;
        }
        int found = 0;
        if (EMBED_CALL(font_pair_held, FontPairCtx, .font = font, .at = font->kern.place[index], .glyph = args->left,
                       .right = args->right, .kern_out = &found))
        {
            kern += found;
            done = font->kern.lookup[index];
        }
    }
    return kern;
}

unsigned int font_ligature(const FontLigatureCfg *args)
{
    const Font *font = args->font;
    if (args->count < 2u)
    {
        return 0u;
    }
    for (unsigned int index = 0u; index < font->ligature.count; index += 1u)
    {
        const unsigned long long at = font->ligature.place[index];
        if (EMBED_CALL(font_at.u16, FontAtCfg, .font = font, .at = at) != 1u)
        {
            continue;
        }
        const unsigned long long coverage = at + EMBED_CALL(font_at.u16, FontAtCfg, .font = font, .at = at + 2u);
        const unsigned int covered =
            EMBED_CALL(font_coverage, FontPairCtx, .font = font, .at = coverage, .glyph = args->glyphs[0]);
        if (covered == 0xffffffffu)
        {
            continue;
        }
        const unsigned long long set =
            at + EMBED_CALL(font_at.u16, FontAtCfg, .font = font, .at = at + 6u + (covered * 2ULL));
        const unsigned int ligatures = EMBED_CALL(font_at.u16, FontAtCfg, .font = font, .at = set);
        // each ligature of the set: its glyph, its count of glyphs, then each glyph after the first
        for (unsigned int one = 0u; one < ligatures; one += 1u)
        {
            const unsigned long long ligature =
                set + EMBED_CALL(font_at.u16, FontAtCfg, .font = font, .at = set + 2u + (one * 2ULL));
            if (EMBED_CALL(font_at.u16, FontAtCfg, .font = font, .at = ligature + 2u) != args->count)
            {
                continue;
            }
            unsigned int part = 1u;
            while ((part < args->count) && (EMBED_CALL(font_at.u16, FontAtCfg, .font = font,
                                                       .at = ligature + 2u + (part * 2ULL)) == args->glyphs[part]))
            {
                part += 1u;
            }
            if (part == args->count)
            {
                return EMBED_CALL(font_at.u16, FontAtCfg, .font = font, .at = ligature);
            }
        }
    }
    return 0u;
}

// The glyph at the index `glyph` of the coverage table at `at`. Format 1 lists the glyphs, and format 2 holds ranges,
// each with the index of its first glyph. The result is 0 where no glyph has the index
EMBED_INLINE unsigned int font_covered_glyph(const FontPairCtx *args)
{
    const Font *font = args->font;
    const unsigned long long at = args->at;
    const unsigned int format = EMBED_CALL(font_at.u16, FontAtCfg, .font = font, .at = at);
    const unsigned int count = EMBED_CALL(font_at.u16, FontAtCfg, .font = font, .at = at + 2u);
    if (format == 1u)
    {
        return (args->glyph < count)
                   ? EMBED_CALL(font_at.u16, FontAtCfg, .font = font, .at = at + 4u + (args->glyph * 2ULL))
                   : 0u;
    }
    for (unsigned int range = 0u; (format == 2u) && (range < count); range += 1u)
    {
        const unsigned long long place = at + 4u + (range * 6ULL);
        const unsigned int first = EMBED_CALL(font_at.u16, FontAtCfg, .font = font, .at = place);
        const unsigned int last = EMBED_CALL(font_at.u16, FontAtCfg, .font = font, .at = place + 2u);
        const unsigned int index = EMBED_CALL(font_at.u16, FontAtCfg, .font = font, .at = place + 4u);
        if ((args->glyph >= index) && (args->glyph - index <= last - first))
        {
            return first + (args->glyph - index);
        }
    }
    return 0u;
}

unsigned int font_ligature_parts(const FontPartsCfg *args)
{
    const Font *font = args->font;
    for (unsigned int index = 0u; index < font->ligature.count; index += 1u)
    {
        const unsigned long long at = font->ligature.place[index];
        if (EMBED_CALL(font_at.u16, FontAtCfg, .font = font, .at = at) != 1u)
        {
            continue;
        }
        const unsigned long long coverage = at + EMBED_CALL(font_at.u16, FontAtCfg, .font = font, .at = at + 2u);
        const unsigned int sets = EMBED_CALL(font_at.u16, FontAtCfg, .font = font, .at = at + 4u);
        for (unsigned int covered = 0u; covered < sets; covered += 1u)
        {
            const unsigned long long set =
                at + EMBED_CALL(font_at.u16, FontAtCfg, .font = font, .at = at + 6u + (covered * 2ULL));
            const unsigned int ligatures = EMBED_CALL(font_at.u16, FontAtCfg, .font = font, .at = set);
            for (unsigned int one = 0u; one < ligatures; one += 1u)
            {
                const unsigned long long ligature =
                    set + EMBED_CALL(font_at.u16, FontAtCfg, .font = font, .at = set + 2u + (one * 2ULL));
                const unsigned int count = EMBED_CALL(font_at.u16, FontAtCfg, .font = font, .at = ligature + 2u);
                if ((EMBED_CALL(font_at.u16, FontAtCfg, .font = font, .at = ligature) != args->glyph) ||
                    (count > args->capacity) || (count < 2u))
                {
                    continue;
                }
                args->parts_out[0] =
                    EMBED_CALL(font_covered_glyph, FontPairCtx, .font = font, .at = coverage, .glyph = covered);
                for (unsigned int part = 1u; part < count; part += 1u)
                {
                    args->parts_out[part] =
                        EMBED_CALL(font_at.u16, FontAtCfg, .font = font, .at = ligature + 2u + (part * 2ULL));
                }
                return count;
            }
        }
    }
    return 0u;
}

// The glyph that the single substitutions of `feature` give for the glyph of `args`. Each lookup changes the glyph
// that its first subtable covers, and a glyph that none covers stays
static unsigned int font_single(const FontGlyphCfg *args, const FontFeature *feature)
{
    const Font *font = args->font;
    unsigned int glyph = args->glyph;
    unsigned int done = 0xffffffffu;
    for (unsigned int index = 0u; index < feature->count; index += 1u)
    {
        if (feature->lookup[index] == done)
        {
            continue;
        }
        const unsigned long long at = feature->place[index];
        const unsigned int format = EMBED_CALL(font_at.u16, FontAtCfg, .font = font, .at = at);
        const unsigned long long coverage = at + EMBED_CALL(font_at.u16, FontAtCfg, .font = font, .at = at + 2u);
        const unsigned int covered =
            EMBED_CALL(font_coverage, FontPairCtx, .font = font, .at = coverage, .glyph = glyph);
        if (covered == 0xffffffffu)
        {
            continue;
        }
        // format 1 adds a delta to the glyph, and format 2 names the glyph for each index of its coverage
        if (format == 1u)
        {
            glyph = (glyph + EMBED_CALL(font_at.u16, FontAtCfg, .font = font, .at = at + 4u)) & 0xffffu;
        }
        else if (format == 2u)
        {
            glyph = EMBED_CALL(font_at.u16, FontAtCfg, .font = font, .at = at + 6u + (covered * 2ULL));
        }
        done = feature->lookup[index];
    }
    return glyph;
}

unsigned int font_oldstyle(const FontGlyphCfg *args)
{
    return font_single(args, &args->font->oldstyle);
}

unsigned int font_smallcap(const FontGlyphCfg *args)
{
    return font_single(args, &args->font->smallcaps);
}
