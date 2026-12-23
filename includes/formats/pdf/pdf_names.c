// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// pdf_names.c: the names of the Latin glyphs. The tables give the standard strings of the compact font format and the
// three encodings of Annex D of ISO 32000. The last table gives the character of each name, with the Greek letters and
// the signs of the mathematics that fonts name
#include "pdf_internal.h"

// the standard strings of the compact font format up to the last Latin glyph, in the order of their numbers
static const char *const s_standard[229] = {
    ".notdef", "space", "exclam", "quotedbl", "numbersign", "dollar", "percent", "ampersand", "quoteright",
    "parenleft", "parenright", "asterisk", "plus", "comma", "hyphen", "period", "slash", "zero", "one", "two",
    "three", "four", "five", "six", "seven", "eight", "nine", "colon", "semicolon", "less", "equal", "greater",
    "question", "at", "A", "B", "C", "D", "E", "F", "G", "H", "I", "J", "K", "L", "M", "N", "O", "P", "Q", "R", "S",
    "T", "U", "V", "W", "X", "Y", "Z", "bracketleft", "backslash", "bracketright", "asciicircum", "underscore",
    "quoteleft", "a", "b", "c", "d", "e", "f", "g", "h", "i", "j", "k", "l", "m", "n", "o", "p", "q", "r", "s", "t",
    "u", "v", "w", "x", "y", "z", "braceleft", "bar", "braceright", "asciitilde", "exclamdown", "cent", "sterling",
    "fraction", "yen", "florin", "section", "currency", "quotesingle", "quotedblleft", "guillemotleft",
    "guilsinglleft", "guilsinglright", "fi", "fl", "endash", "dagger", "daggerdbl", "periodcentered", "paragraph",
    "bullet", "quotesinglbase", "quotedblbase", "quotedblright", "guillemotright", "ellipsis", "perthousand",
    "questiondown", "grave", "acute", "circumflex", "tilde", "macron", "breve", "dotaccent", "dieresis", "ring",
    "cedilla", "hungarumlaut", "ogonek", "caron", "emdash", "AE", "ordfeminine", "Lslash", "Oslash", "OE",
    "ordmasculine", "ae", "dotlessi", "lslash", "oslash", "oe", "germandbls", "onesuperior", "logicalnot", "mu",
    "trademark", "Eth", "onehalf", "plusminus", "Thorn", "onequarter", "divide", "brokenbar", "degree", "thorn",
    "threequarters", "twosuperior", "registered", "minus", "eth", "multiply", "threesuperior", "copyright", "Aacute",
    "Acircumflex", "Adieresis", "Agrave", "Aring", "Atilde", "Ccedilla", "Eacute", "Ecircumflex", "Edieresis",
    "Egrave", "Iacute", "Icircumflex", "Idieresis", "Igrave", "Ntilde", "Oacute", "Ocircumflex", "Odieresis",
    "Ograve", "Otilde", "Scaron", "Uacute", "Ucircumflex", "Udieresis", "Ugrave", "Yacute", "Ydieresis", "Zcaron",
    "aacute", "acircumflex", "adieresis", "agrave", "aring", "atilde", "ccedilla", "eacute", "ecircumflex",
    "edieresis", "egrave", "iacute", "icircumflex", "idieresis", "igrave", "ntilde", "oacute", "ocircumflex",
    "odieresis", "ograve", "otilde", "scaron", "uacute", "ucircumflex", "udieresis", "ugrave", "yacute", "ydieresis",
    "zcaron"};

// the standard string of each code of the standard encoding, 0 where it has none
static const unsigned char s_standard_codes[256] = {
    0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
    0u, 0u, 0u, 0u, 1u, 2u, 3u, 4u, 5u, 6u, 7u, 8u, 9u, 10u, 11u, 12u, 13u, 14u, 15u, 16u, 17u, 18u, 19u, 20u, 21u,
    22u, 23u, 24u, 25u, 26u, 27u, 28u, 29u, 30u, 31u, 32u, 33u, 34u, 35u, 36u, 37u, 38u, 39u, 40u, 41u, 42u, 43u, 44u,
    45u, 46u, 47u, 48u, 49u, 50u, 51u, 52u, 53u, 54u, 55u, 56u, 57u, 58u, 59u, 60u, 61u, 62u, 63u, 64u, 65u, 66u, 67u,
    68u, 69u, 70u, 71u, 72u, 73u, 74u, 75u, 76u, 77u, 78u, 79u, 80u, 81u, 82u, 83u, 84u, 85u, 86u, 87u, 88u, 89u, 90u,
    91u, 92u, 93u, 94u, 95u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
    0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 96u, 97u, 98u, 99u, 100u, 101u, 102u, 103u, 104u, 105u, 106u,
    107u, 108u, 109u, 110u, 0u, 111u, 112u, 113u, 114u, 0u, 115u, 116u, 117u, 118u, 119u, 120u, 121u, 122u, 0u, 123u,
    0u, 124u, 125u, 126u, 127u, 128u, 129u, 130u, 131u, 0u, 132u, 133u, 0u, 134u, 135u, 136u, 137u, 0u, 0u, 0u, 0u,
    0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 138u, 0u, 139u, 0u, 0u, 0u, 0u, 140u, 141u, 142u, 143u, 0u, 0u,
    0u, 0u, 0u, 144u, 0u, 0u, 0u, 145u, 0u, 0u, 146u, 147u, 148u, 149u, 0u, 0u, 0u, 0u};

// the name of each code of the encoding of Windows, and of that of the Mac
static const char *const s_win[256] = {
    NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL,
    NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, "space", "exclam", "quotedbl",
    "numbersign", "dollar", "percent", "ampersand", "quotesingle", "parenleft", "parenright", "asterisk", "plus",
    "comma", "hyphen", "period", "slash", "zero", "one", "two", "three", "four", "five", "six", "seven", "eight",
    "nine", "colon", "semicolon", "less", "equal", "greater", "question", "at", "A", "B", "C", "D", "E", "F", "G",
    "H", "I", "J", "K", "L", "M", "N", "O", "P", "Q", "R", "S", "T", "U", "V", "W", "X", "Y", "Z", "bracketleft",
    "backslash", "bracketright", "asciicircum", "underscore", "grave", "a", "b", "c", "d", "e", "f", "g", "h", "i",
    "j", "k", "l", "m", "n", "o", "p", "q", "r", "s", "t", "u", "v", "w", "x", "y", "z", "braceleft", "bar",
    "braceright", "asciitilde", "bullet", "Euro", "bullet", "quotesinglbase", "florin", "quotedblbase", "ellipsis",
    "dagger", "daggerdbl", "circumflex", "perthousand", "Scaron", "guilsinglleft", "OE", "bullet", "Zcaron", "bullet",
    "bullet", "quoteleft", "quoteright", "quotedblleft", "quotedblright", "bullet", "endash", "emdash", "tilde",
    "trademark", "scaron", "guilsinglright", "oe", "bullet", "zcaron", "Ydieresis", "space", "exclamdown", "cent",
    "sterling", "currency", "yen", "brokenbar", "section", "dieresis", "copyright", "ordfeminine", "guillemotleft",
    "logicalnot", "hyphen", "registered", "macron", "degree", "plusminus", "twosuperior", "threesuperior", "acute",
    "mu", "paragraph", "periodcentered", "cedilla", "onesuperior", "ordmasculine", "guillemotright", "onequarter",
    "onehalf", "threequarters", "questiondown", "Agrave", "Aacute", "Acircumflex", "Atilde", "Adieresis", "Aring",
    "AE", "Ccedilla", "Egrave", "Eacute", "Ecircumflex", "Edieresis", "Igrave", "Iacute", "Icircumflex", "Idieresis",
    "Eth", "Ntilde", "Ograve", "Oacute", "Ocircumflex", "Otilde", "Odieresis", "multiply", "Oslash", "Ugrave",
    "Uacute", "Ucircumflex", "Udieresis", "Yacute", "Thorn", "germandbls", "agrave", "aacute", "acircumflex",
    "atilde", "adieresis", "aring", "ae", "ccedilla", "egrave", "eacute", "ecircumflex", "edieresis", "igrave",
    "iacute", "icircumflex", "idieresis", "eth", "ntilde", "ograve", "oacute", "ocircumflex", "otilde", "odieresis",
    "divide", "oslash", "ugrave", "uacute", "ucircumflex", "udieresis", "yacute", "thorn", "ydieresis"};
static const char *const s_mac[256] = {
    NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL,
    NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, "space", "exclam", "quotedbl",
    "numbersign", "dollar", "percent", "ampersand", "quotesingle", "parenleft", "parenright", "asterisk", "plus",
    "comma", "hyphen", "period", "slash", "zero", "one", "two", "three", "four", "five", "six", "seven", "eight",
    "nine", "colon", "semicolon", "less", "equal", "greater", "question", "at", "A", "B", "C", "D", "E", "F", "G",
    "H", "I", "J", "K", "L", "M", "N", "O", "P", "Q", "R", "S", "T", "U", "V", "W", "X", "Y", "Z", "bracketleft",
    "backslash", "bracketright", "asciicircum", "underscore", "grave", "a", "b", "c", "d", "e", "f", "g", "h", "i",
    "j", "k", "l", "m", "n", "o", "p", "q", "r", "s", "t", "u", "v", "w", "x", "y", "z", "braceleft", "bar",
    "braceright", "asciitilde", "bullet", "Adieresis", "Aring", "Ccedilla", "Eacute", "Ntilde", "Odieresis",
    "Udieresis", "aacute", "agrave", "acircumflex", "adieresis", "atilde", "aring", "ccedilla", "eacute", "egrave",
    "ecircumflex", "edieresis", "iacute", "igrave", "icircumflex", "idieresis", "ntilde", "oacute", "ograve",
    "ocircumflex", "odieresis", "otilde", "uacute", "ugrave", "ucircumflex", "udieresis", "dagger", "degree", "cent",
    "sterling", "section", "bullet", "paragraph", "germandbls", "registered", "copyright", "trademark", "acute",
    "dieresis", "notequal", "AE", "Oslash", "infinity", "plusminus", "lessequal", "greaterequal", "yen", "mu",
    "partialdiff", "summation", "product", "pi", "integral", "ordfeminine", "ordmasculine", "Omega", "ae", "oslash",
    "questiondown", "exclamdown", "logicalnot", "radical", "florin", "approxequal", "Delta", "guillemotleft",
    "guillemotright", "ellipsis", "space", "Agrave", "Atilde", "Otilde", "OE", "oe", "endash", "emdash",
    "quotedblleft", "quotedblright", "quoteleft", "quoteright", "divide", "lozenge", "ydieresis", "Ydieresis",
    "fraction", "Euro", "guilsinglleft", "guilsinglright", "fi", "fl", "daggerdbl", "periodcentered",
    "quotesinglbase", "quotedblbase", "perthousand", "Acircumflex", "Ecircumflex", "Aacute", "Edieresis", "Egrave",
    "Iacute", "Icircumflex", "Idieresis", "Igrave", "Oacute", "Ocircumflex", "apple", "Ograve", "Uacute",
    "Ucircumflex", "Ugrave", "dotlessi", "circumflex", "tilde", "macron", "breve", "dotaccent", "ring", "cedilla",
    "hungarumlaut", "ogonek", "caron"};

// the names in the order of their bytes for a search by halves, each with its character
typedef struct
{
    const char *name;
    unsigned int character;
} NameCharacter;
static const NameCharacter s_characters[321] = {
    {"A", 0x41u}, {"AE", 0xc6u}, {"Aacute", 0xc1u}, {"Acircumflex", 0xc2u}, {"Adieresis", 0xc4u}, {"Agrave", 0xc0u},
    {"Alpha", 0x391u}, {"Aring", 0xc5u}, {"Atilde", 0xc3u}, {"B", 0x42u}, {"Beta", 0x392u}, {"C", 0x43u},
    {"Ccedilla", 0xc7u}, {"Chi", 0x3a7u}, {"D", 0x44u}, {"Delta", 0x394u}, {"E", 0x45u}, {"Eacute", 0xc9u},
    {"Ecircumflex", 0xcau}, {"Edieresis", 0xcbu}, {"Egrave", 0xc8u}, {"Epsilon", 0x395u}, {"Eta", 0x397u},
    {"Eth", 0xd0u}, {"Euro", 0x20acu}, {"F", 0x46u}, {"G", 0x47u}, {"Gamma", 0x393u}, {"H", 0x48u}, {"I", 0x49u},
    {"Iacute", 0xcdu}, {"Icircumflex", 0xceu}, {"Idieresis", 0xcfu}, {"Igrave", 0xccu}, {"Iota", 0x399u},
    {"J", 0x4au}, {"K", 0x4bu}, {"Kappa", 0x39au}, {"L", 0x4cu}, {"Lambda", 0x39bu}, {"Lslash", 0x141u}, {"M", 0x4du},
    {"Mu", 0x39cu}, {"N", 0x4eu}, {"Ntilde", 0xd1u}, {"Nu", 0x39du}, {"O", 0x4fu}, {"OE", 0x152u}, {"Oacute", 0xd3u},
    {"Ocircumflex", 0xd4u}, {"Odieresis", 0xd6u}, {"Ograve", 0xd2u}, {"Omega", 0x3a9u}, {"Omicron", 0x39fu},
    {"Oslash", 0xd8u}, {"Otilde", 0xd5u}, {"P", 0x50u}, {"Phi", 0x3a6u}, {"Pi", 0x3a0u}, {"Psi", 0x3a8u},
    {"Q", 0x51u}, {"R", 0x52u}, {"Rho", 0x3a1u}, {"S", 0x53u}, {"Scaron", 0x160u}, {"Sigma", 0x3a3u}, {"T", 0x54u},
    {"Tau", 0x3a4u}, {"Theta", 0x398u}, {"Thorn", 0xdeu}, {"U", 0x55u}, {"Uacute", 0xdau}, {"Ucircumflex", 0xdbu},
    {"Udieresis", 0xdcu}, {"Ugrave", 0xd9u}, {"Upsilon", 0x3a5u}, {"V", 0x56u}, {"W", 0x57u}, {"X", 0x58u},
    {"Xi", 0x39eu}, {"Y", 0x59u}, {"Yacute", 0xddu}, {"Ydieresis", 0x178u}, {"Z", 0x5au}, {"Zcaron", 0x17du},
    {"Zdotaccent", 0x17bu}, {"Zeta", 0x396u}, {"a", 0x61u}, {"aacute", 0xe1u}, {"acircumflex", 0xe2u},
    {"acute", 0xb4u}, {"adieresis", 0xe4u}, {"ae", 0xe6u}, {"agrave", 0xe0u}, {"alpha", 0x3b1u}, {"ampersand", 0x26u},
    {"angle", 0x2220u}, {"apple", 0xf8ffu}, {"approxequal", 0x2248u}, {"aring", 0xe5u}, {"arrowdown", 0x2193u},
    {"arrowleft", 0x2190u}, {"arrowright", 0x2192u}, {"arrowup", 0x2191u}, {"asciicircum", 0x5eu},
    {"asciitilde", 0x7eu}, {"asterisk", 0x2au}, {"asteriskmath", 0x2217u}, {"at", 0x40u}, {"atilde", 0xe3u},
    {"b", 0x62u}, {"backslash", 0x5cu}, {"bar", 0x7cu}, {"beta", 0x3b2u}, {"braceleft", 0x7bu}, {"braceright", 0x7du},
    {"bracketleft", 0x5bu}, {"bracketright", 0x5du}, {"breve", 0x2d8u}, {"brokenbar", 0xa6u}, {"bullet", 0x2022u},
    {"c", 0x63u}, {"caron", 0x2c7u}, {"ccedilla", 0xe7u}, {"cedilla", 0xb8u}, {"cent", 0xa2u}, {"chi", 0x3c7u},
    {"circumflex", 0x2c6u}, {"colon", 0x3au}, {"comma", 0x2cu}, {"congruent", 0x2245u}, {"copyright", 0xa9u},
    {"currency", 0xa4u}, {"d", 0x64u}, {"dagger", 0x2020u}, {"daggerdbl", 0x2021u}, {"degree", 0xb0u},
    {"delta", 0x3b4u}, {"dieresis", 0xa8u}, {"divide", 0xf7u}, {"dollar", 0x24u}, {"dotaccent", 0x2d9u},
    {"dotlessi", 0x131u}, {"dotmath", 0x22c5u}, {"e", 0x65u}, {"eacute", 0xe9u}, {"ecircumflex", 0xeau},
    {"edieresis", 0xebu}, {"egrave", 0xe8u}, {"eight", 0x38u}, {"element", 0x2208u}, {"ellipsis", 0x2026u},
    {"emdash", 0x2014u}, {"emptyset", 0x2205u}, {"endash", 0x2013u}, {"epsilon", 0x3b5u}, {"equal", 0x3du},
    {"equivalence", 0x2261u}, {"eta", 0x3b7u}, {"eth", 0xf0u}, {"exclam", 0x21u}, {"exclamdown", 0xa1u},
    {"existential", 0x2203u}, {"f", 0x66u}, {"ff", 0xfb00u}, {"ffi", 0xfb03u}, {"ffl", 0xfb04u}, {"fi", 0xfb01u},
    {"five", 0x35u}, {"fl", 0xfb02u}, {"florin", 0x192u}, {"four", 0x34u}, {"fraction", 0x2044u}, {"g", 0x67u},
    {"gamma", 0x3b3u}, {"germandbls", 0xdfu}, {"gradient", 0x2207u}, {"grave", 0x60u}, {"greater", 0x3eu},
    {"greaterequal", 0x2265u}, {"guillemotleft", 0xabu}, {"guillemotright", 0xbbu}, {"guilsinglleft", 0x2039u},
    {"guilsinglright", 0x203au}, {"h", 0x68u}, {"hungarumlaut", 0x2ddu}, {"hyphen", 0x2du}, {"i", 0x69u},
    {"iacute", 0xedu}, {"icircumflex", 0xeeu}, {"idieresis", 0xefu}, {"igrave", 0xecu}, {"infinity", 0x221eu},
    {"integral", 0x222bu}, {"intersection", 0x2229u}, {"iota", 0x3b9u}, {"j", 0x6au}, {"k", 0x6bu}, {"kappa", 0x3bau},
    {"l", 0x6cu}, {"lambda", 0x3bbu}, {"less", 0x3cu}, {"lessequal", 0x2264u}, {"logicaland", 0x2227u},
    {"logicalnot", 0xacu}, {"logicalor", 0x2228u}, {"lozenge", 0x25cau}, {"lslash", 0x142u}, {"m", 0x6du},
    {"macron", 0xafu}, {"minus", 0x2212u}, {"mu", 0xb5u}, {"multiply", 0xd7u}, {"n", 0x6eu}, {"nbspace", 0xa0u},
    {"nine", 0x39u}, {"notequal", 0x2260u}, {"ntilde", 0xf1u}, {"nu", 0x3bdu}, {"numbersign", 0x23u}, {"o", 0x6fu},
    {"oacute", 0xf3u}, {"ocircumflex", 0xf4u}, {"odieresis", 0xf6u}, {"oe", 0x153u}, {"ogonek", 0x2dbu},
    {"ograve", 0xf2u}, {"omega", 0x3c9u}, {"omega1", 0x3d6u}, {"omicron", 0x3bfu}, {"one", 0x31u}, {"onehalf", 0xbdu},
    {"onequarter", 0xbcu}, {"onesuperior", 0xb9u}, {"ordfeminine", 0xaau}, {"ordmasculine", 0xbau}, {"oslash", 0xf8u},
    {"otilde", 0xf5u}, {"p", 0x70u}, {"paragraph", 0xb6u}, {"parenleft", 0x28u}, {"parenright", 0x29u},
    {"partialdiff", 0x2202u}, {"percent", 0x25u}, {"period", 0x2eu}, {"periodcentered", 0xb7u},
    {"perthousand", 0x2030u}, {"phi", 0x3c6u}, {"phi1", 0x3d5u}, {"pi", 0x3c0u}, {"plus", 0x2bu},
    {"plusminus", 0xb1u}, {"product", 0x220fu}, {"propersubset", 0x2282u}, {"proportional", 0x221du}, {"psi", 0x3c8u},
    {"q", 0x71u}, {"question", 0x3fu}, {"questiondown", 0xbfu}, {"quotedbl", 0x22u}, {"quotedblbase", 0x201eu},
    {"quotedblleft", 0x201cu}, {"quotedblright", 0x201du}, {"quoteleft", 0x2018u}, {"quoteright", 0x2019u},
    {"quotesinglbase", 0x201au}, {"quotesingle", 0x27u}, {"r", 0x72u}, {"radical", 0x221au}, {"registered", 0xaeu},
    {"rho", 0x3c1u}, {"ring", 0x2dau}, {"s", 0x73u}, {"scaron", 0x161u}, {"section", 0xa7u}, {"semicolon", 0x3bu},
    {"seven", 0x37u}, {"sfthyphen", 0xadu}, {"sigma", 0x3c3u}, {"sigma1", 0x3c2u}, {"similar", 0x223cu},
    {"six", 0x36u}, {"slash", 0x2fu}, {"space", 0x20u}, {"sterling", 0xa3u}, {"summation", 0x2211u}, {"t", 0x74u},
    {"tau", 0x3c4u}, {"therefore", 0x2234u}, {"theta", 0x3b8u}, {"theta1", 0x3d1u}, {"thorn", 0xfeu},
    {"three", 0x33u}, {"threequarters", 0xbeu}, {"threesuperior", 0xb3u}, {"tilde", 0x2dcu}, {"trademark", 0x2122u},
    {"two", 0x32u}, {"twosuperior", 0xb2u}, {"u", 0x75u}, {"uacute", 0xfau}, {"ucircumflex", 0xfbu},
    {"udieresis", 0xfcu}, {"ugrave", 0xf9u}, {"underscore", 0x5fu}, {"union", 0x222au}, {"universal", 0x2200u},
    {"upsilon", 0x3c5u}, {"v", 0x76u}, {"w", 0x77u}, {"x", 0x78u}, {"xi", 0x3beu}, {"y", 0x79u}, {"yacute", 0xfdu},
    {"ydieresis", 0xffu}, {"yen", 0xa5u}, {"z", 0x7au}, {"zcaron", 0x17eu}, {"zdotaccent", 0x17cu}, {"zero", 0x30u},
    {"zeta", 0x3b6u}};
#define NAME_CHARACTERS (sizeof(s_characters) / sizeof(s_characters[0]))

const char *pdf_standard_string(unsigned int string)
{
    return (string < (sizeof(s_standard) / sizeof(s_standard[0]))) ? s_standard[string] : NULL;
}

const char *pdf_code_name(unsigned int encoding, unsigned int code)
{
    if (code > 255u)
    {
        return NULL;
    }
    if (encoding == PDF_ENCODING_STANDARD)
    {
        const unsigned int string = s_standard_codes[code];
        return (string != 0u) ? s_standard[string] : NULL;
    }
    return (encoding == PDF_ENCODING_WIN) ? s_win[code] : s_mac[code];
}

// the character that the hex digits of `name` from `from` to before `length` give, 0 where one is no digit
static unsigned int name_hex(const char *name, unsigned int from, unsigned int length)
{
    unsigned int value = 0u;
    for (unsigned int at = from; at < length; at += 1u)
    {
        // a digit of a name is in capitals
        const unsigned int byte = (unsigned char)name[at];
        const int figure = (byte >= '0') && (byte <= '9');
        if (!figure && ((byte < 'A') || (byte > 'F')))
        {
            return 0u;
        }
        value = (value << 4u) | (figure ? (byte - '0') : ((byte - 'A') + 10u));
    }
    return value;
}

unsigned int pdf_name_character(const char *name, unsigned int length)
{
    // a name keeps its first part, before a point, as a.sc
    const char *const point =
        (length > 1u) ? memor.chr(&(MemoriaCfg){.src = name + 1, .val = '.', .bytes = length - 1u}) : NULL;
    // the point is inside the name
    const unsigned int whole = (point != NULL) ? (unsigned int)(point - name) : length;
    unsigned int low = 0u;
    unsigned int high = NAME_CHARACTERS;
    while (low < high)
    {
        const unsigned int middle = low + ((high - low) / 2u);
        const char *const known = s_characters[middle].name;
        const unsigned int known_length = (unsigned int)cellul.len(&(CatenaFinitaCfg){.src = known, .cap = 32u});
        const embed_iword order = memor.cmp(
            &(MemoriaCfg){.src = known, .other = name, .bytes = (known_length < whole) ? known_length : whole});
        if ((order == 0) && (known_length == whole))
        {
            return s_characters[middle].character;
        }
        if ((order < 0) || ((order == 0) && (known_length < whole)))
        {
            low = middle + 1u;
        }
        else
        {
            high = middle;
        }
    }
    // uni and four digits, or u and four to six
    if ((whole >= 7u) && (memor.cmp(&(MemoriaCfg){.src = name, .other = "uni", .bytes = 3u}) == 0))
    {
        return name_hex(name, 3u, 7u);
    }
    return ((whole >= 5u) && (whole <= 7u) && (name[0] == 'u')) ? name_hex(name, 1u, whole) : 0u;
}

// the character of each code of the font Symbol, 0 where it has none, from the encoding that the font gives itself
static const unsigned short s_symbol[256] = {0x0u, 0x0u, 0x0u, 0x0u, 0x0u, 0x0u, 0x0u, 0x0u, 0x0u, 0x0u, 0x0u, 0x0u, 0x0u, 0x0u, 0x0u, 0x0u, 0x0u, 0x0u, 0x0u, 0x0u, 0x0u, 0x0u, 0x0u, 0x0u, 0x0u, 0x0u, 0x0u, 0x0u, 0x0u, 0x0u, 0x0u, 0x0u, 0x20u, 0x21u, 0x2200u, 0x23u, 0x2203u, 0x25u, 0x26u, 0x220bu, 0x28u, 0x29u, 0x2217u, 0x2bu, 0x2cu, 0x2212u, 0x2eu, 0x2fu, 0x30u, 0x31u, 0x32u, 0x33u, 0x34u, 0x35u, 0x36u, 0x37u, 0x38u, 0x39u, 0x3au, 0x3bu, 0x3cu, 0x3du, 0x3eu, 0x3fu, 0x2245u, 0x391u, 0x392u, 0x3a7u, 0x394u, 0x395u, 0x3a6u, 0x393u, 0x397u, 0x399u, 0x3d1u, 0x39au, 0x39bu, 0x39cu, 0x39du, 0x39fu, 0x3a0u, 0x398u, 0x3a1u, 0x3a3u, 0x3a4u, 0x3a5u, 0x3c2u, 0x3a9u, 0x39eu, 0x3a8u, 0x396u, 0x5bu, 0x2234u, 0x5du, 0x22a5u, 0x5fu, 0x0u, 0x3b1u, 0x3b2u, 0x3c7u, 0x3b4u, 0x3b5u, 0x3c6u, 0x3b3u, 0x3b7u, 0x3b9u, 0x3d5u, 0x3bau, 0x3bbu, 0x3bcu, 0x3bdu, 0x3bfu, 0x3c0u, 0x3b8u, 0x3c1u, 0x3c3u, 0x3c4u, 0x3c5u, 0x3d6u, 0x3c9u, 0x3beu, 0x3c8u, 0x3b6u, 0x7bu, 0x7cu, 0x7du, 0x223cu, 0x0u, 0x0u, 0x0u, 0x0u, 0x0u, 0x0u, 0x0u, 0x0u, 0x0u, 0x0u, 0x0u, 0x0u, 0x0u, 0x0u, 0x0u, 0x0u, 0x0u, 0x0u, 0x0u, 0x0u, 0x0u, 0x0u, 0x0u, 0x0u, 0x0u, 0x0u, 0x0u, 0x0u, 0x0u, 0x0u, 0x0u, 0x0u, 0x0u, 0x20acu, 0x3d2u, 0x2032u, 0x2264u, 0x2044u, 0x221eu, 0x192u, 0x2663u, 0x2666u, 0x2665u, 0x2660u, 0x2194u, 0x2190u, 0x2191u, 0x2192u, 0x2193u, 0xb0u, 0xb1u, 0x2033u, 0x2265u, 0xd7u, 0x221du, 0x2202u, 0x2022u, 0xf7u, 0x2260u, 0x2261u, 0x2248u, 0x2026u, 0x23d0u, 0x23afu, 0x21b5u, 0x2135u, 0x2111u, 0x211cu, 0x2118u, 0x2297u, 0x2295u, 0x2205u, 0x2229u, 0x222au, 0x2283u, 0x2287u, 0x2284u, 0x2282u, 0x2286u, 0x2208u, 0x2209u, 0x2220u, 0x2207u, 0xaeu, 0xa9u, 0x2122u, 0x220fu, 0x221au, 0x22c5u, 0xacu, 0x2227u, 0x2228u, 0x21d4u, 0x21d0u, 0x21d1u, 0x21d2u, 0x21d3u, 0x25cau, 0x27e8u, 0xaeu, 0xa9u, 0x2122u, 0x2211u, 0x239bu, 0x239cu, 0x239du, 0x23a1u, 0x23a2u, 0x23a3u, 0x23a7u, 0x23a8u, 0x23a9u, 0x23aau, 0x0u, 0x27e9u, 0x222bu, 0x2320u, 0x23aeu, 0x2321u, 0x239eu, 0x239fu, 0x23a0u, 0x23a4u, 0x23a5u, 0x23a6u, 0x23abu, 0x23acu, 0x23adu, 0x0u};

// the codes of the font ZapfDingbats whose characters are outside the block of the others, each with its character
static const unsigned short s_dingbat[10][2] = {{0x25u, 0x260eu}, {0x2au, 0x261bu}, {0x2bu, 0x261eu}, {0x48u, 0x2605u},
                                                {0x6cu, 0x25cfu}, {0x6eu, 0x25a0u}, {0x73u, 0x25b2u}, {0x74u, 0x25bcu},
                                                {0x75u, 0x25c6u}, {0x77u, 0x25d7u}};

unsigned int pdf_symbol_character(unsigned int symbols, unsigned int code)
{
    if (symbols == PDF_SYMBOLS_GREEK)
    {
        return s_symbol[code & 0xffu];
    }
    for (unsigned int row = 0u; row < 10u; row += 1u)
    {
        if (s_dingbat[row][0] == code)
        {
            return s_dingbat[row][1];
        }
    }
    // the block of the dingbats starts at the code of the blank
    return ((code > 0x20u) && (code < 0x7fu)) ? 0x2700u + (code - 0x20u) : ((code == 0x20u) ? 0x20u : 0u);
}
