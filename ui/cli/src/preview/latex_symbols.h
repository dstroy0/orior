// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// latex_symbols.h: the math symbols of the LaTeX2e reference manual, each with its character and its class. Also the
// math alphabets of Unicode, each with the first character of its Latin, Greek and digit runs
#ifndef CLI_LATEX_SYMBOLS_H
#define CLI_LATEX_SYMBOLS_H

// the classes of a math atom, as TeX sets the space between two atoms: ordinary, large operator, binary, relation,
// opening, closing and punctuation
#define CLI_LATEX_ORD 0u
#define CLI_LATEX_OP 1u
#define CLI_LATEX_BIN 2u
#define CLI_LATEX_REL 3u
#define CLI_LATEX_OPEN 4u
#define CLI_LATEX_CLOSE 5u
#define CLI_LATEX_PUNCT 6u

// the bytes of a symbol's name with its end, and the count of symbols
#define CLI_LATEX_SYMBOL_NAME 19u
#define CLI_LATEX_SYMBOLS 225u

// One symbol: its command's name without the backslash, its character, and its class
typedef struct
{
    char name[CLI_LATEX_SYMBOL_NAME];
    unsigned int code;
    unsigned int kind;
} CliLatexSymbol;

// the symbols in the order of their names, for a search by halves
static const CliLatexSymbol cli_latex_symbols[CLI_LATEX_SYMBOLS] = {
    {"Box", 0x25A1u, CLI_LATEX_ORD},
    {"Delta", 0x0394u, CLI_LATEX_ORD},
    {"Diamond", 0x25C7u, CLI_LATEX_ORD},
    {"Downarrow", 0x21D3u, CLI_LATEX_REL},
    {"Gamma", 0x0393u, CLI_LATEX_ORD},
    {"Im", 0x2111u, CLI_LATEX_ORD},
    {"Join", 0x2A1Du, CLI_LATEX_REL},
    {"Lambda", 0x039Bu, CLI_LATEX_ORD},
    {"Leftarrow", 0x21D0u, CLI_LATEX_REL},
    {"Leftrightarrow", 0x21D4u, CLI_LATEX_REL},
    {"Longleftarrow", 0x27F8u, CLI_LATEX_REL},
    {"Longleftrightarrow", 0x27FAu, CLI_LATEX_REL},
    {"Longrightarrow", 0x27F9u, CLI_LATEX_REL},
    {"Omega", 0x03A9u, CLI_LATEX_ORD},
    {"P", 0x00B6u, CLI_LATEX_ORD},
    {"Phi", 0x03A6u, CLI_LATEX_ORD},
    {"Pi", 0x03A0u, CLI_LATEX_ORD},
    {"Psi", 0x03A8u, CLI_LATEX_ORD},
    {"Re", 0x211Cu, CLI_LATEX_ORD},
    {"Rightarrow", 0x21D2u, CLI_LATEX_REL},
    {"S", 0x00A7u, CLI_LATEX_ORD},
    {"Sigma", 0x03A3u, CLI_LATEX_ORD},
    {"Theta", 0x0398u, CLI_LATEX_ORD},
    {"Uparrow", 0x21D1u, CLI_LATEX_REL},
    {"Updownarrow", 0x21D5u, CLI_LATEX_REL},
    {"Upsilon", 0x03A5u, CLI_LATEX_ORD},
    {"Vert", 0x2016u, CLI_LATEX_ORD},
    {"Xi", 0x039Eu, CLI_LATEX_ORD},
    {"aleph", 0x2135u, CLI_LATEX_ORD},
    {"alpha", 0x03B1u, CLI_LATEX_ORD},
    {"amalg", 0x2A3Fu, CLI_LATEX_BIN},
    {"angle", 0x2220u, CLI_LATEX_ORD},
    {"approx", 0x2248u, CLI_LATEX_REL},
    {"ast", 0x2217u, CLI_LATEX_BIN},
    {"asymp", 0x224Du, CLI_LATEX_REL},
    {"beta", 0x03B2u, CLI_LATEX_ORD},
    {"bigcap", 0x22C2u, CLI_LATEX_OP},
    {"bigcirc", 0x26AAu, CLI_LATEX_BIN},
    {"bigcup", 0x22C3u, CLI_LATEX_OP},
    {"bigodot", 0x2A00u, CLI_LATEX_OP},
    {"bigoplus", 0x2A01u, CLI_LATEX_OP},
    {"bigotimes", 0x2A02u, CLI_LATEX_OP},
    {"bigsqcup", 0x2A06u, CLI_LATEX_OP},
    {"bigtriangledown", 0x25BDu, CLI_LATEX_BIN},
    {"bigtriangleup", 0x25B3u, CLI_LATEX_BIN},
    {"biguplus", 0x2A04u, CLI_LATEX_OP},
    {"bigvee", 0x22C1u, CLI_LATEX_OP},
    {"bigwedge", 0x22C0u, CLI_LATEX_OP},
    {"bot", 0x22A5u, CLI_LATEX_ORD},
    {"bowtie", 0x22C8u, CLI_LATEX_REL},
    {"bullet", 0x2022u, CLI_LATEX_BIN},
    {"cap", 0x2229u, CLI_LATEX_BIN},
    {"cdot", 0x22C5u, CLI_LATEX_BIN},
    {"cdots", 0x22EFu, CLI_LATEX_ORD},
    {"chi", 0x03C7u, CLI_LATEX_ORD},
    {"circ", 0x2218u, CLI_LATEX_BIN},
    {"clubsuit", 0x2663u, CLI_LATEX_ORD},
    {"cong", 0x2245u, CLI_LATEX_REL},
    {"coprod", 0x2210u, CLI_LATEX_OP},
    {"cup", 0x222Au, CLI_LATEX_BIN},
    {"dagger", 0x2020u, CLI_LATEX_BIN},
    {"dashv", 0x22A3u, CLI_LATEX_REL},
    {"ddagger", 0x2021u, CLI_LATEX_BIN},
    {"ddots", 0x22F1u, CLI_LATEX_ORD},
    {"delta", 0x03B4u, CLI_LATEX_ORD},
    {"diamond", 0x22C4u, CLI_LATEX_BIN},
    {"diamondsuit", 0x2662u, CLI_LATEX_ORD},
    {"div", 0x00F7u, CLI_LATEX_BIN},
    {"doteq", 0x2250u, CLI_LATEX_REL},
    {"downarrow", 0x2193u, CLI_LATEX_REL},
    {"ell", 0x2113u, CLI_LATEX_ORD},
    {"emptyset", 0x2205u, CLI_LATEX_ORD},
    {"epsilon", 0x03F5u, CLI_LATEX_ORD},
    {"equiv", 0x2261u, CLI_LATEX_REL},
    {"eta", 0x03B7u, CLI_LATEX_ORD},
    {"exists", 0x2203u, CLI_LATEX_ORD},
    {"flat", 0x266Du, CLI_LATEX_ORD},
    {"forall", 0x2200u, CLI_LATEX_ORD},
    {"frown", 0x2322u, CLI_LATEX_ORD},
    {"gamma", 0x03B3u, CLI_LATEX_ORD},
    {"ge", 0x2265u, CLI_LATEX_REL},
    {"geq", 0x2265u, CLI_LATEX_REL},
    {"gets", 0x2190u, CLI_LATEX_REL},
    {"gg", 0x226Bu, CLI_LATEX_REL},
    {"gtrsim", 0x2273u, CLI_LATEX_REL},
    {"hbar", 0x210Fu, CLI_LATEX_ORD},
    {"heartsuit", 0x2661u, CLI_LATEX_ORD},
    {"hookleftarrow", 0x21A9u, CLI_LATEX_REL},
    {"hookrightarrow", 0x21AAu, CLI_LATEX_REL},
    {"iff", 0x27FAu, CLI_LATEX_REL},
    {"in", 0x2208u, CLI_LATEX_REL},
    {"infty", 0x221Eu, CLI_LATEX_ORD},
    {"int", 0x222Bu, CLI_LATEX_OP},
    {"iota", 0x03B9u, CLI_LATEX_ORD},
    {"kappa", 0x03BAu, CLI_LATEX_ORD},
    {"lBrack", 0x27E6u, CLI_LATEX_OPEN},
    {"lambda", 0x03BBu, CLI_LATEX_ORD},
    {"land", 0x2227u, CLI_LATEX_BIN},
    {"langle", 0x27E8u, CLI_LATEX_OPEN},
    {"lbrace", 0x007Bu, CLI_LATEX_OPEN},
    {"lbrack", 0x005Bu, CLI_LATEX_OPEN},
    {"lceil", 0x2308u, CLI_LATEX_OPEN},
    {"ldots", 0x2026u, CLI_LATEX_ORD},
    {"le", 0x2264u, CLI_LATEX_REL},
    {"leadsto", 0x21DDu, CLI_LATEX_REL},
    {"leftarrow", 0x2190u, CLI_LATEX_REL},
    {"leftharpoondown", 0x21BDu, CLI_LATEX_REL},
    {"leftharpoonup", 0x21BCu, CLI_LATEX_REL},
    {"leftrightarrow", 0x2194u, CLI_LATEX_REL},
    {"leq", 0x2264u, CLI_LATEX_REL},
    {"lesssim", 0x2272u, CLI_LATEX_REL},
    {"lfloor", 0x230Au, CLI_LATEX_OPEN},
    {"lhd", 0x25C1u, CLI_LATEX_BIN},
    {"ll", 0x226Au, CLI_LATEX_REL},
    {"llbracket", 0x27E6u, CLI_LATEX_OPEN},
    {"lnot", 0x00ACu, CLI_LATEX_ORD},
    {"longleftarrow", 0x27F5u, CLI_LATEX_REL},
    {"longleftrightarrow", 0x27F7u, CLI_LATEX_REL},
    {"longmapsto", 0x27FCu, CLI_LATEX_REL},
    {"longrightarrow", 0x27F6u, CLI_LATEX_REL},
    {"lor", 0x2228u, CLI_LATEX_BIN},
    {"mapsto", 0x21A6u, CLI_LATEX_REL},
    {"mathbbN", 0x2115u, CLI_LATEX_ORD},
    {"mho", 0x2127u, CLI_LATEX_ORD},
    {"mid", 0x2223u, CLI_LATEX_REL},
    {"models", 0x22A8u, CLI_LATEX_REL},
    {"mp", 0x2213u, CLI_LATEX_REL},
    {"mu", 0x03BCu, CLI_LATEX_ORD},
    {"nabla", 0x2207u, CLI_LATEX_ORD},
    {"natural", 0x266Eu, CLI_LATEX_ORD},
    {"ne", 0x2260u, CLI_LATEX_REL},
    {"nearrow", 0x2197u, CLI_LATEX_REL},
    {"neg", 0x00ACu, CLI_LATEX_ORD},
    {"neq", 0x2260u, CLI_LATEX_REL},
    {"ni", 0x220Bu, CLI_LATEX_REL},
    {"not", 0x0020u, CLI_LATEX_REL},
    {"notin", 0x2209u, CLI_LATEX_REL},
    {"nu", 0x03BDu, CLI_LATEX_ORD},
    {"nwarrow", 0x2196u, CLI_LATEX_REL},
    {"odot", 0x2299u, CLI_LATEX_BIN},
    {"oint", 0x222Eu, CLI_LATEX_OP},
    {"omega", 0x03C9u, CLI_LATEX_ORD},
    {"ominus", 0x2296u, CLI_LATEX_BIN},
    {"oplus", 0x2295u, CLI_LATEX_BIN},
    {"oslash", 0x2298u, CLI_LATEX_BIN},
    {"otimes", 0x2297u, CLI_LATEX_BIN},
    {"owns", 0x220Bu, CLI_LATEX_REL},
    {"parallel", 0x2225u, CLI_LATEX_REL},
    {"partial", 0x2202u, CLI_LATEX_ORD},
    {"perp", 0x27C2u, CLI_LATEX_REL},
    {"phi", 0x03D5u, CLI_LATEX_ORD},
    {"pi", 0x03C0u, CLI_LATEX_ORD},
    {"pm", 0x00B1u, CLI_LATEX_BIN},
    {"prec", 0x227Au, CLI_LATEX_REL},
    {"preceq", 0x2AAFu, CLI_LATEX_REL},
    {"prime", 0x2032u, CLI_LATEX_ORD},
    {"prod", 0x220Fu, CLI_LATEX_OP},
    {"propto", 0x221Du, CLI_LATEX_REL},
    {"psi", 0x03C8u, CLI_LATEX_ORD},
    {"rBrack", 0x27E7u, CLI_LATEX_CLOSE},
    {"rangle", 0x27E9u, CLI_LATEX_CLOSE},
    {"rbrace", 0x007Du, CLI_LATEX_CLOSE},
    {"rbrack", 0x005Du, CLI_LATEX_CLOSE},
    {"rceil", 0x2309u, CLI_LATEX_CLOSE},
    {"rfloor", 0x230Bu, CLI_LATEX_CLOSE},
    {"rhd", 0x25C1u, CLI_LATEX_BIN},
    {"rho", 0x03C1u, CLI_LATEX_ORD},
    {"rightarrow", 0x2192u, CLI_LATEX_REL},
    {"rightharpoondown", 0x21C1u, CLI_LATEX_REL},
    {"rightharpoonup", 0x21C0u, CLI_LATEX_REL},
    {"rightleftharpoons", 0x21CCu, CLI_LATEX_REL},
    {"rrbracket", 0x27E7u, CLI_LATEX_CLOSE},
    {"searrow", 0x2198u, CLI_LATEX_REL},
    {"setminus", 0x29F5u, CLI_LATEX_BIN},
    {"sharp", 0x266Fu, CLI_LATEX_ORD},
    {"sigma", 0x03C3u, CLI_LATEX_ORD},
    {"sim", 0x223Cu, CLI_LATEX_REL},
    {"simeq", 0x2243u, CLI_LATEX_REL},
    {"smallint", 0x222Bu, CLI_LATEX_OP},
    {"smile", 0x2323u, CLI_LATEX_ORD},
    {"spadesuit", 0x2660u, CLI_LATEX_ORD},
    {"sqcap", 0x2293u, CLI_LATEX_BIN},
    {"sqcup", 0x2294u, CLI_LATEX_BIN},
    {"sqsubseteq", 0x2291u, CLI_LATEX_BIN},
    {"sqsupseteq", 0x2292u, CLI_LATEX_BIN},
    {"square", 0x25A1u, CLI_LATEX_ORD},
    {"star", 0x22C6u, CLI_LATEX_BIN},
    {"subset", 0x2282u, CLI_LATEX_REL},
    {"subseteq", 0x2286u, CLI_LATEX_REL},
    {"succ", 0x227Bu, CLI_LATEX_REL},
    {"succeq", 0x2AB0u, CLI_LATEX_REL},
    {"sum", 0x2211u, CLI_LATEX_OP},
    {"supset", 0x2283u, CLI_LATEX_REL},
    {"supseteq", 0x2287u, CLI_LATEX_REL},
    {"surd", 0x221Au, CLI_LATEX_ORD},
    {"swarrow", 0x2199u, CLI_LATEX_REL},
    {"tau", 0x03C4u, CLI_LATEX_ORD},
    {"theta", 0x03B8u, CLI_LATEX_ORD},
    {"times", 0x00D7u, CLI_LATEX_BIN},
    {"to", 0x2192u, CLI_LATEX_REL},
    {"top", 0x22A4u, CLI_LATEX_ORD},
    {"triangle", 0x25B3u, CLI_LATEX_ORD},
    {"triangleleft", 0x25C1u, CLI_LATEX_BIN},
    {"triangleright", 0x25B7u, CLI_LATEX_BIN},
    {"unlhd", 0x22B4u, CLI_LATEX_BIN},
    {"unrhd", 0x22B5u, CLI_LATEX_BIN},
    {"uparrow", 0x2191u, CLI_LATEX_REL},
    {"updownarrow", 0x2195u, CLI_LATEX_REL},
    {"uplus", 0x228Eu, CLI_LATEX_BIN},
    {"upsilon", 0x03C5u, CLI_LATEX_ORD},
    {"varepsilon", 0x03B5u, CLI_LATEX_ORD},
    {"varphi", 0x03C6u, CLI_LATEX_ORD},
    {"varpi", 0x03D6u, CLI_LATEX_ORD},
    {"varrho", 0x03F1u, CLI_LATEX_ORD},
    {"varsigma", 0x03C2u, CLI_LATEX_ORD},
    {"vartheta", 0x03D1u, CLI_LATEX_ORD},
    {"vdash", 0x22A2u, CLI_LATEX_REL},
    {"vdots", 0x22EEu, CLI_LATEX_ORD},
    {"vee", 0x2228u, CLI_LATEX_BIN},
    {"vert", 0x007Cu, CLI_LATEX_ORD},
    {"wedge", 0x2227u, CLI_LATEX_BIN},
    {"wp", 0x2118u, CLI_LATEX_ORD},
    {"wr", 0x2240u, CLI_LATEX_BIN},
    {"xi", 0x03BEu, CLI_LATEX_ORD},
    {"zeta", 0x03B6u, CLI_LATEX_ORD},
};

// the math alphabets: upright, italic, bold, bold italic, script, bold script, fraktur and bold fraktur. Then double
// struck, sans, sans bold, sans italic, sans bold italic and monospace
#define CLI_LATEX_ALPHABETS 14u

// the bytes of an alphabet's name with its end, and the count of characters that Unicode puts outside an alphabet's
// run
#define CLI_LATEX_ALPHABET_NAME 24u
#define CLI_LATEX_HOLES 24u

// One math alphabet: its name, and the first character of its capital Latin run, its capital Greek run and its digit
// run. Its small Latin run starts 26 after the capital, and its small Greek run 26 after the capital. A run of 0 is
// none
typedef struct
{
    char name[CLI_LATEX_ALPHABET_NAME];
    unsigned int latin;
    unsigned int greek;
    unsigned int digit;
} CliLatexAlphabet;

// One character that Unicode keeps out of an alphabet's run: its place in the run, and the character that stands in
// for it
typedef struct
{
    unsigned int place;
    unsigned int code;
} CliLatexHole;

static const CliLatexAlphabet cli_latex_alphabets[CLI_LATEX_ALPHABETS] = {
    {"upright", 0x41u, 0x391u, 0x30u},
    {"italic", 0x1D434u, 0x1D6E2u, 0x0u},
    {"bold", 0x1D400u, 0x1D6A8u, 0x1D7CEu},
    {"bold italic", 0x1D468u, 0x1D71Cu, 0x0u},
    {"script", 0x1D49Cu, 0x0u, 0x0u},
    {"bold script", 0x1D4D0u, 0x0u, 0x0u},
    {"fraktur", 0x1D504u, 0x0u, 0x0u},
    {"bold fraktur", 0x1D56Cu, 0x0u, 0x0u},
    {"double struck", 0x1D538u, 0x0u, 0x1D7D8u},
    {"sans", 0x1D5A0u, 0x0u, 0x1D7E2u},
    {"sans bold", 0x1D5D4u, 0x1D756u, 0x1D7ECu},
    {"sans italic", 0x1D608u, 0x0u, 0x0u},
    {"sans bold italic", 0x1D63Cu, 0x1D790u, 0x0u},
    {"monospace", 0x1D670u, 0x0u, 0x1D7F6u},
};
static const CliLatexHole cli_latex_holes[CLI_LATEX_HOLES] = {
    {0x1D455u, 0x210Eu}, {0x1D49Du, 0x212Cu}, {0x1D4A0u, 0x2130u}, {0x1D4A1u, 0x2131u}, {0x1D4A3u, 0x210Bu},
    {0x1D4A4u, 0x2110u}, {0x1D4A7u, 0x2112u}, {0x1D4A8u, 0x2133u}, {0x1D4ADu, 0x211Bu}, {0x1D4BAu, 0x212Fu},
    {0x1D4BCu, 0x210Au}, {0x1D4C4u, 0x2134u}, {0x1D506u, 0x212Du}, {0x1D50Bu, 0x210Cu}, {0x1D50Cu, 0x2111u},
    {0x1D515u, 0x211Cu}, {0x1D51Du, 0x2128u}, {0x1D53Au, 0x2102u}, {0x1D53Fu, 0x210Du}, {0x1D545u, 0x2115u},
    {0x1D547u, 0x2119u}, {0x1D548u, 0x211Au}, {0x1D549u, 0x211Du}, {0x1D551u, 0x2124u},
};

#endif
