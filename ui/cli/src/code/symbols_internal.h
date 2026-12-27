// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// symbols_internal.h: the languages that a reading reads its files in. Each file opens as a language by the plugins'
// extensions. For each of those languages whose plugin has a grammar, the code stores the grammar for the colorer when
// it first reads it (symbols_read.c)
#ifndef SYMBOLS_INTERNAL_H
#define SYMBOLS_INTERNAL_H
#include "../../../../includes/develop/code/symbols.h"
#include "../../../../includes/program/plugins/plugins.h"
#include "../editor/highlight.h"
#include "embed_dispatch_layout.h"

typedef struct CliSymbolsPathCtx CliSymbolsPathCtx;
typedef struct CliSymbolsReadLanguagesTextCtx CliSymbolsReadLanguagesTextCtx;
typedef struct CliSymbolsPathReadLanguagesTextCtx CliSymbolsPathReadLanguagesTextCtx;
typedef struct CliSymbolsPathReadLanguagesCtx CliSymbolsPathReadLanguagesCtx;
typedef struct CliSymbolsSizeCtx CliSymbolsSizeCtx;
typedef struct CliSymbolsLanguagesCtx CliSymbolsLanguagesCtx;
typedef struct CliSymbolsTextCtx CliSymbolsTextCtx;
typedef struct CliSymbolsPathNameCtx CliSymbolsPathNameCtx;
typedef struct CliSymbolsEffectCtx CliSymbolsEffectCtx;
typedef struct CliSymbolsNameCtx CliSymbolsNameCtx;
typedef struct CliSymbolsTextLengthCtx CliSymbolsTextLengthCtx;
typedef struct CliSymbolsPathEffectCtx CliSymbolsPathEffectCtx;
typedef struct CliSymbolsReadCtx CliSymbolsReadCtx;
typedef struct CliSymbolsReadLeafCtx CliSymbolsReadLeafCtx;
typedef struct CliSymbolsReadLeafTypeCtx CliSymbolsReadLeafTypeCtx;
typedef struct CliSymbolsCtx CliSymbolsCtx;
typedef struct CliSymbolsReadLanguagesCtx CliSymbolsReadLanguagesCtx;
typedef struct CliSymbolsGrammarReadCtx CliSymbolsGrammarReadCtx;
typedef struct CliSymbolsArgumentCtx CliSymbolsArgumentCtx;

// whether the languages read the file at `path` for its declarations, that is, whether its grammar names one
// (symbols_read.c)
int cli_symbols_reads_in(const CliSymbolsReadLanguagesCtx *args);
// the grammar of the file at `path`, read into the caller's record `grammar_out` as plugins_grammar_of reads it.
// Returns 1, or 0 where the file opens as no language with a grammar (symbols_read.c)
int cli_symbols_grammar_read(const CliSymbolsGrammarReadCtx *args);
// the declarations that the languages read in the file at `path`, each passed to `each` with its type. The type's text
// stays valid while `each` runs (symbols_read.c)
void cli_symbols_declared_in(const CliSymbolsPathReadLanguagesCtx *args);
// the leaves of `size` bytes of `text`, read in the language of the file at `path` with the first line in `state`. The
// code passes the leaves of each line to `each` from a copy of the text. The copy is in a cell whose lines are at the
// text's own bytes, and a NUL ends each line. Returns 1, or 0 where the language is none read here or the cells cannot
// meet the copy (symbols_read.c)
int cli_symbols_leaves_in(const CliSymbolsPathReadLanguagesTextCtx *args);
// the leaves as cli_symbols_leaves_in reads them, but in the language `id` (symbols_read.c)
int cli_symbols_language_leaves_in(const CliSymbolsReadLanguagesTextCtx *args);
// the byte of `line`, `size` bytes, that the column `col` is at in UTF-16 units. The walk goes on from `*byte` at
// column `*at` (symbols_read.c)
unsigned long long cli_symbols_byte_at(const CliSymbolsSizeCtx *args);

// what a leaf is, as its token's name tells. That is the empty name, or a name whose first segment is `string`,
// `comment`, `number`, `identifier` or `predefined`, `keyword` or `type`. Or a name that holds the segment `memory`,
// `parameter`, `local` or `declaration`, or a type's name that holds the segment `number` or `string`
#define CLI_LEAF_BLANK 0x0001ULL
#define CLI_LEAF_STRING 0x0002ULL
#define CLI_LEAF_COMMENT 0x0004ULL
#define CLI_LEAF_NUMBER 0x0008ULL
#define CLI_LEAF_NAME 0x0010ULL
#define CLI_LEAF_KEYWORD 0x0020ULL
#define CLI_LEAF_TYPE 0x0040ULL
#define CLI_LEAF_MEMORY 0x0080ULL
#define CLI_LEAF_PARAMETER 0x0100ULL
#define CLI_LEAF_LOCAL 0x0200ULL
#define CLI_LEAF_DECLARES 0x0400ULL
#define CLI_LEAF_OF_NUMBER 0x0800ULL
#define CLI_LEAF_OF_STRING 0x1000ULL
// and a directive's role, a segment of a name whose second segment is `directive`. That is `include`, `define`,
// `undef`, and the conditions `if`, `ifdef`, `ifndef`, `elif`, `else` and `endif`. Also `defined` in a condition, and
// `continued`, the mark that carries a directive on to the next line. Also `test`, the attribute that marks a test
#define CLI_LEAF_INCLUDE 0x2000ULL
#define CLI_LEAF_DEFINE 0x4000ULL
#define CLI_LEAF_UNDEF 0x8000ULL
#define CLI_LEAF_IF 0x10000ULL
#define CLI_LEAF_IFDEF 0x20000ULL
#define CLI_LEAF_IFNDEF 0x40000ULL
#define CLI_LEAF_ELIF 0x80000ULL
#define CLI_LEAF_ELSE 0x100000ULL
#define CLI_LEAF_ENDIF 0x200000ULL
#define CLI_LEAF_DEFINED 0x400000ULL
#define CLI_LEAF_CONTINUED 0x80000000ULL
#define CLI_LEAF_DIRECTIVE                                                                                             \
    (CLI_LEAF_INCLUDE | CLI_LEAF_DEFINE | CLI_LEAF_UNDEF | CLI_LEAF_IF | CLI_LEAF_IFDEF | CLI_LEAF_IFNDEF |            \
     CLI_LEAF_ELIF | CLI_LEAF_ELSE | CLI_LEAF_ENDIF)
// and a role that a segment of any other name names: `rest`, a parameter or mark that takes every argument past those
// before it. Also `join`, an operator that joins the leaves about it into one, and `quote`, one that makes the leaf
// after it a string. Also `unary`, an operator before a value, and `choice`, one of the two that choose between two
// values, the second with `otherwise` as well. Also `prefix`, a number's prefix, and `memory`, an operator on what a
// name holds or where. In a string's name, `include` is the file that an include reaches. Where the name also names
// `adjacent`, the code looks for that file beside the file that includes it first
#define CLI_LEAF_REMAINDER 0x800000ULL
#define CLI_LEAF_JOIN 0x1000000ULL
#define CLI_LEAF_QUOTE 0x2000000ULL
#define CLI_LEAF_UNARY 0x4000000ULL
#define CLI_LEAF_CHOICE 0x8000000ULL
#define CLI_LEAF_PREFIX 0x10000000ULL
#define CLI_LEAF_INCLUDED 0x20000000ULL
#define CLI_LEAF_ADJACENT 0x40000000ULL
#define CLI_LEAF_OTHERWISE 0x100000000ULL
// and the structure that a grammar names: `open` and `close`, a bracket that opens or closes a pair. Also `region`, a
// bracket whose pair encloses a region of statements, and `statement`, the mark that ends a statement. Also
// `separator`, the mark between the items of a list, and `call`, a name that a call names. Also `assign`, the operator
// that gives a name its value, and `function` with `declaration`, the name that declares a function. Also `depth`, a
// token whose `open` or `close` counts the depth of its pair, and `module` with `declaration`, the name that declares a
// module. Also `quoted`, a name in quotes
#define CLI_LEAF_OPEN 0x200000000ULL
#define CLI_LEAF_CLOSE 0x400000000ULL
#define CLI_LEAF_REGION 0x800000000ULL
#define CLI_LEAF_STATEMENT 0x1000000000ULL
#define CLI_LEAF_SEPARATOR 0x2000000000ULL
#define CLI_LEAF_CALL 0x4000000000ULL
#define CLI_LEAF_ASSIGN 0x8000000000ULL
#define CLI_LEAF_FUNCTION 0x10000000000ULL
#define CLI_LEAF_DEPTH 0x20000000000ULL
#define CLI_LEAF_QUOTED 0x40000000000ULL
#define CLI_LEAF_TEST 0x80000000000ULL
#define CLI_LEAF_MODULE 0x100000000000ULL

// the operation an operator's name names in a segment past its first, 0 for none: `not`, `complement`, `multiply`,
// `divide`, `remainder`, `add`, `subtract`, `shiftleft`, `shiftright`, `less`, `atmost`, `greater`, `atleast`, `equal`,
// `unequal`, `and`, `or`, `bitand`, `bitxor` and `bitor`, numbered from 1 in that order
#define CLI_DOES_NOT 1u
#define CLI_DOES_COMPLEMENT 2u
#define CLI_DOES_MULTIPLY 3u
#define CLI_DOES_DIVIDE 4u
#define CLI_DOES_REMAINDER 5u
#define CLI_DOES_ADD 6u
#define CLI_DOES_SUBTRACT 7u
#define CLI_DOES_SHIFTLEFT 8u
#define CLI_DOES_SHIFTRIGHT 9u
#define CLI_DOES_LESS 10u
#define CLI_DOES_ATMOST 11u
#define CLI_DOES_GREATER 12u
#define CLI_DOES_ATLEAST 13u
#define CLI_DOES_EQUAL 14u
#define CLI_DOES_UNEQUAL 15u
#define CLI_DOES_AND 16u
#define CLI_DOES_OR 17u
#define CLI_DOES_BITAND 18u
#define CLI_DOES_BITXOR 19u
#define CLI_DOES_BITOR 20u
#define CLI_DOES_COUNT 20u

// One leaf in a text's cell of leaves: its bytes in the text, from and to, what it is, and its line in the text. Also
// how tightly it binds as an operator between two values, the number after a segment `binds`, 0 for none. Also the base
// of its digits, the number after a segment `base`, 10 where it names none. Also the operation it does, a CLI_DOES_
// one, 0 for none
typedef struct
{
    unsigned long long from;
    unsigned long long to;
    unsigned long long is;
    unsigned int line;
    unsigned char binds;
    unsigned char base;
    unsigned char does;
} CliLeaf;

// The max names of a grammar whose leaves a read keeps. A read works out a name past them at each leaf
#define CLI_LEAF_NAMES 512u

// What a leaf of each name of a grammar is. The read works it out at the first leaf of the name. The name's place in
// the grammar is its place here, and `known` is 1 there. A leaf here has no bytes and no line
typedef struct
{
    CliLeaf leaf[CLI_LEAF_NAMES];
    unsigned char known[CLI_LEAF_NAMES];
} CliLeafNames;

// A text's leaves that the code saved: the text, its leaves in a cell at their max, how many, the capacity and the
// lines read. Also whether the cells refused a leaf, and where each declaration that a leaf names goes when the code
// saves it, EMBED_NULL for nowhere. Also whether the leaves' first cell is on the lane that the thread is on. That is
// for a read that the code gives back before it rewinds the lane. Last, the names of its grammar while the read goes on
typedef struct
{
    const char *text;
    CliLeaf *leaf;
    unsigned int count;
    unsigned int capacity;
    unsigned int lines;
    const char *first;
    int refused;
    Declared declared;
    void *declared_context;
    int temporary;
    unsigned long long size;
    CliLeafNames *names;
} CliLeafRead;

// the leaves of `size` bytes of `text` in the language of the file at `path`, the first line in `state`, saved in
// `read`. Returns 1, or 0 where the language is none read here or the cells refused a leaf (symbols_leaves.c)
int cli_symbols_leaves_save(const CliSymbolsPathCtx *args);
// the same read as cli_symbols_leaves_save, but in the language `id`, with the first line at the grammar's root
// (symbols_leaves.c)
int cli_symbols_language_leaves_save(const CliSymbolsTextCtx *args);
// the same read as cli_symbols_leaves_save. The code passes each declaration that a leaf names to `each` when it saves
// the leaf (symbols_leaves.c)
int cli_symbols_leaves_declare(const CliSymbolsPathCtx *args);
// the leaves that cli_symbols_leaves_save reads, in a cell on the lane that the thread is on. That is for a read that
// the code gives back before it rewinds the lane (symbols_leaves.c)
int cli_symbols_leaves_temporary(const CliSymbolsPathCtx *args);
// the type a token's name declares: the rest of the name past its segment `declaration`, or EMBED_NULL where it has
// none (symbols_read.c)
const char *cli_symbols_declares(const CliSymbolsNameCtx *args);
// a saved leaf's text and its length (symbols_leaves.c)
const char *cli_leaf_text(const CliSymbolsReadLeafCtx *args);
// whether a leaf plays every role of `roles`, CLI_LEAF_ bits that its grammar names, and is neither a string nor a
// comment (symbols_leaves.c)
int cli_leaf_has(const CliSymbolsReadCtx *args);

// the max bytes of a type's text and of a head's label, and the max parameters of a head that the code reads. Also the
// max declarations of a name that the code reads, and the max lines that a head runs across
#define CLI_SYMBOLS_TYPE 96u
#define CLI_SYMBOLS_LABEL 512u
#define CLI_SYMBOLS_PARAMS 32u
#define CLI_SYMBOLS_HEADS 16u
#define CLI_SYMBOLS_HEAD_LINES 16u

// A type read off leaves: its leaves' texts joined, with a space between two names of types, and what its leaves are.
// CLI_LEAF_OF_NUMBER, CLI_LEAF_OF_STRING and CLI_LEAF_MEMORY are among them. Or a literal's type, its text `number` or
// `string` and CLI_LEAF_NUMBER or CLI_LEAF_STRING. Or none, its text empty
typedef struct
{
    char text[CLI_SYMBOLS_TYPE];
    unsigned long long is;
} CliSymbolType;

// One declaration's head: where it is in the tree, and its label from its first character to the bracket that closes
// its parameters. Also each parameter's span in the label in UTF-16 units, and its name's span there, empty where it
// has no name. Also its type, how many, and whether it takes more after them. Also how the call's arguments fit it: the
// arguments that differ, how many, and whether their count fits
typedef struct
{
    char path[PATH_MAX_LEN];
    unsigned int line;
    char label[CLI_SYMBOLS_LABEL];
    unsigned int params;
    unsigned int span[CLI_SYMBOLS_PARAMS][2];
    unsigned int named[CLI_SYMBOLS_PARAMS][2];
    CliSymbolType type[CLI_SYMBOLS_PARAMS];
    int variadic;
    unsigned int differs[CLI_SYMBOLS_PARAMS];
    unsigned int differing;
    int counts;
} CliSymbolHead;

// the type of the declaration whose name is the leaf `leaf`. That is its type's leaves on its line between the
// brackets, commas, semicolons and `=` about it. Else it is the literal after it and its `=` (symbols_heads.c)
void cli_symbols_type_get(const CliSymbolsReadLeafTypeCtx *args);
// whether an argument's type fits a parameter's: 1, 0 where it differs, or -1 where either has none (symbols_heads.c)
int cli_symbols_type_fits(const CliSymbolsArgumentCtx *args);
// the head of the declaration of `name`, `length` bytes, at the line of `head` in its file under `root`, read into
// `head`. Returns 1, or 0 where the code cannot read the file or it has no head there (symbols_heads.c)
int cli_symbols_head_read(const CliSymbolsLanguagesCtx *args);

// the max conditions open at once, the max depth that a walk goes into includes, and the max lines that one directive
// runs across. Also the max declarations of the name sought that the code reads from one branch. Also the max depth of
// macros that a condition's value goes through. Also the line of a define that the compilation database gives
#define CLI_EFFECT_DEPTH 64u
#define CLI_EFFECT_DIRECTIVE_LINES 64u
#define CLI_EFFECT_NEEDLE 64u
#define CLI_EFFECT_THROUGH 16u
#define CLI_EFFECT_INPUT 0xffffffffu

// One leaf as the condition reader reads it: its text and length, and what it is. Also how tightly it binds, its
// digits' base and the operation it does, the same as in its leaf
typedef struct
{
    const char *text;
    unsigned long long length;
    unsigned long long is;
    unsigned char binds;
    unsigned char base;
    unsigned char does;
} CliEffectToken;

// One leaf of a macro's value, in the walk's cell: what it is, its text, a place among the walk's texts, and its
// length. Also how tightly it binds, its digits' base and the operation it does
typedef struct
{
    unsigned long long is;
    unsigned int text;
    unsigned int length;
    unsigned char binds;
    unsigned char base;
    unsigned char does;
} CliEffectValueLeaf;

// One macro that the walk met: its name and its value's text, places among the walk's texts. Also where the walk met
// it: its branch, a place among the texts, and its line, CLI_EFFECT_INPUT for a define that the database gives. Also
// whether the walk met it at an undefine, and whether it takes arguments like a call. If so, its parameters'
// names, each ended by a zero, a place among the texts, how many, and whether it takes the arguments past them. Also
// its value's leaves, a run among the walk's value leaves. Also its directive among what a slice's walk met,
// JSON_NONE where the walk is no slice's or the database gives it
typedef struct
{
    unsigned int name;
    unsigned int value;
    unsigned int path;
    unsigned int line;
    int undefined;
    int called;
    unsigned int params;
    unsigned int param_count;
    int rest;
    unsigned int first;
    unsigned int count;
    unsigned int seen;
} CliEffectMacro;

// what a slice's walk meets in an active region: a define or undefine, and a declaration that a branch's leaves name.
// Also an include of no file of the tree
#define CLI_SEEN_MACRO 0u
#define CLI_SEEN_DECLARED 1u
#define CLI_SEEN_INCLUDE 2u

// One branch that a slice's walk read whole, its bytes and leaves in cells until the code gives the walk back. That is
// its path, a place among the walk's texts, and its bytes and how many. Also whether they are the file's bytes as the
// disk holds them, which the code lets go with the walk. Also its leaves
typedef struct
{
    unsigned int path;
    const unsigned char *bytes;
    unsigned long long size;
    int from_disk;
    CliLeafRead read;
} CliEffectBranchRead;

// One thing that a slice's walk met in an active region, in the order that it met them. That is its kind, a CLI_SEEN_
// one, and the branch it is in, a place among the branches read whole. Also its line, its first leaf, which is its
// line's first, and for a directive the leaf after its last. For a declaration, also the name it declares and its type,
// places among the walk's texts, and the name's length
typedef struct
{
    unsigned int is;
    unsigned int branch;
    unsigned int line;
    unsigned int first;
    unsigned int end;
    unsigned int name;
    unsigned int length;
    unsigned int type;
} CliEffectSeen;

typedef struct
{
    void *context;
    const CliLeafRead *read;
    unsigned int leaf;
    const char *path;
    unsigned int line;
} CliEffectNotedCfg;

// one leaf of the branch that a walk starts from that names the name sought, in an active region. The walk passes on
// the branch's leaves and the leaf when it passes its line. Also the definition of the name in effect there, as a usage
// knows it. That is the define in effect, else the first declaration of it that the walk met. The walk gives its
// branch's path as the tree holds it, and its line, CLI_EFFECT_INPUT for a define that the database gives. The path is
// EMBED_NULL for none
typedef void (*CliEffectNoted)(const CliEffectNotedCfg *args);
// the max names that a sifted walk sifts for, and the max lines that a statement the sift found runs across
#define CLI_EFFECT_SIFT_NAMES 4096u
#define CLI_EFFECT_STATEMENT_LINES 4096u
typedef struct
{
    void *context;
    const CliLeafRead *read;
    unsigned int leaf;
    int active;
} CliEffectReachedCfg;

// the walk reached a line of the branch that it starts from, before it reads the line. The call gets the branch's
// leaves, the line's first leaf, and whether the line is in an active region. It returns 1 to read on, or 0 to end the
// walk there
typedef int (*CliEffectReached)(const CliEffectReachedCfg *args);

// A walk from a branch's first line to a line of it: the languages, the tree's top, and the branch that it starts from.
// Also that branch's text where the editor's text is in for the disk's, EMBED_NULL where none is, and how many bytes.
// Also its texts in a line, and the macros that it met with the leaves of their values. Also the branches that it
// walked, each list in a cell at its max. Also the name sought, and the last declaration of it that the walk reached in
// an active region. That is its branch and its line's text, places among the texts, its line, and whether it reached
// one
//
// Also the first declaration, its branch and its line, and whether the walk reached one. Whether it is a slice's walk,
// and if so each branch that it read whole and what it met, each list at its max. Also where each leaf of the name in
// the start branch goes, EMBED_NULL for nowhere. Also where each line of that branch goes when the walk reaches it,
// EMBED_NULL for nowhere. Also whether the cells refused it
typedef struct
{
    char root[PATH_MAX_LEN];
    const char *start;
    const char *start_text;
    unsigned long long start_size;
    VerbaLinea text;
    CliEffectMacro *macro;
    unsigned int macros;
    unsigned int macro_capacity;
    CliEffectValueLeaf *value_leaf;
    unsigned int value_leaves;
    unsigned int value_leaf_capacity;
    unsigned int *walked;
    unsigned int walks;
    unsigned int walk_capacity;
    const char *name;
    unsigned long long length;
    unsigned int found_path;
    unsigned int found_text;
    unsigned int found_line;
    int found;
    unsigned int first_path;
    unsigned int first_line;
    int first_found;
    int slicing;
    CliEffectBranchRead *branch_read;
    unsigned int branches_read;
    unsigned int branch_read_capacity;
    CliEffectSeen *seen;
    unsigned int seens;
    unsigned int seen_capacity;
    CliEffectNoted noted;
    void *noted_context;
    CliEffectReached reached;
    void *reached_context;
    int refused;
    int sifting;
    unsigned int view_from;
    unsigned int view_to;
    const char **sift_name;
    unsigned long long *sift_length;
    unsigned int sift_names;
    unsigned int sift_capacity;
    unsigned int scale;
} CliEffect;

// the text at `at` among the walk's texts (symbols.c)
const char *cli_effect_text(const CliSymbolsCtx *args);
// the macro of `name`, `length` bytes, that the walk met last, by its place. It is JSON_NONE where the walk met
// none or met it at an undefine (symbols.c)
unsigned int cli_effect_macro(const CliSymbolsNameCtx *args);
// the `length` bytes of `text` that the code puts after the walk's texts with a zero after them, by their place. Else
// JSON_NONE, and the walk refused, where the line is full (symbols.c)
unsigned int cli_effect_append(const CliSymbolsTextLengthCtx *args);
// the max entries a walk's list takes, and its values' and one branch's declarations'
#define CLI_EFFECT_LIST_MAX (1u << 15u)
#define CLI_EFFECT_VALUES_MAX (1u << 17u)
#define CLI_EFFECT_DECLARED_MAX 4096u
// A walk's lists and texts take a cell sized to its scale. Scale CLI_EFFECT_SCALES - 1 is each list at its max and the
// texts at 8 MiB. Each scale under it halves them, and scale 0 holds a sixty-fourth
#define CLI_EFFECT_SCALES 7u
// A walk made for the tree's file at `path` and the name `name`, a slice's walk where `slicing` is 1, its cell at
// `scale`. Returns the walk, or EMBED_NULL with why given where the cells cannot meet it (symbols.c)
CliEffect *cli_effect_init(const CliSymbolsPathNameCtx *args);
// the walk taken from the file's first line to before line `line` (symbols.c)
void cli_effect_alloc(const CliSymbolsPathEffectCtx *args);
// the walk's cells given back (symbols.c)
void cli_effect_input_back(const CliSymbolsTextLengthCtx *args);
// The scale a walk starts at: the least that fit the last walk taken whole (symbols.c)
unsigned int cli_effect_scale_first(void);
// for a walk that ended, whether to take it again a scale up. A walk that the cells refused at a scale under the max
// goes again. A walk taken whole sets the least scale that fit it as the scale that the next walk starts at
// (symbols.c)
int cli_effect_scale_again(const CliEffect *effect);
// the integer that the `count` leaves `token` of a condition give, read by the roles that their grammar names. A number
// is in the base that its leaf names, past its prefix. An operator goes by how tightly it binds. One named `unary`, or
// any operator before a value, acts on the value after it. One named `choice` chooses between the value after it, up to
// the one that also names `otherwise`, and the value after that one. The leaf `defined` asks if a name has a macro
//
// A name gives the value of the macro that it names, the leaves of the value that its definition read. A macro with
// arguments in a call gives its value, each parameter's name replaced by the leaves of the argument at its place. A
// leaf named `rest` is the arguments past its parameters, and one named `join` joins the leaves about it. One named
// `quote` makes the leaf after it a string. The walk goes CLI_EFFECT_THROUGH macros deep at max, and a name of no macro
// gives 0. Leaves that give no integer give 0, and the code knows a bracket and a comma by their text
// (symbols_effect_value.c)
long long cli_effect_value(const CliSymbolsEffectCtx *args);

struct CliSymbolsPathCtx
{
    const char *path;
    const char *text;
    unsigned long long size;
    Declared each;
    void *context;
    const char *state;
    CliLeafRead *read;
};

struct CliSymbolsReadLanguagesTextCtx
{
    const char *text;
    unsigned long long size;
    void *context;
    const char *state;
    CliLeavesEach each_leaves_each;
    const char *id;
};

struct CliSymbolsPathReadLanguagesTextCtx
{
    const char *path;
    const char *text;
    unsigned long long size;
    void *context;
    const char *state;
    CliLeavesEach each_leaves_each;
};

struct CliSymbolsPathReadLanguagesCtx
{
    const char *path;
    const char *text;
    unsigned long long size;
    Declared each;
    void *context;
};

struct CliSymbolsSizeCtx
{
    unsigned long long size;
    const char *line;
    unsigned int col;
    unsigned long long *byte;
    unsigned int *at;
};

struct CliSymbolsLanguagesCtx
{
    const char *name;
    const char *root;
    unsigned long long length;
    CliSymbolHead *head;
};

struct CliSymbolsTextCtx
{
    const char *text;
    unsigned long long size;
    const char *id;
    const char *state;
    CliLeafRead *read;
};

struct CliSymbolsPathNameCtx
{
    const char *path;
    const char *name;
    int slicing;
    VerbaLinea *err_msg;
    unsigned int scale;
};

struct CliSymbolsEffectCtx
{
    CliEffect *effect;
    const CliEffectToken *token;
    unsigned int count;
    unsigned int through;
};

struct CliSymbolsNameCtx
{
    const char *name;
    unsigned long long length;
    const CliEffect *effect_read;
};

struct CliSymbolsTextLengthCtx
{
    const char *text;
    unsigned long long length;
    CliEffect *effect;
};

struct CliSymbolsPathEffectCtx
{
    const char *path;
    CliEffect *effect;
    unsigned int line_u32;
};

struct CliSymbolsReadCtx
{
    const CliLeafRead *read_read;
    unsigned int leaf;
    unsigned long long roles;
};

struct CliSymbolsReadLeafCtx
{
    const CliLeafRead *read_read;
    unsigned int leaf;
    unsigned long long *length_pointer;
};

struct CliSymbolsReadLeafTypeCtx
{
    const CliLeafRead *read_read;
    unsigned int leaf;
    CliSymbolType *type;
};

struct CliSymbolsCtx
{
    const CliEffect *effect_read;
    unsigned int at_value;
};

struct CliSymbolsGrammarReadCtx
{
    const char *path;
    LanguageGrammar *grammar_out;
};

struct CliSymbolsReadLanguagesCtx
{
    const char *path;
};

struct CliSymbolsArgumentCtx
{
    const CliSymbolType *argument;
    const CliSymbolType *parameter;
};

typedef struct
{
    int (*reads_in)(const CliSymbolsReadLanguagesCtx *args);
} CliSymbolsReadLanguagesNs;
EMBED_TABLE_LAYOUT(CliSymbolsReadLanguagesNs, reads_in);
EMBED_TABLE_STORAGE CliSymbolsReadLanguagesNs cli_symbols_read_languages_internal EMBED_UNUSED = {
    .reads_in = cli_symbols_reads_in,
};

typedef struct
{
    void (*declared_in)(const CliSymbolsPathReadLanguagesCtx *args);
} CliSymbolsPathReadLanguagesNs;
EMBED_TABLE_LAYOUT(CliSymbolsPathReadLanguagesNs, declared_in);
EMBED_TABLE_STORAGE CliSymbolsPathReadLanguagesNs cli_symbols_path_read_languages_internal EMBED_UNUSED = {
    .declared_in = cli_symbols_declared_in,
};

typedef struct
{
    int (*leaves_in)(const CliSymbolsPathReadLanguagesTextCtx *args);
} CliSymbolsPathReadLanguagesTextNs;
EMBED_TABLE_LAYOUT(CliSymbolsPathReadLanguagesTextNs, leaves_in);
EMBED_TABLE_STORAGE CliSymbolsPathReadLanguagesTextNs cli_symbols_path_read_languages_text_internal EMBED_UNUSED = {
    .leaves_in = cli_symbols_leaves_in,
};

typedef struct
{
    int (*language_leaves_in)(const CliSymbolsReadLanguagesTextCtx *args);
} CliSymbolsReadLanguagesTextNs;
EMBED_TABLE_LAYOUT(CliSymbolsReadLanguagesTextNs, language_leaves_in);
EMBED_TABLE_STORAGE CliSymbolsReadLanguagesTextNs cli_symbols_read_languages_text_internal EMBED_UNUSED = {
    .language_leaves_in = cli_symbols_language_leaves_in,
};

typedef struct
{
    unsigned long long (*byte_at)(const CliSymbolsSizeCtx *args);
} CliSymbolsSizeNs;
EMBED_TABLE_LAYOUT(CliSymbolsSizeNs, byte_at);
EMBED_TABLE_STORAGE CliSymbolsSizeNs cli_symbols_size_internal EMBED_UNUSED = {
    .byte_at = cli_symbols_byte_at,
};

typedef struct
{
    int (*leaves_save)(const CliSymbolsPathCtx *args);
    int (*leaves_declare)(const CliSymbolsPathCtx *args);
    int (*leaves_temporary)(const CliSymbolsPathCtx *args);
} CliSymbolsPathNsTable;
EMBED_TABLE_LAYOUT(CliSymbolsPathNsTable, leaves_save, leaves_declare, leaves_temporary);
EMBED_TABLE_STORAGE CliSymbolsPathNsTable cli_symbols_path_internal EMBED_UNUSED = {
    .leaves_save = cli_symbols_leaves_save,
    .leaves_declare = cli_symbols_leaves_declare,
    .leaves_temporary = cli_symbols_leaves_temporary,
};

typedef struct
{
    int (*language_leaves_save)(const CliSymbolsTextCtx *args);
} CliSymbolsTextNs;
EMBED_TABLE_LAYOUT(CliSymbolsTextNs, language_leaves_save);
EMBED_TABLE_STORAGE CliSymbolsTextNs cli_symbols_text_internal EMBED_UNUSED = {
    .language_leaves_save = cli_symbols_language_leaves_save,
};

typedef struct
{
    const char *(*declares)(const CliSymbolsNameCtx *args);
    unsigned int (*effect_macro)(const CliSymbolsNameCtx *args);
} CliSymbolsNameNs;
EMBED_TABLE_LAYOUT(CliSymbolsNameNs, declares, effect_macro);
EMBED_TABLE_STORAGE CliSymbolsNameNs cli_symbols_name_internal EMBED_UNUSED = {
    .declares = cli_symbols_declares,
    .effect_macro = cli_effect_macro,
};

typedef struct
{
    const char *(*leaf_text)(const CliSymbolsReadLeafCtx *args);
} CliSymbolsReadLeafNs;
EMBED_TABLE_LAYOUT(CliSymbolsReadLeafNs, leaf_text);
EMBED_TABLE_STORAGE CliSymbolsReadLeafNs cli_symbols_read_leaf_internal EMBED_UNUSED = {
    .leaf_text = cli_leaf_text,
};

typedef struct
{
    int (*leaf_has)(const CliSymbolsReadCtx *args);
} CliSymbolsReadNsTable;
EMBED_TABLE_LAYOUT(CliSymbolsReadNsTable, leaf_has);
EMBED_TABLE_STORAGE CliSymbolsReadNsTable cli_symbols_read_internal EMBED_UNUSED = {
    .leaf_has = cli_leaf_has,
};

typedef struct
{
    void (*type_get)(const CliSymbolsReadLeafTypeCtx *args);
} CliSymbolsReadLeafTypeNs;
EMBED_TABLE_LAYOUT(CliSymbolsReadLeafTypeNs, type_get);
EMBED_TABLE_STORAGE CliSymbolsReadLeafTypeNs cli_symbols_read_leaf_type_internal EMBED_UNUSED = {
    .type_get = cli_symbols_type_get,
};

typedef struct
{
    int (*type_fits)(const CliSymbolsArgumentCtx *args);
} CliSymbolsArgumentNs;
EMBED_TABLE_LAYOUT(CliSymbolsArgumentNs, type_fits);
EMBED_TABLE_STORAGE CliSymbolsArgumentNs cli_symbols_argument_internal EMBED_UNUSED = {
    .type_fits = cli_symbols_type_fits,
};

typedef struct
{
    int (*head_read)(const CliSymbolsLanguagesCtx *args);
} CliSymbolsLanguagesNs;
EMBED_TABLE_LAYOUT(CliSymbolsLanguagesNs, head_read);
EMBED_TABLE_STORAGE CliSymbolsLanguagesNs cli_symbols_languages_internal EMBED_UNUSED = {
    .head_read = cli_symbols_head_read,
};

typedef struct
{
    const char *(*effect_text)(const CliSymbolsCtx *args);
} CliSymbolsNsTable;
EMBED_TABLE_LAYOUT(CliSymbolsNsTable, effect_text);
EMBED_TABLE_STORAGE CliSymbolsNsTable cli_symbols_internal EMBED_UNUSED = {
    .effect_text = cli_effect_text,
};

typedef struct
{
    unsigned int (*effect_append)(const CliSymbolsTextLengthCtx *args);
    void (*effect_input_back)(const CliSymbolsTextLengthCtx *args);
} CliSymbolsTextLengthNs;
EMBED_TABLE_LAYOUT(CliSymbolsTextLengthNs, effect_append, effect_input_back);
EMBED_TABLE_STORAGE CliSymbolsTextLengthNs cli_symbols_text_length_internal EMBED_UNUSED = {
    .effect_append = cli_effect_append,
    .effect_input_back = cli_effect_input_back,
};

typedef struct
{
    CliEffect *(*effect_init)(const CliSymbolsPathNameCtx *args);
} CliSymbolsPathNameNsTable;
EMBED_TABLE_LAYOUT(CliSymbolsPathNameNsTable, effect_init);
EMBED_TABLE_STORAGE CliSymbolsPathNameNsTable cli_symbols_path_name_internal EMBED_UNUSED = {
    .effect_init = cli_effect_init,
};

typedef struct
{
    void (*effect_alloc)(const CliSymbolsPathEffectCtx *args);
} CliSymbolsPathEffectNs;
EMBED_TABLE_LAYOUT(CliSymbolsPathEffectNs, effect_alloc);
EMBED_TABLE_STORAGE CliSymbolsPathEffectNs cli_symbols_path_effect_internal EMBED_UNUSED = {
    .effect_alloc = cli_effect_alloc,
};

typedef struct
{
    long long (*effect_value)(const CliSymbolsEffectCtx *args);
} CliSymbolsEffectNs;
EMBED_TABLE_LAYOUT(CliSymbolsEffectNs, effect_value);
EMBED_TABLE_STORAGE CliSymbolsEffectNs cli_symbols_effect_internal EMBED_UNUSED = {
    .effect_value = cli_effect_value,
};

#endif
