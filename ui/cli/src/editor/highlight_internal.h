// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// highlight_internal.h: a grammar as highlight.c reads it and highlight_line.c colors by it
#ifndef HIGHLIGHT_INTERNAL_H
#define HIGHLIGHT_INTERNAL_H
#include "../../../../includes/regexp/regexp.h"
#include "embed_dispatch_layout.h"
#include "highlight.h"

typedef struct CliHighlightWorkStateStateCtx CliHighlightWorkStateStateCtx;
typedef struct CliHighlightWorkStateCtx CliHighlightWorkStateCtx;
typedef struct CliHighlightJsonCtx CliHighlightJsonCtx;
typedef struct CliHighlightLengthCtx CliHighlightLengthCtx;
typedef struct CliHighlightCtx CliHighlightCtx;
typedef struct CliHighlightNameCtx CliHighlightNameCtx;

// none: no token, no next, no state
#define CLI_HIGHLIGHT_NONE 0xffffffffu

// the max of each part that one grammar contains as the code reads it
#define CLI_GRAMMAR_NODES (1u << 16u)

#define CLI_GRAMMAR_ITEMS (1u << 15u)

#define CLI_GRAMMAR_PARTS (1u << 16u)

#define CLI_GRAMMAR_RULES 8192u

#define CLI_GRAMMAR_TOKENS 16384u

#define CLI_GRAMMAR_LISTING 32768u

#define CLI_GRAMMAR_STATES 1024u

#define CLI_GRAMMAR_WORD_LISTS 1024u

#define CLI_GRAMMAR_WORDS 32768u

#define CLI_GRAMMAR_NAMES 4096u

#define CLI_GRAMMAR_TEXT (1u << 19u)

// the max rules one state contains, its includes read in
#define CLI_GRAMMAR_OWN 16384u

// the max characters of a line read, the max states stacked, and the max bytes the states each line ends in take
#define CLI_HIGHLIGHT_CHARACTERS (1u << 19u)

#define CLI_HIGHLIGHT_STACK 256u

// a token's types: a name, cases that pick one by the matched text, or one token for each group of the match
enum
{
    CLI_TOKEN_NAME,
    CLI_TOKEN_CASES,
    CLI_TOKEN_GROUPS
};

// A token: its type; a name's place among the names; or its cases or its groups, `count` from `first` in the cases
typedef struct
{
    unsigned int type;
    unsigned int name;
    unsigned int first;
    unsigned int count;
} CliHighlightToken;

// One case of a token, or one group's token: the case's text, none for a group, and its token. Also the word list that
// the case's text names with `@`, none where it names none, and whether the case is `@default`
typedef struct
{
    unsigned int key;
    unsigned int token;
    unsigned int list;
    int fallback;
} CliHighlightCase;

// A rule: its pattern, its arrays at the grammar's places, its token, and the state it goes to, each none where it has
// none. The state is a text
typedef struct
{
    unsigned int node_first;
    unsigned int nodes;
    unsigned int item_first;
    unsigned int items;
    unsigned int part_first;
    unsigned int parts;
    unsigned int root;
    unsigned int groups;
    int fold;
    RegexpFirst first;
    int anchored;
    unsigned int token;
    unsigned int next;
} CliHighlightRule;

// A state, or a list of words: its name's text, and its rules or its words, `count` of the list from `first`. For a
// state, also the characters at which a match can start for any of its rules that colors or changes the state. That is
// every such rule's first characters joined. Also a table of the ASCII ones, 1 at each byte where such a rule starts.
// By it, the colorer strides over the characters that no rule takes, in one lookup a character.
//
// For a state where the grammar's `indent` runs, the place among the names of the name that its close takes, none for
// any other. Also whether a line that starts with it on top starts a statement
typedef struct
{
    unsigned int name;
    unsigned int first;
    unsigned int count;
    RegexpFirst starts;
    unsigned char starts_at[128];
    unsigned int close;
    int begins;
} CliHighlightList;

// A grammar's parts, wherever the code stores them. That is the patterns' nodes, items, child places and their first
// characters, and the rules, tokens and cases. Also the rules of each state in turn, and the states, and the words,
// each list's in order, and the lists. Also the names, and the texts, each ended by a NUL. Each count is how many it
// contains. Also whether the grammar starts each line in root and sets case aside.
//
// Of its `indent`, whether it has one, and the columns to whose next multiple a tab reaches. Also the rule whose
// pattern matches a line that it passes over, a rule of no state, none for none
typedef struct
{
    RegexpNode *node;
    RegexpItem *item;
    unsigned int *part;
    RegexpFirst *part_first;
    CliHighlightRule *rule;
    CliHighlightToken *token;
    CliHighlightCase *cases;
    unsigned int *list_entries;
    CliHighlightList *state;
    unsigned int *word_text;
    CliHighlightList *words;
    unsigned int *name;
    char *text;
    unsigned int nodes;
    unsigned int items;
    unsigned int parts;
    unsigned int rules;
    unsigned int tokens;
    unsigned int case_count;
    unsigned int listing_count;
    unsigned int states;
    unsigned int word_count;
    unsigned int word_lists;
    unsigned int names;
    unsigned int text_size;
    int per_line;
    int ignore_case;
    int indents;
    unsigned int tab;
    unsigned int skip;
} CliGrammar;

// The work state that the code reads a grammar into. Its parts are in one cell that the store takes for one read, at
// the sizes that the grammar's JSON bounds. Each is no more than its CLI_GRAMMAR_ limit. That is the parts as a grammar
// contains them. Also each state's own rules and includes before the code reads the includes in, with a rule's place or
// an include's name marked. Also the work state that the code reads a pattern into, and how many of each the work state
// contains, the texts in bytes
typedef struct
{
    RegexpNode *node;
    RegexpItem *item;
    unsigned int *part;
    RegexpFirst *part_first;
    CliHighlightRule *rule;
    CliHighlightToken *token;
    CliHighlightCase *cases;
    unsigned int *list_entries;
    CliHighlightList *state;
    unsigned int *word_text;
    CliHighlightList *words;
    unsigned int *name;
    char *text;
    unsigned int *own;
    CliHighlightList *own_state;
    RegexpWorkState *pattern;
    unsigned int nodes_max;
    unsigned int items_max;
    unsigned int parts_max;
    unsigned int rules_max;
    unsigned int tokens_max;
    unsigned int listing_max;
    unsigned int states_max;
    unsigned int words_max;
    unsigned int word_lists_max;
    unsigned int names_max;
    unsigned int own_max;
    unsigned int text_max;
} CliGrammarWorkState;

// the bytes that each line's ending gets among the endings: its states as JSON and the comma before it. A coloring
// whose endings take more leaves them cut
#define CLI_HIGHLIGHT_ENDING 256ULL

// The coloring work state. Its parts are in one cell that the store takes once and keeps, at twice the sizes of the
// largest coloring so far. The store takes it again only where a larger one comes. That is a line's characters, `max`
// of them for the longest line, and where each starts in UTF-16 units, with the line's end last. Also its runs, the
// stacked states, and the text that picks a case, four bytes a character. Also the state that each of `count` lines
// ends in, the endings in `endings_size` bytes
typedef struct
{
    unsigned int *characters;
    unsigned int *cols;
    unsigned int *run_col;
    unsigned int *run_name;
    char (*stack)[CLI_NAME_MAX_LEN];
    char *picked;
    char *key;
    char *endings;
    unsigned long long max;
    unsigned long long count;
    unsigned long long endings_size;
} CliHighlightWorkState;

// the grammar at `def` in `json` read into `grammar`, its parts in `capacity` (highlight.c): 1, or 0 with why given
int cli_highlight_read(const CliHighlightJsonCtx *args);
// a rule's pattern as the matcher reads it, its arrays the grammar's
void cli_highlight_pattern(const CliHighlightCtx *args);
// the state named `name`, `length` bytes, CLI_HIGHLIGHT_NONE where the grammar has none; whether a list of words
// contains a word, `length` bytes
unsigned int cli_highlight_state(const CliHighlightNameCtx *args);
int cli_highlight_has_word(const CliHighlightLengthCtx *args);
// `count` lines colored with a grammar in `capacity`, written as cli_highlight_color writes them; and the same lines'
// leaves passed to `each` as cli_highlight_leaves passes them (highlight_line.c)
void cli_highlight_lines(const CliHighlightWorkStateCtx *args);
void cli_highlight_leaves_get(const CliHighlightWorkStateStateCtx *args);

struct CliHighlightWorkStateStateCtx
{
    const CliGrammar *grammar;
    CliHighlightWorkState *work_state;
    const char *state;
    const char *const *lines;
    unsigned int count;
    int ends;
    CliLeavesEach each;
    void *context;
    VerbaLinea *ended;
};

struct CliHighlightWorkStateCtx
{
    const CliGrammar *grammar;
    CliHighlightWorkState *work_state;
    const char *state;
    const char *const *lines;
    unsigned int count;
    VerbaLinea *out;
};

struct CliHighlightJsonCtx
{
    const CliJson *json;
    unsigned int def;
    CliGrammarWorkState *grammar_work_state_pointer;
    CliGrammar *grammar_out;
    VerbaLinea *err_msg;
};

struct CliHighlightLengthCtx
{
    const CliGrammar *grammar;
    unsigned long long length;
    const CliHighlightList *list;
    const char *word_text;
};

struct CliHighlightCtx
{
    const CliGrammar *grammar;
    const CliHighlightRule *rule;
    Regexp *pattern;
};

struct CliHighlightNameCtx
{
    const CliGrammar *grammar;
    const char *name;
    unsigned long long length;
};

typedef struct
{
    int (*read)(const CliHighlightJsonCtx *args);
} CliHighlightJsonNs;
EMBED_TABLE_LAYOUT(CliHighlightJsonNs, read);
EMBED_TABLE_STORAGE CliHighlightJsonNs cli_highlight_json_internal EMBED_UNUSED = {
    .read = cli_highlight_read,
};

typedef struct
{
    void (*pattern)(const CliHighlightCtx *args);
} CliHighlightNsTable;
EMBED_TABLE_LAYOUT(CliHighlightNsTable, pattern);
EMBED_TABLE_STORAGE CliHighlightNsTable cli_highlight_internal EMBED_UNUSED = {
    .pattern = cli_highlight_pattern,
};

typedef struct
{
    unsigned int (*state)(const CliHighlightNameCtx *args);
} CliHighlightNameNs;
EMBED_TABLE_LAYOUT(CliHighlightNameNs, state);
EMBED_TABLE_STORAGE CliHighlightNameNs cli_highlight_name_internal EMBED_UNUSED = {
    .state = cli_highlight_state,
};

typedef struct
{
    int (*has_word)(const CliHighlightLengthCtx *args);
} CliHighlightLengthNs;
EMBED_TABLE_LAYOUT(CliHighlightLengthNs, has_word);
EMBED_TABLE_STORAGE CliHighlightLengthNs cli_highlight_length_internal EMBED_UNUSED = {
    .has_word = cli_highlight_has_word,
};

typedef struct
{
    void (*lines)(const CliHighlightWorkStateCtx *args);
} CliHighlightWorkStateNs;
EMBED_TABLE_LAYOUT(CliHighlightWorkStateNs, lines);
EMBED_TABLE_STORAGE CliHighlightWorkStateNs cli_highlight_capacity_internal EMBED_UNUSED = {
    .lines = cli_highlight_lines,
};

typedef struct
{
    void (*leaves_get)(const CliHighlightWorkStateStateCtx *args);
} CliHighlightWorkStateStateNs;
EMBED_TABLE_LAYOUT(CliHighlightWorkStateStateNs, leaves_get);
EMBED_TABLE_STORAGE CliHighlightWorkStateStateNs cli_highlight_capacity_state_internal EMBED_UNUSED = {
    .leaves_get = cli_highlight_leaves_get,
};

#endif
