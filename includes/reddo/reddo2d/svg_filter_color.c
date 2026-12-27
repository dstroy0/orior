// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// svg_filter_color.c: the colors of the filters of SVG. A filter works on the colors of sRGB or on linear colors.
// A table of 256 bytes takes each byte of a channel from one to the other, after the channel loses its alpha
#include "svg_filter_internal.h"

// the byte of the linear color of each byte of a color of sRGB
static const unsigned char s_to_linear[256] = {
    0u,   0u,   0u,   0u,   0u,   0u,   0u,   1u,   1u,   1u,   1u,   1u,   1u,   1u,   1u,   1u,   1u,   1u,   2u,
    2u,   2u,   2u,   2u,   2u,   2u,   2u,   3u,   3u,   3u,   3u,   3u,   3u,   4u,   4u,   4u,   4u,   4u,   5u,
    5u,   5u,   5u,   6u,   6u,   6u,   6u,   7u,   7u,   7u,   8u,   8u,   8u,   8u,   9u,   9u,   9u,   10u,  10u,
    10u,  11u,  11u,  12u,  12u,  12u,  13u,  13u,  13u,  14u,  14u,  15u,  15u,  16u,  16u,  17u,  17u,  17u,  18u,
    18u,  19u,  19u,  20u,  20u,  21u,  22u,  22u,  23u,  23u,  24u,  24u,  25u,  25u,  26u,  27u,  27u,  28u,  29u,
    29u,  30u,  30u,  31u,  32u,  32u,  33u,  34u,  35u,  35u,  36u,  37u,  37u,  38u,  39u,  40u,  41u,  41u,  42u,
    43u,  44u,  45u,  45u,  46u,  47u,  48u,  49u,  50u,  51u,  51u,  52u,  53u,  54u,  55u,  56u,  57u,  58u,  59u,
    60u,  61u,  62u,  63u,  64u,  65u,  66u,  67u,  68u,  69u,  70u,  71u,  72u,  73u,  74u,  76u,  77u,  78u,  79u,
    80u,  81u,  82u,  84u,  85u,  86u,  87u,  88u,  90u,  91u,  92u,  93u,  95u,  96u,  97u,  99u,  100u, 101u, 103u,
    104u, 105u, 107u, 108u, 109u, 111u, 112u, 114u, 115u, 116u, 118u, 119u, 121u, 122u, 124u, 125u, 127u, 128u, 130u,
    131u, 133u, 134u, 136u, 138u, 139u, 141u, 142u, 144u, 146u, 147u, 149u, 151u, 152u, 154u, 156u, 157u, 159u, 161u,
    163u, 164u, 166u, 168u, 170u, 171u, 173u, 175u, 177u, 179u, 181u, 183u, 184u, 186u, 188u, 190u, 192u, 194u, 196u,
    198u, 200u, 202u, 204u, 206u, 208u, 210u, 212u, 214u, 216u, 218u, 220u, 222u, 224u, 226u, 229u, 231u, 233u, 235u,
    237u, 239u, 242u, 244u, 246u, 248u, 250u, 253u, 255u,
};

// the byte of the color of sRGB of each byte of a linear color
static const unsigned char s_to_srgb[256] = {
    0u,   13u,  22u,  28u,  34u,  38u,  42u,  46u,  50u,  53u,  56u,  59u,  61u,  64u,  66u,  69u,  71u,  73u,  75u,
    77u,  79u,  81u,  83u,  85u,  86u,  88u,  90u,  92u,  93u,  95u,  96u,  98u,  99u,  101u, 102u, 104u, 105u, 106u,
    108u, 109u, 110u, 112u, 113u, 114u, 115u, 117u, 118u, 119u, 120u, 121u, 122u, 124u, 125u, 126u, 127u, 128u, 129u,
    130u, 131u, 132u, 133u, 134u, 135u, 136u, 137u, 138u, 139u, 140u, 141u, 142u, 143u, 144u, 145u, 146u, 147u, 148u,
    148u, 149u, 150u, 151u, 152u, 153u, 154u, 155u, 155u, 156u, 157u, 158u, 159u, 159u, 160u, 161u, 162u, 163u, 163u,
    164u, 165u, 166u, 167u, 167u, 168u, 169u, 170u, 170u, 171u, 172u, 173u, 173u, 174u, 175u, 175u, 176u, 177u, 178u,
    178u, 179u, 180u, 180u, 181u, 182u, 182u, 183u, 184u, 185u, 185u, 186u, 187u, 187u, 188u, 189u, 189u, 190u, 190u,
    191u, 192u, 192u, 193u, 194u, 194u, 195u, 196u, 196u, 197u, 197u, 198u, 199u, 199u, 200u, 200u, 201u, 202u, 202u,
    203u, 203u, 204u, 205u, 205u, 206u, 206u, 207u, 208u, 208u, 209u, 209u, 210u, 210u, 211u, 212u, 212u, 213u, 213u,
    214u, 214u, 215u, 215u, 216u, 216u, 217u, 218u, 218u, 219u, 219u, 220u, 220u, 221u, 221u, 222u, 222u, 223u, 223u,
    224u, 224u, 225u, 226u, 226u, 227u, 227u, 228u, 228u, 229u, 229u, 230u, 230u, 231u, 231u, 232u, 232u, 233u, 233u,
    234u, 234u, 235u, 235u, 236u, 236u, 237u, 237u, 238u, 238u, 238u, 239u, 239u, 240u, 240u, 241u, 241u, 242u, 242u,
    243u, 243u, 244u, 244u, 245u, 245u, 246u, 246u, 246u, 247u, 247u, 248u, 248u, 249u, 249u, 250u, 250u, 251u, 251u,
    251u, 252u, 252u, 253u, 253u, 254u, 254u, 255u, 255u,
};

// The bits of the reciprocal of an alpha. A channel times 255 and half an alpha is below 2^16. The reciprocal rounded
// up is over by less than one alpha in 2^24. Thus the product and the shift give the exact quotient
#define COLOR_RECIPROCAL_BITS 24u

void svg_filter_colors_moved(const embed_u32 *from, embed_u32 *to, embed_word count, unsigned int linear)
{
    const unsigned char *const table = (linear == 1u) ? s_to_linear : s_to_srgb;
    for (embed_word at = 0u; at < count; at += 1u)
    {
        const embed_u32 pixel = from[at];
        const embed_u32 alpha = pixel >> 24u;
        // a clear pixel has no colors, and each quotient of it is 0
        const embed_u32 whole = (alpha != 0u) ? alpha : 1u;
        const embed_u64 reciprocal = ((1u << COLOR_RECIPROCAL_BITS) + whole - 1u) / whole;
        embed_u32 made = alpha << 24u;
        for (embed_u32 shift = 0u; shift < 24u; shift += 8u)
        {
            // the channel without its alpha is a byte, as no channel passes its alpha
            const embed_u32 lifted = (((pixel >> shift) & 0xffu) * 255u) + (alpha / 2u);
            const embed_u32 bare = (embed_u32)((lifted * reciprocal) >> COLOR_RECIPROCAL_BITS);
            made |= ((((embed_u32)table[(bare > 255u) ? 255u : bare] * alpha) + 127u) / 255u) << shift;
        }
        to[at] = made;
    }
}
